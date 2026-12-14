// Tests of the reader of the old binary workbook format (BIFF8 and BIFF5): the sheets of a workbook, the cell records, the string table with its
// continuations, formula results, shared formulas, arrays and data tables, defined names, the styles, the layout of a sheet, BIFF5's own forms, what is refused,
// and what is not read. Every workbook is built in memory by xlshelpers.
#include "wml/wmlhtmlread.h"
#include <QScopeGuard>
#include "xlshelpers.h"

#include "io/cfb.h"
#include <QRegularExpression>
#include <cstdlib>
#include "../office/cfbdamage.h"
#include "sheet/calculation.h"
#include "io/zip.h"
#include "sheet/oldsave.h"
#include "sheet/xlssalvagework.h"
#include "sheet/xlsxbase.h"
#include "sheet/xlsxsave.h"
#include "sheet/xlscodepage.h"
#include "sheet/xls.h"
#include "sheet/xlschart.h"
#include "sheet/xlslinkaddress.h"
#include "sheet/notes.h"

#include <QFile>
#include <QTemporaryDir>

namespace {

// Writes over the stack below the caller's, so that a reference to something a finished call held there reads what it held no longer.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
void scrubTheStack()
{
    volatile char junk[65536];
    for (size_t i = 0; i < sizeof(junk); ++i) junk[i] = char(0xA5);
}


// What Open and Repair makes of a damaged workbook: how many of the numbers written (2 columns, `rows` rows, on the sheet "A") come back right, how many are missing, how many are wrong.
struct XlsOutcome {
    bool plainOpens = false, refused = true;
    QString why;
    int right = 0, missing = 0, wrong = 0;
    QStringList notes;
};
XlsOutcome xlsOutcomeOf(const QByteArray &file, int rows)
{
    XlsOutcome o;
    Workbook plain;
    QString ignored;
    o.plainOpens = plain.openBinary(file, &ignored);
    const QByteArray stream = salvageXlsStream(file, Limits(), &o.notes, &o.why);
    Workbook wb;
    Sheet s;
    if (stream.isEmpty() || !wb.openBinary(stream, &o.why) || wb.info().sheets.isEmpty() || !wb.readSheet(0, &s)) {
        o.missing = rows * 2;
        return o;
    }
    o.refused = false;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < 2; ++c) {
            const QString got = shown(wb, s, QStringLiteral("%1%2").arg(QChar('A' + c)).arg(r + 1));
            if (got == QLatin1String("none") || got == QLatin1String("-")) ++o.missing;
            else if (got == QStringLiteral("n:%1").arg(r * 10 + c)) ++o.right;
            else ++o.wrong;
        }
    return o;
}
QByteArray xlsOfRows(int rows, const QStringList &extra = QStringList())
{
    QByteArray cells;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < 2; ++c) cells += number(r, c, r * 10 + c);
    Book b;
    b.sheet(QStringLiteral("A"), cells);
    jp::cfb::File f;
    jp::cfb::read(b.file(), &f);
    for (const QString &name : extra) {
        jp::cfb::Entry e;
        e.type = jp::cfb::Entry::Stream;
        e.name = name;
        e.data = QByteArray(6000, 'x');
        f.entries[0].children << int(f.entries.size());
        f.entries << e;
    }
    return jp::cfb::write(f);
}

// A workbook of one sheet "A" with `rows` numbers in column A (and the dimensions record a sheet has), beside a neighbor stream "Other" of cell records for rows 5000 on (values 9000 and up,
// ended by an end record, as a stream of whole records is), and the neighbor's first sectors placed in the file right after the k-th sector of the workbook's chain.
struct XlsNeighbor {
    QByteArray good, placed;
    QByteArray marker;   // the first cell record of the neighbor
    int rows = 0, k = 0;
};
XlsNeighbor xlsNeighbor(int rows, int firstNeighborRow = 5000)
{
    XlsNeighbor n;
    n.rows = rows;
    QByteArray cells;
    for (int r = 0; r < rows; ++r) cells += number(r, 0, r);
    Book b;
    b.sheet(QStringLiteral("A"), dimensions(rows, 1) + cells);
    QByteArray other;
    for (int r = 0; r < 400; ++r) other += number(firstNeighborRow + r, 0, 9000 + r);
    other += rec(0x000A);
    n.marker = number(firstNeighborRow, 0, 9000);
    jp::cfb::File f;
    jp::cfb::Entry root;
    root.type = jp::cfb::Entry::Root;
    root.name = QStringLiteral("Root Entry");
    f.entries.push_back(root);
    const QList<QPair<QString, QByteArray>> streams{{QStringLiteral("Workbook"), b.stream()}, {QStringLiteral("Other"), other}};
    for (const auto &one : streams) {
        jp::cfb::Entry e;
        e.type = jp::cfb::Entry::Stream;
        e.name = one.first;
        e.data = one.second;
        f.entries[0].children << int(f.entries.size());
        f.entries << e;
    }
    n.good = jp::cfb::write(f);
    n.k = int(cfbdamage::sectorsOf(n.good, QStringLiteral("Workbook")).size()) - 4;
    n.placed = cfbdamage::placeAfter(n.good, QStringLiteral("Workbook"), QStringLiteral("Other"), n.k);
    return n;
}

} // namespace

class SheetXlsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // The sheets: names (in the old form's own characters), states, a chart sheet, the 1904 date system, and a workbook that is read from a compound file or from the
    // bytes.
    void theSheetsOfAWorkbookAreListed()
    {
        Book b;
        b.globals(rec(0x0022, W().u16(1)));
        b.sheet(QStringLiteral("Data"), number(0, 0, 1.5));
        b.sheet(QStringLiteral("Hidden one"), QByteArray(), 1);
        b.sheet(QStringLiteral("Secret"), QByteArray(), 2);
        b.sheet(QStringLiteral("Chart"), QByteArray(), 0, 2);
        b.sheet(QStringLiteral("Café"), blank(0, 0));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QVERIFY(wb.isBinary());
        QCOMPARE(wb.info().sheets.size(), 5);
        QCOMPARE(wb.info().sheets[0].name, QStringLiteral("Data"));
        QVERIFY(wb.info().sheets[0].state == SheetState::Visible);
        QVERIFY(wb.info().sheets[1].state == SheetState::Hidden);
        QVERIFY(wb.info().sheets[2].state == SheetState::VeryHidden);
        QVERIFY(wb.info().sheets[3].kind == SheetKind::Chartsheet);
        QCOMPARE(wb.info().sheets[4].name, QStringLiteral("Café"));
        QVERIFY(wb.info().dateSystem == DateSystem::Date1904);
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("n:1.5"));
        QVERIFY(wb.readSheet(3, &s));   // a chart sheet has no cells
        QCOMPARE(s.cells.cellCount(), qint64(0));
        QVERIFY(!wb.readSheet(5, &s));
        QVERIFY(!wb.readSheet(-1, &s));
        // The bytes of the stream alone are not a file in a container, but a bare stream of the same records is read too.
        Workbook bare;
        QVERIFY2(bare.openBinary(b.stream(), &why), qPrintable(why));
        QCOMPARE(bare.info().sheets.size(), 5);
        // The default is the 1900 system, and the calculation mode and the active tab come from their records.
        Book c;
        c.globals(rec(0x000D, W().u16(0)) + rec(0x0011, W().u16(1)) + rec(0x003D, W().u16(0).u16(0).u16(0).u16(0).u16(0).u16(1).u16(0).u16(1).u16(600)));
        c.sheet(QStringLiteral("A"), QByteArray()).sheet(QStringLiteral("B"), QByteArray());
        Workbook cw;
        QVERIFY2(openBook(c, &cw, &why), qPrintable(why));
        QVERIFY(cw.info().dateSystem == DateSystem::Date1900);
        QVERIFY(cw.info().calcMode == CalcMode::Manual);
        QVERIFY(cw.info().iterate);
        QCOMPARE(cw.info().activeTab, 1);
    }

    // The built-in name numbers are the format's: 8 is the macro recorder, 0x0C the sheet title, and 0x0D the filter's range.
    void theBuiltInNamesAreNumberedAsTheFormatNumbersThem()
    {
        Book b;
        QByteArray after = supbookInternal(1) + externSheet({{0, 0, 0}});
        for (int code : {6, 7, 8, 0x0A, 0x0B, 0x0C, 0x0D}) after += name(QString(), tArea3d(0, 0, 0, 1, 0, false, false), 1, code);
        b.after(after);
        b.sheet(QStringLiteral("Sheet1"), QByteArray());
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QStringList got;
        for (const DefinedName &d : wb.info().definedNames) got << d.name;
        QCOMPARE(got, (QStringList{QStringLiteral("_xlnm.Print_Area"), QStringLiteral("_xlnm.Print_Titles"), QStringLiteral("_xlnm.Recorder"), QStringLiteral("_xlnm.Auto_Activate"),
                                   QStringLiteral("_xlnm.Auto_Deactivate"), QStringLiteral("_xlnm.Sheet_Title"), QStringLiteral("_xlnm._FilterDatabase")}));
    }

    // A sheet carries its own calculation mode and iteration setting; the reader takes them from there when the globals have none.
    void theCalculationModeOfASheetIsRead()
    {
        for (int mode : {0, 1, 0xFFFF}) {
            Book b;
            b.sheet(QStringLiteral("A"), rec(0x000D, W().u16(mode)) + rec(0x0011, W().u16(1)) + number(0, 0, 1));
            Workbook wb;
            QString why;
            QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
            QVERIFY(wb.info().calcMode == (mode == 0 ? CalcMode::Manual : mode == 1 ? CalcMode::Auto : CalcMode::AutoNoTable));
            QVERIFY(wb.info().iterate);
        }
        Book none;
        none.sheet(QStringLiteral("A"), number(0, 0, 1));
        Workbook w;
        QString why;
        QVERIFY2(openBook(none, &w, &why), qPrintable(why));
        QVERIFY(w.info().calcMode == CalcMode::Auto);
        QVERIFY(!w.info().iterate);
    }

    // A copy keeps a chart sheet as a tab, and the active and first tabs are numbered among the sheets written.
    void theActiveTabOfACopyCountsTheSheetsWritten()
    {
        Book b;
        b.globals(rec(0x003D, W().u16(0).u16(0).u16(0).u16(0).u16(0).u16(2).u16(2).u16(1).u16(600)));
        b.sheet(QStringLiteral("Chart"), QByteArray(), 0, 2);
        b.sheet(QStringLiteral("A"), number(0, 0, 1));
        b.sheet(QStringLiteral("B"), number(0, 0, 2));
        b.sheet(QStringLiteral("C"), number(0, 0, 3));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QCOMPARE(wb.info().activeTab, 2);
        QByteArray out;
        CopyReport report;
        QVERIFY2(saveXls(wb, &out, &report, &why), qPrintable(why));
        Workbook copy;
        QVERIFY2(copy.openBinary(out, &why), qPrintable(why));
        QCOMPARE(copy.info().sheets.size(), 4);
        QVERIFY(copy.info().sheets[0].kind == SheetKind::Chartsheet);
        QCOMPARE(copy.info().sheets[copy.info().activeTab].name, QStringLiteral("B"));
        QCOMPARE(copy.info().sheets[copy.info().firstSheet].name, QStringLiteral("B"));
        // (and the document of the other form, which has no sheet that is a chart, opens on it too: the sheet is left out there)
        QByteArray ods;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(ods, parts));
        QVERIFY2(parts.value(QStringLiteral("settings.xml")).contains("config:name=\"ActiveTable\" config:type=\"string\">B<"), parts.value(QStringLiteral("settings.xml")).right(600).constData());
    }

    // An .xls copy keeps a chart sheet as a sheet that is a chart, with its name and its place among the tabs, and says its chart is left out; a formula on a sheet after it still reads the sheet it read.
    void aChartSheetKeepsItsNameAndKindInAnXlsCopy()
    {
        Book b;
        b.after(supbookInternal(3) + externSheet({{0, 0, 0}}));
        b.sheet(QStringLiteral("Data"), number(0, 0, 7));
        b.sheet(QStringLiteral("Sales chart"), QByteArray(), 0, 2);
        b.sheet(QStringLiteral("After"), formulaNumber(0, 0, tRef3d(0, 0, 0), 7));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QCOMPARE(wb.info().sheets[1].name, QStringLiteral("Sales chart"));
        QVERIFY(wb.info().sheets[1].kind == SheetKind::Chartsheet);
        QByteArray out;
        CopyReport report;
        QVERIFY2(saveXls(wb, &out, &report, &why), qPrintable(why));
        Workbook copy;
        QVERIFY2(copy.openBinary(out, &why), qPrintable(why));
        QCOMPARE(copy.info().sheets.size(), 3);
        QCOMPARE(copy.info().sheets[1].name, QStringLiteral("Sales chart"));
        QVERIFY(copy.info().sheets[0].kind == SheetKind::Worksheet);
        QVERIFY(copy.info().sheets[1].kind == SheetKind::Chartsheet);
        QCOMPARE(copy.info().sheets[2].name, QStringLiteral("After"));
        Sheet after;
        QVERIFY(copy.readSheet(2, &after));
        const auto cell = after.cells.find(0, 0);
        QVERIFY(cell && cell->hasFormula());
        QCOMPARE(after.formulaText(*cell), QStringLiteral("Data!A1"));
        QVERIFY2(report.notKept.filter(QStringLiteral("the charts on chart sheets (1)")).size() == 1, qPrintable(report.notKept.join(QLatin1Char('\n'))));
        QVERIFY(report.notKept.filter(QStringLiteral("no sheet that is a chart")).isEmpty());
        // (the document of the other form has no sheet that is a chart: it says so, and the chart sheet is not in it)
        CopyReport odsReport;
        QByteArray ods;
        QVERIFY2(saveOds(wb, &ods, &odsReport, &why), qPrintable(why));
        QVERIFY2(odsReport.notKept.filter(QStringLiteral("no sheet that is a chart")).size() == 1, qPrintable(odsReport.notKept.join(QLatin1Char('\n'))));
    }

    // A chart sheet whose record is damaged (its name says more characters than the record holds) or whose stream is cut short is still a sheet of that name that is a chart, and the sheets after it are read; a copy
    // of what was read never writes more sheets than the format holds, chart sheets counted.
    void aDamagedChartSheetRecordKeepsTheOtherSheetsAndTheCopyIsBounded()
    {
        Book b;
        b.sheet(QStringLiteral("Data"), number(0, 0, 7));
        b.sheet(QStringLiteral("Chart1"), QByteArray(), 0, 2);
        b.sheet(QStringLiteral("After"), number(0, 0, 8));
        QByteArray stream = b.stream();
        // (the chart sheet's record: the offset, the state, the type, then the count of characters, which is made to claim 200 where the record holds six)
        int found = 0;
        for (qsizetype at = 0; at + 4 <= stream.size();) {
            const quint16 id = quint16(quint8(stream[at]) | (quint8(stream[at + 1]) << 8));
            const qsizetype len = quint8(stream[at + 2]) | (quint8(stream[at + 3]) << 8);
            if (id == 0x0085 && len >= 8 && quint8(stream[at + 4 + 5]) == 2) {
                stream[at + 4 + 6] = char(200);
                ++found;
            }
            at += 4 + len;
        }
        QCOMPARE(found, 1);
        Workbook wb;
        QString why;
        QVERIFY2(wb.openBinary(stream, &why), qPrintable(why));
        QCOMPARE(wb.info().sheets.size(), 3);
        QVERIFY(wb.info().sheets[1].kind == SheetKind::Chartsheet);
        QVERIFY(wb.info().sheets[1].name.size() <= 6);
        QCOMPARE(wb.info().sheets[2].name, QStringLiteral("After"));
        Sheet after;
        QVERIFY(wb.readSheet(2, &after));
        QCOMPARE(shown(wb, after, QStringLiteral("A1")), QStringLiteral("n:8"));
        // (a stream cut off in the middle of the chart sheet: the sheets before it are whole, and the chart sheet is still in the list)
        Book c;
        c.sheet(QStringLiteral("Data"), number(0, 0, 7));
        c.sheet(QStringLiteral("Chart1"), QByteArray(), 0, 2);
        const QByteArray whole = c.stream();
        Workbook cut;
        QString cutWhy;
        cut.openBinary(whole.left(whole.size() - 6), &cutWhy);
        if (cut.isBinary()) {
            QVERIFY(cut.info().sheets.size() >= 1);
            QCOMPARE(cut.info().sheets[0].name, QStringLiteral("Data"));
        }
        // (a workbook of more chart sheets than the format has places for: the copy has no more than the format holds, and says what it cut)
        Book many;
        for (int i = 0; i < 300; ++i) many.sheet(QStringLiteral("C%1").arg(i), QByteArray(), 0, 2);
        Workbook big;
        QVERIFY2(openBook(many, &big, &why), qPrintable(why));
        QByteArray bigOut;
        CopyReport bigReport;
        QVERIFY2(saveXls(big, &bigOut, &bigReport, &why), qPrintable(why));
        Workbook bigCopy;
        QVERIFY2(bigCopy.openBinary(bigOut, &why), qPrintable(why));
        QCOMPARE(bigCopy.info().sheets.size(), 255);
        QVERIFY2(bigReport.trimmed.filter(QStringLiteral("past the first 255")).size() == 1, qPrintable(bigReport.trimmed.join(QLatin1Char('\n'))));
    }

    // Open and Repair finds a workbook stream with no container at all, at any byte of the file (here after 37 bytes of something else), and a sound container's stream as it is.
    void aRawWorkbookStreamAfterJunkIsFoundByItsFirstRecord()
    {
        Book b;
        b.sheet(QStringLiteral("A"), number(0, 0, 7));
        const QByteArray raw = QByteArray(37, 'j') + b.stream();
        QStringList notes;
        QString why;
        QCOMPARE(salvageXlsStream(raw, Limits(), &notes, &why), b.stream());
        QVERIFY(!notes.isEmpty());
        notes.clear();
        QCOMPARE(salvageXlsStream(b.file(), Limits(), &notes, &why), b.stream());
        QVERIFY2(notes.join(QLatin1Char(' ')).contains(QLatin1String("sound")), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // The UNCALCED record says the workbook was saved before its calculation finished, in every form that has it.
    void aWorkbookSavedBeforeItsCalculationFinishedIsKnown()
    {
        for (int biff : {8, 5}) {
            Book plain(biff), unfinished(biff);
            unfinished.globals(rec(0x005E, W().u16(0)));
            plain.sheet(QStringLiteral("A"), number(0, 0, 1));
            unfinished.sheet(QStringLiteral("A"), number(0, 0, 1));
            Workbook p, u;
            QString why;
            QVERIFY2(openBook(plain, &p, &why), qPrintable(why));
            QVERIFY2(openBook(unfinished, &u, &why), qPrintable(why));
            QVERIFY(!p.info().calcUnfinished);
            QVERIFY(u.info().calcUnfinished);
            // and the form that writes it at the start of a sheet's own records
            Book inSheet(biff);
            inSheet.sheet(QStringLiteral("A"), rec(0x005E, W().u16(0)) + number(0, 0, 1));
            Workbook s;
            QVERIFY2(openBook(inSheet, &s, &why), qPrintable(why));
            QVERIFY(s.info().calcUnfinished);
        }
        for (bool uncalced : {false, true}) {
            QByteArray stream = rec(0x0409, W().u16(0).u16(0x10).u16(0).u16(0));
            if (uncalced) stream += rec(0x005E, W().u16(0));
            stream += rec(0x000A);
            Workbook wb;
            QString why;
            QVERIFY2(wb.openBinary(stream, &why), qPrintable(why));
            QCOMPARE(wb.info().calcUnfinished, uncalced);
        }
    }

    // The sheet options with the old rules of evaluation (0x4000) and of entry (0x8000) are read; text counts as 0 in the sheet's arithmetic; and the base file written for
    // the workbook keeps both marks.
    void theOldRulesOfASheetAreReadAndUsed()
    {
        const QByteArray sum = tRef(0, 0) + tRef(0, 1) + tOp(0x03);
        const QByteArray cells = label(0, 0, QStringLiteral("-")) + number(0, 1, 70) + formulaNumber(0, 2, sum, 0);
        Book b;
        b.sheet(QStringLiteral("Old"), rec(0x0081, W().u16(0xC4C1)) + cells);
        b.sheet(QStringLiteral("New"), rec(0x0081, W().u16(0x04C1)) + cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet old, current;
        QVERIFY(wb.readSheet(0, &old) && wb.readSheet(1, &current));
        QVERIFY(old.transitionEvaluation && old.transitionEntry);
        QVERIFY(!current.transitionEvaluation && !current.transitionEntry);
        jp::office::sheet::CalcOptions options;
        options.keepApart = true;
        jp::office::sheet::Calculation calc(wb, options);
        QVERIFY(calc.load());
        calc.recalculate();
        QCOMPARE(calc.cell(0, 0, 2).debug(), QStringLiteral("n:70"));
        QCOMPARE(calc.cell(1, 0, 2).debug(), QStringLiteral("e:#VALUE!"));
        QByteArray xlsx;
        QVERIFY2(writeBaseXlsx(wb, &xlsx, &why), qPrintable(why));
        Package package;
        Workbook back;
        QVERIFY2(package.readLazy(xlsx, &why) && back.open(package, &why), qPrintable(why));
        Sheet a, c;
        QVERIFY(back.readSheet(0, &a) && back.readSheet(1, &c));
        QVERIFY(a.transitionEvaluation && a.transitionEntry);
        QVERIFY(!c.transitionEvaluation && !c.transitionEntry);
    }

    // The old macro-sheet calls CALL and REGISTER.ID keep their text as written and show the result the file stored, through a calculation, a save, and a reopen.
    void oldMacroSheetCallsKeepTheirTextAndStoredResult()
    {
        const QByteArray call = tStr(QStringLiteral("mylib")) + tStr(QStringLiteral("Proc")) + tStr(QStringLiteral("BB")) + tRef(0, 0) + tFuncVar(150, 4);
        const QByteArray registered = tStr(QStringLiteral("mylib")) + tStr(QStringLiteral("Proc")) + tFuncVar(267, 2);
        Book b;
        b.sheet(QStringLiteral("S"), number(0, 0, 5) + formulaNumber(1, 0, call, 123) + formulaNumber(2, 0, registered, 456) + formulaNumber(3, 0, tRef(1, 0) + tInt(1) + tOp(0x03), 0));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        auto check = [&](const Workbook &book, const char *when) {
            Sheet s;
            QVERIFY2(book.readSheet(0, &s), when);
            auto formula = [&](const char *ref) {
                const std::optional<Cell> c = sheettest::at(s, QLatin1String(ref));
                return c && c->hasFormula() ? s.formulaText(*c) : QStringLiteral("none");
            };
            QCOMPARE(formula("A2"), QStringLiteral("CALL(\"mylib\",\"Proc\",\"BB\",A1)"));
            QCOMPARE(formula("A3"), QStringLiteral("REGISTER.ID(\"mylib\",\"Proc\")"));
            jp::office::sheet::CalcOptions options;
            options.keepApart = true;
            jp::office::sheet::Calculation calc(book, options);
            QVERIFY2(calc.load(), when);
            calc.recalculate();
            QCOMPARE(calc.cell(0, 1, 0).debug(), QStringLiteral("n:123"));
            QCOMPARE(calc.cell(0, 2, 0).debug(), QStringLiteral("n:456"));
            QCOMPARE(calc.cell(0, 3, 0).debug(), QStringLiteral("n:124"));   // (what reads a stored result works from it)
            // an edit of what the call reads does not make the call give another result
            calc.recalculate();
            QCOMPARE(calc.cell(0, 1, 0).debug(), QStringLiteral("n:123"));
        };
        check(wb, "first read");
        QByteArray bytes;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &bytes, &why), qPrintable(why));
        Package pkg;
        QVERIFY2(pkg.readLazy(bytes, &why), qPrintable(why));
        Workbook back;
        QVERIFY2(back.open(pkg, &why), qPrintable(why));
        check(back, "reopened");
    }

    // The cell records: numbers, the packed numbers (whole, hundredths, and floating) singly and in runs, strings of the table and in the cell, true and false, errors,
    // and blanks, which count only when they have a look of their own.
    void theCellRecordsAreRead()
    {
        Book b;
        QByteArray cells = number(0, 0, 3.25) + rk(0, 1, (7u << 2) | 2) + rk(0, 2, (1234u << 2) | 3) + rk(0, 3, 0x3FE00000u) + rk(0, 4, (quint32(-3) << 2) | 2);
        cells += mulrk(1, 1, {(1u << 2) | 2, (2u << 2) | 2, (3u << 2) | 2});
        cells += labelSst(2, 0, 1) + labelSst(2, 1, 0) + label(2, 2, QStringLiteral("plain"));
        cells += boolErr(3, 0, 1, false) + boolErr(3, 1, 0, false) + boolErr(3, 2, 0x07, true) + boolErr(3, 3, 0x2A, true) + boolErr(3, 4, 0x17, true) + boolErr(3, 5, 0x1D, true);
        cells += blank(4, 0, 16) + blank(4, 1, 15) + mulblank(5, 0, 3, 17) + number(6, 0, 1, 0);
        b.sheet(QStringLiteral("S"), cells);
        b.after(sst({QStringLiteral("alpha"), QStringLiteral("beta")}));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY2(s.error.isEmpty(), qPrintable(s.error));
        auto at = [&](const QString &ref) { return shown(wb, s, ref); };
        QCOMPARE(at("A1"), QStringLiteral("n:3.25"));
        QCOMPARE(at("B1"), QStringLiteral("n:7"));
        QCOMPARE(at("C1"), QStringLiteral("n:12.34"));
        QCOMPARE(at("D1"), QStringLiteral("n:0.5"));
        QCOMPARE(at("E1"), QStringLiteral("n:-3"));
        QCOMPARE(at("B2"), QStringLiteral("n:1"));
        QCOMPARE(at("C2"), QStringLiteral("n:2"));
        QCOMPARE(at("D2"), QStringLiteral("n:3"));
        QCOMPARE(at("A3"), QStringLiteral("s:beta"));
        QCOMPARE(at("B3"), QStringLiteral("s:alpha"));
        QCOMPARE(at("C3"), QStringLiteral("i:plain"));
        QCOMPARE(at("A4"), QStringLiteral("b:1"));
        QCOMPARE(at("B4"), QStringLiteral("b:0"));
        QCOMPARE(at("C4"), QStringLiteral("e:#DIV/0!"));
        QCOMPARE(at("D4"), QStringLiteral("e:#N/A"));
        QCOMPARE(at("E4"), QStringLiteral("e:#REF!"));
        QCOMPARE(at("F4"), QStringLiteral("e:#NAME?"));
        // A blank cell is a cell only when its format is not the default; the default format is the 16th of the file and is style 0 here, the file's first is style 15.
        QCOMPARE(at("A5"), QStringLiteral("-"));
        QCOMPARE(int(sheettest::at(s, QStringLiteral("A5"))->style), 16);
        QCOMPARE(at("B5"), QStringLiteral("none"));
        QCOMPARE(at("A6"), QStringLiteral("-"));
        QCOMPARE(at("C6"), QStringLiteral("-"));
        QCOMPARE(int(sheettest::at(s, QStringLiteral("C6"))->style), 17);
        QCOMPARE(int(sheettest::at(s, QStringLiteral("A7"))->style), 15);
        QCOMPARE(int(sheettest::at(s, QStringLiteral("A1"))->style), 0);
    }

    // The string table is in records of at most a few thousand bytes: a string whose characters are cut by the end of a record goes on in the next with a byte of its own
    // saying how the rest is written. Every place a record can end is tried, with strings that take one byte a character, two, and runs of rich text.
    void aStringCutAnywhereIsOneString()
    {
        const QStringList strings = {QStringLiteral("short"), QStringLiteral("a longer string of plain letters, to be cut in the middle"),
                                     QString::fromUtf16(u"ΑΒΓΔΕΖΗ wide ΘΙΚ"), QString(), QStringLiteral("tail"),
                                     QString::fromUtf16(u"mixed éœ and 中文 text")};
        for (int cut = 9; cut < 160; ++cut) {
            Book b;
            b.sheet(QStringLiteral("S"), labelSst(0, 0, 1) + labelSst(1, 0, 2) + labelSst(2, 0, 5) + labelSst(3, 0, 4));
            b.after(sst(strings, cut, {0, 0, 0, 0, 0, 0}));
            Workbook wb;
            QString why;
            QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
            QVERIFY2(wb.sharedStrings().strings.size() == strings.size(), qPrintable(QStringLiteral("cut after %1 bytes").arg(cut)));
            for (int i = 0; i < strings.size(); ++i) QVERIFY2(wb.sharedStrings().strings[i] == strings[i], qPrintable(QStringLiteral("string %1 cut after %2 bytes").arg(i).arg(cut)));
        }
        // Rich text: the runs of formatting (four bytes each) are passed over, and the string is its characters.
        Book rich;
        rich.sheet(QStringLiteral("S"), labelSst(0, 0, 0));
        rich.after(sst({QStringLiteral("bold and plain"), QStringLiteral("next")}, 0, {3, 0}));
        Workbook wb;
        QVERIFY(openBook(rich, &wb));
        QCOMPARE(wb.sharedStrings().strings.value(0), QStringLiteral("bold and plain"));
        QCOMPARE(wb.sharedStrings().strings.value(1), QStringLiteral("next"));
    }

    // The runs of formatting in a text are kept: where each begins and the font it is in (a bold word in plain text). Characters before the first run are in the font of their cell, runs
    // out of order are put in order, a place named twice has the last, a run past the end of the text is dropped, and one in a font the file lacks is in the font of the cell. BIFF5
    // writes them with a text of the cell itself, in one byte each.
    void richTextRunsAreKept()
    {
        Book b;
        b.globals(font(QStringLiteral("Arial"), 10, 700));   // (the sixth read: the file's font 6)
        b.sheet(QStringLiteral("S"), labelSst(0, 0, 0));
        b.after(sst({QStringLiteral("bold and plain"), QStringLiteral("next"), QStringLiteral("late runs")}, 0, {}, {{0, 6, 5, 0}, {}, {5, 6, 2, 0, 5, 6, 99, 6, 7, 40}}));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        const SharedStrings &sh = wb.sharedStrings();
        QCOMPARE(sh.strings.value(0), QStringLiteral("bold and plain"));
        QCOMPARE(sh.rich.size(), 2);
        QVERIFY(!sh.rich.contains(1));
        const RichRuns r0 = sh.rich.value(0);
        QCOMPARE(r0.size(), 2);
        QCOMPARE(r0[0].start, quint32(0));
        QVERIFY(r0[0].font < quint32(sh.richFonts.size()) && sh.richFonts[int(r0[0].font)].bold);
        QCOMPARE(r0[1].start, quint32(5));
        QVERIFY(r0[1].font < quint32(sh.richFonts.size()) && !sh.richFonts[int(r0[1].font)].bold);
        const RichRuns r2 = sh.rich.value(2);
        QCOMPARE(r2.size(), 4);
        QCOMPARE(r2[0].start, quint32(0));
        QCOMPARE(r2[0].font, RichRun::kCellFont);
        QCOMPARE(r2[1].start, quint32(2));
        QCOMPARE(r2[2].start, quint32(5));
        QVERIFY(sh.richFonts[int(r2[2].font)].bold);
        QCOMPARE(r2[3].start, quint32(7));
        QCOMPARE(r2[3].font, RichRun::kCellFont);
        // past the bound on runs, the strings are kept and their runs are not
        Limits few;
        few.richRuns = 3;
        Workbook wf;
        QVERIFY2(openBook(b, &wf, &why, few), qPrintable(why));
        QCOMPARE(wf.sharedStrings().strings.value(2), QStringLiteral("late runs"));
        QVERIFY(wf.sharedStrings().rich.contains(0) && !wf.sharedStrings().rich.contains(2));
        // BIFF5
        Book five(5);
        five.globals(font(QStringLiteral("Arial"), 10, 700, false, false, 0, 0x7FFF, 0, 5));
        five.sheet(QStringLiteral("S"), rstring(0, 0, QStringLiteral("bold and plain"), {{0, 6}, {5, 0}}) + label(1, 0, QStringLiteral("plain"), 15, 5));
        Workbook w5;
        QVERIFY2(openBook(five, &w5, &why), qPrintable(why));
        Sheet s;
        QVERIFY(w5.readSheet(0, &s));
        QCOMPARE(show(s, w5.sharedStrings(), QStringLiteral("A1")), QStringLiteral("i:bold and plain"));
        const std::optional<Cell> a1 = sheettest::at(s, QStringLiteral("A1"));
        QVERIFY(a1 && s.richTexts.contains(a1->textIndex()));
        const RichRuns runs = s.richTexts.value(a1->textIndex());
        QCOMPARE(runs.size(), 2);
        QVERIFY(s.richFonts[int(runs[0].font)].bold && !s.richFonts[int(runs[1].font)].bold);
        QCOMPARE(runs[1].start, quint32(5));
        QVERIFY(s.richTexts.size() == 1);   // (the plain text has none)
    }

    // A formula cell has the result the file stored: a number, true or false, an error, a text that comes in the record after it (which may itself be continued), or the
    // empty text; a formula whose text record is missing has no result.
    void aFormulaKeepsItsStoredResult()
    {
        const QByteArray one = tInt(1) + tInt(2) + tOp(0x03);
        QByteArray cells = formulaNumber(0, 0, one, 3.5);
        cells += formulaSpecial(1, 0, one, 0) + stringRec(QStringLiteral("hello"));
        cells += formulaSpecial(2, 0, one, 1, 1) + formulaSpecial(3, 0, one, 2, 0x2A) + formulaSpecial(4, 0, one, 3);
        // a text of 300 characters whose record ends after 100 of them: the rest follows in a record that begins with the byte for one byte a character
        const QString longText(300, QLatin1Char('x'));
        cells += formulaSpecial(5, 0, one, 0);
        cells += rec(0x0207, W().u16(300).u8(0).raw(QByteArray(100, 'x'))) + rec(0x003C, W().u8(0).raw(QByteArray(200, 'x')));
        cells += formulaSpecial(6, 0, one, 0) + number(7, 0, 9);   // (no text record)
        // a text that is written in two bytes a character is continued as such
        cells += formulaSpecial(8, 0, one, 0);
        cells += rec(0x0207, W().u16(2).u8(1).u16(0x4E2D).u16(0x6587)) + formulaNumber(9, 0, one, 1);
        // a text in a LABEL record that goes on in a record after it
        cells += rec(0x0204, W().u16(10).u16(0).u16(15).u16(300).u8(0).raw(QByteArray(100, 'y'))) + rec(0x003C, W().u8(0).raw(QByteArray(200, 'y')));
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        auto at = [&](const QString &ref) { return shown(wb, s, ref); };
        QCOMPARE(at("A11"), QStringLiteral("i:") + QString(300, QLatin1Char('y')));
        QCOMPARE(at("A1"), QStringLiteral("n:3.5"));
        QCOMPARE(sheettest::at(s, QStringLiteral("A1"))->hasFormula(), true);
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("1+2"));
        QCOMPARE(at("A2"), QStringLiteral("t:hello"));
        QCOMPARE(at("A3"), QStringLiteral("b:1"));
        QCOMPARE(at("A4"), QStringLiteral("e:#N/A"));
        QCOMPARE(at("A5"), QStringLiteral("t:"));
        QCOMPARE(at("A6"), QStringLiteral("t:") + longText);
        QCOMPARE(at("A7"), QStringLiteral("-"));
        QVERIFY(sheettest::at(s, QStringLiteral("A7"))->hasFormula());
        QVERIFY(!sheettest::at(s, QStringLiteral("A7"))->hasResult());
        QCOMPARE(at("A8"), QStringLiteral("n:9"));
        QCOMPARE(at("A9"), QString(QStringLiteral("t:")) + QChar(0x4E2D) + QChar(0x6587));
        QCOMPARE(at("A10"), QStringLiteral("n:1"));
        QCOMPARE(s.formulaCells, qint64(9));
        QCOMPARE(s.storedResults, qint64(8));
    }

    // A shared formula is kept once, written for its first cell, and each cell moves its references; one whose relative references leave the sheet at its first cell
    // is written out for each cell (the format wraps them round, as it counts only 256 columns).
    void sharedFormulasAreSharedOrWrittenOut()
    {
        QByteArray cells = number(0, 0, 1) + number(1, 0, 2) + number(2, 0, 3);
        // B1:B3 = A1*2, one formula for the three
        const QByteArray times2 = tRefN(0, -1) + tInt(2) + tOp(0x05);
        cells += formulaExp(0, 1, 0, 1, 2) + shrfmla(0, 2, 1, 1, times2) + formulaExp(1, 1, 0, 1, 4) + formulaExp(2, 1, 0, 1, 6);
        // C1:D1 = $A$1+A1... with a part absolute: ($A1 stays in column A and moves down)
        const QByteArray mixed = tRefN(0, 0, true, false) + tRef(5, 5, false, false) + tOp(0x03);
        cells += formulaExp(0, 2, 0, 2, 1) + shrfmla(0, 1, 2, 2, mixed) + formulaExp(1, 2, 0, 2, 2);
        // E1:G1 = the cell to the left: at E (column 4) it is D; at the first column it would be off the sheet, so a range that starts at column A wraps
        const QByteArray left = tRefN(0, -1);
        cells += formulaExp(5, 0, 5, 0, 0) + shrfmla(5, 5, 0, 2, left) + formulaExp(5, 1, 5, 0, 0) + formulaExp(5, 2, 5, 0, 0);
        cells += formulaExp(7, 4, 7, 4, 0) + shrfmla(7, 7, 4, 6, left) + formulaExp(7, 5, 7, 4, 0) + formulaExp(7, 6, 7, 4, 0);
        // D11:D13 = the cells three to the left, in the cell's own row and the row below it: the references move down with the cell
        const QByteArray down = tRefN(0, -3) + tRefN(1, -3) + tOp(0x03);
        cells += formulaExp(10, 3, 10, 3, 0) + shrfmla(10, 12, 3, 3, down) + formulaExp(11, 3, 10, 3, 0) + formulaExp(12, 3, 10, 3, 0);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY2(s.error.isEmpty(), qPrintable(s.error));
        auto f = [&](const QString &ref) {
            const std::optional<Cell> c = sheettest::at(s, ref);
            return c ? s.formulaText(*c) : QStringLiteral("none");
        };
        QCOMPARE(f("B1"), QStringLiteral("A1*2"));
        QCOMPARE(f("B2"), QStringLiteral("A2*2"));
        QCOMPARE(f("B3"), QStringLiteral("A3*2"));
        QVERIFY(sheettest::at(s, QStringLiteral("B2"))->flags & SharedFormula);
        QCOMPARE(s.formulas[sheettest::at(s, QStringLiteral("B2"))->formula].text, s.formulas[sheettest::at(s, QStringLiteral("B1"))->formula].text);
        QCOMPARE(f("C1"), QStringLiteral("$A1+$F$6"));
        QCOMPARE(f("C2"), QStringLiteral("$A2+$F$6"));
        QCOMPARE(shown(wb, s, QStringLiteral("B3")), QStringLiteral("n:6"));
        // wrapped round: column A to the left is the last column of the old form (IV), and the cells after it count from there
        QCOMPARE(f("A6"), QStringLiteral("IV6"));
        QCOMPARE(f("B6"), QStringLiteral("A6"));
        QCOMPARE(f("C6"), QStringLiteral("B6"));
        QVERIFY(!(sheettest::at(s, QStringLiteral("A6"))->flags & SharedFormula));
        // not wrapped: shared as the others
        QCOMPARE(f("E8"), QStringLiteral("D8"));
        QCOMPARE(f("G8"), QStringLiteral("F8"));
        QVERIFY(sheettest::at(s, QStringLiteral("F8"))->flags & SharedFormula);
        // moved down with the cell
        QCOMPARE(f("D11"), QStringLiteral("A11+A12"));
        QCOMPARE(f("D12"), QStringLiteral("A12+A13"));
        QCOMPARE(f("D13"), QStringLiteral("A13+A14"));
    }

    // The record of a shared formula follows the first cell that uses it, which need not be the first cell of the range it covers; the cells that share it name that cell.
    void aSharedFormulaIsNamedByTheCellItsRecordFollows()
    {
        QByteArray cells = number(1, 0, 1);
        // B2 and C2 have formulas of their own; D2 is the first to use the shared one, which covers B2:D3
        cells += formulaNumber(1, 1, tInt(1) + tInt(1) + tOp(0x03), 2) + formulaNumber(1, 2, tInt(2) + tInt(2) + tOp(0x03), 4);
        const QByteArray plusOne = tRefN(0, -1) + tInt(1) + tOp(0x03);
        cells += formulaExp(1, 3, 1, 3, 0) + shrfmla(1, 2, 1, 3, plusOne);
        cells += formulaExp(2, 1, 1, 3, 0) + formulaExp(2, 2, 1, 3, 0) + formulaExp(2, 3, 1, 3, 0);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.stats.unreadFormulas, qint64(0));
        auto f = [&](const QString &ref) { return s.formulaText(*sheettest::at(s, ref)); };
        QCOMPARE(f("B2"), QStringLiteral("1+1"));
        QCOMPARE(f("D2"), QStringLiteral("C2+1"));
        QCOMPARE(f("B3"), QStringLiteral("A3+1"));
        QCOMPARE(f("C3"), QStringLiteral("B3+1"));
        QCOMPARE(f("D3"), QStringLiteral("C3+1"));
    }

    // BIFF5 keeps the list of external sheets and names in each sheet, and names its own workbook's sheets with a number below 0.
    void biff5ListsExternalSheetsAndNamesInEachSheet()
    {
        Book b(5);
        QByteArray one = externCount5(1) + externSheet5(QByteArray("\x03Two", 4)) + externName5(QStringLiteral("MYFUNC"));
        one += formulaNumber(0, 0, tRef3d5(1, 0, 0, 4, 2) + tInt(2) + tOp(0x05), 0);                                        // =Two!C5*2 by the sheet's own list
        one += formulaNumber(1, 0, tRef3d5(-1, 1, 1, 0, 0, false, false) + tOp(0x13), 0);                                 // =-Two!$A$1, a sheet of this workbook named by number
        one += formulaNumber(2, 0, tNameX5(1, 1) + tInt(1) + tFuncVar(255, 2, 0x40), 0);                                    // =MYFUNC(1)
        b.sheet(QStringLiteral("One"), one).sheet(QStringLiteral("Two"), externCount5(1) + externSheet5(QByteArray("\x03One", 4)) + formulaNumber(0, 0, tRef3d5(1, 0, 0, 0, 0) + tInt(1) + tOp(0x03), 0));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.stats.unreadFormulas, qint64(0));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("Two!C5*2"));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A2"))), QStringLiteral("-Two!$A$1"));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A3"))), QStringLiteral("MYFUNC(1)"));
        QVERIFY(wb.readSheet(1, &s));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("One!A1+1"));   // (the list of the second sheet is its own)
    }

    // BIFF5's list of external sheets and names in a sheet is read with the records that continue it, as the workbook's own list is: an entry whose bytes go on in a CONTINUE record is one
    // entry.
    void biff5ListsInASheetMayContinue()
    {
        const QByteArray sheetName = QByteArray("\x03Longer_sheet_name", 18);
        const QByteArray sheetRec = W().u8(int(sheetName.size())).raw(sheetName).bytes();
        const QByteArray nameRec = W().u16(0).u32(0).str5(QStringLiteral("MYFUNCTION")).bytes();
        // the first six bytes of each record in it, the rest in a CONTINUE record
        const QByteArray lists = externCount5(2) + rec(0x0017, sheetRec.left(6)) + rec(0x003C, sheetRec.mid(6)) + rec(0x0017, W().u8(4).raw(QByteArray("\x03Two", 4)).bytes())
            + rec(0x0023, nameRec.left(10)) + rec(0x003C, nameRec.mid(10));
        QByteArray cells = lists;
        cells += formulaNumber(0, 0, tRef3d5(1, 0, 0, 4, 2) + tInt(2) + tOp(0x05), 0);          // =Longer_sheet_name!C5*2
        cells += formulaNumber(1, 0, tRef3d5(2, 0, 0, 0, 0) + tInt(1) + tOp(0x03), 0);          // =Two!A1+1, the entry after the one that continues
        cells += formulaNumber(2, 0, tNameX5(1, 1) + tInt(1) + tFuncVar(255, 2, 0x40), 0);       // =MYFUNCTION(1)
        Book b(5);
        b.sheet(QStringLiteral("One"), cells).sheet(QStringLiteral("Two"), QByteArray());
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.stats.unreadFormulas, qint64(0));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("Longer_sheet_name!C5*2"));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A2"))), QStringLiteral("Two!A1+1"));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A3"))), QStringLiteral("MYFUNCTION(1)"));
    }

    // A formula that many cells share is read once, whatever the number of cells, and is read in work in proportion to its length: a chain of parentheses is no worse than a chain of
    // sums. The work is counted (in the sheet's statistics), not timed.
    void aSharedFormulaIsReadOnceForAllItsCells()
    {
        auto workOf = [&](int tokens, int rows, int baseCol, bool *whole = nullptr) {
            // the formula: the cell one column to the left (or, at column A, the last column: not shared), and `tokens` parentheses round it
            QByteArray rgce = tRefN(0, -1);
            for (int i = 0; i < tokens; ++i) rgce += tOp(0x15);
            QByteArray cells = formulaExp(0, baseCol, 0, baseCol, 0) + shrfmla(0, rows - 1, baseCol, baseCol, rgce);
            for (int r = 1; r < rows; ++r) cells += formulaExp(r, baseCol, 0, baseCol, 0);
            Book b;
            b.sheet(QStringLiteral("S"), cells);
            Workbook wb;
            QString why;
            if (!openBook(b, &wb, &why)) return qint64(-1);
            Sheet s;
            const bool ok = wb.readSheet(0, &s);
            if (whole) *whole = ok;
            return s.stats.formulaWork;
        };
        // shared: the work does not grow with the cells that share
        const qint64 few = workOf(500, 10, 2), many = workOf(500, 400, 2);
        QVERIFY2(few > 0 && many > 0, "work is counted");
        QVERIFY2(many < few + 3 * 400, qPrintable(QStringLiteral("%1 for 10 cells, %2 for 400").arg(few).arg(many)));
        QVERIFY(many < 5 * 500);
        // and grows with the length of the formula in proportion (twice the tokens, less than three times the work)
        const qint64 longer = workOf(1000, 10, 2);
        QVERIFY2(longer < 3 * few, qPrintable(QStringLiteral("%1 and %2").arg(few).arg(longer)));
        // not shared (the left of column A wraps): read once and written for each cell; the work of writing is counted for each
        const qint64 wrapped = workOf(500, 40, 0);
        QVERIFY(wrapped > 0);
        QVERIFY2(wrapped < 500 * 3 + 40 * 510 * 2, qPrintable(QString::number(wrapped)));
        QVERIFY2(wrapped > 40 * 500, qPrintable(QString::number(wrapped)));
    }

    // The work of formulas is bounded: a small file that makes a formula of thousands of pieces for each of tens of thousands of cells is stopped at the bound, with what was read
    // before it kept, and a long shared formula that need not be written for each cell is no trouble.
    void theWorkOfFormulasIsBounded()
    {
        QByteArray rgce = tRefN(0, -1);
        for (int i = 0; i < 2000; ++i) rgce += tOp(0x15);
        const int rows = 3000;
        auto book = [&](int baseCol) {
            QByteArray cells = formulaExp(0, baseCol, 0, baseCol, 0) + shrfmla(0, rows - 1, baseCol, baseCol, rgce);
            for (int r = 1; r < rows; ++r) cells += formulaExp(r, baseCol, 0, baseCol, 0);
            Book b;
            b.sheet(QStringLiteral("S"), cells);
            return b;
        };
        Limits limits;
        limits.formulaWork = 1000000;   // (6 million pieces would be written for the cells that cannot share the formula)
        Workbook wb;
        QString why;
        QVERIFY2(openBook(book(0), &wb, &why, limits), qPrintable(why));
        Sheet s;
        QVERIFY(!wb.readSheet(0, &s));
        QVERIFY2(!s.error.isEmpty(), "the sheet says why");
        QVERIFY(s.stats.formulaWork <= limits.formulaWork + 4100);
        QVERIFY(s.cells.cellCount() > 0);
        // the same formula in a column it can be shared in: read once, in the bound
        QVERIFY2(openBook(book(2), &wb, &why, limits), qPrintable(why));
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY(s.error.isEmpty());
        QCOMPARE(s.cells.cellCount(), qint64(rows));
        // a formula of a thousand names in a chain of a thousand cells, none shared, each read by itself: the work is the sum of the tokens, in proportion to the bytes
        QByteArray each;
        for (int r = 0; r < 200; ++r) each += formulaNumber(r, 0, tInt(1) + tOp(0x13) + tOp(0x13) + tOp(0x13) + tOp(0x14), 0);
        Book c;
        c.sheet(QStringLiteral("S"), each);
        Workbook wc;
        QVERIFY(openBook(c, &wc, &why));
        QVERIFY(wc.readSheet(0, &s));
        QVERIFY2(s.stats.formulaWork < 200 * 30, qPrintable(QString::number(s.stats.formulaWork)));
    }

    // The read can be stopped (the progress function says no) while the cells of shared formulas are settled, after the records are read: that phase asks too.
    void theReadCanBeStoppedWhileSharedFormulasAreSettled()
    {
        // 20,000 cells that name one shared formula: the records are read in 4 asks (one for each 4,096 cells), and settling them asks again
        const int rows = 20000;
        QByteArray cells = formulaExp(0, 1, 0, 1, 0) + shrfmla(0, rows - 1, 1, 1, tRefN(0, -1) + tInt(1) + tOp(0x03));
        for (int r = 1; r < rows; ++r) cells += formulaExp(r, 1, 0, 1, 0);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        qint64 asked = 0, largest = 0;
        QVERIFY(wb.readSheet(0, &s, [&](qint64 cells) {
            ++asked;
            largest = std::max(largest, cells);
            return true;
        }));
        const qint64 asksForTheRecords = rows / 4096;
        QVERIFY2(asked > asksForTheRecords, qPrintable(QStringLiteral("asked %1 times").arg(asked)));
        // stopped at the first ask after the records
        qint64 calls = 0;
        QVERIFY(!wb.readSheet(0, &s, [&](qint64) { return ++calls <= asksForTheRecords; }));
        QVERIFY2(s.error.contains(QLatin1String("stopped")), qPrintable(s.error));
        QCOMPARE(calls, asksForTheRecords + 1);
    }

    // An array formula is at the first cell of its range (with the range); the other cells of the range hold their results as values. A data table is at its first cell
    // with the cells whose values it gave.
    void arraysAndDataTablesAreKept()
    {
        QByteArray cells = number(0, 2, 1) + number(0, 3, 2) + number(1, 2, 3) + number(1, 3, 4);
        const QByteArray times = tArea(0, 2, 1, 3) + tInt(2) + tOp(0x05);
        cells += formulaExp(2, 0, 2, 0, 2) + arrayRec(2, 3, 0, 1, times) + formulaExp(2, 1, 2, 0, 4) + formulaExp(3, 0, 2, 0, 6) + formulaExp(3, 1, 2, 0, 8);
        // a data table over B6:C7 with the inputs in D3 (the row input) and F5 (the column input): its first cell holds the table token and the record follows it; the other cells hold the same token
        cells += formulaExp(5, 1, 5, 1, 10, 15, true) + tableRec(5, 6, 1, 2, 0x08, 2, 3, 4, 5) + formulaExp(5, 2, 5, 1, 11, 15, true) + formulaExp(6, 1, 5, 1, 12, 15, true) + formulaExp(6, 2, 5, 1, 13, 15, true);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        const std::optional<Cell> a3 = sheettest::at(s, QStringLiteral("A3"));
        QVERIFY(a3 && a3->hasFormula());
        QVERIFY(a3->flags & ArrayFormula);
        QCOMPARE(s.formulaText(*a3), QStringLiteral("C1:D2*2"));
        QCOMPARE(rangeName(s.formulaRange(*a3)), QStringLiteral("A3:B4"));
        for (const QString &ref : {QStringLiteral("B3"), QStringLiteral("A4"), QStringLiteral("B4")}) {
            const std::optional<Cell> c = sheettest::at(s, ref);
            QVERIFY(c && !c->hasFormula());
        }
        QCOMPARE(shown(wb, s, QStringLiteral("B4")), QStringLiteral("n:8"));
        const std::optional<Cell> table = sheettest::at(s, QStringLiteral("B6"));
        QVERIFY(table && table->hasFormula());
        QVERIFY(table->flags & DataTable);
        QCOMPARE(s.formulaText(*table), QStringLiteral("TABLE(D3,F5)"));
        QCOMPARE(rangeName(s.formulaRange(*table)), QStringLiteral("B6:C7"));
        QCOMPARE(shown(wb, s, QStringLiteral("B6")), QStringLiteral("n:10"));
        QVERIFY(!sheettest::at(s, QStringLiteral("C7"))->hasFormula());
        QCOMPARE(shown(wb, s, QStringLiteral("C7")), QStringLiteral("n:13"));
        QCOMPARE(s.formulaCells, qint64(2));
    }

    // A data table of one input reads which way: the input is the row input cell (TABLE(D3,)) or the column input cell (TABLE(,D3)), as the formula of a table is written; with two
    // inputs they are the row input and then the column input.
    void aDataTableOfOneInputKeepsWhichWayItReads()
    {
        QByteArray cells;
        // B2:C3 reads its input from the row of D3; F2:G3 from the column of D3; I2:J3 from D3 (row) and E4 (column)
        cells += formulaExp(1, 1, 1, 1, 10, 15, true) + tableRec(1, 2, 1, 2, 0x04, 2, 3, 0, 0) + formulaExp(1, 2, 1, 1, 11, 15, true) + formulaExp(2, 1, 1, 1, 12, 15, true) + formulaExp(2, 2, 1, 1, 13, 15, true);
        cells += formulaExp(1, 5, 1, 5, 10, 15, true) + tableRec(1, 2, 5, 6, 0x00, 2, 3, 0, 0) + formulaExp(1, 6, 1, 5, 11, 15, true) + formulaExp(2, 5, 1, 5, 12, 15, true) + formulaExp(2, 6, 1, 5, 13, 15, true);
        cells += formulaExp(1, 8, 1, 8, 10, 15, true) + tableRec(1, 2, 8, 9, 0x08, 2, 3, 3, 4) + formulaExp(1, 9, 1, 8, 11, 15, true) + formulaExp(2, 8, 1, 8, 12, 15, true) + formulaExp(2, 9, 1, 8, 13, 15, true);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        auto text = [&](const QString &ref) {
            const std::optional<Cell> c = sheettest::at(s, ref);
            return c && c->hasFormula() ? s.formulaText(*c) : QStringLiteral("none");
        };
        QCOMPARE(text(QStringLiteral("B2")), QStringLiteral("TABLE(D3,)"));
        QCOMPARE(text(QStringLiteral("F2")), QStringLiteral("TABLE(,D3)"));
        QCOMPARE(text(QStringLiteral("I2")), QStringLiteral("TABLE(D3,E4)"));
    }

    // Defined names: of the workbook and of a sheet, a built-in one (a print area), a hidden one, one that uses another, and a reference to a sheet of the workbook
    // through the list of external sheets.
    void definedNamesAreRead()
    {
        Book b;
        QByteArray after = supbookInternal(2) + externSheet({{0, 0, 0}, {0, 1, 1}, {0, 0, 1}});
        after += name(QStringLiteral("Rate"), tRef3d(0, 0, 0, false, false));                                  // 1
        after += name(QStringLiteral("Twice"), tName(1) + tInt(2) + tOp(0x05));                                // 2
        after += name(QStringLiteral("Local"), tArea3d(1, 1, 1, 3, 3, false, false), 2);                      // 3: of the second sheet
        after += name(QString(), tArea3d(0, 0, 0, 9, 4, false, false), 1, 6);                                  // 4: the print area of the first
        after += name(QStringLiteral("Quiet"), tRef3d(1, 5, 5, false, false), 0, -1, true);                   // 5
        after += name(QStringLiteral("Span"), tArea3d(2, 0, 0, 1, 1, false, false));                           // 6: through two sheets
        b.after(after);
        b.sheet(QStringLiteral("Sheet1"), QByteArray()).sheet(QStringLiteral("Sheet 2"), QByteArray());
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        const QVector<DefinedName> &names = wb.info().definedNames;
        QCOMPARE(names.size(), 6);
        QCOMPARE(names[0].name, QStringLiteral("Rate"));
        QCOMPARE(names[0].ref, QStringLiteral("Sheet1!$A$1"));
        QCOMPARE(names[0].localSheet, -1);
        QCOMPARE(names[1].ref, QStringLiteral("Rate*2"));
        QCOMPARE(names[2].name, QStringLiteral("Local"));
        QCOMPARE(names[2].ref, QStringLiteral("'Sheet 2'!$B$2:$D$4"));
        QCOMPARE(names[2].localSheet, 1);
        QCOMPARE(names[3].name, QStringLiteral("_xlnm.Print_Area"));
        QCOMPARE(names[3].ref, QStringLiteral("Sheet1!$A$1:$E$10"));
        QCOMPARE(names[3].localSheet, 0);
        QVERIFY(names[4].hidden);
        QVERIFY(!names[0].hidden);
        QCOMPARE(names[4].ref, QStringLiteral("'Sheet 2'!$F$6"));
        QCOMPARE(names[5].ref, QStringLiteral("'Sheet1:Sheet 2'!$A$1:$B$2"));
        // The old form has 256 columns: a name there may read as a cell in the new form (MU1 is a cell in column MU), and then it has an underscore in front of it, in the list of names
        // and in the formulas that use it, so that a formula that is shared by cells in a column does not move it as it moves a reference.
        Book d;
        d.after(name(QStringLiteral("MU1"), tRef(3, 7, false, false)) + name(QStringLiteral("R1C1"), tInt(1)) + name(QStringLiteral("Rate"), tInt(2)) + name(QStringLiteral("C"), tInt(3))
                + name(QStringLiteral("Row"), tInt(4)) + name(QStringLiteral("A1"), tInt(5)));
        d.sheet(QStringLiteral("S"), number(0, 0, 1) + formulaExp(0, 1, 0, 1, 0) + shrfmla(0, 1, 1, 1, tName(1) + tRefN(0, -1) + tOp(0x05)) + formulaExp(1, 1, 0, 1, 0));
        Workbook wd;
        QVERIFY2(openBook(d, &wd, &why), qPrintable(why));
        QCOMPARE(wd.info().definedNames.size(), 6);
        QCOMPARE(wd.info().definedNames[0].name, QStringLiteral("_MU1"));
        QCOMPARE(wd.info().definedNames[1].name, QStringLiteral("_R1C1"));
        QCOMPARE(wd.info().definedNames[2].name, QStringLiteral("Rate"));
        QCOMPARE(wd.info().definedNames[3].name, QStringLiteral("_C"));
        QCOMPARE(wd.info().definedNames[4].name, QStringLiteral("Row"));
        QCOMPARE(wd.info().definedNames[5].name, QStringLiteral("_A1"));
        Sheet sd;
        QVERIFY(wd.readSheet(0, &sd));
        QCOMPARE(sd.formulaText(*sheettest::at(sd, QStringLiteral("B1"))), QStringLiteral("_MU1*A1"));
        QCOMPARE(sd.formulaText(*sheettest::at(sd, QStringLiteral("B2"))), QStringLiteral("_MU1*A2"));   // (the name stays where it is: not MU2)
        // A name a formula uses is written as the name; one that belongs to another sheet with that sheet in front of it.
        Book c;
        c.after(name(QStringLiteral("Mine"), tRef(0, 0, false, false)) + name(QStringLiteral("Theirs"), tRef(1, 1, false, false), 2));
        c.sheet(QStringLiteral("One"), formulaNumber(0, 0, tName(1) + tName(2) + tOp(0x03), 0)).sheet(QStringLiteral("Two"), formulaNumber(0, 0, tName(2) + tName(1) + tOp(0x03), 0));
        Workbook wc;
        QVERIFY2(openBook(c, &wc, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wc.readSheet(0, &s));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("Mine+Two!Theirs"));
        QVERIFY(wc.readSheet(1, &s));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("Theirs+Mine"));
    }

    // The styles: fonts (the file has no font numbered 4, so the numbers above it are one higher than the fonts read), the number formats the file defines and the
    // built-in ones, alignment, borders, fills, and the palette; and the cell formats are in the file's order but for the first and the 16th, which exchange places.
    void stylesAreMapped()
    {
        // (built-in format 14 is the short date of the person's own language: m/d/yyyy in American English, which this test sets, and puts back after)
        const QLocale saved;
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        const auto restore = qScopeGuard([&] { QLocale::setDefault(saved); });
        Book b;
        b.noDefaultFormats();
        for (int i = 0; i < 5; ++i) b.globals(font(QStringLiteral("Arial"), 10));
        b.globals(font(QStringLiteral("Courier New"), 12.5, 700, true, true, 2, 10, 1));
        b.globals(format(164, QStringLiteral("0.000")) + format(165, QStringLiteral("#,##0 \"units\"")));
        // the 16 formats a workbook starts with: the first has format 9 and the 16th format 10, so that the exchange can be seen
        XfSpec first;
        first.style = true;
        first.format = 9;
        b.globals(xf(first));
        XfSpec styleXf;
        styleXf.style = true;
        for (int i = 1; i < 15; ++i) b.globals(xf(styleXf));
        XfSpec def;
        def.format = 10;
        b.globals(xf(def));
        XfSpec one;   // place 16: font 6 (the file's seventh), the file's own format, centered at the top, wrapped, turned, indented
        one.font = 6;
        one.format = 164;
        one.halign = 2;
        one.valign = 0;
        one.wrap = true;
        one.rotation = 90;
        one.indent = 2;
        one.shrink = true;
        one.borders[0] = 1;
        one.borders[2] = 6;
        one.borderColors[0] = 10;
        one.borderColors[2] = 12;
        one.pattern = 1;
        one.fore = 13;
        one.back = 65;
        b.globals(xf(one));
        XfSpec two;
        two.format = 14;
        two.font = 5;
        b.globals(xf(two));
        b.globals(palette({0x112233, 0xAABBCC}));
        b.sheet(QStringLiteral("S"), number(0, 0, 1, 15) + number(0, 1, 1, 0) + number(0, 2, 1, 16) + number(0, 3, 1, 17));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        const Styles &st = wb.styles();
        QCOMPARE(st.formats.size(), 18);
        QCOMPARE(int(st.numFmtId(0)), 10);    // the 16th of the file
        QCOMPARE(int(st.numFmtId(15)), 9);    // the first of the file
        QCOMPARE(int(st.numFmtId(1)), 0);
        QCOMPARE(st.formatCode(16), QStringLiteral("0.000"));
        QCOMPARE(st.formatCode(17), QStringLiteral("m/d/yyyy"));
        QCOMPARE(st.numFmts.value(165), QStringLiteral("#,##0 \"units\""));
        const FontSpec &f = st.font(st.format(16).font);
        QCOMPARE(f.name, QStringLiteral("Courier New"));
        QCOMPARE(f.size, 12.5);
        QVERIFY(f.bold && f.italic && f.strike);
        QVERIFY(f.underline == Underline::Double);
        QCOMPARE(int(f.vertAlign), 1);
        QCOMPARE(int(f.color.index), 10);
        QCOMPARE(st.font(st.format(17).font).name, QStringLiteral("Arial"));   // the file's sixth font (number 5) is the fifth that was read
        const CellFormat &cf = st.format(16);
        QVERIFY(cf.horizontal == HAlign::Center);
        QVERIFY(cf.vertical == VAlign::Top);
        QVERIFY(cf.wrap && cf.shrink);
        QCOMPARE(int(cf.rotation), 90);
        QCOMPARE(int(cf.indent), 2);
        const BorderSpec &bd = st.border(cf.border);
        QVERIFY(bd.left.style == BorderStyle::Thin);
        QVERIFY(bd.top.style == BorderStyle::Double);
        QVERIFY(bd.right.style == BorderStyle::None);
        QCOMPARE(int(bd.left.color.index), 10);
        QCOMPARE(int(bd.top.color.index), 12);
        // (the first two fills are the two every file starts with: none, and the pattern of gray 125)
        QVERIFY(st.fills.size() >= 3 && st.fills[0].pattern == PatternKind::None && st.fills[1].pattern == PatternKind::Gray125);
        const FillSpec &fill = st.fill(cf.fill);
        QVERIFY(fill.pattern == PatternKind::Solid);
        QCOMPARE(int(fill.fg.index), 13);
        QVERIFY(st.fill(st.format(17).fill).pattern == PatternKind::None);
        QVERIFY(st.border(st.format(17).border).left.style == BorderStyle::None);
        // the palette: the places from 8 are the file's, the others the usual
        ColorSpec c8;
        c8.kind = ColorSpec::Kind::Indexed;
        c8.index = 8;
        QCOMPARE(st.resolve(c8, 0), quint32(0x112233));
        c8.index = 9;
        QCOMPARE(st.resolve(c8, 0), quint32(0xAABBCC));
        c8.index = 10;
        QCOMPARE(st.resolve(c8, 0), Styles::defaultIndexed(10));
        c8.index = 2;
        QCOMPARE(st.resolve(c8, 0), quint32(0xFF0000));
        // cells carry the places as exchanged
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(int(sheettest::at(s, QStringLiteral("A1"))->style), 0);
        QCOMPARE(int(sheettest::at(s, QStringLiteral("B1"))->style), 15);
        QCOMPARE(int(sheettest::at(s, QStringLiteral("C1"))->style), 16);
    }

    // The named cell styles are kept (with the format that holds each one's look, and the style a cell format follows), and so is whether a cell is locked and whether a sheet is
    // protected: what a workbook saved as .xlsx needs to keep them.
    void namedStylesLockedCellsAndProtectedSheetsAreKept()
    {
        Book b;
        XfSpec comma;
        comma.style = true;
        comma.format = 4;
        XfSpec cell;
        cell.parent = 16;
        cell.format = 4;
        XfSpec heading;
        heading.style = true;
        heading.font = 1;
        XfSpec headed;
        headed.parent = 18;
        XfSpec open;
        open.locked = false;
        b.globals(xf(comma) + xf(cell) + xf(heading) + xf(headed) + xf(open));   // 16 to 20
        b.globals(styleBuiltin(0, 0) + styleBuiltin(16, 3) + styleNamed(18, QStringLiteral("Heading 4")));
        b.sheet(QStringLiteral("Locked"), protect(true) + number(0, 0, 1, 17)).sheet(QStringLiteral("Free"), number(0, 0, 1, 20));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        const Styles &st = wb.styles();
        QCOMPARE(st.namedStyles.size(), 3);
        QCOMPARE(st.namedStyles[0].name, QStringLiteral("Normal"));
        QCOMPARE(int(st.namedStyles[0].builtin), 0);
        QCOMPARE(int(st.namedStyles[0].format), 15);    // (the file's first cell format is the 16th place here)
        QCOMPARE(st.namedStyles[1].name, QStringLiteral("Comma"));
        QCOMPARE(int(st.namedStyles[1].builtin), 3);
        QCOMPARE(int(st.namedStyles[1].format), 16);
        QCOMPARE(st.namedStyles[2].name, QStringLiteral("Heading 4"));
        QCOMPARE(int(st.namedStyles[2].builtin), -1);
        QCOMPARE(int(st.namedStyles[2].format), 18);
        QVERIFY(st.format(16).isStyle && st.format(18).isStyle && st.format(15).isStyle);
        QVERIFY(!st.format(17).isStyle && !st.format(0).isStyle);
        QCOMPARE(st.format(17).parent, quint32(16));
        QCOMPARE(st.format(19).parent, quint32(18));
        QCOMPARE(st.format(0).parent, quint32(15));      // (the default cell format follows the file's first, which is at place 15)
        QCOMPARE(st.format(16).parent, CellFormat::kNoParent);
        QVERIFY(st.format(17).locked);
        QVERIFY(!st.format(20).locked);
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY(s.isProtected);
        QVERIFY(wb.readSheet(1, &s));
        QVERIFY(!s.isProtected);
        // BIFF5 keeps the name of a style in a byte of length
        Book five(5);
        five.globals(xf5(comma) + styleBuiltin(16, 4) + styleNamed(16, QStringLiteral("My style"), 5));
        five.sheet(QStringLiteral("S"), QByteArray());
        Workbook w5;
        QVERIFY2(openBook(five, &w5, &why), qPrintable(why));
        QCOMPARE(w5.styles().namedStyles.size(), 2);
        QCOMPARE(w5.styles().namedStyles[0].name, QStringLiteral("Currency"));
        QCOMPARE(w5.styles().namedStyles[1].name, QStringLiteral("My style"));
        QCOMPARE(int(w5.styles().namedStyles[1].builtin), -1);
    }

    // What the file says about the shape of a sheet: widths and hidden columns, row heights and hidden rows, the defaults, merged ranges, and how the sheet was left on
    // the screen (frozen panes, zoom, the cell it was left on).
    void theLayoutOfASheetIsRead()
    {
        QByteArray cells = dimensions(10, 5) + defColWidth(10) + defaultRowHeight(0, 255);
        cells += colinfo(1, 2, 3072, 0, 0x02) + colinfo(4, 4, 2560, 16, 0x01);
        cells += rowRec(3, 400, 0x40) + rowRec(5, 255, 0x20) + rowRec(6, 255, 0x80, 17) + rowRec(8, 255, 0) + rowRec(9, 8192, 0x40);
        cells += number(0, 0, 1);
        cells += mergedCells({{0, 0, 0, 2}, {3, 5, 1, 1}, {8, 8, 2, 2}});   // (the last is one cell, which merges nothing)
        cells += window2(0x02 | 0x04 | 0x08 | 0x10 | 0x200, 2, 1) + pane(2, 3, 5, 4, 0) + scl(3, 2) + selection(3, 1, 1) + selection(0, 7, 8);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY(s.error.isEmpty());
        QCOMPARE(s.dimension.valid, true);
        QCOMPARE(rangeName(s.dimension), QStringLiteral("A1:E10"));
        QCOMPARE(s.format.baseColWidth, 10);
        QCOMPARE(s.format.defaultRowHeight, 12.75);
        QCOMPARE(s.columns.size(), 2);
        QCOMPARE(s.columns[0].first, quint32(1));
        QCOMPARE(s.columns[0].last, quint32(2));
        QCOMPARE(s.columns[0].width, 12.0);
        QVERIFY(s.columns[0].customWidth);
        QVERIFY(!s.columns[0].hidden);
        QVERIFY(s.columns[1].hidden);
        QCOMPARE(s.columns[1].style, quint32(16));
        auto row = [&](int r) -> const RowSpec * {
            for (const RowSpec &spec : s.rowSpecs)
                if (spec.row == quint32(r)) return &spec;
            return nullptr;
        };
        QVERIFY(row(3) && row(3)->height == 20.0 && row(3)->customHeight && !row(3)->hidden);
        QVERIFY(row(5) && row(5)->hidden);
        QVERIFY(row(6) && row(6)->customFormat && row(6)->style == 17);
        QVERIFY(!row(8));   // a row as the default is no row of its own
        QVERIFY(row(9) && row(9)->height == 409.5);   // (no row is taller than the XML form allows, 409.5 points; the old form could say a little more)
        QCOMPARE(s.mergeCount, qint64(3));
        QCOMPARE(s.merges.size(), 2);
        QCOMPARE(rangeName(s.merges[0]), QStringLiteral("A1:C1"));
        QCOMPARE(rangeName(s.merges[1]), QStringLiteral("B4:B6"));
        QVERIFY(s.view.frozen);
        QCOMPARE(s.view.frozenCols, quint32(2));
        QCOMPARE(s.view.frozenRows, quint32(3));
        QCOMPARE(s.view.paneRow, quint32(5));
        QCOMPARE(s.view.paneCol, quint32(4));
        QCOMPARE(s.view.topRow, quint32(2));
        QCOMPARE(s.view.leftCol, quint32(1));
        QCOMPARE(s.view.zoom, 150);
        QVERIFY(s.view.showGridLines && s.view.showHeadings && s.view.showZeros && s.view.tabSelected);
        QVERIFY(!s.view.rightToLeft);
        QCOMPARE(s.view.activeRow, quint32(7));    // (the selection of the pane the sheet was left in)
        QCOMPARE(s.view.activeCol, quint32(8));
        // a split that is not frozen is not kept; no grid lines, no zero, from right to left
        Book c;
        c.sheet(QStringLiteral("S"), window2(0x04 | 0x40) + pane(100, 200, 0, 0, 3));
        Workbook wc;
        QVERIFY(openBook(c, &wc));
        QVERIFY(wc.readSheet(0, &s));
        QVERIFY(!s.view.frozen);
        QVERIFY(!s.view.showGridLines && !s.view.showZeros && s.view.rightToLeft);
        QCOMPARE(s.view.zoom, 100);
    }

    // BIFF5: text in the workbook's code page, 14-bit rows, the format records of its own, and sheets listed with their type in one word.
    void theFormOfBiff5IsRead()
    {
        Book b(5);
        b.codepage(1251);
        b.globals(format(164, QStringLiteral("0.0\"x\""), 5));
        QByteArray cells = dimensions(3, 3, 5);
        cells += rec(0x0204, W().u16(0).u16(0).u16(15).u16(6).u8(0xCF).u8(0xF0).u8(0xE8).u8(0xE2).u8(0xE5).u8(0xF2));   // a word of Cyrillic in code page 1251
        cells += label(1, 0, QStringLiteral("plain"), 15, 5);
        cells += formulaNumber(2, 0, tRef(16383, 3, true, true, 5) + tInt(1) + tOp(0x03), 7);
        cells += number(2, 1, 4.5, 16);
        b.sheet(QStringLiteral("Book1"), cells);
        b.sheet(QStringLiteral("Chart1"), QByteArray(), 0, 2);
        XfSpec fmt;
        fmt.format = 164;
        fmt.pattern = 1;
        fmt.fore = 22;
        fmt.borders[0] = 2;    // left medium
        fmt.borders[1] = 5;    // right thick
        fmt.borders[2] = 1;    // top thin
        fmt.borders[3] = 6;    // bottom double
        fmt.borderColors[0] = 10;
        fmt.borderColors[1] = 11;
        fmt.borderColors[2] = 12;
        fmt.borderColors[3] = 13;
        b.globals(xf5(fmt));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QCOMPARE(wb.info().sheets.size(), 2);
        QVERIFY(wb.info().sheets[1].kind == SheetKind::Chartsheet);
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QString(QStringLiteral("i:")) + QString::fromUtf16(u"Привет"));
        QCOMPARE(shown(wb, s, QStringLiteral("A2")), QStringLiteral("i:plain"));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A3"))), QStringLiteral("D16384+1"));
        QCOMPARE(wb.styles().formatCode(16), QStringLiteral("0.0\"x\""));
        QCOMPARE(rangeName(s.dimension), QStringLiteral("A1:C3"));
        // the fill and the borders, where the form of BIFF5 keeps them (laid out from files written by the programs of the time)
        const CellFormat &cf = wb.styles().format(16);
        QVERIFY(wb.styles().fill(cf.fill).pattern == PatternKind::Solid);
        QCOMPARE(int(wb.styles().fill(cf.fill).fg.index), 22);
        const BorderSpec &bd = wb.styles().border(cf.border);
        QVERIFY(bd.left.style == BorderStyle::Medium && bd.right.style == BorderStyle::Thick && bd.top.style == BorderStyle::Thin && bd.bottom.style == BorderStyle::Double);
        QCOMPARE(int(bd.left.color.index), 10);
        QCOMPARE(int(bd.right.color.index), 11);
        QCOMPARE(int(bd.top.color.index), 12);
        QCOMPARE(int(bd.bottom.color.index), 13);
    }

    // BIFF3 and BIFF4 keep a workbook of one sheet as one stream with no container: the start of the stream is the start of the sheet, the formats are numbered by their order,
    // the fonts and cell formats have forms of their own, and a formula's header has no chain.
    void theFormsOfBiff3AndBiff4AreRead()
    {
        for (int version : {3, 4}) {
            const quint16 bofId = version == 3 ? 0x0209 : 0x0409;
            QByteArray stream = rec(bofId, W().u16(0).u16(0x10).u16(0x1234).u16(0x07C9));
            stream += rec(0x0042, W().u16(32769));
            // a font: the height, the flags, the color, and the name
            stream += rec(0x0231, W().u16(240).u16(0x01).u16(0x7FFF).str5(QStringLiteral("Courier"), 1));
            // the formats come in order from 0: General, 0, then the one the cell uses (BIFF4 has two words in front of the text)
            auto fmt = [&](const QString &code) { return version == 3 ? rec(0x001E, W().str5(code, 1)) : rec(0x041E, W().u16(0).str5(code, 1)); };
            stream += fmt(QStringLiteral("General")) + fmt(QStringLiteral("0")) + fmt(QStringLiteral("0.00 \\x"));
            // the cell formats: 12 bytes (the font, the format, the type, the alignment, the fill with colors of 5 bits, and the borders); the 16th is the default
            auto cellFormat = [&](int font, int format, bool style, int align, quint32 borders) {
                return rec(version == 3 ? 0x0243 : 0x0443, W().u8(font).u8(format).u16(style ? 0xFFF5 : 0x0001).u8(align).u8(0).u16(0x0040 | (7 << 6)).u32(borders));
            };
            for (int i = 0; i < 15; ++i) stream += cellFormat(0, 0, true, 0, 0);
            stream += cellFormat(0, 0, false, 0, 0);                                             // 15: the default
            stream += cellFormat(0, 2, false, 0x2A, 1 | (2 << 8) | (5u << 16) | (6u << 24));    // 16: the format 2, centered (2), wrapped, and the sides top thin, left medium, bottom thick, right double
            stream += rec(0x0200, W().u16(0).u16(4).u16(0).u16(3).u16(0));
            stream += rec(0x0204, W().u16(0).u16(0).u16(15).u16(5).raw("Hello"));
            stream += rec(0x0203, W().u16(0).u16(1).u16(16).f64(3.25));
            stream += rec(0x027E, W().u16(1).u16(0).u16(15).u32((12u << 2) | 2));
            stream += rec(0x0201, W().u16(1).u16(1).u16(16));
            // =A2*2 with the stored result 99: 18 bytes and then the tokens
            const QByteArray tokens = tRef(1, 0, true, true, 5) + tInt(2) + tOp(0x05);
            stream += rec(version == 3 ? 0x0206 : 0x0406, W().u16(2).u16(0).u16(15).f64(99).u16(0).u16(int(tokens.size())).raw(tokens));
            stream += rec(0x0208, W().u16(0).u16(0).u16(3).u16(300).u16(0).u16(0x100).u16(0x0F00 >> 8 << 8).u16(15));
            stream += rec(0x000A);
            Workbook wb;
            QString why;
            QVERIFY2(wb.openBinary(stream, &why), qPrintable(why));
            QVERIFY(wb.isBinary());
            QCOMPARE(wb.info().sheets.size(), 1);
            Sheet s;
            QVERIFY(wb.readSheet(0, &s));
            QVERIFY2(s.error.isEmpty(), qPrintable(s.error));
            QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("i:Hello"));
            QCOMPARE(shown(wb, s, QStringLiteral("B1")), QStringLiteral("n:3.25"));
            QCOMPARE(shown(wb, s, QStringLiteral("A2")), QStringLiteral("n:12"));
            QCOMPARE(shown(wb, s, QStringLiteral("A3")), QStringLiteral("n:99"));
            QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A3"))), QStringLiteral("A2*2"));
            QCOMPARE(int(sheettest::at(s, QStringLiteral("B1"))->style), 16);
            QCOMPARE(int(sheettest::at(s, QStringLiteral("A1"))->style), 0);
            QCOMPARE(wb.styles().formatCode(16), QStringLiteral("0.00 \\x"));
            const CellFormat &cf = wb.styles().format(16);
            QVERIFY(cf.horizontal == HAlign::Center);
            QVERIFY(cf.wrap);
            QVERIFY(cf.vertical == VAlign::Bottom);
            const BorderSpec &bd = wb.styles().border(cf.border);
            QVERIFY(bd.top.style == BorderStyle::Thin && bd.left.style == BorderStyle::Medium && bd.bottom.style == BorderStyle::Thick && bd.right.style == BorderStyle::Double);
            QCOMPARE(wb.styles().font(0).name, QStringLiteral("Courier"));
            QVERIFY(wb.styles().font(0).bold);
            QCOMPARE(wb.styles().font(0).size, 12.0);
            QCOMPARE(rangeName(s.dimension), QStringLiteral("A1:C4"));
        }
        // a stream of the form before BIFF3 is refused, and so is one that is not a worksheet
        Workbook wb;
        QString why;
        QVERIFY(!wb.openBinary(rec(0x0009, W().u16(0).u16(0x10)) + rec(0x000A), &why));
        QVERIFY(!wb.openBinary(rec(0x0409, W().u16(0).u16(0x20)) + rec(0x000A), &why));
    }

    // Text in a BIFF5 formula is in the workbook's code page, and the formula is turned into text after the workbook has been opened and the stack it was opened on is long gone:
    // the way to the code page must not be a reference to anything the opening held.
    void biff5TextInAFormulaIsInTheCodePageOfTheWorkbook()
    {
        Book b(5);
        b.codepage(1251);
        // ="Привет", the bytes in code page 1251
        const QByteArray tokens = W().u8(0x17).u8(6).raw(QByteArray("\xCF\xF0\xE8\xE2\xE5\xF2", 6)).bytes();
        b.sheet(QStringLiteral("S"), formulaNumber(0, 0, tokens, 0));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        scrubTheStack();
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QString(QStringLiteral("\"")) + QString::fromUtf16(u"\u041F\u0440\u0438\u0432\u0435\u0442") + QStringLiteral("\""));
    }

    // A supporting book whose address is one space (not used) or one NUL (the same sheet) is not another workbook: the books after it are numbered as if it were not there.
    void aBookMarkedUnusedOrSameSheetIsNotCountedAsAnExternalWorkbook()
    {
        W unused, sameSheet;
        unused.u16(1).u16(1).u8(0).raw(" ").str8(QStringLiteral(" "), 2);
        sameSheet.u16(0).u16(1).u8(0).u8(0);
        Book b;
        b.after(supbookInternal(1) + rec(0x01AE, unused) + rec(0x01AE, sameSheet) + supbookExternal(QString(QChar(1)) + QStringLiteral("\x01C") + QStringLiteral("Costs.xlsx"), {QStringLiteral("Q1")})
                + externSheet({{3, 0, 0}}));
        b.sheet(QStringLiteral("S"), formulaNumber(0, 0, tRef3d(0, 0, 0), 0));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("'[1]Q1'!A1"));
    }

    // The address of a link is read as the format allows: the first code is optional, a book's name may be in brackets (with a sheet after it, which is not part of the address), and an address
    // relative to a folder of the program that made the file is kept as a relative path.
    void aLinksAddressIsReadInEveryFormTheFormatAllows()
    {
        const QChar c1(1), c3(3), c5(5), c6(6), c7(7), c8(8);
        QCOMPARE(xlsDecodeLinkAddress(QString(c1) + c1 + QLatin1Char('C') + QStringLiteral("[data") + c3 + QStringLiteral("Costs.xlsx]Sheet1")), QStringLiteral("C:\\data\\Costs.xlsx"));
        QCOMPARE(xlsDecodeLinkAddress(QString(c1) + c1 + QLatin1Char('C') + QStringLiteral("data") + c3 + QStringLiteral("[Costs.xlsx]Sheet1")), QStringLiteral("C:\\data\\Costs.xlsx"));
        QCOMPARE(xlsDecodeLinkAddress(QStringLiteral("Costs.xlsx")), QStringLiteral("Costs.xlsx"));
        QCOMPARE(xlsDecodeLinkAddress(QStringLiteral("[Costs.xlsx]Sheet1")), QStringLiteral("Costs.xlsx"));
        QCOMPARE(xlsDecodeLinkAddress(QStringLiteral("data") + c3 + QStringLiteral("Costs.xlsx")), QStringLiteral("data\\Costs.xlsx"));
        for (const QChar folder : {c6, c7, c8}) QCOMPARE(xlsDecodeLinkAddress(QString(c1) + folder + QStringLiteral("data") + c3 + QStringLiteral("Costs.xlsx")), QStringLiteral("data\\Costs.xlsx"));
        const QString web = QStringLiteral("http://h.example/Costs.xlsx");
        QCOMPARE(xlsDecodeLinkAddress(QString(c1) + c5 + QChar(int(web.size())) + web), web);
        const QString bracketed = QLatin1Char('[') + web + QLatin1Char(']') + QStringLiteral("Sheet1");
        QCOMPARE(xlsDecodeLinkAddress(QString(c1) + c5 + QChar(int(bracketed.size())) + bracketed), web);
        QVERIFY(xlsDecodeLinkAddress(QString()).isEmpty());
        QVERIFY(xlsDecodeLinkAddress(QString(QChar(2)) + QStringLiteral("x") + QChar(0x10)).isEmpty());
    }

    // The lists of external sheets, supporting books, and external names are records that go on in the records after them when they are long, as the string table does.
    void listsOfExternalSheetsMayContinue()
    {
        // 2,000 entries of the list of sheets that formulas name, the first 8,222 bytes in the record and the rest in a CONTINUE record; entry 1,500 is the one that names the second sheet
        W data;
        data.u16(2000);
        for (int i = 0; i < 2000; ++i) data.u16(0).u16(i == 1500 ? 1 : 0).u16(i == 1500 ? 1 : 0);
        const QByteArray all = data.bytes();
        const QByteArray list = rec(0x0017, all.left(8220)) + rec(0x003C, all.mid(8220));
        QByteArray cells = formulaNumber(0, 0, tRef3d(1500, 0, 0), 0) + formulaNumber(1, 0, tRef3d(1999, 0, 0), 0) + formulaNumber(2, 0, tRef3d(0, 0, 0), 0);
        Book b;
        b.after(supbookInternal(2) + list);
        b.sheet(QStringLiteral("One"), cells).sheet(QStringLiteral("Two"), QByteArray());
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("Two!A1"));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A2"))), QStringLiteral("One!A1"));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A3"))), QStringLiteral("One!A1"));
        // a supporting book whose sheet names (and a name of it) go on in a record after
        QStringList names;
        for (int i = 0; i < 400; ++i) names << QStringLiteral("Sheet number %1").arg(i);
        W book;
        book.u16(int(names.size())).u16(9).u8(0).raw("other.xls");
        qsizetype cutAt = 0;
        for (int i = 0; i < names.size(); ++i) {
            if (i == 250) cutAt = book.bytes().size() + 3 + 4;   // (inside the characters of a name: the next record begins with the byte of flags of the rest)
            book.str8(names[i], 2);
        }
        const QByteArray bookBytes = book.bytes();
        const QByteArray supbook = rec(0x01AE, bookBytes.left(cutAt)) + rec(0x003C, QByteArray(1, '\0') + bookBytes.mid(cutAt));
        W twoLists;
        twoLists.u16(2).u16(0).u16(0).u16(0).u16(1).u16(399).u16(399);
        Book c;
        c.after(supbookInternal(1) + supbook + rec(0x0017, twoLists.bytes()));
        c.sheet(QStringLiteral("S"), formulaNumber(0, 0, tRef3d(1, 4, 4), 0));
        Workbook wc;
        QVERIFY2(openBook(c, &wc, &why), qPrintable(why));
        QVERIFY(wc.readSheet(0, &s));
        QCOMPARE(s.formulaText(*sheettest::at(s, QStringLiteral("A1"))), QStringLiteral("'[1]Sheet number 399'!E5"));
    }

    // A file larger than the limit is refused with the plain words other formats use, before any of it is read: from a path, and from bytes.
    void aFileLargerThanTheLimitIsRefusedBeforeItIsRead()
    {
        const QByteArray file = Book().sheet(QStringLiteral("S"), number(0, 0, 1)).file();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("big.xls"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(file);
        }
        Limits limits;
        limits.fileBytes = file.size();
        Workbook wb;
        QString why;
        QVERIFY2(wb.openFile(path, &why, limits), qPrintable(why));
        QVERIFY2(wb.openBinary(file, &why, limits), qPrintable(why));
        limits.fileBytes = file.size() - 1;
        QVERIFY(!wb.openFile(path, &why, limits));
        QVERIFY2(why.contains(QLatin1String("larger than")), qPrintable(why));
        QVERIFY(!wb.openBinary(file, &why, limits));
        QVERIFY2(why.contains(QLatin1String("larger than")), qPrintable(why));
        // a bare stream too, and a file of nothing but zeros that is longer than the limit (it is not read to find that out)
        const QByteArray stream = Book().sheet(QStringLiteral("S"), number(0, 0, 1)).stream();
        limits.fileBytes = stream.size() - 1;
        QVERIFY(!wb.openBinary(stream, &why, limits));
        QVERIFY2(why.contains(QLatin1String("larger than")), qPrintable(why));
        const QString zeros = dir.filePath(QStringLiteral("zeros.xls"));
        {
            QFile f(zeros);
            QVERIFY(f.open(QIODevice::WriteOnly));
            QVERIFY(f.resize(limits.fileBytes + 10));
        }
        QVERIFY(!wb.openFile(zeros, &why, limits));
        QVERIFY2(why.contains(QLatin1String("larger than")), qPrintable(why));
        // and the limit is what the apps open for every kind
        QCOMPARE(Limits().fileBytes, kMaxOpenFileBytes);
    }

    // A macro project in the file is told about the same way whether the file is opened from a path or from bytes, for each place the project may be kept.
    void macrosAreFoundWhicheverWayTheFileIsOpened()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QList<QStringList> kinds = {{}, {QStringLiteral("_VBA_PROJECT_CUR/VBA/dir")}, {QStringLiteral("_VBA_PROJECT_CUR/VBA/_VBA_PROJECT")}, {QStringLiteral("VBA/dir")},
                                          {QStringLiteral("VBA/_VBA_PROJECT")}, {QStringLiteral("Pictures/other")}};
        const QList<bool> expected = {false, true, true, true, true, false};
        for (int i = 0; i < kinds.size(); ++i) {
            Book b;
            b.sheet(QStringLiteral("S"), number(0, 0, 1));
            const QByteArray file = b.file(kinds[i]);
            const QString path = dir.filePath(QStringLiteral("m%1.xls").arg(i));
            {
                QFile f(path);
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(file);
            }
            Workbook fromPath, fromBytes;
            QString why;
            QVERIFY2(fromPath.openFile(path, &why), qPrintable(why));
            QVERIFY2(fromBytes.openBinary(file, &why), qPrintable(why));
            // (a project in the storage that is kept is "macros"; one a copy does not carry, at the root, is told as macros that are not kept)
            const auto told = [](const Workbook &w) { return !w.skippedFeatures().filter(QStringLiteral("macros")).isEmpty(); };
            QCOMPARE(told(fromPath), expected[i]);
            QCOMPARE(told(fromBytes), expected[i]);
            QCOMPARE(fromPath.skippedFeatures().contains(QStringLiteral("macros")), i == 1 || i == 2);
            QCOMPARE(fromBytes.skippedFeatures().contains(QStringLiteral("macros")), i == 1 || i == 2);
        }
    }

    // A web page or text that has an .xls name is opened as what it is (the page's tables are the sheets, the text's lines are the rows); a spreadsheet written as plain XML is said to be what it is,
    // in plain words, and that this program cannot open that kind; a file of bytes that is none of these gets the general refusal.
    void aWebPageOrTextNamedXlsOpensAsWhatItIs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto open = [&](const QByteArray &bytes, Workbook *wb, const QString &name = QStringLiteral("f.xls")) {
            const QString path = dir.filePath(name);
            QFile f(path);
            f.open(QIODevice::WriteOnly | QIODevice::Truncate);
            f.write(bytes);
            f.close();
            QString why;
            return wb->openFile(path, &why) ? QStringLiteral("opened") : why;
        };
        Workbook page;
        QCOMPARE(open("<html><head><title>x</title></head><body><table><tr><td>1</td></tr></table></body></html>", &page), QStringLiteral("opened"));
        QCOMPARE(int(page.info().sheets.size()), 1);
        Workbook upper;
        QCOMPARE(open("\n  <!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.01//EN\"><HTML><BODY><TABLE><TR><TD>a</TD></TR></TABLE></BODY></HTML>", &upper, QStringLiteral("g.XLS")), QStringLiteral("opened"));
        Workbook none;
        const QString noTable = open("<html><body><p>No table here</p></body></html>", &none);
        QVERIFY2(noTable.contains(QStringLiteral("no table")), qPrintable(noTable));
        Workbook xmlBook;
        const QString xml = open("<?xml version=\"1.0\"?>\n<?mso-application progid=\"Excel.Sheet\"?>\n<Workbook xmlns=\"urn:schemas-x:office:spreadsheet\"><Worksheet/></Workbook>", &xmlBook);
        QVERIFY2(xml.contains(QLatin1String("written as plain text")) && xml.contains(QLatin1String("can't open")), qPrintable(xml));
        for (const QString &word : {QStringLiteral("Excel"), QStringLiteral("Microsoft")}) QVERIFY(!xml.contains(word));
        // text: its lines are the rows, its tabs or commas split them
        Workbook text;
        QCOMPARE(open("name,qty\nApples,3\nPears,4\n", &text), QStringLiteral("opened"));
        QCOMPARE(int(text.info().sheets.size()), 1);
        Workbook single;
        QCOMPARE(open("AMTMIS 10 11 12", &single), QStringLiteral("opened"));
        // bytes that are no text are refused, and so is the same text with the name of a package
        Workbook binary;
        const QString refused = open(QByteArray("\x13\x37random bytes that no program here knows \x00\x01\x02"), &binary);
        QVERIFY(refused != QLatin1String("opened"));
        Workbook named;
        QVERIFY(open("name,qty\nApples,3\n", &named, QStringLiteral("h.xlsx")) != QLatin1String("opened"));
    }

    // The refusal names the ending the file really has (a web page named .xlsx or .xlsb is not "saved with an .xls name"), and a spreadsheet written as XML is refused alike in UTF-8 and in
    // UTF-16 (either byte order); a web page in UTF-16 opens as a page, as one in UTF-8 does.
    void aRefusedTextNamesItsEndingAndAnyLetterSizeIsAlike()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto open = [&](const QByteArray &bytes, const QString &name) {
            const QString path = dir.filePath(name);
            QFile f(path);
            f.open(QIODevice::WriteOnly | QIODevice::Truncate);
            f.write(bytes);
            f.close();
            Workbook wb;
            QString why;
            return wb.openFile(path, &why) ? QStringLiteral("opened") : why;
        };
        auto utf16 = [](const QString &text, bool little) {
            QByteArray out = little ? QByteArray("\xFF\xFE", 2) : QByteArray("\xFE\xFF", 2);
            for (const QChar c : text) {
                out += char(little ? c.unicode() & 0xFF : c.unicode() >> 8);
                out += char(little ? c.unicode() >> 8 : c.unicode() & 0xFF);
            }
            return out;
        };
        const QString page = QStringLiteral("<html><body><table><tr><td>a</td></tr></table></body></html>");
        for (const QString &ending : {QStringLiteral("xlsx"), QStringLiteral("xlsb")}) {
            const QString why = open(page.toUtf8(), QStringLiteral("p.") + ending);
            QVERIFY2(why.contains(QLatin1String("web page")) && why.contains(QStringLiteral(".%1 name").arg(ending)) && !why.contains(QLatin1String(".xls name")), qPrintable(why));
        }
        const QString book = QStringLiteral("<?xml version=\"1.0\"?>\n<?mso-application progid=\"Excel.Sheet\"?>\n<Workbook xmlns=\"urn:schemas-x:office:spreadsheet\"><Worksheet/></Workbook>");
        const QString inUtf8 = open(book.toUtf8(), QStringLiteral("x8.xls"));
        QVERIFY2(inUtf8.contains(QLatin1String("written as plain text")), qPrintable(inUtf8));
        QCOMPARE(open(utf16(book, true), QStringLiteral("xl.xls")), inUtf8);
        QCOMPARE(open(utf16(book, false), QStringLiteral("xb.xls")), inUtf8);
        QCOMPARE(open(utf16(page, true), QStringLiteral("pl.xls")), QStringLiteral("opened"));
        QCOMPARE(open(utf16(page, false), QStringLiteral("pb.xls")), QStringLiteral("opened"));
    }

    // A web page with more rows or cells than a page may have is refused in words that say so (not "no table"), under any of the page names, before the parser runs; tables nested too deep are read as their words.
    void aHostileWebPageIsRefusedInWordsThatSayWhatIsWrong()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto open = [&](const QByteArray &bytes, const QString &name) {
            const QString path = dir.filePath(name);
            QFile f(path);
            f.open(QIODevice::WriteOnly | QIODevice::Truncate);
            f.write(bytes);
            f.close();
            Workbook wb;
            QString why;
            return wb.openFile(path, &why) ? QStringLiteral("opened") : why;
        };
        QByteArray deep = "<html><body>";
        for (int i = 0; i < jp::office::wml::kMostHtmlTableDepth + 1; ++i) deep += "<table><tr><td>word" + QByteArray::number(i) + "end ";
        deep += "x";
        for (int i = 0; i < jp::office::wml::kMostHtmlTableDepth + 1; ++i) deep += "</td></tr></table>";
        deep += "</body></html>";
        // (tables nested past the limit are read as their words: the page opens)
        for (const QString &name : {QStringLiteral("d.xls"), QStringLiteral("d.html")}) {
            const QString why = open(deep, name);
            QVERIFY2(why == QLatin1String("opened"), qPrintable(name + ": " + why));
            // (and every word of every level, the deepest too, is in the sheet: nothing is lost with the nesting)
            Workbook wb;
            QString problem;
            Sheet sheet;
            QVERIFY2(wb.openFile(dir.filePath(name), &problem) && wb.readSheet(0, &sheet), qPrintable(problem));
            QString all;
            for (int r = 1; r <= 40; ++r)
                for (const char col : {'A', 'B', 'C', 'D'}) all += shown(wb, sheet, QStringLiteral("%1%2").arg(QLatin1Char(col)).arg(r)) + QLatin1Char(' ');
            for (int i = 0; i <= jp::office::wml::kMostHtmlTableDepth; ++i) QVERIFY2(all.contains(QStringLiteral("word%1end").arg(i)), qPrintable(name + QStringLiteral(" lost word%1: ").arg(i) + all.left(300)));
            QVERIFY2(all.contains(QLatin1Char('x')), qPrintable(all.left(300)));   // (the deepest cell's own word)
        }
        QByteArray wide = "<html><body><table>";
        for (int r = 0; r <= jp::office::wml::kMostHtmlRows; ++r) wide += "<tr>";
        const QString many = open(wide, QStringLiteral("w.xls"));
        QVERIFY2(many.contains(QLatin1String("too many")) && !many.contains(QLatin1String("no table")), qPrintable(many));
    }

    // The double-byte code pages are read by the system's own converter (Windows', CoreFoundation's, or iconv), so that no platform depends on how Qt was built; Qt's, where Qt has
    // one, says the same. A sample of each is decoded here, on every platform the tests run on.
    void doubleBytePagesAreTheSystemsToConvert()
    {
        struct Sample {
            int page;
            QByteArray bytes;
            QString text;
        };
        const QList<Sample> samples = {
            {932, QByteArray::fromHex("93fa967b8ceab1"), QString::fromUtf16(u"\u65E5\u672C\u8A9E\uFF71")},
            {936, QByteArray::fromHex("d6d0cec4"), QString::fromUtf16(u"\u4E2D\u6587")},
            {949, QByteArray::fromHex("c7d1b1b9beee"), QString::fromUtf16(u"\uD55C\uAD6D\uC5B4")},
            {950, QByteArray::fromHex("a4a4a4e5"), QString::fromUtf16(u"\u4E2D\u6587")},
            {1361, QByteArray::fromHex("d0658a82b4e1"), QString::fromUtf16(u"\uD55C\uAD6D\uC5B4")},
        };
        for (const Sample &sample : samples) {
            QVERIFY2(xlsCanConvert(sample.page, CodePageBackend::System), qPrintable(QStringLiteral("the system converts page %1").arg(sample.page)));
            QVERIFY(xlsCanConvert(sample.page, CodePageBackend::Automatic));
            QCOMPARE(xlsBytesToText(sample.page, sample.bytes.constData(), sample.bytes.size(), CodePageBackend::System), sample.text);
            QCOMPARE(xlsBytesToText(sample.page, sample.bytes.constData(), sample.bytes.size()), sample.text);
            if (xlsCanConvert(sample.page, CodePageBackend::Qt)) QCOMPARE(xlsBytesToText(sample.page, sample.bytes.constData(), sample.bytes.size(), CodePageBackend::Qt), sample.text);
            // a character cut in two at the end does not take the rest with it, and a single-byte text is still ASCII
            const QString cut = xlsBytesToText(sample.page, sample.bytes.constData(), sample.bytes.size() - 1);
            QVERIFY(cut.size() >= 1);
            QCOMPARE(xlsBytesToText(sample.page, "abc", 3), QStringLiteral("abc"));
        }
        // a page that is not one of them is a table of the program's own
        QCOMPARE(xlsBytesToText(1251, "\xCF\xF0", 2), QString::fromUtf16(u"\u041F\u0440"));
        QVERIFY(!xlsCanConvert(1252, CodePageBackend::System));
    }

    // What cannot be opened is refused with a message: a workbook that asks for a password, one of the forms before BIFF3, a compound file that holds no workbook, and a file that
    // is not a workbook at all.
    void whatCannotBeOpenedIsRefusedInWords()
    {
        QString why;
        Workbook wb;
        Book locked;
        locked.globals(rec(0x002F, W().u16(1).u16(1).u16(1).raw(QByteArray(48, 'x'))));   // (the 40-bit form, with a salt and a check that no password fits)
        locked.sheet(QStringLiteral("S"), number(0, 0, 1));
        QVERIFY(!openBook(locked, &wb, &why));
        QVERIFY2(why.contains(QLatin1String("needs a password")), qPrintable(why));
        QCOMPARE(wb.passwordNeed(), PasswordNeed::Needed);
        QVERIFY(!wb.isBinary());
        // a bare stream that begins as the form before BIFF3 did
        const QByteArray old = rec(0x0009, W().u16(0x0200).u16(0x10)) + rec(0x0003, W().u16(0).u16(0).raw(QByteArray(3, '\0')).u16(1)) + rec(0x000A);
        QVERIFY(!wb.openBinary(old, &why));
        QVERIFY2(why.contains(QLatin1String("older")), qPrintable(why));
        // a compound file with other streams in it
        jp::cfb::File f;
        jp::cfb::Entry root;
        root.type = jp::cfb::Entry::Root;
        root.name = QStringLiteral("Root Entry");
        f.entries << root;
        jp::cfb::Entry other;
        other.name = QStringLiteral("WordDocument");
        other.data = QByteArray(5000, 'w');
        f.entries << other;
        f.entries[0].children << 1;
        QVERIFY(!wb.openBinary(jp::cfb::write(f), &why));
        QVERIFY2(!why.isEmpty(), "a message");
        // not a workbook at all
        QVERIFY(!wb.openBinary(QByteArray("<html><body>no</body></html>"), &why));
        QVERIFY(!why.isEmpty());
        QVERIFY(!wb.openBinary(QByteArray(), &why));
        // a workbook without sheets
        Book none;
        QVERIFY(!openBook(none, &wb, &why));
        QVERIFY(!why.isEmpty());
    }

    // What is not read is named, and does not get in the way: drawing objects, a chart inside a sheet (its own records, bracketed as a sheet is), comments, pivot tables,
    // and macros; the cells that come after them are read.
    void whatIsSkippedIsSaid()
    {
        const QByteArray bof = rec(0x0809, W().u16(0x0600).u16(0x0020).u16(1).u16(2).u32(0).u32(6));
        QByteArray cells = number(0, 0, 1) + rec(0x005D, QByteArray(20, '\0')) + rec(0x00EC, QByteArray(30, '\0'));
        // the chart: its records begin with a start of substream and end with its end, and may hold the records a sheet holds, which are not cells of this one
        cells += bof + number(5, 5, 99) + rec(0x0809, W().u16(0x0600).u16(0x0020).u16(1).u16(2).u32(0).u32(6)) + rec(0x000A) + rec(0x000A);
        cells += noteObjects(1, {QStringLiteral("first")}, 5) + noteRec(1, 1, false, 1, QStringLiteral("Ann")) + rec(0x001C, QByteArray(20, '\0')) + rec(0x00B0, QByteArray(20, '\0')) + number(1, 0, 2);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QString why;
        QVERIFY2(wb.openBinary(b.file({QStringLiteral("_VBA_PROJECT_CUR/VBA/dir")}), &why), qPrintable(why));
        const QStringList skipped = wb.skippedFeatures();
        QVERIFY(skipped.contains(QStringLiteral("charts")));
        QVERIFY(skipped.contains(QStringLiteral("pictures and other drawing objects")));
        QVERIFY(!skipped.contains(QStringLiteral("comments")));   // (the notes of a workbook of this form are read: a note record that names no shape has none to show)
        QVERIFY(skipped.contains(QStringLiteral("pivot tables")));
        QVERIFY(skipped.contains(QStringLiteral("macros")));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY(s.error.isEmpty());
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("n:1"));
        QCOMPARE(shown(wb, s, QStringLiteral("A2")), QStringLiteral("n:2"));
        QCOMPARE(shown(wb, s, QStringLiteral("F6")), QStringLiteral("none"));   // (the cell inside the chart is the chart's)
        QCOMPARE(s.importedNotes.size(), qsizetype(1));   // (the note is read, and the record that names no shape is not one)
        QCOMPARE(s.importedNotes[0].text, QStringLiteral("first"));
        // a workbook with none of them says nothing
        Book plain;
        plain.sheet(QStringLiteral("S"), number(0, 0, 1));
        Workbook pw;
        QVERIFY(openBook(plain, &pw));
        QVERIFY(pw.skippedFeatures().isEmpty());
    }

    // The notes of a workbook of the later form are read from the records the format has for them: a shape (its place), an object (its number), the words in the records that continue the
    // text record, and a note record near the end that names the object by its number. Built here from the format's layout, and not by this program's writer.
    void notesAreReadWithTheirWordsAuthorsStateAndBoxes()
    {
        auto shape = [](int col1, int dx1, int row1, int dy1, int col2, int dx2, int row2, int dy2) {
            const QByteArray anchor = W().u16(3).u16(col1).u16(dx1).u16(row1).u16(dy1).u16(col2).u16(dx2).u16(row2).u16(dy2);
            const QByteArray client = W().u16(0).u16(0xF010).u32(quint32(anchor.size())) + anchor;
            return rec(0x00EC, W().u16(0x000F).u16(0xF004).u32(quint32(client.size())) + client);
        };
        auto object = [](int id) {
            return rec(0x005D, W().u16(0x15).u16(0x12).u16(0x19).u16(id).u16(0x4011).u32(0).u32(0).u32(0).u16(0x0D).u16(0x16).raw(QByteArray(22, '\0')).u16(0).u16(0));
        };
        auto textbox = [] { return rec(0x00EC, W().u16(0).u16(0xF00D).u32(0)); };
        // the words: the count, then the characters in records of their own (each begins with the byte that says one or two bytes each), then the runs
        auto words = [](const QStringList &pieces, int count) {
            QByteArray out = rec(0x01B6, W().u16(0x0212).u16(0).u32(0).u16(0).u16(count).u16(16).u32(0));
            for (const QString &piece : pieces) {
                bool wide = false;
                for (const QChar c : piece) wide = wide || c.unicode() > 0xFF;
                W w;
                w.u8(wide ? 1 : 0);
                for (const QChar c : piece) {
                    if (wide) w.u16(c.unicode());
                    else w.u8(c.unicode());
                }
                out += rec(0x003C, w);
            }
            return out + rec(0x003C, W().u16(0).u16(0).u32(0).u16(count).u16(0).u32(0));
        };
        auto note = [](int row, int col, bool shown, int id, const QString &author, bool compressed) { return rec(0x001C, W().u16(row).u16(col).u16(shown ? 2 : 0).u16(id).str8(author, 2, compressed)); };
        const QString wide = QString::fromUtf8("h\xC3\xA9llo \xE2\x98\x83 \xE4\xB8\xAD");
        QByteArray cells = number(0, 0, 1);
        cells += shape(3, 512, 1, 128, 5, 256, 5, 0) + object(1) + textbox() + words({QStringLiteral("hello")}, 5);
        cells += object(2) + textbox() + words({wide}, int(wide.size()));   // (no shape before it: no box)
        cells += shape(6, 0, 4, 0, 8, 0, 8, 0) + object(3) + textbox() + words({QString(8000, QLatin1Char('x')), QString(1000, QLatin1Char('y'))}, 9000);
        cells += note(1, 1, true, 1, QStringLiteral("Ann"), true) + note(3, 2, false, 2, QString::fromUtf8("Zo\xC3\xAB"), false) + note(4, 4, false, 3, QString(), true);
        cells += note(7, 7, true, 9, QStringLiteral("nobody"), true);   // (names an object that is not there)
        cells += note(1, 1, false, 2, QStringLiteral("again"), true);    // (a second note on a cell: the first is kept)
        cells += number(1, 0, 2);
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY(s.error.isEmpty());
        QCOMPARE(shown(wb, s, QStringLiteral("A2")), QStringLiteral("n:2"));   // (the cells after the objects are read)
        QCOMPARE(s.importedNotes.size(), qsizetype(3));
        const ImportedNote &one = s.importedNotes[0], &two = s.importedNotes[1], &three = s.importedNotes[2];
        QCOMPARE(one.row, 1u);
        QCOMPARE(one.col, 1u);
        QCOMPARE(one.text, QStringLiteral("hello"));
        QCOMPARE(one.author, QStringLiteral("Ann"));
        QVERIFY(one.shown);
        // (the box: cells counted from the note's own, and pixels into them: 1/1024 of a column of 64 pixels, 1/256 of a row of 17: the form's usual row is 12.75 points)
        QVERIFY(one.box.set);
        QCOMPARE(QList<int>({one.box.row1, one.box.col1, one.box.y1, one.box.x1, one.box.row2, one.box.col2, one.box.y2, one.box.x2}), (QList<int>{0, 2, 9, 32, 4, 4, 0, 16}));
        QCOMPARE(two.text, wide);
        QCOMPARE(two.author, QString::fromUtf8("Zo\xC3\xAB"));
        QVERIFY(!two.shown);
        QVERIFY(!two.box.set);
        QCOMPARE(three.text.size(), 9000);
        QVERIFY(three.text.startsWith(QString(8000, QLatin1Char('x')) + QLatin1Char('y')) && three.text.endsWith(QLatin1Char('y')));
        QVERIFY(three.author.isEmpty());
        QCOMPARE(three.row, 4u);
        QVERIFY(wb.skippedFeatures().isEmpty());
    }

    // A shape with a child anchor (its corners in the group's own coordinates) and no client anchor of its own is placed by where its corners lie in the group's cells, not at the group's rectangle;
    // the offsets of an anchor are signed, a negative one being the edge of the cell.
    void aChildAnchorPlacesAShapeInsideItsGroupAndOffsetsAreSigned()
    {
        auto atom = [](quint16 verInst, quint16 type, const QByteArray &data) { return W().u16(verInst).u16(type).u32(quint32(data.size())).raw(data).bytes(); };
        auto client = [&](int col1, int dx1, int row1, int dy1, int col2, int dx2, int row2, int dy2) {
            return atom(0, 0xF010, W().u16(3).u16(col1).u16(dx1).u16(row1).u16(dy1).u16(col2).u16(dx2).u16(row2).u16(dy2));
        };
        auto rect = [&](quint16 verInst, quint16 type, int l, int t, int r, int b) { return atom(verInst, type, W().u32(quint32(l)).u32(quint32(t)).u32(quint32(r)).u32(quint32(b))); };
        const QByteArray groupAtoms = rect(1, 0xF009, 0, 0, 1000, 1000) + client(2, 0, 4, 0, 6, 0, 12, 0);
        XlsAnchor a;
        // the note's corners at a quarter and three quarters across, a quarter and a half down the group, which spans columns 2 to 6 and rows 4 to 12
        QVERIFY(readXlsAnchor(groupAtoms + rect(0, 0xF00F, 250, 250, 750, 500), 0, groupAtoms.size() + 24, &a));
        QCOMPARE(QList<quint32>({a.col1, a.dx1, a.col2, a.dx2, a.row1, a.dy1, a.row2, a.dy2}), (QList<quint32>{3, 0, 5, 0, 6, 0, 8, 0}));
        // with no group to place it in, the child anchor gives nothing (and the group's rectangle is not taken for the shape's)
        const QByteArray lone = client(2, 0, 4, 0, 6, 0, 12, 0) + rect(0, 0xF00F, 250, 250, 750, 500);
        QVERIFY(!readXlsAnchor(lone, 0, lone.size(), &a));
        // a client anchor after the child anchor is the shape's own
        const QByteArray own = groupAtoms + rect(0, 0xF00F, 250, 250, 750, 500) + client(9, 0, 9, 0, 10, 0, 10, 0);
        QVERIFY(readXlsAnchor(own, 0, own.size(), &a));
        QCOMPARE(a.col1, 9u);
        // signed offsets: -5 is 0, 1500 is clamped to 1023, and a row's 300 to 255
        const QByteArray signedOffsets = client(1, 0xFFFB, 1, 300, 2, 1500, 2, 0xFFFF);
        QVERIFY(readXlsAnchor(signedOffsets, 0, signedOffsets.size(), &a));
        QCOMPARE(QList<quint32>({a.dx1, a.dy1, a.dx2, a.dy2}), (QList<quint32>{0, 255, 1023, 0}));
    }

    // The records of a shape's drawing, and of the group of drawings, go on in the records that continue them: an anchor or a store of pictures that lies in the continuation is found all the same.
    void anAnchorOrPictureStoreInAContinuationRecordIsFound()
    {
        QByteArray block = noteObjects(1, {QStringLiteral("hello")}, 5, {3, 512, 1, 128, 5, 256, 5, 0}, 16, true);
        const int len = quint8(block[2]) | (quint8(block[3]) << 8);
        const QByteArray body = block.mid(4, len), rest = block.mid(4 + len);
        QCOMPARE(int(quint8(body[8 + 2])), 0x10);   // (the client anchor's atom follows the shape's container header)
        const QByteArray split = rec(0x00EC, body.left(8 + 8 + 6)) + rec(0x003C, body.mid(8 + 8 + 6)) + rest;   // (cut inside the anchor's numbers)
        // the group of drawings: a header of a container in the record, the store of pictures in the continuation
        const QByteArray group = rec(0x00EB, W().u16(0x000F).u16(0xF000).u32(8)) + rec(0x003C, W().u16(0x001F).u16(0xF001).u32(0));
        Book b;
        b.after(group);
        b.sheet(QStringLiteral("S"), number(0, 0, 1) + split + noteRec(1, 1, true, 1, QStringLiteral("Ann")));
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.importedNotes.size(), qsizetype(1));
        const ImportedNote &one = s.importedNotes[0];
        QVERIFY(one.box.set);
        QCOMPARE(QList<int>({one.box.row1, one.box.col1, one.box.y1, one.box.x1, one.box.row2, one.box.col2, one.box.y2, one.box.x2}), (QList<int>{0, 2, 9, 32, 4, 4, 0, 16}));
        QVERIFY(wb.skippedFeatures().contains(QStringLiteral("pictures and other drawing objects")));
    }

    // Finding whether a cell has a note already is a lookup, not a scan of the notes read: the work done is counted, and is about one step for each note (a scan would be thousands of times that).
    void aThousandNotesAreCheckedByLookupNotByScan()
    {
        QByteArray cells = number(0, 0, 1);
        const int count = 2000;
        for (int i = 0; i < count; ++i) cells += noteObjects(i + 1, {QStringLiteral("n")}, 1);
        for (int i = 0; i < count; ++i) cells += noteRec(i, 1, false, i + 1, QStringLiteral("A"));
        cells += noteRec(5, 1, false, 7, QStringLiteral("again"));   // (a second note on a cell is checked too)
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        const qint64 before = xlsNoteChecksForTest();
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.importedNotes.size(), qsizetype(count));
        const qint64 work = xlsNoteChecksForTest() - before;
        QVERIFY2(work <= qint64(count) * 4, qPrintable(QString::number(work)));
    }

    // The words of the shapes that no note names (yet) are held, and bounded by the characters a sheet's notes may have: a sheet of shapes with words and no notes holds no more than that; a note that
    // names a shape that was not held is left out and counted.
    void theWordsOfShapesNoNoteNamedAreBounded()
    {
        QByteArray cells = number(0, 0, 1);
        const QString chunk(8000, QLatin1Char('x'));
        const int shapes = 300;   // (of 32,767 characters each: more than the most characters a sheet's notes may have)
        for (int i = 0; i < shapes; ++i) cells += noteObjects(i + 1, {chunk, chunk, chunk, QString(32767 - 3 * 8000, QLatin1Char('x'))}, 32767);
        cells += noteRec(0, 0, false, 1, QStringLiteral("A")) + noteRec(1, 0, false, shapes, QStringLiteral("B"));
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY(s.error.isEmpty());
        QVERIFY2(xlsNoteShapeCharsForTest() <= jp::office::sheet::kMaxNoteChars, qPrintable(QString::number(xlsNoteShapeCharsForTest())));
        QCOMPARE(s.importedNotes.size(), qsizetype(1));   // (the last shape was past the bound: its note is left out)
        QCOMPARE(s.importedNotes[0].text.size(), 32767);
        QCOMPARE(s.notKept.size(), qsizetype(1));
        QVERIFY2(s.notKept[0].contains(QStringLiteral("1 note")), qPrintable(s.notKept.join(QLatin1Char('|'))));
    }

    // A count of characters that is more than the text records hold stops at the end of the text records: the record of formatting runs after them is never read as text, with or without one.
    void aCountOfCharactersPastTheTextStopsAtTheEndOfTheTextRecords()
    {
        QByteArray cells = number(0, 0, 1);
        cells += noteObjects(1, {QStringLiteral("hello")}, 100) + noteObjects(2, {QStringLiteral("abc")}, 50, QList<int>(), 0) + noteObjects(3, {QString::fromUtf8("w\xC3\xA9\xE2\x98\x83")}, 400);
        cells += noteRec(0, 0, false, 1, QStringLiteral("A")) + noteRec(1, 0, false, 2, QStringLiteral("B")) + noteRec(2, 0, false, 3, QStringLiteral("C"));
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.importedNotes.size(), qsizetype(3));
        QCOMPARE(s.importedNotes[0].text, QStringLiteral("hello"));
        QCOMPARE(s.importedNotes[1].text, QStringLiteral("abc"));
        QCOMPARE(s.importedNotes[2].text, QString::fromUtf8("w\xC3\xA9\xE2\x98\x83"));
    }

    // A record with no bytes in the middle of the text is passed over, whichever piece it is between.
    void anEmptyRecordInTheMiddleOfTheTextIsPassedOver()
    {
        QByteArray cells = number(0, 0, 1);
        cells += noteObjects(1, {QStringLiteral("hel"), QString(), QStringLiteral("lo")}, 5) + noteObjects(2, {QString(), QStringLiteral("ab"), QString(), QString(), QStringLiteral("c")}, 3);
        cells += noteRec(0, 0, false, 1, QStringLiteral("A")) + noteRec(1, 0, false, 2, QStringLiteral("B"));
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.importedNotes.size(), qsizetype(2));
        QCOMPARE(s.importedNotes[0].text, QStringLiteral("hello"));
        QCOMPARE(s.importedNotes[1].text, QStringLiteral("abc"));
    }

    // A note record whose row or column is past the format's sheet (65,536 rows, 256 columns) is left out, as is one that names no shape, has no words, or is a second on its cell; all of them are
    // counted and said once.
    void notesTheReaderLeavesOutAreCountedAndSaidOnce()
    {
        QByteArray cells = number(0, 0, 1);
        cells += noteObjects(1, {QStringLiteral("last cell")}, 9) + noteObjects(2, {QStringLiteral("far right")}, 9) + noteObjects(3, {QStringLiteral("second")}, 6) + noteObjects(4, {QString()}, 0);
        cells += noteRec(65535, 255, false, 1, QStringLiteral("A"));   // (the format's last cell: kept)
        cells += noteRec(0, 256, false, 2, QStringLiteral("B"));       // (past the last column)
        cells += noteRec(65535, 255, false, 3, QStringLiteral("C"));   // (a second on a cell)
        cells += noteRec(3, 3, false, 99, QStringLiteral("D"));        // (no shape)
        cells += noteRec(4, 4, false, 4, QStringLiteral("E"));         // (no words)
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.importedNotes.size(), qsizetype(1));
        QCOMPARE(s.importedNotes[0].text, QStringLiteral("last cell"));
        QCOMPARE(s.notKept.size(), qsizetype(1));
        QVERIFY2(s.notKept[0].contains(QStringLiteral("4 note")), qPrintable(s.notKept.join(QLatin1Char('|'))));
    }

    // The record after a note's object that is not the text box (the file lacks it) is not swallowed: it is the next drawing's, and the sheet is said to have a drawing; with the text box there, it is not.
    void aMissingTextBoxDoesNotHideTheNextDrawing()
    {
        const QByteArray lone = rec(0x00EC, W().u16(0x000F).u16(0xF004).u32(0));
        for (const bool textBox : {true, false}) {
            QByteArray cells = number(0, 0, 1) + noteObjects(1, {QStringLiteral("a")}, 1, QList<int>(), 16, textBox) + (textBox ? QByteArray() : lone) + noteRec(0, 0, false, 1, QStringLiteral("A"));
            Book b;
            b.sheet(QStringLiteral("S"), cells);
            Workbook wb;
            QVERIFY(openBook(b, &wb));
            QCOMPARE(wb.skippedFeatures().contains(QStringLiteral("pictures and other drawing objects")), !textBox);
            Sheet s;
            QVERIFY(wb.readSheet(0, &s));
            QCOMPARE(s.importedNotes.size(), qsizetype(1));
        }
    }

    // The box of a note is read in the sizes of the sheet's own columns and rows: the file gives how far across and down a corner is as a part of its cell (1/1024 across, 1/256 down), so in a column
    // 400 pixels wide and a row 90 high the numbers are worth more pixels than in a cell of the usual size.
    void aBoxIsReadInTheSizesOfTheSheetsOwnCellsAndAWideColumnKeepsItsPlace()
    {
        QByteArray cells = colinfo(0, 0, 14629, 0, 0x02) + rowRec(0, 1350, 0x40) + number(0, 0, 1);
        cells += noteObjects(1, {QStringLiteral("a")}, 1, {0, 384, 0, 85, 0, 640, 0, 199});
        cells += noteRec(0, 0, true, 1, QStringLiteral("A"));
        Book b;
        b.sheet(QStringLiteral("S"), cells);
        Workbook wb;
        QVERIFY(openBook(b, &wb));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        QCOMPARE(s.importedNotes.size(), qsizetype(1));
        const NoteBox box = s.importedNotes[0].box;
        QVERIFY(box.set);
        auto within = [](int v, int want) { return std::abs(v - want) <= 1; };
        QVERIFY2(within(box.x1, 150) && within(box.y1, 30) && within(box.x2, 250) && within(box.y2, 70), qPrintable(QStringLiteral("%1 %2 %3 %4").arg(box.x1).arg(box.y1).arg(box.x2).arg(box.y2)));
        QCOMPARE(box.col1, 0);
        QCOMPARE(box.row2, 0);
    }

    // The calculation works an old workbook's formulas out as it does a new one's: from the constants, shared formulas and 3-D references included.
    void theCalculationWorksOldFormulasOut()
    {
        Book b;
        b.after(supbookInternal(2) + externSheet({{0, 1, 1}}));
        QByteArray one = number(0, 0, 2) + number(1, 0, 3);
        one += formulaNumber(2, 0, tArea(0, 0, 1, 0) + tFuncVar(4, 1, 0x40), 99);                                  // =SUM(A1:A2), stored wrong
        const QByteArray plusOne = tRefN(-1, 0) + tInt(1) + tOp(0x03);
        one += formulaExp(3, 0, 3, 0, 0) + shrfmla(3, 5, 0, 0, plusOne) + formulaExp(4, 0, 3, 0, 0) + formulaExp(5, 0, 3, 0, 0);   // =A3+1 and down
        one += formulaNumber(0, 2, tRef3d(0, 0, 0) + tInt(10) + tOp(0x05), 0);                                      // =Two!A1*10
        QByteArray two = number(0, 0, 4);
        b.sheet(QStringLiteral("One"), one).sheet(QStringLiteral("Two"), two);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        jp::office::sheet::Calculation calc(wb);
        QVERIFY(calc.load());
        calc.recalculate();
        QCOMPARE(calc.cell(0, 2, 0).debug(), QStringLiteral("n:5"));
        QCOMPARE(calc.cell(0, 3, 0).debug(), QStringLiteral("n:6"));
        QCOMPARE(calc.cell(0, 4, 0).debug(), QStringLiteral("n:7"));
        QCOMPARE(calc.cell(0, 5, 0).debug(), QStringLiteral("n:8"));
        QCOMPARE(calc.cell(0, 0, 2).debug(), QStringLiteral("n:40"));
        // an edit reaches the cells that read it
        QVERIFY(calc.setValue(0, 0, 0, jp::calc::Value::number(10)));
        calc.recalculate();
        QCOMPARE(calc.cell(0, 2, 0).debug(), QStringLiteral("n:13"));
        QCOMPARE(calc.cell(0, 5, 0).debug(), QStringLiteral("n:16"));
    }

    // A file is opened by what is in it, not by its name: a workbook of either kind opens from a path, and a file that is neither says why not.
    void aFileOpensByItsContents()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Book b;
        b.sheet(QStringLiteral("Old"), number(0, 0, 8));
        const QString oldPath = dir.filePath(QStringLiteral("book.dat"));
        {
            QFile f(oldPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(b.file());
        }
        Workbook old;
        QString why;
        QVERIFY2(old.openFile(oldPath, &why), qPrintable(why));
        QVERIFY(old.isBinary());
        QCOMPARE(old.info().sheets[0].name, QStringLiteral("Old"));
        // an XML workbook still opens from a path
        const QString newPath = dir.filePath(QStringLiteral("book.xls"));   // (named as the old kind, and is the new)
        {
            QFile f(newPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>"))}));
        }
        Workbook fresh;
        QVERIFY2(fresh.openFile(newPath, &why), qPrintable(why));
        QVERIFY(!fresh.isBinary());
        Sheet s;
        QVERIFY(fresh.readSheet(0, &s));
        QCOMPARE(show(s, fresh.sharedStrings(), QStringLiteral("A1")), QStringLiteral("n:5"));
        // neither
        const QString junk = dir.filePath(QStringLiteral("junk.xls"));
        {
            QFile f(junk);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QByteArray("these bytes are not a workbook, nor text \x01\x02"));
        }
        Workbook none;
        QVERIFY(!none.openFile(junk, &why));
        QVERIFY(!why.isEmpty());
        QVERIFY(!none.openFile(dir.filePath(QStringLiteral("missing.xls")), &why));
        QVERIFY(!why.isEmpty());
    }
    // Open and Repair of a workbook whose container has a damaged chain of sectors, a directory that says too little, or sectors out of order beyond what the tables can say: every cell comes back, a guess
    // is said and where it begins, and a repair that guessed never says the sheets end where they should or were read whole.
    void aBrokenChainInASoundLookingContainerIsReadWhole()
    {
        const int rows = 600;
        const QByteArray big = xlsOfRows(rows, {QStringLiteral("Other")});
        const QList<cfbdamage::Variant> all = cfbdamage::sectorDamage(big, QStringLiteral("Workbook"), QStringLiteral("Other"));
        int checked = 0;
        for (const cfbdamage::Variant &v : all) {
            if (v.id != QLatin1String("b") && v.id != QLatin1String("c") && v.id != QLatin1String("d") && v.id != QLatin1String("f4")) continue;
            ++checked;
            const XlsOutcome o = xlsOutcomeOf(v.file, rows);
            QVERIFY2(!o.refused, qPrintable(v.id + o.why));
            QVERIFY2(o.right == rows * 2 && o.missing == 0 && o.wrong == 0, qPrintable(QStringLiteral("%1: right %2 missing %3 wrong %4").arg(v.id).arg(o.right).arg(o.missing).arg(o.wrong)));
            const QString said = o.notes.join(QLatin1Char(' '));
            // (a container that was repaired is never reported as sound, whichever way the stream was put right)
            QVERIFY2(!said.contains(QLatin1String("The file was sound")) && said.contains(QLatin1String("stored in an unusual order")), qPrintable(v.id + o.notes.join(QLatin1Char('|'))));
            if (v.id == QLatin1String("f4")) {
                QVERIFY2(said.contains(QLatin1String("Every sheet was read whole")) && !said.contains(QLatin1String("pieced together")), qPrintable(said));   // (no guess: nothing to warn of)
                continue;
            }
            // (a guess: the sheet and the row where it begins are named, and nothing is said to end where it should or to be whole)
            QVERIFY2(said.contains(QLatin1String("In sheet \"A\", from row ")) && said.contains(QLatin1String("Compare it with a backup")), qPrintable(v.id + o.notes.join(QLatin1Char('|'))));
            QVERIFY2(!said.contains(QLatin1String("ends where it should")) && !said.contains(QLatin1String("read whole")) && !said.contains(QLatin1String("were recovered")), qPrintable(v.id + o.notes.join(QLatin1Char('|'))));
        }
        QCOMPARE(checked, 4);
    }

    // Open and Repair never recovers less than the program did before (round 4, the owner's rule: recover as much as possible and warn). For each of the 28 kinds of damage, the numbers that
    // come back are at least what the program before the rework gave (measured on that program: REPAIR.md, "Before"), and where the rework already won (a chain that is broken, a size that is
    // too small) it keeps the win. g6 is refused, as it was.
    void repairNeverRecoversLessThanBefore()
    {
        const int rows = 600;
        const QByteArray big = xlsOfRows(rows, {QStringLiteral("Other")});
        QList<cfbdamage::Variant> all = cfbdamage::sectorDamage(big, QStringLiteral("Workbook"), QStringLiteral("Other"));
        all += cfbdamage::cuts(big);
        all += cfbdamage::headerDamage(big);
        const QByteArray small = xlsOfRows(30);
        all += cfbdamage::miniDamage(small);
        const QMap<QString, int> floor{{"a", 1200}, {"b", 1199}, {"c", 1199}, {"d", 622}, {"e", 1200}, {"f1", 1200}, {"f2", 1200}, {"f3", 1200}, {"f4", 1200}, {"f5", 1200}, {"h25", 330}, {"h50", 750}, {"h90", 1200},
                                       {"i1", 1200}, {"i2", 1200}, {"i3", 1200}, {"i4", 1200}, {"i5", 1200}, {"i6", 1200}, {"i7", 1200}, {"i8", 1200}, {"i9", 1200},
                                       {"g1", 60}, {"g2", 60}, {"g3", 60}, {"g4", 60}, {"g5", 60}, {"g6", 0}};
        int checked = 0;
        QStringList below;
        for (const cfbdamage::Variant &v : std::as_const(all)) {
            const XlsOutcome o = xlsOutcomeOf(v.file, v.id.startsWith(QLatin1Char('g')) ? 30 : rows);
            ++checked;
            if (v.id == QLatin1String("g6")) {
                if (!o.refused) below << v.id + QStringLiteral(" (should be refused)");
                continue;
            }
            if (o.refused || o.right < floor.value(v.id, 1 << 30)) below << QStringLiteral("%1: %2 right, at least %3 before").arg(v.id).arg(o.right).arg(floor.value(v.id));
        }
        QCOMPARE(checked, 28);
        QVERIFY2(below.isEmpty(), qPrintable(below.join(QLatin1String("; "))));
    }

    // A stale copy of the workbook (an older save left in the file, in the same layout) lies right after a broken link: the guess takes its cells, nothing but the bytes tells them from the real ones, and
    // so they are SHOWN, as the program did before, and WARNED of: the note names the sheet and a row at or before the first stale cell. A join at the very start (inside the front of the file, before the
    // first sheet) says the whole workbook was pieced together.
    void aStaleCopyAfterAJoinIsShownAndWarnedOf()
    {
        const int rows = 600;
        QByteArray cells, stale;
        for (int r = 0; r < rows; ++r) {
            cells += number(r, 0, r);
            stale += number(r, 0, r + 5000);
        }
        Book real, old;
        real.sheet(QStringLiteral("A"), dimensions(rows, 1) + cells);
        old.sheet(QStringLiteral("A"), dimensions(rows, 1) + stale);
        const QByteArray good = cfbdamage::addStream(real.file(), QStringLiteral("Other"), old.stream());
        const int n = int(cfbdamage::sectorsOf(good, QStringLiteral("Workbook")).size());
        for (int k : {0, n / 2}) {
            const QByteArray file = cfbdamage::staleAfterBrokenLink(good, QStringLiteral("Workbook"), QStringLiteral("Other"), k);
            QStringList notes;
            QString why;
            const QByteArray stream = salvageXlsStream(file, Limits(), &notes, &why);
            QVERIFY2(!stream.isEmpty(), qPrintable(why));
            Workbook wb;
            Sheet s;
            QVERIFY2(wb.openBinary(stream, &why), qPrintable(why));
            wb.readSheet(0, &s);
            int firstStale = -1;
            for (int r = 0; r < rows && firstStale < 0; ++r)
                if (shown(wb, s, QStringLiteral("A%1").arg(r + 1)) == QStringLiteral("n:%1").arg(r + 5000)) firstStale = r;
            QVERIFY2(firstStale >= 0, qPrintable(QStringLiteral("k=%1: no stale cell shown").arg(k)));
            const QString said = notes.join(QLatin1Char('\n'));
            QVERIFY2(said.contains(QLatin1String("Compare it with a backup")) && !said.contains(QLatin1String("ends where it should")) && !said.contains(QLatin1String("read whole")), qPrintable(said));
            const QRegularExpressionMatch row = QRegularExpression(QStringLiteral("In sheet \"A\", from row (\\d+) on")).match(said);
            if (k == 0) {
                QVERIFY2(said.contains(QLatin1String("This whole workbook was pieced together")), qPrintable(said));
                continue;
            }
            QVERIFY2(row.hasMatch() && row.captured(1).toInt() - 1 <= firstStale && firstStale - (row.captured(1).toInt() - 1) < 100, qPrintable(QStringLiteral("first stale row %1: ").arg(firstStale + 1) + said));
        }
    }

    // Two directory entries of one name: the reading that is whole comes from one entry, and the sectors of the other are never joined to it.
    void twoEntriesOfOneNameAreNeverMixed()
    {
        Book a, b;
        QByteArray cellsA, cellsB;
        for (int r = 0; r < 400; ++r) cellsA += number(r, 0, r + 1);
        for (int r = 0; r < 900; ++r) cellsB += number(r, 0, 5000 + r);
        a.sheet(QStringLiteral("A"), cellsA);
        b.sheet(QStringLiteral("A"), cellsB);
        jp::cfb::File f;
        jp::cfb::Entry root;
        root.type = jp::cfb::Entry::Root;
        root.name = QStringLiteral("Root Entry");
        f.entries.push_back(root);
        for (const QByteArray &data : {a.stream(), b.stream()}) {
            jp::cfb::Entry e;
            e.type = jp::cfb::Entry::Stream;
            e.name = QStringLiteral("Workbook");
            e.data = data;
            f.entries[0].children << int(f.entries.size());
            f.entries << e;
        }
        const QByteArray file = jp::cfb::write(f);
        QStringList notes;
        QString why;
        QCOMPARE(salvageXlsStream(file, Limits(), &notes, &why), a.stream());
        // (the same when the container is damaged elsewhere, so that it is read by its directory)
        QByteArray bad = file;
        cfbdamage::set16(bad, 32, 0);
        QStringList notes2;
        const QByteArray got = salvageXlsStream(bad, Limits(), &notes2, &why);
        QVERIFY2(got == a.stream(), qPrintable(why));
    }

    // A sound workbook of any size, from our own writer (small ones live in the container's mini stream): Open and Repair says the file was sound and gives back the very stream it holds.
    void aSoundWorkbookIsRepairedToItself()
    {
        for (int rows : {1, 20, 60, 300, 2000}) {
            QByteArray cells;
            for (int r = 0; r < rows; ++r) cells += number(r, 0, r);
            Book b;
            b.sheet(QStringLiteral("A"), dimensions(rows, 1) + cells);
            QStringList notes;
            QString why;
            const QByteArray got = salvageXlsStream(b.file(), Limits(), &notes, &why);
            QVERIFY2(got == b.stream(), qPrintable(QStringLiteral("%1 rows: %2").arg(rows).arg(why)));
            QVERIFY2(notes.size() == 1 && notes.first().startsWith(QLatin1String("The file was sound.")), qPrintable(QStringLiteral("%1 rows: %2").arg(rows).arg(notes.join(QLatin1Char('|')))));
        }
    }

    // A file cut in half loses its tables with the end of the file, so every piece is joined by guess. Exactly the cells that were whole before the cut come back, the ones that lie across a join too
    // (the piece in the file after another is the right one here): the cell the cut itself splits is not in the file, and no other cell at the edge of the cut is lost.
    void aFileCutInHalfKeepsEveryWholeCell()
    {
        const int rows = 600;
        const QByteArray big = xlsOfRows(rows, {QStringLiteral("Other")});
        const QByteArray cut = big.left(big.size() / 2);
        const QList<quint32> c = cfbdamage::sectorsOf(big, QStringLiteral("Workbook"));
        jp::cfb::File was;
        QVERIFY(jp::cfb::read(big, &was));
        const QByteArray stream = was.stream(QStringLiteral("Workbook"));
        const qint64 available = cut.size() - cfbdamage::sectorAt(int(c[0]));   // (the stream's bytes in the cut file: its sectors lie one after the other)
        qsizetype at = 0;
        int whole = 0, across = 0;
        while (at + 4 <= stream.size()) {
            const int id = quint8(stream[at]) | quint8(stream[at + 1]) << 8, len = quint8(stream[at + 2]) | quint8(stream[at + 3]) << 8;
            const qsizetype end = at + 4 + len;
            if (end > available) break;
            if (id == 0x0203) {
                ++whole;
                if ((end - 1) / 512 != at / 512) ++across;   // (a join falls inside it: the pieces of a cut file are joined at every 512 bytes)
            }
            at = end;
        }
        QVERIFY(whole > 300 && across > 10);
        const XlsOutcome o = xlsOutcomeOf(cut, rows);
        QVERIFY2(!o.refused, qPrintable(o.why));
        QCOMPARE(o.wrong, 0);
        QCOMPARE(o.right, whole);
        QCOMPARE(o.missing, rows * 2 - whole);
        QVERIFY2(o.notes.join(QLatin1Char(' ')).contains(QLatin1String("pieced together from a damaged file")), qPrintable(o.notes.join(QLatin1Char('|'))));
    }

    // Two entries of one name, the first unreadable: the later one is used, and the notes say so. When the first is used, nothing is said of it.
    void aLaterEntryOfTheSameNameIsSaidWhenItIsUsed()
    {
        Book a, b;
        QByteArray cellsA, cellsB;
        for (int r = 0; r < 400; ++r) cellsA += number(r, 0, r + 1);
        for (int r = 0; r < 900; ++r) cellsB += number(r, 0, 5000 + r);
        a.sheet(QStringLiteral("A"), dimensions(400, 1) + cellsA);
        b.sheet(QStringLiteral("A"), dimensions(900, 1) + cellsB);
        jp::cfb::File f;
        jp::cfb::Entry root;
        root.type = jp::cfb::Entry::Root;
        root.name = QStringLiteral("Root Entry");
        f.entries.push_back(root);
        for (const QByteArray &data : {a.stream(), b.stream()}) {
            jp::cfb::Entry e;
            e.type = jp::cfb::Entry::Stream;
            e.name = QStringLiteral("Workbook");
            e.data = data;
            f.entries[0].children << int(f.entries.size());
            f.entries << e;
        }
        QByteArray file = jp::cfb::write(f);
        cfbdamage::set16(file, 32, 0);   // (the container is read by its directory)
        QStringList notes;
        QString why;
        QCOMPARE(salvageXlsStream(file, Limits(), &notes, &why), a.stream());
        QVERIFY2(!notes.join(QLatin1Char(' ')).contains(QLatin1String("same name")), qPrintable(notes.join(QLatin1Char('|'))));
        cfbdamage::set32(file, cfbdamage::entryOf(file, QStringLiteral("Workbook")) + 116, 0x00FFFFF0);   // (the first entry no longer leads anywhere)
        notes.clear();
        QCOMPARE(salvageXlsStream(file, Limits(), &notes, &why), b.stream());
        QVERIFY2(notes.join(QLatin1Char(' ')).contains(QLatin1String("Two parts of the file had the same name. The first could not be used, so a later one was used in its place.")), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // A directory that gives a stream three times its size, with a neighbor of valid records after it: the stream ends where its tables end, and none of the neighbor's records come with it.
    void aSizeTooLargeDoesNotTakeTheNeighborsRecords()
    {
        // (the workbook's stream fills its last sector exactly, so that nothing but the neighbor's records follows its last record)
        Book a, other;
        QByteArray cellsA, cellsO;
        for (int r = 0; r < 300; ++r) cellsO += number(r, 0, 9000 + r);
        other.sheet(QStringLiteral("A"), cellsO);
        int rows = 300;
        for (; rows < 900; ++rows) {
            QByteArray cells;
            for (int r = 0; r < rows; ++r) cells += number(r, 0, r);
            Book t;
            t.sheet(QStringLiteral("A"), cells);
            if (t.stream().size() % 512 == 0) {
                cellsA = cells;
                break;
            }
        }
        QVERIFY(!cellsA.isEmpty());
        a.sheet(QStringLiteral("A"), cellsA);
        jp::cfb::File f;
        jp::cfb::Entry root;
        root.type = jp::cfb::Entry::Root;
        root.name = QStringLiteral("Root Entry");
        f.entries.push_back(root);
        const QList<QPair<QString, QByteArray>> streams{{QStringLiteral("Workbook"), a.stream()}, {QStringLiteral("Other"), other.stream()}};
        for (const auto &one : streams) {
            jp::cfb::Entry e;
            e.type = jp::cfb::Entry::Stream;
            e.name = one.first;
            e.data = one.second;
            f.entries[0].children << int(f.entries.size());
            f.entries << e;
        }
        QByteArray file = jp::cfb::write(f);
        cfbdamage::set32(file, cfbdamage::entryOf(file, QStringLiteral("Workbook")) + 120, quint32(a.stream().size()) * 3);
        QStringList notes;
        QString why;
        const QByteArray got = salvageXlsStream(file, Limits(), &notes, &why);
        QVERIFY2(!got.isEmpty(), qPrintable(why));
        QCOMPARE(got, a.stream());
        QVERIFY2(notes.join(QLatin1Char(' ')).contains(QLatin1String("stored in an unusual order")), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // The reviewer's trigger (Nov 23): the workbook's chain ends with its end marker before its last end record, the directory gives three times its size, and a neighbor of whole records whose own
    // start is damaged lies right after. Nothing is read beyond the marker, so none of the neighbor's cells is shown, and the notes do not say the sheets end where they should.
    void aChainEndedByItsMarkerIsNeverReadPast()
    {
        const XlsNeighbor n = xlsNeighbor(600);
        Workbook plainSound;
        QString why;
        QVERIFY2(plainSound.openBinary(n.placed, &why), qPrintable(why));   // (the fixture is a sound file)
        const QByteArray file = cfbdamage::neighborAfterEnd(n.placed, QStringLiteral("Workbook"), QStringLiteral("Other"), n.k);
        QStringList notes;
        const QByteArray stream = salvageXlsStream(file, Limits(), &notes, &why);
        QVERIFY2(!stream.isEmpty(), qPrintable(why));
        QVERIFY(!stream.contains(n.marker));
        const QString said = notes.join(QLatin1Char('\n'));
        QVERIFY2(!said.contains(QLatin1String("ends where it should")) && !said.contains(QLatin1String("read whole")) && !said.contains(QLatin1String("was sound")), qPrintable(said));
        Workbook wb;
        Sheet s;
        QVERIFY(wb.openBinary(stream, &why));
        wb.readSheet(0, &s);
        int right = 0;
        for (int r = 0; r < n.rows; ++r) {
            const QString got = shown(wb, s, QStringLiteral("A%1").arg(r + 1));
            if (got == QStringLiteral("n:%1").arg(r)) ++right;
            else QVERIFY2(got == QLatin1String("none") || got == QLatin1String("-"), qPrintable(QStringLiteral("row %1 shows %2").arg(r + 1).arg(got)));
        }
        QVERIFY(right > 100);
    }

    // The reviewer's trigger for a false reassurance: the workbook's chain ends with an end marker after its FIRST piece, the directory still gives the whole size, and a neighbor that is a whole
    // workbook of its own, whose start is damaged, follows. The directory was read but its entry was rejected, so the scan finds the neighbor's workbook: it is shown (as before the rework), no sheet is
    // said to be whole and no cell format is said to be recovered, and the notes say that part of the file could not be checked.
    void aWorkbookFoundByAScanAfterARejectedEntryIsNeverReassuredOf()
    {
        auto workbook = [](int rows, double add) {
            QByteArray cells;
            for (int r = 0; r < rows; ++r) cells += number(r, 0, r * 10 + add);
            Book b;
            b.sheet(QStringLiteral("A"), dimensions(rows, 1) + cells);
            return b.stream();
        };
        jp::cfb::File f;
        jp::cfb::Entry root;
        root.type = jp::cfb::Entry::Root;
        root.name = QStringLiteral("Root Entry");
        f.entries.push_back(root);
        const QList<QPair<QString, QByteArray>> streams{{QStringLiteral("Workbook"), workbook(3000, 0)}, {QStringLiteral("Other"), workbook(400, 9000)}};
        for (const auto &one : streams) {
            jp::cfb::Entry e;
            e.type = jp::cfb::Entry::Stream;
            e.name = one.first;
            e.data = one.second;
            f.entries[0].children << int(f.entries.size());
            f.entries << e;
        }
        const QByteArray good = jp::cfb::write(f);
        const QByteArray placed = cfbdamage::placeAfter(good, QStringLiteral("Workbook"), QStringLiteral("Other"), 0);
        QByteArray file = placed;   // (the chain ends with its end marker after its first piece; the neighbor's start is damaged)
        cfbdamage::fatSet(file, cfbdamage::sectorsOf(placed, QStringLiteral("Workbook"))[0], cfbdamage::kEnd);
        cfbdamage::set32(file, cfbdamage::entryOf(placed, QStringLiteral("Other")) + 116, 0x00FFFFF0);
        QStringList notes;
        QString why;
        const QByteArray stream = salvageXlsStream(file, Limits(), &notes, &why);
        QVERIFY2(!stream.isEmpty(), qPrintable(why));
        const QString said = notes.join(QLatin1Char('\n'));
        QVERIFY2(!said.contains(QLatin1String("read whole")) && !said.contains(QLatin1String("were recovered")) && !said.contains(QLatin1String("was sound")), qPrintable(said));
        QVERIFY2(said.contains(QLatin1String("could not be checked")), qPrintable(said));
    }

    // The row named for a join is the row at the join's byte position in the stream, whatever the neighbor's bytes that follow it hold: a neighbor that is not aligned to record boundaries (three stray
    // bytes before its first record) leaves the records after the join out of step, and the walk of them must not decide the row.
    void theRowNamedForAJoinIsTheRowAtItsPlaceInTheStream()
    {
        const int rows = 3000;
        QByteArray cells;
        for (int r = 0; r < rows; ++r) cells += number(r, 0, r);
        Book b;
        b.sheet(QStringLiteral("A"), dimensions(rows, 1) + cells);
        const QByteArray workbook = b.stream();
        QByteArray other = QByteArray::fromHex("0402") + QByteArray(3, '\x7f');   // (the start of a record of text, then stray bytes)
        for (int r = 0; r < 400; ++r) other += number(5000 + r, 0, 9000 + r);
        other += rec(0x000A);
        jp::cfb::File f;
        jp::cfb::Entry root;
        root.type = jp::cfb::Entry::Root;
        root.name = QStringLiteral("Root Entry");
        f.entries.push_back(root);
        const QList<QPair<QString, QByteArray>> streams{{QStringLiteral("Workbook"), workbook}, {QStringLiteral("Other"), other}};
        for (const auto &one : streams) {
            jp::cfb::Entry e;
            e.type = jp::cfb::Entry::Stream;
            e.name = one.first;
            e.data = one.second;
            f.entries[0].children << int(f.entries.size());
            f.entries << e;
        }
        const QByteArray good = jp::cfb::write(f);
        // (the join near row 1,503: the first cell record is at the byte where the first number record of the sheet is)
        const qsizetype firstCell = workbook.indexOf(number(0, 0, 0));
        QVERIFY(firstCell > 0);
        // (a join that falls inside the first bytes of a record: the row it holds is the neighbor's bytes, 516 when they are the start of a record of text)
        const int size = int(number(0, 0, 0).size());
        int k = int((firstCell + 1503 * size) / 512) - 1;
        while (((k + 1) * 512 - firstCell) % size < 2 || ((k + 1) * 512 - firstCell) % size > 5) ++k;
        const QByteArray placed = cfbdamage::placeAfter(good, QStringLiteral("Workbook"), QStringLiteral("Other"), k);
        const QByteArray file = cfbdamage::neighborAfterBrokenLink(placed, QStringLiteral("Workbook"), QStringLiteral("Other"), k);
        QStringList notes;
        QString why;
        const QByteArray stream = salvageXlsStream(file, Limits(), &notes, &why);
        QVERIFY2(!stream.isEmpty(), qPrintable(why));
        const QString said = notes.join(QLatin1Char('\n'));
        const QRegularExpressionMatch row = QRegularExpression(QStringLiteral("In sheet \"A\", from row (\\d+) on")).match(said);
        QVERIFY2(row.hasMatch(), qPrintable(said));
        const int expected = int(((k + 1) * 512 - firstCell) / size) + 1;   // (1-based, the record that holds the join's byte)
        QVERIFY2(qAbs(row.captured(1).toInt() - expected) <= 1, qPrintable(QStringLiteral("named %1, the join is at row %2: ").arg(row.captured(1)).arg(expected) + said));
    }

    // The same, with the link after the neighbor's place broken instead of ended: the next piece in the file is the neighbor's, and it is read as it was before the rework, shown, with the notes naming
    // the sheet and the row where what was not checked begins (the row of the first cell record at the join).
    void whatFollowsAGuessedJoinIsShownAndSaid()
    {
        const XlsNeighbor n = xlsNeighbor(600);
        const QByteArray file = cfbdamage::neighborAfterBrokenLink(n.placed, QStringLiteral("Workbook"), QStringLiteral("Other"), n.k);
        QStringList notes;
        QString why;
        const QByteArray stream = salvageXlsStream(file, Limits(), &notes, &why);
        QVERIFY2(!stream.isEmpty(), qPrintable(why));
        const QString said = notes.join(QLatin1Char('\n'));
        const QRegularExpressionMatch row = QRegularExpression(QStringLiteral("In sheet \"A\", from row (\\d+) on")).match(said);
        QVERIFY2(row.hasMatch() && said.contains(QLatin1String("Compare it with a backup")), qPrintable(said));
        QVERIFY2(row.captured(1).toInt() > 1 && row.captured(1).toInt() < n.rows, qPrintable(said));
        QVERIFY2(!said.contains(QLatin1String("ends where it should")) && !said.contains(QLatin1String("read whole")), qPrintable(said));
    }

    // A neighbor whose cells fall inside the sheet's dimensions cannot be told by its form: they are shown, and the notes say where the part that was not checked begins.
    void aNeighborInsideTheDimensionsIsSaidNotHidden()
    {
        const XlsNeighbor n = xlsNeighbor(600, 100);
        const QByteArray file = cfbdamage::neighborAfterBrokenLink(n.placed, QStringLiteral("Workbook"), QStringLiteral("Other"), n.k);
        QStringList notes;
        QString why;
        const QByteArray stream = salvageXlsStream(file, Limits(), &notes, &why);
        QVERIFY2(!stream.isEmpty(), qPrintable(why));
        const QString said = notes.join(QLatin1Char('\n'));
        QVERIFY2(said.contains(QLatin1String("In sheet \"A\", from row ")) && said.contains(QLatin1String("Compare it with a backup")), qPrintable(said));
        QVERIFY2(!said.contains(QLatin1String("ends where it should")) && !said.contains(QLatin1String("read whole")), qPrintable(said));
    }

    // A neighbor that is a whole workbook (its own globals begin record) after a guessed join: the workbook still opens, and nothing of the neighbor is made a cell of the sheet.
    void aWholeWorkbookAfterAJoinIsNoCellOfTheSheet()
    {
        const XlsNeighbor n = xlsNeighbor(600);
        jp::cfb::File f;
        QVERIFY(jp::cfb::read(n.good, &f));
        Book other;
        QByteArray cells;
        for (int r = 0; r < 700; ++r) cells += number(r, 0, 9000 + r);
        other.sheet(QStringLiteral("B"), dimensions(700, 1) + cells);
        for (jp::cfb::Entry &e : f.entries)
            if (e.name == QLatin1String("Other")) e.data = other.stream();
        const QByteArray good = jp::cfb::write(f);
        const QByteArray placed = cfbdamage::placeAfter(good, QStringLiteral("Workbook"), QStringLiteral("Other"), n.k);
        const QByteArray file = cfbdamage::neighborAfterBrokenLink(placed, QStringLiteral("Workbook"), QStringLiteral("Other"), n.k);
        QStringList notes;
        QString why;
        const QByteArray stream = salvageXlsStream(file, Limits(), &notes, &why);
        QVERIFY2(!stream.isEmpty(), qPrintable(why));
        Workbook wb;
        QVERIFY2(wb.openBinary(stream, &why), qPrintable(why));
        Sheet sh;
        wb.readSheet(0, &sh);
        QVERIFY(shown(wb, sh, QStringLiteral("A1")) == QLatin1String("n:0"));
    }

    // The work of leaving out what lies across guessed joins is one pass over the records and the joins: counted at 1, 2, and 4 MB it grows with the size and no faster. The sheet holds
    // one entry continued by a run of tiny records, the shape that made a walk of the run for every join quadratic, and every other link of the chain is broken, so a join falls in every other sector.
    void theWorkAcrossJoinsGrowsInStepWithTheFile()
    {
        QVector<qint64> steps, bytes;
        for (int mb : {1, 2, 4}) {
            QByteArray cells;
            cells += number(0, 0, 1);
            for (int k = 0; k < mb * 1024 * 1024 / 8; ++k) cells += rec(0x003C, QByteArray(4, 'c'));   // (one entry of a million continuation records)
            Book b;
            b.sheet(QStringLiteral("A"), dimensions(60000, 200) + cells);
            jp::cfb::File f;
            jp::cfb::Entry root;
            root.type = jp::cfb::Entry::Root;
            root.name = QStringLiteral("Root Entry");
            f.entries.push_back(root);
            jp::cfb::Entry e;
            e.type = jp::cfb::Entry::Stream;
            e.name = QStringLiteral("Workbook");
            e.data = b.stream();
            f.entries[0].children << 1;
            f.entries << e;
            QByteArray file = jp::cfb::write(f);
            const QList<quint32> c = cfbdamage::sectorsOf(file, QStringLiteral("Workbook"));
            for (int i = 1; i < c.size(); i += 2) cfbdamage::fatSet(file, c[i], 0x00FFFFF0);
            XlsSalvageWork w;
            QStringList notes;
            QString why;
            const QByteArray out = salvageXlsStream(file, Limits(), &notes, &why, &w);
            QVERIFY2(!out.isEmpty(), qPrintable(why));
            QVERIFY(w.joinSteps > c.size() / 4);   // (the joins were met)
            QVERIFY2(w.joinSteps <= w.streamBytes / 4 + c.size() * 2, qPrintable(QStringLiteral("%1 MB: %2 steps for %3 bytes").arg(mb).arg(w.joinSteps).arg(w.streamBytes)));
            steps << w.joinSteps;
            bytes << w.streamBytes;
        }
        for (int i = 1; i < 3; ++i) {
            const double growth = double(steps[i]) / double(steps[i - 1]), size = double(bytes[i]) / double(bytes[i - 1]);
            QVERIFY2(growth < size * 1.15, qPrintable(QStringLiteral("steps grew %1 times for %2 times the bytes").arg(growth).arg(size)));
        }
    }

    // A link of the tables that can't be read is guessed, and the cell that lies across the join is shown, as the program did before; the notes name the sheet and the row of that cell, where what
    // was not checked begins, and do not say the sheets end where they should.
    void aCellAcrossAGuessedJoinIsShownAndItsRowNamed()
    {
        const int rows = 600;
        QByteArray f = xlsOfRows(rows);
        jp::cfb::File was;
        QVERIFY(jp::cfb::read(f, &was));
        const QByteArray stream = was.stream(QStringLiteral("Workbook"));
        const QList<quint32> c = cfbdamage::sectorsOf(f, QStringLiteral("Workbook"));
        // (the first sector from the 5th on that begins in the middle of a number cell)
        int m = 5, row = -1;
        for (; m < c.size() - 2; ++m) {
            qsizetype at = 0;
            bool inside = false;
            while (at + 4 <= stream.size() && at < m * 512) {
                const int id = quint8(stream[at]) | quint8(stream[at + 1]) << 8, len = quint8(stream[at + 2]) | quint8(stream[at + 3]) << 8;
                if (at < m * 512 && m * 512 < at + 4 + len) {
                    inside = id == 0x0203;
                    row = quint8(stream[at + 4]) | quint8(stream[at + 5]) << 8;
                }
                at += 4 + len;
            }
            if (inside) break;
        }
        QVERIFY(m < c.size() - 2);
        cfbdamage::fatSet(f, c[m - 1], 0x00FFFFF0);
        const XlsOutcome o = xlsOutcomeOf(f, rows);
        QVERIFY2(!o.refused, qPrintable(o.why));
        QCOMPARE(o.wrong, 0);
        QCOMPARE(o.missing, 0);
        QCOMPARE(o.right, rows * 2);
        const QString said = o.notes.join(QLatin1Char('\n'));
        QVERIFY2(said.contains(QStringLiteral("In sheet \"A\", from row %1 on, and in any sheet that comes after it, this data was pieced together from a damaged file.").arg(row + 1)), qPrintable(said));
        QVERIFY2(!said.contains(QLatin1String("ends where it should")) && !said.contains(QLatin1String("read whole")) && !said.contains(QLatin1String("left out")), qPrintable(said));   // (nothing is said to be whole beside a guess)
    }

    // A stretch of damage in the middle of the first sheet: that sheet keeps the cells before it, and the sheets after it, which the globals place by their own offsets, are kept whole.
    void sheetsAfterADamagedStretchAreKept()
    {
        Book b;
        for (int i = 0; i < 3; ++i) {
            QByteArray cells;
            for (int r = 0; r < 100; ++r) cells += number(r, 0, i * 1000 + r);
            b.sheet(QStringLiteral("S%1").arg(i), cells);
        }
        QByteArray stream = b.stream();
        const qsizetype second = stream.indexOf(QByteArray("\x09\x08\x10\x00", 4), stream.indexOf(QByteArray("\x09\x08\x10\x00", 4), 4) + 1);   // (the 2nd sheet's begin record)
        QVERIFY(second > 0);
        const qsizetype first = stream.indexOf(QByteArray("\x09\x08\x10\x00", 4), 12 + 4);
        QVERIFY(first > 0 && first < second);
        // (one cell's record gets an id that no record has: the stretch is not records to a reader that walks them, and the reader steps over it by its length)
        qsizetype at = first;
        while (at < first + 600) at += 4 + (quint8(stream[at + 2]) | quint8(stream[at + 3]) << 8);
        stream[at] = char(0xFF);
        stream[at + 1] = char(0x3F);
        const QByteArray raw = QByteArray(37, 'j') + stream + QByteArray(100, '\0');
        QStringList notes;
        QString why;
        const QByteArray got = salvageXlsStream(raw, Limits(), &notes, &why);
        QVERIFY2(!got.isEmpty(), qPrintable(why));
        Workbook wb;
        QVERIFY2(wb.openBinary(got, &why), qPrintable(why));
        QCOMPARE(int(wb.info().sheets.size()), 3);
        Sheet s0, s1, s2;
        wb.readSheet(0, &s0);
        QVERIFY(wb.readSheet(1, &s1));
        QVERIFY(wb.readSheet(2, &s2));
        QCOMPARE(shown(wb, s1, QStringLiteral("A100")), QStringLiteral("n:%1").arg(1099));
        QCOMPARE(shown(wb, s2, QStringLiteral("A100")), QStringLiteral("n:%1").arg(2099));
        QCOMPARE(shown(wb, s0, QStringLiteral("A1")), QStringLiteral("n:0"));
        QCOMPARE(shown(wb, s0, QStringLiteral("A100")), QStringLiteral("n:99"));   // (the first sheet's cells after the stretch are read too)
    }

    // The sectors are out of order and the tables say nothing (zeroed): the cells before the first sector out of place are kept, no cell after it is made up, and the notes say how far the rows go.
    void sectorsOutOfOrderWithNoTablesKeepOnlyWhatIsBeforeThem()
    {
        const int rows = 600;
        QByteArray f = xlsOfRows(rows);
        const QList<quint32> c = cfbdamage::sectorsOf(f, QStringLiteral("Workbook"));
        QVERIFY(c.size() > 20);
        const QByteArray one = f.mid(cfbdamage::sectorAt(int(c[10])), 512), two = f.mid(cfbdamage::sectorAt(int(c[11])), 512);
        f.replace(cfbdamage::sectorAt(int(c[10])), 512, two);
        f.replace(cfbdamage::sectorAt(int(c[11])), 512, one);
        for (quint32 n : c) cfbdamage::fatSet(f, n, 0xFFFFFFFF);
        const XlsOutcome o = xlsOutcomeOf(f, rows);
        QVERIFY2(!o.refused, qPrintable(o.why));
        QVERIFY2(o.wrong <= 1, qPrintable(QString::number(o.wrong)));   // (the one record that is joined to the sector that is not its own may read wrong: the tables that would say are gone)
        QVERIFY(o.right >= 2 * 100 && o.right < 2 * 400);   // (the sectors before the tenth, and nothing of what is after the eleventh)
        const QString said = o.notes.join(QLatin1Char('\n'));
        QVERIFY2(said.contains(QLatin1String("was cut short: its rows down to row ")), qPrintable(said));
        const QRegularExpressionMatch row = QRegularExpression(QStringLiteral("down to row (\\d+) ")).match(said);
        QVERIFY2(row.hasMatch() && std::abs(row.captured(1).toInt() - (o.right + o.wrong + 1) / 2) <= 40, qPrintable(said + QString::number(o.right)));   // (a cell is left out at each join)
    }

    // A file cut in the middle of its only sheet says which rows were recovered; the tables were guessed, so it does not say the formats came whole.
    void aSheetCutShortSaysHowFarItsRowsGo()
    {
        const int rows = 600;
        const QByteArray cut = cfbdamage::cuts(xlsOfRows(rows))[1].file;   // (50 percent)
        const XlsOutcome o = xlsOutcomeOf(cut, rows);
        QVERIFY2(!o.refused, qPrintable(o.why));
        QCOMPARE(o.wrong, 0);
        const QString said = o.notes.join(QLatin1Char('\n'));
        const QRegularExpressionMatch row = QRegularExpression(QStringLiteral("Sheet \"A\" was cut short: its rows down to row (\\d+) were recovered")).match(said);
        QVERIFY2(row.hasMatch() && std::abs(row.captured(1).toInt() - (o.right + 1) / 2) <= 40, qPrintable(said));   // (a cell is left out at each join)
        QVERIFY2(!said.contains(QLatin1String("were recovered.")) && !said.contains(QLatin1String("read whole")) && said.contains(QLatin1String("pieced together from a damaged file")), qPrintable(said));
    }

    // Many sheets lost with the end of the file: the report lists the first few and says there are more, and the records walked to tell them apart stay inside the bound.
    void theReportOfManyDamagedSheetsIsBounded()
    {
        Book b;
        for (int i = 0; i < 30; ++i) {
            QByteArray cells;
            for (int r = 0; r < 100; ++r) cells += number(r, 0, r);
            b.sheet(QStringLiteral("S%1").arg(i), cells);
        }
        const QByteArray stream = b.stream();
        // (the file ends in the middle of the 10th sheet: that one is cut short, and the 20 after it are gone)
        qsizetype from = 0;
        for (int i = 0; i < 10; ++i) from = stream.indexOf(QByteArray("\x09\x08\x10\x00", 4), from + 1);
        QVERIFY(from > 0);
        const QByteArray cut = stream.left(from + 300);
        QStringList notes;
        QString why;
        XlsSalvageWork work;
        const QByteArray got = salvageXlsStream(cut, Limits(), &notes, &why, &work);
        QVERIFY2(!got.isEmpty(), qPrintable(why));
        {   // (the counts belong to the call: a second call with its own object counts the same, and neither sees the other's)
            XlsSalvageWork again;
            QStringList notes2;
            salvageXlsStream(cut, Limits(), &notes2, &why, &again);
            QCOMPARE(again.recordsWalked, work.recordsWalked);
            QCOMPARE(again.sheetsRead, work.sheetsRead);
        }
        QCOMPARE(work.sheetsRead, 1);   // (the one cut short is read for how far its rows go; the lost ones have nothing to read)
        QVERIFY2(work.recordsWalked > 0 && work.recordsWalked <= 5 * qint64(got.size()) + (3 << 20), qPrintable(QString::number(work.recordsWalked)));
        const QString said = notes.join(QLatin1Char('\n'));
        QCOMPARE(said.count(QLatin1String("was cut short")), 1);
        QCOMPARE(said.count(QLatin1String("is empty, because")), kSalvageSheetsReported - 1);   // (the report lists the first 8 that are damaged or lost, and says there are more)
        QVERIFY2(said.contains(QLatin1String("More sheets were damaged or lost than are listed here.")), qPrintable(said));
    }

    // A stream found by its first record, in a file with something after it that is not records, is kept to its records (the end of what the container gave is not taken for the workbook's).
    void whatFollowsTheRecordsOfARepairedStreamIsLeftOut()
    {
        Book b;
        b.sheet(QStringLiteral("A"), number(0, 0, 7));
        const QByteArray raw = QByteArray(37, 'j') + b.stream() + QByteArray(1000, char(0xFF));
        QStringList notes;
        QString why;
        QCOMPARE(salvageXlsStream(raw, Limits(), &notes, &why), b.stream());
        // (zeros after the records are the padding of a sector and are not a loss)
        QCOMPARE(salvageXlsStream(QByteArray(37, 'j') + b.stream() + QByteArray(100, '\0'), Limits(), &notes, &why).left(b.stream().size()), b.stream());
    }

    // A developer's hook, not a test: JO_REPAIR_TABLE names a file the outcome of each kind of damage is appended to.
    void repairTable()
    {
        const QString out = qEnvironmentVariable("JO_REPAIR_TABLE");
        if (out.isEmpty()) QSKIP("JO_REPAIR_TABLE is not set");
        QFile log(out);
        QVERIFY(log.open(QIODevice::Append | QIODevice::Text));
        const int rows = 600;
        const QByteArray big = xlsOfRows(rows, {QStringLiteral("Other")});
        QList<cfbdamage::Variant> all = cfbdamage::sectorDamage(big, QStringLiteral("Workbook"), QStringLiteral("Other"));
        all += cfbdamage::cuts(big);
        all += cfbdamage::headerDamage(big);
        const QByteArray small = xlsOfRows(30);
        all += cfbdamage::miniDamage(small);
        for (const cfbdamage::Variant &v : std::as_const(all)) {
            const int n = v.id.startsWith(QLatin1Char('g')) ? 30 : rows;
            const XlsOutcome o = xlsOutcomeOf(v.file, n);
            log.write(QStringLiteral("xls|%1|%2|plain %3|%4|right %5 missing %6 wrong %7|%8\n").arg(v.id, v.what, o.plainOpens ? QStringLiteral("opens") : QStringLiteral("refuses"),
                          o.refused ? QStringLiteral("REFUSED: ") + o.why : QStringLiteral("opened")).arg(o.right).arg(o.missing).arg(o.wrong).arg(o.notes.join(QLatin1Char(' '))).toUtf8());
        }
    }
};

JP_TEST_CLASS(SheetXlsTests)
#include "tst_sheet_xls.moc"
