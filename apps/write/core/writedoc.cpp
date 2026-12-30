#include "render/pictureguard.h"
#include "core/chartobject.h"
#include "core/equationops.h"
#include "core/writedoc.h"
#include "app/settings.h"
#include "wml/wmlhtmlread.h"

#include "core/commentops.h"
#include "core/listpresets.h"
#include "core/reviewops.h"
#include "core/tableops.h"

#include "core/wordformat.h"
#include "core/writeprops.h"
#include "doc/doc.h"
#include "odt/odt.h"
#include "office/embeddedfonts.h"
#include "rtf/rtf.h"
#include "text/numbersystems.h"
#include "text/textengine.h"
#include "text/textprops.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDataStream>
#include <QImage>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <algorithm>
#include <array>
#include <cmath>

using namespace jp::office;
using namespace jp::office::wml;

namespace jp::write {

void WriteDoc::removeMedia(const QString &id)
{
    m_madeMedia.remove(id);
    QString target;
    for (qsizetype i = 0; i < m_wml.mainRelationships.size(); ++i)
        if (m_wml.mainRelationships[i].id == id && !m_wml.mainRelationships[i].external) {
            target = m_wml.mainRelationships[i].target;
            m_wml.mainRelationships.removeAt(i);
            break;
        }
    if (target.isEmpty()) return;
    for (const Relationship &r : m_wml.mainRelationships)
        if (!r.external && r.target.compare(target, Qt::CaseInsensitive) == 0) return;
    for (qsizetype i = 0; i < m_wml.parts.size(); ++i)
        if (m_wml.parts[i].name.compare(target, Qt::CaseInsensitive) == 0) {
            m_wml.parts.removeAt(i);
            return;
        }
}

// ---- sections

QByteArray packSection(const SectionProps &s)
{
    QByteArray out;
    QDataStream d(&out, QIODevice::WriteOnly);
    d.setVersion(QDataStream::Qt_6_0);
    d << s.type << qint32(s.pageW) << qint32(s.pageH) << s.orient << qint32(s.top) << qint32(s.right) << qint32(s.bottom) << qint32(s.left) << qint32(s.header)
      << qint32(s.footer) << qint32(s.gutter) << qint32(s.cols) << qint32(s.colSpace) << s.colSep << s.colEqual << qint32(s.colDefs.size());
    for (const ColumnDef &c : s.colDefs) d << qint32(c.width) << qint32(c.space);
    d << qint32(s.pageStart.value_or(-1)) << s.pageFormat << s.titlePg << s.hasPgSz << s.hasPgMar << s.hasCols << s.attrs << packRaw(s.extra) << s.pgSzAttrs << s.pgMarAttrs << s.pgNumAttrs << s.colsAttrs << s.oddEvenHeaders << s.mirrorMargins << s.autoHyphenation << s.pageColor << qint32(s.hyphenationZone) << qint32(s.consecutiveHyphenLimit) << s.doNotHyphenateCaps << s.footnoteSettings << s.endnoteSettings << qint32(s.defaultTabStop) << qint32(s.gridSpacing);
    return out;
}

SectionProps unpackSection(const QByteArray &packed)
{
    SectionProps s;
    QDataStream d(packed);
    d.setVersion(QDataStream::Qt_6_0);
    qint32 pageW = 0, pageH = 0, top = 0, right = 0, bottom = 0, left = 0, header = 0, footer = 0, gutter = 0, cols = 0, colSpace = 0, n = 0, start = 0;
    d >> s.type >> pageW >> pageH >> s.orient >> top >> right >> bottom >> left >> header >> footer >> gutter >> cols >> colSpace >> s.colSep >> s.colEqual >> n;
    s.pageW = pageW;
    s.pageH = pageH;
    s.top = top;
    s.right = right;
    s.bottom = bottom;
    s.left = left;
    s.header = header;
    s.footer = footer;
    s.gutter = gutter;
    s.cols = cols;
    s.colSpace = colSpace;
    for (qint32 i = 0; i < n && i < 100 && d.status() == QDataStream::Ok; ++i) {
        qint32 w = 0, sp = 0;
        d >> w >> sp;
        s.colDefs.push_back({w, sp});
    }
    QByteArray extra;
    d >> start >> s.pageFormat >> s.titlePg >> s.hasPgSz >> s.hasPgMar >> s.hasCols >> s.attrs >> extra >> s.pgSzAttrs >> s.pgMarAttrs >> s.pgNumAttrs >> s.colsAttrs;
    if (start >= 0) s.pageStart = start;
    s.extra = unpackRaw(extra);
    bool oddEven = false;
    d >> oddEven;
    s.oddEvenHeaders = d.status() == QDataStream::Ok && oddEven;
    bool mirror = false, hyphenate = false;
    d >> mirror >> hyphenate;
    s.mirrorMargins = d.status() == QDataStream::Ok && mirror;
    s.autoHyphenation = d.status() == QDataStream::Ok && hyphenate;
    QString pageColor;
    d >> pageColor;
    if (d.status() == QDataStream::Ok) s.pageColor = pageColor;
    qint32 zone = 360, limit = 0;
    d >> zone >> limit;
    if (d.status() == QDataStream::Ok) {
        s.hyphenationZone = zone;
        s.consecutiveHyphenLimit = limit;
    }
    bool noCaps = false;
    d >> noCaps;
    s.doNotHyphenateCaps = d.status() == QDataStream::Ok && noCaps;
    QByteArray notes;
    d >> notes;
    if (d.status() == QDataStream::Ok) s.footnoteSettings = notes;
    QByteArray endnotes;
    d >> endnotes;
    if (d.status() == QDataStream::Ok) s.endnoteSettings = endnotes;   // (a record made before the endnotes' has none)
    qint32 tab = 0;
    d >> tab;
    if (d.status() == QDataStream::Ok && tab > 0) s.defaultTabStop = tab;
    qint32 grid = 0;
    d >> grid;
    if (d.status() == QDataStream::Ok && grid > 0) s.gridSpacing = std::clamp<qint32>(grid, office::wml::kMinGridTwips, office::wml::kMostGridTwips);
    return s;
}

// A section's page borders (w:pgBorders, kept as written among the section's properties).
flow::PageBorders pageBordersOf(const QVector<RawChild> &extra)
{
    flow::PageBorders out;
    static const QRegularExpression isBorders(QStringLiteral("^<(?:[\\w.-]+:)?pgBorders\\b([^>]*)>"));
    static const QRegularExpression side(QStringLiteral("<(?:[\\w.-]+:)?(top|left|bottom|right)\\b([^>]*?)/?>"));
    static const QRegularExpression attribute(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    auto attributes = [&](const QString &text) {
        QHash<QString, QString> at;
        auto it = attribute.globalMatch(QLatin1Char(' ') + text);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            at.insert(m.captured(1), m.captured(2));
        }
        return at;
    };
    for (const RawChild &ch : extra) {
        const QString xml = QString::fromUtf8(ch.xml);
        const QRegularExpressionMatch root = isBorders.match(xml);
        if (!root.hasMatch()) continue;
        const QHash<QString, QString> rootAt = attributes(root.captured(1));
        out.fromPage = rootAt.value(QStringLiteral("offsetFrom")) == QLatin1String("page");
        const QString display = rootAt.value(QStringLiteral("display"));
        // (A shadow that is not the usual one: color and offsets, in points, by a mark of ours on the borders' start.)
        const QStringList shadowMark = rootAt.value(QStringLiteral("shadow")).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (shadowMark.size() == 3 && shadowMark[0].size() == 6 && QColor(QLatin1Char('#') + shadowMark[0]).isValid()) {
            bool okX = false, okY = false;
            const double dx = shadowMark[1].toDouble(&okX), dy = shadowMark[2].toDouble(&okY);
            if (okX && okY) {
                out.shadowColor = QColor(QLatin1Char('#') + shadowMark[0]);
                out.shadowX = std::clamp(dx, -24.0, 24.0);
                out.shadowY = std::clamp(dy, -24.0, 24.0);
            }
        }
        out.show = display == QLatin1String("firstPage") ? flow::PageBorders::Show::FirstPage : display == QLatin1String("notFirstPage") ? flow::PageBorders::Show::NotFirstPage : flow::PageBorders::Show::All;
        static const QStringList lines = {QStringLiteral("single"), QStringLiteral("thick"), QStringLiteral("double"), QStringLiteral("dotted"), QStringLiteral("dashed"), QStringLiteral("dotDash"),
                                          QStringLiteral("dotDotDash"), QStringLiteral("triple"), QStringLiteral("thinThickSmallGap"), QStringLiteral("thickThinSmallGap"),
                                          QStringLiteral("thinThickThinSmallGap"), QStringLiteral("thinThickMediumGap"), QStringLiteral("thickThinMediumGap"),
                                          QStringLiteral("thinThickThinMediumGap"), QStringLiteral("thinThickLargeGap"), QStringLiteral("thickThinLargeGap"), QStringLiteral("thinThickThinLargeGap"),
                                          QStringLiteral("wave"), QStringLiteral("doubleWave"), QStringLiteral("dashSmallGap"), QStringLiteral("dashDotStroked"), QStringLiteral("threeDEmboss"),
                                          QStringLiteral("threeDEngrave"), QStringLiteral("outset"), QStringLiteral("inset")};
        auto it = side.globalMatch(xml);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            const QHash<QString, QString> at = attributes(m.captured(2));
            const QString val = at.value(QStringLiteral("val"));
            if (val.isEmpty() || val == QLatin1String("nil") || val == QLatin1String("none")) continue;
            flow::PageBorders::Side s;
            s.present = true;
            s.width = std::clamp(at.value(QStringLiteral("sz"), QStringLiteral("4")).toDouble() / 8.0, 0.25, 12.0);
            s.space = std::clamp(at.value(QStringLiteral("space")).toDouble(), 0.0, 31.0);
            const QString color = at.value(QStringLiteral("color"));
            s.color = color.size() == 6 && QColor(QLatin1Char('#') + color).isValid() ? QColor(QLatin1Char('#') + color) : QColor(Qt::black);
            s.art = !lines.contains(val);
            s.line = val == QLatin1String("double") ? flow::PageBorders::Side::Line::Double : val == QLatin1String("dotted") ? flow::PageBorders::Side::Line::Dotted
                     : val == QLatin1String("dashed") || val == QLatin1String("dashSmallGap") || val == QLatin1String("dotDash") || val == QLatin1String("dotDotDash") ? flow::PageBorders::Side::Line::Dashed
                                                                                                                                                        : flow::PageBorders::Side::Line::Single;
            if (val == QLatin1String("threeDEmboss") || val == QLatin1String("outset")) s.line = flow::PageBorders::Side::Line::Raised;
            else if (val == QLatin1String("threeDEngrave") || val == QLatin1String("inset")) s.line = flow::PageBorders::Side::Line::Sunken;
            const QString shadow = at.value(QStringLiteral("shadow"));
            s.shadow = shadow == QLatin1String("1") || shadow == QLatin1String("true") || shadow == QLatin1String("on");
            const QString name = m.captured(1);
            (name == QLatin1String("top") ? out.top : name == QLatin1String("left") ? out.left : name == QLatin1String("bottom") ? out.bottom : out.right) = s;
        }
        break;
    }
    return out;
}

// A section's line numbers (w:lnNumType, kept as written among the section's properties).
flow::Section::LineNumbers lineNumbersOf(const QVector<RawChild> &extra)
{
    flow::Section::LineNumbers out;
    static const QRegularExpression isNumbers(QStringLiteral("^<(?:[\\w.-]+:)?lnNumType\\b([^>]*)>"));
    static const QRegularExpression attribute(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    for (const RawChild &child : extra) {
        const QRegularExpressionMatch head = isNumbers.match(QString::fromUtf8(child.xml.left(400)));
        if (!head.hasMatch()) continue;
        QHash<QString, QString> at;
        auto it = attribute.globalMatch(QLatin1Char(' ') + head.captured(1));
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            at.insert(m.captured(1), m.captured(2));
        }
        out.countBy = std::clamp(at.value(QStringLiteral("countBy"), QStringLiteral("1")).toInt(), 1, 1000);
        out.start = std::clamp(at.value(QStringLiteral("start")).toInt(), 0, 32767) + 1;   // (the file's start is how many numbers are skipped: 3 numbers the first line 4)
        out.distance = std::clamp(at.value(QStringLiteral("distance")).toDouble() / 20.0, 0.0, 144.0);
        const QString restart = at.value(QStringLiteral("restart"));
        out.restart = restart == QLatin1String("newSection") ? flow::Section::LineNumbers::Restart::NewSection : restart == QLatin1String("continuous") ? flow::Section::LineNumbers::Restart::Continuous
                                                                                                                                             : flow::Section::LineNumbers::Restart::NewPage;
        break;
    }
    return out;
}

// A section's vertical alignment of its pages (w:vAlign, kept as written among the section's properties): a value that is none of the four is the top.
flow::Section::PageAlign pageAlignOf(const SectionProps &props)
{
    const QVector<RawChild> &extra = props.extra;
    static const QRegularExpression isAlign(QStringLiteral("^<(?:[\\w.-]+:)?vAlign\\b([^>]*)>")), val(QStringLiteral("[\\s:]val\\s*=\\s*[\"']([^\"']*)[\"']"));
    for (const RawChild &child : extra) {
        const QRegularExpressionMatch head = isAlign.match(QString::fromUtf8(child.xml.left(400)));
        if (!head.hasMatch()) continue;
        const QString v = val.match(head.captured(1)).captured(1);
        return v == QLatin1String("center") ? flow::Section::PageAlign::Center : v == QLatin1String("both") ? flow::Section::PageAlign::Justified
               : v == QLatin1String("bottom") ? flow::Section::PageAlign::Bottom : flow::Section::PageAlign::Top;
    }
    return flow::Section::PageAlign::Top;
}

void setPageAlign(SectionProps *p, flow::Section::PageAlign align)
{
    // (The element goes, and the one the new value needs is put in its place among the section's properties: none for the top, which is what a section without one has.)
    static const QRegularExpression isAlign(QStringLiteral("^<(?:[\\w.-]+:)?vAlign\\b"));
    for (int i = p->extra.size() - 1; i >= 0; --i)
        if (isAlign.match(QString::fromUtf8(p->extra[i].xml.left(400))).hasMatch()) p->extra.removeAt(i);
    if (align == flow::Section::PageAlign::Top) return;
    const char *name = align == flow::Section::PageAlign::Center ? "center" : align == flow::Section::PageAlign::Justified ? "both" : "bottom";
    p->extra.push_back({sectionChildRank("vAlign"), QByteArray("<w:vAlign w:val=\"") + name + "\"/>"});
}

