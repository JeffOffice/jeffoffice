// The tests that start a copy of the test program say why when it did not run or did not end (tests/childreport.h, tests/stablesaves.h).
#include "../childreport.h"
#include "../stablesaves.h"
#include "../testrunner.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include <cstdio>

namespace {

QProcessEnvironment childEnvironment(bool hang)
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    env.insert(QStringLiteral("JP_NO_TELEMETRY"), QStringLiteral("1"));
    env.remove(QStringLiteral("JP_CHILDREPORT_HANG"));
    if (hang) env.insert(QStringLiteral("JP_CHILDREPORT_HANG"), QStringLiteral("1"));
    return env;
}

class ShellChildReportTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // Not a test of its own: the child of the test below, which says it is there and then waits until its input closes, which nothing does.
    void waitsUntilToldToStop()
    {
        if (qEnvironmentVariableIsEmpty("JP_CHILDREPORT_HANG")) return;
        std::fputs("JPHELPER waiting\n", stdout);
        std::fflush(stdout);
        while (std::fgetc(stdin) != EOF) {}
    }

    void aProgramThatIsNotThereIsNamedWithTheSystemsReason()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString missing = dir.filePath(QStringLiteral("no-such-program"));
        QProcess p;
        const QString why = childreport::runToEnd(p, missing, {}, 5000);
        QVERIFY2(why.startsWith(QLatin1String("did not start")), qPrintable(why));
        QVERIFY2(why.contains(missing) && why.contains(QLatin1String("is not there")), qPrintable(why));
        QVERIFY2(!why.contains(QLatin1String("(;")), qPrintable(why));   // (the system's own reason comes first)
    }

    void aChildThatEndsWithAnErrorShowsItsExitCodeAndWhatItSaid()
    {
        QProcess p;
        p.setProcessEnvironment(childEnvironment(false));
        p.setProcessChannelMode(QProcess::MergedChannels);
        const QString why = childreport::runToEnd(p, QCoreApplication::applicationFilePath(), {QStringLiteral("--class"), QStringLiteral("NoSuchTestClass")}, 120000);
        QVERIFY2(why.startsWith(QLatin1String("ended badly")), qPrintable(why));
        QVERIFY2(why.contains(QLatin1String("exit code 1 (0x1)")), qPrintable(why));
        QVERIFY2(why.contains(QLatin1String("Unknown test class: NoSuchTestClass")), qPrintable(why));
    }

    void aChildThatDoesNotEndIsStoppedAndSaidSo()
    {
        QProcess p;
        p.setProcessEnvironment(childEnvironment(true));
        p.setProcessChannelMode(QProcess::MergedChannels);
        const QString why = childreport::runToEnd(p, QCoreApplication::applicationFilePath(), {QStringLiteral("--class"), QStringLiteral("ShellChildReportTests"), QStringLiteral("waitsUntilToldToStop")}, 3000);
        QVERIFY2(why.startsWith(QLatin1String("did not end in 3 s")), qPrintable(why));
        QCOMPARE(p.state(), QProcess::NotRunning);   // (stopped: nothing is left running)
    }

    void aSaveTestWhoseChildCannotStartSaysWhichChildAndWhy()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString difference = stable::differenceBetweenProcesses(QStringLiteral("anything"), 4, dir.filePath(QStringLiteral("no-such-program")), 5000);
        QVERIFY2(difference.startsWith(QLatin1String("child 1: did not start")), qPrintable(difference));
        QVERIFY2(difference.contains(QLatin1String("the file it was to save is not there")), qPrintable(difference));
    }
};

} // namespace

JP_TEST_CLASS(ShellChildReportTests)

#include "tst_shell_childreport.moc"
