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
            const Validation &x = a.validations[i], &y = b.validations[i];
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
        QVERIFY2(s.notKept.isEmpty(), qPrintable(s.notKept.join(QLatin1Char('|'))));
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
        QVERIFY2(s.notKept.join(QLatin1Char('|')).contains(QLatin1String("data validation")), qPrintable(s.notKept.join(QLatin1Char('|'))));
        // a sheet with nothing left out says nothing
        Workbook plain;
        QVERIFY2(openIt(bookOf(rule(QStringLiteral("d"), QStringLiteral("of:cell-content-is-whole-number() and cell-content()>5")), row(checked(QStringLiteral("d")))), &plain, &why), qPrintable(why));
        QVERIFY(sheetOf(plain).notKept.isEmpty());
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
        QVERIFY2(s.notKept.join(QLatin1Char('|')).contains(QLatin1String("data validation")), qPrintable(s.notKept.join(QLatin1Char('|'))));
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
        QVERIFY2(s.notKept.join(QLatin1Char('|')).contains(QLatin1String("data validation")), qPrintable(s.notKept.join(QLatin1Char('|'))));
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
        QCOMPARE(sheetXml.count("<dataValidation "), 3);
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
