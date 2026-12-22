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

#include <cstdio>
#include <cstdlib>

#ifdef Q_OS_WIN
// (the Windows headers define words a test uses as names, such as near and far: they are given back as they were, so that this header changes nothing in the test that includes it)
#pragma push_macro("near")
#pragma push_macro("far")
#pragma push_macro("small")
#pragma push_macro("interface")
#pragma push_macro("IN")
#pragma push_macro("OUT")
#pragma push_macro("OPTIONAL")
#pragma push_macro("ERROR")
#pragma push_macro("DELETE")
#pragma push_macro("MessageBox")
#pragma push_macro("GetObject")
#include <qt_windows.h>
#include <tlhelp32.h>
#pragma pop_macro("near")
#pragma pop_macro("far")
#pragma pop_macro("small")
#pragma pop_macro("interface")
#pragma pop_macro("IN")
#pragma pop_macro("OUT")
#pragma pop_macro("OPTIONAL")
#pragma pop_macro("ERROR")
#pragma pop_macro("DELETE")
#pragma pop_macro("MessageBox")
#pragma pop_macro("GetObject")
#else
#include <sys/resource.h>
#endif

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
    double cpu = -1;
    int threads = 0;
#ifdef Q_OS_WIN
    FILETIME created, exited, kernel, user;
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        auto sec = [](const FILETIME &t) { return double((quint64(t.dwHighDateTime) << 32) | t.dwLowDateTime) / 1e7; };
        cpu = sec(kernel) + sec(user);
    }
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        THREADENTRY32 e;
        e.dwSize = sizeof e;
        for (BOOL ok = Thread32First(snap, &e); ok; ok = Thread32Next(snap, &e))
            if (e.th32OwnerProcessID == GetCurrentProcessId()) ++threads;
        CloseHandle(snap);
    }
#else
    rusage u;
    if (getrusage(RUSAGE_SELF, &u) == 0) cpu = double(u.ru_utime.tv_sec + u.ru_stime.tv_sec) + double(u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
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
#endif
    return "threads=" + (threads > 0 ? QByteArray::number(threads) : QByteArray("?")) + " cpu=" + (cpu >= 0 ? QByteArray::number(cpu, 'f', 2) + "s" : QByteArray("?")) + out;
}

[[noreturn]] inline void endNow(int code)
{
    std::fflush(nullptr);
#ifdef Q_OS_WIN
    TerminateProcess(GetCurrentProcess(), UINT(code));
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
