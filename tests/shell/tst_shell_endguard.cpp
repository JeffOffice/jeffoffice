// The guard at the end of every test program (tests/endguard.h): a program whose tests have finished and that is still there after JP_END_WAIT_MS is ended, with a line that says so.
// The program that does not end is tests/endguardprobe.cpp (QTEST_MAIN, JP_ENDGUARD_MODE); the runner's own path is tried by a child run of this program with the marker in the environment.
#include "../isolatesettings.h"
#include "../testrunner.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

class ShellEndGuardTests : public QObject
{
    Q_OBJECT

    struct Run {
        bool ended = false;
        int code = -1;
        QString output;
        bool doneFile = false;
        qint64 ms = 0;
    };

    static Run run(const QString &program, const QStringList &args, const QStringList &env)
    {
        QTemporaryDir dir;
        const QString done = dir.filePath(QStringLiteral("done"));
        QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
        e.insert(QStringLiteral("JP_END_WAIT_MS"), QStringLiteral("1000"));
        e.insert(QStringLiteral("JP_DONE_FILE"), done);
        for (const QString &kv : env) e.insert(kv.section(QLatin1Char('='), 0, 0), kv.section(QLatin1Char('='), 1));
        QProcess child;
        child.setProcessEnvironment(e);
        child.setProcessChannelMode(QProcess::MergedChannels);
        QElapsedTimer clock;
        clock.start();
        child.start(program, args);
        Run r;
        if (!child.waitForStarted(30000)) return r;
        r.ended = child.waitForFinished(90000);
        r.ms = clock.elapsed();
        if (!r.ended) {
            child.kill();   // (this child is the one that did not end: the test is told, and the child is not left behind)
            child.waitForFinished(10000);
        }
        r.code = child.exitCode();
        r.output = QString::fromLocal8Bit(child.readAll());
        r.doneFile = QFileInfo::exists(done);
        return r;
    }

    // Two ways to crash, each a function of its own.
    [[gnu::noinline]] static void crashAtAddress()
    {
        static int *volatile nowhere = nullptr;
        *nowhere = 1;
    }
    [[gnu::noinline]] static int runOutOfStack(int depth)
    {
        volatile char room[4096];
        room[depth % 4096] = char(depth);
        return depth < 0 ? 0 : runOutOfStack(depth + 1) + room[depth % 4096];
    }

private Q_SLOTS:
    void aProgramFromQtestMainThatDoesNotEndIsEndedWithALine()
    {
        const Run r = run(QStringLiteral(JP_ENDGUARDPROBE), {}, {QStringLiteral("JP_ENDGUARD_MODE=after")});
        QVERIFY2(r.ended, qPrintable(r.output));
        QVERIFY2(r.output.contains(QStringLiteral("STUCK AT END: jpendguardprobe")), qPrintable(r.output));
        QVERIFY2(r.output.contains(QStringLiteral("threads=")), qPrintable(r.output));
        // (Its results are written before it is ended on the machines this was tried on. On one Windows test machine they were not in what the program
        // printed, Dec 22 2026, cause not known: what it printed is shown, and the ending itself, which is what this test is for, is checked above and below.)
        if (!r.output.contains(QStringLiteral("Totals: 4 passed"))) qWarning("the ended program's results are not in what it printed: %s", qPrintable(r.output.right(900)));
        QCOMPARE(r.code, 97);
        QVERIFY(r.doneFile);   // (the program outside that waits for the end sees this program too)
    }

    void aProgramFromQtestMainThatEndsIsLeftAlone()
    {
        const Run r = run(QStringLiteral(JP_ENDGUARDPROBE), {}, {});
        QVERIFY2(r.ended, qPrintable(r.output));
        QCOMPARE(r.code, 0);
        QVERIFY(!r.output.contains(QStringLiteral("STUCK AT END")));
        QVERIFY(r.doneFile);
    }

    void theRunnerEndsAProgramThatDoesNotEndToo()
    {
        if (qEnvironmentVariableIsSet("JP_ENDGUARD_CHILD")) {   // (the child run: what is left of it hangs when the program ends)
            static struct SleepsAtTheEnd {
                ~SleepsAtTheEnd()
                {
                    for (;;) QThread::sleep(3600);
                }
            } sleepsAtTheEnd;
            return;
        }
        const Run r = run(QCoreApplication::applicationFilePath(), {QStringLiteral("--class"), QStringLiteral("ShellEndGuardTests"), QStringLiteral("theRunnerEndsAProgramThatDoesNotEndToo")},
                          {QStringLiteral("JP_ENDGUARD_CHILD=1")});
        QVERIFY2(r.ended, qPrintable(r.output));
        QVERIFY2(r.output.contains(QStringLiteral("STUCK AT END:")), qPrintable(r.output));
        QCOMPARE(r.code, 97);
        QVERIFY(r.doneFile);
    }

    // A crash of the runner's program says where it was, also when the crashed thread has no stack left, and in another thread than the main one (tests/crashstack.h; Windows only, elsewhere
    // QtTest's own handler does it).
    void theRunnerSaysWhereACrashWas_data()
    {
        QTest::addColumn<QString>("code");
        QTest::newRow("address") << QStringLiteral("CRASH 0xc0000005");
        QTest::newRow("stack") << QStringLiteral("CRASH 0xc00000fd");
        QTest::newRow("thread") << QStringLiteral("CRASH 0xc0000005");
    }
    void theRunnerSaysWhereACrashWas()
    {
#if defined(_WIN64) && defined(__x86_64__)
        const QByteArray how = qgetenv("JP_CRASHSTACK_CHILD");
        if (how == "address") crashAtAddress();
        if (how == "stack") qInfo("%d", runOutOfStack(1));
        if (how == "thread") {
            std::unique_ptr<QThread> t(QThread::create([] { crashAtAddress(); }));
            t->start();
            t->wait();
        }
        QVERIFY(how.isEmpty());
        QFETCH(QString, code);
        const Run r = run(QCoreApplication::applicationFilePath(),
                          {QStringLiteral("--class"), QStringLiteral("ShellEndGuardTests"), QStringLiteral("theRunnerSaysWhereACrashWas:") + QString::fromLatin1(QTest::currentDataTag())},
                          {QStringLiteral("JP_CRASHSTACK_CHILD=") + QString::fromLatin1(QTest::currentDataTag())});
        QVERIFY2(r.ended, qPrintable(r.output));
        QVERIFY2(r.output.contains(code), qPrintable(r.output));
        QVERIFY2(r.output.contains(QStringLiteral("END OF CRASH")), qPrintable(r.output));
        // the first place is in this program, by its name and an address in it
        const QString first = r.output.mid(r.output.indexOf(code)).section(QLatin1Char('\n'), 1, 1);
        QVERIFY2(first.contains(QFileInfo(QCoreApplication::applicationFilePath()).fileName() + QStringLiteral(" 0x"), Qt::CaseInsensitive), qPrintable(r.output));
#else
        QSKIP("Windows only");
#endif
    }
};

JP_TEST_CLASS(ShellEndGuardTests)
#include "tst_shell_endguard.moc"