flow::Section flowSectionOf(const SectionProps &p, bool evenAndOdd)
{
    flow::Section s;
    const double w = p.pageW / 20.0, h = p.pageH / 20.0;
    const bool landscape = w > h;
    s.paper = landscape ? QSizeF(h, w) : QSizeF(w, h);
    s.orientation = landscape ? flow::Section::Orientation::Landscape : flow::Section::Orientation::Portrait;
    s.margins = QMarginsF(std::max(0, p.left + p.gutter) / 20.0, std::abs(p.top) / 20.0, std::max(0, p.right) / 20.0, std::abs(p.bottom) / 20.0);
    s.columns = std::max(1, p.cols);
    s.columnGap = p.colSpace / 20.0;
    s.columnLine = p.colSep && s.columns > 1;
    if (!p.colEqual && s.columns > 1 && int(p.colDefs.size()) == s.columns)
        for (const ColumnDef &c : p.colDefs) {
            s.columnWidths << std::max(1, c.width) / 20.0;
            s.columnSpaces << std::max(0, c.space) / 20.0;
        }
    s.headerDistance = p.header / 20.0;
    s.footerDistance = p.footer / 20.0;
    s.differentFirstPage = p.titlePg;
    s.differentOddEven = evenAndOdd;
    s.continuous = p.type == QLatin1String("continuous");
    s.startParity = p.type == QLatin1String("oddPage") ? flow::Section::Parity::Odd : p.type == QLatin1String("evenPage") ? flow::Section::Parity::Even : flow::Section::Parity::Any;
    s.pageBorders = pageBordersOf(p.extra);
    s.lineNumbers = lineNumbersOf(p.extra);
    s.pageAlign = pageAlignOf(p);
    s.firstPageTray = paperSourceOf(p, true);
    s.otherPageTray = paperSourceOf(p, false);
    s.firstPageNumber = p.pageStart;
    // (Page numbers that carry a chapter's number: the heading level of the style (w:chapStyle) and the separator (w:chapSep: a hyphen when it says none).)
    {
        static const QRegularExpression style(QStringLiteral("[\\s:]chapStyle\\s*=\\s*\"([0-9]+)\"")), separator(QStringLiteral("[\\s:]chapSep\\s*=\\s*\"(\\w+)\""));
        const QString attrs = QString::fromUtf8(p.pgNumAttrs.left(2000));
        if (const QRegularExpressionMatch m = style.match(attrs); m.hasMatch()) s.chapterStyle = std::clamp(m.captured(1).left(3).toInt(), 0, 9);
        const QString sep = separator.match(attrs).captured(1);
        s.chapterSeparator = sep == QLatin1String("period") ? QStringLiteral(".") : sep == QLatin1String("colon") ? QStringLiteral(":") : sep == QLatin1String("emDash") ? QString(QChar(0x2014))
                             : sep == QLatin1String("enDash") ? QString(QChar(0x2013)) : QStringLiteral("-");
    }
    s.pageNumberFormat = p.pageFormat == QLatin1String("lowerRoman") ? QStringLiteral("roman")
                         : p.pageFormat == QLatin1String("upperRoman") ? QStringLiteral("ROMAN")
                         : p.pageFormat == QLatin1String("lowerLetter") ? QStringLiteral("alpha")
                         : p.pageFormat == QLatin1String("upperLetter") ? QStringLiteral("ALPHA")
                         : p.pageFormat == QLatin1String("numberInDash") ? QStringLiteral("dash")
                         : p.pageFormat != QLatin1String("decimal") && numsys::knows(p.pageFormat) ? p.pageFormat   // (the other formats of numbersystems.h keep their names)
                                                                       : QString();
    return s;
}

void updateSectionProps(SectionProps *p, const flow::Section &s)
{
    const flow::Section was = flowSectionOf(*p, s.differentOddEven);
    const bool landscape = s.orientation == flow::Section::Orientation::Landscape;
    if (s.paper != was.paper || s.orientation != was.orientation) {
        const QSizeF shown = landscape ? QSizeF(s.paper.height(), s.paper.width()) : s.paper;
        p->pageW = int(std::lround(shown.width() * 20));
        p->pageH = int(std::lround(shown.height() * 20));
        p->orient = landscape ? QStringLiteral("landscape") : QStringLiteral("portrait");
        p->hasPgSz = true;
    }
    if (s.margins != was.margins) {
        p->left = std::max(0, int(std::lround(s.margins.left() * 20)) - p->gutter);
        p->right = int(std::lround(s.margins.right() * 20));
        p->top = int(std::lround(s.margins.top() * 20));
        p->bottom = int(std::lround(s.margins.bottom() * 20));
        p->hasPgMar = true;
    }
    if (s.columns != was.columns || s.columnGap != was.columnGap || s.columnWidths != was.columnWidths || s.columnSpaces != was.columnSpaces || s.columnLine != was.columnLine) {
        p->cols = std::max(1, s.columns);
        p->colSpace = int(std::lround(s.columnGap * 20));
        p->colSep = s.columnLine && s.columns > 1;
        p->colDefs.clear();
        p->colEqual = true;
        if (!s.columnWidths.isEmpty() && s.columnWidths.size() == s.columns && s.columns > 1) {
            p->colEqual = false;
            for (int i = 0; i < s.columns; ++i) p->colDefs.push_back({std::max(1, int(std::lround(s.columnWidths[i] * 20))), i < s.columnSpaces.size() ? int(std::lround(s.columnSpaces[i] * 20)) : 0});
        }
        p->hasCols = true;
    }
    if (s.headerDistance != was.headerDistance) p->header = int(std::lround(s.headerDistance * 20));
    if (s.footerDistance != was.footerDistance) p->footer = int(std::lround(s.footerDistance * 20));
    if (s.pageAlign != was.pageAlign) setPageAlign(p, s.pageAlign);
    if (s.firstPageTray != was.firstPageTray) setPaperSource(p, true, s.firstPageTray);
    if (s.otherPageTray != was.otherPageTray) setPaperSource(p, false, s.otherPageTray);
    if (s.differentFirstPage != was.differentFirstPage) p->titlePg = s.differentFirstPage;
    if (s.firstPageNumber != was.firstPageNumber) p->pageStart = s.firstPageNumber;
    if (s.pageNumberFormat != was.pageNumberFormat)
        p->pageFormat = s.pageNumberFormat == QLatin1String("roman") ? QStringLiteral("lowerRoman")
                        : s.pageNumberFormat == QLatin1String("ROMAN") ? QStringLiteral("upperRoman")
                        : s.pageNumberFormat == QLatin1String("alpha") ? QStringLiteral("lowerLetter")
                        : s.pageNumberFormat == QLatin1String("ALPHA") ? QStringLiteral("upperLetter")
                        : s.pageNumberFormat == QLatin1String("dash") ? QStringLiteral("numberInDash")
                        : numsys::knows(s.pageNumberFormat) ? s.pageNumberFormat
                                                                       : QString();
}

bool isStoredProperty(int property)
{
    switch (property) {
    case prop::Atom: case prop::ParaAttrs: case prop::RawBefore: case prop::RawAfter: case prop::RawBlock: case prop::RawPPr: case prop::SpacingAttrs:
    case prop::IndAttrs: case prop::NumExtra: case prop::OddTabs: case prop::SectionData: case prop::RawRPr: case prop::LastSection: case prop::MarkFormat: return true;
    default: return false;
    }
}

QVariant resolveStored(const WriteDoc &, const QVariant &value, int property)
{
    return isStoredProperty(property) && value.typeId() == QMetaType::Int ? QVariant(storedBytesOf(value.toInt())) : value;
}

// ---- the document

namespace {
int s_openDocuments = 0;   // (the store of bytes the formats refer to is emptied with the last)
quint64 s_lastId = 0;
}

bool anyDocumentIsOpen() { return s_openDocuments > 0; }

WriteDoc::WriteDoc() : m_id(++s_lastId), m_flow(std::make_unique<flow::FlowDocument>())
{
    ++s_openDocuments;
    m_flow->story()->setProperty(kTableStoreProperty, QVariant::fromValue(quintptr(&m_flow->tables)));
}

WriteDoc::~WriteDoc()
{
    if (m_fieldCodesCount > 0) tp::shownFieldCodeSets().remove(m_fieldCodesCount);
    office::EmbeddedFonts::release(this);
    // (The paginator watches the story, which the flowing document owns: it goes first.)
    m_pager.reset();
    m_flow.reset();
    if (--s_openDocuments == 0 && !byteStoreIsPinned()) clearByteStore();
}

std::unique_ptr<WriteDoc> WriteDoc::blank()
{
    std::unique_ptr<WriteDoc> doc(new WriteDoc());
    office::wml::Document d = newDocument();
    if (!jp::usesLetterPaper(QLocale())) {
        d.lastSection.pageW = 11906;   // A4
        d.lastSection.pageH = 16838;
    }
    doc->build(std::move(d));
    return doc;
}

namespace {

// A header or footer shows at most so many pictures (real ones have one to a dozen, and every page draws them all): the ones after the limit are cut out of its part, whole. How many
// were left out, over all the header and footer parts of the file.
constexpr int kMostPicturesInHeaderPart = 200;

int limitHeaderPictures(office::wml::Document &d)
{
    static const QRegularExpression tags(QStringLiteral("<(/?)(?:\\w+:)?(?:drawing|pict)(?=[\\s>/])[^>]*?(/?)>"));
    int left = 0;
    QSet<QString> seen;
    for (const office::Relationship &r : std::as_const(d.mainRelationships)) {
        if (r.external || !(r.type.endsWith(QLatin1String("/header")) || r.type.endsWith(QLatin1String("/footer"))) || seen.contains(r.target)) continue;
        seen.insert(r.target);
        for (office::wml::KeptPart &part : d.parts) {
            if (part.name.compare(r.target, Qt::CaseInsensitive) != 0) continue;
            const QString xml = QString::fromUtf8(part.data);
            if (xml.count(QLatin1String("drawing")) + xml.count(QLatin1String("pict")) <= kMostPicturesInHeaderPart) break;
            // (Pictures inside a picture's own text box are not counted: only the outermost ones, which are cut whole.)
            QVector<std::pair<qsizetype, qsizetype>> cuts;
            int depth = 0, count = 0;
            qsizetype from = 0;
            for (auto it = tags.globalMatch(xml); it.hasNext();) {
                const QRegularExpressionMatch m = it.next();
                const bool closing = !m.captured(1).isEmpty(), selfClosing = !m.captured(2).isEmpty();
                if (closing) {
                    if (depth > 0 && --depth == 0 && from >= 0 && count > kMostPicturesInHeaderPart) cuts.push_back({from, m.capturedEnd()});
                } else if (selfClosing) {
                    if (depth == 0 && ++count > kMostPicturesInHeaderPart) cuts.push_back({m.capturedStart(), m.capturedEnd()});
                } else if (depth++ == 0) {
                    ++count;
                    from = m.capturedStart();
                }
            }
            if (cuts.isEmpty()) break;
            QString cut = xml;
            for (qsizetype i = cuts.size() - 1; i >= 0; --i) cut.remove(cuts[i].first, cuts[i].second - cuts[i].first);
            part.data = cut.toUtf8();
            left += int(cuts.size());
            break;
        }
    }
    return left;
}

// A document keeps at most so many chart workbooks, and so many bytes of them (as an insert holds it to, and the other programs' files): the charts after the limit lose the link to their workbook, and
// show the numbers their part stores. How many were let go.
int limitKeptWorkbooks(office::wml::Document &d)
{
    const jp::KeptChartLimits limits = jp::keptChartLimits();
    static const QRegularExpression external(QStringLiteral("<(\\w+:)?externalData\\b[^>]*?(/>|>.*?</(\\w+:)?externalData>)"), QRegularExpression::DotMatchesEverythingOption);
    auto partIndex = [&d](const QString &name) {
        for (qsizetype i = 0; i < d.parts.size(); ++i)
            if (d.parts[i].name.compare(name, Qt::CaseInsensitive) == 0) return i;
        return qsizetype(-1);
    };
    int kept = 0, dropped = 0;
    qint64 bytes = 0;
    const QVector<office::Relationship> mains = d.mainRelationships;
    for (const office::Relationship &main : mains) {
        if (main.external || !main.type.endsWith(QLatin1String("/chart")) || !d.partRelationships.contains(main.target)) continue;
        QVector<office::Relationship> &links = d.partRelationships[main.target];
        bool lost = false;
        for (qsizetype i = 0; i < links.size();) {
            const office::Relationship r = links[i];
            if (r.external || !r.type.endsWith(QLatin1String("/package"))) {
                ++i;
                continue;
            }
            const qsizetype at = partIndex(r.target);
            const qint64 size = at < 0 ? 0 : d.parts[at].data.size();
            if (kept + 1 <= limits.workbooks && bytes + size <= limits.bytes) {
                ++kept;
                bytes += size;
                ++i;
                continue;
            }
            links.removeAt(i);
            lost = true;
            bool named = false;
            for (auto it = d.partRelationships.cbegin(); it != d.partRelationships.cend() && !named; ++it)
                for (const office::Relationship &o : it.value()) named = named || (!o.external && o.target.compare(r.target, Qt::CaseInsensitive) == 0);
            for (const office::Relationship &o : std::as_const(d.mainRelationships)) named = named || (!o.external && o.target.compare(r.target, Qt::CaseInsensitive) == 0);
            if (!named && at >= 0) d.parts.removeAt(at);
        }
        if (!lost) continue;
        ++dropped;
        const qsizetype chart = partIndex(main.target);
        if (chart >= 0) {
            QString text = QString::fromUtf8(d.parts[chart].data);
            text.remove(external);
            d.parts[chart].data = text.toUtf8();
        }
    }
    return dropped;
}

// A .docx whose document defaults say nothing of a font, or of a size, leaves them to the program that shows it: such files were written to be seen in a serif face (Times New Roman) at
// 10 points, as the reference program shows them (checked: an empty default gives that, a default naming a font only gives 10 points, a default naming a size only gives the face).
// Only a file that has run defaults at all is filled in; a file with none, and a file that names a font, a theme font, or a size, is read as it is.
void fillApplicationRunDefaults(office::wml::StyleSheet &sheet)
{
    if (!sheet.docDefaults.contains("rPrDefault")) return;
    office::wml::RunProps &r = sheet.defaultRun;
    const office::wml::Fonts none;
    const office::wml::Fonts &f = r.fonts ? *r.fonts : none;
    if (f.ascii.isEmpty() && f.hAnsi.isEmpty() && f.asciiTheme.isEmpty() && f.hAnsiTheme.isEmpty()) {
        office::wml::Fonts filled = f;
        filled.ascii = filled.hAnsi = QStringLiteral("Times New Roman");
        r.fonts = filled;
    }
    if (!r.size) r.size = 20;
}

// The Id of the comment a mark of a comment (the start or end of its range, or its reference) is of; empty for any other piece.
QString commentIdOf(const office::wml::Inline &a)
{
    using office::wml::Inline;
    const bool range = a.kind == Inline::ParaAtom && a.role == Inline::Single && (a.tag == QLatin1String("commentRangeStart") || a.tag == QLatin1String("commentRangeEnd"));
    if (!range && !(a.kind == Inline::RunAtom && a.tag == QLatin1String("commentReference"))) return QString();
    const qsizetype at = a.raw.indexOf(":id=\""), to = at < 0 ? -1 : a.raw.indexOf('"', at + 5);
    return to > at ? QString::fromLatin1(a.raw.mid(at + 5, to - at - 5)) : QString();
}

// A file holds a comment once, in the new place of a tracked move (its old place has none). In the window the comment is in both places, so that Reject puts it back in the old one and Accept leaves it
// in the new one: the marks of each comment that is wholly in a move's new place are copied into the same place of the old one. Nothing is copied unless every paragraph of the two places has the same
// length, so that no comment is left with half its marks.
void putCommentsInOldPlace(office::wml::Document &d)
{
    using office::wml::Inline;
    auto nameOf = [](const QByteArray &raw) {
        const qsizetype at = raw.indexOf("w:name=\""), to = at < 0 ? -1 : raw.indexOf('"', at + 8);
        return to > at ? QString::fromLatin1(raw.mid(at + 8, to - at - 8)) : QString();
    };
    // The paragraphs of each range of a move (0: the old place, 1: the new), by the move's name.
    QHash<QString, QVector<int>> places[2];
    QString open[2];
    QHash<QString, int> everywhere;
    for (int b = 0; b < int(d.body.size()); ++b) {
        if (d.body[b].isRaw) continue;
        bool in[2] = {!open[0].isEmpty(), !open[1].isEmpty()};
        QString name[2] = {open[0], open[1]};
        bool ends[2] = {false, false};
        for (const Inline &a : std::as_const(d.body[b].para.content)) {
            const QString id = commentIdOf(a);
            if (!id.isEmpty()) ++everywhere[id];
            if (a.kind != Inline::ParaAtom || a.role != Inline::Single) continue;
            for (int k = 0; k < 2; ++k) {
                if (a.tag == QLatin1String(k ? "moveToRangeStart" : "moveFromRangeStart")) name[k] = nameOf(a.raw), in[k] = true, ends[k] = false;
                else if (a.tag == QLatin1String(k ? "moveToRangeEnd" : "moveFromRangeEnd")) ends[k] = true;
            }
        }
        for (int k = 0; k < 2; ++k) {
            if (in[k] && !name[k].isEmpty()) places[k][name[k]].push_back(b);
            open[k] = ends[k] || !in[k] ? QString() : name[k];
        }
    }
    auto weightOf = [](const Inline &a) { return a.kind == Inline::Text ? int(a.text.size()) : a.kind == Inline::RunAtom && commentIdOf(a).isEmpty() ? 1 : 0; };
    for (auto it = places[1].cbegin(); it != places[1].cend(); ++it) {
        const QVector<int> &now = it.value(), &was = places[0].value(it.key());
        if (was.size() != now.size()) continue;
        QHash<QString, int> inNew, inOld;
        for (int b : now)
            for (const Inline &a : std::as_const(d.body[b].para.content))
                if (const QString id = commentIdOf(a); !id.isEmpty()) ++inNew[id];
        for (int b : was)
            for (const Inline &a : std::as_const(d.body[b].para.content))
                if (const QString id = commentIdOf(a); !id.isEmpty()) ++inOld[id];
        QVector<QVector<Inline>> made;
        bool ok = true;
        for (int k = 0; k < now.size() && ok; ++k) {
            // The marks to copy, each with how many characters (and objects) come before it.
            QVector<QPair<int, Inline>> marks;
            int total = 0, oldTotal = 0;
            for (const Inline &a : std::as_const(d.body[now[k]].para.content)) {
                const QString id = commentIdOf(a);
                if (!id.isEmpty() && inNew.value(id) == everywhere.value(id) && !inOld.contains(id)) marks.push_back({total, a});
                total += weightOf(a);
            }
            QVector<Inline> out;
            int cum = 0, wrapped = 0, next = 0;
            auto flush = [&] {
                while (wrapped > 0 && next < marks.size() && marks[next].first <= cum) out.push_back(marks[next++].second);
            };
            for (const Inline &a : std::as_const(d.body[was[k]].para.content)) {
                const bool wrapper = a.kind == Inline::ParaAtom && a.tag == QLatin1String("moveFrom") && a.role != Inline::Single;
                if (wrapper && a.role == Inline::Close) flush();
                if (wrapper) wrapped = std::max(0, wrapped + (a.role == Inline::Open ? 1 : -1));
                // (A mark at the very start of the old words goes inside the wrapper that holds them, after its opening.)
                if (wrapper && a.role == Inline::Open) out.push_back(a);
                flush();
                if (wrapper && a.role == Inline::Open) continue;
                if (a.kind == Inline::Text && wrapped > 0) {
                    int pos = 0;
                    const int len = int(a.text.size());
                    while (next < marks.size() && marks[next].first < cum + len) {
                        const int upTo = marks[next].first - cum;
                        if (upTo > pos) {
                            Inline part = a;
                            part.text = a.text.mid(pos, upTo - pos);
                            out.push_back(part);
                            pos = upTo;
                        }
                        out.push_back(marks[next++].second);
                    }
                    Inline rest = a;
                    rest.text = a.text.mid(pos);
                    if (!rest.text.isEmpty()) out.push_back(rest);
                } else {
                    out.push_back(a);
                }
                cum += weightOf(a);
                oldTotal = cum;
            }
            ok = next == marks.size() && oldTotal == total;
            made.push_back(out);
        }
        if (ok)
            for (int k = 0; k < now.size(); ++k) d.body[was[k]].para.content = made[k];
    }
}

} // namespace

