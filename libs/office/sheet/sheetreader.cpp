#include "core/approvedfile.h"
#include "office/freeid.h"
#include "sheet/proofingext.h"
#include "sheet/htmlbook.h"
#include "wml/wmlhtmlread.h"
#include "sheet/sheetreader.h"
#include "office/packageprops.h"
#include "sheet/foreignbook.h"
#include "sheet/odspivot.h"

#include "office/macroparts.h"
#include "ole/embedobj.h"
#include "sheet/fonttext.h"
#include "sheet/rowfast.h"
#include "sheet/tablestyle.h"
#include "sheet/xmlscan.h"
#include "sheet/customviews.h"
#include "sheet/builtinstyles.h"

#include "calc/numfmt.h"
#include "sheet/rowskip.h"

#include "office/theme.h"
#include "office/themelib.h"
#include "office/xml.h"
#include "io/zipindex.h"
#include "office/xmlstream.h"
#include "io/cfb.h"
#include "sheet/chartops.h"
#include "sheet/csv.h"
#include "sheet/ods.h"
#include "sheet/xls.h"
#include "sheet/xlscrypt.h"
#include "office/odfcrypt.h"
#include "sheet/sheetcrypt.h"
#include "sheet/xlsxbase.h"
#include "sheet/pagesetup.h"
#include "sheet/sparkline.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QRegularExpression>
#include <QFileInfo>
#include <QSet>
#include <set>
#include <QXmlStreamReader>
#include <QVarLengthArray>
#include <algorithm>
#include <cstring>
#include <cmath>

namespace jp::office::sheet {

namespace {

constexpr qint64 kProgressEvery = 4096;
constexpr qint64 kReportEveryBytes = 65536;


// The text a file writes a character in the form _xHHHH_ as it stands for ("_x000D_" is a carriage return); an underscore before an "x" is written
// _x005F_, so that what comes after it is not read again.
void decodeEscapes(QString *s) { xmlscan::decodeEscapes(s); }

// A stream of XML tokens from a device, through the guard that keeps an element from crowding the parser with attributes; and what to say when the
// reader stops for a reason that isn't in the XML.
struct XmlSource {
    QIODevice *raw;
    XmlGuardDevice guard;
    RowFeed feed;   // (between the guard and the parser of a sheet whose rows are scanned; the others are read from the guard)
    QXmlStreamReader reader;
    // The most bytes of XML in one piece is four to a character of a string at the most (and at least what no tag or declaration comes to).
    XmlSource(QIODevice *in, const Limits &limits, bool scanRows = false) : raw(in), guard(in, std::max<qint64>(4 * limits.stringChars, 65536)), feed(&guard), reader(scanRows ? static_cast<QIODevice *>(&feed) : &guard) {}

    // Why the reading stopped short, in words; empty if it didn't.
    QString problem() const
    {
        if (guard.crowded()) return QCoreApplication::translate("Sheet", "Part of the file has more settings on one item than any real file has, so it can't be read.");
        if (guard.tooLong()) return QCoreApplication::translate("Sheet", "Part of the file is longer than any real file's, so it can't be read.");
        if (guard.notUtf8()) return QCoreApplication::translate("Sheet", "The file is not written in a form this program can read.");
        if (guard.doctype()) return QCoreApplication::translate("Sheet", "The file begins with instructions that this program does not allow, so it can't be read.");
        if (guard.malformed()) return QCoreApplication::translate("Sheet", "The file is damaged: it is not written as a spreadsheet file should be.");
        if (guard.sourceFailed()) {
            if (const auto *entry = dynamic_cast<const jp::ZipEntryDevice *>(raw)) {
                if (entry->failure() == jp::ZipFailure::TooLarge) return QCoreApplication::translate("Sheet", "The part is larger than any real file's part, so it is not read.");
                if (entry->failure() == jp::ZipFailure::OverBudget) return QCoreApplication::translate("Sheet", "The file's parts, read together, come to more than this program reads.");
            }
            return QCoreApplication::translate("Sheet", "The part is damaged: its data or its checksum is wrong.");
        }
        if (reader.hasError()) return QCoreApplication::translate("Sheet", "The file is damaged.");
        return {};
    }
};

bool isElement(const QXmlStreamReader &r, const char *name) { return r.name() == QLatin1String(name); }

QStringView attribute(const QXmlStreamReader &r, const char *name, bool *present = nullptr)
{
    const QXmlStreamAttributes attributes = r.attributes();
    for (const QXmlStreamAttribute &a : attributes)
        if (a.namespaceUri().isEmpty() && a.name() == QLatin1String(name)) {
            if (present) *present = true;
            return a.value();
        }
    if (present) *present = false;
    return {};
}

// The attributes of an element, as the parser gives them and as the scanner of rows does (a handler that reads either asks by name).
struct XmlAttributes {
    const QXmlStreamReader &r;
    QStringView operator()(const char *name, bool *present = nullptr) const { return attribute(r, name, present); }
};

// The settings of a `sheetProtection` element. In the file an item set is one that is not allowed; all but the two selections are set unless the file says otherwise.
void readProtection(const QXmlStreamReader &r, SheetProtection *out)
{
    auto set = [&](const char *name, bool otherwise) {
        bool present = false;
        const QStringView v = attribute(r, name, &present);
        return present ? parseBool(v.toString()) : otherwise;
    };
    SheetProtection p;
    p.enabled = set("sheet", false);
    p.objects = set("objects", false);
    p.scenarios = set("scenarios", false);
    p.allowFormatCells = !set("formatCells", true);
    p.allowFormatColumns = !set("formatColumns", true);
    p.allowFormatRows = !set("formatRows", true);
    p.allowInsertColumns = !set("insertColumns", true);
    p.allowInsertRows = !set("insertRows", true);
    p.allowInsertLinks = !set("insertHyperlinks", true);
    p.allowDeleteColumns = !set("deleteColumns", true);
    p.allowDeleteRows = !set("deleteRows", true);
    p.allowSelectLocked = !set("selectLockedCells", false);
    p.allowSort = !set("sort", true);
    p.allowFilter = !set("autoFilter", true);
    p.allowPivot = !set("pivotTables", true);
    p.allowSelectUnlocked = !set("selectUnlockedCells", false);
    p.password.legacy = attribute(r, "password").toString().left(16);
    p.password.algorithm = attribute(r, "algorithmName").toString().left(32);
    p.password.hash = attribute(r, "hashValue").toString().left(1024);
    p.password.salt = attribute(r, "saltValue").toString().left(1024);
    bool ok = false;
    const qint64 spin = attribute(r, "spinCount").toString().toLongLong(&ok);
    p.password.spin = ok ? spin : 0;
    *out = p;
}

// A `hyperlink` element: the cells, the place in the workbook or the id of the relationship that names the address outside it, the shown text, and the screen tip. A link past the limits
// (more than kMaxLinks of them, too long a text, cells that are not a range) is left out.
void readLink(const QXmlStreamReader &r, QVector<LinkSpec> *links)
{
    if (links->size() >= kMaxLinks) return;
    LinkSpec link;
    if (!parseRangeRef(attribute(r, "ref"), &link.range)) return;
    link.location = attribute(r, "location").toString();
    link.display = attribute(r, "display").toString();
    link.tip = attribute(r, "tooltip").toString();
    for (const QXmlStreamAttribute &a : r.attributes())
        if (a.name() == QLatin1String("id") && !a.namespaceUri().isEmpty()) link.relId = a.value().toString();
    if (link.location.size() > kMaxLinkTarget || link.display.size() > kMaxLinkText || link.tip.size() > kMaxLinkText || link.relId.size() > 64) return;
    if (link.location.isEmpty() && link.relId.isEmpty()) return;
    links->push_back(std::move(link));
}

// The text of a number as a number, never through the C library's conversions and never by the locale.
bool toNumber(const QString &text, double *value)
{
    bool ok = false;
    const double v = QStringView(text).trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(v)) return false;
    *value = v;
    return true;
}

} // namespace

// ---- the shared strings

namespace {
bool flagOf(const QXmlStreamReader &r);
double boundedNumber(QStringView text, double low, double high, double fallback);
ColorSpec colorOf(const QXmlStreamReader &r);
} // namespace

bool readSharedStrings(QIODevice *in, const Limits &limits, SharedStrings *out, QString *error)
{
    *out = SharedStrings();
    XmlSource src(in, limits);
    QXmlStreamReader &r = src.reader;
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    int depth = 0, phonetic = 0;
    bool inItem = false, inText = false, rootSeen = false;
    QString text;
    // The runs of a rich string, when they are asked for: where each begins, and the font its properties name (the same font once among the strings).
    const bool wantRuns = limits.richText;
    RichRuns runs;
    bool inRun = false, inProps = false, haveProps = false, anyOwnFont = false;
    quint32 runStart = 0;
    qint64 runCount = 0;
    FontSpec runFont;
    QHash<QByteArray, quint32> fontIds;
    auto internFont = [&](const FontSpec &f) {
        QByteArray key = f.name.toUtf8() + '|' + QByteArray::number(f.size) + '|' + char('0' + f.bold) + char('0' + f.italic) + char('0' + f.strike) + char('0' + int(f.underline)) + char('0' + f.vertAlign)
            + '|' + QByteArray::number(int(f.color.kind)) + ',' + QByteArray::number(f.color.rgb) + ',' + QByteArray::number(f.color.index) + ',' + QByteArray::number(f.color.tint);
        auto it = fontIds.constFind(key);
        if (it == fontIds.cend()) {
            out->richFonts.append(f);
            it = fontIds.insert(key, quint32(out->richFonts.size() - 1));
        }
        return it.value();
    };
    while (!r.atEnd()) {
        switch (r.readNext()) {
        case QXmlStreamReader::DTD:
            return fail(QCoreApplication::translate("Sheet", "The file begins with instructions that this program does not allow, so it can't be read."));
        case QXmlStreamReader::StartElement:
            if (++depth > kMaxXmlDepth) return fail(QCoreApplication::translate("Sheet", "The file has items inside items more deeply than any real file has."));
            if (depth == 1) {
                if (!isElement(r, "sst")) return fail(QCoreApplication::translate("Sheet", "The part is not a list of shared strings."));
                rootSeen = true;
            } else if (depth == 2 && isElement(r, "si")) {
                if (out->strings.size() >= limits.sharedStrings) return fail(QCoreApplication::translate("Sheet", "The file has more shared strings than any real file has."));
                inItem = true;
                text.clear();
                runs.clear();
                anyOwnFont = false;
            } else if (inItem && !phonetic) {
                // The text of a string is its <t> and the <t> of its runs; the phonetic runs (rPh) are not text.
                if (isElement(r, "rPh") || isElement(r, "phoneticPr")) phonetic = depth;
                else if (isElement(r, "t") && (depth == 3 || depth == 4)) inText = true;
                else if (wantRuns && depth == 3 && isElement(r, "r")) {
                    inRun = true;
                    haveProps = false;
                    runFont = FontSpec();
                    runStart = quint32(text.size());
                } else if (wantRuns && inRun && depth == 4 && isElement(r, "rPr")) {
                    inProps = true;
                    haveProps = true;
                } else if (wantRuns && inProps && depth == 5) {
                    if (isElement(r, "b")) runFont.bold = flagOf(r);
                    else if (isElement(r, "i")) runFont.italic = flagOf(r);
                    else if (isElement(r, "strike")) runFont.strike = flagOf(r);
                    else if (isElement(r, "sz")) runFont.size = boundedNumber(attribute(r, "val"), 1, 409.5, 11);
                    else if (isElement(r, "rFont")) runFont.name = attribute(r, "val").left(kMaxFontNameChars).toString();
                    else if (isElement(r, "color")) runFont.color = colorOf(r);
                    else if (isElement(r, "u")) {
                        const QStringView v = attribute(r, "val");
                        runFont.underline = v == QLatin1String("none") ? Underline::None : v == QLatin1String("double") ? Underline::Double
                                            : v == QLatin1String("singleAccounting") ? Underline::SingleAccounting : v == QLatin1String("doubleAccounting") ? Underline::DoubleAccounting : Underline::Single;
                    } else if (isElement(r, "vertAlign")) {
                        const QStringView v = attribute(r, "val");
                        runFont.vertAlign = v == QLatin1String("superscript") ? 1 : v == QLatin1String("subscript") ? 2 : 0;
                    }
                }
            }
            break;
        case QXmlStreamReader::EndElement:
            if (phonetic == depth) phonetic = 0;
            if (inText && isElement(r, "t")) inText = false;
            if (wantRuns && inProps && depth == 4) inProps = false;
            if (wantRuns && inRun && depth == 3 && !phonetic) {
                inRun = false;
                if (haveProps) anyOwnFont = true;
                if (runCount < limits.richRuns) {
                    RichRun run;
                    run.start = runStart;
                    run.font = haveProps ? internFont(runFont) : RichRun::kCellFont;
                    runs.append(run);
                    ++runCount;
                }
            }
            if (depth == 2 && inItem) {
                inItem = false;
                // (the runs were counted in the text as written; where it has escapes, they are counted again in the text they stand for)
                if (wantRuns && !runs.isEmpty() && text.contains(QLatin1String("_x"))) {
                    for (RichRun &run : runs) {
                        QString before = text.left(int(run.start));
                        decodeEscapes(&before);
                        run.start = quint32(before.size());
                    }
                }
                decodeEscapes(&text);
                out->chars += text.size();
                if (out->chars > limits.sharedStringChars) return fail(QCoreApplication::translate("Sheet", "The shared strings have more characters than any real file has."));
                if (wantRuns && anyOwnFont && !runs.isEmpty()) out->rich.insert(qint32(out->strings.size()), runs);
                out->strings.append(text);
                text.clear();
            }
            --depth;
            break;
        case QXmlStreamReader::Characters:
            if (inText && !phonetic) {
                text += r.text();
                if (text.size() > limits.stringChars) return fail(QCoreApplication::translate("Sheet", "A string is longer than any real file has."));
            }
            break;
        default:
            break;
        }
    }
    const QString why = src.problem();
    if (!why.isEmpty()) return fail(why);
    if (!rootSeen) return fail(QCoreApplication::translate("Sheet", "The part is not a list of shared strings."));
    return true;
}

// ---- the styles part

namespace {

// An element that holds a yes or no in its `val` (`<b/>` is yes).
bool flagOf(const QXmlStreamReader &r)
{
    bool present = false;
    const QStringView v = attribute(r, "val", &present);
    return !present || parseBool(v.toString(), true);
}

// A size in the file's units: a number that is finite, brought into [low, high]; the fallback for text that is no number.
double boundedNumber(QStringView text, double low, double high, double fallback)
{
    bool ok = false;
    const double v = text.trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(v)) return fallback;
    return std::min(high, std::max(low, v));
}

// The zoom a sheet is left at, in percent: the most the program zooms to either way.
double boundedZoom(QStringView text) { return boundedNumber(text, 10, 400, 100); }

ColorSpec colorOf(const QXmlStreamReader &r)
{
    ColorSpec c;
    const QXmlStreamAttributes attributes = r.attributes();
    for (const QXmlStreamAttribute &a : attributes) {
        if (!a.namespaceUri().isEmpty()) continue;
        const QStringView name = a.name();
        bool ok = false;
        if (name == QLatin1String("rgb")) {
            const quint32 v = a.value().trimmed().toUInt(&ok, 16);
            if (ok) {
                c.kind = ColorSpec::Kind::Rgb;
                c.rgb = v & 0xFFFFFF;
            }
        } else if (name == QLatin1String("theme")) {
            const int v = a.value().toInt(&ok);
            if (ok && v >= 0) {
                c.kind = ColorSpec::Kind::Theme;
                c.index = v;
            }
        } else if (name == QLatin1String("indexed")) {
            const int v = a.value().toInt(&ok);
            if (ok && v >= 0) {
                c.kind = ColorSpec::Kind::Indexed;
                c.index = v;
            }
        } else if (name == QLatin1String("auto")) {
            if (parseBool(a.value().toString())) c.kind = ColorSpec::Kind::Auto;
        } else if (name == QLatin1String("tint")) {
            c.tint = boundedNumber(a.value(), -1, 1, 0);
        }
    }
    if (c.kind != ColorSpec::Kind::Theme) c.tint = 0;
    return c;
}

BorderStyle borderStyleOf(QStringView name)
{
    static const struct {
        const char *name;
        BorderStyle style;
    } names[] = {{"thin", BorderStyle::Thin}, {"medium", BorderStyle::Medium}, {"dashed", BorderStyle::Dashed}, {"dotted", BorderStyle::Dotted}, {"thick", BorderStyle::Thick},
                 {"double", BorderStyle::Double}, {"hair", BorderStyle::Hair}, {"mediumDashed", BorderStyle::MediumDashed}, {"dashDot", BorderStyle::DashDot},
                 {"mediumDashDot", BorderStyle::MediumDashDot}, {"dashDotDot", BorderStyle::DashDotDot}, {"mediumDashDotDot", BorderStyle::MediumDashDotDot},
                 {"slantDashDot", BorderStyle::SlantDashDot}};
    for (const auto &n : names)
        if (name == QLatin1String(n.name)) return n.style;
    return BorderStyle::None;
}

PatternKind patternOf(QStringView name)
{
    static const struct {
        const char *name;
        PatternKind pattern;
    } names[] = {{"solid", PatternKind::Solid}, {"mediumGray", PatternKind::MediumGray}, {"darkGray", PatternKind::DarkGray}, {"lightGray", PatternKind::LightGray},
                 {"darkHorizontal", PatternKind::DarkHorizontal}, {"darkVertical", PatternKind::DarkVertical}, {"darkDown", PatternKind::DarkDown}, {"darkUp", PatternKind::DarkUp},
                 {"darkGrid", PatternKind::DarkGrid}, {"darkTrellis", PatternKind::DarkTrellis}, {"lightHorizontal", PatternKind::LightHorizontal},
                 {"lightVertical", PatternKind::LightVertical}, {"lightDown", PatternKind::LightDown}, {"lightUp", PatternKind::LightUp}, {"lightGrid", PatternKind::LightGrid},
                 {"lightTrellis", PatternKind::LightTrellis}, {"gray125", PatternKind::Gray125}, {"gray0625", PatternKind::Gray0625}};
    for (const auto &n : names)
        if (name == QLatin1String(n.name)) return n.pattern;
    return PatternKind::None;
}

HAlign hAlignOf(QStringView name)
{
    static const struct {
        const char *name;
        HAlign align;
    } names[] = {{"left", HAlign::Left}, {"center", HAlign::Center}, {"right", HAlign::Right}, {"fill", HAlign::Fill}, {"justify", HAlign::Justify},
                 {"centerContinuous", HAlign::CenterContinuous}, {"distributed", HAlign::Distributed}};
    for (const auto &n : names)
        if (name == QLatin1String(n.name)) return n.align;
    return HAlign::General;
}

VAlign vAlignOf(QStringView name)
{
    if (name == QLatin1String("top")) return VAlign::Top;
    if (name == QLatin1String("center")) return VAlign::Center;
    if (name == QLatin1String("justify")) return VAlign::Justify;
    if (name == QLatin1String("distributed")) return VAlign::Distributed;
    return VAlign::Bottom;
}

} // namespace

bool readStyles(QIODevice *in, const Limits &limits, Styles *out, QString *error)
{
    *out = Styles();
    XmlSource src(in, limits);
    QXmlStreamReader &r = src.reader;
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    enum class Where { Other, NumFmts, CellXfs, StyleXfs, CellStyles, Fonts, Fills, Borders, Colors, Dxfs, TableStyles };
    enum class DxfPart { None, Font, Fill, Border } dxfPart = DxfPart::None;
    BorderSide *dxfSide = nullptr;
    Where where = Where::Other;
    int depth = 0;
    qint64 numFmtElements = 0;
    bool rootSeen = false;
    // the font, fill, or border being read (their elements have children), and which side of the border and which stop of a gradient
    bool inGradient = false, gradientColorTaken = false, inIndexed = false;
    BorderSide *side = nullptr;
    while (!r.atEnd()) {
        switch (r.readNext()) {
        case QXmlStreamReader::DTD:
            return fail(QCoreApplication::translate("Sheet", "The file begins with instructions that this program does not allow, so it can't be read."));
        case QXmlStreamReader::StartElement:
            if (++depth > kMaxXmlDepth) return fail(QCoreApplication::translate("Sheet", "The file has items inside items more deeply than any real file has."));
            if (depth == 1) {
                if (!isElement(r, "styleSheet")) return fail(QCoreApplication::translate("Sheet", "The part is not a list of styles."));
                rootSeen = true;
            } else if (depth == 2) {
                where = isElement(r, "numFmts")   ? Where::NumFmts
                        : isElement(r, "cellXfs") ? Where::CellXfs
                        : isElement(r, "cellStyleXfs") ? Where::StyleXfs
                        : isElement(r, "cellStyles") ? Where::CellStyles
                        : isElement(r, "fonts")   ? Where::Fonts
                        : isElement(r, "fills")   ? Where::Fills
                        : isElement(r, "borders") ? Where::Borders
                        : isElement(r, "colors")  ? Where::Colors
                        : isElement(r, "dxfs")    ? Where::Dxfs
                        : isElement(r, "tableStyles") ? Where::TableStyles
                                                  : Where::Other;
            } else if (depth == 3 && where == Where::NumFmts && isElement(r, "numFmt")) {
                if (++numFmtElements > limits.numFmts) return fail(QCoreApplication::translate("Sheet", "The file has more number formats than any real file has."));
                bool ok = false;
                const int id = attribute(r, "numFmtId").toInt(&ok);
                const QString code = attribute(r, "formatCode").toString();
                out->chars += code.size();
                if (out->chars > limits.numFmtChars) return fail(QCoreApplication::translate("Sheet", "The number formats have more characters than any real file has."));
                if (ok) out->numFmts.insert(id, code);
            } else if (depth == 3 && (where == Where::CellXfs || where == Where::StyleXfs) && isElement(r, "xf")) {
                if (where == Where::CellXfs && out->cellXfs.size() >= limits.cellXfs) return fail(QCoreApplication::translate("Sheet", "The file has more cell formats than any real file has."));
                if (where == Where::StyleXfs && out->styleXfs.size() >= 100000) return fail(QCoreApplication::translate("Sheet", "The file has more cell styles than any real file has."));
                bool ok = false;
                CellFormat f;
                const int id = attribute(r, "numFmtId").toInt(&ok);
                f.numFmtId = ok ? id : 0;
                f.font = attribute(r, "fontId").toUInt(&ok);
                if (!ok) f.font = 0;
                f.fill = attribute(r, "fillId").toUInt(&ok);
                if (!ok) f.fill = 0;
                f.border = attribute(r, "borderId").toUInt(&ok);
                if (!ok) f.border = 0;
                f.xfId = attribute(r, "xfId").toUInt(&ok);
                if (!ok) f.xfId = 0;
                f.quotePrefix = parseBool(attribute(r, "quotePrefix").toString());
                if (where == Where::StyleXfs) {
                    // (a style says which parts it gives by an apply attribute that is "0" for each it does not)
                    const std::pair<const char *, quint8> parts[] = {{"applyNumberFormat", CellFormat::kApplyNumberFormat}, {"applyFont", CellFormat::kApplyFont}, {"applyFill", CellFormat::kApplyFill},
                                                                     {"applyBorder", CellFormat::kApplyBorder}, {"applyAlignment", CellFormat::kApplyAlignment}, {"applyProtection", CellFormat::kApplyProtection}};
                    for (const auto &part : parts) {
                        const QString v = attribute(r, part.first).toString().trimmed();
                        if (!v.isEmpty() && !parseBool(v)) f.applies &= quint8(~part.second);
                    }
                }
                if (where == Where::CellXfs) {
                    out->cellXfs.append(f.numFmtId);
                    out->formats.append(f);
                } else {
                    out->styleXfs.append(f);
                }
            } else if (depth == 4 && (where == Where::CellXfs || where == Where::StyleXfs) && isElement(r, "alignment") && !(where == Where::CellXfs ? out->formats.isEmpty() : out->styleXfs.isEmpty())) {
                CellFormat &f = where == Where::CellXfs ? out->formats.last() : out->styleXfs.last();
                f.horizontal = hAlignOf(attribute(r, "horizontal"));
                f.vertical = vAlignOf(attribute(r, "vertical"));
                f.wrap = parseBool(attribute(r, "wrapText").toString());
                f.shrink = parseBool(attribute(r, "shrinkToFit").toString());
                f.indent = quint8(std::lround(boundedNumber(attribute(r, "indent"), 0, 255, 0)));
                const double turn = boundedNumber(attribute(r, "textRotation"), 0, 255, 0);
                f.rotation = quint8(turn == 255 ? 255 : turn <= 180 ? std::lround(turn) : 0);
                f.readingOrder = quint8(std::lround(boundedNumber(attribute(r, "readingOrder"), 0, 2, 0)));
            } else if (depth == 4 && (where == Where::CellXfs || where == Where::StyleXfs) && isElement(r, "protection") && !(where == Where::CellXfs ? out->formats.isEmpty() : out->styleXfs.isEmpty())) {
                CellFormat &f = where == Where::CellXfs ? out->formats.last() : out->styleXfs.last();
                const QStringView locked = attribute(r, "locked");
                f.locked = locked.isEmpty() ? true : parseBool(locked.toString());
                f.formulaHidden = parseBool(attribute(r, "hidden").toString());
            } else if (depth == 6 && (where == Where::CellXfs || where == Where::StyleXfs) && isElement(r, "proofing") && r.namespaceUri() == QLatin1String(proofingExtensionNamespace())
                       && !(where == Where::CellXfs ? out->formats.isEmpty() : out->styleXfs.isEmpty())) {
                // (this program's extension of a cell format: the language of the text and "do not check spelling")
                CellFormat &f = where == Where::CellXfs ? out->formats.last() : out->styleXfs.last();
                f.language = attribute(r, "lang").left(35).toString();
                f.noProof = parseBool(attribute(r, "noProof").toString());
            } else if (depth == 3 && where == Where::CellStyles && isElement(r, "cellStyle")) {
                if (out->cellStyles.size() < 100000) {
                    CellStyleName n;
                    n.name = attribute(r, "name").left(255).toString();
                    bool ok = false;
                    const int builtin = attribute(r, "builtinId").toInt(&ok);
                    n.builtin = ok ? builtin : -1;
                    n.xfId = attribute(r, "xfId").toUInt(&ok);
                    if (!ok) n.xfId = 0;
                    n.hidden = parseBool(attribute(r, "hidden").toString());
                    n.level = quint8(std::lround(boundedNumber(attribute(r, "iLevel"), 0, 6, 0)));
                    out->cellStyles.append(n);
                }
            } else if (depth == 3 && where == Where::Fonts && isElement(r, "font")) {
                if (out->fonts.size() >= limits.fonts) return fail(QCoreApplication::translate("Sheet", "The file has more fonts than any real file has."));
                out->fonts.append(FontSpec());
            } else if (depth == 4 && where == Where::Fonts && !out->fonts.isEmpty()) {
                FontSpec &f = out->fonts.last();
                if (isElement(r, "b")) f.bold = flagOf(r);
                else if (isElement(r, "i")) f.italic = flagOf(r);
                else if (isElement(r, "strike")) f.strike = flagOf(r);
                else if (isElement(r, "sz")) f.size = boundedNumber(attribute(r, "val"), 1, 409.5, 11);
                else if (isElement(r, "name")) f.name = attribute(r, "val").left(kMaxFontNameChars).toString();
                else if (isElement(r, "family")) f.family = qint32(std::lround(boundedNumber(attribute(r, "val"), -1, 14, -1)));
                else if (isElement(r, "charset")) f.charset = qint32(std::lround(boundedNumber(attribute(r, "val"), -1, 255, -1)));
                else if (isElement(r, "scheme")) f.scheme = attribute(r, "val").left(16).toString();
                else if (isElement(r, "color")) f.color = colorOf(r);
                else if (isElement(r, "u")) {
                    const QStringView v = attribute(r, "val");
                    f.underline = v == QLatin1String("none") ? Underline::None : v == QLatin1String("double") ? Underline::Double
                                  : v == QLatin1String("singleAccounting") ? Underline::SingleAccounting : v == QLatin1String("doubleAccounting") ? Underline::DoubleAccounting : Underline::Single;
                } else if (isElement(r, "vertAlign")) {
                    const QStringView v = attribute(r, "val");
                    f.vertAlign = v == QLatin1String("superscript") ? 1 : v == QLatin1String("subscript") ? 2 : 0;
                }
            } else if (depth == 3 && where == Where::Fills && isElement(r, "fill")) {
                if (out->fills.size() >= limits.fills) return fail(QCoreApplication::translate("Sheet", "The file has more fills than any real file has."));
                out->fills.append(FillSpec());
                inGradient = false;
            } else if (depth == 4 && where == Where::Fills && !out->fills.isEmpty()) {
                FillSpec &f = out->fills.last();
                if (isElement(r, "patternFill")) f.pattern = patternOf(attribute(r, "patternType"));
                else if (isElement(r, "gradientFill")) {
                    f.pattern = PatternKind::Solid;
                    f.gradient = true;
                    inGradient = true;
                    gradientColorTaken = false;
                    f.path = attribute(r, "type") == QLatin1String("path");
                    f.degree = boundedNumber(attribute(r, "degree"), -36000, 36000, 0);
                    f.left = boundedNumber(attribute(r, "left"), 0, 1, 0);
                    f.right = boundedNumber(attribute(r, "right"), 0, 1, 0);
                    f.top = boundedNumber(attribute(r, "top"), 0, 1, 0);
                    f.bottom = boundedNumber(attribute(r, "bottom"), 0, 1, 0);
                }
            } else if (depth == 5 && where == Where::Fills && !out->fills.isEmpty() && !inGradient) {
                FillSpec &f = out->fills.last();
                if (isElement(r, "fgColor")) f.fg = colorOf(r);
                else if (isElement(r, "bgColor")) f.bg = colorOf(r);
            } else if (depth == 5 && where == Where::Fills && !out->fills.isEmpty() && inGradient && isElement(r, "stop")) {
                FillSpec &f = out->fills.last();
                if (f.stops.size() < kMaxGradientStops) {
                    GradientStop stop;
                    stop.position = boundedNumber(attribute(r, "position"), 0, 1, 0);
                    f.stops.append(stop);
                }
            } else if (depth == 6 && where == Where::Fills && !out->fills.isEmpty() && inGradient && isElement(r, "color")) {
                FillSpec &f = out->fills.last();
                if (!f.stops.isEmpty() && !f.stops.last().color.isSet()) f.stops.last().color = colorOf(r);
                if (!gradientColorTaken) {
                    f.fg = colorOf(r);
                    gradientColorTaken = true;
                }
                if (f.stops.size() >= 2) f.bg = f.stops.last().color;
            } else if (depth == 3 && where == Where::Borders && isElement(r, "border")) {
                if (out->borders.size() >= limits.borders) return fail(QCoreApplication::translate("Sheet", "The file has more borders than any real file has."));
                BorderSpec b;
                b.diagonalUp = parseBool(attribute(r, "diagonalUp").toString());
                b.diagonalDown = parseBool(attribute(r, "diagonalDown").toString());
                out->borders.append(b);
                side = nullptr;
            } else if (depth == 4 && where == Where::Borders && !out->borders.isEmpty()) {
                BorderSpec &b = out->borders.last();
                side = isElement(r, "left") || isElement(r, "start") ? &b.left : isElement(r, "right") || isElement(r, "end") ? &b.right : isElement(r, "top") ? &b.top
                       : isElement(r, "bottom") ? &b.bottom : isElement(r, "diagonal") ? &b.diagonal : nullptr;
                if (side) side->style = borderStyleOf(attribute(r, "style"));
            } else if (depth == 5 && where == Where::Borders && side && isElement(r, "color")) {
                side->color = colorOf(r);
            } else if (depth == 3 && where == Where::TableStyles && isElement(r, "tableStyle")) {
                if (out->tableStyles.size() < 1000) {
                    CustomTableStyle st;
                    st.name = attribute(r, "name").toString();
                    out->tableStyles.append(st);
                }
            } else if (depth == 4 && where == Where::TableStyles && !out->tableStyles.isEmpty() && isElement(r, "tableStyleElement")) {
                CustomTableStyle &st = out->tableStyles.last();
                static const struct { const char *name; TablePart part; } kinds[] = {
                    {"wholeTable", TablePart::WholeTable}, {"headerRow", TablePart::HeaderRow}, {"totalRow", TablePart::TotalRow}, {"firstColumn", TablePart::FirstColumn},
                    {"lastColumn", TablePart::LastColumn}, {"firstRowStripe", TablePart::FirstRowStripe}, {"secondRowStripe", TablePart::SecondRowStripe},
                    {"firstColumnStripe", TablePart::FirstColumnStripe}, {"secondColumnStripe", TablePart::SecondColumnStripe}, {"firstHeaderCell", TablePart::FirstHeaderCell},
                    {"lastHeaderCell", TablePart::LastHeaderCell}, {"firstTotalCell", TablePart::FirstTotalCell}, {"lastTotalCell", TablePart::LastTotalCell}};
                const QStringView type = attribute(r, "type");
                for (const auto &k : kinds)
                    if (type == QLatin1String(k.name) && st.parts.size() < 64) {
                        CustomTableStyle::Part part;
                        part.part = k.part;
                        bool good = false;
                        const int dxf = attribute(r, "dxfId").toInt(&good);
                        part.dxf = good ? dxf : -1;
                        part.size = std::clamp(attribute(r, "size").toInt(), 1, 9);
                        if (attribute(r, "size").isEmpty()) part.size = 1;
                        st.parts.append(part);
                    }
            } else if (depth == 3 && where == Where::Dxfs && isElement(r, "dxf")) {
                if (out->dxfs.size() < 100000) out->dxfs.append(DifferentialFormat());
                dxfPart = DxfPart::None;
                dxfSide = nullptr;
            } else if (where == Where::Dxfs && !out->dxfs.isEmpty() && depth >= 4) {
                DifferentialFormat &d = out->dxfs.last();
                if (depth == 4) {
                    dxfPart = isElement(r, "font") ? DxfPart::Font : isElement(r, "fill") ? DxfPart::Fill : isElement(r, "border") ? DxfPart::Border : DxfPart::None;
                    dxfSide = nullptr;
                    if (isElement(r, "numFmt")) {
                        const QString code = attribute(r, "formatCode").toString();
                        if (!code.isEmpty()) d.numberFormat = code;
                        else {
                            bool ok = false;
                            const int id = attribute(r, "numFmtId").toInt(&ok);
                            if (ok) d.numberFormat = out->numFmts.value(id, jp::calc::builtinFormatCode(id));
                        }
                    } else if (dxfPart == DxfPart::Border) {
                        d.hasBorder = true;
                        d.border.diagonalUp = parseBool(attribute(r, "diagonalUp").toString());
                        d.border.diagonalDown = parseBool(attribute(r, "diagonalDown").toString());
                    } else if (dxfPart == DxfPart::Fill) {
                        d.hasFill = true;
                    }
                } else if (dxfPart == DxfPart::Font && depth == 5) {
                    if (isElement(r, "b")) d.bold = flagOf(r);
                    else if (isElement(r, "i")) d.italic = flagOf(r);
                    else if (isElement(r, "strike")) d.strike = flagOf(r);
                    else if (isElement(r, "color")) d.fontColor = colorOf(r);
                    else if (isElement(r, "u")) {
                        const QStringView v = attribute(r, "val");
                        d.underline = v == QLatin1String("none") ? Underline::None : v == QLatin1String("double") ? Underline::Double
                                      : v == QLatin1String("singleAccounting") ? Underline::SingleAccounting : v == QLatin1String("doubleAccounting") ? Underline::DoubleAccounting : Underline::Single;
                    }
                } else if (dxfPart == DxfPart::Fill && depth == 5 && isElement(r, "patternFill")) {
                    d.fill.pattern = patternOf(attribute(r, "patternType"));
                    if (attribute(r, "patternType").isEmpty()) d.fill.pattern = PatternKind::Solid;   // (a differential fill with no type is a solid one)
                } else if (dxfPart == DxfPart::Fill && depth == 6) {
                    if (isElement(r, "fgColor")) d.fill.fg = colorOf(r);
                    else if (isElement(r, "bgColor")) d.fill.bg = colorOf(r);
                } else if (dxfPart == DxfPart::Border && depth == 5) {
                    BorderSpec &b = d.border;
                    dxfSide = isElement(r, "left") || isElement(r, "start") ? &b.left : isElement(r, "right") || isElement(r, "end") ? &b.right : isElement(r, "top") ? &b.top
                              : isElement(r, "bottom") ? &b.bottom : isElement(r, "diagonal") ? &b.diagonal : nullptr;
                    if (dxfSide) dxfSide->style = borderStyleOf(attribute(r, "style"));
                } else if (dxfPart == DxfPart::Border && depth == 6 && dxfSide && isElement(r, "color")) {
                    dxfSide->color = colorOf(r);
                }
            } else if (depth == 3 && where == Where::Colors) {
                inIndexed = isElement(r, "indexedColors");
            } else if (depth == 4 && where == Where::Colors && inIndexed && isElement(r, "rgbColor")) {
                if (out->indexed.size() < 256) {
                    bool ok = false;
                    const quint32 v = attribute(r, "rgb").trimmed().toUInt(&ok, 16);
                    out->indexed.append(ok ? (v & 0xFFFFFF) : 0);
                }
            }
            break;
        case QXmlStreamReader::EndElement:
            if (depth == 2) where = Where::Other;
            if (depth == 4 && where == Where::Fills) inGradient = false;
            if (depth == 4 && where == Where::Borders) side = nullptr;
            if (depth == 3) inIndexed = false;
            --depth;
            break;
        default:
            break;
        }
    }
    const QString why = src.problem();
    if (!why.isEmpty()) return fail(why);
    if (!rootSeen) return fail(QCoreApplication::translate("Sheet", "The part is not a list of styles."));
    return true;
}

