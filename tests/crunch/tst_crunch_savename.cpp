// Save As in JeffCrunch starts with a name made from the first cell that holds words in a workbook that has never been saved under a name; the rest of the rule is the shared one (see tests/shell/tst_shell_filenames.cpp).
#include "app/crunchwindow.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "../localepin.h"
#include "../testrunner.h"

#include <QAction>
#include <QFileInfo>
#include <QTest>

using namespace jp;
using namespace crunchtest;

class CrunchSaveNameTests : public QObject {
    Q_OBJECT
    std::unique_ptr<PinnedLocale> m_pin;

    // The start name Save As gives the dialog, with the person cancelling.
    static QString startOf(EditWindow &e)
    {
        QString start;
        e.win.w.setSavePicker([&](const QString &s, const QString &) {
            start = s;
            return QString();
        });
        e.win.w.act(QStringLiteral("file.saveAs"))->trigger();
        e.win.w.setSavePicker({});
        return QFileInfo(start).completeBaseName();
    }
    static bool fill(EditWindow &e, quint32 row, quint32 col, const QString &text)
    {
        return e.win.w.session()->type(0, row, col, text).ok && e.settle();
    }

private Q_SLOTS:
    void init() { m_pin = std::make_unique<PinnedLocale>(); }
    void cleanup() { m_pin.reset(); }

    void theFirstCellWithWordsNamesTheFile_data()
    {
        QTest::addColumn<QString>("typed");
        QTest::addColumn<QString>("expected");
        QTest::newRow("text") << QStringLiteral("Budget Plan 2027") << QStringLiteral("Budget Plan 2027");
        QTest::newRow("characters not allowed") << QStringLiteral("Q3: plan/draft? <v2>") << QStringLiteral("Q3 plan draft v2");
        QTest::newRow("very long") << QString(QStringLiteral("word ")).repeated(60) << QString(QStringLiteral("word ")).repeated(16).trimmed();
        QTest::newRow("only spaces") << QStringLiteral("     ") << QStringLiteral("Book1");
        QTest::newRow("a number") << QStringLiteral("42") << QStringLiteral("Book1");
        QTest::newRow("a yes or no") << QStringLiteral("=TRUE") << QStringLiteral("Book1");
        QTest::newRow("a number typed as text") << QStringLiteral("'42") << QStringLiteral("42");
        QTest::newRow("a formula that gives text") << QStringLiteral("=\"Plan\"&\" B\"") << QStringLiteral("Plan B");
        QTest::newRow("an error") << QStringLiteral("=1/0") << QStringLiteral("Book1");
        QTest::newRow("a formula that gives a number") << QStringLiteral("=1+2") << QStringLiteral("Book1");
        QTest::newRow("a device name") << QStringLiteral("CON") << QStringLiteral("Book1");
        QTest::newRow("right to left") << QString::fromUtf8("\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d") << QString::fromUtf8("\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d");
    }
    void theFirstCellWithWordsNamesTheFile()
    {
        QFETCH(QString, typed);
        QFETCH(QString, expected);
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY(fill(e, 0, 0, typed));
        const QString name = startOf(e);
        QCOMPARE(name, expected == QLatin1String("Book1") ? e.win.w.displayName() : expected);   // ("Book1": the default name, whatever number this window has)
        e.win.w.setWindowModified(false);
    }