std::unique_ptr<WriteDoc> WriteDoc::fromDocx(const QByteArray &zip, QString *error, QStringList *notes, bool fillDefaults)
{
    office::wml::Document d;
    ReadNotes rn;
    if (!readDocx(zip, &d, error, &rn)) return nullptr;
    if (fillDefaults) fillApplicationRunDefaults(d.styles);
    putCommentsInOldPlace(d);
    if (const int dropped = limitHeaderPictures(d); dropped > 0) {
        rn.notes << QCoreApplication::translate("jp::Editor", "Pictures in a header or footer after the first %1 of each were left out, because a header or footer shows no more than that.").arg(kMostPicturesInHeaderPart);
        rn.leftOut = true;
    }
    if (const int dropped = limitKeptWorkbooks(d); dropped > 0) rn.notes << QCoreApplication::translate("jp::Editor", "%n chart(s) could not keep their workbook, so only the numbers the chart shows are kept.", nullptr, dropped);
    // Page Setup > Multiple pages: two pages to a sheet and the reverse book fold are not built. The file keeps them (its settings part is written as it was), and the person is told.
    if (!d.settingsName.isEmpty()) {
        for (const office::wml::KeptPart &part : std::as_const(d.parts)) {
            if (part.name != d.settingsName) continue;
            const office::wml::CompatOptions pages = office::wml::readCompatOptions(part.data);
            if (pages.twoPagesPerSheet) rn.notes << QCoreApplication::translate("jp::Editor", "This file is set to print 2 pages per sheet. The setting stays in the file when you save it as a .docx file, but printing does not use it.");
            if (pages.bookFoldReverse) rn.notes << QCoreApplication::translate("jp::Editor", "This file is set to print a booklet with the reverse book fold. The setting stays in the file when you save it as a .docx file, but printing does not use it.");
            break;
        }
    }
    std::unique_ptr<WriteDoc> doc(new WriteDoc());
    // The fonts the file carries are the document's own while it is open (WriteDoc::~WriteDoc lets them go).
    QStringList fontNotes;
    QVector<office::EmbeddedFace> faces = office::wml::readEmbeddedFonts(d, &fontNotes);
    rn.notes << fontNotes;
    doc->readNotes = rn.notes;
    doc->m_hadMacros = rn.hadMacros;
    doc->m_leftOut = rn.leftOut;
    if (notes) *notes = rn.notes;
    doc->build(std::move(d));
    doc->m_flow->env.familyAliases = office::EmbeddedFonts::use(doc.get(), std::move(faces));
    // Page borders of little pictures are kept (the section's own XML is written back as it was) and drawn as plain lines: say so.
    bool art = false;
    for (int i = 0; i < int(doc->flow().sections.size()) && !art; ++i) {
        const flow::PageBorders &b = doc->flow().section(i).pageBorders;
        art = (b.top.present && b.top.art) || (b.left.present && b.left.art) || (b.bottom.present && b.bottom.art) || (b.right.present && b.right.art);
    }
    if (art) {
        const QString note = QCoreApplication::translate("jp::Editor", "Page borders made of little pictures are shown as plain lines. The file keeps the pictures when you save it as a .docx file.");
        doc->readNotes << note;
        if (notes) *notes << note;
    }
    return doc;
}

std::unique_ptr<WriteDoc> WriteDoc::fromDoc(const QByteArray &bytes, QString *error, QStringList *notes)
{
    office::wml::Document d;
    ReadNotes rn;
    if (!office::doc::readDoc(bytes, &d, error, &rn)) return nullptr;
    if (const int dropped = limitHeaderPictures(d); dropped > 0) {
        rn.notes << QCoreApplication::translate("jp::Editor", "Pictures in a header or footer after the first %1 of each were left out, because a header or footer shows no more than that.").arg(kMostPicturesInHeaderPart);
        rn.leftOut = true;
    }
    std::unique_ptr<WriteDoc> doc(new WriteDoc());
    doc->readNotes = rn.notes;
    doc->m_hadMacros = rn.hadMacros;
    doc->m_leftOut = rn.leftOut;
    if (notes) *notes = rn.notes;
    doc->build(std::move(d));
    return doc;
}

std::unique_ptr<WriteDoc> WriteDoc::fromOdt(const QByteArray &bytes, QString *error, QStringList *notes)
{
    QStringList left;
    const QByteArray zip = office::odt::toDocxPackage(bytes, error, &left);
    if (zip.isEmpty()) return nullptr;
    std::unique_ptr<WriteDoc> doc = fromDocx(zip, error, notes, false);
    if (!doc) return nullptr;
    // What the file had that is left out is said with what the reader left out; the document is then not written back over the file it came from.
    for (const QString &l : std::as_const(left)) {
        doc->readNotes << l;
        if (notes) *notes << l;
    }
    if (!left.isEmpty()) doc->m_leftOut = true;
    return doc;
}

std::unique_ptr<WriteDoc> WriteDoc::fromWml(office::wml::Document &&d)
{
    std::unique_ptr<WriteDoc> doc(new WriteDoc());
    doc->build(std::move(d));
    return doc;
}

std::unique_ptr<WriteDoc> WriteDoc::fromRtf(const QByteArray &bytes, QString *error, QStringList *notes)
{
    office::wml::Document d;
    ReadNotes rn;
    if (!office::rtf::readRtf(bytes, &d, error, &rn)) return nullptr;
    std::unique_ptr<WriteDoc> doc(new WriteDoc());
    doc->readNotes = rn.notes;
    doc->m_hadMacros = rn.hadMacros;
    doc->m_leftOut = rn.leftOut;
    if (notes) *notes = rn.notes;
    doc->build(std::move(d));
    return doc;
}

std::unique_ptr<WriteDoc> WriteDoc::fromFile(const QByteArray &bytes, QString *error, QStringList *notes, const QString &baseDir)
{
    // By what is inside: an OpenDocument text (a ZIP whose mimetype says so), then Rich Text Format ("{\\rtf"), then an old binary file (a compound file), else a .docx.
    if (office::odt::looksLikeOdt(bytes)) return fromOdt(bytes, error, notes);
    if (office::rtf::looksLikeRtf(bytes)) return fromRtf(bytes, error, notes);
    if (office::wml::looksLikeHtml(bytes)) {
        office::wml::Document page;
        if (!office::wml::readHtml(bytes, &page, error, baseDir)) return nullptr;
        const QByteArray docx = office::wml::writeDocx(page, error);
        return docx.isEmpty() ? nullptr : fromDocx(docx, error, notes, false);
    }
    return office::doc::looksLikeCompoundFile(bytes) ? fromDoc(bytes, error, notes) : fromDocx(bytes, error, notes);
}
void WriteDoc::build(office::wml::Document &&doc)
{
    m_wml = std::move(doc);
    QVector<Block> body;
    body.swap(m_wml.body);
    m_last = m_wml.lastSection;
    m_last.oddEvenHeaders = m_wml.evenAndOddHeaders;
    m_oddEvenAtOpen = m_wml.evenAndOddHeaders;
    m_compatAtOpen = m_wml.compatMode;
    m_stylesCountAtOpen = m_wml.styles.styles.size();
    m_stylesModifiedAtOpen = m_wml.styles.modified;
    setUpEnvironment();
    loadNotes();
    loadEndnotes();
    buildStory(body);
    spreadCitationsAtOpen();
    measureNoteSeparator();
    settleTables();
    syncSections();
    m_pager = std::make_unique<flow::Paginator>(m_flow.get());
    QTextDocument *s = story();
    s->setUndoRedoEnabled(true);
    s->setModified(false);
    m_blockCount = s->blockCount();
    connect(s, &QTextDocument::contentsChange, this, &WriteDoc::storyChanged);
    watchHistory(s);
    rememberCommentsAtOpen(*this);
}

