// The paper sizes a printer offers, which the Size menus and Page Setup lists of the four apps show below their own list (libs/shell/app/printerpapers.h). The printer is a fake one here.
#include "../printerpapersfake.h"
#include "../testrunner.h"
#include "../isolatesettings.h"
#include "app/printerpapers.h"
#include "app/printpage.h"
#include "app/printsides.h"
#include "app/settings.h"

#include <QAction>
#include <QComboBox>
#include <QLibrary>
#include <QMenu>
#include <QPrinterInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QFile>
#include <QScopeGuard>
#include <QThread>
#include <atomic>
#include <memory>
#include <QtTest>
#include <cmath>
#include <limits>

using namespace jp;
using namespace jptest;

namespace {

QList<QSizeF> standardSizes() { return {QSizeF(612, 792), QSizeF(595.3, 841.9), QSizeF(612, 1008)}; }

QStringList texts(const QMenu &m)
{
    QStringList out;
    for (const QAction *a : m.actions()) out << (a->isSeparator() ? QStringLiteral("-") : a->text());
    return out;
}

class ShellPrinterPaperTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void noPrinterGivesNothing()
    {
        FakePaperSource fake;
        fake.printer.clear();
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        QVERIFY(jptest::settledExtras(standardSizes()).isEmpty());
    }

    void aPrinterThatReportsNothingGivesNothing()
    {
        FakePaperSource fake;
        ScopedPrinterPaperSource scope(&fake);
        QVERIFY(jptest::settledExtras(standardSizes()).isEmpty());
    }

