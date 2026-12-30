// The text an input method is composing, as every view draws it (libs/base/text/composingtext.h).
#include "../testrunner.h"
#include "text/composingtext.h"

#include <QImage>
#include <QPainter>
#include <QtTest>

using jp::ComposingText;

class ShellComposingTests : public QObject
{
    Q_OBJECT

    static ComposingText::Look look()
    {
        ComposingText::Look l;
        l.font.setPixelSize(20);
        return l;
    }
    static QImage drawn(const ComposingText &c, const QRectF &caret, const ComposingText::Look &l)
    {
        QImage im(300, 120, QImage::Format_RGB32);
        im.fill(QColor(200, 220, 240));
        QPainter p(&im);
        c.paint(p, caret, im.rect(), l);
        return im;
    }
    // The box of what the paint changed.
    static QRect changed(const QImage &im)
    {
        QRect box;
        for (int y = 0; y < im.height(); ++y)
            for (int x = 0; x < im.width(); ++x)
                if (im.pixelColor(x, y) != QColor(200, 220, 240)) box = box.united(QRect(x, y, 1, 1));
        return box;
    }

private Q_SLOTS:
    void theWordsAreUnderlined()
    {
        ComposingText c;
        QVERIFY(c.take(QInputMethodEvent(QStringLiteral("aaaaaaaa"), {{QInputMethodEvent::Cursor, 0, 0}})));   // (no caret in it)
        const QImage im = drawn(c, QRectF(20, 40, 1, 24), look());
        const QRect box = changed(im);
        QVERIFY(box.left() >= 19 && box.width() > 40);
        int longest = 0;
        for (int y = box.top(); y <= box.bottom(); ++y)
            for (int x = box.left(), run = 0; x <= box.right(); ++x) {
                run = im.pixelColor(x, y).lightness() < 140 ? run + 1 : 0;
                longest = std::max(longest, run);
            }
        QVERIFY2(longest > box.width() * 8 / 10, qPrintable(QStringLiteral("%1 of %2").arg(longest).arg(box.width())));
        // light letters (on a dark shape) are on something dark
        ComposingText::Look white = look();
        white.ink = Qt::white;
        QVERIFY(drawn(c, QRectF(20, 40, 1, 24), white).pixelColor(box.left() + 2, box.top() + 2).lightness() < 100);
    }

    // At the right edge the words move to the left, and what is wider than the view goes on in more lines: all of it is seen.
    void theWordsStayInTheView()
    {
        ComposingText c;
        c.take(QInputMethodEvent(QStringLiteral("aaaaaaaa"), {}));
        const QRect right = changed(drawn(c, QRectF(280, 40, 1, 24), look()));
        QVERIFY(right.width() > 40 && right.right() < 300 && right.left() < 270);
        c.take(QInputMethodEvent(QString(60, QLatin1Char('m')), {}));
        const QRect lines = changed(drawn(c, QRectF(280, 10, 1, 24), look()));
        QVERIFY(lines.height() > 45);
        QVERIFY(c.caretRect(QRectF(280, 10, 1, 24), QRectF(0, 0, 300, 120), look()).top() > 30);
    }

    void nothingIsLeftWhenItIsGivenUp()
    {
        ComposingText c;
        QVERIFY(!c.take(QInputMethodEvent()));
        QVERIFY(c.take(QInputMethodEvent(QStringLiteral("a"), {})));
        QVERIFY(c.active());
        QVERIFY(c.take(QInputMethodEvent()));   // (the view is drawn again without it)
        QVERIFY(!c.active());
        QVERIFY(changed(drawn(c, QRectF(20, 40, 1, 24), look())).isEmpty());
        QCOMPARE(c.caretRect(QRectF(20, 40, 1, 24), QRectF(0, 0, 300, 120), look()), QRectF(20, 40, 1, 24));
    }
};

JP_TEST_CLASS(ShellComposingTests)
#include "tst_shell_composing.moc"
