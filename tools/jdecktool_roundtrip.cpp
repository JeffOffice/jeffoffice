// The open, save, and reopen check of JeffDeck over lists of presentation files (docs/features/jeffdeck.md, "Fidelity and testing").
//   jdecktool roundtrip <file> [formats=pptx,potx,ppsx,odp,otp]
//       one file, in this process: opened, saved in each format, and each saved file opened again; one tab-separated row per format
//   jdecktool roundtrip-list <list.txt> <out.tsv> [seconds=60] [megabytes=6144] [parallel=4] [formats=...]
//       each file of the list (a path to a file on each line) in a child process of its own, held to `megabytes` of memory and `seconds` of CPU time (the kernel counts it);
//       the rows of every file written to <out.tsv>, then the summary: files by outcome, and the most common causes
// A row: file, size in bytes, format saved, open (opened | refused | crashed | hung | memory), the reason or last step, notes on the first open, save (saved | refused | -), things left out
// (told to the person at save), reopen (opened | refused | -), notes on the reopen, digest (same | different | -), the first difference, CPU milliseconds, peak megabytes.
// The digest is of what a slide holds that every format can say: the number of slides and their size, which are hidden, the text of every object (a table by its cells), in no particular order, the
// notes, and the count of pictures, tables, and other drawn objects of each slide (a fall in a count is a difference, a rise is not). It ignores places and sizes, colors, fonts and styles, animations, transitions, the bytes of a picture,
// picture frames with no picture and other placeholders with no text, names, layouts and masters.

#include "core/deck.h"
#include "core/items.h"
#include "io/presentationfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QTextStream>

#include <algorithm>
#include <map>

#ifdef Q_OS_UNIX
#include <csignal>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace jp;