void WriteDoc::setUpEnvironment()
{
    flow::FlowDocument &f = *m_flow;
    if (m_wml.hasTheme) {
        const Theme &t = m_wml.theme;
        if (!t.majorLatin.isEmpty()) f.env.fonts.heading = t.majorLatin;
        if (!t.minorLatin.isEmpty()) f.env.fonts.body = t.minorLatin;
        f.env.fonts.name = t.fontSchemeName;
        ColorScheme cs = f.env.colors;
        cs.name = t.colorSchemeName;
        cs.c[Main] = t.colors[Theme::Dark1];
        cs.c[Accent1] = t.colors[Theme::Accent1];
        cs.c[Accent2] = t.colors[Theme::Accent2];
        cs.c[Accent3] = t.colors[Theme::Accent3];
        cs.c[Accent4] = t.colors[Theme::Accent4];
        cs.c[Accent5] = t.colors[Theme::Accent5];
        cs.c[jp::Hyperlink] = t.colors[Theme::Hyperlink];
        cs.c[Followed] = t.colors[Theme::FollowedHyperlink];
        f.env.colors = cs;
    }
    f.env.defaultTab = std::max(1, m_wml.defaultTabStop) / 20.0;
    m_last.defaultTabStop = m_defaultTabAtOpen = m_wml.defaultTabStop;
    f.pageColor = QColor();
    m_last.pageColor = m_pageColorAtOpen = QString();
    f.env.wordLines = true;
    // Punctuation hangs past the margin only where the file has the East Asian layout on (and not its own option against it).
    f.env.wordNoHang = true;
    f.hyphenateCaps = true;   // (words in capitals are hyphenated as the file's format says, unless its settings say not)
    if (!m_wml.settingsName.isEmpty()) {
        // (One reading of the part for all of them.)
        const QByteArray settingsBytes = partData(m_wml.settingsName);
        m_trackChanges = m_trackAtOpen = office::wml::settingsTrackRevisions(settingsBytes);
        m_protection = m_protectionAtOpen = office::wml::settingsDocumentProtection(settingsBytes);
        m_rulerGuides = m_rulerGuidesAtOpen = office::wml::settingsRulerGuides(settingsBytes);
        readMailSettings(settingsBytes);
        const office::wml::CompatOptions compat = office::wml::readCompatOptions(settingsBytes);
        // The page color (w:background), when it is a color and the settings say that it is shown. One that is not shown stays in the file as it is.
        if (compat.backgroundShown) {
            static const QRegularExpression background(QStringLiteral("<(?:[\\w.-]+:)?background\\b[^>]*?\\bcolor=\"([0-9A-Fa-f]{6})\""));
            const QRegularExpressionMatch m = background.match(QString::fromUtf8(m_wml.beforeBody));
            if (m.hasMatch()) {
                f.pageColor = QColor(QLatin1Char('#') + m.captured(1));
                m_last.pageColor = m_pageColorAtOpen = m.captured(1).toUpper();
            }
        }
        // Words are hyphenated where the file asks (w:autoHyphenation), but for the zone that it sets.
        f.hyphenate = compat.autoHyphenation;
        f.hyphenZone = compat.hyphenationZone / 20.0;
        f.mirrorMargins = compat.mirrorMargins;
        f.hyphenLimit = compat.consecutiveHyphenLimit;
        f.hyphenateCaps = !compat.doNotHyphenateCaps;
        m_last.doNotHyphenateCaps = m_noHyphenCapsAtOpen = compat.doNotHyphenateCaps;
        m_last.autoHyphenation = m_hyphenAtOpen = compat.autoHyphenation;
        m_last.hyphenationZone = m_hyphenZoneAtOpen = compat.hyphenationZone;
        m_last.consecutiveHyphenLimit = m_hyphenLimitAtOpen = compat.consecutiveHyphenLimit;
        m_last.mirrorMargins = m_mirrorAtOpen = compat.mirrorMargins;
        m_last.gridSpacing = m_gridAtOpen = m_gridSeen = compat.gridSpacing;
        m_bookFold = m_bookFoldAtOpen = compat.bookFold;
        m_bookFoldSheets = m_bookFoldSheetsAtOpen = compat.bookFold ? compat.bookFoldSheets : 0;
        // (And how the endnotes are numbered, read here once, not at each story's making.)
        const office::wml::NoteNumbering endnotes = office::wml::readNoteNumbering(partData(m_wml.settingsName), "endnotePr");
        if (!endnotes.format.isEmpty()) m_endnoteFormat = endnotes.format;
        if (endnotes.start > 0) m_endnoteStart = endnotes.start;
        m_endnotePosition = endnotes.position;
        m_endnoteRestartSections = office::wml::noteNumberRestart(settingsBytes, "endnotePr") == QLatin1String("eachSect");
        f.env.wordNoHang = !compat.useFELayout || compat.doNotWrapTextWithPunct;
        f.env.wordSpaceSums = compat.doNotUseHTMLParagraphAutoSpacing;
        f.env.wordNoHangStop = compat.noTabHangInd;
        f.env.wordNoNumberIndentStop = compat.doNotUseIndentAsNumberingTabStop;
        // Lines of whole points are the 2003 programs' (every practice document that asks for them is of compatibility mode 11): not a file of the 2010 program's mode (14) or after.
        f.env.wordWholePointLines = compat.suppressTopSpacingWP && m_wml.compatMode < 14;
        f.env.wordNoLeading = compat.noLeading;
        f.env.wordWrapTrailSpaces = compat.wrapTrailSpaces;
        // Full justification in the older program's way: a justified line may give up a little over a third of each space to take in one more word (the narrowest spaces in
        // the files' own pages are 0.64 of a space).
        f.env.wordSpaceShrink = compat.wpJustification ? 0.36 : 0.0;
        f.markFollowsBreak = m_wml.compatMode >= 15 || compat.splitPgBreakAndParaMark;
        f.spaceBeforeAfterBreak = !compat.suppressSpBfAfterPgBrk;
    }
    // The stand-ins for the fonts the file names that the machine doesn't have, by what its font table says of each (wordStandInFor).
    for (const KeptPart &part : m_wml.parts) {
        if (!part.name.endsWith(QLatin1String("fontTable.xml"), Qt::CaseInsensitive)) continue;
        QVector<office::wml::FontEntry> fonts;
        if (office::wml::readFonts(partData(part.name), &fonts))
            for (const office::wml::FontEntry &font : fonts) {
                if (font.name.isEmpty()) continue;
                if (const QString standIn = wordStandInFor(font.alternate, font.family, font.pitch, font.panose, font.charset); !standIn.isEmpty())
                    f.env.standIns.insert(font.name.toLower(), standIn);
            }
        break;
    }
    QFont body(f.env.fonts.body);
    body.setPointSizeF(m_wml.styles.defaultRun.size.value_or(22) / 2.0);
    f.story()->setDefaultFont(body);
}

void WriteDoc::storyChanged(int position, int removed, int added)
{
    m_footnoteRefsValid = false;
    m_endnoteRefIndexValid = false;
    // An equation's picture is the size and color of its run, whatever changed them (a style, the theme, a format painted, cleared formatting): made again, in the step that changed it.
    if (!m_refreshingEquations && !m_syncing && !m_refreshingCopies && !m_buildingEndnotes && added > 0) {
        m_refreshingEquations = true;
        refreshEquationPictures(*this, story(), position, std::min(position + added, story()->characterCount()), true);
        m_refreshingEquations = false;
    }
    if (m_endnotesPart == NotesPart::Readable) followEndnoteReferences(position, removed, added);
    if (m_endnotesPart == NotesPart::Readable && !m_buildingEndnotes && !m_syncing) touchEndnotes(position, removed, added);
    if (m_syncing || m_refreshingCopies) return;   // (a copy of a note set again alone moves no section's break)
    const int blocks = story()->blockCount();
    if (blocks != m_blockCount || removed > 1 || added > 1) {
        m_blockCount = blocks;
        syncSections();
    } else if (position == 0 && storedBytes(story()->begin().blockFormat(), prop::LastSection) != m_lastBytes) {
        syncSections();   // (the last section's properties are the first paragraph's, and an undo may have changed them)
    }
}

// ---- the file's links and parts

Relationship WriteDoc::mainRelationship(const QString &id) const
{
    for (const Relationship &r : m_wml.mainRelationships)
        if (r.id == id) return r;
    return {};
}

QByteArray WriteDoc::partData(const QString &name, QString *contentType) const
{
    for (const KeptPart &p : m_wml.parts)
        if (p.name.compare(name, Qt::CaseInsensitive) == 0) {
            if (contentType) *contentType = p.contentType;
            return p.data;
        }
    return {};
}

QString nextRelationshipId(const QVector<Relationship> &links)
{
    QSet<QString> used;
    for (const Relationship &r : links) used.insert(r.id);
    for (int n = int(links.size()) + 1;; ++n)
        if (!used.contains(QStringLiteral("rId%1").arg(n))) return QStringLiteral("rId%1").arg(n);
}

QString WriteDoc::addExternalLink(const QString &type, const QString &target)
{
    for (const Relationship &r : m_wml.mainRelationships)
        if (r.external && r.type == type && r.target == target) return r.id;
    Relationship r;
    r.id = nextRelationshipId(m_wml.mainRelationships);
    r.type = type;
    r.target = target;
    r.external = true;
    m_wml.mainRelationships.push_back(r);
    m_madeLinks.insert(r.id);
    return r.id;
}

QString WriteDoc::addMedia(const QByteArray &bytes, const QString &extension, const QString &contentType, bool *added)
{
    if (added) *added = false;
    for (const KeptPart &p : m_wml.parts) {
        if (p.data.size() != bytes.size() || p.data != bytes) continue;
        for (const Relationship &r : m_wml.mainRelationships)
            if (!r.external && r.type.endsWith(QLatin1String("/image")) && p.name.compare(r.target, Qt::CaseInsensitive) == 0) return r.id;
    }
    if (added) *added = true;
    QSet<QString> taken;
    for (const KeptPart &p : m_wml.parts) taken.insert(p.name.toLower());
    taken.insert(m_wml.mainName.toLower());
    QString name;
    for (int n = 1;; ++n) {
        name = QStringLiteral("/word/media/image%1.%2").arg(n).arg(extension);
        if (!taken.contains(name.toLower())) break;
    }
    KeptPart part;
    part.name = name;
    part.contentType = contentType;
    part.data = bytes;
    m_wml.parts.push_back(part);
    Relationship r;
    r.id = nextRelationshipId(m_wml.mainRelationships);
    r.type = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/image");
    r.target = name;
    m_wml.mainRelationships.push_back(r);
    m_madeMedia.insert(r.id, name);
    return r.id;
}

void WriteDoc::letGoOfMediaIfUnused(const QString &id)
{
    for (const Relationship &r : m_wml.mainRelationships)
        if (r.id == id && !r.external && r.type.endsWith(QLatin1String("/image"))) m_madeMedia.insert(id, r.target);
}

namespace {

QVector<Relationship> *relsOfPartNamed(QMap<QString, QVector<Relationship>> &all, const QString &part)
{
    for (auto it = all.begin(); it != all.end(); ++it)
        if (it.key().compare(part, Qt::CaseInsensitive) == 0) return &it.value();
    return nullptr;
}

} // namespace

QByteArray WriteDoc::partMediaData(const QString &part, const QString &id) const
{
    if (part.isEmpty()) return relatedPartData(id);
    for (auto it = m_wml.partRelationships.cbegin(); it != m_wml.partRelationships.cend(); ++it)
        if (it.key().compare(part, Qt::CaseInsensitive) == 0)
            for (const Relationship &r : it.value())
                if (r.id == id && !r.external) return partData(r.target);
    return {};
}

QString WriteDoc::addPartMedia(const QString &part, const QByteArray &bytes, const QString &extension, const QString &contentType, bool *added)
{
    if (part.isEmpty()) return addMedia(bytes, extension, contentType, added);
    if (added) *added = false;
    QVector<Relationship> *found = relsOfPartNamed(m_wml.partRelationships, part);
    QVector<Relationship> &rels = found ? *found : m_wml.partRelationships[part];
    for (const KeptPart &p : m_wml.parts) {
        if (p.data.size() != bytes.size() || p.data != bytes) continue;
        for (const Relationship &r : rels)
            if (!r.external && r.type.endsWith(QLatin1String("/image")) && p.name.compare(r.target, Qt::CaseInsensitive) == 0) return r.id;
    }
    if (added) *added = true;
    QSet<QString> taken;
    for (const KeptPart &p : m_wml.parts) taken.insert(p.name.toLower());
    taken.insert(m_wml.mainName.toLower());
    QString name;
    for (int n = 1;; ++n) {
        name = QStringLiteral("/word/media/image%1.%2").arg(n).arg(extension);
        if (!taken.contains(name.toLower())) break;
    }
    KeptPart kept;
    kept.name = name;
    kept.contentType = contentType;
    kept.data = bytes;
    m_wml.parts.push_back(kept);
    Relationship r;
    r.id = nextRelationshipId(rels);
    r.type = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/image");
    r.target = name;
    rels.push_back(r);
    m_madePartMedia.insert({part, r.id});
    return r.id;
}

void WriteDoc::removePartMedia(const QString &part, const QString &id)
{
    if (part.isEmpty()) return removeMedia(id);
    m_madePartMedia.remove({part, id});
    QVector<Relationship> *rels = relsOfPartNamed(m_wml.partRelationships, part);
    if (!rels) return;
    QString target;
    for (qsizetype i = 0; i < rels->size(); ++i)
        if ((*rels)[i].id == id && !(*rels)[i].external) {
            target = (*rels)[i].target;
            rels->removeAt(i);
            break;
        }
    if (target.isEmpty()) return;
    auto names = [&target](const QVector<Relationship> &links) {
        for (const Relationship &r : links)
            if (!r.external && r.target.compare(target, Qt::CaseInsensitive) == 0) return true;
        return false;
    };
    bool held = names(m_wml.mainRelationships);
    for (auto it = m_wml.partRelationships.cbegin(); !held && it != m_wml.partRelationships.cend(); ++it) held = names(it.value());
    if (held) return;
    for (qsizetype i = 0; i < m_wml.parts.size(); ++i)
        if (m_wml.parts[i].name.compare(target, Qt::CaseInsensitive) == 0) {
            m_wml.parts.removeAt(i);
            return;
        }
}

void WriteDoc::letGoOfPartMediaIfUnused(const QString &part, const QString &id)
{
    if (part.isEmpty()) return letGoOfMediaIfUnused(id);
    m_madePartMedia.insert({part, id});
}

QString WriteDoc::partOfPictureAt(const QTextDocument *story, int position) const
{
    if (story != this->story()) return storyPartName(story);
    const QTextBlock block = story->findBlock(position);
    return block.isValid() && endnoteIdOf(block) ? QStringLiteral("/word/endnotes.xml") : QString();
}

QVector<Relationship> WriteDoc::relationshipsOfPart(const QString &part) const { return m_wml.partRelationships.value(part); }

QString WriteDoc::addOwnedPart(const QString &folder, const QString &base, const QString &extension, const QByteArray &data, const QString &contentType)
{
    QSet<QString> taken;
    for (const KeptPart &p : m_wml.parts) taken.insert(p.name.toLower());
    QString name;
    for (int n = 1;; ++n) {
        name = QStringLiteral("%1/%2%3.%4").arg(folder, base).arg(n).arg(extension);
        if (!taken.contains(name.toLower())) break;
    }
    KeptPart part;
    part.name = name;
    part.contentType = contentType;
    part.data = data;
    m_wml.parts.push_back(part);
    m_ownedParts.insert(name);
    return name;
}

void WriteDoc::retargetPartRelationship(const QString &part, const QString &id, const QString &target)
{
    for (Relationship &r : m_wml.partRelationships[part])
        if (r.id == id) r.target = target;
}

