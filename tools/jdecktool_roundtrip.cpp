// The open, save, and reopen check of JeffDeck over lists of presentation files (docs/features/jeffdeck.md, "Fidelity and testing").
//   jdecktool roundtrip <file> [formats=pptx,potx,ppsx,odp,otp]
//       one file, in this process: opened, saved in each format, and each saved file opened again; one tab-separated row per format
//   jdecktool roundtrip-list <list.txt> <out.tsv> [seconds=60] [megabytes=6144] [parallel=4] [formats=...] [wallclock=10 times seconds]
//       each file of the list (a path to a regular file on each line; a pipe, a device, or a folder is refused) in a child process of its own. The limits of a child: `seconds` of CPU time
//       in all (open, saves, and reopens together, counted by the kernel), `megabytes` of address space (not enforced on macOS, where the peak is only reported, nor in a build with the memory checker, which needs far more address space than any limit: it keeps the CPU limit and the wall-clock backstop), and `wallclock` seconds of
//       real time (0 stops a child at once), kept by this process, which stops a child that is over it. A child ends with this process (when it is stopped or killed, on a system that says so).
//       The rows of every file are written to <out.tsv>, then the summary: files by outcome, and the most common causes.
// A row: file, path, size in bytes, format saved, open (opened | refused | limit | crashed), the reason or last step, notes on the first open, save (saved | refused | -), things left out
// (told to the person at save), reopen (opened | refused | -), notes on the reopen, digest (same | different | -), the first difference, the kinds of thing the digest lost, the kinds of those
// the save had told of, the kinds it had not, what grew, the outcome, CPU milliseconds, peak megabytes. The outcome, worst first: crashed, over a limit, refused, different (not told, then
// told), a note at the reopen, ok. The digest and the reopen note are columns of their own, so neither hides the other.
// The digest is of what a slide holds that every format can say: the number of slides and their size, which are hidden, the words of every object (a table by its cells) with each field's kind
// beside the words, in no particular order, the notes, the comments with their replies, the words of the slide masters and layouts, the sections, and the count of pictures, tables, charts
// (as charts), and other drawn objects of each slide (a fall in a count is a difference, a rise is shown apart). NOT measured: places and sizes, colors, fonts and styles, animations,
// transitions, the bytes of a picture, a chart's data, media, names, which layout a slide uses, and picture frames with no picture and other placeholders with no text. The notes master
// holds no words in JeffDeck (its places only), so there is nothing of it to measure.

#include "jdecktool_roundtrip.h"

// (a build with the memory checker maps terabytes of shadow memory: an address-space limit would end every child at its start)
#if defined(__SANITIZE_ADDRESS__)
#define JO_ROUNDTRIP_CHECKED_BUILD 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define JO_ROUNDTRIP_CHECKED_BUILD 1
#endif
#endif
#ifndef JO_ROUNDTRIP_CHECKED_BUILD
#define JO_ROUNDTRIP_CHECKED_BUILD 0
#endif

#include "core/deck.h"
#include "core/comments.h"
#include "core/items.h"
#include "core/sections.h"
#include "io/presentationfile.h"
#include "text/textprops.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextStream>

#include <algorithm>
#include <map>

#ifdef Q_OS_UNIX
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef Q_OS_LINUX
#include <sys/prctl.h>
#endif
#endif

using namespace jp;

namespace jp::roundtrip {

namespace {

const int kMaxDepth = 64;       // groups inside groups (a file can nest as deep as it likes)
const int kMaxLines = 4000;     // lines of a slide's text kept in the digest
const int kMaxDifferences = 50;
const QChar kOpen(0xE000), kClose(0xE001);   // around a field's kind in a text of the digest

// The kind of a field: its code without the format ("date:M/d/yyyy" is a date).
QString fieldKind(const QString &code)
{
    const QString kind = code.startsWith(QLatin1String("fld:")) ? code : code.section(QLatin1Char(':'), 0, 0);
    // (a date, a time, and a date with its time are the clock's fields, which the formats name each their own way)
    return kind == QLatin1String("date") || kind == QLatin1String("time") || kind == QLatin1String("datetime") ? QStringLiteral("date") : kind;
}

QString plain(const QString &s)
{
    QString t = s;
    t.remove(QChar::ObjectReplacementCharacter);
    t.replace(QChar::LineSeparator, QLatin1Char(' '));
    t.replace(QChar::ParagraphSeparator, QLatin1Char(' '));
    return t.simplified();
}

// A story's words, with each field as its kind between two marks (so that a live number frozen to digits, or a field dropped, shows).
QString shown(const QTextDocument *td)
{
    if (!td) return QString();
    QString s;
    for (QTextBlock b = td->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid()) continue;
            const QString code = f.charFormat().stringProperty(tp::Field);
            if (code.isEmpty()) s += f.text();
            else
                for (int i = 0, n = std::clamp(int(f.text().count(QChar::ObjectReplacementCharacter)), 1, 8); i < n; ++i) s += kOpen + fieldKind(code) + kClose;
        }
        s += QLatin1Char('\n');
    }
    s.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return plain(s);
}

QString storyText(const Document &doc, const QString &story)
{
    return story.isEmpty() ? QString() : shown(doc.storyDoc(story));
}

// The words of the Text Art of a page, in groups too.
void digestTextArt(const Document &doc, const ItemList &items, QStringList &words, int depth)
{
    for (const ItemPtr &it : items) {
        if (it->type() == ItemType::TextArt) {
            if (const QString s = plain(static_cast<const TextArtItem &>(*it).text); !s.isEmpty() && words.size() < kMaxLines) words << s;
        } else if (it->type() == ItemType::Group && depth < kMaxDepth) {
            digestTextArt(doc, static_cast<const GroupItem &>(*it).children, words, depth + 1);
        }
    }
}

