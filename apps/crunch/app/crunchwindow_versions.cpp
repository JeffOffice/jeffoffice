// Version History (File > Info) for a workbook: copies kept on this computer, to open beside the workbook and to go back to. The copies are kept by libs/shell/app/versionstore.cpp.

#include "app/crunchwindow.h"
#include "app/versionhistory.h"
#include "office/officecrypt.h"

#include "app/plaintext.h"
#include "app/otherformats.h"
#include "core/appinfo.h"
#include "core/sheetobjects.h"
#include "sheet/oldsave.h"
#include "sheet/xlsxsave.h"

#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStatusBar>
#include <QThread>
#include <QVBoxLayout>

namespace jp {

namespace {
const QString kVersionEnding = QStringLiteral(".xlsx");
}

QVector<write::DocVersion> CrunchWindow::versions() const
{
    if (m_path.isEmpty()) return {};
    return write::VersionStore(m_path, kVersionEnding).list();
}

bool CrunchWindow::saveVersion(const QString &name)
{
    if (!m_session || !m_loaded || !m_loaded->book || m_saving || !commitEdit()) return false;
    if (m_path.isEmpty()) {
        notice(tr("Version History"), tr("Save the workbook first. A version is kept for a file, under the file's name."), true);
        return false;
    }
    if (m_loading || !m_haveCalc) {
        notice(tr("Version History"), tr("The workbook is still being read. Keep a version when the status bar says Ready."), true);
        return false;
    }
    if (m_calculating) {
        notice(tr("Version History"), tr("The formulas are still being worked out. Keep a version when the status bar says Ready."), true);
        return false;
    }
    syncPanes();
    auto snapshot = std::make_shared<crunch::EditSession::Snapshot>();
    QString why;
    // (the tables of an .ods workbook have no parts in the file: the version, an .xlsx, makes them, so that it holds the tables)
    const bool odsTables = m_loaded->book->foreignBook() && m_loaded->book->pivots().tableCount() > 0;
    if (!m_session->takeSnapshot(snapshot.get(), &why, odsTables, m_path)) {
        notice(tr("Version History"), why, true);
        return false;
    }
    if (m_objects) m_objects->addToSave(&snapshot->changes);
    // (a version of a workbook of the older binary form with a macro project is kept as the kind that holds it)
    if (!copyTargetKind().isEmpty()) snapshot->changes.targetKind = copyTargetKind();
    const QString path = m_path;
    write::VersionStore probe(path, kVersionEnding);
    const QString label = name.trimmed().isEmpty() ? tr("Version %1").arg(probe.list().size() + 1) : name;
    setStatus(tr("Keeping a version…"));
    const std::shared_ptr<office::sheet::Workbook> book = m_loaded->book;
    const QPointer<CrunchWindow> self(this);
    // (a version of a workbook that asks for a password asks for it too)
    // (what the versions on disk have, until the file is saved with a new password: none is kept in the clear for a window that has one)
    const QString keptWith = m_versions.forNew(hasUserPassword() ? m_filePassword : QString());
    const bool protect = m_fileProtected || !keptWith.isEmpty();
    const auto secret = std::make_shared<QString>(keptWith.isEmpty() ? office::defaultPassword() : keptWith);
    QThread *thread = QThread::create([self, book, snapshot, path, label, protect, secret] {
        QByteArray bytes;
        QString message;
        office::sheet::SaveReport report;
        bool ok = office::sheet::saveXlsx(*book, snapshot->changes, &bytes, &message, &report);
        if (ok && protect) {
            bytes = office::encryptPackage(bytes, *secret);
            if (bytes.isEmpty()) {
                ok = false;
                message = QCoreApplication::translate("jp::CrunchWindow", "The workbook could not be protected with the password.");
            }
        }
        if (ok) ok = write::VersionStore(path, kVersionEnding).add(label, bytes, &message);
        QMetaObject::invokeMethod(qApp, [self, ok, message] {
            if (!self) return;
            self->setStatus(ok ? tr("Kept a version of %1.").arg(self->displayName()) : tr("Ready"));
            if (!ok) self->notice(tr("Version History"), tr("The version couldn't be kept.\n%1").arg(message), true);
            Q_EMIT self->versionKept(ok);
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
    return true;
}

bool CrunchWindow::restoreVersion(const QString &file)
{
    if (!m_session || m_path.isEmpty() || m_saving) return false;
    // (the version is put in the workbook's own file, so that is a file of the usual kind)
    // (a workbook with macros is put back in its own file too: the version holds the project)
    const QString ending = QFileInfo(m_path).suffix().toLower();
    if ((ending != QLatin1String("xlsx") && !(crunch::workbookKindHoldsMacros(ending) && ending == saveKind())) || savesAsANewFile()) {
        notice(tr("Version History"), tr("Going back works for a workbook saved as an .xlsx file. Open the version as a copy instead."), true);
        return false;
    }
    write::VersionStore store(m_path, kVersionEnding);
    const QByteArray bytes = store.read(file);
    if (bytes.isEmpty()) {
        notice(tr("Version History"), tr("That version can't be opened."), true);
        return false;
    }
    QString which = file;
    for (const write::DocVersion &v : store.list())
        if (v.file == file) which = v.name;
    const QString path = m_path;
    // What the workbook is now is kept first: going back loses nothing.
    auto link = std::make_shared<QMetaObject::Connection>();
    *link = connect(this, &CrunchWindow::versionKept, this, [this, link, bytes, path, which](bool ok) {
        disconnect(*link);
        if (!ok) return;
        QString why;
        if (!office::sheet::writeFileAtomically(path, bytes, &why)) {
            notice(tr("Version History"), tr("The version couldn't be put back.\n%1").arg(why), true);
            return;
        }
        m_reopening = true;
        openFile(path, OpenHow::Normal);
        m_reopening = false;
        setStatus(tr("Went back to \"%1\".").arg(which));
    });
    if (!saveVersion(tr("Before restoring \"%1\"").arg(which))) {
        disconnect(*link);
        return false;
    }
    return true;
}

bool CrunchWindow::openVersionCopy(const QString &file)
{
    if (m_path.isEmpty()) return false;
    const QByteArray bytes = write::VersionStore(m_path, kVersionEnding).read(file);
    if (bytes.isEmpty()) return false;
    // (the copy is read from a file that stays while its window is open: one of the program's own, older ones go)
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/versions");
    QDir().mkpath(dir);
    for (const QFileInfo &old : QDir(dir).entryInfoList(QDir::Files))
        if (old.lastModified().daysTo(QDateTime::currentDateTime()) > 7) QFile::remove(old.absoluteFilePath());
    const QString path = QStringLiteral("%1/%2 (version %3).%4").arg(dir, QFileInfo(m_path).completeBaseName(), QString::number(QDateTime::currentMSecsSinceEpoch()), copyKind());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) return false;
    return openFile(path, OpenHow::Copy);
}

void CrunchWindow::versionHistory()
{
    if (!m_session) return;
    if (m_path.isEmpty()) {
        notice(tr("Version History"), versionsNeedAFile(VersionHistoryHost::Kind::Workbook), true);
        return;
    }
    VersionHistoryHost host;
    host.kind = VersionHistoryHost::Kind::Workbook;
    host.path = m_path;
    host.extension = kVersionEnding;
    host.keep = [this](const QString &name, QObject *dialog, const std::function<void()> &refresh) {
        // (a version is kept on a thread of its own: the list is made again when it is done)
        auto link = std::make_shared<QMetaObject::Connection>();
        *link = connect(this, &CrunchWindow::versionKept, dialog, [link, refresh](bool) {
            disconnect(*link);
            refresh();
        });
        if (!saveVersion(name)) {
            disconnect(*link);
            return false;
        }
        return true;
    };
    host.openCopy = [this](const QString &copy) { openVersionCopy(QFileInfo(copy).fileName()); };
    host.restore = [this](const QString &file) { return restoreVersion(file); };
    showVersionHistory(this, host);
}

} // namespace jp
