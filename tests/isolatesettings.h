#pragma once
// A test program never touches the person's real settings (the Recent list, the options): from the moment the program starts, the settings go to a folder of its own that is taken away
// again when it ends. Including this header is enough (the test programs that have a main() of their own include it; testrunner.cpp does too). `settingsStayInTheRunsFolder()` proves it at the
// end of a run: a setting with a name no other program has is written the way the apps write theirs, and is found in the run's own folder and not in the person's. (A checksum of the
// person's files would also change when another program, the person's own JeffWrite open beside the tests among them, saved its settings meanwhile.)

#include "endguard.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>

namespace jptest {

// The folder the person's settings files are in (the same for every app of the suite).
inline QString realSettingsFolder()
{
    static const QString folder = QFileInfo(QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("JeffOffice"), QStringLiteral("JeffOffice")).fileName()).absolutePath();
    return folder;
}

#if !(defined(Q_OS_UNIX) && !defined(Q_OS_MACOS))
// Folders a run that was killed left in Qt's test folders (named "jptest-" and the process number) are taken away once they are a day old. Only the names this header makes.
inline void removeStaleTestFolders()
{
    const QDateTime limit = QDateTime::currentDateTime().addDays(-1);
    for (QStandardPaths::StandardLocation where : {QStandardPaths::GenericDataLocation, QStandardPaths::GenericCacheLocation, QStandardPaths::GenericConfigLocation}) {
        const QDir root(QStandardPaths::writableLocation(where));
        for (const QFileInfo &fi : root.entryInfoList({QStringLiteral("jptest-*")}, QDir::Dirs | QDir::NoDotAndDotDot))
            if (fi.lastModified() < limit) QDir(fi.absoluteFilePath()).removeRecursively();
    }
}
#endif

// Where this run's settings are.
inline const QString &isolatedSettingsFolder()
{
    static QTemporaryDir dir;
    static const bool redirected = [] {
        realSettingsFolder();   // (found before the settings are moved: after, it would be the run's own)
        // (the system's own store cannot be moved on macOS and Windows, where it is the preferences and the registry: a run keeps its settings in files, which can, and the
        // apps make theirs in QSettings::defaultFormat())
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dir.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        // (a program the run starts, an app made to take a screenshot, finds these in its environment and keeps its settings in the same folder: it is not this process, and would otherwise write to the person's)
        qputenv("JP_TESTING", "1");
        qputenv("JP_SETTINGS_FOLDER", dir.path().toUtf8());
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
        // (the data and cache folders too: recovery copies, versions, templates, and what else the apps keep there. Where the environment cannot move them, a test that writes there uses TestModeGuard.)
        // (JP_TEST_SHARED_DATA: a helper process of the isolation test is given the folder its partner has, to show what the isolation prevents)
        qputenv("XDG_DATA_HOME", qEnvironmentVariableIsSet("JP_TEST_SHARED_DATA") ? qgetenv("JP_TEST_SHARED_DATA") : (dir.path() + QStringLiteral("/data")).toUtf8());
        qputenv("XDG_CACHE_HOME", (dir.path() + QStringLiteral("/cache")).toUtf8());
        qputenv("XDG_STATE_HOME", (dir.path() + QStringLiteral("/state")).toUtf8());
#else
        // (Windows and macOS: Qt asks the system for these folders and ignores APPDATA, LOCALAPPDATA, and HOME, so the environment cannot move them. Qt's test mode puts them under a
        // "qttest" folder in the home instead, and the program's name in them is made this process's own, because the parts of one program run side by side (tools/ci_tests.sh) and
        // would share one default theme, one My Templates, one dictionary. This runs before the first standard path is asked for; the folders are taken away when the process ends.
        // A helper process of the isolation test, started with JP_TEST_SHARED_DATA, takes the one name that its partner takes too.)
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName(qEnvironmentVariableIsSet("JP_TEST_SHARED_DATA") ? QStringLiteral("jptest-shared") : QStringLiteral("jptest-") + QString::number(QCoreApplication::applicationPid()));
        removeStaleTestFolders();
        static const struct Cleaner {
            ~Cleaner()
            {
                if (qEnvironmentVariableIsSet("JP_TEST_SHARED_DATA")) return;   // (the test that started the helpers takes these away)
                for (QStandardPaths::StandardLocation where : {QStandardPaths::AppDataLocation, QStandardPaths::CacheLocation, QStandardPaths::AppConfigLocation})
                    QDir(QStandardPaths::writableLocation(where)).removeRecursively();
            }
        } cleaner;
#endif
        return true;
    }();
    Q_UNUSED(redirected)
    static const QString path = dir.path();
    return path;
}

