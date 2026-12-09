#pragma once
// For the tests that start a copy of the test program (or a tool) and wait for it: when the child does not run or does not end, the test says why, in one line, from what the child
// left: whether it started (and if not, the system's reason and the path), how it ended (its exit code in decimal and in hex: 0xC0000135 is a missing DLL on Windows), and the last
// of what it printed. Dec 9 2026: on the Windows CI machine "child: timed out" came back after a millisecond, not after the 300 s it names, because the program's own file had been
// moved away while it ran; the message gave no hint of that.

#include <QByteArray>
#include <QFileInfo>
#include <QProcess>
#include <QString>
#include <QStringList>

namespace childreport {

// How the process is, how it ended, and the end of what it printed (both channels).
inline QString describe(QProcess &p)
{
    static const char *const states[] = {"not running", "starting", "running"};
    QString s = QStringLiteral("state %1").arg(QLatin1String(states[int(p.state())]));
    if (p.error() == QProcess::FailedToStart || p.error() == QProcess::Crashed) s += QStringLiteral(", %1").arg(p.errorString());
    if (p.state() == QProcess::NotRunning && p.exitStatus() == QProcess::CrashExit) s += QStringLiteral(", crashed");
    if (p.state() == QProcess::NotRunning && p.error() != QProcess::FailedToStart)
        s += QStringLiteral(", exit code %1 (0x%2)").arg(p.exitCode()).arg(QString::number(static_cast<quint32>(p.exitCode()), 16).toUpper());
    const QByteArray said = (p.readAllStandardOutput() + (p.processChannelMode() == QProcess::MergedChannels ? QByteArray() : p.readAllStandardError())).trimmed();
    s += said.isEmpty() ? QStringLiteral(", it printed nothing") : QStringLiteral(", it printed: %1").arg(QString::fromUtf8(said.right(600)));
    return s;
}

// Starts the program and waits for it to end. Returns "" when it ended with exit code 0, else one line that says what went wrong ("did not start", "did not end", "ended badly").
// A child that does not end is stopped. The wait for the start is the system's: a program that cannot start says so at once (the wait for its end is then not a minute, nor the 300 s).
inline QString runToEnd(QProcess &p, const QString &program, const QStringList &args, int endTimeoutMs)
{
    p.start(program, args);
    if (!p.waitForStarted(60000)) {
        const QString why = p.errorString();
        return QStringLiteral("did not start (%1; %2 %3)").arg(why, program, QFileInfo::exists(program) ? QStringLiteral("is there") : QStringLiteral("is not there"));
    }
    if (!p.waitForFinished(endTimeoutMs)) {
        p.kill();
        p.waitForFinished(10000);
        return QStringLiteral("did not end in %1 s (%2)").arg(endTimeoutMs / 1000).arg(describe(p));
    }
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) return QStringLiteral("ended badly (%1)").arg(describe(p));
    return QString();
}

} // namespace childreport
