// The launchers (packaging/launcher/): the decision on the processor's features, that the launcher is compiled for the baseline processor (so that it runs on the processors it turns
// away), the sentence and the window tools, and that a release launcher has no way to be forced into the unsupported path.
#include "../isolatesettings.h"
#include "cpucheck.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest>

namespace {

constexpr int kWaitMs = 20000;   // one launcher run, at the most (it ends in milliseconds; this is the bound when something is stuck)

QString testFolder() { return QCoreApplication::applicationDirPath() + QStringLiteral("/launchertest"); }

// (the release launchers are in their own folder: cmake/launcher.cmake says why)
QString launchersFolder() { return QCoreApplication::applicationDirPath() + QStringLiteral("/launchers"); }

QString programIn(const QString &dir, const QString &name)
{
    for (const QString &c : {dir + QLatin1Char('/') + name, dir + QLatin1Char('/') + name + QStringLiteral(".exe")})
        if (QFileInfo(c).isFile()) return c;
    return QString();
}

struct Run {
    bool finished = false;
    int code = -1;
    QByteArray out, err;
};

// Runs a program with exactly the environment given (no inherited display or path: a test must not open a window on the machine it runs on).
Run runWith(const QString &program, const QStringList &args, const QProcessEnvironment &env)
{
    Run r;
    QProcess p;
    p.setProcessEnvironment(env);
    p.start(program, args);
    r.finished = p.waitForFinished(kWaitMs);
    if (!r.finished) p.kill(), p.waitForFinished(kWaitMs);
    r.code = p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -2;
    r.out = p.readAllStandardOutput();
    r.err = p.readAllStandardError();
    return r;
}

QProcessEnvironment bareEnv(const QString &path = QStringLiteral("/usr/bin:/bin"))
{
    QProcessEnvironment env;
    env.insert(QStringLiteral("PATH"), path);
    env.insert(QStringLiteral("JP_NO_TELEMETRY"), QStringLiteral("1"));
    return env;
}

// The mnemonics of instructions a processor without SSE4.1, SSE4.2, POPCNT, and AVX does not have, as objdump's text shows them.
bool isBeyondBaseline(const QString &m)
{
    static const QRegularExpression sse4(QStringLiteral(
        "^(popcnt|crc32[bwlq]?|ptest|pextr[bdq]|pinsr[bdq]|pmovzx[a-z]+|pmovsx[a-z]+|pmaxsd|pminsd|pmaxu[dw]|pminu[dw]|pmulld|pmuldq|roundp[sd]|rounds[sd]|blendv?p[sd]|pblendvb|pblendw|"
        "dpp[sd]|insertps|extractps|pcmp[ei]str[im]|pcmpgtq|pcmpeqq|packusdw|movntdqa|phminposuw|mpsadbw|v(?!er[rw])[a-z0-9]+)$"));
    return sse4.match(m).hasMatch();
}

// The beyond-baseline instructions in an ELF file (empty when the disassembler is not here: the caller skips).
QStringList beyondBaseline(const QString &file, bool *haveTool)
{
    QProcess p;
    p.start(QStringLiteral("objdump"), {QStringLiteral("-d"), QStringLiteral("--no-show-raw-insn"), file});
    *haveTool = p.waitForStarted(kWaitMs);
    if (!*haveTool) return {};
    p.waitForFinished(kWaitMs * 3);
    static const QSet<QString> prefixes = {QStringLiteral("rep"), QStringLiteral("repz"), QStringLiteral("repnz"), QStringLiteral("lock"), QStringLiteral("bnd"), QStringLiteral("notrack"),
                                           QStringLiteral("data16"), QStringLiteral("cs"), QStringLiteral("ds"), QStringLiteral("es"), QStringLiteral("rex"), QStringLiteral("rex.W")};
    static const QRegularExpression line(QStringLiteral("^\\s*[0-9a-f]+:\\s+(.*)$"));
    QStringList found;
    for (const QString &l : QString::fromLocal8Bit(p.readAllStandardOutput()).split(QLatin1Char('\n'))) {
        const QRegularExpressionMatch m = line.match(l);
        if (!m.hasMatch()) continue;
        QStringList words = m.captured(1).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        while (words.size() > 1 && prefixes.contains(words.first())) words.removeFirst();
        if (!words.isEmpty() && isBeyondBaseline(words.first())) found << l.trimmed();
    }
    return found;
}

QByteArray fileBytes(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

const QByteArray kHookName = "JO_TEST_FORCE_UNSUPPORTED";

}   // namespace

class LauncherTests : public QObject
{
    Q_OBJECT
private slots:
    void decisionOnFeatureBits_data()
    {
        QTest::addColumn<quint32>("have");
        QTest::addColumn<bool>("supported");
        QTest::addColumn<quint32>("missing");
        QTest::addColumn<QString>("names");
        using namespace jolaunch;
        QTest::newRow("all") << quint32(kSse41 | kSse42 | kPopcnt) << true << quint32(0) << QString();
        QTest::newRow("all and more") << quint32(kSse41 | kSse42 | kPopcnt | 0x40u) << true << quint32(0) << QString();
        QTest::newRow("no SSE4.1") << quint32(kSse42 | kPopcnt) << false << quint32(kSse41) << QStringLiteral("sse4.1");
        QTest::newRow("no SSE4.2") << quint32(kSse41 | kPopcnt) << false << quint32(kSse42) << QStringLiteral("sse4.2");
        QTest::newRow("no POPCNT") << quint32(kSse41 | kSse42) << false << quint32(kPopcnt) << QStringLiteral("popcnt");
        QTest::newRow("none (the 2008 report)") << quint32(0) << false << quint32(kSse41 | kSse42 | kPopcnt) << QStringLiteral("sse4.1 sse4.2 popcnt");
        QTest::newRow("only POPCNT") << quint32(kPopcnt) << false << quint32(kSse41 | kSse42) << QStringLiteral("sse4.1 sse4.2");
    }
    void decisionOnFeatureBits()
    {
        QFETCH(quint32, have);
        QFETCH(bool, supported);
        QFETCH(quint32, missing);
        QFETCH(QString, names);
        QCOMPARE(jolaunch::supported(have), supported);
        QCOMPARE(quint32(jolaunch::missing(have)), missing);
        char buf[32];
        jolaunch::missingNames(have, buf, sizeof buf);
        QCOMPARE(QString::fromLatin1(buf), names);
        // (a buffer too small for the names cuts them, and still ends with a zero)
        char tiny[4];
        jolaunch::missingNames(0, tiny, sizeof tiny);
        QCOMPARE(int(strlen(tiny)), 3);
    }

