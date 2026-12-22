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
#ifdef Q_OS_WIN
    // (the system's functions are looked up by name, with no system header: a header that every test program includes must not bring in the platform's own, whose words (MoveWindow, near, ERROR) a test may use as names)
    struct ThreadEntry {   // THREADENTRY32
        quint32 size, usage, threadId, ownerProcessId;
        qint32 basePri, deltaPri;
        quint32 flags;
    };
    QLibrary kernel(QStringLiteral("kernel32"));
    using Snapshot = void *(__stdcall *)(quint32, quint32);
    using Next = int(__stdcall *)(void *, ThreadEntry *);
    using Close = int(__stdcall *)(void *);
    using ProcessId = quint32(__stdcall *)();
    const auto snapshot = reinterpret_cast<Snapshot>(kernel.resolve("CreateToolhelp32Snapshot"));
    const auto first = reinterpret_cast<Next>(kernel.resolve("Thread32First"));
    const auto next = reinterpret_cast<Next>(kernel.resolve("Thread32Next"));
    const auto close = reinterpret_cast<Close>(kernel.resolve("CloseHandle"));
    const auto self = reinterpret_cast<ProcessId>(kernel.resolve("GetCurrentProcessId"));
    if (snapshot && first && next && close && self) {
        void *const snap = snapshot(0x4 /* TH32CS_SNAPTHREAD */, 0);
        if (snap != reinterpret_cast<void *>(quintptr(-1))) {
            ThreadEntry e{};
            e.size = sizeof e;
            for (int ok = first(snap, &e); ok; ok = next(snap, &e))
                if (e.ownerProcessId == self()) ++threads;
            close(snap);
        }
    }
#endif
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
    const std::clock_t used = std::clock();   // (the processor time of this process, the same call everywhere)
    const double cpu = used == std::clock_t(-1) ? -1 : double(used) / double(CLOCKS_PER_SEC);
    return "threads=" + (threads > 0 ? QByteArray::number(threads) : QByteArray("?")) + " cpu=" + (cpu >= 0 ? QByteArray::number(cpu, 'f', 2) + "s" : QByteArray("?")) + out;
}

[[noreturn]] inline void endNow(int code)
{
    std::fflush(nullptr);
#ifdef Q_OS_WIN
    QLibrary kernel(QStringLiteral("kernel32"));
    using Terminate = int(__stdcall *)(void *, quint32);
    if (const auto terminate = reinterpret_cast<Terminate>(kernel.resolve("TerminateProcess"))) terminate(reinterpret_cast<void *>(quintptr(-1)) /* the pseudo handle of this process */, quint32(code));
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
