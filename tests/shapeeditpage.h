// What JeffPub's and JeffDeck's tests share to measure where the words of a shape are drawn before the words are typed in, while they are, and after: a window of either program
// (both type in a shape through the page's own drawing), a shape with a marked word, and the picture of the page.
#pragma once

#include "app/editor.h"
#include "canvas/canvas.h"
#include "core/items.h"

#include <QImage>
#include <QTest>
#include <QTextCursor>
#include <algorithm>

namespace shapeedit {

struct Case {
    QString preset = QStringLiteral("rect");
    jp::VAlign anchor = jp::VAlign::Top;
    bool flipAcross = false, flipDown = false;
    double turn = 0;      // the shape turned, in degrees
    int direction = 0;    // the words' direction: 0 across, 1 turned 90, 2 turned 270
};

struct Offsets {
    int during = 9999, after = 9999;
    QRect before;   // where the marked word is drawn before the words are typed in
};

// The pure red pixels of a picture (the marked word).
inline QRect redBox(const QImage &img)
{
    QRect box;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const QRgb p = img.pixel(x, y);
            if (qRed(p) > 200 && qGreen(p) < 70 && qBlue(p) < 70) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
        }
    return box;
}

inline int farthest(const QRect &a, const QRect &b)
{
    if (a.isNull() || b.isNull()) return 9999;
    return std::max({std::abs(a.left() - b.left()), std::abs(a.top() - b.top()), std::abs(a.right() - b.right()), std::abs(a.bottom() - b.bottom())});
}

template<class Window> QRect markBox(Window &w)
{
    w.canvas()->viewport()->repaint();
    return redBox(w.canvas()->viewport()->grab().toImage());
}

// `w` shows one page that is empty. The shape is put on it with the words "Hi Mark" (the second word red, 24 points), set as `c` says, and measured.
template<class Window> Offsets measure(Window &w, const Case &c)
{
    Offsets out;
    jp::Editor *ed = w.editor();
    auto s = std::make_shared<jp::ShapeItem>();
    s->rect = QRectF(72, 100, 240, 120);
    s->shape = c.preset;
    s->fill = jp::Fill::solid(jp::ColorRef::rgb(Qt::white));
    s->stroke = jp::Stroke::none();
    s->storyId = ed->doc()->createStory(QStringLiteral("Hi Mark"));
    ed->addItem(s, false);
    ed->select(s->id);
    // The words' look is made as a person makes it: typed over, and formatted.
    ed->beginTextEdit(s->id, 0);
    QTextCursor all = ed->cursor();
    all.setPosition(0);
    all.setPosition(7, QTextCursor::KeepAnchor);
    ed->setCursor(all);
    ed->setFontSize(24);
    QTextCursor mark = ed->cursor();
    mark.setPosition(3);
    mark.setPosition(7, QTextCursor::KeepAnchor);
    ed->setCursor(mark);
    ed->setTextColor(jp::ColorRef::rgb(QColor(255, 0, 0)));
    ed->endTextEdit();
    s->valign = c.anchor;
    s->flipH = c.flipAcross;
    s->flipV = c.flipDown;
    s->rotation = c.turn;
    if (c.direction != 0) s->setDirection(c.direction == 1 ? jp::TextDirection::Rotate90 : jp::TextDirection::Rotate270);
    ed->select(s->id);
    QApplication::processEvents();
    const QRect before = markBox(w);
    out.before = before;
    if (before.isNull()) return out;
    ed->beginTextEdit(s->id, 0);
    QApplication::processEvents();
    const QRect during = markBox(w);
    QTextCursor end = ed->cursor();
    end.movePosition(QTextCursor::End);
    ed->setCursor(end);
    ed->editText([](QTextCursor &t) { t.insertText(QStringLiteral("x")); });
    ed->editText([](QTextCursor &t) { t.deletePreviousChar(); });
    ed->endTextEdit();
    QApplication::processEvents();
    const QRect after = markBox(w);
    out.during = farthest(before, during);
    out.after = farthest(before, after);
    return out;
}

} // namespace shapeedit