    // The machine the tests run on can run the apps (or the suite would not be here).
    void thisMachineIsSupported() { QVERIFY(jolaunch::supported(jolaunch::detect())); }

    void theSentence()
    {
        QCOMPARE(QString::fromLatin1(jolaunch::kMessage),
                 QStringLiteral("JeffOffice can't run on this computer. Its processor is missing features that JeffOffice needs (SSE4.2). Processors made since about 2010 have them."));
    }

#if defined(Q_OS_LINUX) && defined(JO_LAUNCHERS_BUILT)
    // The release launchers hold no instruction from SSE4, POPCNT, or AVX (so that they run on the processors they refuse), and the scan can see such instructions (the probe has them).
    void releaseLaunchersAreBaseline()
    {
#if !defined(__x86_64__)
        QSKIP("the baseline flags are for x86-64");
#endif
        const QString dir = launchersFolder();
        const QString probe = programIn(testFolder(), QStringLiteral("jolaunch_probe"));
        QVERIFY2(!probe.isEmpty(), "the probe program was not built");
        bool haveTool = false;
        const QStringList seen = beyondBaseline(probe, &haveTool);
        if (!haveTool) QSKIP("objdump is not installed here");
        QVERIFY2(!seen.isEmpty(), "the scan found nothing in a program built with -msse4.2 -mpopcnt: it cannot prove anything");
        int checked = 0;
        for (const QString &name : {QStringLiteral("jeffpub"), QStringLiteral("jeffdeck"), QStringLiteral("jeffwrite"), QStringLiteral("jeffcrunch")}) {
            const QString file = programIn(dir, name);
            if (file.isEmpty()) continue;   // (JeffWrite and JeffCrunch are optional in a build)
            ++checked;
            const QStringList bad = beyondBaseline(file, &haveTool);
            QVERIFY2(bad.isEmpty(), qPrintable(name + QStringLiteral(" has an instruction a baseline processor lacks: ") + bad.value(0)));
        }
        QVERIFY(checked >= 2);
    }

    // The launcher imports no library of the toolkit's or of ours (they are the ones that cannot load), and no C++ runtime.
    void releaseLaunchersLoadNothingOfOurs()
    {
        const QString file = programIn(launchersFolder(), QStringLiteral("jeffpub"));
        QVERIFY(!file.isEmpty());
        QProcess p;
        p.start(QStringLiteral("readelf"), {QStringLiteral("-d"), file});
        if (!p.waitForStarted(kWaitMs)) QSKIP("readelf is not installed here");
        QVERIFY(p.waitForFinished(kWaitMs));
        const QString needed = QString::fromLocal8Bit(p.readAllStandardOutput());
        QVERIFY(needed.contains(QStringLiteral("libc.so")));
        for (const QString &bad : {QStringLiteral("Qt6"), QStringLiteral("jeffoffice"), QStringLiteral("libstdc++"), QStringLiteral("libm.so")})
            QVERIFY2(!needed.contains(bad), qPrintable(bad + QStringLiteral(" is a library of the release launcher")));
    }

