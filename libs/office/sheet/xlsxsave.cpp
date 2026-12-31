// Saving a workbook as the old file with only what changed put in anew: see xlsxsave.h.

#include "sheet/proofingext.h"
#include "sheet/xlsxsave.h"
#include "office/macroparts.h"
#include "office/freeid.h"

#include "office/diagram.h"

#include "sheet/hfpictures.h"
#include "sheet/notes.h"
#include "sheet/threadsave.h"

#include <functional>
#include "io/zip.h"
#include "io/zipindex.h"
#include "sheet/pivot.h"
#include "sheet/structsave.h"
#include "sheet/xlsxbase.h"
#include "sheet/blankbook.h"
#include "sheet/drawingadd.h"
#include "sheet/xmlscan.h"

#include <QCoreApplication>
#include <QBuffer>
#include <QDir>
#include <QDomDocument>
#include <QDomElement>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include "sheet/fonttext.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <set>
#include <map>
#include <tuple>

namespace jp::office::sheet {

namespace {

// The cells of the other workbook a link part keeps (its sheetDataSet), with these put in: a cell that is there gets the new value, one that is not is added in its place. False when the part is
// not one this can change (another kind of link, or too big).
bool patchExternalLinkValues(const QByteArray &xml, const std::vector<SaveChanges::ExternalCachedCell> &cells, QByteArray *out)
{
    constexpr int kMostDepth = 32;
    if (xml.size() > (32 << 20) || xml.count('<') > 2000000 || pivotXmlDepth(xml, kMostDepth) > kMostDepth) return false;
    QDomDocument doc;
    if (!doc.setContent(xml)) return false;
    QDomElement root = doc.documentElement();
    QDomElement book;
    for (QDomElement e = root.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
        if (e.tagName() == QLatin1String("externalBook") || e.tagName().endsWith(QLatin1String(":externalBook"))) book = e;
    if (book.isNull()) return false;
    auto child = [](const QDomElement &parent, const char *name) {
        for (QDomElement e = parent.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
            if (e.tagName() == QLatin1String(name) || e.tagName().endsWith(QLatin1Char(':') + QString::fromLatin1(name))) return e;
        return QDomElement();
    };
    const QString prefix = book.tagName().contains(QLatin1Char(':')) ? book.tagName().section(QLatin1Char(':'), 0, 0) + QLatin1Char(':') : QString();
    QDomElement names = child(book, "sheetNames");
    if (names.isNull()) {
        names = doc.createElement(prefix + QStringLiteral("sheetNames"));
        book.insertBefore(names, book.firstChild());
    }
    QStringList sheetNames;
    for (QDomElement e = names.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) sheetNames << e.attribute(QStringLiteral("val"));
    QDomElement set = child(book, "sheetDataSet");
    if (set.isNull()) {
        set = doc.createElement(prefix + QStringLiteral("sheetDataSet"));
        // (the schema has the set after sheetNames and definedNames, and before an extension list)
        const QDomElement ext = child(book, "extLst");
        if (ext.isNull()) book.appendChild(set);
        else book.insertBefore(set, ext);
    }
    // what the part has, found once: each sheet's data, each row, and each cell, by their places (a cell is put in order among those of its row)
    QHash<QString, int> idOfName;
    for (int i = 0; i < sheetNames.size(); ++i) idOfName.insert(sheetNames[i].toCaseFolded(), i);
    std::map<int, QDomElement> datas;
    std::map<std::pair<int, quint32>, QDomElement> rows;
    std::map<std::tuple<int, quint32, quint32>, QDomElement> cellsAt;
    for (QDomElement d = set.firstChildElement(); !d.isNull(); d = d.nextSiblingElement()) {
        const int id = d.attribute(QStringLiteral("sheetId")).toInt();
        datas[id] = d;
        for (QDomElement r = d.firstChildElement(); !r.isNull(); r = r.nextSiblingElement()) {
            const quint32 rn = r.attribute(QStringLiteral("r")).toUInt();
            rows[{id, rn}] = r;
            for (QDomElement e = r.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
                quint32 rr = 0, cl = 0;
                if (parseCellRef(e.attribute(QStringLiteral("r")), &rr, &cl)) cellsAt[{id, rn, cl}] = e;
            }
        }
    }
    for (const SaveChanges::ExternalCachedCell &c : cells) {
        int id = idOfName.value(c.sheet.toCaseFolded(), -1);
        if (id < 0) {
            // (a sheet the formulas name that the link does not list is added at the end of the list: the places of the others stay)
            if (sheetNames.size() >= 10000) continue;
            QDomElement added = doc.createElement(prefix + QStringLiteral("sheetName"));
            added.setAttribute(QStringLiteral("val"), c.sheet);
            names.appendChild(added);
            sheetNames << c.sheet;
            id = int(sheetNames.size()) - 1;
            idOfName.insert(c.sheet.toCaseFolded(), id);
        }
        auto dataIt = datas.find(id);
        if (dataIt == datas.end()) {
            QDomElement data = doc.createElement(prefix + QStringLiteral("sheetData"));
            data.setAttribute(QStringLiteral("sheetId"), QString::number(id));
            const auto next = datas.upper_bound(id);
            if (next == datas.end()) set.appendChild(data);
            else set.insertBefore(data, next->second);
            dataIt = datas.emplace(id, data).first;
        }
        QDomElement data = dataIt->second;
        const quint32 rn = c.row + 1;
        auto rowIt = rows.find({id, rn});
        if (rowIt == rows.end()) {
            QDomElement row = doc.createElement(prefix + QStringLiteral("row"));
            row.setAttribute(QStringLiteral("r"), QString::number(rn));
            const auto next = rows.upper_bound({id, rn});
            if (next == rows.end() || next->first.first != id) data.appendChild(row);
            else data.insertBefore(row, next->second);
            rowIt = rows.emplace(std::make_pair(id, rn), row).first;
        }
        QDomElement row = rowIt->second;
        auto cellIt = cellsAt.find({id, rn, c.col});
        if (cellIt == cellsAt.end()) {
            QDomElement cell = doc.createElement(prefix + QStringLiteral("cell"));
            cell.setAttribute(QStringLiteral("r"), cellName(c.row, c.col));
            const auto next = cellsAt.upper_bound({id, rn, c.col});
            if (next == cellsAt.end() || std::get<0>(next->first) != id || std::get<1>(next->first) != rn) row.appendChild(cell);
            else row.insertBefore(cell, next->second);
            cellIt = cellsAt.emplace(std::make_tuple(id, rn, c.col), cell).first;
        }
        QDomElement cell = cellIt->second;
        while (cell.hasChildNodes()) cell.removeChild(cell.firstChild());
        const char *type = c.kind == 's' ? "str" : c.kind == 'b' ? "b" : c.kind == 'e' ? "e" : "n";
        if (c.kind == 'n') cell.removeAttribute(QStringLiteral("t"));
        else cell.setAttribute(QStringLiteral("t"), QLatin1String(type));
        QDomElement v = doc.createElement(prefix + QStringLiteral("v"));
        v.appendChild(doc.createTextNode(c.kind == 'n' || c.kind == 'b' ? QString::number(c.number, 'g', 17) : c.text));
        cell.appendChild(v);
    }
    *out = doc.toByteArray(-1);
    return true;
}


using xmlscan::Tag;


bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// A name the way two spellings of one entry compare equal: slashes, no leading slash, lower case.
QString plain(const QString &name)
{
    QString n = name;
    n.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (n.startsWith(QLatin1Char('/'))) n.remove(0, 1);
    return n.toLower();
}

// Sets an attribute in a tag's bytes (a start tag, `<xf ...>` or `<xf .../>`): its value replaced, or the attribute put in before the end of the tag.
void setAttribute(QByteArray *tag, const char *name, const QByteArray &value)
{
    qsizetype vs = 0, ve = 0;
    if (xmlscan::attributeValue(*tag, name, &vs, &ve)) {
        tag->replace(vs, ve - vs, value);
        return;
    }
    qsizetype at = tag->size() - 1;   // the ">"
    if (at > 0 && (*tag)[at - 1] == '/') --at;
    tag->insert(at, QByteArray(" ") + name + "=\"" + value + "\"");
}

// The first start tag of an element with the local name (anywhere); false if there is none.
bool findStart(const QByteArray &xml, QByteArrayView local, Tag *tag, qsizetype from = 0)
{
    qsizetype pos = from;
    while (xmlscan::nextTag(xml, pos, tag)) {
        pos = tag->end;
        if (!tag->closing && tag->local == local) return true;
    }
    return false;
}

// The close tag that matches a start tag of the same local name (no element of that name is nested in the ones this is used for); false if there is none.
bool findEnd(const QByteArray &xml, const Tag &start, Tag *close)
{
    qsizetype pos = start.end;
    while (xmlscan::nextTag(xml, pos, close)) {
        pos = close->end;
        if (close->closing && close->local == start.local) return true;
    }
    return false;
}

QByteArray prefixOfRoot(const QByteArray &xml)
{
    Tag t;
    return xmlscan::nextTag(xml, 0, &t) && !t.closing ? QByteArray(xmlscan::prefixOf(t.name)) : QByteArray();
}

void addToCount(QByteArray *tag, const char *name, qint64 more)
{
    qsizetype vs = 0, ve = 0;
    if (!xmlscan::attributeValue(*tag, name, &vs, &ve)) return;
    bool ok = false;
    const qint64 now = tag->mid(vs, ve - vs).toLongLong(&ok);
    if (ok) tag->replace(vs, ve - vs, QByteArray::number(now + more));
}

} // namespace

// ---- the shared strings

bool patchSharedStrings(const QByteArray &xml, const QStringList &added, QByteArray *out, QString *error)
{
    Tag root;
    if (!findStart(xml, "sst", &root)) {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Save", "The shared strings part is not in the form this program changes.");
        return false;
    }
    const QByteArray p(xmlscan::prefixOf(root.name));
    QByteArray items;
    for (const QString &s : added) {
        const bool preserve = !s.isEmpty() && (s.front().isSpace() || s.back().isSpace() || s.contains(QLatin1Char('\n')) || s.contains(QLatin1Char('\t')) || s.contains(QLatin1String("  ")));
        items += "<" + p + "si><" + p + "t" + (preserve ? " xml:space=\"preserve\"" : "") + ">" + xmlscan::escapeText(s) + "</" + p + "t></" + p + "si>";
    }
    QByteArray rootTag = xml.mid(root.start, root.end - root.start);
    addToCount(&rootTag, "uniqueCount", added.size());
    addToCount(&rootTag, "count", added.size());
    if (root.selfClosing) {
        rootTag.chop(2);
        while (!rootTag.isEmpty() && isSpace(rootTag.back())) rootTag.chop(1);
        *out = xml.left(root.start) + rootTag + ">" + items + "</" + p + "sst>" + xml.mid(root.end);
        return true;
    }
    const QByteArray closeTag = "</" + p + "sst>";
    const qsizetype close = xml.lastIndexOf(closeTag);
    if (close < root.end) {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Save", "The shared strings part is not in the form this program changes.");
        return false;
    }
    *out = xml.left(root.start) + rootTag + xml.mid(root.end, close - root.end) + items + xml.mid(close);
    return true;
}

// ---- the styles

namespace {

// The XML with a prefix put in front of every element name (a styles part whose elements have one).
QByteArray prefixed(const QByteArray &xml, const QByteArray &prefix)
{
    if (prefix.isEmpty()) return xml;
    QByteArray out;
    out.reserve(xml.size() + xml.size() / 8);
    for (qsizetype i = 0; i < xml.size(); ++i) {
        out += xml[i];
        if (xml[i] == '<' && i + 1 < xml.size()) {
            if (xml[i + 1] == '/') {
                out += '/';
                ++i;
            }
            out += prefix;   // (a prefix as xmlscan::prefixOf gives it has its colon)
        }
    }
    return out;
}

// Removes an attribute from a start tag.
void removeAttr(QByteArray *tag, const char *name)
{
    qsizetype vs = 0, ve = 0;
    if (!xmlscan::attributeValue(*tag, name, &vs, &ve)) return;
    qsizetype n = vs - 2;   // before the quote, the "="
    while (n >= 0 && isSpace((*tag)[n])) --n;
    if (n >= 0 && (*tag)[n] == '=') --n;
    while (n >= 0 && isSpace((*tag)[n])) --n;
    qsizetype nameStart = n;
    while (nameStart > 0 && !isSpace((*tag)[nameStart - 1])) --nameStart;
    qsizetype a = nameStart;
    while (a > 0 && isSpace((*tag)[a - 1])) --a;
    tag->remove(a, ve + 1 - a);
}

// An attribute set to a value, or taken away when the value is empty.
void setOrRemove(QByteArray *tag, const char *name, const QByteArray &value)
{
    if (value.isEmpty()) removeAttr(tag, name);
    else setAttribute(tag, name, value);
}

const char *horizontalText(HAlign a)
{
    switch (a) {
    case HAlign::Left: return "left";
    case HAlign::Center: return "center";
    case HAlign::Right: return "right";
    case HAlign::Fill: return "fill";
    case HAlign::Justify: return "justify";
    case HAlign::CenterContinuous: return "centerContinuous";
    case HAlign::Distributed: return "distributed";
    default: return "";
    }
}

const char *verticalText(VAlign a)
{
    switch (a) {
    case VAlign::Center: return "center";
    case VAlign::Top: return "top";
    case VAlign::Justify: return "justify";
    case VAlign::Distributed: return "distributed";
    default: return "";
    }
}

// A raw xf element made to be `f`: its attributes (the places of the number format, font, fill, and border, the style it follows) and its alignment and protection children, with
// anything else the file said of it (an extension, an attribute this program does not know) kept.
bool xfMadeInto(const QByteArray &raw, const CellFormat &f, const QByteArray &prefix, QByteArray *out)
{
    Tag open;
    if (!xmlscan::nextTag(raw, 0, &open) || open.closing) return false;
    QByteArray tag = raw.left(open.end);
    const bool selfClosing = open.selfClosing;
    if (selfClosing) {
        tag.chop(2);
        while (!tag.isEmpty() && isSpace(tag.back())) tag.chop(1);
        tag += ">";
    }
    setAttribute(&tag, "numFmtId", QByteArray::number(f.numFmtId));
    setAttribute(&tag, "fontId", QByteArray::number(f.font));
    setAttribute(&tag, "fillId", QByteArray::number(f.fill));
    setAttribute(&tag, "borderId", QByteArray::number(f.border));
    setAttribute(&tag, "xfId", QByteArray::number(f.xfId));
    for (const char *apply : {"applyNumberFormat", "applyFont", "applyFill", "applyBorder", "applyAlignment", "applyProtection"}) setAttribute(&tag, apply, "1");
    setOrRemove(&tag, "quotePrefix", f.quotePrefix ? "1" : "");
    // the children: those that are not the alignment and protection are kept
    QByteArray alignment, protection, others;
    if (!selfClosing) {
        const qsizetype innerStart = open.end;
        qsizetype innerEnd = raw.lastIndexOf("</");
        if (innerEnd < innerStart) innerEnd = raw.size();
        const QByteArray inner = raw.mid(innerStart, innerEnd - innerStart);
        qsizetype pos = 0;
        Tag t;
        int depth = 0;
        qsizetype keepFrom = 0;
        while (xmlscan::nextTag(inner, pos, &t)) {
            pos = t.end;
            if (t.closing) {
                --depth;
                continue;
            }
            if (depth == 0 && (t.local == "alignment" || t.local == "protection")) {
                qsizetype end = t.end;
                if (!t.selfClosing) {
                    Tag close;
                    if (!findEnd(inner, t, &close)) return false;
                    end = close.end;
                }
                others += inner.mid(keepFrom, t.start - keepFrom);
                (t.local == "alignment" ? alignment : protection) = inner.mid(t.start, end - t.start);
                keepFrom = end;
                pos = end;
                continue;
            }
            if (!t.selfClosing) ++depth;
        }
        others += inner.mid(keepFrom);
    }
    // the alignment: the attributes this program knows are set to the format's, the others stay
    QByteArray al = alignment.isEmpty() ? QByteArray("<alignment/>") : alignment;
    Tag alTag;
    if (!xmlscan::nextTag(al, 0, &alTag)) return false;
    QByteArray alOpen = al.left(alTag.end);
    if (alTag.selfClosing) {
        alOpen.chop(2);
        while (!alOpen.isEmpty() && isSpace(alOpen.back())) alOpen.chop(1);
        alOpen += "/>";
    }
    setOrRemove(&alOpen, "horizontal", horizontalText(f.horizontal));
    setOrRemove(&alOpen, "vertical", verticalText(f.vertical));
    setOrRemove(&alOpen, "textRotation", f.rotation ? QByteArray::number(f.rotation) : QByteArray());
    setOrRemove(&alOpen, "wrapText", f.wrap ? "1" : "");
    setOrRemove(&alOpen, "indent", f.indent ? QByteArray::number(f.indent) : QByteArray());
    setOrRemove(&alOpen, "shrinkToFit", f.shrink ? "1" : "");
    setOrRemove(&alOpen, "readingOrder", f.readingOrder ? QByteArray::number(f.readingOrder) : QByteArray());
    QByteArray alignmentNow = alTag.selfClosing ? alOpen : alOpen + al.mid(alTag.end);
    // (an alignment that says nothing is left out)
    Tag check;
    xmlscan::nextTag(alignmentNow, 0, &check);
    {
        QByteArray bare = alOpen;
        bare.replace("<alignment", "").replace("/>", "").replace(">", "");
        if (bare.trimmed().isEmpty() && alTag.selfClosing) alignmentNow.clear();
    }
    QByteArray protectionNow;
    if (!f.locked || f.formulaHidden || !protection.isEmpty()) {
        QByteArray pr = protection.isEmpty() ? QByteArray("<protection/>") : protection;
        Tag prTag;
        if (!xmlscan::nextTag(pr, 0, &prTag)) return false;
        QByteArray prOpen = pr.left(prTag.end);
        if (prTag.selfClosing) {
            prOpen.chop(2);
            while (!prOpen.isEmpty() && isSpace(prOpen.back())) prOpen.chop(1);
            prOpen += "/>";
        }
        setOrRemove(&prOpen, "locked", f.locked ? "" : "0");
        setOrRemove(&prOpen, "hidden", f.formulaHidden ? "1" : "");
        protectionNow = prTag.selfClosing ? prOpen : prOpen + pr.mid(prTag.end);
    }
    const QByteArray inner = alignmentNow + protectionNow + withProofingExtension(others, proofingExtensionXml(f, prefix), prefix);
    if (inner.isEmpty()) {
        tag.chop(1);
        *out = tag + "/>";
    } else {
        *out = tag + inner + QByteArray("</") + prefix + "xf>";
    }
    return true;
}

// The container (an element that holds a list) with `n` items put at its end and its count raised; false if it is not in the part.
bool appendToList(QByteArray *xml, const char *container, const QByteArray &items, qint64 n)
{
    if (n <= 0) return true;
    Tag open;
    if (!findStart(*xml, container, &open)) return false;
    QByteArray openTag = xml->mid(open.start, open.end - open.start);
    addToCount(&openTag, "count", n);
    if (open.selfClosing) {
        const QByteArray p(xmlscan::prefixOf(open.name));
        openTag.chop(2);
        while (!openTag.isEmpty() && isSpace(openTag.back())) openTag.chop(1);
        *xml = xml->left(open.start) + openTag + ">" + items + "</" + p + container + ">" + xml->mid(open.end);
        return true;
    }
    Tag close;
    if (!findEnd(*xml, open, &close)) return false;
    *xml = xml->left(open.start) + openTag + xml->mid(open.end, close.start - open.end) + items + xml->mid(close.start);
    return true;
}


// The elements that are directly inside an element: its local name and where it is in `xml` ([start, end)). `from` is just after the element's start tag.
struct ChildAt {
    QByteArray local;
    qsizetype start = 0, end = 0;
};

std::vector<ChildAt> childrenAfter(const QByteArray &xml, qsizetype from)
{
    std::vector<ChildAt> out;
    Tag t;
    qsizetype pos = from, childStart = 0;
    QByteArray childLocal;
    int depth = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (depth == 0) break;
            if (--depth == 0) out.push_back({childLocal, childStart, t.end});
            continue;
        }
        if (depth == 0) {
            childStart = t.start;
            childLocal = QByteArray(t.local);
            if (t.selfClosing) {
                out.push_back({childLocal, childStart, t.end});
                continue;
            }
        }
        if (!t.selfClosing) ++depth;
    }
    return out;
}

// The number a number format of a differential format is given: the one the file already has the same code under, else one above every number the file uses (a differential format
// writes its code with its number, and the number must not name another code).
class DxfNumberFormats {
public:
    DxfNumberFormats(const QByteArray &styles, const SaveChanges &changes)
    {
        Tag t;
        qsizetype pos = 0;
        while (xmlscan::nextTag(styles, pos, &t)) {
            pos = t.end;
            if (t.closing) continue;
            const QByteArrayView tag = QByteArrayView(styles).mid(t.start, t.end - t.start);
            bool has = false;
            const QByteArrayView id = xmlscan::attribute(tag, "numFmtId", &has);
            if (!has) continue;
            bool ok = false;
            const int n = QByteArray(id).toInt(&ok);
            if (!ok) continue;
            m_next = std::max(m_next, n + 1);
            bool coded = false;
            const QByteArrayView code = xmlscan::attribute(tag, "formatCode", &coded);
            if (t.local == "numFmt" && coded) m_byCode.emplace(QByteArray(code), n);
        }
        for (const auto &f : changes.newNumberFormats) {
            m_next = std::max(m_next, int(f.id) + 1);
            m_byCode.emplace(xmlscan::escapeAttribute(f.code), int(f.id));
        }
    }
    int idFor(const QString &code)
    {
        const QByteArray written = xmlscan::escapeAttribute(code);
        const auto known = m_byCode.find(written);
        if (known != m_byCode.end()) return known->second;
        m_byCode.emplace(written, m_next);
        return m_next++;
    }

private:
    int m_next = 164;
    std::map<QByteArray, int> m_byCode;
};

QByteArray dxfFontPieces(const DifferentialFormat &d, bool color)
{
    QByteArray underline;
    if (d.underline) {
        switch (*d.underline) {
        case Underline::None: underline = "<u val=\"none\"/>"; break;
        case Underline::Single: underline = "<u/>"; break;
        case Underline::Double: underline = "<u val=\"double\"/>"; break;
        case Underline::SingleAccounting: underline = "<u val=\"singleAccounting\"/>"; break;
        case Underline::DoubleAccounting: underline = "<u val=\"doubleAccounting\"/>"; break;
        }
    }
    if (color) return d.fontColor.isSet() ? colorXml("color", d.fontColor) : QByteArray();
    return QByteArray(d.bold ? (*d.bold ? "<b/>" : "<b val=\"0\"/>") : "") + QByteArray(d.italic ? (*d.italic ? "<i/>" : "<i val=\"0\"/>") : "")
           + QByteArray(d.strike ? (*d.strike ? "<strike/>" : "<strike val=\"0\"/>") : "") + underline;
}

QByteArray dxfFillElement(const DifferentialFormat &d)
{
    if (!d.hasFill) return QByteArray();
    if (d.fill.pattern != PatternKind::None && d.fill.pattern != PatternKind::Solid && !d.fill.gradient) return fillXml(d.fill);
    const ColorSpec &c = d.fill.bg.isSet() ? d.fill.bg : d.fill.fg;
    if (!c.isSet()) return QByteArray();   // (a solid fill with no color would be written as a fill of nothing)
    return "<fill><patternFill patternType=\"solid\">" + colorXml("fgColor", c) + colorXml("bgColor", c) + "</patternFill></fill>";
}

DifferentialFormat onlyFont(const DifferentialFormat &d)
{
    DifferentialFormat o;
    o.bold = d.bold;
    o.italic = d.italic;
    o.strike = d.strike;
    o.underline = d.underline;
    o.fontColor = d.fontColor;
    return o;
}
DifferentialFormat onlyFill(const DifferentialFormat &d)
{
    DifferentialFormat o;
    o.hasFill = d.hasFill;
    o.fill = d.fill;
    return o;
}
DifferentialFormat onlyBorder(const DifferentialFormat &d)
{
    DifferentialFormat o;
    o.hasBorder = d.hasBorder;
    o.border = d.border;
    return o;
}
DifferentialFormat onlyNumber(const DifferentialFormat &d)
{
    DifferentialFormat o;
    o.numberFormat = d.numberFormat;
    return o;
}

// An element's start tag as an opening tag (a self-closing one is opened), and the elements inside it.
bool openedElement(const QByteArray &raw, QByteArray *openTag, std::vector<ChildAt> *kids)
{
    Tag open;
    if (!xmlscan::nextTag(raw, 0, &open) || open.closing) return false;
    *openTag = raw.left(open.end);
    kids->clear();
    if (open.selfClosing) {
        openTag->chop(2);
        while (!openTag->isEmpty() && isSpace(openTag->back())) openTag->chop(1);
        *openTag += ">";
    } else {
        *kids = childrenAfter(raw, open.end);
    }
    return true;
}

// The differential format `d` written as the file's own element `raw` made to be it: only the parts that differ from `base` (what the model held of the element) are changed; everything
// else the element says (a gradient, a font's name and size, an alignment, a protection, an extension) stays as it was. False when the element cannot be read.
bool carriedDxf(const QByteArray &raw, const DifferentialFormat &d, const DifferentialFormat &base, const QByteArray &p, DxfNumberFormats *numbers, QByteArray *out)
{
    QByteArray openTag;
    std::vector<ChildAt> kids;
    if (!openedElement(raw, &openTag, &kids)) return false;
    QByteArray font, number, fill, alignment, border, protection, extension, others;
    for (const ChildAt &k : kids) {
        const QByteArray bytes = raw.mid(k.start, k.end - k.start);
        QByteArray &slot = k.local == "font" ? font : k.local == "numFmt" ? number : k.local == "fill" ? fill : k.local == "alignment" ? alignment : k.local == "border" ? border
                           : k.local == "protection" ? protection : k.local == "extLst" ? extension : others;
        slot += bytes;
    }
    if (!sameDifferentialLook(onlyFont(d), onlyFont(base))) {
        // (each of the box's font settings that the person changed is taken out and put in again as it is now, in the order the standard lists the font's settings; the others stay where they are)
        QByteArray fontTag = "<" + p + "font>";
        std::vector<ChildAt> inside;
        if (!font.isEmpty()) openedElement(font, &fontTag, &inside);
        const QByteArray order[] = {"b", "i", "strike", "condense", "extend", "outline", "shadow", "u", "vertAlign", "sz", "color", "name", "family", "charset", "scheme"};
        auto rank = [&](const QByteArray &local) {
            for (size_t i = 0; i < std::size(order); ++i)
                if (order[i] == local) return int(i);
            return 99;
        };
        const bool boldChanged = d.bold != base.bold, italicChanged = d.italic != base.italic, strikeChanged = d.strike != base.strike, underlineChanged = d.underline != base.underline;
        const bool colorChanged = d.fontColor != base.fontColor;
        auto changed = [&](const QByteArray &local) {
            return (local == "b" && boldChanged) || (local == "i" && italicChanged) || (local == "strike" && strikeChanged) || (local == "u" && underlineChanged) || (local == "color" && colorChanged);
        };
        std::vector<std::pair<int, QByteArray>> parts;   // (the rank of each element, and its bytes)
        for (const ChildAt &c : inside)
            if (!changed(c.local)) parts.push_back({rank(c.local), font.mid(c.start, c.end - c.start)});
        auto put = [&](const char *local, bool isChanged, const QByteArray &piece) {
            if (!isChanged || piece.isEmpty()) return;
            const int mine = rank(local);
            size_t at = 0;
            while (at < parts.size() && parts[at].first <= mine) ++at;
            parts.insert(parts.begin() + at, {mine, prefixed(piece, p)});
        };
        auto style = [&](const char *local) {
            const QByteArray all = dxfFontPieces(d, false);
            QByteArray one;
            Tag t;
            qsizetype pos = 0;
            while (xmlscan::nextTag(all, pos, &t)) {
                pos = t.end;
                if (t.local == local) one = all.mid(t.start, t.end - t.start);
            }
            return one;
        };
        put("b", boldChanged, style("b"));
        put("i", italicChanged, style("i"));
        put("strike", strikeChanged, style("strike"));
        put("u", underlineChanged, style("u"));
        put("color", colorChanged, dxfFontPieces(d, true));
        QByteArray inner;
        for (const auto &part : parts) inner += part.second;
        font = inner.isEmpty() ? QByteArray() : fontTag + inner + "</" + p + "font>";
    }
    if (!sameDifferentialLook(onlyNumber(d), onlyNumber(base)))
        number = d.numberFormat ? "<" + p + "numFmt numFmtId=\"" + QByteArray::number(numbers->idFor(*d.numberFormat)) + "\" formatCode=\"" + xmlscan::escapeAttribute(*d.numberFormat) + "\"/>" : QByteArray();
    if (!sameDifferentialLook(onlyFill(d), onlyFill(base))) fill = prefixed(dxfFillElement(d), p);
    if (!sameDifferentialLook(onlyBorder(d), onlyBorder(base))) {
        // (the lines inside a range of cells are not the box's: they stay)
        QByteArray inside;
        std::vector<ChildAt> sides;
        QByteArray borderTag;
        if (!border.isEmpty() && openedElement(border, &borderTag, &sides))
            for (const ChildAt &c : sides)
                if (c.local == "vertical" || c.local == "horizontal") inside += border.mid(c.start, c.end - c.start);
        border.clear();
        if (d.hasBorder) {
            QByteArray made = prefixed(borderXml(d.border), p);
            const QByteArray close = "</" + p + "border>";
            if (made.endsWith(close)) made.insert(made.size() - close.size(), inside);
            border = made;
        }
    }
    *out = openTag + font + number + fill + alignment + border + protection + extension + others + "</" + p + "dxf>";
    return true;
}

// A differential format as the model holds it, written whole.
QByteArray freshDxf(const DifferentialFormat &d, const QByteArray &p, DxfNumberFormats *numbers)
{
    QByteArray one = "<dxf>";
    if (d.fontColor.isSet() || d.bold || d.italic || d.strike || d.underline) one += "<font>" + dxfFontPieces(d, false) + dxfFontPieces(d, true) + "</font>";
    if (d.numberFormat) one += "<numFmt numFmtId=\"" + QByteArray::number(numbers->idFor(*d.numberFormat)) + "\" formatCode=\"" + xmlscan::escapeAttribute(*d.numberFormat) + "\"/>";
    one += dxfFillElement(d);
    if (d.hasBorder) one += borderXml(d.border);
    one += "</dxf>";
    return prefixed(one, p);
}
} // namespace

QByteArray differentialFormatXml(const DifferentialFormat &d, int numberFormatId)
{
    QByteArray one = "<dxf>";
    if (d.fontColor.isSet() || d.bold || d.italic || d.strike || d.underline) one += "<font>" + dxfFontPieces(d, false) + dxfFontPieces(d, true) + "</font>";
    if (d.numberFormat) one += "<numFmt numFmtId=\"" + QByteArray::number(numberFormatId) + "\" formatCode=\"" + xmlscan::escapeAttribute(*d.numberFormat) + "\"/>";
    one += dxfFillElement(d);
    if (d.hasBorder) one += borderXml(d.border);
    return one + "</dxf>";
}

// The items added to the list `name` of a styles part (fonts, fills, or borders). A part with no such list has one made, in the place the format has it: after the lists before it and
// before what follows. (What a new list must begin with, the plain font, the plain border, or the two fills the format keeps for itself, is among the items: the workbook made them first.)
static bool appendOrMakeList(QByteArray *result, const Tag &root, const QByteArray &p, const char *name, const QByteArray &items, qsizetype count)
{
    Tag list;
    if (findStart(*result, name, &list, root.end)) return appendToList(result, name, items, count);
    static const char *const order[] = {"numFmts", "fonts", "fills", "borders", "cellStyleXfs", "cellXfs", "cellStyles", "dxfs", "tableStyles", "colors", "extLst"};
    qsizetype insertAt = -1;
    bool after = false;
    for (const char *other : order) {
        if (qstrcmp(other, name) == 0) {
            after = true;
            continue;
        }
        Tag at;
        if (after && findStart(*result, other, &at, root.end)) insertAt = insertAt < 0 ? at.start : std::min<qsizetype>(insertAt, at.start);
    }
    if (insertAt < 0) {
        Tag close;
        if (!findEnd(*result, root, &close)) return false;
        insertAt = close.start;
    }
    const QByteArray n(name);
    *result = result->left(insertAt) + "<" + p + n + " count=\"" + QByteArray::number(count) + "\">" + items + "</" + p + n + ">" + result->mid(insertAt);
    return true;
}

// The formats of the list `name` (cellStyleXfs or cellXfs) at the places given, made to be those looks where they stand: what the file says of each besides its look, an attribute or an
// extension of another program, stays.
static bool remakeFormats(QByteArray *part, const Tag &root, const QByteArray &p, const char *name, const std::map<quint32, CellFormat> &looks)
{
    Tag open, close;
    if (!findStart(*part, name, &open, root.end) || open.selfClosing || !findEnd(*part, open, &close)) return false;
    const QByteArray inner = part->mid(open.end, close.start - open.end);
    QByteArray rebuilt;
    qsizetype pos = 0;
    quint32 index = 0;
    for (;;) {
        Tag xf;
        if (!xmlscan::nextTag(inner, pos, &xf)) break;
        if (xf.local != "xf" || xf.closing) {
            rebuilt += inner.mid(pos, xf.end - pos);
            pos = xf.end;
            continue;
        }
        Tag xfEnd = xf;
        if (!xf.selfClosing && !findEnd(inner, xf, &xfEnd)) return false;
        const qsizetype stop = xf.selfClosing ? xf.end : xfEnd.end;
        QByteArray element = inner.mid(xf.start, stop - xf.start);
        if (const auto look = looks.find(index); look != looks.end()) {
            QByteArray made;
            if (!xfMadeInto(element, look->second, p, &made)) return false;
            element = made;
        }
        rebuilt += inner.mid(pos, xf.start - pos) + element;
        pos = stop;
        ++index;
    }
    rebuilt += inner.mid(pos);
    *part = part->left(open.end) + rebuilt + part->mid(close.start);
    return true;
}

// The fonts of the list `open` starts, in their order. They are the ones the list itself has, as the reader counts them: a font inside another element of the list is not of the list.
static std::vector<ChildAt> fontsOfList(const QByteArray &part, const Tag &open)
{
    std::vector<ChildAt> fonts;
    if (open.selfClosing) return fonts;
    for (const ChildAt &c : childrenAfter(part, open.end))
        if (c.local == "font") fonts.push_back(c);
    return fonts;
}

// The first font of the list written as `font`, where it stands. What the model does not hold of it (an outline, a shadow) stays, in the order the standard has for a font's settings.
static bool remakeFirstFont(QByteArray *part, const Tag &root, const QByteArray &p, const FontSpec &font)
{
    Tag open;
    if (!findStart(*part, "fonts", &open, root.end) || open.selfClosing) return false;
    const std::vector<ChildAt> fonts = fontsOfList(*part, open);
    if (fonts.empty()) return false;
    const auto first = fonts.begin();
    const QByteArray raw = part->mid(first->start, first->end - first->start);
    const QByteArray fresh = prefixed(fontXml(font), p);
    QByteArray openTag, freshTag, kept, made;
    std::vector<ChildAt> kids, freshKids;
    if (!openedElement(raw, &openTag, &kids) || !openedElement(fresh, &freshTag, &freshKids)) return false;
    for (const ChildAt &k : kids)
        if (k.local == "condense" || k.local == "extend" || k.local == "outline" || k.local == "shadow") kept += raw.mid(k.start, k.end - k.start);
    for (const ChildAt &k : freshKids) {
        if (k.local != "b" && k.local != "i" && k.local != "strike") {
            made += kept;
            kept.clear();
        }
        made += fresh.mid(k.start, k.end - k.start);
    }
    *part = part->left(first->start) + openTag + made + kept + "</" + p + "font>" + part->mid(first->end);
    return true;
}

bool patchStyles(const QByteArray &xml, const SaveChanges &changes, QByteArray *out, QString *error)
{
    auto bad = [&] {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Save", "The styles part is not in the form this program changes.");
        return false;
    };
    Tag root;
    if (!findStart(xml, "styleSheet", &root)) return bad();
    const QByteArray p(xmlscan::prefixOf(root.name));
    QByteArray result = xml;
    // the cell formats first (they are later in the part, so the places of the number formats' change do not move them)
    if (!changes.newCellFormats.isEmpty()) {
        Tag open;
        if (!findStart(result, "cellXfs", &open, root.end)) return bad();
        if (open.selfClosing) return bad();
        Tag close;
        if (!findEnd(result, open, &close)) return bad();
        // the xf elements the new ones are copies of
        QSet<quint32> needed;
        for (const SaveChanges::CellFormatAdded &f : changes.newCellFormats)
            if (qint64(f.base) < changes.cellFormatsBefore) needed.insert(f.base);
        QHash<quint32, QByteArray> raw;
        qsizetype pos = open.end;
        quint32 index = 0;
        Tag t;
        int depth = 0;
        while (xmlscan::nextTag(result, pos, &t) && t.start < close.start) {
            pos = t.end;
            if (t.closing) {
                --depth;
                continue;
            }
            if (depth == 0 && t.local == "xf") {
                qsizetype end = t.end;
                if (!t.selfClosing) {
                    Tag xfClose;
                    if (!findEnd(result, t, &xfClose)) return bad();
                    end = xfClose.end;
                }
                if (needed.contains(index)) raw.insert(index, result.mid(t.start, end - t.start));
                ++index;
                pos = end;
                continue;
            }
            if (!t.selfClosing) ++depth;
        }
        if (qint64(index) != changes.cellFormatsBefore) return bad();
        QByteArray added;
        QVector<QByteArray> made;
        for (const SaveChanges::CellFormatAdded &f : changes.newCellFormats) {
            QByteArray base;
            if (qint64(f.base) < changes.cellFormatsBefore) base = raw.value(f.base);
            else if (qint64(f.base) - changes.cellFormatsBefore < made.size()) base = made[int(qint64(f.base) - changes.cellFormatsBefore)];
            if (base.isEmpty()) return bad();
            QByteArray one;
            if (f.full) {
                if (!xfMadeInto(base, f.format, p, &one)) return bad();
            } else {
                Tag baseTag;
                if (!xmlscan::nextTag(base, 0, &baseTag)) return bad();
                QByteArray tag = base.left(baseTag.end);
                setAttribute(&tag, "numFmtId", QByteArray::number(f.numFmtId));
                setAttribute(&tag, "applyNumberFormat", "1");
                one = tag + base.mid(baseTag.end);
            }
            made.append(one);
            added += one;
        }
        QByteArray openTag = result.mid(open.start, open.end - open.start);
        addToCount(&openTag, "count", changes.newCellFormats.size());
        result = result.left(open.start) + openTag + result.mid(open.end, close.start - open.end) + added + result.mid(close.start);
    }
    // the styles of the file whose look was changed, and the format of the cells that have none of their own
    if (!changes.changedStyles.isEmpty()) {
        std::map<quint32, CellFormat> looks;
        for (const SaveChanges::StyleChanged &c : changes.changedStyles) looks[c.xfId] = c.format;
        if (!remakeFormats(&result, root, p, "cellStyleXfs", looks)) return bad();
    }
    if (changes.defaultFormat && !remakeFormats(&result, root, p, "cellXfs", {{0u, *changes.defaultFormat}})) return bad();
    // the named styles: their formats among the style formats, and their names
    if (!changes.newStyles.isEmpty()) {
        QByteArray xfs, names;
        qint64 at = changes.styleXfsBefore;
        for (const SaveChanges::StyleAdded &s : changes.newStyles) {
            xfs += prefixed(xfXml(s.format, 0, false), p);
            names += prefixed("<cellStyle name=\"" + xmlscan::escapeAttribute(s.name.name) + "\" xfId=\"" + QByteArray::number(at++) + "\"" + (s.name.builtin >= 0 ? " builtinId=\"" + QByteArray::number(s.name.builtin) + "\"" : QByteArray()) + (s.name.level > 0 && (s.name.builtin == 1 || s.name.builtin == 2) ? " iLevel=\"" + QByteArray::number(s.name.level) + "\"" : QByteArray()) + "/>", p);
        }
        if (!appendToList(&result, "cellStyleXfs", xfs, changes.newStyles.size())) return bad();
        if (!appendToList(&result, "cellStyles", names, changes.newStyles.size())) return bad();
    }
    // the named styles hidden or shown: the `hidden` of each one's `cellStyle` element
    for (const QPair<QString, bool> &v : changes.styleVisibility) {
        Tag t;
        qsizetype pos = 0;
        bool done = false;
        while (!done && xmlscan::nextTag(result, pos, &t)) {
            pos = t.end;
            if (t.closing || t.local != QLatin1String("cellStyle")) continue;
            QByteArray tag = result.mid(t.start, t.end - t.start);
            if (xmlscan::unescape(xmlscan::attribute(QByteArrayView(tag), "name")) != v.first) continue;
            setAttribute(&tag, "hidden", v.second ? "1" : "0");
            result = result.left(t.start) + tag + result.mid(t.end);
            done = true;
        }
    }
    // the borders, fills, and fonts (before the cell formats in the part; each is found again, so that the places do not matter)
    if (!changes.newBorders.isEmpty()) {
        QByteArray items;
        for (const BorderSpec &b : changes.newBorders) items += prefixed(borderXml(b), p);
        if (!appendOrMakeList(&result, root, p, "borders", items, changes.newBorders.size())) return bad();
    }
    if (!changes.newFills.isEmpty()) {
        QByteArray items;
        for (const FillSpec &f : changes.newFills) items += prefixed(fillXml(f), p);
        if (!appendOrMakeList(&result, root, p, "fills", items, changes.newFills.size())) return bad();
    }
    if (!changes.renamedFonts.empty()) {
        // (in place: the nth font of the list keeps everything it says but its name)
        Tag open;
        if (!findStart(result, "fonts", &open, root.end) || open.selfClosing) return bad();
        const std::vector<ChildAt> fonts = fontsOfList(result, open);
        QByteArray renamedPart;
        qsizetype pos = 0;
        for (const auto &[index, newName] : changes.renamedFonts) {   // (in the order of the list)
            if (index >= fonts.size()) return bad();
            const ChildAt &font = fonts[index];
            QByteArray element = result.mid(font.start, font.end - font.start);
            const QByteArray name = xmlscan::escapeAttribute(newName);
            Tag fontTag, nameTag;
            if (!xmlscan::nextTag(element, 0, &fontTag)) return bad();
            if (findStart(element, "name", &nameTag, 0)) {
                QByteArray tag = element.mid(nameTag.start, nameTag.end - nameTag.start);
                setAttribute(&tag, "val", name);
                element = element.left(nameTag.start) + tag + element.mid(nameTag.end);
            } else if (fontTag.selfClosing) {
                element = "<" + p + "font><" + p + "name val=\"" + name + "\"/></" + p + "font>";
            } else {
                element.insert(fontTag.end, "<" + p + "name val=\"" + name + "\"/>");
            }
            renamedPart += result.mid(pos, font.start - pos) + element;
            pos = font.end;
        }
        result = renamedPart + result.mid(pos);
    }
    if (changes.defaultFont && !remakeFirstFont(&result, root, p, *changes.defaultFont)) return bad();
    if (!changes.newFonts.isEmpty()) {
        QByteArray items;
        for (const FontSpec &f : changes.newFonts) items += prefixed(fontXml(f), p);
        if (!appendOrMakeList(&result, root, p, "fonts", items, changes.newFonts.size())) return bad();
    }
    if (!changes.newDxfs.isEmpty()) {
        QByteArray items;
        DxfNumberFormats numbers(xml, changes);
        std::vector<ChildAt> inFile;   // (the entries the file has, found when one is carried)
        bool listed = false;
        for (const DifferentialFormat &d : changes.newDxfs) {
            QByteArray one;
            const auto base = changes.dxfBases.find(d.baseEntry);
            if (d.baseEntry >= 0 && base != changes.dxfBases.end()) {
                if (!listed) {
                    Tag list;
                    if (findStart(xml, "dxfs", &list) && !list.selfClosing) inFile = childrenAfter(xml, list.end);
                    listed = true;
                }
                if (size_t(d.baseEntry) < inFile.size() && inFile[size_t(d.baseEntry)].local == "dxf" &&
                    carriedDxf(xml.mid(inFile[size_t(d.baseEntry)].start, inFile[size_t(d.baseEntry)].end - inFile[size_t(d.baseEntry)].start), d, base->second, p, &numbers, &one)) {
                    items += one;
                    continue;
                }
            }
            items += freshDxf(d, p, &numbers);
        }
        Tag dxfsTag;
        if (findStart(result, "dxfs", &dxfsTag, 0)) {
            if (!appendToList(&result, "dxfs", items, changes.newDxfs.size())) return bad();
        } else {
            // (a part with no list of them: made, in the place the format has it, before the table styles and what follows)
            Tag at;
            qsizetype insertAt = -1;
            for (const char *after : {"tableStyles", "colors", "extLst"})
                if (findStart(result, after, &at, 0)) {
                    insertAt = insertAt < 0 ? at.start : std::min<qsizetype>(insertAt, at.start);
                }
            if (insertAt < 0) {
                Tag close;
                if (!findEnd(result, root, &close)) return bad();
                insertAt = close.start;
            }
            result = result.left(insertAt) + "<" + p + "dxfs count=\"" + QByteArray::number(changes.newDxfs.size()) + "\">" + items + "</" + p + "dxfs>" + result.mid(insertAt);
        }
    }
    if (!changes.newTableStyles.isEmpty()) {
        static const char *const kinds[] = {"wholeTable", "headerRow", "totalRow", "firstColumn", "lastColumn", "firstRowStripe", "secondRowStripe", "firstColumnStripe", "secondColumnStripe",
                                            "firstHeaderCell", "lastHeaderCell", "firstTotalCell", "lastTotalCell"};
        QByteArray items;
        for (const CustomTableStyle &st : changes.newTableStyles) {
            QByteArray one = "<tableStyle name=\"" + xmlscan::escapeAttribute(st.name) + "\" pivot=\"0\" count=\"" + QByteArray::number(st.parts.size()) + "\">";
            for (const CustomTableStyle::Part &part : st.parts)
                one += "<tableStyleElement type=\"" + QByteArray(kinds[size_t(part.part)]) + "\" dxfId=\"" + QByteArray::number(part.dxf) + "\"" + (part.size > 1 ? " size=\"" + QByteArray::number(part.size) + "\"" : QByteArray()) + "/>";
            one += "</tableStyle>";
            items += prefixed(one, p);
        }
        Tag stylesTag;
        if (findStart(result, "tableStyles", &stylesTag, 0)) {
            if (!appendToList(&result, "tableStyles", items, changes.newTableStyles.size())) return bad();
        } else {
            Tag at;
            qsizetype insertAt = -1;
            for (const char *after : {"colors", "extLst"})
                if (findStart(result, after, &at, 0)) insertAt = insertAt < 0 ? at.start : std::min<qsizetype>(insertAt, at.start);
            if (insertAt < 0) {
                Tag close;
                if (!findEnd(result, root, &close)) return bad();
                insertAt = close.start;
            }
            result = result.left(insertAt) + "<" + p + "tableStyles count=\"" + QByteArray::number(changes.newTableStyles.size()) + "\" defaultTableStyle=\"TableStyleMedium2\" defaultPivotStyle=\"PivotStyleLight16\">" + items + "</" + p + "tableStyles>" + result.mid(insertAt);
        }
    }
    if (!changes.newNumberFormats.isEmpty()) {
        QByteArray added;
        for (const SaveChanges::NumberFormat &f : changes.newNumberFormats)
            added += "<" + p + "numFmt numFmtId=\"" + QByteArray::number(f.id) + "\" formatCode=\"" + xmlscan::escapeAttribute(f.code) + "\"/>";
        Tag open;
        if (findStart(result, "numFmts", &open, root.end)) {
            if (!appendToList(&result, "numFmts", added, changes.newNumberFormats.size())) return bad();
        } else {
            const QByteArray element = "<" + p + "numFmts count=\"" + QByteArray::number(changes.newNumberFormats.size()) + "\">" + added + "</" + p + "numFmts>";
            Tag again;
            if (!findStart(result, "styleSheet", &again)) return bad();
            result.insert(again.end, element);
        }
    }
    *out = result;
    return true;
}

// ---- the package's own parts

bool removeContentTypeOverride(const QByteArray &xml, const QString &partName, QByteArray *out)
{
    Tag t;
    qsizetype pos = 0;
    const QString want = plain(partName);
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "Override") continue;
        bool found = false;
        const QByteArrayView name = xmlscan::attribute(QByteArrayView(xml).sliced(t.start, t.end - t.start), "PartName", &found);
        if (!found || plain(xmlscan::unescape(name)) != want) continue;
        qsizetype from = t.start;
        while (from > 0 && isSpace(xml[from - 1])) --from;
        *out = xml.left(from) + xml.mid(t.end);
        return true;
    }
    return false;
}

