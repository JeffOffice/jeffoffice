#pragma once
// A test of what a run that ended with no clean exit leaves behind (a power cut, a crash): this program is started again, alone, on one test function that does its work and ends
// at once with std::_Exit; the test then looks at what that run left. The helper function does nothing unless the test that starts it has set the folder it is to use.
#include <QCoreApplication>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <cstdlib>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace jptest {

constexpr const char *kCrashRoot = "JP_TEST_CRASH_ROOT";   // the folder of the recovery copies
constexpr const char *kCrashFile = "JP_TEST_CRASH_FILE";   // the file the helper opens
constexpr const char *kCrashApp = "JP_TEST_CRASH_APP";     // the application name of the test's own folders (the helper's are the test's)

inline QString crashEnv(const char *name) { return QString::fromLocal8Bit(qgetenv(name)); }
inline bool isCrashHelper() { return !qgetenv(kCrashRoot).isEmpty(); }

// Ends this run as a crash does: nothing is closed, nothing is cleaned up.
// (On Windows the run is ended from outside its own shutdown: an exit there first stops the other threads where they stand and then unloads the libraries, and that
// unloading can wait forever on a lock one of the stopped threads still held.)
[[noreturn]] inline void endWithoutCleanExit()
{
#ifdef Q_OS_WIN
    TerminateProcess(GetCurrentProcess(), 0);
#endif
    std::_Exit(0);
}

// Starts this program again with `args` (the test function of the helper, and the class that holds it) and waits for it to end, for at most three minutes.
inline bool runCrashHelper(const QStringList &args, const QString &root, const QString &file, QString *why)
{
    QProcess helper;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QString::fromLatin1(kCrashRoot), root);
    env.insert(QString::fromLatin1(kCrashFile), file);
    env.insert(QString::fromLatin1(kCrashApp), QCoreApplication::applicationName());
    helper.setProcessEnvironment(env);
    helper.setProcessChannelMode(QProcess::MergedChannels);
    helper.start(QCoreApplication::applicationFilePath(), args);
    if (!helper.waitForStarted(30000)) {
        *why = QStringLiteral("the helper did not start");
        return false;
    }
    if (!helper.waitForFinished(180000)) {
        helper.kill();
        helper.waitForFinished(10000);
        *why = QStringLiteral("the helper did not end: ") + QString::fromLocal8Bit(helper.readAll().right(2000));
        return false;
    }
    if (helper.exitStatus() != QProcess::NormalExit || helper.exitCode() != 0) {
        *why = QStringLiteral("the helper failed: ") + QString::fromLocal8Bit(helper.readAll().right(2000));
        return false;
    }
    return true;
}

} // namespace jptest
