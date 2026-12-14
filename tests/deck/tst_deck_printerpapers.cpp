// JeffDeck: the paper sizes of the selected printer in the Slide Size menu and in the Slide Size box, and a presentation set to one keeping its size through the files the program saves.
// The printer is a fake one (tests/printerpapersfake.h): the computer's own printers never take part.
#include "deckhelpers.h"
#include "../printerpapersfake.h"
#include "../testrunner.h"
#include "../withdialog.h"
#include "app/printerpapers.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QApplication>
#include <QAbstractItemView>
#include <QMenu>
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
        Q_EMIT m->aboutToShow();
        const int plain = int(m->actions().size());
        QVERIFY(!printerAction(m, QString()));
        QCOMPARE(plain, int(deck::slideSizePresets().size()) + 1 + 2);   // the presets, a separator, Custom Slide Size and Set as Default
        jptest::FakePaperSource none;
        jp::ScopedPrinterPaperSource scope2(&none);
        Q_EMIT m->aboutToShow();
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
        Q_EMIT m->aboutToShow();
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
        Q_EMIT m->aboutToShow();
        QCOMPARE(int(m->actions().size()), presets + 1 + 1 + 1 + 2);
        fake.list.clear();
        Q_EMIT m->aboutToShow();
        QCOMPARE(int(m->actions().size()), presets + 1 + 2);
    }

    void aPrintersSizeIsDrawnInTheMenu()
    {
        jptest::FakePaperSource fake;
        jp::ScopedPrinterPaperSource scope(&fake);
        DeckWindow w;
        QMenu *m = sizeMenu(w);
        QVERIFY(m);
        Q_EMIT m->aboutToShow();
        m->adjustSize();
        const QImage plain = m->grab().toImage();
        fake.list = jptest::mixedSizes();
        Q_EMIT m->aboutToShow();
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
        Q_EMIT m->aboutToShow();
        const QSizeF was = w.editor()->doc()->pageSize();
        AnswerAsk answer;
        needAction(m, QStringLiteral("Photo 4 x 6 in ("))->trigger();
        // (a slide is wider than it is high: the printer's upright size is turned)
        QTRY_COMPARE(w.editor()->doc()->pageSize(), QSizeF(432, 288));
        Q_EMIT m->aboutToShow();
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
            auto *preset = dlg->findChild<QComboBox *>(QStringLiteral("slideSizePreset"));
            QCOMPARE(preset->count(), int(deck::slideSizePresets().size()) + 1);
            QCOMPARE(preset->currentText(), QStringLiteral("Custom"));
        }, false);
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
            Q_EMIT m->aboutToShow();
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
                QCOMPARE(v.editor()->doc()->pageSize(), want);
                // and the box shows it as a size of its own, with its numbers
                withDialog([&] { v.act("design.sizeCustom")->trigger(); }, QStringLiteral("slideSizeDialog"), [&](QDialog *dlg) {
                    QCOMPARE(dlg->findChild<QComboBox *>(QStringLiteral("slideSizePreset"))->currentText(), QStringLiteral("Custom"));
                    QVERIFY(std::abs(dlg->findChild<QDoubleSpinBox *>(QStringLiteral("slideWidth"))->value() * 72 - want.width()) < 0.05);
                }, false);
            }
        }
    }
};

JP_TEST_CLASS(DeckPrinterPaperTests)
#include "tst_deck_printerpapers.moc"