void WriteDoc::discardPart(const QString &part)
{
    m_wml.partRelationships.remove(part);
    m_ownedParts.remove(part);
    for (qsizetype i = 0; i < m_wml.parts.size(); ++i)
        if (m_wml.parts[i].name.compare(part, Qt::CaseInsensitive) == 0) {
            m_wml.parts.removeAt(i);
            break;
        }
}

void WriteDoc::setPartRelationships(const QString &part, const QVector<Relationship> &links) { m_wml.partRelationships.insert(part, links); }

void WriteDoc::releaseRelatedPart(const QString &id, const QString &workbookPart)
{
    for (const Relationship &r : m_wml.mainRelationships)
        if (r.id == id && !r.external) m_madeMedia.insert(id, r.target);
    if (!workbookPart.isEmpty()) m_ownedParts.insert(workbookPart);
}

QByteArray WriteDoc::relatedPartData(const QString &id) const
{
    for (const Relationship &r : m_wml.mainRelationships)
        if (r.id == id && !r.external) return partData(r.target);
    return {};
}

QString WriteDoc::addRelatedPart(const QString &folder, const QString &base, const QString &extension, const QByteArray &data, const QString &contentType, const QString &relationshipType, const QString &likePart)
{
    QSet<QString> taken;
    for (const KeptPart &p : m_wml.parts) taken.insert(p.name.toLower());
    taken.insert(m_wml.mainName.toLower());
    QString name;
    for (int n = 1;; ++n) {
        name = QStringLiteral("%1/%2%3.%4").arg(folder, base).arg(n).arg(extension);
        if (!taken.contains(name.toLower())) break;
    }
    KeptPart part;
    part.name = name;
    part.contentType = contentType;
    part.data = data;
    m_wml.parts.push_back(part);
    Relationship r;
    r.id = nextRelationshipId(m_wml.mainRelationships);
    r.type = relationshipType;
    r.target = name;
    m_wml.mainRelationships.push_back(r);
    m_madeMedia.insert(r.id, name);
    // (A chart made from another has the same workbook and the same shapes over it.)
    if (!likePart.isEmpty() && m_wml.partRelationships.contains(likePart)) m_wml.partRelationships.insert(name, m_wml.partRelationships.value(likePart));
    return r.id;
}

qint64 WriteDoc::mediaBytes() const
{
    qint64 total = 0;
    for (const KeptPart &p : m_wml.parts)
        if (p.contentType.startsWith(QLatin1String("image/"))) total += p.data.size();
    return total;
}

// ---- sections

SectionProps WriteDoc::sectionProps(int index) const
{
    return m_sections[std::clamp(index, 0, int(m_sections.size()) - 1)];
}

void WriteDoc::syncSections()
{
    if (m_syncing) return;
    m_syncing = true;
    bool oddEvenChanged = false, gridChanged = false;
    // The last section's properties are the first paragraph's, so that a change to them is one step of the text's undo.
    {
        const QByteArray bytes = storedBytes(story()->begin().blockFormat(), prop::LastSection);
        if (!bytes.isEmpty()) m_last = unpackSection(bytes);
        m_lastBytes = bytes;
        // (Different headers on odd and even pages is the document's: the last section's record carries it, so that an undo brings it back.)
        if (m_last.oddEvenHeaders != m_wml.evenAndOddHeaders) {
            m_wml.evenAndOddHeaders = m_last.oddEvenHeaders;
            for (flow::Section &section : m_flow->sections) section.differentOddEven = m_wml.evenAndOddHeaders;
            oddEvenChanged = true;
        }
        // (So are facing pages with mirrored margins, and automatic hyphenation.)
        if (m_last.mirrorMargins != m_flow->mirrorMargins) {
            m_flow->mirrorMargins = m_last.mirrorMargins;
            oddEvenChanged = true;
        }
        if (m_last.pageColor.toLower() != (m_flow->pageColor.isValid() ? m_flow->pageColor.name().mid(1) : QString())) {
            m_flow->pageColor = m_last.pageColor.isEmpty() ? QColor() : QColor(QLatin1Char('#') + m_last.pageColor);
            oddEvenChanged = true;
        }
        if (m_last.hyphenationZone != int(std::lround(m_flow->hyphenZone * 20)) || m_last.consecutiveHyphenLimit != m_flow->hyphenLimit) {
            m_flow->hyphenZone = m_last.hyphenationZone / 20.0;
            m_flow->hyphenLimit = m_last.consecutiveHyphenLimit;
            oddEvenChanged = true;
        }
        if (m_last.doNotHyphenateCaps == m_flow->hyphenateCaps) {
            m_flow->hyphenateCaps = !m_last.doNotHyphenateCaps;
            oddEvenChanged = true;
        }
        // (And so are the footnotes' settings the person changed, so that an undo brings them back.)
        if (m_last.footnoteSettings != m_footnoteBytes) {
            followFootnoteSettings(m_last.footnoteSettings);
            oddEvenChanged = true;
        }
        if (m_last.endnoteSettings != m_endnoteBytes) {
            followEndnoteSettings(m_last.endnoteSettings);
            oddEvenChanged = true;
        }
        if (m_last.defaultTabStop > 0 && m_last.defaultTabStop != m_wml.defaultTabStop) {
            m_wml.defaultTabStop = m_last.defaultTabStop;
            m_flow->env.defaultTab = m_wml.defaultTabStop / 20.0;
            oddEvenChanged = true;
        }
        if (m_last.gridSpacing != m_gridSeen) {
            m_gridSeen = m_last.gridSpacing;
            gridChanged = true;
        }
        if (m_last.autoHyphenation != m_flow->hyphenate) {
            m_flow->hyphenate = m_last.autoHyphenation;
            oddEvenChanged = true;
        }
    }
    // Each break paragraph's record of its section is a key of bytes; which sections changed is found from the keys, and only those are made again
    // (a document of twenty thousand sections is not unpacked at each Enter).
    QVector<int> keys;
    bool absent = false;
    for (QTextBlock b = story()->begin(); b.isValid(); b = b.next()) {
        const QTextBlockFormat bf = b.blockFormat();
        if (!bf.boolProperty(flow::fp::SectionBreakAfter)) continue;
        if (bf.hasProperty(prop::SectionData)) keys.push_back(bf.intProperty(prop::SectionData));
        else absent = true;
    }
    keys.push_back(storeBytes(packSection(m_last)));
    flow::FlowDocument &f = *m_flow;
    int from = 0;
    bool changed = false;
    if (absent) {
        // (A break with no record of its own takes the section before's: found the long way.)
        std::vector<SectionProps> list;
        for (QTextBlock b = story()->begin(); b.isValid(); b = b.next()) {
            const QTextBlockFormat bf = b.blockFormat();
            if (!bf.boolProperty(flow::fp::SectionBreakAfter)) continue;
            list.push_back(bf.hasProperty(prop::SectionData) ? unpackSection(storedBytes(bf, prop::SectionData)) : (list.empty() ? m_last : list.back()));
        }
        list.push_back(m_last);
        keys.clear();
        for (const SectionProps &p : list) keys.push_back(storeBytes(packSection(p)));
        m_sectionsMade += qint64(list.size());
        changed = keys != m_sectionKeys;
        m_sections = list;
        f.sections.clear();
        for (const SectionProps &p : m_sections) f.sections << flowSectionOf(p, m_wml.evenAndOddHeaders);
        for (flow::Section &fs : f.sections) fitSectionToWeb(fs);
    } else if (keys != m_sectionKeys || f.sections.size() != int(keys.size())) {
        changed = true;
        const int oldCount = int(m_sectionKeys.size()), newCount = int(keys.size());
        int prefix = 0;
        while (prefix < oldCount && prefix < newCount && m_sectionKeys[prefix] == keys[prefix]) ++prefix;
        int suffix = 0;
        while (suffix < oldCount - prefix && suffix < newCount - prefix && m_sectionKeys[oldCount - 1 - suffix] == keys[newCount - 1 - suffix]) ++suffix;
        from = prefix;
        std::vector<SectionProps> made;
        QVector<flow::Section> madeFlow;
        for (int i = prefix; i < newCount - suffix; ++i) {
            SectionProps p = i == newCount - 1 ? m_last : unpackSection(storedBytesOf(keys[i]));
            madeFlow << flowSectionOf(p, m_wml.evenAndOddHeaders);
            fitSectionToWeb(madeFlow.last());
            made.push_back(std::move(p));
            ++m_sectionsMade;
        }
        if (int(m_sections.size()) != oldCount || f.sections.size() != oldCount) {
            // (Out of step with the keys, as when the document is first built: all of them.)
            m_sections.assign(newCount, SectionProps());
            f.sections.resize(newCount);
            for (int i = 0; i < newCount; ++i) {
                m_sections[i] = i == newCount - 1 ? m_last : unpackSection(storedBytesOf(keys[i]));
                f.sections[i] = flowSectionOf(m_sections[i], m_wml.evenAndOddHeaders);
                fitSectionToWeb(f.sections[i]);
            }
            m_sectionsMade += newCount;
            from = 0;
        } else {
            m_sections.erase(m_sections.begin() + prefix, m_sections.begin() + (oldCount - suffix));
            m_sections.insert(m_sections.begin() + prefix, made.begin(), made.end());
            f.sections.remove(prefix, oldCount - suffix - prefix);
            for (int i = 0; i < madeFlow.size(); ++i) f.sections.insert(prefix + i, madeFlow[i]);
        }
    }
    m_sectionKeys = keys;
    if (m_pending.section >= int(m_sections.size())) m_pending = Pending();   // (its section is gone)
    if (oddEvenChanged && !changed) {
        // (Only the setting changed: every page may use another slot.)
        if (m_pager) m_pager->invalidateFrom(0);
        Q_EMIT sectionsChanged();
    }
    if (changed) {
        if (oddEvenChanged) from = 0;
        attachHeaders(from);
        if (m_pager) m_pager->invalidateFrom(from);
        Q_EMIT sectionsChanged();
    }
    if (gridChanged) Q_EMIT gridSpacingChanged();
    m_syncing = false;
}

// A header or footer as the text stands: the paragraphs whose marks a tracked change deleted, with nothing of their own to show, are gone. (Not the last
// paragraph, which has no mark to join the next, nor one in a table.)
void leaveOutDeletedParagraphs(QVector<Block> *blocks, bool keepAsXml)
{
    int last = -1;
    for (int i = 0; i < blocks->size(); ++i)
        if (!(*blocks)[i].isRaw && (*blocks)[i].tag.isEmpty()) last = i;
    QVector<Block> kept;
    int depth = 0;
    for (int i = 0; i < blocks->size(); ++i) {
        const Block &b = (*blocks)[i];
        if (!b.isRaw && b.tag == QLatin1String("tbl")) depth += b.role == Inline::Open ? 1 : b.role == Inline::Close ? -1 : 0;
        if (!b.isRaw && b.tag.isEmpty() && depth == 0 && i != last && isDeletedAway(b.para)) {
            if (keepAsXml) {
                Block xmlBlock;
                xmlBlock.isRaw = true;
                xmlBlock.raw = blockXml(b);
                kept << xmlBlock;
            }
            continue;
        }
        kept << b;
    }
    *blocks = kept;
}

std::shared_ptr<QTextDocument> WriteDoc::headerStory(const QString &relationshipId)
{
    const Relationship rel = mainRelationship(relationshipId);
    if (rel.id.isEmpty() || rel.external) return nullptr;
    const auto found = m_headerParts.constFind(rel.target);
    if (found != m_headerParts.constEnd()) return found.value().story;
    if (m_headerParts.size() >= kMostHeaderParts) return nullptr;
    QVector<Block> blocks;
    auto doc = std::make_shared<QTextDocument>();
    HeaderPart part;
    part.name = rel.target;
    part.footer = rel.type.endsWith(QLatin1String("/footer"));
    part.story = doc;
    part.relationship = rel.id;
    if (readBlocks(partData(rel.target), &blocks, true, &part.rootStart)) {
        leaveOutDeletedParagraphs(&blocks);
        doc->setDocumentMargin(0);
        doc->setDefaultFont(story()->defaultFont());
        doc->setUndoRedoEnabled(false);
        fillStory(doc.get(), blocks, true, rel.target, true);
    } else if (partExists(rel.target)) {
        part.unreadable = true;
    } else {
        part.missing = true;
    }
    HeaderPart &stored = m_headerParts.insert(rel.target, part).value();
    // (A part that holds tracked changes is in the form it is edited in from the first, which is the form that marks them.)
    if (!stored.unreadable && !stored.missing && (xmlHasChanges(partData(rel.target)) || xmlHasTableChanges(partData(rel.target)))) makeEditable(stored, false);
    return doc;
}

void WriteDoc::attachHeaders(int from)
{
    flow::FlowDocument &f = *m_flow;
    if (m_headerRefs.size() > 4096) m_headerRefs.clear();
    for (int i = std::max(0, from); i < f.sections.size() && i < m_sectionKeys.size() && i < int(m_sections.size()); ++i) {
        auto it = m_headerRefs.find(m_sectionKeys[i]);
        if (it == m_headerRefs.end()) it = m_headerRefs.insert(m_sectionKeys[i], headerRefsOf(m_sections[i]));
        const HeaderRefs &refs = it.value();
        flow::Section &s = f.sections[i];
        const flow::Section *before = i > 0 ? &f.sections[i - 1] : nullptr;
        auto pick = [&](const QString &id, const std::shared_ptr<QTextDocument> &inherited) { return id.isEmpty() ? inherited : headerStory(id); };
        s.header.odd = pick(refs.header[0], before ? before->header.odd : nullptr);
        s.header.first = pick(refs.header[1], before ? before->header.first : nullptr);
        s.header.even = pick(refs.header[2], before ? before->header.even : nullptr);
        s.footer.odd = pick(refs.footer[0], before ? before->footer.odd : nullptr);
        s.footer.first = pick(refs.footer[1], before ? before->footer.first : nullptr);
        s.footer.even = pick(refs.footer[2], before ? before->footer.even : nullptr);
        // (The empty header or footer shown to be typed in: in its place, and the sections after it that have none of their own have it.)
        if (m_pending.section == i) {
            const auto part = m_headerParts.constFind(m_pending.part);
            if (part != m_headerParts.constEnd()) (m_pending.footer ? s.footer : s.header).slot(m_pending.slot) = part.value().story;
        }
        // (The numbers of the lines are in the file's "line number" character style.)
        if (s.lineNumbers.countBy > 0) s.lineNumbers.format = styleCharFormat(defaultParagraphStyle(), QStringLiteral("LineNumber"));
        fitSectionToWeb(s);
    }
}

