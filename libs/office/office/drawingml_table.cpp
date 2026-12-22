// Tables in DrawingML (drawingml_table.h).

#include "office/drawingml_table.h"
#include "core/items.h"
#include "office/package.h"

#include "office/drawingml_style.h"
#include "office/drawingml_write_util.h"
#include "office/tablestyles.h"
#include "office/xml.h"

#include <QDomDocument>
#include <QHash>
#include <QRegularExpression>
#include <QTextDocument>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <array>
#include <memory>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace jp::office {

namespace {

// A table is kept to what TableItem::fromJson reads back, and to a size whose cells are not too many stories.
constexpr int kMaxRowsOrColumns = 256;
constexpr int kMaxCells = kMostTableCells;
constexpr int kTableCells = kTableCellsCost;
constexpr double kMaxPoint = 1e6;   // points: the farthest a position or a size is taken to be
constexpr qint64 kMaxKeptMarkup = 1 << 20;   // bytes of a table's effects and its cells' bevels kept to be written back, all together (real tables: a few hundred bytes)
constexpr qint64 kMaxKeptObjectMarkup = Item::kMaxKeptEffectsChars;   // bytes of a shape's or a picture's effects kept to be written back (real objects: a few hundred bytes); the file's bound below holds for all together
constexpr qint64 kMaxKeptTableBytes = 16 << 20;   // the same for all the tables of a file (real files: a few kilobytes)

const QLatin1String kTableUri("http://schemas.openxmlformats.org/drawingml/2006/table");
const QLatin1String kStrictTableUri("http://purl.oclc.org/ooxml/drawingml/table");

double position(double v)
{
    return std::isfinite(v) ? std::clamp(v, -kMaxPoint, kMaxPoint) : 0.0;
}

QDomElement styleById(const QDomElement &list, const QString &id)
{
    for (QDomElement s = list.firstChildElement(); !s.isNull(); s = s.nextSiblingElement())
        if (s.localName() == QLatin1String("tblStyle") && attr(s, QStringLiteral("styleId")).compare(id, Qt::CaseInsensitive) == 0) return s;
    return QDomElement();
}

QVector<QDomElement> childrenNamed(const QDomElement &e, const char *local)
{
    QVector<QDomElement> out;
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (c.localName() == QLatin1String(local)) out.append(c);
    return out;
}

// The parts of a table a style has something to say about, in the order the
// standard lists them: each takes over from the ones before.
enum Region { WholeTbl, Band1H, Band2H, Band1V, Band2V, LastCol, FirstCol, LastRow, SeCell, SwCell, FirstRow, NeCell, NwCell, RegionCount };
const char *const kRegionNames[RegionCount] = {"wholeTbl", "band1H", "band2H", "band1V", "band2V", "lastCol", "firstCol",
                                               "lastRow", "seCell", "swCell", "firstRow", "neCell", "nwCell"};

// The sides of a region's border: the table's edges, and between its cells.
enum Side { Left, Right, Top, Bottom, InsideH, InsideV, SideCount };
const char *const kSideNames[SideCount] = {"left", "right", "top", "bottom", "insideH", "insideV"};

// What one region of a table style says.
struct Look {
    bool hasFill = false;
    Fill fill;
    bool hasBorder[SideCount] = {};
    Stroke border[SideCount];
    std::optional<bool> bold, italic;
    QColor color;
};

struct Flags {
    bool firstRow = false, lastRow = false, firstCol = false, lastCol = false, bandRow = false, bandCol = false;
    int rows = 0, cols = 0;
};

bool inRegion(Region region, int r, int c, const Flags &f)
{
    const int rowStart = f.firstRow ? 1 : 0, colStart = f.firstCol ? 1 : 0;
    switch (region) {
    case WholeTbl: return true;
    case Band1H: return f.bandRow && r >= rowStart && (r - rowStart) % 2 == 0;
    case Band2H: return f.bandRow && r >= rowStart && (r - rowStart) % 2 == 1;
    case Band1V: return f.bandCol && c >= colStart && (c - colStart) % 2 == 0;
    case Band2V: return f.bandCol && c >= colStart && (c - colStart) % 2 == 1;
    case LastCol: return f.lastCol && c == f.cols - 1;
    case FirstCol: return f.firstCol && c == 0;
    case LastRow: return f.lastRow && r == f.rows - 1;
    case SeCell: return f.lastRow && f.lastCol && r == f.rows - 1 && c == f.cols - 1;
    case SwCell: return f.lastRow && f.firstCol && r == f.rows - 1 && c == 0;
    case FirstRow: return f.firstRow && r == 0;
    case NeCell: return f.firstRow && f.lastCol && r == 0 && c == f.cols - 1;
    case NwCell: return f.firstRow && f.firstCol && r == 0 && c == 0;
    case RegionCount: break;
    }
    return false;
}

Look readLook(const QDomElement &region, const DrawingContext &ctx)
{
    Look look;
    if (region.isNull()) return look;
    const QDomElement text = childNamed(region, "tcTxStyle");
    if (!text.isNull()) {
        const QString b = attr(text, QStringLiteral("b")), i = attr(text, QStringLiteral("i"));
        if (b == QLatin1String("on")) look.bold = true;
        else if (b == QLatin1String("off")) look.bold = false;
        if (i == QLatin1String("on")) look.italic = true;
        else if (i == QLatin1String("off")) look.italic = false;
        // The color beside the font reference is the text's; that of the reference is what it falls back on.
        QColor c = readColor(text, ctx.theme, ctx.colors);
        if (!c.isValid()) c = readColor(childNamed(text, "fontRef"), ctx.theme, ctx.colors);
        if (c.isValid()) look.color = QColor(c.red(), c.green(), c.blue());
    }
    const QDomElement cell = childNamed(region, "tcStyle");
    const QDomElement borders = childNamed(cell, "tcBdr");
    for (int k = 0; k < SideCount; ++k) {
        const QDomElement side = childNamed(borders, kSideNames[k]);
        if (side.firstChildElement().isNull()) continue;
        look.hasBorder[k] = true;
        look.border[k] = readLine(side, side, ctx);   // an a:ln, or a reference to one of the theme's
    }
    const QDomElement fill = childNamed(cell, "fill");
    if (!fill.isNull() && hasOwnFill(fill)) {
        look.hasFill = true;
        look.fill = readFill(fill, QDomElement(), ctx);
    } else if (!childNamed(cell, "fillRef").isNull() && !ctx.formats.isNull()) {
        look.hasFill = true;
        look.fill = readFill(QDomElement(), cell, ctx);
    }
    return look;
}

std::array<Look, RegionCount> looksOf(const QDomElement &style, const DrawingContext &ctx)
{
    std::array<Look, RegionCount> looks;
    for (int k = 0; k < RegionCount; ++k) looks[k] = readLook(childNamed(style, kRegionNames[k]), ctx);
    return looks;
}

// What a style gives every cell of a table with these parts: the borders first, each region over the ones before, then the fill and the text.
TableStyleEffect effectOf(const std::array<Look, RegionCount> &looks, const Flags &flags)
{
    const int rows = flags.rows, cols = flags.cols;
    TableStyleEffect fx;
    fx.rows = rows;
    fx.cols = cols;
    fx.across.resize(size_t(rows + 1) * cols);
    fx.down.resize(size_t(rows) * (cols + 1));
    fx.fill.resize(size_t(rows) * cols);
    fx.bold.resize(size_t(rows) * cols);
    fx.italic.resize(size_t(rows) * cols);
    fx.color.resize(size_t(rows) * cols);
    for (int k = 0; k < RegionCount; ++k) {
        const Look &look = looks[k];
        const bool any = std::any_of(std::begin(look.hasBorder), std::end(look.hasBorder), [](bool b) { return b; });
        if (!any) continue;
        const auto in = [&](int r, int c) { return r >= 0 && r < rows && c >= 0 && c < cols && inRegion(Region(k), r, c, flags); };
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c) {
                if (!in(r, c)) continue;
                const int left = in(r, c - 1) ? InsideV : Left, right = in(r, c + 1) ? InsideV : Right;
                const int top = in(r - 1, c) ? InsideH : Top, bottom = in(r + 1, c) ? InsideH : Bottom;
                if (look.hasBorder[left]) fx.leftOf(r, c) = look.border[left];
                if (look.hasBorder[right]) fx.leftOf(r, c + 1) = look.border[right];
                if (look.hasBorder[top]) fx.above(r, c) = look.border[top];
                if (look.hasBorder[bottom]) fx.above(r + 1, c) = look.border[bottom];
            }
    }
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const size_t at = size_t(r) * cols + c;
            for (int k = 0; k < RegionCount; ++k) {
                if (!inRegion(Region(k), r, c, flags)) continue;
                if (looks[k].hasFill) fx.fill[at] = looks[k].fill;
                if (looks[k].bold) fx.bold[at] = looks[k].bold;
                if (looks[k].italic) fx.italic[at] = looks[k].italic;
                if (looks[k].color.isValid()) fx.color[at] = looks[k].color;
            }
        }
    return fx;
}

