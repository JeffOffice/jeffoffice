// The sheet editing session as a library (libs/shell/sheetedit): a program with no window builds one from workbook bytes, edits through its public calls, and saves to bytes.
// Every workbook is built in memory.
#include "sessionhost.h"
#include "sheethelpers.h"

#include <QDeadlineTimer>
#include <QThread>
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

// `nums` numbers in A1:A<nums> and `count` formulas in column C that all read column A (and so every edit of A1 makes them all be worked out again).
QByteArray readersBook(int nums, int count, const QString &formula, const QString &calcPr = QString())
{
    QString rows;
    for (int r = 1; r <= std::max(nums, count); ++r) {
        rows += QStringLiteral("<row r=\"%1\">").arg(r);
        if (r <= nums) rows += QStringLiteral("<c r=\"A%1\"><v>%1</v></c>").arg(r);
        if (r <= count) rows += QStringLiteral("<c r=\"C%1\"><f>%2</f><v>0</v></c>").arg(r).arg(formula);
        rows += QStringLiteral("</row>");
    }
    return sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), calcPr);
}

// A workbook with a table over A1:C<n> of which only the header and one row are in the file.
QByteArray tableBook(int n)
{
    const QString ns = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    const QString ref = QStringLiteral("A1:C%1").arg(n);
    const QString tbl = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"%1\" id=\"1\" name=\"T\" displayName=\"T\" ref=\"%2\" totalsRowShown=\"0\"><autoFilter ref=\"%2\"/>"
                                       "<tableColumns count=\"3\"><tableColumn id=\"1\" name=\"Region\"/><tableColumn id=\"2\" name=\"Q1\"/><tableColumn id=\"3\" name=\"Total\"/></tableColumns><tableStyleInfo name=\"TableStyleMedium2\" showRowStripes=\"1\"/></table>")
                            .arg(ns, ref);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Region</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>Q1</t></is></c><c r=\"C1\" t=\"inlineStr\"><is><t>Total</t></is></c></row>"
                                        "<row r=\"2\"><c r=\"A2\"><v>1</v></c><c r=\"B2\"><v>5</v></c><c r=\"C2\"><v>10</v></c></row>");
    return sheettest::withTables(sheettest::buildXlsx({sheettest::worksheet(rows)}), {tbl});
}

// A workbook that holds 20,000 cells less `room`, with what the commands of the cap test work on: three names to flash fill from (A1:A3, and the first answer B1), three numbers to total (D1:D3), a table
// over K1:M3, and empty cells beside them; the rest is numbers further down.
QByteArray bookAtTheCap(qint64 room)
{
    const QString ns = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    const QString tbl = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"%1\" id=\"1\" name=\"T\" displayName=\"T\" ref=\"K1:M3\" totalsRowShown=\"0\"><autoFilter ref=\"K1:M3\"/>"
                                       "<tableColumns count=\"3\"><tableColumn id=\"1\" name=\"Region\"/><tableColumn id=\"2\" name=\"Q1\"/><tableColumn id=\"3\" name=\"Total\"/></tableColumns><tableStyleInfo name=\"TableStyleMedium2\" showRowStripes=\"1\"/></table>")
                            .arg(ns);
    auto text = [](const char *ref, const char *words) { return QStringLiteral("<c r=\"%1\" t=\"inlineStr\"><is><t>%2</t></is></c>").arg(QLatin1String(ref), QLatin1String(words)); };
    auto number = [](const char *ref, int n) { return QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(QLatin1String(ref)).arg(n); };
    QString rows = QStringLiteral("<row r=\"1\">") + text("A1", "Smith, Ann") + text("B1", "Ann Smith") + number("D1", 1) + text("K1", "Region") + text("L1", "Q1") + text("M1", "Total") + QStringLiteral("</row>")
                   + QStringLiteral("<row r=\"2\">") + text("A2", "Jones, Bob") + number("D2", 2) + number("K2", 1) + number("L2", 5) + number("M2", 10) + QStringLiteral("</row>")
                   + QStringLiteral("<row r=\"3\">") + text("A3", "Lee, Cy") + number("D3", 3) + number("K3", 2) + number("L3", 6) + number("M3", 11) + QStringLiteral("</row>");
    qint64 have = rows.count(QStringLiteral("<c "));
    for (int r = 10; have < jp::crunch::kInThreadMaxCells - room; ++r) {
        rows += QStringLiteral("<row r=\"%1\">").arg(r);
        for (int c = 0; c < 25 && have < jp::crunch::kInThreadMaxCells - room; ++c, ++have) rows += QStringLiteral("<c r=\"%1%2\"><v>1</v></c>").arg(QChar(QLatin1Char(char('A' + c)))).arg(r);
        rows += QStringLiteral("</row>");
    }
    return sheettest::withTables(sheettest::buildXlsx({sheettest::worksheet(rows)}), {tbl});
}

// A formula that takes a lot of steps: `terms` of `piece` joined by `joiner`, inside `outer`.
QString heavy(const QString &outer, const QString &piece, const QString &joiner, int terms)
{
    QStringList parts;
    for (int i = 0; i < terms; ++i) parts << piece;
    return QStringLiteral("%1(%2)").arg(outer, parts.join(joiner));
}

