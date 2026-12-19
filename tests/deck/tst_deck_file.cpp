#include "../cardchecks.h"
// JeffDeck's tests of the file screen, saving from the window, and reusing slides.
#include "../cmdsearchcheck.h"
#include "../withdialog.h"
#include "../optionschecks.h"
#include "../printpaperchecks.h"
#include "../templatequestion.h"
#include "../aboutchecks.h"
#include "../recoverygate.h"
#include "../settingguard.h"
#include "core/threadcheck.h"
#include "core/version.h"
#include "deckhelpers.h"
#include "../office/cfbdamage.h"
#include "../heldtext.h"
#include "app/trust.h"
#include "../readonlybarchecks.h"
#include "app/theme.h"
#include "app/notespane.h"
#include "app/outlineview.h"
#include "app/slidespane.h"
#include "app/widgets.h"
#include "app/filetasks.h"
#include "app/packandgo.h"
#include "app/filedialogs.h"
#include "app/printpage.h"
#include "app/printsides.h"
#include "app/slidesorter.h"
#include "render/pdfpage.h"
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QCheckBox>
#include <QRadioButton>
#include <QSpinBox>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QThread>
#include <atomic>
#include <QPrintDialog>
#include <QListWidget>
#include <QStandardPaths>

class DeckFileTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    // The cards of each page of the File screen show all their text, clear of the chevron, in a wide window and a narrower one.
    void everyCardOfTheFileScreenIsWholeAtEveryWidth()
    {
        DeckWindow w;
        w.show();
        jptest::checkFileScreenCards(&w, {QStringLiteral("new"), QStringLiteral("open"), QStringLiteral("info"), QStringLiteral("print"), QStringLiteral("export")}, 2);
    }

    // The button on the File screen with this text, if it is showing.
    static QAbstractButton *screenButton(QWidget *screen, const QString &text)
    {
        for (QAbstractButton *b : screen->findChildren<QAbstractButton *>())
            if (b->isVisibleTo(screen) && b->text() == text) return b;
        return nullptr;
    }

    // The File button opens the File screen over the window, with the
    // commands in its sidebar; Escape and the back button return to the slides.
    void windowFileScreenOpens()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen);
        QVERIFY(!screen->isVisible());
        static_cast<QAbstractButton *>(w.ribbon()->fileButton())->click();
        QVERIFY(screen->isVisible());
        QCOMPARE(screen->geometry(), w.rect());
        auto *side = screen->findChild<QFrame *>(QStringLiteral("jpSide"));
        QVERIFY(side);
        const QList<QAbstractButton *> buttons = side->findChildren<QAbstractButton *>(QString(), Qt::FindDirectChildrenOnly);
        QStringList entries;
        for (QAbstractButton *b : buttons) entries << b->text();
        const QStringList want = {QStringLiteral("Back to presentation"), QStringLiteral("New"), QStringLiteral("Open"), QStringLiteral("Info"), QStringLiteral("Save"), QStringLiteral("Save As"),
                                  QStringLiteral("Save a Copy"), QStringLiteral("Save as Template"), QStringLiteral("Print"), QStringLiteral("Export"), QStringLiteral("Close"), QStringLiteral("Options"), QStringLiteral("About")};
        QCOMPARE(entries, want);
        QTest::keyClick(&w, Qt::Key_Escape);
        QVERIFY(!screen->isVisible());
        w.showFileScreen(QStringLiteral("about"));
        QVERIFY(screen->isVisible());
        QCOMPARE(screen->currentPage(), QStringLiteral("about"));
        buttons.constFirst()->click();   // back
        QVERIFY(!screen->isVisible());
    }

    // About is the page all four apps share: Check for Updates (a fake here), the automatic check, and the statistics choice.
    void aboutIsTheSharedPageWithJeffDecksFacts()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.showFileScreen(QStringLiteral("about"));
        jptest::checkAboutPage(w.findChild<FileScreen *>(), {QStringLiteral("presentations"), QStringLiteral("FFmpeg"), QStringLiteral("libmspub")});
    }

    // Alt and F, the KeyTips' File letter, open it too.
    void windowFileScreenOpensWithAltF()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen && !screen->isVisible());
        QTest::keyPress(&w, Qt::Key_Alt);
        QTest::keyClick(&w, Qt::Key_F, Qt::AltModifier);
        QTest::keyRelease(&w, Qt::Key_Alt);
        QVERIFY(screen->isVisible());
        QTest::keyClick(&w, Qt::Key_Escape);
        QVERIFY(!screen->isVisible());
    }

    // New: the blank presentation takes the place of one nobody has touched,
    // and opens in a window of its own beside one with work in it.
    void windowFileScreenNew()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        const int windows = int(AppWindow::windows().size());
        QSignalSpy replaced(ed, &Editor::documentReplaced);
        w.showFileScreen(QStringLiteral("new"));
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen);
        QAbstractButton *tile = screenButton(screen, QStringLiteral("Blank Presentation"));
        QVERIFY(tile);
        tile->click();
        QCOMPARE(replaced.count(), 1);
        QCOMPARE(int(AppWindow::windows().size()), windows);
        QVERIFY(!screen->isVisible());
        w.newSlide();
        QVERIFY(ed->isModified());
        w.showFileScreen(QStringLiteral("new"));
        QVERIFY(screenButton(screen, QStringLiteral("Blank Presentation")));
        screenButton(screen, QStringLiteral("Blank Presentation"))->click();
        QCOMPARE(replaced.count(), 1);
        QCOMPARE(int(AppWindow::windows().size()), windows + 1);
        QCOMPARE(int(ed->doc()->pages.size()), 2);   // this one is as it was
        QVERIFY(!screen->isVisible());
        for (AppWindow *other : AppWindow::windows())
            if (other != &w) other->close();
        QTRY_COMPARE(int(AppWindow::windows().size()), windows);
        ed->markSaved();
    }

    // Open lists the recent presentations, the pinned ones first and not
    // again below; choosing one opens it, and Browse is there for the rest.
    void windowFileScreenOpenListsRecentFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString recent = dir.filePath(QStringLiteral("quarterly.pptx")), pinned = dir.filePath(QStringLiteral("pinned.pptx"));
        for (const QString &path : {recent, pinned}) QVERIFY(deck::savePresentationFile(*deck::newPresentation(), path));
        // Start from an empty list: files other test classes opened in this run stay in it (Windows keeps them listed).
        for (const QString &old : Settings::get().recentFiles()) Settings::get().removeRecentFile(old);
        Settings::get().addRecentFile(recent);
        Settings::get().addRecentFile(pinned);
        Settings::get().setPinned(pinned, true);
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.showFileScreen(QStringLiteral("open"));
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen && screen->isVisible());
        QCOMPARE(screen->currentPage(), QStringLiteral("open"));
        QVERIFY(screenButton(screen, QStringLiteral("Browse")));
        QList<QListWidget *> lists;
        for (QListWidget *l : screen->findChildren<QListWidget *>())
            if (l->isVisibleTo(screen)) lists << l;
        std::sort(lists.begin(), lists.end(), [](QListWidget *a, QListWidget *b) { return a->mapTo(a->window(), QPoint()).y() < b->mapTo(b->window(), QPoint()).y(); });
        QCOMPARE(lists.size(), 2);
        QCOMPARE(lists[0]->count(), 1);
        QCOMPARE(lists[0]->item(0)->data(Qt::UserRole).toString(), pinned);
        QVERIFY(lists[0]->item(0)->text().startsWith(QLatin1String("pinned.pptx")));
        QCOMPARE(lists[1]->count(), 1);
        QCOMPARE(lists[1]->item(0)->data(Qt::UserRole).toString(), recent);
        QVERIFY(lists[1]->item(0)->text().startsWith(QLatin1String("quarterly.pptx")));
        // This window holds nothing, so the presentation opens in it.
        Q_EMIT lists[1]->itemActivated(lists[1]->item(0));
        QCOMPARE(w.editor()->filePath(), recent);
        QVERIFY(!screen->isVisible());
        QCOMPARE(Settings::get().recentFiles().value(0), recent);
        Settings::get().setPinned(pinned, false);
        Settings::get().removeRecentFile(recent);
        Settings::get().removeRecentFile(pinned);
    }

    // A hand-edited settings file may hold any recent count: adding a file keeps the 0 to 50 the Options box allows.
    void aRecentCountOutsideTheOptionsRangeIsClamped()
    {
        Settings &st = Settings::get();
        const QVariant was = st.value(QStringLiteral("recentCount"), 25);
        st.setValue(QStringLiteral("recentCount"), -1);
        st.addRecentFile(QStringLiteral("/tmp/clamp-a.pptx"));
        QCOMPARE(st.recentFiles().size(), 0);
        st.setValue(QStringLiteral("recentCount"), 1000);
        for (int i = 0; i < 60; ++i) st.addRecentFile(QStringLiteral("/tmp/clamp-%1.pptx").arg(i));
        QCOMPARE(st.recentFiles().size(), 50);
        st.setValue(QStringLiteral("recentCount"), was);
    }

    // Save and Save As are commands in the sidebar: they save, and the screen
    // goes away once the file is written.
    void windowFileScreenSaves()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        const QString path = dir.filePath(QStringLiteral("saved.pptx"));
        int asked = 0;
        auto *screen = w.findChild<FileScreen *>();
        w.showFileScreen(QStringLiteral("open"));
        // No name chosen: nothing is written and the screen stays.
        w.setSavePathChooser([&](const QString &, const QString &) {
            ++asked;
            return QString();
        });
        screenButton(screen, QStringLiteral("Save As"))->click();
        QCOMPARE(asked, 1);
        QVERIFY(screen->isVisible());
        QVERIFY(!QFileInfo::exists(path));
        w.setSavePathChooser([&](const QString &, const QString &) {
            ++asked;
            return path;
        });
        screenButton(screen, QStringLiteral("Save"))->click();   // never saved: asks where
        QCOMPARE(asked, 2);
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(!screen->isVisible());
        QCOMPARE(w.editor()->filePath(), path);
        // Close leaves the screen and closes the window.
        w.showFileScreen(QStringLiteral("open"));
        screenButton(screen, QStringLiteral("Close"))->click();
        QVERIFY(!w.isVisible());
        QVERIFY(!screen->isVisible());
    }

    // Print: the options beside a preview of the pages that will print, with
    // arrows to page through them; the count follows the options.
    void windowFilePrintPagePreviewsTheOutput()
    {
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(7));
        w.showFileScreen(QStringLiteral("print"));
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen && screen->isVisible());
        QCOMPARE(screen->currentPage(), QStringLiteral("print"));
        auto *what = screen->findChild<QComboBox *>(QStringLiteral("printWhat"));
        auto *pages = screen->findChild<QLabel *>(QStringLiteral("printPage"));
        auto *preview = screen->findChild<QLabel *>(QStringLiteral("printPreview"));
        QVERIFY(what && pages && preview);
        QVERIFY(screenButton(screen, QStringLiteral("Print")));
        QCOMPARE(pages->text(), QStringLiteral("Page 1 of 7"));
        QTRY_VERIFY(!preview->pixmap().isNull());
        what->setCurrentIndex(what->findData(int(deck::PrintLayout::Handout6)));
        QCOMPARE(pages->text(), QStringLiteral("Page 1 of 2"));
        auto *next = screen->findChild<QAbstractButton *>(QStringLiteral("printNext"));
        auto *previous = screen->findChild<QAbstractButton *>(QStringLiteral("printPrevious"));
        QVERIFY(next && previous);
        QVERIFY(!previous->isEnabled());
        next->click();
        QCOMPARE(pages->text(), QStringLiteral("Page 2 of 2"));
        QVERIFY(!next->isEnabled());
        previous->click();
        QCOMPARE(pages->text(), QStringLiteral("Page 1 of 2"));
        // The slides asked for are the pages.
        what->setCurrentIndex(what->findData(int(deck::PrintLayout::Slides)));
        screen->findChild<QRadioButton *>(QStringLiteral("printRangeSlides"))->setChecked(true);
        screen->findChild<QLineEdit *>(QStringLiteral("printRangeText"))->setText(QStringLiteral("2-4"));
        QCOMPARE(pages->text(), QStringLiteral("Page 1 of 3"));
        w.editor()->markSaved();
    }

    // The Print page: the Print button with Copies on top, then PRINTER, PAGES, LAYOUT, and PAPER under small headings, two fields to a row, Collated and Last page first on one line
    // (docs/design/STYLE.md); every control is still there under its name.
    void windowFilePrintPageIsInFourGroups()
    {
        DeckWindow w;
        w.editor()->setDocument(showDeck(7));
        w.show();
        w.resize(1300, 1100);
        w.showFileScreen(QStringLiteral("print"));
        auto at = [&](const char *name) {
            QWidget *c = w.findChild<QWidget *>(QString::fromLatin1(name));
            if (!c) qWarning("no control named %s", name);
            return c;
        };
        for (const char *name : {"printButton", "printCopies", "printPrinter", "printPrinterSettings", "printWhat", "printOrder", "printRangeAll", "printRangeCurrent", "printRangeSelection", "printRangeSlides",
                                 "printRangeText", "printDuplex", "printCollate", "printReverse", "printHidden", "printFrame", "printScaleToFit", "printPaper", "printColor", "printHeaderFooter", "printPreview"})
            QVERIFY2(at(name), name);
        QTRY_VERIFY(at("printHeaderFooter")->isVisible());
        auto pos = [&](const char *name) { return at(name)->mapTo(&w, QPoint(0, 0)); };
        QList<QPair<int, QString>> found;
        for (QLabel *l : w.findChildren<QLabel *>())
            if (l->property("sectionHeading").toBool() && l->isVisible() && l->mapTo(&w, QPoint(0, 0)).x() > 200) found << qMakePair(l->mapTo(&w, QPoint(0, 0)).y(), l->text());
        std::sort(found.begin(), found.end());
        QStringList headings;
        for (const auto &f : found) headings << f.second;
        QCOMPARE(headings, (QStringList{QStringLiteral("PRINTER"), QStringLiteral("PAGES"), QStringLiteral("LAYOUT"), QStringLiteral("PAPER")}));
        QVERIFY(qAbs(pos("printButton").y() - pos("printCopies").y()) < 30);
        QVERIFY(pos("printButton").y() < pos("printPrinter").y());
        auto sameRow = [&](const char *a, const char *b) { QVERIFY2(qAbs(pos(a).y() - pos(b).y()) < 6 && pos(a).x() < pos(b).x(), a); };
        sameRow("printWhat", "printOrder");
        sameRow("printCollate", "printReverse");
        sameRow("printScaleToFit", "printFrame");
        sameRow("printPaper", "printColor");
        QVERIFY(at("printHeaderFooter")->property("link").toBool());
        QVERIFY(pos("printColor").y() < pos("printHeaderFooter").y());
        QVERIFY(pos("printPrinter").y() < pos("printWhat").y() && pos("printHidden").y() < pos("printScaleToFit").y() && pos("printFrame").y() < pos("printPaper").y());
    }

    // The Paper group of the Print page: its note is on the heading's line in one line, not a narrow wrapped column beside the heading.
    void windowFilePrintPaperNoteIsOnOneLine()
    {
        DeckWindow w;
        w.editor()->setDocument(showDeck(3));
        w.show();
        w.resize(1300, 1100);
        w.showFileScreen(QStringLiteral("print"));
        printpaper::checkTheNoteIsOnTheHeadingsLine(&w, QStringLiteral("(as each slide says unless changed)"));
    }

    // Options > General: the settings use the page, not only its top third (the dialog JeffWrite, JeffCrunch, and JeffPub show too).
    void theGeneralPageOfOptionsFillsTheDialog()
    {
        DeckWindow w;
        withDialog([&] { w.act(QStringLiteral("file.options"))->trigger(); }, QStringLiteral("optionsDialog"), [](QDialog *d) { optionschecks::checkTheGeneralPageFillsTheDialog(d); }, false);
    }

    // The words on each page of a PDF.
    static QStringList pagesOfPdf(const QString &path)
    {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return {};
        const jp::PdfDocument doc(f.readAll());
        QStringList out;
        for (int i = 0; doc.isValid() && i < doc.pageCount(); ++i) out << doc.text(i);
        return out;
    }

    // The slide numbers the pages of a PDF are of, in order ("Slide 2 title" is 2).
    static QVector<int> slidesOfPdf(const QString &path)
    {
        QVector<int> out;
        static const QRegularExpression number(QStringLiteral("Slide (\\d+) title"));
        for (const QString &text : pagesOfPdf(path)) out << (number.match(text).hasMatch() ? number.match(text).captured(1).toInt() : -1);
        return out;
    }

    // The printer, the copies, and whether they come out a set at a time are on the page, as the other apps have them; the copies reach a printer that can't make them in the order
    // the choice says, and a PDF file is made once whatever the copies.
    void printPageHasThePrinterCopiesAndCollate()
    {
        {
            QPrinter probe;
            probe.setOutputFormat(QPrinter::PdfFormat);
            if (probe.supportsMultipleCopies()) QSKIP("this printer engine makes copies itself, so the pages are not sent again");
        }
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(3));
        int made = 0;
        w.setPrinterPreparer([&](QPrinter &p) {   // (a printer that writes to a file stands in for the real one)
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(dir.filePath(QStringLiteral("copies%1.pdf").arg(++made)));
        });
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("file.pdf")); });
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        auto *screen = w.findChild<FileScreen *>();
        auto *printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        auto *copies = screen->findChild<QSpinBox *>(QStringLiteral("printCopies"));
        auto *collate = screen->findChild<QCheckBox *>(QStringLiteral("printCollate"));
        auto *print = screen->findChild<QPushButton *>(QStringLiteral("printButton"));
        QVERIFY(printer && copies && collate && print);
        QVERIFY(printer->findText(QStringLiteral("Save as PDF")) >= 0);
        QCOMPARE(printer->itemText(printer->count() - 1), QStringLiteral("Save as PDF"));
        QCOMPARE(copies->value(), 1);
        QCOMPARE(collate->text(), QStringLiteral("Collated"));
        QVERIFY(collate->isChecked() && !collate->isEnabled());   // (one copy has nothing to collate)
        copies->setValue(2);
        QVERIFY(collate->isEnabled());
        printer->insertItem(0, QStringLiteral("a printer"), QStringLiteral("a printer"));
        printer->setCurrentIndex(0);
        print->click();
        QCOMPARE(slidesOfPdf(dir.filePath(QStringLiteral("copies1.pdf"))), (QVector<int>{1, 2, 3, 1, 2, 3}));
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        screen = w.findChild<FileScreen *>();
        printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->insertItem(0, QStringLiteral("a printer"), QStringLiteral("a printer"));
        printer->setCurrentIndex(0);
        screen->findChild<QSpinBox *>(QStringLiteral("printCopies"))->setValue(2);
        screen->findChild<QCheckBox *>(QStringLiteral("printCollate"))->setChecked(false);
        screen->findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QCOMPARE(slidesOfPdf(dir.filePath(QStringLiteral("copies2.pdf"))), (QVector<int>{1, 1, 2, 2, 3, 3}));
        // a PDF file is made once
        w.setPrinterPreparer(nullptr);
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        screen = w.findChild<FileScreen *>();
        printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->setCurrentIndex(printer->count() - 1);
        screen->findChild<QSpinBox *>(QStringLiteral("printCopies"))->setValue(3);
        screen->findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QCOMPARE(slidesOfPdf(dir.filePath(QStringLiteral("file.pdf"))), (QVector<int>{1, 2, 3}));
        w.editor()->markSaved();
    }

    // Last page first: the preview starts on the last page, and the pages come out in reverse (in a file, and to a printer that is sent them); both sides by hand turns it off.
    void printPageLastPageFirstReversesThePages()
    {
        setDuplexSupportStandIn([](const QString &) { return QList<QPrinter::DuplexMode>{QPrinter::DuplexNone, QPrinter::DuplexLongSide, QPrinter::DuplexShortSide}; });
        const auto standIn = qScopeGuard([] { setDuplexSupportStandIn(nullptr); });
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(3));
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("back.pdf")); });
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        auto *screen = w.findChild<FileScreen *>();
        auto *reverse = screen->findChild<QCheckBox *>(QStringLiteral("printReverse"));
        auto *page = screen->findChild<QLabel *>(QStringLiteral("printPage"));
        auto *printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        QVERIFY(reverse && page && printer);
        QCOMPARE(reverse->text(), QStringLiteral("Last page first"));
        QVERIFY(!reverse->isChecked());
        QCOMPARE(page->text(), QStringLiteral("Page 1 of 3"));
        reverse->setChecked(true);
        QCOMPARE(page->text(), QStringLiteral("Page 3 of 3"));
        auto *next = screen->findChild<QAbstractButton *>(QStringLiteral("printNext"));
        next->click();
        QCOMPARE(page->text(), QStringLiteral("Page 2 of 3"));
        printer->setCurrentIndex(printer->count() - 1);
        screen->findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QCOMPARE(slidesOfPdf(dir.filePath(QStringLiteral("back.pdf"))), (QVector<int>{3, 2, 1}));
        // both sides by hand sets the order itself
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        screen = w.findChild<FileScreen *>();
        reverse = screen->findChild<QCheckBox *>(QStringLiteral("printReverse"));
        auto *sides = screen->findChild<QComboBox *>(QStringLiteral("printDuplex"));
        printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->insertItem(0, QStringLiteral("a printer"), QStringLiteral("a printer"));
        printer->setCurrentIndex(0);
        QVERIFY(reverse->isEnabled());
        sides->setCurrentIndex(3);
        QVERIFY(!reverse->isEnabled());
        sides->setCurrentIndex(0);
        w.editor()->markSaved();
    }

    // Selection: the slides selected in the slide sorter (the slide being edited anywhere else) are the ones that print.
    void printPageSelectionPrintsTheSelectedSlides()
    {
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(5));
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("some.pdf")); });
        w.setView(DeckWindow::View::Sorter);
        w.slideSorter()->select({1, 3}, 3);
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        auto *screen = w.findChild<FileScreen *>();
        auto *selection = screen->findChild<QRadioButton *>(QStringLiteral("printRangeSelection"));
        auto *page = screen->findChild<QLabel *>(QStringLiteral("printPage"));
        QVERIFY(selection && page);
        QCOMPARE(selection->text(), QStringLiteral("Selection"));
        QCOMPARE(page->text(), QStringLiteral("Page 1 of 5"));
        selection->setChecked(true);
        QCOMPARE(page->text(), QStringLiteral("Page 1 of 2"));
        auto *printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->setCurrentIndex(printer->count() - 1);
        screen->findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QCOMPARE(slidesOfPdf(dir.filePath(QStringLiteral("some.pdf"))), (QVector<int>{2, 4}));
        // outside the sorter it is the slide being edited
        w.setView(DeckWindow::View::Normal);
        w.editor()->setCurrentPage(2);
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        screen = w.findChild<FileScreen *>();
        screen->findChild<QRadioButton *>(QStringLiteral("printRangeSelection"))->setChecked(true);
        QCOMPARE(screen->findChild<QLabel *>(QStringLiteral("printPage"))->text(), QStringLiteral("Page 1 of 1"));
        w.editor()->markSaved();
    }

    // Zoom: the preview shows the page at the size that fits, or larger (and scrolls).
    void printPageZoomMakesThePreviewLarger()
    {
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(2));
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
        auto *screen = w.findChild<FileScreen *>();
        auto *zoom = screen->findChild<QComboBox *>(QStringLiteral("printZoom"));
        auto *preview = screen->findChild<QLabel *>(QStringLiteral("printPreview"));
        QVERIFY(zoom && preview);
        QCOMPARE(zoom->itemText(0), QStringLiteral("Fit"));
        QCOMPARE(zoom->itemText(2), QStringLiteral("200%"));
        QTRY_VERIFY(!preview->pixmap().isNull());
        const double fit = preview->pixmap().deviceIndependentSize().width();
        zoom->setCurrentIndex(zoom->findData(200));
        QTRY_VERIFY(preview->pixmap().deviceIndependentSize().width() > fit * 1.9);
        QVERIFY(preview->pixmap().deviceIndependentSize().width() < fit * 2.1);
        zoom->setCurrentIndex(0);
        QTRY_VERIFY(qAbs(preview->pixmap().deviceIndependentSize().width() - fit) < 2);
        w.editor()->markSaved();
    }

    // Printer Properties opens the system's print window on the printer that prints the job: what is chosen there (paper, copies, collate) comes back to the page, and the
    // job is printed on that same printer, with the paper chosen.
    void printPagePropertiesConfigureThePrinterThatPrints()
    {
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(2));
        const QPrinter *configured = nullptr, *printed = nullptr;
        QPageSize::PageSizeId paperSeen = QPageSize::Letter;
        setPrintDialogStandIn([&](QPrintDialog &dialog) {
            configured = dialog.printer();
            dialog.printer()->setCopyCount(4);
            dialog.printer()->setCollateCopies(false);
            dialog.printer()->setPageSize(QPageSize(QPageSize::A4));
            return int(QDialog::Accepted);
        });
        const auto done = qScopeGuard([] { setPrintDialogStandIn(nullptr); });
        w.setPrinterPreparer([&](QPrinter &p) {
            printed = &p;
            paperSeen = p.pageLayout().pageSize().id();
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(dir.filePath(QStringLiteral("p.pdf")));
        });
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        auto *screen = w.findChild<FileScreen *>();
        auto *printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->insertItem(0, QStringLiteral("a printer"), QStringLiteral("a printer"));
        printer->setCurrentIndex(0);
        auto *button = screen->findChild<QPushButton *>(QStringLiteral("printPrinterSettings"));
        auto *paper = screen->findChild<QComboBox *>(QStringLiteral("printPaper"));
        QVERIFY(button && paper);
        QCOMPARE(button->text(), QStringLiteral("Printer Properties…"));
        QCOMPARE(paper->itemText(0), QStringLiteral("As the slides say"));
        button->click();
        QVERIFY(configured);
        QCOMPARE(screen->findChild<QSpinBox *>(QStringLiteral("printCopies"))->value(), 4);
        QVERIFY(!screen->findChild<QCheckBox *>(QStringLiteral("printCollate"))->isChecked());
        QCOMPARE(paper->currentData().toInt(), int(QPageSize::A4));
        screen->findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QVERIFY(printed);
        QCOMPARE(printed, configured);   // (the very printer the window configured)
        QCOMPARE(int(paperSeen), int(QPageSize::A4));
        // the printer is the same for the next job too
        w.editor()->markSaved();
    }

    // Paper: a PDF file made from the Print page is on the paper chosen (a notes page on Legal paper is 612 by 1008 points).
    void printPagePaperSetsTheSheet()
    {
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(1));
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("legal.pdf")); });
        w.showFileScreen(QStringLiteral("print"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        auto *screen = w.findChild<FileScreen *>();
        auto *printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->setCurrentIndex(printer->count() - 1);
        auto *what = screen->findChild<QComboBox *>(QStringLiteral("printWhat"));
        what->setCurrentIndex(what->findData(int(deck::PrintLayout::NotesPages)));
        auto *paper = screen->findChild<QComboBox *>(QStringLiteral("printPaper"));
        paper->setCurrentIndex(paper->findData(int(QPageSize::Legal)));
        screen->findChild<QPushButton *>(QStringLiteral("printButton"))->click();
        QFile f(dir.filePath(QStringLiteral("legal.pdf")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const jp::PdfDocument doc(f.readAll());
        QVERIFY(doc.isValid());
        QVERIFY2(qAbs(doc.pageSize(0).width() - 612) < 2 && qAbs(doc.pageSize(0).height() - 1008) < 2, qPrintable(QStringLiteral("%1x%2").arg(doc.pageSize(0).width()).arg(doc.pageSize(0).height())));
        what->setCurrentIndex(0);
        w.editor()->markSaved();
    }

    // The words of each page (the slide numbers it says, joined; a blank page is "-").
    static QString slidesPrinted(DeckWindow &w, const deck::OutputOptions &options, QPrinter::DuplexMode duplex, const QString &file)
    {
        w.setPrinterPreparer([&](QPrinter &p) {
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(file);
        });
        QFile::remove(file);
        if (!w.printOutput(options, duplex)) return QStringLiteral("(not printed)");
        QStringList out;
        for (const QString &text : pagesOfPdf(file)) {
            static const QRegularExpression number(QStringLiteral("Slide (\\d+) title"));
            const auto m = number.match(text);
            out << (m.hasMatch() ? m.captured(1) : QStringLiteral("-"));
        }
        return out.join(QLatin1Char(' '));
    }

    // Last page first with both sides of the paper: each front stays with its back (slides 1-4 come out as 3 4, then 1 2); an odd last slide has a blank back; collated copies
    // sent again each begin on a new sheet.
    void printReverseAndCopiesKeepFrontsWithBacksOnBothSides()
    {
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(4));
        const QString file = dir.filePath(QStringLiteral("d.pdf"));
        deck::OutputOptions o;
        o.printer = QStringLiteral("a printer");
        o.reverse = true;
        QCOMPARE(slidesPrinted(w, o, QPrinter::DuplexLongSide, file), QStringLiteral("3 4 1 2"));
        QCOMPARE(slidesPrinted(w, o, QPrinter::DuplexNone, file), QStringLiteral("4 3 2 1"));
        o.slides = {0, 1, 2};
        QCOMPARE(slidesPrinted(w, o, QPrinter::DuplexLongSide, file), QStringLiteral("3 - 1 2"));
        {
            QPrinter probe;
            probe.setOutputFormat(QPrinter::PdfFormat);
            if (probe.supportsMultipleCopies()) return;   // (the printer engine makes copies itself, so the pages are not sent again)
        }
        o.reverse = false;
        o.copies = 2;
        o.collate = true;
        QCOMPARE(slidesPrinted(w, o, QPrinter::DuplexLongSide, file), QStringLiteral("1 2 3 - 1 2 3 -"));
        QCOMPARE(slidesPrinted(w, o, QPrinter::DuplexNone, file), QStringLiteral("1 2 3 1 2 3"));
        w.editor()->markSaved();
    }

    // A printer that is not there any more, or cannot be used, is said in plain words, with nothing said to be sent; a PDF file that is there is not replaced by an empty one.
    void printThatCannotBeDoneIsSaidAndNothingIsSent()
    {
        QTemporaryDir dir;
        QStringList said;
        setPrintNoticeStandIn([&](const QString &, const QString &text) { said << text; });
        setPrinterNamesStandIn([] { return QStringList{QStringLiteral("Front Desk")}; });
        const auto done = qScopeGuard([] {
            setPrintNoticeStandIn(nullptr);
            setPrinterNamesStandIn(nullptr);
        });
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(2));
        w.statusBar()->clearMessage();
        deck::OutputOptions o;
        o.printer = QStringLiteral("No Such Printer");
        QVERIFY(!w.printOutput(o));
        QCOMPARE(said.size(), 1);
        QVERIFY2(said[0].contains(QStringLiteral("No Such Printer")), qPrintable(said[0]));
        QVERIFY(!w.statusBar()->currentMessage().contains(QStringLiteral("Sent")));
        said.clear();
        w.setPrinterPreparer([&](QPrinter &p) {
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(dir.filePath(QStringLiteral("no/such/folder/x.pdf")));
        });
        o.printer = QStringLiteral("Front Desk");
        QVERIFY(!w.printOutput(o));
        QCOMPARE(said.size(), 1);
        QVERIFY(!w.statusBar()->currentMessage().contains(QStringLiteral("Sent")));
        // Save as PDF over a file that is there
        const QString target = dir.filePath(QStringLiteral("keep.pdf"));
        QFile keep(target);
        QVERIFY(keep.open(QIODevice::WriteOnly));
        keep.write("OLD");
        keep.close();
        said.clear();
        w.setSavePathChooser([&](const QString &, const QString &) { return target; });
        o.printer.clear();
        o.toFile = true;
        QVERIFY(!w.printOutput(o));
        QVERIFY(keep.open(QIODevice::ReadOnly));
        QCOMPARE(keep.readAll(), QByteArray("OLD"));
        QCOMPARE(said.size(), 1);
        QVERIFY(!w.statusBar()->currentMessage().contains(QStringLiteral("Saved")));
        // more than a job may send
        said.clear();
        w.setPrinterPreparer([&](QPrinter &p) {
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(dir.filePath(QStringLiteral("many.pdf")));
        });
        w.editor()->setDocument(showDeck(2100));
        o.toFile = false;
        o.printer = QStringLiteral("Front Desk");
        o.copies = 999;
        {
            QPrinter probe;
            probe.setOutputFormat(QPrinter::PdfFormat);
            if (!probe.supportsMultipleCopies()) {
                QVERIFY(!w.printOutput(o));
                QCOMPARE(said.size(), 1);
                QVERIFY2(said[0].contains(QStringLiteral("more pages than one job can send")), qPrintable(said[0]));
            }
        }
        w.editor()->markSaved();
    }

    // The printers are asked for when the Print page is opened, every time, and not when the window is made.
    void printPageAsksForThePrintersWhenOpened()
    {
        int asked = 0;
        setPrinterNamesStandIn([&] {
            ++asked;
            return QStringList{QStringLiteral("Front Desk")};
        });
        const auto done = qScopeGuard([] { setPrinterNamesStandIn(nullptr); });
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(1));
        QCOMPARE(asked, 0);
        w.showFileScreen(QStringLiteral("print"));
        QCOMPARE(asked, 1);
        w.showFileScreen(QStringLiteral("print"));
        QCOMPARE(asked, 2);
        w.editor()->markSaved();
    }

    // Grayscale in a PDF file made from the Print page keeps the words as text (the way Export to PDF makes gray), and the colors come out gray.
    void printGrayToPdfKeepsTextAsText()
    {
        const jptest::SettingGuard remembered(QStringLiteral("output/grayscale"), false, false);   // (the page keeps what is chosen)
        const jptest::SettingGuard rememberedColor(QStringLiteral("output/color"), 0, 0);
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        auto deck = showDeck(1);
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(40, 300, 400, 120);
        box->fill = Fill::solid(ColorRef::rgb(QColor(200, 30, 30)));
        deck->pages[0]->items.push_back(box);
        w.editor()->setDocument(std::move(deck));
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("g.pdf")); });
        auto inkColored = [](const QImage &img) {
            int colored = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    colored += std::max({c.red(), c.green(), c.blue()}) - std::min({c.red(), c.green(), c.blue()}) > 60;
                }
            return colored;
        };
        for (bool gray : {false, true}) {
            w.showFileScreen(QStringLiteral("print"));
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            auto *screen = w.findChild<FileScreen *>();
            auto *printer = screen->findChild<QComboBox *>(QStringLiteral("printPrinter"));
            printer->setCurrentIndex(printer->count() - 1);
            screen->findChild<QComboBox *>(QStringLiteral("printColor"))->setCurrentIndex(gray ? 1 : 0);
            screen->findChild<QPushButton *>(QStringLiteral("printButton"))->click();
            QFile f(dir.filePath(QStringLiteral("g.pdf")));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const jp::PdfDocument doc(f.readAll());
            QVERIFY(doc.isValid());
            QVERIFY2(doc.text(0).contains(QStringLiteral("Slide 1 title")), qPrintable(doc.text(0)));   // (text stays text, in color or in gray)
            const int colored = inkColored(doc.render(0, QSize(960, 540)));
            if (gray) QCOMPARE(colored, 0);
            else QVERIFY(colored > 100);
        }
        w.editor()->markSaved();
    }

    // A stand-in for "prints to a file" is taken away when its scope ends, however the test does.
    void aPrintsToFileStandInIsPutBackWhenItsScopeEnds()
    {
        QPrinter p;
        p.setOutputFormat(QPrinter::PdfFormat);
        const bool before = printsToFile(p);
        {
            const PrintsToFileGuard guard([before](const QPrinter &) { return !before; });
            QCOMPARE(printsToFile(p), !before);
        }
        QCOMPARE(printsToFile(p), before);
    }

    // The Sides choice: one side, or both sides flipped on the long or the short edge; the printer the system's window starts with is set to it, a PDF file is made with none,
    // and the choice is on the page again when it is opened again.
    void printPageSidesChoiceSetsTheDuplexModeOfThePrinter()
    {
        setDuplexSupportStandIn([](const QString &) { return QList<QPrinter::DuplexMode>{QPrinter::DuplexNone, QPrinter::DuplexLongSide, QPrinter::DuplexShortSide}; });
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(3));
        QVector<QPrinter::DuplexMode> painted, requests;   // (what the job asked the printer for is listened to; a machine with no printers has a printer that keeps nothing)
        setDuplexRecorder([&](QPrinter::DuplexMode mode) { requests << mode; });
        bool toPdf = false;
        const PrintsToFileGuard toFileStandIn([&](const QPrinter &) { return toPdf; });   // (the window's printer is a file on a machine with no printers; here it is paper unless the test says)
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("out.pdf")); });
        int made = 0;
        w.setPrinterPreparer([&](QPrinter &p) {
            painted << requests.last();
            // (the job goes to a file; the window's own printer is the computer's default one, which a test never sends pages to)
            if (toPdf) return;   // (the job names the file itself)
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(dir.filePath(QStringLiteral("sides%1.pdf").arg(++made)));
        });
        auto open = [&] {
            w.showFileScreen(QStringLiteral("print"));
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // (the page that was there is gone, so what is found is the new one)
            auto *screen = w.findChild<FileScreen *>();
            // (a printer, for a machine that has none: a PDF file has no sides)
            if (auto *printer = screen ? screen->findChild<QComboBox *>(QStringLiteral("printPrinter")) : nullptr) {
                printer->insertItem(0, QStringLiteral("a printer"), QStringLiteral("a printer"));
                printer->setCurrentIndex(0);
            }
            return screen ? screen->findChild<QComboBox *>(QStringLiteral("printDuplex")) : nullptr;
        };
        QComboBox *sides = open();
        QVERIFY(sides);
        QCOMPARE(sides->count(), 4);
        QCOMPARE(sides->itemText(3), QStringLiteral("Print on both sides by hand"));
        QCOMPARE(sides->itemText(0), QStringLiteral("Print on one side"));
        QCOMPARE(sides->itemText(1), QStringLiteral("Print on both sides, flip on long edge"));
        QCOMPARE(sides->itemText(2), QStringLiteral("Print on both sides, flip on short edge"));
        QCOMPARE(sides->currentIndex(), 0);
        const QVector<QPrinter::DuplexMode> wanted = {QPrinter::DuplexNone, QPrinter::DuplexLongSide, QPrinter::DuplexShortSide};
        for (int i = 0; i < 3; ++i) {
            sides = open();
            QVERIFY(sides);
            sides->setCurrentIndex(i);
            QVERIFY(w.printOutput(deck::OutputOptions(), sidesDuplex(sides)));
            QCOMPARE(painted.last(), wanted[i]);
        }
        sides = open();
        QCOMPARE(sides->currentIndex(), 2);   // (as it was left)
        // a PDF file has no sides, whatever the choice
        toPdf = true;
        deck::OutputOptions toFile;
        toFile.toFile = true;
        QVERIFY(w.printOutput(toFile, sidesDuplex(sides)));
        QCOMPARE(painted.last(), QPrinter::DuplexNone);
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("out.pdf"))));
        // and the choice is off while a file is the target
        updateSidesBox(sides, QString(), true);
        QVERIFY(!sides->isEnabled());
        QCOMPARE(sidesDuplex(sides), QPrinter::DuplexNone);
        updateSidesBox(sides, QString(), false);
        QVERIFY(sides->isEnabled());
        // a printer that can't print on both sides turns the two automatic choices off, with a reason
        setDuplexSupportStandIn([](const QString &) { return QList<QPrinter::DuplexMode>{QPrinter::DuplexNone}; });
        updateSidesBox(sides, QString(), false);
        for (int i : {1, 2}) {
            QVERIFY(!sides->model()->flags(sides->model()->index(i, 0)).testFlag(Qt::ItemIsEnabled));
            QVERIFY(!sides->itemData(i, Qt::ToolTipRole).toString().isEmpty());
        }
        QCOMPARE(sides->currentIndex(), 0);
        setDuplexSupportStandIn(nullptr);
        setDuplexRecorder(nullptr);
        sides->setCurrentIndex(0);
        updateSidesBox(sides, QString(), false);
        w.editor()->markSaved();
    }

    // Both sides by hand: the odd pages, a message to turn the stack over, then the even pages (last first); a job of one page has no message, and declining it stops the job.
    void printPageSidesChoiceByHandPrintsTwoRuns()
    {
        setDuplexSupportStandIn([](const QString &) { return QList<QPrinter::DuplexMode>{QPrinter::DuplexNone, QPrinter::DuplexLongSide, QPrinter::DuplexShortSide}; });
        QTemporaryDir dir;
        DeckWindow w;
        w.resize(1300, 850);
        w.show();
        w.editor()->setDocument(showDeck(3));
        auto pagesIn = [](const QString &path) {
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) return -1;
            const QByteArray pdf = f.readAll();
            int pages = 0;
            for (qsizetype at = pdf.indexOf("/Type /Page"); at >= 0; at = pdf.indexOf("/Type /Page", at + 1))
                if (at + 11 >= pdf.size() || pdf[at + 11] != 's') ++pages;
            return pages;
        };
        const PrintsToFileGuard toFileStandIn([](const QPrinter &) { return false; });   // (the person chose a printer in the window; a machine with no printers has none to choose)
        QStringList order;
        QVector<int> turnedAfter;
        w.setPrinterPreparer([&](QPrinter &p) {
            order << QStringLiteral("print");
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(dir.filePath(QStringLiteral("h%1.pdf").arg(order.size())));
        });
        bool turn = true;
        setStackTurnerStandIn([&] {
            order << QStringLiteral("turn");
            turnedAfter << pagesIn(dir.filePath(QStringLiteral("h1.pdf")));
            return turn;
        });
        w.showFileScreen(QStringLiteral("print"));
        auto *printer = w.findChild<FileScreen *>()->findChild<QComboBox *>(QStringLiteral("printPrinter"));
        printer->insertItem(0, QStringLiteral("a printer"), QStringLiteral("a printer"));   // (a machine with none has a PDF file only, which has no sides)
        printer->setCurrentIndex(0);
        auto *sides = w.findChild<FileScreen *>()->findChild<QComboBox *>(QStringLiteral("printDuplex"));
        QVERIFY(sides);
        sides->setCurrentIndex(3);
        QVERIFY(sidesByHand(sides));
        QVERIFY(w.printOutput(deck::OutputOptions(), QPrinter::DuplexNone, true));
        QCOMPARE(order, (QStringList{QStringLiteral("print"), QStringLiteral("turn"), QStringLiteral("print")}));
        QCOMPARE(turnedAfter, (QVector<int>{2}));   // (slides 1 and 3 first)
        QCOMPARE(pagesIn(dir.filePath(QStringLiteral("h3.pdf"))), 2);   // (then slide 2, behind slide 3's back, which is a blank sheet: it comes first)
        // declined: nothing more is sent
        order.clear();
        turn = false;
        QVERIFY(!w.printOutput(deck::OutputOptions(), QPrinter::DuplexNone, true));
        QCOMPARE(order, (QStringList{QStringLiteral("print"), QStringLiteral("turn")}));
        // one slide: it is printed and there is nothing to turn over
        order.clear();
        deck::OutputOptions one;
        one.slides = {0};
        QVERIFY(w.printOutput(one, QPrinter::DuplexNone, true));
        QCOMPARE(order, (QStringList{QStringLiteral("print")}));
        setStackTurnerStandIn(nullptr);
        setDuplexSupportStandIn(nullptr);
        sides->setCurrentIndex(0);
        w.editor()->markSaved();
    }

    // Closing a window with changes asks with the shared box (red triangle, the question, the grey line, Don't Save at the left, Cancel and Save at the right); Cancel keeps the window.
    void theCloseBoxAsksToSaveChanges()
    {
        DeckWindow w;
        w.show();
        w.editor()->markUnsaved();
        for (const CloseHow how : {CloseHow::Press, CloseHow::Escape, CloseHow::CloseX}) {
            const QString problems = answerCloseBox([&] { w.close(); }, w.editor()->displayName(), QMessageBox::Cancel, how);
            QVERIFY2(problems.isEmpty(), qPrintable(problems));
            QVERIFY(w.isVisible());
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("close.pptx"));
        w.setSavePathChooser([&](const QString &, const QString &) { return target; });
        QVERIFY(!QFileInfo::exists(target));
        const QString problems = answerCloseBox([&] { w.close(); }, w.editor()->displayName(), QMessageBox::Save, CloseHow::Enter);
        QVERIFY2(problems.isEmpty(), qPrintable(problems));
        QTRY_VERIFY(QFileInfo(target).size() > 0);   // (Enter saved: the file is there and has something in it)
        w.editor()->markSaved();
    }

    // Save a Copy writes the presentation to another file and goes on with the original: the window keeps its name and its unsaved changes.
    void saveACopyKeepsWorkingInTheOriginal()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        const QString original = dir.filePath(QStringLiteral("talk.pptx")), copy = dir.filePath(QStringLiteral("talk copy.pptx"));
        w.setSavePathChooser([&](const QString &, const QString &) { return original; });
        QVERIFY(w.saveAs());
        const int slides = w.editor()->doc()->pages.size();
        w.newSlide();
        QVERIFY(w.editor()->isModified());
        w.setSavePathChooser([&](const QString &, const QString &) { return copy; });
        QVERIFY(w.saveCopy());
        QVERIFY(w.editor()->isModified());
        QCOMPARE(w.editor()->filePath(), original);
        QString notes;
        QCOMPARE(deck::importAnyPresentationFile(copy, &notes)->pages.size(), slides + 1);
        QCOMPARE(deck::importAnyPresentationFile(original, &notes)->pages.size(), slides);
        w.setSavePathChooser([&](const QString &, const QString &) { return QString(); });
        QVERIFY(!w.saveCopy());
        w.editor()->markSaved();
    }

    // With "Always create backup copy" on, a save keeps the file as it was as "Backup of <name>".
    void aBackupCopyIsKeptOnSave()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        QVERIFY(w.saveTo(path));
        const int slides = w.editor()->doc()->pages.size();
        w.newSlide();
        QVERIFY(w.saveTo(path));
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("Backup of talk.pptx"))));   // (the option is off)
        bool saved = false;
        {
            jptest::SettingGuard keep(QStringLiteral("save/backup"), true, false);
            w.newSlide();
            saved = w.saveTo(path);
        }
        QVERIFY(saved);
        QString notes;
        QCOMPARE(deck::importAnyPresentationFile(dir.filePath(QStringLiteral("Backup of talk.pptx")), &notes)->pages.size(), slides + 1);
        QCOMPARE(deck::importAnyPresentationFile(path, &notes)->pages.size(), slides + 2);
    }

    // A presentation from the internet or another computer opens for reading first, unless Options > Security says to open it as any other.
    void aFileFromOutsideOpensForReadingFirst()
    {
        struct Reset {
            ~Reset()
            {
                trust::setOutsideStandIn({});
                trust::setOutsideFilesReadOnly(true);
            }
        } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.pptx")), mine = dir.filePath(QStringLiteral("mine.pptx"));
        {
            DeckWindow a;
            a.newSlide();
            QVERIFY(a.saveTo(path));
            QVERIFY(a.saveTo(mine));
        }
        trust::setOutsideStandIn([&](const QString &p) { return p == path; });
        {
            DeckWindow w;
            QVERIFY(w.openFile(path));
            QVERIFY(w.isReadOnly());
        }
        {
            DeckWindow w;
            QVERIFY(w.openFile(mine));
            QVERIFY(!w.isReadOnly());
        }
        {
            DeckWindow w;
            QVERIFY(w.openFile(path, OpenHow::Copy));
            QVERIFY(!w.isReadOnly());
        }
        trust::setOutsideFilesReadOnly(false);
        DeckWindow w;
        QVERIFY(w.openFile(path));
        QVERIFY(!w.isReadOnly());
    }

    // JeffDeck has no reader of plain text: a downloaded file named .csv or .tsv is held back whatever is inside (a package behind a text beginning, a mark, or blank space too).
    void aDownloadedFileNamedAsTextIsHeldWhateverIsInside()
    {
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray package;
        {
            DeckWindow a;
            a.newSlide();
            const QString made = dir.filePath(QStringLiteral("made.pptx"));
            QVERIFY(a.saveTo(made));
            QFile f(made);
            QVERIFY(f.open(QIODevice::ReadOnly));
            package = f.readAll();
        }
        QVERIFY(!package.isEmpty());
        trust::setOutsideStandIn([](const QString &) { return true; });
        QList<heldtext::Case> all = heldtext::notPlainText(package);
        all += heldtext::plainTexts();
        for (const heldtext::Case &c : all)
            for (const QString &name : {QStringLiteral("a.csv"), QStringLiteral("b.tsv")}) {
                const QByteArray label = (c.what + QStringLiteral(" named ") + name).toUtf8();
                DeckWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                const bool did = w.openFile(heldtext::write(dir.path(), name, c.bytes));
                QVERIFY2(!did || w.isReadOnly(), label.constData());
            }
    }

    // The bar of a presentation held back has Enable Editing: that file only, for the session.
    void enableEditingOpensThatPresentationForChangesAndOnlyThatOne()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString a = dir.filePath(QStringLiteral("a.pptx")), b = dir.filePath(QStringLiteral("b.pptx"));
        {
            DeckWindow w;
            w.newSlide();
            QVERIFY(w.saveTo(a));
            QVERIFY(w.saveTo(b));
        }
        trust::setOutsideStandIn([&](const QString &p) { return p == a || p == b; });
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        DeckWindow w;
        w.show();
        QVERIFY(w.openFile(a));
        QVERIFY(w.isReadOnly());
        auto *enable = w.findChild<QPushButton *>(QStringLiteral("enableEditing"));
        QVERIFY2(enable, "the held-back bar has no Enable Editing button");
        enable->click();
        QVERIFY(!w.isReadOnly());
        QTRY_VERIFY(!w.findChild<QWidget *>(QStringLiteral("heldBackBar")));
        DeckWindow again;
        QVERIFY(again.openFile(a));
        QVERIFY(!again.isReadOnly());
        DeckWindow other;
        QVERIFY(other.openFile(b));
        QVERIFY(other.isReadOnly());
    }

    // A presentation open for reading only has a bar across the top that says why, with Save a Copy; one that is not has none; the bar goes when it can be changed.
    void aPresentationOpenForReadingOnlyHasABarThatSaysWhy()
    {
        using Why = AppWindow::ReadOnlyWhy;
        readonlybar::checkSentencesAreOwn();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString a = dir.filePath(QStringLiteral("a.pptx")), b = dir.filePath(QStringLiteral("b.pptx"));
        {
            DeckWindow w;
            w.newSlide();
            QVERIFY(w.saveTo(a));
            QVERIFY(w.saveTo(b));
        }
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        DeckWindow plain;
        plain.show();
        QVERIFY(plain.openFile(a));
        QVERIFY(!plain.isReadOnly());
        QVERIFY(!readonlybar::barOf(&plain));
        DeckWindow chosen;
        chosen.show();
        {
            readonlybar::AlertCount opened;
            QVERIFY(chosen.openFile(b, OpenHow::ReadOnly));
            QCOMPARE(opened.alerts, 1);   // (said once when the document opens)
        }
        readonlybar::checkBarSays(&chosen, Why::Chosen, false);
        readonlybar::checkBarLook(&chosen);
        readonlybar::checkAnnouncedOnce(&chosen, Why::Chosen);
        chosen.setReadOnlyWhy(Why::Final);
        readonlybar::checkBarSays(&chosen, Why::Final, false);
        chosen.setReadOnlyWhy(Why::ByChoice);
        readonlybar::checkBarSays(&chosen, Why::ByChoice, false);
        chosen.setReadOnly(false);
        readonlybar::checkBarGone(&chosen);
        trust::setOutsideStandIn([&](const QString &p) { return p == a; });
        DeckWindow held;
        held.show();
        QVERIFY(held.openFile(a));
        readonlybar::checkBarSays(&held, Why::Outside, true);
    }

    // Pictures of the bar, light and dark (a developer tool: nothing is checked without JO_SHOT_DIR).
    void grabTheReadOnlyBar()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString a = dir.filePath(QStringLiteral("shot.pptx"));
        {
            DeckWindow w;
            w.newSlide();
            QVERIFY(w.saveTo(a));
        }
        DeckWindow w;
        w.resize(1100, 700);
        w.show();
        QVERIFY(w.openFile(a, OpenHow::ReadOnly));
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QString shots = qEnvironmentVariable("JO_SHOT_DIR");
        if (shots.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        readonlybar::shootAll(&w, shots, QStringLiteral("deck"), jp::AppWindow::ReadOnlyWhy::ByChoice);
    }

    // In a presentation open for reading only, nothing changes it: not the notes or the outline typed, not a change the editor is asked for (by a pane, a box, or a drag), not the slide
    // show's set-up, timings, or custom shows; and the boxes of the ribbon are off.
    void aReadOnlyPresentationIsChangedByNothing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        {
            DeckWindow a;
            a.newSlide();
            QVERIFY(a.saveTo(path));
        }
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(w.openFile(path, OpenHow::ReadOnly));
        QVERIFY(w.isReadOnly());
        // (a paragraph's list is numbered by the order the lists were made in: a list taken back and made again has another number, and is the same list)
        auto snapshot = [&] {
            QString json = QString::fromUtf8(QJsonDocument(w.editor()->doc()->toJson()).toJson(QJsonDocument::Compact));
            json.replace(QRegularExpression(QStringLiteral(R"("f":\{"0":\["i",[0-9]+\])")), QStringLiteral(R"("f":{"0":["i",0])"));
            return json.toUtf8();
        };
        const QByteArray before = snapshot();
        const QString title = w.editor()->doc()->props.title;
        const int steps = w.editor()->undoStack()->count();
        // The notes and the outline, typed and committed.
        QTest::keyClicks(w.notesPane(), QStringLiteral("spoken words"));
        w.notesPane()->commit();
        w.act(QStringLiteral("view.outline"))->trigger();
        QTest::keyClicks(w.outlineView(), QStringLiteral("typed in the outline"));
        w.outlineView()->commit();
        QCOMPARE(snapshot(), before);
        // A change asked of the editor directly (what every pane and box does) is taken back, and makes no step.
        w.editor()->beginChange(QStringLiteral("Probe"));
        w.editor()->doc()->props.title = QStringLiteral("changed");
        w.editor()->endChange();
        QCOMPARE(w.editor()->doc()->props.title, title);
        QCOMPARE(snapshot(), before);
        w.slidesPane()->moveSlide(0, 1);
        QCOMPARE(snapshot(), before);
        // The commands that change the presentation, the show's set-up and timings among them, are off or refused.
        for (const char *id : {"show.setUp", "show.customShows", "show.rehearse", "show.useTimings"}) {
            QVERIFY(!AppWindow::commandAllowedReadOnly(QLatin1String(id)));
            QAction *a = w.act(QLatin1String(id));
            QVERIFY(a);
            QVERIFY2(!a->isEnabled(), id);
            a->trigger();
        }
        for (const QString &id : w.actionIds())
            if (!AppWindow::commandAllowedReadOnly(id)) w.act(id)->trigger();
        for (FontCombo *f : w.ribbon()->findChildren<FontCombo *>()) QVERIFY(!f->isEnabled());
        for (SizeCombo *c : w.ribbon()->findChildren<SizeCombo *>()) QVERIFY(!c->isEnabled());
        QCOMPARE(snapshot(), before);
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QVERIFY(!w.editor()->isModified());
    }

    // Save As in a presentation open for reading only refuses the file's own name; Save a Copy never writes over the file this window has open; a copy has the time of the save, and the
    // presentation open here keeps its own.
    void aPresentationIsNeverWrittenOverItsOwnFileByCopyOrReadOnlySaveAs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        {
            DeckWindow a;
            a.newSlide();
            QVERIFY(a.saveTo(path));
        }
        auto bytesOf = [](const QString &p) {
            QFile f(p);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(none)");
        };
        const QByteArray original = bytesOf(path);
        QStringList told;
        {
            DeckWindow w;
            w.setNotifier([&](const QString &, const QString &text) { told << text; });
            QVERIFY(w.openFile(path, OpenHow::ReadOnly));
            QString suggested;
            w.setSavePathChooser([&](const QString &s, const QString &) {
                suggested = s;
                return path;
            });
            QVERIFY(!w.saveAs());
            QVERIFY(!suggested.isEmpty() && QFileInfo(suggested).absoluteFilePath() != QFileInfo(path).absoluteFilePath());
            QCOMPARE(told.size(), 1);
            QCOMPARE(bytesOf(path), original);
            QVERIFY(w.isReadOnly());
            QVERIFY(!w.saveTo(dir.path() + QStringLiteral("/./talk.pptx")));
            QCOMPARE(bytesOf(path), original);
        }
        told.clear();
        DeckWindow o;
        o.setNotifier([&](const QString &, const QString &text) { told << text; });
        QVERIFY(o.openFile(path));
        o.newSlide();
        o.setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(!o.saveCopy());
        QCOMPARE(told.size(), 1);
        QCOMPARE(bytesOf(path), original);
        QVERIFY(o.editor()->isModified());
        // A copy elsewhere leaves this presentation's properties as they were.
        const QDateTime modified = o.editor()->doc()->props.modified;
        const QString author = o.editor()->doc()->props.author;
        QTest::qWait(1100);
        const QString copy = dir.filePath(QStringLiteral("copy.pptx"));
        o.setSavePathChooser([&](const QString &, const QString &) { return copy; });
        QVERIFY(o.saveCopy());
        QVERIFY(QFileInfo::exists(copy));
        QCOMPARE(o.editor()->doc()->props.modified, modified);
        QCOMPARE(o.editor()->doc()->props.author, author);
        QVERIFY(o.editor()->isModified());
    }

    // A backup that can't be made asks before the save goes on, and not saving is the default: the file is as it was.
    void aBackupThatFailsAsksBeforeThePresentationIsSaved()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        DeckWindow w;
        w.newSlide();
        QVERIFY(w.saveTo(path));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray original = f.readAll();
        f.close();
        jptest::SettingGuard keep(QStringLiteral("save/backup"), true, false);
        struct Reset {
            ~Reset() { setBackupFailureStandIn({}); }
        } reset;
        QVERIFY(QDir().mkpath(backupPathFor(path)));
        QStringList asked;
        setBackupFailureStandIn([&](const QString &p) {
            asked << p;
            return false;
        });
        w.newSlide();
        QVERIFY(!w.saveTo(path));
        QCOMPARE(asked.size(), 1);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), original);
        f.close();
        QVERIFY(w.editor()->isModified());
        setBackupFailureStandIn([&](const QString &) { return true; });
        QVERIFY(w.saveTo(path));
        QVERIFY(!w.editor()->isModified());
    }

    // The ways to open: read-only (nothing changes, Save asks for a new name), as a copy (no file of its own), and in a new window.
    void aPresentationOpensReadOnlyAsACopyAndInANewWindow()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        int slides = 0;
        {
            DeckWindow a;
            a.newSlide();
            slides = a.editor()->doc()->pages.size();
            QVERIFY(a.saveTo(path));
        }
        // Read-only: the command is off, and the window adds no slide.
        {
            DeckWindow w;
            QVERIFY(w.openFile(path, OpenHow::ReadOnly));
            QVERIFY(w.isReadOnly());
            QVERIFY(w.windowTitle().contains(QLatin1String("Read-Only")));
            QVERIFY(!w.act(QStringLiteral("slide.new"))->isEnabled());
            w.newSlide();
            QCOMPARE(w.editor()->doc()->pages.size(), slides);
            QVERIFY(!w.editor()->isModified());
            const QString other = dir.filePath(QStringLiteral("other.pptx"));
            w.setSavePathChooser([&](const QString &, const QString &) { return other; });
            QVERIFY(w.save());
            QCOMPARE(w.editor()->filePath(), other);
            QVERIFY(!w.isReadOnly());
            w.newSlide();
            QCOMPARE(w.editor()->doc()->pages.size(), slides + 1);
            w.editor()->markSaved();
        }
        // As a copy: the slides, and no file.
        {
            DeckWindow w;
            QVERIFY(w.openFile(path, OpenHow::Copy));
            QVERIFY(w.editor()->filePath().isEmpty());
            QVERIFY(w.editor()->isModified());
            QVERIFY(w.editor()->displayName().contains(QLatin1String("talk")));
            QCOMPARE(w.editor()->doc()->pages.size(), slides);
            w.editor()->markSaved();
        }
        // In a new window: the window that holds nothing stays as it is.
        {
            DeckWindow w;
            const int before = AppWindow::windows().size();
            QVERIFY(w.openFile(path, OpenHow::NewWindow));
            QVERIFY(w.editor()->filePath().isEmpty());
            QCOMPARE(AppWindow::windows().size(), before + 1);
            for (AppWindow *other : AppWindow::windows())
                if (auto *d = qobject_cast<DeckWindow *>(other); d && d != &w && d->editor()->filePath() == path) {
                    d->setAttribute(Qt::WA_DeleteOnClose, false);
                    delete d;
                }
        }
    }

    // Save as Template puts a .potx in My Templates (with a picture of the first slide) and leaves the presentation as it was; one made from it is a new presentation.
    void saveAsTemplatePutsAPresentationInMyTemplates()
    {
        jptest::TestModeGuard testMode;
        QDir(myTemplatesFolder()).removeRecursively();
        DeckWindow w;
        w.newSlide();
        const int slides = w.editor()->doc()->pages.size();
        setTemplateNameStandIn([](const QString &) { return QStringLiteral("Pitch"); });
        const bool saved = w.saveAsTemplate();
        setTemplateNameStandIn({});
        QVERIFY(saved);
        QVERIFY(w.editor()->isModified());
        QVERIFY(w.editor()->filePath().isEmpty());
        const QStringList found = myTemplateFiles({QStringLiteral("*.potx")});
        QCOMPARE(found.size(), 1);
        QVERIFY(!templateThumbnail(found.first()).isNull());
        w.showFileScreen(QStringLiteral("new"));
        auto *list = w.findChild<QListWidget *>(QStringLiteral("myTemplates"));
        QVERIFY(list);
        QCOMPARE(list->count(), 1);
        w.hideFileScreen();
        DeckWindow b;
        QVERIFY(b.openFile(found.first()));
        QCOMPARE(b.editor()->doc()->pages.size(), slides);
        QVERIFY(removeMyTemplate(found.first()));
        w.editor()->markSaved();
    }

    // Save as Template with the name of a template already in My Templates asks first: Yes writes the presentation over it, and No leaves My Templates and the presentation exactly
    // as they were.
    void aTemplateIsOnlyReplacedWhenThePersonSaysSo_data()
    {
        QTest::addColumn<bool>("replace");
        QTest::newRow("No") << false;
        QTest::newRow("Yes") << true;
    }
    void aTemplateIsOnlyReplacedWhenThePersonSaysSo()
    {
        QFETCH(bool, replace);
        jptest::TestModeGuard testMode;
        QDir(myTemplatesFolder()).removeRecursively();
        DeckWindow w;
        w.newSlide();
        const int first = w.editor()->doc()->pages.size();
        setTemplateNameStandIn([](const QString &) { return QStringLiteral("Pitch"); });
        const bool made = w.saveAsTemplate();
        setTemplateNameStandIn({});
        QVERIFY(made);
        const QString path = myTemplatesFolder() + QStringLiteral("/Pitch.potx");
        QVERIFY(QFileInfo::exists(path));
        const QMap<QString, QByteArray> before = jptest::myTemplatesAsTheyAre();
        w.newSlide();
        w.newSlide();
        const int slides = w.editor()->doc()->pages.size();
        QCOMPARE(slides, first + 2);
        bool saved = false;
        int others = 0;
        QCOMPARE(jptest::saveAsTemplateAnswering([&] { saved = w.saveAsTemplate(); }, QStringLiteral("Pitch"), replace ? QMessageBox::Yes : QMessageBox::No, &others), 1);
        QCOMPARE(others, 0);
        QCOMPARE(saved, replace);
        QVERIFY(w.editor()->isModified());
        QVERIFY(w.editor()->filePath().isEmpty());
        QCOMPARE(w.editor()->doc()->pages.size(), slides);
        const QMap<QString, QByteArray> after = jptest::myTemplatesAsTheyAre();
        QCOMPARE(after.keys(), before.keys());
        if (replace) {
            QVERIFY(after.value(QStringLiteral("Pitch.potx")) != before.value(QStringLiteral("Pitch.potx")));
            DeckWindow b;
            QVERIFY(b.openFile(path));
            QVERIFY(b.editor()->filePath().isEmpty());
            QCOMPARE(b.editor()->doc()->pages.size(), slides);
        } else {
            QVERIFY(after == before);
        }
        w.editor()->markSaved();
    }

    // Open and Repair: a presentation whose end (the directory of its parts) was lost does not open as it is, and opens as a repaired copy with every part that was whole.
    void aDamagedPptxOpensRepaired()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString good = dir.filePath(QStringLiteral("talk.pptx")), damaged = dir.filePath(QStringLiteral("damaged.pptx"));
        int slides = 0;
        {
            DeckWindow a;
            a.newSlide();
            a.newSlide();
            slides = a.editor()->doc()->pages.size();
            QVERIFY(a.saveTo(good));
        }
        const QByteArray bytes = fileBytes(good);
        QVERIFY(bytes.size() > 100);
        QFile out(damaged);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(bytes.left(bytes.size() - 20));
        out.close();
        QString why;
        QVERIFY(!deck::importAnyPresentationFile(damaged, &why));
        DeckWindow w;
        QStringList told;
        w.setNotifier([&](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
        QVERIFY(w.openFile(damaged, OpenHow::Repair));
        QVERIFY(w.editor()->filePath().isEmpty());
        QVERIFY(w.editor()->isModified());
        QVERIFY(w.editor()->displayName().contains(QLatin1String("damaged")));
        QCOMPARE(w.editor()->doc()->pages.size(), slides);
        QVERIFY2(!told.isEmpty() && told.first().contains(QLatin1String("Open and Repair")), qPrintable(told.join(QLatin1Char('|'))));
        w.editor()->markSaved();
    }

    // Open and Repair of an old .ppt cut short: it does not open as it is, and opens as a repaired copy with the slides that were whole and a note that says so.
    void aDamagedPptOpensRepaired()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray none;
        const QByteArray whole = buildPpt(false, false, false, false, none, none, none, none, none, none, 1016, none, pptRec(2999, QByteArray(9000, 'x')));
        const QString damaged = dir.filePath(QStringLiteral("cut.ppt"));
        QFile out(damaged);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(whole.left(whole.size() / 2));
        out.close();
        QString why;
        QVERIFY(!deck::importAnyPresentationFile(damaged, &why));
        DeckWindow w;
        QStringList told;
        w.setNotifier([&](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
        QVERIFY(w.openFile(damaged, OpenHow::Repair));
        QVERIFY(w.editor()->filePath().isEmpty());
        QVERIFY(w.editor()->isModified());
        QVERIFY(w.editor()->displayName().contains(QLatin1String("cut")));
        QVERIFY(w.editor()->doc()->pages.size() >= 1);
        QVERIFY2(!told.isEmpty() && told.first().contains(QLatin1String("Open and Repair")) && told.first().contains(QLatin1String("cut short")), qPrintable(told.join(QLatin1Char('|'))));
        w.editor()->markSaved();
    }

    // The window's own Open and Repair on three kinds of damage to an old .ppt container: the person is told in plain words what was done.
    void theWindowTellsWhatOpenAndRepairDidToAPpt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray none;
        const QByteArray whole = buildPpt(false, false, false, false, none, none, none, none, none, none, 1016, none, pptRec(2999, QByteArray(9000, 'x')));
        QList<cfbdamage::Variant> kinds = cfbdamage::sectorDamage(whole, QStringLiteral("PowerPoint Document"), QStringLiteral("Other"));
        kinds += cfbdamage::cuts(whole);
        int checked = 0;
        for (const cfbdamage::Variant &v : std::as_const(kinds)) {
            if (v.id != QLatin1String("b") && v.id != QLatin1String("d") && v.id != QLatin1String("h50")) continue;
            ++checked;
            const QString path = dir.filePath(QStringLiteral("damaged%1.ppt").arg(v.id));
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(v.file);
            f.close();
            DeckWindow w;
            QStringList told;
            w.setNotifier([&](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
            QVERIFY2(w.openFile(path, OpenHow::Repair), qPrintable(v.id));
            const QString shown = told.join(QLatin1Char('\n'));
            QVERIFY2(shown.contains(QLatin1String("Open and Repair")), qPrintable(v.id + shown));
            // (what was pieced together by a guess is shown, and the message says so, with the slide where to start looking, or the whole presentation)
            QVERIFY2(shown.contains(QLatin1String("pieced together from a damaged file")) && shown.contains(QLatin1String("Compare it with a backup")), qPrintable(v.id + shown));
            if (v.id != QLatin1String("h50")) QVERIFY2(shown.contains(QLatin1String("From slide ")) || shown.contains(QLatin1String("This whole presentation")), qPrintable(v.id + shown));
            else QVERIFY2(shown.contains(QLatin1String("cut short")) || shown.contains(QLatin1String("lost")), qPrintable(v.id + shown));
            QVERIFY2(!shown.contains(QLatin1String("left out because")), qPrintable(v.id + shown));
        for (const QString &word : {QStringLiteral("sector"), QStringLiteral("stream"), QStringLiteral("directory"), QStringLiteral("chain"), QStringLiteral("FAT")})
            QVERIFY2(!shown.contains(word, Qt::CaseInsensitive), qPrintable(v.id + QLatin1Char(' ') + shown));
            w.editor()->markSaved();
        }
        QCOMPARE(checked, 3);
    }

    // Export: a button for each way out, each running the command the window
    // has, and the screen goes away once the file is written.
    void windowFileScreenExports()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.newSlide();
        const QString png = dir.filePath(QStringLiteral("slide.png")), pdf = dir.filePath(QStringLiteral("talk.pdf"));
        QString path = png;
        w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        w.showFileScreen(QStringLiteral("export"));
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen && screen->isVisible());
        QCOMPARE(screen->currentPage(), QStringLiteral("export"));
        QVERIFY(screenButton(screen, QStringLiteral("Export to PDF")));
        QVERIFY(screenButton(screen, QStringLiteral("Export Slide as Picture")));
        screenButton(screen, QStringLiteral("Export Slide as Picture"))->click();
        QCOMPARE(QImage(png).size(), QSize(1920, 1080));
        QVERIFY(!screen->isVisible());
        w.showFileScreen(QStringLiteral("export"));
        path = pdf;
        answerOutputDialog();
        screenButton(screen, QStringLiteral("Export to PDF"))->click();
        QCOMPARE(pdfPageCount(fileBytes(pdf)), 2);
        QVERIFY(!screen->isVisible());
        // Turned away at the first step, the screen stays.
        QVERIFY(QFile::remove(pdf));
        w.showFileScreen(QStringLiteral("export"));
        answerOutputDialog(nullptr, QDialogButtonBox::Cancel);
        screenButton(screen, QStringLiteral("Export to PDF"))->click();
        QVERIFY(!QFileInfo::exists(pdf));
        QVERIFY(screen->isVisible());
        w.editor()->markSaved();
    }

    // About: the suite's apps with where each stands, this one's version, its
    // links, and its license.
    void windowFileScreenAbout()
    {
        DeckWindow w;
        w.resize(1200, 900);
        w.show();
        w.showFileScreen(QStringLiteral("about"));
        auto *screen = w.findChild<FileScreen *>();
        QVERIFY(screen && screen->isVisible());
        const QStringList rows = {QStringLiteral("JeffPub, Publications, Available"), QStringLiteral("JeffDeck, Presentations, You're using it"),
                                  QStringLiteral("JeffWrite, Documents, Preview"), QStringLiteral("JeffCrunch, Spreadsheets, Preview"),
                                  QStringLiteral("JeffMail, Email and calendar, Coming soon"), QStringLiteral("JeffBase, Databases, Coming soon")};
        QStringList named;
        int comingSoon = 0;
        bool version = false, links = false, license = false;
        for (QWidget *c : screen->findChildren<QWidget *>()) {
            if (!c->isVisibleTo(screen)) continue;
            if (rows.contains(c->accessibleName())) named << c->accessibleName();
            if (auto *l = qobject_cast<QLabel *>(c)) {
                if (l->text() == QLatin1String("Coming soon")) ++comingSoon;
                if (l->text().startsWith(QLatin1String("Version ")) && l->text().contains(jp::versionText()) && l->text().contains(QLatin1String("Qt"))) version = true;
                if (l->text().contains(QLatin1String("github.com/JeffOffice/jeffoffice/releases"))) links = true;
                if (l->text().contains(QLatin1String("GNU General Public License"))) license = true;
            }
        }
        named.sort();
        QStringList sorted = rows;
        sorted.sort();
        QCOMPARE(named, sorted);
        QCOMPARE(comingSoon, 2);   // JeffDeck is out, and JeffWrite and JeffCrunch are previews
        QVERIFY(version);
        QVERIFY(links);
        QVERIFY(license);
    }

    // About lists the third-party software in the app, with each project's license (the list all four apps share).
    void aboutListsTheThirdPartySoftware()
    {
        DeckWindow w;
        w.resize(1200, 900);
        w.show();
        w.showFileScreen(QStringLiteral("about"));
        auto *list = w.findChild<QLabel *>(QStringLiteral("thirdParty"));
        QVERIFY(list && list->isVisibleTo(&w));
        QVERIFY2(list->text().contains(QLatin1String("Qt 6")), "Qt 6");
        QVERIFY2(list->text().contains(QLatin1String("Hunspell")), "Hunspell");
        QVERIFY2(list->text().contains(QLatin1String("PDFium")), "PDFium");
        QVERIFY2(list->text().contains(QLatin1String("zlib")), "zlib");
        QVERIFY2(list->text().contains(QLatin1String("Lucide icons")), "Lucide icons");
        QVERIFY2(list->text().contains(QLatin1String("Open fonts")), "Open fonts");
        QVERIFY2(list->text().contains(QLatin1String("ICU")), "ICU");
        QVERIFY2(list->text().contains(QLatin1String("FFmpeg")), "FFmpeg");
        QVERIFY2(!list->text().contains(QLatin1String("libmspub")), "libmspub");
        QVERIFY2(!list->text().contains(QLatin1String("LibreTranslate")), "LibreTranslate");
    }

    // The Home tab's Font and Paragraph groups open the shared dialogs from
    // their launchers, and the Font dialog changes the text selected in a
    // placeholder.
    void fontAndParagraphLaunchers()
    {
        DeckWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        auto launcher = [&](const QString &group) -> QToolButton * {
            for (RibbonGroup *g : w.ribbon()->tab(QStringLiteral("Home"))->groups())
                if (g->title() == group) return g->launcher();
            return nullptr;
        };
        QToolButton *font = launcher(QStringLiteral("Font")), *paragraph = launcher(QStringLiteral("Paragraph"));
        QVERIFY(font && paragraph);
        QVERIFY(!keytip(font).isEmpty() && !keytip(paragraph).isEmpty());
        QString title;
        QTimer::singleShot(0, [&] {
            if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                title = d->windowTitle();
                d->reject();
            }
        });
        font->click();
        QCOMPARE(title, QStringLiteral("Font"));
        title.clear();
        QTimer::singleShot(0, [&] {
            if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                title = d->windowTitle();
                d->reject();
            }
        });
        paragraph->click();
        QCOMPARE(title, QStringLiteral("Paragraph"));
        // Font, on the selected word: its size.
        QTextDocument *story = editTitle(w, QStringLiteral("Hello world"), 0, 5);
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            d->findChild<QDoubleSpinBox *>()->setValue(40);
            d->accept();
        });
        font->click();
        QTextCursor c(story);
        c.setPosition(2);
        QCOMPARE(c.charFormat().fontPointSize(), 40.0);
        c.setPosition(9);
        QVERIFY(c.charFormat().fontPointSize() != 40.0);
    }