struct IsolateSettings {
    IsolateSettings() { isolatedSettingsFolder(); }
};
inline const IsolateSettings isolateSettingsOnStart;

// Whether a file of the folder holds the text.
inline bool folderHolds(const QString &folder, const QByteArray &text)
{
    for (const QFileInfo &fi : QDir(folder).entryInfoList({QStringLiteral("*.conf"), QStringLiteral("*.ini")}, QDir::Files)) {
        QFile f(fi.absoluteFilePath());
        if (f.open(QIODevice::ReadOnly) && f.readAll().contains(text)) return true;
    }
    return false;
}

// Writes a setting under a name of this run's own, through the store the apps use, and says it was kept in the settings folder the run made and nowhere in the person's.
inline bool settingsStayInTheRunsFolder()
{
    const QString key = QStringLiteral("jptest/probe-%1-%2").arg(QCoreApplication::applicationPid()).arg(QDateTime::currentMSecsSinceEpoch());
    {
        QSettings app(QSettings::defaultFormat(), QSettings::UserScope, QStringLiteral("JeffOffice"), QStringLiteral("JeffWrite"));   // (as the apps make theirs)
        app.setValue(key, 1);
        app.sync();
    }
    const QString written = QSettings(QSettings::defaultFormat(), QSettings::UserScope, QStringLiteral("JeffOffice"), QStringLiteral("JeffWrite")).fileName();
    const QByteArray name = key.mid(QStringLiteral("jptest/").size()).toUtf8();
    const bool kept = QFileInfo(written).absolutePath().startsWith(QDir::tempPath() + QLatin1Char('/')) && folderHolds(QFileInfo(written).absolutePath(), name);
    const bool leaked = folderHolds(realSettingsFolder(), name);
    {
        QSettings app(QSettings::defaultFormat(), QSettings::UserScope, QStringLiteral("JeffOffice"), QStringLiteral("JeffWrite"));   // (as the apps make theirs)
        app.remove(key);
    }
    return kept && !leaked;
}

// A test that saves to the program's own data folder (My Templates, the dictionary) puts it in Qt's test folder instead, and puts it back however the test ends. The test folder is
// named by the program, and the parts of one program run side by side (tools/ci_tests.sh) and would share it, one part's "start with no templates" taking another part's file away; so
// while the guard is up the folder is this process's own (its process number is in the name), and it is taken away again with the guard.
struct TestModeGuard {
    QString nameBefore;
    bool modeBefore = false;
    TestModeGuard()
    {
        modeBefore = QStandardPaths::isTestModeEnabled();   // (on Windows and macOS the whole run is in test mode: the guard leaves it so)
        nameBefore = QCoreApplication::applicationName();
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName(nameBefore + QLatin1Char('-') + QString::number(QCoreApplication::applicationPid()));
    }
    ~TestModeGuard()
    {
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
        QCoreApplication::setApplicationName(nameBefore);
        QStandardPaths::setTestModeEnabled(modeBefore);
    }
    TestModeGuard(const TestModeGuard &) = delete;
    TestModeGuard &operator=(const TestModeGuard &) = delete;
};

} // namespace jptest
