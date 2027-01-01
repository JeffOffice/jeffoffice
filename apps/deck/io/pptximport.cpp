#include "io/pptximport.h"
#include <QCryptographicHash>
#include "core/items.h"
#include "office/macroparts.h"
#include "core/notesmaster.h"
#include "core/printheaderfooter.h"

#include "core/appinfo.h"
#include "core/comments.h"
#include "core/deck.h"
#include "core/embeddedfonts.h"
#include "core/sections.h"
#include "core/animation.h"
#include "core/media.h"
#include "office/diagram.h"
#include "render/diagramdrawing.h"
#include "io/pptxfonts.h"
#include "io/pptxshow.h"
#include "io/pptxview.h"
#include "io/pptxreview.h"
#include "io/pptxtablestyles.h"
#include "io/pptxtransition.h"
#include "io/presentationfile.h"
#include "office/chart.h"
#include "core/chartimport.h"
#include "core/chartobject.h"
#include "office/drawingml.h"
#include "office/drawingml_table.h"
#include "office/package.h"
#include "ole/embedobj.h"
#include "office/packageprops.h"
#include "office/theme.h"
#include "office/xml.h"
#include "render/renderer.h"
#include "text/textengine.h"

#include <QCoreApplication>
#include <QDomDocument>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocument>
#include <QTextStream>
#include <QTimeZone>
#include <climits>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace jp::deck {

namespace {
PptxLimits g_pptxLimits;
}

PptxLimits pptxLimits() { return g_pptxLimits; }
void setPptxLimits(const PptxLimits &limits) { g_pptxLimits = limits; }
void resetPptxLimits() { g_pptxLimits = PptxLimits(); }


using office::DiagramLinks;
using office::diagramDrawingLinkId;
using office::diagramFrameLinks;
using office::isDiagramFrame;
using office::kDiagramDrawingNs;
using office::withDiagramDrawingLinkId;

namespace {

const QLatin1String kMc("http://schemas.openxmlformats.org/markup-compatibility/2006");
// The threading extension of the older comments, the newer comments, and the extension that marks a comment done.
const QLatin1String kP15("http://schemas.microsoft.com/office/powerpoint/2012/main");
const QLatin1String kP188("http://schemas.microsoft.com/office/powerpoint/2018/8/main");
const QLatin1String kJoComments("http://jeffoffice.com/ns/deck/comments");
// The extension that lists the sections, and the namespace its elements are in.
const QLatin1String kSectionExt("{521415D9-36F7-43E2-AB2F-B90AF26B5E84}");
const QLatin1String kSectionNs("http://schemas.microsoft.com/office/powerpoint/2010/main");

// What a file may hold: more is left unread, with a note. The sample decks have at most 43 slides, 24 layouts, and 2 slide masters (a presentation
// converted from another format, 11), so these are 232, 41, and 18 times as many.
constexpr int kMaxSlides = 10000, kMaxLayouts = 1000, kMaxMasters = 200;
// A theme part is a few kilobytes: the largest in the sample decks is 8,723 bytes, and this is 30 times that.
constexpr qint64 kMaxThemeBytes = 256 << 10;
// What the whole file may keep, however it spreads that over slides, layouts, and masters, or lists the same part again: every read of it draws from one
// DrawingBudget. The sample decks' largest hold 507 objects, 397 text boxes and shapes with text, 156 table cells, 790 paragraphs, 666 runs, and 18,542
// letters, so these are 394, 76, 320, 380, 750, and 1,080 times as many. A file that uses up any one of them (measured with files that do, the time of
// reading their XML included) takes at most 10 seconds and 0.6 GB, and one that uses up several at once 14 seconds and 1.3 GB.
// What one page (a slide, a layout, or a master) may keep of it, so that each can be drawn in a moment (the objects and the cells of a page are in
// pptxLimits(): 20,000 and 10,002 (a table of 10,000 cells and what it costs), as many as the old format's reader and the other open format's reader give one slide, so that a save of what they
// read is read again whole): the sample decks' fullest slides hold 49 objects, 49 shapes with text, and 2,056 letters, so these are 408, 20, and 49 times as many (the cells, paragraphs, and runs as many
// again as the file's, in proportion).

// The notes said of a file: more than this are counted, not listed.
constexpr int kMaxNotes = 20;
// A slide may be 56 inches across at most (the standard's limit), and is a point at least.
constexpr qint64 kMinSlideEmu = 12700, kMaxSlideEmu = 51206400;
// A chart keeps the parts it relates to (its workbook, a drawing laid over it...), down to this depth, at most so many, of at most this much in all.
constexpr int kMaxChartParts = 32, kMaxChartDepth = 4;
// A chart part is drawn at no more than this many sizes (a frame of another size takes the nearest drawing), and a file's charts are drawn no more
// than this many times in all; its parsed charts are kept while the parts they come from come to no more than this.
constexpr int kMaxChartSizes = 4, kMaxChartDrawings = 300;
constexpr qint64 kMaxChartReadBytes = 64 << 20;
// The XML a file may have kept as written (slides' timing and transitions, and the frames not read) in all: this many elements and bytes.
constexpr qint64 kMaxKeptNodes = 150000, kMaxKeptXmlBytes = 32 << 20;
constexpr qint64 kMaxChartBytes = 64 << 20;
// A diagram keeps its parts as a chart does, down to the pictures in its drawing; all the diagrams of a file keep no more than this between them.
constexpr qint64 kMaxDiagramBytes = 256 << 20;
// The diagrams a file may have drawn (each is read and set as a slide is, and kept as an SVG), and what their drawings come to: the sample has ten,
// one on each slide, and real presentations a few dozen, with drawings of a few kilobytes (pictures in them are kept at most 1280 pixels across),
// so these are 100 times as many, and 25 times that much with a picture on every other shape.
constexpr int kMaxDiagrams = 1000;
constexpr qint64 kMaxDiagramSvgBytes = 256 << 20;
// The extension that holds a shape's math (a14:m) in a shape's text, which a newer program writes with a picture of the shape beside it.
const QLatin1String kA14("http://schemas.microsoft.com/office/drawing/2010/main");


QDomElement pChild(const QDomElement &e, const char *name) { return office::child(e, office::ns::P, QLatin1String(name)); }
QDomElement aChild(const QDomElement &e, const char *name) { return office::child(e, office::ns::A, QLatin1String(name)); }

bool isOneOf(const QString &name, std::initializer_list<const char *> names)
{
    for (const char *n : names)
        if (name == QLatin1String(n)) return true;
    return false;
}

// The name of a part for a note: its file name.
QString shortName(const QString &part) { return part.mid(part.lastIndexOf(QLatin1Char('/')) + 1); }

// What a placeholder says about itself (p:ph).
struct PhRef {
    QDomElement shape;
    QString type = QStringLiteral("obj");
    qint64 idx = 0;
};

bool placeholderOf(const QDomElement &shape, PhRef *out)
{
    for (QDomElement nv = shape.firstChildElement(); !nv.isNull(); nv = nv.nextSiblingElement()) {
        if (!nv.localName().startsWith(QLatin1String("nv"))) continue;
        const QDomElement ph = pChild(pChild(nv, "nvPr"), "ph");
        if (ph.isNull()) return false;
        out->shape = shape;
        out->type = office::attr(ph, QStringLiteral("type"), QStringLiteral("obj"));
        out->idx = std::max<qint64>(0, office::parseInt(office::attr(ph, QStringLiteral("idx")), 0));
        return true;
    }
    return false;
}

// Placeholder types that take each other's places. `wide`: every kind of
// content takes the body's, as a slide master has no other place for it.
QString family(const QString &type, bool wide)
{
    if (type == QLatin1String("title") || type == QLatin1String("ctrTitle")) return QStringLiteral("title");
    if (isOneOf(type, {"body", "subTitle", "obj"})) return QStringLiteral("body");
    if (wide && isOneOf(type, {"pic", "chart", "tbl", "clipArt", "dgm", "media"})) return QStringLiteral("body");
    return type;
}

// The placeholders of a layout or master, and the one that `want` stands on:
// on the same index and of the same kind, else of the same type, else of the
// same kind (the first of each, in the order they are in). A slide's
// placeholder goes by index to its layout's (`byIdx`); a layout's has only a
// type to go by to its master's. Each is found by lookup, so that slides of
// thousands of placeholders over a layout of thousands don't compare each
// with each.
thread_local PptxImportWork g_work;   // see pptxImportWorkForTest

class PhList {
public:
    PhList() = default;
    explicit PhList(QVector<PhRef> list) : m_list(std::move(list))
    {
        for (int i = 0; i < int(m_list.size()); ++i) {
            const PhRef &p = m_list[i];
            ++g_work.placeholdersExamined;
            if (!m_byType.contains(p.type)) m_byType.insert(p.type, i);
            for (int w = 0; w < 2; ++w) {
                const QString kind = family(p.type, w != 0);
                if (!m_byKind[w].contains(kind)) m_byKind[w].insert(kind, i);
                if (!m_byIdx[w].contains({p.idx, kind})) m_byIdx[w].insert({p.idx, kind}, i);
            }
        }
    }
    const PhRef *find(const PhRef &want, bool byIdx, bool wide) const
    {
        const int w = wide ? 1 : 0;
        const QString kind = family(want.type, wide);
        g_work.placeholdersExamined += 3;   // (the three lookups it may make; a list searched entry by entry would count each entry)
        if (byIdx)
            if (const auto it = m_byIdx[w].constFind({want.idx, kind}); it != m_byIdx[w].cend()) return &m_list[it.value()];
        if (const auto it = m_byType.constFind(want.type); it != m_byType.cend()) return &m_list[it.value()];
        if (const auto it = m_byKind[w].constFind(kind); it != m_byKind[w].cend()) return &m_list[it.value()];
        return nullptr;
    }

private:
    QVector<PhRef> m_list;
    QHash<QPair<qint64, QString>, int> m_byIdx[2];   // by index and kind, for a placeholder asking without `wide` and with
    QHash<QString, int> m_byType;
    QHash<QString, int> m_byKind[2];
};

QString roleOf(const PhRef &ph)
{
    return ph.idx > INT_MAX ? QStringLiteral("ph:%1:%2").arg(ph.type).arg(ph.idx) : placeholderRole(ph.type, int(ph.idx));
}

// The kinds of placeholder that hold text, and so are text boxes.
bool holdsText(const QString &type) { return !isOneOf(type, {"sldImg", "tbl", "chart", "dgm", "media", "clipArt"}); }

// The picture a graphic frame holds for programs that can't show what it
// really is: an embedded object's preview.
QDomElement previewPicture(const QDomElement &e, int depth = 0)
{
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        if (office::isElement(c, office::ns::P, QStringLiteral("pic"))) return c;
        if (depth < 8)
            if (const QDomElement found = previewPicture(c, depth + 1); !found.isNull()) return found;
    }
    return QDomElement();
}

QDomElement listStyleOf(const QDomElement &shape) { return aChild(pChild(shape, "txBody"), "lstStyle"); }

using office::standaloneXml;

// The name the presentation program gives a slide size.
QString sizeNameOf(const QString &type, qint64 cx, qint64 cy)
{
    struct Named { const char *type, *name; };
    static const Named names[] = {
        {"screen4x3", "On-screen Show (4:3)"}, {"screen16x9", "On-screen Show (16:9)"}, {"screen16x10", "On-screen Show (16:10)"},
        {"letter", "Letter Paper"}, {"A4", "A4 Paper"}, {"35mm", "35mm Slides"}, {"overhead", "Overhead"}, {"banner", "Banner"},
        {"ledger", "Ledger Paper"}, {"A3", "A3 Paper"}, {"B4ISO", "B4 (ISO) Paper"}, {"B5ISO", "B5 (ISO) Paper"},
        {"B4JIS", "B4 (JIS) Paper"}, {"B5JIS", "B5 (JIS) Paper"}, {"hagakiCard", "Hagaki Card"}};
    for (const Named &n : names)
        if (type == QLatin1String(n.type)) return QString::fromLatin1(n.name);
    // Widescreen is what files written without a type say for 13.333 by 7.5 inches.
    return type.isEmpty() && cx == 12192000 && cy == 6858000 ? QStringLiteral("Widescreen") : QStringLiteral("Custom");
}

// What a file may hold of comments: more is left unread, with a note.
// (the limits of comments in every file are those of core/comments.h, which a document is held to again once it is read)
constexpr int kMaxComments = comments::kMaxComments, kMaxReplies = comments::kMaxReplies, kMaxAllComments = comments::kMaxComments + comments::kMaxTotalReplies, kMaxCommentAuthors = 10000;

// Reads the comments of a slide into its props (core/comments.h). The file has
// them in one of two forms, both read:
//  - The older form, ECMA-376 Part 1 (19.4). The presentation relates to a part of
//    comment authors (relationship type ".../commentAuthors"; p:cmAuthorLst holds
//    p:cmAuthor with id, name, initials), and each slide to a part of its comments
//    (".../comments"; p:cmLst holds p:cm with authorId, dt, and idx, then p:pos with x
//    and y in 576ths of an inch, then p:text). A reply is a p:cm too; the threading
//    extension of [MS-PPTX] (p:ext uri {C676402C-5697-4E1C-873F-D02D1690AC5C}) has
//    p15:threadingInfo, whose p15:parentCm gives the authorId and idx of the comment it
//    answers and whose timeZoneBias is the author's offset from UTC in minutes (UTC is
//    the time plus the bias), which the dt needs when it names no zone. The standard has
//    no mark for a comment that is done; the extension JeffDeck writes for it is read.
//  - The newer form, [MS-PPTX] (namespace .../powerpoint/2018/8/main). The presentation
//    relates to a part of authors (".../2018/10/relationships/authors"; p188:authorLst
//    holds p188:author with a GUID id, name, initials), and each slide to a part of
//    comments (".../2018/10/relationships/comments", also ending "/comments"; p188:cmLst
//    holds p188:cm with id, authorId, created, and status, then what the comment is
//    anchored to, p188:pos in EMU for a place on the slide, p188:replyLst of p188:reply,
//    and p188:txBody, a DrawingML text body). A comment anchored to a shape names it in
//    an spMk element with the shape's number.
class CommentReader {
public:
    CommentReader(const office::Package &pkg, const QString &mainPart, std::function<void(const QString &)> note)
        : m_pkg(pkg), m_main(mainPart), m_note(std::move(note)) {}
    void read(const QString &slidePart, int number, Page &page, const QSizeF &slide);

private:
    struct Person {
        QString name, initials;
    };
    struct Raw {
        qint64 author = -1, idx = -1;
        QString text;
        QDateTime date;
        QPointF at;
        bool placed = false, done = false, hasParent = false;
        qint64 parentAuthor = -1, parentIdx = -1;
    };
    void loadAuthors();
    bool parse(const QString &part, int number, QDomDocument *dom, QDomElement *root);
    void readOlder(const QDomElement &root, QVector<comments::Comment> *out, const QSizeF &slide);
    void readNewer(const QDomElement &root, QVector<comments::Comment> *out, const Page &page, const QSizeF &slide);
    QPointF unplaced(const QSizeF &slide);
    bool room();
    Person olderAuthor(qint64 id) const;
    Person newerAuthor(const QString &id) const;
    static QPointF clamped(QPointF at, const QSizeF &slide);

    const office::Package &m_pkg;
    QString m_main;
    std::function<void(const QString &)> m_note;
    bool m_authorsRead = false;
    QSet<QString> m_readParts;   // the comment parts read so far, by lower-cased name: one named again is read once
    QHash<qint64, Person> m_older;
    QHash<QString, Person> m_newer;   // by lower-cased id
    int m_total = 0, m_slide = 0, m_unplaced = 0;
    bool m_totalSaid = false;
};

// The farthest a time zone is from UTC, in minutes.
constexpr qint64 kMaxZoneBias = 24 * 60;

// 2013-05-10T10:21:50.343 (the author's own time, with the offset from UTC in
// `bias` when the file gave it), or with a zone: Z, +02:00. UTC; invalid for text that isn't a time.
QDateTime commentDate(QString text, std::optional<qint64> bias)
{
    text = text.trimmed();
    static const QRegularExpression fraction(QStringLiteral("(\\.\\d{3})\\d+"));
    static const QRegularExpression zone(QStringLiteral("T.*(Z|[+-]\\d\\d(:?\\d\\d)?)$"));
    text.replace(fraction, QStringLiteral("\\1"));
    const QDateTime t = QDateTime::fromString(text, Qt::ISODateWithMs);
    if (!t.isValid()) return QDateTime();
    if (zone.match(text).hasMatch()) return t.toUTC();
    const QDateTime own(t.date(), t.time(), QTimeZone::UTC);
    // A zone is within a day of UTC; the file's number may be any, and times it by 60.
    return bias ? own.addSecs(std::clamp<qint64>(*bias, -kMaxZoneBias, kMaxZoneBias) * 60) : own;
}

// The text of a DrawingML text body: a line for each paragraph.
QString commentBody(const QDomElement &body)
{
    QStringList lines;
    for (const QDomElement &p : office::children(body, office::ns::A, QStringLiteral("p"))) {
        QString line;
        for (const QDomElement &r : office::children(p)) {
            if (office::isElement(r, office::ns::A, QStringLiteral("br"))) line += QLatin1Char('\n');
            else if (office::isElement(r, office::ns::A, QStringLiteral("r")) || office::isElement(r, office::ns::A, QStringLiteral("fld"))) line += aChild(r, "t").text();
        }
        lines << line;
    }
    return lines.join(QLatin1Char('\n'));
}

// The first element called `local` below `e` (any namespace), down to a depth.
QDomElement findNamed(const QDomElement &e, const QString &local, int depth = 0)
{
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        if (c.localName() == local) return c;
        if (depth < 6)
            if (const QDomElement found = findNamed(c, local, depth + 1); !found.isNull()) return found;
    }
    return QDomElement();
}

QPointF CommentReader::clamped(QPointF at, const QSizeF &slide)
{
    return QPointF(std::clamp(at.x(), 0.0, std::max(0.0, slide.width())), std::clamp(at.y(), 0.0, std::max(0.0, slide.height())));
}

// A comment with no place of its own stands at the corner, clear of the others.
QPointF CommentReader::unplaced(const QSizeF &slide)
{
    const int k = m_unplaced++;
    return clamped(QPointF(10 + 22 * (k % 30), 10 + 22 * (k / 30)), slide);
}

