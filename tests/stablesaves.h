#pragma once
// For the tests that a saved file is the same bytes each time it is saved. Qt picks the seed of its hashes anew for each process, so a save that follows the order of a hash
// (the attributes of a DOM element, a QHash or QSet that is walked) is the same twice in one process and different in the next: it takes separate processes to see it.
//
// The program runs one of its own test functions in a child process, `runs` times; the function sees where to write in childOutput() and saves what it is given there.
//   void saveForTheChecks() { QString out; if (!stable::childOutput(&out)) return; ...write the file named out... }
//   void savesAreTheSameInEachProcess() { stable::expectSameSaves(this, "saveForTheChecks"); }
// (The first function does nothing in the program's own run: it has nowhere to write.)

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMap>
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>
#include <functional>

#include "childreport.h"
#include "io/zip.h"
#include "text/textengine.h"

namespace stable {

// In a child: where to save, and (the first time) the moment its date and time fields show, the one the test gave every child as a local wall-clock time. The processes
// may run on either side of midnight, or in other time zones: each shows the same date and time, and a date drawn into a picture (a thumbnail) is the same too.
inline bool childOutput(QString *path)
{
    *path = qEnvironmentVariable("JP_STABLE_SAVE_OUT");
    if (const QString now = qEnvironmentVariable("JP_STABLE_SAVE_NOW"); !path->isEmpty() && !now.isEmpty())
        jp::setFieldClock(QDateTime::fromString(now, Qt::ISODate));
    return !path->isEmpty();
}

// What may change between two saves: the time of saving, and the ids a format wants new each time (GUIDs).
inline QByteArray withoutTimesAndIds(QByteArray bytes)
{
    static const QRegularExpression guid(QStringLiteral("[{]?[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}[}]?"));
    static const QRegularExpression stamp(QStringLiteral("[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}(?:[.][0-9]+)?(?:Z|[+-][0-9]{2}:[0-9]{2})?"));
    QString text = QString::fromLatin1(bytes);   // (Latin-1 keeps every byte as it is)
    text.replace(guid, QStringLiteral("G"));
    text.replace(stamp, QStringLiteral("T"));
    return text.toLatin1();
}

// The parts of a file that is a ZIP, each without the times and ids, or the whole file as one part.
inline QMap<QString, QByteArray> partsOf(const QByteArray &file)
{
    QMap<QString, QByteArray> parts, out;
    if (jp::readZip(file, parts))
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) out.insert(it.key(), withoutTimesAndIds(it.value()));
    else
        out.insert(QString(), withoutTimesAndIds(file));
    return out;
}

// The name of the first part that is not the same in all of the files, or empty if they are.
inline QString firstDifference(const QList<QByteArray> &files)
{
    const QMap<QString, QByteArray> first = partsOf(files.value(0));
    for (int i = 1; i < files.size(); ++i) {
        const QMap<QString, QByteArray> other = partsOf(files[i]);
        if (other.keys() != first.keys()) return QStringLiteral("(the list of parts)");
        for (auto it = first.cbegin(); it != first.cend(); ++it)
            if (other.value(it.key()) != it.value()) return it.key().isEmpty() ? QStringLiteral("(the file)") : it.key();
    }
    return QString();
}

