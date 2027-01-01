// Where a word of a shape is drawn on the page just before the words are typed in, while they are, and just after: the editor must put its words where the page draws them.

#include "../applookguard.h"
#include "../isolatesettings.h"
#include "../shapesgallerychecks.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "app/shapetextedit.h"
#include "app/theme.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "core/pictureops.h"
#include "core/textboxops.h"
#include "core/writedoc.h"
#include "flow/flowdocument.h"
#include "office/package.h"

#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QImage>
#include <QMimeData>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

using namespace jp;
using namespace jp::write;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray makeDocx()
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t>Page text</w:t></w:r></w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// The pure red pixels of a picture (the marked word; the faint red under the editor's back is not pure).
QRect redBox(const QImage &img)
{
    QRect box;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const QRgb p = img.pixel(x, y);
            if (qRed(p) > 200 && qGreen(p) < 70 && qBlue(p) < 70) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
        }
    return box;
}

int farthest(const QRect &a, const QRect &b)
{
    if (a.isNull() || b.isNull()) return 9999;
    return std::max({std::abs(a.left() - b.left()), std::abs(a.top() - b.top()), std::abs(a.right() - b.right()), std::abs(a.bottom() - b.bottom())});
}

// The rows of pure red a picture holds, one band for each line of red words: where each starts and ends.
QVector<QPair<int, int>> redLines(const QImage &img)
{
    QVector<QPair<int, int>> out;
    int from = -1;
    for (int y = 0; y <= img.height(); ++y) {
        bool any = false;
        for (int x = 0; y < img.height() && x < img.width() && !any; ++x) {
            const QRgb p = img.pixel(x, y);
            any = qRed(p) > 200 && qGreen(p) < 70 && qBlue(p) < 70;
        }
        if (any && from < 0) from = y;
        if (!any && from >= 0) {
            out << qMakePair(from, y - 1);
            from = -1;
        }
    }
    return out;
}

// How far the lines moved: the baseline (the lower edge of words with no tails) and the top of the letters (9999: not the same number of lines).
struct LinesMoved {
    int baseline = 9999, top = 9999;
};
LinesMoved linesMoved(const QVector<QPair<int, int>> &a, const QVector<QPair<int, int>> &b)
{
    LinesMoved m;
    if (a.isEmpty() || a.size() != b.size()) return m;
    m.baseline = m.top = 0;
    for (int i = 0; i < a.size(); ++i) {
        m.top = std::max(m.top, std::abs(a[i].first - b[i].first));
        m.baseline = std::max(m.baseline, std::abs(a[i].second - b[i].second));
    }
    return m;
}

struct Case {
    QString preset = QStringLiteral("rect");
    int anchor = 0;   // 0 top, 1 middle, 2 bottom
    bool flipAcross = false, flipDown = false;
    double turn = 0;   // the shape turned, in degrees
    int direction = 0;   // the words' direction: 0 across, 1 turned 90, 2 turned 270
    double zoom = 1.0;   // the view's zoom
    QString bodyFont;    // the document's font for words that name none (empty: as it is)
};

} // namespace

class WriteShapeEditTests : public QObject {
    Q_OBJECT

    static QRect markBox(WriteWindow &w)
    {
        w.view()->refresh();
        w.view()->viewport()->repaint();
        return redBox(w.view()->viewport()->grab().toImage());
    }

public:
    struct Offsets {
        int during = 9999, after = 9999;
    };
    static Offsets measure(const Case &c)
    {
        Offsets out;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        if (insertShapeAt(*doc, at, c.preset, QPointF(100, 100), QPointF(340, 220)) != PictureResult::Ok) return out;
        w.view()->setZoom(c.zoom);
        w.view()->refresh();
        w.view()->selectPicture(0);
        // The words, made in the editor: the second word in pure red.
        if (!w.view()->beginShapeTextEdit()) return out;
        ShapeTextEdit *edit = w.view()->shapeEditor();
        edit->textCursor().insertText(QStringLiteral("Hi Mark"));
        edit->selectAll();
        edit->setFontSizePt(24);
        QTextCursor mark(edit->document());
        mark.setPosition(3);
        mark.setPosition(7, QTextCursor::KeepAnchor);
        edit->setTextCursor(mark);
        edit->setColor(QColor(255, 0, 0));
        if (!w.view()->endShapeTextEdit(true)) return out;
        // How the shape sets them.
        office::TextBodyOptions options = textBoxOptions(*doc, 0);
        const bool anchorChanges = options.anchor != c.anchor;   // (a shape's words are centered until they are set otherwise)
        options.anchor = c.anchor;
        if (anchorChanges && !setTextBoxOptions(*doc, 0, options)) return out;
        if (c.direction != 0 && !setTextBoxDirection(*doc, 0, c.direction == 1 ? TextDirection::Rotate90 : TextDirection::Rotate270)) return out;
        if (c.flipAcross && !flipObject(*doc, 0, true)) return out;
        if (c.flipDown && !flipObject(*doc, 0, false)) return out;
        if (c.turn != 0 && !setShapeRotation(*doc, 0, c.turn)) return out;
        if (!c.bodyFont.isEmpty()) doc->flow().env.fonts.body = c.bodyFont;
        w.view()->refresh();
        w.view()->selectPicture(0);
        const QRect before = markBox(w);
        if (before.isNull() || !w.view()->beginShapeTextEdit()) return out;
        const QRect during = markBox(w);
        ShapeTextEdit *edit2 = w.view()->shapeEditor();
        QTest::keyClicks(edit2, QStringLiteral("x"));
        QTest::keyClick(edit2, Qt::Key_Backspace);
        if (!w.view()->endShapeTextEdit(true)) return out;
        const QRect after = markBox(w);
        out.during = farthest(before, during);
        out.after = farthest(before, after);
        return out;
    }

    // A shape holding several lines of red words (paragraphs, or one paragraph that wraps): each line's top and bottom before, while the words are typed in, and after.
    struct LineOffsets {
        int lines = 0, duringLines = 0, afterLines = 0, columnsInUse = 0;
        LinesMoved during, after;
    };
    static LineOffsets measureLines(const QString &text, double sizePt, int anchor, double zoom, int columns = 1)
    {
        LineOffsets out;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        if (insertShapeAt(*doc, at, QStringLiteral("rect"), QPointF(100, 100), QPointF(340, 280)) != PictureResult::Ok) return out;
        w.view()->setZoom(zoom);
        w.view()->refresh();
        w.view()->selectPicture(0);
        if (!w.view()->beginShapeTextEdit()) return out;
        ShapeTextEdit *edit = w.view()->shapeEditor();
        edit->textCursor().insertText(text);
        edit->selectAll();
        edit->setFontSizePt(sizePt);
        edit->setColor(QColor(255, 0, 0));
        if (!w.view()->endShapeTextEdit(true)) return out;
        office::TextBodyOptions options = textBoxOptions(*doc, 0);
        options.anchor = anchor;
        options.columns = columns;
        if (columns > 1) options.columnSpacing = 10;
        if ((options.anchor != textBoxOptions(*doc, 0).anchor || columns > 1) && !setTextBoxOptions(*doc, 0, options)) return out;
        w.view()->refresh();
        w.view()->selectPicture(0);
        const auto lineBands = [&w] {
            w.view()->refresh();
            w.view()->viewport()->repaint();
            return redLines(w.view()->viewport()->grab().toImage());
        };
        const QVector<QPair<int, int>> before = lineBands();
        if (before.size() < 3 || !w.view()->beginShapeTextEdit()) return out;
        out.lines = int(before.size());
        ShapeTextEdit *edit2 = w.view()->shapeEditor();
        if (columns > 1) edit2->setSpellCheck(nullptr);   // (its red waves under the words are rows of red as well)
        const QVector<QPair<int, int>> during = lineBands();
        out.columnsInUse = edit2->columnsInUse();
        QTest::keyClicks(edit2, QStringLiteral("x"));
        QTest::keyClick(edit2, Qt::Key_Backspace);
        if (!w.view()->endShapeTextEdit(true)) return out;
        out.duringLines = int(during.size());
        const QVector<QPair<int, int>> after = lineBands();
        out.afterLines = int(after.size());
        out.during = linesMoved(before, during);
        out.after = linesMoved(before, after);
        return out;
    }

