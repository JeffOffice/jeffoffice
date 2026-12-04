// What a program with no window needs to drive the sheet editing session (libs/shell/sheetedit): open a workbook from bytes, make edits through the session's public calls, and save to bytes.
// The tests of the session as a library (tst_sheet_session.cpp) and the one that checks JeffCrunch's window does the same (tst_crunch_gaps2.cpp) share it.
#pragma once

#include "grid/valuestore.h"
#include "io/zipindex.h"
#include "sheethelpers.h"
#include "sheet/xlsxsave.h"
#include "sheetedit/editsession.h"
#include "sheetedit/loader.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QUndoStack>

#include <functional>
#include <memory>

namespace sessiontest {

// Thirty numbers (A1:A15 and B1:B15), ten formulas that add them (C1:C10), and ten that double those (D1:D10): fifty cells, twenty formulas.
inline QByteArray smallBook()
{
    QString rows;
    for (int r = 1; r <= 15; ++r) {
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><v>%2</v></c>").arg(r).arg(r * 2);
        if (r <= 10) rows += QStringLiteral("<c r=\"C%1\"><f>A%1+B%1</f><v>%2</v></c><c r=\"D%1\"><f>C%1*2</f><v>%3</v></c>").arg(r).arg(r * 3).arg(r * 6);
        rows += QStringLiteral("</row>");
    }
    return sheettest::buildXlsx({sheettest::worksheet(rows)});
}

// The parts of a package, as their bytes once read out of the archive, by name.
inline QMap<QString, QByteArray> rawEntries(const QByteArray &zip)
{
    QMap<QString, QByteArray> out;
    QVector<jp::ZipEntry> dir;
    if (!jp::readZipDirectory(zip, &dir)) return out;
    for (const jp::ZipEntry &e : dir) {
        QByteArray bytes;
        if (jp::inflateZipEntry(zip, e, &bytes)) out.insert(e.name, bytes);
    }
    return out;
}

struct Host {
    jp::crunch::WorkbookLoader loader;
    jp::grid::ValueStore values;
    std::unique_ptr<jp::crunch::EditSession> session;
    bool finished = false, ok = false, lastSeen = false;
    QString error;   // (what the last open could not do: the step, and the loader's own words)
    bool lastOver = false;       // the last batch said the calculation took the steps it may
    qint64 lastEpoch = 0, batches = 0, lastCircular = 0;   // (lastCircular: and how many formulas it found in circles)
    Host()
    {
        loader.setManualAllowed(false);
        QObject::connect(&loader, &jp::crunch::WorkbookLoader::finished, &loader, [this](bool good, const QString &why) {
            finished = true;
            ok = good;
            if (!good) error = QStringLiteral("the loader refused the file: %1").arg(why.isEmpty() ? QStringLiteral("(no reason given)") : why);
            // (the session is made in the same turn as the news, so that no batch that comes after it can be handled before it is there)
            else session = std::make_unique<jp::crunch::EditSession>(&loader, loader.result(), &values, nullptr);
        });
        QObject::connect(&loader, &jp::crunch::WorkbookLoader::calcBatch, &loader, [this](const std::shared_ptr<jp::crunch::CalcBatch> &b) {
            if (loader.result() && loader.result()->calc) loader.result()->calc->valuesTaken(qint64(b->items.size()));
            if (session) session->dropStale(&b->items);
            if (session) session->noteResults(b->items);
            values.apply(b->items);
            ++batches;
            if (b->last && !b->stopped) {
                lastSeen = true;
                lastEpoch = b->epoch;
                lastOver = b->overBudget;
                lastCircular = b->circular;
            }
        });
    }
    ~Host() { loader.cancelAndWait(); }
    // Waits for `done`, turning the event loop for at most `turns` turns (the loop is what hands the worker's batches over). A turn takes what is there and, when that is not enough, blocks until the next
    // event is delivered: the worker's batch is one, so no turn is a fixed wait, and a system whose empty turn returns at once does not use the count up. The one timer is only a backstop, restarted
    // at each turn and stopped when the wait ends: on Windows a blocked turn was seen to miss the wake of an event posted at the moment the turn began (a precheck waited 25 minutes), and the timer
    // ends such a turn after two seconds; where no wake is missed it never goes off.
    bool wait(const std::function<bool()> &done, int turns = 20000)
    {
        QTimer backstop;
        backstop.setSingleShot(true);
        QObject::connect(&backstop, &QTimer::timeout, &backstop, [] {});
        for (int i = 0; i < turns && !done(); ++i) {
            QCoreApplication::processEvents(QEventLoop::AllEvents);
            if (done()) break;
            backstop.start(2000);
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
        }
        return done();
    }
    // Reads `bytes` (written to a file of `dir`), makes the session, and waits until every formula has its value.
    bool open(const QByteArray &bytes, const QString &dir, const QString &name = QStringLiteral("book.xlsx"))
    {
        const QString path = dir + QLatin1Char('/') + name;
        QFile f(path);
        error.clear();
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size()) {
            error = QStringLiteral("could not write %1: %2").arg(path, f.errorString());
            return false;
        }
        f.close();
        loader.start(path);
        if (!wait([&] { return finished; })) {
            error = QStringLiteral("the loader did not finish in the turns allowed");
            return false;
        }
        if (!ok) return false;
        if (!wait([&] { return lastSeen; })) {
            error = QStringLiteral("the formulas were not all worked out (%1 batches came)").arg(batches);
            return false;
        }
        return true;
    }
    // The same from the bytes themselves (WorkbookLoader::startBytes); with `inThread` the loader is set to the in-thread mode first, and everything is done when this returns (the signals came from inside
    // startBytes, the session was made in `finished`, and no turn of the loop is needed).
    bool openBytes(const QByteArray &bytes, bool inThread = false)
    {
        error.clear();
        if (inThread && !loader.setInThread(true)) {
            error = QStringLiteral("the loader could not be set to the in-thread mode");
            return false;
        }
        QString why;
        if (!loader.startBytes(bytes, &why)) {
            error = QStringLiteral("the loader refused the bytes: %1").arg(why);
            return false;
        }
        if (!wait([&] { return finished; })) {
            error = QStringLiteral("the loader did not finish in the turns allowed");
            return false;
        }
        if (!ok) return false;
        if (!wait([&] { return lastSeen; })) {
            error = QStringLiteral("the formulas were not all worked out (%1 batches came)").arg(batches);
            return false;
        }
        return true;
    }
    // Every change made is worked out and told.
    bool settled() const { return lastSeen && lastEpoch >= loader.changesMade(); }
    bool settle()
    {
        if (wait([&] { return settled(); })) return true;
        error = QStringLiteral("not settled after the turns allowed: first batch %1, last batch seen %2, epoch told %3 of %4 changes made")
                    .arg(batches > 0 ? QStringLiteral("came") : QStringLiteral("never came"), lastSeen ? QStringLiteral("yes") : QStringLiteral("no")).arg(lastEpoch).arg(loader.changesMade());
        return false;
    }
    // The workbook as a save writes it (empty if it cannot be saved).
    QByteArray save()
    {
        jp::crunch::EditSession::Snapshot snap;
        QByteArray bytes;
        QString why;
        if (!session->takeSnapshot(&snap, &why)) return QByteArray();
        if (!jp::office::sheet::saveXlsx(*loader.result()->book, snap.changes, &bytes, &why)) return QByteArray();
        return bytes;
    }
};

} // namespace sessiontest