    void numbersAndDatesArePassedOverForTheFirstWords()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY(fill(e, 0, 0, QStringLiteral("1/15/2024")));
        QVERIFY(fill(e, 0, 1, QStringLiteral("12")));
        QCOMPARE(startOf(e), e.win.w.displayName());   // (only a date and a number: the default name)
        QVERIFY(fill(e, 0, 2, QStringLiteral("Sales by Region")));
        QCOMPARE(startOf(e), QStringLiteral("Sales by Region"));
        QVERIFY(fill(e, 0, 3, QStringLiteral("Later words")));
        QCOMPARE(startOf(e), QStringLiteral("Sales by Region"));
        e.win.w.setWindowModified(false);
    }

    void theSearchGoesOnPastCellsThatGiveNothingAndKeepsRowThenColumnOrder()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY(fill(e, 0, 0, QStringLiteral("=1/0")));
        QVERIFY(fill(e, 0, 1, QStringLiteral("***")));
        QVERIFY(fill(e, 1, 0, QStringLiteral("Second row")));
        QVERIFY(fill(e, 0, 3, QStringLiteral("Later column")));
        QCOMPARE(startOf(e), QStringLiteral("Later column"));   // (the first row's cells come before the second row's)
        e.win.w.setWindowModified(false);
    }

    void aCellFarFromTheCornerIsNotLookedFor()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY(fill(e, crunch::EditSession::kMostNameRows + 5, 0, QStringLiteral("Far away")));
        QCOMPARE(startOf(e), e.win.w.displayName());
        QVERIFY(fill(e, crunch::EditSession::kMostNameRows - 1, crunch::EditSession::kMostNameColumns - 1, QStringLiteral("Last corner")));
        QCOMPARE(startOf(e), QStringLiteral("Last corner"));
        e.win.w.setWindowModified(false);
    }

    // Only the first visible sheet is looked in: a chart sheet in front gives the default name, and a hidden sheet in front is passed over.
    void aChartSheetFirstGivesTheDefaultAndAHiddenSheetIsPassedOver()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        QVERIFY(fill(e, 0, 0, QStringLiteral("On the sheet")));
        int made = -1;
        QVERIFY(e.win.w.session()->insertSheet(0, QStringLiteral("Front"), &made).ok);
        QVERIFY(e.settle());
        QVERIFY(e.win.w.session()->type(made, 0, 0, QStringLiteral("On the front sheet")).ok && e.settle());
        QCOMPARE(startOf(e), QStringLiteral("On the front sheet"));
        QVERIFY(e.win.w.session()->setSheetHidden(made, true).ok);
        QVERIFY(e.settle());
        QCOMPARE(startOf(e), QStringLiteral("On the sheet"));
        QVERIFY(e.win.w.session()->setSheetHidden(made, false).ok);
        int chart = -1;
        QVERIFY(e.win.w.session()->insertChartSheet(made, QStringLiteral("Chart"), &chart).ok);
        QVERIFY(e.settle());
        QCOMPARE(startOf(e), e.win.w.displayName());
        e.win.w.setWindowModified(false);
    }

    void anEmptyWorkbookKeepsTheDefaultName()
    {
        EditWindow e;
        QVERIFY(e.openBlank());
        const QString name = startOf(e);
        QVERIFY(!name.isEmpty());
        QCOMPARE(name, e.win.w.displayName());
        e.win.w.setWindowModified(false);
    }

    void aWorkbookThatHasANameKeepsIt()
    {
        EditWindow e;
        QVERIFY(e.open(editBook(), QStringLiteral("kept.xlsx")));
        QVERIFY(fill(e, 5, 5, QStringLiteral("Another Name")));
        QCOMPARE(startOf(e), QStringLiteral("kept"));
        e.win.w.setWindowModified(false);
    }

    void aCopyOfAFileKeepsItsOwnName()
    {
        EditWindow e;
        e.path = e.folder.write(QStringLiteral("source.xlsx"), editBook());
        QSignalSpy loaded(&e.win.w, &CrunchWindow::loadFinished);
        QVERIFY(e.win.w.openFile(e.path, OpenHow::Copy));
        QVERIFY(loaded.count() > 0 || loaded.wait(20000));
        QVERIFY(e.settle());
        QVERIFY(startOf(e).contains(QStringLiteral("source")));
        e.win.w.setWindowModified(false);
    }
};

JP_TEST_CLASS(CrunchSaveNameTests)
#include "tst_crunch_savename.moc"
