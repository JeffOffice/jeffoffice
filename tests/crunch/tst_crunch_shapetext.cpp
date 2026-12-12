// Tests of the text inside a shape or text box in JeffCrunch: what the box's body properties (margins, wrap, autofit, columns) do to the words the sheet shows, and the commands that set them.
#include "../sheet/drawinghelpers.h"
#include "../testrunner.h"
#include "../withdialog.h"
#include "../textoptionsdrive.h"
#include "savedok.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"

#include "app/crunchwindow.h"
#include "app/theme.h"
#include "core/sheetobjects.h"
#include "core/fonts.h"
#include "io/zip.h"
#include "text/dictionaries.h"
#include "text/hyphenation.h"

#include <QApplication>
#include <QDir>
#include <functional>
#include <QCheckBox>
#include <QLabel>
#include <QMenu>
#include <memory>
#include <QScopeGuard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include "app/shapetextedit.h"
#include <QRegularExpression>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QSpinBox>
#include <QUndoStack>

using namespace crunchtest;
using namespace jp;
using namespace drawtest;

namespace {

const char *kWords = "Alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma tau upsilon phi chi psi omega alpha beta gamma delta epsilon zeta eta theta";

// A workbook whose only drawing is one text box 240 by 120 points at the top left of the cells, with these body properties and words (no fill unless given, black words, so the ink is the words; a rectangle is a text box whatever it is called, so a shape is given another geometry: a rounded rectangle with no rounding).
QByteArray boxBook(const QString &bodyAttributes, const QString &bodyChildren = QString(), const QString &words = QString::fromLatin1(kWords), bool textBox = true, const QString &frameAttributes = QString(), const QString &fill = QStringLiteral("<a:noFill/>"), const QString &geometry = QStringLiteral("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"))
{
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Box\"/><xdr:cNvSpPr %4/></xdr:nvSpPr><xdr:spPr><a:xfrm %5><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1524000\"/></a:xfrm>"
                                       "%7%6</xdr:spPr><xdr:txBody><a:bodyPr %1>%2</a:bodyPr><a:lstStyle/><a:p><a:r><a:rPr lang=\"en-US\" sz=\"1000\"><a:solidFill><a:srgbClr val=\"000000\"/></a:solidFill></a:rPr><a:t>%3</a:t></a:r></a:p></xdr:txBody></xdr:sp>")
                           .arg(bodyAttributes, bodyChildren, words, textBox ? QStringLiteral("txBox=\"1\"") : QString(), frameAttributes, fill, geometry);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    return bookWithDrawing({worksheet(rows)}, drawingPart(absolute(0, 0, 3048000, 1524000, sp)), {});
}

struct Ink {
    QRect box;   // where the ink is (empty: none)
    int dark = 0;
    int middle = 0;   // dark pixels in the 9 pixel strip down the middle of the frame (columns leave their gap there)
};

// Where the words' ink is in a picture of a frame (clear of the frame's own line and handles), and how much.
struct InkBox {
    QRect box;
    int dark = 0;
};

InkBox inkBox(const QImage &img)
{
    InkBox ink;
    for (int y = 8; y < img.height() - 8; ++y)
        for (int x = 8; x < img.width() - 8; ++x) {
            if (qGray(img.pixel(x, y)) > 110 || qBlue(img.pixel(x, y)) - qRed(img.pixel(x, y)) > 30) continue;
            ++ink.dark;
            ink.box = ink.box.isNull() ? QRect(x, y, 1, 1) : ink.box.united(QRect(x, y, 1, 1));
        }
    return ink;
}

}

class CrunchShapeTextTests : public QObject {
    Q_OBJECT