private:
    // A presentation to take slides from, built here: the chart sample (a chart with its workbook, a picture, notes,
    // a slide's transition and animation, a frame kept as it was) with a movie on its first slide, under a master
    // and layouts of its own whose theme has other fonts than a new presentation's.
    static QByteArray reuseMovie() { return QByteArray("not really a movie, but kept byte for byte"); }
    static std::unique_ptr<Document> reuseSource()
    {
        Parts p = chartPptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        xml.replace(QStringLiteral("</p:spTree>"),
                    QStringLiteral("<p:pic><p:nvPicPr><p:cNvPr id=\"20\" name=\"Movie\"><a:hlinkClick r:id=\"\" action=\"ppaction://media\"/></p:cNvPr><p:cNvPicPr/><p:nvPr><a:videoFile r:link=\"rId5\"/>"
                                   "<p:extLst><p:ext uri=\"{DAA4B4D4-6D71-4841-9C94-3DE7FCFB9230}\"><p14:media xmlns:p14=\"http://schemas.microsoft.com/office/powerpoint/2010/main\" r:embed=\"rId6\"/></p:ext></p:extLst>"
                                   "</p:nvPr></p:nvPicPr><p:blipFill><a:blip r:embed=\"rId2\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill><p:spPr>")
                        + xfrm(0, 0, 1828800, 1371600) + QStringLiteral("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic></p:spTree>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        p.data["/ppt/media/media1.mp4"] = {QStringLiteral("video/mp4"), reuseMovie()};
        p.rels << Rel{"/ppt/slides/slide1.xml", "video", "/ppt/media/media1.mp4"} << Rel{"/ppt/slides/slide1.xml", "http://schemas.microsoft.com/office/2007/relationships/media", "/ppt/media/media1.mp4"};
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        if (!d) return nullptr;
        // The title in a size of its own, and a body with one bold word: what the layout gives and what the writer chose.
        for (const auto &it : d->pages[0]->items) {
            auto *text = it->type() == ItemType::Text ? static_cast<TextItem *>(it.get()) : nullptr;
            if (!text) continue;
            QTextDocument *story = d->storyDoc(text->storyId);
            if (deck::placeholderType(*it) == QLatin1String("title")) {
                QTextCursor c(story);
                c.select(QTextCursor::Document);
                QTextCharFormat f;
                f.setFontPointSize(31);
                c.mergeCharFormat(f);
            } else if (deck::placeholderType(*it) == QLatin1String("obj")) {
                QTextCursor c(story);
                c.insertText(QStringLiteral("Plain and "));
                QTextCharFormat bold;
                bold.setFontWeight(QFont::Bold);
                c.insertText(QStringLiteral("bold"), bold);
            }
        }
        return d;
    }
    static const Item *namedItem(const PageBase &page, const QString &name)
    {
        const Item *found = nullptr;
        walkItems(page.items, [&](const ItemPtr &it) {
            if (it->name == name) found = it.get();
        });
        return found;
    }
    // Every object's id in the presentation, with how many there are.
    static QSet<QString> allItemIds(const Document &d, int *count)
    {
        QSet<QString> ids;
        *count = 0;
        d.forEachItem([&](Item *it, int, const QString &) {
            ids.insert(it->id);
            ++*count;
        });
        return ids;
    }

private Q_SLOTS:
    // A slide taken from another presentation without its formatting stands on this one's layout of
    // its kind, its title and text in that layout's places and look (what the writer emphasized stays),
    // and brings what is its own: pictures, movies, notes, a chart, an animation and a transition, all with new ids.
    void reuseTakesTheDestinationsLayout()
    {
        auto src = reuseSource();
        QVERIFY(src);
        auto dest = deck::newPresentation();
        deck::addSlide(*dest, *deck::layoutOfType(*dest, QStringLiteral("obj")));
        const MasterPage *layout = deck::layoutOfType(*dest, QStringLiteral("obj"));
        const int masters = int(dest->masters.size());
        int destItemsBefore;
        allItemIds(*dest, &destItemsBefore);
        QCOMPARE(deck::insertSlideFrom(*dest, 1, *src, 0, false), 1);
        QCOMPARE(int(dest->pages.size()), 3);
        QCOMPARE(int(dest->masters.size()), masters);   // no layout or master comes with it
        const Page &page = *dest->pages[1];
        const Page &was = *src->pages[0];
        QCOMPARE(page.masterId, layout->id);
        QCOMPARE(int(src->pages.size()), 2);
        QCOMPARE(titleOfSlide(*src, 0), QStringLiteral("Quarterly results"));   // the source is as it was

        // The title and the text: in the layout's places, in the layout's look.
        const Item *title = placeholderOn(page, QStringLiteral("title"));
        QVERIFY(title);
        const Item *layoutTitle = nullptr;
        for (const auto &it : layout->items)
            if (deck::placeholderType(*it) == QLatin1String("title")) layoutTitle = it.get();
        QVERIFY(layoutTitle);
        QCOMPARE(title->rect, layoutTitle->rect);
        QTextDocument *titleStory = dest->storyDoc(static_cast<const TextItem *>(title)->storyId);
        QCOMPARE(titleStory->toPlainText(), QStringLiteral("Quarterly results"));
        QCOMPARE(titleStory->begin().begin().fragment().charFormat().fontPointSize(), 44.0);
        QCOMPARE(titleStory->begin().begin().fragment().charFormat().fontFamilies().toStringList().value(0), deck::themeOf(*dest).headingFont);
        QTextDocument *body = bodyOfSlide(*dest, 1);
        QVERIFY(body);
        QCOMPARE(body->toPlainText(), QStringLiteral("Plain and bold"));
        QTextBlock::iterator fragment = body->begin().begin();
        QCOMPARE(fragment.fragment().charFormat().fontPointSize(), 28.0);
        QVERIFY(fragment.fragment().charFormat().fontWeight() < QFont::DemiBold);
        ++fragment;
        QCOMPARE(fragment.fragment().text(), QStringLiteral("bold"));
        QVERIFY(fragment.fragment().charFormat().fontWeight() >= QFont::Bold);
        QCOMPARE(fragment.fragment().charFormat().fontPointSize(), 28.0);

        // What the slide brought: the picture, the movie, the chart, the notes, the animation and the transition.
        const auto *picture = static_cast<const PictureItem *>(namedItem(page, QStringLiteral("Picture 7")));
        QVERIFY(picture && picture->type() == ItemType::Picture);
        QVERIFY(dest->images.contains(picture->imageId));
        QCOMPARE(dest->images.value(picture->imageId).bytes, tinyPng());
        const auto *movie = static_cast<const PictureItem *>(namedItem(page, QStringLiteral("Movie")));
        QVERIFY(movie && movie->type() == ItemType::Picture);
        QCOMPARE(movie->mediaKind, QStringLiteral("video"));
        QVERIFY(dest->media.contains(movie->mediaId));
        QCOMPARE(dest->media.value(movie->mediaId).bytes, reuseMovie());
        QCOMPARE(dest->media.value(movie->mediaId).contentType, QStringLiteral("video/mp4"));
        const PictureItem *chart = chartPicture(*dest, page), *chartWas = chartPicture(*src, was);
        QVERIFY(chart && chartWas);
        QVERIFY(chart->id != chartWas->id);
        QVERIFY(dest->images.contains(chart->imageId));
        const QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
        QCOMPARE(int(charts.size()), 1);
        QCOMPARE(charts[0].toObject().value(QStringLiteral("parts")), was.props.value(QStringLiteral("charts")).toArray()[0].toObject().value(QStringLiteral("parts")));
        QCOMPARE(deck::notesText(*dest, page), QStringLiteral("Say hello first\nThen the numbers"));
        QVERIFY(page.notesStoryId != was.notesStoryId);
        QVERIFY(!src->stories.contains(page.notesStoryId));
        QCOMPARE(page.props.value(QStringLiteral("timingXml")), was.props.value(QStringLiteral("timingXml")));
        QVERIFY(!page.props.value(QStringLiteral("timingXml")).toString().isEmpty());
        QCOMPARE(page.props.value(QStringLiteral("transitionXml")), was.props.value(QStringLiteral("transitionXml")));
        QVERIFY(!page.props.value(QStringLiteral("transitionXml")).toString().isEmpty());
        QCOMPARE(page.props.value(QStringLiteral("unread")), was.props.value(QStringLiteral("unread")));
        QVERIFY(!page.props.value(QStringLiteral("unread")).toArray().isEmpty());
        // The shapes keep their numbers in the file: what the animation aims at.
        QCOMPARE(namedItem(page, QStringLiteral("Movie"))->sourceId, namedItem(was, QStringLiteral("Movie"))->sourceId);

        // New ids all through: no object, story, or page shares one with the source, or with another in this presentation.
        int count;
        const QSet<QString> ids = allItemIds(*dest, &count);
        QCOMPARE(int(ids.size()), count);
        QCOMPARE(count, destItemsBefore + int(page.items.size()));
        int sourceCount;
        for (const QString &id : allItemIds(*src, &sourceCount)) QVERIFY2(!ids.contains(id), qPrintable(id));
        QVERIFY(page.id != was.id);
        for (const auto &it : page.items)
            if (it->type() == ItemType::Text) {
                const QString story = static_cast<const TextItem *>(it.get())->storyId;
                QVERIFY(dest->stories.contains(story) && !src->stories.contains(story));
            }
        // A slide at the end goes at the end; one past it too.
        QCOMPARE(deck::insertSlideFrom(*dest, 99, *src, 1, false), 3);
        QCOMPARE(int(dest->pages.size()), 4);
        QCOMPARE(titleOfSlide(*dest, 3), QStringLiteral("Second"));
        QCOMPARE(deck::insertSlideFrom(*dest, 0, *src, 5, false), -1);   // no such slide
        QCOMPARE(int(dest->pages.size()), 4);
        // The slide that has a background of its own and is hidden: hidden stays, the background is the layout's.
        QVERIFY(dest->pages[3]->hidden);
        QVERIFY(dest->pages[3]->background.isNone());
        QVERIFY(!src->pages[1]->background.isNone());
        // A slide on a title layout lands on the title layout.
        QCOMPARE(deck::layoutType(*dest->masterFor(*dest->pages[3])), QStringLiteral("title"));
    }

    // With its formatting kept, a slide brings its layout and slide master (named as they were, with their
    // theme), once for each: a second slide from the same master finds them here.
    void reuseKeepsTheSourceFormattingWithItsLayoutAndMaster()
    {
        auto src = reuseSource();
        QVERIFY(src);
        auto dest = deck::newPresentation();
        const int masters = int(dest->masters.size());
        QCOMPARE(deck::insertSlideFrom(*dest, 1, *src, 0, true), 1);
        QCOMPARE(int(dest->masters.size()), masters + 2);   // the master and the layout
        const Page &page = *dest->pages[1];
        const MasterPage *layout = dest->masterFor(page);
        QVERIFY(layout && deck::isLayout(*layout));
        QCOMPARE(layout->name, QStringLiteral("Title and Content"));
        QCOMPARE(deck::layoutType(*layout), QStringLiteral("obj"));
        const MasterPage *master = dest->master(layout->baseId);
        QVERIFY(master && deck::isSlideMaster(*master));
        QCOMPARE(master->name, QStringLiteral("Test Master"));
        QVERIFY(master != dest->masters[0].get());
        QCOMPARE(master->props.value(QStringLiteral("themeXml")).toString(), src->appData.value(QStringLiteral("themeXml")).toString());
        QVERIFY(!master->props.value(QStringLiteral("themeXml")).toString().isEmpty());
        // The master's own band stays, and the layout's places are the source's.
        QVERIFY(namedItem(*master, QStringLiteral("Master Band")));
        const Item *title = placeholderOn(page, QStringLiteral("title"));
        const Item *sourceTitle = placeholderOn(*src->pages[0], QStringLiteral("title"));
        QVERIFY(title && sourceTitle);
        QCOMPARE(title->rect, sourceTitle->rect);
        QTextDocument *titleStory = dest->storyDoc(static_cast<const TextItem *>(title)->storyId);
        QCOMPARE(titleStory->begin().begin().fragment().charFormat().fontPointSize(), 31.0);
        // The source's theme fonts are fonts of the source: Georgia, not what this presentation's headings are.
        QCOMPARE(titleStory->begin().begin().fragment().charFormat().fontFamilies().toStringList().value(0), QStringLiteral("Georgia"));
        QVERIFY(deck::themeOf(*dest).headingFont != QStringLiteral("Georgia"));
        // The master's pictures and the layout's objects came with new ids and stories of their own.
        int count;
        const QSet<QString> ids = allItemIds(*dest, &count);
        QCOMPARE(int(ids.size()), count);
        // A slide on another layout of that master: only that layout comes; the master was copied already.
        QCOMPARE(deck::insertSlideFrom(*dest, 2, *src, 1, true), 2);
        QCOMPARE(int(dest->masters.size()), masters + 3);
        const MasterPage *titleLayout = dest->masterFor(*dest->pages[2]);
        QVERIFY(titleLayout && deck::layoutType(*titleLayout) == QLatin1String("title"));
        QCOMPARE(titleLayout->baseId, master->id);
        // The same layout again finds the one that is here.
        QCOMPARE(deck::insertSlideFrom(*dest, 3, *src, 0, true), 3);
        QCOMPARE(deck::insertSlideFrom(*dest, 4, *src, 1, true), 4);
        QCOMPARE(int(dest->masters.size()), masters + 3);
        QCOMPARE(dest->pages[3]->masterId, page.masterId);
        // A slide's own background and its hiding come along; with the formatting kept, the background stays.
        QVERIFY(dest->pages[2]->hidden);
        QVERIFY(dest->pages[2]->background == src->pages[1]->background);
        QVERIFY(!dest->pages[2]->background.isNone());
        // A master that looks the same as one here is the one here: reusing a slide of this presentation's own kind adds nothing.
        auto same = deck::newPresentation();
        const int sameMasters = int(dest->masters.size());
        QCOMPARE(deck::insertSlideFrom(*dest, 5, *same, 0, true), 5);
        QCOMPARE(int(dest->masters.size()), sameMasters);
        QCOMPARE(dest->masterFor(*dest->pages[5])->id, deck::layoutOfType(*dest, QStringLiteral("title"), dest->masters[0]->id)->id);
        // What came with the slides is a sound file when saved: the charts' parts, the movie, the extra masters and their themes.
        {
            QString err;
            Exported e;
            const QByteArray bytes = deck::exportPresentation(*dest, &err);
            QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
            QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
            auto back = deck::importPresentation(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(int(back->pages.size()), int(dest->pages.size()));
            QCOMPARE(titleOfSlide(*back, 1), QStringLiteral("Quarterly results"));
            QCOMPARE(back->masterFor(*back->pages[1])->name, QStringLiteral("Title and Content"));
            QCOMPARE(back->master(back->masterFor(*back->pages[1])->baseId)->name, QStringLiteral("Test Master"));
            QVERIFY(chartPicture(*back, *back->pages[1]));
            QVERIFY(namedItem(*back->pages[1], QStringLiteral("Movie")));
        }
        // The sections follow: the copy is in the section of the slide before it.
        deck::addSection(*dest, 3, QStringLiteral("Later"));
        const int before = int(dest->pages.size());
        deck::insertSlideFrom(*dest, 3, *src, 0, false);
        QCOMPARE(int(dest->pages.size()), before + 1);
        QCOMPARE(sectionCounts(*dest).value(0), 4);
    }

    // A slide from a presentation of another slide size is fitted to this one's, as Slide Size
    // does it: what it holds keeps its shape, scaled and centered, its layout and master stretch.
    void reuseFitsASlideToThisPresentationsSlideSize()
    {
        auto src = reuseSource();
        QVERIFY(src);
        QCOMPARE(src->pageSize(), QSizeF(960, 540));
        auto dest = deck::newPresentation();
        deck::setSlideSize(*dest, QSizeF(720, 540));
        const QRectF was = namedItem(*src->pages[0], QStringLiteral("Picture 7"))->rect;
        QCOMPARE(deck::insertSlideFrom(*dest, 1, *src, 0, false), 1);
        const QRectF page(QPointF(0, 0), dest->pageSize());
        const QRectF fitted = namedItem(*dest->pages[1], QStringLiteral("Picture 7"))->rect;
        QVERIFY2(page.contains(fitted), qPrintable(QStringLiteral("%1,%2 %3x%4").arg(fitted.x()).arg(fitted.y()).arg(fitted.width()).arg(fitted.height())));
        QVERIFY(std::abs(fitted.width() - was.width() * 0.75) < 0.01 && std::abs(fitted.height() - was.height() * 0.75) < 0.01);
        QVERIFY(std::abs(fitted.x() - (was.x() * 0.75)) < 0.01);   // 720/960 across, and the height ratio is 1: scaled by 0.75, centered
        for (const auto &it : dest->pages[1]->items) QVERIFY2(page.adjusted(-0.01, -0.01, 0.01, 0.01).contains(it->rect), qPrintable(it->name + " " + it->role));
        // With the formatting kept, the layout and the master come stretched to this slide size too.
        QCOMPARE(deck::insertSlideFrom(*dest, 2, *src, 0, true), 2);
        const MasterPage *layout = dest->masterFor(*dest->pages[2]);
        QVERIFY(layout);
        for (const MasterPage *m : QList<const MasterPage *>{layout, dest->master(layout->baseId)}) {
            QVERIFY(m);
            for (const auto &it : m->items) QVERIFY2(page.adjusted(-0.01, -0.01, 0.01, 0.01).contains(it->rect), qPrintable(m->name + " " + it->name + " " + it->role));
        }
        const Item *band = namedItem(*dest->master(layout->baseId), QStringLiteral("Master Band"));
        QVERIFY(band);
        QVERIFY(std::abs(band->rect.width() - 720) < 0.01);
        for (const auto &it : dest->pages[2]->items) QVERIFY2(page.adjusted(-0.01, -0.01, 0.01, 0.01).contains(it->rect), qPrintable(it->name + " " + it->role));
        // The same size changes nothing.
        auto same = deck::newPresentation();
        deck::insertSlideFrom(*same, 1, *src, 0, false);
        QCOMPARE(namedItem(*same->pages[1], QStringLiteral("Picture 7"))->rect, was);
    }

    // The Reuse Slides pane: Browse picks a presentation, its slides are listed as thumbnails with titles, and a
    // click puts a copy after the slide being edited, as one step that undoes. "Keep source formatting" is off
    // until it is turned on.
    void reuseSlidesPaneInsertsACopyAfterTheCurrentSlide()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("source.pptx"));
        {
            QString err;
            auto src = reuseSource();
            QVERIFY(src);
            QVERIFY2(deck::savePresentationFile(*src, path, &err), qPrintable(err));
        }
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        ed->undoStack()->clear();
        QVERIFY(w.act("slide.reuse"));
        QCOMPARE(w.act("slide.reuse")->text(), QStringLiteral("Reuse Slides…"));
        QVERIFY(!w.reusePane() || !w.reusePane()->isVisible());
        // The New Slide menu offers it.
        QMenu *menu = nullptr;
        for (QObject *o : w.act("slide.new")->associatedObjects())
            if (auto *button = qobject_cast<QToolButton *>(o)) menu = button->menu();
        QVERIFY(menu);
        QVERIFY(menu->actions().contains(w.act("slide.reuse")));
        w.act("slide.reuse")->trigger();
        ReusePane *pane = w.reusePane();
        QVERIFY(pane && pane->isVisible());
        QVERIFY(w.centralWidget()->geometry().right() <= pane->mapTo(&w, QPoint(0, 0)).x() + 2);   // on the right of the slides
        QVERIFY(!pane->keepFormatting());
        QCOMPARE(pane->slideCount(), 0);
        // A file that isn't a presentation says so and lists nothing.
        const QString bad = dir.filePath(QStringLiteral("bad.pptx"));
        QFile b(bad);
        QVERIFY(b.open(QIODevice::WriteOnly));
        b.write("not a presentation");
        b.close();
        QVERIFY(!pane->open(bad));
        QCOMPARE(pane->slideCount(), 0);
        QVERIFY(!pane->message().isEmpty());
        QVERIFY(pane->open(path));
        QCOMPARE(pane->slideCount(), 2);
        QTRY_COMPARE(pane->renderedCount(), 2);
        QCOMPARE(pane->list()->item(0)->text(), QStringLiteral("1  Quarterly results"));
        QCOMPARE(pane->list()->item(1)->text(), QStringLiteral("2  Second"));
        QVERIFY(!pane->list()->item(0)->icon().isNull());
        QVERIFY(pane->message().isEmpty());
        // A click inserts after the slide being edited.
        QListWidget *list = pane->list();
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(list->item(0)).center());
        QCOMPARE(int(ed->doc()->pages.size()), 3);
        QCOMPARE(titleOfSlide(*ed->doc(), 1), QStringLiteral("Quarterly results"));
        QCOMPARE(ed->currentPage(), 1);
        QCOMPARE(ed->undoStack()->count(), 1);
        QCOMPARE(int(ed->doc()->masters.size()), 10);
        ed->undo();
        QCOMPARE(int(ed->doc()->pages.size()), 2);
        QCOMPARE(titleOfSlide(*ed->doc(), 1), QString());
        ed->redo();
        QCOMPARE(int(ed->doc()->pages.size()), 3);
        // With the check box on, the slide brings its layout and master; undone, they go.
        auto *keep = pane->findChild<QCheckBox *>();
        QVERIFY(keep);
        QCOMPARE(keep->text(), QStringLiteral("Keep source formatting"));
        keep->click();
        QVERIFY(pane->keepFormatting());
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(list->item(1)).center());
        QCOMPARE(int(ed->doc()->pages.size()), 4);
        QCOMPARE(ed->currentPage(), 2);
        QCOMPARE(titleOfSlide(*ed->doc(), 2), QStringLiteral("Second"));
        QCOMPARE(int(ed->doc()->masters.size()), 12);
        QCOMPARE(ed->undoStack()->count(), 2);
        ed->undo();
        QCOMPARE(int(ed->doc()->pages.size()), 3);
        QCOMPARE(int(ed->doc()->masters.size()), 10);
        // The source file is untouched by all this, and the pane can be put away.
        QVERIFY(QFileInfo(path).size() > 0);
        w.reusePane()->setKeepFormatting(false);
        QVERIFY(!keep->isChecked());
    }

    // Saving a file replaces the old one only when the new one is whole: a
    // path that is no path, a folder that isn't there, or one that can't be
    // written leave the old file as it was.
    void saveKeepsTheOldFileWhenItCantWriteTheNewOne()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = deck::newPresentation();
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        QString err;
        QVERIFY2(deck::savePresentationFile(*d, path, &err), qPrintable(err));
        const QByteArray first = fileBytes(path);
        QVERIFY(first.startsWith("PK"));
        auto read = deck::importPresentationFile(path, &err);
        QVERIFY2(read, qPrintable(err));
        QCOMPARE(int(read->pages.size()), 1);

        // Another save of a changed presentation replaces it, and no stray temporary file stays.
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        QVERIFY2(deck::savePresentationFile(*d, path, &err), qPrintable(err));
        QVERIFY(fileBytes(path) != first);
        read = deck::importPresentationFile(path, &err);
        QVERIFY2(read, qPrintable(err));
        QCOMPARE(int(read->pages.size()), 2);
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 1);

        // A template and a show are written under their endings.
        QVERIFY2(deck::savePresentationFile(*d, dir.filePath(QStringLiteral("look.potx")), &err), qPrintable(err));
        QVERIFY2(deck::savePresentationFile(*d, dir.filePath(QStringLiteral("show.ppsx")), &err), qPrintable(err));
        Exported t, s;
        QVERIFY2(unpack(fileBytes(dir.filePath(QStringLiteral("look.potx"))), &t, &err), qPrintable(err));
        QVERIFY2(unpack(fileBytes(dir.filePath(QStringLiteral("show.ppsx"))), &s, &err), qPrintable(err));
        QVERIFY(t.pkg.contentType(QStringLiteral("/ppt/presentation.xml")).endsWith(QLatin1String("template.main+xml")));
        QVERIFY(s.pkg.contentType(QStringLiteral("/ppt/presentation.xml")).endsWith(QLatin1String("slideshow.main+xml")));

        const QByteArray second = fileBytes(path);
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        err.clear();
        QVERIFY(!deck::savePresentationFile(*d, dir.filePath(QStringLiteral("missing/talk.pptx")), &err));
        QVERIFY(!err.isEmpty());
        err.clear();
        QVERIFY(!deck::savePresentationFile(*d, QString(), &err));
        QVERIFY(!err.isEmpty());
        err.clear();
        QVERIFY(!deck::savePresentationFile(*d, dir.path(), &err));   // a folder is not a file
        QVERIFY(!err.isEmpty());
        QCOMPARE(fileBytes(path), second);
        // A folder that can't be written (a user who may write anywhere can't be kept out, and skips this).
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("locked")));
        const QString locked = dir.filePath(QStringLiteral("locked/talk.pptx"));
        QVERIFY2(deck::savePresentationFile(*d, locked, &err), qPrintable(err));
        const QByteArray lockedBytes = fileBytes(locked);
        QVERIFY(QFile::setPermissions(dir.filePath(QStringLiteral("locked")), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        if (!QFileInfo(dir.filePath(QStringLiteral("locked"))).isWritable()) {
            err.clear();
            deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
            QVERIFY(!deck::savePresentationFile(*d, locked, &err));
            QVERIFY(!err.isEmpty());
            QCOMPARE(fileBytes(locked), lockedBytes);
        }
        QFile::setPermissions(dir.filePath(QStringLiteral("locked")), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    }

    // File > Save and Save As: the window writes the file, marks itself saved,
    // and takes its name from the file; a save that fails says so and leaves
    // the presentation unsaved.
    void windowSavesThePresentation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        QVERIFY(w.act(QStringLiteral("file.save")));
        QVERIFY(w.act(QStringLiteral("file.saveAs")));
        QCOMPARE(w.act(QStringLiteral("file.save"))->shortcut(), QKeySequence(QKeySequence::Save));
        QCOMPARE(w.act(QStringLiteral("file.saveAs"))->shortcut(), QKeySequence(Qt::Key_F12));
        w.newSlide();
        QVERIFY(ed->isModified());
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        QVERIFY(w.saveTo(path));
        QVERIFY(!ed->isModified());
        QCOMPARE(ed->filePath(), path);
        QCOMPARE(w.windowTitle(), QStringLiteral("talk - JeffDeck"));
        QString err;
        auto back = deck::importPresentationFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 2);

        // Save, with a name already, writes to it without asking.
        w.newSlide();
        QVERIFY(ed->isModified());
        QVERIFY(w.windowTitle().contains(QLatin1Char('*')));
        w.act(QStringLiteral("file.save"))->trigger();
        QVERIFY(!ed->isModified());
        QVERIFY(!w.windowTitle().contains(QLatin1Char('*')));
        back = deck::importPresentationFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 3);
        // Notes typed and not yet in the slide are saved too.
        QTest::keyClicks(w.notesPane(), QStringLiteral("Last words"));
        QVERIFY(w.save());
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[ed->currentPage()]), QStringLiteral("Last words"));
        QVERIFY(!ed->isModified());

        // A save that can't be done says so, and the presentation is still unsaved, under the same name.
        w.newSlide();
        const QByteArray before = fileBytes(path);
        answerDialogs({QMessageBox::Ok});
        QVERIFY(!w.saveTo(dir.filePath(QStringLiteral("missing/talk.pptx"))));
        QVERIFY(ed->isModified());
        QCOMPARE(ed->filePath(), path);
        QCOMPARE(fileBytes(path), before);

        // Save As to another name moves the presentation there, even when nothing changed since the last save.
        QVERIFY(w.saveTo(path));
        const QString other = dir.filePath(QStringLiteral("other.pptx"));
        QVERIFY(w.saveTo(other));
        QCOMPARE(ed->filePath(), other);
        QCOMPARE(w.windowTitle(), QStringLiteral("other - JeffDeck"));
        QVERIFY(!ed->isModified());
        ed->markSaved();
    }

    // A presentation opened from a template saves under a new name, never over the template.
    void windowSavesATemplateAsANewPresentation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString templatePath = dir.filePath(QStringLiteral("look.potx"));
        QString err;
        auto d = deck::newPresentation();
        QVERIFY2(deck::savePresentationFile(*d, templatePath, &err), qPrintable(err));
        const QByteArray before = fileBytes(templatePath);
        DeckWindow w;
        QVERIFY(w.openFile(templatePath));
        w.newSlide();
        // Save asks where, since the template is not to be written over, and suggests a new name; cancelled, nothing is written.
        QStringList asked;
        w.setSavePathChooser([&](const QString &suggested, const QString &) {
            asked << suggested;
            return QString();
        });
        QVERIFY(!w.save());
        QCOMPARE(asked, QStringList{dir.filePath(QStringLiteral("look.pptx"))});
        QCOMPARE(fileBytes(templatePath), before);
        QVERIFY(w.editor()->isModified());
        // Saved to a name, that is the presentation's file from then on.
        const QString path = dir.filePath(QStringLiteral("deck.pptx"));
        QVERIFY(w.saveTo(path));
        QCOMPARE(w.editor()->filePath(), path);
        QCOMPARE(fileBytes(templatePath), before);
        // A template the window itself wrote is saved over when saved again.
        const QString mine = dir.filePath(QStringLiteral("mine.potx"));
        QVERIFY(w.saveTo(mine));
        w.newSlide();
        QVERIFY(w.save());
        QVERIFY(!w.editor()->isModified());
        auto back = deck::importPresentationFile(mine, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 3);
        w.editor()->markSaved();
    }

    // Closing a changed presentation asks Save, Don't Save, or Cancel.
    void windowAsksToSaveBeforeClosing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.show();
        w.newSlide();
        QString label;
        answerDialogs({QMessageBox::Cancel});
        QVERIFY(!w.close());
        QVERIFY(w.isVisible());
        QVERIFY(w.editor()->isModified());
        // Save, with nowhere to save to yet, asks where; a window left from there stays open.
        w.setSavePathChooser([](const QString &, const QString &) { return QString(); });
        answerDialogs({QMessageBox::Save});
        QVERIFY(!w.close());
        QVERIFY(w.isVisible());
        // Save, with a name given, writes the file and closes.
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        answerDialogs({QMessageBox::Save});
        QVERIFY(w.close());
        QVERIFY(!w.isVisible());
        auto back = deck::importPresentationFile(path);
        QVERIFY(back);
        QCOMPARE(int(back->pages.size()), 2);
        // Don't Save closes and leaves the file alone.
        DeckWindow v;
        v.show();
        QVERIFY(v.openFile(path));
        v.newSlide();
        const QByteArray before = fileBytes(path);
        answerDialogs({QMessageBox::Discard}, &label);
        QVERIFY(v.close());
        QCOMPARE(label, QStringLiteral("Don't Save"));
        QCOMPARE(fileBytes(path), before);
        // Nothing changed: it closes without asking.
        DeckWindow u;
        u.show();
        QVERIFY(u.close());
    }

    // Automatic recovery: a changed presentation keeps a .pptx copy at the interval Options sets,
    // the copy goes when the work is saved, and a copy a crash left opens as unsaved work.
    void windowKeepsRecoveryCopies()
    {
        QTemporaryDir root, dir;
        QVERIFY(root.isValid() && dir.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        {
            DeckWindow w;
            QCOMPARE(w.autoRecoverInterval(), std::max(1, Settings::get().autoRecoverMinutes()) * 60 * 1000);
            w.autoRecover();   // nothing changed: nothing to keep
            QVERIFY(w.recoveryCopy().isEmpty());
            w.newSlide();
            w.autoRecover();
            QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryCopy().isEmpty(), 60000);   // (made on a worker thread)
            const QString copy = w.recoveryCopy();
            QVERIFY(copy.endsWith(QLatin1String(".pptx")));
            QVERIFY(QFileInfo::exists(copy));
            QVERIFY(copy.startsWith(root.path()));
            QString err;
            auto kept = deck::importPresentationFile(copy, &err);
            QVERIFY2(kept, qPrintable(err));
            QCOMPARE(int(kept->pages.size()), 2);
            // Saved, the work needs no copy.
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.pptx"))));
            QVERIFY(!QFileInfo::exists(copy));
            QVERIFY(w.recoveryCopy().isEmpty());

            // A copy of work never saved comes back as work never saved.
            DeckWindow lost;
            lost.newSlide();
            lost.newSlide();
            lost.autoRecover();
            QTRY_VERIFY_WITH_TIMEOUT(!lost.recoveryCopy().isEmpty(), 60000);
            const QString lostCopy = lost.recoveryCopy();
            QVERIFY(QFileInfo::exists(lostCopy));
            recovery::Recovered r;
            r.file = lostCopy;
            r.title = QStringLiteral("Lost talk");
            r.saved = QDateTime::currentDateTime();
            DeckWindow host;   // untouched, so it takes the copy itself
            DeckWindow *opened = host.openRecovered(r, &err);
            QVERIFY2(opened, qPrintable(err));
            QCOMPARE(opened, &host);
            QCOMPARE(int(host.editor()->doc()->pages.size()), 3);
            QVERIFY(host.editor()->isModified());
            QVERIFY(host.editor()->filePath().isEmpty());
            QCOMPARE(host.editor()->displayName(), QStringLiteral("Lost talk"));
            QVERIFY(!QFileInfo::exists(lostCopy));   // the old copy is replaced by this window's own
            QVERIFY(!host.recoveryCopy().isEmpty());
            host.editor()->markSaved();
            lost.editor()->markSaved();
            w.editor()->markSaved();
            // With no copies left, asking says so.
            answerDialogs({QMessageBox::Ok});
            DeckWindow asker;
            asker.offerRecovery(true);
        }
        recovery::setRoot(QString());
    }

    // A recovery copy is held to what the reader of its format takes, as a save is (limits lowered here): a deck with more slides than a package may have parts is cut to the slides that
    // fit and still has a copy, a slide with more objects than the reader takes is cut to them, and no copy is ever "made" as nothing with no reason given.
    void aRecoveryCopyIsHeldToWhatItsReaderTakes()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        deck::PptxLimits lim;
        lim.parts = 60;
        lim.pageObjects = 20;
        deck::setPptxLimits(lim);
        {
            DeckWindow w;
            w.newSlide();
            Document *d = w.editor()->doc();
            w.editor()->change(QStringLiteral("many"), [&] {
                while (int(d->pages.size()) < 40) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
                for (int i = 0; i < 40; ++i) d->storyDoc(d->pages[i]->notesStoryId)->setPlainText(QStringLiteral("Note %1").arg(i));
                for (int i = 0; i < 50; ++i) {
                    auto s = std::make_shared<ShapeItem>();
                    s->rect = QRectF(10 + i, 10 + i, 30, 20);
                    d->pages[1]->items.push_back(s);
                }
            });
            w.autoRecover();
            QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryCopy().isEmpty(), 60000);
            QString err;
            const auto kept = deck::importPresentationFile(w.recoveryCopy(), &err);
            QVERIFY2(kept, qPrintable(err));
            QVERIFY2(int(kept->pages.size()) > 1 && int(kept->pages.size()) < 40, qPrintable(QString::number(kept->pages.size())));
            QCOMPARE(int(kept->pages[1]->items.size()), 20);
            QVERIFY2(!err.contains(QLatin1String("read to")), qPrintable(err));   // (it was cut when it was made, so the reader had nothing to cut)
            w.editor()->markSaved();
        }
        // Past what any package may hold: the reason is given, not an empty copy.
        {
            lim.parts = 5;
            deck::setPptxLimits(lim);
            auto d = deck::newPresentation();
            const deck::ExportSnapshot snap = deck::snapshotForExport(*d);
            QString err;
            QVERIFY(deck::exportSnapshot(snap, &err).isEmpty());
            QVERIFY(!err.isEmpty());
        }
        recovery::setRoot(QString());
    }

    // A save through the window tells of the text a slide has more of than its reader takes (limit lowered here), and writes what it said: three shapes with text fit, a fourth is left out and counted.
    void aWindowsSaveTellsOfTextPastWhatTheReaderTakes()
    {
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::PptxLimits lim;
        lim.pageStories = 3;
        deck::setPptxLimits(lim);
        for (const int boxes : {3, 4}) {
            DeckWindow w;
            QStringList told;
            w.setNotifier([&](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
            w.editor()->change(QStringLiteral("boxes"), [&] {
                Document *d = w.editor()->doc();
                d->pages[0]->items.clear();
                for (int i = 0; i < boxes; ++i) {
                    auto t = std::make_shared<TextItem>();
                    t->rect = QRectF(10, 10 + 30 * i, 200, 20);
                    t->storyId = d->createStory(QStringLiteral("x"));
                    d->pages[0]->items.push_back(t);
                }
            });
            const QString path = dir.filePath(QStringLiteral("boxes%1.pptx").arg(boxes));
            QVERIFY(w.saveTo(path));
            const QString said = w.statusBar()->currentMessage();
            if (boxes == 3) QVERIFY2(!said.contains(QLatin1String("can't be saved")), qPrintable(said));
            else QVERIFY2(said.contains(QLatin1String("but 1 object")), qPrintable(said));
            // (and the slide and the count are in the notice)
            QCOMPARE(told.size(), boxes == 3 ? 0 : 1);
            if (boxes == 4) QVERIFY2(told.first().contains(QLatin1String("Slide 1 holds more text")) && told.first().contains(QLatin1String("Objects left out of it: 1.")), qPrintable(told.first()));
            QString err;
            const auto back = deck::importPresentationFile(path, &err);
            QVERIFY2(back, qPrintable(err));
            int n = 0;
            for (const ItemPtr &it : back->pages[0]->items) n += it->type() == ItemType::Text;
            QCOMPARE(n, 3);
            w.editor()->markSaved();
        }
    }

    // Every way a window writes a .pptx tells which slide had text left out and what: Save, Save a Copy, Save as Template, Version History, and Pack and Go, each through the one notice.
    void everyWayOfSavingAPptxSaysWhichSlideLostText()
    {
        jptest::TestModeGuard testMode;
        struct Reset { ~Reset() { deck::resetPptxLimits(); } } reset;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::PptxLimits lim;
        lim.pageStories = 3;
        deck::setPptxLimits(lim);
        DeckWindow w;
        QStringList told;
        w.setNotifier([&](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
        w.editor()->change(QStringLiteral("boxes"), [&] {
            Document *d = w.editor()->doc();
            d->pages[0]->items.clear();
            for (int i = 0; i < 4; ++i) {
                auto t = std::make_shared<TextItem>();
                t->rect = QRectF(10, 10 + 30 * i, 200, 20);
                t->storyId = d->createStory(QStringLiteral("x"));
                d->pages[0]->items.push_back(t);
            }
        });
        auto says = [&](const QString &title) {
            for (const QString &t : told)
                if (t.startsWith(title + QStringLiteral(": ")) && t.contains(QLatin1String("Slide 1 holds more text than this kind of file keeps")) && t.contains(QLatin1String("Objects left out of it: 1."))) return true;
            return false;
        };
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.pptx"))));
        QVERIFY2(says(QStringLiteral("Save")), qPrintable(told.join(QLatin1Char('\n'))));
        told.clear();
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("b.pptx")), true));
        QVERIFY2(says(QStringLiteral("Save a Copy")), qPrintable(told.join(QLatin1Char('\n'))));
        told.clear();
        QVERIFY(w.saveVersion(QStringLiteral("One")));
        QVERIFY2(says(QStringLiteral("Version History")), qPrintable(told.join(QLatin1Char('\n'))));
        told.clear();
        setTemplateNameStandIn([](const QString &) { return QStringLiteral("Limits"); });
        const bool templated = w.saveAsTemplate();
        setTemplateNameStandIn({});
        QVERIFY(templated);
        QVERIFY2(says(QStringLiteral("Save as Template")), qPrintable(told.join(QLatin1Char('\n'))));
        const jp::PackReport report = w.packAndGoTo(dir.filePath(QStringLiteral("pack.zip")), jp::PackMode::Zip);
        QVERIFY2(report.ok, qPrintable(report.error));
        QVERIFY2(report.notes.join(QLatin1Char('\n')).contains(QLatin1String("Slide 1 holds more text than this kind of file keeps")), qPrintable(report.notes.join(QLatin1Char('\n'))));
        // (the presentation the window holds still has all four boxes)
        QCOMPARE(int(w.editor()->doc()->pages[0]->items.size()), 4);
        w.editor()->markSaved();
    }

    // The copy is made on a worker thread: the window's thread only takes the snapshot, a second tick while one is being made is skipped, and what is written opens and matches the presentation.
    void aRecoveryCopyIsMadeOffTheWindowsThread()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        {
            auto gate = std::make_shared<RecoveryGate>();
            const auto letGo = qScopeGuard([gate] { gate->open(); });
            DeckWindow w;
            w.newSlide();
            w.editor()->change(QStringLiteral("title"), [&] { w.editor()->doc()->props.title = QStringLiteral("Kept in the background"); });
            w.setRecoveryHook(RecoveryGate::hook(gate));
            w.autoRecover();
            QVERIFY(w.recoveryBusy());   // (the window is free while the copy is made)
            QVERIFY(w.recoveryCopy().isEmpty());
            w.autoRecover();   // (skipped: one is being made)
            gate->open();
            QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryBusy(), 60000);
            QCOMPARE(int(gate->made), 1);
            QVERIFY(gate->madeOn != nullptr);
            QVERIFY(gate->madeOn != QThread::currentThread());
            const QString copy = w.recoveryCopy();
            QVERIFY(QFileInfo::exists(copy));
            QString err;
            auto kept = deck::importPresentationFile(copy, &err);
            QVERIFY2(kept, qPrintable(err));
            QCOMPARE(int(kept->pages.size()), int(w.editor()->doc()->pages.size()));
            QCOMPARE(kept->props.title, QStringLiteral("Kept in the background"));
            w.editor()->markSaved();
        }
        recovery::setRoot(QString());
    }

    // A save while a copy is being made leaves no copy: the one being made is never written. The same when the window is closed (deleted) meanwhile.
    void aSaveWhileACopyIsBeingMadeLeavesNoCopy()
    {
        QTemporaryDir root, dir;
        QVERIFY(root.isValid() && dir.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        auto none = [&] {
            QDirIterator left(root.path(), {QStringLiteral("*.pptx"), QStringLiteral("*.json")}, QDir::Files, QDirIterator::Subdirectories);
            return !left.hasNext();
        };
        {
            auto gate = std::make_shared<RecoveryGate>();
            const auto letGo = qScopeGuard([gate] { gate->open(); });
            DeckWindow w;
            w.newSlide();
            w.setRecoveryHook(RecoveryGate::hook(gate));
            w.autoRecover();
            QVERIFY(w.recoveryBusy());
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.pptx"))));
            QVERIFY(!w.recoveryBusy());
            gate->open();
            recovery::AsyncWriter::waitForAll();
            QCoreApplication::processEvents();
            QVERIFY(w.recoveryCopy().isEmpty());
            QVERIFY(none());
        }
        {
            auto gate = std::make_shared<RecoveryGate>();
            const auto letGo = qScopeGuard([gate] { gate->open(); });
            auto *w = new DeckWindow;
            w->newSlide();
            w->setRecoveryHook(RecoveryGate::hook(gate));
            w->autoRecover();
            QVERIFY(w->recoveryBusy());
            delete w;
            gate->open();
            recovery::AsyncWriter::waitForAll();
            QCoreApplication::processEvents();
            QVERIFY(none());
        }
        recovery::setRoot(QString());
    }

    // The other order: the copy is written, and the window has not yet heard of it when the work is saved. The written copy goes.
    void aSaveAfterACopyIsWrittenRemovesItBeforeItIsReported()
    {
        QTemporaryDir root, dir;
        QVERIFY(root.isValid() && dir.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        {
            DeckWindow w;
            w.newSlide();
            w.autoRecover();
            // (waiting without running the event loop: the window is not told)
            QElapsedTimer waited;
            waited.start();
            bool written = false;
            while (!written && waited.elapsed() < 60000) {
                QDirIterator it(root.path(), {QStringLiteral("*.pptx")}, QDir::Files, QDirIterator::Subdirectories);
                written = it.hasNext();
                if (!written) QThread::msleep(2);
            }
            QVERIFY(written);
            QVERIFY(w.recoveryBusy());
            QVERIFY(w.saveTo(dir.filePath(QStringLiteral("a.pptx"))));
            recovery::AsyncWriter::waitForAll();
            QCoreApplication::processEvents();
            QDirIterator left(root.path(), {QStringLiteral("*.pptx"), QStringLiteral("*.json")}, QDir::Files, QDirIterator::Subdirectories);
            QVERIFY(!left.hasNext());
            QVERIFY(w.recoveryCopy().isEmpty());
        }
        recovery::setRoot(QString());
    }

    // What another thread makes the file from is the presentation as it was when the snapshot was taken, pictures and all: the same bytes the window itself would save.
    void aSnapshotSavesAsTheSameBytesOnAnotherThread()
    {
        DeckWindow w;
        w.newSlide();
        Document *d = w.editor()->doc();
        w.editor()->change(QStringLiteral("picture"), [&] {
            auto picture = std::make_shared<PictureItem>();
            picture->imageId = d->addImage(tinyPng(), QStringLiteral("png"));
            picture->rect = QRectF(10, 10, 100, 100);
            picture->imgRect = QRectF(0, 0, 100, 100);
            d->pages[1]->items.push_back(picture);
            d->props.title = QStringLiteral("Snapshot");
        });
        const deck::ExportSnapshot snap = deck::snapshotForExport(*d);
        const QByteArray expected = deck::exportPresentation(*d);
        QVERIFY(!expected.isEmpty());
        // The window goes on being edited while the thread works from the snapshot.
        w.editor()->change(QStringLiteral("later"), [&] { d->props.title = QStringLiteral("Edited after"); });
        QByteArray made;
        QThread *thread = QThread::create([&] { made = deck::exportSnapshot(snap); });
        thread->start();
        QVERIFY(thread->wait(60000));
        delete thread;
        QVERIFY(made == expected);
    }

    // The snapshot has pictures of its own: the decoded picture the window keeps (written to as it draws) is not shared with the thread.
    void aSnapshotHoldsItsOwnPictureCaches()
    {
        auto d = deck::newPresentation();
        const QString id = d->addImage(tinyPng(), QStringLiteral("png"));
        QVERIFY(!d->image(id).isNull());   // (decoded: the window's copy holds it now)
        const Document::Snapshot snap = d->snapshot();
        QVERIFY(snap.images.contains(id));
        QVERIFY(snap.images.value(id).cache.isNull());
        QCOMPARE(snap.images.value(id).bytes, d->images.value(id).bytes);
        QVERIFY(!d->images.value(id).cache.isNull());
    }

    // A copy made in the background never runs the text layout's or the renderer's caches (nothing locks them) off the window's thread: the little picture of the first slide is
    // drawn where the snapshot is taken. A deck with text, a picture, Text Art, and a chart.
    void aBackgroundCopyStaysOutOfTheGuiOnlyCaches()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        {
            QString err;
            auto doc = deck::importPresentation(pack(chartPptx()), &err);
            QVERIFY2(doc, qPrintable(err));
            auto art = std::make_shared<TextArtItem>();
            art->text = QStringLiteral("Art");
            art->rect = QRectF(300, 200, 240, 60);
            doc->pages[0]->items.push_back(art);
            DeckWindow w;
            w.editor()->setDocument(std::move(doc));
            w.editor()->markUnsaved();
            w.show();
            jp::threadcheck::reset();
            jp::threadcheck::watch(true);
            const auto unwatch = qScopeGuard([] { jp::threadcheck::watch(false); });
            w.autoRecover();
            QTRY_VERIFY_WITH_TIMEOUT(!w.recoveryCopy().isEmpty(), 60000);
            QVERIFY(!w.recoveryBusy());
            QCOMPARE(jp::threadcheck::offThreadCalls(), 0);
            w.editor()->markSaved();
        }
        recovery::setRoot(QString());
    }

    // A copy that was cancelled is told so between its steps (the thread stops early), and nothing is written.
    void aCancelledCopyIsToldToStop()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".pptx"));
        {
            auto gate = std::make_shared<RecoveryGate>();
            const auto letGo = qScopeGuard([gate] { gate->open(); });
            auto toldToStop = std::make_shared<std::atomic<bool>>(false);
            recovery::AsyncWriter writer;
            const QString copy = recovery::copyPath(QString(), QStringLiteral("T"), 1);
            QVERIFY(writer.start(
                [gate, toldToStop](QString *, const std::function<bool()> &cancelled) {
                    RecoveryGate::hook(gate)();
                    *toldToStop = cancelled();
                    return QByteArray("bytes");
                },
                copy, QString(), QStringLiteral("T"), [](bool, const QString &, const QString &) {}));
            QVERIFY(writer.busy());
            QTRY_COMPARE(int(gate->made), 1);   // (the thread is in its work)
            writer.cancel();
            QVERIFY(!writer.busy());
            gate->open();
            recovery::AsyncWriter::waitForAll();
            QVERIFY(*toldToStop);
            QVERIFY(!QFileInfo::exists(copy));
        }
        recovery::setRoot(QString());
    }
    // The window has the command search box, in the ribbon's top row, and its extra words name only what the app has.
    void theCommandSearchBoxIsInTheWindow()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(deck);   // (JeffDeck's ribbon and the command search's words)
        DeckWindow w;
        w.resize(1000, 700);
        w.show();
        const QString problem = jptest::commandSearchProblem(w, QStringLiteral(":/deck/cmdsearch.json"), QStringLiteral("page size"), QStringLiteral("Slide Size"));
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
        jptest::saveCommandSearchPicture(w, QStringLiteral("jeffdeck"), QStringLiteral("page size"));
    }
};

JP_TEST_CLASS(DeckFileTests)
#include "tst_deck_file.moc"