// ---- the workbook part

QString visibleAreaRef(quint32 columns, quint32 rows)
{
    if (columns < 1 || rows < 1 || columns > kMostVisibleColumns || rows > kMostVisibleRows) return QString();
    return QStringLiteral("A1:") + columnName(columns - 1) + QString::number(rows);
}

bool readWorkbookPart(QIODevice *in, const Limits &limits, WorkbookInfo *out, QString *error)
{
    *out = WorkbookInfo();
    XmlSource src(in, limits);
    QXmlStreamReader &r = src.reader;
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    int depth = 0;
    bool inSheets = false, inNames = false, inName = false, rootSeen = false, inViews = false, viewSeen = false, customOpen = false;
    DefinedName name;
    qint64 nameChars = 0;
    bool inCustomViews = false;
    std::unique_ptr<CustomViewForeign> foreign;   // the part of the view being read that other programs wrote
    while (!r.atEnd()) {
        const QXmlStreamReader::TokenType token = r.readNext();
        if (foreign && foreign->feed(r)) {
            out->customViews.last().foreignExt = foreign->bytes();
            foreign.reset();
        }
        switch (token) {
        case QXmlStreamReader::DTD:
            return fail(QCoreApplication::translate("Sheet", "The file begins with instructions that this program does not allow, so it can't be read."));
        case QXmlStreamReader::StartElement:
            if (++depth > kMaxXmlDepth) return fail(QCoreApplication::translate("Sheet", "The file has items inside items more deeply than any real file has."));
            if (depth == 1) {
                if (!isElement(r, "workbook")) return fail(QCoreApplication::translate("Sheet", "The part is not a workbook."));
                rootSeen = true;
            } else if (depth == 2 && isElement(r, "workbookPr")) {
                out->dateSystem = parseBool(attribute(r, "date1904").toString()) ? DateSystem::Date1904 : DateSystem::Date1900;
                if (isCodeName(attribute(r, "codeName").toString())) out->codeName = attribute(r, "codeName").toString();
                const QStringView links = attribute(r, "updateLinks");
                out->updateLinks = links == QLatin1String("always") ? WorkbookInfo::UpdateLinks::Always : links == QLatin1String("never") ? WorkbookInfo::UpdateLinks::Never : WorkbookInfo::UpdateLinks::Ask;
            } else if (depth == 4 && isElement(r, "proofing") && r.namespaceUri() == QLatin1String(proofingExtensionNamespace())) {
                // (this program's extension of the workbook: the language the text of cells that state none is checked in)
                out->proofingLanguage = attribute(r, "lang").left(35).toString();
            } else if (depth == 2 && isElement(r, "oleSize")) {
                // (a short reference to cells from A1 inside the sizes a frame's cells may have: anything else is as if there were none, and nothing is made from its size)
                const QString ref = attribute(r, "ref").toString();
                CellRange area;
                if (ref.size() <= 32 && parseRangeRef(ref, &area) && area.row1 == 0 && area.col1 == 0 && area.col2 < kMostVisibleColumns && area.row2 < kMostVisibleRows) out->visibleArea = area;
            } else if (depth == 2 && isElement(r, "calcPr")) {
                const QStringView mode = attribute(r, "calcMode");
                out->calcMode = mode == QLatin1String("manual") ? CalcMode::Manual : mode == QLatin1String("autoNoTable") ? CalcMode::AutoNoTable : CalcMode::Auto;
                out->calcOnSave = attribute(r, "calcOnSave").isEmpty() || parseBool(attribute(r, "calcOnSave").toString());
                out->fullCalcOnLoad = parseBool(attribute(r, "fullCalcOnLoad").toString());
                out->precisionAsShown = attribute(r, "fullPrecision") == QLatin1String("0") || attribute(r, "fullPrecision") == QLatin1String("false");   // (only those two words: any other is the usual)
                out->calcUnfinished = !attribute(r, "calcCompleted").isEmpty() && !parseBool(attribute(r, "calcCompleted").toString());
                out->iterate = parseBool(attribute(r, "iterate").toString());
                bool okCount = false, okDelta = false;
                const int count = attribute(r, "iterateCount").toInt(&okCount);
                const double delta = attribute(r, "iterateDelta").toDouble(&okDelta);
                if (okCount) out->iterateCount = std::clamp(count, 1, 32767);
                if (okDelta && delta >= 0 && delta < 1e300) out->iterateDelta = delta;
            } else if (depth == 2 && isElement(r, "workbookProtection")) {
                WorkbookProtection &wp = out->protection;
                wp.lockStructure = parseBool(attribute(r, "lockStructure").toString());
                wp.lockWindows = parseBool(attribute(r, "lockWindows").toString());
                wp.password.legacy = attribute(r, "workbookPassword").toString().left(16);
                wp.password.algorithm = attribute(r, "workbookAlgorithmName").toString().left(32);
                wp.password.hash = attribute(r, "workbookHashValue").toString().left(1024);
                wp.password.salt = attribute(r, "workbookSaltValue").toString().left(1024);
                bool spinOk = false;
                const qint64 spin = attribute(r, "workbookSpinCount").toString().toLongLong(&spinOk);
                wp.password.spin = spinOk ? spin : 0;
            } else if (depth == 2 && isElement(r, "bookViews")) {
                inViews = true;
            } else if (depth == 3 && inViews && isElement(r, "workbookView") && !viewSeen) {
                viewSeen = true;
                bool ok = false;
                const int active = attribute(r, "activeTab").toInt(&ok);
                out->activeTab = ok && active >= 0 ? active : 0;
                const int first = attribute(r, "firstSheet").toInt(&ok);
                out->firstSheet = ok && first >= 0 ? first : 0;
            } else if (depth == 2 && isElement(r, "customWorkbookViews")) {
                inCustomViews = true;
            } else if (depth == 3 && inCustomViews && isElement(r, "customWorkbookView")) {
                if (out->customViews.size() < kMaxCustomViews) {
                    out->customViews.append(CustomView());
                    readCustomViewAttributes(r, &out->customViews.last());
                    customOpen = true;
                    foreign = std::make_unique<CustomViewForeign>();
                }
            } else if (depth == 6 && customOpen && r.namespaceUri() == QLatin1String(kCustomViewNs) && isElement(r, "view")) {
                readCustomViewState(r, &out->customViews.last());
            } else if (depth == 7 && customOpen && out->customViews.last().hasState && r.namespaceUri() == QLatin1String(kCustomViewNs) && isElement(r, "sheet")) {
                readCustomViewSheet(r, &out->customViews.last());
            } else if (depth == 2 && isElement(r, "definedNames")) {
                inNames = true;
            } else if (depth == 3 && inNames && isElement(r, "definedName")) {
                if (out->definedNames.size() >= limits.definedNames) return fail(QCoreApplication::translate("Sheet", "The workbook has more names than any real file has."));
                name = DefinedName();
                name.name = attribute(r, "name").toString();
                bool ok = false;
                const int local = attribute(r, "localSheetId").toInt(&ok);
                name.localSheet = ok ? local : -1;
                name.hidden = parseBool(attribute(r, "hidden").toString());
                name.comment = attribute(r, "comment").toString();
                nameChars += name.name.size() + name.comment.size();
                if (nameChars > limits.definedNameChars) return fail(QCoreApplication::translate("Sheet", "The names have more characters than any real file has."));
                inName = true;
            } else if (depth == 2 && isElement(r, "sheets")) {
                inSheets = true;
            } else if (depth == 3 && inSheets && isElement(r, "sheet")) {
                if (out->sheets.size() >= limits.sheets) return fail(QCoreApplication::translate("Sheet", "The workbook has more sheets than any real file has."));
                SheetEntry e;
                e.name = attribute(r, "name").toString();
                if (e.name.size() > kMaxSheetNameChars) return fail(QCoreApplication::translate("Sheet", "A sheet's name is longer than any real file has."));
                e.sheetId = int(attribute(r, "sheetId").toInt());
                const QStringView state = attribute(r, "state");
                e.state = state == QLatin1String("hidden") ? SheetState::Hidden : state == QLatin1String("veryHidden") ? SheetState::VeryHidden : SheetState::Visible;
                const QXmlStreamAttributes attributes = r.attributes();
                for (const QXmlStreamAttribute &a : attributes)
                    if (a.name() == QLatin1String("id") && !a.namespaceUri().isEmpty() && sameNamespace(a.namespaceUri().toString(), ns::R)) e.relId = a.value().toString();
                out->sheets.append(e);
            }
            break;
        case QXmlStreamReader::Characters:
            if (inName) {
                nameChars += r.text().size();
                if (nameChars > limits.definedNameChars) return fail(QCoreApplication::translate("Sheet", "The names have more characters than any real file has."));
                name.ref += r.text();
            }
            break;
        case QXmlStreamReader::EndElement:
            if (depth == 3 && inName) {
                out->definedNames.append(name);
                inName = false;
            }
            if (depth == 3) customOpen = false;
            if (depth == 2) {
                inSheets = false;
                inNames = false;
                inViews = false;
                inCustomViews = false;
            }
            --depth;
            break;
        default:
            break;
        }
    }
    const QString why = src.problem();
    if (!why.isEmpty()) return fail(why);
    if (!rootSeen) return fail(QCoreApplication::translate("Sheet", "The part is not a workbook."));
    return true;
}

// ---- a worksheet

namespace {

// What a worksheet reader holds while it reads: the sheet, and the cell in the making.
class SheetReader {
public:
    SheetReader(const ReadOptions &options, Sheet *sheet) : m_options(options), m_limits(options.limits), m_sheet(*sheet) {}
    bool read(QIODevice *in);

private:
    struct Master {
        qint32 text;
        quint32 row, col;
    };
    struct Pending {
        qint32 formula;
        quint32 row, col;
    };

    bool fail(const QString &why)
    {
        m_sheet.error = why;
        return false;
    }
    // Counts `n` more bytes the sheet takes; false, with the sheet's error saying so, once it takes more than the limit.
    bool take(qint64 n)
    {
        m_bytes += n;
        return m_bytes <= m_limits.sheetBytes || fail(QCoreApplication::translate("Sheet", "The sheet would take more memory to hold than any real file's does."));
    }
    // What things cost to hold, as measured (the practice workbooks' largest sheet, and sheets made to be the worst case, read by jcrunchtool: the bytes the
    // process held at its peak against what was counted), rounded up. A cell is 24 bytes in a block that grows by doubling; a string is a slot of 24 in a list
    // that grows by doubling, and a block of the allocator's (its own 24-byte header, the characters twice over and a terminator, and 8 for the allocator,
    // to a multiple of 16, 32 at the least); a shared formula waiting for its first cell is an entry in a table of them (a key, a list, and the list's block),
    // and each cell waiting in it 16 bytes.
    static constexpr qint64 kCellBytes = 32, kFormulaBytes = 24, kRangeBytes = 24, kMasterBytes = 48, kWaitingBytes = 128, kWaitingCellBytes = 16, kSlotBytes = 32;
    // a run of columns, a row kept as not the default, and a merged range (each rounded up from what the structure holds)
    static constexpr qint64 kColumnSpanBytes = 48, kRowSpecBytes = 48, kMergeBytes = 32;
    static constexpr qint64 kMaxFilterValues = 200000;
    static qint64 stringBytes(qint64 chars) { return kSlotBytes + std::max<qint64>(32, (24 + 2 * chars + 2 + 8 + 15) / 16 * 16); }
    template <class Attrs> bool startRow(const Attrs &attribute);
    bool startColumns(const QXmlStreamReader &r);
    void startView(const QXmlStreamReader &r);
    void startPane(const QXmlStreamReader &r);
    void startSelection(const QXmlStreamReader &r);
    void endView();
    bool startMerge(const QXmlStreamReader &r);
    Validation readRule(const QXmlStreamReader &r) const;
    // (rules past what a sheet keeps are left out: the sheet says so, so that a change to its rules is refused rather than written without them)
    void notePastLimit() { if (!m_sheet.notKept.contains(QLatin1String("validationRulesPastLimit"))) m_sheet.notKept.append(QLatin1String("validationRulesPastLimit")); }
    CondRule readCondRule(const QXmlStreamReader &r) const;
    bool startCell(const QXmlStreamReader &r);
    bool startCell(QStringView at, bool present, QStringView style, QStringView type);
    template <class Attrs> bool startFormula(const Attrs &attribute);
    enum class Scan { Back, Failed };
    Scan scanRows(XmlSource &src, qint64 *nextReport);
    bool endFormula();
    bool endCell();
    void finish();

    const ReadOptions &m_options;
    const Limits &m_limits;
    Sheet &m_sheet;