// Web Layout: the section is one column as wide as the window, on a page that is tall (24 inches, so that its end is seldom seen) with small margins, and runs on from the one before.
void WriteDoc::fitSectionToWeb(flow::Section &s) const
{
    if (m_webWidth <= 0 || m_webSuspended) return;
    s.paper = QSizeF(m_webWidth, 1728);
    s.orientation = flow::Section::Orientation::Portrait;
    s.margins = QMarginsF(18, 12, 18, 12);
    s.columns = 1;
    s.columnWidths.clear();
    s.columnSpaces.clear();
    s.columnLine = false;
    s.pageBorders = flow::PageBorders();
    s.lineNumbers = flow::Section::LineNumbers();
    s.header = flow::HeaderFooter();
    s.footer = flow::HeaderFooter();
    s.differentFirstPage = false;
    s.differentOddEven = false;
    s.startParity = flow::Section::Parity::Any;
    s.firstPageNumber.reset();
    s.continuous = true;
}

// The sections made again from their properties, with the view's fit, and the headers set in them again.
void WriteDoc::rebuildSections()
{
    flow::FlowDocument &f = *m_flow;
    f.sections.clear();
    for (const SectionProps &p : m_sections) f.sections << flowSectionOf(p, m_wml.evenAndOddHeaders);
    attachHeaders(0);   // (which fits each section to the view)
    if (m_pager) m_pager->invalidate();   // (every page: their sizes, and what is measured of the tables and notes, are not the same)
    Q_EMIT sectionsChanged();
}

void WriteDoc::setWebLayout(double widthPoints)
{
    widthPoints = std::max(0.0, widthPoints);
    if (std::abs(widthPoints - m_webWidth) < 0.5) return;
    m_webWidth = widthPoints;
    if (!m_webSuspended) rebuildSections();
}

void WriteDoc::suspendWebLayout(bool on)
{
    if (on == m_webSuspended) return;
    m_webSuspended = on;
    if (m_webWidth > 0) rebuildSections();
}

flow::Section WriteDoc::sectionAsFile(int index) const
{
    index = std::clamp(index, 0, int(m_sections.size()) - 1);
    return flowSectionOf(m_sections[index], m_wml.evenAndOddHeaders);
}

void WriteDoc::setSectionProps(int index, const SectionProps &props)
{
    index = std::clamp(index, 0, int(m_sections.size()) - 1);
    if (index == int(m_sections.size()) - 1) {
        QTextCursor c(story()->begin());
        QTextBlockFormat bf = story()->begin().blockFormat();
        setStored(bf, prop::LastSection, packSection(props));
        c.setBlockFormat(bf);
        m_last = props;
        syncSections();
        return;
    }
    int n = 0;
    for (QTextBlock b = story()->begin(); b.isValid(); b = b.next()) {
        if (!b.blockFormat().boolProperty(flow::fp::SectionBreakAfter)) continue;
        if (n++ != index) continue;
        QTextCursor c(b);
        QTextBlockFormat bf = b.blockFormat();
        setStored(bf, prop::SectionData, packSection(props));
        c.setBlockFormat(bf);
        break;
    }
    syncSections();
}

int WriteDoc::changeSections(int from, int to, const std::function<bool(SectionProps &)> &change)
{
    ++m_headerEpoch;
    const int count = int(m_sections.size());
    from = std::clamp(from, 0, count - 1);
    to = std::clamp(to, from, count - 1);
    int changed = 0;
    QTextCursor edit(story());
    edit.beginEditBlock();
    m_syncing = true;   // (the story reports each paragraph that changes: the sections are made again once, at the end)
    int n = 0;
    for (QTextBlock b = story()->begin(); b.isValid() && n <= to; b = b.next()) {
        if (!b.blockFormat().boolProperty(flow::fp::SectionBreakAfter)) continue;
        const int index = n++;
        if (index < from) continue;
        SectionProps props = index < count ? m_sections[size_t(index)] : SectionProps();
        if (!change(props)) continue;
        QTextCursor at(b);
        QTextBlockFormat bf = b.blockFormat();
        setStored(bf, prop::SectionData, packSection(props));
        at.setBlockFormat(bf);
        ++changed;
    }
    if (to == count - 1) {
        SectionProps props = m_last;
        if (change(props)) {
            QTextCursor at(story()->begin());
            QTextBlockFormat bf = story()->begin().blockFormat();
            setStored(bf, prop::LastSection, packSection(props));
            at.setBlockFormat(bf);
            m_last = props;
            ++changed;
        }
    }
    edit.endEditBlock();
    m_syncing = false;
    if (changed) syncSections();
    return changed;
}

int WriteDoc::sectionAt(int position) const
{
    int n = 0;
    for (QTextBlock b = story()->begin(); b.isValid() && b.position() + b.length() <= position; b = b.next())
        if (b.blockFormat().boolProperty(flow::fp::SectionBreakAfter)) ++n;
    return std::min(n, int(m_sections.size()) - 1);
}

bool WriteDoc::insertSectionBreak(const QTextBlock &block, const QString &type)
{
    if (!block.isValid() || block.blockFormat().boolProperty(flow::fp::SectionBreakAfter)) return false;
    const int index = sectionAt(block.position());
    const SectionProps here = sectionProps(index);
    QTextCursor c(block);
    QTextBlockFormat bf = block.blockFormat();
    bf.setProperty(flow::fp::SectionBreakAfter, true);
    setStored(bf, prop::SectionData, packSection(here));
    c.setBlockFormat(bf);
    syncSections();
    // The section after the break keeps the properties the section had, as the file's own record of it; how it begins is the break's.
    SectionProps next = sectionProps(index + 1);
    const QString kind = type == QLatin1String("nextPage") ? QString() : type;
    if (next.type != kind) {
        next.type = kind;
        setSectionProps(index + 1, next);
    }
    return true;
}

// ---- styles

QString WriteDoc::defaultParagraphStyle() const
{
    const QString id = m_wml.styles.defaultId(QStringLiteral("paragraph"));
    return id.isEmpty() ? QStringLiteral("Normal") : id;
}

namespace {
// Where a style that gives no display priority is listed: the headings and the title in their usual places, anything else last.
int priorityWithNone(const QString &id)
{
    if (id == QLatin1String("Title")) return 10;
    if (id.startsWith(QLatin1String("Heading")) && id.size() == 8 && id[7] >= QLatin1Char('1') && id[7] <= QLatin1Char('9')) return 9;
    return 99;
}
} // namespace

QVector<StyleEntry> WriteDoc::styleEntries() const
{
    QVector<StyleEntry> out;
    for (const Style &s : m_wml.styles.styles) {
        if (s.type != QLatin1String("paragraph") && s.type != QLatin1String("character")) continue;
        StyleEntry e;
        e.id = s.id;
        e.name = s.name.isEmpty() ? s.id : s.name;
        // The built-in names are lower case in the file ("heading 1"); the person sees them capitalized.
        if (!e.name.isEmpty() && e.name[0].isLower()) e.name[0] = e.name[0].toUpper();
        e.character = s.type == QLatin1String("character");
        e.priority = s.isDefault && !e.character ? -1 : s.uiPriority.value_or(priorityWithNone(s.id));
        e.quick = s.qFormat && !s.semiHidden;
        out.push_back(e);
    }
    // The styles a person may apply that this document doesn't have yet are offered too: they are added when first used.
    for (const QString &id : builtinStyleIds()) {
        if (m_wml.styles.find(id)) continue;
        const Style s = builtinStyle(id);
        if (s.id.isEmpty() || !s.qFormat || s.type == QLatin1String("table")) continue;
        StyleEntry e;
        e.id = s.id;
        e.name = s.name;
        if (!e.name.isEmpty() && e.name[0].isLower()) e.name[0] = e.name[0].toUpper();
        e.character = s.type == QLatin1String("character");
        e.priority = s.isDefault && !e.character ? -1 : s.uiPriority.value_or(priorityWithNone(s.id));
        e.quick = true;
        out.push_back(e);
    }
    std::stable_sort(out.begin(), out.end(), [](const StyleEntry &a, const StyleEntry &b) { return a.priority < b.priority; });
    return out;
}

bool WriteDoc::ensureTableStyle(const QString &id)
{
    if (id.isEmpty()) return false;
    if (m_wml.styles.find(id)) return true;
    for (const Style &s : std::as_const(m_addedTableStyles))
        if (s.id == id) return true;
    Style s = builtinStyle(id);
    if (s.id.isEmpty() || s.type != QLatin1String("table")) return false;
    if (!s.basedOn.isEmpty()) ensureTableStyle(s.basedOn);
    if (s.isDefault) {
        bool taken = !m_wml.styles.defaultId(QStringLiteral("table")).isEmpty();
        for (const Style &a : std::as_const(m_addedTableStyles)) taken = taken || a.isDefault;
        if (taken) s.isDefault = false;
    }
    m_addedTableStyles.push_back(s);
    m_tableSheet.reset();
    return true;
}

const StyleSheet &WriteDoc::tableSheet() const
{
    if (m_addedTableStyles.isEmpty()) return m_wml.styles;
    if (!m_tableSheet) {
        m_tableSheet = std::make_shared<StyleSheet>(m_wml.styles);
        for (const Style &s : m_addedTableStyles)
            if (!m_wml.styles.find(s.id)) m_tableSheet->add(s);   // (a built-in style that the sheet has changed or kept is the sheet's)
    }
    return *m_tableSheet;
}

bool WriteDoc::ensureStyle(const QString &id)
{
    if (id.isEmpty()) return false;
    if (m_wml.styles.find(id)) return true;
    Style s = builtinStyle(id);
    if (s.id.isEmpty()) s = referenceStyle(id);   // (only what a command asks for: a document that names one without defining it shows it as Normal)
    if (s.id.isEmpty()) return false;
    // (a table style is the default of its kind only where the file has none)
    if (s.type == QLatin1String("table") && s.isDefault && !m_wml.styles.defaultId(QStringLiteral("table")).isEmpty()) s.isDefault = false;
    if (!s.basedOn.isEmpty() && s.basedOn != id) ensureStyle(s.basedOn);
    if (!s.next.isEmpty() && s.next != id) ensureStyle(s.next);
    // (Put as part of the edit being made: its step has the style, so that an Undo takes it away again, and the file is as it was.)
    putStyle(s);
    return true;
}

void WriteDoc::markStyleStep()
{
    const QTextBlock first = story()->begin();
    if (!first.isValid()) return;
    QTextBlockFormat bf = first.blockFormat();
    bf.setProperty(prop::StylesRev, bf.intProperty(prop::StylesRev) + 1);
    QTextCursor(first).setBlockFormat(bf);
}

void WriteDoc::putStyle(const Style &style)
{
    if (style.id.isEmpty()) return;
    StyleChange change;
    change.id = style.id;
    if (const Style *old = m_wml.styles.find(style.id)) change.before = *old;
    change.modifiedBefore = m_wml.styles.modified;
    change.after = style;
    change.after->raw.clear();   // (the step keeps the bytes of what the style was, not of what it is)
    m_wml.styles.add(style);
    m_tableSheet.reset();
    m_scratch.clear();
    ++m_styleRev;
    m_pendingStyleChanges.push_back(change);
}

void WriteDoc::removeStyle(const QString &id)
{
    const Style *old = m_wml.styles.find(id);
    if (!old) return;
    StyleChange change;
    change.id = id;
    change.before = *old;
    change.modifiedBefore = m_wml.styles.modified;
    m_wml.styles.remove(id);
    m_tableSheet.reset();
    m_scratch.clear();
    ++m_styleRev;
    m_pendingStyleChanges.push_back(change);
}

WriteDoc::FontParts WriteDoc::fontParts() const
{
    FontParts p;
    p.docDefaults = m_wml.styles.docDefaults;
    p.defaultRun = m_wml.styles.defaultRun;
    p.numbering = m_wml.numbering;
    p.theme = m_wml.theme;
    for (const KeptPart &k : m_wml.parts)
        if (!m_wml.themeName.isEmpty() && k.name == m_wml.themeName) p.themePart = k.data;
    p.stylesModified = m_wml.styles.modified;
    return p;
}

void WriteDoc::installFontParts(const FontParts &parts)
{
    m_wml.styles.docDefaults = parts.docDefaults;
    m_wml.styles.defaultRun = parts.defaultRun;
    m_wml.numbering = parts.numbering;
    m_wml.numbering.changed();
    m_wml.theme = parts.theme;
    if (!parts.themePart.isEmpty())
        for (KeptPart &k : m_wml.parts)
            if (k.name == m_wml.themeName) k.data = parts.themePart;
    if (m_wml.hasTheme) {
        // (the fonts the layout takes from the theme)
        if (!m_wml.theme.majorLatin.isEmpty()) m_flow->env.fonts.heading = m_wml.theme.majorLatin;
        if (!m_wml.theme.minorLatin.isEmpty()) m_flow->env.fonts.body = m_wml.theme.minorLatin;
    }
}

void WriteDoc::putFontParts(const FontParts &parts)
{
    StyleChange change;
    change.partsBefore = std::make_shared<FontParts>(fontParts());
    change.partsAfter = std::make_shared<FontParts>(parts);
    change.modifiedBefore = m_wml.styles.modified;
    installFontParts(parts);
    m_wml.styles.modified = true;
    m_wml.styles.changed();
    m_tableSheet.reset();
    m_scratch.clear();
    ++m_styleRev;
    m_pendingStyleChanges.push_back(change);
}

void WriteDoc::swapStyleSheet(StyleSheet &other)
{
    std::swap(m_wml.styles, other);
    std::swap(m_scratch, m_scratchHeld);   // (what was worked out for each sheet stays with it, so a built-in style is looked at once for each)
}

// Puts the style sheet as it was before the step (undo) or after it (redo).
void WriteDoc::applyStyleChanges(quint64 serial, bool undo)
{
    const auto found = m_styleSteps.constFind(serial);
    if (found == m_styleSteps.constEnd()) return;
    applyChanges(found.value(), undo);
}

void WriteDoc::applyChanges(const QVector<StyleChange> &changes, bool undo)
{
    for (int i = 0; i < changes.size(); ++i) {
        const StyleChange &change = changes[undo ? changes.size() - 1 - i : i];
        if (change.partsBefore) {
            installFontParts(undo ? *change.partsBefore : *change.partsAfter);
            m_wml.styles.modified = undo ? change.modifiedBefore : change.modifiedAfter;
            continue;
        }
        const std::optional<Style> &want = undo ? change.before : change.after;
        if (want) m_wml.styles.add(*want);
        else m_wml.styles.remove(change.id);
        m_wml.styles.modified = undo ? change.modifiedBefore : change.modifiedAfter;
    }
    m_wml.styles.changed();
    m_tableSheet.reset();
    m_scratch.clear();
    ++m_styleRev;
}

