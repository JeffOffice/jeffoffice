// What the tests of "the file read is the file shown" share: a place a workbook names, whose name can be swapped (a plain file, a link, a folder that is a link) between the question and
// the read, and the cases every reader goes through: re-pointed while asked, a plain file replaced by a link, by another plain file, and the ordinary reads.
#pragma once

#include "core/approvedfile.h"
#include "crunchbooks.h"
#include "filelinks.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTest>
#include <functional>
#include <memory>

namespace crunchtest {

using filelinks::makeLink;
using filelinks::removeAny;

// The name a workbook gives for a file, "d": a file in the folder, or (viaFolder) a file in a folder "d" that can be a link. The holders "x" and "y" are real: what d is made to be.
struct Place {
    Folder folder;
    bool viaFolder;
    QString ext;
    QString prefix;   // before each name (a name with other letters in it)
    Place(bool folderLink, const QString &extension, const QString &namePrefix = QString()) : viaFolder(folderLink), ext(extension), prefix(namePrefix) {}
    ~Place() { removeAny(holder(QStringLiteral("d"))); }
    // The holder of a name: the folder, or the file itself.
    QString holder(const QString &name) const { return folder.dir.filePath(prefix + name + (viaFolder ? QString() : ext)); }
    // The file as the workbook names it, and as it is in a holder.
    QString path(const QString &name = QStringLiteral("d")) const { return viaFolder ? holder(name) + QStringLiteral("/data") + ext : holder(name); }
    // The name as the file stores it, relative to the folder the workbook is in.
    QString relative(const QString &name = QStringLiteral("d")) const { return viaFolder ? prefix + name + QStringLiteral("/data") + ext : prefix + name + ext; }
    bool put(const QString &name, const QByteArray &bytes)
    {
        removeAny(holder(name));
        if (viaFolder && !QDir().mkpath(holder(name))) return false;
        QFile f(path(name));
        return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
    }
    // "d" is another name for what the holder has.
    bool link(const QString &name, const QString &to)
    {
        removeAny(holder(name));
        return makeLink(holder(to), holder(name), viaFolder);
    }
    static bool canLink(bool folder)
    {
        static int memo[2] = {-1, -1};
        int &m = memo[folder ? 1 : 0];
        if (m < 0) {
            Folder f;
            const QString real = f.dir.filePath(QStringLiteral("real"));
            QFile file(real);
            if (folder) QDir().mkpath(real);
            else if (file.open(QIODevice::WriteOnly)) file.close();
            m = makeLink(real, f.dir.filePath(QStringLiteral("link")), folder) ? 1 : 0;
            removeAny(f.dir.filePath(QStringLiteral("link")));
        }
        return m == 1;
    }
};

// One reader of a file a workbook names, as the person uses it. Everything is a function so that each test file brings its own workbook: a window that has `p.relative()` or `p.path()` as the file,
// with x's bytes where d is, and y's beside it.
struct ShownReader {
    QString name;
    QString ext;
    QByteArray x, y;
    std::function<bool(Place &)> open;                           // the window with the workbook that names d (after d is arranged)
    std::function<void(const std::function<void()> &)> onAsk;    // what the window does at its question: first `hook`, then yes
    std::function<void()> run;                                   // the person's action, then waiting until it is done
    std::function<QString()> seen;                               // "x", "y", or "none" (what the workbook has of them)
    std::function<QString()> said;                               // what the window told
    std::function<int()> steps;                                  // steps of Undo
    bool asks = true;                                            // the reader asks before it reads (false: the person's own action is the yes)
};

// Runs the cases of "the file read is the file shown" for one reader; the text of the first thing wrong, "SKIP: why" when the system can't make what is needed, "" when all is as it should be.
inline QString runShownCases(const std::function<std::unique_ptr<ShownReader>(Place &)> &make, const QString &ext, bool folderLink, const QString &caseName)
{
    const QString changed = jp::approvedFileChangedMessage();
    if (!Place::canLink(folderLink)) return QStringLiteral("SKIP: this system can't make a %1 link here").arg(folderLink ? QStringLiteral("folder") : QStringLiteral("file"));
    const bool nonAscii = caseName == QLatin1String("nonascii");
    Place p(folderLink, ext, nonAscii ? QString::fromUtf8("d\xC3\xA4t\xC3\xA4-\xE6\x97\xA5\xE6\x9C\xAC-") : QString());
    const std::unique_ptr<ShownReader> r = make(p);
    if (!p.put(QStringLiteral("x"), r->x) || !p.put(QStringLiteral("y"), r->y)) return QStringLiteral("the files can't be made");
    bool plain = caseName != QLatin1String("repointed") && caseName != QLatin1String("viaLink");
    if (plain ? !p.put(QStringLiteral("d"), r->x) : !p.link(QStringLiteral("d"), QStringLiteral("x"))) return QStringLiteral("d can't be made");
    if (!r->open(p)) return QStringLiteral("the window did not open");
    std::function<void()> atAsk, beforeOpen;
    QString want;
    if (caseName == QLatin1String("repointed")) {
        atAsk = [&] { p.link(QStringLiteral("d"), QStringLiteral("y")); };
        want = QStringLiteral("none");
    } else if (caseName == QLatin1String("linkSwap")) {
        beforeOpen = [&] { p.link(QStringLiteral("d"), QStringLiteral("y")); };
        want = QStringLiteral("none");
    } else if (caseName == QLatin1String("plainSwap")) {
        beforeOpen = [&] { p.put(QStringLiteral("d"), r->y); };   // (the same name, new content: the same place, so it is read)
        want = QStringLiteral("y");
    } else {
        want = QStringLiteral("x");
    }
    if (!r->asks && atAsk) {   // (no question to swap at: the swap is made just before the open, as for a link swapped there)
        beforeOpen = atAsk;
        atAsk = nullptr;
    }
    bool swapped = false;
    jp::setBeforeApprovedOpen([&](const QString &) {
        if (beforeOpen && !swapped) {
            swapped = true;
            beforeOpen();
        }
    });
    struct Reset {
        ~Reset() { jp::setBeforeApprovedOpen(nullptr); }
    } reset;
    r->onAsk([&] {
        if (atAsk) atAsk();
    });
    r->run();
    const QString got = r->seen();
    if (got != want) return QStringLiteral("%1/%2: the workbook has %3, expected %4 (said: %5)").arg(caseName, folderLink ? QStringLiteral("folder") : QStringLiteral("file"), got, want, r->said());
    if (want == QLatin1String("none")) {
        if (r->steps() != 0) return QStringLiteral("%1: a refused read left %2 steps of Undo").arg(caseName).arg(r->steps());
        if (r->said().isEmpty()) return QStringLiteral("%1: nobody was told").arg(caseName);
        if (caseName == QLatin1String("linkSwap") && !r->said().contains(changed)) return QStringLiteral("%1: told '%2' instead of the changed message").arg(caseName, r->said());
    }
    return QString();
}

} // namespace crunchtest