// `prompts`: whether the sample words of placeholders count (the master pages' are made again by a save, from their kinds; their footers' are kept).
void digestItems(const Document &doc, const ItemList &items, QStringList &texts, int &pictures, int &tables, int &shapes, int &charts, QStringList *pictureKeys, int depth, bool prompts = true)
{
    for (const ItemPtr &it : items) {
        switch (it->type()) {
        case ItemType::Group:
            if (depth < kMaxDepth) digestItems(doc, static_cast<const GroupItem &>(*it).children, texts, pictures, tables, shapes, charts, pictureKeys, depth + 1, prompts);
            break;
        case ItemType::Picture: {
            const PictureItem &p = static_cast<const PictureItem &>(*it);
            // (a frame with no picture in it is a placeholder, left to the ones the digest ignores)
            if (!p.chartXml.isEmpty()) {
                ++charts;
            } else if (!p.imageId.isEmpty()) {
                ++pictures;
                if (pictureKeys && pictureKeys->size() < 64) *pictureKeys << QStringLiteral("%1 bytes").arg(doc.images.value(p.imageId).bytes.size());
            }
            break;
        }
        case ItemType::Table: {
            const TableItem &t = static_cast<const TableItem &>(*it);
            ++tables;
            texts << QStringLiteral("table %1x%2").arg(t.rows).arg(t.cols);
            for (const TableCell &c : t.cells)
                if (!c.covered)
                    if (const QString s = storyText(doc, c.storyId) + storyText(doc, c.storyId2); !s.isEmpty() && texts.size() < kMaxLines) texts << s;
            break;
        }
        case ItemType::TextArt:
            if (const QString s = plain(static_cast<const TextArtItem &>(*it).text); !s.isEmpty() && texts.size() < kMaxLines) texts << s;
            ++shapes;
            break;
        case ItemType::Text:
        case ItemType::Shape: {
            const QString story = it->type() == ItemType::Text ? static_cast<const TextItem &>(*it).storyId : static_cast<const ShapeItem &>(*it).storyId;
            const bool sample = !prompts && it->role.startsWith(QLatin1String("ph:")) && it->role != QLatin1String("ph:dt") && it->role != QLatin1String("ph:ftr") && it->role != QLatin1String("ph:sldNum");
            const QString s = sample ? QString() : storyText(doc, story);
            if (!s.isEmpty() && texts.size() < kMaxLines) texts << s;
            if (it->type() == ItemType::Shape && s.isEmpty() && !it->role.startsWith(QLatin1String("ph:"))) ++shapes;
            break;
        }
        default:
            ++shapes;
        }
    }
}

QString clip(QString s, int n = 60)
{
    s.replace(kOpen, QLatin1Char('{')).replace(kClose, QLatin1Char('}'));
    s.replace(QLatin1Char('\t'), QLatin1Char(' ')).replace(QLatin1Char('\n'), QLatin1Char(' '));
    return s.size() > n ? s.left(n) + QStringLiteral("...") : s;
}

// The strings of `from` that `other` does not have (each one taken out of a copy of `other` as it is matched).
QStringList missingFrom(const QStringList &from, const QStringList &other)
{
    QStringList rest = other, out;
    for (const QString &t : from)
        if (!rest.removeOne(t)) out << t;
    return out;
}

QStringList distinct(QStringList l)
{
    l.removeDuplicates();
    return l;
}

QString firstLine(const QString &s)
{
    return clip(s.section(QLatin1Char('\n'), 0, 0).trimmed(), 90);
}

// Every entry of a save's list, one line of each, apart by " | " (at most 50 are written).
QString allLines(const QStringList &list)
{
    QStringList lines;
    for (int i = 0; i < list.size() && i < 50; ++i) lines << firstLine(list[i]);
    if (list.size() > 50) lines << QStringLiteral("and %1 more").arg(list.size() - 50);
    return lines.join(QStringLiteral(" | "));
}

int lineCount(const QString &s)
{
    return s.trimmed().isEmpty() ? 0 : s.trimmed().count(QLatin1Char('\n')) + 1;
}

}   // namespace

DeckDigest digestOf(const Document &doc)
{
    DeckDigest g;
    g.size = doc.pageSize();
    for (const auto &p : doc.pages) {
        SlideDigest d;
        d.hidden = p->hidden;
        d.notes = plain(deck::notesText(doc, *p));
        for (const comments::Comment &c : comments::commentsOf(*p)) {
            if (d.comments.size() < kMaxLines) d.comments << plain(c.text);
            for (const comments::CommentReply &r : c.replies)
                if (d.comments.size() < kMaxLines) d.comments << plain(r.text);
        }
        digestItems(doc, p->items, d.texts, d.pictures, d.tables, d.shapes, d.charts, &d.pictureKeys, 0);
        g.slides << d;
    }
    for (const auto &m : doc.masters) {
        int pictures = 0, tables = 0, shapes = 0, charts = 0;
        digestItems(doc, m->items, g.masterTexts, pictures, tables, shapes, charts, nullptr, 0, false);
        digestTextArt(doc, m->items, g.masterTextArt, 0);
    }
    for (const deck::Section &s : deck::sectionsOf(doc)) g.sections.push_back({s.name, s.count});
    return g;
}