Flags flagsOf(const TableItem &t)
{
    Flags f;
    f.rows = t.rows;
    f.cols = t.cols;
    f.firstRow = t.header;
    f.lastRow = t.totalRow;
    f.firstCol = t.firstCol;
    f.lastCol = t.lastCol;
    f.bandRow = t.banded;
    f.bandCol = t.bandedCols;
    return f;
}

// A cell's border line (a:lnL and its kin are lines themselves, as a:ln is).
Stroke cellLine(const QDomElement &e, const DrawingContext &ctx, QDomDocument *scratch)
{
    const QString a(ns::A);
    QDomElement props = scratch->createElementNS(a, QStringLiteral("a:spPr"));
    QDomElement ln = scratch->createElementNS(a, QStringLiteral("a:ln"));
    const QDomNamedNodeMap attrs = e.attributes();
    for (int i = 0; i < attrs.length(); ++i) {
        const QDomAttr at = attrs.item(i).toAttr();
        ln.setAttributeNS(QString(), at.localName(), at.value());
    }
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) ln.appendChild(scratch->importNode(c, true));
    props.appendChild(ln);
    return readLine(props, QDomElement(), ctx);
}

// Whether a cell's line says what it is (a fill, or none) and so replaces the style's.
bool saysLine(const QDomElement &e)
{
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        const QString n = c.localName();
        if (n == QLatin1String("noFill") || n == QLatin1String("solidFill") || n == QLatin1String("gradFill") || n == QLatin1String("pattFill")) return true;
    }
    return false;
}

// The list style that gives a cell's text what its style says: bold, italic, and color, at every level.
QDomElement textLayer(QDomDocument *doc, std::optional<bool> bold, std::optional<bool> italic, const QColor &color)
{
    const QString a(ns::A);
    QDomElement list = doc->createElementNS(a, QStringLiteral("a:lstStyle"));
    for (int level = 1; level <= 9; ++level) {
        QDomElement lvl = doc->createElementNS(a, QStringLiteral("a:lvl%1pPr").arg(level));
        QDomElement run = doc->createElementNS(a, QStringLiteral("a:defRPr"));
        if (bold) run.setAttributeNS(QString(), QStringLiteral("b"), *bold ? QStringLiteral("1") : QStringLiteral("0"));
        if (italic) run.setAttributeNS(QString(), QStringLiteral("i"), *italic ? QStringLiteral("1") : QStringLiteral("0"));
        if (color.isValid()) {
            QDomElement fill = doc->createElementNS(a, QStringLiteral("a:solidFill"));
            QDomElement rgb = doc->createElementNS(a, QStringLiteral("a:srgbClr"));
            rgb.setAttributeNS(QString(), QStringLiteral("val"), color.name(QColor::HexRgb).mid(1).toUpper());
            fill.appendChild(rgb);
            run.appendChild(fill);
        }
        lvl.appendChild(run);
        list.appendChild(lvl);
    }
    return list;
}

int clampSpan(const QDomElement &tc, const char *name, int room)
{
    return int(std::clamp<qint64>(parseInt(attr(tc, QLatin1String(name)), 1), 1, std::max(1, room)));
}

// The markup of an effect or a bevel the program does not draw, kept as the file had it (empty for one that names a part of the file, as it could not be written back
// whole, and for one that passes the table's budget or the file's, which is then left out, and said so in the file's budget when there is one).
QString keptMarkup(const QDomElement &e, qint64 *budget, DrawingBudget *file, bool shapes = false)
{
    if (e.isNull()) return QString();
    const QString xml = standaloneXml(e);
    // (Markup of the strict namespace would be written into a part of the other one: not kept, the effect is written from its value as before.)
    if (xml.contains(QLatin1String("://purl.oclc.org/ooxml"))) return QString();
    if (xml.size() > *budget || xml.contains(QLatin1String("/relationships")) || (file && xml.size() > kMaxKeptTableBytes - file->keptTableBytes)) {
        if (file) (shapes ? file->shapeMarkupLeftOut : file->tableMarkupLeftOut) = true;
        return QString();
    }
    *budget -= xml.size();
    if (file) file->keptTableBytes += xml.size();
    return xml;
}

// Kept markup, written back as it was read (it is well formed: the file's parser made it).
void writeKeptMarkup(QXmlStreamWriter &w, const QString &xml)
{
    QXmlStreamReader r(xml);
    r.setNamespaceProcessing(false);
    int depth = 0;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            ++depth;
            w.writeStartElement(r.qualifiedName().toString());
            w.writeAttributes(r.attributes());
        } else if (r.isEndElement()) {
            --depth;
            w.writeEndElement();
        } else if (depth > 0 && r.isCharacters()) {
            w.writeCharacters(r.text().toString());
        }
    }
    while (depth-- > 0) w.writeEndElement();   // (not reached for markup that was read whole)
}