    // the view in the making
    struct Selection {
        QString pane;
        quint32 row = 0, col = 0;
    };
    QVector<Selection> m_selections;
    QString m_activePane;
    bool m_viewSeen = false;
    bool m_stop = false;             // a row past the one the read was asked to stop at has begun
    bool m_skipCells = false;        // the current row is one whose cells are not kept (ReadOptions::screenRows)
    qint64 m_skipped = 0;            // cells that went by so
    // the place
    quint32 m_row = 0;               // the current row
    bool m_haveRow = false;
    quint32 m_nextCol = 0;           // where a cell with no address goes
    // the cell in the making
    Cell m_cell;
    quint32 m_cellRow = 0, m_cellCol = 0;   // (where m_cell is)
    QString m_type;
    bool m_haveValue = false, m_haveInline = false;
    QString m_value, m_inline, m_formula;
    // the runs of formatting in an inline string being read (Limits::richText)
    RichRuns m_inlineRuns;
    QHash<QByteArray, quint32> m_runFontIds;
    FontSpec m_runFont;
    bool m_inRun = false, m_inRunProps = false, m_haveRunProps = false, m_inlineOwnFont = false;
    quint32 m_runStart = 0;
    qint64 m_runCount = 0;
    quint32 internRunFont(const FontSpec &f)
    {
        const QByteArray key = f.name.toUtf8() + '|' + QByteArray::number(f.size) + '|' + char('0' + f.bold) + char('0' + f.italic) + char('0' + f.strike) + char('0' + int(f.underline)) + char('0' + f.vertAlign)
            + '|' + QByteArray::number(int(f.color.kind)) + ',' + QByteArray::number(f.color.rgb) + ',' + QByteArray::number(f.color.index) + ',' + QByteArray::number(f.color.tint);
        auto it = m_runFontIds.constFind(key);
        if (it == m_runFontIds.cend()) {
            m_sheet.richFonts.append(f);
            it = m_runFontIds.insert(key, quint32(m_sheet.richFonts.size() - 1));
        }
        return it.value();
    }
    // the formula in the making
    enum Kind { Normal, Array, Shared, Table } m_kind = Normal;
    qint64 m_si = -1;
    CellRange m_ref;
    bool m_haveRef = false;
    int m_cellMeta = 0, m_metaNext = 0;   // the cell's `cm` (its cell metadata, from 1; 0 for none), and the one of the cell whose attributes were just read
    QString m_r1, m_r2;
    bool m_dtr = false;   // a table of one input: its input is a row input cell
    // shared formulas
    QHash<qint64, Master> m_masters;
    QHash<qint64, QVector<Pending>> m_pending;
    qint64 m_cells = 0;
    qint64 m_bytes = 0;              // what the sheet takes so far, as Limits::sheetBytes counts it
};

// Whether the text is written as a cell's address (letters, then digits, with the "$" that may be before each), whether or not it is inside the sheet.
bool looksLikeAddress(QStringView s)
{
    qsizetype i = 0;
    auto run = [&](bool (*is)(QChar)) {
        const qsizetype start = i;
        while (i < s.size() && is(s[i])) ++i;
        return i > start;
    };
    if (i < s.size() && s[i] == QLatin1Char('$')) ++i;
    if (!run([](QChar c) { return c.unicode() < 128 && c.isLetter(); })) return false;
    if (i < s.size() && s[i] == QLatin1Char('$')) ++i;
    return run([](QChar c) { return c.unicode() >= '0' && c.unicode() <= '9'; }) && i == s.size();
}

template <class Attrs>
bool SheetReader::startRow(const Attrs &attribute)
{
    bool present = false;
    const QStringView at = attribute("r", &present);
    bool ok = false;
    const qint64 given = present ? at.toLongLong(&ok) : 0;
    if (ok) {
        // A number that is no row of the sheet is refused; text that is no number is as no number (the row follows the one before).
        if (given < 1 || given > qint64(kMaxRows)) return fail(QCoreApplication::translate("Sheet", "A row is outside the sheet."));
        m_row = quint32(given - 1);
    } else {
        // A row with no number follows the one before.
        if (m_haveRow && m_row + 1 >= kMaxRows) return fail(QCoreApplication::translate("Sheet", "A row is outside the sheet."));
        m_row = m_haveRow ? m_row + 1 : 0;
    }
    m_haveRow = true;
    m_nextCol = 0;
    if (m_options.stopAfterRow >= 0 && qint64(m_row) > m_options.stopAfterRow) {
        m_sheet.partial = true;
        m_stop = true;
        return true;
    }
    if (m_options.screenRows > 0) {
        // the rows the view shows: those of a frozen part (which may begin below the first row), and `screenRows` from where the part that scrolls begins
        const SheetView &v = m_sheet.view;
        // (a split's top part shows this many rows from where it begins, and its lower part as many from where that begins)
        const bool held = v.frozen || (v.split && v.splitY > 0);
        const qint64 skipTop = held ? qint64(v.topRow) : 0;
        const qint64 frozenEnd = v.frozen ? skipTop + qint64(v.frozenRows) : v.split && v.splitY > 0 ? skipTop + m_options.screenRows : 0;
        const qint64 begin = std::max(frozenEnd, held ? qint64(v.paneRow) : qint64(v.topRow));
        if (qint64(m_row) >= begin + m_options.screenRows) {
            m_sheet.partial = true;
            m_stop = true;
            return true;
        }
        m_skipCells = qint64(m_row) < skipTop || (qint64(m_row) >= frozenEnd && qint64(m_row) < begin);
    }
    // A row that is not as the sheet's default is kept: its height, whether it is hidden, and the format its empty cells have.
    bool hasHeight = false;
    const QStringView ht = attribute("ht", &hasHeight);
    RowSpec spec;
    spec.row = m_row;
    if (hasHeight) {
        bool numeric = false;
        const double v = ht.trimmed().toDouble(&numeric);
        if (numeric && std::isfinite(v) && v >= 0) spec.height = std::min(v, 409.5);
    }
    spec.hidden = parseBool(attribute("hidden").toString());
    spec.customHeight = parseBool(attribute("customHeight").toString());
    spec.customFormat = parseBool(attribute("customFormat").toString());
    bool styleOk = false;
    const uint style = attribute("s").toUInt(&styleOk);
    spec.style = styleOk && spec.customFormat ? style : 0;
    spec.outline = quint8(std::clamp(attribute("outlineLevel").toInt(), 0, 7));
    spec.collapsed = parseBool(attribute("collapsed").toString());
    const bool otherHeight = spec.height >= 0 && std::abs(spec.height - m_sheet.format.defaultRowHeight) > 0.001;
    // (a sheet that hides the rows it does not list needs to know which it lists)
    if (spec.hidden || spec.customFormat || otherHeight || m_sheet.format.zeroHeight || spec.outline > 0 || spec.collapsed) {
        if (m_sheet.stats.rowSpecs >= m_limits.rowSpecs) return fail(QCoreApplication::translate("Sheet", "The sheet has more rows with their own height or format than any real file has."));
        if (!take(kRowSpecBytes)) return false;
        ++m_sheet.stats.rowSpecs;
        m_sheet.rowSpecs.append(spec);
    }
    return true;
}

Validation SheetReader::readRule(const QXmlStreamReader &r) const
{
    Validation v;
    const QString type = attribute(r, "type").toString();
    static const QStringList types = {QStringLiteral("none"), QStringLiteral("whole"), QStringLiteral("decimal"), QStringLiteral("list"), QStringLiteral("date"), QStringLiteral("time"), QStringLiteral("textLength"), QStringLiteral("custom")};
    const int t = int(types.indexOf(type));
    v.type = t >= 0 ? Validation::Type(t) : Validation::Type::Any;
    const QString style = attribute(r, "errorStyle").toString();
    v.style = style == QLatin1String("warning") ? Validation::Style::Warning : style == QLatin1String("information") ? Validation::Style::Information : Validation::Style::Stop;
    static const QStringList ops = {QStringLiteral("between"), QStringLiteral("notBetween"), QStringLiteral("equal"), QStringLiteral("notEqual"), QStringLiteral("greaterThan"), QStringLiteral("lessThan"),
                                    QStringLiteral("greaterThanOrEqual"), QStringLiteral("lessThanOrEqual")};
    const int o = int(ops.indexOf(attribute(r, "operator").toString()));
    v.compare = o >= 0 ? Validation::Compare(o) : Validation::Compare::Between;
    v.allowBlank = parseBool(attribute(r, "allowBlank").toString());
    v.dropDown = !parseBool(attribute(r, "showDropDown").toString());
    v.showError = parseBool(attribute(r, "showErrorMessage").toString());
    v.showInput = parseBool(attribute(r, "showInputMessage").toString());
    v.errorTitle = attribute(r, "errorTitle").toString().left(kMaxValidationTitle);
    v.error = attribute(r, "error").toString().left(kMaxValidationMessage);
    v.promptTitle = attribute(r, "promptTitle").toString().left(kMaxValidationTitle);
    v.prompt = attribute(r, "prompt").toString().left(kMaxValidationMessage);
    v.imeMode = attribute(r, "imeMode").toString().left(24);
    for (const QString &part : attribute(r, "sqref").toString().split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        CellRange range;
        if (parseRangeRef(part, &range) && v.ranges.size() < kMaxValidationRanges) v.ranges.append(range);
    }
    return v;
}

CondRule SheetReader::readCondRule(const QXmlStreamReader &r) const
{
    CondRule c;
    static const QHash<QString, CondRule::Type> types = {
        {QStringLiteral("cellIs"), CondRule::Type::CellIs}, {QStringLiteral("expression"), CondRule::Type::Expression}, {QStringLiteral("colorScale"), CondRule::Type::ColorScale},
        {QStringLiteral("dataBar"), CondRule::Type::DataBar}, {QStringLiteral("iconSet"), CondRule::Type::IconSet}, {QStringLiteral("top10"), CondRule::Type::Top10},
        {QStringLiteral("uniqueValues"), CondRule::Type::UniqueValues}, {QStringLiteral("duplicateValues"), CondRule::Type::DuplicateValues}, {QStringLiteral("containsText"), CondRule::Type::ContainsText},
        {QStringLiteral("notContainsText"), CondRule::Type::NotContainsText}, {QStringLiteral("beginsWith"), CondRule::Type::BeginsWith}, {QStringLiteral("endsWith"), CondRule::Type::EndsWith},
        {QStringLiteral("containsBlanks"), CondRule::Type::ContainsBlanks}, {QStringLiteral("notContainsBlanks"), CondRule::Type::NotContainsBlanks}, {QStringLiteral("containsErrors"), CondRule::Type::ContainsErrors},
        {QStringLiteral("notContainsErrors"), CondRule::Type::NotContainsErrors}, {QStringLiteral("timePeriod"), CondRule::Type::TimePeriod}, {QStringLiteral("aboveAverage"), CondRule::Type::AboveAverage}};
    c.type = types.value(attribute(r, "type").toString(), CondRule::Type::Expression);
    static const QStringList ops = {QStringLiteral("lessThan"), QStringLiteral("lessThanOrEqual"), QStringLiteral("equal"), QStringLiteral("notEqual"), QStringLiteral("greaterThanOrEqual"),
                                    QStringLiteral("greaterThan"), QStringLiteral("between"), QStringLiteral("notBetween")};
    const int o = int(ops.indexOf(attribute(r, "operator").toString()));
    c.op = o >= 0 ? CondRule::Operator(o) : CondRule::Operator::Equal;
    bool ok = false;
    c.priority = attribute(r, "priority").toInt(&ok);
    if (!ok) c.priority = 1 << 20;
    c.origPriority = ok ? c.priority : 0;
    c.dxf = attribute(r, "dxfId").isEmpty() ? -1 : attribute(r, "dxfId").toInt(&ok);
    if (!ok) c.dxf = -1;
    c.stopIfTrue = parseBool(attribute(r, "stopIfTrue").toString());
    c.text = attribute(r, "text").left(255).toString();
    c.timePeriod = attribute(r, "timePeriod").left(20).toString();
    c.rank = int(std::lround(boundedNumber(attribute(r, "rank"), 1, 1000, 10)));
    c.percent = parseBool(attribute(r, "percent").toString());
    c.bottom = parseBool(attribute(r, "bottom").toString());
    c.above = attribute(r, "aboveAverage").isEmpty() ? true : parseBool(attribute(r, "aboveAverage").toString());
    c.equalAverage = parseBool(attribute(r, "equalAverage").toString());
    c.stdDev = int(std::lround(boundedNumber(attribute(r, "stdDev"), 0, 3, 0)));
    return c;
}

bool SheetReader::startColumns(const QXmlStreamReader &r)
{
    bool ok1 = false, ok2 = false;
    const qint64 min = attribute(r, "min").toLongLong(&ok1), max = attribute(r, "max").toLongLong(&ok2);
    if (++m_sheet.stats.columnSpans > m_limits.columnSpans) return fail(QCoreApplication::translate("Sheet", "The sheet has more runs of columns than any real file has."));
    if (!ok1 || !ok2 || min < 1 || max < min || min > qint64(kMaxColumns)) return true;
    ColumnSpan c;
    c.first = quint32(min - 1);
    c.last = quint32(std::min<qint64>(max, qint64(kMaxColumns)) - 1);
    bool numeric = false;
    const double w = attribute(r, "width").trimmed().toDouble(&numeric);
    c.width = numeric && std::isfinite(w) && w >= 0 ? std::min(w, 255.0) : -1;
    c.hidden = parseBool(attribute(r, "hidden").toString());
    c.customWidth = parseBool(attribute(r, "customWidth").toString());
    bool styleOk = false;
    const uint style = attribute(r, "style").toUInt(&styleOk);
    c.style = styleOk ? style : 0;
    c.outline = quint8(std::clamp(attribute(r, "outlineLevel").toInt(), 0, 7));
    c.collapsed = parseBool(attribute(r, "collapsed").toString());
    c.bestFit = parseBool(attribute(r, "bestFit").toString());
    c.phonetic = parseBool(attribute(r, "phonetic").toString());
    if (c.width < 0 && !c.hidden && c.style == 0 && c.outline == 0 && !c.collapsed && !c.bestFit && !c.phonetic) return true;
    if (!take(kColumnSpanBytes)) return false;
    m_sheet.columns.append(c);
    return true;
}

void SheetReader::startView(const QXmlStreamReader &r)
{
    if (m_viewSeen) return;   // (the first view of a sheet is the one that is shown)
    m_viewSeen = true;
    SheetView &v = m_sheet.view;
    auto flag = [&](const char *name, bool fallback) {
        bool present = false;
        const QStringView value = attribute(r, name, &present);
        return present ? parseBool(value.toString(), fallback) : fallback;
    };
    v.showGridLines = flag("showGridLines", true);
    v.showHeadings = flag("showRowColHeaders", true);
    v.showZeros = flag("showZeros", true);
    v.rightToLeft = flag("rightToLeft", false);
    v.tabSelected = flag("tabSelected", false);
    v.zoom = int(std::lround(boundedZoom(attribute(r, "zoomScale"))));
    {
        bool present = false;
        const QStringView normal = attribute(r, "zoomScaleNormal", &present);
        v.normalZoom = present ? int(std::lround(boundedZoom(normal))) : 0;   // (the kind of view, below, says what none means)
    }
    const QStringView kind = attribute(r, "view");
    v.kind = kind == QLatin1String("pageBreakPreview") ? SheetView::Kind::PageBreaks : kind == QLatin1String("pageLayout") ? SheetView::Kind::PageLayout : SheetView::Kind::Normal;
    if (v.normalZoom == 0) v.normalZoom = v.kind == SheetView::Kind::Normal ? v.zoom : 100;
    quint32 row = 0, col = 0;
    if (parseCellRef(attribute(r, "topLeftCell"), &row, &col)) {
        v.topRow = row;
        v.leftCol = col;
    }
}

void SheetReader::startPane(const QXmlStreamReader &r)
{
    if (!m_viewSeen || m_sheet.view.frozen || m_sheet.view.split || !m_activePane.isEmpty()) return;
    SheetView &v = m_sheet.view;
    const QStringView state = attribute(r, "state");
    m_activePane = attribute(r, "activePane").toString();
    if (state == QLatin1String("split")) {
        const double sx = attribute(r, "xSplit").trimmed().toDouble(), sy = attribute(r, "ySplit").trimmed().toDouble();
        const double wide = std::isfinite(sx) && sx > 0 ? std::min(std::floor(sx), 1.0e6) : 0, tall = std::isfinite(sy) && sy > 0 ? std::min(std::floor(sy), 1.0e6) : 0;
        if (wide == 0 && tall == 0) return;
        v.split = true;
        v.splitX = quint32(wide);
        v.splitY = quint32(tall);
        v.paneRow = tall > 0 ? v.topRow : 0;
        v.paneCol = wide > 0 ? v.leftCol : 0;
        quint32 srow = 0, scol = 0;
        if (parseCellRef(attribute(r, "topLeftCell"), &srow, &scol)) {
            v.paneRow = tall > 0 ? std::max(srow, v.topRow) : srow;
            v.paneCol = wide > 0 ? std::max(scol, v.leftCol) : scol;
        }
        return;
    }
    if (state != QLatin1String("frozen") && state != QLatin1String("frozenSplit")) return;
    bool ok = false;
    const double x = attribute(r, "xSplit").trimmed().toDouble(&ok), y = attribute(r, "ySplit").trimmed().toDouble(&ok);
    const double cols = std::isfinite(x) && x > 0 ? std::floor(x) : 0, rows = std::isfinite(y) && y > 0 ? std::floor(y) : 0;
    if ((cols == 0 && rows == 0) || cols >= double(kMaxColumns) || rows >= double(kMaxRows)) return;
    v.frozen = true;
    v.frozenCols = quint32(cols);
    v.frozenRows = quint32(rows);
    v.paneRow = v.topRow + v.frozenRows;
    v.paneCol = v.leftCol + v.frozenCols;
    quint32 row = 0, col = 0;
    if (parseCellRef(attribute(r, "topLeftCell"), &row, &col)) {
        v.paneRow = std::max(row, v.frozenRows);
        v.paneCol = std::max(col, v.frozenCols);
    }
}

void SheetReader::startSelection(const QXmlStreamReader &r)
{
    if (!m_viewSeen || m_selections.size() >= 8) return;
    Selection s;
    s.pane = attribute(r, "pane").toString();
    if (s.pane.isEmpty()) s.pane = QStringLiteral("topLeft");
    if (!parseCellRef(attribute(r, "activeCell"), &s.row, &s.col)) return;
    m_selections.append(s);
}

// The cell the sheet was left on is that of the pane that has the cursor.
void SheetReader::endView()
{
    if (m_selections.isEmpty()) return;
    const SheetView &view = m_sheet.view;
    QString want = m_activePane;
    if (want.isEmpty()) want = view.split ? (view.splitX && view.splitY ? QStringLiteral("bottomRight") : view.splitY ? QStringLiteral("bottomLeft") : QStringLiteral("topRight")) : view.frozen ? (view.frozenRows && view.frozenCols ? QStringLiteral("bottomRight") : view.frozenRows ? QStringLiteral("bottomLeft") : QStringLiteral("topRight"))
                                           : QStringLiteral("topLeft");
    const Selection *chosen = &m_selections.first();
    for (const Selection &s : m_selections)
        if (s.pane == want) {
            chosen = &s;
            break;
        }
    m_sheet.view.activeRow = chosen->row;
    m_sheet.view.activeCol = chosen->col;
    m_selections.clear();
}

bool SheetReader::startMerge(const QXmlStreamReader &r)
{
    ++m_sheet.mergeCount;
    CellRange range;
    if (!parseRangeRef(attribute(r, "ref"), &range) || range.cellCount() < 2) return true;   // (a range of one cell merges nothing)
    if (m_sheet.merges.size() >= m_limits.merges) return fail(QCoreApplication::translate("Sheet", "The sheet has more merged ranges than any real file has."));
    if (!take(kMergeBytes)) return false;
    m_sheet.merges.append(range);
    return true;
}

bool SheetReader::startCell(const QXmlStreamReader &r)
{
    // The three attributes a cell has, in one pass over them.
    bool present = false;
    QStringView at, style, type;
    const QXmlStreamAttributes attributes = r.attributes();
    m_metaNext = 0;
    for (const QXmlStreamAttribute &a : attributes) {
        if (!a.namespaceUri().isEmpty()) continue;
        const QStringView name = a.name();
        if (name == QLatin1String("cm")) {
            m_metaNext = a.value().toInt();
            continue;
        }
        if (name.size() != 1) continue;
        if (name[0] == QLatin1Char('r')) {
            at = a.value();
            present = true;
        } else if (name[0] == QLatin1Char('s')) {
            style = a.value();
        } else if (name[0] == QLatin1Char('t')) {
            type = a.value();
        }
    }
    return startCell(at, present, style, type);
}

bool SheetReader::startCell(QStringView at, bool present, QStringView style, QStringView type)
{
    m_cell = Cell();
    m_cellMeta = m_metaNext;
    m_metaNext = 0;
    quint32 row = 0, col = 0;
    if (present && parseCellRef(at, &row, &col)) {
        m_cellRow = row;
        m_cellCol = col;
    } else if (present && looksLikeAddress(at)) {
        // An address, but of a place past the sheet's last row or column.
        return fail(QCoreApplication::translate("Sheet", "A cell's address is outside the sheet."));
    } else {
        // No address, or one that is no address at all (some writers number cells another way): the cell follows the one before.
        if (m_nextCol >= kMaxColumns) return fail(QCoreApplication::translate("Sheet", "A cell is outside the sheet."));
        m_cellRow = m_row;
        m_cellCol = m_nextCol;
    }
    m_nextCol = m_cellCol + 1;
    bool ok = false;
    const uint styleIndex = style.toUInt(&ok);
    m_cell.style = ok ? styleIndex : 0;
    m_type = type.toString();
    m_haveValue = m_haveInline = false;
    m_value.clear();
    m_inline.clear();
    m_inlineRuns.clear();
    m_inRun = m_inRunProps = m_inlineOwnFont = false;
    m_formula.clear();
    m_kind = Normal;
    m_haveRef = false;
    return true;
}

template <class Attrs>
bool SheetReader::startFormula(const Attrs &attribute)
{
    const QStringView kind = attribute("t");
    bool hasSi = false;
    m_kind = kind == QLatin1String("array") ? Array : kind == QLatin1String("shared") ? Shared : kind == QLatin1String("dataTable") ? Table : Normal;
    m_si = -1;
    const QStringView si = attribute("si", &hasSi);
    if (hasSi) {
        bool ok = false;
        const qint64 v = si.toLongLong(&ok);
        if (ok && v >= 0) m_si = v;
    }
    // A shared formula without a number is a formula of its own.
    if (m_kind == Shared && m_si < 0) m_kind = Normal;
    m_haveRef = false;
    bool hasRef = false;
    const QStringView ref = attribute("ref", &hasRef);
    if (hasRef) m_haveRef = parseRangeRef(ref, &m_ref);
    if (m_kind == Table) {
        m_r1 = attribute("r1").toString();
        m_r2 = attribute("r2").toString();
        m_dtr = parseBool(attribute("dtr").toString());
    }
    m_formula.clear();
    return true;
}

bool SheetReader::endFormula()
{
    Formula f;
    m_cell.flags |= HasFormula;
    const bool blank = std::all_of(m_formula.cbegin(), m_formula.cend(), [](QChar c) { return c.isSpace(); });
    const qint64 length = m_formula.size();
    if (length > m_sheet.stats.longestFormula) m_sheet.stats.longestFormula = length;
    qint32 text = -1;
    if (m_kind == Table) {
        m_cell.flags |= DataTable;
        // as the formula of a table is written: the row input cell, then the column input cell; a table of one input has the other empty
        m_formula = QStringLiteral("TABLE(") + (!m_r2.isEmpty() ? m_r1 + QLatin1Char(',') + m_r2 : m_dtr ? m_r1 + QLatin1Char(',') : QLatin1Char(',') + m_r1) + QLatin1Char(')');
        if (!take(stringBytes(m_formula.size()))) return false;
        m_sheet.formulaTexts.append(m_formula);
        text = qint32(m_sheet.formulaTexts.size() - 1);
        m_sheet.stats.expandedFormulaChars += m_formula.size();
    } else if (m_kind == Shared && blank) {
        // A cell of a shared formula: the text is its first cell's, which may not have come yet.
        m_cell.flags |= SharedFormula;
        const auto master = m_masters.constFind(m_si);
        if (master != m_masters.cend()) {
            text = master->text;
            f.dRow = qint32(qint64(m_cellRow) - qint64(master->row));
            f.dCol = qint32(qint64(m_cellCol) - qint64(master->col));
            m_sheet.stats.expandedFormulaChars += m_sheet.formulaTexts[text].size();
        }
    } else if (!blank) {
        if (!take(stringBytes(length))) return false;
        m_sheet.formulaTexts.append(m_formula);
        text = qint32(m_sheet.formulaTexts.size() - 1);
        m_sheet.stats.expandedFormulaChars += length;
        if (m_kind == Array) m_cell.flags |= (m_cellMeta > 0 && m_options.dynamicCells.contains(m_cellMeta)) ? SpillFormula : ArrayFormula;
        if (m_kind == Shared) {
            m_cell.flags |= SharedFormula;
            if (!m_masters.contains(m_si)) {
                if (m_sheet.stats.sharedFormulas >= m_limits.sharedFormulas) return fail(QCoreApplication::translate("Sheet", "The sheet has more shared formulas than any real file has."));
                ++m_sheet.stats.sharedFormulas;
                if (m_haveRef) {
                    if (m_ref.cellCount() > m_limits.sharedRangeCells) return fail(QCoreApplication::translate("Sheet", "A shared formula covers a range larger than any real file has."));
                    m_sheet.stats.largestSharedRange = std::max(m_sheet.stats.largestSharedRange, m_ref.cellCount());
                }
                if (!take(kMasterBytes)) return false;
                m_masters.insert(m_si, {text, m_cellRow, m_cellCol});
                // The cells that came before the first cell of the formula have it now.
                const auto waiting = m_pending.find(m_si);
                if (waiting != m_pending.end()) {
                    for (const Pending &p : std::as_const(*waiting)) {
                        Formula &g = m_sheet.formulas[p.formula];
                        g.text = text;
                        g.dRow = qint32(qint64(p.row) - qint64(m_cellRow));
                        g.dCol = qint32(qint64(p.col) - qint64(m_cellCol));
                        m_sheet.stats.expandedFormulaChars += length;
                    }
                    m_pending.erase(waiting);
                }
            }
        }
    }
    if (m_sheet.stats.expandedFormulaChars > m_limits.expandedFormulaChars) return fail(QCoreApplication::translate("Sheet", "The formulas, all together, are longer than any real file has."));
    f.text = text;
    if (!take(kFormulaBytes)) return false;
    if ((m_kind == Array || m_kind == Table) && m_haveRef) {
        if (!take(kRangeBytes)) return false;
        m_sheet.ranges.append(m_ref);
        f.range = qint32(m_sheet.ranges.size() - 1);
    }
    m_sheet.formulas.append(f);
    m_cell.formula = qint32(m_sheet.formulas.size() - 1);
    if (text < 0 && m_kind == Shared) {
        // Waiting for the first cell of its formula: each such cell is held, and how many different formulas are waited for is bounded as those that have come.
        auto waiting = m_pending.find(m_si);
        if (waiting == m_pending.end()) {
            if (m_pending.size() >= m_limits.sharedFormulas) return fail(QCoreApplication::translate("Sheet", "The sheet has more shared formulas than any real file has."));
            if (!take(kWaitingBytes)) return false;
            waiting = m_pending.insert(m_si, QVector<Pending>());
        } else if (!take(kWaitingCellBytes)) {
            return false;
        }
        waiting->append({m_cell.formula, m_cellRow, m_cellCol});
    }
    return true;
}

bool SheetReader::endCell()
{
    if (m_skipCells) {
        // (a row the view has left above it: its cells are not kept, and not worked out; what a shared formula's first cell tells has been told by now; the read can still be stopped)
        if (++m_skipped % kProgressEvery == 0 && m_options.progress && !m_options.progress(m_cells + m_skipped)) return fail(QCoreApplication::translate("Sheet", "The read was stopped."));
        return true;
    }
    Cell &c = m_cell;
    const QString type = m_type;
    auto number = [&](CellType t) {
        double v = 0;
        if (toNumber(m_value, &v)) {
            c.type = t;
            c.number = v;
        } else {
            c.type = CellType::Error;
            c.number = double(int(CellError::Value));
        }
    };
    bool room = true;
    auto pooled = [&](CellType t, const QString &text) {
        room = take(stringBytes(text.size()));
        c.type = t;
        c.number = double(m_sheet.texts.size());
        m_sheet.texts.append(text);
        if (text.size() > m_sheet.stats.longestString) m_sheet.stats.longestString = text.size();
    };
    if (type == QLatin1String("inlineStr")) {
        if (m_haveInline) {
            const bool escapes = m_inline.contains(QLatin1String("_x"));
            decodeEscapes(&m_inline);
            pooled(CellType::InlineString, m_inline);
            if (m_limits.richText && m_inlineOwnFont && !m_inlineRuns.isEmpty() && !escapes) m_sheet.richTexts.insert(qint32(c.number), m_inlineRuns);
        }
    } else if (m_haveValue) {
        if (type == QLatin1String("s")) {
            bool ok = false;
            const qint64 index = m_value.trimmed().toLongLong(&ok);
            if (ok && index >= 0 && index < (qint64(1) << 31)) {
                c.type = CellType::SharedString;
                c.number = double(index);
            }
        } else if (type == QLatin1String("str")) {
            decodeEscapes(&m_value);
            pooled(CellType::FormulaString, m_value);
        } else if (type == QLatin1String("b")) {
            const QString v = m_value.trimmed();
            if (v == QLatin1String("1") || v.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0) {
                c.type = CellType::Bool;
                c.number = 1;
            } else if (v == QLatin1String("0") || v.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0) {
                c.type = CellType::Bool;
                c.number = 0;
            } else if (!v.isEmpty()) {
                c.type = CellType::Error;
                c.number = double(int(CellError::Value));
            }
        } else if (type == QLatin1String("e")) {
            c.type = CellType::Error;
            c.number = double(int(errorFromText(QStringView(m_value).trimmed())));
        } else if (type == QLatin1String("d")) {
            double serial = 0;
            if (calc::parseIsoDate(m_value, m_options.dateSystem, &serial) || toNumber(m_value, &serial)) {
                c.type = CellType::Date;
                c.number = serial;
            } else if (!m_value.trimmed().isEmpty()) {
                c.type = CellType::Error;
                c.number = double(int(CellError::Value));
            }
        } else if (!m_value.trimmed().isEmpty()) {
            number(CellType::Number);
        }
    }
    if (c.hasFormula()) {
        ++m_sheet.formulaCells;
        if (c.type != CellType::Empty) ++m_sheet.storedResults;
    }
    if (!room) return false;

    if (m_cells >= m_limits.cellsPerSheet) return fail(QCoreApplication::translate("Sheet", "The sheet has more cells than any real file has."));
    if (!take(kCellBytes)) return false;
    ++m_cells;
    if (c.type != CellType::Empty || c.hasFormula() || c.style != 0) {
        m_sheet.extentRows = std::max(m_sheet.extentRows, m_cellRow + 1);
        m_sheet.extentCols = std::max(m_sheet.extentCols, m_cellCol + 1);
    }
    m_sheet.cells.add(m_cellRow, m_cellCol, c);
    if (m_cells % kProgressEvery == 0 && m_options.progress && !m_options.progress(m_cells)) return fail(QCoreApplication::translate("Sheet", "The read was stopped."));
    return true;
}

namespace {

// Where the text of a cell may have a byte: the characters the scanner of rows reads as they are (printable ASCII, a tab, a line feed). Anything else (an entity, a letter past ASCII, a carriage
// return, a control) is for the parser.
struct TextTable {
    bool ok[256];
    constexpr TextTable() : ok()
    {
        for (int c = 0x20; c < 0x7F; ++c) ok[c] = true;
        ok[0x09] = ok[0x0A] = true;
        ok['&'] = ok['<'] = false;
    }
};
constexpr TextTable kText;

enum class Cut { Ok, More, Bad };

struct RawAttr {
    QByteArrayView name, value;
};

// The attributes in the tag whose name has been passed (p is after it): ` name="value"` each, with one space before it and nothing else but the closing `>` or `/>`. More says the bytes ended inside the tag.
Cut cutAttributes(const char *&p, const char *end, RawAttr *out, int maxAttrs, int *count, bool *selfClosing)
{
    int n = 0;
    *selfClosing = false;
    for (;;) {
        if (p >= end) return Cut::More;
        const char c = *p;
        if (c == '>') {
            ++p;
            break;
        }
        if (c == '/') {
            if (p + 1 >= end) return Cut::More;
            if (p[1] != '>') return Cut::Bad;
            p += 2;
            *selfClosing = true;
            break;
        }
        if (c != ' ') return Cut::Bad;
        ++p;
        const char *nameStart = p;
        if (p < end && !((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '_')) return Cut::Bad;   // (a name begins with a letter or an underscore)
        while (p < end && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_')) ++p;
        if (p >= end) return Cut::More;
        if (p == nameStart || *p != '=') return Cut::Bad;
        const QByteArrayView name(nameStart, p - nameStart);
        ++p;
        if (p >= end) return Cut::More;
        if (*p != '"') return Cut::Bad;
        ++p;
        const char *valueStart = p;
        while (p < end && *p != '"') {
            if (!kText.ok[static_cast<unsigned char>(*p)] || *p == '\t' || *p == '\n') return Cut::Bad;
            ++p;
        }
        if (p >= end) return Cut::More;
        if (n >= maxAttrs) return Cut::Bad;
        for (int i = 0; i < n; ++i)
            if (out[i].name == name) return Cut::Bad;   // (a name twice is for the parser to refuse)
        out[n++] = {name, QByteArrayView(valueStart, p - valueStart)};
        ++p;
    }
    *count = n;
    return Cut::Ok;
}

// The text up to the next "<": More if the bytes end first.
Cut cutText(const char *&p, const char *end, QByteArrayView *text)
{
    const char *start = p;
    while (p < end && *p != '<') {
        if (!kText.ok[static_cast<unsigned char>(*p)]) return Cut::Bad;
        if (*p == '>' && p - start >= 2 && p[-1] == ']' && p[-2] == ']') return Cut::Bad;
        ++p;
    }
    if (p >= end) return Cut::More;
    *text = QByteArrayView(start, p - start);
    return Cut::Ok;
}

bool startsHere(const char *p, const char *end, const char *what, size_t n) { return size_t(end - p) >= n && std::memcmp(p, what, n) == 0; }

constexpr int kMaxCellAttributes = 8, kMaxRowAttributes = 16;
constexpr qsizetype kMaxRowBytes = 8 << 20;   // a row of more bytes than this is not scanned

struct RawCell {
    RawAttr attrs[kMaxCellAttributes];
    int count = 0;
    bool hasF = false, hasV = false;
    RawAttr fAttrs[kMaxCellAttributes];
    int fCount = 0;
    QByteArrayView f, v;
};

struct RawRow {
    RawAttr attrs[kMaxRowAttributes];
    int count = 0;
    std::vector<RawCell> cells;
    size_t nCells = 0;
    qsizetype length = 0;
};

// The row at p: its attributes and cells, if it is of the plain form (`row` with `c` inside it, each cell with at most a `v` and an `f`, text with nothing in it but printable ASCII).
Cut cutRow(const char *start, const char *end, RawRow *row)
{
    const char *p = start;
    if (!startsHere(p, end, "<row", 4)) return end - p < 4 ? Cut::More : Cut::Bad;
    p += 4;
    if (p >= end) return Cut::More;
    if (*p != ' ' && *p != '>' && *p != '/') return Cut::Bad;
    bool selfClosing = false;
    if (Cut c = cutAttributes(p, end, row->attrs, kMaxRowAttributes, &row->count, &selfClosing); c != Cut::Ok) return c;
    row->nCells = 0;
    if (selfClosing) {
        row->length = p - start;
        return Cut::Ok;
    }
    for (;;) {
        if (end - p < 2) return Cut::More;
        if (p[0] != '<') return Cut::Bad;
        if (p[1] == '/') {
            if (end - p < 6) return Cut::More;
            if (!startsHere(p, end, "</row>", 6)) return Cut::Bad;
            p += 6;
            break;
        }
        if (end - p < 3) return Cut::More;
        if (p[1] != 'c' || (p[2] != ' ' && p[2] != '>' && p[2] != '/')) return Cut::Bad;
        p += 2;
        if (row->nCells >= kMaxColumns) return Cut::Bad;   // (more cells than a sheet has columns: the parser refuses it)
        if (row->nCells == row->cells.size()) row->cells.emplace_back();
        RawCell &cell = row->cells[row->nCells];
        cell.hasF = cell.hasV = false;
        cell.fCount = 0;
        cell.f = cell.v = QByteArrayView();
        bool cellClosed = false;
        if (Cut c = cutAttributes(p, end, cell.attrs, kMaxCellAttributes, &cell.count, &cellClosed); c != Cut::Ok) return c;
        if (!cellClosed) {
            for (;;) {
                if (end - p < 3) return Cut::More;
                if (p[0] != '<') return Cut::Bad;
                if (p[1] == '/') {
                    if (end - p < 4) return Cut::More;
                    if (!startsHere(p, end, "</c>", 4)) return Cut::Bad;
                    p += 4;
                    break;
                }
                if (p[1] == 'v') {
                    if (cell.hasV) return Cut::Bad;
                    if (p[2] == '/') {
                        if (end - p < 4) return Cut::More;
                        if (p[3] != '>') return Cut::Bad;
                        p += 4;
                    } else if (p[2] == '>') {
                        p += 3;
                        if (Cut c = cutText(p, end, &cell.v); c != Cut::Ok) return c;
                        if (end - p < 4) return Cut::More;
                        if (!startsHere(p, end, "</v>", 4)) return Cut::Bad;
                        p += 4;
                    } else {
                        return Cut::Bad;
                    }
                    cell.hasV = true;
                } else if (p[1] == 'f') {
                    if (cell.hasF) return Cut::Bad;
                    if (p[2] != ' ' && p[2] != '>' && p[2] != '/') return Cut::Bad;
                    p += 2;
                    bool fClosed = false;
                    if (Cut c = cutAttributes(p, end, cell.fAttrs, kMaxCellAttributes, &cell.fCount, &fClosed); c != Cut::Ok) return c;
                    if (!fClosed) {
                        if (Cut c = cutText(p, end, &cell.f); c != Cut::Ok) return c;
                        if (end - p < 4) return Cut::More;
                        if (!startsHere(p, end, "</f>", 4)) return Cut::Bad;
                        p += 4;
                    }
                    cell.hasF = true;
                } else {
                    return Cut::Bad;
                }
            }
        }
        ++row->nCells;
    }
    row->length = p - start;
    return Cut::Ok;
}

// The attributes of a scanned element, as a handler asks for them: by name, as text.
struct ScannedAttributes {
    const RawAttr *attrs;
    int count;
    char16_t *arena;
    QStringView operator()(const char *name, bool *present = nullptr) const
    {
        const size_t n = std::strlen(name);
        char16_t *at = arena;
        for (int i = 0; i < count; ++i) {
            const QByteArrayView v = attrs[i].value;
            if (attrs[i].name.size() == qsizetype(n) && std::memcmp(attrs[i].name.data(), name, n) == 0) {
                for (qsizetype k = 0; k < v.size(); ++k) at[k] = char16_t(static_cast<unsigned char>(v[k]));
                if (present) *present = true;
                return QStringView(at, v.size());
            }
            at += v.size();
        }
        if (present) *present = false;
        return {};
    }
};

// The text widened into a string, which keeps its room from one cell to the next.
void widen(QByteArrayView text, QString *out)
{
    out->resize(text.size());
    QChar *d = out->data();
    for (qsizetype i = 0; i < text.size(); ++i) d[i] = QChar(char16_t(static_cast<unsigned char>(text[i])));
}

} // namespace

// The rows the parser has not been given: the plain ones are read here, with the handlers the parser's elements call, in the order it would call them. The first row that is not plain (and the
// rest of the part, if what comes is not a row) is given back to the parser, which reads it and stops again after it.
SheetReader::Scan SheetReader::scanRows(XmlSource &src, qint64 *nextReport)
{
    RowFeed &feed = src.feed;
    if (!feed.takeOver()) return Scan::Back;
    RawRow row;
    std::vector<char16_t> arena;
    for (;;) {
        if (src.guard.bytesPassed() >= *nextReport) {
            *nextReport = src.guard.bytesPassed() + kReportEveryBytes;
            if (m_options.progress && !m_options.progress(m_cells)) {
                fail(QCoreApplication::translate("Sheet", "The read was stopped."));
                return Scan::Failed;
            }
        }
        Cut cut;
        for (;;) {
            const QByteArrayView held = feed.bytes();
            if (held.size() < 6) {
                cut = Cut::More;
            } else if (held[0] != '<' || held[1] == '/') {
                feed.giveBack();   // (the end of the rows, or something that is not a row)
                return Scan::Back;
            } else {
                cut = cutRow(held.data(), held.data() + held.size(), &row);
            }
            if (cut == Cut::More) {
                // (the row is cut again when it has grown to twice the bytes, so that the work is in proportion to the row; a row of more than kMaxRowBytes is the parser's)
                const qsizetype have = held.size();
                while (feed.bytes().size() < std::max<qsizetype>(have * 2, have + 1) && have < kMaxRowBytes && feed.more()) {
                }
                if (feed.bytes().size() > have && have < kMaxRowBytes) continue;
                feed.giveBack();   // (the part ends in the row, or the row is too long: the parser says how)
                return Scan::Back;
            }
            break;
        }
        if (cut == Cut::Bad) {
            // the row goes to the parser as one piece (to its end, if it can be found), and the parser stops after it
            qsizetype length = -1;
            for (;;) {
                const QByteArrayView held = feed.bytes();
                const char *p = held.constData();
                const char *end = p + held.size();
                const char *q = p + 4;
                char quote = 0;
                while (q < end && (quote || *q != '>')) {
                    if (quote) quote = *q == quote ? 0 : quote;
                    else if (*q == '"' || *q == '\'') quote = *q;
                    ++q;
                }
                if (q < end) {
                    if (q[-1] == '/') {
                        length = q + 1 - p;
                    } else {
                        const qsizetype close = held.indexOf(QByteArrayView("</row>", 6), q + 1 - p);
                        if (close >= 0) length = close + 6;
                    }
                }
                if (length >= 0) break;
                const qsizetype have = held.size();
                while (feed.bytes().size() < std::max<qsizetype>(have * 2, have + 1) && have < kMaxRowBytes && feed.more()) {
                }
                if (feed.bytes().size() <= have || have >= kMaxRowBytes) break;
            }
            if (length >= 0) feed.giveBackThenPause(length);
            else feed.giveBack();
            return Scan::Back;
        }
        // the row is plain: its handlers are called as the parser would call them
        qsizetype room = 0;
        for (int i = 0; i < row.count; ++i) room += row.attrs[i].value.size();
        if (qsizetype(arena.size()) < room) arena.resize(size_t(room));
        ++m_sheet.stats.fastRows;
        if (!startRow(ScannedAttributes{row.attrs, row.count, arena.data()})) return Scan::Failed;
        if (m_stop) {
            feed.giveBack();
            return Scan::Back;
        }
        for (size_t ci = 0; ci < row.nCells; ++ci) {
            const RawCell &cell = row.cells[ci];
            char16_t buffer[4][48];
            QString spill[4];
            bool present = false;
            QStringView at, style, type;
            auto wide = [&](int k, QByteArrayView v) {
                if (v.size() > 48) {
                    spill[k] = QString::fromLatin1(v);
                    return QStringView(spill[k]);
                }
                for (qsizetype n = 0; n < v.size(); ++n) buffer[k][n] = char16_t(static_cast<unsigned char>(v[n]));
                return QStringView(buffer[k], v.size());
            };
            m_metaNext = 0;
            for (int i = 0; i < cell.count; ++i) {
                const RawAttr &a = cell.attrs[i];
                if (a.name.size() == 2 && a.name[0] == 'c' && a.name[1] == 'm') {
                    m_metaNext = wide(3, a.value).toInt();
                    continue;
                }
                if (a.name.size() != 1) continue;
                if (a.name[0] == 'r') {
                    at = wide(0, a.value);
                    present = true;
                } else if (a.name[0] == 's') {
                    style = wide(1, a.value);
                } else if (a.name[0] == 't') {
                    type = wide(2, a.value);
                }
            }
            if (!startCell(at, present, style, type)) return Scan::Failed;
            if (cell.hasF) {
                qsizetype need = 0;
                for (int i = 0; i < cell.fCount; ++i) need += cell.fAttrs[i].value.size();
                if (qsizetype(arena.size()) < need) arena.resize(size_t(need));
                if (!startFormula(ScannedAttributes{cell.fAttrs, cell.fCount, arena.data()})) return Scan::Failed;
                widen(cell.f, &m_formula);
                if (m_formula.size() > m_limits.formulaChars) {
                    fail(QCoreApplication::translate("Sheet", "A formula is longer than any real file has."));
                    return Scan::Failed;
                }
                if (!endFormula()) return Scan::Failed;
            }
            if (cell.hasV) {
                m_haveValue = true;
                widen(cell.v, &m_value);
                if (m_value.size() > m_limits.stringChars) {
                    fail(QCoreApplication::translate("Sheet", "A string is longer than any real file has."));
                    return Scan::Failed;
                }
            }
            if (!endCell()) return Scan::Failed;
        }
        feed.consume(row.length);
    }
}

void SheetReader::finish() { m_sheet.cells.finish(); }

bool SheetReader::read(QIODevice *in)
{
    XmlSource src(in, m_limits, m_options.fastRows);
    QXmlStreamReader &r = src.reader;
    int depth = 0, phonetic = 0;
    bool rootSeen = false, inData = false, inRow = false, inCell = false, inFormula = false, inValue = false, inInline = false, inText = false, inMerge = false;
    bool inSheetPr = false, inViews = false, inCols = false, inView = false, inValidations = false, inRule = false, inLinks = false, inIgnored = false, inScenarios = false, scenarioOpen = false;
    bool inHeaderFooter = false;
    int inBreaks = 0;              // 1 while the row breaks are read, 2 for the column breaks
    QString *hfText = nullptr;     // the header or footer text being read
    // conditional formatting: the ranges of the element being read, the rule, where its formula text goes, and (in the extension list) the data bars' extra attributes by their ids
    bool inCond = false, inCondRule = false, inExtension = false;
    QVector<CellRange> condRanges;
    CondRule condRule;
    QString *condText = nullptr;
    int condFormulas = 0;
    QHash<QString, CondRule> extensionBars;   // by id: only what the extension adds to a data bar
    QString extensionBarId;
    CondRule extensionBar;
    bool inExtensionBar = false;
    QString *ruleText = nullptr;   // the formula of the rule being read, while its text is collected
    Validation rule;
    // the filter: the column in the making, and the sort state (written again as it is)
    bool inFilter = false, inFilterColumn = false, filterColumnBad = false;
    FilterColumn filterColumn;
    qint64 filterValues = 0;
    QString sortState;
    // the rules of validation in the extension list (x14): the rule, and where the text of its formula or ranges goes
    bool inX14Rules = false, inX14Rule = false;
    // the sparklines in the extension list (x14): read by their own parser, given each element from the group list down
    SparklineParser spark;
    bool inSpark = false;
    Validation x14Rule;
    QString x14Ranges;
    QString *x14Text = nullptr;
    int x14Which = 1;
    bool ok = true;
    // Whoever asked to be told how far the read has come is told at least once for every so many bytes of the XML, so that a sheet of anything (merged ranges,
    // an extension list) and not only of cells can be stopped.
    qint64 nextReport = kReportEveryBytes;
    while (ok && !m_stop && !r.atEnd()) {
        if (src.guard.bytesPassed() >= nextReport) {
            nextReport = src.guard.bytesPassed() + kReportEveryBytes;
            if (m_options.progress && !m_options.progress(m_cells)) ok = fail(QCoreApplication::translate("Sheet", "The read was stopped."));
            if (!ok) break;
        }
        switch (r.readNext()) {
        case QXmlStreamReader::DTD:
            ok = fail(QCoreApplication::translate("Sheet", "The file begins with instructions that this program does not allow, so it can't be read."));
            break;
        case QXmlStreamReader::StartElement:
            // (what the extensions hold that the program does not keep: a copy of the sheet is told, so that it can say what it leaves out. A data bar's extension is read into the rule.)
            if (inExtension && depth == 3) {
                const QString kind = r.name().toString();
                const char *note = kind == QLatin1String("sparklineGroups") ? "sparklines" : kind == QLatin1String("dataValidations") || kind == QLatin1String("conditionalFormattings") ? nullptr
                                   : "otherExtensions";
                if (note && !m_sheet.notKept.contains(QLatin1String(note))) m_sheet.notKept.append(QLatin1String(note));
            } else if (inExtension && depth == 5 && isElement(r, "cfRule") && attribute(r, "type") != QLatin1String("dataBar")) {
                if (!m_sheet.notKept.contains(QLatin1String("extendedRules"))) m_sheet.notKept.append(QLatin1String("extendedRules"));
            }
            if (inExtension && depth == 3 && isElement(r, "sparklineGroups")) {
                inSpark = true;
                if (m_options.sparklineBudget) {
                    qint64 chars = 0, count = 0;
                    m_options.sparklineBudget->left(m_options.sparklineSheet, &chars, &count);
                    spark.charsLeft = std::max<qint64>(0, chars - spark.charsUsed);
                    spark.countLeft = std::max<qint64>(0, count - spark.count);
                }
            }
            if (inSpark) spark.start(r, depth - 3);
            if (++depth > kMaxXmlDepth) {
                ok = fail(QCoreApplication::translate("Sheet", "The file has items inside items more deeply than any real file has."));
            } else if (depth == 1) {
                if (!(isElement(r, "worksheet") || isElement(r, "macrosheet") || isElement(r, "dialogsheet") || isElement(r, "chartsheet")))
                    ok = fail(QCoreApplication::translate("Sheet", "The part is not a worksheet."));
                m_sheet.prefixedNamespace = !r.prefix().isEmpty();
                rootSeen = true;
            } else if (depth == 2) {
                if (isElement(r, "sheetData")) {
                    inData = true;
                } else if (isElement(r, "dimension")) {
                    parseRangeRef(attribute(r, "ref"), &m_sheet.dimension);
                } else if (isElement(r, "mergeCells")) {
                    inMerge = true;
                } else if (isElement(r, "dataValidations")) {
                    inValidations = true;
                } else if (isElement(r, "ignoredErrors")) {
                    inIgnored = true;
                } else if (isElement(r, "scenarios")) {
                    inScenarios = true;
                    bool ok1 = false, ok2 = false;
                    const int current = attribute(r, "current").toInt(&ok1), show = attribute(r, "show").toInt(&ok2);
                    m_sheet.scenarios.current = ok1 && current >= 0 && current < ScenarioList::kMaxScenarios ? current : 0;
                    m_sheet.scenarios.show = ok2 && show >= 0 && show < ScenarioList::kMaxScenarios ? show : 0;
                    m_sheet.scenarios.sqref = attribute(r, "sqref").left(2000).toString();
                } else if (isElement(r, "conditionalFormatting")) {
                    inCond = true;
                    condRanges.clear();
                    for (const QString &part : attribute(r, "sqref").toString().split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                        CellRange range;
                        if (condRanges.size() < kMaxCondRanges && parseRangeRef(part, &range)) condRanges.append(range);
                    }
                } else if (isElement(r, "extLst")) {
                    inExtension = true;
                } else if (isElement(r, "autoFilter")) {
                    inFilter = true;
                    m_sheet.autoFilter = AutoFilter();
                    CellRange range;
                    if (parseRangeRef(attribute(r, "ref").toString(), &range)) m_sheet.autoFilter.ref = range;
                } else if (isElement(r, "sheetProtection")) {
                    readProtection(r, &m_sheet.protection);
                    m_sheet.isProtected = m_sheet.protection.enabled;
                } else if (isElement(r, "hyperlinks")) {
                    inLinks = true;
                } else if (isElement(r, "sheetPr")) {
                    inSheetPr = true;
                    if (isCodeName(attribute(r, "codeName").toString())) m_sheet.codeName = attribute(r, "codeName").toString();
                    m_sheet.transitionEvaluation = parseBool(attribute(r, "transitionEvaluation").toString());
                    m_sheet.transitionEntry = parseBool(attribute(r, "transitionEntry").toString());
                } else if (isElement(r, "pageSetup")) {
                    readPageSetupAttributes(r.attributes(), &m_sheet.page);
                } else if (isElement(r, "pageMargins")) {
                    readPageMarginsAttributes(r.attributes(), &m_sheet.page);
                } else if (isElement(r, "printOptions")) {
                    readPrintOptionsAttributes(r.attributes(), &m_sheet.page);
                } else if (isElement(r, "headerFooter")) {
                    readHeaderFooterAttributes(r.attributes(), &m_sheet.page);
                    inHeaderFooter = true;
                } else if (isElement(r, "legacyDrawingHF")) {
                    for (const QXmlStreamAttribute &a : r.attributes())
                        if (a.name() == QLatin1String("id") && !a.namespaceUri().isEmpty() && sameNamespace(a.namespaceUri().toString(), ns::R)) m_sheet.page.headerFooter.drawingRel = a.value().toString();
                } else if (isElement(r, "picture") && !inExtension && m_sheet.page.background.rel.isEmpty()) {
                    for (const QXmlStreamAttribute &a : r.attributes())
                        if (a.name() == QLatin1String("id") && !a.namespaceUri().isEmpty() && sameNamespace(a.namespaceUri().toString(), ns::R)) m_sheet.page.background.rel = a.value().toString().left(255);
                } else if (isElement(r, "rowBreaks")) {
                    inBreaks = 1;
                } else if (isElement(r, "colBreaks")) {
                    inBreaks = 2;
                } else if (isElement(r, "sheetViews")) {
                    inViews = true;
                } else if (isElement(r, "cols")) {
                    inCols = true;
                } else if (isElement(r, "sheetFormatPr")) {
                    SheetFormat &f = m_sheet.format;
                    f.defaultRowHeight = boundedNumber(attribute(r, "defaultRowHeight"), 0, 409.5, 15);
                    f.defaultColWidth = boundedNumber(attribute(r, "defaultColWidth"), 0, 255, 0);
                    f.baseColWidth = int(std::lround(boundedNumber(attribute(r, "baseColWidth"), 0, 255, 8)));
                    f.zeroHeight = parseBool(attribute(r, "zeroHeight").toString());
                    f.customHeight = parseBool(attribute(r, "customHeight").toString());
                    f.outlineLevelRow = quint8(std::clamp(attribute(r, "outlineLevelRow").toInt(), 0, 7));
                    f.outlineLevelCol = quint8(std::clamp(attribute(r, "outlineLevelCol").toInt(), 0, 7));
                }
            } else if (inFilter && depth == 3 && isElement(r, "filterColumn")) {
                inFilterColumn = true;
                filterColumn = FilterColumn();
                bool good = false;
                const int id = attribute(r, "colId").toInt(&good);
                filterColumn.column = good && id >= 0 && id < int(kMaxColumns) ? quint32(id) : 0;
                filterColumnBad = !(good && id >= 0 && id < int(kMaxColumns));
                filterColumn.hideButton = parseBool(attribute(r, "hiddenButton").toString()) || (!attribute(r, "showButton").isEmpty() && !parseBool(attribute(r, "showButton").toString(), true));
            } else if (inFilter && depth == 3 && isElement(r, "sortState")) {
                sortState = QStringLiteral("<sortState");
                for (const QXmlStreamAttribute &a : r.attributes())
                    if (a.namespaceUri().isEmpty()) sortState += QStringLiteral(" %1=\"%2\"").arg(a.name().toString(), a.value().toString().toHtmlEscaped());
                sortState += QLatin1Char('>');
            } else if (inFilter && depth == 4 && !sortState.isEmpty() && sortState.size() < 65536 && isElement(r, "sortCondition")) {
                sortState += QStringLiteral("<sortCondition");
                for (const QXmlStreamAttribute &a : r.attributes())
                    if (a.namespaceUri().isEmpty()) sortState += QStringLiteral(" %1=\"%2\"").arg(a.name().toString(), a.value().toString().toHtmlEscaped());
                sortState += QStringLiteral("/>");
            } else if (inFilterColumn && depth == 4) {
                if (isElement(r, "filters")) {
                    filterColumn.kind = FilterColumn::Kind::Values;
                    filterColumn.blank = parseBool(attribute(r, "blank").toString());
                } else if (isElement(r, "customFilters")) {
                    filterColumn.kind = FilterColumn::Kind::Custom;
                    filterColumn.both = parseBool(attribute(r, "and").toString());
                } else if (isElement(r, "top10")) {
                    filterColumn.kind = FilterColumn::Kind::Top10;
                    filterColumn.top = attribute(r, "top").isEmpty() ? true : parseBool(attribute(r, "top").toString(), true);
                    filterColumn.percent = parseBool(attribute(r, "percent").toString());
                    filterColumn.count = boundedNumber(attribute(r, "val"), 0, 1e6, 10);
                    filterColumn.hasLimit = !attribute(r, "filterVal").isEmpty();
                    filterColumn.limit = boundedNumber(attribute(r, "filterVal"), -1e300, 1e300, 0);
                } else if (isElement(r, "dynamicFilter")) {
                    filterColumn.kind = FilterColumn::Kind::Dynamic;
                    filterColumn.dynamic = attribute(r, "type").left(40).toString();
                    filterColumn.hasDynVal = !attribute(r, "val").isEmpty();
                    filterColumn.dynVal = boundedNumber(attribute(r, "val"), -1e300, 1e300, 0);
                    filterColumn.dynMax = boundedNumber(attribute(r, "maxVal"), -1e300, 1e300, 0);
                } else if (isElement(r, "colorFilter")) {
                    filterColumn.kind = FilterColumn::Kind::Color;
                    bool good = false;
                    const int dxf = attribute(r, "dxfId").toInt(&good);
                    filterColumn.dxf = good ? dxf : -1;
                    // (the cells' own color, unless the file says cellColor="0": then it is the text's)
                    filterColumn.fontColor = !attribute(r, "cellColor").isEmpty() && !parseBool(attribute(r, "cellColor").toString(), true);
                } else if (isElement(r, "iconFilter")) {
                    bool hasSet = false, hasId = false;
                    const QString set = attribute(r, "iconSet", &hasSet).left(40).toString();
                    const QString idText = attribute(r, "iconId", &hasId).left(12).toString();
                    bool idGood = false;
                    const int id = idText.toInt(&idGood);
                    if (!set.isEmpty() && idGood && id >= 0 && id <= 1000) {
                        filterColumn.kind = FilterColumn::Kind::Icon;
                        filterColumn.iconSet = set;
                        filterColumn.iconId = id;
                    } else {
                        // (no filter: every row shows; the attributes are written back as they were)
                        filterColumn.iconBad = true;
                        filterColumn.badIconSet = hasSet ? (set.isNull() ? QStringLiteral("") : set) : QString();
                        filterColumn.badIconId = hasId ? (idText.isNull() ? QStringLiteral("") : idText) : QString();
                    }
                }
            } else if (inFilterColumn && depth == 5) {
                if (isElement(r, "filter") && filterColumn.kind == FilterColumn::Kind::Values) {
                    // (what the listed values take is counted with the rest of what the sheet holds: a sheet whose filter lists more than the memory limit allows is not read)
                    const QStringView val = attribute(r, "val").left(1000);
                    if (!take(kSlotBytes + 2 * val.size() + 48)) {
                        ok = false;
                        break;
                    }
                    if (++filterValues <= kMaxFilterValues) filterColumn.values.append(val.toString());
                } else if (isElement(r, "dateGroupItem") && filterColumn.kind == FilterColumn::Kind::Values) {
                    if (!take(kSlotBytes + 64)) {
                        ok = false;
                        break;
                    }
                    if (++filterValues <= kMaxFilterValues) {
                        FilterColumn::DateGroup g;
                        const QStringView by = attribute(r, "dateTimeGrouping");
                        g.unit = by == QLatin1String("year") ? FilterColumn::DateGroup::Unit::Year : by == QLatin1String("month") ? FilterColumn::DateGroup::Unit::Month
                                 : by == QLatin1String("hour") ? FilterColumn::DateGroup::Unit::Hour : by == QLatin1String("minute") ? FilterColumn::DateGroup::Unit::Minute
                                 : by == QLatin1String("second") ? FilterColumn::DateGroup::Unit::Second : FilterColumn::DateGroup::Unit::Day;
                        g.year = attribute(r, "year").toInt();
                        g.month = attribute(r, "month").toInt();
                        g.day = attribute(r, "day").toInt();
                        g.hour = attribute(r, "hour").toInt();
                        g.minute = attribute(r, "minute").toInt();
                        g.second = attribute(r, "second").toInt();
                        filterColumn.dates.append(g);
                    }
                } else if (isElement(r, "customFilter") && filterColumn.kind == FilterColumn::Kind::Custom && filterColumn.conditions.size() < 2) {
                    FilterColumn::Condition c;
                    const QStringView op = attribute(r, "operator");
                    c.op = op == QLatin1String("notEqual") ? FilterColumn::Op::NotEqual : op == QLatin1String("greaterThan") ? FilterColumn::Op::Greater
                           : op == QLatin1String("greaterThanOrEqual") ? FilterColumn::Op::GreaterEqual : op == QLatin1String("lessThan") ? FilterColumn::Op::Less
                           : op == QLatin1String("lessThanOrEqual") ? FilterColumn::Op::LessEqual : FilterColumn::Op::Equal;
                    c.value = attribute(r, "val").left(255).toString();
                    filterColumn.conditions.append(c);
                }
            } else if (inExtension && depth == 4 && isElement(r, "dataValidations")) {
                inX14Rules = true;
            } else if (inX14Rules && depth == 5 && isElement(r, "dataValidation")) {
                inX14Rule = true;
                x14Rule = readRule(r);
                x14Rule.inExtension = true;
                x14Ranges.clear();
            } else if (inX14Rule && depth == 6 && (isElement(r, "formula1") || isElement(r, "formula2"))) {
                x14Which = isElement(r, "formula1") ? 1 : 2;   // (its text is in the element inside)
            } else if (inX14Rule && depth == 7 && isElement(r, "f")) {
                x14Text = x14Which == 1 ? &x14Rule.formula1 : &x14Rule.formula2;
            } else if (inX14Rule && depth == 6 && isElement(r, "sqref")) {
                x14Text = &x14Ranges;
            } else if (depth == 3 && isElement(r, "protectedRange")) {
                if (m_sheet.protection.editRanges.size() < kMaxEditRanges) {
                    EditRange range;
                    range.title = attribute(r, "name").toString().left(255);
                    range.sqref = attribute(r, "sqref").toString().left(4096);
                    range.securityDescriptor = attribute(r, "securityDescriptor").toString().left(4096);
                    range.password.legacy = attribute(r, "password").toString().left(16);
                    range.password.algorithm = attribute(r, "algorithmName").toString().left(32);
                    range.password.hash = attribute(r, "hashValue").toString().left(1024);
                    range.password.salt = attribute(r, "saltValue").toString().left(1024);
                    bool spinOk = false;
                    const qint64 spin = attribute(r, "spinCount").toString().toLongLong(&spinOk);
                    range.password.spin = spinOk ? spin : 0;
                    if (!range.sqref.isEmpty()) m_sheet.protection.editRanges.append(range);
                }
            } else if (depth == 3 && inMerge && isElement(r, "mergeCell")) {
                ok = startMerge(r);
            } else if (depth == 3 && inIgnored && isElement(r, "ignoredError")) {
                if (m_sheet.ignoredErrors.size() < 10000) {
                    IgnoredError ig;
                    for (const QString &part : attribute(r, "sqref").toString().split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                        CellRange range;
                        if (parseRangeRef(part, &range) && ig.ranges.size() < 64) ig.ranges.append(range);
                    }
                    static const struct { const char *name; quint16 bit; } names[] = {{"evalError", 1}, {"twoDigitTextYear", 2}, {"numberStoredAsText", 4}, {"formula", 8}, {"formulaRange", 16},
                                                                                       {"unlockedFormula", 32}, {"emptyCellReference", 64}, {"listDataValidation", 128}, {"calculatedColumn", 256}};
                    for (const auto &n : names) {
                        const QStringView v = attribute(r, n.name);
                        if (v == QLatin1String("1") || v == QLatin1String("true")) ig.kinds |= n.bit;
                    }
                    if (!ig.ranges.isEmpty() && ig.kinds) m_sheet.ignoredErrors.append(ig);
                }
            } else if (depth == 3 && inScenarios && isElement(r, "scenario")) {
                scenarioOpen = m_sheet.scenarios.list.size() < ScenarioList::kMaxScenarios;
                if (scenarioOpen) {
                    Scenario sc;
                    sc.name = attribute(r, "name").left(255).toString();
                    sc.user = attribute(r, "user").left(255).toString();
                    sc.comment = attribute(r, "comment").left(255).toString();
                    sc.locked = parseBool(attribute(r, "locked").toString());
                    sc.hidden = parseBool(attribute(r, "hidden").toString());
                    m_sheet.scenarios.list.append(sc);
                }
            } else if (depth == 4 && inScenarios && scenarioOpen && isElement(r, "inputCells")) {
                Scenario &sc = m_sheet.scenarios.list.last();
                if (sc.cells.size() < ScenarioList::kMaxCells) {
                    ScenarioCell c;
                    c.ref = attribute(r, "r").left(32).toString();
                    c.value = attribute(r, "val").left(32767).toString();
                    c.deleted = parseBool(attribute(r, "deleted").toString());
                    c.undone = parseBool(attribute(r, "undone").toString());
                    bool ok = false;
                    const int fmt = attribute(r, "numFmtId").toInt(&ok);
                    c.numFmtId = ok && fmt >= 0 ? fmt : -1;
                    if (!c.ref.isEmpty()) sc.cells.append(c);
                }
            } else if (depth == 3 && inLinks && isElement(r, "hyperlink")) {
                readLink(r, &m_sheet.links);
            } else if (depth == 3 && inValidations && isElement(r, "dataValidation")) {
                inRule = true;
                rule = readRule(r);
            } else if (depth == 4 && inRule && (isElement(r, "formula1") || isElement(r, "formula2"))) {
                ruleText = isElement(r, "formula1") ? &rule.formula1 : &rule.formula2;
            } else if (depth == 3 && inCond && isElement(r, "cfRule")) {
                inCondRule = true;
                condFormulas = 0;
                condRule = readCondRule(r);
                condRule.ranges = condRanges;
            } else if (inCondRule && depth == 4) {
                if (isElement(r, "formula")) condText = condFormulas++ == 0 ? &condRule.formula1 : &condRule.formula2;
                else if (isElement(r, "colorScale")) condRule.type = CondRule::Type::ColorScale;
                else if (isElement(r, "dataBar")) {
                    condRule.type = CondRule::Type::DataBar;
                    condRule.minLength = int(std::lround(boundedNumber(attribute(r, "minLength"), 0, 100, 10)));
                    condRule.maxLength = int(std::lround(boundedNumber(attribute(r, "maxLength"), 0, 100, 90)));
                    if (!attribute(r, "showValue").isEmpty()) condRule.showValue = parseBool(attribute(r, "showValue").toString());
                } else if (isElement(r, "iconSet")) {
                    condRule.type = CondRule::Type::IconSet;
                    condRule.iconSet = attribute(r, "iconSet").isEmpty() ? QStringLiteral("3TrafficLights1") : attribute(r, "iconSet").left(40).toString();
                    if (!attribute(r, "showValue").isEmpty()) condRule.showValue = parseBool(attribute(r, "showValue").toString());
                    condRule.reverse = parseBool(attribute(r, "reverse").toString());
                }
            } else if (inCondRule && depth == 5) {
                if (isElement(r, "cfvo") && condRule.values.size() < 8) {
                    CondValue v;
                    const QStringView type = attribute(r, "type");
                    v.type = type == QLatin1String("percent") ? CondValue::Type::Percent : type == QLatin1String("max") ? CondValue::Type::Max : type == QLatin1String("min") ? CondValue::Type::Min
                             : type == QLatin1String("formula") ? CondValue::Type::Formula : type == QLatin1String("percentile") ? CondValue::Type::Percentile : type == QLatin1String("autoMin") ? CondValue::Type::AutoMin
                             : type == QLatin1String("autoMax") ? CondValue::Type::AutoMax : CondValue::Type::Number;
                    v.value = attribute(r, "val").left(1000).toString();
                    v.gte = attribute(r, "gte").isEmpty() ? true : parseBool(attribute(r, "gte").toString());
                    condRule.values.append(v);
                } else if (isElement(r, "color") && condRule.colors.size() < 8) {
                    condRule.colors.append(colorOf(r));
                }
            } else if (inExtension && depth == 6 && isElement(r, "cfRule") && attribute(r, "type") == QLatin1String("dataBar")) {
                extensionBarId = attribute(r, "id").toString();
                extensionBar = CondRule();
                inExtensionBar = !extensionBarId.isEmpty();
            } else if (inExtensionBar && depth == 7 && isElement(r, "dataBar")) {
                extensionBar.minLength = int(std::lround(boundedNumber(attribute(r, "minLength"), 0, 100, 10)));
                extensionBar.maxLength = int(std::lround(boundedNumber(attribute(r, "maxLength"), 0, 100, 90)));
                extensionBar.gradient = attribute(r, "gradient").isEmpty() ? true : parseBool(attribute(r, "gradient").toString());
                extensionBar.border = parseBool(attribute(r, "border").toString());
                extensionBar.negativeSameColor = parseBool(attribute(r, "negativeBarColorSameAsPositive").toString());
                const QStringView axis = attribute(r, "axisPosition");
                extensionBar.axis = axis == QLatin1String("middle") ? CondRule::Axis::Middle : axis == QLatin1String("none") ? CondRule::Axis::None : CondRule::Axis::Automatic;
                extensionBar.rightToLeft = attribute(r, "direction") == QLatin1String("rightToLeft");
            } else if (inExtensionBar && depth == 8) {
                if (isElement(r, "negativeFillColor")) extensionBar.negativeColor = colorOf(r);
                else if (isElement(r, "borderColor")) extensionBar.borderColor = colorOf(r);
                else if (isElement(r, "negativeBorderColor")) extensionBar.negativeBorderColor = colorOf(r);
                else if (isElement(r, "axisColor")) extensionBar.axisColor = colorOf(r);
            } else if (inCondRule && depth == 6 && isElement(r, "id")) {
                condText = &condRule.extId;   // (the extension's x14:id of a data bar)
            } else if (depth == 3 && inCols && isElement(r, "col")) {
                ok = startColumns(r);
            } else if (depth == 3 && inSheetPr && isElement(r, "tabColor")) {
                m_sheet.tabColor = colorOf(r);
            } else if (depth == 3 && inSheetPr && isElement(r, "outlinePr")) {
                const QString below = attribute(r, "summaryBelow").toString().trimmed(), right = attribute(r, "summaryRight").toString().trimmed();
                m_sheet.format.summaryBelow = below.isEmpty() || parseBool(below);
                m_sheet.format.summaryRight = right.isEmpty() || parseBool(right);
                m_sheet.format.applyStyles = parseBool(attribute(r, "applyStyles").toString());
            } else if (depth == 3 && inSheetPr && isElement(r, "pageSetUpPr")) {
                readFitToPageAttributes(r.attributes(), &m_sheet.page);
            } else if (depth == 3 && inHeaderFooter) {
                hfText = headerFooterText(&m_sheet.page, r.name());
                if (hfText) hfText->clear();
            } else if (depth == 3 && inBreaks && isElement(r, "brk")) {
                readBreakAttributes(r.attributes(), inBreaks == 1, &m_sheet.page);
            } else if (depth == 3 && inViews && isElement(r, "sheetView")) {
                inView = true;
                startView(r);
            } else if (depth == 4 && inView && isElement(r, "pane")) {
                startPane(r);
            } else if (depth == 4 && inView && isElement(r, "selection")) {
                startSelection(r);
            } else if (depth == 3 && inData && isElement(r, "row")) {
                ok = startRow(XmlAttributes{r});
                if (ok && m_stop) break;
                inRow = ok;
            } else if (depth == 4 && inRow && isElement(r, "c")) {
                inCell = true;
                ok = startCell(r);
            } else if (depth == 5 && inCell) {
                if (isElement(r, "f")) {
                    inFormula = true;
                    ok = startFormula(XmlAttributes{r});
                } else if (isElement(r, "v")) {
                    inValue = true;
                    m_haveValue = true;
                    m_value.clear();
                } else if (isElement(r, "is")) {
                    inInline = true;
                    m_haveInline = true;
                    m_inline.clear();
                    m_inlineRuns.clear();
                    m_inRun = m_inRunProps = m_inlineOwnFont = false;
                }
            } else if (inInline && !phonetic) {
                // The text of an inline string is its <t> and the <t> of its runs, as in a shared string.
                if (isElement(r, "rPh") || isElement(r, "phoneticPr")) phonetic = depth;
                else if (m_limits.richText && depth == 6 && isElement(r, "r")) {
                    m_inRun = true;
                    m_haveRunProps = false;
                    m_runFont = FontSpec();
                    m_runStart = quint32(m_inline.size());
                } else if (m_inRun && depth == 7 && isElement(r, "rPr")) {
                    m_inRunProps = true;
                    m_haveRunProps = true;
                } else if (m_inRunProps && depth == 8) {
                    if (isElement(r, "b")) m_runFont.bold = flagOf(r);
                    else if (isElement(r, "i")) m_runFont.italic = flagOf(r);
                    else if (isElement(r, "strike")) m_runFont.strike = flagOf(r);
                    else if (isElement(r, "sz")) m_runFont.size = boundedNumber(attribute(r, "val"), 1, 409.5, 11);
                    else if (isElement(r, "rFont")) m_runFont.name = attribute(r, "val").left(kMaxFontNameChars).toString();
                    else if (isElement(r, "color")) m_runFont.color = colorOf(r);
                    else if (isElement(r, "u")) {
                        const QStringView v = attribute(r, "val");
                        m_runFont.underline = v == QLatin1String("none") ? Underline::None : v == QLatin1String("double") ? Underline::Double
                                              : v == QLatin1String("singleAccounting") ? Underline::SingleAccounting : v == QLatin1String("doubleAccounting") ? Underline::DoubleAccounting : Underline::Single;
                    } else if (isElement(r, "vertAlign")) {
                        const QStringView v = attribute(r, "val");
                        m_runFont.vertAlign = v == QLatin1String("superscript") ? 1 : v == QLatin1String("subscript") ? 2 : 0;
                    }
                }
                if (isElement(r, "t") && (depth == 6 || depth == 7)) inText = true;
            }
            break;
        case QXmlStreamReader::EndElement:
            if (inSpark) {
                spark.end(depth - 4);
                if (depth == 4) {
                    inSpark = false;
                    for (const SparklineGroup &g : std::as_const(spark.groups)) {
                        if (m_sheet.sparklineGroups.size() < kMaxSparklineGroups) m_sheet.sparklineGroups.append(g);
                        else spark.lossy = true;
                    }
                    spark.groups.clear();
                    if (spark.lossy) m_sheet.sparklinesLossy = true;
                    if (m_options.sparklineBudget) m_options.sparklineBudget->set(m_options.sparklineSheet, spark.charsUsed, spark.count);
                }
            }
            if (m_inRunProps && depth == 7) m_inRunProps = false;
            if (m_inRun && depth == 6 && !phonetic && isElement(r, "r")) {
                m_inRun = false;
                if (m_haveRunProps) m_inlineOwnFont = true;
                if (m_runCount < m_limits.richRuns) {
                    RichRun run;
                    run.start = m_runStart;
                    run.font = m_haveRunProps ? internRunFont(m_runFont) : RichRun::kCellFont;
                    m_inlineRuns.append(run);
                    ++m_runCount;
                }
            }
            if (phonetic == depth) phonetic = 0;
            if (x14Text && ((depth == 7 && isElement(r, "f")) || (depth == 6 && isElement(r, "sqref")))) {
                if (depth == 6) {
                    for (const QString &part : x14Ranges.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                        CellRange range;
                        if (parseRangeRef(part, &range) && x14Rule.ranges.size() < 64) x14Rule.ranges.append(range);
                    }
                }
                x14Text = nullptr;
            } else if (inX14Rule && depth == 5) {
                inX14Rule = false;
                m_sheet.validationsInExtension = true;
                if (!x14Rule.ranges.isEmpty() && m_sheet.validations.size() < kMaxValidations) m_sheet.validations.append(x14Rule);
                else if (!x14Rule.ranges.isEmpty()) notePastLimit();
            } else if (inX14Rules && depth == 4) {
                inX14Rules = false;
            } else if (inFilterColumn && depth == 3 && isElement(r, "filterColumn")) {
                inFilterColumn = false;
                // (a column the sheet does not have is not kept, nor is a second condition for one)
                if (!filterColumnBad && (filterColumn.kind != FilterColumn::Kind::None || filterColumn.hideButton || filterColumn.iconBad) && m_sheet.autoFilter.columns.size() < int(kMaxColumns) && !m_sheet.autoFilter.columnAt(filterColumn.column))
                    m_sheet.autoFilter.columns.append(filterColumn);
            } else if (inFilter && depth == 3 && isElement(r, "sortState")) {
                sortState += QStringLiteral("</sortState>");
            } else if (inFilter && depth == 2) {
                inFilter = false;
                m_sheet.autoFilter.sortState = sortState;
                inData = inMerge = inSheetPr = inViews = inCols = inValidations = inCond = inExtension = inLinks = false;
            } else if (depth == 5 && inCell) {
                if (inFormula && isElement(r, "f")) {
                    inFormula = false;
                    ok = endFormula();
                } else if (inValue && isElement(r, "v")) {
                    inValue = false;
                } else if (inInline && isElement(r, "is")) {
                    inInline = false;
                }
            } else if (inText && isElement(r, "t")) {
                inText = false;
            } else if (depth == 4 && inCell) {
                inCell = false;
                ok = endCell();
            } else if (condText && ((depth == 4 && inCondRule) || (depth == 6 && inCondRule))) {
                condText = nullptr;
            } else if (inExtensionBar && depth == 6 && isElement(r, "cfRule")) {
                extensionBars.insert(extensionBarId, extensionBar);
                inExtensionBar = false;
            } else if (depth == 3 && inCondRule) {
                inCondRule = false;
                if (m_sheet.conditionalFormats.size() < kMaxCondRules) {
                    if (condRule.type == CondRule::Type::DataBar && condRule.colors.isEmpty()) condRule.colors.append(ColorSpec::fromRgb(0x638EC6));
                    m_sheet.conditionalFormats.append(condRule);
                }
            } else if (depth == 4 && ruleText) {
                ruleText = nullptr;
            } else if (depth == 3 && inRule) {
                inRule = false;
                if (!rule.ranges.isEmpty() && m_sheet.validations.size() < kMaxValidations) m_sheet.validations.append(rule);
                else if (!rule.ranges.isEmpty()) notePastLimit();
            } else if (depth == 3 && inRow) {
                inRow = false;
            } else if (depth == 3 && inScenarios) {
                scenarioOpen = false;
            } else if (depth == 3 && inView) {
                inView = false;
                endView();
            } else if (depth == 3 && hfText) {
                hfText = nullptr;
            } else if (depth == 2) {
                inData = inMerge = inSheetPr = inViews = inCols = inValidations = inCond = inExtension = inLinks = false;
                inHeaderFooter = false;
                inIgnored = inScenarios = scenarioOpen = false;
                inBreaks = 0;
            }
            --depth;
            break;
        case QXmlStreamReader::Characters:
            if (inSpark) spark.text(r.text());
            if (x14Text) {
                if (x14Text->size() < m_limits.formulaChars) *x14Text += r.text();
            } else if (hfText) {
                const qsizetype room = kMaxHeaderFooterChars - hfText->size();
                if (room > 0) *hfText += r.text().left(room);
            } else if (condText) {
                if (condText->size() < m_limits.formulaChars) *condText += r.text();
            } else if (ruleText) {
                if (ruleText->size() < m_limits.formulaChars) *ruleText += r.text();
            } else if (inFormula) {
                m_formula += r.text();
                if (m_formula.size() > m_limits.formulaChars) ok = fail(QCoreApplication::translate("Sheet", "A formula is longer than any real file has."));
            } else if (inValue) {
                m_value += r.text();
                if (m_value.size() > m_limits.stringChars) ok = fail(QCoreApplication::translate("Sheet", "A string is longer than any real file has."));
            } else if (inText && !phonetic) {
                m_inline += r.text();
                if (m_inline.size() > m_limits.stringChars) ok = fail(QCoreApplication::translate("Sheet", "A string is longer than any real file has."));
            }
            break;
        default:
            break;
        }
        // (the parser has been given the start of the rows, or the end of a row, and no more: the plain rows that come next are scanned)
        if (inData && depth == 2 && !inRow && ok && !m_stop && src.feed.paused() && ((r.isStartElement() && isElement(r, "sheetData")) || (r.isEndElement() && isElement(r, "row")))) {
            if (scanRows(src, &nextReport) == Scan::Failed) ok = false;
        }
    }
    if (ok) {
        const QString why = src.problem();
        if (!why.isEmpty()) ok = fail(why);
        else if (!rootSeen) ok = fail(QCoreApplication::translate("Sheet", "The part is not a worksheet."));
    }
    // the rows kept as not the default are in order of their number (a file may list them in any order; the model's edits count on it)
    if (!std::is_sorted(m_sheet.rowSpecs.begin(), m_sheet.rowSpecs.end(), [](const RowSpec &a, const RowSpec &b) { return a.row < b.row; }))
        std::stable_sort(m_sheet.rowSpecs.begin(), m_sheet.rowSpecs.end(), [](const RowSpec &a, const RowSpec &b) { return a.row < b.row; });
    // a row that is hidden was hidden by hand, unless a filter that has conditions covers it (it was the filter that hid it)
    {
        const AutoFilter &f = m_sheet.autoFilter;
        const bool filtering = f.ref.valid && f.active();
        for (RowSpec &spec : m_sheet.rowSpecs) {
            spec.filtered = filtering && spec.hidden && spec.row > f.ref.row1 && spec.row <= f.ref.row2;
            spec.hand = spec.hidden && !spec.filtered;
        }
    }
    // a data bar takes what its extension says (the id ties them), and the rules are in the order of their priority
    for (CondRule &c : m_sheet.conditionalFormats) {
        if (c.type != CondRule::Type::DataBar || c.extId.trimmed().isEmpty()) continue;
        const auto found = extensionBars.constFind(c.extId.trimmed());
        if (found == extensionBars.constEnd()) continue;
        c.minLength = found->minLength;
        c.maxLength = found->maxLength;
        c.gradient = found->gradient;
        c.border = found->border;
        c.negativeSameColor = found->negativeSameColor;
        c.axis = found->axis;
        c.rightToLeft = found->rightToLeft;
        c.negativeColor = found->negativeColor;
        c.borderColor = found->borderColor;
        c.negativeBorderColor = found->negativeBorderColor;
        c.axisColor = found->axisColor;
    }
    std::stable_sort(m_sheet.conditionalFormats.begin(), m_sheet.conditionalFormats.end(), [](const CondRule &a, const CondRule &b) { return a.priority < b.priority; });
    m_sheet.stats.xmlBytes = src.guard.bytesPassed();
    m_sheet.stats.largestToken = src.guard.largestToken();
    m_sheet.stats.largestRead = src.guard.largestRead();
    m_sheet.stats.heldBytes = m_bytes;
    finish();
    return ok;
}

} // namespace

bool readSheetPart(QIODevice *in, const ReadOptions &options, Sheet *out)
{
    *out = Sheet();
    SheetReader reader(options, out);
    // The first screen of a sheet that was left scrolled down: the rows above the view are cut down before the parser sees them.
    if (options.screenRows > 0 && options.skipRows) {
        RowSkipDevice skip(in, options);
        const bool ok = reader.read(&skip);
        // (a failure of the part's own stream is the part's)
        if (!ok && out->error.isEmpty() && !in->errorString().isEmpty()) out->error = in->errorString();
        return ok;
    }
    return reader.read(in);
}

// ---- the workbook

namespace {
// The theme's colors in the order the styles count them: light 1 and dark 1, then light 2 and dark 2 (the other way round from the theme's own order), the accents, the hyperlinks.
constexpr Theme::Color kStyleThemeOrder[kThemeColors] = {Theme::Light1, Theme::Dark1, Theme::Light2, Theme::Dark2, Theme::Accent1, Theme::Accent2,
                                                         Theme::Accent3, Theme::Accent4, Theme::Accent5, Theme::Accent6, Theme::Hyperlink, Theme::FollowedHyperlink};
} // namespace

bool Workbook::open(const Package &package, QString *error, const Limits &limits)
{
    const bool readOldStorages = m_readOldStorages;   // (said before the open: it is not what the open resets)
    *this = Workbook();
    m_readOldStorages = readOldStorages;
    m_limits = limits;
    auto fail = [&](const QString &why) {
        *this = Workbook();
        if (error) *error = why;
        return false;
    };
    const QString main = package.mainPart();
    if (main.isEmpty() || !package.hasPart(main)) return fail(QCoreApplication::translate("Sheet", "The file has no workbook part."));
    if (main.endsWith(QLatin1String(".bin"), Qt::CaseInsensitive) || package.contentType(main).contains(QLatin1String("binary"), Qt::CaseInsensitive))
        return fail(QCoreApplication::translate("Sheet", "The workbook is in the binary format, which this program doesn't read."));
    {
        const auto device = package.openPart(main);
        QString why;
        if (!readWorkbookPart(device.get(), limits, &m_info, &why)) return fail(why);
    }
    // Each sheet has a part of its own. A workbook whose sheets share one would have it read again for each, and a few lines of it would be as much work
    // as there are sheets times the size of the part.
    QSet<QString> parts;
    for (SheetEntry &e : m_info.sheets) {
        const Relationship rel = package.relationship(main, e.relId);
        if (rel.id.isEmpty() || rel.external || !package.hasPart(rel.target)) continue;
        if (parts.contains(rel.target.toLower())) return fail(QCoreApplication::translate("Sheet", "Two sheets of the workbook share one part, which no real file has."));
        parts.insert(rel.target.toLower());
        e.part = rel.target;
        if (rel.type.endsWith(QLatin1String("/chartsheet"))) e.kind = SheetKind::Chartsheet;
        else if (rel.type.endsWith(QLatin1String("/dialogsheet"))) e.kind = SheetKind::Dialogsheet;
        else if (rel.type.endsWith(QLatin1String("acrosheet"))) e.kind = SheetKind::Macrosheet;
    }
    m_package = package;
    m_mainPart = main;
    prepareSheetList();
    m_info.trackedChanges = countXlsxRevisions(package, main);
    // (the macro project a copy is made through is read only by the workbook the copy step makes itself: a file a person opens that has such a part is read as any other, and the part is ignored)
    if (m_readOldStorages) {
        for (const Relationship &rel : package.relationshipsOfType(main, QStringLiteral("/oldStorages"))) {
            if (rel.external || !package.hasPart(rel.target)) continue;
            // (a part past the bound is not inflated; what it holds is held to the bounds of kept content again)
            const qint64 declared = package.partSize(rel.target);
            if (declared < 0 || declared > kMaxOldKeptBytes) break;
            m_oldKept = oldKeptFromBytes(package.part(rel.target), &m_oldKeptNotes);
            break;
        }
    }
    const QVector<Relationship> strings = package.relationshipsOfType(main, QStringLiteral("/sharedStrings"));
    for (const Relationship &rel : strings) {
        if (rel.external || !package.hasPart(rel.target)) continue;
        const auto device = package.openPart(rel.target);
        readSharedStrings(device.get(), limits, &m_shared, &m_sharedError);
        m_sharedPart = rel.target;
        m_sharedInFile = m_shared.strings.size();
        break;
    }
    // The styles: a part that is damaged keeps the formats read before the damage (stylesError says what it was) and the workbook open.
    const QVector<Relationship> styles = package.relationshipsOfType(main, QStringLiteral("/styles"));
    for (const Relationship &rel : styles) {
        if (rel.external || !package.hasPart(rel.target)) continue;
        const auto device = package.openPart(rel.target);
        readStyles(device.get(), limits, &m_styles, &m_stylesError);
        m_stylesPart = rel.target;
        m_formatsInFile = m_styles.formats.size();
        m_fontsInFile = m_styles.fonts.size();
        m_fillsInFile = m_styles.fills.size();
        m_bordersInFile = m_styles.borders.size();
        m_styleXfsInFile = m_styles.styleXfs.size();
        m_dxfsInFile = m_styles.dxfs.size();
        m_dxfFileCount = qint32(m_dxfsInFile);
        break;
    }
    // A file with no styles part (a workbook another program wrote with none, or an older one of ours) is read and drawn exactly as it always was; a save writes the part, from nothing, only when a format is added.
    m_stylesMissing = m_stylesPart.isEmpty();
    // The theme: the colors the styles name by place. A part that is missing or can't be read leaves the usual ones.
    const QVector<Relationship> themes = package.relationshipsOfType(main, QStringLiteral("/theme"));
    for (const Relationship &rel : themes) {
        if (rel.external || !package.hasPart(rel.target)) continue;
        Theme theme;
        // (a part that says it is more than a theme part may be is not inflated at all: the usual colors stay, and the file's own part is left as it is)
        const qint64 declared = package.partSize(rel.target);
        if (declared < 0 || declared > kMaxThemePartBytes) break;
        const QByteArray part = package.part(rel.target);
        if (part.size() > kMaxThemePartBytes || !readTheme(part, &theme)) break;
        for (int i = 0; i < kThemeColors; ++i)
            if (theme.colors[kStyleThemeOrder[i]].isValid()) m_styles.theme[i] = theme.colors[kStyleThemeOrder[i]].rgb() & 0xFFFFFF;
        m_styles.majorFont = theme.majorLatin;
        m_styles.minorFont = theme.minorLatin;
        m_themePartName = rel.target;
        m_themeMajorInFile = theme.majorLatin;
        m_themeMinorInFile = theme.minorLatin;
        // (kept whole, to be changed and written)
        m_themeXml = part;
        theme.xml.clear();
        m_theme = theme;
        break;
    }
    return true;
}

bool Workbook::openStream(const QByteArray &given, bool hasMacros, QString *error, const Limits &limits)
{
    *this = Workbook();
    m_limits = limits;
    m_limits.password.clear();
    m_limits.passwordNeed = nullptr;
    m_limits.usedDefaultPassword = nullptr;
    QByteArray stream = given;
    if (biffEncrypted(stream) && !passwordGate(limits, error, [&](const QString &password) { return decryptBiff(&stream, password, false); })) {
        *this = Workbook();
        return false;
    }
    const bool wasProtected = biffEncrypted(given);
    const auto xls = XlsBook::open(stream, hasMacros, limits, &m_info, &m_shared, &m_styles, error);
    if (!xls) {
        *this = Workbook();
        return false;
    }
    m_protected = wasProtected;
    m_xls = xls;
    nameBaseParts();
    return true;
}

void Workbook::nameBaseParts()
{
    // The workbook is saved as a package of XML parts that is written from what was read (see xlsxbase.h): its parts are named from the start, with the strings and cell formats it was
    // read with already in the file, so that what an edit adds goes after them.
    m_mainPart = baseMainPart();
    m_sharedPart = baseSharedStringsPart();
    m_stylesPart = baseStylesPart();
    for (int i = 0; i < m_info.sheets.size(); ++i) {
        m_info.sheets[i].part = baseSheetPart(i);
        m_info.sheets[i].relId = QStringLiteral("rId%1").arg(i + 1);
    }
    m_sharedInFile = m_shared.strings.size();
    m_formatsInFile = m_styles.formats.size();
    prepareSheetList();
}

// The list of sheets as the file has it is also the list as it is now: the names are the file's, and the tabs are in the file's order.
void Workbook::prepareSheetList()
{
    m_info.order.clear();
    m_info.fileOrder.clear();
    for (int i = 0; i < m_info.sheets.size(); ++i) {
        m_info.sheets[i].fileName = m_info.sheets[i].name;
        m_info.order.append(i);
        m_info.fileOrder.append(i);
    }
}

int Workbook::activeTabNow() const
{
    if (m_info.openSheet >= 0 && m_info.openSheet < m_info.sheets.size() && !m_info.sheets[m_info.openSheet].deleted && m_info.sheets[m_info.openSheet].state == SheetState::Visible) {
        const int at = int(m_info.order.indexOf(m_info.openSheet));
        if (at >= 0) return at;
    }
    const int place = m_info.activeTab >= 0 && m_info.activeTab < m_info.fileOrder.size() ? m_info.fileOrder[m_info.activeTab] : -1;
    if (place >= 0 && place < m_info.sheets.size() && !m_info.sheets[place].deleted && m_info.sheets[place].state == SheetState::Visible) {
        const int at = int(m_info.order.indexOf(place));
        if (at >= 0) return at;
    }
    for (int i = 0; i < m_info.order.size(); ++i)
        if (m_info.sheets[m_info.order[i]].state == SheetState::Visible) return i;
    return 0;
}

int Workbook::addSheetEntry(const QString &name, SheetState state, SheetKind kind)
{
    SheetEntry e;
    e.name = name;
    e.kind = kind;
    e.state = state;
    e.isNew = true;
    int id = 0;
    for (const SheetEntry &s : m_info.sheets) id = std::max(id, s.sheetId);
    e.sheetId = id + 1;
    m_info.sheets.append(e);
    return int(m_info.sheets.size() - 1);
}

void Workbook::removeLastSheetEntry()
{
    if (m_info.sheets.isEmpty()) return;
    const int last = int(m_info.sheets.size() - 1);
    m_info.order.removeAll(last);
    m_info.sheets.removeLast();
}

void Workbook::setSheetName(int sheet, const QString &name)
{
    if (sheet >= 0 && sheet < m_info.sheets.size()) m_info.sheets[sheet].name = name;
}

void Workbook::setSheetState(int sheet, SheetState state)
{
    if (sheet >= 0 && sheet < m_info.sheets.size()) m_info.sheets[sheet].state = state;
}

void Workbook::setSheetDeleted(int sheet, bool deleted)
{
    if (sheet >= 0 && sheet < m_info.sheets.size()) m_info.sheets[sheet].deleted = deleted;
}

namespace {

QString numberedPart(const QString &pattern, int n) { return pattern.arg(n); }

} // namespace

void Workbook::planSheetPart(int sheet)
{
    if (sheet < 0 || sheet >= m_info.sheets.size() || !m_info.sheets[sheet].part.isEmpty()) return;
    QSet<QString> taken;
    for (const SheetEntry &e : m_info.sheets) taken.insert(e.part.toLower());
    for (const QString &p : m_package.partNames()) taken.insert(p.toLower());
    int n = 1;
    const QString pattern = m_info.sheets[sheet].kind == SheetKind::Chartsheet ? QStringLiteral("/xl/chartsheets/sheet%1.xml") : QStringLiteral("/xl/worksheets/sheet%1.xml");
    while (taken.contains(numberedPart(pattern, n).toLower())) ++n;
    m_info.sheets[sheet].part = numberedPart(pattern, n);
    QSet<QString> ids;
    for (const Relationship &r : m_package.relationships(m_mainPart)) ids.insert(r.id.toLower());
    for (const SheetEntry &e : m_info.sheets) ids.insert(e.relId.toLower());
    int k = 1;
    if (isBinary()) {
        // (the package made from a workbook of the older form numbers its sheets, then the styles and the strings)
        int original = 0;
        while (original < m_info.sheets.size() && !m_info.sheets[original].isNew) ++original;
        k = original + 3;
    }
    while (ids.contains(QStringLiteral("rid%1").arg(k))) ++k;
    m_info.sheets[sheet].relId = QStringLiteral("rId%1").arg(k);
}

namespace {

QString tooLargeMessage() { return QCoreApplication::translate("jp::office::doc", "The file is larger than this program can open."); }

// Whether a compound file holds a macro project, by whether the streams a project has are there: one function for the two ways a file is opened.
bool holdsMacroProject(const std::function<bool(const QString &)> &hasStream)
{
    static const char *const paths[] = {"_VBA_PROJECT_CUR/VBA/dir", "_VBA_PROJECT_CUR/VBA/_VBA_PROJECT", "VBA/dir", "VBA/_VBA_PROJECT"};
    for (const char *path : paths)
        if (hasStream(QString::fromLatin1(path))) return true;
    return false;
}

// The first bytes of a text as UTF-8 (a text in UTF-16, which a byte order mark says, is read as the letters it holds, so that it is told apart as the same text in UTF-8 is).
QByteArray readableHead(const QByteArray &head)
{
    const bool little = head.startsWith("\xFF\xFE"), big = head.startsWith("\xFE\xFF");
    if (!little && !big) return head;
    QString text;
    for (qsizetype at = 2; at + 1 < head.size(); at += 2) {
        const quint8 a = quint8(head[at]), b = quint8(head[at + 1]);
        text += QChar(little ? quint16(a | (b << 8)) : quint16((a << 8) | b));
    }
    return text.toUtf8();
}

// What a file that is not a workbook of either kind says it is, from its first bytes, in words for the person: a page of the web or an XML spreadsheet saved with the name of a
// workbook (`ending` is the ending of the name it has, without the dot); empty if it says neither.
QString plainKindOfText(const QByteArray &bytes, const QString &ending = QStringLiteral("xls"))
{
    QByteArray head = readableHead(bytes.left(1024));
    if (head.startsWith("\xEF\xBB\xBF")) head.remove(0, 3);
    head = head.trimmed().toLower();
    if (head.isEmpty() || head[0] != '<') return QString();
    if (head.startsWith("<html") || head.startsWith("<!doctype html") || head.contains("<html"))
        return QCoreApplication::translate("Sheet", "This file is a web page that was saved with an .%1 name. This program can't open that kind of file yet.").arg(ending);
    if (head.contains("<workbook") && head.contains("spreadsheet"))
        return QCoreApplication::translate("Sheet", "This file is a spreadsheet written as plain text and saved with an .%1 name. This program can't open that kind of file yet.").arg(ending);
    return QString();
}

// Whether a file is text a person could read: some bytes in its first 16 KB, none of them a control character but tab and the line ends, and no zero byte (except in a text with a
// byte order mark of UTF-16, whose letters hold them).
bool looksLikePlainText(const QByteArray &file)
{
    const QByteArray head = file.left(16384);
    if (head.isEmpty()) return false;
    const bool wide = head.startsWith("\xFF\xFE") || head.startsWith("\xFE\xFF");
    if (wide) return true;
    for (const char c : head) {
        const quint8 b = quint8(c);
        if (b < 0x20 && b != '\t' && b != '\n' && b != '\r') return false;
        if (b == 0x7F) return false;
    }
    return true;
}

// What a file that is none of the kinds this program opens says it is, from its first bytes, in words for the person (never empty: a file nothing is known of is said to be that).
QString notAWorkbookMessage(const QByteArray &head, qint64 size)
{
    if (size == 0) return QCoreApplication::translate("Sheet", "The file is empty.");
    auto starts = [&](QByteArrayView magic) { return QByteArrayView(head).startsWith(magic); };
    if (starts("%PDF")) return QCoreApplication::translate("Sheet", "This file is a PDF document, not a workbook.");
    if (starts("\x89PNG") || starts("\xFF\xD8\xFF") || starts("GIF8") || starts(QByteArrayView("II*\0", 4)) || starts(QByteArrayView("MM\0*", 4)))
        return QCoreApplication::translate("Sheet", "This file is a picture, not a workbook.");
    if (starts("{\\rtf")) return QCoreApplication::translate("Sheet", "This file is a text document (.rtf), not a workbook.");
    return QCoreApplication::translate("Sheet", "This file is not a workbook: it does not start like any kind of file this program opens (.xlsx, .xlsm, .xls, .ods, .csv). It may be damaged, or have the wrong name.");
}

// A zip package that could not be read, said as what is wrong with it: no end to its list of parts (a copy cut short), the zip64 form, a way of packing it does not know, or damage. When the
// zip itself is fine, the package's own message stays.
QString damagedPackageMessage(const QByteArray &bytes, const QString &why)
{
    switch (jp::zipFault(bytes)) {
    case jp::ZipFault::NoEnd:
        return QCoreApplication::translate("Sheet", "The file is damaged: it starts like a zip package (.xlsx or .xlsm), but its contents can't be read. It may have been cut short when it was downloaded or copied. "
                                                    "If you have the original, copy it again.");
    case jp::ZipFault::Zip64:
        return QCoreApplication::translate("Sheet", "The file is a zip package in a format this program can't read yet (the zip64 form, for files over 4 GB or with more than 65,535 parts).");
    case jp::ZipFault::UnsupportedMethod:
        return QCoreApplication::translate("Sheet", "The file is a zip package with a part packed in a way this program can't read yet.");
    case jp::ZipFault::Damaged:
        return QCoreApplication::translate("Sheet", "The file is damaged: the list of parts in this zip package is broken, or a part is not all there.");
    case jp::ZipFault::None:
        break;
    }
    return why;
}

// A package that is not a workbook, by what its main part is: a text document or a presentation (also with macros), named so; else empty.
QString otherPackageMessage(const Package &package)
{
    const QString type = package.contentType(package.mainPart());
    if (type.contains(QLatin1String("wordprocessingml"))) {
        const bool macros = type.contains(QLatin1String("macroEnabled"), Qt::CaseInsensitive);
        return macros ? QCoreApplication::translate("Sheet", "This file is a text document with macros (.docm), not a workbook.") : QCoreApplication::translate("Sheet", "This file is a text document (.docx), not a workbook.");
    }
    if (type.contains(QLatin1String("presentationml"))) {
        const bool macros = type.contains(QLatin1String("macroEnabled"), Qt::CaseInsensitive);
        return macros ? QCoreApplication::translate("Sheet", "This file is a presentation with macros (.pptm), not a workbook.") : QCoreApplication::translate("Sheet", "This file is a presentation (.pptx), not a workbook.");
    }
    // (the macro-enabled forms of both name themselves by the program and not by the markup: ms-word and ms-powerpoint)
    if (type.contains(QLatin1String("ms-word"), Qt::CaseInsensitive)) return QCoreApplication::translate("Sheet", "This file is a text document with macros (.docm), not a workbook.");
    if (type.contains(QLatin1String("ms-powerpoint"), Qt::CaseInsensitive)) return QCoreApplication::translate("Sheet", "This file is a presentation with macros (.pptm), not a workbook.");
    return QString();
}

} // namespace

bool Workbook::openBinary(const QByteArray &file, QString *error, const Limits &limits)
{
    PasswordNeed need = PasswordNeed::None;
    bool usedDefault = false;
    Limits mine = limits;
    mine.passwordNeed = &need;
    mine.usedDefaultPassword = &usedDefault;
    const bool ok = openBinaryWith(file, error, mine);
    if (ok && m_protected) m_fileDigest = QCryptographicHash::hash(file, QCryptographicHash::Sha256);
    m_limits.password.clear();
    m_limits.passwordNeed = nullptr;
    m_limits.usedDefaultPassword = nullptr;
    m_passwordNeed = need;
    m_defaultPassword = ok && usedDefault;
    return ok;
}

bool Workbook::openBinaryWith(const QByteArray &file, QString *error, const Limits &limits)
{
    if (file.size() > limits.fileBytes) {
        if (error) *error = tooLargeMessage();
        return false;
    }
    if (!startsCompoundFile(file)) {
        // (a stream with no container: the forms before BIFF5, which says so; or not a workbook of this kind at all)
        const bool stream = file.size() >= 4 && quint8(file[0]) == 0x09 && (quint8(file[1]) == 0x00 || quint8(file[1]) == 0x02 || quint8(file[1]) == 0x04 || quint8(file[1]) == 0x08);
        // (a web page saved with a name of a workbook: its tables are the sheets)
        if (!stream && (wml::looksLikeHtml(file) || file.left(1024).toLower().contains("<html"))) return openHtml(file, QString(), error, limits);
        if (!stream) {
            const QString kind = plainKindOfText(file);
            if (!kind.isEmpty()) {
                if (error) *error = kind;
                return false;
            }
        }
        return openStream(file, false, error, limits);
    }
    jp::cfb::File container;
    QString why;
    if (!jp::cfb::read(file, &container, &why)) {
        if (error) *error = QCoreApplication::translate("Sheet", "The file is damaged: %1").arg(why);
        return false;
    }
    QByteArray stream = container.stream(QStringLiteral("Workbook"));
    if (stream.isEmpty()) stream = container.stream(QStringLiteral("Book"));
    if (stream.isEmpty()) {
        // (a workbook that is there and can't be read is damaged; the file that has none is another thing)
        const bool there = container.find(QStringLiteral("Workbook")) >= 0 || container.find(QStringLiteral("Book")) >= 0;
        const QByteArray info = container.stream(QStringLiteral("EncryptionInfo"));
        if (!info.isEmpty()) return openProtectedPackage(info, container.stream(QStringLiteral("EncryptedPackage")), error, limits);
        if (error) *error = there ? QCoreApplication::translate("Sheet", "The file is damaged: the workbook in it can't be read.")
                                  : QCoreApplication::translate("Sheet", "This file is a compound file, but it has no workbook in it.");
        return false;
    }
    const bool macros = holdsMacroProject([&](const QString &path) { return !container.stream(path).isEmpty(); });
    if (!openStream(stream, macros, error, limits)) return false;
    m_oldKept = keepOldStorages(container, &m_oldKeptNotes);
    // (the stream of the change history of a shared workbook is not read; it is held as bytes, to be written in a copy that is an .xls again)
    if (container.find(QString::fromLatin1(kXlsRevisionStream)) >= 0) holdRevisionLog(container.stream(QString::fromLatin1(kXlsRevisionStream)));
    keepOldObjects(container);
    settleCodeNames();
    return true;
}

// The embedded objects of the container: a storage that a picture of a sheet shows (its object record names it) is taken out as a file of its own, to be an object of the sheet; each one that cannot be (no
// program ID, past a bound, or the object core's budget) is counted, and so is every storage that no picture names, every link, the controls stream, and each link or control the object records name.
void Workbook::keepOldObjects(const jp::cfb::File &container)
{
    if (!m_xls || container.entries.isEmpty()) return;
    QHash<quint32, int> storageOf;   // by number: the first storage of that name
    qint64 stored = 0, others = m_xls->otherObjects();
    for (int c : container.entries[0].children) {
        const QString &name = container.entries[c].name;
        if (const qint64 key = objectStorageKey(name); key >= 0 && container.entries[c].type == jp::cfb::Entry::Storage) {
            ++stored;
            if (!storageOf.contains(quint32(key))) storageOf.insert(quint32(key), c);
        } else if (isLinkedObjectName(name) || (isControlsStreamName(name) && !container.entries[c].data.isEmpty())) {
            ++others;
        }
    }
    auto carried = std::make_shared<XlsOleStorages>();
    // (the one budget of the objects: what the window will hold of each (its bytes and the picture it keeps) is counted here, as the window counts it, so that every object carried is one the window holds,
    // and every one over the budget is counted with the others that are only named)
    ole::ObjectBudget budget;
    for (const XlsBook::EmbeddedRef &want : m_xls->embeddedObjects()) {
        const auto at = storageOf.constFind(want.key);
        if (at == storageOf.constEnd() || carried->contains(want.key)) continue;
        const OldObject object = oldObjectOf(container, *at);
        // (the program ID is the one the object's own CompObj stream gives; the class name the object record has is the kind's short name, "Document" for one, and is never written as an ID: an object whose
        // stream gives none is not carried, and is counted with the others that are only named)
        const QString &progId = object.progId;
        if (object.bytes.isEmpty() || progId.isEmpty()) continue;
        const QByteArray png = xlsObjectPreviewPng(want.picture);
        const QByteArray &picture = png.isEmpty() ? want.picture.bytes : png;
        const std::optional<ole::EmbeddedObject> kept = ole::keepObject(progId, object.bytes, picture, 0, 0, budget);
        if (!kept) continue;
        if (kept->previewPng.isEmpty() && !picture.isEmpty()) budget.admit(0, picture.size());   // (the file's own picture is kept beside it, as the window keeps it)
        carried->insert(want.key, XlsOleStorage{object.bytes, progId});
    }
    m_oldObjects = int(std::min<qint64>(std::max<qint64>(0, stored - qint64(carried->size())) + others, 0x7fffffff));
    if (!carried->isEmpty()) m_oleStorages = carried;
}

bool Workbook::openProtectedPackage(const QByteArray &info, const QByteArray &package, QString *error, const Limits &limits)
{
    QByteArray zip;
    if (!passwordGate(limits, error, [&](const QString &password) { return office::decryptPackage(info, package, password, limits.fileBytes, false, &zip, limits.cancelled); })) return false;
    const bool ok = openPackageBytes(zip, error, limits);
    if (ok) m_protected = true;
    return ok;
}

bool Workbook::openFile(const QString &path, QString *error, const Limits &limits)
{
    PasswordNeed need = PasswordNeed::None;
    bool usedDefault = false;
    Limits mine = limits;
    mine.passwordNeed = &need;
    mine.usedDefaultPassword = &usedDefault;
    const bool ok = openFileWith(path, error, mine);
    m_limits.password.clear();
    m_limits.passwordNeed = nullptr;
    m_limits.usedDefaultPassword = nullptr;
    m_passwordNeed = need;
    m_defaultPassword = ok && usedDefault;
    return ok;
}

bool Workbook::openApproved(const QString &place, QString *error, const Limits &limits)
{
    QFile file;
    QString why;
    if (!jp::openApprovedFile(place, &file, &why)) {
        if (error) *error = why;
        return false;
    }
    if (file.size() > limits.fileBytes) {
        if (error) *error = tooLargeMessage();
        return false;
    }
    QByteArray all;
    all.reserve(qsizetype(file.size()));   // (the size is checked above: the copy made at each doubling is not held beside the bytes)
    while (!file.atEnd()) {
        const QByteArray piece = file.read(1 << 20);   // (as a file is read by name: the stop is asked of by what is read from it, not before)
        if (piece.isEmpty()) break;
        if (all.size() + piece.size() > limits.fileBytes) {
            if (error) *error = tooLargeMessage();
            return false;
        }
        all += piece;
    }
    file.close();
    return openBytes(all, place, error, limits);
}

bool Workbook::openBytes(const QByteArray &all, const QString &place, QString *error, const Limits &limits)
{
    if (all.size() > limits.fileBytes) {
        if (error) *error = tooLargeMessage();
        return false;
    }
    PasswordNeed need = PasswordNeed::None;
    bool usedDefault = false;
    Limits mine = limits;
    mine.passwordNeed = &need;
    mine.usedDefaultPassword = &usedDefault;
    const bool ok = openHeldWith(all, place, error, mine);
    m_limits.password.clear();
    m_limits.passwordNeed = nullptr;
    m_limits.usedDefaultPassword = nullptr;
    m_passwordNeed = need;
    m_defaultPassword = ok && usedDefault;
    return ok;
}

namespace {
// The kind of reader a file's first 16 KB and its name pick: the one decision that opening a file by name, opening bytes already read, and the question of whether a file is read as delimited text all share.
enum class ContentKind { Binary, Zip, FlatOpenDocument, Delimited, Html, Other };

ContentKind contentKindOf(const QByteArray &head, const QString &path)
{
    // (a stream with no container: the forms before BIFF5, and a bare BIFF8 or BIFF5 stream, begin with the record of the start of a workbook)
    const bool raw = head.size() >= 4 && quint8(head[0]) == 0x09 && (quint8(head[1]) == 0x00 || quint8(head[1]) == 0x02 || quint8(head[1]) == 0x04 || quint8(head[1]) == 0x08);
    if (startsCompoundFile(head) || raw) return ContentKind::Binary;
    // (a package begins with the signature of its first entry, or of an empty package's end; text that merely begins with the letters PK is not one)
    if (head.startsWith(QByteArrayView("PK\x03\x04", 4)) || head.startsWith(QByteArrayView("PK\x05\x06", 4)) || head.startsWith(QByteArrayView("PK\x07\x08", 4))) return ContentKind::Zip;
    // (an OpenDocument spreadsheet in its flat XML form, or a text file of delimited values by its name)
    if (looksLikeFlatOpenDocument(head)) return ContentKind::FlatOpenDocument;
    if (isDelimitedName(path)) return ContentKind::Delimited;
    return isHtmlName(path) ? ContentKind::Html : ContentKind::Other;
}
} // namespace

bool readsAsDelimitedText(const QByteArray &all, const QString &path) { return contentKindOf(all.left(16384), path) == ContentKind::Delimited; }

// What openFileWith does with a file, for the bytes of one that is already read (the name is only for what its ending says).
bool Workbook::openHeldWith(const QByteArray &all, const QString &path, QString *error, const Limits &limits)
{
    const QByteArray head = all.left(16384);
    if (contentKindOf(head, path) == ContentKind::Binary) {
        const bool ok = openBinaryWith(all, error, limits);
        if (ok && m_protected) m_fileDigest = QCryptographicHash::hash(all, QCryptographicHash::Sha256);
        return ok;
    }
    return openByContent(head, all.size(), [&all](QByteArray *bytes) {
        *bytes = all;
        return true;
    }, path, error, limits);
}

// A file that is protected with a password, whole: its bytes are read once, and the digest that tells later whether another program changed the file is of those same bytes.
bool Workbook::openProtectedFile(const QString &path, QString *error, const Limits &limits)
{
    QByteArray bytes;
    if (!readWholeFile(path, &bytes, error, limits.fileBytes)) return false;
    const bool ok = openBinaryWith(bytes, error, limits);
    if (ok && m_protected) m_fileDigest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
    return ok;
}

bool Workbook::openFileWith(const QString &path, QString *error, const Limits &limits)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    // (a file past the limit is refused before any of it is read)
    if (file.size() > limits.fileBytes) {
        if (error) *error = tooLargeMessage();
        return false;
    }
    const QByteArray head = file.read(16384);
    file.close();
    // (a stream with no container: the forms before BIFF5, and a bare BIFF8 or BIFF5 stream, begin with the record of the start of a workbook)
    const bool raw = head.size() >= 4 && quint8(head[0]) == 0x09 && (quint8(head[1]) == 0x00 || quint8(head[1]) == 0x02 || quint8(head[1]) == 0x04 || quint8(head[1]) == 0x08);
    if (startsCompoundFile(head)) {
        QString why, whyBook;
        QByteArray stream = jp::cfb::readStream(path, QStringLiteral("Workbook"), &why);
        if (stream.isEmpty()) stream = jp::cfb::readStream(path, QStringLiteral("Book"), &whyBook);
        if (stream.isEmpty() && why.startsWith(QLatin1String("no stream")) && whyBook.startsWith(QLatin1String("no stream"))) {
            // (a package protected with a password: the stream that says how, and the one that holds the package)
            if (!jp::cfb::readStream(path, QStringLiteral("EncryptionInfo")).isEmpty()) return openProtectedFile(path, error, limits);
        }
        if (stream.isEmpty()) {
            if (error) {
                const bool workbookMissing = why.startsWith(QLatin1String("no stream")), bookMissing = whyBook.startsWith(QLatin1String("no stream"));
                if (workbookMissing && bookMissing)
                    *error = QCoreApplication::translate("Sheet", "This file is a compound file, but it has no workbook in it.");
                else {
                    // (one of them is there and can't be read: with no reason given, it is still damaged)
                    const QString reason = !workbookMissing ? why : whyBook;
                    *error = reason.isEmpty() ? QCoreApplication::translate("Sheet", "The file is damaged: the workbook in it can't be read.") : QCoreApplication::translate("Sheet", "The file is damaged: %1").arg(reason);
                }
            }
            return false;
        }
        if (biffEncrypted(stream)) return openProtectedFile(path, error, limits);
        const bool macros = holdsMacroProject([&](const QString &stream) { return !jp::cfb::readStream(path, stream).isEmpty(); });
        if (!openStream(stream, macros, error, limits)) return false;
        // (the container is read whole only when its directory names the storage that is kept)
        const QStringList names = jp::cfb::rootNames(path);
        // (what the directory names: storages of embedded objects, links, and the controls stream; the ones no picture shows are only counted)
        // (a controls stream with nothing in it holds no control: it is read, as the stream is when the file is read whole)
        const auto isCounted = [&path](const QString &n) { return isObjectStorageName(n) || isLinkedObjectName(n) || (isControlsStreamName(n) && !jp::cfb::readStream(path, n).isEmpty()); };
        m_oldObjects = int(std::count_if(names.begin(), names.end(), isCounted) + std::min<qint64>(m_xls->otherObjects(), 0x7fffff));
        for (const QString &name : names)
            if (name.compare(QString::fromLatin1(kXlsRevisionStream), Qt::CaseInsensitive) == 0) {
                holdRevisionLog(jp::cfb::readStream(path, name));
                break;
            }
        // (the container is read whole when the storage that is kept is there, or when a picture shows an embedded object that is)
        const bool objects = !m_xls->embeddedObjects().isEmpty() && std::any_of(names.begin(), names.end(), isObjectStorageName);
        if (objects || std::any_of(names.begin(), names.end(), isKeptStorageName)) {
            QFile whole(path);
            QByteArray bytes;
            jp::cfb::File container;
            if (whole.open(QIODevice::ReadOnly) && (bytes = whole.readAll()).size() <= limits.fileBytes && jp::cfb::read(bytes, &container, nullptr)) {
                if (std::any_of(names.begin(), names.end(), isKeptStorageName)) m_oldKept = keepOldStorages(container, &m_oldKeptNotes);
                if (objects) keepOldObjects(container);
            }
        }
        settleCodeNames();
        return true;
    }
    if (raw) {
        QByteArray whole;
        if (!readWholeFile(path, &whole, error, limits.fileBytes)) return false;
        return openStream(whole, false, error, limits);
    }
    return openByContent(head, QFileInfo(path).size(), [&](QByteArray *bytes) { return readWholeFile(path, bytes, error, limits.fileBytes); }, path, error, limits);
}

// What comes of a file that is neither a compound file nor a bare stream, for opening by its first bytes: the one body behind opening a file by name and opening one already read. `whole` brings all of its
// bytes (only when they are needed); `size` is the file's size, for what is said of a file nothing is known of.
bool Workbook::openByContent(const QByteArray &head, qint64 size, const std::function<bool(QByteArray *)> &whole, const QString &path, QString *error, const Limits &limits)
{
    const ContentKind kind = contentKindOf(head, path);
    const bool zip = kind == ContentKind::Zip;
    if (!zip) {
        const bool flat = kind == ContentKind::FlatOpenDocument;
        if (flat || kind == ContentKind::Delimited || kind == ContentKind::Html) {
            QByteArray text;
            if (!whole(&text)) return false;
            if (kind == ContentKind::Html) return openHtml(text, path, error, limits);
            return flat ? openOpenDocument(text, true, error, limits) : openDelimited(text, path, error, limits);
        }
        // (a web page, or text, saved with an .xls name is opened as what it is: its tables are the sheets, or its lines are the rows; a spreadsheet written as XML is told apart and refused)
        if (QFileInfo(path).suffix().compare(QLatin1String("xls"), Qt::CaseInsensitive) == 0) {
            const QByteArray readable = readableHead(head);
            const bool page = wml::looksLikeHtml(readable) || readable.left(1024).toLower().contains("<html");
            if (page || (plainKindOfText(head).isEmpty() && looksLikePlainText(head))) {
                QByteArray text;
                if (!whole(&text)) return false;
                return page ? openHtml(readableHead(text), path, error, limits) : openDelimited(text, path, error, limits);
            }
        }
        const QString ending = QFileInfo(path).suffix().toLower();
        const QString kind = plainKindOfText(head, ending.isEmpty() ? QStringLiteral("xls") : ending);
        if (!kind.isEmpty()) {
            if (error) *error = kind;
            return false;
        }
        // (nothing is known of it: it is said to be what it looks like, and not a damaged workbook)
        if (error) *error = notAWorkbookMessage(head, size);
        return false;
    }
    QByteArray bytes;
    if (!whole(&bytes)) return false;
    if (zip && looksLikeOpenDocumentZip(bytes)) {
        const bool ok = openOpenDocument(bytes, false, error, limits);
        if (ok && m_protected) m_fileDigest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);   // (of the very bytes that were read)
        return ok;
    }
    return openPackageBytes(bytes, error, limits);
}

