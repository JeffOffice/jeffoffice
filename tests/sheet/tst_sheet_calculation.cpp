// Tests of the calculation (sheet/calculation.h): a workbook's formulas worked out from its constants in dependency order with an explicit stack, circular references,
// one reading of the clock for a recalculation, a recalculation in slices that can be stopped, edits that recalculate only what depends on them, references that are told
// as a formula is worked out, shared and array formulas, and what is kept apart. Every workbook is built in memory; every expected value is worked out by hand.
#include "sheethelpers.h"

#include "sheet/calculation.h"
#include "sheet/cellinfo.h"
#include "sheet/externalbooks.h"
#include "sheet/oldsave.h"

#include "core/threadtime.h"

#include <QFile>
#include <QRandomGenerator>
#include <QScopeGuard>
#include <QTemporaryDir>

#include <atomic>
#include <memory>
#include <thread>

namespace {

// What one slice may do over the work it was given, counted: what the step that went over it may do (a formula, or a chunk of one of the jobs that go a chunk at a time).
constexpr qint64 kSliceSlack = 1024;

QString cellXml(const QString &ref, const QString &formula, const QString &value = QString(), const QString &type = QString())
{
    return QStringLiteral("<c r=\"%1\"%2><f>%3</f>%4</c>").arg(ref, type.isEmpty() ? QString() : QStringLiteral(" t=\"%1\"").arg(type), formula.toHtmlEscaped(),
                                                                value.isEmpty() ? QString() : QStringLiteral("<v>%1</v>").arg(value.toHtmlEscaped()));
}

QString constant(const QString &ref, const QString &value) { return QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(ref, value); }

QString rowXml(int n, const QString &cells) { return QStringLiteral("<row r=\"%1\">%2</row>").arg(n).arg(cells); }

// A workbook read into memory, and a calculation over it.
struct Book {
    Package package;
    Workbook book;
    std::unique_ptr<Calculation> calc;
    bool open(const QByteArray &zip, const CalcOptions &options = CalcOptions())
    {
        QString why;
        if (!package.readLazy(zip, &why) || !book.open(package, &why)) return false;
        calc.reset(new Calculation(book, options));
        return calc->load();
    }
    quint32 row(const QString &ref) const
    {
        quint32 r = 0, c = 0;
        parseCellRef(ref, &r, &c);
        return r;
    }
    quint32 col(const QString &ref) const
    {
        quint32 r = 0, c = 0;
        parseCellRef(ref, &r, &c);
        return c;
    }
    // What the cell holds, as the engine says it: "n:1.5", "s:text", "e:#DIV/0!", "-" for none.
    QString at(const QString &ref, int sheet = 0) const { return calc->cell(sheet, row(ref), col(ref)).debug(); }
    bool set(const QString &ref, const Value &v, int sheet = 0) { return calc->setValue(sheet, row(ref), col(ref), v); }
    bool setFormula(const QString &ref, const QString &f, int sheet = 0) { return calc->setFormula(sheet, row(ref), col(ref), f); }
    bool circular(const QString &ref, int sheet = 0) const { return calc->isCircular(sheet, row(ref), col(ref)); }
    bool tainted(const QString &ref, int sheet = 0) const { return calc->isTainted(sheet, row(ref), col(ref)); }
};

// Works out all that is to be worked out; the last progress.
Calculation::Progress settle(Book &b)
{
    Calculation::Progress p = b.calc->recalculate();
    return p;
}


// A workbook with one link (its part holds the cells the cache stores: sheet "Sheet1" and the cells as "A1=5" or "B1=s:text"), the link pointing at `target`.
QByteArray linkedBook(const QString &rows, const QString &target, const QString &cache, const QString &names = QString())
{
    QByteArray zip = buildXlsx({worksheet(rows)});
    QMap<QString, QByteArray> parts;
    jp::readZip(zip, parts);
    QString cells;
    for (const QString &c : cache.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const QString ref = c.section(QLatin1Char('='), 0, 0), v = c.section(QLatin1Char('='), 1);
        quint32 r = 0, col = 0;
        parseCellRef(ref, &r, &col);
        cells += QStringLiteral("<row r=\"%1\"><cell r=\"%2\"%3><v>%4</v></cell></row>").arg(r + 1).arg(ref, v.startsWith(QLatin1String("s:")) ? QStringLiteral(" t=\"str\"") : QString(), v.startsWith(QLatin1String("s:")) ? v.mid(2) : v);
    }
    parts[QStringLiteral("xl/externalLinks/externalLink1.xml")] =
        ("<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><externalBook r:id=\"rId1\"><sheetNames><sheetName val=\"Sheet1\"/></sheetNames>"
         + (names.isEmpty() ? QString() : QStringLiteral("<definedNames>%1</definedNames>").arg(names)) + "<sheetDataSet><sheetData sheetId=\"0\">" + cells + "</sheetData></sheetDataSet></externalBook></externalLink>").toUtf8();
    parts[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")] =
        ("<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLinkPath\" Target=\"" + target.toHtmlEscaped()
         + "\" TargetMode=\"External\"/></Relationships>").toUtf8();
    parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", "<Override PartName=\"/xl/externalLinks/externalLink1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml\"/></Types>");
    parts[QStringLiteral("xl/_rels/workbook.xml.rels")].replace("</Relationships>", "<Relationship Id=\"rIdEx\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLink\" Target=\"externalLinks/externalLink1.xml\"/></Relationships>");
    parts[QStringLiteral("xl/workbook.xml")].replace("</sheets>", "</sheets><externalReferences><externalReference r:id=\"rIdEx\"/></externalReferences>");
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(bytes);
    return true;
}

// A book with its links read (not live) over the folder its file would be in.
struct LinkedBook : Book {
    std::shared_ptr<ExternalBooks> links;
    bool openLinked(const QByteArray &zip, const QString &dir, CalcOptions options = CalcOptions())
    {
        QString why;
        if (!package.readLazy(zip, &why) || !book.open(package, &why)) return false;
        links = ExternalBooks::read(book, dir);
        if (!links) return false;
        links->setCheckInterval(0);
        options.keepApart = true;
        options.workOutWhatHasNoResult = true;
        options.externals = links;
        calc.reset(new Calculation(book, options));
        return calc->load();
    }
};

} // namespace

class SheetCalculationTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // Every formula is worked out from the constants, not from the results the file stored (these are wrong, or none), in the order they depend on each other, whatever
    // the order they are in the file.
    void formulasAreWorkedOutFromConstantsInDependencyOrder()
    {
        const QString rows = rowXml(1, cellXml("A1", "A2*2", "999") + constant("B1", "5") + cellXml("C1", "SUM(A1:B1)+D2", "0"))
            + rowXml(2, cellXml("A2", "A3+1") + cellXml("B2", "\"x\"&B3", "wrong", "str") + cellXml("D2", "B1*10"))
            + rowXml(3, constant("A3", "10") + cellXml("B3", "A1>1", "0", "b"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        QCOMPARE(b.at("A2"), QStringLiteral("n:11"));
        QCOMPARE(b.at("A1"), QStringLiteral("n:22"));
        QCOMPARE(b.at("D2"), QStringLiteral("n:50"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:77"));          // 22 + 5 + 50
        QCOMPARE(b.at("B3"), QStringLiteral("b:1"));
        QCOMPARE(b.at("B2"), QStringLiteral("s:xTRUE"));        // "x" and TRUE read as text, as & does
        QCOMPARE(b.at("B1"), QStringLiteral("n:5"));
        QCOMPARE(b.at("A3"), QStringLiteral("n:10"));
        QCOMPARE(b.calc->formulaCount(), qint64(6));
        QVERIFY(!b.calc->isDirty());
    }

    // A sheet that asks for the old rules (sheetPr transitionEvaluation) reads a text that is not a number as 0 in arithmetic; another sheet of the same workbook does not.
    void aSheetWithTheOldRulesReadsTextAsZeroInArithmetic()
    {
        const QString rows = rowXml(1, QStringLiteral("<c r=\"A1\" t=\"inlineStr\"><is><t>-</t></is></c>") + constant("B1", "70") + cellXml("C1", "A1+B1") + cellXml("D1", "-A1")
                                           + cellXml("E1", "B1*A1") + cellXml("F1", "A1&\"x\"") + cellXml("G1", "A1=0"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows, QString(), QStringLiteral("<sheetPr transitionEvaluation=\"1\" transitionEntry=\"1\"/>")), worksheet(rows)})));
        QVERIFY(settle(b).finished);
        Sheet s0, s1;
        QVERIFY(b.book.readSheet(0, &s0) && b.book.readSheet(1, &s1));
        QVERIFY(s0.transitionEvaluation && s0.transitionEntry);
        QVERIFY(!s1.transitionEvaluation && !s1.transitionEntry);
        QCOMPARE(b.at("C1"), QStringLiteral("n:70"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:0"));
        QCOMPARE(b.at("E1"), QStringLiteral("n:0"));
        QCOMPARE(b.at("F1"), QStringLiteral("s:-x"));      // joining is not arithmetic
        QCOMPARE(b.at("G1"), QStringLiteral("b:0"));       // and comparing is left as it is
        QCOMPARE(b.at("C1", 1), QStringLiteral("e:#VALUE!"));
        QCOMPARE(b.at("D1", 1), QStringLiteral("e:#VALUE!"));
        QCOMPARE(b.at("E1", 1), QStringLiteral("e:#VALUE!"));
    }

    // A slice can be ended by the clock as well as by work: with a time that has passed at once, each call works out one formula and goes on from there, and the values it ends with are
    // those of a whole recalculation; with a long time it is whole in one call.
    void aSliceCanBeGivenATimeAsWellAsWork()
    {
        QString rows;
        for (int i = 1; i <= 400; ++i) rows += rowXml(i, constant(QStringLiteral("A%1").arg(i), QString::number(i)) + cellXml(QStringLiteral("B%1").arg(i), QStringLiteral("A%1*2").arg(i)));
        Book whole, sliced, quick;
        QVERIFY(whole.open(buildXlsx({worksheet(rows)})) && sliced.open(buildXlsx({worksheet(rows)})) && quick.open(buildXlsx({worksheet(rows)})));
        QVERIFY(whole.calc->recalculate().finished);
        int slices = 0;
        qint64 evaluated = 0;
        while (true) {
            const Calculation::Progress p = sliced.calc->recalculate(0, nullptr, 1);   // (a microsecond: gone before the next formula)
            ++slices;
            evaluated += p.evaluated;
            QVERIFY(p.evaluated >= 1 || p.finished);
            if (p.finished) break;
            QVERIFY(slices < 100000);
        }
        // (The clock ends the slices: more than one call was needed. How many depends on how many formulas a machine works out within a microsecond: about 400 here, 82 on a
        // faster one; so the count is not held to more than that.)
        QVERIFY2(slices >= 2, qPrintable(QString::number(slices)));
        QCOMPARE(evaluated, whole.calc->formulaCount());
        for (int i = 1; i <= 400; ++i) QCOMPARE(sliced.at(QStringLiteral("B%1").arg(i)), whole.at(QStringLiteral("B%1").arg(i)));
        // a long time: all of it in one call
        const Calculation::Progress p = quick.calc->recalculate(0, nullptr, 60 * 1000 * 1000);
        QVERIFY(p.finished);
        QCOMPARE(p.evaluated, quick.calc->formulaCount());
    }

    // A running balance of a hundred thousand rows, each reading the one below it, so that the first has to wait for all the others: the stack is explicit, and each formula is
    // worked out twice at the most.
    void aRunningBalanceOfAHundredThousandRowsDoesNotOverflowTheStack()
    {
        const int n = 100000;
        QString rows;
        rows.reserve(n * 60);
        for (int i = 1; i < n; ++i) rows += rowXml(i, cellXml(QStringLiteral("A%1").arg(i), QStringLiteral("A%1+1").arg(i + 1)));
        rows += rowXml(n, constant(QStringLiteral("A%1").arg(n), "1"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        QCOMPARE(b.at("A1"), QStringLiteral("n:100000"));
        QCOMPARE(b.at("A50000"), QStringLiteral("n:50001"));
        QCOMPARE(b.at("A99999"), QStringLiteral("n:2"));
        QVERIFY2(p.evaluated <= 2 * (n - 1), qPrintable(QString::number(p.evaluated)));
        QVERIFY2(p.deepest >= n - 1, qPrintable(QString::number(p.deepest)));
        // the same, each reading the one above: in file order each is worked out once
        QString down;
        down += rowXml(1, constant("A1", "1"));
        for (int i = 2; i <= n; ++i) down += rowXml(i, cellXml(QStringLiteral("A%1").arg(i), QStringLiteral("A%1+1").arg(i - 1)));
        Book c;
        QVERIFY(c.open(buildXlsx({worksheet(down)})));
        const Calculation::Progress q = settle(c);
        QCOMPARE(c.at(QStringLiteral("A%1").arg(n)), QStringLiteral("n:100000"));
        QCOMPARE(q.evaluated, qint64(n - 1));
    }

    // A circle of formulas gets the result Excel gives it, 0, as does a formula that reads itself, and a formula that reads a block that holds it; what reads a circle reads
    // that 0, and is no part of it.
    void circularReferencesAreFoundAndGiveZero()
    {
        const QString rows = rowXml(1, cellXml("A1", "B1+1") + cellXml("B1", "A1+1") + cellXml("C1", "A1+10") + cellXml("D1", "D1+1") + cellXml("E1", "SUM(F1:F3)"))
            + rowXml(2, cellXml("F2", "E1+1") + constant("F1", "4") + cellXml("G2", "C1*2"))
            + rowXml(3, cellXml("A3", "B3") + cellXml("B3", "C3") + cellXml("C3", "A3") + cellXml("D3", "A3+B3+C3+1"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        for (const char *ref : {"A1", "B1", "D1", "E1", "F2", "A3", "B3", "C3"}) {
            QVERIFY2(b.circular(QString::fromLatin1(ref)), ref);
            QCOMPARE(b.at(QString::fromLatin1(ref)), QStringLiteral("n:0"));
        }
        for (const char *ref : {"C1", "G2", "D3"}) QVERIFY2(!b.circular(QString::fromLatin1(ref)), ref);
        QCOMPARE(b.at("C1"), QStringLiteral("n:10"));
        QCOMPARE(b.at("G2"), QStringLiteral("n:20"));
        QCOMPARE(b.at("D3"), QStringLiteral("n:1"));
        QCOMPARE(p.circular, qint64(8));
        // breaking a circle by an edit works the cells out
        QVERIFY(b.set("B1", Value::number(5)));
        const Calculation::Progress q = settle(b);
        QVERIFY(q.finished);
        QCOMPARE(b.at("A1"), QStringLiteral("n:6"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:16"));
        QVERIFY(!b.circular("A1"));
    }

    // NOW is read once for a recalculation: every NOW in it is one moment, and TODAY is its day; the next recalculation reads it again. With a time given, that is the time.
    void theClockIsReadOncePerRecalculation()
    {
        QString cells, row2;
        for (int i = 0; i < 300; ++i) {
            const QString ref = QStringLiteral("%1").arg(i + 1);
            cells += rowXml(i + 1, cellXml("A" + ref, "NOW()") + cellXml("B" + ref, "NOW()=A" + ref) + cellXml("C" + ref, "AND(NOW()-TODAY()>=0,NOW()-TODAY()<1)") + cellXml("D" + ref, "A" + ref + "-TODAY()"));
        }
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(cells)})));
        settle(b);
        const double first = b.calc->cell(0, 0, 0).number();
        QVERIFY(first > 45292);
        for (quint32 r = 0; r < 300; ++r) {
            QCOMPARE(b.calc->cell(0, r, 0).number(), first);
            QCOMPARE(b.calc->cell(0, r, 1).debug(), QStringLiteral("b:1"));
            QCOMPARE(b.calc->cell(0, r, 2).debug(), QStringLiteral("b:1"));
            const double fraction = b.calc->cell(0, r, 3).number();
            QVERIFY(fraction >= 0 && fraction < 1);
        }
        // the next recalculation reads the clock again (the volatile formulas are worked out again)
        const Calculation::Progress p = settle(b);
        QCOMPARE(p.evaluated, qint64(1200));
        QVERIFY(b.calc->cell(0, 0, 0).number() >= first);   // (a clock may tick once in fifteen milliseconds: the reading is again, not before)
        QCOMPARE(b.calc->cell(0, 299, 0).number(), b.calc->cell(0, 0, 0).number());
        // a time that is given is the time
        CalcOptions fixed;
        fixed.now = 45366.5;
        Book c;
        QVERIFY(c.open(buildXlsx({worksheet(cells)}), fixed));
        settle(c);
        QCOMPARE(c.at("A1"), QStringLiteral("n:45366.5"));
        QCOMPARE(c.at("D7"), QStringLiteral("n:0.5"));
    }

    // A recalculation can be done in slices, each of about the work it is given; it ends with the values a whole one gives, and a slice does not start over what an earlier one did.
    void aRecalculationRunsInSlicesAndEndsWithTheSameValues()
    {
        QString rows;
        for (int i = 1; i <= 20000; ++i) rows += rowXml(i, constant(QStringLiteral("A%1").arg(i), QString::number(i)) + cellXml(QStringLiteral("B%1").arg(i), QStringLiteral("A%1*2").arg(i)) + cellXml(QStringLiteral("C%1").arg(i), QStringLiteral("B%1+SUM(A1:A10)").arg(i)));
        Book whole, sliced;
        QVERIFY(whole.open(buildXlsx({worksheet(rows)})));
        QVERIFY(sliced.open(buildXlsx({worksheet(rows)})));
        settle(whole);
        int slices = 0;
        qint64 evaluated = 0;
        for (;;) {
            const Calculation::Progress p = sliced.calc->recalculate(3000);
            evaluated += p.evaluated;
            ++slices;
            QVERIFY(slices < 100000);
            if (p.finished) break;
            QVERIFY(sliced.calc->isDirty());
        }
        QVERIFY2(slices > 5, qPrintable(QString::number(slices)));
        QCOMPARE(evaluated, qint64(40000));        // each formula once
        for (int i = 1; i <= 20000; i += 997) {
            const QString ref = QStringLiteral("C%1").arg(i);
            QCOMPARE(sliced.at(ref), whole.at(ref));
        }
        QCOMPARE(sliced.at("C20000"), QStringLiteral("n:%1").arg(40000 + 55));
    }

    // A recalculation that is stopped leaves the values it has, and the formulas it did not get to still to be worked out; running it again finishes it, with no formula
    // worked out twice that was done.
    void aRecalculationCanBeCancelledAndFinishedLater()
    {
        QString rows;
        for (int i = 1; i <= 5000; ++i) rows += rowXml(i, constant(QStringLiteral("A%1").arg(i), QString::number(i)) + cellXml(QStringLiteral("B%1").arg(i), QStringLiteral("A%1+1").arg(i)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        std::atomic<bool> stop{false};
        const Calculation::Progress p = b.calc->recalculate(500, &stop);
        QVERIFY(!p.finished && !p.cancelled);
        stop = true;
        const Calculation::Progress q = b.calc->recalculate(0, &stop);
        QVERIFY(q.cancelled && !q.finished);
        QVERIFY(b.calc->isDirty());
        stop = false;
        const Calculation::Progress r = b.calc->recalculate(0, &stop);
        QVERIFY(r.finished && !r.cancelled);
        QCOMPARE(p.evaluated + q.evaluated + r.evaluated, qint64(5000));
        QCOMPARE(b.at("B1"), QStringLiteral("n:2"));
        QCOMPARE(b.at("B5000"), QStringLiteral("n:5001"));
        QVERIFY(!b.calc->isDirty());
    }

    // An edit works out what depends on the cell and nothing else: the work is the formulas that read it, and those that read them, whatever else the workbook holds.
    void anEditRecalculatesOnlyWhatDependsOnIt()
    {
        QString rows;
        for (int i = 1; i <= 1000; ++i)
            rows += rowXml(i, constant(QStringLiteral("A%1").arg(i), QString::number(i)) + cellXml(QStringLiteral("B%1").arg(i), QStringLiteral("A%1*2").arg(i))
                              + (i == 1 ? cellXml("C1", "SUM(B1:B1000)") + cellXml("D1", "C1+1") + cellXml("E1", "IF(D1>0,\"up\",\"down\")") : QString())
                              + cellXml(QStringLiteral("G%1").arg(i), QStringLiteral("A%1+1000").arg(i)));
        for (int i = 1001; i <= 6000; ++i) rows += rowXml(i, cellXml(QStringLiteral("H%1").arg(i), QStringLiteral("%1*3").arg(i)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        QCOMPARE(b.at("C1"), QStringLiteral("n:%1").arg(1000 * 1001));
        QCOMPARE(b.calc->formulaCount(), qint64(1000 + 1000 + 3 + 5000));
        // an input that three formulas depend on, one a block, one on it: B5, then C1, then D1 and E1
        QVERIFY(b.set("A5", Value::number(100)));
        QCOMPARE(b.calc->dirtyCount(), qint64(5));       // B5, G5, C1, D1, E1
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        QCOMPARE(p.evaluated, qint64(5));
        QCOMPARE(b.at("B5"), QStringLiteral("n:200"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:%1").arg(1000 * 1001 + 190));
        QCOMPARE(b.at("D1"), QStringLiteral("n:%1").arg(1000 * 1001 + 191));
        QCOMPARE(b.at("G5"), QStringLiteral("n:1100"));
        // a formula put in a cell: it and what reads it
        QVERIFY(b.setFormula("A7", "A8+1"));
        QCOMPARE(b.calc->dirtyCount(), qint64(6));       // A7, B7, G7, C1, D1, E1
        const Calculation::Progress q = settle(b);
        QCOMPARE(q.evaluated, qint64(6));
        QCOMPARE(b.at("A7"), QStringLiteral("n:9"));
        QCOMPARE(b.at("B7"), QStringLiteral("n:18"));
        QCOMPARE(b.calc->formulaCount(), qint64(1000 + 1000 + 3 + 5000 + 1));
        // a formula's cell made a constant: what read it is worked out, and it is no formula
        QVERIFY(b.set("B9", Value::number(1)));
        const Calculation::Progress r = settle(b);
        QCOMPARE(r.evaluated, qint64(3));                  // C1, D1, E1
        QCOMPARE(b.at("B9"), QStringLiteral("n:1"));
        QVERIFY(b.at("C1") != QStringLiteral("n:%1").arg(1000 * 1001 + 190));
        // an empty cell inside a block that is read gets a value; a cell cleared
        QVERIFY(b.setFormula("J1", "SUM(K1:K1048576)"));
        settle(b);
        QCOMPARE(b.at("J1"), QStringLiteral("n:0"));
        QVERIFY(b.set("K1000000", Value::number(7)));
        QCOMPARE(b.calc->dirtyCount(), qint64(1));
        settle(b);
        QCOMPARE(b.at("J1"), QStringLiteral("n:7"));
        QVERIFY(b.calc->clearCell(0, b.row("K1000000"), b.col("K1000000")));
        settle(b);
        QCOMPARE(b.at("J1"), QStringLiteral("n:0"));
        // a text, a boolean, and an error as inputs
        QVERIFY(b.setFormula("L1", "A1&\"-\"&M1"));
        QVERIFY(b.set("M1", Value::text("abc")));
        settle(b);
        QCOMPARE(b.at("L1"), QStringLiteral("s:1-abc"));
        QVERIFY(b.set("M1", Value::error(ErrorKind::NA)));
        settle(b);
        QCOMPARE(b.at("L1"), QStringLiteral("e:#N/A"));
        QVERIFY(!b.setFormula("L2", "1+"));                // text that is no formula changes nothing
        QCOMPARE(b.at("L2"), QStringLiteral("-"));
        QVERIFY(!b.calc->isDirty());
    }

    // An edit at the end of a chain of a hundred thousand formulas works them out once each, in the order they depend on each other, whichever way the chain runs.
    void anEditAtTheEndOfALongChainWorksEachFormulaOutOnce()
    {
        const int n = 100000;
        QString down, up;
        down += rowXml(1, constant("A1", "1"));
        for (int i = 2; i <= n; ++i) down += rowXml(i, cellXml(QStringLiteral("A%1").arg(i), QStringLiteral("A%1+1").arg(i - 1)));
        for (int i = 1; i < n; ++i) up += rowXml(i, cellXml(QStringLiteral("A%1").arg(i), QStringLiteral("A%1+1").arg(i + 1)));
        up += rowXml(n, constant(QStringLiteral("A%1").arg(n), "1"));
        Book d, u;
        QVERIFY(d.open(buildXlsx({worksheet(down)})));
        QVERIFY(u.open(buildXlsx({worksheet(up)})));
        settle(d);
        settle(u);
        QVERIFY(d.set("A1", Value::number(5)));
        QCOMPARE(d.calc->dirtyCount(), qint64(n - 1));
        const Calculation::Progress p = settle(d);
        QCOMPARE(p.evaluated, qint64(n - 1));
        QCOMPARE(d.at(QStringLiteral("A%1").arg(n)), QStringLiteral("n:%1").arg(n + 4));
        QVERIFY(u.set(QStringLiteral("A%1").arg(n), Value::number(5)));
        QCOMPARE(u.calc->dirtyCount(), qint64(n - 1));
        const Calculation::Progress q = settle(u);
        QCOMPARE(q.evaluated, qint64(n - 1));
        QCOMPARE(u.at("A1"), QStringLiteral("n:%1").arg(n + 4));
        QVERIFY2(q.deepest <= 2, qPrintable(QString::number(q.deepest)));
    }

    // Edits, in any number and order, leave the values a whole recalculation gives: a grid of formulas that read cells and blocks of cells wherever they are (but never in a
    // circle), edited over and over, is the same after each recalculation as it is after working out every formula again. The formulas read through INDEX and the range
    // operator (a block made of references that functions give), through SUMIF and AVERAGEIF with a sum range shorter than the range, and through defined names (of blocks,
    // of other names, of OFFSET, of INDEX, and of a volatile formula).
    void editsLeaveWhatAWholeRecalculationGives()
    {
        const int rows = 24, cols = 7, cellsN = rows * cols;
        QRandomGenerator rng(20261025);
        // a rank for every cell: a formula reads only cells of lower rank, so there is no circle, whatever the places
        std::vector<int> rank(static_cast<size_t>(cellsN));
        for (int i = 0; i < cellsN; ++i) rank[size_t(i)] = i;
        for (int i = cellsN - 1; i > 0; --i) std::swap(rank[size_t(i)], rank[size_t(rng.bounded(quint32(i + 1)))]);
        auto name = [&](int r, int c) { return QStringLiteral("%1%2").arg(QChar(QLatin1Char('A' + c))).arg(r + 1); };
        auto colName = [&](int c) { return QString(QChar(QLatin1Char('A' + c))); };
        auto lower = [&](int r, int c) {
            std::vector<QPair<int, int>> ok;
            for (int rr = 0; rr < rows; ++rr)
                for (int cc = 0; cc < cols; ++cc)
                    if (rank[size_t(rr * cols + cc)] < rank[size_t(r * cols + c)]) ok.push_back({rr, cc});
            return ok;
        };
        auto allLower = [&](int r1, int c1, int r2, int c2, int r, int c) {
            for (int rr = r1; rr <= r2; ++rr)
                for (int cc = c1; cc <= c2; ++cc)
                    if (rank[size_t(rr * cols + cc)] >= rank[size_t(r * cols + c)]) return false;
            return true;
        };
        // the names, and the cells each one stands for
        struct NamedCells {
            QString name, formula;
            int r1, c1, r2, c2;
            bool block;
        };
        const std::vector<NamedCells> names = {
            {QStringLiteral("nBlock"), QStringLiteral("Sheet1!$B$3:$D$5"), 2, 1, 4, 3, true},
            {QStringLiteral("nCell"), QStringLiteral("Sheet1!$A$2"), 1, 0, 1, 0, false},
            {QStringLiteral("nOff"), QStringLiteral("OFFSET(Sheet1!$A$1,5,1,2,2)"), 5, 1, 6, 2, true},
            {QStringLiteral("nNest"), QStringLiteral("nBlock"), 2, 1, 4, 3, true},
            {QStringLiteral("nVol"), QStringLiteral("RAND()*0+Sheet1!$E$2"), 1, 4, 1, 4, false},
            {QStringLiteral("nIdx"), QStringLiteral("INDEX(Sheet1!$A$1:$G$24,4,3)"), 3, 2, 3, 2, false},
            {QStringLiteral("nNow"), QStringLiteral("NOW()*4"), -1, -1, -1, -1, false},   // (reads no cell; the time is set for each step, so that it is what it is worked out from)
        };
        QString definedNames;
        for (const NamedCells &n : names) definedNames += QStringLiteral("<definedName name=\"%1\">%2</definedName>").arg(n.name, n.formula.toHtmlEscaped());
        auto refOf = [&](int r, int c) {
            // a cell of lower rank, or a block of them
            const std::vector<QPair<int, int>> ok = lower(r, c);
            if (ok.empty()) return QString();
            const QPair<int, int> p = ok[rng.bounded(quint32(ok.size()))];
            if (rng.bounded(3) == 0) {
                for (int attempt = 0; attempt < 8; ++attempt) {
                    const int r2 = qMin(rows - 1, p.first + int(rng.bounded(5))), c2 = qMin(cols - 1, p.second + int(rng.bounded(3)));
                    if (allLower(p.first, p.second, r2, c2, r, c)) return name(p.first, p.second) + QLatin1Char(':') + name(r2, c2);
                }
            }
            return name(p.first, p.second);
        };
        // a block of cells of lower rank, of more than one cell
        auto rectOf = [&](int r, int c, int *r1, int *c1, int *r2, int *c2) {
            const std::vector<QPair<int, int>> ok = lower(r, c);
            for (int attempt = 0; attempt < 12 && !ok.empty(); ++attempt) {
                const QPair<int, int> p = ok[rng.bounded(quint32(ok.size()))];
                *r1 = p.first;
                *c1 = p.second;
                *r2 = qMin(rows - 1, *r1 + 1 + int(rng.bounded(4)));
                *c2 = qMin(cols - 1, *c1 + int(rng.bounded(3)));
                if ((*r2 > *r1 || *c2 > *c1) && allLower(*r1, *c1, *r2, *c2, r, c)) return true;
            }
            return false;
        };
        auto formulaFor = [&](int r, int c) {
            const QString a = refOf(r, c);
            if (a.isEmpty()) return QStringLiteral("%1").arg(1 + int(rng.bounded(9)));
            const QString b = refOf(r, c);
            const int kind = int(rng.bounded(16));
            int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
            switch (kind) {
            case 7:   // a block from a cell to the cell a function gives
                if (rectOf(r, c, &r1, &c1, &r2, &c2)) return QStringLiteral("SUM(%1:INDEX(%2:%2,%3))").arg(name(r1, c1), colName(c2)).arg(r2 + 1);
                break;
            case 8:   // a block from the cell a function gives to the cell another gives
                if (rectOf(r, c, &r1, &c1, &r2, &c2)) return QStringLiteral("MAX(INDEX(%1:%1,%2):INDEX(%3:%3,%4))").arg(colName(c1)).arg(r1 + 1).arg(colName(c2)).arg(r2 + 1);
                break;
            case 9: case 10:   // SUMIF and AVERAGEIF with a sum range of one cell, which is the shape of the range
                if (rectOf(r, c, &r1, &c1, &r2, &c2)) {
                    for (int attempt = 0; attempt < 12; ++attempt) {
                        const int sr = int(rng.bounded(quint32(rows - (r2 - r1)))), sc = int(rng.bounded(quint32(cols - (c2 - c1))));
                        if (!allLower(sr, sc, sr + (r2 - r1), sc + (c2 - c1), r, c)) continue;
                        const QString range = name(r1, c1) + QLatin1Char(':') + name(r2, c2);
                        return kind == 9 ? QStringLiteral("SUMIF(%1,\">3\",%2)").arg(range, name(sr, sc)) : QStringLiteral("IFERROR(AVERAGEIF(%1,\">=0\",%2),-1)").arg(range, name(sr, sc));
                    }
                }
                break;
            case 11: case 12: case 13: {   // a defined name, if the cells it stands for are all of lower rank
                std::vector<const NamedCells *> usable;
                for (const NamedCells &n : names)
                    if (n.r1 < 0 || allLower(n.r1, n.c1, n.r2, n.c2, r, c)) usable.push_back(&n);
                if (usable.empty()) break;
                const NamedCells &n = *usable[rng.bounded(quint32(usable.size()))];
                if (!n.block) return QStringLiteral("%1*2+%2").arg(n.name, a.contains(':') ? QStringLiteral("COUNT(%1)").arg(a) : a);
                return kind == 11 ? QStringLiteral("SUM(%1)+1").arg(n.name) : QStringLiteral("MAX(%1,%2)").arg(n.name, a.contains(':') ? QStringLiteral("MIN(%1)").arg(a) : a);
            }
            default: break;
            }
            switch (kind % 7) {
            case 0: return QStringLiteral("SUM(%1)+1").arg(a);
            case 1: return QStringLiteral("%1*2").arg(a.contains(':') ? QStringLiteral("MAX(%1)").arg(a) : a);
            case 2: return QStringLiteral("IF(SUM(%1)>10,SUM(%2),-1)").arg(a, b.isEmpty() ? a : b);
            case 3: return QStringLiteral("COUNT(%1)+SUM(%2)").arg(a, b.isEmpty() ? a : b);
            case 4: return QStringLiteral("AVERAGE(%1,%2)").arg(a, b.isEmpty() ? a : b);
            case 5: return QStringLiteral("IFERROR(1/SUM(%1),0)").arg(a);
            default: return QStringLiteral("SUM(%1)-MIN(%2)").arg(a, b.isEmpty() ? a : b);
            }
        };
        QString sheet;
        for (int r = 0; r < rows; ++r) {
            QString cellsXml;
            for (int c = 0; c < cols; ++c)
                if (rng.bounded(3) == 0) cellsXml += constant(name(r, c), QString::number(int(rng.bounded(20))));
                else cellsXml += cellXml(name(r, c), formulaFor(r, c));
            sheet += rowXml(r + 1, cellsXml);
        }
        Book b;
        CalcOptions at;
        at.now = 45000;
        QVERIFY(b.open(buildXlsx({worksheet(sheet)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), definedNames), at));
        settle(b);
        auto snapshot = [&]() {
            QStringList all;
            for (int r = 0; r < rows; ++r)
                for (int c = 0; c < cols; ++c) all << b.calc->cell(0, quint32(r), quint32(c)).debug();
            return all;
        };
        for (int step = 0; step < 600; ++step) {
            b.calc->setNow(45000.0 + 0.25 * step);   // (a day number a step: what reads NOW, through a name or not, is worked out again)
            const int edits = 1 + int(rng.bounded(3));
            for (int e = 0; e < edits; ++e) {
                const int r = int(rng.bounded(rows)), c = int(rng.bounded(cols));
                switch (rng.bounded(4)) {
                case 0: QVERIFY(b.set(name(r, c), Value::number(int(rng.bounded(20))))); break;
                case 1: QVERIFY(b.setFormula(name(r, c), formulaFor(r, c))); break;
                case 2: QVERIFY(b.set(name(r, c), Value::text(QStringLiteral("t")))); break;
                default: QVERIFY(b.calc->clearCell(0, quint32(r), quint32(c))); break;
                }
            }
            // sometimes a slice at a time, sometimes stopped part of the way and then finished
            if (rng.bounded(4) == 0) {
                std::atomic<bool> stop{false};
                b.calc->recalculate(1 + qint64(rng.bounded(30)), &stop);
                if (rng.bounded(2)) {
                    stop = true;
                    b.calc->recalculate(0, &stop);
                }
            }
            QVERIFY(b.calc->recalculate().finished);
            const QStringList incremental = snapshot();
            b.calc->invalidateAll();
            QVERIFY(b.calc->recalculate().finished);
            const QStringList whole = snapshot();
            if (incremental != whole) {
                QString first;
                for (int i = 0; i < incremental.size() && first.isEmpty(); ++i)
                    if (incremental[i] != whole[i]) first = QStringLiteral("%1: %2 after the edits, %3 after a whole recalculation").arg(name(i / cols, i % cols), incremental[i], whole[i]);
                QFAIL(qPrintable(QStringLiteral("after edit %1 the values differ from a whole recalculation: %2").arg(step).arg(first)));
            }
        }
    }

    // The same with circles: formulas that read cells and blocks of cells wherever they are, edited so that circles are made, joined, and broken, are the same after each
    // recalculation (the value of each cell, and whether it is in a circle) as they are after working out every formula again. A circle is found by what the formulas read, with
    // the values of what is not in it, not by the order the work was done in.
    void circlesMadeAndBrokenLeaveWhatAWholeRecalculationGives()
    {
        const int rows = 4, cols = 4;
        qint64 circles = 0;
        for (int seed = 0; seed < 4; ++seed) {
            QRandomGenerator rng(quint32(20261026 + seed));
            auto name = [&](int r, int c) { return QStringLiteral("%1%2").arg(QChar(QLatin1Char('A' + c))).arg(r + 1); };
            auto cell = [&]() { return name(int(rng.bounded(rows)), int(rng.bounded(cols))); };
            auto block = [&]() {
                const int r1 = int(rng.bounded(rows)), c1 = int(rng.bounded(cols));
                return name(r1, c1) + QLatin1Char(':') + name(qMin(rows - 1, r1 + int(rng.bounded(3))), qMin(cols - 1, c1 + int(rng.bounded(3))));
            };
            auto formulaFor = [&]() {
                switch (rng.bounded(18)) {
                case 0: return QStringLiteral("%1+1").arg(cell());
                case 1: return QStringLiteral("SUM(%1)").arg(block());
                case 2: return QStringLiteral("IF(ISNUMBER(%1),%1,%2)").arg(cell(), cell());
                case 3: return QStringLiteral("IF(%1=\"\",%2,1)").arg(cell(), cell());
                case 4: return QStringLiteral("MAX(%1)").arg(block());
                case 5: return QStringLiteral("IFERROR(%1,0)").arg(cell());
                case 6: return QStringLiteral("%1&\"a\"").arg(cell());
                case 7: return QStringLiteral("INDEX(%1,1,1)").arg(block());
                case 8: return QStringLiteral("COUNT(%1)+1").arg(block());
                case 9: return QStringLiteral("IF(%1>3,%2,2)").arg(cell(), cell());
                case 10: return QStringLiteral("INDIRECT(\"%1\")+1").arg(cell());
                case 11: return QStringLiteral("IF(%1<2,%2,%3)").arg(cell(), cell(), cell());
                case 12: return QStringLiteral("SUM(nCorner)+1");
                case 13: return QStringLiteral("MAX(nBlock)");
                case 14: return QStringLiteral("SUM(%1:INDEX(%2:%2,%3))").arg(cell(), QString(QChar(QLatin1Char('A' + int(rng.bounded(cols))))), QString::number(1 + int(rng.bounded(rows))));
                case 15: return QStringLiteral("IF(%1=\"\",%2,%3)").arg(cell(), cell(), cell());
                case 16: return QStringLiteral("SUMIF(%1,\">1\",%2)").arg(block(), cell());
                default: return QStringLiteral("MIN(%1,%2)").arg(cell(), cell());
                }
            };
            QString sheet;
            for (int r = 0; r < rows; ++r) {
                QString cellsXml;
                for (int c = 0; c < cols; ++c)
                    if (rng.bounded(4) == 0) cellsXml += constant(name(r, c), QString::number(int(rng.bounded(10))));
                    else cellsXml += cellXml(name(r, c), formulaFor());
                sheet += rowXml(r + 1, cellsXml);
            }
            Book b;
            QVERIFY(b.open(buildXlsx({worksheet(sheet)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(),
                                     QStringLiteral("<definedName name=\"nCorner\">Sheet1!$A$1</definedName><definedName name=\"nBlock\">Sheet1!$B$2:$C$3</definedName>"))));
            settle(b);
            auto snapshot = [&]() {
                QStringList all;
                for (int r = 0; r < rows; ++r)
                    for (int c = 0; c < cols; ++c) all << b.calc->cell(0, quint32(r), quint32(c)).debug() + (b.circular(name(r, c)) ? QStringLiteral("@circle") : QString());
                return all;
            };
            for (int step = 0; step < 700; ++step) {
                const int edits = 1 + int(rng.bounded(2));
                QStringList what;
                for (int e = 0; e < edits; ++e) {
                    const int r = int(rng.bounded(rows)), c = int(rng.bounded(cols));
                    switch (rng.bounded(4)) {
                    case 0: QVERIFY(b.set(name(r, c), Value::number(int(rng.bounded(10))))); what << name(r, c) + QStringLiteral(" number"); break;
                    case 1: {
                        const QString f = formulaFor();
                        QVERIFY(b.setFormula(name(r, c), f));
                        what << name(r, c) + QStringLiteral(" =") + f;
                        break;
                    }
                    case 2: QVERIFY(b.set(name(r, c), Value::text(QStringLiteral("t")))); what << name(r, c) + QStringLiteral(" text"); break;
                    default: QVERIFY(b.calc->clearCell(0, quint32(r), quint32(c))); what << name(r, c) + QStringLiteral(" cleared"); break;
                    }
                }
                if (rng.bounded(4) == 0) {
                    std::atomic<bool> stop{false};
                    b.calc->recalculate(1 + qint64(rng.bounded(30)), &stop);
                    if (rng.bounded(2)) {
                        stop = true;
                        b.calc->recalculate(0, &stop);
                    }
                }
                QVERIFY(b.calc->recalculate().finished);
                const QStringList incremental = snapshot();
                b.calc->invalidateAll();
                const Calculation::Progress whole = b.calc->recalculate();
                QVERIFY(whole.finished);
                circles += whole.circular;
                const QStringList fresh = snapshot();
                if (incremental != fresh) {
                    QString first;
                    for (int i = 0; i < incremental.size() && first.isEmpty(); ++i)
                        if (incremental[i] != fresh[i]) first = QStringLiteral("%1: %2 after the edits, %3 after a whole recalculation").arg(name(i / cols, i % cols), incremental[i], fresh[i]);
                    QFAIL(qPrintable(QStringLiteral("seed %1, after edit %2 (%3) the values differ from a whole recalculation: %4").arg(seed).arg(step).arg(what.join(QStringLiteral("; ")), first)));
                }
            }
        }
        QVERIFY2(circles > 500, qPrintable(QStringLiteral("only %1 cells were in circles").arg(circles)));   // (the edits do make circles)
    }

    // The range operator over references that functions give makes a block the formula reads whole: an edit to a cell inside it, which no reference of the formula names,
    // reaches the formula.
    void aRangeMadeOfReferencesThatFunctionsGiveIsToldToTheGraph()
    {
        const QString rows = rowXml(1, constant("A1", "1") + constant("B1", "2") + constant("C1", "3") + cellXml("E1", "SUM(A1:INDEX(C:C,3))") + cellXml("F1", "SUM(INDEX(A:A,1):INDEX(C:C,3))"))
            + rowXml(2, constant("A2", "10") + constant("B2", "20") + constant("C2", "30")) + rowXml(3, constant("A3", "100") + constant("B3", "200") + constant("C3", "300"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        QCOMPARE(b.at("E1"), QStringLiteral("n:666"));
        QCOMPARE(b.at("F1"), QStringLiteral("n:666"));
        QVERIFY(b.set("B2", Value::number(1000)));   // inside the block, and in no column or cell the formulas name
        settle(b);
        QCOMPARE(b.at("E1"), QStringLiteral("n:1646"));
        QCOMPARE(b.at("F1"), QStringLiteral("n:1646"));
    }

    // SUMIF and AVERAGEIF with a sum range shorter than the range read the cells of the shape of the range, from the first of the sum range: those are what the formula reads. (The
    // others that take a range and a sum range, SUMIFS and the rest, give #VALUE! when the shapes differ, and read no more than they name.)
    void aSumRangeShorterThanTheRangeIsReadAsTheShapeOfTheRange()
    {
        const QString rows = rowXml(1, constant("A1", "1") + constant("B1", "10") + cellXml("D1", "SUMIF(A1:A3,\">0\",B1)") + cellXml("E1", "AVERAGEIF(A1:A3,\">0\",B1)") + cellXml("F1", "SUMIFS(B1,A1:A3,\">0\")")
                                           + cellXml("G1", "COUNTIFS(A1:A3,\">0\",B1:B2,\">0\")"))
            + rowXml(2, constant("A2", "2") + constant("B2", "20")) + rowXml(3, constant("A3", "3") + constant("B3", "30"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        QCOMPARE(b.at("D1"), QStringLiteral("n:60"));
        QCOMPARE(b.at("E1"), QStringLiteral("n:20"));
        QCOMPARE(b.at("F1"), QStringLiteral("e:#VALUE!"));
        QCOMPARE(b.at("G1"), QStringLiteral("e:#VALUE!"));
        QVERIFY(b.set("B3", Value::number(100)));   // read as the sum range's third cell, which is named by no reference
        settle(b);
        QCOMPARE(b.at("D1"), QStringLiteral("n:130"));
        QCOMPARE(b.at("E1"), QStringLiteral("n:%1").arg(130.0 / 3.0, 0, 'g', 15));
        QCOMPARE(b.at("F1"), QStringLiteral("e:#VALUE!"));
        QCOMPARE(b.at("G1"), QStringLiteral("e:#VALUE!"));
    }

    // A defined name that calls a function that changes by itself makes the formulas that use it change by themselves: they are worked out in every recalculation, as a formula
    // that calls RAND is, through a name of a name too; and kept apart, they are the volatile ones.
    void aNameThatCallsAVolatileFunctionMakesItsFormulasVolatile()
    {
        const QString rows = rowXml(1, constant("A1", "5") + cellXml("B1", "tn+A1", "1") + cellXml("C1", "tm*2+A1", "1") + cellXml("D1", "A1+1", "6") + cellXml("E1", "SUM(tp)", "5"));
        const QString names = QStringLiteral("<definedName name=\"tn\">RAND()</definedName><definedName name=\"tm\">tn</definedName><definedName name=\"tp\">Sheet1!$A$1:$A$2</definedName>");
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), names)));
        settle(b);
        const QString b1 = b.at("B1"), c1 = b.at("C1");
        const Calculation::Progress p = settle(b);   // nothing was edited
        QVERIFY2(p.evaluated >= 2, qPrintable(QStringLiteral("%1 formulas worked out again").arg(p.evaluated)));
        QVERIFY(b.at("B1") != b1);
        QVERIFY(b.at("C1") != c1);
        QCOMPARE(b.at("D1"), QStringLiteral("n:6"));
        CalcOptions apart;
        apart.keepApart = true;
        Book k;
        QVERIFY(k.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), names), apart));
        settle(k);
        QCOMPARE(k.calc->keptClass(0, k.row("B1"), k.col("B1")), 'V');
        QCOMPARE(k.calc->keptClass(0, k.row("C1"), k.col("C1")), 'V');
        QCOMPARE(k.calc->keptClass(0, k.row("D1"), k.col("D1")), char(0));
        QCOMPARE(k.calc->keptClass(0, k.row("E1"), k.col("E1")), char(0));
    }

    // A circle through a name is broken by an edit to what the name stands for: the formula that closed the circle told what it read through the name, though the circle stopped
    // its work, so the edit reaches it.
    void aCircleThroughANameIsBrokenByAnEditToWhatItReads()
    {
        const QString rows = rowXml(1, cellXml("A1", "D1+1") + cellXml("D1", "SUM(me)"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"me\">Sheet1!$A$1</definedName>"))));
        settle(b);
        QVERIFY(b.circular("A1") && b.circular("D1"));
        QVERIFY(b.set("A1", Value::number(5)));
        settle(b);
        QCOMPARE(b.at("A1"), QStringLiteral("n:5"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:5"));
        QVERIFY(!b.circular("D1"));
    }

    // What is in a circle is found from what the formulas read, with the values of what is not in it: a formula that reads a cell only when another is empty is no part of a circle
    // when the other holds something, however the work happens to be ordered; and when circles overlap, every formula of them is marked.
    void aCircleIsFoundByWhatIsReadAndEveryFormulaOfItIsMarked()
    {
        // A1 reads C1 only if B1 is empty, and B1 holds the text of D1 (the formula "x")
        const QString rows = rowXml(1, cellXml("A1", "IF(B1=\"\",C1,1)") + cellXml("B1", "D1") + cellXml("C1", "A1+1") + cellXml("D1", "\"x\""))
            + rowXml(3, cellXml("A3", "IF(ISNUMBER(B3),B3,C3)") + cellXml("B3", "A4*2") + cellXml("C3", "A3+1") + constant("A4", "5"))
            // the cycles A6-B6 and A6-C6 share A6; D6 reads them and is in none
            + rowXml(6, cellXml("A6", "B6+C6") + cellXml("B6", "A6") + cellXml("C6", "A6") + cellXml("D6", "A6+B6+C6+1"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        QCOMPARE(b.at("A1"), QStringLiteral("n:1"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:2"));
        QCOMPARE(b.at("A3"), QStringLiteral("n:10"));
        QCOMPARE(b.at("C3"), QStringLiteral("n:11"));
        for (const char *ref : {"A1", "B1", "C1", "A3", "B3", "C3", "D6"}) QVERIFY2(!b.circular(QString::fromLatin1(ref)), ref);
        for (const char *ref : {"A6", "B6", "C6"}) QVERIFY2(b.circular(QString::fromLatin1(ref)), ref);
        QCOMPARE(b.at("D6"), QStringLiteral("n:1"));
        // B5 reads the block that holds it, and the first cell of the block is an error: the error is the result, and nothing is read in a circle; whichever edit comes first
        const QString block = rowXml(1, cellXml("A1", "IF(X1=1,NA(),2)") + constant("X1", "0")) + rowXml(5, cellXml("B5", "MAX(A1:D6)")) + rowXml(6, constant("D6", "5"));
        for (int order = 0; order < 2; ++order) {
            Book c;
            QVERIFY(c.open(buildXlsx({worksheet(block)})));
            settle(c);
            QVERIFY(c.circular("B5"));            // (A1 is 2, and B5 reads itself)
            if (order == 0) {
                QVERIFY(c.set("D6", Value::number(6)));
                QVERIFY(c.set("X1", Value::number(1)));
            } else {
                QVERIFY(c.set("X1", Value::number(1)));
                QVERIFY(c.set("D6", Value::number(6)));
            }
            settle(c);
            QCOMPARE(c.at("B5"), QStringLiteral("e:#N/A"));
            QVERIFY(!c.circular("B5"));
        }
    }

    // A circle of a hundred thousand formulas, one of them reading a block that holds all the others, is found in time in proportion to its size (counted), not by going over the
    // others again for each.
    void aLongCircleIsFoundInTimeInProportionToItsSize()
    {
        const int n = 60000;
        QString rows;
        for (int i = 1; i < n; ++i) rows += rowXml(i, cellXml(QStringLiteral("A%1").arg(i), QStringLiteral("A%1+1").arg(i + 1)));
        rows += rowXml(n, cellXml(QStringLiteral("A%1").arg(n), QStringLiteral("SUM(A1:A%1)").arg(n - 1)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        QCOMPARE(p.circular, qint64(n));
        QVERIFY2(p.circleWork <= 10 * qint64(n), qPrintable(QStringLiteral("%1 steps to find a circle of %2").arg(p.circleWork).arg(n)));
        QVERIFY2(p.evaluated <= 4 * qint64(n), qPrintable(QString::number(p.evaluated)));
        QVERIFY(b.circular("A1") && b.circular(QStringLiteral("A%1").arg(n)));
        QVERIFY(b.set(QStringLiteral("A%1").arg(n), Value::number(5)));   // broken at the end: the others are worked out
        const Calculation::Progress q = settle(b);
        QCOMPARE(b.at("A1"), QStringLiteral("n:%1").arg(5 + n - 1));
        QVERIFY2(q.evaluated <= 4 * qint64(n), qPrintable(QString::number(q.evaluated)));
        QVERIFY(!b.circular("A1"));
    }

    // A volatile formula edited over and over is on the list of those worked out in every recalculation once, and a formula that is not volatile any more is not on it.
    void aVolatileFormulaEditedManyTimesIsListedOnce()
    {
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "RAND()") + cellXml("C1", "NOW()"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        for (int i = 0; i < 2000; ++i) QVERIFY(b.setFormula("B1", QStringLiteral("RAND()+%1").arg(i)));
        settle(b);
        QVERIFY2(b.calc->alwaysListed() <= 2, qPrintable(QString::number(b.calc->alwaysListed())));
        QVERIFY(b.setFormula("B1", "1+1"));
        QVERIFY(b.setFormula("C1", "A1+1"));
        settle(b);
        QCOMPARE(b.calc->alwaysListed(), qint64(0));
        const Calculation::Progress p = settle(b);
        QCOMPARE(p.evaluated, qint64(0));
    }

    // The text of a formula's value is let go of when the formula is gone or has another value: the slots it was in are free, and hold no string (what is held and what the slots
    // take are the same).
    void theTextsOfValuesThatAreGoneAreLetGoOf()
    {
        const int n = 300;
        QString rows;
        for (int i = 1; i <= n; ++i) rows += rowXml(i, constant(QStringLiteral("B%1").arg(i), "1") + cellXml(QStringLiteral("A%1").arg(i), QStringLiteral("IF(B%1=1,REPT(\"x\",30000),0)").arg(i)) + cellXml(QStringLiteral("C%1").arg(i), QStringLiteral("REPT(\"y\",30000)&%1").arg(i)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        QVERIFY2(b.calc->heldBytes() >= qint64(n) * 2 * 60000, qPrintable(QString::number(b.calc->heldBytes())));
        QVERIFY(b.calc->textSlotBytes() >= b.calc->heldBytes() - qint64(n) * 2 * 64);
        for (int i = 1; i <= n; ++i) {
            QVERIFY(b.set(QStringLiteral("B%1").arg(i), Value::number(0)));   // the value of A becomes a number
            QVERIFY(b.set(QStringLiteral("C%1").arg(i), Value::number(5)));   // and C is a constant
        }
        settle(b);
        QCOMPARE(b.at("A7"), QStringLiteral("n:0"));
        QVERIFY2(b.calc->heldBytes() < (1 << 20), qPrintable(QString::number(b.calc->heldBytes())));
        QVERIFY2(b.calc->textSlotBytes() < (1 << 20), qPrintable(QStringLiteral("%1 bytes of strings in the slots, %2 held").arg(b.calc->textSlotBytes()).arg(b.calc->heldBytes())));
    }

    // A formula that reads where its values say tells the graph what it read only when that is not what it told the last time: the formulas of a recalculation whose
    // references are as they were tell it nothing (counted, not timed), and one whose references moved tells it.
    void aFormulaWhoseReferencesAreAsTheyWereTellsTheGraphNothing()
    {
        const int n = 200;
        QString rows;
        for (int i = 1; i <= n; ++i) {
            QString cells = constant(QStringLiteral("A%1").arg(i), "1");
            cells += cellXml(QStringLiteral("M%1").arg(i), QStringLiteral("SUM(A1:INDEX(E:E,3))+%1").arg(i));    // the range operator over a reference a function gives
            cells += cellXml(QStringLiteral("N%1").arg(i), QStringLiteral("SUMIF(A1:A3,\">0\",B1)+%1").arg(i));    // a sum range of the shape of the range
            cells += cellXml(QStringLiteral("O%1").arg(i), QStringLiteral("SUM(blk)+%1").arg(i));                  // a name
            cells += cellXml(QStringLiteral("P%1").arg(i), QStringLiteral("INDIRECT(\"A\"&$K$1)+%1").arg(i));      // INDIRECT (volatile)
            rows += rowXml(i, cells + (i == 1 ? constant("K1", "2") + constant("B1", "5") + constant("E2", "3") : QString()));
        }
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"blk\">Sheet1!$A$1:$A$3</definedName>"))));
        settle(b);
        const qint64 first = b.calc->registrations();
        QVERIFY2(first >= 4 * n, qPrintable(QString::number(first)));   // each told what it read, as it was worked out
        // a recalculation of the volatile ones, and an edit to a cell the others read: everything is worked out again where it read the same
        const Calculation::Progress p = settle(b);
        QVERIFY(p.evaluated >= n);
        QVERIFY(b.set("A2", Value::number(7)));
        const Calculation::Progress q = settle(b);
        QVERIFY2(q.evaluated >= 4 * n, qPrintable(QString::number(q.evaluated)));
        QVERIFY2(b.calc->registrations() == first, qPrintable(QStringLiteral("%1 formulas told the graph what they read again").arg(b.calc->registrations() - first)));
        QCOMPARE(b.at("M1"), QStringLiteral("n:18"));
        QCOMPARE(b.at("N1"), QStringLiteral("n:6"));                            // SUMIF(A1:A3,">0",B1): B1 is 5, B2 and B3 are empty; and 1
        // INDIRECT pointing elsewhere is told again, by the formulas whose reference moved
        QVERIFY(b.set("K1", Value::number(3)));
        settle(b);
        QVERIFY2(b.calc->registrations() - first >= n, qPrintable(QString::number(b.calc->registrations() - first)));
        const quint32 p1 = b.calc->nodeAt(0, b.row("P1"), b.col("P1"));
        std::vector<quint32> found;
        b.calc->graph().dependentsOfCell(0, b.row("A3"), b.col("A3"), &found);
        QVERIFY(std::find(found.begin(), found.end(), p1) != found.end());
        found.clear();
        b.calc->graph().dependentsOfCell(0, b.row("A2"), b.col("A2"), &found);
        QVERIFY(std::find(found.begin(), found.end(), p1) == found.end());
    }

    // A graph that is full at a realistic size (thirty thousand formulas, seventeen cells each, a graph of about half that) says no at once to the rest: it is not gone over
    // again for each of the formulas it refuses (counted), and every value is still right.
    void aFullGraphAtARealisticSizeIsNotGoneOverForEachFormulaItRefuses()
    {
        const int n = 30000, k = 17;
        QString rows;
        for (int i = 1; i <= n; ++i) {
            QString f;
            for (int j = 0; j < k; ++j) f += (j ? QStringLiteral("+") : QString()) + QStringLiteral("B%1").arg(1 + ((i + j * 37) % n));
            rows += rowXml(i, constant(QStringLiteral("B%1").arg(i), "1") + cellXml(QStringLiteral("A%1").arg(i), f));
        }
        CalcOptions options;
        options.maxGraphBytes = qint64(n) * k * 12;
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        QVERIFY2(b.calc->untrackedCount() > n / 4 && b.calc->untrackedCount() < n, qPrintable(QString::number(b.calc->untrackedCount())));
        QVERIFY2(b.calc->graph().compactions() <= 3, qPrintable(QStringLiteral("%1 compactions").arg(b.calc->graph().compactions())));
        QVERIFY(b.calc->graph().memoryBytes() <= options.maxGraphBytes);
        settle(b);
        QCOMPARE(b.at("A7"), QStringLiteral("n:%1").arg(k));
        QVERIFY(b.set("B5", Value::number(7)));
        settle(b);
        QCOMPARE(b.at("A4"), QStringLiteral("n:%1").arg(k + 6));   // (A4 reads B5)
        QCOMPARE(b.at(QStringLiteral("A%1").arg(n)), QStringLiteral("n:%1").arg(k));
    }

    // What a formula reads through a name, INDIRECT, or OFFSET is told as it is worked out, and told again each time: a change to a cell it reads now works it out, one to a
    // cell it read before does not make more than the work it always has.
    void referencesThroughNamesAndIndirectAreToldWhenWorkedOut()
    {
        const QString rows = rowXml(1, constant("A1", "10") + constant("A2", "20") + constant("A3", "30") + constant("B1", "2") + cellXml("C1", "INDIRECT(\"A\"&B1)") + cellXml("D1", "SUM(Far)+B1") + cellXml("E1", "OFFSET(A1,B1,0)"))
            + rowXml(5, constant("C5", "100") + constant("C6", "200"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"Far\">Sheet1!$C$5:$C$6</definedName>"))));
        settle(b);
        QCOMPARE(b.at("C1"), QStringLiteral("n:20"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:302"));
        QCOMPARE(b.at("E1"), QStringLiteral("n:30"));
        auto readsCell = [&](const QString &ref, quint32 node) {
            std::vector<quint32> found;
            b.calc->graph().dependentsOfCell(0, b.row(ref), b.col(ref), &found);
            return std::find(found.begin(), found.end(), node) != found.end();
        };
        const quint32 d1 = b.calc->nodeAt(0, b.row("D1"), b.col("D1"));
        const quint32 c1 = b.calc->nodeAt(0, b.row("C1"), b.col("C1"));
        QVERIFY(readsCell("C6", d1));                       // through the name
        QVERIFY(readsCell("A2", c1));                       // through INDIRECT: where it pointed
        QVERIFY(!readsCell("A3", c1));
        QVERIFY(b.set("C6", Value::number(250)));
        QVERIFY(b.calc->dirtyCount() >= 1);
        settle(b);
        QCOMPARE(b.at("D1"), QStringLiteral("n:352"));
        QVERIFY(b.set("B1", Value::number(3)));
        settle(b);
        QCOMPARE(b.at("C1"), QStringLiteral("n:30"));        // the cell it points to now
        QCOMPARE(b.at("E1"), QStringLiteral("n:0"));         // OFFSET(A1,3,0) is A4, empty
        QVERIFY(readsCell("A3", c1));                        // told again
        QVERIFY(!readsCell("A2", c1));
        QVERIFY(b.set("A3", Value::number(31)));
        settle(b);
        QCOMPARE(b.at("C1"), QStringLiteral("n:31"));
    }

    // A shared formula is one program for all its cells, and a hundred thousand of them are a hundred thousand reads in the graph, not more; an edit finds the one that reads it.
    void sharedFormulasCostWhatTheirCellsCost()
    {
        const int n = 60000;
        QString rows;
        rows += rowXml(1, constant("A1", "1") + QStringLiteral("<c r=\"B1\"><f t=\"shared\" ref=\"B1:B%1\" si=\"0\">A1*2+$A$1</f></c>").arg(n));
        for (int i = 2; i <= n; ++i) rows += rowXml(i, constant(QStringLiteral("A%1").arg(i), QString::number(i)) + QStringLiteral("<c r=\"B%1\"><f t=\"shared\" si=\"0\"/></c>").arg(i));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        QCOMPARE(b.calc->formulaCount(), qint64(n));
        QVERIFY2(b.calc->graph().entryCount() <= 2 * n + 10, qPrintable(QString::number(b.calc->graph().entryCount())));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:3"));
        QCOMPARE(b.at("B30000"), QStringLiteral("n:60001"));
        QVERIFY(b.set("A30000", Value::number(5)));
        QCOMPARE(b.calc->dirtyCount(), qint64(1));
        const Calculation::Progress p = settle(b);
        QCOMPARE(p.evaluated, qint64(1));
        QCOMPARE(b.at("B30000"), QStringLiteral("n:11"));
        // the cell every one of them reads in common reaches them all, as many as there are
        QVERIFY(b.set("A1", Value::number(10)));
        QCOMPARE(b.calc->dirtyCount(), qint64(n));
        settle(b);
        QCOMPARE(b.at("B2"), QStringLiteral("n:14"));
        QCOMPARE(b.at("B1"), QStringLiteral("n:30"));
    }

    // The graph holds no more than it may: the formulas past it are not tracked, are worked out each time, and every value is still right.
    void formulasPastTheGraphLimitAreWorkedOutEveryTime()
    {
        QString rows;
        for (int i = 1; i <= 400; ++i) rows += rowXml(i, constant(QStringLiteral("A%1").arg(i), QString::number(i)) + cellXml(QStringLiteral("B%1").arg(i), QStringLiteral("A%1*2").arg(i)) + cellXml(QStringLiteral("C%1").arg(i), QStringLiteral("B%1+1").arg(i)));
        CalcOptions options;
        options.maxGraphBytes = 30000;
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        settle(b);
        QVERIFY(b.calc->untrackedCount() > 0);
        QVERIFY(b.calc->graph().memoryBytes() <= 30000);
        QCOMPARE(b.at("C400"), QStringLiteral("n:801"));
        QVERIFY(b.set("A10", Value::number(1000)));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.evaluated >= 2);
        QCOMPARE(b.at("C10"), QStringLiteral("n:2001"));
        QVERIFY(b.set("A399", Value::number(-1)));
        settle(b);
        QCOMPARE(b.at("C399"), QStringLiteral("n:-1"));
        QCOMPARE(b.at("C400"), QStringLiteral("n:801"));
    }

    // Kept apart: a formula the engine cannot work out keeps the result the file stored, and what reads it is marked; a circle of ordinary formulas is not marked.
    void whatTheEngineCannotWorkOutIsKeptApartAndMarksWhatReadsIt()
    {
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "FOO(A1)", "7") + cellXml("C1", "B1+1", "0") + cellXml("D1", "C1*2", "0") + cellXml("E1", "A1+1", "0") + cellXml("F1", "NOW()", "45000")
                                           + cellXml("G1", "F1+1", "0") + cellXml("H1", "[1]Sheet1!A1", "5") + cellXml("I1", "SUM(H1,A1)", "0"));
        CalcOptions options;
        options.keepApart = true;
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:7"));         // as the file has it
        QCOMPARE(b.at("C1"), QStringLiteral("n:8"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:16"));
        QCOMPARE(b.at("E1"), QStringLiteral("n:2"));
        QCOMPARE(b.at("F1"), QStringLiteral("n:45000"));
        QCOMPARE(b.at("G1"), QStringLiteral("n:45001"));
        QCOMPARE(b.at("I1"), QStringLiteral("n:6"));
        for (const char *ref : {"B1", "C1", "D1", "F1", "G1", "H1", "I1"}) QVERIFY2(b.tainted(QString::fromLatin1(ref)), ref);
        for (const char *ref : {"E1"}) QVERIFY2(!b.tainted(QString::fromLatin1(ref)), ref);
        QCOMPARE(b.calc->keptClass(0, b.row("B1"), b.col("B1")), 'U');
        QCOMPARE(b.calc->keptClass(0, b.row("F1"), b.col("F1")), 'V');
        QCOMPARE(b.calc->keptClass(0, b.row("H1"), b.col("H1")), 'E');
        QCOMPARE(b.calc->keptClass(0, b.row("C1"), b.col("C1")), char(0));
        // not kept apart, the engine works them out as it does: a function it lacks is an error
        Book c;
        QVERIFY(c.open(buildXlsx({worksheet(rows)})));
        settle(c);
        QCOMPARE(c.at("B1"), QStringLiteral("e:#NAME?"));
        QCOMPARE(c.at("C1"), QStringLiteral("e:#NAME?"));
    }

    // A formula that reads another workbook is worked out from the source file once the link is live, from the values the link stores until then, and keeps what the file stored when it is not
    // asked: ranges, whole columns, a lookup into the source, arithmetic on its cells, a name of the source, and all that read them.
    void formulasThatReadASourceAreWorkedOutFromIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "SUM([1]Sheet1!A1:A3)", "6") + cellXml("C1", "B1+1", "7") + cellXml("D1", "[1]Sheet1!A2*2+A1", "5") + cellXml("E1", "SUM([1]Sheet1!A:A)", "6")
                                       + cellXml("F1", "VLOOKUP(\"b\",[1]Sheet1!B1:C3,2,FALSE)", "2") + cellXml("G1", "[1]!Rate*A1", "0.5") + cellXml("H1", "COUNT([1]Sheet1!A1:A3)", "3"));
        const QByteArray source = buildXlsx({worksheet(rowXml(1, constant("A1", "10") + QStringLiteral("<c r=\"B1\" t=\"inlineStr\"><is><t>a</t></is></c>") + constant("C1", "100"))
                                                       + rowXml(2, constant("A2", "20") + QStringLiteral("<c r=\"B2\" t=\"inlineStr\"><is><t>b</t></is></c>") + constant("C2", "200"))
                                                       + rowXml(3, constant("A3", "30") + QStringLiteral("<c r=\"B3\" t=\"inlineStr\"><is><t>c</t></is></c>") + constant("C3", "300")))},
                                         QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"Rate\">Sheet1!$A$3</definedName>"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src.xlsx")), source));
        LinkedBook b;
        QVERIFY(b.openLinked(linkedBook(rows, QStringLiteral("src.xlsx"), QStringLiteral("A1=1 A2=2 A3=3 B1=s:a B2=s:b B3=s:c C1=10 C2=20 C3=30"), QStringLiteral("<definedName name=\"Rate\" refersTo=\"[1]Sheet1!$A$3\" sheetId=\"0\"/>")), dir.path()));
        settle(b);
        // the file's results stay until something is asked
        QCOMPARE(b.at("B1"), QStringLiteral("n:6"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:7"));
        QCOMPARE(b.calc->keptClass(0, b.row("B1"), b.col("B1")), 'E');
        // an edit of what a formula reads here works it out from the values the link stores
        QVERIFY(b.set("A1", Value::number(100)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:6"));       // (it does not read A1)
        QCOMPARE(b.at("D1"), QStringLiteral("n:104"));     // 2 * 2 + 100
        QCOMPARE(b.at("G1"), QStringLiteral("n:300"));     // 3 * 100
        // live: the source file
        b.links->setLive(1, true);
        const std::pair<const char *, const char *> forms[] = {{"B1", "SUM([1]Sheet1!A1:A3)"}, {"D1", "[1]Sheet1!A2*2+A1"}, {"E1", "SUM([1]Sheet1!A:A)"}, {"F1", "VLOOKUP(\"b\",[1]Sheet1!B1:C3,2,FALSE)"}, {"G1", "[1]!Rate*A1"}, {"H1", "COUNT([1]Sheet1!A1:A3)"}};
        for (const auto &[ref, f] : forms) QVERIFY(b.setFormula(QString::fromLatin1(ref), QString::fromLatin1(f)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:60"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:61"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:140"));     // 20 * 2 + 100
        QCOMPARE(b.at("E1"), QStringLiteral("n:60"));
        QCOMPARE(b.at("F1"), QStringLiteral("n:200"));
        QCOMPARE(b.at("G1"), QStringLiteral("n:3000"));    // the source's name Rate is its A3: 30 * 100
        QCOMPARE(b.at("H1"), QStringLiteral("n:3"));
        QCOMPARE(b.links->fileReads(), 1);
    }

    // A source that is not there gives the link's stored values, not #REF!; one that is damaged does too; and the state says which it is.
    void aMissingOrDamagedSourceGivesTheStoredValues()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "SUM([1]Sheet1!A1:A3)+A1", "7"));
        const QByteArray book = linkedBook(rows, QStringLiteral("gone.xlsx"), QStringLiteral("A1=1 A2=2 A3=3"));
        LinkedBook b;
        QVERIFY(b.openLinked(book, dir.path()));
        settle(b);
        QCOMPARE(int(b.links->state(1)), int(ExternalBooks::State::Missing));
        b.links->setLive(1, true);
        QVERIFY(b.set("A1", Value::number(10)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:16"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("gone.xlsx")), QByteArray("this is not a workbook")));
        b.links->invalidate(1);
        QVERIFY(b.set("A1", Value::number(20)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:26"));
        QCOMPARE(int(b.links->state(1)), int(ExternalBooks::State::Unreadable));
    }

    // A source is read once and again when its file changes; a source that is newer than what was read says so.
    void aSourceIsReadOnceAndAgainWhenItsFileChanges()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("src.xlsx"));
        QVERIFY(writeFile(path, buildXlsx({worksheet(rowXml(1, constant("A1", "10")))})));
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "[1]Sheet1!A1+A1", "2"));
        LinkedBook b;
        QVERIFY(b.openLinked(linkedBook(rows, QStringLiteral("src.xlsx"), QStringLiteral("A1=1")), dir.path()));
        b.links->setLive(1, true);
        settle(b);
        QVERIFY(b.set("A1", Value::number(2)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:12"));
        QVERIFY(b.set("A1", Value::number(3)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:13"));
        QCOMPARE(b.links->fileReads(), 1);
        QCOMPARE(int(b.links->state(1)), int(ExternalBooks::State::Ok));
        // the file is replaced (another size)
        QVERIFY(writeFile(path, buildXlsx({worksheet(rowXml(1, constant("A1", "500") + constant("B1", "1") + constant("C1", "2")))})));
        QVERIFY(b.set("A1", Value::number(4)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:504"));
        QCOMPARE(b.links->fileReads(), 2);
        // a file written after the values were read is newer
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(60), QFileDevice::FileModificationTime));
        }
        QCOMPARE(int(b.links->state(1)), int(ExternalBooks::State::Newer));
    }

    // The cells the formulas read from a live source are what the link's part stores at the next save; a source whose own formulas read this workbook gives its stored results (no loop).
    void aLiveSourceGivesTheCellsForTheLinksPartAndLoopsEnd()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // the source reads the workbook that reads it: B1 of the source is a formula [1]Sheet1!B1 with the result 5
        const QByteArray source = linkedBook(rowXml(1, constant("A1", "7") + cellXml("B1", "[1]Sheet1!B1", "5")), QStringLiteral("main.xlsx"), QStringLiteral("B1=5"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src.xlsx")), source));
        const QString rows = rowXml(1, cellXml("B1", "[1]Sheet1!B1+1", "3") + cellXml("C1", "SUM([1]Sheet1!A1:B1)", "0"));
        LinkedBook b;
        QVERIFY(b.openLinked(linkedBook(rows, QStringLiteral("src.xlsx"), QStringLiteral("B1=2")), dir.path()));
        b.links->setLive(1, true);
        QVERIFY(b.setFormula("B1", QStringLiteral("[1]Sheet1!B1+1")));
        QVERIFY(b.setFormula("C1", QStringLiteral("SUM([1]Sheet1!A1:B1)")));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:6"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:12"));
        std::map<QString, double> got;
        for (const SaveChanges::ExternalCachedCell &c : b.links->readCells(1)) got[c.sheet + QLatin1Char('!') + cellName(c.row, c.col)] = c.number;
        QCOMPARE(int(got.size()), 2);
        QCOMPARE(got[QStringLiteral("Sheet1!A1")], 7.0);
        QCOMPARE(got[QStringLiteral("Sheet1!B1")], 5.0);
    }

    // A reference to a link the workbook does not have, or a sheet or a name the source lacks, is not worked out: the formula keeps what the file stored.
    void aReferenceThatCannotBeToldKeepsTheStoredResult()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src.xlsx")), buildXlsx({worksheet(rowXml(1, constant("A1", "10")))})));
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "[1]Nope!A1+A1", "77") + cellXml("C1", "[2]Sheet1!A1+A1", "88") + cellXml("D1", "[1]!Missing+A1", "99"));
        LinkedBook b;
        QVERIFY(b.openLinked(linkedBook(rows, QStringLiteral("src.xlsx"), QStringLiteral("A1=1")), dir.path()));
        b.links->setLive(1, true);
        QVERIFY(b.set("A1", Value::number(2)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:77"));
        QCOMPARE(b.at("C1"), QStringLiteral("n:88"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:99"));
    }

    // A target on another computer (a path of two slashes or backslashes, a file: address with a host, and the long forms of them) is not a file on this one: it is never asked about or read, however
    // the link is live, until the person allows that source; its state says so without looking.
    void aSourceOnAnotherComputerIsNeverTouchedUntilAllowed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ExternalBooks books;
        const QStringList network = {QStringLiteral("\\\\host\\share\\x.xlsx"), QStringLiteral("//host/share/x.xlsx"), QStringLiteral("file://host/share/x.xlsx"), QStringLiteral("file://///host/share/x.xlsx"),
                                     QStringLiteral("\\\\?\\UNC\\host\\share\\x.xlsx"),
                                     QStringLiteral("file:///\\\\host\\s\\x.xlsx"), QStringLiteral("file:///%5C%5Chost/s/x.xlsx"), QStringLiteral("/\\host\\s\\x.xlsx"), QStringLiteral("\\/host/s/x.xlsx"),
                                     QStringLiteral("file://///host/s/x.xlsx")};
        for (const QString &t : network) {
            const int n = books.addLink(t, {QStringLiteral("Sheet1")});
            QVERIFY2(books.isNetwork(n), qPrintable(t));
            QVERIFY2(books.localPath(n).isEmpty(), qPrintable(t));
            QCOMPARE(int(books.state(n)), int(ExternalBooks::State::Network));
            books.setLive(n, true);
            Value v;
            QVERIFY(!books.resolve(QStringLiteral("[%1]Other!A1").arg(n), &v));   // (no such sheet in the link's values, and the file is not asked about)
            QVERIFY(!books.probe(n));
        }
        QCOMPARE(books.fileTouches(), 0);
        // a share that Windows serves over the web is a web address: never read, not even when the person allows it
        for (const QString &t : {QStringLiteral("\\\\host@SSL\\share\\x.xlsx"), QStringLiteral("\\\\host@443\\DavWWWRoot\\x.xlsx")}) {
            const int n = books.addLink(t, {QStringLiteral("Sheet1")});
            QVERIFY2(!books.isNetwork(n), qPrintable(t));
            QVERIFY2(books.localPath(n).isEmpty(), qPrintable(t));
            books.setLive(n, true);
            books.setAllowNetwork(n, true);
            QVERIFY2(!books.probe(n), qPrintable(t));
        }
        QCOMPARE(books.fileTouches(), 0);
        // a relative name beside the workbook stays on this computer
        books.setBaseDir(QStringLiteral("/home/folder"));
        const int relative = books.addLink(QStringLiteral("x.xlsx"));
        QVERIFY(!books.isNetwork(relative));
        QCOMPARE(books.filePath(relative), QDir(QStringLiteral("/home/folder")).filePath(QStringLiteral("x.xlsx")));
        // a file on this computer is not on another
        const int local = books.addLink(QStringLiteral("file:///tmp/x%20y.xlsx"));
        QVERIFY(!books.isNetwork(local));
        QCOMPARE(books.filePath(local), QStringLiteral("/tmp/x y.xlsx"));   // (only a file: address is percent-decoded)
        const int plain = books.addLink(QStringLiteral("/tmp/x%20y.xlsx"));
        QCOMPARE(books.filePath(plain), QStringLiteral("/tmp/x%20y.xlsx"));
        // the person asked for this one: now it is looked at
        books.setAllowNetwork(1, true);
        QVERIFY(!books.probe(1));
        QVERIFY(books.fileTouches() > 0);
    }

    // The 30-second limit stops the work: a read that is cancelled (or past its time) ends with no values, for a workbook, and for text of delimited values; the formulas then have what the link stores.
    void aReadThatIsCancelledEndsAndTheStoredValuesAreUsed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString rows;
        for (int r = 1; r <= 12000; ++r) rows += rowXml(r, constant(QStringLiteral("A%1").arg(r), QStringLiteral("1")));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("big.xlsx")), buildXlsx({worksheet(rows)})));
        QByteArray csv;
        for (int r = 1; r <= 12000; ++r) csv += "1,2\n";
        QVERIFY(writeFile(dir.filePath(QStringLiteral("big.csv")), csv));
        for (const char *name : {"big.xlsx", "big.csv"}) {
            ExternalBooks books;
            const int n = books.addLink(dir.filePath(QString::fromLatin1(name)), {QStringLiteral("Sheet1"), QStringLiteral("big")});
            books.setCheckInterval(0);
            books.setLive(n, true);
            books.cancelReads();
            Value v;
            // (the whole column is read: with the person's Cancel, the read stops in its loop, and no source is had)
            const bool got = (books.resolve(QStringLiteral("[1]Sheet1!A:A"), &v) && v.rows() == 12000) || (books.resolve(QStringLiteral("[1]big!A:A"), &v) && v.rows() == 12000);
            QVERIFY2(!got, name);
            books.resetCancel();
            const bool again = (books.resolve(QStringLiteral("[1]Sheet1!A:A"), &v) && v.rows() == 12000) || (books.resolve(QStringLiteral("[1]big!A:A"), &v) && v.rows() == 12000);
            QVERIFY2(again, name);
        }
    }

    // A source may be an .xlsx, an .xls, an .ods, or a .csv file: each gives the same cells to a reference.
    void aSourceMayBeAnXlsxAnXlsAnOdsOrACsvFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray xlsx = buildXlsx({worksheet(rowXml(1, constant("A1", "10") + constant("B1", "20")) + rowXml(2, constant("A2", "30") + constant("B2", "40")))});
        jp::office::Package pkg;
        Workbook book;
        QString why;
        QVERIFY2(pkg.readLazy(xlsx, &why) && book.open(pkg, &why), qPrintable(why));
        QByteArray xls, ods;
        QVERIFY2(jp::office::sheet::saveXls(book, &xls, nullptr, &why), qPrintable(why));
        QVERIFY2(jp::office::sheet::saveOds(book, &ods, nullptr, &why), qPrintable(why));
        const std::pair<const char *, QByteArray> files[] = {{"s.xlsx", xlsx}, {"s.xls", xls}, {"s.ods", ods}, {"s.csv", QByteArray("10,20\n30,40\n")}};
        for (const auto &[name, bytes] : files) {
            QVERIFY(writeFile(dir.filePath(QString::fromLatin1(name)), bytes));
            ExternalBooks books;
            const int n = books.addLink(dir.filePath(QString::fromLatin1(name)), {QStringLiteral("Sheet1"), QStringLiteral("s")});
            books.setLive(n, true);
            Value v;
            const bool got = books.resolve(QString::fromLatin1(name) == QLatin1String("s.csv") ? QStringLiteral("[1]s!A1:B2") : QStringLiteral("[1]Sheet1!A1:B2"), &v);
            QVERIFY2(got, name);
            QVERIFY2(v.rows() == 2 && v.cols() == 2, name);
            auto num = [&](int r, int c) {
                const Value &x = v.at(r, c);
                double d = x.number();
                if (x.isText()) textToNumber(x.text(), DateSystem::Date1900, &d);
                return d;
            };
            QVERIFY2(num(0, 0) == 10 && num(0, 1) == 20 && num(1, 0) == 30 && num(1, 1) == 40, name);
            QCOMPARE(int(books.state(n)), int(ExternalBooks::State::Ok));
        }
    }

    // A source over 512 MB is not read (the link says it is unreadable, and the formulas keep the values the file stored); one that takes past the time allowed ends the same way.
    void aSourceTooBigOrTooSlowIsNotReadAndTheStoredValuesAreUsed()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("big.xlsx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            QVERIFY(f.resize(jp::office::sheet::kMaxExternalFileBytes + 1));   // (a file with a hole in it: nothing is written)
        }
        {
            ExternalBooks books;
            const int n = books.addLink(path, {QStringLiteral("Sheet1")});
            books.setLive(n, true);
            Value v;
            QVERIFY(!(books.resolve(QStringLiteral("[1]Sheet1!A1"), &v) && v.kind() == Value::Kind::Number));
            QCOMPARE(int(books.state(n)), int(ExternalBooks::State::Unreadable));
            QString why;
            QVERIFY(!books.prefetch(path, &why));
            QCOMPARE(why, QStringLiteral("too big"));
        }
        // (a file that is damaged is unreadable too, but the reason it gives is its own: it is not "too big")
        QString damagedWhy;
        {
            QVERIFY(writeFile(path, QByteArray("this is not a workbook")));
            ExternalBooks books;
            const int n = books.addLink(path, {QStringLiteral("Sheet1")});
            books.setLive(n, true);
            Value v;
            QVERIFY(!(books.resolve(QStringLiteral("[1]Sheet1!A1"), &v) && v.kind() == Value::Kind::Number));
            QCOMPARE(int(books.state(n)), int(ExternalBooks::State::Unreadable));
            QVERIFY(!books.prefetch(path, &damagedWhy));
            QVERIFY(!damagedWhy.isEmpty());
            QVERIFY(damagedWhy != QStringLiteral("too big"));
        }
        QString manyRows;
        for (int r = 1; r <= 12000; ++r) manyRows += rowXml(r, constant(QStringLiteral("A%1").arg(r), QStringLiteral("10")));
        QVERIFY(writeFile(path, buildXlsx({worksheet(manyRows)})));
        const auto restore = qScopeGuard([] { ExternalBooks::setCapsForTest(5000000, qint64(128) << 20, 5000000, 30000); });
        ExternalBooks::setCapsForTest(5000000, qint64(128) << 20, 5000000, -1);   // (a time already past when the read begins)
        {
            ExternalBooks books;
            const int n = books.addLink(path, {QStringLiteral("Sheet1")});
            books.setLive(n, true);
            Value v;
            QVERIFY(!(books.resolve(QStringLiteral("[1]Sheet1!A:A"), &v) && v.rows() == 12000));
            // (a read that ran out of time is not a damaged or too big file: the link is not marked unreadable, and the same link reads the file once the time allowed is there)
            QVERIFY(books.state(n) != ExternalBooks::State::Unreadable);
            ExternalBooks::setCapsForTest(5000000, qint64(128) << 20, 5000000, 30000);
            books.invalidate(n);
            QVERIFY(books.resolve(QStringLiteral("[1]Sheet1!A:A"), &v) && v.rows() == 12000);
        }
        ExternalBooks::setCapsForTest(5000000, qint64(128) << 20, 5000000, 30000);
        ExternalBooks books;
        const int n = books.addLink(path, {QStringLiteral("Sheet1")});
        books.setLive(n, true);
        Value v;
        QVERIFY(books.resolve(QStringLiteral("[1]Sheet1!A:A"), &v) && v.rows() == 12000);
    }

    // What all the links store, and all the sources read, is bounded: a link whose values do not fit is left out whole (its formulas keep what the file stored), and a source with more cells than
    // the sources may hold is not read.
    void theValuesOfAllTheLinksAreBounded()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "SUM([1]Sheet1!A1:A3)+A1", "7"));
        const QByteArray book = linkedBook(rows, QStringLiteral("src.xlsx"), QStringLiteral("A1=1 A2=2 A3=3"));
        ExternalBooks::setCapsForTest(2, qint64(128) << 20, 5000000, 30000);
        {
            LinkedBook b;
            QVERIFY(b.openLinked(book, dir.path()));
            Value v;
            QVERIFY(!b.links->resolve(QStringLiteral("[1]Sheet1!A1:A3"), &v));   // (three cells do not fit in two)
            QVERIFY(b.set("A1", Value::number(5)));
            settle(b);
            QCOMPARE(b.at("B1"), QStringLiteral("n:7"));   // (the formula keeps what the file stored)
        }
        ExternalBooks::setCapsForTest(5000000, qint64(128) << 20, 2, 30000);
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src.xlsx")), buildXlsx({worksheet(rowXml(1, constant("A1", "10") + constant("B1", "20") + constant("C1", "30")))})));
        {
            LinkedBook b;
            QVERIFY(b.openLinked(book, dir.path()));
            b.links->setLive(1, true);
            QVERIFY(b.set("A1", Value::number(5)));
            settle(b);
            QCOMPARE(b.at("B1"), QStringLiteral("n:11"));   // (the source has more cells than may be read: the link's values are used: 1 + 2 + 3 + 5)
        }
        ExternalBooks::setCapsForTest(5000000, qint64(128) << 20, 5000000, 30000);
    }

    // A column of formulas that read the same range share one array, and the file is read once.
    void formulasOverTheSameRangeShareOneArray()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src.xlsx")), buildXlsx({worksheet(rowXml(1, constant("A1", "10")) + rowXml(2, constant("A2", "20")))})));
        QString rows = rowXml(1, constant("A1", "1"));
        for (int r = 2; r <= 40; ++r) rows += rowXml(r, cellXml(QStringLiteral("B%1").arg(r), QStringLiteral("SUM([1]Sheet1!A:A)+A1"), QStringLiteral("0")));
        LinkedBook b;
        QVERIFY(b.openLinked(linkedBook(rows, QStringLiteral("src.xlsx"), QStringLiteral("A1=10 A2=20")), dir.path()));
        b.links->setLive(1, true);
        QVERIFY(b.set("A1", Value::number(2)));
        settle(b);
        QCOMPARE(b.at("B40"), QStringLiteral("n:32"));
        QVERIFY2(b.links->answersShared() >= 38, qPrintable(QString::number(b.links->answersShared())));
        QCOMPARE(b.links->fileReads(), 1);
    }

    // The cells the formulas read are kept when the source is read again: the part a save writes does not shrink because some cells were not read this time.
    void theCellsReadBeforeAreKeptWhenTheSourceIsReadAgain()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("src.xlsx"));
        QVERIFY(writeFile(path, buildXlsx({worksheet(rowXml(1, constant("A1", "10")) + rowXml(2, constant("A2", "20")) + rowXml(3, constant("A3", "30")))})));
        const QString rows = rowXml(1, constant("A1", "1") + cellXml("B1", "SUM([1]Sheet1!A1:A3)", "6") + cellXml("C1", "[1]Sheet1!A1+A1", "2"));
        LinkedBook b;
        QVERIFY(b.openLinked(linkedBook(rows, QStringLiteral("src.xlsx"), QStringLiteral("A1=1 A2=2 A3=3")), dir.path()));
        b.links->setLive(1, true);
        QVERIFY(b.setFormula("B1", QStringLiteral("SUM([1]Sheet1!A1:A3)")));
        settle(b);
        QCOMPARE(int(b.links->readCells(1).size()), 3);
        // the file changes, and only the formula that reads one cell is worked out again
        QVERIFY(writeFile(path, buildXlsx({worksheet(rowXml(1, constant("A1", "11")) + rowXml(2, constant("A2", "21")) + rowXml(3, constant("A3", "31")) + rowXml(4, constant("A4", "41")))})));
        QVERIFY(b.set("A1", Value::number(2)));
        settle(b);
        QCOMPARE(b.at("C1"), QStringLiteral("n:13"));
        QCOMPARE(b.links->fileReads(), 2);
        QCOMPARE(int(b.links->readCells(1).size()), 3);   // (A1 to A3 as the new file has them)
    }

    // A file whose size is the same but whose time changed is read again.
    void aSourceWithTheSameSizeAndANewTimeIsReadAgain()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("src.xlsx"));
        const QByteArray first = buildXlsx({worksheet(rowXml(1, constant("A1", "10")))});
        const QByteArray second = first;   // (the same bytes: only the time changes)
        const int other = 10;
        QVERIFY(writeFile(path, first));
        LinkedBook b;
        QVERIFY(b.openLinked(linkedBook(rowXml(1, constant("A1", "1") + cellXml("B1", "[1]Sheet1!A1+A1", "2")), QStringLiteral("src.xlsx"), QStringLiteral("A1=1")), dir.path()));
        b.links->setLive(1, true);
        QVERIFY(b.set("A1", Value::number(2)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:12"));
        QVERIFY(writeFile(path, second));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(120), QFileDevice::FileModificationTime));
        }
        QVERIFY(b.set("A1", Value::number(3)));
        settle(b);
        QCOMPARE(b.at("B1"), QStringLiteral("n:%1").arg(other + 3));
        QCOMPARE(b.links->fileReads(), 2);
    }

    // Two workbooks that link to each other, both worked out, end: a source is read for the values its file stored, never worked out through its own links.
    void workbooksThatLinkToEachOtherEnd()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // main.xlsx: B1 = src A1 + 1 (stored 6); src.xlsx: A1 = main B1 + 100 (stored 5, which main's value would not make: 106)
        const QByteArray main = linkedBook(rowXml(1, cellXml("B1", "[1]Sheet1!A1+1", "6")), QStringLiteral("src.xlsx"), QStringLiteral("A1=5"));
        const QByteArray src = linkedBook(rowXml(1, cellXml("A1", "[1]Sheet1!B1+100", "5")), QStringLiteral("main.xlsx"), QStringLiteral("B1=6"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("main.xlsx")), main));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src.xlsx")), src));
        LinkedBook a, c;
        QVERIFY(a.openLinked(main, dir.path()));
        QVERIFY(c.openLinked(src, dir.path()));
        a.links->setLive(1, true);
        c.links->setLive(1, true);
        // both are worked out again, each reading the other's file
        QVERIFY(a.setFormula("B1", QStringLiteral("[1]Sheet1!A1+1")));
        QVERIFY(c.setFormula("A1", QStringLiteral("[1]Sheet1!B1+100")));
        settle(a);
        settle(c);
        QCOMPARE(a.at("B1"), QStringLiteral("n:6"));     // (the source's A1 as its file stored it, 5)
        QCOMPARE(c.at("A1"), QStringLiteral("n:106"));   // (main's B1 as its file stored it, 6)
    }

    // An array formula gives its cells their values, and what reads a cell of the array reads the formula; an edit to what the array reads reaches them.
    void arrayFormulaCellsAreValuesOfTheFormula()
    {
        const QString rows = rowXml(1, constant("A1", "1") + QStringLiteral("<c r=\"C1\"><f t=\"array\" ref=\"C1:C3\">A1:A3*2</f><v>0</v></c>") + cellXml("D1", "C3+C2+1"))
            + rowXml(2, constant("A2", "2") + QStringLiteral("<c r=\"C2\"><v>0</v></c>")) + rowXml(3, constant("A3", "3") + QStringLiteral("<c r=\"C3\"><v>0</v></c>"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        QCOMPARE(b.at("C1"), QStringLiteral("n:2"));
        QCOMPARE(b.at("C2"), QStringLiteral("n:4"));
        QCOMPARE(b.at("C3"), QStringLiteral("n:6"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:11"));
        QVERIFY(b.set("A3", Value::number(10)));
        QCOMPARE(b.calc->dirtyCount(), qint64(2));           // the array, and D1 that reads a cell of it
        const Calculation::Progress p = settle(b);
        QCOMPARE(p.evaluated, qint64(2));
        QCOMPARE(b.at("C3"), QStringLiteral("n:20"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:25"));
    }

    // Arrays are made by range, found from any of their cells, and taken apart one at a time; taken apart and made again (as Undo and Redo do), they are as they were. An array that cannot be
    // made over a cell of another leaves that cell, and the other array, as they were.
    void arraysAreMadeFoundAndTakenApartByRange()
    {
        const QString rows = rowXml(1, constant("A1", "1")) + rowXml(2, constant("A2", "2")) + rowXml(3, constant("A3", "3"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        settle(b);
        auto content = [&](const QString &range, const QString &formula) {
            jp::office::sheet::CellRange r;
            [&] { QVERIFY(jp::office::sheet::parseRangeRef(range, &r)); }();
            Calculation::CellContent c;
            c.exists = true;
            c.isFormula = true;
            c.formula = formula;
            c.arrayRange = r;
            c.arrayRange.valid = true;
            return c;
        };
        const Calculation::CellContent c3 = content(QStringLiteral("C1:C3"), QStringLiteral("A1:A3*2")), e2 = content(QStringLiteral("E1:E2"), QStringLiteral("A1:A2*3"));
        QVERIFY(b.calc->putArray(0, 0, 2, c3));
        QVERIFY(b.calc->putArray(0, 0, 4, e2));
        settle(b);
        QCOMPARE(b.at("C2"), QStringLiteral("n:4"));
        QCOMPARE(b.at("C3"), QStringLiteral("n:6"));
        QCOMPARE(b.at("E2"), QStringLiteral("n:6"));
        auto rangeOf = [&](const QString &ref) {
            const jp::office::sheet::CellRange r = b.calc->arrayRangeAt(0, b.row(ref), b.col(ref));
            return r.valid ? QStringLiteral("%1:%2").arg(jp::office::sheet::cellName(r.row1, r.col1), jp::office::sheet::cellName(r.row2, r.col2)) : QStringLiteral("none");
        };
        QCOMPARE(rangeOf("C1"), QStringLiteral("C1:C3"));
        QCOMPARE(rangeOf("C3"), QStringLiteral("C1:C3"));
        QCOMPARE(rangeOf("E2"), QStringLiteral("E1:E2"));
        QCOMPARE(rangeOf("A1"), QStringLiteral("none"));
        QCOMPARE(rangeOf("C4"), QStringLiteral("none"));
        // a new array over a cell of another is not made, and nothing of either changes
        const Calculation::CellContent before = b.calc->content(0, 1, 4);
        QVERIFY(!b.calc->putArray(0, 1, 4, content(QStringLiteral("E2:E3"), QStringLiteral("A1:A2"))));
        QVERIFY(!b.calc->putArray(0, 0, 2, content(QStringLiteral("D1:D2"), QStringLiteral("A1:A2"))));   // (it does not begin where it is put)
        QCOMPARE(rangeOf("E2"), QStringLiteral("E1:E2"));
        QCOMPARE(rangeOf("C2"), QStringLiteral("C1:C3"));
        QCOMPARE(b.calc->content(0, 1, 4).formula, before.formula);
        QCOMPARE(b.calc->content(0, 1, 4).editable, before.editable);
        QCOMPARE(b.calc->content(0, 0, 2).formula, QStringLiteral("A1:A3*2"));
        QCOMPARE(rangeOf("D1"), QStringLiteral("none"));
        // taking one apart leaves the other
        b.calc->dissolveArrayAt(0, 1, 2);
        QCOMPARE(rangeOf("C1"), QStringLiteral("none"));
        QCOMPARE(rangeOf("C2"), QStringLiteral("none"));
        QCOMPARE(rangeOf("C3"), QStringLiteral("none"));
        QCOMPARE(rangeOf("E1"), QStringLiteral("E1:E2"));
        b.calc->dissolveArrayAt(0, 5, 5);   // (a cell of none: nothing)
        QCOMPARE(rangeOf("E2"), QStringLiteral("E1:E2"));
        // both taken apart and made again, as Undo and then Redo do
        b.calc->dissolveArrayAt(0, 0, 4);
        QCOMPARE(rangeOf("E2"), QStringLiteral("none"));
        QVERIFY(b.calc->putArray(0, 0, 4, e2));
        QVERIFY(b.calc->putArray(0, 0, 2, c3));
        settle(b);
        QCOMPARE(rangeOf("C2"), QStringLiteral("C1:C3"));
        QCOMPARE(rangeOf("E2"), QStringLiteral("E1:E2"));
        QCOMPARE(b.at("C3"), QStringLiteral("n:6"));
        QCOMPARE(b.at("E2"), QStringLiteral("n:6"));
        QVERIFY(b.set("A3", Value::number(10)));
        settle(b);
        QCOMPARE(b.at("C3"), QStringLiteral("n:20"));
    }

    // An array that is kept apart, and a data table, give their cells the file's values, and what reads one of those cells is marked.
    void cellsOfWhatIsKeptApartInAnArrayAreTheFilesAndMarked()
    {
        const QString rows = rowXml(1, constant("A1", "1") + QStringLiteral("<c r=\"C1\"><f t=\"array\" ref=\"C1:C3\">FOO(A1:A3)</f><v>7</v></c>") + cellXml("D1", "C2+1", "0")
                                           + QStringLiteral("<c r=\"F1\"><f t=\"dataTable\" ref=\"F1:F2\" r1=\"A1\"/><v>5</v></c>") + cellXml("G1", "F2*2", "0") + cellXml("H1", "A1+1", "0"))
            + rowXml(2, QStringLiteral("<c r=\"C2\"><v>8</v></c><c r=\"F2\"><v>6</v></c>")) + rowXml(3, QStringLiteral("<c r=\"C3\"><v>9</v></c>"));
        CalcOptions options;
        options.keepApart = true;
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        settle(b);
        QCOMPARE(b.at("C2"), QStringLiteral("n:8"));
        QCOMPARE(b.at("D1"), QStringLiteral("n:9"));
        QVERIFY(b.tainted("D1"));
        QCOMPARE(b.at("G1"), QStringLiteral("n:12"));
        QVERIFY(b.tainted("G1"));
        QVERIFY(!b.tainted("H1"));
        QCOMPARE(b.calc->keptClass(0, b.row("C1"), b.col("C1")), 'U');
        QCOMPARE(b.calc->keptClass(0, b.row("F1"), b.col("F1")), 'D');
    }

    // Formulas of other sheets, three-dimensional references, and a formula that reads the cell it is on through another sheet.
    void formulasOfOtherSheetsAreWorkedOutInOrder()
    {
        const QString one = rowXml(1, constant("A1", "1") + cellXml("B1", "Sheet2!A1+1")) + rowXml(2, constant("A2", "2"));
        const QString two = rowXml(1, cellXml("A1", "Sheet3!A1*10")) + rowXml(2, cellXml("A2", "SUM(Sheet1:Sheet3!A1)+Sheet1!B1"));
        const QString three = rowXml(1, constant("A1", "4"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(one), worksheet(two), worksheet(three)})));
        settle(b);
        QCOMPARE(b.at("A1", 1), QStringLiteral("n:40"));
        QCOMPARE(b.at("B1", 0), QStringLiteral("n:41"));
        QCOMPARE(b.at("A2", 1), QStringLiteral("n:%1").arg(1 + 40 + 4 + 41));
        QVERIFY(b.set("A1", Value::number(2), 2));
        settle(b);
        QCOMPARE(b.at("A1", 1), QStringLiteral("n:20"));
        QCOMPARE(b.at("B1", 0), QStringLiteral("n:21"));
        QCOMPARE(b.at("A2", 1), QStringLiteral("n:%1").arg(1 + 20 + 2 + 21));
    }

    // A walk over a whole column of a sheet of many rows is work, counted: a thousand formulas that sum a column holding a hundred numbers, in a sheet of three thousand rows,
    // take steps in proportion to the rows they walk over, not to the hundred cells they find (forty thousand of them took twenty seconds, and counted a few millions).
    void aWalkOverAWholeColumnIsWorkThatIsCounted()
    {
        const int rows = 3000;
        QString sheet;
        for (int i = 1; i <= rows; ++i) sheet += rowXml(i, (i <= 100 ? constant(QStringLiteral("A%1").arg(i), "1") : QString()) + cellXml(QStringLiteral("C%1").arg(i), "SUM(A:A)"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(sheet)})));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        QCOMPARE(b.at("C1"), QStringLiteral("n:100"));
        QVERIFY2(p.work >= qint64(rows) * rows / 8, qPrintable(QStringLiteral("%1 steps for %2 sums of a column of %3 rows").arg(p.work).arg(rows).arg(rows)));
    }

    // A recalculation has a bound on the steps it takes in all (counted, whatever its slices): what is not worked out by then has the error #VALUE!, and the next recalculation,
    // after an edit, has the whole bound again. Formulas that wait for others over and over (nested INDIRECT) are worked out again each time, and are held to it too.
    void aRecalculationHasABoundOnItsTotalWork()
    {
        const int n = 400;
        QString rows;
        for (int i = 1; i <= 1000; ++i) rows += rowXml(i, constant(QStringLiteral("A%1").arg(i), "2") + (i <= n ? cellXml(QStringLiteral("C%1").arg(i), QStringLiteral("SUMPRODUCT(A1:A1000*A1:A1000)+%1").arg(i)) : QString()));
        CalcOptions options;
        options.recalcWorkLimit = 200000;
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        QVERIFY2(p.overBudget, qPrintable(QStringLiteral("%1 steps, none refused").arg(p.work)));
        QVERIFY2(p.work <= options.recalcWorkLimit + 20000, qPrintable(QString::number(p.work)));
        QVERIFY2(p.refused > 0 && p.refused < n, qPrintable(QString::number(p.refused)));
        QCOMPARE(b.at("C1"), QStringLiteral("n:%1").arg(4000 + 1));
        QVERIFY(b.at(QStringLiteral("C%1").arg(n)) != QStringLiteral("n:%1").arg(4000 + n));   // (not worked out: it keeps what it had, and shows no error)
        QVERIFY(!b.at(QStringLiteral("C%1").arg(n)).startsWith(QLatin1String("e:")));
        QVERIFY(!b.calc->isDirty());
        // the same in slices: the same bound for all of them
        Book c;
        QVERIFY(c.open(buildXlsx({worksheet(rows)}), options));
        qint64 work = 0, refused = 0;
        bool over = false;
        for (int slices = 0; slices < 100000; ++slices) {
            const Calculation::Progress q = c.calc->recalculate(5000);
            work += q.work;
            refused += q.refused;
            over = over || q.overBudget;
            if (q.finished) break;
        }
        QVERIFY2(over && work <= options.recalcWorkLimit + 20000, qPrintable(QStringLiteral("%1 steps in slices").arg(work)));
        QCOMPARE(refused, p.refused);
        QVERIFY(!c.at(QStringLiteral("C%1").arg(n)).startsWith(QLatin1String("e:")));
        // an edit starts a recalculation with the whole bound
        QVERIFY(c.set("A1", Value::number(3)));
        const Calculation::Progress r = settle(c);
        QVERIFY(r.finished && r.overBudget && r.refused > 0 && r.refused < n);
        qint64 worked = 0, errors = 0;
        for (int i = 1; i <= n; ++i) {
            const QString v = c.at(QStringLiteral("C%1").arg(i));
            if (v == QStringLiteral("n:%1").arg(4005 + i)) ++worked;   // 9 and 999 fours, and the row
            else if (!v.startsWith(QLatin1String("e:"))) ++errors;   // (left as it was: counted with the refused)
        }
        QVERIFY2(worked > 0 && errors == r.refused && worked + errors == n, qPrintable(QStringLiteral("%1 worked out, %2 with the error, %3 refused").arg(worked).arg(errors).arg(r.refused)));
        // formulas that read where a text says, nested forty deep, over a formula that takes many steps, are worked out again after each: the bound is on all of them
        QString chain;
        for (int i = 1; i <= 1000; ++i) chain += rowXml(i, constant(QStringLiteral("A%1").arg(i), "2") + (i <= 40 ? cellXml(QStringLiteral("B%1").arg(i), QStringLiteral("\"B%1\"").arg(i + 1)) : QString()));
        QString nest = QStringLiteral("\"B1\"");
        for (int i = 0; i < 40; ++i) nest = QStringLiteral("INDIRECT(%1)").arg(nest);
        chain += rowXml(1001, cellXml("D1", QStringLiteral("SUMPRODUCT(A1:A1000*A1:A1000)*0+LEN(%1)").arg(nest)));
        CalcOptions tight;
        tight.recalcWorkLimit = 20000;
        Book d;
        QVERIFY(d.open(buildXlsx({worksheet(chain)}), tight));
        const Calculation::Progress t = settle(d);
        QVERIFY2(t.finished && t.overBudget && t.work <= tight.recalcWorkLimit + 20000, qPrintable(QStringLiteral("%1 steps, %2 worked out").arg(t.work).arg(t.evaluated)));
    }

    // Many cheap formulas together pass the bound of a recalculation: those not worked out keep the results they had (none shows an error), and the next recalculation, after any
    // edit, works out more of them. Counted in steps and cells, not timed.
    void formulasLeftForWantOfStepsKeepTheirResultsAndAreWorkedOutNext()
    {
        const int n = 3000;
        QString rows = rowXml(1, constant(QStringLiteral("A1"), "10") + constant(QStringLiteral("A2"), "1") + cellXml(QStringLiteral("D1"), QStringLiteral("A2*2"), QStringLiteral("2")));
        for (int i = 1; i <= n; ++i) rows += rowXml(i + 1, cellXml(QStringLiteral("B%1").arg(i + 1), QStringLiteral("A1+%1").arg(i), QStringLiteral("-1")));
        CalcOptions options;
        options.recalcWorkLimit = 3000;
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        auto count = [&](qint64 *fresh, qint64 *kept, qint64 *errors) {
            *fresh = *kept = *errors = 0;
            for (int i = 1; i <= n; ++i) {
                const QString v = b.at(QStringLiteral("B%1").arg(i + 1));
                if (v == QStringLiteral("n:%1").arg(10 + i)) ++*fresh;
                else if (v.startsWith(QLatin1String("e:"))) ++*errors;
                else ++*kept;   // (no result given: the window keeps showing the value the file stored)
            }
        };
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished && p.overBudget);
        QVERIFY2(p.work <= options.recalcWorkLimit + 20000, qPrintable(QString::number(p.work)));
        qint64 fresh = 0, kept = 0, errors = 0;
        count(&fresh, &kept, &errors);
        QVERIFY2(errors == 0 && fresh > 0 && kept > 0 && fresh + kept == n, qPrintable(QStringLiteral("%1 fresh, %2 kept, %3 errors").arg(fresh).arg(kept).arg(errors)));
        QCOMPARE(kept, p.refused);
        QVERIFY(!b.calc->isDirty());
        // an edit that touches none of them starts the next recalculation, which works out more of those left
        QVERIFY(b.set("A2", Value::number(5)));
        const Calculation::Progress q = settle(b);
        QVERIFY(q.finished);
        qint64 fresh2 = 0, kept2 = 0, errors2 = 0;
        count(&fresh2, &kept2, &errors2);
        QVERIFY2(errors2 == 0 && fresh2 > fresh, qPrintable(QStringLiteral("%1 fresh before, %2 after, %3 errors").arg(fresh).arg(fresh2).arg(errors2)));
    }

    // The texts and arrays that formulas gave are held to a bound for the workbook: a formula whose value would pass it has the error #VALUE! (and the work goes on), and an array
    // formula of one cell holds one value, not the array its formula made.
    void whatFormulasHoldIsHeldToABound()
    {
        const int n = 3000;
        QString rows;
        for (int i = 1; i <= n; ++i) rows += rowXml(i, cellXml(QStringLiteral("A%1").arg(i), QStringLiteral("REPT(\"x\",30000)&%1").arg(i)));
        CalcOptions options;
        options.maxHeldBytes = qint64(40) << 20;
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        const Calculation::Progress p = settle(b);
        QVERIFY(p.finished);
        QVERIFY2(b.calc->heldBytes() <= options.maxHeldBytes, qPrintable(QStringLiteral("%1 MB held of %2").arg(b.calc->heldBytes() >> 20).arg(options.maxHeldBytes >> 20)));
        QVERIFY2(p.refused > n / 2 && p.refused < n, qPrintable(QString::number(p.refused)));
        QCOMPARE(b.calc->cell(0, 0, 0).text().size(), 30001);
        QCOMPARE(b.at(QStringLiteral("A%1").arg(n)), QStringLiteral("e:#VALUE!"));
        // one-cell array formulas, each made of an array of a million cells
        QString arrays;
        for (int i = 1; i <= 40; ++i) arrays += rowXml(i, QStringLiteral("<c r=\"A%1\"><f t=\"array\" ref=\"A%1\">ROW(INDIRECT(\"1:1000000\"))</f></c>").arg(i));
        Book c;
        QVERIFY(c.open(buildXlsx({worksheet(arrays)})));
        const Calculation::Progress q = settle(c);
        QVERIFY(q.finished);
        QCOMPARE(c.at("A1"), QStringLiteral("n:1"));
        QCOMPARE(c.at("A40"), QStringLiteral("n:1"));
        QVERIFY2(c.calc->heldBytes() <= (qint64(1) << 20), qPrintable(QStringLiteral("%1 bytes held").arg(c.calc->heldBytes())));
        QCOMPARE(q.refused, qint64(0));
        // an array formula of a range keeps what the range holds, the rest of its array is cut
        const QString range = rowXml(1, QStringLiteral("<c r=\"A1\"><f t=\"array\" ref=\"A1:B2\">ROW(INDIRECT(\"1:50\"))*COLUMN(A1:C1)</f></c>"));
        Book d;
        QVERIFY(d.open(buildXlsx({worksheet(range)})));
        settle(d);
        QCOMPARE(d.at("B1"), QStringLiteral("n:2"));
        QCOMPARE(d.at("A2"), QStringLiteral("n:2"));
        QCOMPARE(d.at("B2"), QStringLiteral("n:4"));
        QVERIFY2(d.calc->heldBytes() <= 2048, qPrintable(QString::number(d.calc->heldBytes())));
    }

    // A load that is being watched is told before each sheet and as a sheet is read, and a "no" stops it there: the sheets not read are not whole.
    void aLoadCanBeStoppedAndSaysHowFarItCame()
    {
        QVector<QByteArray> sheets;
        for (int i = 0; i < 3; ++i) {
            QString rows;
            for (int r = 1; r <= 3000; ++r) rows += rowXml(r, constant(QStringLiteral("A%1").arg(r), QStringLiteral("1")) + constant(QStringLiteral("B%1").arg(r), QStringLiteral("2")));
            sheets.append(worksheet(rows));
        }
        Package package;
        Workbook book;
        QString why;
        QVERIFY(package.readLazy(buildXlsx(sheets), &why) && book.open(package, &why));
        // asked to go on: it is told 0 cells before each sheet, and about every 4,096 cells in it
        Calculation whole(book);
        QVector<QPair<int, qint64>> told;
        whole.setProgress([&](int sheet, qint64 cells) {
            told.append({sheet, cells});
            return true;
        });
        QVERIFY(whole.load());
        QVERIFY(told.contains({0, 0}) && told.contains({1, 0}) && told.contains({2, 0}));
        QVERIFY(told.contains({1, 4096}));   // (6,000 cells in a sheet)
        // told no before the second sheet: the first is read, the others are not
        Calculation stopped(book);
        int lastSheet = -1;
        stopped.setProgress([&](int sheet, qint64) {
            lastSheet = sheet;
            return sheet < 1;
        });
        QVERIFY(!stopped.load());
        QCOMPARE(lastSheet, 1);
        QCOMPARE(stopped.sheet(0).cells.cellCount(), qint64(6000));
        QCOMPARE(stopped.sheet(1).cells.cellCount(), qint64(0));
        QCOMPARE(stopped.sheet(2).cells.cellCount(), qint64(0));
        QCOMPARE(stopped.notWhole(), QStringList({QStringLiteral("Sheet2"), QStringLiteral("Sheet3")}));
        // told no in the middle of a sheet: the sheet is not whole, and what came before is there
        Calculation middle(book);
        middle.setProgress([&](int sheet, qint64 cells) { return !(sheet == 1 && cells >= 4096); });
        QVERIFY(!middle.load());
        QVERIFY(middle.sheet(1).cells.cellCount() > 0 && middle.sheet(1).cells.cellCount() < 6000);
        QCOMPARE(middle.sheet(2).cells.cellCount(), qint64(0));
    }

    // Until a formula is worked out a cell shows the result the file stored for it (nothing if there is none); then its own value. A constant is itself.
    void aFormulaShowsItsStoredResultUntilItIsWorkedOut()
    {
        const QString rows = rowXml(1, constant("A1", "5") + cellXml("B1", "A1*2", "99") + cellXml("C1", "A1+1") + cellXml("D1", "\"x\"&A1", "old", "str"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        auto shown = [&](const QString &ref) { return b.calc->shown(0, b.row(ref), b.col(ref)).debug(); };
        QCOMPARE(shown("A1"), QStringLiteral("n:5"));
        QCOMPARE(shown("B1"), QStringLiteral("n:99"));
        QCOMPARE(shown("C1"), QStringLiteral("-"));
        QCOMPARE(shown("D1"), QStringLiteral("s:old"));
        QCOMPARE(shown("E1"), QStringLiteral("-"));
        QVERIFY(settle(b).finished);
        QCOMPARE(shown("B1"), QStringLiteral("n:10"));
        QCOMPARE(shown("C1"), QStringLiteral("n:6"));
        QCOMPARE(shown("D1"), QStringLiteral("s:x5"));
        // a change makes the formulas that read it wait again, showing what they showed
        QVERIFY(b.set("A1", Value::number(7)));
        QCOMPARE(shown("B1"), QStringLiteral("n:10"));
        QVERIFY(settle(b).finished);
        QCOMPARE(shown("B1"), QStringLiteral("n:14"));
    }

    // CELL's format, color, parentheses, protect, prefix, and width, and INFO, read the workbook: a cell's number format, its alignment and lock, its column's width, where the file is.
    void cellAndInfoReadTheWorkbook()
    {
        const QByteArray styles = stylesXml(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"#,##0.00_);[Red](#,##0.00)\"/>"),
                                            QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"164\"/><xf numFmtId=\"10\" applyAlignment=\"1\"><alignment horizontal=\"right\"/></xf>"
                                                           "<xf numFmtId=\"15\"><protection locked=\"0\"/></xf>"));
        auto text = [](const QString &ref, const QString &t, int s) { return QStringLiteral("<c r=\"%1\" s=\"%3\" t=\"inlineStr\"><is><t>%2</t></is></c>").arg(ref, t).arg(s); };
        const QString rows = rowXml(1, QStringLiteral("<c r=\"A1\" s=\"1\"><v>5</v></c>") + text("B1", "hi", 2) + QStringLiteral("<c r=\"C1\" s=\"3\"><v>45366</v></c>")
                                           + cellXml("D1", "CELL(\"format\",A1)") + cellXml("E1", "CELL(\"color\",A1)") + cellXml("F1", "CELL(\"parentheses\",A1)")
                                           + cellXml("G1", "CELL(\"prefix\",B1)") + cellXml("H1", "CELL(\"protect\",C1)") + cellXml("I1", "CELL(\"protect\",A1)")
                                           + cellXml("J1", "CELL(\"width\",A1)") + cellXml("K1", "CELL(\"width\",B1)") + cellXml("L1", "CELL(\"format\",C1)")
                                           + cellXml("M1", "CELL(\"prefix\",A1)") + cellXml("N1", "CELL(\"filename\",A1)") + cellXml("O1", "INFO(\"recalc\")")
                                           + cellXml("P1", "INFO(\"numfile\")") + cellXml("Q1", "INFO(\"directory\")") + cellXml("R1", "CELL(\"format\",B1)"));
        const QByteArray sheet = worksheet(rows).replace("<sheetData>", "<cols><col min=\"1\" max=\"1\" width=\"13.7109375\" customWidth=\"1\"/></cols><sheetData>");
        Book b;
        QVERIFY(b.open(buildXlsx({sheet}, QByteArray(), QString(), QStringLiteral("calcMode=\"manual\""), styles)));
        b.calc->setFilePath(QStringLiteral("/tmp/books/Budget.xlsx"));
        QVERIFY(settle(b).finished);
        QCOMPARE(b.at("D1"), QStringLiteral("s:,2-"));
        QCOMPARE(b.at("E1"), QStringLiteral("n:1"));
        QCOMPARE(b.at("F1"), QStringLiteral("n:0"));
        QCOMPARE(b.at("G1"), QStringLiteral("s:\""));
        QCOMPARE(b.at("H1"), QStringLiteral("n:0"));
        QCOMPARE(b.at("I1"), QStringLiteral("n:1"));
        QCOMPARE(b.at("J1"), QStringLiteral("n:13"));
        QCOMPARE(b.at("K1"), QStringLiteral("n:8"));
        QCOMPARE(b.at("L1"), QStringLiteral("s:D1"));
        QCOMPARE(b.at("M1"), QStringLiteral("s:"));
        QVERIFY2(b.at("N1").endsWith(QStringLiteral("[Budget.xlsx]Sheet1")), qPrintable(b.at("N1")));
        QCOMPARE(b.at("O1"), QStringLiteral("s:Manual"));
        QCOMPARE(b.at("P1"), QStringLiteral("n:1"));
        QVERIFY2(b.at("Q1").startsWith(QStringLiteral("s:")) && b.at("Q1").contains(QStringLiteral("books")), qPrintable(b.at("Q1")));
        QCOMPARE(b.at("R1"), QStringLiteral("s:P2"));
    }

    // What a number format code is, as CELL names it.
    void numberFormatsAreNamedAsCellNamesThem()
    {
        using jp::office::sheet::summarizeFormat;
        const struct {
            const char *code;
            const char *name;
        } cases[] = {
            {"General", "G"}, {"0", "F0"}, {"0.00", "F2"}, {"#,##0", ",0"}, {"#,##0.00", ",2"}, {"0%", "P0"}, {"0.00%", "P2"}, {"0.00E+00", "S2"}, {"$#,##0_);($#,##0)", "C0"},
            {"$#,##0_);[Red]($#,##0)", "C0-"}, {"#,##0.0_);(#,##0.0)", ",1"}, {"(0.0)", "F1()"}, {"d-mmm-yy", "D1"}, {"d-mmm", "D2"}, {"mmm-yy", "D3"}, {"m/d/yy", "D4"},
            {"m/d/yyyy", "D4"}, {"mm/dd", "D5"}, {"h:mm:ss AM/PM", "D6"}, {"h:mm AM/PM", "D7"}, {"h:mm:ss", "D8"}, {"h:mm", "D9"}, {"@", "G"}, {"[$EUR-407] #,##0.00", "C2"},
            {"0.00 \"m\"", "F2"}, {"# ?/?", "G"},
        };
        for (const auto &c : cases) QCOMPARE(summarizeFormat(QString::fromLatin1(c.code)).code, QString::fromLatin1(c.name));
        QVERIFY(summarizeFormat(QStringLiteral("0;[Red]-0")).negativeColor);
        QVERIFY(!summarizeFormat(QStringLiteral("[Red]0;-0")).negativeColor);
        QVERIFY(summarizeFormat(QStringLiteral("(0)")).parentheses);
    }

    // A load that registers formulas (a hundred thousand of them) stops where the cancel flag says: a window that is closed does not wait for the rest.
    void aLoadStopsWhereTheCancelFlagIsSetWhileFormulasAreRegistered()
    {
        QString rows;
        rows.reserve(100000 * 50);
        for (int r = 1; r <= 100000; ++r) rows += rowXml(r, cellXml(QStringLiteral("A%1").arg(r), QStringLiteral("1+1")));
        Package package;
        Workbook book;
        QString why;
        QVERIFY(package.readLazy(buildXlsx({worksheet(rows)}), &why) && book.open(package, &why));
        std::atomic<bool> stop{true};
        Calculation c(book);
        c.setCancel(&stop);
        QVERIFY(!c.load());
        QVERIFY2(c.formulaCount() <= 4096 + 8, qPrintable(QStringLiteral("%1 formulas registered after the flag was set").arg(c.formulaCount())));
        // (and without the flag, all of them)
        std::atomic<bool> go{false};
        Calculation all(book);
        all.setCancel(&go);
        QVERIFY(all.load());
        QCOMPARE(all.formulaCount(), qint64(100000));
    }

    // A formula that is being worked out stops at the cancel flag too: one that reads a million cells is not waited for to the end. The flag is set from a hook that is called as the
    // formula reads a block of cells, which is certainly in the middle of it (so the test is of what the formula does after the flag, not of when a thread gets to run).
    void aFormulaBeingWorkedOutStopsAtTheCancelFlag()
    {
        QString rows;
        rows.reserve(300000 * 40);
        for (int r = 1; r <= 300000; ++r) rows += rowXml(r, constant(QStringLiteral("A%1").arg(r), QString::number(r)) + (r == 1 ? cellXml(QStringLiteral("C1"), QStringLiteral("SUMPRODUCT((A1:A300000*2+1)*(A1:A300000-3)*(A1:A300000+7)*(A1:A300000+9))")) : QString()));
        const QByteArray zip = buildXlsx({worksheet(rows)});
        // worked out whole, the formula reads its four ranges
        Book whole;
        QVERIFY(whole.open(zip));
        int allReads = 0;
        whole.calc->setVisitHook([&] { ++allReads; });
        QVERIFY(whole.calc->recalculate().finished);
        QCOMPARE(allReads, 4);
        // with the flag set as the first is read, it reads no other
        Book cut;
        QVERIFY(cut.open(zip));
        std::atomic<bool> stop{false};
        cut.calc->setCancel(&stop);
        int reads = 0;
        cut.calc->setVisitHook([&] {
            ++reads;
            stop = true;
        });
        const Calculation::Progress p = cut.calc->recalculate(0, nullptr);
        QVERIFY(p.cancelled);
        QVERIFY2(reads <= 1, qPrintable(QStringLiteral("%1 blocks of cells were read after the flag was set").arg(reads)));
        // what was cut is to be worked out again
        QVERIFY(cut.calc->isDirty());
        stop = false;
        cut.calc->setVisitHook(nullptr);
        QVERIFY(cut.calc->recalculate().finished);
        QCOMPARE(cut.at("C1"), whole.at("C1"));
    }

    // A formula that the cancel flag stopped in the middle is worked out again, and the count of formulas worked out has it once, not once for each try. The flag is set from the hook
    // that is called as the formula reads its first block of cells, so the stop is certainly inside the formula (the blocks are long enough that it looks at the flag again after that).
    void aFormulaStoppedInTheMiddleIsCountedOnce()
    {
        QString rows;
        for (int r = 1; r <= 5000; ++r) rows += rowXml(r, constant(QStringLiteral("A%1").arg(r), QString::number(r)) + (r == 1 ? cellXml(QStringLiteral("C1"), QStringLiteral("SUMPRODUCT((A1:A5000+1)*(A1:A5000+2))")) : QString()));
        const QByteArray zip = buildXlsx({worksheet(rows)});
        Book whole;
        QVERIFY(whole.open(zip));
        QVERIFY(whole.calc->recalculate().finished);
        Book b;
        QVERIFY(b.open(zip));
        std::atomic<bool> stop{false};
        b.calc->setCancel(&stop);
        b.calc->setVisitHook([&] { stop = true; });
        const qint64 evaluated = b.calc->evaluations();
        QVERIFY(b.calc->recalculate(0, nullptr).cancelled);
        QVERIFY(b.calc->isDirty());
        QCOMPARE(b.calc->evaluations() - evaluated, qint64(0));   // (stopped: not worked out yet)
        b.calc->setVisitHook(nullptr);
        stop = false;
        QVERIFY(b.calc->recalculate().finished);
        QCOMPARE(b.calc->evaluations() - evaluated, qint64(1));
        QCOMPARE(b.at("C1"), whole.at("C1"));
    }

    // With formulas kept apart (the file's results are what is shown for those the engine cannot work out), a formula that the file stored no result for is kept apart too, unless it
    // is asked to be worked out: a workbook that another program wrote has no results, and a window has nothing else to show.
    void aFormulaWithNoStoredResultIsWorkedOutWhenAskedTo()
    {
        const QString rows = rowXml(1, constant("A1", "2") + constant("B1", "3") + cellXml("C1", "A1*B1"));
        CalcOptions yardstick;
        yardstick.keepApart = true;
        Book kept;
        QVERIFY(kept.open(buildXlsx({worksheet(rows)}), yardstick));
        QVERIFY(settle(kept).finished);
        QCOMPARE(kept.at("C1"), QStringLiteral("-"));
        QCOMPARE(kept.calc->keptClass(0, 0, 2), 'N');
        CalcOptions window = yardstick;
        window.workOutWhatHasNoResult = true;
        Book worked;
        QVERIFY(worked.open(buildXlsx({worksheet(rows)}), window));
        QVERIFY(settle(worked).finished);
        QCOMPARE(worked.at("C1"), QStringLiteral("n:6"));
        QCOMPARE(worked.calc->keptClass(0, 0, 2), char(0));
    }

    // Each result of a recalculation is told to the sink: the value of every formula worked out, each cell of an array, and the 0 of one in a circle; what is kept apart is not.
    void everyResultOfARecalculationIsToldToTheSink()
    {
        const QString rows = rowXml(1, constant("A1", "2") + constant("B1", "3") + cellXml("C1", "A1*B1") + cellXml("D1", "\"x\"&A1", QString(), "str") + cellXml("E1", "F1+1") + cellXml("F1", "E1+1"))
                             + rowXml(2, constant("A2", "5") + cellXml("B2", "_xll.NOPE(A2)", "99"))
                             + rowXml(3, QStringLiteral("<c r=\"A3\"><f t=\"array\" ref=\"A3:B4\">A1:B2*2</f><v>4</v></c>"));
        CalcOptions options;
        options.keepApart = true;
        options.workOutWhatHasNoResult = true;   // (the formulas here store none)
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)}), options));
        QMap<QString, QString> told;
        int calls = 0;
        b.calc->setResultSink([&](int sheet, quint32 row, quint32 col, const Value &v) {
            ++calls;
            told.insert(QStringLiteral("%1:%2").arg(sheet).arg(cellName(row, col)), v.debug());
        });
        QVERIFY(settle(b).finished);
        QCOMPARE(told.value("0:C1"), QStringLiteral("n:6"));
        QCOMPARE(told.value("0:D1"), QStringLiteral("s:x2"));
        QVERIFY2(!told.contains("0:E1") && !told.contains("0:F1"), "a formula in a circle, kept apart, is told");
        QVERIFY2(!told.contains("0:B2"), "a formula kept apart is told");
        QCOMPARE(told.value("0:A3"), QStringLiteral("n:4"));
        QCOMPARE(told.value("0:B3"), QStringLiteral("n:6"));
        QCOMPARE(told.value("0:A4"), QStringLiteral("n:10"));
        QVERIFY(calls >= 6);
        // not kept apart, the 0 of a formula in a circle is told, and so is the error of one that calls what is not there
        Book plain;
        QVERIFY(plain.open(buildXlsx({worksheet(rows)})));
        QMap<QString, QString> plainTold;
        plain.calc->setResultSink([&](int sheet, quint32 row, quint32 col, const Value &v) { plainTold.insert(QStringLiteral("%1:%2").arg(sheet).arg(cellName(row, col)), v.debug()); });
        QVERIFY(settle(plain).finished);
        QCOMPARE(plainTold.value("0:E1"), QStringLiteral("n:0"));
        QCOMPARE(plainTold.value("0:F1"), QStringLiteral("n:0"));
        QCOMPARE(plainTold.value("0:B2"), QStringLiteral("e:#NAME?"));
    }

    // An array formula that gives one value, or an error, shows it in every cell of its range; but the cells of one kept apart (a formula the engine cannot read) are the file's, and the error of the
    // master is not told to them.
    void anArraysScalarIsToldToItsCellsUnlessItIsKeptApart()
    {
        const QString rows = rowXml(1, constant("A1", "2") + QStringLiteral("<c r=\"C1\"><f t=\"array\" ref=\"C1:C3\">1+</f><v>7</v></c><c r=\"E1\"><f t=\"array\" ref=\"E1:E3\">1/0</f><v>1</v></c>"))
                             + rowXml(2, QStringLiteral("<c r=\"C2\"><v>8</v></c><c r=\"E2\"><v>1</v></c>")) + rowXml(3, QStringLiteral("<c r=\"C3\"><v>9</v></c><c r=\"E3\"><v>1</v></c>"));
        Book b;
        QString why;
        QVERIFY(b.package.readLazy(buildXlsx({worksheet(rows)}), &why) && b.book.open(b.package, &why));
        b.calc.reset(new Calculation(b.book, CalcOptions()));
        QMap<QString, QString> told;
        b.calc->setResultSink([&](int sheet, quint32 row, quint32 col, const Value &v) { told.insert(QStringLiteral("%1:%2").arg(sheet).arg(cellName(row, col)), v.debug()); });   // (before the load: the window's way)
        QVERIFY(b.calc->load());
        QVERIFY(settle(b).finished);
        QCOMPARE(told.value("0:C1"), QStringLiteral("e:#NAME?"));
        QVERIFY2(!told.contains("0:C2") && !told.contains("0:C3"), "the file's cells of an array kept apart are told the master's error");
        QCOMPARE(b.at("C2"), QStringLiteral("n:8"));
        for (const char *cell : {"0:E1", "0:E2", "0:E3"}) QCOMPARE(told.value(QString::fromLatin1(cell)), QStringLiteral("e:#DIV/0!"));
    }

    // The closing of a circle of two hundred thousand formulas is done in slices of the work given: none does more than that and a chunk (the work is counted, so that the test is the
    // same on a machine of any speed; the thread's time of the longest slice is told, for the reader).
    void aCircleIsClosedInSlicesOfBoundedWork()
    {
        const int n = 200000;
        QString rows;
        rows.reserve(n * 60);
        for (int r = 1; r <= n; ++r) rows += rowXml(r, cellXml(QStringLiteral("A%1").arg(r), QStringLiteral("A%1+1").arg(r == n ? 1 : r + 1)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        const qint64 budget = 3000;
        qint64 most = 0, slices = 0, mostMicros = 0;
        for (;;) {
            const qint64 t0 = jp::threadCpuMicros();
            const Calculation::Progress p = b.calc->recalculate(budget, nullptr, 0);
            mostMicros = std::max(mostMicros, jp::threadCpuMicros() - t0);
            most = std::max(most, p.work + p.jobItems);
            ++slices;
            if (p.finished) break;
            QVERIFY(slices < 1000000);
        }
        qInfo() << "the longest slice of a circle of" << n << ":" << most << "units of work," << mostMicros << "microseconds of the thread's time";
        QVERIFY2(most <= budget + kSliceSlack, qPrintable(QStringLiteral("a slice did %1 units of work for a budget of %2").arg(most).arg(budget)));
        QVERIFY2(slices >= 50, qPrintable(QString::number(slices)));
        QVERIFY(b.circular("A1") && b.circular("A100000"));
        QCOMPARE(b.at("A1"), QStringLiteral("n:0"));
    }

    // Two hundred volatile formulas that two hundred thousand formulas read (a thousand each): marking them to be worked out again is done in slices (counted: the most one step does is a
    // chunk, and the dependents of one cell, which the graph gives at once), and a call to work everything out again does nothing itself: it is the slices that mark.
    void marksForARecalculationAreMadeInSlicesOfBoundedWork()
    {
        const int volatileCells = 200, n = 200000;
        QString rows;
        rows.reserve(n * 60);
        for (int r = 1; r <= volatileCells; ++r) rows += rowXml(r, cellXml(QStringLiteral("A%1").arg(r), QStringLiteral("NOW()")));
        for (int r = volatileCells + 1; r <= volatileCells + n; ++r) rows += rowXml(r, cellXml(QStringLiteral("A%1").arg(r), QStringLiteral("A%1+%2").arg(r % volatileCells + 1).arg(r)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        QVERIFY(settle(b).finished);
        const qint64 budget = 3000, slack = kSliceSlack + 1000;   // (one cell's dependents are given at once)
        // the next recalculation begins by marking what reads them: every one of the formulas
        qint64 most = 0, slices = 0, evaluated = 0;
        for (;;) {
            const Calculation::Progress p = b.calc->recalculate(budget, nullptr, 0);
            most = std::max(most, p.work + p.jobItems);
            evaluated += p.evaluated;
            ++slices;
            if (p.finished) break;
            QVERIFY(slices < 1000000);
        }
        QVERIFY2(most <= budget + slack, qPrintable(QStringLiteral("a slice did %1 units of work for a budget of %2").arg(most).arg(budget)));
        QCOMPARE(evaluated, qint64(volatileCells + n));
        // stopped while the marks are part way, and then finished: every formula that reads a volatile one is worked out, as if the marks had not been stopped
        b.calc->setNow(51000);
        std::atomic<bool> stop{false};
        QVERIFY(!b.calc->recalculate(budget, &stop, 0).finished);
        stop = true;
        QVERIFY(b.calc->recalculate(budget, &stop, 0).cancelled);
        stop = false;
        QVERIFY(settle(b).finished);
        QCOMPARE(b.at("A200200"), QStringLiteral("n:251200"));
        QCOMPARE(b.at("A100000"), QStringLiteral("n:151000"));
        QCOMPARE(b.at("A201"), QStringLiteral("n:51201"));
        // all of it again: asking marks nothing (the count says how many are to be done at once), and the slices that follow mark and work
        b.calc->invalidateAll();
        QCOMPARE(b.calc->dirtyCount(), qint64(volatileCells + n));
        QVERIFY(b.calc->isDirty());
        most = slices = 0;
        for (;;) {
            const Calculation::Progress p = b.calc->recalculate(budget, nullptr, 0);
            most = std::max(most, p.work + p.jobItems);
            ++slices;
            if (p.finished) break;
            QVERIFY(slices < 1000000);
        }
        QVERIFY2(most <= budget + slack, qPrintable(QStringLiteral("a slice did %1 units of work for a budget of %2").arg(most).arg(budget)));
        QVERIFY(!b.calc->isDirty());
    }

    // What is marked does not depend on how the changed cells are asked of the graph: one at a time, as blocks of cells once a cell is read by very many formulas, or as blocks asked in halves
    // (the readers of a block being too many for one question). Every value, kept class, and mark of a workbook with all the kinds of formula is the same, after the same edits.
    void markingTheChangedCellsInBlocksMarksWhatMarkingThemOneByOneDoes()
    {
        const int n = 400;
        QString rows1, rows2;
        const QString definedNames = QStringLiteral("<definedName name=\"Series\">Sheet1!$A$1:$A$%1</definedName>").arg(n);
        for (int r = 1; r <= n; ++r) {
            QString cells = constant(QStringLiteral("A%1").arg(r), QString::number(r)) + cellXml(QStringLiteral("B%1").arg(r), QStringLiteral("A%1*2").arg(r), QString::number(r * 2));
            if (r % 2 == 0) cells += cellXml(QStringLiteral("C%1").arg(r), QStringLiteral("SUM($A:$A)+%1").arg(r), QString::number(n * (n + 1) / 2 + r));
            if (r <= 8) cells += cellXml(QStringLiteral("F%1").arg(r), QStringLiteral("SUM(A$1:A$%1)+%2").arg(n).arg(r), QString::number(n * (n + 1) / 2 + r)) + cellXml(QStringLiteral("L%1").arg(r), QStringLiteral("SUM(Series)+%1").arg(r), QString::number(n * (n + 1) / 2 + r));
            if (r == 1) {
                cells += cellXml(QStringLiteral("H1"), QStringLiteral("FOO(A1)"), QStringLiteral("7")) + cellXml(QStringLiteral("I1"), QStringLiteral("H1+A2"), QStringLiteral("0"));
                cells += cellXml(QStringLiteral("H3"), QStringLiteral("FORECAST.ETS(%1,B1:B%2,A1:A%2)").arg(n + 1).arg(n), QStringLiteral("5")) + cellXml(QStringLiteral("I3"), QStringLiteral("H3+A3"), QStringLiteral("0"));
                cells += cellXml(QStringLiteral("H4"), QStringLiteral("NOW()"), QStringLiteral("45000")) + cellXml(QStringLiteral("I4"), QStringLiteral("H4+A1"), QStringLiteral("0"));
                cells += cellXml(QStringLiteral("H6"), QStringLiteral("[1]Sheet1!A1"), QStringLiteral("5")) + cellXml(QStringLiteral("I6"), QStringLiteral("SUM(H6,A1)"), QStringLiteral("0"));
                cells += cellXml(QStringLiteral("H7"), QStringLiteral("A1*A2"));
                cells += cellXml(QStringLiteral("J1"), QStringLiteral("J2+A1"), QStringLiteral("0")) + cellXml(QStringLiteral("J2"), QStringLiteral("J1*0.5"), QStringLiteral("0"));
                cells += cellXml(QStringLiteral("K1"), QStringLiteral("INDIRECT(\"A\"&(2+2))"), QStringLiteral("4")) + cellXml(QStringLiteral("K2"), QStringLiteral("OFFSET(A1,2,0)"), QStringLiteral("3"));
                cells += cellXml(QStringLiteral("M1"), QStringLiteral("SEQUENCE(3)+A1"), QStringLiteral("2"));
            }
            rows1 += rowXml(r, cells);
        }
        rows2 = rowXml(1, cellXml(QStringLiteral("A1"), QStringLiteral("Sheet1!A1+SUM(Sheet1!A1:A%1)").arg(n), QStringLiteral("0")));
        QStringList refs;
        for (int r = 1; r <= n; ++r) refs << QStringLiteral("A%1").arg(r) << QStringLiteral("B%1").arg(r) << QStringLiteral("C%1").arg(r);
        for (const char *ref : {"F1", "F8", "L1", "L8", "H1", "I1", "H3", "I3", "H4", "I4", "H6", "I6", "H7", "J1", "J2", "K1", "K2", "M1", "M2", "M3"}) refs << QString::fromLatin1(ref);
        struct Mode { size_t many, entries; };
        QStringList results[3];
        qint64 dirtyAfterEdits[3] = {0, 0, 0}, dirtyAtEnd[3] = {0, 0, 0}, grouped[3] = {0, 0, 0};
        const Mode modes[3] = {{size_t(-1), 0}, {5, 262144}, {0, 60}};   // (off; on; on from the first cell, with a question limited to 60 entries so that blocks are asked in halves)
        for (int m = 0; m < 3; ++m) {
            CalcOptions options;
            options.keepApart = true;
            options.keepStoredFirst = true;
            options.goRoundCircles = true;
            Book b;
            QVERIFY(b.open(buildXlsx({worksheet(rows1), worksheet(rows2)}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), definedNames), options));
            b.calc->setBlockingForTest(modes[m].many, modes[m].entries);
            b.calc->setIteration(true, 50, 0.0001);
            QVERIFY(settle(b).finished);
            // a few hundred of the cells that are read by many formulas, some of them in runs and some scattered
            for (int r = 1; r <= n; ++r)
                if (r % 3 == 0 || (r * 7919) % 11 == 0) QVERIFY(b.set(QStringLiteral("A%1").arg(r), Value::number(r * 10 + 1)));
            dirtyAfterEdits[m] = b.calc->dirtyCount();
            QVERIFY(settle(b).finished);
            dirtyAtEnd[m] = b.calc->dirtyCount();
            grouped[m] = b.calc->groupingWork();
            for (const QString &ref : refs)
                results[m] << QStringLiteral("%1 %2 t%3 c%4 k%5").arg(ref, b.at(ref)).arg(b.tainted(ref)).arg(b.circular(ref)).arg(int(b.calc->keptClass(0, b.row(ref), b.col(ref))));
            results[m] << b.at(QStringLiteral("A1"), 1);
        }
        QVERIFY(grouped[0] == 0 && grouped[1] > 0 && grouped[2] > 0);   // (the blocks were made, and were not with blocking off)
        for (int m = 1; m < 3; ++m) {
            QCOMPARE(results[m].size(), results[0].size());
            for (int i = 0; i < results[0].size(); ++i) QCOMPARE(results[m][i], results[0][i]);
            QCOMPARE(dirtyAfterEdits[m], dirtyAfterEdits[0]);
            QCOMPARE(dirtyAtEnd[m], dirtyAtEnd[0]);
        }
    }

    // A block of changed cells whose cells are each read by very many different formulas is asked in halves, so that no question gives more than the limit and no slice does much more work than it was given.
    void aBlockOfCellsEachReadByManyFormulasIsAskedInBoundedSteps()
    {
        const int cells = 256, readers = 100;
        QString rows;
        for (int r = 1; r <= cells; ++r) rows += rowXml(r, cellXml(QStringLiteral("A%1").arg(r), QStringLiteral("NOW()")));
        for (int r = 0; r < cells * readers; ++r) rows += rowXml(cells + 1 + r, cellXml(QStringLiteral("A%1").arg(cells + 1 + r), QStringLiteral("A%1+%2").arg(r / readers + 1).arg(r % readers)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        const size_t limit = 1000;
        b.calc->setBlockingForTest(10, limit);
        QVERIFY(settle(b).finished);
        const qint64 budget = 3000;
        qint64 most = 0, evaluated = 0, slices = 0;
        for (;;) {
            const Calculation::Progress p = b.calc->recalculate(budget, nullptr, 0);
            most = std::max(most, p.work + p.jobItems);
            evaluated += p.evaluated;
            ++slices;
            if (p.finished) break;
            QVERIFY(slices < 1000000);
        }
        QCOMPARE(evaluated, qint64(cells + cells * readers));
        QVERIFY2(most <= budget + kSliceSlack + 10 * qint64(limit), qPrintable(QStringLiteral("a slice did %1 units of work for a budget of %2").arg(most).arg(budget)));
    }

    // Changed cells that never make a run (a formula in every other row, each reading the whole column) are grouped once, in work that grows as n log n, not as the square of n.
    void changedCellsThatMakeNoRunAreGroupedInWorkThatGrowsAsNLogN()
    {
        const int n = 4000;
        QString rows = rowXml(1, constant(QStringLiteral("A1"), QStringLiteral("1")));
        for (int r = 1; r <= n; ++r) rows += rowXml(2 * r, cellXml(QStringLiteral("C%1").arg(2 * r), QStringLiteral("SUM($A:$A)+%1").arg(r), QString::number(1 + r)));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        b.calc->setBlockingForTest(100, 262144);
        QVERIFY(settle(b).finished);
        QElapsedTimer timer;
        timer.start();
        QVERIFY(b.set(QStringLiteral("A1"), Value::number(2)));
        QVERIFY(settle(b).finished);
        qInfo("scattered: %d ms, grouping work %lld", int(timer.elapsed()), b.calc->groupingWork());
        QCOMPARE(b.at(QStringLiteral("C%1").arg(2 * n)), QStringLiteral("n:%1").arg(2 + n));
        QVERIFY2(b.calc->groupingWork() > 0 && b.calc->groupingWork() <= qint64(20) * n * 12, qPrintable(QString::number(b.calc->groupingWork())));
    }

    // A stop is cheap: stopping a recalculation with tens of thousands of formulas waiting for each other does nothing in the call that is stopped, and what it left is put right a chunk at
    // a time by the calls that follow, which then go on and come to the right values.
    void aStopCostsNothingAndWhatItLeftIsPutRightInSlices()
    {
        const int n = 200000;
        QString rows;
        rows.reserve(n * 60);
        for (int r = 1; r < n; ++r) rows += rowXml(r, cellXml(QStringLiteral("A%1").arg(r), QStringLiteral("A%1+1").arg(r + 1)));
        rows += rowXml(n, constant(QStringLiteral("A%1").arg(n), "1"));
        Book b;
        QVERIFY(b.open(buildXlsx({worksheet(rows)})));
        std::atomic<bool> stop{false};
        const qint64 budget = 3000;
        // (each formula waits for the one below it: the stack is as deep as the formulas begun)
        for (int slices = 0; slices < 60; ++slices) QVERIFY(!b.calc->recalculate(budget, &stop, 0).finished);
        stop = true;
        const Calculation::Progress cut = b.calc->recalculate(budget, &stop, 0);
        QVERIFY(cut.cancelled);
        QVERIFY2(cut.jobItems <= kSliceSlack, qPrintable(QStringLiteral("the call that was stopped did %1 units of work").arg(cut.jobItems)));
        QVERIFY(b.calc->isDirty());
        stop = false;
        qint64 most = 0;
        for (qint64 slices = 0;; ++slices) {
            const Calculation::Progress p = b.calc->recalculate(budget, &stop, 0);
            most = std::max(most, p.work + p.jobItems);
            if (p.finished) break;
            QVERIFY(slices < 1000000);
        }
        QVERIFY2(most <= budget + kSliceSlack, qPrintable(QStringLiteral("a slice did %1 units of work for a budget of %2").arg(most).arg(budget)));
        QCOMPARE(b.at("A1"), QStringLiteral("n:200000"));
        QCOMPARE(b.at("A100000"), QStringLiteral("n:100001"));
        QVERIFY(!b.calc->isDirty());
    }
};

JP_TEST_CLASS(SheetCalculationTests)
#include "tst_sheet_calculation.moc"