// Whether an effect list holds one shadow, and nothing about it, that the shared shadow value (ShadowFx) keeps whole: an outer or an inner shadow (not both, not
// a preset one) of a plain color, with no skew and one size across and down, nothing else on it, and a corner to grow from only where it grows.
bool holdsShadow(const QDomElement &list)
{
    if (list.isNull()) return false;
    const QVector<QDomElement> outer = childrenNamed(list, "outerShdw"), inner = childrenNamed(list, "innerShdw");
    if (outer.size() + inner.size() != 1 || !childrenNamed(list, "prstShdw").isEmpty()) return false;
    const QDomElement shadow = outer.isEmpty() ? inner[0] : outer[0];
    static const QStringList known = {QStringLiteral("blurRad"), QStringLiteral("dist"), QStringLiteral("dir"), QStringLiteral("sx"), QStringLiteral("sy"),
                                      QStringLiteral("kx"), QStringLiteral("ky"), QStringLiteral("algn"), QStringLiteral("rotWithShape")};
    const QDomNamedNodeMap attributes = shadow.attributes();
    for (int i = 0; i < attributes.size(); ++i)
        if (!known.contains(attributes.item(i).localName()) && !attributes.item(i).nodeName().startsWith(QLatin1String("xmlns"))) return false;
    if (parseAngle(attr(shadow, QStringLiteral("kx")), 0) != 0 || parseAngle(attr(shadow, QStringLiteral("ky")), 0) != 0) return false;
    const double sx = parsePercent(attr(shadow, QStringLiteral("sx")), 1.0), sy = parsePercent(attr(shadow, QStringLiteral("sy")), 1.0);
    if (std::abs(sx - sy) > 1e-9 || (std::abs(sx - 1.0) > 1e-9 && !outer.isEmpty() && attr(shadow, QStringLiteral("algn")) != QLatin1String("ctr"))) return false;
    int colors = 0;
    for (QDomElement c = shadow.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        const QString n = c.localName();
        if (n != QLatin1String("srgbClr") && n != QLatin1String("schemeClr") && n != QLatin1String("sysClr") && n != QLatin1String("prstClr")) return false;
        ++colors;
    }
    return colors <= 1;
}

// The shared shadow value as a comparable record, as the native form keeps it (which holds a value to its limits, so that a value and its copy through that form compare equal).
QJsonObject shadowValue(const ShadowFx &shadow)
{
    Effects only;
    only.shadow = shadow;
    return Effects::fromJson(only.toJson()).toJson();
}

// The other effects a table holds as the shared value, by the standard's name of each: glow, reflection, and soft edges.
const char *const kHeldEffects[] = {"glow", "reflection", "softEdge"};

// Whether the effects have the named one, and its value as a comparable record (as shadowValue is).
bool hasHeldEffect(const Effects &fx, const QString &name)
{
    return name == QLatin1String("glow") ? fx.glow.on : name == QLatin1String("reflection") ? fx.reflection.on : fx.softEdge > 0;
}
QJsonObject heldValue(const Effects &fx, const QString &name)
{
    Effects only;
    if (name == QLatin1String("glow")) only.glow = fx.glow;
    else if (name == QLatin1String("reflection")) only.reflection = fx.reflection;
    else only.softEdge = fx.softEdge;
    return Effects::fromJson(only.toJson()).toJson();
}

// A copy of an effect list with the children of these names taken out; null when nothing else is left in it.
QDomElement withoutNamed(const QDomElement &list, const QStringList &names)
{
    QDomElement copy = list.cloneNode(true).toElement();
    for (const QString &name : names)
        for (const QDomElement &c : childrenNamed(copy, name.toLatin1().constData())) copy.removeChild(c);
    return copy.firstChildElement().isNull() ? QDomElement() : copy;
}

// A copy of an effect list with its first child of this name taken out; null when nothing else is left in it.
QDomElement withoutFirstNamed(const QDomElement &list, const char *name)
{
    QDomElement copy = list.cloneNode(true).toElement();
    const QDomElement first = childNamed(copy, name);
    if (!first.isNull()) copy.removeChild(first);
    return copy.firstChildElement().isNull() ? QDomElement() : copy;
}

// The children of an effect list (or graph) in kept markup, each with its name and its own markup, and the name of the list.
struct EffectChild {
    QString name, xml;
};
QVector<EffectChild> effectChildren(const QString &xml, QString *root)
{
    QVector<EffectChild> out;
    QXmlStreamReader r(xml);
    r.setNamespaceProcessing(false);
    QString text, name;
    std::unique_ptr<QXmlStreamWriter> sub;
    int depth = 0;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            if (++depth == 1) {
                if (root) *root = r.qualifiedName().toString().section(QLatin1Char(':'), -1);
                continue;
            }
            if (depth == 2) {
                text.clear();
                name = r.qualifiedName().toString().section(QLatin1Char(':'), -1);
                sub = std::make_unique<QXmlStreamWriter>(&text);
            }
            sub->writeStartElement(r.qualifiedName().toString());
            sub->writeAttributes(r.attributes());
        } else if (r.isEndElement()) {
            if (depth-- >= 2) {
                sub->writeEndElement();
                if (depth == 1) {
                    out.append({name, text});
                    sub.reset();
                }
            }
        } else if (depth >= 2 && r.isCharacters()) {
            sub->writeCharacters(r.text().toString());
        }
    }
    return out;
}

// Where a child comes in an effect list, in the order the standard has them.
int effectRank(const QString &name)
{
    static const QStringList order = {QStringLiteral("blur"), QStringLiteral("fillOverlay"), QStringLiteral("glow"), QStringLiteral("innerShdw"), QStringLiteral("outerShdw"),
                                      QStringLiteral("prstShdw"), QStringLiteral("reflection"), QStringLiteral("softEdge")};
    const int i = order.indexOf(name);
    return i < 0 ? int(order.size()) : i;
}

bool isShadowName(const QString &name)
{
    return name == QLatin1String("outerShdw") || name == QLatin1String("innerShdw") || name == QLatin1String("prstShdw");
}