bool Workbook::openPackageBytes(const QByteArray &bytes, QString *error, const Limits &limits)
{
    Package package;
    QString why;
    if (!package.readLazy(bytes, &why)) {
        if (error) *error = damagedPackageMessage(bytes, why);
        return false;
    }
    if (!open(package, &why, limits)) {
        if (error) *error = otherPackageMessage(package).isEmpty() ? why : otherPackageMessage(package);
        return false;
    }
    return true;
}

QString Workbook::pivotsNotHeldNote() const
{
    if (m_xls || !m_foreign) return QString();
    bool least = false;
    if (m_foreign->pivotTotal(&least) <= 0) return QString();
    pivots();
    return m_pivotNote;
}

std::shared_ptr<const KeptHistory> Workbook::keptHistory() const { return m_history ? m_history : (m_foreign ? m_foreign->keptHistory() : nullptr); }

// Whether a chart part names a surface plot: the element of a flat or wireframe surface (surfaceChart) or of a 3-D one (surface3DChart), in any prefix.
static bool isSurfaceChartPart(const QByteArray &xml)
{
    static const QRegularExpression plot(QStringLiteral("<(?:[A-Za-z_][\\w.-]*:)?surface(?:3D)?Chart[\\s>/]"));
    return plot.match(QString::fromUtf8(xml)).hasMatch();
}

