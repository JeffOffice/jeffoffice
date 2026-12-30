#pragma once
// The text an input method is composing, in a view of an app (libs/base/text/composingtext.h): drawn at the caret and no part of the document until it is committed. Run through the page of
// JeffWrite, the canvas of JeffPub and JeffDeck, and the cells of JeffCrunch. The words are Latin letters, which every machine has: a view does not ask what script they are.
#include <QAbstractScrollArea>
#include <QImage>
#include <QInputMethodEvent>
#include <QtTest>

#include <functional>

namespace jp::testing {

inline void compose(QWidget *view, const QString &words, int caret = -1)
{
    QList<QInputMethodEvent::Attribute> marks;
    if (caret >= 0) marks.append(QInputMethodEvent::Attribute(QInputMethodEvent::Cursor, caret, 1));
    QInputMethodEvent e(words, marks);
    QCoreApplication::sendEvent(view, &e);
}

inline QRect inputCaret(QWidget *view) { return view->inputMethodQuery(Qt::ImCursorRectangle).toRect(); }

// `text` gives what the document holds where the caret is. The caret stands with nothing after it in the line.
inline void composingIsDrawnUntilItIsCommitted(QAbstractScrollArea *view, const std::function<QString()> &text)
{
    const QString before = text();
    const QRect caret = inputCaret(view);
    QVERIFY(caret.isValid());
    // The part of the view after the caret (which blinks), as wide as the words can be. (The caret is given in the whole view, rulers and all.)
    const QRect beside = QRect(caret.right() + 4, caret.top(), 60, std::max(8, caret.height())).translated(-view->viewport()->pos());
    auto shot = [&] { return view->viewport()->grab(beside).toImage().convertToFormat(QImage::Format_RGB32); };
    const QImage empty = shot();

    compose(view, QStringLiteral("mmmmmmmm"));
    QVERIFY(shot() != empty);
    QCOMPARE(text(), before);
    // The input method is told where the caret is in what it composes: at the end, or where it says.
    const QRect atEnd = inputCaret(view);
    QVERIFY2(atEnd.left() > caret.left() + 20, qPrintable(QStringLiteral("%1 then %2").arg(caret.left()).arg(atEnd.left())));
    compose(view, QStringLiteral("mmmmmmmm"), 2);
    QVERIFY(inputCaret(view).left() < atEnd.left());

    // Given up: the view is as it was.
    compose(view, QString());
    QCOMPARE(shot(), empty);
    QCOMPARE(text(), before);
    QCOMPARE(inputCaret(view), caret);

    // Committed: the words are in the document once.
    compose(view, QStringLiteral("mm"));
    QInputMethodEvent commit;
    commit.setCommitString(QStringLiteral("nn"));
    QCoreApplication::sendEvent(view, &commit);
    QTRY_COMPARE(text(), before + QStringLiteral("nn"));
}

} // namespace jp::testing
