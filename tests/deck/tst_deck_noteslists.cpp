// Lists in the speaker notes: a click in the margin of an item puts the caret at the start of its words, and the lines of a wrapped item hang under the first line's words, on screen
// (the notes pane) and on the printed notes page, the same relation in each.
#include "deckhelpers.h"
#include "../testrunner.h"

#include "app/deckwindow.h"
#include "app/listmarkers.h"
#include "app/notespageview.h"
#include "app/notespane.h"
#include "core/notesmaster.h"
#include "app/theme.h"
#include "io/deckoutput.h"
#include "io/pptxexport.h"
#include "io/pptximport.h"

#include <QCheckBox>
#include <QDir>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextList>
#include <QtTest>

using namespace jp;

namespace {

// Words that start every line with the same letter, so the lines' first ink is at the same distance from the pen.
QString longWords()
{
    QStringList w;
    for (int i = 0; i < 120; ++i) w << QStringLiteral("a");
    return w.join(QLatin1Char(' '));
}

// One item of a list at `level` (0 is the first), as the list commands make it: bullets or numbers, the first line hung left of the others.
void setNote(QTextDocument *story, bool numbers, int level, bool rightToLeft = false)
{
    QTextCursor c(story);
    c.select(QTextCursor::Document);
    c.removeSelectedText();
    c.setBlockFormat(QTextBlockFormat());
    c.setBlockCharFormat(QTextCharFormat());
    QTextBlockFormat bf;
    bf.setLeftMargin(18.0 * (level + 1));
    bf.setTextIndent(-18);
    if (rightToLeft) bf.setLayoutDirection(Qt::RightToLeft);
    c.setBlockFormat(bf);
    c.insertText(rightToLeft ? QString::fromUtf8("שלום עולם ") .repeated(30) : longWords());
    QTextListFormat lf;
    lf.setIndent(0);
    lf.setProperty(tp::ListLevel, level);
    if (!numbers) lf.setStyle(level ? QTextListFormat::ListCircle : QTextListFormat::ListDisc);
    else {
        lf.setStyle(level ? QTextListFormat::ListLowerAlpha : QTextListFormat::ListDecimal);
        lf.setNumberSuffix(QStringLiteral("."));
        lf.setStart(1);
        lf.setProperty(tp::NumberFormat, level ? 2 : 1);
    }
    c.createList(lf);
}

bool differsFrom(const QColor &c, const QColor &ground)
{
    return qAbs(c.red() - ground.red()) + qAbs(c.green() - ground.green()) + qAbs(c.blue() - ground.blue()) > 90;
}

// The rows of a picture that hold ink, as lines: [top, bottom].
// (The picture of a printed page ends where the page does: the first column of a row below the words that is not the page's ground is the end of what is measured.)
int rightLimit(const QImage &img, int from, const QColor &ground)
{
    for (int x = from; x < img.width(); ++x)
        if (differsFrom(img.pixelColor(x, std::min(img.height() - 5, 150)), ground)) return x;
    return img.width() - 3;
}

QVector<QPair<int, int>> inkBands(const QImage &img, int from, const QColor &ground)
{
    const int limit = rightLimit(img, from, ground);
    QVector<QPair<int, int>> out;
    int top = -1;
    for (int y = 2; y <= img.height() - 3; ++y) {
        bool ink = false;
        for (int x = from; y < img.height() - 3 && x < limit && !ink; ++x) ink = differsFrom(img.pixelColor(x, y), ground);
        if (ink && top < 0) top = y;
        if (!ink && top >= 0) {
            out.push_back({top, y - 1});
            top = -1;
        }
    }
    return out;
}

// The runs of ink along a line's rows: [left, right], told apart by a gap of at least `gap` pixels.
QVector<QPair<int, int>> inkRuns(const QImage &img, QPair<int, int> band, int from, int gap, const QColor &ground)
{
    QVector<QPair<int, int>> out;
    int last = -1000;
    const int limit = rightLimit(img, from, ground);
    for (int x = from; x < limit; ++x) {
        bool ink = false;
        for (int y = band.first; y <= band.second && !ink; ++y) ink = differsFrom(img.pixelColor(x, y), ground);
        if (!ink) continue;
        if (x - last > gap || out.isEmpty()) out.push_back({x, x});
        else out.last().second = x;
        last = x;
    }
    return out;
}

// What a layout does with the lines of the first item: where line 2's ink starts less where the words of line 1 start (the first run is the marker). Only that one number, in pixels, from
// the picture itself.
double hangRelation(const QImage &img, int from, const QColor &ground, QString *why, double markerRight = -1)
{
    const QVector<QPair<int, int>> bands = inkBands(img, from, ground);
    if (bands.size() < 2) {
        *why = QStringLiteral("%1 lines of ink").arg(bands.size());
        return 1e9;
    }
    // (The words of line 1 start after the marker: where the marker is known, the first ink right of it; else the first run after a gap.)
    const int gap = markerRight >= 0 ? 1 : std::max(3, (bands[0].second - bands[0].first + 1) / 5);
    QVector<QPair<int, int>> first = inkRuns(img, bands[0], from, gap, ground);
    const QVector<QPair<int, int>> second = inkRuns(img, bands[1], from, gap, ground);
    if (markerRight >= 0) {
        while (!first.isEmpty() && first.first().first <= markerRight + 1) first.removeFirst();
        first.prepend({0, 0});   // (the marker's place, so the words are the second run as below)
    }
    if (first.size() < 2 || second.isEmpty()) {
        *why = QStringLiteral("runs %1 and %2").arg(first.size()).arg(second.size());
        return 1e9;
    }
    return second[0].first - first[1].first;   // (line 2's left edge less the left edge of line 1's words, after the marker)
}

}  // namespace

