// Tests of how a typed entry is tidied before it is kept, as a person sees it: a formula typed in lower case (cell references, functions, TRUE and FALSE, a name the workbook defines) is
// shown and saved the way the file writes it, and a date typed without its year is shown as a day and a month. The entries are typed into the cell's line and finished with Enter.
#include "../localepin.h"
#include "editwindow.h"
#include "findbooks.h"
#include "savedok.h"

#include "calc/dates.h"
#include "sheet/entry.h"

#include <QFile>
#include <QLineEdit>
#include <QSignalSpy>

#include "../testrunner.h"

using namespace crunchtest;

namespace {

//   Sheet1: A1 = 1, A2 = 2, A3 = 3, B2 = 10, B3 = 20, B4 = 30, C1 = 5 (the name Rate)
//   my sheet: A1 = 7
QByteArray entriesBook()
{
    const QByteArray one = worksheet(rowsOfSpecs({QStringLiteral("A1=1"), QStringLiteral("A2=2"), QStringLiteral("A3=3"), QStringLiteral("B2=10"), QStringLiteral("B3=20"), QStringLiteral("B4=30"), QStringLiteral("C1=5")}));
    const QByteArray two = worksheet(rowsOfSpecs({QStringLiteral("A1=7")}));
    return buildXlsx({one, two}, QByteArray(), QString(), QString(), QByteArray(), QStringList({QStringLiteral("Sheet1"), QStringLiteral("my sheet")}),
                     QStringLiteral("<definedName name=\"Rate\">Sheet1!$C$1</definedName>"));
}

QString serialOf(int year, int month, int day)
{
    double serial = 0;
    jp::calc::dateToSerial(year, month, day, jp::calc::DateSystem::Date1900, &serial);
    return QStringLiteral("n:%1").arg(serial, 0, 'f', 0);
}

} // namespace

class CrunchEntriesTests : public QObject {
    Q_OBJECT

    // Types into F<row> and finishes with Enter.
    static void typeInto(EditWindow &e, int row, const QString &text)
    {
        e.select(QStringLiteral("F%1").arg(row));
        e.enter(text);
    }

private Q_SLOTS:
    void formulasTypedInLowerCaseAreKeptInCapitals_data()
    {
        QTest::addColumn<QString>("typed");
        QTest::addColumn<QString>("bar");
        QTest::addColumn<QString>("value");
        QTest::newRow("cells") << "=a1+b2" << "=A1+B2" << "n:11";
        QTest::newRow("function and range") << "=sum(b2:b4)" << "=SUM(B2:B4)" << "n:60";
        QTest::newRow("function and range 2") << "=sum(a1:a3)" << "=SUM(A1:A3)" << "n:6";
        QTest::newRow("fixed parts") << "=$a$1+a$2+$a3" << "=$A$1+A$2+$A3" << "n:6";
        QTest::newRow("whole column") << "=sum(b:b)" << "=SUM(B:B)" << "n:60";
        QTest::newRow("sheet name with spaces") << "='my sheet'!a1*2" << "='my sheet'!A1*2" << "n:14";
        QTest::newRow("sheet name case kept") << "=Sheet1!a1+1" << "=Sheet1!A1+1" << "n:2";
        QTest::newRow("defined name") << "=rate*2" << "=Rate*2" << "n:10";
        QTest::newRow("defined name already right") << "=Rate*2" << "=Rate*2" << "n:10";
        QTest::newRow("text in quotes kept") << "=if(a1>0,\"a1 b2\",\"sum(x)\")" << "=IF(A1>0,\"a1 b2\",\"sum(x)\")" << "s:a1 b2";
        QTest::newRow("true and false") << "=if(true,a1,0)" << "=IF(TRUE,A1,0)" << "n:1";
        QTest::newRow("function with no cells") << "=pi()" << "=PI()" << "n:3.14159265358979";
        QTest::newRow("already right") << "=SUM(A1:A3)" << "=SUM(A1:A3)" << "n:6";
        QTest::newRow("spaces kept") << "= sum( a1 , a2 )" << "= SUM( A1 , A2 )" << "n:3";
    }
    void formulasTypedInLowerCaseAreKeptInCapitals()
    {
        QFETCH(QString, typed);
        QFETCH(QString, bar);
        QFETCH(QString, value);
        const PinnedLocale pin;
        EditWindow e;
        QVERIFY(e.open(entriesBook()));
        typeInto(e, 1, typed);
        QVERIFY(e.settle());
        e.select(QStringLiteral("F1"));
        QCOMPARE(e.win.w.formulaBar()->text(), bar);
        const QString got = e.valueAt(QStringLiteral("F1"));
        if (value.startsWith(QLatin1String("n:3.14"))) QVERIFY2(got.startsWith(QLatin1String("n:3.14159265358979")), qPrintable(got));
        else QCOMPARE(got, value);
    }