QVector<KeptPartInfo> Workbook::keptPartInfos() const
{
    QVector<KeptPartInfo> out;
    const QStringList names = m_package.partNames();
    out.reserve(names.size() + 1);
    for (const QString &name : names) out.push_back({name, m_package.contentType(name), m_package.partSize(name)});
    // (the macro project of an older workbook is bytes in a compound file: its streams' sizes)
    if (m_oldKept && m_oldKept->hasProject()) {
        qint64 bytes = 0;
        for (const jp::cfb::Entry &e : m_oldKept->tree.entries) bytes += e.data.size();
        out.push_back({QString::fromLatin1(kOldProjectStorage), QStringLiteral("application/vnd.ms-office.vbaProject"), bytes});
    }
    return out;
}

bool Workbook::hasSurfaceCharts() const
{
    if (m_xls) return m_xls->surfaceCharts();
    if (m_surfaceScan < 0) {
        // (the chart parts of the package, up to the number of charts a workbook may hold, each up to the size of a chart part: the rest are not drawn either)
        static const QRegularExpression chartPart(QStringLiteral("/charts/chart\\d*\\.xml$"), QRegularExpression::CaseInsensitiveOption);
        const Package &pkg = objectPackage();
        int looked = 0;
        m_surfaceScan = 0;
        for (const QString &name : pkg.partNames()) {
            if (!chartPart.match(name).hasMatch() || pkg.partSize(name) > kMostChartPartBytes) continue;
            if (++looked > kMostChartsInFile) break;
            if (isSurfaceChartPart(pkg.part(name))) {
                m_surfaceScan = 1;
                break;
            }
        }
    }
    return m_surfaceScan > 0;
}

