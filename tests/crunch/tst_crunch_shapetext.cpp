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
#include "office/package.h"
#include "text/dictionaries.h"

#include "text/hyphenation.h"

#include <QApplication>
#include <QPainter>
#include <QScreen>
#include <QAbstractTextDocumentLayout>
#include <QTextBlock>
#include <QTextLayout>
#include <cmath>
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
#include <QSignalSpy>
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
QByteArray boxBook(const QString &bodyAttributes, const QString &bodyChildren = QString(), const QString &words = QString::fromLatin1(kWords), bool textBox = true, const QString &frameAttributes = QString(), const QString &fill = QStringLiteral("<a:noFill/>"), const QString &geometry = QStringLiteral("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"), const std::function<QString(const QString &)> &anchorIt = {}, qint64 at = 0)
{
    const QString sp = QStringLiteral("<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Box\"/><xdr:cNvSpPr %4/></xdr:nvSpPr><xdr:spPr><a:xfrm %5><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3048000\" cy=\"1524000\"/></a:xfrm>"
                                       "%7%6</xdr:spPr><xdr:txBody><a:bodyPr %1>%2</a:bodyPr><a:lstStyle/><a:p><a:r><a:rPr lang=\"en-US\" sz=\"1000\"><a:solidFill><a:srgbClr val=\"000000\"/></a:solidFill></a:rPr><a:t>%3</a:t></a:r></a:p></xdr:txBody></xdr:sp>")
                           .arg(bodyAttributes, bodyChildren, words, textBox ? QStringLiteral("txBox=\"1\"") : QString(), frameAttributes, fill, geometry);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"Z1\"><v>1</v></c></row>");
    return bookWithDrawing({worksheet(rows)}, drawingPart(anchorIt ? anchorIt(sp) : absolute(at, at, 3048000, 1524000, sp)), {});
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
    // The size the picked shape has on the sheet now, in points (the grid's unit is three quarters of a point).
    static QSizeF sizePt(EditWindow &e)
    {
        const grid::ObjectBox b = e.win.w.objects()->layer()->boxNow(liveId(e));
        return QSizeF(b.w * 0.75, b.h * 0.75);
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

    // ---- Resize shape to fit text

    static void chooseFit(EditWindow &e, int how)
    {
        textOptions(e, [how](QDialog *d) { field<QComboBox>(d, "textFit")->setCurrentIndex(how); });
    }
    static QString short_() { return QStringLiteral("Short words"); }

    // Choosing it from the Text Options box is one step: the box is made as tall as its words, the same width, the words are not stretched, and Undo and Redo give the whole back.
    void makeTheShapeFitTheTextIsOneStepAndTheTextBoxAndTheShapeComeToTheSameHeight()
    {
        double heights[2] = {0, 0};
        for (const bool textBox : {true, false}) {
            EditWindow e;
            QVERIFY(open(e, boxBook(QString(), QString(), QString::fromLatin1(kWords), textBox, QString(), white(), square())));
            QVERIFY(pick(e));
            QUndoStack *stack = e.win.w.session()->undoStack();
            const int steps = stack->count();
            const QString before = elementOf(e, liveId(e));
            QVERIFY(std::abs(sizePt(e).height() - 120) < 0.1);
            chooseFit(e, 2);
            QVERIFY(pick(e));
            QCOMPARE(stack->count(), steps + 1);
            const QSizeF now = sizePt(e);
            const QString element = elementOf(e, liveId(e));
            QVERIFY(element.contains(QStringLiteral("spAutoFit")));
            QVERIFY2(now.height() > 25 && now.height() < 118, qPrintable(QString::number(now.height())));
            QVERIFY(std::abs(now.width() - 240) < 0.1);
            // (the drawn size the file keeps is the new one: the words are drawn at their size, not stretched into the new box)
            const QRegularExpression ext(QStringLiteral("<a:ext [^>]*cx=\"(\\d+)\" cy=\"(\\d+)\""));
            const auto m = ext.match(element);
            QVERIFY2(m.hasMatch(), qPrintable(element));
            QVERIFY2(std::abs(m.captured(2).toDouble() / 12700.0 - now.height()) < 0.2, qPrintable(element));
            heights[textBox ? 0 : 1] = now.height();
            // Choosing it again changes nothing.
            chooseFit(e, 2);
            QCOMPARE(stack->count(), steps + 1);
            // One Undo gives back the choice and the size; Redo both.
            stack->undo();
            QVERIFY(e.settle());
            QVERIFY(pick(e));
            QCOMPARE(elementOf(e, liveId(e)), before);
            QVERIFY(std::abs(sizePt(e).height() - 120) < 0.1);
            stack->redo();
            QVERIFY(e.settle());
            QVERIFY(pick(e));
            QCOMPARE(elementOf(e, liveId(e)), element);
            QVERIFY(std::abs(sizePt(e).height() - now.height()) < 0.1);
        }
        // (a text box and a shape of the same width and words are set by one measure: the same height)
        QVERIFY2(std::abs(heights[0] - heights[1]) < 0.6, qPrintable(QStringLiteral("box %1, shape %2").arg(heights[0]).arg(heights[1])));
    }

    // Words that run turned make the shape as wide as they need, and the height stays.
    void turnedWordsMakeTheShapeAsWideAsTheyNeed()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QString(), QString::fromLatin1(kWords), false, QString(), white(), square())));
        QVERIFY(pick(e));
        textOptions(e, [](QDialog *d) {
            field<QComboBox>(d, "textDirection")->setCurrentIndex(1);
            field<QComboBox>(d, "textFit")->setCurrentIndex(2);
        });
        QVERIFY(pick(e));
        const QSizeF now = sizePt(e);
        QVERIFY2(now.width() < 235 && now.width() > 25, qPrintable(QString::number(now.width())));
        QVERIFY(std::abs(now.height() - 120) < 0.1);
    }

    // A shape that does not say it keeps its size whatever words go in (the control).
    void aShapeThatDoesNotFitItsTextKeepsItsSize()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QString(), short_(), false, QString(), white(), square())));
        QVERIFY(pick(e));
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        QTest::keyClicks(edit, QString::fromLatin1(kWords));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QVERIFY(pick(e));
        QVERIFY(std::abs(sizePt(e).height() - 120) < 0.1);
    }

    // A shape that fits its words grows and shrinks to the words that go in, as the same step as the edit, not one step more.
    void aShapeThatFitsItsTextFollowsTheWordsThatGoInAsOneStep()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QStringLiteral("<a:spAutoFit/>"), short_(), false, QString(), white(), square())));
        QVERIFY(pick(e));
        QUndoStack *stack = e.win.w.session()->undoStack();
        QVERIFY(std::abs(sizePt(e).height() - 120) < 0.1);   // (opened: the stored size is kept until an edit)
        const QString before = elementOf(e, liveId(e));
        const int steps = stack->count();
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        QTest::keyClick(edit, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClicks(edit, QStringLiteral(" ") + QString::fromLatin1(kWords) + QStringLiteral(" ") + QString::fromLatin1(kWords));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QVERIFY(pick(e));
        QCOMPARE(stack->count(), steps + 1);
        const double three = sizePt(e).height();
        QVERIFY2(three > 60 && std::abs(three - 120) > 5, qPrintable(QString::number(three)));
        const QString grown = elementOf(e, liveId(e));
        // Cut back to a little, the shape shrinks.
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        edit->selectAll();
        QTest::keyClicks(edit, short_());
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QVERIFY(pick(e));
        QVERIFY2(sizePt(e).height() < three - 5, qPrintable(QStringLiteral("%1 then %2").arg(three).arg(sizePt(e).height())));
        stack->undo();
        QVERIFY(e.settle());
        QVERIFY(pick(e));
        QCOMPARE(elementOf(e, liveId(e)), grown);
        stack->undo();
        QVERIFY(e.settle());
        QVERIFY(pick(e));
        QCOMPARE(elementOf(e, liveId(e)), before);
        QVERIFY(std::abs(sizePt(e).height() - 120) < 0.1);
    }

    // Each way a shape can be tied to the cells keeps its way when its size changes: the kind of anchor and what it does when cells change are the same, and the anchor holds the new size.
    void theAnchorToTheCellsIsKeptWhenTheSizeChanges()
    {
        using jp::office::sheet::AnchorKind;
        struct Case {
            const char *name;
            std::function<QString(const QString &)> wrap;
            AnchorKind kind, editAs;
        };
        const QVector<Case> cases{
            {"moves and sizes with cells", [](const QString &sp) { return twoCell(0, 0, 6, 8, sp); }, AnchorKind::TwoCell, AnchorKind::TwoCell},
            {"moves but does not size", [](const QString &sp) { return twoCell(0, 0, 6, 8, sp, QStringLiteral("oneCell")); }, AnchorKind::TwoCell, AnchorKind::OneCell},
            {"neither moves nor sizes", [](const QString &sp) { return twoCell(0, 0, 6, 8, sp, QStringLiteral("absolute")); }, AnchorKind::TwoCell, AnchorKind::Absolute},
            {"one cell", [](const QString &sp) { return oneCell(0, 0, 3048000, 1524000, sp); }, AnchorKind::OneCell, AnchorKind::OneCell},
            {"absolute", [](const QString &sp) { return absolute(0, 0, 3048000, 1524000, sp); }, AnchorKind::Absolute, AnchorKind::Absolute},
        };
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(open(e, boxBook(QString(), QString(), QString::fromLatin1(kWords), false, QString(), white(), square(), c.wrap)));
            QVERIFY(pick(e));
            const auto was = e.win.w.objects()->anchorOf(0, liveId(e));
            const double wasHeight = sizePt(e).height();
            chooseFit(e, 2);
            QVERIFY(pick(e));
            const auto now = e.win.w.objects()->anchorOf(0, liveId(e));
            QVERIFY2(int(now.kind) == int(was.kind) && int(now.editAs) == int(was.editAs), qPrintable(QStringLiteral("%1: now %2/%3 was %4/%5").arg(QLatin1String(c.name)).arg(int(now.kind)).arg(int(now.editAs)).arg(int(was.kind)).arg(int(was.editAs))));
            const double nowHeight = sizePt(e).height();
            QVERIFY2(std::abs(nowHeight - wasHeight) > 5, c.name);
            if (was.kind == AnchorKind::TwoCell) QVERIFY2(now.to.row != was.to.row || now.to.rowOff != was.to.rowOff, c.name);
            if (was.kind != AnchorKind::TwoCell) QVERIFY2(std::abs(double(now.cy) / 12700.0 - nowHeight) < 0.3, c.name);
            QCOMPARE(now.from.row, was.from.row);
            QCOMPARE(now.from.col, was.from.col);
        }
    }

    // Saved through the window and opened again, the choice and the size are kept in .xlsx and .ods; the old .xls form holds no text boxes, and the save says so.
    void aShapeThatFitsItsTextKeepsTheChoiceInXlsxAndOdsAndXlsSaysItCannot()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QString(), QString::fromLatin1(kWords), false, QString(), white(), square())));
        QVERIFY(pick(e));
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        // (what a save and reopen does to the width by itself, with nothing fitted, after an edit that is no fit: an .ods holds the place as cells and its own column widths round it)
        double baseWidth = 0;
        {
            textOptions(e, [](QDialog *d) { field<QDoubleSpinBox>(d, "marginTop")->setValue(5); });
            QVERIFY(pick(e));
            const QString path = folder.filePath(QStringLiteral("plain.ods"));
            QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
            e.win.w.saveAs(path, true);
            QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 30000);
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray bytes = f.readAll();
            f.close();
            EditWindow plain;
            QVERIFY(plain.open(bytes, QStringLiteral("plain.ods")) && plain.settle());
            QVERIFY(pick(plain));
            baseWidth = sizePt(plain).width();
        }
        chooseFit(e, 2);
        QVERIFY(pick(e));
        const double fitted = sizePt(e).height();
        QVERIFY2(fitted < 118 && fitted > 25, qPrintable(QString::number(fitted)));
        for (const char *name : {"fit.xlsx", "fit.ods"}) {
            const QString path = folder.filePath(QString::fromLatin1(name));
            QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
            e.win.w.saveAs(path, true);
            QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 30000);
            QVERIFY(copied.first().at(1).toBool());
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray bytes = f.readAll();
            f.close();
            EditWindow again;
            QVERIFY(again.open(bytes, QString::fromLatin1(name)) && again.settle());
            QVERIFY(pick(again));
            jp::office::TextBodyOptions o;
            QTRY_VERIFY(again.win.w.pickedTextOptions(&o));
            QVERIFY2(int(o.fit) == int(jp::office::TextBodyOptions::Fit::Grow), name);
            QVERIFY2(std::abs(sizePt(again).height() - fitted) < 0.6, qPrintable(QStringLiteral("%1: %2 then %3").arg(QLatin1String(name)).arg(fitted).arg(sizePt(again).height())));
            QVERIFY2(std::abs(sizePt(again).width() - (QLatin1String(name).endsWith(QLatin1String("ods")) ? baseWidth : 240)) < 0.6, qPrintable(QStringLiteral("%1 width %2, plain %3").arg(QLatin1String(name)).arg(sizePt(again).width()).arg(baseWidth)));
        }
        QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
        e.win.told.clear();
        e.win.w.saveAs(folder.filePath(QStringLiteral("fit.xls")), true);
        QTRY_VERIFY_WITH_TIMEOUT(copied.count() > 0, 30000);
        const QString said = e.win.told.join(QLatin1Char('|'));
        QVERIFY2(said.contains(QStringLiteral("text boxes")), qPrintable(said));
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
        QVERIFY(fits->findChild<QAction *>(QStringLiteral("text.fit2")) && !fits->findChild<QAction *>(QStringLiteral("text.fit3")));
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

    // A file whose shape grows to its words keeps its stored size when it is opened, shows the choice as one that works, and a change in its box is the edit that makes it fit.
    void aFilesGrowToFitIsShownAndKept()
    {
        EditWindow e;
        QVERIFY(open(e, boxBook(QString(), QStringLiteral("<a:spAutoFit/>"))));
        QVERIFY(pick(e));
        QVERIFY(std::abs(sizePt(e).height() - 120) < 0.1);   // (opened: the stored size stays)
        textOptions(e, [](QDialog *d) {
            auto *fit = field<QComboBox>(d, "textFit");
            QCOMPARE(fit->count(), 4);
            QCOMPARE(fit->currentIndex(), 2);
            QVERIFY(!fit->itemText(2).contains(QStringLiteral("the file says so")));
            QVERIFY(textoptions::choiceOn(fit, 2) && !textoptions::choiceOn(fit, 3));
            field<QDoubleSpinBox>(d, "marginTop")->setValue(10);
        });
        QVERIFY(elementOf(e, liveId(e)).contains(QStringLiteral("spAutoFit")));
        QVERIFY(std::abs(sizePt(e).height() - 120) > 5);   // (the edit made it fit)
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
            QVERIFY(textoptions::choiceOn(fit, 0) && textoptions::choiceOn(fit, 1) && textoptions::choiceOn(fit, 2));
            QVERIFY(!textoptions::choiceOn(fit, 3));
            auto *why = d->findChild<QLabel *>(QStringLiteral("textOptionsWhy"));
            QVERIFY(why && !why->isHidden());
            QVERIFY(!why->text().contains(QStringLiteral("make the shape fit the text")));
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

    // The body's upright="1" keeps a shape's words readable under every flip, flipped top to bottom as well (they are turned 180 degrees there without it); the words are where the picture shows them
    // (left of the middle when readable, right of it when turned), and the attribute is in the file a save writes and the words are as they were when it is opened again.
    void aFlippedShapeWhoseBodySaysUprightKeepsItsWords()
    {
        const QString words = QStringLiteral("Lp Lp go");
        auto shapeWith = [&](EditWindow &e, const QString &flips, const QString &body) { return open(e, boxBook(QStringLiteral("anchor=\"ctr\" ") + body, QString(), words, false, flips, white(), square())) && pick(e); };
        EditWindow plain, upside, upsideUpright, bothUpright, leftUpright;
        QVERIFY(shapeWith(plain, QString(), QString()));
        QVERIFY(shapeWith(upside, QStringLiteral("flipV=\"1\""), QString()));
        QVERIFY(shapeWith(upsideUpright, QStringLiteral("flipV=\"1\""), QStringLiteral("upright=\"1\"")));
        QVERIFY(shapeWith(bothUpright, QStringLiteral("flipH=\"1\" flipV=\"1\""), QStringLiteral("upright=\"1\"")));
        QVERIFY(shapeWith(leftUpright, QStringLiteral("flipH=\"1\""), QStringLiteral("upright=\"1\"")));
        const QImage base = frameImage(plain);
        const InkBox readable = inkBox(base), turned = inkBox(frameImage(upside));
        QVERIFY2(readable.dark > 30 && readable.box.right() < base.width() / 2, qPrintable(QStringLiteral("%1 dark to %2").arg(readable.dark).arg(readable.box.right())));
        QVERIFY2(turned.dark > 30 && turned.box.left() > base.width() / 2, qPrintable(QStringLiteral("%1 dark from %2").arg(turned.dark).arg(turned.box.left())));   // (without upright the turn is seen)
        for (EditWindow *e : {&upsideUpright, &bothUpright, &leftUpright}) QCOMPARE(frameImage(*e), base);
        // saved as .xlsx and opened again, the shape still says upright and its words are where they were
        const QString target = upsideUpright.folder.dir.filePath(QStringLiteral("upright.xlsx"));
        QSignalSpy saved(&upsideUpright.win.w, &CrunchWindow::saved);
        QVERIFY(upsideUpright.win.w.saveAs(target));
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(target);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        office::Package pkg;
        QVERIFY(pkg.read(bytes));
        bool says = false;
        for (const QString &name : pkg.partNames()) says = says || (name.contains(QStringLiteral("/drawings/drawing")) && pkg.part(name).contains("upright=\"1\""));
        QVERIFY(says);
        EditWindow again;
        QVERIFY(open(again, bytes));
        QVERIFY(pick(again));
        QCOMPARE(frameImage(again), base);
    }

    // A shape turned in the sheet is drawn at its own proportions: its anchor holds the frame as the file has it, and the turn is drawn around that (it once was squeezed into the frame's box, and
    // came out about half as thick). Turning does not change how much of the sheet the shape covers.
    void aTurnedShapeIsDrawnAtItsOwnProportionsAndWholeInTheSheet()
    {
        auto covered = [&](const QString &flips, QRect *seen) {
            EditWindow e;
            if (!open(e, boxBook(QStringLiteral("anchor=\"ctr\""), QString(), QString(), false, flips, QStringLiteral("<a:solidFill><a:srgbClr val=\"0000FF\"/></a:solidFill>"), square(), {}, 1270000))) return -1;   // (a hundred points in: the turned corners are in the sheet)
            e.win.w.objects()->layer()->prepareAll();
            QApplication::processEvents();
            e.view()->viewport()->repaint();
            const QImage img = e.view()->viewport()->grab().toImage();
            int count = 0;
            *seen = QRect();
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QRgb c = img.pixel(x, y);
                    if (qBlue(c) < 200 || qRed(c) > 60 || qGreen(c) > 60) continue;
                    ++count;
                    *seen = seen->isNull() ? QRect(x, y, 1, 1) : seen->united(QRect(x, y, 1, 1));
                }
            return count;
        };
        QRect plainBox, turnedBox, flippedBox;
        const int plain = covered(QString(), &plainBox), turned = covered(QStringLiteral("rot=\"1800000\""), &turnedBox), flipped = covered(QStringLiteral("rot=\"1800000\" flipV=\"1\""), &flippedBox);
        QVERIFY2(plain > 1000, qPrintable(QString::number(plain)));
        for (const int got : {turned, flipped}) QVERIFY2(got > plain * 0.9 && got < plain * 1.1, qPrintable(QStringLiteral("%1 pixels turned, %2 not").arg(got).arg(plain)));
        // (Whole: the corners the turn puts outside the frame are drawn too, so the picture is as wide as the turned frame reaches.)
        const double radians = 30 * 3.14159265358979323846 / 180;
        const double wide = plainBox.width() * std::cos(radians) + plainBox.height() * std::sin(radians), high = plainBox.width() * std::sin(radians) + plainBox.height() * std::cos(radians);
        for (const QRect &box : {turnedBox, flippedBox}) QVERIFY2(qAbs(box.width() - wide) < 6 && qAbs(box.height() - high) < 6, qPrintable(QStringLiteral("%1x%2, want about %3x%4").arg(box.width()).arg(box.height()).arg(wide).arg(high)));
    }

    // A turned shape and a turned text box of a newer-kind workbook, drawn by the sheet's object layer in the box their anchor gives (the frame, as the file has it): each is drawn whole, the
    // frame turned about its middle, with its own proportions: inside the turned frame is the fill and just outside each side is nothing.
    void aTurnedShapeAndTextBoxAreDrawnAsTheirFrameTurned_data()
    {
        QTest::addColumn<bool>("textBox");
        QTest::addColumn<int>("degrees");
        for (const bool box : {false, true})
            for (const int degrees : {30, 90, 180}) QTest::newRow(qPrintable(QStringLiteral("%1 %2").arg(box ? "text box" : "shape").arg(degrees))) << box << degrees;
    }
    void aTurnedShapeAndTextBoxAreDrawnAsTheirFrameTurned()
    {
        QFETCH(bool, textBox);
        QFETCH(int, degrees);
        EditWindow e;
        QVERIFY(open(e, boxBook(QStringLiteral("anchor=\"ctr\""), QString(), QString(), textBox, QStringLiteral("rot=\"%1\"").arg(degrees * 60000), QStringLiteral("<a:solidFill><a:srgbClr val=\"0000FF\"/></a:solidFill>"), square(), {}, 1270000)));
        std::vector<jp::grid::LayerObject> drawn = e.win.w.objects()->printObjects(0);
        QCOMPARE(int(drawn.size()), 1);
        if (drawn[0].settle) drawn[0].settle(&drawn[0]);
        QVERIFY(drawn[0].render);
        const QSizeF box(320, 160);   // (240 by 120 points, in the grid's units)
        const double m = std::ceil(drawn[0].margin);
        jp::grid::RenderRequest request;
        request.units = box;
        request.pixels = QSize(int(box.width() + 2 * m), int(box.height() + 2 * m));
        request.inner = QRectF(m, m, box.width(), box.height());
        const QImage image = drawn[0].render(request);
        QVERIFY(!image.isNull());
        const QPointF center = request.inner.center();
        const double r = degrees * 3.14159265358979323846 / 180;
        auto at = [&](double x, double y) {
            const int px = int(std::floor(center.x() + x * std::cos(r) - y * std::sin(r))), py = int(std::floor(center.y() + x * std::sin(r) + y * std::cos(r)));
            return image.rect().contains(px, py) ? image.pixelColor(px, py) : QColor(0, 0, 0, 0);
        };
        const double hw = box.width() / 2, hh = box.height() / 2;
        for (const QPointF &inside : {QPointF(0, 0), QPointF(-hw + 6, -hh + 6), QPointF(hw - 6, hh - 6), QPointF(hw - 6, -hh + 6), QPointF(-hw + 6, hh - 6)}) {
            const QColor c = at(inside.x(), inside.y());
            QVERIFY2(c.alpha() > 250 && c.blue() > 200 && c.red() < 60, qPrintable(QStringLiteral("not filled at %1,%2 of the frame").arg(inside.x()).arg(inside.y())));
        }
        for (const QPointF &outside : {QPointF(0, -hh - 4), QPointF(0, hh + 4), QPointF(-hw - 4, 0), QPointF(hw + 4, 0), QPointF(hw + 4, hh + 4), QPointF(-hw - 4, -hh - 4)})
            QVERIFY2(at(outside.x(), outside.y()).alpha() == 0, qPrintable(QStringLiteral("something is drawn outside the frame at %1,%2").arg(outside.x()).arg(outside.y())));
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

    // Vertical text from a file (down, up, and the East Asian form that runs down) is typed in its column: the editor lays the words out along the frame's height, and what it paints runs down the frame, as the sheet draws them; words that run across are laid out along the width.
    void verticalWordsAreTypedInTheirColumnAsTheSheetDrawsThem_data()
    {
        QTest::addColumn<QString>("vert");
        QTest::addColumn<bool>("down");
        QTest::newRow("across") << QStringLiteral("vert=\"horz\"") << false;
        QTest::newRow("down") << QStringLiteral("vert=\"vert\"") << true;
        QTest::newRow("up") << QStringLiteral("vert=\"vert270\"") << true;
        QTest::newRow("east asian down") << QStringLiteral("vert=\"eaVert\"") << true;
    }
    void verticalWordsAreTypedInTheirColumnAsTheSheetDrawsThem()
    {
        QFETCH(QString, vert);
        QFETCH(bool, down);
        EditWindow e;
        QVERIFY(open(e, boxBook(vert, QString(), QStringLiteral("Hello turned"), false, QString(), white(), square())));
        QVERIFY(pick(e));
        // (the sheet's own picture of the words: they run down the frame, or across it)
        const Ink sheet = inkOf(e);
        QVERIFY(sheet.dark > 30);
        QCOMPARE(sheet.box.height() > sheet.box.width(), down);
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        const double along = down ? edit->height() : edit->width(), across = down ? edit->width() : edit->height();
        QVERIFY(qAbs(across - along) > 100);   // (the frame is twice as wide as high, so the two ways differ)
        QVERIFY2(qAbs(edit->story()->textWidth() - along) < 20, qPrintable(QStringLiteral("lines are %1 wide in a frame %2 along").arg(edit->story()->textWidth()).arg(along)));
        edit->viewport()->repaint();
        const QImage img = edit->viewport()->grab().toImage();
        QRect box;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) < 110) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
        QVERIFY(!box.isNull());
        QCOMPARE(box.height() > box.width(), down);
        QTest::keyClicks(edit, QStringLiteral("xy"));
        QVERIFY2(edit->toPlainText().contains(QStringLiteral("xy")), qPrintable(edit->toPlainText()));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
    }

    // ---- Words typed in a shape that is turned by its own angle (and flipped): the editor shows them as the sheet draws them.