// An effect list: the effects the object has (`ownList`, as the shared values are written: shadow, glow, reflection, and soft edges) in their places among the effects kept from the
// file; an effect the file had that the value cannot hold goes when the object has its own of that kind, and one the value holds is written as the file had it while the value is as
// read. False when nothing was written.
bool writeKeptEffects(QXmlStreamWriter &w, const Item &t, const QByteArray &ownList)
{
    QVector<EffectChild> own;
    if (!ownList.isEmpty()) own = effectChildren(QString::fromUtf8(ownList), nullptr);
    // What the person took off with a "No ..." choice is not written back: one list of the effects left, none for a graph of effects (it cannot be told apart).
    const auto gone = [&t](const QString &name) {
        return (t.keptGone & Item::KeptShadow && isShadowName(name)) || (t.keptGone & Item::KeptGlow && name == QLatin1String("glow"))
            || (t.keptGone & Item::KeptReflection && name == QLatin1String("reflection")) || (t.keptGone & Item::KeptSoftEdge && name == QLatin1String("softEdge"));
    };
    if (own.isEmpty()) {
        if (t.keptEffects.isEmpty()) return false;
        if (!t.keptGone) {
            writeKeptMarkup(w, t.keptEffects);
            return true;
        }
        QString root;
        QVector<EffectChild> left = effectChildren(t.keptEffects, &root);
        if (root != QLatin1String("effectLst")) return false;
        left.removeIf([&gone](const EffectChild &c) { return gone(c.name); });
        if (left.isEmpty()) return false;
        w.writeStartElement(QStringLiteral("a:effectLst"));
        for (const EffectChild &c : std::as_const(left)) writeKeptMarkup(w, c.xml);
        w.writeEndElement();
        return true;
    }
    bool ownShadow = false;
    QStringList ownNames;
    for (EffectChild &c : own) {
        ownNames << c.name;
        // An effect the person has not changed is written as the file had it.
        if (isShadowName(c.name)) {
            ownShadow = true;
            if (!t.keptShadow.isEmpty() && shadowValue(t.fx.shadow) == t.keptShadowValue) c.xml = t.keptShadow;
        } else if (const QJsonObject k = t.keptHeld.value(c.name).toObject(); !k.isEmpty() && k.value(QLatin1String("value")).toObject() == heldValue(t.fx, c.name)) {
            c.xml = k.value(QLatin1String("xml")).toString();
        }
    }
    QString root;
    QVector<EffectChild> kept = effectChildren(t.keptEffects, &root);
    if (root != QLatin1String("effectLst")) kept.clear();   // (a graph of effects cannot hold the effects beside its own: it gives way)
    w.writeStartElement(QStringLiteral("a:effectLst"));
    qsizetype next = 0;
    for (const EffectChild &c : std::as_const(kept)) {
        // (An effect of a kind the object has its own of gives way to it, unless the file's own of that kind is the one the value holds: the file's others stay beside it.)
        const bool holdsOne = isShadowName(c.name) ? !t.keptShadow.isEmpty() : t.keptHeld.contains(c.name);
        if (gone(c.name) || (!holdsOne && (isShadowName(c.name) ? ownShadow : ownNames.contains(c.name)))) continue;
        for (; next < own.size() && effectRank(own[next].name) <= effectRank(c.name); ++next) writeKeptMarkup(w, own[next].xml);
        writeKeptMarkup(w, c.xml);
    }
    for (; next < own.size(); ++next) writeKeptMarkup(w, own[next].xml);
    w.writeEndElement();
    return true;
}

// A table's effect list: its shared values, as shapes write them, among the effects kept.
void writeTableEffects(QXmlStreamWriter &w, const TableItem &t, const DrawingWriteContext &ctx)
{
    Effects only;
    only.shadow = t.fx.shadow;
    only.glow = t.fx.glow;
    only.reflection = t.fx.reflection;
    only.softEdge = t.fx.softEdge;
    writeKeptEffects(w, t, only.any() ? writeEffectElements(only, ctx.colors).list : QByteArray());
}

} // namespace

void writeTableEffectList(QXmlStreamWriter &w, const TableItem &t, const DrawingWriteContext &ctx) { writeTableEffects(w, t, ctx); }

bool hasKeptEffects(const Item &it) { return !it.keptEffects.isEmpty() || !it.keptShadow.isEmpty() || !it.keptHeld.isEmpty(); }

bool writeKeptEffectList(QXmlStreamWriter &w, const Item &it, const QByteArray &ownList) { return writeKeptEffects(w, it, ownList); }

void keepEffectsOf(Item &it, const QDomElement &spPr, const DrawingContext &ctx)
{
    it.forgetKeptEffects();
    // (A reader with no budget for the file, a document's or a workbook's, cannot hold the file's total to its bound: it keeps nothing, and its objects are written as they are made.)
    if (spPr.isNull() || !ctx.budget) return;
    qint64 budget = kMaxKeptObjectMarkup;
    QDomElement list = childNamed(spPr, "effectLst");
    if (list.isNull()) {
        // (A graph of effects is not read as effects: kept, and written back while the object has none of its own.)
        if (!it.fx.shadow.on && !it.fx.glow.on && it.fx.softEdge <= 0 && !it.fx.reflection.on) it.keptEffects = keptMarkup(childNamed(spPr, "effectDag"), &budget, ctx.budget, true);
        return;
    }
    if (list.firstChildElement().isNull()) return;   // (an empty list says no effects: nothing to keep)
    // The shadow the shared value holds is the one the reader took (the first outer one, else the first inner one): the others of the list stay among the kept effects.
    const QVector<QDomElement> outer = childrenNamed(list, "outerShdw"), inner = childrenNamed(list, "innerShdw");
    if (outer.size() + inner.size() >= 1 && it.fx.shadow.on) {
        it.keptShadow = keptMarkup(outer.isEmpty() ? inner[0] : outer[0], &budget, ctx.budget, true);
        if (!it.keptShadow.isEmpty()) {
            it.keptShadowValue = shadowValue(it.fx.shadow);
            list = withoutFirstNamed(list, outer.isEmpty() ? "innerShdw" : "outerShdw");
        }
    }
    for (const char *n : kHeldEffects) {
        const QString name = QString::fromLatin1(n);
        if (list.isNull()) break;
        if (childNamed(list, n).isNull() || !hasHeldEffect(it.fx, name)) continue;
        const QString xml = keptMarkup(childNamed(list, n), &budget, ctx.budget, true);
        if (xml.isEmpty()) continue;
        it.keptHeld[name] = QJsonObject{{QStringLiteral("xml"), xml}, {QStringLiteral("value"), heldValue(it.fx, name)}};
        list = withoutFirstNamed(list, n);
    }
    if (!list.isNull()) it.keptEffects = keptMarkup(list, &budget, ctx.budget, true);
}

bool tableHasShadow(const TableItem &t)
{
    if (t.fx.shadow.on) return true;
    const QVector<EffectChild> kept = effectChildren(t.keptEffects, nullptr);
    return std::any_of(kept.cbegin(), kept.cend(), [](const EffectChild &c) { return isShadowName(c.name); });
}

bool tableShadowCanChange(const TableItem &t)
{
    QString root;
    const QVector<EffectChild> kept = effectChildren(t.keptEffects, &root);
    return root != QLatin1String("effectDag") || std::all_of(kept.cbegin(), kept.cend(), [](const EffectChild &c) { return isShadowName(c.name); });
}

bool tableHasEffectGraph(const TableItem &t)
{
    QString root;
    effectChildren(t.keptEffects, &root);
    return root == QLatin1String("effectDag");
}

bool changeTableEffects(TableItem &t, const std::function<void(Effects &)> &change)
{
    Effects after = t.fx;
    change(after);
    auto shadowOf = [](const Effects &fx) {
        Effects only;
        only.shadow = fx.shadow;
        return only.toJson();
    };
    auto withoutShadowOf = [](Effects fx) {
        fx.shadow = ShadowFx();
        return fx.toJson();
    };
    const bool shadowChanged = shadowOf(after) != shadowOf(t.fx), otherChanged = withoutShadowOf(after) != withoutShadowOf(t.fx);
    if ((otherChanged && tableHasEffectGraph(t)) || (shadowChanged && !tableShadowCanChange(t))) return false;
    // What the change turns off takes the file's kept markup of that kind too, as for shapes (a graph of effects is not told apart: it is left, or goes with its shadows below).
    int off = Item::kindsTurnedOff(change);
    if (tableHasEffectGraph(t)) off &= Item::KeptShadow;
    if (!tableShadowCanChange(t)) off &= ~Item::KeptShadow;
    if (shadowChanged || (off & Item::KeptShadow)) takeShadowOffTable(t);
    t.forgetKeptKinds(off);
    t.fx = after;
    return true;
}