// Whether the file may have another comment or reply read (it holds only so many in all); says so once when not.
bool CommentReader::room()
{
    if (m_total < kMaxAllComments) {
        ++m_total;
        return true;
    }
    if (!m_totalSaid) m_note(QCoreApplication::translate("PptxImport", "Only the first %1 comments and replies of the file are read.").arg(kMaxAllComments));
    m_totalSaid = true;
    return false;
}

CommentReader::Person CommentReader::olderAuthor(qint64 id) const
{
    return m_older.contains(id) ? m_older.value(id) : Person{QCoreApplication::translate("PptxImport", "Unknown author"), QString()};
}

CommentReader::Person CommentReader::newerAuthor(const QString &id) const
{
    return m_newer.contains(id.toLower()) ? m_newer.value(id.toLower()) : Person{QCoreApplication::translate("PptxImport", "Unknown author"), QString()};
}

void CommentReader::loadAuthors()
{
    if (m_authorsRead) return;
    m_authorsRead = true;
    QSet<QString> seen;   // a part of authors the presentation names twice is read once
    auto people = [&](const QString &suffix, const char *rootName, const QString &rootNs, const char *personName, auto add) {
        for (const office::Relationship &rel : m_pkg.relationshipsOfType(m_main, suffix)) {
            if (rel.external || seen.contains(rel.target.toLower())) continue;
            seen.insert(rel.target.toLower());
            QDomDocument dom;
            QDomElement root;
            if (!parse(rel.target, 0, &dom, &root) || !office::isElement(root, rootNs, QLatin1String(rootName))) continue;
            int n = 0;
            for (const QDomElement &a : office::children(root, rootNs, QLatin1String(personName))) {
                if (++n > kMaxCommentAuthors) {
                    m_note(QCoreApplication::translate("PptxImport", "Only the first %1 comment authors are read.").arg(kMaxCommentAuthors));
                    break;
                }
                add(a, Person{office::attr(a, QStringLiteral("name")).left(256), office::attr(a, QStringLiteral("initials")).left(16)});
            }
        }
    };
    people(QStringLiteral("/commentAuthors"), "cmAuthorLst", office::ns::P, "cmAuthor", [&](const QDomElement &a, const Person &p) {
        bool ok = false;
        const qint64 id = office::parseInt(office::attr(a, QStringLiteral("id")), -1, &ok);
        if (ok && !m_older.contains(id)) m_older.insert(id, p);
    });
    people(QStringLiteral("/authors"), "authorLst", kP188, "author", [&](const QDomElement &a, const Person &p) {
        const QString id = office::attr(a, QStringLiteral("id")).toLower();
        if (!id.isEmpty() && !m_newer.contains(id)) m_newer.insert(id, p);
    });
}

bool CommentReader::parse(const QString &part, int number, QDomDocument *dom, QDomElement *root)
{
    QString why;
    const QByteArray xml = m_pkg.part(part);
    if (xml.isEmpty()) why = QCoreApplication::translate("PptxImport", "the part is missing from the file");
    else if (office::parseXml(xml, dom, &why)) {
        *root = dom->documentElement();
        return true;
    }
    m_note(number ? QCoreApplication::translate("PptxImport", "The comments of slide %1 can't be read: %2").arg(number).arg(why) : QCoreApplication::translate("PptxImport", "The comment authors can't be read: %1").arg(why));
    return false;
}

void CommentReader::read(const QString &slidePart, int number, Page &page, const QSizeF &slide)
{
    const QVector<office::Relationship> rels = m_pkg.relationshipsOfType(slidePart, QStringLiteral("/comments"));
    if (rels.isEmpty()) return;
    loadAuthors();
    m_slide = number;
    m_unplaced = 0;
    QVector<comments::Comment> out;
    for (const office::Relationship &rel : rels) {
        if (rel.external) continue;
        // The comments of one slide are the part of that slide: another that names it has none of its own.
        if (m_readParts.contains(rel.target.toLower())) {
            m_note(QCoreApplication::translate("PptxImport", "The comments of slide %1 were left out: the part %2 is read once.").arg(number).arg(shortName(rel.target)));
            continue;
        }
        m_readParts.insert(rel.target.toLower());
        QDomDocument dom;
        QDomElement root;
        if (!parse(rel.target, number, &dom, &root)) continue;
        if (office::isElement(root, office::ns::P, QStringLiteral("cmLst"))) readOlder(root, &out, slide);
        else if (office::isElement(root, kP188, QStringLiteral("cmLst"))) readNewer(root, &out, page, slide);
        else m_note(QCoreApplication::translate("PptxImport", "The comments of slide %1 can't be read: %2").arg(number).arg(QCoreApplication::translate("PptxImport", "the part is not what the file says it is")));
    }
    comments::setComments(page, out);
}

void CommentReader::readOlder(const QDomElement &root, QVector<comments::Comment> *out, const QSizeF &slide)
{
    QVector<Raw> raws;
    for (const QDomElement &cm : office::children(root, office::ns::P, QStringLiteral("cm"))) {
        if (raws.size() >= kMaxComments) {
            m_note(QCoreApplication::translate("PptxImport", "Only the first %1 comments of slide %2 are read.").arg(kMaxComments).arg(m_slide));
            break;
        }
        if (!room()) break;
        Raw r;
        r.author = office::parseInt(office::attr(cm, QStringLiteral("authorId")), -1);
        r.idx = office::parseInt(office::attr(cm, QStringLiteral("idx")), -1);
        r.text = comments::commentText(pChild(cm, "text").text());
        std::optional<qint64> bias;
        for (const QDomElement &ext : office::children(pChild(cm, "extLst"), office::ns::P, QStringLiteral("ext")))
            for (const QDomElement &e : office::children(ext)) {
                if (office::isElement(e, kP15, QStringLiteral("threadingInfo"))) {
                    bool ok = false;
                    const qint64 b = office::parseInt(office::attr(e, QStringLiteral("timeZoneBias")), 0, &ok);
                    if (ok) bias = b;
                    const QDomElement parent = office::child(e, kP15, QStringLiteral("parentCm"));
                    if (!parent.isNull()) {
                        r.hasParent = true;
                        r.parentAuthor = office::parseInt(office::attr(parent, QStringLiteral("authorId")), -1);
                        r.parentIdx = office::parseInt(office::attr(parent, QStringLiteral("idx")), -1);
                    }
                } else if (office::isElement(e, kJoComments, QStringLiteral("done"))) {
                    r.done = office::parseBool(office::attr(e, QStringLiteral("val")), true);
                }
            }
        r.date = commentDate(office::attr(cm, QStringLiteral("dt")), bias);
        const QDomElement pos = pChild(cm, "pos");
        bool okX = false, okY = false;
        const qint64 x = office::parseInt(office::attr(pos, QStringLiteral("x")), 0, &okX), y = office::parseInt(office::attr(pos, QStringLiteral("y")), 0, &okY);
        r.placed = okX && okY;
        r.at = r.placed ? clamped(QPointF(x / 8.0, y / 8.0), slide) : QPointF();   // 576ths of an inch, 8 to the point
        raws << r;
    }

    // Each reply names its comment by author and index; one whose comment is missing, or
    // that would answer itself or go round in a circle, is a comment of its own.
    const int n = int(raws.size());
    QHash<QPair<qint64, qint64>, int> byKey;
    for (int i = 0; i < n; ++i)
        if (!byKey.contains({raws[i].author, raws[i].idx})) byKey.insert({raws[i].author, raws[i].idx}, i);
    QVector<int> parent(n, -1);
    for (int i = 0; i < n; ++i)
        if (raws[i].hasParent) {
            const int p = byKey.value({raws[i].parentAuthor, raws[i].parentIdx}, -1);
            parent[i] = p == i ? -1 : p;
        }
    for (int i = 0; i < n; ++i) {
        int j = parent[i], steps = 0;
        while (j >= 0 && j != i && steps++ < n) j = parent[j];
        if (j == i) parent[i] = -1;
    }
    auto rootOf = [&](int i) {
        for (int steps = 0; parent[i] >= 0 && steps < n; ++steps) i = parent[i];
        return i;
    };
    const qsizetype first = out->size();
    QHash<int, qsizetype> place;   // raw -> its comment in `out`
    for (int i = 0; i < n; ++i) {
        if (parent[i] >= 0) continue;
        const Person who = olderAuthor(raws[i].author);
        comments::Comment c;
        c.id = newId("c");
        c.author = who.name;
        c.initials = who.initials;
        c.date = raws[i].date;
        c.text = raws[i].text;
        c.at = raws[i].placed ? raws[i].at : unplaced(slide);
        c.done = raws[i].done;
        place.insert(i, out->size());
        out->append(c);
    }
    bool saidReplies = false;
    for (int i = 0; i < n; ++i) {
        if (parent[i] < 0) continue;
        comments::Comment &c = (*out)[place.value(rootOf(i), first)];
        if (c.replies.size() >= kMaxReplies) {
            if (!saidReplies) m_note(QCoreApplication::translate("PptxImport", "Only the first %1 replies to a comment on slide %2 are read.").arg(kMaxReplies).arg(m_slide));
            saidReplies = true;
            continue;
        }
        const Person who = olderAuthor(raws[i].author);
        c.replies.append(comments::CommentReply{newId("r"), who.name, who.initials, raws[i].date, raws[i].text});
    }
}

void CommentReader::readNewer(const QDomElement &root, QVector<comments::Comment> *out, const Page &page, const QSizeF &slide)
{
    std::optional<QHash<int, QPointF>> cornerOf;
    int count = 0;
    for (const QDomElement &cm : office::children(root, kP188, QStringLiteral("cm"))) {
        if (++count > kMaxComments) {
            m_note(QCoreApplication::translate("PptxImport", "Only the first %1 comments of slide %2 are read.").arg(kMaxComments).arg(m_slide));
            break;
        }
        if (!room()) break;
        const Person who = newerAuthor(office::attr(cm, QStringLiteral("authorId")));
        comments::Comment c;
        c.id = newId("c");
        c.author = who.name;
        c.initials = who.initials;
        c.date = commentDate(office::attr(cm, QStringLiteral("created")), std::nullopt);
        c.text = comments::commentText(commentBody(office::child(cm, kP188, QStringLiteral("txBody"))));
        const QString status = office::attr(cm, QStringLiteral("status"));
        c.done = status == QLatin1String("resolved") || status == QLatin1String("closed");
        // A place on the slide (EMU), else the top right of the shape it is anchored to, else the corner.
        const QDomElement pos = office::child(cm, kP188, QStringLiteral("pos"));
        bool okX = false, okY = false;
        const qint64 x = office::parseInt(office::attr(pos, QStringLiteral("x")), 0, &okX), y = office::parseInt(office::attr(pos, QStringLiteral("y")), 0, &okY);
        bool placed = okX && okY;
        if (placed) {
            c.at = clamped(QPointF(office::emuToPoints(x), office::emuToPoints(y)), slide);
        } else if (const QDomElement shape = findNamed(cm, QStringLiteral("spMk")); !shape.isNull()) {
            // The first shape of each number, found once for all the comments of the part.
            if (!cornerOf) {
                cornerOf.emplace();
                walkItems(page.items, [&](const ItemPtr &it) {
                    if (!cornerOf->contains(it->sourceId)) cornerOf->insert(it->sourceId, QPointF(it->rect.right(), it->rect.top()));
                });
            }
            const qint64 id = office::parseInt(office::attr(shape, QStringLiteral("id")), -1);
            if (id >= INT_MIN && id <= INT_MAX && cornerOf->contains(int(id))) {
                c.at = clamped(cornerOf->value(int(id)), slide);
                placed = true;
            }
        }
        if (!placed) c.at = unplaced(slide);
        bool saidReplies = false;
        for (const QDomElement &reply : office::children(office::child(cm, kP188, QStringLiteral("replyLst")), kP188, QStringLiteral("reply"))) {
            if (c.replies.size() >= kMaxReplies) {
                if (!saidReplies) m_note(QCoreApplication::translate("PptxImport", "Only the first %1 replies to a comment on slide %2 are read.").arg(kMaxReplies).arg(m_slide));
                saidReplies = true;
                break;
            }
            if (!room()) break;
            const Person by = newerAuthor(office::attr(reply, QStringLiteral("authorId")));
            c.replies.append(comments::CommentReply{newId("r"), by.name, by.initials, commentDate(office::attr(reply, QStringLiteral("created")), std::nullopt),
                                                comments::commentText(commentBody(office::child(reply, kP188, QStringLiteral("txBody"))))});
        }
        out->append(c);
    }
}

class Importer {
public:
    Importer(const office::Package &pkg, Document &doc) : m_pkg(pkg), m_doc(doc)
    {
        using B = office::DrawingBudget;
        m_budget.left[B::Objects] = pptxLimits().objects;
        m_budget.left[B::Stories] = pptxLimits().stories;
        m_budget.left[B::Cells] = pptxLimits().cells;
        m_budget.left[B::Paragraphs] = pptxLimits().paragraphs;
        m_budget.left[B::Runs] = pptxLimits().runs;
        m_budget.left[B::Letters] = pptxLimits().letters;
    }
    bool run(const QString &mainPart, QString *error);
    // The fonts the file carried, once, for EmbeddedFonts to take.
    QVector<EmbeddedFace> takeFonts() { return std::exchange(m_fonts, QVector<EmbeddedFace>()); }

private:
    enum class Kind { Master, Layout, Slide };
    // A theme part as read, once however many slide masters name it.
    struct ThemeCtx {
        office::Theme theme;
        QDomElement formats;
        QString base64;       // the part, as a master keeps it
        QString why;          // what is wrong with it, if it can't be used
        bool ok = false;
    };
    struct MasterCtx {
        std::shared_ptr<MasterPage> page;
        QString part;
        QString themePart;    // its pictures' relationships are the theme part's
        office::Theme theme;
        QDomElement formats;
        office::ColorMap colors;
        QDomElement titleStyle, bodyStyle, otherStyle;
        PhList placeholders;
    };
    struct LayoutCtx {
        std::shared_ptr<MasterPage> page;
        QString part;
        MasterCtx *master = nullptr;
        office::ColorMap colors;
        PhList placeholders;
    };
    // The page being read: where its items go and what it stands on.
    struct Scope {
        Kind kind = Kind::Slide;
        PageBase *page = nullptr;
        office::DrawingContext ctx;
        const MasterCtx *master = nullptr;
        const LayoutCtx *layout = nullptr;
        QJsonArray unread, charts;
    };

    QDomDocument &newDom()
    {
        m_doms.emplace_back();
        return m_doms.back();
    }
    void note(const QString &text);
    bool parsePart(const QString &part, const QString &root, const char *rootNs, QDomDocument *dom, QDomElement *rootElement, QString *why);
    office::DrawingContext contextFor(const MasterCtx &master, const office::ColorMap &colors, const QString &part);
    std::shared_ptr<const ThemeCtx> themeOf(const QString &part);
    void sayWhatRanOut();
    office::ColorMap colorsOf(const QDomElement &clrMapOvr, const office::ColorMap &inherited);
    QString addImage(const QByteArray &bytes, const QString &format);

    void readSize(const QDomElement &presentation);

    void keepBackground(PageBase &page, const QDomElement &bg, const office::DrawingContext &ctx);
    void readPrintHeaderFooter(const QString &mainPart);
    void readSections(const QDomElement &presentation, const QHash<qint64, int> &pageOfSlideId);
    void readShowSettings(const QDomElement &presentation, const QHash<QString, int> &pageOfRel);
    void readViewSettings();
    MasterCtx *readMaster(const QString &part);
    LayoutCtx *readLayout(const QString &part, MasterCtx &master);
    bool readSlide(int number, const QString &part);
    void readNotes(const QString &slidePart, Page &page, const MasterCtx &master);
    void keepNotesStyleColors(const QDomElement &style, const MasterCtx &master, Page &page);
    void keepNotesShapes(const QString &notesPart, const QDomElement &tree, Page &page);
    void readComments(const QString &slidePart, int number, Page &page);

    PhList placeholdersIn(const QDomElement &tree);
    void readTree(const QDomElement &tree, Scope &sc);
    // readTree for a whole page: within what the file has left, held to what one page may keep (pptxLimits().pageObjects...).
    void readPageTree(const QDomElement &tree, Scope &sc);
    void readChild(const QDomElement &c, Scope &sc);
    void readAlternate(const QDomElement &alternate, Scope &sc);
    ItemPtr readOne(const QDomElement &shape, Scope &sc);
    bool readFramePicture(const QDomElement &frame, Scope &sc);
    bool readFrameObject(const QDomElement &frame, Scope &sc);
    bool readFrameTable(const QDomElement &frame, Scope &sc);
    bool readFrameChart(const QDomElement &frame, Scope &sc);
    bool readFrameDiagram(const QDomElement &frame, Scope &sc);
    bool readEquation(const QDomElement &alternate, Scope &sc);
    QString drawingLook(const Scope &sc, const QString &part, const QRectF &rect) const;
    QDomElement tableStyles();
    void fitRows(TableItem &t);
    void keepUnread(const QDomElement &whole, const QDomElement &frame, Scope &sc);
    QDomElement withEmptyText(const QDomElement &shape);
    QDomElement textStyleFor(const MasterCtx &m, const QString &type) const;

