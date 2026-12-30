// The text an input method is composing, as every view draws it (libs/base/text/composingtext.h).
#include "../testrunner.h"
#include "text/composingtext.h"

#include <QImage>
#include <QPainter>
#include <QtTest>

#include <limits>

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

    // The text and its marks come from another program: what is past a bound is left out, so that drawing them is never long work.
    void aVeryLongTextAndVeryManyMarksAreCut()
    {
        QList<QInputMethodEvent::Attribute> marks;
        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        for (int i = 0; i < 100000; ++i) marks.append(QInputMethodEvent::Attribute(QInputMethodEvent::TextFormat, i % 1000, 1, bold));
        marks.append(QInputMethodEvent::Attribute(QInputMethodEvent::Cursor, 1000000, 1));
        ComposingText c;
        QVERIFY(c.take(QInputMethodEvent(QString(1000000, QLatin1Char('m')), marks)));
        QVERIFY2(c.text().size() >= 1000 && c.text().size() <= 5000, qPrintable(QString::number(c.text().size())));
        QVERIFY2(c.marks().size() >= 100 && c.marks().size() <= 1000, qPrintable(QString::number(c.marks().size())));
        QVERIFY(c.caretRect(QRectF(20, 40, 1, 24), QRectF(0, 0, 300, 120), look()).isValid());
        // a character of two units is not cut in the middle
        for (const QString &before : {QString(), QStringLiteral("m")}) {
            c.take(QInputMethodEvent(before + QString::fromUtf8("\xF0\x9F\x98\x80").repeated(100000), {}));
            QVERIFY(!c.text().back().isHighSurrogate());
        }
    }

    // A mark that reaches outside the text is cut to it, and one with nothing in the text is left out.
    void marksOutsideTheTextAreCutToIt()
    {
        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        const int most = std::numeric_limits<int>::max(), least = std::numeric_limits<int>::min();
        const auto left = [&](int start, int length) {
            ComposingText c;
            c.take(QInputMethodEvent(QStringLiteral("abcdef"), {{QInputMethodEvent::TextFormat, start, length, bold}}));
            const QImage im = drawn(c, QRectF(20, 40, 1, 24), look());
            Q_UNUSED(im);
            return c.marks().isEmpty() ? QStringLiteral("none") : QStringLiteral("%1+%2").arg(c.marks().first().start).arg(c.marks().first().length);
        };
        QCOMPARE(left(1, 2), QStringLiteral("1+2"));
        QCOMPARE(left(-2, 5), QStringLiteral("0+3"));
        QCOMPARE(left(4, 100), QStringLiteral("4+2"));
        QCOMPARE(left(3, most), QStringLiteral("3+3"));
        for (const auto &[start, length] : {std::pair<int, int>{-5, 5}, {6, 1}, {most, most}, {least, 3}, {least, least}, {2, 0}, {4, -2}}) QCOMPARE(left(start, length), QStringLiteral("none"));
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
