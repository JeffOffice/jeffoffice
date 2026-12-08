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
#include "sheet/links.h"
#include "sheet/odsprint.h"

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

// ---- printing and filters

// styles.xml's page layout and master page (spliced in the way the document's styles are: the text closes office:styles and opens it again).
QString pageStyles(const QString &layoutAttrs, const QString &layoutInner, const QString &masterInner)
{
    return QStringLiteral("</office:styles><office:automatic-styles><style:page-layout style:name=\"pm1\"><style:page-layout-properties %1/>%2</style:page-layout></office:automatic-styles>"
                          "<office:master-styles><style:master-page style:name=\"Default\" style:page-layout-name=\"pm1\">%3</style:master-page></office:master-styles><office:styles>")
        .arg(layoutAttrs, layoutInner, masterInner);
}

const char kTableStyle[] = "<style:style style:name=\"ta1\" style:family=\"table\" style:master-page-name=\"Default\"/>";

QString dbRange(const QString &target, const QString &attrs, const QString &inner)
{
    return QStringLiteral("<table:database-ranges><table:database-range table:name=\"db\" table:target-range-address=\"%1\" %2>%3</table:database-range></table:database-ranges>").arg(target, attrs, inner);
}

QString dataRows()
{
    return row(stringCell(QStringLiteral("Name")) + stringCell(QStringLiteral("Qty"))) + row(stringCell(QStringLiteral("a")) + floatCell(1)) + row(stringCell(QStringLiteral("b")) + floatCell(2)) + row(stringCell(QStringLiteral("c")) + floatCell(3));
}

QByteArray bookWith(const QString &extraTable, const QString &after = QString(), const QString &styles = QString())
{
    return buildOds(contentXml(table(QStringLiteral("S"), columns(2) + dataRows() + extraTable, QStringLiteral("table:style-name=\"ta1\"")) + after, QString::fromLatin1(kTableStyle)), styles);
}