    const office::Package &m_pkg;
    Document &m_doc;
    std::deque<QDomDocument> m_doms;
    QStringList m_notes;
    QVector<EmbeddedFace> m_fonts;
    int m_extraNotes = 0;
    bool m_layoutLimitSaid = false;
    QDomElement m_defaultStyle;
    office::DrawingBudget m_budget;               // what the whole file may keep (pptxLimits().objects...), drawn from by every read of it
    bool m_pageFull = false;                      // a page held more than one may keep
    // The charts drawn so far, by part, size, and look (readFrameChart), and the parts kept behind each chart part.
    struct ChartDrawing {
        QString imageId;
        bool coarser = false, pointsLeftOut = false;
    };
    QHash<QString, ChartDrawing> m_chartDrawings;
    struct ChartRead {
        bool ok = false;
        office::Chart chart;
    };
    QHash<QString, ChartRead> m_chartReads;           // the charts read, by part and look without the size, so a part is parsed once
    qint64 m_chartReadBytes = 0;
    QHash<QString, QVector<QPair<QSizeF, ChartDrawing>>> m_chartSizes;   // what was drawn of each, by size
    int m_chartsDrawn = 0;                        // the charts drawn so far, those that couldn't be too
    bool m_chartsRanOut = false;
    int m_chartsPastLimit = 0;                    // charts kept as pictures only because the file holds more of them (or their parts) than a file keeps as charts
    int m_chartObjects = 0;                       // the charts kept as charts that can be changed, and the bytes of their parts
    qint64 m_chartObjectBytes = 0;
    qint64 m_keptNodes = 0, m_keptXmlBytes = 0;    // what the XML kept as written comes to, in all
    bool m_keptRanOut = false;
    bool keepXml(const QDomElement &e, QString *out);
    void keepEffectSounds(const QDomElement &timing, const QString &part);
    QString keepSoundPart(const QString &target, int *pastLimit);
    int m_clickSoundsPastLimit = 0;               // sounds of clicks left out, the same way
    QSet<QString> m_unusableSounds;               // the sounds already found missing, no media file, or too large (not looked at again)
    qint64 m_effectSoundBytes = 0;                // what the sounds of animation effects kept so far come to
    int m_effectSoundsPastLimit = 0;              // sounds of effects left out: over the size of one, or of all
    QHash<QString, std::optional<QJsonObject>> m_chartParts;
    office::ole::ObjectBudget m_objectBudget;     // the embedded objects kept so far (their packages), against what a file may keep
    QHash<QString, QByteArray> m_objectParts;     // the packages and pictures of the objects kept, by part: a part many frames name is inflated once
    QSet<QString> m_objectRefused;                // the packages that were refused (over a cap, or not bytes to keep): not inflated again for the next frame that names them
    int m_objectsPastLimit = 0;                   // objects kept as their pictures only: over a cap, or with a package that is missing or outside the file
    qint64 m_diagramBytes = 0;                    // what the diagrams' kept parts come to, in all
    int m_diagramsDrawn = 0;                      // the diagrams drawn so far, and what their drawings come to
    qint64 m_diagramSvgBytes = 0;
    bool m_diagramsRanOut = false;
    QHash<QString, QString> m_images;             // the pictures and movies kept, by part and link, for every shape that uses one
    std::vector<std::unique_ptr<MasterCtx>> m_masters;
    std::vector<std::unique_ptr<LayoutCtx>> m_layouts;
    QHash<QString, MasterCtx *> m_masterByPart;   // by lower-cased part name; null for one that couldn't be read
    QHash<QString, LayoutCtx *> m_layoutByPart;   // by lower-cased part name; null for one that couldn't be read
    QHash<QString, std::shared_ptr<const ThemeCtx>> m_themes;   // by lower-cased part name
    QHash<QString, int> m_slideNumbers;           // by lower-cased part name: the place in the presentation (from 1) of each slide a link may jump to
    QHash<QString, int> m_slideByPart;            // by lower-cased part name: the number of the slide that has it
    QSet<QString> m_notesParts;                   // the notes parts read, by lower-cased name
    // The notes pages' shapes (pictures, say) that are carried through a save but not shown: what is kept so far (the budget of notes alone, apart from the slides' kept settings), what is left out and why.
    int m_notesShapesKept = 0, m_notesPartsKept = 0, m_notesPastLimit = 0, m_notesUnreadable = 0, m_notesLinksLeftOut = 0;
    qint64 m_notesBytesKept = 0, m_notesNodesKept = 0, m_notesXmlBytes = 0;
    QSet<QString> m_notesBadParts;                // the parts that can't be kept for a notes shape (lower-cased), so each is looked at once
    QHash<QString, QDomElement> m_notesStyles;    // by notes master part
    int m_layoutCount = 0;
    bool m_footers = false;
    QString m_mainPart;
    std::unique_ptr<CommentReader> m_comments;
    bool m_tableStylesRead = false;
    QDomElement m_tableStyles;                    // the root of the table styles part, once read; null if there is none
};

// The XML of an element, to be kept as written, if the file has room left for it (kMaxKeptNodes, kMaxKeptXmlBytes); otherwise false, and the
// file is told that what ran past is not kept.
bool Importer::keepXml(const QDomElement &e, QString *out)
{
    if (m_keptRanOut) return false;
    qint64 nodes = 0;
    QVector<QDomElement> pending{e};
    while (!pending.isEmpty() && m_keptNodes + nodes <= kMaxKeptNodes) {
        const QDomElement at = pending.takeLast();
        ++nodes;
        for (QDomElement k = at.firstChildElement(); !k.isNull(); k = k.nextSiblingElement()) pending.append(k);
        if (pending.size() > kMaxKeptNodes) break;
    }
    if (!pending.isEmpty() || m_keptNodes + nodes > kMaxKeptNodes) {
        m_keptRanOut = true;
        return false;
    }
    *out = standaloneXml(e);
    if (m_keptXmlBytes + out->size() * 2 > kMaxKeptXmlBytes) {
        m_keptRanOut = true;
        out->clear();
        return false;
    }
    m_keptNodes += nodes;
    m_keptXmlBytes += out->size() * 2;
    return true;
}

// The sounds the effects of a timing play are parts of the file: each is kept among the presentation's media, and the effect names it as
// "media:<id>" (a relationship id means nothing once the file is read). A sound over kMaxEffectSoundBytes, or past what all of them may
// come to, is not read at all; its effect stays as the file wrote it, with no sound of its own.
void Importer::keepEffectSounds(const QDomElement &timing, const QString &part)
{
    QVector<QDomElement> pending{timing};
    qint64 looked = 0;
    while (!pending.isEmpty() && ++looked <= kMaxKeptNodes) {
        const QDomElement at = pending.takeLast();
        for (QDomElement k = at.firstChildElement(); !k.isNull(); k = k.nextSiblingElement()) pending.append(k);
        if (at.localName() != QLatin1String("sndTgt") || at.namespaceURI() != office::ns::P) continue;
        const QDomNamedNodeMap attrs = at.attributes();
        for (int i = 0; i < attrs.length(); ++i) {
            QDomAttr a = attrs.item(i).toAttr();
            if (a.localName() != QLatin1String("embed") || !office::sameNamespace(a.namespaceURI(), office::ns::R)) continue;
            const office::Relationship r = m_pkg.relationship(part, a.value());
            if (r.id.isEmpty() || r.external || !r.type.endsWith(QLatin1String("/relationships/audio"))) break;
            const QString id = keepSoundPart(r.target, &m_effectSoundsPastLimit);
            if (!id.isEmpty()) a.setValue(QStringLiteral("media:") + id);
            break;
        }
    }
}

// The sound in a part of the file, kept among the media (once for each part, whoever names it); empty when it is missing, is no media file, or is over the size of one or of
// all (said at the end).
QString Importer::keepSoundPart(const QString &target, int *pastLimit)
{
    if (!m_pkg.hasPart(target)) return QString();
    const QString key = QStringLiteral("media:") + target.toLower();
    if (const QString known = m_images.value(key); !known.isEmpty()) return known;
    if (m_unusableSounds.contains(key)) return QString();
    QString id;
    const qint64 size = m_pkg.partSize(target);
    if (size <= 0 || size > deck::kMaxEffectSoundBytes || m_effectSoundBytes + size > deck::gMostSoundBytes.load()) {
        ++*pastLimit;
    } else {
        const QByteArray bytes = m_pkg.part(target);
        ++deck::gSoundPartsUnpacked;
        const qsizetype dot = target.lastIndexOf(QLatin1Char('.'));
        const QString extension = dot > target.lastIndexOf(QLatin1Char('/')) ? target.mid(dot + 1).toLower() : QString();
        if (!bytes.isEmpty() && deck::looksLikeMediaFile(bytes)) id = m_doc.addMedia(bytes, m_pkg.contentType(target), extension);
        if (!id.isEmpty()) {
            m_effectSoundBytes += bytes.size();
            m_images.insert(key, id);
        }
    }
    if (id.isEmpty()) m_unusableSounds.insert(key);
    return id;
}

void Importer::note(const QString &text)
{
    if (m_notes.size() < kMaxNotes) m_notes << text;
    else ++m_extraNotes;
}

// A note for each kind of thing the file held more of than it may.
void Importer::sayWhatRanOut()
{
    using B = office::DrawingBudget;
    // (said once for the file, and Check Compatibility lists it again: the document remembers)
    if (m_notesShapesKept > 0 || m_notesPastLimit > 0 || m_notesUnreadable > 0) note(notesShapesSentence(m_notesShapesKept, m_notesPastLimit + m_notesUnreadable));
    if (m_notesPastLimit > 0)
        note(QCoreApplication::translate("PptxImport", "%1 pictures and shapes on notes pages are left out: the file holds more of them than can be kept, or they are too large.").arg(m_notesPastLimit));
    if (m_notesUnreadable > 0)
        note(QCoreApplication::translate("PptxImport", "%1 pictures and shapes on notes pages are left out: a part they need is missing or can't be used.").arg(m_notesUnreadable));
    if (m_notesLinksLeftOut > 0)
        note(QCoreApplication::translate("PptxImport", "%1 links on notes pages are left out: they lead to other slides or parts, or outside the file.").arg(m_notesLinksLeftOut));
    if (m_budget.ranOut[B::Objects]) note(QCoreApplication::translate("PptxImport", "The file holds more than %1 objects in all; the rest are left out.").arg(pptxLimits().objects));
    if (m_budget.ranOut[B::Stories]) note(QCoreApplication::translate("PptxImport", "The file holds more than %1 shapes with text in all; the text of the rest is left out.").arg(pptxLimits().stories));
    if (m_budget.ranOut[B::Cells]) note(QCoreApplication::translate("PptxImport", "The file holds more than %1 table cells in all; the tables past them are kept as written, not shown.").arg(pptxLimits().cells));
    if (m_budget.ranOut[B::Paragraphs]) note(QCoreApplication::translate("PptxImport", "The file holds more than %1 paragraphs of text in all; the rest are left out.").arg(pptxLimits().paragraphs));
    if (m_budget.ranOut[B::Runs]) note(QCoreApplication::translate("PptxImport", "The file holds more than %1 pieces of text in all; the rest are left out.").arg(pptxLimits().runs));
    if (m_budget.ranOut[B::Letters]) note(QCoreApplication::translate("PptxImport", "The file holds more than %1 letters of text in all; the rest are left out.").arg(pptxLimits().letters));
    if (m_budget.tableMarkupLeftOut) note(QCoreApplication::translate("PptxImport", "Some effects of tables are left out: they are too large, or they point to another part of the file."));
    if (m_budget.shapeMarkupLeftOut) note(QCoreApplication::translate("PptxImport", "Some effects of shapes and pictures are left out: they are too large, or they point to another part of the file."));
    if (m_budget.unknownDirection) note(QCoreApplication::translate("PptxImport", "Some text has a direction this program does not have, so it is shown across."));
    if (m_budget.longBody) note(QCoreApplication::translate("PptxImport", "Some text is longer than a text box is read to, so the rest of it is left out."));
    if (m_keptRanOut)
        note(QCoreApplication::translate("PptxImport", "The file holds more than %1 MB of animation, transition, and other settings in all; what is past that is left out.").arg(kMaxKeptXmlBytes >> 20));
    if (m_effectSoundsPastLimit > 0)
        note(QCoreApplication::translate("PptxImport", "Some sounds of animation effects are left out: each may be up to %1 MB, and all of them together up to 128 MB.").arg(deck::kMaxEffectSoundBytes >> 20));
    if (m_clickSoundsPastLimit > 0)
        note(QCoreApplication::translate("PptxImport", "Some sounds that clicks play are left out: each may be up to %1 MB, and all of them together up to 128 MB.").arg(deck::kMaxEffectSoundBytes >> 20));
    if (m_objectsPastLimit > 0)
        note(QCoreApplication::translate("PptxImport", "Some embedded objects are kept as pictures only (%1 in all): the file holds more objects than can be kept, or they are too large.").arg(m_objectsPastLimit));
    if (m_chartsPastLimit > 0)
        note(QCoreApplication::translate("PptxImport", "The file holds more charts than can be changed in one file (%1, or %2 MB of them), so the charts past them (%3 in all) are kept as pictures only.").arg(office::sheet::kMostChartsInFile).arg(office::sheet::kMostChartBytesInFile >> 20).arg(m_chartsPastLimit));
    if (m_chartsRanOut)
        note(QCoreApplication::translate("PptxImport", "The file holds more than %1 charts in all; the rest are kept as written, not shown.").arg(kMaxChartDrawings));
    if (m_diagramsRanOut)
        note(QCoreApplication::translate("PptxImport", "The file holds more than %1 diagrams, or diagrams that are drawn from more than %2 MB in all; the rest are kept as written, not shown.").arg(kMaxDiagrams).arg(kMaxDiagramSvgBytes >> 20));
    if (m_pageFull)
        note(QCoreApplication::translate("PptxImport", "A slide is read to %1 objects, %2 shapes with text, and %3 letters; some slides here hold more, and the rest of them is left out.")
                 .arg(pptxLimits().pageObjects)
                 .arg(pptxLimits().pageStories)
                 .arg(pptxLimits().pageLetters));
}

bool Importer::parsePart(const QString &part, const QString &root, const char *rootNs, QDomDocument *dom, QDomElement *rootElement, QString *why)
{
    const QByteArray xml = m_pkg.part(part);
    if (xml.isEmpty()) {
        *why = QCoreApplication::translate("PptxImport", "the part is missing from the file");
        return false;
    }
    if (!office::parseXml(xml, dom, why)) return false;
    *rootElement = dom->documentElement();
    if (!office::isElement(*rootElement, QLatin1String(rootNs), root)) {
        *why = QCoreApplication::translate("PptxImport", "the part is not what the file says it is");
        return false;
    }
    return true;
}

office::ColorMap Importer::colorsOf(const QDomElement &clrMapOvr, const office::ColorMap &inherited)
{
    const QDomElement over = aChild(clrMapOvr, "overrideClrMapping");
    return over.isNull() ? inherited : office::readColorMap(over);
}

office::DrawingContext Importer::contextFor(const MasterCtx &master, const office::ColorMap &colors, const QString &part)
{
    office::DrawingContext ctx;
    ctx.keepHidden = true;
    ctx.package = &m_pkg;
    ctx.part = part;
    ctx.theme = master.theme;
    ctx.colors = colors;
    ctx.formats = master.formats;
    ctx.themePart = master.themePart;
    ctx.images = &m_images;
    ctx.budget = &m_budget;
    ctx.addImage = [this](const QByteArray &bytes, const QString &format) { return addImage(bytes, format); };
    ctx.addMedia = [this](const QByteArray &bytes, const QString &contentType, const QString &extension) {
        return m_doc.addMedia(bytes, contentType, extension);
    };
    ctx.newStory = [this] { return m_doc.createStory(); };
    ctx.storyDoc = [this](const QString &id) { return m_doc.storyDoc(id); };
    ctx.slideNumberOf = [this](const QString &target) { return m_slideNumbers.value(target.toLower(), 0); };
    ctx.clickSound = [this](const QString &target) { return keepSoundPart(target, &m_clickSoundsPastLimit); };
    return ctx;
}

QString Importer::addImage(const QByteArray &bytes, const QString &format)
{
    return m_doc.addImage(bytes, format);
}

// Reads a page's background, and keeps what the file said of it as it said it (props "bgKept": the element's XML and the fill it was read as) so that a background nobody
// changed is saved as it was: a color of the theme stays one (with its changes), a reference to the theme's styles stays one, and a page that had none still has none.
void Importer::keepBackground(PageBase &page, const QDomElement &bg, const office::DrawingContext &ctx)
{
    page.bgBwMode = BwMode::White;   // (the standard's default when the file says none)
    if (bg.isNull()) {
        page.props[QStringLiteral("bgKept")] = QJsonObject{{"none", true}};
        return;
    }
    if (office::hasAttr(bg, QStringLiteral("bwMode"))) page.bgBwMode = bwModeFromName(office::attr(bg, QStringLiteral("bwMode")));
    page.background = office::readBackground(bg, ctx);
    QString xml;
    QTextStream out(&xml);
    bg.save(out, -1);
    xml.remove(QRegularExpression(QStringLiteral("\\s+xmlns:\\w+=\"[^\"]*\"")));   // (the document's own declarations, which the DOM repeats on each element)
    page.props[QStringLiteral("bgKept")] = QJsonObject{{"xml", xml}, {"fill", page.background.toJson()}};
}

void Importer::readSize(const QDomElement &presentation)
{
    const QDomElement sz = pChild(presentation, "sldSz");
    const qint64 cx = office::parseInt(office::attr(sz, QStringLiteral("cx"))), cy = office::parseInt(office::attr(sz, QStringLiteral("cy")));
    QSizeF size(kSlideWidth, kSlideHeight);
    QString name = QStringLiteral("Widescreen");
    if (!sz.isNull()) {
        if (cx >= kMinSlideEmu && cx <= kMaxSlideEmu && cy >= kMinSlideEmu && cy <= kMaxSlideEmu) {
            size = QSizeF(office::emuToPoints(cx), office::emuToPoints(cy));
            name = sizeNameOf(office::attr(sz, QStringLiteral("type")), cx, cy);
        } else {
            note(QCoreApplication::translate("PptxImport", "The slide size in the file can't be used, so the slides are 13.333 by 7.5 inches."));
        }
    }
    m_doc.setup.size = m_doc.setup.sheet = size;
    m_doc.setup.sizeName = name;
    m_doc.setup.margins = QMarginsF(0, 0, 0, 0);
    const qint64 firstNumber = office::parseInt(office::attr(presentation, QStringLiteral("firstSlideNum")), 1);
    m_doc.setup.firstPageNumber = int(std::clamp<qint64>(firstNumber, PageSetup::kFirstSlideMin, PageSetup::kFirstSlideMax));
    if (m_doc.setup.firstPageNumber != firstNumber)
        note(QCoreApplication::translate("PptxImport", "The number the first slide counts from in the file is too large or too small, so it is %1.").arg(m_doc.setup.firstPageNumber));
    const QDomElement notesSz = pChild(presentation, "notesSz");
    const qint64 nx = office::parseInt(office::attr(notesSz, QStringLiteral("cx"))), ny = office::parseInt(office::attr(notesSz, QStringLiteral("cy")));
    if (nx > 0 && ny > 0)
        m_doc.appData[QStringLiteral("notesSize")] = QJsonObject{{"w", office::emuToPoints(nx)}, {"h", office::emuToPoints(ny)}};
}

// The places of a notes master or handout master (as fractions of its page) and its background, kept as the presentation's layout when they are not the standard's. Of a master's shapes at
// most kMaxMasterShapes are looked at, and each place is held inside the page and to a least size (core/notesmaster sanitizedPlace). Reads the handout's extension of our own too.
constexpr qint64 kMaxMasterEmu = qint64(1) << 40;