bool removeRelationshipsById(const QByteArray &xml, const QStringList &ids, QByteArray *out)
{
    Tag t;
    qsizetype pos = 0, copied = 0;
    QByteArray result;
    bool any = false;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "Relationship") continue;
        bool found = false;
        const QByteArrayView id = xmlscan::attribute(QByteArrayView(xml).sliced(t.start, t.end - t.start), "Id", &found);
        if (!found || !ids.contains(xmlscan::unescape(id))) continue;
        qsizetype end = t.end;
        if (!t.selfClosing) {
            Tag close;
            if (!xmlscan::nextTag(xml, t.end, &close) || !close.closing || close.local != "Relationship") continue;
            end = close.end;
        }
        qsizetype from = t.start;
        while (from > copied && isSpace(xml[from - 1])) --from;
        result += xml.mid(copied, from - copied);
        copied = end;
        pos = end;
        any = true;
    }
    if (!any) return false;
    *out = result + xml.mid(copied);
    return true;
}

bool removeRelationshipOfType(const QByteArray &xml, const QString &typeSuffix, QByteArray *out)
{
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "Relationship") continue;
        bool found = false;
        const QByteArrayView type = xmlscan::attribute(QByteArrayView(xml).sliced(t.start, t.end - t.start), "Type", &found);
        if (!found || !xmlscan::unescape(type).endsWith(typeSuffix)) continue;
        qsizetype from = t.start;
        while (from > 0 && isSpace(xml[from - 1])) --from;
        *out = xml.left(from) + xml.mid(t.end);
        return true;
    }
    return false;
}

bool removeExternalReferences(const QByteArray &xml, QByteArray *out)
{
    Tag t;
    qsizetype pos = 0, start = -1;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.local != "externalReferences") continue;
        if (!t.closing) {
            start = t.start;
            if (!t.selfClosing) continue;
        }
        if (start < 0) return false;
        qsizetype from = start;
        while (from > 0 && isSpace(xml[from - 1])) --from;
        *out = xml.left(from) + xml.mid(t.end);
        return true;
    }
    return false;
}

bool setFullCalcOnLoad(const QByteArray &xml, QByteArray *out)
{
    Tag calc;
    if (findStart(xml, "calcPr", &calc)) {
        QByteArray tag = xml.mid(calc.start, calc.end - calc.start);
        setAttribute(&tag, "fullCalcOnLoad", "1");
        *out = xml.left(calc.start) + tag + xml.mid(calc.end);
        return true;
    }
    // (the element goes after the last of the ones the format puts before it)
    const QByteArray p = prefixOfRoot(xml);
    qsizetype at = -1;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        const bool before = t.local == "sheets" || t.local == "functionGroups" || t.local == "externalReferences" || t.local == "definedNames";
        if (before && (t.closing || t.selfClosing)) at = t.end;
    }
    if (at < 0) return false;
    *out = xml.left(at) + "<" + p + "calcPr fullCalcOnLoad=\"1\"/>" + xml.mid(at);
    return true;
}

bool setOleSize(const QByteArray &xml, const QString &ref, QByteArray *out)
{
    const QByteArray p = prefixOfRoot(xml);
    const QByteArray element = "<" + p + "oleSize ref=\"" + xmlscan::escapeAttribute(ref) + "\"/>";
    Tag ole;
    if (findStart(xml, "oleSize", &ole)) {
        Tag close;
        const qsizetype end = ole.selfClosing ? ole.end : findEnd(xml, ole, &close) ? close.end : -1;
        if (end < 0) return false;
        *out = xml.left(ole.start) + element + xml.mid(end);
        return true;
    }
    // (after calcPr; without one, after the last of the elements the format puts before it)
    Tag calc;
    qsizetype at = -1;
    if (findStart(xml, "calcPr", &calc)) {
        at = calc.end;
    } else {
        Tag t;
        qsizetype pos = 0;
        while (xmlscan::nextTag(xml, pos, &t)) {
            pos = t.end;
            const bool before = t.local == "sheets" || t.local == "functionGroups" || t.local == "externalReferences" || t.local == "definedNames";
            if (before && (t.closing || t.selfClosing)) at = t.end;
        }
    }
    if (at < 0) return false;
    *out = xml.left(at) + element + xml.mid(at);
    return true;
}

bool patchFilterNames(const QByteArray &xml, const std::vector<FilterName> &names, QByteArray *out, QString *error)
{
    if (names.empty()) {
        *out = xml;
        return true;
    }
    auto bad = [&] {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes.");
        return false;
    };
    const QByteArray p = prefixOfRoot(xml);
    QByteArray result;
    std::vector<bool> done(names.size(), false);
    // the names the file has: those for these sheets are made again (or go)
    {
        qsizetype copied = 0, pos = 0;
        Tag t;
        while (xmlscan::nextTag(xml, pos, &t)) {
            pos = t.end;
            if (t.closing || t.local != "definedName") continue;
            const QByteArray tag = xml.mid(t.start, t.end - t.start);
            qsizetype vs = 0, ve = 0;
            if (!xmlscan::attributeValue(tag, "name", &vs, &ve) || tag.mid(vs, ve - vs) != "_xlnm._FilterDatabase") continue;
            if (!xmlscan::attributeValue(tag, "localSheetId", &vs, &ve)) continue;
            const int id = tag.mid(vs, ve - vs).toInt();
            size_t which = names.size();
            for (size_t i = 0; i < names.size(); ++i)
                if (names[i].localSheetId == id) which = i;
            if (which == names.size()) continue;
            qsizetype end = t.end;
            if (!t.selfClosing) {
                Tag close;
                if (!findEnd(xml, t, &close)) return bad();
                end = close.end;
            }
            result += xml.mid(copied, t.start - copied);
            if (!done[which] && !names[which].range.isEmpty()) {
                result += "<" + p + "definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"" + QByteArray::number(id) + "\" hidden=\"1\">" + xmlscan::escapeAttribute(names[which].range) + "</" + p + "definedName>";
            }
            done[which] = true;
            copied = end;
            pos = end;
        }
        result += xml.mid(copied);
    }
    // the ones it did not have
    QByteArray added;
    for (size_t i = 0; i < names.size(); ++i)
        if (!done[i] && !names[i].range.isEmpty())
            added += "<" + p + "definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"" + QByteArray::number(names[i].localSheetId) + "\" hidden=\"1\">" + xmlscan::escapeAttribute(names[i].range) + "</" + p + "definedName>";
    if (added.isEmpty()) {
        *out = result;
        return true;
    }
    Tag open, close;
    if (findStart(result, "definedNames", &open)) {
        if (open.selfClosing) {
            QByteArray tag = result.mid(open.start, open.end - open.start);
            tag.chop(2);
            while (!tag.isEmpty() && isSpace(tag.back())) tag.chop(1);
            *out = result.left(open.start) + tag + ">" + added + "</" + p + "definedNames>" + result.mid(open.end);
            return true;
        }
        if (!findEnd(result, open, &close)) return bad();
        *out = result.left(close.start) + added + result.mid(close.start);
        return true;
    }
    // (the list is made, after the ones the format puts before it)
    qsizetype at = -1;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(result, pos, &t)) {
        pos = t.end;
        const bool before = t.local == "sheets" || t.local == "functionGroups" || t.local == "externalReferences";
        if (before && (t.closing || t.selfClosing)) at = t.end;
    }
    if (at < 0) return bad();
    *out = result.left(at) + "<" + p + "definedNames>" + added + "</" + p + "definedNames>" + result.mid(at);
    return true;
}

// ---- the workbook's list of sheets

namespace {

void dropAttribute(QByteArray *tag, const char *name)
{
    qsizetype vs = 0, ve = 0;
    if (!xmlscan::attributeValue(*tag, name, &vs, &ve)) return;
    qsizetype n = vs - 2;
    while (n >= 0 && isSpace((*tag)[n])) --n;
    if (n >= 0 && (*tag)[n] == '=') --n;
    while (n >= 0 && isSpace((*tag)[n])) --n;
    qsizetype nameStart = n;
    while (nameStart > 0 && !isSpace((*tag)[nameStart - 1])) --nameStart;
    qsizetype a = nameStart;
    while (a > 0 && isSpace((*tag)[a - 1])) --a;
    tag->remove(a, ve + 1 - a);
}

// Whether a namespace is the one the attributes that name relationships are in (the usual form of the format, or the strict one).
bool isRelationshipNamespace(const QString &uri)
{
    return uri == QLatin1String("http://schemas.openxmlformats.org/officeDocument/2006/relationships") || uri == QLatin1String("http://purl.oclc.org/ooxml/officeDocument/relationships");
}

// The prefix a tag declares for the relationships' namespace ("r" for xmlns:r="..."), or empty if it declares none. What an attribute is called does not say what it is: the prefix the
// namespace is declared with does.
QByteArray relationshipPrefixDeclaredIn(const QByteArray &tag)
{
    static const QRegularExpression re(QStringLiteral("\\sxmlns:([A-Za-z_][A-Za-z0-9_.-]*)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)')"));
    const QString text = QString::fromUtf8(tag);
    for (auto it = re.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        if (isRelationshipNamespace(m.captured(2).isEmpty() ? m.captured(3) : m.captured(2))) return m.captured(1).toUtf8();
    }
    return QByteArray();
}

} // namespace

// The sheet that is open: the workbook view's activeTab (a view is made for a tab other than the first when the file has none).
static void patchOpenTab(QByteArray *resultOut, const Workbook &book)
{
    QByteArray &result = *resultOut;
    Tag view;
    if (findStart(result, "workbookView", &view)) {
        QByteArray tag = result.mid(view.start, view.end - view.start);
        const int active = book.activeTabNow();
        qsizetype a = 0, b = 0;
        if (active != 0 || xmlscan::attributeValue(tag, "activeTab", &a, &b)) setAttribute(&tag, "activeTab", QByteArray::number(active));
        if (xmlscan::attributeValue(tag, "firstSheet", &a, &b)) setAttribute(&tag, "firstSheet", "0");
        result = result.left(view.start) + tag + result.mid(view.end);
    } else if (const int active = book.activeTabNow(); active != 0 && book.info().openSheet >= 0) {
        // (a workbook that has no view of its own and a tab other than the first open: it gets the view that says so, before the sheets)
        Tag sheets, existing;
        if (!findStart(result, "bookViews", &existing) && findStart(result, "sheets", &sheets)) {
            const QByteArray raw = result.mid(sheets.start, sheets.end - sheets.start);
            const qsizetype colon = raw.indexOf(':'), space = raw.indexOf(' ');
            const QByteArray prefix = colon > 0 && (space < 0 || colon < space) ? raw.mid(1, colon) : QByteArray();
            const QByteArray element = "<" + prefix + "bookViews><" + prefix + "workbookView activeTab=\"" + QByteArray::number(active) + "\"/></" + prefix + "bookViews>";
            result = result.left(sheets.start) + element + result.mid(sheets.start);
        }
    }
}

