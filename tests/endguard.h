#pragma once
// The guard every test program has at its end (it comes with tests/isolatesettings.h, which every test program includes: tools/check_test_isolation.py fails a program that lacks it).
// Once a program's tests have finished and their results are written, the program is expected to be gone in seconds. A program that is still there after JP_END_WAIT_MS (30 seconds
// when the variable is not set) is ended at once, after a line says so: its name, its threads, and the processor time it used. A program stuck at its end held up a whole job for 45 minutes,
// and the leftover program held a Qt library file open so that the jobs after it failed in their set-up (Dec 22 2026).
//   - A program that starts with the shared runner (tests/testrunner.cpp) calls endguard::finished(code) itself.
//   - A program that starts with QTEST_MAIN or QTEST_GUILESS_MAIN has no main of ours: the guard finds out that its application object is gone through Qt's post routines.
// The file named by JP_DONE_FILE (tools/ci_tests.sh) is written here too, so the program outside that waits for the end (tools/ci_wait_exit.sh) watches every program. The
// guard's own thread cannot save a program that is stuck while Windows unloads its libraries (every other thread is gone by then): that case is the outside script's, which ends the program.
// The end is TerminateProcess on Windows (an exit there first stops the other threads and unloads the libraries, which is what can wait for ever: tests/crashhelper.h) and std::_Exit elsewhere.

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QThread>

#include <QLibrary>

#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace jptest {
namespace endguard {

// The file of JP_DONE_FILE, taken out of the environment when the program starts, so that a program this one starts (a test's child run of itself) does not write it too.
inline QByteArray &doneFile()
{
    static QByteArray file = [] {
        const QByteArray f = qgetenv("JP_DONE_FILE");
        qunsetenv("JP_DONE_FILE");
        return f;
    }();
    return file;
}

// What is cheap to say about this process: its threads and the processor time it has used.
inline QByteArray evidence()
{
    QByteArray out;
    int threads = 0;
#ifdef Q_OS_LINUX
    const QDir tasks(QStringLiteral("/proc/self/task"));
    for (const QString &t : tasks.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        ++threads;
        QFile comm(tasks.filePath(t + QStringLiteral("/comm")));
        QFile wchan(tasks.filePath(t + QStringLiteral("/wchan")));
        const QByteArray c = comm.open(QIODevice::ReadOnly) ? comm.readAll().trimmed() : QByteArray();
        const QByteArray w = wchan.open(QIODevice::ReadOnly) ? wchan.readAll().trimmed() : QByteArray();
        out += "\n  thread " + t.toLatin1() + " " + c + " waits in " + (w.isEmpty() ? QByteArray("(unknown)") : w);
    }
#endif
    double cpu = -1;
#ifndef Q_OS_WIN   // (clock() counts the time since the program started on Windows, not the time it worked)
    const std::clock_t used = std::clock();
    if (used != std::clock_t(-1)) cpu = double(used) / double(CLOCKS_PER_SEC);
#endif
    return "threads=" + (threads > 0 ? QByteArray::number(threads) : QByteArray("?")) + " cpu=" + (cpu >= 0 ? QByteArray::number(cpu, 'f', 2) + "s" : QByteArray("?")) + out;
}

#ifdef Q_OS_WIN
// TerminateProcess, looked up by name (no system header here, see above). It is looked up when the program starts and never later: QLibrary, used once the program's tests have ended, waits for ever
// (tried on Windows, Dec 22 2026: the guard's thread never got past the lookup).
using TerminateFunction = int(__stdcall *)(void *, quint32);
inline TerminateFunction terminateFunction()
{
    static const TerminateFunction f = reinterpret_cast<TerminateFunction>(QLibrary(QStringLiteral("kernel32")).resolve("TerminateProcess"));
    return f;
}
inline const TerminateFunction terminateLookedUpAtStart = terminateFunction();
#endif

[[noreturn]] inline void endNow(int code)
{
    std::fflush(nullptr);
#ifdef Q_OS_WIN
    // (-1 is the pseudo handle of this process; an exit would first stop the other threads and unload the libraries, which can wait for ever)
    if (const TerminateFunction terminate = terminateFunction()) terminate(reinterpret_cast<void *>(quintptr(-1)), quint32(code));
#endif
    std::_Exit(code);
}

class Watchdog : public QThread
{
public:
    Watchdog(const QByteArray &name, int waitMs, int code) : m_name(name), m_waitMs(waitMs), m_code(code) {}
    void run() override
    {
        QThread::msleep(ulong(m_waitMs));
        std::fprintf(stderr, "STUCK AT END: %s: its tests have finished and it is still running after %d ms; it is ended now (%s)\n", m_name.constData(), m_waitMs, evidence().constData());
        endNow(m_code);
    }

private:
    QByteArray m_name;
    int m_waitMs;
    int m_code;
};

// The tests have finished and their results are written: `code` is the program's own exit code, or -1 when it is not known here (a program that starts with QTEST_MAIN). Safe to call
// twice (the first call counts). Starts the thread that ends the program if it is still there after the wait.
inline void finished(int code)
{
    static QBasicAtomicInt once = Q_BASIC_ATOMIC_INITIALIZER(0);
    if (!once.testAndSetOrdered(0, 1)) return;
    const QByteArray done = doneFile();
    if (!done.isEmpty()) {
        QFile f{QString::fromLocal8Bit(done)};
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QByteArray::number(code < 0 ? 0 : code));
    }
    bool ok = false;
    int waitMs = qgetenv("JP_END_WAIT_MS").toInt(&ok);
    if (!ok || waitMs < 1) waitMs = 30000;
    const QString path = QCoreApplication::instance() ? QCoreApplication::applicationFilePath() : QString();
    QByteArray name = QFileInfo(path).completeBaseName().toLocal8Bit();
    if (name.isEmpty()) name = "a test program";
    // (never deleted and never waited for: it ends the program or is ended with it)
    (new Watchdog(name, waitMs, code > 0 ? code : 97))->start();
}

// Arms the guard for a program that starts with QTEST_MAIN: Qt runs its post routines when the application object is destroyed, which is the end of the tests there.
struct OnApplicationEnd {
    OnApplicationEnd()
    {
        doneFile();   // (read before any test can start a child run)
        qAddPostRoutine([] { finished(-1); });
    }
};
inline const OnApplicationEnd armOnApplicationEnd;

} // namespace endguard
} // namespace jptest
