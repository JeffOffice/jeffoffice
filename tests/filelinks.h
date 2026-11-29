// Links the tests make: a symbolic link on Linux and macOS; on Windows a file's symbolic link (which needs the right to make one) or a folder's junction (which needs none).
#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

namespace filelinks {

// Makes `link` a link to `target`: a symbolic link on Linux and macOS; on Windows a file's symbolic link (which needs the right to make one) or a folder's junction (which needs none).
inline bool makeLink(const QString &target, const QString &link, bool folder)
{
#ifdef Q_OS_WIN
    QProcess p;
    QStringList args{QStringLiteral("/c"), QStringLiteral("mklink")};
    if (folder) args << QStringLiteral("/J");
    args << QDir::toNativeSeparators(link) << QDir::toNativeSeparators(target);
    p.start(QStringLiteral("cmd"), args);
    return p.waitForFinished(60000) && p.exitCode() == 0;
#else
    Q_UNUSED(folder)
    return QFile::link(target, link);
#endif
}

// Removes whatever is at `path`: a file, a link (not what it points to), or a folder with what it holds.
inline void removeAny(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isSymLink() && info.isDir()) {
#ifdef Q_OS_WIN
        // (a junction is a folder to the system, and removing it removes only itself)
        if (QDir().rmdir(path)) return;
#endif
        QDir(path).removeRecursively();
    } else if (info.isSymLink() && info.isDir()) {
        QDir().rmdir(path) || QFile::remove(path);
    } else {
        QFile::remove(path);
    }
}

} // namespace filelinks
