// JeffWrite: the paper sizes of the selected printer in the Size menu and in Page Setup, and a page set to one keeping its size through every kind of file the program saves.
// The printer is a fake one (tests/printerpapersfake.h): the computer's own printers never take part.
#include "../isolatesettings.h"
#include "../printerpapersfake.h"
#include "../withdialog.h"
#include "app/printerpapers.h"
#include "app/ribbon.h"
#include "app/writedialogs.h"
#include "app/writeinfo.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "app/writewindow.h"
#include "core/pagesetup.h"
#include "core/writedoc.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QApplication>
#include <QAbstractItemView>
#include <QMenu>
#include <QScopeGuard>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QtTest>

using namespace jp;
using namespace jp::write;
using namespace jptest;

// (the program's own resources: the ribbon's file is among them; made outside the unnamed namespace, where the resource's functions are)
static void initWriteResources()
{
    Q_INIT_RESOURCE(resources);
    Q_INIT_RESOURCE(write);
}

namespace {

bool saveInto(WriteWindow &w, const QTemporaryDir &dir, const QString &name)
{
    w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(name); });
    return w.saveAs();
}

struct Quiet {
    Quiet(WriteWindow &w) { w.setNotifier([this](const QString &, const QString &text) { said << text; }); }
    QStringList said;
};

// Every menu the program has made (the ribbon makes its menus with their buttons: a window is told apart by the actions it holds).
QList<QMenu *> allMenus()
{
    QList<QMenu *> out;
    for (QWidget *w : QApplication::allWidgets())
        if (auto *m = qobject_cast<QMenu *>(w)) out << m;
    return out;
}