bool changeEffectsOf(Item &it, const std::function<void(Effects &)> &change)
{
    if (it.type() == ItemType::Table) return changeTableEffects(static_cast<TableItem &>(it), change);
    it.changeEffects(change);
    return true;
}

void takeShadowOffTable(TableItem &t)
{
    if (!tableShadowCanChange(t)) return;
    t.fx.shadow.on = false;
    t.keptShadow.clear();
    t.keptShadowValue = QJsonObject();
    QString root;
    const QVector<EffectChild> kept = effectChildren(t.keptEffects, &root);
    QString rest;
    for (const EffectChild &c : kept)
        if (!isShadowName(c.name)) rest += c.xml;
    t.keptEffects = rest.isEmpty() || root != QLatin1String("effectLst") ? QString() : QStringLiteral("<a:effectLst>") + rest + QStringLiteral("</a:effectLst>");
}

bool isTableFrame(const QDomElement &graphicFrame)
{
    if (graphicFrame.isNull() || graphicFrame.localName() != QLatin1String("graphicFrame")) return false;
    const QString uri = attr(childNamed(childNamed(graphicFrame, "graphic"), "graphicData"), QStringLiteral("uri"));
    return uri == kTableUri || uri == kStrictTableUri;
}

ItemPtr readTable(const QDomElement &frame, const DrawingContext &ctx, const TextStyleStack &styles, const QDomElement &tableStyles)
{
    if (!isTableFrame(frame)) return nullptr;
    const QDomElement tbl = childNamed(childNamed(childNamed(frame, "graphic"), "graphicData"), "tbl");
    const QVector<QDomElement> gridCols = childrenNamed(childNamed(tbl, "tblGrid"), "gridCol");
    const QVector<QDomElement> trs = childrenNamed(tbl, "tr");
    const int cols = int(gridCols.size()), rows = int(trs.size());
    if (tbl.isNull() || cols == 0 || rows == 0 || cols > kMaxRowsOrColumns || rows > kMaxRowsOrColumns || cols * rows > kMaxCells) return nullptr;
    const QDomElement cNvPr = childNamed(childNamed(frame, "nvGraphicFramePr"), "cNvPr");
    if (parseBool(attr(cNvPr, QStringLiteral("hidden"))) && !ctx.keepHidden) return nullptr;
    // Each cell is a story of the import's budget, and a table is as heavy as two more cells (as much to read and to keep); one that would pass the
    // budget is left to the caller, as one that can't be read.
    if (ctx.newStory && ctx.budget && !ctx.budget->take(DrawingBudget::Cells, qint64(rows) * cols + kTableCells)) return nullptr;

    auto t = std::make_shared<TableItem>();
    t->rows = rows;
    t->cols = cols;
    t->name = attr(cNvPr, QStringLiteral("name"));
    t->altText = attr(cNvPr, QStringLiteral("descr"));
    t->altTitle = attr(cNvPr, QStringLiteral("title"));
    t->decorative = decorativeOf(cNvPr);
    t->hidden = parseBool(attr(cNvPr, QStringLiteral("hidden")));
    t->bwModeSet = hasAttr(frame, QStringLiteral("bwMode"));
    t->bwMode = bwModeFromName(attr(frame, QStringLiteral("bwMode")));   // (the frame's mode for the Grayscale and Black and White views; a value that is not the standard's is automatic)
    t->wrap.mode = Wrap::None;
    // (Lock Aspect Ratio is the frame's lock on its proportions)
    t->lockSize = parseBool(attr(childNamed(childNamed(childNamed(frame, "nvGraphicFramePr"), "cNvGraphicFramePr"), "graphicFrameLocks"), QStringLiteral("noChangeAspect")));
    for (const QDomElement &g : gridCols) t->colW.append(std::clamp(parseLength(attr(g, QStringLiteral("w")), 0), 0.0, kMaxPoint));
    for (const QDomElement &r : trs) t->rowH.append(std::clamp(parseLength(attr(r, QStringLiteral("h")), 0), 0.0, kMaxPoint));
    t->cells.resize(rows * cols);
    // The grid, not the frame, says how big the table is.
    const QDomElement off = childNamed(childNamed(frame, "xfrm"), "off");
    t->rect = QRectF(QPointF(position(parseLength(attr(off, QStringLiteral("x")))), position(parseLength(attr(off, QStringLiteral("y"))))), QSizeF());
    t->syncRect();

    // The table's properties: what its parts are, its own fill, and its style.
    const QDomElement tblPr = childNamed(tbl, "tblPr");
    Flags flags;
    flags.rows = rows;
    flags.cols = cols;
    flags.firstRow = parseBool(attr(tblPr, QStringLiteral("firstRow")));
    flags.lastRow = parseBool(attr(tblPr, QStringLiteral("lastRow")));
    flags.firstCol = parseBool(attr(tblPr, QStringLiteral("firstCol")));
    flags.lastCol = parseBool(attr(tblPr, QStringLiteral("lastCol")));
    flags.bandRow = parseBool(attr(tblPr, QStringLiteral("bandRow")));
    flags.bandCol = parseBool(attr(tblPr, QStringLiteral("bandCol")));
    t->header = flags.firstRow;
    t->banded = flags.bandRow;
    t->totalRow = flags.lastRow;
    t->firstCol = flags.firstCol;
    t->lastCol = flags.lastCol;
    t->bandedCols = flags.bandCol;
    t->format = childNamed(tblPr, "tableStyleId").text().trimmed();
    if (hasOwnFill(tblPr)) t->fill = readFill(tblPr, QDomElement(), ctx);
    // The table's shadow, when the shared value holds it, is the shadow shapes have; the rest of its effects (a reflection, a shadow the value cannot hold) and its
    // cells' bevels are not drawn: kept as the file had them, and written back.
    qint64 keptBudget = kMaxKeptMarkup;
    QDomElement list = childNamed(tblPr, "effectLst");
    if (holdsShadow(list)) {
        t->fx.shadow = readEffects(tblPr, QDomElement(), ctx).shadow;
        // (The shadow's own markup is kept beside the value, to be written back while the value is as read.)
        const QVector<QDomElement> outer = childrenNamed(list, "outerShdw");
        t->keptShadow = keptMarkup(outer.isEmpty() ? childrenNamed(list, "innerShdw")[0] : outer[0], &keptBudget, ctx.budget);
        if (!t->keptShadow.isEmpty()) t->keptShadowValue = shadowValue(t->fx.shadow);
        list = withoutNamed(list, {QStringLiteral("outerShdw"), QStringLiteral("innerShdw")});
    }
    // A glow, a reflection, and soft edges, one of each, are the shared values shapes have, and kept beside them the same way.
    if (!list.isNull()) {
        const Effects read = readEffects(tblPr, QDomElement(), ctx);
        QStringList taken;
        for (const char *n : kHeldEffects) {
            const QString name = QString::fromLatin1(n);
            const QVector<QDomElement> found = childrenNamed(list, n);
            if (found.size() != 1 || !hasHeldEffect(read, name)) continue;
            if (name == QLatin1String("glow")) t->fx.glow = read.glow;
            else if (name == QLatin1String("reflection")) t->fx.reflection = read.reflection;
            else t->fx.softEdge = read.softEdge;
            const QString xml = keptMarkup(found[0], &keptBudget, ctx.budget);
            if (!xml.isEmpty()) t->keptHeld[name] = QJsonObject{{QStringLiteral("xml"), xml}, {QStringLiteral("value"), heldValue(t->fx, name)}};
            taken << name;
        }
        if (!taken.isEmpty()) list = withoutNamed(list, taken);
    }
    if (!list.isNull()) t->keptEffects = keptMarkup(list, &keptBudget, ctx.budget);
    if (t->keptEffects.isEmpty() && !t->fx.shadow.on) t->keptEffects = keptMarkup(childNamed(tblPr, "effectDag"), &keptBudget, ctx.budget);

    // The style: the file's definition, else the one we know by that id, else the usual style.
    std::array<Look, RegionCount> looks;
    QDomDocument fileStyles, builtinStyles;
    if (!t->format.isEmpty()) {
        QDomElement list = tableStyles;
        if (list.isNull() && ctx.package) {
            const QVector<Relationship> rels = ctx.package->relationshipsOfType(ctx.package->mainPart(), QStringLiteral("/tableStyles"));
            if (!rels.isEmpty() && !rels[0].external && parseXml(ctx.package->part(rels[0].target), &fileStyles)) list = fileStyles.documentElement();
        }
        QDomElement style = styleById(list, t->format);
        if (style.isNull()) {
            const QByteArray known = tableStyleXml(t->format);
            const QString id = known.isEmpty() ? defaultTableStyleId() : t->format;   // the usual style stands in for one we don't know: an approximation
            if (parseXml(known.isEmpty() ? tableStyleXml(id) : known, &builtinStyles)) style = styleById(builtinStyles.documentElement(), id);
        }
        looks = looksOf(style, ctx);
    }
    const TableStyleEffect fx = effectOf(looks, flags);

    // The cells' own spans first, so that what a merged cell covers is known.
    QDomDocument scratch;
    std::vector<QDomElement> tcs(size_t(rows) * cols);
    for (int r = 0; r < rows; ++r) {
        const QVector<QDomElement> row = childrenNamed(trs[r], "tc");
        for (int c = 0; c < cols && c < row.size(); ++c) {
            tcs[size_t(r) * cols + c] = row[c];
            TableCell &cell = t->cell(r, c);
            cell.colSpan = clampSpan(row[c], "gridSpan", cols - c);
            cell.rowSpan = clampSpan(row[c], "rowSpan", rows - r);
        }
    }
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const TableCell origin = t->cell(r, c);
            if (origin.covered) continue;
            for (int rr = r; rr < r + origin.rowSpan; ++rr)
                for (int cc = c; cc < c + origin.colSpan; ++cc) {
                    if (rr == r && cc == c) continue;
                    TableCell &under = t->cell(rr, cc);
                    under.covered = true;
                    under.rowSpan = under.colSpan = 1;
                }
        }

    // The borders: the style's, then those the cells name.
    std::vector<Stroke> across = fx.across, down = fx.down;   // the lines above each row's cells; left of each column's
    const auto edgeAbove = [&](int r, int c) -> Stroke & { return across[size_t(r) * cols + c]; };
    const auto edgeLeft = [&](int r, int c) -> Stroke & { return down[size_t(r) * (cols + 1) + c]; };
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const QDomElement pr = childNamed(tcs[size_t(r) * cols + c], "tcPr");
            TableCell &cell = t->cell(r, c);
            // A merged cell's far sides are the sides of what it covers.
            const struct { const char *name; Stroke *edge; } named[4] = {
                {"lnL", &edgeLeft(r, c)}, {"lnR", &edgeLeft(r, c + cell.colSpan)}, {"lnT", &edgeAbove(r, c)}, {"lnB", &edgeAbove(r + cell.rowSpan, c)}};
            for (const auto &n : named) {
                const QDomElement line = childNamed(pr, n.name);
                if (!line.isNull() && saysLine(line)) *n.edge = cellLine(line, ctx, &scratch);
            }
            if (cell.covered) continue;
            for (const auto &d : {std::make_pair("lnTlToBr", 1), std::make_pair("lnBlToTr", 2)}) {
                const QDomElement line = childNamed(pr, d.first);
                if (cell.diagonal || line.isNull() || !saysLine(line)) continue;
                const Stroke s = cellLine(line, ctx, &scratch);
                if (s.isNone()) continue;
                cell.diagonal = d.second;
                cell.diagonalLine = s;
            }
        }

    // Each cell: its text, then fill, borders, margins, and anchor.
    QHash<QString, QDomElement> layers;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const QDomElement tc = tcs[size_t(r) * cols + c];
            const QDomElement pr = childNamed(tc, "tcPr");
            TableCell &cell = t->cell(r, c);
            cell.hyphenate = false;

            Fill fill = fx.fill[size_t(r) * cols + c];
            const std::optional<bool> bold = fx.bold[size_t(r) * cols + c], italic = fx.italic[size_t(r) * cols + c];
            const QColor color = fx.color[size_t(r) * cols + c];
            TextStyleStack stack = styles;
            if (bold || italic || color.isValid()) {
                const QString key = QStringLiteral("%1/%2/%3").arg(bold ? int(*bold) : -1).arg(italic ? int(*italic) : -1).arg(color.isValid() ? color.name() : QString());
                if (!layers.contains(key)) layers.insert(key, textLayer(&scratch, bold, italic, color));
                stack.append(layers.value(key));
            }
            if (ctx.newStory) {
                cell.storyId = ctx.newStory();
                QTextDocument *doc = ctx.storyDoc ? ctx.storyDoc(cell.storyId) : nullptr;
                const QDomElement body = childNamed(tc, "txBody");
                if (doc && !body.isNull()) readTextBody(body, doc, ctx, stack);
            }
            if (cell.covered) continue;

            if (hasOwnFill(pr)) fill = readFill(pr, QDomElement(), ctx);
            cell.fill = fill;
            const auto inset = [&](const char *name, double fallback) {
                return hasAttr(pr, QLatin1String(name)) ? std::clamp(parseLength(attr(pr, QLatin1String(name)), fallback), 0.0, 10000.0) : fallback;
            };
            cell.margins = QMarginsF(inset("marL", 7.2), inset("marT", 3.6), inset("marR", 7.2), inset("marB", 3.6));
            const QString anchor = attr(pr, QStringLiteral("anchor"));
            cell.valign = anchor == QLatin1String("ctr") ? VAlign::Middle : anchor == QLatin1String("b") ? VAlign::Bottom : VAlign::Top;
            cell.vertical = attr(pr, QStringLiteral("vert")) == QLatin1String("vert");
            cell.border.left = edgeLeft(r, c);
            cell.border.right = edgeLeft(r, c + cell.colSpan);
            cell.border.top = edgeAbove(r, c);
            cell.border.bottom = edgeAbove(r + cell.rowSpan, c);
            cell.keptCell3D = keptMarkup(childNamed(pr, "cell3D"), &keptBudget, ctx.budget);
        }
    return t;
}