bool placeOf(const QDomElement &sp, QRectF *out, const QSizeF &page)
{
    const QDomElement xfrm = aChild(pChild(sp, "spPr"), "xfrm");
    if (xfrm.isNull() || page.width() <= 0 || page.height() <= 0) return false;
    const QDomElement off = aChild(xfrm, "off"), ext = aChild(xfrm, "ext");
    if (off.isNull() || ext.isNull()) return false;
    bool ok[4] = {false, false, false, false};
    const qint64 x = office::parseInt(office::attr(off, QStringLiteral("x")), 0, &ok[0]), y = office::parseInt(office::attr(off, QStringLiteral("y")), 0, &ok[1]);
    const qint64 cx = office::parseInt(office::attr(ext, QStringLiteral("cx")), 0, &ok[2]), cy = office::parseInt(office::attr(ext, QStringLiteral("cy")), 0, &ok[3]);
    if (!ok[0] || !ok[1] || !ok[2] || !ok[3] || std::abs(x) > kMaxMasterEmu || std::abs(y) > kMaxMasterEmu || cx <= 0 || cy <= 0 || cx > kMaxMasterEmu || cy > kMaxMasterEmu) return false;
    const double w = page.width() * 12700.0, h = page.height() * 12700.0;
    *out = QRectF(x / w, y / h, cx / w, cy / h);
    return true;
}

QColor masterBackground(const QDomElement &root)
{
    const QDomElement fill = aChild(pChild(pChild(pChild(root, "cSld"), "bg"), "bgPr"), "solidFill");
    const QDomElement rgb = aChild(fill, "srgbClr");
    const QColor c(QLatin1Char('#') + office::attr(rgb, QStringLiteral("val")));
    return rgb.isNull() || !c.isValid() ? QColor() : c;
}

// The notes master's text styles: of each level of the notes style, the size, the font named, the color given as RGB, the bullet character, and the indent that the standard's (12 points, the theme's font and color,
// half an inch a level) is not; a value past what a page holds is bounded, and a theme color or theme font is kept for showing (the file's own reference stays when a level changes). A level that is the standard's is left out, so a file with the standard's has none.
QVector<NotesLevel> readNotesLevels(const QDomElement &root, const office::Theme &theme, const office::ColorMap &map)
{
    QVector<NotesLevel> out;
    const QDomElement style = pChild(root, "notesStyle");
    for (int i = 0; i < kNotesLevels && !style.isNull(); ++i) {
        const QDomElement lvl = aChild(style, QStringLiteral("lvl%1pPr").arg(i + 1).toLatin1().constData()), run = aChild(lvl, "defRPr");
        NotesLevel l;
        const double size = office::parseInt(office::attr(run, QStringLiteral("sz"))) / 100.0;
        if (size > 0 && std::abs(std::clamp(size, 1.0, 400.0) - 12) > 0.005) l.size = std::clamp(size, 1.0, 400.0);   // (one a page cannot hold is bounded here, and stays as it is in the file)
        const QString face = office::attr(aChild(run, "latin"), QStringLiteral("typeface"));
        if (!face.isEmpty() && !face.startsWith(QLatin1Char('+'))) l.family = face.left(255);
        else if (face.startsWith(QLatin1String("+mj"))) l.themeFont = QStringLiteral("major");   // (the body font, "+mn", is the standard's)
        const QDomElement fill = aChild(run, "solidFill");
        if (const QColor c(QLatin1Char('#') + office::attr(aChild(fill, "srgbClr"), QStringLiteral("val"))); c.isValid()) {
            l.color = c;
        } else if (!aChild(fill, "schemeClr").isNull()) {
            // (a color of the theme, as a slide's text has it read; the standard's own text color is not one a level has)
            const office::Theme::Color slot = map.tx1;
            const QColor shown = office::readColor(fill, theme, map), text = slot >= 0 && slot < 12 ? theme.colors[slot] : QColor();
            if (shown.isValid() && (!text.isValid() || shown.rgb() != text.rgb())) {
                l.themeColor = shown;
                // (the reference as the file has it, to be written again where the file's own style is not kept)
                const QDomElement ref = aChild(fill, "schemeClr");
                QString text2 = office::attr(ref, QStringLiteral("val"));
                for (QDomElement t = ref.firstChildElement(); !t.isNull(); t = t.nextSiblingElement()) {
                    text2 += QLatin1Char('|') + t.localName();
                    if (t.hasAttribute(QStringLiteral("val"))) text2 += QLatin1Char('=') + t.attribute(QStringLiteral("val"));
                }
                l.themeColorRef = cleanThemeColorRef(text2);
            }
        }
        if (const double marL = office::emuToPoints(office::parseInt(office::attr(lvl, QStringLiteral("marL")))); lvl.hasAttribute(QStringLiteral("marL")) && std::abs(std::clamp(marL, 0.0, 2000.0) - 36.0 * i) > 0.005)
            l.indent = std::clamp(marL, 0.0, 2000.0);
        // (the character and its font: a symbol font's character is not the one it looks like; a picture is not a character)
        if (const QString ch = cleanBullet(office::attr(aChild(lvl, "buChar"), QStringLiteral("char"))); !ch.isEmpty() && aChild(lvl, "buNone").isNull()) {
            const QString font = office::attr(aChild(lvl, "buFont"), QStringLiteral("typeface"));
            l.bullet = ch;
            if (!font.isEmpty() && font != QLatin1String("Arial") && !font.startsWith(QLatin1Char('+'))) l.bulletFont = font.left(255);   // (Arial is what a level has with no font of its own)
        } else if (aChild(lvl, "buNone").isNull()) {
            // (an automatic number: its scheme and first number; a picture bullet is only known to be there, the file's own stays as it is)
            if (const QDomElement num = aChild(lvl, "buAutoNum"); !num.isNull()) {
                const QString type = office::attr(num, QStringLiteral("type"));
                l.numbering = (type.isEmpty() ? QStringLiteral("arabicPeriod") : type).left(kNotesNumberingLength);
                l.numberStart = int(std::clamp<qint64>(office::parseInt(office::attr(num, QStringLiteral("startAt")), 1), 1, 32767));
            } else if (!aChild(lvl, "buBlip").isNull()) {
                l.pictureBullet = true;
            }
        }
        out.append(l);
    }
    while (!out.isEmpty() && !out.last().isSet()) out.removeLast();
    return out;
}

void readMasterLayout(const QDomElement &root, bool notes, Document &doc, const office::Theme &theme, const office::ColorMap &map)
{
    const QJsonObject size = doc.appData.value(QStringLiteral("notesSize")).toObject();
    const QSizeF page(size.value(QStringLiteral("w")).toDouble(540), size.value(QStringLiteral("h")).toDouble(720));
    NotesMaster nm = standardNotesMaster(doc.pageSize());
    HandoutMaster hm = standardHandoutMaster();
    const NotesMaster notesStandard = nm;
    const HandoutMaster handoutStandard = hm;
    int seen = 0;
    for (const QDomElement &sp : office::children(pChild(pChild(root, "cSld"), "spTree"), office::ns::P, QStringLiteral("sp"))) {
        if (seen >= kMaxMasterShapes) break;
        ++seen;
        g_work.masterShapesRead = std::max<qint64>(g_work.masterShapesRead, seen);
        PhRef ph;
        QRectF r;
        if (!placeholderOf(sp, &ph)) continue;
        if (notes && ph.type == QLatin1String("sldImg")) nm.frame = aChild(aChild(pChild(sp, "spPr"), "ln"), "noFill").isNull();   // (no line element: the frame printing always had)
        if (!placeOf(sp, &r, page)) continue;
        if (ph.type == QLatin1String("hdr")) (notes ? nm.header : hm.header) = sanitizedPlace(r, notes ? nm.header : hm.header);
        else if (ph.type == QLatin1String("dt")) (notes ? nm.date : hm.date) = sanitizedPlace(r, notes ? nm.date : hm.date);
        else if (ph.type == QLatin1String("ftr")) (notes ? nm.footer : hm.footer) = sanitizedPlace(r, notes ? nm.footer : hm.footer);
        else if (ph.type == QLatin1String("sldNum")) (notes ? nm.number : hm.number) = sanitizedPlace(r, notes ? nm.number : hm.number);
        else if (notes && ph.type == QLatin1String("sldImg")) nm.slideImage = sanitizedPlace(r, nm.slideImage);
        else if (notes && ph.type == QLatin1String("body")) nm.body = sanitizedPlace(r, nm.body);
    }
    const QColor background = masterBackground(root);
    if (notes) {
        nm.background = background;
        nm.levels = readNotesLevels(root, theme, map);
        // (the layout printing has is kept unless this one differs from the standard's)
        bool same = !background.isValid() && nm.levels.isEmpty() && nm.frame;
        for (NotesPart p : {NotesPart::SlideImage, NotesPart::Body, NotesPart::Header, NotesPart::Date, NotesPart::Footer, NotesPart::Number})
            same = same && nearly(nm.part(p), notesStandard.part(p));
        keepMasterLayout(doc, PrintedPages::Notes, notesMasterJson(nm), page, doc.pageSize());   // (to see later what the person changed)
        if (!same) setNotesMaster(doc, nm);
        return;
    }
    hm.background = background;
    // Our own extension: whether the handouts lie across, and where their slides go.
    for (const QDomElement &list : office::children(root, office::ns::P, QStringLiteral("extLst")))
        for (const QDomElement &ext : office::children(list, office::ns::P, QStringLiteral("ext"))) {
            const QDomElement h = office::child(ext, QStringLiteral("http://jeffoffice.com/ns/deck"), QStringLiteral("handout"));
            if (h.isNull()) continue;
            hm.landscape = office::parseBool(office::attr(h, QStringLiteral("landscape")), false);
            const QStringList v = office::attr(h, QStringLiteral("area")).split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (v.size() == 4) hm.area = sanitizedPlace(QRectF(v[0].toDouble(), v[1].toDouble(), v[2].toDouble(), v[3].toDouble()), hm.area);
        }
    bool same = !background.isValid() && !hm.landscape && nearly(hm.area, handoutStandard.area, 1e-5);
    for (HandoutPart p : {HandoutPart::Header, HandoutPart::Date, HandoutPart::Footer, HandoutPart::Number}) same = same && nearly(hm.part(p), handoutStandard.part(p));
    // (the layout the file had, to see later what the person changed)
    keepMasterLayout(doc, PrintedPages::Handouts, handoutMasterJson(hm), page, doc.pageSize());
    if (!same) {
        HandoutMaster layout = hm;
        layout.perPage = handoutMasterOf(doc, page).perPage;
        setHandoutMaster(doc, layout);
    }
}

// Whether every link an element names (r:id, r:embed, and so on), or anything in it names, is one of `ids`.
bool linksAreThere(const QDomElement &e, const QSet<QString> &ids)
{
    const QDomNamedNodeMap attrs = e.attributes();
    for (int i = 0; i < attrs.length(); ++i) {
        const QDomAttr a = attrs.item(i).toAttr();
        if (office::sameNamespace(a.namespaceURI(), office::ns::R) && !a.value().isEmpty() && !ids.contains(a.value())) return false;
    }
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (!linksAreThere(c, ids)) return false;
    return true;
}

// The header and footer of the notes pages and handouts: the hf element of the notes master and of the handout master, and the text in their header, footer, and date places. A master
// with no hf element says nothing (the program's own choice stays).
void Importer::readPrintHeaderFooter(const QString &mainPart)
{
    struct Kind {
        const char *relationship, *root;
        PrintedPages pages;
    };
    // The links of a master and the parts they lead to (its theme and pictures), with the parts those lead to, kept with it: up to 20 MB and 200 parts, and only when every one is there
    // and names no link it has not (a master without its parts would be a damaged file).
    auto keepParts = [&](const QString &master, PrintedPages pages) {
        QJsonArray links;
        QJsonObject parts;
        QStringList wanted;
        qint64 total = 0;
        bool whole = true;
        auto linksOf = [&](const QString &part) {
            QJsonArray rels;
            QSet<QString> ids;
            for (const office::Relationship &r : m_pkg.relationships(part)) {
                ids.insert(r.id);
                rels.append(QJsonObject{{QStringLiteral("id"), r.id}, {QStringLiteral("type"), r.type}, {QStringLiteral("target"), r.target}, {QStringLiteral("external"), r.external}});
                if (!r.external) wanted << r.target;
            }
            const QString type = m_pkg.contentType(part);
            if (whole && type.startsWith(QLatin1String("application/")) && type.endsWith(QLatin1String("xml"))) {
                whole = partLinksAreThere(m_pkg.part(part), ids);
            }
            return rels;
        };
        links = linksOf(master);
        while (!wanted.isEmpty()) {
            const QString name = wanted.takeFirst();
            if (parts.contains(name)) continue;
            if (!m_pkg.hasPart(name) || parts.size() >= 200) return false;
            total += std::max<qint64>(m_pkg.partSize(name), 0);
            if (total > (qint64(20) << 20)) return false;
            parts.insert(name, QJsonObject{{QStringLiteral("type"), m_pkg.contentType(name)}, {QStringLiteral("data"), QString::fromLatin1(m_pkg.part(name).toBase64())}, {QStringLiteral("rels"), linksOf(name)}});
        }
        if (!whole) return false;
        // (a theme that is the presentation's own, to the byte, is not one the master was given: it follows the presentation's when that is changed)
        auto themeOf = [&](const QString &part) {
            const QVector<office::Relationship> themes = m_pkg.relationshipsOfType(part, QStringLiteral("/theme"));
            return themes.isEmpty() || themes[0].external ? QString() : themes[0].target;
        };
        const QVector<office::Relationship> slideMasters = m_pkg.relationshipsOfType(mainPart, QStringLiteral("/slideMaster"));
        const QString theme = themeOf(master), deckTheme = slideMasters.isEmpty() || slideMasters[0].external ? QString() : themeOf(slideMasters[0].target);
        const bool same = !theme.isEmpty() && !deckTheme.isEmpty() && m_pkg.relationships(theme).isEmpty() && m_pkg.part(theme) == m_pkg.part(deckTheme);
        keepMasterParts(m_doc, pages, QJsonObject{{QStringLiteral("links"), links}, {QStringLiteral("parts"), parts}, {QStringLiteral("deckTheme"), same}});
        return true;
    };
    for (const Kind &kind : {Kind{"/notesMaster", "notesMaster", PrintedPages::Notes}, Kind{"/handoutMaster", "handoutMaster", PrintedPages::Handouts}}) {
        const QVector<office::Relationship> masters = m_pkg.relationshipsOfType(mainPart, QLatin1String(kind.relationship));
        if (masters.isEmpty() || masters[0].external) continue;
        QDomDocument &dom = newDom();
        QDomElement root;
        QString why;
        if (!parsePart(masters[0].target, QLatin1String(kind.root), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why)) continue;
        // (the colors of a notes style are the notes master's own theme's, as a slide's text has its master's)
        office::Theme masterTheme = office::defaultTheme();
        if (const QVector<office::Relationship> themes = m_pkg.relationshipsOfType(masters[0].target, QStringLiteral("/theme")); !themes.isEmpty() && !themes[0].external)
            if (const std::shared_ptr<const ThemeCtx> found = themeOf(themes[0].target); found->ok) masterTheme = found->theme;
        readMasterLayout(root, kind.pages == PrintedPages::Notes, m_doc, masterTheme, office::readColorMap(pChild(root, "clrMap")));
        const QDomElement hf = pChild(root, "hf");
        // (the master the file has is kept as it is, to be written back as it was)
        const bool keep = m_pkg.partSize(masters[0].target) <= (qint64(4) << 20) && keepParts(masters[0].target, kind.pages);
        if (!keep)
            note(kind.pages == PrintedPages::Notes
                     ? QCoreApplication::translate("PptxImport", "The notes master of the file is too large to keep, or a part of it is missing. Only its places, its background color, and the words of its header, footer, and date are read.")
                     : QCoreApplication::translate("PptxImport", "The handout master of the file is too large to keep, or a part of it is missing. Only its places, its background color, and the words of its header, footer, and date are read."));
        if (hf.isNull()) {
            if (keep) keepMaster(m_doc, kind.pages, m_pkg.part(masters[0].target), nullptr);
            if (kind.pages == PrintedPages::Handouts) continue;   // (kept whole, or too big to keep)
        }
        PrintHeaderFooter out;
        out.header = office::parseBool(office::attr(hf, QStringLiteral("hdr")), true);
        out.footer = office::parseBool(office::attr(hf, QStringLiteral("ftr")), true);
        out.date = office::parseBool(office::attr(hf, QStringLiteral("dt")), true);
        out.pageNumber = office::parseBool(office::attr(hf, QStringLiteral("sldNum")), true);
        for (const QDomElement &sp : office::children(pChild(pChild(root, "cSld"), "spTree"), office::ns::P, QStringLiteral("sp"))) {
            PhRef ph;
            if (!placeholderOf(sp, &ph) || !(ph.type == QLatin1String("hdr") || ph.type == QLatin1String("ftr") || ph.type == QLatin1String("dt"))) continue;
            // (the typed text of the place; a field stands for the program's own date)
            QString text;
            for (const QDomElement &p : office::children(pChild(sp, "txBody"), office::ns::A, QStringLiteral("p")))
                for (QDomElement run = p.firstChildElement(); !run.isNull(); run = run.nextSiblingElement())
                    if (run.localName() == QLatin1String("r")) text += aChild(run, "t").text();
            if (ph.type == QLatin1String("hdr")) out.headerText = text;
            else if (ph.type == QLatin1String("ftr")) out.footerText = text;
            else out.dateText = text;
        }
        if (hf.isNull()) {   // (the words typed in a notes master are there to be printed when one is turned on; with no hf element they are no choice of what to print)
            if (!out.headerText.isEmpty() || !out.footerText.isEmpty() || !out.dateText.isEmpty()) keepNotesMasterTexts(m_doc, out);
            continue;
        }
        setPrintHeaderFooter(m_doc, kind.pages, out);
        if (keep) keepMaster(m_doc, kind.pages, m_pkg.part(masters[0].target), &out);
    }
}

