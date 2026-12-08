// Tests of the pivot tables of an OpenDocument spreadsheet (the data-pilot-table elements): none is kept yet, so each is counted and told when the file opens and again in the list of what a
// copy lacks, and the cells each shows come in as the ordinary cells they are in the file. The documents are built in memory by odshelpers, in the shapes the other program writes.
#include "odshelpers.h"

#include "core/syslocale.h"
#include "sheet/foreignbook.h"
#include "sheet/ods.h"
#include "sheet/oldsave.h"
#include "sheet/odspivot.h"
#include "sheet/pivot.h"
#include "sheet/pivotbook.h"
#include "sheet/xlsxsave.h"

namespace {

QString pivot(const QString &name, const QString &fields, const QString &target = QStringLiteral("Data.G2:Data.H4"), const QString &source = QStringLiteral("<table:source-cell-range table:cell-range-address=\"Data.A1:Data.D6\"/>"), const QString &attrs = QString())
{
    return QStringLiteral("<table:data-pilot-table table:name=\"%1\" table:application-data=\"\" table:target-range-address=\"%2\"%5>%3%4</table:data-pilot-table>").arg(name, target, source, fields, attrs);
}

QString field(const QString &name, const QString &orientation, const QString &function = QStringLiteral("auto"), const QString &level = QString(), const QString &after = QString())
{
    return QStringLiteral("<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"%2\" table:used-hierarchy=\"-1\" table:function=\"%3\"><table:data-pilot-level>%4</table:data-pilot-level>%5</table:data-pilot-field>")
        .arg(name, orientation, function, level, after);
}

QString members(const QString &name, bool shown = false) { return QStringLiteral("<table:data-pilot-members><table:data-pilot-member table:name=\"%1\" table:display=\"%2\" table:show-details=\"true\"/></table:data-pilot-members>").arg(name, shown ? QStringLiteral("true") : QStringLiteral("false")); }

// A list in A1:D6 (Region, Product, Qty, Amount), and cells a pivot over it shows at G2 (ordinary cells).
QString sheetWith(const QString &name, const QString &pivots)
{
    auto line = [](const char *r, const char *p, double q, double a) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(q) + floatCell(a) + emptyCell(QStringLiteral("table:number-columns-repeated=\"2\"")) + stringCell(QStringLiteral("shown")) + floatCell(90)); };
    const QString head = row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Qty")) + stringCell(QStringLiteral("Amount")));
    return table(name, columns(8) + head + line("East", "Pen", 3, 30) + line("East", "Ink", 5, 50) + line("West", "Pen", 2, 20) + line("West", "Ink", 7, 70) + line("North", "Pen", 4, 44)
                           + (pivots.isEmpty() ? QString() : QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(pivots)));
}

// What the window's save adds for the tables made here (EditSession's save): the parts of each new table and cache.
SaveChanges addedPivotsOf(const Workbook &wb)
{
    SaveChanges changes;
    QStringList names;
    for (const SheetEntry &se : wb.info().sheets) names << (se.deleted ? QString() : se.name);
    PivotBook &pb = wb.pivots();
    for (const PivotBook::AddedParts &a : pb.addedParts(names)) {
        SaveChanges::AddedPivot added;
        added.sheet = a.sheet;
        added.tablePart = a.tablePart;
        added.definitionPart = a.definitionPart;
        added.recordsPart = a.recordsPart;
        added.newCache = a.newCache;
        added.table = pb.tableProducer(a.table);
        if (a.newCache) {
            added.definition = pb.definitionProducer(a.cache, names);
            added.records = pb.recordsProducer(a.cache);
        }
        changes.addedPivots.push_back(std::move(added));
    }
    return changes;
}

bool openIt(const QByteArray &bytes, Workbook *wb, QString *why, const QString &name = QStringLiteral("pivot.ods")) { return openBytes(bytes, name, wb, why); }

Sheet sheetOf(const Workbook &wb, int index = 0)
{
    Sheet s;
    wb.readSheet(index, &s);
    return s;
}

QStringList toldOf(const Workbook &wb)
{
    for (int i = 0; i < wb.info().sheets.size(); ++i) sheetOf(wb, i);
    return wb.skippedFeatures() + wb.foreignBook()->changed();
}