    static bool open(EditWindow &e, const QByteArray &book, const QString &name = QStringLiteral("book.xlsx"))
    {
        e.win.w.resize(1100, 700);
        if (!e.open(book, name) || !e.settle()) return false;
        e.view()->setZoom(1.0);
        e.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        return true;
    }
    static QString elementOf(EditWindow &e, int id)
    {
        crunch::ObjectClip clip;
        QString why;
        return e.win.w.objects()->copyElement(0, id, &clip, &why) ? QString::fromUtf8(clip.elementXml) : QString();
    }
    static bool pick(EditWindow &e)
    {
        e.win.w.objects()->layer()->select(liveId(e));
        return e.settle();
    }
    // Text Options opened on the picked shape, `fill` sets the boxes, OK.
    static void textOptions(EditWindow &e, const std::function<void(QDialog *)> &fill)
    {
        withDialog([&] { e.win.w.act(QStringLiteral("object.textOptions"))->trigger(); }, QStringLiteral("textOptionsDialog"), fill);
        e.settle();
    }
    template<class T> static T *field(QDialog *d, const char *name)
    {
        T *w = d->findChild<T *>(QString::fromLatin1(name));
        Q_ASSERT(w);
        return w;
    }
    static int liveId(EditWindow &e)
    {
        const grid::ObjectLayer *layer = e.win.w.objects()->layer();
        for (int i = 0; i < layer->count(); ++i)
            if (!layer->isDeleted(layer->object(i).id)) return layer->object(i).id;
        return -1;
    }
    // The dark pixels inside the shape's frame.
    static Ink inkOf(EditWindow &e)
    {
        e.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        e.view()->viewport()->repaint();
        const QImage img = e.view()->viewport()->grab().toImage();
        const QRect frame = e.win.w.objects()->layer()->deviceRect(liveId(e), grid::Pane::Body);
        const qreal r = img.devicePixelRatio();
        Ink ink;
        for (int y = frame.top(); y <= frame.bottom(); ++y)
            for (int x = frame.left(); x <= frame.right(); ++x) {
                const QPoint p(qRound(x * r), qRound(y * r));
                if (!img.rect().contains(p) || qGray(img.pixel(p)) > 110 || qBlue(img.pixel(p)) - qRed(img.pixel(p)) > 30) continue;
                ++ink.dark;
                if (qAbs(x - frame.center().x()) <= 4) ++ink.middle;
                ink.box = ink.box.isNull() ? QRect(x - frame.left(), y - frame.top(), 1, 1) : ink.box.united(QRect(x - frame.left(), y - frame.top(), 1, 1));
            }
        return ink;
    }

private Q_SLOTS:
    void marginsAreOneStepThatUndoesAndTheSheetShowsThem()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QVERIFY(pick(e));
        QUndoStack *stack = e.win.w.session()->undoStack();
        const Ink before = inkOf(e);
        const int steps = stack->count();
        QTRY_VERIFY(e.win.w.act(QStringLiteral("object.textOptions"))->isEnabled());
        // Margins: the left one 50 points and the top one 30 push the words in.
        textOptions(e, [](QDialog *d) {
            field<QDoubleSpinBox>(d, "marginLeft")->setValue(50);
            field<QDoubleSpinBox>(d, "marginTop")->setValue(30);
        });
        QCOMPARE(stack->count(), steps + 1);
        const QString xml = elementOf(e, liveId(e));
        QVERIFY2(xml.contains(QStringLiteral("lIns=\"635000\"")) && xml.contains(QStringLiteral("tIns=\"381000\"")), qPrintable(xml));
        QVERIFY(!xml.contains(QStringLiteral("rIns=")) && !xml.contains(QStringLiteral("bIns=")));   // (what was not changed is not written)
        const Ink moved = inkOf(e);
        QVERIFY2(moved.box.left() >= before.box.left() + 50, qPrintable(QStringLiteral("%1 vs %2").arg(moved.box.left()).arg(before.box.left())));
        QVERIFY(moved.box.top() >= before.box.top() + 25);
        stack->undo();
        QVERIFY(e.settle());
        QVERIFY(!elementOf(e, liveId(e)).contains(QStringLiteral("lIns=")));
        QCOMPARE(inkOf(e).box, before.box);
        stack->redo();
        QVERIFY(e.settle());
        QCOMPARE(inkOf(e).box, moved.box);
    }

    void columnsFitAndWrapChangeHowTheWordsLie()
    {
        const QString lots = QString::fromLatin1(kWords).repeated(4);
        // Two columns: the words that ran past the box's foot go on in a second column.
        EditWindow oneCol;
        QVERIFY(open(oneCol, boxBook(QString(), QString(), lots)));
        QVERIFY(pick(oneCol));
        const Ink single = inkOf(oneCol);
        textOptions(oneCol, [](QDialog *d) {
            field<QSpinBox>(d, "textColumns")->setValue(2);
            QVERIFY(field<QDoubleSpinBox>(d, "columnSpacing")->isEnabled());
            field<QDoubleSpinBox>(d, "columnSpacing")->setValue(10);
        });
        const QString xml = elementOf(oneCol, liveId(oneCol));
        QVERIFY2(xml.contains(QStringLiteral("numCol=\"2\"")) && xml.contains(QStringLiteral("spcCol=\"127000\"")), qPrintable(xml));
        const Ink two = inkOf(oneCol);
        // (the gap between the columns is down the middle)
        QVERIFY2(single.middle > 20 && two.middle == 0, qPrintable(QStringLiteral("%1 vs %2").arg(two.middle).arg(single.middle)));
        QVERIFY(two.box.right() > 200);   // (the second column is in the frame)
        // Fit: shrinking the words makes the rest of them show.
        textOptions(oneCol, [](QDialog *d) { field<QComboBox>(d, "textFit")->setCurrentIndex(1); });
        QVERIFY(elementOf(oneCol, liveId(oneCol)).contains(QStringLiteral("normAutofit")));
        QVERIFY(!elementOf(oneCol, liveId(oneCol)).contains(QStringLiteral("noAutofit")));
        QVERIFY(inkOf(oneCol).dark > two.dark);
        // Wrap off: one line.
        EditWindow wrapped;
        QVERIFY(open(wrapped, boxBook(QString())));
        QVERIFY(pick(wrapped));
        const Ink wrappedInk = inkOf(wrapped);
        textOptions(wrapped, [](QDialog *d) { field<QCheckBox>(d, "textWrap")->setChecked(false); });
        QVERIFY(elementOf(wrapped, liveId(wrapped)).contains(QStringLiteral("wrap=\"none\"")));
        const Ink line = inkOf(wrapped);
        QVERIFY(line.box.height() < wrappedInk.box.height() / 2);
    }

    void whatTheBodyHoldsThatTheBoxDoesNotAskIsKept()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QStringLiteral("vert=\"vert\" rtlCol=\"1\" anchorCtr=\"1\" fromWordArt=\"0\""), QStringLiteral("<a:normAutofit fontScale=\"85000\" lnSpcReduction=\"10000\"/>"))));
        QVERIFY(pick(e));
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int steps = stack->count();
        // An accept that changes nothing is no step.
        const QString xmlBefore = elementOf(e, liveId(e));
        textOptions(e, [](QDialog *) {});
        QVERIFY2(stack->count() == steps, qPrintable(xmlBefore + "\n--\n" + elementOf(e, liveId(e))));
        textOptions(e, [](QDialog *d) { field<QDoubleSpinBox>(d, "marginBottom")->setValue(20); });
        QCOMPARE(stack->count(), steps + 1);
        const QString xml = elementOf(e, liveId(e));
        for (const char *kept : {"vert=\"vert\"", "rtlCol=\"1\"", "anchorCtr=\"1\"", "fromWordArt=\"0\"", "fontScale=\"85000\"", "lnSpcReduction=\"10000\"", "bIns=\"254000\""})
            QVERIFY2(xml.contains(QString::fromLatin1(kept)), kept);
    }

    void aSavedWorkbookKeepsTheOptionsAndOpensWithThem()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QVERIFY(pick(e));
        textOptions(e, [](QDialog *d) {
            field<QComboBox>(d, "textAnchor")->setCurrentIndex(1);
            field<QSpinBox>(d, "textColumns")->setValue(3);
            field<QDoubleSpinBox>(d, "marginRight")->setValue(0);
            field<QComboBox>(d, "textFit")->setCurrentIndex(1);
        });
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save() && savedOk(saved));
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        EditWindow again;
        QVERIFY(open(again, bytes));
        QVERIFY(pick(again));
        const QString xml = elementOf(again, liveId(again));
        for (const char *want : {"anchor=\"ctr\"", "numCol=\"3\"", "rIns=\"0\"", "normAutofit"}) QVERIFY2(xml.contains(QString::fromLatin1(want)), want);
        jp::office::TextBodyOptions o;
        QTRY_VERIFY(again.win.w.pickedTextOptions(&o));
        QCOMPARE(o.anchor, 1);
        QCOMPARE(o.columns, 3);
        QCOMPARE(int(o.fit), int(jp::office::TextBodyOptions::Fit::Shrink));
    }

    // Saved as an .ods through the window and opened again, the box says what it said; the other suite reads the same columns and the same place for the words from it.
    void anOdsKeepsTheOptionsAndTheOtherSuiteReadsThem()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QVERIFY(pick(e));
        textOptions(e, [](QDialog *d) {
            field<QComboBox>(d, "textAnchor")->setCurrentIndex(1);
            field<QSpinBox>(d, "textColumns")->setValue(2);
            field<QDoubleSpinBox>(d, "columnSpacing")->setValue(10);
            field<QComboBox>(d, "textFit")->setCurrentIndex(1);
            field<QDoubleSpinBox>(d, "marginLeft")->setValue(30);
        });
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const QString ods = folder.filePath(QStringLiteral("options.ods"));
        QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
        e.win.w.saveAs(ods, true);
        QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 30000);
        QVERIFY(copied.first().at(1).toBool());
        QFile f(ods);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("again.ods")) && again.settle());
        QVERIFY(pick(again));
        jp::office::TextBodyOptions o;
        QTRY_VERIFY(again.win.w.pickedTextOptions(&o));
        QCOMPARE(o.anchor, 1);
        QCOMPARE(o.columns, 2);
        QVERIFY(qAbs(o.columnSpacing - 10.0) < 0.01);
        QVERIFY(qAbs(o.insets.left() - 30.0) < 0.01);
        QCOMPARE(int(o.fit), int(jp::office::TextBodyOptions::Fit::Shrink));
        const QString soffice = QStandardPaths::findExecutable(QStringLiteral("soffice"));
        if (soffice.isEmpty()) return;
        QTemporaryDir out;
        QVERIFY(out.isValid());
        QProcess run;
        run.setProgram(soffice);
        run.setArguments({QStringLiteral("--headless"), QStringLiteral("-env:UserInstallation=file://") + out.filePath(QStringLiteral("profile")), QStringLiteral("--convert-to"), QStringLiteral("fods"),
                          QStringLiteral("--outdir"), out.filePath(QStringLiteral("out")), ods});
        run.start();
        QVERIFY(run.waitForFinished(180000));
        QFile g(out.filePath(QStringLiteral("out/options.fods")));
        QVERIFY(g.open(QIODevice::ReadOnly));
        const QByteArray other = g.readAll();
        for (const char *want : {"draw:textarea-vertical-align=\"middle\"", "fo:column-count=\"2\""}) QVERIFY2(other.contains(want), want);
        // The .xlsx the window writes says the same to the other suite.
        const QString xlsx = folder.filePath(QStringLiteral("options.xlsx"));
        QSignalSpy copiedX(&e.win.w, &CrunchWindow::copyExported);
        e.win.w.saveAs(xlsx, true);
        QTRY_VERIFY_WITH_TIMEOUT(copiedX.count() > 0, 30000);
        run.setArguments({QStringLiteral("--headless"), QStringLiteral("-env:UserInstallation=file://") + out.filePath(QStringLiteral("profile")), QStringLiteral("--convert-to"), QStringLiteral("fods"),
                          QStringLiteral("--outdir"), out.filePath(QStringLiteral("outx")), xlsx});
        run.start();
        QVERIFY(run.waitForFinished(180000));
        QFile h(out.filePath(QStringLiteral("outx/options.fods")));
        QVERIFY(h.open(QIODevice::ReadOnly));
        const QByteArray fromXlsx = h.readAll();
        for (const char *want : {"draw:textarea-vertical-align=\"middle\"", "fo:column-count=\"2\""}) QVERIFY2(fromXlsx.contains(want), want);
    }

    // The old .xls form has no text boxes: the save says so, in words that name them.
    void anXlsSaveSaysItLeavesOutTheTextBox()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
        e.win.w.saveAs(folder.filePath(QStringLiteral("old.xls")), true);
        QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 30000);
        QString said = e.win.told.join(QLatin1Char('|'));
        QVERIFY2(said.contains(QStringLiteral("text boxes")), qPrintable(said));
    }

    // Right-click a shape with words: the Text Fit menu offers what this sheet can do (leave the words, or shrink them), each choice changes the shape as one step of Undo, and the choice it has is checked.
    void theTextFitMenuOfAShapeSetsTheFitAsOneStep()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QVERIFY(pick(e));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("object.textOptions"))->isEnabled());
        QUndoStack *stack = e.win.w.session()->undoStack();
        auto fitMenu = [&](std::unique_ptr<QMenu> &menu) -> QMenu * {
            menu.reset(e.win.w.buildObjectMenu(liveId(e), &e.win.w));
            for (QAction *a : menu->actions())
                if (a->menu() && a->objectName() == QLatin1String("text.fit")) return a->menu();
            return nullptr;
        };
        auto fitNow = [&] {
            jp::office::TextBodyOptions o;
            return e.win.w.pickedTextOptions(&o) ? int(o.fit) : -1;
        };
        std::unique_ptr<QMenu> menu;
        QMenu *fits = fitMenu(menu);
        QVERIFY(fits);
        QVERIFY(fits->findChild<QAction *>(QStringLiteral("text.fit0")) && fits->findChild<QAction *>(QStringLiteral("text.fit1")));
        QVERIFY(!fits->findChild<QAction *>(QStringLiteral("text.fit2")) && !fits->findChild<QAction *>(QStringLiteral("text.fit3")));
        QVERIFY(fits->findChild<QAction *>(QStringLiteral("text.fit0"))->isChecked());
        QCOMPARE(fitNow(), int(jp::office::TextBodyOptions::Fit::None));
        const int steps = stack->count();
        fits->findChild<QAction *>(QStringLiteral("text.fit1"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(fitNow(), int(jp::office::TextBodyOptions::Fit::Shrink));
        QCOMPARE(stack->count(), steps + 1);
        QVERIFY2(elementOf(e, liveId(e)).contains(QStringLiteral("normAutofit")), qPrintable(elementOf(e, liveId(e))));
        // The menu shows the fit now, and choosing it again changes nothing (no step).
        fits = fitMenu(menu);
        QVERIFY(fits && fits->findChild<QAction *>(QStringLiteral("text.fit1"))->isChecked());
        fits->findChild<QAction *>(QStringLiteral("text.fit1"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(stack->count(), steps + 1);
        // One Undo takes the shrinking back, and Redo gives it again.
        stack->undo();
        QVERIFY(e.settle());
        QVERIFY(pick(e));   // (a step of Undo lets go of the pick)
        QCOMPARE(fitNow(), int(jp::office::TextBodyOptions::Fit::None));
        stack->redo();
        QVERIFY(e.settle());
        QVERIFY(pick(e));
        QCOMPARE(fitNow(), int(jp::office::TextBodyOptions::Fit::Shrink));
        // And back to leaving the words as they are, from the menu.
        fits = fitMenu(menu);
        QVERIFY(fits);
        fits->findChild<QAction *>(QStringLiteral("text.fit0"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(fitNow(), int(jp::office::TextBodyOptions::Fit::None));
        QCOMPARE(stack->count(), steps + 2);
    }

    // A file whose shape grows to its words keeps saying so through a change of something else, and the box shows the choice it can't do here.
    void aFilesGrowToFitIsShownAndKept()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QStringLiteral("<a:spAutoFit/>"))));
        QVERIFY(pick(e));
        textOptions(e, [](QDialog *d) {
            auto *fit = field<QComboBox>(d, "textFit");
            QCOMPARE(fit->count(), 4);
            QCOMPARE(fit->currentIndex(), 2);
            QVERIFY(fit->itemText(2).contains(QStringLiteral("the file says so")));
            QVERIFY(textoptions::choiceOn(fit, 2) && !textoptions::choiceOn(fit, 3));
            field<QDoubleSpinBox>(d, "marginTop")->setValue(10);
        });
        QVERIFY(elementOf(e, liveId(e)).contains(QStringLiteral("spAutoFit")));
        textOptions(e, [](QDialog *d) { field<QComboBox>(d, "textFit")->setCurrentIndex(0); });
        QVERIFY2(!elementOf(e, liveId(e)).contains(QStringLiteral("spAutoFit")) && elementOf(e, liveId(e)).contains(QStringLiteral("noAutofit")), qPrintable(elementOf(e, liveId(e))));
    }

    // What this sheet can't do for a shape is shown off, with the reason under it, and not offered as if it worked.
    void choicesThatCantBeDoneHereAreOffWithAReason()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QVERIFY(pick(e));
        textOptions(e, [](QDialog *d) {
            auto *fit = field<QComboBox>(d, "textFit");
            QVERIFY(textoptions::choiceOn(fit, 0) && textoptions::choiceOn(fit, 1));
            QVERIFY(!textoptions::choiceOn(fit, 2) && !textoptions::choiceOn(fit, 3));
            auto *why = d->findChild<QLabel *>(QStringLiteral("textOptionsWhy"));
            QVERIFY(why && !why->isHidden());
            QVERIFY(why->text().contains(QStringLiteral("make the shape fit the text")));
            QVERIFY(field<QComboBox>(d, "textDirection")->isEnabled());   // (this shape is a text box)
            QVERIFY(!field<QCheckBox>(d, "textCenterBlock")->isEnabled());
        });
    }

    // The text box's direction is in the box and goes in the same step as the other choices.
    void theDirectionIsInTheBoxAndInTheSameStep()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QVERIFY(pick(e));
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int steps = stack->count();
        textOptions(e, [](QDialog *d) {
            field<QComboBox>(d, "textDirection")->setCurrentIndex(2);
            field<QComboBox>(d, "textAnchor")->setCurrentIndex(1);
        });
        QCOMPARE(stack->count(), steps + 1);
        const QString xml = elementOf(e, liveId(e));
        QVERIFY2(xml.contains(QStringLiteral("vert=\"vert270\"")) && xml.contains(QStringLiteral("anchor=\"ctr\"")), qPrintable(xml));
        textOptions(e, [](QDialog *d) { QCOMPARE(field<QComboBox>(d, "textDirection")->currentIndex(), 2); });
        QCOMPARE(stack->count(), steps + 1);
    }

    void theCommandIsForAShapeThatHoldsWordsAndNoOther()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString())));
        QVERIFY(pick(e));
        QTRY_VERIFY(e.win.w.act(QStringLiteral("object.textOptions"))->isEnabled());
        e.win.w.objects()->layer()->select(-1);
        QVERIFY(e.settle());
        QTRY_VERIFY(!e.win.w.act(QStringLiteral("object.textOptions"))->isEnabled());
    }

    static QString square() { return QStringLiteral("<a:prstGeom prst=\"roundRect\"><a:avLst><a:gd name=\"adj\" fmla=\"val 0\"/></a:avLst></a:prstGeom>"); }
    static QString white() { return QStringLiteral("<a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill>"); }

    // What the sheet draws inside the frame of the picked shape or box, for comparing two drawings of it.
    static QImage frameImage(EditWindow &e)
    {
        e.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        e.view()->viewport()->repaint();
        const QImage img = e.view()->viewport()->grab().toImage();
        const QRect frame = e.win.w.objects()->layer()->deviceRect(liveId(e), grid::Pane::Body);
        const qreal r = img.devicePixelRatio();
        return img.copy(QRect(QPoint(qRound(frame.left() * r), qRound(frame.top() * r)), QSize(qRound(frame.width() * r), qRound(frame.height() * r))));
    }

    // The lines of words in a picture of a frame: the runs of rows that hold dark pixels.
    static int linesIn(const QImage &img)
    {
        int lines = 0;
        bool inLine = false;
        for (int y = 4; y < img.height() - 4; ++y) {
            int dark = 0;
            for (int x = 4; x < img.width() - 4; ++x) dark += qGray(img.pixel(x, y)) <= 110 && qBlue(img.pixel(x, y)) - qRed(img.pixel(x, y)) <= 30;
            if (dark >= 2 && !inLine) ++lines;
            inLine = dark >= 2;
        }
        return lines;
    }

    // A shape's words shrink to fit it, as a text box's do (the choice was kept in the file but the sheet drew the words at their size).
    void aShapesShrinkToFitIsDrawn()
    {
        const QString lots = QString::fromLatin1(kWords).repeated(8);
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QString(), lots, false, QString(), white(), square())));
        QVERIFY(pick(e));
        QVERIFY(e.win.w.objects()->kindOf(0, liveId(e)) == ObjectKind::Shape);
        QVERIFY(!elementOf(e, liveId(e)).contains(QStringLiteral("txBox")));
        const int full = linesIn(frameImage(e));
        QVERIFY(full > 3);
        textOptions(e, [](QDialog *d) {
            auto *fit = field<QComboBox>(d, "textFit");
            QVERIFY(textoptions::choiceOn(fit, 1));
            fit->setCurrentIndex(1);
        });
        QVERIFY(elementOf(e, liveId(e)).contains(QStringLiteral("normAutofit")));
        const int shrunk = linesIn(frameImage(e));
        // (the words that ran out past the foot of the shape are in it, set smaller: more lines)
        QVERIFY2(shrunk > full + 3, qPrintable(QStringLiteral("%1 lines, was %2").arg(shrunk).arg(full)));
        // the same words in a text box of the same size, shrunk, are the same picture
        EditWindow box;
        QVERIFY(open(box, boxBook(QString(), QStringLiteral("<a:normAutofit/>"), lots, true, QString(), white())));
        QVERIFY(pick(box));
        QCOMPARE(frameImage(e), frameImage(box));
    }

    // A shape's words are not hyphenated, as a text box's from a workbook are not (with the English patterns the repository carries in place: a computer without them hyphenates nothing, and the test would say nothing).
    void aShapesWordsAreNotHyphenated()
    {
        jp::dict::setRootOverride(QDir::cleanPath(QStringLiteral(JC_SOURCE_DIR "/resources/dict")));
        const auto restoreRoot = qScopeGuard([] { jp::dict::setRootOverride(QString()); });
        QVERIFY(!jp::hyphenationPoints(QStringLiteral("responsibilities"), QStringLiteral("en-US")).isEmpty());
        const QString words = QStringLiteral("Internationalization responsibilities characteristically misunderstanding electromagnetic unquestionably ").repeated(3);
        EditWindow shape, box;
        QVERIFY(open(shape, boxBook(QStringLiteral("rIns=\"1270000\""), QString(), words, false, QString(), white(), square())));
        QVERIFY(open(box, boxBook(QStringLiteral("rIns=\"1270000\""), QString(), words, true, QString(), white())));
        QVERIFY(pick(shape));
        QVERIFY(pick(box));
        QVERIFY(inkOf(box).dark > 0);
        QCOMPARE(frameImage(shape), frameImage(box));
    }

    // A shape flipped left to right is mirrored and its words are not; flipped top to bottom, its words are turned 180 degrees (the way round the programs that write these files draw them); both flips turn them 180 degrees.
    void aFlippedShapesWordsFollowTheFlip()
    {
        const QString words = QStringLiteral("Lp Lp go");
        auto shapeWith = [&](EditWindow &e, const QString &flips) { return open(e, boxBook(QStringLiteral("anchor=\"ctr\""), QString(), words, false, flips, white(), square())) && pick(e); };
        EditWindow plain, left, upside, both;
        QVERIFY(shapeWith(plain, QString()));
        QVERIFY(shapeWith(left, QStringLiteral("flipH=\"1\"")));
        QVERIFY(shapeWith(upside, QStringLiteral("flipV=\"1\"")));
        QVERIFY(shapeWith(both, QStringLiteral("flipH=\"1\" flipV=\"1\"")));
        const QImage base = frameImage(plain);
        QVERIFY(inkOf(plain).dark > 0);
        QCOMPARE(frameImage(left), base);
        // Turned 180 degrees the words are the same ink the other way up: the same number of dark pixels in the mirror image of where they were (give or take the soft edges of the letters, which a turn lands on other pixels, and the line's own ascent and descent).
        const QImage turned = base.mirrored(true, true);
        const InkBox was = inkBox(turned);
        QVERIFY2(was.dark > 30 && was.box.left() > turned.width() / 2, qPrintable(QStringLiteral("%1 dark at %2").arg(was.dark).arg(was.box.left())));   // (the words are in the right half: the turn is seen)
        QVERIFY(inkBox(base).box.right() < base.width() / 2 && inkBox(base).dark > 30);
        for (EditWindow *e : {&upside, &both}) {
            const InkBox now = inkBox(frameImage(*e));
            QVERIFY2(qAbs(now.dark - was.dark) < was.dark / 3, qPrintable(QStringLiteral("%1 dark, want about %2").arg(now.dark).arg(was.dark)));
            QVERIFY2(qAbs(now.box.left() - was.box.left()) <= 6 && qAbs(now.box.right() - was.box.right()) <= 6 && qAbs(now.box.top() - was.box.top()) <= 6 && qAbs(now.box.bottom() - was.box.bottom()) <= 6,
                     qPrintable(QStringLiteral("%1,%2 %3x%4, want about %5,%6 %7x%8").arg(now.box.left()).arg(now.box.top()).arg(now.box.width()).arg(now.box.height()).arg(was.box.left()).arg(was.box.top()).arg(was.box.width()).arg(was.box.height())));
        }
    }

    // Words that shrink to fit keep doing so through a save as an .ods and a reopen (the format has its own attribute for it).
    void aShapesShrinkSurvivesASaveAsOds()
    {
        const QString lots = QString::fromLatin1(kWords).repeated(8);
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QStringLiteral("<a:normAutofit/>"), lots, false, QString(), white(), square())));
        QVERIFY(pick(e));
        QVERIFY(e.win.w.objects()->kindOf(0, liveId(e)) == ObjectKind::Shape);
        const QImage shrunk = frameImage(e);
        const QString target = e.folder.dir.filePath(QStringLiteral("shrunk.ods"));
        QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.saveAs(target, true));
        QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 60000);
        QVERIFY(copied.first().at(1).toBool());
        QFile f(target);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        EditWindow again;
        QVERIFY(open(again, bytes, QStringLiteral("again.ods")));
        QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0 && again.win.w.objects()->layer()->count() == 1);
        QVERIFY(again.win.w.objects()->kindOf(0, liveId(again)) == ObjectKind::Shape);
        QVERIFY(pick(again));
        // (the words are as small as they were: the same number of lines, and not the full size ones that run out past the foot)
        QCOMPARE(linesIn(frameImage(again)), linesIn(shrunk));
        QVERIFY(linesIn(shrunk) > 8);
    }

    // The words of a shape (not a text box) turn from the Text Options box as a text box's do: the same picture as a turned text box, in the file, and kept by a save as .xlsx and as .ods.
    void aShapesWordsTurnFromTheBoxAndAreKeptByBothFiles()
    {
        const QString words = QStringLiteral("Up and down the shape, the words read along its height and wrap at its foot");
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QString(), words, false, QString(), white(), square())));
        QVERIFY(pick(e));
        QVERIFY(e.win.w.objects()->kindOf(0, liveId(e)) == ObjectKind::Shape);
        const QImage across = frameImage(e);
        QUndoStack *stack = e.win.w.session()->undoStack();
        const int steps = stack->count();
        textOptions(e, [](QDialog *d) {
            QVERIFY(field<QComboBox>(d, "textDirection")->isEnabled());   // (a shape's words turn, as a box's)
            field<QComboBox>(d, "textDirection")->setCurrentIndex(2);
        });
        QCOMPARE(stack->count(), steps + 1);
        QVERIFY2(elementOf(e, liveId(e)).contains(QStringLiteral("vert=\"vert270\"")), qPrintable(elementOf(e, liveId(e))));
        const QImage turned = frameImage(e);
        QVERIFY(turned != across);
        // the same words in a text box of the same size and turned the same way are the same picture
        EditWindow box;
        QVERIFY(open(box, boxBook(QStringLiteral("vert=\"vert270\""), QString(), words, true, QString(), white())));
        QVERIFY(pick(box));
        QCOMPARE(turned, frameImage(box));
        // saved as a workbook and as an .ods, the direction comes back
        for (const char *extension : {"xlsx", "ods"}) {
            QString target = e.path;
            if (QLatin1String(extension) == QLatin1String("xlsx")) {
                QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
                QVERIFY(e.win.w.save() && savedOk(saved));
            } else {
                target = e.folder.dir.filePath(QStringLiteral("turned.ods"));
                QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
                QVERIFY(e.win.w.saveAs(target, true));
                QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 60000);
                QVERIFY(copied.first().at(1).toBool());
            }
            QFile f(target);
            QVERIFY2(f.open(QIODevice::ReadOnly), extension);
            const QByteArray bytes = f.readAll();
            f.close();
            EditWindow again;
            QVERIFY(open(again, bytes, QStringLiteral("again.") + QLatin1String(extension)));
            QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0 && again.win.w.objects()->layer()->count() == 1);
            QVERIFY2(again.win.w.objects()->kindOf(0, liveId(again)) == ObjectKind::Shape, extension);
            QVERIFY(pick(again));
            jp::office::TextBodyOptions o;
            QTRY_VERIFY(again.win.w.pickedTextOptions(&o));
            QVERIFY2(o.direction == 2, extension);
        }
    }

    // Down is written to an .ods as the other suite's own files have it (the paragraph's writing mode as well as the graphic's: it reads a shape with the graphic's alone as across), and up
    // with the graphic's alone (a paragraph's tb-rl would read it down); both come back as they were.
    void anOdsWritesDownAndUpAsTheOtherSuiteReadsThem()
    {
        for (const int index : {1, 2}) {
            EditWindow e;
            QVERIFY(open(e, boxBook(QString(), QString(), QStringLiteral("Words"), false, QString(), white(), square())));
            QVERIFY(pick(e));
            textOptions(e, [index](QDialog *d) { field<QComboBox>(d, "textDirection")->setCurrentIndex(index); });
            const QString target = e.folder.dir.filePath(QStringLiteral("direction.ods"));
            QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.saveAs(target, true));
            QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 60000);
            QFile f(target);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray bytes = f.readAll();
            f.close();
            QMap<QString, QByteArray> zip;
            QString err;
            QVERIFY(readZip(bytes, zip, &err));
            const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
            const bool paragraphDown = content.contains(QRegularExpression(QStringLiteral("<style:paragraph-properties[^>]*style:writing-mode=\"tb-rl\"")));
            QVERIFY2(paragraphDown == (index == 1), index == 1 ? "down: the paragraph says it" : "up: the paragraph does not say tb-rl");
            QVERIFY(content.contains(QStringLiteral("loext:writing-mode=\"bt-lr\"")) == (index == 2));
            EditWindow again;
            QVERIFY(open(again, bytes, QStringLiteral("again.ods")));
            QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0 && again.win.w.objects()->layer()->count() == 1);
            QVERIFY(pick(again));
            jp::office::TextBodyOptions o;
            QTRY_VERIFY(again.win.w.pickedTextOptions(&o));
            QCOMPARE(o.direction, index);
        }
    }

    // Typing in a shape whose words run turned: the editor is turned, so a click a few pixels in from where the words begin puts the caret at the start, and what is typed lands in the story.
    void typingInATurnedShapeLandsTheWordsAndAClickNearTheStartIsTheStart()
    {
        for (const bool back : {false, true}) {
            EditWindow e;
            QVERIFY(open(e, boxBook(QString(), QString(), QStringLiteral("Hello turned words"), false, QString(), white(), square())));
            QVERIFY(pick(e));
            textOptions(e, [back](QDialog *d) { field<QComboBox>(d, "textDirection")->setCurrentIndex(back ? 2 : 1); });
            QVERIFY(e.settle());
            QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
            ShapeTextEdit *edit = e.win.w.shapeEditor();
            QVERIFY(edit);
            QTest::keyClicks(edit, QStringLiteral("xy"));
            QVERIFY2(edit->toPlainText().contains(QStringLiteral("xy")), qPrintable(edit->toPlainText()));
            QTextCursor c = edit->textCursor();
            c.setPosition(10);
            edit->setTextCursor(c);
            const QRect frame = edit->rect();
            const QPoint at = back ? QPoint(14, frame.height() - 8) : QPoint(frame.width() - 14, 8);
            QTest::mouseClick(edit->viewport(), Qt::LeftButton, Qt::NoModifier, at);
            QCOMPARE(edit->textCursor().position(), 0);
            QTest::keyClick(edit, Qt::Key_Escape);
        }
    }

    // Pictures for a person to look at: the box and the sheet with a two-column text box (JO_SHOT_DIR names the folder; nothing is made without it).
    void aTextOptionsScreenshot()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QDir().mkpath(dir);
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QString(), QString::fromLatin1(kWords).repeated(3))));
        QVERIFY(pick(e));
        textOptions(e, [&](QDialog *d) {
            field<QSpinBox>(d, "textColumns")->setValue(2);
            field<QDoubleSpinBox>(d, "columnSpacing")->setValue(14);
            field<QDoubleSpinBox>(d, "marginLeft")->setValue(20);
            field<QComboBox>(d, "textFit")->setCurrentIndex(1);
            shotOf(d, QStringLiteral("crunch-text-options-dialog"));
        });
        e.win.w.objects()->layer()->prepareAll();
        QApplication::processEvents();
        QVERIFY(e.win.w.grab().save(dir + QStringLiteral("/crunch-text-options-sheet.png")));
    }
};

JP_TEST_CLASS(CrunchShapeTextTests)
#include "tst_crunch_shapetext.moc"