// The sections the presentation lists in its extensions, each with the slides it names: kept as how many slides each holds, in slide order. A slide
// that none names joins the section before it, and those before the first section's slides are a "Default Section" made for them; a section can't
// come before an earlier one's slides.
void Importer::readSections(const QDomElement &presentation, const QHash<qint64, int> &pageOfSlideId)
{
    QDomElement list;
    for (const QDomElement &ext : office::children(pChild(presentation, "extLst"), office::ns::P, QStringLiteral("ext")))
        if (office::attr(ext, QStringLiteral("uri")).compare(kSectionExt, Qt::CaseInsensitive) == 0) {
            list = office::child(ext, kSectionNs, QStringLiteral("sectionLst"));
            break;
        }
    QVector<Section> sections;
    QVector<int> sectionOfPage(int(m_doc.pages.size()), -1);
    for (const QDomElement &s : office::children(list, kSectionNs, QStringLiteral("section"))) {
        QString id = office::attr(s, QStringLiteral("id")), name = office::attr(s, QStringLiteral("name"));
        sections << Section{id.isEmpty() ? newSectionId() : id, name.isEmpty() ? untitledSectionName() : name, 0};
        for (const QDomElement &slide : office::children(office::child(s, kSectionNs, QStringLiteral("sldIdLst")), kSectionNs, QStringLiteral("sldId"))) {
            const int page = pageOfSlideId.value(office::parseInt(office::attr(slide, QStringLiteral("id")), -1), -1);
            if (page >= 0 && sectionOfPage[page] < 0) sectionOfPage[page] = int(sections.size()) - 1;
        }
    }
    if (sections.isEmpty()) return;
    if (!sectionOfPage.isEmpty() && sectionOfPage.first() < 0) {
        sections.prepend(Section{newSectionId(), defaultSectionName(), 0});
        for (int &section : sectionOfPage)
            if (section >= 0) ++section;
    }
    int current = 0;
    for (int section : std::as_const(sectionOfPage)) {
        current = std::max(current, section);
        sections[current].count++;
    }
    setSections(m_doc, sections);
}

// The custom slide shows, and the slide show's settings from the presentation properties (ppt/presProps.xml).
void Importer::readShowSettings(const QDomElement &presentation, const QHash<QString, int> &pageOfRel)
{
    QStringList notes;
    readCustomShows(presentation, pageOfRel, m_doc, &notes);
    const QVector<office::Relationship> rels = m_pkg.relationshipsOfType(m_mainPart, QStringLiteral("/presProps"));
    if (!rels.isEmpty() && !rels[0].external) {
        QDomDocument &dom = newDom();
        QDomElement root;
        QString why;
        if (parsePart(rels[0].target, QStringLiteral("presentationPr"), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why))
            readShowProperties(root, m_masters.empty() ? office::defaultTheme() : m_masters.front()->theme, [](const QDomElement &e) { return standaloneXml(e); }, m_doc, &notes);
        else
            notes << QCoreApplication::translate("PptxImport", "The slide show settings can't be read (%1), so the defaults are used.").arg(why);
    }
    for (const QString &text : std::as_const(notes)) note(text);
}

// The grid and the guides, from the view properties (ppt/viewProps.xml).
void Importer::readViewSettings()
{
    const QVector<office::Relationship> rels = m_pkg.relationshipsOfType(m_mainPart, QStringLiteral("/viewProps"));
    if (rels.isEmpty() || rels[0].external) return;
    QDomDocument &dom = newDom();
    QDomElement root;
    QString why;
    if (parsePart(rels[0].target, QStringLiteral("viewPr"), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why)) readViewProperties(root, m_doc);
}

PhList Importer::placeholdersIn(const QDomElement &tree)
{
    QVector<PhRef> out;
    for (QDomElement c = tree.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        PhRef ph;
        if (isOneOf(c.localName(), {"sp", "pic", "graphicFrame"}) && placeholderOf(c, &ph)) out << ph;
    }
    return PhList(std::move(out));
}

QDomElement Importer::textStyleFor(const MasterCtx &m, const QString &type) const
{
    if (type == QLatin1String("title") || type == QLatin1String("ctrTitle")) return m.titleStyle;
    if (family(type, true) == QLatin1String("body")) return m.bodyStyle;
    return m.otherStyle;
}

// A theme part, read the first time a master names it and shared by every master that does.
std::shared_ptr<const Importer::ThemeCtx> Importer::themeOf(const QString &part)
{
    const QString key = part.toLower();
    if (const std::shared_ptr<const ThemeCtx> known = m_themes.value(key)) return known;
    auto t = std::make_shared<ThemeCtx>();
    t->theme = office::defaultTheme();
    const QByteArray bytes = m_pkg.part(part);
    if (bytes.size() > kMaxThemeBytes) {
        t->why = QCoreApplication::translate("PptxImport", "it is larger than %1 KB").arg(kMaxThemeBytes >> 10);
    } else {
        QDomDocument &dom = newDom();
        office::Theme theme;
        if (office::readTheme(bytes, &theme, &t->why) && office::parseXml(bytes, &dom, &t->why)) {
            t->theme = theme;
            t->formats = aChild(aChild(dom.documentElement(), "themeElements"), "fmtScheme");
            t->base64 = QString::fromLatin1(bytes.toBase64());
            t->ok = true;
        }
    }
    m_themes.insert(key, t);
    return t;
}

Importer::MasterCtx *Importer::readMaster(const QString &part)
{
    QDomDocument &dom = newDom();
    QDomElement root;
    QString why;
    if (!parsePart(part, QStringLiteral("sldMaster"), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why)) {
        note(QCoreApplication::translate("PptxImport", "The slide master %1 was left out: %2").arg(shortName(part), why));
        return nullptr;
    }
    auto m = std::make_unique<MasterCtx>();
    m->part = part;
    m->theme = office::defaultTheme();
    const QVector<office::Relationship> themes = m_pkg.relationshipsOfType(part, QStringLiteral("/theme"));
    QString themeBase64;   // the theme part, as the master keeps it; empty if it has none that can be read
    if (themes.isEmpty() || themes[0].external) {
        note(QCoreApplication::translate("PptxImport", "The slide master %1 has no theme, so JeffDeck's colors and fonts stand in.").arg(shortName(part)));
    } else if (const std::shared_ptr<const ThemeCtx> theme = themeOf(themes[0].target); !theme->ok) {
        note(QCoreApplication::translate("PptxImport", "The theme of slide master %1 can't be read (%2), so JeffDeck's colors and fonts stand in.").arg(shortName(part), theme->why));
    } else {
        m->theme = theme->theme;
        m->formats = theme->formats;
        m->themePart = themes[0].target;
        themeBase64 = theme->base64;
    }
    m->colors = office::readColorMap(pChild(root, "clrMap"));
    const QDomElement styles = pChild(root, "txStyles");
    m->titleStyle = pChild(styles, "titleStyle");
    m->bodyStyle = pChild(styles, "bodyStyle");
    m->otherStyle = pChild(styles, "otherStyle");

    const int n = int(m_masters.size()) + 1;
    auto page = std::make_shared<MasterPage>();
    page->id = QStringLiteral("SM%1").arg(n);
    const QDomElement cSld = pChild(root, "cSld");
    page->name = office::attr(cSld, QStringLiteral("name"));
    if (page->name.isEmpty()) page->name = m->theme.name.isEmpty() ? QCoreApplication::translate("PptxImport", "Slide Master") : QCoreApplication::translate("PptxImport", "%1 Slide Master").arg(m->theme.name);
    page->abbr = n == 1 ? QStringLiteral("SM") : QStringLiteral("SM%1").arg(n);
    page->props[QStringLiteral("kind")] = QStringLiteral("master");
    if (!office::parseBool(office::attr(root, QStringLiteral("preserve")), true)) page->props[QStringLiteral("preserve")] = false;
    if (n > 1 && !themeBase64.isEmpty()) page->props[QStringLiteral("themeXml")] = themeBase64;
    m->page = page;

    Scope sc;
    sc.kind = Kind::Master;
    sc.page = page.get();
    sc.master = m.get();
    sc.ctx = contextFor(*m, m->colors, part);
    keepBackground(*page, pChild(cSld, "bg"), sc.ctx);
    sc.ctx.background = page->background;
    const QDomElement tree = pChild(cSld, "spTree");
    m->placeholders = placeholdersIn(tree);
    readPageTree(tree, sc);

    MasterCtx *raw = m.get();
    m_masters.push_back(std::move(m));
    m_doc.masters << page;
    if (m_masters.size() == 1) {
        // The first master's theme is the presentation's.
        DeckTheme t = defaultTheme();
        t.name = raw->theme.name.isEmpty() ? QCoreApplication::translate("PptxImport", "Theme") : raw->theme.name;
        for (int i = 0; i < 12; ++i) t.colors[i] = raw->theme.colors[i];
        if (!raw->theme.majorLatin.isEmpty()) t.headingFont = raw->theme.majorLatin;
        if (!raw->theme.minorLatin.isEmpty()) t.bodyFont = raw->theme.minorLatin;
        setTheme(m_doc, t);
        m_doc.fonts = {t.name, t.headingFont, t.bodyFont};
        if (!themeBase64.isEmpty()) m_doc.appData[QStringLiteral("themeXml")] = themeBase64;
    }

    // Its layouts, in the order it lists them, right after it.
    for (const QDomElement &id : office::children(pChild(root, "sldLayoutIdLst"), office::ns::P, QStringLiteral("sldLayoutId"))) {
        const office::Relationship rel = m_pkg.relationship(part, office::attrNs(id, office::ns::R, QStringLiteral("id")));
        if (rel.id.isEmpty() || rel.external) continue;
        readLayout(rel.target, *raw);
    }
    return raw;
}

Importer::LayoutCtx *Importer::readLayout(const QString &part, MasterCtx &master)
{
    const QString key = part.toLower();
    if (m_layoutByPart.contains(key)) return m_layoutByPart.value(key);
    if (m_layoutCount >= kMaxLayouts) {
        if (!m_layoutLimitSaid) note(QCoreApplication::translate("PptxImport", "Only the first %1 layouts are read.").arg(kMaxLayouts));
        m_layoutLimitSaid = true;
        return nullptr;
    }
    m_layoutByPart.insert(key, nullptr);
    QDomDocument &dom = newDom();
    QDomElement root;
    QString why;
    if (!parsePart(part, QStringLiteral("sldLayout"), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why)) {
        note(QCoreApplication::translate("PptxImport", "The layout %1 was left out: %2").arg(shortName(part), why));
        return nullptr;
    }
    // A layout stands on the master that lists it, unless its own link names another that was read.
    MasterCtx *base = &master;
    const QVector<office::Relationship> own = m_pkg.relationshipsOfType(part, QStringLiteral("/slideMaster"));
    if (!own.isEmpty())
        for (const auto &m : m_masters)
            if (m->part.compare(own[0].target, Qt::CaseInsensitive) == 0) base = m.get();

    auto l = std::make_unique<LayoutCtx>();
    l->part = part;
    l->master = base;
    l->colors = colorsOf(pChild(root, "clrMapOvr"), base->colors);
    const int n = ++m_layoutCount;
    auto page = std::make_shared<MasterPage>();
    page->id = QStringLiteral("L%1").arg(n);
    const QDomElement cSld = pChild(root, "cSld");
    page->name = office::attr(cSld, QStringLiteral("name"));
    if (page->name.isEmpty()) page->name = QCoreApplication::translate("PptxImport", "Layout %1").arg(n);
    page->abbr = QString::number(n);
    page->baseId = base->page->id;
    page->showMasterItems = office::parseBool(office::attr(root, QStringLiteral("showMasterSp")), true);
    page->props[QStringLiteral("kind")] = QStringLiteral("layout");
    if (!office::parseBool(office::attr(root, QStringLiteral("preserve")), true)) page->props[QStringLiteral("preserve")] = false;
    page->props[QStringLiteral("type")] = office::attr(root, QStringLiteral("type"), QStringLiteral("cust"));
    l->page = page;

    Scope sc;
    sc.kind = Kind::Layout;
    sc.page = page.get();
    sc.master = base;
    sc.ctx = contextFor(*base, l->colors, part);
    keepBackground(*page, pChild(cSld, "bg"), sc.ctx);
    sc.ctx.background = !page->background.isNone() ? page->background : base->page->background;
    const QDomElement tree = pChild(cSld, "spTree");
    l->placeholders = placeholdersIn(tree);
    readPageTree(tree, sc);

    LayoutCtx *raw = l.get();
    m_layouts.push_back(std::move(l));
    m_layoutByPart.insert(key, raw);
    m_doc.masters << page;
    return raw;
}

void Importer::readPageTree(const QDomElement &tree, Scope &sc)
{
    using B = office::DrawingBudget;
    const qint64 caps[B::KindCount] = {pptxLimits().pageObjects, pptxLimits().pageStories, pptxLimits().pageCells, pptxLimits().pageParagraphs, pptxLimits().pageRuns, pptxLimits().pageLetters};
    // The page reads from the smaller of what the file has left and what a page may keep; the file pays for what the page took.
    qint64 fileLeft[B::KindCount], given[B::KindCount];
    bool fileRanOut[B::KindCount];
    for (int k = 0; k < B::KindCount; ++k) {
        fileLeft[k] = m_budget.left[k];
        fileRanOut[k] = m_budget.ranOut[k];
        given[k] = std::min(fileLeft[k], caps[k]);
        m_budget.left[k] = given[k];
        m_budget.ranOut[k] = false;
    }
    readTree(tree, sc);
    office::joinConnectors(sc.page->items);
    for (int k = 0; k < B::KindCount; ++k) {
        if (m_budget.ranOut[k]) {
            if (caps[k] < fileLeft[k]) m_pageFull = true;
            else fileRanOut[k] = true;
        }
        m_budget.left[k] = fileLeft[k] - (given[k] - m_budget.left[k]);
        m_budget.ranOut[k] = fileRanOut[k];
    }
}

void Importer::readTree(const QDomElement &tree, Scope &sc)
{
    for (QDomElement c = tree.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        // Past the file's objects, what is left of the tree has nothing to read.
        if (m_budget.left[office::DrawingBudget::Objects] <= 0 && isOneOf(c.localName(), {"sp", "pic", "grpSp", "cxnSp", "graphicFrame", "contentPart", "AlternateContent"})) {
            m_budget.ranOut[office::DrawingBudget::Objects] = true;
            break;
        }
        readChild(c, sc);
    }
    if (!sc.unread.isEmpty()) sc.page->props[QStringLiteral("unread")] = sc.unread;
    if (!sc.charts.isEmpty()) sc.page->props[QStringLiteral("charts")] = sc.charts;
}

void Importer::readChild(const QDomElement &c, Scope &sc)
{
    const QString name = c.localName();
    if (office::isElement(c, kMc, QStringLiteral("AlternateContent"))) {
        readAlternate(c, sc);
    } else if (name == QLatin1String("graphicFrame") || name == QLatin1String("contentPart")) {
        if (!m_budget.take(office::DrawingBudget::Objects)) return;
        if (!readFrameTable(c, sc) && !readFrameChart(c, sc) && !readFrameDiagram(c, sc) && !readFrameObject(c, sc) && !readFramePicture(c, sc)) keepUnread(c, c, sc);
    } else if (isOneOf(name, {"sp", "pic", "grpSp", "cxnSp"})) {
        if (ItemPtr it = readOne(c, sc)) sc.page->items.push_back(it);
    }
}

// Alternatives: what the reader can use of the choices, else a picture in the
// fallback, else the whole is kept as written.
void Importer::readAlternate(const QDomElement &alternate, Scope &sc)
{
    if (!m_budget.take(office::DrawingBudget::Objects)) return;
    if (readEquation(alternate, sc)) return;
    QDomElement fallback, frame;
    bool read = false;
    for (QDomElement alt = alternate.firstChildElement(); !alt.isNull() && !read; alt = alt.nextSiblingElement()) {
        if (office::isElement(alt, kMc, QStringLiteral("Fallback"))) {
            if (fallback.isNull()) fallback = alt;
            continue;
        }
        if (!office::isElement(alt, kMc, QStringLiteral("Choice"))) continue;
        for (QDomElement e = alt.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
            if (isOneOf(e.localName(), {"graphicFrame", "contentPart"})) {
                if (readFrameTable(e, sc) || readFrameChart(e, sc) || readFrameDiagram(e, sc) || readFrameObject(e, sc) || readFramePicture(e, sc)) read = true;
                else if (frame.isNull()) frame = e;
            } else if (isOneOf(e.localName(), {"sp", "pic", "grpSp", "cxnSp"})) {
                read = true;
                if (ItemPtr it = readOne(e, sc)) sc.page->items.push_back(it);
            }
        }
    }
    if (read) return;
    for (QDomElement e = fallback.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        if (e.localName() != QLatin1String("pic")) continue;
        if (ItemPtr it = readOne(e, sc)) {
            sc.page->items.push_back(it);
            read = true;
        }
    }
    if (!read) keepUnread(alternate, frame.isNull() ? alternate : frame, sc);
}

// The table styles part (a:tblStyleLst), read once; null if the presentation has none.
QDomElement Importer::tableStyles()
{
    if (m_tableStylesRead) return m_tableStyles;
    m_tableStylesRead = true;
    const QVector<office::Relationship> rels = m_pkg.relationshipsOfType(m_mainPart, QStringLiteral("/tableStyles"));
    if (rels.isEmpty() || rels[0].external) return m_tableStyles;
    QDomDocument &dom = newDom();
    QString why;
    if (!parsePart(rels[0].target, QStringLiteral("tblStyleLst"), "http://schemas.openxmlformats.org/drawingml/2006/main", &dom, &m_tableStyles, &why)) {
        m_tableStyles = QDomElement();
        note(QCoreApplication::translate("PptxImport", "The table styles of the presentation can't be read (%1), so its tables take the usual style.").arg(why));
    }
    return m_tableStyles;
}

// The number a file gave a frame (0 if it gave none that can be used), which an animation aims at it by.
static int frameNumber(const QDomElement &frame)
{
    const qint64 n = office::parseInt(office::attr(pChild(pChild(frame, "nvGraphicFramePr"), "cNvPr"), QStringLiteral("id")), 0);
    return n > 0 && n <= INT_MAX ? int(n) : 0;
}

// A frame that holds a table: the table, in the place of the frame.
bool Importer::readFrameTable(const QDomElement &frame, Scope &sc)
{
    if (!office::isTableFrame(frame)) return false;
    office::TextStyleStack styles;
    if (!m_defaultStyle.isNull()) styles << m_defaultStyle;
    ItemPtr it = office::readTable(frame, sc.ctx, styles, tableStyles());
    if (!it) return false;
    fitRows(static_cast<TableItem &>(*it));
    it->sourceId = frameNumber(frame);
    PhRef ph;
    if (placeholderOf(frame, &ph)) it->role = roleOf(ph);
    sc.page->items.push_back(it);
    return true;
}

