// Tests of the reader of OpenDocument spreadsheets (.ods and the flat .fods): the sheets, every kind of value, text with its spaces and line breaks and spans, formulas and their
// stored results, data styles as number formats, cell styles, repeated rows and cells, merged cells, sizes, the view, names, what is not read, and what is refused. Every document is
// built in memory by odshelpers.
#include "odshelpers.h"

#include "calc/numfmt.h"
#include "io/zip.h"
#include "io/zipindex.h"
#include "office/packageprops.h"
#include "sheet/ods.h"
#include "sheet/externalbooks.h"
#include "sheet/foreignbook.h"
#include "sheet/formcontrol.h"
#include "sheet/odsformat.h"
#include "sheet/odsforms.h"
#include "sheet/odsformula.h"
#include "sheet/oldsave.h"
#include "odt/odtcommon.h"
#include "sheet/xlsxbase.h"
#include "sheet/xmlscan.h"
#include "sheet/xlsxsave.h"

#include <QRegularExpression>
#include <QXmlStreamReader>

class SheetOdsTests : public QObject {
    Q_OBJECT

    static Workbook open(const QByteArray &ods, bool *ok = nullptr, QString *why = nullptr)
    {
        Workbook wb;
        QString message;
        const bool good = openBytes(ods, QStringLiteral("book.ods"), &wb, &message);
        if (ok) *ok = good;
        if (why) *why = message;
        else if (!good && !ok) qWarning("%s", qPrintable(message));
        return wb;
    }
    static Sheet readSheet(const Workbook &wb, int index = 0)
    {
        Sheet s;
        wb.readSheet(index, &s);
        return s;
    }
    // A sheet "S" with the forms and shapes given: `forms` are the elements inside one form, `shapes` the elements of table:shapes.
    static QByteArray controlBook(const QString &forms, const QString &shapes)
    {
        const QString inside = QStringLiteral("<office:forms><form:form form:name=\"f\">") + forms + QStringLiteral("</form:form></office:forms>");
        return simple(table(QStringLiteral("S"), inside + columns(3) + row(floatCell(1)) + QStringLiteral("<table:shapes>") + shapes + QStringLiteral("</table:shapes>")));
    }
    static QString controlShape(const QString &id, const QString &where = QStringLiteral("svg:x=\"1cm\" svg:y=\"0.5cm\" svg:width=\"2cm\" svg:height=\"0.6cm\""))
    {
        return QStringLiteral("<draw:control draw:control=\"") + id + QStringLiteral("\" ") + where + QStringLiteral("/>");
    }
    static QByteArray saveToXlsx(const Workbook &wb)
    {
        QByteArray xlsx;
        QString why;
        if (!saveXlsx(wb, SaveChanges(), &xlsx, &why)) qWarning("%s", qPrintable(why));
        return xlsx;
    }
    static QVector<FormControl> controlsOfXlsx(const QByteArray &xlsx)
    {
        jp::office::Package package;
        Workbook back;
        QString why;
        if (!package.readLazy(xlsx, &why) || !back.open(package, &why)) return {};
        return readFormControls(package, back.info().sheets.at(0).part);
    }
    static QByteArray simple(const QString &tables, const QString &styles = QString(), const QString &before = QString()) { return buildOds(contentXml(tables, styles, before)); }

private Q_SLOTS:
    // The sheets: names, hidden ones (a table style that does not display them), protection, the color of a tab, the sheet that was open, the kind of the workbook.
    void theSheetsOfADocumentAreListed()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"ta_hidden\" style:family=\"table\"><style:table-properties table:display=\"false\"/></style:style>"
                                              "<style:style style:name=\"ta_tab\" style:family=\"table\"><style:table-properties tableooo:tab-color=\"#ff8000\" style:writing-mode=\"rl-tb\"/></style:style>");
        const QString tables = table(QStringLiteral("First"), row(floatCell(1))) + table(QStringLiteral("Hidden & more"), row(floatCell(2)), QStringLiteral("table:style-name=\"ta_hidden\""))
                               + table(QStringLiteral("Tab"), row(floatCell(3)), QStringLiteral("table:style-name=\"ta_tab\" table:protected=\"true\""));
        const QByteArray settings = settingsXml({}, QStringLiteral("Tab"));
        Workbook wb = open(buildOds(contentXml(tables, styles), QString(), settings));
        QVERIFY(wb.isConverted());
        QVERIFY(!wb.isBinary());
        QCOMPARE(wb.convertedKind(), QStringLiteral(".ods"));
        QCOMPARE(wb.info().sheets.size(), 3);
        QCOMPARE(wb.info().sheets[0].name, QStringLiteral("First"));
        QCOMPARE(wb.info().sheets[1].name, QStringLiteral("Hidden & more"));
        QVERIFY(wb.info().sheets[0].state == SheetState::Visible);
        QVERIFY(wb.info().sheets[1].state == SheetState::Hidden);
        QCOMPARE(wb.info().activeTab, 2);
        const Sheet third = readSheet(wb, 2);
        QVERIFY(third.isProtected);
        QVERIFY(third.view.rightToLeft);
        QVERIFY(third.tabColor.kind == ColorSpec::Kind::Rgb);
        QCOMPARE(third.tabColor.rgb, 0xFF8000u);
        QVERIFY(third.view.tabSelected);
        QVERIFY(!readSheet(wb, 0).view.tabSelected);
        QCOMPARE(shown(wb, readSheet(wb, 1), QStringLiteral("A1")), QStringLiteral("n:2"));
        Sheet none;
        QVERIFY(!wb.readSheet(3, &none));
        QVERIFY(!wb.readSheet(-1, &none));
    }

    // Every value type: numbers, percentages, amounts of money, dates (in the 1900 system), times, true and false, texts (in the cell or in the attribute), an empty text, and errors.
    void cellsOfEveryValueTypeAreRead()
    {
        double serial = 0;
        QVERIFY(jp::calc::dateToSerial(2024, 3, 15, DateSystem::Date1900, &serial));
        double withTime = 0;
        QVERIFY(jp::calc::dateToSerial(2024, 3, 15, DateSystem::Date1900, &withTime));
        withTime += 0.5;
        const QString r = row(floatCell(1.5) + cell(QStringLiteral("office:value-type=\"percentage\" office:value=\"0.25\""), QStringLiteral("<text:p>25%</text:p>"))
                              + cell(QStringLiteral("office:value-type=\"currency\" office:currency=\"USD\" office:value=\"12.5\""), QStringLiteral("<text:p>$12.50</text:p>"))
                              + cell(QStringLiteral("office:value-type=\"date\" office:date-value=\"2024-03-15\""), QStringLiteral("<text:p>03/15/24</text:p>"))
                              + cell(QStringLiteral("office:value-type=\"date\" office:date-value=\"2024-03-15T12:00:00\""))
                              + cell(QStringLiteral("office:value-type=\"time\" office:time-value=\"PT10H30M00S\""))
                              + cell(QStringLiteral("office:value-type=\"time\" office:time-value=\"PT36H00M00S\""))
                              + cell(QStringLiteral("office:value-type=\"boolean\" office:boolean-value=\"true\""))
                              + cell(QStringLiteral("office:value-type=\"boolean\" office:boolean-value=\"false\"")));
        const QString r2 = row(stringCell(QStringLiteral("Hello")) + cell(QStringLiteral("office:value-type=\"string\" office:string-value=\"From the attribute\""), QStringLiteral("<text:p>shown</text:p>"))
                               + cell(QStringLiteral("office:value-type=\"string\""), QStringLiteral("<text:p></text:p>"))
                               + cell(QStringLiteral("office:value-type=\"string\" table:formula=\"of:=1/0\" calcext:value-type=\"error\""), QStringLiteral("<text:p>#DIV/0!</text:p>"))
                               + cell(QStringLiteral("office:value-type=\"string\" table:formula=\"of:=NA()\" calcext:value-type=\"error\""), QStringLiteral("<text:p>#N/A</text:p>"))
                               + cell(QString(), QStringLiteral("<text:p>no type</text:p>")));
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(9) + r + r2)));
        const Sheet s = readSheet(wb);
        QVERIFY(s.error.isEmpty());
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("n:1.5"));
        QCOMPARE(shown(wb, s, QStringLiteral("B1")), QStringLiteral("n:0.25"));
        QCOMPARE(shown(wb, s, QStringLiteral("C1")), QStringLiteral("n:12.5"));
        QCOMPARE(shown(wb, s, QStringLiteral("D1")), QStringLiteral("n:") + QString::number(serial, 'g', 17));
        QCOMPARE(shown(wb, s, QStringLiteral("E1")), QStringLiteral("n:") + QString::number(withTime, 'g', 17));
        QCOMPARE(shown(wb, s, QStringLiteral("F1")), QStringLiteral("n:0.4375"));
        QCOMPARE(shown(wb, s, QStringLiteral("G1")), QStringLiteral("n:1.5"));
        QCOMPARE(shown(wb, s, QStringLiteral("H1")), QStringLiteral("b:1"));
        QCOMPARE(shown(wb, s, QStringLiteral("I1")), QStringLiteral("b:0"));
        QCOMPARE(shown(wb, s, QStringLiteral("A2")), QStringLiteral("i:Hello"));
        QCOMPARE(shown(wb, s, QStringLiteral("B2")), QStringLiteral("i:From the attribute"));
        QCOMPARE(shown(wb, s, QStringLiteral("C2")), QStringLiteral("none"));   // (an empty text is no value)
        QCOMPARE(shown(wb, s, QStringLiteral("D2")), QStringLiteral("e:#DIV/0!"));
        QCOMPARE(shown(wb, s, QStringLiteral("E2")), QStringLiteral("e:#N/A"));
        QCOMPARE(shown(wb, s, QStringLiteral("F2")), QStringLiteral("i:no type"));
        QCOMPARE(formulaOf(s, QStringLiteral("D2")), QStringLiteral("1/0"));
    }

    // An error cell whose text is #UNKNOWN! is that error (it used to be read as #VALUE!), and one with a text that is no error stays #VALUE!.
    void anErrorCellNamedUnknownIsThatError()
    {
        const QString r = row(cell(QStringLiteral("office:value-type=\"string\" table:formula=\"of:=1/0\" calcext:value-type=\"error\""), QStringLiteral("<text:p>#UNKNOWN!</text:p>"))
                              + cell(QStringLiteral("office:value-type=\"string\" table:formula=\"of:=1/0\" calcext:value-type=\"error\""), QStringLiteral("<text:p>#NOT AN ERROR!</text:p>")));
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(2) + r)));
        const Sheet s = readSheet(wb);
        QVERIFY(s.error.isEmpty());
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("e:#UNKNOWN!"));
        QCOMPARE(shown(wb, s, QStringLiteral("B1")), QStringLiteral("e:#VALUE!"));
    }

    // A date in a document counted from 1904 is a day number of that system.
    void theDateSystemIsTheDocuments()
    {
        const QString before = QStringLiteral("<table:calculation-settings><table:null-date table:date-value=\"1904-01-01\"/></table:calculation-settings>");
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(1) + row(cell(QStringLiteral("office:value-type=\"date\" office:date-value=\"1904-01-11\"")))), QString(), before));
        QVERIFY(wb.info().dateSystem == DateSystem::Date1904);
        QCOMPARE(shown(wb, readSheet(wb), QStringLiteral("A1")), QStringLiteral("n:10"));
        Workbook plain = open(simple(table(QStringLiteral("S"), columns(3) + row(cell(QStringLiteral("office:value-type=\"date\" office:date-value=\"1900-03-01\""))
                                                                                  + cell(QStringLiteral("office:value-type=\"date\" office:date-value=\"1899-12-30\""))
                                                                                  + cell(QStringLiteral("office:value-type=\"date\" office:date-value=\"2024-03-15T06:00:00\""))))));
        QVERIFY(plain.info().dateSystem == DateSystem::Date1900);
        // (the numbers count the days from the document's null date, 1899-12-30: the first day of March 1900 is 61, and the null date itself is 0, not a text)
        QCOMPARE(shown(plain, readSheet(plain), QStringLiteral("A1")), QStringLiteral("n:61"));
        QCOMPARE(shown(plain, readSheet(plain), QStringLiteral("B1")), QStringLiteral("n:0"));
        QCOMPARE(shown(plain, readSheet(plain), QStringLiteral("C1")), QStringLiteral("n:45366.25"));
    }

    // Text: spaces, tabs, and line breaks are kept; paragraphs are lines; spans are text; a note or a drawing in the cell is not text.
    void textKeepsItsSpacesBreaksAndParagraphs()
    {
        const QString inside = QStringLiteral("<text:p>a<text:s text:c=\"3\"/>b<text:tab/>c<text:line-break/>d</text:p><text:p>second <text:span text:style-name=\"T1\">bold</text:span> end</text:p>"
                                              "<office:annotation><text:p>a comment</text:p></office:annotation><draw:frame><draw:text-box><text:p>in a frame</text:p></draw:text-box></draw:frame>");
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(1) + row(cell(QStringLiteral("office:value-type=\"string\""), inside)))));
        const Sheet s = readSheet(wb);
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("i:a   b\tc\nd\nsecond bold end"));
    }

    // A span in a style of its own is a run of formatting inside the text (the font it has differs from the cell's); a span in the cell's own look is not.
    void spansWithTheirOwnLookAreRuns()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"T1\" style:family=\"text\"><style:text-properties fo:font-weight=\"bold\" fo:color=\"#ff0000\"/></style:style>"
                                              "<style:style style:name=\"T2\" style:family=\"text\"/>");
        const QString inside = QStringLiteral("<text:p>plain <text:span text:style-name=\"T1\">bold</text:span> and <text:span text:style-name=\"T2\">same</text:span></text:p>");
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(1) + row(cell(QStringLiteral("office:value-type=\"string\""), inside))), styles));
        const Sheet s = readSheet(wb);
        const std::optional<Cell> c = at(s, QStringLiteral("A1"));
        QVERIFY(c);
        const auto runs = s.richTexts.constFind(c->textIndex());
        QVERIFY(runs != s.richTexts.cend());
        QVERIFY(runs->size() >= 2);
        // "plain " in the cell's font, "bold" in a bold red one
        QCOMPARE(runs.value()[0].start, 0u);
        QCOMPARE(runs.value()[0].font, RichRun::kCellFont);
        QCOMPARE(runs.value()[1].start, 6u);
        QVERIFY(runs.value()[1].font != RichRun::kCellFont);
        QVERIFY(s.richFonts[int(runs.value()[1].font)].bold);
        QCOMPARE(s.richFonts[int(runs.value()[1].font)].color.rgb, 0xFF0000u);
        // a text with spans that look like the cell has no runs
        Workbook same = open(simple(table(QStringLiteral("S"), columns(1) + row(cell(QStringLiteral("office:value-type=\"string\""),
                                                                                       QStringLiteral("<text:p>a <text:span text:style-name=\"T2\">b</text:span></text:p>")))), styles));
        QVERIFY(readSheet(same).richTexts.isEmpty());
    }

    // Formulas: the text is converted, the result the file stored is kept (a number, a text, an error), and a formula that cannot be converted leaves its value as a constant.
    void formulasKeepTheirResults()
    {
        const QString r1 = row(floatCell(1) + floatCell(2) + cell(QStringLiteral("table:formula=\"of:=SUM([.A1:.B1])\" office:value-type=\"float\" office:value=\"3\""), QStringLiteral("<text:p>3</text:p>"))
                               + cell(QStringLiteral("table:formula=\"of:=[.A1]&amp;&quot;x&quot;\" office:value-type=\"string\" office:string-value=\"1x\""), QStringLiteral("<text:p>1x</text:p>"))
                               + cell(QStringLiteral("table:formula=\"of:=[$Other.A1]\" office:value-type=\"float\" office:value=\"9\""))
                               + cell(QStringLiteral("table:formula=\"of:=[ 'file:///x.ods'#]\" office:value-type=\"float\" office:value=\"7\""))
                               + cell(QStringLiteral("table:formula=\"of:=COM.MICROSOFT.STDEV.S([.A1:.B1])\" office:value-type=\"float\" office:value=\"0.70710678118654757\"")));
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(7) + r1)));
        const Sheet s = readSheet(wb);
        QCOMPARE(shown(wb, s, QStringLiteral("C1")), QStringLiteral("n:3"));
        QCOMPARE(formulaOf(s, QStringLiteral("C1")), QStringLiteral("SUM(A1:B1)"));
        QCOMPARE(shown(wb, s, QStringLiteral("D1")), QStringLiteral("t:1x"));
        QCOMPARE(formulaOf(s, QStringLiteral("D1")), QStringLiteral("A1&\"x\""));
        QCOMPARE(formulaOf(s, QStringLiteral("E1")), QStringLiteral("Other!A1"));
        QCOMPARE(shown(wb, s, QStringLiteral("F1")), QStringLiteral("n:7"));
        QVERIFY(!at(s, QStringLiteral("F1"))->hasFormula());   // (another file's cells: a constant)
        QCOMPARE(formulaOf(s, QStringLiteral("G1")), QStringLiteral("_xlfn.STDEV.S(A1:B1)"));
        QCOMPARE(s.formulaCells, qint64(4));
        QCOMPARE(s.storedResults, qint64(4));
        QCOMPARE(s.stats.unreadFormulas, qint64(1));
    }

    // An array formula (matrix) holds its range; the other cells of the range hold the values it made.
    void arrayFormulasHoldTheirRange()
    {
        const QString r1 = row(cell(QStringLiteral("table:formula=\"of:={1;2|3;4}\" table:number-matrix-columns-spanned=\"2\" table:number-matrix-rows-spanned=\"2\" office:value-type=\"float\" office:value=\"1\""))
                               + cell(QStringLiteral("office:value-type=\"float\" office:value=\"2\"")).replace(QLatin1String("table-cell"), QLatin1String("covered-table-cell")));
        const QString r2 = row(QStringLiteral("<table:covered-table-cell office:value-type=\"float\" office:value=\"3\"/><table:covered-table-cell office:value-type=\"float\" office:value=\"4\"/>"));
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(2) + r1 + r2)));
        const Sheet s = readSheet(wb);
        const std::optional<Cell> a1 = at(s, QStringLiteral("A1"));
        QVERIFY(a1 && a1->hasFormula());
        QVERIFY(a1->flags & ArrayFormula);
        const CellRange range = s.formulaRange(*a1);
        QVERIFY(range.valid);
        QCOMPARE(range.row2, 1u);
        QCOMPARE(range.col2, 1u);
        QCOMPARE(s.merges.size(), 0);   // (the covered cells of an array are not a merged range)
        QCOMPARE(shown(wb, s, QStringLiteral("B2")), QStringLiteral("n:4"));
        QCOMPARE(formulaOf(s, QStringLiteral("A1")), QStringLiteral("{1,2;3,4}"));
    }

    // Data styles become number formats: numbers with grouping and decimals, percents, money, dates, times, elapsed times, text, scientific, fractions, and the sections of conditions.
    void dataStylesAreNumberFormats()
    {
        const QString data = QStringLiteral(
            "<number:number-style style:name=\"N2\"><number:number number:decimal-places=\"2\" number:min-integer-digits=\"1\" number:grouping=\"true\"/></number:number-style>"
            "<number:percentage-style style:name=\"P1\"><number:number number:decimal-places=\"1\" number:min-integer-digits=\"1\"/><number:text>%</number:text></number:percentage-style>"
            "<number:currency-style style:name=\"C1\"><number:currency-symbol number:language=\"en\" number:country=\"US\">$</number:currency-symbol><number:number number:decimal-places=\"2\" number:min-integer-digits=\"1\" number:grouping=\"true\"/></number:currency-style>"
            "<number:date-style style:name=\"D1\"><number:day number:style=\"long\"/><number:text>/</number:text><number:month number:style=\"long\"/><number:text>/</number:text><number:year number:style=\"long\"/></number:date-style>"
            "<number:date-style style:name=\"D2\"><number:day-of-week number:style=\"long\"/><number:text>, </number:text><number:month number:textual=\"true\" number:style=\"long\"/><number:text> </number:text><number:day/></number:date-style>"
            "<number:time-style style:name=\"T1\"><number:hours number:style=\"long\"/><number:text>:</number:text><number:minutes number:style=\"long\"/><number:text>:</number:text><number:seconds number:style=\"long\" number:decimal-places=\"1\"/></number:time-style>"
            "<number:time-style style:name=\"T2\" number:truncate-on-overflow=\"false\"><number:hours/><number:text>:</number:text><number:minutes number:style=\"long\"/></number:time-style>"
            "<number:time-style style:name=\"T3\"><number:hours/><number:text>:</number:text><number:minutes number:style=\"long\"/><number:text> </number:text><number:am-pm/></number:time-style>"
            "<number:text-style style:name=\"X1\"><number:text-content/></number:text-style>"
            "<number:number-style style:name=\"S1\"><number:scientific-number number:decimal-places=\"2\" number:min-integer-digits=\"1\" number:min-exponent-digits=\"2\"/></number:number-style>"
            "<number:number-style style:name=\"F1\"><number:fraction number:min-integer-digits=\"1\" number:min-numerator-digits=\"1\" number:min-denominator-digits=\"1\"/></number:number-style>"
            "<number:number-style style:name=\"K1\"><number:number number:decimal-places=\"1\" number:min-integer-digits=\"1\" number:display-factor=\"1000\"/><number:text>K</number:text></number:number-style>"
            "<number:number-style style:name=\"G1\"><number:number number:decimal-places=\"3\" number:min-decimal-places=\"1\" number:min-integer-digits=\"0\"/></number:number-style>"
            "<number:number-style style:name=\"R0\"><number:number number:decimal-places=\"2\" number:min-integer-digits=\"1\" number:grouping=\"true\"/></number:number-style>"
            "<number:number-style style:name=\"R1\"><style:text-properties fo:color=\"#ff0000\"/><number:text>-</number:text><number:number number:decimal-places=\"2\" number:min-integer-digits=\"1\" number:grouping=\"true\"/>"
            "<style:map style:condition=\"value()&gt;=0\" style:apply-style-name=\"R0\"/></number:number-style>"
            // the accounting form: spaces as wide as a parenthesis, a fill, and the sections for positive, negative, zero, and text
            "<number:number-style style:name=\"AP0\"><number:text loext:blank-width-char=\"(\"> $</number:text><number:fill-character> </number:fill-character><number:number number:decimal-places=\"2\" "
            "number:min-decimal-places=\"2\" number:min-integer-digits=\"1\" number:grouping=\"true\"/><number:text loext:blank-width-char=\")\"> </number:text></number:number-style>"
            "<number:number-style style:name=\"AP1\"><number:text loext:blank-width-char=\"(\"> $</number:text><number:fill-character> </number:fill-character><number:text>(</number:text><number:number "
            "number:decimal-places=\"2\" number:min-decimal-places=\"2\" number:min-integer-digits=\"1\" number:grouping=\"true\"/><number:text>)</number:text></number:number-style>"
            "<number:number-style style:name=\"AP2\"><number:text loext:blank-width-char=\"(\"> $</number:text><number:fill-character> </number:fill-character><number:text>-</number:text><number:number "
            "number:decimal-places=\"0\" number:min-integer-digits=\"2\" loext:max-blank-integer-digits=\"2\"/><number:text loext:blank-width-char=\")\"> </number:text></number:number-style>"
            "<number:text-style style:name=\"AC\"><number:text loext:blank-width-char=\"(\"> </number:text><number:text-content/><number:text loext:blank-width-char=\")\"> </number:text>"
            "<style:map style:condition=\"value()&gt;0\" style:apply-style-name=\"AP0\"/><style:map style:condition=\"value()&lt;0\" style:apply-style-name=\"AP1\"/>"
            "<style:map style:condition=\"value()=0\" style:apply-style-name=\"AP2\"/></number:text-style>"
            // a format whose zeros show nothing: "0;-0;"
            "<number:number-style style:name=\"ZP\"><number:number number:decimal-places=\"0\" number:min-integer-digits=\"1\"/></number:number-style>"
            "<number:number-style style:name=\"ZN\"><number:text>-</number:text><number:number number:decimal-places=\"0\" number:min-integer-digits=\"1\"/></number:number-style>"
            "<number:number-style style:name=\"ZZ\"/>"
            "<number:number-style style:name=\"Z1\"><style:map style:condition=\"value()&gt;0\" style:apply-style-name=\"ZP\"/><style:map style:condition=\"value()&lt;0\" style:apply-style-name=\"ZN\"/>"
            "<style:map style:condition=\"value()=0\" style:apply-style-name=\"ZZ\"/></number:number-style>"
            "<number:number-style style:name=\"GN\"><number:number number:min-integer-digits=\"1\"/></number:number-style>"
            "<number:number-style style:name=\"SN\"><number:scientific-number number:decimal-places=\"1\" number:min-integer-digits=\"1\" number:min-exponent-digits=\"2\" number:forced-exponent-sign=\"false\"/></number:number-style>");
        QString styles = data;
        QStringList codes = {QStringLiteral("N2"), QStringLiteral("P1"), QStringLiteral("C1"), QStringLiteral("D1"), QStringLiteral("D2"), QStringLiteral("T1"), QStringLiteral("T2"), QStringLiteral("T3"),
                             QStringLiteral("X1"), QStringLiteral("S1"), QStringLiteral("F1"), QStringLiteral("K1"), QStringLiteral("G1"), QStringLiteral("R1"), QStringLiteral("AC"), QStringLiteral("GN"), QStringLiteral("SN"), QStringLiteral("Z1")};
        QString cells;
        for (int i = 0; i < codes.size(); ++i) {
            styles += QStringLiteral("<style:style style:name=\"ce%1\" style:family=\"table-cell\" style:data-style-name=\"%2\"/>").arg(i).arg(codes[i]);
            cells += floatCell(1234.5, QStringLiteral("table:style-name=\"ce%1\"").arg(i));
        }
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(int(codes.size())) + row(cells)), styles));
        const Sheet s = readSheet(wb);
        const QStringList expected = {QStringLiteral("#,##0.00"), QStringLiteral("0.0%"), QStringLiteral("\"$\"#,##0.00"), QStringLiteral("dd/mm/yyyy"), QStringLiteral("dddd\", \"mmmm d"),
                                      QStringLiteral("hh:mm:ss.0"), QStringLiteral("[h]:mm"), QStringLiteral("h:mm AM/PM"), QStringLiteral("@"), QStringLiteral("0.00E+00"), QStringLiteral("# ?/?"),
                                      QStringLiteral("0.0,\"K\""), QStringLiteral("#.0##"), QStringLiteral("#,##0.00;[Red]-#,##0.00"),
                                      QStringLiteral("_(\"$\"* #,##0.00_);_(\"$\"* \"(\"#,##0.00\")\";_(\"$\"* -??_);_(@_)"), QStringLiteral("General"), QStringLiteral("0.0E-00"), QStringLiteral("0;-0;")};
        for (int i = 0; i < expected.size(); ++i) {
            const std::optional<Cell> c = at(s, cellName(0, quint32(i)));
            QVERIFY2(c, qPrintable(QString::number(i) + QLatin1Char(' ') + s.error));
            QCOMPARE(wb.styles().formatCode(c->style), expected[i]);
        }
        // and the formats show a value as the code says
        const jp::calc::NumberFormat grouped(wb.styles().formatCode(at(s, QStringLiteral("A1"))->style));
        QCOMPARE(grouped.format(1234.5, DateSystem::Date1900, 0).text, QStringLiteral("1,234.50"));
        const jp::calc::NumberFormat negative(wb.styles().formatCode(at(s, cellName(0, 13))->style));
        QCOMPARE(negative.format(-5, DateSystem::Date1900, 0).text, QStringLiteral("-5.00"));
    }

    // A data style that carries the code it was written from (jo:code) is read as that code when the code shows the same as the style does ("DD/MM/YYYY" for a style of
    // dd/mm/yyyy, "#0" for one of "0"), and as the style says when it does not (the style was changed after the code was written).
    void aDataStyleKeepsTheCodeItWasWrittenFrom()
    {
        const QString ns = QStringLiteral(" xmlns:jo=\"urn:jeffoffice:odf-extension\"");
        const QString date = QStringLiteral("<number:day number:style=\"long\"/><number:text>/</number:text><number:month number:style=\"long\"/><number:text>/</number:text><number:year number:style=\"long\"/>");
        const QString whole = QStringLiteral("<number:number number:decimal-places=\"0\" number:min-integer-digits=\"1\"/>");
        const QString data = QStringLiteral("<number:date-style style:name=\"D1\"%1 jo:code=\"DD/MM/YYYY\">%2</number:date-style>").arg(ns, date)
                             + QStringLiteral("<number:date-style style:name=\"D2\"%1 jo:code=\"DD/MM/YY\">%2</number:date-style>").arg(ns, date)
                             + QStringLiteral("<number:number-style style:name=\"N1\"%1 jo:code=\"#0\">%2</number:number-style>").arg(ns, whole)
                             + QStringLiteral("<number:number-style style:name=\"N2\"%1 jo:code=\"not a format [\">%2</number:number-style>").arg(ns, whole);
        QString styles = data;
        const QStringList names = {QStringLiteral("D1"), QStringLiteral("D2"), QStringLiteral("N1"), QStringLiteral("N2")};
        QString cells;
        for (int i = 0; i < names.size(); ++i) {
            styles += QStringLiteral("<style:style style:name=\"ce%1\" style:family=\"table-cell\" style:data-style-name=\"%2\"/>").arg(i).arg(names[i]);
            cells += floatCell(44000.5, QStringLiteral("table:style-name=\"ce%1\"").arg(i));
        }
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(int(names.size())) + row(cells)), styles));
        const Sheet s = readSheet(wb);
        const QStringList expected = {QStringLiteral("DD/MM/YYYY"), QStringLiteral("dd/mm/yyyy"), QStringLiteral("#0"), QStringLiteral("0")};
        for (int i = 0; i < expected.size(); ++i) {
            const std::optional<Cell> c = at(s, cellName(0, quint32(i)));
            QVERIFY2(c, qPrintable(QString::number(i) + QLatin1Char(' ') + s.error));
            QCOMPARE(wb.styles().formatCode(c->style), expected[i]);
        }
    }

    // A date or time style of a code with a locale tag says the tag's language and country (and only those); the style of the same code without the tag is written as it always was, with none of them; a tag the
    // table does not have, or a currency's, adds nothing.
    void aDateStyleSaysTheLanguageOfItsTagAndOneWithoutATagIsUnchanged()
    {
        auto styleOf = [](const QString &code) {
            OdfDataStyles made;
            return odfDataStyles(code, QStringLiteral("N"), &made) ? made.xml : QStringLiteral("not made");
        };
        const QString plain = styleOf(QStringLiteral("dd/mm/yyyy"));
        QVERIFY2(!plain.contains(QLatin1String("number:language")) && !plain.contains(QLatin1String("number:country")), qPrintable(plain));
        QCOMPARE(plain, QStringLiteral("<number:date-style style:name=\"N\" jo:code=\"dd/mm/yyyy\"><number:day number:style=\"long\"/><number:text>/</number:text><number:month number:style=\"long\"/><number:text>/</number:text><number:year number:style=\"long\"/></number:date-style>"));
        const QString german = styleOf(QStringLiteral("[$-407]dd/mm/yyyy"));
        QVERIFY2(german.contains(QLatin1String("<number:date-style style:name=\"N\" number:language=\"de\" number:country=\"DE\" jo:code=")), qPrintable(german));
        QVERIFY2(styleOf(QStringLiteral("[$-40C]hh:mm")).contains(QLatin1String("<number:time-style style:name=\"N\" number:language=\"fr\" number:country=\"FR\"")), "time");
        QVERIFY(!styleOf(QStringLiteral("[$-7F7F]dd/mm/yyyy")).contains(QLatin1String("number:language")));
        QVERIFY(!styleOf(QStringLiteral("[$\u20ac-407]#,##0.00")).contains(QLatin1String("number:language")));
    }

    // The same attribute is read under the URI that the charts of earlier files declared for the prefix, and a code with a newline or a tab comes back as it was
    // written (a parser reads a raw newline or tab in an attribute as a space).
    void theCodeOfADataStyleIsReadUnderBothUrisAndKeepsNewlinesAndTabs()
    {
        const QString whole = QStringLiteral("<number:number number:decimal-places=\"0\" number:min-integer-digits=\"1\"/>");
        const QString old = QStringLiteral(" xmlns:jo=\"urn:jeffoffice:names:extension:1.0\"");
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(1) + row(floatCell(5, QStringLiteral("table:style-name=\"ce0\"")))),
                                  QStringLiteral("<number:number-style style:name=\"N1\"%1 jo:code=\"#0\">%2</number:number-style>").arg(old, whole)
                                  + QStringLiteral("<style:style style:name=\"ce0\" style:family=\"table-cell\" style:data-style-name=\"N1\"/>")));
        QCOMPARE(wb.styles().formatCode(at(readSheet(wb), QStringLiteral("A1"))->style), QStringLiteral("#0"));

        const QString code = QStringLiteral("0\" a\nb\tc\"");
        OdfDataStyles made;
        QVERIFY(odfDataStyles(code, QStringLiteral("N"), &made));
        QVERIFY2(made.xml.contains(QLatin1String("&#10;")) && made.xml.contains(QLatin1String("&#9;")), qPrintable(made.xml));
        const QString ns = QStringLiteral(" xmlns:jo=\"urn:jeffoffice:odf-extension\"");
        QString styles = made.xml;
        styles.replace(QLatin1String(" style:name=\"") + made.mainName + QLatin1Char('"'), QLatin1String(" style:name=\"") + made.mainName + QLatin1Char('"') + ns);
        styles += QStringLiteral("<style:style style:name=\"ce0\" style:family=\"table-cell\" style:data-style-name=\"%1\"/>").arg(made.mainName);
        Workbook back = open(simple(table(QStringLiteral("S"), columns(1) + row(floatCell(5, QStringLiteral("table:style-name=\"ce0\"")))), styles));
        QCOMPARE(back.styles().formatCode(at(readSheet(back), QStringLiteral("A1"))->style), code);
    }

    // A cell style's font, fill, border, alignment, and protection, with a style that follows another one, and the default style under them all.
    void cellStylesAreFormats()
    {
        const QString common = QStringLiteral("<style:default-style style:family=\"table-cell\"><style:text-properties style:font-name=\"Liberation Sans\" fo:font-size=\"10pt\"/></style:default-style>"
                                              "<style:style style:name=\"Default\" style:family=\"table-cell\"/>"
                                              "<style:style style:name=\"Heading\" style:family=\"table-cell\" style:parent-style-name=\"Default\"><style:text-properties fo:font-weight=\"bold\" fo:font-size=\"14pt\"/></style:style>");
        const QString fonts = QStringLiteral("<style:font-face style:name=\"Liberation Sans\" svg:font-family=\"&apos;Liberation Sans&apos;\"/>");
        const QString styles = QStringLiteral(
            "<style:style style:name=\"ce1\" style:family=\"table-cell\" style:parent-style-name=\"Heading\"><style:table-cell-properties fo:background-color=\"#ffff00\" fo:border=\"1.76pt solid #ff0000\" "
            "fo:border-bottom=\"0.74pt dashed #0000ff\" style:vertical-align=\"middle\" fo:wrap-option=\"wrap\" style:rotation-angle=\"90\" style:cell-protect=\"none\"/>"
            "<style:paragraph-properties fo:text-align=\"center\" fo:margin-left=\"20pt\"/><style:text-properties fo:font-style=\"italic\" style:text-underline-style=\"solid\" "
            "style:text-line-through-style=\"solid\" fo:color=\"#00ff00\"/></style:style>"
            "<style:style style:name=\"ce2\" style:family=\"table-cell\" style:parent-style-name=\"Default\"><style:table-cell-properties style:text-align-source=\"value-type\"/>"
            "<style:paragraph-properties fo:text-align=\"end\"/></style:style>");
        Workbook wb = open(buildOds(contentXml(table(QStringLiteral("S"), columns(3) + row(floatCell(1) + floatCell(2, QStringLiteral("table:style-name=\"ce1\"")) + floatCell(3, QStringLiteral("table:style-name=\"ce2\"")))),
                                               styles, QString(), fonts), common));
        const Sheet s = readSheet(wb);
        const Styles &st = wb.styles();
        const std::optional<Cell> plain = at(s, QStringLiteral("A1")), styled = at(s, QStringLiteral("B1")), general = at(s, QStringLiteral("C1"));
        QVERIFY(plain && styled && general);
        QCOMPARE(plain->style, 0u);
        QCOMPARE(st.font(st.format(0).font).name, QStringLiteral("Liberation Sans"));
        QCOMPARE(st.font(st.format(0).font).size, 10.0);
        QVERIFY(styled->style != 0);
        const CellFormat &f = st.format(styled->style);
        const FontSpec &font = st.font(f.font);
        QVERIFY(font.bold);
        QVERIFY(font.italic);
        QVERIFY(font.strike);
        QVERIFY(font.underline == Underline::Single);
        QCOMPARE(font.size, 14.0);
        QCOMPARE(font.name, QStringLiteral("Liberation Sans"));
        QVERIFY(font.color.kind == ColorSpec::Kind::Rgb);
        QCOMPARE(font.color.rgb, 0x00FF00u);
        const FillSpec &fill = st.fill(f.fill);
        QVERIFY(fill.pattern == PatternKind::Solid);
        QCOMPARE(fill.fg.rgb, 0xFFFF00u);
        const BorderSpec &border = st.border(f.border);
        QVERIFY(border.left.style == BorderStyle::Medium);
        QVERIFY(border.top.style == BorderStyle::Medium);
        QCOMPARE(border.left.color.rgb, 0xFF0000u);
        QVERIFY(border.bottom.style == BorderStyle::Dashed);
        QCOMPARE(border.bottom.color.rgb, 0x0000FFu);
        QVERIFY(f.horizontal == HAlign::Center);
        QVERIFY(f.vertical == VAlign::Center);
        QVERIFY(f.wrap);
        QCOMPARE(int(f.rotation), 90);
        QCOMPARE(int(f.indent), 2);
        QVERIFY(!f.locked);
        QVERIFY(st.format(general->style).horizontal == HAlign::General);   // (the alignment follows the kind of value)
        QVERIFY(st.format(0).locked);
    }

    // A cell with no style of its own has the style of its column; an empty cell in the look of its column is no cell, and one in another look is.
    void columnStylesAreTheDefaultOfTheirCells()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"red\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#ff0000\"/></style:style>"
                                              "<style:style style:name=\"blue\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#0000ff\"/></style:style>");
        const QString cols = QStringLiteral("<table:table-column table:default-cell-style-name=\"red\"/><table:table-column/>");
        const QString r1 = row(floatCell(1) + floatCell(2));
        const QString r2 = row(emptyCell() + emptyCell(QStringLiteral("table:style-name=\"blue\"")));
        Workbook wb = open(simple(table(QStringLiteral("S"), cols + r1 + r2), styles));
        const Sheet s = readSheet(wb);
        const Styles &st = wb.styles();
        QCOMPARE(st.fill(st.format(at(s, QStringLiteral("A1"))->style).fill).fg.rgb, 0xFF0000u);   // (column A's look)
        QCOMPARE(at(s, QStringLiteral("B1"))->style, 0u);
        QVERIFY(!at(s, QStringLiteral("A2")));              // (empty, in the look of its column)
        QVERIFY(at(s, QStringLiteral("B2")));               // (empty, in a look of its own)
        QCOMPARE(st.fill(st.format(at(s, QStringLiteral("B2"))->style).fill).fg.rgb, 0x0000FFu);
        QCOMPARE(s.columns.size(), 1);
        QCOMPARE(s.columns[0].first, 0u);
        QCOMPARE(s.columns[0].style, at(s, QStringLiteral("A1"))->style);
    }

    // A repeated cell with no style of its own has the look of each column it covers, not of the first: columns with looks of their own and a row of empty cells that repeats across them
    // make no cell, and a value that repeats takes the look of the column it is in.
    void aRepeatedCellTakesTheLookOfEachColumn()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"red\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#ff0000\"/></style:style>"
                                              "<style:style style:name=\"blue\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#0000ff\"/></style:style>");
        const QString cols = QStringLiteral("<table:table-column table:default-cell-style-name=\"red\"/><table:table-column table:default-cell-style-name=\"blue\"/>");
        const QString r1 = row(emptyCell(QStringLiteral("table:number-columns-repeated=\"2\"")), QStringLiteral("table:number-rows-repeated=\"1000000\""));
        const QString r2 = row(floatCell(5, QStringLiteral("table:number-columns-repeated=\"2\"")));
        Workbook wb = open(simple(table(QStringLiteral("S"), cols + r1 + r2), styles));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.cells.cellCount(), qint64(2));
        const Styles &st = wb.styles();
        QCOMPARE(st.fill(st.format(at(s, QStringLiteral("A1000001"))->style).fill).fg.rgb, 0xFF0000u);
        QCOMPARE(st.fill(st.format(at(s, QStringLiteral("B1000001"))->style).fill).fg.rgb, 0x0000FFu);
    }

    // Repeated cells, rows, and columns: they are made as many times as they are repeated, formulas move with the copy, and a row of cells with nothing is no cell however often it repeats.
    void repeatsAreExpandedWithinTheSheet()
    {
        const QString r1 = row(floatCell(5, QStringLiteral("table:number-columns-repeated=\"3\"")) + cell(QStringLiteral("table:formula=\"of:=[.A1]+1\" office:value-type=\"float\" office:value=\"6\"")));
        const QString rep = row(cell(QStringLiteral("table:formula=\"of:=[.A1]+1\" office:value-type=\"float\" office:value=\"6\"")) + stringCell(QStringLiteral("x")), QStringLiteral("table:number-rows-repeated=\"3\""));
        const QString blank = row(emptyCell(QStringLiteral("table:number-columns-repeated=\"16384\"")), QStringLiteral("table:number-rows-repeated=\"1000000\""));
        const QString last = row(floatCell(9));
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(16384) + r1 + rep + blank + last)));
        const Sheet s = readSheet(wb);
        QVERIFY(s.error.isEmpty());
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("n:5"));
        QCOMPARE(shown(wb, s, QStringLiteral("C1")), QStringLiteral("n:5"));
        QCOMPARE(shown(wb, s, QStringLiteral("D1")), QStringLiteral("n:6"));
        // rows 2 to 4 are the repeated row: the formula moves down with each copy
        QCOMPARE(formulaOf(s, QStringLiteral("A2")), QStringLiteral("A1+1"));
        QCOMPARE(formulaOf(s, QStringLiteral("A3")), QStringLiteral("A2+1"));
        QCOMPARE(formulaOf(s, QStringLiteral("A4")), QStringLiteral("A3+1"));
        QCOMPARE(shown(wb, s, QStringLiteral("B4")), QStringLiteral("i:x"));
        // the million blank rows only move the next row down
        QCOMPARE(shown(wb, s, QStringLiteral("A1000005")), QStringLiteral("n:9"));
        QCOMPARE(s.cells.cellCount(), qint64(4 + 3 * 2 + 1));
        QCOMPARE(s.extentRows, 1000005u);
    }

    // A cell that spans is a merged range, the cells it covers are not cells of their own (unless they have a look), and a span past the sheet is cut.
    void mergedCellsAreRanges()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"b\" style:family=\"table-cell\"><style:table-cell-properties fo:border=\"0.74pt solid #000000\"/></style:style>");
        const QString r1 = row(stringCell(QStringLiteral("wide"), QStringLiteral("table:number-columns-spanned=\"3\" table:number-rows-spanned=\"2\""))
                               + QStringLiteral("<table:covered-table-cell table:number-columns-repeated=\"2\" table:style-name=\"b\"/>") + floatCell(1));
        const QString r2 = row(QStringLiteral("<table:covered-table-cell table:number-columns-repeated=\"3\"/>") + floatCell(2));
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(4) + r1 + r2), styles));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.merges.size(), 1);
        QCOMPARE(s.merges[0].row1, 0u);
        QCOMPARE(s.merges[0].col1, 0u);
        QCOMPARE(s.merges[0].row2, 1u);
        QCOMPARE(s.merges[0].col2, 2u);
        QCOMPARE(s.mergeCount, qint64(1));
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("i:wide"));
        QCOMPARE(shown(wb, s, QStringLiteral("D1")), QStringLiteral("n:1"));
        QVERIFY(at(s, QStringLiteral("B1")).has_value());   // (a covered cell with a border has the look)
        QVERIFY(at(s, QStringLiteral("B1"))->style != 0);
        QVERIFY(!at(s, QStringLiteral("A2")));
        QCOMPARE(shown(wb, s, QStringLiteral("D2")), QStringLiteral("n:2"));
    }

    // A column that is hidden by a width of nothing keeps that width (as a hidden column of the XML form has one), so that a copy of a workbook has the widths the workbook had.
    void aHiddenColumnOfNoWidthKeepsItsWidth()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"co1\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"1in\"/></style:style>"
                                              "<style:style style:name=\"co0\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"0in\"/></style:style>");
        const QString cols = QStringLiteral("<table:table-column table:style-name=\"co1\" table:number-columns-repeated=\"3\"/><table:table-column table:style-name=\"co0\" table:visibility=\"collapse\"/><table:table-column table:style-name=\"co1\"/>");
        Workbook wb = open(simple(table(QStringLiteral("S"), cols + row(floatCell(1))), styles));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.columns.size(), 1);
        QCOMPARE(s.columns[0].first, 3u);
        QVERIFY(s.columns[0].hidden);
        QVERIFY(s.columns[0].customWidth);
        QCOMPARE(s.columns[0].width, 0.0);
    }

    // Column widths and row heights (in the document's units), hidden and filtered rows and columns, and the sizes most columns and rows share becoming the sheet's own.
    void sizesAndHiddenRowsAndColumns()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"co1\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"2.54cm\"/></style:style>"
                                              "<style:style style:name=\"co2\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"1in\"/></style:style>"
                                              "<style:style style:name=\"co3\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"0.5in\"/></style:style>"
                                              "<style:style style:name=\"ro1\" style:family=\"table-row\"><style:table-row-properties style:row-height=\"0.2in\" style:use-optimal-row-height=\"true\"/></style:style>"
                                              "<style:style style:name=\"ro2\" style:family=\"table-row\"><style:table-row-properties style:row-height=\"0.5in\" style:use-optimal-row-height=\"false\"/></style:style>");
        const QString cols = QStringLiteral("<table:table-column table:style-name=\"co1\" table:number-columns-repeated=\"3\"/><table:table-column table:style-name=\"co3\"/>"
                                            "<table:table-column table:style-name=\"co2\" table:visibility=\"collapse\"/><table:table-column table:style-name=\"co1\"/>");
        const QString rows = row(floatCell(1), QStringLiteral("table:style-name=\"ro1\" table:number-rows-repeated=\"5\"")) + row(floatCell(2), QStringLiteral("table:style-name=\"ro2\""))
                             + row(floatCell(3), QStringLiteral("table:style-name=\"ro1\" table:visibility=\"collapse\"")) + row(floatCell(4), QStringLiteral("table:style-name=\"ro1\" table:visibility=\"filter\""));
        Workbook wb = open(simple(table(QStringLiteral("S"), cols + rows), styles));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.format.defaultRowHeight, 14.4);   // (0.2in, the height most rows have)
        QCOMPARE(s.rowSpecs.size(), 3);
        QCOMPARE(s.rowSpecs[0].row, 5u);
        QCOMPARE(s.rowSpecs[0].height, 36.0);
        QVERIFY(s.rowSpecs[0].customHeight);
        QCOMPARE(s.rowSpecs[1].row, 6u);
        QVERIFY(s.rowSpecs[1].hidden);
        QVERIFY(s.rowSpecs[2].hidden);
        // the width most columns have (1 inch is 96 pixels, which the widest digit of the default font, 7 pixels, counts in characters)
        const double oneInch = 96.0 / 7.0;
        QVERIFY(qAbs(s.format.defaultColWidth - oneInch) < 0.1);
        QCOMPARE(s.columns.size(), 2);   // (the half inch column, and the hidden one with the same width as the sheet's)
        QCOMPARE(s.columns[0].first, 3u);
        QVERIFY(qAbs(s.columns[0].width - oneInch / 2) < 0.1);
        QCOMPARE(s.columns[1].first, 4u);
        QVERIFY(s.columns[1].hidden);
    }

    // How the sheet was left: the cell it was on, the zoom, the frozen panes (the rows and columns that stay), and the grid.
    void theViewComesFromTheSettings()
    {
        QMap<QString, QMap<QString, QString>> sheets;
        sheets[QStringLiteral("S")] = {{QStringLiteral("CursorPositionX"), QStringLiteral("3")}, {QStringLiteral("CursorPositionY"), QStringLiteral("7")}, {QStringLiteral("ZoomValue"), QStringLiteral("150")},
                                       {QStringLiteral("HorizontalSplitMode"), QStringLiteral("2")}, {QStringLiteral("VerticalSplitMode"), QStringLiteral("2")},
                                       {QStringLiteral("HorizontalSplitPosition"), QStringLiteral("2")}, {QStringLiteral("VerticalSplitPosition"), QStringLiteral("3")},
                                       {QStringLiteral("PositionLeft"), QStringLiteral("0")}, {QStringLiteral("PositionRight"), QStringLiteral("2")},
                                       {QStringLiteral("PositionTop"), QStringLiteral("0")}, {QStringLiteral("PositionBottom"), QStringLiteral("10")}};
        sheets[QStringLiteral("T")] = {{QStringLiteral("HorizontalSplitMode"), QStringLiteral("1")}};
        Workbook wb = open(buildOds(contentXml(table(QStringLiteral("S"), row(floatCell(1))) + table(QStringLiteral("T"), row(floatCell(1)))), QString(),
                                    settingsXml(sheets, QStringLiteral("S"), {{QStringLiteral("ShowGrid"), QStringLiteral("false")}})));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.view.activeCol, 3u);
        QCOMPARE(s.view.activeRow, 7u);
        QCOMPARE(s.view.zoom, 150);
        QVERIFY(s.view.frozen);
        QCOMPARE(s.view.frozenCols, 2u);
        QCOMPARE(s.view.frozenRows, 3u);
        QCOMPARE(s.view.paneCol, 2u);
        QCOMPARE(s.view.paneRow, 10u);
        QVERIFY(!s.view.showGridLines);
        const Sheet t = readSheet(wb, 1);
        QVERIFY(!t.view.frozen);   // (a split that is not fixed is not kept)
        QCOMPARE(t.view.zoom, 100);
    }

    // A sheet whose name begins or ends with a space keeps the space when the file is read (a workbook of the XML form may have such names, and a name that came back changed would no longer be the one formulas and links use); a name of spaces only is unnamed.
    void aSheetNameKeepsTheSpacesAtItsEnds()
    {
        Workbook wb = open(buildOds(contentXml(table(QStringLiteral(" Lead"), row(floatCell(1))) + table(QStringLiteral("Trail  "), row(floatCell(2))) + table(QStringLiteral("   "), row(floatCell(3))))));
        QCOMPARE(wb.info().sheets.size(), 3);
        QCOMPARE(wb.info().sheets[0].name, QStringLiteral(" Lead"));
        QCOMPARE(wb.info().sheets[1].name, QStringLiteral("Trail  "));
        QCOMPARE(wb.info().sheets[2].name, QStringLiteral("Sheet3"));
    }

    // A workbook of the XML form that links to two other workbooks (the second is the only one its formulas read): its cells are `rows`.
    static QByteArray twoLinksXlsx(const QString &rows) { return linksXlsx(rows, {QStringLiteral("file:///dir/book1.xlsx"), QStringLiteral("file:///dir/book2.xlsx")}); }
    // ... and one that links to the workbooks at these addresses.
    static QByteArray linksXlsx(const QString &rows, const QStringList &targets)
    {
        QMap<QString, QByteArray> parts;
        jp::readZip(sheettest::buildXlsx({sheettest::worksheet(rows)}), parts);
        QString references;
        for (int n = 1; n <= int(targets.size()); ++n) {
            const QString part = QStringLiteral("xl/externalLinks/externalLink%1.xml").arg(n);
            parts[part] = "<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><externalBook r:id=\"rId1\">"
                          "<sheetNames><sheetName val=\"Sheet1\"/></sheetNames><sheetDataSet><sheetData sheetId=\"0\"><row r=\"1\"><c r=\"A1\"><v>5</v></c></row></sheetData></sheetDataSet></externalBook></externalLink>";
            parts[QStringLiteral("xl/externalLinks/_rels/externalLink%1.xml.rels").arg(n)] =
                QStringLiteral("<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLinkPath\" Target=\"%1\" TargetMode=\"External\"/></Relationships>")
                    .arg(QString(targets[n - 1]).toHtmlEscaped()).toUtf8();
            parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", "<Override PartName=\"/" + part.toUtf8() + "\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml\"/></Types>");
            parts[QStringLiteral("xl/_rels/workbook.xml.rels")].replace("</Relationships>", "<Relationship Id=\"rIdEx" + QByteArray::number(n) + "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLink\" Target=\"externalLinks/externalLink" + QByteArray::number(n) + ".xml\"/></Relationships>");
            references += QStringLiteral("<externalReference r:id=\"rIdEx%1\"/>").arg(n);
        }
        parts[QStringLiteral("xl/workbook.xml")].replace("</sheets>", ("</sheets><externalReferences>" + references + "</externalReferences>").toUtf8());
        jp::ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        return z.finish();
    }

    // A formula that reads another workbook's cells (`[2]Sheet1!A1`, `'[2]My Sheet'!B2:C3`) is written with that workbook's address, kept as a formula, and read back with the same number: a copy of a workbook is
    // the workbook, not its values.
    void aFormulaThatReadsAnotherWorkbookKeepsItsLink()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>[2]Sheet1!A1*2</f><v>10</v></c><c r=\"B1\"><f>SUM('[2]My Sheet'!B2:C3)+'[2]My Sheet'!D1</f><v>4</v></c><c r=\"C1\"><f>A1+1</f><v>11</v></c></row>");
        Package package;
        Workbook wb;
        QString why;
        QVERIFY2(package.readLazy(twoLinksXlsx(rows), &why) && wb.open(package, &why), qPrintable(why));
        QByteArray ods;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QCOMPARE(report.formulas, qint64(3));
        QCOMPARE(report.formulasAsValues, qint64(0));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(ods, parts));
        QVERIFY2(parts.value(QStringLiteral("content.xml")).contains("['file:///dir/book2.xlsx'#$Sheet1.A1]"), parts.value(QStringLiteral("content.xml")).constData());
        Workbook back = open(ods);
        QCOMPARE(back.info().sheets.size(), 1);
        const Sheet s = readSheet(back);
        QCOMPARE(formulaOf(s, QStringLiteral("A1")), QStringLiteral("[2]Sheet1!A1*2"));
        QCOMPARE(formulaOf(s, QStringLiteral("B1")), QStringLiteral("SUM('[2]My Sheet'!B2:C3)+'[2]My Sheet'!D1"));
        QCOMPARE(formulaOf(s, QStringLiteral("C1")), QStringLiteral("A1+1"));
    }

    // A file that gives no numbers to the workbooks its formulas read (one made by another program) gets them in the order the addresses are met.
    void workbooksReadByFormulasAreNumberedInTheOrderMet()
    {
        Workbook wb = open(simple(table(QStringLiteral("S"), row(cell(QStringLiteral("table:formula=\"of:=['file:///x/b.ods'#$Sheet1.A1]+['file:///x/a.ods'#$Sheet1.A1]+['file:///x/b.ods'#$Sheet1.B2]\" office:value-type=\"float\" office:value=\"3\""), QStringLiteral("<text:p>3</text:p>"))))));
        const Sheet s = readSheet(wb);
        QCOMPARE(formulaOf(s, QStringLiteral("A1")), QStringLiteral("[1]Sheet1!A1+[2]Sheet1!A1+[1]Sheet1!B2"));
    }

    // The links of a workbook read from an .ods file are the workbook's own, as an .xlsx workbook's are: saved again (as an .ods or as an .xlsx), the formulas, the addresses, and the numbers are what they were, and the
    // .xlsx has the parts of its links.
    void theLinksOfAnOdsWorkbookAreKeptThroughEverySave()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>[1]Sheet1!A1+[2]Sheet1!A1</f><v>10</v></c><c r=\"B1\"><f>SUM('[2]My Sheet'!B2:C3)</f><v>4</v></c></row>");
        Package package;
        Workbook wb;
        QString why;
        QVERIFY2(package.readLazy(twoLinksXlsx(rows), &why) && wb.open(package, &why), qPrintable(why));
        QByteArray first;
        CopyReport report;
        QVERIFY2(saveOds(wb, &first, &report, &why), qPrintable(why));
        Workbook once = open(first);
        QVERIFY(once.foreignBook());
        QCOMPARE(once.foreignBook()->externalTargets(), (QStringList{QStringLiteral("file:///dir/book1.xlsx"), QStringLiteral("file:///dir/book2.xlsx")}));
        // saved as an .ods again
        QByteArray second;
        CopyReport again;
        QVERIFY2(saveOds(once, &second, &again, &why), qPrintable(why));
        QCOMPARE(again.formulas, qint64(2));
        QCOMPARE(again.formulasAsValues, qint64(0));
        Workbook twice = open(second);
        QCOMPARE(twice.foreignBook()->externalTargets(), once.foreignBook()->externalTargets());
        QCOMPARE(formulaOf(readSheet(twice), QStringLiteral("A1")), QStringLiteral("[1]Sheet1!A1+[2]Sheet1!A1"));
        QCOMPARE(formulaOf(readSheet(twice), QStringLiteral("B1")), QStringLiteral("SUM('[2]My Sheet'!B2:C3)"));
        // saved as an .xlsx: the formulas name the links, and the links are there
        QByteArray xlsx;
        QVERIFY2(saveXlsx(once, SaveChanges(), &xlsx, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(xlsx, parts));
        QVERIFY(parts.contains(QStringLiteral("xl/externalLinks/externalLink1.xml")));
        QVERIFY(parts.contains(QStringLiteral("xl/externalLinks/externalLink2.xml")));
        QVERIFY(!parts.contains(QStringLiteral("xl/externalLinks/externalLink3.xml")));
        QVERIFY(parts.value(QStringLiteral("xl/externalLinks/_rels/externalLink2.xml.rels")).contains("Target=\"file:///dir/book2.xlsx\""));
        QVERIFY(parts.value(QStringLiteral("xl/workbook.xml")).contains("externalReference"));
        Package xp;
        Workbook xb;
        QVERIFY2(xp.readLazy(xlsx, &why) && xb.open(xp, &why), qPrintable(why));
        QCOMPARE(formulaOf(readSheet(xb), QStringLiteral("A1")), QStringLiteral("[1]Sheet1!A1+[2]Sheet1!A1"));
        const std::shared_ptr<ExternalBooks> links = ExternalBooks::read(xb, QString());
        QVERIFY(links);
        QCOMPARE(links->count(), 2);
        QCOMPARE(links->target(1), QStringLiteral("file:///dir/book1.xlsx"));
        QCOMPARE(links->target(2), QStringLiteral("file:///dir/book2.xlsx"));
    }

    // The numbers of the workbooks a file's formulas read (a file that gives none) do not depend on which sheet is read first: they are those of the order of the sheets in the document.
    void linkNumbersDoNotDependOnWhichSheetIsReadFirst()
    {
        const auto link = [](const char *file) { return QStringLiteral("table:formula=\"of:=['file:///x/%1'#$Sheet1.A1]\" office:value-type=\"float\" office:value=\"1\"").arg(QLatin1String(file)); };
        const QByteArray ods = simple(table(QStringLiteral("S1"), row(floatCell(1))) + table(QStringLiteral("S2"), row(cell(link("b.ods"), QStringLiteral("<text:p>1</text:p>")) + cell(link("a.ods"), QStringLiteral("<text:p>1</text:p>"))))
                                      + table(QStringLiteral("S3"), row(cell(link("a.ods"), QStringLiteral("<text:p>1</text:p>")) + cell(link("c.ods"), QStringLiteral("<text:p>1</text:p>")))));
        Workbook inOrder = open(ods), lastFirst = open(ods);
        const Sheet third = readSheet(lastFirst, 2);
        const Sheet second = readSheet(lastFirst, 1);
        const Sheet a2 = readSheet(inOrder, 1), a3 = readSheet(inOrder, 2);
        QCOMPARE(formulaOf(third, QStringLiteral("A1")), QStringLiteral("[2]Sheet1!A1"));
        QCOMPARE(formulaOf(third, QStringLiteral("B1")), QStringLiteral("[3]Sheet1!A1"));
        QCOMPARE(formulaOf(second, QStringLiteral("A1")), QStringLiteral("[1]Sheet1!A1"));
        QCOMPARE(formulaOf(second, QStringLiteral("B1")), QStringLiteral("[2]Sheet1!A1"));
        QCOMPARE(formulaOf(a2, QStringLiteral("A1")), QStringLiteral("[1]Sheet1!A1"));
        QCOMPARE(formulaOf(a3, QStringLiteral("B1")), QStringLiteral("[3]Sheet1!A1"));
        QCOMPARE(lastFirst.foreignBook()->externalTargets(), (QStringList{QStringLiteral("file:///x/b.ods"), QStringLiteral("file:///x/a.ods"), QStringLiteral("file:///x/c.ods")}));
    }

    // A file that numbers its links with gaps (a workbook that has links no formula reads, or one whose address is lost) keeps the numbers it gave: the formulas read back with them, and one the file did not number
    // comes after them.
    void linksTheFileNumbersWithGapsKeepTheirNumbers()
    {
        const auto link = [](const char *file) { return QStringLiteral("table:formula=\"of:=['file:///x/%1'#$S.A1]\" office:value-type=\"float\" office:value=\"1\"").arg(QLatin1String(file)); };
        const QString one = QStringLiteral("<text:p>1</text:p>");
        QByteArray settings = settingsXml({}, QStringLiteral("S"));
        settings.replace("</office:settings>", "<config:config-item-set config:name=\"jo:external-links\"><config:config-item config:name=\"1\" config:type=\"string\">file:///x/a.ods</config:config-item>"
                                               "<config:config-item config:name=\"3\" config:type=\"string\">file:///x/c.ods</config:config-item></config:config-item-set></office:settings>");
        Workbook wb = open(buildOds(contentXml(table(QStringLiteral("S"), row(cell(link("c.ods"), one) + cell(link("a.ods"), one) + cell(link("d.ods"), one)))), QString(), settings));
        const Sheet s = readSheet(wb);
        QCOMPARE(formulaOf(s, QStringLiteral("A1")), QStringLiteral("[3]S!A1"));
        QCOMPARE(formulaOf(s, QStringLiteral("B1")), QStringLiteral("[1]S!A1"));
        QCOMPARE(formulaOf(s, QStringLiteral("C1")), QStringLiteral("[4]S!A1"));
        QCOMPARE(wb.foreignBook()->externalTargets(), (QStringList{QStringLiteral("file:///x/a.ods"), QString(), QStringLiteral("file:///x/c.ods"), QStringLiteral("file:///x/d.ods")}));
    }

    // Asking for a workbook's number is one look in a table, however many workbooks there are (not a search through them): the entries looked at are the asks, and no more.
    void aLinkNumberIsLookedUpNotSearchedFor()
    {
        OdsLinkTable table;
        QStringList addresses;
        for (int i = 1; i <= OdsLinkTable::kMost; ++i) {
            addresses << QStringLiteral("file:///x/book%1.ods").arg(i);
            QCOMPARE(table.add(addresses.last(), addresses.last()), i);
        }
        QCOMPARE(table.add(QStringLiteral("one more"), QStringLiteral("one more")), 0);
        QCOMPARE(table.add(addresses[7], addresses[7]), 8);   // (known: its number)
        for (int i = 0; i < addresses.size(); ++i) QCOMPARE(table.numberOf(addresses[i]), i + 1);
        QCOMPARE(table.numberOf(QStringLiteral("not there")), 0);
        QCOMPARE(table.entriesExamined(), qint64(addresses.size() + 1));
    }

    // The address a workbook is written with in a formula is a valid one: a path with backslashes or spaces is the file address form, a character an address may not hold is escaped, an apostrophe is doubled; and it
    // is read back as the same workbook, the file address the workbook has being what it was.
    void aLinkAddressIsWrittenInTheFileAddressForm()
    {
        const QStringList targets{QStringLiteral("C:\\my dir\\it's [v2].xlsx"), QStringLiteral("\\\\srv\\share\\a b.xlsx"), QStringLiteral("sub\\a b#1.xlsx"), QStringLiteral("file:///dir/my book%20x.xlsx"),
                                  QStringLiteral("https://host/a/b.xlsx?x=1")};
        QString formula;
        for (int i = 1; i <= int(targets.size()); ++i) formula += (i > 1 ? QStringLiteral("+") : QString()) + QStringLiteral("[%1]Sheet1!A1").arg(i);
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>%1</f><v>25</v></c></row>").arg(formula);
        Package package;
        Workbook wb;
        QString why;
        QVERIFY2(package.readLazy(linksXlsx(rows, targets), &why) && wb.open(package, &why), qPrintable(why));
        QByteArray ods;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QCOMPARE(report.formulasAsValues, qint64(0));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(ods, parts));
        const QByteArray content = parts.value(QStringLiteral("content.xml"));
        for (const char *address : {"['file:///C:/my%20dir/it''s%20%5Bv2%5D.xlsx'#$Sheet1.A1]", "['file://srv/share/a%20b.xlsx'#$Sheet1.A1]", "['sub/a%20b%231.xlsx'#$Sheet1.A1]", "['file:///dir/my%20book%20x.xlsx'#$Sheet1.A1]",
                                    "['https://host/a/b.xlsx?x=1'#$Sheet1.A1]"})
            QVERIFY2(content.contains(address), address);
        QVERIFY2(!content.contains("\\"), content.constData());
        Workbook back = open(ods);
        QCOMPARE(back.foreignBook()->externalTargets(), targets);
        QCOMPARE(formulaOf(readSheet(back), QStringLiteral("A1")), formula);
        // (written again, it is the same file's links)
        QByteArray again;
        QVERIFY2(saveOds(back, &again, &report, &why), qPrintable(why));
        QCOMPARE(open(again).foreignBook()->externalTargets(), targets);
    }

    // A split that is not held (mode 1: the bars are at a place in pixels) is read and written again: the bars in twentieths of a point, and the cells the lower right part begins at.
    void aSplitIsReadAndWrittenAgain()
    {
        QMap<QString, QMap<QString, QString>> sheets;
        sheets[QStringLiteral("S")] = {{QStringLiteral("HorizontalSplitMode"), QStringLiteral("1")}, {QStringLiteral("VerticalSplitMode"), QStringLiteral("1")},
                                       {QStringLiteral("HorizontalSplitPosition"), QStringLiteral("150")}, {QStringLiteral("VerticalSplitPosition"), QStringLiteral("60")},
                                       {QStringLiteral("PositionLeft"), QStringLiteral("1")}, {QStringLiteral("PositionRight"), QStringLiteral("4")},
                                       {QStringLiteral("PositionTop"), QStringLiteral("2")}, {QStringLiteral("PositionBottom"), QStringLiteral("30")}};
        Workbook wb = open(buildOds(contentXml(table(QStringLiteral("S"), row(floatCell(1)))), QString(), settingsXml(sheets, QStringLiteral("S"))));
        const Sheet s = readSheet(wb);
        QVERIFY(s.view.split && !s.view.frozen);
        QCOMPARE(s.view.splitX, 150u * 15u);
        QCOMPARE(s.view.splitY, 60u * 15u);
        QCOMPARE(s.view.leftCol, 1u);
        QCOMPARE(s.view.topRow, 2u);
        QCOMPARE(s.view.paneCol, 4u);
        QCOMPARE(s.view.paneRow, 30u);
        QByteArray out;
        CopyReport report;
        QString why;
        QVERIFY2(saveOds(wb, &out, &report, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(out, parts));
        const QByteArray settings = parts.value(QStringLiteral("settings.xml"));
        QVERIFY2(settings.contains("config:name=\"HorizontalSplitMode\" config:type=\"short\">1<"), settings.constData());
        QVERIFY(settings.contains("config:name=\"VerticalSplitMode\" config:type=\"short\">1<"));
        QVERIFY(settings.contains("config:name=\"HorizontalSplitPosition\" config:type=\"int\">150<"));
        QVERIFY(settings.contains("config:name=\"PositionBottom\" config:type=\"int\">30<"));
    }

    // Gridlines and headings are each sheet's: read from the sheet's own settings (else the view's, as older files have only those), and written for each sheet, so a sheet without them
    // opens again without them and the other sheets keep theirs.
    void gridlinesAndHeadingsAreEachSheetsAndAreWrittenAgain()
    {
        QMap<QString, QMap<QString, QString>> sheets;
        sheets[QStringLiteral("S")] = {{QStringLiteral("ShowGrid"), QStringLiteral("false")}, {QStringLiteral("HasColumnRowHeaders"), QStringLiteral("false")}};
        sheets[QStringLiteral("T")] = {};
        const QString body = table(QStringLiteral("S"), row(floatCell(1))) + table(QStringLiteral("T"), row(floatCell(1)));
        Workbook wb = open(buildOds(contentXml(body), QString(), settingsXml(sheets, QStringLiteral("T"))));
        QVERIFY(!readSheet(wb).view.showGridLines && !readSheet(wb).view.showHeadings);
        QVERIFY(readSheet(wb, 1).view.showGridLines && readSheet(wb, 1).view.showHeadings);
        // (a file with the view's settings only: they are every sheet's)
        Workbook older = open(buildOds(contentXml(body), QString(), settingsXml({}, QStringLiteral("S"), {{QStringLiteral("HasColumnRowHeaders"), QStringLiteral("false")}})));
        QVERIFY(!readSheet(older).view.showHeadings && !readSheet(older, 1).view.showHeadings);
        QVERIFY(readSheet(older).view.showGridLines);
        QByteArray out;
        CopyReport report;
        QString why;
        QVERIFY2(saveOds(wb, &out, &report, &why), qPrintable(why));
        Workbook again;
        QVERIFY2(openBytes(out, QStringLiteral("again.ods"), &again, &why), qPrintable(why));
        QVERIFY(!readSheet(again).view.showGridLines && !readSheet(again).view.showHeadings);
        QVERIFY(readSheet(again, 1).view.showGridLines && readSheet(again, 1).view.showHeadings);
    }

    // Precision as displayed: table:precision-as-shown of the calculation settings is read and written again.
    void precisionAsShownIsReadAndWrittenAgain()
    {
        const QString body = table(QStringLiteral("S"), row(floatCell(1.005)));
        Workbook shown = open(buildOds(contentXml(body, QString(), QStringLiteral("<table:calculation-settings table:precision-as-shown=\"true\"/>"))));
        QVERIFY(shown.info().precisionAsShown);
        Workbook plain = open(buildOds(contentXml(body, QString(), QStringLiteral("<table:calculation-settings table:precision-as-shown=\"false\"/>"))));
        QVERIFY(!plain.info().precisionAsShown);
        QVERIFY(!open(buildOds(contentXml(body))).info().precisionAsShown);
        QByteArray out;
        CopyReport report;
        QString why;
        QVERIFY2(saveOds(shown, &out, &report, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(out, parts));
        QVERIFY(parts.value(QStringLiteral("content.xml")).contains("table:precision-as-shown=\"true\""));
        Workbook again;
        QVERIFY2(openBytes(out, QStringLiteral("again.ods"), &again, &why), qPrintable(why));
        QVERIFY(again.info().precisionAsShown);
        QByteArray outPlain;
        QVERIFY2(saveOds(plain, &outPlain, &report, &why), qPrintable(why));
        QMap<QString, QByteArray> plainParts;
        QVERIFY(jp::readZip(outPlain, plainParts));
        QVERIFY(!plainParts.value(QStringLiteral("content.xml")).contains("precision-as-shown"));
    }

    // Named ranges and named expressions of the workbook and of a sheet.
    void namedRangesAreDefinedNames()
    {
        const QString names = QStringLiteral("<table:named-expressions><table:named-range table:name=\"Prices\" table:base-cell-address=\"$S.$A$1\" table:cell-range-address=\"$S.$A$1:.$A$9\"/>"
                                             "<table:named-expression table:name=\"Tax\" table:base-cell-address=\"$S.$A$1\" table:expression=\"[$S.$B$1]*2\"/></table:named-expressions>");
        const QString local = QStringLiteral("<table:named-expressions><table:named-range table:name=\"Local\" table:base-cell-address=\"$S.$A$1\" table:cell-range-address=\"$S.$C$3\"/></table:named-expressions>");
        Workbook wb = open(simple(table(QStringLiteral("S"), row(floatCell(1)) + local) + table(QStringLiteral("T"), row(floatCell(1))) + names));
        QCOMPARE(wb.info().definedNames.size(), 3);
        QCOMPARE(wb.info().definedNames[0].name, QStringLiteral("Local"));
        QCOMPARE(wb.info().definedNames[0].localSheet, 0);
        QCOMPARE(wb.info().definedNames[0].ref, QStringLiteral("S!$C$3"));
        QCOMPARE(wb.info().definedNames[1].name, QStringLiteral("Prices"));
        QCOMPARE(wb.info().definedNames[1].localSheet, -1);
        QCOMPARE(wb.info().definedNames[1].ref, QStringLiteral("S!$A$1:$A$9"));
        QCOMPARE(wb.info().definedNames[2].name, QStringLiteral("Tax"));
        QCOMPARE(wb.info().definedNames[2].ref, QStringLiteral("S!$B$1*2"));
    }

    // What is not read is said: charts, form controls and freehand shapes, pivot tables, and macros (conditional formats and data validation are read).
    void whatIsNotReadIsSaid()
    {
        const QString inside = QStringLiteral("<draw:frame><draw:image xlink:href=\"Pictures/a.png\"/></draw:frame><draw:frame><draw:object xlink:href=\"./Object 1\"/></draw:frame><draw:control draw:control=\"c1\"/>"
                                              "<office:annotation><text:p>note</text:p></office:annotation>");
        const QString tables = table(QStringLiteral("S"), columns(1) + row(cell(QString(), inside)) + QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"p\"/></table:data-pilot-tables>")
                                                              + QStringLiteral("<table:content-validations><table:content-validation table:name=\"v\"/></table:content-validations>")
                                                              + QStringLiteral("<calcext:conditional-formats><calcext:conditional-format/></calcext:conditional-formats>"));
        QMap<QString, QByteArray> extra;
        extra[QStringLiteral("Basic/script-lc.xml")] = "<x/>";
        Workbook wb = open(buildOds(contentXml(tables), QString(), QByteArray(), extra));
        const QStringList skipped = wb.skippedFeatures();
        for (const char *what : {"charts", "form controls, freehand shapes, and callouts", "macros"})
            QVERIFY2(skipped.contains(QString::fromLatin1(what)), what);
        QVERIFY(skipped.join(QLatin1Char('|')).contains(QLatin1String("the setup of the pivot table in the file")));   // (counted: tests/sheet/tst_sheet_odspivot.cpp)
        QVERIFY(!skipped.contains(QStringLiteral("conditional formats")));   // (the formats of the newer form are read)
        QVERIFY(!skipped.contains(QStringLiteral("comments")));   // (notes are read)
        QVERIFY(!skipped.contains(QStringLiteral("data validation")));   // (rules are read)
        Workbook none = open(simple(table(QStringLiteral("S"), row(floatCell(1)))));
        QVERIFY(none.skippedFeatures().isEmpty());
    }

    // A piece of XML as large as 11 MB in one attribute (a consolidation of ranges, as a document of the test suite of the other program has) is no reason to refuse the document.
    void aLongAttributeOutsideTheCellsIsNoHarm()
    {
        QString addresses;
        for (int i = 0; i < 400000; ++i) addresses += QStringLiteral("$S.A1:.A2 ");
        const QString tail = QStringLiteral("<table:consolidation table:function=\"sum\" table:source-cell-range-addresses=\"") + addresses + QStringLiteral("\" table:target-cell-address=\"$S.A1\"/>");
        Workbook wb = open(simple(table(QStringLiteral("S"), row(floatCell(1))) + tail));
        QVERIFY(wb.isConverted());
        QCOMPARE(shown(wb, readSheet(wb), QStringLiteral("A1")), QStringLiteral("n:1"));
    }

    // The flat XML form is the same document in one piece.
    void aFlatDocumentIsRead()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"ce1\" style:family=\"table-cell\"><style:text-properties fo:font-weight=\"bold\"/></style:style>");
        const QByteArray flat = buildFods(table(QStringLiteral("Flat"), columns(2) + row(floatCell(1, QStringLiteral("table:style-name=\"ce1\"")) + stringCell(QStringLiteral("é")))), styles);
        Workbook wb;
        QString why;
        QVERIFY2(openBytes(flat, QStringLiteral("book.fods"), &wb, &why), qPrintable(why));
        QVERIFY(wb.isConverted());
        QCOMPARE(wb.convertedKind(), QStringLiteral(".fods"));
        const Sheet s = readSheet(wb);
        QCOMPARE(wb.info().sheets[0].name, QStringLiteral("Flat"));
        QCOMPARE(shown(wb, s, QStringLiteral("A1")), QStringLiteral("n:1"));
        QCOMPARE(shown(wb, s, QStringLiteral("B1")), QStringLiteral("i:é"));
        QVERIFY(wb.styles().font(wb.styles().format(at(s, QStringLiteral("A1"))->style).font).bold);
    }

    // The prefixes in a file are its own choice: the namespaces are what count.
    void anyPrefixIsRead()
    {
        const QByteArray content =
            "<?xml version=\"1.0\"?><o:document-content xmlns:o=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:t=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "xmlns:x=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\"><o:body><o:spreadsheet><t:table t:name=\"P\"><t:table-column/><t:table-row><t:table-cell o:value-type=\"string\"><x:p>prefixed</x:p></t:table-cell>"
            "</t:table-row></t:table></o:spreadsheet></o:body></o:document-content>";
        Workbook wb = open(buildOds(content));
        QCOMPARE(wb.info().sheets[0].name, QStringLiteral("P"));
        QCOMPARE(shown(wb, readSheet(wb), QStringLiteral("A1")), QStringLiteral("i:prefixed"));
    }

    // A table inside a drawing in a cell (a chart's data) is not a sheet.
    void aTableInsideADrawingIsNotASheet()
    {
        const QString nested = QStringLiteral("<draw:frame><draw:object><table:table table:name=\"chart-data\"><table:table-row><table:table-cell office:value-type=\"float\" office:value=\"99\"/></table:table-row></table:table></draw:object></draw:frame>");
        Workbook wb = open(simple(table(QStringLiteral("Real"), columns(2) + row(cell(QString(), nested) + floatCell(1)))));
        QCOMPARE(wb.info().sheets.size(), 1);
        const Sheet s = readSheet(wb);
        QCOMPARE(shown(wb, s, QStringLiteral("B1")), QStringLiteral("n:1"));
        QCOMPARE(s.cells.cellCount(), qint64(1));
    }

    // The first rows of a sheet are read at once, and the sheet says it was cut short.
    void theFirstScreenStopsEarly()
    {
        QString rows;
        for (int i = 0; i < 50; ++i) rows += row(floatCell(i));
        Workbook wb = open(simple(table(QStringLiteral("S"), columns(1) + rows)));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s, nullptr, 9));
        QVERIFY(s.partial);
        QCOMPARE(s.cells.cellCount(), qint64(10));
        QVERIFY(wb.readSheet(0, &s, nullptr, -1, 4));
        QVERIFY(s.partial);
        QCOMPARE(s.cells.cellCount(), qint64(4));
        QVERIFY(wb.readSheet(0, &s));
        QVERIFY(!s.partial);
        QCOMPARE(s.cells.cellCount(), qint64(50));
    }

    // What is refused is told in words: a password, other kinds of documents, a package with no sheets, bytes that are no package.
    void whatIsRefusedIsExplained()
    {
        const QByteArray encrypted = "<?xml version=\"1.0\"?><manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\"><manifest:file-entry manifest:full-path=\"content.xml\">"
                                     "<manifest:encryption-data manifest:checksum-type=\"SHA1\"/></manifest:file-entry></manifest:manifest>";
        bool ok = true;
        QString why;
        open(buildOds(contentXml(table(QStringLiteral("S"), row(floatCell(1)))), QString(), QByteArray(), {}, QStringLiteral("application/vnd.oasis.opendocument.spreadsheet"), encrypted), &ok, &why);
        QVERIFY(!ok);
        QVERIFY2(why.contains(QLatin1String("password")), qPrintable(why));
        open(buildOds(contentXml(table(QStringLiteral("S"), row(floatCell(1)))), QString(), QByteArray(), {}, QStringLiteral("application/vnd.oasis.opendocument.text")), &ok, &why);
        QVERIFY(!ok);
        QVERIFY2(why.contains(QLatin1String("text document")), qPrintable(why));
        open(buildOds(contentXml(table(QStringLiteral("S"), row(floatCell(1)))), QString(), QByteArray(), {}, QStringLiteral("application/vnd.sun.xml.calc")), &ok, &why);
        QVERIFY(!ok);
        QVERIFY2(why.contains(QLatin1String(".sxc")), qPrintable(why));
        open(buildOds(contentXml(table(QStringLiteral("S"), row(floatCell(1)))), QString(), QByteArray(), {}, QStringLiteral("application/vnd.sun.xml.calc"), encrypted), &ok, &why);
        QVERIFY(!ok);
        QVERIFY2(why.contains(QLatin1String("password")), qPrintable(why));   // (a password first)
        open(buildOds(contentXml(table(QStringLiteral("S"), row(floatCell(1)))), QString(), QByteArray(), {}, QStringLiteral("application/vnd.oasis.opendocument.presentation")), &ok, &why);
        QVERIFY(!ok);
        QVERIFY2(why.contains(QLatin1String("presentation")), qPrintable(why));
        open(buildOds(contentXml(QString())), &ok, &why);   // (no sheets)
        QVERIFY(!ok);
        QVERIFY(!why.isEmpty());
        open(QByteArray("this is not a zip at all"), &ok, &why);
        QVERIFY(!ok);
        // a package of the other kind that happens to have a content.xml is that kind (it has [Content_Types].xml)
        jp::ZipWriter zip;
        zip.add(QStringLiteral("content.xml"), QByteArray("<x/>"));
        zip.add(QStringLiteral("[Content_Types].xml"), QByteArray("<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\"/>"));
        QVERIFY(!looksLikeOpenDocumentZip(zip.finish()));
    }

    // A document read as an ODS is saved as the .xlsx the other readers write: written from the model and read back, its cells, formulas, formats, merged cells, widths, names, and
    // panes are as they were.
    void aConvertedWorkbookIsWrittenAsXlsx()
    {
        const QString styles = QStringLiteral("<number:percentage-style style:name=\"P1\"><number:number number:decimal-places=\"1\" number:min-integer-digits=\"1\"/><number:text>%</number:text></number:percentage-style>"
                                              "<style:style style:name=\"ce1\" style:family=\"table-cell\" style:data-style-name=\"P1\"><style:text-properties fo:font-weight=\"bold\"/></style:style>"
                                              "<style:style style:name=\"co1\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"1.5in\"/></style:style>");
        const QString r1 = row(floatCell(0.25, QStringLiteral("table:style-name=\"ce1\"")) + stringCell(QStringLiteral("text")) + cell(QStringLiteral("table:formula=\"of:=[.A1]*2\" office:value-type=\"float\" office:value=\"0.5\"")));
        const QString r2 = row(stringCell(QStringLiteral("merged"), QStringLiteral("table:number-columns-spanned=\"2\"")) + QStringLiteral("<table:covered-table-cell/>"));
        const QString names = QStringLiteral("<table:named-expressions><table:named-range table:name=\"R\" table:base-cell-address=\"$S.$A$1\" table:cell-range-address=\"$S.$A$1:.$B$1\"/></table:named-expressions>");
        Workbook ods = open(simple(table(QStringLiteral("S"), QStringLiteral("<table:table-column table:style-name=\"co1\" table:number-columns-repeated=\"3\"/>") + r1 + r2) + names, styles));
        QVERIFY(ods.isConverted());
        QByteArray xlsx;
        QString why;
        QVERIFY2(writeBaseXlsx(ods, &xlsx, &why), qPrintable(why));
        Workbook back;
        QVERIFY2(openBytes(xlsx, QStringLiteral("back.xlsx"), &back, &why), qPrintable(why));
        QVERIFY(!back.isConverted());
        const Sheet a = readSheet(ods), b = readSheet(back);
        QCOMPARE(b.cells.cellCount(), a.cells.cellCount());
        QCOMPARE(shown(back, b, QStringLiteral("A1")), QStringLiteral("n:0.25"));
        QCOMPARE(shown(ods, a, QStringLiteral("B1")), QStringLiteral("i:text"));
        QCOMPARE(shown(back, b, QStringLiteral("B1")), QStringLiteral("i:text"));
        QCOMPARE(formulaOf(b, QStringLiteral("C1")), QStringLiteral("A1*2"));
        QCOMPARE(shown(back, b, QStringLiteral("C1")), QStringLiteral("n:0.5"));
        QCOMPARE(back.styles().formatCode(at(b, QStringLiteral("A1"))->style), QStringLiteral("0.0%"));
        QVERIFY(back.styles().font(back.styles().format(at(b, QStringLiteral("A1"))->style).font).bold);
        QCOMPARE(b.merges.size(), 1);
        QVERIFY(qAbs(b.format.defaultColWidth - 144.0 / 7.0) < 0.1);   // (the three columns share a width, which is the sheet's)
        QCOMPARE(back.info().definedNames.size(), 1);
        QCOMPARE(back.info().definedNames[0].ref, QStringLiteral("S!$A$1:$B$1"));
    }

    // An .xlsx workbook with these document properties (the three property parts, related to the package as a program that wrote them does).
    static QByteArray xlsxWithProperties(const PackageProps &props)
    {
        QMap<QString, QByteArray> parts;
        jp::readZip(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))}), parts);
        parts[QStringLiteral("docProps/core.xml")] = writeCoreProps(QByteArray(), props);
        parts[QStringLiteral("docProps/app.xml")] = writeAppProps(QByteArray(), props);
        parts[QStringLiteral("docProps/custom.xml")] = writeCustomProps(QByteArray(), props);
        parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", QByteArray("<Override PartName=\"/docProps/core.xml\" ContentType=\"") + kCorePartType + "\"/><Override PartName=\"/docProps/app.xml\" ContentType=\""
                                                                              + kAppPartType + "\"/><Override PartName=\"/docProps/custom.xml\" ContentType=\"" + kCustomPartType + "\"/></Types>");
        parts[QStringLiteral("_rels/.rels")].replace("</Relationships>", QByteArray("<Relationship Id=\"rIdP1\" Type=\"") + kCoreRelationship + "\" Target=\"docProps/core.xml\"/><Relationship Id=\"rIdP2\" Type=\"" + kAppRelationship
                                                                          + "\" Target=\"docProps/app.xml\"/><Relationship Id=\"rIdP3\" Type=\"" + kCustomRelationship + "\" Target=\"docProps/custom.xml\"/></Relationships>");
        jp::ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        return z.finish();
    }
    static PackageProps someProperties()
    {
        PackageProps p;
        p.title = QStringLiteral("Q3 <budget> & \"plan\"");
        p.subject = QStringLiteral("Sales & costs");
        p.creator = QStringLiteral("Ada <ada@example.org>");
        p.lastModifiedBy = QStringLiteral("Grace");
        p.keywords = QStringLiteral("a, b & c");
        p.comments = QStringLiteral("Line one\nLine two ]]> done");
        p.revision = QStringLiteral("7");
        p.created = QDateTime(QDate(2024, 3, 5), QTime(10, 20, 30), QTimeZone::UTC);
        p.modified = QDateTime(QDate(2025, 6, 7), QTime(8, 9, 10), QTimeZone::UTC);
        p.printed = QDateTime(QDate(2025, 6, 8), QTime(1, 2, 3), QTimeZone::UTC);
        p.totalMinutes = 135;
        p.pages = 3;
        p.words = 42;
        auto custom = [&](const char *name, const char *type, const QString &value) {
            CustomProperty c;
            c.name = QString::fromLatin1(name);
            c.type = QString::fromLatin1(type);
            c.value = value;
            p.custom.push_back(c);
        };
        custom("Project <X>", "lpwstr", QStringLiteral("a & b < c > \"d\""));
        custom("Count", "i4", QStringLiteral("12"));
        custom("Ratio", "r8", QStringLiteral("2.5"));
        custom("Reviewed", "bool", QStringLiteral("true"));
        custom("Due", "filetime", QStringLiteral("2026-01-02T03:04:05Z"));
        return p;
    }
    static void compareStandard(const PackageProps &got, const PackageProps &want)
    {
        QCOMPARE(got.title, want.title);
        QCOMPARE(got.subject, want.subject);
        QCOMPARE(got.creator, want.creator);
        QCOMPARE(got.lastModifiedBy, want.lastModifiedBy);
        QCOMPARE(got.keywords, want.keywords);
        QCOMPARE(got.comments, want.comments);
        QCOMPARE(got.revision, want.revision);
        QCOMPARE(got.created, want.created);
        QCOMPARE(got.modified, want.modified);
        QCOMPARE(got.printed, want.printed);
        QCOMPARE(got.totalMinutes, want.totalMinutes);
        QCOMPARE(got.pages, want.pages);
        QCOMPARE(got.words, want.words);
        QCOMPARE(got.custom.size(), want.custom.size());
        for (int i = 0; i < want.custom.size(); ++i) {
            QCOMPARE(got.custom[i].name, want.custom[i].name);
            QCOMPARE(got.custom[i].type, want.custom[i].type);
            QCOMPARE(got.custom[i].value, want.custom[i].value);
        }
    }

    // A copy saved as .ods holds the workbook's document properties (listed in the manifest, characters that need escaping escaped), and they come back through the reader and through an .xlsx saved
    // from the .ods copy: nothing the file holds is lost.
    void documentPropertiesGoThroughAnOdsCopyAndBack()
    {
        const PackageProps want = someProperties();
        Package package;
        Workbook wb;
        QString why;
        QVERIFY2(package.readLazy(xlsxWithProperties(want), &why) && wb.open(package, &why), qPrintable(why));
        QByteArray ods;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(ods, parts));
        const QByteArray meta = parts.value(QStringLiteral("meta.xml"));
        QVERIFY2(meta.contains("<dc:title>Q3 &lt;budget&gt; &amp; \"plan\"</dc:title>"), meta.constData());
        QVERIFY2(meta.contains("meta:name=\"Project &lt;X&gt;\" meta:value-type=\"string\">a &amp; b &lt; c &gt; \"d\"</meta:user-defined>"), meta.constData());
        QVERIFY(meta.contains("meta:value-type=\"float\">12<"));
        QVERIFY(meta.contains("meta:value-type=\"boolean\">true<"));
        QVERIFY(meta.contains("meta:value-type=\"date\">2026-01-02T03:04:05<"));
        QVERIFY(parts.value(QStringLiteral("META-INF/manifest.xml")).contains("manifest:full-path=\"meta.xml\""));
        QVERIFY(report.notKept.isEmpty());
        // (the .ods file read again)
        Workbook back = open(ods);
        compareStandard(back.documentProperties(), want);
        // (and saved as an .xlsx)
        QByteArray xlsx;
        QVERIFY2(writeBaseXlsx(back, &xlsx, &why), qPrintable(why));
        Workbook again;
        QVERIFY2(openBytes(xlsx, QStringLiteral("again.xlsx"), &again, &why), qPrintable(why));
        compareStandard(again.documentProperties(), want);
    }

    // A properties value the format has no place for is named in the copy's notes, and what it holds a place for is still written.
    void propertiesWithNoPlaceInOdsAreNamed()
    {
        PackageProps want = someProperties();
        want.category = QStringLiteral("Finance");
        want.company = QStringLiteral("Example Co");
        CustomProperty list;
        list.name = QStringLiteral("Tags");
        list.type = QStringLiteral("vector");
        list.raw = "<property fmtid=\"{D5CDD505-2E9C-101B-9397-08002B2CF9AE}\" pid=\"9\" name=\"Tags\"><vt:vector xmlns:vt=\"http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes\" size=\"1\" baseType=\"lpstr\"><vt:lpstr>x</vt:lpstr></vt:vector></property>";
        want.custom.push_back(list);
        Package package;
        Workbook wb;
        QString why;
        QVERIFY2(package.readLazy(xlsxWithProperties(want), &why) && wb.open(package, &why), qPrintable(why));
        QByteArray ods;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        const QString notes = report.notKept.join(QLatin1Char('\n'));
        QVERIFY2(notes.contains(QStringLiteral("category, company")) && !notes.contains(QStringLiteral("manager")), qPrintable(notes));
        QVERIFY2(notes.contains(QStringLiteral(": 1 left out")), qPrintable(notes));
        want.custom.pop_back();
        compareStandard(open(ods).documentProperties(), want);
    }

    // A document with no meta.xml opens as before, with no properties, and an .xlsx saved from it has none; a meta.xml with more custom properties than are kept keeps the first ones and says so.
    void anOdsWithoutMetaOpensAndOneWithTooManyKeepsSome()
    {
        const QByteArray content = contentXml(table(QStringLiteral("S"), row(stringCell(QStringLiteral("x")))), QString(), QString());
        Workbook plain = open(buildOds(content));
        QVERIFY(plain.documentProperties().title.isEmpty() && plain.documentProperties().custom.isEmpty());
        QByteArray xlsx;
        QString why;
        QVERIFY2(writeBaseXlsx(plain, &xlsx, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(xlsx, parts));
        QVERIFY(!parts.contains(QStringLiteral("docProps/core.xml")) && !parts.contains(QStringLiteral("docProps/custom.xml")));

        QByteArray meta = "<?xml version=\"1.0\"?><office:document-meta xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\"><office:meta>";
        const int many = jp::office::odt::kMostCustomProperties + 5;
        for (int i = 0; i < many; ++i) meta += "<meta:user-defined meta:name=\"p" + QByteArray::number(i) + "\">v</meta:user-defined>";
        meta += "</office:meta></office:document-meta>";
        QMap<QString, QByteArray> extra;
        extra.insert(QStringLiteral("meta.xml"), meta);
        Workbook big = open(buildOds(content, QString(), QByteArray(), extra));
        QCOMPARE(big.documentProperties().custom.size(), qsizetype(jp::office::odt::kMostCustomProperties));
        QVERIFY(big.foreignBook()->changed().join(QLatin1Char('\n')).contains(QStringLiteral(": 5 left out")));
    }

    // An .ods whose meta.xml holds `body` inside office:meta.
    static QByteArray odsWithMeta(const QByteArray &body)
    {
        const QByteArray content = contentXml(table(QStringLiteral("S"), row(stringCell(QStringLiteral("x")))), QString(), QString());
        QMap<QString, QByteArray> extra;
        extra.insert(QStringLiteral("meta.xml"), QByteArray("<?xml version=\"1.0\"?><office:document-meta xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" "
                                                          "xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\"><office:meta>") + body + "</office:meta></office:document-meta>");
        return buildOds(content, QString(), QByteArray(), extra);
    }
    static bool wellFormed(const QByteArray &xml)
    {
        QXmlStreamReader r(xml);
        while (!r.atEnd()) r.readNext();
        return !r.hasError();
    }

    // Characters XML 1.0 has no place for in a property of an .ods file are not written into any part of a copy (.xlsx or .ods), and a name that is only such characters is left out and counted.
    void controlCharactersInOdsPropertiesNeverReachAWrittenPart()
    {
        const QByteArray meta = "<dc:title>a&#1;b&#xFFFF;c</dc:title><meta:keyword>k&#8;1</meta:keyword><meta:user-defined meta:name=\"n&#2;ame\">v&#3;al</meta:user-defined>"
                                "<meta:user-defined meta:name=\"&#4;&#xFFFE;\">gone</meta:user-defined>";
        Workbook wb = open(odsWithMeta(meta));
        QVERIFY(wb.foreignBook()->changed().join(QLatin1Char('\n')).contains(QStringLiteral(": 1 left out")));
        QByteArray xlsx, ods;
        QString why;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        for (const QByteArray &file : {xlsx, ods}) {
            QMap<QString, QByteArray> parts;
            QVERIFY(jp::readZip(file, parts));
            const bool isOds = parts.contains(QStringLiteral("meta.xml"));
            for (const QString &name : isOds ? QStringList{QStringLiteral("meta.xml")} : QStringList{QStringLiteral("docProps/core.xml"), QStringLiteral("docProps/custom.xml")}) {
                QVERIFY2(parts.contains(name), qPrintable(name));
                QVERIFY2(wellFormed(parts.value(name)), qPrintable(name));
            }
        }
        // (and what is kept reads back without them)
        Workbook again;
        QVERIFY2(openBytes(xlsx, QStringLiteral("again.xlsx"), &again, &why), qPrintable(why));
        const PackageProps got = again.documentProperties();
        QCOMPARE(got.title, QStringLiteral("abc"));
        QCOMPARE(got.keywords, QStringLiteral("k1"));
        QCOMPARE(got.custom.size(), 1);
        QCOMPARE(got.custom[0].name, QStringLiteral("name"));
        QCOMPARE(got.custom[0].value, QStringLiteral("val"));
    }

    // A meta.xml is read up to the most a real one holds, and no further; a standard field longer than a custom value may be is not kept.
    void aLargeMetaXmlIsNotReadAndAnOverlongFieldIsNotKept()
    {
        using namespace jp::office::odt;
        const QByteArray small = "<dc:title>kept</dc:title>";
        // (padded with white space after the root, to exactly the bound, and one byte more)
        auto padded = [&](qint64 total) {
            QByteArray meta = odsWithMeta(small);
            QMap<QString, QByteArray> parts;
            jp::readZip(meta, parts);
            QByteArray xml = parts.value(QStringLiteral("meta.xml"));
            xml += QByteArray(int(total - xml.size()), ' ');
            parts[QStringLiteral("meta.xml")] = xml;
            jp::ZipWriter z;
            for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
            return z.finish();
        };
        QCOMPARE(open(padded(kMaxMetaBytes)).documentProperties().title, QStringLiteral("kept"));
        QVERIFY(open(padded(kMaxMetaBytes + 1)).documentProperties().title.isEmpty());

        const QString longest(kLongestPropertyValue, QLatin1Char('a'));
        QByteArray body = "<dc:title>" + longest.toUtf8() + "</dc:title><dc:subject>" + longest.toUtf8() + "a</dc:subject><meta:initial-creator>" + longest.toUtf8() + "a</meta:initial-creator>";
        body += "<meta:keyword>" + longest.left(kLongestPropertyValue - 10).toUtf8() + "</meta:keyword><meta:keyword>0123456789 and more</meta:keyword>";
        const PackageProps got = open(odsWithMeta(body)).documentProperties();
        QCOMPARE(got.title.size(), qsizetype(kLongestPropertyValue));
        QVERIFY(got.subject.isEmpty() && got.creator.isEmpty());
        QCOMPARE(got.keywords.size(), qsizetype(kLongestPropertyValue - 10));
    }

    // A meta.xml that is too large, does not parse, or holds a standard property too long to keep is told to the person in the notes of the open; one that reads whole says nothing.
    void anUnreadableMetaXmlIsNamedInTheNotes()
    {
        const QString note = QStringLiteral("document properties that could not be read");
        auto notes = [](const QByteArray &ods) { return open(ods).foreignBook()->changed().join(QLatin1Char('\n')); };
        QVERIFY(!notes(odsWithMeta("<dc:title>fine</dc:title>")).contains(note));
        // (too large)
        const QByteArray big = odsWithMeta("<dc:title>x</dc:title><dc:description>" + QByteArray(int(jp::office::odt::kMaxMetaBytes) + 1, 'a') + "</dc:description>");
        QVERIFY2(notes(big).contains(note), qPrintable(notes(big)));
        // (not XML)
        QMap<QString, QByteArray> extra;
        extra.insert(QStringLiteral("meta.xml"), "<office:document-meta><office:meta><dc:title>cut off");
        const QByteArray broken = buildOds(contentXml(table(QStringLiteral("S"), row(stringCell(QStringLiteral("x")))), QString(), QString()), QString(), QByteArray(), extra);
        QVERIFY2(notes(broken).contains(note), qPrintable(notes(broken)));
        QVERIFY(open(broken).documentProperties().title.isEmpty());
        // (a title too long)
        const QByteArray longTitle = odsWithMeta("<dc:title>" + QByteArray(jp::office::odt::kLongestPropertyValue + 1, 'a') + "</dc:title>");
        QVERIFY2(notes(longTitle).contains(note), qPrintable(notes(longTitle)));
    }

    // A flat .fods document with `meta` (the text of an office:meta element, or none) placed first among the children of its root, where the format has it.
    static QByteArray fodsWithMeta(const QByteArray &meta)
    {
        QByteArray flat = buildFods(table(QStringLiteral("S"), row(stringCell(QStringLiteral("x")))));
        const int at = flat.indexOf("<office:styles>");
        flat.insert(at, meta);
        return flat;
    }
    static QByteArray metaElement(const QByteArray &inside) { return "<office:meta xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\">" + inside + "</office:meta>"; }
    static Workbook openFods(const QByteArray &fods)
    {
        Workbook wb;
        QString why;
        if (!openBytes(fods, QStringLiteral("book.fods"), &wb, &why)) qWarning("%s", qPrintable(why));
        return wb;
    }

    // The properties in the office:meta of a flat .fods document are read as those of an .ods part are, and go through a copy saved as .ods and as .xlsx.
    void documentPropertiesOfAFlatDocumentAreRead()
    {
        const PackageProps want = someProperties();
        int leftOut = 0;
        const QByteArray inside = jp::office::odt::metaElementsXml(want) + jp::office::odt::userDefinedXml(want.custom, &leftOut);
        QCOMPARE(leftOut, 0);
        Workbook wb = openFods(fodsWithMeta(metaElement(inside)));
        QCOMPARE(wb.foreignBook()->kind(), QStringLiteral(".fods"));
        compareStandard(wb.documentProperties(), want);
        QVERIFY(!wb.foreignBook()->changed().join(QLatin1Char('\n')).contains(QStringLiteral("document properties")));
        QByteArray ods, xlsx;
        CopyReport report;
        QString why;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        compareStandard(open(ods).documentProperties(), want);
        QVERIFY2(writeBaseXlsx(wb, &xlsx, &why), qPrintable(why));
        Workbook again;
        QVERIFY2(openBytes(xlsx, QStringLiteral("again.xlsx"), &again, &why), qPrintable(why));
        compareStandard(again.documentProperties(), want);
        // (a flat document with none holds none)
        QVERIFY(openFods(fodsWithMeta(QByteArray())).documentProperties().title.isEmpty());
    }

    // An office:meta that is too large, or holds a field too long to keep, in a flat document is told to the person as an .ods part is, and the sheets still open; the same bound and the same limits.
    void anUnreadableFlatMetaIsNamedAndTheSheetsOpen()
    {
        using namespace jp::office::odt;
        const QString note = QStringLiteral("document properties that could not be read");
        auto notes = [](const Workbook &wb) { return wb.foreignBook()->changed().join(QLatin1Char('\n')); };
        const QByteArray title = "<dc:title>kept</dc:title>";
        // (as large as may be read: read; one byte more: not)
        const qsizetype fixed = metaElement(title + "<!---->").size();
        QByteArray atBound = metaElement(title + "<!--" + QByteArray(int(kMaxMetaBytes - fixed), 'a') + "-->");
        QCOMPARE(qint64(atBound.size()), kMaxMetaBytes);
        Workbook ok = openFods(fodsWithMeta(atBound));
        QCOMPARE(ok.documentProperties().title, QStringLiteral("kept"));
        QVERIFY(!notes(ok).contains(note));
        Workbook big = openFods(fodsWithMeta(metaElement(title + "<!--" + QByteArray(int(kMaxMetaBytes - fixed + 1), 'a') + "-->")));
        QVERIFY(big.documentProperties().title.isEmpty());
        QVERIFY2(notes(big).contains(note), qPrintable(notes(big)));
        QCOMPARE(big.info().sheets.size(), qsizetype(1));
        // (a standard field too long to keep)
        Workbook longTitle = openFods(fodsWithMeta(metaElement("<dc:title>" + QByteArray(kLongestPropertyValue + 1, 'a') + "</dc:title>")));
        QVERIFY2(notes(longTitle).contains(note), qPrintable(notes(longTitle)));
        QCOMPARE(longTitle.info().sheets.size(), qsizetype(1));
    }

    // The date of a property is read in every form: with and without seconds, with a part of a second, a date alone, with Z or a zone, and with no zone (taken as UTC).
    void propertyDatesInEveryForm()
    {
        const struct { const char *text; const char *want; } forms[] = {
            {"2024-01-02T03:04:05", "2024-01-02T03:04:05"},     {"2024-01-02T03:04", "2024-01-02T03:04:00"},
            {"2024-01-02T03:04:05.678", "2024-01-02T03:04:05"}, {"2024-01-02", "2024-01-02T00:00:00"},
            {"2024-01-02T03:04:05Z", "2024-01-02T03:04:05"},    {"2024-01-02T03:04:05+02:00", "2024-01-02T01:04:05"},
        };
        for (const auto &f : forms) {
            const QByteArray inside = QByteArray("<meta:creation-date>") + f.text + "</meta:creation-date>";
            const QDateTime want = QDateTime::fromString(QString::fromLatin1(f.want) + QLatin1Char('Z'), Qt::ISODate);
            QCOMPARE(openFods(fodsWithMeta(metaElement(inside))).documentProperties().created, want);
            QCOMPARE(open(odsWithMeta(inside)).documentProperties().created, want);
        }
    }

    // The properties of a flat document are read when its prefixes are declared on the root only (as other programs write it), and a root start tag past the bound leaves them out with the
    // notice while the sheets still open.
    void flatPropertiesWithPrefixesOnTheRootOnly()
    {
        using namespace jp::office::odt;
        const QString note = QStringLiteral("document properties that could not be read");
        const QByteArray plain = "<office:meta><dc:title>root only</dc:title><meta:initial-creator>Ann</meta:initial-creator></office:meta>";
        // (every prefix the properties use is declared on the root, and nowhere else)
        auto rootOnly = [&]() {
            QByteArray flat = fodsWithMeta(plain);
            if (!flat.contains("xmlns:meta=")) flat.insert(flat.indexOf("<office:document ") + int(qstrlen("<office:document")), " xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\"");
            return flat;
        };
        Workbook wb = openFods(rootOnly());
        QCOMPARE(wb.documentProperties().title, QStringLiteral("root only"));
        QCOMPARE(wb.documentProperties().creator, QStringLiteral("Ann"));
        // (a root start tag at the bound is read, one byte more is not)
        auto withRoot = [&](qint64 size) {
            QByteArray flat = rootOnly();
            const int rootAt = flat.indexOf("<office:document");
            const int at = flat.indexOf('>', rootAt);   // (the attribute goes last in the tag, after the type of document the first bytes tell)
            const qsizetype before = at - rootAt + 1;
            const QByteArray open = " xmlns:pad=\"";
            flat.insert(at, open + QByteArray(int(size - before - open.size() - 1), 'a') + "\"");
            return flat;
        };
        QCOMPARE(xmlscanRootSize(withRoot(kMaxRootTagBytes)), kMaxRootTagBytes);
        Workbook atBound = openFods(withRoot(kMaxRootTagBytes));
        QCOMPARE(atBound.documentProperties().title, QStringLiteral("root only"));
        QVERIFY(!atBound.foreignBook()->changed().join(QLatin1Char('\n')).contains(note));
        Workbook big = openFods(withRoot(kMaxRootTagBytes + 1));
        QVERIFY(big.documentProperties().title.isEmpty());
        QVERIFY2(big.foreignBook()->changed().join(QLatin1Char('\n')).contains(note), qPrintable(big.foreignBook()->changed().join(QLatin1Char('\n'))));
        QCOMPARE(big.info().sheets.size(), qsizetype(1));
    }
    static qint64 xmlscanRootSize(const QByteArray &file)
    {
        jp::office::sheet::xmlscan::Tag root;
        return jp::office::sheet::xmlscan::nextTag(file, 0, &root) ? root.end - root.start : -1;
    }

    // How many times a part is in the file's directory, in its list of types, and in the package's relationships (each must be once for a part that is there, and never for one that is not).
    static void expectPartOnce(const QByteArray &file, const QString &name, int times)
    {
        QVector<jp::ZipEntry> directory;
        QVERIFY(jp::readZipDirectory(file, &directory));
        int entries = 0;
        for (const jp::ZipEntry &e : directory) entries += e.name == name;
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(file, parts));
        QCOMPARE(entries, times);
        QCOMPARE(parts.value(QStringLiteral("[Content_Types].xml")).count("PartName=\"/" + name.toUtf8() + "\""), times);
        QCOMPARE(parts.value(QStringLiteral("_rels/.rels")).count("Target=\"" + name.toUtf8() + "\""), times);
    }

    // The save the program makes (with the properties the Info page sets) of a workbook from an .ods file, and of an .xlsx that has the property parts already, has each of the core, extended, and
    // custom parts once, each listed once in the types and the relationships; a workbook that holds no properties and is saved with none set gets none of them (as before properties were read).
    void savingWithPropertiesWritesEachPartOnce()
    {
        PackageProps set = someProperties();
        set.title = QStringLiteral("Changed title");
        SaveChanges changes;
        changes.setProperties = true;
        changes.properties = set;
        const QStringList names = {QStringLiteral("docProps/core.xml"), QStringLiteral("docProps/app.xml"), QStringLiteral("docProps/custom.xml")};
        QString why;

        // (from an .ods file that holds properties)
        QByteArray body;
        body = "<dc:title>From the file</dc:title><meta:document-statistic meta:page-count=\"2\"/><meta:user-defined meta:name=\"Team\">Blue</meta:user-defined>";
        Workbook fromOds = open(odsWithMeta(body));
        QByteArray saved;
        QVERIFY2(saveXlsx(fromOds, changes, &saved, &why), qPrintable(why));
        for (const QString &name : names) expectPartOnce(saved, name, 1);
        Workbook again;
        QVERIFY2(openBytes(saved, QStringLiteral("again.xlsx"), &again, &why), qPrintable(why));
        compareStandard(again.documentProperties(), set);
        // (and with no change to the properties: what the file held is written, once)
        QByteArray plainSave;
        QVERIFY2(saveXlsx(fromOds, SaveChanges(), &plainSave, &why), qPrintable(why));
        expectPartOnce(plainSave, QStringLiteral("docProps/core.xml"), 1);
        expectPartOnce(plainSave, QStringLiteral("docProps/app.xml"), 1);
        expectPartOnce(plainSave, QStringLiteral("docProps/custom.xml"), 1);

        // (from an .xlsx that has them)
        Package package;
        Workbook fromXlsx;
        QVERIFY2(package.readLazy(xlsxWithProperties(someProperties()), &why) && fromXlsx.open(package, &why), qPrintable(why));
        QByteArray resaved;
        QVERIFY2(saveXlsx(fromXlsx, changes, &resaved, &why), qPrintable(why));
        for (const QString &name : names) expectPartOnce(resaved, name, 1);

        // (a workbook with no properties, saved with none set)
        Workbook none = open(simple(table(QStringLiteral("S"), row(stringCell(QStringLiteral("x"))))));
        QByteArray bare;
        QVERIFY2(saveXlsx(none, SaveChanges(), &bare, &why), qPrintable(why));
        for (const QString &name : names) expectPartOnce(bare, name, 0);
    }

    // The editing duration keeps its seconds (and reads days), through a copy saved as .ods.
    void theEditingDurationKeepsItsSeconds()
    {
        auto minutes = [](const char *span, int *seconds) {
            const PackageProps p = open(odsWithMeta(QByteArray("<meta:editing-duration>") + span + "</meta:editing-duration>")).documentProperties();
            *seconds = p.editingSeconds;
            return p.totalMinutes;
        };
        int seconds = -1;
        QCOMPARE(minutes("PT1H2M45S", &seconds), qint64(62));
        QCOMPARE(seconds, 45);
        QCOMPARE(minutes("P1DT2H", &seconds), qint64(26 * 60));
        QCOMPARE(minutes("PT45.9S", &seconds), qint64(0));
        QCOMPARE(seconds, 45);
        QCOMPARE(minutes("PT", &seconds), qint64(-1));
        Workbook wb = open(odsWithMeta("<meta:editing-duration>PT1H2M45S</meta:editing-duration>"));
        QByteArray ods;
        QString why;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(ods, parts));
        QVERIFY2(parts.value(QStringLiteral("meta.xml")).contains("<meta:editing-duration>PT1H2M45S</meta:editing-duration>"), parts.value(QStringLiteral("meta.xml")).constData());
    }

    // A custom property name used twice keeps the first value and counts the rest as left out.
    void aRepeatedCustomPropertyNameKeepsTheFirst()
    {
        Workbook wb = open(odsWithMeta("<meta:user-defined meta:name=\"Team\">Blue</meta:user-defined><meta:user-defined meta:name=\"Other\">x</meta:user-defined>"
                                       "<meta:user-defined meta:name=\"Team\">Red</meta:user-defined>"));
        const PackageProps got = wb.documentProperties();
        QCOMPARE(got.custom.size(), 2);
        QCOMPARE(got.custom[0].value, QStringLiteral("Blue"));
        QVERIFY(wb.foreignBook()->changed().join(QLatin1Char('\n')).contains(QStringLiteral(": 1 left out")));
    }

    // A tab or a line break in a custom property's name comes back the same from an .ods copy and from an .xlsx saved from it.
    void aCustomPropertyNameWithATabAndALineBreakRoundTrips()
    {
        const QString name = QStringLiteral("Line\none\ttab\rend");
        Workbook wb = open(odsWithMeta("<meta:user-defined meta:name=\"Line&#10;one&#9;tab&#13;end\">v</meta:user-defined>"));
        QCOMPARE(wb.documentProperties().custom.value(0).name, name);
        QByteArray ods, xlsx;
        QString why;
        CopyReport report;
        QVERIFY2(saveOds(wb, &ods, &report, &why), qPrintable(why));
        QCOMPARE(open(ods).documentProperties().custom.value(0).name, name);
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        Workbook again;
        QVERIFY2(openBytes(xlsx, QStringLiteral("again.xlsx"), &again, &why), qPrintable(why));
        QCOMPARE(again.documentProperties().custom.value(0).name, name);
    }

    // Form controls (13.2 to 13.5 and 10.3.13): a check box and a button are read with the place and size their shape gives, the label, the linked cell, and the checked state; the button's
    // event listener (a macro) is not kept and is named; a workbook with no controls has none; the controls are kept in the .xlsx a save makes, and are shown from the window's package.
    void aCheckBoxAndAButtonAreReadAndKept()
    {
        const QString button = QStringLiteral("<form:button xml:id=\"b1\" form:name=\"Go\" form:label=\"Run it\" form:button-type=\"push\"><office:event-listeners><script:event-listener "
                                              "script:language=\"ooo:script\" script:event-name=\"form:performaction\" xlink:href=\"macro:///Std.M.Go()\" xlink:type=\"simple\"/></office:event-listeners></form:button>");
        const QString box = QStringLiteral("<form:checkbox xml:id=\"k1\" form:name=\"Agree\" form:label=\"I agree\" form:linked-cell=\"$S.$B$2\" form:current-state=\"checked\"/>");
        Workbook wb = open(controlBook(button + box, controlShape(QStringLiteral("b1")) + controlShape(QStringLiteral("k1"), QStringLiteral("svg:x=\"3cm\" svg:y=\"1cm\" svg:width=\"4cm\" svg:height=\"0.5cm\""))));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.importedControls.size(), 2);
        const FormControl &b = s.importedControls[0], &k = s.importedControls[1];
        QCOMPARE(int(b.kind), int(ControlKind::Button));
        QCOMPARE(b.text, QStringLiteral("Run it"));
        QVERIFY(b.macro.isEmpty());
        QVERIFY(qAbs(b.place.left() - 72.0 / 2.54) < 0.01 && qAbs(b.place.width() - 2 * 72.0 / 2.54) < 0.01 && qAbs(b.place.height() - 0.6 * 72.0 / 2.54) < 0.01);
        QCOMPARE(int(k.kind), int(ControlKind::CheckBox));
        QCOMPARE(k.text, QStringLiteral("I agree"));
        QCOMPARE(k.link, QStringLiteral("S!$B$2"));
        QCOMPARE(k.checked, 1);
        QVERIFY(qAbs(k.place.left() - 3 * 72.0 / 2.54) < 0.01 && qAbs(k.place.top() - 72.0 / 2.54) < 0.01);
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("macros")), qPrintable(wb.skippedFeatures().join(QLatin1Char('|'))));   // (the listener is dropped, and said)
        QVERIFY(!wb.skippedFeatures().contains(QStringLiteral("form controls, freehand shapes, and callouts")));
        // a sheet with no controls has none, and says nothing
        Workbook none = open(simple(table(QStringLiteral("S"), row(floatCell(1)))));
        QVERIFY(readSheet(none).importedControls.isEmpty());
        QVERIFY(none.skippedFeatures().isEmpty());
        // kept in a save to the .xlsx form, and read back as controls there
        const QVector<FormControl> saved = controlsOfXlsx(saveToXlsx(wb));
        QCOMPARE(saved.size(), 2);
        QCOMPARE(int(saved[0].kind), int(ControlKind::Button));
        QCOMPARE(saved[0].text, QStringLiteral("Run it"));
        QCOMPARE(int(saved[1].kind), int(ControlKind::CheckBox));
        QCOMPARE(saved[1].link, QStringLiteral("S!$B$2"));
        QCOMPARE(saved[1].checked, 1);
        QVERIFY(qAbs(saved[1].anchor.from.col - k.anchor.from.col) == 0 && saved[1].anchor.from.row == k.anchor.from.row);
        // a copy as .ods keeps them too (and does not say it leaves them out)
        CopyReport report;
        QCOMPARE(readSheet(open(saveToOds(wb, &report))).importedControls.size(), 2);
        QVERIFY2(!report.notKept.join(QLatin1Char('|')).contains(QStringLiteral("form controls")), qPrintable(report.notKept.join(QLatin1Char('|'))));
        // and the window's package shows them
        const std::shared_ptr<const jp::office::Package> package = makeObjectPackage(wb);
        QVERIFY(package);
        const QVector<FormControl> shown = readFormControls(*package, wb.info().sheets.at(0).part);
        QCOMPARE(shown.size(), 2);
        QCOMPARE(shown[1].text, QStringLiteral("I agree"));
        QCOMPARE(shown[1].checked, 1);
    }

    // The other kinds the model holds: an option button, a list box (and the drop-down form of it), a combo box, a spin button, a scroll bar, a label, and a group box, each with its
    // properties; a kind it has no kind for (a text box) is named by the kind, and the ones it holds are not named.
    void everyKindTheModelHoldsIsRead()
    {
        const QString forms = QStringLiteral(
            "<form:radio xml:id=\"r1\" form:label=\"Yes\" form:current-selected=\"true\" form:linked-cell=\"$S.$A$1\"/>"
            "<form:listbox xml:id=\"l1\" form:source-cell-range=\"$S.$A$1:.$A$3\" form:linked-cell=\"S.C1\" form:multiple=\"true\"><form:option form:label=\"x\"/></form:listbox>"
            "<form:listbox xml:id=\"l2\" form:dropdown=\"true\" form:source-cell-range=\"S.A1:A3\"/>"
            "<form:combobox xml:id=\"c1\" form:dropdown=\"true\" form:source-cell-range=\"S.B1:B2\"/>"
            "<form:value-range xml:id=\"v1\" form:control-implementation=\"ooo:com.sun.star.form.component.SpinButton\" form:min-value=\"2\" form:max-value=\"9\" form:step-size=\"3\" form:value=\"4\" form:linked-cell=\"S.D4\"/>"
            "<form:value-range xml:id=\"v2\" form:control-implementation=\"ooo:com.sun.star.form.component.ScrollBar\" form:orientation=\"horizontal\" form:max-value=\"50\" form:page-step-size=\"7\" form:current-value=\"20\"/>"
            "<form:fixed-text xml:id=\"t1\" form:label=\"Name:\"/>"
            "<form:frame xml:id=\"g1\" form:label=\"Options\"/>"
            "<form:text xml:id=\"x1\"/>");
        QString shapes;
        for (const char *id : {"r1", "l1", "l2", "c1", "v1", "v2", "t1", "g1", "x1"}) shapes += controlShape(QString::fromLatin1(id));
        Workbook wb = open(controlBook(forms, shapes));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.importedControls.size(), 8);
        const QVector<FormControl> &c = s.importedControls;
        QCOMPARE(int(c[0].kind), int(ControlKind::Radio));
        QCOMPARE(c[0].checked, 1);
        QCOMPARE(c[0].text, QStringLiteral("Yes"));
        QCOMPARE(c[0].link, QStringLiteral("S!$A$1"));
        QCOMPARE(int(c[1].kind), int(ControlKind::List));
        QCOMPARE(c[1].range, QStringLiteral("S!$A$1:$A$3"));
        QCOMPARE(c[1].link, QStringLiteral("S!$C$1"));
        QCOMPARE(c[1].selType, QStringLiteral("Multi"));
        QCOMPARE(int(c[2].kind), int(ControlKind::Drop));
        QCOMPARE(int(c[3].kind), int(ControlKind::Drop));
        QCOMPARE(c[3].range, QStringLiteral("S!$B$1:$B$2"));
        QCOMPARE(int(c[4].kind), int(ControlKind::Spin));
        QCOMPARE(c[4].val, 4);
        QCOMPARE(c[4].min, 2);
        QCOMPARE(c[4].max, 9);
        QCOMPARE(c[4].inc, 3);
        QCOMPARE(c[4].link, QStringLiteral("S!$D$4"));
        QCOMPARE(int(c[5].kind), int(ControlKind::Scroll));
        QVERIFY(c[5].horizontal);
        QCOMPARE(c[5].val, 20);
        QCOMPARE(c[5].max, 50);
        QCOMPARE(c[5].page, 7);
        QCOMPARE(int(c[6].kind), int(ControlKind::Label));
        QCOMPARE(c[6].text, QStringLiteral("Name:"));
        QCOMPARE(int(c[7].kind), int(ControlKind::GroupBox));
        QCOMPARE(c[7].text, QStringLiteral("Options"));
        const QStringList skipped = wb.skippedFeatures();
        QVERIFY2(skipped.contains(QStringLiteral("form controls of kinds this program does not hold (text boxes)")), qPrintable(skipped.join(QLatin1Char('|'))));
        QCOMPARE(skipped.size(), 1);
        // the same eight come back from the .xlsx a save makes, with their properties
        const QVector<FormControl> saved = controlsOfXlsx(saveToXlsx(wb));
        QCOMPARE(saved.size(), 8);
        for (int i = 0; i < 8; ++i) QCOMPARE(int(saved[i].kind), int(c[i].kind));
        QCOMPARE(saved[4].val, 4);
        QCOMPARE(saved[4].max, 9);
        QCOMPARE(saved[3].range, QStringLiteral("S!$B$1:$B$2"));
        QCOMPARE(saved[0].checked, 1);
        QCOMPARE(saved[7].text, QStringLiteral("Options"));
    }

    static QByteArray saveToOds(const Workbook &wb, CopyReport *report = nullptr)
    {
        QByteArray ods;
        CopyReport local;
        QString why;
        if (!saveOds(wb, &ods, report ? report : &local, &why)) qWarning("%s", qPrintable(why));
        return ods;
    }
    static QByteArray odsContent(const QByteArray &ods)
    {
        QMap<QString, QByteArray> parts;
        return jp::readZip(ods, parts) ? parts.value(QStringLiteral("content.xml")) : QByteArray();
    }
    static void compareControls(const FormControl &a, const FormControl &b)
    {
        QCOMPARE(int(a.kind), int(b.kind));
        QCOMPARE(a.name, b.name);
        QCOMPARE(a.text, b.text);
        QCOMPARE(a.link, b.link);
        QCOMPARE(a.range, b.range);
        QCOMPARE(a.checked, b.checked);
        QCOMPARE(a.val, b.val);
        QCOMPARE(a.min, b.min);
        QCOMPARE(a.max, b.max);
        QCOMPARE(a.inc, b.inc);
        QCOMPARE(a.page, b.page);
        QCOMPARE(a.horizontal, b.horizontal);
        QCOMPARE(a.selType, b.selType);
        QCOMPARE(a.prints, b.prints);
        QVERIFY(qAbs(a.place.left() - b.place.left()) < 0.01 && qAbs(a.place.top() - b.place.top()) < 0.01);
        QVERIFY(qAbs(a.place.width() - b.place.width()) < 0.01 && qAbs(a.place.height() - b.place.height()) < 0.01);
    }

    // Controls are written to an .ods again (office:forms and a draw:control shape for each): every kind comes back with its place and size, name, label, linked cell, list range, state, and
    // numbers; no macro or event listener is written; and the copy does not say form controls were left out.
    void controlsOfEveryKindAreWrittenToOdsAndReadBack()
    {
        const QString forms = QStringLiteral(
            "<form:button xml:id=\"b1\" form:name=\"Go &amp; run\" form:label=\"Run &lt;it&gt;\" form:printable=\"false\"><office:event-listeners><script:event-listener script:language=\"ooo:script\" "
            "script:event-name=\"form:performaction\" xlink:href=\"macro:///Std.M.Go()\" xlink:type=\"simple\"/></office:event-listeners></form:button>"
            "<form:checkbox xml:id=\"k1\" form:name=\"Agree\" form:label=\"I agree\" form:linked-cell=\"$S.$B$2\" form:current-state=\"checked\"/>"
            "<form:checkbox xml:id=\"k2\" form:label=\"Maybe\" form:current-state=\"unknown\"/>"
            "<form:radio xml:id=\"r1\" form:label=\"Yes\" form:current-selected=\"true\" form:linked-cell=\"$S.$A$1\"/>"
            "<form:radio xml:id=\"r2\" form:label=\"No\"/>"
            "<form:listbox xml:id=\"l1\" form:source-cell-range=\"$S.$A$1:.$A$3\" form:linked-cell=\"S.C1\" form:multiple=\"true\"/>"
            "<form:listbox xml:id=\"l2\" form:dropdown=\"true\" form:source-cell-range=\"S.A1:A3\"/>"
            "<form:combobox xml:id=\"c1\" form:dropdown=\"true\" form:source-cell-range=\"S.B1:B2\"/>"
            "<form:value-range xml:id=\"v1\" form:control-implementation=\"ooo:com.sun.star.form.component.SpinButton\" form:min-value=\"2\" form:max-value=\"9\" form:step-size=\"3\" form:value=\"4\" form:linked-cell=\"S.D4\"/>"
            "<form:value-range xml:id=\"v2\" form:control-implementation=\"ooo:com.sun.star.form.component.ScrollBar\" form:orientation=\"horizontal\" form:min-value=\"-5\" form:max-value=\"50\" form:page-step-size=\"7\" form:current-value=\"20\"/>"
            "<form:fixed-text xml:id=\"t1\" form:label=\"Name:\"/>"
            "<form:frame xml:id=\"g1\" form:label=\"Options\"/>");
        QString shapes;
        int at = 0;
        for (const char *id : {"b1", "k1", "k2", "r1", "r2", "l1", "l2", "c1", "v1", "v2", "t1", "g1"}) {
            shapes += controlShape(QString::fromLatin1(id), QStringLiteral("svg:x=\"%1cm\" svg:y=\"%2cm\" svg:width=\"%3cm\" svg:height=\"0.6cm\"").arg(1 + at).arg(0.5 + 0.3 * at).arg(2 + 0.25 * at));
            ++at;
        }
        const Workbook wb = open(controlBook(forms, shapes));
        const Sheet first = readSheet(wb);
        QCOMPARE(first.importedControls.size(), 12);
        CopyReport report;
        const QByteArray ods = saveToOds(wb, &report);
        const QByteArray content = odsContent(ods);
        QVERIFY2(!content.contains("event-listener") && !content.contains("macro:") && !content.contains("script:"), "a macro or listener was written");
        QVERIFY2(!report.notKept.join(QLatin1Char('|')).contains(QStringLiteral("form controls")), qPrintable(report.notKept.join(QLatin1Char('|'))));
        const Workbook back = open(ods);
        const Sheet again = readSheet(back);
        QCOMPARE(again.importedControls.size(), first.importedControls.size());
        QVERIFY2(again.notKept.isEmpty(), qPrintable(again.notKept.join(QLatin1Char('|'))));
        QVERIFY(back.skippedFeatures().isEmpty());
        for (int i = 0; i < first.importedControls.size(); ++i) {
            compareControls(again.importedControls[i], first.importedControls[i]);
            if (QTest::currentTestFailed()) return;
        }
        // (written again from the copy, the same controls: nothing is lost a second time)
        const Sheet third = readSheet(open(saveToOds(back)));
        QCOMPARE(third.importedControls.size(), 12);
        compareControls(third.importedControls[8], first.importedControls[8]);
    }

    // What the window's .ods copy does: the .xlsx a save makes (the window's changes are in it), read back, and written as an .ods.
    static QByteArray copyAsOds(const Workbook &wb, const SaveChanges &changes, CopyReport *report = nullptr)
    {
        QByteArray xlsx, ods;
        QString why;
        jp::office::Package package;
        Workbook made;
        CopyReport local;
        if (!saveXlsx(wb, changes, &xlsx, &why) || !package.readLazy(xlsx, &why) || !made.open(package, &why) || !saveOds(made, &ods, report ? report : &local, &why)) qWarning("%s", qPrintable(why));
        return ods;
    }

    // A control deleted, moved, or changed in its state in the window is as it is now in the .ods copy (the copy goes through the .xlsx a save makes, as the .xlsx copy does), and one made there is in it.
    void controlsEditedInTheWindowAreWrittenToOdsAsTheyAre()
    {
        const QString forms = QStringLiteral("<form:button xml:id=\"b1\" form:label=\"Run\"/><form:checkbox xml:id=\"k1\" form:label=\"Agree\"/><form:checkbox xml:id=\"k2\" form:label=\"Other\"/>");
        const Workbook wb = open(controlBook(forms, controlShape(QStringLiteral("b1")) + controlShape(QStringLiteral("k1"), QStringLiteral("svg:x=\"3cm\" svg:y=\"1cm\" svg:width=\"4cm\" svg:height=\"0.5cm\""))
                                                  + controlShape(QStringLiteral("k2"), QStringLiteral("svg:x=\"3cm\" svg:y=\"3cm\" svg:width=\"4cm\" svg:height=\"0.5cm\""))));
        const std::shared_ptr<const jp::office::Package> shown = makeObjectPackage(wb);
        QVERIFY(shown);
        const QVector<FormControl> was = readFormControls(*shown, wb.info().sheets.at(0).part);
        QCOMPARE(was.size(), 3);
        SaveChanges changes;
        SheetChanges &sc = changes.sheets[0];
        FormControl gone = was[0];
        gone.removed = true;
        FormControl moved = was[1];
        moved.anchor.from.row += 5;
        moved.anchor.to.row += 5;
        moved.checked = 1;
        FormControl fresh;
        fresh.kind = ControlKind::Button;
        fresh.isNew = true;
        fresh.shapeId = 3000;
        fresh.text = QStringLiteral("Made here");
        fresh.anchor.from = {6, 8, 0, 0};
        fresh.anchor.to = {8, 10, 0, 0};
        fresh.place = QRectF(100, 100, 60, 20);
        sc.controlsWas = {was[0], was[1]};
        sc.controlsNow = {gone, moved, fresh};
        const Sheet back = readSheet(open(copyAsOds(wb, changes)));
        QCOMPARE(back.importedControls.size(), 3);
        QStringList texts;
        for (const FormControl &c : back.importedControls) texts << c.text;
        QVERIFY2(!texts.contains(QStringLiteral("Run")), "a control deleted in the window came back");
        QVERIFY2(texts.contains(QStringLiteral("Agree")) && texts.contains(QStringLiteral("Other")) && texts.contains(QStringLiteral("Made here")), qPrintable(texts.join(QLatin1Char('|'))));
        for (const FormControl &c : back.importedControls)
            if (c.text == QStringLiteral("Agree")) {
                QCOMPARE(c.checked, 1);
                QVERIFY(c.place.top() > 5 * 15);
            }
    }

    // A line end or a tab in a control's name or caption comes back as it went (the value of an attribute is written with character references for them).
    void lineEndsInAControlsTextSurviveASave()
    {
        const Workbook wb = open(controlBook(QStringLiteral("<form:button xml:id=\"b\" form:name=\"n&#10;m\" form:label=\"one&#10;two&#13;three&#9;four\"/>"), controlShape(QStringLiteral("b"))));
        const QString text = QStringLiteral("one\ntwo\rthree\tfour");
        QCOMPARE(readSheet(wb).importedControls.value(0).text, text);
        const Sheet back = readSheet(open(saveToOds(wb)));
        QCOMPARE(back.importedControls.size(), 1);
        QCOMPARE(back.importedControls[0].text, text);
        QCOMPARE(back.importedControls[0].name, QStringLiteral("n\nm"));
    }

    // Option buttons that begin groups in the .xlsx form's way are one group each in the .ods copy (one name for the buttons of a group, section 13.5.18) and are read back as the same groups; a check
    // box with a mixed state says it has three (form:is-tristate, section 19.281).
    void optionButtonGroupsAndAMixedStateAreWritten()
    {
        const QString forms = QStringLiteral("<form:radio xml:id=\"a1\" form:name=\"G1\" form:label=\"A1\"/><form:radio xml:id=\"a2\" form:name=\"G1\" form:label=\"A2\"/>"
                                             "<form:radio xml:id=\"b1\" form:name=\"G2\" form:label=\"B1\"/><form:radio xml:id=\"b2\" form:name=\"G2\" form:label=\"B2\"/><form:radio xml:id=\"b3\" form:name=\"G2\" form:label=\"B3\"/>"
                                             "<form:checkbox xml:id=\"m\" form:label=\"Mixed\" form:current-state=\"unknown\" form:is-tristate=\"true\"/>");
        QString shapes;
        int at = 0;
        for (const char *id : {"a1", "a2", "b1", "b2", "b3", "m"}) shapes += controlShape(QString::fromLatin1(id), QStringLiteral("svg:x=\"1cm\" svg:y=\"%1cm\" svg:width=\"2cm\" svg:height=\"0.6cm\"").arg(1 + at++));
        const Workbook wb = open(controlBook(forms, shapes));
        const Sheet first = readSheet(wb);
        QCOMPARE(first.importedControls.size(), 6);
        QStringList begins;
        for (const FormControl &c : first.importedControls) begins << (c.firstButton ? QStringLiteral("1") : QStringLiteral("0"));
        QCOMPARE(begins.join(QString()), QStringLiteral("101000"));
        const QByteArray content = odsContent(saveToOds(wb));
        QVERIFY(content.contains("form:is-tristate=\"true\""));
        const Sheet back = readSheet(open(saveToOds(wb)));
        QStringList groups, again;
        for (const FormControl &c : back.importedControls) {
            again << (c.firstButton ? QStringLiteral("1") : QStringLiteral("0"));
            if (c.kind == ControlKind::Radio) groups << c.name;
        }
        QCOMPARE(again.join(QString()), QStringLiteral("101000"));
        QCOMPARE(groups.join(QLatin1Char('|')), QStringLiteral("G1|G1|G2|G2|G2"));
        QCOMPARE(back.importedControls[5].checked, 2);
        // the window's copy: the .xlsx a save makes has the groups, and the .ods made from it has them again
        const QByteArray viaWindow = copyAsOds(wb, SaveChanges());
        const Sheet through = readSheet(open(viaWindow));
        QCOMPARE(through.importedControls.size(), 6);
        QStringList names, marks;
        for (const FormControl &c : through.importedControls)
            if (c.kind == ControlKind::Radio) {
                names << c.name;
                marks << (c.firstButton ? QStringLiteral("1") : QStringLiteral("0"));
            }
        QCOMPARE(marks.join(QString()), QStringLiteral("10100"));
        QVERIFY2(names[0] == names[1] && names[2] == names[3] && names[3] == names[4] && names[0] != names[2], qPrintable(names.join(QLatin1Char('|'))));
        QCOMPARE(through.importedControls[5].checked, 2);
    }

    // A workbook with no controls is written with no form element, no draw:control, and no declaration of the form namespace: the whole of its content.xml is what it was before controls were written
    // (the widths and heights, which come from the font of the machine, are not compared).
    void aWorkbookWithNoControlsWritesNoFormParts()
    {
        QString content = QString::fromUtf8(odsContent(saveToOds(open(simple(table(QStringLiteral("S"), row(floatCell(1))))))));
        QVERIFY(!content.isEmpty());
        content.replace(QRegularExpression(QStringLiteral("style:column-width=\"[^\"]*\"")), QStringLiteral("style:column-width=\"@W\""));
        content.replace(QRegularExpression(QStringLiteral("style:row-height=\"[^\"]*\"")), QStringLiteral("style:row-height=\"@H\""));
        const QString recorded = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\" xmlns:number=\"urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:of=\"urn:oasis:names:tc:opendocument:xmlns:of:1.2\" xmlns:config=\"urn:oasis:names:tc:opendocument:xmlns:config:1.0\" xmlns:calcext=\"urn:org:documentfoundation:names:experimental:calc:xmlns:calcext:1.0\" xmlns:tableooo=\"http://openoffice.org/2009/table\" xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\" xmlns:jo=\"urn:jeffoffice:odf-extension\" office:version=\"1.2\">"
            "<office:scripts/>"
            "<office:font-face-decls>"
            "</office:font-face-decls>"
            "<office:automatic-styles>"
            "<style:style style:name=\"ta1\" style:family=\"table\" style:master-page-name=\"Default\">"
            "<style:table-properties/>"
            "</style:style>"
            "<style:style style:name=\"co1\" style:family=\"table-column\">"
            "<style:table-column-properties fo:break-before=\"auto\" style:column-width=\"@W\"/>"
            "</style:style>"
            "<style:style style:name=\"ro1\" style:family=\"table-row\">"
            "<style:table-row-properties style:row-height=\"@H\" fo:break-before=\"auto\" style:use-optimal-row-height=\"true\"/>"
            "</style:style>"
            "</office:automatic-styles>"
            "<office:body>"
            "<office:spreadsheet>"
            "<table:calculation-settings table:case-sensitive=\"false\" table:search-criteria-must-apply-to-whole-cell=\"true\" table:automatic-find-labels=\"false\" table:use-regular-expressions=\"false\" table:use-wildcards=\"true\">"
            "<table:null-date table:value-type=\"date\" table:date-value=\"1899-12-30\"/>"
            "</table:calculation-settings>"
            "<table:table table:name=\"S\" table:style-name=\"ta1\">"
            "<table:table-column table:style-name=\"co1\" table:number-columns-repeated=\"1\"/>"
            "<table:table-row table:style-name=\"ro1\">"
            "<table:table-cell office:value-type=\"float\" office:value=\"1\" calcext:value-type=\"float\">"
            "<text:p>1</text:p>"
            "</table:table-cell>"
            "</table:table-row>"
            "</table:table>"
            "</office:spreadsheet>"
            "</office:body>"
            "</office:document-content>");
        QCOMPARE(content, recorded);
    }

    // A linked cell on a sheet that the workbook does not have is kept as the text it is (as the .xlsx form's save keeps it) and is written again as it was: nothing is opened or looked up, and the
    // workbook has the sheets it had. A link to a sheet it has, with an apostrophe in the name, is written so that it reads back.
    void aLinkToASheetThatIsNotThereIsKeptAsText()
    {
        const QString forms = QStringLiteral("<form:checkbox xml:id=\"a\" form:linked-cell=\"$Missing.$A$1\"/><form:checkbox xml:id=\"b\" form:linked-cell=\"$'Bob''s data'.$B$2\"/>"
                                             "<form:listbox xml:id=\"c\" form:source-cell-range=\"$Gone.$A$1:.$A$3\"/>");
        const QString inside = QStringLiteral("<office:forms><form:form form:name=\"f\">") + forms + QStringLiteral("</form:form></office:forms>");
        const QString shapes = QStringLiteral("<table:shapes>") + controlShape(QStringLiteral("a")) + controlShape(QStringLiteral("b")) + controlShape(QStringLiteral("c")) + QStringLiteral("</table:shapes>");
        const Workbook wb = open(simple(table(QStringLiteral("S"), inside + columns(3) + row(floatCell(1)) + shapes) + table(QStringLiteral("Bob's data"), row(floatCell(2)))));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.importedControls.size(), 3);
        QCOMPARE(s.importedControls[0].link, QStringLiteral("Missing!$A$1"));
        QCOMPARE(s.importedControls[1].link, QStringLiteral("'Bob''s data'!$B$2"));
        QCOMPARE(s.importedControls[2].range, QStringLiteral("Gone!$A$1:$A$3"));
        QVERIFY2(s.notKept.isEmpty(), qPrintable(s.notKept.join(QLatin1Char('|'))));
        // the .xlsx form's save keeps the text, as it always did
        const QVector<FormControl> viaXlsx = controlsOfXlsx(saveToXlsx(wb));
        QCOMPARE(viaXlsx.size(), 3);
        QCOMPARE(viaXlsx[0].link, QStringLiteral("Missing!$A$1"));
        // and the .ods one
        const QByteArray ods = saveToOds(wb);
        const Workbook back = open(ods);
        QCOMPARE(back.info().sheets.size(), 2);
        const Sheet again = readSheet(back);
        QCOMPARE(again.importedControls.size(), 3);
        QCOMPARE(again.importedControls[0].link, QStringLiteral("Missing!$A$1"));
        QCOMPARE(again.importedControls[1].link, QStringLiteral("'Bob''s data'!$B$2"));
        QCOMPARE(again.importedControls[2].range, QStringLiteral("Gone!$A$1:$A$3"));
        QVERIFY(odsContent(ods).contains("form:linked-cell=\"$Missing.$A$1\""));
    }

    // A control's name is cut to its own limit (the label has its own), and said; two controls with one id are told of, with the first the one that is kept.
    void controlNamesAreCutAndRepeatedIdsAreToldOf()
    {
        auto notes = [](const Sheet &s) { return s.notKept.join(QLatin1Char('|')); };
        {
            const Workbook wb = open(controlBook(QStringLiteral("<form:button xml:id=\"a\" form:label=\"ok\" form:name=\"") + QString(5000, QLatin1Char('n')) + QStringLiteral("\"/>"), controlShape(QStringLiteral("a"))));
            const Sheet s = readSheet(wb);
            QCOMPARE(s.importedControls.size(), 1);
            QCOMPARE(s.importedControls[0].name.size(), int(kMaxControlName));
            QCOMPARE(s.importedControls[0].text, QStringLiteral("ok"));
            QVERIFY2(notes(s).contains(QStringLiteral("names of form controls cut to 1,000 characters")), qPrintable(notes(s)));
            QVERIFY2(!notes(s).contains(QStringLiteral("labels of form controls")), qPrintable(notes(s)));
        }
        {
            const Workbook wb = open(controlBook(QStringLiteral("<form:checkbox xml:id=\"a\" form:label=\"first\"/><form:button xml:id=\"a\" form:label=\"second\"/><form:button xml:id=\"b\" form:label=\"third\"/>"),
                                                 controlShape(QStringLiteral("a")) + controlShape(QStringLiteral("b"), QStringLiteral("svg:x=\"4cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"1cm\""))));
            const Sheet s = readSheet(wb);
            QCOMPARE(s.importedControls.size(), 2);
            QCOMPARE(s.importedControls[0].text, QStringLiteral("first"));
            QVERIFY2(notes(s).contains(QStringLiteral("form controls that share an id with an earlier control (only the first is kept)")), qPrintable(notes(s)));
        }
        // (a file with each id once says nothing of it)
        {
            const Sheet s = readSheet(open(controlBook(QStringLiteral("<form:checkbox xml:id=\"a\"/><form:checkbox xml:id=\"b\"/>"), controlShape(QStringLiteral("a")) + controlShape(QStringLiteral("b")))));
            QVERIFY2(!notes(s).contains(QStringLiteral("share an id")), qPrintable(notes(s)));
        }
    }

    // A workbook is written with no more controls than the .xlsx form's copy keeps (20,000): the first are written, the rest left out, and the copy says so.
    void aWorkbookWritesNoMoreControlsThanItsLimit()
    {
        QString tables;
        for (int t = 0; t < 5; ++t) {
            QString forms, shapes;
            for (int i = 0; i < 4001; ++i) {
                forms += QStringLiteral("<form:checkbox xml:id=\"k%1\"/>").arg(t * 10000 + i);
                shapes += controlShape(QStringLiteral("k%1").arg(t * 10000 + i));
            }
            tables += table(QStringLiteral("S%1").arg(t), QStringLiteral("<office:forms><form:form form:name=\"f\">") + forms + QStringLiteral("</form:form></office:forms>") + columns(3) + row(floatCell(1))
                                                              + QStringLiteral("<table:shapes>") + shapes + QStringLiteral("</table:shapes>"));
        }
        const Workbook wb = open(simple(tables));
        qint64 read = 0;
        for (int t = 0; t < 5; ++t) read += readSheet(wb, t).importedControls.size();
        QCOMPARE(read, qint64(5 * 4001));
        CopyReport report;
        const Workbook back = open(saveToOds(wb, &report));
        qint64 written = 0;
        for (int t = 0; t < 5; ++t) written += readSheet(back, t).importedControls.size();
        QCOMPARE(written, kMaxControlsPerBook);
        QVERIFY2(report.notKept.join(QLatin1Char('|')).contains(QStringLiteral("more of them than this program keeps")), qPrintable(report.notKept.join(QLatin1Char('|'))));
    }

    // Hostile forms: more controls than a sheet keeps, forms inside forms deeper than any real file, a shape that names a control that is not there or one a second shape names, a control with
    // no shape, a shape with no size, links and ranges that are no cell or are outside the sheet, and a label of 50,000 characters. Each is bounded, and told; none fails the file.
    void hostileFormControlsAreBounded()
    {
        auto notes = [](const Sheet &s) { return s.notKept.join(QLatin1Char('|')); };
        // 25,000 check boxes with their shapes: the first 5,000 are kept (the limit of the .xlsx form's reader), the rest said to be left out
        {
            QString forms, shapes;
            for (int i = 0; i < 25000; ++i) {
                forms += QStringLiteral("<form:checkbox xml:id=\"k%1\" form:label=\"c\"/>").arg(i);
                shapes += controlShape(QStringLiteral("k%1").arg(i));
            }
            Workbook wb = open(controlBook(forms, shapes));
            const Sheet s = readSheet(wb);
            QCOMPARE(s.importedControls.size(), kMaxFormControls);
            QVERIFY2(notes(s).contains(QStringLiteral("form controls past the 5,000 a sheet may have")), qPrintable(notes(s)));
        }
        // forms 40 deep: the check box in the deepest is left out, the one in the first form is kept
        {
            QString forms = QStringLiteral("<form:checkbox xml:id=\"top\"/>");
            for (int i = 0; i < 40; ++i) forms += QStringLiteral("<form:form>");
            forms += QStringLiteral("<form:checkbox xml:id=\"deep\"/>");
            for (int i = 0; i < 40; ++i) forms += QStringLiteral("</form:form>");
            Workbook wb = open(controlBook(forms, controlShape(QStringLiteral("top")) + controlShape(QStringLiteral("deep"))));
            const Sheet s = readSheet(wb);
            QCOMPARE(s.importedControls.size(), 1);
            QVERIFY2(notes(s).contains(QStringLiteral("forms inside more than 32 other forms")), qPrintable(notes(s)));
        }
        // a shape that names no control, and two shapes that name one: the file says form controls were left out; the one control is placed once
        {
            Workbook wb = open(controlBook(QStringLiteral("<form:checkbox xml:id=\"a\"/>"), controlShape(QStringLiteral("nothing")) + controlShape(QStringLiteral("a")) + controlShape(QStringLiteral("a"))));
            QCOMPARE(readSheet(wb).importedControls.size(), 1);
            QVERIFY(wb.skippedFeatures().contains(QStringLiteral("form controls, freehand shapes, and callouts")));
            QVERIFY2(notes(readSheet(wb)).contains(QStringLiteral("form controls that a second shape names")), qPrintable(notes(readSheet(wb))));
        }
        // a control with no shape, and a shape with no size
        {
            Workbook wb = open(controlBook(QStringLiteral("<form:checkbox xml:id=\"a\"/><form:button xml:id=\"b\"/>"), controlShape(QStringLiteral("b"), QStringLiteral("svg:x=\"1cm\""))));
            const Sheet s = readSheet(wb);
            QCOMPARE(s.importedControls.size(), 0);
            QVERIFY2(notes(s).contains(QStringLiteral("form controls that no shape places on the sheet")) && notes(s).contains(QStringLiteral("form controls whose shape has no size")), qPrintable(notes(s)));
        }
        // links and ranges that are no address, or are outside the sheet: the control is kept, with no link, and the sheet says so
        {
            const QString forms = QStringLiteral("<form:checkbox xml:id=\"a\" form:linked-cell=\"S.A99999999\"/><form:checkbox xml:id=\"b\" form:linked-cell=\"Named\"/>"
                                                 "<form:listbox xml:id=\"c\" form:source-cell-range=\"S.A1:S.ZZZZ5\" form:linked-cell=\"S.A0\"/><form:listbox xml:id=\"d\" form:source-cell-range=\"S.A1:B2:C3\"/>");
            Workbook wb = open(controlBook(forms, controlShape(QStringLiteral("a")) + controlShape(QStringLiteral("b")) + controlShape(QStringLiteral("c")) + controlShape(QStringLiteral("d"))));
            const Sheet s = readSheet(wb);
            QCOMPARE(s.importedControls.size(), 4);
            for (const FormControl &c : s.importedControls) QVERIFY(c.link.isEmpty() && c.range.isEmpty());
            QVERIFY2(notes(s).contains(QStringLiteral("links of form controls to cells that could not be read")), qPrintable(notes(s)));
        }
        // a label of 50,000 characters is cut to 10,000, and all the labels of a sheet are bounded in all
        {
            Workbook wb = open(controlBook(QStringLiteral("<form:button xml:id=\"a\" form:label=\"") + QString(50000, QLatin1Char('x')) + QStringLiteral("\"/>"), controlShape(QStringLiteral("a"))));
            const Sheet s = readSheet(wb);
            QCOMPARE(s.importedControls.size(), 1);
            QCOMPARE(s.importedControls[0].text.size(), 10000);
            QVERIFY2(notes(s).contains(QStringLiteral("labels of form controls cut to 10,000 characters")), qPrintable(notes(s)));
            QCOMPARE(controlsOfXlsx(saveToXlsx(wb)).size(), 1);   // (and the copy reads back)
        }
        // 150 labels of 10,000 characters: the labels of a sheet are bounded in all
        {
            QString forms, shapes;
            for (int i = 0; i < 150; ++i) {
                forms += QStringLiteral("<form:button xml:id=\"b%1\" form:label=\"").arg(i) + QString(10000, QLatin1Char('y')) + QStringLiteral("\"/>");
                shapes += controlShape(QStringLiteral("b%1").arg(i));
            }
            const Sheet s = readSheet(open(controlBook(forms, shapes)));
            QCOMPARE(s.importedControls.size(), 150);
            qint64 chars = 0;
            for (const FormControl &c : s.importedControls) chars += c.text.size();
            QCOMPARE(chars, qint64(1000000));
        }
    }

    // A document that declares only some of the namespaces controls use (the marks of a large file are made from the root's declarations): the controls are read when the namespaces they themselves
    // use are declared, and where they are not read the file says form controls were left out, as it did before controls were read.
    void controlsInAFileThatDeclaresSomeNamespacesAreReadOrToldOf()
    {
        const QString left = QStringLiteral("form controls, freehand shapes, and callouts");
        auto without = [](const QString &tables, const QStringList &prefixes) {
            QString xml = QString::fromUtf8(contentXml(tables));
            for (const QString &p : prefixes) {
                const qsizetype at = xml.indexOf(QStringLiteral(" xmlns:%1=\"").arg(p));
                xml.remove(at, xml.indexOf(QLatin1Char('"'), at + 9 + p.size()) + 1 - at);
            }
            return buildOds(xml.toUtf8());
        };
        const QString shapes = QStringLiteral("<table:shapes>") + controlShape(QStringLiteral("k1")) + QStringLiteral("</table:shapes>");
        const QString forms = QStringLiteral("<office:forms><form:form><form:checkbox xml:id=\"k1\" form:label=\"A\"/></form:form></office:forms>");
        // no form or script namespace: the shape names a control no one describes: told
        {
            Workbook wb = open(without(table(QStringLiteral("S"), columns(1) + row(floatCell(1)) + shapes), {QStringLiteral("form"), QStringLiteral("script")}));
            QVERIFY2(wb.skippedFeatures().contains(left), qPrintable(wb.skippedFeatures().join(QLatin1Char('|'))));
            QVERIFY(readSheet(wb).importedControls.isEmpty());
        }
        // only the script namespace missing: the control is read and nothing is left out
        {
            Workbook wb = open(without(table(QStringLiteral("S"), forms + columns(1) + row(floatCell(1)) + shapes), {QStringLiteral("script")}));
            QCOMPARE(readSheet(wb).importedControls.size(), 1);
            QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(wb.skippedFeatures().join(QLatin1Char('|'))));
        }
        // only the form namespace missing: the shape is told
        {
            Workbook wb = open(without(table(QStringLiteral("S"), columns(1) + row(floatCell(1)) + shapes), {QStringLiteral("form")}));
            QVERIFY2(wb.skippedFeatures().contains(left), qPrintable(wb.skippedFeatures().join(QLatin1Char('|'))));
        }
        // a macro named by a shape, with no form namespace: told
        {
            const QString listener = QStringLiteral("<draw:control draw:control=\"k1\" svg:width=\"1cm\" svg:height=\"1cm\"><office:event-listeners><script:event-listener script:event-name=\"dom:click\" "
                                                    "xlink:href=\"macro:///A.B.C()\"/></office:event-listeners></draw:control>");
            Workbook wb = open(without(table(QStringLiteral("S"), columns(1) + row(floatCell(1)) + QStringLiteral("<table:shapes>") + listener + QStringLiteral("</table:shapes>")), {QStringLiteral("form")}));
            QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("macros")), qPrintable(wb.skippedFeatures().join(QLatin1Char('|'))));
        }
    }

    // A file with no controls reads as it did before controls were read: these are what the same files said then.
    void aFileWithNoControlsSaysWhatItSaidBefore()
    {
        Workbook shape = open(simple(table(QStringLiteral("S"), columns(1) + row(floatCell(1)) + QStringLiteral("<table:shapes><draw:polygon svg:width=\"1cm\" svg:height=\"1cm\"/></table:shapes>"))));
        QCOMPARE(shape.skippedFeatures(), QStringList{QStringLiteral("form controls, freehand shapes, and callouts")});
        QVERIFY(readSheet(shape).importedControls.isEmpty());
        Workbook plain = open(simple(table(QStringLiteral("S"), columns(1) + row(floatCell(1) + cell(QString(), QStringLiteral("<office:annotation><text:p>n</text:p></office:annotation>"))))));
        QVERIFY2(plain.skippedFeatures().isEmpty(), qPrintable(plain.skippedFeatures().join(QLatin1Char('|'))));
        QVERIFY(readSheet(plain).importedControls.isEmpty());
        // a shape that is no control but a form is in the file, with the form's kinds all held: nothing is said
        Workbook formOnly = open(simple(table(QStringLiteral("S"), QStringLiteral("<office:forms><form:form><form:hidden xml:id=\"h\"/></form:form></office:forms>") + columns(1) + row(floatCell(1)))));
        QVERIFY(formOnly.skippedFeatures().isEmpty());
    }

    // A button's address (a web address, a file, or a program to open) is never kept, opened, or run; the opening message says a button's link was left out.
    void aButtonsAddressIsNamedAndNeverUsed()
    {
        const QString link = QStringLiteral("https://example.invalid/never");
        const QString forms = QStringLiteral("<form:button xml:id=\"u\" form:label=\"Open\" form:button-type=\"url\" form:target-location=\"%1\" form:target-frame=\"_blank\" xlink:href=\"%1\"/>"
                                             "<form:button xml:id=\"p\" form:label=\"Plain\" form:button-type=\"push\"/>").arg(link);
        const QString text = QStringLiteral("what buttons open (a web address, a file, or a program)");
        Workbook wb = open(controlBook(forms, controlShape(QStringLiteral("u")) + controlShape(QStringLiteral("p"))));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.importedControls.size(), 2);
        QVERIFY2(wb.skippedFeatures().contains(text), qPrintable(wb.skippedFeatures().join(QLatin1Char('|'))));
        QVERIFY(!wb.skippedFeatures().contains(QStringLiteral("macros")));
        for (const FormControl &c : s.importedControls) QVERIFY(c.macro.isEmpty() && !c.text.contains(QStringLiteral("invalid")) && !c.link.contains(QStringLiteral("invalid")));
        const QByteArray xlsx = saveToXlsx(wb);
        QVERIFY(!xlsx.isEmpty());
        QVERIFY(controlsOfXlsx(xlsx).size() == 2);
        // (no part of the copy holds the address: the parts are packed, so read each)
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(xlsx, &why), qPrintable(why));
        for (const QString &part : package.partNames()) QVERIFY2(!package.part(part).contains("example.invalid"), qPrintable(part));
        // a plain button, a button in a large file's form, and a file with no buttons say nothing of links
        Workbook plain = open(controlBook(QStringLiteral("<form:button xml:id=\"p\" form:button-type=\"push\"/>"), controlShape(QStringLiteral("p"))));
        QVERIFY(plain.skippedFeatures().isEmpty());
    }

    // A shape put left of or above the sheet is put at its start: the drawing written holds no negative place.
    void aControlLeftOfTheSheetIsPutAtItsStart()
    {
        Workbook wb = open(controlBook(QStringLiteral("<form:checkbox xml:id=\"k\"/>"), controlShape(QStringLiteral("k"), QStringLiteral("svg:x=\"-5cm\" svg:y=\"-2cm\" svg:width=\"2cm\" svg:height=\"1cm\""))));
        const Sheet s = readSheet(wb);
        QCOMPARE(s.importedControls.size(), 1);
        QVERIFY2(s.importedControls[0].place.left() >= 0 && s.importedControls[0].place.top() >= 0, "negative place");
        QVERIFY(qAbs(s.importedControls[0].place.width() - 2 * 72.0 / 2.54) < 0.01);
        const QByteArray vml = controlsDrawingFor(QByteArray(), s.importedControls);
        QVERIFY2(!vml.contains("margin-left:-") && !vml.contains("margin-top:-"), vml.constData());
    }

    // The controls of all the sheets of a workbook are bounded together when it is written to the .xlsx form: sheets each at the sheet's limit do not make a drawing of their sum.
    void controlsOfManySheetsAreBoundedInAll()
    {
        const int sheets = 5;
        QString tables;
        for (int n = 0; n < sheets; ++n) {
            QString forms, shapes;
            for (int i = 0; i < kMaxFormControls; ++i) {
                forms += QStringLiteral("<form:checkbox xml:id=\"k%1\"/>").arg(i);
                shapes += controlShape(QStringLiteral("k%1").arg(i));
            }
            tables += table(QStringLiteral("S%1").arg(n), QStringLiteral("<office:forms><form:form>") + forms + QStringLiteral("</form:form></office:forms>") + columns(1) + row(floatCell(1))
                                                              + QStringLiteral("<table:shapes>") + shapes + QStringLiteral("</table:shapes>"));
        }
        Workbook wb = open(simple(tables));
        qint64 read = 0;
        for (int n = 0; n < sheets; ++n) read += readSheet(wb, n).importedControls.size();
        QCOMPARE(read, qint64(sheets) * kMaxFormControls);
        QByteArray xlsx;
        QString why;
        SaveReport report;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why, &report), qPrintable(why));
        const QStringList &notes = report.notes;
        jp::office::Package package;
        QVERIFY2(package.readLazy(xlsx, &why), qPrintable(why));
        Workbook back;
        QVERIFY2(back.open(package, &why), qPrintable(why));
        qint64 kept = 0;
        for (int n = 0; n < sheets; ++n) kept += readFormControls(package, back.info().sheets.at(n).part).size();
        QCOMPARE(kept, qint64(kMaxControlsPerBook));
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("Some form controls were left out")), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // The labels of all the sheets together are bounded as well: sheets each holding the most label text a sheet keeps.
    void controlLabelsOfManySheetsAreBoundedInAll()
    {
        const int sheets = 6;
        QString tables;
        for (int n = 0; n < sheets; ++n) {
            QString forms, shapes;
            for (int i = 0; i < 100; ++i) {
                forms += QStringLiteral("<form:button xml:id=\"b%1\" form:label=\"").arg(i) + QString(10000, QLatin1Char('z')) + QStringLiteral("\"/>");
                shapes += controlShape(QStringLiteral("b%1").arg(i));
            }
            tables += table(QStringLiteral("S%1").arg(n), QStringLiteral("<office:forms><form:form>") + forms + QStringLiteral("</form:form></office:forms>") + columns(1) + row(floatCell(1))
                                                              + QStringLiteral("<table:shapes>") + shapes + QStringLiteral("</table:shapes>"));
        }
        Workbook wb = open(simple(tables));
        QByteArray xlsx;
        QString why;
        SaveReport report;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why, &report), qPrintable(why));
        jp::office::Package package;
        QVERIFY2(package.readLazy(xlsx, &why), qPrintable(why));
        Workbook back;
        QVERIFY2(back.open(package, &why), qPrintable(why));
        qint64 chars = 0, kept = 0;
        for (int n = 0; n < sheets; ++n)
            for (const FormControl &c : readFormControls(package, back.info().sheets.at(n).part)) {
                chars += c.text.size();
                ++kept;
            }
        QVERIFY2(chars <= kMaxControlTextPerBook, qPrintable(QString::number(chars)));
        QVERIFY(kept < sheets * 100);
        QVERIFY(kept > 0);
        QVERIFY2(report.notes.join(QLatin1Char('|')).contains(QStringLiteral("Some form controls were left out")), qPrintable(report.notes.join(QLatin1Char('|'))));
    }
};

JP_TEST_CLASS(SheetOdsTests)
#include "tst_sheet_ods.moc"