QStringList Workbook::skippedFeatures() const
{
    if (!m_xls) {
        if (!m_foreign) return m_tableNotes;
        QStringList out = m_foreign->skipped();
        bool least = false;
        if (m_foreign->pivotTotal(&least) > 0) {
            pivots();
            if (!m_pivotNote.isEmpty()) out << m_pivotNote;
        }
        return out;
    }
    QStringList out = m_xls->skipped();
    // (the macros are kept as bytes unless the project is over a bound or has not the streams of a project; then they are said not to be)
    if (!m_oldKept || !m_oldKept->hasProject())
        for (QString &item : out)
            if (item == QCoreApplication::translate("Sheet", "macros")) item = macrosNotKeptText();
    // (the objects are only named: their storages are not kept)
    if (m_oldObjects > 0) out << QCoreApplication::translate("Sheet", "embedded objects");
    out << m_oldKeptNotes;
    if (m_info.trackedChanges.any()) out << trackedChangesNotKeptText();
    out.removeDuplicates();
    return out;
}

// The change history of a shared workbook read from the older form: only that it is there is known (it is counted as left out), and its stream is held as it came, unless it is past a limit.
void Workbook::holdRevisionLog(const QByteArray &stream)
{
    m_info.trackedChanges.leftOut = true;
    auto h = std::make_shared<KeptHistory>();
    h->source = KeptHistory::Source::Xls;
    if (stream.size() > trackedLogByteLimit()) h->tooBig = true;
    else h->xlsLog = stream;
    h->allTables = true;
    h->sheets = sheetNamesOf(m_info);
    m_history = h;
}

// The code names of the workbook and its sheets that a workbook read from the older form has are those of the macro project: without one that is kept they are not held (no copy writes them).
void Workbook::settleCodeNames()
{
    if (m_oldKept && m_oldKept->hasProject()) return;
    m_info.codeName.clear();
}

QStringList Workbook::changedFeatures() const { return m_foreign ? m_foreign->changed() : QStringList(); }

int Workbook::importedChartCount(int sheet) const { return m_xls ? m_xls->chartCount(sheet) : 0; }

bool Workbook::hasImportedPictures(int sheet) const { return m_xls && m_xls->hasPictures(sheet); }
qint64 Workbook::oldTextBoxCharsDecoded() const { return m_xls ? m_xls->textBoxCharsDecoded() : 0; }

std::vector<ExternalLinkInfo> Workbook::convertedLinks() const
{
    if (m_xls) return m_xls->links();
    std::vector<ExternalLinkInfo> out;
    if (m_foreign)
        for (const QString &target : m_foreign->externalTargets()) out.push_back({target, QStringList()});
    return out;
}

office::PackageProps Workbook::documentProperties() const
{
    if (m_foreign && !m_package.hasPart(QStringLiteral("/docProps/core.xml"))) return m_foreign->properties();
    return readPackageProps(m_package);
}

QString Workbook::convertedKind() const { return m_xls ? QStringLiteral(".xls") : m_foreign ? m_foreign->kind() : QString(); }

// ---- changes

qint32 Workbook::addSharedString(const QString &text)
{
    const auto found = m_sharedAddedAt.constFind(text);
    if (found != m_sharedAddedAt.constEnd()) return found.value();
    const qint32 at = qint32(m_shared.strings.size());
    m_shared.strings.append(text);
    m_shared.chars += text.size();
    m_sharedAdded.append(text);
    m_sharedAddedAt.insert(text, at);
    return at;
}

int Workbook::numberFormatId(const QString &code)
{
    for (int id = 0; id <= 58; ++id)
        if (jp::calc::builtinFormatCode(id) == code) return id;
    int highest = 163;
    for (auto it = m_styles.numFmts.constBegin(); it != m_styles.numFmts.constEnd(); ++it) {
        if (it.value() == code) return it.key();
        highest = std::max(highest, it.key());
    }
    const int id = highest + 1;
    m_styles.numFmts.insert(id, code);
    m_styles.chars += code.size();
    m_numFmtsAdded.append({id, code});
    return id;
}

namespace {

quint64 hashOf(const CellFormat &f)
{
    quint64 h = 1469598103934665603ull;
    auto mix = [&h](quint64 v) { h = (h ^ v) * 1099511628211ull; };
    mix(quint64(quint32(f.numFmtId)));
    mix(f.font);
    mix(f.fill);
    mix(f.border);
    mix(quint64(f.horizontal) | quint64(f.vertical) << 8 | quint64(f.wrap) << 16 | quint64(f.shrink) << 17 | quint64(f.locked) << 18 | quint64(f.formulaHidden) << 19 | quint64(f.quotePrefix) << 20
        | quint64(f.indent) << 24 | quint64(f.rotation) << 32 | quint64(f.readingOrder) << 40);
    mix(f.xfId);
    mix(f.parent);
    mix(f.isStyle);
    mix(quint64(qHash(f.language)) | quint64(f.noProof) << 32);
    return h;
}

constexpr qint64 kMaxFontsMade = 100000, kMaxFillsMade = 100000, kMaxBordersMade = 100000, kMaxStylesMade = 100000;

} // namespace

namespace {

quint64 mixed(quint64 h, quint64 v) { return (h ^ v) * 1099511628211ull; }

quint64 hashOf(const ColorSpec &c)
{
    quint64 h = mixed(1469598103934665603ull, quint64(c.kind));
    switch (c.kind) {
    case ColorSpec::Kind::Rgb: return mixed(h, c.rgb);
    case ColorSpec::Kind::Theme: {
        const double tint = c.tint == 0 ? 0.0 : c.tint;   // (-0 and 0 are equal)
        quint64 bits = 0;
        std::memcpy(&bits, &tint, sizeof(bits));
        return mixed(mixed(h, quint64(quint32(c.index))), bits);
    }
    case ColorSpec::Kind::Indexed: return mixed(h, quint64(quint32(c.index)));
    default: return h;
    }
}

quint64 hashOf(const FontSpec &f)
{
    quint64 h = mixed(1469598103934665603ull, quint64(qHash(f.name)));
    quint64 bits = 0;
    const double size = f.size == 0 ? 0.0 : f.size;
    std::memcpy(&bits, &size, sizeof(bits));
    h = mixed(h, bits);
    h = mixed(h, quint64(f.bold) | quint64(f.italic) << 1 | quint64(f.strike) << 2 | quint64(f.underline) << 8 | quint64(f.vertAlign) << 16);
    h = mixed(h, hashOf(f.color));
    h = mixed(h, quint64(quint32(f.family)) | quint64(quint32(f.charset)) << 32);
    return mixed(h, quint64(qHash(f.scheme)));
}

quint64 hashOf(const FillSpec &f)
{
    quint64 h = mixed(1469598103934665603ull, quint64(f.pattern) | quint64(f.gradient) << 8 | quint64(f.path) << 9);
    h = mixed(mixed(h, hashOf(f.fg)), hashOf(f.bg));
    if (!f.gradient) return h;
    quint64 bits = 0;
    for (const double d : {f.degree, f.left, f.right, f.top, f.bottom}) {
        std::memcpy(&bits, &d, sizeof(bits));
        h = mixed(h, bits);
    }
    for (const GradientStop &s : f.stops) {
        std::memcpy(&bits, &s.position, sizeof(bits));
        h = mixed(mixed(h, bits), hashOf(s.color));
    }
    return h;
}

quint64 hashOf(const BorderSide &s)
{
    quint64 h = mixed(1469598103934665603ull, quint64(s.style));
    return s.style == BorderStyle::None ? h : mixed(h, hashOf(s.color));   // (a side with no line has no color that matters)
}

quint64 hashOf(const BorderSpec &b)
{
    quint64 h = mixed(1469598103934665603ull, quint64(b.diagonalUp) | quint64(b.diagonalDown) << 1);
    for (const BorderSide *s : {&b.left, &b.right, &b.top, &b.bottom, &b.diagonal}) h = mixed(h, hashOf(*s));
    return h;
}

// The place of the first of the list's items that is equal to `item` (found by its hash; the index is made from the list when first needed), or -1.
template <class T>
int firstEqual(const QVector<T> &list, std::unordered_multimap<quint64, quint32> *index, bool *made, const T &item, qint64 *compared)
{
    if (!*made) {
        index->clear();
        index->reserve(size_t(list.size()) * 2);
        for (int i = 0; i < list.size(); ++i) index->emplace(hashOf(list[i]), quint32(i));
        *made = true;
    }
    const auto range = index->equal_range(hashOf(item));
    quint32 found = 0xFFFFFFFFu;
    for (auto it = range.first; it != range.second; ++it) {
        ++*compared;
        if (list[int(it->second)] == item && it->second < found) found = it->second;
    }
    return found == 0xFFFFFFFFu ? -1 : int(found);
}

} // namespace

// A workbook that came with no styles part is drawn with the lists empty, as it always was. The first format added to it gives each list its first entries, the ones the part that a save then
// writes (emptyStylesXml) holds, so that what is added goes after them and a cell with no format of its own keeps the plain look.
void Workbook::seedMissingStyles()
{
    if (!m_stylesMissing || !m_stylesPart.isEmpty() || m_stylesSeeded) return;
    m_stylesSeeded = true;
    FillSpec reserved;
    reserved.pattern = PatternKind::Gray125;
    m_styles.fonts = {FontSpec()};
    m_styles.fills = {FillSpec(), reserved};
    m_styles.borders = {BorderSpec()};
    m_styles.formats = {CellFormat()};
    m_styles.cellXfs = {0};
    m_styles.styleXfs = {CellFormat()};
    CellStyleName normal;
    normal.name = QStringLiteral("Normal");
    normal.builtin = 0;
    m_styles.cellStyles = {normal};
    m_fontsInFile = 1;
    m_fillsInFile = 2;
    m_bordersInFile = 1;
    m_formatsInFile = 1;
    m_styleXfsInFile = 1;
    m_fontIndexMade = m_fillIndexMade = m_borderIndexMade = m_formatIndexMade = false;
}