QMenu *sizeMenu(WriteWindow &w)
{
    QAction *letter = w.act(QStringLiteral("layout.size.letter"));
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

QStringList texts(const QMenu &m)
{
    QStringList out;
    for (const QAction *a : m.actions()) out << (a->isSeparator() ? QStringLiteral("-") : a->text());
    return out;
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

QSizeF paperOf(WriteWindow &w)
{
    const SectionSetup s = pageSetupOf(w.document()->sectionProps(0), false);
    return QSizeF(s.paperWidth, s.paperHeight);
}

class WritePaperTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        initWriteResources();
        setAppInfo(writeAppInfo());
        initCore();
    }
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    void withNoPrinterTheSizeMenuIsExactlyTheStandardOne()
    {
        FakePaperSource fake;
        fake.printer.clear();
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 7 + 1 + 4 + 1 + 1);   // seven sizes, a separator, four envelopes, a separator, More Paper Sizes
        QVERIFY(!printerAction(m, QString()));
        QCOMPARE(m->actions().last(), w.act(QStringLiteral("layout.moreSizes")));
        // a printer that reports nothing is the same
        FakePaperSource none;
        ScopedPrinterPaperSource scope2(&none);
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 14);
    }

    void thePrintersOwnSizesComeBelowTheStandardOnesAfterASeparatorAndFollowThePrinter()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        const QStringList shown = texts(*m);
        QCOMPARE(shown.size(), 14 + 3 + 1);
        // (the standard sizes and envelopes as they were, one separator between the envelopes and the printer's, one after)
        QCOMPARE(shown[12], QStringLiteral("-"));
        QVERIFY(shown[13].startsWith(QStringLiteral("Label 2 x 4 in (")));
        QVERIFY(shown[14].startsWith(QStringLiteral("Photo 4 x 6 in (")));
        QVERIFY(shown[15].startsWith(QStringLiteral("Wide 20 x 22 in (")));
        QCOMPARE(shown[16], QStringLiteral("-"));
        QCOMPARE(m->actions().last(), w.act(QStringLiteral("layout.moreSizes")));
        // none of the printer's duplicates of standard sizes is listed
        QVERIFY(!printerAction(m, QStringLiteral("Printer letter")));
        QVERIFY(!printerAction(m, QStringLiteral("Printer A4")));
        // another printer's list
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 14 + 1 + 1);
        QVERIFY(printerAction(m, QStringLiteral("Postcard (")));
        fake.list.clear();
        SHOW_MENU(m);
        QCOMPARE(m->actions().size(), 14);
    }

    void aPrintersSizeIsDrawnInTheMenu()
    {
        FakePaperSource fake;
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        m->adjustSize();
        const QImage plain = m->grab().toImage();
        fake.list = mixedSizes();
        SHOW_MENU(m);
        m->adjustSize();
        const QImage with = m->grab().toImage();
        shotOf(m, QStringLiteral("write-size-menu"));
        // the menu is taller by the three sizes and a separator: what is drawn below the standard sizes is not the same
        QVERIFY2(with.height() > plain.height() + 2 * 20, qPrintable(QStringLiteral("%1 and %2").arg(plain.height()).arg(with.height())));
        QCOMPARE(with.width() >= plain.width(), true);
    }

    void choosingOneSetsTheSectionToThatSizeExactlyAsOneStepThatUndoes()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        Quiet quiet(w);
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        QCOMPARE(paperOf(w), QSizeF(612, 792));
        QAction *photo = printerAction(m, QStringLiteral("Photo 4 x 6 in ("));
        QVERIFY(photo);
        photo->trigger();
        QCOMPARE(paperOf(w), QSizeF(288, 432));
        SHOW_MENU(m);
        QVERIFY(needAction(m, QStringLiteral("Photo 4 x 6 in ("))->isChecked());   // (the menu shows the page is this size)
        QVERIFY(!needAction(m, QStringLiteral("Label"))->isChecked());
        w.document()->undo();
        QCOMPARE(paperOf(w), QSizeF(612, 792));
    }

    void pageSetupListsThemBelowTheStandardSizesAndChoosingOneFillsTheSides()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        Quiet quiet(w);
        WriteDoc *doc = w.document();
        QStringList listed;
        withDialog([doc] { pageSetupDialog(nullptr, doc, 0); }, QStringLiteral("pageSetupDialog"), [&](QDialog *d) {
            SETTLE_PRINTERS();
            auto *size = d->findChild<QComboBox *>(QStringLiteral("paperSize"));
            QVERIFY(size);
            for (int i = 0; i < size->count(); ++i) listed << size->itemText(i);
            QCOMPARE(size->currentText(), QStringLiteral("Letter"));
            int at = -1;
            for (int i = 0; i < size->count(); ++i)
                if (size->itemText(i).startsWith(QStringLiteral("Label 2 x 4 in ("))) at = i;
            QVERIFY(at > 0);
            QCOMPARE(size->itemText(at - 1), QString());   // (the separator)
            QCOMPARE(size->itemText(size->count() - 1), QStringLiteral("Custom size"));
            Q_EMIT size->activated(at);
            QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("paperWidth"))->value(), 144.0);
            QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("paperHeight"))->value(), 288.0);
            d->findChild<QTabWidget *>(QStringLiteral("pageSetupTabs"))->setCurrentIndex(1);
            shotOf(d, QStringLiteral("write-page-setup-printer-sizes"));
            shotOfList(size, QStringLiteral("write-paper-size-list"));
        });
        QCOMPARE(paperOf(w), QSizeF(144, 288));
        QVERIFY(listed.contains(QStringLiteral("Letter")));
        int firstOwn = -1;
        for (int i = 0; i < listed.size() && firstOwn < 0; ++i)
            if (listed[i].startsWith(QStringLiteral("Label 2 x 4 in ("))) firstOwn = i;
        QCOMPARE(listed.indexOf(QStringLiteral("Envelope C5")) + 2, firstOwn);   // (the last standard size, a separator, then the printer's)
    }

    void theSizeMenuAndPageSetupAreMadeAndUsableWhileThePrinterHasNotAnswered()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        fake.hold();
        ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });   // (before the scope waits for the question that is asked)
        WriteWindow w;
        Quiet quiet(w);
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        Q_EMIT m->aboutToShow();   // (comes back at once: nothing waits for the printer)
        QVERIFY(!printerAction(m, QString()));
        w.act(QStringLiteral("layout.size.a4"))->trigger();   // (and the menu is in use meanwhile)
        QVERIFY(paperOf(w) != QSizeF(612, 792));
        WriteDoc *doc = w.document();
        withDialog([doc] { pageSetupDialog(nullptr, doc, 0); }, QStringLiteral("pageSetupDialog"), [&](QDialog *d) {
            auto *size = d->findChild<QComboBox *>(QStringLiteral("paperSize"));
            QVERIFY(size);
            const int plain = size->count();
            QCOMPARE(size->itemText(plain - 1), QStringLiteral("Custom size"));
            size->setCurrentIndex(1);
            Q_EMIT size->activated(1);   // (the dialog is in use meanwhile)
            QTRY_VERIFY(fake.waiting() > 0);   // (the question is being asked, on a thread of its own)
            fake.release();
            SETTLE_PRINTERS();
            QCOMPARE(size->count(), plain + 5);   // (a separator, the three sizes, a separator: made when the answer came, with nobody opening anything)
            QCOMPARE(size->itemText(size->count() - 1), QStringLiteral("Custom size"));
            QCOMPARE(size->currentIndex(), 1);
        });
    }

    void theChoiceOfPrinterOnThePrintPageChangesTheSizeList()
    {
        FakePaperSource fake;
        fake.list = mixedSizes();
        fake.byPrinter.insert(QStringLiteral("Another printer"), {{QStringLiteral("Postcard"), QSizeF(288, 420)}});
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        Quiet quiet(w);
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

    void pageSetupWithNoPrinterIsTheStandardListAndCustomSize()
    {
        FakePaperSource fake;
        fake.printer.clear();
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        WriteDoc *doc = w.document();
        withDialog([doc] { pageSetupDialog(nullptr, doc, 0); }, QStringLiteral("pageSetupDialog"), [&](QDialog *d) {
            SETTLE_PRINTERS();
            auto *size = d->findChild<QComboBox *>(QStringLiteral("paperSize"));
            QCOMPARE(size->count(), 11 + 1);
            QCOMPARE(size->itemText(11), QStringLiteral("Custom size"));
        }, false);
    }

    void aPageSetToAPrintersSizeKeepsItInEveryKindOfFileAndOpensTheSameWithNoPrinter()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FakePaperSource fake;
        fake.list = mixedSizes();
        ScopedPrinterPaperSource scope(&fake);
        WriteWindow w;
        Quiet quiet(w);
        w.setTextFormChooser([](write::TextForm *, const QByteArray *) { return true; });
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        // (a size with a quarter of a point in it, and a size that is wide: both must come back to the bit)
        fake.list = {{QStringLiteral("Odd photo"), QSizeF(288.25, 431.75)}, {QStringLiteral("Wide roll"), QSizeF(1440, 1584)}};
        for (const QSizeF &want : {QSizeF(288.25, 431.75), QSizeF(1440, 1584)}) {
            SHOW_MENU(m);
            QAction *a = printerAction(m, want.width() == 1440 ? QStringLiteral("Wide roll (") : QStringLiteral("Odd photo ("));
            QVERIFY(a);
            a->trigger();
            QCOMPARE(paperOf(w), want);
            for (const QString &ending : {QStringLiteral("docx"), QStringLiteral("docm"), QStringLiteral("dotx"), QStringLiteral("dotm"), QStringLiteral("odt"), QStringLiteral("ott"), QStringLiteral("rtf")}) {
                const QString name = QStringLiteral("size-%1-%2.").arg(int(want.width())).arg(1) + ending;
                QVERIFY2(saveInto(w, dir, name), qPrintable(ending));
                // (the machine that opens it has no printer)
                FakePaperSource nothing;
                nothing.printer.clear();
                ScopedPrinterPaperSource none(&nothing);
                WriteWindow v;
                Quiet quietV(v);
                QVERIFY2(v.openFile(dir.filePath(name)), qPrintable(ending));
                QVERIFY2(paperOf(v) == want, qPrintable(QStringLiteral("%1: %2 x %3").arg(ending).arg(paperOf(v).width()).arg(paperOf(v).height())));
                // and the page setup shows it as a size of its own, with its numbers
                WriteDoc *doc = v.document();
                withDialog([doc] { pageSetupDialog(nullptr, doc, 0); }, QStringLiteral("pageSetupDialog"), [&](QDialog *d) {
            SETTLE_PRINTERS();
                    QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("paperSize"))->currentText(), QStringLiteral("Custom size"));
                    QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("paperWidth"))->value(), want.width());
                    QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("paperHeight"))->value(), want.height());
                }, false);
            }
        }
    }
};

} // namespace

QTEST_MAIN(WritePaperTests)
#include "tst_write_printerpapers.moc"
