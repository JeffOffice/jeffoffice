#include "wml/wml.h"

#include "wml/xmltree.h"

#include <QCryptographicHash>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <tuple>

namespace jp::office::wml {

namespace {

int rankIn(const QByteArray &name, const char *const *names, int count, int unknown)
{
    for (int i = 0; i < count; ++i)
        if (name == names[i]) return i;
    return unknown;
}

QByteArray valAttr(const char *name, const QString &v) { return QByteArray(" w:") + name + "=\"" + escapeXml(v, true) + '"'; }
QByteArray intAttr(const char *name, int v) { return QByteArray(" w:") + name + "=\"" + QByteArray::number(v) + '"'; }

QByteArray onOff(const char *name, bool v) { return QByteArray("<w:") + name + (v ? "/>" : " w:val=\"0\"/>"); }
QByteArray valEl(const char *name, const QString &v) { return QByteArray("<w:") + name + valAttr("val", v) + "/>"; }
QByteArray intEl(const char *name, int v) { return QByteArray("<w:") + name + intAttr("val", v) + "/>"; }

// Children with their ranks, written in rank order (ties in the order they were added).
struct Parts {
    QVector<RawChild> items;
    void add(int rank, const QByteArray &xml) { items.push_back({rank, xml}); }
    QByteArray joined() const
    {
        QVector<RawChild> sorted = items;
        std::stable_sort(sorted.begin(), sorted.end(), [](const RawChild &a, const RawChild &b) { return a.rank < b.rank; });
        QByteArray out;
        for (const RawChild &c : std::as_const(sorted)) out += c.xml;
        return out;
    }
};

QString normalJc(const QString &jc)
{
    if (jc.isEmpty() || jc == QLatin1String("start")) return QStringLiteral("left");
    if (jc == QLatin1String("end")) return QStringLiteral("right");
    return jc;
}

} // namespace

int paraChildRank(const QByteArray &name)
{
    static const char *const names[] = {"pStyle", "keepNext", "keepLines", "pageBreakBefore", "framePr", "widowControl", "numPr", "suppressLineNumbers", "pBdr", "shd",
                                        "tabs", "suppressAutoHyphens", "kinsoku", "wordWrap", "overflowPunct", "topLinePunct", "autoSpaceDE", "autoSpaceDN", "bidi",
                                        "adjustRightInd", "snapToGrid", "spacing", "ind", "contextualSpacing", "mirrorIndents", "suppressOverlap", "jc", "textDirection",
                                        "textAlignment", "textboxTightWrap", "outlineLvl", "divId", "cnfStyle", "rPr", "sectPr", "pPrChange"};
    return rankIn(name, names, int(sizeof names / sizeof *names), 100);
}

int runChildRank(const QByteArray &name)
{
    static const char *const names[] = {"rStyle", "rFonts", "b", "bCs", "i", "iCs", "caps", "smallCaps", "strike", "dstrike", "outline", "shadow", "emboss", "imprint",
                                        "noProof", "snapToGrid", "vanish", "webHidden", "color", "spacing", "w", "kern", "position", "sz", "szCs", "highlight", "u",
                                        "effect", "bdr", "shd", "fitText", "vertAlign", "rtl", "cs", "em", "lang", "eastAsianLayout", "specVanish", "oMath"};
    // (The marks of a tracked change on a paragraph mark come before the rest, and the record of a change to the properties after it.)
    if (name == "ins") return -4;
    if (name == "del") return -3;
    if (name == "moveFrom") return -2;
    if (name == "moveTo") return -1;
    if (name == "rPrChange") return 1000;
    return rankIn(name, names, int(sizeof names / sizeof *names), 500);
}

int sectionChildRank(const QByteArray &name)
{
    static const char *const names[] = {"headerReference", "footnotePr", "endnotePr", "type", "pgSz", "pgMar", "paperSrc", "pgBorders", "lnNumType", "pgNumType",
                                        "cols", "formProt", "vAlign", "noEndnote", "titlePg", "textDirection", "bidi", "rtlGutter", "docGrid", "printerSettings",
                                        "sectPrChange"};
    if (name == "footerReference") return 0;
    return rankIn(name, names, int(sizeof names / sizeof *names), 100);
}

// ---- a section's paper source

namespace {
// The first w:paperSrc among a section's properties: where it is, the prefix it is written with, and its attributes as written (name, then the value with its quotes).
struct PaperSrc {
    int at = -1;
    QString prefix;
    QVector<QPair<QString, QString>> attrs;
};

PaperSrc paperSrcOf(const SectionProps &p)
{
    static const QRegularExpression isSrc(QStringLiteral("^<((?:[\\w.-]+:)?)paperSrc\\b([^>]*?)/?>")), attr(QStringLiteral("([\\w.:-]+)\\s*=\\s*(\"[^\"]*\"|'[^']*')"));
    PaperSrc out;
    for (int i = 0; i < p.extra.size() && out.at < 0; ++i) {
        const QRegularExpressionMatch head = isSrc.match(QString::fromUtf8(p.extra[i].xml.left(600)));
        if (!head.hasMatch()) continue;
        out.at = i;
        out.prefix = head.captured(1);
        for (QRegularExpressionMatchIterator it = attr.globalMatch(head.captured(2)); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            out.attrs.push_back({m.captured(1), m.captured(2)});
        }
    }
    return out;
}

bool isAttrNamed(const QString &qualified, const QString &local)
{
    return qualified == local || qualified.endsWith(QLatin1Char(':') + local);
}
}

std::optional<int> paperSourceOf(const SectionProps &p, bool firstPage)
{
    const PaperSrc src = paperSrcOf(p);
    for (const auto &a : src.attrs)
        if (isAttrNamed(a.first, firstPage ? QStringLiteral("first") : QStringLiteral("other"))) {
            bool ok = false;
            const qint64 v = a.second.mid(1, a.second.size() - 2).trimmed().toLongLong(&ok);
            if (ok && v >= std::numeric_limits<int>::min() && v <= std::numeric_limits<int>::max()) return int(v);
            return std::nullopt;
        }
    return std::nullopt;
}

void setPaperSource(SectionProps *p, bool firstPage, std::optional<int> tray)
{
    PaperSrc src = paperSrcOf(*p);
    const QString local = firstPage ? QStringLiteral("first") : QStringLiteral("other");
    for (int i = int(src.attrs.size()) - 1; i >= 0; --i)
        if (isAttrNamed(src.attrs[i].first, local)) src.attrs.removeAt(i);
    if (tray) src.attrs.push_back({(src.at >= 0 ? src.prefix : QStringLiteral("w:")) + local, QLatin1Char('"') + QString::number(*tray) + QLatin1Char('"')});
    // (first, then other, as the standard writes them; attributes that are not known follow)
    std::stable_sort(src.attrs.begin(), src.attrs.end(), [](const auto &a, const auto &b) {
        auto rank = [](const QString &n) { return isAttrNamed(n, QStringLiteral("first")) ? 0 : isAttrNamed(n, QStringLiteral("other")) ? 1 : 2; };
        return rank(a.first) < rank(b.first);
    });
    QByteArray xml;
    if (!src.attrs.isEmpty()) {
        xml = "<" + (src.at >= 0 ? src.prefix : QStringLiteral("w:")).toUtf8() + "paperSrc";
        for (const auto &a : std::as_const(src.attrs)) xml += " " + a.first.toUtf8() + "=" + a.second.toUtf8();
        xml += "/>";
    }
    if (src.at >= 0) {
        if (xml.isEmpty()) p->extra.removeAt(src.at);
        else p->extra[src.at].xml = xml;
    } else if (!xml.isEmpty()) {
        p->extra.push_back({sectionChildRank("paperSrc"), xml});
    }
}

// ---- headers and footers

bool HeaderRefs::any() const
{
    for (int i = 0; i < 3; ++i)
        if (!header[i].isEmpty() || !footer[i].isEmpty()) return true;
    return false;
}

HeaderRefs headerRefsOf(const SectionProps &section)
{
    static const QRegularExpression tag(QStringLiteral("^<(?:[\\w.-]+:)?(header|footer)Reference\\b([^>]*)>"));
    static const QRegularExpression type(QStringLiteral("[\\s:]type\\s*=\\s*[\"']([^\"']*)[\"']")), id(QStringLiteral("[\\s:]id\\s*=\\s*[\"']([^\"']*)[\"']"));
    HeaderRefs out;
    for (const RawChild &c : section.extra) {
        const QRegularExpressionMatch m = tag.match(QString::fromUtf8(c.xml.left(2000)));
        if (!m.hasMatch()) continue;
        const QString attrs = m.captured(2), kind = type.match(attrs).captured(1), rid = id.match(attrs).captured(1);
        const int slot = kind == QLatin1String("first") ? 1 : kind == QLatin1String("even") ? 2 : 0;
        if (rid.isEmpty()) continue;
        (m.captured(1) == QLatin1String("header") ? out.header : out.footer)[slot] = rid;
    }
    return out;
}

void setHeaderReference(SectionProps *section, bool footer, int slot, const QString &relationshipId)
{
    static const QRegularExpression tag(QStringLiteral("^<(?:[\\w.-]+:)?(header|footer)Reference\\b([^>]*)>"));
    static const QRegularExpression type(QStringLiteral("[\\s:]type\\s*=\\s*[\"']([^\"']*)[\"']"));
    slot = std::clamp(slot, 0, 2);
    const char *const kinds[] = {"default", "first", "even"};
    const char *element = footer ? "footer" : "header";
    // The references of this kind and slot go (a file may state one twice); the new one goes after the last of its element's, the header ones before the footer ones.
    int lastHeader = -1, lastOfKind = -1;
    for (int i = 0; i < section->extra.size();) {
        const QRegularExpressionMatch m = tag.match(QString::fromUtf8(section->extra[i].xml.left(2000)));
        if (!m.hasMatch()) {
            ++i;
            continue;
        }
        const QString kind = type.match(m.captured(2)).captured(1);
        const int at = kind == QLatin1String("first") ? 1 : kind == QLatin1String("even") ? 2 : 0;
        if (m.captured(1) == QLatin1String(element) && at == slot) {
            section->extra.removeAt(i);
            continue;
        }
        if (m.captured(1) == QLatin1String("header")) lastHeader = i;
        if (m.captured(1) == QLatin1String(element)) lastOfKind = i;
        ++i;
    }
    if (relationshipId.isEmpty()) return;
    RawChild ref;
    ref.rank = 0;
    ref.xml = QByteArray("<w:") + element + "Reference w:type=\"" + kinds[slot] + "\" r:id=\"" + relationshipId.toUtf8() + "\"/>";
    int where = 0;
    if (lastOfKind >= 0) where = lastOfKind + 1;
    else if (footer && lastHeader >= 0) where = lastHeader + 1;
    // (Before anything else of the same rank that is not a reference of either kind: they are the first of the section's children.)
    section->extra.insert(where, ref);
}

namespace {
// The children of a settings part's root, in order, with where each is: [begin, end) in the bytes, and its local name.
struct SettingsChild {
    QByteArray name;
    qsizetype begin, end;
};

bool settingsChildren(const QByteArray &xml, QVector<SettingsChild> *out, qsizetype *rootEndStart, QByteArray *prefix)
{
    qsizetype i = 0;
    const qsizetype n = xml.size();
    // The root's start tag (past the declaration and comments).
    while (i < n) {
        const qsizetype lt = xml.indexOf('<', i);
        if (lt < 0 || lt + 1 >= n) return false;
        if (xml[lt + 1] == '?') { i = xml.indexOf("?>", lt); if (i < 0) return false; i += 2; continue; }
        if (xml[lt + 1] == '!') { i = xml.indexOf("-->", lt); if (i < 0) return false; i += 3; continue; }
        i = lt;
        break;
    }
    if (i >= n) return false;
    qsizetype nameEnd = i + 1;
    while (nameEnd < n && xml[nameEnd] != ' ' && xml[nameEnd] != '>' && xml[nameEnd] != '/' && xml[nameEnd] != '\t' && xml[nameEnd] != '\r' && xml[nameEnd] != '\n') ++nameEnd;
    const QByteArray qname = xml.mid(i + 1, nameEnd - i - 1);
    const qsizetype colon = qname.indexOf(':');
    *prefix = colon >= 0 ? qname.left(colon + 1) : QByteArray();
    const qsizetype rootClose = xml.indexOf('>', nameEnd);
    if (rootClose < 0 || xml[rootClose - 1] == '/') return false;
    i = rootClose + 1;
    while (i < n) {
        const qsizetype lt = xml.indexOf('<', i);
        if (lt < 0) return false;
        if (xml[lt + 1] == '/') {
            *rootEndStart = lt;
            return true;
        }
        if (xml[lt + 1] == '!' || xml[lt + 1] == '?') {
            const qsizetype close = xml.indexOf(xml[lt + 1] == '!' ? "-->" : "?>", lt);
            if (close < 0) return false;
            i = close + (xml[lt + 1] == '!' ? 3 : 2);
            continue;
        }
        // A child: to the end of its tag, then (unless it is self-closing) to the end that matches.
        qsizetype e = lt + 1;
        while (e < n && xml[e] != ' ' && xml[e] != '>' && xml[e] != '/' && xml[e] != '\t' && xml[e] != '\r' && xml[e] != '\n') ++e;
        QByteArray name = xml.mid(lt + 1, e - lt - 1);
        if (const qsizetype c = name.indexOf(':'); c >= 0) name = name.mid(c + 1);
        qsizetype depth = 0, at = lt;
        for (;;) {
            const qsizetype open = xml.indexOf('<', at);
            if (open < 0) return false;
            if (xml[open + 1] == '!' || xml[open + 1] == '?') {
                const qsizetype close = xml.indexOf(xml[open + 1] == '!' ? "-->" : "?>", open);
                if (close < 0) return false;
                at = close + (xml[open + 1] == '!' ? 3 : 2);
                continue;
            }
            const qsizetype gt = xml.indexOf('>', open);
            if (gt < 0) return false;
            if (xml[open + 1] == '/') --depth;
            else if (xml[gt - 1] != '/') ++depth;
            at = gt + 1;
            if (depth == 0) break;
        }
        out->push_back(SettingsChild{name, lt, at});
        i = at;
    }
    return false;
}
} // namespace

// The settings with the on-or-off element `name` (an empty element of the settings) on or off, in the place the schema gives it: before the first of the elements `later`.
static QByteArray settingsWithFlag(const QByteArray &settings, const QByteArray &name, bool on, const QVector<QByteArray> &later, const QByteArray &value = QByteArray())
{
    // (A setting with a value, not a flag: <w:name w:val="value"/>.)
    auto valued = [&](const QByteArray &prefix) { return value.isEmpty() ? QByteArray() : " " + prefix + "val=\"" + value + "\""; };
    static const char kXml[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
    if (settings.trimmed().isEmpty()) {
        if (!on) return QByteArray();
        return QByteArray(kXml) + "<w:settings xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><w:" + name + valued("w:") + "/></w:settings>";
    }
    // A part that is one empty element: made one with a start and an end for the setting to be in.
    {
        qsizetype at = 0;
        for (;;) {
            at = settings.indexOf('<', at);
            if (at < 0 || at + 1 >= settings.size()) break;
            if (settings[at + 1] == '?') {
                at = settings.indexOf("?>", at);
                if (at < 0) break;
                at += 2;
                continue;
            }
            if (settings[at + 1] == '!') {
                at = settings.indexOf("-->", at);
                if (at < 0) break;
                at += 3;
                continue;
            }
            const qsizetype close = settings.indexOf('>', at);
            if (close > at && settings[close - 1] == '/') {
                if (!on) return settings;
                QByteArray open = settings.mid(at, close - 1 - at).trimmed();
                const qsizetype space = open.indexOf(' ');
                const QByteArray qname = open.mid(1, space < 0 ? -1 : space - 1);
                const qsizetype colon = qname.indexOf(':');
                const QByteArray qualified = colon >= 0 ? qname.left(colon + 1) : QByteArray();
                return settings.left(at) + open + ">" + "<" + qualified + name + valued(qualified) + "/></" + qname + ">" + settings.mid(close + 1);
            }
            break;
        }
    }
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (!settingsChildren(settings, &children, &rootEnd, &prefix)) return settings;
    const QByteArray element = "<" + prefix + name + valued(prefix) + "/>";
    for (const SettingsChild &c : children) {
        if (c.name != name) continue;
        if (!on) return settings.left(c.begin) + settings.mid(c.end);
        if (settings.mid(c.begin, c.end - c.begin) == element) return settings;
        return settings.left(c.begin) + element + settings.mid(c.end);
    }
    if (!on) return settings;
    qsizetype at = rootEnd;
    for (const SettingsChild &c : children) {
        if (later.contains(c.name)) {
            at = c.begin;
            break;
        }
    }
    return settings.left(at) + element + settings.mid(at);
}


QByteArray settingsWithEvenAndOddHeaders(const QByteArray &settings, bool on)
{
    // The elements the schema puts after it.
    static const QVector<QByteArray> later = {"bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets", "drawingGridHorizontalSpacing", "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery",
                                        "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin", "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData",
                                        "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne", "strictFirstAndLastChars", "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture",
                                        "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent", "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving",
                                        "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace", "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr",
                                        "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown",
                                        "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    return settingsWithFlag(settings, "evenAndOddHeaders", on, later);
}

// The elements the schema puts after the facing-pages setting (w:mirrorMargins).
static QVector<QByteArray> afterMirrorMargins()
{
    return QVector<QByteArray>{"alignBordersAndEdges", "bordersDoNotSurroundHeader", "bordersDoNotSurroundFooter", "gutterAtTop", "hideSpellingErrors", "hideGrammaticalErrors",
                                        "activeWritingStyle", "proofState", "formsDesign", "attachedTemplate", "linkStyles", "stylePaneFormatFilter", "stylePaneSortMethod", "documentType", "mailMerge",
                                        "revisionView", "trackRevisions", "doNotTrackMoves", "doNotTrackFormatting", "documentProtection", "autoFormatOverride", "styleLockTheme", "styleLockQFSet",
                                        "defaultTabStop", "autoHyphenation", "consecutiveHyphenLimit", "hyphenationZone", "doNotHyphenateCaps", "showEnvelope", "summaryLength", "clickAndTypeStyle",
                                        "defaultTableStyle", "evenAndOddHeaders", "bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets", "drawingGridHorizontalSpacing",
                                        "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery", "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin",
                                        "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData", "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne",
                                        "strictFirstAndLastChars", "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture", "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent",
                                        "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving", "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace",
                                        "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr", "attachedSchema", "themeFontLang", "clrSchemeMapping",
                                        "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown", "smartTagType", "schemaLibrary", "shapeDefaults",
                                        "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
}

QByteArray settingsWithMirrorMargins(const QByteArray &settings, bool on)
{
    return settingsWithFlag(settings, "mirrorMargins", on, afterMirrorMargins());
}

// The elements the schema puts after the book fold settings.
static QVector<QByteArray> afterBookFold(bool includingSheets)
{
    QVector<QByteArray> later = {"drawingGridHorizontalSpacing", "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery", "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin",
                                 "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData", "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne",
                                 "strictFirstAndLastChars", "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture", "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent",
                                 "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving", "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace",
                                 "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr", "attachedSchema", "themeFontLang", "clrSchemeMapping",
                                 "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown", "smartTagType", "schemaLibrary", "shapeDefaults",
                                 "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    if (includingSheets) later.prepend("bookFoldPrintingSheets");
    return later;
}

QByteArray settingsWithBookFoldPrinting(const QByteArray &settings, bool on)
{
    return settingsWithFlag(settings, "bookFoldPrinting", on, afterBookFold(true));
}

QByteArray settingsWithDrawingGrid(const QByteArray &settings, int twips)
{
    const QVector<QByteArray> after = afterBookFold(false);   // (it starts with the two spacings, horizontal first)
    const QByteArray value = QByteArray::number(std::clamp(twips, kMinGridTwips, kMostGridTwips));
    const QByteArray vertical = settingsWithFlag(settings, "drawingGridVerticalSpacing", true, after.mid(2), value);
    return settingsWithFlag(vertical, "drawingGridHorizontalSpacing", true, after.mid(1), value);
}

QByteArray settingsWithBookFoldPrintingSheets(const QByteArray &settings, int sheets)
{
    return settingsWithFlag(settings, "bookFoldPrintingSheets", sheets > 0, afterBookFold(false), QByteArray::number(sheets));
}

QByteArray settingsWithDisplayBackgroundShape(const QByteArray &settings, bool on)
{
    // The elements the schema puts after it: the printing options, then the ones after mirrorMargins.
    QVector<QByteArray> later = {"printPostScriptOverText", "printFractionalCharacterWidth", "printFormsData", "embedTrueTypeFonts", "embedSystemFonts", "saveSubsetFonts", "saveFormsData", "mirrorMargins"};
    later += afterMirrorMargins();
    return settingsWithFlag(settings, "displayBackgroundShape", on, later);
}

QByteArray settingsWithAutoHyphenation(const QByteArray &settings, bool on)
{
    // The elements the schema puts after it.
    static const QVector<QByteArray> later = {"consecutiveHyphenLimit", "hyphenationZone", "doNotHyphenateCaps", "showEnvelope", "summaryLength", "clickAndTypeStyle", "defaultTableStyle",
                                        "evenAndOddHeaders", "bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets", "drawingGridHorizontalSpacing", "drawingGridVerticalSpacing",
                                        "displayHorizontalDrawingGridEvery", "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin", "drawingGridHorizontalOrigin",
                                        "drawingGridVerticalOrigin", "doNotShadeFormData", "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne", "strictFirstAndLastChars", "noLineBreaksAfter",
                                        "noLineBreaksBefore", "savePreviewPicture", "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent", "alwaysShowPlaceholderText",
                                        "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving", "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace", "updateFields", "hdrShapeDefaults",
                                        "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr", "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats",
                                        "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown", "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags",
                                        "decimalSymbol", "listSeparator"};
    return settingsWithFlag(settings, "autoHyphenation", on, later);
}

// The elements the schema puts after w:autoHyphenation, from the one named on.
static QVector<QByteArray> afterAutoHyphenationFrom(const QByteArray &first)
{
    const QVector<QByteArray> all = {"consecutiveHyphenLimit", "hyphenationZone", "doNotHyphenateCaps", "showEnvelope", "summaryLength", "clickAndTypeStyle", "defaultTableStyle", "evenAndOddHeaders",
                                     "bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets", "drawingGridHorizontalSpacing", "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery",
                                     "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin", "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData",
                                     "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne", "strictFirstAndLastChars", "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture",
                                     "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent", "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving",
                                     "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace", "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr",
                                     "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown",
                                     "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    return all.mid(qMax<qsizetype>(0, all.indexOf(first)));
}

QByteArray settingsWithHyphenationZone(const QByteArray &settings, int twips)
{
    return settingsWithFlag(settings, "hyphenationZone", twips != 360, afterAutoHyphenationFrom("hyphenationZone"), QByteArray::number(twips));
}

QByteArray settingsWithConsecutiveHyphenLimit(const QByteArray &settings, int limit)
{
    return settingsWithFlag(settings, "consecutiveHyphenLimit", limit > 0, afterAutoHyphenationFrom("consecutiveHyphenLimit"), QByteArray::number(limit));
}

QByteArray settingsWithDoNotHyphenateCaps(const QByteArray &settings, bool on)
{
    return settingsWithFlag(settings, "doNotHyphenateCaps", on, afterAutoHyphenationFrom("doNotHyphenateCaps"));
}

QByteArray settingsWithCompatibilityMode(const QByteArray &settings, int mode)
{
    mode = std::clamp(mode, 8, 99);
    const QByteArray value = QByteArray::number(mode);
    const QString text = QString::fromUtf8(settings);
    auto escaped = [](QString v) { return v.replace(QLatin1Char('&'), QLatin1String("&amp;")).replace(QLatin1Char('<'), QLatin1String("&lt;")).replace(QLatin1Char('"'), QLatin1String("&quot;")); };
    // The text is read as XML, token by token, keeping where each element begins and ends (a comment, an end tag, or another element's attributes are what they are, not text to search).
    QXmlStreamReader xml(text);
    struct Place {
        qsizetype start = -1, end = -1;   // the element's start tag
        qsizetype close = -1;             // where its end tag begins
        bool empty = false;
        QString prefix;
    };
    Place root, compat, own, firstLater;
    QString ownQualified;
    QVector<QPair<QString, QString>> ownAttributes;
    QStringList ownNamespaces;
    static const QStringList later = {"docVars", "rsids", "mathPr", "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade",
                                      "captions", "readModeInkLockDown", "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    int depth = 0;
    qsizetype previous = 0, ownStarted = -1;
    bool inCompat = false, found = false;
    auto prefixOf = [](const QXmlStreamReader &r) {
        const QString q = r.qualifiedName().toString();
        return q.size() > r.name().size() ? q.left(q.size() - r.name().size()) : QString();
    };
    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType token = xml.readNext();
        const qsizetype here = xml.characterOffset();
        if (token == QXmlStreamReader::StartElement) {
            const QString name = xml.name().toString();
            if (depth == 0) {
                if (name != QLatin1String("settings") || root.start >= 0) return settings;
                root.start = previous;
                root.end = here;
                root.prefix = prefixOf(xml);
            } else if (depth == 1) {
                if (name == QLatin1String("compat") && compat.start < 0) {
                    compat.start = previous;
                    compat.end = here;
                    compat.prefix = prefixOf(xml);
                    inCompat = true;
                } else if (firstLater.start < 0 && later.contains(name)) {
                    firstLater.start = previous;
                }
            } else if (depth == 2 && inCompat && !found && name == QLatin1String("compatSetting")) {
                for (const QXmlStreamAttribute &a : xml.attributes())
                    if (a.name() == QLatin1String("name") && a.value() == QLatin1String("compatibilityMode")) found = true;
                if (found) {
                    own.start = previous;
                    ownStarted = depth;
                    ownQualified = xml.qualifiedName().toString();
                    for (const QXmlStreamAttribute &a : xml.attributes()) ownAttributes.push_back({a.qualifiedName().toString(), a.name() == QLatin1String("val") ? QString::fromLatin1(value) : a.value().toString()});
                    for (const QXmlStreamNamespaceDeclaration &n : xml.namespaceDeclarations()) ownNamespaces << (n.prefix().isEmpty() ? QStringLiteral(" xmlns=\"%1\"") : QStringLiteral(" xmlns:") + n.prefix() + QStringLiteral("=\"%1\"")).arg(escaped(n.namespaceUri().toString()));
                }
            }
            ++depth;
        } else if (token == QXmlStreamReader::EndElement) {
            --depth;
            // (an element with no content has its end token where its start ended)
            const bool empty = previous == here || text.mid(previous, here - previous).endsWith(QLatin1String("/>"));
            if (depth == 0) {
                root.close = previous;
                root.empty = empty;
            } else if (depth == 1 && inCompat && compat.close < 0 && xml.name() == QLatin1String("compat")) {
                compat.close = previous;
                compat.empty = empty;
                inCompat = false;
            } else if (depth == 2 && found && own.end < 0 && ownStarted == 2) {
                own.end = here;
            }
        }
        previous = here;
    }
    if (xml.hasError() || root.start < 0 || root.close < 0) return settings.trimmed().isEmpty() ? QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><w:settings xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:compat><w:compatSetting w:name=\"compatibilityMode\" w:uri=\"http://schemas.microsoft.com/office/word\" w:val=\"") + value + "\"/></w:compat></w:settings>" : settings;
    QString out = text;
    // The setting is one element of the compat group: its value is changed where it is.
    if (found && own.start >= 0 && own.end > own.start) {
        QString element = QLatin1Char('<') + ownQualified;
        for (const QString &n : std::as_const(ownNamespaces)) element += n;
        for (const auto &a : std::as_const(ownAttributes)) element += QLatin1Char(' ') + a.first + QStringLiteral("=\"") + escaped(a.second) + QLatin1Char('"');
        element += QStringLiteral("/>");
        out.replace(own.start, own.end - own.start, element);
        return out.toUtf8();
    }
    const QString setting = QStringLiteral("<%1compatSetting %1name=\"compatibilityMode\" %1uri=\"http://schemas.microsoft.com/office/word\" %1val=\"%2\"/>").arg(root.prefix, QString::number(mode));
    // A compat group that is there takes it in at its end.
    if (compat.start >= 0 && compat.close >= 0) {
        if (compat.empty) {
            QString open = text.mid(compat.start, compat.end - compat.start);
            open.chop(2);
            out.replace(compat.start, compat.end - compat.start, open + QLatin1Char('>') + setting + QStringLiteral("</%1compat>").arg(compat.prefix));
        } else {
            out.insert(compat.close, setting);
        }
        return out.toUtf8();
    }
    // Else the group is made, before the elements the schema puts after it.
    const QString made = QStringLiteral("<%1compat>%2</%1compat>").arg(root.prefix, setting);
    if (root.empty) {
        QString open = text.mid(root.start, root.end - root.start);
        open.chop(2);
        out.replace(root.start, root.end - root.start, open + QLatin1Char('>') + made + QStringLiteral("</%1settings>").arg(root.prefix));
        return out.toUtf8();
    }
    out.insert(firstLater.start >= 0 ? firstLater.start : root.close, made);
    return out.toUtf8();
}

QByteArray settingsWithTrackRevisions(const QByteArray &settings, bool on)
{
    // The elements the schema puts after it: the rest of the track settings, the protection, and everything from the default tab stop on.
    static const QVector<QByteArray> later = {"doNotTrackMoves", "doNotTrackFormatting", "documentProtection", "autoFormatOverride", "styleLockTheme", "styleLockQFSet", "defaultTabStop", "autoHyphenation",
                                        "consecutiveHyphenLimit", "hyphenationZone", "doNotHyphenateCaps", "showEnvelope", "summaryLength", "clickAndTypeStyle", "defaultTableStyle", "evenAndOddHeaders",
                                        "bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets", "drawingGridHorizontalSpacing", "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery",
                                        "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin", "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData",
                                        "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne", "strictFirstAndLastChars", "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture",
                                        "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent", "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving",
                                        "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace", "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr",
                                        "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown",
                                        "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    return settingsWithFlag(settings, "trackRevisions", on, later);
}

// ---- the ruler guides

namespace {
constexpr int kGuideTextMost = 20000;   // (a line of guides is far shorter: 200 of them are under 3,000 letters)

QByteArray guideNumber(double v)
{
    return QByteArray::number(v, 'g', QLocale::FloatingPointShortest);
}

void addGuide(RulerGuideSet *g, bool horizontal, double at)
{
    if (!std::isfinite(at) || g->h.size() + g->v.size() >= kMostRulerGuides) return;
    at = std::clamp(at, 0.0, kFarthestRulerGuide);
    QVector<double> &list = horizontal ? g->h : g->v;
    if (!list.contains(at)) list.push_back(at);
}

bool isOurs(const QXmlStreamReader &xml, const char *name)
{
    return xml.namespaceUri() == QLatin1String(kTableDecorativeNamespace) && xml.name() == QLatin1String(name);
}

struct GuideScan {
    qsizetype rootBegin = 0, rootEnd = 0, closeStart = 0;   // the root's start tag [rootBegin, rootEnd); where its end tag starts
    bool selfClosing = false;
    QVector<SettingsChild> children;
};

// The end of the tag that starts at `lt` ('>' not counted inside a quoted value), or -1.
qsizetype guideTagEnd(const QByteArray &xml, qsizetype lt)
{
    char quote = 0;
    for (qsizetype k = lt + 1; k < xml.size(); ++k) {
        const char c = xml[k];
        if (quote) {
            if (c == quote) quote = 0;
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '>') {
            return k;
        }
    }
    return -1;
}

// Past a comment, CDATA section, or processing instruction that starts at `lt` (-1: none of them, or not closed).
qsizetype guideSkipMarkup(const QByteArray &xml, qsizetype lt)
{
    auto past = [&](const char *end) { const qsizetype e = xml.indexOf(end, lt); return e < 0 ? qsizetype(-1) : e + qsizetype(qstrlen(end)); };
    if (xml.mid(lt, 4) == "<!--") return past("-->");
    if (xml.mid(lt, 9) == "<![CDATA[") return past("]]>");
    if (xml.mid(lt, 2) == "<?") return past("?>");
    return -1;
}

// The root's start tag and its children as bytes, found with one quote-aware scan (the same one for what the reader counted and for what is cut). false: not a part this can place things in.
bool guideScan(const QByteArray &xml, GuideScan *out)
{
    qsizetype i = 0;
    for (;;) {
        const qsizetype lt = xml.indexOf('<', i);
        if (lt < 0 || lt + 1 >= xml.size()) return false;
        if (xml[lt + 1] == '?' || xml[lt + 1] == '!') {
            i = guideSkipMarkup(xml, lt);
            if (i < 0) return false;
            continue;
        }
        out->rootBegin = lt;
        break;
    }
    const qsizetype gt = guideTagEnd(xml, out->rootBegin);
    if (gt < 0) return false;
    out->rootEnd = gt + 1;
    out->selfClosing = xml[gt - 1] == '/';
    if (out->selfClosing) return true;
    i = out->rootEnd;
    for (;;) {
        const qsizetype lt = xml.indexOf('<', i);
        if (lt < 0 || lt + 1 >= xml.size()) return false;
        if (xml[lt + 1] == '/') {
            out->closeStart = lt;
            return true;
        }
        if (xml[lt + 1] == '?' || xml[lt + 1] == '!') {
            i = guideSkipMarkup(xml, lt);
            if (i < 0) return false;
            continue;
        }
        qsizetype nameEnd = lt + 1;
        while (nameEnd < xml.size() && !strchr(" \t\r\n/>", xml[nameEnd])) ++nameEnd;
        QByteArray name = xml.mid(lt + 1, nameEnd - lt - 1);
        if (const qsizetype c = name.indexOf(':'); c >= 0) name = name.mid(c + 1);
        qsizetype depth = 0, at = lt;
        for (;;) {
            const qsizetype open = xml.indexOf('<', at);
            if (open < 0 || open + 1 >= xml.size()) return false;
            if (xml[open + 1] == '?' || xml[open + 1] == '!') {
                at = guideSkipMarkup(xml, open);
                if (at < 0) return false;
                continue;
            }
            const qsizetype e = guideTagEnd(xml, open);
            if (e < 0) return false;
            if (xml[open + 1] == '/') --depth;
            else if (xml[e - 1] != '/') ++depth;
            at = e + 1;
            if (depth == 0) break;
        }
        out->children.push_back(SettingsChild{name, lt, at});
        i = at;
    }
}

// In the root's start tag text: where the value (inside its quotes) of the attribute `qname` lies, [begin, end), or false.
bool guideAttributeValue(const QByteArray &tag, const QByteArray &qname, qsizetype *begin, qsizetype *end)
{
    qsizetype k = 1;
    while (k < tag.size() && !strchr(" \t\r\n/>", tag[k])) ++k;   // (the element's name)
    for (;;) {
        while (k < tag.size() && strchr(" \t\r\n", tag[k])) ++k;
        qsizetype ne = k;
        while (ne < tag.size() && !strchr(" \t\r\n=/>", tag[ne])) ++ne;
        if (ne == k) return false;
        const QByteArray name = tag.mid(k, ne - k);
        k = ne;
        while (k < tag.size() && strchr(" \t\r\n", tag[k])) ++k;
        if (k >= tag.size() || tag[k] != '=') return false;
        ++k;
        while (k < tag.size() && strchr(" \t\r\n", tag[k])) ++k;
        if (k >= tag.size() || (tag[k] != '"' && tag[k] != '\'')) return false;
        const qsizetype close = tag.indexOf(tag[k], k + 1);
        if (close < 0) return false;
        if (name == qname) {
            *begin = k + 1;
            *end = close;
            return true;
        }
        k = close + 1;
    }
}

QByteArray escapedValue(const QString &v)
{
    return v.toHtmlEscaped().toUtf8().replace("\"", "&quot;");
}
} // namespace

RulerGuideSet settingsRulerGuides(const QByteArray &settings)
{
    RulerGuideSet out;
    if (settings.trimmed().isEmpty()) return out;
    QXmlStreamReader xml(settings);
    if (!xml.readNextStartElement()) return out;
    while (xml.readNextStartElement()) {
        if (!isOurs(xml, "rulerGuides")) {
            xml.skipCurrentElement();
            continue;
        }
        while (xml.readNextStartElement()) {
            if (isOurs(xml, "guide")) {
                const QString dir = xml.attributes().value(QString(), QStringLiteral("dir")).toString();
                bool ok = false;
                const double at = xml.attributes().value(QString(), QStringLiteral("at")).toString().toDouble(&ok);
                if (ok && (dir == QLatin1String("h") || dir == QLatin1String("v"))) addGuide(&out, dir == QLatin1String("h"), at);
            }
            xml.skipCurrentElement();
        }
        break;   // (the first element of the kind is the one)
    }
    return xml.hasError() ? RulerGuideSet() : out;
}

QByteArray settingsWithRulerGuides(const QByteArray &settings, const RulerGuideSet &guides)
{
    static const char kXml[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
    static const char kMc[] = "http://schemas.openxmlformats.org/markup-compatibility/2006";
    static const char kW[] = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
    auto element = [&](const QByteArray &p) {
        QByteArray e = "<" + p + ":rulerGuides>";
        for (const double y : guides.h) e += "<" + p + ":guide dir=\"h\" at=\"" + guideNumber(y) + "\"/>";
        for (const double x : guides.v) e += "<" + p + ":guide dir=\"v\" at=\"" + guideNumber(x) + "\"/>";
        return e + "</" + p + ":rulerGuides>";
    };
    if (settings.trimmed().isEmpty()) {
        if (guides.isEmpty()) return settings;
        return QByteArray(kXml) + "<w:settings xmlns:w=\"" + kW + "\" xmlns:mc=\"" + kMc + "\" xmlns:jwr=\"" + kTableDecorativeNamespace + "\" mc:Ignorable=\"jwr\">" + element("jwr") + "</w:settings>";
    }
    // What the root declares, and which of its children are ours.
    struct Decl {
        QString prefix, uri;
    };
    QVector<Decl> decls;
    QString ignorableName;
    QVector<int> ours;
    QVector<QByteArray> names;
    {
        QXmlStreamReader xml(settings);
        if (!xml.readNextStartElement()) return settings;
        for (const QXmlStreamNamespaceDeclaration &d : xml.namespaceDeclarations()) decls.push_back({d.prefix().toString(), d.namespaceUri().toString()});
        for (const QXmlStreamAttribute &a : xml.attributes())
            if (a.namespaceUri() == QLatin1String(kMc) && a.name() == QLatin1String("Ignorable")) ignorableName = a.qualifiedName().toString();
        for (int i = 0; xml.readNextStartElement(); ++i) {
            if (isOurs(xml, "rulerGuides")) ours.push_back(i);
            names.push_back(xml.name().toString().toUtf8());
            xml.skipCurrentElement();
        }
        if (xml.hasError()) return settings;
    }
    if (ours.isEmpty() && guides.isEmpty()) return settings;
    if (ours.size() == 1 && settingsRulerGuides(settings) == guides) return settings;
    // The bytes are cut where the same scan finds the children the reader counted, in the file's own encoding (UTF-8); a part that does not agree is left as it is.
    const QByteArray head = settings.left(200).toLower();
    if (settings.startsWith("\xff\xfe") || settings.startsWith("\xfe\xff") || (head.startsWith("<?xml") && head.contains("encoding") && !head.contains("utf-8"))) return settings;
    GuideScan scan;
    if (!guideScan(settings, &scan) || scan.children.size() != names.size()) return settings;
    for (int i = 0; i < names.size(); ++i)
        if (scan.children[i].name != names[i]) return settings;
    for (const int o : std::as_const(ours))
        if (scan.children[o].name != "rulerGuides") return settings;
    QByteArray tag = settings.mid(scan.rootBegin, scan.rootEnd - scan.rootBegin);
    QByteArray prefixed;   // (the element once the prefix is known)
    if (!guides.isEmpty()) {
        auto prefixFor = [&](const char *uri, const QStringList &tries) {
            for (const Decl &d : std::as_const(decls))
                if (d.uri == QLatin1String(uri) && !d.prefix.isEmpty()) return d.prefix;
            for (const QString &t : tries) {
                bool taken = false;
                for (const Decl &d : std::as_const(decls)) taken = taken || d.prefix == t;
                if (!taken) return t;
            }
            return QString();
        };
        const QString own = prefixFor(kTableDecorativeNamespace, {QStringLiteral("jwr"), QStringLiteral("jwg"), QStringLiteral("jwx")});
        const QString mc = prefixFor(kMc, {QStringLiteral("mc"), QStringLiteral("mce"), QStringLiteral("mcx")});
        if (own.isEmpty() || mc.isEmpty()) return settings;
        auto declared = [&](const QString &p, const char *uri) {
            for (const Decl &d : std::as_const(decls))
                if (d.prefix == p && d.uri == QLatin1String(uri)) return true;
            return false;
        };
        // The start tag keeps its own text: what is not there yet goes in before its end, and an ignorable list gets ours added inside its quotes.
        QByteArray add;
        if (!declared(own, kTableDecorativeNamespace)) add += " xmlns:" + own.toUtf8() + "=\"" + kTableDecorativeNamespace + "\"";
        if (!declared(mc, kMc)) add += " xmlns:" + mc.toUtf8() + "=\"" + kMc + "\"";
        qsizetype vb = 0, ve = 0;
        if (!ignorableName.isEmpty() && guideAttributeValue(tag, ignorableName.toUtf8(), &vb, &ve)) {
            const QByteArray value = tag.mid(vb, ve - vb);
            bool listed = false;
            for (const QByteArray &w : value.simplified().split(' ')) listed = listed || w == own.toUtf8();
            if (!listed) tag.insert(ve, (value.trimmed().isEmpty() ? QByteArray() : QByteArray(" ")) + own.toUtf8());
        } else if (!ignorableName.isEmpty()) {
            return settings;   // (an attribute the scan cannot place)
        } else {
            add += " " + mc.toUtf8() + ":Ignorable=\"" + own.toUtf8() + "\"";
        }
        const qsizetype at = tag.size() - (scan.selfClosing ? 2 : 1);
        tag.insert(at, add);
        prefixed = element(own.toUtf8());
    }
    // One pass: what is kept is copied, the old elements are left out, and the new one goes before the root's end.
    QByteArray out;
    out.reserve(settings.size() + prefixed.size() + tag.size() + 64);
    out += settings.left(scan.rootBegin);
    if (scan.selfClosing) {
        qsizetype ne = 1;
        while (ne < tag.size() && !strchr(" \t\r\n/>", tag[ne])) ++ne;
        const QByteArray rootName = tag.mid(1, ne - 1);
        tag.chop(2);
        out += tag + ">" + prefixed + "</" + rootName + ">" + settings.mid(scan.rootEnd);
        return out;
    }
    out += tag;
    qsizetype cursor = scan.rootEnd;
    for (const int o : std::as_const(ours)) {
        out += settings.mid(cursor, scan.children[o].begin - cursor);
        cursor = scan.children[o].end;
    }
    out += settings.mid(cursor, scan.closeStart - cursor);
    out += prefixed;
    out += settings.mid(scan.closeStart);
    return out;
}

QString rulerGuidesText(const RulerGuideSet &guides)
{
    QStringList parts;
    for (const double y : guides.h) parts << QStringLiteral("h:") + QString::fromLatin1(guideNumber(y));
    for (const double x : guides.v) parts << QStringLiteral("v:") + QString::fromLatin1(guideNumber(x));
    return parts.join(QLatin1Char(' '));
}

RulerGuideSet rulerGuidesFromText(const QString &text)
{
    RulerGuideSet out;
    for (const QString &t : text.left(kGuideTextMost).split(QRegularExpression(QStringLiteral("[ \\t\\r\\n]+")), Qt::SkipEmptyParts)) {
        if (t.size() < 3 || t[1] != QLatin1Char(':') || (t[0] != QLatin1Char('h') && t[0] != QLatin1Char('v'))) continue;
        bool ok = false;
        const double at = t.mid(2).toDouble(&ok);
        if (ok) addGuide(&out, t[0] == QLatin1Char('h'), at);
    }
    return out;
}

static const QVector<QByteArray> &afterDocumentProtection()
{
    static const QVector<QByteArray> later = {"autoFormatOverride", "styleLockTheme", "styleLockQFSet", "defaultTabStop", "autoHyphenation",
                                        "consecutiveHyphenLimit", "hyphenationZone", "doNotHyphenateCaps", "showEnvelope", "summaryLength", "clickAndTypeStyle", "defaultTableStyle", "evenAndOddHeaders",
                                        "bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets", "drawingGridHorizontalSpacing", "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery",
                                        "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin", "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData",
                                        "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne", "strictFirstAndLastChars", "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture",
                                        "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent", "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving",
                                        "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace", "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr",
                                        "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown",
                                        "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    return later;
}

QByteArray settingsWithDefaultTabStop(const QByteArray &settings, int twips)
{
    const QVector<QByteArray> &after = afterDocumentProtection();
    return settingsWithFlag(settings, "defaultTabStop", true, after.mid(after.indexOf("defaultTabStop") + 1), QByteArray::number(std::clamp(twips, 1, 31680)));
}

// The value of the attribute `name` (without its prefix) in the start tag `tag`, or empty.
static QString protectionAttribute(const QByteArray &tag, const QByteArray &name)
{
    const QString text = QString::fromUtf8(tag.left(tag.indexOf('>') < 0 ? tag.size() : tag.indexOf('>')));
    const QRegularExpression re(QStringLiteral("[\\s:]") + QRegularExpression::escape(QString::fromLatin1(name)) + QStringLiteral("\\s*=\\s*[\"']([^\"']*)[\"']"));
    return re.match(text).captured(1);
}

bool DocumentProtection::hasPassword() const
{
    return !protectionAttribute(xml, "hashValue").isEmpty() || !protectionAttribute(xml, "hash").isEmpty();
}

std::optional<DocumentProtection> settingsDocumentProtection(const QByteArray &settings)
{
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (settings.trimmed().isEmpty() || !settingsChildren(settings, &children, &rootEnd, &prefix)) return std::nullopt;
    for (const SettingsChild &c : children) {
        if (c.name != "documentProtection") continue;
        DocumentProtection p;
        p.xml = settings.mid(c.begin, c.end - c.begin);
        p.edit = protectionAttribute(p.xml, "edit");
        const QString on = protectionAttribute(p.xml, "enforcement").toLower();
        p.enforced = on == QLatin1String("1") || on == QLatin1String("true") || on == QLatin1String("on");
        const QString limit = protectionAttribute(p.xml, "formatting").toLower();
        p.formatting = limit == QLatin1String("1") || limit == QLatin1String("true") || limit == QLatin1String("on");
        return p;
    }
    return std::nullopt;
}

QByteArray settingsWithDocumentProtection(const QByteArray &settings, const std::optional<DocumentProtection> &protection)
{
    // The element is put where the schema has it, as a flag first, then given its attributes.
    QByteArray with = settingsWithFlag(settings, "documentProtection", protection.has_value(), afterDocumentProtection());
    if (!protection) return with;
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (!settingsChildren(with, &children, &rootEnd, &prefix)) return with;
    QByteArray element = protection->xml;
    if (element.isEmpty()) {
        element = "<" + prefix + "documentProtection/>";
    } else if (element.startsWith("<w:") && prefix != "w:") {
        // (Made here with the prefix "w:": the document's own is used, for the element and its attributes. A document that names the namespace by default has its attributes still in a prefix it must declare.)
        const QByteArray attributePrefix = prefix.isEmpty() ? (with.contains("xmlns:w=") ? QByteArray("w:") : QByteArray()) : prefix;
        element.replace("<w:", "<" + prefix);
        element.replace(" w:", " " + attributePrefix);
    }
    for (const SettingsChild &c : children)
        if (c.name == "documentProtection") return with.left(c.begin) + element + with.mid(c.end);
    return with;
}

static QCryptographicHash::Algorithm protectionAlgorithm(const QByteArray &xml, bool *known)
{
    *known = true;
    const QString name = protectionAttribute(xml, "algorithmName").toUpper();
    if (name == QLatin1String("SHA-512")) return QCryptographicHash::Sha512;
    if (name == QLatin1String("SHA-384")) return QCryptographicHash::Sha384;
    if (name == QLatin1String("SHA-256")) return QCryptographicHash::Sha256;
    if (name == QLatin1String("SHA-1")) return QCryptographicHash::Sha1;
    if (name.isEmpty()) {
        const QString sid = protectionAttribute(xml, "cryptAlgorithmSid");
        if (sid == QLatin1String("4")) return QCryptographicHash::Sha1;
        if (sid == QLatin1String("12")) return QCryptographicHash::Sha256;
        if (sid == QLatin1String("13")) return QCryptographicHash::Sha384;
        if (sid == QLatin1String("14")) return QCryptographicHash::Sha512;
    }
    *known = false;
    return QCryptographicHash::Sha512;
}

static QByteArray protectionHashWith(QCryptographicHash::Algorithm algorithm, const QByteArray &salt, const QString &password, int spins, const std::atomic<bool> *cancel)
{
    QByteArray utf16;
    for (const QChar ch : password) {
        utf16.append(char(ch.unicode() & 0xFF));
        utf16.append(char(ch.unicode() >> 8));
    }
    QByteArray h = QCryptographicHash::hash(salt + utf16, algorithm);
    for (quint32 i = 0; i < quint32(spins); ++i) {
        if (cancel && (i & 255) == 0 && cancel->load()) return QByteArray();
        QByteArray iterator;
        for (int b = 0; b < 4; ++b) iterator.append(char((i >> (8 * b)) & 0xFF));
        h = QCryptographicHash::hash(h + iterator, algorithm);
    }
    return h;
}

QByteArray protectionHash(const QByteArray &salt, const QString &password, int spins, const std::atomic<bool> *cancel)
{
    return protectionHashWith(QCryptographicHash::Sha512, salt, password, spins, cancel);
}

DocumentProtection makeDocumentProtection(const QString &edit, const QString &password, const QByteArray &saltGiven)
{
    DocumentProtection p;
    p.edit = edit;
    p.enforced = true;
    QByteArray x = "<w:documentProtection w:edit=\"" + edit.toUtf8() + "\" w:enforcement=\"1\"";
    if (!password.isEmpty()) {
        QByteArray salt = saltGiven;
        if (salt.isEmpty()) {
            salt.resize(16);
            for (char &b : salt) b = char(QRandomGenerator::system()->bounded(256));
        }
        const int spins = 100000;
        x += " w:cryptProviderType=\"rsaAES\" w:cryptAlgorithmClass=\"hash\" w:cryptAlgorithmType=\"typeAny\" w:cryptAlgorithmSid=\"14\" w:cryptSpinCount=\"" + QByteArray::number(spins) +
             "\" w:hash=\"" + protectionHash(salt, password, spins).toBase64() + "\" w:salt=\"" + salt.toBase64() + "\"";
    }
    x += "/>";
    p.xml = x;
    return p;
}

DocumentProtection protectionWithFormatting(const std::optional<DocumentProtection> &protection, bool on)
{
    DocumentProtection p;
    if (protection) p = *protection;
    else p.edit = QStringLiteral("none");
    if (p.xml.isEmpty()) p.xml = "<w:documentProtection w:edit=\"" + p.edit.toUtf8() + "\"/>";
    // (The attributes are taken out where they are, and put just after the element's name with its own prefix: formatting as asked, and enforcement on when formatting is limited.)
    QString text = QString::fromUtf8(p.xml);
    auto put = [&](const QString &name, const QString &value) {
        text.remove(QRegularExpression(QStringLiteral("\\s\\w*:?%1\\s*=\\s*(\"[^\"]*\"|'[^']*')").arg(name)));
        if (value.isEmpty()) return;
        const QRegularExpressionMatch tag = QRegularExpression(QStringLiteral("^<(\\w+:)?documentProtection")).match(text);
        if (tag.hasMatch()) text.insert(tag.capturedEnd(), QStringLiteral(" %1%2=\"%3\"").arg(tag.captured(1), name, value));
    };
    put(QStringLiteral("formatting"), on ? QStringLiteral("1") : QString());
    if (on) put(QStringLiteral("enforcement"), QStringLiteral("1"));
    p.xml = text.toUtf8();
    p.formatting = on;
    if (on) p.enforced = true;
    return p;
}

static const QRegularExpression &lockedElement()
{
    static const QRegularExpression re(QStringLiteral("<(\\w+:)?locked(\\s[^>]*)?/?>(</(\\w+:)?locked>)?"));
    return re;
}

bool styleLateLocked(const QByteArray &late)
{
    const QRegularExpressionMatch m = lockedElement().match(QString::fromUtf8(late));
    if (!m.hasMatch()) return false;
    const QString attrs = m.captured(2).toLower();
    return !(attrs.contains(QLatin1String("val=\"0\"")) || attrs.contains(QLatin1String("val=\"false\"")) || attrs.contains(QLatin1String("val=\"off\"")));
}

QByteArray styleLateWithLock(const QByteArray &late, bool locked)
{
    QString text = QString::fromUtf8(late);
    text.remove(lockedElement());
    if (locked) text.prepend(QStringLiteral("<w:locked/>"));
    return text.toUtf8();
}

PasswordCheck checkDocumentPassword(const DocumentProtection &protection, const QString &password, const std::atomic<bool> *cancel)
{
    if (!protection.hasPassword()) return PasswordCheck::Right;
    bool known = false;
    const QCryptographicHash::Algorithm algorithm = protectionAlgorithm(protection.xml, &known);
    if (!known) return PasswordCheck::Unsupported;
    QString hashValue = protectionAttribute(protection.xml, "hashValue"), saltValue = protectionAttribute(protection.xml, "saltValue"), spin = protectionAttribute(protection.xml, "spinCount");
    if (hashValue.isEmpty()) {
        hashValue = protectionAttribute(protection.xml, "hash");
        saltValue = protectionAttribute(protection.xml, "salt");
        spin = protectionAttribute(protection.xml, "cryptSpinCount");
    }
    bool ok = false;
    const int spins = spin.toInt(&ok);
    if (!ok || spins < 0 || spins > kMostProtectionSpins) return PasswordCheck::Unsupported;
    const QByteArray h = protectionHashWith(algorithm, QByteArray::fromBase64(saltValue.toLatin1()), password, spins, cancel);
    if (h.isEmpty()) return PasswordCheck::Canceled;
    return h == QByteArray::fromBase64(hashValue.toLatin1()) ? PasswordCheck::Right : PasswordCheck::Wrong;
}

bool documentProtectionAccepts(const DocumentProtection &protection, const QString &password)
{
    return checkDocumentPassword(protection, password) == PasswordCheck::Right;
}

bool settingsTrackRevisions(const QByteArray &settings)
{
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (settings.trimmed().isEmpty() || !settingsChildren(settings, &children, &rootEnd, &prefix)) return false;
    for (const SettingsChild &c : children) {
        if (c.name != "trackRevisions") continue;
        const QByteArray whole = settings.mid(c.begin, c.end - c.begin);
        const qsizetype at = whole.indexOf(":val=\"");
        if (at < 0 || at > whole.indexOf('>')) return true;
        const QByteArray v = whole.mid(at + 6, whole.indexOf('"', at + 6) - at - 6);
        return !(v == "0" || v == "false" || v == "off");
    }
    return false;
}

// The elements the schema puts after the mail merge.
static const QVector<QByteArray> &afterMailMerge()
{
    static const QVector<QByteArray> later = {"revisionView", "trackRevisions", "doNotTrackMoves", "doNotTrackFormatting", "documentProtection", "autoFormatOverride", "styleLockTheme", "styleLockQFSet",
                                        "defaultTabStop", "autoHyphenation", "consecutiveHyphenLimit", "hyphenationZone", "doNotHyphenateCaps", "showEnvelope", "summaryLength", "clickAndTypeStyle",
                                        "defaultTableStyle", "evenAndOddHeaders", "bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets", "drawingGridHorizontalSpacing",
                                        "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery", "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin",
                                        "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData", "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne",
                                        "strictFirstAndLastChars", "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture", "doNotValidateAgainstSchema", "saveInvalidXml", "ignoreMixedContent",
                                        "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml", "saveXmlDataOnly", "useXSLTWhenSaving", "saveThroughXslt", "showXMLTags", "alwaysMergeEmptyNamespace",
                                        "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr", "compat", "docVars", "rsids", "mathPr", "attachedSchema", "themeFontLang", "clrSchemeMapping",
                                        "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade", "captions", "readModeInkLockDown", "smartTagType", "schemaLibrary", "shapeDefaults",
                                        "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    return later;
}

bool readMailMerge(const QByteArray &settings, MailMergeSettings *out)
{
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (settings.trimmed().isEmpty() || !settingsChildren(settings, &children, &rootEnd, &prefix)) return false;
    qsizetype begin = -1, end = -1;
    for (const SettingsChild &c : children)
        if (c.name == "mailMerge") {
            begin = c.begin;
            end = c.end;
            break;
        }
    if (begin < 0) return false;
    const QByteArray whole = settings.mid(begin, end - begin);
    // The elements and attributes are told by their namespaces (the part's, declared on its root or on the elements), not by the letters of their prefixes.
    static const QString kMain = QStringLiteral("http://schemas.openxmlformats.org/wordprocessingml/2006/main");
    static const QString kRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");
    MailMergeSettings m;
    QXmlStreamReader r(settings);
    int depth = 0;
    bool found = false;
    auto val = [&] { return r.attributes().value(kMain, QStringLiteral("val")).toString(); };
    auto on = [&] {
        const QString v = val();
        return !(v == QLatin1String("0") || v == QLatin1String("false") || v == QLatin1String("off"));
    };
    int merge = -1;   // the depth of the mailMerge element
    bool odsoOpen = false;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            ++depth;
            const bool mine = r.namespaceUri() == kMain;
            if (merge < 0) {
                if (depth == 2 && mine && r.name() == u"mailMerge") merge = depth;
                continue;
            }
            if (depth != merge + 1 || !mine) continue;
            const QString n = r.name().toString();
            if (n == QLatin1String("mainDocumentType")) m.type = val();
            else if (n == QLatin1String("linkToQuery")) m.linkToQuery = on();
            else if (n == QLatin1String("dataType")) m.dataType = val();
            else if (n == QLatin1String("connectString")) m.connectString = val();
            else if (n == QLatin1String("query")) m.query = val();
            else if (n == QLatin1String("dataSource")) m.dataSourceId = r.attributes().value(kRel, QStringLiteral("id")).toString();
            else if (n == QLatin1String("headerSource")) m.headerSourceId = r.attributes().value(kRel, QStringLiteral("id")).toString();
            else if (n == QLatin1String("doNotSuppressBlankLines")) m.doNotSuppressBlankLines = on();
            else if (n == QLatin1String("destination")) m.destination = val();
            else if (n == QLatin1String("addressFieldName")) m.addressFieldName = val();
            else if (n == QLatin1String("mailSubject")) m.mailSubject = val();
            else if (n == QLatin1String("mailAsAttachment")) m.mailAsAttachment = on();
            else if (n == QLatin1String("viewMergedData")) m.viewMergedData = on();
            else if (n == QLatin1String("activeRecord")) m.activeRecord = val().toInt();
            else if (n == QLatin1String("checkErrors")) m.checkErrors = val().toInt();
            else if (n == QLatin1String("odso")) odsoOpen = true;
        } else if (r.isEndElement()) {
            if (merge >= 0 && depth == merge + 1 && odsoOpen && r.namespaceUri() == kMain && r.name() == u"odso") {
                odsoOpen = false;
                // (the element as it stands in the part: found by its tags, not by the reader's offsets)
                const qsizetype a = whole.indexOf("<" + prefix + "odso"), b = whole.lastIndexOf("</" + prefix + "odso>");
                if (a >= 0 && b > a) m.odso = whole.mid(a, b + prefix.size() + 7 - a);
                else if (a >= 0) m.odso = whole.mid(a, whole.indexOf("/>", a) + 2 - a);
            }
            if (merge >= 0 && depth == merge) {
                found = true;
                break;
            }
            --depth;
        }
    }
    if (!found || m.type.isEmpty()) return false;
    *out = m;
    return true;
}

QByteArray settingsWithMailMerge(const QByteArray &settings, const MailMergeSettings &m)
{
    QByteArray element;
    {
        const QByteArray p = "w:";
        auto esc = [](const QString &s) {
            QByteArray b = s.toUtf8();
            b.replace('&', "&amp;").replace('<', "&lt;").replace('"', "&quot;").replace('>', "&gt;");
            return b;
        };
        auto flag = [&](const char *name, bool on) { return on ? "<" + p + name + "/>" : QByteArray(); };
        auto valued = [&](const char *name, const QString &v) { return "<" + p + name + " " + p + "val=\"" + esc(v) + "\"/>"; };
        const bool declared = settings.contains("xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"");
        element = "<" + p + "mailMerge" + (declared ? "" : " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"") + ">" + valued("mainDocumentType", m.type) + flag("linkToQuery", m.linkToQuery);
        if (!m.dataType.isEmpty()) element += valued("dataType", m.dataType);
        if (!m.dataType.isEmpty() || !m.connectString.isEmpty()) element += valued("connectString", m.connectString);
        if (!m.query.isEmpty()) element += valued("query", m.query);
        if (!m.dataSourceId.isEmpty()) element += "<" + p + "dataSource r:id=\"" + esc(m.dataSourceId) + "\"/>";
        if (!m.headerSourceId.isEmpty()) element += "<" + p + "headerSource r:id=\"" + esc(m.headerSourceId) + "\"/>";
        element += flag("doNotSuppressBlankLines", m.doNotSuppressBlankLines);
        if (!m.destination.isEmpty()) element += valued("destination", m.destination);
        if (!m.addressFieldName.isEmpty()) element += valued("addressFieldName", m.addressFieldName);
        if (!m.mailSubject.isEmpty()) element += valued("mailSubject", m.mailSubject);
        element += flag("mailAsAttachment", m.mailAsAttachment);
        element += flag("viewMergedData", m.viewMergedData);
        if (m.activeRecord > 0) element += valued("activeRecord", QString::number(m.activeRecord));
        if (m.checkErrors >= 0) element += valued("checkErrors", QString::number(m.checkErrors));
        element += m.odso;
        element += "</" + p + "mailMerge>";
    }
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    const bool wellFormed = !settings.trimmed().isEmpty() && settingsChildren(settings, &children, &rootEnd, &prefix);
    if (wellFormed) {
        for (const SettingsChild &c : children) {
            if (c.name != "mailMerge") continue;
            if (m.type.isEmpty()) return settings.left(c.begin) + settings.mid(c.end);
            if (prefix != "w:") element.replace("<w:", "<" + prefix).replace("</w:", "</" + prefix).replace(" w:val=", " " + prefix + "val=");
            return settings.left(c.begin) + element + settings.mid(c.end);
        }
    }
    if (m.type.isEmpty()) return settings;
    // Put in its place with the machinery of the flags, then the flag stands for the element.
    const QByteArray marked = settingsWithFlag(settings, "jwmailmerge", true, afterMailMerge());
    const qsizetype at = marked.indexOf("jwmailmerge/>");
    if (at < 0) return settings;
    const qsizetype from = marked.lastIndexOf('<', at);
    QByteArray pre = marked.mid(from + 1, at - from - 1);   // the prefix the part uses ("w:")
    QByteArray fixed = element;
    if (pre != "w:") fixed.replace("<w:", "<" + pre).replace("</w:", "</" + pre).replace(" w:val=", " " + pre + "val=");
    return marked.left(from) + fixed + marked.mid(at + 13);
}

QByteArray settingsWithNoteSeparators(const QByteArray &settings, bool endnotes)
{
    static const char kXml[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
    const QByteArray group = endnotes ? "endnotePr" : "footnotePr", note = endnotes ? "endnote" : "footnote";
    const QByteArray names = "<w:" + note + " w:id=\"-1\"/><w:" + note + " w:id=\"0\"/>";
    if (settings.trimmed().isEmpty())
        return QByteArray(kXml) + "<w:settings xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><w:" + group + ">" +
               names + "</w:" + group + "></w:settings>";
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (!settingsChildren(settings, &children, &rootEnd, &prefix)) return settings;
    const QByteArray open = "<" + prefix + group + ">", close = "</" + prefix + group + ">";
    const QByteArray inside = "<" + prefix + note + " " + prefix + "id=\"-1\"/><" + prefix + note + " " + prefix + "id=\"0\"/>";
    for (const SettingsChild &c : children) {
        if (c.name != group) continue;
        const QByteArray whole = settings.mid(c.begin, c.end - c.begin);
        if (whole.contains("<" + prefix + note + " ") || whole.contains("<" + prefix + note + "/")) return settings;
        if (whole.endsWith("/>")) {
            // One written empty (with attributes, maybe): made to hold the notes.
            const qsizetype gt = whole.size() - 2;
            return settings.left(c.begin) + whole.left(gt).trimmed() + ">" + inside + close + settings.mid(c.end);
        }
        const qsizetype end = whole.lastIndexOf("</");
        if (end < 0) return settings;
        return settings.left(c.begin + end) + inside + settings.mid(c.begin + end);
    }
    // After the elements before it, and before those the schema puts after it.
    static const char *const later[] = {"endnotePr", "compat", "docVars", "rsids", "mathPr", "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures",
                                        "forceUpgrade", "captions", "readModeInkLockDown", "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    qsizetype at = rootEnd;
    for (const SettingsChild &c : children) {
        bool after = false;
        for (const char *name : later) after = after || (c.name == name && !(endnotes && c.name == "endnotePr"));
        if (after) {
            at = c.begin;
            break;
        }
    }
    return settings.left(at) + open + inside + close + settings.mid(at);
}

namespace {
// The settings with the footnotes' columns (w15:footnoteColumns, a child of the settings that no group holds) made as `columns` says: one element, and none for one column.
QByteArray settingsWithFootnoteColumns(const QByteArray &settings, int columns)
{
    static const QByteArray w15Uri = "http://schemas.microsoft.com/office/word/2012/wordml";
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (!settingsChildren(settings, &children, &rootEnd, &prefix)) return settings;
    QByteArray out = settings;
    for (qsizetype i = children.size() - 1; i >= 0; --i)
        if (children[i].name == "footnoteColumns") out.remove(children[i].begin, children[i].end - children[i].begin);
    if (columns <= 1) return out;
    // (The element is an extension: the root declares its namespace and the compatibility markup lists it as ignorable, so that a reader that does not know it passes over it.)
    bool declared = false;
    qsizetype at = 0;
    while (at < out.size()) {
        const qsizetype lt = out.indexOf('<', at);
        if (lt < 0 || lt + 1 >= out.size()) break;
        if (out[lt + 1] == '?' || out[lt + 1] == '!') {
            at = out.indexOf('>', lt);
            if (at < 0) break;
            continue;
        }
        const qsizetype close = out.indexOf('>', lt);
        if (close < 0) break;
        QByteArray start = out.mid(lt, close - lt);
        if (start.contains("xmlns:w15=\"" + w15Uri + "\"")) declared = true;
        else if (!start.contains("xmlns:w15=")) {
            start += " xmlns:w15=\"" + w15Uri + "\"";
            declared = true;
        }
        if (declared) {
            if (!start.contains("xmlns:mc=")) start += " xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"";
            static const QRegularExpression ignorable(QStringLiteral("mc:Ignorable=\"([^\"]*)\""));
            const QRegularExpressionMatch m = ignorable.match(QString::fromLatin1(start));
            if (!m.hasMatch()) start += " mc:Ignorable=\"w15\"";
            else if (!m.captured(1).split(QLatin1Char(' '), Qt::SkipEmptyParts).contains(QLatin1String("w15")))
                start.replace(m.captured(0).toLatin1(), "mc:Ignorable=\"" + m.captured(1).toLatin1() + (m.captured(1).isEmpty() ? "" : " ") + "w15\"");
        }
        out = out.left(lt) + start + out.mid(close);
        break;
    }
    if (!settingsChildren(out, &children, &rootEnd, &prefix)) return settings;
    return out.left(rootEnd) + "<w15:footnoteColumns" + (declared ? "" : " xmlns:w15=\"" + w15Uri + "\"") + " " + prefix + "val=\"" + QByteArray::number(std::min(columns, kMaxFootnoteColumns)) + "\"/>" + out.mid(rootEnd);
}

QByteArray settingsWithNotePropertiesIn(const QByteArray &settings, bool endnotes, const NoteProperties &p);
} // namespace

QByteArray settingsWithNoteProperties(const QByteArray &settings, bool endnotes, const NoteProperties &p)
{
    const QByteArray made = settingsWithNotePropertiesIn(settings, endnotes, p);
    return endnotes ? made : settingsWithFootnoteColumns(made, p.columns);
}

namespace {
QByteArray settingsWithNotePropertiesIn(const QByteArray &settings, bool endnotes, const NoteProperties &p)
{
    static const char kXml[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
    const QByteArray group = endnotes ? "endnotePr" : "footnotePr", note = endnotes ? "endnote" : "footnote";
    auto inner = [&](const QByteArray &prefix, const QByteArray &refs) {
        QByteArray out;
        if (!p.position.isEmpty()) out += "<" + prefix + "pos " + prefix + "val=\"" + escapeXml(p.position, true) + "\"/>";
        if (!p.format.isEmpty()) out += "<" + prefix + "numFmt " + prefix + "val=\"" + escapeXml(p.format, true) + "\"/>";
        if (p.start > 0) out += "<" + prefix + "numStart " + prefix + "val=\"" + QByteArray::number(std::min(p.start, 32767)) + "\"/>";
        if (!p.restart.isEmpty()) out += "<" + prefix + "numRestart " + prefix + "val=\"" + escapeXml(p.restart, true) + "\"/>";
        return out + refs;
    };
    if (settings.trimmed().isEmpty())
        return QByteArray(kXml) + "<w:settings xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><w:" + group + ">" +
               inner("w:", QByteArray()) + "</w:" + group + "></w:settings>";
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    if (!settingsChildren(settings, &children, &rootEnd, &prefix)) return settings;
    for (const SettingsChild &c : children) {
        if (c.name != group) continue;
        // (The notes the group names, the separators, stay as they are; what it says of the numbering is made again.)
        const QByteArray whole = settings.mid(c.begin, c.end - c.begin);
        QByteArray refs;
        const QByteArray tag = "<" + prefix + note;
        for (qsizetype at = whole.indexOf(tag); at >= 0; at = whole.indexOf(tag, at + 1)) {
            const qsizetype close = whole.indexOf('>', at);
            if (close < 0) break;
            if (at + tag.size() < whole.size() && whole[at + tag.size()] != ' ' && whole[at + tag.size()] != '/' && whole[at + tag.size()] != '>') continue;
            refs += whole.mid(at, close - at + 1);
        }
        return settings.left(c.begin) + "<" + prefix + group + ">" + inner(prefix, refs) + "</" + prefix + group + ">" + settings.mid(c.end);
    }
    static const char *const later[] = {"endnotePr", "compat", "docVars", "rsids", "mathPr", "attachedSchema", "themeFontLang", "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures",
                                        "forceUpgrade", "captions", "readModeInkLockDown", "smartTagType", "schemaLibrary", "shapeDefaults", "doNotEmbedSmartTags", "decimalSymbol", "listSeparator"};
    qsizetype at = rootEnd;
    for (const SettingsChild &c : children) {
        bool after = false;
        for (const char *name : later) after = after || (c.name == name && !(endnotes && c.name == "endnotePr"));
        if (after) {
            at = c.begin;
            break;
        }
    }
    return settings.left(at) + "<" + prefix + group + ">" + inner(prefix, QByteArray()) + "</" + prefix + group + ">" + settings.mid(at);
}
} // namespace

bool settingsAcceptNoteProperties(const QByteArray &settings)
{
    if (settings.trimmed().isEmpty()) return true;
    QVector<SettingsChild> children;
    qsizetype rootEnd = 0;
    QByteArray prefix;
    return settingsChildren(settings, &children, &rootEnd, &prefix);
}

// ---- Fonts

bool Fonts::operator==(const Fonts &o) const
{
    return ascii == o.ascii && hAnsi == o.hAnsi && eastAsia == o.eastAsia && cs == o.cs && asciiTheme == o.asciiTheme && hAnsiTheme == o.hAnsiTheme &&
           eastAsiaTheme == o.eastAsiaTheme && csTheme == o.csTheme && hint == o.hint;
}

bool Fonts::isEmpty() const { return *this == Fonts(); }

void Fonts::overlay(const Fonts &top)
{
    if (!top.ascii.isEmpty() || !top.asciiTheme.isEmpty()) { ascii = top.ascii; asciiTheme = top.asciiTheme; }
    if (!top.hAnsi.isEmpty() || !top.hAnsiTheme.isEmpty()) { hAnsi = top.hAnsi; hAnsiTheme = top.hAnsiTheme; }
    if (!top.eastAsia.isEmpty() || !top.eastAsiaTheme.isEmpty()) { eastAsia = top.eastAsia; eastAsiaTheme = top.eastAsiaTheme; }
    if (!top.cs.isEmpty() || !top.csTheme.isEmpty()) { cs = top.cs; csTheme = top.csTheme; }
    if (!top.hint.isEmpty()) hint = top.hint;
}

// ---- RunProps

void RunProps::overlay(const RunProps &t)
{
    if (t.fonts) {
        if (fonts) fonts->overlay(*t.fonts);
        else fonts = t.fonts;
    }
    if (t.bold) bold = t.bold;
    if (t.italic) italic = t.italic;
    if (t.caps) caps = t.caps;
    if (t.smallCaps) smallCaps = t.smallCaps;
    if (t.strike) strike = t.strike;
    if (t.dstrike) dstrike = t.dstrike;
    if (t.vanish) vanish = t.vanish;
    if (t.noProof) noProof = t.noProof;
    if (t.color) color = t.color;
    if (t.spacing) spacing = t.spacing;
    if (t.scale) scale = t.scale;
    if (t.position) position = t.position;
    if (t.kern) kern = t.kern;
    if (t.size) size = t.size;
    if (!t.highlight.isEmpty()) highlight = t.highlight;
    if (t.underline) underline = t.underline;
    if (!t.vertAlign.isEmpty()) vertAlign = t.vertAlign;
}

RunProps RunProps::normalized() const
{
    RunProps n = *this;
    if (!n.fonts) n.fonts = Fonts();
    for (std::optional<bool> *b : {&n.bold, &n.italic, &n.caps, &n.smallCaps, &n.strike, &n.dstrike, &n.vanish, &n.noProof})
        if (!*b) *b = false;
    if (!n.color) n.color = Color{QStringLiteral("auto"), QString(), QString(), QString()};
    if (!n.spacing) n.spacing = 0;
    if (!n.scale) n.scale = 100;
    if (!n.position) n.position = 0;
    if (!n.kern) n.kern = 0;
    if (!n.size) n.size = 20;
    if (n.highlight.isEmpty()) n.highlight = QStringLiteral("none");
    if (!n.underline) n.underline = Underline{QStringLiteral("none"), QString()};
    if (n.vertAlign.isEmpty()) n.vertAlign = QStringLiteral("baseline");
    return n;
}

bool RunProps::operator==(const RunProps &o) const
{
    return style == o.style && fonts == o.fonts && bold == o.bold && italic == o.italic && caps == o.caps && smallCaps == o.smallCaps && strike == o.strike &&
           dstrike == o.dstrike && vanish == o.vanish && noProof == o.noProof && color == o.color && spacing == o.spacing && scale == o.scale && position == o.position && kern == o.kern && size == o.size &&
           highlight == o.highlight && underline == o.underline && vertAlign == o.vertAlign && extra == o.extra;
}

RunProps RunProps::differences(const RunProps &base) const
{
    const RunProps n = normalized(), b = base.normalized();
    RunProps d;
    d.style = style;
    d.extra = extra;
    // The Latin fonts are what the text engine's formats hold. The fonts of other scripts are held beside them, as the run itself said them (and
    // none for a run that said none): a run's own differ from its style's when it says other ones, and those it says alone are what is written
    // when the Latin fonts are the style's.
    auto latin = [](const std::optional<Fonts> &f) { return f ? std::make_tuple(f->ascii, f->hAnsi, f->asciiTheme, f->hAnsiTheme) : std::tuple<QString, QString, QString, QString>(); };
    if (fonts) {
        const bool otherScripts = n.fonts->hasOtherScripts() && !n.fonts->sameOtherScripts(*b.fonts);
        if (latin(n.fonts) != latin(b.fonts)) {
            d.fonts = fonts;
        } else if (otherScripts) {
            Fonts only;
            only.eastAsia = fonts->eastAsia;
            only.cs = fonts->cs;
            only.eastAsiaTheme = fonts->eastAsiaTheme;
            only.csTheme = fonts->csTheme;
            only.hint = fonts->hint;
            d.fonts = only;
        }
    }
    auto flag = [&](std::optional<bool> RunProps::*f) {
        if ((n.*f) != (b.*f)) (d.*f) = (n.*f);
    };
    flag(&RunProps::bold);
    flag(&RunProps::italic);
    flag(&RunProps::caps);
    flag(&RunProps::smallCaps);
    flag(&RunProps::strike);
    flag(&RunProps::dstrike);
    flag(&RunProps::vanish);
    flag(&RunProps::noProof);
    if (n.color != b.color) d.color = n.color;
    if (n.spacing != b.spacing) d.spacing = n.spacing;
    if (n.scale != b.scale) d.scale = n.scale;
    if (n.position != b.position) d.position = n.position;
    if (n.kern != b.kern) d.kern = n.kern;
    if (size && n.size != b.size) d.size = size;
    if (n.highlight != b.highlight) d.highlight = n.highlight;
    if (n.underline != b.underline) d.underline = n.underline;
    if (n.vertAlign != b.vertAlign) d.vertAlign = n.vertAlign;
    return d;
}

// ---- ParaProps

void ParaProps::overlay(const ParaProps &t)
{
    if (t.keepNext) keepNext = t.keepNext;
    if (t.keepLines) keepLines = t.keepLines;
    if (t.pageBreakBefore) pageBreakBefore = t.pageBreakBefore;
    if (t.widowControl) widowControl = t.widowControl;
    if (t.contextualSpacing) contextualSpacing = t.contextualSpacing;
    if (t.suppressAutoHyphens) suppressAutoHyphens = t.suppressAutoHyphens;
    if (t.numId) numId = t.numId;
    if (t.ilvl) ilvl = t.ilvl;
    if (t.tabs) {
        QVector<TabStop> list = tabs.value_or(QVector<TabStop>());
        for (const TabStop &tab : *t.tabs) {
            // (A paragraph has one list tab: its own, set over the level's.)
            const bool listTab = tab.val == QLatin1String("num");
            list.erase(std::remove_if(list.begin(), list.end(), [&](const TabStop &x) { return x.pos == tab.pos || (listTab && x.val == QLatin1String("num")); }), list.end());
            if (tab.val != QLatin1String("clear")) list.push_back(tab);
        }
        std::sort(list.begin(), list.end(), [](const TabStop &a, const TabStop &b) { return a.pos < b.pos; });
        tabs = list;
    }
    if (t.before) before = t.before;
    if (t.after) after = t.after;
    if (t.beforeAuto) beforeAuto = t.beforeAuto;
    if (t.afterAuto) afterAuto = t.afterAuto;
    if (t.line) line = t.line;
    if (!t.lineRule.isEmpty()) lineRule = t.lineRule;
    if (t.indLeft) indLeft = t.indLeft;
    if (t.indRight) indRight = t.indRight;
    if (t.indFirst) indFirst = t.indFirst;
    if (!t.jc.isEmpty()) jc = t.jc;
    if (t.outlineLvl) outlineLvl = t.outlineLvl;
    if (t.overflowPunct) overflowPunct = t.overflowPunct;
    if (t.borders) {
        ParaBorders b = borders.value_or(ParaBorders());
        if (t.borders->top) b.top = t.borders->top;
        if (t.borders->left) b.left = t.borders->left;
        if (t.borders->bottom) b.bottom = t.borders->bottom;
        if (t.borders->right) b.right = t.borders->right;
        if (t.borders->between) b.between = t.borders->between;
        borders = b;
    }
    if (t.shading) shading = t.shading;
}

ParaProps ParaProps::normalized() const
{
    ParaProps n = *this;
    for (std::optional<bool> *b : {&n.keepNext, &n.keepLines, &n.pageBreakBefore, &n.contextualSpacing, &n.suppressAutoHyphens})
        if (!*b) *b = false;
    if (!n.widowControl) n.widowControl = true;
    if (!n.numId) n.numId = 0;
    if (!n.ilvl) n.ilvl = 0;
    if (!n.tabs) n.tabs = QVector<TabStop>();
    for (TabStop &t : *n.tabs) {   // (a tab with no leader says "none" in some files, and one with no type is a left tab)
        if (t.leader == QLatin1String("none")) t.leader.clear();
        if (t.val.isEmpty()) t.val = QStringLiteral("left");
    }
    // (A list's tab is not a tab stop the text engine has: it is kept apart from the tabs that are compared. A bar is compared: the layout draws it.)
    n.tabs->erase(std::remove_if(n.tabs->begin(), n.tabs->end(), [](const TabStop &t) { return t.val == QLatin1String("num"); }), n.tabs->end());
    if (!n.before) n.before = 0;
    if (!n.after) n.after = 0;
    if (!n.line) n.line = 240;
    if (n.lineRule.isEmpty()) n.lineRule = QStringLiteral("auto");
    if (!n.indLeft) n.indLeft = 0;
    if (!n.indRight) n.indRight = 0;
    if (!n.indFirst) n.indFirst = 0;
    n.jc = normalJc(n.jc);
    if (!n.outlineLvl) n.outlineLvl = 9;
    return n;
}

ParaProps ParaProps::differences(const ParaProps &base) const
{
    const ParaProps n = normalized(), b = base.normalized();
    ParaProps d;
    d.style = style;
    d.extra = extra;
    d.spacingAttrs = spacingAttrs;
    d.indAttrs = indAttrs;
    d.numExtra = numExtra;
    d.markRun = markRun;
    d.section = section;
    auto flag = [&](std::optional<bool> ParaProps::*f) {
        if ((n.*f) != (b.*f)) (d.*f) = (n.*f);
    };
    flag(&ParaProps::keepNext);
    flag(&ParaProps::keepLines);
    flag(&ParaProps::pageBreakBefore);
    flag(&ParaProps::widowControl);
    flag(&ParaProps::contextualSpacing);
    flag(&ParaProps::suppressAutoHyphens);
    if (n.numId != b.numId || (n.numId.value_or(0) != 0 && n.ilvl != b.ilvl)) {
        d.numId = n.numId;
        if (n.numId.value_or(0) != 0) d.ilvl = n.ilvl;
    }
    if (n.tabs != b.tabs) {
        QVector<TabStop> list;
        for (const TabStop &t : *n.tabs)
            if (!b.tabs->contains(t)) list.push_back(t);
        for (const TabStop &t : *b.tabs) {
            const bool kept = std::any_of(n.tabs->begin(), n.tabs->end(), [&](const TabStop &x) { return x.pos == t.pos; });
            if (!kept) list.push_back({t.pos, QStringLiteral("clear"), QString()});
        }
        d.tabs = list;
    }
    if (n.before != b.before) d.before = n.before;
    if (n.after != b.after) d.after = n.after;
    if (n.line != b.line || n.lineRule != b.lineRule) {
        d.line = n.line;
        d.lineRule = n.lineRule;
    }
    if (n.indLeft != b.indLeft) d.indLeft = n.indLeft;
    if (n.indRight != b.indRight) d.indRight = n.indRight;
    if (n.indFirst != b.indFirst) d.indFirst = n.indFirst;
    if (n.jc != b.jc) d.jc = n.jc;
    if (n.outlineLvl != b.outlineLvl) d.outlineLvl = n.outlineLvl;
    return d;
}

// ---- StyleSheet

void StyleSheet::reindex() const
{
    m_index.clear();
    for (int i = 0; i < styles.size(); ++i)
        if (!m_index.contains(styles[i].id)) m_index.insert(styles[i].id, i);   // (the first of an id stands)
    m_indexed = styles.size();
}

const Style *StyleSheet::find(const QString &id) const
{
    if (m_indexed != styles.size()) reindex();
    const auto it = m_index.constFind(id);
    return it == m_index.constEnd() ? nullptr : &styles[it.value()];
}

bool StyleSheet::remove(const QString &id)
{
    for (qsizetype i = 0; i < styles.size(); ++i)
        if (styles[i].id == id) {
            styles.removeAt(i);
            modified = true;
            changed();
            return true;
        }
    return false;
}

QString StyleSheet::defaultId(const QString &type) const
{
    for (const Style &s : styles)
        if (s.isDefault && s.type == type) return s.id;
    return QString();
}

bool StyleSheet::add(const Style &style)
{
    if (style.id.isEmpty()) return false;
    modified = true;
    for (Style &s : styles)
        if (s.id == style.id) {
            s = style;
            changed();
            return true;
        }
    styles.push_back(style);
    changed();
    return true;
}

namespace {
constexpr int kStyleDepth = 32;   // (real files nest styles 4 or 5 deep)
}

ParaProps StyleSheet::paragraph(const QString &id, const TableLayer *table) const
{
    const QString cacheKey = table ? id + QLatin1String("\n#") + table->key : id;
    const auto cached = m_paragraph.constFind(cacheKey);
    if (cached != m_paragraph.constEnd()) return cached.value();
    QVector<const Style *> chain;
    for (QString at = id; !at.isEmpty() && chain.size() < kStyleDepth;) {
        const Style *s = find(at);
        if (!s || chain.contains(s)) break;
        chain.push_back(s);
        at = s->basedOn;
    }
    ParaProps p = defaultPara;
    if (table) p.overlay(table->p);
    for (int i = int(chain.size()) - 1; i >= 0; --i) p.overlay(chain[i]->pPr);
    p.style = id;
    // (What a style says besides the properties that have a field here is the style's own: not carried to the paragraphs that have it.)
    p.extra.clear();
    p.spacingAttrs.clear();
    p.indAttrs.clear();
    p.numExtra.clear();
    p.markRun.reset();
    p.section.reset();
    m_paragraph.insert(cacheKey, p);
    return p;
}

ParaProps StyleSheet::paragraphWithNumbering(const QString &id, const ParaProps &level, const TableLayer *table) const
{
    QVector<const Style *> chain;
    for (QString at = id; !at.isEmpty() && chain.size() < kStyleDepth;) {
        const Style *s = find(at);
        if (!s || chain.contains(s)) break;
        chain.push_back(s);
        at = s->basedOn;
    }
    // The style that says the paragraphs are numbered: the nearest to the paragraph's own.
    int numbered = -1;
    for (int i = 0; i < chain.size() && numbered < 0; ++i)
        if (chain[i]->pPr.numId) numbered = i;
    if (numbered < 0) {
        ParaProps p = paragraph(id, table);
        p.overlay(level);
        return p;
    }
    ParaProps p = defaultPara;
    if (table) p.overlay(table->p);
    for (int i = int(chain.size()) - 1; i >= 0; --i) {
        if (i == numbered) p.overlay(level);
        p.overlay(chain[i]->pPr);
    }
    p.style = id;
    p.extra.clear();
    p.spacingAttrs.clear();
    p.indAttrs.clear();
    p.numExtra.clear();
    p.markRun.reset();
    p.section.reset();
    return p;
}

RunProps StyleSheet::run(const QString &paragraphStyle, const QString &characterStyle, const TableLayer *table) const
{
    const QString key = paragraphStyle + QLatin1Char('\n') + characterStyle + (table ? QLatin1String("\n#") + table->key : QString());
    const auto cached = m_run.constFind(key);
    if (cached != m_run.constEnd()) return cached.value();
    RunProps r = defaultRun;
    if (table) r.overlay(table->r);
    // What a style says over the styles it is based on (each over the one under it).
    auto chainOf = [&](const QString &id) {
        QVector<const Style *> chain;
        for (QString at = id; !at.isEmpty() && chain.size() < kStyleDepth;) {
            const Style *s = find(at);
            if (!s || chain.contains(s)) break;
            chain.push_back(s);
            at = s->basedOn;
        }
        RunProps said;
        for (int i = int(chain.size()) - 1; i >= 0; --i) said.overlay(chain[i]->rPr);
        return said;
    };
    r.overlay(chainOf(paragraphStyle));
    // The toggles of a character style flip the paragraph style's (Strong over a heading that is bold is not bold); an "off" flips nothing. The rest of what it says
    // goes over.
    RunProps chr = chainOf(characterStyle);
    for (std::optional<bool> RunProps::*toggle : {&RunProps::bold, &RunProps::italic, &RunProps::caps, &RunProps::smallCaps, &RunProps::strike, &RunProps::vanish}) {
        if ((chr.*toggle).value_or(false)) r.*toggle = !(r.*toggle).value_or(false);
        chr.*toggle = std::nullopt;
    }
    r.overlay(chr);
    r.style = characterStyle;
    r.extra.clear();
    m_run.insert(key, r);
    return r;
}

// ---- table styles

namespace {
void mergeBorders(TableMark *d, const TableMark &s)
{
    if (s.top.stated()) d->top = s.top;
    if (s.left.stated()) d->left = s.left;
    if (s.bottom.stated()) d->bottom = s.bottom;
    if (s.right.stated()) d->right = s.right;
    if (s.insideH.stated()) d->insideH = s.insideH;
    if (s.insideV.stated()) d->insideV = s.insideV;
    if (s.diagDown.stated()) d->diagDown = s.diagDown;
    if (s.diagUp.stated()) d->diagUp = s.diagUp;
}

} // namespace

void overlayTableMark(TableMark *dm, const TableMark &sm)
{
    mergeBorders(dm, sm);
    if (sm.marTop) dm->marTop = sm.marTop;
    if (sm.marLeft) dm->marLeft = sm.marLeft;
    if (sm.marBottom) dm->marBottom = sm.marBottom;
    if (sm.marRight) dm->marRight = sm.marRight;
    if (sm.cMarTop) dm->cMarTop = sm.cMarTop;
    if (sm.cMarLeft) dm->cMarLeft = sm.cMarLeft;
    if (sm.cMarBottom) dm->cMarBottom = sm.cMarBottom;
    if (sm.cMarRight) dm->cMarRight = sm.cMarRight;
    if (!sm.shdVal.isEmpty() || !sm.shdFill.isEmpty()) {
        dm->shdVal = sm.shdVal;
        dm->shdFill = sm.shdFill;
        dm->shdColor = sm.shdColor;
    }
    if (sm.indent.stated()) dm->indent = sm.indent;
    if (sm.spacing.stated()) dm->spacing = sm.spacing;
    if (!sm.jc.isEmpty()) dm->jc = sm.jc;
    if (!sm.layout.isEmpty()) dm->layout = sm.layout;
    if (!sm.vAlign.isEmpty()) dm->vAlign = sm.vAlign;
    if (!sm.textDirection.isEmpty()) dm->textDirection = sm.textDirection;
    if (sm.noWrap) dm->noWrap = true;
    if (sm.fitText) dm->fitText = true;
}

namespace {

void mergePart(TableStylePart *d, const TableStylePart &s)
{
    overlayTableMark(&d->tbl, s.tbl);
    overlayTableMark(&d->cell, s.cell);
    if (s.pPr) {
        if (d->pPr) d->pPr->overlay(*s.pPr);
        else d->pPr = s.pPr;
    }
    if (s.rPr) {
        if (d->rPr) d->rPr->overlay(*s.rPr);
        else d->rPr = s.rPr;
    }
}

} // namespace

const TableStyleDef &StyleSheet::tableStyle(const QString &id) const
{
    const auto cached = m_tableStyles.constFind(id);
    if (cached != m_tableStyles.constEnd()) return cached.value();
    QVector<const Style *> chain;
    for (QString at = id; !at.isEmpty() && chain.size() < kStyleDepth;) {
        const Style *s = find(at);
        if (!s || chain.contains(s)) break;
        chain.push_back(s);
        at = s->basedOn;
    }
    TableStyleDef def;
    for (int i = int(chain.size()) - 1; i >= 0; --i) {
        const TableStyleDef own = readTableStyle(*chain[i]);
        mergePart(&def.base, own.base);
        for (auto it = own.parts.cbegin(); it != own.parts.cend(); ++it) mergePart(&def.parts[it.key()], it.value());
        if (own.rowBand) def.rowBand = own.rowBand;
        if (own.colBand) def.colBand = own.colBand;
    }
    return m_tableStyles.insert(id, def).value();
}

// ---- Numbering

// The most definitions that name one another through numbering styles that are followed (a file can link them in a ring): a chain longer than this, or one that comes round to a
// definition it began at, is refused, and the definition has the levels it writes itself.  Only the first kMostListStyles numbering styles of a file are followed.

void Numbering::index() const
{
    if (m_indexed == m_generation && m_numCount == nums.size() && m_abstractCount == abstracts.size()) return;
    m_indexed = m_generation;
    m_nums.clear();
    m_abstracts.clear();
    for (int i = 0; i < nums.size(); ++i)
        if (!m_nums.contains(nums[i].id)) m_nums.insert(nums[i].id, i);
    QHash<QString, int> styles;   // the first definition that is each numbering style
    m_carriers.clear();
    for (int i = 0; i < abstracts.size(); ++i) {
        if (!m_abstracts.contains(abstracts[i].id)) m_abstracts.insert(abstracts[i].id, i);
        if (!abstracts[i].styleLink.isEmpty() && styles.size() < kMostListStyles && !styles.contains(abstracts[i].styleLink)) {
            styles.insert(abstracts[i].styleLink, i);
            m_carriers.push_back(i);
        }
    }
    // A definition that names a numbering style has the levels of the definition that is that style (and that one may name another).
    m_effective.resize(abstracts.size());
    for (int i = 0; i < abstracts.size(); ++i) {
        int at = i;
        bool refused = false;
        for (int hops = 0; !abstracts[at].numStyleLink.isEmpty(); ++hops) {
            const auto it = styles.constFind(abstracts[at].numStyleLink);
            if (it == styles.constEnd() || it.value() == at) break;
            if (hops >= kMostStyleLinks || it.value() == i) {
                refused = true;
                break;
            }
            at = it.value();
        }
        if (refused) at = i;
        m_effective[i] = at;
    }
    m_numCount = nums.size();
    m_abstractCount = abstracts.size();
}

const QVector<int> &Numbering::styleCarriers() const
{
    index();
    return m_carriers;
}

const Num *Numbering::num(int numId) const
{
    index();
    const auto it = m_nums.constFind(numId);
    return it == m_nums.constEnd() ? nullptr : &nums[it.value()];
}

const AbstractNum *Numbering::abstractOf(int numId) const
{
    const Num *n = num(numId);
    if (!n) return nullptr;
    const auto it = m_abstracts.constFind(n->abstractId);
    return it == m_abstracts.constEnd() ? nullptr : &abstracts[m_effective[it.value()]];
}

const Level *Numbering::levelOf(int numId, int level) const
{
    if (level < 0 || level > 8) return nullptr;
    const Num *n = num(numId);
    if (!n) return nullptr;
    const auto own = n->levelOverrides.constFind(level);
    if (own != n->levelOverrides.constEnd() && own->present) return &own.value();
    const AbstractNum *a = abstractOf(numId);
    return a && a->levels[level].present ? &a->levels[level] : nullptr;
}

int Numbering::definitionOf(int numId) const
{
    const AbstractNum *a = abstractOf(numId);
    return a ? a->id : -1;
}

bool Numbering::restartsLevel(int numId, int level) const
{
    const Num *n = num(numId);
    return n && n->startOverrides.contains(level);
}

int Numbering::startOf(int numId, int level) const
{
    const Num *n = num(numId);
    if (n) {
        const auto it = n->startOverrides.constFind(level);
        if (it != n->startOverrides.constEnd()) return it.value();
    }
    const Level *l = levelOf(numId, level);
    return l ? l->start : 1;
}

int Numbering::nextNumId() const
{
    int most = 0;
    for (const Num &n : nums) most = std::max(most, n.id);
    return most + 1;
}

int Numbering::nextAbstractId() const
{
    int most = -1;
    for (const AbstractNum &a : abstracts) most = std::max(most, a.id);
    return most + 1;
}

// ---- Property elements

QByteArray runPropsXml(const RunProps &p, bool)
{
    Parts parts;
    if (!p.style.isEmpty()) parts.add(runChildRank("rStyle"), valEl("rStyle", p.style));
    if (p.fonts && !p.fonts->isEmpty()) {
        const Fonts &f = *p.fonts;
        QByteArray e = "<w:rFonts";
        if (!f.hint.isEmpty()) e += valAttr("hint", f.hint);
        if (!f.ascii.isEmpty()) e += valAttr("ascii", f.ascii);
        if (!f.hAnsi.isEmpty()) e += valAttr("hAnsi", f.hAnsi);
        if (!f.eastAsia.isEmpty()) e += valAttr("eastAsia", f.eastAsia);
        if (!f.cs.isEmpty()) e += valAttr("cs", f.cs);
        if (!f.asciiTheme.isEmpty()) e += valAttr("asciiTheme", f.asciiTheme);
        if (!f.hAnsiTheme.isEmpty()) e += valAttr("hAnsiTheme", f.hAnsiTheme);
        if (!f.eastAsiaTheme.isEmpty()) e += valAttr("eastAsiaTheme", f.eastAsiaTheme);
        if (!f.csTheme.isEmpty()) e += valAttr("cstheme", f.csTheme);
        parts.add(runChildRank("rFonts"), e + "/>");
    }
    auto flag = [&](const char *name, const std::optional<bool> &v) {
        if (v) parts.add(runChildRank(name), onOff(name, *v));
    };
    flag("b", p.bold);
    flag("i", p.italic);
    flag("caps", p.caps);
    flag("smallCaps", p.smallCaps);
    flag("strike", p.strike);
    flag("dstrike", p.dstrike);
    flag("noProof", p.noProof);
    flag("vanish", p.vanish);
    if (p.color) {
        QByteArray e = "<w:color" + valAttr("val", p.color->val.isEmpty() ? QStringLiteral("auto") : p.color->val);
        if (!p.color->theme.isEmpty()) e += valAttr("themeColor", p.color->theme);
        if (!p.color->tint.isEmpty()) e += valAttr("themeTint", p.color->tint);
        if (!p.color->shade.isEmpty()) e += valAttr("themeShade", p.color->shade);
        parts.add(runChildRank("color"), e + "/>");
    }
    if (p.spacing) parts.add(runChildRank("spacing"), intEl("spacing", *p.spacing));
    if (p.scale) parts.add(runChildRank("w"), intEl("w", *p.scale));
    if (p.kern) parts.add(runChildRank("kern"), intEl("kern", *p.kern));
    if (p.position) parts.add(runChildRank("position"), intEl("position", *p.position));
    if (p.size) parts.add(runChildRank("sz"), intEl("sz", *p.size));
    if (!p.highlight.isEmpty()) parts.add(runChildRank("highlight"), valEl("highlight", p.highlight));
    if (p.underline) {
        QByteArray e = "<w:u" + valAttr("val", p.underline->val);
        if (!p.underline->color.isEmpty()) e += valAttr("color", p.underline->color);
        parts.add(runChildRank("u"), e + p.underline->attrs + "/>");
    }
    if (!p.vertAlign.isEmpty()) parts.add(runChildRank("vertAlign"), valEl("vertAlign", p.vertAlign));
    for (const RawChild &c : p.extra) parts.add(c.rank, c.xml);
    return parts.joined();
}

QByteArray paraPropsXml(const ParaProps &p)
{
    Parts parts;
    if (!p.style.isEmpty()) parts.add(paraChildRank("pStyle"), valEl("pStyle", p.style));
    auto flag = [&](const char *name, const std::optional<bool> &v) {
        if (v) parts.add(paraChildRank(name), onOff(name, *v));
    };
    flag("keepNext", p.keepNext);
    flag("keepLines", p.keepLines);
    flag("pageBreakBefore", p.pageBreakBefore);
    flag("widowControl", p.widowControl);
    if (p.numId || p.ilvl || !p.numExtra.isEmpty()) {
        QByteArray e = "<w:numPr>";
        if (p.ilvl) e += intEl("ilvl", *p.ilvl);
        if (p.numId) e += intEl("numId", *p.numId);
        parts.add(paraChildRank("numPr"), e + p.numExtra + "</w:numPr>");
    }
    if (p.tabs && !p.tabs->isEmpty()) {
        QByteArray e = "<w:tabs>";
        int bars = 0;
        for (const TabStop &t : *p.tabs) {
            if (t.val == QLatin1String("bar") && ++bars > 64) continue;   // (a paragraph keeps up to 64 bar stops)
            e += "<w:tab" + valAttr("val", t.val.isEmpty() ? QStringLiteral("left") : t.val);
            if (!t.leader.isEmpty()) e += valAttr("leader", t.leader);
            e += intAttr("pos", t.pos) + "/>";
        }
        parts.add(paraChildRank("tabs"), e + "</w:tabs>");
    }
    if (p.before || p.after || p.line || !p.lineRule.isEmpty() || !p.spacingAttrs.isEmpty()) {
        QByteArray e = "<w:spacing";
        if (p.before) e += intAttr("before", *p.before);
        if (p.after) e += intAttr("after", *p.after);
        if (p.line) e += intAttr("line", *p.line);
        if (!p.lineRule.isEmpty()) e += valAttr("lineRule", p.lineRule);
        parts.add(paraChildRank("spacing"), e + p.spacingAttrs + "/>");
    }
    if (p.indLeft || p.indRight || p.indFirst || !p.indAttrs.isEmpty()) {
        QByteArray e = "<w:ind";
        if (p.indLeft) e += intAttr("left", *p.indLeft);
        if (p.indRight) e += intAttr("right", *p.indRight);
        if (p.indFirst && *p.indFirst > 0) e += intAttr("firstLine", *p.indFirst);
        if (p.indFirst && *p.indFirst < 0) e += intAttr("hanging", -*p.indFirst);
        if (p.indFirst && *p.indFirst == 0) e += intAttr("firstLine", 0);
        parts.add(paraChildRank("ind"), e + p.indAttrs + "/>");
    }
    flag("contextualSpacing", p.contextualSpacing);
    flag("suppressAutoHyphens", p.suppressAutoHyphens);
    if (!p.jc.isEmpty()) parts.add(paraChildRank("jc"), valEl("jc", p.jc));
    if (p.outlineLvl) parts.add(paraChildRank("outlineLvl"), intEl("outlineLvl", *p.outlineLvl));
    if (p.markRun) {
        const QByteArray inner = runPropsXml(*p.markRun, true);
        if (!inner.isEmpty()) parts.add(paraChildRank("rPr"), "<w:rPr>" + inner + "</w:rPr>");
    }
    if (p.section) parts.add(paraChildRank("sectPr"), sectionPropsXml(*p.section));
    for (const RawChild &c : p.extra) parts.add(c.rank, c.xml);
    return parts.joined();
}

QByteArray sectionPropsXml(const SectionProps &s)
{
    Parts parts;
    if (!s.type.isEmpty()) parts.add(sectionChildRank("type"), valEl("type", s.type));
    QByteArray sz = "<w:pgSz" + intAttr("w", s.pageW) + intAttr("h", s.pageH);
    if (s.orient == QLatin1String("landscape")) sz += valAttr("orient", s.orient);
    parts.add(sectionChildRank("pgSz"), sz + s.pgSzAttrs + "/>");
    parts.add(sectionChildRank("pgMar"), "<w:pgMar" + intAttr("top", s.top) + intAttr("right", s.right) + intAttr("bottom", s.bottom) + intAttr("left", s.left) +
                                             intAttr("header", s.header) + intAttr("footer", s.footer) + intAttr("gutter", s.gutter) + s.pgMarAttrs + "/>");
    if (s.pageStart || !s.pageFormat.isEmpty()) {
        QByteArray e = "<w:pgNumType";
        if (!s.pageFormat.isEmpty()) e += valAttr("fmt", s.pageFormat);
        if (s.pageStart) e += intAttr("start", *s.pageStart);
        parts.add(sectionChildRank("pgNumType"), e + s.pgNumAttrs + "/>");
    }
    if (s.cols > 1 || s.hasCols || !s.colDefs.isEmpty()) {
        QByteArray e = "<w:cols";
        if (s.cols > 1) e += intAttr("num", s.cols);
        e += intAttr("space", s.colSpace);
        if (!s.colEqual) e += " w:equalWidth=\"0\"";
        if (s.colSep) e += " w:sep=\"1\"";
        e += s.colsAttrs;
        if (!s.colDefs.isEmpty()) {
            e += ">";
            for (const ColumnDef &c : s.colDefs) e += "<w:col" + intAttr("w", c.width) + intAttr("space", c.space) + "/>";
            e += "</w:cols>";
        } else {
            e += "/>";
        }
        parts.add(sectionChildRank("cols"), e);
    }
    if (s.titlePg) parts.add(sectionChildRank("titlePg"), "<w:titlePg/>");
    for (const RawChild &c : s.extra) parts.add(c.rank, c.xml);
    return "<w:sectPr" + s.attrs + ">" + parts.joined() + "</w:sectPr>";
}

} // namespace jp::office::wml