private:
    struct Stat {
        int n = 0;
        QRectF box;
        QPointF mean;
        double angle = 0;   // the way the ink runs, in degrees from 0 to 180 (y down)
    };
    static Stat statOf(const QImage &img, const QRect &region, const QPoint &shift, bool colored = false)
    {
        Stat st;
        double sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
        const qreal r = img.devicePixelRatio();
        QRect box;
        for (int y = region.top(); y <= region.bottom(); ++y)
            for (int x = region.left(); x <= region.right(); ++x) {
                const QPoint p(qRound(x * r), qRound(y * r));
                if (!img.rect().contains(p) || qGray(img.pixel(p)) > 110) continue;
                // (the words are black: the shape's green handles and outline, and the blue of a selection, are not ink)
                // (the editor's own picture holds only its words, and a machine whose font settings ask for colored edges draws them with colored edges: those count too)
                const QRgb c = img.pixel(p);
                if (!colored && std::max({qRed(c), qGreen(c), qBlue(c)}) - std::min({qRed(c), qGreen(c), qBlue(c)}) > 24) continue;
                ++st.n;
                const double X = x + shift.x(), Y = y + shift.y();
                sx += X; sy += Y; sxx += X * X; syy += Y * Y; sxy += X * Y;
                box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
            }
        if (st.n == 0) return st;
        st.box = QRectF(box).translated(shift);
        st.mean = QPointF(sx / st.n, sy / st.n);
        const double vx = sxx / st.n - st.mean.x() * st.mean.x(), vy = syy / st.n - st.mean.y() * st.mean.y(), c = sxy / st.n - st.mean.x() * st.mean.y();
        st.angle = 0.5 * std::atan2(2 * c, vx - vy) * 180 / M_PI;
        if (st.angle < 0) st.angle += 180;
        return st;
    }
    static Stat sheetStat(EditWindow &e, int degrees)
    {
        // (nothing is picked while the sheet is looked at: the handles of a picked shape are drawn over its corners)
        const int id = liveId(e);
        e.win.w.objects()->layer()->select(-1);
        e.settle();
        e.win.w.objects()->layer()->prepareAll();
        // (the pictures of the objects are made off the main thread: the sheet is looked at when none is left to come)
        QTest::qWaitFor([&] { return e.win.w.objects()->layer()->pendingRenders() == 0; }, 20000);
        QApplication::processEvents();
        e.view()->viewport()->repaint();
        const QImage img = e.view()->viewport()->grab().toImage();
        e.win.w.objects()->layer()->select(id);
        e.settle();
        const QRect frame = e.win.w.objects()->layer()->deviceRect(id, grid::Pane::Body);
        // (the box the turned frame covers: the words' ink is inside it, and so is nothing else but the shape's own handles)
        QTransform turn;
        turn.translate(frame.center().x() + 0.5, frame.center().y() + 0.5);
        turn.rotate(degrees);
        turn.translate(-(frame.center().x() + 0.5), -(frame.center().y() + 0.5));
        return statOf(img, turn.mapRect(QRectF(frame)).toAlignedRect().adjusted(2, 2, -2, -2).intersected(e.view()->viewport()->rect()), QPoint());
    }
    static Stat editorStat(ShapeTextEdit *edit)
    {
        edit->viewport()->repaint();
        QImage img(edit->size(), QImage::Format_RGB32);
        img.fill(Qt::white);
        {
            QPainter p(&img);
            edit->render(&p);   // (the editor with its viewport: a level editor's words are set in from its edge)
        }
        return statOf(img, img.rect(), edit->geometry().topLeft(), true);
    }
    static QString wrapped() { return QStringLiteral("Alpha beta gamma delta epsilon zeta eta theta iota kappa lambda omicron"); }
    static ShapeTextEdit *openTurned(EditWindow &e, int degrees, const QString &flips, Stat *sheet)
    {
        const QString frame = QStringLiteral("rot=\"%1\" %2").arg(qint64(degrees) * 60000).arg(flips);
        if (!open(e, boxBook(QString(), QString(), wrapped(), false, frame, white(), square(), {}, 1270000)) || !pick(e)) return nullptr;
        *sheet = sheetStat(e, degrees);
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        // (the editor is looked at when it is up with the shape's words in it, laid out, and shown)
        ShapeTextEdit *edit = nullptr;
        const auto ready = [&] {
            edit = e.win.w.shapeEditor();
            return edit && edit->isVisible() && edit->story()->toPlainText() == wrapped() && edit->story()->documentLayout()->documentSize().height() > 0;
        };
        return QTest::qWaitFor(ready, 20000) ? edit : nullptr;
    }
    static void turnedRows()
    {
        QTest::addColumn<int>("degrees");
        QTest::addColumn<QString>("flips");
        QTest::newRow("level") << 0 << QString();
        QTest::newRow("30") << 30 << QString();
        QTest::newRow("90") << 90 << QString();
        QTest::newRow("180") << 180 << QString();
        QTest::newRow("315") << 315 << QString();
        QTest::newRow("30 flipped across") << 30 << QStringLiteral("flipH=\"1\"");
        QTest::newRow("30 flipped down") << 30 << QStringLiteral("flipV=\"1\"");
        QTest::newRow("30 flipped both ways") << 30 << QStringLiteral("flipH=\"1\" flipV=\"1\"");
        QTest::newRow("level flipped down") << 0 << QStringLiteral("flipV=\"1\"");
    }

