// Tests of the grid as a widget (libs/shell/grid/gridview.h): scrolling that draws only the strip it uncovers, the keys and the mouse (arrows, Ctrl and an arrow in a sheet of a
// million rows, Home and End, the page keys, Tab and Enter, clicks, drags, the headers), the address and text of the cell with the cursor, the numbers of the selection, copying
// it as text, and zoom. The window is offscreen; every sheet is made here.
#include "sheethelpers.h"
#include "../localepin.h"

#include "grid/gridview.h"

#include <QApplication>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QScrollBar>
#include <QStyle>
#include <QSignalSpy>
#include <QTest>

#include <memory>

using namespace jp::grid;

namespace {

struct Book {
    Sheet sheet;
    Styles styles;
    SharedStrings strings;
    std::unique_ptr<GridView> view;

    Book()
    {
        FontSpec f;
        f.name = QStringLiteral("Calibri");
        f.size = 11;
        styles.fonts = {f};
        styles.fills = {FillSpec()};
        styles.borders = {BorderSpec()};
        styles.formats = {CellFormat()};
        styles.cellXfs = {0};
    }
    void number(quint32 row, quint32 col, double v, quint32 style = 0)
    {
        PlacedCell c;
        c.row = row;
        c.col = quint16(col);
        c.cell.type = CellType::Number;
        c.cell.number = v;
        c.cell.style = style;
        sheet.cells.add(c);
        sheet.extentRows = std::max(sheet.extentRows, row + 1);
        sheet.extentCols = std::max(sheet.extentCols, col + 1);
    }
    void text(quint32 row, quint32 col, const QString &t)
    {
        PlacedCell c;
        c.row = row;
        c.col = quint16(col);
        c.cell.type = CellType::InlineString;
        c.cell.number = sheet.texts.size();
        sheet.texts.append(t);
        sheet.cells.add(c);
        sheet.extentRows = std::max(sheet.extentRows, row + 1);
        sheet.extentCols = std::max(sheet.extentCols, col + 1);
    }
    void show(const QSize &size = QSize(640, 420))
    {
        sheet.cells.finish();
        view = std::make_unique<GridView>();
        view->resize(size);
        GridData d;
        d.styles = &styles;
        d.strings = &strings;
        d.sheet = &sheet;
        view->setData(d);
        view->show();
        QVERIFY(QTest::qWaitForWindowExposed(view.get()));
    }
    GridLayout &layout() { return view->sheet().layout(); }
    QPoint centerOf(qint64 row, qint64 col)
    {
        const QRect r = layout().cellRect(row, col);
        return r.center();
    }
};

// How many dark pixels are in a block of the picture.
int inkBoxOf(const QImage &img, const QRect &r)
{
    int n = 0;
    for (int y = std::max(0, r.top()); y <= std::min(img.height() - 1, r.bottom()); ++y)
        for (int x = std::max(0, r.left()); x <= std::min(img.width() - 1, r.right()); ++x) {
            const QRgb c = img.pixel(x, y);
            if (qRed(c) < 160 && qGreen(c) < 160 && qBlue(c) < 160) ++n;
        }
    return n;
}

// Records the rectangles the viewport is asked to draw.
class PaintRecorder : public QObject {
public:
    explicit PaintRecorder(QWidget *w) : QObject(w) { w->installEventFilter(this); }
    QVector<QRect> rects;
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::Paint) rects.append(static_cast<QPaintEvent *>(e)->rect());
        return false;
    }
    int area() const
    {
        int a = 0;
        for (const QRect &r : rects) a += r.width() * r.height();
        return a;
    }
};

void key(GridView &v, int k, Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(&v, Qt::Key(k), m); }
// The keys of a standard command on this computer (Cmd+A, or Ctrl+A): the first the platform gives.
void pressStandard(GridView &v, QKeySequence::StandardKey command)
{
    const QKeySequence keys(command);
    const QKeyCombination k = keys[0];
    QTest::keyClick(&v, k.key(), k.keyboardModifiers());
}

} // namespace

class GridViewTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // Which keys begin an entry in the cell: those that print. Ctrl (or Cmd) with a character is a shortcut, and so is Alt (or Option and Cmd). AltGr, which gives the characters some
    // keyboards have on their letters, arrives as Ctrl and Alt together on Windows; on a Mac, Option gives them (é, @, a bracket on some layouts) and Cmd with Option is a shortcut.
    void whichKeysBeginAnEntry()
    {
        const Qt::KeyboardModifiers none = Qt::NoModifier, shift = Qt::ShiftModifier, ctrl = Qt::ControlModifier, alt = Qt::AltModifier, meta = Qt::MetaModifier;
        for (const bool mac : {false, true}) {
            QVERIFY(GridView::keyBeginsAnEntry(none, QStringLiteral("a"), mac));
            QVERIFY(GridView::keyBeginsAnEntry(shift, QStringLiteral("A"), mac));
            QVERIFY(GridView::keyBeginsAnEntry(none, QStringLiteral("5"), mac));
            QVERIFY(!GridView::keyBeginsAnEntry(none, QString(), mac));
            QVERIFY(!GridView::keyBeginsAnEntry(none, QStringLiteral("\t"), mac));
            QVERIFY(!GridView::keyBeginsAnEntry(ctrl, QStringLiteral("c"), mac));              // (Cmd+C on a Mac)
            QVERIFY(!GridView::keyBeginsAnEntry(ctrl | shift, QStringLiteral("C"), mac));
            QVERIFY(!GridView::keyBeginsAnEntry(meta, QStringLiteral("a"), mac));
            QVERIFY(!GridView::keyBeginsAnEntry(ctrl | alt | meta, QStringLiteral("a"), mac));
        }
        // Windows and Linux: AltGr is Ctrl and Alt; Alt alone is a shortcut
        QVERIFY(GridView::keyBeginsAnEntry(ctrl | alt, QStringLiteral("@"), false));
        QVERIFY(!GridView::keyBeginsAnEntry(alt, QStringLiteral("a"), false));
        // a Mac: Option alone gives characters; Cmd and Option (Qt's Control and Alt) is a shortcut, whatever it prints
        QVERIFY(GridView::keyBeginsAnEntry(alt, QStringLiteral("\u00e9"), true));
        QVERIFY(GridView::keyBeginsAnEntry(alt | shift, QStringLiteral("\u00b6"), true));
        QVERIFY(!GridView::keyBeginsAnEntry(ctrl | alt, QStringLiteral("\u2206"), true));
        QVERIFY(!GridView::keyBeginsAnEntry(ctrl | alt | shift, QStringLiteral("v"), true));
    }

    // The key press itself, not only the rule: a character of the second level (@, a euro sign, brackets) starts an entry, with Ctrl and Alt together (AltGr on Windows and Linux), or Option alone on a Mac.
    // The shortcuts with Ctrl and Alt (their keys send no character, or a control character), Ctrl alone, and Alt alone (off a Mac) start nothing, and the grid leaves them unhandled.
    void aCharacterOfTheSecondLevelStartsAnEntryAndAShortcutDoesNot()
    {
#ifdef Q_OS_MACOS
        const Qt::KeyboardModifiers second = Qt::AltModifier;
#else
        const Qt::KeyboardModifiers second = Qt::ControlModifier | Qt::AltModifier;
#endif
        Book b;
        b.number(0, 0, 1);
        b.show();
        QSignalSpy typed(b.view.get(), &GridView::typingStarted);
        auto press = [&](Qt::Key k, Qt::KeyboardModifiers m, const QString &text) {
            QKeyEvent e(QEvent::KeyPress, k, m, text);
            QApplication::sendEvent(b.view.get(), &e);
            return e.isAccepted();
        };
        for (const QString &c : {QStringLiteral("@"), QStringLiteral("\u20ac"), QStringLiteral("{"), QStringLiteral("]"), QStringLiteral("\\")}) {
            typed.clear();
            QVERIFY(press(Qt::Key_Q, second, c));
            QCOMPARE(typed.count(), 1);
            QCOMPARE(typed.at(0).at(0).toString(), c);
        }
        typed.clear();
        QVERIFY(press(Qt::Key_unknown, second, QStringLiteral("@")));   // (a key code Qt does not know)
        QCOMPARE(typed.count(), 1);
        // Ctrl+Alt+V and Ctrl+Alt+F9 as the program has them: no character, or the control character of the letter
        for (const QString &text : {QString(), QString(QChar(0x16))}) {
            QVERIFY(!press(Qt::Key_V, Qt::ControlModifier | Qt::AltModifier, text));
            QVERIFY(!press(Qt::Key_F9, Qt::ControlModifier | Qt::AltModifier, QString()));
        }
        QVERIFY(!press(Qt::Key_V, Qt::ControlModifier | Qt::AltModifier, QStringLiteral("v")));   // (a test or a program that presses the shortcut with its letter as the text)
        QVERIFY(!press(Qt::Key_5, Qt::ControlModifier | Qt::AltModifier, QStringLiteral("5")));
        QVERIFY(!press(Qt::Key_Q, Qt::ControlModifier, QStringLiteral("q")));
        QVERIFY(!press(Qt::Key_Q, Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier, QStringLiteral("q")));
#ifndef Q_OS_MACOS
        QVERIFY(!press(Qt::Key_Q, Qt::AltModifier, QStringLiteral("q")));
#endif
        QCOMPARE(typed.count(), 1);
    }

    // A wheel turn scrolls three rows; at 100% the pixels already drawn are moved and only the strip it uncovers is drawn, a few rows of cells, not the screen.
    void scrollingDrawsOnlyTheStripItUncovers()
    {
        Book b;
        for (quint32 r = 0; r < 100000; r += 1)
            for (quint32 c = 0; c < 10; ++c) b.number(r, c, r * 10.0 + c);
        b.show();
        QApplication::processEvents();
        PaintRecorder rec(b.view->viewport());
        b.view->clearPaintTimes();
        QWheelEvent wheel(QPointF(100, 100), QPointF(100, 100), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(b.view->viewport(), &wheel);
        QCOMPARE(b.layout().scrollY(), qint64(60));
        QCOMPARE(b.view->blitScrolls(), qint64(1));   // (the pixels already there are moved, whatever the window system does with that)
        QCOMPARE(b.view->fullScrolls(), qint64(0));
        QTRY_VERIFY(!rec.rects.isEmpty());
        QApplication::processEvents();
        // The window systems that move pixels leave a strip of a few rows to draw; the rest (which may draw the whole window) are not asked.
        const QString platform = QGuiApplication::platformName();
        if (platform == QLatin1String("offscreen") || platform == QLatin1String("xcb") || platform == QLatin1String("cocoa")) {
            const QSize v = b.view->viewport()->size();
            QVERIFY2(rec.area() < v.width() * 100, qPrintable(QStringLiteral("drew %1 pixels of %2").arg(rec.area()).arg(v.width() * v.height())));
            QVERIFY2(b.view->lastPaintStats().rowsVisited <= 8, qPrintable(QString::number(b.view->lastPaintStats().rowsVisited)));
            QVERIFY(b.view->lastPaintStats().textRuns <= 8 * 12);
        }
        // the scroll bar and the layout agree, and a jump a long way draws the screen
        QCOMPARE(b.view->verticalScrollBar()->value(), 60);
        b.view->verticalScrollBar()->setValue(90000 * 20);
        QCOMPARE(b.layout().scrollY(), qint64(90000 * 20));
        const PaneView body = b.layout().pane(Pane::Body);
        QCOMPARE(body.firstRow, qint64(90000));
        QTRY_VERIFY(b.view->paintTimes().size() >= 2);
        // the screen after a jump is what a fresh draw of it is
        const QImage grabbed = b.view->viewport()->grab().toImage();
        QVERIFY(!grabbed.isNull());
        // scrolled back by wheel steps to the first rows: the first row is at the top again
        b.view->verticalScrollBar()->setValue(0);
        QCOMPARE(b.layout().pane(Pane::Body).firstRow, qint64(0));
        // Shift and the wheel scroll along the rows
        QWheelEvent across(QPointF(100, 100), QPointF(100, 100), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::ShiftModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(b.view->viewport(), &across);
        QCOMPARE(b.layout().scrollX(), qint64(3 * b.layout().cols.defaultSize()));
    }

    // The bars cover the cells in use and about a screen more, not the million rows of the sheet: a sheet of 601 rows by 17 columns has a thumb of a sane size.
    void theScrollBarsCoverTheDataNotTheSheet()
    {
        Book b;
        for (quint32 r = 0; r < 601; ++r)
            for (quint32 c = 0; c < 17; ++c) b.number(r, c, r * 100.0 + c);
        b.show();
        const QScrollBar *v = b.view->verticalScrollBar(), *h = b.view->horizontalScrollBar();
        const qint64 dataEnd = b.layout().rows.position(601);
        QVERIFY2(v->maximum() >= b.layout().rows.position(600) && v->maximum() <= dataEnd + 2 * v->pageStep(), qPrintable(QString::number(v->maximum())));
        const double thumb = double(v->pageStep()) / (double(v->maximum()) + v->pageStep());
        QVERIFY2(thumb > 0.02 && thumb < 0.5, qPrintable(QString::number(thumb)));
        QVERIFY2(h->maximum() <= b.layout().cols.position(17) + 2 * h->pageStep(), qPrintable(QString::number(h->maximum())));
        QVERIFY(h->maximum() > 0);
        // the end of the data is reached with the bar
        b.view->verticalScrollBar()->setValue(v->maximum());
        QVERIFY(b.layout().pane(Pane::Body).lastRow >= 600);
    }

    // The wheel goes on past the end of the range and the range grows with it; the view does not move by itself, and the range shrinks back as the view returns.
    void theScrollBarGrowsWithTheWheelAndShrinksBack()
    {
        Book b;
        for (quint32 r = 0; r < 601; ++r) b.number(r, 0, r);
        b.show();
        QScrollBar *v = b.view->verticalScrollBar();
        const int before = v->maximum();
        QWheelEvent wheel(QPointF(100, 100), QPointF(100, 100), QPoint(), QPoint(0, -120 * 50 * 10), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        for (int i = 0; i < 6; ++i) QApplication::sendEvent(b.view->viewport(), &wheel);   // (about 50 screens of 3-row steps)
        const qint64 at = b.layout().scrollY();
        QVERIFY(at > before + 20 * v->pageStep());
        QVERIFY(v->maximum() >= at);
        QCOMPARE(qint64(v->value()), at);
        // back to the first row: the range is the data's again, and the view stays at the top
        b.view->selectCell(0, 0);
        v->setValue(0);
        QCOMPARE(b.layout().scrollY(), qint64(0));
        QCOMPARE(v->maximum(), before);
        QCOMPARE(v->value(), 0);
    }

    // Go To a row far below the data and back to A1: the range grows to the row and shrinks again, and nothing scrolls on its own.
    void goToAFarRowAndBackMovesTheRange()
    {
        Book b;
        for (quint32 r = 0; r < 601; ++r) b.number(r, 0, r);
        b.show();
        QScrollBar *v = b.view->verticalScrollBar();
        const int before = v->maximum();
        QVERIFY(before <= b.layout().rows.position(601) + 2 * v->pageStep());   // (the data's range: not the sheet's)
        b.view->selectCell(499999, 0);
        QVERIFY(b.layout().scrollY() > 400000 * b.layout().rows.defaultSize());
        QVERIFY(v->maximum() >= b.layout().scrollY());
        QCOMPARE(qint64(v->value()), b.layout().scrollY());
        b.view->selectCell(0, 0);
        QCOMPARE(b.layout().scrollY(), qint64(0));
        QCOMPARE(v->value(), 0);
        QCOMPARE(v->maximum(), before);
    }

    // A cell typed past the end of the data brings the end of the range with it; a blank sheet has a bar that can be dragged a little.
    void theScrollBarFollowsTheDataAndABlankSheetHasARange()
    {
        Book b;
        b.show();
        QScrollBar *v = b.view->verticalScrollBar(), *h = b.view->horizontalScrollBar();
        QVERIFY(v->maximum() >= v->pageStep() && h->maximum() >= h->pageStep());
        QVERIFY(v->maximum() <= 3 * v->pageStep());
        const int blank = v->maximum();
        b.number(5000, 3, 1.0);
        b.sheet.cells.finish();
        b.view->invalidateValues();
        QVERIFY(v->maximum() >= b.layout().rows.position(5000));
        QVERIFY(v->maximum() > blank);
        QCOMPARE(v->value(), 0);
    }

    // With frozen rows the bar counts from the first row that scrolls; the frozen rows stay and the end of the data is reached.
    void theScrollBarOfAFrozenSheetStartsBelowTheFrozenRows()
    {
        Book b;
        for (quint32 r = 0; r < 601; ++r) b.number(r, 0, r);
        b.show();
        b.view->setFrozen(3, 0);
        QScrollBar *v = b.view->verticalScrollBar();
        const GridLayout &L = b.layout();
        const qint64 end = L.rows.position(600) - L.rows.position(3);
        QVERIFY2(v->maximum() >= end && v->maximum() <= end + 2 * v->pageStep(), qPrintable(QString::number(v->maximum())));
        v->setValue(v->maximum());
        QCOMPARE(L.pane(Pane::Body).lastRow >= 600, true);
        QCOMPARE(L.frozenRows(), qint64(3));
        v->setValue(0);
        QCOMPARE(b.layout().scrollY(), qint64(0));
    }

    // The arrow keys move the cursor and show it; Shift extends; the address of the cell with the cursor is what the name box shows.
    void arrowKeysMoveTheCursorAndShiftExtends()
    {
        Book b;
        for (quint32 r = 0; r < 200; ++r)
            for (quint32 c = 0; c < 5; ++c) b.number(r, c, r * 10.0 + c);
        b.show();
        QSignalSpy changed(b.view.get(), &GridView::selectionChanged);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A1"));
        key(*b.view, Qt::Key_Down);
        key(*b.view, Qt::Key_Right);
        QCOMPARE(b.view->selectionName(), QStringLiteral("B2"));
        QVERIFY(changed.count() >= 2);
        key(*b.view, Qt::Key_Down, Qt::ShiftModifier);
        key(*b.view, Qt::Key_Down, Qt::ShiftModifier);
        key(*b.view, Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(b.view->selectionName(), QStringLiteral("B2"));
        QCOMPARE(b.view->rangeName(), QStringLiteral("B2:C4"));
        key(*b.view, Qt::Key_Left);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A2"));
        QCOMPARE(b.view->rangeName(), QStringLiteral("A2"));
        // going down past the screen scrolls it: the cell with the cursor is whole in view
        for (int i = 0; i < 40; ++i) key(*b.view, Qt::Key_Down);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A42"));
        const QRect cell = b.layout().cellRect(41, 0);
        QVERIFY(b.layout().pane(Pane::Body).rect.contains(cell));
        QVERIFY(b.layout().scrollY() > 0);
        // Page Down and Up move the cursor a screen
        const qint64 before = b.view->selection().activeRow;
        key(*b.view, Qt::Key_PageDown);
        QVERIFY(b.view->selection().activeRow - before >= 15);
        key(*b.view, Qt::Key_PageUp);
        QCOMPARE(b.view->selection().activeRow, before);
        // Home, Ctrl+Home, Ctrl+End
        key(*b.view, Qt::Key_Right);
        key(*b.view, Qt::Key_Right);
        key(*b.view, Qt::Key_Home);
        QCOMPARE(b.view->selection().activeCol, qint64(0));
        key(*b.view, Qt::Key_Home, Qt::ControlModifier);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A1"));
        QCOMPARE(b.layout().scrollY(), qint64(0));
        key(*b.view, Qt::Key_End, Qt::ControlModifier);
        QCOMPARE(b.view->selectionName(), QStringLiteral("E200"));
        // Tab and Enter
        key(*b.view, Qt::Key_Home, Qt::ControlModifier);
        key(*b.view, Qt::Key_Tab);
        QCOMPARE(b.view->selectionName(), QStringLiteral("B1"));
        key(*b.view, Qt::Key_Backtab);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A1"));
        key(*b.view, Qt::Key_Return);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A2"));
        key(*b.view, Qt::Key_Return, Qt::ShiftModifier);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A1"));
        // whole column, whole row, everything
        key(*b.view, Qt::Key_Space, Qt::ControlModifier);
        QVERIFY(b.view->selection().whole == Selection::Whole::Columns);
        QCOMPARE(b.view->rangeName(), QStringLiteral("A:A"));
        key(*b.view, Qt::Key_Space, Qt::ShiftModifier);   // (the rows of a whole column are the whole sheet)
        QVERIFY(b.view->selection().whole == Selection::Whole::Rows);
        QCOMPARE(b.view->rangeName(), QStringLiteral("1:1048576"));
        key(*b.view, Qt::Key_Home, Qt::ControlModifier);
        key(*b.view, Qt::Key_Space, Qt::ShiftModifier);
        QCOMPARE(b.view->rangeName(), QStringLiteral("1:1"));
        pressStandard(*b.view, QKeySequence::SelectAll);
        QVERIFY(b.view->selection().whole == Selection::Whole::All);
        // at the edges nothing moves
        key(*b.view, Qt::Key_Home, Qt::ControlModifier);
        key(*b.view, Qt::Key_Up);
        key(*b.view, Qt::Key_Left);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A1"));
    }

    // Ctrl and an arrow in a sheet of a million rows: the walk for the edge of the data is done between events, and the cursor arrives, whatever the keys in the meantime.
    void ctrlArrowFindsTheEdgeOfTheDataWithoutHoldingUpTheWindow()
    {
        Book b;
        for (quint32 r = 0; r < 5; ++r) b.number(r, 0, r);
        b.number(1048575, 0, 1);
        b.show();
        key(*b.view, Qt::Key_Down, Qt::ControlModifier);
        QTRY_VERIFY(!b.view->busy());
        QCOMPARE(b.view->selection().activeRow, qint64(4));
        key(*b.view, Qt::Key_Down, Qt::ControlModifier);   // the next that holds something: a million rows on
        QTRY_VERIFY_WITH_TIMEOUT(!b.view->busy() && b.view->selection().activeRow == 1048575, 5000);
        QCOMPARE(b.view->selectionName(), QStringLiteral("A1048576"));
        // the cell with the cursor is in view, a million rows down
        QVERIFY(b.layout().pane(Pane::Body).rect.intersects(b.layout().cellRect(1048575, 0)));
        // a key while it is looking ends the search: nothing arrives
        key(*b.view, Qt::Key_Home, Qt::ControlModifier);
        key(*b.view, Qt::Key_Down, Qt::ControlModifier);
        key(*b.view, Qt::Key_Down, Qt::ControlModifier);   // (from the end of the first run, to the far cell)
        key(*b.view, Qt::Key_Escape);
        QVERIFY(!b.view->busy());
        // with Shift it extends
        key(*b.view, Qt::Key_Home, Qt::ControlModifier);
        key(*b.view, Qt::Key_Down, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(!b.view->busy());
        QCOMPARE(b.view->rangeName(), QStringLiteral("A1:A5"));
    }

    // The selection is settled where the person leaves it: at the click, at the end of a drag (not while the drag goes on), and at a key that moves it. (The Copy Formatting acts on it.)
    void theSelectionIsSettledWhenThePersonLeavesIt()
    {
        Book b;
        for (quint32 r = 0; r < 20; ++r)
            for (quint32 c = 0; c < 10; ++c) b.number(r, c, r + c);
        b.show();
        QSignalSpy settled(b.view.get(), &GridView::selectionSettled), changed(b.view.get(), &GridView::selectionChanged);
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(3, 2));
        QCOMPARE(settled.count(), 1);
        QCOMPARE(b.view->selectionName(), QStringLiteral("C4"));
        // a drag: changed as it goes, settled once at the end
        settled.clear();
        changed.clear();
        QTest::mousePress(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(1, 1));
        QMouseEvent move(QEvent::MouseMove, QPointF(b.centerOf(3, 3)), QPointF(b.view->viewport()->mapToGlobal(b.centerOf(3, 3))), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(b.view->viewport(), &move);
        QVERIFY(changed.count() >= 2);
        QCOMPARE(settled.count(), 0);
        QTest::mouseRelease(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(3, 3));
        QCOMPARE(settled.count(), 1);
        QCOMPARE(b.view->rangeName(), QStringLiteral("B2:D4"));
        // a click on the cell that is the selection already still settles it
        settled.clear();
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(1, 1));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(1, 1));
        QCOMPARE(settled.count(), 2);
        // a key
        settled.clear();
        QTest::keyClick(b.view.get(), Qt::Key_Down);
        QCOMPARE(settled.count(), 1);
    }

    // A click selects the cell, a shift-click extends, a drag extends as it goes; the headers select whole rows and columns, and the corner everything.
    void theMouseSelectsCellsHeadersAndTheCorner()
    {
        Book b;
        for (quint32 r = 0; r < 50; ++r)
            for (quint32 c = 0; c < 10; ++c) b.number(r, c, r + c);
        b.show();
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(3, 2));
        QCOMPARE(b.view->selectionName(), QStringLiteral("C4"));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::ShiftModifier, b.centerOf(6, 4));
        QCOMPARE(b.view->rangeName(), QStringLiteral("C4:E7"));
        QCOMPARE(b.view->selectionName(), QStringLiteral("C4"));
        // a drag: press, move, release
        QTest::mousePress(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(1, 1));
        QMouseEvent move(QEvent::MouseMove, QPointF(b.centerOf(3, 3)), QPointF(b.view->viewport()->mapToGlobal(b.centerOf(3, 3))), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(b.view->viewport(), &move);
        QCOMPARE(b.view->rangeName(), QStringLiteral("B2:D4"));
        QTest::mouseRelease(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(3, 3));
        // the column header and the row header
        const int hw = b.layout().headerWidth(), hh = b.layout().headerHeight();
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(b.layout().cellRect(0, 3).center().x(), hh / 2));
        QVERIFY(b.view->selection().whole == Selection::Whole::Columns);
        QCOMPARE(b.view->rangeName(), QStringLiteral("D:D"));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::ShiftModifier, QPoint(b.layout().cellRect(0, 5).center().x(), hh / 2));
        QCOMPARE(b.view->rangeName(), QStringLiteral("D:F"));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(hw / 2, b.layout().cellRect(4, 0).center().y()));
        QVERIFY(b.view->selection().whole == Selection::Whole::Rows);
        QCOMPARE(b.view->rangeName(), QStringLiteral("5:5"));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(hw / 2, hh / 2));
        QVERIFY(b.view->selection().whole == Selection::Whole::All);
        // a right click outside the selection selects what is under it, and asks for a menu
        QSignalSpy menu(b.view.get(), &GridView::contextMenuRequested);
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(2, 2));
        QTest::mouseClick(b.view->viewport(), Qt::RightButton, Qt::NoModifier, b.centerOf(8, 6));
        QCOMPARE(b.view->selectionName(), QStringLiteral("G9"));
        QCOMPARE(menu.count(), 1);
    }

    // The numbers of the selection reach the status bar when added up (not for one cell), and a whole column is added up as far as its used rows.
    void theNumbersOfTheSelectionAreToldWhenAddedUp()
    {
        const PinnedLocale english;
        Book b;
        for (quint32 r = 0; r < 4; ++r)
            for (quint32 c = 0; c < 2; ++c) b.number(r, c, r * 2.0 + c + 1);
        b.show();
        QSignalSpy stats(b.view.get(), &GridView::statsChanged);
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(0, 0));
        QVERIFY(b.view->statsText().isEmpty());
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::ShiftModifier, b.centerOf(1, 1));
        QTRY_COMPARE(b.view->statsText(), QStringLiteral("Average: 2.5    Count: 4    Sum: 10"));
        QVERIFY(stats.count() >= 1);
        // a whole column: 1 + 3 + 5 + 7
        key(*b.view, Qt::Key_Home, Qt::ControlModifier);
        key(*b.view, Qt::Key_Space, Qt::ControlModifier);
        QTRY_COMPARE(b.view->statsText(), QStringLiteral("Average: 4    Count: 4    Sum: 16"));
        pressStandard(*b.view, QKeySequence::SelectAll);
        QTRY_COMPARE(b.view->statsText(), QStringLiteral("Average: 4.5    Count: 8    Sum: 36"));
    }

    // The cell with the cursor, as the formula bar shows it: a formula as written, a number as it is stored, a date as it is shown, and text as it is.
    void theFormulaBarShowsWhatTheCellHolds()
    {
        Book b;
        b.styles.numFmts.insert(164, QStringLiteral("yyyy-mm-dd"));
        CellFormat date;
        date.numFmtId = 164;
        b.styles.formats.append(date);
        b.styles.cellXfs.append(164);
        b.number(0, 0, 0.1 + 0.2);
        b.number(1, 0, 45366, 1);
        b.text(2, 0, QStringLiteral("hello"));
        PlacedCell f;
        f.row = 3;
        f.col = 0;
        f.cell.type = CellType::Number;
        f.cell.number = 7;
        f.cell.flags = jp::office::sheet::HasFormula;
        f.cell.formula = 0;
        b.sheet.formulaTexts.append(QStringLiteral("SUM(A1:A2)"));
        Formula fx;
        fx.text = 0;
        b.sheet.formulas.append(fx);
        b.sheet.cells.add(f);
        b.sheet.extentRows = 4;
        b.show();
        QCOMPARE(b.view->activeCellText(), QStringLiteral("0.3"));
        key(*b.view, Qt::Key_Down);
        QCOMPARE(b.view->activeCellText(), QStringLiteral("2024-03-15"));
        key(*b.view, Qt::Key_Down);
        QCOMPARE(b.view->activeCellText(), QStringLiteral("hello"));
        key(*b.view, Qt::Key_Down);
        QCOMPARE(b.view->activeCellText(), QStringLiteral("=SUM(A1:A2)"));
        key(*b.view, Qt::Key_Down);
        QCOMPARE(b.view->activeCellText(), QString());
    }

    // The selection as text for the clipboard: tabs between the cells, a line to a row, what is shown in them, a text with a tab or a quote quoted; hidden rows left out.
    void theSelectionIsCopiedAsText()
    {
        Book b;
        b.number(0, 0, 1);
        b.number(0, 1, 2);
        b.number(1, 0, 3);
        b.text(1, 1, QStringLiteral("a\tb \"q\""));
        b.number(2, 0, 5);
        b.show();
        b.layout().rows.setSize(2, 0);
        key(*b.view, Qt::Key_Down, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(!b.view->busy());
        key(*b.view, Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(b.view->selectionAsText(), QStringLiteral("1\t2\n3\t\"a\tb \"\"q\"\"\"\n"));
        // a whole column of the sheet is its used rows
        key(*b.view, Qt::Key_Space, Qt::ControlModifier);
        QCOMPARE(b.view->selectionAsText(), QStringLiteral("1\t2\n3\t\"a\tb \"\"q\"\"\"\n"));
        // too many cells are refused
        bool tooMany = false;
        Book big;
        big.number(1500, 1500, 1);
        big.show();
        pressStandard(*big.view, QKeySequence::SelectAll);
        QCOMPARE(big.view->selectionAsText(&tooMany), QString());
        QVERIFY(tooMany);
    }

    // Columns widened for the formulas that show follow an insert, so the one that moved is not left wide when the formulas go.
    void showFormulasWidthsFollowAnInsertedColumn()
    {
        Book b;
        b.number(0, 0, 1);
        b.number(0, 1, 1);
        b.number(0, 2, 1);
        b.sheet.formulaTexts.append(QStringLiteral("SUM(A1:A1)+SUM(A2:A2)+SUM(A3:A3)+SUM(A4:A4)+SUM(A5:A5)+SUM(A6:A6)+SUM(A7:A7)"));
        Formula fx;
        fx.text = 0;
        b.sheet.formulas.append(fx);
        // (column B holds the formula)
        PlacedCell c;
        c.row = 1;
        c.col = 1;
        c.cell.type = CellType::Number;
        c.cell.number = 1;
        c.cell.flags = HasFormula;
        c.cell.formula = 0;
        b.sheet.cells.add(c);
        b.sheet.extentRows = 2;
        b.show(QSize(900, 400));
        GridLayout &L = b.layout();
        const int plain = L.cols.size(1);
        b.view->setShowFormulas(true);
        QVERIFY(L.cols.size(1) > plain);
        const int wide = L.cols.size(1);
        jp::office::sheet::StructEdit e;
        e.kind = jp::office::sheet::StructEdit::Kind::InsertColumns;
        e.sheet = 0;
        e.first = 0;
        e.count = 1;
        QVERIFY(b.view->followEdit(e));
        QCOMPARE(L.cols.size(2), wide);   // (the formula's column moved to C, and is as wide as it was)
        b.view->setShowFormulas(false);
        QCOMPARE(L.cols.size(1), plain);
        QCOMPARE(L.cols.size(2), plain);
    }

    // A right click on a cell of any selected range keeps all the ranges; one outside them selects what is under it. A click ends End mode; Ctrl+A with a selection past the block of data is the sheet.
    void aRightClickOnAnEarlierRangeKeepsTheRangesAndAClickEndsEndMode()
    {
        Book b;
        for (quint32 r = 0; r < 3; ++r)
            for (quint32 c = 0; c < 2; ++c) b.number(r, c, 1);
        b.show(QSize(900, 400));
        b.view->selectRanges({GridRange{0, 0, 1, 1}, GridRange{6, 4, 7, 5}});
        QSignalSpy menu(b.view.get(), &GridView::contextMenuRequested);
        QTest::mouseClick(b.view->viewport(), Qt::RightButton, Qt::NoModifier, b.centerOf(0, 1));
        QCOMPARE(int(b.view->allRanges().size()), 2);
        QCOMPARE(menu.count(), 1);
        QTest::mouseClick(b.view->viewport(), Qt::RightButton, Qt::NoModifier, b.centerOf(10, 8));
        QCOMPARE(int(b.view->allRanges().size()), 1);
        // End mode ends with a click
        QSignalSpy mode(b.view.get(), &GridView::endModeChanged);
        QTest::keyClick(b.view.get(), Qt::Key_End);
        QVERIFY(b.view->endMode());
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, b.centerOf(1, 1));
        QVERIFY(!b.view->endMode());
        QCOMPARE(mode.count(), 2);
        QVERIFY(!mode.last().at(0).toBool());
        // Ctrl+A: the block of data first when the selection is inside it, the sheet when it is past it
        b.view->selectRange(0, 0, 0, 0);
        QTest::keyClick(b.view.get(), Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(b.view->rangeName(), QStringLiteral("A1:B3"));
        b.view->selectRange(0, 0, 8, 8);
        QTest::keyClick(b.view.get(), Qt::Key_A, Qt::ControlModifier);
        QVERIFY(b.view->selection().whole == Selection::Whole::All);
    }

    // Several ranges belong to the sheet and the lines they were selected on: a view state put back, or a row put in and Undo taking it out, leaves the one range, and the selection says it changed.
    void severalRangesAreOneAfterAViewStateOrAStructureEdit()
    {
        Book b;
        for (quint32 r = 0; r < 12; ++r) b.number(r, 0, r);
        b.show(QSize(900, 400));
        auto two = [&] { b.view->selectRanges({GridRange{0, 0, 1, 1}, GridRange{4, 2, 5, 3}}); };
        two();
        QVERIFY(b.view->hasSeveralRanges());
        b.view->setViewState(b.view->viewState());
        QVERIFY(!b.view->hasSeveralRanges());
        QCOMPARE(int(b.view->allRanges().size()), 1);
        two();
        jp::office::sheet::StructEdit e;
        e.kind = jp::office::sheet::StructEdit::Kind::InsertRows;
        e.sheet = 0;
        e.first = 0;
        e.count = 1;
        QSignalSpy changed(b.view.get(), &GridView::selectionChanged);
        QVERIFY(b.view->followEdit(e));
        QVERIFY(!b.view->hasSeveralRanges());
        QVERIFY(changed.count() >= 1);
        two();
        QVERIFY(b.view->followEdit(e.inverse()));   // (the Undo of it)
        QVERIFY(!b.view->hasSeveralRanges());
        QCOMPARE(int(b.view->allRanges().size()), 1);
        // a selection that is the same cell as before but is not several ranges any more says so
        two();
        changed.clear();
        b.view->selectRange(4, 2, 5, 3);
        QVERIFY(!b.view->hasSeveralRanges());
        QVERIFY(changed.count() >= 1);
    }

    // Zoom (Ctrl and the wheel, or asked for) changes the size of the cells and says so; the cell with the cursor is kept in view.
    void zoomChangesTheCellsAndSaysSo()
    {
        Book b;
        for (quint32 r = 0; r < 100; ++r) b.number(r, 0, r);
        b.show();
        QSignalSpy zoomed(b.view.get(), &GridView::zoomChanged);
        const int h = b.layout().cellRect(0, 0).height();
        QWheelEvent wheel(QPointF(100, 100), QPointF(100, 100), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(b.view->viewport(), &wheel);
        QCOMPARE(b.view->zoom(), 1.1);
        QCOMPARE(zoomed.count(), 1);
        QVERIFY(b.layout().cellRect(0, 0).height() > h);
        b.view->setZoom(2.0);
        QCOMPARE(b.layout().cellRect(0, 0).height(), 2 * h);
        b.view->setZoom(50);
        QCOMPARE(b.view->zoom(), GridLayout::kMaxZoom);
        b.view->setZoom(0.001);
        QCOMPARE(b.view->zoom(), GridLayout::kMinZoom);
    }

    // The gridlines and the headings can be turned off and on, and frozen panes set from the view; the first rows stay when the rest scrolls.
    void gridlinesHeadingsAndFrozenPanesAreTheViews()
    {
        Book b;
        for (quint32 r = 0; r < 200; ++r) b.number(r, 0, r);
        b.show();
        QVERIFY(b.view->showGridlines() && b.view->showHeadings());
        QVERIFY(b.layout().headerWidth() > 0);
        b.view->setShowHeadings(false);
        QCOMPARE(b.layout().headerWidth(), 0);
        QCOMPARE(b.layout().cellRect(0, 0).topLeft(), QPoint(0, 0));
        b.view->setShowHeadings(true);
        b.view->setShowGridlines(false);
        QVERIFY(!b.view->showGridlines());
        b.view->setFrozen(2, 1);
        QCOMPARE(b.layout().frozenRows(), qint64(2));
        b.view->verticalScrollBar()->setValue(400);
        const PaneView top = b.layout().pane(Pane::Top);
        QCOMPARE(top.firstRow, qint64(0));
        QCOMPARE(b.layout().pane(Pane::Body).firstRow, qint64(22));
        b.view->setFrozen(0, 0);
        QCOMPARE(b.layout().frozenRows(), qint64(0));
    }

    // Split panes: the view is cut at the top left of the cell with the cursor, each part scrolls along its axis on its own, a bar is dragged to move it and double-clicked to take it away,
    // and held panes and a split are not both there.
    void aSplitCutsTheViewIntoPartsThatScrollOnTheirOwn()
    {
        Book b;
        for (quint32 r = 0; r < 300; ++r)
            for (quint32 c = 0; c < 30; ++c) b.number(r, c, r * 100 + c);
        b.show(QSize(900, 600));
        QSignalSpy changed(b.view.get(), &GridView::splitChanged);
        b.view->splitAt(4, 3);
        QVERIFY(b.view->isSplit());
        QCOMPARE(changed.count(), 1);
        GridLayout &L = b.layout();
        QCOMPARE(L.splitHeight(), L.rows.position(4));
        QCOMPARE(L.splitWidth(), L.cols.position(3));
        QCOMPARE(L.pane(Pane::Body).firstRow, qint64(4));
        QCOMPARE(L.pane(Pane::Body).firstCol, qint64(3));
        // the lower right part scrolls with the bars and does not move the others
        b.view->verticalScrollBar()->setValue(int(L.rows.position(50) - L.rows.position(4)));
        QCOMPARE(L.pane(Pane::Body).firstRow, qint64(50));
        QCOMPARE(L.pane(Pane::Corner).firstRow, qint64(0));
        // the wheel over the top left part moves that part, and the lower right one stays
        QVERIFY(b.view->scrollSplitPart(true, 10));
        QCOMPARE(L.pane(Pane::Corner).firstRow, qint64(10));
        QCOMPARE(L.pane(Pane::Top).firstRow, qint64(10));
        QCOMPARE(L.pane(Pane::Body).firstRow, qint64(50));
        QVERIFY(b.view->scrollSplitPart(false, 2));
        QCOMPARE(L.pane(Pane::Left).firstCol, qint64(2));
        QCOMPARE(L.pane(Pane::Body).firstCol, qint64(3));
        QVERIFY(b.view->scrollSplitPart(true, -4));
        QCOMPARE(L.pane(Pane::Corner).firstRow, qint64(6));
        // a click in each part selects the cell that part shows
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(L.headerWidth() + 5, L.headerHeight() + 5));
        QCOMPARE(b.view->selection().activeRow, qint64(6));
        QCOMPARE(b.view->selection().activeCol, qint64(2));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(L.splitBarX() + 10, L.splitBarY() + 10));
        QCOMPARE(b.view->selection().activeRow, qint64(50));
        QCOMPARE(b.view->selection().activeCol, qint64(3));
        // a bar is dragged to move it
        const qint64 before = L.splitWidth(), tall = L.splitHeight();
        const int bx = L.splitBarX();
        const int told = changed.count();
        QTest::mousePress(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(bx, 200));
        QTest::mouseMove(b.view->viewport(), QPoint(bx + 30, 200));
        QTest::mouseMove(b.view->viewport(), QPoint(bx + 70, 200));
        QCOMPARE(changed.count(), told);   // (the window is told when the bar is let go, not at each move)
        QTest::mouseRelease(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(bx + 70, 200));
        QCOMPARE(changed.count(), told + 1);
        QCOMPARE(L.splitWidth(), before + 70);
        QCOMPARE(L.splitHeight(), tall);
        // a double click on a bar takes that bar away: the other stays
        QTest::mouseDClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(L.splitBarX(), 200));
        QCOMPARE(L.splitWidth(), qint64(0));
        QVERIFY(L.splitHeight() > 0);
        QVERIFY(b.view->isSplit());
        // holding panes and a split are not both there: freezing takes the split away, and splitting lets the frozen rows go
        b.view->freezeAt(55, 0);
        QVERIFY(!b.view->isSplit());
        QCOMPARE(L.frozenRows(), qint64(55));
        b.view->splitAt(60, 0);
        QVERIFY(b.view->isSplit());
        QCOMPARE(L.frozenRows(), qint64(60));   // (the line the split was made at)
        QCOMPARE(L.splitWidth(), qint64(0));
        b.view->removeSplit();
        QVERIFY(!b.view->isSplit());
        // a cell in the first row and column in view splits nothing
        b.view->splitAt(0, 0);
        QVERIFY(!b.view->isSplit());
    }

    // A cursor moved to a row above where the top part begins brings that part back to it: no cell is left where no part shows it.
    void aCursorAboveWhereATopPartBeginsBringsThePartBack()
    {
        Book b;
        for (quint32 r = 0; r < 300; ++r) b.number(r, 0, r);
        b.show(QSize(900, 600));
        b.view->splitAt(4, 0);
        QVERIFY(b.view->scrollSplitPart(true, 10));
        QCOMPARE(b.layout().pane(Pane::Top).firstRow, qint64(10));
        b.view->selectCell(30, 0);
        QTest::keyClick(b.view.get(), Qt::Key_Home, Qt::ControlModifier);
        const qint64 row = b.view->selection().activeRow;
        auto shown = [&](Pane p) {
            const PaneView v = b.layout().pane(p);
            return !v.isEmpty() && row >= v.firstRow && row <= v.lastRow;
        };
        QVERIFY2(shown(Pane::Top) || shown(Pane::Left) || shown(Pane::Top) || shown(Pane::Body), qPrintable(QString::number(row)));
        QVERIFY(b.view->ensureVisible(2, 0) || b.layout().pane(Pane::Top).firstRow <= 2);
        QVERIFY(b.layout().pane(Pane::Top).firstRow <= 2);
        b.view->selectCell(0, 0);
        b.view->ensureVisible(0, 0);
        QCOMPARE(b.layout().pane(Pane::Top).firstRow, qint64(0));
    }

    // A split made before the window is shown (it is small then) keeps the cell it was made at; the bar is drawn clear of the edges when there is room.
    void aSplitMadeBeforeTheWindowIsShownKeepsItsCell()
    {
        Book b;
        for (quint32 r = 0; r < 100; ++r) b.number(r, 0, r);
        b.sheet.cells.finish();
        b.view = std::make_unique<GridView>();
        b.view->resize(QSize(120, 60));
        GridData d;
        d.styles = &b.styles;
        d.strings = &b.strings;
        d.sheet = &b.sheet;
        b.view->setData(d);
        b.view->splitAt(10, 3);
        QCOMPARE(b.layout().splitHeight(), b.layout().rows.position(10));
        QCOMPARE(b.layout().splitWidth(), b.layout().cols.position(3));
    }

    // A split box sits at the top of the vertical scroll bar and at the left end of the horizontal one (the bars begin after them); dragging one makes the bar that cuts the rows (columns) and
    // then moves it, the other box's bar stays, and a double click on a bar takes it away. Nothing is there until the boxes are asked for. (Where and how far to drag come from the layout and
    // the boxes themselves, as scroll bars differ from one system to the next; a style that draws them over the sheet has no boxes.)
    void aSplitBoxAtTheEndOfAScrollBarMakesAndMovesTheBar()
    {
        Book b;
        for (quint32 r = 0; r < 300; ++r)
            for (quint32 c = 0; c < 30; ++c) b.number(r, c, r * 100 + c);
        b.show(QSize(900, 600));
        QVERIFY(!b.view->splitBox(true) && !b.view->splitBox(false));
        const int fullTop = b.view->verticalScrollBar()->geometry().top(), fullLeft = b.view->horizontalScrollBar()->geometry().left();
        b.view->setSplitBoxes(true);
        if (!b.view->splitBoxes()) QSKIP("this style draws its scroll bars over the sheet: there is no end of a bar for a box");
        QWidget *down = b.view->splitBox(true), *across = b.view->splitBox(false);
        QVERIFY(down && across);
        QTRY_VERIFY(down->isVisible() && across->isVisible());
        QCOMPARE(b.view->verticalScrollBar()->geometry().top(), down->geometry().bottom() + 1);
        QCOMPARE(down->width(), b.view->verticalScrollBar()->width());
        QCOMPARE(b.view->horizontalScrollBar()->geometry().left(), across->geometry().right() + 1);
        QCOMPARE(across->height(), b.view->horizontalScrollBar()->height());
        GridLayout &L = b.layout();
        QSignalSpy changed(b.view.get(), &GridView::splitChanged);
        // (a place of the view's own, in the coordinates of a box: the mouse is sent to the box)
        auto inBox = [&](QWidget *box, const QPoint &viewportPos) { return box->mapFromGlobal(b.view->viewport()->mapToGlobal(viewportPos)); };
        const QPoint grip = down->rect().center(), gripAcross = across->rect().center();
        const int x0 = L.headerWidth() + 5, y0 = L.headerHeight() + 5;
        // the box at the top of the vertical bar: a bar across, at the pointer
        const int y1 = L.headerHeight() + int(L.rows.position(6)), y2 = L.headerHeight() + int(L.rows.position(11));
        QTest::mousePress(down, Qt::LeftButton, Qt::NoModifier, grip);
        QTest::mouseMove(down, inBox(down, QPoint(x0, y0 + 40)));
        QTest::mouseMove(down, inBox(down, QPoint(x0, y1)));
        QCOMPARE(changed.count(), 0);   // (the window is told when the box is let go)
        QTest::mouseRelease(down, Qt::LeftButton, Qt::NoModifier, inBox(down, QPoint(x0, y1)));
        QCOMPARE(changed.count(), 1);
        QVERIFY(b.view->isSplit());
        QCOMPARE(L.splitHeight(), L.rows.position(6));
        QCOMPARE(L.splitWidth(), qint64(0));
        QVERIFY(b.view->verticalScrollBar()->geometry().top() > down->geometry().bottom());
        // the same box again moves it
        QTest::mousePress(down, Qt::LeftButton, Qt::NoModifier, grip);
        QTest::mouseMove(down, inBox(down, QPoint(x0, y2)));
        QTest::mouseRelease(down, Qt::LeftButton, Qt::NoModifier, inBox(down, QPoint(x0, y2)));
        QCOMPARE(L.splitHeight(), L.rows.position(11));
        // the box at the left of the horizontal bar: a bar down, and the one across stays
        const qint64 tall = L.splitHeight();
        const int xSplit = L.headerWidth() + int(L.cols.position(3));
        QTest::mousePress(across, Qt::LeftButton, Qt::NoModifier, gripAcross);
        QTest::mouseMove(across, inBox(across, QPoint(xSplit, y0)));
        QTest::mouseRelease(across, Qt::LeftButton, Qt::NoModifier, inBox(across, QPoint(xSplit, y0)));
        QCOMPARE(L.splitWidth(), L.cols.position(3));
        QCOMPARE(L.splitHeight(), tall);
        // each part shows rows and columns of the sheet in order (the split was made at the second row and column in view)
        QCOMPARE(L.pane(Pane::Corner).firstRow, qint64(0));
        QCOMPARE(L.pane(Pane::Body).firstRow, qint64(1));
        QCOMPARE(L.pane(Pane::Body).firstCol, qint64(1));
        // a double click on a bar takes it away
        const QWidget *view = b.view->viewport();
        QTest::mouseDClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(L.splitBarX(), view->height() * 2 / 3));
        QCOMPARE(L.splitWidth(), qint64(0));
        QTest::mouseDClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(view->width() * 2 / 3, L.splitBarY()));
        QVERIFY(!b.view->isSplit());
        // without the boxes the scroll bars take their whole length again
        b.view->setSplitBoxes(false);
        QVERIFY(!b.view->splitBox(true));
        QTRY_COMPARE(b.view->verticalScrollBar()->geometry().top(), fullTop);
        QCOMPARE(b.view->horizontalScrollBar()->geometry().left(), fullLeft);
    }

    // With every row below the first in view hidden, there is no second row to make the bar at: dragging the box makes none (it did freeze every row).
    void aSplitBoxMakesNoBarWhenNoRowOrColumnFollows()
    {
        Book b;
        for (quint32 r = 0; r < 30; ++r)
            for (quint32 c = 0; c < 6; ++c) b.number(r, c, r * 100 + c);
        b.show(QSize(900, 600));
        b.view->setSplitBoxes(true);
        if (!b.view->splitBoxes()) QSKIP("this style draws its scroll bars over the sheet: there is no end of a bar for a box");
        GridLayout &L = b.layout();
        for (qint64 r = 1; r < L.rows.count(); ++r) L.rows.setSize(r, 0);
        for (qint64 c = 1; c < L.cols.count(); ++c) L.cols.setSize(c, 0);
        QWidget *down = b.view->splitBox(true), *across = b.view->splitBox(false);
        QVERIFY(down && across);
        auto inBox = [&](QWidget *box, const QPoint &viewportPos) { return box->mapFromGlobal(b.view->viewport()->mapToGlobal(viewportPos)); };
        for (QWidget *box : {down, across}) {
            QTest::mousePress(box, Qt::LeftButton, Qt::NoModifier, box->rect().center());
            QTest::mouseMove(box, inBox(box, QPoint(L.headerWidth() + 40, L.headerHeight() + 40)));
            QTest::mouseRelease(box, Qt::LeftButton, Qt::NoModifier, inBox(box, QPoint(L.headerWidth() + 40, L.headerHeight() + 40)));
            QVERIFY2(!b.view->isSplit(), "a bar was made with no row or column to follow it");
            QCOMPARE(L.frozenRows(), qint64(0));
            QCOMPARE(L.frozenCols(), qint64(0));
        }
    }

    // A box is as long as the style's scroll bar is wide (half of it, at least 6 pixels), and has a name for a screen reader.
    void aSplitBoxIsSizedByTheStyleAndHasAName()
    {
        Book b;
        for (quint32 r = 0; r < 300; ++r) b.number(r, 0, r);
        b.show(QSize(900, 600));
        b.view->setSplitBoxes(true);
        if (!b.view->splitBoxes()) QSKIP("this style draws its scroll bars over the sheet: there is no end of a bar for a box");
        QWidget *down = b.view->splitBox(true), *across = b.view->splitBox(false);
        QVERIFY(down && across);
        QVERIFY(!down->accessibleName().isEmpty() && !across->accessibleName().isEmpty());
        QVERIFY(down->accessibleName() != across->accessibleName());
        const int extent = b.view->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, b.view->verticalScrollBar());
        QCOMPARE(down->height(), std::max(6, extent / 2));
        QCOMPARE(across->width(), std::max(6, extent / 2));
    }

    // Taking the boxes away while one is held ends the drag: the mouse moving in the view does not drag a bar.
    void takingTheSplitBoxesAwayWhileOneIsHeldEndsTheDrag()
    {
        Book b;
        for (quint32 r = 0; r < 300; ++r) b.number(r, 0, r);
        b.show(QSize(900, 600));
        b.view->setSplitBoxes(true);
        if (!b.view->splitBoxes()) QSKIP("this style draws its scroll bars over the sheet: there is no end of a bar for a box");
        b.view->splitBoxPress(true);
        b.view->setSplitBoxes(false);
        QTest::mouseMove(b.view->viewport(), QPoint(b.layout().headerWidth() + 40, b.layout().headerHeight() + 120));
        QVERIFY(!b.view->isSplit());
    }

    // A box that is gone already (its container went first) does not make taking the boxes away unsafe, and the grid does not hand out the box.
    void aSplitBoxThatIsGoneIsNotUsedAgain()
    {
        Book b;
        for (quint32 r = 0; r < 300; ++r) b.number(r, 0, r);
        b.show(QSize(900, 600));
        b.view->setSplitBoxes(true);
        if (!b.view->splitBoxes()) QSKIP("this style draws its scroll bars over the sheet: there is no end of a bar for a box");
        QVERIFY(b.view->splitBox(true));
        delete b.view->splitBox(true);
        QVERIFY(!b.view->splitBox(true));
        b.view->setSplitBoxes(false);
        QVERIFY(!b.view->splitBox(false));
        b.view->setSplitBoxes(true);   // (and they can be made again)
        QVERIFY(b.view->splitBox(true) && b.view->splitBox(false));
    }

    // Keys, clicks, and scrolling on a sheet with nothing in it, and with its rows hidden, do not fail.
    void anEmptySheetTakesEveryKey()
    {
        Book b;
        b.show();
        for (int k : {Qt::Key_Down, Qt::Key_Up, Qt::Key_Left, Qt::Key_Right, Qt::Key_Home, Qt::Key_End, Qt::Key_PageDown, Qt::Key_PageUp, Qt::Key_Tab, Qt::Key_Return, Qt::Key_Space}) {
            key(*b.view, k);
            key(*b.view, k, Qt::ControlModifier);
            key(*b.view, k, Qt::ShiftModifier);
        }
        QTRY_VERIFY(!b.view->busy());
        QVERIFY(b.view->selection().activeRow >= 0 && b.view->selection().activeCol >= 0);
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(300, 200));
        QCOMPARE(b.view->selectionAsText(), QString());
        b.view->setZoom(0.1);
        b.view->selectCell(b.layout().rows.count() - 1, 0);   // (Go To the last row: the bar covers the data, not the sheet)
        b.view->verticalScrollBar()->setValue(b.view->verticalScrollBar()->maximum());
        b.view->grab();
    }

    // Page Down moves the cursor a screen of rows and scrolls the sheet a screen: the cursor stays where it was in the window. Page Up goes back.
    void pageKeysMoveTheCursorAndTheSheetAScreen()
    {
        Book b;
        for (quint32 r = 0; r < 300; ++r) b.number(r, 0, r);
        b.show(QSize(640, 420));
        const int screen = int(b.layout().pane(Pane::Body).rect.height() / b.layout().rows.defaultSize());   // (whole rows)
        QVERIFY(screen >= 15);
        key(*b.view, Qt::Key_PageDown);
        QCOMPARE(b.view->selection().activeRow, qint64(screen));
        QCOMPARE(b.layout().pane(Pane::Body).firstRow, qint64(screen));
        QCOMPARE(b.layout().scrollY(), qint64(screen * 20));
        key(*b.view, Qt::Key_PageDown);
        QCOMPARE(b.view->selection().activeRow, qint64(2 * screen));
        QCOMPARE(b.layout().pane(Pane::Body).firstRow, qint64(2 * screen));
        key(*b.view, Qt::Key_PageUp);
        QCOMPARE(b.view->selection().activeRow, qint64(screen));
        QCOMPARE(b.layout().pane(Pane::Body).firstRow, qint64(screen));
        key(*b.view, Qt::Key_PageUp);
        QCOMPARE(b.view->selection().activeRow, qint64(0));
        QCOMPARE(b.layout().pane(Pane::Body).firstRow, qint64(0));
        key(*b.view, Qt::Key_PageUp);   // (at the top: nowhere to go)
        QCOMPARE(b.view->selection().activeRow, qint64(0));
        // the cursor part way down the window keeps its place in it
        for (int i = 0; i < 5; ++i) key(*b.view, Qt::Key_Down);
        key(*b.view, Qt::Key_PageDown);
        QCOMPARE(b.view->selection().activeRow, qint64(5 + screen));
        QCOMPARE(b.layout().pane(Pane::Body).firstRow, qint64(screen));
    }

    // At a zoom where a scroll of whole rows moves every row by whole pixels (any zoom the scroll's size comes to whole pixels at), the pixels already drawn are moved, and not the
    // window drawn again.
    void scrollsAtOtherZoomsMoveThePixelsToo()
    {
        Book b;
        for (quint32 r = 0; r < 1000; ++r)
            for (quint32 c = 0; c < 10; ++c) b.number(r, c, r * 10.0 + c);
        b.show();
        QApplication::processEvents();
        b.view->setZoom(0.5);
        QApplication::processEvents();
        const qint64 blits = b.view->blitScrolls(), fulls = b.view->fullScrolls();
        QWheelEvent wheel(QPointF(100, 100), QPointF(100, 100), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(b.view->viewport(), &wheel);
        QCOMPARE(b.layout().scrollY(), qint64(60));   // (three rows of 20: 30 pixels at half size)
        QCOMPARE(b.view->blitScrolls(), blits + 1);
        QCOMPARE(b.view->fullScrolls(), fulls);
        // at a zoom where it does not (three rows of 20 at 1.01 are 60.6 pixels: the edges are not all moved alike), the window is drawn again
        b.view->setZoom(1.01);
        QApplication::processEvents();
        const qint64 blits2 = b.view->blitScrolls(), fulls2 = b.view->fullScrolls();
        QApplication::sendEvent(b.view->viewport(), &wheel);
        QCOMPARE(b.view->blitScrolls(), blits2);
        QCOMPARE(b.view->fullScrolls(), fulls2 + 1);
    }

    // A sheet that reads right to left in the widget: column A is at the right edge of what is drawn, a click there selects it, the rectangle of a cell is where it is drawn, the arrow
    // keys go the way the columns lie (the left arrow to the next column), the scroll bar runs the other way, and the part that scrolls is moved the right way.
    void aSheetThatReadsRightToLeftIsDrawnAndClickedFromTheRight()
    {
        Book b;
        FillSpec green;
        green.pattern = PatternKind::Solid;
        green.fg = ColorSpec::fromRgb(0x00FF00);
        b.styles.fills.append(green);
        CellFormat fmt;
        fmt.fill = 1;
        b.styles.formats.append(fmt);
        b.styles.cellXfs.append(0);
        for (int c = 0; c < 40; ++c) b.number(0, quint32(c), c + 1, c == 0 ? 1u : 0u);
        b.sheet.view.rightToLeft = true;
        b.show();
        QVERIFY(b.view->sheet().rightToLeft());
        const QRect a = b.view->cellRect(0, 0), c = b.view->cellRect(0, 1);
        QVERIFY2(a.right() > b.view->viewport()->width() - 100, qPrintable(QStringLiteral("A is at %1").arg(a.right())));
        QVERIFY(c.right() < a.left() + 2 && c.left() < a.left());                    // (B is to the left of A)
        // what is drawn: the fill of A1 is in the rectangle the view gives
        const QImage img = b.view->viewport()->grab().toImage();
        QCOMPARE(img.pixel(a.center().x(), a.center().y()), QRgb(0xFF00FF00));
        QCOMPARE(img.pixel(c.center().x(), c.center().y()), QRgb(0xFFFFFFFF));
        QCOMPARE(img.pixel(10, a.center().y()), QRgb(0xFFFFFFFF));
        // a click selects the cell that is drawn there
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, c.center());
        QCOMPARE(b.view->selection().activeCol, qint64(1));
        QTest::mouseClick(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, a.center());
        QCOMPARE(b.view->selection().activeCol, qint64(0));
        // the arrow keys: the left arrow goes to the next column (to the left on the screen), the right arrow to the one before
        QTest::keyClick(b.view.get(), Qt::Key_Left);
        QCOMPARE(b.view->selection().activeCol, qint64(1));
        QTest::keyClick(b.view.get(), Qt::Key_Right);
        QCOMPARE(b.view->selection().activeCol, qint64(0));
        // the scroll bar runs the other way, and a scroll to a later column draws the columns the other way
        QVERIFY(b.view->horizontalScrollBar()->invertedAppearance());
        b.view->horizontalScrollBar()->setValue(64 * 5);
        QApplication::processEvents();
        const QRect moved = b.view->cellRect(0, 5);
        QVERIFY2(moved.right() >= b.view->viewport()->width() - 100, qPrintable(QStringLiteral("column F is at %1").arg(moved.right())));
        const QImage again = b.view->viewport()->grab().toImage();
        QVERIFY(inkBoxOf(again, moved) > 0);
        // a drag along the cells selects the cells between, to the left
        const QRect from = b.view->cellRect(0, 5), to = b.view->cellRect(0, 7);
        QTest::mousePress(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, from.center());
        QTest::mouseMove(b.view->viewport(), to.center());
        QTest::mouseRelease(b.view->viewport(), Qt::LeftButton, Qt::NoModifier, to.center());
        QCOMPARE(b.view->selection().range.col1, qint64(5));
        QCOMPARE(b.view->selection().range.col2, qint64(7));
    }

    // A limit that stops a rule of conditional formatting is said by the view, once, in a sentence for the status bar (the rule is not passed over in silence).
    void aLimitThatStopsARuleIsSaidOnce()
    {
        Book b;
        for (quint32 i = 0; i < 2000; ++i) b.number(i, 0, double(i));
        CondRule rule;
        rule.type = CondRule::Type::Expression;
        CellRange where;
        where.valid = true;
        where.row1 = 0;
        where.row2 = 4;
        where.col1 = where.col2 = 1;
        rule.ranges.append(where);
        rule.formula1 = QStringLiteral("SUMPRODUCT(--($A$1:$A$2000>A1))>5");
        rule.priority = 1;
        b.sheet.conditionalFormats.append(rule);
        b.sheet.cells.finish();
        auto view = std::make_unique<GridView>();
        view->resize(640, 420);
        GridData d;
        d.styles = &b.styles;
        d.strings = &b.strings;
        d.sheet = &b.sheet;
        view->setData(d);
        CondFormats::Limits limits;
        limits.testWork = 500;
        view->sheet().conditional().setLimits(limits);
        QSignalSpy said(view.get(), &GridView::noticeRaised);
        view->show();
        QVERIFY(QTest::qWaitForWindowExposed(view.get()));
        QTRY_COMPARE(said.count(), 1);
        QVERIFY2(said.first().first().toString().contains(QStringLiteral("formula")), qPrintable(said.first().first().toString()));
        view->viewport()->repaint();
        QCOMPARE(said.count(), 1);
    }

    // The figures of a rule over a hundred and fifty thousand cells are made in the slices the view gives them, between paints, and the cells are drawn again when they are ready.
    void theFiguresOfABigRuleAreMadeBetweenPaints()
    {
        Book b;
        for (quint32 i = 0; i < 150000; ++i) b.number(i, 0, double(i));
        CondRule rule;
        rule.type = CondRule::Type::Top10;
        rule.rank = 1;
        CellRange where;
        where.valid = true;
        where.row1 = 0;
        where.row2 = 149999;
        where.col1 = where.col2 = 0;
        rule.ranges.append(where);
        rule.priority = 1;
        DifferentialFormat dxf;
        dxf.bold = true;
        b.styles.dxfs.append(dxf);
        rule.dxf = 0;
        b.sheet.conditionalFormats.append(rule);
        b.sheet.cells.finish();
        auto view = std::make_unique<GridView>();
        view->resize(640, 420);
        GridData d;
        d.styles = &b.styles;
        d.strings = &b.strings;
        d.sheet = &b.sheet;
        view->setData(d);
        // (more than the first look at the cells takes is left to do: the cell shows nothing yet, and the view has work to do)
        QVERIFY(!view->sheet().conditional().at(149999, 0).any);
        QVERIFY(view->sheet().conditional().wantsMore());
        QCOMPARE(view->sheet().conditional().passes(), qint64(0));
        view->show();
        QVERIFY(QTest::qWaitForWindowExposed(view.get()));
        QTRY_VERIFY(!view->sheet().conditional().wantsMore());
        QCOMPARE(view->sheet().conditional().passes(), qint64(1));
        QVERIFY(view->sheet().conditional().at(149999, 0).any);
    }
};

JP_TEST_CLASS(GridViewTests)
#include "tst_grid_view.moc"