    // The way to force the unsupported path is in the test launcher and in no release launcher.
    void onlyTestBuildsHaveTheHook()
    {
        QVERIFY(fileBytes(programIn(testFolder(), QStringLiteral("jolaunch_hooked"))).contains(kHookName));
        int checked = 0;
        for (const QString &name : {QStringLiteral("jeffpub"), QStringLiteral("jeffdeck"), QStringLiteral("jeffwrite"), QStringLiteral("jeffcrunch")}) {
            const QString file = programIn(launchersFolder(), name);
            if (file.isEmpty()) continue;
            ++checked;
            QVERIFY2(!fileBytes(file).contains(kHookName), qPrintable(name + QStringLiteral(" has the test hook")));
        }
        QVERIFY(checked >= 2);
    }

    // ninja names a target by its output file, so a launcher file named like an app's target (jeffpub, jeffdeck, ...) in the build folder takes the target's name:
    // "ninja jeffdeck" then builds the launcher and not the program, and the Package step finds no JeffDeck. The launchers have their own folder.
    void noFileInTheBuildFolderTakesAnAppTargetsName()
    {
        const QString dir = QCoreApplication::applicationDirPath();
        for (const char *name : {"jeffpub", "jeffdeck", "jeffwrite", "jeffcrunch"})
            QVERIFY2(!QFileInfo::exists(dir + QLatin1Char('/') + QLatin1String(name)), name);
        QVERIFY(!programIn(launchersFolder(), QStringLiteral("jeffpub")).isEmpty());
    }

    void supportedProcessorStartsTheRealProgram()
    {
        const QString launcher = programIn(testFolder(), QStringLiteral("jolaunch_hooked"));
        QVERIFY(!launcher.isEmpty());
        const Run r = runWith(launcher, {QStringLiteral("7"), QStringLiteral("two words")}, bareEnv());
        QVERIFY(r.finished);
        QCOMPARE(r.code, 7);   // the real program's own status, and the arguments as given
        QCOMPARE(QString::fromLocal8Bit(r.out).trimmed(), QStringLiteral("REAL RAN [7] [two words]"));
        QVERIFY(r.err.isEmpty());
    }

    void unsupportedProcessorGetsTheSentenceAndNoProgram()
    {
        const QString launcher = programIn(testFolder(), QStringLiteral("jolaunch_hooked"));
        QProcessEnvironment env = bareEnv();
        env.insert(QString::fromLatin1(kHookName), QStringLiteral("1"));
        const Run r = runWith(launcher, {QStringLiteral("7")}, env);   // (no display in this environment: no window)
        QVERIFY(r.finished);
        QCOMPARE(r.code, 1);
        QVERIFY(!r.out.contains("REAL RAN"));
        QVERIFY(QString::fromLocal8Bit(r.err).contains(QString::fromLatin1(jolaunch::kMessage)));
        QVERIFY(r.err.contains("sse4.1 sse4.2 popcnt"));
    }

