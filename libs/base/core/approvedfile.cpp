#include "core/approvedfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include <memory>
#include <mutex>

#ifdef Q_OS_WIN
#    include <fcntl.h>
#    include <io.h>
#    include <windows.h>
#else
#    include <cerrno>
#    include <fcntl.h>
#    include <sys/stat.h>
#    include <unistd.h>
#endif

namespace jp {

namespace {

std::mutex g_hookLock;
std::shared_ptr<std::function<void(const QString &)>> g_hook;

#ifdef Q_OS_WIN
HANDLE handleOf(const QString &place)
{
    return CreateFileW(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(place).utf16()), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
}

QString finalPathOf(HANDLE h)
{
    wchar_t buf[2048];
    const DWORD n = GetFinalPathNameByHandleW(h, buf, DWORD(sizeof(buf) / sizeof(buf[0])), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (n == 0 || n >= sizeof(buf) / sizeof(buf[0])) return QString();
    QString s = QString::fromWCharArray(buf, int(n));
    if (s.startsWith(QLatin1String("\\\\?\\UNC\\"))) s = QLatin1String("\\\\") + s.mid(8);
    else if (s.startsWith(QLatin1String("\\\\?\\"))) s = s.mid(4);
    s.replace(QLatin1Char('\\'), QLatin1Char('/'));
    return s;
}

bool idOf(HANDLE h, DWORD *volume, DWORD *high, DWORD *low, bool *link)
{
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(h, &info)) return false;
    *volume = info.dwVolumeSerialNumber;
    *high = info.nFileIndexHigh;
    *low = info.nFileIndexLow;
    *link = false;
    if (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        FILE_ATTRIBUTE_TAG_INFO tag;
        // (a link of any kind, a junction too: its tag names another place; a placeholder of a file kept online is a reparse point that is not a link)
        if (GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)) && (tag.ReparseTag & 0x20000000u)) *link = true;
    }
    return !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
}
#endif

} // namespace

QString approvedPlaceOf(const QString &path)
{
    if (path.trimmed().isEmpty()) return QString();   // (no name is no place: never the folder the program happens to be in)
    const QFileInfo info(path);
    if (info.isDir()) return QString();
    QString canonical = info.canonicalFilePath();
#ifdef Q_OS_WIN
    // (a folder that is a junction is not worked out by the canonical name: the system's own final name of the file is the place)
    if (!canonical.isEmpty() && info.isFile()) {
        HANDLE h = CreateFileW(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(canonical).utf16()), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            const QString resolved = finalPathOf(h);
            CloseHandle(h);
            if (!resolved.isEmpty()) canonical = resolved;
        }
    }
#endif
    if (!canonical.isEmpty()) return canonical;
    const QFileInfo full(info.absoluteFilePath());
    const QString folder = full.dir().canonicalPath();
    return folder.isEmpty() ? QDir::cleanPath(full.absoluteFilePath()) : QDir::cleanPath(folder + QLatin1Char('/') + full.fileName());
}

QString approvedFileChangedMessage() { return QCoreApplication::translate("jp::office::sheet::DataSource", "The file changed while it was being opened, so nothing was read."); }

void setBeforeApprovedOpen(const std::function<void(const QString &place)> &hook)
{
    const std::lock_guard<std::mutex> guard(g_hookLock);
    g_hook = hook ? std::make_shared<std::function<void(const QString &)>>(hook) : nullptr;
}