private Q_SLOTS:
    void theEditorsWordsRunAlongTheLineTheSheetDrawsThem_data() { turnedRows(); }
    void theEditorsWordsRunAlongTheLineTheSheetDrawsThem()
    {
        QFETCH(int, degrees);
        QFETCH(QString, flips);
        EditWindow e;
        Stat sheet;
        ShapeTextEdit *edit = openTurned(e, degrees, flips, &sheet);
        QVERIFY(edit);
        QVERIFY(sheet.n > 100);
        const Stat typed = editorStat(edit);
        // (what the editor looked like when it drew nothing: its box and mask, its parent, the frame on the sheet, the screen)
        const auto rc = [](const QRect &r) { return QStringLiteral("%1,%2 %3x%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()); };
        QScreen *scr = edit->screen();
        // (The words drawn in the editor are measured against those the sheet draws, not against a fixed count: how many pixels a font inks differs between machines, and one
        // machine's font gave 94 at 315 degrees where 100 was asked, Dec 22 2026. Less than half of the sheet's ink means words are missing or cut.)
        QVERIFY2(typed.n * 2 > sheet.n, qPrintable(QStringLiteral("ink %1 (the sheet's %9); editor %2, mask %3, parent %4, shown %5, frame %6, screen %7 at %8")
                 .arg(typed.n).arg(rc(edit->geometry()), rc(edit->mask().boundingRect()), rc(edit->parentWidget()->rect()), edit->isVisible() ? QStringLiteral("yes") : QStringLiteral("no"),
                      rc(e.win.w.objects()->layer()->deviceRect(liveId(e), grid::Pane::Body)), scr ? rc(QRect(QPoint(), scr->size())) : QStringLiteral("none")).arg(edit->devicePixelRatio()).arg(sheet.n)));
        double turn = qAbs(typed.angle - sheet.angle);
        turn = std::min(turn, 180 - turn);
        QVERIFY2(turn < 5, qPrintable(QStringLiteral("ink runs at %1, the sheet's at %2").arg(typed.angle).arg(sheet.angle)));
        // (where the words are: the middle of the ink and its box, within a few pixels and a tenth of its size)
        const auto describe = [](const Stat &st) { return QStringLiteral("ink at %1,%2, box %3,%4 %5x%6, %7 dark").arg(st.mean.x()).arg(st.mean.y()).arg(st.box.x()).arg(st.box.y()).arg(st.box.width()).arg(st.box.height()).arg(st.n); };
        QVERIFY2(QLineF(typed.mean, sheet.mean).length() < 8, qPrintable(QStringLiteral("editor: %1; the sheet: %2").arg(describe(typed), describe(sheet))));
        const double slack = 8 + 0.1 * std::max(sheet.box.width(), sheet.box.height());
        QVERIFY2(qAbs(typed.box.left() - sheet.box.left()) < slack && qAbs(typed.box.right() - sheet.box.right()) < slack && qAbs(typed.box.top() - sheet.box.top()) < slack && qAbs(typed.box.bottom() - sheet.box.bottom()) < slack,
                 qPrintable(QStringLiteral("box %1,%2 %3x%4 against the sheet's %5,%6 %7x%8").arg(typed.box.x()).arg(typed.box.y()).arg(typed.box.width()).arg(typed.box.height()).arg(sheet.box.x()).arg(sheet.box.y()).arg(sheet.box.width()).arg(sheet.box.height())));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
    }

    void aClickAtADrawnLetterPutsTheCaretThere_data() { turnedRows(); }
    void aClickAtADrawnLetterPutsTheCaretThere()
    {
        QFETCH(int, degrees);
        QFETCH(QString, flips);
        EditWindow e;
        Stat sheet;
        ShapeTextEdit *edit = openTurned(e, degrees, flips, &sheet);
        QVERIFY(edit);
        QTextDocument *story = edit->story();
        const QTextBlock block = story->begin();
        story->documentLayout()->documentSize();
        QVERIFY(block.layout()->lineCount() >= 2);   // (the words break into lines: the second line's first letter is clicked too)
        for (const int line : {0, 1}) {
            const QTextLine l = block.layout()->lineAt(line);
            const int at = line == 0 ? 2 : l.textStart();
            // (a third of the way into the letter after the place wanted)
            const double x0 = l.cursorToX(at), x1 = l.cursorToX(at + 1);
            const QPointF inStory = block.layout()->position() + QPointF(x0 + (x1 - x0) / 3, l.y() + l.height() / 2);
            const QPoint where = edit->storyToViewport().map(inStory).toPoint();
            // (the letter is drawn where the sheet draws words: inside the ink's box, not at the level place)
            QVERIFY2(sheet.box.adjusted(-8, -8, 8, 8).contains(QPointF(where + edit->geometry().topLeft())), qPrintable(QStringLiteral("%1,%2").arg(where.x()).arg(where.y())));
            QTest::mousePress(edit->viewport(), Qt::LeftButton, {}, where);
            QTest::mouseRelease(edit->viewport(), Qt::LeftButton, {}, where);
            QCOMPARE(edit->textCursor().position(), at);
        }
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
    }

    void wordsTypedInATurnedShapeAreSavedAsTypedAndTheTurnStays_data() { turnedRows(); }
    void wordsTypedInATurnedShapeAreSavedAsTypedAndTheTurnStays()
    {
        QFETCH(int, degrees);
        QFETCH(QString, flips);
        EditWindow e;
        Stat sheet;
        ShapeTextEdit *edit = openTurned(e, degrees, flips, &sheet);
        QVERIFY(edit);
        QTest::keyClick(edit, Qt::Key_Home, Qt::ControlModifier);
        QTest::keyClicks(edit, QStringLiteral("xy "));
        // (the arrow keys go along the words as they are read: Down goes to the next line, whatever the shape's turn)
        QTest::keyClick(edit, Qt::Key_Down);
        QVERIFY2(edit->textCursor().position() > 10, qPrintable(QString::number(edit->textCursor().position())));
        QTest::keyClick(edit, Qt::Key_Up);
        QVERIFY2(edit->textCursor().position() < 10, qPrintable(QString::number(edit->textCursor().position())));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QVERIFY(!e.win.w.shapeEditor());
        const QString xml = elementOf(e, liveId(e));
        QVERIFY2(xml.contains(QStringLiteral("xy Alpha beta")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("rot=\"%1\"").arg(qint64(degrees) * 60000)) || degrees == 0, qPrintable(xml));
    }

    // A shape that is not turned is typed in as before: the editor is the frame itself, and nothing is shown through a turn.
    void aLevelShapesEditorIsItsFrameAndNothingIsTurned()
    {
        EditWindow e;
        Stat sheet;
        ShapeTextEdit *edit = openTurned(e, 0, QString(), &sheet);
        QVERIFY(edit);
        QCOMPARE(edit->geometry(), e.win.w.objects()->layer()->deviceRect(liveId(e), grid::Pane::Body));
        QVERIFY(edit->storyToViewport().isIdentity());
        QVERIFY(edit->mask().isEmpty());
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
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