quint32 Workbook::fontPlace(const FontSpec &font)
{
    seedMissingStyles();
    const int found = firstEqual(m_styles.fonts, &m_fontIndex, &m_fontIndexMade, font, &m_placeComparisons);
    if (found >= 0) return quint32(found);
    if (m_styles.fonts.size() >= kMaxFontsMade) {
        m_formatLimitHit = true;
        return 0;
    }
    // (a list with nothing in it is read as the plain item at 0: the first made must not take that place from every cell format that names it)
    if (m_styles.fonts.isEmpty()) {
        m_styles.fonts.append(FontSpec());
        m_fontsAdded.append(FontSpec());
        m_fontIndex.emplace(hashOf(FontSpec()), 0u);
    }
    m_styles.fonts.append(font);
    m_fontsAdded.append(font);
    m_fontIndex.emplace(hashOf(font), quint32(m_styles.fonts.size() - 1));
    return quint32(m_styles.fonts.size() - 1);
}

QVector<QPair<quint32, QString>> Workbook::renameFonts(const QString &from, const QString &to)
{
    QVector<QPair<quint32, QString>> done;
    for (int i = 0; i < m_styles.fonts.size(); ++i) {
        const FontSpec &f = m_styles.fonts[i];
        if (!f.scheme.isEmpty() || f.name.compare(from, Qt::CaseInsensitive) != 0 || f.name == to) continue;
        done.append({quint32(i), f.name});
        setFontName(quint32(i), to);
    }
    return done;
}

void Workbook::setFontName(quint32 index, const QString &name)
{
    if (index >= quint32(m_styles.fonts.size())) return;
    const QString before = m_styles.fonts[int(index)].name;
    if (before == name) return;
    if (qint64(index) < m_fontsInFile) {
        // (the file's own: remembered by the name it has, so that a rename put back is no change)
        const auto kept = m_fontFileNames.find(index);
        if (kept == m_fontFileNames.end()) m_fontFileNames[index] = before;
        else if (kept->second == name) m_fontFileNames.erase(kept);
    } else if (qint64(index) - m_fontsInFile < m_fontsAdded.size()) {
        m_fontsAdded[int(qint64(index) - m_fontsInFile)].name = name;
    }
    m_styles.fonts[int(index)].name = name;
    m_fontIndexMade = false;
}

QMap<QString, qint64> Workbook::partFontsUsed() const
{
    QMap<QString, qint64> counts;
    for (const QString &name : m_package.partNames())
        if (partNamesFontsInText(name)) countFontsInText(m_package.part(name), &counts);
    // (the renames the file does not have yet: the names they replace are the names they give)
    for (const auto &r : m_fontTextRenames) {
        QMap<QString, qint64> moved;
        for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) moved[it.key().compare(r.first, Qt::CaseInsensitive) == 0 ? r.second : it.key()] += it.value();
        counts = moved;
    }
    return counts;
}

QVector<QPair<QString, QByteArray>> Workbook::renameFontsInParts(const QString &from, const QString &to)
{
    QVector<QPair<QString, QByteArray>> was, now;
    for (const QString &name : m_package.partNames()) {
        if (!partNamesFontsInText(name)) continue;
        const QByteArray bytes = m_package.part(name);
        bool did = false;
        const QByteArray renamed = renameFontsInText(bytes, from, to, &did);
        if (!did) continue;
        was.append({name, bytes});
        now.append({name, renamed});
    }
    setPartBytes(now);
    return was;
}

void Workbook::setPartBytes(const QVector<QPair<QString, QByteArray>> &parts)
{
    for (const auto &p : parts) {
        m_package.overridePart(p.first, p.second);
        // (the package the window's objects read from, when it is another)
        if (m_objectPackage) const_cast<Package &>(*m_objectPackage).overridePart(p.first, p.second);
    }
}

QVector<QPair<quint32, QString>> Workbook::renameSharedRichFonts(const QString &from, const QString &to)
{
    QVector<QPair<quint32, QString>> was;
    for (int i = 0; i < m_shared.richFonts.size(); ++i) {
        FontSpec &f = m_shared.richFonts[i];
        if (!f.scheme.isEmpty() || f.name.compare(from, Qt::CaseInsensitive) != 0 || f.name == to) continue;
        was.append({quint32(i), f.name});
        f.name = to;
    }
    return was;
}

void Workbook::setSharedRichFontNames(const QVector<QPair<quint32, QString>> &fonts)
{
    for (const auto &f : fonts)
        if (f.first < quint32(m_shared.richFonts.size())) m_shared.richFonts[int(f.first)].name = f.second;
}

void Workbook::addFontTextRename(const QString &from, const QString &to) { m_fontTextRenames.append({from, to}); }

void Workbook::undoFontTextRename(const QString &from, const QString &to)
{
    if (!m_fontTextRenames.isEmpty() && m_fontTextRenames.last() == qMakePair(from, to)) m_fontTextRenames.removeLast();
    else m_fontTextRenames.append({to, from});   // (it was saved: the parts get the old name back)
}

void Workbook::setThemeFont(bool major, const QString &name)
{
    (major ? m_styles.majorFont : m_styles.minorFont) = name;
    m_fontIndexMade = false;
}

QByteArray Workbook::themeXmlNow() const
{
    // (as it is, byte for byte, unless a font was named another way)
    if (m_styles.majorFont == m_themeMajorInFile && m_styles.minorFont == m_themeMinorInFile) return m_themeXml;
    QString xml = QString::fromUtf8(m_themeXml);
    if (xml.isEmpty()) return QByteArray();
    auto put = [&](const char *kind, const QString &now, const QString &was) {
        if (now == was) return;
        const QRegularExpression re(QStringLiteral("(<a:%1>\\s*<a:latin typeface=\")[^\"]*(\")").arg(QLatin1String(kind)));
        QString replacement = QStringLiteral("\\1") + QString(now).toHtmlEscaped().replace(QLatin1Char('\\'), QStringLiteral("\\\\")) + QStringLiteral("\\2");
        xml.replace(re, replacement);
    };
    put("majorFont", m_styles.majorFont, m_themeMajorInFile);
    put("minorFont", m_styles.minorFont, m_themeMinorInFile);
    return xml.toUtf8();
}

QByteArray Workbook::themePartNow(QString *name) const
{
    if (!hasTheme()) return QByteArray();
    const QByteArray now = themeXmlNow();
    if (now.isEmpty() || now == m_package.part(m_themePartName)) return QByteArray();
    if (name) *name = m_themePartName;
    return now;
}

jp::office::Theme Workbook::theme() const
{
    if (!hasTheme()) return Theme();
    Theme t = m_theme;
    for (int i = 0; i < kThemeColors; ++i) t.colors[kStyleThemeOrder[i]] = QColor::fromRgb(QRgb(0xFF000000u | m_styles.theme[i]));
    t.majorLatin = m_styles.majorFont;
    t.minorLatin = m_styles.minorFont;
    t.xml = themeXmlNow();
    return t;
}

bool Workbook::setTheme(const jp::office::Theme &theme)
{
    if (!hasTheme() || theme.xml.isEmpty() || theme.xml.size() > kMaxThemePartBytes) return false;
    Theme inPart;
    if (!readTheme(theme.xml, &inPart)) return false;
    m_themeXml = theme.xml;
    m_theme = theme;
    m_theme.xml.clear();
    m_themeMajorInFile = inPart.majorLatin;
    m_themeMinorInFile = inPart.minorLatin;
    for (int i = 0; i < kThemeColors; ++i)
        if (theme.colors[kStyleThemeOrder[i]].isValid()) m_styles.theme[i] = theme.colors[kStyleThemeOrder[i]].rgb() & 0xFFFFFF;
    m_styles.majorFont = theme.majorLatin;
    m_styles.minorFont = theme.minorLatin;
    m_fontIndexMade = false;
    return true;
}

std::map<quint32, QString> Workbook::renamedFonts() const
{
    std::map<quint32, QString> out;
    for (const auto &kept : m_fontFileNames)
        if (kept.first < quint32(m_styles.fonts.size()) && m_styles.fonts[int(kept.first)].name != kept.second) out[kept.first] = m_styles.fonts[int(kept.first)].name;
    return out;
}

qint32 Workbook::dxfFor(const DifferentialFormat &f)
{
    if (m_stylesPart.isEmpty() || f.isEmpty()) return -1;
    // (a look made from an entry of the file that the person left as it is, is that entry: its bytes stay as the file has them)
    if (f.baseEntry >= 0 && dxfIsInFile(f.baseEntry) && sameDifferentialLook(m_styles.dxfs[f.baseEntry], f)) return f.baseEntry;
    // (only a format added here is matched, and on how it is written: one the file has may hold more than the model keeps of it)
    for (qsizetype i = m_dxfsInFile; i < m_styles.dxfs.size(); ++i) {
        const DifferentialFormat &d = m_styles.dxfs[i];
        if (d.baseEntry == f.baseEntry && sameDifferentialLook(d, f)) return qint32(i);
    }
    if (m_styles.dxfs.size() >= 100000) return -1;
    m_styles.dxfs.append(f);
    m_dxfsAdded.append(f);
    return qint32(m_styles.dxfs.size() - 1);
}

qint32 Workbook::fileDxf(qint32 place) const
{
    if (place < 0 || place >= m_styles.dxfs.size()) return -1;
    if (place < m_dxfsInFile) return place;
    const qsizetype at = place - m_dxfsInFile;
    if (m_dxfFileAt.size() <= at) m_dxfFileAt.resize(at + 1, -1);
    if (m_dxfFileAt[at] < 0) {
        m_dxfFileAt[at] = m_dxfFileCount + qint32(m_dxfPending.size());
        m_dxfPending.append(place);
    }
    return m_dxfFileAt[at];
}

qint32 Workbook::dxfForFile(qint32 place) const
{
    const qint32 at = fileDxf(place);
    return at >= 0 ? at : place;
}

bool Workbook::dxfIsInFile(qint32 place) const
{
    if (place < 0 || place >= m_styles.dxfs.size()) return false;
    if (place < m_dxfsInFile) return true;
    const qsizetype at = place - m_dxfsInFile;
    return at < m_dxfFileAt.size() && m_dxfFileAt[at] >= 0 && m_dxfFileAt[at] < m_dxfFileCount;
}

void Workbook::beginDxfSave() const
{
    for (const qint32 place : std::as_const(m_dxfPending))
        if (place - m_dxfsInFile < m_dxfFileAt.size()) m_dxfFileAt[place - m_dxfsInFile] = -1;
    m_dxfPending.clear();
}

QVector<DifferentialFormat> Workbook::dxfsToWrite() const
{
    QVector<DifferentialFormat> out;
    for (const qint32 place : std::as_const(m_dxfPending)) out.append(m_styles.dxfs[place]);
    return out;
}

QString Workbook::fileSortState(const QString &sortState) const
{
    static const QString key = QStringLiteral("dxfId=\"");
    if (!sortState.contains(key)) return sortState;
    QString out;
    qsizetype from = 0;
    for (qsizetype at = sortState.indexOf(key); at >= 0; at = sortState.indexOf(key, from)) {
        const qsizetype start = at + key.size(), end = sortState.indexOf(QLatin1Char('"'), start);
        if (end < 0) break;
        bool ok = false;
        const int place = sortState.mid(start, end - start).toInt(&ok);
        out += sortState.mid(from, start - from) + (ok ? QString::number(dxfForFile(place)) : sortState.mid(start, end - start));
        from = end;
    }
    return out + sortState.mid(from);
}

AutoFilter Workbook::fileFilter(const AutoFilter &filter) const
{
    AutoFilter out = filter;
    for (FilterColumn &c : out.columns) c.dxf = dxfForFile(c.dxf);
    out.sortState = fileSortState(out.sortState);
    return out;
}

bool Workbook::defineTableStyle(const QString &name, const QVector<TableStylePart> &parts, QString *why)
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 255) return refuse(QCoreApplication::translate("jp::office::sheet::Workbook", "Give the table style a name."));
    if (m_stylesPart.isEmpty()) return refuse(QCoreApplication::translate("jp::office::sheet::Workbook", "This workbook has no place to keep a table style."));
    if (builtinTableStyle(trimmed)) return refuse(QCoreApplication::translate("jp::office::sheet::Workbook", "A table style has that name already."));
    if (m_styles.tableStyles.size() >= kMaxTableStyles) return refuse(QCoreApplication::translate("jp::office::sheet::Workbook", "A workbook holds up to %1 table styles, and this one has that many.").arg(kMaxTableStyles));
    for (const CustomTableStyle &c : std::as_const(m_styles.tableStyles))
        if (c.name.compare(trimmed, Qt::CaseInsensitive) == 0) return refuse(QCoreApplication::translate("jp::office::sheet::Workbook", "A table style has that name already."));
    const int dxfsBefore = int(m_styles.dxfs.size());
    CustomTableStyle style;
    style.name = trimmed;
    for (const TableStylePart &p : parts) {
        const qint32 dxf = dxfFor(p.format);
        if (dxf < 0) {
            while (m_styles.dxfs.size() > dxfsBefore && removeAddedDxf(qint32(m_styles.dxfs.size() - 1))) {}
            return refuse(QCoreApplication::translate("jp::office::sheet::Workbook", "This workbook has no place to keep the look of a table style."));
        }
        CustomTableStyle::Part part;
        part.part = p.part;
        part.dxf = dxf;
        style.parts.append(part);
    }
    m_styles.tableStyles.append(style);
    m_tableStylesAdded.append(style);
    m_tableStyleDxfsBefore.append(dxfsBefore);
    ++m_tableStyleStamp;
    return true;
}

bool Workbook::removeAddedTableStyle(const QString &name)
{
    if (m_tableStylesAdded.isEmpty() || m_tableStylesAdded.last().name != name) return false;
    const int dxfsBefore = m_tableStyleDxfsBefore.last();
    m_tableStylesAdded.removeLast();
    m_tableStyleDxfsBefore.removeLast();
    ++m_tableStyleStamp;
    for (int i = int(m_styles.tableStyles.size()) - 1; i >= 0; --i)
        if (m_styles.tableStyles[i].name == name) {
            m_styles.tableStyles.removeAt(i);
            break;
        }
    // (the formats it added go too, while they are the last and were added since the file was written)
    while (m_styles.dxfs.size() > dxfsBefore && m_styles.dxfs.size() > m_dxfsInFile && removeAddedDxf(qint32(m_styles.dxfs.size() - 1))) {}
    return true;
}

bool Workbook::removeAddedDxf(qint32 place)
{
    if (place < 0 || m_dxfsAdded.isEmpty() || place != qint32(m_styles.dxfs.size() - 1) || place < m_dxfsInFile) return false;
    m_styles.dxfs.removeLast();
    m_dxfsAdded.removeLast();
    if (m_dxfFileAt.size() > place - m_dxfsInFile) m_dxfFileAt.resize(place - m_dxfsInFile);
    return true;
}

bool Workbook::conditionalFormatsAreWhole(int sheet) const
{
    if (sheet < 0 || sheet >= m_info.sheets.size() || m_info.sheets[sheet].part.isEmpty()) return !isConverted();
    if (isConverted()) return false;
    const QByteArray xml = m_package.part(m_info.sheets[sheet].part);
    // (a quick look first: a sheet that says nothing of rules is whole)
    if (!xml.contains("onditionalFormatting")) return true;
    xmlscan::Tag t;
    qsizetype pos = 0;
    qint64 rules = 0;
    std::set<int> priorities;
    int depth = 0, inX14 = -1;   // (how deep the element is, and the depth of the 2010 container while the scan is in it)
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth == inX14) inX14 = -1;
            continue;
        }
        const QByteArrayView tag = QByteArrayView(xml).sliced(t.start, t.end - t.start);
        if (t.local == "conditionalFormattings" && !t.selfClosing) {
            inX14 = depth;
        } else if (t.local == "conditionalFormatting") {
            bool found = false;
            const QByteArrayView sqref = xmlscan::attribute(tag, "sqref", &found);
            if (found) {
                // (more ranges than are read: the rule would be cut short)
                qint64 spaces = 0;
                for (const char c : sqref) spaces += c == ' ';
                if (spaces + 1 >= 1000) return false;
            }
        } else if (t.local == "cfRule" && inX14 < 0) {
            // (a rule of the main list is told from its element by its priority: it has one, and no other rule of the list has the same; the rules of the 2010 block are another matter)
            if (++rules >= 50000) return false;
            bool found = false;
            const int priority = QByteArray(xmlscan::attribute(tag, "priority", &found)).toInt();
            if (!found || priority <= 0 || !priorities.insert(priority).second) return false;
        }
        if (!t.selfClosing) ++depth;
    }
    return true;
}

qint32 Workbook::dxfForColor(const ColorSpec &color, bool font)
{
    if (m_stylesPart.isEmpty() || !color.isSet()) return -1;
    auto colorOf = [&](const DifferentialFormat &d) {
        if (font) return d.fontColor;
        return d.fill.bg.isSet() ? d.fill.bg : d.fill.fg;
    };
    for (qsizetype i = 0; i < m_styles.dxfs.size(); ++i) {
        const DifferentialFormat &d = m_styles.dxfs[i];
        // (a format that is only this color)
        const bool onlyThis = font ? (d.fontColor == color && !d.hasFill && !d.hasBorder && !d.bold && !d.italic && !d.strike && !d.underline && !d.numberFormat)
                                   : (d.hasFill && colorOf(d) == color && !d.fontColor.isSet() && !d.hasBorder && !d.bold && !d.italic && !d.strike && !d.underline && !d.numberFormat);
        if (onlyThis) return qint32(i);
    }
    if (m_styles.dxfs.size() >= 100000) return -1;
    DifferentialFormat d;
    if (font) {
        d.fontColor = color;
    } else {
        d.hasFill = true;
        d.fill.pattern = PatternKind::Solid;
        d.fill.bg = color;
    }
    m_styles.dxfs.append(d);
    m_dxfsAdded.append(d);
    return qint32(m_styles.dxfs.size() - 1);
}

quint32 Workbook::fillPlace(const FillSpec &fill)
{
    seedMissingStyles();
    const int found = firstEqual(m_styles.fills, &m_fillIndex, &m_fillIndexMade, fill, &m_placeComparisons);
    if (found >= 0) return quint32(found);
    if (m_styles.fills.size() >= kMaxFillsMade) {
        m_formatLimitHit = true;
        return 0;
    }
    if (m_styles.fills.isEmpty()) {
        // (a list with nothing in it: the two fills the format keeps for itself are made first, none and the gray pattern, which other programs read at the second place whatever it holds)
        FillSpec reserved;
        reserved.pattern = PatternKind::Gray125;
        m_styles.fills.append(FillSpec());
        m_fillsAdded.append(FillSpec());
        m_fillIndex.emplace(hashOf(FillSpec()), 0u);
        m_styles.fills.append(reserved);
        m_fillsAdded.append(reserved);
        m_fillIndex.emplace(hashOf(reserved), 1u);
        if (fill == reserved) return 1;
    }
    m_styles.fills.append(fill);
    m_fillsAdded.append(fill);
    m_fillIndex.emplace(hashOf(fill), quint32(m_styles.fills.size() - 1));
    return quint32(m_styles.fills.size() - 1);
}

quint32 Workbook::borderPlace(const BorderSpec &border)
{
    seedMissingStyles();
    const int found = firstEqual(m_styles.borders, &m_borderIndex, &m_borderIndexMade, border, &m_placeComparisons);
    if (found >= 0) return quint32(found);
    if (m_styles.borders.size() >= kMaxBordersMade) {
        m_formatLimitHit = true;
        return 0;
    }
    if (m_styles.borders.isEmpty()) {
        m_styles.borders.append(BorderSpec());
        m_bordersAdded.append(BorderSpec());
        m_borderIndex.emplace(hashOf(BorderSpec()), 0u);
    }
    m_styles.borders.append(border);
    m_bordersAdded.append(border);
    m_borderIndex.emplace(hashOf(border), quint32(m_styles.borders.size() - 1));
    return quint32(m_styles.borders.size() - 1);
}

quint32 Workbook::findOrAddFormat(quint32 base, const CellFormat &format)
{
    seedMissingStyles();
    if (!m_formatIndexMade) {
        m_formatIndex.clear();
        m_formatIndex.reserve(size_t(m_styles.formats.size()) * 2);
        for (int i = 0; i < m_styles.formats.size(); ++i) m_formatIndex.emplace(hashOf(m_styles.formats[i]), quint32(i));
        m_formatIndexMade = true;
    }
    // (a cell format is never made twice: an equal one that the workbook has stands for it, the first of them)
    const auto range = m_formatIndex.equal_range(hashOf(format));
    quint32 found = 0xFFFFFFFFu;
    for (auto it = range.first; it != range.second; ++it)
        if (m_styles.formats[int(it->second)] == format && it->second < found) found = it->second;
    if (found != 0xFFFFFFFFu) return found;
    if (m_styles.formats.size() >= kMaxCellFormatsWritten) {
        m_formatLimitHit = true;
        return base;
    }
    // (a list of fonts with nothing in it is read as the plain font at 0, which the new format names if it names none of its own: that font is made, so that it is written)
    if (m_styles.fonts.isEmpty()) {
        m_styles.fonts.append(FontSpec());
        m_fontsAdded.append(FontSpec());
        m_fontIndex.emplace(hashOf(FontSpec()), 0u);
    }
    m_styles.formats.append(format);
    m_styles.cellXfs.append(format.numFmtId);
    m_formatsAdded.append({base, format});
    const quint32 at = quint32(m_styles.formats.size() - 1);
    m_formatIndex.emplace(hashOf(format), at);
    return at;
}

quint32 Workbook::formatWithNumberFormat(quint32 base, int numFmtId)
{
    seedMissingStyles();
    if (m_styles.formats.isEmpty()) return base;
    if (base >= quint32(m_styles.formats.size())) base = 0;
    if (m_styles.formats[int(base)].numFmtId == numFmtId) return base;
    CellFormat f = m_styles.formats[int(base)];
    f.numFmtId = numFmtId;
    return findOrAddFormat(base, f);
}

FontSpec Workbook::changedFont(quint32 place, const FormatChange &c) const
{
    FontSpec font = m_styles.font(place);
    // (a font of the theme is the one the person sees, the theme's: choosing the stored name of a font that shows another is a change, and the one it shows is not)
    if (c.fontName && (font.scheme.isEmpty() ? font.name : m_styles.fontNameOf(font)) != *c.fontName) {
        font.name = *c.fontName;
        font.scheme.clear();   // (a font chosen by name is no longer the theme's own)
    }
    if (c.fontSize) font.size = *c.fontSize;
    if (c.bold) font.bold = *c.bold;
    if (c.italic) font.italic = *c.italic;
    if (c.strike) font.strike = *c.strike;
    if (c.underline) font.underline = *c.underline;
    if (c.vertAlign) font.vertAlign = *c.vertAlign;
    if (c.fontColor) font.color = *c.fontColor;
    if (c.fontFamily) font.family = *c.fontFamily;
    if (c.fontScheme) font.scheme = *c.fontScheme;
    return font;
}

// The cell format `f` with the change put in: the fonts, fills, and borders it needs are found among the workbook's or added (the format itself is not put among the cell formats).
CellFormat Workbook::changedFormat(CellFormat f, const FormatChange &c)
{
    if (c.namedStyle) {
        const quint32 style = *c.namedStyle;
        if (style >= quint32(m_styles.styleXfs.size())) return f;
        const CellFormat &sf = m_styles.styleXfs[int(style)];
        // the look of the style: its number format, font, fill, border, alignment, and protection, those of them it gives (the font, fill, and border are places in the workbook's lists, as the style's own are)
        if (sf.applies & CellFormat::kApplyNumberFormat) f.numFmtId = sf.numFmtId;
        if (sf.applies & CellFormat::kApplyFont) {
            bool outlineStyle = false;   // (the style of an outline's summary line: it sets only what its font has that the workbook's first font does not, and the cell keeps the rest of its own font)
            for (const CellStyleName &n : std::as_const(m_styles.cellStyles))
                if (n.xfId == style && (n.builtin == 1 || n.builtin == 2)) outlineStyle = true;
            if (!outlineStyle) {
                f.font = sf.font;
            } else {
                const FontSpec base = m_styles.font(0), given = m_styles.font(sf.font);
                FontSpec font = m_styles.font(f.font);
                if (given.name != base.name || given.scheme != base.scheme) {
                    font.name = given.name;
                    font.scheme = given.scheme;
                }
                if (given.size != base.size) font.size = given.size;
                if (given.bold != base.bold) font.bold = given.bold;
                if (given.italic != base.italic) font.italic = given.italic;
                if (given.strike != base.strike) font.strike = given.strike;
                if (given.underline != base.underline) font.underline = given.underline;
                if (given.vertAlign != base.vertAlign) font.vertAlign = given.vertAlign;
                if (given.color != base.color) font.color = given.color;
                f.font = fontPlace(font);
            }
        }
        if (sf.applies & CellFormat::kApplyFill) f.fill = sf.fill;
        if (sf.applies & CellFormat::kApplyBorder) f.border = sf.border;
        if (sf.applies & CellFormat::kApplyAlignment) {
            f.horizontal = sf.horizontal;
            f.vertical = sf.vertical;
            f.wrap = sf.wrap;
            f.shrink = sf.shrink;
            f.indent = sf.indent;
            f.rotation = sf.rotation;
            f.readingOrder = sf.readingOrder;
        }
        if (sf.applies & CellFormat::kApplyProtection) {
            f.locked = sf.locked;
            f.formulaHidden = sf.formulaHidden;
        }
        f.xfId = style;
    }
    if (c.numberFormat) f.numFmtId = numberFormatId(*c.numberFormat);
    if (c.touchesFont()) {
        f.font = fontPlace(changedFont(f.font, c));
    }
    if (c.fill) f.fill = fillPlace(*c.fill);
    if (c.touchesBorder()) {
        BorderSpec b = m_styles.border(f.border);
        if (c.left) b.left = *c.left;
        if (c.right) b.right = *c.right;
        if (c.top) b.top = *c.top;
        if (c.bottom) b.bottom = *c.bottom;
        if (c.diagonal) b.diagonal = *c.diagonal;
        if (c.diagonalUp) b.diagonalUp = *c.diagonalUp;
        if (c.diagonalDown) b.diagonalDown = *c.diagonalDown;
        f.border = borderPlace(b);
    }
    if (c.horizontal) f.horizontal = *c.horizontal;
    if (c.vertical) f.vertical = *c.vertical;
    if (c.wrap) f.wrap = *c.wrap;
    if (c.shrink) f.shrink = *c.shrink;
    if (c.indent) f.indent = quint8(std::max(0, std::min(255, *c.indent)));
    if (c.rotation) f.rotation = quint8(std::max(0, std::min(255, *c.rotation)));
    if (c.readingOrder) f.readingOrder = quint8(std::max(0, std::min(2, *c.readingOrder)));
    if (c.locked) f.locked = *c.locked;
    if (c.formulaHidden) f.formulaHidden = *c.formulaHidden;
    if (c.language) f.language = *c.language;
    if (c.noProof) f.noProof = *c.noProof;
    return f;
}

quint32 Workbook::formatWith(quint32 base, const FormatChange &c)
{
    seedMissingStyles();
    if (m_styles.formats.isEmpty()) return base;
    if (base >= quint32(m_styles.formats.size())) base = 0;
    const CellFormat f = changedFormat(m_styles.formats[int(base)], c);
    if (f == m_styles.formats[int(base)]) return base;
    return findOrAddFormat(base, f);
}

struct Workbook::FormatMark {
    Styles styles;
    QVector<AddedNumberFormat> numFmts;
    QVector<AddedCellFormat> formats;
    QVector<FontSpec> fonts;
    QVector<FillSpec> fills;
    QVector<BorderSpec> borders;
    bool seeded = false;
    qint64 fontsInFile = 0, fillsInFile = 0, bordersInFile = 0, formatsInFile = 0, styleXfsInFile = 0;
};

std::shared_ptr<const Workbook::FormatMark> Workbook::markFormats()
{
    auto mark = std::make_shared<FormatMark>();
    mark->styles = m_styles;   // (the lists are shared until one is added to)
    mark->numFmts = m_numFmtsAdded;
    mark->formats = m_formatsAdded;
    mark->fonts = m_fontsAdded;
    mark->fills = m_fillsAdded;
    mark->borders = m_bordersAdded;
    mark->seeded = m_stylesSeeded;
    mark->fontsInFile = m_fontsInFile;
    mark->fillsInFile = m_fillsInFile;
    mark->bordersInFile = m_bordersInFile;
    mark->formatsInFile = m_formatsInFile;
    mark->styleXfsInFile = m_styleXfsInFile;
    return mark;
}

void Workbook::restoreFormats(const FormatMark &mark)
{
    m_styles = mark.styles;
    m_numFmtsAdded = mark.numFmts;
    m_formatsAdded = mark.formats;
    m_fontsAdded = mark.fonts;
    m_fillsAdded = mark.fills;
    m_bordersAdded = mark.borders;
    // (a workbook with no styles part that was given the usual ones for these formats goes back to having none)
    m_stylesSeeded = mark.seeded;
    m_fontsInFile = mark.fontsInFile;
    m_fillsInFile = mark.fillsInFile;
    m_bordersInFile = mark.bordersInFile;
    m_formatsInFile = mark.formatsInFile;
    m_styleXfsInFile = mark.styleXfsInFile;
    m_fontIndexMade = m_fillIndexMade = m_borderIndexMade = m_formatIndexMade = false;
}

qint32 Workbook::styleNamed(const QString &name)
{
    makeStyleTables();
    for (const CellStyleName &n : m_styles.cellStyles)
        if (n.name.compare(name, Qt::CaseInsensitive) == 0) return n.xfId < quint32(m_styles.styleXfs.size()) ? qint32(n.xfId) : -1;
    // (a built-in style the workbook does not have is made, if the file can be given one: it has the lists the styles go in, and room)
    BuiltinStyle def;
    if (!builtinStyle(name, &def) || m_styles.styleXfs.isEmpty() || m_styles.cellStyles.isEmpty() || m_styles.styleXfs.size() >= kMaxStylesMade) return -1;
    FontSpec font = m_styles.font(0);
    if (!def.fontName.isEmpty()) font.name = def.fontName;
    if (!def.scheme.isEmpty()) font.scheme = def.scheme;
    // (a heading is set in the workbook's own heading font, which its theme names)
    if (def.scheme == QLatin1String("major") && !m_styles.majorFont.isEmpty()) font.name = m_styles.majorFont;
    if (def.size > 0) font.size = def.size;
    if (def.bold) font.bold = true;
    if (def.italic) font.italic = true;
    if (def.underline != Underline::None) font.underline = def.underline;
    if (def.fontColor.isSet()) font.color = def.fontColor;
    CellFormat f;
    f.numFmtId = def.numFmtId;
    f.font = fontPlace(font);
    f.fill = fillPlace(def.fill);
    f.border = borderPlace(def.border);
    f.applies = def.applies;
    m_styles.styleXfs.append(f);
    CellStyleName n;
    n.name = def.name;
    n.builtin = def.builtinId;
    n.level = def.level;
    n.xfId = quint32(m_styles.styleXfs.size() - 1);
    m_styles.cellStyles.append(n);
    m_stylesAdded.append({f, n});
    return qint32(n.xfId);
}

