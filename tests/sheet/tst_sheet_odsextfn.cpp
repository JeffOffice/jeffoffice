// Tests of the formulas an .ods file keeps that the standard's function list does not name: functions it has no name for are written with the prefixed name the standard allows, a prefixed name the
// engine does not have is kept as it was read, a form the standard cannot say is written in the .xlsx form's own text, and all of them keep the value beside them. Every file is built here.
#include "odshelpers.h"

#include "io/zip.h"
#include "sheet/calculation.h"
#include "sheet/ods.h"
#include "sheet/oldsave.h"

class SheetOdsExtFnTests : public QObject {
    Q_OBJECT

    static QString formulaCell(const QString &formula, const QString &type = QStringLiteral("float"), const QString &value = QStringLiteral("7"))
    {
        const QString v = type == QLatin1String("string") ? QStringLiteral("office:value-type=\"string\" office:string-value=\"%1\"").arg(value) : QStringLiteral("office:value-type=\"%1\" office:value=\"%2\"").arg(type, value);
        return cell(QStringLiteral("table:formula=\"%1\" %2").arg(formula.toHtmlEscaped(), v), QStringLiteral("<text:p>%1</text:p>").arg(value));
    }
    static QByteArray book(const QStringList &formulas)
    {
        QString cells = floatCell(7);
        for (const QString &f : formulas) cells += formulaCell(f);
        return buildOds(contentXml(table(QStringLiteral("S"), columns(int(formulas.size()) + 2) + row(cells))));
    }
    static Workbook open(const QByteArray &ods)
    {
        Workbook wb;
        QString why;
        if (!openBytes(ods, QStringLiteral("b.ods"), &wb, &why)) qWarning("%s", qPrintable(why));
        return wb;
    }
    static QByteArray save(const Workbook &wb, CopyReport *report = nullptr)
    {
        QByteArray out;
        CopyReport local;
        QString why;
        if (!saveOds(wb, &out, report ? report : &local, &why)) qWarning("%s", qPrintable(why));
        return out;
    }
    static QString content(const QByteArray &ods)
    {
        QMap<QString, QByteArray> parts;
        jp::readZip(ods, parts);
        return QString::fromUtf8(parts.value(QStringLiteral("content.xml")));
    }
    // The formulas of the cells, as the file writes them (the attribute's text, unescaped).
    static QStringList formulasIn(const QByteArray &ods)
    {
        static const QRegularExpression re(QStringLiteral("table:formula=\"([^\"]*)\""));
        QStringList out;
        const QString x = content(ods);
        for (auto it = re.globalMatch(x); it.hasNext();) out << QString(it.next().captured(1)).replace(QLatin1String("&amp;"), QLatin1String("&")).replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&quot;"), QLatin1String("\""));
        return out;
    }