Comparison compare(const DeckDigest &a, const DeckDigest &b)
{
    Comparison c;
    auto add = [&](const QString &kind, const QString &what) {
        if (c.differences.size() < kMaxDifferences) c.differences.push_back({kind, what});
    };
    if (a.slides.size() != b.slides.size()) {
        add(QStringLiteral("slides"), QStringLiteral("slides %1 -> %2").arg(a.slides.size()).arg(b.slides.size()));
        return c;
    }
    if (qAbs(a.size.width() - b.size.width()) > 1 || qAbs(a.size.height() - b.size.height()) > 1) add(QStringLiteral("size"), QStringLiteral("slide size"));
    for (int i = 0; i < a.slides.size(); ++i) {
        const SlideDigest &x = a.slides[i], &y = b.slides[i];
        const QString at = QStringLiteral("slide %1 ").arg(i + 1);
        if (x.hidden != y.hidden) add(QStringLiteral("hidden"), at + QStringLiteral("hidden"));
        // (the order of the objects is not compared: a save may stack them another way; the words are)
        const QStringList left = missingFrom(x.texts, y.texts), right = missingFrom(y.texts, x.texts);
        auto kindOf = [](const QString &t) { return t.startsWith(QLatin1String("table ")) ? QStringLiteral("tables") : t.contains(kOpen) ? QStringLiteral("fields") : QStringLiteral("text"); };
        QSet<QString> kinds;
        for (const QString &t : left + right) kinds << kindOf(t);
        for (const QString &kind : {QStringLiteral("tables"), QStringLiteral("fields"), QStringLiteral("text")}) {
            if (!kinds.contains(kind)) continue;
            QStringList l, r;
            for (const QString &t : left) if (kindOf(t) == kind) l << t;
            for (const QString &t : right) if (kindOf(t) == kind) r << t;
            if (!l.isEmpty() && !r.isEmpty()) add(kind, at + QStringLiteral("%1 \"%2\" -> \"%3\"").arg(kind == QLatin1String("text") ? QStringLiteral("text") : kind, clip(l.first()), clip(r.first())));
            else if (!l.isEmpty()) add(kind, at + QStringLiteral("%1 lost \"%2\"").arg(kind, clip(l.first())));
            else add(kind, at + QStringLiteral("%1 added \"%2\"").arg(kind, clip(r.first())));
        }
        if (x.notes != y.notes) add(QStringLiteral("notes"), at + QStringLiteral("notes"));
        if (const QStringList lost = missingFrom(x.comments, y.comments); !lost.isEmpty()) add(QStringLiteral("comments"), at + QStringLiteral("comments lost \"%1\"").arg(clip(lost.first())));
        else if (const QStringList added = missingFrom(y.comments, x.comments); !added.isEmpty()) c.rises << at + QStringLiteral("comments %1 -> %2").arg(x.comments.size()).arg(y.comments.size());
        if (y.pictures < x.pictures) {
            QStringList gone = x.pictureKeys;
            for (const QString &k : y.pictureKeys) gone.removeOne(k);
            add(QStringLiteral("pictures"), at + QStringLiteral("pictures %1 -> %2 (not in the new: %3)").arg(x.pictures).arg(y.pictures).arg(gone.isEmpty() ? QStringLiteral("none by size") : gone.first()));
        } else if (y.pictures > x.pictures) {
            c.rises << at + QStringLiteral("pictures %1 -> %2").arg(x.pictures).arg(y.pictures);
        }
        if (y.tables < x.tables) add(QStringLiteral("tables"), at + QStringLiteral("tables %1 -> %2").arg(x.tables).arg(y.tables));
        else if (y.tables > x.tables) c.rises << at + QStringLiteral("tables %1 -> %2").arg(x.tables).arg(y.tables);
        if (y.charts < x.charts) add(QStringLiteral("chart"), at + QStringLiteral("charts %1 -> %2 (a chart that is a picture now is not one)").arg(x.charts).arg(y.charts));
        else if (y.charts > x.charts) c.rises << at + QStringLiteral("charts %1 -> %2").arg(x.charts).arg(y.charts);
        if (y.shapes < x.shapes) add(QStringLiteral("drawn objects"), at + QStringLiteral("shapes %1 -> %2").arg(x.shapes).arg(y.shapes));
        else if (y.shapes > x.shapes) c.rises << at + QStringLiteral("shapes %1 -> %2").arg(x.shapes).arg(y.shapes);
    }
    // The words of the slide masters and the layouts, as one set (a file may keep a layout's words on its master page, and write fewer layouts than the file had; the sample words of the
    // placeholders are left out): what is gone is a difference; what was added (a field a save wrote where the file had an empty prompt) is a rise.
    // (the words of Text Art on a master that a format saves as a picture are a kind of their own: the save tells of Text Art, not of master text)
    if (const QStringList lost = missingFrom(distinct(a.masterTexts), distinct(b.masterTexts)); !lost.isEmpty()) {
        QStringList art, other;
        for (const QString &w : lost) (a.masterTextArt.contains(w) ? art : other) << w;
        if (!other.isEmpty()) add(QStringLiteral("masters"), QStringLiteral("master text lost \"%1\"").arg(clip(other.first())));
        if (!art.isEmpty()) add(QStringLiteral("master text art"), QStringLiteral("master Text Art became a picture \"%1\"").arg(clip(art.first())));
    }
    if (const QStringList added = missingFrom(distinct(b.masterTexts), distinct(a.masterTexts)); !added.isEmpty()) c.rises << QStringLiteral("master text added \"%1\"").arg(clip(added.first()));
    if (a.sections != b.sections) add(QStringLiteral("sections"), QStringLiteral("sections %1 -> %2").arg(a.sections.size()).arg(b.sections.size()));
    return c;
}

