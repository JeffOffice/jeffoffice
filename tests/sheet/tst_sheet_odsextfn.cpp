// Tests of the formulas an .ods file keeps that the standard's function list does not name: functions it has no name for are written with the prefixed name the standard allows, a prefixed name the
// engine does not have is kept as it was read, a form the standard cannot say is kept in an attribute of ours beside the value other programs read, and all of them keep the value beside them. Every file is built here.
#include "odshelpers.h"

#include "io/zip.h"
#include "sheet/calculation.h"
#include "sheet/ods.h"
#include "sheet/oldsave.h"
#include "sheet/xlsformula.h"

class SheetOdsExtFnTests : public QObject {
    Q_OBJECT

    static QString formulaCell(const QString &formula, const QString &type = QStringLiteral("float"), const QString &value = QStringLiteral("7"))
    {
        const QString v = type == QLatin1String("string") ? QStringLiteral("office:value-type=\"string\" office:string-value=\"%1\"").arg(value) : QStringLiteral("office:value-type=\"%1\" office:value=\"%2\"").arg(type, value);
        return cell(QStringLiteral("table:formula=\"%1\" %2").arg(formula.toHtmlEscaped(), v), QStringLiteral("<text:p>%1</text:p>").arg(value));
    }
    // A cell with the model's own text of a formula (and the value beside it), as our files hold a form the standard cannot say.
    static QString ownCell(const QString &model, const QString &extra = QString())
    {
        return cell(QStringLiteral("xmlns:jo=\"urn:jeffoffice:odf-extension\" jo:formula=\"%1\" %2 office:value-type=\"float\" office:value=\"7\"").arg(model.toHtmlEscaped(), extra), QStringLiteral("<text:p>7</text:p>"));
    }
    static QByteArray ownBook(const QStringList &models)
    {
        QString cells = floatCell(7);
        for (const QString &m : models) cells += ownCell(m);
        return buildOds(contentXml(table(QStringLiteral("S"), columns(int(models.size()) + 2) + row(cells))));
    }
    // The cells of the second row of cells as the file writes them, but for the attributes of ours (what other programs read).
    static QStringList cellsForOthers(const QByteArray &ods)
    {
        static const QRegularExpression re(QStringLiteral("<table:table-cell [^>]*?[^/]>.*?</table:table-cell>"));
        static const QRegularExpression jo(QStringLiteral(" jo:[a-z-]+=\"[^\"]*\""));
        QStringList out;
        const QString x = content(ods);
        for (auto it = re.globalMatch(x); it.hasNext();) out << it.next().captured(0).remove(jo);
        return out;
    }
    // What the writer of the version before wrote for a cell of a number 7 whose formula is `attr` (empty: none): its attributes in its order, then the value.
    static QString cellAsBefore(const QString &formulaAttr)
    {
        return QStringLiteral("<table:table-cell%1 office:value-type=\"float\" office:value=\"7\" calcext:value-type=\"float\"><text:p>7</text:p></table:table-cell>").arg(formulaAttr.isEmpty() ? QString() : QStringLiteral(" table:formula=\"%1\"").arg(formulaAttr.toHtmlEscaped()));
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

    // A workbook of functions the standard names is written as it always was: every cell is exactly what the earlier writer wrote (compared whole), with none of our attributes.
    void aWorkbookOfStandardFunctionsIsWrittenAsBefore()
    {
        const QStringList in = {QStringLiteral("of:=SUM([.A1:.A2])"), QStringLiteral("of:=IF([.A1]>1;ROUND([.A1];2);\"x\")"), QStringLiteral("of:=TRUE()"), QStringLiteral("of:=MAX([.A1:.A2];3)"),
                                QStringLiteral("of:=FORMULA([.A1])"), QStringLiteral("of:=CEILING([.A1])"), QStringLiteral("of:=COM.MICROSOFT.CEILING.XCL([.A1];1)")};
        CopyReport report;
        const QByteArray out = save(open(book(in)), &report);
        QCOMPARE(report.formulasAsValues, qint64(0));
        QStringList want = {cellAsBefore(QString())};
        for (const QString &f : in) want << cellAsBefore(f);
        QCOMPARE(cellsForOthers(out), want);
        QVERIFY(!content(out).contains(QLatin1String(" jo:formula")));
        QVERIFY(!content(out).contains(QLatin1String(" jo:spill")));
        QVERIFY(!content(out).contains(QLatin1String("msoxl")));
    }

    // A form the standard cannot say (the spill reference A1#, the names LET and LAMBDA give) is, for other programs, what it was before: the value alone, no formula. Our own attribute holds the
    // model's text, and it is read back as it was, through any number of saves.
    void formsTheStandardCannotSayAreValueOnlyForOthersAndKeepTheirText()
    {
        const QStringList in = {QStringLiteral("SUM(A1#)"), QStringLiteral("_xlfn.LET(_xlpm.x,A1,_xlpm.x+1)"), QStringLiteral("_xlfn.LET(_xlpm.f,_xlfn.LAMBDA(_xlpm.n,_xlpm.n*2),_xlpm.f(A1))")};
        CopyReport report;
        const QByteArray first = save(open(ownBook(in)), &report);
        QCOMPARE(report.formulasAsValues, qint64(0));
        QVERIFY(formulasIn(first).isEmpty());
        QStringList want(cellAsBefore(QString()));
        for (int i = 0; i < in.size(); ++i) want << cellAsBefore(QString());
        QCOMPARE(cellsForOthers(first), want);
        const QString x = content(first);
        for (const QString &m : in) QVERIFY2(x.contains(QStringLiteral(" jo:formula=\"%1\"").arg(m.toHtmlEscaped())), qPrintable(m));
        const auto ownAttrs = [](const QString &xml) {
            static const QRegularExpression re(QStringLiteral(" jo:[a-z-]+=\"[^\"]*\""));
            QStringList l;
            for (auto it = re.globalMatch(xml); it.hasNext();) l << it.next().captured(0);
            return l;
        };
        QCOMPARE(ownAttrs(content(save(open(first)))), ownAttrs(x));
        QCOMPARE(cellsForOthers(save(open(first))), want);
        Sheet s;
        open(first).readSheet(0, &s);
        for (int i = 0; i < in.size(); ++i) {
            QCOMPARE(formulaOf(s, QStringLiteral("%1").arg(QChar(char('B' + i))) + QLatin1Char('1')), in[i]);
            QCOMPARE(shown(open(first), s, QStringLiteral("%1").arg(QChar(char('B' + i))) + QLatin1Char('1')), QStringLiteral("n:7"));
        }
        // text that is no formula is not kept as one, and the value stays
        Sheet bad;
        const Workbook w = open(ownBook({QStringLiteral("SUM("), QString(QLatin1Char(' '))}));
        w.readSheet(0, &bad);
        QVERIFY(formulaOf(bad, QStringLiteral("B1")).isEmpty());
        QCOMPARE(shown(w, bad, QStringLiteral("B1")), QStringLiteral("n:7"));
    }

    // A cell another program edited has table:formula and the old jo:formula: the standard's is read.
    void aCellWithBothFormulasTakesTheStandardOne()
    {
        const QString both = cell(QStringLiteral("table:formula=\"of:=SUM([.A1])\" xmlns:jo=\"urn:jeffoffice:odf-extension\" jo:formula=\"A1*100\" office:value-type=\"float\" office:value=\"7\""), QStringLiteral("<text:p>7</text:p>"));
        Sheet s;
        const Workbook w = open(buildOds(contentXml(table(QStringLiteral("S"), columns(3) + row(floatCell(7) + both)))));
        w.readSheet(0, &s);
        QCOMPARE(formulaOf(s, QStringLiteral("B1")), QStringLiteral("SUM(A1)"));
    }

    // The own text goes through the readings the standard's text does: a sheet whose name was changed on reading is named by its new name, and a workbook's number (which only the file's list of links
    // makes right) is not taken, so that no wrong reference is made.
    void theOwnTextFollowsRenamedSheetsAndRefusesLinkNumbers()
    {
        const QString longName(40, QLatin1Char('Q'));
        const QString cells = floatCell(5) + ownCell(QStringLiteral("_xlfn.LET(_xlpm.x,'%1'!A1,_xlpm.x+1)").arg(longName)) + ownCell(QStringLiteral("[1]Sheet1!A1+A1#"));
        const QByteArray ods = buildOds(contentXml(table(QStringLiteral("S"), columns(4) + row(cells)) + table(longName, columns(2) + row(floatCell(3)))));
        const Workbook w = open(ods);
        Sheet s;
        w.readSheet(0, &s);
        QCOMPARE(formulaOf(s, QStringLiteral("B1")), QStringLiteral("_xlfn.LET(_xlpm.x,%1!A1,_xlpm.x+1)").arg(jp::office::sheet::quoteSheetName(longName.left(31))));
        QVERIFY2(formulaOf(s, QStringLiteral("C1")).isEmpty(), qPrintable(formulaOf(s, QStringLiteral("C1"))));
        QCOMPARE(shown(w, s, QStringLiteral("C1")), QStringLiteral("n:7"));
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
        // the value the second save holds beside each formula
        QStringList want(cellAsBefore(QString()));
        for (const QString &f : in) want << cellAsBefore(f);
        QCOMPARE(cellsForOthers(second), want);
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

    // Hostile names and shapes: a name of 100,000 letters, nesting 20,000 deep, and a stored value of another type than the formula's, are read in bounded time and written again without losing the
    // formula or the value. The same two shapes in our own attribute are no formula and keep the value.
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

    void hostileOwnFormulasAreBounded()
    {
        QString deep = QString(20000, QLatin1Char('(')) + QStringLiteral("A1") + QString(20000, QLatin1Char(')'));
        QString deepCalls;
        for (int i = 0; i < 20000; ++i) deepCalls += QStringLiteral("_xlfn.F(");
        deepCalls += QStringLiteral("A1") + QString(20000, QLatin1Char(')'));
        const QString longText = QString(100000, QLatin1Char('A')) + QStringLiteral("(A1)");
        const QString mid = QString(30, QLatin1Char('(')) + QStringLiteral("A1#") + QString(30, QLatin1Char(')'));
        const Workbook wb = open(ownBook({deep, deepCalls, longText, mid}));
        Sheet s;
        wb.readSheet(0, &s);
        for (const char *ref : {"B1", "C1", "D1"}) {
            QVERIFY2(formulaOf(s, QString::fromLatin1(ref)).isEmpty(), ref);
            QCOMPARE(shown(wb, s, QString::fromLatin1(ref)), QStringLiteral("n:7"));
        }
        QCOMPARE(formulaOf(s, QStringLiteral("E1")), mid);
        QCOMPARE(shown(wb, s, QStringLiteral("E1")), QStringLiteral("n:7"));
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

    // A spill whose block is one cell is saved with the mark too (and no array range, as before): reopened it is a spilling formula, and a larger input fills a larger block.
    void aSpillOfOneCellSpillsAgainAfterReopening()
    {
        const QString attrs = QStringLiteral("table:formula=\"of:=COM.MICROSOFT.SEQUENCE([.A1])\" xmlns:jo=\"urn:jeffoffice:odf-extension\" jo:spill=\"true\" office:value-type=\"float\" office:value=\"1\"");
        const QByteArray file = buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(1) + cell(attrs, QStringLiteral("<text:p>1</text:p>"))))));
        const QByteArray saved = save(open(file));
        const QString x = content(saved);
        QVERIFY(x.contains(QLatin1String("jo:spill=\"true\"")));
        QVERIFY(!x.contains(QLatin1String("number-matrix")));
        bool anchor = false;
        const QStringList grown = {QStringLiteral("n:1"), QStringLiteral("n:2"), QStringLiteral("n:3"), QStringLiteral("n:4"), QStringLiteral("n:5"), QStringLiteral("-")};
        QCOMPARE(afterInput(saved, 5, &anchor), grown);
    }

    // A spilled form of our own text (no standard form to put the array range beside) keeps its block and its mark.
    void anOwnFormSpillsAgainAfterReopening()
    {
        const QString extra = QStringLiteral("jo:spill=\"true\" jo:matrix-columns=\"1\" jo:matrix-rows=\"3\"");
        const QByteArray file = buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(3) + ownCell(QStringLiteral("_xlfn.SEQUENCE(A1)+A1#*0"), extra)))));
        const QByteArray saved = save(open(file));
        const QString x = content(saved);
        QVERIFY(x.contains(QLatin1String("jo:formula=")));
        QVERIFY(x.contains(QLatin1String("jo:spill=\"true\"")));
        QVERIFY(x.contains(QLatin1String("jo:matrix-rows=\"3\"")));
        QVERIFY(!x.contains(QLatin1String("table:formula")));
    }

    // A file cannot multiply the work of its spills: the blocks of the marked spills of a sheet hold to a total (a thousand of 1,000 cells fit, the rest are fixed arrays and the sheet says so), and one
    // block past what the engine marks is a fixed array.
    void markedSpillsOfAFileAreBoundedByTotals()
    {
        constexpr int heads = 3000;
        QString cells;
        for (int i = 0; i < heads; ++i)
            cells += cell(QStringLiteral("table:formula=\"of:=COM.MICROSOFT.SEQUENCE([.A1])\" xmlns:jo=\"urn:jeffoffice:odf-extension\" table:number-matrix-columns-spanned=\"1\" table:number-matrix-rows-spanned=\"1000\" jo:spill=\"true\" office:value-type=\"float\" office:value=\"1\""),
                          QStringLiteral("<text:p>1</text:p>"));
        const Workbook many = open(buildOds(contentXml(table(QStringLiteral("S"), columns(heads + 1) + row(floatCell(3) + cells)))));
        Sheet s;
        QVERIFY(many.readSheet(0, &s));
        int spills = 0, arrays = 0;
        for (quint32 c = 1; c <= quint32(heads); ++c) {
            const std::optional<Cell> head = s.cells.find(0, c);
            QVERIFY(head.has_value());
            spills += (head->flags & jp::office::sheet::SpillFormula) ? 1 : 0;
            arrays += (head->flags & jp::office::sheet::ArrayFormula) ? 1 : 0;
        }
        QCOMPARE(spills, 1000);
        QCOMPARE(arrays, heads - 1000);
        QVERIFY(s.notKept.join(QLatin1Char('|')).contains(QLatin1String("fixed arrays")));
        // one block of 4,000,000 cells
        const QString huge = cell(QStringLiteral("table:formula=\"of:=COM.MICROSOFT.SEQUENCE([.A1])\" table:number-matrix-columns-spanned=\"2000\" table:number-matrix-rows-spanned=\"2000\" xmlns:jo=\"urn:jeffoffice:odf-extension\" jo:spill=\"true\" office:value-type=\"float\" office:value=\"1\""),
                                  QStringLiteral("<text:p>1</text:p>"));
        const Workbook one = open(buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(3) + huge)))));
        Sheet t;
        QVERIFY(one.readSheet(0, &t));
        const std::optional<Cell> head = t.cells.find(0, 1);
        QVERIFY(head.has_value());
        QVERIFY(!(head->flags & jp::office::sheet::SpillFormula));
        QVERIFY(head->flags & jp::office::sheet::ArrayFormula);
    }

    // The notice names only what is still lost: forms and functions the standard lacks are kept (no reason told), and a formula of a form the standard lacks that is too long to keep, or names a
    // workbook by its number, is the one told, and keeps its value.
    void theNoticeNamesOnlyWhatIsStillLost()
    {
        QString longForm = QStringLiteral("_xlfn.LET(_xlpm.x,A1,_xlpm.x");
        for (int i = 0; i < 3000; ++i) longForm += QStringLiteral("+1+1");
        longForm += QLatin1Char(')');
        CopyReport kept;
        save(open(buildOds(contentXml(table(QStringLiteral("S"), columns(4) + row(floatCell(7) + ownCell(QStringLiteral("SUM(A1#)")) + formulaCell(QStringLiteral("of:=COM.MICROSOFT.XLOOKUP([.A1];[.A1:.A2];[.A1:.A2])"))))))), &kept);
        QCOMPARE(kept.formulasAsValues, qint64(0));
        QVERIFY(kept.formulaReasons.isEmpty());
        CopyReport lost;
        const QByteArray out = save(open(ownBook({longForm, QStringLiteral("SUM(A1#)")})), &lost);
        QCOMPARE(lost.formulasAsValues, qint64(1));
        QCOMPARE(lost.formulas, qint64(1));
        QCOMPARE(lost.formulaReasons, QStringList{QStringLiteral("1 x a reference or name OpenFormula cannot say")});
        QVERIFY(formulasIn(out).isEmpty());
        QCOMPARE(content(out).count(QLatin1String(" jo:formula=")), 1);
        QVERIFY(content(out).contains(QLatin1String("office:value=\"7\"")));
    }
};

JP_TEST_CLASS(SheetOdsExtFnTests)
#include "tst_sheet_odsextfn.moc"