// The notices that are about pivot tables.
QStringList pivotNotices(const QStringList &all)
{
    QStringList out;
    for (const QString &s : all)
        if (s.contains(QLatin1String("pivot table"))) out << s;
    return out;
}

} // namespace

class SheetOdsPivotTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // Each basic shape of a pivot table is read as a table of the model (nothing is told), and the cells it shows (ordinary cells in the file) come in as they are.
    void everyBasicShapeIsRead()
    {
        struct Shape { QString fields, attrs; int rows, cols, data, pages; double total; };
        const QString region = field(QStringLiteral("Region"), QStringLiteral("row")), product = field(QStringLiteral("Product"), QStringLiteral("column")), amount = field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum"));
        const Shape shapes[] = {
            {region + amount, QString(), 1, 0, 1, 0, 214},
            {region + product + amount, QString(), 1, 1, 1, 0, 214},
            {region + field(QStringLiteral("Qty"), QStringLiteral("data"), QStringLiteral("sum")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("average")), QString(), 1, 0, 2, 0, 0},
            {field(QStringLiteral("Region"), QStringLiteral("page")) + field(QStringLiteral("Product"), QStringLiteral("row")) + amount, QString(), 1, 0, 1, 1, 214},
            {region + field(QStringLiteral("Qty"), QStringLiteral("data"), QStringLiteral("count")), QString(), 1, 0, 1, 0, 0},
            {region + product + amount, QStringLiteral(" table:grand-total=\"none\""), 1, 1, 1, 0, 0},
            {field(QStringLiteral("Region"), QStringLiteral("row"), QStringLiteral("auto"), members(QStringLiteral("North"))) + amount, QString(), 1, 0, 1, 0, 170},
        };
        for (const Shape &sh : shapes) {
            Workbook wb;
            QString why;
            QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), pivot(QStringLiteral("pv"), sh.fields, QStringLiteral("Data.G2:Data.H4"), QStringLiteral("<table:source-cell-range table:cell-range-address=\"Data.A1:Data.D6\"/>"), sh.attrs)))), &wb, &why), qPrintable(why));
            const Sheet s = sheetOf(wb);
            QCOMPARE(shown(wb, s, QStringLiteral("G2")), QStringLiteral("i:shown"));   // (the cells of the sheet come in as they are)
            QCOMPARE(shown(wb, s, QStringLiteral("H2")), QStringLiteral("n:90"));
            QVERIFY2(pivotNotices(toldOf(wb)).isEmpty(), qPrintable(pivotNotices(toldOf(wb)).join(QLatin1Char('|'))));
            PivotBook &pb = wb.pivots();
            QCOMPARE(pb.tableCount(), 1);
            const PivotTable &t = *pb.table(0).table;
            QCOMPARE(int(t.rowFields.size()), sh.rows);
            QCOMPARE(int(t.colFields.size()) - (t.colFields.contains(-2) ? 1 : 0), sh.cols);
            QCOMPARE(int(t.dataFields.size()), sh.data);
            QCOMPARE(int(t.pageFields.size()), sh.pages);
            QCOMPARE(t.name, QStringLiteral("pv"));
            PivotGrid grid;
            QString problem;
            QVERIFY2(computePivot(t, *pb.cache(pb.table(0).cache).cache, &grid, &problem), qPrintable(problem));
            if (sh.total > 0) {
                bool found = false;
                for (const PivotCell &c : grid.cells) found = found || (c.kind == PivotCell::Number && c.number == sh.total);
                QVERIFY(found);
            }
        }
        // the functions, the grand totals, the hidden item
        Workbook wb;
        QString why;
        const QString f = field(QStringLiteral("Region"), QStringLiteral("row"), QStringLiteral("auto"), members(QStringLiteral("North"))) + field(QStringLiteral("Qty"), QStringLiteral("data"), QStringLiteral("count")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("average"));
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), pivot(QStringLiteral("pv"), f, QStringLiteral("Data.G2:Data.H4"), QStringLiteral("<table:source-cell-range table:cell-range-address=\"Data.A1:Data.D6\"/>"), QStringLiteral(" table:grand-total=\"row\""))))), &wb, &why), qPrintable(why));
        const PivotTable &t = *wb.pivots().table(0).table;
        QCOMPARE(t.dataFields[0].subtotal, QStringLiteral("count"));
        QCOMPARE(t.dataFields[1].subtotal, QStringLiteral("average"));
        QVERIFY(t.rowGrandTotals);   // (the line at the bottom)
        QVERIFY(!t.colGrandTotals);
        int hidden = 0;
        for (const PivotTableItem &it : t.fields[0].items) hidden += it.hidden && it.t.isEmpty() ? 1 : 0;
        QCOMPARE(hidden, 1);
    }

    // What the model cannot hold is told at open, with the reason, and its cells stay ordinary cells; the others are read.
    void whatCannotBeHeldIsToldWithTheReason()
    {
        const QString ok = field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum"));
        const QString db = pivot(QStringLiteral("db"), field(QStringLiteral("Region"), QStringLiteral("row")), QStringLiteral("Data.G2:Data.H4"), QStringLiteral("<table:database-source-table table:database-name=\"x\" table:database-table-name=\"t\"/>"));
        const QString filtered = pivot(QStringLiteral("fl"), ok, QStringLiteral("Data.G2:Data.H4"), QStringLiteral("<table:source-cell-range table:cell-range-address=\"Data.A1:Data.D6\"><table:filter table:condition-source=\"self\"/></table:source-cell-range>"));
        const QString grouped = pivot(QStringLiteral("gr"), field(QStringLiteral("Region"), QStringLiteral("row"), QStringLiteral("auto"), QString(), QStringLiteral("<table:data-pilot-groups table:source-field-name=\"Region\"/>")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum")));
        const QString top = pivot(QStringLiteral("tp"), field(QStringLiteral("Region"), QStringLiteral("row"), QStringLiteral("auto"), QStringLiteral("<table:data-pilot-display-info table:enabled=\"true\" table:data-field=\"Amount\" table:member-count=\"1\" table:display-member-mode=\"from-top\"/>")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum")));
        const QString missing = pivot(QStringLiteral("ms"), field(QStringLiteral("Nothing"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum")));
        const QString held = pivot(QStringLiteral("good"), ok);
        const QString cases[] = {db, filtered, grouped, top, missing};
        const char *because[] = {"data from outside the workbook", "a filter on the data", "grouping", "the top or bottom items", "a field that is not in the data"};
        for (int i = 0; i < 5; ++i) {
            Workbook wb;
            QString why;
            QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), cases[i] + held))), &wb, &why), qPrintable(why));
            QCOMPARE(wb.pivots().tableCount(), 1);   // (only the one that can be held)
            const QStringList told = pivotNotices(toldOf(wb));
            QCOMPARE(told.size(), 1);
            QVERIFY2(told.first().contains(QLatin1String("the setup of 1 of the 2 pivot tables in the file (because of ") + QLatin1String(because[i]) + QLatin1String("; their cells stay as ordinary cells)")), qPrintable(told.first()));
            QCOMPARE(shown(wb, sheetOf(wb), QStringLiteral("H2")), QStringLiteral("n:90"));
        }
    }

    // A pivot table kept is written by an .ods copy (the same fields, functions, and hidden item come back), and the .xlsx form keeps it as a pivot table.
    void aCopyKeepsTheTable()
    {
        const QString f = field(QStringLiteral("Region"), QStringLiteral("row"), QStringLiteral("auto"), members(QStringLiteral("North"))) + field(QStringLiteral("Product"), QStringLiteral("column")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("average"));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), pivot(QStringLiteral("pv"), f)))), &wb, &why), qPrintable(why));
        QByteArray ods;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QVERIFY2(pivotNotices(report.notKept).isEmpty(), qPrintable(pivotNotices(report.notKept).join(QLatin1Char('|'))));
        Workbook again;
        QVERIFY2(openIt(ods, &again, &why), qPrintable(why));
        QVERIFY(pivotNotices(toldOf(again)).isEmpty());
        QCOMPARE(again.pivots().tableCount(), 1);
        const PivotTable &a = *wb.pivots().table(0).table, &b = *again.pivots().table(0).table;
        QCOMPARE(b.name, a.name);
        QCOMPARE(b.rowFields, a.rowFields);
        QCOMPARE(b.colFields, a.colFields);
        QCOMPARE(b.dataFields.size(), a.dataFields.size());
        QCOMPARE(b.dataFields[0].subtotal, QStringLiteral("average"));
        QCOMPARE(b.ref, a.ref);
        int hidden = 0;
        for (const PivotTableItem &it : b.fields[0].items) hidden += it.hidden && it.t.isEmpty() ? 1 : 0;
        QCOMPARE(hidden, 1);
        // the .xlsx form
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, addedPivotsOf(wb), &xlsx, &why), qPrintable(why));
        Workbook x;
        QVERIFY2(openIt(xlsx, &x, &why, QStringLiteral("pivot.xlsx")), qPrintable(why));
        QCOMPARE(x.pivots().tableCount(), 1);
        QVERIFY(x.pivots().table(0).table);
        QCOMPARE(x.pivots().table(0).table->dataFields[0].subtotal, QStringLiteral("average"));
        // a workbook with no pivot table saves the same bytes as before: no element is written
        Workbook none;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), QString()))), &none, &why), qPrintable(why));
        QByteArray plain;
        QVERIFY2(saveOds(none, &plain, nullptr, &why), qPrintable(why));
        QVERIFY(!QByteArray(plain).contains("data-pilot"));
    }

    // A copy of a table the .ods form cannot hold says so; one with a name of its own for a value says the name is not kept.
    void aCopyTellsWhatItLacks()
    {
        const QString f = field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum"));
        const QString db = pivot(QStringLiteral("db"), field(QStringLiteral("Region"), QStringLiteral("row")), QStringLiteral("Data.G2:Data.H4"), QStringLiteral("<table:source-service table:name=\"s\" table:source-name=\"n\" table:object-name=\"o\"/>"));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), pivot(QStringLiteral("pv"), f) + db))), &wb, &why), qPrintable(why));
        // (.ods: the table not held is told; .xls holds none, so it also says "pivot tables" for the one that is)
        const QStringList odsLacks = pivotNotices(featuresNotInCopy(wb, CopyKind::Ods));
        QVERIFY2(odsLacks.size() == 1 && odsLacks.first().contains(QLatin1String("the setup of 1 of the 2 pivot tables in the file")), qPrintable(odsLacks.join(QLatin1Char('|'))));
        QCOMPARE(pivotNotices(featuresNotInCopy(wb, CopyKind::Xls)).size(), 2);
        QByteArray ods;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QCOMPARE(pivotNotices(report.notKept).size(), 1);
        QByteArray xlsx;
        SaveReport sr;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why, &sr), qPrintable(why));
    }

    // Past the most tables kept, the rest are told (a limit test: it fails when the limit is raised).
    void tablesPastTheLimitAreTold()
    {
        const QString f = field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum"));
        QString many;
        for (int i = 0; i < int(kMaxOdsPivotsHeld) + 5; ++i) many += pivot(QStringLiteral("p%1").arg(i), f);
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), many))), &wb, &why), qPrintable(why));
        QCOMPARE(qint64(wb.pivots().tableCount()), kMaxOdsPivotsHeld);
        const QStringList told = pivotNotices(toldOf(wb));
        QCOMPARE(told.size(), 1);
        QVERIFY2(told.first().contains(QLatin1String("the setup of 5 of the 205 pivot tables")), qPrintable(told.first()));
    }

    // Tables over the same cells share one cache (it is made once), so many tables cost one source. Fails when each table has a cache of its own.
    void tablesOverTheSameCellsShareOneCache()
    {
        const QString f = field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum"));
        QString many;
        for (int i = 0; i < 30; ++i) many += pivot(QStringLiteral("p%1").arg(i), f, QStringLiteral("Data.G%1:Data.H%2").arg(2 + i * 6).arg(5 + i * 6));
        many += pivot(QStringLiteral("other"), f, QStringLiteral("Data.J2:Data.K5"), QStringLiteral("<table:source-cell-range table:cell-range-address=\"Data.A1:Data.D5\"/>"));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), many))), &wb, &why), qPrintable(why));
        QCOMPARE(wb.pivots().tableCount(), 31);
        QCOMPARE(wb.pivots().cacheCount(), 2);   // (the one over A1:D6 and the one over A1:D5)
        QCOMPARE(wb.pivots().table(0).cache, wb.pivots().table(29).cache);
        QVERIFY(pivotNotices(toldOf(wb)).isEmpty());
    }

    // The cells of the caches made are bound all together: a table past the limit is told as not held, and the ones before it are kept. Fails when the limit is removed: all three are held.
    void theCellsOfAllTheCachesAreBound()
    {
        const int columns = 2000;   // (the most fields a table has)
        QString names, values;
        for (int c = 0; c < columns; ++c) {
            names += stringCell(QStringLiteral("c%1").arg(c));
            values += floatCell(c % 7);
        }
        const QString f = field(QStringLiteral("c0"), QStringLiteral("row")) + field(QStringLiteral("c1"), QStringLiteral("data"), QStringLiteral("sum"));
        // three sources of about 10 million cells each, none the same as another (a row more or fewer): 30 million in all, past the 20 million the caches may hold together
        QString tables;
        for (int i = 0; i < 3; ++i)
            tables += pivot(QStringLiteral("t%1").arg(i), f, QStringLiteral("Data.A%1:Data.B%2").arg(6000 + i * 10).arg(6005 + i * 10), QStringLiteral("<table:source-cell-range table:cell-range-address=\"Data.A1:Data.BXX%1\"/>").arg(4999 - i));
        const QString sheet = table(QStringLiteral("Data"), QStringLiteral("<table:table-column table:number-columns-repeated=\"%1\"/>").arg(columns) + row(names) + row(values) + row(values) + QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(tables));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheet)), &wb, &why), qPrintable(why));
        QCOMPARE(wb.pivots().tableCount(), 2);
        const QStringList told = pivotNotices(toldOf(wb));
        QCOMPARE(told.size(), 1);
        QVERIFY2(told.first().contains(QLatin1String("the setup of 1 of the 3 pivot tables")) && told.first().contains(QLatin1String("too much data")), qPrintable(told.first()));
    }

    // A file with no pivot table, an empty list of them, and the elements inside a pivot table tell nothing and count nothing more.
    void nothingIsToldWhereThereIsNoPivot()
    {
        Workbook none, empty;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), QString()))), &none, &why), qPrintable(why));
        QVERIFY(pivotNotices(toldOf(none)).isEmpty());
        QCOMPARE(none.pivots().tableCount(), 0);
        QVERIFY2(openIt(buildOds(contentXml(table(QStringLiteral("Data"), columns(1) + row(floatCell(1)) + QStringLiteral("<table:data-pilot-tables/>")))), &empty, &why), qPrintable(why));
        QVERIFY(pivotNotices(toldOf(empty)).isEmpty());
    }

    // The count stops at a limit (a document is not asked to count what it can multiply), and the notice says "at least 10,000" past it. Fails when the limit is removed: the count would be the number the file has.
    void theCountStopsAtALimit()
    {
        QString many;
        const QString one = QStringLiteral("<table:data-pilot-table table:name=\"p\"/>");
        for (int i = 0; i < 10005; ++i) many += one;
        for (const bool flat : {false, true}) {
            const QString tables = table(QStringLiteral("Data"), columns(1) + row(floatCell(1)) + QStringLiteral("<table:data-pilot-tables>") + many + QStringLiteral("</table:data-pilot-tables>"));
            Workbook wb;
            QString why;
            QVERIFY2(openIt(flat ? buildFods(tables) : buildOds(contentXml(tables)), &wb, &why, flat ? QStringLiteral("p.fods") : QStringLiteral("p.ods")), qPrintable(why));
            const QStringList told = pivotNotices(toldOf(wb));
            QCOMPARE(told.size(), 1);
            QVERIFY2(told.first().contains(QString(QStringLiteral("the file has at least ") + jp::systemLocale().toString(qint64(10000)) + QStringLiteral(";"))), qPrintable(told.first()));
        }
    }
};

JP_TEST_CLASS(SheetOdsPivotTests)
#include "tst_sheet_odspivot.moc"