QStringList kindsToldBy(const QStringList &skipped)
{
    QSet<QString> kinds;
    for (const QString &note : skipped) {
        const QString n = note.toLower();
        auto has = [&](const char *w) { return n.contains(QLatin1String(w)); };
        // (the first rule that fits: "Text Art is saved as a picture" tells of text, not of pictures)
        if (has("keeps up to") && has("parts")) kinds << QStringLiteral("slides");   // (a package of more parts than a file is read with: slides are left off the end)
        else if (has("table cells")) kinds << QStringLiteral("tables") << QStringLiteral("text");   // (a table that is left out takes its words with it)
        else if (has("comment")) kinds << QStringLiteral("comments");
        else if (has("section")) kinds << QStringLiteral("sections");
        else if (has("text art")) kinds << QStringLiteral("text") << QStringLiteral("drawn objects") << QStringLiteral("master text art");   // (words, and an object that is drawn)
        else if (has("middle of text")) kinds << QStringLiteral("text");
        else if (has("chart")) kinds << QStringLiteral("chart");
        else if (has("diagram") || has("equation") || has("embedded object")) kinds << QStringLiteral("drawn objects");
        else if (has("table")) kinds << QStringLiteral("tables");
        else if (has("movie") || has("sound") || has("picture") || has("caption")) kinds << QStringLiteral("pictures");
        else if (has("animat") || has("effect") || has("transition") || has("narration") || has("laser") || has("pen ") || has("scroll bar") || has("range to show")) { }   // (not measured)
        else if (has("shadow")) kinds << QStringLiteral("drawn objects");
        else if (has("text")) kinds << QStringLiteral("text");
        else if (has("field") || has("number") || has("date") || has("footer")) kinds << QStringLiteral("fields");
        else if (has("notes")) kinds << QStringLiteral("notes");
        else if (has("master") || has("layout")) kinds << QStringLiteral("masters");
        else if (has("frame") || has("shape") || has("object")) kinds << QStringLiteral("drawn objects");
    }
    QStringList out(kinds.cbegin(), kinds.cend());
    out.sort();
    return out;
}

QString columnNames()
{
    return QStringLiteral("file\tpath\tbytes\tformat\topen\topen note\topen notes\tsave\tleft out\treopen\treopen notes\tdigest\tfirst difference\tkinds lost\tkinds told\tkinds not told\trises\toutcome\tcpu ms\tpeak MB");
}

QStringList rowOfReopen(const QString &path, qint64 bytes, const QString &fmt, const DeckDigest &before, const Document &reopened, const QStringList &skipped, const QStringList &openNotes,
                        const QStringList &reopenNotes)
{
    QStringList r;
    for (int i = 0; i < Outcome + 1; ++i) r << QString();
    r[File] = QFileInfo(path).fileName();
    r[Path] = path;
    r[Bytes] = QString::number(bytes);
    r[Format] = fmt;
    r[Open] = QStringLiteral("opened");
    r[OpenNote] = firstLine(openNotes.value(0));
    r[OpenNotes] = QString::number(openNotes.size());
    r[Save] = QStringLiteral("saved");
    r[LeftOut] = QString::number(skipped.size()) + (skipped.isEmpty() ? QString() : QStringLiteral(": ") + allLines(skipped));
    r[Reopen] = QStringLiteral("opened");
    // (the reopen's notes are the ones the first open did not give: a note the file had when it came in is not the save's)
    QStringList fresh;
    for (const QString &l : reopenNotes)
        if (!openNotes.contains(l)) fresh << l;
    r[ReopenNotes] = QString::number(fresh.size()) + (fresh.isEmpty() ? QString() : QStringLiteral(": ") + firstLine(fresh.first()));
    const Comparison cmp = compare(before, digestOf(reopened));
    const QStringList told = kindsToldBy(skipped);
    QStringList lost, lostTold, lostNotTold;
    for (const Difference &d : cmp.differences)
        if (!lost.contains(d.kind)) {
            lost << d.kind;
            (told.contains(d.kind) ? lostTold : lostNotTold) << d.kind;
        }
    r[Digest] = cmp.differences.isEmpty() ? QStringLiteral("same") : QStringLiteral("different");
    r[FirstDifference] = cmp.differences.isEmpty() ? QString() : cmp.differences.first().what;
    r[LostKinds] = lost.join(QLatin1Char(','));
    r[ToldKinds] = lostTold.join(QLatin1Char(','));
    r[NotToldKinds] = lostNotTold.join(QLatin1Char(','));
    r[Rises] = clip(cmp.rises.join(QLatin1String("; ")), 120);
    if (!lostNotTold.isEmpty()) r[Outcome] = QStringLiteral("different, not told: ") + lostNotTold.join(QLatin1Char(','));
    else if (!lostTold.isEmpty()) r[Outcome] = QStringLiteral("different, told: ") + lostTold.join(QLatin1Char(','));
    else if (!fresh.isEmpty()) r[Outcome] = QStringLiteral("reopen note: ") + firstLine(fresh.first()).left(70);
    else r[Outcome] = QStringLiteral("ok");
    return r;
}

}   // namespace jp::roundtrip

using namespace jp::roundtrip;