    void sizesTheStandardListHasAreLeftOutWhateverTheirNameOrTurn()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        const QList<PrinterPaper> got = jptest::settledExtras(standardSizes());
        QStringList names;
        for (const PrinterPaper &p : got) names << p.name;
        // (letter a little off and A4 turned are the standard sizes; the absurd ones are refused)
        QCOMPARE(names, (QStringList{QStringLiteral("Label 2 x 4 in"), QStringLiteral("Photo 4 x 6 in"), QStringLiteral("Wide 20 x 22 in")}));
        // (a name that is the standard one's but a size that is not is kept: sizes are told apart by size)
        fake.list = {{QStringLiteral("Letter"), QSizeF(612, 700)}};
        QCOMPARE(jptest::settledExtras(standardSizes()).size(), 1);
    }

    void sizesAreUprightAndKeptToAQuarterPoint()
    {
        FakePaperSource fake;
        fake.list = {{QStringLiteral("Photo"), QSizeF(432.1, 288.14)}};
        ScopedPrinterPaperSource scope(&fake);
        const QList<PrinterPaper> got = jptest::settledExtras({});
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0].points, QSizeF(288.25, 432.0));
    }

    void theLongestSideTheAppHoldsIsHonored()
    {
        FakePaperSource fake;
        fake.list = {{QStringLiteral("Long"), QSizeF(2000, 3600)}, {QStringLiteral("Short"), QSizeF(2000, 3000)}};
        ScopedPrinterPaperSource scope(&fake);
        QCOMPARE(jptest::settledExtras({}).size(), 2);
        const QList<PrinterPaper> got = jptest::settledExtras({}, 3168);
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0].name, QStringLiteral("Short"));
    }

    void twoSizesOfTheSamePaperShowOnce()
    {
        FakePaperSource fake;
        fake.list = {{QStringLiteral("A"), QSizeF(300, 500)}, {QStringLiteral("B"), QSizeF(500.5, 300)}, {QStringLiteral("C"), QSizeF(300, 520)}};
        ScopedPrinterPaperSource scope(&fake);
        const QList<PrinterPaper> got = jptest::settledExtras({});
        QCOMPARE(got.size(), 2);
        QCOMPARE(got[0].name, QStringLiteral("A"));
        QCOMPARE(got[1].name, QStringLiteral("C"));
    }

    void absurdSizesAreRefused()
    {
        FakePaperSource fake;
        const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
        fake.list = {{QStringLiteral("a"), QSizeF(0, 0)},          {QStringLiteral("b"), QSizeF(-300, 500)},   {QStringLiteral("c"), QSizeF(nan, 500)},     {QStringLiteral("d"), QSizeF(300, inf)},
                     {QStringLiteral("e"), QSizeF(10, 10)},        {QStringLiteral("f"), QSizeF(300, 1e7)},    {QStringLiteral("g"), QSizeF(71, 400)},      {QStringLiteral("h"), QSizeF(300, 4033)},
                     {QStringLiteral("ok low"), QSizeF(72, 72)},   {QStringLiteral("ok high"), QSizeF(300, 4032)}};
        ScopedPrinterPaperSource scope(&fake);
        const QList<PrinterPaper> got = jptest::settledExtras({});
        QStringList names;
        for (const PrinterPaper &p : got) names << p.name;
        QCOMPARE(names, (QStringList{QStringLiteral("ok low"), QStringLiteral("ok high")}));
    }

    void hundredsOfSizesAreCappedAndTheFirstOnesKept()
    {
        FakePaperSource fake;
        fake.list = hundreds(600);
        ScopedPrinterPaperSource scope(&fake);
        const QList<PrinterPaper> got = jptest::settledExtras({});
        QCOMPARE(got.size(), kMaxPrinterPapers);
        QCOMPARE(got.first().name, QStringLiteral("Roll 0"));
        QCOMPARE(got.last().name, QStringLiteral("Roll %1").arg(kMaxPrinterPapers - 1));
    }

    void hostileNamesAreShownAsPlainShortText()
    {
        FakePaperSource fake;
        const QString rtl(QChar(0x202E)), zero(QChar(0x200B));
        fake.list = {{QStringLiteral("<b>Bold</b> & <img src=\"x\">\n\tsecond line"), QSizeF(300, 500)},
                     {rtl + QStringLiteral("evil") + zero + QStringLiteral("name"), QSizeF(310, 500)},
                     {QString(5000, QLatin1Char('x')), QSizeF(320, 500)},
                     {QString(), QSizeF(330, 500)},
                     {QStringLiteral("   \t\n "), QSizeF(340, 500)}};
        ScopedPrinterPaperSource scope(&fake);
        const QList<PrinterPaper> got = jptest::settledExtras({});
        QCOMPARE(got.size(), 5);
        // markup stays text (it is the person's printer's name), but lines, tabs, and invisible controls are gone
        QCOMPARE(got[0].name, QStringLiteral("<b>Bold</b> & <img src=\"x\"> second line"));
        QCOMPARE(got[1].name, QStringLiteral("evilname"));
        QCOMPARE(got[2].name.size(), kMaxPaperNameChars);
        QVERIFY(got[2].name.endsWith(QChar(0x2026)));
        QVERIFY(got[3].name.isEmpty());
        QVERIFY(got[4].name.isEmpty());
        // a name that is empty is shown by its size alone
        QVERIFY(!printerPaperLabel(got[3]).contains(QLatin1Char('(')));
        QVERIFY(printerPaperLabel(got[0]).startsWith(got[0].name));
    }

    void theLabelHasTheNameAndTheSizeInThePersonsUnits()
    {
        const Unit before = Settings::get().unit();
        const auto restore = qScopeGuard([before] { Settings::get().setUnit(before); });
        const PrinterPaper p{QStringLiteral("Photo"), QSizeF(288, 432)};
        Settings::get().setUnit(Unit::Inch);
        QVERIFY2(printerPaperLabel(p).startsWith(QStringLiteral("Photo (4")), qPrintable(printerPaperLabel(p)));
        QVERIFY(printerPaperLabel(p).contains(QStringLiteral("6")));
        Settings::get().setUnit(Unit::Centimeter);
        const QString cm = printerPaperLabel(p);
        QVERIFY2(cm.contains(QStringLiteral("10.16")) || cm.contains(QStringLiteral("10,16")), qPrintable(cm));
        QVERIFY2(cm.contains(QStringLiteral("15.24")) || cm.contains(QStringLiteral("15,24")), qPrintable(cm));
        QVERIFY(cm.contains(QStringLiteral("cm")));
    }

    void aMenuWithoutPrinterSizesIsAsItWas()
    {
        FakePaperSource fake;
        ScopedPrinterPaperSource scope(&fake);
        QMenu menu;
        menu.addAction(QStringLiteral("Letter"));
        menu.addSeparator();
        QAction *more = menu.addAction(QStringLiteral("More"));
        const QStringList before = texts(menu);
        followPrinterPapers(&menu, more, [] { return standardSizes(); }, [](const PrinterPaper &) {});
        SHOW_MENU(&menu);
        QCOMPARE(texts(menu), before);
        askPrinterPapers();
        SETTLE_PRINTERS();
        QCOMPARE(addPrinterPaperActions(&menu, more, standardSizes(), [](const PrinterPaper &) {}), 0);
        QCOMPARE(texts(menu), before);
    }

    void aMenuListsThePrintersSizesAfterASeparatorAndFollowsTheSelectedPrinter()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        QMenu menu;
        menu.addAction(QStringLiteral("Letter"));
        menu.addSeparator();
        QAction *more = menu.addAction(QStringLiteral("More"));
        QList<QSizeF> chosen;
        followPrinterPapers(&menu, more, [] { return standardSizes(); }, [&chosen](const PrinterPaper &p) { chosen << p.points; });
        SHOW_MENU(&menu);
        QStringList shown = texts(menu);
        QCOMPARE(shown.size(), 7);   // Letter, separator, three sizes, separator, More
        QCOMPARE(shown[0], QStringLiteral("Letter"));
        QCOMPARE(shown[1], QStringLiteral("-"));
        QVERIFY(shown[2].startsWith(QStringLiteral("Label 2 x 4 in (")));
        QVERIFY(shown[3].startsWith(QStringLiteral("Photo 4 x 6 in (")));
        QVERIFY(shown[4].startsWith(QStringLiteral("Wide 20 x 22 in (")));
        QCOMPARE(shown[5], QStringLiteral("-"));
        QCOMPARE(shown[6], QStringLiteral("More"));
        // opening it again does not pile them up
        SHOW_MENU(&menu);
        QCOMPARE(texts(menu), shown);
        // choosing one gives its exact size, upright
        menu.actions()[3]->trigger();
        QCOMPARE(chosen, (QList<QSizeF>{QSizeF(288, 432)}));
        // a different printer, a different list
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};
        SHOW_MENU(&menu);
        shown = texts(menu);
        QCOMPARE(shown.size(), 5);
        QVERIFY(shown[2].startsWith(QStringLiteral("Postcard (")));
        // the printer is taken away: the menu is as it was, with no separator left over
        fake.list.clear();
        SHOW_MENU(&menu);
        QCOMPARE(texts(menu), (QStringList{QStringLiteral("Letter"), QStringLiteral("-"), QStringLiteral("More")}));
    }

    void aMenuAndAListAreMadeAndUsableWhileThePrinterHasNotAnswered()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        fake.hold();
        ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });   // (before the scope waits for the question that is asked)
        QMenu menu;
        menu.addAction(QStringLiteral("Letter"));
        menu.addSeparator();
        QAction *more = menu.addAction(QStringLiteral("More"));
        const QStringList before = texts(menu);
        QComboBox box;
        box.addItems({QStringLiteral("Letter"), QStringLiteral("A4")});
        followPrinterPapers(&menu, more, [] { return standardSizes(); }, [](const PrinterPaper &) {});
        followPrinterPaperItems(&box, [] { return standardSizes(); });
        Q_EMIT menu.aboutToShow();   // (comes back at once: nothing waits for the printer)
        QCOMPARE(addPrinterPaperActions(&menu, more, standardSizes(), [](const PrinterPaper &) {}), 0);
        QCOMPARE(texts(menu), before);   // (nothing is known yet: the menu is as it is with no printer, and works)
        QCOMPARE(box.count(), 2);
        QCOMPARE(selectedPrinter(), QString());
        QTRY_VERIFY(fake.waiting() > 0);   // (the question is being asked, on a thread of its own)
        QVERIFY(!printerPapersSettled());
        menu.actions().first()->trigger();   // (and the menu is in use meanwhile)
        // the answer comes: the menu and the list are made again, with nobody opening them
        fake.release();
        SETTLE_PRINTERS();
        QCOMPARE(menu.actions().size(), 7);
        QCOMPARE(box.count(), 6);
        QCOMPARE(selectedPrinter(), fake.printer);
    }

    void theLastAnswerStaysShownWhileTheNextOneIsOnItsWay()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });
        QMenu menu;
        menu.addAction(QStringLiteral("Letter"));
        menu.addSeparator();
        QAction *more = menu.addAction(QStringLiteral("More"));
        followPrinterPapers(&menu, more, [] { return standardSizes(); }, [](const PrinterPaper &) {});
        SHOW_MENU(&menu);
        const QStringList known = texts(menu);
        QCOMPARE(known.size(), 7);
        fake.hold();
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};
        Q_EMIT menu.aboutToShow();
        QCOMPARE(texts(menu), known);   // (what was last said, until the next answer)
        QTRY_VERIFY(fake.waiting() > 0);
        fake.release();
        SETTLE_PRINTERS();
        QCOMPARE(menu.actions().size(), 5);
        QVERIFY(menu.actions()[2]->text().startsWith(QStringLiteral("Postcard (")));
    }

    void choosingAnotherPrinterNeverWaitsForIt()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        fake.byPrinter.insert(QStringLiteral("Another printer"), {{QStringLiteral("Postcard"), QSizeF(288, 420)}});
        ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });
        QMenu menu;
        menu.addAction(QStringLiteral("Letter"));
        QAction *more = menu.addAction(QStringLiteral("More"));
        followPrinterPapers(&menu, more, [] { return standardSizes(); }, [](const PrinterPaper &) {});
        SHOW_MENU(&menu);
        QCOMPARE(menu.actions().size(), 7);
        fake.hold();
        setSelectedPrinter(QStringLiteral("Another printer"));   // (comes back at once)
        QCOMPARE(selectedPrinter(), QStringLiteral("Another printer"));
        QCOMPARE(menu.actions().size(), 2);   // (what is known of that printer: nothing yet; the other printer's sizes are not shown)
        fake.release();
        SETTLE_PRINTERS();
        QCOMPARE(menu.actions().size(), 5);
        QVERIFY(menu.actions()[2]->text().startsWith(QStringLiteral("Postcard (")));
    }

    void aPrintPageTellsTheMenusItsChoiceAtOnceAndWhenItChanges()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        fake.byPrinter.insert(QStringLiteral("Another printer"), {{QStringLiteral("Postcard"), QSizeF(288, 420)}});
        ScopedPrinterPaperSource scope(&fake);
        QComboBox box;   // (the page's printer box as it is made, with the printer remembered from last time on it)
        fillPrinterBox(&box, {QStringLiteral("Test printer"), QStringLiteral("Another printer")}, QStringLiteral("Another printer"));
        followPrinterChoice(&box);
        QCOMPARE(selectedPrinter(), QStringLiteral("Another printer"));   // (told at once, not when the person first touches the box)
        askPrinterPapers();
        SETTLE_PRINTERS();
        QCOMPARE(jptest::settledExtras({}).size(), 1);
        box.setCurrentIndex(0);
        QCOMPARE(selectedPrinter(), QStringLiteral("Test printer"));
        SETTLE_PRINTERS();
        QCOMPARE(jptest::settledExtras({}).size(), 5);
        box.setCurrentIndex(box.count() - 1);   // (a PDF file is no printer: the default one)
        SETTLE_PRINTERS();
        QCOMPARE(selectedPrinter(), fake.printer);
    }

    void aPrinterThatWasChosenAndIsGoneFallsBackToTheDefaultOne()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        setSelectedPrinter(QStringLiteral("Printer that is gone"));
        SETTLE_PRINTERS();
        QCOMPARE(selectedPrinter(), fake.printer);
        QCOMPARE(jptest::settledExtras({}).size(), 5);   // (the default printer's sizes, not none)
    }

    void thePrintPagesChoiceOfPrinterIsTheOneAsked()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        fake.byPrinter.insert(QStringLiteral("Another printer"), {});
        askPrinterPapers();
        SETTLE_PRINTERS();
        QCOMPARE(selectedPrinter(), fake.printer);
        setSelectedPrinter(QStringLiteral("Another printer"));
        QCOMPARE(selectedPrinter(), QStringLiteral("Another printer"));
        QVERIFY(jptest::settledExtras({}).isEmpty());   // (that printer reports nothing)
        setSelectedPrinter(fake.printer);
        QCOMPARE(jptest::settledExtras({}).size(), 5);   // (with no standard list: those the fake has that are sane)
    }

    void aSizeListGetsASeparatorAndTheSizesOrNothing()
    {
        FakePaperSource fake;
        ScopedPrinterPaperSource scope(&fake);
        QComboBox box;
        box.addItems({QStringLiteral("Letter"), QStringLiteral("A4")});
        followPrinterPaperItems(&box, [] { return standardSizes(); });
        SETTLE_PRINTERS();
        QCOMPARE(box.count(), 2);
        fake.list = mixedSizes();
        askPrinterPapers();   // (the list is made again when the answer comes)
        SETTLE_PRINTERS();
        QCOMPARE(box.count(), 6);   // two, a separator, three
        QSizeF size;
        QVERIFY(!printerPaperOfItem(&box, 0, &size));
        QVERIFY(!printerPaperOfItem(&box, 2, &size));   // (the separator)
        QVERIFY(printerPaperOfItem(&box, 3, &size));
        QCOMPARE(size, QSizeF(144, 288));
        QVERIFY(printerPaperOfItem(&box, 5, &size));
        QCOMPARE(size, QSizeF(1440, 1584));
        QVERIFY(!printerPaperOfItem(&box, 6, &size));
        QVERIFY(!printerPaperOfItem(&box, -1, &size));
    }

    void aTestsSourceLeavesNothingBehind()
    {
        const QString before = selectedPrinter();
        {
            FakePaperSource fake;
            ScopedPrinterPaperSource scope(&fake);
            setSelectedPrinter(QStringLiteral("Somewhere"));
            QCOMPARE(selectedPrinter(), QStringLiteral("Somewhere"));
        }
        QCOMPARE(selectedPrinter(), before);
    }

    void aListOrMenuClosedWhileTheAnswerIsOnItsWayIsNeverTold()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        fake.hold();
        ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });
        int told = 0;
        auto *dialog = new QWidget;
        auto *box = new QComboBox(dialog);
        box->addItems({QStringLiteral("Letter"), QStringLiteral("A4")});
        auto *menu = new QMenu(dialog);
        QAction *more = menu->addAction(QStringLiteral("More"));
        followPrinterPaperItems(box, [] { return standardSizes(); });
        followPrinterPapers(menu, more, [] { return standardSizes(); }, [](const PrinterPaper &) {});
        onPrinterPapersChanged(dialog, [&told] { ++told; });
        QTRY_VERIFY(fake.waiting() > 0);
        delete dialog;   // (the dialog is closed while the printer is still being asked)
        QVERIFY(!printerPapersSettled());
        fake.release();
        SETTLE_PRINTERS();
        QCOMPARE(told, 0);
        // a list made afterwards still follows
        QComboBox again;
        again.addItems({QStringLiteral("Letter")});
        followPrinterPaperItems(&again, [] { return standardSizes(); });
        SETTLE_PRINTERS();
        QCOMPARE(again.count(), 5);
    }

    void anAnswerForAnOlderQuestionNeverReplacesTheNewestOne()
    {
        FakePaperSource fake;
        fake.list = {{QStringLiteral("Old"), QSizeF(300, 500)}};
        fake.byPrinter.insert(QStringLiteral("B"), {{QStringLiteral("Newest"), QSizeF(288, 420)}});
        fake.byPrinter.insert(QStringLiteral("A"), {{QStringLiteral("Older"), QSizeF(300, 500)}});
        ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });
        QComboBox box;
        box.addItems({QStringLiteral("Letter")});
        followPrinterPaperItems(&box, [] { return standardSizes(); });
        SETTLE_PRINTERS();
        // (a bounded count: each round asks twice at once and changes the printer while the first is on its way)
        for (int round = 0; round < 60; ++round) {
            fake.hold();
            setSelectedPrinter(QStringLiteral("A"));
            askPrinterPapers();
            askPrinterPapers();
            QTRY_VERIFY(fake.waiting() > 0);
            setSelectedPrinter(QStringLiteral("B"));
            fake.release();
            SETTLE_PRINTERS();
            QCOMPARE(selectedPrinter(), QStringLiteral("B"));
            QCOMPARE(box.count(), 3);
            QVERIFY(box.itemText(2).startsWith(QStringLiteral("Newest (")));
            setSelectedPrinter(QString(), false);
            setSelectedPrinter(QStringLiteral("A"));
            SETTLE_PRINTERS();
            QVERIFY(box.itemText(2).startsWith(QStringLiteral("Older (")));
            setSelectedPrinter(QString(), false);
        }
    }

    // The program ends while a printer's answer is still being waited for: the process must end (the parent runs the child below as a program of its own).
    void theProgramEndsWhileThePrinterIsStillBeingAsked()
    {
        // (the child's results go to a file of its own, not to the pipe: in the sharded runs of the hosted machines the pipe held only the line of the class's time; the run's own settings that
        // steer a part (the time line, the done file) are left out of what the child inherits, as it is a run of one function)
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString results = dir.filePath(QStringLiteral("child-results.txt"));
        QProcess child;
        child.setProcessChannelMode(QProcess::MergedChannels);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("JP_PRINTER_QUIT_CHILD"), QStringLiteral("1"));
        env.remove(QStringLiteral("JP_CLASS_TIMES"));
        env.remove(QStringLiteral("JP_DONE_FILE"));
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--class"), QStringLiteral("ShellPrinterPaperTests"), QStringLiteral("quitChildAsksAndEndsHeld"), QStringLiteral("-o"),
                                                              results + QStringLiteral(",txt")});
        QVERIFY(child.waitForStarted(30000));
        QTRY_VERIFY_WITH_TIMEOUT(child.state() == QProcess::NotRunning, 60000);
        QFile file(results);
        const QString written = file.open(QIODevice::ReadOnly) ? QString::fromLocal8Bit(file.readAll()) : QString();
        const QString out = written + QString::fromLocal8Bit(child.readAll());
        QVERIFY2(child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0, qPrintable(out));
        QVERIFY2(written.contains(QStringLiteral("quitChildAsksAndEndsHeld")) && written.contains(QStringLiteral("PASS")), qPrintable(out));   // (it ran)
        QVERIFY2(!out.contains(QStringLiteral("QThread")), qPrintable(out));   // (no "destroyed while the thread is still running")
    }

    void quitChildAsksAndEndsHeld()   // (only the child run above does anything)
    {
        if (!qEnvironmentVariableIsSet("JP_PRINTER_QUIT_CHILD")) return;
        auto *fake = new FakePaperSource;   // (never given back: the program ends with the question still held)
        fake->hold();
        new ScopedPrinterPaperSource(fake);
        askPrinterPapers();
        QTRY_VERIFY(fake->waiting() > 0);
    }

    // The computer's own printers, through the same path the program uses (no fake source). Only asks: nothing is printed and nothing is changed. Skips on a computer with no printer.
    void theComputersOwnPrintersAnswerOnTheirThreadAndNeverChangeAnything()
    {
        ScopedPrinterPaperSource scope(nullptr);   // (the system's source, with nothing kept of earlier answers; what this test chose is forgotten when it ends)
        const QStringList names = QPrinterInfo::availablePrinterNames();
        if (names.isEmpty()) QSKIP("this computer has no printer to ask");
        int sizes = 0;
        for (const QString &name : names) {
            for (int i = 0; i < 50; ++i) {
                setSelectedPrinter(name);
                SETTLE_PRINTERS();
                QCOMPARE(selectedPrinter(), name);
                if (i == 0) sizes += int(extraPrinterPapers({}, kMostPaperSide).size());
            }
        }
        qInfo("asked %d printers 50 times each: %d sizes in all", int(names.size()), sizes);
    }

    // The lookup thread (askPrinterPapers) and the main thread (the Print page's list of printers, its default one, the Sides box) were inside the system's printer calls at the same
    // time when a dialog opened. The probe counts who is inside the gate; with the gate gone from PrinterQuery (no lock) the highest count here is 2.
    void noTwoThreadsAreInsidePrinterQueriesAtOnce()
    {
        // (the probe runs on the lookup thread: its state is shared, so that a run that fails and returns leaves it nothing on the stack to use)
        struct State {
            std::atomic<int> inside{0}, most{0}, helperIn{0};
            std::atomic<bool> mainTrying{false};
        };
        const auto st = std::make_shared<State>();
        QThread *const mainThread = QThread::currentThread();
        const ScopedPrinterPaperSource system(nullptr);   // (the system's own source, with nothing kept of its answers at the end; it waits for a lookup on its way)
        const ScopedPrinterQueryProbe probe([st, mainThread] {
            const int now = ++st->inside;
            int seen = st->most.load();
            while (now > seen && !st->most.compare_exchange_weak(seen, now)) {}
            if (QThread::currentThread() != mainThread && !st->helperIn.exchange(1)) {
                // the first question of the lookup thread stays inside until the main thread has tried to come in, and then for a while (a wait on a flag, then a bounded count)
                for (int i = 0; i < 5000 && !st->mainTrying.load(); ++i) QThread::msleep(1);
                for (int i = 0; i < 100 && st->inside.load() < 2; ++i) QThread::msleep(1);
            }
            --st->inside;
        });
        // (on a failing run, the lookup is let go and settles before the probe and the source go)
        const auto settle = qScopeGuard([&] {
            st->mainTrying = true;
            for (int i = 0; i < 5000 && !printerPapersSettled(); ++i) QTest::qWait(1);
        });
        askPrinterPapers();
        QTRY_VERIFY(st->helperIn.load() == 1);
        st->mainTrying = true;
        printerNames();
        systemDefaultPrinterName();
        supportedDuplexModes(QString());
        QTRY_VERIFY(printerPapersSettled());
        QCOMPARE(st->most.load(), 1);
        QCOMPARE(st->inside.load(), 0);
    }

    // The system's component library stays set up when the thread of a lookup has ended: taken down with that thread, it goes from under a file dialog on the main thread (issue 473). A
    // thread that has set up nothing itself is told whether the program has it set up.
    void theComponentLibraryStaysWhenAPrinterLookupHasEnded()
    {
#ifdef Q_OS_WIN
        using Ask = long(__stdcall *)(int *, int *);
        const auto ask = reinterpret_cast<Ask>(QLibrary::resolve(QStringLiteral("ole32"), "CoGetApartmentType"));
        QVERIFY(ask);
        const ScopedPrinterPaperSource system(nullptr);   // (the system's own source; it waits for a lookup on its way)
        askPrinterPapers();
        QTRY_VERIFY(printerPapersSettled());
        QVERIFY(waitForPrinterLookup(10000));   // (its thread has ended)
        long result = -1;
        int kind = -1, how = -1;
        const std::unique_ptr<QThread> other(QThread::create([&] { result = ask(&kind, &how); }));
        other->start();
        QVERIFY(other->wait(10000));
        QVERIFY2(result == 0, qPrintable(QString::number(ulong(result), 16)));
        QCOMPARE(kind, 1);   // (APTTYPE_MTA: the one that threads share)
#else
        QSKIP("only Windows has it");
#endif
    }

    // The wait before a print dialog or job is for the lookup's thread to end, and has a limit of its own.
    void waitForPrinterLookupEndsWithTheThreadOrAtItsLimit()
    {
        FakePaperSource fake;
        const ScopedPrinterPaperSource scope(&fake);
        QVERIFY(waitForPrinterLookup(0));   // (nothing is on its way)
        fake.hold();
        const auto letGo = qScopeGuard([&] {
            fake.release();
            for (int i = 0; i < 5000 && !printerPapersSettled(); ++i) QTest::qWait(1);
        });
        askPrinterPapers();
        QTRY_VERIFY(fake.waiting() > 0);
        QVERIFY(!waitForPrinterLookup(30));   // (held: it returns by itself at the limit)
        fake.release();
        QVERIFY(waitForPrinterLookup(10000));   // (let go: it returns when the thread has ended)
        QTRY_VERIFY(printerPapersSettled());
    }

    void samePaperIsToleranceNotEquality()
    {
        QVERIFY(samePaper(QSizeF(612, 792), QSizeF(792, 612)));
        QVERIFY(samePaper(QSizeF(612, 792), QSizeF(613, 791)));
        QVERIFY(!samePaper(QSizeF(612, 792), QSizeF(612, 795)));
    }
};

} // namespace

JP_TEST_CLASS(ShellPrinterPaperTests)
#include "tst_shell_printerpapers.moc"
