// The file a workbook of the older binary form is saved as: see xlsxbase.h.

#include "sheet/xlsxbase.h"
#include "sheet/notes.h"
#include "sheet/notesave.h"
#include "odt/odtcommon.h"
#include "sheet/pagesetupxml.h"
#include "sheet/tables.h"
#include "sheet/links.h"
#include "sheet/proofingext.h"
#include "sheet/drawingadd.h"
#include "sheet/externalbooks.h"
#include "sheet/foreignbook.h"
#include "sheet/odsdraw.h"
#include "ole/embedobj.h"
#include "office/macroparts.h"
#include "sheet/oldkept.h"

#include "io/zip.h"
#include "sheet/xmlscan.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QLocale>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <optional>
#include <map>

namespace jp::office::sheet {

QString baseMainPart() { return QStringLiteral("/xl/workbook.xml"); }
QString baseSharedStringsPart() { return QStringLiteral("/xl/sharedStrings.xml"); }
QString baseStylesPart() { return QStringLiteral("/xl/styles.xml"); }
QString baseSheetPart(int index) { return QStringLiteral("/xl/worksheets/sheet%1.xml").arg(index + 1); }
QString baseChartSheetPart(int index) { return QStringLiteral("/xl/chartsheets/sheet%1.xml").arg(index + 1); }

namespace {

using xmlscan::escapeAttribute;
using xmlscan::escapeText;

const char kXmlHead[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
const char kMainNs[] = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
const char kRelNs[] = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";

QByteArray num(qint64 v) { return QByteArray::number(v); }
QByteArray real(double v) { return QByteArray::number(v, 'g', QLocale::FloatingPointShortest); }
QByteArray attr(const char *name, const QByteArray &value) { return QByteArray(" ") + name + "=\"" + value + "\""; }
// An attribute's text: a tab or a line break in it is a character reference (a reader takes the raw ones for spaces).
QByteArray attributeValue(const QString &value)
{
    QByteArray v = escapeAttribute(value);
    v.replace('\t', "&#9;");
    v.replace('\n', "&#10;");
    return v;
}
QByteArray attrText(const char *name, const QString &value) { return attr(name, attributeValue(value)); }

// ---- colors, fonts, fills, borders

QByteArray colorElement(const char *name, const ColorSpec &c)
{
    QByteArray e = QByteArray("<") + name;
    switch (c.kind) {
    case ColorSpec::Kind::Rgb: e += attr("rgb", "FF" + QByteArray::number(c.rgb & 0xFFFFFF, 16).rightJustified(6, '0').toUpper()); break;
    case ColorSpec::Kind::Theme:
        e += attr("theme", num(c.index));
        if (c.tint != 0) e += attr("tint", real(c.tint));
        break;
    case ColorSpec::Kind::Indexed: e += attr("indexed", num(c.index)); break;
    case ColorSpec::Kind::Auto: e += attr("auto", "1"); break;
    default: return QByteArray();
    }
    return e + "/>";
}

QByteArray fontElement(const FontSpec &f)
{
    QByteArray e = "<font>";
    if (f.bold) e += "<b/>";
    if (f.italic) e += "<i/>";
    if (f.strike) e += "<strike/>";
    switch (f.underline) {
    case Underline::Single: e += "<u/>"; break;
    case Underline::Double: e += "<u val=\"double\"/>"; break;
    case Underline::SingleAccounting: e += "<u val=\"singleAccounting\"/>"; break;
    case Underline::DoubleAccounting: e += "<u val=\"doubleAccounting\"/>"; break;
    default: break;
    }
    if (f.vertAlign == 1) e += "<vertAlign val=\"superscript\"/>";
    else if (f.vertAlign == 2) e += "<vertAlign val=\"subscript\"/>";
    e += "<sz val=\"" + real(f.size) + "\"/>";
    e += colorElement("color", f.color);
    e += "<name val=\"" + attributeValue(f.name.isEmpty() ? QStringLiteral("Arial") : f.name) + "\"/>";
    if (f.family >= 0) e += "<family val=\"" + num(f.family) + "\"/>";
    if (f.charset >= 0) e += "<charset val=\"" + num(f.charset) + "\"/>";
    if (!f.scheme.isEmpty()) e += "<scheme val=\"" + attributeValue(f.scheme) + "\"/>";
    return e + "</font>";
}

const char *patternName(PatternKind k)
{
    static const char *const names[] = {"none", "solid", "mediumGray", "darkGray", "lightGray", "darkHorizontal", "darkVertical", "darkDown", "darkUp", "darkGrid", "darkTrellis",
                                        "lightHorizontal", "lightVertical", "lightDown", "lightUp", "lightGrid", "lightTrellis", "gray125", "gray0625"};
    const int i = int(k);
    return i >= 0 && i < int(sizeof(names) / sizeof(names[0])) ? names[i] : "none";
}

QByteArray fillElement(const FillSpec &f)
{
    if (f.gradient && !f.stops.isEmpty()) {
        QByteArray g = "<fill><gradientFill";
        if (f.path) g += " type=\"path\"";
        if (f.degree != 0) g += " degree=\"" + real(f.degree) + "\"";
        if (f.left != 0) g += " left=\"" + real(f.left) + "\"";
        if (f.right != 0) g += " right=\"" + real(f.right) + "\"";
        if (f.top != 0) g += " top=\"" + real(f.top) + "\"";
        if (f.bottom != 0) g += " bottom=\"" + real(f.bottom) + "\"";
        g += ">";
        for (const GradientStop &s : f.stops) {
            QByteArray color = colorElement("color", s.color);
            if (color.isEmpty()) color = "<color rgb=\"FF000000\"/>";
            g += "<stop position=\"" + real(s.position) + "\">" + color + "</stop>";
        }
        return g + "</gradientFill></fill>";
    }
    QByteArray e = QByteArray("<fill><patternFill patternType=\"") + patternName(f.pattern) + "\"";
    const QByteArray fg = colorElement("fgColor", f.fg), bg = colorElement("bgColor", f.bg);
    if (fg.isEmpty() && bg.isEmpty()) return e + "/></fill>";
    return e + ">" + fg + bg + "</patternFill></fill>";
}

const char *borderName(BorderStyle s)
{
    static const char *const names[] = {"", "thin", "medium", "dashed", "dotted", "thick", "double", "hair", "mediumDashed", "dashDot", "mediumDashDot", "dashDotDot", "mediumDashDotDot",
                                        "slantDashDot"};
    const int i = int(s);
    return i >= 0 && i < int(sizeof(names) / sizeof(names[0])) ? names[i] : "";
}

QByteArray sideElement(const char *name, const BorderSide &s)
{
    QByteArray e = QByteArray("<") + name;
    if (s.style == BorderStyle::None) return e + "/>";
    e += QByteArray(" style=\"") + borderName(s.style) + "\">";
    QByteArray color = colorElement("color", s.color);
    if (color.isEmpty()) color = "<color auto=\"1\"/>";
    return e + color + "</" + name + ">";
}

QByteArray borderElement(const BorderSpec &b)
{
    QByteArray e = "<border";
    if (b.diagonalUp) e += attr("diagonalUp", "1");
    if (b.diagonalDown) e += attr("diagonalDown", "1");
    e += ">";
    e += sideElement("left", b.left) + sideElement("right", b.right) + sideElement("top", b.top) + sideElement("bottom", b.bottom) + sideElement("diagonal", b.diagonal);
    return e + "</border>";
}

// ---- cell formats

const char *horizontalName(HAlign a)
{
    switch (a) {
    case HAlign::Left: return "left";
    case HAlign::Center: return "center";
    case HAlign::Right: return "right";
    case HAlign::Fill: return "fill";
    case HAlign::Justify: return "justify";
    case HAlign::CenterContinuous: return "centerContinuous";
    case HAlign::Distributed: return "distributed";
    default: return nullptr;
    }
}

const char *verticalName(VAlign a)
{
    switch (a) {
    case VAlign::Center: return "center";
    case VAlign::Top: return "top";
    case VAlign::Justify: return "justify";
    case VAlign::Distributed: return "distributed";
    default: return nullptr;
    }
}

QByteArray xfElement(const CellFormat &f, int xfId, bool cellFormat)
{
    QByteArray e = "<xf" + attr("numFmtId", num(f.numFmtId)) + attr("fontId", num(f.font)) + attr("fillId", num(f.fill)) + attr("borderId", num(f.border)) + attr("xfId", num(xfId));
    if (cellFormat) e += attr("applyNumberFormat", "1") + attr("applyFont", "1") + attr("applyFill", "1") + attr("applyBorder", "1") + attr("applyAlignment", "1");
    if (!cellFormat) {
        // (a style says which parts it gives a cell: those it does not are "0")
        if (!(f.applies & CellFormat::kApplyNumberFormat)) e += attr("applyNumberFormat", "0");
        if (!(f.applies & CellFormat::kApplyFont)) e += attr("applyFont", "0");
        if (!(f.applies & CellFormat::kApplyFill)) e += attr("applyFill", "0");
        if (!(f.applies & CellFormat::kApplyBorder)) e += attr("applyBorder", "0");
        if (!(f.applies & CellFormat::kApplyAlignment)) e += attr("applyAlignment", "0");
    }
    if (!cellFormat && !(f.applies & CellFormat::kApplyProtection)) e += attr("applyProtection", "0");
    else if (!f.locked || f.formulaHidden) e += attr("applyProtection", "1");
    if (f.quotePrefix) e += attr("quotePrefix", "1");
    QByteArray inner;
    const char *h = horizontalName(f.horizontal);
    const char *v = verticalName(f.vertical);
    if (h || v || f.wrap || f.shrink || f.indent || f.rotation || f.readingOrder) {
        inner += "<alignment";
        if (h) inner += attr("horizontal", h);
        if (v) inner += attr("vertical", v);
        if (f.rotation) inner += attr("textRotation", num(f.rotation));
        if (f.wrap) inner += attr("wrapText", "1");
        if (f.indent) inner += attr("indent", num(f.indent));
        if (f.shrink) inner += attr("shrinkToFit", "1");
        if (f.readingOrder) inner += attr("readingOrder", num(f.readingOrder));
        inner += "/>";
    }
    if (!f.locked || f.formulaHidden) inner += QByteArray("<protection") + (f.locked ? "" : " locked=\"0\"") + (f.formulaHidden ? " hidden=\"1\"" : "") + "/>";
    inner += proofingExtensionXml(f);
    return inner.isEmpty() ? e + "/>" : e + ">" + inner + "</xf>";
}

// The styles part. `formatCount` of the cell formats are written (the ones the file had: the workbook may have been given more by an edit since, which the changes carry), and the number
// formats other than `added`.
QByteArray stylesPart(const Styles &st, qsizetype formatCount, const QSet<int> &added)
{
    QByteArray o = kXmlHead;
    o += QByteArray("<styleSheet xmlns=\"") + kMainNs + "\">";
    // the number formats the file defines
    QList<int> ids;
    for (auto it = st.numFmts.constBegin(); it != st.numFmts.constEnd(); ++it)
        if (!added.contains(it.key())) ids.append(it.key());
    std::sort(ids.begin(), ids.end());
    if (!ids.isEmpty()) {
        o += "<numFmts" + attr("count", num(ids.size())) + ">";
        for (const int id : ids) o += "<numFmt" + attr("numFmtId", num(id)) + attrText("formatCode", st.numFmts.value(id)) + "/>";
        o += "</numFmts>";
    }
    // fonts, fills, and borders (a file has at least one font, and the first two fills are the two every file starts with)
    QVector<FontSpec> fonts = st.fonts;
    if (fonts.isEmpty()) fonts.append(FontSpec());
    o += "<fonts" + attr("count", num(fonts.size())) + ">";
    for (const FontSpec &f : std::as_const(fonts)) o += fontElement(f);
    o += "</fonts>";
    QVector<FillSpec> fills = st.fills;
    while (fills.size() < 2) {
        FillSpec f;
        if (fills.size() == 1) f.pattern = PatternKind::Gray125;
        fills.append(f);
    }
    o += "<fills" + attr("count", num(fills.size())) + ">";
    for (const FillSpec &f : std::as_const(fills)) o += fillElement(f);
    o += "</fills>";
    QVector<BorderSpec> borders = st.borders;
    if (borders.isEmpty()) borders.append(BorderSpec());
    o += "<borders" + attr("count", num(borders.size())) + ">";
    for (const BorderSpec &b : std::as_const(borders)) o += borderElement(b);
    o += "</borders>";
    // The style formats, one for each named style (in the order of the names; a style format with no name is not kept, and a cell format that follows one follows the Normal style), then
    // the cell formats (one for each the workbook has, in its order, so that a cell's place is the same here). Every style format is named by one name.
    QVector<CellFormat> formats = st.formats.mid(0, formatCount);
    if (formats.isEmpty()) formats.append(CellFormat());
    QVector<quint32> styleFormats;   // the place of each style's format in `formats`
    QHash<quint32, int> styleAt;     // the first style that has the format
    QByteArray named;
    QSet<QString> seen;
    int normal = 0;
    for (const NamedStyle &ns : st.namedStyles) {
        if (ns.format >= quint32(formats.size()) || ns.name.isEmpty() || seen.contains(ns.name.toLower())) continue;
        seen.insert(ns.name.toLower());
        const int at = int(styleFormats.size());
        styleFormats.append(ns.format);
        if (!styleAt.contains(ns.format)) styleAt.insert(ns.format, at);
        if (ns.builtin == 0) normal = at;
        named += "<cellStyle" + attrText("name", ns.name) + attr("xfId", num(at));
        if (ns.builtin >= 0) named += attr("builtinId", num(ns.builtin));
        if (ns.level > 0 && (ns.builtin == 1 || ns.builtin == 2)) named += attr("iLevel", num(ns.level));
        named += "/>";
    }
    if (styleFormats.isEmpty()) {   // (a file has a Normal style)
        named = "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/>";
        o += "<cellStyleXfs count=\"1\">" + xfElement(CellFormat(), 0, false) + "</cellStyleXfs>";
    } else {
        o += "<cellStyleXfs" + attr("count", num(styleFormats.size())) + ">";
        for (const quint32 f : std::as_const(styleFormats)) o += xfElement(formats[int(f)], 0, false);
        o += "</cellStyleXfs>";
    }
    o += "<cellXfs" + attr("count", num(formats.size())) + ">";
    for (int i = 0; i < formats.size(); ++i) {
        int parent = normal;
        if (formats[i].isStyle && styleAt.contains(quint32(i))) parent = styleAt.value(quint32(i));
        else if (formats[i].parent != CellFormat::kNoParent && styleAt.contains(formats[i].parent)) parent = styleAt.value(formats[i].parent);
        o += xfElement(formats[i], parent, true);
    }
    o += "</cellXfs>";
    o += "<cellStyles" + attr("count", num(std::max<qsizetype>(1, styleFormats.size()))) + ">" + named + "</cellStyles>";
    if (st.dxfs.isEmpty()) {
        o += "<dxfs count=\"0\"/>";
    } else {
        // (the looks conditional formats apply: the number formats among them have places of their own, past the ones the workbook defines)
        o += "<dxfs" + attr("count", num(st.dxfs.size())) + ">";
        int numberId = 1000;
        for (const int id : ids) numberId = std::max(numberId, id + 1);
        for (const DifferentialFormat &d : st.dxfs) o += differentialFormatXml(d, d.numberFormat ? numberId++ : 0);
        o += "</dxfs>";
    }
    if (!st.indexed.isEmpty()) {
        o += "<colors><indexedColors>";
        for (const quint32 c : st.indexed) o += "<rgbColor rgb=\"FF" + QByteArray::number(c & 0xFFFFFF, 16).rightJustified(6, '0').toUpper() + "\"/>";
        o += "</indexedColors></colors>";
    }
    return o + "</styleSheet>";
}

// ---- the workbook

QByteArray workbookPart(const WorkbookInfo &fileInfo, int links, bool codeName)
{
    const WorkbookInfo &info = fileInfo;
    QByteArray o = kXmlHead;
    o += QByteArray("<workbook xmlns=\"") + kMainNs + "\" xmlns:r=\"" + kRelNs + "\">";
    {
        // (the name the workbook has in a macro project, when the file carries one)
        const QByteArray code = codeName && isCodeName(info.codeName) ? attrText("codeName", info.codeName) : QByteArray();
        if (info.dateSystem == DateSystem::Date1904 || !code.isEmpty()) o += "<workbookPr" + (info.dateSystem == DateSystem::Date1904 ? attr("date1904", "1") : QByteArray()) + code + "/>";
    }
    o += "<bookViews><workbookView" + attr("firstSheet", num(std::max(0, info.firstSheet))) + attr("activeTab", num(std::max(0, info.activeTab))) + "/></bookViews>";
    o += "<sheets>";
    for (int i = 0; i < info.sheets.size(); ++i) {
        const SheetEntry &e = info.sheets[i];
        o += "<sheet" + attrText("name", e.name) + attr("sheetId", num(e.sheetId > 0 ? e.sheetId : i + 1));
        if (e.state == SheetState::Hidden) o += attr("state", "hidden");
        else if (e.state == SheetState::VeryHidden) o += attr("state", "veryHidden");
        o += attr("r:id", "rId" + num(i + 1)) + "/>";
    }
    o += "</sheets>";
    if (links > 0) {
        o += "<externalReferences>";
        for (int k = 1; k <= links; ++k) o += "<externalReference r:id=\"rIdExt" + num(k) + "\"/>";
        o += "</externalReferences>";
    }
    if (std::any_of(info.definedNames.begin(), info.definedNames.end(), [](const DefinedName &n) { return !n.ref.isEmpty(); })) {
        o += "<definedNames>";
        // a name the format refuses (an old file's "SMW 14") makes the whole file refused: its marks become underscores, and a number keeps it apart from the names already there
        auto allowed = [](const QString &name) {
            if (name.isEmpty() || name.size() > 255 || !(name[0].isLetter() || name[0] == QLatin1Char('_') || name[0] == QLatin1Char('\\'))) return false;
            for (const QChar c : name)
                if (!(c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('.') || c == QLatin1Char('\\') || c == QLatin1Char('?'))) return false;
            return true;
        };
        QSet<QString> taken;
        for (const DefinedName &n : info.definedNames)
            if (allowed(n.name)) taken.insert(QString::number(n.localSheet) + QLatin1Char('|') + n.name.toLower());
        for (const DefinedName &n : info.definedNames) {
            // (a name that stands for nothing, as the old form has for a function a macro project holds, is not written: the format refuses a name with no formula, and the formulas that call the function keep their text)
            if (n.ref.isEmpty()) continue;
            QString name = n.name;
            if (!allowed(name)) {
                QString base;
                for (const QChar c : name.left(250)) base += c.isLetterOrNumber() || c == QLatin1Char('.') || c == QLatin1Char('\\') || c == QLatin1Char('?') ? c : QLatin1Char('_');
                if (base.isEmpty() || !(base[0].isLetter() || base[0] == QLatin1Char('_') || base[0] == QLatin1Char('\\'))) base.prepend(QLatin1Char('_'));
                name = base;
                for (int k = 2; taken.contains(QString::number(n.localSheet) + QLatin1Char('|') + name.toLower()); ++k) name = base + QLatin1Char('_') + QString::number(k);
                taken.insert(QString::number(n.localSheet) + QLatin1Char('|') + name.toLower());
            }
            o += "<definedName" + attrText("name", name);
            if (n.localSheet >= 0) o += attr("localSheetId", num(n.localSheet));
            if (n.hidden) o += attr("hidden", "1");
            if (!n.comment.isEmpty()) o += attrText("comment", n.comment);
            o += ">" + escapeText(n.ref) + "</definedName>";
        }
        o += "</definedNames>";
    }
    o += "<calcPr";
    if (info.calcMode == CalcMode::Manual) o += attr("calcMode", "manual");
    else if (info.calcMode == CalcMode::AutoNoTable) o += attr("calcMode", "autoNoTable");
    if (!info.calcOnSave) o += attr("calcOnSave", "0");
    if (info.precisionAsShown) o += attr("fullPrecision", "0");
    if (info.iterate) o += attr("iterate", "1") + attr("iterateCount", num(info.iterateCount)) + attr("iterateDelta", QByteArray::number(info.iterateDelta, 'g', QLocale::FloatingPointShortest));
    if (info.fullCalcOnLoad) o += attr("fullCalcOnLoad", "1");
    o += "/>";
    // (the language of the cells that state none, in an extension of the workbook that no other program reads)
    CellFormat proofing;
    proofing.language = info.proofingLanguage;
    return o + proofingExtensionXml(proofing) + "</workbook>";
}

// ---- a sheet

// Where the bytes of a part go as they are made: collected, and given to the ZIP in pieces.
class Out {
public:
    explicit Out(ZipWriter *zip) : m_zip(zip) { m_buf.reserve(kPiece * 2); }
    Out &operator+=(const QByteArray &bytes)
    {
        m_buf += bytes;
        if (m_buf.size() >= kPiece) flush();
        return *this;
    }
    Out &operator+=(const char *text)
    {
        m_buf += text;
        if (m_buf.size() >= kPiece) flush();
        return *this;
    }
    void flush()
    {
        if (!m_buf.isEmpty()) m_zip->write(m_buf.constData(), m_buf.size());
        m_buf.clear();
    }

private:
    static constexpr qsizetype kPiece = 1 << 16;
    ZipWriter *m_zip;
    QByteArray m_buf;
};

// A text node: with the space kept when it starts or ends with one, or has two together, or a line break.
QByteArray textElement(const char *name, const QString &text)
{
    bool keep = false;
    if (!text.isEmpty() && (text.front().isSpace() || text.back().isSpace())) keep = true;
    if (!keep && (text.contains(QLatin1Char('\n')) || text.contains(QLatin1Char('\t')) || text.contains(QLatin1String("  ")))) keep = true;
    return QByteArray("<") + name + (keep ? " xml:space=\"preserve\"" : "") + ">" + escapeText(text) + "</" + name + ">";
}

// The properties of a run of text in a font, in the order a program writes them.
QByteArray runProperties(const FontSpec &f)
{
    QByteArray e = "<rPr>";
    if (f.bold) e += "<b/>";
    if (f.italic) e += "<i/>";
    if (f.strike) e += "<strike/>";
    switch (f.underline) {
    case Underline::Single: e += "<u/>"; break;
    case Underline::Double: e += "<u val=\"double\"/>"; break;
    case Underline::SingleAccounting: e += "<u val=\"singleAccounting\"/>"; break;
    case Underline::DoubleAccounting: e += "<u val=\"doubleAccounting\"/>"; break;
    default: break;
    }
    if (f.vertAlign == 1) e += "<vertAlign val=\"superscript\"/>";
    else if (f.vertAlign == 2) e += "<vertAlign val=\"subscript\"/>";
    e += "<sz val=\"" + real(f.size) + "\"/>";
    e += colorElement("color", f.color);
    e += "<rFont val=\"" + attributeValue(f.name.isEmpty() ? QStringLiteral("Arial") : f.name) + "\"/>";
    return e + "</rPr>";
}

// The inside of a string with runs of formatting: a run for each, with the font it is in (one in the font of its cell has no properties), and the characters before the first run, if
// there are any, in a run of the cell's font.
QByteArray richRuns(const QString &text, const RichRuns &runs, const QVector<FontSpec> &fonts)
{
    QByteArray out;
    for (int i = 0; i < runs.size(); ++i) {
        const qsizetype from = std::min<qsizetype>(runs[i].start, text.size());
        const qsizetype to = i + 1 < runs.size() ? std::min<qsizetype>(runs[i + 1].start, text.size()) : text.size();
        if (i == 0 && from > 0) out += "<r>" + textElement("t", text.left(from)) + "</r>";
        if (to <= from) continue;
        out += "<r>";
        if (runs[i].font < quint32(fonts.size())) out += runProperties(fonts[int(runs[i].font)]);
        out += textElement("t", text.mid(from, to - from)) + "</r>";
    }
    return out.isEmpty() ? textElement("t", text) : out;
}

// The two inputs of a data table, from its text "TABLE(A1,B2)": the row input cell and the column input cell, either of which is empty for a table of one input.
void tableInputs(const QString &text, QString *r1, QString *r2)
{
    r1->clear();
    r2->clear();
    if (!text.startsWith(QLatin1String("TABLE(")) || !text.endsWith(QLatin1Char(')'))) return;
    const QStringList parts = text.mid(6, text.size() - 7).split(QLatin1Char(','));
    if (!parts.isEmpty()) *r1 = parts[0].trimmed();
    if (parts.size() > 1) *r2 = parts[1].trimmed();
}

// Whether a formula's text names a link to another workbook ("[2]Sheet1!A1", "'[2]Q 2'!B2") that is not among `usable` (by the number from 1): such a formula has nothing in the file for the number to
// mean, so it is not written as a formula.
bool namesMissingLink(const QString &t, const std::vector<bool> &usable)
{
    auto skipBracket = [&](qsizetype i) {   // (the end of the bracket that begins at i, brackets inside it counted)
        int depth = 0;
        for (; i < t.size(); ++i) {
            if (t[i] == QLatin1Char('[')) ++depth;
            else if (t[i] == QLatin1Char(']') && --depth == 0) return i;
        }
        return t.size() - 1;
    };
    for (qsizetype i = 0; i < t.size(); ++i) {
        const QChar c = t[i];
        if (c == QLatin1Char('"')) {
            for (++i; i < t.size(); ++i) {
                if (t[i] != QLatin1Char('"')) continue;
                if (i + 1 < t.size() && t[i + 1] == QLatin1Char('"')) ++i;
                else break;
            }
            continue;
        }
        if (c == QLatin1Char('\'')) {
            if (i + 1 < t.size() && t[i + 1] == QLatin1Char('[')) continue;   // (a quoted name that begins with a link's number: the bracket is looked at next)
            for (++i; i < t.size(); ++i) {
                if (t[i] != QLatin1Char('\'')) continue;
                if (i + 1 < t.size() && t[i + 1] == QLatin1Char('\'')) ++i;
                else break;
            }
            continue;
        }
        if (c != QLatin1Char('[')) continue;
        const qsizetype end = skipBracket(i);
        const bool afterName = i > 0 && (t[i - 1].isLetterOrNumber() || t[i - 1] == QLatin1Char('_') || t[i - 1] == QLatin1Char('.') || t[i - 1] == QLatin1Char(']'));
        if (!afterName) {
            const QString inside = t.mid(i + 1, end - i - 1);
            bool ok = !inside.isEmpty() && inside.size() < 8;
            for (const QChar d : inside)
                if (!d.isDigit()) ok = false;
            if (ok) {
                const int n = inside.toInt();
                if (n < 1 || n > int(usable.size()) || !usable[size_t(n - 1)]) return true;
            }
        }
        i = end;
    }
    return false;
}

// The id of the relationship that names the address of the link at `place` in a sheet's links.
QByteArray linkRelId(qsizetype place) { return "rIdLink" + QByteArray::number(qlonglong(place) + 1); }

// The `hyperlinks` element of a sheet's links (empty for none): an address outside the workbook is named by a relationship (see linkRelsXml), a place in it is in the element.
QByteArray hyperlinksXml(const QVector<LinkSpec> &links)
{
    QByteArray o;
    for (qsizetype k = 0; k < links.size(); ++k) {
        const LinkSpec &l = links[k];
        if (!l.range.valid || (l.target.isEmpty() && l.location.isEmpty())) continue;
        o += "<hyperlink" + attr("ref", rangeName(l.range).toLatin1());
        if (!l.target.isEmpty()) o += attr("r:id", linkRelId(k));
        else o += attrText("location", l.location);
        if (!l.display.isEmpty()) o += attrText("display", l.display);
        if (!l.tip.isEmpty()) o += attrText("tooltip", l.tip);
        o += "/>";
    }
    return o.isEmpty() ? o : "<hyperlinks>" + o + "</hyperlinks>";
}

QByteArray linkRelsXml(const QVector<LinkSpec> &links)
{
    QByteArray o;
    for (qsizetype k = 0; k < links.size(); ++k) {
        const LinkSpec &l = links[k];
        if (!l.range.valid || l.target.isEmpty()) continue;
        o += "<Relationship Id=\"" + linkRelId(k) + "\" Type=\"" + QByteArray(kRelNs) + "/hyperlink\"" + attrText("Target", l.target) + " TargetMode=\"External\"/>";
    }
    return o;
}

class SheetWriter {
public:
    SheetWriter(const Workbook &book, const Sheet &sheet, Out *out, const std::atomic<bool> *cancel, qint64 *stringRefs)
        : m_book(book), m_sheet(sheet), m_out(*out), m_cancel(cancel), m_stringRefs(stringRefs)
    {
    }

    // The links a formula may name (by number from 1); a formula that names another is written as its value. Without this, none is looked for.
    void setUsableLinks(const std::vector<bool> *usable) { m_usableLinks = usable; }

    bool write()
    {
        const SheetView &v = m_sheet.view;
        m_out += kXmlHead;
        m_out += QByteArray("<worksheet xmlns=\"") + kMainNs + "\" xmlns:r=\"" + kRelNs + "\">";
        const QByteArray tab = colorElement("tabColor", m_sheet.tabColor), fit = fitToPageXml(m_sheet.page, QByteArray());
        QByteArray transition;
        if (m_sheet.transitionEvaluation) transition += attr("transitionEvaluation", "1");
        if (m_sheet.transitionEntry) transition += attr("transitionEntry", "1");
        QByteArray outline;
        if (!m_sheet.format.summaryBelow || !m_sheet.format.summaryRight || m_sheet.format.applyStyles)
            outline = "<outlinePr" + (m_sheet.format.applyStyles ? attr("applyStyles", "1") : QByteArray()) + attr("summaryBelow", m_sheet.format.summaryBelow ? "1" : "0") + attr("summaryRight", m_sheet.format.summaryRight ? "1" : "0") + "/>";
        if (!m_sheet.codeName.isEmpty()) transition = attrText("codeName", m_sheet.codeName) + transition;
        if (!tab.isEmpty() || !outline.isEmpty() || !fit.isEmpty() || !transition.isEmpty()) m_out += "<sheetPr" + transition + ">" + tab + outline + fit + "</sheetPr>";
        if (m_sheet.dimension.valid) m_out += "<dimension" + attr("ref", rangeName(m_sheet.dimension).toLatin1()) + "/>";
        // how the sheet was left on the screen
        QByteArray view = "<sheetView";
        if (!v.showGridLines) view += attr("showGridLines", "0");
        if (!v.showHeadings) view += attr("showRowColHeaders", "0");
        if (!v.showZeros) view += attr("showZeros", "0");
        if (v.rightToLeft) view += attr("rightToLeft", "1");
        if (v.tabSelected) view += attr("tabSelected", "1");
        if (v.zoom != 100 && v.zoom > 0) view += attr("zoomScale", num(v.zoom)) + attr("zoomScaleNormal", num(v.zoom));
        if (v.topRow || v.leftCol) view += attr("topLeftCell", cellName(v.topRow, v.leftCol).toLatin1());
        view += attr("workbookViewId", "0") + ">";
        QByteArray activePane;
        if (v.split && (v.splitX || v.splitY)) {
            activePane = v.splitX && v.splitY ? "bottomRight" : v.splitY ? "bottomLeft" : "topRight";
            view += "<pane";
            if (v.splitX) view += attr("xSplit", num(v.splitX));
            if (v.splitY) view += attr("ySplit", num(v.splitY));
            view += attr("topLeftCell", cellName(v.paneRow, v.paneCol).toLatin1()) + attr("activePane", activePane) + attr("state", "split") + "/>";
        } else if (v.frozen && (v.frozenRows || v.frozenCols)) {
            activePane = v.frozenRows && v.frozenCols ? "bottomRight" : v.frozenRows ? "bottomLeft" : "topRight";
            view += "<pane";
            if (v.frozenCols) view += attr("xSplit", num(v.frozenCols));
            if (v.frozenRows) view += attr("ySplit", num(v.frozenRows));
            view += attr("topLeftCell", cellName(v.paneRow, v.paneCol).toLatin1()) + attr("activePane", activePane) + attr("state", "frozen") + "/>";
        }
        view += "<selection";
        if (!activePane.isEmpty()) view += attr("pane", activePane);
        const QByteArray active = cellName(v.activeRow, v.activeCol).toLatin1();
        view += attr("activeCell", active) + attr("sqref", active) + "/></sheetView>";
        m_out += "<sheetViews>" + view + "</sheetViews>";
        // the sizes of rows and columns that have none of their own
        const SheetFormat &f = m_sheet.format;
        QByteArray fmt = "<sheetFormatPr" + attr("baseColWidth", num(f.baseColWidth));
        if (f.defaultColWidth > 0) fmt += attr("defaultColWidth", real(f.defaultColWidth));
        fmt += attr("defaultRowHeight", real(f.defaultRowHeight));
        if (f.customHeight) fmt += attr("customHeight", "1");
        if (f.zeroHeight) fmt += attr("zeroHeight", "1");
        m_out += fmt + "/>";
        if (!m_sheet.columns.isEmpty()) {
            QByteArray cols = "<cols>";
            for (const ColumnSpan &c : m_sheet.columns) {
                cols += "<col" + attr("min", num(qint64(c.first) + 1)) + attr("max", num(qint64(c.last) + 1));
                if (c.width >= 0) cols += attr("width", real(c.width));
                if (c.style) cols += attr("style", num(c.style));
                if (c.hidden) cols += attr("hidden", "1");
                if (c.customWidth) cols += attr("customWidth", "1");
                cols += "/>";
            }
            m_out += cols + "</cols>";
        }
        if (!cells()) return false;
        if (m_sheet.isProtected) m_out += "<sheetProtection sheet=\"1\" objects=\"1\" scenarios=\"1\"/>";
        m_out += scenariosXml(m_sheet.scenarios);
        if (m_sheet.autoFilter.valid()) m_out += autoFilterElement(m_sheet.autoFilter, QByteArray());
        if (!m_sheet.merges.isEmpty()) {
            QByteArray merges = "<mergeCells" + attr("count", num(m_sheet.merges.size())) + ">";
            for (const CellRange &r : m_sheet.merges) merges += "<mergeCell" + attr("ref", rangeName(r).toLatin1()) + "/>";
            m_out += merges + "</mergeCells>";
        }
        QByteArray conditionalExtensions;
        m_out += conditionalFormatsXml(m_sheet.conditionalFormats, &conditionalExtensions);
        m_out += validationsXml(m_sheet.validations);
        m_out += hyperlinksXml(m_sheet.links);
        m_out += pageSetupElementsXml(m_sheet.page, QByteArray());
        if (!m_sheet.importedCharts.isEmpty() || !m_sheet.importedDrawing.isEmpty()) m_out += "<drawing r:id=\"rId1\"/>";   // (the drawing the charts of an older workbook are in: see writeBaseXlsx)
        if (!m_sheet.importedNotes.isEmpty() || !m_sheet.importedControls.isEmpty()) m_out += "<legacyDrawing r:id=\"rId3\"/>";   // (the drawing of the notes and form controls of an OpenDocument sheet: see writeBaseXlsx)
        const QByteArray validationExtension = validationsExtensionXml(m_sheet.validations);
        if (!validationExtension.isEmpty()) {
            if (conditionalExtensions.isEmpty()) conditionalExtensions = "<extLst>" + validationExtension + "</extLst>";
            else conditionalExtensions.insert(conditionalExtensions.lastIndexOf("</extLst>"), validationExtension);
        }
        m_out += conditionalExtensions;
        m_out += "</worksheet>";
        m_out.flush();
        return !m_stopped;
    }

private:
    const QByteArray &column(quint32 col)
    {
        if (quint32(m_columns.size()) <= col) m_columns.resize(int(col) + 1);
        QByteArray &name = m_columns[int(col)];
        if (name.isEmpty()) name = columnName(col).toLatin1();
        return name;
    }

    void openRow(quint32 row, const RowSpec *spec)
    {
        QByteArray r = "<row" + attr("r", num(qint64(row) + 1));
        // (a sheet that hides the rows it does not list: a row with cells and no row of its own is one of those, and says so)
        if (!spec && m_sheet.format.zeroHeight) r += attr("hidden", "1");
        if (spec) {
            if (spec->style) r += attr("s", num(spec->style));
            if (spec->customFormat) r += attr("customFormat", "1");
            if (spec->height >= 0) r += attr("ht", real(spec->height));
            if (spec->hidden) r += attr("hidden", "1");
            if (spec->customHeight) r += attr("customHeight", "1");
        }
        m_out += r + ">";
        m_rowOpen = true;
    }
    void closeRow()
    {
        if (m_rowOpen) m_out += "</row>";
        m_rowOpen = false;
    }
    // The rows that have a spec and no cells, up to (not including) `before`.
    void rowsWithoutCells(quint32 before)
    {
        while (m_spec < m_specs.size() && m_specs[m_spec].row < before) {
            const RowSpec &s = m_specs[m_spec++];
            if (m_spec < m_specs.size() && m_specs[m_spec].row == s.row) continue;   // (a row the file names twice: the last stands)
            openRow(s.row, &s);
            closeRow();
        }
    }

    void cell(quint32 row, quint32 col, const Cell &c)
    {
        QByteArray e = "<c" + attr("r", column(col) + num(qint64(row) + 1));
        if (c.style) e += attr("s", num(c.style));
        const bool formula = c.hasFormula() && !(c.flags & ArrayMember);
        QByteArray f;
        if (formula) {
            QString text = m_sheet.formulaText(c);
            if (m_usableLinks && namesMissingLink(text, *m_usableLinks)) text.clear();
            if (c.flags & DataTable) {
                QString r1, r2;
                tableInputs(text, &r1, &r2);
                const CellRange range = m_sheet.formulaRange(c);
                if ((!r1.isEmpty() || !r2.isEmpty()) && range.valid) {
                    f = "<f t=\"dataTable\"" + attr("ref", rangeName(range).toLatin1());
                    if (!r1.isEmpty() && !r2.isEmpty()) f += attr("dt2D", "1") + attr("dtr", "1") + attr("r1", r1.toLatin1()) + attr("r2", r2.toLatin1());
                    else if (!r1.isEmpty()) f += attr("dtr", "1") + attr("r1", r1.toLatin1());   // (one input, a row input cell)
                    else f += attr("r1", r2.toLatin1());                                          // (one input, a column input cell)
                    f += "/>";
                }
            } else if (!text.isEmpty()) {
                if (c.flags & (ArrayFormula | SpillFormula)) {
                    const CellRange range = m_sheet.formulaRange(c);
                    f = range.valid ? "<f t=\"array\"" + attr("ref", rangeName(range).toLatin1()) + ">" : QByteArray("<f>");
                } else {
                    f = "<f>";
                }
                f += escapeText(text) + "</f>";
            }
        }
        QByteArray v;
        switch (c.type) {
        case CellType::Number:
        case CellType::Date:
            if (std::isfinite(c.number)) {
                v = "<v>" + real(c.number) + "</v>";
            } else {   // (the XML form has no such number)
                e += attr("t", "e");
                v = "<v>#NUM!</v>";
            }
            break;
        case CellType::Bool: e += attr("t", "b"); v = c.number != 0 ? "<v>1</v>" : "<v>0</v>"; break;
        case CellType::Error: e += attr("t", "e"); v = "<v>" + escapeText(errorText(CellError(quint8(c.number)))) + "</v>"; break;
        case CellType::SharedString:
            e += attr("t", "s");
            v = "<v>" + num(c.textIndex()) + "</v>";
            ++*m_stringRefs;
            break;
        case CellType::InlineString: {
            e += attr("t", "inlineStr");
            const QString text = m_sheet.text(c, m_book.sharedStrings());
            const auto runs = m_sheet.richTexts.constFind(c.textIndex());
            v = "<is>" + (runs != m_sheet.richTexts.cend() ? richRuns(text, runs.value(), m_sheet.richFonts) : textElement("t", text)) + "</is>";
            break;
        }
        case CellType::FormulaString: e += attr("t", "str"); v = textElement("v", m_sheet.text(c, m_book.sharedStrings())); break;
        default: break;
        }
        if (f.isEmpty() && v.isEmpty()) m_out += e + "/>";
        else m_out += e + ">" + f + v + "</c>";
    }

    bool cells()
    {
        m_specs = m_sheet.placedRowSpecs();
        std::stable_sort(m_specs.begin(), m_specs.end(), [](const RowSpec &a, const RowSpec &b) { return a.row < b.row; });
        m_out += "<sheetData>";
        quint32 current = 0;
        bool any = false;
        qint64 done = 0;
        m_sheet.cells.forEach([&](quint32 row, quint32 col, const Cell &c) {
            if (m_stopped) return;
            if (++done % 8192 == 0 && m_cancel && m_cancel->load(std::memory_order_relaxed)) {
                m_stopped = true;
                return;
            }
            if (!any || row != current) {
                closeRow();
                rowsWithoutCells(row);
                // (the row's own spec: the last the file gave it)
                const RowSpec *spec = nullptr;
                while (m_spec < m_specs.size() && m_specs[m_spec].row <= row) {
                    if (m_specs[m_spec].row == row) spec = &m_specs[m_spec];
                    ++m_spec;
                }
                openRow(row, spec);
                current = row;
                any = true;
            }
            cell(row, col, c);
        });
        if (m_stopped) return false;
        closeRow();
        rowsWithoutCells(0xFFFFFFFFu);
        m_out += "</sheetData>";
        return true;
    }

    const Workbook &m_book;
    const Sheet &m_sheet;
    Out &m_out;
    const std::atomic<bool> *m_cancel;
    qint64 *m_stringRefs;
    const std::vector<bool> *m_usableLinks = nullptr;
    QVector<QByteArray> m_columns;
    QVector<RowSpec> m_specs;
    qsizetype m_spec = 0;
    bool m_rowOpen = false;
    bool m_stopped = false;
};

// The shared strings part with the first `count` strings (the file's: an edit may have added more since, which the changes carry).
QByteArray sharedStringsPart(const SharedStrings &shared, qsizetype count, qint64 references)
{
    QByteArray o = kXmlHead;
    o.reserve(qsizetype(shared.chars * 2 + count * 24 + 256));
    o += QByteArray("<sst xmlns=\"") + kMainNs + "\"" + attr("count", num(std::max<qint64>(references, count))) + attr("uniqueCount", num(count)) + ">";
    for (qsizetype i = 0; i < count && i < shared.strings.size(); ++i) {
        const auto runs = shared.rich.constFind(qint32(i));
        o += "<si>" + (runs != shared.rich.cend() ? richRuns(shared.strings[int(i)], runs.value(), shared.richFonts) : textElement("t", shared.strings[int(i)])) + "</si>";
    }
    return o + "</sst>";
}

} // namespace

namespace {

// Where the charts of a sheet of the older form lie: the record gives how far into a cell a corner is as a part of the cell, so the sizes of the sheet's own columns and rows turn that
// into EMU. Every place is kept to the grid of the XML form, and an end is never before its start.
class ChartGrid {
public:
    explicit ChartGrid(const Sheet &sheet) : m_sheet(sheet)
    {
        for (const RowSpec &r : sheet.rowSpecs) m_rows.insert(r.row, r);
    }
    DrawingAnchor anchorOf(const ImportedChart &c) const
    {
        DrawingAnchor a;
        if (c.absolute) {
            a.kind = AnchorKind::Absolute;
            a.x = a.y = 0;
            a.cx = 9144000;   // (a page: 10 by 7 inches)
            a.cy = 6400800;
            return a;
        }
        a.from.col = std::min<quint32>(c.col1, 16383);
        a.from.row = std::min<quint32>(c.row1, 1048575);
        a.to.col = std::min<quint32>(c.col2, 16383);
        a.to.row = std::min<quint32>(c.row2, 1048575);
        a.from.colOff = c.dx1 * columnEmu(a.from.col) / 1024;
        a.from.rowOff = c.dy1 * rowEmu(a.from.row) / 256;
        a.to.colOff = c.dx2 * columnEmu(a.to.col) / 1024;
        a.to.rowOff = c.dy2 * rowEmu(a.to.row) / 256;
        if (a.to.col < a.from.col) {
            a.to.col = a.from.col;
            a.to.colOff = a.from.colOff;
        }
        if (a.to.row < a.from.row) {
            a.to.row = a.from.row;
            a.to.rowOff = a.from.rowOff;
        }
        if (a.to.col == a.from.col && a.to.colOff < a.from.colOff) a.to.colOff = a.from.colOff;
        if (a.to.row == a.from.row && a.to.rowOff < a.from.rowOff) a.to.rowOff = a.from.rowOff;
        return a;
    }

private:
    qint64 columnEmu(quint32 col) const
    {
        double width = m_sheet.format.defaultColWidth > 0 ? m_sheet.format.defaultColWidth : 9.140625;
        for (const ColumnSpan &c : m_sheet.columns)
            if (col >= c.first && col <= c.last) {
                if (c.hidden) return 0;
                if (c.width >= 0) width = c.width;
                break;
            }
        return qint64(width * 7.0) * 9525;
    }
    qint64 rowEmu(quint32 row) const
    {
        double height = m_sheet.format.defaultRowHeight > 0 ? m_sheet.format.defaultRowHeight : 15;
        const auto it = m_rows.constFind(row);
        if (it != m_rows.constEnd()) {
            if (it->hidden) return 0;
            if (it->height >= 0) height = it->height;
        }
        return qint64(height * 12700.0);
    }
    const Sheet &m_sheet;
    QHash<quint32, RowSpec> m_rows;
};

} // namespace

namespace {

// The drawing without the frames of embedded objects of another kind (the anchors that name an object, and the relationships and packages they used): a window that holds the objects as objects
// has them written in the sheet instead. The pictures of the frames are left in the media the drawing has, with no anchor that names them.
void dropFramesOfObjects(ImportedDrawing *d)
{
    if (d->objects.isEmpty() && d->frames.isEmpty()) return;
    const QByteArray mark = "<a:ext uri=\"" + QByteArray(odsdraw::kObjectUri) + "\"";
    QVector<QByteArray> kept;
    for (const QByteArray &a : std::as_const(d->anchors))
        if (!a.contains(mark)) kept.push_back(a);
    d->anchors = kept;
    QVector<ImportedRel> rels;
    for (const ImportedRel &r : std::as_const(d->rels))
        if (r.object < 0) rels.push_back(r);
    d->rels = rels;
    d->objects.clear();
    d->frames.clear();
}

// What a frame of an embedded object of another kind is as an object: its package or binary part, the picture the file gave it (a PNG kept as it is, any other kind as the file had it), and
// its place in cells. Nothing if the caps do not let it be held (the budget is the workbook's).
std::optional<HeldObject> heldObjectOf(const ImportedDrawing &d, const ImportedFrame &f, ole::ObjectBudget *budget)
{
    if (f.object < 0 || f.object >= d.objects.size()) return std::nullopt;
    const ImportedObject &o = d.objects[f.object];
    QByteArray picture, extension;
    if (f.media >= 0 && f.media < d.media.size()) {
        picture = d.media[f.media].bytes;
        extension = d.media[f.media].name.mid(d.media[f.media].name.lastIndexOf(QLatin1Char('.')) + 1).toLower().toLatin1();
    }
    const bool ours = o.odf.isEmpty() && ole::kindOfProgId(o.progId) != ole::Kind::Other;
    // (a picture that is not a PNG is kept as it is: the object core keeps only a PNG as its picture)
    std::optional<ole::EmbeddedObject> kept = ole::keepObject(ours ? o.progId : QString(), o.bytes, picture, 0, 0, *budget);
    if (!kept) return std::nullopt;
    if (!ours) {
        // (an object of an OpenDocument file has no program ID; one that another kind of file named has the one it named)
        if (!o.odf.isEmpty() || o.progId.isEmpty()) kept->progId.clear();
        else kept->progId = o.progId;
        kept->isOurs = false;
        kept->odfForm = ole::odfFormOfName(o.odf);
        kept->mediaType = o.mediaType;
    }
    if (kept->previewPng.isEmpty() && !picture.isEmpty() && budget->admit(0, picture.size())) {
        kept->otherPicture = picture;
        kept->otherPictureExt = QString::fromLatin1(extension);
        const char *type = odt::contentTypeOf(QString::fromLatin1(extension));
        kept->otherPictureType = type ? QString::fromLatin1(type) : QString();
    }
    HeldObject h;
    h.object = *kept;
    h.anchor.kind = AnchorKind::TwoCell;
    h.anchor.from = {f.fromCol, f.fromRow, f.fromColOff, f.fromRowOff};
    h.anchor.to = {f.toCol, f.toRow, f.toColOff, f.toRowOff};
    // (the size the cells give it, as a reader of an embedded object's place measures it)
    h.object.widthEmu = std::max<qint64>(0, (qint64(f.toCol) - qint64(f.fromCol)) * 609600 + f.toColOff - f.fromColOff);
    h.object.heightEmu = std::max<qint64>(0, (qint64(f.toRow) - qint64(f.fromRow)) * 190500 + f.toRowOff - f.fromRowOff);
    return h;
}

} // namespace

std::shared_ptr<const Package> makeObjectPackage(const Workbook &book, std::shared_ptr<const std::vector<std::vector<HeldObject>>> *heldOut)
{
    if (heldOut) heldOut->reset();
    const ForeignBook *foreign = book.foreignBook();
    if (!foreign && !book.isConverted()) return nullptr;   // (a workbook of the older binary form has its pictures here too: its sheets' importedDrawing)
    auto held = std::make_shared<std::vector<std::vector<HeldObject>>>(size_t(book.info().sheets.size()));
    ole::ObjectBudget heldBudget;
    bool anyHeld = false;
    const QString drawingType = QString(kRelNs) + QStringLiteral("/drawing"), imageType = QString(kRelNs) + QStringLiteral("/image");
    PackageWriter writer;
    int drawings = 0, mediaFiles = 0, chartFiles = 0, objectFiles = 0;
    std::map<std::pair<const char *, qsizetype>, QString> partOfBytes;   // a picture that many sheets show (one set of bytes, held once) is one part
    const QString chartType = QString(kRelNs) + QStringLiteral("/chart");
    for (int i = 0; i < book.info().sheets.size(); ++i) {
        if (foreign ? !foreign->mayHaveDrawings(i) : !(book.hasImportedPictures(i) || book.importedChartCount(i) > 0)) continue;
        Sheet sheet;
        if (!book.readSheet(i, &sheet) || (sheet.importedDrawing.isEmpty() && sheet.importedCharts.isEmpty() && sheet.importedControls.isEmpty())) continue;
        for (const ImportedFrame &f : std::as_const(sheet.importedDrawing.frames))
            if (const std::optional<HeldObject> h = heldObjectOf(sheet.importedDrawing, f, &heldBudget)) {
                (*held)[size_t(i)].push_back(*h);
                anyHeld = true;
            }
        dropFramesOfObjects(&sheet.importedDrawing);
        if (sheet.importedDrawing.isEmpty() && sheet.importedCharts.isEmpty() && sheet.importedControls.isEmpty()) continue;
        const ImportedDrawing &d = sheet.importedDrawing;
        QVector<std::pair<QString, QString>> chartRels;   // (the relationship id and part of each chart of the older form)
        const QString sheetPart = baseSheetPart(i), drawingPart = QStringLiteral("/xl/drawings/drawing%1.xml").arg(++drawings);
        writer.addPart(sheetPart, QByteArray("<worksheet/>"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
        QByteArray anchors;
        // (the charts of a sheet of the older binary form come first, as a save writes them: they are the sheet's importedCharts, shown from here as the XML form's charts are)
        {
            const ChartGrid grid(sheet);
            int k = 0;
            for (const ImportedChart &chart : std::as_const(sheet.importedCharts)) {
                ++k;
                const QString part = QStringLiteral("/xl/charts/chart%1.xml").arg(++chartFiles), id = QStringLiteral("rIdX%1").arg(k);
                writer.addPart(part, chart.part, QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
                anchors += chartAnchorXml(grid.anchorOf(chart), k + 1, QStringLiteral("Chart %1").arg(k), id);
                chartRels.append({id, part});
            }
        }
        for (const QByteArray &a : d.anchors) anchors += a;
        writer.addPart(drawingPart, newDrawingXml(anchors), QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"));
        writer.addRelationshipWithId(sheetPart, QStringLiteral("rId1"), drawingType, drawingPart);
        if (!sheet.importedControls.isEmpty()) {
            // (the form controls of an OpenDocument sheet are shown from a legacy drawing of the sheet's own, as the .xlsx form keeps them)
            const QString vmlPart = QStringLiteral("/xl/drawings/vmlDrawing%1.vml").arg(drawings);
            writer.addPart(vmlPart, controlsDrawingFor(QByteArray(), sheet.importedControls), QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"));
            writer.addRelationshipWithId(sheetPart, QStringLiteral("rId2"), QString(kRelNs) + QStringLiteral("/vmlDrawing"), vmlPart);
        }
        QVector<QString> partOfMedia;
        for (const ImportedMedia &m : d.media) {
            const QString extension = m.name.mid(m.name.lastIndexOf(QLatin1Char('.')) + 1).toLower();
            const char *type = odt::contentTypeOf(extension);
            const auto same = partOfBytes.find({m.bytes.constData(), m.bytes.size()});
            if (same != partOfBytes.end() && !m.bytes.isEmpty()) {
                partOfMedia.append(same->second);
                continue;
            }
            const QString part = QStringLiteral("/xl/media/image%1.%2").arg(++mediaFiles).arg(extension);
            writer.addPart(part, m.bytes, type ? QString::fromLatin1(type) : QStringLiteral("application/octet-stream"));
            partOfBytes[{m.bytes.constData(), m.bytes.size()}] = part;
            partOfMedia.append(part);
        }
        QVector<QString> partOfChart;
        for (const QByteArray &c : d.charts) {
            const QString part = QStringLiteral("/xl/charts/chart%1.xml").arg(++chartFiles);
            writer.addPart(part, c, QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
            partOfChart.append(part);
        }
        QVector<QString> partOfObject;
        for (const ImportedObject &o : d.objects) {
            const QString part = QStringLiteral("/xl/embeddings/oleObject%1.bin").arg(++objectFiles);
            writer.addPart(part, o.bytes, QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject"));
            partOfObject.append(part);
        }
        for (const auto &made : std::as_const(chartRels)) writer.addRelationshipWithId(drawingPart, made.first, chartType, made.second);
        chartRels.clear();
        for (const ImportedRel &r : d.rels) {
            if (r.object >= 0 && r.object < partOfObject.size()) writer.addRelationshipWithId(drawingPart, r.id, QString(kRelNs) + QStringLiteral("/oleObject"), partOfObject[r.object]);
            else if (r.media >= 0 && r.media < partOfMedia.size()) writer.addRelationshipWithId(drawingPart, r.id, imageType, partOfMedia[r.media]);
            else if (r.chart >= 0 && r.chart < partOfChart.size()) writer.addRelationshipWithId(drawingPart, r.id, chartType, partOfChart[r.chart]);
        }
    }
    if (heldOut && anyHeld) *heldOut = held;
    if (drawings == 0) return nullptr;
    auto package = std::make_shared<Package>();
    QString why;
    if (!package->readLazy(writer.finish(), &why)) return nullptr;
    return package;
}

namespace {

// What an OpenDocument file's embedded object becomes in this kind of file: an object of ours (its package is one of ours) is kept as an embedded package; any other is left as the picture it
// has (the object, its relationship, and the extension that names it are taken out). True if one was taken out.
bool dropForeignObjects(ImportedDrawing *d)
{
    QVector<int> place(d->objects.size(), -1);
    QVector<ImportedObject> keep;
    bool dropped = false;
    for (int i = 0; i < d->objects.size(); ++i) {
        const ImportedObject &o = d->objects[i];
        if (o.odf.isEmpty() && ole::kindOfProgId(o.progId) != ole::Kind::Other) {
            place[i] = int(keep.size());
            keep.push_back(o);
        } else dropped = true;
    }
    if (!dropped) return false;
    QSet<QByteArray> gone;
    for (int i = 0; i < d->objects.size(); ++i)
        if (place[i] < 0) gone.insert("r:id=\"rIdO" + QByteArray::number(i + 1) + "\"");
    const QByteArray start = "<a:extLst><a:ext uri=\"" + QByteArray(odsdraw::kObjectUri) + "\">", finish = "</a:ext></a:extLst>";
    for (QByteArray &a : d->anchors) {
        const qsizetype at = a.indexOf(start);
        if (at < 0) continue;
        const qsizetype end = a.indexOf(finish, at);
        if (end < 0) continue;
        const QByteArray mark = a.mid(at, end - at);
        for (const QByteArray &g : std::as_const(gone))
            if (mark.contains(g)) {
                a.remove(at, end + finish.size() - at);
                break;
            }
    }
    QVector<ImportedRel> rels;
    for (ImportedRel r : std::as_const(d->rels)) {
        if (r.object >= 0) {
            if (place[r.object] < 0) continue;
            r.object = place[r.object];
        }
        rels.push_back(r);
    }
    d->rels = rels;
    d->objects = keep;
    return true;
}

} // namespace

// An object of ours is written as an embedded package of its kind; any other (kept only for a file that goes on to be an OpenDocument one) as a binary part.
static bool isOurObject(const ImportedObject &o) { return o.odf.isEmpty() && ole::kindOfProgId(o.progId) != ole::Kind::Other && ole::looksLikePackage(o.bytes); }

void Workbook::makeStyleTables()
{
    if (!isConverted() || !m_styles.styleXfs.isEmpty() || !m_styles.cellStyles.isEmpty()) return;
    // (what the file has of them is what the part of the base file says, written as a save writes it, or the part of the file already saved)
    QByteArray part;
    if (m_package.isLazy()) {
        part = m_package.part(m_stylesPart);
    } else {
        QSet<int> addedFormats;
        for (const AddedNumberFormat &f : addedNumberFormats()) addedFormats.insert(f.id);
        part = jp::office::sheet::stylesPart(m_styles, qsizetype(m_formatsInFile), addedFormats);
    }
    QBuffer in(&part);
    Styles read;
    if (part.isEmpty() || !in.open(QIODevice::ReadOnly) || !readStyles(&in, m_limits, &read) || read.styleXfs.isEmpty() || read.cellStyles.isEmpty()) return;
    m_styles.styleXfs = read.styleXfs;
    m_styles.cellStyles = read.cellStyles;
    m_styleXfsInFile = m_styles.styleXfs.size();
}

bool writeBaseXlsx(const Workbook &book, QByteArray *out, QString *error, const std::atomic<bool> *cancel, QStringList *notes, bool keepOdfObjects, int extraLinks, bool dropLinks, bool keepOdfNotes, int oldKept, std::vector<std::pair<int, NoteOp>> *threadOps)
{
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    if (!book.isConverted()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The workbook is not one that was read from a file of another form."));
    // The file is made of the sheets that were read, as they were read (by the names they had, whether or not a person has since renamed, deleted, or moved them: the changes are put in
    // this file after, as in any other).
    WorkbookInfo info = book.info();
    {
        QVector<SheetEntry> read;
        for (SheetEntry e : info.sheets) {
            if (e.isNew) continue;
            if (!e.fileName.isEmpty()) e.name = e.fileName;
            e.deleted = false;
            read.append(e);
        }
        info.sheets = read;
    }
    // (a sheet that is a chart is written as one: the part of its own kind, with the drawing that holds its chart)
    const auto isChartSheet = [&info](int i) { return i >= 0 && i < info.sheets.size() && info.sheets[i].kind == SheetKind::Chartsheet; };
    ZipWriter zip;
    // The charts of the older form are counted first, so that the content types (the first entry of the file) can name them: the drawing of a sheet, and the parts of its charts.
    std::vector<int> drawingOf(size_t(info.sheets.size()), 0), firstChart(size_t(info.sheets.size()), 0);
    int drawings = 0, charts = 0;
    for (int i = 0; i < info.sheets.size(); ++i) {
        const int n = book.importedChartCount(i);
        if (n <= 0) continue;
        drawingOf[size_t(i)] = ++drawings;
        firstChart[size_t(i)] = charts + 1;
        charts += n;
    }
    // The drawing objects of a workbook read from an OpenDocument spreadsheet: a sheet that may have some is read to find them (and what they come to is kept, so that what is written is what was
    // counted), and the pictures are named by the extension they will have.
    const QString foreignNote = QCoreApplication::translate("jp::office::sheet::Save", "embedded objects made in another kind of file (kept as pictures)");
    std::vector<ImportedDrawing> importedOf(size_t(info.sheets.size()));
    std::vector<int> firstImportedChart(size_t(info.sheets.size()), 0);   // the number of the first chart part of a sheet's imported drawing
    QSet<QString> objectExtensions;                                       // the extensions of the packages written for the embedded objects of ours
    int objectFiles = 0;                                                  // the packages written for them
    std::vector<std::unique_ptr<Sheet>> readFirst(size_t(info.sheets.size()));   // (a sheet read to find its objects is kept to be written: it is read once)
    QSet<QString> mediaExtensions;
    std::vector<bool> hasControls(size_t(info.sheets.size()), false);   // the sheets that have form controls of an OpenDocument file to write
    std::vector<bool> hasNotes(size_t(info.sheets.size()), false);   // the sheets that have notes of an OpenDocument file to write
    qint64 noteChars = 0;
    std::vector<qsizetype> noteLimit(size_t(info.sheets.size()), -1);   // the most notes of a sheet that are written (-1: all): the notes of all the sheets together are bounded as those of one workbook are
    qint64 notesLeft = 0;                                                  // how many were left out for that
    // The first notes of `list` (whole ones) that fit what is left of the workbook's limit: how many.
    auto notesThatFit = [&](const QVector<ImportedNote> &list) {
        qsizetype fit = 0;
        for (const ImportedNote &n : list) {
            const qint64 chars = n.text.size() + n.author.size();
            if (noteChars + chars > kMaxNoteCharsPerBook) break;
            noteChars += chars;
            ++fit;
        }
        notesLeft += list.size() - fit;
        return fit;
    };
    // The first controls of `list` that fit what is left of the workbook's limits (their count and their label text): the rest are cut off, and counted.
    qint64 controlsKept = 0, controlChars = 0, controlsLeft = 0;
    auto controlsThatFit = [&](QVector<FormControl> *list) {
        qsizetype fit = 0;
        for (const FormControl &c : *list) {
            if (controlsKept >= kMaxControlsPerBook || controlChars + c.text.size() > kMaxControlTextPerBook) break;
            controlChars += c.text.size();
            ++controlsKept;
            ++fit;
        }
        controlsLeft += list->size() - fit;
        list->resize(fit);
    };
    if (const ForeignBook *foreign = book.foreignBook()) {
        for (int i = 0; i < info.sheets.size(); ++i) {
            if (cancel && cancel->load(std::memory_order_relaxed)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
            const bool wantDrawing = foreign->mayHaveDrawings(i), wantNotes = foreign->mayHaveNotes(i);
            if (!wantDrawing && !wantNotes) continue;
            Sheet look;
            if (!book.readSheet(i, &look)) continue;
            if (wantNotes && !look.importedNotes.isEmpty()) {
                // (what is past the bound is left out, and said)
                const qsizetype fit = notesThatFit(look.importedNotes);
                if (fit > 0) {
                    hasNotes[size_t(i)] = true;
                    noteLimit[size_t(i)] = fit;
                }
            }
            controlsThatFit(&look.importedControls);
            if (!look.importedControls.isEmpty()) hasControls[size_t(i)] = true;
            if (!wantDrawing || look.importedDrawing.isEmpty()) {
                if (hasControls[size_t(i)]) readFirst[size_t(i)] = std::make_unique<Sheet>(std::move(look));
                continue;
            }
            // (a workbook that a window holds the objects of has them written in the sheets as objects, not in the drawings)
            if (book.heldObjects()) {
                dropFramesOfObjects(&look.importedDrawing);
                if (look.importedDrawing.isEmpty()) continue;
            }
            importedOf[size_t(i)] = std::move(look.importedDrawing);
            if (!keepOdfObjects && dropForeignObjects(&importedOf[size_t(i)]) && notes && !notes->contains(foreignNote)) notes->append(foreignNote);
            readFirst[size_t(i)] = std::make_unique<Sheet>(std::move(look));
            if (drawingOf[size_t(i)] == 0) drawingOf[size_t(i)] = ++drawings;
            for (const ImportedMedia &m : std::as_const(importedOf[size_t(i)].media)) mediaExtensions.insert(m.name.mid(m.name.lastIndexOf(QLatin1Char('.')) + 1).toLower());
            firstImportedChart[size_t(i)] = charts + 1;
            for (const ImportedObject &o : std::as_const(importedOf[size_t(i)].objects)) objectExtensions.insert(isOurObject(o) ? ole::extensionOf(ole::kindOfProgId(o.progId)) : QStringLiteral("bin"));
            charts += int(importedOf[size_t(i)].charts.size());
        }
    } else if (book.isConverted()) {
        // The pictures of a workbook of the older binary form: a sheet that has some is read to find them (and kept, so that it is read once). A sheet that has charts too has them in the same drawing:
        // the charts first, then the pictures, as the sheet's drawing writes both below.
        for (int i = 0; i < info.sheets.size(); ++i) {
            if (!book.hasImportedPictures(i)) continue;
            if (cancel && cancel->load(std::memory_order_relaxed)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
            Sheet look;
            if (!book.readSheet(i, &look) || look.importedDrawing.isEmpty()) continue;
            // (a workbook that a window holds the objects of has them written in the sheets as objects, not in the drawings)
            if (book.heldObjects()) {
                dropFramesOfObjects(&look.importedDrawing);
                if (look.importedDrawing.isEmpty()) continue;
            }
            importedOf[size_t(i)] = std::move(look.importedDrawing);
            readFirst[size_t(i)] = std::make_unique<Sheet>(std::move(look));
            if (drawingOf[size_t(i)] == 0) drawingOf[size_t(i)] = ++drawings;
            for (const ImportedMedia &m : std::as_const(importedOf[size_t(i)].media)) mediaExtensions.insert(m.name.mid(m.name.lastIndexOf(QLatin1Char('.')) + 1).toLower());
            firstImportedChart[size_t(i)] = charts + 1;
            for (const ImportedObject &o : std::as_const(importedOf[size_t(i)].objects)) objectExtensions.insert(isOurObject(o) ? ole::extensionOf(ole::kindOfProgId(o.progId)) : QStringLiteral("bin"));
        }
    }
    // the links to other workbooks of a workbook read from another form (the list its reader handed over): a part for each (its sheets, no stored values) and the address in its relationships, numbered as
    // the formulas number them. A save that drops the links writes none, and the formulas that read them are written as values.
    const std::shared_ptr<ExternalBooks> list = dropLinks ? nullptr : ExternalBooks::read(book, QString());
    const int links = list ? list->count() : 0;
    // (the numbers a formula may name: the links written here that have an address, and the ones the save adds after them; any other number means nothing in the file)
    std::vector<bool> usableLinks;
    for (int k = 1; k <= links; ++k) usableLinks.push_back(!list->target(k).isEmpty());
    usableLinks.insert(usableLinks.end(), size_t(std::max(0, extraLinks)), true);
    for (int k = 1; k <= links; ++k) {
        QByteArray part = kXmlHead;
        part += "<externalLink xmlns=\"" + QByteArray(kMainNs) + "\" xmlns:r=\"" + kRelNs + "\"><externalBook r:id=\"rId1\"><sheetNames>";
        for (const QString &name : list->sheetNames(k)) part += "<sheetName" + attrText("val", name) + "/>";
        part += "</sheetNames></externalBook></externalLink>";
        zip.add(QStringLiteral("xl/externalLinks/externalLink%1.xml").arg(k), part, true);
        if (!list->target(k).isEmpty())
            zip.add(QStringLiteral("xl/externalLinks/_rels/externalLink%1.xml.rels").arg(k),
                    QByteArray(kXmlHead) + "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"" + kRelNs + "/externalLinkPath\"" + attrText("Target", list->target(k))
                        + " TargetMode=\"External\"/></Relationships>",
                    true);
    }
    // the old storages: the macro project as the part a macro-enabled workbook has, and/or all of them as the part of ours (see oldkept.h)
    QByteArray projectBytes, storageBytes;
    if (const auto kept = book.oldKept()) {
        if (oldKept & kBaseKeepProject) projectBytes = oldKeptProjectFile(*kept);
        if (oldKept & kBaseKeepStorages) storageBytes = oldKeptToBytes(*kept);
    }
    const bool project = !projectBytes.isEmpty(), storages = !storageBytes.isEmpty();
    if (project) zip.add(QStringLiteral("xl/vbaProject.bin"), projectBytes, true);
    if (storages) zip.add(QStringLiteral("xl/oldStorages.bin"), storageBytes, true);
    // the document properties a file of another kind held (an OpenDocument file's meta.xml): the core part, and the extended and custom parts when there is something for them
    QByteArray coreProps, appProps, customProps;
    if (book.foreignBook()) {
        const PackageProps held = book.foreignBook()->properties();
        const bool anyStandard = !(held.title.isEmpty() && held.subject.isEmpty() && held.creator.isEmpty() && held.keywords.isEmpty() && held.comments.isEmpty() && held.lastModifiedBy.isEmpty() && held.revision.isEmpty()
                                   && !held.created.isValid() && !held.modified.isValid() && !held.printed.isValid());
        if (anyStandard) coreProps = writeCoreProps(QByteArray(), held);
        if (held.pages >= 0 || held.words >= 0 || held.characters >= 0 || held.paragraphs >= 0 || held.totalMinutes >= 0) appProps = writeAppProps(QByteArray(), held);
        if (!held.custom.isEmpty()) customProps = writeCustomProps(QByteArray(), held);
        if (!coreProps.isEmpty()) zip.add(QStringLiteral("docProps/core.xml"), coreProps, true);
        if (!appProps.isEmpty()) zip.add(QStringLiteral("docProps/app.xml"), appProps, true);
        if (!customProps.isEmpty()) zip.add(QStringLiteral("docProps/custom.xml"), customProps, true);
    }
    // [Content_Types].xml and the relationships
    {
        QByteArray types = kXmlHead;
        types += "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                 "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                 "<Override PartName=\"/xl/workbook.xml\" ContentType=\"" + (project ? macroMainType(MacroProgram::Workbook, MacroKind::Plain, true).toLatin1() : QByteArray("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml")) + "\"/>";
        for (int i = 0; i < info.sheets.size(); ++i)
            types += "<Override PartName=\"" + (isChartSheet(i) ? baseChartSheetPart(i) : baseSheetPart(i)).toLatin1() + "\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml." + (isChartSheet(i) ? "chartsheet" : "worksheet") + "+xml\"/>";
        types += "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
                 "<Override PartName=\"/xl/sharedStrings.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml\"/>";
        for (int d = 1; d <= drawings; ++d) types += "<Override PartName=\"/xl/drawings/drawing" + num(d) + ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawing+xml\"/>";
        for (const QString &e : std::as_const(mediaExtensions))
            if (const char *type = odt::contentTypeOf(e)) types += "<Default Extension=\"" + e.toLatin1() + "\" ContentType=\"" + type + "\"/>";
        for (const QString &e : std::as_const(objectExtensions)) types += "<Default Extension=\"" + e.toLatin1() + "\" ContentType=\"" + (e == QLatin1String("xlsx") ? "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet" : e == QLatin1String("bin") ? "application/vnd.openxmlformats-officedocument.oleObject" : "application/vnd.openxmlformats-officedocument.wordprocessingml.document") + "\"/>";
        for (int k = 1; k <= links; ++k) types += "<Override PartName=\"/xl/externalLinks/externalLink" + num(k) + ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml\"/>";
        bool anyNotes = false;
        for (int i = 0; i < info.sheets.size(); ++i)
            if (hasNotes[size_t(i)]) {
                anyNotes = true;
                types += "<Override PartName=\"/xl/comments" + num(i + 1) + ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml\"/>";
            }
        for (int i = 0; i < info.sheets.size(); ++i) anyNotes = anyNotes || hasControls[size_t(i)];
        if (anyNotes) types += "<Default Extension=\"vml\" ContentType=\"application/vnd.openxmlformats-officedocument.vmlDrawing\"/>";
        for (int c = 1; c <= charts; ++c) types += "<Override PartName=\"/xl/charts/chart" + num(c) + ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/>";
        if (!coreProps.isEmpty()) types += "<Override PartName=\"/docProps/core.xml\" ContentType=\"" + QByteArray(kCorePartType) + "\"/>";
        if (!appProps.isEmpty()) types += "<Override PartName=\"/docProps/app.xml\" ContentType=\"" + QByteArray(kAppPartType) + "\"/>";
        if (!customProps.isEmpty()) types += "<Override PartName=\"/docProps/custom.xml\" ContentType=\"" + QByteArray(kCustomPartType) + "\"/>";
        if (project) types += "<Override PartName=\"/xl/vbaProject.bin\" ContentType=\"application/vnd.ms-office.vbaProject\"/>";
        if (storages) types += "<Override PartName=\"/xl/oldStorages.bin\" ContentType=\"" + QByteArray(kOldKeptContentType) + "\"/>";
        types += "</Types>";
        zip.add(QStringLiteral("[Content_Types].xml"), types, true);
        zip.add(QStringLiteral("_rels/.rels"),
                QByteArray(kXmlHead) + "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"" + kRelNs
                    + "/officeDocument\" Target=\"xl/workbook.xml\"/>"
                    + (coreProps.isEmpty() ? QByteArray() : "<Relationship Id=\"rIdCore\" Type=\"" + QByteArray(kCoreRelationship) + "\" Target=\"docProps/core.xml\"/>")
                    + (appProps.isEmpty() ? QByteArray() : "<Relationship Id=\"rIdApp\" Type=\"" + QByteArray(kAppRelationship) + "\" Target=\"docProps/app.xml\"/>")
                    + (customProps.isEmpty() ? QByteArray() : "<Relationship Id=\"rIdCustom\" Type=\"" + QByteArray(kCustomRelationship) + "\" Target=\"docProps/custom.xml\"/>") + "</Relationships>",
                true);
        QByteArray rels = kXmlHead;
        rels += "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
        for (int i = 0; i < info.sheets.size(); ++i)
            rels += "<Relationship Id=\"rId" + num(i + 1) + "\" Type=\"" + kRelNs + (isChartSheet(i) ? "/chartsheet\" Target=\"chartsheets/sheet" : "/worksheet\" Target=\"worksheets/sheet") + num(i + 1) + ".xml\"/>";
        rels += "<Relationship Id=\"rId" + num(info.sheets.size() + 1) + "\" Type=\"" + kRelNs + "/styles\" Target=\"styles.xml\"/>";
        rels += "<Relationship Id=\"rId" + num(info.sheets.size() + 2) + "\" Type=\"" + kRelNs + "/sharedStrings\" Target=\"sharedStrings.xml\"/>";
        for (int k = 1; k <= links; ++k) rels += "<Relationship Id=\"rIdExt" + num(k) + "\" Type=\"" + kRelNs + "/externalLink\" Target=\"externalLinks/externalLink" + num(k) + ".xml\"/>";
        if (project) rels += "<Relationship Id=\"rIdVba\" Type=\"http://schemas.microsoft.com/office/2006/relationships/vbaProject\" Target=\"vbaProject.bin\"/>";
        if (storages) rels += "<Relationship Id=\"rIdOld\" Type=\"" + QByteArray(kOldKeptRelationship) + "\" Target=\"oldStorages.bin\"/>";
        rels += "</Relationships>";
        zip.add(QStringLiteral("xl/_rels/workbook.xml.rels"), rels, true);
    }
    // (a workbook read from an OpenDocument file has its print areas and titles in the sheets: the workbook part is written after them, with them as names; any other keeps the place it had)
    QVector<DefinedName> pageNames;
    const bool namesLate = book.foreignBook() && book.foreignBook()->kind() == QLatin1String(".ods");
    if (!namesLate) zip.add(QStringLiteral("xl/workbook.xml"), workbookPart(info, links, project || storages), true);
    QSet<QString> codeNamesTaken;
    if (isCodeName(info.codeName)) codeNamesTaken.insert(info.codeName.toLower());
    QSet<int> addedFormats;
    for (const Workbook::AddedNumberFormat &f : book.addedNumberFormats()) addedFormats.insert(f.id);
    zip.add(QStringLiteral("xl/styles.xml"), stylesPart(book.styles(), qsizetype(book.cellFormatsInFile()), addedFormats), true);
    // the sheets, one at a time
    qint64 references = 0;
    int mediaFiles = 0;
    std::map<std::pair<const char *, qsizetype>, int> fileOfBytes;   // a picture that many sheets show (one set of bytes, held once) is written once
    for (int i = 0; i < info.sheets.size(); ++i) {
        if (cancel && cancel->load(std::memory_order_relaxed)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
        Sheet sheet;
        if (readFirst[size_t(i)]) {
            sheet = std::move(*readFirst[size_t(i)]);
            readFirst[size_t(i)].reset();
        } else if (!book.readSheet(i, &sheet)) return fail(sheet.error.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "A sheet of the workbook could not be read to be saved.") : sheet.error);
        if (!sheet.error.isEmpty()) return fail(sheet.error);
        sheet.importedDrawing = importedOf[size_t(i)];
        if (!book.foreignBook() && !sheet.importedNotes.isEmpty()) {
            // (a workbook of the older binary form has its notes with its sheets, bounded as the others' are)
            const qsizetype fit = notesThatFit(sheet.importedNotes);
            if (fit > 0) {
                hasNotes[size_t(i)] = true;
                noteLimit[size_t(i)] = fit;
            }
        }
        if (!hasControls[size_t(i)]) sheet.importedControls.clear();
        if (!hasNotes[size_t(i)]) sheet.importedNotes.clear();
        else if (noteLimit[size_t(i)] >= 0 && sheet.importedNotes.size() > noteLimit[size_t(i)]) sheet.importedNotes.resize(noteLimit[size_t(i)]);
        // (the name a sheet has in a macro project is kept when the file carries one, and is the sheet's alone: a name that is not one, or that another sheet or the workbook has, is dropped)
        if (!(project || storages) || !isCodeName(sheet.codeName) || codeNamesTaken.contains(sheet.codeName.toLower())) sheet.codeName.clear();
        else codeNamesTaken.insert(sheet.codeName.toLower());
        QByteArray sheetRels;   // (the relationships of the sheet: its drawing, and its notes)
        if (isChartSheet(i)) {
            // (a sheet that is a chart has no cells: its part names the drawing that holds the chart, and nothing else of the sheet is written)
            const bool drawn = !sheet.importedCharts.isEmpty() || !sheet.importedDrawing.isEmpty();
            zip.add(baseChartSheetPart(i).mid(1), QByteArray(kXmlHead) + "<chartsheet xmlns=\"" + kMainNs + "\" xmlns:r=\"" + kRelNs + "\">" + (drawn ? "<drawing r:id=\"rId1\"/>" : "") + "</chartsheet>", true);
        } else {
            zip.beginStream(baseSheetPart(i).mid(1), true);
            Out sink(&zip);
            SheetWriter writer(book, sheet, &sink, cancel, &references);
            if (book.isConverted()) writer.setUsableLinks(&usableLinks);
            const bool ok = writer.write();
            zip.endStream();
            if (!ok) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
        }
        // (a sheet's drawing holds its charts, and the pictures or other objects it was read with: one part, written once below)
        QByteArray anchors;
        QByteArray drawingRels = kXmlHead;
        drawingRels += "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
        const bool sheetHasDrawing = !sheet.importedCharts.isEmpty() || !sheet.importedDrawing.isEmpty();
        if (!sheet.importedCharts.isEmpty()) {
            // the charts of the older form: one drawing for the sheet, a part for each chart, and the relationships between them
            if (sheet.importedCharts.size() != book.importedChartCount(i)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "A sheet's charts changed while the workbook was being saved."));
            int k = 0;
            const ChartGrid grid(sheet);
            for (const ImportedChart &chart : std::as_const(sheet.importedCharts)) {
                ++k;
                const int number = firstChart[size_t(i)] + k - 1;
                anchors += chartAnchorXml(grid.anchorOf(chart), k + 1, QStringLiteral("Chart %1").arg(k), QStringLiteral("rId%1").arg(k));
                zip.add(QStringLiteral("xl/charts/chart%1.xml").arg(number), chart.part, true);
                drawingRels += "<Relationship Id=\"rId" + num(k) + "\" Type=\"" + kRelNs + "/chart\" Target=\"../charts/chart" + num(number) + ".xml\"/>";
            }
        }
        if (!sheet.importedDrawing.isEmpty()) {
            // the drawing objects of an OpenDocument sheet (or the pictures of one of the older binary form): their anchors, and the relationships to the pictures (each picture a file of its own in the package's folder of media)
            for (const QByteArray &a : std::as_const(sheet.importedDrawing.anchors)) anchors += a;
            QVector<int> fileOfMedia(sheet.importedDrawing.media.size(), 0);
            for (int m = 0; m < sheet.importedDrawing.media.size(); ++m) {
                const ImportedMedia &media = sheet.importedDrawing.media[m];
                const QString extension = media.name.mid(media.name.lastIndexOf(QLatin1Char('.')) + 1).toLower();
                const auto same = fileOfBytes.find({media.bytes.constData(), media.bytes.size()});
                if (same != fileOfBytes.end() && !media.bytes.isEmpty()) {
                    fileOfMedia[m] = same->second;
                    continue;
                }
                fileOfMedia[m] = ++mediaFiles;
                fileOfBytes[{media.bytes.constData(), media.bytes.size()}] = mediaFiles;
                zip.add(QStringLiteral("xl/media/image%1.%2").arg(mediaFiles).arg(extension), media.bytes, extension != QLatin1String("png") && extension != QLatin1String("jpg") && extension != QLatin1String("jpeg"));
            }
            QVector<int> fileOfObject(sheet.importedDrawing.objects.size(), 0);
            for (int o = 0; o < sheet.importedDrawing.objects.size(); ++o) {
                fileOfObject[o] = ++objectFiles;
                const ImportedObject &made = sheet.importedDrawing.objects[o];
                zip.add(isOurObject(made) ? QStringLiteral("xl/embeddings/object%1.%2").arg(objectFiles).arg(ole::extensionOf(ole::kindOfProgId(made.progId))) : QStringLiteral("xl/embeddings/oleObject%1.bin").arg(objectFiles), made.bytes, false);
            }
            for (int c = 0; c < sheet.importedDrawing.charts.size(); ++c) {
                const int number = firstImportedChart[size_t(i)] + c;
                zip.add(QStringLiteral("xl/charts/chart%1.xml").arg(number), sheet.importedDrawing.charts[c], true);
            }
            for (const ImportedRel &rel : std::as_const(sheet.importedDrawing.rels)) {
                if (rel.object >= 0 && rel.object < sheet.importedDrawing.objects.size()) {
                    drawingRels += "<Relationship Id=\"" + rel.id.toUtf8() + "\" Type=\"" + kRelNs + (isOurObject(sheet.importedDrawing.objects[rel.object]) ? "/package\" Target=\"../embeddings/object" + num(fileOfObject[rel.object]) + "." + ole::extensionOf(ole::kindOfProgId(sheet.importedDrawing.objects[rel.object].progId)).toLatin1()
                                                                                                   : "/oleObject\" Target=\"../embeddings/oleObject" + num(fileOfObject[rel.object]) + ".bin") + "\"/>";
                    continue;
                }
                if (rel.chart >= 0 && rel.chart < sheet.importedDrawing.charts.size()) {
                    drawingRels += "<Relationship Id=\"" + rel.id.toUtf8() + "\" Type=\"" + kRelNs + "/chart\" Target=\"../charts/chart" + num(firstImportedChart[size_t(i)] + rel.chart) + ".xml\"/>";
                    continue;
                }
                if (rel.media < 0 || rel.media >= sheet.importedDrawing.media.size()) continue;
                const QString name = sheet.importedDrawing.media[rel.media].name;
                const QString extension = name.mid(name.lastIndexOf(QLatin1Char('.')) + 1).toLower();
                drawingRels += "<Relationship Id=\"" + rel.id.toUtf8() + "\" Type=\"" + kRelNs + "/image\" Target=\"../media/image" + num(fileOfMedia[rel.media]) + "." + extension.toUtf8() + "\"/>";
            }
        }
        if (sheetHasDrawing) {
            drawingRels += "</Relationships>";
            const int drawing = drawingOf[size_t(i)];
            zip.add(QStringLiteral("xl/drawings/drawing%1.xml").arg(drawing), newDrawingXml(anchors), true);
            zip.add(QStringLiteral("xl/drawings/_rels/drawing%1.xml.rels").arg(drawing), drawingRels, true);
            sheetRels += "<Relationship Id=\"rId1\" Type=\"" + QByteArray(kRelNs) + "/drawing\" Target=\"../drawings/drawing" + num(drawing) + ".xml\"/>";
        }
        if (!sheet.importedNotes.isEmpty() || !sheet.importedControls.isEmpty()) {
            // the notes of an OpenDocument sheet: the comments (the text and author of each) and the drawing that has a shape for each (where it is, and whether it is shown); and its form controls, in the same drawing
            std::vector<NoteOp> ops;
            for (const ImportedNote &n : std::as_const(sheet.importedNotes)) {
                NoteOp op;
                op.row = n.row;
                op.col = n.col;
                op.author = n.author;
                op.text = n.text;
                op.keepOdf = keepOdfNotes;
                if (keepOdfNotes) op.date = n.date;   // (an .xlsx has no date for a note: only a copy made to be saved on as .ods carries it)
                op.shown = n.shown;
                op.box = n.box;
                if (threadOps && !keepOdfNotes) {
                    // (a conversation an OpenDocument note stands for: the note holds its words here, and the save puts the conversation, with the older note that stands for it, in its place)
                    ThreadList list = threadOfImportedNote(n);
                    if (!list.empty()) {
                        NoteOp put = op;
                        put.author = legacyThreadAuthor(list);
                        put.text = legacyThreadText(list);
                        put.thread = std::make_shared<const ThreadList>(std::move(list));
                        threadOps->emplace_back(i, std::move(put));
                    }
                }
                ops.push_back(std::move(op));
            }
            QByteArray vml;
            if (!ops.empty()) {
                zip.add(QStringLiteral("xl/comments%1.xml").arg(i + 1), newCommentsPart(ops), true);
                vml = newNotesDrawing(ops);
                sheetRels += "<Relationship Id=\"rId2\" Type=\"" + QByteArray(kRelNs) + "/comments\" Target=\"../comments" + num(i + 1) + ".xml\"/>";
            }
            if (!sheet.importedControls.isEmpty()) vml = controlsDrawingFor(vml, sheet.importedControls);
            zip.add(QStringLiteral("xl/drawings/vmlDrawing%1.vml").arg(i + 1), vml, true);
            sheetRels += "<Relationship Id=\"rId3\" Type=\"" + QByteArray(kRelNs) + "/vmlDrawing\" Target=\"../drawings/vmlDrawing" + num(i + 1) + ".vml\"/>";
        }
        sheetRels += linkRelsXml(sheet.links);
        // (the print area and the rows and columns printed again are names of the workbook)
        {
            auto has = [&](const char *name) {
                for (const DefinedName &n : info.definedNames)
                    if (n.localSheet == i && n.name.compare(QLatin1String(name), Qt::CaseInsensitive) == 0) return true;
                return false;
            };
            if (sheet.page.hasPrintArea() && !has("_xlnm.Print_Area")) pageNames.append(DefinedName{QStringLiteral("_xlnm.Print_Area"), printAreaText(sheet.page, info.sheets[i].name), i});
            if ((sheet.page.titles.hasRows || sheet.page.titles.hasCols) && !has("_xlnm.Print_Titles"))
                pageNames.append(DefinedName{QStringLiteral("_xlnm.Print_Titles"), printTitlesText(sheet.page, info.sheets[i].name), i});
            // (the hidden name that says where the filter's buttons are: the other programs find the filter by it)
            if (sheet.autoFilter.valid() && !has("_xlnm._FilterDatabase")) {
                const CellRange &r = sheet.autoFilter.ref;
                QString quoted = info.sheets[i].name;
                quoted.replace(QLatin1Char('\''), QStringLiteral("''"));
                DefinedName filterName{QStringLiteral("_xlnm._FilterDatabase"), QLatin1Char('\'') + quoted + QStringLiteral("'!$") + columnName(r.col1) + QLatin1Char('$') + QString::number(r.row1 + 1)
                                                                                    + QStringLiteral(":$") + columnName(r.col2) + QLatin1Char('$') + QString::number(r.row2 + 1), i};
                filterName.hidden = true;
                pageNames.append(filterName);
            }
        }
        if (!sheetRels.isEmpty())
            zip.add(QStringLiteral("xl/%1/_rels/sheet%2.xml.rels").arg(isChartSheet(i) ? QStringLiteral("chartsheets") : QStringLiteral("worksheets")).arg(i + 1),
                    QByteArray(kXmlHead) + "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">" + sheetRels + "</Relationships>", true);
    }
    if (namesLate) {
        WorkbookInfo named = info;
        named.definedNames += pageNames;
        zip.add(QStringLiteral("xl/workbook.xml"), workbookPart(named, links, project || storages), true);
    }
    zip.add(QStringLiteral("xl/sharedStrings.xml"), sharedStringsPart(book.sharedStrings(), qsizetype(book.sharedStringsInFile()), references), true);
    if (notesLeft > 0 && notes) notes->append(noteBookLimitMessage(notesLeft));
    if (controlsLeft > 0 && notes)
        notes->append(QCoreApplication::translate("jp::office::sheet::Save", "Some form controls were left out, because the workbook has more of them than this program keeps."));
    *out = zip.finish();
    return true;
}


// The `scenarios` element for a sheet's scenarios (empty for none).
QByteArray scenariosXml(const ScenarioList &list)
{
    QByteArray generated;
    if (!list.list.isEmpty()) {
        auto text = [](const QString &s) { return xmlscan::escapeAttribute(s); };
        generated = "<scenarios";
        if (list.current > 0) generated += " current=\"" + QByteArray::number(list.current) + "\"";
        if (list.show > 0) generated += " show=\"" + QByteArray::number(list.show) + "\"";
        if (!list.sqref.isEmpty()) generated += " sqref=\"" + text(list.sqref) + "\"";
        generated += ">";
        int written = 0;
        for (const Scenario &s : list.list) {
            if (++written > ScenarioList::kMaxScenarios) break;
            generated += "<scenario name=\"" + text(s.name) + "\"";
            if (s.locked) generated += " locked=\"1\"";
            if (s.hidden) generated += " hidden=\"1\"";
            generated += " count=\"" + QByteArray::number(int(s.cells.size())) + "\"";
            if (!s.user.isEmpty()) generated += " user=\"" + text(s.user) + "\"";
            if (!s.comment.isEmpty()) generated += " comment=\"" + text(s.comment) + "\"";
            generated += ">";
            for (const ScenarioCell &c : s.cells) {
                generated += "<inputCells r=\"" + text(c.ref) + "\"";
                if (c.deleted) generated += " deleted=\"1\"";
                if (c.undone) generated += " undone=\"1\"";
                generated += " val=\"" + text(c.value) + "\"";
                if (c.numFmtId >= 0) generated += " numFmtId=\"" + QByteArray::number(c.numFmtId) + "\"";
                generated += "/>";
            }
            generated += "</scenario>";
        }
        generated += "</scenarios>";
    }
    return generated;
}

QByteArray richRunsXml(const QString &text, const RichRuns &runs, const QVector<FontSpec> &fonts) { return richRuns(text, runs, fonts); }
QByteArray colorXml(const char *name, const ColorSpec &c) { return colorElement(name, c); }
QByteArray fontXml(const FontSpec &f) { return fontElement(f); }
QByteArray fillXml(const FillSpec &f) { return fillElement(f); }
QByteArray borderXml(const BorderSpec &b) { return borderElement(b); }
QByteArray xfXml(const CellFormat &f, int xfId, bool cellFormat) { return xfElement(f, xfId, cellFormat); }

} // namespace jp::office::sheet
