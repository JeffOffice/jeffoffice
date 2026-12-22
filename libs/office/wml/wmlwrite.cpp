// Writing a .docx: a wml::Document into its package. Elements are written in the order ECMA-376 gives, the parts the document kept
// are written as they were read, and the pieces that were kept as XML but whose partner is gone are left out so that what is written
// is whole (a field with no end, or a bookmark with no start, would make a program that opens the file complain).

#include "wml/wml.h"
#include "wml/oldlook.h"

#include "office/package.h"
#include "wml/xmltree.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <limits>
#include <algorithm>
#include <vector>

namespace jp::office::wml {

namespace {

// The columns of the grid a table's start lists (the ones the grid kept in a record of a change of it lists are not the table's).
int gridColumnsOf(QByteArray raw)
{
    for (qsizetype a = raw.indexOf("<w:tblGridChange"); a >= 0; a = raw.indexOf("<w:tblGridChange")) {
        const qsizetype e = raw.indexOf("</w:tblGridChange>", a);
        if (e < 0) {
            raw.truncate(a);
            break;
        }
        raw.remove(a, e + 18 - a);
    }
    return int(raw.count("<w:gridCol"));
}

// Whether a note reference's element says its mark follows (w:customMarkFollows is a boolean: 1, true, or on).
bool marksFollow(const QByteArray &element)
{
    static const QRegularExpression on(QStringLiteral("customMarkFollows\\s*=\\s*\"(?:1|true|on)\""));
    return on.match(QString::fromLatin1(element.left(1024))).hasMatch();
}

const char kXmlHead[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
const char kWNs[] = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
const char kRNs[] = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";

// The qualified name at the start of a start tag ("w:document").
QByteArray qnameOf(const QByteArray &startTag)
{
    int i = 1;
    while (i < startTag.size() && startTag[i] != ' ' && startTag[i] != '>' && startTag[i] != '/' && startTag[i] != '\t' && startTag[i] != '\r' && startTag[i] != '\n') ++i;
    return startTag.mid(1, i - 1);
}

// The start tag with the word processing namespace declared on the prefix "w", which the elements written here use.
QByteArray withW(QByteArray tag)
{
    if (!tag.contains("xmlns:w=")) {
        const int at = int(qnameOf(tag).size()) + 1;
        tag.insert(at, QByteArray(" xmlns:w=\"") + kWNs + "\"");
    }
    return tag;
}

// The prefixes of the namespaces word processing files use besides the main ones, with their names. A piece kept as XML may come from
// another file (copied across), whose root declared a prefix that this file's does not; the prefixes the pieces use are declared on the root.
const char *const kKnownPrefixes[][2] = {
    {"r", "http://schemas.openxmlformats.org/officeDocument/2006/relationships"},
    {"jwr", kTableDecorativeNamespace},
    {kOldLookPrefix, kOldLookNamespace},
    {"wp", "http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing"},
    {"a", "http://schemas.openxmlformats.org/drawingml/2006/main"},
    {"pic", "http://schemas.openxmlformats.org/drawingml/2006/picture"},
    {"c", "http://schemas.openxmlformats.org/drawingml/2006/chart"},
    {"dgm", "http://schemas.openxmlformats.org/drawingml/2006/diagram"},
    {"mc", "http://schemas.openxmlformats.org/markup-compatibility/2006"},
    {"m", "http://schemas.openxmlformats.org/officeDocument/2006/math"},
    {"v", "urn:schemas-microsoft-com:vml"},
    {"o", "urn:schemas-microsoft-com:office:office"},
    {"w10", "urn:schemas-microsoft-com:office:word"},
    {"w14", "http://schemas.microsoft.com/office/word/2010/wordml"},
    {"w15", "http://schemas.microsoft.com/office/word/2012/wordml"},
    {"wp14", "http://schemas.microsoft.com/office/word/2010/wordprocessingDrawing"},
    {"wps", "http://schemas.microsoft.com/office/word/2010/wordprocessingShape"},
    {"wpg", "http://schemas.microsoft.com/office/word/2010/wordprocessingGroup"},
    {"wpc", "http://schemas.microsoft.com/office/word/2010/wordprocessingCanvas"},
};

void collectPrefixes(const QByteArray &xml, QSet<QByteArray> *used)
{
    for (qsizetype at = xml.indexOf(':'); at > 0; at = xml.indexOf(':', at + 1)) {
        qsizetype from = at;
        while (from > 0 && ((xml[from - 1] >= 'a' && xml[from - 1] <= 'z') || (xml[from - 1] >= 'A' && xml[from - 1] <= 'Z') || (xml[from - 1] >= '0' && xml[from - 1] <= '9'))) --from;
        if (from == at || from == 0) continue;
        const char before = xml[from - 1];
        if (before != '<' && before != ' ' && before != '/') continue;
        used->insert(xml.mid(from, at - from));
    }
}

// The prefixes a start tag declares, read from its attributes (they may be separated by any white space).
QSet<QByteArray> declaredPrefixes(const QByteArray &tag)
{
    QSet<QByteArray> out;
    qsizetype i = 1;
    auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (i < tag.size() && !space(tag[i]) && tag[i] != '>' && tag[i] != '/') ++i;
    while (i < tag.size()) {
        while (i < tag.size() && space(tag[i])) ++i;
        if (i >= tag.size() || tag[i] == '>' || tag[i] == '/') break;
        const qsizetype nameAt = i;
        while (i < tag.size() && !space(tag[i]) && tag[i] != '=' && tag[i] != '>') ++i;
        const QByteArray name = tag.mid(nameAt, i - nameAt);
        while (i < tag.size() && space(tag[i])) ++i;
        if (i >= tag.size() || tag[i] != '=') continue;
        ++i;
        while (i < tag.size() && space(tag[i])) ++i;
        if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) continue;
        const char quote = tag[i++];
        while (i < tag.size() && tag[i] != quote) ++i;
        ++i;
        if (name.startsWith("xmlns:")) out.insert(name.mid(6));
    }
    return out;
}

// Where the value of the attribute `name` in a start tag lies (the quotes left out), read as XML reads it: either kind of quote, white space around the equals sign, and
// no match inside another attribute's value. False where the tag has no such attribute.
bool attributeValueRange(const QByteArray &tag, const QByteArray &name, qsizetype *from, qsizetype *to)
{
    qsizetype i = 1;
    auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (i < tag.size() && !space(tag[i]) && tag[i] != '>' && tag[i] != '/') ++i;
    while (i < tag.size()) {
        while (i < tag.size() && space(tag[i])) ++i;
        if (i >= tag.size() || tag[i] == '>' || tag[i] == '/') break;
        const qsizetype nameAt = i;
        while (i < tag.size() && !space(tag[i]) && tag[i] != '=' && tag[i] != '>') ++i;
        const QByteArray found = tag.mid(nameAt, i - nameAt);
        while (i < tag.size() && space(tag[i])) ++i;
        if (i >= tag.size() || tag[i] != '=') continue;
        ++i;
        while (i < tag.size() && space(tag[i])) ++i;
        if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) continue;
        const char quote = tag[i++];
        const qsizetype start = i;
        while (i < tag.size() && tag[i] != quote) ++i;
        if (i >= tag.size()) return false;
        if (found == name) {
            *from = start;
            *to = i;
            return true;
        }
        ++i;
    }
    return false;
}

// Says in the root's mc:Ignorable that the elements of the namespace with this prefix may be passed by (declaring mc where the root has not).
void ignorePrefix(QByteArray *tag, const char *prefix)
{
    if (!declaredPrefixes(*tag).contains("mc")) tag->insert(int(qnameOf(*tag).size()) + 1, " xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"");
    qsizetype from = 0, to = 0;
    if (!attributeValueRange(*tag, "mc:Ignorable", &from, &to)) {
        tag->insert(int(qnameOf(*tag).size()) + 1, QByteArray(" mc:Ignorable=\"") + prefix + "\"");
        return;
    }
    if (tag->mid(from, to - from).simplified().split(' ').contains(prefix)) return;
    tag->insert(to, QByteArray(" ") + prefix);
}

QByteArray withKnownPrefixes(QByteArray rootTag, const QVector<Block> &body, const SectionProps *last = nullptr)
{
    const QSet<QByteArray> declared = declaredPrefixes(rootTag);
    QSet<QByteArray> used;
    for (const Block &b : body) {
        if (b.isRaw) {
            collectPrefixes(b.raw, &used);
            continue;
        }
        for (const Inline &a : b.para.content) {
            if (a.kind != Inline::Text) collectPrefixes(a.raw, &used);
            // (A run's properties kept as XML: the OpenType choices of its font are the w14 ones.)
            for (const RawChild &c : a.props.extra) collectPrefixes(c.xml, &used);
        }
        if (b.para.props.markRun)
            for (const RawChild &c : b.para.props.markRun->extra) collectPrefixes(c.xml, &used);
        // (A section's references to its headers and footers are by relationship Id: r:id.)
        if (b.para.props.section)
            for (const RawChild &c : b.para.props.section->extra) collectPrefixes(c.xml, &used);
    }
    if (last)
        for (const RawChild &c : last->extra) collectPrefixes(c.xml, &used);
    for (const auto &known : kKnownPrefixes) {
        const QByteArray prefix(known[0]);
        if (!used.contains(prefix) || declared.contains(prefix)) continue;
        rootTag.insert(int(qnameOf(rootTag).size()) + 1, " xmlns:" + prefix + "=\"" + known[1] + "\"");
        // (A program that does not know the w14 elements a run holds is told to pass them by.)
        if (prefix == "w14") ignorePrefix(&rootTag, "w14");
        if (prefix == "w15") ignorePrefix(&rootTag, "w15");   // (the repeating section a content control makes)
        if (prefix == "jwr") ignorePrefix(&rootTag, "jwr");     // (the mark of a decorative table)
        if (prefix == kOldLookPrefix) ignorePrefix(&rootTag, kOldLookPrefix);   // (the mark of a change whose earlier look the file did not keep)
    }
    return rootTag;
}

constexpr quint64 coord(int block, int inl) { return (quint64(block) << 32) | quint32(inl + 1); }

// The value (w:val) of the first element of `name` in a start of a table's row or cell kept as written, or `none`.
int rawVal(const QByteArray &raw, const char *name, int none = 0)
{
    const qsizetype at = raw.indexOf(QByteArray("<w:") + name);
    if (at < 0) return none;
    const qsizetype end = raw.indexOf('>', at), val = raw.indexOf("w:val=\"", at);
    if (end < 0 || val < 0 || val > end) return none;
    const qsizetype from = val + 7, to = raw.indexOf('"', from);
    bool ok = false;
    const int v = to > from ? raw.mid(from, to - from).toInt(&ok) : 0;
    return ok ? std::clamp(v, 0, 1000) : none;
}

// The start of a row (and its properties) with the number of grid columns it leaves empty at the end said to be `total`.
QByteArray withGridAfter(const QByteArray &raw, int total)
{
    const QByteArray element = "<w:gridAfter w:val=\"" + QByteArray::number(total) + "\"/>";
    if (const qsizetype at = raw.indexOf("<w:gridAfter"); at >= 0) {
        const qsizetype end = raw.indexOf('>', at);
        return end > at && raw[end - 1] == '/' ? raw.left(at) + element + raw.mid(end + 1) : raw;
    }
    if (const qsizetype at = raw.indexOf("<w:trPr>"); at >= 0) return raw.left(at + 8) + element + raw.mid(at + 8);
    if (raw.contains("trPr")) return raw;   // (in a prefix of its own, or with attributes: left as it is)
    return raw + "<w:trPr>" + element + "</w:trPr>";
}

// Which of the pieces kept as XML are written: the ones whose partners are there.
class Whole {
public:
    explicit Whole(const Document &doc) : Whole(doc.body) {}
    explicit Whole(const QVector<Block> &body)
    {
        const int n = int(body.size());
        m_blocks.assign(n, true);
        m_inlines.resize(n);
        for (int b = 0; b < n; ++b) m_inlines[b].assign(body[b].para.content.size(), true);

        // Tags with a start and an end (hyperlink, content controls...), in the body and in each paragraph. An end closes the nearest start of its
        // tag that is open; a start that is open above that one (a stray one, from a copy that took the start of a tag and not its end) is left
        // out, and the pair is kept.
        QVector<int> stack;
        for (int b = 0; b < n; ++b) {
            const Block &blk = body[b];
            if (blk.isRaw) {
                if (blk.role == Inline::Open) {
                    stack.push_back(b);
                } else if (blk.role == Inline::Close) {
                    // (The end of a tag that is not a table's part is not looked for past the start of a table, a row, or a cell: a content control inside a table is closed
                    // inside it, and an end whose start is not in the table is a stray one, which closes nothing outside.)
                    auto tablePart = [](const QString &tag) { return tag == QLatin1String("tbl") || tag == QLatin1String("tr") || tag == QLatin1String("tc"); };
                    int at = int(stack.size()) - 1;
                    while (at >= 0 && body[stack[at]].tag != blk.tag) {
                        if (!tablePart(blk.tag) && tablePart(body[stack[at]].tag)) {
                            at = -1;
                            break;
                        }
                        --at;
                    }
                    if (at < 0) {
                        m_blocks[b] = false;
                    } else {
                        for (int k = at + 1; k < stack.size(); ++k) m_blocks[stack[k]] = false;
                        stack.resize(at);
                    }
                }
                continue;
            }
            QVector<int> inner;
            const auto &content = blk.para.content;
            for (int i = 0; i < content.size(); ++i) {
                if (content[i].kind != Inline::ParaAtom) continue;
                if (content[i].role == Inline::Open) {
                    inner.push_back(i);
                } else if (content[i].role == Inline::Close) {
                    int at = int(inner.size()) - 1;
                    while (at >= 0 && content[inner[at]].tag != content[i].tag) --at;
                    if (at < 0) {
                        m_inlines[b][i] = false;
                    } else {
                        for (int k = at + 1; k < inner.size(); ++k) m_inlines[b][inner[k]] = false;
                        inner.resize(at);
                    }
                }
            }
            for (int i : std::as_const(inner)) m_inlines[b][i] = false;
        }
        for (int b : std::as_const(stack)) m_blocks[b] = false;

        // Bookmarks and ranges begin before they end. A start and an end may be on either side of a piece kept as XML (a bookmark that begins in
        // a paragraph and ends in a table): what is inside such a piece is read as written, and can't be left out, but its partner can be
        // found. A start that has no end, and an end that has no start, are left out. An Id used by two bookmarks is a mistake that a
        // program may have made (it is no use for telling them apart): the second bookmark stays and has an Id of its own; and so does the
        // second revision mark (w:ins, w:del) of an Id.
        struct Event { QString kind, id; bool start; int block, inl; bool droppable; bool moved = false; };   // (moved: inside the old place of a tracked move)
        QVector<Event> events;
        struct OldReference { QString id; int block, inl; };
        QVector<OldReference> oldReferences;   // the references of comments in the old place of a tracked move
        long long mostId = 0;
        auto noteId = [&](const QString &id) {
            bool ok = false;
            const long long v = id.toLongLong(&ok);
            if (ok) mostId = std::max(mostId, v);
        };
        auto base = [](const QString &tag, bool *start) {
            static const char *const pairs[][2] = {{"bookmarkStart", "bookmarkEnd"},
                                                   {"commentRangeStart", "commentRangeEnd"},
                                                   {"permStart", "permEnd"},
                                                   {"moveFromRangeStart", "moveFromRangeEnd"},
                                                   {"moveToRangeStart", "moveToRangeEnd"}};
            for (const auto &p : pairs) {
                if (tag == QLatin1String(p[0])) { *start = true; return QString::fromLatin1(p[0]); }
                if (tag == QLatin1String(p[1])) { *start = false; return QString::fromLatin1(p[0]); }
            }
            return QString();
        };
        auto isRevision = [](const QString &tag) { return tag == QLatin1String("ins") || tag == QLatin1String("del") || tag == QLatin1String("moveFrom") || tag == QLatin1String("moveTo"); };
        QVector<Event> revisions;
        auto add = [&](const QString &tag, const QString &id, int block, int inl, bool droppable, bool moved = false) {
            noteId(id);
            bool start = false;
            const QString kind = base(tag, &start);
            if (!kind.isEmpty()) events.push_back({kind, id, start, block, inl, droppable, moved});
        };
        auto scanRaw = [&](const QByteArray &raw, int block) {
            if (!raw.contains("bookmark") && !raw.contains("commentRange") && !raw.contains("perm") && !raw.contains("moveFromRange") && !raw.contains("moveToRange") && !raw.contains("w:id")) return;
            for (qsizetype at = raw.indexOf('<'); at >= 0; at = raw.indexOf('<', at + 1)) {
                qsizetype e = at + 1;
                while (e < raw.size() && raw[e] != ' ' && raw[e] != '/' && raw[e] != '>' && raw[e] != '\r' && raw[e] != '\n' && raw[e] != '\t') ++e;
                const QByteArray qname = raw.mid(at + 1, e - at - 1);
                const QByteArray local = qname.mid(qname.indexOf(':') + 1);
                const QString tag = QString::fromLatin1(local);
                bool start = false;
                const bool pair = !base(tag, &start).isEmpty();
                if (!pair && !isRevision(tag)) continue;
                const qsizetype close = raw.indexOf('>', e);
                if (close < 0) break;
                const qsizetype idAt = raw.indexOf(":id=\"", e);
                QString id;
                if (idAt >= 0 && idAt < close) {
                    const qsizetype from = idAt + 5, to = raw.indexOf('"', from);
                    if (to > from && to <= close) id = QString::fromLatin1(raw.mid(from, to - from));
                }
                noteId(id);
                if (pair) events.push_back({base(tag, &start), id, start, block, -2, false});
            }
        };
        for (int b = 0; b < n; ++b) {
            const Block &blk = body[b];
            if (blk.isRaw) {
                if (blk.role == Inline::Open || blk.role == Inline::Close) {
                    if (blk.role == Inline::Open && isRevision(blk.tag)) {
                        noteId(blk.key);
                        revisions.push_back({blk.tag, blk.key, true, b, -1, true});
                    } else if (blk.tag == QLatin1String("tbl") || blk.tag == QLatin1String("tr") || blk.tag == QLatin1String("tc")) {
                        // (What the start of a table, a row, or a cell holds as written, which a bookmark between a table's properties and its first row is: it can't be left out, but
                        // its partner is found.)
                        scanRaw(blk.raw, b);
                    }
                } else {
                    bool start = false;
                    if (!base(blk.tag, &start).isEmpty()) add(blk.tag, blk.key, b, -1, true);
                    else scanRaw(blk.raw, b);
                }
                continue;
            }
            int movedAway = 0;
            for (int i = 0; i < blk.para.content.size(); ++i) {
                const Inline &a = blk.para.content[i];
                if (a.kind == Inline::ParaAtom && a.tag == QLatin1String("moveFrom") && a.role != Inline::Single) movedAway = std::max(0, movedAway + (a.role == Inline::Open ? 1 : -1));
                if (a.kind == Inline::RunAtom && movedAway > 0 && a.tag == QLatin1String("commentReference")) {
                    const qsizetype at = a.raw.indexOf(":id=\""), to = at < 0 ? -1 : a.raw.indexOf('"', at + 5);
                    if (to > at) oldReferences.push_back({QString::fromLatin1(a.raw.mid(at + 5, to - at - 5)), b, i});
                } else if (a.kind == Inline::ParaAtom && a.role == Inline::Single) {
                    add(a.tag, a.key, b, i, true, movedAway > 0);
                } else if (a.kind == Inline::ParaAtom && a.role == Inline::Open && isRevision(a.tag)) {
                    noteId(a.key);
                    revisions.push_back({a.tag, a.key, true, b, i, true});
                }
            }
        }
        auto drop = [&](int b, int i) {
            if (i == -1) m_blocks[b] = false;
            else if (i >= 0) m_inlines[b][i] = false;
        };
        // The starts and ends of each Id, paired the way they nest (an end closes the last start of its Id that is open).
        struct Pair { Event start; const Event *end = nullptr; };
        QVector<Pair> pairs;
        QHash<QString, QVector<int>> open;   // the pairs that have no end yet, by kind and Id
        for (const Event &ev : std::as_const(events)) {
            const QString key = ev.kind + QLatin1Char('/') + ev.id;
            if (ev.start) {
                open[key].push_back(int(pairs.size()));
                pairs.push_back({ev, nullptr});
            } else {
                auto it = open.find(key);
                if (it == open.end() || it->isEmpty()) {
                    if (ev.droppable) drop(ev.block, ev.inl);   // an end with no start
                    continue;
                }
                pairs[it->takeLast()].end = &ev;
            }
        }
        // A start with no end is left out (one inside a kept piece can't be).
        QHash<QString, QVector<int>> byId;
        QSet<QString> keptOutsideOldPlace;
        for (int i = 0; i < pairs.size(); ++i) {
            const Pair &pr = pairs[i];
            if (!pr.end) {
                if (pr.start.droppable) drop(pr.start.block, pr.start.inl);
                continue;
            }
            byId[pr.start.kind + QLatin1Char('/') + pr.start.id].push_back(i);
        }
        // An Id used by more than one bookmark: the one that has an end inside a kept piece (whose Id can't change), or the first, keeps it; each
        // of the others has an Id of its own if it can (its start and its end are both in paragraphs), and else is left out. The others of a
        // kind that is tied to what has the Id (comment ranges) are left out.
        for (auto it = byId.cbegin(); it != byId.cend(); ++it) {
            if (it->size() < 2) continue;
            int owner = it->first();
            // (A comment is written once, in the new place of a tracked move: the old place has no range of it and no reference. Reading the file back puts the range into the old place again.)
            const bool comment = it.key().startsWith(QLatin1String("commentRangeStart/"));
            if (comment)
                for (int i : it.value())
                    if (!pairs[i].start.moved) {
                        owner = i;
                        break;
                    }
            if (comment && !pairs[owner].start.moved) keptOutsideOldPlace.insert(pairs[owner].start.id);
            for (int i : it.value())
                if (!pairs[i].start.droppable || !pairs[i].end->droppable) {
                    owner = i;
                    break;
                }
            for (int i : it.value()) {
                if (i == owner) continue;
                const Pair &pr = pairs[i];
                if (pr.start.kind == QLatin1String("bookmarkStart") && pr.start.droppable && pr.end->droppable) {
                    const QByteArray id = QByteArray::number(++mostId);
                    m_newId.insert(coord(pr.start.block, pr.start.inl), id);
                    m_newId.insert(coord(pr.end->block, pr.end->inl), id);
                } else {
                    if (pr.start.droppable) drop(pr.start.block, pr.start.inl);
                    if (pr.end->droppable) drop(pr.end->block, pr.end->inl);
                }
            }
        }
        for (const OldReference &r : std::as_const(oldReferences))
            if (keptOutsideOldPlace.contains(r.id)) m_inlines[r.block][r.inl] = false;
        // (An end that came for a start of a raw piece, and the like, that never ended, is the piece's own.)
        QSet<QString> usedRevisions;
        for (const Event &r : std::as_const(revisions)) {
            if (r.id.isEmpty()) continue;
            if (usedRevisions.contains(r.id)) {
                m_newId.insert(coord(r.block, r.inl), QByteArray::number(++mostId));
            } else {
                usedRevisions.insert(r.id);
            }
        }

        // Fields: a begin, its code, its separator, and its end go together or not at all.
        struct Field { QVector<QPair<int, int>> pieces; bool separated = false; };
        QVector<Field> fields;
        for (int b = 0; b < n; ++b) {
            const auto &content = body[b].para.content;
            for (int i = 0; i < content.size(); ++i) {
                const Inline &a = content[i];
                if (a.kind != Inline::RunAtom || (a.tag != QLatin1String("fldChar") && a.tag != QLatin1String("instrText"))) continue;
                m_inlines[b][i] = false;
                if (a.tag == QLatin1String("instrText")) {
                    if (!fields.isEmpty() && !fields.back().separated) fields.back().pieces.push_back({b, i});
                } else if (a.key == QLatin1String("begin")) {
                    if (fields.size() < 200) fields.push_back(Field{{{b, i}}, false});
                } else if (a.key == QLatin1String("separate")) {
                    if (!fields.isEmpty() && !fields.back().separated) {
                        fields.back().separated = true;
                        fields.back().pieces.push_back({b, i});
                    }
                } else if (a.key == QLatin1String("end")) {
                    if (!fields.isEmpty()) {
                        fields.back().pieces.push_back({b, i});
                        for (const auto &piece : std::as_const(fields.back().pieces)) m_inlines[piece.first][piece.second] = true;
                        fields.removeLast();
                    }
                }
            }
        }

        // A row whose cells and gaps stop short of the table's grid: a reader repairs it. It says it leaves the end of the grid empty.
        struct Frame { int grid = 0, row = -1, covered = 0, cells = 0, after = 0; };
        QVector<Frame> tables;
        for (int b = 0; b < n; ++b) {
            const Block &blk = body[b];
            if (!blk.isRaw || !m_blocks[b] || blk.role == Inline::Single) continue;
            const bool opens = blk.role == Inline::Open;
            if (blk.tag == QLatin1String("tbl")) {
                if (opens) tables.push_back(Frame{gridColumnsOf(blk.raw), -1, 0, 0, 0});
                else if (!tables.isEmpty()) tables.removeLast();
            } else if (blk.tag == QLatin1String("tr") && !tables.isEmpty()) {
                Frame &t = tables.last();
                if (opens) {
                    t.row = b;
                    t.after = rawVal(blk.raw, "gridAfter");
                    t.covered = rawVal(blk.raw, "gridBefore") + t.after;
                    t.cells = 0;
                } else {
                    if (t.row >= 0 && t.cells > 0 && t.grid > 0 && t.covered < t.grid) m_gridAfter.insert(t.row, t.after + t.grid - t.covered);
                    t.row = -1;
                }
            } else if (blk.tag == QLatin1String("tc") && opens && !tables.isEmpty() && tables.last().row >= 0) {
                ++tables.last().cells;
                tables.last().covered += std::max(1, rawVal(blk.raw, "gridSpan", 1));
            }
        }
    }

    bool block(int b) const { return m_blocks[b]; }
    // The start of the row at block `b` as it is written: the same, unless the row stops short of the grid.
    QByteArray rowStart(int b, const QByteArray &raw) const
    {
        const auto it = m_gridAfter.constFind(b);
        return it == m_gridAfter.cend() ? raw : withGridAfter(raw, it.value());
    }
    bool inlineKept(int b, int i) const { return m_inlines[b][i]; }
    // The Id a kept piece is written with when it isn't the one it was read with (inl -1 for a body element); empty for none.
    QByteArray newId(int b, int i) const
    {
        const auto it = m_newId.constFind(coord(b, i));
        return it == m_newId.cend() ? QByteArray() : it.value();
    }

private:
    std::vector<bool> m_blocks;
    QVector<std::vector<bool>> m_inlines;
    QHash<quint64, QByteArray> m_newId;
    QHash<int, int> m_gridAfter;
};

// A kept element's text with the value of its first Id attribute replaced.
QByteArray withId(const QByteArray &raw, const QByteArray &id)
{
    if (id.isEmpty()) return raw;
    const qsizetype tagEnd = raw.indexOf('>');
    const qsizetype at = raw.indexOf(":id=\"");
    if (at < 0 || (tagEnd >= 0 && at > tagEnd)) return raw;
    const qsizetype from = at + 5, to = raw.indexOf('"', from);
    if (to < 0) return raw;
    return raw.left(from) + id + raw.mid(to);
}

// Text made fit for a w:t: the characters XML has no place for left out.
QString xmlSafe(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (const QChar c : s) {
        const ushort u = c.unicode();
        if (u < 0x20 && u != 9 && u != 10 && u != 13) continue;
        if (u == 0xFFFE || u == 0xFFFF) continue;
        out += c;
    }
    return out;
}

void writeRunText(QByteArray &out, const RunProps &props, const QString &text, bool deleted = false)
{
    const QByteArray rpr = runPropsXml(props);
    out += "<w:r>";
    if (!rpr.isEmpty()) out += "<w:rPr>" + rpr + "</w:rPr>";
    QString seg;
    auto flush = [&] {
        if (seg.isEmpty()) return;
        out += deleted ? "<w:delText xml:space=\"preserve\">" + escapeXml(xmlSafe(seg)) + "</w:delText>" : "<w:t xml:space=\"preserve\">" + escapeXml(xmlSafe(seg)) + "</w:t>";
        seg.clear();
    };
    for (const QChar c : text) {
        const ushort u = c.unicode();
        if (u == '\t') { flush(); out += "<w:tab/>"; }
        else if (u == QChar::LineSeparator || u == '\n') { flush(); out += "<w:br/>"; }
        else if (u == 0x000C) { flush(); out += "<w:br w:type=\"page\"/>"; }
        else if (u == 0x000E) { flush(); out += "<w:br w:type=\"column\"/>"; }
        else if (u == 0x2011) { flush(); out += "<w:noBreakHyphen/>"; }
        else if (u == 0x00AD) { flush(); out += "<w:softHyphen/>"; }
        else seg += c;
    }
    flush();
    out += "</w:r>";
}

// The runs of `xml` (written as the program writes them: `<w:r><w:rPr>`) without their properties, which can hold a w:rPr of their own (a recorded change of them).
QByteArray withoutRunProperties(const QByteArray &xml)
{
    static const QByteArray start = "<w:r><w:rPr>", open = "<w:rPr>", close = "</w:rPr>";
    QByteArray out;
    qsizetype from = 0;
    for (;;) {
        const qsizetype at = xml.indexOf(start, from);
        if (at < 0) break;
        qsizetype p = at + start.size();
        for (int depth = 1; depth > 0;) {
            const qsizetype nextOpen = xml.indexOf(open, p), nextClose = xml.indexOf(close, p);
            if (nextClose < 0) return xml;   // (not as written: left as it is)
            if (nextOpen >= 0 && nextOpen < nextClose) {
                ++depth;
                p = nextOpen + open.size();
            } else {
                --depth;
                p = nextClose + close.size();
            }
        }
        out += xml.mid(from, at - from) + "<w:r>";
        from = p;
    }
    return out + xml.mid(from);
}

// A field the program edits as one piece (kFieldGroupTag) is the runs that make it. As the program made it, the runs keep the properties they have; once its atom's properties are not
// what they were (`look`: the field was formatted), they are every run's.
QByteArray fieldGroupXml(const QByteArray &raw, const RunProps &props, const QByteArray &look)
{
    const QByteArray rpr = runPropsXml(props);
    // (As it was made: the runs have their own properties. Given a look, every run has it.)
    if (rpr == look || raw.contains("txbxContent")) return raw;
    QByteArray out = withoutRunProperties(raw);
    if (rpr.isEmpty()) return out;
    out.replace("<w:r>", "<w:r><w:rPr>" + rpr + "</w:rPr>");
    return out;
}

// The content [from, to) of paragraph `b` as XML. `whole` says which pieces kept as XML are written (all of them without).
void writeInlines(QByteArray &out, const QVector<Inline> &content, qsizetype from, qsizetype to, qsizetype b, const Whole *whole)
{
    // Runs of text with the same properties are one run (those that pieces kept as XML, left out above, had kept apart, too).
    QString pending;
    const RunProps *pendingProps = nullptr;
    // Whether the words are in a tracked deletion (w:del, or text moved away), which has them as w:delText.
    int deletedDepth = 0;
    auto deletes = [](const Inline &x) { return x.kind == Inline::ParaAtom && (x.tag == QLatin1String("del") || x.tag == QLatin1String("moveFrom")); };
    for (qsizetype i = 0; i < from && i < content.size(); ++i)
        if (deletes(content[i]) && !(whole && !whole->inlineKept(int(b), int(i)))) deletedDepth = std::max(0, deletedDepth + (content[i].role == Inline::Open ? 1 : content[i].role == Inline::Close ? -1 : 0));
    auto flush = [&] {
        if (!pendingProps) return;
        writeRunText(out, *pendingProps, pending, deletedDepth > 0);
        pendingProps = nullptr;
        pending.clear();
    };
    qsizetype markAt = -1;   // the text after a note's reference whose first characters are its mark, which is written in the run of the reference, and how long it is
    qsizetype markLength = 0;
    for (qsizetype i = from; i < to && i < content.size(); ++i) {
        if (whole && !whole->inlineKept(int(b), int(i))) continue;
        const Inline &a = content[i];
        if (deletes(a) && a.role != Inline::Single) {
            flush();
            deletedDepth = std::max(0, deletedDepth + (a.role == Inline::Open ? 1 : -1));
        }
        if (a.kind == Inline::Text) {
            const QString text = i == markAt ? a.text.mid(int(markLength)) : a.text;
            if (text.isEmpty()) continue;
            if (pendingProps && *pendingProps == a.props) {
                pending += text;
            } else {
                flush();
                pendingProps = &a.props;
                pending = text;
            }
            continue;
        }
        flush();
        if (a.kind == Inline::RunAtom) {
            const QByteArray rpr = runPropsXml(a.props);
            out += "<w:r>";
            if (!rpr.isEmpty()) out += "<w:rPr>" + rpr + "</w:rPr>";
            // (A note's reference that says its mark follows has the mark in its own run: w:customMarkFollows names the next child of the run.)
            if ((a.tag == QLatin1String("footnoteReference") || a.tag == QLatin1String("endnoteReference")) && !a.display.isEmpty() && marksFollow(a.raw) && deletedDepth == 0 && i + 1 < content.size() &&
                content[i + 1].kind == Inline::Text && content[i + 1].text.startsWith(a.display) && !(whole && !whole->inlineKept(int(b), int(i + 1)))) {
                out += a.raw + "<w:t xml:space=\"preserve\">" + escapeXml(xmlSafe(a.display)) + "</w:t></w:r>";
                markAt = i + 1;
                markLength = a.display.size();
                continue;
            }
            // (The code of a field is w:delInstrText inside a deletion and w:instrText outside one, whichever the file had.)
            if (a.tag == QLatin1String("instrText") || a.tag == QLatin1String("delInstrText")) {
                QByteArray raw = a.raw;
                if (deletedDepth > 0) raw.replace("<w:instrText", "<w:delInstrText").replace("</w:instrText>", "</w:delInstrText>");
                else raw.replace("<w:delInstrText", "<w:instrText").replace("</w:delInstrText>", "</w:instrText>");
                out += raw + "</w:r>";
            } else {
                out += a.raw + "</w:r>";
            }
        } else if (a.tag == kFieldGroupTag) {
            out += fieldGroupXml(a.raw, a.props, a.look);
        } else {
            out += whole ? withId(a.raw, whole->newId(int(b), int(i))) : a.raw;
        }
    }
    flush();
}

// Block `b` of a body as XML. `whole` says which pieces kept as XML are written (all of them without).
void writeBlock(QByteArray &out, const Block &blk, qsizetype b, const Whole *whole)
{
    {
        if (whole && !whole->block(int(b))) return;
        if (blk.isRaw) {
            out += whole ? withId(blk.tag == QLatin1String("tr") && blk.role == Inline::Open ? whole->rowStart(int(b), blk.raw) : blk.raw, whole->newId(int(b), -1)) : blk.raw;
            return;
        }
        out += "<w:p" + blk.para.attrs + ">";
        const QByteArray ppr = paraPropsXml(blk.para.props);
        if (!ppr.isEmpty()) out += "<w:pPr>" + ppr + "</w:pPr>";
        writeInlines(out, blk.para.content, 0, blk.para.content.size(), b, whole);
        out += "</w:p>";
    }
}

// The blocks [from, to) of a body as XML.
void writeBlocks(QByteArray &out, const QVector<Block> &body, qsizetype from, qsizetype to, const Whole *whole)
{
    for (qsizetype b = from; b < to; ++b) writeBlock(out, body[b], b, whole);
}

// The blocks of a body (or of a header, footer, or note part) as XML: a table that is as it was read (its blocks come to the fingerprint they had) is written as it was.
void writeBodyBlocks(QByteArray &out, const QVector<Block> &body, const Whole &whole)
{
    const qsizetype n = body.size();
    for (qsizetype b = 0; b < n; ++b) {
        const Block &blk = body[b];
        // A table that is as it was read (its blocks come to the fingerprint they had) is written as it was: what the writing of a body leaves out or gives an Id of its own (a
        // bookmark with no end, a second of an Id) is the file's own in a table nobody changed, and the fingerprint was taken of the blocks as they are.
        if (blk.isRaw && blk.role == Inline::Open && blk.tag == QLatin1String("tbl") && blk.table && !blk.table->original.isEmpty() && whole.block(int(b))) {
            qsizetype depth = 0, end = b;
            for (; end < n; ++end) {
                const Block &x = body[end];
                if (!x.isRaw || x.tag != QLatin1String("tbl")) continue;
                depth += x.role == Inline::Open ? 1 : x.role == Inline::Close ? -1 : 0;
                if (depth == 0) break;
            }
            if (end < n) {
                QByteArray piece;
                writeBlocks(piece, body, b, end + 1, nullptr);
                if (QCryptographicHash::hash(piece, QCryptographicHash::Sha1) == blk.table->fingerprint) {
                    out += blk.table->original;
                    b = end;
                    continue;
                }
            }
        }
        writeBlocks(out, body, b, b + 1, &whole);
    }
}

QByteArray documentXml(const Document &doc)
{
    const Whole whole(doc);
    QByteArray out;
    out.reserve(1 << 16);
    out += kXmlHead;
    QByteArray root = doc.rootStart;
    if (root.isEmpty()) root = QByteArray("<w:document xmlns:w=\"") + kWNs + "\" xmlns:r=\"" + kRNs + "\">";
    root = withKnownPrefixes(withW(root), doc.body, &doc.lastSection);
    out += root;
    out += doc.beforeBody;
    out += "<w:body>";
    writeBodyBlocks(out, doc.body, whole);
    out += sectionPropsXml(doc.lastSection);
    out += "</w:body>";
    out += doc.afterBody;
    out += "</" + qnameOf(root) + ">";
    return out;
}

QByteArray stylesXml(const StyleSheet &sheet)
{
    if (!sheet.original.isEmpty() && !sheet.modified) return sheet.original;
    QByteArray out = kXmlHead;
    QByteArray root = sheet.rootStart.isEmpty() ? QByteArray("<w:styles xmlns:w=\"") + kWNs + "\">" : sheet.rootStart;
    root = withW(root);
    out += root;
    if (!sheet.docDefaults.isEmpty()) {
        out += sheet.docDefaults;
    } else {
        out += "<w:docDefaults>";
        const QByteArray r = runPropsXml(sheet.defaultRun), p = paraPropsXml(sheet.defaultPara);
        if (!r.isEmpty()) out += "<w:rPrDefault><w:rPr>" + r + "</w:rPr></w:rPrDefault>";
        if (!p.isEmpty()) out += "<w:pPrDefault><w:pPr>" + p + "</w:pPr></w:pPrDefault>";
        out += "</w:docDefaults>";
    }
    out += sheet.latentStyles;
    for (const Style &s : sheet.styles) out += s.raw.isEmpty() ? styleXml(s) : s.raw;
    out += "</" + qnameOf(root) + ">";
    return out;
}

QByteArray numberingXml(const Numbering &num)
{
    if (!num.original.isEmpty() && !num.modified) return num.original;
    QByteArray out = kXmlHead;
    QByteArray root = num.rootStart.isEmpty() ? QByteArray("<w:numbering xmlns:w=\"") + kWNs + "\">" : num.rootStart;
    root = withW(root);
    // (A picture bullet's shape names the prefixes v, r, and o: a part made new has none of them on its root.)
    if (num.prefix.contains("<v:") || num.prefix.contains("r:id")) {
        QByteArray add;
        for (const auto &ns : {std::pair<const char *, const char *>{"v", "urn:schemas-microsoft-com:vml"}, {"o", "urn:schemas-microsoft-com:office:office"},
                               {"r", "http://schemas.openxmlformats.org/officeDocument/2006/relationships"}})
            if (!root.contains(QByteArray(" xmlns:") + ns.first + "=")) add += QByteArray(" xmlns:") + ns.first + "=\"" + ns.second + "\"";
        const int close = root.lastIndexOf('>');
        if (!add.isEmpty() && close > 0) root.insert(root.endsWith("/>") ? close - 1 : close, add);
    }
    out += root;
    out += num.prefix;
    for (const AbstractNum &a : num.abstracts) {
        if (!a.raw.isEmpty()) {
            out += a.raw;
            continue;
        }
        out += "<w:abstractNum w:abstractNumId=\"" + QByteArray::number(a.id) + "\">" + a.head;
        if (a.head.isEmpty()) {
            out += "<w:multiLevelType w:val=\"" + escapeXml(a.multiLevelType.isEmpty() ? QStringLiteral("hybridMultilevel") : a.multiLevelType, true) + "\"/>";
            if (!a.styleLink.isEmpty()) out += "<w:styleLink w:val=\"" + escapeXml(a.styleLink, true) + "\"/>";
            if (!a.numStyleLink.isEmpty()) out += "<w:numStyleLink w:val=\"" + escapeXml(a.numStyleLink, true) + "\"/>";
        }
        for (int i = 0; i < 9; ++i) {
            const Level &l = a.levels[i];
            if (!l.present) continue;
            out += "<w:lvl w:ilvl=\"" + QByteArray::number(i) + "\"";
            if (!l.tplc.isEmpty()) out += " w:tplc=\"" + escapeXml(l.tplc, true) + "\"";
            if (l.tentative) out += " w:tentative=\"1\"";
            out += ">";
            out += "<w:start w:val=\"" + QByteArray::number(l.start) + "\"/>";
            out += "<w:numFmt w:val=\"" + escapeXml(l.numFmt, true) + "\"/>";
            if (l.restart) out += "<w:lvlRestart w:val=\"" + QByteArray::number(*l.restart) + "\"/>";
            if (!l.pStyle.isEmpty()) out += "<w:pStyle w:val=\"" + escapeXml(l.pStyle, true) + "\"/>";
            if (l.legal) out += "<w:isLgl/>";
            if (l.suff != QLatin1String("tab")) out += "<w:suff w:val=\"" + escapeXml(l.suff, true) + "\"/>";
            out += "<w:lvlText w:val=\"" + escapeXml(l.text, true) + "\"/>";
            if (l.picBullet) out += "<w:lvlPicBulletId w:val=\"" + QByteArray::number(*l.picBullet) + "\"/>";
            out += "<w:lvlJc w:val=\"" + escapeXml(l.jc, true) + "\"/>";
            const QByteArray p = paraPropsXml(l.pPr), r = runPropsXml(l.rPr);
            if (!p.isEmpty()) out += "<w:pPr>" + p + "</w:pPr>";
            if (!r.isEmpty()) out += "<w:rPr>" + r + "</w:rPr>";
            out += "</w:lvl>";
        }
        out += a.tail + "</w:abstractNum>";
    }
    for (const Num &n : num.nums) {
        if (!n.raw.isEmpty()) {
            out += n.raw;
            continue;
        }
        out += "<w:num w:numId=\"" + QByteArray::number(n.id) + "\"><w:abstractNumId w:val=\"" + QByteArray::number(n.abstractId) + "\"/>";
        for (auto it = n.startOverrides.cbegin(); it != n.startOverrides.cend(); ++it)
            out += "<w:lvlOverride w:ilvl=\"" + QByteArray::number(it.key()) + "\"><w:startOverride w:val=\"" + QByteArray::number(it.value()) + "\"/></w:lvlOverride>";
        out += "</w:num>";
    }
    out += num.suffix;
    out += "</" + qnameOf(root) + ">";
    return out;
}

} // namespace

QByteArray styleXml(const Style &s)
{
    QByteArray out;
    out += "<w:style w:type=\"" + escapeXml(s.type, true) + "\"";
    if (s.isDefault) out += " w:default=\"1\"";
    if (s.customStyle) out += " w:customStyle=\"1\"";
    out += " w:styleId=\"" + escapeXml(s.id, true) + "\"" + s.attrs + ">";
    out += "<w:name w:val=\"" + escapeXml(s.name.isEmpty() ? s.id : s.name, true) + "\"/>";
    out += s.aliases;
    if (!s.basedOn.isEmpty()) out += "<w:basedOn w:val=\"" + escapeXml(s.basedOn, true) + "\"/>";
    if (!s.next.isEmpty()) out += "<w:next w:val=\"" + escapeXml(s.next, true) + "\"/>";
    if (!s.link.isEmpty()) out += "<w:link w:val=\"" + escapeXml(s.link, true) + "\"/>";
    if (s.autoRedefine) out += "<w:autoRedefine/>";
    if (s.hidden) out += "<w:hidden/>";
    if (s.uiPriority) out += "<w:uiPriority w:val=\"" + QByteArray::number(*s.uiPriority) + "\"/>";
    if (s.semiHidden) out += "<w:semiHidden/>";
    if (s.unhideWhenUsed) out += "<w:unhideWhenUsed/>";
    if (s.qFormat) out += "<w:qFormat/>";
    out += s.late;
    const QByteArray p = paraPropsXml(s.pPr), r = runPropsXml(s.rPr);
    if (!p.isEmpty()) out += "<w:pPr>" + p + "</w:pPr>";
    if (!r.isEmpty()) out += "<w:rPr>" + r + "</w:rPr>";
    out += s.tail;
    out += "</w:style>";
    return out;
}

QByteArray blocksPartXml(const QVector<Block> &blocks, const QByteArray &rootStart, const QByteArray &rootName)
{
    QByteArray root = rootStart;
    if (root.isEmpty()) root = "<" + rootName + " xmlns:w=\"" + kWNs + "\" xmlns:r=\"" + kRNs + "\">";
    if (root.endsWith("/>")) root = root.left(root.size() - 2) + ">";
    root = withKnownPrefixes(withW(root), blocks);
    QByteArray out = kXmlHead;
    out += root;
    writeBodyBlocks(out, blocks, Whole(blocks));
    out += "</" + qnameOf(root) + ">";
    return out;
}

QByteArray notesPartXml(const QByteArray &original, bool endnotes, const NotesChange &change)
{
    const QByteArray tag = endnotes ? "endnote" : "footnote";
    const QByteArray rootName = endnotes ? "w:endnotes" : "w:footnotes";
    // The paragraphs and kept elements of the notes that are written, for the prefixes their pieces use.
    QVector<Block> written;
    for (auto it = change.replaced.cbegin(); it != change.replaced.cend(); ++it) written += it.value();
    for (const auto &add : change.added) written += add.second;
    for (auto it = change.separators.cbegin(); it != change.separators.cend(); ++it) written += it.value();
    auto content = [](const QVector<Block> &blocks) {
        QByteArray out;
        writeBodyBlocks(out, blocks, Whole(blocks));
        return out;
    };
    QByteArray root, out;
    QSet<QString> separatorsSeen;
    int highest = 0;   // (the highest Id the part has or is given, for a note that is added)
    QSet<int> idsSeen;   // (the Ids the part has: the separators are -1 and 0, as the settings name them)
    if (original.isEmpty()) {
        root = withKnownPrefixes(QByteArray("<") + rootName + " xmlns:w=\"" + kWNs + "\" xmlns:r=\"" + kRNs + "\">", written);
        out = kXmlHead + root;
        for (const char *const kind : {"separator", "continuationSeparator"}) {
            const bool first = QByteArray(kind) == "separator";
            const auto given = change.separators.constFind(QString::fromLatin1(kind));
            out += "<w:" + tag + " w:type=\"" + kind + "\" w:id=\"" + (first ? "-1" : "0") + "\">";
            if (given != change.separators.constEnd()) out += content(given.value());
            else out += "<w:p><w:pPr><w:spacing w:after=\"0\" w:line=\"240\" w:lineRule=\"auto\"/></w:pPr><w:r><w:" + QByteArray(kind) + "/></w:r></w:p>";
            out += "</w:" + tag + ">";
        }
        for (const auto &add : change.added) highest = std::max(highest, add.first);
        // (The notice takes the Id above the others, and none where there is no room for one.)
        if (const auto notice = change.separators.constFind(QStringLiteral("continuationNotice")); notice != change.separators.constEnd() && !notice.value().isEmpty() && highest < std::numeric_limits<int>::max())
            out += "<w:" + tag + " w:type=\"continuationNotice\" w:id=\"" + QByteArray::number(highest + 1) + "\">" + content(notice.value()) + "</w:" + tag + ">";
    } else {
        if (change.replaced.isEmpty() && change.removed.isEmpty() && change.added.isEmpty() && change.separators.isEmpty()) return original;
        XmlTree tree;
        if (!tree.parse(original, nullptr) || tree.root() < 0) return QByteArray();
        root = tree.startTag(tree.root());
        if (root.endsWith("/>")) root = root.left(root.size() - 2) + ">";
        root = withKnownPrefixes(withW(root), written);
        out = kXmlHead + root;
        QSet<int> seen;   // (Of notes with one Id the first is the note: the others are kept as they were.)
        for (int c = tree.firstChild(tree.root()); c >= 0; c = tree.next(c)) {
            bool ok = false;
            if (tree.is(c, tag.constData())) {
                highest = std::max(highest, tree.attr(c, "id").toInt());
                idsSeen.insert(tree.attr(c, "id").toInt());
                const QString kind = tree.attr(c, "type");
                const auto given = change.separators.constFind(kind);
                if (given != change.separators.constEnd() && !separatorsSeen.contains(kind)) {
                    separatorsSeen.insert(kind);
                    QByteArray start = tree.startTag(c);
                    if (start.endsWith("/>")) start = start.left(start.size() - 2) + ">";
                    out += start + content(given.value()) + "</" + qnameOf(start) + ">";
                    continue;
                }
            }
            // (The separator, the continuation separator, and the notice have Ids as the notes have, and some producers number them as notes: only an element of no type, or of the type
            // "normal", is the note of its Id.)
            const QString type = tree.is(c, tag.constData()) ? tree.attr(c, "type") : QString();
            const bool normal = type.isEmpty() || type == QLatin1String("normal");
            const int id = tree.is(c, tag.constData()) && normal ? tree.attr(c, "id").toInt(&ok) : 0;
            if (!ok || seen.contains(id)) {
                out += tree.raw(c);
                continue;
            }
            seen.insert(id);
            if (change.removed.contains(id)) continue;
            const auto replaced = change.replaced.constFind(id);
            if (replaced == change.replaced.constEnd()) {
                out += tree.raw(c);
                continue;
            }
            QByteArray start = tree.startTag(c);
            if (start.endsWith("/>")) start = start.left(start.size() - 2) + ">";
            out += start + content(replaced.value()) + "</" + qnameOf(start) + ">";
        }
    }
    if (!original.isEmpty()) {
        for (const auto &add : change.added) highest = std::max(highest, add.first);
        for (const QString &kind : {QStringLiteral("separator"), QStringLiteral("continuationSeparator"), QStringLiteral("continuationNotice")}) {
            const auto given = change.separators.constFind(kind);
            if (given == change.separators.constEnd() || given.value().isEmpty() || separatorsSeen.contains(kind)) continue;
            // (The separator and the continuation separator are the notes with the Ids -1 and 0, which the settings name; a part whose Ids are taken by other notes is left without one. The notice
            // takes the Id above the others, and none where there is no room for one.)
            int id = 0;
            if (kind == QLatin1String("separator") || kind == QLatin1String("continuationSeparator")) {
                id = kind == QLatin1String("separator") ? -1 : 0;
                if (idsSeen.contains(id)) continue;
            } else {
                if (highest >= std::numeric_limits<int>::max()) continue;
                id = ++highest;
            }
            idsSeen.insert(id);
            out += "<w:" + tag + " w:type=\"" + kind.toLatin1() + "\" w:id=\"" + QByteArray::number(id) + "\">" + content(given.value()) + "</w:" + tag + ">";
        }
    }
    for (const auto &add : change.added) out += "<w:" + tag + " w:id=\"" + QByteArray::number(add.first) + "\">" + content(add.second) + "</w:" + tag + ">";
    out += "</" + qnameOf(root) + ">";
    return out;
}

QByteArray blockXml(const Block &block)
{
    QByteArray out;
    writeBlock(out, block, 0, nullptr);
    return out;
}

QByteArray inlinesXml(const QVector<Inline> &content, qsizetype from, qsizetype to)
{
    QByteArray out;
    writeInlines(out, content, from, to, 0, nullptr);
    return out;
}

QByteArray blocksFingerprint(const QVector<Block> &body, qsizetype from, qsizetype to)
{
    QByteArray piece;
    writeBlocks(piece, body, from, to, nullptr);
    return QCryptographicHash::hash(piece, QCryptographicHash::Sha1);
}

BlocksFingerprint::BlocksFingerprint() : m_hash(QCryptographicHash::Sha1) {}

void BlocksFingerprint::add(const Block &block)
{
    m_piece.clear();
    writeBlock(m_piece, block, 0, nullptr);
    m_hash.addData(QByteArrayView(m_piece));
}

QByteArray BlocksFingerprint::finish() { return m_hash.result(); }

QByteArray writeDocx(const Document &doc, QString *error)
{
    PackageWriter w;
    // The extensions whose parts all have one type are declared once.
    QHash<QString, QString> extensionType;
    QSet<QString> mixed;
    for (const KeptPart &p : doc.parts) {
        const QString ext = p.name.section(QLatin1Char('.'), -1).toLower();
        if (ext.isEmpty() || ext == QLatin1String("xml") || ext == QLatin1String("rels")) continue;
        if (!extensionType.contains(ext)) extensionType.insert(ext, p.contentType);
        else if (extensionType.value(ext) != p.contentType) mixed.insert(ext);
    }
    for (auto it = extensionType.cbegin(); it != extensionType.cend(); ++it)
        if (!mixed.contains(it.key()) && !it.value().isEmpty()) w.addDefault(it.key(), it.value());

    static const char mainType[] = "application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml";
    w.addPart(doc.mainName, documentXml(doc), doc.mainContentType.isEmpty() ? QString::fromLatin1(mainType) : doc.mainContentType);
    if (!doc.stylesName.isEmpty())
        w.addPart(doc.stylesName, stylesXml(doc.styles), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    if (!doc.numberingName.isEmpty())
        w.addPart(doc.numberingName, numberingXml(doc.numbering), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"));
    for (const KeptPart &p : doc.parts) w.addPart(p.name, p.data, p.contentType);

    for (const Relationship &r : doc.packageRelationships) w.addRelationshipWithId(QStringLiteral("/"), r.id, r.type, r.target, r.external);
    for (const Relationship &r : doc.mainRelationships) w.addRelationshipWithId(doc.mainName, r.id, r.type, r.target, r.external);
    for (auto it = doc.partRelationships.cbegin(); it != doc.partRelationships.cend(); ++it)
        for (const Relationship &r : it.value()) w.addRelationshipWithId(it.key(), r.id, r.type, r.target, r.external);
    const QByteArray zip = w.finish();
    if (zip.isEmpty() && error) *error = QCoreApplication::translate("jp::office::wml", "The document could not be packaged.");
    return zip;
}

} // namespace jp::office::wml