bool tableStyleEffect(const QString &styleId, const TableItem &table, const Theme &theme, TableStyleEffect *out, const TableStyleDefs *defs)
{
    if (table.rows <= 0 || table.cols <= 0) return false;
    QDomDocument doc;
    QDomElement style;
    const QByteArray defined = defs ? defs->value(styleId.toUpper()) : QByteArray();
    if (!defined.isEmpty()) {
        if (parseXml(defined, &doc)) style = doc.documentElement();
    } else if (const QByteArray xml = tableStyleXml(styleId); !xml.isEmpty() && parseXml(xml, &doc)) {
        style = styleById(doc.documentElement(), styleId);
    }
    if (style.isNull() || style.localName() != QLatin1String("tblStyle")) return false;
    DrawingContext ctx;
    ctx.theme = theme;
    *out = effectOf(looksOf(style, ctx), flagsOf(table));
    return true;
}

namespace {

QString emu(double points) { return QString::number(pointsToEmu(points)); }

// A plain color the way a shape's would be, until the drawing writer writes
// fills and lines itself: nothing but a color that is its own is written here.
void writeColor(QXmlStreamWriter &w, const ColorRef &color, double transparency)
{
    w.writeStartElement(QStringLiteral("a:solidFill"));
    w.writeStartElement(QStringLiteral("a:srgbClr"));
    w.writeAttribute(QStringLiteral("val"), color.rgbValue().name(QColor::HexRgb).mid(1).toUpper());
    if (transparency > 0) {
        w.writeEmptyElement(QStringLiteral("a:alpha"));
        w.writeAttribute(QStringLiteral("val"), QString::number(qint64(std::lround((1.0 - std::min(transparency, 1.0)) * 100000))));
    }
    w.writeEndElement();
    w.writeEndElement();
}

void writeCellFill(QXmlStreamWriter &w, const Fill &fill, DrawingWriteContext &ctx)
{
    if (fill.isNone()) w.writeEmptyElement(QStringLiteral("a:noFill"));
    else if (fill.type == Fill::Solid && fill.color.kind() == ColorRef::Rgb) writeColor(w, fill.color, fill.transparency);
    else writeFill(w, fill, ctx);
}

// What `xml` holds, with its outermost element called `name`.
void writeRenamed(QXmlStreamWriter &w, const QByteArray &xml, const QString &name)
{
    QXmlStreamReader r(xml);
    r.setNamespaceProcessing(false);
    int depth = 0;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            // With namespace processing off the names keep their prefixes, but writeCurrentToken would drop them.
            w.writeStartElement(depth++ == 0 ? name : r.qualifiedName().toString());
            w.writeAttributes(r.attributes());
        } else if (r.isEndElement()) {
            --depth;
            w.writeEndElement();
        } else if (depth > 0 && !r.isComment()) {
            w.writeCurrentToken(r);
        }
    }
}