namespace {

const qint64 kSlowMs = 10000;   // CPU milliseconds one step may take before the file is called slow

void writeRaw(int fd, const QString &s)
{
#ifdef Q_OS_UNIX
    const QByteArray b = s.toUtf8();
    for (qsizetype done = 0; done < b.size();) {
        const ssize_t n = ::write(fd, b.constData() + done, size_t(b.size() - done));
        if (n <= 0) return;
        done += n;
    }
#else
    Q_UNUSED(fd)
    QTextStream(stdout) << s;
#endif
}

// The CPU time this process has used, in milliseconds.
qint64 cpuMsSoFar()
{
#ifdef Q_OS_UNIX
    struct rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    return qint64(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
#else
    return 0;
#endif
}

QStringList blankRow(const QString &path, qint64 bytes, const QString &fmt = QStringLiteral("-"))
{
    QStringList r;
    for (int i = 0; i < Outcome + 1; ++i) r << QStringLiteral("-");
    r[File] = QFileInfo(path).fileName();
    r[Path] = path;
    r[Bytes] = QString::number(bytes);
    r[Format] = fmt;
    r[OpenNote] = r[FirstDifference] = r[LostKinds] = r[ToldKinds] = r[NotToldKinds] = r[Rises] = QString();
    r[OpenNotes] = r[LeftOut] = r[ReopenNotes] = QStringLiteral("0");
    return r;
}

// The check of one file in this process. Every row goes to `fd` as it is known, with "step" lines before each step, so that a crash says where. `parent` is the process that started
// this one (0: none), and this one ends if it is not the parent any more.
void checkFile(const QString &path, const QStringList &formats, int fd, qint64 parent = 0)
{
    auto step = [&](const QString &what) {
#ifdef Q_OS_UNIX
        if (parent > 0 && getppid() != pid_t(parent)) _exit(3);   // (the process that wanted this file is gone)
#endif
        writeRaw(fd, QStringLiteral("STEP\t%1\t%2\n").arg(what).arg(cpuMsSoFar()));
    };
    const qint64 bytes = QFileInfo(path).size();
    auto row = [&](const QStringList &fields) { writeRaw(fd, QStringLiteral("ROW\t%1\n").arg(fields.join(QLatin1Char('\t')))); };
    step(QStringLiteral("open"));
    QString notes;
    std::unique_ptr<Document> doc = deck::importAnyPresentationFile(path, &notes);
    if (!doc) {
        QStringList r = blankRow(path, bytes);
        r[Open] = QStringLiteral("refused");
        r[OpenNote] = firstLine(notes);
        r[Outcome] = QStringLiteral("refused: ") + firstLine(notes).left(60);
        row(r);
        return;
    }
    const DeckDigest before = digestOf(*doc);
    const QStringList openNotes = notes.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QTemporaryDir dir;
    if (!dir.isValid()) {
        QStringList r = blankRow(path, bytes);
        r[Open] = QStringLiteral("opened");
        r[OpenNote] = QStringLiteral("no folder to save in");
        r[Outcome] = QStringLiteral("crashed: no folder to save in");
        row(r);
        return;
    }
    for (const QString &fmt : formats) {
        const QString out = dir.filePath(QStringLiteral("out.") + fmt);
        step(QStringLiteral("save %1").arg(fmt));
        QString error;
        QStringList skipped;
        const bool saved = deck::saveAnyPresentationFile(*doc, out, &error, &skipped);
        QStringList r = blankRow(path, bytes, fmt);
        r[Open] = QStringLiteral("opened");
        r[OpenNote] = firstLine(notes);
        r[OpenNotes] = QString::number(lineCount(notes));
        if (!saved) {
            r[Save] = QStringLiteral("refused: ") + firstLine(error);
            r[Outcome] = QStringLiteral("save ") + r[Save].left(70);
            row(r);
            continue;
        }
        step(QStringLiteral("reopen %1").arg(fmt));
        QString again;
        std::unique_ptr<Document> reopened = deck::importAnyPresentationFile(out, &again);
        if (!reopened) {
            r[Save] = QStringLiteral("saved");
            r[LeftOut] = QString::number(skipped.size()) + (skipped.isEmpty() ? QString() : QStringLiteral(": ") + allLines(skipped));
            r[Reopen] = QStringLiteral("refused: ") + firstLine(again);
            r[Outcome] = QStringLiteral("reopen ") + r[Reopen].left(70);
            row(r);
            continue;
        }
        row(rowOfReopen(path, bytes, fmt, before, *reopened, skipped, openNotes, again.split(QLatin1Char('\n'), Qt::SkipEmptyParts)));
    }
}

QStringList defaultFormats() { return {QStringLiteral("pptx"), QStringLiteral("potx"), QStringLiteral("ppsx"), QStringLiteral("odp"), QStringLiteral("otp")}; }

#ifdef Q_OS_UNIX
volatile sig_atomic_t g_stopSignal = 0;

void onStopSignal(int sig)
{
    g_stopSignal = sig;
}

struct Child {
    pid_t pid = 0;
    int readFd = -1;
    QString file, path;
    qint64 bytes = 0;
    QString folder;
    QByteArray data;       // what the child has written so far (at most a megabyte is kept)
    qint64 startedMs = 0;
    bool expired = false;   // over the wall-clock backstop: stopped by this process
};

// What a child has written: rows (as the child made them) and the last step it said it was in, with the CPU time the slowest step took.
struct Said {
    QVector<QStringList> rows;
    QString step = QStringLiteral("start");
    qint64 slowestMs = 0;
    QString slowestStep;
};

Said saidBy(const QByteArray &all, qint64 cpuMs)
{
    Said s;
    qint64 lastMs = 0;
    for (const QString &line : QString::fromUtf8(all).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        if (line.startsWith(QLatin1String("STEP\t"))) {
            const QStringList p = line.split(QLatin1Char('\t'));
            const qint64 at = p.value(2).toLongLong();
            if (at - lastMs > s.slowestMs) { s.slowestMs = at - lastMs; s.slowestStep = s.step; }   // (the time since the last step line belongs to the step before it)
            lastMs = at;
            s.step = p.value(1);
        } else if (line.startsWith(QLatin1String("ROW\t"))) {
            QStringList f = line.mid(4).split(QLatin1Char('\t'));
            while (f.size() < Outcome + 1) f << QString();
            s.rows << f;
        }
    }
    if (cpuMs - lastMs > s.slowestMs) { s.slowestMs = cpuMs - lastMs; s.slowestStep = s.step; }
    return s;
}

// One finished child, as table rows: what it wrote, and if it died before it finished, one row that says how and at which step.
QVector<QStringList> rowsOf(const Child &c, int status, const struct rusage &usage, int seconds, double wallclock)
{
    const qint64 cpuMs = qint64(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
#ifdef Q_OS_MACOS
    const qint64 peakMb = qint64(usage.ru_maxrss) >> 20;   // (bytes there)
#else
    const qint64 peakMb = qint64(usage.ru_maxrss) >> 10;   // (kilobytes)
#endif
    Said said = saidBy(c.data, cpuMs);
    const bool clean = WIFEXITED(status) && WEXITSTATUS(status) == 0 && !c.expired;
    if (!clean) {
        QString how, outcome;
        const QString at = QStringLiteral(" at ") + said.step;
        if (c.expired) {
            how = QStringLiteral("limit");
            outcome = QStringLiteral("over the time limit (%1 s)").arg(wallclock) + at;
        } else if (WIFSIGNALED(status) && (WTERMSIG(status) == SIGXCPU || WTERMSIG(status) == SIGALRM)) {
            how = QStringLiteral("limit");
            outcome = QStringLiteral("over the CPU limit (%1 s)").arg(seconds) + at;
        } else if ((WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL) || (WIFEXITED(status) && WEXITSTATUS(status) == 5)) {
            how = QStringLiteral("limit");
            outcome = QStringLiteral("over the memory limit") + at;
        } else {
            how = QStringLiteral("crashed");
            outcome = QStringLiteral("crashed") + at;
        }
        // (a file that was stopped or crashed: one row with the step it was in)
        QStringList r = blankRow(c.path, c.bytes);
        r[Open] = how;
        r[OpenNote] = outcome;
        r[Outcome] = outcome;
        said.rows = {r};
    }
    QVector<QStringList> out;
    for (QStringList r : std::as_const(said.rows)) {
        if (r[Outcome] == QLatin1String("ok") && said.slowestMs > kSlowMs && said.slowestStep.endsWith(r[Format])) r[Outcome] = QStringLiteral("slow: %1 took %2 CPU s").arg(said.slowestStep).arg(said.slowestMs / 1000);
        r.resize(ColCount);
        r[CpuMs] = QString::number(cpuMs);
        r[PeakMb] = QString::number(peakMb);
        out << r;
    }
    return out;
}

// The name of a cause: the outcome with the format and the numbers taken out, so that files with the same cause count together.
QString causeOf(const QString &outcome)
{
    QString s = outcome;
    s.replace(QRegularExpression(QStringLiteral("[0-9]+")), QStringLiteral("N"));
    return s.left(80);
}

// How bad a file's outcome is (a file counts as its worst row), and the name of its line in the summary.
int rankOf(const QString &o)
{
    if (o.startsWith(QLatin1String("crashed"))) return 9;
    if (o.startsWith(QLatin1String("over the"))) return 8;
    if (o.startsWith(QLatin1String("reopen refused"))) return 7;
    if (o.startsWith(QLatin1String("save refused"))) return 6;
    if (o.startsWith(QLatin1String("refused"))) return 5;
    if (o.startsWith(QLatin1String("different, not told"))) return 4;
    if (o.startsWith(QLatin1String("different, told"))) return 3;
    if (o.startsWith(QLatin1String("reopen note"))) return 2;
    if (o.startsWith(QLatin1String("slow"))) return 1;
    return 0;
}

const char *nameOfRank(int r)
{
    static const char *const names[] = {"ok", "slow (one step over 10 CPU s)", "reopened with a note", "different, told at save", "different, NOT told at save", "refused at the first open", "save refused",
                                        "a saved file refused on reopen", "over a limit (CPU, time, or memory)", "crashed"};
    return names[r];
}

// A file that is not a regular file (a pipe, a device, a folder) is not opened by a child: a read of it may never end.
bool isRegularFile(const QString &path)
{
    struct stat st{};
    return ::stat(path.toUtf8().constData(), &st) == 0 && S_ISREG(st.st_mode);
}

int runList(const QStringList &args)
{
    QTextStream out(stdout);
    const QString listPath = args.value(2), tsv = args.value(3);
    const int seconds = args.value(4, QStringLiteral("60")).toInt(), megabytes = args.value(5, QStringLiteral("6144")).toInt(), parallel = qBound(1, args.value(6, QStringLiteral("4")).toInt(), 32);
    const QStringList formats = args.size() > 7 && args[7] != QLatin1String("-") ? args[7].split(QLatin1Char(','), Qt::SkipEmptyParts) : defaultFormats();
    bool okWall = false;
    double wallclock = args.value(8).toDouble(&okWall);
    if (!okWall || wallclock < 0) wallclock = 10.0 * seconds;
    if (!isRegularFile(listPath)) {
        out << "the list " << listPath << " is not a regular file\n";
        return 2;
    }
    QFile list(listPath);
    if (!list.open(QIODevice::ReadOnly)) {
        out << "cannot read " << listPath << "\n";
        return 2;
    }
    QStringList files;
    for (const QByteArray &l : list.readAll().split('\n'))
        if (!l.trimmed().isEmpty() && !l.startsWith('#')) files << QString::fromUtf8(l.trimmed());
    QFile table(tsv);
    if (!table.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        out << "cannot write " << tsv << "\n";
        return 2;
    }
    table.write((columnNames() + QLatin1Char('\n')).toUtf8());
    QDir().mkpath(QDir::tempPath());
    std::map<pid_t, Child> running;
    QVector<QStringList> allRows;
    int next = 0;
    int crashedOrWorse = 0;
    QElapsedTimer clock;
    clock.start();
    out.flush();

    // A stop signal (or a failure to go on) ends every child and removes their folders before this process ends.
    struct sigaction sa{};
    sa.sa_handler = onStopSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;   // (no restart: a wait ends when the signal comes)
    for (int sig : {SIGINT, SIGTERM, SIGHUP, SIGQUIT}) sigaction(sig, &sa, nullptr);
    auto stopAll = [&]() {
        for (auto &[pid, c] : running) {
            ::kill(pid, SIGKILL);
            int status = 0;
            ::waitpid(pid, &status, 0);
            if (c.readFd >= 0) ::close(c.readFd);
            QDir(c.folder).removeRecursively();
        }
        running.clear();
    };
    auto addRows = [&](const QVector<QStringList> &rows) {
        for (const QStringList &r : rows) {
            table.write((r.join(QLatin1Char('\t')) + QLatin1Char('\n')).toUtf8());
            allRows << r;
        }
    };
    // What the children have written is read as it comes, so that none is blocked on a full pipe.
    auto drain = [&](Child &c) {
        char buf[8192];
        while (c.readFd >= 0) {
            const ssize_t n = ::read(c.readFd, buf, sizeof buf);
            if (n > 0) {
                if (c.data.size() < (1 << 20)) c.data.append(buf, n);
            } else if (n == 0) {
                ::close(c.readFd);
                c.readFd = -1;
            } else {
                break;   // (nothing more for now, or an error: the pipe is not read in blocking mode)
            }
        }
    };
    auto spawn = [&](const QString &file) {
        if (!isRegularFile(file) && QFileInfo::exists(file)) {
            QStringList r = blankRow(file, 0);
            r[Open] = QStringLiteral("refused");
            r[OpenNote] = QStringLiteral("not a regular file (a pipe, a device, or a folder)");
            r[Outcome] = QStringLiteral("refused: not a regular file (a pipe, a device, or a folder)");
            addRows({r});
            return true;
        }
        int fds[2];
        if (::pipe(fds) != 0) return false;
        ::fcntl(fds[0], F_SETFL, ::fcntl(fds[0], F_GETFL) | O_NONBLOCK);
        ::fcntl(fds[0], F_SETFD, FD_CLOEXEC);
        QTemporaryDir folder;
        folder.setAutoRemove(false);
        const QString folderPath = folder.path();
        out.flush();
        // (the child is a new run of this program for the one file, not a copy of this process: a copy of a program with windowing threads is not safe to run on every system)
        const pid_t me = getpid();
        const QByteArray self = QCoreApplication::applicationFilePath().toUtf8(), fileArg = file.toUtf8(), fdArg = QByteArray::number(fds[1]), secArg = QByteArray::number(seconds),
                         foldArg = folderPath.toUtf8(), fmtArg = formats.join(QLatin1Char(',')).toUtf8(), verb = QByteArrayLiteral("roundtrip-child"), parentArg = QByteArray::number(qlonglong(me));
        char *argv[] = {const_cast<char *>(self.constData()), const_cast<char *>(verb.constData()), const_cast<char *>(fileArg.constData()), const_cast<char *>(fdArg.constData()),
                        const_cast<char *>(secArg.constData()), const_cast<char *>(foldArg.constData()), const_cast<char *>(fmtArg.constData()), const_cast<char *>(parentArg.constData()), nullptr};
        const pid_t pid = fork();
        if (pid == 0) {
#ifdef Q_OS_LINUX
            prctl(PR_SET_PDEATHSIG, SIGKILL);   // (the child ends with this process; the check that follows is for a parent that ended before the call)
#endif
            if (getppid() != me) _exit(3);
            ::close(fds[0]);
            const int null = ::open("/dev/null", O_WRONLY);
            if (null < 0) _exit(4);
            ::dup2(null, STDOUT_FILENO);
            ::dup2(null, STDERR_FILENO);
#if !JO_ROUNDTRIP_CHECKED_BUILD
            struct rlimit cap{rlim_t(megabytes) << 20, rlim_t(megabytes) << 20};
            setrlimit(RLIMIT_AS, &cap);
#endif
            // (one limit of CPU time for the whole file: the open, every save, and every reopen; the kernel counts it)
            struct rlimit cpu{rlim_t(seconds), rlim_t(seconds) + 5};
            setrlimit(RLIMIT_CPU, &cpu);
            execv(argv[0], argv);
            _exit(4);
        }
        ::close(fds[1]);
        if (pid < 0) {
            ::close(fds[0]);
            QDir(folderPath).removeRecursively();
            return false;
        }
        Child c;
        c.pid = pid;
        c.readFd = fds[0];
        c.file = QFileInfo(file).fileName();
        c.path = file;
        c.bytes = QFileInfo(file).size();
        c.folder = folderPath;
        c.startedMs = clock.elapsed();
        running[pid] = c;
        return true;
    };

    int stopped = 0;
    while (next < files.size() || !running.empty()) {
        while (!g_stopSignal && next < files.size() && int(running.size()) < parallel) {
            if (!spawn(files[next++])) {
                out << "cannot start a process\n";
                g_stopSignal = SIGTERM;
            }
        }
        // The backstop of real time: a child over it is stopped (a child blocked on something uses no CPU, and the limit of CPU time never comes).
        for (auto &[pid, c] : running)
            if (!c.expired && double(clock.elapsed() - c.startedMs) / 1000.0 >= wallclock) {
                c.expired = true;
                ::kill(pid, SIGKILL);
            }
        if (g_stopSignal) {
            stopped = g_stopSignal;
            stopAll();
            break;
        }
        std::vector<struct pollfd> fds;
        for (auto &[pid, c] : running)
            if (c.readFd >= 0) fds.push_back({c.readFd, POLLIN, 0});
        if (!fds.empty()) ::poll(fds.data(), nfds_t(fds.size()), 50);
        else ::poll(nullptr, 0, 50);
        for (auto it = running.begin(); it != running.end();) {
            Child &c = it->second;
            drain(c);
            int status = 0;
            struct rusage usage{};
            if (::wait4(it->first, &status, WNOHANG, &usage) != it->first) {
                ++it;
                continue;
            }
            drain(c);   // (what it wrote last)
            if (c.readFd >= 0) ::close(c.readFd);
            const QVector<QStringList> rows = rowsOf(c, status, usage, seconds, wallclock);
            addRows(rows);
            if (!(WIFEXITED(status) && WEXITSTATUS(status) == 0) || c.expired) ++crashedOrWorse;
            QDir(c.folder).removeRecursively();
            it = running.erase(it);
        }
    }
    table.close();
    if (stopped) {
        out << "stopped by signal " << stopped << "; the processes it had started are ended and their folders removed\n";
        return 128 + stopped;
    }

    // The summary: files by outcome (a file is its worst row; files are told apart by their whole path), and the causes by number of files.
    QHash<QString, int> worst;   // path -> rank
    QHash<QString, QSet<QString>> causeFiles;
    QSet<QString> filesSeen, leftOutSeen, noteSeen, riseSeen;
    for (const QStringList &f : allRows) {
        const QString file = f[Path];
        const QString outcome = f[Outcome];
        filesSeen << file;
        const int rank = rankOf(outcome);
        if (!worst.contains(file) || rank > worst[file]) worst[file] = rank;
        if (rank > 0) causeFiles[causeOf(outcome)] << file;
        if (f[LeftOut].left(1) != QLatin1String("0") && f[LeftOut] != QLatin1String("-")) leftOutSeen << file;
        if (f[ReopenNotes].left(1) != QLatin1String("0") && f[ReopenNotes] != QLatin1String("-")) noteSeen << file;
        if (!f[Rises].isEmpty()) riseSeen << file;
    }
    QMap<int, int> byRank;
    for (auto it = worst.cbegin(); it != worst.cend(); ++it) byRank[it.value()]++;
    out << "roundtrip: " << files.size() << " files, " << filesSeen.size() << " with rows, formats " << formats.join(QLatin1Char(',')) << ", " << seconds << " CPU s in all and " << megabytes
        << " MB each (" <<
#ifdef Q_OS_MACOS
        "the memory limit is not enforced on this system; the peak is reported"
#else
        "address space"
#endif
        << "), " << wallclock << " s of real time each, table " << tsv << "\n";
    for (int rank = 9; rank >= 0; --rank)
        if (byRank.contains(rank)) out << "  " << byRank[rank] << "\t" << nameOfRank(rank) << "\n";
    out << "  " << noteSeen.size() << "\tfiles with a note at a reopen (any outcome)\n";
    out << "  " << leftOutSeen.size() << "\tfiles told something was left out at a save (not a failure)\n";
    out << "  " << riseSeen.size() << "\tfiles where a count grew in a save (not a failure)\n";
    QVector<QPair<int, QString>> causes;
    for (auto it = causeFiles.cbegin(); it != causeFiles.cend(); ++it) causes.append({int(it.value().size()), it.key()});
    std::sort(causes.begin(), causes.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    out << "top causes (files, cause):\n";
    for (int i = 0; i < qMin(10, int(causes.size())); ++i) out << "  " << causes[i].first << "\t" << causes[i].second << "\n";
    out << "not measured: places and sizes, colors, fonts and styles, animations, transitions, the bytes of pictures, chart data, media, names, and which layout a slide uses\n";
    return crashedOrWorse > 0 || byRank.size() > 1 ? 1 : 0;
}
#endif

} // namespace

int deckRoundTripMain(const QStringList &args)
{
    QTextStream out(stdout);
    if (args.value(1) == QLatin1String("roundtrip-child")) {   // one file for roundtrip-list: <file> <fd> <seconds> <folder for the saved files> <formats> <parent process>
        qputenv("TMPDIR", args.value(5).toUtf8());
#ifdef Q_OS_UNIX
        checkFile(args.value(2), args.value(6).split(QLatin1Char(','), Qt::SkipEmptyParts), args.value(3).toInt(), args.value(7).toLongLong());
#endif
        return 0;
    }
    if (args.value(1) == QLatin1String("roundtrip-digest")) {   // what the digest holds of a file, one line a thing (to see what a difference was)
        QString notes;
        const auto doc = deck::importAnyPresentationFile(args.value(2), &notes);
        if (!doc) {
            out << "cannot open: " << notes << "\n";
            return 1;
        }
        const DeckDigest g = digestOf(*doc);
        for (int i = 0; i < g.slides.size(); ++i) {
            const SlideDigest &d = g.slides[i];
            out << "slide " << i + 1 << (d.hidden ? " hidden" : "") << ", " << d.pictures << " pictures, " << d.charts << " charts, " << d.tables << " tables, " << d.shapes << " other objects, " << d.comments.size()
                << " comments, notes \"" << clip(d.notes) << "\"\n";
            for (const QString &t : d.texts) out << "  \"" << clip(t, 100) << "\"\n";
        }
        for (const QString &t : distinct(g.masterTexts)) out << "master \"" << clip(t, 100) << "\"\n";
        for (const auto &s : g.sections) out << "section \"" << clip(s.first) << "\" " << s.second << " slides\n";
        return 0;
    }
    if (args.value(1) == QLatin1String("roundtrip")) {
        const QStringList formats = args.size() > 3 ? args[3].split(QLatin1Char(','), Qt::SkipEmptyParts) : defaultFormats();
        out << columnNames() << "\n";
        out.flush();
        // (rows go to standard output, through a pipe-less write)
#ifdef Q_OS_UNIX
        checkFile(args.value(2), formats, STDOUT_FILENO);
#else
        checkFile(args.value(2), formats, 1);
#endif
        return 0;
    }
#ifdef Q_OS_UNIX
    return runList(args);
#else
    out << "roundtrip-list runs where processes can be held to a limit (Linux and macOS)\n";
    return 2;
#endif
}
