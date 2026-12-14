// JeffPub: the paper sizes of the selected printer in the Size menu and in Page Setup, and a publication set to one keeping its size through the files the program saves.
// The printer is a fake one (tests/printerpapersfake.h): the computer's own printers never take part.
#include "pubhelpers.h"
#include "../printerpapersfake.h"
#include "../testrunner.h"
#include "../withdialog.h"
#include "app/dialogs.h"
#include "app/lossywarning.h"
#include "app/mainwindow.h"
#include "app/printerpapers.h"
#include "app/ribbon.h"

#include <QComboBox>
#include <QApplication>
#include <QAbstractItemView>
#include <QMenu>
#include <QScopeGuard>
#include <QTemporaryDir>

using namespace jp;

namespace {

// Every menu the program has made (the ribbon makes its menus with their buttons: a window is told apart by the actions it holds).
QList<QMenu *> allMenus()
{
    QList<QMenu *> out;
    for (QWidget *w : QApplication::allWidgets())
        if (auto *m = qobject_cast<QMenu *>(w)) out << m;
    return out;
}

QMenu *sizeMenu(MainWindow &w)
{
    // (the Size menu is made again each time the printer answers, and when it is about to show: the one that has Create New Page Size is the one. No other menu is asked to show: the ribbon's
    // collapsed groups open pop-ups when theirs is)
    QAction *newSize = w.act(QStringLiteral("pd.newPageSize"));
    w.ribbon()->buildAllTabs();   // (the other tabs of the ribbon are made when first shown)
    jp::askPrinterPapers();
    if (!QTest::qWaitFor([] { return jp::printerPapersSettled(); }, 30000)) return nullptr;
    for (QMenu *m : allMenus())
        if (m->actions().contains(newSize)) return m;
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

QStringList texts(const QMenu &m)
{
    QStringList out;
    for (const QAction *a : m.actions()) out << (a->isSeparator() ? QStringLiteral("-") : a->text());
    return out;
}

} // namespace

class PubPrinterPaperTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void withNoPrinterTheSizeMenuIsExactlyAsItWas()
    {
        jptest::FakePaperSource none;
        none.printer.clear();
        none.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&none);
        MainWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        const QStringList plain = texts(*m);
        QVERIFY(!printerAction(m, QString()));
        // a printer that reports nothing: the same
        jptest::FakePaperSource empty;
        jp::ScopedPrinterPaperSource scope2(&empty);
        SHOW_MENU(m);
        QCOMPARE(texts(*m), plain);
    }

    void thePrintersOwnSizesComeBelowThePresetsAfterASeparatorAndFollowThePrinter()
    {
        jptest::FakePaperSource none;
        jp::ScopedPrinterPaperSource scope0(&none);
        MainWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        const QStringList plain = texts(*m);
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        SHOW_MENU(m);
        const QStringList shown = texts(*m);
        // (a 4 x 6 inch size is one of the presets: only the other two are the printer's own)
        QCOMPARE(shown.size(), plain.size() + 1 + 2);   // a separator and the three sizes: the separator before Create New Page Size is the one that was
        QStringList printers;
        for (const QAction *a : m->actions())
            if (a->objectName() == QLatin1String("printerPaper")) printers << a->text();
        QCOMPARE(printers.size(), 2);
        QVERIFY(printers[0].startsWith(QStringLiteral("Label 2 x 4 in (")));
        QVERIFY(printers[1].startsWith(QStringLiteral("Wide 20 x 22 in (")));
        QVERIFY(!printerAction(m, QStringLiteral("Photo")));
        const int first = int(m->actions().indexOf(printerAction(m, QStringLiteral("Label"))));
        QVERIFY(m->actions()[first - 1]->isSeparator());
        QVERIFY(m->actions()[first + 2]->isSeparator());
        QCOMPARE(m->actions()[first + 3], w.act(QStringLiteral("pd.newPageSize")));
        QVERIFY(!printerAction(m, QStringLiteral("Printer letter")));
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};
        SHOW_MENU(m);
        QCOMPARE(texts(*m).size(), plain.size() + 1 + 1);
        fake.list.clear();
        SHOW_MENU(m);
        QCOMPARE(texts(*m), plain);
    }

    void aPrintersSizeIsDrawnInTheMenu()
    {
        jptest::FakePaperSource fake;
        jp::ScopedPrinterPaperSource scope(&fake);
        MainWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        // (the menu has more than a screen holds: it is opened and moved to its end, where the printer's sizes are, and what is drawn there is looked at)
        auto atTheEnd = [&] {
            m->setActiveAction(m->actions().constLast());
            const QImage image = m->grab().toImage();
            shotOf(m, QStringLiteral("pub-size-menu"));
            m->hide();
            return image;
        };
        m->popup(QPoint(5, 5));
        QTRY_VERIFY(m->isVisible());
        const QImage plain = atTheEnd();
        fake.list = jptest::mixedSizes();
        jp::askPrinterPapers();
        SETTLE_PRINTERS();
        m->popup(QPoint(5, 5));
        QTRY_VERIFY(m->isVisible());
        const QImage with = atTheEnd();
        QVERIFY(!plain.isNull() && !with.isNull());
        QVERIFY(with != plain);   // (the end of the menu shows the printer's sizes where it showed other rows)
    }

    void choosingOneSetsThePageToThatSizeExactlyAsOneStepThatUndoes()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        MainWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        const QSizeF was = w.editor()->doc()->setup.size;
        needAction(m, QStringLiteral("Label 2 x 4 in ("))->trigger();
        const QSizeF now = w.editor()->doc()->setup.size;
        // (the page keeps the way it is turned: a portrait page gets the upright size)
        QCOMPARE(now, was.width() > was.height() ? QSizeF(288, 144) : QSizeF(144, 288));
        SHOW_MENU(m);
        QVERIFY(needAction(m, QStringLiteral("Label 2 x 4 in ("))->isChecked());
        QVERIFY(!needAction(m, QStringLiteral("Wide"))->isChecked());
        w.editor()->undo();
        QCOMPARE(w.editor()->doc()->setup.size, was);
    }

    void pageSetupListsThemBelowTheOthersAndChoosingOneFillsTheSides()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        MainWindow w;
        const QSizeF was = w.editor()->doc()->setup.size;
        withDialog([&] { pageSetupDialog(&w, w.editor()); }, QString(), [&](QDialog *d) {
            SETTLE_PRINTERS();
            QComboBox *preset = nullptr;
            for (QComboBox *c : d->findChildren<QComboBox *>())
                if (c->findText(QStringLiteral("Custom")) == 0 && c->count() > 3) preset = c;
            QVERIFY(preset);
            int label = -1;
            for (int i = 0; i < preset->count(); ++i)
                if (preset->itemText(i).startsWith(QStringLiteral("Label 2 x 4 in ("))) label = i;
            QVERIFY(label > 0);
            QCOMPARE(preset->itemText(label - 1), QString());   // (the separator)
            QCOMPARE(preset->count(), label + 2);                 // (the three sizes are the last)
            shotOf(d, QStringLiteral("pub-page-setup-printer-sizes"));
            shotOfList(preset, QStringLiteral("pub-page-size-list"));
            preset->setCurrentIndex(label);
        });
        const QSizeF now = w.editor()->doc()->setup.size;
        QCOMPARE(now, was.width() > was.height() ? QSizeF(288, 144) : QSizeF(144, 288));
        QCOMPARE(w.editor()->doc()->setup.sizeName, QStringLiteral("Custom"));
    }

    void thePageSizeMenuAndPageSetupAreMadeAndUsableWhileThePrinterHasNotAnswered()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        fake.hold();
        jp::ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });   // (before the scope waits for the question that is asked)
        MainWindow w;
        // Page Setup, built while the printer has not answered: usable, and the sizes come in when it does
        withDialog([&] { pageSetupDialog(&w, w.editor()); }, QString(), [&](QDialog *d) {
            QComboBox *preset = nullptr;
            for (QComboBox *c : d->findChildren<QComboBox *>())
                if (c->findText(QStringLiteral("Custom")) == 0 && c->count() > 3) preset = c;
            QVERIFY(preset);
            const int plain = preset->count();
            preset->setCurrentIndex(1);   // (the box is in use meanwhile)
            QTRY_VERIFY(fake.waiting() > 0);   // (the question is being asked, on a thread of its own)
            fake.release();
            SETTLE_PRINTERS();
            QCOMPARE(preset->count(), plain + 3);   // (a separator and the two sizes Pub has no preset for: made when the answer came)
            QCOMPARE(preset->currentIndex(), 1);
        });
        // the Size menu keeps the last answer while the next one is on its way, and is made again when it comes
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        const QStringList known = texts(*m);
        QVERIFY(printerAction(m, QStringLiteral("Label")));
        fake.hold();
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};
        Q_EMIT m->aboutToShow();   // (comes back at once)
        QCOMPARE(texts(*m), known);
        QTRY_VERIFY(fake.waiting() > 0);
        fake.release();
        SETTLE_PRINTERS();
        QVERIFY(printerAction(m, QStringLiteral("Postcard (")));
        QVERIFY(!printerAction(m, QStringLiteral("Label")));
    }

    void theChoiceOfPrinterOnThePrintPageChangesTheSizeList()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        fake.byPrinter.insert(QStringLiteral("Another printer"), {{QStringLiteral("Postcard"), QSizeF(288, 420)}});
        jp::ScopedPrinterPaperSource scope(&fake);
        MainWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        QVERIFY(printerAction(m, QStringLiteral("Label")));
        w.showBackstage(QStringLiteral("print"));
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

    void aPublicationSetToAPrintersSizeKeepsItInEveryKindOfFileAndOpensTheSameWithNoPrinter()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jptest::FakePaperSource fake;
        fake.list = {{QStringLiteral("Odd photo"), QSizeF(301.25, 451.75)}, {QStringLiteral("Wide roll"), QSizeF(2592, 3600)}};
        jp::ScopedPrinterPaperSource scope(&fake);
        setLossyStandIn([](const LossyAsk &, bool *) { return LossyChoice::SaveAnyway; });
        const auto reset = qScopeGuard([] { setLossyStandIn({}); });
        MainWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        for (const char *name : {"Odd photo (", "Wide roll ("}) {
            SHOW_MENU(m);
            {
                QAction *chosen = printerAction(m, QString::fromLatin1(name));
                QVERIFY(chosen);
                chosen->trigger();
            }
            const QSizeF want = w.editor()->doc()->setup.size;
            QVERIFY(want == QSizeF(301.25, 451.75) || want == QSizeF(451.75, 301.25) || want == QSizeF(2592, 3600) || want == QSizeF(3600, 2592));
            for (const QString &ending : {QStringLiteral("jpub"), QStringLiteral("pub")}) {
                const QString path = dir.filePath(QStringLiteral("size%1.").arg(int(want.width())) + ending);
                QVERIFY2(w.saveTo(path, true), qPrintable(ending));
                // (the machine that opens it has no printer)
                jptest::FakePaperSource nothing;
                nothing.printer.clear();
                jp::ScopedPrinterPaperSource none(&nothing);
                MainWindow v;
                QVERIFY2(v.openFile(path), qPrintable(ending));
                QCOMPARE(v.editor()->doc()->setup.size, want);
                QVERIFY2(v.editor()->doc()->setup.sheet == want || v.editor()->doc()->setup.sheet.width() >= want.width(), qPrintable(ending));
            }
        }
    }
};

JP_TEST_CLASS(PubPrinterPaperTests)
#include "tst_pub_printerpapers.moc"
