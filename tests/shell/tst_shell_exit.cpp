// Each program, started as a person starts it, closes its window and must be gone soon after, with nothing left running in the background (libs/shell/app/shutdown.h).
#include "app/settings.h"
#include "app/shutdown.h"
#include "app/spelling.h"
#include "../isolatesettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QtTest>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {

// How long a program has to end: a count of waits, each of a quarter of a second at the most (a process that is gone ends a wait at once). A program that is not gone in this many
// is stuck, the failure these tests are for.
constexpr int kRounds = 240;
constexpr int kLaunches = 20;

QString programPath(const QString &name)
{
    const QString dir = QCoreApplication::applicationDirPath();
    for (const QString &c : {dir + QLatin1Char('/') + name, dir + QLatin1Char('/') + name + QStringLiteral(".exe"), dir + QLatin1Char('/') + name + QStringLiteral(".app/Contents/MacOS/") + name})
        if (QFileInfo(c).isFile()) return c;
    return QString();
}

struct Result {
    bool gone = false;
    QProcess::ExitStatus status = QProcess::CrashExit;
    int code = -1;
    QByteArray report;
    QByteArray tail;       // what the program last printed (the end of it)
    QByteArray evidence;   // for a program that was not gone in time: what it was doing, as far as can be had cheaply
};

// What the child of aProgramThatStartedTheWatchAndReturnsFromMainEndsPromptly checks when the application object goes: how many threads the program has (Linux only: elsewhere -1).
int threadsOfThisProgram()
{
#ifdef Q_OS_LINUX
    return QDir(QStringLiteral("/proc/self/task")).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size();
#else
    return -1;
#endif
}
int &threadsBeforeTheWatch() { static int n = 0; return n; }
void writeThreadsLeft()
{
    QFile f(QString::fromLocal8Bit(qgetenv("JP_THREADS_FILE")));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write("before=" + QByteArray::number(threadsBeforeTheWatch()) + " left=" + QByteArray::number(threadsOfThisProgram()) + "\n");
}

constexpr int kTailBytes = 4000;
constexpr int kSampleBytes = 6000;

// The tail of what a program printed, kept to a bounded size.
void keepTail(QByteArray &tail, const QByteArray &more)
{
    tail += more;
    if (tail.size() > kTailBytes) tail = tail.right(kTailBytes);
}

#if defined(Q_OS_MACOS)
// A short look at what a stuck program is doing (the tool that samples a process, for two seconds), or nothing when the tool is missing or slow.
QByteArray sampleOf(qint64 pid)
{
    if (!QFileInfo(QStringLiteral("/usr/bin/sample")).isFile()) return QByteArray("(no sample tool)");
    QProcess tool;
    tool.setProcessChannelMode(QProcess::MergedChannels);
    tool.start(QStringLiteral("/usr/bin/sample"), {QString::number(pid), QStringLiteral("2")});
    if (!tool.waitForStarted(5000)) return QByteArray("(sample did not start)");
    if (!tool.waitForFinished(20000)) {
        tool.kill();
        tool.waitForFinished(5000);
        return QByteArray("(sample did not end in time)");
    }
    const QByteArray out = tool.readAll();
    return out.size() > kSampleBytes ? out.left(kSampleBytes) + "\n(cut)" : out;
}
#endif

