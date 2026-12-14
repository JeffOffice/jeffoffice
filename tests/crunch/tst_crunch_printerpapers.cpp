// JeffCrunch: the paper sizes of the selected printer in the Size menu and in Page Setup, and a sheet set to one keeping its size through the files the program saves.
// The printer is a fake one (tests/printerpapersfake.h): the computer's own printers never take part.
#include "tst_crunch_print.h"

#include "../printerpapersfake.h"
#include "../testrunner.h"
#include "../withdialog.h"
#include "app/printerpapers.h"
#include "sheet/pagesetup.h"

#include <QApplication>
#include <QAbstractItemView>
#include <QDir>
#include <QMenu>
#include <QScopeGuard>
#include <QUndoStack>

#include "io/zipindex.h"

using namespace crunchtest;
using namespace jp::office::sheet;

namespace {

// Every menu the program has made (the ribbon makes its menus with their buttons: a window is told apart by the actions it holds).
QList<QMenu *> allMenus()
{
    QList<QMenu *> out;
    for (QWidget *w : QApplication::allWidgets())
        if (auto *m = qobject_cast<QMenu *>(w)) out << m;
    return out;
}

QMenu *sizeMenu(CrunchWindow &w)
{
    QAction *letter = w.act(QStringLiteral("size.1"));
    w.ribbon()->buildAllTabs();   // (the other tabs of the ribbon are made when first shown)
    for (QMenu *m : allMenus())
        if (m->actions().contains(letter)) return m;
    return nullptr;
}

// With JO_SHOT_DIR set, a picture of the list the box drops down (the way it shows to a person), and the box closed again.
void shotOfList(QComboBox *box, const QString &name)
{
    if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) return;
    box->showPopup();
    QCoreApplication::processEvents();
    shotOf(box->view()->window(), name);
    box->hidePopup();
}

QAction *printerAction(QMenu *m, const QString &start)
{
    for (QAction *a : m->actions())
        if (a->objectName() == QLatin1String("printerPaper") && a->text().startsWith(start)) return a;
    return nullptr;
}

// The printer's action that starts with `start`; an action that does nothing and is not checked when there is none, so that a test that finds none fails on what it expected and does not crash.
QAction *needAction(QMenu *m, const QString &start)
{
    static QAction missing;
    QAction *a = printerAction(m, start);
    return a ? a : &missing;
}

QSizeF paperOf(CrunchWindow &w)
{
    double pw = 0, ph = 0;
    pageSizePoints(w.session()->pages().sheet(0), &pw, &ph);
    return QSizeF(pw, ph);
}

// One part of a saved workbook, as text (empty when it is not there).
QByteArray partOf(const QString &path, const QString &name)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    const QByteArray zip = f.readAll();
    QVector<jp::ZipEntry> dir;
    QByteArray out;
    if (jp::readZipDirectory(zip, &dir))
        for (const jp::ZipEntry &entry : std::as_const(dir))
            if (entry.name == name && !jp::inflateZipEntry(zip, entry, &out)) return QByteArray();
    return out;
}

// The pageSetup tag of the first sheet of a saved workbook.
QString pageSetupTagOf(const QString &path)
{
    const QString xml = QString::fromUtf8(partOf(path, QStringLiteral("xl/worksheets/sheet1.xml")));
    const qsizetype at = xml.indexOf(QStringLiteral("<pageSetup"));
    return at < 0 ? QString() : xml.mid(at, xml.indexOf(QLatin1Char('>'), at) - at + 1);
}

} // namespace

class CrunchPrinterPaperTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void withNoPrinterTheSizeMenuIsExactlyTheCommonSizes()
    {
        jptest::FakePaperSource fake;
        fake.printer.clear();
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        QMenu *m = sizeMenu(e.win.w);
        QVERIFY(m);
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 14 + 1 + 1);   // the fourteen common sizes, a separator, More Paper Sizes
        QVERIFY(!printerAction(m, QString()));
        QCOMPARE(m->actions().last(), e.win.w.act(QStringLiteral("size.more")));
        jptest::FakePaperSource none;
        jp::ScopedPrinterPaperSource scope2(&none);
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 16);
    }

    void thePrintersOwnSizesComeBelowTheCommonOnesAfterASeparatorAndFollowThePrinter()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        QMenu *m = sizeMenu(e.win.w);
        QVERIFY(m);
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 16 + 3 + 1);
        QVERIFY(m->actions()[14]->isSeparator());
        QVERIFY(m->actions()[15]->text().startsWith(QStringLiteral("Label 2 x 4 in (")));
        QVERIFY(m->actions()[16]->text().startsWith(QStringLiteral("Photo 4 x 6 in (")));
        QVERIFY(m->actions()[17]->text().startsWith(QStringLiteral("Wide 20 x 22 in (")));
        QVERIFY(m->actions()[18]->isSeparator());
        QCOMPARE(m->actions().last(), e.win.w.act(QStringLiteral("size.more")));
        QVERIFY(!printerAction(m, QStringLiteral("Printer letter")));
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 16 + 1 + 1);
        fake.list.clear();
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 16);
        QVERIFY(m->actions()[14]->isSeparator());
    }

    void aPrintersSizeIsDrawnInTheMenu()
    {
        jptest::FakePaperSource fake;
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        QMenu *m = sizeMenu(e.win.w);
        QVERIFY(m);
        SHOW_MENU(m);
        m->adjustSize();
        const QImage plain = m->grab().toImage();
        fake.list = jptest::mixedSizes();
        SHOW_MENU(m);
        m->adjustSize();
        const QImage with = m->grab().toImage();
        shotOf(m, QStringLiteral("crunch-size-menu"));
        QVERIFY2(with.height() > plain.height() + 2 * 20, qPrintable(QStringLiteral("%1 and %2").arg(plain.height()).arg(with.height())));
    }

    void choosingOneSetsTheSheetToThatSizeExactlyAsOneStepThatUndoes()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        CrunchWindow &w = e.win.w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        QCOMPARE(paperOf(w), QSizeF(612, 792));
        const int steps = w.undoStack()->count();
        needAction(m, QStringLiteral("Photo 4 x 6 in ("))->trigger();
        QCOMPARE(paperOf(w), QSizeF(288, 432));
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QVERIFY(!w.act(QStringLiteral("size.1"))->isChecked());
        SHOW_MENU(m);
        QVERIFY(needAction(m, QStringLiteral("Photo 4 x 6 in ("))->isChecked());
        QVERIFY(!needAction(m, QStringLiteral("Label"))->isChecked());
        w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(paperOf(w), QSizeF(612, 792));
        QVERIFY(w.act(QStringLiteral("size.1"))->isChecked());
    }

    void pageSetupListsThemBelowTheKnownSizesAndChoosingOneIsASizeOfItsOwn()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        PageSetupRequest request;
        request.setup = PageSetup();
        PageSetupDialog d(request);
        SETTLE_PRINTERS();
        auto *paper = d.findChild<QComboBox *>(QStringLiteral("psPaper"));
        QVERIFY(paper);
        QCOMPARE(paper->currentText(), QStringLiteral("Letter"));
        int label = -1;
        for (int i = 0; i < paper->count(); ++i)
            if (paper->itemText(i).startsWith(QStringLiteral("Label 2 x 4 in ("))) label = i;
        QVERIFY(label > 0);
        QCOMPARE(paper->itemText(label - 1), QString());   // (the separator after the common sizes)
        QVERIFY(paper->itemText(label + 1).startsWith(QStringLiteral("Photo 4 x 6 in (")));
        QVERIFY(paper->itemText(label + 2).startsWith(QStringLiteral("Wide 20 x 22 in (")));
        QCOMPARE(paper->itemText(label + 3), QString());   // (and one before the other sizes the format knows)
        QCOMPARE(paper->itemText(label + 4), QStringLiteral("Letter Small"));
        d.show();
        shotOf(&d, QStringLiteral("crunch-page-setup-printer-sizes"));
        shotOfList(paper, QStringLiteral("crunch-paper-list"));
        paper->setCurrentIndex(label);
        const PageSetup got = d.setup();
        QVERIFY(!isKnownPaperSize(got.paperSize));
        QCOMPARE(got.paperWidth, 144.0);
        QCOMPARE(got.paperHeight, 288.0);
        // choosing a known size after it puts the number back and takes the size away
        paper->setCurrentIndex(paper->findData(9));
        const PageSetup back = d.setup();
        QCOMPARE(back.paperSize, 9);
        QCOMPARE(back.paperWidth, 0.0);
    }

    void aSheetWithAPrintersSizeOpensOnThatSizeInPageSetupAndUnchangedWhenAccepted()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        PageSetupRequest request;
        request.setup.paperSize = 0;
        request.setup.paperWidth = 144;
        request.setup.paperHeight = 288;
        jp::askPrinterPapers();   // (the program has asked the printer long before a person opens the dialog: the dialog finds its sizes in the last answer)
        SETTLE_PRINTERS();
        PageSetupDialog d(request);
        SETTLE_PRINTERS();
        QVERIFY(d.findChild<QComboBox *>(QStringLiteral("psPaper"))->currentText().startsWith(QStringLiteral("Label 2 x 4 in (")));
        const PageSetup got = d.setup();
        QCOMPARE(got.paperSize, 0);
        QCOMPARE(got.paperWidth, 144.0);
        // with no printer the size is still the file's
        jptest::FakePaperSource none;
        none.printer.clear();
        jp::ScopedPrinterPaperSource scope2(&none);
        PageSetupDialog d2(request);
        SETTLE_PRINTERS();
        QVERIFY(d2.findChild<QComboBox *>(QStringLiteral("psPaper"))->currentText().startsWith(QStringLiteral("Size set by the file")));
        QCOMPARE(d2.setup().paperWidth, 144.0);
    }

    void aSheetGoingFromAPrintersSizeToAStandardOneLeavesNoOldSizeInTheSavedFile()
    {
        jptest::FakePaperSource fake;
        fake.list = {{QStringLiteral("Odd photo"), QSizeF(288.25, 431.75)}};
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        CrunchWindow &w = e.win.w;
        auto saveNow = [&]() {
            QSignalSpy saved(&w, &CrunchWindow::saved);
            QVERIFY(w.save());
            QVERIFY2(savedOk(saved), "the save failed");
        };
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        needAction(m, QStringLiteral("Odd photo ("))->trigger();
        saveNow();
        QString tag = pageSetupTagOf(e.copyOfFile());
        QVERIFY2(tag.contains(QStringLiteral("paperWidth=")) && tag.contains(QStringLiteral("paperHeight=")), qPrintable(tag));
        // the same workbook, opened again (the sizes now come from the file), then a standard size chosen and saved over it
        EditWindow again;
        QFile savedFile(e.path);
        QVERIFY(savedFile.open(QIODevice::ReadOnly));
        QVERIFY(again.open(savedFile.readAll()));
        QCOMPARE(paperOf(again.win.w), QSizeF(288.25, 431.75));
        again.win.w.act(QStringLiteral("size.9"))->trigger();
        QSignalSpy saved(&again.win.w, &CrunchWindow::saved);
        QVERIFY(again.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        tag = pageSetupTagOf(again.copyOfFile());
        QVERIFY2(tag.contains(QStringLiteral("paperSize=\"9\"")), qPrintable(tag));
        QVERIFY2(!tag.contains(QStringLiteral("paperWidth")) && !tag.contains(QStringLiteral("paperHeight")), qPrintable(tag));
        if (!qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QFile::copy(again.path, QDir(qEnvironmentVariable("JO_SHOT_DIR")).filePath(QStringLiteral("crunch-printer-size-then-a4.xlsx")));   // (for looking at it in the other suite)
        // and our own reader finds A4, not the old size
        EditWindow third;
        QFile savedAgain(again.path);
        QVERIFY(savedAgain.open(QIODevice::ReadOnly));
        QVERIFY(third.open(savedAgain.readAll()));
        QVERIFY2(qAbs(paperOf(third.win.w).width() - 595.2756) < 0.01, qPrintable(QString::number(paperOf(third.win.w).width())));
        QCOMPARE(third.win.w.session()->pages().sheet(0).paperWidth, 0.0);
    }

    void aPaperThatHasANumberKeepsItInAnXlsCopyAndOnlyASizeWithNoNumberIsToldAndRoundedToAStandardPaper()
    {
        jptest::FakePaperSource none;
        none.printer.clear();
        jp::ScopedPrinterPaperSource scope(&none);
        auto sheet = [](const char *setup) { return worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"), QString::fromLatin1(setup)); };
        // a number the program has no name for, with a size beside it; a size of A5 and no number; the same turned on its side; a size of A3 with no number and wider than high
        const QByteArray book = buildXlsx({sheet("<pageSetup paperSize=\"119\" paperHeight=\"500pt\" paperWidth=\"300pt\"/>"), sheet("<pageSetup paperSize=\"0\" paperHeight=\"210mm\" paperWidth=\"148mm\"/>"),
                                           sheet("<pageSetup paperSize=\"0\" paperHeight=\"148mm\" paperWidth=\"210mm\"/>"), sheet("<pageSetup paperSize=\"256\" paperHeight=\"297mm\" paperWidth=\"215.9mm\"/>")},
                                          QByteArray(), QString(), QString(), QByteArray(), QStringList({"A", "B", "C", "D"}));
        EditWindow e;
        QVERIFY(e.open(book));
        CrunchWindow &w = e.win.w;
        const QString copy = e.folder.dir.filePath(QStringLiteral("numbers.xls"));
        QSignalSpy exported(&w, &CrunchWindow::copyExported);
        QVERIFY(w.saveAs(copy, true));
        QVERIFY(exported.count() > 0 || exported.wait(20000));
        QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
        QVERIFY2(!e.win.told.join(QLatin1Char('|')).contains(QStringLiteral("paper size")), qPrintable(e.win.told.join(QLatin1Char('|'))));   // (every one has a number or a standard size: nothing to tell)
        Window again;
        QVERIFY(again.open(copy));
        const auto &pages = again.w.session()->pages();
        QCOMPARE(pages.sheet(0).paperSize, 119);
        QCOMPARE(pages.sheet(1).paperSize, 11);   // A5
        QCOMPARE(pages.sheet(2).paperSize, 11);   // (the number is the same turned either way)
        QCOMPARE(pages.sheet(3).paperSize, 256);
    }

    void theSizeMenuAndPageSetupAreMadeAndUsableWhileThePrinterHasNotAnswered()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        fake.hold();
        jp::ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });   // (before the scope waits for the question that is asked)
        EditWindow e;
        QVERIFY(e.open(printBook()));
        QMenu *m = sizeMenu(e.win.w);
        QVERIFY(m);
        Q_EMIT m->aboutToShow();   // (comes back at once: nothing waits for the printer)
        QVERIFY(!printerAction(m, QString()));
        e.win.w.act(QStringLiteral("size.9"))->trigger();   // (and the menu is in use meanwhile)
        QVERIFY(qAbs(paperOf(e.win.w).width() - 595.2756) < 0.01);
        PageSetupRequest request;
        PageSetupDialog d(request);
        auto *paper = d.findChild<QComboBox *>(QStringLiteral("psPaper"));
        QVERIFY(paper);
        const int plain = paper->count();
        paper->setCurrentIndex(2);
        QCOMPARE(d.setup().paperSize, paper->itemData(2).toInt());   // (the dialog is in use meanwhile)
        QTRY_VERIFY(fake.waiting() > 0);   // (the question is being asked, on a thread of its own)
        fake.release();
        SETTLE_PRINTERS();
        QCOMPARE(paper->count(), plain + 4);   // (a separator and the three sizes: made when the answer came)
        QCOMPARE(paper->currentIndex(), 2);
    }

    void choosingOneThatUndoesAlsoRedoes()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        CrunchWindow &w = e.win.w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        needAction(m, QStringLiteral("Photo 4 x 6 in ("))->trigger();
        QCOMPARE(paperOf(w), QSizeF(288, 432));
        w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(paperOf(w), QSizeF(612, 792));
        w.act(QStringLiteral("edit.redo"))->trigger();
        QCOMPARE(paperOf(w), QSizeF(288, 432));   // (the printer's size, with the paper number gone, comes back as it was)
        QCOMPARE(w.session()->pages().sheet(0).paperSize, 0);
        SHOW_MENU(m);
        QVERIFY(needAction(m, QStringLiteral("Photo 4 x 6 in ("))->isChecked());
    }

    void theChoiceOfPrinterOnThePrintPageChangesTheSizeList()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        fake.byPrinter.insert(QStringLiteral("Another printer"), {{QStringLiteral("Postcard"), QSizeF(288, 420)}});
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        CrunchWindow &w = e.win.w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        QVERIFY(printerAction(m, QStringLiteral("Label")));
        w.showFileScreen(QStringLiteral("print"));
        auto *box = w.findChild<QComboBox *>(QStringLiteral("printPrinter"));
        QVERIFY(box);
        // (the printers the page has are the computer's own; two of ours go in front, and the page is told as it is with its own box)
        box->insertItem(0, QStringLiteral("Another printer"), QStringLiteral("Another printer"));
        box->insertItem(0, QStringLiteral("Test printer"), QStringLiteral("Test printer"));
        box->setCurrentIndex(1);
        SETTLE_PRINTERS();
        QVERIFY(printerAction(m, QStringLiteral("Postcard (")));
        QVERIFY(!printerAction(m, QStringLiteral("Label")));
        box->setCurrentIndex(0);
        SETTLE_PRINTERS();
        QVERIFY(printerAction(m, QStringLiteral("Label")));
        QVERIFY(!printerAction(m, QStringLiteral("Postcard (")));
    }

    void aSheetSetToAPrintersSizeKeepsItInTheKindsThatCanHoldIt()
    {
        jptest::FakePaperSource fake;
        fake.list = {{QStringLiteral("Odd photo"), QSizeF(288.25, 431.75)}};
        jp::ScopedPrinterPaperSource scope(&fake);
        EditWindow e;
        QVERIFY(e.open(printBook()));
        CrunchWindow &w = e.win.w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        needAction(m, QStringLiteral("Odd photo ("))->trigger();
        const QSizeF want(288.25, 431.75);
        QCOMPARE(paperOf(w), want);
        // the machine that opens it has no printer
        jptest::FakePaperSource nothing;
        nothing.printer.clear();
        jp::ScopedPrinterPaperSource none(&nothing);
        auto reopened = [&](const QString &path) {
            auto again = std::make_unique<Window>();
            if (!again->open(path)) again.reset();
            return again;
        };
        // the workbook's own kind, saved in its own file
        {
            QSignalSpy saved(&w, &CrunchWindow::saved);
            QVERIFY(w.save());
            QVERIFY2(savedOk(saved), "the save failed");
            const auto again = reopened(e.copyOfFile());
            QVERIFY(again);
            QCOMPARE(paperOf(again->w), want);
            QCOMPARE(again->w.session()->pages().sheet(0).paperSize, 0);
        }
        // an OpenDocument copy
        {
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.ods"));
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            const auto again = reopened(copy);
            QVERIFY(again);
            // (the file holds centimeters to four decimals, and nothing is rounded when it is read: within 0.002 point)
            const QSizeF got = paperOf(again->w);
            QVERIFY2(std::abs(got.width() - want.width()) < 0.002 && std::abs(got.height() - want.height()) < 0.002, qPrintable(QStringLiteral("%1 x %2").arg(got.width()).arg(got.height())));
            // a size that is not a quarter point is written as it always was, and read as it is written
            PageSetup odd = w.session()->pages().sheet(0);
            odd.paperWidth = 300.0045;
            odd.paperHeight = 500.0031;
            QVERIFY(w.session()->setPageSetup(0, odd, QStringLiteral("odd")).ok);
            const QString copy2 = e.folder.dir.filePath(QStringLiteral("copy2.ods"));
            QSignalSpy exported2(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy2, true));
            QVERIFY(exported2.count() > 0 || exported2.wait(20000));
            const auto other = reopened(copy2);
            QVERIFY(other);
            QVERIFY2(std::abs(paperOf(other->w).width() - 300.0045) < 0.02 && std::abs(paperOf(other->w).height() - 500.0031) < 0.02, qPrintable(QString::number(paperOf(other->w).width(), 'f', 4)));
            QVERIFY2(paperOf(other->w).width() != 300.0 && paperOf(other->w).height() != 500.0, "a size near a quarter point was pulled to it on read");
        }
        // the older kind keeps only the paper's number: the person is told, and the copy opens on the usual paper
        {
            e.win.told.clear();
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.xls"));
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            QVERIFY2(e.win.told.join(QLatin1Char('|')).contains(QStringLiteral("custom paper sizes (a .xls file keeps only a paper's standard number, so those sheets open on Letter paper)")), qPrintable(e.win.told.join(QLatin1Char('|'))));
            const auto again = reopened(copy);
            QVERIFY(again);
            QCOMPARE(paperOf(again->w), QSizeF(612, 792));
        }
    }
};

JP_TEST_CLASS(CrunchPrinterPaperTests)
#include "tst_crunch_printerpapers.moc"