private Q_SLOTS:
    // A function the standard has no name for is written with a prefixed name, as the standard allows, and not with the .xlsx form's prefix; the standard's own names are as they were.
    void functionsWithNoStandardNameAreWrittenPrefixed()
    {
        const QStringList in = {QStringLiteral("of:=COM.MICROSOFT.XLOOKUP([.A1];[.A1:.A2];[.A1:.A2])"), QStringLiteral("of:=COM.MICROSOFT.STDEV.S([.A1:.A2])"), QStringLiteral("of:=COM.MICROSOFT.BAHTTEXT([.A1])"),
                                QStringLiteral("of:=COM.MICROSOFT.PHONETIC([.A1])"), QStringLiteral("of:=COM.MICROSOFT.AMORDEGRC(1;2;3;4;5;6)"), QStringLiteral("of:=LEGACY.TDIST([.A1];2;1)"),
                                QStringLiteral("of:=LEGACY.CHITEST([.A1:.A2];[.A1:.A2])"), QStringLiteral("of:=CEILING([.A1];1)")};
        CopyReport report;
        const QByteArray out = save(open(book(in)), &report);
        QCOMPARE(report.formulasAsValues, qint64(0));
        QCOMPARE(report.formulas, qint64(in.size()));
        QCOMPARE(formulasIn(out), in);
        QVERIFY(!content(out).contains(QLatin1String("_XLFN"), Qt::CaseInsensitive));
        QVERIFY2(content(out).contains(QLatin1String("office:value=\"7\"")), "the last value stays beside the formula");
    }

    // A workbook of functions the standard names is written as it always was: its own names, no prefix, nothing in the .xlsx form's own text.
    void aWorkbookOfStandardFunctionsIsWrittenAsBefore()
    {
        const QStringList in = {QStringLiteral("of:=SUM([.A1:.A2])"), QStringLiteral("of:=IF([.A1]>1;ROUND([.A1];2);\"x\")"), QStringLiteral("of:=TRUE()"), QStringLiteral("of:=MAX([.A1:.A2];3)"),
                                QStringLiteral("of:=FORMULA([.A1])"), QStringLiteral("of:=CEILING([.A1])"), QStringLiteral("of:=COM.MICROSOFT.CEILING.XCL([.A1];1)")};
        CopyReport report;
        const QByteArray out = save(open(book(in)), &report);
        QCOMPARE(formulasIn(out), in);
        QVERIFY(!content(out).contains(QLatin1String("msoxl")));
    }

    // A prefixed name the engine does not have is kept as it was read, through any number of saves, with its value, and the engine keeps the value until an input changes.
    void anUnknownExtensionFunctionSurvivesRoundTrips()
    {
        const QStringList in = {QStringLiteral("of:=COM.ACME.FOO([.A1];2)+1"), QStringLiteral("of:=COM.MICROSOFT.CUBEMEMBER([.A1])"), QStringLiteral("of:=ORG.OPENOFFICE.EASTERSUNDAY([.A1])"),
                                QStringLiteral("of:=NET.EXAMPLE.BAR(COM.ACME.FOO([.A1]))")};
        const Workbook once = open(book(in));
        const QByteArray first = save(once);
        QCOMPARE(formulasIn(first), in);
        const Workbook twice = open(first);
        const QByteArray second = save(twice);
        QCOMPARE(formulasIn(second), in);
        Sheet s;
        twice.readSheet(0, &s);
        for (const char *ref : {"B1", "C1", "D1", "E1"}) QCOMPARE(shown(twice, s, QString::fromLatin1(ref)), QStringLiteral("n:7"));
        QCOMPARE(formulaOf(s, QStringLiteral("B1")), QStringLiteral("COM.ACME.FOO(A1,2)+1"));
        // the engine does not know them: the value the file stored is what the cell shows, until an input changes
        Workbook wb = open(book(in));
        CalcOptions options;
        options.keepApart = true;
        Calculation calc(wb, options);
        QVERIFY(calc.load());
        calc.recalculate();
        QCOMPARE(calc.cell(0, 0, 1).debug(), QStringLiteral("n:7"));
        QVERIFY(calc.setValue(0, 0, 0, jp::calc::Value::number(9)));
        calc.recalculate();
        QCOMPARE(calc.cell(0, 0, 1).debug(), QStringLiteral("e:#NAME?"));
    }

    // Hostile names and shapes: a name of 100,000 letters, nesting 20,000 deep, and a stored value of another type than the formula's, are read in bounded time and written again without losing the formula or the value.
    void hostileExtensionFunctionsAreBounded()
    {
        QString longName = QStringLiteral("of:=COM.ACME.");
        longName += QString(100000, QLatin1Char('A')) + QStringLiteral("([.A1])");
        QString deep = QStringLiteral("of:=");
        for (int i = 0; i < 20000; ++i) deep += QStringLiteral("COM.ACME.F(");
        deep += QStringLiteral("[.A1]") + QString(20000, QLatin1Char(')'));
        QString mid = QStringLiteral("of:=");
        for (int i = 0; i < 40; ++i) mid += QStringLiteral("COM.ACME.F(");
        mid += QStringLiteral("[.A1]") + QString(40, QLatin1Char(')'));
        QString cells = floatCell(7) + formulaCell(longName) + formulaCell(deep) + formulaCell(mid) + formulaCell(QStringLiteral("of:=COM.ACME.FOO([.A1])"), QStringLiteral("string"), QStringLiteral("abc"));
        const QByteArray ods = buildOds(contentXml(table(QStringLiteral("S"), columns(6) + row(cells))));
        const Workbook wb = open(ods);
        Sheet s;
        wb.readSheet(0, &s);
        QCOMPARE(shown(wb, s, QStringLiteral("E1")), QStringLiteral("t:abc"));
        QCOMPARE(formulaOf(s, QStringLiteral("E1")), QStringLiteral("COM.ACME.FOO(A1)"));
        QVERIFY(!formulaOf(s, QStringLiteral("D1")).isEmpty());
        QVERIFY2(formulaOf(s, QStringLiteral("C1")).isEmpty(), "nesting past the limit is not kept as a formula");
        QCOMPARE(shown(wb, s, QStringLiteral("C1")), QStringLiteral("n:7"));
        const QByteArray again = save(wb);
        const Workbook back = open(again);
        Sheet t;
        back.readSheet(0, &t);
        QCOMPARE(shown(back, t, QStringLiteral("E1")), QStringLiteral("t:abc"));
        QCOMPARE(formulaOf(t, QStringLiteral("E1")), QStringLiteral("COM.ACME.FOO(A1)"));
        QCOMPARE(formulaOf(t, QStringLiteral("D1")), formulaOf(s, QStringLiteral("D1")));
    }

    // A form the standard has no way to say (the spill range operator, names LET gives) is written in the .xlsx form's own text, read back as it was, and not given up as a value.
    void formsTheStandardCannotSayKeepTheirText()
    {
        const QStringList in = {QStringLiteral("msoxl:=SUM(A1#)"), QStringLiteral("msoxl:=_xlfn.LET(_xlpm.x,A1,_xlpm.x+1)")};
        CopyReport report;
        const QByteArray first = save(open(book(in)), &report);
        QCOMPARE(report.formulasAsValues, qint64(0));
        QCOMPARE(formulasIn(first), in);
        QCOMPARE(formulasIn(save(open(first))), in);
        Sheet s;
        open(first).readSheet(0, &s);
        QCOMPARE(formulaOf(s, QStringLiteral("B1")), QStringLiteral("SUM(A1#)"));
        // text that is no formula is not kept as one
        Sheet bad;
        const Workbook w = open(book({QStringLiteral("msoxl:=SUM("), QStringLiteral("msoxl:=")}));
        w.readSheet(0, &bad);
        QVERIFY(formulaOf(bad, QStringLiteral("B1")).isEmpty());
        QVERIFY(formulaOf(bad, QStringLiteral("C1")).isEmpty());
    }

    // A spilled (dynamic array) formula is saved with its block as the array range the standard has, and a mark of ours: reopened, the formula is in the anchor cell and spills again (a larger input
    // makes a larger block), where an array formula without the mark stays the fixed array it is.
    static QByteArray arrayBook(bool spill)
    {
        const QString attrs = QStringLiteral("table:formula=\"of:=COM.MICROSOFT.SEQUENCE([.A1])\" table:number-matrix-columns-spanned=\"1\" table:number-matrix-rows-spanned=\"3\" office:value-type=\"float\" office:value=\"1\"")
                              + (spill ? QStringLiteral(" xmlns:jo=\"urn:jeffoffice:odf-extension\" jo:spill=\"true\"") : QString());
        const QString covered = QStringLiteral("<table:covered-table-cell office:value-type=\"float\" office:value=\"%1\"/>");
        return buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(3) + cell(attrs, QStringLiteral("<text:p>1</text:p>"))) + row(emptyCell() + covered.arg(2)) + row(emptyCell() + covered.arg(3)))));
    }
    // The cell's text in the engine's words, after the input A1 was set to `input` and the workbook worked out.
    static QStringList afterInput(const QByteArray &ods, double input, bool *anchor)
    {
        Workbook wb = open(ods);
        Calculation calc(wb, CalcOptions());
        QStringList out;
        if (!calc.load()) return out;
        calc.recalculate();
        *anchor = calc.isSpillAnchor(0, 0, 1);
        if (!calc.setValue(0, 0, 0, jp::calc::Value::number(input))) return out;
        calc.recalculate();
        for (quint32 r = 0; r < 6; ++r) out << calc.cell(0, r, 1).debug();
        return out;
    }