class DeckNotesListTests : public QObject {
    Q_OBJECT

    static QTextDocument *notesStory(Editor *ed) { return ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId); }
    static NotesPane *paneWith(DeckWindow &w, bool numbers, int level, bool rtl = false)
    {
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        w.resize(900, 900);
        w.show();
        setNote(notesStory(ed), numbers, level, rtl);
        NotesPane *pane = w.notesPane();
        pane->setMinimumHeight(300);
        pane->reload();
        ed->undoStack()->clear();
        return pane;
    }
    // The picture of the pane, and the color of its background.
    static QImage shotOf(NotesPane *pane, QColor *ground)
    {
        const QImage img = pane->grab().toImage();
        *ground = img.pixelColor(4, img.height() - 4);
        return img;
    }
    // Where the lines of a wrapped item start, from the item's own layout (in pixels of the pane's viewport).
    static QVector<double> lineStarts(NotesPane *pane)
    {
        QVector<double> out;
        const QTextBlock b = pane->document()->begin();
        for (int i = 0; i < b.layout()->lineCount(); ++i) out << b.layout()->position().x() + b.layout()->lineAt(i).naturalTextRect().left();
        return out;
    }
    // A real click (or press, move, release) at a point of the pane's own coordinates: on the view itself in its margin, on its viewport over the words, as the mouse reaches them.
    static void mouseAt(NotesPane *pane, QTest::MouseAction action, QPoint at)
    {
        QWidget *target = at.x() >= pane->viewport()->x() ? static_cast<QWidget *>(pane->viewport()) : pane;
        if (target != pane) at -= pane->viewport()->pos();
        QTest::mouseEvent(action, target, Qt::LeftButton, Qt::NoModifier, at);
    }
    static QImage printedNotes(NotesPageView *v, Editor *ed)
    {
        QImage img(v->viewport()->size(), QImage::Format_ARGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        deck::OutputOptions o;
        o.layout = deck::PrintLayout::NotesPages;
        o.hiddenSlides = true;
        o.slides = {0};
        const double k = v->zoom() * v->logicalDpiX() / 72.0;
        p.translate(v->pageRect().topLeft());
        p.scale(k, k);
        deck::paintOutputPage(&p, *ed->doc(), &ed->cache(), o, 0, v->paper());
        p.end();
        return img.copy(v->notesRect().toRect());
    }

private Q_SLOTS:
    // The lines of a wrapped item hang under the first line's words in the pane, as on the printed page (a bulleted item, and a numbered one at the second level).
    void theLinesOfAWrappedItemHangUnderTheFirstLinesWordsInThePaneAndOnThePrintedPage()
    {
        for (bool numbers : {false, true}) {
            const int level = numbers ? 1 : 0;
            const QString tag = numbers ? QStringLiteral("numbered, level 2") : QStringLiteral("bulleted");
            DeckWindow w;
            NotesPane *pane = paneWith(w, numbers, level);
            QTRY_VERIFY2(!pane->listMarkers()->visibleMarkers().isEmpty() && (numbers || pane->listMarkers()->gutterLeft() > 0), qPrintable(tag));
            QTRY_VERIFY2(lineStarts(pane).size() >= 2, qPrintable(tag + QStringLiteral(": the item does not wrap")));
            // the printed notes page, and the Notes Page view that shows it
            QString why;
            w.act(QStringLiteral("view.notesPage"))->trigger();
            NotesPageView *v = w.notesPageView();
            QTRY_VERIFY(v->notesBox()->isVisible() && v->viewport()->width() > 300);
            v->setZoom(1.0);
            v->reload();
            const QImage printed = printedNotes(v, w.editor());
            const double onPaper = hangRelation(printed, 2, QColor(255, 255, 255), &why);
            QVERIFY2(qAbs(onPaper) < 1.0, qPrintable(tag + QStringLiteral(": on the printed page line 2 starts %1 px from line 1's words ").arg(onPaper) + why));

            // the pane: its text view lays the first line of an item where the printed page puts the marker, and the marker is drawn left of it (libs/page/app/listmarkers.cpp), so the
            // other lines start one hang right of line 1's words. Known fault (tracker 389): the expected failure goes when the pane lays the words as the page does.
            w.act(QStringLiteral("view.normal"))->trigger();
            QTRY_VERIFY(pane->isVisible());
            pane->reload();
            QTRY_VERIFY2(!pane->listMarkers()->visibleMarkers().isEmpty() && (numbers || pane->listMarkers()->gutterLeft() > 0), qPrintable(tag));
            QTRY_VERIFY2(lineStarts(pane).size() >= 2, qPrintable(tag + QStringLiteral(": the item does not wrap")));
            QColor ground;
            const QImage shot = shotOf(pane, &ground);
            const double onScreen = hangRelation(shot, 3, ground, &why, std::ceil(pane->listMarkers()->visibleMarkers().first().rect.right()));
            QVERIFY2(onScreen < 1e8, qPrintable(why));
            QEXPECT_FAIL("", "the pane indents the other lines of an item one hang further than its first line's words", Continue);
            QVERIFY2(qAbs(onScreen) < 1.0, qPrintable(tag + QStringLiteral(": in the pane line 2 starts %1 px from line 1's words").arg(onScreen)));
        }
    }

    // A click in the margin of an item (on the bullet or number, and left of it) puts the caret at the start of the item's words, as a click left of the words of a plain line does; a
    // drag that starts there selects from that place.
    void aClickInTheMarginOfAnItemPutsTheCaretAtTheStartOfItsWords()
    {
        for (bool numbers : {false, true}) {
            const int level = numbers ? 1 : 0;
            const QString tag = numbers ? QStringLiteral("numbered, level 2") : QStringLiteral("bulleted");
            DeckWindow w;
            NotesPane *pane = paneWith(w, numbers, level);
            QTRY_VERIFY2(!pane->listMarkers()->visibleMarkers().isEmpty() && (numbers || pane->listMarkers()->gutterLeft() > 0), qPrintable(tag));
            const ListMarkers::Marker m = pane->listMarkers()->visibleMarkers().first();
            QVERIFY(m.rect.left() >= 0 && m.rect.right() < pane->viewport()->x() + 40);   // (a deeper level has room for its marker in the view itself: no gutter)
            const int y = int(m.rect.center().y());
            QTextCursor mid(pane->document());
            mid.setPosition(5);   // (the caret goes elsewhere first, so a click that does nothing is seen)
            pane->setTextCursor(mid);
            for (int x : {int(m.rect.left() + m.rect.width() / 3), int(m.rect.right()) - 1, int(m.rect.left()) - 1, 2}) {
                pane->setTextCursor(mid);
                mouseAt(pane, QTest::MouseClick, QPoint(x, y));
                QVERIFY2(pane->textCursor().position() == 0 && !pane->textCursor().hasSelection(), qPrintable(tag + QStringLiteral(": a click at x %1 put the caret at %2").arg(x).arg(pane->textCursor().position())));
                QVERIFY(pane->isTarget());
            }
            // a drag from the margin to the middle of the words selects from the start of the item
            mouseAt(pane, QTest::MousePress, QPoint(int(m.rect.left()) + 1, y));
            const QPoint to(60, int(y - pane->viewport()->y() + 3 * m.rect.height()));
            QTest::mouseMove(pane->viewport(), to);
            QTest::mouseRelease(pane->viewport(), Qt::LeftButton, Qt::NoModifier, to);
            QVERIFY2(pane->textCursor().hasSelection() && pane->textCursor().selectionStart() == 0 && pane->textCursor().selectionEnd() > 3, qPrintable(tag + QStringLiteral(": the drag from the margin selects %1 to %2").arg(pane->textCursor().selectionStart()).arg(pane->textCursor().selectionEnd())));
        }
    }

    // A right-to-left item has its margin on the right: a click there puts the caret at the start of its words (their right edge).
    void aClickInTheRightMarginOfARightToLeftItemPutsTheCaretAtTheStartOfItsWords()
    {
        DeckWindow w;
        NotesPane *pane = paneWith(w, false, 0, true);
        QTRY_VERIFY(pane->listMarkers()->gutterRight() > 0 && !pane->listMarkers()->visibleMarkers().isEmpty());
        const ListMarkers::Marker m = pane->listMarkers()->visibleMarkers().first();
        QVERIFY(m.rightToLeft && m.rect.left() > pane->viewport()->x());
        QTextCursor mid(pane->document());
        mid.setPosition(5);
        pane->setTextCursor(mid);
        QTest::mouseClick(pane, Qt::LeftButton, Qt::NoModifier, QPoint(int(m.rect.center().x()), int(m.rect.center().y())));
        // (the first line of such an item can start past the view's right edge: the click is sent to the line's own edge)
        QVERIFY2(pane->textCursor().position() == 0 && !pane->textCursor().hasSelection(), qPrintable(QStringLiteral("the caret is at %1").arg(pane->textCursor().position())));
    }

    // Changing a level's text style in Notes Master view changes the master's and the notes', and one Undo puts both back.
    void aNotesMasterTextStyleEditIsOneUndoStep()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        if (ed->doc()->pages[0]->notesStoryId.isEmpty()) ed->doc()->pages[0]->notesStoryId = ed->doc()->createStory();
        notesStory(ed)->setPlainText(QStringLiteral("note"));
        ed->undoStack()->clear();
        w.act(QStringLiteral("view.notesMaster"))->trigger();
        deck::NotesLevel look;
        look.size = 22;
        look.color = QColor(0x20, 0x60, 0x40);
        look.indent = 12;
        w.notesPageView()->setNotesLevelStyle(0, look);
        QCOMPARE(deck::notesMasterOf(*ed->doc(), QSizeF(540, 720)).levels.size(), 1);
        QCOMPARE(deck::notesMasterOf(*ed->doc(), QSizeF(540, 720)).levels[0].size, 22.0);
        QCOMPARE(notesStory(ed)->begin().begin().fragment().charFormat().fontPointSize(), 22.0);   // (a step keeps the stories as new ones)
        QCOMPARE(ed->undoStack()->count(), 1);
        ed->undoStack()->undo();
        QVERIFY(deck::notesMasterOf(*ed->doc(), QSizeF(540, 720)).levels.isEmpty());
        QVERIFY(!notesStory(ed)->begin().begin().fragment().charFormat().hasProperty(QTextFormat::FontPointSize));
    }
    // In Notes Master view a click in a level's row picks it; the ordinary size, font, color, and indent commands then change that level's style, each one Undo step, and the notes follow.
    void theFontCommandsChangeThePickedLevelOfTheNotesMaster()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.resize(1440, 900);
        w.newSlide();
        ed->setCurrentPage(0);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        ed->doc()->pages[0]->notesStoryId = ed->doc()->createStory();
        notesStory(ed)->setPlainText(QStringLiteral("note"));
        ed->undoStack()->clear();
        w.act(QStringLiteral("view.notesMaster"))->trigger();
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        auto levels = [&] { return deck::notesMasterOf(*ed->doc(), QSizeF(540, 720)).levels; };
        ed->setFontSize(30);   // (no level picked: nothing changes)
        QVERIFY(levels().isEmpty());
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, v->levelRect(0).center().toPoint());
        QCOMPARE(v->selectedLevel(), 0);
        ed->setFontSize(14);
        QCOMPARE(levels().size(), 1);
        QCOMPARE(levels()[0].size, 14.0);
        QCOMPARE(notesStory(ed)->begin().begin().fragment().charFormat().fontPointSize(), 14.0);   // (the note is at the first level)
        ed->undoStack()->clear();
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, v->levelRect(1).center().toPoint());
        QCOMPARE(v->selectedLevel(), 1);
        ed->setFontSize(30);
        QCOMPARE(levels().size(), 2);
        QCOMPARE(levels()[1].size, 30.0);
        QCOMPARE(levels()[0].size, 14.0);
        QCOMPARE(ed->undoStack()->count(), 1);
        ed->setFontFamily(QStringLiteral("Courier New"));
        ed->setTextColor(ColorRef::rgb(QColor(0x11, 0x44, 0x22)));
        QCOMPARE(levels()[1].family, QStringLiteral("Courier New"));
        QCOMPARE(levels()[1].color, QColor(0x11, 0x44, 0x22));
        w.act(QStringLiteral("para.indentInc"))->trigger();
        QCOMPARE(levels()[1].indent, 72.0);   // (a second level's standard 36 points, and a step of 36)
        QCOMPARE(ed->undoStack()->count(), 4);
        ed->undoStack()->undo();
        QCOMPARE(levels()[1].indent, -1.0);
    }

    // In Notes Master view the Bullets command (a character, and None) sets the bullet of the picked level as one Undo step; the notes of that level show it, it is saved and read again, and
    // with no level picked the command does nothing to the master.
    void theBulletsCommandSetsTheBulletOfThePickedLevelOfTheNotesMaster()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.resize(1440, 900);
        w.newSlide();
        ed->setCurrentPage(0);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        ed->doc()->pages[0]->notesStoryId = ed->doc()->createStory();
        notesStory(ed)->setPlainText(QStringLiteral("note"));
        ed->undoStack()->clear();
        w.act(QStringLiteral("view.notesMaster"))->trigger();
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        auto levels = [&] { return deck::notesMasterOf(*ed->doc(), QSizeF(540, 720)).levels; };
        auto firstBullet = [&] { return notesStory(ed)->begin().textList() ? deck::bulletCharOf(notesStory(ed)->begin().textList()->format()) : QString(); };
        ed->setList(1);   // (no level picked: the master is not changed)
        QVERIFY(levels().isEmpty());
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, v->levelRect(0).center().toPoint());
        QCOMPARE(v->selectedLevel(), 0);
        ed->undoStack()->clear();
        ed->setList(1);
        QCOMPARE(levels().size(), 1);
        QCOMPARE(levels()[0].bullet, QString::fromUtf8("\u2022"));
        QCOMPARE(firstBullet(), QString::fromUtf8("\u2022"));   // (the note is at the first level)
        QCOMPARE(ed->undoStack()->count(), 1);
        ed->setList(1, 0, QString::fromUtf8("\u2713"));
        QCOMPARE(levels()[0].bullet, QString::fromUtf8("\u2713"));
        QCOMPARE(firstBullet(), QString::fromUtf8("\u2713"));
        QCOMPARE(ed->undoStack()->count(), 2);
        // saved and read again, in the notes style of the file and in the note
        QString err;
        auto back = deck::importPresentation(deck::exportPresentation(*ed->doc(), &err), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(deck::notesMasterOf(*back, QSizeF(540, 720)).levels.value(0).bullet, QString::fromUtf8("\u2713"));
        ed->setList(2);   // (numbers are not a level's bullet: nothing changes)
        QCOMPARE(ed->undoStack()->count(), 2);
        ed->setList(0);
        QVERIFY(levels().isEmpty());
        QVERIFY(!notesStory(ed)->begin().textList());
        QCOMPARE(ed->undoStack()->count(), 3);
        ed->undoStack()->undo();
        QCOMPARE(levels()[0].bullet, QString::fromUtf8("\u2713"));
        QCOMPARE(firstBullet(), QString::fromUtf8("\u2713"));
    }

    // A level that is numbered says so in the Notes Master view (its first number and the words), and one with a picture bullet says that; the Bullets command sets a character on it as one Undo
    // step, replacing the number, and Undo brings the number back.
    void aNumberedOrPictureLevelSaysWhichKindItIsAndABulletReplacesIt()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.resize(1440, 900);
        w.newSlide();
        ed->setCurrentPage(0);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act(QStringLiteral("view.notesMaster"))->trigger();
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        deck::NotesLevel numbered, picture, bulleted;
        numbered.numbering = QStringLiteral("arabicPeriod");
        numbered.numberStart = 4;
        picture.pictureBullet = true;
        bulleted.bullet = QString::fromUtf8("\u2022");
        v->setNotesLevelStyle(0, numbered);
        v->setNotesLevelStyle(1, picture);
        v->setNotesLevelStyle(2, bulleted);
        QCOMPARE(v->levelWords(0), QStringLiteral("4. Level 1 text, numbered list"));
        QCOMPARE(v->levelWords(1), QStringLiteral("Level 2 text, picture bullet"));
        QCOMPARE(v->levelWords(2), QString::fromUtf8("\u2022 Level 3 text"));
        QCOMPARE(v->levelWords(3), QStringLiteral("Level 4 text"));
        auto levels = [&] { return deck::notesMasterOf(*ed->doc(), QSizeF(540, 720)).levels; };
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, v->levelRect(0).center().toPoint());
        QCOMPARE(v->selectedLevel(), 0);
        ed->undoStack()->clear();
        ed->setList(2);   // (another number: not a bullet, nothing changes)
        QCOMPARE(ed->undoStack()->count(), 0);
        ed->setList(1, 0, QString::fromUtf8("\u2713"));
        QCOMPARE(levels()[0].bullet, QString::fromUtf8("\u2713"));
        QVERIFY(levels()[0].numbering.isEmpty());
        QCOMPARE(v->levelWords(0), QString::fromUtf8("\u2713 Level 1 text"));
        QCOMPARE(ed->undoStack()->count(), 1);
        ed->undoStack()->undo();
        QCOMPARE(levels()[0].numbering, QStringLiteral("arabicPeriod"));
        QCOMPARE(levels()[0].numberStart, 4);
        QVERIFY(levels()[0].bullet.isEmpty());
        // a picture bullet is replaced by a character the same way, and by none
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, v->levelRect(1).center().toPoint());
        QCOMPARE(v->selectedLevel(), 1);
        ed->setList(0);
        QVERIFY(!levels()[1].pictureBullet);
        QCOMPARE(v->levelWords(1), QStringLiteral("Level 2 text"));
    }

    // The Bullets button of the Notes Master view is a switch on the picked level's own bullet: pressed with the level bulleted it takes the bullet off, whether or not the text's caret is in a list.
    void theBulletsButtonTakesTheBulletOffThePickedLevelOfTheNotesMaster()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.resize(1440, 900);
        w.newSlide();
        ed->setCurrentPage(0);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act(QStringLiteral("view.notesMaster"))->trigger();
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        auto levels = [&] { return deck::notesMasterOf(*ed->doc(), QSizeF(540, 720)).levels; };
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, v->levelRect(0).center().toPoint());
        QCOMPARE(v->selectedLevel(), 0);
        w.act(QStringLiteral("para.bullets"))->trigger();
        QCOMPARE(levels().value(0).bullet, QString::fromUtf8("\u2022"));
        w.act(QStringLiteral("para.bullets"))->trigger();
        QVERIFY(levels().isEmpty() || levels().value(0).bullet.isEmpty());
        w.act(QStringLiteral("para.bullets"))->trigger();
        QCOMPARE(levels().value(0).bullet, QString::fromUtf8("\u2022"));
    }

    // The Slide Image Frame choice of the Notes Master view turns the line round the slide picture of the notes page off and on, as one Undo step, and the printed page follows.
    void theSlideImageFrameChoiceTurnsTheLineOfTheNotesPageOffAndOn()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.resize(1440, 900);
        w.newSlide();
        ed->setCurrentPage(0);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act(QStringLiteral("view.notesMaster"))->trigger();
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        // the darkest pixel across the slide picture's left edge, on the page as printed (one pixel to the point)
        auto edge = [&] {
            const QSizeF paper = v->paper();
            QImage img(int(paper.width()), int(paper.height()), QImage::Format_ARGB32);
            img.fill(Qt::white);
            QPainter p(&img);
            deck::OutputOptions o;
            o.layout = deck::PrintLayout::NotesPages;
            o.hiddenSlides = true;
            o.slides = {0};
            deck::paintOutputPage(&p, *ed->doc(), &ed->cache(), o, 0, paper);
            p.end();
            const QRectF r = deck::notesPageGeometry(deck::notesMasterOf(*ed->doc(), paper), paper, ed->doc()->pageSize()).slideImage;
            int darkest = 255;
            for (int x = int(r.left()) - 1; x <= int(r.left()) + 2; ++x) darkest = std::min(darkest, qGray(img.pixel(x, int(r.center().y()))));
            return darkest;
        };
        QAction *frame = w.act(QStringLiteral("pagemaster.frame"));
        QVERIFY(frame->isChecked());
        QVERIFY2(edge() < 160, qPrintable(QString::number(edge())));
        ed->undoStack()->clear();
        frame->trigger();
        QVERIFY(!deck::notesMasterOf(*ed->doc(), v->paper()).frame);
        QVERIFY(!frame->isChecked());
        QVERIFY2(edge() > 235, qPrintable(QString::number(edge())));
        QCOMPARE(ed->undoStack()->count(), 1);
        ed->undoStack()->undo();
        QVERIFY(deck::notesMasterOf(*ed->doc(), v->paper()).frame);
        QTRY_VERIFY(frame->isChecked());
        QVERIFY(edge() < 160);
        frame->trigger();
        frame->trigger();   // (off, then on again: the step undone was replaced by the first, and a second was made)
        QVERIFY(deck::notesMasterOf(*ed->doc(), v->paper()).frame);
        QCOMPARE(ed->undoStack()->count(), 2);
    }

    // A picture of the Notes Master tab with the Slide Image group showing, for a person to look at (JD_SHOT_DIR names the folder; nothing is made without it).
    void shotNotesMasterTab()
    {
        const QString dir = qEnvironmentVariable("JD_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JD_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1100, 700);
        w.newSlide();
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act(QStringLiteral("view.notesMaster"))->trigger();
        QTRY_VERIFY(w.notesPageView()->isVisible());
        auto frameBox = [&]() -> QCheckBox * {
            for (QCheckBox *c : w.findChildren<QCheckBox *>())
                if (c->text().remove(QLatin1Char('&')) == QLatin1String("Slide Image Frame")) return c;
            return nullptr;
        };
        QTRY_VERIFY(frameBox() && frameBox()->isVisible());
        QDir().mkpath(dir);
        QVERIFY(w.ribbon()->grab().save(dir + QStringLiteral("/notes-master-tab.png")));
    }

    // Words typed after a style is set, into an empty note, take the style of their level; shown, saved, and read again they are the same.
    void aNoteTypedAfterAStyleIsSetTakesItAndKeepsItThroughASave()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        w.resize(900, 900);
        w.show();
        deck::NotesLevel level;
        level.size = 18;
        level.family = QStringLiteral("Courier New");
        level.color = QColor(0x20, 0x60, 0x40);
        level.indent = 10;
        deck::setNotesLevel(*ed->doc(), 0, level);
        NotesPane *pane = w.notesPane();
        pane->reload();
        QVERIFY(pane->takeTarget());
        QTest::keyClicks(pane, QStringLiteral("Typed later"));
        pane->commit();
        QTextDocument *story = notesStory(ed);
        QVERIFY(story);
        auto look = [](QTextDocument *s) {
            const QTextBlock b = s->begin();
            return std::tuple(b.begin().fragment().charFormat().fontPointSize(), b.begin().fragment().charFormat().fontFamilies().toStringList(), b.begin().fragment().charFormat().foreground().color(),
                              b.blockFormat().leftMargin());
        };
        QCOMPARE(story->toPlainText(), QStringLiteral("Typed later"));
        QCOMPARE(look(story), std::tuple(18.0, QStringList{QStringLiteral("Courier New")}, QColor(0x20, 0x60, 0x40), 10.0));
        QString err;
        auto back = deck::importPresentation(deck::exportPresentation(*ed->doc(), &err), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(look(back->storyDoc(back->pages[0]->notesStoryId)), look(story));
    }
};

JP_TEST_CLASS(DeckNotesListTests)
#include "tst_deck_noteslists.moc"