    void aDateTypedWithoutItsYearIsShownAsDayAndMonth_data()
    {
        const int year = QDate::currentDate().year();
        QTest::addColumn<QString>("typed");
        QTest::addColumn<QString>("shown");
        QTest::addColumn<QString>("value");
        QTest::newRow("1/2") << "1/2" << "2-Jan" << serialOf(year, 1, 2);
        QTest::newRow("12/31") << "12/31" << "31-Dec" << serialOf(year, 12, 31);
        QTest::newRow("month name and day") << "jan 2" << "2-Jan" << serialOf(year, 1, 2);
        QTest::newRow("day and month name") << "2 jan" << "2-Jan" << serialOf(year, 1, 2);
        QTest::newRow("with the year") << "1/2/2025" << "1/2/2025" << serialOf(2025, 1, 2);
        QTest::newRow("with a short year") << "1/2/25" << "1/2/2025" << serialOf(2025, 1, 2);
        QTest::newRow("a fraction when typed with a whole part") << "0 1/2" << " 1/2" << "n:0.5";
    }
    void aDateTypedWithoutItsYearIsShownAsDayAndMonth()
    {
        QFETCH(QString, typed);
        QFETCH(QString, shown);
        QFETCH(QString, value);
        const PinnedLocale pin;
        EditWindow e;
        QVERIFY(e.open(entriesBook()));
        typeInto(e, 1, typed);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("F1")), value);
        QCOMPARE(e.shownAt(QStringLiteral("F1")), shown);
    }

    // Typed in lower case, saved, and opened again: the file holds the formula in capitals, and the reopened workbook shows it so; the date without a year keeps its day-and-month look.
    void aSavedWorkbookHoldsTheTidiedEntries()
    {
        const PinnedLocale pin;
        QByteArray saved;
        {
            EditWindow e;
            QVERIFY(e.open(entriesBook()));
            typeInto(e, 1, QStringLiteral("=sum(b2:b4)+a1"));
            typeInto(e, 2, QStringLiteral("='my sheet'!a1+rate"));
            typeInto(e, 3, QStringLiteral("1/2"));
            QVERIFY(e.settle());
            QSignalSpy done(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY2(savedOk(done), "the save failed");
            QCOMPARE(savedFormula(e.path, QStringLiteral("F1")), QStringLiteral("SUM(B2:B4)+A1"));
            QCOMPARE(savedFormula(e.path, QStringLiteral("F2")), QStringLiteral("'my sheet'!A1+Rate"));
            QFile f(e.copyOfFile());
            QVERIFY(f.open(QIODevice::ReadOnly));
            saved = f.readAll();
        }
        EditWindow again;
        QVERIFY(again.open(saved, QStringLiteral("reopened.xlsx")));
        QVERIFY(again.settle());
        again.select(QStringLiteral("F1"));
        QCOMPARE(again.win.w.formulaBar()->text(), QStringLiteral("=SUM(B2:B4)+A1"));
        QCOMPARE(again.valueAt(QStringLiteral("F1")), QStringLiteral("n:61"));
        again.select(QStringLiteral("F2"));
        QCOMPARE(again.win.w.formulaBar()->text(), QStringLiteral("='my sheet'!A1+Rate"));
        QCOMPARE(again.valueAt(QStringLiteral("F2")), QStringLiteral("n:12"));
        QCOMPARE(again.shownAt(QStringLiteral("F3")), QStringLiteral("2-Jan"));
    }

    // What is not a formula is left as typed, and so are the structured references of a table (the file's own form).
    void whatIsNotAFormulaIsLeftAsTyped()
    {
        const PinnedLocale pin;
        EditWindow e;
        QVERIFY(e.open(entriesBook()));
        typeInto(e, 1, QStringLiteral("a1"));
        typeInto(e, 2, QStringLiteral("sum(b2)"));
        typeInto(e, 3, QStringLiteral("'=a1"));
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("s:a1"));
        QCOMPARE(e.valueAt(QStringLiteral("F2")), QStringLiteral("s:sum(b2)"));
        QCOMPARE(e.valueAt(QStringLiteral("F3")), QStringLiteral("s:=a1"));
        QCOMPARE(jp::office::sheet::toFileFormula(QStringLiteral("sum(tbl[col a],tbl[[#This Row],[col b]])+a1")), QStringLiteral("SUM(tbl[col a],tbl[[#This Row],[col b]])+A1"));
    }
};

JP_TEST_CLASS(CrunchEntriesTests)
#include "tst_crunch_entries.moc"