    // With a display, the first tool that shows it gets the sentence; a tool that cannot open the display (ends at once with a failure) is passed over for the next.
    void windowToolsAreTriedInOrder()
    {
        QTemporaryDir tools;
        QVERIFY(tools.isValid());
        const QString zenityLog = tools.path() + QStringLiteral("/zenity.txt"), kdialogLog = tools.path() + QStringLiteral("/kdialog.txt");
        auto script = [&](const QString &name, const QString &log, int status) {
            QFile f(tools.path() + QLatin1Char('/') + name);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > '%1'\nexit %2\n").arg(log).arg(status).toLocal8Bit());
            f.close();
            QVERIFY(f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        };
        script(QStringLiteral("zenity"), zenityLog, 1);   // cannot open the display
        script(QStringLiteral("kdialog"), kdialogLog, 0);
        const QString launcher = programIn(testFolder(), QStringLiteral("jolaunch_hooked"));
        QProcessEnvironment env = bareEnv(tools.path());
        env.insert(QString::fromLatin1(kHookName), QStringLiteral("1"));
        env.insert(QStringLiteral("DISPLAY"), QStringLiteral(":77"));
        const Run r = runWith(launcher, {}, env);
        QVERIFY(r.finished);
        QCOMPARE(r.code, 1);
        QVERIFY2(QFile::exists(zenityLog), "zenity (the first tool) was not tried");
        QVERIFY2(QFile::exists(kdialogLog), "kdialog was not tried after zenity failed");
        QVERIFY(fileBytes(kdialogLog).contains(jolaunch::kMessage));
        QVERIFY(fileBytes(zenityLog).contains(jolaunch::kMessage));
        QVERIFY(QString::fromLocal8Bit(r.err).contains(QString::fromLatin1(jolaunch::kMessage)));   // (the terminal has it as well)
    }

    // A window tool that never ends (a broken display) is given up on after the bound, and the next one is tried; the test build shortens the bound to a second.
    void aToolThatHangsIsGivenUpOn()
    {
        QTemporaryDir tools;
        QVERIFY(tools.isValid());
        auto script = [&](const QString &name, const QString &body) {
            QFile f(tools.path() + QLatin1Char('/') + name);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(("#!/bin/sh\n" + body + "\n").toLocal8Bit());
            f.close();
            QVERIFY(f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        };
        const QString kdialogLog = tools.path() + QStringLiteral("/kdialog.txt");
        script(QStringLiteral("zenity"), QStringLiteral("exec sleep 300"));
        script(QStringLiteral("kdialog"), QStringLiteral("printf '%s\\n' \"$@\" > '%1'").arg(kdialogLog));
        QProcessEnvironment env = bareEnv(tools.path() + QStringLiteral(":/usr/bin:/bin"));
        env.insert(QString::fromLatin1(kHookName), QStringLiteral("1"));
        env.insert(QStringLiteral("JO_TEST_DIALOG_SECONDS"), QStringLiteral("1"));
        env.insert(QStringLiteral("DISPLAY"), QStringLiteral(":77"));
        const Run r = runWith(programIn(testFolder(), QStringLiteral("jolaunch_hooked")), {}, env);
        QVERIFY2(r.finished, "the launcher waited on a window tool that never ends");
        QCOMPARE(r.code, 1);
        QVERIFY(fileBytes(kdialogLog).contains(jolaunch::kMessage));
    }

    // A display and no window tool at all: the sentence is on the terminal and the status is 1.
    void aDisplayWithNoToolsStillSaysIt()
    {
        QTemporaryDir empty;
        QVERIFY(empty.isValid());
        QProcessEnvironment env = bareEnv(empty.path());
        env.insert(QString::fromLatin1(kHookName), QStringLiteral("1"));
        env.insert(QStringLiteral("DISPLAY"), QStringLiteral(":77"));
        env.insert(QStringLiteral("WAYLAND_DISPLAY"), QStringLiteral("wayland-77"));
        const Run r = runWith(programIn(testFolder(), QStringLiteral("jolaunch_hooked")), {}, env);
        QVERIFY(r.finished);
        QCOMPARE(r.code, 1);
        QVERIFY(QString::fromLocal8Bit(r.err).contains(QString::fromLatin1(jolaunch::kMessage)));
    }

    void noDisplayMeansNoWindow()
    {
        QTemporaryDir tools;
        QVERIFY(tools.isValid());
        const QString log = tools.path() + QStringLiteral("/zenity.txt");
        QFile f(tools.path() + QStringLiteral("/zenity"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral("#!/bin/sh\necho ran > '%1'\n").arg(log).toLocal8Bit());
        f.close();
        QVERIFY(f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QProcessEnvironment env = bareEnv(tools.path());
        env.insert(QString::fromLatin1(kHookName), QStringLiteral("1"));
        const Run r = runWith(programIn(testFolder(), QStringLiteral("jolaunch_hooked")), {}, env);
        QVERIFY(r.finished);
        QCOMPARE(r.code, 1);
        QVERIFY(!QFile::exists(log));
    }

    void missingRealProgramIsSaidPlainly()
    {
        QTemporaryDir lone;
        QVERIFY(lone.isValid());
        const QString copy = lone.path() + QStringLiteral("/jolaunch_hooked");
        QVERIFY(QFile::copy(programIn(testFolder(), QStringLiteral("jolaunch_hooked")), copy));
        QVERIFY(QFile::setPermissions(copy, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        const Run r = runWith(copy, {}, bareEnv());
        QVERIFY(r.finished);
        QCOMPARE(r.code, 127);
        QVERIFY(QString::fromLocal8Bit(r.err).contains(QStringLiteral("Reinstall JeffOffice")));
    }
#else
    void linuxLauncherTestsAreLinuxOnly() { QSKIP("the launchers are built on Linux only (not with -DJO_BUILD_LAUNCHERS=OFF)"); }
#endif
};

QTEST_GUILESS_MAIN(LauncherTests)
#include "tst_launcher.moc"