private Q_SLOTS:
    void aSpilledFormulaSpillsAgainAfterReopening()
    {
        const QByteArray file = arrayBook(true);
        bool anchor = false;
        const QStringList grown = {QStringLiteral("n:1"), QStringLiteral("n:2"), QStringLiteral("n:3"), QStringLiteral("n:4"), QStringLiteral("n:5"), QStringLiteral("-")};
        QCOMPARE(afterInput(file, 5, &anchor), grown);
        QVERIFY(anchor);
        // saved again: the formula in the anchor cell, the array range, the mark; and the same again from that file
        const QByteArray saved = save(open(file));
        const QString x = content(saved);
        QVERIFY(x.contains(QLatin1String("table:number-matrix-rows-spanned=\"3\"")));
        QVERIFY(x.contains(QLatin1String("jo:spill=\"true\"")));
        QCOMPARE(formulasIn(saved), QStringList{QStringLiteral("of:=COM.MICROSOFT.SEQUENCE([.A1])")});
        QCOMPARE(afterInput(saved, 5, &anchor), grown);
        QVERIFY(anchor);
        QCOMPARE(afterInput(save(open(saved)), 2, &anchor), (QStringList{QStringLiteral("n:1"), QStringLiteral("n:2"), QStringLiteral("-"), QStringLiteral("-"), QStringLiteral("-"), QStringLiteral("-")}));
    }

    void anArrayFormulaWithoutTheMarkStaysAFixedArray()
    {
        bool anchor = true;
        const QByteArray file = arrayBook(false);
        const QStringList out = afterInput(file, 5, &anchor);
        QVERIFY(!anchor);
        QCOMPARE(out.mid(3), (QStringList{QStringLiteral("-"), QStringLiteral("-"), QStringLiteral("-")}));
        QVERIFY(!content(save(open(file))).contains(QLatin1String("jo:spill")));
    }

    // The notice names only what is still lost: forms and functions the standard lacks are kept (no reason told), a formula of such a form too long to write is the one told, and keeps its value.
    void theNoticeNamesOnlyWhatIsStillLost()
    {
        QString longForm = QStringLiteral("msoxl:=_xlfn.LET(_xlpm.x,A1,_xlpm.x");
        for (int i = 0; i < 3000; ++i) longForm += QStringLiteral("+1+1");
        longForm += QLatin1Char(')');
        CopyReport kept;
        save(open(book({QStringLiteral("msoxl:=SUM(A1#)"), QStringLiteral("of:=COM.MICROSOFT.XLOOKUP([.A1];[.A1:.A2];[.A1:.A2])")})), &kept);
        QCOMPARE(kept.formulasAsValues, qint64(0));
        QVERIFY(kept.formulaReasons.isEmpty());
        CopyReport lost;
        const QByteArray out = save(open(book({longForm, QStringLiteral("msoxl:=SUM(A1#)")})), &lost);
        QCOMPARE(lost.formulasAsValues, qint64(1));
        QCOMPARE(lost.formulas, qint64(1));
        QCOMPARE(lost.formulaReasons, QStringList{QStringLiteral("1 x a formula of a form the standard has no name for, longer than a copy writes")});
        QCOMPARE(formulasIn(out), QStringList{QStringLiteral("msoxl:=SUM(A1#)")});
        QVERIFY(content(out).contains(QLatin1String("office:value=\"7\"")));
    }
};

JP_TEST_CLASS(SheetOdsExtFnTests)
#include "tst_sheet_odsextfn.moc"