QByteArray contentOf(const QByteArray &ods, const QString &part = QStringLiteral("content.xml"))
{
    QMap<QString, QByteArray> parts;
    return jp::readZip(ods, parts) ? parts.value(part) : QByteArray();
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
        QVERIFY(s.autoFilter.valid());
        QVERIFY(s.autoFilter.active());
        QCOMPARE(rangeName(s.autoFilter.ref), QStringLiteral("A1:B3"));
        QCOMPARE(s.autoFilter.columns.size(), qsizetype(1));
        QCOMPARE(int(s.autoFilter.columns[0].kind), int(FilterColumn::Kind::Values));
        QCOMPARE(s.autoFilter.columns[0].values, QStringList{QStringLiteral("1")});
        QVERIFY2(s.autoFilter.sortState.contains(QLatin1String("<sortCondition ref=\"B2:B3\"")) && !s.autoFilter.sortState.contains(QLatin1String("descending")), qPrintable(s.autoFilter.sortState));
        // print range
        QVERIFY(s.page.hasPrintArea());
        QCOMPARE(s.page.printArea.size(), qsizetype(1));
        QCOMPARE(rangeName(s.page.printArea[0]), QStringLiteral("A1:B2"));
        // headers and footers of the page style
        QVERIFY(s.page.headerFooter.oddHeader.contains(QLatin1String("Page head")));
        QVERIFY(s.page.headerFooter.oddFooter.contains(QLatin1String("Page foot")));
        // and nothing says they were left out
        const QString told = joined(toldOf(wb));
        QVERIFY2(!told.contains(QLatin1String("filter")) && !told.contains(QLatin1String("print")) && !told.contains(QLatin1String("header")), qPrintable(told));
    }

    // A link in a cell keeps its address: a web address with its screen tip, a place in the workbook (on a sheet whose name has a space), an e-mail address, and a file; a second, different link
    // in the same cell is left out and said.
    void aLinkKeepsItsAddress()
    {
        auto linked = [](const QString &href, const QString &text, const QString &extra = QString()) {
            return cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p><text:a xlink:href=\"%1\" xlink:type=\"simple\"%3>%2</text:a></text:p>").arg(href.toHtmlEscaped(), text, extra));
        };
        const QString cells = linked(QStringLiteral("https://example.org/a?x=1&y=2"), QStringLiteral("Open it"), QStringLiteral(" office:title=\"The tip\"")) + linked(QStringLiteral("#'My Sheet'.B2"), QStringLiteral("There"))
                              + linked(QStringLiteral("mailto:a@example.org"), QStringLiteral("Mail")) + linked(QStringLiteral("../other.ods"), QStringLiteral("File")) + linked(QStringLiteral("javascript:alert(1)"), QStringLiteral("Bad"));
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(5) + row(cells)) + table(QStringLiteral("My Sheet"), row(floatCell(1))))), QStringLiteral("book.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("i:Open it"));
        QCOMPARE(s.links.size(), qsizetype(5));
        QCOMPARE(s.links[0].target, QStringLiteral("https://example.org/a?x=1&y=2"));
        QCOMPARE(s.links[0].tip, QStringLiteral("The tip"));
        QCOMPARE(rangeName(s.links[0].range), QStringLiteral("A1"));
        QCOMPARE(s.links[1].location, QStringLiteral("'My Sheet'!B2"));
        QVERIFY(s.links[1].target.isEmpty());
        QCOMPARE(s.links[2].target, QStringLiteral("mailto:a@example.org"));
        QCOMPARE(s.links[3].target, QStringLiteral("other.ods"));   // (the file says "../other.ods": beside the file, as the format counts)
        QCOMPARE(int(linkKind(s.links[4])), int(LinkKind::Unsafe));   // (kept as written, and never followed)
        QVERIFY2(joined(toldOf(wb)).isEmpty(), qPrintable(joined(toldOf(wb))));
        // a second, different link in one cell is left out, and said
        const QString two = cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p><text:a xlink:href=\"https://a.example/\">one</text:a> <text:a xlink:href=\"https://b.example/\">two</text:a></text:p>"));
        Workbook second;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(1) + row(two)))), QStringLiteral("two.ods"), &second, &why), qPrintable(why));
        QCOMPARE(sheetOf(second).links.size(), qsizetype(1));
        QCOMPARE(sheetOf(second).links[0].target, QStringLiteral("https://a.example/"));
        QVERIFY2(joined(toldOf(second)).contains(QLatin1String("second link")), qPrintable(joined(toldOf(second))));
    }

    // Links past the most a sheet keeps are left out, and said (hostile counts).
    void linksPastTheLimitAreLeftOutAndTold()
    {
        const QString one = QStringLiteral("<text:p><text:a xlink:href=\"https://example.org/\">x</text:a></text:p>");
        auto run = [&](int count) { return cell(QStringLiteral("office:value-type=\"string\" table:number-columns-repeated=\"%1\"").arg(count), one); };
        const int most = int(kMaxLinks);
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(1) + row(run(16000)) + row(run(most - 16000 + 5))))), QStringLiteral("many.ods"), &wb, &why), qPrintable(why));
        QCOMPARE(sheetOf(wb).links.size(), qsizetype(most));
        QVERIFY2(joined(toldOf(wb)).contains(QLatin1String("links past the most")), qPrintable(joined(toldOf(wb))));
        // exactly the most: nothing is said
        Workbook exact;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(1) + row(run(16000)) + row(run(most - 16000))))), QStringLiteral("exact.ods"), &exact, &why), qPrintable(why));
        QCOMPARE(sheetOf(exact).links.size(), qsizetype(most));
        QVERIFY2(!joined(toldOf(exact)).contains(QLatin1String("links")), qPrintable(joined(toldOf(exact))));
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

    // The page setup, the print ranges, and the rows and columns printed again are read: the paper and how it is turned, the margins, the scale, the centering, the lines printed, the
    // first page's number, and the group of header rows and header columns of the sheet.
    void thePageSetupAndThePrintTitlesAreRead()
    {
        const QString layout = QStringLiteral("fo:page-width=\"29.7cm\" fo:page-height=\"21cm\" style:print-orientation=\"landscape\" fo:margin-top=\"1cm\" fo:margin-bottom=\"1.5cm\" fo:margin-left=\"2cm\" fo:margin-right=\"2.5cm\" "
                                             "style:scale-to=\"80%\" style:table-centering=\"horizontal\" style:print=\"headers grid annotations\" style:print-page-order=\"ltr\" style:first-page-number=\"3\"");
        const QString inner = QStringLiteral("<style:header-style><style:header-footer-properties fo:min-height=\"0.5cm\" fo:margin-bottom=\"0cm\"/></style:header-style><style:footer-style/>");
        const QString master = QStringLiteral("<style:header><style:region-left><text:p>L</text:p></style:region-left></style:header>");
        const QString body = QStringLiteral("<table:table-header-columns><table:table-column/></table:table-header-columns><table:table-column/>") + QString();
        const QString rows = QStringLiteral("<table:table-header-rows>") + row(stringCell(QStringLiteral("Name")) + stringCell(QStringLiteral("Qty"))) + row(stringCell(QStringLiteral("t")) + stringCell(QStringLiteral("u")))
                             + QStringLiteral("</table:table-header-rows>") + row(floatCell(1) + floatCell(2));
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), body + rows, QStringLiteral("table:style-name=\"ta1\" table:print-ranges=\"S.A1:S.B3 S.D1:S.E2\"")), QString::fromLatin1(kTableStyle)), pageStyles(layout, inner, master)),
                              QStringLiteral("p.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        const PageSetup &p = s.page;
        QCOMPARE(p.paperSize, 9);
        QVERIFY(p.orientation == PageOrientation::Landscape);
        QCOMPARE(p.scale, 80);
        QVERIFY(p.centerHorizontally && !p.centerVertically && p.headings && p.gridLines);
        QVERIFY(p.comments != PrintComments::None && p.pageOrder == PageOrder::OverThenDown);
        QVERIFY(p.useFirstPageNumber && p.firstPageNumber == 3);
        QVERIFY(std::abs(p.margins.left - 2 / 2.54) < 1e-3 && std::abs(p.margins.right - 2.5 / 2.54) < 1e-3);
        QVERIFY(std::abs(p.margins.header - 1 / 2.54) < 1e-3);          // (the header's margin is where it begins)
        QVERIFY(std::abs(p.margins.top - 1.5 / 2.54) < 1e-3);           // (the cells begin below the header)
        QVERIFY(std::abs(p.margins.bottom - 1.5 / 2.54) < 1e-3);        // (no footer: the margin is the cells')
        QCOMPARE(p.printArea.size(), qsizetype(2));
        QCOMPARE(rangeName(p.printArea[1]), QStringLiteral("D1:E2"));
        QVERIFY(p.titles.hasRows && p.titles.row1 == 0 && p.titles.row2 == 1);
        QVERIFY(p.titles.hasCols && p.titles.col1 == 0 && p.titles.col2 == 0);
        QVERIFY2(joined(toldOf(wb)).isEmpty(), qPrintable(joined(toldOf(wb))));
    }

    // Headers and footers: the three regions, the lines, the fields (page, pages, date, time, file, sheet), the even-page and first-page forms, and one that is hidden.
    void headersAndFootersAreReadWithTheirFields()
    {
        const QString master = QStringLiteral("<style:header><style:region-left><text:p>Left</text:p><text:p>Two &amp; lines</text:p></style:region-left><style:region-center><text:p><text:sheet-name>x</text:sheet-name></text:p></style:region-center>"
                                              "<style:region-right><text:p>Page <text:page-number>1</text:page-number> of <text:page-count>9</text:page-count></text:p></style:region-right></style:header>"
                                              "<style:footer><text:p><text:date style:data-style-name=\"N\">1</text:date> <text:time>2</text:time> <text:file-name text:display=\"name-and-extension\">f</text:file-name></text:p></style:footer>"
                                              "<style:header-left style:display=\"false\"/><style:footer-first><text:p>First foot</text:p></style:footer-first>");
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(bookWith(QString(), QString(), pageStyles(QStringLiteral("fo:page-width=\"21.59cm\" fo:page-height=\"27.94cm\""), QString(), master)), QStringLiteral("h.ods"), &wb, &why), qPrintable(why));
        const HeaderFooter &h = sheetOf(wb).page.headerFooter;
        QCOMPARE(h.oddHeader, QStringLiteral("&LLeft\nTwo && lines&C&A&RPage &P of &N"));
        QCOMPARE(h.oddFooter, QStringLiteral("&C&D &T &F"));
        QCOMPARE(h.firstFooter, QStringLiteral("&CFirst foot"));
        QVERIFY(h.differentFirst && !h.differentOddEven);
        QCOMPARE(sheetOf(wb).page.paperSize, 1);
    }

    // Everything read is written and read again the same, and a copy of the copy is the same bytes: the links, the print ranges and titles, the page setup and its headers and footers, and the
    // filter (with its hidden rows) and its sort.
    void whatIsReadIsWrittenAndReadAgain()
    {
        const QString layout = QStringLiteral("fo:page-width=\"29.7cm\" fo:page-height=\"21cm\" style:print-orientation=\"landscape\" fo:margin-top=\"1cm\" fo:margin-bottom=\"1.5cm\" fo:margin-left=\"2cm\" fo:margin-right=\"2.5cm\" "
                                             "style:scale-to=\"80%\" style:table-centering=\"both\" style:print=\"headers grid\"");
        const QString inner = QStringLiteral("<style:header-style><style:header-footer-properties fo:min-height=\"0.5cm\" fo:margin-bottom=\"0cm\"/></style:header-style><style:footer-style><style:header-footer-properties fo:min-height=\"0.5cm\" fo:margin-top=\"0cm\"/></style:footer-style>");
        const QString master = QStringLiteral("<style:header><style:region-left><text:p>Head</text:p></style:region-left><style:region-right><text:p>Page <text:page-number>1</text:page-number></text:p></style:region-right></style:header>"
                                              "<style:footer><style:region-center><text:p><text:sheet-name>s</text:sheet-name></text:p></style:region-center></style:footer>");
        const QString link = cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p><text:a xlink:href=\"https://example.org/\" office:title=\"Tip\">Go</text:a></text:p>"));
        const QString filter = dbRange(QStringLiteral("S.A1:S.B4"), QStringLiteral("table:display-filter-buttons=\"true\""),
                                       QStringLiteral("<table:filter><table:filter-and><table:filter-condition table:field-number=\"1\" table:value=\"2\" table:operator=\"&gt;=\" table:data-type=\"number\"/></table:filter-and></table:filter>"
                                                      "<table:sort table:bind-styles-to-content=\"false\"><table:sort-by table:field-number=\"0\" table:data-type=\"automatic\" table:order=\"descending\"/></table:sort>"));
        const QString rows = QStringLiteral("<table:table-header-rows>") + row(stringCell(QStringLiteral("Name")) + stringCell(QStringLiteral("Qty"))) + QStringLiteral("</table:table-header-rows>")
                             + row(link + floatCell(1), QStringLiteral("table:visibility=\"filter\"")) + row(stringCell(QStringLiteral("b")) + floatCell(2)) + row(stringCell(QStringLiteral("c")) + floatCell(3));
        const QByteArray first = buildOds(contentXml(table(QStringLiteral("S"), QStringLiteral("<table:table-header-columns><table:table-column/></table:table-header-columns><table:table-column/>") + rows,
                                                           QStringLiteral("table:style-name=\"ta1\" table:print-ranges=\"S.A1:S.B4\"")) + filter, QString::fromLatin1(kTableStyle)), pageStyles(layout, inner, master));
        Workbook a;
        QString why;
        QVERIFY2(openNamed(first, QStringLiteral("a.ods"), &a, &why), qPrintable(why));
        const Sheet sa = sheetOf(a);
        QCOMPARE(sa.links.size(), qsizetype(1));
        QVERIFY(sa.autoFilter.active());
        QVERIFY(sa.rowSpecs.size() == 1 && sa.rowSpecs[0].filtered && sa.rowSpecs[0].row == 1);   // (the row the file marks as filtered)
        CopyReport report;
        const QByteArray out = odsOf(a, &report, &why);
        QVERIFY2(!out.isEmpty(), qPrintable(why));
        const QString content = QString::fromUtf8(contentOf(out));
        QVERIFY(content.contains(QLatin1String("<table:database-range ")) && content.contains(QLatin1String("table:display-filter-buttons=\"true\"")));
        QVERIFY(content.contains(QLatin1String("<table:table-header-rows>")) && content.contains(QLatin1String("<table:table-header-columns>")));
        QVERIFY(content.contains(QLatin1String("table:print-ranges=")) && content.contains(QLatin1String("xlink:href=\"https://example.org/\"")) && content.contains(QLatin1String("table:visibility=\"filter\"")));
        QVERIFY2(report.notKept.isEmpty(), qPrintable(report.notKept.join(QLatin1Char('|'))));
        Workbook b;
        QVERIFY2(openNamed(out, QStringLiteral("b.ods"), &b, &why), qPrintable(why));
        const Sheet sb = sheetOf(b);
        QVERIFY(sa.links == sb.links);
        QVERIFY(sa.autoFilter == sb.autoFilter);
        QVERIFY2(sa.page == sb.page, "the page setup is not the same after a copy");
        QVERIFY(sb.page.titles.hasRows && sb.page.titles.hasCols && sb.page.hasPrintArea());
        QVERIFY(sb.rowSpecs.size() == 1 && sb.rowSpecs[0].filtered);
        QVERIFY2(joined(toldOf(b)).isEmpty(), qPrintable(joined(toldOf(b))));
        // a copy of the copy is the same (the first copy rounds the sizes of columns and rows to the thousandth of a point, as any copy of a file from elsewhere does; after that nothing moves)
        const QByteArray again = odsOf(b, &report, &why);
        QVERIFY2(!again.isEmpty(), qPrintable(why));
        Workbook c;
        QVERIFY2(openNamed(again, QStringLiteral("c.ods"), &c, &why), qPrintable(why));
        const QByteArray third = odsOf(c, &report, &why);
        QCOMPARE(contentOf(third), contentOf(again));
        QCOMPARE(contentOf(third, QStringLiteral("styles.xml")), contentOf(again, QStringLiteral("styles.xml")));
    }

    // Each thing the model cannot hold is told, on its own, and a file without any of them says nothing.
    void whatThePrintAndFilterReadCannotHoldIsTold()
    {
        struct Case {
            const char *what, *saying;
            QByteArray file;
        };
        const QString buttons = QStringLiteral("table:display-filter-buttons=\"true\"");
        auto cond = [](const QString &op, const QString &value) {
            return QStringLiteral("<table:filter><table:filter-and><table:filter-condition table:field-number=\"0\" table:value=\"%2\" table:operator=\"%1\"/></table:filter-and></table:filter>").arg(op, value);
        };
        const QString two = QStringLiteral("<table:database-ranges><table:database-range table:name=\"a\" table:target-range-address=\"S.A1:S.B4\" ") + buttons
                            + QStringLiteral("/><table:database-range table:name=\"b\" table:target-range-address=\"S.A2:S.B4\" ") + buttons + QStringLiteral("/></table:database-ranges>");
        const Case cases[] = {
            {"a second filtered range", "sorts and filters", bookWith(QString(), two)},
            {"a sort of a range with no buttons", "sorts and filters",
             bookWith(QString(), dbRange(QStringLiteral("S.A1:S.B4"), QString(), QStringLiteral("<table:sort><table:sort-by table:field-number=\"1\" table:order=\"ascending\"/></table:sort>")))},
            {"a pattern condition", "sorts and filters", bookWith(QString(), dbRange(QStringLiteral("S.A1:S.B4"), buttons, cond(QStringLiteral("match"), QStringLiteral("a.*"))))},
            {"a condition on a column the range does not have", "sorts and filters", bookWith(QString(), dbRange(QStringLiteral("S.A1:S.B4"), buttons, cond(QStringLiteral("="), QStringLiteral("a")).replace(QLatin1String("field-number=\"0\""), QLatin1String("field-number=\"9\""))))},
            {"a header with a styled run", "page headers and footers",
             bookWith(QString(), QString(), pageStyles(QStringLiteral("fo:page-width=\"21cm\" fo:page-height=\"29.7cm\""), QString(), QStringLiteral("<style:header><text:p><text:span text:style-name=\"T1\">Bold</text:span></text:p></style:header>")))},
            {"print ranges of whole rows", "print ranges", buildOds(contentXml(table(QStringLiteral("S"), columns(2) + dataRows(), QStringLiteral("table:print-ranges=\"S.1:S.2\""))))},
        };
        for (const Case &c : cases) {
            Workbook wb;
            QString why;
            QVERIFY2(openNamed(c.file, QStringLiteral("t.ods"), &wb, &why), c.what);
            const QString told = joined(toldOf(wb));
            QVERIFY2(told.contains(QLatin1String(c.saying)), c.what);
        }
        // a filter with a button and a plain print range of its own is not told
        Workbook clean;
        QString why;
        QVERIFY2(openNamed(bookWith(QStringLiteral("<table:table-row><table:table-cell/></table:table-row>"), dbRange(QStringLiteral("S.A1:S.B4"), buttons, cond(QStringLiteral("contains"), QStringLiteral("a")))), QStringLiteral("c.ods"), &clean, &why), qPrintable(why));
        QVERIFY2(joined(toldOf(clean)).isEmpty(), qPrintable(joined(toldOf(clean))));
        const Sheet s = sheetOf(clean);
        QCOMPARE(s.autoFilter.columns.size(), qsizetype(1));
        QCOMPARE(s.autoFilter.columns[0].conditions.size(), qsizetype(1));
        QCOMPARE(s.autoFilter.columns[0].conditions[0].value, QStringLiteral("*a*"));
    }

    // A relative address in an .ods is relative to the file itself, so "../data/report.pdf" is "data/report.pdf" beside it, which is how the model (and an .xlsx) holds it; a copy writes the
    // "../" back, so that the other program finds the file. Addresses with a scheme, a drive, or a leading slash are left as they are.
    void aRelativeFileLinkIsReadAndWrittenFromTheFilesOwnFolder()
    {
        auto linked = [](const QString &href) {
            return cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p><text:a xlink:href=\"%1\">x</text:a></text:p>").arg(href.toHtmlEscaped()));
        };
        const QStringList hrefs = {QStringLiteral("../data/report.pdf"), QStringLiteral("../../up/one.pdf"), QStringLiteral("data/bare.pdf"), QStringLiteral("https://example.org/../y"),
                                   QStringLiteral("/abs/p.pdf"), QStringLiteral("file:///tmp/f.pdf"), QStringLiteral("C:\\docs\\w.pdf")};
        QString cells;
        for (const QString &h : hrefs) cells += linked(h);
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(7) + row(cells)))), QStringLiteral("a.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        const QStringList want = {QStringLiteral("data/report.pdf"), QStringLiteral("../up/one.pdf"), QStringLiteral("data/bare.pdf"), hrefs[3], hrefs[4], hrefs[5], hrefs[6]};
        QCOMPARE(s.links.size(), qsizetype(want.size()));
        for (int i = 0; i < want.size(); ++i) QCOMPARE(s.links[i].target, want[i]);
        CopyReport report;
        const QByteArray out = odsOf(wb, &report, &why);
        QVERIFY2(!out.isEmpty(), qPrintable(why));
        const QString content = QString::fromUtf8(contentOf(out));
        for (const QString &h : {QStringLiteral("../data/report.pdf"), QStringLiteral("../../up/one.pdf"), QStringLiteral("../data/bare.pdf"), QStringLiteral("https://example.org/../y"), QStringLiteral("/abs/p.pdf"),
                                 QStringLiteral("file:///tmp/f.pdf"), QStringLiteral("C:\\docs\\w.pdf")})
            QVERIFY2(content.contains(QLatin1String("xlink:href=\"") + h + QLatin1String("\"")), qPrintable(h));
        QVERIFY(!content.contains(QLatin1String("xlink:href=\"../../data/")) && !content.contains(QLatin1String("xlink:href=\"data/")));
        Workbook again;
        QVERIFY2(openNamed(out, QStringLiteral("b.ods"), &again, &why), qPrintable(why));
        const Sheet t = sheetOf(again);
        QCOMPARE(t.links.size(), qsizetype(want.size()));
        for (int i = 0; i < want.size(); ++i) QCOMPARE(t.links[i].target, want[i]);
    }

    // A sheet marked not to print, and a page count to fit a sheet to in all, have no place in the model: they are told when the file is opened and in the list of what a copy does not keep.
    // One page in all is one wide and one tall, which the model holds, and is not told.
    void aSheetNotToPrintAndAPageCountInAllAreToldAndNotSilentlyChanged()
    {
        const QString layoutOf = QStringLiteral("fo:page-width=\"21cm\" fo:page-height=\"29.7cm\" style:scale-to-pages=\"%1\"");
        auto book = [&](const QString &pages, const QString &tableAttrs) {
            return buildOds(contentXml(table(QStringLiteral("S"), columns(2) + dataRows(), QStringLiteral("table:style-name=\"ta1\" ") + tableAttrs), QString::fromLatin1(kTableStyle)),
                            pageStyles(layoutOf.arg(pages), QString(), QString()));
        };
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(book(QStringLiteral("3"), QStringLiteral("table:print=\"false\"")), QStringLiteral("p.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QVERIFY(s.page.fitToPage && s.page.fitToWidth == 1 && s.page.fitToHeight == 0);
        const QString told = joined(toldOf(wb));
        QVERIFY2(told.contains(QLatin1String("sheets marked not to print")) && told.contains(QLatin1String("page counts to fit a sheet to in all")), qPrintable(told));
        QVERIFY2(joined(s.notKept).contains(QLatin1String("marked not to print")) && joined(s.notKept).contains(QLatin1String("page count to fit")), qPrintable(joined(s.notKept)));
        // the list of what a copy leaves out has both before the copy is written
        CopyReport report;
        QVERIFY2(!odsOf(wb, &report, &why).isEmpty(), qPrintable(why));
        QVERIFY2(joined(report.notKept).contains(QLatin1String("marked not to print")) && joined(report.notKept).contains(QLatin1String("page count to fit")), qPrintable(joined(report.notKept)));
        // one page in all: held, and nothing is said; a sheet that prints says nothing either
        Workbook one;
        QVERIFY2(openNamed(book(QStringLiteral("1"), QStringLiteral("table:print=\"true\"")), QStringLiteral("q.ods"), &one, &why), qPrintable(why));
        const Sheet t = sheetOf(one);
        QVERIFY(t.page.fitToPage && t.page.fitToWidth == 1 && t.page.fitToHeight == 1);
        QVERIFY2(joined(toldOf(one)).isEmpty() && t.notKept.isEmpty(), qPrintable(joined(toldOf(one))));
    }

    // Manual page breaks (fo:break-before="page" on a column or a row) are read into the model's lists, written again, and read again the same; past the most a sheet keeps they are left out and told.
    void manualPageBreaksAreReadWrittenAndReadAgain()
    {
        const QString styles = QString::fromLatin1(kTableStyle) + QStringLiteral("<style:style style:name=\"cb\" style:family=\"table-column\"><style:table-column-properties fo:break-before=\"page\"/></style:style>"
                                                                                  "<style:style style:name=\"rb\" style:family=\"table-row\"><style:table-row-properties fo:break-before=\"page\"/></style:style>"
                                                                                  "<style:style style:name=\"ra\" style:family=\"table-row\"><style:table-row-properties fo:break-before=\"auto\"/></style:style>");
        const QString inner = QStringLiteral("<table:table-column/><table:table-column table:style-name=\"cb\"/><table:table-column/><table:table-column table:style-name=\"cb\"/>")
                              + row(floatCell(1)) + row(floatCell(2), QStringLiteral("table:style-name=\"ra\"")) + row(floatCell(3), QStringLiteral("table:style-name=\"rb\"")) + row(floatCell(4)) + row(floatCell(5), QStringLiteral("table:style-name=\"rb\""));
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), inner, QStringLiteral("table:style-name=\"ta1\"")), styles)), QStringLiteral("b.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.page.colBreaks.size(), qsizetype(2));
        QCOMPARE(s.page.colBreaks[0].before, quint32(1));
        QCOMPARE(s.page.colBreaks[1].before, quint32(3));
        QCOMPARE(s.page.rowBreaks.size(), qsizetype(2));
        QCOMPARE(s.page.rowBreaks[0].before, quint32(2));
        QCOMPARE(s.page.rowBreaks[1].before, quint32(4));
        QVERIFY2(joined(toldOf(wb)).isEmpty(), qPrintable(joined(toldOf(wb))));
        CopyReport report;
        const QByteArray out = odsOf(wb, &report, &why);
        QVERIFY2(!out.isEmpty(), qPrintable(why));
        QVERIFY2(report.notKept.isEmpty(), qPrintable(joined(report.notKept)));
        Workbook again;
        QVERIFY2(openNamed(out, QStringLiteral("c.ods"), &again, &why), qPrintable(why));
        const Sheet t = sheetOf(again);
        QCOMPARE(t.page.colBreaks.size(), s.page.colBreaks.size());
        QCOMPARE(t.page.rowBreaks.size(), s.page.rowBreaks.size());
        for (int i = 0; i < s.page.colBreaks.size(); ++i) QCOMPARE(t.page.colBreaks[i].before, s.page.colBreaks[i].before);
        for (int i = 0; i < s.page.rowBreaks.size(); ++i) QCOMPARE(t.page.rowBreaks[i].before, s.page.rowBreaks[i].before);
        QVERIFY2(joined(toldOf(again)).isEmpty(), qPrintable(joined(toldOf(again))));
        // past the most
        QString many;
        for (int i = 0; i < kMaxPageBreaks + 5; ++i) many += row(floatCell(i), QStringLiteral("table:style-name=\"rb\""));
        Workbook over;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), many, QStringLiteral("table:style-name=\"ta1\"")), styles)), QStringLiteral("d.ods"), &over, &why), qPrintable(why));
        QCOMPARE(sheetOf(over).page.rowBreaks.size(), qsizetype(kMaxPageBreaks));
        QVERIFY2(joined(toldOf(over)).contains(QLatin1String("page breaks past the most")), qPrintable(joined(toldOf(over))));
    }

    // A row the file says a filter hid is the filter's; a row hidden by hand inside the filter's range stays one hidden by hand (Clear Filter does not show it), and is written as it was.
    void aRowHiddenByHandInsideAFilterStaysHiddenByHand()
    {
        const QString filter = dbRange(QStringLiteral("S.A1:S.B4"), QStringLiteral("table:display-filter-buttons=\"true\""),
                                       QStringLiteral("<table:filter><table:filter-and><table:filter-condition table:field-number=\"1\" table:value=\"2\" table:operator=\"&gt;=\" table:data-type=\"number\"/></table:filter-and></table:filter>"));
        const QString rows = row(stringCell(QStringLiteral("Name")) + stringCell(QStringLiteral("Qty"))) + row(stringCell(QStringLiteral("a")) + floatCell(1), QStringLiteral("table:visibility=\"filter\""))
                             + row(stringCell(QStringLiteral("b")) + floatCell(2), QStringLiteral("table:visibility=\"collapse\"")) + row(stringCell(QStringLiteral("c")) + floatCell(3));
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(2) + rows, QStringLiteral("table:style-name=\"ta1\"")) + filter, QString::fromLatin1(kTableStyle))), QStringLiteral("f.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QVERIFY(s.autoFilter.active());
        QCOMPARE(s.rowSpecs.size(), qsizetype(2));
        QVERIFY(s.rowSpecs[0].row == 1 && s.rowSpecs[0].hidden && s.rowSpecs[0].filtered && !s.rowSpecs[0].hand);
        QVERIFY(s.rowSpecs[1].row == 2 && s.rowSpecs[1].hidden && !s.rowSpecs[1].filtered && s.rowSpecs[1].hand);
        CopyReport report;
        const QString content = QString::fromUtf8(contentOf(odsOf(wb, &report, &why)));
        QVERIFY2(content.contains(QLatin1String("table:visibility=\"filter\"")) && content.contains(QLatin1String("table:visibility=\"collapse\"")), qPrintable(why));
    }

    // A sheet whose name has an apostrophe, a space, or a dot: a link to a place on it, its print range, and its filter come back to the same sheet after a copy, and the name is quoted as the other
    // programs read it.
    void aSheetNameWithAnApostropheIsQuotedInLinksPrintRangesAndFilters()
    {
        const QString name = QStringLiteral("Bob's data.v2");
        const QString link = cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p><text:a xlink:href=\"#$'Bob''s data.v2'.B2:.C3\">x</text:a></text:p>"));
        const QString filter = dbRange(QStringLiteral("$'Bob''s data.v2'.A1:.B4"), QStringLiteral("table:display-filter-buttons=\"true\""), QString());
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(name, columns(2) + row(link + floatCell(1)) + row(floatCell(2) + floatCell(3)) + row(floatCell(4) + floatCell(5)) + row(floatCell(6) + floatCell(7)),
                                                     QStringLiteral("table:style-name=\"ta1\" table:print-ranges=\"$'Bob''s data.v2'.A1:.B2\"")) + filter, QString::fromLatin1(kTableStyle))),
                           QStringLiteral("n.ods"), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.links.size(), qsizetype(1));
        QCOMPARE(s.links[0].location, QStringLiteral("'Bob''s data.v2'!B2:C3"));
        QVERIFY(s.page.hasPrintArea() && s.autoFilter.valid());
        CopyReport report;
        const QByteArray out = odsOf(wb, &report, &why);
        QVERIFY2(!out.isEmpty(), qPrintable(why));
        const QString content = QString::fromUtf8(contentOf(out));
        QVERIFY2(content.contains(QLatin1String("xlink:href=\"#$'Bob''s data.v2'.B2:.C3\"")), qPrintable(content.mid(content.indexOf(QLatin1String("xlink:href")), 120)));
        QVERIFY2(content.contains(QLatin1String("table:print-ranges=\"'Bob''s data.v2'.A1:'Bob''s data.v2'.B2\"")), qPrintable(content.mid(content.indexOf(QLatin1String("print-ranges")), 120)));
        Workbook again;
        QVERIFY2(openNamed(out, QStringLiteral("o.ods"), &again, &why), qPrintable(why));
        const Sheet t = sheetOf(again);
        QVERIFY(t.links == s.links && t.page.printArea == s.page.printArea && t.autoFilter == s.autoFilter);
        QVERIFY2(joined(toldOf(again)).isEmpty(), qPrintable(joined(toldOf(again))));
    }

    // A link around nothing, or around only a part of a cell's text, is told: the first is left out, and the second links the whole cell.
    void aLinkWithNoTextOrAroundPartOfTheTextIsTold()
    {
        auto opened = [&](const QString &inside, Workbook *wb) {
            QString why;
            const bool ok = openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(1) + row(cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p>") + inside + QStringLiteral("</text:p>")))))), QStringLiteral("l.ods"), wb, &why);
            if (!ok) qWarning("%s", qPrintable(why));
            return ok;
        };
        Workbook partial, empty, whole;
        QVERIFY(opened(QStringLiteral("see <text:a xlink:href=\"https://example.org/\">this</text:a> page"), &partial));
        QCOMPARE(sheetOf(partial).links.size(), qsizetype(1));
        QVERIFY2(joined(toldOf(partial)).contains(QLatin1String("only a part of a cell's text")), qPrintable(joined(toldOf(partial))));
        QVERIFY(opened(QStringLiteral("text<text:a xlink:href=\"https://example.org/\"></text:a>"), &empty));
        QVERIFY2(joined(toldOf(empty)).contains(QLatin1String("only a part of a cell's text")), qPrintable(joined(toldOf(empty))));
        Workbook bare;
        QVERIFY(opened(QStringLiteral("<text:a xlink:href=\"https://example.org/\"></text:a>"), &bare));
        QVERIFY(sheetOf(bare).links.isEmpty());
        QVERIFY2(joined(toldOf(bare)).contains(QLatin1String("only a part of a cell's text")), qPrintable(joined(toldOf(bare))));
        QVERIFY(opened(QStringLiteral("<text:a xlink:href=\"https://example.org/\">all of it</text:a>"), &whole));
        QCOMPARE(sheetOf(whole).links.size(), qsizetype(1));
        QVERIFY2(joined(toldOf(whole)).isEmpty(), qPrintable(joined(toldOf(whole))));
    }

    // More print ranges than a sheet keeps: the most are kept and the rest said.
    void printRangesPastTheLimitAreLeftOutAndTold()
    {
        QString ranges;
        for (int i = 0; i < kMaxPrintAreas + 5; ++i) ranges += (i ? QStringLiteral(" ") : QString()) + QStringLiteral("S.A%1:S.B%1").arg(i + 1);
        Workbook wb;
        QString why;
        QVERIFY2(openNamed(buildOds(contentXml(table(QStringLiteral("S"), columns(2) + dataRows(), QStringLiteral("table:print-ranges=\"%1\"").arg(ranges)))), QStringLiteral("r.ods"), &wb, &why), qPrintable(why));
        QCOMPARE(sheetOf(wb).page.printArea.size(), qsizetype(kMaxPrintAreas));
        QVERIFY2(joined(toldOf(wb)).contains(QLatin1String("print ranges")), qPrintable(joined(toldOf(wb))));
    }
};

JP_TEST_CLASS(SheetOdsGapTests)
#include "tst_sheet_odsgaps.moc"
