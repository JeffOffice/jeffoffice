// Tests of the pivot table engine: a table worked out from its cache (labels, values, subtotals, grand totals, filters, the three layouts), read again from a
// range of cells (Refresh) and written, and the bounds a hostile file meets. The parts are built in memory.
#include "sheethelpers.h"

#include "sheet/pivot.h"
#include "sheet/pivotbook.h"
#include "sheet/pivotformula.h"
#include "sheet/slicer.h"
#include "../timing.h"
#include "sheet/xlsxsave.h"

#include <QDomDocument>
#include <QElapsedTimer>

namespace {

const char *const kNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";

// Region, Month, Amount: six records.
//   East Jan 10, East Jan 5, East Feb 20, West Jan 7, West Feb 3, West Feb 4
QByteArray cacheDefinition()
{
    return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                          "r:id=\"rId1\" refreshedBy=\"x\" refreshedDate=\"45000\" recordCount=\"6\"><cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:C7\" sheet=\"Data\"/></cacheSource>"
                          "<cacheFields count=\"3\"><cacheField name=\"Region\" numFmtId=\"0\"><sharedItems count=\"2\"><s v=\"East\"/><s v=\"West\"/></sharedItems></cacheField>"
                          "<cacheField name=\"Month\" numFmtId=\"0\"><sharedItems count=\"2\"><s v=\"Jan\"/><s v=\"Feb\"/></sharedItems></cacheField>"
                          "<cacheField name=\"Amount\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"3\" maxValue=\"20\"/></cacheField>"
                          "</cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).toUtf8();
}

QByteArray cacheRecords()
{
    return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"%1\" count=\"6\">"
                          "<r><x v=\"0\"/><x v=\"0\"/><n v=\"10\"/></r><r><x v=\"0\"/><x v=\"0\"/><n v=\"5\"/></r><r><x v=\"0\"/><x v=\"1\"/><n v=\"20\"/></r>"
                          "<r><x v=\"1\"/><x v=\"0\"/><n v=\"7\"/></r><r><x v=\"1\"/><x v=\"1\"/><n v=\"3\"/></r><r><x v=\"1\"/><x v=\"1\"/><n v=\"4\"/></r></pivotCacheRecords>").arg(QLatin1String(kNs)).toUtf8();
}

// The table: Region down the side, Month across (when `columns`), the sum of Amount; `attrs` are the table's, `region` the pivotField of Region.
QByteArray tableDefinition(bool columns, const QString &attrs = QString(), const QString &region = QString(), const QString &dataFieldAttrs = QString(), const QString &pageFields = QString())
{
    const QString regionField = region.isEmpty() ? QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>") : region;
    const QString monthField = columns ? QStringLiteral("<pivotField axis=\"axisCol\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>")
                                       : QStringLiteral("<pivotField compact=\"0\" outline=\"0\" showAll=\"0\"/>");
    return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"PivotTable1\" cacheId=\"1\" dataCaption=\"Values\" compact=\"0\" compactData=\"0\" %2>"
                          "<location ref=\"E3:G8\" firstHeaderRow=\"1\" firstDataRow=\"2\" firstDataCol=\"1\"/><pivotFields count=\"3\">%3%4<pivotField dataField=\"1\" compact=\"0\" outline=\"0\" showAll=\"0\"/></pivotFields>"
                          "<rowFields count=\"1\"><field x=\"0\"/></rowFields>%5%6<dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"2\" %7/></dataFields></pivotTableDefinition>")
        .arg(QLatin1String(kNs), attrs, regionField, monthField, columns ? QStringLiteral("<colFields count=\"1\"><field x=\"1\"/></colFields>") : QString(), pageFields, dataFieldAttrs.isEmpty() ? QStringLiteral("baseField=\"0\" baseItem=\"0\"") : dataFieldAttrs)
        .toUtf8();
}

struct Worked {
    PivotTable table;
    PivotCache cache;
    PivotGrid grid;
    QString why;
    bool ok = false;
};

Worked work(const QByteArray &tableXml, const QByteArray &def = cacheDefinition(), const QByteArray &rec = cacheRecords())
{
    Worked w;
    if (!readPivotCache(def, rec, DateSystem::Date1900, &w.cache, &w.why)) return w;
    if (!readPivotTable(tableXml, &w.table, &w.why)) return w;
    w.ok = computePivot(w.table, w.cache, &w.grid, &w.why);
    return w;
}

QString text(const PivotGrid &g, int r, int c)
{
    const PivotCell &cell = g.at(r, c);
    switch (cell.kind) {
    case PivotCell::Empty: return QString();
    case PivotCell::Number: return QString::number(cell.number, 'g', 15);
    default: return cell.text;
    }
}

QStringList rowText(const PivotGrid &g, int r)
{
    QStringList out;
    for (int c = 0; c < g.cols; ++c) out << text(g, r, c);
    return out;
}

// Region with the calculated item "Both" as its third shared item; the formula is the item's.
QByteArray calcItemDefinition(const QString &formula)
{
    QByteArray def = cacheDefinition();
    def.replace("<s v=\"East\"/><s v=\"West\"/>", "<s v=\"East\"/><s v=\"West\"/><s v=\"Both\"/>");
    def.replace("sharedItems count=\"2\"><s v=\"East", "sharedItems count=\"3\"><s v=\"East");
    def.replace("</cacheFields>", QStringLiteral("</cacheFields><calculatedItems count=\"1\"><calculatedItem field=\"0\" formula=\"%1\"><pivotArea type=\"data\" outline=\"0\" fieldPosition=\"0\"><references count=\"1\">"
                                                "<reference field=\"0\" count=\"1\"><x v=\"2\"/></reference></references></pivotArea></calculatedItem></calculatedItems>").arg(formula).toUtf8());
    return def;
}

QByteArray calcItemTable()
{
    return tableDefinition(true, QString(), QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"4\"><item x=\"0\"/><item x=\"1\"/><item x=\"2\"/><item t=\"default\"/></items></pivotField>"));
}

// Region has "Gap" (East-West) and Month has "Plus" (Jan+1); the file's order of the two items is their solve order (the row's item first when `rowFirst`).
QByteArray twoCalcItemDefinition(bool rowFirst)
{
    QByteArray def = cacheDefinition();
    def.replace("<s v=\"East\"/><s v=\"West\"/>", "<s v=\"East\"/><s v=\"West\"/><s v=\"Gap\"/>");
    def.replace("<s v=\"Jan\"/><s v=\"Feb\"/>", "<s v=\"Jan\"/><s v=\"Feb\"/><s v=\"Plus\"/>");
    def.replace("sharedItems count=\"2\"", "sharedItems count=\"3\"");
    auto item = [](int field, const char *formula) {
        return QStringLiteral("<calculatedItem field=\"%1\" formula=\"%2\"><pivotArea type=\"data\" outline=\"0\" fieldPosition=\"0\"><references count=\"1\"><reference field=\"%1\" count=\"1\"><x v=\"2\"/></reference></references></pivotArea></calculatedItem>")
            .arg(field)
            .arg(QLatin1String(formula));
    };
    const QString rows = item(0, "East-West"), cols = item(1, "Jan+1");
    def.replace("</cacheFields>", ("</cacheFields><calculatedItems count=\"2\">" + (rowFirst ? rows + cols : cols + rows) + "</calculatedItems>").toUtf8());
    return def;
}

QByteArray twoCalcItemTable()
{
    const QString items = QStringLiteral("<items count=\"4\"><item x=\"0\"/><item x=\"1\"/><item x=\"2\"/><item t=\"default\"/></items>");
    return tableDefinition(true, QString(), QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\">") + items + QStringLiteral("</pivotField>"))
        .replace("<pivotField axis=\"axisCol\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items>",
                 ("<pivotField axis=\"axisCol\" compact=\"0\" outline=\"0\" showAll=\"0\">" + items).toUtf8());
}

} // namespace

class SheetPivotTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // The data of a pivot table named by a table or by a defined name (the code the refresh and the checking tool share): a table without its totals row, a name of a range, a name of a name, a name that
    // names itself or another that names it back (ends), and what is not there.
    void aPivotSourceNamedByATableOrANameIsFound()
    {
        const QString table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Sales\" "
                                             "displayName=\"Sales\" ref=\"E1:F4\" totalsRowCount=\"1\"><autoFilter ref=\"E1:F3\"/><tableColumns count=\"2\"><tableColumn id=\"1\" name=\"A\"/><tableColumn id=\"2\" name=\"B\"/></tableColumns></table>");
        const QString names = QStringLiteral("<definedName name=\"Data\">Sheet1!$A$1:$C$5</definedName><definedName name=\"Alias\">Data</definedName><definedName name=\"Self\">Self</definedName>"
                                             "<definedName name=\"Loop1\">Loop2</definedName><definedName name=\"Loop2\">Loop1</definedName><definedName name=\"Nowhere\">Other!$A$1:$B$2</definedName>"
                                             "<definedName name=\"Cell\">Sheet1!$A$1</definedName>");
        const QByteArray bytes = withTables(buildXlsx({worksheet(QString()), worksheet(QString())}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), names), {table});
        Package package;
        Workbook book;
        QString why;
        QVERIFY(package.readLazy(bytes, &why) && book.open(package, &why));
        int sheet = -1;
        CellRange r;
        QVERIFY(pivotNameSource(book, QStringLiteral("data"), &sheet, &r));
        QCOMPARE(sheet, 0);
        QCOMPARE(rangeName(r), QStringLiteral("A1:C5"));
        QVERIFY(pivotNameSource(book, QStringLiteral("Alias"), &sheet, &r));
        QCOMPARE(rangeName(r), QStringLiteral("A1:C5"));
        QVERIFY(pivotNameSource(book, QStringLiteral("Sales"), &sheet, &r));
        QCOMPARE(rangeName(r), QStringLiteral("E1:F3"));   // (the totals row is not data)
        QVERIFY(pivotNameSource(book, QStringLiteral("Cell"), &sheet, &r));
        QVERIFY(!pivotNameSource(book, QStringLiteral("Self"), &sheet, &r));
        QVERIFY(!pivotNameSource(book, QStringLiteral("Loop1"), &sheet, &r));
        QVERIFY(!pivotNameSource(book, QStringLiteral("Nowhere"), &sheet, &r));
        QVERIFY(!pivotNameSource(book, QStringLiteral("Missing"), &sheet, &r));
    }

    // A table with the months across: a label for each region and month, the sum in each cell, a total for each region, and a grand total.
    void aTableIsWorkedOutFromItsCache()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.rows, 5);
        QCOMPARE(w.grid.cols, 4);
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Sum of Amount"), QStringLiteral("Month"), QString(), QString()}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("Region"), QStringLiteral("Jan"), QStringLiteral("Feb"), QStringLiteral("Grand Total")}));
        QCOMPARE(rowText(w.grid, 2), (QStringList{QStringLiteral("East"), QStringLiteral("15"), QStringLiteral("20"), QStringLiteral("35")}));
        QCOMPARE(rowText(w.grid, 3), (QStringList{QStringLiteral("West"), QStringLiteral("7"), QStringLiteral("7"), QStringLiteral("14")}));
        QCOMPARE(rowText(w.grid, 4), (QStringList{QStringLiteral("Grand Total"), QStringLiteral("22"), QStringLiteral("27"), QStringLiteral("49")}));
        QCOMPARE(w.grid.firstDataRow, 2);
        QCOMPARE(w.grid.firstDataCol, 1);
    }

    // The lines of the axes are made as a file has them: the places of the items, and a line for the grand total.
    void theLinesOfTheAxesAreWorkedOut()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.rowItems.size(), 3);
        QCOMPARE(w.grid.rowItems[0].x, (QVector<int>{0}));
        QCOMPARE(w.grid.rowItems[1].x, (QVector<int>{1}));
        QCOMPARE(w.grid.rowItems[2].t, QStringLiteral("grand"));
        QCOMPARE(w.grid.colItems.size(), 3);
        QCOMPARE(w.grid.colItems[2].t, QStringLiteral("grand"));
    }

    // Grand totals can be turned off for either side; a row field with no more fields under it has no subtotal.
    void grandTotalsFollowTheirSwitches()
    {
        Worked w = work(tableDefinition(true, QStringLiteral("rowGrandTotals=\"0\"")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.rows, 4);   // (no row of grand totals)
        QCOMPARE(w.grid.cols, 4);
        w = work(tableDefinition(true, QStringLiteral("colGrandTotals=\"0\"")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.rows, 5);
        QCOMPARE(w.grid.cols, 3);   // (no column of them)
    }

    // The function of the values: count, average, max, min, product, and the deviations and variances.
    void theValuesAreTotaledByTheFunctionTheFieldAsks()
    {
        auto grand = [&](const QString &fn) {
            const Worked w = work(tableDefinition(false, QString(), QString(), QStringLiteral("subtotal=\"%1\" baseField=\"0\" baseItem=\"0\"").arg(fn)));
            if (!w.ok) return QStringLiteral("ERR ") + w.why;
            return text(w.grid, w.grid.rows - 1, w.grid.cols - 1);
        };
        QCOMPARE(grand(QStringLiteral("sum")), QStringLiteral("49"));
        QCOMPARE(grand(QStringLiteral("count")), QStringLiteral("6"));
        QCOMPARE(grand(QStringLiteral("countNums")), QStringLiteral("6"));
        QCOMPARE(grand(QStringLiteral("max")), QStringLiteral("20"));
        QCOMPARE(grand(QStringLiteral("min")), QStringLiteral("3"));
        QCOMPARE(grand(QStringLiteral("product")), QStringLiteral("84000"));
        const double mean = 49.0 / 6.0;
        double sq = 0;
        for (double v : {10., 5., 20., 7., 3., 4.}) sq += (v - mean) * (v - mean);
        QVERIFY(qAbs(grand(QStringLiteral("average")).toDouble() - mean) < 1e-12);
        QVERIFY(qAbs(grand(QStringLiteral("var")).toDouble() - sq / 5) < 1e-10);
        QVERIFY(qAbs(grand(QStringLiteral("varp")).toDouble() - sq / 6) < 1e-10);
        QVERIFY(qAbs(grand(QStringLiteral("stdDev")).toDouble() - std::sqrt(sq / 5)) < 1e-10);
        QVERIFY(qAbs(grand(QStringLiteral("stdDevp")).toDouble() - std::sqrt(sq / 6)) < 1e-10);
    }

    // A hidden item is left out of the table and of its totals; a filter on a page field keeps the records of one item.
    void hiddenItemsAndFiltersLeaveRecordsOut()
    {
        const QString west = QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item h=\"1\" x=\"1\"/><item t=\"default\"/></items></pivotField>");
        Worked w = work(tableDefinition(true, QString(), west));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.rows, 4);
        QCOMPARE(rowText(w.grid, 3), (QStringList{QStringLiteral("Grand Total"), QStringLiteral("15"), QStringLiteral("20"), QStringLiteral("35")}));
        // Month as a filter, on Jan
        const QString page = QStringLiteral("<pageFields count=\"1\"><pageField fld=\"1\" item=\"0\" hier=\"-1\"/></pageFields>");
        QString xml = QString::fromUtf8(tableDefinition(false, QString(), QString(), QString(), page));
        xml.replace(QStringLiteral("<pivotField compact=\"0\" outline=\"0\" showAll=\"0\"/><pivotField dataField"), QStringLiteral("<pivotField axis=\"axisPage\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField><pivotField dataField"));
        w = work(xml.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(text(w.grid, w.grid.rows - 1, w.grid.cols - 1), QStringLiteral("22"));
    }

    // A value shown as a share of the whole, its line, or its column, as an index, or against another item of a field (the difference from it, a percent of it,
    // a percent difference from it, or a running total across the items); the first item is the base for what has no item before it.
    void aValueCanBeShownAsAShareOrAgainstAnotherItem()
    {
        auto grid = [&](const QString &attrs) {
            const Worked w = work(tableDefinition(true, QString(), QString(), attrs));
            [&] { QVERIFY2(w.ok, qPrintable(w.why)); }();
            return w.grid;
        };
        QCOMPARE(rowText(grid(QStringLiteral("showDataAs=\"percentOfTotal\" baseField=\"0\" baseItem=\"0\"")), 2), (QStringList{QStringLiteral("East"), QStringLiteral("0.306122448979592"), QStringLiteral("0.408163265306122"), QStringLiteral("0.714285714285714")}));
        QCOMPARE(rowText(grid(QStringLiteral("showDataAs=\"percentOfRow\" baseField=\"0\" baseItem=\"0\"")), 2), (QStringList{QStringLiteral("East"), QStringLiteral("0.428571428571429"), QStringLiteral("0.571428571428571"), QStringLiteral("1")}));
        QCOMPARE(rowText(grid(QStringLiteral("showDataAs=\"percentOfCol\" baseField=\"0\" baseItem=\"0\"")), 3), (QStringList{QStringLiteral("West"), QStringLiteral("0.318181818181818"), QStringLiteral("0.259259259259259"), QStringLiteral("0.285714285714286")}));
        QCOMPARE(text(grid(QStringLiteral("showDataAs=\"index\" baseField=\"0\" baseItem=\"0\"")), 2, 1), QStringLiteral("0.954545454545455"));
        // against Jan: the difference (the base item itself is blank), then a percent of it, a percent difference from it, and the one before (Feb has Jan, Jan has none)
        QCOMPARE(rowText(grid(QStringLiteral("showDataAs=\"difference\" baseField=\"1\" baseItem=\"0\"")), 2), (QStringList{QStringLiteral("East"), QString(), QStringLiteral("5"), QString()}));
        QCOMPARE(rowText(grid(QStringLiteral("showDataAs=\"percent\" baseField=\"1\" baseItem=\"0\"")), 2), (QStringList{QStringLiteral("East"), QStringLiteral("1"), QStringLiteral("1.33333333333333"), QString()}));
        QCOMPARE(rowText(grid(QStringLiteral("showDataAs=\"percentDiff\" baseField=\"1\" baseItem=\"1048828\"")), 3), (QStringList{QStringLiteral("West"), QString(), QStringLiteral("0"), QString()}));
        QCOMPARE(rowText(grid(QStringLiteral("showDataAs=\"runTotal\" baseField=\"1\" baseItem=\"0\"")), 2), (QStringList{QStringLiteral("East"), QStringLiteral("15"), QStringLiteral("35"), QString()}));
        // written and read again: the base field and item are kept
        Worked w = work(tableDefinition(true, QString(), QString(), QStringLiteral("showDataAs=\"difference\" baseField=\"1\" baseItem=\"1048829\"")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.table.dataFields[0].baseField, 1);
        QCOMPARE(w.table.dataFields[0].baseItem, 1048829);
        const QByteArray out = writePivotTable(tableDefinition(true), w.table, false);
        QVERIFY(out.contains("showDataAs=\"difference\""));
        QVERIFY(out.contains("baseField=\"1\""));
        QVERIFY(out.contains("baseItem=\"1048829\""));
    }

    // A value shown as a rank among the items of a field (largest first or smallest first) or as a percent of the parent row or column total: worked out, written as the value field's
    // extension (pivotShowAs), and read again.
    void aValueCanBeShownAsARankOrAPercentOfItsParent()
    {
        auto shown = [&](const QString &as, PivotGrid *g, Worked *keep = nullptr) {
            Worked w = work(tableDefinition(true, QString(), QString(), QStringLiteral("baseField=\"0\" baseItem=\"0\"")));
            [&] { QVERIFY2(w.ok, qPrintable(w.why)); }();
            w.table.dataFields[0].showDataAs = as;
            w.table.dataFields[0].baseField = 0;
            [&] { QVERIFY2(computePivot(w.table, w.cache, g, &w.why), qPrintable(w.why)); }();
            if (keep) *keep = w;
        };
        PivotGrid g;
        shown(QStringLiteral("rankDescending"), &g);
        QCOMPARE(rowText(g, 2), (QStringList{QStringLiteral("East"), QStringLiteral("1"), QStringLiteral("1"), QStringLiteral("1")}));
        QCOMPARE(rowText(g, 3), (QStringList{QStringLiteral("West"), QStringLiteral("2"), QStringLiteral("2"), QStringLiteral("2")}));
        shown(QStringLiteral("rankAscending"), &g);
        QCOMPARE(rowText(g, 2), (QStringList{QStringLiteral("East"), QStringLiteral("2"), QStringLiteral("2"), QStringLiteral("2")}));
        QCOMPARE(rowText(g, 3), (QStringList{QStringLiteral("West"), QStringLiteral("1"), QStringLiteral("1"), QStringLiteral("1")}));
        // (the rows are at the top level: their parent is the grand total, 22 for Jan, so East is 15/22)
        shown(QStringLiteral("percentOfParentRow"), &g);
        QVERIFY(qAbs(text(g, 2, 1).toDouble() - 15.0 / 22.0) < 1e-12);
        QVERIFY(qAbs(text(g, 3, 2).toDouble() - 7.0 / 27.0) < 1e-12);
        shown(QStringLiteral("percentOfParentCol"), &g);
        QVERIFY(qAbs(text(g, 2, 1).toDouble() - 15.0 / 35.0) < 1e-12);
        // written as the extension, and read again
        Worked w;
        shown(QStringLiteral("rankDescending"), &g, &w);
        const QByteArray out = writePivotTable(tableDefinition(true), w.table, true);
        QVERIFY2(out.contains("pivotShowAs=\"rankDescending\""), out.constData());
        QVERIFY(!out.contains("showDataAs=\"rank"));
        const Worked again = work(out);
        QVERIFY2(again.ok, qPrintable(again.why));
        QCOMPARE(again.table.dataFields[0].showDataAs, QStringLiteral("rankDescending"));
        QCOMPARE(again.table.dataFields[0].baseField, 0);
    }

    // A value shown as a share of the value of its ancestor item in a base field (100% at the base field's own level, empty above it), or as the running total in a base
    // field over that field's whole: worked out with Region and Month nested on the rows, then on the columns, and written as the value field's extension.
    // East: Jan 15, Feb 20 (35); West: Jan 7, Feb 7 (14); all 49.
    void aValueCanBeShownAsAPercentOfAParentOrOfARunningTotal()
    {
        auto nested = [&](bool onColumns, const QString &as, int baseField, bool noRegionTotal = false, Worked *keep = nullptr, const QByteArray &records = cacheRecords()) {
            const QString items = QStringLiteral("<items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items>");
            const QString regionAttrs = noRegionTotal ? QStringLiteral("defaultSubtotal=\"0\"") : QString();
            const QString axis = onColumns ? QStringLiteral("axisCol") : QStringLiteral("axisRow");
            QByteArray xml = tableDefinition(false);
            xml.replace("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\">", QStringLiteral("<pivotField axis=\"%1\" %2 compact=\"0\" outline=\"0\" showAll=\"0\">").arg(axis, regionAttrs).toUtf8());
            xml.replace("<pivotField compact=\"0\" outline=\"0\" showAll=\"0\"/><pivotField dataField", QStringLiteral("<pivotField axis=\"%1\" compact=\"0\" outline=\"0\" showAll=\"0\">%2</pivotField><pivotField dataField").arg(axis, items).toUtf8());
            const QByteArray two = "<field x=\"0\"/><field x=\"1\"/>";
            if (onColumns) xml.replace("<rowFields count=\"1\"><field x=\"0\"/></rowFields>", "<colFields count=\"2\">" + two + "</colFields>");
            else xml.replace("<rowFields count=\"1\"><field x=\"0\"/></rowFields>", "<rowFields count=\"2\">" + two + "</rowFields>");
            if (noRegionTotal) xml.replace("<items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField><pivotField axis", "<items count=\"2\"><item x=\"0\"/><item x=\"1\"/></items></pivotField><pivotField axis");
            Worked w = work(xml, cacheDefinition(), records);
            [&] { QVERIFY2(w.ok, qPrintable(w.why)); }();
            w.table.dataFields[0].showDataAs = as;
            w.table.dataFields[0].baseField = baseField;
            [&] { QVERIFY2(computePivot(w.table, w.cache, &w.grid, &w.why), qPrintable(w.why)); }();
            if (keep) *keep = w;
            return w.grid;
        };
        auto near = [&](const PivotGrid &g, int r, int c, double want) {
            const PivotCell &cell = g.at(r, c);
            return cell.kind == PivotCell::Number && qAbs(cell.number - want) < 1e-12;
        };
        const QString parent = QStringLiteral("percentOfParent");
        // rows: Region, then Month; base Region: a region is 100%, a month is its share of the region, the grand total has none
        auto blank = [&](const PivotGrid &g, int r, int c) { return g.at(r, c).kind == PivotCell::Empty; };
        // (the rows of the grid are: the header, East Jan, East Feb, East Total, West Jan, West Feb, West Total, Grand Total)
        PivotGrid g = nested(false, parent, 0);
        QVERIFY(near(g, 1, 2, 15.0 / 35)); QVERIFY(near(g, 2, 2, 20.0 / 35)); QVERIFY(near(g, 3, 2, 1));
        QVERIFY(near(g, 4, 2, 0.5)); QVERIFY(near(g, 5, 2, 0.5)); QVERIFY(near(g, 6, 2, 1));
        QVERIFY(blank(g, 7, 2));
        // base Month, the inner field: a month is 100% of itself, a region's line is above the base level and has none
        g = nested(false, parent, 1);
        QVERIFY(near(g, 1, 2, 1)); QVERIFY(near(g, 5, 2, 1));
        QVERIFY(blank(g, 3, 2)); QVERIFY(blank(g, 6, 2)); QVERIFY(blank(g, 7, 2));
        // on the columns (a single row of values: Jan, Feb, East Total, Jan, Feb, West Total, Grand Total from the second place)
        g = nested(true, parent, 0);
        QVERIFY(near(g, 3, 1, 15.0 / 35)); QVERIFY(near(g, 3, 2, 20.0 / 35)); QVERIFY(near(g, 3, 3, 1));
        QVERIFY(near(g, 3, 4, 0.5)); QVERIFY(near(g, 3, 5, 0.5)); QVERIFY(near(g, 3, 6, 1)); QVERIFY(blank(g, 3, 7));
        // a parent that is not on the table (its total line is off) leaves its months empty
        g = nested(false, parent, 0, true);
        QCOMPARE(g.rows, 6);
        QVERIFY(blank(g, 1, 2) && blank(g, 2, 2) && blank(g, 3, 2) && blank(g, 4, 2));
        // a parent whose value is 0 divides by zero as the other shares do (East: Jan 4 and 0, Feb -4, so its total is 0)
        {
            QByteArray rec = cacheRecords();
            rec.replace("<n v=\"10\"/>", "<n v=\"4\"/>").replace("<n v=\"5\"/>", "<n v=\"0\"/>").replace("<n v=\"20\"/>", "<n v=\"-4\"/>");
            g = nested(false, parent, 0, false, nullptr, rec);
            QCOMPARE(text(g, 1, 2), QStringLiteral("#DIV/0!"));
            QCOMPARE(text(g, 3, 2), QStringLiteral("#DIV/0!"));
            QVERIFY(near(g, 4, 2, 0.5));
        }
        // running total in a base field over the field's whole: the last item is 100%
        g = nested(true, QStringLiteral("percentOfRunningTotal"), 1);
        QVERIFY(near(g, 3, 1, 15.0 / 35)); QVERIFY(near(g, 3, 2, 1)); QVERIFY(blank(g, 3, 3));
        QVERIFY(near(g, 3, 4, 0.5)); QVERIFY(near(g, 3, 5, 1)); QVERIFY(blank(g, 3, 6)); QVERIFY(blank(g, 3, 7));
        // base Region, the outer field: the running total over the regions, each month and the total line on their own (Jan 15 then 22; Feb 20 then 27; totals 35 then 49)
        g = nested(false, QStringLiteral("percentOfRunningTotal"), 0);
        QVERIFY(near(g, 1, 2, 15.0 / 22)); QVERIFY(near(g, 2, 2, 20.0 / 27)); QVERIFY(near(g, 3, 2, 35.0 / 49));
        QVERIFY(near(g, 4, 2, 1)); QVERIFY(near(g, 5, 2, 1)); QVERIFY(near(g, 6, 2, 1)); QVERIFY(blank(g, 7, 2));
        // written as the value field's extension, read again with its base field
        Worked w;
        nested(false, parent, 0, false, &w);
        QByteArray out = writePivotTable(tableDefinition(true), w.table, true);
        QVERIFY2(out.contains("pivotShowAs=\"percentOfParent\"") && !out.contains("showDataAs=\"percentOfParent"), out.constData());
        Worked again = work(out);
        QVERIFY2(again.ok, qPrintable(again.why));
        QCOMPARE(again.table.dataFields[0].showDataAs, parent);
        nested(false, QStringLiteral("percentOfRunningTotal"), 1, false, &w);
        out = writePivotTable(tableDefinition(true), w.table, true);
        QVERIFY2(out.contains("pivotShowAs=\"percentOfRunningTotal\"") && out.contains("baseField=\"1\""), out.constData());
        again = work(out);
        QVERIFY2(again.ok, qPrintable(again.why));
        QCOMPARE(again.table.dataFields[0].showDataAs, QStringLiteral("percentOfRunningTotal"));
        QCOMPARE(again.table.dataFields[0].baseField, 1);
    }

    // A rank in every layout (compact, outline, tabular) with Region and Month nested on the rows or on the columns, the base field the outer or the inner one, the subtotals on and
    // off: a line that shows a value shows its place among the lines of its group; a line that shows none (an item's label line, the grand total) stays empty.
    // East: Jan 15, Feb 20; West: Jan 7, Feb 7 (a tie under West).
    void aRankIsShownInEveryLayout()
    {
        auto grid = [&](int layout, bool subtotals, bool onColumns, int baseField, const QString &as = QStringLiteral("rankDescending")) {
            const QString items = QStringLiteral("<items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items>");
            const QString axis = onColumns ? QStringLiteral("axisCol") : QStringLiteral("axisRow");
            const QString fa = layout == 0 ? QStringLiteral("compact=\"1\" outline=\"1\"") : layout == 1 ? QStringLiteral("compact=\"0\" outline=\"1\"") : QStringLiteral("compact=\"0\" outline=\"0\"");
            QByteArray xml = tableDefinition(false);
            xml.replace("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\">", QStringLiteral("<pivotField axis=\"%1\" %2 %3 showAll=\"0\">").arg(axis, fa, subtotals ? QString() : QStringLiteral("defaultSubtotal=\"0\"")).toUtf8());
            xml.replace("<pivotField compact=\"0\" outline=\"0\" showAll=\"0\"/><pivotField dataField", QStringLiteral("<pivotField axis=\"%1\" %2 showAll=\"0\">%3</pivotField><pivotField dataField").arg(axis, fa, items).toUtf8());
            const QByteArray two = "<field x=\"0\"/><field x=\"1\"/>";
            xml.replace("<rowFields count=\"1\"><field x=\"0\"/></rowFields>", (onColumns ? "<colFields count=\"2\">" + two + "</colFields>" : "<rowFields count=\"2\">" + two + "</rowFields>"));
            if (!subtotals) xml.replace("<items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField><pivotField axis", "<items count=\"2\"><item x=\"0\"/><item x=\"1\"/></items></pivotField><pivotField axis");
            xml.replace("compact=\"0\" compactData=\"0\"", layout == 0 ? "compact=\"1\" compactData=\"1\"" : layout == 1 ? "compact=\"0\" compactData=\"0\" outline=\"1\" outlineData=\"1\"" : "compact=\"0\" compactData=\"0\"");
            Worked w = work(xml);
            QStringList got;
            [&] { QVERIFY2(w.ok, qPrintable(w.why)); }();
            if (!w.ok) return got;
            w.table.dataFields[0].showDataAs = as;
            w.table.dataFields[0].baseField = baseField;
            [&] { QVERIFY2(computePivot(w.table, w.cache, &w.grid, &w.why), qPrintable(w.why)); }();
            const int last = w.grid.cols - 1;
            if (onColumns) {
                for (int c = 1; c < w.grid.cols; ++c) got << text(w.grid, w.grid.rows - 1, c);
            } else {
                for (int r = 1; r < w.grid.rows; ++r) got << text(w.grid, r, last);
            }
            return got;
        };
        const auto L = [](std::initializer_list<const char *> l) {
            QStringList out;
            for (const char *x : l) out << QString::fromLatin1(x);
            return out;
        };
        for (int layout = 0; layout < 3; ++layout) {
            const QString what = QStringLiteral("layout %1").arg(layout);
            // rows, subtotals on: compact and outline have a line for each region (it carries the region's total), tabular a total line after its months
            const QStringList onOuter = layout == 2 ? L({"1", "1", "1", "2", "2", "2", ""}) : L({"1", "1", "1", "2", "2", "2", ""});
            const QStringList onInner = layout == 2 ? L({"2", "1", "", "1", "1", "", ""}) : L({"", "2", "1", "", "1", "1", ""});
            QCOMPARE(grid(layout, true, false, 0), onOuter);
            QCOMPARE(grid(layout, true, false, 1), onInner);
            // rows, subtotals off: no line holds a region's total, so only the months show places (among the regions for a month, or among the months of a region)
            QCOMPARE(grid(layout, false, false, 0), layout == 2 ? L({"1", "1", "2", "2", ""}) : L({"", "1", "1", "", "2", "2", ""}));
            QCOMPARE(grid(layout, false, false, 1), layout == 2 ? L({"2", "1", "1", "1", ""}) : L({"", "2", "1", "", "1", "1", ""}));
            // columns (a row of values: Jan, Feb, East Total, Jan, Feb, West Total, Grand Total): the same places
            QCOMPARE(grid(layout, true, true, 0), L({"1", "1", "1", "2", "2", "2", ""}));
            QCOMPARE(grid(layout, true, true, 1), L({"2", "1", "", "1", "1", "", ""}));
            QCOMPARE(grid(layout, false, true, 0), L({"1", "1", "2", "2", ""}));
            QCOMPARE(grid(layout, false, true, 1), L({"2", "1", "1", "1", ""}));
            // smallest first: the order turns over, and a tie still shares its place
            QCOMPARE(grid(layout, false, true, 1, QStringLiteral("rankAscending")), L({"1", "2", "1", "1", ""}));
            QCOMPARE(grid(layout, false, true, 0, QStringLiteral("rankAscending")), L({"2", "2", "1", "1", ""}));
        }
    }

    // A rank with a hidden item (it takes no place), an item with no data (it shows nothing and takes no place), ties (they share a place and the next place is skipped), and
    // 5,000 items: the places are worked out from the sorted values, not by counting at each cell.
    void aRankSharesTiesAndLeavesOutWhatIsNotThere()
    {
        // West hidden: East is alone among the regions
        const QString west = QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item h=\"1\" x=\"1\"/><item t=\"default\"/></items></pivotField>");
        Worked w = work(tableDefinition(true, QString(), west));
        QVERIFY2(w.ok, qPrintable(w.why));
        w.table.dataFields[0].showDataAs = QStringLiteral("rankDescending");
        w.table.dataFields[0].baseField = 0;
        QVERIFY2(computePivot(w.table, w.cache, &w.grid, &w.why), qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 2), (QStringList{QStringLiteral("East"), QStringLiteral("1"), QStringLiteral("1"), QStringLiteral("1")}));
        QCOMPARE(w.grid.rows, 4);

        // N regions, in groups of three with one value (so the places go 1, 1, 1, 4, 4, 4, ...); in February only the even regions have a record
        const int n = 5000;
        QByteArray def = cacheDefinition();
        QByteArray names;
        for (int i = 0; i < n; ++i) names += "<s v=\"R" + QByteArray::number(i) + "\"/>";
        def.replace("<s v=\"East\"/><s v=\"West\"/>", names);
        def.replace("sharedItems count=\"2\"><s v=\"R0\"", "sharedItems count=\"" + QByteArray::number(n) + "\"><s v=\"R0\"");
        QByteArray rec = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"" + QByteArray(kNs) + "\" count=\"" + QByteArray::number(n + n / 2) + "\">";
        for (int i = 0; i < n; ++i) {
            rec += "<r><x v=\"" + QByteArray::number(i) + "\"/><x v=\"0\"/><n v=\"" + QByteArray::number(i / 3 + 1) + "\"/></r>";
            if (i % 2 == 0) rec += "<r><x v=\"" + QByteArray::number(i) + "\"/><x v=\"1\"/><n v=\"" + QByteArray::number(n - i) + "\"/></r>";
        }
        rec += "</pivotCacheRecords>";
        QString items = QStringLiteral("<items count=\"%1\">").arg(n + 1);
        for (int i = 0; i < n; ++i) items += QStringLiteral("<item x=\"%1\"/>").arg(i);
        items += QStringLiteral("<item t=\"default\"/></items>");
        const QByteArray table = tableDefinition(true, QString(), QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\">") + items + QStringLiteral("</pivotField>"));
        for (bool up : {false, true}) {
            Worked big = work(table, def, rec);
            QVERIFY2(big.ok, qPrintable(big.why));
            big.table.dataFields[0].showDataAs = up ? QStringLiteral("rankAscending") : QStringLiteral("rankDescending");
            big.table.dataFields[0].baseField = 0;
            qint64 counted = 0;
            PivotOptions options;
            options.rankWorkDone = &counted;
            QVERIFY2(computePivot(big.table, big.cache, &big.grid, &big.why, options), qPrintable(big.why));
            // (the sorted values are looked up once for each cell: a few times the cells, where counting at each cell would be the cells times the lines)
            QVERIFY2(counted > 0 && counted < 40 * n, qPrintable(QString::number(counted)));
            for (int i = 0; i < n; i += 7) {
                const int group = i / 3;
                const int want = up ? 3 * group + 1 : 1 + n - std::min(n, 3 * (group + 1));
                QCOMPARE(text(big.grid, 2 + i, 1), QString::number(want));
            }
            // (February: only the even regions have a value, and they are ranked among themselves; an odd region shows nothing)
            QCOMPARE(text(big.grid, 2 + 1, 2), QString());
            QCOMPARE(text(big.grid, 2 + 0, 2), QString::number(up ? n / 2 : 1));
            QCOMPARE(text(big.grid, 2 + 2, 2), QString::number(up ? n / 2 - 1 : 2));
        }
    }

    // A field's items sorted by their labels, or by a value, and left out by a filter on the labels, the values, or the first or last few items.
    void aFieldIsSortedAndFiltered()
    {
        Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        pivotSortField(&w.table, w.cache, 0, PivotSort::Descending);
        PivotGrid g;
        QVERIFY(computePivot(w.table, w.cache, &g, &w.why));
        QCOMPARE(text(g, 2, 0), QStringLiteral("West"));
        QCOMPARE(text(g, 3, 0), QStringLiteral("East"));
        QVERIFY(writePivotTable(tableDefinition(true), w.table, true).contains("sortType=\"descending\""));
        // by the value: West (14) before East (35) when ascending; the scope is written
        w = work(tableDefinition(true));
        QVERIFY(pivotSortFieldByValue(&w.table, 0, 0, false));
        QVERIFY(computePivot(w.table, w.cache, &g, &w.why));
        QCOMPARE(text(g, 2, 0), QStringLiteral("West"));
        const QByteArray sorted = writePivotTable(tableDefinition(true), w.table, true);
        QVERIFY2(sorted.contains("<autoSortScope>"), sorted.constData());
        PivotTable again;
        QVERIFY(readPivotTable(sorted, &again, &w.why));
        QCOMPARE(again.fields[0].sortByData, 0);
        // the filters
        auto shown = [&](PivotFilter f) {
            Worked x = work(tableDefinition(true));
            PivotGrid grid;
            if (!x.ok || !pivotFilterField(&x.table, x.cache, 0, f, &x.why) || !computePivot(x.table, x.cache, &grid, &x.why)) return QStringList{QStringLiteral("failed: ") + x.why};
            QStringList names;
            for (int r = 2; r < grid.rows - 1; ++r) names << text(grid, r, 0);
            return names;
        };
        PivotFilter f;
        f.kind = PivotFilter::LabelContains;
        f.text = QStringLiteral("ES");
        QCOMPARE(shown(f), (QStringList{QStringLiteral("West")}));
        f.kind = PivotFilter::LabelNotEquals;
        f.text = QStringLiteral("east");
        QCOMPARE(shown(f), (QStringList{QStringLiteral("West")}));
        f.kind = PivotFilter::ValueGreater;
        f.a = 20;
        QCOMPARE(shown(f), (QStringList{QStringLiteral("East")}));
        f.kind = PivotFilter::ValueBetween;
        f.a = 10;
        f.b = 20;
        QCOMPARE(shown(f), (QStringList{QStringLiteral("West")}));
        f.kind = PivotFilter::TopItems;
        f.a = 1;
        QCOMPARE(shown(f), (QStringList{QStringLiteral("East")}));
        f.kind = PivotFilter::BottomItems;
        QCOMPARE(shown(f), (QStringList{QStringLiteral("West")}));
        f.kind = PivotFilter::None;
        QCOMPARE(shown(f), (QStringList{QStringLiteral("East"), QStringLiteral("West")}));
    }

    // The cache, records, and table of a field of dates grouped by months, as a file has them.
    static void monthGroupParts(QByteArray *outDef, QByteArray *outRec, QByteArray *outTable)
    {
        const QByteArray def = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" refreshedBy=\"x\" refreshedDate=\"45000\" recordCount=\"3\">"
                                              "<cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:B4\" sheet=\"Data\"/></cacheSource><cacheFields count=\"2\">"
                                              "<cacheField name=\"Date\" numFmtId=\"14\"><sharedItems containsSemiMixedTypes=\"0\" containsNonDate=\"0\" containsDate=\"1\" containsString=\"0\" minDate=\"2020-01-15T00:00:00\" maxDate=\"2021-01-10T00:00:00\" count=\"3\">"
                                              "<d v=\"2020-01-15T00:00:00\"/><d v=\"2020-02-20T00:00:00\"/><d v=\"2021-01-10T00:00:00\"/></sharedItems>"
                                              "<fieldGroup base=\"0\"><rangePr groupBy=\"months\" startDate=\"2020-01-15T00:00:00\" endDate=\"2021-01-10T00:00:00\"/><groupItems count=\"14\"><s v=\"&lt;1/15/2020\"/><s v=\"Jan\"/><s v=\"Feb\"/><s v=\"Mar\"/><s v=\"Apr\"/>"
                                              "<s v=\"May\"/><s v=\"Jun\"/><s v=\"Jul\"/><s v=\"Aug\"/><s v=\"Sep\"/><s v=\"Oct\"/><s v=\"Nov\"/><s v=\"Dec\"/><s v=\"&gt;1/10/2021\"/></groupItems></fieldGroup></cacheField>"
                                              "<cacheField name=\"Amount\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"1\" maxValue=\"4\"/></cacheField>"
                                              "</cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).toUtf8();
        const QByteArray rec = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"%1\" count=\"4\"><r><x v=\"0\"/><n v=\"1\"/></r><r><x v=\"1\"/><n v=\"2\"/></r>"
                                              "<r><x v=\"2\"/><n v=\"3\"/></r><r><x v=\"0\"/><n v=\"4\"/></r></pivotCacheRecords>").arg(QLatin1String(kNs)).toUtf8();
        QString items;
        for (int i = 0; i < 14; ++i) items += QStringLiteral("<item x=\"%1\"/>").arg(i);
        const QByteArray table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\" outline=\"0\" compactData=\"0\">"
                                                "<location ref=\"A3:B6\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/><pivotFields count=\"2\"><pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\">"
                                                "<items count=\"15\">%2<item t=\"default\"/></items></pivotField><pivotField dataField=\"1\" compact=\"0\" outline=\"0\" showAll=\"0\"/></pivotFields>"
                                                "<rowFields count=\"1\"><field x=\"0\"/></rowFields><dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"1\" baseField=\"0\" baseItem=\"0\"/></dataFields></pivotTableDefinition>")
                                    .arg(QLatin1String(kNs), items).toUtf8();
        *outDef = def;
        *outRec = rec;
        *outTable = table;
    }

    // A field of dates grouped by months, as a file has it: the items of the field are the groups, a record is put in its month, and the part is written back with the group.
    void aGroupOfMonthsIsReadWorkedOutAndWritten()
    {
        QByteArray def, rec, table;
        monthGroupParts(&def, &rec, &table);
        Worked w = work(table, def, rec);
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.cache.fields[0].items.size(), 14);
        QVERIFY(w.cache.fields[0].hasRaw);
        QCOMPARE(w.cache.fields[0].rawItems.size(), 3);
        // (January 15 2020 is the first day, not before it; the 2021 date is a January too: 1 + 3 + 4)
        QCOMPARE(text(w.grid, 1, 0), QStringLiteral("Jan"));
        QCOMPARE(text(w.grid, 1, 1), QStringLiteral("8"));
        QCOMPARE(text(w.grid, 2, 0), QStringLiteral("Feb"));
        QCOMPARE(text(w.grid, 2, 1), QStringLiteral("2"));
        // written back: the field's own dates, the group, and the records are the file's
        const QByteArray written = writePivotCacheDefinition(def, w.cache, 4, 45000, DateSystem::Date1900);
        QVERIFY2(written.contains("groupBy=\"months\""), written.constData());
        QVERIFY(written.contains("<d v=\"2020-02-20T00:00:00\""));
        QVERIFY(written.contains("1/10/2021\"/>"));
        const QByteArray records = writePivotCacheRecords(w.cache, DateSystem::Date1900);
        QVERIFY2(records.contains("<r><x v=\"1\"/><n v=\"2\"/></r>"), records.constData());
        Worked again = work(table, written, records);
        QVERIFY2(again.ok, qPrintable(again.why));
        QCOMPARE(rowText(again.grid, 2), rowText(w.grid, 2));
    }

    // The groups of a field sort in the order of the grouping (January before February, not April first), whichever way the field is sorted.
    void theGroupsOfAFieldSortInTheOrderOfTheGrouping()
    {
        QByteArray def, rec, table;
        monthGroupParts(&def, &rec, &table);
        Worked w = work(table, def, rec);
        QVERIFY2(w.ok, qPrintable(w.why));
        auto order = [&](PivotSort how) {
            PivotTable t = w.table;
            pivotSortField(&t, w.cache, 0, how);
            QVector<int> xs;
            for (const PivotTableItem &it : t.fields[0].items)
                if (it.t.isEmpty()) xs.append(it.x);
            return xs;
        };
        QVector<int> up, down;
        for (int i = 0; i < 14; ++i) {
            up.append(i);
            down.prepend(i);
        }
        QCOMPARE(order(PivotSort::Ascending), up);
        QCOMPARE(order(PivotSort::Descending), down);
    }

    // A bound of a group of dates that has no day in the calendar is left out of the part (an empty date would make it invalid), and the part is well formed.
    void aDateGroupWithNoCalendarDayIsWrittenWithoutIt()
    {
        QByteArray def, rec, table;
        monthGroupParts(&def, &rec, &table);
        Worked w = work(table, def, rec);
        QVERIFY2(w.ok, qPrintable(w.why));
        w.cache.fields[0].group.start = -5;
        w.cache.fields[0].group.autoStart = false;
        const QByteArray written = writePivotCacheDefinition(def, w.cache, 4, 45000, DateSystem::Date1900);
        QVERIFY2(!written.contains("startDate=\"\""), written.constData());
        QVERIFY2(!written.contains("startDate"), written.constData());
        QVERIFY(written.contains("endDate=\"2021-01-10T00:00:00\""));
        QDomDocument doc;
        QVERIFY(doc.setContent(written));
    }

    // The rows behind a value stop being listed past the count asked for.
    void theRowsBehindAValueAreCountedBeforeTheyAreKept()
    {
        Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        bool tried = false;
        for (int r = 0; r < w.grid.rows && !tried; ++r)
            for (int c = 0; c < w.grid.cols && !tried; ++c) {
                QVector<qint64> all;
                if (!pivotDetailRecords(w.table, w.cache, w.grid, r, c, &all) || all.size() < 2) continue;
                tried = true;
                QVector<qint64> some;
                bool tooMany = false;
                QVERIFY(pivotDetailRecords(w.table, w.cache, w.grid, r, c, &some, all.size() - 1, &tooMany));
                QVERIFY(tooMany);
                QVERIFY(some.isEmpty());
                QVERIFY(pivotDetailRecords(w.table, w.cache, w.grid, r, c, &some, all.size(), &tooMany));
                QVERIFY(!tooMany);
                QCOMPARE(some, all);
            }
        QVERIFY(tried);
    }

    // A top-N filter with a count no int holds keeps every item and does not run past the list.
    void aTopFilterWithAHugeCountKeepsEveryItem()
    {
        Worked w = work(tableDefinition(false));
        QVERIFY2(w.ok, qPrintable(w.why));
        PivotFilter f;
        f.kind = PivotFilter::TopItems;
        f.a = 1e300;
        f.dataField = 0;
        QString why;
        QVERIFY2(pivotFilterField(&w.table, w.cache, 0, f, &why), qPrintable(why));
        for (const PivotTableItem &it : w.table.fields[0].items)
            if (it.t.isEmpty()) QVERIFY(!it.hidden);
    }

    // A cache whose fields have many groups made from one field is held to the cache's total of record places and of group items, instead of one field's each: a hostile file would
    // otherwise make gigabytes from a few hundred kilobytes.
    void theGroupsOfAFileAreHeldToATotal()
    {
        auto parts = [&](int derived, int records, const QString &range, QByteArray *def, QByteArray *rec, const QString &items) {
            QString fields = QStringLiteral("<cacheField name=\"N\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" count=\"2\">%1</sharedItems></cacheField>").arg(items);
            for (int i = 0; i < derived; ++i)
                fields += QStringLiteral("<cacheField name=\"g%1\" numFmtId=\"0\" databaseField=\"0\"><fieldGroup base=\"0\"><rangePr %2/></fieldGroup></cacheField>").arg(i).arg(range);
            *def = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" recordCount=\"%2\"><cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:A3\" sheet=\"Data\"/></cacheSource>"
                                  "<cacheFields count=\"%3\">%4</cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).arg(records).arg(derived + 1).arg(fields).toUtf8();
            QString recs = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"%1\" count=\"%2\">").arg(QLatin1String(kNs)).arg(records);
            recs.reserve(records * 20);
            for (int r = 0; r < records; ++r) recs += (r & 1) ? QStringLiteral("<r><x v=\"1\"/></r>") : QStringLiteral("<r><x v=\"0\"/></r>");
            recs += QStringLiteral("</pivotCacheRecords>");
            *rec = recs.toUtf8();
        };
        auto held = [&](const PivotCache &c, qint64 *records, qint64 *items) {
            *records = *items = 0;
            for (const PivotCacheField &f : c.fields) {
                *records += f.records.size() + f.rawRecords.size();
                *items += f.items.size() + f.rawItems.size();
            }
        };
        // 1,999 fields made from one of 40,000 records: 80 million places if each is made
        {
            QByteArray def, rec;
            parts(1999, 40000, QStringLiteral("startNum=\"0\" endNum=\"1\" groupInterval=\"1\""), &def, &rec, QStringLiteral("<n v=\"0\"/><n v=\"1\"/>"));
            PivotCache cache;
            QString why;
            QVERIFY2(readPivotCache(def, rec, DateSystem::Date1900, &cache, &why), qPrintable(why));
            QVERIFY(!cache.unsupported.isEmpty());
            qint64 records = 0, items = 0;
            held(cache, &records, &items);
            QVERIFY2(records <= kPivotMaxRecordCells, qPrintable(QString::number(records)));
        }
        // 30 fields of 100,000 groups each: 3 million group items
        {
            QByteArray def, rec;
            parts(30, 2, QStringLiteral("startNum=\"0\" endNum=\"99999\" groupInterval=\"1\""), &def, &rec, QStringLiteral("<n v=\"0\"/><n v=\"99999\"/>"));
            PivotCache cache;
            QString why;
            QVERIFY2(readPivotCache(def, rec, DateSystem::Date1900, &cache, &why), qPrintable(why));
            QVERIFY(!cache.unsupported.isEmpty());
            qint64 records = 0, items = 0;
            held(cache, &records, &items);
            QVERIFY2(items <= kPivotMaxItemsPerTable, qPrintable(QString::number(items)));
        }
    }

    // A slicer cache says which field of which tables it filters and which items are chosen; the slicer part says how it looks; the choice hides the items it leaves out of a table.
    void aSlicerIsReadAndFiltersATable()
    {
        const QByteArray cacheXml = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<slicerCacheDefinition xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" name=\"Slicer_Region\" sourceName=\"Region\">"
                                    "<pivotTables><pivotTable tabId=\"1\" name=\"PivotTable1\"/><pivotTable tabId=\"2\" name=\"PivotTable2\"/></pivotTables>"
                                    "<data><tabular pivotCacheId=\"7\" sortOrder=\"descending\" showMissing=\"0\"><items count=\"2\"><i x=\"0\" s=\"1\"/><i x=\"1\" nd=\"1\"/></items></tabular></data></slicerCacheDefinition>";
        SlicerCache sc;
        QVERIFY(readSlicerCache(cacheXml, &sc));
        QVERIFY(!sc.timeline);
        QCOMPARE(sc.name, QStringLiteral("Slicer_Region"));
        QCOMPARE(sc.sourceName, QStringLiteral("Region"));
        QCOMPARE(sc.tables.size(), 2);
        QCOMPARE(sc.tables[1].name, QStringLiteral("PivotTable2"));
        QCOMPARE(sc.tables[1].tabId, 2);
        QCOMPARE(sc.pivotCacheId, 7);
        QCOMPARE(sc.sortOrder, QStringLiteral("descending"));
        QVERIFY(sc.hideNoData);
        QCOMPARE(sc.items.size(), 2);
        QVERIFY(sc.items[0].selected);
        QVERIFY(!sc.items[1].selected);
        QVERIFY(sc.items[1].noData);
        QVector<SlicerView> views;
        QVERIFY(readSlicerViews("<slicers xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"><slicer name=\"Region 1\" cache=\"Slicer_Region\" caption=\"Region\" columnCount=\"2\" style=\"SlicerStyleLight1\" rowHeight=\"241300\"/></slicers>", &views));
        QCOMPARE(views.size(), 1);
        QCOMPARE(views[0].cache, QStringLiteral("Slicer_Region"));
        QCOMPARE(views[0].columns, 2);
        QCOMPARE(views[0].rowHeight, 241300);
        SlicerCache notOne;
        QVERIFY(!readSlicerCache("<pivotCacheDefinition/>", &notOne));
        QVERIFY(!readSlicerViews("<slicer", &views));
        // the choice on the table: only West shows when only West is chosen, everything when nothing is
        Worked w = work(tableDefinition(false));
        QVERIFY2(w.ok, qPrintable(w.why));
        QVERIFY(pivotApplySlicer(&w.table, w.cache, 0, sc));
        int shown = 0;
        for (const PivotTableItem &it : w.table.fields[0].items)
            if (it.t.isEmpty() && !it.hidden) ++shown;
        QCOMPARE(shown, 1);
        for (SlicerItem &it : sc.items) it.selected = false;
        QVERIFY(pivotApplySlicer(&w.table, w.cache, 0, sc));
        for (const PivotTableItem &it : w.table.fields[0].items)
            if (it.t.isEmpty()) QVERIFY(!it.hidden);
        QVERIFY(!pivotApplySlicer(&w.table, w.cache, 99, sc));
    }

    // A timeline cache has the span it chooses and its level; a part with too many slicers is read as far as the limit.
    void aTimelineIsRead()
    {
        SlicerCache tc;
        QVERIFY(readSlicerCache("<timelineCacheDefinition xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2010/11/main\" name=\"NativeTimeline_Date\" sourceName=\"Date\">"
                                "<pivotTables><pivotTable tabId=\"0\" name=\"PivotTable1\"/></pivotTables><state name=\"Timeline1\" pivotCacheId=\"3\" filterType=\"dateBetween\" level=\"2\">"
                                "<selection startDate=\"2020-02-01T00:00:00\" endDate=\"2020-04-30T00:00:00\"/><bounds startDate=\"2020-01-01T00:00:00\" endDate=\"2021-12-31T00:00:00\"/></state></timelineCacheDefinition>", &tc));
        QVERIFY(tc.timeline);
        QCOMPARE(tc.sourceName, QStringLiteral("Date"));
        QCOMPARE(tc.startDate, QStringLiteral("2020-02-01T00:00:00"));
        QCOMPARE(tc.endDate, QStringLiteral("2020-04-30T00:00:00"));
        QCOMPARE(tc.tables.size(), 1);
        QByteArray many = "<slicers>";
        for (int i = 0; i < kMaxSlicersPerPart + 50; ++i) many += "<slicer name=\"s\" cache=\"c\"/>";
        many += "</slicers>";
        QVector<SlicerView> views;
        QVERIFY(readSlicerViews(many, &views));
        QCOMPARE(views.size(), kMaxSlicersPerPart);
    }

    // Showing the rows behind a value and filtering a field of 100,000 items over 300,000 records take about as long as one pass over the records, not one pass for each item.
    void manyRecordsAndManyItemsAreWorkedInBoundedTime()
    {
        const int items = 100000, records = 300000;
        QString shared;
        for (int i = 0; i < items; ++i) shared += QStringLiteral("<s v=\"k%1\"/>").arg(i);
        const QByteArray def = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" recordCount=\"%2\"><cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:B3\" sheet=\"Data\"/></cacheSource>"
                                              "<cacheFields count=\"2\"><cacheField name=\"Key\" numFmtId=\"0\"><sharedItems count=\"%3\">%4</sharedItems></cacheField>"
                                              "<cacheField name=\"Amount\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"1\" maxValue=\"1\"/></cacheField>"
                                              "</cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).arg(records).arg(items).arg(shared).toUtf8();
        QString recs = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"%1\" count=\"%2\">").arg(QLatin1String(kNs)).arg(records);
        for (int r = 0; r < records; ++r) recs += QStringLiteral("<r><x v=\"%1\"/><n v=\"1\"/></r>").arg(r % items);
        recs += QStringLiteral("</pivotCacheRecords>");
        QString listed;
        for (int i = 0; i < items; ++i) listed += QStringLiteral("<item x=\"%1\"/>").arg(i);
        const QByteArray table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\" outline=\"0\" compactData=\"0\">"
                                                "<location ref=\"A3:B6\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/><pivotFields count=\"2\"><pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\">"
                                                "<items count=\"%2\">%3<item t=\"default\"/></items></pivotField><pivotField dataField=\"1\" compact=\"0\" outline=\"0\" showAll=\"0\"/></pivotFields>"
                                                "<rowFields count=\"1\"><field x=\"0\"/></rowFields><dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"1\" baseField=\"0\" baseItem=\"0\"/></dataFields></pivotTableDefinition>")
                                    .arg(QLatin1String(kNs)).arg(items + 1).arg(listed).toUtf8();
        Worked w = work(table, def, recs.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QElapsedTimer timer;
        timer.start();
        QVector<qint64> rows;
        QVERIFY(pivotDetailRecords(w.table, w.cache, w.grid, 1, 1, &rows));
        QCOMPARE(rows.size(), 3);   // (300,000 records over 100,000 keys)
        PivotFilter f;
        f.kind = PivotFilter::ValueGreater;
        f.a = 2;
        f.dataField = 0;
        QString why;
        QVERIFY2(pivotFilterField(&w.table, w.cache, 0, f, &why), qPrintable(why));
        QVERIFY2(timer.elapsed() < 20000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QString::number(timer.elapsed())));   // (a scan for each item would be 3e10 steps)
    }

    // A refresh of a field with 100,000 group labels finds where each old label went in bounded time.
    void aBigGroupIsRemappedOnRefreshInBoundedTime()
    {
        const QByteArray def = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" recordCount=\"2\"><cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:A3\" sheet=\"Data\"/></cacheSource>"
                                              "<cacheFields count=\"1\"><cacheField name=\"N\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" count=\"2\"><n v=\"0\"/><n v=\"99999\"/></sharedItems>"
                                              "<fieldGroup base=\"0\"><rangePr startNum=\"0\" endNum=\"99999\" groupInterval=\"1\"/></fieldGroup></cacheField></cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).toUtf8();
        const QByteArray rec = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"%1\" count=\"2\"><r><x v=\"0\"/></r><r><x v=\"1\"/></r></pivotCacheRecords>").arg(QLatin1String(kNs)).toUtf8();
        PivotCache prev;
        QString why;
        QVERIFY2(readPivotCache(def, rec, DateSystem::Date1900, &prev, &why), qPrintable(why));
        QVERIFY(prev.unsupported.isEmpty());
        QVERIFY(prev.fields[0].items.size() > 99000);
        PivotSource src;
        src.row1 = 0;
        src.col1 = 0;
        src.row2 = 2;
        src.col2 = 0;
        src.cell = [](quint32 r, quint32 c) {
            PivotValue v;
            Q_UNUSED(c)
            if (r == 0) {
                v.kind = PivotValue::Text;
                v.text = QStringLiteral("N");
            } else {
                v.kind = PivotValue::Number;
                v.number = r == 1 ? 0 : 99999;
            }
            return v;
        };
        QElapsedTimer timer;
        timer.start();
        PivotCache fresh;
        QVERIFY2(buildPivotCache(src, prev, &fresh, &why), qPrintable(why));
        QVERIFY2(timer.elapsed() < 5000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QString::number(timer.elapsed())));   // (a scan of the new labels for each old one is 1e10 steps)
        QCOMPARE(fresh.fields[0].items.size(), prev.fields[0].items.size());
    }

    // The slicer part is patched at the byte level: single-quoted attributes, a byte order mark, and bytes that are not UTF-8 in a comment are handled; a part in another encoding is left
    // as it is (empty is returned); an item number past the int range is not read as the first item.
    void aSlicerPartIsPatchedByBytesAndOnlyWhenUtf8()
    {
        auto chosen = [](const QByteArray &xml) {
            SlicerCache c;
            readSlicerCache(xml, &c);
            QSet<qint32> out;
            for (const SlicerItem &it : c.items)
                if (it.selected) out.insert(it.x);
            return out;
        };
        const QByteArray head = "<slicerCacheDefinition name='n' sourceName='Region'><data><tabular><items count='3'>";
        const QByteArray tail = "</items></tabular></data></slicerCacheDefinition>";
        // single quotes: the item chosen now is x='2'; x='1' has an s that is taken away
        QByteArray patched = patchSlicerSelection(head + "<i x='0'/><i x='1' s='1'/><i x='2'/>" + tail, QSet<qint32>{2});
        QVERIFY(!patched.isEmpty());
        QCOMPARE(chosen(patched), (QSet<qint32>{2}));
        QVERIFY2(patched.contains("<i x='1'/>"), patched.constData());
        // a byte order mark of UTF-8 stays, and so do bytes that are not UTF-8 in a comment
        const QByteArray bom = "\xEF\xBB\xBF";
        patched = patchSlicerSelection(bom + head + "<!-- \xFF\xFE -->" + "<i x='0'/><i x='1' s='1'/><i x='2'/>" + tail, QSet<qint32>{0});
        QVERIFY(patched.startsWith(bom));
        QVERIFY(patched.contains("<!-- \xFF\xFE -->"));
        QVERIFY2(patched.contains("<i x='0' s=\"1\"/>") && patched.contains("<i x='1'/>"), patched.constData());   // (the bytes that are not UTF-8 are not valid XML: the choice is looked for in the bytes)
        // a declared encoding that is not UTF-8, and UTF-16, are left alone
        QVERIFY(patchSlicerSelection("<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>" + head + "<i x='0'/>" + tail, QSet<qint32>{0}).isEmpty());
        QVERIFY(patchSlicerSelection(QByteArray("\xFF\xFE<\0s\0", 6), QSet<qint32>{0}).isEmpty());
        QVERIFY(!patchSlicerSelection("<?xml version='1.0' encoding='utf-8'?>" + head + "<i x='0'/>" + tail, QSet<qint32>{0}).isEmpty());
        // an item number no int holds is not the first item: it is not read, and it is not changed
        SlicerCache c;
        QVERIFY(readSlicerCache(head + "<i x='99999999999' s='1'/><i x='1'/>" + tail, &c));
        QCOMPARE(c.items.size(), 1);
        QCOMPARE(c.items[0].x, 1);
        patched = patchSlicerSelection(head + "<i x='99999999999' s='1'/><i x='1'/>" + tail, QSet<qint32>{0, 1});
        QVERIFY2(patched.contains("<i x='99999999999' s='1'/>") && patched.contains("<i x='1' s=\"1\"/>"), patched.constData());
    }

    // The formula of a calculated field: numbers, operators, percent, a field's name (quoted when it has spaces), functions, and the errors a sum gives.
    void aCalculatedFieldsFormulaIsReadAndWorkedOut()
    {
        auto run = [&](const QString &formula) {
            QString why;
            const auto f = PivotFormula::parse(formula, &why);
            if (!f) return QStringLiteral("ERR ") + why;
            const PivotFormulaValue v = f->evaluate([&](const QString &name) {
                if (name.compare(QLatin1String("Amount"), Qt::CaseInsensitive) == 0) return PivotFormulaValue::num(40);
                if (name == QLatin1String("Unit price")) return PivotFormulaValue::num(2.5);
                if (name == QLatin1String("Zero")) return PivotFormulaValue::num(0);
                return PivotFormulaValue::err(QStringLiteral("#NAME?"));
            });
            switch (v.kind) {
            case PivotFormulaValue::Number: return QString::number(v.number, 'g', 15);
            case PivotFormulaValue::Bool: return v.number != 0 ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
            default: return v.text;
            }
        };
        QCOMPARE(run(QStringLiteral("=Amount*0.1")), QStringLiteral("4"));
        QCOMPARE(run(QStringLiteral("Amount * 'Unit price' + 1")), QStringLiteral("101"));
        QCOMPARE(run(QStringLiteral("=-Amount^2")), QStringLiteral("1600"));   // (the minus binds first, as in a cell)
        QCOMPARE(run(QStringLiteral("=Amount*10%")), QStringLiteral("4"));
        QCOMPARE(run(QStringLiteral("=IF(Amount>30, Amount, 0)")), QStringLiteral("40"));
        QCOMPARE(run(QStringLiteral("=ROUND(Amount/3, 1)")), QStringLiteral("13.3"));
        QCOMPARE(run(QStringLiteral("=Amount/Zero")), QStringLiteral("#DIV/0!"));
        QCOMPARE(run(QStringLiteral("=Missing+1")), QStringLiteral("#NAME?"));
        QCOMPARE(run(QStringLiteral("=NoSuchFunction(1)")), QStringLiteral("#NAME?"));
        QVERIFY(run(QStringLiteral("=Amount*")).startsWith(QLatin1String("ERR ")));
        QVERIFY(run(QStringLiteral("=(Amount")).startsWith(QLatin1String("ERR ")));
        QVERIFY(run(QString(QByteArray("(").repeated(200)) + QStringLiteral("1") + QString(QByteArray(")").repeated(200))).startsWith(QLatin1String("ERR ")));
        QCOMPARE(PivotFormula::parse(QStringLiteral("='Unit price'*Amount+amount"), nullptr)->names(), (QStringList{QStringLiteral("Unit price"), QStringLiteral("Amount")}));
    }

    // A calculated field has no records: it is worked out in each cell from the totals of the fields it names (so Amount*Amount of a total is the total squared), the totals too, and it is written
    // with its formula and read back; a refresh from the data keeps it.
    void aCalculatedFieldIsWorkedOutPerCellAndKept()
    {
        QByteArray def = cacheDefinition();
        def.replace("</cacheFields>", "<cacheField name=\"Bonus\" numFmtId=\"0\" formula=\"Amount*0.1\" databaseField=\"0\"/>"
                                      "<cacheField name=\"Square\" numFmtId=\"0\" formula=\"Amount*Amount\" databaseField=\"0\"/></cacheFields>");
        def.replace("cacheFields count=\"3\"", "cacheFields count=\"5\"");
        const QByteArray table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"PivotTable1\" cacheId=\"1\" dataOnRows=\"0\" dataCaption=\"Values\" compact=\"0\" compactData=\"0\">"
                                                "<location ref=\"E3:G6\" firstHeaderRow=\"0\" firstDataRow=\"1\" firstDataCol=\"1\"/><pivotFields count=\"5\">"
                                                "<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>"
                                                "<pivotField compact=\"0\" outline=\"0\" showAll=\"0\"/><pivotField compact=\"0\" outline=\"0\" showAll=\"0\"/>"
                                                "<pivotField dataField=\"1\" dragToRow=\"0\" dragToCol=\"0\" dragToPage=\"0\" compact=\"0\" outline=\"0\" showAll=\"0\" defaultSubtotal=\"0\"/>"
                                                "<pivotField dataField=\"1\" dragToRow=\"0\" dragToCol=\"0\" dragToPage=\"0\" compact=\"0\" outline=\"0\" showAll=\"0\" defaultSubtotal=\"0\"/></pivotFields>"
                                                "<rowFields count=\"1\"><field x=\"0\"/></rowFields><colFields count=\"1\"><field x=\"-2\"/></colFields>"
                                                "<dataFields count=\"2\"><dataField name=\"Sum of Bonus\" fld=\"3\" baseField=\"0\" baseItem=\"0\"/><dataField name=\"Sum of Square\" fld=\"4\" baseField=\"0\" baseItem=\"0\"/></dataFields>"
                                                "</pivotTableDefinition>").arg(QLatin1String(kNs)).toUtf8();
        Worked w = work(table, def, cacheRecords());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.cache.fields.size(), 5);
        QVERIFY(w.cache.fields[3].isCalculated());
        QCOMPARE(w.cache.fields[3].formula, QStringLiteral("Amount*0.1"));
        QVERIFY(w.cache.unsupported.isEmpty());
        QCOMPARE(w.grid.cols, 3);
        QCOMPARE(rowText(w.grid, 2), (QStringList{QStringLiteral("East"), QStringLiteral("3.5"), QStringLiteral("1225")}));
        QCOMPARE(rowText(w.grid, 3), (QStringList{QStringLiteral("West"), QStringLiteral("1.4"), QStringLiteral("196")}));
        QCOMPARE(rowText(w.grid, 4), (QStringList{QStringLiteral("Grand Total"), QStringLiteral("4.9"), QStringLiteral("2401")}));
        // written with its formula and no sharedItems, no values in the records; read back the same
        const QByteArray written = writePivotCacheDefinition(def, w.cache, 6, 45000, DateSystem::Date1900);
        QVERIFY2(written.contains("formula=\"Amount*0.1\"") && written.contains("databaseField=\"0\""), written.constData());
        QByteArray records = writePivotCacheRecords(w.cache, DateSystem::Date1900);
        QVERIFY2(records.contains("<r><x v=\"0\"/><x v=\"0\"/><n v=\"10\"/></r>"), records.constData());
        PivotCache again;
        QVERIFY2(readPivotCache(written, records, DateSystem::Date1900, &again, &w.why), qPrintable(w.why));
        QCOMPARE(again.fields.size(), 5);
        QCOMPARE(again.fields[4].formula, QStringLiteral("Amount*Amount"));
        PivotGrid grid;
        QVERIFY2(computePivot(w.table, again, &grid, &w.why), qPrintable(w.why));
        QVERIFY(grid.cells == w.grid.cells);
        // a name that is not a field is an error in the cells, not a table that can't be shown
        PivotCache broken = w.cache;
        broken.fields[3].formula = QStringLiteral("Nothing*2");
        QVERIFY2(computePivot(w.table, broken, &grid, &w.why), qPrintable(w.why));
        QCOMPARE(grid.at(2, 1).kind, PivotCell::Error);
        QCOMPARE(grid.at(2, 1).text, QStringLiteral("#NAME?"));
        // a formula that can't be read is a table kept as it was saved
        broken.fields[3].formula = QStringLiteral("Amount*");
        QVERIFY(!computePivot(w.table, broken, &grid, &w.why));
        // read again from the data: the calculated fields are still there, after the others
        PivotSource src;
        src.cell = [&](quint32 r, quint32 c) {
            static const char *const names[] = {"Region", "Month", "Amount"};
            static const char *const reg[] = {"East", "East", "East", "West", "West", "West"};
            static const char *const mon[] = {"Jan", "Jan", "Feb", "Jan", "Feb", "Feb"};
            static const double amt[] = {10, 5, 20, 7, 3, 4};
            PivotValue v;
            if (r == 0) {
                v.kind = PivotValue::Text;
                v.text = QLatin1String(names[c]);
            } else if (c < 2) {
                v.kind = PivotValue::Text;
                v.text = QLatin1String(c == 0 ? reg[r - 1] : mon[r - 1]);
            } else {
                v.kind = PivotValue::Number;
                v.number = amt[r - 1];
            }
            return v;
        };
        src.row1 = 0;
        src.col1 = 0;
        src.row2 = 6;
        src.col2 = 2;
        PivotCache fresh;
        QVERIFY2(buildPivotCache(src, w.cache, &fresh, &w.why), qPrintable(w.why));
        QCOMPARE(fresh.fields.size(), 5);
        QCOMPARE(fresh.fields[3].name, QStringLiteral("Bonus"));
        QCOMPARE(fresh.fields[3].formula, QStringLiteral("Amount*0.1"));
        QCOMPARE(fresh.fromField[3], 3);
        PivotTable matched = w.table;
        matchPivotItems(&matched, w.cache, fresh);
        QVERIFY2(computePivot(matched, fresh, &grid, &w.why), qPrintable(w.why));
        QVERIFY(grid.cells == w.grid.cells);
    }

    // A calculated item is an item of a field worked out in each cell from other items of that field (East+West): its line shows the sum of those lines, in every column, and the
    // grand totals count it (a total of a sum adds the line of the calculated item).
    void aCalculatedItemIsWorkedOutFromTheItemsItNames()
    {
        const Worked w = work(calcItemTable(), calcItemDefinition(QStringLiteral("East+West")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.cache.calcItems.size(), 1);
        QCOMPARE(w.cache.calcItems[0].name, QStringLiteral("Both"));
        QCOMPARE(w.cache.calcItems[0].field, QStringLiteral("Region"));
        QCOMPARE(w.cache.calcItems[0].formula, QStringLiteral("East+West"));
        QCOMPARE(w.grid.rows, 6);
        QCOMPARE(rowText(w.grid, 2), (QStringList{QStringLiteral("East"), QStringLiteral("15"), QStringLiteral("20"), QStringLiteral("35")}));
        QCOMPARE(rowText(w.grid, 4), (QStringList{QStringLiteral("Both"), QStringLiteral("22"), QStringLiteral("27"), QStringLiteral("49")}));
        // the totals count the calculated item (East 35 + West 14 + Both 49)
        QCOMPARE(rowText(w.grid, 5), (QStringList{QStringLiteral("Grand Total"), QStringLiteral("44"), QStringLiteral("54"), QStringLiteral("98")}));
        // another formula: names with spaces in quotes, numbers, and a division that finds nothing to divide by
        const Worked other = work(calcItemTable(), calcItemDefinition(QStringLiteral("(East-West)*2")));
        QVERIFY2(other.ok, qPrintable(other.why));
        QCOMPARE(rowText(other.grid, 4), (QStringList{QStringLiteral("Both"), QStringLiteral("16"), QStringLiteral("26"), QStringLiteral("42")}));
        const Worked zero = work(calcItemTable(), calcItemDefinition(QStringLiteral("East/(West-West)")));
        QVERIFY2(zero.ok, qPrintable(zero.why));
        QCOMPARE(zero.grid.at(4, 1).kind, PivotCell::Error);
        QCOMPARE(zero.grid.at(4, 1).text, QStringLiteral("#DIV/0!"));
    }

    // The item is written (the cache's calculatedItems, with its shared item) and read back with its solve order, and the same cells come out.
    void aCalculatedItemIsWrittenAndReadBack()
    {
        Worked w = work(calcItemTable(), calcItemDefinition(QStringLiteral("East+West")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.cache.calcItems.size(), 1);
        w.cache.calcItemsEdited = true;
        const QByteArray written = writePivotCacheDefinition(calcItemDefinition(QStringLiteral("East+West")), w.cache, 6, 45000, DateSystem::Date1900);
        QVERIFY2(written.contains("<calculatedItems count=\"1\"><calculatedItem field=\"0\" formula=\"East+West\">"), written.constData());
        QVERIFY2(written.contains("<x v=\"2\"/></reference>") && written.contains("<pivotArea ") && written.contains("<reference "), written.constData());
        QVERIFY2(!written.contains("solveOrder") && !written.contains("extLst"), written.constData());
        QVERIFY2(written.indexOf("</cacheFields>") < written.indexOf("<calculatedItems"), written.constData());
        PivotCache again;
        QVERIFY2(readPivotCache(written, writePivotCacheRecords(w.cache, DateSystem::Date1900), DateSystem::Date1900, &again, &w.why), qPrintable(w.why));
        QCOMPARE(again.calcItems.size(), 1);
        QCOMPARE(again.calcItems[0].name, QStringLiteral("Both"));
        QCOMPARE(again.calcItems[0].formula, QStringLiteral("East+West"));
        QCOMPARE(again.calcItems[0].solveOrder, 1);   // (the order of the elements)
        PivotGrid grid;
        QVERIFY2(computePivot(w.table, again, &grid, &w.why), qPrintable(w.why));
        QVERIFY(grid.cells == w.grid.cells);
        // an item taken away leaves no calculatedItems
        PivotCache none = w.cache;
        none.calcItems.clear();
        none.calcItemsEdited = true;
        QVERIFY(!writePivotCacheDefinition(calcItemDefinition(QStringLiteral("East+West")), none, 6, 45000, DateSystem::Date1900).contains("calculatedItems"));
    }

    // A cell with two calculated items (one in the rows, one in the columns) is worked out with the one of the higher solve order last, from cells that have the other already.
    void solveOrderDecidesWhichOfTwoCalculatedItemsIsWorkedOutLast()
    {
        auto at = [&](int rowOrder, int colOrder) {   // (the item whose number is the lower is the first in the file)
            const Worked w = work(twoCalcItemTable(), twoCalcItemDefinition(rowOrder < colOrder));
            if (!w.ok) return QStringLiteral("ERR ") + w.why;
            return text(w.grid, 4, 3);
        };
        // (East-West) of the Jan+1 column: the column's item last is (15-7)+1; the row's item last is (15+1)-(7+1)
        QCOMPARE(at(1, 2), QStringLiteral("9"));
        QCOMPARE(at(2, 1), QStringLiteral("8"));
        const Worked w = work(twoCalcItemTable(), twoCalcItemDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 4), (QStringList{QStringLiteral("Gap"), QStringLiteral("8"), QStringLiteral("13"), QStringLiteral("9"), QStringLiteral("29")}));   // (Jan, Feb, the item "Plus", and the total: East 35 and its Plus 16, less West 14 and its Plus 8)
    }

    // A formula that names itself, an item that is not there, items that name each other, and a great many items give error values and finish.
    void hostileCalculatedItemsGiveErrorsAndFinish()
    {
        Worked w = work(calcItemTable(), calcItemDefinition(QStringLiteral("Both+1")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.at(4, 1).kind, PivotCell::Error);
        QCOMPARE(w.grid.at(4, 1).text, QStringLiteral("#REF!"));
        w = work(calcItemTable(), calcItemDefinition(QStringLiteral("East+Nowhere")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.at(4, 1).text, QStringLiteral("#NAME?"));
        // two items that name each other
        PivotCache loop = w.cache;
        loop.fields[0].items.append(PivotValue());
        loop.fields[0].items.last().kind = PivotValue::Text;
        loop.fields[0].items.last().text = QStringLiteral("Other");
        loop.fields[0].sharedCount = 4;
        loop.calcItems[0].formula = QStringLiteral("Other+1");
        loop.calcItems.append(PivotCalcItem{QStringLiteral("Region"), QStringLiteral("Other"), QStringLiteral("Both+1"), 2});
        PivotTable table = w.table;
        PivotTableItem extra;
        extra.x = 3;
        table.fields[0].items.insert(3, extra);
        PivotGrid grid;
        QVERIFY2(computePivot(table, loop, &grid, &w.why), qPrintable(w.why));
        QCOMPARE(grid.at(4, 1).kind, PivotCell::Error);
        // two hundred items, each the sum of the one before twice: a chain that doubles at every step must not be worked out as a tree
        PivotCache chain = w.cache;
        PivotTable chainTable = w.table;
        chain.calcItems.clear();
        chain.fields[0].items.resize(2);
        PivotTableItem totalLine = chainTable.fields[0].items.last();
        chainTable.fields[0].items.clear();
        for (int x = 0; x < 2; ++x) {
            PivotTableItem real;
            real.x = x;
            chainTable.fields[0].items.append(real);
        }
        chainTable.fields[0].items.append(totalLine);
        for (int i = 0; i < 200; ++i) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QStringLiteral("C%1").arg(i);
            chain.fields[0].items.append(v);
            chain.calcItems.append(PivotCalcItem{QStringLiteral("Region"), v.text, i == 0 ? QStringLiteral("East+West") : QStringLiteral("C%1+C%1").arg(i - 1), i + 1});
            PivotTableItem it;
            it.x = i + 2;
            chainTable.fields[0].items.insert(chainTable.fields[0].items.size() - 1, it);
        }
        chain.fields[0].sharedCount = 202;
        qint64 work = 0;
        PivotOptions counted;
        counted.calcWorkDone = &work;
        QVERIFY2(computePivot(chainTable, chain, &grid, &w.why, counted), qPrintable(w.why));
        // (a chain that doubles at each step is worked out cell by cell: the work is a few names for each of the cells, not a tree of calls)
        QVERIFY2(work > 0 && work < 20000, qPrintable(QString::number(work)));
        QCOMPARE(grid.rows, 2 + 2 + 200 + 1);
        // a file with more calculated items than the bound is read with the ones it can hold
        QByteArray many = "<calculatedItems count=\"900\">";
        for (int i = 0; i < 900; ++i) many += "<calculatedItem field=\"0\" formula=\"East\"><pivotArea type=\"data\"><references count=\"1\"><reference field=\"0\" count=\"1\"><x v=\"2\"/></reference></references></pivotArea></calculatedItem>";
        many += "</calculatedItems>";
        QByteArray def = calcItemDefinition(QStringLiteral("East"));
        def.replace(def.indexOf("<calculatedItems"), def.indexOf("</calculatedItems>") + 17 - def.indexOf("<calculatedItems"), many);
        PivotCache big;
        QVERIFY2(readPivotCache(def, cacheRecords(), DateSystem::Date1900, &big, &w.why), qPrintable(w.why));
        QVERIFY(big.calcItems.size() <= kPivotMaxCalcItems);
    }

    // The order of the calculatedItem elements is the solve order: the writer puts the items in the order of their numbers (the same number keeps its order), and an order the file
    // gives in an extension of its own is not read.
    void calculatedItemsAreWrittenInTheOrderTheyAreWorkedOutIn()
    {
        Worked w = work(twoCalcItemTable(), twoCalcItemDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.cache.calcItems.size(), 2);
        QCOMPARE(w.cache.calcItems[0].solveOrder, 1);
        QCOMPARE(w.cache.calcItems[1].solveOrder, 2);
        w.cache.calcItems[0].solveOrder = 5;
        w.cache.calcItems[1].solveOrder = 3;
        w.cache.calcItemsEdited = true;
        const QByteArray written = writePivotCacheDefinition(twoCalcItemDefinition(true), w.cache, 6, 45000, DateSystem::Date1900);
        const qsizetype column = written.indexOf("formula=\"Jan+1\""), row = written.indexOf("formula=\"East-West\"");
        QVERIFY2(column > 0 && row > 0 && column < row, written.constData());
        PivotCache again;
        QVERIFY2(readPivotCache(written, writePivotCacheRecords(w.cache, DateSystem::Date1900), DateSystem::Date1900, &again, &w.why), qPrintable(w.why));
        QCOMPARE(again.calcItems[0].formula, QStringLiteral("Jan+1"));
        QCOMPARE(again.calcItems[1].formula, QStringLiteral("East-West"));
        // two with the same number keep the order they have
        w.cache.calcItems[0].solveOrder = w.cache.calcItems[1].solveOrder = 4;
        const QByteArray same = writePivotCacheDefinition(twoCalcItemDefinition(true), w.cache, 6, 45000, DateSystem::Date1900);
        QVERIFY(same.indexOf("formula=\"East-West\"") < same.indexOf("formula=\"Jan+1\""));
    }

    // An order in an extension of an item (the biggest number a file can say) is not an order: the order of the elements is.
    void anOrderInAnExtensionOfAnItemIsNotASolveOrder()
    {
        Worked w;
        QByteArray def = twoCalcItemDefinition(true);
        def.replace("</calculatedItem></calculatedItems>", "<extLst><ext uri=\"{3B0E6D52-6C1D-4B52-9D76-0F0C3E1B7A41}\" xmlns:jc=\"urn:jeffcrunch:pivot\"><jc:solveOrder v=\"2147483647\"/></ext></extLst></calculatedItem></calculatedItems>");
        PivotCache ext;
        QVERIFY2(readPivotCache(def, cacheRecords(), DateSystem::Date1900, &ext, &w.why), qPrintable(w.why));
        QCOMPARE(ext.calcItems.size(), 2);
        QCOMPARE(ext.calcItems[1].solveOrder, 2);
    }

    // What the file has of the calculated items stays as it is unless they were changed here: an item this program can not read (it names a field that is not there) is kept by a save, and a
    // calculatedItem that is not under calculatedItems is not an item.
    void aCalculatedItemTheReaderDroppedSurvivesASave()
    {
        QByteArray def = cacheDefinition();
        const QByteArray item = "<calculatedItems count=\"1\"><calculatedItem field=\"9\" formula=\"X+Y\"><pivotArea type=\"data\"/></calculatedItem></calculatedItems>";
        def.replace("</cacheFields>", "</cacheFields>" + item);
        Worked w = work(tableDefinition(true), def);
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.cache.calcItems.size(), 0);
        QVERIFY(w.cache.fields.size() == 3);
        const QByteArray written = writePivotCacheDefinition(def, w.cache, 6, 45000, DateSystem::Date1900);
        QVERIFY2(written.contains(item), written.constData());
        // changed here, and there is none left: the element goes
        w.cache.calcItemsEdited = true;
        QVERIFY(!writePivotCacheDefinition(def, w.cache, 6, 45000, DateSystem::Date1900).contains("calculatedItems"));
    }

    // A calculatedItem that is not under calculatedItems (a file can put the element anywhere) is not an item.
    void aCalculatedItemUnderAnotherParentIsNotRead()
    {
        QByteArray other = calcItemDefinition(QStringLiteral("East+West"));
        other.replace("<calculatedItems count=\"1\">", "<cacheHierarchies count=\"1\">").replace("</calculatedItems>", "</cacheHierarchies>");
        PivotCache cache;
        QString why;
        QVERIFY2(readPivotCache(other, cacheRecords(), DateSystem::Date1900, &cache, &why), qPrintable(why));
        QCOMPARE(cache.calcItems.size(), 0);
    }

    // The most the items may take: a chain deeper than the limit gives an error value (and finishes), the work counter stops a table that would take more than the limit, and the lines
    // made for the items count in it too.
    void calculatedItemsAreHeldToADepthAndToTheWorkLimit()
    {
        Worked w = work(calcItemTable(), calcItemDefinition(QStringLiteral("East+West")));
        QVERIFY2(w.ok, qPrintable(w.why));
        const int links = kPivotMaxCalcDepth + 100;
        PivotCache chain = w.cache;
        PivotTable table = w.table;
        chain.calcItems.clear();
        chain.fields[0].items.resize(2);
        PivotTableItem total = table.fields[0].items.last();
        table.fields[0].items.clear();
        for (int x = 0; x < 2; ++x) {
            PivotTableItem real;
            real.x = x;
            table.fields[0].items.append(real);
        }
        // (the last link is the first line: it is worked out first, and so asks for the whole chain below it)
        for (int i = 0; i < links; ++i) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QStringLiteral("C%1").arg(i);
            chain.fields[0].items.append(v);
            chain.calcItems.append(PivotCalcItem{QStringLiteral("Region"), v.text, i == 0 ? QStringLiteral("East+West") : QStringLiteral("C%1+1").arg(i - 1), i + 1});
        }
        chain.fields[0].sharedCount = 2 + links;
        for (int i = links - 1; i >= 0; --i) {
            PivotTableItem it;
            it.x = i + 2;
            table.fields[0].items.append(it);
        }
        table.fields[0].items.append(total);
        PivotGrid grid;
        QVERIFY2(computePivot(table, chain, &grid, &w.why), qPrintable(w.why));
        // the chain is worked out from its far end: the cell of the last link is an error, not a hang or a crash
        QCOMPARE(grid.at(2 + 2, 1).kind, PivotCell::Error);
        QCOMPARE(grid.at(2 + 2, 1).text, QStringLiteral("#REF!"));
        // one more line of the chain than the limit allows below the first: a chain just under the limit is worked out, so the stack guard (256 KB) is not reached before the depth limit
        PivotCache shortChain = chain;
        shortChain.calcItems.resize(kPivotMaxCalcDepth - 10);
        shortChain.fields[0].items.resize(2 + shortChain.calcItems.size());
        shortChain.fields[0].sharedCount = int(shortChain.fields[0].items.size());
        PivotTable shortTable = table;
        shortTable.fields[0].items.clear();
        for (int x = 0; x < 2; ++x) {
            PivotTableItem real;
            real.x = x;
            shortTable.fields[0].items.append(real);
        }
        for (int i = int(shortChain.calcItems.size()) - 1; i >= 0; --i) {
            PivotTableItem it;
            it.x = i + 2;
            shortTable.fields[0].items.append(it);
        }
        shortTable.fields[0].items.append(total);
        QVERIFY2(computePivot(shortTable, shortChain, &grid, &w.why), qPrintable(w.why));
        // (only where the frames are those of the programs people run: an unoptimized build, or an address-checked one, has frames several times larger, so the stack guard rightly stops the
        // chain first there, and the cell is the guard's error; never anything else)
#if (defined(__OPTIMIZE__) || (defined(_MSC_VER) && !defined(_DEBUG))) && !defined(__SANITIZE_ADDRESS__) && !(defined(__has_feature) && __has_feature(address_sanitizer))
        QCOMPARE(grid.at(2 + 2, 1).kind, PivotCell::Number);
        QCOMPARE(grid.at(2 + 2, 1).number, 22.0 + shortChain.calcItems.size() - 1);
#else
        if (grid.at(2 + 2, 1).kind == PivotCell::Number) QCOMPARE(grid.at(2 + 2, 1).number, 22.0 + shortChain.calcItems.size() - 1);
        else QCOMPARE(grid.at(2 + 2, 1).text, QStringLiteral("#REF!"));
#endif
        // the work limit: the same table with a limit of a few names is refused, and the work it took is counted
        qint64 work = 0;
        PivotOptions options;
        options.calcWorkDone = &work;
        QVERIFY2(computePivot(w.table, w.cache, &grid, &w.why, options), qPrintable(w.why));
        QVERIFY(work > 0);
        options.calcWorkLimit = 3;
        QVERIFY(!computePivot(w.table, w.cache, &grid, &w.why, options));
        QVERIFY2(w.why.contains(QLatin1String("calculated items")), qPrintable(w.why));
        // (the lines the items make count too: with a limit of the lines alone, there is still a refusal)
        options.calcWorkLimit = 1;
        QVERIFY(!computePivot(w.table, w.cache, &grid, &w.why, options));
    }

    // A refresh from the data keeps a calculated item: it is still the field's shared item, and the table's line for it is still there.
    void aRefreshKeepsACalculatedItem()
    {
        const Worked w = work(calcItemTable(), calcItemDefinition(QStringLiteral("East+West")));
        QVERIFY2(w.ok, qPrintable(w.why));
        PivotSource src;
        src.cell = [&](quint32 r, quint32 c) {
            static const char *const names[] = {"Region", "Month", "Amount"};
            static const char *const reg[] = {"East", "East", "East", "West", "West", "West"};
            static const char *const mon[] = {"Jan", "Jan", "Feb", "Jan", "Feb", "Feb"};
            static const double amt[] = {10, 5, 20, 7, 3, 4};
            PivotValue v;
            if (r == 0) {
                v.kind = PivotValue::Text;
                v.text = QLatin1String(names[c]);
            } else if (c < 2) {
                v.kind = PivotValue::Text;
                v.text = QLatin1String(c == 0 ? reg[r - 1] : mon[r - 1]);
            } else {
                v.kind = PivotValue::Number;
                v.number = amt[r - 1];
            }
            return v;
        };
        src.row1 = 0;
        src.col1 = 0;
        src.row2 = 6;
        src.col2 = 2;
        src.axisFields.insert(0);
        src.axisFields.insert(1);
        PivotCache fresh;
        QString why;
        QVERIFY2(buildPivotCache(src, w.cache, &fresh, &why), qPrintable(why));
        QCOMPARE(fresh.calcItems.size(), 1);
        QCOMPARE(fresh.calcItems[0].name, QStringLiteral("Both"));
        QCOMPARE(fresh.calcItems[0].formula, QStringLiteral("East+West"));
        PivotTable matched = w.table;
        matchPivotItems(&matched, w.cache, fresh);
        PivotGrid grid;
        QVERIFY2(computePivot(matched, fresh, &grid, &why), qPrintable(why));
        QVERIFY(grid.cells == w.grid.cells);
        // a value of the data that has the name of the item would be taken for it: the data is not read again, and the reason is said
        PivotSource named = src;
        named.cell = [&](quint32 r, quint32 c) {
            PivotValue v = src.cell(r, c);
            if (r == 2 && c == 0) {
                v.kind = PivotValue::Text;
                v.text = QStringLiteral("both");
            }
            return v;
        };
        PivotCache clash;
        QVERIFY(!buildPivotCache(named, w.cache, &clash, &why));
        QVERIFY2(why.contains(QLatin1String("same name")), qPrintable(why));
    }

    // Dates are grouped by years and months (a field added for the coarser part), numbers in steps; the groups are written, read back, and read again from new data; a field of text can't be grouped.
    void datesAndNumbersAreGroupedAndUngrouped()
    {
        Worked w = work(tableDefinition(true), cacheDefinition(), cacheRecords());
        QVERIFY2(w.ok, qPrintable(w.why));
        // Amount (3, 4, 5, 7, 10, 20) in steps of 10 from 1: 1-10, 11-20; a value that is the end is in the last group
        PivotCache numbers = w.cache;
        QVector<int> added;
        QVERIFY2(pivotGroupField(&numbers, 2, QStringList(), 1, 20, 10, false, false, DateSystem::Date1900, &added, &w.why), qPrintable(w.why));
        QCOMPARE(numbers.fields[2].items.size(), 4);   // <1, 1-10, 11-20, >20
        QCOMPARE(numbers.fields[2].items[1].text, QStringLiteral("1-10"));
        QCOMPARE(numbers.fields[2].items[2].text, QStringLiteral("11-20"));
        int inFirst = 0, inSecond = 0;
        for (qint32 r : numbers.fields[2].records) {
            inFirst += r == 1;
            inSecond += r == 2;
        }
        QCOMPARE(inFirst, 5);
        QCOMPARE(inSecond, 1);
        // text can't be grouped
        PivotCache text_ = w.cache;
        QVERIFY(!pivotGroupField(&text_, 0, QStringList{QStringLiteral("months")}, 0, 0, 1, true, true, DateSystem::Date1900, &added, &w.why));
        QVERIFY(!w.why.isEmpty());
        // taking the group away gives the field back
        QVector<int> removed;
        QVERIFY(pivotUngroupField(&numbers, 2, &removed));
        QCOMPARE(numbers.fields[2].items.size(), w.cache.fields[2].items.size());
        QVERIFY(!numbers.fields[2].hasRaw);
        // dates: by years and months
        PivotCache dates;
        PivotTable t;
        const QByteArray def = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" refreshedBy=\"x\" refreshedDate=\"45000\" recordCount=\"4\">"
                                              "<cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:B5\" sheet=\"Data\"/></cacheSource><cacheFields count=\"2\">"
                                              "<cacheField name=\"Date\" numFmtId=\"14\"><sharedItems containsSemiMixedTypes=\"0\" containsNonDate=\"0\" containsDate=\"1\" containsString=\"0\" minDate=\"2020-01-15T00:00:00\" maxDate=\"2021-01-10T00:00:00\" count=\"3\">"
                                              "<d v=\"2020-01-15T00:00:00\"/><d v=\"2020-02-20T00:00:00\"/><d v=\"2021-01-10T00:00:00\"/></sharedItems></cacheField>"
                                              "<cacheField name=\"Amount\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"1\" maxValue=\"4\"/></cacheField>"
                                              "</cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).toUtf8();
        const QByteArray rec = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"%1\" count=\"4\"><r><x v=\"0\"/><n v=\"1\"/></r><r><x v=\"1\"/><n v=\"2\"/></r>"
                                              "<r><x v=\"2\"/><n v=\"3\"/></r><r><x v=\"0\"/><n v=\"4\"/></r></pivotCacheRecords>").arg(QLatin1String(kNs)).toUtf8();
        QVERIFY2(readPivotCache(def, rec, DateSystem::Date1900, &dates, &w.why), qPrintable(w.why));
        const QByteArray tableXml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\" outline=\"0\" compactData=\"0\">"
                                                   "<location ref=\"A3:B6\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/><pivotFields count=\"2\"><pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"/>"
                                                   "<pivotField dataField=\"1\" compact=\"0\" outline=\"0\" showAll=\"0\"/></pivotFields><rowFields count=\"1\"><field x=\"0\"/></rowFields>"
                                                   "<dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"1\" baseField=\"0\" baseItem=\"0\"/></dataFields></pivotTableDefinition>").arg(QLatin1String(kNs)).toUtf8();
        QVERIFY2(readPivotTable(tableXml, &t, &w.why), qPrintable(w.why));
        QVERIFY2(pivotGroupField(&dates, 0, QStringList{QStringLiteral("months"), QStringLiteral("years")}, 0, 0, 1, true, true, DateSystem::Date1900, &added, &w.why), qPrintable(w.why));
        QCOMPARE(added, (QVector<int>{0, 2}));
        QCOMPARE(dates.fields[2].name, QStringLiteral("Years"));
        QVERIFY(!dates.fields[2].group.databaseField);
        QCOMPARE(dates.fields[2].items.size(), 4);   // <1/15/2020, 2020, 2021, >1/10/2021
        t.fields.append(PivotField());
        t.fields[2].compact = false;
        t.fields[2].outline = false;
        t.fields[0].items.clear();
        t.fields[0].hasItems = false;
        t.rowFields = {2, 0};
        pivotSyncRoles(&t);
        pivotPrepareFields(&t, &dates);
        PivotGrid g;
        QVERIFY2(computePivot(t, dates, &g, &w.why), qPrintable(w.why));
        // 2020: Jan (1 + 4), Feb (2); 2021: Jan (3)
        QStringList lines;
        for (int r = 1; r < g.rows; ++r) lines << rowText(g, r).join(QLatin1Char('|'));
        QVERIFY2(lines.join(QLatin1Char('/')).contains(QStringLiteral("2020|Jan|5")), qPrintable(lines.join(QLatin1Char('/'))));
        QCOMPARE(text(g, g.rows - 1, 2), QStringLiteral("10"));
        // the written parts: the new field has no records of its own, and they read back to the same table
        const QByteArray writtenDef = writePivotCacheDefinition(def, dates, 4, 45000, DateSystem::Date1900);
        QVERIFY2(writtenDef.contains("databaseField=\"0\""), writtenDef.constData());
        QVERIFY(writtenDef.contains("groupBy=\"years\""));
        const QByteArray writtenRec = writePivotCacheRecords(dates, DateSystem::Date1900);
        QVERIFY2(!writtenRec.contains("<x v=\"3\"/>"), writtenRec.constData());
        const QByteArray writtenTable = writePivotTable(tableXml, t, true);
        QString why2;
        QVERIFY2(pivotCheckShape(writtenTable, writtenDef, writtenRec, &why2), qPrintable(why2));
        Worked back = work(writtenTable, writtenDef, writtenRec);
        QVERIFY2(back.ok, qPrintable(back.why));
        QCOMPARE(back.grid.rows, g.rows);
        QCOMPARE(text(back.grid, back.grid.rows - 1, 2), QStringLiteral("10"));
        // read again from the cells (a new date and an amount): the groups are made again
        PivotSource src;
        src.row1 = 0;
        src.col1 = 0;
        src.row2 = 5;
        src.col2 = 1;
        const double days[] = {43845, 43881, 44206, 43845, 44500};
        src.cell = [&](quint32 row, quint32 col) {
            PivotValue v;
            if (row == 0) {
                v.kind = PivotValue::Text;
                v.text = col == 0 ? QStringLiteral("Date") : QStringLiteral("Amount");
            } else if (col == 0) {
                v.kind = PivotValue::Date;
                v.number = days[row - 1];
            } else {
                v.kind = PivotValue::Number;
                v.number = double(row);
            }
            return v;
        };
        PivotCache fresh;
        QVERIFY2(buildPivotCache(src, dates, &fresh, &w.why), qPrintable(w.why));
        QCOMPARE(fresh.fields.size(), 3);
        QCOMPARE(fresh.fields[2].name, QStringLiteral("Years"));
        QCOMPARE(fresh.fields[2].items.size(), 4);   // <, 2020, 2021, > (44500 is October 30, 2021: the end moves out with the data)
        QVERIFY(fresh.fields[0].hasRaw);
        QCOMPARE(fresh.fields[0].rawItems.size(), 4);
    }

    // The outline form puts a field's item on a line of its own, the compact form puts every field in one column; each has a caption the file names.
    void theThreeLayoutsPutTheLabelsWhereTheyBelong()
    {
        QString xml = QString::fromUtf8(tableDefinition(false));
        // two row fields: Region, then Month
        xml.replace(QStringLiteral("<rowFields count=\"1\"><field x=\"0\"/></rowFields>"), QStringLiteral("<rowFields count=\"2\"><field x=\"0\"/><field x=\"1\"/></rowFields>"));
        xml.replace(QStringLiteral("<pivotField compact=\"0\" outline=\"0\" showAll=\"0\"/><pivotField dataField"), QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField><pivotField dataField"));
        // (the classic grid has the line of the value's name over the header in the tabular form; a table made now has one line)
        QString classic = xml;
        classic.replace(QStringLiteral("<pivotTableDefinition "), QStringLiteral("<pivotTableDefinition gridDropZones=\"1\" "));
        Worked w = work(classic.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        // tabular: the region on its first line, "East Total" after its months, "Grand Total" at the end
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Sum of Amount"), QString(), QString()}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("Region"), QStringLiteral("Month"), QStringLiteral("Total")}));
        QCOMPARE(rowText(w.grid, 2), (QStringList{QStringLiteral("East"), QStringLiteral("Jan"), QStringLiteral("15")}));
        QCOMPARE(rowText(w.grid, 3), (QStringList{QString(), QStringLiteral("Feb"), QStringLiteral("20")}));
        QCOMPARE(rowText(w.grid, 4), (QStringList{QStringLiteral("East Total"), QString(), QStringLiteral("35")}));
        QCOMPARE(rowText(w.grid, 8), (QStringList{QStringLiteral("Grand Total"), QString(), QStringLiteral("49")}));
        // outline: each region on a line of its own with its total (subtotals on top)
        QString outline = xml;
        outline.replace(QStringLiteral("compact=\"0\" outline=\"0\" showAll=\"0\" "), QStringLiteral("compact=\"0\" showAll=\"0\" "));
        outline.replace(QStringLiteral("axis=\"axisRow\" compact=\"0\" outline=\"0\""), QStringLiteral("axis=\"axisRow\" compact=\"0\""));
        w = work(outline.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Region"), QStringLiteral("Month"), QStringLiteral("Sum of Amount")}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("East"), QString(), QStringLiteral("35")}));
        QCOMPARE(rowText(w.grid, 2), (QStringList{QString(), QStringLiteral("Jan"), QStringLiteral("15")}));
        // compact: one column of labels
        QString compact = xml;
        compact.replace(QStringLiteral("compact=\"0\" outline=\"0\" showAll=\"0\""), QStringLiteral("showAll=\"0\""));
        compact.replace(QStringLiteral("compact=\"0\" compactData=\"0\""), QStringLiteral("compactData=\"0\""));
        w = work(compact.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.cols, 2);
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Row Labels"), QStringLiteral("Sum of Amount")}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("East"), QStringLiteral("35")}));
        QCOMPARE(rowText(w.grid, 2), (QStringList{QStringLiteral("Jan"), QStringLiteral("15")}));
    }

    // A source cell that is empty is "(blank)" among the items, and nothing as a value; items that are text are as they are.
    void blanksAreNamedBlank()
    {
        QByteArray def = cacheDefinition();
        def.replace("<s v=\"West\"/>", "<m/>").replace("<sharedItems count=\"2\"><s v=\"East\"/>", "<sharedItems containsBlank=\"1\" count=\"2\"><s v=\"East\"/>");
        const Worked w = work(tableDefinition(true), def);
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(text(w.grid, 3, 0), QStringLiteral("(blank)"));
    }

    // Refresh: the cache is read from the cells again, a new item is added after the others, the items that went are taken out, and the table keeps its layout.
    void refreshReadsTheCellsAgain()
    {
        Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        // the cells now: East gone, North added, Mar added
        const QVector<QStringList> rows = {{QStringLiteral("Region"), QStringLiteral("Month"), QStringLiteral("Amount")},
                                           {QStringLiteral("West"), QStringLiteral("Jan"), QStringLiteral("7")},
                                           {QStringLiteral("West"), QStringLiteral("Mar"), QStringLiteral("1")},
                                           {QStringLiteral("North"), QStringLiteral("Feb"), QStringLiteral("2")}};
        PivotSource src;
        src.row1 = 0;
        src.col1 = 0;
        src.row2 = 3;
        src.col2 = 2;
        src.axisFields = {0, 1};
        src.cell = [&](quint32 r, quint32 c) {
            PivotValue v;
            const QString s = rows[int(r)][int(c)];
            bool ok = false;
            const double d = s.toDouble(&ok);
            if (ok) {
                v.kind = PivotValue::Number;
                v.number = d;
            } else {
                v.kind = PivotValue::Text;
                v.text = s;
            }
            return v;
        };
        PivotCache fresh;
        QVERIFY2(buildPivotCache(src, w.cache, &fresh, &w.why), qPrintable(w.why));
        QCOMPARE(fresh.recordCount, qint64(3));
        PivotTable table = w.table;
        matchPivotItems(&table, w.cache, fresh);
        PivotGrid grid;
        QVERIFY2(computePivot(table, fresh, &grid, &w.why), qPrintable(w.why));
        // (the previous order stays: West was second, now the first that is left, North after it; Jan was first, Feb second, Mar after them)
        QCOMPARE(rowText(grid, 1), (QStringList{QStringLiteral("Region"), QStringLiteral("Jan"), QStringLiteral("Feb"), QStringLiteral("Mar"), QStringLiteral("Grand Total")}));
        QCOMPARE(rowText(grid, 2), (QStringList{QStringLiteral("West"), QStringLiteral("7"), QString(), QStringLiteral("1"), QStringLiteral("8")}));
        QCOMPARE(rowText(grid, 3), (QStringList{QStringLiteral("North"), QString(), QStringLiteral("2"), QString(), QStringLiteral("2")}));
        QCOMPARE(rowText(grid, 4), (QStringList{QStringLiteral("Grand Total"), QStringLiteral("7"), QStringLiteral("2"), QStringLiteral("1"), QStringLiteral("10")}));
    }

    // What is written is well formed, and reads back to a table that shows the same cells (the cache, its records, and the definition agree).
    void whatIsWrittenReadsBack()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        const QByteArray def = writePivotCacheDefinition(cacheDefinition(), w.cache, w.cache.recordCount, 45001.5, DateSystem::Date1900);
        const QByteArray rec = writePivotCacheRecords(w.cache, DateSystem::Date1900);
        PivotTable placed = w.table;
        pivotApplyGrid(&placed, w.grid, 2, 4);
        const QByteArray table = writePivotTable(tableDefinition(true), placed, false);
        QVERIFY(!def.isEmpty() && !rec.isEmpty() && !table.isEmpty());
        QVERIFY2(def.contains("refreshedDate=\"45001.5\"") && def.contains("recordCount=\"6\""), def.constData());
        QVERIFY2(table.contains("E3:H7"), table.constData());
        const Worked again = work(table, def, rec);
        QVERIFY2(again.ok, qPrintable(again.why));
        QCOMPARE(again.grid.rows, w.grid.rows);
        for (int i = 0; i < w.grid.cells.size(); ++i) QVERIFY(w.grid.cells[i] == again.grid.cells[i]);
    }

    // A cache that is not as it should be, or too big, is refused with a reason and never loops or allocates without bound.
    void hostilePartsAreRefused()
    {
        PivotCache cache;
        QString why;
        QVERIFY(!readPivotCache("<pivotCacheDefinition", QByteArray(), DateSystem::Date1900, &cache, &why));
        // more values in a record than fields
        QByteArray rec = cacheRecords();
        rec.replace("<r><x v=\"0\"/><x v=\"0\"/><n v=\"10\"/></r>", "<r><x v=\"0\"/><x v=\"0\"/><n v=\"10\"/><n v=\"1\"/></r>");
        QVERIFY(!readPivotCache(cacheDefinition(), rec, DateSystem::Date1900, &cache, &why));
        // a record that names a shared item that is not there
        rec = cacheRecords();
        rec.replace("<x v=\"1\"/><x v=\"1\"/><n v=\"4\"/>", "<x v=\"9\"/><x v=\"1\"/><n v=\"4\"/>");
        QVERIFY(!readPivotCache(cacheDefinition(), rec, DateSystem::Date1900, &cache, &why));
        // too many fields
        QByteArray def = "<pivotCacheDefinition xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><cacheFields>";
        for (int i = 0; i < kPivotMaxFields + 1; ++i) def += "<cacheField name=\"f\"/>";
        def += "</cacheFields></pivotCacheDefinition>";
        QVERIFY(!readPivotCache(def, QByteArray(), DateSystem::Date1900, &cache, &why));
        // a table that names a field the cache does not have, or has an axis of values twice
        Worked w = work(tableDefinition(true));
        PivotTable bad = w.table;
        bad.rowFields = {7};
        PivotGrid grid;
        QVERIFY(!computePivot(bad, w.cache, &grid, &why));
        bad = w.table;
        bad.rowFields = {-2};
        bad.colFields = {-2};
        QVERIFY(!computePivot(bad, w.cache, &grid, &why));
        // a source with too many columns is not read
        PivotSource src;
        src.row1 = 0;
        src.col1 = 0;
        src.row2 = 1;
        src.col2 = kPivotMaxFields + 5;
        src.cell = [](quint32, quint32) { return PivotValue(); };
        PivotCache fresh;
        QVERIFY(!buildPivotCache(src, w.cache, &fresh, &why));
    }

    // ---- the review: speed and bounds

    // A hundred thousand different items of one field are labeled in a time that grows with them (a scan of the item list for each label would take minutes).
    void manyDistinctRowItemsAreLabeledFast()
    {
        const int n = 100000;
        PivotCache c;
        PivotCacheField f0, f1;
        f0.name = QStringLiteral("R");
        f0.hasShared = true;
        f0.sharedCount = n;
        f1.name = QStringLiteral("Amount");
        PivotValue one;
        one.kind = PivotValue::Number;
        one.number = 1;
        f1.items.append(one);
        for (int i = 0; i < n; ++i) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QStringLiteral("R%1").arg(i);
            f0.items.append(v);
            f0.records.append(i);
            f1.records.append(0);
        }
        c.fields = {f0, f1};
        c.recordCount = n;
        QString items;
        for (int i = n - 1; i >= 0; --i) items += QStringLiteral("<item x=\"%1\"/>").arg(i);
        const QByteArray xml = QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\" gridDropZones=\"1\"><location ref=\"A1:B2\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/>"
                                             "<pivotFields count=\"2\"><pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\"><items count=\"%2\">%3<item t=\"default\"/></items></pivotField><pivotField dataField=\"1\"/></pivotFields>"
                                             "<rowFields count=\"1\"><field x=\"0\"/></rowFields><dataFields count=\"1\"><dataField name=\"S\" fld=\"1\"/></dataFields></pivotTableDefinition>")
                                 .arg(QLatin1String(kNs)).arg(n + 1).arg(items).toUtf8();
        PivotTable t;
        QString why;
        QVERIFY2(readPivotTable(xml, &t, &why), qPrintable(why));
        PivotGrid g;
        QVERIFY2(computePivot(t, c, &g, &why), qPrintable(why));
        QCOMPARE(g.rows, 2 + n + 1);
        QCOMPARE(text(g, 2, 0), QStringLiteral("R%1").arg(n - 1));
    }

    // The lists of fields are bounded and name a field once (the values once).
    void fieldListsAreBoundedAndNameAFieldOnce()
    {
        auto table = [&](const QString &lists) {
            return QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\"><location ref=\"A1:B2\"/><pivotFields count=\"3\"><pivotField/><pivotField/><pivotField/></pivotFields>%2</pivotTableDefinition>")
                .arg(QLatin1String(kNs), lists).toUtf8();
        };
        PivotTable t;
        QString why;
        QVERIFY2(readPivotTable(table(QStringLiteral("<rowFields count=\"2\"><field x=\"0\"/><field x=\"1\"/></rowFields>")), &t, &why), qPrintable(why));
        QVERIFY(!readPivotTable(table(QStringLiteral("<rowFields count=\"2\"><field x=\"0\"/><field x=\"0\"/></rowFields>")), &t, &why));
        QVERIFY(!readPivotTable(table(QStringLiteral("<rowFields count=\"1\"><field x=\"0\"/></rowFields><colFields count=\"1\"><field x=\"0\"/></colFields>")), &t, &why));
        QVERIFY(!readPivotTable(table(QStringLiteral("<rowFields count=\"1\"><field x=\"0\"/></rowFields><pageFields count=\"1\"><pageField fld=\"0\"/></pageFields>")), &t, &why));
        QVERIFY(!readPivotTable(table(QStringLiteral("<rowFields count=\"1\"><field x=\"-2\"/></rowFields><colFields count=\"1\"><field x=\"-2\"/></colFields>")), &t, &why));
        QString many;
        for (int i = 0; i < kPivotMaxFields + 5; ++i) many += QStringLiteral("<field x=\"%1\"/>").arg(i);
        QVERIFY(!readPivotTable(table(QStringLiteral("<rowFields count=\"1\">") + many + QStringLiteral("</rowFields>")), &t, &why));
        QString datas;
        for (int i = 0; i < 5000; ++i) datas += QStringLiteral("<dataField name=\"d%1\" fld=\"0\"/>").arg(i);
        QVERIFY(!readPivotTable(table(QStringLiteral("<dataFields count=\"5000\">") + datas + QStringLiteral("</dataFields>")), &t, &why));
    }

    // More different items than a sheet has rows are refused before the lines are built.
    void tooManyDistinctMembersAreRefusedEarly()
    {
        const int n = 1100000;
        PivotCache c;
        PivotCacheField f0, f1;
        f0.name = QStringLiteral("R");
        f1.name = QStringLiteral("A");
        PivotValue one;
        one.kind = PivotValue::Number;
        one.number = 1;
        f1.items.append(one);
        f0.items.reserve(n);
        for (int i = 0; i < n; ++i) {
            PivotValue v;
            v.kind = PivotValue::Number;
            v.number = i;
            f0.items.append(v);
            f0.records.append(i);
            f1.records.append(0);
        }
        c.fields = {f0, f1};
        c.recordCount = n;
        PivotTable t;
        QString why;
        QVERIFY2(readPivotTable(QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\"><location ref=\"A1:B2\"/><pivotFields count=\"2\"><pivotField axis=\"axisRow\"/><pivotField dataField=\"1\"/></pivotFields>"
                                                "<rowFields count=\"1\"><field x=\"0\"/></rowFields><dataFields count=\"1\"><dataField name=\"S\" fld=\"1\"/></dataFields></pivotTableDefinition>").arg(QLatin1String(kNs)).toUtf8(), &t, &why), qPrintable(why));
        PivotGrid g;
        QVERIFY(!computePivot(t, c, &g, &why));
        QVERIFY2(why.contains(QLatin1String("too many")), qPrintable(why));
    }

    // The items of all the fields of a table are bounded together.
    void theItemsOfAllFieldsAreBoundedTogether()
    {
        QString fields;
        for (int f = 0; f < 3; ++f) {
            QString items;
            for (int i = 0; i < 700000; ++i) items += QStringLiteral("<item x=\"%1\"/>").arg(i);
            fields += QStringLiteral("<pivotField axis=\"axisRow\"><items count=\"700000\">") + items + QStringLiteral("</items></pivotField>");
        }
        PivotTable t;
        QString why;
        QVERIFY(!readPivotTable(QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\"><location ref=\"A1:B2\"/><pivotFields count=\"3\">%2</pivotFields></pivotTableDefinition>").arg(QLatin1String(kNs), fields).toUtf8(), &t, &why));
        QVERIFY2(why.contains(QLatin1String("too many")), qPrintable(why));
    }

    // ---- the review: what is written

    // Dates are written as the schema's date and time, in the items and in the range of dates; a day the calendar does not have is written as a number.
    void datesAreWrittenAsDateTimes()
    {
        QByteArray def = cacheDefinition();
        def.replace("<s v=\"East\"/><s v=\"West\"/>", "<d v=\"2001-04-12T00:00:00\"/><d v=\"2002-01-31T12:00:00\"/><d v=\"1900-02-28T00:00:00\"/>").replace("<sharedItems count=\"2\"><d", "<sharedItems count=\"3\"><d");
        PivotCache c;
        QString why;
        QVERIFY2(readPivotCache(def, QByteArray(), DateSystem::Date1900, &c, &why), qPrintable(why));
        QCOMPARE(c.fields[0].items.size(), 3);
        c.fields[0].items[2].number = 60;   // (day 60 of the 1900 system is a day that never was)
        const QByteArray out = writePivotCacheDefinition(def, c, 0, 45000, DateSystem::Date1900);
        QVERIFY2(out.contains("minDate=\"2001-04-12T00:00:00\"") && out.contains("maxDate=\"2002-01-31T12:00:00\""), out.constData());
        QVERIFY2(out.contains("<d v=\"2001-04-12T00:00:00\""), out.constData());
        QVERIFY2(out.contains("<n v=\"60\""), out.constData());
        QVERIFY2(!out.contains("v=\"1900-01-01"), out.constData());
    }

    // A list with nothing in it is not written (the schema wants at least one child), after Clear All and after a filter that leaves nothing.
    void emptyListsAreNotWritten()
    {
        Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        PivotTable t = w.table;
        t.rowFields.clear();
        t.colFields.clear();
        t.dataFields.clear();
        pivotSyncRoles(&t);
        PivotGrid g;
        QVERIFY2(computePivot(t, w.cache, &g, &w.why), qPrintable(w.why));
        pivotApplyGrid(&t, g, 2, 4);
        QByteArray xml = writePivotTable(tableDefinition(true), t, true);
        QVERIFY2(!xml.contains("count=\"0\""), xml.constData());
        // a filter that hides every item: no lines, and no grand total
        t = w.table;
        t.rowGrandTotals = false;
        t.colGrandTotals = false;
        for (PivotTableItem &it : t.fields[0].items) it.hidden = it.t.isEmpty();
        QVERIFY2(computePivot(t, w.cache, &g, &w.why), qPrintable(w.why));
        pivotApplyGrid(&t, g, 2, 4);
        xml = writePivotTable(tableDefinition(true), t, false);
        QVERIFY2(!xml.contains("count=\"0\""), xml.constData());
    }

    // Each field keeps its own marks and children when the source gains or loses a column: a column gone takes its field's with it.
    void fieldsFollowTheirColumnsWhenTheSourceChanges()
    {
        QString xml = QString::fromUtf8(tableDefinition(true));
        xml.replace(QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\">"),
                    QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\" sortType=\"descending\"><autoSortScope><pivotArea dataOnly=\"0\" outline=\"0\" fieldPosition=\"0\"><references count=\"1\"><reference field=\"4294967294\" count=\"1\" selected=\"0\"><x v=\"0\"/></reference></references></pivotArea></autoSortScope>"));
        xml.replace(QStringLiteral("<pivotField axis=\"axisCol\" compact=\"0\" outline=\"0\" showAll=\"0\">"), QStringLiteral("<pivotField axis=\"axisCol\" compact=\"0\" outline=\"0\" showAll=\"0\" multipleItemSelectionAllowed=\"1\">"));
        Worked w = work(xml.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QVERIFY(w.table.fields[0].sortByData == 0);
        // the cells now have no Region column: Month, Amount
        PivotSource src;
        src.row1 = 0;
        src.col1 = 0;
        src.row2 = 2;
        src.col2 = 1;
        src.axisFields = {1};
        src.cell = [](quint32 r, quint32 c) {
            PivotValue v;
            if (r == 0) {
                v.kind = PivotValue::Text;
                v.text = c == 0 ? QStringLiteral("Month") : QStringLiteral("Amount");
            } else if (c == 0) {
                v.kind = PivotValue::Text;
                v.text = QStringLiteral("Jan");
            } else {
                v.kind = PivotValue::Number;
                v.number = r;
            }
            return v;
        };
        PivotCache fresh;
        QVERIFY2(buildPivotCache(src, w.cache, &fresh, &w.why), qPrintable(w.why));
        PivotTable t = w.table;
        matchPivotItems(&t, w.cache, fresh);
        PivotGrid g;
        QVERIFY2(computePivot(t, fresh, &g, &w.why), qPrintable(w.why));
        pivotApplyGrid(&t, g, 2, 4);
        const QByteArray out = writePivotTable(QByteArray(xml.toUtf8()), t, true);
        QVERIFY2(!out.contains("autoSortScope"), out.constData());
        QVERIFY2(out.count("multipleItemSelectionAllowed=\"1\"") == 1, out.constData());
        QVERIFY2(out.contains("<pivotFields count=\"2\">"), out.constData());
        // and read back, the Month field is the first and still has its mark
        PivotTable back;
        QVERIFY2(readPivotTable(out, &back, &w.why), qPrintable(w.why));
        QCOMPARE(back.fields.size(), 2);
        QCOMPARE(back.fields[0].axis, QStringLiteral("axisCol"));
    }

    // A control character in a name or a text is written as _xHHHH_, and a text that has _xHHHH_ in it as _x005F_xHHHH_; read back, both are what they were.
    void controlCharactersAreEscaped()
    {
        QByteArray def = cacheDefinition();
        PivotCache c;
        QString why;
        QVERIFY2(readPivotCache(def, cacheRecords(), DateSystem::Date1900, &c, &why), qPrintable(why));
        c.fields[0].name = QStringLiteral("a") + QChar(1) + QStringLiteral("b_x0041_");
        c.fields[0].items[0].text = QStringLiteral("x") + QChar(2) + QStringLiteral("y");
        c.fields[0].items[1].text = QStringLiteral("_x0041_");
        const QByteArray d = writePivotCacheDefinition(def, c, 6, 45000, DateSystem::Date1900);
        QVERIFY2(d.contains("_x0001_") && d.contains("_x0002_") && d.contains("_x005F_x0041_"), d.constData());
        PivotCache back;
        QVERIFY2(readPivotCache(d, writePivotCacheRecords(c, DateSystem::Date1900), DateSystem::Date1900, &back, &why), qPrintable(why));
        QCOMPARE(back.fields[0].name, c.fields[0].name);
        QCOMPARE(back.fields[0].items[0].text, c.fields[0].items[0].text);
        QCOMPARE(back.fields[0].items[1].text, QStringLiteral("_x0041_"));
        // a text in the records
        c.fields[2].hasShared = false;
        c.fields[0].hasShared = false;
        const QByteArray r = writePivotCacheRecords(c, DateSystem::Date1900);
        QVERIFY2(r.contains("_x0002_") && r.contains("_x005F_x0041_"), r.constData());
    }

    // The written parts are as the schema has them: the order of the elements, the counts, the places that are pointed to, and the marks of the shared items; and the check sees what is not.
    void writtenPartsAreAsTheSchemaHasThem()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        PivotTable placed = w.table;
        pivotApplyGrid(&placed, w.grid, 2, 4);
        const QByteArray def = writePivotCacheDefinition(cacheDefinition(), w.cache, w.cache.recordCount, 45001.5, DateSystem::Date1900);
        const QByteArray rec = writePivotCacheRecords(w.cache, DateSystem::Date1900);
        const QByteArray table = writePivotTable(tableDefinition(true), placed, false);
        QString why;
        QVERIFY2(pivotCheckShape(table, def, rec, &why), qPrintable(why));
        auto bad = [&](QByteArray t, QByteArray d, QByteArray r, const char *from, const char *to) {
            QByteArray *which = t.contains(from) ? &t : d.contains(from) ? &d : &r;
            which->replace(from, to);
            return !pivotCheckShape(t, d, r, &why);
        };
        QVERIFY(bad(table, def, rec, "<rowItems count=\"3\">", "<rowItems count=\"4\">"));
        QVERIFY(bad(table, def, rec, "<rowFields", "<rowFieldz"));
        QVERIFY(bad(table, def, rec, "<x v=\"1\"/></i><i t=\"grand\">", "<x v=\"7\"/></i><i t=\"grand\">"));
        QVERIFY(bad(table, def, rec, "firstDataRow=\"2\"", "firstDataRow=\"9\""));
        QVERIFY(bad(table, def, rec, "<r><x v=\"0\"/>", "<r><x v=\"5\"/>"));
        QVERIFY(bad(table, def, rec, "<sharedItems count=\"2\">", "<sharedItems containsNumber=\"1\" count=\"2\">"));
        QVERIFY(bad(table, def, rec, "<sharedItems count=\"2\">", "<sharedItems containsMixedTypes=\"1\" count=\"2\">"));
        QVERIFY(bad(table, def, rec, "recordCount=\"6\"", "recordCount=\"7\""));
        // two element order: the cache fields before the source
        QByteArray swapped = def;
        const qsizetype a = swapped.indexOf("<cacheSource"), b = swapped.indexOf("</cacheSource>") + 14;
        const QByteArray src = swapped.mid(a, b - a);
        swapped.remove(a, b - a);
        swapped.insert(swapped.indexOf("</pivotCacheDefinition>"), src);
        QVERIFY(!pivotCheckShape(table, swapped, rec, &why));
    }

    // A sum is added in the order of the records, and what is left of two numbers that cancel is nothing (the original program shows 0, not 5.5e-17).
    void sumsAreAddedInRecordOrderAndCancelToZero()
    {
        const QByteArray rec = "<pivotCacheRecords xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"6\">"
                               "<r><x v=\"0\"/><x v=\"0\"/><n v=\"0.1\"/></r><r><x v=\"0\"/><x v=\"0\"/><n v=\"0.2\"/></r><r><x v=\"0\"/><x v=\"1\"/><n v=\"-0.3\"/></r>"
                               "<r><x v=\"1\"/><x v=\"0\"/><n v=\"1e16\"/></r><r><x v=\"1\"/><x v=\"1\"/><n v=\"1\"/></r><r><x v=\"1\"/><x v=\"1\"/><n v=\"-1e16\"/></r></pivotCacheRecords>";
        const Worked w = work(tableDefinition(false, QStringLiteral("gridDropZones=\"1\"")), cacheDefinition(), rec);
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 2), (QStringList{QStringLiteral("East"), QStringLiteral("0")}));   // 0.1 + 0.2 - 0.3
        QCOMPARE(w.grid.at(3, 1).number, (1e16 + 1.0) - 1e16);
    }

    // The line of the value's name: there in every form of a table with the classic grid, and a table with nothing on its sides has one line for it and one for "Total".
    void theCaptionLineAndABareTable()
    {
        QString xml = QString::fromUtf8(tableDefinition(false));
        xml.replace(QStringLiteral("<rowFields count=\"1\"><field x=\"0\"/></rowFields>"), QString());
        xml.replace(QStringLiteral("axis=\"axisRow\" "), QString());
        xml.replace(QStringLiteral("<items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items>"), QString());
        Worked w = work(xml.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.rows, 2);
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Sum of Amount"), QStringLiteral("Total")}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("Total"), QStringLiteral("49")}));
        QCOMPARE(w.grid.firstDataRow, 1);
        // one row field in the compact form: the caption line only with the classic grid
        QString compact = QString::fromUtf8(tableDefinition(false));
        compact.replace(QStringLiteral("compact=\"0\" outline=\"0\" showAll=\"0\""), QStringLiteral("showAll=\"0\""));
        compact.replace(QStringLiteral("compact=\"0\" compactData=\"0\""), QStringLiteral("compactData=\"0\""));
        w = work(compact.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Row Labels"), QStringLiteral("Sum of Amount")}));
        QCOMPARE(w.grid.firstDataRow, 1);
        QString classic = compact;
        classic.replace(QStringLiteral("<pivotTableDefinition "), QStringLiteral("<pivotTableDefinition gridDropZones=\"1\" "));
        w = work(classic.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Sum of Amount"), QString()}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("Row Labels"), QStringLiteral("Total")}));
    }

    // Marks that do not agree with the items are what the original program will not open: a date among numbers, a blank among dates, shared strings that differ only in case.
    void theShapeCheckRefusesWhatTheOriginalRefuses()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        PivotTable placed = w.table;
        pivotApplyGrid(&placed, w.grid, 2, 4);
        const QByteArray def = writePivotCacheDefinition(cacheDefinition(), w.cache, w.cache.recordCount, 45001.5, DateSystem::Date1900);
        const QByteArray rec = writePivotCacheRecords(w.cache, DateSystem::Date1900);
        const QByteArray table = writePivotTable(tableDefinition(true), placed, false);
        QString why;
        QVERIFY2(pivotCheckShape(table, def, rec, &why), qPrintable(why));
        QByteArray d = def;
        d.replace("<s v=\"West\"/>", "<s v=\"east\"/>");
        QVERIFY(!pivotCheckShape(table, d, rec, &why));
        d = def;
        d.replace("<s v=\"West\"/>", "<d v=\"2023-03-15T00:00:00\"/>");
        QVERIFY(!pivotCheckShape(table, d, rec, &why));   // a date item among the strings, with nothing saying so
        d = def;
        d.replace("containsInteger=\"1\"", "containsInteger=\"1\" containsDate=\"1\"");
        QVERIFY(!pivotCheckShape(table, d, rec, &why));
    }

    // A total is the sum of the sums of its groups (each added in the order of the records), as the original program has it: 1e16 and 1 in one group, and -1e16 in the other.
    void aTotalIsTheSumOfTheSumsOfItsGroups()
    {
        const QByteArray rec = "<pivotCacheRecords xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"3\">"
                               "<r><x v=\"0\"/><x v=\"0\"/><n v=\"1e16\"/></r><r><x v=\"1\"/><x v=\"0\"/><n v=\"-1e16\"/></r><r><x v=\"0\"/><x v=\"0\"/><n v=\"1\"/></r></pivotCacheRecords>";
        QByteArray def = cacheDefinition();
        def.replace("recordCount=\"6\"", "recordCount=\"3\"");
        const Worked w = work(tableDefinition(false, QStringLiteral("gridDropZones=\"1\"")), def, rec);
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.grid.at(2, 1).number, 1e16);   // East: 1e16 + 1 (the 1 is lost)
        QCOMPARE(w.grid.at(3, 1).number, -1e16);
        QCOMPARE(w.grid.at(4, 1).number, 0.0);    // a flat sum in the order of the records would be 1
    }

    // The classic table with the values across: the caption of the values over them in the compact form too; the format "none" has no line of captions; the last row field has no blank line after its items.
    void theCaptionsOfTheValuesAcrossAndTheFormatNone()
    {
        // two values across, no column field, one row field: Region down the side
        QString xml = QString::fromUtf8(tableDefinition(false));
        xml.replace(QStringLiteral("<dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"2\" baseField=\"0\" baseItem=\"0\"/></dataFields>"),
                    QStringLiteral("<dataFields count=\"2\"><dataField name=\"A\" fld=\"2\" baseField=\"0\" baseItem=\"0\"/><dataField name=\"B\" fld=\"2\" subtotal=\"max\" baseField=\"0\" baseItem=\"0\"/></dataFields>"));
        xml.replace(QStringLiteral("<rowFields count=\"1\"><field x=\"0\"/></rowFields>"), QStringLiteral("<rowFields count=\"1\"><field x=\"0\"/></rowFields><colFields count=\"1\"><field x=\"-2\"/></colFields>"));
        QString classic = xml;
        classic.replace(QStringLiteral("compact=\"0\" outline=\"0\" showAll=\"0\""), QStringLiteral("showAll=\"0\""));
        classic.replace(QStringLiteral("compact=\"0\" compactData=\"0\""), QStringLiteral("compactData=\"0\" gridDropZones=\"1\""));
        Worked w = work(classic.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 0), (QStringList{QString(), QStringLiteral("Values"), QString()}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("Row Labels"), QStringLiteral("A"), QStringLiteral("B")}));
        QCOMPARE(w.grid.firstDataRow, 2);
        // the same with no classic grid (a table made now): the compact form has the caption of the values over them as well
        QString modern = classic;
        modern.replace(QStringLiteral(" gridDropZones=\"1\""), QString());
        w = work(modern.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 0), (QStringList{QString(), QStringLiteral("Values"), QString()}));
        QCOMPARE(rowText(w.grid, 1), (QStringList{QStringLiteral("Row Labels"), QStringLiteral("A"), QStringLiteral("B")}));
        QCOMPARE(w.grid.firstDataRow, 2);
        // the format none: the one line of captions
        QString none = xml;
        none.replace(QStringLiteral("<pivotTableDefinition "), QStringLiteral("<pivotTableDefinition autoFormatId=\"4097\" gridDropZones=\"1\" "));
        w = work(none.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 0), (QStringList{QStringLiteral("Region"), QStringLiteral("A"), QStringLiteral("B")}));
        QCOMPARE(w.grid.firstDataRow, 1);
        QCOMPARE(w.grid.firstHeaderRow, 0);
        // a blank line after each item, asked of the only row field: none
        QString blank = xml;
        blank.replace(QStringLiteral("<pivotField axis=\"axisRow\" "), QStringLiteral("<pivotField axis=\"axisRow\" insertBlankRow=\"1\" "));
        w = work(blank.toUtf8());
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(rowText(w.grid, 3).value(0), QStringLiteral("West"));
    }

    // What the original program will not open: a text of more than 255 characters among the shared items; a selection of the view outside the lines of the table.
    void aLongSharedItemAndAStaleSelectionAreRefused()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        PivotTable placed = w.table;
        pivotApplyGrid(&placed, w.grid, 2, 4);
        const QByteArray def = writePivotCacheDefinition(cacheDefinition(), w.cache, w.cache.recordCount, 45001.5, DateSystem::Date1900);
        const QByteArray rec = writePivotCacheRecords(w.cache, DateSystem::Date1900);
        const QByteArray table = writePivotTable(tableDefinition(true), placed, false);
        QString why;
        QByteArray d = def;
        d.replace("<s v=\"West\"/>", "<s v=\"" + QByteArray(256, 'w') + "\"/>");
        QVERIFY(!pivotCheckShape(table, d, rec, &why));
        d = def;
        d.replace("<s v=\"West\"/>", "<s v=\"" + QByteArray(255, 'w') + "\"/>");
        QVERIFY2(pivotCheckShape(table, d, rec, &why), qPrintable(why));
        const int lines = QString::fromUtf8(table).count(QStringLiteral("<i")) ;
        Q_UNUSED(lines)
        QVERIFY2(pivotCheckSelection("<pivotSelection axis=\"axisRow\" start=\"1\" max=\"3\"/>", table, &why), qPrintable(why));
        QVERIFY(!pivotCheckSelection("<pivotSelection axis=\"axisRow\" start=\"1\" max=\"9\"/>", table, &why));
        QVERIFY(!pivotCheckSelection("<pivotSelection axis=\"axisRow\" start=\"9\" max=\"9\"/>", table, &why));
        QVERIFY(pivotCheckSelection("<pivotSelection axis=\"axisCol\" start=\"9\" max=\"99\"/>", table, &why));   // (columns: files of the original program have them outside)
    }

    // Hostile parts: a field that lists a million subtotal lines gets one of each function, and more fields on an axis than the work allows are refused.
    void subtotalListsAndLevelsAreBounded()
    {
        PivotCache c;
        const int n = 66;
        c.recordCount = 1;
        for (int f = 0; f < n; ++f) {
            PivotCacheField cf;
            cf.name = QStringLiteral("F%1").arg(f);
            cf.hasShared = true;
            cf.sharedCount = 1;
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QStringLiteral("a");
            cf.items.append(v);
            cf.records.append(0);
            c.fields.append(cf);
        }
        auto tableOf = [&](int rows, const QString &subtotals) {
            QString fields, rowList;
            for (int f = 0; f < n; ++f) {
                fields += f < rows ? QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\"><items count=\"2\"><item x=\"0\"/><item t=\"default\"/></items></pivotField>")
                                   : QStringLiteral("<pivotField dataField=\"1\"/>");
                if (f < rows) rowList += QStringLiteral("<field x=\"%1\"/>").arg(f);
            }
            if (!subtotals.isEmpty()) fields.replace(QStringLiteral("<item t=\"default\"/>"), subtotals);
            return QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\"><location ref=\"A1:B2\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/>"
                                  "<pivotFields count=\"%2\">%3</pivotFields><rowFields count=\"%4\">%5</rowFields><dataFields count=\"1\"><dataField name=\"S\" fld=\"%6\" subtotal=\"count\"/></dataFields></pivotTableDefinition>")
                .arg(QLatin1String(kNs)).arg(n).arg(fields).arg(rows).arg(rowList).arg(n - 1).toUtf8();
        };
        PivotTable t;
        PivotGrid g;
        QString why;
        // 65 fields on the rows: refused
        QVERIFY2(readPivotTable(tableOf(65, QString()), &t, &why), qPrintable(why));
        QVERIFY(!computePivot(t, c, &g, &why));
        QVERIFY2(why.contains(QLatin1String("axis")), qPrintable(why));
        // the same with 3: worked out, and a list of 100,000 subtotal lines of one function is one line
        QString many = QStringLiteral("<item t=\"sum\"/>");
        QString list;
        for (int i = 0; i < 100000; ++i) list += many;
        QVERIFY2(readPivotTable(tableOf(3, list), &t, &why), qPrintable(why));
        QVERIFY2(computePivot(t, c, &g, &why), qPrintable(why));
        QVERIFY2(g.rows < 20, qPrintable(QString::number(g.rows)));
    }

    // Subtotals of nested fields: each group has its line after it, the inner group's before the outer's.
    void nestedGroupsHaveTheirSubtotals()
    {
        PivotCache c;
        c.recordCount = 4;
        auto text = [](const char *s) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QString::fromLatin1(s);
            return v;
        };
        auto fieldOf = [&](const char *name, std::initializer_list<const char *> items, std::initializer_list<int> recs) {
            PivotCacheField f;
            f.name = QString::fromLatin1(name);
            f.hasShared = true;
            for (const char *i : items) f.items.append(text(i));
            f.sharedCount = int(f.items.size());
            for (int r : recs) f.records.append(r);
            return f;
        };
        c.fields.append(fieldOf("A", {"x", "y"}, {0, 0, 0, 1}));
        c.fields.append(fieldOf("B", {"p", "q"}, {0, 0, 1, 0}));
        c.fields.append(fieldOf("C", {"m", "n"}, {0, 1, 0, 0}));
        PivotCacheField amount;
        amount.name = QStringLiteral("N");
        const double nums[] = {1, 2, 4, 8};
        for (int i = 0; i < 4; ++i) {
            PivotValue v;
            v.kind = PivotValue::Number;
            v.number = nums[i];
            amount.items.append(v);
            amount.records.append(i);
        }
        c.fields.append(amount);
        QString fields;
        for (int f = 0; f < 3; ++f)
            fields += QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\"><items count=\"%1\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>").arg(3);
        const QByteArray xml = QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\"><location ref=\"A1:B2\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"3\"/>"
                                             "<pivotFields count=\"4\">%2<pivotField dataField=\"1\"/></pivotFields><rowFields count=\"3\"><field x=\"0\"/><field x=\"1\"/><field x=\"2\"/></rowFields>"
                                             "<dataFields count=\"1\"><dataField name=\"S\" fld=\"3\"/></dataFields></pivotTableDefinition>").arg(QLatin1String(kNs), fields).toUtf8();
        PivotTable t;
        PivotGrid g;
        QString why;
        QVERIFY2(readPivotTable(xml, &t, &why), qPrintable(why));
        QVERIFY2(computePivot(t, c, &g, &why), qPrintable(why));
        // a table made now, in the tabular form, with one value and nothing across: one line of names, the value's name last (no line of captions, no \"Total\")
        QCOMPARE(rowText(g, 0), (QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("S")}));
        QCOMPARE(g.firstDataRow, 1);
        QStringList lines;
        for (int r = g.firstDataRow; r < g.rows; ++r) lines << rowText(g, r).join(QLatin1Char('|'));
        QCOMPARE(lines, (QStringList{QStringLiteral("x|p|m|1"), QStringLiteral("||n|2"), QStringLiteral("|p Total||3"), QStringLiteral("|q|m|4"), QStringLiteral("|q Total||4"), QStringLiteral("x Total|||7"),
                                     QStringLiteral("y|p|m|8"), QStringLiteral("|p Total||8"), QStringLiteral("y Total|||8"), QStringLiteral("Grand Total|||15")}));
        // GETPIVOTDATA over the same table: a leaf, the subtotals of the two outer fields, and the grand total; items listed in another order than the cache has them; an item that is hidden
        auto pair = [&](const char *field, const char *item) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QString::fromLatin1(item);
            return std::make_pair(QString::fromLatin1(field), v);
        };
        auto lookupOf = [&](const PivotTable &table) {
            auto grid = std::make_shared<PivotGrid>();
            QString problem;
            return computePivot(table, c, grid.get(), &problem) ? std::make_shared<PivotLookup>(std::make_shared<PivotTable>(table), std::make_shared<PivotCache>(c), grid) : std::shared_ptr<PivotLookup>();
        };
        PivotCell cell;
        auto lookup = lookupOf(t);
        QVERIFY(lookup);
        QVERIFY(lookup->find(QStringLiteral("S"), {pair("A", "x"), pair("B", "p"), pair("C", "n")}, &cell));
        QCOMPARE(cell.number, 2.0);
        QVERIFY(lookup->find(QStringLiteral("S"), {pair("A", "x"), pair("B", "p")}, &cell));
        QCOMPARE(cell.number, 3.0);
        QVERIFY(lookup->find(QStringLiteral("S"), {pair("A", "x")}, &cell));
        QCOMPARE(cell.number, 7.0);
        QVERIFY(lookup->find(QStringLiteral("S"), {}, &cell));
        QCOMPARE(cell.number, 15.0);
        QVERIFY(!lookup->find(QStringLiteral("S"), {pair("A", "y"), pair("B", "q")}, &cell));   // (there is no such group)
        QVERIFY(!lookup->find(QStringLiteral("S"), {pair("B", "p")}, &cell));                   // (B without A: not a group the rows give)
        PivotTable reordered = t;
        std::swap(reordered.fields[1].items[0], reordered.fields[1].items[1]);   // q before p
        lookup = lookupOf(reordered);
        QVERIFY(lookup);
        QVERIFY(lookup->find(QStringLiteral("S"), {pair("A", "x"), pair("B", "p")}, &cell));
        QCOMPARE(cell.number, 3.0);
        QVERIFY(lookup->find(QStringLiteral("S"), {pair("A", "x"), pair("B", "q")}, &cell));
        QCOMPARE(cell.number, 4.0);
        PivotTable hidden = t;
        hidden.fields[1].items[0].hidden = true;   // p
        lookup = lookupOf(hidden);
        QVERIFY(lookup);
        QVERIFY(!lookup->find(QStringLiteral("S"), {pair("A", "x"), pair("B", "p")}, &cell));
        QVERIFY(lookup->find(QStringLiteral("S"), {pair("A", "x"), pair("B", "q")}, &cell));
        QCOMPARE(cell.number, 4.0);
        QVERIFY(lookup->find(QStringLiteral("S"), {pair("A", "x")}, &cell));
        QCOMPARE(cell.number, 4.0);   // (the total leaves out what is hidden)
    }

    // A value renamed and given another function in one step keeps the sort by it; a filter on a field with no list of items is kept when the data is read again.
    void aRenamedValueKeepsItsSortAndAFilterWithNoItemsIsKept()
    {
        const Worked w = work(tableDefinition(false, QString(), QString(), QString(), QStringLiteral("<pageFields count=\"1\"><pageField fld=\"1\" item=\"1\" hier=\"-1\"/></pageFields>")));
        QVERIFY2(w.ok, qPrintable(w.why));
        QCOMPARE(w.table.pageFields.size(), 1);
        QCOMPARE(w.table.pageFields[0].item, 1);
        PivotTable fresh = w.table;
        PivotCache next = w.cache;
        next.remap.resize(next.fields.size());
        next.fromField.clear();
        for (int f = 0; f < next.fields.size(); ++f) {
            next.fromField.append(f);
            for (int i = 0; i < next.fields[f].items.size(); ++i) next.remap[f].append(i);
        }
        matchPivotItems(&fresh, w.cache, next);
        QCOMPARE(fresh.pageFields.size(), 1);
        QCOMPARE(fresh.pageFields[0].item, 1);
        PivotTable old = w.table, now = w.table;
        old.fields[0].sortByData = 0;
        now.fields[0].sortByData = 0;
        old.dataFields[0].name = QStringLiteral("Sum of Amount");
        now.dataFields[0].name = QStringLiteral("Mean");
        now.dataFields[0].subtotal = QStringLiteral("average");
        pivotRemapDataFields(old, &now);
        QCOMPARE(now.fields[0].sortByData, 0);
    }

    // A pivot table part nested deeper than any table is is not given to the XML parser to be written back (which takes time that grows with the square of the depth): the write is refused at once.
    void aPivotTablePartNestedThirtyThousandDeepIsNotParsedToBeWritten()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        QByteArray deep = tableDefinition(true);
        const qsizetype at = deep.lastIndexOf("</pivotTableDefinition>");
        QVERIFY(at > 0);
        deep.insert(at, "<extLst>" + QByteArray("<ext>").repeated(30000) + QByteArray("</ext>").repeated(30000) + "</extLst>");
        QElapsedTimer timer;
        timer.start();
        const QByteArray written = writePivotTable(deep, w.table, false);
        QVERIFY(written.isEmpty());
        QVERIFY2(timer.elapsed() < 2000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QStringLiteral("%1 ms").arg(timer.elapsed())));
    }

    // GETPIVOTDATA over a table of sixty thousand lines finds each value by the place of its item, not by passing the items of the field: six thousand asks, each for an item near the end, take
    // a moment. (A ceiling many times what they take alone.)
    void aLookupOverATableOfSixtyThousandLinesDoesNotPassTheItemsForEachAsk()
    {
        const int n = 60000;
        PivotCache c;
        c.recordCount = n;
        PivotCacheField key, amount;
        key.name = QStringLiteral("K");
        key.hasShared = true;
        amount.name = QStringLiteral("N");
        for (int i = 0; i < n; ++i) {
            PivotValue t, v;
            t.kind = PivotValue::Text;
            t.text = QStringLiteral("i%1").arg(i);
            key.items.append(t);
            key.records.append(i);
            v.kind = PivotValue::Number;
            v.number = i % 7;
            amount.items.append(v);
            amount.records.append(i);
        }
        key.sharedCount = n;
        c.fields.append(key);
        c.fields.append(amount);
        QString items;
        for (int i = 0; i < n; ++i) items += QStringLiteral("<item x=\"%1\"/>").arg(i);
        const QByteArray xml = QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\"><location ref=\"A1:B2\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/>"
                                             "<pivotFields count=\"2\"><pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\"><items count=\"%2\">%3<item t=\"default\"/></items></pivotField><pivotField dataField=\"1\"/></pivotFields>"
                                             "<rowFields count=\"1\"><field x=\"0\"/></rowFields><dataFields count=\"1\"><dataField name=\"S\" fld=\"1\"/></dataFields></pivotTableDefinition>").arg(QLatin1String(kNs)).arg(n + 1).arg(items).toUtf8();
        PivotTable t;
        QString why;
        QVERIFY2(readPivotTable(xml, &t, &why), qPrintable(why));
        auto grid = std::make_shared<PivotGrid>();
        QVERIFY2(computePivot(t, c, grid.get(), &why), qPrintable(why));
        PivotLookup lookup(std::make_shared<PivotTable>(t), std::make_shared<PivotCache>(c), grid);
        bool all = true;
        const qint64 best = bestNanoseconds([&] {
            for (int k = 0; k < 6000; ++k) {
                PivotValue v;
                v.kind = PivotValue::Text;
                v.text = QStringLiteral("i%1").arg(n - 1 - k);
                PivotCell cell;
                all = lookup.find(QStringLiteral("S"), {{QStringLiteral("K"), v}}, &cell) && cell.number == double((n - 1 - k) % 7) && all;
            }
        }, 3);
        QVERIFY(all);
        QVERIFY2(best < 400000000LL, qPrintable(QStringLiteral("%1 ms for 6000 lookups").arg(best / 1000000)));
    }

    // GETPIVOTDATA: a value of the table by its data field and the items of its lines; the totals when fewer fields are named; nothing for what the table does not show; and the arguments of a cell.
    void aValueOfTheTableIsFoundByItsItemsAndItsArgumentsAreMade()
    {
        const Worked w = work(tableDefinition(true));
        QVERIFY2(w.ok, qPrintable(w.why));
        auto text = [](const char *s) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QString::fromLatin1(s);
            return v;
        };
        PivotCell cell;
        QVERIFY(pivotGetData(w.table, w.cache, w.grid, QStringLiteral("Sum of Amount"), {{QStringLiteral("Region"), text("East")}, {QStringLiteral("Month"), text("Jan")}}, &cell));
        QCOMPARE(cell.number, 15.0);
        // in the other order of the fields, in other case, and by the name of the field the value adds up
        QVERIFY(pivotGetData(w.table, w.cache, w.grid, QStringLiteral("amount"), {{QStringLiteral("month"), text("feb")}, {QStringLiteral("REGION"), text("west")}}, &cell));
        QCOMPARE(cell.number, 7.0);
        // the total of a region, of a month, and of all
        QVERIFY(pivotGetData(w.table, w.cache, w.grid, QStringLiteral("Sum of Amount"), {{QStringLiteral("Region"), text("East")}}, &cell));
        QCOMPARE(cell.number, 35.0);
        QVERIFY(pivotGetData(w.table, w.cache, w.grid, QStringLiteral("Sum of Amount"), {}, &cell));
        QCOMPARE(cell.number, 49.0);
        // what is not shown: an item that is not there, a field that is not in the table, a month named without its region (not a group the rows give), another value
        QVERIFY(!pivotGetData(w.table, w.cache, w.grid, QStringLiteral("Sum of Amount"), {{QStringLiteral("Region"), text("North")}}, &cell));
        QVERIFY(!pivotGetData(w.table, w.cache, w.grid, QStringLiteral("Sum of Amount"), {{QStringLiteral("Color"), text("Red")}}, &cell));
        QVERIFY(!pivotGetData(w.table, w.cache, w.grid, QStringLiteral("Sum of Price"), {}, &cell));
        // the arguments of the cell East, Jan; of the grand total; of the total of West
        QString data;
        std::vector<std::pair<QString, PivotValue>> items;
        QVERIFY(pivotGetDataArguments(w.table, w.cache, w.grid, w.grid.firstDataRow, w.grid.firstDataCol, &data, &items));
        QCOMPARE(data, QStringLiteral("Sum of Amount"));
        QCOMPARE(int(items.size()), 2);
        QCOMPARE(items[0].first, QStringLiteral("Region"));
        QCOMPARE(items[0].second.text, QStringLiteral("East"));
        QCOMPARE(items[1].first, QStringLiteral("Month"));
        QCOMPARE(items[1].second.text, QStringLiteral("Jan"));
        QVERIFY(pivotGetDataArguments(w.table, w.cache, w.grid, w.grid.rows - 1, w.grid.cols - 1, &data, &items));
        QVERIFY(items.empty());
        QVERIFY(pivotGetDataArguments(w.table, w.cache, w.grid, w.grid.firstDataRow + 1, w.grid.cols - 1, &data, &items));
        QCOMPARE(int(items.size()), 1);
        QCOMPARE(items[0].second.text, QStringLiteral("West"));
        // a label is not a value
        QVERIFY(!pivotGetDataArguments(w.table, w.cache, w.grid, 0, 0, &data, &items));
    }

    // The list of pivot caches in a workbook that writes its elements with a prefix, and binds the relationships to another prefix: the new elements follow the file's own.
    void newPivotCachesTakeTheFilesPrefixes()
    {
        const QByteArray main = "http://schemas.openxmlformats.org/spreadsheetml/2006/main", rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
        QByteArray out;
        // a list there already, with prefixes
        const QByteArray prefixed = "<x:workbook xmlns:x=\"" + main + "\" xmlns:rel=\"" + rel + "\"><x:sheets/><x:calcPr/><x:pivotCaches><x:pivotCache cacheId=\"0\" rel:id=\"rId1\"/></x:pivotCaches></x:workbook>";
        QVERIFY(addPivotCaches(prefixed, {{5, QStringLiteral("rIdNew")}}, &out));
        QVERIFY2(out.contains("<x:pivotCache cacheId=\"5\" rel:id=\"rIdNew\"/></x:pivotCaches>"), out.constData());
        // no list, the relationships bound to "r": made after the calculation settings, before what follows
        const QByteArray plain = "<workbook xmlns=\"" + main + "\" xmlns:r=\"" + rel + "\"><sheets/><calcPr/><extLst/></workbook>";
        QVERIFY(addPivotCaches(plain, {{2, QStringLiteral("rIdA")}, {3, QStringLiteral("rIdB")}}, &out));
        QVERIFY2(out.contains("<calcPr/><pivotCaches><pivotCache cacheId=\"2\" r:id=\"rIdA\"/><pivotCache cacheId=\"3\" r:id=\"rIdB\"/></pivotCaches><extLst/>"), out.constData());
        // no list, and the relationships bound to nothing: declared where they are used
        const QByteArray unbound = "<workbook xmlns=\"" + main + "\"><sheets/><calcPr/></workbook>";
        QVERIFY(addPivotCaches(unbound, {{1, QStringLiteral("rIdZ")}}, &out));
        QVERIFY2(out.contains("<pivotCache cacheId=\"1\" r:id=\"rIdZ\" xmlns:r=\"" + rel + "\"/></pivotCaches></workbook>"), out.constData());
        // and a prefix that is not "r", with no list
        const QByteArray other = "<workbook xmlns=\"" + main + "\" xmlns:q=\"" + rel + "\"><sheets/><calcPr/></workbook>";
        QVERIFY(addPivotCaches(other, {{1, QStringLiteral("rIdY")}}, &out));
        QVERIFY2(out.contains("q:id=\"rIdY\""), out.constData());
    }

    // GETPIVOTDATA with items that are dates, numbers, accents, and text that reads as a number or a date; and the time many asks take on a table of ten thousand lines.
    void itemsAreMatchedByWhatTheySay()
    {
        PivotCache c;
        c.recordCount = 3;
        auto field = [](const char *name, QVector<PivotValue> items, QVector<qint32> recs) {
            PivotCacheField f;
            f.name = QString::fromLatin1(name);
            f.hasShared = true;
            f.items = items;
            f.sharedCount = int(items.size());
            f.records = recs;
            return f;
        };
        auto date = [](double d) {
            PivotValue v;
            v.kind = PivotValue::Date;
            v.number = d;
            return v;
        };
        auto number = [](double d) {
            PivotValue v;
            v.kind = PivotValue::Number;
            v.number = d;
            return v;
        };
        auto text = [](const QString &t) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = t;
            return v;
        };
        c.fields.append(field("Day", {date(36906), date(36907), date(36908)}, {0, 1, 2}));          // 2001-01-15, -16, -17
        c.fields.append(field("Rate", {number(0.3), number(1.5), number(2)}, {0, 1, 2}));
        c.fields.append(field("Name", {text(QStringLiteral("Zoë")), text(QStringLiteral("Zoe")), text(QStringLiteral("2001"))}, {0, 1, 2}));
        PivotCacheField amount;
        amount.name = QStringLiteral("Amount");
        for (int i = 0; i < 3; ++i) {
            amount.items.append(number(10 * (i + 1)));
            amount.records.append(i);
        }
        c.fields.append(amount);
        auto tableFor = [&](int rowField) {
            QString fields;
            for (int f = 0; f < 3; ++f)
                fields += f == rowField ? QStringLiteral("<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\"><items count=\"4\"><item x=\"2\"/><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>")
                                       : QStringLiteral("<pivotField/>");
            const QByteArray xml = QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\"><location ref=\"A1:B2\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/>"
                                                 "<pivotFields count=\"4\">%2<pivotField dataField=\"1\"/></pivotFields><rowFields count=\"1\"><field x=\"%3\"/></rowFields>"
                                                 "<dataFields count=\"1\"><dataField name=\"S\" fld=\"3\"/></dataFields></pivotTableDefinition>").arg(QLatin1String(kNs), fields).arg(rowField).toUtf8();
            auto t = std::make_shared<PivotTable>();
            QString why;
            if (!readPivotTable(xml, t.get(), &why)) return std::shared_ptr<PivotLookup>();
            auto g = std::make_shared<PivotGrid>();
            if (!computePivot(*t, c, g.get(), &why)) return std::shared_ptr<PivotLookup>();
            return std::make_shared<PivotLookup>(t, std::make_shared<PivotCache>(c), g);
        };
        PivotCell cell;
        // dates: the serial number, a date written as text (with the reading the engine gives it), and a text that is not that date
        auto days = tableFor(0);
        QVERIFY(days);
        QVERIFY(days->find(QStringLiteral("S"), {{QStringLiteral("Day"), number(36907)}}, &cell));   // (the items are listed in another order than the cache has them: x = 2, 0, 1)
        QCOMPARE(cell.number, 20.0);
        PivotValue written = text(QStringLiteral("1/17/2001"));
        written.reading = true;
        written.number = 36908;
        QVERIFY(days->find(QStringLiteral("S"), {{QStringLiteral("Day"), written}}, &cell));
        QCOMPARE(cell.number, 30.0);
        QVERIFY(!days->find(QStringLiteral("S"), {{QStringLiteral("Day"), text(QStringLiteral("1/17/2001"))}}, &cell));   // (no reading: it is only a text)
        // numbers: the same to 15 digits is the same (0.1 + 0.2 is 0.3), and a text that reads as the number is that item
        auto rates = tableFor(1);
        QVERIFY(rates);
        QVERIFY(rates->find(QStringLiteral("S"), {{QStringLiteral("Rate"), number(0.1 + 0.2)}}, &cell));
        QCOMPARE(cell.number, 10.0);
        PivotValue one = text(QStringLiteral("1.5"));
        one.reading = true;
        one.number = 1.5;
        QVERIFY(rates->find(QStringLiteral("S"), {{QStringLiteral("Rate"), one}}, &cell));
        QCOMPARE(cell.number, 20.0);
        // texts: without regard to case, with regard to an accent; a number is the text of that number
        auto names = tableFor(2);
        QVERIFY(names);
        QVERIFY(names->find(QStringLiteral("S"), {{QStringLiteral("Name"), text(QStringLiteral("ZOË"))}}, &cell));
        QCOMPARE(cell.number, 10.0);
        QVERIFY(names->find(QStringLiteral("S"), {{QStringLiteral("Name"), text(QStringLiteral("zoe"))}}, &cell));
        QCOMPARE(cell.number, 20.0);
        QVERIFY(names->find(QStringLiteral("S"), {{QStringLiteral("Name"), number(2001)}}, &cell));
        QCOMPARE(cell.number, 30.0);
    }

    // Ten thousand asks over a table of ten thousand lines (the time is told, not held to a number: the check is that each ask is a few lookups, so the count of lines is not in it).
    void manyAsksOverAnEnormousTableAreCheap()
    {
        const int n = 10000;
        PivotCache c;
        c.recordCount = n;
        PivotCacheField id, amount;
        id.name = QStringLiteral("Id");
        id.hasShared = true;
        amount.name = QStringLiteral("Amount");
        for (int i = 0; i < n; ++i) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QStringLiteral("item %1").arg(i);
            id.items.append(v);
            id.records.append(i);
            PivotValue a;
            a.kind = PivotValue::Number;
            a.number = i;
            amount.items.append(a);
            amount.records.append(i);
        }
        id.sharedCount = n;
        c.fields = {id, amount};
        const QByteArray xml = QStringLiteral("<pivotTableDefinition xmlns=\"%1\" name=\"t\" cacheId=\"1\" compact=\"0\"><location ref=\"A1:B2\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/>"
                                             "<pivotFields count=\"2\"><pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\"/><pivotField dataField=\"1\"/></pivotFields><rowFields count=\"1\"><field x=\"0\"/></rowFields>"
                                             "<dataFields count=\"1\"><dataField name=\"S\" fld=\"1\"/></dataFields></pivotTableDefinition>").arg(QLatin1String(kNs)).toUtf8();
        auto t = std::make_shared<PivotTable>();
        QString why;
        QVERIFY2(readPivotTable(xml, t.get(), &why), qPrintable(why));
        auto g = std::make_shared<PivotGrid>();
        QVERIFY2(computePivot(*t, c, g.get(), &why), qPrintable(why));
        QElapsedTimer timer;
        timer.start();
        PivotLookup lookup(t, std::make_shared<PivotCache>(c), g);
        const qint64 made = timer.elapsed();
        PivotCell cell;
        for (int i = 0; i < n; ++i) {
            PivotValue v;
            v.kind = PivotValue::Text;
            v.text = QStringLiteral("item %1").arg(n - 1 - i);
            QVERIFY(lookup.find(QStringLiteral("S"), {{QStringLiteral("Id"), v}}, &cell));
            QCOMPARE(cell.number, double(n - 1 - i));
        }
        qInfo("GETPIVOTDATA: lookup made in %lld ms, %d asks in %lld ms", made, n, timer.elapsed() - made);
    }

    // A day the calendar has no date for (day 60 of the 1900 system, a negative day) is a number item in the definition, in the records, and in the marks of the field.
    void daysWithNoDateAreWrittenAsNumbers()
    {
        PivotCache c;
        PivotCacheField shared, inlined;
        shared.name = QStringLiteral("S");
        shared.hasShared = true;
        inlined.name = QStringLiteral("I");
        const double serials[] = {60, -5, 45000};
        for (int i = 0; i < 3; ++i) {
            PivotValue v;
            v.kind = PivotValue::Date;
            v.number = serials[i];
            shared.items.append(v);
            inlined.items.append(v);
            shared.records.append(i);
            inlined.records.append(i);
        }
        shared.sharedCount = 3;
        c.fields = {shared, inlined};
        c.recordCount = 3;
        const QByteArray original = "<pivotCacheDefinition xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:B4\" sheet=\"S\"/></cacheSource><cacheFields count=\"2\"/></pivotCacheDefinition>";
        const QByteArray def = writePivotCacheDefinition(original, c, 3, 45000, DateSystem::Date1900);
        QVERIFY2(def.contains("<n v=\"60\"/>") && def.contains("<n v=\"-5\"/>") && def.contains("<d v=\"2023-03-15T00:00:00\"/>"), def.constData());
        QVERIFY2(def.contains("containsMixedTypes=\"1\"") && !def.contains("minValue") && def.contains("minDate=\"2023-03-15T00:00:00\""), def.constData());
        const QByteArray rec = writePivotCacheRecords(c, DateSystem::Date1900);
        QVERIFY2(rec.contains("<n v=\"60\"/>") && rec.contains("<n v=\"-5\"/>") && rec.contains("<d v=\"2023-03-15T00:00:00\"/>"), rec.constData());
        QVERIFY(!rec.contains("1900-"));
    }
};

JP_TEST_CLASS(SheetPivotTests)
#include "tst_sheet_pivot.moc"
