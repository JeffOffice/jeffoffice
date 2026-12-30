// Tests of the text box drawn with the mouse and of the way its words run (JeffPub): the box the drag makes, the tools that put it down, Text Direction (the three ways, one step each), the
// direction in a .pub file, and a click in turned words.
#include "../isolatesettings.h"
#include "pubhelpers.h"
#include "../textoptionsdrive.h"

#include "app/theme.h"
#include "app/settings.h"
#include "app/highlightmenu.h"
#include <QMenu>
#include <QStatusBar>
#include "app/lossywarning.h"
#include <QScopeGuard>
#include "io/zip.h"
#include "io/jpubfile.h"
#include "render/renderer.h"

#include <QDir>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>

using namespace jp;

namespace {

std::unique_ptr<Document> oneSlide() { return Document::blank(QSizeF(612, 792)); }

QPoint viewOf(MainWindow &w, QPointF page) { return w.canvas()->pageToView(page).toPoint(); }

void drag(MainWindow &w, QPointF from, QPointF to)
{
    QWidget *vp = w.canvas()->viewport();
    QTest::qWait(QApplication::doubleClickInterval() + 50);
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewOf(w, from));
    for (const QPointF at : {(from + to) / 2, to}) {
        const QPoint v = viewOf(w, at);
        QMouseEvent mv(QEvent::MouseMove, v, vp->mapToGlobal(v), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(vp, &mv);
    }
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, viewOf(w, to));
}

TextItem *textBoxOf(Editor *ed)
{
    for (const ItemPtr &it : ed->surfaceItems())
        if (it->type() == ItemType::Text && it->role.isEmpty()) return static_cast<TextItem *>(it.get());
    return nullptr;
}

TextItem *firstTextBox(const Document &d)
{
    for (const ItemPtr &it : d.pages[0]->items)
        if (it->type() == ItemType::Text && it->role.isEmpty()) return static_cast<TextItem *>(it.get());
    return nullptr;
}

QByteArray bytesOf(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

struct Ink {
    QRect box;          // where the dark pixels are (device pixels)
    int above = 0, below = 0;   // dark pixels above and below the middle of `around`
    int dark = 0;
};
constexpr double kShotScale = 2.0;
Ink inkOfPage(Document &doc, const QRectF &around)
{
    LayoutCache cache;
    PaintContext ctx;
    ctx.doc = &doc;
    ctx.cache = &cache;
    ctx.opt.output = true;
    const QImage img = Renderer::renderToImage(ctx, 0, kShotScale).convertToFormat(QImage::Format_RGB32);
    Ink ink;
    const int mid = int(around.center().y() * kShotScale);
    // (only what is in or near `around`: other shapes are far from it)
    const QRect near = QRectF(around.left() * kShotScale, around.top() * kShotScale, around.width() * kShotScale, around.height() * kShotScale).adjusted(-30, -30, 30, 30).toAlignedRect();
    for (int y = std::max(0, near.top()); y < std::min(img.height(), near.bottom()); ++y)
        for (int x = std::max(0, near.left()); x < std::min(img.width(), near.right()); ++x) {
            if (qGray(img.pixel(x, y)) > 140) continue;
            ink.box = ink.box.isNull() ? QRect(x, y, 1, 1) : ink.box.united(QRect(x, y, 1, 1));
            ++ink.dark;
            (y < mid ? ink.above : ink.below)++;
        }
    return ink;
}
// A shape with no fill and no line (so the ink is its words) in a window, picked.
std::shared_ptr<ShapeItem> wordsInAShape(MainWindow &w, const QRectF &rect, const QString &words)
{
    Editor *ed = w.editor();
    auto s = std::make_shared<ShapeItem>();
    s->rect = rect;
    s->fill = Fill::none();
    s->stroke = Stroke::none();
    s->insets = QMarginsF(0, 0, 0, 0);
    s->storyId = ed->doc()->createStory(words);
    ed->addItem(s, false);
    ed->select(s->id);
    return s;
}
void textOption(MainWindow &w, const char *field, int index)
{
    textoptions::drive(w.act(QStringLiteral("shape.textOptions")), [&](QDialog *d) { textoptions::field<QComboBox>(d, field)->setCurrentIndex(index); });
}


// A box of "AAAA BBBB" with the first word highlighted yellow, in a window of its own.
std::shared_ptr<TextItem> markedBox(MainWindow &w)
{
    Editor *ed = w.editor();
    auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 200), QStringLiteral("AAAA BBBB")));
    ed->addItem(box);
    ed->beginTextEdit(box->id, 0);
    QTextCursor c = ed->cursor();
    c.setPosition(0);
    c.setPosition(4, QTextCursor::KeepAnchor);
    ed->setCursor(c);
    ed->chooseHighlight(ColorRef::rgb(QColor(Qt::yellow)));
    ed->endTextEdit();
    return box;
}

} // namespace

class PubTextBoxTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // A text box or a shape set to "resize shape to fit text" is as tall as its words after each key, each Enter and Backspace, and a paste, and the typing with the sizes it made is one step of Undo.
    void aBoxThatFitsItsTextIsAsTallAsItsWordsAfterEachKey_data()
    {
        QTest::addColumn<bool>("shape");
        QTest::newRow("text box") << false;
        QTest::newRow("shape") << true;
    }
    void aBoxThatFitsItsTextIsAsTallAsItsWordsAfterEachKey()
    {
        QFETCH(bool, shape);
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->setDocument(Document::blank(QSizeF(612, 792)));
        QString id;
        if (shape) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(72, 72, 150, 24);
            s->growsBox = true;
            s->storyId = ed->doc()->createStory(QString());
            ed->addItem(s, false);
            id = s->id;
        } else {
            auto t = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 150, 24), QString()));
            t->autofit = TextItem::GrowBox;
            ed->addItem(t, false);
            id = t->id;
        }
        ed->select(id);

        const auto height = [&] { return ed->doc()->item(id)->rect.height(); };
        // (the one shared measure, asked again: it finds the size already right)
        const auto grow = [&] {
            if (shape) ed->autoGrowShape(static_cast<ShapeItem *>(ed->doc()->item(id)));
            else ed->autoGrowText(static_cast<TextItem *>(ed->doc()->item(id)));
        };
        const double was = height();
        const int base = ed->undoStack()->count();
        ed->beginTextEdit(id, 0);
        double last = was;
        int grew = 0, shrank = 0;
        const auto check = [&](const char *what) {
            const double now = height();
            grow();
            QVERIFY2(std::abs(height() - now) < 0.01, what);
            if (now > last + 0.5) ++grew;
            if (now < last - 0.5) ++shrank;
            last = now;
        };
        const auto press = [&](int key, const QString &text = QString()) {
            QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
            if (!ed->handleEditKey(&e)) ed->insertText(text);
        };
        for (int line = 0; line < 4; ++line) {
            for (const QChar c : QStringLiteral("abc")) {
                press(c.unicode(), QString(c));
                check("a letter");
            }
            press(Qt::Key_Return);
            check("Enter");
        }
        QVERIFY2(grew >= 3, qPrintable(QString::number(grew)));
        const double tall = last;
        QVERIFY2(tall > was + 20, qPrintable(QString::number(was) + QStringLiteral(" to ") + QString::number(tall)));
        press(Qt::Key_Backspace);
        check("Backspace");
        press(Qt::Key_Backspace);
        check("Backspace at the start of a line");
        QVERIFY2(shrank >= 1 && last < tall - 0.5, "it did not shrink");
        ed->insertText(QStringLiteral("one\ntwo\nthree"));   // (several lines put in at once, as a paste does)
        check("several lines at once");
        QVERIFY2(last > tall - 0.5, qPrintable(QString::number(last)));
        ed->endTextEdit();
        QCOMPARE(height(), last);
        QCOMPARE(ed->undoStack()->count(), base + 1);
        ed->undo();
        QCOMPARE(height(), was);
    }

    // A box that fits its text grows away from where its words are anchored: the top stays for words at the top, the middle for words in the middle, the bottom for words at the bottom; the
    // lines deleted give the first size back, and a box that would grow off the top of the page stays on it and grows downward.
    void aBoxGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted_data()
    {
        QTest::addColumn<bool>("shape");
        QTest::newRow("text box") << false;
        QTest::newRow("shape") << true;
    }
    void aBoxGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted()
    {
        QFETCH(bool, shape);
        struct Run {
            QRectF first, tall, back;
            double highest = 1e9;
            bool undone = false;
        };
        const auto run = [&](VAlign where, double top) {
            Run out;
            MainWindow w;
            w.resize(1200, 800);
            w.show();
            if (!QTest::qWaitForWindowExposed(&w)) return out;
            Editor *ed = w.editor();
            ed->setDocument(Document::blank(QSizeF(612, 792)));
            QString id;
            if (shape) {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(72, top, 150, 24);
                s->growsBox = true;
                s->valign = where;
                s->storyId = ed->doc()->createStory(QString());
                ed->addItem(s, false);
                id = s->id;
            } else {
                auto t = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, top, 150, 24), QString()));
                t->autofit = TextItem::GrowBox;
                t->valign = where;
                ed->addItem(t, false);
                id = t->id;
            }
            ed->select(id);
            const auto itemRect = [&] { return ed->doc()->item(id)->rect; };
            const QRectF was = itemRect();
            const auto press = [&](int key, const QString &text = QString()) {
                QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
                if (!ed->handleEditKey(&e)) ed->insertText(text);
            };
            ed->beginTextEdit(id, 0);
            for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
            out.first = itemRect();
            for (int line = 0; line < 4; ++line) {
                press(Qt::Key_Return);
                for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
                out.highest = std::min(out.highest, itemRect().top());
            }
            out.tall = itemRect();
            for (int i = 0; i < 16; ++i) press(Qt::Key_Backspace);
            out.back = itemRect();
            for (int line = 0; line < 4; ++line) {
                press(Qt::Key_Return);
                for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
            }
            ed->endTextEdit();
            ed->undo();
            out.undone = itemRect() == was;
            return out;
        };
        const Run top = run(VAlign::Top, 300), middle = run(VAlign::Middle, 300), bottom = run(VAlign::Bottom, 300);
        // (the same words are as tall as the same words, wherever they are anchored)
        const double grown = top.tall.height() - top.first.height();
        QVERIFY2(grown > 20, qPrintable(QString::number(grown)));
        for (const Run *r : {&top, &middle, &bottom}) {
            QVERIFY2(std::abs((r->tall.height() - r->first.height()) - grown) < 0.01, "another anchor made the same words another height");
            QVERIFY2(std::abs(r->back.height() - r->first.height()) < 0.01 && std::abs(r->back.top() - r->first.top()) < 0.01, "the lines deleted did not give the first size back");
            QVERIFY2(r->undone, "one Undo did not give back the shape as it was");
        }
        QVERIFY2(std::abs(top.tall.top() - top.first.top()) < 0.01, "a top anchor moved the top");
        QVERIFY2(std::abs(middle.first.top() - middle.tall.top() - grown / 2) < 0.01 && std::abs(middle.tall.center().y() - middle.first.center().y()) < 0.01, "a middle anchor did not keep the middle");
        QVERIFY2(std::abs(bottom.first.top() - bottom.tall.top() - grown) < 0.01 && std::abs(bottom.tall.bottom() - bottom.first.bottom()) < 0.01, "a bottom anchor did not keep the bottom");
        // Near the top of the page: kept on it, the rest grows downward.
        const Run near = run(VAlign::Bottom, 10);
        QVERIFY2(near.highest >= -0.01, "the box went off the top of the page");
        QVERIFY2(std::abs(near.tall.top()) < 0.01 && near.tall.bottom() > near.first.bottom() + 1, "the part that does not fit above did not grow downward");
    }

    // Two hundred lines typed into one box that fits its text, alone on its page and among two hundred other such boxes: the time per key early and late is told (not judged; the bound is generous).
    void keysInLongTextAndOnAPageOfFittedBoxesAreTold_data()
    {
        QTest::addColumn<int>("boxes");
        QTest::newRow("one box") << 1;
        QTest::newRow("200 boxes") << 200;
    }
    void keysInLongTextAndOnAPageOfFittedBoxesAreTold()
    {
        QFETCH(int, boxes);
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->setDocument(Document::blank(QSizeF(612, 792)));
        QString id;
        for (int i = 0; i < boxes; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(20 + (i % 5) * 110, 20 + (i / 5) * 3, 100, 24);
            s->growsBox = true;
            s->storyId = ed->doc()->createStory(QString());
            ed->addItem(s, false);
            if (i == 0) id = s->id;
        }
        ed->select(id);
        const double was = ed->doc()->item(id)->rect.height();
        ed->beginTextEdit(id, 0);
        QElapsedTimer timer;
        timer.start();
        qint64 firstKeys = 0, lastKeys = 0;
        for (int line = 0; line < 200; ++line) {
            const qint64 from = timer.elapsed();
            for (const QChar c : QStringLiteral("abc")) {
                QKeyEvent e(QEvent::KeyPress, c.unicode(), Qt::NoModifier, QString(c));
                if (!ed->handleEditKey(&e)) ed->insertText(QString(c));
            }
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QString());
            if (!ed->handleEditKey(&enter)) ed->insertText(QStringLiteral("\n"));
            if (line < 20) firstKeys += timer.elapsed() - from;
            if (line >= 180) lastKeys += timer.elapsed() - from;
        }
        qInfo("200 lines in one of %d boxes that fit their text: %lld ms; per key %.2f ms in the first 20 lines, %.2f ms in the last 20", boxes, timer.elapsed(), firstKeys / 80.0, lastKeys / 80.0);
        ed->endTextEdit();
        QVERIFY(ed->doc()->item(id)->rect.height() > was + 100);
        QVERIFY2(timer.elapsed() < 600000, "typing took ten minutes");
    }

    // A box that is turned or flipped down, or has turned words, grows as it did before the anchor rule: its top stays where it was put, whatever its words are anchored to.
    void aBoxThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped_data()
    {
        QTest::addColumn<bool>("shape");
        QTest::addColumn<double>("turn");
        QTest::addColumn<bool>("flipV");
        QTest::addColumn<bool>("vertical");
        for (const bool shape : {false, true}) {
            const char *kind = shape ? "shape, " : "text box, ";
            QTest::newRow(shape ? "shape, turned" : "text box, turned") << shape << 25.0 << false << false;
            QTest::newRow(qPrintable(QString::fromLatin1(kind) + QStringLiteral("flipped down"))) << shape << 0.0 << true << false;
            QTest::newRow(qPrintable(QString::fromLatin1(kind) + QStringLiteral("turned words"))) << shape << 0.0 << false << true;
        }
    }
    void aBoxThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped()
    {
        QFETCH(bool, shape);
        QFETCH(double, turn);
        QFETCH(bool, flipV);
        QFETCH(bool, vertical);
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->setDocument(Document::blank(QSizeF(612, 792)));
        QString id;
        if (shape) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(72, 300, 150, 24);
            s->growsBox = true;
            s->valign = VAlign::Bottom;
            s->rotation = turn;
            s->flipV = flipV;
            s->vertical = vertical;
            s->storyId = ed->doc()->createStory(QString());
            ed->addItem(s, false);
            id = s->id;
        } else {
            auto t = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 300, 150, 24), QString()));
            t->autofit = TextItem::GrowBox;
            t->valign = VAlign::Bottom;
            t->rotation = turn;
            t->flipV = flipV;
            t->vertical = vertical;
            ed->addItem(t, false);
            id = t->id;
        }
        ed->select(id);
        const auto press = [&](int key, const QString &text = QString()) {
            QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
            if (!ed->handleEditKey(&e)) ed->insertText(text);
        };
        ed->beginTextEdit(id, 0);
        for (int line = 0; line < 6; ++line) {
            if (line) press(Qt::Key_Return);
            for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
        }
        const QRectF grown = ed->doc()->item(id)->rect;
        QVERIFY2(vertical || grown.height() > 24.5, "the box did not grow");
        QVERIFY2(std::abs(grown.top() - 300) < 0.01, qPrintable(QStringLiteral("the top moved to %1").arg(grown.top())));
        ed->endTextEdit();
        QVERIFY(std::abs(ed->doc()->item(id)->rect.top() - 300) < 0.01);
    }

    // A fit that is not typing keeps the top the person put: a bottom-anchored box after a drag of its handle, and after being placed from the extra content.
    void aBottomAnchoredBoxKeepsItsTopAfterAResizeDragAndWhenPlaced()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->setDocument(Document::blank(QSizeF(612, 792)));
        const auto makeBox = [&]() {
            auto t = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 300, 150, 24), QStringLiteral("abc")));
            t->autofit = TextItem::GrowBox;
            t->valign = VAlign::Bottom;
            return t;
        };
        {
            auto t = makeBox();
            ed->addItem(t, false);
            ed->select(t->id);
            ed->autoGrowText(t.get());   // (the words as the box fits them: the top stays)
            const QRectF fitted = t->rect;
            QVERIFY2(std::abs(fitted.top() - 300) < 0.01, "a fit that is not typing moved the top");
            jp::Canvas *canvas = w.canvas();
            // (the middle handle of the bottom edge)
            const QPointF bottom = canvas->pageToView(QPointF(fitted.center().x(), fitted.bottom()));
            const QPoint from = bottom.toPoint();
            QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(canvas->viewport(), from + QPoint(0, 15));
            QTest::mouseMove(canvas->viewport(), from + QPoint(0, 45));
            QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(0, 45));
            QVERIFY2(ed->doc()->item(t->id) != nullptr, "the box is gone");
            QVERIFY2(std::abs(ed->doc()->item(t->id)->rect.top() - fitted.top()) < 0.01, qPrintable(QStringLiteral("the top moved to %1 after the drag").arg(ed->doc()->item(t->id)->rect.top())));
            QVERIFY2(std::abs(ed->doc()->item(t->id)->rect.height() - fitted.height()) < 0.01, "the box is not as tall as its words after the drag");
            ed->deleteItems({t->id});
        }
        {
            auto t = makeBox();
            t->rect.setHeight(120);   // (the file's height is not the one the words need)
            ed->doc()->extra.push_back(t);
            const QString id = ed->placeExtra(t->id, QPointF(100, 400));
            QVERIFY(!id.isEmpty());
            QVERIFY2(std::abs(ed->doc()->item(id)->rect.top() - 400) < 0.01, qPrintable(QStringLiteral("the top moved to %1 when it was placed").arg(ed->doc()->item(id)->rect.top())));
            QVERIFY(ed->doc()->item(id)->rect.height() < 100);
        }
    }

    void aDragDrawsATextBoxOfTheDraggedSizeInOneStep()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        QVERIFY(w.act(QStringLiteral("ins.textbox")));
        w.act(QStringLiteral("ins.textbox"))->trigger();
        QCOMPARE(ed->tool(), Tool::Text);
        const int steps = ed->undoStack()->count();
        drag(w, QPointF(100, 100), QPointF(300, 220));
        ed->endTextEdit();
        TextItem *box = textBoxOf(ed);
        QVERIFY(box);
        QVERIFY2(std::abs(box->rect.left() - 100) < 8 && std::abs(box->rect.top() - 100) < 8 && std::abs(box->rect.width() - 200) < 8 && std::abs(box->rect.height() - 120) < 8, qPrintable(QStringLiteral("%1,%2 %3x%4").arg(box->rect.left()).arg(box->rect.top()).arg(box->rect.width()).arg(box->rect.height())));
        QCOMPARE(ed->tool(), Tool::Select);
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        ed->undoStack()->undo();
        QVERIFY(!textBoxOf(ed));
    }

    void aSmallDragGivesTheUsualSizeAndAnyOtherDragHasSidesOfAtLeast18Points()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        // (a click, and a drag of under 4 points: the usual size, from where the button went down)
        ed->setTool(Tool::Text);
        drag(w, QPointF(100, 100), QPointF(102, 101));
        ed->endTextEdit();
        TextItem *box = textBoxOf(ed);
        QVERIFY(box);
        QVERIFY2(std::abs(box->rect.width() - 144) < 3 && std::abs(box->rect.height() - 72) < 3, qPrintable(QStringLiteral("%1x%2").arg(box->rect.width()).arg(box->rect.height())));
        ed->undoStack()->undo();
        // (a drag of 10 points: a box that can hold a line)
        ed->setTool(Tool::Text);
        drag(w, QPointF(100, 100), QPointF(110, 110));
        ed->endTextEdit();
        box = textBoxOf(ed);
        QVERIFY(box);
        QVERIFY2(std::abs(box->rect.width() - 18) < 3 && std::abs(box->rect.height() - 18) < 3, qPrintable(QStringLiteral("%1x%2").arg(box->rect.width()).arg(box->rect.height())));
        QVERIFY(std::abs(box->rect.left() - 100) < 3);
    }

    // A document that becomes read-only ends the text edit: a key typed after is refused, and the next format command finds no caret (it once used a cursor into
    // text that the refused edit had rolled back).
    void aDocumentThatBecomesReadOnlyEndsTheTextEdit()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->setDocument(oneSlide());
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 200), QStringLiteral("alpha")));
        ed->addItem(box);
        ed->beginTextEdit(box->id, 0);
        QVERIFY(ed->isEditingText());
        ed->setReadOnly(true);
        QVERIFY(!ed->isEditingText());
        ed->typeText(QStringLiteral("zz"));
        ed->toggleBold();
        ed->setFontSize(30);
        QCOMPARE(ed->doc()->storyDoc(box->storyId)->toPlainText(), QStringLiteral("alpha"));
        QVERIFY(!ed->isEditingText());
        ed->setReadOnly(false);
    }

    void escapeAndAnotherToolPutTheTextBoxToolDown()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        w.act(QStringLiteral("ins.textbox"))->trigger();
        QCOMPARE(ed->tool(), Tool::Text);
        QCOMPARE(w.canvas()->viewport()->cursor().shape(), Qt::CrossCursor);
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QCOMPARE(ed->tool(), Tool::Select);
        QVERIFY(!textBoxOf(ed));
        w.act(QStringLiteral("ins.textbox"))->trigger();
        ed->setTool(Tool::Table);
        QVERIFY(ed->tool() != Tool::Text);
        drag(w, QPointF(100, 100), QPointF(300, 220));
        QVERIFY(!textBoxOf(ed));   // (the box tool was put down: this drag made a table)
    }

    void textDirectionHasThreeChoicesAndEachIsOneStepThatUndoes()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        ed->addItem(ed->newTextBox(QRectF(100, 100, 200, 120), QStringLiteral("Hello turned")));
        TextItem *box = textBoxOf(ed);
        QVERIFY(box);
        const QString id = box->id;
        for (const char *name : {"tb.dir.horz", "tb.dir.r90", "tb.dir.r270"}) QVERIFY2(w.act(QString::fromLatin1(name)), name);
        auto now = [&] { return static_cast<TextItem *>(ed->doc()->item(id)); };
        const int steps = ed->undoStack()->count();
        w.act(QStringLiteral("tb.dir.r90"))->trigger();
        QVERIFY(now()->vertical && !now()->turnedBack);
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QTRY_VERIFY(w.act(QStringLiteral("tb.dir.r90"))->isChecked());
        w.act(QStringLiteral("tb.dir.r270"))->trigger();
        QVERIFY(now()->vertical && now()->turnedBack);
        QCOMPARE(ed->undoStack()->count(), steps + 2);
        QTRY_VERIFY(w.act(QStringLiteral("tb.dir.r270"))->isChecked());
        QTRY_VERIFY(!w.act(QStringLiteral("tb.dir.r90"))->isChecked());
        ed->undoStack()->undo();
        QVERIFY(now()->vertical && !now()->turnedBack);   // undo gives the old direction back
        ed->undoStack()->undo();
        QVERIFY(!now()->vertical);
    }

    void pickingADirectionDropsAVertValueThisProgramDoesNotKnow()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        ed->addItem(ed->newTextBox(QRectF(100, 100, 200, 120), QStringLiteral("Hello turned")));
        const QString id = textBoxOf(ed)->id;
        ed->change(QStringLiteral("Test"), [&] { textBoxOf(ed)->keptVert = QStringLiteral("wordArtVert"); });
        ed->select(id);
        QTRY_VERIFY(w.act(QStringLiteral("tb.dir.r90"))->isEnabled());
        w.act(QStringLiteral("tb.dir.r90"))->trigger();
        w.act(QStringLiteral("tb.dir.horz"))->trigger();
        QVERIFY(!static_cast<TextItem *>(ed->doc()->item(id))->vertical);
        QVERIFY(static_cast<TextItem *>(ed->doc()->item(id))->keptVert.isEmpty());
    }

    void aTurnedGrowToFitBoxGrowsInWidthAndKeepsItsHeight()
    {
        MainWindow w;
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        const QString words = QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty");
        QStringList ids;
        for (const QString &text : {QStringLiteral("One"), words}) {
            ed->addItem(ed->newTextBox(QRectF(100, 100, 60, 300), text));
            ids << ed->surfaceItems().back()->id;
        }
        for (const bool back : {false, true}) {
            double widths[2] = {0, 0};
            for (int k = 0; k < 2; ++k) {
                ed->change(QStringLiteral("Test"), [&] {
                    auto *t = static_cast<TextItem *>(ed->doc()->item(ids[k]));
                    t->vertical = true;
                    t->turnedBack = back;
                    t->rect = QRectF(100, 100, 60, 300);
                    ed->setTextFit(*t, 2);
                });
                const TextItem *t = static_cast<TextItem *>(ed->doc()->item(ids[k]));
                widths[k] = t->rect.width();
                QCOMPARE(t->rect.height(), 300.0);
            }
            QVERIFY2(widths[1] > widths[0] + 5, qPrintable(QString::number(widths[0]) + " " + QString::number(widths[1])));
        }
    }

    void aTurnedBoxIsSavedAndOpenedTurnedInAPubFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const bool back : {false, true}) {
            MainWindow w;
            w.editor()->setDocument(oneSlide());
            Editor *ed = w.editor();
            ed->addItem(ed->newTextBox(QRectF(100, 100, 60, 300), QStringLiteral("Hello turned")));
            TextItem *box = textBoxOf(ed);
            QVERIFY(box);
            ed->change(QStringLiteral("Text Direction"), [&] {
                box->vertical = true;
                box->turnedBack = back;
            });
            const QString file = dir.filePath(QStringLiteral("turned%1.pub").arg(int(back)));
            QString err;
            QVERIFY2(jp::exportPublisher(*ed->doc(), file, &err), qPrintable(err));
            auto again = jp::importPublisherFile(file, &err);
            QVERIFY2(again, qPrintable(err));
            const TextItem *got = nullptr;
            for (const ItemPtr &it : again->pages[0]->items)
                if (it->type() == ItemType::Text) got = static_cast<const TextItem *>(it.get());
            QVERIFY(got);
            QVERIFY(got->vertical);
            QCOMPARE(got->turnedBack, back);
            QVERIFY(std::abs(got->rotation) < 0.5);   // (read turned, not as a box turned half round)
        }
    }

    void aTurnedBackBoxThatIsItselfRotatedKeepsBothInAPubFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow w;
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        ed->addItem(ed->newTextBox(QRectF(100, 100, 60, 300), QStringLiteral("Hello turned")));
        TextItem *box = textBoxOf(ed);
        QVERIFY(box);
        ed->change(QStringLiteral("Text Direction"), [&] {
            box->setDirection(TextDirection::Rotate270);
            box->rotation = 30;
        });
        QString err;
        std::unique_ptr<Document> doc;
        for (int round = 0; round < 2; ++round) {   // (and again: what is read is written as it was)
            const QString file = dir.filePath(QStringLiteral("r%1.pub").arg(round));
            QVERIFY2(jp::exportPublisher(round ? *doc : *ed->doc(), file, &err), qPrintable(err));
            doc = jp::importPublisherFile(file, &err);
            QVERIFY2(doc, qPrintable(err));
            const TextItem *got = firstTextBox(*doc);
            QVERIFY(got);
            QVERIFY(got->vertical);
            QVERIFY(got->turnedBack);
            QVERIFY2(std::abs(got->rotation - 30) < 0.5, qPrintable(QString::number(got->rotation)));
        }
    }

    void aClickNearTheStartOfTurnedWordsPutsTheCaretAtTheStart()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        ed->addItem(ed->newTextBox(QRectF(300, 100, 100, 300), QStringLiteral("Hello turned words")));
        const QString id = textBoxOf(ed)->id;
        for (const bool back : {false, true}) {
            ed->change(QStringLiteral("Text Direction"), [&] {
                auto *box = static_cast<TextItem *>(ed->doc()->item(id));
                box->vertical = true;
                box->turnedBack = back;
            });
            ed->beginTextEdit(id, 10);
            const QRectF r = ed->doc()->item(id)->rect;
            // (turned 90 degrees the words begin at the top of the right side, turned 270 at the bottom of the left; `along` is how far from that end, in the first line)
            auto at = [&](double along) { return back ? QPointF(r.left() + 12, r.bottom() - along) : QPointF(r.right() - 12, r.top() + along); };
            double first = 0;
            for (double along = 1; along < 40 && first == 0; along += 0.5) {
                const auto hit = w.canvas()->hitTest(w.canvas()->pageToView(at(along)));
                if (hit.kind == Canvas::HitKind::Item && hit.id == id && hit.textInterior) first = along;
            }
            QVERIFY2(first > 0, back ? "270" : "90");
            const QString label = QStringLiteral("turned back %1").arg(back);
            QTest::qWait(QApplication::doubleClickInterval() + 50);
            QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, viewOf(w, at(first + 2)));
            QVERIFY2(ed->isEditingText(), qPrintable(label));
            QVERIFY2(ed->cursor().position() <= 1, qPrintable(label + QStringLiteral(": caret at %1").arg(ed->cursor().position())));
            // (and far along the line it is far along the words)
            QTest::qWait(QApplication::doubleClickInterval() + 50);
            QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, viewOf(w, at(150)));
            QVERIFY2(ed->cursor().position() >= 10, qPrintable(label + QStringLiteral(": caret at %1").arg(ed->cursor().position())));
            ed->endTextEdit();
        }
    }

    // A picture of a drawn text box whose words run turned, for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
    void aDrawnTurnedTextBoxScreenshot()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        QDir().mkpath(dir);
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        w.act(QStringLiteral("ins.textbox"))->trigger();
        drag(w, QPointF(120, 100), QPointF(200, 330));
        ed->commitText(QStringLiteral("Words that run down the box"));
        ed->endTextEdit();
        ed->select(textBoxOf(ed)->id);
        w.act(QStringLiteral("tb.dir.r90"))->trigger();
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/pub-turned-text-box.png")));
    }

    // The Text Highlight Color button (the same command and menu as JeffDeck's): it marks the selected words in one step of Undo, the menu's No Color
    // takes the mark off, and with nothing selected a color of the menu arms the highlighter, which Stop Highlighting ends.
    void theHighlightButtonMarksSelectedWordsAndArmsTheHighlighter()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        w.act(QStringLiteral("ins.textbox"))->trigger();
        drag(w, QPointF(100, 100), QPointF(300, 220));
        TextItem *box = textBoxOf(ed);
        QVERIFY(box);
        const QString id = box->id, storyId = box->storyId;
        QTextCursor(ed->doc()->storyDoc(storyId)).insertText(QStringLiteral("AAAA BBBB"));
        auto story = [&] { return ed->doc()->storyDoc(storyId); };
        auto markOf = [&](int at) {
            QTextCursor c(story());
            c.setPosition(at + 1);
            return c.charFormat().stringProperty(tp::HighlightRefP);
        };
        auto pick = [&](int from, int to) {
            if (!ed->isEditingText()) ed->beginTextEdit(id, from);
            QTextCursor c = ed->cursor();
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            ed->setCursor(c);
        };
        pick(0, 4);
        QAction *button = w.act(QStringLiteral("fmt.highlight"));
        QVERIFY(button);
        const int steps = ed->undoStack()->count();
        button->trigger();
        QCOMPARE(markOf(0), ColorRef::rgb(QColor(Qt::yellow)).toString());
        QVERIFY(markOf(5).isEmpty());
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QMenu *menu = highlightMenu(&w, ed, w.act(QStringLiteral("fmt.stopHighlighting")));
        pick(0, 4);
        for (QAction *a : menu->actions())
            if (a->text() == QStringLiteral("No Color")) a->trigger();
        QVERIFY(markOf(0).isEmpty());
        pick(2, 2);
        for (QAction *a : menu->actions())
            if (a->text() == QStringLiteral("Green")) a->trigger();
        QVERIFY(ed->highlighterArmed());
        QVERIFY(markOf(0).isEmpty());
        w.act(QStringLiteral("fmt.stopHighlighting"))->trigger();
        QVERIFY(!ed->highlighterArmed());
        delete menu;
        ed->endTextEdit();
    }

    // A second click on the button turns the highlighter off, Esc does too wherever focus is in the window, and so does a changed view.
    void aSecondClickEscAndAChangedViewEndTheHighlighter()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        w.editor()->setDocument(oneSlide());
        Editor *ed = w.editor();
        QAction *button = w.act(QStringLiteral("fmt.highlight"));
        button->trigger();
        QVERIFY(ed->highlighterArmed());
        QVERIFY(button->isChecked());
        button->trigger();
        QVERIFY(!ed->highlighterArmed());
        QVERIFY(!button->isChecked());
        button->trigger();
        QVERIFY(ed->highlighterArmed());
        QTest::keyClick(w.statusBar(), Qt::Key_Escape);   // (not the canvas)
        QVERIFY(!ed->highlighterArmed());
        QVERIFY(!button->isChecked());
        QVERIFY(!ed->doc()->masters.empty());
        button->trigger();
        QVERIFY(ed->highlighterArmed());
        ed->setMasterView(ed->doc()->masters[0]->id);
        QVERIFY(!ed->highlighterArmed());
        ed->setMasterView(QString());
    }

    // No Color also takes off a mark that a paragraph's own format carries (a file saved before the mark went on the words only).
    void noColorTakesOffAMarkOfTheParagraphFormatToo()
    {
        MainWindow w;
        Editor *ed = w.editor();
        auto box = markedBox(w);
        QTextDocument *story = ed->doc()->storyDoc(box->storyId);
        {
            QTextCursor bc(story);
            QTextCharFormat bf = bc.blockCharFormat();
            bf.setProperty(tp::HighlightRefP, ColorRef::rgb(QColor(Qt::green)).toString());
            bc.setBlockCharFormat(bf);
        }
        QVERIFY(story->begin().charFormat().hasProperty(tp::HighlightRefP));
        ed->beginTextEdit(box->id, 0);
        QTextCursor c = ed->cursor();
        c.select(QTextCursor::Document);
        ed->setCursor(c);
        ed->chooseHighlight(ColorRef());
        QVERIFY(!story->begin().charFormat().hasProperty(tp::HighlightRefP));
        QTextCursor w1(story);
        w1.setPosition(2);
        QVERIFY(!w1.charFormat().hasProperty(tp::HighlightRefP));
        ed->endTextEdit();
    }

    // Several boxes picked: a choice the person sets goes to every box, even one the first box already has; the choices not set stay as each box had them. A choice the boxes disagree on shows blank.
    void aChoiceTheFirstBoxAlreadyHasGoesToEveryBox()
    {
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        const TextItem::Autofit fits[] = {TextItem::NoAutofit, TextItem::ShrinkOnOverflow, TextItem::GrowBox};
        QStringList ids;
        for (int i = 0; i < 3; ++i) {
            auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72 + i * 150, 300, 100), QStringLiteral("One two three")));
            box->autofit = fits[i];
            box->insets = QMarginsF(5 + i, 6, 7, 8);
            ed->addItem(box);
            ids << box->id;
        }
        auto live = [&](int i) { return static_cast<TextItem *>(ed->doc()->item(ids[i])); };
        ed->select(ids);
        QAction *cmd = w.act(QStringLiteral("shape.textOptions"));
        QTRY_VERIFY(cmd->isEnabled());
        using textoptions::field;
        // Opened and accepted with no choice set: no step, nothing changes (and the fit and the left margin show blank, the top margin does not).
        ed->undoStack()->clear();
        textoptions::drive(cmd, [](QDialog *d) {
            QCOMPARE(field<QComboBox>(d, "textFit")->currentIndex(), -1);
            QVERIFY(field<QDoubleSpinBox>(d, "marginLeft")->value() < 0);
            QCOMPARE(field<QDoubleSpinBox>(d, "marginTop")->value(), 6.0);
        });
        QCOMPARE(ed->undoStack()->count(), 0);
        // "Leave the text as it is" is what the first box has: set, it goes to all three.
        textoptions::drive(cmd, [](QDialog *d) { field<QComboBox>(d, "textFit")->setCurrentIndex(0); });
        QCOMPARE(ed->undoStack()->count(), 1);
        for (int i = 0; i < 3; ++i) QCOMPARE(int(live(i)->autofit), int(TextItem::NoAutofit));
        for (int i = 0; i < 3; ++i) QCOMPARE(live(i)->insets.left(), 5.0 + i);   // (not set: each keeps its own)
        // A margin set to the first box's value goes to the others too.
        textoptions::drive(cmd, [](QDialog *d) { field<QDoubleSpinBox>(d, "marginLeft")->setValue(5); });
        for (int i = 0; i < 3; ++i) QCOMPARE(live(i)->insets.left(), 5.0);
    }

    // The Text Fit quick menu (ribbon commands and right-click menu): with a text box and a shape picked it offers each fit that works for at least one of them and sets it on those that can take it, in one step.
    void theTextFitMenuTakesWhatEachBoxCan()
    {
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 300, 100), QStringLiteral("One two three")));
        ed->addItem(box);
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(72, 300, 200, 100);
        shape->storyId = ed->doc()->createStory(QStringLiteral("Words"));
        ed->addItem(shape, false);
        ed->select(QStringList{box->id, shape->id});
        QTRY_VERIFY(w.act(QStringLiteral("fit.best"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("fit.grow"))->isEnabled() && w.act(QStringLiteral("fit.none"))->isChecked());
        ed->undoStack()->clear();
        w.act(QStringLiteral("fit.best"))->trigger();
        QCOMPARE(int(box->autofit), int(TextItem::BestFit));
        QVERIFY(shape->shrinks && shape->bestFit && !shape->growsBox);   // (Best Fit goes to the shape too)
        w.act(QStringLiteral("fit.shrink"))->trigger();
        QCOMPARE(int(box->autofit), int(TextItem::ShrinkOnOverflow));
        QVERIFY(shape->shrinks && !shape->bestFit && !shape->growsBox);
        w.act(QStringLiteral("fit.grow"))->trigger();
        QVERIFY(box->autofit == TextItem::GrowBox && shape->growsBox && !shape->shrinks);
        QCOMPARE(ed->undoStack()->count(), 3);
        // A shape alone has every choice a box has.
        ed->select(shape->id);
        QTRY_VERIFY(w.act(QStringLiteral("fit.best"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("fit.shrink"))->isEnabled() && w.act(QStringLiteral("fit.grow"))->isEnabled() && w.act(QStringLiteral("fit.grow"))->isChecked());
    }

    // The lengths of the box are in the unit the program is set to: 0.04 inch shows as that, 0.5 inch typed is 36 points, and in centimeters the same box shows centimeters.
    void theBoxMeasuresInTheProgramsUnit()
    {
        const jp::Unit was = Settings::get().unit();
        const auto restore = qScopeGuard([was] { Settings::get().setUnit(was); });
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 300, 100), QStringLiteral("One two three")));
        ed->addItem(box);
        ed->select(box->id);
        QAction *cmd = w.act(QStringLiteral("shape.textOptions"));
        QTRY_VERIFY(cmd->isEnabled());
        using textoptions::field;
        Settings::get().setUnit(jp::Unit::Inch);
        textoptions::drive(cmd, [](QDialog *d) {
            auto *left = field<QDoubleSpinBox>(d, "marginLeft");
            QVERIFY2(left->text().contains(QLatin1Char('"')) && left->text().startsWith(QStringLiteral("0.04")), qPrintable(left->text()));
            left->selectAll();
            QTest::keyClicks(left, QStringLiteral("0.5\""));
            left->interpretText();
            QCOMPARE(left->value(), 36.0);
        });
        QCOMPARE(static_cast<TextItem *>(ed->doc()->item(box->id))->insets.left(), 36.0);
        Settings::get().setUnit(jp::Unit::Centimeter);
        textoptions::drive(cmd, [](QDialog *d) { QVERIFY2(field<QDoubleSpinBox>(d, "marginLeft")->text().contains(QStringLiteral("cm")), qPrintable(field<QDoubleSpinBox>(d, "marginLeft")->text())); }, false);
    }

    // The boxes with words of a .pub written from `doc`, by the words they begin with.
    static QHash<QString, std::shared_ptr<jp::TextItem>> boxesThroughPub(const jp::Document &doc, const QString &path, std::shared_ptr<jp::Document> *back, QString *err)
    {
        QHash<QString, std::shared_ptr<jp::TextItem>> out;
        if (!jp::exportPublisher(doc, path, err)) return out;
        *back = jp::importPublisherFile(path, err);
        if (!*back) return out;
        for (const auto &it : (*back)->pages[0]->items)
            if (auto t = std::dynamic_pointer_cast<jp::TextItem>(it)) out.insert((*back)->storyDoc(t->storyId)->toPlainText().section(QLatin1Char(' '), 0, 0), t);
        return out;
    }

    // The columns of a text box and of a shape's words, and the space between them, are kept by a .pub, each box of a chain its own (#180).
    void pubKeepsTheColumnsOfWords()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        struct Case { const char *word; int columns; double gap; };
        const Case cases[] = {{"One", 1, 9}, {"Two", 2, 22}, {"Three", 3, 0}, {"Rectangle", 2, 14}, {"Oval", 2, 30}};
        double y = 20;
        for (const Case &c : cases) {
            const QString story = doc->createStory(QLatin1String(c.word) + QStringLiteral(" and more words for the columns to hold"));
            if (QLatin1String(c.word) == QLatin1String("Rectangle") || QLatin1String(c.word) == QLatin1String("Oval")) {
                auto s = std::make_shared<ShapeItem>();
                s->shape = QLatin1String(c.word) == QLatin1String("Oval") ? QStringLiteral("ellipse") : QStringLiteral("rect");
                s->rect = QRectF(36, y, 400, 90);
                s->columns = c.columns;
                s->columnGap = c.gap;
                s->storyId = story;
                doc->pages[0]->items.push_back(s);
            } else {
                auto t = std::make_shared<TextItem>();
                t->rect = QRectF(36, y, 400, 90);
                t->columns = c.columns;
                t->columnGap = c.gap;
                t->storyId = story;
                doc->pages[0]->items.push_back(t);
            }
            y += 110;
        }
        // (a chain of two boxes, two columns and then three)
        QStringList chain{QStringLiteral("Chain")};
        for (int i = 0; i < 200; ++i) chain << QStringLiteral("word");
        auto first = std::make_shared<TextItem>(), second = std::make_shared<TextItem>();
        first->rect = QRectF(36, y, 200, 60);
        second->rect = QRectF(300, y, 280, 60);
        first->storyId = second->storyId = doc->createStory(chain.join(QLatin1Char(' ')));
        first->nextId = second->id;
        first->columns = 2;
        first->columnGap = 12;
        second->columns = 3;
        second->columnGap = 18;
        doc->pages[0]->items.push_back(first);
        doc->pages[0]->items.push_back(second);

        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("columns.pub"));
        QString err;
        std::shared_ptr<Document> back;
        const auto boxes = boxesThroughPub(*doc, path, &back, &err);
        QVERIFY2(back, qPrintable(err));
        for (const Case &c : cases) {
            const auto t = boxes.value(QLatin1String(c.word));
            QVERIFY2(t, c.word);
            QVERIFY2(t->columns == c.columns, qPrintable(QStringLiteral("%1: %2 columns").arg(QLatin1String(c.word)).arg(t->columns)));
            if (c.columns > 1) QVERIFY2(std::abs(t->columnGap - c.gap) < 0.01, qPrintable(QStringLiteral("%1: gap %2").arg(QLatin1String(c.word)).arg(t->columnGap)));
        }
        QList<std::pair<int, double>> linked;
        for (const auto &it : back->pages[0]->items)
            if (auto t = std::dynamic_pointer_cast<TextItem>(it); t && back->storyDoc(t->storyId)->toPlainText().startsWith(QLatin1String("Chain"))) linked << std::pair(t->columns, std::round(t->columnGap));
        std::sort(linked.begin(), linked.end());
        QCOMPARE(linked, (QList<std::pair<int, double>>{{2, 12.0}, {3, 18.0}}));
        // The layout the file keeps of each box has the space plus 9524, as in the files of another program: 22 points, and the usual space of a box with one column.
        const QByteArray quill = cfb::readStream(path, QStringLiteral("Quill/QuillSub/CONTENTS"));
        for (const quint32 space : {quint32(22 * 12700), quint32(73152)}) {
            QByteArray field("\x0a\x22", 2);
            const quint32 value = qToLittleEndian(space + 9524);
            field.append(reinterpret_cast<const char *>(&value), 4);
            QVERIFY2(quill.contains(field), qPrintable(QString::number(space)));
        }
    }

    // A damaged file can ask for any number of columns: the most a box takes is 63, and the page is still drawn.
    void aPubFileWithTooManyColumnsOpens()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(36, 36, 400, 90);
        t->columns = 2;
        t->columnGap = 10;
        t->storyId = doc->createStory(QStringLiteral("Words in columns"));
        doc->pages[0]->items.push_back(t);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("many.pub"));
        QString err;
        std::shared_ptr<Document> back;
        QCOMPARE(boxesThroughPub(*doc, path, &back, &err).value(QStringLiteral("Words"))->columns, 2);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QByteArray bytes = file.readAll();
        const QByteArray two = QByteArray::fromHex("8c00020000008d00");
        QCOMPARE(bytes.count(two), 1);
        for (const auto &[count, want] : {std::pair("8c00ffffff7f8d00", 63), std::pair("8c00ffffffff8d00", 1), std::pair("8c00000000008d00", 1)}) {
            QByteArray changed = bytes;
            changed.replace(two, QByteArray::fromHex(count));
            QVERIFY(file.seek(0));
            QCOMPARE(file.write(changed), qint64(changed.size()));
            QVERIFY(file.flush());
            back = importPublisherFile(path, &err);
            QVERIFY2(back, qPrintable(err));
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = back.get();
            ctx.cache = &cache;
            int found = 0;
            for (const auto &it : back->pages[0]->items)
                if (auto box = std::dynamic_pointer_cast<TextItem>(it)) {
                    ++found;
                    QCOMPARE(box->columns, want);
                }
            QCOMPARE(found, 1);
            QVERIFY(!Renderer::renderToImage(ctx, 0, 0.5).isNull());
        }
    }

    // The Event Flyer, whose body is in two columns, saved as a .pub: nothing is said of columns, and the body has them when the file is opened.
    void theEventFlyerKeepsItsColumnsInAPub()
    {
        const auto doc = findTemplate(QStringLiteral("flyer-event"))->build(TemplateOptions());
        const TextItem *body = nullptr;
        for (const auto &it : doc->pages[0]->items)
            if (it->type() == ItemType::Text && static_cast<TextItem *>(it.get())->columns == 2) body = static_cast<TextItem *>(it.get());
        QVERIFY(body);
        const QString word = doc->storyDoc(body->storyId)->toPlainText().section(QLatin1Char(' '), 0, 0);
        QTemporaryDir dir;
        QString err;
        std::shared_ptr<Document> back;
        const auto got = boxesThroughPub(*doc, dir.filePath(QStringLiteral("flyer.pub")), &back, &err).value(word);
        QVERIFY2(got, qPrintable(err));
        QCOMPARE(got->columns, 2);
        QVERIFY(std::abs(got->columnGap - body->columnGap) < 0.01);
    }

    // A .pub save does not keep a box that doesn't break lines, or a centered block of words: it says so, only when a box has one, and a .jpub keeps both. Columns are kept.
    void aPubSaveNamesTheBoxSettingsItCantKeep()
    {
        const QString key = QStringLiteral("text boxes and shapes whose words don't break at the sides");
        auto lossesWith = [&](const std::function<void(TextItem &)> &set) {
            MainWindow w;
            auto box = std::static_pointer_cast<TextItem>(w.editor()->newTextBox(QRectF(72, 72, 400, 200), QStringLiteral("AAAA BBBB")));
            set(*box);
            w.editor()->addItem(box);
            return w.pubLosses().join(QLatin1Char('\n'));
        };
        QVERIFY2(!lossesWith([](TextItem &) {}).contains(key, Qt::CaseInsensitive), "a plain box");
        QCOMPARE(lossesWith([](TextItem &t) { t.columns = 2; }), lossesWith([](TextItem &) {}));
        QVERIFY2(lossesWith([](TextItem &t) { t.noWrap = true; }).contains(key, Qt::CaseInsensitive), "no wrap");
        QVERIFY2(lossesWith([](TextItem &t) { t.centerBlock = true; }).contains(key, Qt::CaseInsensitive), "center block");
    }

    // A .pub file has no place for a highlight: the save warning and Check Compatibility name it, and only when some text has one. EPUB keeps it as a
    // background, and the drawn page and the SVG show it.
    void everyFormatKeepsTheHighlightOrSaysItIsLost()
    {
        MainWindow w;
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 200), QStringLiteral("AAAA BBBB")));
        ed->addItem(box);
        auto namesHighlight = [&] {
            for (const QString &line : w.pubLosses())
                if (line.contains(QStringLiteral("highlight"))) return true;
            return false;
        };
        QVERIFY(!namesHighlight());
        markedBox(w);
        QVERIFY(namesHighlight());
        QTemporaryDir dir;
        // The save to .pub asks first, and the box names the highlight.
        QString said;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
            said = a.lost.join(QLatin1Char('\n'));
            return jp::LossyChoice::SaveAnyway;
        });
        const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("marked.pub")), true));
        QVERIFY2(said.contains(QStringLiteral("text highlight colors couldn't be saved to .pub"), Qt::CaseInsensitive), qPrintable(said));
        // EPUB
        QString err;
        const QString epubPath = dir.filePath(QStringLiteral("book.epub"));
        QVERIFY2(w.exportEpubTo(epubPath, QStringLiteral("Book"), QString(), false, &err), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(jp::readZip(bytesOf(epubPath), zip, &err));
        QString text;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it)
            if (it.key().endsWith(QStringLiteral(".xhtml"))) text += QString::fromUtf8(it.value());
        QVERIFY2(text.contains(QStringLiteral("<span style=\"background-color: #ffff00\">AAAA</span>")), qPrintable(text.left(600)));
        // The page drawn (the PDF, the images, and the HTML page are made from it) and the SVG.
        LayoutCache cache;
        PaintContext ctx;
        ctx.doc = ed->doc();
        ctx.cache = &cache;
        const QImage img = Renderer::renderToImage(ctx, 0, 1.0);
        int yellow = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) {
                const QColor c = img.pixelColor(x, y);
                if (c.red() > 200 && c.green() > 200 && c.blue() < 90) ++yellow;
            }
        QVERIFY(yellow > 100);
        const QString svgPath = dir.filePath(QStringLiteral("page.svg"));
        QVERIFY(w.exportSvgTo(svgPath, &err));
        QVERIFY(QString::fromUtf8(bytesOf(svgPath)).contains(QStringLiteral("#ffff00")));
    }

    // Copy Formatting carries a highlight, and Clear All Formatting takes it off.
    void copyFormattingCarriesAHighlightAndClearAllFormattingTakesItOff()
    {
        MainWindow w;
        Editor *ed = w.editor();
        auto box = markedBox(w);
        QTextDocument *story = ed->doc()->storyDoc(box->storyId);
        auto markOf = [&](int at) {
            QTextCursor c(story);
            c.setPosition(at + 1);
            return c.charFormat().stringProperty(tp::HighlightRefP);
        };
        const QString yellow = ColorRef::rgb(QColor(Qt::yellow)).toString();
        ed->beginTextEdit(box->id, 0);
        QTextCursor c = ed->cursor();
        c.setPosition(0);
        c.setPosition(4, QTextCursor::KeepAnchor);
        ed->setCursor(c);
        ed->copyFormatting();
        c.setPosition(5);
        c.setPosition(9, QTextCursor::KeepAnchor);
        ed->setCursor(c);
        QVERIFY(markOf(5).isEmpty());
        ed->pasteFormatting();
        QCOMPARE(markOf(5), yellow);
        c.setPosition(0);
        c.setPosition(9, QTextCursor::KeepAnchor);
        ed->setCursor(c);
        ed->clearFormatting();
        QVERIFY(markOf(0).isEmpty());
        QVERIFY(markOf(5).isEmpty());
        ed->endTextEdit();
    }

    // Text Options is the one box for how the words sit in a text box: everything in it is one step of Undo, the file keeps it, a shape is told what it can't do, and the old Text Fit
    // menus are gone.
    void textOptionsIsTheOneBoxForATextBoxAndAShape()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 300, 200), QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen")));
        ed->addItem(box);
        const QString id = box->id;
        auto live = [&] { return static_cast<TextItem *>(ed->doc()->item(id)); };
        ed->select(id);
        QAction *cmd = w.act(QStringLiteral("shape.textOptions"));
        QTRY_VERIFY(cmd->isEnabled());
        ed->undoStack()->clear();
        using textoptions::field;
        textoptions::drive(cmd, [](QDialog *d) {
            QVERIFY(textoptions::choiceOn(field<QComboBox>(d, "textFit"), 3));   // Best Fit is JeffPub's
            field<QComboBox>(d, "textAnchor")->setCurrentIndex(2);
            field<QCheckBox>(d, "textCenterBlock")->setChecked(true);
            field<QComboBox>(d, "textDirection")->setCurrentIndex(1);
            field<QComboBox>(d, "textFit")->setCurrentIndex(1);
            field<QDoubleSpinBox>(d, "marginLeft")->setValue(20);
            field<QDoubleSpinBox>(d, "marginTop")->setValue(11);
            field<QCheckBox>(d, "textWrap")->setChecked(false);
            field<QSpinBox>(d, "textColumns")->setValue(2);
            field<QDoubleSpinBox>(d, "columnSpacing")->setValue(14);
        });
        QCOMPARE(ed->undoStack()->count(), 1);
        QVERIFY(live()->valign == VAlign::Bottom && live()->centerBlock && live()->vertical && !live()->turnedBack && live()->noWrap);
        QCOMPARE(int(live()->autofit), int(TextItem::ShrinkOnOverflow));
        QCOMPARE(live()->insets.left(), 20.0);
        QCOMPARE(live()->insets.top(), 11.0);
        QCOMPARE(live()->insets.right(), 2.88);   // (what was not changed stays)
        QCOMPARE(live()->columns, 2);
        QCOMPARE(live()->columnGap, 14.0);
        // The quick commands set the same things through the same code, and the box shows them.
        w.act(QStringLiteral("tb.dir.r270"))->trigger();
        QVERIFY(live()->vertical && live()->turnedBack);
        QCOMPARE(ed->undoStack()->count(), 2);
        textoptions::drive(cmd, [](QDialog *d) { QCOMPARE(field<QComboBox>(d, "textDirection")->currentIndex(), 2); }, false);
        ed->undo();
        QVERIFY(live()->vertical && !live()->turnedBack);
        ed->undo();
        QVERIFY(live()->valign == VAlign::Top && !live()->vertical && !live()->noWrap && live()->columns == 1);
        ed->redo();
        // Saved and opened again through the program's own paths.
        const QString path = dir.filePath(QStringLiteral("opts.jpub"));
        QVERIFY(w.saveTo(path, true));
        MainWindow back;
        QVERIFY(back.openFile(path));
        const TextItem *got = firstTextBox(*back.editor()->doc());
        QVERIFY(got);
        QVERIFY(got->valign == VAlign::Bottom && got->centerBlock && got->vertical && got->noWrap && got->columns == 2 && got->insets.left() == 20.0);
        // The quick Text Fit menu is back, set through the same code; the Format Object page has no fit box of its own.
        for (const char *id : {"fit.best", "fit.shrink", "fit.grow", "fit.none", "tb.textFit"}) QVERIFY2(w.findChild<QAction *>(QLatin1String(id)), id);
        withDialog([&] { w.act(QStringLiteral("obj.format"))->trigger(); }, QStringLiteral("formatObjectDialog"), [&](QDialog *d) {
            QVERIFY(d->findChild<QPushButton *>(QStringLiteral("textOptionsButton")));
            for (QComboBox *c : d->findChildren<QComboBox *>()) QVERIFY(c->itemText(0) != QCoreApplication::translate("Dialogs", "Do Not Fit"));
        }, false);
        // A shape: shrinking, Best Fit, and the direction are on, as for a text box.
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(72, 400, 200, 100);
        shape->storyId = ed->doc()->createStory(QStringLiteral("Words"));
        ed->addItem(shape, true);
        ed->select(shape->id);
        QTRY_VERIFY(cmd->isEnabled());
        textoptions::drive(cmd, [](QDialog *d) {
            auto *fit = field<QComboBox>(d, "textFit");
            QVERIFY(textoptions::choiceOn(fit, 1) && textoptions::choiceOn(fit, 2) && textoptions::choiceOn(fit, 3));
            QVERIFY(field<QComboBox>(d, "textDirection")->isEnabled());
            QVERIFY(d->findChild<QLabel *>(QStringLiteral("textOptionsWhy"))->text().isEmpty());
        }, false);
    }

    // One way of setting the words of a box and of a shape (render/textbody.h): the same settings give the same lines, whichever kind of object holds the words.
    void aShapeAndATextBoxWithTheSameSettingsSetTheirWordsTheSame()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        const QString words = QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen");
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(72, 72, 240, 110);
        shape->insets = QMarginsF(6, 5, 9, 4);
        shape->valign = VAlign::Middle;
        shape->columns = 2;
        shape->columnGap = 14;
        shape->storyId = doc->createStory(QStringLiteral("shape"));
        QTextCursor(doc->storyDoc(shape->storyId)).insertText(words);
        auto box = std::make_shared<TextItem>();
        box->rect = shape->rect;
        box->insets = shape->insets;
        box->valign = shape->valign;
        box->stroke = shape->stroke;
        box->columns = 2;
        box->columnGap = 14;
        box->storyId = doc->createStory(QStringLiteral("box"));
        QTextCursor(doc->storyDoc(box->storyId)).insertText(words);
        LayoutCache cache;
        PaintContext ctx;
        ctx.doc = doc.get();
        ctx.cache = &cache;
        const StoryLayout *a = Renderer::shapeTextLayout(ctx, *shape, nullptr);
        const LayoutCache::FrameLayout b = cache.textFrame(*doc, *box, 1, ctx.opt);
        QVERIFY(a && b.layout);
        const auto linesA = a->lineInfo(0), linesB = b.layout->lineInfo(0);
        QVERIFY(linesA.size() > 4);
        QCOMPARE(linesA.size(), linesB.size());
        for (int i = 0; i < linesA.size(); ++i) QCOMPARE(linesA[i].rect, linesB[i].rect);
        // (Both are set from one body: the spec a shape and a box start from is the same.)
        const FrameSpec sa = Renderer::bodyOf(*doc, *shape).spec(), sb = Renderer::bodyOf(*doc, *box).spec();
        QCOMPARE(sa.size, sb.size);
        QCOMPARE(sa.insets, sb.insets);
        QCOMPARE(sa.columns, sb.columns);
        QCOMPARE(sa.gap, sb.gap);
        QCOMPARE(int(sa.valign), int(sb.valign));
    }

    void aShapeAndATextBoxNeedTheSameHeightForTheSameWords()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        const QString words = QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen");
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(72, 72, 150, 400);
        shape->storyId = doc->createStory(QStringLiteral("shape"));
        QTextCursor(doc->storyDoc(shape->storyId)).insertText(words);
        auto box = std::make_shared<TextItem>();
        box->rect = shape->rect;
        box->insets = shape->insets;
        box->stroke = shape->stroke;
        box->storyId = doc->createStory(QStringLiteral("box"));
        QTextCursor(doc->storyDoc(box->storyId)).insertText(words);
        LayoutCache cache;
        PaintContext ctx;
        ctx.doc = doc.get();
        ctx.cache = &cache;
        const double forShape = Renderer::bodyNeed(ctx, *shape), forBox = Renderer::bodyNeed(ctx, *box);
        QVERIFY(forBox > 60);   // (the words take several lines, and more than the least of 18 points)
        QCOMPARE(forShape, forBox);
        // Something with no words has no need.
        auto empty = std::make_shared<ShapeItem>();
        QCOMPARE(Renderer::bodyNeed(ctx, *empty), -1.0);
    }

    void theOneFitFunctionSetsWordsAtTheirSizeAtAStoredSizeInStepsAndByASearch()
    {
        auto doc = Document::blank(QSizeF(612, 792));
        auto box = std::make_shared<TextItem>();
        box->rect = QRectF(72, 72, 160, 30);
        box->storyId = doc->createStory(QStringLiteral("box"));
        QTextCursor(doc->storyDoc(box->storyId)).insertText(QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen"));
        const QVector<FrameSpec> specs{Renderer::bodyOf(*doc, *box).spec()};
        const QTextDocument *text = doc->storyDoc(box->storyId);
        auto run = [&](const FitRule &rule, double *scale, double *cut) {
            StoryLayout lay;
            LayoutEnv env = Renderer::layoutEnv(*doc);
            buildFitted(lay, text, specs, env, rule, scale, cut);
            return framesOverflow(lay, specs);
        };
        double scale = -1, cut = -1;
        QVERIFY(run(FitRule(), &scale, &cut));   // set at its size the words do not fit
        QCOMPARE(scale, 1.0);
        FitRule stored;
        stored.kind = FitRule::AsStored;
        stored.scale = 0.5;
        stored.cut = 10;
        run(stored, &scale, &cut);
        QCOMPARE(scale, 0.5);
        QCOMPARE(cut, 10.0);
        FitRule steps;
        steps.kind = FitRule::Steps;
        QVERIFY(!run(steps, &scale, &cut));
        QVERIFY(scale < 1.0);
        QVERIFY(qFuzzyCompare(scale, 0.925) || qFuzzyCompare(scale, 0.85) || qFuzzyCompare(scale, 0.775) || qFuzzyCompare(scale, 0.7) || qFuzzyCompare(scale, 0.625) || qFuzzyCompare(scale, 0.55)
                || qFuzzyCompare(scale, 0.475) || qFuzzyCompare(scale, 0.4) || qFuzzyCompare(scale, 0.325) || qFuzzyCompare(scale, 0.25));   // (a step of the program's)
        QCOMPARE(cut, 20.0);
        FitRule search;
        search.kind = FitRule::Search;
        QVERIFY(!run(search, &scale, &cut));
        QVERIFY(scale < 1.0 && scale > 0.05);
        // Best Fit may enlarge.
        box->rect = QRectF(72, 72, 400, 300);
        const QVector<FrameSpec> roomy{Renderer::bodyOf(*doc, *box).spec()};
        StoryLayout lay;
        LayoutEnv env = Renderer::layoutEnv(*doc);
        search.upTo = 8.0;
        double bigger = 0;
        buildFitted(lay, text, roomy, env, search, &bigger, nullptr);
        QVERIFY(bigger > 1.5 && !framesOverflow(lay, roomy));
    }

    void aShapesShrinkIsDrawnOnASlideInStepsAndOnAPageBySearch()
    {
        auto page = Document::blank(QSizeF(612, 792));
        auto slide = Document::blank(QSizeF(612, 792));
        slide->slideText = true;
        ShapeItem s;
        s.shrinks = true;
        s.rect = QRectF(0, 0, 100, 50);
        QCOMPARE(int(Renderer::bodyOf(*page, s).fit.kind), int(FitRule::Search));
        QCOMPARE(int(Renderer::bodyOf(*slide, s).fit.kind), int(FitRule::Steps));
        s.fitAsStored = true;
        s.fitScale = 0.8;
        s.fitLineCut = 20;
        const TextBody kept = Renderer::bodyOf(*slide, s);
        QCOMPARE(int(kept.fit.kind), int(FitRule::AsStored));
        QCOMPARE(kept.fit.scale, 0.8);
        QCOMPARE(kept.fit.cut, 20.0);
    }

    // ---- The words of a shape are set, fitted, and turned as a text box's are (one drawing path for words in shapes and boxes).
    void aShapesWordsTurnFromTheTextOptionsBoxAndReadDownOrUp()
    {
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto s = wordsInAShape(w, QRectF(72, 72, 260, 120), QStringLiteral("WWWWWWWW ........"));
        const QRectF room = s->rect;
        const Ink across = inkOfPage(*w.editor()->doc(), room);
        QVERIFY(across.dark > 50 && across.box.width() > across.box.height());
        const int steps = w.editor()->undoStack()->count();
        textOption(w, "textDirection", 1);
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        QVERIFY(s->vertical && !s->turnedBack);
        const Ink down = inkOfPage(*w.editor()->doc(), room);
        // (Down: the lines run top to bottom, so the heavy letters at the start are above the light dots.)
        QVERIFY2(down.box.height() > down.box.width(), "turned words are taller than wide");
        QVERIFY(down.above > down.below * 2);
        textOption(w, "textDirection", 2);
        QVERIFY(s->vertical && s->turnedBack);
        const Ink up = inkOfPage(*w.editor()->doc(), room);
        QVERIFY(up.box.height() > up.box.width());
        QVERIFY2(up.below > up.above * 2, "the words that read upward start at the bottom");
        textOption(w, "textDirection", 0);
        QVERIFY(!s->vertical && !s->turnedBack);
        const Ink back = inkOfPage(*w.editor()->doc(), room);
        QCOMPARE(back.box, across.box);
        // A click in the turned words lands in them: the caret position follows the line, not the page's horizontal.
        textOption(w, "textDirection", 1);
        const int first = w.canvas()->textPosAt(s->id, QPointF(room.right() - 4, room.top() + 6), -1, -1, -1);
        const int last = w.canvas()->textPosAt(s->id, QPointF(room.right() - 4, room.bottom() - 6), -1, -1, -1);
        QVERIFY2(first >= 0 && first < last, qPrintable(QStringLiteral("%1 then %2").arg(first).arg(last)));
    }

    void aShapesShrinkIsDrawnLikeATextBoxsAndBestFitGrowsTheWords()
    {
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QString words = QStringLiteral("The quick brown fox jumps over the lazy dog and keeps running far away from here");
        auto s = wordsInAShape(w, QRectF(72, 72, 120, 40), words);
        const QRectF room = s->rect;
        const double roomTop = room.top() * kShotScale, roomBottom = room.bottom() * kShotScale;
        // Leave the words as they are: only the lines the shape holds are shown (the rest wait for room).
        const Ink left = inkOfPage(*w.editor()->doc(), room);
        QVERIFY(left.dark > 0);
        // Shrink: drawn smaller, so that all the words are in the shape.
        textOption(w, "textFit", 1);
        QVERIFY(s->shrinks && !s->bestFit);
        const Ink shrunk = inkOfPage(*w.editor()->doc(), room);
        QVERIFY2(shrunk.box.top() >= roomTop - 1 && shrunk.box.bottom() <= roomBottom + 1, qPrintable(QStringLiteral("%1..%2 in %3..%4").arg(shrunk.box.top()).arg(shrunk.box.bottom()).arg(roomTop).arg(roomBottom)));
        QVERIFY2(shrunk.dark > left.dark * 1.3, qPrintable(QStringLiteral("%1 dark, %2 before").arg(shrunk.dark).arg(left.dark)));
        // Words that can never fit (a long word in a narrow shape) are drawn at the smallest size and do not hang the layout.
        auto u = wordsInAShape(w, QRectF(400, 72, 30, 20), QStringLiteral("Unbelievablylongwordthatcannotfitanywhere"));
        textOption(w, "textFit", 1);
        QVERIFY(u->shrinks);
        QVERIFY(inkOfPage(*w.editor()->doc(), u->rect).dark > 0);
    }

    void aShapesBestFitMakesTheWordsAsLargeAsTheShapeHoldsAndShrinkLeavesFittingWordsAlone()
    {
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        // Words that fit are left at their size by Shrink, and Best Fit makes them as large as the shape holds.
        auto t = wordsInAShape(w, QRectF(72, 300, 300, 200), QStringLiteral("Big"));
        textOption(w, "textFit", 1);
        const Ink fits = inkOfPage(*w.editor()->doc(), QRectF(72, 300, 300, 200));
        textOption(w, "textFit", 0);
        const Ink plain = inkOfPage(*w.editor()->doc(), QRectF(72, 300, 300, 200));
        QCOMPARE(fits.box, plain.box);
        textOption(w, "textFit", 3);
        QVERIFY(t->shrinks && t->bestFit);
        const Ink best = inkOfPage(*w.editor()->doc(), QRectF(72, 300, 300, 200));
        QVERIFY2(best.box.height() > plain.box.height() * 2, qPrintable(QStringLiteral("%1 against %2").arg(best.box.height()).arg(plain.box.height())));
        QVERIFY(best.box.bottom() <= 500 * kShotScale + 1 && best.box.right() <= (72 + 300) * kShotScale + 1);
        // Best Fit also shrinks: words too long for the shape are set smaller, to fit it.
        auto u = wordsInAShape(w, QRectF(400, 72, 120, 40), QStringLiteral("The quick brown fox jumps over the lazy dog and keeps running far away from here"));
        textOption(w, "textFit", 3);
        const Ink fitted = inkOfPage(*w.editor()->doc(), u->rect);
        QVERIFY(fitted.box.top() >= 72 * kShotScale - 1 && fitted.box.bottom() <= 112 * kShotScale + 1);
        QVERIFY(fitted.dark > 0);
    }

    void aShapesDirectionAndFitAreKeptByBothFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::setLossyStandIn([](const jp::LossyAsk &, bool *) { return jp::LossyChoice::SaveAnyway; });
        const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto s = wordsInAShape(w, QRectF(72, 72, 200, 120), QStringLiteral("Kept words"));
        textOption(w, "textDirection", 2);
        textOption(w, "textFit", 3);
        // .jpub keeps the shape as it is.
        {
            const QString path = dir.filePath(QStringLiteral("shape.jpub"));
            QVERIFY(w.saveTo(path, true));
            MainWindow back;
            QVERIFY(back.openFile(path));
            ShapeItem *got = nullptr;
            for (const auto &it : back.editor()->doc()->pages[0]->items)
                if (auto *sh = dynamic_cast<ShapeItem *>(it.get())) got = sh;
            QVERIFY(got);
            QVERIFY(got->vertical && got->turnedBack && got->shrinks && got->bestFit);
        }
        // .pub has the words in a text box over the shape: turned and fitted as the box is.
        {
            const QString path = dir.filePath(QStringLiteral("shape.pub"));
            QVERIFY(w.saveTo(path, true));
            MainWindow back;
            QVERIFY(back.openFile(path));
            TextItem *got = nullptr;
            for (const auto &it : back.editor()->doc()->pages[0]->items)
                if (auto *t = dynamic_cast<TextItem *>(it.get())) got = t;
            QVERIFY(got);
            QVERIFY2(got->vertical && got->turnedBack, "the direction is in the .pub file");
            QCOMPARE(int(got->autofit), int(TextItem::BestFit));
        }
    }

    // Publications of shapes with each direction and each fit, for a person to render and look at (JO_CASE_DIR names the folder; nothing is made without it).
    void shapeCasesForALook()
    {
        const QString dir = qEnvironmentVariable("JO_CASE_DIR");
        if (dir.isEmpty()) QSKIP("JO_CASE_DIR is not set");
        QDir().mkpath(dir);
        struct Case { QString words; int direction, fit; QSizeF size; };   // fit: 0 leave, 1 shrink, 3 Best Fit
        const QString lots = QStringLiteral("The quick brown fox jumps over the lazy dog while internationalization continues. ").repeated(3);
        const QString never = QStringLiteral("Unbelievablylongwordthatcannotfitanywhereatall");
        const QVector<QVector<Case>> sets = {
            {{QStringLiteral("Across: short words here"), 0, 0, {170, 100}}, {QStringLiteral("Down: short words here"), 1, 0, {170, 100}}, {QStringLiteral("Up: short words here"), 2, 0, {170, 100}},
             {QStringLiteral("Down, shrunk: ") + lots, 1, 1, {170, 100}}, {QStringLiteral("Up, shrunk: ") + lots, 2, 1, {170, 100}}, {QStringLiteral("Down and Best Fit"), 1, 3, {170, 100}}},
            {{QStringLiteral("Fits"), 0, 1, {170, 100}}, {lots.left(70), 0, 1, {170, 100}}, {lots, 0, 1, {170, 100}}, {never, 0, 1, {60, 40}},
             {QStringLiteral("Big"), 0, 3, {170, 100}}, {lots, 0, 3, {170, 100}}, {lots, 0, 0, {170, 100}}, {QStringLiteral("Big"), 0, 1, {170, 100}}, {lots.left(40), 0, 3, {170, 100}}}};
        for (int k = 0; k < sets.size(); ++k) {
            auto doc = Document::blank(QSizeF(612, 792));
            int i = 0;
            for (const Case &c : sets[k]) {
                auto sh = std::make_shared<ShapeItem>();
                sh->shape = i % 3 == 1 ? QStringLiteral("ellipse") : QStringLiteral("roundRect");
                sh->rect = QRectF(24 + (i % 3) * 190, 24 + (i / 3) * 150, c.size.width(), c.size.height());
                sh->fill = Fill::solid(ColorRef::rgb(QColor(0xdd, 0xee, 0xff)), 0);
                sh->storyId = doc->createStory(c.words);
                sh->setDirection(TextDirection(c.direction));
                sh->shrinks = c.fit != 0;
                sh->bestFit = c.fit == 3;
                doc->pages[0]->items.push_back(sh);
                ++i;
            }
            QString err;
            QVERIFY2(savePublication(*doc, QDir(dir).filePath(QStringLiteral("case-%1.jpub").arg(k + 1)), QImage(), &err), qPrintable(err));
        }
    }

    // A picture of the box for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
    void aTextOptionsPicture()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        QDir().mkpath(dir);
        jp::applyUiTheme(1);
        const auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
        MainWindow w;
        w.resize(1200, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 300, 200), QStringLiteral("One two three four five six seven eight nine ten")));
        box->autofit = TextItem::BestFit;
        ed->addItem(box);
        ed->select(box->id);
        textoptions::drive(w.act(QStringLiteral("shape.textOptions")), [&](QDialog *d) {
            textoptions::field<QSpinBox>(d, "textColumns")->setValue(2);
            QCoreApplication::processEvents();
            shotOf(d, QStringLiteral("pub-text-options"));
        }, false);
    }

    // A blank line selected by its paragraph mark (Shift+Right from its start) takes the size: the blank paragraph, not the one after it, is the one that changes.
    void aSelectedBlankLineTakesTheSizeItself()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->setDocument(oneSlide());
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 300), QStringLiteral("First.\n\n\nSecond.")));
        ed->addItem(box);
        ed->beginTextEdit(box->id, 0);
        QVERIFY(ed->isEditingText());
        QTextDocument *sd = ed->doc()->storyDoc(box->storyId);
        QCOMPARE(sd->blockCount(), 4);
        QTextCursor all = ed->cursor();
        all.select(QTextCursor::Document);
        ed->setCursor(all);
        ed->setFontSize(16);
        QTextCursor c = ed->cursor();
        c.setPosition(sd->findBlockByNumber(1).position());
        ed->setCursor(c);
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_Right, Qt::ShiftModifier);
        QVERIFY(ed->cursor().hasSelection());
        QCOMPARE(ed->cursor().selectionStart(), sd->findBlockByNumber(1).position());
        QCOMPARE(ed->cursor().selectionEnd(), sd->findBlockByNumber(2).position());
        ed->setFontSize(10);
        QCOMPARE(sd->findBlockByNumber(1).charFormat().fontPointSize(), 10.0);
        QCOMPARE(sd->findBlockByNumber(2).charFormat().fontPointSize(), 16.0);
        QCOMPARE(sd->findBlockByNumber(3).charFormat().fontPointSize(), 16.0);
        ed->endTextEdit();
    }
};

JP_TEST_CLASS(PubTextBoxTests)
#include "tst_pub_textbox.moc"