qint64 Workbook::styleRoom() const
{
    if (m_styles.styleXfs.isEmpty() || m_styles.cellStyles.isEmpty()) return isConverted() ? kMaxStylesMade : 0;   // (made when the first is wanted: see makeStyleTables)
    return std::max<qint64>(0, kMaxStylesMade - m_styles.styleXfs.size());
}

bool Workbook::formatRoomFor(qint64 looks) const
{
    return qint64(m_styles.formats.size()) + looks <= kMaxCellFormatsWritten && qint64(m_styles.fonts.size()) + looks <= kMaxFontsMade && qint64(m_styles.fills.size()) + looks <= kMaxFillsMade
           && qint64(m_styles.borders.size()) + looks <= kMaxBordersMade;
}

qint32 Workbook::addNamedStyle(const QString &name, quint32 format)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 255 || format >= quint32(m_styles.formats.size())) return -1;
    for (const CellStyleName &n : m_styles.cellStyles)
        if (n.name.compare(trimmed, Qt::CaseInsensitive) == 0) return -1;
    for (const QChar c : trimmed)
        if (c.category() == QChar::Other_Control) return -1;   // (a name is a line of text)
    BuiltinStyle taken;
    if (builtinStyle(trimmed, &taken)) return -1;
    if (m_styles.styleXfs.isEmpty() || m_styles.cellStyles.isEmpty() || m_styles.styleXfs.size() >= kMaxStylesMade) return -1;
    CellFormat f = m_styles.formats[int(format)];
    f.xfId = 0;
    f.quotePrefix = false;
    m_styles.styleXfs.append(f);
    CellStyleName n;
    n.name = trimmed;
    n.builtin = -1;
    n.xfId = quint32(m_styles.styleXfs.size() - 1);
    m_styles.cellStyles.append(n);
    m_stylesAdded.append({f, n});
    return qint32(n.xfId);
}

bool Workbook::setStyleLook(quint32 xfId, const CellFormat &look, CellFormat *before)
{
    if (xfId >= quint32(m_styles.styleXfs.size())) return false;
    const CellFormat old = m_styles.styleXfs[int(xfId)];
    if (before) *before = old;
    CellFormat f = look;
    f.xfId = old.xfId;
    f.parent = old.parent;
    f.isStyle = old.isStyle;
    f.quotePrefix = false;
    m_styles.styleXfs[int(xfId)] = f;
    for (AddedStyle &a : m_stylesAdded)
        if (a.name.xfId == xfId) {
            a.format = f;
            return true;
        }
    for (ChangedStyle &c : m_stylesChanged)
        if (c.xfId == xfId) {
            c.format = f;
            return true;
        }
    CellFormat was = old;
    was.quotePrefix = false;
    m_stylesChanged.append({xfId, f, was});
    return true;
}

QVector<Workbook::ChangedStyle> Workbook::changedStyles() const
{
    QVector<ChangedStyle> out;
    for (const ChangedStyle &c : m_stylesChanged)
        if (c.format != c.was) out.append(c);
    return out;
}

bool Workbook::setDefaultLook(const FontSpec &font, const CellFormat &format)
{
    seedMissingStyles();
    if (m_styles.fonts.isEmpty() || m_styles.formats.isEmpty() || m_styles.cellXfs.isEmpty()) return false;
    if (m_styles.fonts[0] != font) {
        if (!m_fileFont) m_fileFont = m_styles.fonts[0];
        if (!m_openedFont) m_openedFont = m_styles.fonts[0];
        m_styles.fonts[0] = font;
        if (m_fontsInFile == 0 && !m_fontsAdded.isEmpty()) m_fontsAdded[0] = font;
        m_fontIndexMade = false;
    }
    if (m_styles.formats[0] != format) {
        if (!m_fileFormat) m_fileFormat = m_styles.formats[0];
        if (!m_openedFormat) m_openedFormat = m_styles.formats[0];
        m_styles.formats[0] = format;
        m_styles.cellXfs[0] = format.numFmtId;
        if (m_formatsInFile == 0 && !m_formatsAdded.isEmpty()) m_formatsAdded[0].format = format;
        m_formatIndexMade = false;
    }
    return true;
}

bool Workbook::defaultLookChanged() const
{
    return m_toldDefaultLookChanged || (m_openedFont && !m_styles.fonts.isEmpty() && m_styles.fonts[0] != *m_openedFont)
           || (m_openedFormat && !m_styles.formats.isEmpty() && m_styles.formats[0] != *m_openedFormat);
}

std::optional<FontSpec> Workbook::changedDefaultFont() const
{
    if (!m_fileFont || m_fontsInFile == 0 || m_styles.fonts.isEmpty() || m_styles.fonts[0] == *m_fileFont) return std::nullopt;
    return m_styles.fonts[0];
}

std::optional<CellFormat> Workbook::changedDefaultFormat() const
{
    if (!m_fileFormat || m_formatsInFile == 0 || m_styles.formats.isEmpty() || m_styles.formats[0] == *m_fileFormat) return std::nullopt;
    return m_styles.formats[0];
}

bool Workbook::removeAddedStyle(const QString &name)
{
    if (m_stylesAdded.isEmpty() || m_stylesAdded.last().name.name != name) return false;
    const quint32 place = m_stylesAdded.last().name.xfId;
    if (m_styles.styleXfs.isEmpty() || place != quint32(m_styles.styleXfs.size() - 1) || m_styles.cellStyles.isEmpty() || m_styles.cellStyles.last().name != name) return false;
    // the cell formats made for cells that had the style (they name it as theirs) go too, from the end
    while (!m_formatsAdded.isEmpty() && !m_styles.formats.isEmpty() && m_styles.formats.last().xfId == place && m_styles.formats.size() == m_formatsInFile + m_formatsAdded.size()) {
        m_styles.formats.removeLast();
        if (!m_styles.cellXfs.isEmpty()) m_styles.cellXfs.removeLast();
        m_formatsAdded.removeLast();
    }
    m_formatIndexMade = false;
    m_styles.styleXfs.removeLast();
    m_styles.cellStyles.removeLast();
    m_stylesAdded.removeLast();
    return true;
}

bool Workbook::setStyleHidden(const QString &name, bool hidden)
{
    for (CellStyleName &n : m_styles.cellStyles) {
        if (n.name.compare(name, Qt::CaseInsensitive) != 0) continue;
        n.hidden = hidden;
        for (QPair<QString, bool> &v : m_stylesVisibility)
            if (v.first.compare(n.name, Qt::CaseInsensitive) == 0) {
                v.second = hidden;
                return true;
            }
        m_stylesVisibility.append({n.name, hidden});
        return true;
    }
    return false;
}

const QVector<Table> &Workbook::tables() const
{
    if (!m_tablesRead) {
        m_tables = readTables(m_package, m_info, &m_tableNotes);
        m_tablesRead = true;
        m_tablesInFile.clear();
        m_tablePartSet.clear();
        for (const Table &t : m_tables) {
            m_tablesInFile.emplace_back(t.part, t.sheet);
            m_tablePartSet.insert(t.part);
        }
    }
    return m_tables;
}

QVector<CellRange> Workbook::pivotTablesOn(int sheet) const
{
    QVector<CellRange> out;
    if (sheet < 0 || sheet >= m_info.sheets.size() || m_info.sheets[sheet].part.isEmpty()) return out;
    PivotBook &book = pivots();
    for (int i : book.tablesOn(sheet)) {
        CellRange range = book.locationOf(i);
        if (!range.valid) {
            // (not readable: it is taken to be everywhere)
            range.valid = true;
            range.row1 = range.col1 = 0;
            range.row2 = 1048575;
            range.col2 = 16383;
        }
        out.append(range);
    }
    return out;
}

PivotBook &Workbook::pivots() const
{
    if (!m_pivotBook) {
        QVector<QString> parts;
        QStringList names;
        for (const SheetEntry &e : m_info.sheets) {
            parts.append(e.deleted || e.kind != SheetKind::Worksheet ? QString() : e.part);
            names.append(e.deleted ? QString() : e.name);
        }
        m_pivotBook = std::make_shared<PivotBook>(&m_package, parts, names, m_info.dateSystem);
        // (a workbook read from an .ods file has no parts: its tables come from the file's own elements, made from the cells of their sources)
        if (m_foreign) {
            bool least = false;
            const qint64 total = m_foreign->pivotTotal(&least);
            if (total > 0) {
                OdsPivotReport report = addOdsPivots(*this, m_foreign->pivotDefinitions(), total);
                report.totalIsLeast = least;
                m_pivotNote = odsPivotNotice(report);
            }
        }
    }
    return *m_pivotBook;
}

std::map<QString, std::function<QByteArray()>> Workbook::changedPivotPartProducers(const QString &fromFolder, const QString &toFolder) const
{
    if (!m_pivotBook) return {};
    QStringList names;
    for (const SheetEntry &e : m_info.sheets) names.append(e.deleted ? QString() : e.name);
    return m_pivotBook->changedPartProducers(names, fromFolder, toFolder);
}

int Workbook::tableHeaderAt(int sheet, quint32 row, quint32 col, int *column) const
{
    const QVector<Table> &all = tables();
    for (int i = 0; i < all.size(); ++i) {
        const Table &t = all[i];
        if (t.sheet != sheet || t.headerRows < 1 || row != t.row1 || col < t.col1 || col > t.col2) continue;
        const int place = int(col - t.col1);
        if (place >= t.columns.size()) continue;
        if (column) *column = place;
        return i;
    }
    return -1;
}

void Workbook::setTableColumnName(int table, int column, const QString &name)
{
    tables();
    if (table < 0 || table >= m_tables.size() || column < 0 || column >= m_tables[table].columns.size()) return;
    Table &t = m_tables[table];
    const QString was = t.columns[column];
    t.columns[column] = name;
    // (the formulas the table's part keeps for its columns follow the name)
    if (was != name)
        for (TableColumnInfo &c : t.info) {
            if (!c.calcFormula.isEmpty()) c.calcFormula = renameColumnInFormula(c.calcFormula, t.name, was, name, true);
            if (!c.totalsFormula.isEmpty()) c.totalsFormula = renameColumnInFormula(c.totalsFormula, t.name, was, name, true);
        }
}

bool Workbook::tablesAllow(const StructEdit &edit, QString *why) const
{
    for (const Table &t : tables()) {
        CellRange where;
        if (tableAfter(edit, t, &where, why) == TableFate::Refused) return false;
    }
    return true;
}

std::vector<TablePlace> Workbook::moveTables(const StructEdit &edit)
{
    std::vector<TablePlace> before;
    tables();
    for (int i = 0; i < m_tables.size(); ++i) {
        Table &t = m_tables[i];
        CellRange where;
        int totals = t.totalsRows;
        if (tableAfter(edit, t, &where, nullptr, &totals) != TableFate::Moved) continue;
        TablePlace place{nullptr, i, t.row1, t.col1, t.row2, t.col2, t.totalsRows};
        const Table was = t;
        // columns inserted inside the table, or deleted from it: the lists of its columns follow
        using K = StructEdit::Kind;
        if (edit.sheet == t.sheet && edit.kind == K::InsertColumns && edit.first > was.col1 && edit.first <= was.col2) {
            const int at = int(edit.first - was.col1);
            for (quint32 k = 0; k < edit.count; ++k) {
                std::vector<int> ids;
                for (const TableColumnInfo &c : t.info) ids.push_back(c.id);
                t.columns.insert(at + int(k), freshTableColumnName(t.columns, int(t.columns.size()) + 1));
                TableColumnInfo ci;
                ci.id = nextFreeId(ids);
                t.info.insert(at + int(k), ci);
            }
            for (FilterColumn &fc : t.filter.columns)
                if (int(fc.column) >= at) fc.column += edit.count;
            place.whole = std::make_shared<Table>(was);
        } else if (edit.sheet == t.sheet && edit.kind == K::DeleteColumns && edit.first <= was.col2 && edit.first + edit.count - 1 >= was.col1) {
            const int from = int(std::max(edit.first, was.col1) - was.col1), to = int(std::min(edit.first + edit.count - 1, was.col2) - was.col1);
            for (int k = to; k >= from; --k) {
                t.columns.removeAt(k);
                t.info.removeAt(k);
            }
            QVector<FilterColumn> kept;
            for (FilterColumn fc : t.filter.columns) {
                if (int(fc.column) >= from && int(fc.column) <= to) continue;
                if (int(fc.column) > to) fc.column -= quint32(to - from + 1);
                kept.append(fc);
            }
            t.filter.columns = kept;
            place.whole = std::make_shared<Table>(was);
        }
        before.push_back(place);
        t.row1 = where.row1;
        t.col1 = where.col1;
        t.row2 = where.row2;
        t.col2 = where.col2;
        t.totalsRows = totals;
        // a formula a column holds for its cells follows the cells it names (a reference to cells moves with them)
        if (edit.kind != K::Move) {
            QStringList names;
            for (const SheetEntry &se : m_info.sheets) names << se.name;
            for (TableColumnInfo &c : t.info) {
                if (c.calcFormula.isEmpty() || edit.sheet != t.sheet) continue;
                const QString moved = adjustFormula(c.calcFormula, t.sheet, names, edit, nullptr, false);
                if (moved == c.calcFormula) continue;
                if (!before.back().whole) before.back().whole = std::make_shared<Table>(was);
                c.calcFormula = moved;
            }
        }
    }
    return before;
}

void Workbook::putTablesBack(const std::vector<TablePlace> &places)
{
    tables();
    for (const TablePlace &p : places) {
        if (p.table < 0 || p.table >= m_tables.size()) continue;
        Table &t = m_tables[p.table];
        if (p.whole) {
            // (the copy was made when the edit was done and says what the file had then; if a save came since, the file has the table the edit left, and that is what the live table says of it)
            const Table live = std::move(t);
            t = *p.whole;
            if (live.fileSignature != t.fileSignature) {
                t.fileSignature = live.fileSignature;
                t.copyOfPart = live.copyOfPart;
                t.fileColumns = live.fileColumns;
                t.fileRow1 = live.fileRow1;
                t.fileCol1 = live.fileCol1;
                t.fileRow2 = live.fileRow2;
                t.fileCol2 = live.fileCol2;
                t.fileTotalsRows = live.fileTotalsRows;
                // (a column the part still has keeps its element; one it lost is made again)
                for (TableColumnInfo &ci : t.info) {
                    ci.src = -1;
                    for (const TableColumnInfo &now : live.info)
                        if (now.id == ci.id) {
                            ci.src = now.src;
                            break;
                        }
                }
            }
            continue;
        }
        t.row1 = p.row1;
        t.col1 = p.col1;
        t.row2 = p.row2;
        t.col2 = p.col2;
        t.totalsRows = p.totalsRows;
    }
}

std::map<QString, QByteArray> Workbook::changedTableParts() const
{
    std::map<QString, QByteArray> out;
    if (!m_tablesRead) return out;
    for (const Table &t : m_tables) {
        if (t.fileSignature.isEmpty() || tableSignature(t) == t.fileSignature) continue;
        if (!m_tablePartSet.contains(t.part)) continue;   // (a table made here: addedTables)
        bool ok = false;
        Table written = t;
        written.filter = fileFilter(t.filter);   // (the places of its colors' formats as the file has them)
        const QByteArray bytes = writeTablePart(written, m_package.part(t.part), &ok);
        if (ok) out[t.part] = bytes;
    }
    return out;
}

void Workbook::setTableAt(int index, const Table &table)
{
    tables();
    if (index >= 0 && index < m_tables.size()) m_tables[index] = table;
}

int Workbook::insertTable(int index, const Table &table)
{
    tables();
    if (index < 0 || index > m_tables.size()) index = int(m_tables.size());
    m_tables.insert(index, table);
    return index;
}

void Workbook::eraseTable(int index)
{
    tables();
    if (index >= 0 && index < m_tables.size()) m_tables.removeAt(index);
}

QString Workbook::freshTablePart() const
{
    tables();
    QSet<QString> taken;
    for (const QString &n : m_package.partNames()) taken.insert(n.toLower());
    for (const Table &t : m_tables) taken.insert(t.part.toLower());
    for (const auto &p : m_tablesInFile) taken.insert(p.first.toLower());
    for (int n = 1;; ++n) {
        const QString part = QStringLiteral("/xl/tables/table%1.xml").arg(n);
        if (!taken.contains(part.toLower())) return part;
    }
}

int Workbook::freshTableId() const
{
    tables();
    std::vector<int> ids;
    for (const Table &t : m_tables) ids.push_back(t.id);
    return nextFreeId(ids);
}

std::vector<Workbook::TableAdd> Workbook::addedTables() const
{
    std::vector<TableAdd> out;
    if (!m_tablesRead) return out;
    for (const Table &t : m_tables) {
        if (m_tablePartSet.contains(t.part)) continue;
        bool ok = false;
        Table written = t;
        written.filter = fileFilter(t.filter);
        const QByteArray bytes = writeTablePart(written, t.copyOfPart.isEmpty() ? QByteArray() : m_package.part(t.copyOfPart), &ok, !t.copyOfPart.isEmpty());
        if (ok) out.push_back({t.sheet, t.part, bytes});
    }
    return out;
}

std::vector<Workbook::TableGone> Workbook::removedTables() const
{
    std::vector<TableGone> out;
    if (!m_tablesRead) return out;
    QSet<QString> now;
    for (const Table &t : m_tables) now.insert(t.part);
    for (const auto &p : m_tablesInFile)
        if (!now.contains(p.first)) out.push_back({p.second, p.first});
    return out;
}

void Workbook::savedTo(const Package &package, const SavedCounts &counts)
{
    const int strings = counts.strings, numberFormats = counts.numberFormats, cellFormats = counts.cellFormats;
    m_package = package;
    m_slicerCachesRead = false;   // (the parts are those of the file just written)
    m_slicerCaches.clear();
    m_slicerViews.clear();
    // (the drawings of header pictures and their images are read again from the file just written)
    {
        QMutexLocker lock(&m_headerImages->mutex);
        m_headerImages->drawings.clear();
        m_headerImages->images.clear();
        m_headerImages->bytes = 0;
    }
    // (the tables stay as they are, with the file's state now what they are; their places are what the steps of Undo name)
    if (m_tablesRead) {
        m_tablesInFile.clear();
        m_tablePartSet.clear();
        for (Table &t : m_tables) {
            m_tablesInFile.emplace_back(t.part, t.sheet);
            m_tablePartSet.insert(t.part);
            t.fileSignature = tableSignature(t);
            t.copyOfPart.clear();
            for (int i = 0; i < t.info.size(); ++i) t.info[i].src = i;   // (the part has the columns in the order the table has them now)
            t.fileColumns = t.columns;
            t.fileRow1 = t.row1;
            t.fileCol1 = t.col1;
            t.fileRow2 = t.row2;
            t.fileCol2 = t.col2;
            t.fileTotalsRows = t.totalsRows;
        }
    }
    if (m_pivotBook) {
        // (the pivot tables and caches the file has are those just written)
        QStringList names;
        for (const SheetEntry &e : m_info.sheets) names.append(e.deleted ? QString() : e.name);
        m_pivotBook->markSaved(names);
    }
    m_sharedInFile += strings;
    m_formatsInFile += cellFormats;
    m_fontsInFile += counts.fonts;
    m_fillsInFile += counts.fills;
    m_bordersInFile += counts.borders;
    m_styleXfsInFile += counts.styles;
    m_dxfFileCount += qint32(m_dxfPending.size());   // (the formats the save wrote are the file's, at the places it gave them)
    m_dxfPending.clear();
    m_tableStylesAdded = m_tableStylesAdded.mid(counts.tableStyles);
    m_tableStyleDxfsBefore = m_tableStyleDxfsBefore.mid(counts.tableStyles);
    m_sharedAdded = m_sharedAdded.mid(strings);
    m_numFmtsAdded = m_numFmtsAdded.mid(numberFormats);
    m_formatsAdded = m_formatsAdded.mid(cellFormats);
    m_fontsAdded = m_fontsAdded.mid(counts.fonts);
    m_fontFileNames.clear();   // (the file has the names the fonts have now)
    m_fileFont.reset();        // (and the base look, and the looks of its styles, as they are now)
    m_fileFormat.reset();
    m_stylesChanged.clear();
    m_fontTextRenames.clear();
    m_themeMajorInFile = m_styles.majorFont;
    m_themeMinorInFile = m_styles.minorFont;
    // (what the file written has of the theme is what it was told to write; a file that has no theme part leaves the workbook its own, to be written by a later save)
    if (hasTheme()) {
        const QByteArray written = m_package.part(m_themePartName);
        if (!written.isEmpty()) m_themeXml = written;
    }
    m_fillsAdded = m_fillsAdded.mid(counts.fills);
    m_bordersAdded = m_bordersAdded.mid(counts.borders);
    m_stylesAdded = m_stylesAdded.mid(counts.styles);
    m_sharedAddedAt.clear();
    for (int i = 0; i < m_sharedAdded.size(); ++i) m_sharedAddedAt.insert(m_sharedAdded[i], qint32(m_sharedInFile + i));
    // The sheets: the file has them as they are now (in the order of the tabs, by the names they have); one deleted is not in it.
    {
        const int active = activeTabNow();
        for (SheetEntry &e : m_info.sheets) {
            if (e.deleted) {
                e.part.clear();
                e.relId.clear();
                e.fileName.clear();
                continue;
            }
            e.isNew = false;
            e.fileName = e.name;
        }
        m_info.fileOrder = m_info.order;
        m_info.activeTab = active;
        m_info.firstSheet = 0;
    }
}

// The print area and the titles that the names of the workbook give the sheet.
static void applyPrintNames(const WorkbookInfo &info, int index, Sheet *out)
{
    const QString &sheetName = info.sheets[index].name;
    for (const DefinedName &n : info.definedNames) {
        if (n.localSheet != index) continue;
        if (n.name.compare(QLatin1String("_xlnm.Print_Area"), Qt::CaseInsensitive) == 0) readPrintAreaText(n.ref, sheetName, &out->page);
        else if (n.name.compare(QLatin1String("_xlnm.Print_Titles"), Qt::CaseInsensitive) == 0) readPrintTitlesText(n.ref, sheetName, &out->page);
    }
}

namespace {

// The cell metadata of the workbook's metadata part that mark a dynamic array: the numbers a cell's `cm` says (from 1). A cell's metadata is a list of (type, index) pairs: the type is a place (from 1) in
// the list of types, and the index a place (from 0) in the future metadata of that type's name; the dynamic array type is XLDAPR, and its properties say fDynamic.
QSet<int> readDynamicCellMetadata(const Package &package, const QString &mainPart)
{
    QSet<int> out;
    QString part;
    for (const Relationship &rel : package.relationshipsOfType(mainPart, QStringLiteral("/sheetMetadata")))
        if (!rel.external && package.hasPart(rel.target)) {
            part = rel.target;
            break;
        }
    if (part.isEmpty() && package.hasPart(QStringLiteral("xl/metadata.xml"))) part = QStringLiteral("xl/metadata.xml");
    if (part.isEmpty()) return out;
    const QByteArray xml = package.part(part);
    if (xml.isEmpty() || xml.size() > (4 << 20)) return out;
    QXmlStreamReader r(xml);
    QStringList types;                         // the names of the metadata types, in order
    QHash<QString, QVector<bool>> dynamicOf;   // by the name of a type: for each of its future metadata, whether it says fDynamic
    QVector<QVector<QPair<int, int>>> cells;   // the metadata of each cell: its (type, index) pairs
    QString section;
    QString future;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isEndElement()) {
            const QStringView name = r.name();
            if (name == QLatin1String("futureMetadata") || name == QLatin1String("cellMetadata")) section.clear();
            continue;
        }
        if (!r.isStartElement()) continue;
        const QStringView name = r.name();
        if (name == QLatin1String("metadataType")) {
            types.append(r.attributes().value(QLatin1String("name")).toString());
        } else if (name == QLatin1String("futureMetadata")) {
            section = QStringLiteral("future");
            future = r.attributes().value(QLatin1String("name")).toString();
            dynamicOf[future];
        } else if (name == QLatin1String("cellMetadata")) {
            section = QStringLiteral("cell");
        } else if (name == QLatin1String("bk")) {
            if (section == QLatin1String("future")) dynamicOf[future].append(false);
            else if (section == QLatin1String("cell")) cells.append(QVector<QPair<int, int>>());
        } else if (name == QLatin1String("dynamicArrayProperties") && section == QLatin1String("future")) {
            QVector<bool> &list = dynamicOf[future];
            const QString f = r.attributes().value(QLatin1String("fDynamic")).toString();
            if (!list.isEmpty() && (f == QLatin1String("1") || f == QLatin1String("true"))) list.last() = true;
        } else if (name == QLatin1String("rc") && section == QLatin1String("cell") && !cells.isEmpty()) {
            cells.last().append(QPair<int, int>(r.attributes().value(QLatin1String("t")).toInt(), r.attributes().value(QLatin1String("v")).toInt()));
        }
    }
    for (int i = 0; i < cells.size() && i < 1000000; ++i)
        for (const auto &[type, index] : cells[i]) {
            if (type < 1 || type > types.size() || types[type - 1] != QLatin1String("XLDAPR")) continue;
            const QVector<bool> list = dynamicOf.value(QStringLiteral("XLDAPR"));
            if (index >= 0 && index < list.size() && list[index]) out.insert(i + 1);
        }
    return out;
}

} // namespace

QSet<int> Workbook::dynamicCellMetadata() const { return m_xls || m_foreign ? QSet<int>() : readDynamicCellMetadata(m_package, m_mainPart); }

bool Workbook::hasMetadataPart() const
{
    if (m_xls || m_foreign) return false;
    return !m_package.relationshipsOfType(m_mainPart, QStringLiteral("/sheetMetadata")).isEmpty();
}

bool Workbook::readSheet(int index, Sheet *out, const std::function<bool(qint64)> &progress, qint64 stopAfterRow, qint64 screenRows) const
{
    *out = Sheet();
    if (index < 0 || index >= m_info.sheets.size()) {
        out->error = QCoreApplication::translate("Sheet", "There is no such sheet.");
        return false;
    }
    if (m_xls || m_foreign) {
        const bool ok = m_xls ? m_xls->readSheet(index, m_limits, progress, out, m_oleStorages.get()) : m_foreign->readSheet(index, m_limits, progress, stopAfterRow, screenRows, out);
        if (m_xls && !(m_oldKept && m_oldKept->hasProject())) out->codeName.clear();
        applyPrintNames(m_info, index, out);
        out->protection.enabled = out->isProtected;   // (the older kinds of file say only whether)
        return ok;
    }
    const SheetEntry &entry = m_info.sheets[index];
    // A sheet of a chart has no cells, nor has one the file names with no part to hold it (a module of macros that is listed as a sheet has no relationship).
    if (entry.kind == SheetKind::Chartsheet && !entry.part.isEmpty()) {
        // (a chart sheet has no cells; what it says of printing is kept: the paper, margins, and header and footer)
        if (const auto device = m_package.openPart(entry.part)) {
            ReadOptions chartOptions;
            chartOptions.limits = m_limits;
            chartOptions.dateSystem = m_info.dateSystem;
            Sheet chart;
            if (readSheetPart(device.get(), chartOptions, &chart)) out->page = chart.page;
        }
        applyPrintNames(m_info, index, out);
        return true;
    }
    if (entry.kind == SheetKind::Chartsheet || entry.relId.isEmpty()) return true;
    if (entry.part.isEmpty()) {
        out->error = QCoreApplication::translate("Sheet", "The sheet's part is not in the file.");
        return false;
    }
    const auto device = m_package.openPart(entry.part);
    if (!device) {
        out->error = QCoreApplication::translate("Sheet", "The sheet's part is not in the file.");
        return false;
    }
    ReadOptions options;
    options.limits = m_limits;
    options.dateSystem = m_info.dateSystem;
    options.sparklineBudget = m_sparklineBudget;
    options.sparklineSheet = index;
    options.progress = progress;
    options.stopAfterRow = stopAfterRow;
    options.screenRows = screenRows;
    options.dynamicCells = readDynamicCellMetadata(m_package, m_mainPart);
    const bool ok = readSheetPart(device.get(), options, out);
    // a row that is hidden among the rows of a table that has a filter with conditions was hidden by that filter, not by hand
    for (const Table &t : tables()) {
        if (t.sheet != index || !t.filterButtons || t.headerRows == 0 || t.filter.conditionColumns().isEmpty() || !t.hasData()) continue;
        for (RowSpec &spec : out->rowSpecs)
            if (spec.hidden && spec.row >= t.dataFirst() && qint64(spec.row) <= t.dataLast()) {
                spec.filtered = true;
                spec.hand = false;
            }
    }
    applyPrintNames(m_info, index, out);
    if (!out->page.headerFooter.drawingRel.isEmpty()) readHeaderPictures(entry.part, &out->page.headerFooter);
    if (!out->page.background.rel.isEmpty()) readBackground(entry.part, &out->page);
    if (!out->links.isEmpty()) {
        // the addresses outside the workbook are in the sheet's relationships
        QHash<QString, QString> targets;
        for (const Relationship &rel : m_package.relationships(entry.part))
            if (rel.external && rel.type.endsWith(QLatin1String("/hyperlink"))) targets.insert(rel.id, rel.target);
        QVector<LinkSpec> kept;
        for (LinkSpec &link : out->links) {
            if (!link.relId.isEmpty()) {
                const QString target = targets.value(link.relId);
                if (target.size() > kMaxLinkTarget) continue;
                link.target = target;
                link.relId.clear();
            }
            if (link.target.isEmpty() && link.location.isEmpty()) continue;
            kept.push_back(std::move(link));
        }
        // the links of all the sheets are held to one budget
        qint64 others = 0;
        {
            QMutexLocker locker(&m_linkBudget->lock);
            for (const auto &entry : m_linkBudget->perSheet)
                if (entry.first != index) others += entry.second;
        }
        qint64 mine = 0;
        QVector<LinkSpec> within;
        for (LinkSpec &link : kept) {
            const qint64 cost = qint64(link.target.size() + link.location.size() + link.display.size() + link.tip.size()) * 2 + 64;
            if (others + mine + cost > m_limits.linkBytes) continue;
            mine += cost;
            within.push_back(std::move(link));
        }
        {
            QMutexLocker locker(&m_linkBudget->lock);
            m_linkBudget->perSheet[index] = mine;
        }
        out->links = std::move(within);
    }
    return ok;
}

} // namespace jp::office::sheet
