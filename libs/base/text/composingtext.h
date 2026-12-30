#pragma once
// The text an input method is still composing (Chinese, Japanese, and Korean, or an accent made of two keys), for the views that draw their own text: the page of JeffWrite, the canvas of
// JeffPub and JeffDeck, and the cells of JeffCrunch. It is no part of the document until the input method commits it: it is drawn over the page at the caret, underlined, with the input
// method's own marks and caret, and what it covers is there again when it is gone.
#include <QColor>
#include <QFont>
#include <QInputMethodEvent>
#include <QList>
#include <QRectF>
#include <QString>

class QPainter;
class QTextLayout;

namespace jp {

class ComposingText {
public:
    // How the letters would look in the document, in the view's own pixels.
    struct Look {
        QFont font;
        QColor ink = Qt::black;
    };

    // What the event says is being composed now (nothing, for one that commits or gives up). True when the view has to be drawn again.
    bool take(const QInputMethodEvent &event);
    // Forgets the text. True when there was some.
    bool clear();
    // Before the caret goes somewhere else by a click: the input method commits what it has where the caret is still.
    void finish();
    bool active() const { return !m_text.isEmpty(); }
    QString text() const { return m_text; }
    QList<QInputMethodEvent::Attribute> marks() const { return m_marks; }   // the input method's formats, each inside the text

    // Draws the text from the caret on (`caret` is the document's own), in lines no wider than `bounds` (the part of the view that is seen), and moved to the left when the end of it would be outside.
    void paint(QPainter &p, const QRectF &caret, const QRectF &bounds, const Look &look) const;
    // Where the caret is in it, which the input method puts its list of words beside.
    QRectF caretRect(const QRectF &caret, const QRectF &bounds, const Look &look) const;

private:
    QPointF lay(QTextLayout *layout, const QRectF &caret, const QRectF &bounds) const;
    QRectF caretIn(const QTextLayout &layout, const QPointF &at) const;

    QString m_text;
    QList<QInputMethodEvent::Attribute> m_marks;
    int m_caret = 0;             // where the caret is in the text
    bool m_caretShown = true;
};

} // namespace jp