// One of a cell's lines (a:lnL ...): a line of its own, or, where it has
// none, one that says so, as the style would otherwise give the edge one.
void writeCellLine(QXmlStreamWriter &w, const QString &name, const Stroke &s, DrawingWriteContext &ctx)
{
    if (s.isNone() || s.color.kind() != ColorRef::Rgb) {
        if (!s.isNone()) {
            QByteArray bytes;
            QXmlStreamWriter inner(&bytes);
            writeLine(inner, s, ctx);
            if (bytes.startsWith("<a:ln")) {
                writeRenamed(w, bytes, name);
                return;
            }
        }
        w.writeStartElement(name);
        w.writeEmptyElement(QStringLiteral("a:noFill"));
        w.writeEndElement();
        return;
    }
    static const char *const dashes[] = {"solid", "dot", "sysDot", "dash", "dashDot", "lgDash", "lgDashDot", "lgDashDotDot"};
    static const char *const compounds[] = {"sng", "dbl", "thickThin", "thinThick", "tri"};
    w.writeStartElement(name);
    w.writeAttribute(QStringLiteral("w"), emu(s.width));
    w.writeAttribute(QStringLiteral("cap"), s.cap == Qt::RoundCap ? QStringLiteral("rnd") : s.cap == Qt::SquareCap ? QStringLiteral("sq") : QStringLiteral("flat"));
    w.writeAttribute(QStringLiteral("cmpd"), QLatin1String(compounds[std::clamp(int(s.compound), 0, 4)]));
    w.writeAttribute(QStringLiteral("algn"), s.inset ? QStringLiteral("in") : QStringLiteral("ctr"));
    writeColor(w, s.color, s.transparency);
    w.writeEmptyElement(QStringLiteral("a:prstDash"));
    w.writeAttribute(QStringLiteral("val"), QLatin1String(dashes[std::clamp(int(s.dash), 0, 7)]));
    if (s.join == Qt::RoundJoin) w.writeEmptyElement(QStringLiteral("a:round"));
    else if (s.join == Qt::BevelJoin) w.writeEmptyElement(QStringLiteral("a:bevel"));
    w.writeEndElement();
}

} // namespace