bool openApprovedFile(const QString &place, QFile *file, QString *why)
{
    auto fail = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    const QString changed = approvedFileChangedMessage();
    if (place.isEmpty()) return fail(QCoreApplication::translate("jp::office::sheet::DataSource", "The file is not there."));
    std::shared_ptr<std::function<void(const QString &)>> hook;
    {
        const std::lock_guard<std::mutex> guard(g_hookLock);
        hook = g_hook;
    }
    if (hook) (*hook)(place);
#ifdef Q_OS_WIN
    HANDLE h = handleOf(place);
    if (h == INVALID_HANDLE_VALUE) return fail(GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND ? QCoreApplication::translate("jp::office::sheet::DataSource", "The file is not there.") : QCoreApplication::translate("jp::office::sheet::DataSource", "The file can't be opened."));
    DWORD volume = 0, high = 0, low = 0;
    bool link = false;
    const bool plain = idOf(h, &volume, &high, &low, &link);
    HANDLE fresh = handleOf(place);
    DWORD volume2 = 0, high2 = 0, low2 = 0;
    bool link2 = false;
    const bool same = fresh != INVALID_HANDLE_VALUE && idOf(fresh, &volume2, &high2, &low2, &link2) && volume == volume2 && high == high2 && low == low2;
    const QString there = finalPathOf(h), freshThere = fresh != INVALID_HANDLE_VALUE ? finalPathOf(fresh) : QString();
    if (fresh != INVALID_HANDLE_VALUE) CloseHandle(fresh);
    if (!plain && !link) {
        CloseHandle(h);
        return fail(QCoreApplication::translate("jp::office::sheet::DataSource", "That is not a file."));
    }
    // (what was opened is not a link, is the file the place names now, by its identity and by its final path, and the place still works out to itself)
    if (link || !same || there.isEmpty() || there.compare(freshThere, Qt::CaseInsensitive) != 0 || there.compare(place, Qt::CaseInsensitive) != 0 || approvedPlaceOf(place).compare(place, Qt::CaseInsensitive) != 0) {
        CloseHandle(h);
        return fail(changed);
    }
    const int fd = _open_osfhandle(intptr_t(h), _O_RDONLY | _O_BINARY);
    if (fd < 0) {
        CloseHandle(h);
        return fail(QCoreApplication::translate("jp::office::sheet::DataSource", "The file can't be opened."));
    }
    if (!file->open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        _close(fd);
        return fail(QCoreApplication::translate("jp::office::sheet::DataSource", "The file can't be opened."));
    }
    return true;
#else
    const QByteArray name = QFile::encodeName(place);
    // (no link at the end is followed; a pipe that took the file's place is not waited for)
    const int fd = ::open(name.constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) {
        if (errno == ELOOP) return fail(changed);
        return fail(errno == ENOENT || errno == ENOTDIR ? QCoreApplication::translate("jp::office::sheet::DataSource", "The file is not there.") : QCoreApplication::translate("jp::office::sheet::DataSource", "The file can't be opened."));
    }
    struct stat opened;
    struct stat now;
    if (::fstat(fd, &opened) != 0) {
        ::close(fd);
        return fail(QCoreApplication::translate("jp::office::sheet::DataSource", "The file can't be opened."));
    }
    if (!S_ISREG(opened.st_mode)) {
        ::close(fd);
        return fail(QCoreApplication::translate("jp::office::sheet::DataSource", "That is not a file."));
    }
    // (the identity of what was opened against the place as it is now, and the place against itself: a folder on the way that became a link works out to another place)
    bool same = ::stat(name.constData(), &now) == 0 && now.st_dev == opened.st_dev && now.st_ino == opened.st_ino && approvedPlaceOf(place) == place;
#    if defined(Q_OS_LINUX)
    if (same) {
        char buf[4096];
        const QByteArray proc = "/proc/self/fd/" + QByteArray::number(fd);
        const ssize_t n = ::readlink(proc.constData(), buf, sizeof(buf) - 1);
        if (n > 0 && buf[0] == '/') same = QFile::decodeName(QByteArray(buf, int(n))) == place;
    }
#    elif defined(Q_OS_MACOS)
    if (same) {
        char buf[1024];
        if (::fcntl(fd, F_GETPATH, buf) == 0) same = QFile::decodeName(buf) == place;
    }
#    endif
    if (!same) {
        ::close(fd);
        return fail(changed);
    }
    if (!file->open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return fail(QCoreApplication::translate("jp::office::sheet::DataSource", "The file can't be opened."));
    }
    return true;
#endif
}

} // namespace jp