// The workbook part with its list of sheets made from the workbook's own (the names they have now, whether each is shown, and the order of the tabs; a sheet that was deleted is out, and
// one that was added is in, with the sheet number and relationship the workbook planned for it); the names that belong to one sheet follow it to its place in the list, or go with it; and
// the sheet that is open is the one the file said, where it is now.
bool patchWorkbookSheets(const QByteArray &xml, const Workbook &book, QByteArray *out, QString *error)
{
    auto bad = [&] {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes.");
        return false;
    };
    const WorkbookInfo &info = book.info();
    Tag open, close;
    if (!findStart(xml, "sheets", &open) || open.selfClosing || !findEnd(xml, open, &close)) return bad();
    const QByteArray p(xmlscan::prefixOf(open.name));
    // the sheet elements the file has, in the order it has them (a sheet's place in the file is what ties it to its element: an element may have no relationship, or name it by any prefix)
    QVector<QByteArray> inFile;
    // the prefix the relationships' namespace has in the part: declared on the workbook element or on a sheet element; else "r", which is declared when a sheet that is added needs it
    Tag rootTag;
    if (!xmlscan::nextTag(xml, 0, &rootTag) || rootTag.closing) return bad();
    QByteArray relPrefix = relationshipPrefixDeclaredIn(xml.mid(rootTag.start, rootTag.end - rootTag.start));
    const bool declared = !relPrefix.isEmpty();   // (on the workbook element)
    {
        Tag t;
        qsizetype pos = open.end;
        while (xmlscan::nextTag(xml, pos, &t) && t.start < close.start) {
            pos = t.end;
            if (t.closing || t.local != "sheet") continue;
            const QByteArray tag = xml.mid(t.start, t.end - t.start);
            if (relPrefix.isEmpty()) relPrefix = relationshipPrefixDeclaredIn(tag);
            inFile.append(tag);
        }
    }
    if (relPrefix.isEmpty()) relPrefix = "r";
    const QByteArray relAttribute = relPrefix + ":id";
    QByteArray sheets;
    for (const int place : info.order) {
        const SheetEntry &e = info.sheets[place];
        QByteArray tag;
        if (!e.isNew) {
            const int at = int(info.fileOrder.indexOf(place));
            if (at < 0 || at >= inFile.size()) return bad();
            tag = inFile[at];
        } else if (!e.relId.isEmpty()) {
            tag = "<" + p + "sheet name=\"x\" sheetId=\"" + QByteArray::number(e.sheetId) + "\" " + relAttribute + "=\"" + e.relId.toUtf8() + "\"/>";
        } else {
            return bad();
        }
        setAttribute(&tag, "name", xmlscan::escapeAttribute(e.name));
        if (e.state == SheetState::Hidden) setAttribute(&tag, "state", "hidden");
        else if (e.state == SheetState::VeryHidden) setAttribute(&tag, "state", "veryHidden");
        else dropAttribute(&tag, "state");
        sheets += tag;
    }
    QByteArray result = xml.left(open.end) + sheets + xml.mid(close.start);
    // the namespace the relationships' attribute is in must be declared (a new sheet's element names it)
    if (!declared) {
        Tag root;
        if (xmlscan::nextTag(result, 0, &root)) {
            QByteArray rootText = result.mid(root.start, root.end - root.start);
            setAttribute(&rootText, ("xmlns:" + relPrefix).constData(), "http://schemas.openxmlformats.org/officeDocument/2006/relationships");
            result = result.left(root.start) + rootText + result.mid(root.end);
        }
    }
    // the names that belong to one sheet: by the place of the sheet in the list (or gone with it)
    {
        QByteArray rewritten;
        qsizetype copied = 0, pos = 0;
        Tag t;
        while (xmlscan::nextTag(result, pos, &t)) {
            pos = t.end;
            if (t.closing || t.local != "definedName") continue;
            QByteArray tag = result.mid(t.start, t.end - t.start);
            qsizetype vs = 0, ve = 0;
            if (!xmlscan::attributeValue(tag, "localSheetId", &vs, &ve)) continue;
            const int was = tag.mid(vs, ve - vs).toInt();
            const int place = was >= 0 && was < info.fileOrder.size() ? info.fileOrder[was] : -1;
            const int now = place >= 0 && place < info.sheets.size() && !info.sheets[place].deleted ? int(info.order.indexOf(place)) : -1;
            qsizetype end = t.end;
            if (!t.selfClosing) {
                Tag closeName;
                if (!findEnd(result, t, &closeName)) return bad();
                end = closeName.end;
            }
            if (now < 0) {
                rewritten += result.mid(copied, t.start - copied);
                copied = end;
                pos = end;
                continue;
            }
            if (now == was) continue;
            setAttribute(&tag, "localSheetId", QByteArray::number(now));
            rewritten += result.mid(copied, t.start - copied) + tag;
            copied = t.end;
        }
        rewritten += result.mid(copied);
        result = rewritten;
    }
    patchOpenTab(&result, book);
    *out = result;
    return true;
}

// ---- the workbook's defined names and calculation settings

namespace {
std::atomic<qint64> g_namesWork{0};
}
qint64 patchDefinedNamesWork() { return g_namesWork.load(); }

namespace {

// Where a calcPr or definedNames element is made when the file has none: after the last of the elements the format puts before it.
qsizetype placeAfterNames(const QByteArray &xml, bool includeNames)
{
    qsizetype at = -1;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        const bool before = t.local == "sheets" || t.local == "functionGroups" || t.local == "externalReferences" || (includeNames && t.local == "definedNames");
        if (before && (t.closing || t.selfClosing)) at = t.end;
    }
    return at;
}

QByteArray nameElement(const QByteArray &p, const NameChange &c, int id)
{
    QByteArray e = "<" + p + "definedName name=\"" + xmlscan::escapeAttribute(c.name) + "\"";
    if (!c.comment.isEmpty()) e += " comment=\"" + xmlscan::escapeAttribute(c.comment) + "\"";
    if (id >= 0) e += " localSheetId=\"" + QByteArray::number(id) + "\"";
    if (c.hidden) e += " hidden=\"1\"";
    return e + ">" + xmlscan::escapeText(c.text) + "</" + p + "definedName>";
}

} // namespace

bool patchDefinedNames(const QByteArray &xml, const std::vector<NameChange> &changes, const QVector<int> &order, QByteArray *out)
{
    ++g_namesWork;
    *out = xml;
    if (changes.empty()) return true;
    auto idOf = [&](int place) { return place < 0 ? -1 : int(order.indexOf(place)); };
    struct Existing {
        qsizetype start, tagEnd, end, textEnd;   // the element, its start tag, and where its text ends (before the closing tag)
        bool selfClosing;
        QString name;
        int id;
        bool used = false;
    };
    std::vector<Existing> existing;
    // (every element looked at to answer a change is counted here, whatever finds it: a scan of the list would count each element it passes)
    auto probeExisting = [](const Existing &e) {
        ++g_namesWork;
        return !e.used;
    };
    QHash<QString, std::vector<size_t>> byKey;   // the elements by the place of their sheet and their name in capitals, in the order they come
    Tag list, listClose;
    const bool hasList = findStart(xml, "definedNames", &list);
    if (hasList && !list.selfClosing) {
        if (!findEnd(xml, list, &listClose)) return false;
        Tag t;
        qsizetype pos = list.end;
        while (xmlscan::nextTag(xml, pos, &t) && t.start < listClose.start) {
            pos = t.end;
            if (t.closing || t.local != "definedName") continue;
            const QByteArray tag = xml.mid(t.start, t.end - t.start);
            Existing e;
            e.start = t.start;
            e.tagEnd = t.end;
            e.end = t.end;
            e.textEnd = t.end;
            e.selfClosing = t.selfClosing;
            qsizetype vs = 0, ve = 0;
            e.name = xmlscan::attributeValue(tag, "name", &vs, &ve) ? xmlscan::unescape(QByteArrayView(tag).sliced(vs, ve - vs)) : QString();
            e.id = xmlscan::attributeValue(tag, "localSheetId", &vs, &ve) ? tag.mid(vs, ve - vs).toInt() : -1;
            if (!t.selfClosing) {
                Tag close;
                if (!findEnd(xml, t, &close)) return false;
                e.end = close.end;
                e.textEnd = close.start;
                pos = close.end;
            }
            ++g_namesWork;
            byKey[QString::number(e.id) + QLatin1Char('|') + e.name.toUpper()].push_back(existing.size());
            existing.push_back(e);
        }
    }
    const QByteArray p = hasList ? QByteArray(xmlscan::prefixOf(list.name)) : prefixOfRoot(xml);
    struct Edit {
        qsizetype start, end;
        QByteArray with;
    };
    std::vector<Edit> edits;
    QByteArray added;
    qint64 removed = 0, addedCount = 0;
    for (const NameChange &c : changes) {
        Existing *found = nullptr;
        if (c.hadOld) {
            ++g_namesWork;
            const auto at = byKey.constFind(QString::number(idOf(c.oldPlace)) + QLatin1Char('|') + c.oldName.toUpper());
            if (at != byKey.constEnd())
                for (const size_t k : at.value())
                    if (probeExisting(existing[k])) {
                        found = &existing[k];
                        break;
                    }
        }
        if (found) found->used = true;
        if (c.remove) {
            if (found) {
                edits.push_back({found->start, found->end, QByteArray()});
                ++removed;
            }
            continue;
        }
        if (!found) {
            if (c.text.isEmpty()) continue;   // (a name that stands for nothing is not written: the format refuses it)
            added += nameElement(p, c, idOf(c.place));
            ++addedCount;
            continue;
        }
        QByteArray tag = xml.mid(found->start, found->tagEnd - found->start);
        const QByteArray was = tag;
        if (found->name != c.name) setAttribute(&tag, "name", xmlscan::escapeAttribute(c.name));
        qsizetype vs = 0, ve = 0;
        const QString haveComment = xmlscan::attributeValue(tag, "comment", &vs, &ve) ? xmlscan::unescape(QByteArrayView(tag).sliced(vs, ve - vs)) : QString();
        if (haveComment != c.comment) {
            if (c.comment.isEmpty()) dropAttribute(&tag, "comment");
            else setAttribute(&tag, "comment", xmlscan::escapeAttribute(c.comment));
        }
        const bool haveHidden = xmlscan::attributeValue(tag, "hidden", &vs, &ve) && (tag.mid(vs, ve - vs) == "1" || tag.mid(vs, ve - vs) == "true");
        if (haveHidden != c.hidden) {
            if (c.hidden) setAttribute(&tag, "hidden", "1");
            else dropAttribute(&tag, "hidden");
        }
        const QString haveText = found->selfClosing ? QString() : xmlscan::unescape(QByteArrayView(xml).sliced(found->tagEnd, found->textEnd - found->tagEnd));
        const bool textChanges = !c.text.isEmpty() && haveText != c.text;   // (never to nothing: the format refuses a name with no formula)
        if (tag == was && !textChanges) continue;
        if (found->selfClosing) {
            if (!textChanges) {
                edits.push_back({found->start, found->tagEnd, tag});
            } else {
                tag.chop(2);
                while (!tag.isEmpty() && isSpace(tag.back())) tag.chop(1);
                edits.push_back({found->start, found->end, tag + ">" + xmlscan::escapeText(c.text) + "</" + p + "definedName>"});
            }
            continue;
        }
        if (tag != was) edits.push_back({found->start, found->tagEnd, tag});
        if (textChanges) edits.push_back({found->tagEnd, found->textEnd, xmlscan::escapeText(c.text)});
    }
    if (edits.empty() && added.isEmpty()) return true;
    const qint64 left = qint64(existing.size()) - removed + addedCount;
    if (hasList && !list.selfClosing) {
        if (left == 0) {
            // (a list with no name in it is not allowed: it goes)
            *out = xml.left(list.start) + xml.mid(listClose.end);
            return true;
        }
        if (!added.isEmpty()) edits.push_back({listClose.start, listClose.start, added});
    } else if (hasList) {
        if (added.isEmpty()) return true;
        *out = xml.left(list.start) + "<" + p + "definedNames>" + added + "</" + p + "definedNames>" + xml.mid(list.end);
        return true;
    } else {
        const qsizetype at = placeAfterNames(xml, false);
        if (at < 0) return false;
        *out = xml.left(at) + "<" + p + "definedNames>" + added + "</" + p + "definedNames>" + xml.mid(at);
        return true;
    }
    std::stable_sort(edits.begin(), edits.end(), [](const Edit &a, const Edit &b) { return a.start < b.start; });
    QByteArray result;
    qsizetype copied = 0;
    for (const Edit &e : edits) {
        if (e.start < copied) return false;
        result += xml.mid(copied, e.start - copied) + e.with;
        copied = e.end;
    }
    *out = result + xml.mid(copied);
    return true;
}

bool patchCalcPr(const QByteArray &xml, CalcMode mode, bool iterate, int iterateCount, double iterateDelta, QByteArray *out, bool calcOnSave, bool precisionAsShown)
{
    Tag calc;
    const bool has = findStart(xml, "calcPr", &calc);
    const QByteArray p = prefixOfRoot(xml);
    QByteArray tag = has ? xml.mid(calc.start, calc.end - calc.start) : "<" + p + "calcPr/>";
    const QByteArray was = tag;
    if (mode == CalcMode::Manual) setAttribute(&tag, "calcMode", "manual");
    else if (mode == CalcMode::AutoNoTable) setAttribute(&tag, "calcMode", "autoNoTable");
    else dropAttribute(&tag, "calcMode");
    if (calcOnSave) dropAttribute(&tag, "calcOnSave");
    else setAttribute(&tag, "calcOnSave", "0");
    if (precisionAsShown) setAttribute(&tag, "fullPrecision", "0");
    else if (qsizetype vs = 0, ve = 0; xmlscan::attributeValue(tag, "fullPrecision", &vs, &ve)) {
        const QByteArray word = tag.mid(vs, ve - vs);
        if (word == "0" || word == "false") dropAttribute(&tag, "fullPrecision");   // (any other word is the usual: the file keeps it)
    }
    if (iterate) {
        setAttribute(&tag, "iterate", "1");
        setAttribute(&tag, "iterateCount", QByteArray::number(iterateCount));
        setAttribute(&tag, "iterateDelta", QByteArray::number(iterateDelta, 'g', QLocale::FloatingPointShortest));
    } else {
        dropAttribute(&tag, "iterate");
    }
    if (has && tag == was) {
        *out = xml;
        return true;
    }
    if (has) {
        *out = xml.left(calc.start) + tag + xml.mid(calc.end);
        return true;
    }
    const qsizetype at = placeAfterNames(xml, true);
    if (at < 0) return false;
    *out = xml.left(at) + tag + xml.mid(at);
    return true;
}

// The workbook part with this program's proofing extension (the language of the cells that state none) as `language` says, in the workbook's own extension list (made when the file has
// none; the list and the extension are taken out when the language is empty). Only the list that is a child of the root is looked in: a list inside another element is not ours.
bool patchProofingLanguage(const QByteArray &xml, const QString &language, QByteArray *out)
{
    const QByteArray prefix = prefixOfRoot(xml);
    CellFormat f;
    f.language = language;
    const QByteArray extension = proofingExtensionXml(f, prefix);
    int depth = 0;
    qsizetype listStart = -1, listEnd = -1, rootClose = -1;
    bool listSelfClosing = false;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (depth == 2 && t.local == "extLst" && listStart >= 0 && listEnd < 0) listEnd = t.end;
            if (depth == 1 && t.local == "workbook") rootClose = t.start;
            --depth;
            continue;
        }
        ++depth;
        if (depth == 2 && t.local == "extLst" && listStart < 0) {
            listStart = t.start;
            if (t.selfClosing) {
                listEnd = t.end;
                listSelfClosing = true;
            }
        }
        if (t.selfClosing) --depth;
    }
    if (listStart >= 0 && listEnd > listStart) {
        const QByteArray list = listSelfClosing ? QByteArray() : withProofingExtension(xml.mid(listStart, listEnd - listStart), extension, prefix);
        *out = xml.left(listStart) + (listSelfClosing ? extension : list) + xml.mid(listEnd);
        return true;
    }
    if (rootClose < 0) return false;
    *out = xml.left(rootClose) + extension + xml.mid(rootClose);
    return true;
}

// The workbookPr element with its updateLinks attribute as the choice says (0 ask: userSet, 1 always, 2 never); the element is made when the file has none and the choice is not to ask.
bool patchUpdateLinks(const QByteArray &xml, int mode, QByteArray *out)
{
    const char *value = mode == 1 ? "always" : mode == 2 ? "never" : nullptr;
    Tag pr;
    const bool has = findStart(xml, "workbookPr", &pr);
    if (has) {
        QByteArray tag = xml.mid(pr.start, pr.end - pr.start);
        if (value) setAttribute(&tag, "updateLinks", value);
        else dropAttribute(&tag, "updateLinks");
        *out = xml.left(pr.start) + tag + xml.mid(pr.end);
        return true;
    }
    if (!value) {
        *out = xml;
        return true;
    }
    // (the element goes after the file's version, sharing, and recovery elements and before everything else)
    qsizetype at = -1;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local == "workbook" || t.local == "fileVersion" || t.local == "fileSharing" || t.local == "fileRecoveryPr") continue;
        at = t.start;
        break;
    }
    if (at < 0) return false;
    *out = xml.left(at) + "<" + prefixOfRoot(xml) + "workbookPr updateLinks=\"" + value + "\"/>" + xml.mid(at);
    return true;
}

// The workbook part with entries added to its list of links to other workbooks (the list is made when the file has none).
bool addExternalReferences(const QByteArray &xml, const std::vector<QString> &relIds, QByteArray *out)
{
    static const QByteArray relNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    Tag root;
    if (!xmlscan::nextTag(xml, 0, &root) || root.closing) return false;
    const QByteArray prefix = QByteArray(xmlscan::prefixOf(root.name));
    QByteArray elements;
    for (const QString &id : relIds) elements += "<" + prefix + "externalReference xmlns:r=\"" + relNs + "\" r:id=\"" + id.toUtf8() + "\"/>";
    Tag list;
    if (findStart(xml, "externalReferences", &list) && !list.selfClosing) {
        Tag close;
        if (!findEnd(xml, list, &close)) return false;
        *out = xml.left(close.start) + elements + xml.mid(close.start);
        return true;
    }
    const qsizetype at = placeAfterNames(xml, false);
    if (at < 0) return false;
    *out = xml.left(at) + "<" + prefix + "externalReferences>" + elements + "</" + prefix + "externalReferences>" + xml.mid(at);
    return true;
}

// The part for a link made by a formula that was typed.
QByteArray newExternalLinkPart(const SaveChanges::NewExternalLink &link)
{
    QStringList names = link.sheetNames;
    for (const SaveChanges::ExternalCachedCell &c : link.cells)
        if (!names.contains(c.sheet, Qt::CaseInsensitive)) names << c.sheet;
    QByteArray xml = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                     "<externalBook r:id=\"rId1\"><sheetNames>";
    for (const QString &n : names) xml += "<sheetName val=\"" + xmlscan::escapeAttribute(n) + "\"/>";
    xml += "</sheetNames><sheetDataSet>";
    for (int id = 0; id < names.size(); ++id) {
        std::map<std::pair<quint32, quint32>, const SaveChanges::ExternalCachedCell *> cells;
        for (const SaveChanges::ExternalCachedCell &c : link.cells)
            if (c.sheet.compare(names[id], Qt::CaseInsensitive) == 0) cells[{c.row, c.col}] = &c;
        xml += "<sheetData sheetId=\"" + QByteArray::number(id) + "\">";
        quint32 row = quint32(-1);
        for (const auto &[at, c] : cells) {
            if (at.first != row) {
                if (row != quint32(-1)) xml += "</row>";
                row = at.first;
                xml += "<row r=\"" + QByteArray::number(row + 1) + "\">";
            }
            const char *type = c->kind == 's' ? " t=\"str\"" : c->kind == 'b' ? " t=\"b\"" : c->kind == 'e' ? " t=\"e\"" : "";
            xml += "<cell r=\"" + cellName(c->row, c->col).toUtf8() + "\"" + type + "><v>"
                   + (c->kind == 'n' || c->kind == 'b' ? QByteArray::number(c->number, 'g', 17) : xmlscan::escapeText(c->text)) + "</v></cell>";
        }
        if (row != quint32(-1)) xml += "</row>";
        xml += "</sheetData>";
    }
    return xml + "</sheetDataSet></externalBook></externalLink>";
}

// ---- the whole file

namespace {

// A relationship of the part's relationships taken out by its Id; false (nothing changed) if there is none.
bool removeRelationshipById(const QByteArray &xml, const QString &id, QByteArray *out)
{
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "Relationship") continue;
        bool found = false;
        const QByteArrayView value = xmlscan::attribute(QByteArrayView(xml).sliced(t.start, t.end - t.start), "Id", &found);
        if (!found || xmlscan::unescape(value) != id) continue;
        qsizetype from = t.start;
        while (from > 0 && isSpace(xml[from - 1])) --from;
        *out = xml.left(from) + xml.mid(t.end);
        return true;
    }
    return false;
}

// A relationship of the part's relationships made to name another target, by its Id; false (nothing changed) if there is none.
bool retargetRelationshipById(const QByteArray &xml, const QString &id, const QString &target, QByteArray *out)
{
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "Relationship") continue;
        bool found = false;
        const QByteArrayView value = xmlscan::attribute(QByteArrayView(xml).sliced(t.start, t.end - t.start), "Id", &found);
        if (!found || xmlscan::unescape(value) != id) continue;
        QByteArray tag = xml.mid(t.start, t.end - t.start);
        setAttribute(&tag, "Target", xmlscan::escapeAttribute(target));
        *out = xml.left(t.start) + tag + xml.mid(t.end);
        return true;
    }
    return false;
}

// A relationship made, at the end of the part's list; an Override of [Content_Types].xml the same.
bool appendBefore(const QByteArray &xml, const char *container, const QByteArray &element, QByteArray *out)
{
    Tag open, close;
    if (!findStart(xml, container, &open) || open.selfClosing || !findEnd(xml, open, &close)) return false;
    const QByteArray p(xmlscan::prefixOf(open.name));
    QByteArray e = element;
    e.replace("<", "<" + p);
    *out = xml.left(close.start) + e + xml.mid(close.start);
    return true;
}

} // namespace

// The workbook part with `pivotCache` elements added to its list of caches (made, in the place the format has it, if there is none). The elements are written with the prefix the list's own
// element has, and the relationship attribute with the prefix the file binds to the relationships namespace (declared on the element when the file binds none).
bool addPivotCaches(const QByteArray &xml, const std::vector<std::pair<int, QString>> &caches, QByteArray *out)
{
    static const QByteArray relNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    Tag root;
    if (!xmlscan::nextTag(xml, 0, &root) || root.closing) return false;
    const QByteArray rootTag = xml.mid(root.start, root.end - root.start);
    QByteArray relPrefix;   // the prefix bound to the relationships namespace on the root
    {
        static const QRegularExpression binding(QStringLiteral("xmlns:([A-Za-z_][A-Za-z0-9_.-]*)\\s*=\\s*[\"']([^\"']*)[\"']"));
        for (auto m = binding.globalMatch(QString::fromUtf8(rootTag)); m.hasNext();) {
            const auto one = m.next();
            if (one.captured(2).toUtf8() == relNs) {
                relPrefix = one.captured(1).toUtf8();
                break;
            }
        }
    }
    const bool declare = relPrefix.isEmpty();
    if (declare) relPrefix = "r";
    Tag list;
    const bool have = findStart(xml, "pivotCaches", &list) && !list.selfClosing;
    const QByteArray prefix = have ? QByteArray(xmlscan::prefixOf(list.name)) : QByteArray(xmlscan::prefixOf(root.name));
    QByteArray elements;
    for (const auto &[id, rel] : caches)
        elements += "<" + prefix + "pivotCache cacheId=\"" + QByteArray::number(id) + "\" " + relPrefix + ":id=\"" + rel.toUtf8() + "\"" + (declare ? " xmlns:r=\"" + relNs + "\"" : QByteArray()) + "/>";
    if (have) {
        Tag close;
        if (!findEnd(xml, list, &close)) return false;
        *out = xml.left(close.start) + elements + xml.mid(close.start);
        return true;
    }
    const QByteArray made = "<" + prefix + "pivotCaches>" + elements + "</" + prefix + "pivotCaches>";
    // (before the first child that follows the list in the format: smartTagPr, smartTagTypes, webPublishing, fileRecoveryPr, webPublishObjects, extLst)
    static const char *const after[] = {"smartTagPr", "smartTagTypes", "webPublishing", "fileRecoveryPr", "webPublishObjects", "extLst"};
    Tag t;
    qsizetype pos = root.end;
    int depth = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                *out = xml.left(t.start) + made + xml.mid(t.start);
                return true;
            }
            continue;
        }
        if (depth == 0)
            for (const char *name : after)
                if (t.local == name) {
                    *out = xml.left(t.start) + made + xml.mid(t.start);
                    return true;
                }
        if (!t.selfClosing) ++depth;
    }
    return false;
}

namespace {

// Where a part's own relationships are kept: "/xl/worksheets/sheet2.xml" has "/xl/worksheets/_rels/sheet2.xml.rels".
QString relationshipsPartOf(const QString &part)
{
    const int slash = int(part.lastIndexOf(QLatin1Char('/')));
    return (slash < 0 ? QString() : part.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? part : part.mid(slash + 1)) + QStringLiteral(".rels");
}

class ZipSink : public PartSink {
public:
    explicit ZipSink(ZipWriter *zip) : m_zip(zip) {}
    void write(const char *data, qsizetype size) override { m_zip->write(data, size); }

private:
    ZipWriter *m_zip;
};

class BufferSink : public PartSink {
public:
    void write(const char *data, qsizetype size) override { bytes.append(data, size); }
    QByteArray bytes;
};

// The workbook part with its `workbookProtection` made from the settings, in place of the file's (taken out when there is nothing to protect), or where the format has it (before the views).
bool patchWorkbookProtection(const QByteArray &xml, const WorkbookProtection &p, QByteArray *out)
{
    Tag root;
    if (!xmlscan::nextTag(xml, 0, &root) || root.closing) return false;
    const QByteArray prefix(xmlscan::prefixOf(root.name));
    const QByteArray element = workbookProtectionElement(p, prefix);
    Tag t;
    if (findStart(xml, "workbookProtection", &t)) {
        qsizetype end = t.end;
        if (!t.selfClosing) {
            Tag close;
            if (!findEnd(xml, t, &close)) return false;
            end = close.end;
        }
        *out = xml.left(t.start) + element + xml.mid(end);
        return true;
    }
    if (element.isEmpty()) {
        *out = xml;
        return true;
    }
    Tag at;
    if (!findStart(xml, "bookViews", &at) && !findStart(xml, "sheets", &at)) return false;
    *out = xml.left(at.start) + element + xml.mid(at.start);
    return true;
}

// The workbook part with its `customWorkbookViews` made from the views, in place of the file's (taken out when there are none), or where the format has it (after the calculation
// settings, before the pivot caches and the rest).
bool stripCustomSheetViews(const QByteArray &xml, const QSet<QString> &guids, QByteArray *out)
{
    *out = xml;
    Tag container, closeC;
    if (!findStart(xml, "customSheetViews", &container) || container.selfClosing) return true;
    if (!findEnd(xml, container, &closeC)) return false;
    QByteArray body;
    qsizetype cursor = container.end, scan = container.end;
    int remaining = 0, removed = 0;
    Tag t;
    while (xmlscan::nextTag(xml, scan, &t) && t.start < closeC.start) {
        scan = t.end;
        if (t.closing || t.local != "customSheetView") continue;
        qsizetype end = t.end;
        if (!t.selfClosing) {
            Tag c;
            if (!findEnd(xml, t, &c)) return false;
            end = c.end;
        }
        scan = end;
        const QByteArray tagBytes = xml.mid(t.start, t.end - t.start);
        qsizetype vs = 0, ve = 0;
        const bool drop = xmlscan::attributeValue(tagBytes, "guid", &vs, &ve) && guids.contains(QString::fromUtf8(tagBytes.mid(vs, ve - vs)).toUpper());
        if (!drop) {
            ++remaining;
            continue;
        }
        body += xml.mid(cursor, t.start - cursor);
        cursor = end;
        ++removed;
    }
    if (removed == 0) return true;
    body += xml.mid(cursor, closeC.start - cursor);
    *out = remaining == 0 ? xml.left(container.start) + xml.mid(closeC.end) : xml.left(container.end) + body + xml.mid(closeC.start);
    return true;
}

bool patchCustomViews(const QByteArray &xml, const QVector<CustomView> &views, QByteArray *out)
{
    Tag root;
    if (!xmlscan::nextTag(xml, 0, &root) || root.closing) return false;
    const QByteArray prefix(xmlscan::prefixOf(root.name));
    const QByteArray element = customWorkbookViewsElement(views, prefix);
    Tag t;
    if (findStart(xml, "customWorkbookViews", &t)) {
        qsizetype end = t.end;
        if (!t.selfClosing) {
            Tag close;
            if (!findEnd(xml, t, &close)) return false;
            end = close.end;
        }
        *out = xml.left(t.start) + element + xml.mid(end);
        return true;
    }
    if (element.isEmpty()) {
        *out = xml;
        return true;
    }
    qsizetype at = -1;
    for (const char *later : {"pivotCaches", "smartTagPr", "smartTagTypes", "webPublishing", "fileRecoveryPr", "webPublishObjects", "extLst"}) {
        Tag l;
        if (findStart(xml, later, &l) && (at < 0 || l.start < at)) at = l.start;
    }
    if (at < 0) at = xml.lastIndexOf("</");
    if (at < 0) return false;
    *out = xml.left(at) + element + xml.mid(at);
    return true;
}
} // namespace