// The height a row has in the file is the least it can be: it grows to hold the
// text of its cells (as Editor::fitTableRows does as text is typed), and the
// table with it. Cells that span rows, or turn their text, don't make it grow.
void Importer::fitRows(TableItem &t)
{
    if (!t.growToFit) return;
    LayoutEnv env = Renderer::layoutEnv(m_doc);
    bool grew = false;
    for (int r = 0; r < t.rows; ++r) {
        double need = 0;
        for (int c = 0; c < t.cols; ++c) {
            const TableCell &cell = t.cell(r, c);
            const QTextDocument *story = cell.covered || cell.rowSpan > 1 || cell.vertical || cell.divided() ? nullptr : m_doc.storyDoc(cell.storyId);
            if (!story) continue;
            FrameSpec spec;
            spec.size = QSizeF(t.cellRect(r, c).width(), 1e5);
            spec.insets = cell.margins;
            spec.hyphenate = cell.hyphenate;
            spec.hyphenZone = cell.hyphenZone;
            StoryLayout layout;
            layout.build(story, {spec}, env);
            need = std::max(need, layout.usedHeight(0));
        }
        if (need > t.rowH[r]) {
            t.rowH[r] = need;
            grew = true;
        }
    }
    if (grew) t.syncRect();
}

// What a drawing of a part looks like where it is drawn: the part and the size, the theme's colors and fonts, and how the slide maps the colors.
QString Importer::drawingLook(const Scope &sc, const QString &part, const QRectF &rect) const
{
    QString look = part.toLower() + QLatin1Char('|') + QString::number(rect.width()) + QLatin1Char('x') + QString::number(rect.height());
    for (const QColor &c : sc.ctx.theme.colors) look += QLatin1Char('|') + c.name(QColor::HexArgb);
    look += QLatin1Char('|') + sc.ctx.theme.majorLatin + QLatin1Char('|') + sc.ctx.theme.minorLatin + QLatin1Char('|') + sc.ctx.themePart.toLower();
    const office::ColorMap &map = sc.ctx.colors;
    for (const auto slot : {map.bg1, map.tx1, map.bg2, map.tx2, map.accent[0], map.accent[1], map.accent[2], map.accent[3], map.accent[4], map.accent[5], map.hlink, map.folHlink})
        look += QLatin1Char('|') + QString::number(int(slot));
    return look;
}

// A frame that holds a chart: a picture of it (drawn from the numbers the chart part stores) in the frame's place. The parts of the chart, and the
// frame as written, are kept in the page's "charts" with the picture's id, so saving writes the chart itself again.
bool Importer::readFrameChart(const QDomElement &frame, Scope &sc)
{
    if (!office::isChartFrame(frame)) return false;
    const office::Relationship rel = m_pkg.relationship(sc.ctx.part, office::chartFrameRelId(frame));
    if (rel.id.isEmpty() || rel.external || !m_pkg.hasPart(rel.target)) return false;
    const QDomElement cNvPr = pChild(pChild(frame, "nvGraphicFramePr"), "cNvPr");
    const QDomElement xfrm = pChild(frame, "xfrm"), off = aChild(xfrm, "off"), ext = aChild(xfrm, "ext");
    auto points = [](const QDomElement &e, const char *name) { return office::emuToPoints(office::parseInt(office::attr(e, QLatin1String(name)))); };
    // A frame is no larger than a slide can be (a chart is drawn that large, not as large as a file says it is).
    const QRectF rect(points(off, "x"), points(off, "y"), std::clamp(points(ext, "cx"), 0.0, office::kChartMaxSide), std::clamp(points(ext, "cy"), 0.0, office::kChartMaxSide));
    if (rect.width() < 1 || rect.height() < 1) return false;
    // A chart that many frames show is read once, and drawn once for each size and look, for only so many sizes.
    const QString look = drawingLook(sc, rel.target, rect);
    auto drawn = m_chartDrawings.constFind(look);
    if (drawn == m_chartDrawings.cend()) {
        const QString whole = drawingLook(sc, rel.target, QRectF());
        QVector<QPair<QSizeF, ChartDrawing>> &sizes = m_chartSizes[whole];
        ChartDrawing d;
        if (sizes.size() >= kMaxChartSizes || (!sizes.isEmpty() && sizes.first().second.imageId.isEmpty())) {
            // The drawing nearest in shape (a part that couldn't be drawn once can't be at all).
            double best = -1;
            for (const auto &have : std::as_const(sizes)) {
                if (have.second.imageId.isEmpty() && !sizes.first().second.imageId.isEmpty()) continue;
                const double apart = std::abs(std::log(have.first.width() / have.first.height()) - std::log(rect.width() / rect.height()));
                if (best < 0 || apart < best) best = apart, d = have.second;
            }
        } else {
            if (m_chartsDrawn >= kMaxChartDrawings) {
                m_chartsRanOut = true;
                return false;
            }
            ++m_chartsDrawn;
            ChartRead once;
            const ChartRead *read = nullptr;
            if (const auto kept = m_chartReads.constFind(whole); kept != m_chartReads.cend()) {
                read = &*kept;
            } else {
                const QByteArray bytes = m_pkg.part(rel.target);
                ++g_work.chartPartsParsed;
                once.ok = office::readChart(bytes, sc.ctx.theme, sc.ctx.colors, &once.chart);
                if (m_chartReadBytes + bytes.size() > kMaxChartReadBytes) {
                    read = &once;   // too much held already: this one is drawn and let go
                } else {
                    m_chartReadBytes += bytes.size();
                    read = &*m_chartReads.insert(whole, std::move(once));
                }
            }
            if (read->ok) {
                d.imageId = addImage(office::chartSvg(read->chart, rect.size(), &d.coarser), QStringLiteral("svg"));
                d.pointsLeftOut = read->chart.pointsLeftOut;
            }
            sizes.append({rect.size(), d});
        }
        drawn = m_chartDrawings.insert(look, d);
    }
    if (drawn->imageId.isEmpty()) return false;

    auto pic = std::make_shared<PictureItem>();
    pic->name = office::attr(cNvPr, QStringLiteral("name"));
    pic->altText = office::attr(cNvPr, QStringLiteral("descr"));
    pic->hidden = office::parseBool(office::attr(cNvPr, QStringLiteral("hidden")));
    pic->rect = rect;
    pic->rotation = std::fmod(office::parseInt(office::attr(xfrm, QStringLiteral("rot"))) / 60000.0, 360.0);
    pic->imgRect = QRectF(QPointF(0, 0), rect.size());
    pic->wrap.mode = Wrap::None;
    pic->imageId = drawn->imageId;
    pic->sourceId = frameNumber(frame);
    // The chart stays a chart that can be changed (its part is kept on the picture) while the file holds no more charts, bytes of them, series, or points than a chart object does.
    if (const auto read = m_chartReads.constFind(drawingLook(sc, rel.target, QRectF())); read != m_chartReads.cend() && read->ok && chartIsWithinLimits(read->chart)) {
        const QByteArray bytes = m_pkg.part(rel.target);
        if (m_chartObjects < office::sheet::kMostChartsInFile && bytes.size() <= office::sheet::kMostChartPartBytes && m_chartObjectBytes + bytes.size() <= office::sheet::kMostChartBytesInFile) {
            ++m_chartObjects;
            m_chartObjectBytes += bytes.size();
            pic->chartXml = bytes;
            pic->chartSize = rect.size();
            pic->chartLook = chartLookOf(sc.ctx.theme, sc.ctx.colors);
            pic->lockAspect = false;
        } else {
            ++m_chartsPastLimit;
        }
    }
    if (drawn->coarser) note(QCoreApplication::translate("PptxImport", "The chart \"%1\" has more points than a picture of it can show, so its picture is drawn from some of them.").arg(pic->name));
    if (drawn->pointsLeftOut) note(QCoreApplication::translate("PptxImport", "Some points of the chart \"%1\" have looks of their own that are more than a chart keeps, so those points show the look of their series. Format those points again to give them a look.").arg(pic->name));
    PhRef ph;
    if (placeholderOf(frame, &ph)) pic->role = roleOf(ph);
    sc.page->items.push_back(pic);

    // The parts behind it are kept once too, and shared by the frames that show it.
    auto kept = m_chartParts.constFind(rel.target.toLower());
    if (kept == m_chartParts.cend()) {
        QJsonObject parts;
        QSet<QString> seen;
        qint64 bytes = 0;
        const bool ok = keepChartParts(m_pkg, rel.target, &parts, &seen, &bytes, 0, ChartPartLimits{kMaxChartParts, kMaxChartDepth, kMaxChartBytes});
        kept = m_chartParts.insert(rel.target.toLower(), ok ? std::optional<QJsonObject>(parts) : std::nullopt);
    }
    if (*kept)
        sc.charts.append(QJsonObject{{"item", pic->id}, {"main", rel.target}, {"frameXml", standaloneXml(frame)}, {"parts", **kept}});
    else
        note(QCoreApplication::translate("PptxImport", "The parts behind the chart \"%1\" are too many or too large to keep, so it is saved as a picture of the chart.").arg(pic->name));
    return true;
}

// A frame that holds a diagram: a picture of its drawing in the frame's place. The drawing is the shapes the presentation program drew the
// diagram with, set as slide shapes are and kept as an SVG (a picture that is printed as vectors, and drawn on screen at three pixels to the point).
// What the diagram is made of is kept in the page's "charts", with the picture's id: the frame as written, the slide's links to its four parts and
// its drawing, and the parts down to the pictures in the drawing, so saving writes the diagram itself again. A frame with no drawing (an older
// file's) is left to be kept as it is.
bool Importer::readFrameDiagram(const QDomElement &frame, Scope &sc)
{
    if (!isDiagramFrame(frame)) return false;
    const QDomElement cNvPr = pChild(pChild(frame, "nvGraphicFramePr"), "cNvPr");
    const DiagramLinks ids = diagramFrameLinks(frame);
    if (!ids.complete()) return false;
    // The four parts the frame names, which the file has, and the drawing the data part names.
    struct Named {
        QString id;
        const char *suffix;
    };
    QJsonArray links;
    QStringList targets;
    for (const Named &n : {Named{ids.data, "/diagramData"}, Named{ids.layout, "/diagramLayout"}, Named{ids.style, "/diagramQuickStyle"}, Named{ids.colors, "/diagramColors"}}) {
        const office::Relationship r = m_pkg.relationship(sc.ctx.part, n.id);
        if (r.id.isEmpty() || r.external || !m_pkg.hasPart(r.target) || !r.type.endsWith(QLatin1String(n.suffix))) return false;
        links.append(QJsonObject{{"id", r.id}, {"type", r.type}, {"target", r.target}});
        targets << r.target;
    }
    const QString drawingId = diagramDrawingLinkId(m_pkg.part(targets[0]));
    const office::Relationship drawing = m_pkg.relationship(sc.ctx.part, drawingId);
    if (drawingId.isEmpty() || drawing.id.isEmpty() || drawing.external || !m_pkg.hasPart(drawing.target) || !drawing.type.endsWith(QLatin1String("/diagramDrawing"))) return false;
    links.append(QJsonObject{{"id", drawing.id}, {"type", drawing.type}, {"target", drawing.target}});
    targets << drawing.target;

    const QDomElement xfrm = pChild(frame, "xfrm"), off = aChild(xfrm, "off"), ext = aChild(xfrm, "ext");
    auto points = [](const QDomElement &e, const char *name) { return office::emuToPoints(office::parseInt(office::attr(e, QLatin1String(name)))); };
    // A frame is no larger than a slide can be (a diagram is drawn that large, not as large as a file says it is).
    const QRectF rect(points(off, "x"), points(off, "y"), std::clamp(points(ext, "cx"), 0.0, office::kChartMaxSide), std::clamp(points(ext, "cy"), 0.0, office::kChartMaxSide));
    if (rect.width() < 1 || rect.height() < 1) return false;
    // A diagram that many frames show is read and drawn once for each size and look.
    const QString look = drawingLook(sc, drawing.target, rect);
    auto drawn = m_chartDrawings.constFind(look);
    if (drawn == m_chartDrawings.cend() && m_diagramsDrawn >= kMaxDiagrams) {
        m_diagramsRanOut = true;
        return false;
    }
    if (drawn == m_chartDrawings.cend()) {
        ++m_diagramsDrawn;
        ChartDrawing d;
        QDomDocument dom;
        QDomElement root;
        QString why;
        if (parsePart(drawing.target, QStringLiteral("drawing"), "http://schemas.microsoft.com/office/drawing/2008/diagram", &dom, &root, &why)) {
            const QDomElement tree = office::child(root, kDiagramDrawingNs, QStringLiteral("spTree"));
            if (!tree.isNull()) {
                office::DrawingContext ctx = sc.ctx;
                ctx.part = drawing.target;
                office::TextStyleStack styles;
                if (!m_defaultStyle.isNull()) styles << m_defaultStyle;
                int leftOut = 0;
                const QByteArray svg = diagramSvg(tree, ctx, styles, rect.size(), m_doc, &leftOut);
                m_doc.imagesLeftOut += leftOut;
                if (m_diagramSvgBytes + svg.size() > kMaxDiagramSvgBytes) m_diagramsRanOut = true;
                else if (!(d.imageId = addImage(svg, QStringLiteral("svg"))).isEmpty()) m_diagramSvgBytes += svg.size();
            }
        }
        drawn = m_chartDrawings.insert(look, d);
    }
    if (drawn->imageId.isEmpty()) return false;

    auto pic = std::make_shared<PictureItem>();
    pic->name = office::attr(cNvPr, QStringLiteral("name"));
    pic->altText = office::attr(cNvPr, QStringLiteral("descr"));
    pic->hidden = office::parseBool(office::attr(cNvPr, QStringLiteral("hidden")));
    pic->rect = rect;
    pic->imgRect = QRectF(QPointF(0, 0), rect.size());
    pic->wrap.mode = Wrap::None;
    pic->imageId = drawn->imageId;
    PhRef ph;
    if (placeholderOf(frame, &ph)) pic->role = roleOf(ph);
    sc.page->items.push_back(pic);

    // What it is made of, kept once for the frames that show it, and within what the file's diagrams may keep in all.
    const QString key = targets.join(QLatin1Char('|')).toLower();
    auto kept = m_chartParts.constFind(key);
    if (kept == m_chartParts.cend()) {
        QJsonObject parts;
        QSet<QString> seen;
        qint64 bytes = 0;
        bool ok = true;
        for (const QString &target : std::as_const(targets)) ok = ok && keepChartParts(m_pkg, target, &parts, &seen, &bytes, 0, ChartPartLimits{kMaxChartParts, kMaxChartDepth, kMaxChartBytes});
        ok = ok && m_diagramBytes + bytes <= kMaxDiagramBytes;
        if (ok) m_diagramBytes += bytes;
        kept = m_chartParts.insert(key, ok ? std::optional<QJsonObject>(parts) : std::nullopt);
    }
    if (*kept)
        sc.charts.append(QJsonObject{{"item", pic->id}, {"kind", "diagram"}, {"frameXml", standaloneXml(frame)}, {"links", links}, {"parts", **kept},
                                     {"x", rect.x()}, {"y", rect.y()}, {"w", rect.width()}, {"h", rect.height()}, {"name", pic->name}, {"descr", pic->altText}});
    else
        note(QCoreApplication::translate("PptxImport", "The parts behind the diagram \"%1\" are too many or too large to keep, so it is saved as a picture of the diagram.").arg(pic->name));
    return true;
}

// Whether a shape's text holds math: a14:m among the runs of a paragraph.
bool holdsMath(const QDomElement &shape)
{
    for (QDomElement body = shape.firstChildElement(); !body.isNull(); body = body.nextSiblingElement()) {
        if (body.localName() != QLatin1String("txBody")) continue;
        for (QDomElement p = body.firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
            if (p.localName() != QLatin1String("p")) continue;
            for (QDomElement r = p.firstChildElement(); !r.isNull(); r = r.nextSiblingElement())
                if (r.localName() == QLatin1String("m") && r.namespaceURI() == kA14) return true;
        }
    }
    return false;
}

// A picture in the place of a shape the picture fills, stretched over its frame; null for a shape with no picture fill.
ItemPtr pictureFilling(const Item &shape)
{
    if (shape.type() == ItemType::Picture) return nullptr;
    if (shape.fill.type != Fill::Picture || shape.fill.imageId.isEmpty()) return nullptr;
    auto pic = std::make_shared<PictureItem>();
    pic->name = shape.name;
    pic->altText = shape.altText;
    pic->rect = shape.rect;
    pic->rotation = shape.rotation;
    pic->flipH = shape.flipH;
    pic->flipV = shape.flipV;
    pic->sourceId = shape.sourceId;
    pic->stroke = shape.stroke;
    pic->fx = shape.fx;
    pic->wrap.mode = Wrap::None;
    pic->imageId = shape.fill.imageId;
    pic->blipEffects = shape.fill.blipEffects;
    pic->imgRect = QRectF(QPointF(0, 0), shape.rect.size());
    return pic;
}

// An equation: a shape whose text holds math (a14:m), which a newer program writes as a pair of alternatives, the shape with its math for the programs
// that know it, and for the others, in the fallback, a picture of the shape (a picture, or a shape filled with it). A text box with other text
// around an equation is written so too, the picture of the whole box. The picture is what the equation looks like here; the whole pair is kept in
// the page's "charts", with the picture's id, so saving writes the equation itself again. A pair with no picture to show is read as any other.
bool Importer::readEquation(const QDomElement &alternate, Scope &sc)
{
    bool math = false;
    QDomElement fallback;
    for (QDomElement alt = alternate.firstChildElement(); !alt.isNull(); alt = alt.nextSiblingElement()) {
        if (office::isElement(alt, kMc, QStringLiteral("Fallback"))) {
            if (fallback.isNull()) fallback = alt;
            continue;
        }
        if (!office::isElement(alt, kMc, QStringLiteral("Choice"))) continue;
        for (QDomElement e = alt.firstChildElement(); !e.isNull() && !math; e = e.nextSiblingElement())
            if (e.localName() == QLatin1String("sp") && holdsMath(e)) math = true;
    }
    if (!math || fallback.isNull()) return false;
    for (QDomElement e = fallback.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        if (!isOneOf(e.localName(), {"pic", "sp"})) continue;
        ItemPtr it = readOne(e, sc);
        if (!it) continue;
        ItemPtr pic = it->type() == ItemType::Picture ? it : pictureFilling(*it);
        // A shape's story is of no use now it is a picture.
        if (it != pic) {
            if (it->type() == ItemType::Text) m_doc.removeStory(static_cast<const TextItem &>(*it).storyId);
            if (it->type() == ItemType::Shape) m_doc.removeStory(static_cast<const ShapeItem &>(*it).storyId);
        }
        if (!pic || static_cast<const PictureItem &>(*pic).imageId.isEmpty()) continue;
        sc.page->items.push_back(pic);
        sc.charts.append(QJsonObject{{"item", pic->id}, {"kind", "equation"}, {"xml", standaloneXml(alternate)},
                                     {"x", pic->rect.x()}, {"y", pic->rect.y()}, {"w", pic->rect.width()}, {"h", pic->rect.height()},
                                     {"rotation", pic->rotation}, {"flipH", pic->flipH}, {"flipV", pic->flipV}});
        return true;
    }
    return false;
}