namespace {

const int kMaxDepth = 64;   // groups inside groups (a file can nest as deep as it likes)
const int kMaxLines = 4000;
const qint64 kSlowMs = 10000;   // CPU milliseconds one step may take before the file is called slow   // lines of a slide's text kept in the digest

struct SlideDigest {
    bool hidden = false;
    QStringList texts;
    QString notes;
    int pictures = 0, tables = 0, shapes = 0;
    QStringList pictureKeys;   // each picture's kind and size in bytes, to say which one is gone
};
struct DeckDigest {
    QSizeF size;
    QVector<SlideDigest> slides;
};

QString plain(const QString &s)
{
    QString t = s;
    t.remove(QChar::ObjectReplacementCharacter);
    t.replace(QChar::LineSeparator, QLatin1Char(' '));
    t.replace(QChar::ParagraphSeparator, QLatin1Char(' '));
    return t.simplified();
}

QString storyText(const Document &doc, const QString &story)
{
    const QTextDocument *td = story.isEmpty() ? nullptr : doc.storyDoc(story);
    return td ? plain(td->toPlainText()) : QString();
}

void digestItems(const Document &doc, const ItemList &items, SlideDigest &d, int depth)
{
    for (const ItemPtr &it : items) {
        switch (it->type()) {
        case ItemType::Group:
            if (depth < kMaxDepth) digestItems(doc, static_cast<const GroupItem &>(*it).children, d, depth + 1);
            break;
        case ItemType::Picture:
            // (a frame with no picture in it is a placeholder, left to the ones the digest ignores)
            if (const QString id = static_cast<const PictureItem &>(*it).imageId; !id.isEmpty()) {
                ++d.pictures;
                if (d.pictureKeys.size() < 64) d.pictureKeys << QStringLiteral("%1 bytes").arg(doc.images.value(id).bytes.size());
            }
            break;
        case ItemType::Table: {
            const TableItem &t = static_cast<const TableItem &>(*it);
            ++d.tables;
            d.texts << QStringLiteral("table %1x%2").arg(t.rows).arg(t.cols);
            for (const TableCell &c : t.cells)
                if (!c.covered)
                    if (const QString s = storyText(doc, c.storyId) + storyText(doc, c.storyId2); !s.isEmpty() && d.texts.size() < kMaxLines) d.texts << s;
            break;
        }
        case ItemType::TextArt:
            if (const QString s = plain(static_cast<const TextArtItem &>(*it).text); !s.isEmpty() && d.texts.size() < kMaxLines) d.texts << s;
            ++d.shapes;
            break;
        case ItemType::Text:
        case ItemType::Shape: {
            const QString story = it->type() == ItemType::Text ? static_cast<const TextItem &>(*it).storyId : static_cast<const ShapeItem &>(*it).storyId;
            if (const QString s = storyText(doc, story); !s.isEmpty()) {
                if (d.texts.size() < kMaxLines) d.texts << s;
            }
            if (it->type() == ItemType::Shape && storyText(doc, story).isEmpty() && !it->role.startsWith(QLatin1String("ph:"))) ++d.shapes;
            break;
        }
        default:
            ++d.shapes;
        }
    }
}

DeckDigest digestOf(const Document &doc)
{
    DeckDigest g;
    g.size = doc.pageSize();
    for (const auto &p : doc.pages) {
        SlideDigest d;
        d.hidden = p->hidden;
        d.notes = plain(deck::notesText(doc, *p));
        digestItems(doc, p->items, d, 0);
        g.slides << d;
    }
    return g;
}

QString clip(QString s, int n = 60)
{
    s.replace(QLatin1Char('\t'), QLatin1Char(' ')).replace(QLatin1Char('\n'), QLatin1Char(' '));
    return s.size() > n ? s.left(n) + QStringLiteral("...") : s;
}

// Empty if the two say the same; else the first thing that differs, in words.
QString firstDifference(const DeckDigest &a, const DeckDigest &b)
{
    if (a.slides.size() != b.slides.size()) return QStringLiteral("slides %1 -> %2").arg(a.slides.size()).arg(b.slides.size());
    if (qAbs(a.size.width() - b.size.width()) > 1 || qAbs(a.size.height() - b.size.height()) > 1) return QStringLiteral("slide size");
    for (int i = 0; i < a.slides.size(); ++i) {
        const SlideDigest &x = a.slides[i], &y = b.slides[i];
        const QString at = QStringLiteral("slide %1 ").arg(i + 1);
        if (x.hidden != y.hidden) return at + QStringLiteral("hidden");
        // (the order of the objects is not compared: a save may stack them another way; the words are)
        QStringList left = x.texts, right = y.texts;
        for (const QString &t : x.texts) right.removeOne(t);
        for (const QString &t : y.texts) left.removeOne(t);
        if (!left.isEmpty() && !right.isEmpty()) return at + QStringLiteral("text \"%1\" -> \"%2\"").arg(clip(left.first()), clip(right.first()));
        if (!left.isEmpty()) return at + QStringLiteral("text lost \"%1\"").arg(clip(left.first()));
        if (!right.isEmpty()) return at + QStringLiteral("text added \"%1\"").arg(clip(right.first()));
        if (x.notes != y.notes) return at + QStringLiteral("notes");
        if (y.pictures < x.pictures) {
            QStringList gone = x.pictureKeys;
            for (const QString &k : y.pictureKeys) gone.removeOne(k);
            return at + QStringLiteral("pictures %1 -> %2 (not in the new: %3)").arg(x.pictures).arg(y.pictures).arg(gone.isEmpty() ? QStringLiteral("none by size") : gone.first());
        }
        if (y.tables < x.tables) return at + QStringLiteral("tables %1 -> %2").arg(x.tables).arg(y.tables);
        if (y.shapes < x.shapes) return at + QStringLiteral("shapes %1 -> %2").arg(x.shapes).arg(y.shapes);
    }
    return QString();
}

QString firstLine(const QString &s)
{
    return clip(s.section(QLatin1Char('\n'), 0, 0).trimmed(), 90);
}

int lineCount(const QString &s)
{
    return s.trimmed().isEmpty() ? 0 : s.trimmed().count(QLatin1Char('\n')) + 1;
}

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

// The CPU time this process has used, in milliseconds, and (on Unix) the limit moved on so that the next step has `seconds` of its own.
qint64 cpuMsSoFar(int seconds)
{
#ifdef Q_OS_UNIX
    struct rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    const qint64 used = qint64(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
    if (seconds > 0) {
        struct rlimit cpu{rlim_t(used / 1000 + seconds), rlim_t(used / 1000 + seconds) + 5};
        setrlimit(RLIMIT_CPU, &cpu);
    }
    return used;
#else
    Q_UNUSED(seconds)
    return 0;
#endif
}

// The check of one file in this process. Every row goes to `fd` as it is known, with "step" lines before each step, so that a crash says where.
void checkFile(const QString &path, const QStringList &formats, int fd, int stepSeconds = 0)
{
    auto step = [&](const QString &what) { writeRaw(fd, QStringLiteral("STEP\t%1\t%2\n").arg(what).arg(cpuMsSoFar(stepSeconds))); };
    const QString name = QFileInfo(path).fileName();
    const qint64 bytes = QFileInfo(path).size();
    auto row = [&](const QString &fmt, const QStringList &fields) {
        writeRaw(fd, QStringLiteral("ROW\t%1\t%2\t%3\t%4\n").arg(name, QString::number(bytes), fmt, fields.join(QLatin1Char('\t'))));
    };
    step(QStringLiteral("open"));
    QString notes;
    std::unique_ptr<Document> doc = deck::importAnyPresentationFile(path, &notes);
    if (!doc) {
        row(QStringLiteral("-"), {QStringLiteral("refused"), firstLine(notes), QStringLiteral("0"), QStringLiteral("-"), QStringLiteral("0"), QStringLiteral("-"), QStringLiteral("0"), QStringLiteral("-"), QString()});
        return;
    }
    const DeckDigest before = digestOf(*doc);
    QTemporaryDir dir;
    if (!dir.isValid()) {
        row(QStringLiteral("-"), {QStringLiteral("opened"), QStringLiteral("no folder to save in"), QStringLiteral("0"), QStringLiteral("-"), QStringLiteral("0"), QStringLiteral("-"), QStringLiteral("0"), QStringLiteral("-"), QString()});
        return;
    }
    for (const QString &fmt : formats) {
        const QString out = dir.filePath(QStringLiteral("out.") + fmt);
        step(QStringLiteral("save %1").arg(fmt));
        QString error;
        QStringList skipped;
        const bool saved = deck::saveAnyPresentationFile(*doc, out, &error, &skipped);
        if (!saved) {
            row(fmt, {QStringLiteral("opened"), firstLine(notes), QString::number(lineCount(notes)), QStringLiteral("refused: ") + firstLine(error), QStringLiteral("0"), QStringLiteral("-"), QStringLiteral("0"), QStringLiteral("-"), QString()});
            continue;
        }
        step(QStringLiteral("reopen %1").arg(fmt));
        QString again;
        std::unique_ptr<Document> reopened = deck::importAnyPresentationFile(out, &again);
        if (!reopened) {
            row(fmt, {QStringLiteral("opened"), firstLine(notes), QString::number(lineCount(notes)), QStringLiteral("saved"), QString::number(skipped.size()), QStringLiteral("refused: ") + firstLine(again), QStringLiteral("0"), QStringLiteral("-"), QString()});
            continue;
        }
        // (the reopen's notes are the ones the first open did not give: a note the file had when it came in is not the save's)
        QStringList fresh;
        const QStringList first = notes.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &l : again.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
            if (!first.contains(l)) fresh << l;
        again = fresh.join(QLatin1Char('\n'));
        const QString diff = firstDifference(before, digestOf(*reopened));
        row(fmt, {QStringLiteral("opened"), firstLine(notes), QString::number(lineCount(notes)), QStringLiteral("saved"), QString::number(skipped.size()) + (skipped.isEmpty() ? QString() : QStringLiteral(": ") + firstLine(skipped.first())),
                  QStringLiteral("opened"), QString::number(lineCount(again)) + (again.isEmpty() ? QString() : QStringLiteral(": ") + firstLine(again)), diff.isEmpty() ? QStringLiteral("same") : QStringLiteral("different"), diff});
    }
}

QStringList defaultFormats() { return {QStringLiteral("pptx"), QStringLiteral("potx"), QStringLiteral("ppsx"), QStringLiteral("odp"), QStringLiteral("otp")}; }

const QString kColumns = QStringLiteral("file\tbytes\tformat\topen\topen note\topen notes\tsave\tleft out\treopen\treopen notes\tdigest\tfirst difference\tcpu ms\tpeak MB\toutcome");

#ifdef Q_OS_UNIX
struct Child {
    pid_t pid = 0;
    int readFd = -1;
    QString file;
    qint64 bytes = 0;
    QString folder;
};

// One finished child, as table rows: what it wrote, and if it died before it finished, one row that says how and at which step.
QStringList rowsOf(const Child &c, int status, const struct rusage &usage, int seconds)
{
    QByteArray all;
    char buf[8192];
    for (ssize_t n; (n = ::read(c.readFd, buf, sizeof buf)) > 0 && all.size() < (1 << 20);) all.append(buf, n);
    ::close(c.readFd);
    const qint64 cpuMs = qint64(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
    const QString tail = QStringLiteral("\t%1\t%2").arg(cpuMs).arg(usage.ru_maxrss >> 10);
    QStringList rows;
    QString step = QStringLiteral("start");
    qint64 lastMs = 0, slowestMs = 0;
    QString slowestStep;
    for (const QString &line : QString::fromUtf8(all).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        if (line.startsWith(QLatin1String("STEP\t"))) {
            const QStringList p = line.split(QLatin1Char('\t'));
            const qint64 at = p.value(2).toLongLong();
            if (at - lastMs > slowestMs) { slowestMs = at - lastMs; slowestStep = step; }   // (the time since the last step line belongs to the step before it)
            lastMs = at;
            step = p.value(1);
        }
        else if (line.startsWith(QLatin1String("ROW\t"))) rows << line.mid(4);
    }
    if (cpuMs - lastMs > slowestMs) { slowestMs = cpuMs - lastMs; slowestStep = step; }
    const bool clean = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (!clean) {
        QString how;
        if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM) how = QStringLiteral("hung");
        else if (WIFSIGNALED(status) && WTERMSIG(status) == SIGXCPU) how = QStringLiteral("hung");
        else if ((WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL) || (WIFEXITED(status) && WEXITSTATUS(status) == 5)) how = QStringLiteral("memory");
        else how = QStringLiteral("crashed");
        // (a hung or crashed file: one row with the step it was in)
        rows.clear();
        rows << QStringLiteral("%1\t%2\t-\t%3\tat %4%5\t0\t-\t0\t-\t0\t-\t").arg(c.file).arg(c.bytes).arg(how, step, how == QLatin1String("hung") ? QStringLiteral(" (over %1 CPU seconds)").arg(seconds) : QString());
    }
    QStringList out;
    for (const QString &r : rows) {
        const QStringList f = r.split(QLatin1Char('\t'));
        QString outcome;
        const QString open = f.value(3), save = f.value(6), reopen = f.value(8), digest = f.value(10);
        if (open == QLatin1String("refused")) outcome = QStringLiteral("refused: ") + f.value(4).left(60);
        else if (open != QLatin1String("opened")) outcome = open + QStringLiteral(": ") + f.value(4).section(QLatin1Char(' '), 0, 1);
        else if (save.startsWith(QLatin1String("refused"))) outcome = QStringLiteral("save ") + save.left(70);
        else if (reopen.startsWith(QLatin1String("refused"))) outcome = QStringLiteral("reopen ") + reopen.left(70);
        else if (f.value(9).left(1) != QLatin1String("0") && f.value(7).left(1) != QLatin1String("0")) outcome = QStringLiteral("different, told at save and again at reopen: ") + f.value(7).section(QLatin1String(": "), 1).left(50);
        else if (f.value(9).left(1) != QLatin1String("0") && f.size() > 9) outcome = QStringLiteral("reopen note: ") + f.value(9).section(QLatin1String(": "), 1).left(70);
        else if (digest == QLatin1String("different") && f.value(7).left(1) != QLatin1String("0")) outcome = QStringLiteral("different, told at save: ") + f.value(7).section(QLatin1String(": "), 1).left(60);
        else if (digest == QLatin1String("different")) outcome = QStringLiteral("different (%1)").arg(f.value(11).section(QLatin1Char('"'), 0, 0).section(QLatin1String(" ("), 0, 0).trimmed().replace(QRegularExpression(QStringLiteral("[0-9]+")), QStringLiteral("N")));
        else outcome = QStringLiteral("ok");
        if (outcome == QLatin1String("ok") && slowestMs > kSlowMs && slowestStep.endsWith(f.value(2))) outcome = QStringLiteral("slow: %1 took %2 CPU s").arg(slowestStep).arg(slowestMs / 1000);
        out << r + tail + QLatin1Char('\t') + outcome;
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

int runList(const QStringList &args)
{
    QTextStream out(stdout);
    const QString listPath = args.value(2), tsv = args.value(3);
    const int seconds = args.value(4, QStringLiteral("60")).toInt(), megabytes = args.value(5, QStringLiteral("6144")).toInt(), parallel = qBound(1, args.value(6, QStringLiteral("4")).toInt(), 32);
    const QStringList formats = args.size() > 7 ? args[7].split(QLatin1Char(','), Qt::SkipEmptyParts) : defaultFormats();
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
    table.write((kColumns + QLatin1Char('\n')).toUtf8());
    QDir().mkpath(QDir::tempPath());
    std::map<pid_t, Child> running;
    QVector<QStringList> allRows;
    int next = 0;
    int crashedOrWorse = 0;
    out.flush();
    auto finishOne = [&]() {
        int status = 0;
        struct rusage usage{};
        const pid_t done = wait4(-1, &status, 0, &usage);
        if (done <= 0) return false;
        auto it = running.find(done);
        if (it == running.end()) return true;
        const QStringList rows = rowsOf(it->second, status, usage, seconds);
        for (const QString &r : rows) {
            table.write((r + QLatin1Char('\n')).toUtf8());
            allRows << r.split(QLatin1Char('\t'));
        }
        if (!(WIFEXITED(status) && WEXITSTATUS(status) == 0)) ++crashedOrWorse;
        QDir(it->second.folder).removeRecursively();
        running.erase(it);
        return true;
    };
    while (next < files.size() || !running.empty()) {
        while (next < files.size() && int(running.size()) < parallel) {
            const QString file = files[next++];
            int fds[2];
            if (::pipe(fds) != 0) {
                out << "cannot make a pipe\n";
                return 2;
            }
            QTemporaryDir folder;
            folder.setAutoRemove(false);
            const QString folderPath = folder.path();
            out.flush();
            // (the child is a new run of this program for the one file, not a copy of this process: a copy of a program with windowing threads is not safe to run on every system)
            const QByteArray self = QCoreApplication::applicationFilePath().toUtf8(), fileArg = file.toUtf8(), fdArg = QByteArray::number(fds[1]), secArg = QByteArray::number(seconds),
                             foldArg = folderPath.toUtf8(), fmtArg = formats.join(QLatin1Char(',')).toUtf8(), verb = QByteArrayLiteral("roundtrip-child");
            char *argv[] = {const_cast<char *>(self.constData()), const_cast<char *>(verb.constData()), const_cast<char *>(fileArg.constData()), const_cast<char *>(fdArg.constData()),
                            const_cast<char *>(secArg.constData()), const_cast<char *>(foldArg.constData()), const_cast<char *>(fmtArg.constData()), nullptr};
            const pid_t pid = fork();
            if (pid == 0) {
                ::close(fds[0]);
                const int null = ::open("/dev/null", O_WRONLY);
                if (null < 0) _exit(4);
                ::dup2(null, STDOUT_FILENO);
                ::dup2(null, STDERR_FILENO);
                struct rlimit cap{rlim_t(megabytes) << 20, rlim_t(megabytes) << 20};
                setrlimit(RLIMIT_AS, &cap);
                struct rlimit cpu{rlim_t(seconds) + 30, rlim_t(seconds) + 40};   // (the child moves its own limit for each step; this one is the most it can reach)
                setrlimit(RLIMIT_CPU, &cpu);
                execv(argv[0], argv);
                _exit(4);
            }
            ::close(fds[1]);
            Child c;
            c.pid = pid;
            c.readFd = fds[0];
            c.file = QFileInfo(file).fileName();
            c.bytes = QFileInfo(file).size();
            c.folder = folderPath;
            running[pid] = c;
        }
        if (!finishOne()) break;
    }
    table.close();

    // The summary: files by outcome (a file is its worst row), and the causes by number of files.
    QHash<QString, QString> worst;   // file -> outcome
    auto rank = [](const QString &o) { return o == QLatin1String("ok") || o.startsWith(QLatin1String("different, told")) ? 0 : o.startsWith(QLatin1String("different")) ? 1 : o.startsWith(QLatin1String("reopen note")) || o.startsWith(QLatin1String("slow")) ? 2 : o.startsWith(QLatin1String("refused")) ? 3 : o.startsWith(QLatin1String("save")) || o.startsWith(QLatin1String("reopen")) ? 4 : 5; };
    QHash<QString, QSet<QString>> causeFiles;
    QSet<QString> filesSeen;
    int leftOutFiles = 0;
    QSet<QString> leftOutSeen;
    for (const QStringList &f : allRows) {
        if (f.size() < 15) continue;
        const QString file = f[0] + QLatin1Char('|') + f[1], outcome = f[14];
        filesSeen << file;
        if (!worst.contains(file) || rank(outcome) > rank(worst[file])) worst[file] = outcome;
        if (rank(outcome) > 0) causeFiles[causeOf(outcome)] << file;
        if (f[7].left(1) != QLatin1String("0") && f[7] != QLatin1String("-") && !leftOutSeen.contains(file)) { leftOutSeen << file; ++leftOutFiles; }
    }
    QMap<QString, int> byKind;
    for (auto it = worst.cbegin(); it != worst.cend(); ++it) {
        const QString &o = it.value();
        const int r = rank(o);
        byKind[r == 0 ? (o == QLatin1String("ok") ? QStringLiteral("ok") : QStringLiteral("ok, but different in what the save told")) : r == 1 ? QStringLiteral("different with no word at save") : r == 2 ? (o.startsWith(QLatin1String("slow")) ? QStringLiteral("slow (one step over 10 CPU s)") : QStringLiteral("reopened with a note")) : r == 3 ? QStringLiteral("refused to open") :
               r == 4 ? QStringLiteral("a saved file refused or would not reopen") : o.section(QLatin1Char(':'), 0, 0)]++;
    }
    out << "roundtrip: " << files.size() << " files, " << filesSeen.size() << " with rows, formats " << formats.join(QLatin1Char(',')) << ", " << seconds << " CPU s and " << megabytes << " MB each, table " << tsv << "\n";
    for (auto it = byKind.cbegin(); it != byKind.cend(); ++it) out << "  " << it.value() << "\t" << it.key() << "\n";
    out << "  " << leftOutFiles << "\tfiles told something was left out at a save (not a failure)\n";
    QVector<QPair<int, QString>> causes;
    for (auto it = causeFiles.cbegin(); it != causeFiles.cend(); ++it) causes.append({int(it.value().size()), it.key()});
    std::sort(causes.begin(), causes.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    out << "top causes (files, cause):\n";
    for (int i = 0; i < qMin(10, int(causes.size())); ++i) out << "  " << causes[i].first << "\t" << causes[i].second << "\n";
    return crashedOrWorse > 0 || byKind.size() > 1 ? 1 : 0;
}
#endif

} // namespace

int deckRoundTripMain(const QStringList &args)
{
    QTextStream out(stdout);
    if (args.value(1) == QLatin1String("roundtrip-child")) {   // one file for roundtrip-list: <file> <fd> <seconds> <folder for the saved files> <formats>
        qputenv("TMPDIR", args.value(5).toUtf8());
#ifdef Q_OS_UNIX
        checkFile(args.value(2), args.value(6).split(QLatin1Char(','), Qt::SkipEmptyParts), args.value(3).toInt(), args.value(4).toInt());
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
            out << "slide " << i + 1 << (d.hidden ? " hidden" : "") << ", " << d.pictures << " pictures, " << d.tables << " tables, " << d.shapes << " other objects, notes \"" << clip(d.notes) << "\"\n";
            for (const QString &t : d.texts) out << "  \"" << clip(t, 100) << "\"\n";
        }
        return 0;
    }
    if (args.value(1) == QLatin1String("roundtrip")) {
        const QStringList formats = args.size() > 3 ? args[3].split(QLatin1Char(','), Qt::SkipEmptyParts) : defaultFormats();
        out << kColumns << "\n";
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
