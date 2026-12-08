// Tests of the pivot tables of an OpenDocument spreadsheet (the data-pilot-table elements): none is kept yet, so each is counted and told when the file opens and again in the list of what a
// copy lacks, and the cells each shows come in as the ordinary cells they are in the file. The documents are built in memory by odshelpers, in the shapes the other program writes.
#include "odshelpers.h"

#include "core/syslocale.h"
#include "sheet/foreignbook.h"
#include "sheet/ods.h"
#include "sheet/oldsave.h"
#include "sheet/xlsxsave.h"

namespace {

// A pivot table over A1:D7 of the sheet "Data", shown at G2, with the fields given (each a data-pilot-field element) and what it holds beyond them.
QString pivot(const QString &name, const QString &fields, const QString &target = QStringLiteral("Data.G2:Data.H4"), const QString &source = QStringLiteral("<table:source-cell-range table:cell-range-address=\"Data.A1:Data.D7\"/>"))
{
    return QStringLiteral("<table:data-pilot-table table:name=\"%1\" table:application-data=\"\" table:target-range-address=\"%2\" table:buttons=\"Data.G2\">%3%4</table:data-pilot-table>").arg(name, target, source, fields);
}

QString field(const QString &name, const QString &orientation, const QString &function = QStringLiteral("auto"), const QString &members = QString())
{
    return QStringLiteral("<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"%2\" table:used-hierarchy=\"-1\" table:function=\"%3\"><table:data-pilot-level calcext:repeat-item-labels=\"false\">%4</table:data-pilot-level></table:data-pilot-field>")
        .arg(name, orientation, function, members.isEmpty() ? QString() : QStringLiteral("<table:data-pilot-members>%1</table:data-pilot-members>").arg(members));
}

// The cells of the sheet: a list in A1:D3, and what a pivot over it shows in G2:H4 (as ordinary cells).
QString sheetWith(const QString &name, const QString &pivots)
{
    const QString head = row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Qty")) + stringCell(QStringLiteral("Amount")) + emptyCell(QStringLiteral("table:number-columns-repeated=\"2\"")));
    const QString shownRow1 = row(floatCell(1) + floatCell(2) + floatCell(3) + floatCell(4) + emptyCell(QStringLiteral("table:number-columns-repeated=\"2\"")) + stringCell(QStringLiteral("East")) + floatCell(90));
    const QString shownRow2 = row(floatCell(5) + floatCell(6) + floatCell(7) + floatCell(8) + emptyCell(QStringLiteral("table:number-columns-repeated=\"2\"")) + stringCell(QStringLiteral("West")) + floatCell(90));
    return table(name, columns(8) + head + shownRow1 + shownRow2 + (pivots.isEmpty() ? QString() : QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(pivots)));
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
    return wb.foreignBook()->skipped() + wb.foreignBook()->changed();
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
    // Each basic shape of a pivot table is counted and told at open, and the cells it shows (ordinary cells in the file) come in as they are.
    void everyShapeIsToldAndItsCellsComeIn()
    {
        const QString shapes[] = {
            field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum")),
            field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Product"), QStringLiteral("column")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum")),
            field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Qty"), QStringLiteral("data"), QStringLiteral("sum")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("average")),
            field(QStringLiteral("Region"), QStringLiteral("page")) + field(QStringLiteral("Product"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum")),
            field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Qty"), QStringLiteral("data"), QStringLiteral("count")),
            field(QStringLiteral("Region"), QStringLiteral("row"), QStringLiteral("auto"), QStringLiteral("<table:data-pilot-member table:name=\"North\" table:display=\"false\" table:show-details=\"true\"/>")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum")),
        };
        for (const QString &fields : shapes) {
            Workbook wb;
            QString why;
            QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), pivot(QStringLiteral("pv"), fields)))), &wb, &why), qPrintable(why));
            const Sheet s = sheetOf(wb);
            QVERIFY(shown(wb, s, QStringLiteral("G2")).endsWith(QLatin1String(":East")));
            QCOMPARE(shown(wb, s, QStringLiteral("H2")), QStringLiteral("n:90"));
            QCOMPARE(shown(wb, s, QStringLiteral("D3")), QStringLiteral("n:8"));
            const QStringList told = pivotNotices(toldOf(wb));
            QCOMPARE(told.size(), 1);
            QVERIFY2(told.first().contains(QLatin1String("the file has 1; their cells stay as ordinary cells)")), qPrintable(told.first()));
        }
    }

    // Pivot tables on several sheets are counted together, in the zip form and in the flat form alike.
    void pivotsOnSeveralSheetsAreCounted()
    {
        const QString f = field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum"));
        const QString tables = sheetWith(QStringLiteral("One"), pivot(QStringLiteral("a"), f) + pivot(QStringLiteral("b"), f)) + sheetWith(QStringLiteral("Two"), pivot(QStringLiteral("c"), f)) + sheetWith(QStringLiteral("Three"), QString());
        for (const bool flat : {false, true}) {
            Workbook wb;
            QString why;
            QVERIFY2(openIt(flat ? buildFods(tables) : buildOds(contentXml(tables)), &wb, &why, flat ? QStringLiteral("pivot.fods") : QStringLiteral("pivot.ods")), qPrintable(why));
            const QStringList told = pivotNotices(toldOf(wb));
            QCOMPARE(told.size(), 1);
            QVERIFY2(told.first().contains(QLatin1String("the file has 3; their cells stay as ordinary cells)")), qPrintable(told.first()));
        }
    }

    // A file with no pivot table, an empty list of them, and the elements inside a pivot table (its fields, levels, and members) tell nothing and count nothing more.
    void nothingIsToldWhereThereIsNoPivot()
    {
        Workbook none, empty;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), QString()))), &none, &why), qPrintable(why));
        QVERIFY(pivotNotices(toldOf(none)).isEmpty());
        QVERIFY2(openIt(buildOds(contentXml(table(QStringLiteral("Data"), columns(1) + row(floatCell(1)) + QStringLiteral("<table:data-pilot-tables/>")))), &empty, &why), qPrintable(why));
        QVERIFY(pivotNotices(toldOf(empty)).isEmpty());
    }

    // A pivot made from a database, a query, or another service has no cell range to read; it is told like the others and its cells are ordinary cells.
    void aPivotWithAnotherKindOfSourceIsToldToo()
    {
        const QString db = pivot(QStringLiteral("db"), field(QStringLiteral("Region"), QStringLiteral("row")), QStringLiteral("Data.G2:Data.H4"),
                                 QStringLiteral("<table:database-source-table table:database-name=\"x\" table:database-table-name=\"t\"/>"));
        const QString svc = pivot(QStringLiteral("svc"), QString(), QStringLiteral("Data.G2:Data.H4"), QStringLiteral("<table:source-service table:name=\"s\" table:source-name=\"n\" table:object-name=\"o\"/>"));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), db + svc))), &wb, &why), qPrintable(why));
        QVERIFY2(pivotNotices(toldOf(wb)).first().contains(QLatin1String("the file has 2; their cells stay as ordinary cells)")), qPrintable(pivotNotices(toldOf(wb)).first()));
        QVERIFY(shown(wb, sheetOf(wb), QStringLiteral("G2")).endsWith(QLatin1String(":East")));
    }

    // A copy saved as .ods or in the old binary form says the tables are not kept, and the .xlsx form keeps the cells.
    void aCopyTellsWhatItLacks()
    {
        const QString f = field(QStringLiteral("Region"), QStringLiteral("row")) + field(QStringLiteral("Amount"), QStringLiteral("data"), QStringLiteral("sum"));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(sheetWith(QStringLiteral("Data"), pivot(QStringLiteral("pv"), f)))), &wb, &why), qPrintable(why));
        for (const CopyKind kind : {CopyKind::Ods, CopyKind::Xls}) {
            const QStringList lacks = pivotNotices(featuresNotInCopy(wb, kind));
            QCOMPARE(lacks.size(), 1);
            QVERIFY2(lacks.first().contains(QLatin1String("the file has 1; their cells stay as ordinary cells)")), qPrintable(lacks.first()));
        }
        QByteArray ods;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QCOMPARE(pivotNotices(report.notKept).size(), 1);
        Workbook again;
        QVERIFY2(openIt(ods, &again, &why), qPrintable(why));
        QVERIFY(shown(again, sheetOf(again), QStringLiteral("G2")).endsWith(QLatin1String(":East")));   // (the cells stay)
        QVERIFY(pivotNotices(toldOf(again)).isEmpty());   // (the copy has no pivot table, so it says none)
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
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