bool WriteDoc::settleStyleEdit()
{
    // (With a history the change waits for the step of the edit it is part of, which may not be done yet: an edit inside another is a step when the outer one ends.)
    if (m_pendingStyleChanges.isEmpty() || story()->isUndoRedoEnabled()) return true;
    const QVector<StyleChange> left = m_pendingStyleChanges;
    m_pendingStyleChanges.clear();
    applyChanges(left, true);
    return false;
}

const QSet<QString> &WriteDoc::stylesInUse() const
{
    const QTextDocument *text = story();
    if (m_inUseStory == text && m_inUseRevision == text->revision()) return m_inUse;
    m_inUseStory = text;
    m_inUseRevision = text->revision();
    ++m_inUseScans;
    m_inUse.clear();
    const QString normal = defaultParagraphStyle();
    m_inUse.insert(normal);
    for (QTextBlock b = text->begin(); b.isValid(); b = b.next()) {
        const QTextBlockFormat bf = b.blockFormat();
        const QString own = bf.hasProperty(prop::EndnoteBlock) ? bf.stringProperty(prop::EndnoteStyle) : bf.stringProperty(tp::StyleName);
        if (!own.isEmpty()) m_inUse.insert(own);
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QString character = it.fragment().charFormat().stringProperty(tp::CharStyle);
            if (!character.isEmpty()) m_inUse.insert(character);
        }
    }
    return m_inUse;
}

const StyleSheet &WriteDoc::sheetFor(const QString &id) const
{
    if (id.isEmpty() || m_wml.styles.find(id) || builtinStyle(id).id.isEmpty()) return m_wml.styles;
    auto it = m_scratch.constFind(id);
    if (it != m_scratch.constEnd()) return **it;
    ++m_sheetCopies;
    auto sheet = std::make_shared<StyleSheet>(m_wml.styles);
    std::function<void(const QString &)> add = [&](const QString &sid) {
        if (sid.isEmpty() || sheet->find(sid)) return;
        const Style b = builtinStyle(sid);
        if (b.id.isEmpty()) return;
        add(b.basedOn);
        sheet->add(b);
    };
    add(id);
    m_scratch.insert(id, sheet);
    return *sheet;
}

ParaProps WriteDoc::levelParagraph(int numId, int level) const
{
    if (numId <= 0) return ParaProps();
    const Level *l = m_wml.numbering.levelOf(numId, level);
    return l ? l->pPr : ParaProps();
}

int WriteDoc::deepestLevel(int numId) const
{
    for (int i = 8; i >= 0; --i)
        if (m_wml.numbering.levelOf(numId, i)) return i;
    return -1;
}

ParaProps WriteDoc::baselineParagraph(const QString &paragraphStyle, int numId, int level, bool direct, QHash<QString, ParaProps> *cache, const TableLayer *table) const
{
    const QString style = paragraphStyle.isEmpty() ? defaultParagraphStyle() : paragraphStyle;
    QString key;
    if (cache && numId > 0) {
        key = style + QLatin1Char('\n') + QString::number(numId) + QLatin1Char('\n') + QString::number(level) + (direct ? QLatin1String("\nd") : QLatin1String()) + (table ? QLatin1Char('\n') + table->key : QString());
        const auto it = cache->constFind(key);
        if (it != cache->constEnd()) return it.value();
    }
    ParaProps p = m_wml.styles.paragraph(style, table);
    if (numId > 0) {
        // A paragraph numbered by its style keeps the style's own indents over the list's; one numbered by itself gets the list's.
        if (!direct && p.numId.value_or(0) == numId) p = m_wml.styles.paragraphWithNumbering(style, levelParagraph(numId, level), table);
        else p.overlay(levelParagraph(numId, level));
    }
    p.style = style;
    if (!key.isEmpty()) cache->insert(key, p);
    return p;
}

QTextBlockFormat WriteDoc::styleBlockFormat(const QString &paragraphStyle, const TableLayer *layer)
{
    const QString style = paragraphStyle.isEmpty() ? defaultParagraphStyle() : paragraphStyle;
    const StyleSheet &sheet = sheetFor(style);
    ParaProps p = sheet.paragraph(style, layer);
    const int numId = p.numId.value_or(0), level = p.ilvl.value_or(0);
    if (numId > 0) p = sheet.paragraphWithNumbering(style, levelParagraph(numId, level), layer);
    p.style = style;
    // (A style whose paragraphs are in a list: the list itself is made when the style is applied.)
    return paragraphFormatOf(p);
}

// A paragraph's format as its properties say. A file that turns the web page's way of spacing off (doNotUseHTMLParagraphAutoSpacing) has a fixed 5 points, 100 twentieths, where a
// paragraph asks for automatic spacing, as such a program writes it (the paragraph still asks, so that it is written back as it was).
QTextBlockFormat WriteDoc::paragraphFormatOf(const ParaProps &p) const
{
    QTextBlockFormat bf = blockFormatOf(p);
    if (m_flow->env.wordSpaceSums) {
        if (p.beforeAuto.value_or(false)) bf.setTopMargin(5);
        if (p.afterAuto.value_or(false)) bf.setBottomMargin(5);
    }
    return bf;
}

QTextCharFormat WriteDoc::styleCharFormat(const QString &paragraphStyle, const QString &characterStyle, const TableLayer *layer)
{
    const QString style = paragraphStyle.isEmpty() ? defaultParagraphStyle() : paragraphStyle;
    const StyleSheet &sheet = sheetFor(style);
    QTextCharFormat f = charFormatOf((characterStyle.isEmpty() ? sheet : sheetFor(characterStyle)).run(style, characterStyle, layer), theme());
    if (const QString language = styleLanguage(style, characterStyle); !language.isEmpty() && language != proofingLanguage()) f.setProperty(tp::Language, language);
    return f;
}

QString WriteDoc::proofingLanguage() const { return languageOf(m_wml.styles.defaultRun.extra); }

QString WriteDoc::styleLanguage(const QString &paragraphStyle, const QString &characterStyle) const
{
    for (const QString &first : {characterStyle, paragraphStyle.isEmpty() ? defaultParagraphStyle() : paragraphStyle}) {
        const StyleSheet &sheet = first.isEmpty() ? m_wml.styles : sheetFor(first);
        QStringList seen;
        for (QString at = first; !at.isEmpty() && !seen.contains(at) && seen.size() < 32; ) {
            seen << at;
            const Style *s = sheet.find(at);
            if (!s) break;
            if (const QString language = languageOf(s->rPr.extra); !language.isEmpty()) return language;
            at = s->basedOn;
        }
    }
    return QString();
}

// ---- lists

int WriteDoc::newListInstance(bool numbered)
{
    Numbering &n = m_wml.numbering;
    // The definition that is plain bullets or numbers already, if the file has one.
    int abstractId = -1;
    for (const AbstractNum &a : n.abstracts) {
        const Level &l = a.levels[0];
        if (!l.present || l.legal || l.pPr.indLeft != 720 || l.pPr.indFirst != -360) continue;
        const bool isNumber = l.numFmt != QLatin1String("bullet");
        if (isNumber == numbered && l.text.count(QLatin1Char('%')) <= (numbered ? 1 : 0) && a.levels[1].present) {
            abstractId = a.id;
            break;
        }
    }
    if (!numbered && abstractId >= 0)
        for (const Num &num : n.nums)
            if (num.abstractId == abstractId && num.startOverrides.isEmpty()) return num.id;
    if (abstractId < 0) {
        AbstractNum a = plainListDefinition(numbered);
        a.id = n.nextAbstractId();
        abstractId = a.id;
        n.abstracts.push_back(a);
    }
    Num num;
    num.id = n.nextNumId();
    num.abstractId = abstractId;
    if (numbered) num.startOverrides.insert(0, 1);
    n.nums.push_back(num);
    n.modified = true;
    n.changed();
    ensureNumberingPart();
    return num.id;
}

void WriteDoc::ensureNumberingPart()
{
    if (!m_wml.numberingName.isEmpty()) return;
    m_wml.numberingName = QStringLiteral("/word/numbering.xml");
    int id = 1;
    for (bool taken = true; taken;) {
        taken = false;
        for (const Relationship &r : m_wml.mainRelationships) taken = taken || r.id == QStringLiteral("rId%1").arg(id);
        if (taken) ++id;
    }
    m_wml.mainRelationships.push_back(Relationship{QStringLiteral("rId%1").arg(id), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering"),
                                                   m_wml.numberingName, false});
}

int WriteDoc::addNumberingId(int abstractId, int level, std::optional<int> start)
{
    Numbering &n = m_wml.numbering;
    Num num;
    num.id = n.nextNumId();
    num.abstractId = abstractId;
    if (start) num.startOverrides.insert(std::clamp(level, 0, 8), *start);
    n.nums.push_back(num);
    n.modified = true;
    n.changed();
    ensureNumberingPart();
    return num.id;
}

QVector<WriteDoc::ListStyleEntry> WriteDoc::listStyleEntries() const
{
    // The numbering styles of the style sheet (the first of an id), each of which is a list style when a definition among the file's first kMostListStyles carries its link: the same ones the numbering
    // follows, in the order of its part.
    QHash<QString, const Style *> styles;
    for (const Style &s : m_wml.styles.styles)
        if (s.type == QLatin1String("numbering") && !styles.contains(s.id)) styles.insert(s.id, &s);
    QVector<ListStyleEntry> out;
    for (int at : m_wml.numbering.styleCarriers()) {
        const AbstractNum &a = m_wml.numbering.abstracts[at];
        const auto found = styles.constFind(a.styleLink);
        if (found == styles.constEnd()) continue;
        const Style &s = *found.value();
        out.push_back(ListStyleEntry{s.id, s.name.isEmpty() ? s.id : s.name, a.id});
    }
    return out;
}

QString WriteDoc::saveListStyle(const QString &name, const AbstractNum &def)
{
    if (m_wml.numbering.styleCarriers().size() >= kMostListStyles) return {};
    QString base;
    for (const QChar ch : name)
        if (ch.isLetterOrNumber() && ch.unicode() < 128) base += ch;
    if (base.isEmpty()) base = QStringLiteral("ListStyle");
    QString id = base;
    // (An id no style has and no definition names: a definition may still carry a link whose style is gone, or name one it never had.)
    QSet<QString> named;
    for (const AbstractNum &a : m_wml.numbering.abstracts) {
        if (!a.styleLink.isEmpty()) named.insert(a.styleLink);
        if (!a.numStyleLink.isEmpty()) named.insert(a.numStyleLink);
    }
    for (int k = 2; m_wml.styles.find(id) || named.contains(id); ++k) id = base + QString::number(k);
    FontParts parts = fontParts();
    Numbering &n = parts.numbering;
    AbstractNum a = def;
    a.id = n.nextAbstractId();
    a.raw.clear();
    a.head.clear();
    a.tail.clear();
    a.styleLink = id;
    a.numStyleLink.clear();
    n.abstracts.push_back(a);
    Num num;
    num.id = n.nextNumId();
    num.abstractId = a.id;
    n.nums.push_back(num);
    n.modified = true;
    n.changed();
    ensureNumberingPart();
    putFontParts(parts);
    Style s;
    s.id = id;
    s.name = name;
    s.type = QStringLiteral("numbering");
    s.customStyle = true;
    s.uiPriority = 99;
    s.pPr.numId = num.id;
    putStyle(s);
    return id;
}

int WriteDoc::numberingIdForListStyle(const QString &styleId, bool fresh)
{
    int styleAbstract = -1;
    for (const ListStyleEntry &e : listStyleEntries())
        if (e.id == styleId) styleAbstract = e.abstractId;
    if (styleAbstract < 0) return 0;
    const Numbering &have = m_wml.numbering;
    int users = -1;
    for (const AbstractNum &a : have.abstracts)
        if (a.numStyleLink == styleId) {
            users = a.id;
            break;
        }
    if (!fresh && users >= 0)
        for (const Num &num : have.nums)
            if (num.abstractId == users && num.startOverrides.isEmpty() && num.levelOverrides.isEmpty()) return num.id;
    // What is added goes in as part of the edit being made (as a style does), so that Undo and Redo keep the numbering the text names.
    FontParts parts = fontParts();
    Numbering &n = parts.numbering;
    if (users < 0) {
        AbstractNum a;
        a.id = n.nextAbstractId();
        a.multiLevelType = QStringLiteral("multilevel");
        a.numStyleLink = styleId;
        users = a.id;
        n.abstracts.push_back(a);
    }
    Num num;
    num.id = n.nextNumId();
    num.abstractId = users;
    n.nums.push_back(num);
    n.modified = true;
    n.changed();
    if (fresh)
        if (const Level *first = n.levelOf(num.id, 0)) n.nums.last().startOverrides.insert(0, first->start);
    n.changed();
    ensureNumberingPart();
    putFontParts(parts);
    return num.id;
}

bool WriteDoc::setListStyleDefinition(const QString &styleId, const AbstractNum &def)
{
    FontParts parts = fontParts();
    for (AbstractNum &a : parts.numbering.abstracts) {
        if (a.styleLink != styleId) continue;
        for (int i = 0; i < 9; ++i) a.levels[i] = def.levels[i];
        a.raw.clear();
        parts.numbering.modified = true;
        parts.numbering.changed();
        putFontParts(parts);
        return true;
    }
    return false;
}

bool WriteDoc::dropListStyle(const QString &styleId)
{
    FontParts parts = fontParts();
    Numbering &n = parts.numbering;
    int at = -1;
    for (int i = 0; i < n.abstracts.size() && at < 0; ++i)
        if (n.abstracts[i].styleLink == styleId) at = i;
    if (at < 0) return false;
    const int styleAbstract = n.abstracts[at].id;
    // The ids that name the style go to the definition itself, so that every paragraph keeps its levels and its count.
    for (Num &m : n.nums) {
        const AbstractNum *eff = n.abstractOf(m.id);
        if (eff && eff->id == styleAbstract && m.abstractId != styleAbstract) {
            m.abstractId = styleAbstract;
            m.raw.clear();
        }
    }
    for (int i = n.abstracts.size() - 1; i >= 0; --i)
        if (n.abstracts[i].numStyleLink == styleId && i != at) {
            n.abstracts.remove(i);
            if (i < at) --at;
        }
    AbstractNum &a = n.abstracts[at];
    static const QRegularExpression link(QStringLiteral("<w:styleLink\\b[^>]*/>"));
    a.head = QString::fromUtf8(a.head).remove(link).toUtf8();
    a.styleLink.clear();
    a.raw.clear();
    n.modified = true;
    n.changed();
    putFontParts(parts);
    removeStyle(styleId);
    return true;
}

