#include "office/bodyoptions.h"
#include "render/pictureguard.h"
#include "render/svgscan.h"
#include "core/pictureops.h"
#include "core/presets.h"
#include "core/chartobject.h"
#include <QMutex>
#include <QMutexLocker>

#include "flow/flowdocument.h"

#include "core/boxlinks.h"
#include "core/drawnitems.h"
#include "app/picturetools.h"
#include "core/barcodeitem.h"
#include "core/connsites.h"
#include "app/iconpicker.h"
#include "core/editops.h"
#include "core/tableops.h"
#include "core/textboxops.h"
#include "app/compresspictures.h"
#include "office/barcodemarker.h"
#include "office/picturefx_blip.h"
#include "core/blipeffects.h"
#include "core/picturefx.h"
#include "core/drawnitems.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "sheet/chartbook.h"
#include "sheet/chartembed.h"
#include "office/drawingml_color.h"
#include "office/drawingml_write.h"
#include "render/textart.h"
#include "render/shapes.h"
#include "office/drawingml_effects.h"
#include "core/pathpoints.h"
#include "office/drawingml.h"
#include "office/drawingml_geometry.h"
#include "office/xml.h"
#include "office/theme.h"
#include "sheet/chartmake.h"
#include "core/writeprops.h"
#include "text/textprops.h"
#include "wml/wml.h"
#include "wml/xmltree.h"
#include "wml/wmlwrap.h"
#include "core/wrapfit.h"
#include "core/wrapoutline.h"
#include "app/settings.h"
#include "core/picturecrop.h"
#include "core/svg.h"
#include "core/document.h"

#include <QBuffer>
#include <QCache>
#include <QCryptographicHash>
#include <QDomDocument>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QImageReader>
#include <QPainter>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include "office/package.h"
#include <array>
#include <atomic>
#include <cmath>

namespace jp::write {

namespace {
// Work done on the drawings of the story, read by the tests (atomic, as the other counters of the document are).
std::atomic<qint64> g_drawingScans{0}, g_drawingsParsed{0}, g_drawingsWritten{0}, g_mergeShapesRead{0};
} // namespace

qint64 drawingScansForTest() { return g_drawingScans.load(); }
qint64 drawingsParsedForTest() { return g_drawingsParsed.load(); }
qint64 mergeShapesReadForTest() { return g_mergeShapesRead.load(); }
qint64 drawingsWrittenForTest() { return g_drawingsWritten.load(); }

using namespace office::wml;

namespace {

constexpr double kEmuPerPoint = 12700.0;

qint64 emuOf(double points) { return qint64(std::llround(std::clamp(points, 0.0, 100000.0) * kEmuPerPoint)); }

// The prefixes a drawing kept as written may use.
const QByteArray &declarations()
{
    static const QByteArray d =
        "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
        "xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:w10=\"urn:schemas-microsoft-com:office:word\" "
        "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
        "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" "
        "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\" "
        "xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\" xmlns:wp14=\"http://schemas.microsoft.com/office/word/2010/wordprocessingDrawing\"";
    return d;
}

// Text kept in an attribute or as alt text: no character XML refuses, a pair of surrogates whole and a lone one dropped, and at most `limit` UTF-16 units (a pair is not cut).
QString cleanText(const QString &text, int limit)
{
    QString clean;
    clean.reserve(int(std::min<qsizetype>(text.size(), limit)));
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar ch = text[i];
        const ushort u = ch.unicode();
        if (ch.isHighSurrogate()) {
            if (i + 1 < text.size() && text[i + 1].isLowSurrogate()) {
                if (clean.size() + 2 > limit) break;
                clean += ch;
                clean += text[i + 1];
                ++i;
            }
            continue;
        }
        if (ch.isLowSurrogate() || u == 0xFFFE || u == 0xFFFF) continue;
        if (clean.size() >= limit) break;
        clean += u < 0x20 && u != 0x09 ? QChar(QLatin1Char(' ')) : ch;
    }
    return clean;
}

QByteArray attribute(const QString &text, int limit) { return cleanText(text, limit).toHtmlEscaped().toUtf8(); }

// The attributes of a start tag, in order, as written (the values with their quotes); the declarations of prefixes are kept apart.
using Attributes = QVector<std::pair<QByteArray, QByteArray>>;

Attributes attributesOf(const QByteArray &startTag, Attributes *declarations = nullptr)
{
    Attributes out;
    static const QRegularExpression re(QStringLiteral("\\s([\\w:.-]+)\\s*=\\s*(\"[^\"]*\"|'[^']*')"));
    const QString text = QString::fromUtf8(startTag);
    const qsizetype from = text.indexOf(QLatin1Char(' '));
    if (from < 0) return out;
    auto it = re.globalMatch(text, from);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QByteArray name = m.captured(1).toUtf8(), value = m.captured(2).toUtf8();
        if (name == "xmlns" || name.startsWith("xmlns:")) {
            if (declarations) declarations->push_back({name, value});
        } else {
            out.push_back({name, value});
        }
    }
    return out;
}

void setAttribute(Attributes *attrs, const QByteArray &name, const QByteArray &quoted)
{
    for (auto &a : *attrs)
        if (a.first == name) {
            a.second = quoted;
            return;
        }
    attrs->push_back({name, quoted});
}

void removeAttribute(Attributes *attrs, const QByteArray &name)
{
    for (qsizetype i = 0; i < attrs->size(); ++i)
        if ((*attrs)[i].first == name) {
            attrs->removeAt(i);
            return;
        }
}

QByteArray attributeValue(const Attributes &attrs, const QByteArray &name)
{
    for (const auto &a : attrs)
        if (a.first == name) return a.second.mid(1, a.second.size() - 2);
    return {};
}

QByteArray written(const Attributes &attrs)
{
    QByteArray out;
    for (const auto &a : attrs) out += " " + a.first + "=" + a.second;
    return out;
}

QByteArray quote(const QByteArray &value) { return "\"" + value + "\""; }

// A drawing of one picture, as its parts: what the program writes again when the picture changes, and everything else of the element, which it keeps as it was.
struct Model {
    bool floating = false;
    qint64 cx = 0, cy = 0;                    // EMU
    PictureWrap wrap = PictureWrap::Inline;
    QByteArray wrapRaw;                       // the wrap element as the file had it (kept while the kind of wrap is)
    PictureWrap wrapRawOf = PictureWrap::Inline;
    qint64 distT = 0, distB = 0, distL = 0, distR = 0;
    QByteArray posH, posV;                    // positionH and positionV as written
    QByteArray effectExtent, frameProps, graphic;
    qint64 relativeHeight = 251658240;
    Attributes declarations;                  // the prefixes the drawing declares
    Attributes itemAttributes;                // the attributes of the inline or anchor the program does not set (wp14:anchorId and the like)
    Attributes anchorFlags;                   // locked, layoutInCell, allowOverlap, simplePos as written
    Attributes docPr;                         // the attributes of wp:docPr (id, name, descr, hidden, title...)
    QByteArray docPrInner;                    // what is inside wp:docPr (a hyperlink on the picture...)
    QByteArray between;                       // children between the wrap and the graphic that the program does not know
    struct Kept {
        QByteArray name, raw;
    };
    QVector<Kept> trailing;                   // children after the graphic (the newer format's size relations...)
};

QByteArray defaultPosH() { return "<wp:positionH relativeFrom=\"column\"><wp:posOffset>0</wp:posOffset></wp:positionH>"; }
QByteArray defaultPosV() { return "<wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>0</wp:posOffset></wp:positionV>"; }

QByteArray wrapElement(PictureWrap wrap, const QPolygonF &outline = QPolygonF())
{
    switch (wrap) {
    case PictureWrap::Square: return "<wp:wrapSquare wrapText=\"bothSides\"/>";
    case PictureWrap::Tight:
        if (!outline.isEmpty()) return "<wp:wrapTight wrapText=\"bothSides\">" + wrapPolygonXml(outline, false) + "</wp:wrapTight>";
        return "<wp:wrapTight wrapText=\"bothSides\"><wp:wrapPolygon edited=\"0\"><wp:start x=\"0\" y=\"0\"/><wp:lineTo x=\"0\" y=\"21600\"/><wp:lineTo x=\"21600\" y=\"21600\"/>"
               "<wp:lineTo x=\"21600\" y=\"0\"/><wp:lineTo x=\"0\" y=\"0\"/></wp:wrapPolygon></wp:wrapTight>";
    case PictureWrap::TopAndBottom: return "<wp:wrapTopAndBottom/>";
    default: return "<wp:wrapNone/>";
    }
}

// Children that only an anchored drawing may have.
bool anchorOnly(const QByteArray &name) { return name == "sizeRelH" || name == "sizeRelV" || name == "pctPosHOffset" || name == "pctPosVOffset" || name == "pctPosHeight" || name == "pctPosWidth"; }

QByteArray drawingXml(const Model &m)
{
    auto n = [](qint64 v) { return QByteArray::number(v); };
    Attributes decl = m.declarations;
    for (const auto &required : {std::pair<QByteArray, QByteArray>{"xmlns:wp", "\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\""},
                                 {"xmlns:a", "\"http://schemas.openxmlformats.org/drawingml/2006/main\""},
                                 {"xmlns:pic", "\"http://schemas.openxmlformats.org/drawingml/2006/picture\""},
                                 {"xmlns:r", "\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""}}) {
        bool has = false;
        for (const auto &d : decl) has = has || d.first == required.first;
        if (!has) decl.push_back(required);
    }
    QByteArray x = "<w:drawing" + written(decl) + ">";
    const QByteArray extent = "<wp:extent cx=\"" + n(m.cx) + "\" cy=\"" + n(m.cy) + "\"/>";
    QByteArray docPr = "<wp:docPr" + written(m.docPr);
    docPr += m.docPrInner.isEmpty() ? QByteArray("/>") : ">" + m.docPrInner + "</wp:docPr>";
    const QByteArray frame = m.frameProps.isEmpty() ? QByteArray("<wp:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=\"1\"/></wp:cNvGraphicFramePr>") : m.frameProps;
    QByteArray trailing;
    for (const Model::Kept &k : m.trailing)
        if (m.floating || !anchorOnly(k.name)) trailing += k.raw;
    if (!m.floating) {
        Attributes attrs = m.itemAttributes;
        QByteArray start = "<wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"" + written(attrs) + ">";
        x += start + extent + m.effectExtent + m.between + docPr + frame + m.graphic + trailing + "</wp:inline>";
    } else {
        const bool behind = m.wrap == PictureWrap::BehindText;
        Attributes flags = m.anchorFlags;
        auto flag = [&](const char *name, const char *fallback) {
            const QByteArray v = attributeValue(flags, name);
            return v.isEmpty() ? QByteArray(fallback) : v;
        };
        x += "<wp:anchor distT=\"" + n(m.distT) + "\" distB=\"" + n(m.distB) + "\" distL=\"" + n(m.distL) + "\" distR=\"" + n(m.distR) + "\" simplePos=\"" + flag("simplePos", "0") + "\" relativeHeight=\"" +
             n(m.relativeHeight) + "\" behindDoc=\"" + (behind ? "1" : "0") + "\" locked=\"" + flag("locked", "0") + "\" layoutInCell=\"" + flag("layoutInCell", "1") + "\" allowOverlap=\"" +
             flag("allowOverlap", "1") + "\"" + written(m.itemAttributes) + ">";
        x += "<wp:simplePos x=\"0\" y=\"0\"/>" + (m.posH.isEmpty() ? defaultPosH() : m.posH) + (m.posV.isEmpty() ? defaultPosV() : m.posV) + extent + m.effectExtent;
        x += !m.wrapRaw.isEmpty() && m.wrapRawOf == m.wrap ? m.wrapRaw : wrapElement(m.wrap);
        x += m.between + docPr + frame + m.graphic + trailing + "</wp:anchor>";
    }
    x += "</w:drawing>";
    return x;
}

// The graphic of a new picture: the picture `rid` names, stretched over a frame of this size.
QByteArray pictureGraphic(const QString &rid, qint64 cx, qint64 cy, const QByteArray &name, int id, const QString &svgRid = QString())
{
    auto n = [](qint64 v) { return QByteArray::number(v); };
    // (A picture that is also an SVG has it linked in the blip's extension list, as the other programs link one.)
    QByteArray blip = "<a:blip r:embed=\"" + rid.toUtf8() + "\"";
    if (svgRid.isEmpty())
        blip += "/>";
    else
        blip += "><a:extLst><a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\"><asvg:svgBlip xmlns:asvg=\"http://schemas.microsoft.com/office/drawing/2016/SVG/main\" r:embed=\"" + svgRid.toUtf8() +
                "\"/></a:ext></a:extLst></a:blip>";
    return "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr><pic:cNvPr id=\"" + n(id) + "\" name=\"" + name +
           "\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill>" + blip + "<a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/>"
           "<a:ext cx=\"" + n(cx) + "\" cy=\"" + n(cy) + "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic>";
}

// The ids of the parts a picture's blip names: the picture itself (r:embed) and the SVG linked in its extension list (the svgBlip).
struct BlipRefs {
    QString png, svg;
};

BlipRefs blipRefsOf(const QByteArray &graphic)
{
    static const QRegularExpression blip(QStringLiteral("<a:blip\\b[^>]*?\\br:embed=\"([^\"]+)\""));
    static const QRegularExpression svg(QStringLiteral("<(?:[A-Za-z0-9_.-]+:)?svgBlip\\b[^>]*?\\br:embed=\"([^\"]+)\""));
    const QString text = QString::fromUtf8(graphic);
    BlipRefs refs;
    if (const QRegularExpressionMatch m = blip.match(text); m.hasMatch()) refs.png = m.captured(1);
    if (const QRegularExpressionMatch m = svg.match(text); m.hasMatch()) refs.svg = m.captured(1);
    return refs;
}

qint64 emuAttr(const XmlTree &t, int n, const char *name)
{
    return std::clamp<qint64>(qint64(t.attr(n, name).toDouble()), 0, qint64(100000) * 12700);
}

// A drawing that is one plain picture, read as the parts above; false for anything else.
bool parseDrawing(const QByteArray &raw, Model *m)
{
    if (!raw.startsWith("<w:drawing")) return false;
    XmlTree t;
    if (!t.parse("<x " + declarations() + ">" + raw + "</x>", nullptr)) return false;
    const int drawing = t.firstChild(t.root());
    if (drawing < 0 || t.localName(drawing) != "drawing") return false;
    int item = -1;
    for (int c = t.firstChild(drawing); c >= 0; c = t.next(c)) {
        const QByteArray name = t.localName(c);
        if ((name == "inline" || name == "anchor") && item < 0) item = c;
        else return false;
    }
    if (item < 0) return false;
    Model out;
    // (What the drawing declares itself, the wrapper's own declarations left out.)
    {
        Attributes all;
        const Attributes mine = attributesOf(raw.left(raw.indexOf('>') + 1), &all);
        Q_UNUSED(mine);
        out.declarations = all;
    }
    out.floating = t.localName(item) == "anchor";
    out.distT = emuAttr(t, item, "distT");
    out.distB = emuAttr(t, item, "distB");
    out.distL = emuAttr(t, item, "distL");
    out.distR = emuAttr(t, item, "distR");
    if (t.has(item, "relativeHeight")) out.relativeHeight = std::clamp<qint64>(t.attr(item, "relativeHeight").toLongLong(), 0, 4294967295LL);
    const bool behind = t.attr(item, "behindDoc") == QLatin1String("1") || t.attr(item, "behindDoc") == QLatin1String("true");
    {
        Attributes ignored;
        const Attributes attrs = attributesOf(t.startTag(item), &ignored);
        static const QSet<QByteArray> set = {"distT", "distB", "distL", "distR", "relativeHeight", "behindDoc"};
        static const QSet<QByteArray> flags = {"locked", "layoutInCell", "allowOverlap", "simplePos"};
        for (const auto &a : attrs) {
            if (set.contains(a.first)) continue;
            if (flags.contains(a.first)) out.anchorFlags.push_back(a);
            else out.itemAttributes.push_back(a);
        }
    }
    bool wrapNone = false, sawGraphic = false;
    for (int k = t.firstChild(item); k >= 0; k = t.next(k)) {
        const QByteArray tag = t.localName(k);
        if (tag == "extent") {
            out.cx = emuAttr(t, k, "cx");
            out.cy = emuAttr(t, k, "cy");
        } else if (tag == "simplePos") {
            continue;
        } else if (tag == "effectExtent") {
            out.effectExtent = t.raw(k);
        } else if (tag == "docPr") {
            Attributes ignored;
            out.docPr = attributesOf(t.startTag(k), &ignored);
            out.docPrInner = t.isEmptyElement(k) ? QByteArray() : t.inner(k);
        } else if (tag == "cNvGraphicFramePr") {
            out.frameProps = t.raw(k);
        } else if (tag == "graphic") {
            out.graphic = t.raw(k);
            sawGraphic = true;
        } else if (tag == "positionH") {
            out.posH = t.raw(k);
        } else if (tag == "positionV") {
            out.posV = t.raw(k);
        } else if (tag == "wrapSquare" || tag == "wrapThrough" || tag == "wrapTight" || tag == "wrapTopAndBottom" || tag == "wrapNone") {
            out.wrapRaw = t.raw(k);
            out.wrapRawOf = tag == "wrapSquare" ? PictureWrap::Square : tag == "wrapTopAndBottom" ? PictureWrap::TopAndBottom : tag == "wrapNone" ? PictureWrap::InFrontOfText : PictureWrap::Tight;
            wrapNone = tag == "wrapNone";
        } else if (sawGraphic) {
            out.trailing.push_back({tag, t.raw(k)});
        } else {
            out.between += t.raw(k);
        }
    }
    const bool isChart = out.graphic.contains("drawingml/2006/chart") && out.graphic.contains("<c:chart");
    const bool isDiagram = out.graphic.contains("drawingml/2006/diagram") && out.graphic.contains("relIds");
    const bool isShape = out.graphic.contains("wsp") && !out.graphic.contains("<pic:pic");
    // (A 3-D model's own drawing is read for its box, beside the picture kept for programs that cannot show it.)
    const bool isModel = out.graphic.contains("model3d") && out.graphic.contains("r:embed");
    // (A line may have no height or no width, but not neither.)
    if (out.graphic.isEmpty() || !(out.graphic.contains("blip") || isShape || isChart || isDiagram || isModel) || (isShape ? out.cx < 0 || out.cy < 0 || out.cx + out.cy <= 0 : out.cx <= 0 || out.cy <= 0)) return false;
    if (out.docPr.isEmpty()) out.docPr = {{"id", "\"1\""}, {"name", "\"Picture\""}};
    if (!out.floating) {
        out.wrap = PictureWrap::Inline;
    } else if (wrapNone || out.wrapRaw.isEmpty()) {
        out.wrap = behind ? PictureWrap::BehindText : PictureWrap::InFrontOfText;
        out.wrapRawOf = out.wrap;
    } else {
        out.wrap = out.wrapRawOf;
    }
    *m = out;
    return true;
}

// The highest id a drawing in these bytes has (a wp:docPr's).
int highestDrawingIdIn(const QByteArray &bytes)
{
    int highest = 0;
    // (A drawing's wp:docPr, and the cNvPr of each member of a group, which names itself.)
    for (const char *needle : {"docPr", "cNvPr"})
        for (qsizetype at = bytes.indexOf(needle); at >= 0; at = bytes.indexOf(needle, at + 5)) {
            const qsizetype id = bytes.indexOf(" id=\"", at);
            if (id < 0 || id - at > 400) continue;
            int value = 0, digits = 0;
            for (qsizetype i = id + 5; i < bytes.size() && bytes[i] >= '0' && bytes[i] <= '9' && digits < 9; ++i, ++digits) value = value * 10 + (bytes[i] - '0');
            highest = std::max(highest, value);
        }
    return highest;
}

// The highest id the text's drawings have.
int highestDrawingId(const QTextDocument *story)
{
    int highest = 0;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            const QByteArray bytes = storedBytes(cf, prop::Atom);
            if (bytes.contains("docPr") || bytes.contains("cNvPr")) highest = std::max(highest, highestDrawingIdIn(bytes));
        }
    return std::min(highest, 2000000000 - 2);
}

// The character format of the character just after `position` (its own fragment's: a cursor at the start of a paragraph would give the paragraph's first character's).
QTextCharFormat formatAfter(const QTextDocument *story, int position)
{
    for (QTextBlock::iterator it = story->findBlock(position).begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        if (position >= f.position() && position < f.position() + f.length()) return f.charFormat();
    }
    return QTextCharFormat();
}

bool isPictureShape(const QVector<Shape> &shapes) { return !shapes.isEmpty() && shapes.first().kind == Shape::Picture && shapes.first().chartEmbed.isEmpty() && shapes.first().diagramEmbed.isEmpty(); }

// A drawn object's kind: a shape of the drawing format that is a line is a line, one with text is a text box.
DrawnKind kindOfShape(const Shape &s)
{
    if (!s.chartEmbed.isEmpty()) return DrawnKind::Chart;
    if (!s.diagramEmbed.isEmpty()) return DrawnKind::Diagram;
    if (s.kind == Shape::Picture) return DrawnKind::Picture;
    if (s.kind == Shape::TextBox) return DrawnKind::TextBox;
    if (s.kind == Shape::Line) return DrawnKind::Line;
    return s.wsp.contains("prst=\"line\"") || s.wsp.contains("prst=\"straightConnector1\"") || s.wsp.contains("prst=\"bentConnector") || s.wsp.contains("prst=\"curvedConnector") ? DrawnKind::Line : DrawnKind::Shape;
}

PictureWrap wrapOfShape(const Shape &s)
{
    if (!s.floating) return PictureWrap::Inline;
    switch (s.wrap) {
    case Shape::Square: return PictureWrap::Square;
    case Shape::Tight: return PictureWrap::Tight;
    case Shape::TopBottom: return PictureWrap::TopAndBottom;
    default: return s.behind ? PictureWrap::BehindText : PictureWrap::InFrontOfText;
    }
}

// Where the w:drawing that begins at `from` ends (the start of its closing tag): a text box may hold drawings of its own, so the first closing tag is not always its own.
qsizetype closingOfDrawing(const QByteArray &raw, qsizetype from)
{
    int depth = 0;
    qsizetype at = from;
    while (at < raw.size()) {
        const qsizetype open = raw.indexOf("<w:drawing", at), close = raw.indexOf("</w:drawing>", at);
        if (close < 0) return -1;
        if (open >= 0 && open < close && (raw[open + 10] == '>' || raw[open + 10] == ' ' || raw[open + 10] == '/')) {
            ++depth;
            at = open + 10;
        } else {
            if (--depth == 0) return close;
            at = close + 12;
        }
    }
    return -1;
}

// Where a 3-D model's two drawings are in the element a character keeps (a choice for newer programs, and the picture of the model beside it for the others): from, and one past the end.
struct ModelSpans {
    qsizetype choiceFrom = -1, choiceTo = -1, pictureFrom = -1, pictureTo = -1;
};

bool modelSpansOf(const QByteArray &raw, ModelSpans *out)
{
    const qsizetype choice = raw.indexOf("Choice");
    const qsizetype choiceAt = choice < 0 ? -1 : raw.indexOf("<w:drawing", choice);
    const qsizetype choiceEnd = choiceAt < 0 ? -1 : closingOfDrawing(raw, choiceAt);
    if (choiceEnd < 0 || !raw.mid(choiceAt, choiceEnd - choiceAt).contains("model3d")) return false;
    const qsizetype fallback = raw.indexOf("Fallback", choiceEnd);
    const qsizetype pictureStart = fallback < 0 ? -1 : raw.indexOf("<w:drawing", fallback);
    const qsizetype pictureEnd = pictureStart < 0 ? -1 : closingOfDrawing(raw, pictureStart);
    if (pictureEnd < 0 || !raw.mid(pictureStart, pictureEnd - pictureStart).contains("<pic:pic")) return false;
    *out = {choiceAt, choiceEnd + 12, pictureStart, pictureEnd + 12};
    return true;
}

// The atom a character holds, if it is a drawing; empty otherwise.
// `deletedToo`: the pictures of text that a tracked change deleted (or moved away) are drawings too, for the rows that look in every place; everything else leaves them as they are.
// `keptModel`: for the commands that work on the picture kept beside a 3-D model (its size, place, wrap, layer, and words) the atom is that picture's drawing, marked with the key "model3d"; changePicture writes
// each change to the model's drawing as well. The others leave such a character alone.
bool drawingAtomOf(const QTextCharFormat &cf, Inline *atom, bool deletedToo = false, bool keptModel = false)
{
    if (!cf.hasProperty(prop::Atom) || (!deletedToo && cf.hasProperty(prop::TrackedDeleted))) return false;
    const QByteArray bytes = storedBytes(cf, prop::Atom);
    if (!bytes.contains("drawing")) return false;
    const Inline a = unpackAtom(bytes);
    if (a.kind != Inline::RunAtom) return false;
    if (a.tag == QLatin1String("AlternateContent")) {
        // A shape or text box that a newer program wrote with a fallback for older ones: the choice that names the shape format is the drawing, and the fallback goes when it is changed (until
        // then the character keeps the file's own form, so the saved file is as it was).
        static const QRegularExpression shapeChoice(QStringLiteral("<(?:mc:)?Choice\\s[^>]*Requires=\"[^\"]*\\bwp[sg]\\b[^\"]*\""));
        const QString raw = QString::fromUtf8(a.raw);
        const QRegularExpressionMatch choice = shapeChoice.match(raw);
        ModelSpans spans;
        if (!choice.hasMatch() && keptModel && modelSpansOf(a.raw, &spans)) {
            Model own, kept;
            if (!parseDrawing(a.raw.mid(spans.choiceFrom, spans.choiceTo - spans.choiceFrom), &own) || !parseDrawing(a.raw.mid(spans.pictureFrom, spans.pictureTo - spans.pictureFrom), &kept)) return false;
            Inline drawing = a;
            drawing.tag = QStringLiteral("drawing");
            drawing.key = QStringLiteral("model3d");
            drawing.raw = a.raw.mid(spans.pictureFrom, spans.pictureTo - spans.pictureFrom);
            *atom = drawing;
            return true;
        }
        if (!choice.hasMatch()) return false;
        const qsizetype from = a.raw.indexOf("<w:drawing", choice.capturedStart()), to = from < 0 ? -1 : closingOfDrawing(a.raw, from);
        if (from < 0 || to < 0) return false;
        const qsizetype fallback = a.raw.indexOf("Fallback", choice.capturedStart());
        if (fallback >= 0 && fallback < from) return false;
        Inline drawing = a;
        drawing.tag = QStringLiteral("drawing");
        drawing.raw = a.raw.mid(from, to + 12 - from);
        *atom = drawing;
        return true;
    }
    if (a.tag != QLatin1String("drawing")) return false;
    *atom = a;
    return true;
}

// A picture file as it is kept: its bytes, the extension and content type of the part, and its size in points.
struct Prepared {
    QByteArray bytes;
    QString extension, contentType;
    QSizeF size;
    QByteArray svg;   // an SVG picture's own file, kept beside the PNG that `bytes` holds
    QImage seed;      // the picture as it was read, where it has transparency and is small enough to follow (a tight wrap starts from it)
};

PictureResult encodeImage(const QImage &image, Prepared *out)
{
    if (image.isNull()) return PictureResult::Unreadable;
    if (qint64(image.width()) * image.height() > kMostPicturePixels || image.width() > kMostPictureSide || image.height() > kMostPictureSide) return PictureResult::TooLarge;
    QBuffer buffer(&out->bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG") || out->bytes.isEmpty()) return PictureResult::Unreadable;
    if (qint64(out->bytes.size()) > kMostPictureBytes) return PictureResult::TooLarge;
    out->extension = QStringLiteral("png");
    out->contentType = QStringLiteral("image/png");
    out->size = QSizeF(image.width() * 0.75, image.height() * 0.75);
    if (image.hasAlphaChannel() && qint64(image.width()) * image.height() <= kMostSeedPixels) out->seed = image;
    return PictureResult::Ok;
}

// Whether bytes are an SVG file (by what they begin with, whatever plugin is there to read them).
bool looksLikeSvg(const QByteArray &bytes)
{
    if (bytes.startsWith("\x1f\x8b")) return false;
    return bytes.contains("<svg") || bytes.contains("<SVG");
}

// Whether an SVG refers to anything outside itself, or carries a picture in itself (the shared reader's look at the text, with the attributes as the reader finds them).
bool svgReachesOutside(const QByteArray &svg) { return svg::reachesOutside(svg); }

// Whether the first of a part's bytes are an SVG's (a picture's part is looked at as often as the pages are drawn: no more than the start of it is read).
bool startsLikeSvg(const QByteArray &bytes) { return svg::startsLikeSvg(bytes); }

// The SVG of a graphic: the one its svgBlip links, or a picture whose own part is an SVG (as a file of the other format that keeps SVGs gives it).
QByteArray graphicSvgOf(const WriteDoc &doc, const QByteArray &graphic)
{
    if (!graphic.contains("blip") || graphic.contains("wsp") || graphic.contains("wpg")) return QByteArray();
    const BlipRefs refs = blipRefsOf(graphic);
    if (!refs.svg.isEmpty()) {
        const QByteArray bytes = doc.relatedPartData(refs.svg);
        if (!bytes.isEmpty() && startsLikeSvg(bytes)) return bytes;
    }
    if (!refs.png.isEmpty()) {
        const QByteArray bytes = doc.relatedPartData(refs.png);
        if (!bytes.isEmpty() && startsLikeSvg(bytes)) return bytes;
    }
    return QByteArray();
}

}   // namespace

bool graphicDrawable(const QByteArray &svg)
{
    static thread_local QCache<QByteArray, bool> known(512);   // by the SHA-1 of the bytes
    const QByteArray key = QCryptographicHash::hash(svg, QCryptographicHash::Sha1);
    if (const bool *hit = known.object(key)) return *hit;
    const bool ok = svg::vetGraphic(svg) == svg::Vet::Ok && svgIsSafe(svg);
    known.insert(key, new bool(ok));
    return ok;
}

namespace {

// The PNG that goes beside a graphic's SVG: the drawing as the shared renderer draws it, from 256 to 1024 pixels on its longer side, in the shape of the frame it is shown in
// (`frame`, in points; the drawing's own where that is empty), the drawing placed in it as its preserveAspectRatio says (whole and centered, as a viewer shows it), on a clear ground.
// Not made for a drawing that is too much to draw (refused as the vetting of graphics refuses it).
enum class GraphicDrawn { Ok, Cannot, TooMuch };
GraphicDrawn graphicPng(const QByteArray &svg, QByteArray *png, QSizeF frame = QSizeF())
{
    if (const svg::Vet vet = svg::vetGraphic(svg); vet == svg::Vet::TooComplex || vet == svg::Vet::TooLarge) return GraphicDrawn::TooMuch;
    else if (vet != svg::Vet::Ok) return GraphicDrawn::Cannot;
    const auto opened = svg::openRenderer(svg);
    if (!opened) return GraphicDrawn::TooMuch;
    QSvgRenderer &renderer = *opened;
    if (!renderer.isValid()) return GraphicDrawn::Cannot;
    const QSizeF box = renderer.viewBoxF().size();
    if (!(box.width() > 0 && box.height() > 0) || !std::isfinite(box.width()) || !std::isfinite(box.height())) return GraphicDrawn::Cannot;
    const QSizeF shape = frame.width() > 0 && frame.height() > 0 && std::isfinite(frame.width()) && std::isfinite(frame.height()) ? frame : box;
    const double longest = std::max(box.width(), box.height()), target = std::clamp(longest, 256.0, 1024.0), side = std::max(shape.width(), shape.height());
    const QSize px(std::max(1, int(std::lround(shape.width() * target / side))), std::max(1, int(std::lround(shape.height() * target / side))));
    QImage image(px, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    bool drawn = false;
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        drawn = svg::paintFitted(renderer, svg, &painter, QRectF(QPointF(), QSizeF(px)), svg::kMostClipRuns);
    }
    if (!drawn) return GraphicDrawn::TooMuch;
    png->clear();
    QBuffer buffer(png);
    buffer.open(QIODevice::WriteOnly);
    return image.save(&buffer, "PNG") && !png->isEmpty() && qint64(png->size()) <= kMostPictureBytes ? GraphicDrawn::Ok : GraphicDrawn::Cannot;
}

PictureResult prepare(const QByteArray &input, Prepared *out)
{
    if (input.isEmpty()) return PictureResult::Unreadable;
    if (qint64(input.size()) > kMostPictureBytes) return PictureResult::TooLarge;
    if (looksLikeSvg(input)) {
        switch (svg::vetGraphic(input)) {
        case svg::Vet::TooLarge:
        case svg::Vet::TooComplex: return PictureResult::TooLarge;
        case svg::Vet::Outside: return PictureResult::External;
        default: break;
        }
    } else if (input.startsWith("\x1f\x8b")) {
        return PictureResult::Unreadable;   // (a compressed SVG hides what it refers to)
    }
    QByteArray copy = input;
    QBuffer buffer(&copy);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QByteArray format = reader.format().toLower();
    // (A file the reader takes for an SVG is looked through whatever it begins with.)
    if ((format == "svg" || format == "svgz") && !looksLikeSvg(input)) return PictureResult::External;
    const QSize size = svg::imageSizeOf(reader);
    if (format.isEmpty() || !size.isValid() || size.isEmpty()) return PictureResult::Unreadable;
    if (qint64(size.width()) * size.height() > kMostPicturePixels || size.width() > kMostPictureSide || size.height() > kMostPictureSide) return PictureResult::TooLarge;
    struct Kept { const char *format, *extension, *type; };
    static const Kept kept[] = {{"png", "png", "image/png"}, {"jpeg", "jpeg", "image/jpeg"}, {"jpg", "jpeg", "image/jpeg"}, {"gif", "gif", "image/gif"}, {"bmp", "bmp", "image/bmp"},
                                {"tiff", "tiff", "image/tiff"}, {"tif", "tiff", "image/tiff"}};
    for (const Kept &k : kept) {
        if (format != k.format) continue;
        // (The file is read once, so that bytes that hold a picture's header and no picture are not taken.)
        const QImage whole = jp::readPictureWithinLimits(reader);   // (the header is judged first: a picture the limits refuse is not read)
        if (whole.isNull()) return PictureResult::Unreadable;
        out->bytes = input;
        out->extension = QString::fromLatin1(k.extension);
        out->contentType = QString::fromLatin1(k.type);
        out->size = QSizeF(size.width() * 0.75, size.height() * 0.75);
        if (whole.hasAlphaChannel() && qint64(whole.width()) * whole.height() <= kMostSeedPixels) out->seed = whole;
        return PictureResult::Ok;
    }
    const PictureResult drawn = encodeImage(format == "svg" || format == "svgz" ? reader.read() : jp::readPictureWithinLimits(reader), out);
    if (drawn == PictureResult::Ok && (format == "svg") && looksLikeSvg(input)) {
        // (An SVG is kept as itself, with a PNG drawn from it by the shared renderer beside it: sharp at 256 pixels or more, though the picture is as large as the SVG says.)
        out->svg = input;
        QByteArray png;
        if (graphicPng(input, &png, out->size) == GraphicDrawn::Ok) out->bytes = png;
    }
    return drawn;
}

// The most of the page's text a picture in a header or footer may be tall (a logo or a rule, not a page; the person sizes it from there).
constexpr double kHeaderPictureHeightShare = 0.25;

// The size a new picture is made at: the one it asks for, no wider than the column, or the cell of a table it goes in, or taller than the page's text (a quarter of it in a header or footer, which is of `story`).
QSizeF fitted(WriteDoc &doc, int position, QSizeF size, QTextDocument *story = nullptr)
{
    int sectionIndex = 0;
    const bool side = story && story != doc.story();
    if (side) doc.headerFooterSlotOf(story, &sectionIndex, nullptr, nullptr);
    else sectionIndex = doc.sectionAt(position);
    const flow::Section &sec = doc.flow().section(sectionIndex);
    double maxW = std::max(kLeastPictureSize, std::min(sec.columnWidth(), kMostPictureSize));
    const double text = sec.pageSize().height() - sec.margins.top() - sec.margins.bottom();
    double maxH = std::max(kLeastPictureSize, std::min(side ? text * kHeaderPictureHeightShare : text, kMostPictureSize));
    // (In turned text the picture is turned with the lines, and its height goes across the cell.)
    if (const CellRoom cell = cellRoomAt(doc, story ? story : doc.story(), position); cell.width > 0) {
        double &across = cell.turned ? maxH : maxW;
        across = std::min(across, cell.width);
    }
    double scale = 1;
    if (size.width() > maxW) scale = std::min(scale, maxW / size.width());
    if (size.height() > maxH) scale = std::min(scale, maxH / size.height());
    size *= scale;
    return QSizeF(std::clamp(size.width(), kLeastPictureSize, kMostPictureSize), std::clamp(size.height(), kLeastPictureSize, kMostPictureSize));
}

// A drawing a person puts in (a picture, a shape, a text box, a barcode, a chart, an object): with Track Changes on it is one inserted change in the text, as typed words are (Reject takes it away,
// Accept keeps it, and the caret stays just after it, as the drawing's own selection needs). In a header or a footer it is made as it is with tracking off, and the document says it was not recorded.
bool insertDrawing(WriteDoc &doc, QTextCursor &c, const Inline &atom, QTextCharFormat *made = nullptr, bool allowSide = false)
{
    if (!doc.trackChanges() || untrackedEditActive()) return insertDrawnAtom(doc, c, atom, made, allowSide);
    if (c.document() != doc.story()) {
        const quint64 before = doc.nextStepSerial();
        const bool put = insertDrawnAtom(doc, c, atom, made, allowSide);
        if (put && doc.nextStepSerial() > before) doc.noteUntrackedChange();
        return put;
    }
    const WriteDoc::StepGroup group(doc);
    if (!insertDrawnAtom(doc, c, atom, made, allowSide)) return false;
    // (over a selection, the words were deleted as typing over them deletes them: that deletion stays its own change, and the insertion holds the drawing alone)
    const int from = c.position() - 1;
    int to = c.position();
    trackRangeInserted(doc, doc.story(), from, &to);
    c.setPosition(from + 2);
    return true;
}

PictureResult insertPrepared(WriteDoc &doc, QTextCursor &c, const Prepared &p, const QString &name, PictureWrap wrap, const QString &alt, const PictureWrapDefault *layout = nullptr)
{
    if (layout) wrap = layout->wrap;
    QTextDocument *where = c.document();
    // (A header or footer takes a picture in line with its words, kept in the part's own relationships; a note takes none yet.)
    const bool inSide = where != doc.story() && doc.isHeaderFooterStory(where);
    if (where != doc.story() && !inSide) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put in a note yet.");
        return PictureResult::Refused;
    }
    if (inSide) wrap = PictureWrap::Inline;
    const QString part = inSide ? doc.partOfPictureAt(where, c.selectionStart()) : QString();
    const QSizeF size = fitted(doc, c.selectionStart(), p.size, where);
    bool added = false, svgAdded = false;
    const QString rid = doc.addPartMedia(part, p.bytes, p.extension, p.contentType, &added);
    // (An SVG picture is linked as the SVG itself, with the PNG beside it for the programs that can't draw one.)
    const QString svgRid = p.svg.isEmpty() ? QString() : doc.addPartMedia(part, p.svg, QStringLiteral("svg"), QStringLiteral("image/svg+xml"), &svgAdded);
    // (The pictures of a document come to no more than the total.)
    if ((added || svgAdded) && doc.mediaBytes() > doc.mediaLimit) {
        if (added) doc.removePartMedia(part, rid);
        if (svgAdded) doc.removePartMedia(part, svgRid);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The pictures in this document are as large together as JeffWrite puts in one, so this one is not added.");
        return PictureResult::TooLarge;
    }
    Model m;
    m.floating = wrap != PictureWrap::Inline;
    m.wrap = wrap;
    m.wrapRawOf = wrap;
    m.cx = emuOf(size.width());
    m.cy = emuOf(size.height());
    const int id = doc.nextDrawingId(doc.story());
    const QByteArray pictureName = attribute(name.isEmpty() ? QStringLiteral("Picture %1").arg(id) : name, 255);
    m.docPr = {{"id", quote(QByteArray::number(id))}, {"name", quote(pictureName)}};
    if (!alt.isEmpty()) m.docPr.push_back({"descr", quote(attribute(alt, kMostAltTextLength))});
    if (m.floating) {
        m.distL = m.distR = 114300;
        if (wrap == PictureWrap::BehindText) m.relativeHeight = 251658240 - 1;
        // (A tight wrap starts from what the picture shows: its transparency.)
        const QPolygonF seed = wrap == PictureWrap::Tight ? seededWrapOutline(QPainterPath(), QString(), p.seed, size) : QPolygonF();
        // (A layout kept by Set as Default Layout: the side, and the room round it where the text goes round.)
        if (layout && (wrap == PictureWrap::Square || wrap == PictureWrap::Tight || wrap == PictureWrap::TopAndBottom)) {
            auto emu = [](double points) { return qint64(std::llround(std::clamp(points, 0.0, kMostWrapDistance) * kEmuPerPoint)); };
            m.distT = emu(layout->top);
            m.distB = emu(layout->bottom);
            m.distL = emu(layout->left);
            m.distR = emu(layout->right);
            const char *side = layout->side == PictureWrapSide::Left ? "left" : layout->side == PictureWrapSide::Right ? "right" : layout->side == PictureWrapSide::Largest ? "largest" : "bothSides";
            m.wrapRaw = wrapElement(wrap, wrap == PictureWrap::Tight ? seed : QPolygonF());
            m.wrapRaw.replace("wrapText=\"bothSides\"", QByteArray("wrapText=\"") + side + "\"");
        } else if (wrap == PictureWrap::Tight && !seed.isEmpty()) {
            m.wrapRaw = wrapElement(wrap, seed);
        }
    }
    m.graphic = pictureGraphic(rid, m.cx, m.cy, pictureName, id, svgRid);
    Inline atom;
    atom.kind = Inline::RunAtom;
    atom.tag = QStringLiteral("drawing");
    atom.raw = drawingXml(m);
    if (!insertDrawing(doc, c, atom, nullptr, true)) {
        if (added) doc.removePartMedia(part, rid);
        if (svgAdded) doc.removePartMedia(part, svgRid);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put here, or this document holds as many pictures and drawn objects as JeffWrite can show.");
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

// Whether the drawing's own object is a shape (a text box may hold a picture of its own, which is no reason to take the whole for a picture).
bool isShapeGraphic(const QByteArray &graphic)
{
    const qsizetype shape = graphic.indexOf("<wps:wsp");
    if (shape < 0) return false;
    const qsizetype picture = graphic.indexOf("<pic:pic");
    return picture < 0 || shape < picture;
}

QByteArray graphicWithSize(const QByteArray &graphic, qint64 cx, qint64 cy);

// Whether `after` is `before` with no more changed in what is drawn than its size (the box: size, place, wrap, layer, and words, are outside the graphic).
bool onlyBoxChanged(const Model &before, const Model &after)
{
    return after.graphic == before.graphic || (after.graphic == graphicWithSize(before.graphic, after.cx, after.cy) && (after.cx != before.cx || after.cy != before.cy));
}

// Gives the character after `position` the picture `change` makes of its model: the element written again and the form the pages show, as one change of its format.
bool changePicture(WriteDoc &doc, int position, const std::function<bool(Model &)> &change, bool groupsToo = false, QTextDocument *where = nullptr, bool evenLocked = false, bool deletedToo = false)
{
    QTextDocument *story = where ? where : doc.pictureStory();
    if (position < 0 || position + 1 > story->characterCount() - 1) return false;
    if (!evenLocked && isLocked(story->findBlock(position))) return false;
    QTextCharFormat cf = formatAfter(story, position);
    Inline atom;
    if (!drawingAtomOf(cf, &atom, deletedToo, true)) return false;
    Model m;
    if (!parseDrawing(atom.raw, &m)) return false;
    // (A group is changed as a whole by the few commands that say so: its size, place, wrap, layer, and alt text.)
    if (!groupsToo && m.graphic.contains("<wpg:wgp")) return false;
    const Model before = m;
    if (!change(m)) return false;
    atom.raw = drawingXml(m);
    if (atom.key == QLatin1String("model3d")) {
        // The picture kept beside a 3-D model: only what is the same for the model (its box and its words) may change, and the model's drawing gets the same change, so that the two stay
        // the same size, in the same place, with the same words. A change of the picture itself (its crop, colors, or file) is refused.
        if (!onlyBoxChanged(before, m)) return false;
        Inline whole = unpackAtom(storedBytes(cf, prop::Atom));
        ModelSpans spans;
        Model own;
        if (!modelSpansOf(whole.raw, &spans) || !parseDrawing(whole.raw.mid(spans.choiceFrom, spans.choiceTo - spans.choiceFrom), &own)) return false;
        const Model ownBefore = own;
        if (!change(own) || !onlyBoxChanged(ownBefore, own)) return false;
        whole.raw.replace(spans.pictureFrom, spans.pictureTo - spans.pictureFrom, atom.raw);
        whole.raw.replace(spans.choiceFrom, spans.choiceTo - spans.choiceFrom, drawingXml(own));
        atom = whole;
    }
    if (cf.hasProperty(prop::TrackedDeleted)) {
        // (what a tracked change deleted is not shown: its drawing is only the file's text, which the same character keeps, written again)
        setStored(cf, prop::Atom, packAtom(atom));
        QTextCursor edit(story);
        edit.setPosition(position);
        edit.setPosition(position + 1, QTextCursor::KeepAnchor);
        edit.setCharFormat(cf);
        doc.keepObjectsForTheHistory();
        return true;
    }
    // A new form of a picture is made before anything changes, so that a picture that cannot be shown leaves the document as it was.
    cf.clearProperty(flow::fp::AnchorId);
    cf.clearProperty(tp::InlineObject);
    setStored(cf, prop::Atom, packAtom(atom));
    if (!doc.makeDrawnFormat(atom, &cf, doc.partOfPictureAt(story, position))) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This document holds as many pictures and drawn objects as JeffWrite can show. Save it, and open it again, to change more.");
        return false;
    }
    Q_UNUSED(before);
    QTextCursor edit(story);
    edit.setPosition(position);
    edit.setPosition(position + 1, QTextCursor::KeepAnchor);
    const QTextCharFormat was = formatAfter(story, position);
    edit.setCharFormat(cf);
    ++g_drawingsWritten;
    doc.retireDrawnForm(was);
    doc.keepObjectsForTheHistory();
    return true;
}

QByteArray withoutGlue(const QByteArray &graphic);

// The graphic's own size, the frame's `a:ext` (the first with a size): written again for a picture of another size.
QByteArray graphicWithSize(const QByteArray &graphic, qint64 cx, qint64 cy)
{
    static const QRegularExpression ext(QStringLiteral("<a:ext\\s+cx=\"[0-9]*\"\\s+cy=\"[0-9]*\""));
    QString text = QString::fromUtf8(graphic);
    const QRegularExpressionMatch found = ext.match(text);
    if (!found.hasMatch()) return graphic;
    text.replace(found.capturedStart(), found.capturedLength(), QStringLiteral("<a:ext cx=\"%1\" cy=\"%2\"").arg(cx).arg(cy));
    return text.toUtf8();
}

// Whether the drawing is an icon of Insert > Icons: its name says so (the name is kept by both file formats), and then its lines thicken and thin with its size.
constexpr char kIconNamePrefix[] = "Icon: ";
bool isIconModel(const Model &m)
{
    for (const auto &a : m.docPr)
        if (a.first == "name") return a.second.startsWith(QByteArray("\"") + kIconNamePrefix);
    return false;
}

// The graphic with the weight of its outline (the first a:ln that has one) multiplied by `factor`, held to what the line can be.
QByteArray graphicWithScaledLine(const QByteArray &graphic, double factor)
{
    static const QRegularExpression line(QStringLiteral("<a:ln(\\s[^>]*?)?\\bw=\"([0-9]+)\""));
    QString text = QString::fromUtf8(graphic);
    const QRegularExpressionMatch found = line.match(text);
    if (!found.hasMatch()) return graphic;
    const qint64 w = std::clamp<qint64>(std::llround(found.captured(2).toLongLong() * factor), 1, 20116800);
    text.replace(found.capturedStart(2), found.capturedLength(2), QString::number(w));
    return text.toUtf8();
}

} // namespace

int WriteDoc::nextDrawingId(const QTextDocument *story)
{
    if (m_drawingId == 0) {
        // The text's drawings, and every part of the file that might have one (the headers, the footers, the notes).
        m_drawingId = highestDrawingId(story);
        for (const KeptPart &part : std::as_const(m_wml.parts))
            if (part.contentType.contains(QLatin1String("xml"))) m_drawingId = std::max(m_drawingId, std::min(highestDrawingIdIn(part.data), 2000000000 - 2));
        for (const HeaderPart &hp : std::as_const(m_headerParts))
            if (hp.story) m_drawingId = std::max(m_drawingId, highestDrawingId(hp.story.get()));
        auto inBlocks = [&](const QHash<QString, QVector<Block>> &notes) {
            for (const QVector<Block> &blocks : notes)
                for (const Block &b : blocks) {
                    m_drawingId = std::max(m_drawingId, std::min(highestDrawingIdIn(b.raw), 2000000000 - 2));
                    for (const Inline &in : b.para.content) m_drawingId = std::max(m_drawingId, std::min(highestDrawingIdIn(in.raw), 2000000000 - 2));
                }
        };
        inBlocks(m_noteBlocks);
        inBlocks(m_endnoteBlocks);
    }
    return ++m_drawingId;
}

void WriteDoc::forgetDrawingIds() { m_drawingId = 0; }

QTextCharFormat charFormatAt(const QTextDocument *story, int position) { return formatAfter(story, position); }

bool isPictureAt(const QTextDocument *story, int position)
{
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom, false, true)) return false;
    return isPictureShape(readShapes(atom.raw));
}

namespace {

const QByteArray kDecorativeUri = "{C183D7F6-B498-43B3-948B-1728B52AA6E4}";

bool isDecorativeInner(const QByteArray &inner) { return inner.contains(kDecorativeUri) && inner.contains("decorative") && !inner.contains("val=\"0\"") && !inner.contains("val=\"false\""); }

} // namespace

namespace {

// What the children of a drawing's properties are read under: the declarations elements kept as written are given, and those the drawing declares itself.
QByteArray declarationsOf(const Model &m)
{
    QByteArray d = office::wml::keptElementDeclarations();
    for (const auto &a : m.declarations)
        if (!d.contains(a.first + "=")) d += " " + a.first + "=" + a.second;
    return d;
}

// The settings of the barcode a drawing is: its marker, when the pictures it names are the ones the marker was written with (not another picture put in their place).
QJsonObject verifiedBarcode(const WriteDoc &doc, const QByteArray &raw, const QByteArray &graphic)
{
    const office::BarcodeMarker marker = office::readBarcodeMarkerXml(raw, office::wml::keptElementDeclarations());
    if (marker.isEmpty()) return {};
    const QString text = QString::fromUtf8(graphic);
    static const QRegularExpression blip(QStringLiteral("<a:blip\\b[^>]*?\\br:embed=\"([^\"]+)\""));
    static const QRegularExpression svgBlip(QStringLiteral("<asvg:svgBlip\\b[^>]*?\\br:embed=\"([^\"]+)\""));
    const QRegularExpressionMatch png = blip.match(text), svg = svgBlip.match(text);
    const QByteArray svgBytes = svg.hasMatch() ? doc.relatedPartData(svg.captured(1)) : QByteArray();
    return office::barcodePicturesMatch(marker, png.hasMatch() ? doc.relatedPartData(png.captured(1)) : QByteArray(), svg.hasMatch() ? &svgBytes : nullptr) ? marker.settings : QJsonObject();
}

} // namespace

PictureInfo pictureAt(const WriteDoc &doc, const QTextDocument *story, int position)
{
    PictureInfo info;
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return info;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom, false, true)) return info;
    const QVector<Shape> shapes = readShapes(atom.raw);
    if (shapes.isEmpty()) return info;
    info.keptModel = atom.key == QLatin1String("model3d");
    const Shape &s = shapes.first();
    info.kind = kindOfShape(s);
    info.valid = true;
    info.floating = s.floating;
    info.wrap = wrapOfShape(s);
    info.wrapSide = s.side == Shape::SideLeft ? PictureWrapSide::Left : s.side == Shape::SideRight ? PictureWrapSide::Right : s.side == Shape::SideLargest ? PictureWrapSide::Largest : PictureWrapSide::Both;
    info.distTop = s.gapTop;
    info.distBottom = s.gapBottom;
    info.distLeft = s.gapLeft;
    info.distRight = s.gapRight;
    info.wrapOutline = s.wrapOutline;
    info.width = s.width;
    info.height = s.height;
    info.alt = s.alt;
    info.placeIsOffset = s.hAlign == Shape::NoAlign && s.vAlign == Shape::NoAlign;
    info.left = s.left;
    info.top = s.top;
    {
        auto word = [](Shape::Align a, bool across) -> QString {
            switch (a) {
            case Shape::Start: return across ? QStringLiteral("left") : QStringLiteral("top");
            case Shape::Center: return QStringLiteral("center");
            case Shape::End: return across ? QStringLiteral("right") : QStringLiteral("bottom");
            case Shape::Inside: return QStringLiteral("inside");
            case Shape::Outside: return QStringLiteral("outside");
            default: return {};
            }
        };
        info.alignAcross = word(s.hAlign, true);
        info.alignDown = word(s.vAlign, false);
        info.alignedToPage = s.hRel == Shape::Page || s.vRel == Shape::Page;
    }
    Model m;
    info.editable = parseDrawing(atom.raw, &m);
    info.decorative = isDecorativeInner(m.docPrInner);
    info.barcode = verifiedBarcode(doc, atom.raw, m.graphic);
    if (info.kind == DrawnKind::Picture) {
        info.svg = info.barcode.isEmpty() && !graphicSvgOf(doc, m.graphic).isEmpty();
        info.cropLeft = s.cropL;
        info.filters = s.filters;
        info.cropTop = s.cropT;
        info.cropRight = s.cropR;
        info.cropBottom = s.cropB;
        info.lineColor = s.borderWeight > 0 ? s.borderColor : QString();
        info.lineWeight = s.borderWeight;
        info.cropShape = s.cropShape.isEmpty() ? QStringLiteral("rect") : s.cropShape;
        info.rotation = s.rotation;
        info.flipH = s.flipH;
        info.flipV = s.flipV;
        info.grayscale = m.graphic.contains("<a:grayscl");
        info.blackWhite = m.graphic.contains("<a:biLevel");
        static const QRegularExpression lum(QStringLiteral("<a:lum\\b([^>]*)/?>"));
        const QRegularExpressionMatch found = lum.match(QString::fromUtf8(m.graphic));
        if (found.hasMatch()) {
            auto share = [&](const char *name) {
                const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1=\"(-?[0-9]+)\"").arg(QLatin1String(name))).match(found.captured(1));
                return v.hasMatch() ? std::clamp(v.captured(1).toDouble() / 100000.0, -1.0, 1.0) : 0.0;
            };
            info.brightness = share("bright");
            info.contrast = share("contrast");
        }
        return info;
    }
    info.pictureFill = !s.fillEmbed.isEmpty();
    if (const ItemPtr look = wspItem(s, doc.theme())) {
        if (const auto *shape = look->type() == ItemType::Shape ? static_cast<const ShapeItem *>(look.get()) : nullptr) {
            info.preset = shape->shape;
            info.wordsUpright = shape->wordsUpright;
            if (shape->customPath.isEmpty()) {
                info.textRoomPreset = shape->shape;
                info.textRoomAdj = shape->adj;
            }
        }
        auto rgb = [](const ColorRef &c) { return c.rgbValue().isValid() ? c.rgbValue().name(QColor::HexRgb).mid(1).toUpper() : QString(); };
        if (!look->fill.isNone() && look->fill.type == Fill::Solid) {
            info.fillColor = rgb(look->fill.color);
            info.fillTransparency = look->fill.transparency;
        }
        if (look->fill.type == Fill::Gradient) {
            const Fill &g = look->fill;
            info.gradientFrom = rgb(g.stops.isEmpty() ? g.color : g.stops.first().color);
            info.gradientTo = rgb(g.stops.isEmpty() ? g.color2 : g.stops.last().color);
            info.gradientAngle = g.angle;
        }
        if (!look->stroke.isNone()) {
            info.lineColor = rgb(look->stroke.color);
            info.lineWeight = look->stroke.width;
            static const char *names[] = {"solid", "dot", "sysDot", "dash", "dashDot", "lgDash", "lgDashDot", "lgDashDotDot"};
            info.lineDash = QString::fromLatin1(names[std::clamp(int(look->stroke.dash), 0, 7)]);
            info.arrowStart = look->stroke.startArrow != Arrow::None;
            info.arrowEnd = look->stroke.endArrow != Arrow::None;
            info.lineTransparency = look->stroke.transparency;
            info.lineCap = look->stroke.cap;
            info.lineJoin = look->stroke.join;
            info.lineCompound = int(look->stroke.compound);
        }
        info.rotation = look->rotation;
        info.flipH = look->flipH;
        info.flipV = look->flipV;
    }
    return info;
}

bool isDrawnObjectAt(const QTextDocument *story, int position)
{
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom, false, true)) return false;
    return !readShapes(atom.raw).isEmpty();
}

PictureResult insertPicture(WriteDoc &doc, QTextCursor &c, const QByteArray &bytes, const QString &name, PictureWrap wrap, const QString &alt, const PictureWrapDefault *layout)
{
    Prepared p;
    if (const PictureResult r = prepare(bytes, &p); r != PictureResult::Ok) return r;
    return insertPrepared(doc, c, p, name, wrap, alt, layout);
}

PictureResult insertOnlinePicture(WriteDoc &doc, QTextCursor &c, const QByteArray &bytes, const QString &title, const QString &credit)
{
    const WriteDoc::StepGroup group(doc);
    const PictureResult result = insertPicture(doc, c, bytes, title, PictureWrap::Inline, title);
    if (result != PictureResult::Ok || credit.trimmed().isEmpty()) return result;
    insertParagraph(doc, c);
    const int from = c.position();
    insertText(doc, c, credit);
    QTextCursor words(doc.story());
    words.setPosition(from);
    words.setPosition(c.position(), QTextCursor::KeepAnchor);
    toggleItalic(doc, words);
    setFontSize(doc, words, 9);
    return result;
}

PictureResult insertPictureImage(WriteDoc &doc, QTextCursor &c, const QImage &image, PictureWrap wrap, const PictureWrapDefault *layout)
{
    Prepared p;
    if (const PictureResult r = encodeImage(image, &p); r != PictureResult::Ok) return r;
    return insertPrepared(doc, c, p, QString(), wrap, QString(), layout);
}

PictureResult prepareImage(const QImage &image, PreparedImage *out)
{
    auto p = std::make_shared<Prepared>();
    if (const PictureResult r = encodeImage(image, p.get()); r != PictureResult::Ok) return r;
    out->data = std::move(p);
    return PictureResult::Ok;
}

PictureResult insertPreparedImage(WriteDoc &doc, QTextCursor &c, const PreparedImage &image, PictureWrap wrap, const PictureWrapDefault *layout)
{
    if (!image.data) return PictureResult::Unreadable;
    return insertPrepared(doc, c, *static_cast<const Prepared *>(image.data.get()), QString(), wrap, QString(), layout);
}

namespace {

// The two pictures of a barcode, as the other programs show it (a PNG, with the SVG linked beside it), added to the document's media: false when the document can't hold them.
struct BarcodeMedia {
    QString png, svg;
    QSizeF size;
    QString alt;
    QByteArray marker;        // the marker's extension (office/barcodemarker.h), with the fingerprints of the two pictures
};

bool addBarcodeMedia(WriteDoc &doc, const QJsonObject &settings, BarcodeMedia *out)
{
    const ItemPtr code = barcodeFromSettings(settings, QPointF());
    if (!code || code->type() != ItemType::Group) return false;
    const auto &group = static_cast<const GroupItem &>(*code);
    const QByteArray svg = barcodeSvg(group), png = barcodePng(group);
    if (svg.isEmpty() || png.isEmpty()) return false;
    bool pngAdded = false, svgAdded = false;
    out->png = doc.addMedia(png, QStringLiteral("png"), QStringLiteral("image/png"), &pngAdded);
    out->svg = doc.addMedia(svg, QStringLiteral("svg"), QStringLiteral("image/svg+xml"), &svgAdded);
    // (The pictures of a document come to no more than the total.)
    if (doc.mediaBytes() > doc.mediaLimit) {
        if (pngAdded) doc.removeMedia(out->png);
        if (svgAdded) doc.removeMedia(out->svg);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The pictures in this document are as large together as JeffWrite puts in one, so this one is not added.");
        return false;
    }
    out->size = QSizeF(std::clamp(group.bounds().width(), kLeastPictureSize, kMostPictureSize), std::clamp(group.bounds().height(), kLeastPictureSize, kMostPictureSize));
    out->alt = group.altText;
    out->marker = office::barcodeMarkerExtXml(settings, office::barcodeHash(png), office::barcodeHash(svg));
    return true;
}

} // namespace

static PictureResult placeBarcode(WriteDoc &doc, QTextCursor &c, const QJsonObject &settings, bool floating)
{
    if (c.document() != doc.story()) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put in a header, a footer, or a note yet.");
        return PictureResult::Refused;
    }
    BarcodeMedia media;
    if (!addBarcodeMedia(doc, settings, &media)) return doc.pictureNotice.isEmpty() ? PictureResult::Unreadable : PictureResult::TooLarge;
    const QSizeF size = fitted(doc, c.selectionStart(), media.size);
    Model m;
    m.floating = floating;
    m.wrap = floating ? PictureWrap::Square : PictureWrap::Inline;
    m.wrapRawOf = m.wrap;
    m.cx = emuOf(size.width());
    m.cy = emuOf(size.height());
    const int id = doc.nextDrawingId(doc.story());
    const QByteArray pictureName = attribute(QStringLiteral("Barcode %1").arg(id), 255);
    m.docPr = {{"id", quote(QByteArray::number(id))}, {"name", quote(pictureName)}, {"descr", quote(attribute(media.alt, kMostAltTextLength))}};
    m.docPrInner = office::withBarcodeMarker(QByteArray(), media.marker, office::wml::keptElementDeclarations());
    if (floating) m.distL = m.distR = 114300;
    m.graphic = pictureGraphic(media.png, m.cx, m.cy, pictureName, id, media.svg);
    Inline atom;
    atom.kind = Inline::RunAtom;
    atom.tag = QStringLiteral("drawing");
    atom.raw = drawingXml(m);
    if (!insertDrawing(doc, c, atom)) {
        doc.removeMedia(media.png);
        doc.removeMedia(media.svg);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put here, or this document holds as many pictures and drawn objects as JeffWrite can show.");
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

PictureResult insertBarcode(WriteDoc &doc, QTextCursor &c, const QJsonObject &settings) { return placeBarcode(doc, c, settings, true); }

PictureResult insertBarcodeInline(WriteDoc &doc, QTextCursor &c, const QJsonObject &settings) { return placeBarcode(doc, c, settings, false); }

bool changeBarcode(WriteDoc &doc, int position, const QJsonObject &settings)
{
    if (settings.isEmpty() || office::barcodeSettingsFromText(office::barcodeSettingsText(settings)).isEmpty()) return false;
    return changePicture(doc, position, [&](Model &m) {
        if (verifiedBarcode(doc, drawingXml(m), m.graphic).isEmpty()) return false;
        BarcodeMedia media;
        if (!addBarcodeMedia(doc, settings, &media)) return false;
        // The width stays; the height follows the new barcode's proportions.
        const qint64 cx = m.cx, cy = std::max<qint64>(1, qint64(std::llround(double(cx) * media.size.height() / media.size.width())));
        double w = double(cx) / kEmuPerPoint, h = double(cy) / kEmuPerPoint;
        clampKeepingRatio(&w, &h);
        m.cx = emuOf(w);
        m.cy = emuOf(h);
        // (Our extension is replaced inside the extension list the properties have, beside any others, which are kept; there is only one list.)
        m.docPrInner = office::withBarcodeMarker(m.docPrInner, media.marker, declarationsOf(m));
        setAttribute(&m.docPr, "descr", quote(attribute(media.alt, kMostAltTextLength)));
        const int id = attributeValue(m.docPr, "id").toInt();
        const QByteArray name = attributeValue(m.docPr, "name");
        // (The old pictures are let go of when nothing names them any more.)
        static const QRegularExpression embedded(QStringLiteral("r:embed=\"([^\"]+)\""));
        for (auto it = embedded.globalMatch(QString::fromUtf8(m.graphic)); it.hasNext();) doc.letGoOfMediaIfUnused(it.next().captured(1));
        m.graphic = pictureGraphic(media.png, m.cx, m.cy, name, id, media.svg);
        return true;
    }, true);
}

// How much of the size (in points) a picture of the story the picture commands act on is given: all of it in the text; in a header or footer, what keeps it no wider than its page and no taller
// than the share of it that fitted() gives a new picture there.
static double sidePictureScale(const WriteDoc &doc, double width, double height)
{
    const QTextDocument *story = doc.pictureStory();
    if (story == doc.story() || !doc.isHeaderFooterStory(story)) return 1;
    int sectionIndex = 0;
    doc.headerFooterSlotOf(story, &sectionIndex, nullptr, nullptr);
    const flow::Section &sec = doc.flow().section(sectionIndex);
    return std::min({1.0, sec.pageSize().width() / width, (sec.pageSize().height() - sec.margins.top() - sec.margins.bottom()) * kHeaderPictureHeightShare / height});
}

// The vertical place of a floating object, with its top edge `raise` points higher (a negative number: lower). Empty when the place is a word (top, center, bottom) or is not an offset: it
// is then left as it is. (How high it may go is for the caller: it knows where the object is on its page.)
static QByteArray raisedPosV(const QByteArray &posV, double raise)
{
    static const QRegularExpression offset(QStringLiteral("(<(?:[A-Za-z0-9_.-]+:)?posOffset>\\s*)(-?[0-9]{1,12})(\\s*<)"));
    const QString text = QString::fromUtf8(posV);
    const auto o = offset.match(text);
    if (!o.hasMatch()) return QByteArray();
    const double now = o.captured(2).toDouble() / kEmuPerPoint;
    const double next = std::clamp(now - raise, -kMostPictureOffset, kMostPictureOffset);
    return text.left(o.capturedStart(2)).toUtf8() + QByteArray::number(qint64(std::llround(next * kEmuPerPoint))) + text.mid(o.capturedEnd(2)).toUtf8();
}

std::optional<double> pictureTopOnPage(WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || doc.pictureStory() != story || position < 0 || position >= story->characterCount() - 1) return std::nullopt;
    const int id = charFormatAt(story, position).intProperty(flow::fp::AnchorId);
    if (id <= 0) return std::nullopt;
    flow::Paginator &pager = doc.pager();
    const int page = pager.pageOfPosition(position);
    for (const int candidate : {page, page - 1, page + 1}) {
        if (candidate < 0) continue;
        pager.paginate(candidate);
        if (candidate >= pager.pagesKnown()) continue;
        const std::unique_ptr<flow::MaterializedPage> made = pager.materialize(candidate);
        if (!made || !made->doc || made->doc->pages.isEmpty()) continue;
        const QString prefix = QStringLiteral("flow-object-%1-%2-").arg(made->doc->pages[0]->id).arg(id);
        for (const auto &it : made->doc->pages[0]->items)
            if (it->id.startsWith(prefix)) return it->rect.top();
    }
    return std::nullopt;
}

bool setPictureBox(WriteDoc &doc, int position, double width, double height, const std::optional<QPointF> &pageTopLeft, bool keepGlue, double raiseTop)
{
    if (!std::isfinite(width) || !std::isfinite(height)) return false;
    if (pageTopLeft && (!std::isfinite(pageTopLeft->x()) || !std::isfinite(pageTopLeft->y()))) return false;
    const bool keepSize = width <= 0 || height <= 0;
    // (A picture in a header or footer is no wider than its page and no taller than the share Insert Picture gives it, as fitted() does at insert.)
    if (!keepSize) {
        const double scale = sidePictureScale(doc, width, height);
        width *= scale;
        height *= scale;
    }
    return changePicture(doc, position, [&](Model &m) {
        bool changed = false;
        const qint64 cx = keepSize ? m.cx : emuOf(std::clamp(width, kLeastPictureSize, kMostPictureSize)), cy = keepSize ? m.cy : emuOf(std::clamp(height, kLeastPictureSize, kMostPictureSize));
        if (m.cx != cx || m.cy != cy) {
            // (An icon's lines keep their share of its size.)
            if (isIconModel(m) && m.cx > 0 && m.cy > 0) m.graphic = graphicWithScaledLine(m.graphic, std::sqrt(double(cx) * double(cy) / (double(m.cx) * double(m.cy))));
            m.graphic = graphicWithSize(m.graphic, cx, cy);
            m.cx = cx;
            m.cy = cy;
            changed = true;
        }
        if (pageTopLeft) {
            const qint64 x = qint64(std::llround(std::clamp(pageTopLeft->x(), -kMostPictureOffset, kMostPictureOffset) * kEmuPerPoint));
            const qint64 y = qint64(std::llround(std::clamp(pageTopLeft->y(), -kMostPictureOffset, kMostPictureOffset) * kEmuPerPoint));
            const QByteArray posH = "<wp:positionH relativeFrom=\"page\"><wp:posOffset>" + QByteArray::number(x) + "</wp:posOffset></wp:positionH>";
            const QByteArray posV = "<wp:positionV relativeFrom=\"page\"><wp:posOffset>" + QByteArray::number(y) + "</wp:posOffset></wp:positionV>";
            if (!m.floating) {
                m.floating = true;
                m.distL = m.distR = 114300;
                m.distT = m.distB = 0;
                m.wrap = PictureWrap::Square;
            }
            if (m.posH != posH || m.posV != posV) changed = true;
            m.posH = posH;
            m.posV = posV;
        }
        if (raiseTop != 0 && m.floating && !pageTopLeft) {
            const QByteArray raised = raisedPosV(m.posV, raiseTop);
            if (!raised.isEmpty() && raised != m.posV) {
                m.posV = raised;
                changed = true;
            }
        }
        // (A connector moved or sized by hand lets go of the shapes it was joined to.)
        if (changed && !keepGlue) m.graphic = withoutGlue(m.graphic);
        return changed;
    }, true);
}

bool setPictureSize(WriteDoc &doc, int position, double width, double height) { return setPictureBox(doc, position, width, height, std::nullopt); }

namespace {
QByteArray rewrittenWrap(Model &m, const PictureWrapSide *side, const QPolygonF *outline, bool automatic = false);
}
static QPolygonF seededOutlineOf(const WriteDoc &doc, const Model &m);

bool setPictureWrap(WriteDoc &doc, int position, PictureWrap wrap)
{
    return changePicture(doc, position, [&](Model &m) {
        if (m.wrap == wrap) return false;
        if (wrap == PictureWrap::Inline) {
            m.floating = false;
            m.distL = m.distR = m.distT = m.distB = 0;
        } else {
            if (!m.floating) {
                m.floating = true;
                m.distL = m.distR = 114300;
                m.distT = m.distB = 0;
            }
            m.relativeHeight = wrap == PictureWrap::BehindText ? 251658239 : 251658240;
        }
        m.wrap = wrap;
        // (A tight wrap starts from the outline of what is shown, unless the picture has an outline of its own.)
        if (wrap == PictureWrap::Tight && readWrapPolygonXml(m.wrapRaw).isEmpty()) {
            const QPolygonF seed = seededOutlineOf(doc, m);
            if (!seed.isEmpty()) {
                m.wrapRaw = rewrittenWrap(m, nullptr, &seed, true);
                m.wrapRawOf = m.wrap;
            }
        }
        return true;
    }, true);
}

namespace {

const QRegularExpression &wrapStartTag()
{
    static const QRegularExpression start(QStringLiteral("^<(?:wp:)?(wrap[A-Za-z]+)\\b([^>]*?)/?>"));
    return start;
}

// The wrap element as it is kept: the kind of wrap the model has (a through wrap stays through), the side the text goes on, and for a tight wrap its outline (the model's own
// where `outline` is null, the frame's if it has none). The element's own distances go to the model first (they come before the anchor's when read), so that the anchor's are the ones.
QByteArray rewrittenWrap(Model &m, const PictureWrapSide *side, const QPolygonF *outline, bool automatic)
{
    QString tag, attrs;
    if (const QRegularExpressionMatch found = wrapStartTag().match(QString::fromUtf8(m.wrapRaw)); found.hasMatch()) {
        if (m.wrapRawOf == m.wrap) tag = found.captured(1);
        attrs = found.captured(2);
        const struct { const char *name; qint64 *to; } dists[] = {{"distT", &m.distT}, {"distB", &m.distB}, {"distL", &m.distL}, {"distR", &m.distR}};
        for (const auto &d : dists) {
            const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1=\"(-?[0-9]+)\"").arg(QLatin1String(d.name))).match(attrs);
            if (v.hasMatch()) *d.to = std::clamp<qint64>(v.captured(1).toLongLong(), 0, qint64(kMostWrapDistance * kEmuPerPoint));
        }
    }
    const QRegularExpressionMatch text = QRegularExpression(QStringLiteral("\\bwrapText=\"([A-Za-z]+)\"")).match(attrs);
    QString sideText = text.hasMatch() ? text.captured(1) : QStringLiteral("bothSides");
    if (side) sideText = *side == PictureWrapSide::Left ? QStringLiteral("left") : *side == PictureWrapSide::Right ? QStringLiteral("right") : *side == PictureWrapSide::Largest ? QStringLiteral("largest") : QStringLiteral("bothSides");
    if (m.wrap == PictureWrap::TopAndBottom) return "<wp:wrapTopAndBottom/>";
    if (m.wrap == PictureWrap::Square) return "<wp:wrapSquare wrapText=\"" + sideText.toLatin1() + "\"/>";
    if (m.wrap != PictureWrap::Tight) return wrapElement(m.wrap);
    QPolygonF shape = outline ? *outline : office::wml::readWrapPolygonXml(m.wrapRaw);
    if (shape.isEmpty()) shape = QPolygonF(QRectF(0, 0, 1, 1));
    if (tag.isEmpty()) tag = QStringLiteral("wrapTight");
    return "<wp:" + tag.toLatin1() + " wrapText=\"" + sideText.toLatin1() + "\">" + office::wml::wrapPolygonXml(shape, (outline != nullptr && !automatic) || tag == QLatin1String("wrapThrough")) + "</wp:" + tag.toLatin1() + ">";
}

// A wrap that has a side and room round it: a floating picture that the text goes round.
bool goesRound(const Model &m) { return m.floating && (m.wrap == PictureWrap::Square || m.wrap == PictureWrap::Tight || m.wrap == PictureWrap::TopAndBottom); }

}

bool setPictureWrapSide(WriteDoc &doc, int position, PictureWrapSide side)
{
    return changePicture(doc, position, [&](Model &m) {
        if (!goesRound(m) || m.wrap == PictureWrap::TopAndBottom) return false;
        const QRegularExpressionMatch text = QRegularExpression(QStringLiteral("\\bwrapText=\"([A-Za-z]+)\"")).match(QString::fromUtf8(m.wrapRawOf == m.wrap ? m.wrapRaw : wrapElement(m.wrap)));
        const QString now = text.hasMatch() ? text.captured(1) : QStringLiteral("bothSides");
        const QString wanted = side == PictureWrapSide::Left ? QStringLiteral("left") : side == PictureWrapSide::Right ? QStringLiteral("right") : side == PictureWrapSide::Largest ? QStringLiteral("largest") : QStringLiteral("bothSides");
        if (now == wanted) return false;
        m.wrapRaw = rewrittenWrap(m, &side, nullptr);
        m.wrapRawOf = m.wrap;
        return true;
    }, true);
}

bool setPictureWrapDistances(WriteDoc &doc, int position, double top, double bottom, double left, double right)
{
    for (double v : {top, bottom, left, right})
        if (!std::isfinite(v) || v < 0 || v > kMostWrapDistance) return false;
    return changePicture(doc, position, [&](Model &m) {
        if (!goesRound(m)) return false;
        const qint64 t = qint64(std::llround(top * kEmuPerPoint)), b = qint64(std::llround(bottom * kEmuPerPoint)), l = qint64(std::llround(left * kEmuPerPoint)), r = qint64(std::llround(right * kEmuPerPoint));
        const Model was = m;
        m.wrapRaw = rewrittenWrap(m, nullptr, nullptr);
        m.wrapRawOf = m.wrap;
        m.distT = t;
        m.distB = b;
        m.distL = l;
        m.distR = r;
        // (A wrap element that had distances of its own has them moved to the anchor: a change though the numbers are the same.)
        const QRegularExpression own(QStringLiteral("\\bdist[TBLR]=\""));
        return m.distT != was.distT || m.distB != was.distB || m.distL != was.distL || m.distR != was.distR || own.match(QString::fromUtf8(was.wrapRaw)).hasMatch();
    }, true);
}

bool setPictureWrapOutline(WriteDoc &doc, int position, const QPolygonF &outline)
{
    const QPolygonF kept = jp::boundedWrapOutline(QVector<QPointF>(outline.begin(), outline.end()));
    if (!outline.isEmpty() && kept.isEmpty()) return false;
    return changePicture(doc, position, [&](Model &m) {
        if (!m.floating || (m.wrap != PictureWrap::Square && m.wrap != PictureWrap::Tight)) return false;
        const PictureWrap was = m.wrap;
        const QPolygonF before = was == PictureWrap::Tight ? office::wml::readWrapPolygonXml(m.wrapRaw) : QPolygonF();
        if (kept == before && was == PictureWrap::Tight) return false;
        m.wrap = PictureWrap::Tight;
        m.wrapRaw = rewrittenWrap(m, nullptr, &kept);
        m.wrapRawOf = m.wrap;
        return true;
    }, true);
}

namespace {
constexpr char kWrapDefaultKey[] = "pictures/wrapDefault";
const char *const kWrapNames[] = {"inline", "square", "tight", "topBottom", "behind", "front"};
const char *const kSideNames[] = {"both", "left", "right", "largest"};
}

PictureWrapDefault pictureWrapDefault()
{
    PictureWrapDefault out;
    const QStringList parts = Settings::get().value(QLatin1String(kWrapDefaultKey)).toString().split(QLatin1Char(';'));
    if (parts.size() != 6) return out;
    int wrap = -1, side = -1;
    for (int i = 0; i < 6; ++i)
        if (parts[0] == QLatin1String(kWrapNames[i])) wrap = i;
    for (int i = 0; i < 4; ++i)
        if (parts[1] == QLatin1String(kSideNames[i])) side = i;
    double room[4];
    for (int i = 0; i < 4; ++i) {
        bool ok = false;
        room[i] = parts[2 + i].toDouble(&ok);
        if (!ok || !std::isfinite(room[i])) return out;
    }
    if (wrap < 0 || side < 0) return out;
    out.wrap = PictureWrap(wrap);
    out.side = PictureWrapSide(side);
    out.top = std::clamp(room[0], 0.0, kMostWrapDistance);
    out.bottom = std::clamp(room[1], 0.0, kMostWrapDistance);
    out.left = std::clamp(room[2], 0.0, kMostWrapDistance);
    out.right = std::clamp(room[3], 0.0, kMostWrapDistance);
    return out;
}

void setPictureWrapDefault(const PictureWrapDefault &layout)
{
    Settings::get().setValue(QLatin1String(kWrapDefaultKey), QStringLiteral("%1;%2;%3;%4;%5;%6").arg(QLatin1String(kWrapNames[int(layout.wrap)]), QLatin1String(kSideNames[int(layout.side)])).arg(layout.top).arg(layout.bottom).arg(layout.left).arg(layout.right));
}

PictureWrapDefault pictureWrapDefaultOf(const PictureInfo &info)
{
    PictureWrapDefault out;
    out.wrap = info.floating ? info.wrap : PictureWrap::Inline;
    out.side = info.wrapSide;
    out.top = info.distTop;
    out.bottom = info.distBottom;
    out.left = info.distLeft;
    out.right = info.distRight;
    return out;
}

namespace {
bool isCornerOutline(const QPolygonF &outline)
{
    bool corners = outline.size() == 4;
    for (const QPointF &p : outline) corners = corners && (p.x() == 0 || p.x() == 1) && (p.y() == 0 || p.y() == 1);
    return corners;
}
}

QPolygonF startingWrapOutline(const WriteDoc &doc, int position, const PictureInfo &info)
{
    if (info.wrapOutline.size() >= 3 && !isCornerOutline(info.wrapOutline)) return info.wrapOutline;
    Inline atom;
    Model m;
    if (const QTextDocument *story = doc.story(); story && position >= 0 && position + 1 <= story->characterCount() - 1 && drawingAtomOf(formatAfter(story, position), &atom) && parseDrawing(atom.raw, &m)) {
        const QPolygonF seed = seededOutlineOf(doc, m);
        if (!seed.isEmpty()) return seed;
    }
    return startingWrapOutline(info);
}

QPolygonF startingWrapOutline(const PictureInfo &info)
{
    // (An outline that is the frame's four corners is where a file starts, not an edit: it gets the middles of the sides too.)
    bool corners = info.wrapOutline.size() == 4;
    for (const QPointF &p : info.wrapOutline) corners = corners && (p.x() == 0 || p.x() == 1) && (p.y() == 0 || p.y() == 1);
    if (info.wrapOutline.size() >= 3 && !corners) return info.wrapOutline;
    QPolygonF out;
    out << QPointF(0, 0) << QPointF(0.5, 0) << QPointF(1, 0) << QPointF(1, 0.5) << QPointF(1, 1) << QPointF(0.5, 1) << QPointF(0, 1) << QPointF(0, 0.5);
    return out;
}

namespace {

// A floating picture's place in the layers of the page: where it is, its height (w:relativeHeight), and whether it is in the layer behind the text.
struct Layer {
    int position = 0;
    qint64 z = 0;
    bool behind = false;
};

// Every drawing of the story that is one plain drawing, read once each: where it is, its layer and height, its name, and whether it is hidden. Only characters that are drawings are looked at.
struct Drawn {
    int position = 0;
    qint64 z = 0;
    bool behind = false, floating = false, hidden = false;
    QString name;
};

// The text an XML attribute value holds (its five entities read).
QString attributeText(const QByteArray &value)
{
    QString s = QString::fromUtf8(value);
    s.replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&apos;"), QLatin1String("'"));
    s.replace(QLatin1String("&amp;"), QLatin1String("&"));
    return s;
}

bool isTrueFlag(const QByteArray &v) { return v == "1" || v == "true"; }

QVector<Drawn> scanDrawings(WriteDoc &doc, bool floatingOnly, bool withNames)
{
    QVector<Drawn> out;
    ++g_drawingScans;
    QTextDocument *story = doc.story();
    const int end = story->characterCount() - 1;
    for (int p = 0; p < end; ++p) {
        if (story->characterAt(p) != QChar::ObjectReplacementCharacter) continue;
        Inline atom;
        Model m;
        ++g_drawingsParsed;
        if (!drawingAtomOf(formatAfter(story, p), &atom, false, true) || !parseDrawing(atom.raw, &m) || (floatingOnly && !m.floating)) continue;
        Drawn d;
        d.position = p;
        d.z = m.relativeHeight;
        d.behind = m.floating && m.wrap == PictureWrap::BehindText;
        d.floating = m.floating;
        d.hidden = isTrueFlag(attributeValue(m.docPr, "hidden"));
        if (withNames) d.name = attributeText(attributeValue(m.docPr, "name"));
        out.push_back(d);
    }
    return out;
}

// The floating drawn objects of the story (pictures, shapes, text boxes, and the rest), the ones behind the text first, each layer from the lowest to the highest (those of the same height by their place in the text).
QVector<Layer> floatingLayers(WriteDoc &doc)
{
    QVector<Layer> out;
    for (const Drawn &d : scanDrawings(doc, true, false)) out.push_back({d.position, d.z, d.behind});
    std::stable_sort(out.begin(), out.end(), [](const Layer &a, const Layer &b) { return a.behind != b.behind ? a.behind : a.z < b.z; });
    return out;
}

// What an order command changes: the new height of each picture that moves, and whether the one asked for ends up behind the text.
struct OrderPlan {
    bool any = false;
    bool toBehind = false;
    QVector<std::pair<int, qint64>> heights;   // position, new height
};

// Where `mine` goes in the layer it is put into (`target`, from the lowest), and what heights that takes.
OrderPlan planInsertion(QVector<Layer> &behind, QVector<Layer> &front, Layer mine, bool toBehind, int target)
{
    OrderPlan none;
    constexpr qint64 kMostHeight = 4294967295LL;
    QVector<Layer> &into = toBehind ? behind : front;
    target = std::clamp(target, 0, int(into.size()));
    mine.behind = toBehind;
    into.insert(target, mine);
    // Heights rise along the layer from the picture put in on: its own stays if it fits between its new neighbors, else it is the one above the lower; each one above it that is not
    // higher than the one before is raised to the next height. Only a picture whose height changes is written again.
    const qint64 prevZ = target > 0 ? into[target - 1].z : -1;
    const qint64 nextZ = target + 1 < into.size() ? into[target + 1].z : kMostHeight + 1;
    qint64 z = mine.z;
    if (!(z > prevZ && z < nextZ)) z = prevZ >= 0 ? prevZ + 1 : std::max<qint64>(0, nextZ - 1);
    QVector<std::pair<int, qint64>> heights;   // position, new height
    heights.push_back({mine.position, z});
    for (int i = target + 1; i < into.size(); ++i) {
        const qint64 raised = std::max(into[i].z, z + 1);
        if (raised > kMostHeight) return none;
        if (raised != into[i].z) heights.push_back({into[i].position, raised});
        z = raised;
    }
    OrderPlan plan;
    plan.any = true;
    plan.toBehind = toBehind;
    plan.heights = heights;
    return plan;
}

OrderPlan planPictureOrder(WriteDoc &doc, int position, PictureOrder order)
{
    OrderPlan none;
    constexpr qint64 kMostHeight = 4294967295LL;
    const QVector<Layer> all = floatingLayers(doc);
    QVector<Layer> behind, front;
    Layer mine;
    bool found = false;
    for (const Layer &l : all) {
        if (l.position == position) {
            mine = l;
            found = true;
        } else {
            (l.behind ? behind : front).push_back(l);
        }
    }
    if (!found) return none;
    // Where it stands in its own layer now (among the others of it).
    QVector<Layer> &own = mine.behind ? behind : front;
    int index = 0;
    while (index < own.size() && (own[index].z < mine.z || (own[index].z == mine.z && own[index].position < mine.position))) ++index;
    bool toBehind = mine.behind;
    int target = index;
    switch (order) {
    case PictureOrder::BringToFront:
        if (!mine.behind && index == front.size()) return none;
        toBehind = false;
        target = front.size();
        break;
    case PictureOrder::SendToBack:
        if (index == 0) return none;
        target = 0;
        break;
    case PictureOrder::BringForward:
        if (index < own.size()) {
            target = index + 1;
        } else if (mine.behind) {
            toBehind = false;
            target = 0;
        } else {
            return none;
        }
        break;
    case PictureOrder::SendBackward:
        if (index > 0) {
            target = index - 1;
        } else if (!mine.behind) {
            toBehind = true;
            target = behind.size();
        } else {
            return none;
        }
        break;
    }
    return planInsertion(behind, front, mine, toBehind, target);
}

} // namespace

bool canOrderPicture(WriteDoc &doc, int position, PictureOrder order) { return planPictureOrder(doc, position, order).any; }

namespace {

// Writes an order plan: the new heights, and the layer of the object that moved.
bool applyOrderPlan(WriteDoc &doc, int position, const OrderPlan &plan)
{
    if (!plan.any) return false;
    const WriteDoc::StepGroup group(doc);
    bool changed = false;
    for (const auto &h : plan.heights) {
        const bool isMine = h.first == position;
        changed |= changePicture(doc, h.first, [&](Model &m) {
            const PictureWrap was = m.wrap;
            if (isMine && plan.toBehind != (m.wrap == PictureWrap::BehindText)) m.wrap = plan.toBehind ? PictureWrap::BehindText : PictureWrap::InFrontOfText;
            if (m.relativeHeight == h.second && m.wrap == was) return false;
            m.relativeHeight = h.second;
            return true;
        }, true);
    }
    return changed;
}

} // namespace

bool setPictureOrder(WriteDoc &doc, int position, PictureOrder order) { return applyOrderPlan(doc, position, planPictureOrder(doc, position, order)); }

bool setPictureAltText(WriteDoc &doc, int position, const QString &alt)
{
    const QByteArray text = attribute(alt, kMostAltTextLength);
    return changePicture(doc, position, [&](Model &m) {
        if (attributeValue(m.docPr, "descr") == text) return false;
        if (text.isEmpty()) removeAttribute(&m.docPr, "descr");
        else setAttribute(&m.docPr, "descr", quote(text));
        return true;
    }, true);
}


QVector<FloatingObject> floatingObjects(WriteDoc &doc)
{
    QVector<Drawn> all = scanDrawings(doc, false, true);
    // The floating ones in order, the one in front first (the layer behind the text sorts first, then each layer by height, so the list is that turned about); then those in line with the text, as they stand.
    std::stable_sort(all.begin(), all.end(), [](const Drawn &a, const Drawn &b) {
        if (a.floating != b.floating) return a.floating;
        if (!a.floating) return false;
        return a.behind != b.behind ? a.behind : a.z < b.z;
    });
    QVector<FloatingObject> out;
    out.reserve(all.size());
    qsizetype floating = 0;
    while (floating < all.size() && all[floating].floating) ++floating;
    for (qsizetype i = floating; i-- > 0;) out.push_back({all[i].position, all[i].name, all[i].hidden, all[i].behind, true});
    for (qsizetype i = floating; i < all.size(); ++i) out.push_back({all[i].position, all[i].name, all[i].hidden, false, false});
    return out;
}

bool setObjectName(WriteDoc &doc, int position, const QString &name)
{
    const QByteArray text = attribute(name.trimmed(), 255);
    return changePicture(doc, position, [&](Model &m) {
        if (attributeValue(m.docPr, "name") == text) return false;
        setAttribute(&m.docPr, "name", quote(text));
        return true;
    }, true);
}

bool setObjectHidden(WriteDoc &doc, int position, bool hidden)
{
    return changePicture(doc, position, [&](Model &m) {
        if (isTrueFlag(attributeValue(m.docPr, "hidden")) == hidden) return false;
        if (hidden) setAttribute(&m.docPr, "hidden", quote("1"));
        else removeAttribute(&m.docPr, "hidden");
        return true;
    }, true);
}

bool setAllObjectsHidden(WriteDoc &doc, bool hidden)
{
    const QVector<FloatingObject> all = floatingObjects(doc);
    const WriteDoc::StepGroup group(doc);
    bool changed = false;
    for (const FloatingObject &o : all) changed |= setObjectHidden(doc, o.position, hidden);
    return changed;
}

bool moveFloatingObject(WriteDoc &doc, int position, int by)
{
    // The layers from the back of the page to the front; the list the pane shows is that turned about, so the object at index i of `all` is in row n - 1 - i.
    const QVector<Layer> all = floatingLayers(doc);
    const int n = int(all.size());
    int index = -1;
    for (int i = 0; i < n; ++i)
        if (all[i].position == position) index = i;
    if (index < 0 || by == 0) return false;
    const int row = n - 1 - index, to = std::clamp(row + by, 0, n - 1);
    if (to == row) return false;
    QVector<Layer> behind, front;
    for (int i = 0; i < n; ++i)
        if (i != index) (all[i].behind ? behind : front).push_back(all[i]);
    // Row `to` in the list without this object: the front layer has rows 0 up to its size, and an object put at the end of it is its lowest; any row past that is behind the text.
    const int inFront = int(front.size());
    const bool toBehind = to > inFront;
    const int target = toBehind ? int(behind.size()) - (to - inFront) : inFront - to;
    return applyOrderPlan(doc, position, planInsertion(behind, front, all[index], toBehind, target));
}

bool setPictureDecorative(WriteDoc &doc, int position, bool decorative)
{
    return changePicture(doc, position, [&](Model &m) {
        if (isDecorativeInner(m.docPrInner) == decorative) return false;
        // The mark is an extension of the picture's properties (the newer format's), the last child of wp:docPr.
        static const QByteArray open = "<a:ext uri=\"{C183D7F6-B498-43B3-948B-1728B52AA6E4}\">";
        if (!decorative) {
            const qsizetype from = m.docPrInner.indexOf(open);
            if (from < 0) return false;
            const qsizetype to = m.docPrInner.indexOf("</a:ext>", from);
            if (to < 0) return false;
            m.docPrInner.remove(from, to + 8 - from);
            // (an extension list with nothing left in it goes)
            static const QRegularExpression emptyList(QStringLiteral("<a:extLst(?: [^>]*)?>\\s*</a:extLst>"));
            m.docPrInner = QString::fromUtf8(m.docPrInner).remove(emptyList).toUtf8();
            return true;
        }
        const QByteArray ext = open + "<adec:decorative xmlns:adec=\"http://schemas.microsoft.com/office/drawing/2017/decorative\" val=\"1\"/></a:ext>";
        const qsizetype list = m.docPrInner.lastIndexOf("</a:extLst>");
        if (list >= 0) m.docPrInner.insert(list, ext);
        else m.docPrInner += "<a:extLst xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">" + ext + "</a:extLst>";
        // A picture that adds nothing has no description (a screen reader skips it).
        removeAttribute(&m.docPr, "descr");
        return true;
    }, true);
}

bool setPicturePlace(WriteDoc &doc, int position, double pageX, double pageY, bool keepGlue)
{
    return setPictureBox(doc, position, 0, 0, QPointF(pageX, pageY), keepGlue);
}

bool movePictureInText(WriteDoc &doc, int position, int to)
{
    QTextDocument *story = doc.story();
    if (!isPictureAt(story, position) || to < 0 || to > editableEnd(story) || (to >= position && to <= position + 1)) return false;
    if (isLocked(story->findBlock(position)) || isLocked(story->findBlock(to))) return false;
    const QTextCharFormat cf = formatAfter(story, position);
    QTextCursor edit(story);
    edit.beginEditBlock();
    edit.setPosition(position);
    edit.setPosition(position + 1, QTextCursor::KeepAnchor);
    edit.removeSelectedText();
    edit.setPosition(to > position ? to - 1 : to);
    edit.insertText(QString(QChar::ObjectReplacementCharacter), cf);
    edit.endEditBlock();
    return true;
}

// ---- Shapes and text boxes

namespace {

constexpr int kMostGroupMembers = 50;
constexpr double kMostBoxTextLength = 50000;
constexpr int kMostBoxParagraphs = 2000;

// The children of a drawing's shape properties (its spPr), in the order the standard gives them.
enum Slot { SlotXfrm, SlotGeometry, SlotFill, SlotLine, SlotEffects, SlotScene, SlotSolid3d, SlotExt, SlotOther };

int slotOf(const QByteArray &local)
{
    if (local == "xfrm") return SlotXfrm;
    if (local == "custGeom" || local == "prstGeom") return SlotGeometry;
    if (local == "noFill" || local == "solidFill" || local == "gradFill" || local == "blipFill" || local == "pattFill" || local == "grpFill") return SlotFill;
    if (local == "ln") return SlotLine;
    if (local == "effectLst" || local == "effectDag") return SlotEffects;
    if (local == "scene3d") return SlotScene;
    if (local == "sp3d") return SlotSolid3d;
    if (local == "extLst") return SlotExt;
    return SlotOther;
}

struct SpPr {
    qsizetype begin = -1, end = -1;   // in the graphic: from the start tag to just after the end tag
    QByteArray prefix;                // with its colon ("wps:", "pic:")
    QByteArray startTag;
    bool selfClosing = false;
    struct Child {
        int slot = SlotOther;
        QByteArray local, raw;
    };
    QVector<Child> children;
};

// The first spPr of a graphic (a shape's or a picture's), split into its children.
bool splitSpPr(const QByteArray &graphic, SpPr *out)
{
    for (qsizetype i = graphic.indexOf("spPr"); i >= 0; i = graphic.indexOf("spPr", i + 4)) {
        const qsizetype lt = graphic.lastIndexOf('<', i);
        if (lt < 0) return false;
        const QByteArray between = graphic.mid(lt + 1, i - lt - 1);
        if (!(between.isEmpty() || (between.endsWith(':') && between.size() < 12 && !between.contains(' ') && !between.contains('>') && !between.contains('<')))) continue;
        if (i + 4 >= graphic.size() || !(graphic[i + 4] == ' ' || graphic[i + 4] == '>' || graphic[i + 4] == '/')) continue;
        const qsizetype gt = graphic.indexOf('>', i);
        if (gt < 0) return false;
        SpPr sp;
        sp.begin = lt;
        sp.prefix = between;
        sp.startTag = graphic.mid(lt, gt + 1 - lt);
        sp.selfClosing = graphic[gt - 1] == '/';
        if (sp.selfClosing) {
            sp.end = gt + 1;
        } else {
            const QByteArray close = "</" + between + "spPr>";
            const qsizetype ce = graphic.indexOf(close, gt);
            if (ce < 0) return false;
            sp.end = ce + close.size();
            XmlTree t;
            if (!t.parse("<x " + declarations() + ">" + graphic.mid(gt + 1, ce - gt - 1) + "</x>", nullptr)) return false;
            for (int c = t.firstChild(t.root()); c >= 0; c = t.next(c)) {
                SpPr::Child child;
                child.local = t.localName(c);
                child.slot = slotOf(child.local);
                child.raw = t.raw(c);
                sp.children.push_back(child);
            }
        }
        *out = sp;
        return true;
    }
    return false;
}

QByteArray joinSpPr(const QByteArray &graphic, const SpPr &sp)
{
    QByteArray inner;
    for (const SpPr::Child &c : sp.children) inner += c.raw;
    if (inner.isEmpty() && sp.selfClosing) return graphic;
    const QByteArray start = sp.selfClosing ? sp.startTag.left(sp.startTag.size() - 2) + ">" : sp.startTag;
    return graphic.left(sp.begin) + start + inner + "</" + sp.prefix + "spPr>" + graphic.mid(sp.end);
}

// Puts `raw` in the place of the children of `slot` (nothing for an empty `raw`).
void setSlot(SpPr *sp, int slot, const QByteArray &local, const QByteArray &raw)
{
    for (qsizetype i = sp->children.size() - 1; i >= 0; --i)
        if (sp->children[i].slot == slot) sp->children.removeAt(i);
    if (raw.isEmpty()) return;
    qsizetype at = 0;
    while (at < sp->children.size() && sp->children[at].slot <= slot) ++at;
    sp->children.insert(at, {slot, local, raw});
}

// A child as written, without the declarations of prefixes that reading it made whole with (so that two that say the same are equal).
QByteArray childRaw(const SpPr &sp, int slot)
{
    static const QRegularExpression declared(QStringLiteral(" xmlns(:[A-Za-z0-9]+)?=\"[^\"]*\""));
    for (const SpPr::Child &c : sp.children)
        if (c.slot == slot) return QString::fromUtf8(c.raw).remove(declared).toUtf8();
    return {};
}

// A color as it is kept: six hex digits, upper case; empty for anything else.
QByteArray cleanRgb(const QString &rgb)
{
    static const QRegularExpression hex(QStringLiteral("^[0-9A-Fa-f]{6}$"));
    return hex.match(rgb).hasMatch() ? rgb.toUpper().toLatin1() : QByteArray();
}

QByteArray solidFill(const QByteArray &rgb) { return "<a:solidFill><a:srgbClr val=\"" + rgb + "\"/></a:solidFill>"; }

const QStringList &dashNames()
{
    static const QStringList names = {QStringLiteral("solid"), QStringLiteral("dot"), QStringLiteral("sysDot"), QStringLiteral("dash"), QStringLiteral("dashDot"), QStringLiteral("lgDash"),
                                      QStringLiteral("lgDashDot"), QStringLiteral("lgDashDotDot")};
    return names;
}

// The line of a shape as it is kept: a:ln with the weight in EMU, the fill, and the dash; what the old line had besides those (its joins, its arrowheads) stays.
QByteArray lineElement(const QByteArray &old, const QByteArray &rgb, double weight, const QString &dash)
{
    if (rgb.isEmpty() || weight <= 0) return "<a:ln><a:noFill/></a:ln>";
    Attributes attrs;
    QByteArray tail;
    if (!old.isEmpty()) {
        attrs = attributesOf(old.left(old.indexOf('>') + 1));
        XmlTree t;
        if (t.parse("<x " + declarations() + ">" + old + "</x>", nullptr)) {
            const int ln = t.firstChild(t.root());
            for (int c = ln >= 0 ? t.firstChild(ln) : -1; c >= 0; c = t.next(c)) {
                const QByteArray name = t.localName(c);
                if (name != "noFill" && name != "solidFill" && name != "gradFill" && name != "pattFill" && name != "prstDash" && name != "custDash") tail += t.raw(c);
            }
        }
    }
    setAttribute(&attrs, "w", quote(QByteArray::number(qint64(std::llround(std::clamp(weight, 0.25, 100.0) * kEmuPerPoint)))));
    QByteArray dashed;
    const QString d = dashNames().contains(dash) && dash != QLatin1String("solid") ? dash : QString();
    if (!d.isEmpty()) dashed = "<a:prstDash val=\"" + d.toLatin1() + "\"/>";
    return "<a:ln" + written(attrs) + ">" + solidFill(rgb) + dashed + tail + "</a:ln>";
}

QByteArray geometryElement(const QString &preset) { return "<a:prstGeom prst=\"" + attribute(preset, 64) + "\"><a:avLst/></a:prstGeom>"; }

bool changeSpPrOf(WriteDoc &doc, int position, bool shapesOnly, const std::function<bool(SpPr *, const Model &)> &edit)
{
    return changePicture(doc, position, [&](Model &m) {
        const bool shape = isShapeGraphic(m.graphic);
        if (shapesOnly && !shape) return false;
        SpPr sp;
        if (!splitSpPr(m.graphic, &sp)) return false;
        if (!edit(&sp, m)) return false;
        m.graphic = joinSpPr(m.graphic, sp);
        return true;
    });
}

// The room inside a new shape, and its words.
QByteArray boxParagraphs(const QVector<TextBoxDesign::Paragraph> &paragraphs)
{
    QByteArray out;
    auto one = [&](const TextBoxDesign::Paragraph &p) {
        QByteArray x = "<w:p><w:pPr><w:spacing w:after=\"0\"/>";
        if (p.align == QLatin1String("center")) x += "<w:jc w:val=\"center\"/>";
        else if (p.align == QLatin1String("right")) x += "<w:jc w:val=\"right\"/>";
        x += "</w:pPr>";
        if (!p.text.isEmpty()) {
            x += "<w:r><w:rPr>";
            if (p.bold) x += "<w:b/>";
            if (p.italic) x += "<w:i/>";
            if (const QByteArray rgb = cleanRgb(p.color); !rgb.isEmpty()) x += "<w:color w:val=\"" + rgb + "\"/>";
            x += "<w:sz w:val=\"" + QByteArray::number(int(std::lround(std::clamp(p.size, 1.0, 400.0) * 2))) + "\"/></w:rPr><w:t xml:space=\"preserve\">" + attribute(p.text, 2000) + "</w:t></w:r>";
        }
        return x + "</w:p>";
    };
    for (const auto &p : paragraphs) out += one(p);
    if (out.isEmpty()) out = one({});
    return out;
}

QByteArray shapeGraphic(const QString &preset, qint64 cx, qint64 cy, const ShapeLook &look, const QByteArray &lineEnds, const TextBoxDesign *box)
{
    auto n = [](qint64 v) { return QByteArray::number(v); };
    QByteArray g = "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp>";
    g += box ? "<wps:cNvSpPr txBox=\"1\"/>" : "<wps:cNvSpPr/>";
    g += "<wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(cx) + "\" cy=\"" + n(cy) + "\"/></a:xfrm>" + geometryElement(preset);
    const QByteArray fill = cleanRgb(look.fill), line = cleanRgb(look.line);
    g += fill.isEmpty() ? QByteArray("<a:noFill/>") : solidFill(fill);
    QByteArray ln = lineElement({}, line, look.weight, look.dash);
    if (!lineEnds.isEmpty() && ln.endsWith("</a:ln>")) ln = ln.left(ln.size() - 7) + lineEnds + "</a:ln>";
    g += ln + "</wps:spPr>";
    if (box) g += "<wps:txbx><w:txbxContent>" + boxParagraphs(box->paragraphs) + "</w:txbxContent></wps:txbx>";
    if (box) {
        auto emuIn = [&](double v) { return n(emuOf(std::clamp(v, 0.0, 500.0))); };
        g += "<wps:bodyPr rot=\"0\" vert=\"" + QByteArray(box->vertical ? "vert" : "horz") + "\" wrap=\"square\" lIns=\"" + emuIn(box->insets.left()) + "\" tIns=\"" + emuIn(box->insets.top()) + "\" rIns=\"" +
             emuIn(box->insets.right()) + "\" bIns=\"" + emuIn(box->insets.bottom()) + "\" anchor=\"" + (box->anchor == QLatin1String("ctr") || box->anchor == QLatin1String("b") ? box->anchor.toLatin1() : QByteArray("t")) +
             "\" anchorCtr=\"0\"><a:noAutofit/></wps:bodyPr>";
    } else {
        g += "<wps:bodyPr rot=\"0\" vert=\"horz\" wrap=\"square\" anchor=\"ctr\" anchorCtr=\"0\"><a:noAutofit/></wps:bodyPr>";
    }
    return g + "</wps:wsp></a:graphicData></a:graphic>";
}

// A shape or text box at the cursor from its graphic.
PictureResult insertShapeGraphic(WriteDoc &doc, QTextCursor &c, const QByteArray &graphic, double width, double height, PictureWrap wrap, const QString &namePrefix, bool newerText = false, bool allowSide = false)
{
    // (A header or footer takes a shape in line with its words, as it takes a picture; a note takes none yet.)
    const bool inSide = allowSide && c.document() != doc.story() && doc.isHeaderFooterStory(c.document());
    if (c.document() != doc.story() && !inSide) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put in a header, a footer, or a note yet.");
        return PictureResult::Refused;
    }
    Model m;
    m.floating = !inSide;
    m.wrap = inSide ? PictureWrap::Inline : wrap == PictureWrap::Inline ? PictureWrap::Square : wrap;
    m.wrapRawOf = m.wrap;
    m.cx = emuOf(width);
    m.cy = emuOf(height);
    const int id = doc.nextDrawingId(doc.story());
    m.docPr = {{"id", quote(QByteArray::number(id))}, {"name", quote(attribute(namePrefix + QStringLiteral(" %1").arg(id), 255))}};
    if (!inSide) m.distL = m.distR = 114300;
    if (m.wrap == PictureWrap::BehindText) m.relativeHeight = 251658240 - 1;
    m.frameProps = "<wp:cNvGraphicFramePr/>";
    m.declarations = {{"xmlns:wps", quote("http://schemas.microsoft.com/office/word/2010/wordprocessingShape")}, {"xmlns:w", quote("http://schemas.openxmlformats.org/wordprocessingml/2006/main")}};
    if (newerText) m.declarations.push_back({"xmlns:w14", quote("http://schemas.microsoft.com/office/word/2010/wordml")});
    if (graphic.contains("<wpg:wgp")) m.declarations.push_back({"xmlns:wpg", quote("http://schemas.microsoft.com/office/word/2010/wordprocessingGroup")});
    m.graphic = graphic;
    Inline atom;
    atom.kind = Inline::RunAtom;
    atom.tag = QStringLiteral("drawing");
    atom.raw = drawingXml(m);
    if (!insertDrawing(doc, c, atom, nullptr, inSide)) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put here, or this document holds as many pictures and drawn objects as JeffWrite can show.");
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

// The words of a text box's content: its paragraphs, when it holds nothing but words.
struct BoxRun {
    QByteArray raw, start, rPr;   // the run as written, its start tag (with its attributes), and its properties
    QString text;
};
struct BoxPara {
    QByteArray raw, start, pPr;   // the paragraph as written, its start tag, and its properties
    QVector<BoxRun> runs;
    QString text;
};
struct BoxContent {
    qsizetype begin = -1, end = -1;   // the element's whole text in the graphic
    QByteArray inner;
    QStringList paragraphs;
    QVector<BoxPara> paras;           // each paragraph as written, to be kept where its words are not changed
    QByteArray pPr, rPr;              // the first paragraph's properties and the first run's, as written
    bool simple = false;
};

// A start tag from an element as written (an empty element's is written whole).
QByteArray startTagOf(const QByteArray &raw)
{
    const qsizetype gt = raw.indexOf('>');
    if (gt < 0) return "<w:r>";
    QByteArray tag = raw.left(gt + 1);
    if (tag.endsWith("/>")) tag = tag.left(tag.size() - 2) + ">";
    return tag;
}

// Whether a shape that holds no text box yet may be given one: a drawn shape (not a picture, a group, a line or connector, or text art).
bool shapeTakesText(const QByteArray &graphic)
{
    if (!isShapeGraphic(graphic) || graphic.contains("<wpg:wgp") || graphic.contains("<wps:txbx") || graphic.contains("linkedTxbx") ||
        graphic.contains("prstTxWarp") || graphic.contains("<wps:cNvCnPr"))
        return false;
    static const QRegularExpression lines(QStringLiteral("prst=\"(line|straightConnector1|bentConnector[0-9]|curvedConnector[0-9])\""));
    return !lines.match(QString::fromUtf8(graphic)).hasMatch();
}

BoxContent boxContentOf(const QByteArray &graphic)
{
    BoxContent b;
    const qsizetype open = graphic.indexOf("<w:txbxContent");
    if (open < 0) return b;
    const qsizetype gt = graphic.indexOf('>', open);
    if (gt < 0) return b;
    if (graphic[gt - 1] == '/') {
        b.begin = open;
        b.end = gt + 1;
        b.simple = true;
        return b;
    }
    // The box's own closing tag: one that closes a box inside it (a text box in a text box) is not it.
    qsizetype close = -1, at = gt + 1, nextOpen = -2;
    for (int depth = 1; depth > 0;) {
        const qsizetype end = graphic.indexOf("</w:txbxContent>", at);
        if (end < 0) break;
        if (nextOpen != -1 && nextOpen < at) nextOpen = graphic.indexOf("<w:txbxContent", at);
        if (nextOpen >= 0 && nextOpen < end) {
            const qsizetype innerGt = graphic.indexOf('>', nextOpen);
            if (innerGt < 0) break;
            if (graphic[innerGt - 1] != '/') ++depth;
            at = innerGt + 1;
        } else {
            if (--depth == 0) close = end;
            at = end + 16;
        }
    }
    if (close < 0) return b;
    b.begin = open;
    b.end = close + 16;
    b.inner = graphic.mid(gt + 1, close - gt - 1);
    XmlTree t;
    if (!t.parse("<x " + declarations() + ">" + b.inner + "</x>", nullptr)) return b;
    b.simple = true;
    int count = 0;
    for (int p = t.firstChild(t.root()); p >= 0 && b.simple; p = t.next(p)) {
        if (!t.is(p, "p") || ++count > kMostBoxParagraphs) {
            b.simple = false;
            break;
        }
        QString text;
        bool firstPara = b.paragraphs.isEmpty();
        BoxPara para;
        para.raw = t.raw(p);
        para.start = startTagOf(para.raw);
        if (para.start == "<w:r>") para.start = "<w:p>";
        for (int r = t.firstChild(p); r >= 0 && b.simple; r = t.next(r)) {
            if (t.is(r, "pPr")) {
                // (A paragraph in a list or with a numbering is more than words.)
                if (t.child(r, "numPr") >= 0 || t.child(r, "sectPr") >= 0) b.simple = false;
                if (firstPara) b.pPr = t.raw(r);
                para.pPr = t.raw(r);
            } else if (t.is(r, "r")) {
                BoxRun run;
                run.raw = t.raw(r);
                run.start = startTagOf(run.raw);
                for (int k = t.firstChild(r); k >= 0 && b.simple; k = t.next(k)) {
                    if (t.is(k, "rPr")) {
                        if (b.rPr.isEmpty()) b.rPr = t.raw(k);
                        if (run.rPr.isEmpty()) run.rPr = t.raw(k);
                    } else if (t.is(k, "t")) {
                        text += t.text(k);
                        run.text += t.text(k);
                    } else if (t.is(k, "tab")) {
                        text += QLatin1Char('\t');
                        run.text += QLatin1Char('\t');
                    } else if (t.is(k, "br")) {
                        text += QLatin1Char('\n');
                        run.text += QLatin1Char('\n');
                    } else {
                        b.simple = false;
                    }
                }
                para.runs.push_back(run);
            } else {
                b.simple = false;
            }
        }
        para.text = text;
        b.paras << para;
        b.paragraphs << text;
    }
    return b;
}

// The children of a run that make its words: text, tabs, and line breaks.
QByteArray runContent(const QString &text)
{
    QByteArray out;
    const QStringList parts = text.split(QLatin1Char('\t'));
    for (qsizetype i = 0; i < parts.size(); ++i) {
        if (i > 0) out += "<w:tab/>";
        const QStringList lines = parts[i].split(QLatin1Char('\n'));
        for (qsizetype k = 0; k < lines.size(); ++k) {
            if (k > 0) out += "<w:br/>";
            if (!lines[k].isEmpty()) out += "<w:t xml:space=\"preserve\">" + lines[k].toHtmlEscaped().toUtf8() + "</w:t>";
        }
    }
    return out;
}

// A paragraph with its words changed: the part of the words that did not change (what comes before the change and what comes after it) stays in the runs that held it, with the look
// they had; what is typed goes in the run that holds the place, and takes its look; a run that is not touched is kept as it was written.
QByteArray editedParagraph(const BoxPara &old, const QString &now)
{
    const QString &was = old.text;
    qsizetype k = 0;
    while (k < was.size() && k < now.size() && was[k] == now[k]) ++k;
    qsizetype l = 0;
    while (l < was.size() - k && l < now.size() - k && was[was.size() - 1 - l] == now[now.size() - 1 - l]) ++l;
    const qsizetype deleteFrom = k, deleteTo = was.size() - l;
    const QString typed = now.mid(k, now.size() - l - k);
    QVector<BoxRun> runs = old.runs;
    QVector<QString> texts;
    QVector<qsizetype> lengths;
    QVector<bool> touched;
    for (const BoxRun &r : runs) {
        texts << r.text;
        lengths << r.text.size();
        touched << false;
    }
    qsizetype at = 0;
    for (qsizetype i = 0; i < runs.size(); ++i) {
        const qsizetype from = std::max(at, deleteFrom), to = std::min(at + lengths[i], deleteTo);
        if (to > from) {
            texts[i].remove(from - at, to - from);
            touched[i] = true;
        }
        at += lengths[i];
    }
    qsizetype into = -1;
    if (!typed.isEmpty()) {
        if (runs.isEmpty()) {
            runs.push_back(BoxRun{QByteArray(), "<w:r>", QByteArray(), QString()});
            texts << QString();
            lengths << 0;
            touched << true;
            into = 0;
            texts[0] = typed;
        } else {
            // (The run that holds the character before the change; at the start of the words, the first run.)
            qsizetype from = 0;
            into = 0;
            for (qsizetype i = 0; i < runs.size(); ++i) {
                if (k > 0 && k - 1 >= from && k - 1 < from + lengths[i]) {
                    into = i;
                    break;
                }
                from += lengths[i];
            }
            if (k > 0 && into == 0 && !(k - 1 < lengths[0])) into = runs.size() - 1;
            qsizetype runStart = 0;
            for (qsizetype i = 0; i < into; ++i) runStart += lengths[i];
            texts[into].insert(std::clamp<qsizetype>(k - runStart, 0, texts[into].size()), typed);
            touched[into] = true;
        }
    }
    QByteArray out = old.start + old.pPr;
    for (qsizetype i = 0; i < runs.size(); ++i) {
        if (!touched[i]) out += runs[i].raw;
        else if (!texts[i].isEmpty()) out += runs[i].start + runs[i].rPr + runContent(texts[i]) + "</w:r>";
    }
    return out + "</w:p>";
}

// A paragraph made new (by Enter, or in a box that had none): the look of the paragraph it follows.
QByteArray newParagraph(const BoxPara *like, const QString &text, const QByteArray &defaultPPr)
{
    const QByteArray pPr = like ? like->pPr : defaultPPr;
    QByteArray out = "<w:p>" + pPr;
    if (!text.isEmpty()) out += "<w:r>" + (like && !like->runs.isEmpty() ? like->runs.last().rPr : QByteArray()) + runContent(text) + "</w:r>";
    return out + "</w:p>";
}

} // namespace

const QVector<ShapeGroup> &shapeGallery()
{
    static const QVector<ShapeGroup> groups = {
        {QStringLiteral("Lines"), {QStringLiteral("line"), QStringLiteral("straightConnector1"), QStringLiteral("bentConnector3"), QStringLiteral("curvedConnector3")}},
        {QStringLiteral("Rectangles"), {QStringLiteral("rect"), QStringLiteral("roundRect"), QStringLiteral("snip1Rect"), QStringLiteral("snip2SameRect"), QStringLiteral("round1Rect"),
                                         QStringLiteral("round2SameRect")}},
        {QStringLiteral("Basic Shapes"), {QStringLiteral("ellipse"), QStringLiteral("triangle"), QStringLiteral("rtTriangle"), QStringLiteral("diamond"), QStringLiteral("parallelogram"),
                                          QStringLiteral("trapezoid"), QStringLiteral("pentagon"), QStringLiteral("hexagon"), QStringLiteral("octagon"), QStringLiteral("plus"),
                                          QStringLiteral("heart"), QStringLiteral("cloud"), QStringLiteral("moon"), QStringLiteral("sun"), QStringLiteral("smileyFace"),
                                          QStringLiteral("lightningBolt"), QStringLiteral("donut"), QStringLiteral("frame"), QStringLiteral("can"), QStringLiteral("cube"),
                                          QStringLiteral("bevel"), QStringLiteral("foldedCorner")}},
        {QStringLiteral("Block Arrows"), {QStringLiteral("rightArrow"), QStringLiteral("leftArrow"), QStringLiteral("upArrow"), QStringLiteral("downArrow"), QStringLiteral("leftRightArrow"),
                                          QStringLiteral("upDownArrow"), QStringLiteral("bentArrow"), QStringLiteral("uturnArrow"), QStringLiteral("chevron"), QStringLiteral("homePlate"),
                                          QStringLiteral("notchedRightArrow"), QStringLiteral("stripedRightArrow")}},
        {QStringLiteral("Equation Shapes"), {QStringLiteral("mathPlus"), QStringLiteral("mathMinus"), QStringLiteral("mathMultiply"), QStringLiteral("mathDivide"), QStringLiteral("mathEqual"),
                                             QStringLiteral("mathNotEqual")}},
        {QStringLiteral("Flowchart"), {QStringLiteral("flowChartProcess"), QStringLiteral("flowChartDecision"), QStringLiteral("flowChartTerminator"), QStringLiteral("flowChartDocument"),
                                       QStringLiteral("flowChartInputOutput"), QStringLiteral("flowChartPredefinedProcess"), QStringLiteral("flowChartConnector"),
                                       QStringLiteral("flowChartPreparation"), QStringLiteral("flowChartManualInput")}},
        {QStringLiteral("Stars and Banners"), {QStringLiteral("star4"), QStringLiteral("star5"), QStringLiteral("star6"), QStringLiteral("star8"), QStringLiteral("star10"),
                                               QStringLiteral("star12"), QStringLiteral("star16"), QStringLiteral("star24"), QStringLiteral("star32"), QStringLiteral("irregularSeal1"),
                                               QStringLiteral("irregularSeal2"), QStringLiteral("ribbon2"), QStringLiteral("ribbon"), QStringLiteral("wave"), QStringLiteral("doubleWave"),
                                               QStringLiteral("horizontalScroll"), QStringLiteral("verticalScroll")}},
        {QStringLiteral("Callouts"), {QStringLiteral("wedgeRectCallout"), QStringLiteral("wedgeRoundRectCallout"), QStringLiteral("wedgeEllipseCallout"), QStringLiteral("cloudCallout"),
                                      QStringLiteral("borderCallout1"), QStringLiteral("accentCallout1"), QStringLiteral("callout1")}}};
    return groups;
}

PictureResult insertShape(WriteDoc &doc, QTextCursor &c, const QString &preset, const QSizeF &size, const ShapeLook &look, PictureWrap wrap)
{
    bool known = false;
    for (const ShapeGroup &g : shapeGallery()) known = known || g.presets.contains(preset);
    if (!known) return PictureResult::Unreadable;
    const bool isLine = preset == QLatin1String("line") || preset == QLatin1String("straightConnector1");
    // (The elbow and the curved connector are shapes of their own geometry that are not filled, with an arrowhead at the end, as the straight one has.)
    const bool isConnector = preset == QLatin1String("bentConnector3") || preset == QLatin1String("curvedConnector3");
    const bool square = QStringList{QStringLiteral("ellipse"), QStringLiteral("sun"), QStringLiteral("moon"), QStringLiteral("heart"), QStringLiteral("smileyFace"), QStringLiteral("donut"),
                                    QStringLiteral("plus"), QStringLiteral("mathPlus"), QStringLiteral("mathMinus"), QStringLiteral("mathMultiply"), QStringLiteral("mathDivide"),
                                    QStringLiteral("mathEqual"), QStringLiteral("mathNotEqual"), QStringLiteral("flowChartConnector"), QStringLiteral("cube"), QStringLiteral("frame")}
                            .contains(preset) || preset.startsWith(QLatin1String("star")) || preset.startsWith(QLatin1String("irregularSeal"));
    const QSizeF usual = isLine ? QSizeF(108, 0) : isConnector ? QSizeF(108, 40) : square ? QSizeF(86, 86) : QSizeF(108, 72);
    QSizeF made = size.width() <= 0 && size.height() <= 0 ? usual : size;
    // (Only a line may be flat; any other shape is as large as a picture's least.)
    made = QSizeF(std::clamp(made.width(), isLine ? 0.0 : kLeastPictureSize, kMostPictureSize), std::clamp(made.height(), isLine ? 0.0 : kLeastPictureSize, kMostPictureSize));
    if (isLine && made.width() <= 0 && made.height() <= 0) made = usual;
    // (In a header or a footer a shape is no wider than the column and no taller than a picture there may be.)
    if (c.document() != doc.story() && doc.isHeaderFooterStory(c.document())) {
        const double flat = made.height();
        made = fitted(doc, c.selectionStart(), made, c.document());
        if (isLine && flat <= 0) made.setHeight(0);
    }
    // (A line is not filled; an arrow has its head at the end.)
    ShapeLook shown = look;
    if (isLine || isConnector) shown.fill.clear();
    const QByteArray ends = preset == QLatin1String("straightConnector1") || isConnector ? QByteArray("<a:tailEnd type=\"triangle\"/>") : QByteArray();
    const QByteArray graphic = shapeGraphic(preset, emuOf(made.width()), emuOf(made.height()), shown, ends, nullptr);
    return insertShapeGraphic(doc, c, graphic, made.width(), made.height(), wrap, isLine ? QStringLiteral("Line") : isConnector ? QStringLiteral("Connector") : QStringLiteral("Shape"), false, true);
}

namespace {

void setConnectorFrame(Model &m, const QPointF &p1, const QPointF &p2);

bool isLinePreset(const QString &preset)
{
    return preset == QLatin1String("line") || preset == QLatin1String("straightConnector1") || preset == QLatin1String("bentConnector3") || preset == QLatin1String("curvedConnector3");
}

} // namespace

std::pair<QPointF, QPointF> shapeDragEnds(const QString &preset, const QPointF &from, const QPointF &to, bool keepProportions)
{
    if (preset == QLatin1String("textbox")) return textBoxDragEnds(from, to, keepProportions);   // (the box is put in at its own design's size)
    const bool line = isLinePreset(preset);
    if (!std::isfinite(from.x()) || !std::isfinite(from.y()) || !std::isfinite(to.x()) || !std::isfinite(to.y())) return {from, from};
    QPointF d = to - from;
    if (std::abs(d.x()) < 4 && std::abs(d.y()) < 4) {
        // (A click: the shape's usual size, from the point.)
        const bool straight = preset == QLatin1String("line") || preset == QLatin1String("straightConnector1");
        const bool elbow = preset == QLatin1String("bentConnector3") || preset == QLatin1String("curvedConnector3");
        const QStringList squares = {QStringLiteral("ellipse"), QStringLiteral("sun"), QStringLiteral("moon"), QStringLiteral("heart"), QStringLiteral("smileyFace"), QStringLiteral("donut"),
                                     QStringLiteral("plus"), QStringLiteral("mathPlus"), QStringLiteral("mathMinus"), QStringLiteral("mathMultiply"), QStringLiteral("mathDivide"),
                                     QStringLiteral("mathEqual"), QStringLiteral("mathNotEqual"), QStringLiteral("flowChartConnector"), QStringLiteral("cube"), QStringLiteral("frame")};
        const bool square = squares.contains(preset) || preset.startsWith(QLatin1String("star")) || preset.startsWith(QLatin1String("irregularSeal"));
        const QSizeF usual = straight ? QSizeF(108, 0) : elbow ? QSizeF(108, 40) : square ? QSizeF(86, 86) : QSizeF(108, 72);
        return {from, from + QPointF(usual.width(), usual.height())};
    }
    if (keepProportions) {
        if (line) {
            // The nearest multiple of 45 degrees, as long as the drag.
            const double length = std::hypot(d.x(), d.y());
            const double step = M_PI / 4;
            const double angle = std::round(std::atan2(d.y(), d.x()) / step) * step;
            d = QPointF(length * std::cos(angle), length * std::sin(angle));
            if (std::abs(d.x()) < 1e-9) d.setX(0);
            if (std::abs(d.y()) < 1e-9) d.setY(0);
        } else {
            const double side = std::max(std::abs(d.x()), std::abs(d.y()));
            d = QPointF(d.x() < 0 ? -side : side, d.y() < 0 ? -side : side);
        }
    }
    const QPointF end = from + d;
    if (line) return {from, end};
    return {QPointF(std::min(from.x(), end.x()), std::min(from.y(), end.y())), QPointF(std::max(from.x(), end.x()), std::max(from.y(), end.y()))};
}

static bool g_failShapePlace = false;
void failShapePlaceForTests(bool on) { g_failShapePlace = on; }

PictureResult insertShapeAt(WriteDoc &doc, QTextCursor &c, const QString &preset, const QPointF &from, const QPointF &to, bool keepProportions, PictureWrap wrap)
{
    bool known = false;
    for (const ShapeGroup &g : shapeGallery()) known = known || g.presets.contains(preset);
    if (!known) return PictureResult::Unreadable;
    if (!std::isfinite(from.x()) || !std::isfinite(from.y()) || !std::isfinite(to.x()) || !std::isfinite(to.y())) return PictureResult::Refused;
    const auto [a, b] = shapeDragEnds(preset, from, to, keepProportions);
    const WriteDoc::StepGroup step(doc);
    const int at = c.hasSelection() ? c.selectionStart() : c.position();
    const bool line = isLinePreset(preset);
    const QSizeF size(std::abs(b.x() - a.x()), std::abs(b.y() - a.y()));
    if (c.document() != doc.story()) {
        // (In a header or a footer the shape is in line with the words, as large as the drag, where the caret is: it has no place on the page to be set at.)
        QTextDocument *story = c.document();
        const PictureResult put = insertShape(doc, c, preset, line ? QSizeF(std::max(size.width(), 1.0), size.height()) : size, ShapeLook(), PictureWrap::Inline);
        if (put != PictureResult::Ok || !line || (b.x() >= a.x() && b.y() >= a.y())) return put;
        // (A line drawn up or to the left is turned over.)
        const PictureInfo now = pictureAt(doc, story, at);
        const bool up = b.y() < a.y(), left = b.x() < a.x();
        changePicture(doc, at, [&](Model &m) {
            setConnectorFrame(m, QPointF(left ? now.width : 0, up ? now.height : 0), QPointF(left ? 0 : now.width, up ? 0 : now.height));
            return true;
        }, true, story);
        return put;
    }
    const PictureResult result = insertShape(doc, c, preset, line ? QSizeF(std::max(size.width(), 1.0), size.height()) : size, ShapeLook(), wrap);
    if (result != PictureResult::Ok) return result;
    const bool done = !g_failShapePlace && (line ? changePicture(doc, at, [&](Model &m) {
        setConnectorFrame(m, a, b);
        return true;
    }, true)
                           : setPictureBox(doc, at, size.width(), size.height(), QPointF(a.x(), a.y())));
    if (!done) {
        // (The shape was put in and could not be set at its place: it is taken out again, so nothing is left behind.)
        QTextCursor remove(doc.story());
        remove.setPosition(at);
        remove.setPosition(at + 1, QTextCursor::KeepAnchor);
        remove.removeSelectedText();
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "That shape can't be put here.");
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

namespace {

// What a shape's geometry says: its preset and the adjustments it gives (by name, as written), and the frame's size in points. False for anything that is not a plain shape with a preset
// (a picture, a group, a shape that is flipped).
struct ShapeGeometry {
    QString prst;
    QHash<QString, double> given;
    QSizeF size;
};

// How many times a drawing was parsed for its handles or points (the tests count these to see that a large one, or the same one again, is not parsed for nothing).
std::atomic<quint64> g_shapeParses{0};
// A drawing is not looked into for its handles or points when it is larger than this (a freeform of thousands of points).
constexpr qsizetype kMostDrawingBytes = 256 << 10;

bool smallDrawingAt(const WriteDoc &doc, int position, Inline *atom)
{
    const QTextDocument *story = doc.pictureStory();   // (the header or footer being edited has its shapes' forms changed too)
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    return drawingAtomOf(formatAfter(story, position), atom) && atom->raw.size() <= kMostDrawingBytes;
}

bool shapeGeometryOf(const QByteArray &graphic, qint64 cx, qint64 cy, ShapeGeometry *out)
{
    if (!isShapeGraphic(graphic) || graphic.contains("<wpg:wgp")) return false;
    static const QRegularExpression flipped(QStringLiteral("\\sflip[HV]=\"(1|true)\""));
    SpPr sp;
    if (!splitSpPr(graphic, &sp)) return false;
    if (flipped.match(QString::fromUtf8(sp.startTag)).hasMatch()) return false;
    for (const SpPr::Child &c : sp.children)
        if (c.local == "xfrm" && flipped.match(QString::fromUtf8(c.raw.left(c.raw.indexOf('>') + 1))).hasMatch()) return false;
    const QString geometry = QString::fromUtf8(childRaw(sp, SlotGeometry));
    static const QRegularExpression prst(QStringLiteral("<a:prstGeom\\s[^>]*prst=\"([A-Za-z0-9]+)\""));
    const QRegularExpressionMatch found = prst.match(geometry);
    if (!found.hasMatch()) return false;
    out->prst = found.captured(1);
    static const QRegularExpression gd(QStringLiteral("<a:gd\\s+name=\"([A-Za-z0-9]+)\"\\s+fmla=\"val\\s+(-?[0-9]+)\""));
    for (auto it = gd.globalMatch(geometry); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out->given.insert(m.captured(1), m.captured(2).toDouble());
    }
    out->size = QSizeF(double(cx) / kEmuPerPoint, double(cy) / kEmuPerPoint);
    return out->size.width() > 0 && out->size.height() > 0;
}

QVector<ShapeHandle> handlesOf(const ShapeGeometry &g, QVector<double> *adj, const QVector<AdjHandle> **defs)
{
    QVector<ShapeHandle> out;
    const QString id = office::shapeForPreset(g.prst);
    const ShapeDef *def = id.isEmpty() ? nullptr : shapeDef(id);
    if (!def || def->handles.isEmpty()) return out;
    *adj = office::libraryAdjustments(g.prst, g.given, g.size);
    if (adj->size() < def->handles.size()) return out;
    for (const AdjHandle &h : def->handles)
        if (h.index >= 0 && h.index < adj->size()) out.push_back({h.index, adjHandlePos(h, g.size, *adj)});
    *defs = &def->handles;
    return out;
}

} // namespace

quint64 shapeParseCount() { return g_shapeParses.load(); }

QVector<ShapeHandle> shapeAdjustHandles(const WriteDoc &doc, int position)
{
    Inline atom;
    if (!smallDrawingAt(doc, position, &atom)) return {};
    ++g_shapeParses;
    Model m;
    if (!parseDrawing(atom.raw, &m)) return {};
    ShapeGeometry g;
    if (!shapeGeometryOf(m.graphic, m.cx, m.cy, &g)) return {};
    QVector<double> adj;
    const QVector<AdjHandle> *defs = nullptr;
    return handlesOf(g, &adj, &defs);
}

bool setShapeAdjustment(WriteDoc &doc, int position, int index, const QPointF &at)
{
    if (!std::isfinite(at.x()) || !std::isfinite(at.y())) return false;
    if (Inline atom; !smallDrawingAt(doc, position, &atom)) return false;
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &m) {
        ShapeGeometry g;
        if (!shapeGeometryOf(m.graphic, m.cx, m.cy, &g)) return false;
        QVector<double> adj;
        const QVector<AdjHandle> *defs = nullptr;
        const QVector<ShapeHandle> handles = handlesOf(g, &adj, &defs);
        const AdjHandle *handle = nullptr;
        if (defs)
            for (const AdjHandle &h : *defs)
                if (h.index == index) handle = &h;
        if (!handle) return false;
        adjDrag(*handle, g.size, adj, at);
        const QVector<QPair<QString, double>> values = office::presetAdjustments(g.prst, adj, g.size);
        QByteArray list;
        for (const auto &v : values) list += "<a:gd name=\"" + attribute(v.first, 16) + "\" fmla=\"val " + QByteArray::number(qint64(std::llround(v.second))) + "\"/>";
        const QByteArray now = "<a:prstGeom prst=\"" + attribute(g.prst, 64) + "\">" + (list.isEmpty() ? QByteArray("<a:avLst/>") : "<a:avLst>" + list + "</a:avLst>") + "</a:prstGeom>";
        if (childRaw(*sp, SlotGeometry) == now) return false;
        setSlot(sp, SlotGeometry, "prstGeom", now);
        return true;
    });
}

namespace {

// What the outline of a shape is, for Edit Points: its path in the frame's points, whether it is a freeform's already, the text rectangle, and, when the points are not offered for it, why.
struct Outline {
    QPainterPath path;
    bool freeform = false;
    QRectF textRect;
    QString problem;
};

// False for anything that has no outline (a picture, a group, a line, a drawing that is not a shape). True with an empty path and a `problem` for a shape whose points are not offered.
bool outlineOf(const QByteArray &graphic, qint64 cx, qint64 cy, Outline *out)
{
    if (!isShapeGraphic(graphic) || graphic.contains("<wpg:wgp") || cx <= 0 || cy <= 0) return false;
    SpPr sp;
    if (!splitSpPr(graphic, &sp)) return false;
    auto refuse = [&](const char *why) {
        out->problem = QCoreApplication::translate("jp::write::Pictures", why);
        return true;
    };
    static const QRegularExpression flipped(QStringLiteral("\\sflip[HV]=\"(1|true)\""));
    for (const SpPr::Child &c : sp.children)
        if (c.local == "xfrm" && flipped.match(QString::fromUtf8(c.raw.left(c.raw.indexOf('>') + 1))).hasMatch()) return refuse(QT_TRANSLATE_NOOP("jp::write::Pictures", "Edit Points is not offered for a shape that is flipped."));
    const QSizeF size(double(cx) / kEmuPerPoint, double(cy) / kEmuPerPoint);
    const QByteArray geometry = childRaw(sp, SlotGeometry);
    if (geometry.contains("<a:custGeom")) {
        // (Checked before it is read: a custom geometry of a million points is not parsed.)
        if (geometry.size() > pts::kMostGeometryBytes) return refuse(QT_TRANSLATE_NOOP("jp::write::Pictures", "Edit Points is not offered for this shape: it has too many points."));
        QDomDocument dom;
        ++g_shapeParses;
        if (!dom.setContent("<x xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">" + geometry + "</x>", true)) return false;
        const office::Geometry g = office::readCustomGeometry(dom.documentElement().firstChildElement(), size);
        if (g.paths.size() != 1) return refuse(QT_TRANSLATE_NOOP("jp::write::Pictures", "Edit Points is not offered for this shape: it is drawn in more than one part."));
        if (!pts::withinCaps(g.paths[0].path)) return refuse(QT_TRANSLATE_NOOP("jp::write::Pictures", "Edit Points is not offered for this shape: it has too many points."));
        out->path = g.paths[0].path;
        out->freeform = true;
        out->textRect = g.textRect;
        return true;
    }
    ShapeGeometry g;
    if (!shapeGeometryOf(graphic, cx, cy, &g)) return false;
    ++g_shapeParses;
    const QString id = office::shapeForPreset(g.prst);
    const ShapeDef *def = id.isEmpty() ? nullptr : shapeDef(id);
    if (!def) return false;
    // (A shape drawn in several parts, or with a part that is not filled or not stroked, can't be one outline without changing how it looks.)
    const QVector<double> adj = office::libraryAdjustments(g.prst, g.given, g.size);
    const QVector<GeometryPath> parts = shapeParts(id, g.size, adj);
    bool simple = !def->open && parts.size() <= 1;
    for (const GeometryPath &part : parts) simple = simple && part.fill != GeometryPath::None && part.stroke;
    if (!simple) return refuse(QT_TRANSLATE_NOOP("jp::write::Pictures", "Edit Points is not offered for this shape: it is drawn in more than one part."));
    out->path = shapePath(id, g.size, adj);
    int subpaths = 0;
    for (int i = 0; i < out->path.elementCount(); ++i) subpaths += out->path.elementAt(i).type == QPainterPath::MoveToElement;
    if (subpaths > 1) {
        // (A shape made of several outlines, a donut, a frame, or a cube's faces, is not one outline.)
        out->path = QPainterPath();
        return refuse(QT_TRANSLATE_NOOP("jp::write::Pictures", "Edit Points is not offered for this shape: it is drawn in more than one part."));
    }
    out->textRect = shapeTextRect(id, g.size, adj);
    out->freeform = false;
    return true;
}

// Changes the outline of the shape at a place: `edit` gets the path and gives the changed one; a preset becomes a custom geometry that keeps the text rectangle and the sides' sites.
bool editOutline(WriteDoc &doc, int position, const std::function<QPainterPath(const QPainterPath &)> &edit)
{
    if (Inline atom; !smallDrawingAt(doc, position, &atom)) return false;
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &m) {
        Outline o;
        if (!outlineOf(m.graphic, m.cx, m.cy, &o) || o.path.isEmpty()) return false;
        const QPainterPath changed = edit(o.path);
        if (changed.isEmpty() || !pts::withinCaps(changed)) return false;
        bool same = changed.elementCount() == o.path.elementCount();
        for (int i = 0; same && i < changed.elementCount(); ++i)
            same = QLineF(QPointF(changed.elementAt(i).x, changed.elementAt(i).y), QPointF(o.path.elementAt(i).x, o.path.elementAt(i).y)).length() < 1e-6;
        if (same) return false;
        const QSizeF size(double(m.cx) / kEmuPerPoint, double(m.cy) / kEmuPerPoint);
        setSlot(sp, SlotGeometry, "custGeom", office::customGeometryXml(changed, size, o.textRect, pts::sideSites(changed, size)));
        return true;
    });
}

bool outlineAt(const WriteDoc &doc, int position, Outline *o)
{
    Inline atom;
    if (!smallDrawingAt(doc, position, &atom)) return false;
    ++g_shapeParses;
    Model m;
    return parseDrawing(atom.raw, &m) && outlineOf(m.graphic, m.cx, m.cy, o);
}

} // namespace

QVector<QPointF> shapePoints(const WriteDoc &doc, int position)
{
    Outline o;
    if (!outlineAt(doc, position, &o) || o.path.isEmpty()) return {};
    return pts::vertexPoints(o.path);
}

bool isFreeformShape(const WriteDoc &doc, int position)
{
    Outline o;
    return outlineAt(doc, position, &o) && o.freeform && !o.path.isEmpty();
}

QString editPointsProblem(const WriteDoc &doc, int position)
{
    Outline o;
    return outlineAt(doc, position, &o) ? o.problem : QString();
}

bool moveShapePoint(WriteDoc &doc, int position, int index, const QPointF &to)
{
    if (!std::isfinite(to.x()) || !std::isfinite(to.y())) return false;
    return editOutline(doc, position, [&](const QPainterPath &path) {
        const QVector<int> at = pts::vertices(path);
        if (index < 0 || index >= at.size()) return path;
        return pts::moved(path, at[index], to - QPointF(path.elementAt(at[index]).x, path.elementAt(at[index]).y));
    });
}

bool deleteShapePoint(WriteDoc &doc, int position, int index)
{
    return editOutline(doc, position, [&](const QPainterPath &path) {
        const QVector<int> at = pts::vertices(path);
        return index < 0 || index >= at.size() ? path : pts::removed(path, at[index]);
    });
}

bool insertShapePoint(WriteDoc &doc, int position, const QPointF &near, double tolerance, int *inserted)
{
    if (!std::isfinite(near.x()) || !std::isfinite(near.y()) || !(tolerance > 0)) return false;
    return editOutline(doc, position, [&](const QPainterPath &path) {
        int at = -1;
        const QPainterPath more = pts::inserted(path, near, tolerance, &at);
        if (at >= 0 && inserted) *inserted = int(pts::vertices(more).indexOf(at));
        return more;
    });
}

// ---- Effects

namespace {

office::ShapeEffectKind kindOf(ShapeEffect e)
{
    switch (e) {
    case ShapeEffect::Glow: return office::ShapeEffectKind::Glow;
    case ShapeEffect::Reflection: return office::ShapeEffectKind::Reflection;
    case ShapeEffect::SoftEdges: return office::ShapeEffectKind::SoftEdges;
    case ShapeEffect::Bevel: return office::ShapeEffectKind::Bevel;
    default: return office::ShapeEffectKind::Shadow;
    }
}

bool spPrHas(const SpPr &sp, ShapeEffect e)
{
    const office::ShapeEffectKind kind = kindOf(e);
    return kind == office::ShapeEffectKind::Bevel ? office::hasShapeEffect(childRaw(sp, SlotSolid3d), kind) : office::hasShapeEffect(childRaw(sp, SlotEffects), kind);
}

} // namespace

bool shapeHasEffect(const WriteDoc &doc, int position, ShapeEffect effect)
{
    if (effect == ShapeEffect::None) return false;
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return false;
    Model m;
    if (!parseDrawing(atom.raw, &m) || !isShapeGraphic(m.graphic)) return false;
    SpPr sp;
    return splitSpPr(m.graphic, &sp) && spPrHas(sp, effect);
}

ShapeEffect shapeEffectAt(const WriteDoc &doc, int position)
{
    for (const ShapeEffect e : {ShapeEffect::Shadow, ShapeEffect::Glow, ShapeEffect::Reflection, ShapeEffect::SoftEdges, ShapeEffect::Bevel})
        if (shapeHasEffect(doc, position, e)) return e;
    return ShapeEffect::None;
}

bool setShapeEffect(WriteDoc &doc, int position, ShapeEffect effect)
{
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &) {
        const QByteArray list = childRaw(*sp, SlotEffects);
        office::Solid3d solid{childRaw(*sp, SlotScene), childRaw(*sp, SlotSolid3d)};
        QByteArray newList = list;
        office::Solid3d newSolid = solid;
        if (effect == ShapeEffect::None) {
            // (No effect takes off the kinds the menu offers and leaves any other the shape has.)
            for (const office::ShapeEffectKind kind : office::shapeEffectKinds())
                if (kind != office::ShapeEffectKind::Bevel) newList = office::effectListWith(newList, kind, false);
            newSolid = office::bevelWith(newSolid, false);
        } else if (effect == ShapeEffect::Bevel) {
            newSolid = office::bevelWith(newSolid, true);
        } else {
            newList = office::effectListWith(newList, kindOf(effect), true);
        }
        if (newList == list && newSolid.scene == solid.scene && newSolid.solid == solid.solid) return false;
        setSlot(sp, SlotEffects, "effectLst", newList);
        setSlot(sp, SlotScene, "scene3d", newSolid.scene);
        setSlot(sp, SlotSolid3d, "sp3d", newSolid.solid);
        return true;
    });
}

bool distributeObjects(WriteDoc &doc, const QVector<std::pair<int, QRectF>> &objects, bool horizontal)
{
    if (objects.size() < 3) return false;
    QVector<std::pair<int, QRectF>> sorted = objects;
    std::sort(sorted.begin(), sorted.end(), [&](const auto &a, const auto &b) { return horizontal ? a.second.left() < b.second.left() : a.second.top() < b.second.top(); });
    auto start = [&](const QRectF &r) { return horizontal ? r.left() : r.top(); };
    auto length = [&](const QRectF &r) { return horizontal ? r.width() : r.height(); };
    double total = 0;
    for (const auto &o : sorted) total += length(o.second);
    const double span = start(sorted.back().second) + length(sorted.back().second) - start(sorted.front().second);
    if (!std::isfinite(span) || !std::isfinite(total)) return false;
    const double gap = (span - total) / (sorted.size() - 1);
    double at = start(sorted.front().second) + length(sorted.front().second) + gap;
    const WriteDoc::StepGroup step(doc);
    bool changed = false;
    for (qsizetype i = 1; i + 1 < sorted.size(); ++i) {
        const QRectF &r = sorted[i].second;
        if (std::abs(at - start(r)) > 0.01) changed = setPicturePlace(doc, sorted[i].first, horizontal ? at : r.left(), horizontal ? r.top() : at, true) || changed;
        at += length(r) + gap;
    }
    return changed;
}

PictureResult insertIcon(WriteDoc &doc, QTextCursor &c, const QString &name, double size, PictureWrap wrap)
{
    size = std::clamp(size, kLeastPictureSize, kMostPictureSize);
    // The icon as the drawing code makes it for the other apps: one shape of the icon's lines in the color scheme's main color; its properties are written here as a shape's of this format.
    const ItemPtr item = jp::iconItem(name, QPointF(size / 2, size / 2), size, ColorRef::scheme(Main));
    if (!item) return PictureResult::Unreadable;
    office::DrawingWriteContext ctx;
    QByteArray xml;
    {
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buffer);
        office::writeShape(w, *item, ctx);
    }
    const qsizetype open = xml.indexOf("<p:spPr>"), close = xml.indexOf("</p:spPr>");
    if (open < 0 || close < open) return PictureResult::Unreadable;
    // The line's color is the theme's main one (the text color, dark 1), by its name, so that it follows the document's theme.
    QByteArray look = xml.mid(open + 8, close - open - 8);
    static const QRegularExpression rgb(QStringLiteral("<a:srgbClr val=\"[0-9A-Fa-f]{6}\"\\s*/>"));
    QString lookText = QString::fromUtf8(look);
    if (doc.theme()) lookText.replace(rgb, QStringLiteral("<a:schemeClr val=\"tx1\"/>"));   // (a document with no theme has no name to follow: the color stays as it is)
    look = lookText.toUtf8();
    const QByteArray graphic = "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr/><wps:spPr>" + look +
                               "</wps:spPr><wps:bodyPr rot=\"0\" vert=\"horz\" wrap=\"square\" anchor=\"ctr\" anchorCtr=\"0\"><a:noAutofit/></wps:bodyPr></wps:wsp></a:graphicData></a:graphic>";
    QString shown = name;
    shown.replace(QLatin1Char('-'), QLatin1Char(' '));
    return insertShapeGraphic(doc, c, graphic, size, size, wrap, QString::fromLatin1(kIconNamePrefix) + shown);
}

const QVector<TextBoxDesign> &textBoxDesigns()
{
    static const QVector<TextBoxDesign> designs = [] {
        QVector<TextBoxDesign> out;
        TextBoxDesign simple;
        simple.id = QStringLiteral("simple");
        simple.name = QStringLiteral("Simple Text Box");
        simple.size = QSizeF(216, 72);
        simple.look = {QStringLiteral("FFFFFF"), QStringLiteral("404040"), QStringLiteral("solid"), 0.75};
        simple.paragraphs = {{QString(), 11, false, false, QString(), QStringLiteral("left")}};
        out << simple;
        TextBoxDesign plain = simple;
        plain.id = QStringLiteral("plain");
        plain.name = QStringLiteral("Plain Text Box");
        plain.look = {QString(), QString(), QStringLiteral("solid"), 0};
        out << plain;
        TextBoxDesign sidebar;
        sidebar.id = QStringLiteral("sidebar");
        sidebar.name = QStringLiteral("Sidebar");
        sidebar.size = QSizeF(144, 504);
        sidebar.look = {QStringLiteral("E8EEF6"), QStringLiteral("3B78B8"), QStringLiteral("solid"), 1.5};
        sidebar.insets = QMarginsF(10, 10, 10, 10);
        sidebar.paragraphs = {{QStringLiteral("Sidebar title"), 14, true, false, QStringLiteral("27547F"), QStringLiteral("left")}, {QStringLiteral("Put a short note or a list of facts here."), 10.5, false, false, QString(), QStringLiteral("left")}};
        out << sidebar;
        TextBoxDesign quote;
        quote.id = QStringLiteral("quote");
        quote.name = QStringLiteral("Pull Quote");
        quote.size = QSizeF(216, 108);
        quote.look = {QString(), QString(), QStringLiteral("solid"), 0};
        quote.insets = QMarginsF(14, 10, 14, 10);
        quote.anchor = QStringLiteral("ctr");
        quote.paragraphs = {{QStringLiteral("A sentence from the text, set large so the eye finds it."), 16, false, true, QStringLiteral("27547F"), QStringLiteral("center")}};
        out << quote;
        TextBoxDesign band;
        band.id = QStringLiteral("band");
        band.name = QStringLiteral("Banner");
        band.size = QSizeF(432, 54);
        band.look = {QStringLiteral("27547F"), QString(), QStringLiteral("solid"), 0};
        band.insets = QMarginsF(14, 6, 14, 6);
        band.anchor = QStringLiteral("ctr");
        band.wrap = PictureWrap::TopAndBottom;
        band.paragraphs = {{QStringLiteral("A heading across the page"), 22, true, false, QStringLiteral("FFFFFF"), QStringLiteral("center")}};
        out << band;
        TextBoxDesign note;
        note.id = QStringLiteral("note");
        note.name = QStringLiteral("Note");
        note.size = QSizeF(180, 90);
        note.look = {QStringLiteral("FFF4C2"), QStringLiteral("C9A227"), QStringLiteral("solid"), 1};
        note.insets = QMarginsF(9, 7, 9, 7);
        note.paragraphs = {{QStringLiteral("Note"), 11, true, false, QString(), QStringLiteral("left")}, {QString(), 10.5, false, false, QString(), QStringLiteral("left")}};
        out << note;
        return out;
    }();
    return designs;
}

PictureResult insertTextBox(WriteDoc &doc, QTextCursor &c, const TextBoxDesign &design)
{
    QSizeF size(std::clamp(design.size.width(), kLeastPictureSize, kMostPictureSize), std::clamp(design.size.height(), kLeastPictureSize, kMostPictureSize));
    if (c.document() != doc.story() && doc.isHeaderFooterStory(c.document())) size = fitted(doc, c.selectionStart(), size, c.document());
    const QByteArray graphic = shapeGraphic(QStringLiteral("rect"), emuOf(size.width()), emuOf(size.height()), design.look, {}, &design);
    return insertShapeGraphic(doc, c, graphic, size.width(), size.height(), design.wrap, QStringLiteral("Text Box"), false, true);
}


std::optional<QStringList> textBoxText(const WriteDoc &doc, int position, const QTextDocument *in)
{
    const QTextDocument *story = in ? in : doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return std::nullopt;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return std::nullopt;
    Model m;
    if (!parseDrawing(atom.raw, &m) || m.graphic.contains("<wpg:wgp")) return std::nullopt;
    const BoxContent box = boxContentOf(m.graphic);
    if (box.begin < 0) return shapeTakesText(m.graphic) ? std::optional<QStringList>(QStringList{QString()}) : std::nullopt;
    if (!box.simple) return std::nullopt;
    return box.paragraphs.isEmpty() ? QStringList{QString()} : box.paragraphs;
}

bool setTextBoxText(WriteDoc &doc, int position, const QStringList &paragraphs)
{
    if (paragraphs.size() > kMostBoxParagraphs) return false;
    qsizetype total = 0;
    for (const QString &p : paragraphs) total += p.size();
    if (total > kMostBoxTextLength) return false;
    return changePicture(doc, position, [&](Model &m) {
        BoxContent box = boxContentOf(m.graphic);
        // (A shape with no text box yet is given one, its words centered as a shape's are.)
        const bool add = box.begin < 0;
        if (add) {
            if (!shapeTakesText(m.graphic)) return false;
            box.simple = true;
            box.pPr = "<w:pPr><w:jc w:val=\"center\"/></w:pPr>";
        }
        if (!box.simple) {
            doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This text box holds more than words (a table, a picture, a field, or a list), so its words can't be edited here.");
            return false;
        }
        QStringList clean;
        for (const QString &p : paragraphs) clean << cleanText(p, int(kMostBoxTextLength));
        if (clean.isEmpty()) clean << QString();
        if (clean == (box.paragraphs.isEmpty() ? QStringList{QString()} : box.paragraphs)) return false;
        // The paragraphs whose words did not change are kept as written; a changed one keeps its own properties and runs; a new one has the look of the one before it.
        const QVector<BoxPara> &old = box.paras;
        const qsizetype n = old.size(), count = clean.size();
        qsizetype head = 0;
        while (head < n && head < count && old[head].text == clean[head]) ++head;
        qsizetype tail = 0;
        while (tail < n - head && tail < count - head && old[n - 1 - tail].text == clean[count - 1 - tail]) ++tail;
        QByteArray content = "<w:txbxContent>";
        for (qsizetype i = 0; i < head; ++i) content += old[i].raw;
        const qsizetype pairs = std::min(n - tail - head, count - tail - head);
        const BoxPara *like = head > 0 ? &old[head - 1] : nullptr;
        for (qsizetype i = 0; i < pairs; ++i) {
            content += editedParagraph(old[head + i], clean[head + i]);
            like = &old[head + i];
        }
        for (qsizetype i = pairs; i < count - tail - head; ++i) content += newParagraph(like ? like : (n > 0 ? &old[0] : nullptr), clean[head + i], box.pPr);
        for (qsizetype i = 0; i < tail; ++i) content += old[n - tail + i].raw;
        content += "</w:txbxContent>";
        if (add) {
            const qsizetype body = m.graphic.indexOf("<wps:bodyPr");
            const qsizetype where = body >= 0 ? body : m.graphic.lastIndexOf("</wps:wsp>");
            if (where < 0) return false;
            m.graphic = m.graphic.left(where) + "<wps:txbx>" + content + "</wps:txbx>" + m.graphic.mid(where);
            return true;
        }
        m.graphic = m.graphic.left(box.begin) + content + m.graphic.mid(box.end);
        return true;
    });
}

std::unique_ptr<QTextDocument> textBoxStory(WriteDoc &doc, int position, bool *tooBig, bool whole, const QTextDocument *in, int *notSearched)
{
    if (tooBig) *tooBig = false;
    if (notSearched) *notSearched = 0;
    const QTextDocument *story = in ? in : doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return nullptr;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return nullptr;
    Model m;
    if (!parseDrawing(atom.raw, &m)) return nullptr;
    if (m.graphic.contains("<wpg:wgp")) {
        if (notSearched && m.graphic.contains("<w:txbxContent")) *notSearched = NotSearchedGroup;
        return nullptr;
    }
    if (m.graphic.contains("linkedTxbx")) {
        if (notSearched) *notSearched = NotSearchedLinked;
        return nullptr;
    }
    // (a box of more than the editor takes is not read at all: the paragraphs are counted in the text, before anything walks them)
    if (m.graphic.size() > (qsizetype(8) << 20) || m.graphic.count("<w:p>") + m.graphic.count("<w:p ") > kMostBoxParagraphs) {
        if (tooBig) *tooBig = true;
        return nullptr;
    }
    const BoxContent box = boxContentOf(m.graphic);
    if (notSearched && box.begin >= 0 && (box.inner.contains("<w:tbl>") || box.inner.contains("<w:tbl "))) *notSearched = NotSearchedTable;
    QByteArray xml;
    if (box.begin < 0) {
        if (!shapeTakesText(m.graphic)) return nullptr;
        xml = "<w:txbxContent " + declarations() + "><w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr></w:p></w:txbxContent>";
    } else {
        xml = "<w:txbxContent " + declarations() + ">" + box.inner + "</w:txbxContent>";
    }
    return doc.boxEditStory(xml, whole);
}

namespace {

// The children of a text box's content as the file wrote them; none when one of them is not a paragraph.
QVector<QByteArray> boxChildrenRaw(const QByteArray &inner)
{
    QVector<QByteArray> out;
    XmlTree t;
    if (!t.parse("<x " + declarations() + ">" + inner + "</x>", nullptr)) return out;
    for (int p = t.firstChild(t.root()); p >= 0; p = t.next(p)) {
        if (!t.is(p, "p")) return QVector<QByteArray>();
        out << t.raw(p);
    }
    return out;
}

} // namespace

bool setTextBoxStory(WriteDoc &doc, int position, QTextDocument *story, bool *refused, const QVector<bool> *changed, QTextDocument *in, bool typing)
{
    if (refused) *refused = false;
    if (!story) return false;
    if (story->blockCount() > kMostBoxParagraphs || story->characterCount() > kMostBoxTextLength) {
        if (refused) *refused = true;
        return false;
    }
    const QVector<QByteArray> exported = doc.boxParagraphsOfStory(story);
    QByteArray content = "<w:txbxContent>";
    for (const QByteArray &p : exported) content += p;
    content += "</w:txbxContent>";
    const WriteDoc::StepGroup step(doc);   // (a shape that fits its words is sized in the same step)
    const bool done = changePicture(doc, position, [&](Model &m) {
        const BoxContent box = boxContentOf(m.graphic);
        const bool add = box.begin < 0;
        if (!add && changed && changed->size() == exported.size()) {
            // The paragraphs that did not change are kept as written.
            const QVector<QByteArray> old = boxChildrenRaw(box.inner);
            if (old.size() == exported.size()) {
                content = "<w:txbxContent>";
                for (qsizetype i = 0; i < old.size(); ++i) content += (*changed)[i] ? exported[i] : old[i];
                content += "</w:txbxContent>";
            }
        }
        if (add && !shapeTakesText(m.graphic)) return false;
        if (!add && m.graphic.mid(box.begin, box.end - box.begin) == content) return false;
        if (add) {
            // (A shape with no words that is given none keeps no text box.)
            if (story->toPlainText().trimmed().isEmpty()) return false;
            const qsizetype body = m.graphic.indexOf("<wps:bodyPr");
            const qsizetype where = body >= 0 ? body : m.graphic.lastIndexOf("</wps:wsp>");
            if (where < 0) return false;
            m.graphic = m.graphic.left(where) + "<wps:txbx>" + content + "</wps:txbx>" + m.graphic.mid(where);
            return true;
        }
        m.graphic = m.graphic.left(box.begin) + content + m.graphic.mid(box.end);
        return true;
    }, false, in);
    if (!done && refused && !doc.pictureNotice.isEmpty()) *refused = true;
    if (done && !in) fitTextBoxToWords(doc, position, typing);
    return done;
}

TextBoxLook textBoxLook(const WriteDoc &doc, int position, const QTextDocument *in)
{
    TextBoxLook look;
    const QTextDocument *story = in ? in : doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return look;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return look;
    Model m;
    if (!parseDrawing(atom.raw, &m)) return look;
    const qsizetype at = m.graphic.indexOf("<wps:bodyPr");
    if (at < 0) return look;
    const qsizetype gt = m.graphic.indexOf('>', at);
    const QByteArray tag = m.graphic.mid(at, gt < 0 ? -1 : gt - at);
    auto attr = [&](const char *name) {
        const qsizetype k = tag.indexOf(QByteArray(" ") + name + "=\"");
        if (k < 0) return QString();
        const qsizetype from = k + 3 + qstrlen(name), to = tag.indexOf('"', from);
        return to < 0 ? QString() : QString::fromUtf8(tag.mid(from, to - from));
    };
    const QString anchor = attr("anchor");
    if (anchor == QLatin1String("ctr") || anchor == QLatin1String("b")) look.anchor = anchor;
    look.wrap = attr("wrap") != QLatin1String("none");
    auto inset = [&](const char *name, double fallback) {
        bool ok = false;
        const double v = attr(name).toDouble(&ok);
        return ok ? std::clamp(v / kEmuPerPoint, 0.0, 1000.0) : fallback;
    };
    look.insets = QMarginsF(inset("lIns", 7.2), inset("tIns", 3.6), inset("rIns", 7.2), inset("bIns", 3.6));
    look.columns = std::clamp(attr("numCol").toInt(), 1, office::kMaxBodyColumns);
    look.columnGap = std::clamp(attr("spcCol").toDouble() / kEmuPerPoint, 0.0, 1000.0);
    const qsizetype close = m.graphic.indexOf("</wps:bodyPr>", at);
    const QByteArray inside = close < 0 ? QByteArray() : m.graphic.mid(at, close - at);
    look.autofit = inside.contains("<a:normAutofit") || inside.contains("<a:spAutoFit");
    look.grows = inside.contains("<a:spAutoFit");
    return look;
}

// ---- linked text boxes: the words of the first box of a chain go on in the boxes that follow it (core/boxlinks.h)

namespace {

struct BoxAt {
    int position = -1;
    BoxChain chain;
};

// The text boxes of the text that are in a chain or say a number (the drawings are looked through once), in the order of the text.
QVector<BoxAt> chainedBoxes(const QTextDocument *story)
{
    QVector<BoxAt> out;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            const QByteArray bytes = storedBytes(cf, prop::Atom);
            if (!bytes.contains("xbx")) continue;
            Inline atom;
            if (!drawingAtomOf(cf, &atom)) continue;
            const BoxChain chain = boxChainOf(atom.raw);
            if (chain.number >= 0) out.push_back({it.fragment().position(), chain});
        }
    return out;
}

// A text box of the text (the drawing at `position`), its chain, and its words' state: whether it can be changed, and whether it holds no words.
struct BoxState {
    bool box = false, editable = false, empty = false;
    BoxChain chain;
};

BoxState boxStateAt(const WriteDoc &doc, int position)
{
    BoxState s;
    const QTextDocument *story = doc.story();
    if (position < 0 || position + 1 > story->characterCount() - 1 || isLocked(story->findBlock(position))) return s;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return s;
    const QVector<Shape> shapes = readShapes(atom.raw);
    if (shapes.isEmpty() || shapes.first().kind != Shape::TextBox) return s;
    Model m;
    s.editable = parseDrawing(atom.raw, &m) && !m.graphic.contains("<wpg:wgp");
    s.box = true;
    s.chain = boxChainOf(atom.raw);
    const BoxContent content = boxContentOf(m.graphic);
    s.empty = content.begin < 0 || (content.simple && content.paragraphs.join(QString()).isEmpty() && content.paragraphs.size() <= 1);
    return s;
}

QSet<int> usedChainNumbers(const QVector<BoxAt> &boxes)
{
    QSet<int> used;
    for (const BoxAt &b : boxes) used.insert(b.chain.number);
    return used;
}

} // namespace

bool isLinkedTextBox(const WriteDoc &doc, int position)
{
    const BoxState s = boxStateAt(doc, position);
    if (!s.box || s.chain.number < 0) return false;
    if (s.chain.member) return true;
    for (const BoxAt &b : chainedBoxes(doc.story()))
        if (b.chain.member && b.chain.number == s.chain.number) return true;
    return false;
}

bool hasLinkedTextBoxAfter(const WriteDoc &doc, int position)
{
    const BoxState s = boxStateAt(doc, position);
    if (!s.box || s.chain.number < 0) return false;
    for (const BoxAt &b : chainedBoxes(doc.story()))
        if (b.chain.member && b.chain.number == s.chain.number && b.chain.seq > s.chain.seq) return true;
    return false;
}

bool canLinkTextBoxFrom(const WriteDoc &doc, int position)
{
    const BoxState a = boxStateAt(doc, position);
    if (!a.box || !a.editable || a.chain.number > kMostChainNumber || (a.chain.member && a.chain.seq >= flow::kMostLinkedBoxes - 1)) return false;
    if (a.chain.number < 0) return freeChainNumber(usedChainNumbers(chainedBoxes(doc.story()))) >= 0;
    return !hasLinkedTextBoxAfter(doc, position);
}

bool canLinkTextBoxes(const WriteDoc &doc, int from, int to)
{
    if (from == to || !canLinkTextBoxFrom(doc, from)) return false;
    const BoxState b = boxStateAt(doc, to);
    if (!b.box || !b.editable || b.chain.member || !b.empty) return false;
    if (b.chain.number >= 0 && isLinkedTextBox(doc, to)) return false;   // (the first of a chain of its own)
    return true;
}

PictureResult linkTextBoxes(WriteDoc &doc, int from, int to)
{
    if (!canLinkTextBoxes(doc, from, to)) return PictureResult::Refused;
    const BoxState a = boxStateAt(doc, from);
    const QVector<BoxAt> boxes = chainedBoxes(doc.story());
    const int number = a.chain.number >= 0 ? a.chain.number : freeChainNumber(usedChainNumbers(boxes));
    if (number < 0) return PictureResult::Refused;
    const int place = a.chain.member ? a.chain.seq + 1 : 1;
    const WriteDoc::StepGroup step(doc);
    bool ok = changePicture(doc, to, [&](Model &m) {
        const QByteArray now = boxAsMember(m.graphic, number, place);
        if (now == m.graphic) return false;
        m.graphic = now;
        return true;
    });
    if (ok && a.chain.number < 0) ok = changePicture(doc, from, [&](Model &m) {
        const QByteArray now = boxWithNumber(m.graphic, number);
        if (now == m.graphic) return false;
        m.graphic = now;
        return true;
    });
    if (!ok) {
        doc.undo();
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

bool unlinkTextBox(WriteDoc &doc, int position)
{
    const BoxState s = boxStateAt(doc, position);
    if (!s.box || s.chain.number < 0 || !s.editable) return false;
    QVector<int> after;
    for (const BoxAt &b : chainedBoxes(doc.story()))
        if (b.chain.member && b.chain.number == s.chain.number && b.chain.seq > s.chain.seq) after.push_back(b.position);
    if (after.isEmpty()) return false;
    const WriteDoc::StepGroup step(doc);
    bool ok = true;
    for (const int at : std::as_const(after))
        ok = ok && changePicture(doc, at, [&](Model &m) {
            const QByteArray now = boxAsPlain(m.graphic);
            if (now == m.graphic) return false;
            m.graphic = now;
            return true;
        });
    if (!ok) {
        doc.undo();
        return false;
    }
    return true;
}

void renumberPastedTextBoxChains(WriteDoc &doc, int from, int to)
{
    QTextDocument *story = doc.story();
    struct Pasted {
        int position;
        Inline atom;
        QTextCharFormat format;
        QByteArray raw;
    };
    QVector<Pasted> pasted;
    QSet<int> used;
    for (const BoxAt &b : chainedBoxes(story))
        if (b.position < from || b.position >= to) used.insert(b.chain.number);
    for (QTextBlock b = story->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (f.position() + f.length() <= from || f.position() >= to || !f.charFormat().hasProperty(prop::Atom)) continue;
            const QByteArray bytes = storedBytes(f.charFormat(), prop::Atom);
            if (!bytes.contains("xbx")) continue;
            Inline atom;
            if (!drawingAtomOf(f.charFormat(), &atom)) continue;
            for (int k = 0; k < f.length(); ++k)
                if (f.position() + k >= from && f.position() + k < to) pasted.push_back({f.position() + k, atom, f.charFormat(), atom.raw});
        }
    if (pasted.isEmpty()) return;
    QVector<QByteArray *> raws;
    for (Pasted &p : pasted) raws.push_back(&p.raw);
    if (!renumberPastedBoxChains(raws, used)) return;
    for (int i = int(pasted.size()) - 1; i >= 0; --i) {
        Pasted &p = pasted[i];
        if (p.raw == p.atom.raw) continue;
        p.atom.raw = p.raw;
        QTextCharFormat nf = p.format;
        setStored(nf, prop::Atom, packAtom(p.atom));
        nf.clearProperty(tp::InlineObject);
        nf.clearProperty(flow::fp::AnchorId);
        if (!doc.makeDrawnFormat(p.atom, &nf)) continue;
        QTextCursor t(story);
        t.setPosition(p.position);
        t.setPosition(p.position + 1, QTextCursor::KeepAnchor);
        t.setCharFormat(nf);
    }
    doc.keepObjectsForTheHistory();
}

bool setShapeFill(WriteDoc &doc, int position, const QString &rgb)
{
    const QByteArray color = cleanRgb(rgb);
    if (!rgb.isEmpty() && color.isEmpty()) return false;
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &) {
        const QByteArray now = color.isEmpty() ? QByteArray("<a:noFill/>") : solidFill(color), before = childRaw(*sp, SlotFill);
        // (A shape that has no fill of its own and takes it from its style is a different thing from one that says it has none.)
        if (before == now) return false;
        setSlot(sp, SlotFill, color.isEmpty() ? "noFill" : "solidFill", now);
        return true;
    });
}

bool setShapeLine(WriteDoc &doc, int position, const QString &rgb, double weight, const QString &dash)
{
    if (!std::isfinite(weight)) return false;
    const QByteArray color = cleanRgb(rgb);
    if (!rgb.isEmpty() && color.isEmpty()) return false;
    return changeSpPrOf(doc, position, false, [&](SpPr *sp, const Model &) {
        const QByteArray before = childRaw(*sp, SlotLine);
        const QByteArray now = lineElement(before, color, weight, dash);
        if (before == now) return false;
        setSlot(sp, SlotLine, "ln", now);
        return true;
    });
}

namespace {

// The line of a shape with its arrowheads set: the head end is the line's start, the tail end its end. An end that is already an arrowhead keeps the kind it has; the rest of the line stays.
QByteArray lineWithEnds(const QByteArray &old, bool atStart, bool atEnd)
{
    Attributes attrs;
    QByteArray before, head, tail, after;
    if (!old.isEmpty()) {
        attrs = attributesOf(old.left(old.indexOf('>') + 1));
        XmlTree t;
        if (t.parse("<x " + declarations() + ">" + old + "</x>", nullptr)) {
            const int ln = t.firstChild(t.root());
            for (int c = ln >= 0 ? t.firstChild(ln) : -1; c >= 0; c = t.next(c)) {
                const QByteArray name = t.localName(c);
                const bool none = t.attr(c, "type") == QLatin1String("none");
                if (name == "headEnd") head = none ? QByteArray() : t.raw(c);
                else if (name == "tailEnd") tail = none ? QByteArray() : t.raw(c);
                else if (name == "extLst") after += t.raw(c);
                else before += t.raw(c);
            }
        }
    }
    if (!atStart) head.clear();
    else if (head.isEmpty()) head = "<a:headEnd type=\"triangle\"/>";
    if (!atEnd) tail.clear();
    else if (tail.isEmpty()) tail = "<a:tailEnd type=\"triangle\"/>";
    return "<a:ln" + written(attrs) + ">" + before + head + tail + after + "</a:ln>";
}

// A solid fill with its color's alpha set (0 is none: the color is as it was before it was given an alpha); empty for a fill that is not one color.
QByteArray fillWithAlpha(const QByteArray &fill, double transparency)
{
    static const QRegularExpression alpha(QStringLiteral("<a:alpha\\b[^>]*/>|<a:alpha\\b[^>]*></a:alpha>"));
    static const QRegularExpression color(QStringLiteral("<a:(srgbClr|schemeClr|sysClr|prstClr|hslClr|scrgbClr)\\b([^>]*?)(/?)>"));
    if (!fill.startsWith("<a:solidFill")) return {};
    QString text = QString::fromUtf8(fill);
    text.remove(alpha);
    const QRegularExpressionMatch m = color.match(text);
    if (!m.hasMatch()) return {};
    if (transparency <= 0.0000005) return text.toUtf8();
    const qint64 val = qint64(std::llround((1.0 - std::clamp(transparency, 0.0, 1.0)) * 100000.0));
    const QString name = m.captured(1), amount = QStringLiteral("<a:alpha val=\"%1\"/>").arg(val);
    const QString now = m.captured(3).isEmpty() ? m.captured(0) + amount : QStringLiteral("<a:%1%2>%3</a:%1>").arg(name, m.captured(2), amount);
    text.replace(m.capturedStart(0), m.capturedLength(0), now);
    return text.toUtf8();
}

// The outline of a shape with one of its cap, join, compound type, or the transparency of its color set (each given as a value of the shared drawing model's Stroke); the rest of the line stays.
// The children keep the order the format asks for: fill, dash, join, line ends, then the rest.
struct LineChange {
    std::optional<Qt::PenCapStyle> cap;
    std::optional<Qt::PenJoinStyle> join;
    std::optional<int> compound;
    std::optional<double> transparency;
};

QByteArray lineWithChange(const QByteArray &old, const LineChange &c)
{
    Attributes attrs;
    QByteArray fill, dash, join, ends, after;
    if (!old.isEmpty()) {
        attrs = attributesOf(old.left(old.indexOf('>') + 1));
        XmlTree t;
        if (t.parse("<x " + declarations() + ">" + old + "</x>", nullptr)) {
            const int ln = t.firstChild(t.root());
            for (int k = ln >= 0 ? t.firstChild(ln) : -1; k >= 0; k = t.next(k)) {
                const QByteArray name = t.localName(k);
                if (name == "noFill" || name == "solidFill" || name == "gradFill" || name == "pattFill") fill += t.raw(k);
                else if (name == "prstDash" || name == "custDash") dash += t.raw(k);
                else if (name == "round" || name == "bevel" || name == "miter") join = t.raw(k);
                else if (name == "headEnd" || name == "tailEnd") ends += t.raw(k);
                else after += t.raw(k);
            }
        }
    }
    if (c.transparency) {
        fill = fillWithAlpha(fill, *c.transparency);
        if (fill.isEmpty()) return {};
    }
    if (c.cap) setAttribute(&attrs, "cap", quote(*c.cap == Qt::RoundCap ? "rnd" : *c.cap == Qt::SquareCap ? "sq" : "flat"));
    if (c.compound) {
        static const char *const names[] = {"sng", "dbl", "thickThin", "thinThick", "tri"};
        setAttribute(&attrs, "cmpd", quote(names[std::clamp(*c.compound, 0, 4)]));
    }
    if (c.join) join = *c.join == Qt::RoundJoin ? "<a:round/>" : *c.join == Qt::BevelJoin ? "<a:bevel/>" : "<a:miter lim=\"800000\"/>";
    return "<a:ln" + written(attrs) + ">" + fill + dash + join + ends + after + "</a:ln>";
}

bool changeShapeLine(WriteDoc &doc, int position, const LineChange &c)
{
    return changeSpPrOf(doc, position, false, [&](SpPr *sp, const Model &) {
        const QByteArray before = childRaw(*sp, SlotLine);
        if (before.contains("<a:noFill/>") && !before.contains("solidFill")) return false;   // (a shape with no line has no cap, join, or compound type to set)
        const QByteArray now = lineWithChange(before, c);
        if (now.isEmpty() || before == now) return false;
        setSlot(sp, SlotLine, "ln", now);
        return true;
    });
}

} // namespace

bool setShapeLineEnds(WriteDoc &doc, int position, bool atStart, bool atEnd)
{
    return changeSpPrOf(doc, position, false, [&](SpPr *sp, const Model &) {
        const QByteArray before = childRaw(*sp, SlotLine);
        if (before.contains("<a:noFill/>") && !before.contains("solidFill")) return false;   // (a shape with no line has no ends to draw)
        const QByteArray now = lineWithEnds(before, atStart, atEnd);
        if (before == now) return false;
        setSlot(sp, SlotLine, "ln", now);
        return true;
    });
}

bool setShapeLineTransparency(WriteDoc &doc, int position, double transparency)
{
    if (!std::isfinite(transparency)) return false;
    LineChange c;
    c.transparency = std::clamp(transparency, 0.0, 1.0);
    return changeShapeLine(doc, position, c);
}

bool setShapeLineCap(WriteDoc &doc, int position, Qt::PenCapStyle cap)
{
    LineChange c;
    c.cap = cap;
    return changeShapeLine(doc, position, c);
}

bool setShapeLineJoin(WriteDoc &doc, int position, Qt::PenJoinStyle join)
{
    LineChange c;
    c.join = join;
    return changeShapeLine(doc, position, c);
}

bool setShapeLineCompound(WriteDoc &doc, int position, int compound)
{
    if (compound < 0 || compound > 4) return false;
    LineChange c;
    c.compound = compound;
    return changeShapeLine(doc, position, c);
}

bool setShapeFillTransparency(WriteDoc &doc, int position, double transparency)
{
    if (!std::isfinite(transparency)) return false;
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &) {
        const QByteArray before = childRaw(*sp, SlotFill), now = fillWithAlpha(before, transparency);
        if (now.isEmpty() || before == now) return false;
        setSlot(sp, SlotFill, "solidFill", now);
        return true;
    });
}

PictureResult setShapePictureFill(WriteDoc &doc, int position, const QByteArray &bytes)
{
    Prepared p;
    if (const PictureResult r = prepare(bytes, &p); r != PictureResult::Ok) return r;
    // (Only a plain shape or text box takes a picture fill; the check comes before the picture is kept.)
    {
        Inline atom;
        Model m;
        if (!drawingAtomOf(formatAfter(doc.pictureStory(), position), &atom) || !parseDrawing(atom.raw, &m) || !m.graphic.contains("wsp") || m.graphic.contains("<pic:pic") || m.graphic.contains("<wpg:wgp")) return PictureResult::Refused;
    }
    // (A shape of a header or footer keeps its picture with that part, as the pictures of its words are kept.)
    const bool inSide = doc.pictureStory() != doc.story() && doc.isHeaderFooterStory(doc.pictureStory());
    const QString part = inSide ? doc.partOfPictureAt(doc.pictureStory(), position) : QString();
    bool added = false;
    const QString rid = doc.addPartMedia(part, p.bytes, p.extension, p.contentType, &added);
    if (added && doc.mediaBytes() > doc.mediaLimit) {
        doc.removePartMedia(part, rid);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The pictures in this document are as large together as JeffWrite puts in one, so this one is not added.");
        return PictureResult::TooLarge;
    }
    const bool changed = changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &) {
        setSlot(sp, SlotFill, "blipFill", "<a:blipFill rotWithShape=\"1\"><a:blip r:embed=\"" + rid.toUtf8() + "\"/><a:stretch><a:fillRect/></a:stretch></a:blipFill>");
        return true;
    });
    if (!changed) {
        if (added) doc.removePartMedia(part, rid);
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

// ---- Text Art

namespace {

QByteArray rgbOf(const ColorRef &c, const QByteArray &fallback)
{
    const QColor q = c.rgbValue();
    return q.isValid() ? q.name(QColor::HexRgb).mid(1).toUpper().toLatin1() : fallback;
}

// The graphic of a text art box of this size: its words in the style's letters (a run of the style's font, fill, and outline), and the warp the text is bent into.
QByteArray textArtGraphic(const TextArtSpec &spec, qint64 cx, qint64 cy)
{
    const TextArtStyle *style = nullptr;
    for (const TextArtStyle &st : textArtStyles())
        if (st.id == spec.styleId) style = &st;
    TextArtStyle plain;
    if (!style) {
        for (const TextArtStyle &st : textArtStyles())
            if (!style && st.id == QLatin1String("plain")) style = &st;
        if (!style) style = textArtStyles().isEmpty() ? &plain : &textArtStyles().first();
    }
    auto n = [](qint64 v) { return QByteArray::number(v); };
    const Fill &f = style->fill;
    const QByteArray fill = rgbOf(f.type == Fill::Gradient && !f.stops.isEmpty() ? f.stops.first().color : f.color, "1F1F1F");
    const bool outlined = !style->stroke.isNone() && style->stroke.width > 0;
    const QByteArray outline = rgbOf(style->stroke.color, fill);
    const qint64 half = qint64(std::llround(std::clamp(spec.size, 6.0, 400.0) * 2));
    const QString font = style->font.isEmpty() ? QStringLiteral("Archivo Black") : style->font;
    const QByteArray face = attribute(font, 80);
    QByteArray rPr = "<w:rPr><w:rFonts w:ascii=\"" + face + "\" w:hAnsi=\"" + face + "\" w:cs=\"" + face + "\"/>";
    if (style->bold) rPr += "<w:b/><w:bCs/>";
    if (style->italic) rPr += "<w:i/><w:iCs/>";
    rPr += "<w:color w:val=\"" + fill + "\"/><w:sz w:val=\"" + n(half) + "\"/><w:szCs w:val=\"" + n(half) + "\"/>";
    if (outlined)
        rPr += "<w14:textOutline w14:w=\"" + n(qint64(std::llround(std::clamp(style->stroke.width, 0.25, 20.0) * kEmuPerPoint))) + "\" w14:cap=\"flat\" w14:cmpd=\"sng\" w14:algn=\"ctr\"><w14:solidFill><w14:srgbClr w14:val=\"" +
               outline + "\"/></w14:solidFill><w14:prstDash w14:val=\"solid\"/><w14:round/></w14:textOutline>";
    rPr += "<w14:textFill><w14:solidFill><w14:srgbClr w14:val=\"" + fill + "\"/></w14:solidFill></w14:textFill></w:rPr>";
    QByteArray content = "<w:txbxContent>";
    const QStringList lines = (spec.text.isEmpty() ? QStringLiteral("Your Text Here") : spec.text).split(QLatin1Char('\n'));
    for (const QString &line : lines) content += "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr><w:r>" + rPr + "<w:t xml:space=\"preserve\">" + attribute(line, 400) + "</w:t></w:r></w:p>";
    content += "</w:txbxContent>";
    const QString transform = spec.warp.isEmpty() ? style->transform : spec.warp;
    QByteArray g = "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr txBox=\"1\"/>";
    g += "<wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(cx) + "\" cy=\"" + n(cy) + "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/><a:ln><a:noFill/></a:ln></wps:spPr>";
    g += "<wps:txbx>" + content + "</wps:txbx>";
    g += "<wps:bodyPr rot=\"0\" vert=\"horz\" wrap=\"none\" lIns=\"0\" tIns=\"0\" rIns=\"0\" bIns=\"0\" fromWordArt=\"1\" anchor=\"ctr\" anchorCtr=\"0\"><a:prstTxWarp prst=\"" +
         office::textWarpPreset(transform).toLatin1() + "\"><a:avLst/></a:prstTxWarp><a:noAutofit/></wps:bodyPr>";
    return g + "</wps:wsp></a:graphicData></a:graphic>";
}

} // namespace

PictureResult insertTextArt(WriteDoc &doc, QTextCursor &c, const TextArtSpec &spec, PictureWrap wrap)
{
    const double size = std::clamp(spec.size, 6.0, 400.0);
    // (About the width of its words, a little more than the letters take; a line of it is as high as its size and a half.)
    const QStringList lines = (spec.text.isEmpty() ? QStringLiteral("Your Text Here") : spec.text).split(QLatin1Char('\n'));
    int longest = 1;
    for (const QString &line : lines) longest = std::max<int>(longest, int(line.size()));
    const double width = std::clamp(longest * size * 0.62 + size, 30.0, 468.0), height = std::clamp(lines.size() * size * 1.5, 20.0, 600.0);
    TextArtSpec made = spec;
    made.size = size;
    const QSizeF box(width, height);
    return insertShapeGraphic(doc, c, textArtGraphic(made, emuOf(box.width()), emuOf(box.height())), box.width(), box.height(), wrap, QStringLiteral("Text Art"), true);
}

std::optional<TextArtSpec> textArtAt(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return std::nullopt;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return std::nullopt;
    const QVector<Shape> shapes = readShapes(atom.raw);
    if (shapes.isEmpty() || shapes.first().wsp.contains("<wpg:wgp")) return std::nullopt;
    const ItemPtr item = textArtItem(shapes.first());
    if (!item || item->type() != ItemType::TextArt) return std::nullopt;
    const auto *art = static_cast<const TextArtItem *>(item.get());
    TextArtSpec spec;
    spec.text = art->text;
    spec.warp = art->transform_;
    spec.size = art->size;
    return spec;
}

bool setTextArtStyle(WriteDoc &doc, int position, const QString &styleId)
{
    const std::optional<TextArtSpec> now = textArtAt(doc, position);
    bool known = false;
    for (const TextArtStyle &st : textArtStyles()) known = known || st.id == styleId;
    if (!now || !known) return false;
    return changePicture(doc, position, [&](Model &m) {
        TextArtSpec spec = *now;
        spec.styleId = styleId;
        const QByteArray graphic = textArtGraphic(spec, m.cx, m.cy);
        if (graphic == m.graphic) return false;
        m.graphic = graphic;
        return true;
    });
}

bool setTextArtWarp(WriteDoc &doc, int position, const QString &transform)
{
    const std::optional<TextArtSpec> now = textArtAt(doc, position);
    bool known = false;
    for (const TextArtTransform &t : textArtTransforms()) known = known || t.id == transform;
    if (!now || !known) return false;
    return changePicture(doc, position, [&](Model &m) {
        static const QRegularExpression warp(QStringLiteral("<a:prstTxWarp prst=\"[A-Za-z0-9]*\""));
        QString text = QString::fromUtf8(m.graphic);
        const QRegularExpressionMatch found = warp.match(text);
        const QString now = QStringLiteral("<a:prstTxWarp prst=\"%1\"").arg(office::textWarpPreset(transform));
        if (!found.hasMatch() || found.captured() == now) return false;
        text.replace(found.capturedStart(), found.capturedLength(), now);
        m.graphic = text.toUtf8();
        return true;
    });
}

bool setShapeRotation(WriteDoc &doc, int position, double degrees)
{
    if (!std::isfinite(degrees)) return false;
    double turn = std::fmod(degrees, 360.0);
    if (turn < 0) turn += 360;
    const qint64 rot = qint64(std::llround(turn * 60000.0)) % 21600000;
    return changeSpPrOf(doc, position, false, [&](SpPr *sp, const Model &m) {
        if (m.graphic.contains("chart")) return false;
        for (SpPr::Child &child : sp->children) {
            if (child.slot != SlotXfrm) continue;
            const qsizetype gt = child.raw.indexOf('>');
            if (gt < 0) return false;
            Attributes decls;
            Attributes attrs = attributesOf(child.raw.left(gt + 1), &decls);
            if (attributeValue(attrs, "rot").toLongLong() == rot) return false;
            if (rot == 0) removeAttribute(&attrs, "rot");
            else setAttribute(&attrs, "rot", quote(QByteArray::number(rot)));
            // The start tag again, with its name as it was written and the namespaces it declares itself.
            qsizetype nameEnd = 1;
            while (nameEnd < child.raw.size() && child.raw[nameEnd] != ' ' && child.raw[nameEnd] != '>' && child.raw[nameEnd] != '/') ++nameEnd;
            QByteArray start = "<" + child.raw.mid(1, nameEnd - 1);
            for (const auto &d : decls) start += " " + d.first + "=" + d.second;
            start += written(attrs) + (child.raw[gt - 1] == '/' ? "/>" : ">");
            child.raw = start + child.raw.mid(gt + 1);
            return true;
        }
        return false;
    });
}

int objectIdAt(const WriteDoc &doc, int position)
{
    Inline atom;
    Model m;
    const QTextDocument *story = doc.story();
    if (position < 0 || position + 1 > story->characterCount() - 1) return 0;
    if (!drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return 0;
    return attributeValue(m.docPr, "id").toInt();
}

QVector<int> objectPositionsOfIds(WriteDoc &doc, const QVector<int> &ids)
{
    QVector<int> out(ids.size(), -1);
    if (ids.isEmpty()) return out;
    for (int i = 0; i < ids.size(); ++i)
        if (ids.indexOf(ids[i]) != i) return out;   // (two of them with one number: there is no telling which is which)
    QTextDocument *story = doc.story();
    const int end = story->characterCount() - 1;
    QVector<int> where(ids.size(), -1);
    for (int p = 0; p < end; ++p) {
        if (story->characterAt(p) != QChar::ObjectReplacementCharacter) continue;
        const int id = objectIdAt(doc, p);
        const qsizetype k = id > 0 ? ids.indexOf(id) : -1;
        if (k < 0) continue;
        if (where[k] >= 0) return out;   // (two objects with this number: the numbers are no use)
        where[k] = p;
    }
    return where;
}

bool setShapeGradient(WriteDoc &doc, int position, const QString &from, const QString &to, double angle)
{
    const QByteArray a = cleanRgb(from), b = cleanRgb(to);
    if (a.isEmpty() || b.isEmpty() || !std::isfinite(angle)) return false;
    double turn = std::fmod(angle, 360.0);
    if (turn < 0) turn += 360;
    const qint64 ang = qint64(std::llround(turn * 60000.0)) % 21600000;
    const QByteArray now = "<a:gradFill rotWithShape=\"1\"><a:gsLst><a:gs pos=\"0\"><a:srgbClr val=\"" + a + "\"/></a:gs><a:gs pos=\"100000\"><a:srgbClr val=\"" + b +
                           "\"/></a:gs></a:gsLst><a:lin ang=\"" + QByteArray::number(ang) + "\" scaled=\"0\"/></a:gradFill>";
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &) {
        if (childRaw(*sp, SlotFill) == now) return false;
        setSlot(sp, SlotFill, "gradFill", now);
        return true;
    });
}

bool setPictureCropShape(WriteDoc &doc, int position, const QString &preset)
{
    bool known = preset == QLatin1String("rect");
    for (const ShapeGroup &g : shapeGallery()) known = known || (g.presets.contains(preset) && g.name != QLatin1String("Lines"));
    if (!known) return false;
    return changeSpPrOf(doc, position, false, [&](SpPr *sp, const Model &m) {
        if (!m.graphic.contains("blip") || m.graphic.contains("wsp")) return false;
        const QByteArray now = geometryElement(preset), before = childRaw(*sp, SlotGeometry);
        if (before == now) return false;
        setSlot(sp, SlotGeometry, "prstGeom", now);
        return true;
    });
}

namespace {

// A picture (not a shape, a text box, or a group) of a drawing: one that Picture Styles and Picture Effects change.
bool isBlipPicture(const QByteArray &graphic) { return graphic.contains("blip") && !graphic.contains("wsp") && !graphic.contains("wpg"); }

const QRegularExpression &declaredPrefixes()
{
    static const QRegularExpression declared(QStringLiteral(" xmlns(:[A-Za-z0-9]+)?=\"[^\"]*\""));
    return declared;
}

// The order of the children of an effect list, as the standard gives them.
int effectRank(const QByteArray &local)
{
    static const QByteArray order[] = {"blur", "fillOverlay", "glow", "innerShdw", "outerShdw", "prstShdw", "reflection", "softEdge"};
    for (int i = 0; i < 8; ++i)
        if (local == order[i]) return i;
    return 8;
}

bool isMenuEffect(const QByteArray &local) { return local == "glow" || local == "innerShdw" || local == "outerShdw" || local == "reflection" || local == "softEdge"; }

// The effect list with the kinds the menus set (a shadow, glow, reflection, and soft edges) taken from `old` and those of `made` put in; any other effect `old` had (a blur, a
// fill overlay, a preset shadow) stays. Empty when none is left, unless `keepEmpty` (the effects were the shape's style's: a list with nothing in it is what takes them off).
QByteArray mergedEffectList(const QByteArray &old, const QByteArray &made, bool keepEmpty = false)
{
    struct Kid {
        int rank;
        QByteArray raw;
    };
    QVector<Kid> kids;
    auto take = [&](const QByteArray &list, bool menuKinds) {
        if (list.isEmpty()) return;
        XmlTree t;
        if (!t.parse("<x " + declarations() + ">" + list + "</x>", nullptr)) return;
        const int root = t.firstChild(t.root());
        for (int c = root >= 0 ? t.firstChild(root) : -1; c >= 0; c = t.next(c))
            if (isMenuEffect(t.localName(c)) == menuKinds) kids.push_back({effectRank(t.localName(c)), QString::fromUtf8(t.raw(c)).remove(declaredPrefixes()).toUtf8()});
    };
    take(old, false);
    take(made, true);
    if (kids.isEmpty()) return keepEmpty ? QByteArray("<a:effectLst/>") : QByteArray();
    std::stable_sort(kids.begin(), kids.end(), [](const Kid &a, const Kid &b) { return a.rank < b.rank; });
    QByteArray out = "<a:effectLst>";
    for (const Kid &k : kids) out += k.raw;
    return out + "</a:effectLst>";
}

// The effects the shape properties' effect list, scene, and solid hold, as the shared reader reads them. With no list of its own, a shape has the effects its style (`style`, the shape's
// style element) takes from the theme, the ones the drawing shows.
Effects effectsOf(const QByteArray &list, const QByteArray &scene, const QByteArray &solid, const office::Theme *theme, const QByteArray &style = QByteArray())
{
    QDomDocument dom;
    if (!office::parseXml("<x " + declarations() + "><a:spPr>" + list + scene + solid + "</a:spPr>" + style + "</x>", &dom)) return Effects();
    office::DrawingContext ctx;
    QDomDocument themeDoc;
    if (theme) {
        ctx.theme = *theme;
        if (!style.isEmpty() && !theme->xml.isEmpty() && office::parseXml(theme->xml, &themeDoc))
            for (QDomElement e = themeDoc.documentElement().firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
                if (e.localName() == QLatin1String("themeElements"))
                    for (QDomElement f = e.firstChildElement(); !f.isNull(); f = f.nextSiblingElement())
                        if (f.localName() == QLatin1String("fmtScheme")) ctx.formats = f;
    }
    const QDomElement spPr = dom.documentElement().firstChildElement();
    return office::readEffects(spPr, spPr.nextSiblingElement(), ctx);
}

// The shape's style element (wps:style) as written, or empty.
QByteArray styleOf(const QByteArray &graphic, const SpPr &sp)
{
    const QByteArray open = "<" + sp.prefix + "style", close = "</" + sp.prefix + "style>";
    const qsizetype from = graphic.indexOf(open);
    if (from < 0) return {};
    const qsizetype to = graphic.indexOf(close, from);
    return to < 0 ? QByteArray() : graphic.mid(from, to + close.size() - from);
}

// Whether two sets of effects differ in the flat ones (a shadow, glow, reflection, and soft edges), and in the 3-D ones (a bevel and a turn in space).
bool flatEffectsDiffer(Effects a, Effects b)
{
    a.bevel = b.bevel = BevelFx();
    a.rot3d = b.rot3d = Rotation3D();
    return a.toJson() != b.toJson();
}
bool bevelDiffers(const Effects &a, const Effects &b) { return a.bevel.type != b.bevel.type || a.bevel.width != b.bevel.width || a.bevel.height != b.bevel.height; }
bool turnDiffers(const Effects &a, const Effects &b) { return a.rot3d.x != b.rot3d.x || a.rot3d.y != b.rot3d.y || a.rot3d.perspective != b.rot3d.perspective; }

// Puts the effects that changed from `was` in the shape properties: the effect list (with what else it held) for the flat ones, the scene for a turn, and the solid for a bevel. What did
// not change stays as the file had it: a bevel put in or taken off leaves the file's camera and light as they are (a bevel needs a scene, so one is made only where there is none).
bool putEffects(SpPr *sp, WriteDoc &doc, const Effects &fx, const Effects &was, bool fromStyle = false)
{
    const office::EffectElements made = office::writeEffectElements(fx, doc.flow().env.colors);
    bool changed = false;
    if (flatEffectsDiffer(fx, was)) {
        const QByteArray list = childRaw(*sp, SlotEffects), newList = mergedEffectList(list, made.list, fromStyle);
        if (newList != list) {
            setSlot(sp, SlotEffects, "effectLst", newList);
            changed = true;
        }
    }
    if (turnDiffers(fx, was)) {
        // (A turn taken off with a bevel still there leaves the scene the bevel needs, with the flat camera.)
        const QByteArray scene = made.scene;
        if (childRaw(*sp, SlotScene) != scene) {
            setSlot(sp, SlotScene, "scene3d", scene);
            changed = true;
        }
    }
    if (bevelDiffers(fx, was)) {
        if (childRaw(*sp, SlotSolid3d) != made.solid) {
            setSlot(sp, SlotSolid3d, "sp3d", made.solid);
            changed = true;
        }
        if (childRaw(*sp, SlotScene).isEmpty() && !made.scene.isEmpty()) {
            setSlot(sp, SlotScene, "scene3d", made.scene);
            changed = true;
        }
    }
    return changed;
}

QByteArray strokeLine(const QByteArray &old, const Stroke &stroke, const ColorScheme &colors)
{
    const QColor c = stroke.isNone() ? QColor() : stroke.color.resolve(colors);
    if (!c.isValid() || stroke.width <= 0) return "<a:ln><a:noFill/></a:ln>";
    return lineElement(old, c.name(QColor::HexRgb).mid(1).toUpper().toLatin1(), stroke.width, dashNames().value(int(stroke.dash), QStringLiteral("solid")));
}

} // namespace

bool setPictureStyle(WriteDoc &doc, int position, int style)
{
    PictureItem look;
    if (!applyPictureStyle(&look, style)) return false;
    return changeSpPrOf(doc, position, false, [&](SpPr *sp, const Model &m) {
        if (!isBlipPicture(m.graphic)) return false;
        bool changed = false;
        const QString preset = office::presetForShape(look.maskShape).isEmpty() ? QStringLiteral("rect") : office::presetForShape(look.maskShape);
        const QByteArray geometry = geometryElement(preset);
        if (childRaw(*sp, SlotGeometry) != geometry) {
            setSlot(sp, SlotGeometry, "prstGeom", geometry);
            changed = true;
        }
        const QByteArray oldLine = childRaw(*sp, SlotLine);
        QByteArray line = strokeLine(oldLine, look.stroke, doc.flow().env.colors);
        // (A double line is a compound line of the drawing format; any other line the old one had is a single one.)
        static const QRegularExpression compound(QStringLiteral(" cmpd=\"[a-zA-Z]*\""));
        line = QString::fromUtf8(line).remove(compound).toUtf8();
        if (look.stroke.compound == Stroke::Double && line.startsWith("<a:ln") && !line.startsWith("<a:ln>") ) line.replace(0, 5, "<a:ln cmpd=\"dbl\"");
        else if (look.stroke.compound == Stroke::Double && line.startsWith("<a:ln>")) line.replace(0, 6, "<a:ln cmpd=\"dbl\">");
        // (A style with no border leaves a picture that has none as it is, and takes any other off.)
        const bool noneNow = oldLine.isEmpty() || (oldLine.contains("<a:noFill/>") && !oldLine.contains("solidFill"));
        if (look.stroke.isNone() || look.stroke.width <= 0) {
            if (!noneNow) {
                setSlot(sp, SlotLine, "ln", QByteArray());
                changed = true;
            }
        } else if (line != oldLine) {
            setSlot(sp, SlotLine, "ln", line);
            changed = true;
        }
        const Effects was = effectsOf(childRaw(*sp, SlotEffects), childRaw(*sp, SlotScene), childRaw(*sp, SlotSolid3d), doc.theme());
        // (A style takes the picture's effects off and puts its own: what the style does not have is gone.)
        Effects now = look.fx;
        return putEffects(sp, doc, now, was) || changed;
    });
}

namespace {

// A shape that is a line or a connector (the shapes a look only colors).
bool isLineGraphic(const QByteArray &graphic)
{
    static const QRegularExpression lines(QStringLiteral("prst=\"(line|straightConnector1|bentConnector[0-9]|curvedConnector[0-9])\""));
    return graphic.contains("<wps:cNvCnPr") || lines.match(QString::fromUtf8(graphic)).hasMatch();
}

// The color of a look in a drawing: a color of the theme (by its name, made lighter or darker as lumMod and lumOff) when the document has a theme, so that it follows the theme when that is
// changed; any other color, and any color of a document with no theme, as the color it comes to. `inside` goes in the color element (its transparency).
QByteArray lookColor(const ColorRef &c, const WriteDoc &doc, const QByteArray &inside = QByteArray())
{
    if (c.kind() == ColorRef::Scheme && doc.theme() && c.slot() >= Main && c.slot() <= Followed) {
        static const char *const names[] = {"tx1", "accent1", "accent2", "accent3", "accent4", "accent5", "hlink", "folHlink"};
        QByteArray mods;
        const int kept = c.lighten() > 0 ? 100 - c.lighten() : c.darken() > 0 ? 100 - c.darken() : 100;
        if (kept != 100) mods += "<a:lumMod val=\"" + QByteArray::number(kept * 1000) + "\"/>";
        if (c.lighten() > 0) mods += "<a:lumOff val=\"" + QByteArray::number(c.lighten() * 1000) + "\"/>";
        return "<a:schemeClr val=\"" + QByteArray(names[c.slot()]) + "\">" + mods + inside + "</a:schemeClr>";
    }
    const QByteArray hex = c.resolve(doc.flow().env.colors).name(QColor::HexRgb).mid(1).toUpper().toLatin1();
    return "<a:srgbClr val=\"" + hex + "\">" + inside + "</a:srgbClr>";
}

// The line of a shape with a look's color (a none color: no line), and with the look's weight and compound when `weight` is above 0; all else the old line had stays: its dash, arrowheads, caps,
// and joins, and the transparency of its color.
QByteArray lineWithLook(const QByteArray &old, const ColorRef &color, const WriteDoc &doc, double weight, bool compound)
{
    Attributes attrs;
    QByteArray tail, alpha;
    if (!old.isEmpty()) {
        attrs = attributesOf(old.left(old.indexOf('>') + 1));
        XmlTree t;
        if (t.parse("<x " + declarations() + ">" + old + "</x>", nullptr)) {
            const int ln = t.firstChild(t.root());
            for (int c = ln >= 0 ? t.firstChild(ln) : -1; c >= 0; c = t.next(c)) {
                const QByteArray name = t.localName(c);
                if (name == "solidFill") {
                    static const QRegularExpression a(QStringLiteral("<a:alpha val=\"[0-9]+\"/>"));
                    const auto m = a.match(QString::fromUtf8(t.raw(c)));
                    if (m.hasMatch()) alpha = m.captured().toUtf8();
                } else if (name != "noFill" && name != "gradFill" && name != "pattFill") {
                    tail += t.raw(c);
                }
            }
        }
    }
    if (weight > 0) setAttribute(&attrs, "w", quote(QByteArray::number(qint64(std::llround(std::clamp(weight, 0.25, 100.0) * kEmuPerPoint)))));
    QByteArray head = written(attrs);
    static const QRegularExpression cmpd(QStringLiteral(" cmpd=\"[a-zA-Z]*\""));
    if (weight > 0) head = QString::fromUtf8(head).remove(cmpd).toUtf8() + (compound ? " cmpd=\"dbl\"" : "");
    const QByteArray fill = color.isNone() ? QByteArray("<a:noFill/>") : "<a:solidFill>" + lookColor(color, doc, alpha) + "</a:solidFill>";
    return "<a:ln" + head + ">" + fill + tail + "</a:ln>";
}

} // namespace

QColor shapeLookShade(const QColor &base, int lighten, int darken)
{
    const QColor hsl = base.toHsl();
    const double kept = lighten > 0 ? 1 - lighten / 100.0 : darken > 0 ? 1 - darken / 100.0 : 1;
    const double l = std::clamp(hsl.lightnessF() * kept + std::max(0, lighten) / 100.0, 0.0, 1.0);
    return QColor::fromHslF(hsl.hslHueF() < 0 ? 0 : hsl.hslHueF(), hsl.hslSaturationF(), l);
}

ColorScheme shapeLookColors(const WriteDoc &doc)
{
    ColorScheme colors = doc.flow().env.colors;
    if (const office::Theme *t = doc.theme()) {
        colors.c[Main] = t->colors[office::Theme::Dark1];
        colors.c[Accent1] = t->colors[office::Theme::Accent1];
        colors.c[Accent2] = t->colors[office::Theme::Accent2];
        colors.c[Accent3] = t->colors[office::Theme::Accent3];
        colors.c[Accent4] = t->colors[office::Theme::Accent4];
        colors.c[Accent5] = t->colors[office::Theme::Accent5];
        colors.shade = &shapeLookShade;
    }
    return colors;
}

bool setShapeStyle(WriteDoc &doc, int position, int row, int slot)
{
    if (row < 0 || row >= 6 || slot < 0 || slot >= 6) return false;
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &m) {
        const ShapeStyleEdit edit = shapeStyleEdit(row, slot, isLineGraphic(m.graphic) ? StyledItem::Line : StyledItem::Shape);
        bool changed = false;
        if (edit.fill) {
            const Fill &fill = edit.fillValue;
            QByteArray fillXml = "<a:noFill/>", fillName = "noFill";
            if (fill.type == Fill::Solid && !fill.color.isNone()) {
                fillXml = "<a:solidFill>" + lookColor(fill.color, doc) + "</a:solidFill>";
                fillName = "solidFill";
            } else if (fill.type == Fill::Gradient) {
                double turn = std::fmod(fill.angle, 360.0);
                if (turn < 0) turn += 360;
                fillXml = "<a:gradFill rotWithShape=\"1\"><a:gsLst><a:gs pos=\"0\">" + lookColor(fill.color, doc) + "</a:gs><a:gs pos=\"100000\">" + lookColor(fill.color2, doc) +
                          "</a:gs></a:gsLst><a:lin ang=\"" + QByteArray::number(qint64(std::llround(turn * 60000.0)) % 21600000) + "\" scaled=\"0\"/></a:gradFill>";
                fillName = "gradFill";
            }
            if (childRaw(*sp, SlotFill) != fillXml) {
                setSlot(sp, SlotFill, fillName.constData(), fillXml);
                changed = true;
            }
        }
        if (edit.outline) {
            const QByteArray oldLine = childRaw(*sp, SlotLine);
            const bool noneNow = oldLine.isEmpty() || (oldLine.contains("<a:noFill/>") && !oldLine.contains("solidFill"));
            if (!(edit.outlineNone && noneNow)) {
                const QByteArray line = lineWithLook(oldLine, edit.outlineNone ? ColorRef() : edit.outlineColor, doc, edit.outlineShape && !edit.outlineNone ? edit.outlineWidth : 0,
                                                     edit.compound == Stroke::Double);
                if (line != oldLine) {
                    setSlot(sp, SlotLine, "ln", line);
                    changed = true;
                }
            }
        }
        if (edit.shadow) {
            const Effects was = effectsOf(childRaw(*sp, SlotEffects), childRaw(*sp, SlotScene), childRaw(*sp, SlotSolid3d), doc.theme());
            Effects now = was;
            applyShapeStyleEdit(edit, nullptr, nullptr, &now);
            changed = putEffects(sp, doc, now, was) || changed;
        }
        return changed;
    });
}

bool setShapeStyles(WriteDoc &doc, const QVector<int> &positions, int row, int slot)
{
    const WriteDoc::StepGroup step(doc);
    bool changed = false;
    for (const int p : positions) changed = setShapeStyle(doc, p, row, slot) || changed;
    return changed;
}

bool setPictureEffects(WriteDoc &doc, int position, const std::function<void(Effects &)> &change)
{
    return changeSpPrOf(doc, position, false, [&](SpPr *sp, const Model &m) {
        if (!isBlipPicture(m.graphic)) return false;
        const QByteArray list = childRaw(*sp, SlotEffects), scene = childRaw(*sp, SlotScene), solid = childRaw(*sp, SlotSolid3d);
        Effects fx = effectsOf(list, scene, solid, doc.theme());
        const QJsonObject before = fx.toJson();
        const Effects was = fx;
        change(fx);
        if (fx.toJson() == before) return false;
        return putEffects(sp, doc, fx, was);
    });
}

bool setShapeEffects(WriteDoc &doc, int position, const std::function<void(Effects &)> &change)
{
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &m) {
        // (With no list of its own the shape has the effects its style gives: "No Shadow" turns off such a shadow, and a change of one kind keeps the others.)
        const bool ownList = !childRaw(*sp, SlotEffects).isEmpty();
        Effects fx = effectsOf(childRaw(*sp, SlotEffects), childRaw(*sp, SlotScene), childRaw(*sp, SlotSolid3d), doc.theme(), ownList ? QByteArray() : styleOf(m.graphic, *sp));
        const QJsonObject before = fx.toJson();
        const Effects was = fx;
        // (Where the style gives effects, a list with nothing in it is what keeps them off.)
        static const QRegularExpression gives(QStringLiteral("<a:effectRef[^>]*idx=\"([1-9][0-9]*)\""));
        const bool styleGives = gives.match(QString::fromUtf8(styleOf(m.graphic, *sp))).hasMatch();
        change(fx);
        if (fx.toJson() == before) return false;
        return putEffects(sp, doc, fx, was, styleGives);
    });
}

bool alignObject(WriteDoc &doc, int position, ObjectAlign align, bool toPage)
{
    return changePicture(doc, position, [&](Model &m) {
        const bool across = align == ObjectAlign::Left || align == ObjectAlign::Center || align == ObjectAlign::Right;
        const char *word = align == ObjectAlign::Left ? "left" : align == ObjectAlign::Right ? "right" : align == ObjectAlign::Top ? "top" : align == ObjectAlign::Bottom ? "bottom" : "center";
        const QByteArray element = across ? "positionH" : "positionV";
        const QByteArray now = "<wp:" + element + " relativeFrom=\"" + (toPage ? "page" : "margin") + "\"><wp:align>" + word + "</wp:align></wp:" + element + ">";
        QByteArray &place = across ? m.posH : m.posV;
        const bool wasFloating = m.floating;
        // (What the file had is compared without the declarations of prefixes that reading it made whole with.)
        static const QRegularExpression declared(QStringLiteral(" xmlns(:[A-Za-z0-9]+)?=\"[^\"]*\""));
        if (wasFloating && QString::fromUtf8(place).remove(declared).toUtf8() == now) return false;
        if (!wasFloating) {
            m.floating = true;
            m.distL = m.distR = m.distT = m.distB = 0;
            m.wrap = PictureWrap::InFrontOfText;
            m.relativeHeight = 251658240;
        }
        place = now;
        return true;
    });
}

namespace {

// One axis of an object's place, as the file words it: what it is measured from, and either a word (left, center, right, inside, outside; top, center, bottom) or an offset in EMU.
struct AxisPlace {
    QString from;
    QString align;
    double offset = 0;   // points
    bool known = true;   // false where the element holds neither a word nor an offset this reads (a share of the page, say)
};

AxisPlace axisPlaceOf(const QByteArray &raw, const char *defaultFrom)
{
    static const QRegularExpression from(QStringLiteral("relativeFrom=\"([^\"]*)\"")), align(QStringLiteral("<(?:[A-Za-z0-9_.-]+:)?align>\\s*([A-Za-z]+)\\s*<")),
        offset(QStringLiteral("<(?:[A-Za-z0-9_.-]+:)?posOffset>\\s*(-?[0-9]{1,12})\\s*<"));
    const QString text = QString::fromUtf8(raw);
    AxisPlace out;
    out.from = QLatin1String(defaultFrom);
    if (const auto m = from.match(text); m.hasMatch()) out.from = m.captured(1);
    if (const auto m = align.match(text); m.hasMatch()) out.align = m.captured(1);
    else if (const auto m2 = offset.match(text); m2.hasMatch()) out.offset = std::clamp(m2.captured(1).toDouble() / kEmuPerPoint, -kMostPictureOffset, kMostPictureOffset);
    else out.known = raw.trimmed().isEmpty();
    return out;
}

QByteArray axisPlaceXml(const char *element, const AxisPlace &p)
{
    const QByteArray from = p.from.toUtf8();
    QByteArray inner;
    if (!p.align.isEmpty()) inner = "<wp:align>" + p.align.toUtf8() + "</wp:align>";
    else inner = "<wp:posOffset>" + QByteArray::number(qint64(std::llround(std::clamp(p.offset, -kMostPictureOffset, kMostPictureOffset) * kEmuPerPoint))) + "</wp:posOffset>";
    return "<wp:" + QByteArray(element) + " relativeFrom=\"" + from + "\">" + inner + "</wp:" + QByteArray(element) + ">";
}

bool flagOn(const Attributes &flags, const char *name, bool fallback)
{
    const QByteArray v = attributeValue(flags, name);
    if (v.isEmpty()) return fallback;
    return v == "1" || v == "true";
}

void setFlag(Attributes *flags, const char *name, bool on)
{
    const QByteArray value = quote(on ? "1" : "0");
    for (auto &a : *flags)
        if (a.first == name) {
            a.second = value;
            return;
        }
    flags->push_back({name, value});
}

// The places the standard names a place may be measured from, across and down; one outside them is kept as the file has it.
bool sameAxis(const AxisPlace &a, const AxisPlace &b) { return a.from == b.from && a.align == b.align && std::abs(a.offset - b.offset) < 0.0005; }

}

bool picturePositionAt(const WriteDoc &doc, const QTextDocument *story, int position, PicturePosition *out)
{
    Q_UNUSED(doc);
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom, false, true)) return false;
    Model m;
    if (!parseDrawing(atom.raw, &m) || !m.floating) return false;
    const AxisPlace h = axisPlaceOf(m.posH, "column"), v = axisPlaceOf(m.posV, "paragraph");
    out->hFrom = h.from;
    out->hAlign = h.align;
    out->hOffset = h.offset;
    out->hAsInFile = !h.known;
    out->vAsInFile = !v.known;
    out->vFrom = v.from;
    out->vAlign = v.align;
    out->vOffset = v.offset;
    out->lockAnchor = flagOn(m.anchorFlags, "locked", false);
    out->allowOverlap = flagOn(m.anchorFlags, "allowOverlap", true);
    out->layoutInCell = flagOn(m.anchorFlags, "layoutInCell", true);
    return true;
}

bool setPicturePosition(WriteDoc &doc, int position, const PicturePosition &place)
{
    if (!std::isfinite(place.hOffset) || !std::isfinite(place.vOffset)) return false;
    return changePicture(doc, position, [&](Model &m) {
        if (!m.floating) return false;
        const AxisPlace oldH = axisPlaceOf(m.posH, "column"), oldV = axisPlaceOf(m.posV, "paragraph");
        const AxisPlace newH{place.hFrom, place.hAlign, place.hOffset}, newV{place.vFrom, place.vAlign, place.vOffset};
        bool changed = false;
        // (An axis the person left as it was is not written again: what the file has beyond it stays.)
        if (!place.hAsInFile && !sameAxis(oldH, newH)) {
            m.posH = axisPlaceXml("positionH", newH);
            changed = true;
        }
        if (!place.vAsInFile && !sameAxis(oldV, newV)) {
            m.posV = axisPlaceXml("positionV", newV);
            changed = true;
        }
        const struct {
            const char *name;
            bool was, now;
        } flags[] = {{"locked", flagOn(m.anchorFlags, "locked", false), place.lockAnchor},
                     {"allowOverlap", flagOn(m.anchorFlags, "allowOverlap", true), place.allowOverlap},
                     {"layoutInCell", flagOn(m.anchorFlags, "layoutInCell", true), place.layoutInCell}};
        for (const auto &f : flags)
            if (f.was != f.now) {
                setFlag(&m.anchorFlags, f.name, f.now);
                changed = true;
            }
        return changed;
    }, true);
}

bool setShapePreset(WriteDoc &doc, int position, const QString &preset)
{
    bool known = false;
    for (const ShapeGroup &g : shapeGallery()) known = known || (g.presets.contains(preset) && g.name != QLatin1String("Lines"));
    if (!known) return false;
    return changeSpPrOf(doc, position, true, [&](SpPr *sp, const Model &) {
        const QByteArray now = geometryElement(preset), before = childRaw(*sp, SlotGeometry);
        if (before == now) return false;
        setSlot(sp, SlotGeometry, "prstGeom", now);
        return true;
    });
}


// ---- Groups

namespace {

const char kGroupUri[] = "http://schemas.microsoft.com/office/word/2010/wordprocessingGroup";
const char kShapeUri[] = "http://schemas.microsoft.com/office/word/2010/wordprocessingShape";

// The element start tag of `raw` without the prefix declarations (a group's drawing declares them all).
QByteArray withoutDeclarations(const QByteArray &raw)
{
    const qsizetype end = raw.indexOf('>');
    if (end < 0) return raw;
    static const QRegularExpression declared(QStringLiteral(" xmlns(:[A-Za-z0-9]+)?=\"[^\"]*\""));
    return QString::fromUtf8(raw.left(end)).remove(declared).toUtf8() + raw.mid(end);
}

// The one element (wps:wsp or pic:pic) a plain shape's or picture's graphic holds, as written.
bool memberElement(const QByteArray &graphic, QByteArray *element, bool *picture)
{
    XmlTree t;
    if (!t.parse("<x " + declarations() + ">" + graphic + "</x>", nullptr)) return false;
    const int g = t.firstChild(t.root());
    if (g < 0 || t.localName(g) != "graphic") return false;
    const int data = t.firstChild(g);
    if (data < 0 || t.localName(data) != "graphicData") return false;
    const int e = t.firstChild(data);
    if (e < 0 || t.next(e) >= 0) return false;
    const QByteArray name = t.localName(e);
    if (name != "wsp" && name != "pic") return false;
    *element = withoutDeclarations(t.raw(e));
    *picture = name == "pic";
    return true;
}

// The element with its frame set to an offset and a size (EMU) in its group's units; the turn and flips it had stay.
QByteArray withFrame(const QByteArray &element, qint64 x, qint64 y, qint64 cx, qint64 cy)
{
    SpPr sp;
    if (!splitSpPr(element, &sp)) return {};
    QByteArray attrs;
    for (const SpPr::Child &c : sp.children)
        if (c.slot == SlotXfrm) attrs = written(attributesOf(c.raw.left(c.raw.indexOf('>') + 1)));
    auto n = [](qint64 v) { return QByteArray::number(v); };
    setSlot(&sp, SlotXfrm, "xfrm", "<a:xfrm" + attrs + "><a:off x=\"" + n(x) + "\" y=\"" + n(y) + "\"/><a:ext cx=\"" + n(cx) + "\" cy=\"" + n(cy) + "\"/></a:xfrm>");
    return joinSpPr(element, sp);
}

// Whether a drawing is one that can be a member of a group: set at a place, a plain shape, text box, line, or picture (a group joins by its parts).
bool plainMember(const Model &m)
{
    if (!m.floating || m.graphic.contains("wpg:wgp") || m.graphic.contains("c:chart")) return false;
    QByteArray element;
    bool picture = false;
    return memberElement(m.graphic, &element, &picture);
}

qint64 emuRound(double points) { return qint64(std::llround(std::clamp(points, -kMostPictureOffset, kMostPictureOffset + 20000) * kEmuPerPoint)); }

// A part of a group: its element as written, its place and size in EMU from the group's top left corner (the group's own units worked through), and its names.
struct GroupPart {
    QByteArray element, id, name, descr;
    qint64 x = 0, y = 0, cx = 0, cy = 0;
    bool picture = false;
};

// The parts of the group a model holds. False for a group that is turned or flipped, one with a group or another kind of object inside it, or one with no usable parts.
bool partsOfGroup(const Model &g, QVector<GroupPart> *out)
{
    if (!g.floating || !g.graphic.contains("<wpg:wgp")) return false;
    XmlTree t;
    if (!t.parse("<x " + declarations() + ">" + g.graphic + "</x>", nullptr)) return false;
    const int ga = t.firstChild(t.root());
    const int data = ga >= 0 ? t.firstChild(ga) : -1;
    const int group = data >= 0 ? t.firstChild(data) : -1;
    if (group < 0 || t.localName(group) != "wgp") return false;
    double kx = 1, ky = 1, chx = 0, chy = 0;
    for (int k = t.firstChild(group); k >= 0; k = t.next(k)) {
        if (t.localName(k) != "grpSpPr") continue;
        for (int x = t.firstChild(k); x >= 0; x = t.next(x)) {
            if (t.localName(x) != "xfrm") continue;
            if (t.has(x, "rot") && t.attr(x, "rot").toDouble() != 0) return false;
            if (isTrueFlag(t.attr(x, "flipH").toLatin1()) || isTrueFlag(t.attr(x, "flipV").toLatin1())) return false;
            double ex = 0, ey = 0, cx = 0, cy = 0;
            for (int o = t.firstChild(x); o >= 0; o = t.next(o)) {
                const QByteArray local = t.localName(o);
                if (local == "ext") { ex = t.attr(o, "cx").toDouble(); ey = t.attr(o, "cy").toDouble(); }
                else if (local == "chExt") { cx = t.attr(o, "cx").toDouble(); cy = t.attr(o, "cy").toDouble(); }
                else if (local == "chOff") { chx = t.attr(o, "x").toDouble(); chy = t.attr(o, "y").toDouble(); }
            }
            if (cx > 0 && cy > 0) { kx = ex / cx; ky = ey / cy; }
        }
    }
    QVector<GroupPart> parts;
    for (int c = t.firstChild(group); c >= 0; c = t.next(c)) {
        const QByteArray local = t.localName(c);
        if (local != "wsp" && local != "pic") {
            if (local == "grpSp" || local == "wgp" || local == "graphicFrame" || local == "contentPart") return false;
            continue;
        }
        GroupPart p;
        p.picture = local == "pic";
        p.element = withoutDeclarations(t.raw(c));
        SpPr sp;
        if (!splitSpPr(p.element, &sp)) return false;
        bool framed = false;
        for (const SpPr::Child &ch : sp.children) {
            if (ch.slot != SlotXfrm) continue;
            XmlTree x;
            if (!x.parse("<x " + declarations() + ">" + ch.raw + "</x>", nullptr)) return false;
            const int xf = x.firstChild(x.root());
            for (int o = xf >= 0 ? x.firstChild(xf) : -1; o >= 0; o = x.next(o)) {
                if (x.localName(o) == "off") {
                    p.x = qint64(std::llround((x.attr(o, "x").toDouble() - chx) * kx));
                    p.y = qint64(std::llround((x.attr(o, "y").toDouble() - chy) * ky));
                    framed = true;
                } else if (x.localName(o) == "ext") {
                    p.cx = qint64(std::llround(x.attr(o, "cx").toDouble() * kx));
                    p.cy = qint64(std::llround(x.attr(o, "cy").toDouble() * ky));
                }
            }
        }
        if (!framed || p.cx < 0 || p.cy < 0 || p.cx + p.cy <= 0) return false;
        const int nv = p.picture ? t.firstChild(c) : c;
        for (int k = nv >= 0 ? t.firstChild(nv) : -1; k >= 0; k = t.next(k))
            if (t.localName(k) == "cNvPr") {
                p.name = t.attr(k, "name").toUtf8();
                p.descr = t.attr(k, "descr").toUtf8();
                p.id = t.attr(k, "id").toUtf8();
            }
        parts.push_back(p);
        if (parts.size() > kMostGroupMembers) return false;   // (no further: a file can hold any number)
    }
    if (parts.isEmpty()) return false;
    *out = parts;
    return true;
}

} // namespace

// ---- Connectors

namespace {

// The connection sites of a shape in the order the drawing format counts them (libs/draw/core/connsites.h); a shape that has no list there has the four sides' middles, top, left,
// bottom, and right.
QVector<QPointF> connectionSites(const QRectF &r, const QString &preset, const QHash<QString, double> &adjust = {})
{
    const QPointF c = r.center();
    if (hasConnectionSites(preset)) {
        QVector<QPointF> out;
        for (const ConnectionSite &s : jp::connectionSites(preset, r.size(), adjust)) out.push_back(r.topLeft() + s.at);
        return out;
    }
    // (Any other shape of the library: where a line from the middle meets its outline going up, left, down, and right, which for a rectangle, a diamond, and the arrows is the middle of
    // the side, and for a star, a heart, a cloud, or a callout is on the shape itself and not on the box round it.)
    QVector<QPointF> sides = {QPointF(c.x(), r.top()), QPointF(r.left(), c.y()), QPointF(c.x(), r.bottom()), QPointF(r.right(), c.y())};
    const QString id = office::shapeForPreset(preset);
    if (!id.isEmpty() && r.width() > 0 && r.height() > 0 && shapeDef(id) && !shapeDef(id)->open) {
        const QPainterPath outline = shapePath(id, r.size());
        const QPointF dirs[4] = {{0, -1}, {-1, 0}, {0, 1}, {1, 0}};
        for (int side = 0; side < 4; ++side) {
            const QPointF origin(r.width() / 2, r.height() / 2);
            double far = -1;
            for (const QPolygonF &poly : outline.toFillPolygons()) {
                for (qsizetype i = 0; i < poly.size(); ++i) {
                    const QPointF p = poly[i], q = poly[(i + 1) % poly.size()], e = q - p;
                    // The ray origin + t * dir meets the edge p + u * e: t and u from the two crossing equations.
                    const double den = dirs[side].x() * e.y() - dirs[side].y() * e.x();
                    if (std::abs(den) < 1e-9) continue;
                    const QPointF w = p - origin;
                    const double t = (w.x() * e.y() - w.y() * e.x()) / den, u = (w.x() * dirs[side].y() - w.y() * dirs[side].x()) / den;
                    if (t > 0 && u >= -1e-9 && u <= 1 + 1e-9 && t > far) far = t;
                }
            }
            if (far > 0) sides[side] = QPointF(r.left() + origin.x() + dirs[side].x() * far, r.top() + origin.y() + dirs[side].y() * far);
        }
    }
    return sides;
}

// The place of a site, from the shape's list; a number the shape has no site for (a file from another program counts sites its own way) is none, and the connector stays where the file put it.
bool connectionSite(const QRectF &r, const QString &preset, const QHash<QString, double> &adjust, int index, QPointF *at)
{
    const QVector<QPointF> sites = connectionSites(r, preset, adjust);
    if (index < 0 || index >= sites.size()) return false;
    *at = sites[index];
    return true;
}

// The adjustments a shape's geometry (its a:prstGeom, under any prefix) gives, by the standard's names ("adj1"), in the standard's units: the `val N` entries whose names the preset itself defines.
QHash<QString, double> adjustmentsOf(const QByteArray &graphic)
{
    QHash<QString, double> out;
    QXmlStreamReader r(graphic);
    r.setNamespaceProcessing(false);
    const auto local = [](const QStringView name) { return name.mid(name.lastIndexOf(QLatin1Char(':')) + 1); };
    QStringList allowed;
    bool inGeometry = false;
    int seen = 0;
    while (!r.atEnd() && ++seen < 4096) {
        const QXmlStreamReader::TokenType t = r.readNext();
        if (t == QXmlStreamReader::StartElement) {
            const QStringView name = local(r.qualifiedName());
            if (!inGeometry && name == QLatin1String("prstGeom")) {
                inGeometry = true;
                allowed = presetAdjustmentNames(r.attributes().value(QLatin1String("prst")).toString());
            } else if (inGeometry && name == QLatin1String("gd")) {
                const QString gdName = r.attributes().value(QLatin1String("name")).toString();
                const QStringList fmla = r.attributes().value(QLatin1String("fmla")).toString().simplified().split(QLatin1Char(' '));
                bool ok = false;
                const double value = fmla.size() == 2 && fmla[0] == QLatin1String("val") ? fmla[1].toDouble(&ok) : 0.0;
                if (ok && std::isfinite(value) && allowed.contains(gdName)) out.insert(gdName, value);
            }
        } else if (t == QXmlStreamReader::EndElement && inGeometry && local(r.qualifiedName()) == QLatin1String("prstGeom")) {
            break;
        }
    }
    return out;
}

// The ids (a drawing's wp:docPr id) of what a connector is glued to, and the sites; -1 for an end that is free.
struct Glue {
    int startId = -1, startSite = -1, endId = -1, endSite = -1;
};

Glue glueOf(const QByteArray &graphic)
{
    Glue g;
    static const QRegularExpression start(QStringLiteral("<a:stCxn\\s+id=\"([0-9]+)\"\\s+idx=\"([0-9]+)\"")), end(QStringLiteral("<a:endCxn\\s+id=\"([0-9]+)\"\\s+idx=\"([0-9]+)\""));
    const QString text = QString::fromUtf8(graphic);
    if (const auto m = start.match(text); m.hasMatch()) {
        g.startId = m.captured(1).toInt();
        g.startSite = m.captured(2).toInt();
    }
    if (const auto m = end.match(text); m.hasMatch()) {
        g.endId = m.captured(1).toInt();
        g.endSite = m.captured(2).toInt();
    }
    return g;
}

// The graphic with its connection element taken out (a connector moved or sized by hand lets go of what it was joined to).
QByteArray withoutGlue(const QByteArray &graphic)
{
    static const QRegularExpression glue(QStringLiteral("<a:(stCxn|endCxn)\\b[^>]*/>"));
    return QString::fromUtf8(graphic).remove(glue).toUtf8();
}

// A connector's frame from its two ends (points on the page): the place, the size, and the flips that make its start the first end.
void setConnectorFrame(Model &m, const QPointF &p1, const QPointF &p2)
{
    const double x = std::min(p1.x(), p2.x()), y = std::min(p1.y(), p2.y());
    m.cx = emuOf(std::abs(p2.x() - p1.x()));
    m.cy = emuOf(std::abs(p2.y() - p1.y()));
    m.graphic = graphicWithSize(m.graphic, m.cx, m.cy);
    QString text = QString::fromUtf8(m.graphic);
    static const QRegularExpression xfrm(QStringLiteral("<a:xfrm\\b[^>]*>"));
    const QRegularExpressionMatch found = xfrm.match(text);
    if (found.hasMatch()) {
        QString tag = found.captured();
        const bool selfClosed = tag.endsWith(QLatin1String("/>"));
        static const QRegularExpression flips(QStringLiteral("\\s(flipH|flipV)=\"[^\"]*\""));
        tag.remove(flips);
        QString add;
        if (p2.x() < p1.x()) add += QStringLiteral(" flipH=\"1\"");
        if (p2.y() < p1.y()) add += QStringLiteral(" flipV=\"1\"");
        if (selfClosed) {
            // (An empty frame gets its place and size.)
            tag.chop(2);
            tag += add + QStringLiteral("><a:off x=\"0\" y=\"0\"/><a:ext cx=\"%1\" cy=\"%2\"/></a:xfrm>").arg(m.cx).arg(m.cy);
        } else {
            tag.insert(tag.size() - 1, add);
        }
        text.replace(found.capturedStart(), found.capturedLength(), tag);
        m.graphic = text.toUtf8();
    }
    const qint64 ex = qint64(std::llround(std::clamp(x, -kMostPictureOffset, kMostPictureOffset) * kEmuPerPoint)), ey = qint64(std::llround(std::clamp(y, -kMostPictureOffset, kMostPictureOffset) * kEmuPerPoint));
    m.posH = "<wp:positionH relativeFrom=\"page\"><wp:posOffset>" + QByteArray::number(ex) + "</wp:posOffset></wp:positionH>";
    m.posV = "<wp:positionV relativeFrom=\"page\"><wp:posOffset>" + QByteArray::number(ey) + "</wp:posOffset></wp:positionV>";
}

// Every id a drawing's bytes name (its wp:docPr, and the cNvPr of each member of a group).
QVector<int> drawingIdsIn(const QByteArray &bytes)
{
    QVector<int> ids;
    for (const char *needle : {"docPr", "cNvPr"})
        for (qsizetype at = bytes.indexOf(needle); at >= 0 && ids.size() < 200; at = bytes.indexOf(needle, at + 5)) {
            const qsizetype id = bytes.indexOf(" id=\"", at);
            if (id < 0 || id - at > 400) continue;
            int value = 0, digits = 0;
            for (qsizetype i = id + 5; i < bytes.size() && bytes[i] >= '0' && bytes[i] <= '9' && digits < 9; ++i, ++digits) value = value * 10 + (bytes[i] - '0');
            ids.push_back(value);
        }
    return ids;
}

constexpr int kMostConnectorsRerouted = 200;

} // namespace

PictureResult connectObjects(WriteDoc &doc, int from, const QRectF &fromRect, int to, const QRectF &toRect, const QString &preset, int *position)
{
    QTextDocument *story = doc.story();
    static const QStringList kinds = {QStringLiteral("straightConnector1"), QStringLiteral("bentConnector3"), QStringLiteral("curvedConnector3")};
    if (!kinds.contains(preset) || from == to || !fromRect.isValid() || !toRect.isValid()) return PictureResult::Refused;
    int ids[2] = {0, 0};
    QString presets[2];
    QHash<QString, double> adjusts[2];
    int at = 0;
    for (const int p : {from, to}) {
        Inline atom;
        Model m;
        if (p < 0 || p + 1 > story->characterCount() - 1 || !drawingAtomOf(formatAfter(story, p), &atom) || !parseDrawing(atom.raw, &m) || !m.floating || m.graphic.contains("c:chart")) return PictureResult::Refused;
        const PictureInfo info = pictureAt(doc, story, p);
        if (info.kind == DrawnKind::Line) return PictureResult::Refused;
        ids[at] = attributeValue(m.docPr, "id").toInt();
        presets[at] = info.preset;
        adjusts[at] = adjustmentsOf(m.graphic);
        ++at;
    }
    if (ids[0] <= 0 || ids[1] <= 0 || ids[0] == ids[1]) return PictureResult::Refused;
    // The two sites that are nearest each other.
    const QVector<QPointF> a = connectionSites(fromRect, presets[0], adjusts[0]), b = connectionSites(toRect, presets[1], adjusts[1]);
    int bestA = 0, bestB = 0;
    double best = -1;
    for (int i = 0; i < a.size(); ++i)
        for (int j = 0; j < b.size(); ++j) {
            const double d = std::hypot(a[i].x() - b[j].x(), a[i].y() - b[j].y());
            if (best < 0 || d < best - 0.001) {
                best = d;
                bestA = i;
                bestB = j;
            }
        }
    const QPointF p1 = a[bestA], p2 = b[bestB];
    ShapeLook look;
    look.fill.clear();
    QByteArray graphic = shapeGraphic(preset, emuOf(std::abs(p2.x() - p1.x())), emuOf(std::abs(p2.y() - p1.y())), look, "<a:tailEnd type=\"triangle\"/>", nullptr);
    const QByteArray glue = "<wps:cNvCnPr><a:stCxn id=\"" + QByteArray::number(ids[0]) + "\" idx=\"" + QByteArray::number(bestA) + "\"/><a:endCxn id=\"" + QByteArray::number(ids[1]) + "\" idx=\"" +
                            QByteArray::number(bestB) + "\"/></wps:cNvCnPr>";
    graphic.replace("<wps:cNvSpPr/>", glue);
    // After the later of the two, so that every place held stays.
    QTextCursor c(story);
    c.setPosition(std::max(from, to) + 1);
    const WriteDoc::StepGroup step(doc);
    PictureResult made = insertShapeGraphic(doc, c, graphic, std::max(1.0, std::abs(p2.x() - p1.x())), std::max(1.0, std::abs(p2.y() - p1.y())), PictureWrap::InFrontOfText, QStringLiteral("Connector"));
    if (made != PictureResult::Ok) return made;
    const int where = std::max(from, to) + 1;
    const bool framed = changePicture(doc, where, [&](Model &m) {
        setConnectorFrame(m, p1, p2);
        return true;
    });
    if (!framed) return PictureResult::Refused;
    if (position) *position = where;
    return PictureResult::Ok;
}

int rerouteConnectors(WriteDoc &doc, const QVector<std::pair<int, QRectF>> &moved, const std::function<bool(int, QRectF *)> &rectOf)
{
    QTextDocument *story = doc.story();
    // One pass over the drawings: where each id is (a member of a group is where its group is), and the connectors that are glued to anything.
    QHash<int, int> positionOfId;
    QVector<std::pair<int, Glue>> glued;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            Inline atom;
            if (!drawingAtomOf(cf, &atom)) continue;
            const int at = it.fragment().position();
            for (const int id : drawingIdsIn(atom.raw))
                if (!positionOfId.contains(id)) positionOfId.insert(id, at);
            if (atom.raw.contains("Cxn")) {
                const Glue g = glueOf(atom.raw);
                if (g.startId >= 0 || g.endId >= 0) glued.push_back({at, g});
            }
        }
    QHash<int, QRectF> movedRect;
    for (const auto &m : moved) movedRect.insert(m.first, m.second);
    int count = 0, tried = 0;
    const WriteDoc::StepGroup step(doc);
    for (const auto &entry : glued) {
        const int cp = entry.first;
        const Glue &g = entry.second;
        auto movedEnd = [&](int id) { return id >= 0 && movedRect.contains(positionOfId.value(id, -1)); };
        if (!movedEnd(g.startId) && !movedEnd(g.endId)) continue;
        if (++tried > kMostConnectorsRerouted) break;
        QPointF ends[2];
        bool ok = true;
        for (int side = 0; side < 2 && ok; ++side) {
            const int id = side == 0 ? g.startId : g.endId, site = side == 0 ? g.startSite : g.endSite;
            const int pos = id >= 0 ? positionOfId.value(id, -1) : -1;   // (an id that names nothing leaves the connector as it is)
            if (pos < 0 || site < 0) {
                ok = false;
                break;
            }
            QRectF rect;
            if (movedRect.contains(pos)) rect = movedRect.value(pos);
            else if (!rectOf(pos, &rect)) ok = false;
            if (!ok) break;
            Inline atom;
            Model model;
            QString preset;
            QHash<QString, double> adjust;
            QRectF shown = rect;
            if (drawingAtomOf(formatAfter(story, pos), &atom) && parseDrawing(atom.raw, &model)) {
                QVector<GroupPart> parts;
                if (model.graphic.contains("<wpg:wgp") && partsOfGroup(model, &parts)) {
                    // A member of a group: its rectangle is the group's corner and its place in the group.
                    bool found = false;
                    for (const GroupPart &gp : std::as_const(parts))
                        if (gp.id.toInt() == id) {
                            shown = QRectF(rect.left() + gp.x / kEmuPerPoint, rect.top() + gp.y / kEmuPerPoint, gp.cx / kEmuPerPoint, gp.cy / kEmuPerPoint);
                            const qsizetype p = gp.element.indexOf("prst=\"");
                            if (p >= 0) preset = QString::fromUtf8(gp.element.mid(p + 6, gp.element.indexOf('"', p + 6) - p - 6));
                            adjust = adjustmentsOf(gp.element);
                            found = true;
                        }
                    if (!found) ok = false;
                } else {
                    preset = pictureAt(doc, story, pos).preset;
                    adjust = adjustmentsOf(model.graphic);
                }
            } else {
                ok = false;
            }
            if (ok) ok = connectionSite(shown, preset, adjust, site, &ends[side]);
        }
        if (!ok) continue;
        if (changePicture(doc, cp, [&](Model &model) {
                setConnectorFrame(model, ends[0], ends[1]);
                return true;
            }))
            ++count;
    }
    return count;
}

bool isConnectorGlued(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return false;
    Model m;
    if (!parseDrawing(atom.raw, &m)) return false;
    const Glue g = glueOf(m.graphic);
    return g.startId >= 0 || g.endId >= 0;
}

PictureResult insertDrawingCanvas(WriteDoc &doc, QTextCursor &c, const QSizeF &size)
{
    const QSizeF box(std::clamp(size.width(), 36.0, 468.0), std::clamp(size.height(), 36.0, 600.0));
    auto n = [](qint64 v) { return QByteArray::number(v); };
    const qint64 cx = emuOf(box.width()), cy = emuOf(box.height());
    // The canvas is a group that holds its frame: a rectangle with no fill and a thin pale line, behind the shapes that are joined to it.
    const QByteArray frame = "<wps:wsp><wps:cNvPr id=\"" + n(doc.nextDrawingId(doc.story())) + "\" name=\"Canvas Frame\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(cx) + "\" cy=\"" + n(cy) +
                             "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/><a:ln w=\"9525\"><a:solidFill><a:srgbClr val=\"BFBFBF\"/></a:solidFill><a:prstDash val=\"dash\"/></a:ln></wps:spPr>"
                             "<wps:bodyPr/></wps:wsp>";
    const QByteArray graphic = "<a:graphic><a:graphicData uri=\"" + QByteArray(kGroupUri) + "\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(cx) + "\" cy=\"" + n(cy) +
                               "\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"" + n(cx) + "\" cy=\"" + n(cy) + "\"/></a:xfrm></wpg:grpSpPr>" + frame + "</wpg:wgp></a:graphicData></a:graphic>";
    return insertShapeGraphic(doc, c, graphic, box.width(), box.height(), PictureWrap::TopAndBottom, QStringLiteral("Drawing Canvas"));
}

bool isGroupAt(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return false;
    Model m;
    return parseDrawing(atom.raw, &m) && m.graphic.contains("<wpg:wgp");
}

bool canGroupObject(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return false;
    Model m;
    if (!parseDrawing(atom.raw, &m)) return false;
    QVector<GroupPart> parts;
    return plainMember(m) || partsOfGroup(m, &parts);
}

struct GroupLook {
    Model model;   // the group as it was, but for its graphic
};

bool groupObjects(WriteDoc &doc, const QVector<int> &positionsIn, const QVector<QRectF> &pageRects, int *groupPosition, const std::shared_ptr<const GroupLook> &look)
{
    QTextDocument *story = doc.story();
    if (positionsIn.size() < 2 || positionsIn.size() > kMostGroupMembers || positionsIn.size() != pageRects.size()) return false;
    // What goes in the group: each plain object as it is, each group by its parts (a group does not hold a group).
    struct Piece {
        QRectF rect;                    // points, on the page
        QByteArray element, id, name, descr;
        qint64 cx = 0, cy = 0, height = 0;
        bool picture = false;
    };
    struct Member {
        int position;
        Model model;
    };
    QVector<Member> members;
    QVector<Piece> pieces;
    for (int i = 0; i < positionsIn.size(); ++i) {
        const QRectF r = pageRects[i];
        if (!std::isfinite(r.left()) || !std::isfinite(r.top()) || !std::isfinite(r.width()) || !std::isfinite(r.height()) || r.width() < 0 || r.height() < 0) return false;
        Member m;
        m.position = positionsIn[i];
        if (m.position < 0 || m.position + 1 > story->characterCount() - 1 || isLocked(story->findBlock(m.position))) return false;
        Inline atom;
        if (!drawingAtomOf(formatAfter(story, m.position), &atom) || !parseDrawing(atom.raw, &m.model)) return false;
        for (const Member &o : members)
            if (o.position == m.position) return false;
        QVector<GroupPart> parts;
        if (plainMember(m.model)) {
            Piece p;
            // (The size is the drawing's own; where it is on the page is the view's.)
            p.rect = QRectF(r.topLeft(), QSizeF(m.model.cx / kEmuPerPoint, m.model.cy / kEmuPerPoint));
            p.cx = m.model.cx;
            p.cy = m.model.cy;
            p.height = m.model.relativeHeight;
            if (!memberElement(m.model.graphic, &p.element, &p.picture)) return false;
            p.id = attributeValue(m.model.docPr, "id");
            p.name = attributeValue(m.model.docPr, "name");
            p.descr = attributeValue(m.model.docPr, "descr");
            pieces.push_back(p);
        } else if (partsOfGroup(m.model, &parts)) {
            for (const GroupPart &gp : parts) {
                Piece p;
                p.rect = QRectF(r.left() + gp.x / kEmuPerPoint, r.top() + gp.y / kEmuPerPoint, gp.cx / kEmuPerPoint, gp.cy / kEmuPerPoint);
                p.element = gp.element;
                p.picture = gp.picture;
                p.cx = gp.cx;
                p.cy = gp.cy;
                p.height = m.model.relativeHeight;
                p.id = gp.id;
                p.name = gp.name;
                p.descr = gp.descr;
                pieces.push_back(p);
            }
        } else {
            return false;
        }
        members.push_back(m);
    }
    if (pieces.size() > kMostGroupMembers) return false;
    std::sort(members.begin(), members.end(), [](const Member &a, const Member &b) { return a.position < b.position; });
    QRectF box = pieces.first().rect;
    for (const Piece &p : pieces) box = box.united(p.rect);
    const qint64 bx = emuRound(box.left()), by = emuRound(box.top());
    const qint64 gw = std::max<qint64>(1, emuOf(box.width())), gh = std::max<qint64>(1, emuOf(box.height()));
    if (gw > emuOf(kMostPictureSize * 2) || gh > emuOf(kMostPictureSize * 2)) return false;
    // The parts, in the order the layers have them (the one lowest first).
    QVector<int> order(pieces.size());
    for (int i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return pieces[a].height < pieces[b].height; });
    QByteArray children;
    Attributes decls = members.first().model.declarations;
    qint64 highest = 0;
    for (const Member &m : members) {
        highest = std::max(highest, m.model.relativeHeight);
        for (const auto &d : m.model.declarations) {
            bool has = false;
            for (const auto &e : decls) has = has || e.first == d.first;
            if (!has) decls.push_back(d);
        }
    }
    for (const int i : order) {
        const Piece &p = pieces[i];
        const qint64 x = emuRound(p.rect.left()) - bx, y = emuRound(p.rect.top()) - by;
        QByteArray element = withFrame(p.element, x, y, std::max<qint64>(p.cx, 0), std::max<qint64>(p.cy, 0));
        if (element.isEmpty()) return false;
        if (!p.picture && !element.contains("<wps:cNvPr")) {
            QByteArray cNvPr = "<wps:cNvPr";
            if (!p.id.isEmpty()) cNvPr += " id=" + quote(p.id);
            if (!p.name.isEmpty()) cNvPr += " name=" + quote(p.name);
            if (!p.descr.isEmpty()) cNvPr += " descr=" + quote(p.descr);
            cNvPr += "/>";
            const qsizetype at = element.indexOf('>');
            if (at < 0) return false;
            element.insert(at + 1, cNvPr);
        }
        children += element;
    }
    auto n = [](qint64 v) { return QByteArray::number(v); };
    const QByteArray graphic = "<a:graphic><a:graphicData uri=\"" + QByteArray(kGroupUri) + "\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(gw) +
                               "\" cy=\"" + n(gh) + "\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"" + n(gw) + "\" cy=\"" + n(gh) + "\"/></a:xfrm></wpg:grpSpPr>" + children + "</wpg:wgp></a:graphicData></a:graphic>";
    const int first = members.first().position;
    const int id = doc.nextDrawingId(story);
    QTextCursor edit(story);
    edit.beginEditBlock();
    const bool changed = changePicture(doc, first, [&](Model &g) {
        g = members.first().model;
        g.floating = true;
        g.wrap = PictureWrap::InFrontOfText;
        g.wrapRaw.clear();
        g.wrapRawOf = PictureWrap::InFrontOfText;
        g.cx = gw;
        g.cy = gh;
        g.distL = g.distR = g.distT = g.distB = 0;
        g.posH = "<wp:positionH relativeFrom=\"page\"><wp:posOffset>" + n(bx) + "</wp:posOffset></wp:positionH>";
        g.posV = "<wp:positionV relativeFrom=\"page\"><wp:posOffset>" + n(by) + "</wp:posOffset></wp:positionV>";
        g.effectExtent.clear();
        g.between.clear();
        g.trailing.clear();
        g.frameProps = "<wp:cNvGraphicFramePr/>";
        g.relativeHeight = highest;
        g.docPr = {{"id", quote(n(id))}, {"name", quote("Group " + n(id))}};
        g.docPrInner.clear();
        if (look) {
            // (What the group taken apart had: its wrap, its names, and how it was anchored; its number and its place are the new ones.)
            const Model &was = look->model;
            g.wrap = was.wrap;
            g.wrapRaw = was.wrapRaw;
            g.wrapRawOf = was.wrapRawOf;
            g.distL = was.distL;
            g.distR = was.distR;
            g.distT = was.distT;
            g.distB = was.distB;
            g.docPr = was.docPr;
            setAttribute(&g.docPr, "id", quote(n(id)));
            g.docPrInner = was.docPrInner;
            g.anchorFlags = was.anchorFlags;
            g.itemAttributes = was.itemAttributes;
        }
        g.graphic = graphic;
        g.declarations = decls;
        for (const auto &required : {std::pair<QByteArray, QByteArray>{"xmlns:wpg", quote(kGroupUri)}, {"xmlns:wps", quote(kShapeUri)}}) {
            bool has = false;
            for (const auto &d : g.declarations) has = has || d.first == required.first;
            if (!has) g.declarations.push_back(required);
        }
        return true;
    }, true);
    if (!changed) {
        edit.endEditBlock();
        return false;
    }
    // The others go, from the last to the first so that the places hold.
    for (int i = members.size() - 1; i >= 0; --i) {
        if (members[i].position == first) continue;
        const QTextCharFormat was = formatAfter(story, members[i].position);
        QTextCursor del(story);
        del.setPosition(members[i].position);
        del.setPosition(members[i].position + 1, QTextCursor::KeepAnchor);
        del.removeSelectedText();
        doc.retireDrawnForm(was);
    }
    edit.endEditBlock();
    doc.keepObjectsForTheHistory();
    if (groupPosition) *groupPosition = first;
    return true;
}

bool ungroupObject(WriteDoc &doc, int position, const QPointF &pageTopLeft, QVector<int> *positions, std::shared_ptr<const GroupLook> *look)
{
    QTextDocument *story = doc.story();
    if (position < 0 || position + 1 > story->characterCount() - 1 || isLocked(story->findBlock(position))) return false;
    if (!std::isfinite(pageTopLeft.x()) || !std::isfinite(pageTopLeft.y())) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return false;
    Model g;
    QVector<GroupPart> parts;
    if (!parseDrawing(atom.raw, &g) || !partsOfGroup(g, &parts)) return false;
    const qint64 gx = emuRound(pageTopLeft.x()), gy = emuRound(pageTopLeft.y());
    QVector<Model> models;
    for (int i = 0; i < parts.size(); ++i) {
        const GroupPart &p = parts[i];
        Model m = g;
        QByteArray element = withFrame(p.element, 0, 0, p.cx, p.cy);
        if (element.isEmpty()) return false;
        // (A shape in a group names itself; out of it, the drawing names it.)
        static const QRegularExpression ownName(QStringLiteral("<wps:cNvPr\\b[^>]*/>"));
        if (!p.picture) element = QString::fromUtf8(element).remove(ownName).toUtf8();
        // (A part keeps the id it had, so that what is glued to it stays glued; one without a usable id gets a new one.)
        const int id = p.id.toInt() > 0 ? p.id.toInt() : doc.nextDrawingId(story);
        m.graphic = "<a:graphic><a:graphicData uri=\"" + QByteArray(p.picture ? "http://schemas.openxmlformats.org/drawingml/2006/picture" : kShapeUri) + "\">" + element + "</a:graphicData></a:graphic>";
        m.cx = p.cx;
        m.cy = p.cy;
        m.posH = "<wp:positionH relativeFrom=\"page\"><wp:posOffset>" + QByteArray::number(gx + p.x) + "</wp:posOffset></wp:positionH>";
        m.posV = "<wp:positionV relativeFrom=\"page\"><wp:posOffset>" + QByteArray::number(gy + p.y) + "</wp:posOffset></wp:positionV>";
        m.docPr = {{"id", quote(QByteArray::number(id))}, {"name", quote(attribute(p.name.isEmpty() ? QStringLiteral("Shape %1").arg(id) : QString::fromUtf8(p.name), 255))}};
        if (!p.descr.isEmpty()) m.docPr.push_back({"descr", quote(attribute(QString::fromUtf8(p.descr), kMostAltTextLength))});
        m.docPrInner.clear();
        m.frameProps = p.picture ? QByteArray("<wp:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=\"1\"/></wp:cNvGraphicFramePr>") : QByteArray("<wp:cNvGraphicFramePr/>");
        m.relativeHeight = std::min<qint64>(4294967295LL, g.relativeHeight + i);
        models.push_back(m);
    }
    QTextCursor edit(story);
    edit.beginEditBlock();
    const bool changed = changePicture(doc, position, [&](Model &m) {
        m = models.first();
        return true;
    }, true);
    if (!changed) {
        edit.endEditBlock();
        return false;
    }
    QVector<int> where{position};
    for (int i = 1; i < models.size(); ++i) {
        Inline made;
        made.kind = Inline::RunAtom;
        made.tag = QStringLiteral("drawing");
        made.raw = drawingXml(models[i]);
        QTextCursor at(story);
        at.setPosition(position + i);
        if (!insertDrawnAtom(doc, at, made)) {
            edit.endEditBlock();
            doc.undo();
            return false;
        }
        where.push_back(position + i);
    }
    edit.endEditBlock();
    doc.keepObjectsForTheHistory();
    if (positions) *positions = where;
    if (look) {
        auto kept = std::make_shared<GroupLook>();
        kept->model = g;
        kept->model.graphic.clear();
        *look = kept;
    }
    return true;
}

// ---- Merge Shapes

namespace {

// A drawing larger than this is not looked into for Merge Shapes (its outline is bounded by the shared limits, but its words are not).
constexpr qsizetype kMostMergeBytes = 1 << 20;
// And the shapes selected together are not looked into past this many bytes of drawing in all (a size read is all it costs to refuse them).
constexpr qsizetype kMostMergeTotalBytes = 4 << 20;

// The shape at a place when it can be merged with others: one set at a place on the page, in a paragraph that is not locked, that is a plain shape or text box (no picture, chart, group, line, or
// text art). `out` gets its drawing.
bool mergeableAt(const WriteDoc &doc, int position, Model *out = nullptr)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1 || isLocked(story->findBlock(position))) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom) || atom.raw.size() > kMostMergeBytes) return false;
    Model m;
    ++g_mergeShapesRead;
    if (!parseDrawing(atom.raw, &m) || !m.floating || m.cx <= 0 || m.cy <= 0 || !isShapeGraphic(m.graphic) || m.graphic.contains("<wpg:wgp") || m.graphic.contains("c:chart")) return false;
    SpPr sp;
    if (!splitSpPr(m.graphic, &sp)) return false;
    const PictureInfo info = pictureAt(doc, story, position);
    if (!info.valid || !info.editable || (info.kind != DrawnKind::Shape && info.kind != DrawnKind::TextBox) || textArtAt(doc, position)) return false;
    if (out) *out = m;
    return true;
}

} // namespace

bool canMergeShape(const WriteDoc &doc, int position) { return mergeableAt(doc, position); }

bool mergeSelectionWithinLimits(const WriteDoc &doc, const QVector<int> &positions)
{
    const QTextDocument *story = doc.story();
    if (!story || positions.size() > 64) return false;
    qsizetype total = 0;
    for (const int position : positions) {
        Inline atom;
        if (position < 0 || position + 1 > story->characterCount() - 1 || !drawingAtomOf(formatAfter(story, position), &atom)) return false;
        total += atom.raw.size();
        if (atom.raw.size() > kMostMergeBytes || total > kMostMergeTotalBytes) return false;
    }
    return true;
}

bool shapeHoldsWords(const WriteDoc &doc, int position)
{
    Model m;
    if (!mergeableAt(doc, position, &m)) return false;
    const qsizetype open = m.graphic.indexOf("<w:txbxContent");
    if (open < 0) return false;
    const qsizetype close = m.graphic.lastIndexOf("</w:txbxContent>");
    const QString inside = QString::fromUtf8(m.graphic.mid(open, close < open ? -1 : close - open));
    // (Words, or anything else a text box can hold that a shape without a box does not: a picture, a field, a symbol.)
    static const QRegularExpression held(QStringLiteral("<w:t(?:\\s[^>]*)?>[^<]*\\S|<w:drawing|<w:pict|<w:object|<w:fldChar|<w:fldSimple|<w:sym\\b"));
    return held.match(inside).hasMatch();
}

bool mergeShapeObjects(WriteDoc &doc, const QVector<int> &positions, const QVector<QPainterPath> &pieces, const QTransform &firstTurn, QVector<int> *made)
{
    QTextDocument *story = doc.story();
    constexpr int kMostPiecesMade = 256, kMostShapesMerged = 64;   // (the shared merge's: pathops::kMostShapes and kMostPieces)
    if (!story || positions.size() < 2 || positions.size() > kMostShapesMerged || pieces.isEmpty() || pieces.size() > kMostPiecesMade || !mergeSelectionWithinLimits(doc, positions)) return false;
    QVector<Model> models;
    for (int i = 0; i < positions.size(); ++i) {
        for (int j = 0; j < i; ++j)
            if (positions[j] == positions[i]) return false;
        Model m;
        if (!mergeableAt(doc, positions[i], &m)) return false;
        models.push_back(m);
    }
    // (The words of the first shape keep their turn and flips: the outline is then worked out in the first shape's own frame. Without words the new shape is not turned.)
    const bool keepTurn = shapeHoldsWords(doc, positions.first());
    const QTransform linear(firstTurn.m11(), firstTurn.m12(), firstTurn.m21(), firstTurn.m22(), 0, 0);
    bool turnable = false;
    const QTransform back = keepTurn ? linear.inverted(&turnable) : QTransform();
    if (keepTurn && (!turnable || !std::isfinite(back.m11()) || !std::isfinite(back.m12()) || !std::isfinite(back.m21()) || !std::isfinite(back.m22()))) return false;
    const QTransform into = keepTurn ? back : QTransform();
    const QTransform out = keepTurn ? linear : QTransform();
    struct Piece {
        QPainterPath local;   // in the new frame, in points
        QSizeF size;
        qint64 x = 0, y = 0, cx = 0, cy = 0;   // the frame on the page, in EMU
    };
    QVector<Piece> made_;
    for (const QPainterPath &page : pieces) {
        const QPainterPath turned = into.map(page);
        const QRectF box = turned.boundingRect();
        if (turned.isEmpty() || !std::isfinite(box.left()) || !std::isfinite(box.top()) || !std::isfinite(box.width()) || !std::isfinite(box.height())) return false;
        Piece p;
        p.size = QSizeF(std::max(box.width(), 0.05), std::max(box.height(), 0.05));
        p.local = QTransform::fromTranslate(-box.left(), -box.top()).map(turned);
        const QPointF centre = out.map(box.center());
        p.x = emuRound(centre.x() - p.size.width() / 2);
        p.y = emuRound(centre.y() - p.size.height() / 2);
        p.cx = std::max<qint64>(1, emuOf(p.size.width()));
        p.cy = std::max<qint64>(1, emuOf(p.size.height()));
        if (p.cx > emuOf(kMostPictureSize * 2) || p.cy > emuOf(kMostPictureSize * 2)) return false;
        made_.push_back(p);
    }
    // The drawing of one piece: the first shape's, with its outline and frame the piece's; the extra pieces have no words.
    auto shaped = [&](Model m, const Piece &p, bool extra) {
        if (extra) {
            const qsizetype open = m.graphic.indexOf("<wps:txbx"), close = m.graphic.lastIndexOf("</wps:txbx>");
            if (open >= 0 && close > open) m.graphic.remove(open, close + 11 - open);
            static const QRegularExpression linked(QStringLiteral("<wps:linkedTxbx\\b[^>]*/>"));
            m.graphic = QString::fromUtf8(m.graphic).remove(linked).toUtf8();
        }
        SpPr sp;
        if (!splitSpPr(m.graphic, &sp)) return Model();
        QByteArray attrs;
        for (const SpPr::Child &c : sp.children)
            if (c.slot == SlotXfrm) {
                Attributes a = attributesOf(c.raw.left(c.raw.indexOf('>') + 1));
                if (!keepTurn) {
                    removeAttribute(&a, "rot");
                    removeAttribute(&a, "flipH");
                    removeAttribute(&a, "flipV");
                }
                attrs = written(a);
            }
        auto n = [](qint64 v) { return QByteArray::number(v); };
        setSlot(&sp, SlotXfrm, "xfrm", "<a:xfrm" + attrs + "><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(p.cx) + "\" cy=\"" + n(p.cy) + "\"/></a:xfrm>");
        setSlot(&sp, SlotGeometry, "custGeom", office::customGeometryXml(p.local, p.size, QRectF(QPointF(0, 0), p.size), pts::sideSites(p.local, p.size)));
        m.graphic = joinSpPr(m.graphic, sp);
        m.cx = p.cx;
        m.cy = p.cy;
        m.posH = "<wp:positionH relativeFrom=\"page\"><wp:posOffset>" + n(p.x) + "</wp:posOffset></wp:positionH>";
        m.posV = "<wp:positionV relativeFrom=\"page\"><wp:posOffset>" + n(p.y) + "</wp:posOffset></wp:positionV>";
        m.effectExtent.clear();
        if (m.wrap == PictureWrap::Tight) m.wrapRaw.clear();
        return m;
    };
    const int first = positions.first();
    const Model firstModel = shaped(models.first(), made_.first(), false);
    if (firstModel.graphic.isEmpty()) return false;
    QTextCursor edit(story);
    edit.beginEditBlock();
    const bool changed = changePicture(doc, first, [&](Model &g) {
        g = firstModel;
        return true;
    });
    if (!changed) {
        edit.endEditBlock();
        return false;
    }
    // The other shapes go, from the last to the first so that the places hold.
    QVector<int> gone = positions.mid(1);
    std::sort(gone.begin(), gone.end(), std::greater<int>());
    int before = 0;
    QSet<int> goneIds;
    for (const int at : gone) {
        const QTextCharFormat was = formatAfter(story, at);
        Inline goneAtom;
        if (drawingAtomOf(was, &goneAtom))
            for (const int id : drawingIdsIn(goneAtom.raw)) goneIds.insert(id);
        QTextCursor del(story);
        del.setPosition(at);
        del.setPosition(at + 1, QTextCursor::KeepAnchor);
        del.removeSelectedText();
        doc.retireDrawnForm(was);
        if (at < first) ++before;
    }
    const int place = first - before;
    QVector<int> where{place};
    for (int i = 1; i < made_.size(); ++i) {
        Model m = shaped(firstModel, made_[i], true);
        if (m.graphic.isEmpty()) {
            edit.endEditBlock();
            doc.undo();
            return false;
        }
        const int id = doc.nextDrawingId(story);
        setAttribute(&m.docPr, "id", quote(QByteArray::number(id)));
        setAttribute(&m.docPr, "name", quote("Freeform " + QByteArray::number(id)));
        m.docPrInner.clear();
        // (The same layer as the first: the pieces are drawn where the first was, below what was in front of it, in the order of their places.)
        Inline atom;
        atom.kind = Inline::RunAtom;
        atom.tag = QStringLiteral("drawing");
        atom.raw = drawingXml(m);
        QTextCursor at(story);
        at.setPosition(place + i);
        if (!insertDrawnAtom(doc, at, atom)) {
            edit.endEditBlock();
            doc.undo();
            return false;
        }
        where.push_back(place + i);
    }
    // A connector that was glued to a shape that is gone lets go of that end, which stays where it was.
    if (!goneIds.isEmpty()) {
        QVector<int> glued;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                Inline atom;
                if (!it.fragment().charFormat().hasProperty(prop::Atom) || !drawingAtomOf(it.fragment().charFormat(), &atom) || !atom.raw.contains("Cxn")) continue;
                const Glue g = glueOf(atom.raw);
                if (goneIds.contains(g.startId) || goneIds.contains(g.endId)) glued.push_back(it.fragment().position());
            }
        for (const int at : glued)
            changePicture(doc, at, [&](Model &g) {
                const Glue was = glueOf(g.graphic);
                QString text = QString::fromUtf8(g.graphic);
                if (goneIds.contains(was.startId)) text.remove(QRegularExpression(QStringLiteral("<a:stCxn\\b[^>]*/>")));
                if (goneIds.contains(was.endId)) text.remove(QRegularExpression(QStringLiteral("<a:endCxn\\b[^>]*/>")));
                g.graphic = text.toUtf8();
                return true;
            });
    }
    edit.endEditBlock();
    doc.keepObjectsForTheHistory();
    if (made) *made = where;
    return true;
}

namespace {
// The start tag of the element `raw` begins with, again with the attributes `edit` changed (it says whether it changed any); the rest of `raw` stays as it was.
bool retagFirst(QByteArray *raw, const std::function<bool(Attributes *)> &edit)
{
    const qsizetype gt = raw->indexOf('>');
    if (gt < 1 || (*raw)[0] != '<') return false;
    Attributes decls;
    Attributes attrs = attributesOf(raw->left(gt + 1), &decls);
    if (!edit(&attrs)) return false;
    qsizetype nameEnd = 1;
    while (nameEnd < raw->size() && (*raw)[nameEnd] != ' ' && (*raw)[nameEnd] != '>' && (*raw)[nameEnd] != '/') ++nameEnd;
    QByteArray start = "<" + raw->mid(1, nameEnd - 1);
    for (const auto &d : decls) start += " " + d.first + "=" + d.second;
    start += written(attrs) + ((*raw)[gt - 1] == '/' ? "/>" : ">");
    *raw = start + raw->mid(gt + 1);
    return true;
}
} // namespace

bool flipObject(WriteDoc &doc, int position, bool horizontal)
{
    // (Mirroring turns the other way about, as it does for the other programs' drawings: the flag is toggled and a turn of r degrees becomes 360 - r.)
    const char *flag = horizontal ? "flipH" : "flipV";
    auto toggle = [flag](Attributes *attrs) {
        if (isTrueFlag(attributeValue(*attrs, flag))) removeAttribute(attrs, flag);
        else setAttribute(attrs, flag, quote("1"));
        const qint64 rot = attributeValue(*attrs, "rot").toLongLong() % 21600000;
        if (rot != 0) setAttribute(attrs, "rot", quote(QByteArray::number(21600000 - (rot < 0 ? rot + 21600000 : rot))));
        return true;
    };
    // The element with its own frame's flag toggled.
    auto flipped = [&](QByteArray element, QByteArray *out) {
        SpPr sp;
        if (!splitSpPr(element, &sp)) return false;
        for (SpPr::Child &child : sp.children) {
            if (child.slot != SlotXfrm) continue;
            if (!retagFirst(&child.raw, toggle)) return false;
            *out = joinSpPr(element, sp);
            return true;
        }
        return false;
    };
    return changePicture(doc, position, [&](Model &m) {
        if (m.graphic.contains("chart")) return false;
        if (m.graphic.contains("<wpg:wgp")) {
            // (A group is flipped by its parts: each is set where the mirror puts it inside the group's frame and is flipped itself, so the group needs no mark of its own. A group that is
            // turned, or has another group in it, is not flipped.)
            QVector<GroupPart> parts;
            if (!partsOfGroup(m, &parts)) return false;
            const qsizetype grp = m.graphic.indexOf("<wpg:grpSpPr");
            const qsizetype ext = grp < 0 ? -1 : m.graphic.indexOf("<a:ext ", grp);
            if (ext < 0) return false;
            const Attributes size = attributesOf(m.graphic.mid(ext, m.graphic.indexOf('>', ext) + 1 - ext));
            const qint64 gw = attributeValue(size, "cx").toLongLong(), gh = attributeValue(size, "cy").toLongLong();
            if (gw <= 0 || gh <= 0) return false;
            QByteArray children;
            for (const GroupPart &p : std::as_const(parts)) {
                const qint64 x = horizontal ? gw - p.x - p.cx : p.x, y = horizontal ? p.y : gh - p.y - p.cy;
                QByteArray element = withFrame(p.element, x, y, p.cx, p.cy), turned;
                if (element.isEmpty() || !flipped(element, &turned)) return false;
                children += turned;
            }
            auto n = [](qint64 v) { return QByteArray::number(v); };
            m.graphic = "<a:graphic><a:graphicData uri=\"" + QByteArray(kGroupUri) + "\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(gw) + "\" cy=\"" + n(gh) +
                        "\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"" + n(gw) + "\" cy=\"" + n(gh) + "\"/></a:xfrm></wpg:grpSpPr>" + children + "</wpg:wgp></a:graphicData></a:graphic>";
            return true;
        }
        SpPr sp;
        if (!splitSpPr(m.graphic, &sp)) return false;
        for (SpPr::Child &child : sp.children) {
            if (child.slot != SlotXfrm) continue;
            if (!retagFirst(&child.raw, toggle)) return false;
            m.graphic = joinSpPr(m.graphic, sp);
            return true;
        }
        return false;
    }, true);
}

// ---- Picture adjustments

namespace {

// The start tag and the inside of the first a:blip of a graphic.
struct BlipSpot {
    qsizetype begin = -1, end = -1;   // the whole element, in the graphic
    QByteArray startTag, inner;
    bool selfClosing = false;
};

bool findBlip(const QByteArray &graphic, BlipSpot *out)
{
    for (qsizetype i = graphic.indexOf("<a:blip"); i >= 0; i = graphic.indexOf("<a:blip", i + 7)) {
        const char next = i + 7 < graphic.size() ? graphic[i + 7] : 0;
        if (next != ' ' && next != '>' && next != '/') continue;
        const qsizetype gt = graphic.indexOf('>', i);
        if (gt < 0) return false;
        BlipSpot b;
        b.begin = i;
        b.startTag = graphic.mid(i, gt + 1 - i);
        b.selfClosing = graphic[gt - 1] == '/';
        if (b.selfClosing) {
            b.end = gt + 1;
        } else {
            const qsizetype close = graphic.indexOf("</a:blip>", gt);
            if (close < 0) return false;
            b.inner = graphic.mid(gt + 1, close - gt - 1);
            b.end = close + 9;
        }
        *out = b;
        return true;
    }
    return false;
}

QByteArray withBlip(const QByteArray &graphic, const BlipSpot &b)
{
    const QByteArray start = b.selfClosing ? b.startTag.left(b.startTag.size() - 2) + ">" : b.startTag;
    if (b.inner.isEmpty()) return graphic.left(b.begin) + (b.selfClosing ? b.startTag : start + "</a:blip>") + graphic.mid(b.end);
    return graphic.left(b.begin) + start + b.inner + "</a:blip>" + graphic.mid(b.end);
}

// What is inside a blip, with the SVG link of its extension list taken away and, where `svgRid` is given, put in (the other children and extensions stay, in their order).
QByteArray blipInnerWithSvg(const QByteArray &inner, const QString &svgRid)
{
    // (The extension that holds an svgBlip, whatever prefix the svgBlip has and whatever the extension's own attributes are.)
    static const QRegularExpression link(QStringLiteral("<a:ext\\b[^>]*>(?:(?!</a:ext>).)*?<(?:[A-Za-z0-9_.-]+:)?svgBlip\\b(?:(?!</a:ext>).)*</a:ext>"), QRegularExpression::DotMatchesEverythingOption);
    QString text = QString::fromUtf8(inner);
    text.remove(link);
    text.remove(QStringLiteral("<a:extLst></a:extLst>"));
    text.remove(QStringLiteral("<a:extLst/>"));
    if (!svgRid.isEmpty()) {
        const QString ext = QStringLiteral("<a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\"><asvg:svgBlip xmlns:asvg=\"http://schemas.microsoft.com/office/drawing/2016/SVG/main\" r:embed=\"") + svgRid +
                            QStringLiteral("\"/></a:ext>");
        const qsizetype list = text.indexOf(QStringLiteral("<a:extLst>"));
        if (list >= 0) text.insert(list + 10, ext);
        else text += QStringLiteral("<a:extLst>") + ext + QStringLiteral("</a:extLst>");
    }
    return text.toUtf8();
}

// The blip with `rid` as its picture.
void blipWithEmbed(BlipSpot *b, const QString &rid)
{
    Attributes attrs = attributesOf(b->startTag);
    setAttribute(&attrs, "r:embed", quote(rid.toUtf8()));
    const qsizetype nameEnd = b->startTag.indexOf(' ') > 0 ? b->startTag.indexOf(' ') : b->startTag.size() - 1;
    QByteArray start = b->startTag.left(nameEnd);
    Attributes declared;
    attributesOf(b->startTag, &declared);
    for (const auto &d : declared) start += " " + d.first + "=" + d.second;
    b->startTag = start + written(attrs) + (b->selfClosing ? "/>" : ">");
}

const QRegularExpression &effectsPattern()
{
    static const QRegularExpression re(QStringLiteral("<a:(lum|grayscl|biLevel)\\b[^>]*/>|<a:(lum|grayscl|biLevel)\\b[^>]*></a:(lum|grayscl|biLevel)>"));
    return re;
}

QByteArray shareText(double v) { return QByteArray::number(qint64(std::llround(v * 100000.0))); }

// The cut a graphic has: its a:srcRect's shares (0 for an edge it leaves out).
void cutOf(const QByteArray &graphic, double cut[4])
{
    cut[0] = cut[1] = cut[2] = cut[3] = 0;
    static const QRegularExpression rect(QStringLiteral("<a:srcRect\\b([^>]*)/?>"));
    const QRegularExpressionMatch found = rect.match(QString::fromUtf8(graphic));
    if (!found.hasMatch()) return;
    static const char *names[4] = {"l", "t", "r", "b"};
    for (int i = 0; i < 4; ++i) {
        const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1=\"(-?[0-9]+)\"").arg(QLatin1String(names[i]))).match(found.captured(1));
        if (v.hasMatch()) cut[i] = std::clamp(v.captured(1).toDouble() / 100000.0, -1.0, 1.0);
    }
}

// Writes the cut into the graphic and sets the frame so that the picture keeps its scale.
bool applyCut(Model &m, const double now[4])
{
    double was[4];
    cutOf(m.graphic, was);
    const double keepWas[2] = {1 - was[0] - was[2], 1 - was[1] - was[3]}, keepNow[2] = {1 - now[0] - now[2], 1 - now[1] - now[3]};
    if (keepWas[0] < 0.02 || keepWas[1] < 0.02 || keepNow[0] < 0.02 || keepNow[1] < 0.02) return false;
    bool same = true;
    for (int i = 0; i < 4; ++i) same = same && std::abs(now[i] - was[i]) < 0.000005;
    if (same) return false;
    QByteArray rect;
    static const char *names[4] = {"l", "t", "r", "b"};
    bool any = false;
    for (int i = 0; i < 4; ++i)
        if (std::abs(now[i]) >= 0.000005) {
            rect += QByteArray(" ") + names[i] + "=\"" + shareText(now[i]) + "\"";
            any = true;
        }
    const QByteArray element = any ? "<a:srcRect" + rect + "/>" : QByteArray();
    static const QRegularExpression existing(QStringLiteral("<a:srcRect\\b[^>]*/>|<a:srcRect\\b[^>]*></a:srcRect>"));
    QString text = QString::fromUtf8(m.graphic);
    const QRegularExpressionMatch found = existing.match(text);
    if (found.hasMatch()) {
        text.replace(found.capturedStart(), found.capturedLength(), QString::fromUtf8(element));
        m.graphic = text.toUtf8();
    } else if (any) {
        BlipSpot b;
        if (!findBlip(m.graphic, &b)) return false;
        m.graphic = m.graphic.left(b.end) + element + m.graphic.mid(b.end);
    }
    const double cx = double(m.cx) * keepNow[0] / keepWas[0], cy = double(m.cy) * keepNow[1] / keepWas[1];
    const qint64 w = std::clamp<qint64>(qint64(std::llround(cx)), qint64(kLeastPictureSize * kEmuPerPoint), qint64(kMostPictureSize * kEmuPerPoint));
    const qint64 h = std::clamp<qint64>(qint64(std::llround(cy)), qint64(kLeastPictureSize * kEmuPerPoint), qint64(kMostPictureSize * kEmuPerPoint));
    m.graphic = graphicWithSize(m.graphic, w, h);
    m.cx = w;
    m.cy = h;
    return true;
}

// The color changes of the blip: brightness and contrast (as a:lum, nothing when both are 0), then gray or black and white.
bool applyColors(Model &m, double brightness, double contrast, PictureRecolor recolor)
{
    BlipSpot b;
    if (!findBlip(m.graphic, &b)) return false;
    QByteArray effects;
    if (std::abs(brightness) >= 0.000005 || std::abs(contrast) >= 0.000005) {
        effects += "<a:lum";
        if (std::abs(brightness) >= 0.000005) effects += " bright=\"" + shareText(brightness) + "\"";
        if (std::abs(contrast) >= 0.000005) effects += " contrast=\"" + shareText(contrast) + "\"";
        effects += "/>";
    }
    if (recolor == PictureRecolor::Grayscale) effects += "<a:grayscl/>";
    else if (recolor == PictureRecolor::BlackAndWhite) effects += "<a:biLevel thresh=\"50000\"/>";
    QString inner = QString::fromUtf8(b.inner);
    inner.remove(effectsPattern());
    const QByteArray without = inner.toUtf8();
    // (The effects come first: an extension list, if the blip has one, is last.)
    const QByteArray made = effects + without;
    if (made == b.inner) return false;
    b.inner = made;
    if (b.inner.isEmpty() && !b.selfClosing) b.selfClosing = true, b.startTag = b.startTag.left(b.startTag.size() - 1) + "/>";
    else if (!b.inner.isEmpty() && b.selfClosing) b.selfClosing = false, b.startTag = b.startTag.left(b.startTag.size() - 2) + ">";
    m.graphic = withBlip(m.graphic, b);
    return true;
}

// What a picture's graphic says of its colors now.
struct ColorsNow {
    double brightness = 0, contrast = 0;
    PictureRecolor recolor = PictureRecolor::None;
};

ColorsNow colorsOf(const QByteArray &graphic)
{
    ColorsNow now;
    static const QRegularExpression lum(QStringLiteral("<a:lum\\b([^>]*)/?>"));
    const QRegularExpressionMatch found = lum.match(QString::fromUtf8(graphic));
    if (found.hasMatch()) {
        for (const char *name : {"bright", "contrast"}) {
            const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1=\"(-?[0-9]+)\"").arg(QLatin1String(name))).match(found.captured(1));
            if (v.hasMatch()) (QLatin1String(name) == QLatin1String("bright") ? now.brightness : now.contrast) = std::clamp(v.captured(1).toDouble() / 100000.0, -1.0, 1.0);
        }
    }
    if (graphic.contains("<a:grayscl")) now.recolor = PictureRecolor::Grayscale;
    else if (graphic.contains("<a:biLevel")) now.recolor = PictureRecolor::BlackAndWhite;
    return now;
}

} // namespace

bool setPictureCrop(WriteDoc &doc, int position, double left, double top, double right, double bottom)
{
    const double now[4] = {left, top, right, bottom};
    for (double v : now)
        if (!std::isfinite(v) || v < -1 || v > 0.98) return false;
    if (left + right > 0.98 || top + bottom > 0.98) return false;
    return changePicture(doc, position, [&](Model &m) {
        if (!m.graphic.contains("blip")) return false;
        return applyCut(m, now);
    });
}

bool setPictureCorrections(WriteDoc &doc, int position, double brightness, double contrast)
{
    if (!std::isfinite(brightness) || !std::isfinite(contrast)) return false;
    brightness = std::clamp(brightness, -1.0, 1.0);
    contrast = std::clamp(contrast, -1.0, 1.0);
    return changePicture(doc, position, [&](Model &m) { return applyColors(m, brightness, contrast, colorsOf(m.graphic).recolor); });
}

bool setPictureRecolor(WriteDoc &doc, int position, PictureRecolor recolor)
{
    return changePicture(doc, position, [&](Model &m) {
        const ColorsNow now = colorsOf(m.graphic);
        return applyColors(m, now.brightness, now.contrast, recolor);
    });
}

namespace {

// The picture the filters work from: its original in the file's parts, under an Id of `part` (no linked picture, graphic, or barcode: those are not filtered).
QImage filterSourceOf(const WriteDoc &doc, const QString &part, const QByteArray &graphic, QString *originalRid, QString *key, bool *has)
{
    office::PictureFxBlip blip;
    if (!office::readPictureFxBlip(graphic, &blip) || !isBlipPicture(graphic) || blip.shownRid.isEmpty()) return QImage();
    const QByteArray bytes = doc.partMediaData(part, blip.originalRid);
    if (bytes.isEmpty() || svg::startsLikeSvg(bytes) || !blipRefsOf(graphic).svg.isEmpty()) return QImage();
    if (originalRid) *originalRid = blip.originalRid;
    const QImage image = jp::decodePictureWithinLimits(bytes);
    if (key) *key = office::pictureFxKeyFor(bytes, image.size());
    if (has) *has = blip.present;
    return image;
}

} // namespace

QImage pictureOriginalAt(const WriteDoc &doc, int position, QString *key)
{
    const QTextDocument *story = doc.pictureStory();
    Inline atom;
    Model m;
    if (!story || position < 0 || position + 1 > story->characterCount() - 1 || !drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return QImage();
    return filterSourceOf(doc, doc.partOfPictureAt(story, position), m.graphic, nullptr, key, nullptr);
}

QImage pictureWholeImageAt(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.pictureStory();
    Inline atom;
    Model m;
    if (!story || position < 0 || position + 1 > story->characterCount() - 1 || !drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return QImage();
    if (!isBlipPicture(m.graphic) || m.graphic.contains("r:link")) return QImage();
    const BlipRefs refs = blipRefsOf(m.graphic);
    if (refs.png.isEmpty() || !refs.svg.isEmpty()) return QImage();
    const QByteArray bytes = doc.partMediaData(doc.partOfPictureAt(story, position), refs.png);
    if (bytes.isEmpty() || svg::startsLikeSvg(bytes)) return QImage();
    return jp::decodePictureWithinLimits(bytes);
}

namespace {

// The picture's filters made `filters`: the blip shows the finished picture (or the original, with none), and the extension keeps the settings. `letGo` is the finished picture it showed before.
// False where nothing changes.
bool applyFilters(WriteDoc &doc, const QString &part, Model &m, const QVector<BlipEffect> &wanted, QString *letGo, QString *madeRid)
{
    QVector<BlipEffect> filters = blipFilters(wanted);
    if (!blipEffectsChange(filters)) filters.clear();
    office::PictureFxBlip now;
    if (!office::readPictureFxBlip(m.graphic, &now)) return false;
    if (!now.present && filters.isEmpty()) return false;
    if (now.present && blipEffectsKey(now.filters) == blipEffectsKey(filters)) return false;
    if (filters.isEmpty()) {
        m.graphic = office::withPictureFxBlip(m.graphic, now.originalRid, now.originalRid, {});
        *letGo = now.shownRid;
        return true;
    }
    QString original, key;
    const QImage source = filterSourceOf(doc, part, m.graphic, &original, &key, nullptr);
    if (source.isNull()) return false;
    const QByteArray png = office::pictureFxFinishedPng(source, filters, key);
    if (png.isEmpty()) return false;
    bool added = false;
    const QString shown = doc.addPartMedia(part, png, QStringLiteral("png"), QStringLiteral("image/png"), &added);
    if (added && doc.mediaBytes() > doc.mediaLimit) {
        doc.removePartMedia(part, shown);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The pictures in this document are as large together as JeffWrite puts in one, so this one is not added.");
        return false;
    }
    if (added) *madeRid = shown;
    m.graphic = office::withPictureFxBlip(m.graphic, shown, original, filters);
    if (now.present) *letGo = now.shownRid;
    return true;
}

} // namespace

bool setPictureFilters(WriteDoc &doc, int position, const QVector<BlipEffect> &filters)
{
    const QString part = doc.partOfPictureAt(doc.pictureStory(), position);
    QString letGo, made;
    const bool changed = changePicture(doc, position, [&](Model &m) { return applyFilters(doc, part, m, filters, &letGo, &made); });
    if (!changed) {
        if (!made.isEmpty()) doc.removePartMedia(part, made);
        return false;
    }
    if (!letGo.isEmpty()) doc.letGoOfPartMediaIfUnused(part, letGo);
    return true;
}

namespace {

// The size of the picture file a blip names, in pixels (empty when it can't be read: a linked picture, one of a kind Qt does not read).
QSize blipPixelSize(WriteDoc &doc, const QString &part, const QByteArray &graphic)
{
    BlipSpot b;
    if (!findBlip(graphic, &b)) return {};
    const QByteArray embed = attributeValue(attributesOf(b.startTag), "r:embed");
    if (embed.isEmpty()) return {};
    QByteArray bytes = doc.partMediaData(part, QString::fromLatin1(embed));
    if (bytes.isEmpty()) return {};
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    return svg::imageSizeOf(reader);
}

bool resetPictureOf(WriteDoc &doc, int position, bool andSize)
{
    const QString part = doc.partOfPictureAt(doc.pictureStory(), position);
    return changePicture(doc, position, [&](Model &m) {
        if (!m.graphic.contains("blip")) return false;
        bool changed = applyCut(m, std::array<double, 4>{0, 0, 0, 0}.data());
        changed = applyColors(m, 0, 0, PictureRecolor::None) || changed;
        QString letGo, made;
        if (applyFilters(doc, part, m, {}, &letGo, &made)) {
            changed = true;
            doc.letGoOfPartMediaIfUnused(part, letGo);
        }
        SpPr sp;
        if (splitSpPr(m.graphic, &sp)) {
            // The border, the shape the picture is cut to, and the effects.
            bool spChanged = false;
            if (!childRaw(sp, SlotLine).isEmpty()) {
                setSlot(&sp, SlotLine, "ln", QByteArray());
                spChanged = true;
            }
            if (isBlipPicture(m.graphic)) {
                const QByteArray rect = geometryElement(QStringLiteral("rect")), shape = childRaw(sp, SlotGeometry);
                if (!shape.isEmpty() && shape != rect) {
                    setSlot(&sp, SlotGeometry, "prstGeom", rect);
                    spChanged = true;
                }
                for (const int slot : {int(SlotEffects), int(SlotScene), int(SlotSolid3d)})
                    if (!childRaw(sp, slot).isEmpty()) {
                        setSlot(&sp, slot, "x", QByteArray());
                        spChanged = true;
                    }
            }
            if (spChanged) {
                m.graphic = joinSpPr(m.graphic, sp);
                changed = true;
            }
        }
        if (andSize) {
            // The size the picture has in its file (96 pixels to the inch).
            const QSize px = blipPixelSize(doc, part, m.graphic);
            if (!px.isEmpty()) {
                double wp = px.width() * 0.75, hp = px.height() * 0.75;
                const double scale = sidePictureScale(doc, wp, hp);   // (a header has no room for a page)
                wp *= scale;
                hp *= scale;
                clampKeepingRatio(&wp, &hp);
                const qint64 w = qint64(std::llround(wp * kEmuPerPoint)), h = qint64(std::llround(hp * kEmuPerPoint));
                if (w != m.cx || h != m.cy) {
                    m.graphic = graphicWithSize(m.graphic, w, h);
                    m.cx = w;
                    m.cy = h;
                    changed = true;
                }
            }
        }
        return changed;
    });
}

} // namespace

bool resetPicture(WriteDoc &doc, int position) { return resetPictureOf(doc, position, false); }

bool resetPictureAndSize(WriteDoc &doc, int position) { return resetPictureOf(doc, position, true); }

namespace {

// A crop worked out by core/picturecrop.h put into the picture: the cut, and the frame the plan gives (in place of the one that keeps the scale, which applyCut sets).
bool applyCropPlan(Model &m, const CropPlan &plan)
{
    if (!plan.valid) return false;
    const double now[4] = {plan.shares.left, plan.shares.top, plan.shares.right, plan.shares.bottom};
    const qint64 least = qint64(kLeastPictureSize * kEmuPerPoint), most = qint64(kMostPictureSize * kEmuPerPoint);
    const qint64 w = std::clamp<qint64>(qint64(std::llround(plan.frame.width())), least, most);
    const qint64 h = std::clamp<qint64>(qint64(std::llround(plan.frame.height())), least, most);
    // The frame and the cut go in together or not at all: a frame the size limits change would show the cut at another scale, and a cut applyCut refuses would be left with a new frame.
    if (std::abs(double(w) - plan.frame.width()) > 1 || std::abs(double(h) - plan.frame.height()) > 1) return false;
    double was[4];
    cutOf(m.graphic, was);
    if (1 - was[0] - was[2] < 0.02 || 1 - was[1] - was[3] < 0.02 || 1 - now[0] - now[2] < 0.02 || 1 - now[1] - now[3] < 0.02) return false;
    bool changed = applyCut(m, now);
    if (m.cx != w || m.cy != h) {
        m.graphic = graphicWithSize(m.graphic, w, h);
        m.cx = w;
        m.cy = h;
        changed = true;
    }
    return changed;
}

}

bool setPictureCropAspect(WriteDoc &doc, int position, double width, double height)
{
    return changePicture(doc, position, [&](Model &m) {
        if (!m.graphic.contains("blip") || m.graphic.contains("wsp")) return false;
        double was[4];
        cutOf(m.graphic, was);
        return applyCropPlan(m, planCropAspect(QSizeF(double(m.cx), double(m.cy)), CropShares{was[0], was[1], was[2], was[3]}, width, height));
    });
}

bool setPictureCropFill(WriteDoc &doc, int position, bool fill)
{
    const QString part = doc.partOfPictureAt(doc.pictureStory(), position);
    return changePicture(doc, position, [&](Model &m) {
        if (!m.graphic.contains("blip") || m.graphic.contains("wsp")) return false;
        const QSize px = blipPixelSize(doc, part, m.graphic);
        if (px.isEmpty()) return false;
        const QSizeF frame(double(m.cx), double(m.cy)), whole(px);
        return applyCropPlan(m, fill ? planCropFill(frame, whole) : planCropFit(frame, whole, true));
    });
}

PictureResult changePictureFile(WriteDoc &doc, int position, const QByteArray &bytes)
{
    Prepared p;
    if (const PictureResult r = prepare(bytes, &p); r != PictureResult::Ok) return r;
    QTextDocument *story = doc.pictureStory();
    if (!isPictureAt(story, position) || position + 1 > story->characterCount() - 1) return PictureResult::Refused;
    // (The new picture is kept under an Id of the part that holds the old one: a header has its own.)
    const QString part = doc.partOfPictureAt(story, position);
    bool added = false;
    const QString rid = doc.addPartMedia(part, p.bytes, p.extension, p.contentType, &added);
    bool svgAdded = false;
    const QString svgRid = p.svg.isEmpty() ? QString() : doc.addPartMedia(part, p.svg, QStringLiteral("svg"), QStringLiteral("image/svg+xml"), &svgAdded);
    if ((added || svgAdded) && doc.mediaBytes() > doc.mediaLimit) {
        if (added) doc.removePartMedia(part, rid);
        if (svgAdded) doc.removePartMedia(part, svgRid);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The pictures in this document are as large together as JeffWrite puts in one, so this one is not added.");
        return PictureResult::TooLarge;
    }
    QString oldSvg;
    const bool changed = changePicture(doc, position, [&](Model &m) {
        BlipSpot b;
        if (!findBlip(m.graphic, &b)) return false;
        oldSvg = blipRefsOf(m.graphic).svg;
        // The new picture goes where the old one was, with its cut and size when it has the old one's proportions; any other has no cut, and the frame keeps its width and takes
        // its proportions. The colors, the border, the shape, and the effects stay.
        double was[4];
        cutOf(m.graphic, was);
        const double wholeW = double(m.cx) / std::max(0.02, 1 - was[0] - was[2]), wholeH = double(m.cy) / std::max(0.02, 1 - was[1] - was[3]);
        const double oldRatio = wholeW / std::max(1.0, wholeH), newRatio = double(p.size.width()) / std::max(1.0, double(p.size.height()));
        const bool same = std::abs(oldRatio - newRatio) <= 0.02 * newRatio;
        if (!same) {
            double none[4] = {0, 0, 0, 0};
            applyCut(m, none);
        }
        if (!findBlip(m.graphic, &b)) return false;
        Attributes attrs = attributesOf(b.startTag);
        setAttribute(&attrs, "r:embed", quote(rid.toUtf8()));
        removeAttribute(&attrs, "r:link");   // (the new picture is in the document: the link the old one had names a file it is not)
        const qsizetype nameEnd = b.startTag.indexOf(' ') > 0 ? b.startTag.indexOf(' ') : b.startTag.size() - 1;
        QByteArray start = b.startTag.left(nameEnd);
        Attributes declared;
        attributesOf(b.startTag, &declared);
        for (const auto &d : declared) start += " " + d.first + "=" + d.second;
        b.startTag = start + written(attrs) + (b.selfClosing ? "/>" : ">");
        // (The old picture's SVG link goes with it; an SVG that comes in is linked in its place.)
        if (!oldSvg.isEmpty() || !svgRid.isEmpty()) b.inner = blipInnerWithSvg(b.inner, svgRid);
        m.graphic = withBlip(m.graphic, b);
        if (same) return true;
        const qint64 h = std::clamp<qint64>(qint64(std::llround(double(m.cx) * p.size.height() / std::max(1.0, p.size.width()))), qint64(kLeastPictureSize * kEmuPerPoint), qint64(kMostPictureSize * kEmuPerPoint));
        // (In a header or footer a tall one is made small enough for it, as one that is put in there is.)
        const double scale = sidePictureScale(doc, double(m.cx) / kEmuPerPoint, double(h) / kEmuPerPoint);
        m.cx = qint64(std::llround(double(m.cx) * scale));
        m.cy = qint64(std::llround(double(h) * scale));
        m.graphic = graphicWithSize(m.graphic, m.cx, m.cy);
        return true;
    });
    if (!changed) {
        if (added) doc.removePartMedia(part, rid);
        if (svgAdded) doc.removePartMedia(part, svgRid);
        return PictureResult::Refused;
    }
    if (!oldSvg.isEmpty()) doc.letGoOfPartMediaIfUnused(part, oldSvg);
    return PictureResult::Ok;
}

QVector<int> picturePositions(const WriteDoc &doc)
{
    QVector<int> out;
    const QTextDocument *story = doc.story();
    if (!story) return out;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.charFormat().hasProperty(prop::Atom)) continue;
            for (int i = 0; i < f.length(); ++i)
                if (isPictureAt(story, f.position() + i)) out.push_back(f.position() + i);
        }
    return out;
}

namespace {

// The picture `graphic` holds (a drawing's text, or the part of one that holds a blip and the crop after it), made no more detailed than `ppi` for a frame `widthPoints` wide, as compressPictures does it; `part` is
// the part its Ids are of. False when it is left as it is; then nothing was added. `oldId`, `filteredOld`, and the sizes are what the caller lets go of and counts.
bool compressGraphic(WriteDoc &doc, const QString &part, QByteArray &graphic, double widthPoints, double ppi, bool deleteCropped, QString *oldId, QString *filteredOld, qint64 *oldSize, qint64 *newSize)
{
    BlipSpot b;
    office::PictureFxBlip fx;
    const bool hasFx = office::readPictureFxBlip(graphic, &fx) && fx.present;
    // (A picture with a second picture inside it, a vector one for the programs that draw those, or one that is only linked is left as it is; our own extension's original is not a second picture.)
    if (!findBlip(hasFx ? office::withPictureFxBlip(graphic, fx.shownRid, fx.shownRid, {}) : graphic, &b) || b.inner.contains("r:embed") || b.inner.contains("r:link") || b.startTag.contains("r:link")) return false;
    Attributes attrs = attributesOf(b.startTag);
    const QByteArray embed = attributeValue(attrs, "r:embed");
    if (embed.isEmpty()) return false;
    const QString id = QString::fromLatin1(embed);
    // A picture with filters is made smaller from its original, and its finished picture is made again from that (the finished picture alone would leave the original as large as it was).
    const bool filtered = hasFx && fx.shownRid == id;
    const QByteArray bytes = doc.partMediaData(part, filtered ? fx.originalRid : id);
    if (bytes.isEmpty()) return false;
    double cut[4];
    cutOf(graphic, cut);
    // A picture with room round it (a negative cut) keeps its cut: only a cut that takes something away is taken out of the file's picture.
    const bool drop = deleteCropped && cut[0] >= 0 && cut[1] >= 0 && cut[2] >= 0 && cut[3] >= 0 && (cut[0] + cut[1] + cut[2] + cut[3]) > 0.000005;
    const double wholeShare = 1 - cut[0] - cut[2];
    if (wholeShare < 0.02) return false;
    const double shown = widthPoints / wholeShare;
    const QRectF keep = drop ? QRectF(cut[0], cut[1], 1 - cut[0] - cut[2], 1 - cut[1] - cut[3]) : QRectF(0, 0, 1, 1);
    QByteArray made, format;
    if (!compressedPictureFile(bytes, shown, ppi, keep, &made, &format)) return false;
    bool added = false;
    const bool jpeg = format == "jpg";
    const QString rid = doc.addPartMedia(part, made, jpeg ? QStringLiteral("jpeg") : QStringLiteral("png"), jpeg ? QStringLiteral("image/jpeg") : QStringLiteral("image/png"), &added);
    if (filtered) {
        const QImage smaller = QImage::fromData(made);
        const QByteArray finished = smaller.isNull() ? QByteArray() : office::pictureFxFinishedPng(smaller, fx.filters, office::pictureFxKeyFor(made, smaller.size()));
        if (finished.isEmpty()) {
            if (added) doc.removePartMedia(part, rid);
            return false;
        }
        bool addedFinished = false;
        const QString shownNow = doc.addPartMedia(part, finished, QStringLiteral("png"), QStringLiteral("image/png"), &addedFinished);
        const qint64 was = bytes.size() + doc.partMediaData(part, id).size(), now = made.size() + finished.size();
        if (now >= was || rid == fx.originalRid) {   // (kept only when both together are smaller)
            if (addedFinished) doc.removePartMedia(part, shownNow);
            if (added) doc.removePartMedia(part, rid);
            return false;
        }
        graphic = office::withPictureFxBlip(graphic, shownNow, rid, fx.filters);
        *filteredOld = fx.originalRid;
        *oldSize = was;
        *newSize = now;
    } else {
    if (rid == id) return false;
    setAttribute(&attrs, "r:embed", quote(rid.toUtf8()));
    const qsizetype nameEnd = b.startTag.indexOf(' ') > 0 ? b.startTag.indexOf(' ') : b.startTag.size() - 1;
    QByteArray start = b.startTag.left(nameEnd);
    Attributes declared;
    attributesOf(b.startTag, &declared);
    for (const auto &d : declared) start += " " + d.first + "=" + d.second;
    b.startTag = start + written(attrs) + (b.selfClosing ? "/>" : ">");
    graphic = withBlip(graphic, b);
    *oldSize = bytes.size();
    *newSize = made.size();
    }
    if (drop) {
        static const QRegularExpression existing(QStringLiteral("<a:srcRect\\b[^>]*/>|<a:srcRect\\b[^>]*></a:srcRect>"));
        QString text = QString::fromUtf8(graphic);
        const QRegularExpressionMatch found = existing.match(text);
        if (found.hasMatch()) {
            text.remove(found.capturedStart(), found.capturedLength());
            graphic = text.toUtf8();
        }
    }
    *oldId = id;
    return true;
}

} // namespace

qint64 compressPictures(WriteDoc &doc, double ppi, const QVector<int> &positions, bool deleteCropped)
{
    qint64 saved = 0;
    const WriteDoc::StepGroup group(doc);
    for (const int position : positions) {
        if (!isPictureAt(doc.pictureStory(), position)) continue;
        const QString part = doc.partOfPictureAt(doc.pictureStory(), position);
        QString oldId, filteredOld;
        qint64 oldSize = 0, newSize = 0;
        const bool changed = changePicture(doc, position, [&](Model &m) { return compressGraphic(doc, part, m.graphic, double(m.cx) / kEmuPerPoint, ppi, deleteCropped, &oldId, &filteredOld, &oldSize, &newSize); });
        if (!changed) continue;
        doc.letGoOfPartMediaIfUnused(part, oldId);
        if (!filteredOld.isEmpty()) doc.letGoOfPartMediaIfUnused(part, filteredOld);
        saved += oldSize - newSize;
    }
    return saved;
}

// ---- What the Inspect rows find in the pictures

namespace {

// The most pictures looked at inside one drawing (a group, a text box, or a fill): a file can hold more than anyone reads, and the rest are left as they are.
constexpr int kMostBlipsInDrawing = 1000;

struct BlipSpan {
    qsizetype start = 0, end = 0;   // [start, end) the blip's text, its end tag too
};

QVector<BlipSpan> blipSpans(const QString &xml)
{
    static const QRegularExpression open(QStringLiteral("<a:blip(?=[\\s/>])[^>]*>"));
    QVector<BlipSpan> out;
    qsizetype from = 0;
    while (out.size() < kMostBlipsInDrawing) {
        const QRegularExpressionMatch m = open.match(xml, from);
        if (!m.hasMatch()) break;
        BlipSpan s;
        s.start = m.capturedStart();
        s.end = m.capturedEnd();
        if (xml.at(s.end - 2) != QLatin1Char('/')) {
            const qsizetype close = xml.indexOf(QStringLiteral("</a:blip>"), s.end);
            if (close < 0) break;
            s.end = close + 9;
        }
        out.push_back(s);
        from = s.end;
    }
    return out;
}

// The graphic with its `n`th blip (counting every a:blip, in the text box, group, or fill it is in) made again by `again`.
bool withNestedBlip(QByteArray *graphic, int n, const std::function<QByteArray(const QByteArray &)> &again)
{
    QString text = QString::fromUtf8(*graphic);
    const QVector<BlipSpan> spans = blipSpans(text);
    if (n < 0 || n >= spans.size()) return false;
    const QByteArray made = again(text.mid(spans[n].start, spans[n].end - spans[n].start).toUtf8());
    text.replace(spans[n].start, spans[n].end - spans[n].start, QString::fromUtf8(made));
    *graphic = text.toUtf8();
    return true;
}

// A picture of the document that Inspect looks at, wherever it is (the body, a header, a footer, a note, a table cell, a text box, a group, or a shape's fill): what its blip shows, the original its
// filters were made from, and the part of the shown picture it shows.
struct KeptPicture {
    QTextDocument *story = nullptr;
    int position = 0;
    QString part;      // the part the story is of (empty for the body's): the Ids of its pictures are that part's own
    int nested = -1;   // -1: the drawing is the picture; else which blip of the drawing it is (a text box, a group, or a fill holds pictures)
    QString key;       // the part and the shown picture: what pictures that share one are told by
    QString shown, original;
    bool filtered = false;
    bool changeable = false;   // a picture of pixels in the file (a vector picture, a linked one, and one too large to look through are told, and left as they are)
    bool cropped = false;      // it shows less than the whole picture
    bool anyCrop = false;      // the picture has a crop at all
    bool fill = false;         // the picture is the fill of a shape: the page draws a fill whole, so what it keeps is told, and it is left as it is
    QRect shows;               // the pixels of the shown picture it shows (and a margin: the shared rule), empty when nothing shows
    QSize size;
};

// Every story that holds pictures: the body, and the headers, footers (of every section and kind), and notes.
QVector<QTextDocument *> pictureStories(WriteDoc &doc)
{
    QVector<QTextDocument *> stories = {doc.story()};
    for (QTextDocument *s : doc.storiesWithChanges(true))
        if (s && !stories.contains(s)) stories.push_back(s);
    return stories;
}

// The cut of the picture whose blip ends at `at` in `text` (its a:srcRect, a share of the whole picture), and the size its frame gives it (points; a size that is nowhere told is a
// hundred by a hundred, for the share is all that matters).
void nestedCutAndSize(const QString &text, qsizetype at, double cut[4], QSizeF *size)
{
    cut[0] = cut[1] = cut[2] = cut[3] = 0;
    qsizetype stop = text.indexOf(QStringLiteral("BlipFill>"), at, Qt::CaseInsensitive);
    if (stop < 0) stop = text.size();
    static const QRegularExpression rect(QStringLiteral("<a:srcRect\\b([^>]*)/?>"));
    const QRegularExpressionMatch found = rect.match(text.left(stop), at);
    if (found.hasMatch()) {
        static const char *names[4] = {"l", "t", "r", "b"};
        for (int i = 0; i < 4; ++i) {
            const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1=\"(-?[0-9]+)\"").arg(QLatin1String(names[i]))).match(found.captured(1));
            if (v.hasMatch()) cut[i] = std::clamp(v.captured(1).toDouble() / 100000.0, -1.0, 1.0);
        }
    }
    static const QRegularExpression ext(QStringLiteral("<a:ext\\s+cx=\"([0-9]+)\"\\s+cy=\"([0-9]+)\""));
    QRegularExpressionMatch e = ext.match(text, at);
    if (!e.hasMatch()) {
        qsizetype last = text.lastIndexOf(QStringLiteral("<a:ext "), at);
        if (last >= 0) e = ext.match(text, last);
    }
    *size = e.hasMatch() && e.captured(1).toDouble() > 0 && e.captured(2).toDouble() > 0 ? QSizeF(e.captured(1).toDouble() / kEmuPerPoint, e.captured(2).toDouble() / kEmuPerPoint) : QSizeF(100, 100);
}

QVector<KeptPicture> keptPictures(WriteDoc &doc)
{
    QVector<KeptPicture> out;
    for (QTextDocument *story : pictureStories(doc)) {
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (!f.charFormat().hasProperty(prop::Atom)) continue;
                for (int i = 0; i < f.length(); ++i) {
                    const int position = f.position() + i;
                    Inline atom;
                    Model m;
                    if (!drawingAtomOf(formatAfter(story, position), &atom, true) || !parseDrawing(atom.raw, &m)) continue;
                    const QString part = doc.partOfPictureAt(story, position);
                    // (what a picture is: the pixels of the shown picture it shows, by the one rule the other programs use)
                    auto measure = [&](KeptPicture &k, const std::function<PictureItem()> &dressed) {
                        const QByteArray bytes = doc.partMediaData(part, k.shown);
                        QImageReader reader;
                        QBuffer buffer;
                        buffer.setData(bytes);
                        buffer.open(QIODevice::ReadOnly);
                        reader.setDevice(&buffer);
                        const QSize px = bytes.isEmpty() || svg::startsLikeSvg(bytes) ? QSize() : svg::imageSizeOf(reader);
                        if (!px.isValid() || qint64(px.width()) * px.height() > kMostCompressPixels || (k.filtered && doc.partMediaData(part, k.original).isEmpty())) return;
                        k.changeable = true;
                        k.size = px;
                        k.shows = pictureShownPixels(dressed(), px);
                        k.cropped = !k.shows.isEmpty() && k.shows != QRect(QPoint(0, 0), px);
                    };
                    if (isPictureShape(readShapes(atom.raw))) {
                        const QVector<Shape> shapes = readShapes(atom.raw);
                        if (shapes.isEmpty()) continue;
                        const Shape &s = shapes.first();
                        KeptPicture k;
                        k.story = story;
                        k.position = position;
                        k.part = part;
                        office::PictureFxBlip blip;
                        if (office::readPictureFxBlip(m.graphic, &blip) && isBlipPicture(m.graphic) && !blip.shownRid.isEmpty()) {
                            k.shown = blip.shownRid;
                            k.original = blip.originalRid;
                            k.filtered = blip.present;
                        }
                        k.key = part + QLatin1Char('|') + k.shown;
                        const bool anyCrop = s.cropL != 0 || s.cropT != 0 || s.cropR != 0 || s.cropB != 0;
                        if (!k.shown.isEmpty() && blipRefsOf(m.graphic).svg.isEmpty() && !m.graphic.contains("r:link")) {
                            // (the frame and the crop make the picture the page draws)
                            measure(k, [&] {
                                PictureItem pic;
                                pic.rect = QRectF(0, 0, s.width, s.height);
                                dressPicture(pic, s, doc.theme(), false);
                                return pic;
                            });
                        }
                        k.anyCrop = anyCrop;
                        if (k.changeable || anyCrop) out.push_back(k);
                        continue;
                    }
                    if (!m.graphic.contains("<a:blip")) continue;
                    // A text box, a group, or a shape with a picture fill: every picture in it is a picture of the document.
                    const QString text = QString::fromUtf8(m.graphic);
                    const QVector<BlipSpan> spans = blipSpans(text);
                    for (int n = 0; n < spans.size(); ++n) {
                        const QString sub = text.mid(spans[n].start, spans[n].end - spans[n].start);
                        office::PictureFxBlip blip;
                        KeptPicture k;
                        k.story = story;
                        k.position = position;
                        k.part = part;
                        k.nested = n;
                        double cut[4];
                        QSizeF size;
                        nestedCutAndSize(text, spans[n].end, cut, &size);
                        const bool anyCrop = cut[0] != 0 || cut[1] != 0 || cut[2] != 0 || cut[3] != 0;
                        const bool read = office::readPictureFxBlip(sub.toUtf8(), &blip) && !blip.shownRid.isEmpty();
                        if (read) {
                            k.shown = blip.shownRid;
                            k.original = blip.originalRid;
                            k.filtered = blip.present;
                        }
                        k.key = part + QLatin1Char('|') + k.shown;
                        k.anyCrop = anyCrop;
                        // (a picture of a text box or a group is a pic:pic with a pic:blipFill; the fill of a shape is an a:blipFill: the page draws that one whole, whatever crop and effect its file gives it, so clearing or
                        // replacing its picture would change the page)
                        k.fill = text.lastIndexOf(QStringLiteral("<a:blipFill"), spans[n].start) > text.lastIndexOf(QStringLiteral("<pic:blipFill"), spans[n].start);
                        if (read && !k.fill && blipRefsOf(sub.toUtf8()).svg.isEmpty() && !sub.contains("r:link")) {
                            measure(k, [&] {
                                PictureItem pic;
                                const double w = size.width(), h = size.height();
                                const double keepW = 1 - cut[0] - cut[2], keepH = 1 - cut[1] - cut[3];
                                pic.rect = QRectF(0, 0, w, h);
                                pic.imgRect = QRectF(0, 0, w, h);
                                if (anyCrop && keepW >= 0.02 && keepH >= 0.02) {
                                    const double wholeW = w / keepW, wholeH = h / keepH;
                                    pic.imgRect = QRectF(-cut[0] * wholeW, -cut[1] * wholeH, wholeW, wholeH);
                                }
                                return pic;
                            });
                        }
                        if (k.changeable || anyCrop || (k.fill && k.filtered)) out.push_back(k);
                    }
                }
            }
    }
    return out;
}

// What the cropped-parts row does: the shown pictures that are cleared outside what their pictures show, with the pixels kept; and how many cropped pictures are left as they are.
struct KeptCuts {
    QHash<QString, QRect> keep;   // shown part -> the pixels kept
    QVector<KeptPicture> pictures;
    int notChanged = 0, left = 0;
};

KeptCuts keptCuts(WriteDoc &doc)
{
    KeptCuts out;
    const QVector<KeptPicture> all = keptPictures(doc);
    QHash<QString, QRect> united;
    QSet<QString> blocked;
    for (const KeptPicture &k : all) {
        if (!k.changeable) {
            if (k.anyCrop) ++out.notChanged;
            continue;
        }
        if (k.shows.isEmpty()) blocked.insert(k.key);
        else united[k.key] = united.contains(k.key) ? united[k.key].united(k.shows) : k.shows;
    }
    QHash<QString, bool> content;
    for (const KeptPicture &k : all) {
        if (!k.changeable || !k.cropped) continue;
        const QRect box = united.value(k.key);
        if (blocked.contains(k.key) || box == QRect(QPoint(0, 0), k.size)) {
            ++out.left;
            continue;
        }
        if (!content.contains(k.key)) content.insert(k.key, pictureHasContentOutside(jp::decodePictureWithinLimits(doc.partMediaData(k.part, k.shown)), box));
        if (!content.value(k.key)) continue;
        out.keep.insert(k.key, box);
        out.pictures.push_back(k);
    }
    return out;
}

// The picture `k` made to show the picture `rid` of its part, with no filters.
bool showOnly(WriteDoc &doc, const KeptPicture &k, const QString &rid)
{
    // (a note's paragraphs are locked against typing, not against this: Inspect takes what the file keeps out of them too)
    const bool changed = changePicture(doc, k.position, [&](Model &m) {
        if (k.nested < 0) {
            m.graphic = office::withPictureFxBlip(m.graphic, rid, rid, {});
            return true;
        }
        return withNestedBlip(&m.graphic, k.nested, [&](const QByteArray &blip) { return office::withPictureFxBlip(blip, rid, rid, {}); });
    }, k.nested >= 0, k.story, true, true);
    return changed;
}

} // namespace

int keptPictureParts(WriteDoc &doc, jp::PictureKept kind, int *notChanged, int *leftAsIs)
{
    if (notChanged) *notChanged = 0;
    if (leftAsIs) *leftAsIs = 0;
    if (kind == jp::PictureKept::CroppedAreas) {
        const KeptCuts cuts = keptCuts(doc);
        if (notChanged) *notChanged = cuts.notChanged;
        if (leftAsIs) *leftAsIs = cuts.left;
        return int(cuts.pictures.size());
    }
    int n = 0;
    for (const KeptPicture &k : keptPictures(doc)) {
        if (k.changeable && k.filtered) ++n;
        else if (!k.changeable && k.filtered && notChanged) ++*notChanged;   // (told, never skipped in silence)
    }
    return n;
}

int keptPicturesInFills(WriteDoc &doc, jp::PictureKept kind)
{
    int n = 0;
    for (const KeptPicture &k : keptPictures(doc))
        if (k.fill && (kind == jp::PictureKept::CroppedAreas ? k.anyCrop : k.filtered)) ++n;
    return n;
}

namespace {

// What the package holds, by reading every XML part of what the document saves as: the pictures with an effect and its original, the pictures with a crop, those of the older drawing markup
// with a crop, and every picture reference at all.
struct PackagePictures {
    int filtered = 0, cropped = 0, olderCropped = 0, references = 0;
};

PackagePictures packagePictures(WriteDoc &doc)
{
    PackagePictures out;
    office::Package package;
    if (!package.read(doc.toDocx())) return out;
    static const QRegularExpression older(QStringLiteral("<v:imagedata\\b[^>]*>"));
    static const QRegularExpression cropAttribute(QStringLiteral("\\bcrop(?:left|top|right|bottom)=\"([^\"]*)\""));
    for (const QString &name : package.partNames()) {
        if (!name.endsWith(QLatin1String(".xml"), Qt::CaseInsensitive) || name.contains(QLatin1String("/media/"))) continue;
        const QString text = QString::fromUtf8(package.part(name));
        if (!text.contains(QLatin1String("<a:blip")) && !text.contains(QLatin1String("<v:imagedata"))) continue;
        for (const BlipSpan &span : blipSpans(text)) {
            ++out.references;
            office::PictureFxBlip blip;
            if (office::readPictureFxBlip(text.mid(span.start, span.end - span.start).toUtf8(), &blip) && blip.present) {
                ++out.filtered;
                ++out.references;   // (the finished picture and its original are two pictures of the file)
            }
            double cut[4];
            QSizeF size;
            nestedCutAndSize(text, span.end, cut, &size);
            if (cut[0] != 0 || cut[1] != 0 || cut[2] != 0 || cut[3] != 0) ++out.cropped;
        }
        qsizetype from = 0;
        for (int seen = 0; seen < kMostBlipsInDrawing; ++seen) {
            const QRegularExpressionMatch m = older.match(text, from);
            if (!m.hasMatch()) break;
            from = m.capturedEnd();
            ++out.references;
            QRegularExpressionMatchIterator it = cropAttribute.globalMatch(m.captured());
            while (it.hasNext()) {
                // (a number with an f after it is a sixteen-bit fraction; a percent is a share)
                static const QRegularExpression none(QStringLiteral("^\\s*0*(\\.0*)?[f%]?\\s*$"));
                const QString v = it.next().captured(1);
                if (!v.isEmpty() && !none.match(v).hasMatch()) {
                    ++out.olderCropped;
                    break;
                }
            }
        }
    }
    return out;
}

} // namespace

int keptPicturesElsewhere(WriteDoc &doc, jp::PictureKept kind, int *older)
{
    const PackagePictures all = packagePictures(doc);
    int visited = 0;
    for (const KeptPicture &k : keptPictures(doc))
        if (kind == jp::PictureKept::CroppedAreas ? k.anyCrop : k.filtered) ++visited;
    const int inComments = keptPicturesInComments(doc, kind);
    const int olderOnes = kind == jp::PictureKept::CroppedAreas ? all.olderCropped : 0;
    if (older) *older = olderOnes;
    return std::max(0, (kind == jp::PictureKept::CroppedAreas ? all.cropped : all.filtered) - visited - inComments);
}

int removeKeptPictureParts(WriteDoc &doc, jp::PictureKept kind)
{
    int n = 0;
    const WriteDoc::StepGroup group(doc);
    if (kind == jp::PictureKept::CroppedAreas) {
        const KeptCuts cuts = keptCuts(doc);
        QHash<QString, QString> made;   // the picture cleared, for each picture shown (pictures that share one share the cleared one)
        for (const KeptPicture &k : cuts.pictures) {
            if (!made.contains(k.key)) {
                const QImage cleared = pictureClearedOutside(jp::decodePictureWithinLimits(doc.partMediaData(k.part, k.shown)), cuts.keep.value(k.key));
                QByteArray png;
                QBuffer buffer(&png);
                buffer.open(QIODevice::WriteOnly);
                QString rid;
                if (!cleared.isNull() && cleared.save(&buffer, "PNG")) {
                    bool added = false;
                    rid = doc.addPartMedia(k.part, png, QStringLiteral("png"), QStringLiteral("image/png"), &added);
                    if (added && doc.mediaBytes() > doc.mediaLimit) {
                        doc.removePartMedia(k.part, rid);
                        rid.clear();
                    }
                }
                made.insert(k.key, rid);
            }
            const QString rid = made.value(k.key);
            if (rid.isEmpty() || rid == k.shown) continue;
            // (A picture with filters is made into its finished picture first: it is the shown one that is cleared, and the original and the settings go.)
            if (showOnly(doc, k, rid)) {
                ++n;
                doc.letGoOfPartMediaIfUnused(k.part, k.shown);
                if (k.filtered) doc.letGoOfPartMediaIfUnused(k.part, k.original);
            }
        }
        return n;
    }
    for (const KeptPicture &k : keptPictures(doc)) {
        if (!k.changeable || !k.filtered) continue;
        if (showOnly(doc, k, k.shown)) {
            ++n;
            doc.letGoOfPartMediaIfUnused(k.part, k.original);
        }
    }
    return n;
}

qint64 compressAllPictures(WriteDoc &doc, double ppi, bool deleteCropped, int *left)
{
    qint64 saved = 0;
    int made = 0;
    const WriteDoc::StepGroup group(doc);
    const QVector<KeptPicture> all = keptPictures(doc);
    for (const KeptPicture &k : all) {
        if (!k.changeable) continue;
        QString oldId, filteredOld;
        qint64 oldSize = 0, newSize = 0;
        const bool changed = changePicture(doc, k.position, [&](Model &m) {
            if (k.nested < 0) return compressGraphic(doc, k.part, m.graphic, double(m.cx) / kEmuPerPoint, ppi, deleteCropped, &oldId, &filteredOld, &oldSize, &newSize);
            // A picture in a text box, a group, or a fill: its blip and the crop after it are made as a picture of their own.
            QString text = QString::fromUtf8(m.graphic);
            const QVector<BlipSpan> spans = blipSpans(text);
            if (k.nested >= spans.size()) return false;
            const qsizetype from = spans[k.nested].start;
            qsizetype stop = text.indexOf(QStringLiteral("BlipFill>"), spans[k.nested].end, Qt::CaseInsensitive);
            stop = stop < 0 ? text.size() : stop + 9;
            double cut[4];
            QSizeF size;
            nestedCutAndSize(text, spans[k.nested].end, cut, &size);
            QByteArray piece = text.mid(from, stop - from).toUtf8();
            if (!compressGraphic(doc, k.part, piece, size.width(), ppi, deleteCropped, &oldId, &filteredOld, &oldSize, &newSize)) return false;
            text.replace(from, stop - from, QString::fromUtf8(piece));
            m.graphic = text.toUtf8();
            return true;
        }, k.nested >= 0, k.story, true, true);
        if (!changed) continue;
        doc.letGoOfPartMediaIfUnused(k.part, oldId);
        if (!filteredOld.isEmpty()) doc.letGoOfPartMediaIfUnused(k.part, filteredOld);
        saved += oldSize - newSize;
        made += filteredOld.isEmpty() ? 1 : 2;
    }
    if (left) *left = std::max(0, packagePictures(doc).references - made);
    return saved;
}

int keptPicturesInComments(const WriteDoc &doc, jp::PictureKept kind)
{
    int n = 0;
    for (const WriteDoc::KeptXmlPart &part : doc.keptXmlParts()) {
        if (!part.contentType.contains(QLatin1String("comments+xml"))) continue;
        const QString text = QString::fromUtf8(part.data);
        const QVector<BlipSpan> spans = blipSpans(text);
        for (const BlipSpan &span : spans) {
            if (kind == jp::PictureKept::CroppedAreas) {
                double cut[4];
                QSizeF size;
                nestedCutAndSize(text, span.end, cut, &size);
                if (cut[0] != 0 || cut[1] != 0 || cut[2] != 0 || cut[3] != 0) ++n;
            } else {
                office::PictureFxBlip blip;
                if (office::readPictureFxBlip(text.mid(span.start, span.end - span.start).toUtf8(), &blip) && blip.present) ++n;
            }
        }
    }
    return n;
}

// ---- Charts

namespace {

using office::Chart;

const char kChartContentType[] = "application/vnd.openxmlformats-officedocument.drawingml.chart+xml";
const char kChartRelationship[] = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart";

const office::Theme &chartTheme(const WriteDoc &doc)
{
    static const office::Theme standard = office::defaultTheme();
    return doc.theme() ? *doc.theme() : standard;
}

// The part a chart drawing names: the Id in its c:chart, and the bytes.
bool chartPartOf(const WriteDoc &doc, const QByteArray &graphic, QString *id, QByteArray *bytes)
{
    const qsizetype at = graphic.indexOf("<c:chart");
    if (at < 0) return false;
    static const QRegularExpression rid(QStringLiteral("r:id=\"([^\"]+)\""));
    const QRegularExpressionMatch m = rid.match(QString::fromUtf8(graphic.mid(at, 600)));
    if (!m.hasMatch()) return false;
    *id = m.captured(1);
    *bytes = doc.relatedPartData(*id);
    return !bytes->isEmpty();
}

// The part a relationship of the main part names (a chart's), and the workbook part the chart's own relationship `relId` names (its c:externalData).
QString mainTargetOf(const WriteDoc &doc, const QString &id)
{
    for (const office::Relationship &r : doc.mainRelationshipsForTest())
        if (r.id == id && !r.external) return r.target;
    return QString();
}

QString workbookTargetOf(const WriteDoc &doc, const QString &chartPart, const QString &relId)
{
    for (const office::Relationship &r : doc.relationshipsOfPart(chartPart))
        if (r.id == relId && !r.external) return r.target;
    return QString();
}

const char kWorkbookContentType[] = "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet";

void keptWorkbooksOf(const WriteDoc &doc, int *count, qint64 *bytes);

// The chart a part holds as the editing commands see it: one behind a workbook made here (sheet/chartbook.h) is read as a chart that holds its own numbers, and `own` says so.
bool readChartAsOwn(const WriteDoc &doc, const QString &id, const QByteArray &bytes, Chart *chart, bool *own = nullptr, bool *house = nullptr, Chart *raw = nullptr)
{
    Chart read;
    if (!office::readChart(bytes, chartTheme(doc), office::ColorMap(), &read)) return false;
    bool mine = false, kept = false;
    if (!read.externalDataId.isEmpty()) {
        const QByteArray book = doc.partData(workbookTargetOf(doc, mainTargetOf(doc, id), read.externalDataId));
        mine = !book.isEmpty() && office::sheet::chartKeepsOwnBook(read, bytes, book);
        // (a chart made here whose workbook a sheet's edit changed: it keeps the mark and still reads its block)
        kept = !mine && !book.isEmpty() && office::sheet::chartBookIsMarked(book) && office::sheet::chartReadsBlock(read);
    }
    *chart = mine || kept ? office::sheet::chartWithoutBook(read) : read;
    if (own) *own = mine;
    if (house) *house = kept;
    if (raw) *raw = read;
    return true;
}

// Whether the document has room for a chart's workbook of `bytes` that takes the place of one of `replaces` bytes (-1: none).
bool roomForBook(const WriteDoc &doc, qint64 bytes, qint64 replaces)
{
    int workbooks = 0;
    qint64 held = 0;
    keptWorkbooksOf(doc, &workbooks, &held);
    const jp::KeptChartLimits lim = jp::keptChartLimits();
    return bytes <= lim.workbook && workbooks + (replaces < 0 ? 1 : 0) <= lim.workbooks && held - std::max<qint64>(replaces, 0) + bytes <= lim.bytes;
}

// The links of a chart part with the one to its workbook set to `book` (taken out when `book` is empty).
QVector<office::Relationship> linksWithBook(const QVector<office::Relationship> &links, const QString &book)
{
    QVector<office::Relationship> out;
    bool set = false;
    for (office::Relationship r : links) {
        if (r.id == office::sheet::chartBookRelationshipId()) {
            if (book.isEmpty()) continue;
            r.target = book;
            set = true;
        }
        out << r;
    }
    if (!set && !book.isEmpty()) {
        office::Relationship r;
        r.id = office::sheet::chartBookRelationshipId();
        r.type = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/package");
        r.target = book;
        out << r;
    }
    return out;
}

// Writes the edited chart as a new part (so that Undo has the old one), with the workbook made from it behind it when it holds its own numbers (`own`) or held them in its part alone: the
// workbook is a new part only when it changed. A chart that can't be laid out in one, or the document has no room for, is written as it is.
bool writeEditedChart(WriteDoc &doc, Model &m, const QString &id, const QByteArray &old, Chart chart, bool own)
{
    const QString oldTarget = mainTargetOf(doc, id);
    QString oldBookPart;
    QByteArray oldBook;
    if (own) {
        oldBookPart = workbookTargetOf(doc, oldTarget, office::sheet::chartBookRelationshipId());
        oldBook = doc.partData(oldBookPart);
    }
    QByteArray book;
    bool keep = false;
    if (own || chart.externalDataId.isEmpty()) {
        Chart pointed = chart;
        if (office::sheet::chartMakeBook(pointed, &book)) {
            if (roomForBook(doc, book.size(), own ? oldBook.size() : -1)) {
                chart = pointed;
                keep = true;
            } else if (own) {
                ++doc.chartsLeftWorkbook;   // (it had a workbook of ours and the document has no room for the new one: it holds its numbers itself, and the window says so)
            }
        }
    }
    const QByteArray now = office::writeChartPart(chart);
    if (now.isEmpty() || (now == old && (!keep || book == oldBook))) return false;
    const QString rid = doc.addRelatedPart(QStringLiteral("/word/charts"), QStringLiteral("chart"), QStringLiteral("xml"), now, QString::fromLatin1(kChartContentType), QString::fromLatin1(kChartRelationship), oldTarget);
    const QString target = mainTargetOf(doc, rid);
    if (keep) {
        office::sheet::chartNoteOwnBook(now, book);
        if (book != oldBook) {
            const QString part = doc.addOwnedPart(QStringLiteral("/word/embeddings"), QStringLiteral("chartdata"), QStringLiteral("xlsx"), book, QString::fromLatin1(kWorkbookContentType));
            doc.setPartRelationships(target, linksWithBook(doc.relationshipsOfPart(target), part));
        }
    } else if (own) {
        doc.setPartRelationships(target, linksWithBook(doc.relationshipsOfPart(target), QString()));
    }
    if (!oldBookPart.isEmpty() && (!keep || book != oldBook)) doc.releaseRelatedPart(id, oldBookPart);
    m.graphic.replace("r:id=\"" + id.toUtf8() + "\"", "r:id=\"" + rid.toUtf8() + "\"");
    return true;
}

// Changes the chart the drawing at `position` names: the part is read, `edit` changes the model, and the part is written again as a new one (so that Undo has the old one).
bool editChart(WriteDoc &doc, int position, const std::function<bool(Chart &)> &edit)
{
    return changePicture(doc, position, [&](Model &m) {
        QString id;
        QByteArray old;
        if (!chartPartOf(doc, m.graphic, &id, &old)) return false;
        Chart chart, raw;
        bool own = false, house = false;
        if (!readChartAsOwn(doc, id, old, &chart, &own, &house, &raw)) return false;
        if (!office::chartIsFullyModeled(old)) {
            doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This chart has parts that JeffWrite does not change, so it is kept as it is.");
            return false;
        }
        if (!edit(chart)) return false;
        // (one made here whose workbook a sheet's edit changed keeps its workbook and references through a change that leaves its numbers as they are; else its workbook is made again from them)
        if (house && office::sheet::chartReattachRefs(raw, &chart)) return writeEditedChart(doc, m, id, old, chart, false);
        return writeEditedChart(doc, m, id, old, chart, own || house);
    });
}

} // namespace

ChartInfo chartAt(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return ChartInfo();
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return ChartInfo();
    Model m;
    if (!parseDrawing(atom.raw, &m)) return ChartInfo();
    QString id;
    QByteArray bytes;
    if (!chartPartOf(doc, m.graphic, &id, &bytes)) return ChartInfo();
    Chart chart;
    bool own = false, house = false;
    if (!readChartAsOwn(doc, id, bytes, &chart, &own, &house)) return ChartInfo();
    // (a chart that holds its numbers behind a workbook made here is one that holds its own)
    if (own || house) {
        ChartInfo info = office::sheet::chartInfoOf(chart, office::writeChartPart(chart));
        // (its sheet is the workbook made here: the chart that names it is the one that reads it)
        Chart raw;
        info.dataInSheet = info.valid && office::chartIsFullyModeled(bytes) && office::readChart(bytes, chartTheme(doc), office::ColorMap(), &raw) && office::sheet::embeddedChartSheetProblem(raw).isEmpty();
        return info;
    }
    // (a chart that reads a workbook kept with it says what the cells hold)
    QByteArray book;
    if (!chart.externalDataId.isEmpty()) book = doc.partData(workbookTargetOf(doc, mainTargetOf(doc, id), chart.externalDataId));
    return office::sheet::chartInfoOf(chart, bytes, book);
}

QByteArray chartWorkbookAt(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return QByteArray();
    Inline atom;
    Model m;
    if (!drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return QByteArray();
    QString id;
    QByteArray bytes;
    Chart chart;
    if (!chartPartOf(doc, m.graphic, &id, &bytes) || !office::readChart(bytes, chartTheme(doc), office::ColorMap(), &chart) || chart.externalDataId.isEmpty()) return QByteArray();
    // (a workbook made here is behind a chart that holds its own numbers: the window edits those as its own)
    if (office::sheet::chartKeepsOwnBook(chart, bytes, doc.partData(workbookTargetOf(doc, mainTargetOf(doc, id), chart.externalDataId)))) return QByteArray();
    return doc.partData(workbookTargetOf(doc, mainTargetOf(doc, id), chart.externalDataId));
}

bool chartSheetSourceAt(const WriteDoc &doc, int position, Chart *chart, QByteArray *workbook, bool *ours)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    Model m;
    if (!drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return false;
    QString id;
    QByteArray bytes;
    Chart raw;
    if (!chartPartOf(doc, m.graphic, &id, &bytes) || !office::readChart(bytes, chartTheme(doc), office::ColorMap(), &raw) || raw.externalDataId.isEmpty()) return false;
    if (!office::chartIsFullyModeled(bytes) || !office::sheet::embeddedChartSheetProblem(raw).isEmpty()) return false;
    const QByteArray book = doc.partData(workbookTargetOf(doc, mainTargetOf(doc, id), raw.externalDataId));
    if (book.isEmpty()) return false;
    if (chart) *chart = raw;
    if (workbook) *workbook = book;
    if (ours) *ours = office::sheet::chartKeepsOwnBook(raw, bytes, book) || (office::sheet::chartBookIsMarked(book) && office::sheet::chartReadsBlock(raw));
    return true;
}

bool setChartSheet(WriteDoc &doc, int position, const QByteArray &book, const std::function<bool(office::Chart &)> &putValues)
{
    return changePicture(doc, position, [&](Model &m) {
        QString id;
        QByteArray old;
        if (!chartPartOf(doc, m.graphic, &id, &old)) return false;
        Chart chart;
        if (!office::readChart(old, chartTheme(doc), office::ColorMap(), &chart) || chart.externalDataId.isEmpty() || book.isEmpty() || book.size() > office::sheet::kMostEmbeddedWorkbookBytes) return false;
        if (!office::chartIsFullyModeled(old)) {
            doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This chart has parts that JeffWrite does not change, so it is kept as it is.");
            return false;
        }
        const QString oldTarget = mainTargetOf(doc, id);
        const QString oldBook = workbookTargetOf(doc, oldTarget, chart.externalDataId);
        const QByteArray was = oldBook.isEmpty() ? QByteArray() : doc.partData(oldBook);
        if (was.isEmpty() || !putValues(chart)) return false;
        const QByteArray now = office::writeChartPart(chart);
        if (now.isEmpty() || (now == old && book == was)) return false;
        // The workbook and the chart's stored values are both put in new parts, so that Undo has the old ones (and one step has both).
        const QString rid = doc.addRelatedPart(QStringLiteral("/word/charts"), QStringLiteral("chart"), QStringLiteral("xml"), now, QString::fromLatin1(kChartContentType), QString::fromLatin1(kChartRelationship), oldTarget);
        if (book != was) {
            const QString part = doc.addOwnedPart(QStringLiteral("/word/embeddings"), QStringLiteral("chartdata"), QStringLiteral("xlsx"), book, QString::fromLatin1(kWorkbookContentType));
            doc.retargetPartRelationship(mainTargetOf(doc, rid), chart.externalDataId, part);
        }
        doc.releaseRelatedPart(id, oldBook);
        m.graphic.replace("r:id=\"" + id.toUtf8() + "\"", "r:id=\"" + rid.toUtf8() + "\"");
        return true;
    });
}

bool setChartWorkbookData(WriteDoc &doc, int position, const ChartData &data)
{
    return changePicture(doc, position, [&](Model &m) {
        QString id;
        QByteArray old;
        if (!chartPartOf(doc, m.graphic, &id, &old)) return false;
        Chart chart;
        if (!office::readChart(old, chartTheme(doc), office::ColorMap(), &chart) || chart.externalDataId.isEmpty()) return false;
        if (!office::chartIsFullyModeled(old)) {
            doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This chart has parts that JeffWrite does not change, so it is kept as it is.");
            return false;
        }
        // The cells of the workbook and the values the chart stores of them, from the grid; both are put in new parts, so that Undo has the old ones.
        const QString oldTarget = mainTargetOf(doc, id);
        const QString oldBook = workbookTargetOf(doc, oldTarget, chart.externalDataId);
        const QByteArray book = oldBook.isEmpty() ? QByteArray() : doc.partData(oldBook);
        QByteArray made;
        if (!office::sheet::embeddedChartSetData(chart, book, data, &made)) return false;
        const QByteArray now = office::writeChartPart(chart);
        if (now.isEmpty() || (now == old && made == book)) return false;
        const QString rid = doc.addRelatedPart(QStringLiteral("/word/charts"), QStringLiteral("chart"), QStringLiteral("xml"), now, QString::fromLatin1(kChartContentType), QString::fromLatin1(kChartRelationship), oldTarget);
        if (made != book) {
            const QString part = doc.addOwnedPart(QStringLiteral("/word/embeddings"), QStringLiteral("chartdata"), QStringLiteral("xlsx"), made, QString::fromLatin1(kWorkbookContentType));
            doc.retargetPartRelationship(mainTargetOf(doc, rid), chart.externalDataId, part);
        }
        doc.releaseRelatedPart(id, oldBook);
        m.graphic.replace("r:id=\"" + id.toUtf8() + "\"", "r:id=\"" + rid.toUtf8() + "\"");
        return true;
    });
}

bool readChartAt(const WriteDoc &doc, int position, Chart *chart)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    Inline atom;
    if (!drawingAtomOf(formatAfter(story, position), &atom)) return false;
    Model m;
    if (!parseDrawing(atom.raw, &m)) return false;
    QString id;
    QByteArray bytes;
    if (!chartPartOf(doc, m.graphic, &id, &bytes)) return false;
    return readChartAsOwn(doc, id, bytes, chart);
}

office::Theme chartThemeOf(const WriteDoc &doc) { return chartTheme(doc); }

bool changeChartAt(WriteDoc &doc, int position, const std::function<void(Chart *)> &edit)
{
    return editChart(doc, position, [&](Chart &chart) {
        edit(&chart);
        return true;
    });
}

namespace {

// The chart whose part the relationship `rid` names, in line with the text at the cursor (the part is let go again when it can't be put there).
PictureResult putChartAtom(WriteDoc &doc, QTextCursor &c, const QString &rid, const QSizeF &size)
{
    const QSizeF made = size.isEmpty() ? QSizeF(360, 216) : QSizeF(std::clamp(size.width(), kLeastPictureSize, kMostPictureSize), std::clamp(size.height(), kLeastPictureSize, kMostPictureSize));
    Model m;
    m.floating = false;
    m.wrap = PictureWrap::Inline;
    m.cx = emuOf(made.width());
    m.cy = emuOf(made.height());
    const int id = doc.nextDrawingId(doc.story());
    m.docPr = {{"id", quote(QByteArray::number(id))}, {"name", quote(QByteArray("Chart ") + QByteArray::number(id))}};
    m.frameProps = "<wp:cNvGraphicFramePr/>";
    m.graphic = "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" + rid.toUtf8() +
                "\"/></a:graphicData></a:graphic>";
    Inline atom;
    atom.kind = Inline::RunAtom;
    atom.tag = QStringLiteral("drawing");
    atom.raw = drawingXml(m);
    if (!insertDrawing(doc, c, atom)) {
        doc.removeMedia(rid);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put here, or this document holds as many pictures and drawn objects as JeffWrite can show.");
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

} // namespace

PictureResult insertChart(WriteDoc &doc, QTextCursor &c, ChartForm form, const ChartData &data, const QSizeF &size)
{
    if (c.document() != doc.story()) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put in a header, a footer, or a note yet.");
        return PictureResult::Refused;
    }
    if (!office::sheet::chartDataIsUsable(data)) return PictureResult::Unreadable;
    Chart chart = office::sheet::chartOfData(form, data, chartTheme(doc));
    // (a chart made here has a workbook behind it, as another program's has; one that can't be given one, or the document has no room for, holds its numbers itself)
    QByteArray book;
    Chart pointed = chart;
    const bool made = office::sheet::chartMakeBook(pointed, &book);
    const bool keep = made && roomForBook(doc, book.size(), -1);
    if (made && !keep) ++doc.chartsLeftWorkbook;   // (a limit of what a document keeps: the chart holds its numbers itself, and the window says so)
    if (keep) chart = pointed;
    const QByteArray part = office::writeChartPart(chart);
    if (part.isEmpty()) return PictureResult::Refused;
    const QString rid = doc.addRelatedPart(QStringLiteral("/word/charts"), QStringLiteral("chart"), QStringLiteral("xml"), part, QString::fromLatin1(kChartContentType), QString::fromLatin1(kChartRelationship));
    if (keep) {
        office::sheet::chartNoteOwnBook(part, book);
        const QString partName = doc.addOwnedPart(QStringLiteral("/word/embeddings"), QStringLiteral("chartdata"), QStringLiteral("xlsx"), book, QString::fromLatin1(kWorkbookContentType));
        doc.setPartRelationships(mainTargetOf(doc, rid), linksWithBook(doc.relationshipsOfPart(mainTargetOf(doc, rid)), partName));
    }
    const PictureResult put = putChartAtom(doc, c, rid, size);
    return put;
}

namespace {

// What the chart workbooks the document keeps come to now: how many, and their bytes (a chart's workbook is a part its chart part names by a package relationship).
void keptWorkbooksOf(const WriteDoc &doc, int *count, qint64 *bytes)
{
    *count = 0;
    *bytes = 0;
    for (const QString &part : doc.partsWithRelationships())
        for (const office::Relationship &r : doc.relationshipsOfPart(part))
            if (!r.external && r.type.endsWith(QLatin1String("/package"))) {
                ++*count;
                *bytes += doc.partData(r.target).size();
            }
}

// The folder and name a kept part of a chart is given in the document, by what it is.
void nameOfKeptPart(const QString &name, const QString &type, QString *folder, QString *base, QString *extension)
{
    *extension = QFileInfo(name).suffix().isEmpty() ? QStringLiteral("xml") : QFileInfo(name).suffix();
    if (type.contains(QLatin1String("spreadsheetml"))) {
        *folder = QStringLiteral("/word/embeddings");
        *base = QStringLiteral("chartdata");
    } else {
        *folder = QStringLiteral("/word/charts");
        *base = QStringLiteral("chartpart");
    }
}

} // namespace

namespace {

// The relationships of a part a copy carries: the ones that name a part the document has. A link to a part that is not there ("/word/gone.bin", "../../x"), or out of the file, is dropped when the copy is made
// (no part, no relationship written); `dropped` collects the Ids of what was dropped, so the XML that names them is made whole. External links (a workbook kept elsewhere) are dropped the same way: a chart linked
// to a workbook outside the file pastes without that link.
QVector<office::Relationship> linksCarried(const WriteDoc &doc, const QVector<office::Relationship> &links, QSet<QString> *dropped)
{
    QVector<office::Relationship> out;
    for (const office::Relationship &r : links) {
        if (!r.external && !doc.partData(r.target).isEmpty()) out.push_back(r);
        else dropped->insert(r.id);
    }
    return out;
}

// XML that names the Ids in `dropped` without them: the elements that only link a chart to data or a drawing are taken out (the chart then draws from the numbers it stores); `broken` when something else still
// names one (a picture a fill uses), so the chart cannot be drawn whole without it.
QByteArray withoutDroppedLinks(const QByteArray &xml, const QSet<QString> &dropped, bool *broken)
{
    if (dropped.isEmpty()) return xml;
    // (Only the Ids the XML names are looked for, and no more than a few: a file that names many that are gone is not made whole.)
    static const QRegularExpression named(QStringLiteral("\\br:\\w+=\"([^\"]*)\""));
    QString text = QString::fromUtf8(xml);
    QSet<QString> gone;
    for (QRegularExpressionMatchIterator it = named.globalMatch(text); it.hasNext();) {
        const QString id = it.next().captured(1);
        if (dropped.contains(id)) gone.insert(id);
        if (gone.size() > 16) {
            *broken = true;
            return xml;
        }
    }
    for (const QString &id : std::as_const(gone)) {
        const QString quoted = QRegularExpression::escape(id);
        const QRegularExpression whole(QStringLiteral("<(\\w+:)?externalData\\b[^>]*\"%1\"[^>]*?(/>|>.*?</(\\w+:)?externalData>)").arg(quoted), QRegularExpression::DotMatchesEverythingOption);
        const QRegularExpression shapes(QStringLiteral("<(\\w+:)?userShapes\\b[^>]*\"%1\"[^>]*?/>").arg(quoted));
        text.remove(whole);
        text.remove(shapes);
        const QRegularExpression stillNamed(QStringLiteral("\\br:\\w+=\"%1\"").arg(quoted));
        if (text.contains(stillNamed)) *broken = true;
    }
    return text.toUtf8();
}

} // namespace

ChartCopy chartCopyOf(const WriteDoc &doc, const QString &id)
{
    ChartCopy out;
    QString target;
    for (const office::Relationship &r : doc.mainRelationships())
        if (r.id == id && !r.external && r.type.endsWith(QLatin1String("/chart"))) target = r.target;
    if (target.isEmpty()) return out;
    out.xml = doc.partData(target, &out.contentType);
    if (out.xml.isEmpty()) return out;
    QSet<QString> dropped;
    out.rels = linksCarried(doc, doc.relationshipsOfPart(target), &dropped);
    out.xml = withoutDroppedLinks(out.xml, dropped, &out.broken);
    const jp::KeptChartLimits limits = jp::keptChartLimits();
    QSet<QString> seen{target.toLower()};
    QStringList queue;
    for (const office::Relationship &r : std::as_const(out.rels)) queue << r.target;
    qint64 bytes = 0;
    for (qsizetype i = 0; i < queue.size(); ++i) {
        if (seen.contains(queue[i].toLower())) continue;
        seen.insert(queue[i].toLower());
        ChartCopy::Part part;
        part.name = queue[i];
        part.data = doc.partData(part.name, &part.contentType);
        QSet<QString> partDropped;
        part.rels = linksCarried(doc, doc.relationshipsOfPart(part.name), &partDropped);
        if (part.contentType.endsWith(QLatin1String("xml"))) part.data = withoutDroppedLinks(part.data, partDropped, &out.broken);
        bytes += part.data.size();
        if (out.parts.size() + 1 > limits.parts || bytes > limits.copied) {
            out.parts.clear();
            out.tooLarge = true;
            return out;
        }
        for (const office::Relationship &r : std::as_const(part.rels)) queue << r.target;
        out.parts.push_back(part);
    }
    return out;
}

qint64 ChartCopy::bytes() const
{
    qint64 n = xml.size();
    for (const Part &part : parts) n += part.data.size();
    return n;
}

// What a chart copy would add to the document: the workbooks it keeps and their bytes; false when it cannot go in whatever the document holds (too large, a part past the most a workbook is).
static bool chartNeeds(const ChartCopy &copy, const jp::KeptChartLimits &limits, int *workbooks, qint64 *bytes)
{
    bool fits = !copy.tooLarge && !copy.broken && copy.parts.size() <= limits.parts;
    auto countBooks = [&](const QVector<office::Relationship> &links) {
        for (const office::Relationship &r : links)
            if (!r.external && r.type.endsWith(QLatin1String("/package"))) ++*workbooks;
    };
    countBooks(copy.rels);
    for (const ChartCopy::Part &part : copy.parts) {
        countBooks(part.rels);
        *bytes += part.data.size();
        if (part.data.size() > limits.workbook) fits = false;
    }
    return fits;
}

QString chartsRefusal(const WriteDoc &doc, const QVector<const ChartCopy *> &copies)
{
    const jp::KeptChartLimits limits = jp::keptChartLimits();
    int workbooks = 0;
    qint64 mine = 0;
    bool fits = true;
    for (const ChartCopy *copy : copies) {
        if (copy->broken) return QCoreApplication::translate("jp::write::Pictures", "Nothing is pasted, because a chart in this copy refers to a part that is not in the document it came from.");
        fits = chartNeeds(*copy, limits, &workbooks, &mine) && fits;
    }
    if (fits && workbooks > 0) {
        int held = 0;
        qint64 bytes = 0;
        keptWorkbooksOf(doc, &held, &bytes);
        fits = held + workbooks <= limits.workbooks && bytes + mine <= limits.bytes;
    }
    if (fits) return QString();
    return QCoreApplication::translate("jp::write::Pictures", "Nothing is pasted, because this document already holds as many charts with data as JeffWrite keeps, or a chart's data is too large.");
}

QString putChartCopy(WriteDoc &doc, const ChartCopy &copy, QString *problem)
{
    // (All or none of it goes in: the limits are checked, for the whole paste, before the first chart is put in. A document's own check here is for a caller that puts in one.)
    if (const QString refusal = chartsRefusal(doc, {&copy}); !refusal.isEmpty()) {
        *problem = refusal;
        return QString();
    }
    QHash<QString, QString> names;
    const QString rid = doc.addRelatedPart(QStringLiteral("/word/charts"), QStringLiteral("chart"), QStringLiteral("xml"), copy.xml, QString::fromLatin1(kChartContentType), QString::fromLatin1(kChartRelationship));
    const QString chartPart = doc.mainRelationship(rid).target;
    for (const ChartCopy::Part &part : copy.parts) {
        QString folder, base, extension;
        nameOfKeptPart(part.name, part.contentType, &folder, &base, &extension);
        names.insert(part.name, doc.addOwnedPart(folder, base, extension, part.data, part.contentType));
    }
    // (A link the copy did not carry, to a part that is not there or to a file outside, is not made; a link to a part of the copy goes to the part made for it.)
    auto linksOf = [&names](const QVector<office::Relationship> &links) {
        QVector<office::Relationship> out;
        for (office::Relationship r : links) {
            r.target = names.value(r.target);
            if (!r.external && !r.target.isEmpty()) out.push_back(r);
        }
        return out;
    };
    if (const auto own = linksOf(copy.rels); !own.isEmpty()) doc.setPartRelationships(chartPart, own);
    for (const ChartCopy::Part &part : copy.parts)
        if (const auto own = linksOf(part.rels); !own.isEmpty()) doc.setPartRelationships(names.value(part.name), own);
    return rid;
}

PictureResult insertChartFromFile(WriteDoc &doc, QTextCursor &c, const jp::ChartFile &file, int index, QStringList *told, QString *problem)
{
    if (c.document() != doc.story()) {
        *problem = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put in a header, a footer, or a note yet.");
        return PictureResult::Refused;
    }
    jp::ChartTaken taken;
    if (!jp::takeChartFromFile(file, index, chartTheme(doc), 2, true, &taken)) {
        *problem = taken.problem;
        return PictureResult::Unreadable;
    }
    // The workbooks a document keeps are bounded as a presentation's are: this many, and this many bytes of all their kept parts. A chart past them comes with its numbers.
    QJsonObject parts = taken.entry.value(QStringLiteral("parts")).toObject();
    if (!parts.isEmpty()) {
        int workbooks = 0;
        qint64 bytes = 0, mine = 0;
        keptWorkbooksOf(doc, &workbooks, &bytes);
        for (const QJsonValue &v : std::as_const(parts)) mine += QByteArray::fromBase64(v.toObject().value(QStringLiteral("data")).toString().toLatin1()).size();
        const jp::KeptChartLimits limits = jp::keptChartLimits();
        if (workbooks + 1 > limits.workbooks || bytes + mine > limits.bytes) {
            if (!jp::takeChartFromFile(file, index, chartTheme(doc), 2, false, &taken)) {
                *problem = taken.problem;
                return PictureResult::Unreadable;
            }
            taken.told << QCoreApplication::translate("jp::Editor", "%n chart(s) could not keep their workbook, so only the numbers the chart shows are kept.", nullptr, 1);
            parts = QJsonObject();
        }
    }
    // The chart part, then each part it keeps under a name of the document's own; each part's links name the new names.
    QString rid;
    QStringList addedParts;   // every part this insert put in, let go again if the chart can't be put in the text
    if (parts.isEmpty()) {
        rid = doc.addRelatedPart(QStringLiteral("/word/charts"), QStringLiteral("chart"), QStringLiteral("xml"), taken.xml, QString::fromLatin1(kChartContentType), QString::fromLatin1(kChartRelationship));
        addedParts << doc.mainRelationshipsForTest().last().target;
    } else {
        const QString main = taken.entry.value(QStringLiteral("main")).toString();
        QHash<QString, QString> names;
        for (auto it = parts.constBegin(); it != parts.constEnd(); ++it) {
            const QJsonObject part = it.value().toObject();
            const QByteArray data = QByteArray::fromBase64(part.value(QStringLiteral("data")).toString().toLatin1());
            if (it.key() == main) {
                rid = doc.addRelatedPart(QStringLiteral("/word/charts"), QStringLiteral("chart"), QStringLiteral("xml"), data, QString::fromLatin1(kChartContentType), QString::fromLatin1(kChartRelationship));
                names.insert(it.key(), doc.mainRelationshipsForTest().last().target);
                addedParts << names.value(it.key());
            } else {
                QString folder, base, extension;
                nameOfKeptPart(it.key(), part.value(QStringLiteral("type")).toString(), &folder, &base, &extension);
                names.insert(it.key(), doc.addOwnedPart(folder, base, extension, data, part.value(QStringLiteral("type")).toString()));
                addedParts << names.value(it.key());
            }
        }
        for (auto it = parts.constBegin(); it != parts.constEnd(); ++it) {
            QVector<office::Relationship> rels;
            for (const QJsonValue &v : it.value().toObject().value(QStringLiteral("rels")).toArray()) {
                const QJsonObject link = v.toObject();
                office::Relationship r;
                r.id = link.value(QStringLiteral("id")).toString();
                r.type = link.value(QStringLiteral("type")).toString();
                r.target = names.value(link.value(QStringLiteral("target")).toString());
                if (!r.target.isEmpty()) rels.push_back(r);
            }
            if (!rels.isEmpty()) doc.setPartRelationships(names.value(it.key()), rels);
        }
    }
    const PictureResult result = putChartAtom(doc, c, rid, QSizeF());
    if (result != PictureResult::Ok) {
        for (const QString &part : std::as_const(addedParts)) doc.discardPart(part);
        *problem = doc.pictureNotice;
        return result;
    }
    // (A chart whose numbers the grid can't change is told, once, with the grid's own reason, as the other programs tell it.)
    const int at = c.position() - 1;
    Chart put;
    if (const ChartInfo info = chartAt(doc, at); info.valid && !info.dataEditable && readChartAt(doc, at, &put)) taken.told << jp::chartShownAsItIsText(put, chartWorkbookAt(doc, at));
    *told = taken.told;
    return PictureResult::Ok;
}

namespace {

constexpr char kObjectRelationship[] = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/package";

QString objectContentType(office::ole::Kind kind)
{
    return kind == office::ole::Kind::Sheet ? QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet") : QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document");
}

bool isObjectRelationship(const office::Relationship &r) { return !r.external && (r.type.endsWith(QLatin1String("/package")) || r.type.endsWith(QLatin1String("/oleObject"))); }

// What the body holds of objects, found by walking its atoms: kept between inserts (the walk is done again only when the text has changed since), and added to by the insert that made the change.
struct ObjectUse {
    QString objectId, pictureId;   // the relationships of the package and of the picture (empty for an atom that can't be read)
    qint64 atomBytes = 0;          // for an atom that can't be read (too large): what it is, counted as the picture of an object
};
struct BodyObjects {
    QPointer<QTextDocument> story;
    int revision = -1;
    QVector<ObjectUse> uses;
    bool hasShapeType = false;     // the body defines the picture shape its objects name
    qint64 highestShape = 1023;    // the highest _x0000_i number a shape of the body has
};
BodyObjects &bodyObjectsCache()
{
    static BodyObjects cache;
    return cache;
}

void noteShapeIds(const QByteArray &bytes, qint64 *highest)
{
    static const QByteArray mark("_x0000_i");
    for (qsizetype at = bytes.indexOf(mark); at >= 0; at = bytes.indexOf(mark, at + mark.size())) {
        qint64 n = 0;
        for (qsizetype i = at + mark.size(); i < bytes.size() && i < at + mark.size() + 12 && bytes[i] >= '0' && bytes[i] <= '9'; ++i) n = n * 10 + (bytes[i] - '0');
        *highest = std::max(*highest, n);
    }
}

const BodyObjects &bodyObjectsOf(const WriteDoc &doc)
{
    BodyObjects &cache = bodyObjectsCache();
    const QTextDocument *story = doc.story();
    if (cache.story == story && cache.revision == story->revision()) return cache;
    cache = BodyObjects();
    cache.story = doc.story();
    cache.revision = story->revision();
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            const QByteArray bytes = storedBytes(cf, prop::Atom);
            if (bytes.contains("_x0000_t75") && bytes.contains("shapetype")) cache.hasShapeType = true;
            noteShapeIds(bytes, &cache.highestShape);
            if (!bytes.contains("OLEObject")) continue;
            const QByteArray raw = unpackAtom(bytes).raw;
            const std::optional<ObjectRefs> refs = objectRefsOf(raw);
            // (An atom too large to read is still an object: it counts by its size.)
            if (!refs) cache.uses.push_back(ObjectUse{QString(), QString(), std::max<qint64>(raw.size(), 1)});
            else cache.uses.push_back(ObjectUse{refs->objectId, refs->pictureId, 0});
        }
    // (The shapes of the other parts that hold text, headers and footers and notes, have numbers of the same series: a new one is past them too.)
    for (const QString &name : doc.packagePartNames()) {
        const QString lower = name.toLower();
        if (!lower.startsWith(QLatin1String("/word/")) || !lower.endsWith(QLatin1String(".xml")) || lower == QLatin1String("/word/document.xml")) continue;
        if (lower.contains(QLatin1String("header")) || lower.contains(QLatin1String("footer")) || lower.contains(QLatin1String("notes"))) noteShapeIds(doc.partData(name), &cache.highestShape);
    }
    return cache;
}

// The target of a relationship of the main part, lower-cased, or nothing.
QString objectTargetOf(const WriteDoc &doc, const QString &id)
{
    for (const office::Relationship &r : doc.mainRelationships())
        if (r.id == id && !r.external) return r.target.toLower();
    return QString();
}

// The picture of each object that a part other than the main one holds (a header, a footer): by the Id of the object's link, the name of the picture's part (lower-cased); an object whose
// picture is missing or not an internal part is left out.
QHash<QString, QString> objectPicturesOf(const WriteDoc &doc, const QString &owner, const QVector<office::Relationship> &rels)
{
    QHash<QString, QString> out;
    const QByteArray xml = doc.partData(owner);
    static const QByteArray open("<w:object"), close("</w:object>");
    for (qsizetype at = xml.indexOf(open); at >= 0; at = xml.indexOf(open, at + open.size())) {
        const qsizetype end = xml.indexOf(close, at);
        if (end < 0) break;
        const std::optional<ObjectRefs> refs = objectRefsOf(xml.mid(at, end + close.size() - at));
        if (!refs || refs->pictureId.isEmpty()) continue;
        for (const office::Relationship &r : rels)
            if (r.id == refs->pictureId && !r.external) out.insert(refs->objectId, r.target.toLower());
    }
    return out;
}

// What the document's objects come to, taken in as a budget: the packages of every part that names one (the body, headers, footers, notes, text boxes, and the parts kept as they were), each
// counted once, and the pictures of the body's objects; an atom too large to read counts by its size. The object named by `leave` (a relationship Id of the main part) is not counted: the
// one a new package takes the place of. False if they are over the caps already.
bool objectBudgetOf(const WriteDoc &doc, const QString &leave, office::ole::ObjectBudget *budget)
{
    QSet<QString> seen, pictures;
    for (const ObjectUse &use : bodyObjectsOf(doc).uses) {
        if (use.objectId.isEmpty()) {
            if (!budget->admit(0, use.atomBytes)) return false;
            continue;
        }
        if (use.objectId == leave) continue;
        const QString target = objectTargetOf(doc, use.objectId);
        const bool again = !target.isEmpty() && seen.contains(target);
        const qint64 part = again ? 0 : doc.relatedPartData(use.objectId).size();
        const qint64 picture = use.pictureId.isEmpty() || pictures.contains(use.pictureId) ? 0 : doc.relatedPartData(use.pictureId).size();
        if (!target.isEmpty()) seen.insert(target);
        pictures.insert(use.pictureId);
        if (!budget->admit(part, picture)) return false;
    }
    // The packages that other parts name, and those of the main part that no object of the body names (a header's, a text box's, a kept part's).
    QStringList owners = doc.partsWithRelationships();
    owners.prepend(QString());
    QSet<QString> partPictures;   // by part name: a picture two objects of other parts show is counted once
    for (const QString &owner : std::as_const(owners)) {
        const QVector<office::Relationship> rels = owner.isEmpty() ? doc.mainRelationships() : doc.relationshipsOfPart(owner);
        const QHash<QString, QString> pictureOf = owner.isEmpty() ? QHash<QString, QString>() : objectPicturesOf(doc, owner, rels);   // the object's link Id -> the picture's part
        for (const office::Relationship &r : rels) {
            if (!isObjectRelationship(r) || (owner.isEmpty() && r.id == leave)) continue;
            const QString target = r.target.toLower();
            if (seen.contains(target)) continue;
            seen.insert(target);
            const QString picture = pictureOf.value(r.id);
            const bool pictureNew = !picture.isEmpty() && !partPictures.contains(picture);
            if (!picture.isEmpty()) partPictures.insert(picture);
            if (!budget->admit(doc.partData(r.target).size(), pictureNew ? doc.partData(picture).size() : 0)) return false;
        }
    }
    return true;
}

} // namespace

QString objectsRefusal(const WriteDoc &doc, const QVector<qint64> &sizes)
{
    office::ole::ObjectBudget budget;
    bool fits = objectBudgetOf(doc, QString(), &budget);
    for (qint64 size : sizes) fits = fits && budget.admit(size, 0);
    if (fits) return QString();
    return QCoreApplication::translate("jp::write::Pictures", "Nothing is pasted, because this document already holds as many objects as JeffWrite keeps, or an object is too large.");
}

QString putObjectCopy(WriteDoc &doc, const QByteArray &bytes, const QString &extension, const QString &contentType, const QString &relationshipType, QString *problem)
{
    if (const QString refusal = objectsRefusal(doc, {qint64(bytes.size())}); !refusal.isEmpty()) {
        *problem = refusal;
        return QString();
    }
    return doc.addRelatedPart(QStringLiteral("/word/embeddings"), QStringLiteral("object"), extension, bytes, contentType, relationshipType);
}

namespace {

// The package and the picture of an object put in the document, and the Ids of their relationships.
bool putObjectParts(WriteDoc &doc, const office::ole::EmbeddedObject &object, QString *objectId, QString *pictureId, bool *pictureAdded)
{
    const QString extension = office::ole::extensionOf(object.kind());
    *objectId = doc.addRelatedPart(QStringLiteral("/word/embeddings"), QStringLiteral("object"), extension, object.partBytes, objectContentType(object.kind()), QString::fromLatin1(kObjectRelationship));
    *pictureId = doc.addMedia(object.previewPng, QStringLiteral("png"), QStringLiteral("image/png"), pictureAdded);
    if (!pictureId->isEmpty()) return true;
    doc.removeMedia(*objectId);
    return false;
}

QSizeF objectSize(const office::ole::EmbeddedObject &object, const QSizeF &size)
{
    const QSizeF own(double(object.widthEmu) / office::ole::kEmuPerPoint, double(object.heightEmu) / office::ole::kEmuPerPoint);
    const QSizeF made = size.isEmpty() ? own : size;
    return QSizeF(std::clamp(made.width(), kLeastPictureSize, kMostPictureSize), std::clamp(made.height(), kLeastPictureSize, kMostPictureSize));
}

bool objectAtomOf(const QTextDocument *story, int position, Inline *atom)
{
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    const QTextCharFormat cf = formatAfter(story, position);
    if (!cf.hasProperty(prop::Atom) || cf.hasProperty(prop::TrackedDeleted)) return false;
    *atom = unpackAtom(storedBytes(cf, prop::Atom));
    return atom->kind == Inline::RunAtom && atom->tag == QLatin1String("object");
}

} // namespace

PictureResult insertObject(WriteDoc &doc, QTextCursor &c, const office::ole::EmbeddedObject &object, const QSizeF &size)
{
    if (c.document() != doc.story()) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put in a header, a footer, or a note yet.");
        return PictureResult::Refused;
    }
    if (!object.isOurs || object.previewPng.isEmpty() || object.partBytes.isEmpty()) return PictureResult::Refused;
    office::ole::ObjectBudget budget;
    if (!objectBudgetOf(doc, QString(), &budget) || !budget.admit(object.partBytes.size(), object.previewPng.size())) return PictureResult::Refused;
    const QSizeF made = objectSize(object, size);
    QString objectId, pictureId;
    bool pictureAdded = false;
    if (!putObjectParts(doc, object, &objectId, &pictureId, &pictureAdded)) return PictureResult::Refused;
    Inline atom;
    atom.kind = Inline::RunAtom;
    atom.tag = QStringLiteral("object");
    // (The shape's number is past every one the body has, and the shape's definition is put in the first object of a body that has none.)
    const BodyObjects &body = bodyObjectsOf(doc);
    const int shapeNumber = int(std::max<qint64>(doc.nextDrawingId(doc.story()), body.highestShape - 1023));
    const bool shapeType = !body.hasShapeType;
    const int revision = body.revision;
    const bool plain = !c.hasSelection();
    atom.raw = objectXml(object.progId, objectId, pictureId, shapeNumber, made.width(), made.height(), shapeType);
    if (!insertDrawing(doc, c, atom)) {
        doc.removeMedia(objectId);
        if (pictureAdded) doc.removeMedia(pictureId);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A picture can't be put here, or this document holds as many pictures and drawn objects as JeffWrite can show.");
        return PictureResult::Refused;
    }
    // The count of the body goes on from what it was (the next insert need not walk the text again), if the insert changed nothing else.
    BodyObjects &cache = bodyObjectsCache();
    if (plain && cache.story == doc.story() && cache.revision == revision) {
        cache.uses.push_back(ObjectUse{objectId, pictureId, 0});
        cache.hasShapeType = true;
        cache.highestShape = std::max<qint64>(cache.highestShape, 1024 + shapeNumber);
        cache.revision = doc.story()->revision();
    }
    return PictureResult::Ok;
}

std::optional<office::ole::EmbeddedObject> objectAt(const WriteDoc &doc, int position)
{
    Inline atom;
    if (!objectAtomOf(doc.story(), position, &atom)) return std::nullopt;
    office::ole::ObjectBudget budget;
    auto related = [&doc](const QString &id) { return doc.relatedPartData(id); };
    std::optional<office::ole::EmbeddedObject> object = readObject(atom.raw, related, budget);
    if (!object) return std::nullopt;
    if (const auto refs = objectRefsOf(atom.raw))
        for (const office::Relationship &r : doc.mainRelationships())
            if (r.id == refs->objectId) object->origin = r.target;
    return object;
}

bool setObjectAt(WriteDoc &doc, int position, const office::ole::EmbeddedObject &object)
{
    QTextDocument *story = doc.story();
    Inline atom;
    if (!objectAtomOf(story, position, &atom) || isLocked(story->findBlock(position))) return false;
    // (Only an object of ours is changed: another program's is kept as it is.)
    if (const auto now = objectAt(doc, position); !now || !now->isOurs) return false;
    if (!object.isOurs || object.previewPng.isEmpty() || object.partBytes.isEmpty()) return false;
    const std::optional<ObjectRefs> refs = objectRefsOf(atom.raw);
    if (!refs) return false;
    office::ole::ObjectBudget budget;
    if (!objectBudgetOf(doc, refs->objectId, &budget) || !budget.admit(object.partBytes.size(), object.previewPng.size())) return false;
    QString objectId, pictureId;
    bool pictureAdded = false;
    if (!putObjectParts(doc, object, &objectId, &pictureId, &pictureAdded)) return false;
    QTextCharFormat cf = formatAfter(story, position);
    atom.raw = objectXmlWith(atom.raw, objectId, pictureId);
    cf.clearProperty(flow::fp::AnchorId);
    cf.clearProperty(tp::InlineObject);
    setStored(cf, prop::Atom, packAtom(atom));
    if (!doc.makeDrawnFormat(atom, &cf)) {
        doc.removeMedia(objectId);
        if (pictureAdded) doc.removeMedia(pictureId);
        return false;
    }
    QTextCursor edit(story);
    edit.setPosition(position);
    edit.setPosition(position + 1, QTextCursor::KeepAnchor);
    const QTextCharFormat was = formatAfter(story, position);
    edit.setCharFormat(cf);
    doc.retireDrawnForm(was);
    doc.keepObjectsForTheHistory();
    // The old package and picture are let go of (left out of the file when nothing names them any more, kept for the steps of the history that bring them back).
    doc.releaseRelatedPart(refs->objectId, QString());
    if (!refs->pictureId.isEmpty() && refs->pictureId != pictureId) doc.letGoOfMediaIfUnused(refs->pictureId);
    return true;
}

QVector<int> objectsOfPackage(const WriteDoc &doc, const QString &origin)
{
    QVector<int> found;
    QSet<QString> ids;
    for (const office::Relationship &r : doc.mainRelationships())
        if (r.target == origin) ids.insert(r.id);
    if (ids.isEmpty()) return found;
    const QTextDocument *story = doc.story();
    for (QTextBlock b = story->begin(); b.isValid() && found.size() < office::ole::limits().objects; b = b.next()) {
        const QString text = b.text();
        for (int i = 0; i < text.size(); ++i) {
            Inline atom;
            if (text.at(i) != QChar::ObjectReplacementCharacter || !objectAtomOf(story, b.position() + i, &atom)) continue;
            if (const auto refs = objectRefsOf(atom.raw); refs && ids.contains(refs->objectId)) found.push_back(b.position() + i);
        }
    }
    return found;
}

bool setChartForm(WriteDoc &doc, int position, ChartForm form)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetForm(chart, form, chartTheme(doc)); });
}

bool setChartTitle(WriteDoc &doc, int position, bool shown, const QString &text)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetTitle(chart, shown, text); });
}

bool setChartLegend(WriteDoc &doc, int position, const QString &legendPosition)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetLegend(chart, legendPosition); });
}

bool setChartDataLabels(WriteDoc &doc, int position, bool shown)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetDataLabels(chart, shown); });
}

bool setChartAxis(WriteDoc &doc, int position, ChartAxisKind which, bool shown)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetAxis(chart, which, shown); });
}

bool setChartGridlines(WriteDoc &doc, int position, ChartAxisKind which, bool major, bool minor)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetGridlines(chart, which, major, minor); });
}

bool setChartAxisTitle(WriteDoc &doc, int position, ChartAxisKind which, const QString &text)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetAxisTitle(chart, which, text); });
}

bool setChartStyle(WriteDoc &doc, int position, int style)
{
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetStyle(chart, style); });
}

bool setChartData(WriteDoc &doc, int position, const ChartData &data)
{
    if (!office::sheet::chartDataIsUsable(data)) return false;
    return editChart(doc, position, [&](Chart &chart) { return office::sheet::chartSetData(chart, data, chartTheme(doc)); });
}

PictureResult readPictureFile(const QString &path, QByteArray *bytes)
{
    // Only a regular file (a link to one too): a pipe would wait for a writer, and a device or a link to one has no end.
    if (!QFileInfo(path).isFile()) return PictureResult::Unreadable;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return PictureResult::Unreadable;
    const QByteArray data = f.read(kMostPictureBytes + 1);
    if (qint64(data.size()) > kMostPictureBytes) return PictureResult::TooLarge;
    *bytes = data;
    return PictureResult::Ok;
}

void clampKeepingRatio(double *width, double *height)
{
    if (!std::isfinite(*width) || *width <= 0) *width = kLeastPictureSize;
    if (!std::isfinite(*height) || *height <= 0) *height = kLeastPictureSize;
    const double big = std::max(*width, *height), small = std::min(*width, *height);
    double k = big > kMostPictureSize ? kMostPictureSize / big : 1;
    if (small * k < kLeastPictureSize) k = kLeastPictureSize / small;
    *width = std::clamp(*width * k, kLeastPictureSize, kMostPictureSize);
    *height = std::clamp(*height * k, kLeastPictureSize, kMostPictureSize);
}

QByteArray withDrawingId(const QByteArray &raw, int id)
{
    const qsizetype at = raw.indexOf("docPr");
    if (at < 0) return raw;
    const qsizetype key = raw.indexOf(" id=\"", at);
    if (key < 0 || key - at > 400) return raw;
    const qsizetype end = raw.indexOf('"', key + 5);
    if (end < 0) return raw;
    return raw.left(key + 5) + QByteArray::number(id) + raw.mid(end);
}

// ---- SVG graphics

int graphicsTooComplexToDraw(const WriteDoc &doc)
{
    int count = 0;
    for (const flow::FlowImage &image : doc.flow().images) {
        if (!image.graphic || image.format != QLatin1String("svg")) continue;
        const auto opened = svg::openRenderer(image.bytes);
        if (!opened) {
            ++count;   // (too much for the renderer to read)
            continue;
        }
        const QSizeF box = opened->viewBoxF().size();
        if (!(box.width() > 0 && box.height() > 0) || !std::isfinite(box.width()) || !std::isfinite(box.height())) continue;
        const double k = 2400.0 / std::max(box.width(), box.height());
        if (!svg::drawsWithin(image.bytes, QSize(std::max(1, int(std::lround(box.width() * k))), std::max(1, int(std::lround(box.height() * k)))))) ++count;
    }
    return count;
}

QByteArray graphicSvgAt(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return QByteArray();
    Inline atom;
    Model m;
    if (!drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return QByteArray();
    // (A barcode of ours has an SVG beside its PNG too, and is no graphic: it is made again from its settings.)
    if (!verifiedBarcode(doc, atom.raw, m.graphic).isEmpty()) return QByteArray();
    return graphicSvgOf(doc, m.graphic);
}

namespace {

// The size, in points, of the frame the graphic at `position` is shown in.
QSizeF graphicFrameAt(const WriteDoc &doc, int position)
{
    const QTextDocument *story = doc.story();
    Inline atom;
    Model m;
    if (!story || !drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return QSizeF();
    return QSizeF(double(m.cx) / kEmuPerPoint, double(m.cy) / kEmuPerPoint);
}

struct GraphicMedia {
    QString png, svg;
    bool pngAdded = false, svgAdded = false;
};

// The graphic's two pictures put in the document's media (the PNG drawn from the SVG, and the SVG): false, with a note, where the document can't hold them or the SVG can't be drawn.
bool addGraphicMedia(WriteDoc &doc, const QByteArray &svg, const QSizeF &frame, GraphicMedia *out)
{
    QByteArray png;
    switch (graphicPng(svg, &png, frame)) {
    case GraphicDrawn::Ok: break;
    case GraphicDrawn::TooMuch:
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "That graphic has too much to draw, so it is left as it was.");
        return false;
    case GraphicDrawn::Cannot:
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "That graphic can't be drawn.");
        return false;
    }
    out->png = doc.addMedia(png, QStringLiteral("png"), QStringLiteral("image/png"), &out->pngAdded);
    out->svg = doc.addMedia(svg, QStringLiteral("svg"), QStringLiteral("image/svg+xml"), &out->svgAdded);
    if ((out->pngAdded || out->svgAdded) && doc.mediaBytes() > doc.mediaLimit) {
        if (out->pngAdded) doc.removeMedia(out->png);
        if (out->svgAdded) doc.removeMedia(out->svg);
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The pictures in this document are as large together as JeffWrite puts in one, so this one is not added.");
        return false;
    }
    return true;
}

void letGoOfGraphicMedia(WriteDoc &doc, GraphicMedia *m)
{
    if (m->pngAdded) doc.removeMedia(m->png);
    if (m->svgAdded) doc.removeMedia(m->svg);
}

// Puts a graphic's two pictures in its blip (the PNG as its picture, the SVG linked in its extension list) and takes the old ones back where nothing else names them.
bool replaceGraphicMedia(WriteDoc &doc, int position, const GraphicMedia &media, const std::function<void(Model &)> &also = {})
{
    BlipRefs old;
    const bool changed = changePicture(doc, position, [&](Model &m) {
        if (graphicSvgOf(doc, m.graphic).isEmpty()) return false;
        BlipSpot b;
        if (!findBlip(m.graphic, &b)) return false;
        old = blipRefsOf(m.graphic);
        blipWithEmbed(&b, media.png);
        b.inner = blipInnerWithSvg(b.inner, media.svg);
        m.graphic = withBlip(m.graphic, b);
        if (also) also(m);
        return true;
    });
    if (!changed) return false;
    for (const QString &id : {old.png, old.svg})
        if (!id.isEmpty() && id != media.png && id != media.svg) doc.letGoOfMediaIfUnused(id);
    return true;
}

} // namespace

QImage graphicSample(const WriteDoc &doc, int position)
{
    const QByteArray bytes = graphicSvgAt(doc, position);
    if (bytes.isEmpty() || !graphicDrawable(bytes)) return QImage();
    const auto opened = svg::openRenderer(bytes);
    if (!opened) return QImage();
    QSvgRenderer &renderer = *opened;
    const QSizeF frame = graphicFrameAt(doc, position);
    if (!renderer.isValid() || !(frame.width() > 0 && frame.height() > 0)) return QImage();
    const double k = 240.0 / std::max(frame.width(), frame.height());
    QImage image(std::max(1, int(std::lround(frame.width() * k))), std::max(1, int(std::lround(frame.height() * k))), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    bool drawn = false;
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        drawn = svg::paintFitted(renderer, bytes, &painter, QRectF(QPointF(), QSizeF(image.size())), svg::kMostClipRuns);
    }
    return drawn ? image : QImage();
}

PictureResult changeGraphic(WriteDoc &doc, int position, const QByteArray &svg)
{
    if (svg.isEmpty() || !looksLikeSvg(svg)) return PictureResult::Unreadable;
    switch (svg::vetGraphic(svg)) {
    case svg::Vet::TooLarge:
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "That graphic is too large to put in a document.");
        return PictureResult::TooLarge;
    case svg::Vet::TooComplex:
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "That graphic has too much to draw, so it is not put in the document.");
        return PictureResult::TooLarge;
    case svg::Vet::Outside:
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "That graphic refers to files or addresses outside itself, or holds pictures, which JeffWrite doesn't open.");
        return PictureResult::External;
    case svg::Vet::Unreadable: return PictureResult::Unreadable;
    case svg::Vet::Ok: break;
    }
    if (graphicSvgAt(doc, position).isEmpty()) return PictureResult::Refused;
    GraphicMedia media;
    if (!addGraphicMedia(doc, svg, graphicFrameAt(doc, position), &media)) return doc.pictureNotice.isEmpty() ? PictureResult::Unreadable : PictureResult::TooLarge;
    if (!replaceGraphicMedia(doc, position, media)) {
        letGoOfGraphicMedia(doc, &media);
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

namespace {

// A style attribute's properties, in order.
QVector<std::pair<QString, QString>> styleProperties(const QString &style)
{
    QVector<std::pair<QString, QString>> out;
    for (const QString &part : style.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const qsizetype colon = part.indexOf(QLatin1Char(':'));
        if (colon <= 0) continue;
        out.push_back({part.left(colon).trimmed().toLower(), part.mid(colon + 1).trimmed()});
    }
    return out;
}

bool isGraphicLeaf(const QStringView name)
{
    static const QSet<QString> leaves = {QStringLiteral("path"), QStringLiteral("rect"), QStringLiteral("circle"), QStringLiteral("ellipse"), QStringLiteral("line"),
                                         QStringLiteral("polyline"), QStringLiteral("polygon"), QStringLiteral("text"), QStringLiteral("tspan")};
    return leaves.contains(name.toString());
}

// The parts of an SVG whose paint is not the drawing's own (clips, masks, gradients, filters, patterns, and markers): left as they are.
bool isPaintServer(const QStringView name)
{
    static const QSet<QString> skipped = {QStringLiteral("clipPath"), QStringLiteral("mask"), QStringLiteral("linearGradient"), QStringLiteral("radialGradient"), QStringLiteral("filter"),
                                          QStringLiteral("pattern"), QStringLiteral("marker"), QStringLiteral("style"), QStringLiteral("script"), QStringLiteral("title"), QStringLiteral("desc"),
                                          QStringLiteral("metadata")};
    return skipped.contains(name.toString());
}

QString colorText(const QColor &c) { return c.name(QColor::HexRgb); }

} // namespace

QByteArray svgWithColors(const QByteArray &svg, const GraphicColors &colors)
{
    if (svg.isEmpty() || qint64(svg.size()) > kMostSvgBytes || !looksLikeSvg(svg) || svgReachesOutside(svg)) return QByteArray();
    if (colors.fill == GraphicColors::Keep && colors.outline == GraphicColors::Keep) return svg;
    struct Inherited {
        QString fill, stroke, strokeWidth;
    };
    QByteArray out;
    QXmlStreamWriter w(&out);
    QXmlStreamReader r(svg);
    QVector<Inherited> stack;
    int skipping = 0, elements = 0;
    double unit = 1;
    while (!r.atEnd()) {
        r.readNext();
        if (r.hasError()) return QByteArray();
        if (r.isDTD() || r.isEntityReference()) return QByteArray();
        if (r.isStartElement()) {
            if (++elements > 200000 || stack.size() >= kMostGraphicNesting) return QByteArray();
            const QXmlStreamAttributes attrs = r.attributes();
            if (stack.isEmpty()) {
                // (The line a part gets where it had none is a thirty-second of the drawing's longer side.)
                const QStringList box = attrs.value(QStringLiteral("viewBox")).toString().split(QRegularExpression(QStringLiteral("[\\s,]+")), Qt::SkipEmptyParts);
                double a = box.size() == 4 ? box[2].toDouble() : attrs.value(QStringLiteral("width")).toDouble(), b = box.size() == 4 ? box[3].toDouble() : attrs.value(QStringLiteral("height")).toDouble();
                if (!(a > 0 && b > 0 && std::isfinite(a) && std::isfinite(b))) a = b = 32;
                unit = std::max(a, b) / 32.0;
            }
            Inherited here = stack.isEmpty() ? Inherited() : stack.last();
            const QVector<std::pair<QString, QString>> props = styleProperties(attrs.value(QStringLiteral("style")).toString());
            auto declared = [&](const char *name) {
                const QString key = QLatin1String(name);
                for (const auto &p : props)
                    if (p.first == key) return p.second;
                return attrs.value(key).toString().trimmed();
            };
            const QString ownFill = declared("fill"), ownStroke = declared("stroke"), ownWidth = declared("stroke-width");
            if (!ownFill.isEmpty() && ownFill != QLatin1String("inherit")) here.fill = ownFill;
            if (!ownStroke.isEmpty() && ownStroke != QLatin1String("inherit")) here.stroke = ownStroke;
            if (!ownWidth.isEmpty() && ownWidth != QLatin1String("inherit")) here.strokeWidth = ownWidth;
            stack.push_back(here);
            const QStringView name = r.name();
            if (skipping > 0 || isPaintServer(name)) {
                ++skipping;
                w.writeCurrentToken(r);
                continue;
            }
            if (!isGraphicLeaf(name)) {
                w.writeCurrentToken(r);
                continue;
            }
            // A part that is drawn: what it was painted with before (what it says, or what its parents give it; a fill was black and a line none where nothing said), and what it is now.
            const QString wasFill = attrs.hasAttribute(QStringLiteral("data-jw-fill")) ? attrs.value(QStringLiteral("data-jw-fill")).toString() : (here.fill.isEmpty() ? QStringLiteral("black") : here.fill);
            const QString wasStroke = attrs.hasAttribute(QStringLiteral("data-jw-stroke")) ? attrs.value(QStringLiteral("data-jw-stroke")).toString() : (here.stroke.isEmpty() ? QStringLiteral("none") : here.stroke);
            QString fill, stroke, width, keptFill = attrs.value(QStringLiteral("data-jw-fill")).toString(), keptStroke = attrs.value(QStringLiteral("data-jw-stroke")).toString();
            bool dropFill = false, dropStroke = false;
            if (colors.fill == GraphicColors::Color && wasFill != QLatin1String("none")) {
                fill = colorText(colors.fillColor);
                keptFill.clear();
                dropFill = true;
            } else if (colors.fill == GraphicColors::None && wasFill != QLatin1String("none")) {
                fill = QStringLiteral("none");
                keptFill = wasFill;
                dropFill = true;
            }
            if (colors.outline == GraphicColors::Color) {
                stroke = colorText(colors.outlineColor);
                keptStroke.clear();
                dropStroke = true;
                if (wasStroke == QLatin1String("none") && here.strokeWidth.isEmpty()) width = QString::number(unit, 'g', 4);
            } else if (colors.outline == GraphicColors::None && wasStroke != QLatin1String("none")) {
                stroke = QStringLiteral("none");
                keptStroke = wasStroke;
                dropStroke = true;
            }
            w.writeStartElement(r.qualifiedName().toString());
            for (const QXmlStreamNamespaceDeclaration &d : r.namespaceDeclarations()) w.writeNamespace(d.namespaceUri().toString(), d.prefix().toString());
            QString style;
            for (const QXmlStreamAttribute &a : attrs) {
                const QString key = a.qualifiedName().toString();
                if (key == QLatin1String("data-jw-fill") || key == QLatin1String("data-jw-stroke")) continue;
                if (key == QLatin1String("style")) continue;
                if ((dropFill && key == QLatin1String("fill")) || (dropStroke && key == QLatin1String("stroke")) || (!width.isEmpty() && key == QLatin1String("stroke-width"))) continue;
                w.writeAttribute(key, a.value().toString());
            }
            for (const auto &p : props) {
                if ((dropFill && p.first == QLatin1String("fill")) || (dropStroke && p.first == QLatin1String("stroke")) || (!width.isEmpty() && p.first == QLatin1String("stroke-width"))) continue;
                style += p.first + QLatin1Char(':') + p.second + QLatin1Char(';');
            }
            // (The paint goes in the style, which a style sheet of the drawing's own does not outweigh.)
            if (!fill.isEmpty()) style += QStringLiteral("fill:") + fill + QLatin1Char(';');
            if (!stroke.isEmpty()) style += QStringLiteral("stroke:") + stroke + QLatin1Char(';');
            if (!width.isEmpty()) style += QStringLiteral("stroke-width:") + width + QLatin1Char(';');
            if (!style.isEmpty()) w.writeAttribute(QStringLiteral("style"), style);
            if (!keptFill.isEmpty()) w.writeAttribute(QStringLiteral("data-jw-fill"), keptFill);
            if (!keptStroke.isEmpty()) w.writeAttribute(QStringLiteral("data-jw-stroke"), keptStroke);
            continue;
        }
        if (r.isEndElement()) {
            if (!stack.isEmpty()) stack.removeLast();
            if (skipping > 0) --skipping;
            w.writeCurrentToken(r);
            continue;
        }
        w.writeCurrentToken(r);
        if (qint64(out.size()) > 2 * kMostSvgBytes) return QByteArray();
    }
    if (r.hasError() || qint64(out.size()) > 2 * kMostSvgBytes) return QByteArray();
    return out;
}

bool setGraphicColors(WriteDoc &doc, int position, const GraphicColors &colors)
{
    const QByteArray svg = graphicSvgAt(doc, position);
    if (svg.isEmpty()) return false;
    const QByteArray colored = svgWithColors(svg, colors);
    if (colored.isEmpty()) {
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The colors of this graphic can't be changed: it is too large, too deeply nested, or refers outside itself.");
        return false;
    }
    if (colored == svg) return false;
    GraphicMedia media;
    if (!addGraphicMedia(doc, colored, graphicFrameAt(doc, position), &media)) return false;
    if (!replaceGraphicMedia(doc, position, media)) {
        letGoOfGraphicMedia(doc, &media);
        return false;
    }
    return true;
}

namespace {

// The properties of a shape (`p:spPr`) the drawing code writes for `item`, with its frame at `rect` (points) put in; the turn and flips of the old picture go with them.
QByteArray shapeLook(const Item &item, const QRectF &rect, const QByteArray &turn)
{
    office::DrawingWriteContext ctx;
    QByteArray xml;
    {
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buffer);
        office::writeShape(w, item, ctx);
    }
    const qsizetype open = xml.indexOf("<p:spPr>"), close = xml.indexOf("</p:spPr>");
    if (open < 0 || close < open) return QByteArray();
    QString look = QString::fromUtf8(xml.mid(open + 8, close - open - 8));
    static const QRegularExpression frame(QStringLiteral("<a:xfrm\\b[^>]*?(?:/>|>.*?</a:xfrm>)"), QRegularExpression::DotMatchesEverythingOption);
    const QString mine = QStringLiteral("<a:xfrm%1><a:off x=\"%2\" y=\"%3\"/><a:ext cx=\"%4\" cy=\"%5\"/></a:xfrm>")
                             .arg(QString::fromUtf8(turn)).arg(emuOf(rect.x())).arg(emuOf(rect.y())).arg(emuOf(rect.width())).arg(emuOf(rect.height()));
    const QRegularExpressionMatch found = frame.match(look);
    if (found.hasMatch()) look.replace(found.capturedStart(), found.capturedLength(), mine);
    else look.prepend(mine);
    return look.toUtf8();
}

QByteArray shapeBodyProperties() { return "<wps:bodyPr rot=\"0\" vert=\"horz\" wrap=\"square\" anchor=\"ctr\" anchorCtr=\"0\"><a:noAutofit/></wps:bodyPr>"; }

} // namespace

GraphicConversion convertGraphicToShapes(WriteDoc &doc, int position)
{
    GraphicConversion out;
    QTextDocument *story = doc.story();
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return out;
    Inline atom;
    Model m;
    if (!drawingAtomOf(formatAfter(story, position), &atom) || !parseDrawing(atom.raw, &m)) return out;
    // (A barcode of ours has an SVG too, and is no graphic.)
    const QByteArray svgBytes = verifiedBarcode(doc, atom.raw, m.graphic).isEmpty() ? graphicSvgOf(doc, m.graphic) : QByteArray();
    if (svgBytes.isEmpty()) {
        out.result = GraphicConvert::NotGraphic;
        return out;
    }
    if (qint64(svgBytes.size()) > kMostSvgBytes || svgReachesOutside(svgBytes)) {
        out.result = GraphicConvert::Outside;
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This graphic is too large or refers to files or addresses outside itself, so it isn't turned into shapes.");
        return out;
    }
    // (The parts and the points of their outlines are counted as the drawing is read, <use> copies and cut strokes included: it stops at the most, before the rest is made.)
    svg::ReadLimits limits;
    limits.points = 20 * qint64(kMostGraphicShapes);
    limits.elements = kMostGraphicShapes + 1;
    const svg::Drawing drawing = svg::read(svgBytes, Qt::black, &limits);
    out.partial = drawing.skipped;
    if (drawing.overLimit || drawing.elements.size() > kMostGraphicShapes) {
        out.result = GraphicConvert::TooMany;
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This graphic has too many parts to turn into shapes (the most is %1).").arg(kMostGraphicShapes);
        return out;
    }
    if (!drawing.isValid() || drawing.elements.isEmpty()) {
        out.result = GraphicConvert::Nothing;
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This graphic has no lines or areas to turn into shapes.");
        return out;
    }
    const QRectF frame(0, 0, double(m.cx) / kEmuPerPoint, double(m.cy) / kEmuPerPoint);
    const ItemPtr made = svg::shapes(drawing, frame, false);
    if (!made) {
        out.result = GraphicConvert::Nothing;
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This graphic has no lines or areas to turn into shapes.");
        return out;
    }
    // The picture's turn and flips (its frame's attributes) go to the shape or the group.
    QByteArray turn;
    {
        static const QRegularExpression xfrm(QStringLiteral("<a:xfrm\\b([^>]*)>"));
        const QRegularExpressionMatch found = xfrm.match(QString::fromUtf8(m.graphic));
        if (found.hasMatch())
            for (const char *name : {"rot", "flipH", "flipV"}) {
                const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1=\"([^\"]*)\"").arg(QLatin1String(name))).match(found.captured(1));
                if (v.hasMatch()) turn += QByteArray(" ") + name + "=\"" + v.captured(1).toUtf8() + "\"";
            }
    }
    auto n = [](qint64 v) { return QByteArray::number(v); };
    QByteArray graphic;
    int count = 0;
    if (made->type() == ItemType::Shape) {
        const QByteArray look = shapeLook(*made, frame, turn);
        if (look.isEmpty()) return out;
        graphic = "<a:graphic><a:graphicData uri=\"" + QByteArray(kShapeUri) + "\"><wps:wsp><wps:cNvSpPr/><wps:spPr>" + look + "</wps:spPr>" + shapeBodyProperties() + "</wps:wsp></a:graphicData></a:graphic>";
        count = 1;
    } else if (made->type() == ItemType::Group) {
        QByteArray children;
        for (const ItemPtr &child : static_cast<const GroupItem &>(*made).children) {
            if (child->type() != ItemType::Shape) continue;
            const QByteArray look = shapeLook(*child, child->rect, QByteArray());
            if (look.isEmpty()) continue;
            children += "<wps:wsp><wps:cNvPr id=\"" + n(doc.nextDrawingId(story)) + "\" name=\"Graphic part " + n(++count) + "\"/><wps:cNvSpPr/><wps:spPr>" + look + "</wps:spPr>" + shapeBodyProperties() + "</wps:wsp>";
        }
        if (count == 0) {
            out.result = GraphicConvert::Nothing;
            return out;
        }
        graphic = "<a:graphic><a:graphicData uri=\"" + QByteArray(kGroupUri) + "\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm" + turn + "><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(m.cx) + "\" cy=\"" + n(m.cy) +
                  "\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"" + n(m.cx) + "\" cy=\"" + n(m.cy) + "\"/></a:xfrm></wpg:grpSpPr>" + children + "</wpg:wgp></a:graphicData></a:graphic>";
    } else {
        return out;
    }
    const BlipRefs old = blipRefsOf(m.graphic);
    const bool changed = changePicture(doc, position, [&](Model &g) {
        g.graphic = graphic;
        g.frameProps = "<wp:cNvGraphicFramePr/>";
        for (const auto &required : {std::pair<QByteArray, QByteArray>{"xmlns:wpg", quote(kGroupUri)}, {"xmlns:wps", quote(kShapeUri)}}) {
            bool has = false;
            for (const auto &d : g.declarations) has = has || d.first == required.first;
            if (!has) g.declarations.push_back(required);
        }
        return true;
    }, true);
    if (!changed) {
        out.result = GraphicConvert::Refused;
        if (doc.pictureNotice.isEmpty()) doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "This graphic can't be turned into shapes here.");
        return out;
    }
    for (const QString &id : {old.png, old.svg})
        if (!id.isEmpty()) doc.letGoOfMediaIfUnused(id);
    out.result = GraphicConvert::Done;
    out.shapes = count;
    return out;
}

QString cleanAltText(const QString &text) { return cleanText(text, kMostAltTextLength); }

// The outline a tight wrap starts from for a drawing: its shape's path, the shape a picture is cut to, or what a picture shows, cut and flipped as it is (text boxes are not looked at).
// Empty keeps the frame. A turn is not applied: the layers place an outline in the frame before it is turned. A flipped shape keeps its frame (the shape's path is not read for one).
// A picture's outline is kept for the data it was made from, so that Edit Wrap Points does not decode the picture again with each edit of the story.
static QPolygonF seededOutlineOf(const WriteDoc &doc, const Model &m)
{
    if (m.cx <= 0 || m.cy <= 0 || m.graphic.contains("<wps:txbx") || m.graphic.contains("<wpg:wgp")) return QPolygonF();
    const QSizeF frame(double(m.cx) / kEmuPerPoint, double(m.cy) / kEmuPerPoint);
    QPainterPath path;
    QString cropShape;
    QImage image;
    WrapSeedView view;
    {
        static const QRegularExpression xfrm(QStringLiteral("<a:xfrm\\b([^>]*)>"));
        static const QRegularExpression flipH(QStringLiteral("\\bflipH=\"(1|true)\"")), flipV(QStringLiteral("\\bflipV=\"(1|true)\""));
        const QString attrs = xfrm.match(QString::fromUtf8(m.graphic)).captured(1);
        view.flipH = flipH.match(attrs).hasMatch();
        view.flipV = flipV.match(attrs).hasMatch();
    }
    quint64 key = 0;
    if (isShapeGraphic(m.graphic)) {
        Outline o;
        ShapeGeometry g;
        if (outlineOf(m.graphic, m.cx, m.cy, &o) && !o.path.isEmpty()) {
            path = o.path;
        } else if (shapeGeometryOf(m.graphic, m.cx, m.cy, &g)) {
            // (A shape of several parts: the parts that are filled together.)
            for (const office::GeometryPath &part : office::presetGeometry(g.prst, g.given, g.size).paths)
                if (part.fill != office::GeometryPath::None) path.addPath(part.path);
        }
    } else {
        static const QRegularExpression prst(QStringLiteral("<a:prstGeom\\s[^>]*prst=\"([A-Za-z0-9]+)\""));
        const QRegularExpressionMatch found = prst.match(QString::fromUtf8(m.graphic));
        if (found.hasMatch() && found.captured(1) != QLatin1String("rect")) cropShape = found.captured(1);
        double cut[4];
        cutOf(m.graphic, cut);
        view.cutLeft = cut[0];
        view.cutTop = cut[1];
        view.cutRight = cut[2];
        view.cutBottom = cut[3];
        static QMutex lock;
        static QHash<quint64, QPolygonF> kept;
        if (cropShape.isEmpty()) {
            const BlipRefs refs = blipRefsOf(m.graphic);
            if (refs.png.isEmpty()) return QPolygonF();
            const QByteArray bytes = doc.relatedPartData(refs.png);
            key = qHash(m.graphic, qHash(bytes, quint64(m.cx) * 31 + quint64(m.cy)));
            {
                QMutexLocker locker(&lock);
                if (kept.contains(key)) return kept.value(key);
            }
            image = wrapSeedImage(bytes);
        }
        const QPolygonF outline = seededWrapOutline(path, cropShape, image, frame, view);
        if (key) {
            QMutexLocker locker(&lock);
            if (kept.size() >= 32) kept.clear();
            kept.insert(key, outline);
        }
        return outline;
    }
    return seededWrapOutline(path, cropShape, image, frame, view);
}

} // namespace jp::write