// The part that names the one kind of cell metadata a formula that spills has (a dynamic array): its type, its properties, and one cell metadata of it (`cm` 1 in a cell).
QByteArray dynamicArrayMetadataXml()
{
    return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                      "<metadata xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:xda=\"http://schemas.microsoft.com/office/spreadsheetml/2017/dynamicarray\">"
                      "<metadataTypes count=\"1\"><metadataType name=\"XLDAPR\" minSupportedVersion=\"120000\" copy=\"1\" pasteAll=\"1\" pasteValues=\"1\" merge=\"1\" splitFirst=\"1\" rowColShift=\"1\" "
                      "clearFormats=\"1\" clearComments=\"1\" assign=\"1\" coerce=\"1\" cellMeta=\"1\"/></metadataTypes>"
                      "<futureMetadata name=\"XLDAPR\" count=\"1\"><bk><extLst><ext uri=\"{bdbb8cdc-fa1e-496e-a857-3c3f30c029c3}\"><xda:dynamicArrayProperties fDynamic=\"1\" fCollapsed=\"0\"/></ext></extLst></bk></futureMetadata>"
                      "<cellMetadata count=\"1\"><bk><rc t=\"1\" v=\"0\"/></bk></cellMetadata></metadata>");
}

bool saveXlsx(const Workbook &book, const SaveChanges &requestedIn, QByteArray *out, QString *error, SaveReport *report, const std::atomic<bool> *cancel)
{
    SaveReport local;
    SaveReport &rep = report ? *report : local;
    rep = SaveReport();
    QString why;
    auto fail = [&](const QString &text) {
        if (error) *error = text;
        return false;
    };
    // A workbook read from the older binary form has no package yet: the first save writes one from what was read (xlsxbase.h), and the changes are put in that.
    Package baseFile;
    std::vector<std::pair<int, NoteOp>> conversations;   // the conversations of comments an OpenDocument workbook has, to be put as the changes of a person are
    const Package *base = &book.package();
    if (!base->isLazy() && book.isConverted()) {
        QByteArray bytes;
        if (!writeBaseXlsx(book, &bytes, &why, cancel, &rep.notes, requestedIn.keepOdfObjects, int(requestedIn.newExternalLinks.size()), requestedIn.dropExternalLinks, requestedIn.keepOdfNotes,
                           requestedIn.keepOldStorages ? kBaseKeepStorages : (requestedIn.targetKind == QLatin1String("xlsm") || requestedIn.targetKind == QLatin1String("xltm") || requestedIn.targetKind == QLatin1String("xlam") ? kBaseKeepProject : 0),
                           &conversations)) return fail(why);
        if (!baseFile.readLazy(bytes, &why)) return fail(why);
        base = &baseFile;
    }
    // The conversations of comments an OpenDocument workbook has are put as the changes of a person to those notes are (a note the changes name is theirs).
    SaveChanges withConversations;
    if (!conversations.empty()) {
        withConversations = requestedIn;
        std::set<std::pair<int, quint64>> named;
        for (const auto &[sheet, changes] : requestedIn.sheets)
            for (const NoteOp &o : changes.noteOps) named.insert({sheet, noteKey(o.row, o.col)});
        std::set<int> touched;
        for (auto &[sheet, op] : conversations) {
            if (!named.insert({sheet, noteKey(op.row, op.col)}).second) continue;
            withConversations.sheets[sheet].noteOps.push_back(std::move(op));
            touched.insert(sheet);
        }
        for (const int sheet : touched) {
            std::vector<NoteOp> &ops = withConversations.sheets[sheet].noteOps;
            std::stable_sort(ops.begin(), ops.end(), [](const NoteOp &a, const NoteOp &b) { return a.row != b.row ? a.row < b.row : a.col < b.col; });
        }
    }
    const SaveChanges &requested = conversations.empty() ? requestedIn : withConversations;
    const Package &package = *base;
    if (!package.isLazy()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook was not opened from a file this program can save over."));
    // ---- a sheet that gets its first drawing is given the relationship that names it, and the element in its XML (the sheet's changes say so)
    SaveChanges adjusted;
    const SaveChanges *useChanges = &requested;
    std::map<int, QString> newDrawingRel;   // by the sheet's place: the id of the relationship from the sheet to the drawing that is made for it
    if (!requested.addedObjects.empty()) {
        adjusted = requested;
        useChanges = &adjusted;
        qint64 objects = 0;
        for (const auto &[sheet, add] : requested.addedObjects) {
            if (sheet < 0 || sheet >= book.info().sheets.size()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A change is to a sheet the workbook does not have."));
            const SheetEntry &e = book.info().sheets[sheet];
            if (e.deleted || add.objects.empty()) continue;
            objects += qint64(add.objects.size());
            if ((e.kind != SheetKind::Worksheet && !(e.kind == SheetKind::Chartsheet && e.isNew)) || add.part.isEmpty() || objects > kMaxAddedObjects)
                return fail(QCoreApplication::translate("jp::office::sheet::Save", "Objects were put on a sheet this program can't put them on."));
            if (!e.isNew && !drawingPartOf(package, e.part).isEmpty()) continue;
            RelationshipIds used;
            if (!e.isNew)
                for (const Relationship &r : package.relationships(e.part)) used << r.id;
            else if (const auto own = requested.sheets.find(sheet); own != requested.sheets.end() && !own->second.copyFromPart.isEmpty())
                for (const Relationship &r : package.relationships(own->second.copyFromPart)) used << r.id;   // (a copy keeps the ids its links have)
            const QString id = used.takeFree();
            newDrawingRel[sheet] = id;
            adjusted.sheets[sheet].drawingRelId = id;
        }
    }
    // ---- pictures in headers and footers that a person put in, changed, or took out: the sheet is given the element that names their drawing (or loses it), and the drawing and its images are
    // made below. What is planned here is by the sheet's place.
    struct HeaderWrite {
        int sheet = 0;
        bool remove = false;
        QString fileRel;                       // the relationship the file has from the sheet to the drawing (empty if none)
        QString relId;                         // the one the sheet names it by now
        bool newRel = false;
        bool retarget = false;                 // the sheet's link is kept and made to name the drawing made for it (the one it had is shared with another sheet)
        QString vmlPart;
        bool newVml = false;
        QVector<HeaderPicture> pictures;
        std::vector<QString> imageParts;       // the part of each picture's image
        std::vector<bool> imageIsNew;
    };
    std::vector<HeaderWrite> headerWrites;
    {
        QSet<QString> taken;
        bool takenFilled = false;
        qint64 added = 0;
        for (const auto &[sheet, sc] : requested.sheets) {
            if (!sc.setPage || sheet < 0 || sheet >= book.info().sheets.size()) continue;
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.deleted || se.kind != SheetKind::Worksheet) continue;
            const HeaderFooter &hf = sc.page.headerFooter;
            HeaderFooter fileHf;
            const bool inFile = !se.isNew && sc.copyFromPart.isEmpty();
            if (inFile && !hf.drawingRel.isEmpty()) {
                fileHf.drawingRel = hf.drawingRel;
                book.readHeaderPictures(se.part, &fileHf);
            }
            if (fileHf.pictures == hf.pictures) continue;
            HeaderWrite w;
            w.sheet = sheet;
            w.pictures = hf.pictures;
            if (w.pictures.size() > kMaxHeaderPictures) w.pictures.resize(kMaxHeaderPictures);
            w.remove = w.pictures.isEmpty();
            if (inFile && !hf.drawingRel.isEmpty()) {
                const Relationship rel = package.relationship(se.part, hf.drawingRel);
                if (!rel.id.isEmpty() && !rel.external && rel.type.endsWith(QLatin1String("/vmlDrawing")) && package.hasPart(rel.target)) {
                    w.fileRel = rel.id;
                    w.vmlPart = rel.target;
                }
            }
            if (w.remove && w.fileRel.isEmpty()) continue;   // (nothing in the file to take out)
            // a drawing that another sheet (or its notes) names too is not changed for this one: it gets a drawing of its own, and the other keeps the one it has
            bool shared = false;
            if (!w.fileRel.isEmpty()) {
                for (int other = 0; other < book.info().sheets.size() && !shared; ++other) {
                    const SheetEntry &oe = book.info().sheets[other];
                    if (other == sheet || oe.deleted || oe.isNew || oe.part.isEmpty()) continue;
                    for (const Relationship &r : package.relationshipsOfType(oe.part, QStringLiteral("/vmlDrawing")))
                        if (!r.external && r.target.compare(w.vmlPart, Qt::CaseInsensitive) == 0) shared = true;
                }
            }
            if (!takenFilled) {
                for (const QString &n : package.partNames()) taken.insert(n.toLower());
                takenFilled = true;
            }
            if (!w.remove) {
                if (shared) {
                    w.retarget = true;
                    w.vmlPart.clear();
                }
                if (w.vmlPart.isEmpty()) {
                    w.newVml = true;
                    w.vmlPart = freePartName(QStringLiteral("/xl/drawings/vmlDrawing"), QStringLiteral(".vml"), taken);
                    taken.insert(w.vmlPart.toLower());
                }
                if (!w.fileRel.isEmpty()) {
                    w.relId = w.fileRel;   // (a link kept, even when it is made to name another drawing)
                } else {
                    RelationshipIds used;
                    if (!se.isNew) {
                        for (const Relationship &r : package.relationships(se.part)) used << r.id;
                    } else if (!sc.copyFromPart.isEmpty()) {
                        for (const Relationship &r : package.relationships(sc.copyFromPart)) used << r.id;
                    }
                    if (const auto d = newDrawingRel.find(sheet); d != newDrawingRel.end()) used << d->second;
                    w.relId = used.takeFree();
                    w.newRel = true;
                }
                for (const HeaderPicture &pic : std::as_const(w.pictures)) {
                    QString part;
                    for (const HeaderPicture &old : std::as_const(fileHf.pictures))
                        if (old.place == pic.place && old.image == pic.image && !old.part.isEmpty() && package.hasPart(old.part)) part = old.part;
                    const bool isNew = part.isEmpty();
                    if (isNew) {
                        added += pic.image.size();
                        if (pic.image.isEmpty() || pic.image.size() > kMaxHeaderPictureBytes || added > kMaxAddedBytes)
                            return fail(QCoreApplication::translate("jp::office::sheet::Save", "A picture in a header or footer is too large to be saved."));
                        const QString ext = headerPictureContentType(pic.extension).isEmpty() ? QStringLiteral("png") : pic.extension.toLower();
                        part = freePartName(QStringLiteral("/xl/media/hfimage"), QStringLiteral(".") + ext, taken);
                        taken.insert(part.toLower());
                    }
                    w.imageParts.push_back(part);
                    w.imageIsNew.push_back(isNew);
                }
            }
            headerWrites.push_back(std::move(w));
        }
    }
    if (!headerWrites.empty()) {
        if (useChanges == &requested) {
            adjusted = requested;
            useChanges = &adjusted;
        }
        for (const HeaderWrite &w : headerWrites) {
            adjusted.sheets[w.sheet].hfSet = true;
            adjusted.sheets[w.sheet].hfRel = w.remove ? QString() : w.relId;
            rep.headerDrawings[w.sheet] = w.remove ? QString() : w.relId;
        }
    }
    // ---- embedded objects that a person put on sheets, replaced, or took out: the parts and relationships they need are planned here (the sheets' changes get the new elements and the ids), and made
    // below. The objects of the workbook are counted against the caps, from the sizes the package gives (nothing is inflated for it); only a save that adds or replaces an object needs the count, and
    // the objects the file already has never make a save fail: those the reader would have left out are not counted, and a part many objects name is counted once.
    struct OleWrite {
        int sheet = 0;
        struct NewPart {
            QString part, contentType, relType, relId;
            QByteArray bytes;
        };
        std::vector<NewPart> parts;
        QStringList released;   // the sheet's relationships the old objects and pictures were named by
        // what the sheet's legacy drawing is to do for them: a shape taken out, given another picture, or put in (by its number); the picture is the part's name
        struct Shape {
            enum class What { Add, Retarget, Remove, Reanchor } what = What::Add;
            qint64 shapeId = 0;
            QString picturePart;
            DrawingAnchor anchor;
        };
        std::vector<Shape> shapes;
    };
    std::vector<OleWrite> oleWrites;
    bool oleEdited = false;
    for (const auto &entry : requested.oleObjects) oleEdited = oleEdited || !entry.second.empty();
    if (oleEdited) {
        auto tooMany = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "The embedded objects of the workbook come to more than a file can hold.")); };
        auto notSo = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "Embedded objects were put on a sheet this program can't put them on, or one that is not there.")); };
        auto tooBigTail = [&] {
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "A sheet has more than %1 MB after its cells, which is too much to change its embedded objects.").arg(QString::number(sheetTailLimit() / 1048576.0, 'g', 3)));
        };
        const auto relationshipFits = [&](const Relationship &r) {
            return !r.id.isEmpty() && !r.external && (r.type.endsWith(QLatin1String("/oleObject")) || r.type.endsWith(QLatin1String("/package"))) && r.target.startsWith(QLatin1String("/xl/embeddings/"), Qt::CaseInsensitive)
                   && package.hasPart(r.target);
        };
        // the sheets the edits touch: each tail is read once, here
        std::map<int, SheetOleTail> tails;
        bool admits = false;
        for (const auto &[sheet, edit] : requested.oleObjects) {
            if (edit.empty()) continue;
            if (sheet < 0 || sheet >= book.info().sheets.size()) return notSo();
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.deleted || se.kind != SheetKind::Worksheet) return notSo();
            admits = admits || !edit.add.empty() || !edit.replace.empty();
            if (se.isNew) continue;
            const TailRead got = readSheetOleTail(package, se.part, &tails[sheet]);
            if (got == TailRead::TooBig) return tooBigTail();
            if (got == TailRead::Ok && tails[sheet].children.size() >= size_t(kMaxOleChildren))
                return fail(QCoreApplication::translate("jp::office::sheet::Save", "A sheet has too many embedded objects (%1 or more) for this program to change them.").arg(kMaxOleChildren));
            if (got != TailRead::Ok) return notSo();
        }
        // what the workbook's own objects come to, but for those the edits take away or replace (as the reader keeps them: the ones it left out are left out here)
        ole::ObjectBudget budget;
        QSet<QString> counted;
        if (admits) {
            for (int sheet = 0; sheet < book.info().sheets.size(); ++sheet) {
                const SheetEntry &se = book.info().sheets[sheet];
                if (se.deleted || se.isNew || se.part.isEmpty() || se.kind != SheetKind::Worksheet) continue;
                bool named = false;
                for (const Relationship &r : package.relationships(se.part))
                    if (relationshipFits(r)) named = true;
                if (!named) continue;
                SheetOleTail other;
                const SheetOleTail *tail = &other;
                if (const auto own = tails.find(sheet); own != tails.end()) {
                    tail = &own->second;
                } else if (readSheetOleTail(package, se.part, &other) != TailRead::Ok) {
                    continue;   // (a sheet the edits do not touch is never a reason to fail: one this big was not read, so it holds no objects)
                }
                const auto edit = requested.oleObjects.find(sheet);
                for (size_t i = 0; i < tail->children.size(); ++i) {
                    const OleChild &c = tail->children[i];
                    if (edit != requested.oleObjects.end() && (edit->second.remove.count(int(i)) || edit->second.replace.count(int(i)))) continue;
                    if (!c.hasAnchor || c.progId.isEmpty()) continue;
                    const Relationship rel = package.relationship(se.part, c.objectRel);
                    if (!relationshipFits(rel)) continue;
                    const qint64 size = package.partSize(rel.target);
                    if (size < 0 || size > ole::limits().objectBytes) continue;
                    const Relationship image = c.pictureRel.isEmpty() ? Relationship() : package.relationship(se.part, c.pictureRel);
                    const qint64 pictureSize = !image.id.isEmpty() && !image.external && image.type.endsWith(QLatin1String("/image")) && package.hasPart(image.target) ? package.partSize(image.target) : 0;
                    const qint64 picture = pictureSize >= 0 && pictureSize <= ole::limits().pictureBytes ? pictureSize : 0;
                    const QString partKey = rel.target.toLower(), pictureKey = image.target.toLower();
                    if (budget.admit(counted.contains(partKey) ? 0 : size, picture && !counted.contains(pictureKey) ? picture : 0)) {
                        counted.insert(partKey);
                        if (picture) counted.insert(pictureKey);
                    }
                }
            }
        }
        QSet<QString> taken;
        for (const QString &n : package.partNames()) taken.insert(n.toLower());
        for (const SheetEntry &e : book.info().sheets)
            if (!e.part.isEmpty()) taken.insert(e.part.toLower());
        qint64 oleBytes = 0;
        adjusted = useChanges == &requested ? requested : adjusted;
        useChanges = &adjusted;
        for (const auto &[sheet, edit] : requested.oleObjects) {
            if (edit.empty()) continue;
            const SheetEntry &se = book.info().sheets[sheet];
            std::vector<OleChild> children;
            qint64 shape = 1024;
            QStringList usedIds;
            const auto own = requested.sheets.find(sheet);
            if (!se.isNew) {
                const SheetOleTail &tail = tails[sheet];
                children = tail.children;
                shape = std::max(shape, tail.largestShape);
                for (const Relationship &r : package.relationships(se.part)) {
                    usedIds << r.id;
                    // (the shape numbers of every legacy drawing: the notes', the controls', the header pictures')
                    if (r.external || !r.type.endsWith(QLatin1String("/vmlDrawing")) || package.partSize(r.target) < 0 || package.partSize(r.target) > kMaxNotesDrawingBytes) continue;
                    shape = std::max(shape, largestVmlShapeId(package.part(r.target)));
                }
            } else if (own != requested.sheets.end() && !own->second.copyFromPart.isEmpty()) {
                for (const Relationship &r : package.relationships(own->second.copyFromPart)) usedIds << r.id;   // (a copy keeps the ids its links have)
            }
            // (notes, controls, and header pictures put in with the same save take numbers above the file's: the objects' are above those)
            if (own != requested.sheets.end()) {
                shape += qint64(own->second.noteOps.size()) + qint64(own->second.controlsNow.size());
                if (own->second.setPage) shape += kMaxHeaderPictures;
            }
            for (int index : edit.remove)
                if (index < 0 || index >= int(children.size())) return notSo();
            for (const auto &[index, anchor] : edit.reanchor)
                if (index < 0 || index >= int(children.size()) || edit.remove.count(index) || !children[size_t(index)].hasAnchor) return notSo();
            for (const auto &[index, object] : edit.replace) {
                if (index < 0 || index >= int(children.size()) || edit.remove.count(index)) return notSo();
                // (only an object of ours is given new bytes: another program's is kept as it is)
                const Relationship rel = package.relationship(se.part, children[size_t(index)].objectRel);
                if (!relationshipFits(rel) || ole::kindOfProgId(children[size_t(index)].progId) == ole::Kind::Other || !object.isOurs || ole::kindOfProgId(object.progId) != ole::kindOfProgId(children[size_t(index)].progId)
                    || package.partSize(rel.target) < 0 || package.partSize(rel.target) > ole::limits().objectBytes || !ole::looksLikePackage(package.part(rel.target)))
                    return notSo();
            }
            OleWrite w;
            w.sheet = sheet;
            OleTailEdit &tail = adjusted.sheets[sheet].ole;
            adjusted.sheets[sheet].oleSet = true;
            tail.remove = edit.remove;
            int counter = 0;
            auto newId = [&] {
                for (;;) {
                    const QString id = QStringLiteral("rIdOle%1").arg(++counter);
                    if (!usedIds.contains(id)) {
                        usedIds << id;
                        return id;
                    }
                }
            };
            // (a replaced object's picture is written only where the object has an `objectPr` to name it: else the part would be named by nothing.) An object of ours is written as a package of
            // its kind; one of another program as the parts it was read from (its bytes, the type of its part, its picture as the file had it). A picture is the PNG the object has, else the
            // one the file had, else none: a save never fails over a picture.
            auto putParts = [&](const ole::EmbeddedObject &object, QString *objectRel, QString *pictureRel, QString *picturePart, bool withPicture, bool foreign) {
                if (object.partBytes.isEmpty() || object.partBytes.size() > ole::limits().objectBytes) return false;
                if (foreign ? object.isOurs : (!object.isOurs || !ole::looksLikePackage(object.partBytes))) return false;
                const bool png = withPicture && !object.previewPng.isEmpty() && object.previewPng.startsWith("\x89PNG");
                const bool other = withPicture && !png && !object.otherPicture.isEmpty() && !object.otherPictureExt.isEmpty();
                const qint64 pictureBytes = png ? object.previewPng.size() : other ? object.otherPicture.size() : 0;
                if (!budget.admit(object.partBytes.size(), pictureBytes)) return false;
                oleBytes += object.partBytes.size() + pictureBytes;
                if (oleBytes > kMaxAddedBytes) return false;
                OleWrite::NewPart objectPart, picture;
                if (foreign) {
                    const QString extension = object.origin.contains(QLatin1Char('.')) ? object.origin.mid(object.origin.lastIndexOf(QLatin1Char('.')) + 1).toLower() : QStringLiteral("bin");
                    objectPart.part = freePartName(QStringLiteral("/xl/embeddings/oleObject"), QStringLiteral(".") + extension, taken);
                    objectPart.contentType = !object.partType.isEmpty() ? object.partType : QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject");
                    objectPart.relType = object.relType == QLatin1String("package") ? QStringLiteral("package") : QStringLiteral("oleObject");
                } else {
                    const ole::Kind kind = object.kind();
                    objectPart.part = freePartName(QStringLiteral("/xl/embeddings/object"), QStringLiteral(".") + ole::extensionOf(kind), taken);
                    objectPart.contentType = kind == ole::Kind::Sheet ? QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet")
                                                                       : QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document");
                    objectPart.relType = QStringLiteral("package");
                }
                taken.insert(objectPart.part.toLower());
                objectPart.bytes = object.partBytes;
                *objectRel = objectPart.relId = newId();
                w.parts.push_back(std::move(objectPart));
                if (png || other) {
                    const QString extension = png ? QStringLiteral("png") : object.otherPictureExt;
                    picture.part = freePartName(QStringLiteral("/xl/media/oleimage"), QStringLiteral(".") + extension, taken);
                    taken.insert(picture.part.toLower());
                    picture.contentType = png ? QStringLiteral("image/png") : !object.otherPictureType.isEmpty() ? object.otherPictureType : QStringLiteral("application/octet-stream");
                    picture.relType = QStringLiteral("image");
                    picture.bytes = png ? object.previewPng : object.otherPicture;
                    *pictureRel = picture.relId = newId();
                    *picturePart = picture.part;
                    w.parts.push_back(std::move(picture));
                }
                return true;
            };
            // what the children that stay still name is not let go of
            QSet<QString> stays;
            for (size_t i = 0; i < children.size(); ++i)
                if (!edit.remove.count(int(i)) && !edit.replace.count(int(i))) stays << children[i].objectRel << children[i].pictureRel;
            auto release = [&](const QString &id) {
                if (!id.isEmpty() && !stays.contains(id) && !w.released.contains(id)) w.released << id;
            };
            for (int index : edit.remove) {
                release(children[size_t(index)].objectRel);
                release(children[size_t(index)].pictureRel);
                if (children[size_t(index)].shapeId > 0) w.shapes.push_back({OleWrite::Shape::What::Remove, children[size_t(index)].shapeId, QString(), DrawingAnchor()});
            }
            for (const auto &[index, object] : edit.replace) {
                QString objectRel, pictureRel, picturePart;
                // (a picture the save has none to replace the file's with is the file's: the child keeps naming it)
                const bool picture = children[size_t(index)].hasObjectPr && !object.previewPng.isEmpty();
                if (!putParts(object, &objectRel, &pictureRel, &picturePart, picture, false)) return tooMany();
                tail.retarget[index] = {objectRel, pictureRel};
                release(children[size_t(index)].objectRel);
                if (!pictureRel.isEmpty()) release(children[size_t(index)].pictureRel);
                else if (!children[size_t(index)].pictureRel.isEmpty()) stays << children[size_t(index)].pictureRel;
                if (children[size_t(index)].shapeId > 0 && !picturePart.isEmpty()) w.shapes.push_back({OleWrite::Shape::What::Retarget, children[size_t(index)].shapeId, picturePart, DrawingAnchor()});
            }
            for (const auto &[index, anchor] : edit.reanchor) {
                tail.reanchor[index] = anchor;
                if (children[size_t(index)].shapeId > 0) w.shapes.push_back({OleWrite::Shape::What::Reanchor, children[size_t(index)].shapeId, QString(), anchor});
            }
            for (const OleObjectEdit::Add &add : edit.add) {
                OleTailEdit::Add a;
                QString picturePart;
                if (!putParts(add.object, &a.objectRel, &a.pictureRel, &picturePart, true, !add.object.isOurs)) return tooMany();
                a.progId = add.object.odfForm != ole::OdfForm::None ? ole::odfProgId(add.object.odfForm, add.object.mediaType) : add.object.progId;
                a.shapeId = ++shape;
                a.anchor = add.anchor;
                if (!picturePart.isEmpty()) w.shapes.push_back({OleWrite::Shape::What::Add, a.shapeId, picturePart, add.anchor});
                tail.add.push_back(std::move(a));
            }
            oleWrites.push_back(std::move(w));
        }
    }
    // ---- a picture behind a sheet's cells that a person put in, changed, or took out: the sheet is given the `picture` element that names its image (or loses it), and the image part and the
    // relationship to it are made below.
    struct BackgroundWrite {
        int sheet = 0;
        bool remove = false;
        QString fileRel;              // the relationship the file has from the sheet to the image (empty if none)
        QString relId;                // the one the sheet names it by now
        bool newRel = false;
        QString imagePart;
        bool imageIsNew = false;
        QByteArray image;
        QString extension;
    };
    std::vector<BackgroundWrite> backgroundWrites;
    {
        // (what a file is read back with is bounded as a whole: the pictures of the sheets saved now must come to no more than that, or some would be left out when it is opened again)
        // (the whole workbook: the sheets saved now with the pictures they are to have, and the others with the pictures the file has)
        const qint64 total = workbookPictureBytes(book, [&](int sheet) -> const PageSetup * {
            const auto it = requested.sheets.find(sheet);
            return it != requested.sheets.end() && it->second.setPage ? &it->second.page : nullptr;
        });
        if (total > kMaxHeaderPictureBytesInBook)
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The pictures in the headers, footers, and backgrounds of the sheets are too large together to be saved."));
        QSet<QString> taken;
        for (const auto &[sheet, sc] : requested.sheets) {
            if (!sc.setPage || sheet < 0 || sheet >= book.info().sheets.size()) continue;
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.deleted || se.kind != SheetKind::Worksheet) continue;
            const SheetBackground &bg = sc.page.background;
            const bool inFile = !se.isNew && sc.copyFromPart.isEmpty();
            PageSetup fileSetup;
            fileSetup.background.rel = inFile ? bg.rel : QString();
            if (inFile && !fileSetup.background.rel.isEmpty()) book.readBackground(se.part, &fileSetup);
            if (fileSetup.background == bg) continue;
            BackgroundWrite w;
            w.sheet = sheet;
            w.remove = bg.isEmpty();
            if (inFile && !bg.rel.isEmpty()) {
                const Relationship rel = package.relationship(se.part, bg.rel);
                if (!rel.id.isEmpty() && !rel.external && rel.type.endsWith(QLatin1String("/image"))) w.fileRel = rel.id;
            }
            if (w.remove && w.fileRel.isEmpty()) continue;   // (nothing in the file to take out)
            if (!w.remove) {
                if (bg.image.size() > kMaxHeaderPictureBytes || !backgroundTypeAllowed(bg.extension) || !backgroundBytesMatch(bg.image, bg.extension))
                    return fail(QCoreApplication::translate("jp::office::sheet::Save", "The picture behind the sheet is too large, or is not a kind of picture that can be saved."));
                w.image = bg.image;
                w.extension = bg.extension.toLower() == QLatin1String("jpg") ? QStringLiteral("jpeg") : bg.extension.toLower();
                if (taken.isEmpty()) {
                    for (const QString &n : package.partNames()) taken.insert(n.toLower());
                    for (const SheetEntry &e : book.info().sheets)
                        if (!e.part.isEmpty()) taken.insert(e.part.toLower());
                }
                // (a changed picture is a new image part under a new relationship; the file's own relationship is released below, and the image it named goes with it unless something else names it)
                w.imageIsNew = true;
                w.imagePart = freePartName(QStringLiteral("/xl/media/bgimage"), QStringLiteral(".") + w.extension, taken);
                taken.insert(w.imagePart.toLower());
                w.newRel = true;
                w.relId = QStringLiteral("rIdBackground");
                if (w.fileRel == w.relId) w.relId = QStringLiteral("rIdBackground2");
            }
            backgroundWrites.push_back(std::move(w));
        }
    }
    if (!backgroundWrites.empty()) {
        if (useChanges == &requested) {
            adjusted = requested;
            useChanges = &adjusted;
        }
        for (const BackgroundWrite &w : backgroundWrites) {
            adjusted.sheets[w.sheet].bgSet = true;
            adjusted.sheets[w.sheet].bgRel = w.remove ? QString() : w.relId;
            rep.backgroundRels[w.sheet] = w.remove ? QString() : w.relId;
        }
    }
    // ---- notes and links that a person put in or took out: the parts and relationships they need are planned here (the ids of the relationships go into the sheets' changes), and made below.
    struct NoteWrite {
        int sheet = 0;
        QString commentsPart, vmlPart;
        bool newComments = false, newVml = false;
        QString commentsRel, vmlRel;     // the relationships that are made (empty: the file has them)
        QStringList threadParts;         // the sheet's parts of threads that the file has
        QString threadPart, threadRel;   // the part made for a sheet that had none, and the relationship to it
        bool newThread = false;
    };
    std::vector<NoteWrite> noteWrites;
    // The drawings of form controls that changed or were made (see formcontrol.h): the legacy drawing that holds their shapes, and, for a sheet that had none, the part and relationship made.
    struct ControlWrite {
        int sheet = 0;
        QString vmlPart, vmlRel;
        bool newVml = false;     // the drawing is made for the controls
        bool inNewNotes = false; // the drawing is the one made for the sheet's notes in this save
    };
    std::vector<ControlWrite> controlWrites;
    struct LinkRel {
        QString id, target;
    };
    std::map<int, std::vector<LinkRel>> newLinkRels;   // by the sheet: the relationships made for the addresses of new links
    std::map<int, QSet<QString>> usedLinkIds;           // by the sheet: the ids of the relationships the links put in use
    {
        QSet<QString> taken;
        bool takenFilled = false;
        for (const auto &[sheet, sc] : requested.sheets) {
            if (sc.noteOps.empty() && sc.links.empty() && sc.unlinks.empty() && sc.controlsNow.empty()) continue;
            if (sheet < 0 || sheet >= book.info().sheets.size()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A change is to a sheet the workbook does not have."));
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.deleted) continue;
            if (se.kind != SheetKind::Worksheet || se.part.isEmpty()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "Notes and links can't be saved on this sheet."));
            if (useChanges == &requested) {
                adjusted = requested;
                useChanges = &adjusted;
            }
            SheetChanges &ac = adjusted.sheets[sheet];
            RelationshipIds used;
            // (a sheet that was added has no relationships in the file; a copy of a sheet has those of the sheet it is copied from, with the ids its links name)
            if (!se.isNew) {
                for (const Relationship &r : package.relationships(se.part)) used << r.id;
            } else if (!sc.copyFromPart.isEmpty()) {
                for (const Relationship &r : package.relationships(sc.copyFromPart)) used << r.id;
            }
            if (const auto d = newDrawingRel.find(sheet); d != newDrawingRel.end()) used << d->second;
            for (const HeaderWrite &w : headerWrites)
                if (w.sheet == sheet && !w.relId.isEmpty()) used << w.relId;
            if (!takenFilled) {
                for (const QString &n : package.partNames()) taken.insert(n.toLower());
                for (const SheetEntry &e : book.info().sheets)
                    if (!e.part.isEmpty()) taken.insert(e.part.toLower());   // (the parts the sheets that were added are to have)
                // (and those the pictures of headers and footers are to have: a drawing of notes and one of pictures made in the same save are two parts, whatever their kinds)
                for (const HeaderWrite &h : headerWrites) {
                    if (!h.vmlPart.isEmpty()) taken.insert(h.vmlPart.toLower());
                    for (const QString &image : h.imageParts) taken.insert(image.toLower());
                }
                for (const BackgroundWrite &b : backgroundWrites)
                    if (!b.imagePart.isEmpty()) taken.insert(b.imagePart.toLower());
                takenFilled = true;
            }
            // (a sheet with no comments part whose notes are only taken away, as after a note was put there and Undo took it back, has nothing to write: no empty part is made)
            QString commentsNow;
            for (const Relationship &r : package.relationshipsOfType(se.part, QStringLiteral("/comments")))
                if (!r.external && package.hasPart(r.target)) {
                    commentsNow = r.target;
                    break;
                }
            const bool onlyRemovals = std::all_of(sc.noteOps.begin(), sc.noteOps.end(), [](const NoteOp &op) { return op.remove; });
            if (!sc.noteOps.empty() && !(commentsNow.isEmpty() && onlyRemovals)) {
                NoteWrite w;
                w.sheet = sheet;
                w.commentsPart = commentsNow;
                w.vmlPart = notesDrawingPart(package, se.part);
                if (w.commentsPart.isEmpty()) {
                    w.newComments = true;
                    w.commentsPart = freePartName(QStringLiteral("/xl/comments"), QStringLiteral(".xml"), taken);
                    taken.insert(w.commentsPart.toLower());
                    w.commentsRel = used.takeFree();
                    used << w.commentsRel;
                }
                if (w.vmlPart.isEmpty()) {
                    w.newVml = true;
                    w.vmlPart = freePartName(QStringLiteral("/xl/drawings/vmlDrawing"), QStringLiteral(".vml"), taken);
                    taken.insert(w.vmlPart.toLower());
                    w.vmlRel = used.takeFree();
                    used << w.vmlRel;
                    ac.legacyRelId = w.vmlRel;
                }
                for (const Relationship &r : package.relationshipsOfType(se.part, QStringLiteral("/threadedComment")))
                    if (!r.external && package.hasPart(r.target)) w.threadParts << r.target;
                if (w.threadParts.isEmpty() && opsHaveThreads(sc.noteOps)) {
                    w.newThread = true;
                    w.threadPart = freePartName(QStringLiteral("/xl/threadedComments/threadedComment"), QStringLiteral(".xml"), taken);
                    taken.insert(w.threadPart.toLower());
                    w.threadRel = used.takeFree();
                    used << w.threadRel;
                }
                noteWrites.push_back(w);
            }
            if (!sc.controlsNow.empty()) {
                ControlWrite w;
                w.sheet = sheet;
                for (const FormControl &c : sc.controlsWas)
                    if (!c.vmlPart.isEmpty()) {
                        w.vmlPart = c.vmlPart;
                        break;
                    }
                if (w.vmlPart.isEmpty()) {
                    // (the sheet's notes share their drawing with its controls)
                    for (const NoteWrite &n : noteWrites)
                        if (n.sheet == sheet) {
                            w.vmlPart = n.vmlPart;
                            w.inNewNotes = n.newVml;
                        }
                    if (w.vmlPart.isEmpty()) w.vmlPart = notesDrawingPart(package, se.part);
                    if (w.vmlPart.isEmpty()) {
                        w.newVml = true;
                        w.vmlPart = freePartName(QStringLiteral("/xl/drawings/vmlDrawing"), QStringLiteral(".vml"), taken);
                        taken.insert(w.vmlPart.toLower());
                        w.vmlRel = used.takeFree();
                        used << w.vmlRel;
                        ac.legacyRelId = w.vmlRel;
                    }
                }
                controlWrites.push_back(w);
            }
            // addresses outside the workbook: a link to one the sheet already has a relationship for uses it
            if (!sc.links.empty()) {
                ac.links = sc.links;
                QHash<QString, QString> known;
                if (!se.isNew)
                    for (const Relationship &r : package.relationshipsOfType(se.part, QStringLiteral("/hyperlink")))
                        if (r.external) known.insert(r.target, r.id);
                for (LinkSpec &l : ac.links) {
                    if (l.target.isEmpty()) {
                        l.relId.clear();
                        continue;
                    }
                    const auto k = known.constFind(l.target);
                    if (k != known.constEnd()) {
                        l.relId = k.value();
                        usedLinkIds[sheet].insert(l.relId);
                        continue;
                    }
                    const QString id = used.takeFree();
                    used << id;
                    known.insert(l.target, id);
                    l.relId = id;
                    newLinkRels[sheet].push_back({id, l.target});
                    usedLinkIds[sheet].insert(id);
                }
            }
        }
    }
    // ---- the legacy drawing's shapes for the embedded objects: the drawing is the sheet's notes' (or controls') when it has one, else one is made for it; the shape of an object taken out or
    // changed is found by its number, and a picture's relationship from the drawing is let go of when no other shape names it
    struct OleVmlWrite {
        int sheet = 0;
        QString vmlPart;
        bool newVml = false;       // the drawing is made here (the notes' or controls' made in this save is one too: it is in `newEntries`)
        bool madeAlready = false;  // it is made by the notes or the controls of this save
        QString vmlRel;            // the relationship of the sheet to it, when this block makes the drawing
        OleVmlEdit edit;
        std::vector<std::pair<QString, QString>> newRels;   // the relationships of the drawing to the pictures: (the id, the picture's part)
    };
    std::vector<OleVmlWrite> oleVmlWrites;
    std::vector<std::pair<QString, QStringList>> oleVmlReleased;   // the drawing's relationships to pictures that are let go of
    {
        QSet<QString> taken;
        bool takenFilled = false;
        for (const OleWrite &w : oleWrites) {
            if (w.shapes.empty()) continue;
            const SheetEntry &se = book.info().sheets[w.sheet];
            OleVmlWrite v;
            v.sheet = w.sheet;
            for (const NoteWrite &n : noteWrites)
                if (n.sheet == w.sheet) {
                    v.vmlPart = n.vmlPart;
                    v.newVml = v.madeAlready = n.newVml;
                }
            if (v.vmlPart.isEmpty())
                for (const ControlWrite &c : controlWrites)
                    if (c.sheet == w.sheet) {
                        v.vmlPart = c.vmlPart;
                        v.newVml = v.madeAlready = c.newVml || c.inNewNotes;
                    }
            if (v.vmlPart.isEmpty() && !se.isNew) v.vmlPart = notesDrawingPart(package, se.part);
            bool hasShapeToChange = false;
            for (const OleWrite::Shape &s : w.shapes) hasShapeToChange = hasShapeToChange || s.what == OleWrite::Shape::What::Add;
            QByteArray was;
            if (!v.newVml && !v.vmlPart.isEmpty() && package.hasPart(v.vmlPart) && package.partSize(v.vmlPart) <= kMaxNotesDrawingBytes) was = package.part(v.vmlPart);
            if (v.vmlPart.isEmpty()) {
                // (nothing to take out of a drawing that is not there)
                if (!hasShapeToChange) continue;
                if (!takenFilled) {
                    for (const QString &n : package.partNames()) taken.insert(n.toLower());
                    for (const SheetEntry &e : book.info().sheets)
                        if (!e.part.isEmpty()) taken.insert(e.part.toLower());
                    for (const HeaderWrite &h : headerWrites)
                        if (!h.vmlPart.isEmpty()) taken.insert(h.vmlPart.toLower());
                    for (const OleVmlWrite &o : oleVmlWrites) taken.insert(o.vmlPart.toLower());
                    takenFilled = true;
                }
                v.newVml = true;
                v.vmlPart = freePartName(QStringLiteral("/xl/drawings/vmlDrawing"), QStringLiteral(".vml"), taken);
                taken.insert(v.vmlPart.toLower());
                RelationshipIds used;
                if (!se.isNew) {
                    for (const Relationship &r : package.relationships(se.part)) used << r.id;
                } else if (const auto own = requested.sheets.find(w.sheet); own != requested.sheets.end() && !own->second.copyFromPart.isEmpty()) {
                    for (const Relationship &r : package.relationships(own->second.copyFromPart)) used << r.id;
                }
                if (const auto d = newDrawingRel.find(w.sheet); d != newDrawingRel.end()) used << d->second;
                for (const HeaderWrite &h : headerWrites)
                    if (h.sheet == w.sheet && !h.relId.isEmpty()) used << h.relId;
                if (const auto lr = newLinkRels.find(w.sheet); lr != newLinkRels.end())
                    for (const LinkRel &l : lr->second) used << l.id;
                for (const OleWrite::NewPart &p : w.parts) used << p.relId;
                v.vmlRel = used.takeFree();
                adjusted.sheets[w.sheet].legacyRelId = v.vmlRel;
            }
            // the relationships the drawing has now, which the ones made for new pictures do not take
            RelationshipIds relIds;
            if (!v.newVml)
                for (const Relationship &r : package.relationships(v.vmlPart)) relIds << r.id;
            std::set<qint64> gone;
            for (const OleWrite::Shape &s : w.shapes)
                if (s.what == OleWrite::Shape::What::Remove || s.what == OleWrite::Shape::What::Retarget) gone.insert(s.shapeId);
            if (!gone.empty() && !was.isEmpty()) {
                QSet<QString> kept;
                QStringList letGo;
                for (const auto &[shape, id] : vmlPictureRelationships(was, gone, &kept))
                    if (!kept.contains(id) && !letGo.contains(id)) letGo << id;
                if (!letGo.isEmpty()) oleVmlReleased.emplace_back(v.vmlPart, letGo);
            }
            for (const OleWrite::Shape &s : w.shapes) {
                if (s.what == OleWrite::Shape::What::Remove) {
                    v.edit.remove.insert(s.shapeId);
                    continue;
                }
                if (s.what == OleWrite::Shape::What::Reanchor) {
                    v.edit.reanchor[s.shapeId] = s.anchor;
                    continue;
                }
                const QString id = relIds.takeFree();
                v.newRels.emplace_back(id, s.picturePart);
                if (s.what == OleWrite::Shape::What::Retarget) v.edit.retarget[s.shapeId] = id;
                else v.edit.add.push_back({s.shapeId, id, s.anchor});
            }
            if (v.edit.remove.empty() && v.edit.retarget.empty() && v.edit.reanchor.empty() && v.edit.add.empty()) continue;
            oleVmlWrites.push_back(std::move(v));
        }
    }
    // ---- tables made or taken out: the sheet gets the links to their parts (and loses those of the parts taken out), planned here by the sheet's place
    struct TableLink {
        int sheet = 0;
        QString part, relId;
        QByteArray xml;
        bool remove = false;
    };
    std::vector<TableLink> tableLinks;
    if (!requested.addedTables.empty() || !requested.removedTables.empty()) {
        if (useChanges == &requested) {
            adjusted = requested;
            useChanges = &adjusted;
        }
        QSet<QString> takenParts;
        for (const QString &n : package.partNames()) takenParts.insert(n.toLower());
        qint64 bytesOfTables = 0;
        std::map<int, RelationshipIds> usedIds;
        auto idsOf = [&](int sheet) -> RelationshipIds & {
            auto it = usedIds.find(sheet);
            if (it != usedIds.end()) return it->second;
            const SheetEntry &se = book.info().sheets[sheet];
            RelationshipIds used;
            if (!se.isNew) {
                for (const Relationship &r : package.relationships(se.part)) used << r.id;
            } else if (const auto own = requested.sheets.find(sheet); own != requested.sheets.end() && !own->second.copyFromPart.isEmpty()) {
                for (const Relationship &r : package.relationships(own->second.copyFromPart)) used << r.id;
            }
            if (const auto d = newDrawingRel.find(sheet); d != newDrawingRel.end()) used << d->second;
            for (const HeaderWrite &w : headerWrites)
                if (w.sheet == sheet && !w.relId.isEmpty()) used << w.relId;
            for (const NoteWrite &nw : noteWrites)
                if (nw.sheet == sheet) used << nw.commentsRel << nw.vmlRel;
            if (const auto lr = newLinkRels.find(sheet); lr != newLinkRels.end())
                for (const LinkRel &l : lr->second) used << l.id;
            return usedIds.emplace(sheet, used).first->second;
        };
        for (const SaveChanges::RemovedTable &gone : requested.removedTables) {
            if (gone.sheet < 0 || gone.sheet >= book.info().sheets.size()) continue;
            const SheetEntry &se = book.info().sheets[gone.sheet];
            if (se.deleted || se.isNew || se.part.isEmpty()) continue;
            for (const Relationship &r : package.relationshipsOfType(se.part, QStringLiteral("/table"))) {
                if (r.external || r.target.compare(gone.part, Qt::CaseInsensitive) != 0) continue;
                TableLink link;
                link.sheet = gone.sheet;
                link.part = r.target;
                link.relId = r.id;
                link.remove = true;
                tableLinks.push_back(link);
                adjusted.sheets[gone.sheet].removeTableRels.push_back(r.id);
            }
        }
        for (const SaveChanges::AddedTable &add : requested.addedTables) {
            if (add.sheet < 0 || add.sheet >= book.info().sheets.size()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A change is to a sheet the workbook does not have."));
            const SheetEntry &se = book.info().sheets[add.sheet];
            if (se.deleted) continue;
            bytesOfTables += add.xml.size();
            if (se.kind != SheetKind::Worksheet || se.part.isEmpty() || add.xml.isEmpty() || bytesOfTables > kMaxAddedBytes || takenParts.contains(add.part.toLower()))
                return fail(QCoreApplication::translate("jp::office::sheet::Save", "A table was made that this program can't put in the file."));
            takenParts.insert(add.part.toLower());
            RelationshipIds &used = idsOf(add.sheet);
            TableLink link;
            link.sheet = add.sheet;
            link.part = add.part;
            link.relId = used.takeFree();
            link.xml = add.xml;
            used << link.relId;
            tableLinks.push_back(link);
            adjusted.sheets[add.sheet].addTableRels.push_back(link.relId);
        }
    }
    // ---- formulas that spill are written as array formulas with the cell metadata that says they are dynamic arrays: the file's own number for it if it has the metadata, else the part is made below
    int dynamicCm = 0;
    bool makeMetadata = false;
    {
        bool any = false;
        for (const auto &entry : requested.sheets)
            for (const SavedCell &c : entry.second.cells)
                if (c.dynamic && c.isFormula && !c.arrayRef.isEmpty()) {
                    any = true;
                    break;
                }
        if (any) {
            const QSet<int> have = book.dynamicCellMetadata();
            if (!have.isEmpty()) {
                dynamicCm = *std::min_element(have.cbegin(), have.cend());
            } else if (!book.hasMetadataPart() && !package.hasPart(QStringLiteral("/xl/metadata.xml")) && !package.hasPart(QStringLiteral("xl/metadata.xml"))) {
                dynamicCm = 1;
                makeMetadata = true;
            }
        }
        if (dynamicCm > 0) {
            if (useChanges == &requested) {
                adjusted = requested;
                useChanges = &adjusted;
            }
            for (auto &entry : adjusted.sheets)
                for (SavedCell &c : entry.second.cells)
                    if (c.dynamic && c.isFormula && !c.arrayRef.isEmpty()) c.cm = dynamicCm;
        }
    }
    const SaveChanges &changes = *useChanges;
    const QByteArray bytes = package.fileBytes();
    QVector<ZipEntry> directory;
    if (!readZipDirectory(bytes, &directory)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file this workbook was opened from is damaged."));
    QHash<QString, int> entryAt;   // by the plain name, the first entry of it
    for (int i = 0; i < directory.size(); ++i) {
        const QString key = plain(directory[i].name);
        if (!entryAt.contains(key)) entryAt.insert(key, i);
    }
    auto entryOfPart = [&](const QString &part) -> int {
        const QString name = package.entryName(part);
        return name.isEmpty() ? -1 : entryAt.value(plain(name), -1);
    };
    auto inflate = [&](int index, QByteArray *data) { return index >= 0 && inflateZipEntry(bytes, directory[index], data); };

    QHash<int, QByteArray> replaced;   // entries written anew from bytes in memory
    QHash<int, int> sheetOfEntry;      // entries streamed through the sheet patcher: the sheet
    QSet<int> dropped;

    // ---- the sheets
    bool anyCellChanged = false;
    for (const auto &[sheet, sc] : changes.sheets) {
        if (sc.empty()) continue;
        if (sheet < 0 || sheet >= book.info().sheets.size()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A change is to a sheet the workbook does not have."));
        if (book.info().sheets[sheet].deleted) continue;   // (it is not in the file)
        if (book.info().sheets[sheet].isNew) {
            // (a sheet that was added is made whole: see below)
            if (!sc.cells.empty()) anyCellChanged = true;
            continue;
        }
        const int index = entryOfPart(book.info().sheets[sheet].part);
        if (index < 0) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A sheet that changed has no part in the file."));
        sheetOfEntry.insert(index, sheet);
        if (!sc.cells.empty()) anyCellChanged = true;
        rep.cellsChanged += qint64(sc.cells.size());
        rep.resultsChanged += qint64(sc.results.size());
    }
    // ---- rows, columns, and cells inserted and deleted: the sheets they move cells on are renumbered, and any sheet (and chart, drawing, note, name, ...) that refers to cells follows
    MoveContext ctx;
    ctx.edits = changes.edits;
    ctx.renames = changes.renames;
    ctx.tableRewrites = changes.tableRewrites;
    ctx.nameRenames = changes.nameRenames;
    ctx.permutes = changes.permutes;
    // (the file's own names: the edits to rows and columns say which sheet by its place, and the file has not been told of the renames yet)
    for (const SheetEntry &se : book.info().sheets) ctx.sheetNames << (se.isNew ? QString() : se.fileName);
    ctx.sheetOps = changes.sheetOps;
    if (changes.rewriteFormulas) {
        auto replay = std::make_shared<LineReplay>(ctx.edits, ctx.sheetNames);
        if (!replay->ok()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The rows and columns of a sheet were changed too often to be saved."));
        ctx.replay = replay;
    }
    const bool moves = !ctx.edits.empty() || !ctx.renames.empty() || !ctx.tableRewrites.empty() || !ctx.nameRenames.empty() || !ctx.sheetOps.empty() || !ctx.permutes.empty();
    QSet<int> moveSheets;   // the sheets (by their place) whose part is made by the mover
    if (moves) {
        anyCellChanged = true;
        for (int sheet = 0; sheet < book.info().sheets.size(); ++sheet) {
            if (book.info().sheets[sheet].kind != SheetKind::Worksheet || book.info().sheets[sheet].deleted || book.info().sheets[sheet].isNew) continue;
            const int index = entryOfPart(book.info().sheets[sheet].part);
            if (index < 0) continue;
            if (cancel && cancel->load()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
            bool needed = movesCellsOf(ctx, sheet);
            if (!needed) {
                // (a sheet the edits do not move cells on may still have what refers to cells that moved: looked at, and left as it is if not)
                ZipEntryDevice device(bytes, directory[index]);
                if (!device.open(QIODevice::ReadOnly)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A sheet of the file could not be read to be saved."));
                if (!moveSheetPart(&device, nullptr, ctx, sheet, &needed, &why, cancel)) return fail(why);
            }
            if (!movesCellsOf(ctx, sheet) && ctx.replay && ctx.replay->movesAnything()) {
                // (a sheet whose formulas name a sheet that has rows or columns moved is written, with the text they have now, whatever else of it the edits change)
                ZipEntryDevice device(bytes, directory[index]);
                if (!device.open(QIODevice::ReadOnly)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A sheet of the file could not be read to be saved."));
                bool names = false;
                if (!sheetPartMayNameSheets(&device, ctx.replay->movedSheetNames(), &names, &why, cancel)) return fail(why);
                if (names) {
                    // (and one that is looked at to see that a formula of it reads cells that moved: else it is left as it is, shared formulas and all)
                    ctx.rewriteSheets.insert(sheet);
                    ZipEntryDevice again(bytes, directory[index]);
                    if (!again.open(QIODevice::ReadOnly)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A sheet of the file could not be read to be saved."));
                    bool formulasChanged = false;
                    if (!moveSheetPart(&again, nullptr, ctx, sheet, nullptr, &why, cancel, &formulasChanged)) return fail(why);
                    if (formulasChanged) needed = true;
                    else ctx.rewriteSheets.remove(sheet);
                }
            }
            if (!needed) continue;
            moveSheets.insert(sheet);
            sheetOfEntry.insert(index, sheet);
        }
        // the parts that name cells
        auto replacePart = [&](const QString &part, const std::function<bool(const QByteArray &, QByteArray *, bool *)> &fn) {
            const int index = entryOfPart(part);
            if (index < 0 || replaced.contains(index)) return;
            QByteArray xml, now;
            bool changed = false;
            if (!inflate(index, &xml) || !fn(xml, &now, &changed) || !changed) return;
            replaced.insert(index, now);
        };
        // the sheet each chart is on (the drawing of a sheet names it): what a reference with no sheet in it, or a name of the sheet, means in it
        QHash<QString, int> chartSheet;
        for (int sheet = 0; sheet < book.info().sheets.size(); ++sheet)
            for (const Relationship &d : package.relationshipsOfType(book.info().sheets[sheet].part, QStringLiteral("/drawing")))
                if (!d.external)
                    for (const Relationship &c : package.relationshipsOfType(d.target, QStringLiteral("/chart")))
                        if (!c.external) chartSheet.insert(c.target.toLower(), sheet);
        static const QRegularExpression chartPart(QStringLiteral("/charts/(chart|chartEx)\\d*\\.xml$")), cachePart(QStringLiteral("/pivotCacheDefinition\\d*\\.xml$"));
        for (const QString &part : package.partNames()) {
            if (chartPart.match(part).hasMatch()) replacePart(part, [&](const QByteArray &x, QByteArray *o, bool *c) { return moveChartPart(x, ctx, o, c, chartSheet.value(part.toLower(), 0)); });
            else if (cachePart.match(part).hasMatch()) replacePart(part, [&](const QByteArray &x, QByteArray *o, bool *c) { return movePivotCachePart(x, ctx, o, c); });
        }
        for (int sheet = 0; sheet < book.info().sheets.size(); ++sheet) {
            if (book.info().sheets[sheet].kind != SheetKind::Worksheet || book.info().sheets[sheet].deleted || book.info().sheets[sheet].isNew) continue;
            const QString sheetPart = book.info().sheets[sheet].part;
            for (const Relationship &r : package.relationshipsOfType(sheetPart, QStringLiteral("/drawing")))
                if (!r.external) replacePart(r.target, [&](const QByteArray &x, QByteArray *o, bool *c) { return moveDrawingPart(x, ctx, sheet, o, c); });
            for (const Relationship &r : package.relationshipsOfType(sheetPart, QStringLiteral("/comments")))
                if (!r.external) replacePart(r.target, [&](const QByteArray &x, QByteArray *o, bool *c) { return moveCommentsPart(x, ctx, sheet, o, c); });
            for (const Relationship &r : package.relationshipsOfType(sheetPart, QStringLiteral("/threadedComment")))
                if (!r.external) replacePart(r.target, [&](const QByteArray &x, QByteArray *o, bool *c) { return moveThreadedCommentsPart(x, ctx, sheet, o, c); });
            for (const Relationship &r : package.relationshipsOfType(sheetPart, QStringLiteral("/ctrlProp")))
                if (!r.external) replacePart(r.target, [&](const QByteArray &x, QByteArray *o, bool *c) { return moveControlPart(x, ctx, sheet, o, c); });
            for (const Relationship &r : package.relationshipsOfType(sheetPart, QStringLiteral("/vmlDrawing")))
                if (!r.external) replacePart(r.target, [&](const QByteArray &x, QByteArray *o, bool *c) { return moveNotesDrawing(x, ctx, sheet, o, c); });
        }
    }
    // ---- the objects of drawings that were deleted, and the caches of the charts whose cells changed (on what the moves above made of the parts)
    auto partBytes = [&](const QString &part, QByteArray *xml) {
        const int index = entryOfPart(part);
        if (index < 0) return -1;
        if (replaced.contains(index)) *xml = replaced.value(index);
        else if (!inflate(index, xml)) return -1;
        return index;
    };
    for (const auto &[part, anchors] : changes.anchors) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && setDrawingAnchors(xml, anchors, &now, &changed) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, names] : changes.objectNames) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && setDrawingObjectNames(xml, names, &now, &changed) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, texts] : changes.objectDescriptions) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && setDrawingObjectDescriptions(xml, texts, &now, &changed) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, markers] : changes.objectBarcodeMarkers) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && setDrawingObjectBarcodeMarkers(xml, markers, &now, &changed) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, links] : changes.objectTextLinks) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && setDrawingObjectTextLinks(xml, links, &now, &changed) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, prints] : changes.objectPrints) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && setDrawingObjectPrints(xml, prints, &now, &changed) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, marks] : changes.objectMarks) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && setDrawingObjectMarks(xml, marks, &now, &changed) && changed) replaced.insert(index, now);
    }
    // (what the objects taken away relate to: the links of the drawing they alone used, and the parts nothing else relates to)
    std::vector<std::pair<QString, QStringList>> released;
    std::map<int, QString> emptiedDrawings;   // sheet -> the id of its link to a drawing that nothing is left in
    // (the slicers a person deleted: their parts, and what only they used)
    SlicerRemovalPlan slicerPlan;
    if (!changes.removedSlicers.empty() && planSlicerRemovals(book, changes.removedSlicers, &slicerPlan)) {
        for (const auto &[part, bytes] : slicerPlan.partsKept) {
            const int index = entryOfPart(part);
            if (index >= 0) replaced.insert(index, bytes);
        }
        for (const auto &r : slicerPlan.released) released.push_back(r);
    }
    // (the hidden objects inside groups that stay are taken out first, in the part as it is now; the ids they named are let go of with the others unless what stays names them too)
    std::map<QString, QStringList> nestedIds;
    for (const QString &part : changes.removedNestedHidden) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && removeNestedHiddenObjects(xml, &now, &changed, &nestedIds[part]) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, ordinals] : changes.removedObjects) {
        QByteArray xml, now;
        bool changed = false;
        QStringList ids;
        const int index = partBytes(part, &xml);
        if (index >= 0 && removeDrawingObjects(xml, ordinals, &now, &changed, &ids) && changed) {
            for (const QString &id : nestedIds[part])
                if (!ids.contains(id)) ids << id;
            nestedIds.erase(part);
            replaced.insert(index, now);
            // a diagram's data part names the link of its drawing, which goes with it
            for (const QString &id : QStringList(ids)) {
                const Relationship r = package.relationship(part, id);
                if (r.id.isEmpty() || r.external || !r.type.endsWith(QLatin1String("/diagramData")) || !package.hasPart(r.target)) continue;
                const QString drawingLink = diagramDrawingLinkId(package.part(r.target));
                if (!drawingLink.isEmpty() && !ids.contains(drawingLink)) ids << drawingLink;
            }
            // the ids the drawing still names are kept
            for (const QString &id : namedRelationships(now)) ids.removeAll(id);
            if (!ids.isEmpty()) released.emplace_back(part, ids);
            // a drawing with nothing left in it goes (its part, its type, and the sheet's link and drawing element), unless a sheet other than the one that names it relates to it or the sheet is given objects now
            if (drawingHasNoChildren(now)) {
                int owner = -1, links = 0;
                QString linkId;
                for (int sheet = 0; sheet < book.info().sheets.size(); ++sheet) {
                    const SheetEntry &se = book.info().sheets[sheet];
                    if (se.part.isEmpty()) continue;
                    for (const Relationship &r : package.relationshipsOfType(se.part, QStringLiteral("/drawing")))
                        if (!r.external && r.target.compare(part, Qt::CaseInsensitive) == 0) {
                            owner = sheet;
                            linkId = r.id;
                            ++links;
                        }
                }
                const auto given = changes.addedObjects.find(owner);
                if (links == 1 && book.info().sheets[owner].kind == SheetKind::Worksheet && !book.info().sheets[owner].deleted && !book.info().sheets[owner].isNew
                    && (given == changes.addedObjects.end() || given->second.objects.empty())) {
                    released.emplace_back(book.info().sheets[owner].part, QStringList{linkId});
                    emptiedDrawings[owner] = linkId;
                }
            }
        }
    }
    for (const auto &[part, named] : nestedIds) {
        QByteArray xml;
        QStringList ids = named;
        if (ids.isEmpty() || partBytes(part, &xml) < 0) continue;
        for (const QString &id : namedRelationships(xml)) ids.removeAll(id);
        if (!ids.isEmpty()) released.emplace_back(part, ids);
    }
    // (the drawing of header and footer pictures taken out, and what only it related to)
    for (const HeaderWrite &w : headerWrites)
        if (w.remove) released.emplace_back(book.info().sheets[w.sheet].part, QStringList{w.fileRel});
    // (the background picture taken out, and its image when nothing else names it)
    for (const BackgroundWrite &w : backgroundWrites)
        if (!w.fileRel.isEmpty()) released.emplace_back(book.info().sheets[w.sheet].part, QStringList{w.fileRel});
    // (the objects taken out or replaced, and their pictures, and what only they related to)
    for (const OleWrite &w : oleWrites)
        if (!w.released.isEmpty()) released.emplace_back(book.info().sheets[w.sheet].part, w.released);
    for (const auto &letGo : oleVmlReleased) released.push_back(letGo);
    if (!released.empty()) {
        QHash<QString, QVector<QPair<QString, QString>>> into;   // by the part a relationship goes to (lower case): (the part it is from, its id), both lower case
        auto addRelationships = [&](const QString &source) {
            for (const Relationship &r : package.relationships(source))
                if (!r.external) into[r.target.toLower()].append({source.toLower(), r.id});
        };
        addRelationships(QStringLiteral("/"));
        for (const QString &name : package.partNames()) addRelationships(name);
        QSet<QPair<QString, QString>> gone;   // relationships that are dropped: (the part they are from, the id)
        QSet<QString> goneParts;              // parts that are dropped
        for (const auto &[part, ids] : released)
            for (const QString &id : ids) gone.insert({part.toLower(), id});
        std::function<void(const QString &, int)> consider = [&](const QString &target, int depth) {
            const QString key = target.toLower();
            if (goneParts.contains(key) || depth > 8) return;
            const auto &refs = into.value(key);
            for (const auto &r : refs)
                if (!gone.contains(r) && !goneParts.contains(r.first)) return;   // something that stays still relates to it
            goneParts.insert(key);
            for (const Relationship &r : package.relationships(target))
                if (!r.external) {
                    gone.insert({key, r.id});
                    consider(r.target, depth + 1);
                }
        };
        for (const auto &[part, ids] : released)
            for (const QString &id : ids) {
                const Relationship r = package.relationship(part, id);
                if (!r.id.isEmpty() && !r.external) consider(r.target, 0);
            }
        auto relsEntryOf = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        for (const auto &[part, ids] : released) {
            QByteArray rels, now;
            const int relsEntry = relsEntryOf(part);
            if (relsEntry < 0) continue;
            if (replaced.contains(relsEntry)) rels = replaced.value(relsEntry);
            else if (!inflate(relsEntry, &rels)) continue;
            if (removeRelationshipsById(rels, ids, &now)) replaced.insert(relsEntry, now);
        }
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        for (const QString &key : std::as_const(goneParts)) {
            // (the part by the name the package has for it)
            QString name;
            for (const QString &n : package.partNames())
                if (n.toLower() == key) {
                    name = n;
                    break;
                }
            if (name.isEmpty()) continue;
            const int entry = entryOfPart(name);
            if (entry >= 0) dropped.insert(entry);
            const int rels = relsEntryOf(name);
            if (rels >= 0) {
                dropped.insert(rels);
                replaced.remove(rels);
            }
            QByteArray types, now;
            if (typesEntry >= 0) {
                if (replaced.contains(typesEntry)) types = replaced.value(typesEntry);
                else inflate(typesEntry, &types);
                if (!types.isEmpty() && removeContentTypeOverride(types, name, &now)) replaced.insert(typesEntry, now);
            }
        }
    }
    // ---- the objects a person put on sheets: their anchors at the end of the drawing, the parts they relate to, and the links and types that name them
    std::vector<std::pair<QString, QByteArray>> newEntries;   // parts the file did not have (the name without its first slash)
    std::map<int, QByteArray> newSheetRels;                   // for a sheet that was added: the relationship to its new drawing (its relationships part is made with it)
    // The metadata part that says which cells are dynamic arrays (a workbook that has none is given one with the one kind of metadata a spilling formula needs).
    if (makeMetadata) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        const QString mainEntryName = package.entryName(book.mainPart());
        const int slash = mainEntryName.lastIndexOf(QLatin1Char('/'));
        const QString relsName = (slash < 0 ? QString() : mainEntryName.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? mainEntryName : mainEntryName.mid(slash + 1)) + QStringLiteral(".rels");
        const int relsEntry = entryAt.value(plain(relsName), -1);
        const QString notForm = QCoreApplication::translate("jp::office::sheet::Save", "The workbook's relationships are not in the form this program changes.");
        if (typesEntry < 0 || relsEntry < 0) return fail(notForm);
        QByteArray types, rels, t2, r2;
        if (replaced.contains(typesEntry)) types = replaced.value(typesEntry);
        else if (!inflate(typesEntry, &types)) return fail(notForm);
        if (replaced.contains(relsEntry)) rels = replaced.value(relsEntry);
        else if (!inflate(relsEntry, &rels)) return fail(notForm);
        RelationshipIds used;
        for (const Relationship &r : package.relationships(book.mainPart())) used << r.id;
        const QString id = used.takeFree();
        const QString mainDir = book.mainPart().left(book.mainPart().lastIndexOf(QLatin1Char('/')) + 1);
        const QString part = mainDir + QStringLiteral("metadata.xml");
        if (!appendBefore(types, "Types", "<Override PartName=\"" + xmlscan::escapeAttribute(part) + "\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheetMetadata+xml\"/>", &t2)) return fail(notForm);
        if (!appendBefore(rels, "Relationships", "<Relationship Id=\"" + xmlscan::escapeAttribute(id) + "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/sheetMetadata\" Target=\"metadata.xml\"/>", &r2)) return fail(notForm);
        replaced.insert(typesEntry, t2);
        replaced.insert(relsEntry, r2);
        newEntries.emplace_back(part.startsWith(QLatin1Char('/')) ? part.mid(1) : part, dynamicArrayMetadataXml());
    }
    // The relationships part a block made for a sheet of the file that had none (the name without its first slash), if one did: what the next block that adds a relationship to the sheet starts from, and
    // changes in place (two entries of one name would be two parts of one name in the file).
    auto madeRelsOf = [&](const QString &sheetPart) -> std::pair<QString, QByteArray *> {
        QString name = relationshipsPartOf(sheetPart);
        if (name.startsWith(QLatin1Char('/'))) name = name.mid(1);
        for (auto &e : newEntries)
            if (e.first == name) return {name, &e.second};
        return {name, nullptr};
    };
    if (!changes.addedObjects.empty()) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        QSet<QString> taken;
        for (const QString &n : package.partNames()) taken.insert(n.toLower());
        auto relsEntryFor = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        auto current = [&](int index, QByteArray *data) { return index >= 0 && (replaced.contains(index) ? (*data = replaced.value(index), true) : inflate(index, data)); };
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "A drawing of the file is not in the form this program changes.")); };
        qint64 bytesAdded = 0;
        for (const auto &[sheet, add] : changes.addedObjects) {
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.deleted || add.objects.empty()) continue;
            const bool newDrawing = newDrawingRel.count(sheet) != 0;
            const QString drawingPart = add.part;
            QByteArray drawingRels;
            int drawingRelsEntry = -1;
            if (!newDrawing) {
                drawingRelsEntry = relsEntryFor(drawingPart);
                if (drawingRelsEntry >= 0 && !current(drawingRelsEntry, &drawingRels)) return bad();
            } else if (taken.contains(drawingPart.toLower())) {
                return bad();
            }
            RelationshipIds used(relationshipIds(drawingRels));
            QByteArray anchors;
            // a part the object relates to is written (when the file does not have it) with the relationships and content types that name it, and the parts it reaches in turn
            std::function<bool(const AddedPart &, const QString &, QByteArray *, const QString &, int)> writePart = [&](const AddedPart &part0, const QString &owner, QByteArray *ownerRels, const QString &id, int depth) -> bool {
                if (depth > 6) return false;
                AddedPart part = part0;
                if (part.external) {
                    QByteArray ext;
                    if (!addRelationship(*ownerRels, id, part.relType, part.externalTarget, &ext, true)) return false;
                    *ownerRels = ext;
                    return true;
                }
                if (part.part.isEmpty() && !part.preferred.isEmpty()) {
                    // (a part that comes back is named anew: its old name's stem and extension, and the first number that is free)
                    const int dot = int(part.preferred.lastIndexOf(QLatin1Char('.')));
                    int digits = dot;
                    while (digits > 0 && part.preferred.at(digits - 1).isDigit()) --digits;
                    QSet<QString> avoid = taken;
                    for (const QString &r : changes.reservedParts) avoid.insert(r);
                    part.part = freePartName(part.preferred.left(digits), dot >= 0 ? part.preferred.mid(dot) : QString(), avoid);
                }
                if (!part.contentType.isEmpty()) {
                    // a part the file does not have
                    const QByteArray data = part.produce ? part.produce() : part.bytes;
                    bytesAdded += data.size();
                    if (bytesAdded > kMaxAddedBytes || taken.contains(part.part.toLower()) || data.isEmpty()) return false;
                    taken.insert(part.part.toLower());
                    newEntries.emplace_back(part.part.startsWith(QLatin1Char('/')) ? part.part.mid(1) : part.part, data);
                    QByteArray t2;
                    const int dot = int(part.part.lastIndexOf(QLatin1Char('.')));
                    const bool media = part.part.startsWith(QLatin1String("/xl/media/"), Qt::CaseInsensitive) && dot > 0;
                    if (!(media ? addContentDefault(types, part.part.mid(dot + 1), part.contentType, &t2) : addContentOverride(types, part.part, part.contentType, &t2))) return false;
                    types = t2;
                }
                QByteArray r2;
                if (!addRelationship(*ownerRels, id, part.relType, relativeTarget(owner, part.part), &r2)) return false;
                *ownerRels = r2;
                if (!part.children.empty()) {
                    QByteArray ownRels;
                    for (const AddedPart &child : part.children)
                        if (!writePart(child, part.part, &ownRels, child.keepId, depth + 1)) return false;
                    const QString relsName = relationshipsPartOf(part.part);
                    newEntries.emplace_back(relsName.startsWith(QLatin1Char('/')) ? relsName.mid(1) : relsName, ownRels);
                }
                return true;
            };
            for (const AddedObject &obj : add.objects) {
                QByteArray xml = obj.xml;
                // (each part's link gets an id that is free, whatever the ids it had)
                QVector<QString> given;
                for (const AddedPart &part : obj.parts) {
                    const QString id = used.takeFree();
                    used << id;
                    given << id;
                    xml.replace(xmlscan::escapeAttribute(part.token), xmlscan::escapeAttribute(id));
                }
                for (size_t k = 0; k < obj.parts.size(); ++k) {
                    AddedPart part = obj.parts[k];
                    // a diagram's data part names the link of its drawing by the token of the part that is the drawing: the id that part was given
                    if (part.relType.endsWith(QLatin1String("diagramData")) && part.bytes.contains("@@revive")) {
                        const QString token = diagramDrawingLinkId(part.bytes);
                        for (size_t j = 0; j < obj.parts.size(); ++j)
                            if (obj.parts[j].token == token) part.bytes = withDiagramDrawingLinkId(part.bytes, given[int(j)]);
                    }
                    if (!writePart(part, drawingPart, &drawingRels, given[int(k)], 0)) return bad();
                }
                anchors += xml;
            }
            if (newDrawing) {
                newEntries.emplace_back(drawingPart.startsWith(QLatin1Char('/')) ? drawingPart.mid(1) : drawingPart, newDrawingXml(anchors));
                taken.insert(drawingPart.toLower());
                QByteArray t2;
                if (!addContentOverride(types, drawingPart, QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"), &t2)) return bad();
                types = t2;
                // (a drawing of shapes only has nothing to relate to: an empty file of relationships is a damaged one)
                if (!drawingRels.isEmpty()) {
                    QString relsName = relationshipsPartOf(drawingPart);
                    newEntries.emplace_back(relsName.startsWith(QLatin1Char('/')) ? relsName.mid(1) : relsName, drawingRels);
                }
                // the sheet's link to it
                const QString target = relativeTarget(se.part, drawingPart);
                if (se.isNew) {
                    newSheetRels[sheet] = relationshipXml(newDrawingRel[sheet], QStringLiteral("drawing"), target);
                } else {
                    const int sheetRelsEntry = relsEntryFor(se.part);
                    QByteArray sheetRels, r2;
                    if (sheetRelsEntry >= 0 && !current(sheetRelsEntry, &sheetRels)) return bad();
                    if (!addRelationship(sheetRels, newDrawingRel[sheet], QStringLiteral("drawing"), target, &r2)) return bad();
                    if (sheetRelsEntry >= 0) {
                        replaced.insert(sheetRelsEntry, r2);
                    } else {
                        const QString name = relationshipsPartOf(se.part);
                        newEntries.emplace_back(name.startsWith(QLatin1Char('/')) ? name.mid(1) : name, r2);
                    }
                }
            } else {
                const int drawingEntry = entryOfPart(drawingPart);
                QByteArray xml;
                if (!current(drawingEntry, &xml)) return bad();
                const QByteArray now = drawingWithAnchors(xml, anchors);
                if (now.isEmpty()) return bad();
                replaced.insert(drawingEntry, now);
                if (drawingRelsEntry >= 0) replaced.insert(drawingRelsEntry, drawingRels);
                else if (!drawingRels.isEmpty()) {
                    const QString name = relationshipsPartOf(drawingPart);
                    newEntries.emplace_back(name.startsWith(QLatin1Char('/')) ? name.mid(1) : name, drawingRels);
                }
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the drawing of the pictures in headers and footers, with its relationships and images, for the sheets that have them now
    if (std::any_of(headerWrites.begin(), headerWrites.end(), [](const HeaderWrite &w) { return !w.remove; })) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        auto relsEntryFor = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "A drawing of the file is not in the form this program changes.")); };
        auto entryName = [](const QString &part) { return part.startsWith(QLatin1Char('/')) ? part.mid(1) : part; };
        for (const HeaderWrite &w : headerWrites) {
            if (w.remove) continue;
            const SheetEntry &se = book.info().sheets[w.sheet];
            QByteArray vmlRels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
            for (size_t i = 0; i < w.imageParts.size(); ++i) {
                vmlRels += relationshipXml(QStringLiteral("rId%1").arg(i + 1), QStringLiteral("image"), relativeTarget(w.vmlPart, w.imageParts[i]));
                if (!w.imageIsNew[i]) continue;
                const HeaderPicture &pic = w.pictures[int(i)];
                newEntries.emplace_back(entryName(w.imageParts[i]), pic.image);
                const QString ext = w.imageParts[i].mid(w.imageParts[i].lastIndexOf(QLatin1Char('.')) + 1);
                const QString contentType = headerPictureContentType(ext);
                QByteArray t2;
                if (!contentType.isEmpty()) {
                    if (!addContentDefault(types, ext, contentType, &t2)) return bad();
                    types = t2;
                }
            }
            vmlRels += "</Relationships>";
            const QByteArray vml = headerPicturesVml(w.pictures);
            if (w.newVml) {
                newEntries.emplace_back(entryName(w.vmlPart), vml);
                newEntries.emplace_back(entryName(relationshipsPartOf(w.vmlPart)), vmlRels);
                QByteArray t2;
                if (!addContentOverride(types, w.vmlPart, QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"), &t2)) return bad();
                types = t2;
            } else {
                const int vmlEntry = entryOfPart(w.vmlPart);
                if (vmlEntry < 0) return bad();
                replaced.insert(vmlEntry, vml);
                const int relsEntry = relsEntryFor(w.vmlPart);
                if (relsEntry >= 0) replaced.insert(relsEntry, vmlRels);
                else newEntries.emplace_back(entryName(relationshipsPartOf(w.vmlPart)), vmlRels);
            }
            if (!w.newRel && !w.retarget) continue;
            // the sheet's link to the drawing
            const QString target = relativeTarget(se.part, w.vmlPart);
            if (w.retarget) {
                const int sheetRelsEntry = relsEntryFor(se.part);
                QByteArray sheetRels, r2;
                if (sheetRelsEntry < 0 || !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                if (!retargetRelationshipById(sheetRels, w.relId, target, &r2)) return bad();
                replaced.insert(sheetRelsEntry, r2);
                continue;
            }
            if (se.isNew) {
                newSheetRels[w.sheet] += relationshipXml(w.relId, QStringLiteral("vmlDrawing"), target);
            } else {
                const int sheetRelsEntry = relsEntryFor(se.part);
                QByteArray sheetRels, r2;
                if (sheetRelsEntry >= 0 && !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                const auto made = madeRelsOf(se.part);
                if (sheetRelsEntry < 0 && made.second) sheetRels = *made.second;
                if (!addRelationship(sheetRels, w.relId, QStringLiteral("vmlDrawing"), target, &r2)) return bad();
                if (sheetRelsEntry >= 0) replaced.insert(sheetRelsEntry, r2);
                else if (made.second) *made.second = r2;
                else newEntries.emplace_back(made.first, r2);
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the image of a sheet's background, its type, and the sheet's link to it
    if (std::any_of(backgroundWrites.begin(), backgroundWrites.end(), [](const BackgroundWrite &w) { return !w.remove; })) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        auto relsEntryFor = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "The picture behind a sheet could not be put in the file's list of parts.")); };
        qint64 bytesAdded = 0;
        for (const BackgroundWrite &w : backgroundWrites) {
            if (w.remove) continue;
            const SheetEntry &se = book.info().sheets[w.sheet];
            if (w.imageIsNew) {
                bytesAdded += w.image.size();
                if (bytesAdded > kMaxAddedBytes) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The pictures behind the sheets are too large to be saved."));
                newEntries.emplace_back(w.imagePart.startsWith(QLatin1Char('/')) ? w.imagePart.mid(1) : w.imagePart, w.image);
                QByteArray t2;
                if (!addContentDefault(types, w.extension == QLatin1String("jpeg") ? QStringLiteral("jpeg") : w.extension, backgroundContentType(w.extension), &t2)) return bad();
                types = t2;
            }
            const QString target = relativeTarget(se.part, w.imagePart);
            if (!w.newRel) {
                // (the link the file has is made to name this image)
                const int sheetRelsEntry = relsEntryFor(se.part);
                QByteArray sheetRels, r2;
                if (sheetRelsEntry < 0 || !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                if (!retargetRelationshipById(sheetRels, w.relId, target, &r2)) return bad();
                replaced.insert(sheetRelsEntry, r2);
                continue;
            }
            if (se.isNew) {
                newSheetRels[w.sheet] += relationshipXml(w.relId, QStringLiteral("image"), target);
            } else {
                const int sheetRelsEntry = relsEntryFor(se.part);
                QByteArray sheetRels, r2;
                if (sheetRelsEntry >= 0 && !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                const auto made = madeRelsOf(se.part);
                if (sheetRelsEntry < 0 && made.second) sheetRels = *made.second;
                if (!addRelationship(sheetRels, w.relId, QStringLiteral("image"), target, &r2)) return bad();
                if (sheetRelsEntry >= 0) replaced.insert(sheetRelsEntry, r2);
                else if (made.second) *made.second = r2;
                else newEntries.emplace_back(made.first, r2);
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the parts of the embedded objects, their types, and the sheets' links to them
    if (!oleWrites.empty()) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        auto relsEntryFor = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "An embedded object could not be put in the file's list of parts.")); };
        for (const OleWrite &w : oleWrites) {
            const SheetEntry &se = book.info().sheets[w.sheet];
            for (const OleWrite::NewPart &part : w.parts) {
                newEntries.emplace_back(part.part.startsWith(QLatin1Char('/')) ? part.part.mid(1) : part.part, part.bytes);
                QByteArray t2;
                const bool png = part.relType == QLatin1String("image") && part.part.endsWith(QLatin1String(".png"), Qt::CaseInsensitive);
                if (!(png ? addContentDefault(types, QStringLiteral("png"), part.contentType, &t2) : addContentOverride(types, part.part, part.contentType, &t2))) return bad();
                types = t2;
                const QString target = relativeTarget(se.part, part.part);
                if (se.isNew) {
                    newSheetRels[w.sheet] += relationshipXml(part.relId, part.relType, target);
                    continue;
                }
                const int sheetRelsEntry = relsEntryFor(se.part);
                QByteArray sheetRels, r2;
                if (sheetRelsEntry >= 0 && !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                const auto made = madeRelsOf(se.part);
                if (sheetRelsEntry < 0 && made.second) sheetRels = *made.second;
                if (!addRelationship(sheetRels, part.relId, part.relType, target, &r2)) return bad();
                if (sheetRelsEntry >= 0) replaced.insert(sheetRelsEntry, r2);
                else if (made.second) *made.second = r2;
                else newEntries.emplace_back(made.first, r2);
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the tables: the parts made, their types, and the sheets' links to them; the parts taken out with their types and links
    if (!tableLinks.empty()) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        auto relsEntryFor = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "A table could not be put in the file's list of parts.")); };
        for (const TableLink &link : tableLinks) {
            const SheetEntry &se = book.info().sheets[link.sheet];
            const int sheetRelsEntry = se.isNew ? -1 : relsEntryFor(se.part);
            if (link.remove) {
                const int entry = entryOfPart(link.part);
                if (entry >= 0) dropped.insert(entry);
                const int relsOfTable = relsEntryFor(link.part);
                if (relsOfTable >= 0) dropped.insert(relsOfTable);
                QByteArray t2;
                if (removeContentTypeOverride(types, link.part, &t2)) types = t2;
                QByteArray sheetRels, r2;
                if (sheetRelsEntry < 0 || !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                if (removeRelationshipsById(sheetRels, QStringList{link.relId}, &r2)) replaced.insert(sheetRelsEntry, r2);
                continue;
            }
            newEntries.emplace_back(link.part.startsWith(QLatin1Char('/')) ? link.part.mid(1) : link.part, link.xml);
            QByteArray t2;
            if (!addContentOverride(types, link.part, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml"), &t2)) return bad();
            types = t2;
            const QString target = relativeTarget(se.part, link.part);
            if (se.isNew) {
                newSheetRels[link.sheet] += relationshipXml(link.relId, QStringLiteral("table"), target);
            } else {
                QByteArray sheetRels, r2;
                if (sheetRelsEntry >= 0 && !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                // (a sheet with no relationships part may have been given one a moment ago, for a drawing)
                const QString relsName = [&] {
                    const QString name = relationshipsPartOf(se.part);
                    return name.startsWith(QLatin1Char('/')) ? name.mid(1) : name;
                }();
                auto made = std::find_if(newEntries.begin(), newEntries.end(), [&](const auto &e) { return e.first == relsName; });
                if (sheetRelsEntry < 0 && made != newEntries.end()) sheetRels = made->second;
                if (!addRelationship(sheetRels, link.relId, QStringLiteral("table"), target, &r2)) return bad();
                if (sheetRelsEntry >= 0) replaced.insert(sheetRelsEntry, r2);
                else if (made != newEntries.end()) made->second = r2;
                else newEntries.emplace_back(relsName, r2);
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the extended properties list the sheets by name and count: with sheets added, deleted, renamed, or moved, the lists are out of date, so they are taken out (a program that reads the
    // file makes them again; the rest of the part is as it was)
    if (changes.sheetsChanged) {
        for (const Relationship &r : package.relationshipsOfType(QStringLiteral("/"), QStringLiteral("/extended-properties"))) {
            if (r.external || !package.hasPart(r.target)) continue;
            const int entry = entryOfPart(r.target);
            QByteArray old;
            if (entry >= 0 && (replaced.contains(entry) ? (old = replaced.value(entry), true) : inflate(entry, &old))) {
                static const QRegularExpression lists(QStringLiteral("<((?:\\w+:)?)(HeadingPairs|TitlesOfParts)\\b[^>]*?(?:/>|>.*?</\\1\\2>)"), QRegularExpression::DotMatchesEverythingOption);
                const QString text = QString::fromUtf8(old);
                if (!old.startsWith("\xFF\xFE") && !old.startsWith("\xFE\xFF") && text.contains(lists)) {
                    QString now = text;
                    now.remove(lists);
                    replaced.insert(entry, now.toUtf8());
                }
            }
            break;
        }
    }
    // ---- the properties of the workbook: the core, extended, and custom parts, made where the file has none
    if (changes.setProperties) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        const int rootRelsEntry = entryAt.value(plain(QStringLiteral("_rels/.rels")), -1);
        QByteArray rootRels;
        if (rootRelsEntry >= 0 && !(replaced.contains(rootRelsEntry) ? (rootRels = replaced.value(rootRelsEntry), true) : inflate(rootRelsEntry, &rootRels)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's relationships are not in it."));
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "The properties could not be put in the file's list of parts.")); };
        struct Prop {
            const char *suffix, *defaultName, *contentType, *relationship;
            std::function<QByteArray(const QByteArray &)> make;   // the part's bytes from the old (empty when there is none); empty: the part goes
        };
        const PackageProps &props = changes.properties;
        const Prop parts[] = {
            {"/core-properties", "/docProps/core.xml", kCorePartType, kCoreRelationship, [&](const QByteArray &old) { return writeCoreProps(old, props); }},
            {"/extended-properties", "/docProps/app.xml", kAppPartType, kAppRelationship, [&](const QByteArray &old) { return writeAppProps(old, props); }},
            {"/custom-properties", "/docProps/custom.xml", kCustomPartType, kCustomRelationship, [&](const QByteArray &old) {
                 // (a part whose properties did not change is left as it is, byte for byte)
                 if (!old.isEmpty() && readPackageProps({}, {}, old).custom == props.custom) return old;
                 return props.custom.isEmpty() ? QByteArray() : writeCustomProps(old, props);
             }},
        };
        RelationshipIds used(relationshipIds(rootRels));
        for (const Prop &part : parts) {
            QString name;
            for (const Relationship &r : package.relationshipsOfType(QStringLiteral("/"), QString::fromLatin1(part.suffix)))
                if (!r.external && package.hasPart(r.target)) {
                    name = r.target;
                    break;
                }
            if (!name.isEmpty()) {
                const int entry = entryOfPart(name);
                QByteArray old;
                if (entry >= 0 && !(replaced.contains(entry) ? (old = replaced.value(entry), true) : inflate(entry, &old))) return bad();
                const QByteArray now = part.make(old);
                if (now.isEmpty()) {
                    // the custom part goes, with its type and the package's relationship to it
                    if (entry >= 0) dropped.insert(entry);
                    QByteArray t2, r2;
                    if (removeContentTypeOverride(types, name, &t2)) types = t2;
                    QStringList ids;
                    for (const Relationship &r : package.relationshipsOfType(QStringLiteral("/"), QString::fromLatin1(part.suffix))) ids << r.id;
                    if (removeRelationshipsById(rootRels, ids, &r2)) rootRels = r2;
                } else if (entry >= 0) {
                    if (now != old) replaced.insert(entry, now);
                } else {
                    return bad();
                }
                continue;
            }
            const QByteArray made = part.make(QByteArray());
            if (made.isEmpty()) continue;
            const QString newName = QString::fromLatin1(part.defaultName);
            if (package.hasPart(newName) || rootRelsEntry < 0) return bad();
            newEntries.emplace_back(newName.mid(1), made);
            QByteArray t2, r2;
            if (!addContentOverride(types, newName, QString::fromLatin1(part.contentType), &t2)) return bad();
            types = t2;
            const QString id = used.takeFree();
            used << id;
            if (!addRelationship(rootRels, id, QString::fromLatin1(part.relationship), newName.mid(1), &r2)) return bad();
            rootRels = r2;
        }
        replaced.insert(typesEntry, types);
        if (rootRelsEntry >= 0) replaced.insert(rootRelsEntry, rootRels);
    }
    // ---- the pivot tables that were made: their parts and types, the sheet's link to each table, and the workbook's link to each new cache
    std::vector<std::pair<int, QString>> newPivotCaches;   // the id of each new cache and the relationship the workbook names it by
    if (!changes.addedPivots.empty()) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "A pivot table could not be put in the file's list of parts.")); };
        auto entryName = [](const QString &part) { return part.startsWith(QLatin1Char('/')) ? part.mid(1) : part; };
        // the workbook: its part and its relationships (the ids the caches are named by must be new)
        const int mainEntry = entryOfPart(book.mainPart());
        QByteArray mainXml;
        if (mainEntry < 0 || !inflate(mainEntry, &mainXml)) return bad();
        const QString mainRelsName = relationshipsPartOf(package.entryName(book.mainPart()));
        const int mainRelsEntry = entryAt.value(plain(entryName(mainRelsName)), -1);
        QByteArray mainRels;
        if (mainRelsEntry < 0 || !(replaced.contains(mainRelsEntry) ? (mainRels = replaced.value(mainRelsEntry), true) : inflate(mainRelsEntry, &mainRels))) return bad();
        std::vector<int> cacheIds;   // (the ids the workbook's caches have; a new cache's is none of them, and is the next after the greatest unless that is past what an int holds)
        {
            static const QRegularExpression ids(QStringLiteral("cacheId=\"(\\d+)\""));
            for (auto m = ids.globalMatch(QString::fromUtf8(mainXml)); m.hasNext();) {
                bool ok = false;
                const int id = m.next().captured(1).toInt(&ok);
                if (ok) cacheIds.push_back(id);
            }
        }
        auto takeCacheId = [&] {
            const int id = nextFreeId(cacheIds);
            cacheIds.push_back(id);
            return id;
        };
        std::map<QString, int> cacheIdOf;
        for (const SaveChanges::AddedPivot &a : changes.addedPivots) {
            if (a.sheet < 0 || a.sheet >= book.info().sheets.size()) return bad();
            const SheetEntry &se = book.info().sheets[a.sheet];
            if (se.deleted) continue;   // (a table on a sheet that was deleted: nothing of it is written)
            if (!cacheIdOf.count(a.definitionPart)) {
                cacheIdOf[a.definitionPart] = takeCacheId();
                if (a.newCache) {
                    const QString relId = QStringLiteral("rIdPivotCache%1").arg(cacheIdOf[a.definitionPart]);
                    newPivotCaches.emplace_back(cacheIdOf[a.definitionPart], relId);
                    QByteArray r2;
                    if (!addRelationship(mainRels, relId, QStringLiteral("pivotCacheDefinition"), relativeTarget(book.mainPart(), a.definitionPart), &r2)) return bad();
                    mainRels = r2;
                    QByteArray t2;
                    if (!addContentOverride(types, a.definitionPart, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheDefinition+xml"), &t2)) return bad();
                    types = t2;
                    if (!addContentOverride(types, a.recordsPart, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheRecords+xml"), &t2)) return bad();
                    types = t2;
                    newEntries.emplace_back(entryName(a.definitionPart), a.definition());
                    newEntries.emplace_back(entryName(relationshipsPartOf(a.definitionPart)),
                                            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                                                + relationshipXml(QStringLiteral("rId1"), QStringLiteral("pivotCacheRecords"), relativeTarget(a.definitionPart, a.recordsPart))
                                                + (a.externalTarget.isEmpty() ? QByteArray() : relationshipXml(QStringLiteral("rId2"), QStringLiteral("externalLinkPath"), a.externalTarget, true)) + "</Relationships>");
                    newEntries.emplace_back(entryName(a.recordsPart), a.records());
                }
            }
            newEntries.emplace_back(entryName(a.tablePart), a.table(cacheIdOf[a.definitionPart]));
            newEntries.emplace_back(entryName(relationshipsPartOf(a.tablePart)),
                                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                                        + relationshipXml(QStringLiteral("rId1"), QStringLiteral("pivotCacheDefinition"), relativeTarget(a.tablePart, a.definitionPart)) + "</Relationships>");
            QByteArray t2;
            if (!addContentOverride(types, a.tablePart, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotTable+xml"), &t2)) return bad();
            types = t2;
            // the sheet's link to the table
            const QString relId = QStringLiteral("rIdPivotTable%1").arg(cacheIdOf[a.definitionPart] * 1000 + int(&a - changes.addedPivots.data()));
            const QString target = relativeTarget(se.part, a.tablePart);
            if (se.isNew) {
                newSheetRels[a.sheet] += relationshipXml(relId, QStringLiteral("pivotTable"), target);
            } else {
                const QString name = entryName(relationshipsPartOf(se.part));
                const int sheetRelsEntry = entryAt.value(plain(name), -1);
                QByteArray sheetRels, r2;
                auto made = std::find_if(newEntries.begin(), newEntries.end(), [&](const auto &e) { return e.first == name; });
                if (sheetRelsEntry >= 0 && !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                if (sheetRelsEntry < 0 && made != newEntries.end()) sheetRels = made->second;
                if (sheetRelsEntry < 0 && made == newEntries.end()) sheetRels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"></Relationships>";
                if (!addRelationship(sheetRels, relId, QStringLiteral("pivotTable"), target, &r2)) return bad();
                if (sheetRelsEntry >= 0) replaced.insert(sheetRelsEntry, r2);
                else if (made != newEntries.end()) made->second = r2;
                else newEntries.emplace_back(name, r2);
            }
        }
        replaced.insert(mainRelsEntry, mainRels);
        replaced.insert(typesEntry, types);
    }
    // ---- the links to other workbooks that formulas typed made: their parts, relationships, and types, and the workbook's list of them
    std::vector<QString> newExternalRefs;
    if (!changes.newExternalLinks.empty() && !changes.dropExternalLinks) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "A link to another workbook could not be put in the file's list of parts.")); };
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types))) return bad();
        auto entryName = [](const QString &part) { return part.startsWith(QLatin1Char('/')) ? part.mid(1) : part; };
        const QString mainRelsName = relationshipsPartOf(package.entryName(book.mainPart()));
        const int mainRelsEntry = entryAt.value(plain(entryName(mainRelsName)), -1);
        QByteArray mainRels;
        if (mainRelsEntry < 0 || !(replaced.contains(mainRelsEntry) ? (mainRels = replaced.value(mainRelsEntry), true) : inflate(mainRelsEntry, &mainRels))) return bad();
        int number = 0;
        for (const SaveChanges::NewExternalLink &link : changes.newExternalLinks) {
            QString part;
            do part = QStringLiteral("xl/externalLinks/externalLink%1.xml").arg(++number);
            while (entryAt.contains(plain(part)));
            const QString relId = QStringLiteral("rIdExtLink%1").arg(number);
            QByteArray r2, t2;
            if (!addRelationship(mainRels, relId, QStringLiteral("externalLink"), QStringLiteral("externalLinks/externalLink%1.xml").arg(number), &r2)) return bad();
            mainRels = r2;
            if (!addContentOverride(types, QStringLiteral("/") + part, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml"), &t2)) return bad();
            types = t2;
            newEntries.emplace_back(part, newExternalLinkPart(link));
            newEntries.emplace_back(relationshipsPartOf(part), "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                                                                 + relationshipXml(QStringLiteral("rId1"), QStringLiteral("externalLinkPath"), link.target, true) + "</Relationships>");
            newExternalRefs.push_back(relId);
        }
        replaced.insert(mainRelsEntry, mainRels);
        replaced.insert(typesEntry, types);
    }
    // (the objects drawn in another order: the children of the drawing, as what is above leaves them)
    for (const auto &[part, order] : changes.drawingOrder) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && reorderDrawingChildren(xml, order, &now, &changed) && changed) replaced.insert(index, now);
    }
    for (const auto &[part, caches] : changes.chartCaches) {
        QByteArray xml, now;
        bool changed = false;
        const int index = partBytes(part, &xml);
        if (index >= 0 && refreshChartCaches(xml, caches, &now, &changed) && changed) replaced.insert(index, now);
    }
    // ---- notes: the comments part and the drawing of the notes, changed or made, and the relationships and types that name the new ones
    bool anyUnlinks = false;
    for (const auto &[sheet, sc] : requested.sheets) anyUnlinks = anyUnlinks || !sc.unlinks.empty();
    if (!noteWrites.empty() || !controlWrites.empty() || !newLinkRels.empty() || anyUnlinks) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        auto entryName = [](const QString &part) { return part.startsWith(QLatin1Char('/')) ? part.mid(1) : part; };
        auto relsEntryFor = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "A part of the file that holds notes is not in the form this program changes.")); };
        std::map<int, QByteArray> sheetRels;
        std::map<int, bool> sheetRelsAreNew;
        auto relsOf = [&](int sheet) -> QByteArray & {
            auto it = sheetRels.find(sheet);
            if (it != sheetRels.end()) return it->second;
            const SheetEntry &se = book.info().sheets[sheet];
            QByteArray data;
            const int index = relsEntryFor(se.part);
            sheetRelsAreNew[sheet] = index < 0;
            if (index >= 0) {
                if (replaced.contains(index)) data = replaced.value(index);
                else inflate(index, &data);
            } else if (const auto made = madeRelsOf(se.part); made.second) {
                data = *made.second;   // (a part another block made for the sheet a moment ago)
            }
            return sheetRels[sheet] = data;
        };
        // the sheet's relationships, as they are now, with the relationships added (a sheet that was added has its own, made with it)
        auto addRel = [&](int sheet, const QString &id, const QString &type, const QString &target, bool external) {
            if (book.info().sheets[sheet].isNew) {
                newSheetRels[sheet] += relationshipXml(id, type, target, external);
                return true;
            }
            QByteArray r2;
            if (!addRelationship(relsOf(sheet), id, type, target, &r2, external)) return false;
            relsOf(sheet) = r2;
            return true;
        };
        for (const NoteWrite &w : noteWrites) {
            const SheetEntry &se = book.info().sheets[w.sheet];
            const auto found = changes.sheets.find(w.sheet);
            std::vector<NoteOp> ops = found->second.noteOps;
            for (NoteOp &op : ops) {
                op.keepOdf = requested.keepOdfNotes;
                if (!op.keepOdf) op.date.clear();   // (an .xlsx has no date for a note)
            }
            if (w.newComments) {
                newEntries.emplace_back(entryName(w.commentsPart), newCommentsPart(ops));
                QByteArray t2;
                if (!addContentOverride(types, w.commentsPart, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"), &t2)) return bad();
                types = t2;
                if (!addRel(w.sheet, w.commentsRel, QStringLiteral("comments"), relativeTarget(se.part, w.commentsPart), false)) return bad();
            } else {
                QByteArray xml, now;
                const int index = partBytes(w.commentsPart, &xml);
                if (index < 0 || !applyNoteOpsToComments(xml, ops, &now, &why)) return fail(why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "The notes of a sheet could not be saved.") : why);
                replaced.insert(index, now);
            }
            if (w.newVml) {
                newEntries.emplace_back(entryName(w.vmlPart), newNotesDrawing(ops));
                QByteArray t2;
                if (!addContentOverride(types, w.vmlPart, QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"), &t2)) return bad();
                types = t2;
                if (!addRel(w.sheet, w.vmlRel, QStringLiteral("vmlDrawing"), relativeTarget(se.part, w.vmlPart), false)) return bad();
            } else {
                QByteArray xml, now;
                const int index = partBytes(w.vmlPart, &xml);
                if (index < 0 || !applyNoteOpsToDrawing(xml, ops, &now, &why)) return fail(why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "The notes of a sheet could not be saved.") : why);
                replaced.insert(index, now);
            }
            // the threads: the comments of the cells the changes name are taken out of the sheet's thread parts, and those they carry are put in the first
            if (w.newThread) {
                newEntries.emplace_back(entryName(w.threadPart), newThreadsPart(ops));
                QByteArray t2;
                if (!addContentOverride(types, w.threadPart, QStringLiteral("application/vnd.ms-excel.threadedcomments+xml"), &t2)) return bad();
                types = t2;
                if (!addRel(w.sheet, w.threadRel, QStringLiteral("http://schemas.microsoft.com/office/2017/10/relationships/threadedComment"), relativeTarget(se.part, w.threadPart), false)) return bad();
            }
            bool firstThreadPart = true;
            for (const QString &part : w.threadParts) {
                std::vector<NoteOp> mine = ops;
                if (!firstThreadPart)
                    for (NoteOp &op : mine) op.thread.reset();
                firstThreadPart = false;
                QByteArray xml, now;
                bool changed = false;
                const int index = partBytes(part, &xml);
                if (index < 0 || !applyThreadOpsToPart(xml, mine, &now, &changed, &why)) return fail(why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "The comments of a sheet could not be saved.") : why);
                if (changed) replaced.insert(index, now);
            }
        }
        // the controls: their shapes in the legacy drawing, and their properties parts
        for (const ControlWrite &w : controlWrites) {
            const SheetEntry &se = book.info().sheets[w.sheet];
            const auto found = changes.sheets.find(w.sheet);
            if (found == changes.sheets.end()) continue;
            const SheetChanges &sc = found->second;
            const QString controlsFail = QCoreApplication::translate("jp::office::sheet::Save", "The form controls of a sheet could not be saved.");
            QByteArray now;
            std::map<qint64, qint64> assigned;
            if (w.newVml) {
                // (the drawing's own block of shape numbers: the sheet's place, from 1, as the idmap says)
                const int block = std::min(w.sheet + 1, 1000000);
                if (!patchControlsVml(newControlsDrawing(block), sc.controlsWas, sc.controlsNow, &now, &why, &assigned, block)) return fail(why.isEmpty() ? controlsFail : why);
                newEntries.emplace_back(entryName(w.vmlPart), now);
                QByteArray t2;
                if (!addContentOverride(types, w.vmlPart, QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"), &t2)) return bad();
                types = t2;
                if (!addRel(w.sheet, w.vmlRel, QStringLiteral("vmlDrawing"), relativeTarget(se.part, w.vmlPart), false)) return bad();
            } else if (w.inNewNotes) {
                for (auto &e : newEntries)
                    if (e.first == entryName(w.vmlPart)) {
                        QByteArray patched;
                        if (!patchControlsVml(e.second, sc.controlsWas, sc.controlsNow, &patched, &why, &assigned)) return fail(why.isEmpty() ? controlsFail : why);
                        e.second = patched;
                    }
            } else {
                QByteArray xml;
                const int index = partBytes(w.vmlPart, &xml);
                if (index < 0 || !patchControlsVml(xml, sc.controlsWas, sc.controlsNow, &now, &why, &assigned)) return fail(why.isEmpty() ? controlsFail : why);
                if (now != xml) replaced.insert(index, now);
            }
            if (sc.controlIdsOut) *sc.controlIdsOut = assigned;
            for (const FormControl &c : sc.controlsNow) {
                if (c.isNew || c.removed || c.ctrlPart.isEmpty()) continue;
                QByteArray xml;
                const int index = partBytes(c.ctrlPart, &xml);
                if (index < 0) continue;
                const QByteArray patched = patchControlProp(xml, c);
                if (patched != xml) replaced.insert(index, patched);
            }
            // a control that was taken away leaves no properties part and no relationship to it: unless another control of the file names the same part
            QStringList goneParts;
            for (const FormControl &c : sc.controlsNow)
                if (c.removed && !c.isNew && !c.ctrlPart.isEmpty() && !goneParts.contains(c.ctrlPart)) goneParts << c.ctrlPart;
            if (!goneParts.isEmpty() && !se.isNew) {
                bool truncated = false;
                QSet<QString> stillUsed;
                const QVector<FormControl> inFile = readFormControls(package, se.part, &truncated);
                for (const FormControl &o : inFile) {
                    bool goes = false;
                    for (const FormControl &c : sc.controlsNow) goes = goes || (c.removed && !c.isNew && c.shapeId == o.shapeId);
                    if (!goes && !o.ctrlPart.isEmpty()) stillUsed.insert(o.ctrlPart);
                }
                // (and the parts the other sheets name)
                for (int other = 0; other < book.info().sheets.size(); ++other) {
                    if (other == w.sheet || book.info().sheets[other].part.isEmpty() || book.info().sheets[other].isNew) continue;
                    for (const Relationship &r : package.relationshipsOfType(book.info().sheets[other].part, QStringLiteral("/ctrlProp")))
                        if (!r.external) stillUsed.insert(r.target);
                }
                if (!truncated) {
                    for (const QString &part : std::as_const(goneParts)) {
                        if (stillUsed.contains(part)) continue;
                        QStringList ids;
                        for (const Relationship &r : package.relationshipsOfType(se.part, QStringLiteral("/ctrlProp")))
                            if (!r.external && r.target == part) ids << r.id;
                        const int entry = entryOfPart(part);
                        QByteArray t2, r2;
                        if (entry < 0 || ids.isEmpty() || !removeContentTypeOverride(types, part, &t2)) continue;
                        if (!removeRelationshipsById(relsOf(w.sheet), ids, &r2)) continue;
                        types = t2;
                        relsOf(w.sheet) = r2;
                        dropped.insert(entry);
                    }
                }
            }
        }
        // the people the threads name: those the workbook's list lacks are added (the list is made when the workbook had none)
        {
            std::vector<ThreadPerson> people;
            std::set<QString> seenPeople;
            for (const auto &[sheet, sc] : changes.sheets)
                for (const ThreadPerson &p : threadPersons(sc.noteOps))
                    if (seenPeople.insert(p.id).second) people.push_back(p);
            if (!people.empty()) {
                QString personPart;
                for (const Relationship &r : package.relationshipsOfType(book.mainPart(), QStringLiteral("/person")))
                    if (!r.external && package.hasPart(r.target)) {
                        personPart = r.target;
                        break;
                    }
                if (!personPart.isEmpty()) {
                    QByteArray xml, now;
                    bool changed = false;
                    const int index = partBytes(personPart, &xml);
                    if (index < 0 || !applyPersonsToPart(xml, people, &now, &changed, &why)) return fail(why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "The comments of a sheet could not be saved.") : why);
                    if (changed) replaced.insert(index, now);
                } else {
                    QSet<QString> takenNames;
                    for (const QString &n : package.partNames()) takenNames.insert(n.toLower());
                    for (const auto &e : newEntries) takenNames.insert(QStringLiteral("/") + e.first.toLower());
                    personPart = takenNames.contains(QStringLiteral("/xl/persons/person.xml")) ? freePartName(QStringLiteral("/xl/persons/person"), QStringLiteral(".xml"), takenNames) : QStringLiteral("/xl/persons/person.xml");
                    newEntries.emplace_back(entryName(personPart), newPersonsPart(people));
                    QByteArray t2;
                    if (!addContentOverride(types, personPart, QStringLiteral("application/vnd.ms-excel.person+xml"), &t2)) return bad();
                    types = t2;
                    const int mainRelsEntry = entryAt.value(plain(entryName(relationshipsPartOf(package.entryName(book.mainPart())))), -1);
                    QByteArray mainRels, r2;
                    if (mainRelsEntry < 0 || !(replaced.contains(mainRelsEntry) ? (mainRels = replaced.value(mainRelsEntry), true) : inflate(mainRelsEntry, &mainRels))) return bad();
                    RelationshipIds usedIds;
                    for (const Relationship &r : package.relationships(book.mainPart())) usedIds << r.id;
                    if (!addRelationship(mainRels, usedIds.takeFree(), QStringLiteral("http://schemas.microsoft.com/office/2017/10/relationships/person"), relativeTarget(book.mainPart(), personPart), &r2)) return bad();
                    replaced.insert(mainRelsEntry, r2);
                }
            }
        }
        for (const auto &[sheet, list] : newLinkRels)
            for (const LinkRel &l : list)
                if (!addRel(sheet, l.id, QStringLiteral("hyperlink"), l.target, true)) return bad();
        // links taken off: the relationships for their addresses go when no link that stays (or is put in) uses them
        for (const auto &[sheet, sc] : requested.sheets) {
            if (sc.unlinks.empty() || sheet < 0 || sheet >= book.info().sheets.size()) continue;
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.isNew || se.deleted || se.part.isEmpty()) continue;
            QSet<QString> used = usedLinkIds.count(sheet) ? usedLinkIds[sheet] : QSet<QString>();
            QByteArray xml;
            if (partBytes(se.part, &xml) < 0) continue;
            Tag t;
            qsizetype pos = 0;
            while (xmlscan::nextTag(xml, pos, &t)) {
                pos = t.end;
                if (t.closing || t.local != "hyperlink") continue;
                bool found = false;
                const QByteArrayView tag = QByteArrayView(xml).sliced(t.start, t.end - t.start);
                const QByteArrayView id = xmlscan::attribute(tag, "r:id", &found);
                if (!found) continue;
                CellRange r;
                const QByteArrayView ref = xmlscan::attribute(tag, "ref", &found);
                if (found && parseRangeRef(xmlscan::unescape(ref), &r) && std::find(sc.unlinks.begin(), sc.unlinks.end(), r) != sc.unlinks.end()) continue;   // (this one goes)
                used.insert(xmlscan::unescape(id));
            }
            QStringList unused;
            for (const Relationship &r : package.relationshipsOfType(se.part, QStringLiteral("/hyperlink")))
                if (r.external && !used.contains(r.id)) unused << r.id;
            if (unused.isEmpty()) continue;
            QByteArray r2;
            if (removeRelationshipsById(relsOf(sheet), unused, &r2)) relsOf(sheet) = r2;
        }
        for (auto &[sheet, data] : sheetRels) {
            const SheetEntry &se = book.info().sheets[sheet];
            if (sheetRelsAreNew[sheet]) {
                const auto made = madeRelsOf(se.part);
                if (made.second) *made.second = data;
                else newEntries.emplace_back(entryName(relationshipsPartOf(se.part)), data);
            } else {
                replaced.insert(relsEntryFor(se.part), data);
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the shapes of the embedded objects in the legacy drawings (after the notes and controls, which may have made or changed the drawing), the drawings' relationships to the pictures, and a
    // drawing made for a sheet that had none, with its type and the sheet's link to it
    if (!oleVmlWrites.empty()) {
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of part types is not in it."));
        auto entryName = [](const QString &part) { return part.startsWith(QLatin1Char('/')) ? part.mid(1) : part; };
        auto relsEntryFor = [&](const QString &part) {
            const QString name = package.entryName(part);
            if (name.isEmpty()) return -1;
            const int slash = name.lastIndexOf(QLatin1Char('/'));
            return entryAt.value(plain((slash < 0 ? QString() : name.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? name : name.mid(slash + 1)) + QStringLiteral(".rels")), -1);
        };
        auto bad = [&] { return fail(QCoreApplication::translate("jp::office::sheet::Save", "A drawing of the file that holds shapes of objects is not in the form this program changes.")); };
        for (const OleVmlWrite &v : oleVmlWrites) {
            const SheetEntry &se = book.info().sheets[v.sheet];
            QByteArray xml, now;
            int vmlIndex = -1;
            QByteArray *inNew = nullptr;
            if (v.newVml && !v.madeAlready) {
                xml = emptyOleVmlDrawing();
            } else if (v.madeAlready) {
                for (auto &e : newEntries)
                    if (e.first == entryName(v.vmlPart)) inNew = &e.second;
                if (!inNew) return bad();
                xml = *inNew;
            } else {
                vmlIndex = partBytes(v.vmlPart, &xml);
                if (vmlIndex < 0) return bad();
            }
            if (!vmlWithOleShapes(xml, v.edit, &now)) return bad();
            if (inNew) {
                *inNew = now;
            } else if (v.newVml) {
                newEntries.emplace_back(entryName(v.vmlPart), now);
                QByteArray t2;
                if (!addContentOverride(types, v.vmlPart, QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"), &t2)) return bad();
                types = t2;
                const QString target = relativeTarget(se.part, v.vmlPart);
                if (se.isNew) {
                    newSheetRels[v.sheet] += relationshipXml(v.vmlRel, QStringLiteral("vmlDrawing"), target);
                } else {
                    const int sheetRelsEntry = relsEntryFor(se.part);
                    QByteArray sheetRels, r2;
                    if (sheetRelsEntry >= 0 && !(replaced.contains(sheetRelsEntry) ? (sheetRels = replaced.value(sheetRelsEntry), true) : inflate(sheetRelsEntry, &sheetRels))) return bad();
                    const auto made = madeRelsOf(se.part);
                    if (sheetRelsEntry < 0 && made.second) sheetRels = *made.second;
                    if (!addRelationship(sheetRels, v.vmlRel, QStringLiteral("vmlDrawing"), target, &r2)) return bad();
                    if (sheetRelsEntry >= 0) replaced.insert(sheetRelsEntry, r2);
                    else if (made.second) *made.second = r2;
                    else newEntries.emplace_back(made.first, r2);
                }
            } else if (now != xml) {
                replaced.insert(vmlIndex, now);
            }
            // the drawing's relationships to the pictures
            for (const auto &[id, picture] : v.newRels) {
                const QString target = relativeTarget(v.vmlPart, picture);
                const QString relsName = entryName(relationshipsPartOf(v.vmlPart));
                QByteArray *made = nullptr;
                for (auto &e : newEntries)
                    if (e.first == relsName) made = &e.second;
                const int relsEntry = v.newVml ? -1 : relsEntryFor(v.vmlPart);
                QByteArray rels, r2;
                if (relsEntry >= 0 && !(replaced.contains(relsEntry) ? (rels = replaced.value(relsEntry), true) : inflate(relsEntry, &rels))) return bad();
                if (relsEntry < 0 && made) rels = *made;
                if (!addRelationship(rels, id, QStringLiteral("image"), target, &r2)) return bad();
                if (relsEntry >= 0) replaced.insert(relsEntry, r2);
                else if (made) *made = r2;
                else newEntries.emplace_back(relsName, r2);
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the shared strings
    if (!changes.newSharedStrings.isEmpty()) {
        const int index = entryOfPart(book.sharedStringsPart());
        QByteArray xml, patched;
        if (index < 0 || !inflate(index, &xml)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The shared strings part is not in the file."));
        if (!patchSharedStrings(xml, changes.newSharedStrings, &patched, &why)) return fail(why);
        replaced.insert(index, patched);
    }
    // ---- the styles
    if (!changes.newCellFormats.isEmpty() || !changes.newNumberFormats.isEmpty() || !changes.newFonts.isEmpty() || !changes.renamedFonts.empty() || !changes.newFills.isEmpty() || !changes.newBorders.isEmpty() || !changes.newStyles.isEmpty() || !changes.changedStyles.isEmpty() || changes.defaultFont || changes.defaultFormat || !changes.styleVisibility.isEmpty() || !changes.newDxfs.isEmpty() || !changes.newTableStyles.isEmpty()) {
        const int index = entryOfPart(book.stylesPart());
        QByteArray xml, patched;
        if (index < 0 && book.stylesMissing()) {
            // (a file that came with no styles part: a part holding only the default of each list is written, with the workbook's link to it and its type, and the formats go into that)
            if (!patchStyles(emptyStylesXml(), changes, &patched, &why)) return fail(why);
            QString madePart;
            {
                const QString mainName = book.mainPart().startsWith(QLatin1Char('/')) ? book.mainPart() : QLatin1Char('/') + book.mainPart();
                const QString folder = mainName.left(mainName.lastIndexOf(QLatin1Char('/')) + 1);
                for (int n = 0; n < 100 && madePart.isEmpty(); ++n) {
                    const QString candidate = folder + (n == 0 ? QStringLiteral("styles.xml") : QStringLiteral("styles%1.xml").arg(n));
                    if (!entryAt.contains(plain(candidate.mid(1)))) madePart = candidate;
                }
                if (madePart.isEmpty()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The styles part is not in the file."));
            }
            int typesEntry = -1;
            for (int i = 0; i < directory.size(); ++i)
                if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                    typesEntry = i;
                    break;
                }
            const QString mainEntryName = package.entryName(book.mainPart());
            const int slash = mainEntryName.lastIndexOf(QLatin1Char('/'));
            const QString relsName = (slash < 0 ? QString() : mainEntryName.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? mainEntryName : mainEntryName.mid(slash + 1)) + QStringLiteral(".rels");
            const int relsEntry = entryAt.value(plain(relsName), -1);
            QByteArray types, rels, newTypes, newRels;
            const bool haveTypes = typesEntry >= 0 && (replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types));
            const bool haveRels = relsEntry >= 0 && (replaced.contains(relsEntry) ? (rels = replaced.value(relsEntry), true) : inflate(relsEntry, &rels));
            const QString target = relativeTarget(book.mainPart(), madePart);
            if (!haveTypes || !haveRels
                || !addContentOverride(types, madePart, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"), &newTypes)
                || !addRelationship(rels, QStringLiteral("rIdMadeStyles"), QStringLiteral("styles"), target, &newRels))
                return fail(QCoreApplication::translate("jp::office::sheet::Save", "The styles part is not in the file."));
            replaced.insert(typesEntry, newTypes);
            replaced.insert(relsEntry, newRels);
            newEntries.emplace_back(madePart.mid(1), patched);
        } else {
            if (index < 0 || !inflate(index, &xml)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The styles part is not in the file."));
            if (!patchStyles(xml, changes, &patched, &why)) return fail(why);
            replaced.insert(index, patched);
        }
    }
    // ---- the table parts whose columns were renamed
    for (const auto &[part, data] : changes.replacedParts) {
        const int index = entryOfPart(part);
        if (index < 0) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A table that changed has no part in the file."));
        replaced.insert(index, data);
    }
    for (const auto &[part, make] : changes.producedParts) {
        // (the relationships of a part are not parts: they are named by where they are, and a part that had none gets them as a new entry)
        const bool relationships = part.endsWith(QLatin1String(".rels"), Qt::CaseInsensitive);
        const int index = relationships ? entryAt.value(plain(part), -1) : entryOfPart(part);
        if (index < 0 && relationships) {
            newEntries.emplace_back(part.startsWith(QLatin1Char('/')) ? part.mid(1) : part, make());
            continue;
        }
        if (index < 0) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A chart that changed has no part in the file."));
        replaced.insert(index, make());
    }
    // ---- the calculation chain: left out when a cell changed (it may name a cell that no longer holds a formula)
    if (anyCellChanged) {
        const QVector<Relationship> chains = package.relationshipsOfType(book.mainPart(), QStringLiteral("/calcChain"));
        if (!chains.isEmpty() && !chains.first().external) {
            const QString part = chains.first().target;
            const int chainEntry = entryOfPart(part);
            // the three places that name it (the part, its type in [Content_Types].xml, and the workbook's link to it) all go, or none does
            int typesEntry = -1;
            for (int i = 0; i < directory.size(); ++i)
                if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                    typesEntry = i;
                    break;
                }
            const QString mainEntryName = package.entryName(book.mainPart());
            const int slash = mainEntryName.lastIndexOf(QLatin1Char('/'));
            const QString relsName = (slash < 0 ? QString() : mainEntryName.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? mainEntryName : mainEntryName.mid(slash + 1)) + QStringLiteral(".rels");
            const int relsEntry = entryAt.value(plain(relsName), -1);
            QByteArray types, rels, newTypes, newRels;
            const bool haveTypes = typesEntry >= 0 && (replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types));
            // (the workbook's relationships as an earlier block left them: the links to new pivot caches are in them)
            const bool haveRels = relsEntry >= 0 && (replaced.contains(relsEntry) ? (rels = replaced.value(relsEntry), true) : inflate(relsEntry, &rels));
            if (chainEntry >= 0 && haveTypes && haveRels && removeContentTypeOverride(types, part, &newTypes)
                && removeRelationshipOfType(rels, QStringLiteral("/calcChain"), &newRels)) {
                replaced.insert(typesEntry, newTypes);
                replaced.insert(relsEntry, newRels);
                dropped.insert(chainEntry);
                rep.calcChainDropped = true;
            }
        }
    }
    // ---- links to other workbooks pointed at another file: the Target of the relationship of the kind externalLinkPath in each link's own relationships
    if (!changes.dropExternalLinks) {
        static const QRegularExpression element(QStringLiteral("<(?:\\w+:)?Relationship\\b[^>]*>"));
        static const QRegularExpression target(QStringLiteral("\\bTarget\\s*=\\s*(\"[^\"]*\"|'[^']*')"));
        for (const auto &[part, address] : changes.externalTargets) {
            const QString entry = package.entryName(part);
            if (entry.isEmpty()) continue;
            const int relsEntry = entryAt.value(plain(relationshipsPartOf(entry)), -1);
            QByteArray bytes;
            if (relsEntry < 0 || !(replaced.contains(relsEntry) ? (bytes = replaced.value(relsEntry), true) : inflate(relsEntry, &bytes))) continue;
            QString xml = QString::fromUtf8(bytes);
            QString escaped = address;
            escaped.replace(QLatin1Char('&'), QStringLiteral("&amp;")).replace(QLatin1Char('<'), QStringLiteral("&lt;")).replace(QLatin1Char('"'), QStringLiteral("&quot;"));
            for (QRegularExpressionMatch m = element.match(xml); m.hasMatch(); m = element.match(xml, m.capturedEnd())) {
                QString tag = m.captured();
                if (!tag.contains(QLatin1String("/externalLinkPath"))) continue;
                const QRegularExpressionMatch t = target.match(tag);
                if (!t.hasMatch()) continue;
                tag.replace(t.capturedStart(), t.capturedLength(), QStringLiteral("Target=\"") + escaped + QLatin1Char('"'));
                xml.replace(m.capturedStart(), m.capturedLength(), tag);
                replaced.insert(relsEntry, xml.toUtf8());
                break;
            }
        }
    }
    // ---- links to other workbooks that were read again (Update Values): the values the link's own part keeps of the other workbook's cells
    if (!changes.dropExternalLinks) {
        for (const auto &[part, cells] : changes.externalValues) {
            const QString entry = package.entryName(part);
            const int at = entry.isEmpty() ? -1 : entryAt.value(plain(entry), -1);
            QByteArray bytes, patched;
            if (at < 0 || !(replaced.contains(at) ? (bytes = replaced.value(at), true) : inflate(at, &bytes))) continue;
            if (patchExternalLinkValues(bytes, cells, &patched)) replaced.insert(at, patched);
        }
    }
    // ---- links to other workbooks, and the custom XML data, taken out: their parts (and the parts those relate to), the workbook's relationships to them, and their types go (the list of links in
    // the workbook part is taken out below)
    if (changes.dropExternalLinks || changes.dropCustomXml) {
        QVector<Relationship> links;
        if (changes.dropExternalLinks) links += package.relationshipsOfType(book.mainPart(), QStringLiteral("/externalLink"));
        if (changes.dropCustomXml) links += package.relationshipsOfType(book.mainPart(), QStringLiteral("/customXml"));
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        const QString mainEntryName = package.entryName(book.mainPart());
        const int relsEntry = entryAt.value(plain(relationshipsPartOf(mainEntryName)), -1);
        QByteArray types, rels;
        const bool have = !links.isEmpty() && typesEntry >= 0 && relsEntry >= 0 && (replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types))
                          && (replaced.contains(relsEntry) ? (rels = replaced.value(relsEntry), true) : inflate(relsEntry, &rels));
        if (have) {
            QStringList ids;
            auto dropPart = [&](const QString &part) {
                QByteArray t2;
                if (removeContentTypeOverride(types, part, &t2)) types = t2;
                const int entry = entryOfPart(part);
                if (entry >= 0) dropped.insert(entry);
                const int relsOfPart = entryAt.value(plain(relationshipsPartOf(package.entryName(part).isEmpty() ? part : package.entryName(part))), -1);
                if (relsOfPart >= 0) dropped.insert(relsOfPart);
            };
            for (const Relationship &r : links) {
                ids << r.id;
                if (r.external) continue;
                dropPart(r.target);
                // (what the part relates to, such as the properties of a custom XML item, goes with it)
                for (const Relationship &inner : package.relationships(r.target))
                    if (!inner.external) dropPart(inner.target);
            }
            QByteArray r2;
            if (removeRelationshipsById(rels, ids, &r2)) rels = r2;
            replaced.insert(typesEntry, types);
            replaced.insert(relsEntry, rels);
        }
    }
    // ---- another kind of workbook file: the main part's type is the new kind's, and a kind with no macros has no project
    if (!changes.targetKind.isEmpty()) {
        QString newType;
        bool macros = false;
        const QString kind = changes.targetKind;
        if (kind == QLatin1String("xlsx") || kind == QLatin1String("xlsm") || kind == QLatin1String("xltx") || kind == QLatin1String("xltm")) {
            macros = kind == QLatin1String("xlsm") || kind == QLatin1String("xltm");
            newType = macroMainType(MacroProgram::Workbook, kind == QLatin1String("xltx") || kind == QLatin1String("xltm") ? MacroKind::Template : MacroKind::Plain, macros);
        } else if (kind == QLatin1String("xlam")) newType = QStringLiteral("application/vnd.ms-excel.addin.macroEnabled.main+xml"), macros = true;
        else return fail(QCoreApplication::translate("jp::office::sheet::Save", "This kind of workbook file can't be written."));
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        QByteArray types;
        if (typesEntry < 0 || !(replaced.contains(typesEntry) ? (types = replaced.value(typesEntry), true) : inflate(typesEntry, &types)))
            return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file's list of types is not in the file."));
        // the main part's Override: its ContentType is the new kind's
        {
            Tag t;
            qsizetype pos = 0;
            bool done = false;
            const QString want = plain(book.mainPart());
            while (xmlscan::nextTag(types, pos, &t)) {
                pos = t.end;
                if (t.closing || t.local != "Override") continue;
                const QByteArray tag = types.mid(t.start, t.end - t.start);
                bool found = false;
                const QByteArrayView name = xmlscan::attribute(QByteArrayView(tag), "PartName", &found);
                if (!found || plain(xmlscan::unescape(name)) != want) continue;
                found = false;
                const QByteArrayView old = xmlscan::attribute(QByteArrayView(tag), "ContentType", &found);
                if (!found) continue;
                const qsizetype at = t.start + (old.data() - tag.constData());
                types = types.left(at) + newType.toUtf8() + types.mid(at + old.size());
                done = true;
                break;
            }
            if (!done) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook part has no type in the file."));
        }
        if (!macros) {
            const QString mainEntryName = package.entryName(book.mainPart());
            const int slash = mainEntryName.lastIndexOf(QLatin1Char('/'));
            const QString relsName = (slash < 0 ? QString() : mainEntryName.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? mainEntryName : mainEntryName.mid(slash + 1)) + QStringLiteral(".rels");
            const int relsEntry = entryAt.value(plain(relsName), -1);
            const QVector<Relationship> projects = package.relationshipsOfType(book.mainPart(), QStringLiteral("/vbaProject"));
            for (const Relationship &project : projects) {
                if (project.external) continue;
                const QString signaturePart = [&] {
                    const QVector<Relationship> sig = package.relationshipsOfType(project.target, QStringLiteral("/vbaProjectSignature"));
                    return sig.isEmpty() || sig.first().external ? QString() : sig.first().target;
                }();
                QByteArray rels, out2;
                if (relsEntry >= 0 && (replaced.contains(relsEntry) ? (rels = replaced.value(relsEntry), true) : inflate(relsEntry, &rels)) && removeRelationshipOfType(rels, QStringLiteral("/vbaProject"), &out2))
                    replaced.insert(relsEntry, out2);
                for (const QString &part : {project.target, signaturePart}) {
                    if (part.isEmpty()) continue;
                    if (removeContentTypeOverride(types, part, &out2)) types = out2;
                    const int e = entryOfPart(part);
                    if (e >= 0) dropped.insert(e);
                    const QString name = package.entryName(part);
                    const int s2 = name.lastIndexOf(QLatin1Char('/'));
                    const int r = entryAt.value(plain((s2 < 0 ? QString() : name.left(s2 + 1)) + QStringLiteral("_rels/") + (s2 < 0 ? name : name.mid(s2 + 1)) + QStringLiteral(".rels")), -1);
                    if (r >= 0) dropped.insert(r);
                }
            }
        }
        replaced.insert(typesEntry, types);
    }
    // ---- the sheets: added (made whole, below), deleted (their parts, and what only they use, are left out), renamed, moved, hidden, and shown
    struct NewSheet {
        int sheet;
        QString part;
    };
    std::vector<NewSheet> newSheets;
    if (changes.sheetsChanged) {
        const WorkbookInfo &info = book.info();
        // the parts that go with the sheets deleted: those they have and the rest of the workbook does not
        QHash<QString, QString> gone;   // by the plain name
        {
            QHash<QString, QString> roots;
            for (const SheetEntry &e : info.sheets)
                if (e.deleted && !e.isNew && !e.part.isEmpty()) roots.insert(plain(e.part), e.part);
            if (!roots.isEmpty()) {
                QSet<QString> kept;
                std::vector<QString> stack{QStringLiteral("/")};
                while (!stack.empty()) {
                    const QString source = stack.back();
                    stack.pop_back();
                    for (const Relationship &r : package.relationships(source)) {
                        if (r.external) continue;
                        const QString key = plain(r.target);
                        if (roots.contains(key) || kept.contains(key)) continue;
                        kept.insert(key);
                        stack.push_back(r.target);
                    }
                }
                gone = roots;
                std::vector<QString> work;
                for (const QString &part : roots) work.push_back(part);
                while (!work.empty()) {
                    const QString source = work.back();
                    work.pop_back();
                    for (const Relationship &r : package.relationships(source)) {
                        if (r.external) continue;
                        const QString key = plain(r.target);
                        if (kept.contains(key) || gone.contains(key)) continue;
                        gone.insert(key, r.target);
                        work.push_back(r.target);
                    }
                }
            }
        }
        const QString mainEntryName = package.entryName(book.mainPart());
        const int slash = mainEntryName.lastIndexOf(QLatin1Char('/'));
        const QString relsName = (slash < 0 ? QString() : mainEntryName.left(slash + 1)) + QStringLiteral("_rels/") + (slash < 0 ? mainEntryName : mainEntryName.mid(slash + 1)) + QStringLiteral(".rels");
        int typesEntry = -1;
        for (int i = 0; i < directory.size(); ++i)
            if (plain(directory[i].name) == QLatin1String("[content_types].xml")) {
                typesEntry = i;
                break;
            }
        const int relsEntry = entryAt.value(plain(relsName), -1);
        if (typesEntry < 0 || relsEntry < 0) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook's relationships are not in the file."));
        QByteArray types, rels;
        if (replaced.contains(typesEntry)) types = replaced.value(typesEntry);
        else if (!inflate(typesEntry, &types)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook's relationships are not in the file."));
        if (replaced.contains(relsEntry)) rels = replaced.value(relsEntry);
        else if (!inflate(relsEntry, &rels)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook's relationships are not in the file."));
        for (auto it = gone.cbegin(); it != gone.cend(); ++it) {
            const QString &part = it.value();
            QByteArray t2;
            if (removeContentTypeOverride(types, part, &t2)) types = t2;
            const int entry = entryOfPart(part);
            if (entry >= 0) dropped.insert(entry);
            const int relsOfPart = entryAt.value(plain(relationshipsPartOf(package.entryName(part).isEmpty() ? part : QStringLiteral("/") + package.entryName(part))), -1);
            if (relsOfPart >= 0) dropped.insert(relsOfPart);
        }
        for (const SheetEntry &e : info.sheets) {
            if (e.deleted && !e.isNew && !e.relId.isEmpty()) {
                QByteArray r2;
                if (removeRelationshipById(rels, e.relId, &r2)) rels = r2;
            }
        }
        QString mainDir = book.mainPart().left(book.mainPart().lastIndexOf(QLatin1Char('/')) + 1);
        for (int sheet = 0; sheet < info.sheets.size(); ++sheet) {
            const SheetEntry &e = info.sheets[sheet];
            if (!e.isNew || e.deleted || e.part.isEmpty() || e.relId.isEmpty()) continue;
            QByteArray t2, r2;
            const bool chartSheet = e.kind == SheetKind::Chartsheet;
            if (!appendBefore(types, "Types", "<Override PartName=\"" + xmlscan::escapeAttribute(e.part) + "\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml." + (chartSheet ? "chartsheet" : "worksheet") + "+xml\"/>", &t2))
                return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook's relationships are not in the form this program changes."));
            types = t2;
            const QString target = e.part.startsWith(mainDir, Qt::CaseInsensitive) ? e.part.mid(mainDir.size()) : e.part;
            if (!appendBefore(rels, "Relationships",
                              "<Relationship Id=\"" + xmlscan::escapeAttribute(e.relId) + "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/" + (chartSheet ? "chartsheet" : "worksheet") + "\" Target=\"" + xmlscan::escapeAttribute(target) + "\"/>", &r2))
                return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook's relationships are not in the form this program changes."));
            rels = r2;
            newSheets.push_back({sheet, e.part});
        }
        replaced.insert(typesEntry, types);
        replaced.insert(relsEntry, rels);
        anyCellChanged = true;
    }
    // ---- the workbook part: the names follow the cells, and the other program is asked to work the formulas out again when it is to
    // (and the hidden names of the sheets' filters, for the sheets whose filter was changed)
    std::vector<FilterName> filterNames;
    const WorkbookInfo &listed = book.info();
    for (const auto &entry : changes.sheets) {
        if (!entry.second.replaceAutoFilter) continue;
        const int place = entry.first;
        if (place < 0 || place >= listed.sheets.size() || listed.sheets[place].deleted) continue;
        const int id = int(listed.order.indexOf(place));
        if (id < 0) continue;
        FilterName name;
        name.localSheetId = id;
        const CellRange &r = entry.second.autoFilter.ref;
        if (entry.second.autoFilter.valid()) {
            QString sheetName = listed.sheets[place].name;
            sheetName.replace(QLatin1Char('\''), QStringLiteral("''"));
            name.range = QLatin1Char('\'') + sheetName + QStringLiteral("'!$") + columnName(r.col1) + QLatin1Char('$') + QString::number(r.row1 + 1) + QStringLiteral(":$") + columnName(r.col2)
                         + QLatin1Char('$') + QString::number(r.row2 + 1);
        }
        filterNames.push_back(name);
    }
    const bool slicersLeaveWorkbook = !slicerPlan.workbookEntries.isEmpty() || !slicerPlan.definedNames.isEmpty();
    if (slicersLeaveWorkbook || !newPivotCaches.empty() || changes.dropExternalLinks || changes.fullCalcOnLoad || !changes.oleSizeRef.isEmpty() || moves || changes.sheetsChanged || !changes.printNames.empty() || !filterNames.empty() || !changes.nameChanges.empty() || changes.calcChanged || changes.updateLinks >= 0 || changes.setProofingLanguage || !newExternalRefs.empty() || changes.setWorkbookProtection || changes.setCustomViews || book.info().openSheet >= 0) {
        const int index = entryOfPart(book.mainPart());
        QByteArray xml, patched;
        if (index >= 0 && inflate(index, &xml)) {
            bool changed = false;
            if (moves && moveWorkbookPart(xml, ctx, &patched, &changed) && changed) xml = patched;
            if (changes.sheetsChanged) {
                if (!patchWorkbookSheets(xml, book, &patched, &why)) return fail(why);
                xml = patched;
                changed = true;
            } else if (book.info().openSheet >= 0) {
                patched = xml;
                patchOpenTab(&patched, book);
                if (patched != xml) {
                    xml = patched;
                    changed = true;
                }
            }
            if (!changes.printNames.empty() && patchPrintNames(xml, changes.printNames, &patched) && patched != xml) {
                xml = patched;
                changed = true;
            }
            if (!filterNames.empty()) {
                if (!patchFilterNames(xml, filterNames, &patched, &why)) return fail(why);
                changed = changed || patched != xml;
                xml = patched;
            }
            if (!changes.nameChanges.empty()) {
                if (!patchDefinedNames(xml, changes.nameChanges, book.info().order, &patched)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes."));
                changed = changed || patched != xml;
                xml = patched;
            }
            if (changes.calcChanged) {
                if (!patchCalcPr(xml, changes.calcMode, changes.iterate, changes.iterateCount, changes.iterateDelta, &patched, changes.calcOnSave, changes.precisionAsShown)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes."));
                changed = changed || patched != xml;
                xml = patched;
            }
            if (!newExternalRefs.empty()) {
                if (!addExternalReferences(xml, newExternalRefs, &patched)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes."));
                changed = true;
                xml = patched;
            }
            if (changes.updateLinks >= 0) {
                if (!patchUpdateLinks(xml, changes.updateLinks, &patched)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes."));
                changed = changed || patched != xml;
                xml = patched;
            }
            if (changes.setProofingLanguage) {
                if (!patchProofingLanguage(xml, changes.proofingLanguage, &patched)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes."));
                changed = changed || patched != xml;
                xml = patched;
            }
            if (changes.setWorkbookProtection) {
                if (!patchWorkbookProtection(xml, changes.workbookProtection, &patched)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook's protection could not be saved."));
                changed = changed || patched != xml;
                xml = patched;
            }
            if (changes.setCustomViews) {
                if (!patchCustomViews(xml, changes.customViews, &patched)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook's custom views could not be saved."));
                changed = changed || patched != xml;
                xml = patched;
            }
            if (!newPivotCaches.empty()) {
                if (!addPivotCaches(xml, newPivotCaches, &patched)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook part is not in the form this program changes."));
                changed = true;
                xml = patched;
            }
            if (changes.dropExternalLinks && removeExternalReferences(xml, &patched)) {
                xml = patched;
                changed = true;
            }
            if (changes.fullCalcOnLoad && setFullCalcOnLoad(xml, &patched)) {
                xml = patched;
                changed = true;
            }
            if (!changes.oleSizeRef.isEmpty() && setOleSize(xml, changes.oleSizeRef, &patched) && patched != xml) {
                xml = patched;
                changed = true;
            }
            if (slicersLeaveWorkbook) {
                patched = dropDefinedNames(dropExtensionEntries(xml, "slicerCache", slicerPlan.workbookEntries), slicerPlan.definedNames);
                if (patched != xml) {
                    xml = patched;
                    changed = true;
                }
            }
            if (changed) replaced.insert(index, xml);
        }
    }

    // ---- the custom views that were deleted: the sheets that hold an entry for one are written again without it
    QSet<QString> viewGuids;
    for (const QString &g : changes.dropViewGuids) viewGuids.insert(g.toUpper());
    QHash<int, int> stripEntries;   // entry -> sheet
    if (!viewGuids.isEmpty()) {
        for (int sheet = 0; sheet < book.info().sheets.size(); ++sheet) {
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.deleted || se.isNew || se.kind != SheetKind::Worksheet || se.part.isEmpty()) continue;
            const int index = entryOfPart(se.part);
            QByteArray data;
            if (index < 0 || !inflate(index, &data) || !data.contains("customSheetView")) continue;
            QByteArray stripped;
            if (!stripCustomSheetViews(data, viewGuids, &stripped) || stripped == data) continue;
            stripEntries.insert(index, sheet);
            sheetOfEntry.insert(index, sheet);
        }
    }

    // ---- the sheets whose lists of slicers lose an entry (written through the sheet's own writer, and the entries taken out of what it wrote)
    QHash<int, QStringList> slicerEntries;   // entry -> the relationship ids
    QHash<int, QString> drawingLinks;        // entry -> the id of the link to a drawing taken away (the sheet's drawing element goes)
    for (const auto &[sheet, id] : emptiedDrawings) {
        if (sheet < 0 || sheet >= book.info().sheets.size()) continue;
        const int index = entryOfPart(book.info().sheets[sheet].part);
        if (index < 0) continue;
        if (replaced.contains(index)) {
            replaced.insert(index, dropDrawingElement(replaced.value(index), id));
            continue;
        }
        drawingLinks.insert(index, id);
        sheetOfEntry.insert(index, sheet);
    }
    for (const auto &[sheet, ids] : slicerPlan.sheetEntries) {
        if (sheet < 0 || sheet >= book.info().sheets.size()) continue;
        const SheetEntry &se = book.info().sheets[sheet];
        if (se.deleted || se.isNew || se.kind != SheetKind::Worksheet || se.part.isEmpty()) continue;
        const int index = entryOfPart(se.part);
        if (index < 0) continue;
        if (replaced.contains(index)) {
            replaced.insert(index, dropExtensionEntries(replaced.value(index), "slicer", ids));
            continue;
        }
        slicerEntries.insert(index, ids);
        sheetOfEntry.insert(index, sheet);
    }

    // ---- the fonts the text of parts names (rich runs, shapes, charts), renamed where they stand
    if (!changes.fontTextRenames.isEmpty()) {
        for (int i = 0; i < directory.size(); ++i) {
            if (dropped.contains(i) || sheetOfEntry.contains(i) || !partNamesFontsInText(directory[i].name.startsWith(QLatin1Char('/')) ? directory[i].name : QLatin1Char('/') + directory[i].name)) continue;
            QByteArray xml;
            if (replaced.contains(i)) xml = replaced.value(i);
            else if (!inflate(i, &xml)) continue;
            bool any = false;
            for (const auto &r : changes.fontTextRenames) {
                bool did = false;
                xml = renameFontsInText(xml, r.first, r.second, &did);
                any = any || did;
            }
            if (any) replaced.insert(i, xml);
        }
    }

    // (the sheets whose inline strings have runs in fonts: written through the renames, though nothing else in them changed)
    if (!changes.fontTextRenames.isEmpty())
        for (const int sheet : changes.richTextSheets) {
            if (sheet < 0 || sheet >= book.info().sheets.size()) continue;
            const SheetEntry &se = book.info().sheets[sheet];
            if (se.deleted || se.isNew || se.kind != SheetKind::Worksheet || se.part.isEmpty()) continue;
            const int index = entryOfPart(se.part);
            if (index >= 0 && !sheetOfEntry.contains(index) && !replaced.contains(index) && !dropped.contains(index)) sheetOfEntry.insert(index, sheet);
        }

    // ---- the new ZIP, entry by entry in the old order
    ZipWriter zip;
    ZipSink sink(&zip);
    QSet<QString> written;
    const bool hasShared = !book.sharedStringsPart().isEmpty();
    for (int i = 0; i < directory.size(); ++i) {
        const ZipEntry &e = directory[i];
        if (cancel && cancel->load()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
        const QString key = plain(e.name);
        if (entryAt.value(key) != i && written.contains(key)) continue;   // (of two entries of one name the first stands)
        if (dropped.contains(i)) continue;
        written.insert(key);
        if (replaced.contains(i)) {
            zip.add(e.name, replaced.value(i), true);
            rep.changedParts << e.name;
            ++rep.partsChanged;
        } else if (sheetOfEntry.contains(i)) {
            const int sheet = sheetOfEntry.value(i);
            const auto changed = changes.sheets.find(sheet);
            const bool patch = changed != changes.sheets.end() && !changed->second.empty();
            const bool mover = moveSheets.contains(sheet);
            static const SheetChanges noChanges;
            zip.beginStream(e.name, true);
            ZipEntryDevice device(bytes, e);
            bool ok = device.open(QIODevice::ReadOnly);
            // (a sheet that loses entries of deleted custom views is written to memory first, and those taken out)
            BufferSink whole;
            const bool renameText = !changes.fontTextRenames.isEmpty() && changes.richTextSheets.contains(sheet);
            PartSink *target = stripEntries.contains(i) || renameText || slicerEntries.contains(i) || drawingLinks.contains(i) ? static_cast<PartSink *>(&whole) : static_cast<PartSink *>(&sink);
            if (ok && mover && patch) {
                // (the file's cells are put in the places the edits leave them, and then the cells that changed are put in)
                BufferSink moved;
                ok = moveSheetPart(&device, &moved, ctx, sheet, nullptr, &why, cancel);
                QBuffer in(&moved.bytes);
                ok = ok && in.open(QIODevice::ReadOnly) && patchSheet(&in, target, changed->second, hasShared, &why, cancel);
            } else if (ok && mover) {
                ok = moveSheetPart(&device, target, ctx, sheet, nullptr, &why, cancel);
            } else if (ok) {
                ok = patchSheet(&device, target, changed != changes.sheets.end() ? changed->second : noChanges, hasShared, &why, cancel);
            }
            if (ok && target == &whole) {
                QByteArray stripped = whole.bytes;
                if (stripEntries.contains(i)) ok = stripCustomSheetViews(whole.bytes, viewGuids, &stripped);
                if (ok && renameText)
                    for (const auto &r : changes.fontTextRenames) stripped = renameFontsInText(stripped, r.first, r.second);
                if (ok && slicerEntries.contains(i)) stripped = dropExtensionEntries(stripped, "slicer", slicerEntries.value(i));
                if (ok && drawingLinks.contains(i)) stripped = dropDrawingElement(stripped, drawingLinks.value(i));
                if (ok) sink.write(stripped.constData(), stripped.size());
            }
            if (!ok) {
                zip.endStream();
                return fail(why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "A sheet of the file could not be read to be saved.") : why);
            }
            zip.endStream();
            rep.changedParts << e.name;
            ++rep.partsChanged;
            ++rep.sheetsRewritten;
        } else {
            if (e.dataAt < 0 || e.dataAt + e.csize > bytes.size()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The file this workbook was opened from is damaged."));
            zip.addRaw(e.name, e.method, e.crc, quint32(e.csize), quint32(e.usize), bytes.constData() + e.dataAt);
            ++rep.partsCopied;
        }
    }
    for (const auto &[name, data] : newEntries) {
        zip.add(name, data, true);
        rep.changedParts << name;
        ++rep.partsChanged;
    }
    // the sheets that were added, made whole: the skeleton with their cells, sizes, and merged ranges put in
    for (const NewSheet &n : newSheets) {
        if (cancel && cancel->load()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
        if (book.info().sheets[n.sheet].kind == SheetKind::Chartsheet) {
            // a chart sheet a person made: the page that holds the chart's drawing, and the link to it
            const auto drawingLink = newSheetRels.find(n.sheet);
            QByteArray chartSheetXml = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<chartsheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                                       "<sheetViews><sheetView workbookViewId=\"0\" zoomToFit=\"1\"/></sheetViews>";
            if (drawingLink != newSheetRels.end()) chartSheetXml += "<drawing r:id=\"" + xmlscan::escapeAttribute(newDrawingRel[n.sheet]) + "\"/>";
            chartSheetXml += "</chartsheet>";
            zip.add(n.part.startsWith(QLatin1Char('/')) ? n.part.mid(1) : n.part, chartSheetXml, true);
            if (drawingLink != newSheetRels.end()) {
                QString relsOfNew = relationshipsPartOf(n.part);
                if (relsOfNew.startsWith(QLatin1Char('/'))) relsOfNew.remove(0, 1);
                zip.add(relsOfNew, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">" + drawingLink->second + "</Relationships>", true);
            }
            rep.changedParts << n.part;
            ++rep.partsChanged;
            ++rep.sheetsRewritten;
            continue;
        }
        const auto found = changes.sheets.find(n.sheet);
        SheetChanges sc;
        if (found != changes.sheets.end()) sc = found->second;
        QByteArray skeleton = sc.skeleton;
        if (skeleton.isEmpty())
            skeleton = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData/></worksheet>";
        // a copy takes what the sheet it was copied from has that the program keeps no model of (protection, filter, links, page setup, breaks), moved by the edits made to rows and columns
        QByteArray linkRelationships;
        if (!sc.copyFromPart.isEmpty()) {
            const auto source = package.openPart(sc.copyFromPart);
            SheetExtras extras;
            QString carryWhy;
            if (!source || !readSheetExtras(source.get(), &extras, &carryWhy))
                return fail(carryWhy.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "The sheet that was copied could not be read again.") : carryWhy);
            MoveContext copyCtx = ctx;
            copyCtx.edits = sc.copyEdits;
            copyCtx.edits.insert(copyCtx.edits.end(), ctx.edits.begin(), ctx.edits.end());
            if (!moveSheetExtras(&extras, copyCtx, n.sheet, &carryWhy, cancel)) return fail(carryWhy);
            skeleton = skeletonWithExtras(skeleton, extras, sc.isProtected);
            linkRelationships = hyperlinkRelationshipsXml(package.relationships(sc.copyFromPart));
        } else if (sc.isProtected || skeleton.contains("<outlinePr")) {
            skeleton = skeletonWithExtras(skeleton, SheetExtras(), sc.isProtected);
        }
        QBuffer in(&skeleton);
        in.open(QIODevice::ReadOnly);
        zip.beginStream(n.part.startsWith(QLatin1Char('/')) ? n.part.mid(1) : n.part, true);
        const bool ok = patchSheet(&in, &sink, sc, hasShared, &why, cancel);
        zip.endStream();
        if (!ok) return fail(why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "A sheet that was added could not be made.") : why);
        if (const auto drawingLink = newSheetRels.find(n.sheet); drawingLink != newSheetRels.end()) linkRelationships += drawingLink->second;
        if (!linkRelationships.isEmpty()) {
            // (the copy's links to places outside the workbook: its own relationships, with the ids the links name)
            QString relsOfNew = relationshipsPartOf(n.part);
            if (relsOfNew.startsWith(QLatin1Char('/'))) relsOfNew.remove(0, 1);
            zip.add(relsOfNew, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">" + linkRelationships + "</Relationships>", true);
        }
        rep.changedParts << n.part;
        ++rep.partsChanged;
        ++rep.sheetsRewritten;
    }
    *out = zip.finish();
    return true;
}

bool writeFileAtomically(const QString &path, const QByteArray &bytes, QString *error)
{
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Save", "The file couldn't be written: %1").arg(file.errorString());
        return false;
    }
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Save", "The file couldn't be written: %1").arg(file.errorString());
        return false;
    }
    return true;
}

} // namespace jp::office::sheet
