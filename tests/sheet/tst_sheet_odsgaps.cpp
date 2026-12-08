// Tests of the parts of "Open .ods and .ots" that no other test asserts: the kinds of file (.ots, the versions of the standard, the generators), the parts the line names but the
// reader leaves alone (database ranges, links, print ranges, headers and footers: each asserted as the line says it, and marked as a known gap where the reader does not do it), each
// cause for which a data validation rule is left out, the pivot table notices for values shown against other items and for a name the copy cannot keep, and the underline and the
// strike-through of a conditional format's look. Every document is built in memory by odshelpers.
#include "odshelpers.h"

#include "io/zip.h"
#include "sheet/foreignbook.h"
#include "sheet/ods.h"
#include "sheet/oldsave.h"
#include "sheet/pivot.h"
#include "sheet/pivotbook.h"

namespace {

bool openNamed(const QByteArray &bytes, const QString &name, Workbook *wb, QString *why) { return openBytes(bytes, name, wb, why); }

Sheet sheetOf(const Workbook &wb, int index = 0)
{
    Sheet s;
    wb.readSheet(index, &s);
    return s;
}

// What the person is told when the workbook is opened (every sheet read first: some counts are those of the sheets read whole).
QStringList toldOf(const Workbook &wb)
{
    for (int i = 0; i < wb.info().sheets.size(); ++i) sheetOf(wb, i);
    return wb.skippedFeatures() + wb.foreignBook()->changed();
}

QString joined(const QStringList &list) { return list.join(QLatin1Char('|')); }

QByteArray odsOf(const Workbook &wb, CopyReport *report, QString *why)
{
    QByteArray ods;
    if (!saveOds(wb, &ods, report, why)) return QByteArray();
    return ods;
}

// ---- data validation

QString rule(const QString &name, const QString &condition)
{
    return QStringLiteral("<table:content-validation table:name=\"%1\" table:condition=\"%2\" table:base-cell-address=\"S.A1\"/>").arg(name, condition.toHtmlEscaped());
}

QByteArray validationBook(const QString &rules, const QString &cells)
{
    return buildOds(contentXml(table(QStringLiteral("S"), columns(3) + row(cells)), QString(), QStringLiteral("<table:content-validations>%1</table:content-validations>").arg(rules)));
}

QString checked(const QString &name) { return emptyCell(QStringLiteral("table:content-validation-name=\"%1\"").arg(name)); }

// ---- pivot tables

QString pivot(const QString &fields)
{
    return QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.G2:Data.H4\">"
                          "<table:source-cell-range table:cell-range-address=\"Data.A1:Data.D6\"/>%1</table:data-pilot-table></table:data-pilot-tables>")
        .arg(fields);
}

QString rowField(const QString &name)
{
    return QStringLiteral("<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>").arg(name);
}

// A value field; `attrs` are more attributes of it and `inside` what follows its level.
QString dataField(const QString &name, const QString &attrs = QString(), const QString &inside = QString())
{
    return QStringLiteral("<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"%2><table:data-pilot-level/>%3</table:data-pilot-field>")
        .arg(name, attrs.isEmpty() ? QString() : QLatin1Char(' ') + attrs, inside);
}

QByteArray pivotBook(const QString &fields)
{
    auto line = [](const char *r, const char *p, double q, double a) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(q) + floatCell(a)); };
    const QString head = row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Qty")) + stringCell(QStringLiteral("Amount")));
    return buildOds(contentXml(table(QStringLiteral("Data"), columns(8) + head + line("East", "Pen", 3, 30) + line("East", "Ink", 5, 50) + line("West", "Pen", 2, 20) + line("West", "Ink", 7, 70) + line("North", "Pen", 4, 44) + pivot(fields))));
}

QStringList pivotNotices(const QStringList &all)
{
    QStringList out;
    for (const QString &s : all)
        if (s.contains(QLatin1String("pivot table"))) out << s;
    return out;
}

} // namespace

class SheetOdsGapTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // A template (.ots), each version of the standard the line names, and the two programs that write the files open as any other: the cells are there.
    void templatesVersionsAndGeneratorsOpen()
    {
        const QString body = table(QStringLiteral("S"), columns(2) + row(floatCell(7) + stringCell(QStringLiteral("x"))));
        const QString tmplate = QStringLiteral("application/vnd.oasis.opendocument.spreadsheet-template");
        // the .ots
        {
            Workbook wb;
            QString why;
            QVERIFY2(openNamed(buildOds(contentXml(body), QString(), QByteArray(), {}, tmplate), QStringLiteral("book.ots"), &wb, &why), qPrintable(why));
            QCOMPARE(wb.convertedKind(), QStringLiteral(".ods"));
            QCOMPARE(shown(wb, sheetOf(wb), QStringLiteral("A1")), QStringLiteral("n:7"));
        }
        // the versions: the content names its own
        for (const char *version : {"1.1", "1.2", "1.3"}) {
            QByteArray content = contentXml(body);
            QVERIFY(content.contains("office:version=\"1.3\""));
            content.replace("office:version=\"1.3\"", QByteArray("office:version=\"") + version + "\"");
            Workbook wb;
            QString why;
            QVERIFY2(openNamed(buildOds(content), QStringLiteral("book.ods"), &wb, &why), qPrintable(why));
            QCOMPARE(shown(wb, sheetOf(wb), QStringLiteral("B1")), QStringLiteral("i:x"));
            QVERIFY2(joined(toldOf(wb)).isEmpty(), version);
        }
        // the generators: the meta part says which program wrote the file (the reader does not depend on it)
        for (const char *generator : {"LibreOffice/24.8.0.3$Linux_X86_64 LibreOffice_project/abc", "OpenOffice/4.1.15$Win32 OpenOffice.org_project/xyz"}) {
            const QByteArray meta = QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-meta ") + namespaces().toUtf8() + " office:version=\"1.2\"><office:meta><meta:generator>" + generator
                                    + "</meta:generator></office:meta></office:document-meta>";
            Workbook wb;
            QString why;
            QVERIFY2(openNamed(buildOds(contentXml(body), QString(), QByteArray(), {{QStringLiteral("meta.xml"), meta}}), QStringLiteral("book.ods"), &wb, &why), qPrintable(why));
            QCOMPARE(shown(wb, sheetOf(wb), QStringLiteral("A1")), QStringLiteral("n:7"));
        }
        // a flat document of the template kind
        Workbook flat;
        QString why;
        QVERIFY2(openNamed(buildFods(body), QStringLiteral("book.fods"), &flat, &why), qPrintable(why));
        QCOMPARE(shown(flat, sheetOf(flat), QStringLiteral("A1")), QStringLiteral("n:7"));
    }

    // Database ranges (a filter and a sort), print ranges, and a page style with a header and a footer, as the standard writes them. The line says they are read: the reader does not read
    // them, and says nothing of them (a known gap; the cells beside them are read). Each claim is asserted, and marked as a known gap, so a reader that gains one fails the mark.
    void databaseRangesPrintRangesAndHeadersAreWhatTheLineSaysButNotRead()
    {
        const QString filter = QStringLiteral("<table:database-ranges><table:database-range table:name=\"db1\" table:target-range-address=\"S.A1:S.B3\" table:display-filter-buttons=\"true\">"
                                              "<table:filter><table:filter-and><table:filter-condition table:field-number=\"0\" table:value=\"1\" table:operator=\"=\"/></table:filter-and></table:filter>"
                                              "<table:sort table:bind-styles-to-content=\"false\"><table:sort-by table:field-number=\"1\" table:data-type=\"automatic\" table:order=\"ascending\"/></table:sort>"
                                              "</table:database-range></table:database-ranges>");
        const QString tables = table(QStringLiteral("S"), columns(2) + row(floatCell(1) + floatCell(9)) + row(floatCell(2) + floatCell(8)) + row(floatCell(1) + floatCell(7)), QStringLiteral("table:style-name=\"ta1\" table:print-ranges=\"S.A1:S.B2\"")) + filter;
        const QString masterStyles = QStringLiteral("</office:styles><office:automatic-styles><style:page-layout style:name=\"pm1\"><style:page-layout-properties fo:page-width=\"21cm\" fo:page-height=\"29.7cm\"/>"
                                                    "<style:header-style/><style:footer-style/></style:page-layout></office:automatic-styles>"
                                                    "<office:master-styles><style:master-page style:name=\"Default\" style:page-layout-name=\"pm1\"><style:header><text:p>Page head</text:p></style:header>"
                                                    "<style:footer><text:p>Page foot</text:p></style:footer></style:master-page></office:master-styles><office:styles>");
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(tables, QStringLiteral("<style:style style:name=\"ta1\" style:family=\"table\" style:master-page-name=\"Default\"/>")), masterStyles), QStringLiteral("book.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        // what is read: the cells
        QCOMPARE(shown(wb, s, QStringLiteral("B3")), QStringLiteral("n:7"));
        // database range: filter and sort
        QEXPECT_FAIL("", "known gap: the reader does not read database ranges (filters and sorts); the line says it does", Continue);
        QVERIFY(s.autoFilter.valid());
        QEXPECT_FAIL("", "known gap: the reader does not read database ranges (filters and sorts); the line says it does", Continue);
        QVERIFY(s.autoFilter.active());
        // print range
        QEXPECT_FAIL("", "known gap: the reader does not read print ranges; the line says it does", Continue);
        QVERIFY(s.page.hasPrintArea());
        // headers and footers of the page style
        QEXPECT_FAIL("", "known gap: the reader does not read the headers and footers of page styles; the line says it does", Continue);
        QVERIFY(s.page.headerFooter.oddHeader.contains(QLatin1String("Page head")));
        QEXPECT_FAIL("", "known gap: the reader does not read the headers and footers of page styles; the line says it does", Continue);
        QVERIFY(s.page.headerFooter.oddFooter.contains(QLatin1String("Page foot")));
        // and nothing says they were left out
        const QString told = joined(toldOf(wb));
        QVERIFY2(!told.contains(QLatin1String("filter")) && !told.contains(QLatin1String("print")) && !told.contains(QLatin1String("header")), qPrintable(told));
    }

    // A link in a cell: the text the cell shows is kept and the link is said to be left out (the line says hyperlinks are read).
    void aLinkKeepsItsTextAndIsToldToBeLeftOut()
    {
        const QString linked = cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p><text:a xlink:href=\"https://example.org/a\" xlink:type=\"simple\">Open it</text:a></text:p>"));
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(1) + row(linked)))), QStringLiteral("book.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("i:Open it"));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("hyperlinks")), qPrintable(joined(wb.skippedFeatures())));
        QEXPECT_FAIL("", "known gap: the reader keeps the text of a link and not its address; the line says hyperlinks are read", Continue);
        QCOMPARE(s.links.size(), qsizetype(1));
    }

    // Each cause for which a data validation rule is left out, by itself: the rule is not held, the cell keeps no rule, and the notice for parts not kept names the cause by example.
    // (The notice is one sentence for all the causes; it gives two of them as examples.)
    void eachCauseOfALeftOutValidationRuleIsToldOnItsOwn()
    {
        QString items;
        for (int i = 0; i < 100; ++i) items += (i ? QStringLiteral(";") : QString()) + QStringLiteral("\"item%1\"").arg(i);
        struct Cause {
            const char *what;
            QString condition;
        };
        const Cause causes[] = {
            {"a kind of value with no limit", QStringLiteral("of:cell-content-is-whole-number()")},
            {"a comparison with no kind of value", QStringLiteral("of:cell-content()>5")},
            {"a list item with a comma in it", QStringLiteral("of:cell-content-is-in-list(\"a,b\";\"c\")")},
            {"a typed list over 255 characters", QStringLiteral("of:cell-content-is-in-list(%1)").arg(items)},
        };
        for (const Cause &c : causes) {
            Workbook wb;
            QString why;
            QVERIFY2(openNamed(validationBook(rule(QStringLiteral("r"), c.condition), checked(QStringLiteral("r"))), QStringLiteral("v.ods"), &wb, &why), qPrintable(why));
            QVERIFY2(sheetOf(wb).validations.isEmpty(), c.what);
            QVERIFY2(joined(toldOf(wb)).contains(QLatin1String("data validation rules this program cannot keep")), c.what);
            QVERIFY2(joined(toldOf(wb)).contains(QLatin1String("a limit with no number")) && joined(toldOf(wb)).contains(QLatin1String("a comma in an item")), c.what);
        }
        // a rule that can be held says nothing
        Workbook plain;
        QString why;
        QVERIFY2(openNamed(validationBook(rule(QStringLiteral("r"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>5")), checked(QStringLiteral("r"))), QStringLiteral("v.ods"), &plain, &why), qPrintable(why));
        QCOMPARE(sheetOf(plain).validations.size(), qsizetype(1));
        QVERIFY2(joined(toldOf(plain)).isEmpty(), qPrintable(joined(toldOf(plain))));
    }

    // A value shown against other items (the difference from an item) cannot be held: the table is counted and told with that cause, its cells stay, and a value shown as a percent of a row is held.
    void valuesShownAgainstOtherItemsAreToldWithThatCause()
    {
        const QString against = QStringLiteral("<table:data-pilot-field-reference table:type=\"member-difference\" table:field-name=\"Region\" table:member-type=\"named\" table:member-name=\"East\"/>");
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(pivotBook(rowField(QStringLiteral("Region")) + dataField(QStringLiteral("Amount"), QString(), against)), QStringLiteral("p.ods"), &wb, &why), qPrintable(why));
        QCOMPARE(wb.pivots().tableCount(), 0);
        const QStringList told = pivotNotices(toldOf(wb));
        QCOMPARE(told.size(), 1);
        QVERIFY2(told.first().contains(QLatin1String("(because of values shown against other items; its cells stay as ordinary cells)")), qPrintable(told.first()));
        QCOMPARE(shown(wb, sheetOf(wb), QStringLiteral("D2")), QStringLiteral("n:30"));
        // a percent of the row's total is a way to show a value the table holds
        Workbook held;
        const QString percent = QStringLiteral("<table:data-pilot-field-reference table:type=\"row-percentage\" table:member-type=\"named\"/>");
        QVERIFY2(openNamed(pivotBook(rowField(QStringLiteral("Region")) + dataField(QStringLiteral("Amount"), QString(), percent)), QStringLiteral("p.ods"), &held, &why), qPrintable(why));
        QCOMPARE(held.pivots().tableCount(), 1);
        QVERIFY2(pivotNotices(toldOf(held)).isEmpty(), qPrintable(joined(pivotNotices(toldOf(held)))));
    }

    // A custom name for a value is read, is not written to an .ods copy, and the copy says so; a table with the names it gives by default says nothing.
    void aCustomNameForAValueIsNotKeptByACopyAndTheCopySaysSo()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(pivotBook(rowField(QStringLiteral("Region")) + dataField(QStringLiteral("Amount"), QStringLiteral("table:display-name=\"Takings\""))), QStringLiteral("p.ods"), &wb, &why), qPrintable(why));
        QCOMPARE(wb.pivots().tableCount(), 1);
        QCOMPARE(wb.pivots().table(0).table->dataFields[0].name, QStringLiteral("Takings"));
        CopyReport report;
        const QByteArray ods = odsOf(wb, &report, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        QVERIFY2(joined(report.notKept).contains(QLatin1String("the names given to the values and items of pivot tables")), qPrintable(joined(report.notKept)));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(ods, parts));
        QVERIFY(parts.value(QStringLiteral("content.xml")).contains("data-pilot-table"));
        QVERIFY(!parts.value(QStringLiteral("content.xml")).contains("Takings"));
        // the same table with no name of its own: nothing is lost
        Workbook plain;
        QVERIFY2(openNamed(pivotBook(rowField(QStringLiteral("Region")) + dataField(QStringLiteral("Amount"))), QStringLiteral("p.ods"), &plain, &why), qPrintable(why));
        CopyReport clean;
        QVERIFY2(!odsOf(plain, &clean, &why).isEmpty(), qPrintable(why));
        QVERIFY2(!joined(clean.notKept).contains(QLatin1String("the names given to the values and items of pivot tables")), qPrintable(joined(clean.notKept)));
    }

    // The look of a conditional format's style: an underline and a strike-through (the fill, the color, bold, and italic are asserted with the rules in tst_sheet_odscondfmt.cpp).
    void aRulesLookHasUnderlineAndStrikeThrough()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"Marked\" style:family=\"table-cell\"><style:text-properties style:text-underline-style=\"solid\" style:text-underline-type=\"double\" "
                                              "style:text-line-through-style=\"solid\"/></style:style>");
        const QString format = QStringLiteral("<calcext:conditional-formats><calcext:conditional-format calcext:target-range-address=\"S.A1:S.A2\"><calcext:condition calcext:apply-style-name=\"Marked\" "
                                              "calcext:value=\"&gt;1\" calcext:base-cell-address=\"S.A1\"/></calcext:conditional-format></calcext:conditional-formats>");
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(1) + format + row(floatCell(1)) + row(floatCell(2)))), styles), QStringLiteral("c.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.conditionalFormats.size(), qsizetype(1));
        QVERIFY(s.conditionalFormats[0].dxf >= 0);
        const DifferentialFormat &look = wb.styles().dxfs[s.conditionalFormats[0].dxf];
        QVERIFY(look.strike && *look.strike);
        QVERIFY(look.underline && *look.underline == Underline::Double);
    }
};

JP_TEST_CLASS(SheetOdsGapTests)
#include "tst_sheet_odsgaps.moc"
