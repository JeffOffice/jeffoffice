// JeffDeck: the paper sizes of the selected printer in the Slide Size menu and in the Slide Size box, and a presentation set to one keeping its size through the files the program saves.
// The printer is a fake one (tests/printerpapersfake.h): the computer's own printers never take part.
#include "deckhelpers.h"
#include "../printerpapersfake.h"
#include "../testrunner.h"
#include "../withdialog.h"
#include "app/printerpapers.h"
#include "app/settings.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QApplication>
#include <QAbstractItemView>
#include <QMenu>
#include <QScopeGuard>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTimer>

namespace {

// Every menu the program has made (the ribbon makes its menus with their buttons: a window is told apart by the actions it holds).
QList<QMenu *> allMenus()
{
    QList<QMenu *> out;
    for (QWidget *w : QApplication::allWidgets())
        if (auto *m = qobject_cast<QMenu *>(w)) out << m;
    return out;
}

QMenu *sizeMenu(DeckWindow &w)
{
    QAction *standard = w.act("design.sizeStandard");
    w.ribbon()->buildAllTabs();   // (the other tabs of the ribbon are made when first shown)
    for (QMenu *m : allMenus())
        if (m->actions().contains(standard)) return m;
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

// Answers "Scale your content?" with Keep Size while it lives.
struct AnswerAsk {
    QTimer ask;
    AnswerAsk()
    {
        ask.setInterval(20);
        QObject::connect(&ask, &QTimer::timeout, [] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                for (QAbstractButton *b : box->buttons())
                    if (b->text() == QLatin1String("Keep Size")) b->click();
        });
        ask.start();
    }
};

} // namespace

class DeckPrinterPaperTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    void withNoPrinterTheSlideSizeMenuIsExactlyTheOneItWas()
    {
        jptest::FakePaperSource fake;
        fake.printer.clear();
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        const int plain = int(m->actions().size());
        QVERIFY(!printerAction(m, QString()));
        QCOMPARE(plain, int(deck::slideSizePresets().size()) + 1 + 2);   // the presets, a separator, Custom Slide Size and Set as Default
        jptest::FakePaperSource none;
        jp::ScopedPrinterPaperSource scope2(&none);
        SHOW_MENU(m);
        QCOMPARE(int(m->actions().size()), plain);
    }

    void thePrintersOwnSizesComeBelowThePresetsAfterASeparatorAndFollowThePrinter()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        const int presets = int(deck::slideSizePresets().size());
        QCOMPARE(int(m->actions().size()), presets + 1 + 3 + 1 + 2);
        QVERIFY(m->actions()[presets]->isSeparator());
        QVERIFY(m->actions()[presets + 1]->text().startsWith(QStringLiteral("Label 2 x 4 in (")));
        QVERIFY(m->actions()[presets + 2]->text().startsWith(QStringLiteral("Photo 4 x 6 in (")));
        QVERIFY(m->actions()[presets + 3]->text().startsWith(QStringLiteral("Wide 20 x 22 in (")));
        QVERIFY(m->actions()[presets + 4]->isSeparator());
        QCOMPARE(m->actions()[presets + 5], w.act("design.sizeCustom"));
        QVERIFY(!printerAction(m, QStringLiteral("Printer letter")));
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};
        SHOW_MENU(m);
        QCOMPARE(int(m->actions().size()), presets + 1 + 1 + 1 + 2);
        fake.list.clear();
        SHOW_MENU(m);
        QCOMPARE(int(m->actions().size()), presets + 1 + 2);
    }

    void aPrintersSizeIsDrawnInTheMenu()
    {
        jptest::FakePaperSource fake;
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        m->adjustSize();
        const QImage plain = m->grab().toImage();
        fake.list = jptest::mixedSizes();
        SHOW_MENU(m);
        m->adjustSize();
        const QImage with = m->grab().toImage();
        shotOf(m, QStringLiteral("deck-size-menu"));
        QVERIFY2(with.height() > plain.height() + 2 * 20, qPrintable(QStringLiteral("%1 and %2").arg(plain.height()).arg(with.height())));
    }

    void choosingOneSetsTheSlidesToThatSizeExactlyAsOneStepThatUndoes()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        const QSizeF was = w.editor()->doc()->pageSize();
        AnswerAsk answer;
        needAction(m, QStringLiteral("Photo 4 x 6 in ("))->trigger();
        // (a slide is wider than it is high: the printer's upright size is turned)
        QTRY_COMPARE(w.editor()->doc()->pageSize(), QSizeF(432, 288));
        SHOW_MENU(m);
        QVERIFY(needAction(m, QStringLiteral("Photo 4 x 6 in ("))->isChecked());
        QVERIFY(!needAction(m, QStringLiteral("Label"))->isChecked());
        w.editor()->undo();
        QCOMPARE(w.editor()->doc()->pageSize(), was);
    }

    void theSlideSizeBoxListsThemBeforeCustomAndChoosingOneGivesItsExactSize()
    {
        jptest::FakePaperSource fake;
        fake.list = {{QStringLiteral("Odd photo"), QSizeF(288.25, 431.75)}, {QStringLiteral("Label 2 x 4 in"), QSizeF(144, 288)}};
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        AnswerAsk answer;
        QStringList listed;
        withDialog([&] { w.act("design.sizeCustom")->trigger(); }, QStringLiteral("slideSizeDialog"), [&](QDialog *dlg) {
            SETTLE_PRINTERS();
            auto *preset = dlg->findChild<QComboBox *>(QStringLiteral("slideSizePreset"));
            QVERIFY(preset);
            for (int i = 0; i < preset->count(); ++i) listed << preset->itemText(i);
            const int presets = int(deck::slideSizePresets().size());
            QCOMPARE(listed.size(), presets + 1 + 2 + 1 + 1);   // the presets, a separator, the two sizes, a separator, Custom
            QCOMPARE(listed[presets], QString());
            QCOMPARE(listed[presets + 3], QString());
            QCOMPARE(listed.last(), QStringLiteral("Custom"));
            shotOf(dlg, QStringLiteral("deck-slide-size-printer-sizes"));
            shotOfList(preset, QStringLiteral("deck-slide-size-list"));
            preset->setCurrentIndex(presets + 1);   // (Odd photo)
        });
        QTRY_COMPARE(w.editor()->doc()->pageSize(), QSizeF(431.75, 288.25));
        // with no printer the box has no such entries
        jptest::FakePaperSource none;
        none.printer.clear();
        jp::ScopedPrinterPaperSource scope2(&none);
        withDialog([&] { w.act("design.sizeCustom")->trigger(); }, QStringLiteral("slideSizeDialog"), [&](QDialog *dlg) {
            SETTLE_PRINTERS();
            auto *preset = dlg->findChild<QComboBox *>(QStringLiteral("slideSizePreset"));
            QCOMPARE(preset->count(), int(deck::slideSizePresets().size()) + 1);
            QCOMPARE(preset->currentText(), QStringLiteral("Custom"));
        }, false);
    }

    void theSlideSizeMenuAndBoxAreMadeAndUsableWhileThePrinterHasNotAnswered()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        fake.hold();
        jp::ScopedPrinterPaperSource scope(&fake);
        auto letGo = qScopeGuard([&] { fake.release(); });   // (before the scope waits for the question that is asked)
        DeckWindow w;
        AnswerAsk answer;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        Q_EMIT m->aboutToShow();   // (comes back at once: nothing waits for the printer)
        QVERIFY(!printerAction(m, QString()));
        withDialog([&] { w.act("design.sizeCustom")->trigger(); }, QStringLiteral("slideSizeDialog"), [&](QDialog *dlg) {
            auto *preset = dlg->findChild<QComboBox *>(QStringLiteral("slideSizePreset"));
            QVERIFY(preset);
            const int plain = preset->count();
            QCOMPARE(plain, int(deck::slideSizePresets().size()) + 1);
            preset->setCurrentIndex(1);   // (the box is in use meanwhile)
            QTRY_VERIFY(fake.waiting() > 0);   // (the question is being asked, on a thread of its own)
            fake.release();
            SETTLE_PRINTERS();
            QCOMPARE(preset->count(), plain + 5);   // (a separator, the three sizes, a separator: made when the answer came)
            QCOMPARE(preset->itemText(preset->count() - 1), QStringLiteral("Custom"));
            QCOMPARE(preset->currentIndex(), 1);
        }, false);
    }

    void theChoiceOfPrinterOnThePrintPageChangesTheSizeList()
    {
        jptest::FakePaperSource fake;
        fake.list = jptest::mixedSizes();
        fake.byPrinter.insert(QStringLiteral("Another printer"), {{QStringLiteral("Postcard"), QSizeF(288, 420)}});
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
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

    void aPortraitPresentationKeepsTheCheckMarkAndTakesAPrintersSizeAsALandscapeSlideThatUndoes()
    {
        jptest::FakePaperSource fake;
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}, {QStringLiteral("Label 2 x 4 in"), QSizeF(144, 288)}};
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        AnswerAsk answer;
        deck::setSlideSize(*w.editor()->doc(), QSizeF(288, 420));   // (a slide that is higher than wide)
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        QVERIFY(needAction(m, QStringLiteral("Postcard ("))->isChecked());   // (the same paper, turned)
        QVERIFY(!needAction(m, QStringLiteral("Label"))->isChecked());
        needAction(m, QStringLiteral("Label"))->trigger();
        QTRY_COMPARE(w.editor()->doc()->pageSize(), QSizeF(288, 144));   // (as a slide: wider than high)
        w.editor()->undo();
        QCOMPARE(w.editor()->doc()->pageSize(), QSizeF(288, 420));
        SHOW_MENU(m);
        QVERIFY(needAction(m, QStringLiteral("Postcard ("))->isChecked());
    }

    void aPrintersSizeIsLabeledWithTheNumbersItIsAppliedAsInTheMenuAndInTheBox()
    {
        jptest::FakePaperSource fake;
        fake.list = {{QStringLiteral("Postcard"), QSizeF(288, 420)}};   // (upright: a slide is wider than high, so it is applied as 420 x 288)
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        AnswerAsk answer;
        const Settings &st = Settings::get();
        auto label = [&](const QSizeF &applied) { return QStringLiteral("Postcard (%1 × %2)").arg(st.format(applied.width(), 2), st.format(applied.height(), 2)); };
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        SHOW_MENU(m);
        QAction *entry = needAction(m, QStringLiteral("Postcard ("));
        entry->trigger();
        const QSizeF applied = w.editor()->doc()->pageSize();
        QTRY_COMPARE(applied, QSizeF(420, 288));
        QCOMPARE(entry->text(), label(applied));   // (the label and what was applied, together)
        withDialog([&] { w.act("design.sizeCustom")->trigger(); }, QStringLiteral("slideSizeDialog"), [&](QDialog *dlg) {
            SETTLE_PRINTERS();
            auto *preset = dlg->findChild<QComboBox *>(QStringLiteral("slideSizePreset"));
            QVERIFY(preset);
            const int at = preset->findText(QStringLiteral("Postcard ("), Qt::MatchStartsWith);
            QVERIFY(at > 0);
            preset->setCurrentIndex(at);
            const QSizeF shown(dlg->findChild<QDoubleSpinBox *>(QStringLiteral("slideWidth"))->value() * 72, dlg->findChild<QDoubleSpinBox *>(QStringLiteral("slideHeight"))->value() * 72);
            QVERIFY(std::abs(shown.width() - applied.width()) < 0.05 && std::abs(shown.height() - applied.height()) < 0.05);
            QCOMPARE(preset->itemText(at), label(applied));
        }, false);
    }

    void anOpenDocumentPresentationReadsAndSavesItsSizeAsItIsWrittenWithNothingRoundedOnRead()
    {
        // sizes a file may hold that are a hair away from a quarter point (959.7543 is 0.0043 from 959.75; 793.7503 is 0.0003 from 793.75)
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jptest::FakePaperSource none;
        none.printer.clear();
        jp::ScopedPrinterPaperSource scope(&none);
        AnswerAsk answer;
        for (const QSizeF &held : {QSizeF(959.7543, 540.0), QSizeF(793.7503, 595.2499)}) {
            const QString first = dir.filePath(QStringLiteral("held%1.odp").arg(int(held.width())));
            {
                DeckWindow w;
                deck::setSlideSize(*w.editor()->doc(), held);
                QVERIFY(w.saveTo(first));
            }
            DeckWindow v;
            QVERIFY(v.openFile(first));
            const QSizeF read = v.editor()->doc()->pageSize();
            // (the file holds centimeters to four decimals: within 0.0015 point of what was set; a size pulled to the quarter point would be 0.0043 away)
            QVERIFY2(std::abs(read.width() - held.width()) < 0.0015 && std::abs(read.height() - held.height()) < 0.0015, qPrintable(QStringLiteral("%1 x %2").arg(read.width(), 0, 'f', 4).arg(read.height(), 0, 'f', 4)));
            // saved again and read again, it is the same size to the last digit
            const QString second = dir.filePath(QStringLiteral("again%1.odp").arg(int(held.width())));
            QVERIFY(v.saveTo(second));
            DeckWindow x;
            QVERIFY(x.openFile(second));
            QCOMPARE(x.editor()->doc()->pageSize(), read);
        }
    }

    void aPresentationSetToAPrintersSizeKeepsItInEveryKindOfFileAndOpensTheSameWithNoPrinter()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jptest::FakePaperSource fake;
        fake.list = {{QStringLiteral("Odd photo"), QSizeF(288.25, 431.75)}, {QStringLiteral("Wide roll"), QSizeF(2592, 3600)}};
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        AnswerAsk answer;
        for (const QSizeF &upright : {QSizeF(288.25, 431.75), QSizeF(2592, 3600)}) {
            const QSizeF want(upright.height(), upright.width());   // (as a slide: wider than high)
            SHOW_MENU(m);
            needAction(m, upright.width() == 2592 ? QStringLiteral("Wide roll (") : QStringLiteral("Odd photo ("))->trigger();
            QTRY_COMPARE(w.editor()->doc()->pageSize(), want);
            for (const QString &ending : {QStringLiteral("pptx"), QStringLiteral("pptm"), QStringLiteral("potx"), QStringLiteral("potm"), QStringLiteral("ppsx"), QStringLiteral("ppsm"), QStringLiteral("odp"),
                                          QStringLiteral("otp")}) {
                const QString path = dir.filePath(QStringLiteral("size%1.").arg(int(want.width())) + ending);
                QVERIFY2(w.saveTo(path), qPrintable(ending));
                // (the machine that opens it has no printer)
                jptest::FakePaperSource nothing;
                nothing.printer.clear();
                jp::ScopedPrinterPaperSource none(&nothing);
                DeckWindow v;
                QVERIFY2(v.openFile(path), qPrintable(ending));
                // (the OpenDocument kinds write centimeters to four decimals and nothing is rounded when one is read: within 0.002 point)
                const QSizeF got = v.editor()->doc()->pageSize();
                if (ending == QLatin1String("odp") || ending == QLatin1String("otp")) QVERIFY2(std::abs(got.width() - want.width()) < 0.002 && std::abs(got.height() - want.height()) < 0.002, qPrintable(ending));
                else QCOMPARE(got, want);
                // and the box shows it as a size of its own, with its numbers
                withDialog([&] { v.act("design.sizeCustom")->trigger(); }, QStringLiteral("slideSizeDialog"), [&](QDialog *dlg) {
            SETTLE_PRINTERS();
                    QCOMPARE(dlg->findChild<QComboBox *>(QStringLiteral("slideSizePreset"))->currentText(), QStringLiteral("Custom"));
                    QVERIFY(std::abs(dlg->findChild<QDoubleSpinBox *>(QStringLiteral("slideWidth"))->value() * 72 - want.width()) < 0.05);
                }, false);
            }
        }
    }
};

JP_TEST_CLASS(DeckPrinterPaperTests)
#include "tst_deck_printerpapers.moc"