    std::unique_ptr<jptest::AppLookGuard> m_look;

private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
        m_look = std::make_unique<jptest::AppLookGuard>();
        jp::applyUiTheme(0);   // (the app always has its style sheet)
    }
    void cleanupTestCase() { m_look.reset(); }   // (the tests after this class see the look they had)

    void theMarkedWordStaysWhereThePageDrawsItWhileTheWordsAreTypedIn_data()
    {
        QTest::addColumn<QString>("preset");
        QTest::addColumn<int>("anchor");
        QTest::addColumn<bool>("flipAcross");
        QTest::addColumn<bool>("flipDown");
        QTest::addColumn<double>("turn");
        QTest::addColumn<int>("direction");
        QTest::addColumn<double>("zoom");
        QTest::addColumn<int>("allowed");
        const QString rect = QStringLiteral("rect");
        QTest::newRow("plain top") << rect << 0 << false << false << 0.0 << 0 << 1.0 << 2;
        QTest::newRow("plain middle") << rect << 1 << false << false << 0.0 << 0 << 1.0 << 2;
        QTest::newRow("plain bottom") << rect << 2 << false << false << 0.0 << 0 << 1.0 << 2;
        QTest::newRow("flipped across, top") << rect << 0 << true << false << 0.0 << 0 << 1.0 << 2;
        QTest::newRow("flipped across, middle") << rect << 1 << true << false << 0.0 << 0 << 1.0 << 2;
        QTest::newRow("flipped down, top") << rect << 0 << false << true << 0.0 << 0 << 1.0 << 4;
        QTest::newRow("flipped down, middle") << rect << 1 << false << true << 0.0 << 0 << 1.0 << 4;
        QTest::newRow("flipped down, bottom") << rect << 2 << false << true << 0.0 << 0 << 1.0 << 4;
        QTest::newRow("shape turned 90, top") << rect << 0 << false << false << 90.0 << 0 << 1.0 << 4;
        QTest::newRow("shape turned 90, middle") << rect << 1 << false << false << 90.0 << 0 << 1.0 << 4;
        QTest::newRow("shape turned 30, top") << rect << 0 << false << false << 30.0 << 0 << 1.0 << 4;
        QTest::newRow("shape turned 30, middle") << rect << 1 << false << false << 30.0 << 0 << 1.0 << 4;
        QTest::newRow("shape turned 30 and flipped down, middle") << rect << 1 << false << true << 30.0 << 0 << 1.0 << 4;
        QTest::newRow("shape turned 315 and flipped across, bottom") << rect << 2 << true << false << 315.0 << 0 << 1.0 << 4;
        QTest::newRow("words turned 90, top") << rect << 0 << false << false << 0.0 << 1 << 1.0 << 8;
        QTest::newRow("words turned 90, middle") << rect << 1 << false << false << 0.0 << 1 << 1.0 << 8;
        QTest::newRow("words turned 270, bottom") << rect << 2 << false << false << 0.0 << 2 << 1.0 << 8;
        QTest::newRow("ellipse, middle") << QStringLiteral("ellipse") << 1 << false << false << 0.0 << 0 << 1.0 << 2;
        QTest::newRow("zoom 50, plain top") << rect << 0 << false << false << 0.0 << 0 << 0.5 << 2;
        QTest::newRow("zoom 50, plain middle") << rect << 1 << false << false << 0.0 << 0 << 0.5 << 2;
        QTest::newRow("zoom 50, ellipse, middle") << QStringLiteral("ellipse") << 1 << false << false << 0.0 << 0 << 0.5 << 2;
        QTest::newRow("zoom 200, plain top") << rect << 0 << false << false << 0.0 << 0 << 2.0 << 2;
        QTest::newRow("zoom 200, plain middle") << rect << 1 << false << false << 0.0 << 0 << 2.0 << 2;
        QTest::newRow("zoom 200, ellipse, middle") << QStringLiteral("ellipse") << 1 << false << false << 0.0 << 0 << 2.0 << 2;
        QTest::newRow("arrow flipped across, middle") << QStringLiteral("rightArrow") << 1 << true << false << 0.0 << 0 << 1.0 << 2;
    }
    void theMarkedWordStaysWhereThePageDrawsItWhileTheWordsAreTypedIn()
    {
        QFETCH(QString, preset);
        QFETCH(int, anchor);
        QFETCH(bool, flipAcross);
        QFETCH(bool, flipDown);
        QFETCH(double, turn);
        QFETCH(int, direction);
        QFETCH(double, zoom);
        QFETCH(int, allowed);
        Case c;
        c.preset = preset;
        c.anchor = anchor;
        c.flipAcross = flipAcross;
        c.flipDown = flipDown;
        c.turn = turn;
        c.direction = direction;
        c.zoom = zoom;
        const Offsets o = measure(c);
        qInfo("OFFSET write | %s | during %d px | after %d px", QTest::currentDataTag(), o.during, o.after);
        QVERIFY2(o.during < 9999, "no red word was drawn, or no editor opened");
        // (A negative limit is a place where the editor still sets the words elsewhere than the page does: it is measured, and listed in the notes of the slice.)
        QVERIFY2(allowed < 0 || o.during <= allowed, qPrintable(QStringLiteral("the word moved %1 px when the words were typed in").arg(o.during)));
        QVERIFY2(o.after <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(o.after)));
    }

    void wordsThatNameNoTypefaceAreSetInThePagesFontWhileTheyAreTypedIn_data()
    {
        QTest::addColumn<int>("installed");   // whether this computer has the document's body font: 1 yes, 0 no, -1 as it is
        QTest::newRow("as it is") << -1;
        QTest::newRow("body font installed") << 1;
        QTest::newRow("body font missing") << 0;
    }
    void wordsThatNameNoTypefaceAreSetInThePagesFontWhileTheyAreTypedIn()
    {
        // (The words name no typeface: the page draws them in the document's font for body text, and the editor must too, or the word is wider and further along.
        // When this computer lacks that font the page draws them in its stand-in, and so must the editor.)
        QFETCH(int, installed);
        Case c;
        c.anchor = 1;
        c.bodyFont = QStringLiteral("DejaVu Serif");
        struct Restore {
            ~Restore() { jp::overrideFamilyForTest(QStringLiteral("DejaVu Serif"), -1); }
        } restore;
        if (installed >= 0) jp::overrideFamilyForTest(c.bodyFont, installed);
        const Offsets o = measure(c);
        qInfo("OFFSET write | no typeface | during %d px | after %d px", o.during, o.after);
        QVERIFY2(o.during < 9999, "no red word was drawn, or no editor opened");
        QVERIFY2(o.during <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were typed in").arg(o.during)));
        QVERIFY2(o.after <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(o.after)));
    }

    void undoStepsAndTheWordsGivenBackKeepTheirOwnLineHeights()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        QVERIFY(insertShapeAt(*doc, at, QStringLiteral("rect"), QPointF(100, 100), QPointF(340, 280)) == PictureResult::Ok);
        w.view()->refresh();
        w.view()->selectPicture(0);
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        edit->textCursor().insertText(QStringLiteral("one\ntwo\nthree"));
        edit->selectAll();
        edit->setFontSizePt(20);
        QTextCursor end(edit->document());
        end.movePosition(QTextCursor::End);
        edit->setTextCursor(end);
        const auto lineHeights = [](const QTextDocument *d) {
            QVector<double> out;
            for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) out << b.blockFormat().lineHeight() + 1000 * b.blockFormat().lineHeightType();
            return out;
        };
        // (While the words are typed in, each paragraph has the height the page gives its lines; what is given back has the heights it began with.)
        QVERIFY(lineHeights(edit->document()).first() > 1000);
        const std::unique_ptr<QTextDocument> copy = edit->snapshot();
        for (double v : lineHeights(copy.get())) QCOMPARE(v, 0.0);
        const QString words = edit->document()->toPlainText();
        QTest::keyClicks(edit, QStringLiteral("x"));
        QCOMPARE(edit->document()->toPlainText(), words + QStringLiteral("x"));
        QVERIFY(edit->document()->isUndoAvailable());
        edit->undo();
        QCOMPARE(edit->document()->toPlainText(), words);   // (one step: the heights are not a step of their own)
        QVERIFY(edit->document()->isRedoAvailable());
        edit->redo();
        QCOMPARE(edit->document()->toPlainText(), words + QStringLiteral("x"));
        QVERIFY(w.view()->endShapeTextEdit(true));
        bool tooBig = false;
        const std::unique_ptr<QTextDocument> kept = textBoxStory(*doc, 0, &tooBig);
        QVERIFY(kept);
        for (double v : lineHeights(kept.get())) QCOMPARE(v, 0.0);
    }