void writeTable(QXmlStreamWriter &w, const TableItem &t, DrawingWriteContext &ctx)
{
    // A table needs a column and a row to be one; what has none, or lacks the sizes or cells it says it has, is nothing to write.
    if (t.rows <= 0 || t.cols <= 0 || t.colW.size() < t.cols || t.rowH.size() < t.rows || t.cells.size() < qsizetype(t.rows) * t.cols) return;
    const int id = shapeNumber(ctx, t);
    w.writeStartElement(QStringLiteral("p:graphicFrame"));
    if (t.bwMode != BwMode::Auto || t.bwModeSet) w.writeAttribute(QStringLiteral("bwMode"), bwModeName(t.bwMode));
    w.writeStartElement(QStringLiteral("p:nvGraphicFramePr"));
    w.writeStartElement(QStringLiteral("p:cNvPr"));
    w.writeAttribute(QStringLiteral("id"), QString::number(id));
    w.writeAttribute(QStringLiteral("name"), t.name.isEmpty() ? QStringLiteral("Table %1").arg(id - 1) : dmlwrite::clean(t.name));
    if (!t.altText.isEmpty()) w.writeAttribute(QStringLiteral("descr"), dmlwrite::clean(t.altText));
    if (!t.altTitle.isEmpty()) w.writeAttribute(QStringLiteral("title"), dmlwrite::clean(t.altTitle));
    if (t.hidden) w.writeAttribute(QStringLiteral("hidden"), QStringLiteral("1"));
    if (t.decorative) dmlwrite::writeDecorative(w);
    w.writeEndElement();
    w.writeStartElement(QStringLiteral("p:cNvGraphicFramePr"));
    w.writeEmptyElement(QStringLiteral("a:graphicFrameLocks"));
    w.writeAttribute(QStringLiteral("noGrp"), QStringLiteral("1"));
    if (t.lockSize) w.writeAttribute(QStringLiteral("noChangeAspect"), QStringLiteral("1"));
    w.writeEndElement();
    w.writeStartElement(QStringLiteral("p:nvPr"));
    if (t.role.startsWith(QLatin1String("ph:"))) {
        const QStringList parts = t.role.split(QLatin1Char(':'));
        w.writeEmptyElement(QStringLiteral("p:ph"));
        if (parts.value(1) != QLatin1String("obj") && !parts.value(1).isEmpty()) w.writeAttribute(QStringLiteral("type"), parts.value(1));
        if (parts.value(2).toLongLong() > 0) w.writeAttribute(QStringLiteral("idx"), parts.value(2));
    }
    w.writeEndElement();
    w.writeEndElement();

    qint64 width = 0, height = 0;
    for (double v : t.colW) width += pointsToEmu(v);
    for (double v : t.rowH) height += pointsToEmu(v);
    w.writeStartElement(QStringLiteral("p:xfrm"));
    w.writeEmptyElement(QStringLiteral("a:off"));
    w.writeAttribute(QStringLiteral("x"), emu(t.rect.x()));
    w.writeAttribute(QStringLiteral("y"), emu(t.rect.y()));
    w.writeEmptyElement(QStringLiteral("a:ext"));
    w.writeAttribute(QStringLiteral("cx"), QString::number(width));
    w.writeAttribute(QStringLiteral("cy"), QString::number(height));
    w.writeEndElement();

    w.writeStartElement(QStringLiteral("a:graphic"));
    w.writeStartElement(QStringLiteral("a:graphicData"));
    w.writeAttribute(QStringLiteral("uri"), kTableUri);
    w.writeStartElement(QStringLiteral("a:tbl"));
    w.writeStartElement(QStringLiteral("a:tblPr"));
    if (t.header) w.writeAttribute(QStringLiteral("firstRow"), QStringLiteral("1"));
    if (t.totalRow) w.writeAttribute(QStringLiteral("lastRow"), QStringLiteral("1"));
    if (t.firstCol) w.writeAttribute(QStringLiteral("firstCol"), QStringLiteral("1"));
    if (t.lastCol) w.writeAttribute(QStringLiteral("lastCol"), QStringLiteral("1"));
    if (t.banded) w.writeAttribute(QStringLiteral("bandRow"), QStringLiteral("1"));
    if (t.bandedCols) w.writeAttribute(QStringLiteral("bandCol"), QStringLiteral("1"));
    if (!t.fill.isNone()) writeCellFill(w, t.fill, ctx);
    writeTableEffects(w, t, ctx);
    // Only a style the presentation program has by id (a GUID) can be named.
    static const QRegularExpression guid(QStringLiteral("^\\{[0-9A-Fa-f]{8}(-[0-9A-Fa-f]{4}){3}-[0-9A-Fa-f]{12}\\}$"));
    if (guid.match(t.format).hasMatch()) {
        w.writeStartElement(QStringLiteral("a:tableStyleId"));
        w.writeCharacters(t.format);
        w.writeEndElement();
    }
    w.writeEndElement();
    w.writeStartElement(QStringLiteral("a:tblGrid"));
    for (double v : t.colW) {
        w.writeEmptyElement(QStringLiteral("a:gridCol"));
        w.writeAttribute(QStringLiteral("w"), emu(v));
    }
    w.writeEndElement();

    // The cell a covered one is under, to tell merged across from merged down.
    std::vector<QPoint> origin(size_t(t.rows) * t.cols, QPoint(-1, -1));
    for (int r = 0; r < t.rows; ++r)
        for (int c = 0; c < t.cols; ++c) {
            const TableCell &cell = t.cell(r, c);
            if (cell.covered) continue;
            for (int rr = r; rr < std::min(t.rows, r + cell.rowSpan); ++rr)
                for (int cc = c; cc < std::min(t.cols, c + cell.colSpan); ++cc) origin[size_t(rr) * t.cols + cc] = QPoint(c, r);
        }

    for (int r = 0; r < t.rows; ++r) {
        w.writeStartElement(QStringLiteral("a:tr"));
        w.writeAttribute(QStringLiteral("h"), emu(t.rowH[r]));
        for (int c = 0; c < t.cols; ++c) {
            const TableCell &cell = t.cell(r, c);
            w.writeStartElement(QStringLiteral("a:tc"));
            if (!cell.covered) {
                if (cell.colSpan > 1) w.writeAttribute(QStringLiteral("gridSpan"), QString::number(cell.colSpan));
                if (cell.rowSpan > 1) w.writeAttribute(QStringLiteral("rowSpan"), QString::number(cell.rowSpan));
            } else {
                const QPoint from = origin[size_t(r) * t.cols + c];
                if (from.x() < c) w.writeAttribute(QStringLiteral("hMerge"), QStringLiteral("1"));
                if (from.y() < r) w.writeAttribute(QStringLiteral("vMerge"), QStringLiteral("1"));
            }
            w.writeStartElement(QStringLiteral("a:txBody"));
            w.writeEmptyElement(QStringLiteral("a:bodyPr"));
            w.writeEmptyElement(QStringLiteral("a:lstStyle"));
            const QTextDocument *doc = ctx.storyDoc && !cell.storyId.isEmpty() ? ctx.storyDoc(cell.storyId) : nullptr;
            if (doc) writeParagraphs(w, doc, ctx);
            else w.writeEmptyElement(QStringLiteral("a:p"));
            w.writeEndElement();
            w.writeStartElement(QStringLiteral("a:tcPr"));
            if (!cell.covered) {
                w.writeAttribute(QStringLiteral("marL"), emu(cell.margins.left()));
                w.writeAttribute(QStringLiteral("marR"), emu(cell.margins.right()));
                w.writeAttribute(QStringLiteral("marT"), emu(cell.margins.top()));
                w.writeAttribute(QStringLiteral("marB"), emu(cell.margins.bottom()));
                if (cell.vertical) w.writeAttribute(QStringLiteral("vert"), QStringLiteral("vert"));
                if (cell.valign != VAlign::Top) w.writeAttribute(QStringLiteral("anchor"), cell.valign == VAlign::Middle ? QStringLiteral("ctr") : QStringLiteral("b"));
                writeCellLine(w, QStringLiteral("a:lnL"), cell.border.left, ctx);
                writeCellLine(w, QStringLiteral("a:lnR"), cell.border.right, ctx);
                writeCellLine(w, QStringLiteral("a:lnT"), cell.border.top, ctx);
                writeCellLine(w, QStringLiteral("a:lnB"), cell.border.bottom, ctx);
                if (cell.diagonal == 1) writeCellLine(w, QStringLiteral("a:lnTlToBr"), cell.diagonalLine, ctx);
                if (cell.diagonal == 2) writeCellLine(w, QStringLiteral("a:lnBlToTr"), cell.diagonalLine, ctx);
                if (!cell.keptCell3D.isEmpty()) writeKeptMarkup(w, cell.keptCell3D);
                writeCellFill(w, cell.fill, ctx);
            }
            w.writeEndElement();
            w.writeEndElement();
        }
        w.writeEndElement();
    }
    w.writeEndElement();   // a:tbl
    w.writeEndElement();   // a:graphicData
    w.writeEndElement();   // a:graphic
    w.writeEndElement();   // p:graphicFrame
}

} // namespace jp::office
