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

#include <atomic>
#include <functional>
#include <memory>

namespace sessiontest {

// (how many blocked turns ended by the backstop in this program: the session test prints it)
inline std::atomic<int> g_backstopFires{0};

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
    qint64 lastEpoch = 0, batches = 0, lastCircular = 0, deliveries = 0;   // (lastCircular: and how many formulas it found in circles)
    Host()
    {
        loader.setManualAllowed(false);
        QObject::connect(&loader, &jp::crunch::WorkbookLoader::finished, &loader, [this](bool good, const QString &why) {
            ++deliveries;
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
            ++deliveries;
            if (b->last && !b->stopped) {
                lastSeen = true;
                lastEpoch = b->epoch;
                lastOver = b->overBudget;
                lastCircular = b->circular;
            }
        });
    }
    ~Host() { loader.cancelAndWait(); }
    // Waits for `done`, turning the event loop. The worker's batch (calcBatch, the signal the JeffCrunch window takes its values from too) and the end of the read (finished) are the events waited for: a turn
    // takes what is there and, when that is not enough, blocks until the next event is delivered, so no turn is a fixed wait. `deliveries` counts them; the wait ends in failure after `idleTurns` turns in a
    // row in which none came, so it can never hang. The one timer is a backstop for a wake the system's event loop misses (macOS and Windows were seen to leave an event posted while the loop was running
    // unnoticed by the next blocked turn: a precheck on Windows waited 25 minutes; on the Mac 87 turns of a run went to the full backstop); it only shortens such a turn, and changes nothing else.
    bool wait(const std::function<bool()> &done, int idleTurns = 300)
    {
        QTimer backstop;
        backstop.setSingleShot(true);
        QObject::connect(&backstop, &QTimer::timeout, &backstop, [] { ++g_backstopFires; });
        int idle = 0;
        for (;;) {
            QCoreApplication::processEvents(QEventLoop::AllEvents);
            if (done()) return true;
            if (idle >= idleTurns) return false;
            const qint64 seen = deliveries;
            backstop.start(100);
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
            backstop.stop();
            idle = deliveries != seen ? 0 : idle + 1;
        }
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
            error = QStringLiteral("the loader did not finish in the idle turns allowed");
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
            error = QStringLiteral("the loader did not finish in the idle turns allowed");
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
        error = QStringLiteral("not settled after the idle turns allowed: first batch %1, last batch seen %2, epoch told %3 of %4 changes made")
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
