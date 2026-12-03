// The sheet editing session as a library (libs/shell/sheetedit): a program with no window builds one from workbook bytes, edits through its public calls, and saves to bytes.
// Every workbook is built in memory.
#include "sessionhost.h"
#include "sheethelpers.h"

#include <QtTest>

#include "sheet/externalbooks.h"
#include "calc/functions.h"

#include <map>

using namespace sessiontest;
using jp::crunch::EditSession;
using jp::crunch::WorkbookLoader;

namespace {

// What the cells A1:H25 show, as text.
QStringList shown(Host &h)
{
    QStringList out;
    for (quint32 r = 0; r < 25; ++r)
        for (quint32 c = 0; c < 8; ++c) out << h.session->valueAt(0, r, c).debug();
    return out;
}

// One of five small workbooks of different shapes: numbers in A:B, and formulas of other kinds in C:E that read them (sums, conditions, running totals, text, a lookup).
QByteArray variantBook(int k)
{
    QString rows;
    const int n = 8 + 2 * k;
    for (int r = 1; r <= n; ++r) {
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%2</v></c><c r=\"B%1\"><v>%3</v></c>").arg(r).arg(r * (k + 1)).arg((r * 7 + k) % 11);
        switch (k) {
        case 0: rows += QStringLiteral("<c r=\"C%1\"><f>SUM(A1:B%1)</f><v>0</v></c>").arg(r); break;
        case 1: rows += QStringLiteral("<c r=\"C%1\"><f>IF(A%1&gt;B%1,A%1,B%1)</f><v>0</v></c><c r=\"D%1\"><f>C%1*2</f><v>0</v></c>").arg(r); break;
        case 2: rows += QStringLiteral("<c r=\"C%1\"><f>A%1+B%1</f><v>0</v></c><c r=\"D%1\"><f>SUM(C$1:C%1)</f><v>0</v></c>").arg(r); break;
        case 3: rows += QStringLiteral("<c r=\"C%1\" t=\"str\"><f>\"n\"&amp;A%1</f><v></v></c><c r=\"D%1\"><f>LEN(C%1)+B%1</f><v>0</v></c>").arg(r); break;
        default: rows += QStringLiteral("<c r=\"C%1\"><f>VLOOKUP(B%1,A1:B%2,2,FALSE)</f><v>0</v></c><c r=\"E%1\"><f>MAX(A1:A%1)-MIN(B1:B%1)</f><v>0</v></c>").arg(r).arg(n); break;
        }
        rows += QStringLiteral("</row>");
    }
    return sheettest::buildXlsx({sheettest::worksheet(rows)});
}

// One edit of a sequence that is the same for a seed: typing numbers, formulas, and text, a fill, a sort, rows and columns put in and taken out, a paste, and Undo and Redo.
// Returns whether the session took it. The cells it names are in A1:F20.
bool mixedEdit(Host &h, quint32 *state, int i)
{
    auto next = [&](quint32 n) {
        *state = *state * 1664525u + 1013904223u;
        return (*state >> 8) % n;
    };
    const quint32 r = next(14), c = next(4);
    jp::office::sheet::CellRange block;
    block.valid = true;
    block.row1 = r;
    block.col1 = c;
    block.row2 = r + 1 + next(5);
    block.col2 = c + next(2);
    switch (next(13)) {
    case 0: case 1: return h.session->type(0, r, c, QString::number(int(next(1000)))).ok;
    case 2: return h.session->type(0, r, c, QStringLiteral("=SUM(A1:B%1)+%2").arg(1 + next(10)).arg(i)).ok;
    case 3: return h.session->type(0, r, c, QStringLiteral("word %1").arg(i)).ok;
    case 4: return h.session->fill(0, block, EditSession::FillDirection::Down, 1 + next(4)).ok;
    case 5: {
        jp::crunch::SortSpec spec;
        jp::crunch::SortLevel level;
        level.key = int(next(2));
        level.descending = next(2) != 0;
        spec.levels.push_back(level);
        return h.session->sortRange(0, block, spec).ok;
    }
    case 6: return h.session->insertRows(0, r, 1).ok;
    case 7: return h.session->deleteRows(0, r, 1).ok;
    case 8: return h.session->insertColumns(0, c, 1).ok;
    case 9: return h.session->deleteColumns(0, c, 1).ok;
    case 10: {
        QVector<QStringList> table;
        for (quint32 k = 0; k < 3; ++k) table.push_back({QString::number(k + i), QStringLiteral("p%1").arg(k), QStringLiteral("=%1*2").arg(k + 1)});
        jp::office::sheet::CellRange target;
        target.valid = true;
        target.row1 = r;
        target.col1 = c;
        target.row2 = r + 2;
        target.col2 = c + 2;
        return h.session->pasteText(0, target, table, EditSession::PasteOptions()).ok;
    }
    case 11:
        if (h.session->undoStack()->canUndo()) h.session->undoStack()->undo();
        return true;
    default:
        if (h.session->undoStack()->canRedo()) h.session->undoStack()->redo();
        return true;
    }
}