public:
    // A window with a shape in it and its editor open (null: it did not open).
    static ShapeTextEdit *openEditor(WriteWindow &w)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        if (insertShapeAt(*doc, at, QStringLiteral("rect"), QPointF(100, 100), QPointF(340, 280)) != PictureResult::Ok) return nullptr;
        w.view()->refresh();
        w.view()->selectPicture(0);
        return w.view()->beginShapeTextEdit() ? w.view()->shapeEditor() : nullptr;
    }
    // Each paragraph's line height (and kind), and where the words start in the editor.
    static QVector<double> linesOf(const ShapeTextEdit *edit)
    {
        QVector<double> out;
        for (QTextBlock b = edit->document()->begin(); b.isValid(); b = b.next()) out << b.blockFormat().lineHeight() << b.blockFormat().lineHeightType();
        out << edit->viewport()->y();
        return out;
    }
    static QString words(int paragraphs, int length)
    {
        QString out;
        for (int p = 0; p < paragraphs; ++p) {
            if (p) out += QLatin1Char('\n');
            for (int i = 0; i < length; ++i) out += QStringLiteral("word ");
        }
        return out;
    }

private Q_SLOTS:
    void aKeyLaysOutOnlyTheParagraphItTouches()
    {
        WriteWindow w;
        ShapeTextEdit *edit = openEditor(w);
        QVERIFY(edit);
        // (A story of 300 paragraphs, one of them longer than the editor sets lines for.)
        QString story;
        for (int i = 0; i < 300; ++i) story += (i == 150 ? QString(5000, QLatin1Char('m')) : QStringLiteral("line %1 of many").arg(i)) + (i < 299 ? QStringLiteral("\n") : QString());
        const int begun = edit->paragraphsLaidOut();
        edit->selectAll();
        edit->textCursor().insertText(story);
        QVERIFY(edit->document()->blockCount() == 300);
        const auto at = [edit](int block, int offset) {
            QTextCursor c(edit->document()->findBlockByNumber(block));
            c.setPosition(c.position() + offset);
            edit->setTextCursor(c);
        };
        const auto keys = [&](int block, int count) {
            at(block, 2);
            const int before = edit->paragraphsLaidOut();
            QTest::keyClicks(edit, QString(count, QLatin1Char('x')));
            return edit->paragraphsLaidOut() - before;
        };
        QVERIFY(edit->paragraphsLaidOut() - begun <= 300);   // (the words given: each paragraph once)
        QCOMPARE(keys(7, 5), 5);                      // (a key: its paragraph, and no other)
        QCOMPARE(keys(299, 5), 5);
        QCOMPARE(keys(150, 5), 0);                    // (too long for the lines to be set: Qt's own, no layout of the page's)
        at(7, 3);
        const int before = edit->paragraphsLaidOut();
        QTest::keyClick(edit, Qt::Key_Return);        // (a paragraph made two)
        QCOMPARE(edit->paragraphsLaidOut() - before, 2);
        QVERIFY(w.view()->endShapeTextEdit(false));
    }

    void theLinesAfterAnEditAreThoseOfAFreshEditorOnTheSameWords_data()
    {
        QTest::addColumn<int>("edit");
        QTest::newRow("a letter larger") << 0;
        QTest::newRow("a letter larger in a paragraph that wraps") << 1;
        QTest::newRow("several paragraphs pasted") << 2;
        QTest::newRow("Return in the middle of a paragraph") << 3;
        QTest::newRow("Return in the middle of a paragraph that wraps") << 4;
        QTest::newRow("Delete across two paragraphs") << 5;
        QTest::newRow("Backspace joins two paragraphs") << 6;
        QTest::newRow("the first paragraph made larger") << 7;
        QTest::newRow("a paragraph grown past the limit") << 8;
    }
    void theLinesAfterAnEditAreThoseOfAFreshEditorOnTheSameWords()
    {
        QFETCH(int, edit);
        WriteWindow w;
        ShapeTextEdit *e = openEditor(w);
        QVERIFY(e);
        // (Four paragraphs: one line, wrapped, one line, wrapped.)
        e->textCursor().insertText(QStringLiteral("one line\n") + words(1, 30) + QStringLiteral("\nshort\n") + words(1, 25));
        QTextDocument *d = e->document();
        const auto at = [&](int block, int offset, int to = -1, int toOffset = 0) {
            QTextCursor c(d->findBlockByNumber(block));
            c.setPosition(c.position() + offset);
            if (to >= 0) c.setPosition(d->findBlockByNumber(to).position() + toOffset, QTextCursor::KeepAnchor);
            e->setTextCursor(c);
        };
        const int base = d->availableUndoSteps();
        const QString before = d->toPlainText();
        const QVector<double> beforeLines = linesOf(e);
        switch (edit) {
        case 0: at(0, 1, 0, 3); e->setFontSizePt(30); break;
        case 1: at(1, 10, 1, 13); e->setFontSizePt(40); break;
        case 2: at(2, 2); e->textCursor().insertText(QStringLiteral("a\nb b b\n") + words(1, 12) + QStringLiteral("\nc")); break;
        case 3: at(0, 4); QTest::keyClick(e, Qt::Key_Return); break;
        case 4: at(1, 40); QTest::keyClick(e, Qt::Key_Return); break;
        case 5: at(1, 100, 2, 3); QTest::keyClick(e, Qt::Key_Delete); break;
        case 6: at(2, 0); QTest::keyClick(e, Qt::Key_Backspace); break;
        case 7: at(0, 0, 0, 8); e->setFontSizePt(60); break;
        default: at(2, 2); e->textCursor().insertText(QString(4500, QLatin1Char('m'))); break;
        }
        const QVector<double> live = linesOf(e);
        const QString text = d->toPlainText();
        // (Undo takes back every step it is given: the editor does not add one of its own while it does.)
        {
            int presses = 0;
            while (d->availableUndoSteps() > base && presses < 40) {
                d->undo();
                ++presses;
            }
            QVERIFY2(presses < 40, "Undo never came to an end");
            QCOMPARE(d->toPlainText(), before);
            QCOMPARE(linesOf(e), beforeLines);
            for (int again = 0; again < presses; ++again) d->redo();
            QCOMPARE(d->toPlainText(), text);
            QCOMPARE(linesOf(e), live);
        }
        QVERIFY(w.view()->endShapeTextEdit(true));
        QVERIFY(w.view()->beginShapeTextEdit());
        e = w.view()->shapeEditor();
        QVERIFY(e);
        QCOMPARE(e->document()->toPlainText(), text);
        QVector<double> fresh = linesOf(e), typed = live;
        if (edit == 8) fresh[4] = fresh[5] = typed[4] = typed[5] = 0;   // (a paragraph that long keeps the heights it had, a fresh editor gives it Qt's own)
        QCOMPARE(fresh, typed);
        QVERIFY(w.view()->endShapeTextEdit(false));
    }

    void theLinesOfTheEditorAreNotInTheSavedFile()
    {
        WriteWindow w;
        ShapeTextEdit *e = openEditor(w);
        QVERIFY(e);
        e->textCursor().insertText(QStringLiteral("one line\n") + words(1, 30) + QStringLiteral("\nlast"));
        QTextCursor c(e->document());
        c.setPosition(2);
        c.setPosition(5, QTextCursor::KeepAnchor);
        e->setTextCursor(c);
        e->setFontSizePt(30);
        QVERIFY(linesOf(e).size() > 4);
        QVERIFY(e->document()->begin().blockFormat().lineHeightType() == QTextBlockFormat::FixedHeight);   // (the editor does set them)
        QVERIFY(w.view()->endShapeTextEdit(true));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("shape.docx"));
        QVERIFY(w.saveTo(path));
        office::Package pack;
        QVERIFY(pack.readFile(path));
        const QByteArray xml = pack.part(QStringLiteral("/word/document.xml"));
        QVERIFY(xml.contains(">last<"));
        QVERIFY(xml.contains("w:sz w:val=\"60\""));   // (the larger letters are kept)
        QVERIFY2(!xml.contains("w:spacing"), "a line height of the editor was written to the file");
        QVERIFY2(!xml.contains("lineRule"), "a line height of the editor was written to the file");
    }

    void whatIsCopiedHoldsNoLineHeightOfTheEditor()
    {
        WriteWindow w;
        ShapeTextEdit *edit = openEditor(w);
        QVERIFY(edit);
        edit->selectAll();
        edit->textCursor().insertText(QStringLiteral("one\ntwo words\nthree"));
        QVERIFY(edit->document()->begin().blockFormat().lineHeightType() == QTextBlockFormat::FixedHeight);   // (the editor does set them)
        edit->selectAll();
        // (The clipboard is the computer's: what was on it is put back.)
        QClipboard *clipboard = QApplication::clipboard();
        auto kept = std::make_unique<QMimeData>();
        if (const QMimeData *old = clipboard->mimeData())
            for (const QString &format : old->formats()) kept->setData(format, old->data(format));
        const auto putBack = qScopeGuard([&] {
            if (kept->formats().isEmpty()) clipboard->clear();
            else clipboard->setMimeData(kept.release());
        });
        edit->copy();
        const QMimeData *copied = clipboard->mimeData();
        QVERIFY(copied);
        const QString html = copied->html();
        QVERIFY(html.contains(QStringLiteral("two words")));
        QVERIFY2(!html.contains(QStringLiteral("line-height")), qPrintable(html));
        QCOMPARE(copied->text().trimmed(), QStringLiteral("one\ntwo words\nthree").replace(QLatin1Char('\n'), copied->text().contains(QStringLiteral("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n")));
        QVERIFY(w.view()->endShapeTextEdit(false));
    }

    void oneUndoGivesBackALetterAndTheLinesItMadeTaller()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        QVERIFY(insertShapeAt(*doc, at, QStringLiteral("rect"), QPointF(100, 100), QPointF(340, 280)) == PictureResult::Ok);
        w.view()->refresh();
        w.view()->selectPicture(0);
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        // (The words, each letter's size, and the height of each paragraph's lines.)
        const auto state = [edit] {
            QStringList out;
            const QTextDocument *d = edit->document();
            out << d->toPlainText();
            for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
                out << QStringLiteral("line %1/%2").arg(b.blockFormat().lineHeight(), 0, 'f', 3).arg(b.blockFormat().lineHeightType());
                for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) out << QStringLiteral("%1 @%2").arg(it.fragment().charFormat().fontPointSize()).arg(it.fragment().position());
            }
            return out;
        };
        QTextDocument *d = edit->document();
        const auto letterSize = [d, edit](int from, int to, double points) {
            QTextCursor c(d);
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            edit->setTextCursor(c);
            edit->setFontSizePt(points);
        };
        // A paragraph of one line, and a paragraph that wraps: one letter made much larger changes the pitch of the first and the second's lines.
        QString wrapped;
        for (int i = 0; i < 14; ++i) wrapped += QStringLiteral("word ");
        for (const QString &text : {QStringLiteral("abc def"), wrapped + QStringLiteral("\nnext line")}) {
            edit->selectAll();
            QTest::keyClick(edit, Qt::Key_Delete);
            QTest::keyClicks(edit, text.contains(QLatin1Char('\n')) ? text.left(text.indexOf(QLatin1Char('\n'))) : text);
            if (text.contains(QLatin1Char('\n'))) {
                QTest::keyClick(edit, Qt::Key_Return);
                QTest::keyClicks(edit, text.mid(text.indexOf(QLatin1Char('\n')) + 1));
            }
            d->clearUndoRedoStacks();
            const QStringList before = state();
            QTextCursor start(d);
            start.setPosition(1);
            const double plain = start.charFormat().fontPointSize();
            letterSize(1, 3, 30);
            const QStringList taller = state();
            QVERIFY2(taller != before, "making a letter larger changed neither the sizes nor the lines");
            // (Undo until the size is back: it is the same two presses as without the editor's line heights. A step of the lines alone would be undone and made again by the editor, and the size would stay.)
            int undone = 0;
            while (undone < 4 && d->availableUndoSteps() > 0) {
                edit->undo();
                ++undone;
            }
            QVERIFY2(undone < 4, "Undo did not come to an end");
            QVERIFY2(undone <= 2, "the lines of the larger letter took a step of their own");
            QCOMPARE(state(), before);
            QCOMPARE(d->availableUndoSteps(), 0);
            QCOMPARE(QTextCursor(d).charFormat().fontPointSize(), plain);
            int redone = 0;
            while (redone < 4 && d->availableRedoSteps() > 0) {
                edit->redo();
                ++redone;
            }
            QCOMPARE(state(), taller);
            QCOMPARE(d->availableRedoSteps(), 0);
        }
        QVERIFY(w.view()->endShapeTextEdit(false));
    }

    void theLinesOfSeveralLinesStayWhereThePageDrawsThemWhileTheWordsAreTypedIn_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<double>("size");
        QTest::addColumn<int>("anchor");
        QTest::addColumn<double>("zoom");
        const QString paragraphs = QStringLiteral("Mark\nMark\nMark\nMark\nMark");
        QString wrapped;
        for (int i = 0; i < 24; ++i) wrapped += QStringLiteral("Mark ");
        QTest::newRow("paragraphs, top") << paragraphs << 16.0 << 0 << 1.0;
        QTest::newRow("paragraphs, middle") << paragraphs << 16.0 << 1 << 1.0;
        QTest::newRow("paragraphs, bottom") << paragraphs << 16.0 << 2 << 1.0;
        QTest::newRow("paragraphs, large") << paragraphs << 24.0 << 0 << 1.0;
        QTest::newRow("wrapped, top") << wrapped << 16.0 << 0 << 1.0;
        QTest::newRow("wrapped, middle") << wrapped << 16.0 << 1 << 1.0;
        QTest::newRow("paragraphs, zoom 50") << paragraphs << 24.0 << 0 << 0.5;   // (large letters: at half size lines of 16 points are too close for the faint edge of one not to join the next on some fonts)
        QTest::newRow("paragraphs, zoom 200") << paragraphs << 16.0 << 0 << 2.0;
    }
    void theLinesOfSeveralLinesStayWhereThePageDrawsThemWhileTheWordsAreTypedIn()
    {
        QFETCH(QString, text);
        QFETCH(double, size);
        QFETCH(int, anchor);
        QFETCH(double, zoom);
        const LineOffsets o = measureLines(text, size, anchor, zoom);
        qInfo("LINES write | %s | %d lines (%d while typed in, %d after) | during baseline %d top %d | after baseline %d top %d", QTest::currentDataTag(), o.lines, o.duringLines, o.afterLines, o.during.baseline, o.during.top, o.after.baseline, o.after.top);
        QVERIFY2(o.lines >= 3, "fewer than three lines of red words were drawn, or no editor opened");
        // (One pixel for a line's baseline, two for the top of its letters: the editor and the page each put the letters on whole pixels, and the editor's are hinted, so a letter may be a row taller.)
        QVERIFY2(o.during.baseline <= 1 && o.during.top <= 2, qPrintable(QStringLiteral("a line moved %1 px (its letters' tops %2) when the words were typed in").arg(o.during.baseline).arg(o.during.top)));
        QVERIFY2(o.after.baseline <= 1 && o.after.top <= 2, qPrintable(QStringLiteral("a line moved %1 px (its letters' tops %2) when the words were put back").arg(o.after.baseline).arg(o.after.top)));
    }

    // A box of two columns: the editor sets the words in two columns while they are typed in, and the page has its rows back when it ends.
    void theEditorOfAWriteBoxSetsItsWordsInTheBoxsColumns()
    {
        // (Words so long that a line holds one and never two: the lines break the same way for the page and the editor in any typeface.)
        QString wrapped;
        for (int i = 0; i < 14; ++i) wrapped += QStringLiteral("Markmarkmark ");
        const LineOffsets o = measureLines(wrapped, 16.0, 0, 1.0, 2);
        qInfo("LINES write columns | %d rows (%d while typed in, %d after) | during baseline %d top %d | after baseline %d top %d", o.lines, o.duringLines, o.afterLines, o.during.baseline, o.during.top, o.after.baseline, o.after.top);
        QVERIFY2(o.lines >= 3, "fewer than three lines of red words were drawn, or no editor opened");
        // (The editor is in the box's two columns, with its spelling marks off, which are red as well; and the page's rows are back when it ends.)
        QCOMPARE(o.columnsInUse, 2);
        QCOMPARE(o.duringLines, o.lines);
        QVERIFY2(o.during.baseline <= 2 && o.during.top <= 2, qPrintable(QStringLiteral("a line sat %1 px (its letters' tops %2) from where the page draws it while typed in").arg(o.during.baseline).arg(o.during.top)));
        QCOMPARE(o.afterLines, o.lines);
        QVERIFY2(o.after.baseline <= 1 && o.after.top <= 2, qPrintable(QStringLiteral("a line moved %1 px when the words were put back").arg(o.after.baseline)));
    }

    // A rectangle that says "resize shape to fit text", `height` points tall, in the window's first paragraph (the shape's size before any words).
    static WriteDoc *growShape(WriteWindow &w, double height, int anchor = -1, double top = 100)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        if (insertShapeAt(*doc, at, QStringLiteral("rect"), QPointF(100, top), QPointF(340, top + height)) != PictureResult::Ok) return nullptr;
        office::TextBodyOptions options = textBoxOptions(*doc, 0);
        if (anchor >= 0) options.anchor = anchor;
        options.fit = office::TextBodyOptions::Fit::Grow;
        if (!setTextBoxOptions(*doc, 0, options)) return nullptr;
        w.view()->refresh();
        w.view()->selectPicture(0);
        return doc;
    }

    // A box of two columns that is set to fit its words grows as they are typed in, and the editor stays in the box's frame.
    void aBoxOfTwoColumnsThatFitsItsWordsGrowsWithThem()
    {
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20);
        QVERIFY(doc);
        office::TextBodyOptions options = textBoxOptions(*doc, 0);
        options.columns = 2;
        options.columnSpacing = 10;
        QVERIFY(setTextBoxOptions(*doc, 0, options));
        w.view()->refresh();
        w.view()->selectPicture(0);
        const double start = pictureAt(*doc, doc->story(), 0).height;
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        for (int i = 0; i < 12; ++i) QTest::keyClicks(edit, QStringLiteral("Markmarkmark "));
        QVERIFY(pictureAt(*doc, doc->story(), 0).height > start + 10);
        QVERIFY(!fitTextBoxToWords(*doc, 0));   // (nothing is left for the measure to change)
        // (A box that grows has room for all its words in its first column, which is where the page puts them: the editor, whose columns' lines are the page's, does the same.)
        QRectF r;
        QVERIFY(w.view()->pictureRect(0, &r));
        QVERIFY2(std::abs(edit->geometry().height() - r.height()) <= 2, qPrintable(QStringLiteral("editor %1, box %2").arg(edit->geometry().height()).arg(r.height())));
        const double grown = pictureAt(*doc, doc->story(), 0).height;
        QVERIFY(w.view()->endShapeTextEdit(true));
        QCOMPARE(pictureAt(*doc, doc->story(), 0).height, grown);
        QVERIFY(!fitTextBoxToWords(*doc, 0));
    }

    // A shape set to fit its text is as tall as its words after each key, each Enter and Backspace, and a paste, and all of it is one step of Undo.
    void aShapeThatFitsItsTextIsAsTallAsItsWordsAfterEachKey()
    {
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20);
        QVERIFY(doc);
        const double start = pictureAt(*doc, doc->story(), 0).height;
        const QByteArray before = doc->toDocx();
        const int undoable = doc->undoNames(1000).size();
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        double last = start;
        int grew = 0, shrank = 0;
        // After a key: the shape is as tall as the one shared measure says, the editor is set in the shape's frame, and the shape is as tall as the editor's own lines and the room round them (in points; the
        // tolerance is a point and a half for the rounding of a line's height to a pixel in each line, and the frame's to whole pixels).
        const auto check = [&](const char *what) {
            QVERIFY2(!fitTextBoxToWords(*doc, 0), what);   // (nothing is left for the measure to change)
            const double now = pictureAt(*doc, doc->story(), 0).height;
            QVERIFY2(now > 0, what);
            if (now > last + 0.5) ++grew;
            if (now < last - 0.5) ++shrank;
            last = now;
            QRectF r;
            QVERIFY2(w.view()->pictureRect(0, &r), what);
            QVERIFY2(std::abs(edit->geometry().height() - r.height()) <= 2, what);
            const double pointsPerPixel = 72.0 / (96.0 * w.view()->zoom());
            const double words = (edit->document()->size().height() + 2 * 3.6 / pointsPerPixel) * pointsPerPixel;
            QVERIFY2(std::abs(now - words) <= 1.5 + 0.5 * edit->document()->blockCount(), qPrintable(QStringLiteral("%1: the shape is %2 points, its words and room %3").arg(QLatin1String(what)).arg(now).arg(words)));
        };
        for (int line = 0; line < 4; ++line) {
            QTest::keyClicks(edit, QStringLiteral("abc"));
            check("a letter");
            QTest::keyClick(edit, Qt::Key_Return);
            check("Enter");
        }
        QVERIFY2(grew >= 3, qPrintable(QString::number(grew)));
        // (a box set to fit its words that was 20 points tall holds five lines of them now: more than three lines' height taller, by the editor's own line height)
        const double lineHeight = edit->cursorRect().height() * 72.0 / (96.0 * w.view()->zoom());
        QVERIFY2(last > start + 3 * lineHeight, qPrintable(QString::number(start) + QStringLiteral(" to ") + QString::number(last)));
        const double tall = last;
        QTest::keyClick(edit, Qt::Key_Backspace);
        check("Backspace");
        QTest::keyClick(edit, Qt::Key_Backspace);
        check("Backspace at the start of a line");
        QVERIFY2(shrank >= 1 && last < tall - 0.5, "the shape did not shrink");
        edit->textCursor().insertText(QStringLiteral("one\ntwo\nthree"));   // (a paste puts several lines in at once)
        check("a paste");
        QVERIFY2(last > tall - 0.5, qPrintable(QString::number(last)));
        QVERIFY(w.view()->endShapeTextEdit(true));
        QCOMPARE(pictureAt(*doc, doc->story(), 0).height, last);
        // (the typing and every size it made are one step: one Undo gives back the shape as it was)
        QCOMPARE(int(doc->undoNames(1000).size()), undoable + 1);
        QVERIFY(doc->undo());
        QCOMPARE(int(doc->undoNames(1000).size()), undoable);
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 0).height - start) < 0.1);
        QCOMPARE(doc->toDocx(), before);
    }

    // A shape that fits its text grows away from where its words are anchored: the top stays for words at the top, the middle for words in the middle, the bottom for words at the bottom.
    void aShapeGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted_data()
    {
        QTest::addColumn<int>("anchor");
        QTest::newRow("top") << 0;
        QTest::newRow("middle") << 1;
        QTest::newRow("bottom") << 2;
    }
    void aShapeGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted()
    {
        QFETCH(int, anchor);
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20, anchor, 300);
        QVERIFY(doc);
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        QTest::keyClicks(edit, QStringLiteral("abc"));
        const PictureInfo first = pictureAt(*doc, doc->story(), 0);
        const double lineHeight = edit->cursorRect().height() * 72.0 / (96.0 * w.view()->zoom());
        // (the part of the shape's top, middle, and bottom that must stay where they are)
        const auto kept = [&](const PictureInfo &i) { return anchor == 0 ? i.top : anchor == 1 ? i.top + i.height / 2 : i.top + i.height; };
        for (int line = 0; line < 4; ++line) {
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("abc"));
            const PictureInfo now = pictureAt(*doc, doc->story(), 0);
            const double words = (edit->document()->size().height() * 72.0 / (96.0 * w.view()->zoom())) + 7.2;
            QVERIFY2(std::abs(now.height - words) <= 1.5 + 0.5 * edit->document()->blockCount(), qPrintable(QString::number(now.height) + QStringLiteral(" against words ") + QString::number(words)));
            QVERIFY2(std::abs(kept(now) - kept(first)) < 0.1, qPrintable(QStringLiteral("the kept edge moved to %1 from %2").arg(kept(now)).arg(kept(first))));
        }
        const PictureInfo tall = pictureAt(*doc, doc->story(), 0);
        QVERIFY2(tall.height > first.height + 3 * lineHeight, qPrintable(QString::number(tall.height)));
        // (the top edge moved up by the whole growth for a bottom anchor, by half of it for a middle anchor, and not at all for a top anchor)
        const double grown = tall.height - first.height;
        QVERIFY2(std::abs((first.top - tall.top) - (anchor == 2 ? grown : anchor == 1 ? grown / 2 : 0)) < 0.1, qPrintable(QString::number(first.top - tall.top)));
        // (the lines deleted: the shape is as it was)
        for (int i = 0; i < 4 * 4; ++i) QTest::keyClick(edit, Qt::Key_Backspace);
        const PictureInfo back = pictureAt(*doc, doc->story(), 0);
        QVERIFY2(std::abs(back.height - first.height) < 0.1 && std::abs(back.top - first.top) < 0.1, qPrintable(QStringLiteral("back to %1 high at %2, from %3 at %4").arg(back.height).arg(back.top).arg(first.height).arg(first.top)));
        QVERIFY(w.view()->endShapeTextEdit(true));
        const PictureInfo done = pictureAt(*doc, doc->story(), 0);
        QVERIFY(std::abs(done.height - first.height) < 0.1 && std::abs(done.top - first.top) < 0.1);
    }

    // A bottom-anchored shape near the top of the page stays on the page: what does not fit above it grows downward.
    void aShapeThatWouldGrowOffTheTopOfThePageStaysOnItAndGrowsDownward()
    {
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20, 2, 20);
        QVERIFY(doc);
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        QTest::keyClicks(edit, QStringLiteral("abc"));
        const PictureInfo first = pictureAt(*doc, doc->story(), 0);
        for (int line = 0; line < 8; ++line) {
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("abc"));
            QVERIFY2(pictureAt(*doc, doc->story(), 0).top >= -0.01, "the shape went off the top of the page");
        }
        const PictureInfo tall = pictureAt(*doc, doc->story(), 0);
        QVERIFY(tall.height > first.height + 40);
        QVERIFY2(std::abs(tall.top) < 0.1, qPrintable(QString::number(tall.top)));
        QVERIFY2(tall.top + tall.height > first.top + first.height + 20, "the part that does not fit above did not grow downward");
        QVERIFY(w.view()->endShapeTextEdit(true));
        QVERIFY(pictureAt(*doc, doc->story(), 0).top >= -0.01);
    }

    // Where the shape is set from: its offset down from the page, the margin, the top margin, the paragraph, or the line.
    static bool setShapeFrom(WriteDoc *doc, const QString &from, double offset)
    {
        PicturePosition place;
        if (!picturePositionAt(*doc, doc->story(), 0, &place)) return false;
        place.vFrom = from;
        place.vAlign.clear();
        place.vOffset = offset;
        place.vAsInFile = false;
        return setPicturePosition(*doc, 0, place);
    }

    // A shape set to fit its text never rises above the top of its page while words are typed, whatever its place is measured from; what does not fit above it grows downward.
    void aShapeNeverRisesAboveTheTopOfItsPageWhateverItIsPlacedFrom_data()
    {
        QTest::addColumn<QString>("from");
        QTest::addColumn<double>("offset");
        QTest::newRow("page") << QStringLiteral("page") << 20.0;
        QTest::newRow("margin") << QStringLiteral("margin") << 5.0;
        QTest::newRow("top margin") << QStringLiteral("topMargin") << 20.0;
        QTest::newRow("paragraph") << QStringLiteral("paragraph") << 5.0;
        QTest::newRow("line") << QStringLiteral("line") << 5.0;
    }
    void aShapeNeverRisesAboveTheTopOfItsPageWhateverItIsPlacedFrom()
    {
        QFETCH(QString, from);
        QFETCH(double, offset);
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20, 2, 300);
        QVERIFY(doc);
        QVERIFY(setShapeFrom(doc, from, offset));
        w.view()->refresh();
        w.view()->selectPicture(0);
        const std::optional<double> start = pictureTopOnPage(*doc, 0);
        QVERIFY(start && *start > 0.5);
        // (the file's own offset is looked at too, and not only where the page lays the shape: the page may keep a shape on itself that the file puts above it)
        PicturePosition place;
        QVERIFY(picturePositionAt(*doc, doc->story(), 0, &place));
        const double base = *start - place.vOffset;
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        QTest::keyClicks(edit, QStringLiteral("abc"));
        const PictureInfo first = pictureAt(*doc, doc->story(), 0);
        double lowest = 1e9;
        for (int line = 0; line < 14; ++line) {
            QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("abc"));
            const std::optional<double> now = pictureTopOnPage(*doc, 0);
            QVERIFY(now);
            QVERIFY(picturePositionAt(*doc, doc->story(), 0, &place));
            lowest = std::min({lowest, *now, base + place.vOffset});
        }
        const PictureInfo tall = pictureAt(*doc, doc->story(), 0);
        const double grown = tall.height - first.height;
        QVERIFY2(grown > *start + 20, qPrintable(QStringLiteral("it grew %1, from %2 down the page").arg(grown).arg(*start)));
        QVERIFY2(lowest >= -0.01, qPrintable(QStringLiteral("the shape rose to %1 points on its page").arg(lowest)));
        QVERIFY2(std::abs(*pictureTopOnPage(*doc, 0)) < 0.5, "the shape did not come to the top of the page");
        QVERIFY(picturePositionAt(*doc, doc->story(), 0, &place));
        QVERIFY2(std::abs(base + place.vOffset) < 0.5, qPrintable(QStringLiteral("the file says the shape is %1 points down its page").arg(base + place.vOffset)));
        QVERIFY(w.view()->endShapeTextEdit(true));
        const std::optional<double> done = pictureTopOnPage(*doc, 0);
        QVERIFY(done && *done >= -0.01);
    }

    // A shape that is turned, flipped down, or has turned words grows as it did before the anchor rule: its top stays where it was put, whatever its words are anchored to.
    void aShapeThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped_data()
    {
        QTest::addColumn<int>("how");
        QTest::newRow("turned") << 0;
        QTest::newRow("flipped down") << 1;
        QTest::newRow("turned words") << 2;
    }
    void aShapeThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped()
    {
        QFETCH(int, how);
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20, 2, 300);
        QVERIFY(doc);
        if (how == 0) QVERIFY(setShapeRotation(*doc, 0, 25));
        if (how == 1) QVERIFY(flipObject(*doc, 0, false));
        if (how == 2) QVERIFY(setTextBoxDirection(*doc, 0, TextDirection::Rotate90));
        w.view()->refresh();
        w.view()->selectPicture(0);
        const PictureInfo first = pictureAt(*doc, doc->story(), 0);
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        for (int line = 0; line < 6; ++line) {
            if (line) QTest::keyClick(edit, Qt::Key_Return);
            QTest::keyClicks(edit, QStringLiteral("abc"));
        }
        const PictureInfo tall = pictureAt(*doc, doc->story(), 0);
        QVERIFY2(how == 2 || tall.height > first.height + 5, "the shape did not grow");
        QVERIFY2(std::abs(tall.top - first.top) < 0.01, qPrintable(QStringLiteral("the top moved to %1 from %2").arg(tall.top).arg(first.top)));
        QVERIFY(w.view()->endShapeTextEdit(true));
        QVERIFY2(std::abs(pictureAt(*doc, doc->story(), 0).top - first.top) < 0.01, "the top moved when the edit ended");
    }

    // A fit that is not typing (the choice to fit is made on a shape that has its words) keeps the top the person put, whatever the words are anchored to.
    void aShapeMadeToFitItsTextKeepsItsTopWhateverItsAnchor_data()
    {
        QTest::addColumn<int>("anchor");
        QTest::newRow("middle") << 1;
        QTest::newRow("bottom") << 2;
    }
    void aShapeMadeToFitItsTextKeepsItsTopWhateverItsAnchor()
    {
        QFETCH(int, anchor);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QString err;
        w.setDocument(WriteDoc::fromDocx(makeDocx(), &err), QString());
        WriteDoc *doc = w.document();
        QTextCursor at(doc->story());
        at.setPosition(0);
        QVERIFY(insertShapeAt(*doc, at, QStringLiteral("rect"), QPointF(100, 300), QPointF(340, 320)) == PictureResult::Ok);
        QVERIFY(setTextBoxText(*doc, 0, {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("e"), QStringLiteral("f")}));
        const PictureInfo first = pictureAt(*doc, doc->story(), 0);
        office::TextBodyOptions options = textBoxOptions(*doc, 0);
        options.anchor = anchor;
        options.fit = office::TextBodyOptions::Fit::Grow;
        QVERIFY(setTextBoxOptions(*doc, 0, options));
        const PictureInfo now = pictureAt(*doc, doc->story(), 0);
        QVERIFY2(now.height > first.height + 20, qPrintable(QStringLiteral("it did not grow: %1 from %2").arg(now.height).arg(first.height)));
        QVERIFY2(std::abs(now.top - first.top) < 0.01, qPrintable(QStringLiteral("the top moved to %1 from %2").arg(now.top).arg(first.top)));
    }

    // A file opened with a shape that fits its text, anchored at the middle or the bottom, whose saved size is not what its words need here, shows it where the file puts it.
    void openingAFileWithFittedShapesAnchoredAtTheMiddleAndBottomMovesNothing_data()
    {
        QTest::addColumn<int>("anchor");
        QTest::newRow("top") << 0;
        QTest::newRow("middle") << 1;
        QTest::newRow("bottom") << 2;
    }
    void openingAFileWithFittedShapesAnchoredAtTheMiddleAndBottomMovesNothing()
    {
        QFETCH(int, anchor);
        QByteArray file;
        PictureInfo saved;
        {
            WriteWindow w;
            WriteDoc *doc = growShape(w, 20, anchor, 300);
            QVERIFY(doc);
            QVERIFY(setTextBoxText(*doc, 0, {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("e"), QStringLiteral("f")}));
            QVERIFY(setPictureBox(*doc, 0, 240, 30, std::nullopt));   // (the saved height is not what the words need)
            saved = pictureAt(*doc, doc->story(), 0);
            file = doc->toDocx();
        }
        WriteWindow second;
        second.setNotifier([](const QString &, const QString &) {});
        second.resize(1100, 800);
        second.show();
        QString err;
        second.setDocument(WriteDoc::fromDocx(file, &err), QString());
        QVERIFY2(second.document(), qPrintable(err));
        second.view()->refresh();
        const PictureInfo opened = pictureAt(*second.document(), second.document()->story(), 0);
        QVERIFY(opened.valid);
        QVERIFY2(std::abs(opened.top - saved.top) < 0.01 && std::abs(opened.height - saved.height) < 0.01, qPrintable(QStringLiteral("opened at %1 with %2, saved at %3 with %4").arg(opened.top).arg(opened.height).arg(saved.top).arg(saved.height)));
        QCOMPARE(second.document()->toDocx(), file);
    }

    // A take-back of the editor's own typing, and a step another command made, in the middle of the edit: the typing before and after the take-back is still one step of Undo, and a new edit starts a new one.
    void aShapeTypedInOneSessionIsOneStepOfUndoWhateverHappensInTheEdit()
    {
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20);
        QVERIFY(doc);
        const QByteArray before = doc->toDocx();
        const int undoable = doc->undoNames(1000).size();
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        const auto lines = [&](int count) {
            for (int line = 0; line < count; ++line) {
                QTest::keyClicks(edit, QStringLiteral("abc"));
                QTest::keyClick(edit, Qt::Key_Return);
            }
        };
        lines(3);
        const double three = pictureAt(*doc, doc->story(), 0).height;
        w.view()->undo();   // (Edit > Undo while the words are typed takes back the typing, in the editor)
        lines(2);
        // The document's own history is stepped back in the middle of the edit, by another way than the menu (the history list): what the editor holds goes in again as a step of its own.
        QVERIFY(doc->undo());
        lines(2);
        QVERIFY(w.view()->endShapeTextEdit(true));
        QVERIFY(pictureAt(*doc, doc->story(), 0).height > three - 0.5);
        // (all the words are in, and one Undo takes them all back)
        QCOMPARE(int(doc->undoNames(1000).size()), undoable + 1);
        QVERIFY(doc->undo());
        QCOMPARE(int(doc->undoNames(1000).size()), undoable);
        QCOMPARE(doc->toDocx(), before);
        // (a second edit does not join the first one's step)
        QVERIFY(doc->redo());
        const int afterFirst = doc->undoNames(1000).size();
        w.view()->selectPicture(0);
        QVERIFY(w.view()->beginShapeTextEdit());
        edit = w.view()->shapeEditor();
        lines(2);
        QVERIFY(w.view()->endShapeTextEdit(true));
        QCOMPARE(int(doc->undoNames(1000).size()), afterFirst + 1);
    }

    // The key that begins the edit of a shape that fits its text puts nothing in the document by itself: the words go in at the next change of their height, or at the end.
    void theLetterThatBeginsTheEditOfAShapeThatFitsItsTextMakesNoStep()
    {
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20);
        QVERIFY(doc);
        const int undoable = doc->undoNames(1000).size();
        QVERIFY(w.view()->beginShapeTextEdit(QStringLiteral("a")));
        QCOMPARE(int(doc->undoNames(1000).size()), undoable);
        QVERIFY(w.view()->endShapeTextEdit(true));
        QCOMPARE(int(doc->undoNames(1000).size()), undoable + 1);
    }

    // Two hundred lines typed one after the other into one shape that fits its text still end as one step of Undo (the time it took is told, not judged).
    void twoHundredLinesInOneShapeThatFitsItsTextAreOneStep()
    {
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20);
        QVERIFY(doc);
        const int undoable = doc->undoNames(1000).size();
        const double start = pictureAt(*doc, doc->story(), 0).height;
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        QElapsedTimer timer;
        timer.start();
        qint64 firstKeys = 0, lastKeys = 0;   // (the time of the first 20 lines and of the last 20: a key costs more in long text only if the work grows with the text)
        for (int line = 0; line < 200; ++line) {
            const qint64 from = timer.elapsed();
            QTest::keyClicks(edit, QStringLiteral("abc"));
            QTest::keyClick(edit, Qt::Key_Return);
            if (line < 20) firstKeys += timer.elapsed() - from;
            if (line >= 180) lastKeys += timer.elapsed() - from;
        }
        qInfo("200 lines typed in a shape that fits its text: %lld ms; per key %.2f ms in the first 20 lines, %.2f ms in the last 20", timer.elapsed(), firstKeys / 80.0, lastKeys / 80.0);
        QVERIFY(w.view()->endShapeTextEdit(true));
        QVERIFY(pictureAt(*doc, doc->story(), 0).height > start + 100);
        QCOMPARE(int(doc->undoNames(1000).size()), undoable + 1);
    }

    // Words over the limit of a box are refused with a notice once for the edit, as before the box was sized as it was typed in, not at every new line.
    void aBoxOverTheLimitTellsOnceNotAtEveryNewLine()
    {
        WriteWindow w;
        WriteDoc *doc = growShape(w, 20);
        QVERIFY(doc);
        QSignalSpy told(w.view(), &PageView::notice);
        QVERIFY(w.view()->beginShapeTextEdit());
        ShapeTextEdit *edit = w.view()->shapeEditor();
        edit->textCursor().insertText(QString(2100, QLatin1Char('\n')));   // (more paragraphs than a box holds)
        for (int line = 0; line < 5; ++line) {
            QTest::keyClicks(edit, QStringLiteral("abc"));
            QTest::keyClick(edit, Qt::Key_Return);
        }
        QVERIFY2(told.count() <= 1, qPrintable(QString::number(told.count())));
        QVERIFY(!w.view()->endShapeTextEdit(true));   // (the words are refused as they were, and the edit stays open to cut them back)
        QVERIFY2(told.count() <= 2, qPrintable(QString::number(told.count())));
        QVERIFY(w.view()->shapeEditor());
        edit->selectAll();
        edit->textCursor().removeSelectedText();
        QVERIFY(w.view()->endShapeTextEdit(false));
    }

    // The Insert > Shapes gallery as the ribbon opens it: one title for each category, every shape in a list, and the last row reachable when it scrolls (the checks JeffDeck and
    // JeffPub make of theirs).
    void theShapesGalleryShowsEveryCategoryAndScrolls()
    {
        WriteWindow w;
        shapesgallery::checkTheShapesGallery(&w, QStringLiteral("Callouts"));
    }

    // The pictures of Line and Arrow in that gallery are straight: the ink of the left half, where neither has an arrowhead, stays in one thin row, and only the arrow is taller at the right.
    void theShapesGalleryDrawsTheLineAndTheArrowStraight()
    {
        WriteWindow w;
        GalleryButton *button = nullptr;
        for (GalleryButton *b : w.findChildren<GalleryButton *>())
            if (b->text() == QStringLiteral("Shapes")) button = b;
        QVERIFY(button);
        // The number of rows from the first with ink to the last, in one half of the picture.
        const auto rowsOfInk = [](const QIcon &icon, bool right) {
            const QImage im = icon.pixmap(QSize(48, 48), 1.0).toImage().convertToFormat(QImage::Format_ARGB32);
            int first = -1, last = -1;
            for (int y = 0; y < im.height(); ++y)
                for (int x = right ? im.width() / 2 : 0; x < (right ? im.width() : im.width() / 2); ++x)
                    if (qAlpha(im.pixel(x, y)) > 40) {
                        if (first < 0) first = y;
                        last = y;
                    }
            return first < 0 ? 0 : last - first + 1;
        };
        int found = 0;
        for (const GalleryItem &g : button->items()) {
            const bool line = g.id == QStringLiteral("line"), arrow = g.id == QStringLiteral("straightConnector1");
            if (!line && !arrow) continue;
            ++found;
            const int left = rowsOfInk(g.icon, false), right = rowsOfInk(g.icon, true);
            QVERIFY2(left >= 1 && left <= 6, qPrintable(QStringLiteral("%1: the left half's ink is %2 rows tall").arg(g.id).arg(left)));
            if (line) QVERIFY2(right >= 1 && right <= 6, qPrintable(QStringLiteral("the line's right half is %1 rows tall").arg(right)));
            else QVERIFY2(right >= 10, qPrintable(QStringLiteral("the arrow's head is %1 rows tall").arg(right)));
        }
        QCOMPARE(found, 2);
    }
};

QTEST_MAIN(WriteShapeEditTests)
#include "tst_write_shapeedit.moc"