// A workbook whose cell A1 reads the first cell of an external link (the file stores 42 for it); the source file the link names is `source`.
QByteArray linkedBook(const QString &source)
{
    QMap<QString, QByteArray> parts;
    if (!jp::readZip(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>[1]Sheet1!A1</f><v>42</v></c></row>"))}), parts)) return QByteArray();
    parts[QStringLiteral("xl/externalLinks/externalLink1.xml")] =
        QByteArrayLiteral("<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><externalBook r:id=\"rId1\">"
                          "<sheetNames><sheetName val=\"Sheet1\"/></sheetNames><sheetDataSet><sheetData sheetId=\"0\"><row r=\"1\"><cell r=\"A1\"><v>42</v></cell></row></sheetData></sheetDataSet></externalBook></externalLink>");
    parts[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")] =
        ("<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLinkPath\" Target=\""
         + source.toHtmlEscaped() + "\" TargetMode=\"External\"/></Relationships>").toUtf8();
    parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", "<Override PartName=\"/xl/externalLinks/externalLink1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml\"/></Types>");
    parts[QStringLiteral("xl/_rels/workbook.xml.rels")].replace("</Relationships>", "<Relationship Id=\"rIdEx\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLink\" Target=\"externalLinks/externalLink1.xml\"/></Relationships>");
    parts[QStringLiteral("xl/workbook.xml")].replace("</sheets>", "</sheets><externalReferences><externalReference r:id=\"rIdEx\"/></externalReferences>");
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

} // namespace

class SheetSessionTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void cleanupTestCase() { fprintf(stderr, "session test backstop turns: %d\n", sessiontest::g_backstopFires.load()); }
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
            QVERIFY2(h.error.contains(QLocale().toString(jp::crunch::kInThreadMaxCells)), qPrintable(h.error));
        }
        {   // a million formulas: the read ends a few thousand cells after the number, not at the end
            Host h;
            QVERIFY(!h.openBytes(deflated(bigBook(40000, 25, true)), true));
            QVERIFY2(h.error.contains(QLocale().toString(jp::crunch::kInThreadMaxCells)), qPrintable(h.error));
            QVERIFY(h.loader.result()->cellsRead.load() <= jp::crunch::kInThreadMaxCells);
            QVERIFY(h.loader.result()->cellsRead.load() > 0);
        }
        {   // more formulas than may, in fewer cells than may
            Host h;
            QVERIFY(!h.openBytes(bigBook(300, 20, true), true));   // (6,000 formulas)
            QVERIFY2(h.error.contains(QLocale().toString(jp::crunch::kInThreadMaxFormulas)), qPrintable(h.error));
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


    // THE BUDGET. A workbook inside the caps whose formulas each take about 6,600 steps (SUM over a whole column): 5,000 of them are worked out whole at the open and after an edit that makes them all be
    // worked out again, and are what the background gets; the session says it is complete. (With the old limit of two million steps 301 of the 5,000 were, and the rest showed the file's numbers as final.)
    // fails when off: yes (kInThreadRecalcSteps put back to 2,000,000)
    void aWorkbookInsideTheCapsIsWorkedOutWhole()
    {
        const QByteArray book = readersBook(100, 5000, QStringLiteral("SUM(A:A)"));
        Host h;
        QVERIFY2(h.openBytes(book, true), qPrintable(h.error));
        QVERIFY(!h.lastOver);
        QVERIFY(h.session->calculationComplete());
        QVERIFY(h.session->calculationNote().isEmpty());
        int right = 0;
        for (quint32 q = 0; q < 5000; ++q) right += h.session->valueAt(0, q, 2).number() == 5050.0;
        QCOMPARE(right, 5000);
        QVERIFY(h.loader.lastPassStepsForTest() > 5000 * 1000);   // (the work was done: not a pass over nothing)
        QVERIFY(h.session->type(0, 0, 0, QStringLiteral("1000")).ok);
        QVERIFY(h.settled());
        right = 0;
        for (quint32 q = 0; q < 5000; ++q) right += h.session->valueAt(0, q, 2).number() == 6049.0;
        QCOMPARE(right, 5000);
        QVERIFY(!h.lastOver);
        // the background's values for the same workbook once it has settled are the same
        Host background;
        QVERIFY(background.openBytes(book));
        QVERIFY(background.session->type(0, 0, 0, QStringLiteral("1000")).ok);
        QVERIFY(background.settle());
        for (quint32 q = 0; q < 5000; q += 499) QCOMPARE(background.session->valueAt(0, q, 2).number(), h.session->valueAt(0, q, 2).number());
    }

    // A formula that would take seconds is stopped inside its own work: it has the error, its pass takes at most the bound of one formula and a little more, and the cell is never the number the file stored.
    // The formulas are forty arrays of a million numbers multiplied, forty million-long texts joined, and forty million square roots added (each takes more than a second with no bound).
    // fails when off: yes (options.workLimit not set: the cells have numbers, after seconds)
    void aFormulaPastItsBoundHasTheErrorAndTheCostIsCounted()
    {
        const QString seq = QStringLiteral("_xlfn.SEQUENCE(1000,1000)");
        QString rows;
        const QStringList formulas = {heavy(QStringLiteral("SUM"), seq, QStringLiteral("*"), 40), heavy(QStringLiteral("LEN"), seq, QStringLiteral("&amp;"), 40), heavy(QStringLiteral("SUM"), QStringLiteral("SQRT(") + seq + QStringLiteral(")"), QStringLiteral("+"), 49)};
        for (int i = 0; i < formulas.size(); ++i) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><f>%2</f><v>7</v></c></row>").arg(i + 1).arg(formulas[i]);
        rows += QStringLiteral("<row r=\"4\"><c r=\"A4\"><v>1</v></c><c r=\"B4\"><f>A4+1</f><v>0</v></c></row>");
        Host h;
        QVERIFY2(h.openBytes(sheettest::buildXlsx({sheettest::worksheet(rows)}), true), qPrintable(h.error));
        for (quint32 r = 0; r < 3; ++r) QVERIFY2(h.session->valueAt(0, r, 0).isError(), qPrintable(h.session->valueAt(0, r, 0).debug()));
        QCOMPARE(h.session->valueAt(0, 3, 1).number(), 2.0);   // (the formula beside them is worked out)
        // (three formulas that each stop at the bound: the pass took three bounds and a little more, not the tens of millions each would)
        QVERIFY2(h.loader.lastPassStepsForTest() <= 3 * (jp::crunch::kInThreadFormulaSteps + 2000000) + 1000, qPrintable(QString::number(h.loader.lastPassStepsForTest())));
        QVERIFY(h.loader.lastPassStepsForTest() <= jp::crunch::kInThreadRecalcSteps + jp::crunch::kInThreadFormulaSteps);
        QVERIFY(h.settled());
        QVERIFY(h.session->type(0, 3, 0, QStringLiteral("5")).ok);   // (an edit is worked out: the cell beside it)
        QCOMPARE(h.session->valueAt(0, 3, 1).number(), 6.0);
    }

    // The steps of one recalculation are bounded: formulas that together need more than the budget are worked out until it is used, and each one after has the error, never the file's number; the
    // batch says overBudget in this pass and in every later one that leaves any, even one that an unrelated edit starts; the session says so in words; and settled() is true (the pass is over).
    // fails when off: yes (the persistence removed from lastOver: the pass after the unrelated edit says false)
    void aRecalculationPastItsBudgetSaysSoOnEveryPass()
    {
        const QString formula = QStringLiteral("SUM(_xlfn.SEQUENCE(400,100))+A1");
        Host probe;
        QVERIFY(probe.openBytes(readersBook(10, 1, formula), true));
        const qint64 one = probe.loader.lastPassStepsForTest();
        QVERIFY2(one > 1000 && one < jp::crunch::kInThreadFormulaSteps, qPrintable(QString::number(one)));
        const int count = int(std::min<qint64>(5000, jp::crunch::kInThreadRecalcSteps / one + 40));
        QVERIFY(qint64(count) * one > jp::crunch::kInThreadRecalcSteps);
        Host h;
        QVERIFY2(h.openBytes(readersBook(10, count, formula), true), qPrintable(h.error));
        auto errors = [&] {
            int n = 0;
            for (int q = 0; q < count; ++q) n += h.session->valueAt(0, quint32(q), 2).isError();
            return n;
        };
        QVERIFY(h.lastOver);
        QVERIFY(!h.session->calculationComplete());
        QVERIFY(!h.session->calculationNote().isEmpty());
        QVERIFY(h.settled());
        const int firstErrors = errors();
        QVERIFY(firstErrors > 0 && firstErrors < count);
        QVERIFY(h.session->valueAt(0, 0, 2).number() > 1000.0);
        QVERIFY(h.loader.lastPassStepsForTest() <= jp::crunch::kInThreadRecalcSteps + jp::crunch::kInThreadFormulaSteps);
        QVERIFY(h.loader.lastPassSlicesForTest() <= jp::crunch::kInThreadMaxSlices);
        // an edit that makes them all be worked out again: over again; and one that makes none: the formulas still have the error, and the pass says so
        QVERIFY(h.session->type(0, 0, 0, QStringLiteral("5")).ok);
        QVERIFY(h.lastOver);
        QVERIFY(errors() > 0);
        const qint64 before = h.batches;
        QVERIFY(h.session->type(0, 0, 25, QStringLiteral("1")).ok);   // (a cell nothing reads)
        QVERIFY(h.batches > before);
        QVERIFY(h.lastOver);
        QVERIFY(!h.session->calculationComplete());
        QVERIFY(h.settled());
    }

    // A workbook that needs more than the whole budget has the error in the formulas that are not worked out and in those that read them, says so after every pass (an edit, F9, Undo, Redo, a format, new
    // rows), and what is saved afterwards is the result the file stored for them, never the error (the cells are written again in place by the format). A sort that MOVES such formulas is not covered: it
    // writes them with the error (see the report). fails when off: no for the save (the writer keeps the file's results of cells that stay), yes for the sentence (the pass that says nothing)
    void aWorkbookPastItsBudgetSavesTheFilesOwnResults()
    {
        QString rows;
        for (int r = 1; r <= 3; ++r)
            rows += r == 3 ? QStringLiteral("<row r=\"3\"><c r=\"A3\"><v>3</v></c></row>") : QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"C%1\"><f>SUM(_xlfn.SEQUENCE(1000,1000))+A%1</f><v>%2</v></c><c r=\"D%1\"><f>C%1+1</f><v>%3</v></c><c r=\"F%1\"><f>A%1*2</f><v>%4</v></c></row>")
                        .arg(r).arg(100 * r + 7).arg(100 * r + 8).arg(2 * r);
        Host h;
        QVERIFY2(h.openBytes(sheettest::buildXlsx({sheettest::worksheet(rows)}), true), qPrintable(h.error));
        auto say = [&](const char *when) {
            QVERIFY2(h.lastOver, when);
            QVERIFY2(!h.session->calculationComplete(), when);
            QVERIFY2(!h.session->calculationNote().isEmpty(), when);
            QVERIFY2(h.settled(), when);
        };
        // (the two rows that have formulas, wherever the sort and the new rows left them: the error in C and D, the right number in F; the third row has only a number)
        auto errorsAt = [&](quint32) {
            int c = 0, d = 0, f = 0;
            for (quint32 r = 0; r < 8; ++r) {
                c += h.session->valueAt(0, r, 2).isError();
                d += h.session->valueAt(0, r, 3).isError();
                f += h.session->valueAt(0, r, 5).isError();
            }
            return c == 2 && d == 2 && f == 0;
        };
        say("open");
        QVERIFY(errorsAt(0));
        QVERIFY(h.session->type(0, 0, 0, QStringLiteral("10")).ok);
        say("edit");
        QVERIFY(errorsAt(0));
        QVERIFY(h.loader.recalculate());
        say("recalculate");
        QVERIFY(errorsAt(0));
        h.session->undoStack()->undo();
        say("undo");
        h.session->undoStack()->redo();
        say("redo");
        QVERIFY(errorsAt(0));
        jp::office::sheet::FormatChange bold;
        bold.bold = true;
        QVERIFY(h.session->formatCells(0, jp::office::sheet::CellRange{0, 2, 1, 3, true}, bold, QStringLiteral("Bold")).ok);   // (this workbook has no list of cell formats: it is given one)
        say("format");
        QVERIFY(errorsAt(0));
        QVERIFY(h.session->insertRows(0, 0, 2).ok);
        say("insert rows");
        QVERIFY(errorsAt(2));
        const QByteArray sheet = savedParts(h).value(QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY(!sheet.isEmpty());
        QVERIFY2(!sheet.contains("t=\"e\""), sheet.left(1500).constData());
        QVERIFY(!sheet.contains("#VALUE!"));
        // (the results the file stored: 107 and 207 for C and 108 and 208 for D, in whatever order)
        QSet<int> stored;
        QRegularExpression cell(QStringLiteral("<c r=\"([CD])(\\d+)\"[^>]*><f>[^<]*</f><v>(\\d+)</v>"));
        auto it = cell.globalMatch(QString::fromUtf8(sheet));
        int count = 0;
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            stored.insert(m.captured(3).toInt());
            ++count;
        }
        QCOMPARE(count, 4);
        QCOMPARE(stored, QSet<int>({107, 207, 108, 208}));
    }

    // The result a saved formula has follows ONE rule (the saver's): the engine's, whenever it worked the cell out since what it reads last changed; the file's own result only for a formula the engine
    // left unworked for want of steps that nothing but its format changed; its reference error when it now reads a deleted cell. A format, a width, or a value somewhere else never changes which applies.
    // Every scenario is run within the budget (the results must be the ones the program saved before the format was kept apart: the engine's) and past it (heavy formulas). Each line is the saved cells.
    // fails when off: yes (the old rule, which wrote the file's result for any formatted formula: A1=10 then a format saves 107 for 1007; run with the saver's refusedAt test removed)
    void theSavedResultOfAFormulaFollowsOneRule()
    {
        struct Case { const char *name; const char *within; const char *over; };
        const Case cases[] = {
            {"fmt", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+A1=10", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"A1=10+fmt", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"fmt+editC1", "C1=105 D1=106 F1=2 C2=207 D2=208 F2=4", "C1=105 D1=106 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+clearC1", "D1=1 F1=2 C2=207 D2=208 F2=4", "D1=1 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+undo", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+undo+redo", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+A1=10+undo+redo", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"fmt+insertRow0", "C2=107 D2=108 F2=2 C3=207 D3=208 F3=4", "C2=107 D2=108 F2=2 C3=207 D3=208 F3=4"},
            {"fmt+deleteRow0", "C1=207 D1=208 F1=4", "C1=207 D1=208 F1=4"},
            {"fmt+insertCol0", "D1=107 E1=108 G1=2 D2=207 E2=208 G2=4", "D1=107 E1=108 G1=2 D2=207 E2=208 G2=4"},
            {"fmt+deleteColA", "B1!ERR=#REF! C1!ERR=#REF! E1!ERR=#REF! B2!ERR=#REF! C2!ERR=#REF! E2!ERR=#REF!", "B1!ERR=#REF! C1=108 E1!ERR=#REF! B2!ERR=#REF! C2=208 E2!ERR=#REF!"},
            {"fmt+sortDesc", "C2=207 D2=208 F2=4 C3=107 D3=108 F3=2", "C2=207 D2=208 F2=4 C3!ERR=#VALUE! D3!ERR=#VALUE! F3=2"},
            {"fmt+fillDownC1", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+moveC1D1", "F1=2 C2=207 D2=208 F2=4 C5=107 D5=108", "F1=2 C2=207 D2=208 F2=4 C5!ERR=#VALUE! D5!ERR=#VALUE!"},
            {"fmt+C1=5(D1 input)", "D1=6 F1=2 C2=207 D2=208 F2=4", "D1=6 F1=2 C2=207 D2=208 F2=4"},
            {"fmtF1+A1=10", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"fmtF1only", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+A1=10+recalc", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"fmt+A1=10+save+A1=11", "C1=1107 D1=1108 F1=22 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=22 C2=207 D2=208 F2=4"},
            {"fmtCol(C:C)+A1=10", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"fmtAll+A1=10", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"fmt+A1=10+save+undo", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"},
            {"fmt+save+A1=10", "C1=1007 D1=1008 F1=20 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=20 C2=207 D2=208 F2=4"},
            {"width+fmt", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"},
            {"Z1+fmt", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4", "C1=107 D1=108 F1=2 C2=207 D2=208 F2=4"}
        };
        const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"),
            QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts><fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills><borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"));
        int index = 0;
        for (const Case &one : cases) {
            for (int heavy = 0; heavy < 2; ++heavy) {
                QString rows;
                for (int r = 1; r <= 3; ++r)
                    rows += r == 3 ? QStringLiteral("<row r=\"3\"><c r=\"A3\"><v>3</v></c></row>")
                                   : QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"C%1\"><f>%5</f><v>%2</v></c><c r=\"D%1\"><f>C%1+1</f><v>%3</v></c><c r=\"F%1\"><f>A%1*2</f><v>%4</v></c></row>")
                                         .arg(r).arg(100 * r + 7).arg(100 * r + 8).arg(2 * r).arg(heavy ? QStringLiteral("SUM(_xlfn.SEQUENCE(1000,1000))+A%1").arg(r) : QStringLiteral("A%1*100+7").arg(r));
                Host h;
                QVERIFY2(h.openBytes(sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), QString(), styles), true), qPrintable(h.error));
                QVERIFY(h.settled());
                jp::office::sheet::FormatChange bold;
                bold.bold = true;
                auto fmt = [&](quint32 c1, quint32 c2, bool whole = false) {
                    jp::office::sheet::CellRange rg{0, c1, whole ? 1048575u : 1u, c2, true};
                    return h.session->formatCells(0, rg, bold, QStringLiteral("Bold")).ok;
                };
                auto typeIn = [&](quint32 row, quint32 col, const char *text) { return h.session->type(0, row, col, QString::fromLatin1(text)).ok; };
                bool ok = true;
                switch (index) {
                case 0: ok = fmt(2, 3); break;
                case 1: ok = fmt(2, 3) && typeIn(0, 0, "10"); break;
                case 2: ok = typeIn(0, 0, "10") && fmt(2, 3); break;
                case 3: ok = fmt(2, 3) && typeIn(0, 2, "=A1*100+5"); break;
                case 4: ok = fmt(2, 3) && h.session->clear(0, 0, 2, 0, 2).ok; break;
                case 5: ok = fmt(2, 3); h.session->undoStack()->undo(); break;
                case 6: ok = fmt(2, 3); h.session->undoStack()->undo(); h.session->undoStack()->redo(); break;
                case 7: ok = fmt(2, 3) && typeIn(0, 0, "10"); h.session->undoStack()->undo(); h.session->undoStack()->redo(); break;
                case 8: ok = fmt(2, 3) && h.session->insertRows(0, 0, 1).ok; break;
                case 9: ok = fmt(2, 3) && h.session->deleteRows(0, 0, 1).ok; break;
                case 10: ok = fmt(2, 3) && h.session->insertColumns(0, 0, 1).ok; break;
                case 11: ok = fmt(2, 3) && h.session->deleteColumns(0, 0, 1).ok; break;
                case 12: {
                    jp::crunch::SortSpec spec;
                    jp::crunch::SortLevel level;
                    level.key = 0;
                    level.descending = true;
                    spec.levels.push_back(level);
                    ok = fmt(2, 3) && h.session->sortRange(0, jp::office::sheet::CellRange{0, 0, 2, 5, true}, spec).ok;
                    break;
                }
                case 13: ok = fmt(2, 3) && h.session->fill(0, jp::office::sheet::CellRange{0, 2, 0, 2, true}, EditSession::FillDirection::Down, 1).ok; break;
                case 14: ok = fmt(2, 3) && h.session->moveCells(0, jp::office::sheet::CellRange{0, 2, 0, 3, true}, 0, 4, 2).ok; break;
                case 15: ok = fmt(2, 3) && typeIn(0, 2, "5"); break;
                case 16: ok = fmt(5, 5) && typeIn(0, 0, "10"); break;
                case 17: ok = fmt(5, 5); break;
                case 18: ok = fmt(2, 3) && typeIn(0, 0, "10") && h.loader.recalculate(); break;
                case 19: ok = fmt(2, 3); h.settled(); h.save(); ok = ok && typeIn(0, 0, "11"); break;
                case 20: ok = fmt(2, 2, true) && typeIn(0, 0, "10"); break;
                case 21: ok = fmt(0, 16383, true) && typeIn(0, 0, "10"); break;
                case 22: ok = fmt(2, 3) && typeIn(0, 0, "10"); h.settled(); h.save(); h.session->undoStack()->undo(); break;
                case 23: ok = fmt(2, 3); h.settled(); h.save(); ok = ok && typeIn(0, 0, "10"); break;
                case 24: {
                    EditSession::SizeChange wide;
                    wide.setSize = true;
                    wide.size = 30;
                    ok = h.session->resizeColumns(0, 2, 3, wide, QStringLiteral("Width")).ok && fmt(2, 3);
                    break;
                }
                case 25: ok = typeIn(0, 25, "1") && fmt(2, 3); break;
                }
                QVERIFY2(ok, one.name);
                h.settled();
                const QByteArray sheet = savedParts(h).value(QStringLiteral("xl/worksheets/sheet1.xml"));
                QStringList cells;
                QRegularExpression re(QStringLiteral("<c r=\"([A-Z]+[0-9]+)\"([^>]*)>(<f[^>]*>[^<]*</f>|<f[^>]*/>)?(?:<v>([^<]*)</v>)?"));
                auto it = re.globalMatch(QString::fromUtf8(sheet));
                while (it.hasNext()) {
                    const auto m = it.next();
                    if (m.captured(3).isEmpty()) continue;
                    cells << m.captured(1) + (m.captured(2).contains(QLatin1String("t=\"e\"")) ? QStringLiteral("!ERR") : QString()) + QLatin1Char('=') + m.captured(4);
                }
                QCOMPARE(cells.join(QLatin1Char(' ')), QString::fromLatin1(heavy ? one.over : one.within));
            }
            ++index;
        }
    }

    // A cell that is cleared is not in the saved file, and what the file is read back as is empty: in both modes. A formula that is in a circle has no value in the session and a stored 0 in the file, which is
    // what the writer of the window does too (both modes make the same bytes), so a cell that reads as 0 after a save and open was a circle, never a cleared cell.
    // fails when off: yes (the cleared cell written with a 0: its cell is in the saved part)
    void aClearedCellIsSavedAsNothingAndACircleAsZero()
    {
        QByteArray circleXml[2];
        for (const bool inThread : {false, true}) {
            Host h;
            QVERIFY2(h.openBytes(smallBook(), inThread), qPrintable(h.error));
            QVERIFY(h.session->clearRanges(0, {jp::office::sheet::CellRange{0, 0, 0, 0, true}, jp::office::sheet::CellRange{0, 2, 0, 2, true}}).ok);   // (A1, a number, and C1, a formula)
            QVERIFY(h.session->type(0, 1, 0, QString()).ok);   // (A2, typed empty)
            QVERIFY(h.settle());
            const QByteArray sheet = savedParts(h).value(QStringLiteral("xl/worksheets/sheet1.xml"));
            QVERIFY(!sheet.contains("r=\"A1\"") && !sheet.contains("r=\"A2\"") && !sheet.contains("r=\"C1\""));
            Host fresh;
            QVERIFY2(fresh.openBytes(h.save(), true), qPrintable(fresh.error));
            QVERIFY(fresh.session->valueAt(0, 0, 0).isEmpty() && fresh.session->valueAt(0, 1, 0).isEmpty() && fresh.session->valueAt(0, 0, 2).isEmpty());
            // the circle
            Host c;
            QVERIFY2(c.openBytes(smallBook(), inThread), qPrintable(c.error));
            QVERIFY(c.session->type(0, 0, 0, QStringLiteral("=SUM(A1:A3)+1")).ok);
            QVERIFY(c.settle());
            QVERIFY(c.session->valueAt(0, 0, 0).isEmpty());
            const QByteArray part = savedParts(c).value(QStringLiteral("xl/worksheets/sheet1.xml"));
            const qsizetype at = part.indexOf("<c r=\"A1\"");
            QVERIFY(at >= 0);
            circleXml[inThread] = part.mid(at, part.indexOf("</c>", at) - at);
            QVERIFY2(circleXml[inThread].contains("<v>0</v>"), circleXml[inThread].constData());
            Host again;
            QVERIFY2(again.openBytes(c.save(), true), qPrintable(again.error));
            QCOMPARE(again.session->valueAt(0, 0, 0).number(), 0.0);
        }
        QCOMPARE(circleXml[1], circleXml[0]);
    }

    // The caps hold for the whole session. A table over a million rows is refused at the open; one over fewer rows than a sheet may hold cells but more than formulas may be typed in is not filled (the
    // formula typed in it is refused, in words, and nothing is changed); a fill, a paste, and a copy of a sheet that would pass the caps are refused the same way; a change inside them is made.
    // fails when off: yes (the check in pushStep and in type removed: 9,999 formulas appear)
    void theCapsHoldForTheWholeSession()
    {
        {
            Host h;
            QVERIFY(!h.openBytes(tableBook(1000000), true));
            QVERIFY2(h.error.contains(QLocale().toString(jp::crunch::kInThreadMaxCells)) && h.error.contains(QStringLiteral("table")), qPrintable(h.error));
        }
        Host h;
        QVERIFY2(h.openBytes(tableBook(10000), true), qPrintable(h.error));
        const qint64 changes = h.loader.changesMade();
        const int steps = h.session->undoStack()->count();
        const qint64 formulas = h.loader.result()->calc->formulaCount();
        const EditSession::Outcome typed = h.session->type(0, 1, 2, QStringLiteral("=B2*2"));
        QVERIFY(!typed.ok);
        QVERIFY2(typed.problem.contains(QLocale().toString(jp::crunch::kInThreadMaxCells)) && typed.problem.contains(QLocale().toString(jp::crunch::kInThreadMaxFormulas)), qPrintable(typed.problem));
        QCOMPARE(h.loader.changesMade(), changes);
        QCOMPARE(h.session->undoStack()->count(), steps);
        QCOMPARE(h.loader.result()->calc->formulaCount(), formulas);
        QVERIFY(h.session->type(0, 1, 2, QStringLiteral("5")).ok);   // (a number is not a formula: the column is not filled)
        // a fill past the formulas that may be, and a paste past the cells that may be, are refused; a fill inside them is made
        jp::office::sheet::CellRange source;
        source.valid = true;
        source.row1 = 0;
        source.col1 = 4;
        source.row2 = 0;
        source.col2 = 4;
        QVERIFY(h.session->type(0, 0, 4, QStringLiteral("=1+1")).ok);
        const qint64 changesBefore = h.loader.changesMade();
        const EditSession::Outcome tooMany = h.session->fill(0, source, EditSession::FillDirection::Down, 6000);
        QVERIFY(!tooMany.ok);
        QCOMPARE(tooMany.problem, typed.problem);
        QCOMPARE(h.loader.changesMade(), changesBefore);
        QCOMPARE(h.loader.result()->calc->formulaCount(), qint64(1));
        QVERIFY(h.session->fill(0, source, EditSession::FillDirection::Down, 3000).ok);
        QCOMPARE(h.loader.result()->calc->formulaCount(), qint64(3001));
        QVector<QStringList> block(200, QStringList(120, QStringLiteral("1")));
        jp::office::sheet::CellRange target;
        target.valid = true;
        target.row1 = 10;
        target.col1 = 10;
        target.row2 = 209;
        target.col2 = 129;
        const qint64 changesAfterFill = h.loader.changesMade();
        const EditSession::Outcome pasted = h.session->pasteText(0, target, block, EditSession::PasteOptions());
        QVERIFY(!pasted.ok);
        QCOMPARE(h.loader.changesMade(), changesAfterFill);
        QVERIFY(h.loader.result()->calc->sheet(0).cells.cellCount() < jp::crunch::kInThreadMaxCells);
        // a sheet is not copied when its cells would take the workbook past the cells it may have
        {
            Host big;
            QVERIFY(big.openBytes(bigBook(500, 25, false), true));   // (12,500 cells)
            const int sheets = big.loader.result()->calc->sheetCount();
            int made = -1;
            const EditSession::Outcome copy = big.session->copySheet(0, sheets, QStringLiteral("Copy"), &made);
            QVERIFY(!copy.ok);
            QCOMPARE(big.loader.result()->calc->sheetCount(), sheets);
            Host small;
            QVERIFY(small.openBytes(bigBook(300, 25, false), true));   // (7,500 cells)
            QVERIFY(small.session->copySheet(0, 1, QStringLiteral("Copy"), &made).ok);
            QCOMPARE(small.loader.result()->calc->sheetCount(), 2);
        }
    }

    // Every command that can add cells or formulas says so when the size limit refuses it: not done, the session's own sentence, nothing changed, no step of Undo. The one that follows an entry (the table
    // grows by the entry it was typed beside) leaves the entry done, the table as it was, and tells the sentence with `ok` still true. A column inserted in a table, which would be named in the table's
    // row of names, is refused whole (the table is never left spanning a column that was not named).
    // fails when off: yes (pushGrowing made to say done: the first rows; startFill's refusal ignored: the table rows; tableInsertFills check removed: "insertColumns in a table")
    void everyCommandThatCanAddCellsTellsTheCap()
    {
        using jp::office::sheet::CellRange;
        auto range = [](quint32 r1, quint32 c1, quint32 r2, quint32 c2) { return CellRange{r1, c1, r2, c2, true}; };
        struct Row {
            const char *name;
            qint64 room;     // the cells the book may still take
            bool entryDone;  // the command's first step was made (the entry typed, the column inserted)
            std::function<EditSession::Outcome(EditSession &)> run;
        };
        const std::vector<Row> rows = {
            {"flashFill", 1, false, [&](EditSession &s) { return s.flashFill(0, 0, 1); }},
            {"autoSum", 0, false, [&](EditSession &s) { return s.autoSum(0, range(0, 3, 2, 3), QStringLiteral("SUM")).outcome; }},
            {"applyQuickTotals", 0, false, [&](EditSession &s) {
                 const EditSession::QuickTotalsPlan plan = s.planQuickTotals(0, range(0, 3, 2, 3), EditSession::QuickTotal::Sum, true);
                 return plan.ok ? s.applyQuickTotals(0, plan, QStringLiteral("Totals")) : EditSession::Outcome();
             }},
            {"mergeCells and center", 0, false, [&](EditSession &s) { return s.mergeCells(0, range(0, 7, 0, 8), EditSession::MergeKind::MergeAndCenter); }},
            {"makeTable over empty headers", 0, false, [&](EditSession &s) { return s.makeTable(0, range(14, 26, 16, 27), true, QStringLiteral("TableStyleMedium2")); }},
            {"resizeTable by a column", 0, false, [&](EditSession &s) { return s.resizeTable(0, range(0, 10, 2, 13)); }},
            {"type beside a table", 1, true, [&](EditSession &s) { return s.type(0, 1, 13, QStringLiteral("7")); }},
            {"insertColumns in a table", 0, false, [&](EditSession &s) { return s.insertColumns(0, 11, 1); }},
        };
        for (const Row &row : rows) {
            Host h;
            QVERIFY2(h.openBytes(bookAtTheCap(row.room), true), qPrintable(h.error));
            const qint64 cells = h.loader.result()->calc->sheet(0).cells.cellCount();
            QCOMPARE(cells, jp::crunch::kInThreadMaxCells - row.room);
            const qint64 changes = h.loader.changesMade();
            const int steps = h.session->undoStack()->count();
            const qint64 tableEnd = h.loader.result()->book->tables()[0].col2;
            const EditSession::Outcome out = row.run(*h.session);
            const QString sentence = out.problem;
            QVERIFY2(sentence.contains(QLocale().toString(jp::crunch::kInThreadMaxCells)) && sentence.contains(QLocale().toString(jp::crunch::kInThreadMaxFormulas)), row.name);
            if (row.entryDone) {
                QVERIFY2(out.ok, row.name);
                QCOMPARE(h.session->undoStack()->count(), steps + 1);   // (the entry; the growth that was refused made no step of its own)
                QCOMPARE(qint64(h.loader.result()->book->tables()[0].col2), tableEnd);
            } else {
                QVERIFY2(!out.ok, row.name);
                QCOMPARE(h.loader.changesMade(), changes);
                QCOMPARE(h.session->undoStack()->count(), steps);
                QCOMPARE(h.loader.result()->calc->sheet(0).cells.cellCount(), cells);
                QCOMPARE(qint64(h.loader.result()->book->tables()[0].col2), tableEnd);
            }
        }
        // a sheet copied in from another workbook is refused for its cells, and the sheet it began by adding goes
        {
            Host from, into;
            QVERIFY2(from.openBytes(smallBook(), true), qPrintable(from.error));
            QVERIFY2(into.openBytes(bookAtTheCap(0), true), qPrintable(into.error));
            const EditSession::SheetExport data = from.session->exportSheet(0, QString(), QStringList());
            const int sheets = into.loader.result()->calc->sheetCount();
            const int steps = into.session->undoStack()->count();
            int made = -1;
            const EditSession::Outcome copy = into.session->importSheet(data, sheets, QString(), &made);
            QVERIFY2(!copy.ok && copy.problem.contains(QLocale().toString(jp::crunch::kInThreadMaxCells)), qPrintable(copy.problem));
            QCOMPARE(into.loader.result()->calc->sheetCount(), sheets);
            QCOMPARE(into.session->undoStack()->index(), steps);
        }
    }

    // A replace cannot add a formula: text that would begin with "=" stays text (an apostrophe is put before it), so at the formula cap a replace of that kind is made, on both ways of applying it (at
    // once, and in slices with a budget), and the count of formulas does not move. (The check before the push is kept for the day a replace can add one; no input reaches it today.)
    // fails when off: no (nothing a replace does reaches the check; the test holds the rule that makes it so)
    void aReplaceAtTheFormulaCapKeepsTextAsText()
    {
        for (const bool sliced : {false, true}) {
            Host h;
            QVERIFY2(h.openBytes(bookAtTheCap(10000), true), qPrintable(h.error));
            jp::office::sheet::CellRange source;
            source.valid = true;
            source.row1 = 0;
            source.col1 = 4;
            source.row2 = 0;
            source.col2 = 4;
            QVERIFY(h.session->type(0, 0, 4, QStringLiteral("=1+1")).ok);
            QVERIFY(h.session->fill(0, source, EditSession::FillDirection::Down, jp::crunch::kInThreadMaxFormulas - 2).ok);
            const qint64 formulas = h.loader.result()->calc->formulaCount();
            QCOMPARE(formulas, jp::crunch::kInThreadMaxFormulas - 1);
            const jp::office::sheet::TextPattern all{QStringLiteral("*"), false, true, true};
            EditSession::ReplaceResult result;
            EditSession::Outcome out;
            if (sliced) {
                const std::vector<EditSession::CellSpot> spots = {{0, 0, 0}, {0, 1, 0}};
                QString why;
                const auto plan = h.session->planReplace(spots, all, QStringLiteral("=1"), &why);
                QVERIFY2(plan, qPrintable(why));
                int turns = 0;
                while (!h.session->prepareReplace(*plan, 100)) QVERIFY(++turns < 50);
                out = h.session->applyReplace(*plan, &result, 100);
                QVERIFY(!out.pending);
            } else {
                out = h.session->replaceInCells({{0, 0, 0}, {0, 1, 0}}, all, QStringLiteral("=1"), &result);
            }
            QVERIFY2(out.ok, qPrintable(out.problem));
            QCOMPARE(result.cells, 2);
            QCOMPARE(h.loader.result()->calc->formulaCount(), formulas);
            QCOMPARE(h.session->editText(0, 0, 0), QStringLiteral("'=1"));
        }
    }

    // Rows put in among a table's, where its calculated column would fill them past the cap, are refused whole: the table does not span rows it did not fill.
    // fails when off: yes (tableInsertFills check removed from insertRows: the insert is made, ok, with the table grown and the rows empty)
    void rowsInsertedInATableAtTheCapAreRefusedWhole()
    {
        Host h;
        QVERIFY2(h.openBytes(bookAtTheCap(100), true), qPrintable(h.error));
        QVERIFY(h.session->type(0, 2, 12, QString()).ok);   // (the column M has an empty cell: a formula typed in it is the column's)
        QVERIFY(h.session->type(0, 1, 12, QStringLiteral("=L2*2")).ok);   // (the column M becomes calculated)
        QVERIFY(!h.loader.result()->book->tables()[0].info[2].calcFormula.isEmpty());
        const qint64 changes = h.loader.changesMade();
        const int steps = h.session->undoStack()->count();
        const quint32 end = h.loader.result()->book->tables()[0].row2;
        const EditSession::Outcome out = h.session->insertRows(0, 2, 200);
        QVERIFY(!out.ok);
        QVERIFY2(out.problem.contains(QLocale().toString(jp::crunch::kInThreadMaxCells)), qPrintable(out.problem));
        QCOMPARE(h.loader.changesMade(), changes);
        QCOMPARE(h.session->undoStack()->count(), steps);
        QCOMPARE(h.loader.result()->book->tables()[0].row2, end);
    }

    // A column inserted in a table that is refused for the cap leaves the table and its saved file as they were; one inside the cap names the column in the file's table and in its header cell.
    // fails when off: yes (the check removed: the table spans the new column, saved with an empty header cell)
    void aColumnInsertedInATableIsNamedInTheSavedFileOrNotMade()
    {
        for (const bool atTheCap : {true, false}) {
            Host h;
            QVERIFY2(h.openBytes(bookAtTheCap(atTheCap ? 0 : 50), true), qPrintable(h.error));
            const EditSession::Outcome out = h.session->insertColumns(0, 11, 1);
            const jp::office::sheet::Table t = h.loader.result()->book->tables()[0];
            QCOMPARE(out.ok, !atTheCap);
            if (atTheCap) {
                QCOMPARE(t.col2, quint32(12));
                QCOMPARE(t.columns.size(), 3);
                QCOMPARE(h.session->undoStack()->count(), 0);
                continue;
            }
            QCOMPARE(t.col2, quint32(13));
            QCOMPARE(t.columns.size(), 4);
            QCOMPARE(h.loader.result()->calc->content(0, 0, 11, false).value.text(), t.columns[1]);   // (the header cell and the table's list of names agree)
            QCOMPARE(h.session->undoStack()->count(), 2);   // (the insert, and the names: two steps, as for rows)
            h.session->undoStack()->undo();
            h.session->undoStack()->undo();
            QCOMPARE(h.loader.result()->book->tables()[0].col2, quint32(12));
        }
    }

    // A copy of a sheet that is refused leaves nothing to Redo, and nothing of it behind.
    // fails when off: yes (undoAndDiscard changed back to the plain undo loop: canRedo is true)
    void aRefusedSheetCopyLeavesNothingToRedo()
    {
        Host from, into;
        QVERIFY2(from.openBytes(smallBook(), true), qPrintable(from.error));
        QVERIFY2(into.openBytes(bookAtTheCap(0), true), qPrintable(into.error));
        const EditSession::SheetExport data = from.session->exportSheet(0, QString(), QStringList());
        const int sheets = into.loader.result()->calc->sheetCount();
        const int steps = into.session->undoStack()->count();
        const qint64 formats = into.loader.result()->book->styles().cellXfs.size();
        int made = -1;
        QVERIFY(!into.session->importSheet(data, sheets, QString(), &made).ok);
        QVERIFY(!into.session->undoStack()->canRedo());
        QCOMPARE(into.session->undoStack()->count(), steps);
        QCOMPARE(into.loader.result()->calc->sheetCount(), sheets);
        QCOMPARE(qint64(into.loader.result()->book->styles().cellXfs.size()), formats);
    }

    // A hosted sheet is never worked out by hand, whatever its file says and whatever the loader was told: the edit is worked out when the call returns; Manual is refused; the file's setting is kept
    // for the save. fails when off: yes (manualAllowed left true: the cell keeps its old value)
    void aHostedSheetIsNeverWorkedOutByHand()
    {
        const QByteArray book = readersBook(5, 5, QStringLiteral("A1*2"), QStringLiteral("calcMode=\"manual\""));
        for (const bool allowedAfter : {false, true}) {
            Host h;
            h.loader.setManualAllowed(true);   // (what a loader has by default; the host only turns it off)
            if (!allowedAfter) QVERIFY(h.loader.setInThread(true));
            QVERIFY2(h.openBytes(book, true), qPrintable(h.error));
            if (allowedAfter) h.loader.setManualAllowed(true);   // (and once the mode is set, asking for it again does nothing)
            QCOMPARE(h.session->valueAt(0, 0, 2).number(), 2.0);
            h.loader.setManual(true);   // (refused)
            QVERIFY(h.session->type(0, 0, 0, QStringLiteral("100")).ok);
            QCOMPARE(h.session->valueAt(0, 0, 2).number(), 200.0);
            QVERIFY(h.settled());
            QVERIFY(h.loader.calculationComplete());
            QVERIFY(savedParts(h).value(QStringLiteral("xl/workbook.xml")).contains("calcMode=\"manual\""));   // (the file's own setting is kept)
        }
    }

    // purgeSome (the session's timer calls it when the loop is idle) works out what dropping the cells of forgotten steps made, and tells it, as every edit does: settled() is true when it returns.
    // fails when off: yes (the settle in purgeSome removed: settled() is false until the next edit)
    void purgeSomeSettlesLikeAnEdit()
    {
        Host h;
        QVERIFY(h.openBytes(smallBook(), true));
        h.session->undoStack()->setUndoLimit(1);
        QVERIFY(h.session->deleteRows(0, 0, 8).ok);
        QVERIFY(h.session->insertRows(0, 0, 3).ok);
        QVERIFY(h.session->type(0, 30, 0, QStringLiteral("1")).ok);
        QVERIFY(h.session->purgeWaiting() > 0);
        QVERIFY(h.settled());
        const qint64 told = h.lastEpoch;
        int rounds = 0;
        while (h.session->purgeSome(8) && ++rounds < 1000) QVERIFY(h.settled());
        QVERIFY(rounds < 1000);
        QCOMPARE(h.session->purgeWaiting(), qint64(0));
        QVERIFY(h.settled());
        QVERIFY(h.lastEpoch > told);   // (it did tell: what dropping made was a change)
    }

    // Inside a macro of the host's (beginMacro ... endMacro) the values are final at its end: after the two edits of it the cells they make are right, and the session is settled; the same macro
    // leaves the values the same as the two edits made one by one. fails when off: yes (the indexChanged connection of the session removed: nothing is worked out)
    void aMacroOfTwoEditsIsFinalAtItsEnd()
    {
        Host h;
        QVERIFY(h.openBytes(smallBook(), true));
        h.session->undoStack()->beginMacro(QStringLiteral("two"));
        QVERIFY(h.session->type(0, 0, 0, QStringLiteral("100")).ok);
        QVERIFY(h.session->type(0, 1, 0, QStringLiteral("200")).ok);
        h.session->undoStack()->endMacro();
        QVERIFY(h.settled());
        QCOMPARE(h.session->valueAt(0, 0, 2).number(), 102.0);   // C1 = A1 + B1
        QCOMPARE(h.session->valueAt(0, 1, 2).number(), 204.0);   // C2
        QCOMPARE(h.session->valueAt(0, 1, 3).number(), 408.0);   // D2 = C2 * 2
        h.session->undoStack()->undo();   // (the macro is one step)
        QCOMPARE(h.session->valueAt(0, 0, 2).number(), 3.0);
        QCOMPARE(h.session->valueAt(0, 1, 2).number(), 6.0);
        QVERIFY(h.settled());
    }

    // The values of the in-thread session are the right ones, not only those the background has (both come from the same engine): the saved workbook, opened again from scratch in a new session, shows
    // the same cells; and when every step is undone, the cells are those the file had. fails when off: yes (the settle at the end of an edit removed)
    void inThreadValuesAreWhatAFreshCalculationGivesAndUndoRestores()
    {
        for (int k = 0; k < 5; ++k) {
            Host original;
            QVERIFY(original.openBytes(variantBook(k), true));
            const QStringList atOpen = shown(original);
            Host h;
            QVERIFY(h.openBytes(variantBook(k), true));
            quint32 state = 900 + quint32(k);
            for (int i = 0; i < 200; ++i) mixedEdit(h, &state, i);
            QVERIFY(h.settled());
            const QByteArray saved = h.save();
            QVERIFY(!saved.isEmpty());
            Host fresh;
            QVERIFY2(fresh.openBytes(saved, true), qPrintable(fresh.error));
            // (a formula that is in a circle has no value in the session and the 0 the file stores for it when the file is read again, in both modes: that is the file's form, not a calculation, so cells that are empty here are not compared; aClearedCellIsSavedAsNothingAndACircleAsZero)
            const QStringList fromFile = shown(fresh), live = shown(h);
            for (int q = 0; q < live.size(); ++q)
                if (live[q] != QLatin1String("-")) QVERIFY2(fromFile[q] == live[q], qPrintable(QStringLiteral("book %1 cell %2: fresh %3, session %4").arg(k).arg(q).arg(fromFile[q], live[q])));
            while (h.session->undoStack()->canUndo() && h.session->canUndo()) h.session->undoStack()->undo();
            QVERIFY(h.settled());
            QVERIFY2(shown(h) == atOpen, qPrintable(QStringLiteral("book %1 after undoing every step").arg(k)));
        }
    }

    // A session that has links and the switch on never reads a file for them, through its own Update Values as well: the cell keeps what the file stored; with the switch off the same call reads the
    // source (the control). fails when off: yes (the switch off: the cell is 1000)
    void updateValuesWithTheSwitchOnReadsNoFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = dir.path() + QStringLiteral("/source.xlsx");
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1000</v></c></row>"))}));
        }
        for (const bool never : {true, false}) {
            Host h;
            QVERIFY(h.openBytes(linkedBook(source), true));
            h.session->setNeverFollowLinks(never);
            QCOMPARE(h.session->valueAt(0, 0, 0).number(), 42.0);
            const int touchesBefore = h.loader.result()->externals->fileTouches();
            EditSession::ExternalUpdate done;
            const EditSession::Outcome updated = h.session->updateExternalValues(1, source, &done);
            QCOMPARE(updated.ok, !never);   // (with the switch on the source is not opened, and the call says so)
            QVERIFY(h.settled());
            if (never) {
                QCOMPARE(h.loader.result()->externals->fileTouches(), touchesBefore);   // (no file was asked about or read for it)
                QCOMPARE(h.session->valueAt(0, 0, 0).number(), 42.0);
            } else {
                QVERIFY(h.loader.result()->externals->fileTouches() > touchesBefore);
                QCOMPARE(h.session->valueAt(0, 0, 0).number(), 1000.0);
            }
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

    // A save made when the worker has worked everything out and its results are still on their way to the session has the results of before: the file asks for its formulas to be worked out again. (A recovery copy and
    // a worksheet in a page are saved at a moment like that: neither waits for the calculation.) Once the results are taken the file has them, and asks for nothing.
    void aSaveWhoseResultsAreStillOnTheirWayAsksForACalculation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Host h;
        QVERIFY2(h.open(smallBook(), dir.path()), qPrintable(h.error));
        QVERIFY(h.session->type(0, 0, 0, QStringLiteral("100")).ok);
        // (no turn of the event loop is taken here, so the results stay on their way)
        const std::shared_ptr<jp::crunch::LoadedBook> book = h.loader.result();
        const QDeadlineTimer limit(20000);
        for (bool done = false; !done;) {
            QVERIFY(!limit.hasExpired());
            QThread::yieldCurrentThread();
            if (!book->calcIdle.load()) continue;
            const auto hold = h.loader.hold();
            done = hold && !hold->calculation()->isDirty();
        }
        QVERIFY(book->calc->resultsInFlight());
        EditSession::Snapshot early, late;
        QString why;
        QVERIFY2(h.session->takeSnapshot(&early, &why), qPrintable(why));
        QVERIFY(early.changes.fullCalcOnLoad);
        QVERIFY2(h.settle(), qPrintable(h.error));
        QVERIFY(!book->calc->resultsInFlight());
        QCOMPARE(h.session->valueAt(0, 0, 2).number(), 102.0);
        QVERIFY2(h.session->takeSnapshot(&late, &why), qPrintable(why));
        QVERIFY(!late.changes.fullCalcOnLoad);
    }
};

JP_TEST_CLASS(SheetSessionTests)
#include "tst_sheet_session.moc"
