// Tests of the data validation of an OpenDocument spreadsheet: the rules (table:content-validation) and the cells that name them are read into the model the .xlsx reader fills, written
// back as the standard's rules (.ods -> .ods), kept through the .xlsx form both ways, and bounded when the file is hostile. Every document is built in memory by odshelpers.
#include "odshelpers.h"

#include "io/zip.h"
#include "sheet/foreignbook.h"
#include "sheet/oldsave.h"
#include "sheet/xlsxsave.h"

#include <QRegularExpression>

namespace {

// A rule as the standard writes it: the name, the condition (empty for none), the base cell, and what goes inside.
QString rule(const QString &name, const QString &condition, const QString &inside = QString(), const QString &attrs = QString(), const QString &base = QStringLiteral("S.A1"))
{
    QString a = QStringLiteral(" table:name=\"%1\"").arg(name);
    if (!condition.isEmpty()) a += QStringLiteral(" table:condition=\"%1\"").arg(condition.toHtmlEscaped());
    if (!base.isEmpty()) a += QStringLiteral(" table:base-cell-address=\"%1\"").arg(base);
    return QStringLiteral("<table:content-validation%1%2>%3</table:content-validation>").arg(a, attrs.isEmpty() ? QString() : QLatin1Char(' ') + attrs, inside);
}

QString rules(const QString &inside) { return QStringLiteral("<table:content-validations>%1</table:content-validations>").arg(inside); }

// A cell that names a rule.
QString checked(const QString &name, const QString &attrs = QString()) { return emptyCell(QStringLiteral("table:content-validation-name=\"%1\" %2").arg(name, attrs)); }

QByteArray bookOf(const QString &ruleXml, const QString &rows, int cols = 4) { return buildOds(contentXml(table(QStringLiteral("S"), columns(cols) + rows), QString(), rules(ruleXml))); }

bool openIt(const QByteArray &bytes, Workbook *wb, QString *why, const Limits &limits = Limits()) { return openBytes(bytes, QStringLiteral("validation.ods"), wb, why, limits); }

Sheet sheetOf(const Workbook &wb, int index = 0)
{
    Sheet s;
    wb.readSheet(index, &s);
    return s;
}

// What the person is told when the workbook is opened (the sheets read first: the counts are those of the sheets read whole).
QString toldOf(const Workbook &wb)
{
    for (int i = 0; i < wb.info().sheets.size(); ++i) sheetOf(wb, i);
    return (wb.foreignBook()->skipped() + wb.foreignBook()->changed()).join(QLatin1Char('|'));
}

QString rangesOf(const Validation &v)
{
    QStringList out;
    for (const CellRange &r : v.ranges) out << (r.cellCount() == 1 ? cellName(r.row1, r.col1) : cellName(r.row1, r.col1) + QLatin1Char(':') + cellName(r.row2, r.col2));
    return out.join(QLatin1Char(' '));
}

QByteArray odsOf(const Workbook &wb, CopyReport *report = nullptr, QString *why = nullptr)
{
    QByteArray ods;
    CopyReport local;
    QString message;
    if (!saveOds(wb, &ods, report ? report : &local, &message)) {
        if (why) *why = message;
        return QByteArray();
    }
    return ods;
}

QByteArray contentOf(const QByteArray &ods)
{
    QMap<QString, QByteArray> parts;
    jp::readZip(ods, parts);
    return parts.value(QStringLiteral("content.xml"));
}

// Two rules (everything the model holds of one, and a list from a range) on a few cells, for the round trips.
QByteArray fullBook()
{
    const QString whole = rule(QStringLiteral("val1"), QStringLiteral("of:cell-content-is-whole-number() and cell-content-is-between(1;[.$D$1])"),
                               QStringLiteral("<table:help-message table:title=\"Pick\" table:display=\"true\"><text:p>one</text:p><text:p>two</text:p></table:help-message>"
                                              "<table:error-message table:message-type=\"warning\" table:title=\"Oops\" table:display=\"true\"><text:p>Not that.</text:p></table:error-message>"),
                               QStringLiteral("table:allow-empty-cell=\"false\""));
    const QString list = rule(QStringLiteral("val2"), QStringLiteral("of:cell-content-is-in-list([$S.$C$1:.$C$4])"), QString(), QStringLiteral("table:display-list=\"none\""), QStringLiteral("S.B1"));
    const QString text = rule(QStringLiteral("val3"), QStringLiteral("of:cell-content-text-length()<=5"), QStringLiteral("<table:error-message table:message-type=\"information\" table:display=\"true\"><text:p>Short.</text:p></table:error-message>"));
    const QString rows = row(checked(QStringLiteral("val1")) + checked(QStringLiteral("val2")) + stringCell(QStringLiteral("x")) + floatCell(9)) + row(checked(QStringLiteral("val1")) + checked(QStringLiteral("val2")))
                         + row(emptyCell() + checked(QStringLiteral("val2")) + emptyCell() + emptyCell()) + row(emptyCell() + checked(QStringLiteral("val2")) + emptyCell() + checked(QStringLiteral("val3")))
                         + row(checked(QStringLiteral("val3"), QStringLiteral("table:number-columns-repeated=\"3\"")));
    return bookOf(whole + list + text, rows);
}

} // namespace