QByteArray WriteDoc::pictureBulletBytes(int id) const
{
    const QString prefix = QString::fromUtf8(m_wml.numbering.prefix);
    const QRegularExpression bullet(QStringLiteral("<w:numPicBullet\\s[^>]*w:numPicBulletId=\"%1\"[^>]*>(.*?)</w:numPicBullet>").arg(id), QRegularExpression::DotMatchesEverythingOption);
    const auto found = bullet.match(prefix);
    if (!found.hasMatch()) return {};
    static const QRegularExpression link(QStringLiteral("(?:r:id|r:embed)=\"([^\"]+)\""));
    const auto rel = link.match(found.captured(1));
    if (!rel.hasMatch()) return {};
    for (const Relationship &r : m_wml.partRelationships.value(m_wml.numberingName))
        if (r.id == rel.captured(1) && !r.external) return partData(r.target);
    return {};
}

int WriteDoc::addPictureBullet(const QByteArray &image)
{
    QImage picture = jp::decodePictureWithinLimits(image);
    if (picture.isNull()) return -1;
    if (picture.width() > 64 || picture.height() > 64) picture = picture.scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    picture.save(&buffer, "PNG");
    Numbering &n = m_wml.numbering;
    int id = 0;
    static const QRegularExpression ids(QStringLiteral("w:numPicBulletId=\"(\\d+)\""));
    for (auto it = ids.globalMatch(QString::fromUtf8(n.prefix)); it.hasNext();) id = std::max(id, it.next().captured(1).toInt() + 1);
    ensureNumberingPart();
    QVector<Relationship> &links = m_wml.partRelationships[m_wml.numberingName];
    Relationship r;
    r.id = nextRelationshipId(links);
    r.type = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/image");
    QString name;
    for (int k = id;; ++k) {
        name = QStringLiteral("/word/media/bullet%1.png").arg(k);
        if (partData(name).isEmpty()) break;
    }
    r.target = name;
    links.push_back(r);
    KeptPart part;
    part.name = name;
    part.contentType = QStringLiteral("image/png");
    part.data = png;
    m_wml.parts.push_back(part);
    n.prefix += "<w:numPicBullet w:numPicBulletId=\"" + QByteArray::number(id) + "\"><w:pict><v:shape id=\"_x0000_i" + QByteArray::number(1025 + id) +
                "\" type=\"#_x0000_t75\" style=\"width:9pt;height:9pt\"><v:imagedata r:id=\"" + r.id.toUtf8() + "\" o:title=\"\"/></v:shape></w:pict></w:numPicBullet>";
    n.modified = true;
    return id;
}

int WriteDoc::listFor(const AbstractNum &def, bool fresh, int level, std::optional<int> start, int inherit)
{
    Numbering &n = m_wml.numbering;
    const QString signature = definitionSignature(def);
    int abstractId = -1;
    for (const AbstractNum &a : n.abstracts)
        if (a.numStyleLink.isEmpty() && definitionSignature(a) == signature) {
            abstractId = a.id;
            break;
        }
    if (abstractId < 0) {
        AbstractNum a = def;
        a.id = n.nextAbstractId();
        a.raw.clear();
        a.head.clear();
        a.tail.clear();
        a.styleLink.clear();
        abstractId = a.id;
        n.abstracts.push_back(a);
        n.modified = true;
        n.changed();
    }
    if (!fresh)
        for (const Num &num : n.nums)
            if (num.abstractId == abstractId && num.startOverrides.isEmpty() && num.levelOverrides.isEmpty()) return num.id;
    const int made = addNumberingId(abstractId, level, start);
    if (inherit > 0)
        if (const Num *from = n.num(inherit))
            for (auto it = from->startOverrides.cbegin(); it != from->startOverrides.cend(); ++it)
                if (it.key() != level) n.nums.last().startOverrides.insert(it.key(), it.value());
    return made;
}

int WriteDoc::listLike(int oldId, const AbstractNum &def)
{
    const size_t abstractsBefore = size_t(m_wml.numbering.abstracts.size());
    const int made = listFor(def, true, 0, std::nullopt, oldId);
    Numbering &n = m_wml.numbering;
    m_lookNums.insert(made);
    if (size_t(n.abstracts.size()) > abstractsBefore) m_lookAbstracts.insert(n.abstracts.last().id);
    if (const Num *from = n.num(oldId))
        if (from->startOverrides.contains(0)) n.nums.last().startOverrides.insert(0, from->startOverrides.value(0));
    return made;
}

namespace { int s_levelsScannedForOutline = 0; }
int levelsScannedForOutlineForTest() { return s_levelsScannedForOutline; }

// Whether a level's run properties ask for the outline effect (w:outline, on unless it says off), which draws its bullets hollow. A level is looked at once: a file can keep any
// number of properties of its own in it, and every item of the list asks.
bool WriteDoc::levelIsOutlined(const Level &level, int key) const
{
    if (const auto found = m_levelOutlines.constFind(key); found != m_levelOutlines.constEnd()) return found.value();
    ++s_levelsScannedForOutline;
    static const QRegularExpression outline(QStringLiteral("^<[^\\s:>/]+:outline[\\s/>]"));
    static const QRegularExpression off(QStringLiteral("[\\s:]val\\s*=\\s*\"(0|false|off)\""));
    bool outlined = false;
    for (const RawChild &ch : level.rPr.extra) {
        const QString xml = QString::fromUtf8(ch.xml.left(120));
        if (outline.match(xml).hasMatch()) outlined = !off.match(xml).hasMatch();
    }
    m_levelOutlines.insert(key, outlined);
    return outlined;
}

QTextListFormat WriteDoc::listFormat(int numId, int level, int start) const
{
    QTextListFormat lf;
    level = std::clamp(level, 0, 8);
    lf.setIndent(level + 1);
    lf.setProperty(tp::ListKey, numId);   // (an item of a list is told from another list's by it, whether or not its level is in the definition)
    const Level *found = m_wml.numbering.levelOf(numId, level);
    if (!found) {
        lf.setStyle(QTextListFormat::ListDisc);
        return lf;
    }
    const Level &l = *found;
    // (A level's look is cached by the definition and level; one that an id writes out itself, by the id.)
    const Num *numbered = m_wml.numbering.num(numId);
    const int outlineKey = numbered && numbered->levelOverrides.contains(level) ? (1 << 28) + numId * 16 + level : m_wml.numbering.definitionOf(numId) * 16 + level;
    if (levelIsOutlined(l, outlineKey)) lf.setProperty(tp::BulletOutline, true);   // (the numbers of a level are drawn hollow as well as its bullets)
    if (l.legacy) lf.setProperty(tp::LegacyNumber, true);
    if (l.picBullet)
        if (const QByteArray picture = pictureBulletBytes(*l.picBullet); !picture.isEmpty()) lf.setProperty(tp::BulletPicture, picture);
    if (l.suff == QLatin1String("space")) lf.setProperty(tp::NumberSuffixKind, 1);
    else if (l.suff == QLatin1String("nothing")) lf.setProperty(tp::NumberSuffixKind, 2);
    // What the level says of its marker's run (the rest is the paragraph mark's): bold and italic, and a color.
    if (l.rPr.underline && l.rPr.underline->val != QLatin1String("none")) lf.setProperty(tp::BulletUnderline, true);
    if (l.rPr.bold || l.rPr.italic || l.rPr.color) {
        const QTextCharFormat run = charFormatOf(l.rPr, theme());
        if (l.rPr.bold) lf.setProperty(tp::BulletBold, run.fontWeight() >= QFont::Bold);
        if (l.rPr.italic) lf.setProperty(tp::BulletItalic, run.fontItalic());
        if (l.rPr.color && l.rPr.color->val == QLatin1String("auto")) lf.setProperty(tp::BulletColor, QStringLiteral("auto"));   // (the engine's word for it)
        else if (l.rPr.color && run.hasProperty(tp::ColorRefP)) lf.setProperty(tp::BulletColor, run.stringProperty(tp::ColorRefP));
    }
    const int first = start >= 0 ? start : m_wml.numbering.startOf(numId, level);
    if (l.numFmt == QLatin1String("bullet") || l.numFmt == QLatin1String("none")) {
        lf.setStyle(QTextListFormat::ListDisc);
        QString text = l.numFmt == QLatin1String("none") ? QStringLiteral(" ") : l.text;
        QString font = l.rPr.fonts ? (!l.rPr.fonts->ascii.isEmpty() ? l.rPr.fonts->ascii : l.rPr.fonts->hAnsi) : QString();
        if (text.size() == 1 && text[0].unicode() >= 0xF000 && text[0].unicode() <= 0xF0FF) text = QString(QChar(text[0].unicode() - 0xF000));
        else if (text.size() == 1 && text[0].unicode() < 0x80 && !font.isEmpty() && font.compare(QLatin1String("Courier New"), Qt::CaseInsensitive) != 0 && !font.contains(QLatin1String("ymbol")) && !font.contains(QLatin1String("ingdings")))
            font.clear();
        if (!text.isEmpty()) lf.setProperty(tp::BulletChar, text);
        if (!font.isEmpty()) lf.setProperty(tp::BulletFont, font);
        if (l.rPr.size) lf.setProperty(tp::BulletSize, *l.rPr.size / 2.0);
        return lf;
    }
    QTextListFormat::Style style = QTextListFormat::ListDecimal;
    if (l.numFmt == QLatin1String("lowerLetter")) style = QTextListFormat::ListLowerAlpha;
    else if (l.numFmt == QLatin1String("upperLetter")) style = QTextListFormat::ListUpperAlpha;
    else if (l.numFmt == QLatin1String("lowerRoman")) style = QTextListFormat::ListLowerRoman;
    else if (l.numFmt == QLatin1String("upperRoman")) style = QTextListFormat::ListUpperRoman;
    lf.setStyle(style);
    if (l.rPr.size) lf.setProperty(tp::BulletSize, *l.rPr.size / 2.0);
    if (l.rPr.fonts) {
        const QString family = !l.rPr.fonts->ascii.isEmpty() ? l.rPr.fonts->ascii : l.rPr.fonts->hAnsi;
        if (!family.isEmpty()) lf.setProperty(tp::BulletFont, family);
    }
    // The text around the number: "%1." is the number and a period.
    const QString own = QStringLiteral("%%1").arg(level + 1);
    const int at = l.text.indexOf(own);
    if (at >= 0) {
        lf.setNumberPrefix(l.text.left(at));
        lf.setNumberSuffix(l.text.mid(at + own.size()));
    } else {
        lf.setNumberSuffix(QStringLiteral("."));
    }
    lf.setStart(std::max(1, first));
    return lf;
}

void WriteDoc::renumberLists(QTextDocument *story)
{
    const Numbering &numbering = m_wml.numbering;
    if (!story || numbering.nums.isEmpty()) return;
    // A level's counter with the restarts it has seen: an item of a shallower level restarts every deeper counter of its definition, which is one more count of restarts of that
    // level (so no counter is visited to restart it).
    struct Counter {
        int number = -1;
        quint32 restarts = 0;
    };
    struct Count {
        quint32 restarts[9] = {};
        Counter shared[9];                          // the definition's own count, which the numbering ids that restart no level go on with
        QHash<int, std::array<Counter, 9>> own;     // the counts of the ids that restart a level, for that level
    };
    QHash<int, Count> counts, endCounts;               // (the endnotes the pages set after the text count on their own)
    QHash<QTextList *, int> before;                 // the items of each Qt list seen so far (Qt's own count of the next)
    struct Change {
        int position;
        QString marker;
    };
    QVector<Change> changes;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        QTextList *list = b.textList();
        if (!list) continue;
        const int qtIndex = before[list]++;
        const QTextBlockFormat bf = b.blockFormat();
        if (!bf.hasProperty(prop::NumId)) continue;
        if (StoryLayout::joinsNext(b)) continue;   // (a paragraph whose mark is hidden is one with the next, which is the item: the two count once)
        const int numId = bf.intProperty(prop::NumId), level = std::clamp(bf.intProperty(prop::NumLevel), 0, 8);
        const Level *l = numbering.levelOf(numId, level);
        if (!l) continue;
        Count &count = (bf.hasProperty(prop::EndnoteBlock) ? endCounts : counts)[numbering.definitionOf(numId)];
        for (int i = level + 1; i < 9; ++i) ++count.restarts[i];
        auto counterOf = [&](int k) -> Counter & {
            Counter &c = numbering.restartsLevel(numId, k) ? count.own[numId][k] : count.shared[k];
            if (c.restarts != count.restarts[k]) {
                c.number = -1;
                c.restarts = count.restarts[k];
            }
            return c;
        };
        int n = 0;
        {
            Counter &c = counterOf(level);
            c.number = c.number < 0 ? numbering.startOf(numId, level) : c.number + 1;
            n = c.number;
        }
        if (l->numFmt == QLatin1String("bullet") || l->numFmt == QLatin1String("none")) continue;
        // A level above the item's that no item of the list has been at has begun its count with this item: it stands at its start, and the next item at that level is one more
        // (a list that goes from 2.4 to 2.4.1.1 has its next item at the third level numbered 2.4.2).
        for (int k = 0; k < level; ++k) {
            Counter &above = counterOf(k);
            if (above.number < 0) above.number = numbering.startOf(numId, k);
        }
        // Qt can count a level with the one number of its own in the marker, in a style it has, and that is the number it would count.
        const bool qtFormat = l->numFmt == QLatin1String("decimal") || l->numFmt == QLatin1String("lowerLetter") || l->numFmt == QLatin1String("upperLetter") || l->numFmt == QLatin1String("lowerRoman") ||
                              l->numFmt == QLatin1String("upperRoman");
        const bool simple = qtFormat && !l->legal && l->text.count(QLatin1Char('%')) <= 1 && l->text.contains(QStringLiteral("%%1").arg(level + 1));
        QString want;
        if (!simple || list->format().start() + qtIndex != n) {
            want = l->text;
            for (int k = 8; k >= 0; --k) {
                const QString token = QStringLiteral("%%1").arg(k + 1);
                if (!want.contains(token)) continue;
                const Level *lk = numbering.levelOf(numId, k);
                const int number = counterOf(k).number;
                want.replace(token, listNumberText(l->legal || !lk ? QStringLiteral("decimal") : lk->numFmt, number < 0 ? (lk ? numbering.startOf(numId, k) : 1) : number));
            }
        }
        // (A level whose text names no number shows no number: its marker is a space, as a level that is numbered with nothing is.)
        if (!simple && want.isEmpty()) want = QStringLiteral(" ");
        if (bf.stringProperty(tp::BulletChar) != want) changes.push_back({b.position(), want});
    }
    if (changes.isEmpty()) return;
    QTextCursor edit(story);
    edit.joinPreviousEditBlock();
    for (const Change &change : std::as_const(changes)) {
        edit.setPosition(change.position);
        QTextBlockFormat f = edit.blockFormat();
        if (change.marker.isEmpty()) f.clearProperty(tp::BulletChar);
        else f.setProperty(tp::BulletChar, change.marker);
        edit.setBlockFormat(f);
    }
    edit.endEditBlock();
}

} // namespace jp::write