// The saved parts of a workbook, without the document properties (the time of the save is in them).
QMap<QString, QByteArray> savedParts(Host &h)
{
    QMap<QString, QByteArray> parts = rawEntries(h.save());
    for (auto it = parts.begin(); it != parts.end();) it = it.key().startsWith(QLatin1String("docProps/")) ? parts.erase(it) : std::next(it);
    return parts;
}

// A workbook of `rows` rows of `cols` cells each, every one a number or (with `formulas`) a formula that adds 1.
QByteArray bigBook(int rows, int cols, bool formulas)
{
    QByteArray body;
    body.reserve(rows * cols * 30);
    for (int r = 1; r <= rows; ++r) {
        body += "<row r=\"" + QByteArray::number(r) + "\">";
        for (int c = 0; c < cols; ++c) {
            const QByteArray ref = QByteArray(1, char('A' + c % 26)) + (c >= 26 ? QByteArray(1, char('A' + c / 26 - 1)) : QByteArray()) + QByteArray::number(r);
            body += formulas ? "<c r=\"" + ref + "\"><f>1+" + QByteArray::number(c) + "</f></c>" : "<c r=\"" + ref + "\"><v>1</v></c>";
        }
        body += "</row>";
    }
    return sheettest::buildXlsx({sheettest::worksheet(QString::fromLatin1(body))});
}

// The same package with every part deflated (a sheet of many megabytes is stored by buildXlsx): a hostile package is small as it lies.
QByteArray deflated(const QByteArray &xlsx)
{
    QMap<QString, QByteArray> parts;
    if (!jp::readZip(xlsx, parts)) return QByteArray();
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

// A ring of `n` formulas that each add 1 to the one before and the first to the last, in a workbook that goes round circles up to the most times a file may ask.
QByteArray ringBook(int n, bool iterate)
{
    QString rows;
    for (int r = 1; r <= n; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><f>A%2+1</f><v>0</v></c></row>").arg(r).arg(r == 1 ? n : r - 1);
    return sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), iterate ? QStringLiteral("iterate=\"1\" iterateCount=\"32767\" iterateDelta=\"0\"") : QString());
}

} // namespace

class SheetSessionTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // A program with no window builds a session from workbook bytes, makes three edits and an Undo through its public calls, saves to bytes, and reads them again: the cells hold what the
    // edits left (the last one undone), and the formula that depends on an edit has its new result.
    void aProgramWithNoWindowCanOpenEditSaveAndReopen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Host first;
        QVERIFY(first.open(smallBook(), dir.path()));
        QVERIFY(first.session->canEdit());
        QVERIFY(first.session->type(0, 0, 0, QStringLiteral("100")).ok);   // A1
        QVERIFY(first.session->type(0, 20, 0, QStringLiteral("=A1+1")).ok);   // A21
        QVERIFY(first.session->type(0, 0, 1, QStringLiteral("5")).ok);   // B1
        first.session->undoStack()->undo();   // B1 is as it was
        QVERIFY2(first.settle(), qPrintable(first.error));
        QCOMPARE(first.session->valueAt(0, 20, 0).number(), 101.0);
        QCOMPARE(first.session->valueAt(0, 0, 1).number(), 2.0);
        QCOMPARE(first.session->valueAt(0, 0, 2).number(), 102.0);   // C1 = A1 + B1
        QCOMPARE(first.session->valueAt(0, 0, 3).number(), 204.0);   // D1 = C1 * 2
        QCOMPARE(first.session->undoStack()->count(), 3);
        const QByteArray saved = first.save();
        QVERIFY(!saved.isEmpty());
        Host second;
        QVERIFY2(second.open(saved, dir.path(), QStringLiteral("again.xlsx")), qPrintable(second.error));
        QCOMPARE(shown(second), shown(first));
        QCOMPARE(second.session->valueAt(0, 20, 0).number(), 101.0);
        QCOMPARE(second.session->valueAt(0, 0, 3).number(), 204.0);
        QVERIFY(!second.session->isModified());
    }

    // The same 200 mixed edits (typing, a fill, a sort, rows and columns put in and taken out, a paste, Undo and Redo) on five small workbooks of different shapes, in the in-thread mode and in the
    // background: after EVERY edit the in-thread session's values are final as the call returns (no turn of the event loop), and are those the background session has once it has settled; and the
    // saved parts at the end are equal. An edit the session refuses is refused by both.
    void inThreadValuesAreFinalAtEveryEditAndAgreeWithTheBackground()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        int tookAll = 0;
        for (int k = 0; k < 5; ++k) {
            Host background, here;
            QVERIFY(background.openBytes(variantBook(k)));
            QVERIFY(here.openBytes(variantBook(k), true));
            QVERIFY(here.settled());
            quint32 stateBackground = 100 + quint32(k), stateHere = 100 + quint32(k);
            for (int i = 0; i < 200; ++i) {
                const bool a = mixedEdit(background, &stateBackground, i);
                const bool b = mixedEdit(here, &stateHere, i);
                QCOMPARE(b, a);
                tookAll += b;
                QVERIFY2(here.settled(), qPrintable(QStringLiteral("book %1 edit %2").arg(k).arg(i)));   // (final at return: nothing waited for)
                QVERIFY(background.settle());
                QVERIFY2(shown(here) == shown(background), qPrintable(QStringLiteral("book %1 edit %2").arg(k).arg(i)));
            }
            QCOMPARE(savedParts(here), savedParts(background));
            QVERIFY(!savedParts(here).isEmpty());
        }
        QVERIFY(tookAll > 700);   // (most of the 1,000 edits are made, so that the comparison is of work done)
    }

    // The in-thread mode has no worker: no thread was made for the loader, none worked a formula out, and no wait of ten milliseconds was reached (the counter of those stays where it was),
    // through opening and 200 edits; the counter is the one that counts when a hold is refused for a moment.
    void inThreadMakesNoThreadAndWaitsForNothing()
    {
        const int workersBefore = WorkbookLoader::workersRunning();
        const qint64 waitsBefore = WorkbookLoader::holdWaitsForTest();
        QByteArray ruled;
        {
            QString rows;
            for (int r = 1; r <= 6; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><f>A%1*2</f><v>0</v></c></row>").arg(r);
            ruled = sheettest::buildXlsx({sheettest::worksheet(rows, QStringLiteral("<dataValidations count=\"1\"><dataValidation type=\"whole\" operator=\"between\" allowBlank=\"1\" showErrorMessage=\"1\" sqref=\"A1\"><formula1>1</formula1><formula2>10</formula2></dataValidation></dataValidations>"))});
        }
        Host h;
        QVERIFY(h.openBytes(ruled, true));
        QVERIFY(h.loader.inThread());
        QVERIFY(!h.loader.isRunning());
        QCOMPARE(h.loader.result()->calcThread.load(), quintptr(0));
        QVERIFY(h.loader.result()->workerEnded.load());
        QVERIFY(WorkbookLoader::workersRunning() <= workersBefore);
        QVERIFY(h.session->type(0, 0, 0, QStringLiteral("5")).ok);   // (a rule is checked with the model held: a hold, and no wait)
        QVERIFY(!h.session->type(0, 0, 0, QStringLiteral("50")).ok);
        QCOMPARE(WorkbookLoader::holdWaitsForTest(), waitsBefore);
        // (the counter does count: while holds are refused, the entry waits for the rule's check, ten milliseconds at a time, and is not taken when the wait is over)
        h.loader.refuseHolds(1000000);
        const EditSession::Outcome notChecked = h.session->type(0, 0, 0, QStringLiteral("6"));
        h.loader.refuseHolds(0);
        QVERIFY(!notChecked.ok);
        QVERIFY(WorkbookLoader::holdWaitsForTest() >= waitsBefore + 90);
        const qint64 afterControl = WorkbookLoader::holdWaitsForTest();
        QVERIFY(afterControl > waitsBefore);
        quint32 state = 3;
        for (int i = 0; i < 200; ++i) mixedEdit(h, &state, i);
        QVERIFY(h.settled());
        QCOMPARE(h.loader.result()->calcThread.load(), quintptr(0));
        QVERIFY(!h.loader.isRunning());
        QVERIFY(WorkbookLoader::workersRunning() <= workersBefore);
        QCOMPARE(WorkbookLoader::holdWaitsForTest(), afterControl);
        // the mode is not switched in the middle of a session
        QVERIFY(!h.loader.setInThread(false));
        QVERIFY(h.loader.inThread());
        // and a loader that was not set has its worker, as it had
        Host background;
        QVERIFY(background.openBytes(smallBook()));
        QVERIFY(!background.loader.inThread());
        QVERIFY(background.loader.result()->calcThread.load() != quintptr(0));
    }

    // startBytes opens what a save wrote: in the in-thread mode and in the background, with the same cells, a session that is not modified, and an edit that is worked out.
    void startBytesOpensWhatTheSaveWrote()
    {
        Host first;
        QVERIFY(first.openBytes(smallBook()));
        QVERIFY(first.session->type(0, 0, 0, QStringLiteral("100")).ok);
        QVERIFY(first.session->type(0, 20, 0, QStringLiteral("=A1+1")).ok);
        QVERIFY(first.settle());
        const QByteArray saved = first.save();
        QVERIFY(!saved.isEmpty());
        for (const bool inThread : {true, false}) {
            Host second;
            QVERIFY(second.openBytes(saved, inThread));
            QCOMPARE(shown(second), shown(first));
            QVERIFY(!second.session->isModified());
            QVERIFY(second.session->type(0, 1, 0, QStringLiteral("7")).ok);
            QVERIFY(second.settle());
            QCOMPARE(second.session->valueAt(0, 1, 2).number(), 11.0);   // C2 = A2 + B2 = 7 + 4
        }
    }

    // What another party hands over is refused in words, by counted work, in the in-thread mode: a package that inflates to more than may, a sheet with more cells than may (the read stops at the number,
    // not at the end of a million), more formulas than may, and bytes over the size. In the background the same bytes are opened as a file is (the small limits are the mode's).
    void startBytesRefusesHostilePackagesInThread()
    {
        {   // a package that inflates past what a page may take (it is small as it lies)
            Host h;
            const QByteArray bomb = deflated(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"), QString(40 << 20, QLatin1Char(' ')))}));
            QVERIFY(bomb.size() < jp::crunch::kInThreadMaxBytes);   // (small as it lies)
            Package whole;
            QVERIFY(whole.readLazy(bomb));   // (the package reader's own bound is wide: it is the mode's that refuses this)
            QVERIFY(!h.openBytes(bomb, true));
            QVERIFY2(h.error.contains(QStringLiteral("memory")), qPrintable(h.error));   // (the package reader's own refusal, from the sizes in its directory)
            QCOMPARE(h.loader.result()->cellsRead.load(), qint64(0));
        }
        {   // 25,000 cells
            Host h;
            QVERIFY(!h.openBytes(bigBook(1000, 25, false), true));
            QVERIFY2(h.error.contains(QStringLiteral("20000")), qPrintable(h.error));
        }
        {   // a million formulas: the read ends a few thousand cells after the number, not at the end
            Host h;
            QVERIFY(!h.openBytes(deflated(bigBook(40000, 25, true)), true));
            QVERIFY2(h.error.contains(QStringLiteral("20000")), qPrintable(h.error));
            QVERIFY(h.loader.result()->cellsRead.load() <= jp::crunch::kInThreadMaxCells);
            QVERIFY(h.loader.result()->cellsRead.load() > 0);
        }
        {   // more formulas than may, in fewer cells than may
            Host h;
            QVERIFY(!h.openBytes(bigBook(300, 20, true), true));   // (6,000 formulas)
            QVERIFY2(h.error.contains(QStringLiteral("5000")), qPrintable(h.error));
            QVERIFY(!h.error.contains(QStringLiteral("cells")));
        }
        {   // bytes over the size (data that does not compress)
            QByteArray noise(6 << 20, 0);
            quint32 state = 1;
            for (int i = 0; i < noise.size(); ++i) {
                state = state * 1664525u + 1013904223u;
                noise[i] = char(state >> 24);
            }
            const QByteArray big = sheettest::withParts(smallBook(), {{QStringLiteral("customXml/noise.bin"), noise, QStringLiteral("application/octet-stream"), -1, QString(), QString(), QString()}});
            QVERIFY(big.size() > jp::crunch::kInThreadMaxBytes);
            Host h;
            QVERIFY(!h.openBytes(big, true));
            QVERIFY(!h.error.isEmpty());
            Host background;
            QVERIFY(background.openBytes(big));   // (the background has the file's limits)
            QVERIFY(background.session->canEdit());
        }
        {   // the same cells in the background, opened as a file is
            Host background;
            QVERIFY(background.openBytes(bigBook(1000, 25, false)));
            QCOMPARE(background.session->valueAt(0, 999, 24).number(), 1.0);
        }
    }

    // A step of many cells that the background puts in a slice at a time (a table made over cells, its columns named and filled) is put in whole by the in-thread mode, whose edits are all final when
    // they return: nothing is left to the session's timer, and the values are told. In the background it goes on after the call.
    void inThreadFillsAreWholeWhenTheyReturn()
    {
        struct Reset {
            Reset() { EditSession::setFillAtOnceForTest(1); }   // (a step of more than one cell goes a slice at a time in the background)
            ~Reset() { EditSession::setFillAtOnceForTest(0); }
        } reset;
        jp::office::sheet::CellRange range;
        range.valid = true;
        range.row1 = 0;
        range.col1 = 0;
        range.row2 = 14;
        range.col2 = 1;
        {
            Host h;
            QVERIFY(h.openBytes(smallBook(), true));
            int made = 0;
            QVERIFY(h.session->makeTable(0, range, true, QString(), &made).ok);
            QVERIFY(!h.session->fillPending());
            QVERIFY(h.settled());
            QCOMPARE(h.session->valueAt(0, 1, 2).number(), h.session->valueAt(0, 1, 0).number() + h.session->valueAt(0, 1, 1).number());   // (C2 = A2 + B2)
        }
        {
            Host h;
            QVERIFY(h.openBytes(smallBook()));
            int made = 0;
            QVERIFY(h.session->makeTable(0, range, true, QString(), &made).ok);
            QVERIFY(h.session->fillPending());   // (the background goes on a slice at a time)
            h.session->finishFills();
            QVERIFY(h.settle());
        }
    }

    // A calculation that does not settle ends the edit bounded, with the house's state, and never a hang: a ring of formulas that a file asks to go round 32,767 times takes the steps it may and the
    // last batch says so (overBudget), in as many slices as the steps need and at most the cap; a ring that is not gone round is told as circular; and with the slices cut to three of fifty steps, the
    // pass ends at the third, says it took the steps it may, and goes on from there at the next change.
    void aCalculationThatDoesNotSettleEndsBounded()
    {
        {
            Host h;
            QVERIFY(h.openBytes(ringBook(200, true), true));
            QVERIFY(h.batches >= 1 && h.batches <= jp::crunch::kInThreadMaxPasses);
            const int slices = h.loader.lastPassSlicesForTest();
            QVERIFY(slices > 1 && slices <= jp::crunch::kInThreadMaxSlices);
            // (the rounds stop where the steps of a pass are used: 200 formulas for 32,767 rounds would be 6.5 million)
            QVERIFY(h.session->valueAt(0, 0, 0).number() < 200.0 * 32767.0 - 1.0);
            QVERIFY(h.session->valueAt(0, 0, 0).number() > 1000.0);
            const qint64 before = h.batches;
            QVERIFY(h.session->type(0, 250, 0, QStringLiteral("4")).ok);   // (an edit is still worked out, and told)
            QVERIFY(h.settled());
            QVERIFY(h.batches > before && h.batches - before <= jp::crunch::kInThreadMaxPasses);
        }
        {
            Host h;
            QVERIFY(h.openBytes(ringBook(4, false), true));
            QVERIFY(h.lastCircular > 0);
            QVERIFY(!h.lastOver);
            QVERIFY(h.settled());
        }
        {
            Host h;
            h.loader.setSlicesForTest(50, 3);
            QVERIFY(h.openBytes(ringBook(200, true), true));
            QCOMPARE(h.loader.lastPassSlicesForTest(), 3);
            QVERIFY(h.lastOver);
            QVERIFY(h.settled());
            QVERIFY(h.session->type(0, 250, 0, QStringLiteral("4")).ok);
            QCOMPARE(h.loader.lastPassSlicesForTest(), 3);
            QVERIFY(h.settled());
        }
    }

    // A link to another workbook is never followed when the switch is on: the file is not asked about or read (not even when the link is live), and the formula has the value the link stores; with it
    // off the file is read, as before. The session's switch is the loader's list of links.
    void neverFollowLinksKeepsTheStoredValues()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.path() + QStringLiteral("/source.xlsx");
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>42</v></c></row>"))}));
        }
        for (const bool never : {false, true}) {
            jp::office::sheet::ExternalBooks books;
            const int n = books.addLink(path, {QStringLiteral("Sheet1")});
            books.setLive(n, true);
            books.setNeverRead(never);
            QCOMPARE(books.neverRead(), never);
            jp::calc::Value v;
            bool fromFile = false;
            const bool found = books.resolve(QStringLiteral("[%1]Sheet1!A1").arg(n), &v, &fromFile);
            if (never) {
                QVERIFY(!fromFile);
                QVERIFY(!found || v.number() != 42.0);
                QCOMPARE(books.fileTouches(), 0);
                QVERIFY(!books.probe(n));
                QVERIFY(!books.prefetch(path));
                QCOMPARE(books.fileTouches(), 0);
            } else {
                QVERIFY(found && fromFile);
                QCOMPARE(v.number(), 42.0);
                QVERIFY(books.fileTouches() > 0);
            }
        }
        Host h;
        QVERIFY(h.openBytes(smallBook(), true));
        QVERIFY(h.loader.result()->externals);
        QVERIFY(!h.session->neverFollowLinks());
        h.session->setNeverFollowLinks(true);
        QVERIFY(h.session->neverFollowLinks());
        QVERIFY(h.loader.result()->externals->neverRead());
        h.session->setNeverFollowLinks(false);
        QVERIFY(!h.loader.result()->externals->neverRead());
    }

    // A formula that names a function that fetches from the web is not taken when the switch is on, and says why; with it off (the default) it is taken as before. The engine has no such function
    // either way: none of the names is in its table.
    void noFetchFunctionsRefusesTheNamesThatFetch()
    {
        for (const QString name : {QStringLiteral("WEBSERVICE"), QStringLiteral("STOCKHISTORY"), QStringLiteral("IMAGE"), QStringLiteral("RTD")}) QVERIFY2(!jp::calc::findFunction(name), qPrintable(name));
        for (const bool inThread : {true, false}) {
            Host h;
            QVERIFY(h.openBytes(smallBook(), inThread));
            QVERIFY(h.session->type(0, 0, 4, QStringLiteral("=webservice(\"http://example.invalid/x\")")).ok);   // (off: taken)
            h.session->undoStack()->undo();
            h.session->setNoFetchFunctions(true);
            QVERIFY(h.session->noFetchFunctions());
            const EditSession::Outcome refused = h.session->type(0, 0, 4, QStringLiteral("=1+_xlfn.STOCKHISTORY(\"A\")"));
            QVERIFY(!refused.ok);
            QVERIFY2(refused.problem.contains(QStringLiteral("STOCKHISTORY")), qPrintable(refused.problem));
            QVERIFY(!h.session->type(0, 0, 4, QStringLiteral("=IMAGE(\"x\")")).ok);
            QVERIFY(h.session->type(0, 0, 4, QStringLiteral("=\"IMAGE(\"&LEN(\"RTD(\")")).ok);   // (in a text it is only a text)
            QVERIFY(h.session->type(0, 0, 5, QStringLiteral("=SUM(A1:B2)")).ok);
            QVERIFY(h.settle());
        }
    }

    // Volatile functions are worked out at every edit, as in JeffCrunch, and the mode changes nothing: a formula that names one (INDIRECT) follows an edit of the cell it reads, and what each mode shows, for it and for the
    // volatile formulas that are not given a value to show (OFFSET, TODAY), is the same, edit by edit.
    void volatileFunctionsBehaveTheSameInBothModes()
    {
        QStringList seen[2];
        for (const bool inThread : {false, true}) {
            Host h;
            QVERIFY(h.openBytes(smallBook(), inThread));
            QVERIFY(h.session->type(0, 0, 5, QStringLiteral("=INDIRECT(\"A1\")*2")).ok);
            QVERIFY(h.session->type(0, 1, 5, QStringLiteral("=OFFSET(A2,0,0)+RAND()*0")).ok);
            QVERIFY(h.session->type(0, 2, 5, QStringLiteral("=TODAY()-TODAY()")).ok);
            QVERIFY(h.settle());
            seen[inThread] << shown(h).join(QLatin1Char('|'));
            QVERIFY(h.session->type(0, 0, 0, QStringLiteral("21")).ok);
            QVERIFY(h.session->type(0, 1, 0, QStringLiteral("30")).ok);
            QVERIFY(h.settle());
            seen[inThread] << shown(h).join(QLatin1Char('|'));
            QCOMPARE(h.session->valueAt(0, 0, 5).number(), 42.0);
        }
        QCOMPARE(seen[1], seen[0]);
    }
};

JP_TEST_CLASS(SheetSessionTests)
#include "tst_sheet_session.moc"