class SheetOdsValidationTests : public QObject {
    Q_OBJECT

    static void compareRules(const Sheet &a, const Sheet &b)
    {
        QCOMPARE(b.validations.size(), a.validations.size());
        for (qsizetype i = 0; i < a.validations.size(); ++i) {
            // (the rules are matched by their cells: the xlsx form lists the rules that read another sheet after the others)
            const Validation &x = a.validations[i];
            const Validation *found = nullptr;
            for (const Validation &c : b.validations)
                if (rangesOf(c) == rangesOf(x)) found = &c;
            QVERIFY(found);
            const Validation &y = *found;
            QCOMPARE(int(y.type), int(x.type));
            QCOMPARE(int(y.style), int(x.style));
            QCOMPARE(int(y.compare), int(x.compare));
            QCOMPARE(y.allowBlank, x.allowBlank);
            QCOMPARE(y.dropDown, x.dropDown);
            QCOMPARE(y.showError, x.showError);
            QCOMPARE(y.showInput, x.showInput);
            QCOMPARE(y.errorTitle, x.errorTitle);
            QCOMPARE(y.error, x.error);
            QCOMPARE(y.promptTitle, x.promptTitle);
            QCOMPARE(y.prompt, x.prompt);
            QCOMPARE(y.formula1, x.formula1);
            QCOMPARE(y.formula2, x.formula2);
            QCOMPARE(rangesOf(y), rangesOf(x));
        }
    }

private Q_SLOTS:
    // The rule of a cell: its kind, comparison, limits, messages, whether a blank is allowed, and the list's button; the cells that name it become its ranges, side by side and one under another as one.
    void aRuleIsReadOnItsCells()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(fullBook(), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(3));
        const Validation &w = s.validations[0];
        QCOMPARE(int(w.type), int(Validation::Type::Whole));
        QCOMPARE(int(w.compare), int(Validation::Compare::Between));
        QCOMPARE(w.formula1, QStringLiteral("1"));
        QCOMPARE(w.formula2, QStringLiteral("$D$1"));
        QVERIFY(!w.allowBlank);
        QVERIFY(w.showInput && w.showError);
        QCOMPARE(w.promptTitle, QStringLiteral("Pick"));
        QCOMPARE(w.prompt, QStringLiteral("one\ntwo"));
        QCOMPARE(w.errorTitle, QStringLiteral("Oops"));
        QCOMPARE(w.error, QStringLiteral("Not that."));
        QCOMPARE(int(w.style), int(Validation::Style::Warning));
        QCOMPARE(rangesOf(w), QStringLiteral("A1:A2"));
        const Validation &l = s.validations[1];
        QCOMPARE(int(l.type), int(Validation::Type::List));
        QCOMPARE(l.formula1, QStringLiteral("S!$C$1:$C$4"));
        QVERIFY(l.allowBlank);   // (a rule that does not say allows a blank)
        QVERIFY(!l.dropDown);
        QCOMPARE(rangesOf(l), QStringLiteral("B1:B4"));
        const Validation &t = s.validations[2];
        QCOMPARE(int(t.type), int(Validation::Type::TextLength));
        QCOMPARE(int(t.compare), int(Validation::Compare::LessEqual));
        QCOMPARE(t.formula1, QStringLiteral("5"));
        QCOMPARE(int(t.style), int(Validation::Style::Information));
        QVERIFY(!t.showInput && t.showError);
        QCOMPARE(rangesOf(t), QStringLiteral("D4 A5:C5"));
        QVERIFY(!wb.foreignBook()->skipped().join(QLatin1Char('|')).contains(QLatin1String("validation")));
    }

    void conditionsAreReadAsTheStandardAndOtherProgramsWriteThem_data()
    {
        QTest::addColumn<QString>("condition");
        QTest::addColumn<int>("type");
        QTest::addColumn<int>("compare");
        QTest::addColumn<QString>("f1");
        QTest::addColumn<QString>("f2");
        using T = Validation::Type;
        using C = Validation::Compare;
        QTest::newRow("whole between") << "of:cell-content-is-whole-number() and cell-content-is-between(1;10)" << int(T::Whole) << int(C::Between) << "1" << "10";
        QTest::newRow("comma between") << "of:cell-content-is-whole-number() and cell-content-is-between(-9,6)" << int(T::Whole) << int(C::Between) << "-9" << "6";
        QTest::newRow("not between") << "of:cell-content-is-decimal-number() and cell-content-is-not-between(0.5;1.5)" << int(T::Decimal) << int(C::NotBetween) << "0.5" << "1.5";
        QTest::newRow("whole >=") << "of:cell-content-is-whole-number() and cell-content()>=0" << int(T::Whole) << int(C::GreaterEqual) << "0" << "";
        QTest::newRow("date >") << "of:cell-content-is-date() and cell-content()>36526" << int(T::Date) << int(C::Greater) << "36526" << "";
        QTest::newRow("time <") << "of:cell-content-is-time() and cell-content()<0.5" << int(T::Time) << int(C::Less) << "0.5" << "";
        QTest::newRow("decimal =") << "of:cell-content-is-decimal-number() and cell-content()=3" << int(T::Decimal) << int(C::Equal) << "3" << "";
        QTest::newRow("decimal !=") << "of:cell-content-is-decimal-number() and cell-content()!=3" << int(T::Decimal) << int(C::NotEqual) << "3" << "";
        QTest::newRow("date between") << "of:cell-content-is-date() and cell-content-is-between(36526;36892)" << int(T::Date) << int(C::Between) << "36526" << "36892";
        QTest::newRow("length <=") << "of:cell-content-text-length()<=128" << int(T::TextLength) << int(C::LessEqual) << "128" << "";
        QTest::newRow("length between") << "of:cell-content-text-length-is-between(2;4)" << int(T::TextLength) << int(C::Between) << "2" << "4";
        QTest::newRow("list of words") << "of:cell-content-is-in-list(\"red\";\"green\";\"blue\")" << int(T::List) << int(C::Between) << "\"red,green,blue\"" << "";
        QTest::newRow("list of numbers") << "of:cell-content-is-in-list(1;2;3)" << int(T::List) << int(C::Between) << "\"1,2,3\"" << "";
        QTest::newRow("list of cells") << "of:cell-content-is-in-list([.$AM$22:.$AZ$22])" << int(T::List) << int(C::Between) << "$AM$22:$AZ$22" << "";
        QTest::newRow("custom") << "of:is-true-formula(AND([.A1]>0;[.B1]<5))" << int(T::Custom) << int(C::Between) << "AND(A1>0,B1<5)" << "";
        QTest::newRow("no prefix") << "cell-content-is-in-list(\"a\";\"b\")" << int(T::List) << int(C::Between) << "\"a,b\"" << "";
    }
    void conditionsAreReadAsTheStandardAndOtherProgramsWriteThem()
    {
        QFETCH(QString, condition);
        QFETCH(int, type);
        QFETCH(int, compare);
        QFETCH(QString, f1);
        QFETCH(QString, f2);
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(rule(QStringLiteral("v"), condition), row(checked(QStringLiteral("v")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(1));
        QCOMPARE(int(s.validations[0].type), type);
        QCOMPARE(int(s.validations[0].compare), compare);
        QCOMPARE(s.validations[0].formula1, f1);
        QCOMPARE(s.validations[0].formula2, f2);
        QVERIFY2(!toldOf(wb).contains(QLatin1String("validation")), qPrintable(toldOf(wb)));
    }

    // A rule with no condition (messages only) is a rule of any value. A relative reference is counted from the rule's base cell, the model from the first cell of its first range.
    void aRuleWithNoConditionAndARelativeReference()
    {
        Workbook wb;
        QString why;
        const QString any = rule(QStringLiteral("a"), QString(), QStringLiteral("<table:help-message table:title=\"T\" table:display=\"true\"><text:p>Type a name.</text:p></table:help-message>"));
        const QString rel = rule(QStringLiteral("r"), QStringLiteral("of:cell-content-is-decimal-number() and cell-content()>[.A1]"), QString(), QString(), QStringLiteral("S.B2"));
        QVERIFY2(openIt(bookOf(any + rel, row(emptyCell()) + row(emptyCell()) + row(emptyCell() + emptyCell() + emptyCell() + checked(QStringLiteral("r")) + checked(QStringLiteral("a")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(2));
        QCOMPARE(int(s.validations[0].type), int(Validation::Type::Decimal));
        QCOMPARE(s.validations[0].formula1, QStringLiteral("C2"));   // (A1 from B2 is one up and one left; the rule starts at D3, so it reads C2)
        QCOMPARE(rangesOf(s.validations[0]), QStringLiteral("D3"));
        QCOMPARE(int(s.validations[1].type), int(Validation::Type::Any));
        QVERIFY(s.validations[1].showInput);
        QCOMPARE(s.validations[1].prompt, QStringLiteral("Type a name."));
    }

    // What the model cannot hold is not made up and not lost without a word: the rule is left out and the sheet says so; the rules beside it are read.
    void aConditionTheModelCannotHoldIsToldAndTheOthersAreRead()
    {
        Workbook wb;
        QString why;
        const QString rules3 = rule(QStringLiteral("a"), QStringLiteral("of:cell-content-is-whole-number()")) + rule(QStringLiteral("b"), QStringLiteral("of:cell-content()>5"))
                               + rule(QStringLiteral("c"), QStringLiteral("of:cell-content-is-in-list(\"a,b\";\"c\")")) + rule(QStringLiteral("d"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>5"));
        QVERIFY2(openIt(bookOf(rules3, row(checked(QStringLiteral("a")) + checked(QStringLiteral("b")) + checked(QStringLiteral("c")) + checked(QStringLiteral("d")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(1));
        QCOMPARE(rangesOf(s.validations[0]), QStringLiteral("D1"));
        QVERIFY2(toldOf(wb).contains(QLatin1String("data validation rules this program cannot keep")), qPrintable(toldOf(wb)));
        QVERIFY(s.notKept.isEmpty());   // (it is told at open, once: not by each sheet)
        // a sheet with nothing left out says nothing
        Workbook plain;
        QVERIFY2(openIt(bookOf(rule(QStringLiteral("d"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>5")), row(checked(QStringLiteral("d")))), &plain, &why), qPrintable(why));
        QVERIFY(toldOf(plain).isEmpty());
    }

    // A cell repeated a million columns and rows is one range, not a million cells; scattered cells make ranges, at most the .xlsx reader's 64 to a rule, the rest a rule of the same kind.
    void repeatedCellsAreRangesAndScatteredOnesAreSplitAtTheRangeLimit()
    {
        Workbook wb;
        QString why;
        const QString v = rule(QStringLiteral("v"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>0"));
        QVERIFY2(openIt(bookOf(v, row(checked(QStringLiteral("v"), QStringLiteral("table:number-columns-repeated=\"16384\"")), QStringLiteral("table:number-rows-repeated=\"1048576\""))), &wb, &why), qPrintable(why));
        Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(1));
        QCOMPARE(rangesOf(s.validations[0]), QStringLiteral("A1:XFD1048576"));
        // 130 cells, every second one: 130 ranges, so three rules of at most 64
        QString cells;
        for (int i = 0; i < 130; ++i) cells += checked(QStringLiteral("v")) + emptyCell();
        Workbook many;
        QVERIFY2(openIt(bookOf(v, row(cells), 260), &many, &why), qPrintable(why));
        s = sheetOf(many);
        QCOMPARE(s.validations.size(), qsizetype(3));
        QCOMPARE(s.validations[0].ranges.size(), kMaxValidationRanges);
        QCOMPARE(s.validations[1].ranges.size(), kMaxValidationRanges);
        QCOMPARE(s.validations[2].ranges.size(), qsizetype(2));
        QVERIFY(s.notKept.isEmpty());
    }

    // More rules than the .xlsx reader keeps on a sheet: exactly that many are kept, and the sheet says the rest were not.
    void moreRulesThanASheetKeepsAreToldAndBounded()
    {
        QString defs, cells;
        const int count = int(kMaxValidations) + 5;
        for (int i = 0; i < count; ++i) {
            defs += rule(QStringLiteral("v%1").arg(i), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>%1").arg(i));
            cells += checked(QStringLiteral("v%1").arg(i));
            if (i % 1000 == 999) cells += QStringLiteral("</table:table-row><table:table-row>");
        }
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(defs, row(cells), 1000), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), kMaxValidations);
        QVERIFY2(toldOf(wb).contains(QLatin1String("data validation rules after the first")), qPrintable(toldOf(wb)));
    }

    // The lengths of titles and messages are the .xlsx reader's; a longer one is cut and the sheet says so.
    void longMessagesAreCutAtTheXlsxLimitsAndToldAbout()
    {
        const QString title = QString(kMaxValidationTitle + 10, QLatin1Char('t')), message = QString(kMaxValidationMessage + 10, QLatin1Char('m'));
        const QString v = rule(QStringLiteral("v"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>0"),
                               QStringLiteral("<table:error-message table:title=\"%1\" table:display=\"true\"><text:p>%2</text:p></table:error-message>").arg(title, message));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(v, row(checked(QStringLiteral("v")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(1));
        QCOMPARE(s.validations[0].errorTitle.size(), kMaxValidationTitle);
        QCOMPARE(s.validations[0].error.size(), kMaxValidationMessage);
        QVERIFY2(toldOf(wb).contains(QLatin1String("data validation rules with a message longer")), qPrintable(toldOf(wb)));
    }

    // The other spreadsheet program reads the comma in cell-content-is-between(1,10), and not the semicolon the standard's text shows: a copy writes the comma (a list keeps its semicolons).
    void aBetweenRuleIsWrittenWithTheCommaTheOtherProgramReads()
    {
        Workbook wb;
        QString why;
        const QString a = rule(QStringLiteral("a"), QStringLiteral("of:cell-content-is-whole-number() and cell-content-is-between(1;10)"));
        const QString b = rule(QStringLiteral("b"), QStringLiteral("of:cell-content-text-length-is-not-between(2;4)"));
        const QString c = rule(QStringLiteral("c"), QStringLiteral("of:cell-content-is-in-list(\"x\";\"y\")"));
        QVERIFY2(openIt(bookOf(a + b + c, row(checked(QStringLiteral("a")) + checked(QStringLiteral("b")) + checked(QStringLiteral("c")))), &wb, &why), qPrintable(why));
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        const QByteArray content = contentOf(ods);
        QVERIFY2(content.contains("cell-content-is-between(1,10)"), content.constData());
        QVERIFY2(content.contains("cell-content-text-length-is-not-between(2,4)"), content.constData());
        QVERIFY(content.contains("cell-content-is-in-list(&quot;x&quot;;&quot;y&quot;)"));
        Workbook back;
        QVERIFY2(openIt(ods, &back, &why), qPrintable(why));
        const Sheet s = sheetOf(back);
        QCOMPARE(s.validations.size(), qsizetype(3));
        QVERIFY2(toldOf(back).isEmpty(), qPrintable(toldOf(back)));
    }

    // A rule on a merged range keeps its name on the cells the merge covers, as the other program writes them; the range comes back whole.
    void aRuleOnAMergedRangeKeepsTheCoveredCells()
    {
        Workbook wb;
        QString why;
        const QString v = rule(QStringLiteral("v"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>0"));
        const QString merged = cell(QStringLiteral("table:number-columns-spanned=\"3\" table:content-validation-name=\"v\""))
                               + QStringLiteral("<table:covered-table-cell table:number-columns-repeated=\"2\" table:content-validation-name=\"v\"/>");
        QVERIFY2(openIt(bookOf(v, row(emptyCell()) + row(merged), 4), &wb, &why), qPrintable(why));
        QCOMPARE(rangesOf(sheetOf(wb).validations.value(0)), QStringLiteral("A2:C2"));
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        QVERIFY2(contentOf(ods).contains("<table:covered-table-cell table:number-columns-repeated=\"2\" table:content-validation-name=\"val1\"/>"), contentOf(ods).constData());
        Workbook back;
        QVERIFY2(openIt(ods, &back, &why), qPrintable(why));
        const Sheet s = sheetOf(back);
        QCOMPARE(s.validations.size(), qsizetype(1));
        QCOMPARE(rangesOf(s.validations[0]), QStringLiteral("A2:C2"));
    }

    // A document that is indented (every .fods the other program writes) has white space between the paragraphs of a message, and line breaks, tabs, and runs of spaces inside them.
    void aMessageIsTheWordsOfItsParagraphsOnly()
    {
        Workbook wb;
        QString why;
        const QString v = rule(QStringLiteral("v"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>0"),
                               QStringLiteral("\n      <table:help-message table:title=\"T\" table:display=\"true\">\n        <text:p>one</text:p>\n        <text:p>a<text:s text:c=\"3\"/>b<text:line-break/>c<text:span>d</text:span><text:tab/>e</text:p>\n      </table:help-message>\n"));
        QVERIFY2(openIt(bookOf(v, row(checked(QStringLiteral("v")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(1));
        QCOMPARE(s.validations[0].prompt, QStringLiteral("one\na   b\ncd\te"));
    }

    // The other program writes display-list="no" for a drop-down that is off (the standard says "none"): both are read, and a copy writes the one that program reads.
    void theDropDownOffIsReadAsNoAndNone()
    {
        const QString no = rule(QStringLiteral("n"), QStringLiteral("of:cell-content-is-in-list(\"a\";\"b\")"), QString(), QStringLiteral("table:display-list=\"no\""));
        const QString none = rule(QStringLiteral("o"), QStringLiteral("of:cell-content-is-in-list(\"a\";\"b\")"), QString(), QStringLiteral("table:display-list=\"none\""));
        const QString on = rule(QStringLiteral("y"), QStringLiteral("of:cell-content-is-in-list(\"a\";\"b\")"), QString(), QStringLiteral("table:display-list=\"unsorted\""));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(no + none + on, row(checked(QStringLiteral("n")) + checked(QStringLiteral("o")) + checked(QStringLiteral("y")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(3));
        QVERIFY(!s.validations[0].dropDown);
        QVERIFY(!s.validations[1].dropDown);
        QVERIFY(s.validations[2].dropDown);
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(contentOf(ods).contains("table:display-list=\"no\""), contentOf(ods).constData());
        QVERIFY(!contentOf(ods).contains("table:display-list=\"none\""));
    }

    // The older programs' "oooc:" in front of a condition is read as the standard's "of:".
    void anOldStylePrefixIsRead()
    {
        Workbook wb;
        QString why;
        const QString a = rule(QStringLiteral("a"), QStringLiteral("oooc:cell-content-is-whole-number() and cell-content-is-between(1;10)"));
        const QString b = rule(QStringLiteral("b"), QStringLiteral("oooc:cell-content-is-in-list(\"x\";\"y\")"));
        QVERIFY2(openIt(bookOf(a + b, row(checked(QStringLiteral("a")) + checked(QStringLiteral("b")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.validations.size(), qsizetype(2));
        QCOMPARE(s.validations[0].formula2, QStringLiteral("10"));
        QCOMPARE(s.validations[1].formula1, QStringLiteral("\"x,y\""));
        QVERIFY2(toldOf(wb).isEmpty(), qPrintable(toldOf(wb)));
    }

    // A typed list of more than a typed list may hold (the .xlsx form's 255 characters) is not held, and told once.
    void aTypedListThatIsTooLongIsLeftOutAndTold()
    {
        QString items;
        for (int i = 0; i < 100; ++i) items += (i ? QStringLiteral(";") : QString()) + QStringLiteral("&quot;item%1&quot;").arg(i);
        const QString v = QStringLiteral("<table:content-validation table:name=\"long\" table:condition=\"of:cell-content-is-in-list(%1)\" table:base-cell-address=\"S.A1\"/>").arg(items);
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(v, row(checked(QStringLiteral("long")))), &wb, &why), qPrintable(why));
        QCOMPARE(sheetOf(wb).validations.size(), qsizetype(0));
        QVERIFY2(toldOf(wb).contains(QLatin1String("data validation rules this program cannot keep")), qPrintable(toldOf(wb)));
    }

    // The formula-length guard of the reader: a condition with a formula past the limit is not held, and told.
    void aFormulaPastTheLimitIsLeftOutAndTold()
    {
        const QString formula = QStringLiteral("AND(") + QString(300, QLatin1Char('1')) + QStringLiteral(">0)");
        const QString v = rule(QStringLiteral("v"), QStringLiteral("of:is-true-formula(%1)").arg(formula));
        Limits limits;
        limits.formulaChars = 100;
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(v, row(checked(QStringLiteral("v")))), &wb, &why, limits), qPrintable(why));
        QCOMPARE(sheetOf(wb).validations.size(), qsizetype(0));
        QVERIFY2(toldOf(wb).contains(QLatin1String("this program cannot keep")), qPrintable(toldOf(wb)));
        Workbook fine;
        QVERIFY2(openIt(bookOf(v, row(checked(QStringLiteral("v")))), &fine, &why), qPrintable(why));
        QCOMPARE(sheetOf(fine).validations.size(), qsizetype(1));
    }

    // One rule that cannot be held, named on two sheets, is told once and counted once; the ranges of all the rules together are bounded by the limit on them.
    void whatIsLeftOutIsToldOnceForTheWorkbook()
    {
        const QString bad = rule(QStringLiteral("bad"), QStringLiteral("of:cell-content-is-whole-number()"));
        const QString tables = table(QStringLiteral("S"), columns(4) + row(checked(QStringLiteral("bad")))) + table(QStringLiteral("T"), columns(4) + row(checked(QStringLiteral("bad"))));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(tables, QString(), rules(bad))), &wb, &why), qPrintable(why));
        QCOMPARE(sheetOf(wb, 0).validations.size(), qsizetype(0));
        QCOMPARE(sheetOf(wb, 1).validations.size(), qsizetype(0));
        const QString told = toldOf(wb);
        QCOMPARE(told.count(QLatin1String("this program cannot keep")), 1);
        QVERIFY2(told.startsWith(QLatin1String("data validation rules this program cannot keep")), qPrintable(told));
    }

    void theRangesOfAllTheRulesAreBoundedTogether()
    {
        const QString a = rule(QStringLiteral("a"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>0"));
        const QString b = rule(QStringLiteral("b"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>1"));
        QString cells;
        for (int i = 0; i < 8; ++i) cells += checked(i % 2 ? QStringLiteral("a") : QStringLiteral("b")) + emptyCell();
        Limits limits;
        limits.validationRanges = 6;
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(a + b, row(cells), 16), &wb, &why, limits), qPrintable(why));
        const Sheet s = sheetOf(wb);
        qsizetype ranges = 0;
        for (const Validation &v : s.validations) ranges += v.ranges.size();
        QCOMPARE(ranges, qsizetype(6));
        QVERIFY2(toldOf(wb).contains(QLatin1String("data validation rules after the first")), qPrintable(toldOf(wb)));
    }

    // .ods -> .ods: the rules are written as the standard's own, before the tables, on the cells they cover (an empty cell and a whole column too), and read back the same.
    void rulesSurviveAnOdsToOdsRoundTrip()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(fullBook(), &wb, &why), qPrintable(why));
        const Sheet before = sheetOf(wb);
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        const QByteArray content = contentOf(ods);
        const qsizetype defs = content.indexOf("<table:content-validations>"), firstTable = content.indexOf("<table:table ");
        QVERIFY2(defs > 0 && defs < firstTable, "the rules come before the first table");
        QCOMPARE(content.count("<table:content-validation "), 3);
        Workbook back;
        QVERIFY2(openIt(ods, &back, &why), qPrintable(why));
        compareRules(before, sheetOf(back));
        // a second round changes nothing
        const QByteArray again = odsOf(back, nullptr, &why);
        QVERIFY2(!again.isEmpty(), qPrintable(why));
        Workbook third;
        QVERIFY2(openIt(again, &third, &why), qPrintable(why));
        compareRules(before, sheetOf(third));
    }

    // A rule on a whole column (a million rows) is written as one repeated row, not a million.
    void aWholeColumnRuleIsWrittenAsOneRepeatedRow()
    {
        Workbook wb;
        QString why;
        const QString v = rule(QStringLiteral("v"), QStringLiteral("of:cell-content-is-in-list(\"a\";\"b\")"));
        QVERIFY2(openIt(bookOf(v, row(checked(QStringLiteral("v")), QStringLiteral("table:number-rows-repeated=\"1048576\""))), &wb, &why), qPrintable(why));
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        QVERIFY2(contentOf(ods).count("<table:table-row") <= 3, "no row for each of the million rows");
        Workbook back;
        QVERIFY2(openIt(ods, &back, &why), qPrintable(why));
        const Sheet s = sheetOf(back);
        QCOMPARE(s.validations.size(), qsizetype(1));
        QCOMPARE(rangesOf(s.validations[0]), QStringLiteral("A1:A1048576"));
    }

    // .ods -> .xlsx -> .ods: the rules stay through the .xlsx form, the way the window saves it, and the .xlsx has its own dataValidations.
    void rulesSurviveThroughTheXlsxForm()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(fullBook(), &wb, &why), qPrintable(why));
        const Sheet before = sheetOf(wb);
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(xlsx, parts));
        const QByteArray sheetXml = parts.value(QStringLiteral("xl/worksheets/sheet1.xml"));
        // (the rules that read another sheet are in the extension list, the others in the main list)
        QCOMPARE(sheetXml.count("<dataValidation ") + sheetXml.count("<x14:dataValidation "), 3);
        QVERIFY(sheetXml.count("<x14:dataValidation ") >= 1);
        QVERIFY(sheetXml.indexOf("<dataValidations") > sheetXml.indexOf("</sheetData>"));
        jp::office::Package package;
        Workbook fromXlsx;
        QVERIFY2(package.readLazy(xlsx, &why) && fromXlsx.open(package, &why), qPrintable(why));
        compareRules(before, sheetOf(fromXlsx));
        // .xlsx -> .ods
        const QByteArray ods = odsOf(fromXlsx, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        Workbook viaOds;
        QVERIFY2(openIt(ods, &viaOds, &why), qPrintable(why));
        compareRules(before, sheetOf(viaOds));
    }

    // A copy saved as .ods no longer lists data validation as lost when it wrote the rules.
    void aCopyAsOdsDoesNotSayTheRulesAreLost()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(fullBook(), &wb, &why), qPrintable(why));
        CopyReport report;
        QVERIFY(!odsOf(wb, &report, &why).isEmpty());
        QVERIFY2(!report.notKept.join(QLatin1Char('|')).contains(QLatin1String("data validation")), qPrintable(report.notKept.join(QLatin1Char('|'))));
    }
};

JP_TEST_CLASS(SheetOdsValidationTests)
#include "tst_sheet_odsvalidation.moc"