// Starts the program on a folder of its own (settings, recovery copies, and data), and asks it to close its window after a few turns of its event loop, when its background services
// have been started.
Result runOnce(const QString &program, const QStringList &arguments, const QString &work, const QByteArray &closeTurns = "3", bool apart = true, int rounds = kRounds)
{
    Result r;
    QDir().mkpath(work + QStringLiteral("/home"));
    QDir().mkpath(work + QStringLiteral("/settings"));
    const QString report = work + QStringLiteral("/report.txt");
    QFile::remove(report);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    env.insert(QStringLiteral("JP_NO_TELEMETRY"), QStringLiteral("1"));
    if (apart) env.insert(QStringLiteral("JP_SETTINGS_FOLDER"), work + QStringLiteral("/settings"));
    if (!apart) {   // (a person's run: this program's own isolation, which its children inherit, is not theirs)
        env.remove(QStringLiteral("JP_TESTING"));
        env.remove(QStringLiteral("JP_SETTINGS_FOLDER"));
    }
    for (const char *name : {"HOME", "USERPROFILE", "APPDATA", "LOCALAPPDATA", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"})
        env.insert(QString::fromLatin1(name), work + QStringLiteral("/home"));
    env.insert(QStringLiteral("JP_SHUTDOWN_REPORT"), report);
    if (!closeTurns.isEmpty()) env.insert(QStringLiteral("JP_CLOSE_AFTER_TURNS"), QString::fromLatin1(closeTurns));
    QProcess child;
    child.setProcessEnvironment(env);
    child.setProcessChannelMode(QProcess::MergedChannels);
    child.start(program, arguments);
    if (!child.waitForStarted(30000)) return r;
    for (int round = 0; round < rounds && !r.gone; ++round) {
        keepTail(r.tail, child.readAll());   // (its pipe never fills; the end of what it says is kept)
        r.gone = child.waitForFinished(250);
    }
    if (!r.gone) {
        keepTail(r.tail, child.readAll());
        QFile now(report);
        const QByteArray doing = now.open(QIODevice::ReadOnly) ? now.readAll().trimmed() : QByteArray();
        r.evidence = "report file: " + (doing.isEmpty() ? QByteArray("(none)") : doing);
#if defined(Q_OS_MACOS)
        r.evidence += "\nsample:\n" + sampleOf(child.processId());
#endif
        r.evidence += "\nlast output:\n" + (r.tail.isEmpty() ? QByteArray("(none)") : r.tail);
        child.kill();
        child.waitForFinished(10000);
    }
    r.status = child.exitStatus();
    r.code = child.exitCode();
    QFile f(report);
    if (f.open(QIODevice::ReadOnly)) r.report = f.readAll().trimmed();
    return r;
}

// How many settings files the run left in its settings folder.
int settingsFilesIn(const QString &work)
{
    int n = 0;
    QDirIterator it(work + QStringLiteral("/settings"), {QStringLiteral("*.conf"), QStringLiteral("*.ini")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        ++n;
    }
    return n;
}

} // namespace

class ExitTests : public QObject {
    Q_OBJECT

    static void rows()
    {
        QTest::addColumn<QString>("app");
        QTest::addColumn<bool>("withFile");
        QTest::addColumn<int>("steps");   // (the least number of background services the program must have ended: the settings, the dictionary's watcher, and for JeffCrunch the loader)
        QTest::newRow("JeffWrite") << "JeffWrite" << true << 2;
        QTest::newRow("JeffCrunch") << "JeffCrunch" << false << 3;
        QTest::newRow("JeffDeck") << "JeffDeck" << false << 2;
        QTest::newRow("JeffPub") << "JeffPub" << false << 2;
    }

    // The program's arguments: JeffWrite is given a small text file to open (the others start on a new document of their own).
    static QStringList argumentsFor(bool withFile, const QString &work)
    {
        if (!withFile) return {};
        const QString path = work + QStringLiteral("/small.txt");
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) f.write("A short documnet with a misspelt word.\nA second line of text.\n");
        return {path};
    }

private Q_SLOTS:
    void theProgramsAreGoneSoonAfterTheirWindowIsClosed_data() { rows(); }
    void theProgramsAreGoneSoonAfterTheirWindowIsClosed()
    {
        QFETCH(QString, app);
        QFETCH(bool, withFile);
        const QString program = programPath(app);
        QVERIFY2(!program.isEmpty(), qPrintable(app + QStringLiteral(" was not built beside the test")));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (int i = 0; i < kLaunches; ++i) {
            const QString work = dir.filePath(QString::number(i));
            QDir().mkpath(work);
            const Result r = runOnce(program, argumentsFor(withFile, work), work);
            QVERIFY2(r.gone, qPrintable(QStringLiteral("%1 was still running after its window closed (launch %2)\n%3").arg(app).arg(i).arg(QString::fromLocal8Bit(r.evidence))));
            QCOMPARE(r.status, QProcess::NormalExit);
            QCOMPARE(r.code, 0);
        }
    }

    void nothingIsRunningInTheBackgroundWhenMainReturns_data() { rows(); }
    void nothingIsRunningInTheBackgroundWhenMainReturns()
    {
        QFETCH(QString, app);
        QFETCH(bool, withFile);
        QFETCH(int, steps);
        const QString program = programPath(app);
        QVERIFY2(!program.isEmpty(), qPrintable(app + QStringLiteral(" was not built beside the test")));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const Result r = runOnce(program, argumentsFor(withFile, dir.path()), dir.path());
        QVERIFY(r.gone);
        QCOMPARE(r.code, 0);
        // The program's own count of the threads it had to let go of, and of the steps that ended something.
        const QList<QByteArray> parts = r.report.split(' ');
        QCOMPARE(parts.value(0), QByteArray("threads=0"));
        QVERIFY2(parts.value(1).startsWith("steps="), r.report.constData());
        QVERIFY2(parts.value(1).mid(6).toInt() >= steps, r.report.constData());
    }
    // Every way out of main() ends the services and writes the settings, not only the one after the event loop: a program that stops early (a job that makes a file and quits, a file that
    // cannot be opened) used to leave without either.
    void everyWayOutOfMainWritesTheSettings_data()
    {
        QTest::addColumn<QString>("app");
        QTest::addColumn<int>("code");
        QTest::newRow("JeffPub exports a PDF") << "JeffPub" << 0;
        QTest::newRow("JeffDeck cannot open its file") << "JeffDeck" << 1;
        // (JeffWrite and JeffCrunch have no way out of main() before the event loop that a run with nobody to answer a box can take: tools/check_static_threads.py checks that their mains have the same guard)
    }
    void everyWayOutOfMainWritesTheSettings()
    {
        QFETCH(QString, app);
        QFETCH(int, code);
        const QString program = programPath(app);
        QVERIFY2(!program.isEmpty(), qPrintable(app + QStringLiteral(" was not built beside the test")));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString out = dir.filePath(QStringLiteral("out.") + (app == QLatin1String("JeffPub") ? QStringLiteral("pdf") : QStringLiteral("png")));
        const QStringList arguments = app == QLatin1String("JeffPub") ? QStringList{QStringLiteral("--export-pdf"), out}
                                                                        : QStringList{QStringLiteral("--screenshot"), out, dir.filePath(QStringLiteral("missing.file"))};
        const Result r = runOnce(program, arguments, dir.path(), QByteArray());
        QVERIFY(r.gone);
        QCOMPARE(r.code, code);
        QVERIFY2(r.report.startsWith("threads=0 steps="), r.report.constData());   // (the shutdown ran on this way out)
        QVERIFY2(settingsFilesIn(dir.path()) > 0, "the settings were not written");
    }

    // The report file and the self-closing window are for a test run only: a person's program never writes to a path from its environment, and never closes itself.
    void aPersonsRunHonorsNeitherTestVariable()
    {
#if !defined(Q_OS_LINUX)
        QSKIP("a run that is not kept apart would use the system's own settings store here");
#endif
        const QString program = programPath(QStringLiteral("JeffPub"));
        QVERIFY(!program.isEmpty());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // (a job that quits by itself: its report is the file)
        Result r = runOnce(program, {QStringLiteral("--export-pdf"), dir.filePath(QStringLiteral("out.pdf"))}, dir.path(), QByteArray(), false);
        QVERIFY(r.gone);
        QCOMPARE(r.code, 0);
        QVERIFY2(!QFileInfo::exists(dir.filePath(QStringLiteral("report.txt"))), "a person's run wrote the report file");
        // (a window that stays: it is still open after a counted number of waits, and is then ended by the test)
        QTemporaryDir other;
        QVERIFY(other.isValid());
        r = runOnce(program, {}, other.path(), "3", false, 40);
        QVERIFY2(!r.gone, "a person's run closed its own window");
    }

    // A program that is not gone in time comes back with what it was doing, for the failure text.
    void aProgramThatIsNotGoneComesBackWithEvidence()
    {
        const QString program = programPath(QStringLiteral("JeffPub"));
        QVERIFY(!program.isEmpty());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const Result r = runOnce(program, {}, dir.path(), QByteArray(), true, 8);   // (no one closes the window)
        QVERIFY(!r.gone);
        QVERIFY2(r.evidence.contains("report file:"), r.evidence.constData());
        QVERIFY2(r.evidence.contains("last output:"), r.evidence.constData());
    }

    // The machinery itself, with a clock the test counts: no test waits.
    void stepsRunInTheOppositeOrderOfTheirAdding()
    {
        QList<int> order;
        qint64 clock = 0;
        std::vector<jp::ShutdownStep> steps;
        for (int i = 1; i <= 3; ++i)
            steps.push_back([&order, i](int) { order.append(i); return 0; });
        QCOMPARE(jp::runShutdownSteps(steps, jp::ShutdownLimits(), [&clock] { return clock; }), 0);
        QCOMPARE(order, (QList<int>{3, 2, 1}));
    }

    void aStepThatOverrunsIsAbandonedAtItsCap()
    {
        qint64 clock = 0;
        std::vector<int> given;
        std::vector<jp::ShutdownStep> steps;
        steps.push_back([](int) { return 0; });
        steps.push_back([&clock](int budget) { clock += budget; return 1; });   // (uses all it is given, and is still running: let go of)
        steps.push_back([](int) { return 0; });
        QCOMPARE(jp::runShutdownSteps(steps, jp::ShutdownLimits(), [&clock] { return clock; }, &given), 1);
        QCOMPARE(given, (std::vector<int>{2000, 2000, 2000}));   // (the step after the overrunning one still gets its own cap)
        QCOMPARE(clock, qint64(2000));
    }

    void aStepThatEndsEarlyLeavesItsTimeToTheOthers()
    {
        qint64 clock = 0;
        std::vector<int> given;
        std::vector<jp::ShutdownStep> steps;
        for (int i = 0; i < 4; ++i)
            steps.push_back([&clock](int) { clock += 100; return 0; });
        QCOMPARE(jp::runShutdownSteps(steps, jp::ShutdownLimits(), [&clock] { return clock; }, &given), 0);
        QCOMPARE(given, (std::vector<int>{2000, 2000, 2000, 2000}));
        QCOMPARE(clock, qint64(400));
    }

    void theWholeIsCappedAndTheLastStepsGetNothing()
    {
        qint64 clock = 0;
        std::vector<int> given;
        std::vector<jp::ShutdownStep> steps;
        for (int i = 0; i < 5; ++i)
            steps.push_back([&clock](int budget) { clock += budget; return 1; });
        QCOMPARE(jp::runShutdownSteps(steps, jp::ShutdownLimits(), [&clock] { return clock; }, &given), 5);
        QCOMPARE(given, (std::vector<int>{2000, 2000, 2000, 0, 0}));   // (6 s for the whole, 2 s at the most for one; a step with 0 left is still asked, and lets go at once)
        QCOMPARE(clock, qint64(6000));
    }

    void aStepAddedTwiceRunsTwiceAndAServiceEndsOnce()
    {
        int plain = 0, last = 0;
        const jp::ShutdownStep step = [&plain](int) { ++plain; return 0; };
        jp::addShutdownStep(step);
        jp::addShutdownStep(step);
        jp::addLastShutdownStep([&last](int) { ++last; return 0; });
        QCOMPARE(jp::shutdownServices(), 0);
        QCOMPARE(plain, 2);   // (adding twice is two steps: an owner adds its step once, when it starts)
        QCOMPARE(last, 1);
        QCOMPARE(jp::shutdownServices(), 0);   // (a second call, as when main is left twice, runs nothing again)
        QCOMPARE(plain, 2);
        QCOMPARE(last, 1);
    }

    void thePoolIsWaitedForBeforeTheLastSteps()
    {
        QSemaphore gate, inside;
        std::atomic<bool> done(false);
        std::atomic<int> activeInLast(-1);
        QThreadPool::globalInstance()->start([&] {
            inside.release();
            gate.acquire();
            volatile int sink = 0;
            for (int i = 0; i < 20000000; ++i) sink = sink + i;   // (counted work, so the job is still running when the step that let it go returns)
            done = true;
        });
        QVERIFY(inside.tryAcquire(1, 30000));
        jp::addShutdownStep([&gate](int) { gate.release(); return 0; });
        jp::addLastShutdownStep([&](int) { activeInLast = QThreadPool::globalInstance()->activeThreadCount() + (done ? 0 : 1000); return 0; });
        QCOMPARE(jp::shutdownServices(), 0);
        QCOMPARE(activeInLast.load(), 0);   // (nothing is on the pool, and its work is done, when the settings are written)
    }
    void aWriteThatDoesNotEndInItsTimeIsLetGoOf()
    {
        auto hold = std::make_shared<QSemaphore>(), started = std::make_shared<QSemaphore>();   // (owned by the thread too: it may outlive this function)
        QVERIFY(jp::runWithinTime([] {}, 30000));
        QVERIFY(!jp::runWithinTime([hold, started] { started->release(); hold->acquire(); }, 0));   // (a budget of nothing: the work is still going when the wait is over)
        QVERIFY(started->tryAcquire(1, 30000));
        hold->release();   // (the thread ends by itself; its object is kept, as the function says)
    }

    // Issue 567: a run that makes a file and ends (JeffPub exporting, JeffDeck refusing a file) makes the dictionary watch but never runs the event loop. The system's file watch is then never
    // asked for anything, so no thread is let go of at its end even when the system never answers; once the event loop runs, the thread starts.
    void aRunThatNeverRunsTheEventLoopNeverStartsTheDictionaryWatch()
    {
        jp::keepSettingsApart();   // (the hook is for a run that keeps its settings apart)
        struct Reset {
            ~Reset() { jp::SpellingWatch::setThreadHookForTest({}); }
        } reset;
        auto entered = std::make_shared<QSemaphore>(), release = std::make_shared<QSemaphore>();
        jp::SpellingWatch::setThreadHookForTest([entered, release] {
            entered->release();
            release->tryAcquire(1, 8000);   // (a system that never answers; ends by itself so that the test cannot hang)
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            jp::Speller s(dir.filePath(QStringLiteral("words.txt")));
            QVERIFY(s.watch());
            QVERIFY(!entered->tryAcquire(1, 300));   // (no event loop has run: nothing has called the system)
            const int watchBefore = jp::shutdownWatchLetGo();
            QCOMPARE(jp::shutdownServices(), 0);      // (so there is no thread to let go of)
            QCOMPARE(jp::shutdownWatchLetGo(), watchBefore);
        }
        {
            jp::Speller s(dir.filePath(QStringLiteral("words2.txt")));
            jp::SpellingWatch *watch = s.watch();
            QElapsedTimer clock;
            clock.start();
            bool reached = false;
            while (!reached && clock.elapsed() < 30000) {
                reached = entered->tryAcquire(1, 10);
                QCoreApplication::processEvents();
            }
            QVERIFY(reached);   // (the event loop ran: the thread started and made the call)
            release->release();
            QCOMPARE(watch->stop(30000), 0);
        }
    }

    // The exit report tells a watch let go of while it is inside the system's file-watch call ("watch=1", "threads=0") from a thread held anywhere else ("threads=1"). Each case is a run of this
    // program of its own (the child: JP_WATCH_CASE names it), so that what it lets go of is not left in this one.
    void theReportTellsAWatchInTheSystemApartFromAThreadHeldElsewhere()
    {
        const QByteArray which = qgetenv("JP_WATCH_CASE");
        if (!which.isEmpty()) {
            jp::keepSettingsApart();   // (the hook and the report are for a run that keeps its settings apart)
            auto entered = std::make_shared<QSemaphore>(), release = std::make_shared<QSemaphore>();
            jp::SpellingWatch::setThreadHookForTest([entered, release] {
                entered->release();
                release->tryAcquire(1, 8000);
            }, which == "inside");
            QTemporaryDir dir;
            jp::Speller s(dir.filePath(QStringLiteral("words.txt")));
            s.watch();
            QElapsedTimer clock;
            clock.start();
            bool reached = false;
            while (!reached && clock.elapsed() < 30000) {
                reached = entered->tryAcquire(1, 10);
                QCoreApplication::processEvents();
            }
            jp::shutdownServices();
            std::fflush(nullptr);
            std::_Exit(reached ? 0 : 3);   // (as a program that let go of a thread leaves)
        }
        for (const char *name : {"inside", "outside"}) {
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            const QString report = dir.filePath(QStringLiteral("report.txt"));
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert(QStringLiteral("JP_WATCH_CASE"), QString::fromLatin1(name));
            env.insert(QStringLiteral("JP_SHUTDOWN_REPORT"), report);
            QProcess child;
            child.setProcessEnvironment(env);
            child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("theReportTellsAWatchInTheSystemApartFromAThreadHeldElsewhere")});
            QVERIFY(child.waitForStarted(30000));
            QVERIFY(child.waitForFinished(120000));
            QCOMPARE(child.exitCode(), 0);
            QFile f(report);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray text = f.readAll().trimmed();
            const QList<QByteArray> parts = text.split(' ');
            QVERIFY2(parts.value(1).startsWith("steps="), text.constData());
            if (QByteArray(name) == "inside") {
                QCOMPARE(parts.value(0), QByteArray("threads=0"));
                QCOMPARE(parts.value(2), QByteArray("watch=1"));
            } else {
                QCOMPARE(parts.value(0), QByteArray("threads=1"));
                QCOMPARE(parts.value(2), QByteArray("watch=0"));
            }
        }
    }

    // Windows ends every other thread first when a program ends and then runs what is left on the main thread; a thread that held a lock then leaves it held for ever. A test program does not run
    // the shutdown steps: the watch is ended when the application object goes, before anything else is. Each case is a run of this program of its own (the child: JP_END_CASE).
    void aProgramThatStartedTheWatchAndReturnsFromMainEndsPromptly()
    {
        if (!qgetenv("JP_END_CASE").isEmpty()) {
            jp::keepSettingsApart();
            qAddPostRoutine(writeThreadsLeft);   // (added first, so it runs after the ones the watch added: what is left when the application object goes)
            threadsBeforeTheWatch() = threadsOfThisProgram();
            auto entered = std::make_shared<QSemaphore>();
            jp::SpellingWatch::setThreadHookForTest([entered] { entered->release(); }, true);
            QTemporaryDir dir;
            jp::Speller *s = new jp::Speller(dir.filePath(QStringLiteral("words.txt")));   // (never destroyed, as the program's own is)
            s->watch();
            QElapsedTimer clock;
            clock.start();
            bool reached = false;
            while (!reached && clock.elapsed() < 30000) {
                reached = entered->tryAcquire(1, 10);
                QCoreApplication::processEvents();
            }
            QVERIFY(reached);   // (the thread runs, and is not stopped by anything here: the shutdown steps are not run)
            jp::SpellingWatch::setThreadHookForTest({});
            return;
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString left = dir.filePath(QStringLiteral("threads.txt"));
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("JP_END_CASE"), QStringLiteral("1"));
        env.insert(QStringLiteral("JP_THREADS_FILE"), left);
        QProcess child;
        child.setProcessEnvironment(env);
        child.setProcessChannelMode(QProcess::MergedChannels);
        child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("aProgramThatStartedTheWatchAndReturnsFromMainEndsPromptly")});
        QVERIFY(child.waitForStarted(30000));
        const bool gone = child.waitForFinished(60000);
        if (!gone) {
            child.kill();
            child.waitForFinished(10000);
        }
        QVERIFY2(gone, "the program was not gone a minute after main returned");
        QCOMPARE(child.exitCode(), 0);
        QFile f(left);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray text = f.readAll().trimmed();
        const int before = text.split(' ').value(0).mid(7).toInt(), now = text.split(' ').value(1).mid(5).toInt();
        QVERIFY2(text.startsWith("before="), text.constData());
        if (now >= 0) QVERIFY2(now <= before, text.constData());   // (where threads can be counted: the watch's is gone when the application object goes)
    }

    void aStepThatLetGoOfAThreadIsRemembered()
    {
        QVERIFY(!jp::shutdownLetGo());
        jp::addShutdownStep([](int) { return 1; });
        QCOMPARE(jp::shutdownServices(), 1);
        QVERIFY(jp::shutdownLetGo());   // (runProgram() then leaves without destroying a static)
    }
};

QTEST_MAIN(ExitTests)
#include "tst_shell_exit.moc"