// What a frame shows for itself, when it holds a picture of it.
bool Importer::readFramePicture(const QDomElement &frame, Scope &sc)
{
    const QDomElement pic = previewPicture(aChild(frame, "graphic"));
    if (pic.isNull()) return false;
    ItemPtr it = readOne(pic, sc);
    if (!it) return false;
    sc.page->items.push_back(it);
    return true;
}

// The object a frame holds (an oleObj with a package embedded): its package kept, with the picture the frame shows for it, in the page's "charts" with the picture's id, so saving writes
// the object again, its package as it was read. An object over a cap, or whose package is missing, outside the file, or a link, is not kept: only its picture is read.
bool Importer::readFrameObject(const QDomElement &frame, Scope &sc)
{
    QDomElement object;
    QVector<QDomElement> stack{aChild(frame, "graphic")};
    for (int visited = 0; !stack.isEmpty() && visited < 64 && object.isNull(); ++visited) {
        const QDomElement e = stack.takeLast();
        if (e.isNull()) continue;
        if (office::isElement(e, office::ns::P, QStringLiteral("oleObj")) && !pChild(e, "embed").isNull()) object = e;
        else
            for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) stack << c;
    }
    if (object.isNull()) return false;
    const QDomElement pic = previewPicture(aChild(frame, "graphic"));
    if (pic.isNull()) return false;
    const QDomElement xfrm = pChild(frame, "xfrm");
    auto emuOf = [](const QDomElement &e, const char *name) { return office::parseInt(office::attr(e, QLatin1String(name))); };
    const QDomElement ext = aChild(xfrm, "ext");
    const office::Relationship rel = m_pkg.relationship(sc.ctx.part, office::attrNs(object, office::ns::R, QStringLiteral("id")));
    // (A link that goes outside the package is resolved to nothing by the package, and a part it names that the file does not hold is no part. Only a link of the kind an object has, to a part
    // under the embeddings, is an object's: a link to a layout or the presentation itself is not, and the frame is read as its picture.)
    const bool objectLink = rel.type.endsWith(QLatin1String("/package")) || rel.type.endsWith(QLatin1String("/oleObject"));
    const bool usable = objectLink && !rel.id.isEmpty() && !rel.external && !rel.target.isEmpty() && rel.target.startsWith(QLatin1String("/ppt/embeddings/"), Qt::CaseInsensitive) && m_pkg.hasPart(rel.target);
    std::optional<office::ole::EmbeddedObject> kept;
    if (usable) {
        // (What a part comes to is asked of the package before it is inflated, and a part many frames name is inflated once.)
        const office::Relationship image = m_pkg.relationship(sc.ctx.part, office::attrNs(aChild(pChild(pic, "blipFill"), "blip"), office::ns::R, QStringLiteral("embed")));
        const bool pictureUsable = !image.id.isEmpty() && !image.external && !image.target.isEmpty() && m_pkg.hasPart(image.target);
        const qint64 size = m_pkg.partSize(rel.target), pictureSize = pictureUsable ? m_pkg.partSize(image.target) : 0;
        const bool pictureFits = pictureUsable && pictureSize >= 0 && pictureSize <= office::ole::limits().pictureBytes;
        if (size < 0 || size > office::ole::limits().objectBytes || m_objectRefused.contains(rel.target) || !m_objectBudget.fits(size, pictureFits ? pictureSize : 0)) {
            ++m_objectsPastLimit;
            return false;
        }
        QByteArray bytes = m_objectParts.value(rel.target);
        if (bytes.isEmpty()) bytes = m_pkg.part(rel.target);
        QByteArray preview;
        if (pictureFits) {
            preview = m_objectParts.value(image.target);
            if (preview.isEmpty()) preview = m_pkg.part(image.target);
        }
        kept = office::ole::keepObject(office::attr(object, QStringLiteral("progId")), bytes, preview, std::clamp<qint64>(emuOf(ext, "cx"), 0, office::ole::kMaxEmu), std::clamp<qint64>(emuOf(ext, "cy"), 0, office::ole::kMaxEmu), m_objectBudget, rel.target);
        if (kept) {
            m_objectParts.insert(rel.target, bytes);
            if (pictureFits) m_objectParts.insert(image.target, preview);
        } else {
            m_objectRefused.insert(rel.target);
        }
    }
    if (!kept) {
        // (A package that is missing or outside the file is no object to keep, and the picture is read as it always was; one over a cap is told of.)
        if (usable) ++m_objectsPastLimit;
        return false;
    }
    ItemPtr it = readOne(pic, sc);
    if (!it) return false;
    if (const int number = frameNumber(frame); number > 0) it->sourceId = number;
    sc.page->items.push_back(it);
    // (The element as the file had it, with its picture, so that saving writes it again as it was, but for the links; kept unless the file's kept settings are used up.)
    QString element;
    keepXml(object, &element);
    QJsonObject entry{{"item", it->id}, {"kind", "object"}, {"progId", kept->progId}, {"name", office::attr(object, QStringLiteral("name"))}, {"part", rel.target},
                      {"type", m_pkg.contentType(rel.target)}, {"relType", rel.type}, {"data", QString::fromLatin1(kept->partBytes.toBase64())}};
    if (!element.isEmpty()) entry[QStringLiteral("oleXml")] = element;
    sc.charts.append(entry);
    return true;
}

void Importer::keepUnread(const QDomElement &whole, const QDomElement &frame, Scope &sc)
{
    QDomElement xfrm = pChild(frame, "xfrm");
    if (xfrm.isNull()) xfrm = aChild(frame, "xfrm");
    const QDomElement off = aChild(xfrm, "off"), ext = aChild(xfrm, "ext");
    auto points = [](const QDomElement &e, const char *name) { return office::emuToPoints(office::parseInt(office::attr(e, QLatin1String(name)))); };
    QString xml;
    if (!keepXml(whole, &xml)) return;
    sc.unread.append(QJsonObject{{"xml", xml},
                                 {"x", points(off, "x")},
                                 {"y", points(off, "y")},
                                 {"w", points(ext, "cx")},
                                 {"h", points(ext, "cy")}});
}

// A placeholder that has no text body yet, with one that is empty, so it can
// be typed in.
QDomElement Importer::withEmptyText(const QDomElement &shape)
{
    QDomDocument dom = shape.ownerDocument();
    QDomElement copy = shape.cloneNode(true).toElement();
    const bool strict = shape.namespaceURI() == office::ns::PStrict;
    const QString p = strict ? office::ns::PStrict : office::ns::P, a = strict ? office::ns::AStrict : office::ns::A;
    QDomElement body = dom.createElementNS(p, QStringLiteral("p:txBody"));
    body.appendChild(dom.createElementNS(a, QStringLiteral("a:bodyPr")));
    body.appendChild(dom.createElementNS(a, QStringLiteral("a:lstStyle")));
    body.appendChild(dom.createElementNS(a, QStringLiteral("a:p")));
    copy.appendChild(body);
    return copy;
}

ItemPtr Importer::readOne(const QDomElement &shape, Scope &sc)
{
    office::TextStyleStack styles;
    if (!m_defaultStyle.isNull()) styles << m_defaultStyle;
    PhRef ph;
    if (!placeholderOf(shape, &ph)) return office::readShape(shape, sc.ctx, styles);

    // Where it gets its place and its text formatting from: its layout's
    // placeholder, and that one's (else its own) on the master.
    const PhRef *layoutPh = nullptr, *masterPh = nullptr;
    if (sc.kind == Kind::Slide && sc.layout) layoutPh = sc.layout->placeholders.find(ph, true, false);
    if (sc.kind != Kind::Master && sc.master) masterPh = sc.master->placeholders.find(layoutPh ? *layoutPh : ph, false, true);
    QVector<QDomElement> inherits;
    if (layoutPh) inherits << layoutPh->shape;
    if (masterPh) inherits << masterPh->shape;
    if (sc.master) {
        if (const QDomElement base = textStyleFor(*sc.master, ph.type); !base.isNull()) styles << base;
    }
    for (const PhRef *from : {masterPh, layoutPh})
        if (from)
            if (const QDomElement lst = listStyleOf(from->shape); !lst.isNull()) styles << lst;
    if (const QDomElement lst = listStyleOf(shape); !lst.isNull()) styles << lst;

    // What it inherits that names other parts (a layout's picture fill) is named by its own part's relationships.
    office::DrawingContext ctx = sc.ctx;
    if (layoutPh && sc.layout) ctx.inheritedParts.append({layoutPh->shape.ownerDocument(), sc.layout->part});
    if (masterPh && sc.master) ctx.inheritedParts.append({masterPh->shape.ownerDocument(), sc.master->part});
    const bool text = shape.localName() == QLatin1String("sp") && holdsText(ph.type) && pChild(shape, "txBody").isNull();
    ItemPtr it = office::readShape(text ? withEmptyText(shape) : shape, ctx, styles, inherits);
    if (!it) return nullptr;
    it->role = roleOf(ph);
    if (sc.kind == Kind::Slide) {
        if (isOneOf(ph.type, {"dt", "ftr", "sldNum"})) m_footers = true;
        if (it->type() == ItemType::Text) {
            auto *t = static_cast<TextItem *>(it.get());
            const QTextDocument *story = m_doc.storyDoc(t->storyId);
            if (story && story->isEmpty()) t->prompt = promptFor(ph.type);
        }
    }
    return it;
}

bool Importer::readSlide(int number, const QString &part)
{
    QDomDocument dom;
    QDomElement root;
    QString why;
    if (!parsePart(part, QStringLiteral("sld"), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why)) {
        note(QCoreApplication::translate("PptxImport", "Slide %1 was left out: %2").arg(number).arg(why));
        return false;
    }
    // The layout it stands on, and through it the slide master. One that no
    // master lists is read now, on the master its own link names.
    LayoutCtx *layout = nullptr;
    const QVector<office::Relationship> layoutRels = m_pkg.relationshipsOfType(part, QStringLiteral("/slideLayout"));
    if (!layoutRels.isEmpty() && !layoutRels[0].external) {
        const QString target = layoutRels[0].target;
        layout = m_layoutByPart.value(target.toLower());
        if (!layout && !m_layoutByPart.contains(target.toLower())) {
            MasterCtx *base = m_masters.front().get();
            const QVector<office::Relationship> masterRels = m_pkg.relationshipsOfType(target, QStringLiteral("/slideMaster"));
            if (!masterRels.isEmpty())
                for (const auto &m : m_masters)
                    if (m->part.compare(masterRels[0].target, Qt::CaseInsensitive) == 0) base = m.get();
            layout = readLayout(target, *base);
        }
    }
    const MasterCtx &master = layout ? *layout->master : *m_masters.front();

    auto page = std::make_shared<Page>();
    page->masterId = layout ? layout->page->id : master.page->id;
    page->hidden = !office::parseBool(office::attr(root, QStringLiteral("show")), true);
    page->showMasterItems = office::parseBool(office::attr(root, QStringLiteral("showMasterSp")), true);

    Scope sc;
    sc.kind = Kind::Slide;
    sc.page = page.get();
    sc.master = &master;
    sc.layout = layout;
    sc.ctx = contextFor(master, colorsOf(pChild(root, "clrMapOvr"), layout ? layout->colors : master.colors), part);
    const QDomElement cSld = pChild(root, "cSld");
    keepBackground(*page, pChild(cSld, "bg"), sc.ctx);
    sc.ctx.background = !page->background.isNone() ? page->background
                      : layout && !layout->page->background.isNone() ? layout->page->background
                                                                      : master.page->background;
    readPageTree(pChild(cSld, "spTree"), sc);

    // How the slide changes to the next, and what moves on it, as written.
    for (const QDomElement &c : office::children(root)) {
        QString kept;
        if (office::isElement(c, office::ns::P, QStringLiteral("transition"))) {
            if (keepXml(c, &kept)) page->props[QStringLiteral("transitionXml")] = kept;
        } else if (office::isElement(c, office::ns::P, QStringLiteral("timing"))) {
            keepEffectSounds(c, part);
            if (keepXml(c, &kept)) page->props[QStringLiteral("timingXml")] = kept;
        } else if (office::isElement(c, kMc, QStringLiteral("AlternateContent"))) {
            // A transition with another form for programs that don't know the first.
            for (const QDomElement &alt : office::children(c))
                if (!pChild(alt, "transition").isNull() && keepXml(c, &kept)) page->props[QStringLiteral("transitionXml")] = kept;
        }
    }
    // The show plays it, and the Transitions tab shows it; saved again unchanged, the XML read is written back.
    deck::setTransition(*page, deck::transitionFromXml(page->props.value(QStringLiteral("transitionXml")).toString()));
    for (const auto &it : page->items) {
        const QString type = placeholderType(*it);
        if ((type == QLatin1String("title") || type == QLatin1String("ctrTitle")) && it->type() == ItemType::Text) {
            const QTextDocument *story = m_doc.storyDoc(static_cast<const TextItem *>(it.get())->storyId);
            if (story) page->title = story->toPlainText().section(QChar(QChar::LineSeparator), 0, 0).section(QLatin1Char('\n'), 0, 0).trimmed();
            break;
        }
    }
    readNotes(part, *page, master);
    readComments(part, number, *page);
    m_doc.pages << page;
    return true;
}

// The color each level of the notes style gives the words of a note, where it is not the presentation's own text color (a file's theme text color, or a color of its own that is not RGB): the
// words of the note read from the file have it as theirs, and it is how a later change of the level's color finds them (core/notesmaster carryNotesStyles).
void Importer::keepNotesStyleColors(const QDomElement &style, const MasterCtx &master, Page &page)
{
    const QColor own = ColorRef::scheme(Main).resolve(m_doc.colors);
    office::Theme::Color slot = master.colors.tx1;
    const QColor text = slot >= 0 && slot < 12 ? master.theme.colors[slot] : QColor();
    QJsonObject kept;
    for (int i = 0; i < kNotesLevels; ++i) {
        const QDomElement fill = aChild(aChild(aChild(style, QStringLiteral("lvl%1pPr").arg(i + 1).toLatin1().constData()), "defRPr"), "solidFill");
        const QColor c = fill.isNull() ? text : office::readColor(fill, master.theme, master.colors);
        if (c.isValid() && c.rgb() != own.rgb()) kept[QString::number(i)] = c.name();
    }
    if (!kept.isEmpty()) page.props[QStringLiteral("notesStyleColors")] = kept;
}

void Importer::readNotes(const QString &slidePart, Page &page, const MasterCtx &master)
{
    page.notesStoryId = m_doc.createStory();
    const QVector<office::Relationship> rels = m_pkg.relationshipsOfType(slidePart, QStringLiteral("/notesSlide"));
    if (rels.isEmpty() || rels[0].external) return;
    const QString part = rels[0].target;
    // A notes part belongs to one slide: another that names it has no notes of its own.
    if (m_notesParts.contains(part.toLower())) {
        note(QCoreApplication::translate("PptxImport", "The notes of %1 were left out: the part %2 is read once.").arg(shortName(slidePart), shortName(part)));
        return;
    }
    m_notesParts.insert(part.toLower());
    QDomDocument dom;
    QDomElement root;
    QString why;
    if (!parsePart(part, QStringLiteral("notes"), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why)) {
        note(QCoreApplication::translate("PptxImport", "The notes of %1 can't be read: %2").arg(shortName(slidePart), why));
        return;
    }
    // The text of the notes placeholder, in the notes master's style.
    office::TextStyleStack styles;
    if (!m_defaultStyle.isNull()) styles << m_defaultStyle;
    const QVector<office::Relationship> masters = m_pkg.relationshipsOfType(part, QStringLiteral("/notesMaster"));
    if (!masters.isEmpty() && !masters[0].external) {
        const QString key = masters[0].target.toLower();
        if (!m_notesStyles.contains(key)) {
            QDomDocument &masterDom = newDom();
            QDomElement masterRoot;
            QString masterWhy;
            m_notesStyles.insert(key, parsePart(masters[0].target, QStringLiteral("notesMaster"), "http://schemas.openxmlformats.org/presentationml/2006/main", &masterDom, &masterRoot, &masterWhy)
                                          ? pChild(masterRoot, "notesStyle") : QDomElement());
        }
        if (const QDomElement style = m_notesStyles.value(key); !style.isNull()) {
            styles << style;
            keepNotesStyleColors(style, master, page);
        }
    }
    const QDomElement tree = pChild(pChild(root, "cSld"), "spTree");
    keepNotesShapes(part, tree, page);
    for (const QDomElement &sp : office::children(tree, office::ns::P, QStringLiteral("sp"))) {
        PhRef ph;
        if (!placeholderOf(sp, &ph) || ph.type != QLatin1String("body")) continue;
        const QDomElement body = pChild(sp, "txBody");
        QTextDocument *story = m_doc.storyDoc(page.notesStoryId);
        if (body.isNull() || !story) break;
        if (const QDomElement lst = listStyleOf(sp); !lst.isNull()) styles << lst;
        office::readTextBody(body, story, contextFor(master, master.colors, part), styles);
        break;
    }
}

namespace {
// What a notes shape may link to, by the last word of the relationship's type: the part's content type must say the same kind. Of a shape: a picture or a chart; of a chart: what it owns.
const QHash<QString, QString> &notesLinkKinds()
{
    static const QHash<QString, QString> kinds{{QStringLiteral("image"), QStringLiteral("image/")},
                                               {QStringLiteral("chart"), QStringLiteral("drawingml.chart+xml")},
                                               {QStringLiteral("package"), QStringLiteral("spreadsheetml")},
                                               {QStringLiteral("chartusershapes"), QStringLiteral("chartshapes")},
                                               {QStringLiteral("themeoverride"), QStringLiteral("themeoverride")},
                                               {QStringLiteral("chartstyle"), QStringLiteral("chartstyle")},
                                               {QStringLiteral("chartcolorstyle"), QStringLiteral("chartcolorstyle")}};
    return kinds;
}
QString linkWord(const QString &type) { return type.mid(type.lastIndexOf(QLatin1Char('/')) + 1).toLower(); }
bool isLinkElement(const QDomElement &e) { return e.localName().startsWith(QLatin1String("hlink")); }
}