// Runs the test function `slot` of this program in `runs` processes of their own, each saving to a file, and says which part differs ("" if none; a message starting "child" if one did
// not run, which says why: it did not start, it did not end in the time (`endTimeoutMs`), or it ended with an error, and what it printed: tests/childreport.h). `program` is the
// program to start (this one when empty; the tests of this header name another).
// `more` may add to each run's environment (the run's number from 0, and its environment).
inline QString differenceBetweenProcesses(const QString &slot, int runs = 4, const QString &program = QString(), int endTimeoutMs = 300000,
                                          const std::function<void(int, QProcessEnvironment &)> &more = {})
{
    QTemporaryDir dir;
    if (!dir.isValid()) return QStringLiteral("child: no temporary folder");
    QList<QByteArray> files;
    const QString now = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));   // (no zone: each child reads it as its own local time)
    for (int i = 0; i < runs; ++i) {
        const QString out = dir.filePath(QStringLiteral("run%1/saved").arg(i));   // (the same name in each: a saved file may carry its own)
        QDir().mkpath(QFileInfo(out).path());
        QProcess p;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("JP_STABLE_SAVE_OUT"), out);
        env.insert(QStringLiteral("JP_NO_TELEMETRY"), QStringLiteral("1"));
        env.insert(QStringLiteral("JP_STABLE_SAVE_NOW"), now);
        if (!env.contains(QStringLiteral("QT_QPA_PLATFORM"))) env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        if (more) more(i, env);
        p.setProcessEnvironment(env);
        p.setProcessChannelMode(QProcess::MergedChannels);
        const QString why = childreport::runToEnd(p, program.isEmpty() ? QCoreApplication::applicationFilePath() : program, {slot}, endTimeoutMs);
        if (!why.isEmpty()) return QStringLiteral("child %1: %2 (the file it was to save %3)").arg(i + 1).arg(why, QFileInfo::exists(out) ? QStringLiteral("is there") : QStringLiteral("is not there"));
        QFile f(out);
        if (!f.open(QIODevice::ReadOnly)) return QStringLiteral("child %1: did not save (%2)").arg(i + 1).arg(childreport::describe(p));
        files << f.readAll();
    }
    return firstDifference(files);
}


// Two saves of the same file, with no edit between them, compared part by part and byte by byte. Only the fields a real save sets anew by design may differ, and they are named here:
// the "modified" time of the properties (<dcterms:modified> in a package, <dc:date> in an open document file). Nothing else is masked. Returns one line "part at byte: [here] against [there]" for each part that differs, or "" if none.
inline QByteArray withoutModifiedTime(QByteArray bytes)
{
    static const QRegularExpression field(QStringLiteral("(<(?:dcterms:modified|dc:date)\\b[^>]*>)[^<]*(</)"));
    QString text = QString::fromLatin1(bytes);
    text.replace(field, QStringLiteral("\\1T\\2"));
    return text.toLatin1();
}

inline QString differenceBetweenFiles(const QByteArray &a, const QByteArray &b)
{
    QMap<QString, QByteArray> pa, pb;
    if (!jp::readZip(a, pa) || !jp::readZip(b, pb)) return a == b ? QString() : QStringLiteral("(the file, not a package)");
    if (pa.keys() != pb.keys()) return QStringLiteral("(the list of parts: %1 against %2)").arg(pa.keys().join(QLatin1Char(' ')), pb.keys().join(QLatin1Char(' ')));
    QStringList all;
    for (auto it = pa.cbegin(); it != pa.cend(); ++it) {
        const QByteArray x = withoutModifiedTime(it.value()), y = withoutModifiedTime(pb.value(it.key()));
        if (x == y) continue;
        int i = 0;
        while (i < x.size() && i < y.size() && x[i] == y[i]) ++i;
        const int from = qMax(0, i - 60);
        all << QStringLiteral("%1 at %2: [%3] against [%4]").arg(it.key()).arg(i).arg(QString::fromLatin1(x.mid(from, 140)), QString::fromLatin1(y.mid(from, 140)));
    }
    return all.join(QLatin1Char('\n'));
}

} // namespace stable

// In a test function: the saves of `slot` in separate processes are the same bytes.
#define JP_VERIFY_SAME_SAVES(slot)                                                                                                       \
    do {                                                                                                                                 \
        const QString difference_ = stable::differenceBetweenProcesses(QStringLiteral(slot));                                          \
        QVERIFY2(difference_.isEmpty(), qPrintable(QStringLiteral("saved differently in separate processes: ") + difference_));       \
    } while (false)