// The shapes of a notes page that are not its places (the slide's picture, the words, the header, footer, date, and number): pictures, shapes, tables, charts, and groups. They are not shown, and
// they are kept as written, with the parts they link to, in the page's "notesKept", so a save writes them again. A shape links only to pictures and charts (and what a chart owns): a link to a
// slide or another part, or outside the file, is taken off (a hyperlink goes; so does the address of a linked picture), and a shape that can't do without one is left out. What a shape would
// take is checked before any part is read, a part is looked at once however many shapes name it, and what is past the budget is left out and counted.
void Importer::keepNotesShapes(const QString &notesPart, const QDomElement &tree, Page &page)
{
    QJsonArray shapes, links;
    QJsonObject parts;
    QSet<QString> seen;
    QSet<QString> linked;
    for (QDomElement shape = tree.firstChildElement(); !shape.isNull(); shape = shape.nextSiblingElement()) {
        const QString tag = shape.localName();
        if (tag == QLatin1String("nvGrpSpPr") || tag == QLatin1String("grpSpPr") || tag == QLatin1String("extLst")) continue;
        PhRef ph;
        if (tag == QLatin1String("sp") && placeholderOf(shape, &ph)
            && (ph.type == QLatin1String("sldImg") || ph.type == QLatin1String("body") || ph.type == QLatin1String("hdr") || ph.type == QLatin1String("ftr") || ph.type == QLatin1String("dt") || ph.type == QLatin1String("sldNum")))
            continue;
        // Its size first: so many elements, and no more in all than the notes may keep.
        qint64 nodes = 0;
        QVector<QDomElement> pending{shape}, all;
        while (!pending.isEmpty() && m_notesNodesKept + nodes <= kMaxNotesNodes) {
            const QDomElement at = pending.takeLast();
            ++nodes;
            all.append(at);
            for (QDomElement k = at.firstChildElement(); !k.isNull(); k = k.nextSiblingElement()) pending.append(k);
        }
        if (!pending.isEmpty() || m_notesShapesKept >= kMaxNotesShapes) {
            ++m_notesPastLimit;
            continue;
        }
        // Its links: each one to a picture or chart of the file stays; any other is taken off, or the shape is left out.
        struct Use {
            QDomElement at;
            QString name, id;
        };
        QVector<Use> uses;
        for (const QDomElement &at : std::as_const(all)) {
            const QDomNamedNodeMap attrs = at.attributes();
            for (int a = 0; a < attrs.size(); ++a) {
                const QDomAttr attr = attrs.item(a).toAttr();
                if (attr.namespaceURI() == QLatin1String(office::ns::R)) uses.append({at, attr.localName(), attr.value()});
            }
        }
        bool whole = uses.size() <= 256, unreadable = false;
        QVector<QDomElement> toRemove;
        QVector<Use> toStrip, toKeep;
        QStringList targets;
        QJsonArray own;
        QSet<QString> ownIds;
        int linksOff = 0;
        for (const Use &u : std::as_const(uses)) {
            if (!whole) break;
            const office::Relationship rel = m_pkg.relationship(notesPart, u.id);
            const bool ok = !rel.id.isEmpty() && !rel.external && notesLinkKinds().contains(linkWord(rel.type)) && (linkWord(rel.type) == QLatin1String("image") || linkWord(rel.type) == QLatin1String("chart"));
            if (ok && !m_notesBadParts.contains(rel.target.toLower())) {
                toKeep.append(u);
                targets << rel.target;
                if (!ownIds.contains(rel.id)) {
                    ownIds.insert(rel.id);
                    own.append(QJsonObject{{"id", rel.id}, {"type", rel.type}, {"target", rel.target}});
                }
            } else if (ok) {
                unreadable = true;
            } else if (isLinkElement(u.at)) {
                toRemove.append(u.at);
                ++linksOff;
            } else if (u.name == QLatin1String("link")) {
                toStrip.append(u);
                ++linksOff;
            } else {
                unreadable = true;
            }
        }
        if (!whole || unreadable) {
            ++m_notesUnreadable;
            continue;
        }
        // The parts: what they come to is worked out from the package's directory and their links, and nothing is read until every one of them fits.
        struct Wanted {
            QString name, kind;
            QJsonArray rels;
            qint64 size = 0;
        };
        QVector<Wanted> wanted;
        QSet<QString> ownSeen = seen;
        qint64 bytes = 0;
        bool fits = true, readable = true;
        QVector<QPair<QString, int>> stack;
        for (const QString &t : std::as_const(targets)) stack.append({t, 0});
        const QHash<QString, QString> &kinds = notesLinkKinds();
        while (!stack.isEmpty() && fits && readable) {
            const auto [name, depth] = stack.takeLast();
            if (ownSeen.contains(name.toLower())) continue;
            if (m_notesBadParts.contains(name.toLower()) || !m_pkg.hasPart(name) || depth > 4) {
                m_notesBadParts.insert(name.toLower());
                readable = false;
                break;
            }
            const QString type = m_pkg.contentType(name).toLower();
            const qint64 size = m_pkg.partSize(name);
            if (m_notesPartsKept + int(wanted.size()) >= kMaxNotesParts || m_notesBytesKept + bytes + std::max<qint64>(size, 0) > kMaxNotesBytes) {
                fits = false;
                break;
            }
            ownSeen.insert(name.toLower());
            Wanted w;
            w.name = name;
            w.size = size;
            bytes += size;
            for (const office::Relationship &r : m_pkg.relationships(name)) {
                const QString word = linkWord(r.type);
                QJsonObject link{{"id", r.id}, {"type", r.type}, {"target", r.target}};
                if (r.external) {
                    ++m_notesLinksLeftOut;   // (the address is not kept, as for a chart)
                    continue;
                }
                if (!kinds.contains(word) || word == QLatin1String("chart") || !m_pkg.hasPart(r.target) || m_pkg.contentType(r.target).toLower().indexOf(kinds.value(word)) < 0) {
                    m_notesBadParts.insert(name.toLower());
                    readable = false;
                    break;
                }
                w.rels.append(link);
                stack.append({r.target, depth + 1});
            }
            wanted.append(w);
        }
        // (each target's content type must say the kind its link names)
        for (int i = 0; readable && i < toKeep.size(); ++i) {
            const office::Relationship rel = m_pkg.relationship(notesPart, toKeep[i].id);
            if (!m_pkg.hasPart(rel.target) || m_pkg.contentType(rel.target).toLower().indexOf(notesLinkKinds().value(linkWord(rel.type))) < 0) {
                m_notesBadParts.insert(rel.target.toLower());
                readable = false;
            }
        }
        if (!fits) {
            ++m_notesPastLimit;
            continue;
        }
        if (!readable) {
            ++m_notesUnreadable;
            continue;
        }
        // The shape as it will be kept, with the links taken off.
        for (QDomElement e : std::as_const(toRemove))
            if (!e.parentNode().isNull()) e.parentNode().removeChild(e);
        for (const Use &u : std::as_const(toStrip)) {
            QDomElement e = u.at;
            e.removeAttributeNS(QString(office::ns::R), u.name);
        }
        const QString xml = standaloneXml(shape);
        if (m_notesXmlBytes + xml.size() * 2 > kMaxNotesBytes) {
            ++m_notesPastLimit;
            continue;
        }
        // Everything fits: the parts are read now, each once.
        QJsonObject added;
        for (const Wanted &w : std::as_const(wanted)) {
            const QByteArray data = m_pkg.part(w.name);
            added.insert(w.name, QJsonObject{{"type", m_pkg.contentType(w.name)}, {"data", QString::fromLatin1(data.toBase64())}, {"sha", QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex())}, {"rels", w.rels}});
        }
        m_notesLinksLeftOut += linksOff;
        ++m_notesShapesKept;
        m_notesPartsKept += int(wanted.size());
        m_notesBytesKept += bytes + xml.size() * 2;
        m_notesXmlBytes += xml.size() * 2;
        m_notesNodesKept += nodes;
        seen = ownSeen;
        for (const QString &key : added.keys()) parts.insert(key, added.value(key));
        for (const QJsonValue &l : std::as_const(own))
            if (!linked.contains(l.toObject().value(QStringLiteral("id")).toString())) {
                linked.insert(l.toObject().value(QStringLiteral("id")).toString());
                links.append(l);
            }
        shapes.append(xml);
    }
    if (!shapes.isEmpty()) page.props[notesKeptKey()] = QJsonObject{{"shapes", shapes}, {"links", links}, {"parts", parts}};
}

void Importer::readComments(const QString &slidePart, int number, Page &page)
{
    if (!m_comments) m_comments = std::make_unique<CommentReader>(m_pkg, m_mainPart, [this](const QString &text) { note(text); });
    m_comments->read(slidePart, number, page, m_doc.pageSize());
}

bool Importer::run(const QString &mainPart, QString *error)
{
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    QDomDocument &dom = newDom();
    QDomElement root;
    QString why;
    if (!parsePart(mainPart, QStringLiteral("presentation"), "http://schemas.openxmlformats.org/presentationml/2006/main", &dom, &root, &why))
        return fail(QCoreApplication::translate("PptxImport", "The file has no presentation in it: %1").arg(why));
    m_doc.masters.clear();
    m_mainPart = mainPart;
    readSize(root);
    readPrintHeaderFooter(mainPart);
    m_defaultStyle = pChild(root, "defaultTextStyle");
    QStringList fontNotes;
    m_fonts = readEmbeddedFonts(m_pkg, mainPart, root, &fontNotes);
    for (const QString &text : std::as_const(fontNotes)) note(text);

    for (const QDomElement &id : office::children(pChild(root, "sldMasterIdLst"), office::ns::P, QStringLiteral("sldMasterId"))) {
        const office::Relationship rel = m_pkg.relationship(mainPart, office::attrNs(id, office::ns::R, QStringLiteral("id")));
        if (rel.id.isEmpty() || rel.external) continue;
        // A master the presentation lists again is read once.
        if (m_masterByPart.contains(rel.target.toLower())) {
            note(QCoreApplication::translate("PptxImport", "The slide master %1 is listed more than once; it is read once.").arg(shortName(rel.target)));
            continue;
        }
        if (m_masters.size() >= kMaxMasters) {
            note(QCoreApplication::translate("PptxImport", "Only the first %1 slide masters are read.").arg(kMaxMasters));
            break;
        }
        m_masterByPart.insert(rel.target.toLower(), readMaster(rel.target));
    }
    if (m_masters.empty()) return fail(QCoreApplication::translate("PptxImport", "The presentation has no slide master that can be read.") + QLatin1Char('\n') + m_notes.join(QLatin1Char('\n')));

    QHash<qint64, int> pageOfSlideId;
    QHash<QString, int> pageOfRel;   // for the custom shows, which name slides by relationship
    {
        int place = 0;
        for (const QDomElement &id : office::children(pChild(root, "sldIdLst"), office::ns::P, QStringLiteral("sldId"))) {
            if (place >= kMaxSlides) break;
            const office::Relationship rel = m_pkg.relationship(mainPart, office::attrNs(id, office::ns::R, QStringLiteral("id")));
            if (rel.id.isEmpty() || rel.external || m_slideNumbers.contains(rel.target.toLower())) continue;
            m_slideNumbers.insert(rel.target.toLower(), ++place);
        }
    }
    int number = 0;
    for (const QDomElement &id : office::children(pChild(root, "sldIdLst"), office::ns::P, QStringLiteral("sldId"))) {
        if (++number > kMaxSlides) {
            note(QCoreApplication::translate("PptxImport", "Only the first %1 slides are read.").arg(kMaxSlides));
            break;
        }
        const office::Relationship rel = m_pkg.relationship(mainPart, office::attrNs(id, office::ns::R, QStringLiteral("id")));
        if (rel.id.isEmpty() || rel.external) {
            note(QCoreApplication::translate("PptxImport", "Slide %1 was left out: the file names no part for it.").arg(number));
            continue;
        }
        // A slide the presentation lists again is read once.
        if (const int first = m_slideByPart.value(rel.target.toLower(), 0)) {
            note(QCoreApplication::translate("PptxImport", "Slide %1 was left out: it is slide %2 listed again.").arg(number).arg(first));
            continue;
        }
        m_slideByPart.insert(rel.target.toLower(), number);
        if (readSlide(number, rel.target)) {
            pageOfSlideId.insert(office::parseInt(office::attr(id, QStringLiteral("id")), -1), int(m_doc.pages.size()) - 1);
            pageOfRel.insert(rel.id, int(m_doc.pages.size()) - 1);
        }
    }
    if (!ensureASlide(m_doc)) return fail(QCoreApplication::translate("PptxImport", "The presentation has no slides."));
    readSections(root, pageOfSlideId);
    readShowSettings(root, pageOfRel);
    readViewSettings();
    {
        QStringList notes;
        readTableStyleDefs(tableStyles(), [](const QDomElement &e) { return standaloneXml(e); }, m_doc, &notes);
        for (const QString &text : std::as_const(notes)) note(text);
    }
    readReviewPart(m_pkg.part(reviewPartName()), m_doc);
    m_doc.appData[QStringLiteral("footers")] = m_footers;
    sayWhatRanOut();
    for (const QString &text : leftOutNotes(m_doc.imagesLeftOut, m_pkg.skippedCount())) note(text);
    if (error) {
        QStringList lines = m_notes;
        if (m_extraNotes) lines << QCoreApplication::translate("PptxImport", "And %1 more.").arg(m_extraNotes);
        *error = lines.join(QLatin1Char('\n'));
    }
    return true;
}

std::unique_ptr<Document> importPackage(const office::Package &pkg, QString *error)
{
    auto doc = std::make_unique<Document>();
    doc->slideText = true;
    doc->slidePictures = true;
    Importer importer(pkg, *doc);
    if (!importer.run(pkg.mainPart(), error)) return nullptr;
    // A macro project is kept as it was, to be written back in a macro-enabled kind; nothing in it is read or run.
    // (only a file of a macro-enabled kind has one: a plain file's link to a project is not taken, so that it can't be carried into a macro-enabled kind by Save As)
    const office::MacroProject macros = office::isMacroMainType(pkg.contentType(pkg.mainPart())) ? office::readMacroProject(pkg, pkg.mainPart()) : office::MacroProject();
    if (!macros.isEmpty()) doc->appData[QStringLiteral("macros")] = office::macroProjectToJson(macros);
    else if (macros.leftOut && error) *error += (error->isEmpty() ? QString() : QStringLiteral("\n")) + QCoreApplication::translate("PptxImport", "The macros in this file are too large to keep, and were left out.");
    // Custom XML parts (data for other programs) are not kept, but counted, so that Inspect Presentation can say the file had them.
    {
        static const QRegularExpression item(QStringLiteral("^/customXml/item[0-9]*\\.xml$"), QRegularExpression::CaseInsensitiveOption);
        int customXml = 0;
        for (const QString &name : pkg.partNames())
            if (item.match(name).hasMatch()) ++customXml;
        if (customXml > 0) doc->appData[QStringLiteral("customXmlItems")] = customXml;
    }
    // The presentation's own fonts are available for as long as it is open (see core/embeddedfonts.h).
    EmbeddedFonts::use(doc.get(), importer.takeFonts());
    doc->fromFile = true;   // what the file names outside itself is read only from beside it
    doc->props.setFromPackageProps(office::readPackageProps(pkg));
    comments::limitComments(*doc);
    // A presentation keeps only so many chart workbooks, of so many bytes (core/chartobject.h); a chart past them keeps its numbers.
    doc->chartWorkbooksNotKept = limitKeptWorkbooks(*doc);
    if (doc->chartWorkbooksNotKept > 0 && error)
        *error += (error->isEmpty() ? QString() : QStringLiteral("\n"))
                  + QCoreApplication::translate("PptxImport", "This file has more chart workbooks than %1 keeps (%2 in all, or %3 MB of them), so %n chart(s) past that keep only the numbers they show.", nullptr, doc->chartWorkbooksNotKept)
                        .arg(appInfo().name).arg(keptChartLimits().workbooks).arg(keptChartLimits().bytes >> 20);
    if (doc->commentsLeftOut > 0 && error)
        *error += (error->isEmpty() ? QString() : QStringLiteral("\n"))
                  + QCoreApplication::translate("PptxImport", "This file has more comments than %1 keeps (%2 threads in all, and %3 replies to each), so %4 past that were left out.").arg(appInfo().name).arg(comments::kMaxComments).arg(comments::kMaxReplies).arg(doc->commentsLeftOut);
    return doc;
}

// An older presentation is a compound file, as a package protected with a password is.
bool looksLikeCompoundFile(const QByteArray &bytes) { return bytes.startsWith(QByteArray::fromHex("D0CF11E0A1B11AE1")); }

QString olderFormat()
{
    return QCoreApplication::translate("PptxImport", "This file is in an older format, which %1 can't open yet.").arg(appInfo().name);
}

} // namespace

bool partLinksAreThere(const QByteArray &xml, const QSet<QString> &ids)
{
    QDomDocument dom;
    return office::parseXml(xml, &dom) && linksAreThere(dom.documentElement(), ids);
}

std::unique_ptr<Document> importPresentation(const QByteArray &bytes, QString *error)
{
    if (looksLikeCompoundFile(bytes)) {
        if (error) *error = olderFormat();
        return nullptr;
    }
    office::Package pkg;
    if (!pkg.read(bytes, error)) return nullptr;
    return importPackage(pkg, error);
}

std::unique_ptr<Document> importPresentationPackage(const office::Package &pkg, QString *error) { return importPackage(pkg, error); }

std::unique_ptr<Document> importPresentationFile(const QString &path, QString *error)
{
    office::Package pkg;
    if (!pkg.readFile(path, error)) {
        // The compound file's magic is the first thing in the file.
        QFile f(path);
        if (f.open(QIODevice::ReadOnly) && looksLikeCompoundFile(f.read(8)) && error) *error = olderFormat();
        return nullptr;
    }
    return importPackage(pkg, error);
}

PptxImportWork pptxImportWorkForTest() { return g_work; }

} // namespace jp::deck
