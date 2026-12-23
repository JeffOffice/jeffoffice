// Tests of the hosted grid (libs/shell/sheetedit/sheetpane.h): a widget with no window of any app that shows a live, editable grid for a workbook session. Typing with the real cell editor, the
// formula bar, the name box, Undo and Redo, selection, the fill handle, the sheet tabs, the refusal and calculation sentences a host shows, and how much of a large sheet is painted. Every
// workbook is made here from text; the pane opens it from bytes, in the in-thread mode and with the worker.
#include "sheethelpers.h"
#include "../localepin.h"

#include "app/sheettabs.h"
#include "app/theme.h"
#include "core/fonts.h"
#include "grid/gridview.h"
#include "sheet/cellref.h"
#include "sheet/entry.h"
#include "sheet/sheetreader.h"
#include "sheetedit/sheetpane.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QKeySequence>
#include <QMouseEvent>
#include <QLineEdit>
#include <QSignalSpy>
#include <QVBoxLayout>
#include <QTest>

#include <memory>

using namespace jp;
using jp::crunch::SheetPane;

namespace {

// Ten rows of numbers (A and B), the sum of the two in C for the first five.
QByteArray tenRows()
{
    QString rows;
    for (int r = 1; r <= 10; ++r) {
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><v>%2</v></c>").arg(r).arg(r * 2);
        if (r <= 5) rows += QStringLiteral("<c r=\"C%1\"><f>A%1+B%1</f><v>%2</v></c>").arg(r).arg(r * 3);
        rows += QStringLiteral("</row>");
    }
    return sheettest::buildXlsx({sheettest::worksheet(rows)});
}

QByteArray twoSheets()
{
    return sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")), sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>2</v></c></row>"))});
}

// A sheet of exactly `cells` numbers, in rows of 20.
QByteArray manyCells(int cells)
{
    QString rows;
    for (int i = 0; i < cells; i += 20) {
        rows += QStringLiteral("<row r=\"%1\">").arg(i / 20 + 1);
        for (int c = 0; c < 20 && i + c < cells; ++c) rows += QStringLiteral("<c r=\"%1%2\"><v>%3</v></c>").arg(jp::office::sheet::columnName(quint32(c))).arg(i / 20 + 1).arg(i + c);
        rows += QStringLiteral("</row>");
    }
    return sheettest::buildXlsx({sheettest::worksheet(rows)});
}

// A workbook with 19,999 cells (room for one more) and a table over K1:M3, to type beside.
QByteArray tableAtTheCap()
{
    const QString ns = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    const QString tbl = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"%1\" id=\"1\" name=\"T\" displayName=\"T\" ref=\"K1:M3\" totalsRowShown=\"0\"><autoFilter ref=\"K1:M3\"/>"
                                       "<tableColumns count=\"3\"><tableColumn id=\"1\" name=\"Region\"/><tableColumn id=\"2\" name=\"Q1\"/><tableColumn id=\"3\" name=\"Total\"/></tableColumns><tableStyleInfo name=\"TableStyleMedium2\" showRowStripes=\"1\"/></table>")
                            .arg(ns);
    auto text = [](const char *ref, const char *words) { return QStringLiteral("<c r=\"%1\" t=\"inlineStr\"><is><t>%2</t></is></c>").arg(QLatin1String(ref), QLatin1String(words)); };
    auto number = [](const char *ref, int n) { return QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(QLatin1String(ref)).arg(n); };
    QString rows = QStringLiteral("<row r=\"1\">") + text("K1", "Region") + text("L1", "Q1") + text("M1", "Total") + QStringLiteral("</row>")
                   + QStringLiteral("<row r=\"2\">") + number("K2", 1) + number("L2", 5) + number("M2", 10) + QStringLiteral("</row>")
                   + QStringLiteral("<row r=\"3\">") + number("K3", 2) + number("L3", 6) + number("M3", 11) + QStringLiteral("</row>");
    qint64 have = rows.count(QStringLiteral("<c "));
    for (int r = 10; have < jp::crunch::kInThreadMaxCells - 1; ++r) {
        rows += QStringLiteral("<row r=\"%1\">").arg(r);
        for (int c = 0; c < 20 && have < jp::crunch::kInThreadMaxCells - 1; ++c, ++have) rows += QStringLiteral("<c r=\"%1%2\"><v>1</v></c>").arg(jp::office::sheet::columnName(quint32(c))).arg(r);
        rows += QStringLiteral("</row>");
    }
    return sheettest::withTables(sheettest::buildXlsx({sheettest::worksheet(rows)}), {tbl});
}

QString shownAt(SheetPane &p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    const std::optional<grid::Cell> cell = p.view()->sheet().cellAt(r, c);
    return cell ? p.view()->sheet().textOf(r, c, *cell) : QString();
}

void select(SheetPane &p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    p.view()->selectCell(r, c);
}

// Types as a person does: the first character at the grid (which starts the entry), the rest into the cell's line.
void typeText(SheetPane &p, const QString &text)
{
    QTest::keyClick(p.view(), text.at(0).toLatin1());
    if (text.size() > 1) QTest::keyClicks(p.editor(), text.mid(1));
}

void press(QWidget *w, QKeySequence::StandardKey key)
{
    const QKeyCombination c = QKeySequence(key)[0];
    QTest::keyClick(w, c.key(), c.keyboardModifiers());
}

// Turns the loop until `done`, with a long stop of a minute that only a lost event reaches. (Not counted in turns: on a loaded machine a turn can return at once, and a count runs out before the loader thread has had its slice.)
bool settle(const std::function<bool()> &done)
{
    return QTest::qWaitFor(done, 60000);
}

} // namespace

class SheetPaneTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // A number and a formula typed with real key events: the cell has it, the value shows at once (no turn of the loop), the formula bar shows the formula, and Enter moves down.
    void aNumberAndAFormulaAreTypedInTheCell()
    {
        SheetPane p;
        QString why;
        QVERIFY2(p.openBytes(tenRows(), true, &why), qPrintable(why));
        QVERIFY(p.isOpen());
        p.resize(900, 500);
        p.show();
        select(p, QStringLiteral("E1"));
        typeText(p, QStringLiteral("12"));
        QVERIFY(p.controller()->isEditing());
        QVERIFY(p.editor()->isVisible());
        QCOMPARE(p.formulaBar()->text(), QStringLiteral("12"));
        QCOMPARE(p.nameBox()->text(), QStringLiteral("E1"));   // (the name box keeps the cell being typed in)
        QCOMPARE(shownAt(p, QStringLiteral("E1")), QString());   // (not in the cell until it is finished)
        QTest::keyClick(p.editor(), Qt::Key_Return);
        QVERIFY(!p.controller()->isEditing());
        QCOMPARE(shownAt(p, QStringLiteral("E1")), QStringLiteral("12"));
        QCOMPARE(p.view()->selectionName(), QStringLiteral("E2"));
        select(p, QStringLiteral("E2"));
        typeText(p, QStringLiteral("=E1*A3+B1"));
        QTest::keyClick(p.editor(), Qt::Key_Return);
        QCOMPARE(shownAt(p, QStringLiteral("E2")), QStringLiteral("38"));   // (12 * 3 + 2, with no turn of the event loop between the key and the value)
        select(p, QStringLiteral("E2"));
        QCOMPARE(p.formulaBar()->text(), QStringLiteral("=E1*A3+B1"));
        QCOMPARE(p.nameBox()->text(), QStringLiteral("E2"));
        // a cell the formula reads is changed: the formula's value follows at once
        select(p, QStringLiteral("E1"));
        typeText(p, QStringLiteral("20"));
        QTest::keyClick(p.editor(), Qt::Key_Return);
        QCOMPARE(shownAt(p, QStringLiteral("E2")), QStringLiteral("62"));
    }

    // Typing in the formula bar changes the cell too, and Escape gives an entry up.
    void theFormulaBarEditsTheCell()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        select(p, QStringLiteral("A1"));
        QCOMPARE(p.formulaBar()->text(), QStringLiteral("1"));
        p.formulaBar()->setFocus();
        QTest::keyClick(p.formulaBar(), Qt::Key_End);
        QTest::keyClicks(p.formulaBar(), QStringLiteral("7"));
        QVERIFY(p.controller()->isEditing());
        QCOMPARE(p.formulaBar()->text(), QStringLiteral("17"));
        QTest::keyClick(p.formulaBar(), Qt::Key_Return);
        QVERIFY(!p.controller()->isEditing());
        QCOMPARE(shownAt(p, QStringLiteral("A1")), QStringLiteral("17"));
        QCOMPARE(shownAt(p, QStringLiteral("C1")), QStringLiteral("19"));   // (the formula that reads it)
        select(p, QStringLiteral("A2"));
        typeText(p, QStringLiteral("99"));
        QTest::keyClick(p.editor(), Qt::Key_Escape);
        QVERIFY(!p.controller()->isEditing());
        QCOMPARE(shownAt(p, QStringLiteral("A2")), QStringLiteral("2"));
        QCOMPARE(p.formulaBar()->text(), QStringLiteral("2"));
    }

    // Undo and Redo by the keys the system names; the cell they change is selected and shows its value at once.
    void undoAndRedoKeysWork()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        select(p, QStringLiteral("A1"));
        typeText(p, QStringLiteral("50"));
        QTest::keyClick(p.editor(), Qt::Key_Return);
        QCOMPARE(shownAt(p, QStringLiteral("C1")), QStringLiteral("52"));
        select(p, QStringLiteral("D4"));
        press(p.view(), QKeySequence::Undo);
        QCOMPARE(shownAt(p, QStringLiteral("A1")), QStringLiteral("1"));
        QCOMPARE(shownAt(p, QStringLiteral("C1")), QStringLiteral("3"));
        QCOMPARE(p.view()->selectionName(), QStringLiteral("A1"));
        press(p.view(), QKeySequence::Redo);
        QCOMPARE(shownAt(p, QStringLiteral("A1")), QStringLiteral("50"));
        QCOMPARE(shownAt(p, QStringLiteral("C1")), QStringLiteral("52"));
        QCOMPARE(p.session()->undoStack()->count(), 1);
    }

    // Selection by the keys and the mouse, and the name box jumps to an address, a range, and a sheet's other cell.
    void selectionAndTheNameBox()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        select(p, QStringLiteral("B2"));
        QTest::keyClick(p.view(), Qt::Key_Down);
        QTest::keyClick(p.view(), Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(p.view()->rangeName(), QStringLiteral("B3:C3"));
        QCOMPARE(p.nameBox()->text(), p.view()->selectionName());
        // a real click on a cell
        const QPoint at = p.view()->cellRect(5, 0).center();
        QTest::mouseClick(p.view()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        QCOMPARE(p.view()->selectionName(), QStringLiteral("A6"));
        QCOMPARE(p.formulaBar()->text(), QStringLiteral("6"));
        // the name box
        p.nameBox()->setFocus();
        p.nameBox()->setText(QStringLiteral("C4"));
        QTest::keyClick(p.nameBox(), Qt::Key_Return);
        QCOMPARE(p.view()->selectionName(), QStringLiteral("C4"));
        QCOMPARE(p.formulaBar()->text(), QStringLiteral("=A4+B4"));
        p.nameBox()->setText(QStringLiteral("A2:B3"));
        QTest::keyClick(p.nameBox(), Qt::Key_Return);
        QCOMPARE(p.view()->rangeName(), QStringLiteral("A2:B3"));
        // whole rows and columns are scrolled to
        p.nameBox()->setText(QStringLiteral("900:910"));
        QTest::keyClick(p.nameBox(), Qt::Key_Return);
        QCOMPARE(p.view()->rangeName(), QStringLiteral("900:910"));
        QVERIFY(!p.view()->cellRect(899, 0).isEmpty());
        p.nameBox()->setText(QStringLiteral("CA:CC"));
        QTest::keyClick(p.nameBox(), Qt::Key_Return);
        QVERIFY(!p.view()->cellRect(899, 78).isEmpty());
        p.nameBox()->setText(QStringLiteral("A2:B3"));
        QTest::keyClick(p.nameBox(), Qt::Key_Return);
        // a name that stands for nothing is refused, in words, through the signal
        QSignalSpy refused(&p, &SheetPane::notice);
        p.nameBox()->setText(QStringLiteral("not a place"));
        QTest::keyClick(p.nameBox(), Qt::Key_Return);
        QCOMPARE(refused.count(), 1);
        QVERIFY(!refused.first().at(1).toString().isEmpty());
        QCOMPARE(p.view()->rangeName(), QStringLiteral("A2:B3"));
    }

    // A real press, move, and release on the fill handle fills the series, as one step that Undo takes back.
    void theFillHandleFillsASeries()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        p.view()->selectRange(0, 0, 1, 0);   // A1:A2
        const QRect handle = p.view()->fillHandleRect();
        QVERIFY(!handle.isEmpty());
        QSignalSpy requested(p.view(), &grid::GridView::fillRequested);
        QTest::mousePress(p.view()->viewport(), Qt::LeftButton, Qt::NoModifier, handle.center());
        const QPoint to = p.view()->cellRect(11, 0).center();   // (A12: past the numbers that are there, in column A)
        QMouseEvent move(QEvent::MouseMove, QPointF(to), QPointF(p.view()->viewport()->mapToGlobal(to)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(p.view()->viewport(), &move);
        QTest::mouseRelease(p.view()->viewport(), Qt::LeftButton, Qt::NoModifier, to);
        QCOMPARE(requested.count(), 1);
        QCOMPARE(shownAt(p, QStringLiteral("A11")), QStringLiteral("11"));
        QCOMPARE(shownAt(p, QStringLiteral("A12")), QStringLiteral("12"));
        QCOMPARE(p.view()->rangeName(), QStringLiteral("A1:A12"));
        QCOMPARE(p.session()->undoStack()->count(), 1);
        press(p.view(), QKeySequence::Undo);
        QCOMPARE(shownAt(p, QStringLiteral("A12")), QString());
    }

    // The tabs are not shown for one sheet, and are for two; a click on the second tab shows its cells.
    void tabsAreShownForTwoSheets()
    {
        SheetPane one;
        QVERIFY(one.openBytes(tenRows(), true));
        one.resize(900, 500);
        one.show();
        QVERIFY(!one.tabsShown());
        QCOMPARE(one.tabs()->count(), 1);
        SheetPane two;
        QVERIFY(two.openBytes(twoSheets(), true));
        two.resize(900, 500);
        two.show();
        QVERIFY(two.tabsShown());
        QCOMPARE(two.tabs()->count(), 2);
        QCOMPARE(shownAt(two, QStringLiteral("A1")), QStringLiteral("1"));
        const QPoint at = two.tabs()->tabRect(1).center();
        QTest::mouseClick(two.tabs(), Qt::LeftButton, Qt::NoModifier, at);
        QCOMPARE(shownAt(two, QStringLiteral("A1")), QStringLiteral("2"));
        QCOMPARE(two.controller()->sheet(), 1);
    }

    // An edit past what a page may hold is refused in words through the signal, and changes nothing.
    void anEditPastTheCellCapIsRefused()
    {
        SheetPane p;
        QString why;
        QVERIFY2(p.openBytes(manyCells(int(jp::crunch::kInThreadMaxCells)), true, &why), qPrintable(why));
        p.resize(900, 500);
        p.show();
        QSignalSpy refused(&p, &SheetPane::notice);
        const int steps = p.session()->undoStack()->count();
        select(p, QStringLiteral("Z1"));
        typeText(p, QStringLiteral("5"));
        QTest::keyClick(p.editor(), Qt::Key_Return);
        QVERIFY(refused.count() >= 1);
        QVERIFY(!refused.last().at(1).toString().isEmpty());
        QCOMPARE(shownAt(p, QStringLiteral("Z1")), QString());
        QCOMPARE(p.session()->undoStack()->count(), steps);
        QVERIFY(p.controller()->isEditing());   // (the entry stays as it was typed)
        QTest::keyClick(p.editor(), Qt::Key_Escape);
        QVERIFY(!p.controller()->isEditing());
    }

    // An entry that is made but could not grow its table (the table's new cell would pass the cap) is told once: the cell keeps what was typed, the table keeps its range.
    // fails when off: yes (the controller's refused signal after a made entry removed: no sentence)
    void anEntryBesideATableAtTheCapTellsThatTheTableDidNotGrow()
    {
        SheetPane p;
        QString why;
        QVERIFY2(p.openBytes(tableAtTheCap(), true, &why), qPrintable(why));
        p.resize(900, 500);
        p.show();
        QSignalSpy refused(p.controller(), &jp::crunch::SheetController::refused);
        const int steps = p.session()->undoStack()->count();
        const quint32 tableEnd = p.session()->workbook()->tables()[0].col2;
        select(p, QStringLiteral("N2"));
        typeText(p, QStringLiteral("7"));
        QTest::keyClick(p.editor(), Qt::Key_Return);
        QVERIFY(!p.controller()->isEditing());
        QCOMPARE(shownAt(p, QStringLiteral("N2")), QStringLiteral("7"));
        QCOMPARE(p.session()->undoStack()->count(), steps + 1);
        QCOMPARE(p.session()->workbook()->tables()[0].col2, tableEnd);
        QCOMPARE(refused.count(), 1);
        QVERIFY(refused.last().at(1).toString().contains(QLocale().toString(jp::crunch::kInThreadMaxCells)));
    }

    // The sheet is painted only where it is shown: a sheet of 20,000 cells makes the texts of the cells in view, not of all, at a page's size and at a very small one.
    void onlyTheCellsInViewArePainted()
    {
        for (const QSize size : {QSize(700, 400), QSize(320, 200)}) {
            SheetPane p;
            QVERIFY(p.openBytes(manyCells(int(jp::crunch::kInThreadMaxCells)), true));
            p.resize(size);
            p.show();
            QVERIFY(QTest::qWaitForWindowExposed(&p));
            QImage image(p.size(), QImage::Format_ARGB32);
            p.render(&image);
            const qint64 made = p.view()->sheet().textsMade();
            QVERIFY(made > 0);
            const QRect vp = p.view()->viewport()->rect();
            const qint64 visible = (vp.height() / 10 + 2) * (vp.width() / 20 + 2);   // (a cell is at least ten by twenty pixels: a bound on what can be in view)
            QVERIFY2(made <= visible, qPrintable(QStringLiteral("%1 texts made, at most %2 cells in view, at %3 by %4").arg(made).arg(visible).arg(size.width()).arg(size.height())));
            QVERIFY(made < jp::crunch::kInThreadMaxCells / 10);
        }
    }

    // The worker's way: the pane opens, the formulas are worked out as the loop turns, and an edit shows its result when the batch comes.
    void theWorkerWayShowsValuesWhenTheyCome()
    {
        SheetPane p;
        QSignalSpy opened(&p, &SheetPane::opened);
        QVERIFY(p.openBytes(tenRows(), false));
        QVERIFY(settle([&] { return p.isOpen(); }));
        QCOMPARE(opened.count(), 1);
        QVERIFY(opened.first().at(0).toBool());
        p.resize(900, 500);
        p.show();
        QVERIFY(settle([&] { return p.loader()->result()->calcIdle.load(); }));
        select(p, QStringLiteral("A1"));
        typeText(p, QStringLiteral("40"));
        QTest::keyClick(p.editor(), Qt::Key_Return);
        QCOMPARE(shownAt(p, QStringLiteral("A1")), QStringLiteral("40"));
        QVERIFY(settle([&] { return shownAt(p, QStringLiteral("C1")) == QStringLiteral("42"); }));
    }

    // A real press, move, and release over the cells selects the block, and the name box shows where the selection is.
    void aDragSelectsABlockAndTheNameBoxFollows()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        QWidget *vp = p.view()->viewport();
        const QPoint from = p.view()->cellRect(1, 0).center(), to = p.view()->cellRect(3, 1).center();   // (A2, then B4)
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        for (int step = 1; step <= 4; ++step) {
            const QPoint at = from + (to - from) * step / 4;
            QMouseEvent move(QEvent::MouseMove, QPointF(at), QPointF(vp->mapToGlobal(at)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(vp, &move);
        }
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, to);
        QCOMPARE(p.view()->rangeName(), QStringLiteral("A2:B4"));
        QCOMPARE(p.nameBox()->text(), p.view()->selectionName());
        QVERIFY(!p.nameBox()->text().isEmpty());
        QCOMPARE(p.nameBox()->text(), QStringLiteral("A2"));
    }

    // The name box shows the selection even when it is the part that has the keyboard (nothing was typed in it).
    void theNameBoxFollowsTheSelectionWhenItHasTheFocus()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        QVERIFY(QTest::qWaitForWindowExposed(&p));
        p.activateWindow();
        p.nameBox()->setFocus();
        QTRY_VERIFY(p.nameBox()->hasFocus());
        select(p, QStringLiteral("B2"));
        QCOMPARE(p.nameBox()->text(), QStringLiteral("B2"));
        select(p, QStringLiteral("C4"));
        QCOMPARE(p.nameBox()->text(), QStringLiteral("C4"));
        // (text typed in it is kept until it is sent)
        QTest::keyClicks(p.nameBox(), QStringLiteral("X"));
        select(p, QStringLiteral("A1"));
        QVERIFY(p.nameBox()->text().endsWith(QLatin1Char('X')));
    }

    // Opening a workbook leaves the keyboard where the host put it, unless the host asks the pane to take it.
    void openingLeavesTheFocusWhereTheHostPutIt()
    {
        for (const bool takes : {false, true}) {
            QWidget host;
            auto *layout = new QVBoxLayout(&host);
            auto *mine = new QLineEdit(&host);
            auto *p = new SheetPane(&host);
            layout->addWidget(mine);
            layout->addWidget(p, 1);
            QVERIFY(!p->takesFocusOnOpen());
            p->setTakesFocusOnOpen(takes);
            host.resize(900, 500);
            host.show();
            QVERIFY(QTest::qWaitForWindowExposed(&host));
            host.activateWindow();
            mine->setFocus();
            QTRY_VERIFY(mine->hasFocus());
            QVERIFY(p->openBytes(tenRows(), true));
            if (takes) QTRY_VERIFY(p->view()->hasFocus());
            else QVERIFY(mine->hasFocus());
            select(*p, QStringLiteral("B2"));
            QCOMPARE(p->nameBox()->text(), QStringLiteral("B2"));
            QCOMPARE(takes ? p->view()->hasFocus() : mine->hasFocus(), true);
        }
    }

    // A pane for a session the host made: the host owns the loader and the values, the pane shows the session, takes the typing, and puts in the batches the worker sends.
    void aPaneForAHostsOwnSessionWorks()
    {
        jp::crunch::WorkbookLoader loader;
        jp::grid::ValueStore values;
        std::unique_ptr<jp::crunch::EditSession> session;
        loader.setManualAllowed(false);
        {
            SheetPane p(&loader, &values);
            QVERIFY(!p.openBytes(tenRows(), true));   // (a pane that does not own its loader does not open bytes itself)
            bool finished = false;
            QObject::connect(&loader, &jp::crunch::WorkbookLoader::finished, &p, [&](bool good, const QString &) {
                finished = good;
                if (good) session = std::make_unique<jp::crunch::EditSession>(&loader, loader.result(), &values, nullptr);
                if (good) p.setSession(session.get());
            }, Qt::SingleShotConnection);
            QString why;
            QVERIFY2(loader.startBytes(tenRows(), &why), qPrintable(why));
            QVERIFY(settle([&] { return finished && p.isOpen(); }));
            QVERIFY(p.loader() == &loader && p.values() == &values);
            p.resize(900, 500);
            p.show();
            QVERIFY(settle([&] { return loader.result()->calcIdle.load(); }));
            QVERIFY(settle([&] { return shownAt(p, QStringLiteral("C1")) == QStringLiteral("3"); }));
            select(p, QStringLiteral("A1"));
            typeText(p, QStringLiteral("40"));
            QTest::keyClick(p.editor(), Qt::Key_Return);
            QCOMPARE(shownAt(p, QStringLiteral("A1")), QStringLiteral("40"));
            QCOMPARE(p.session()->undoStack()->count(), 1);
            QVERIFY(settle([&] { return shownAt(p, QStringLiteral("C1")) == QStringLiteral("42"); }));   // (the batch of the edit was put in by the pane)
            select(p, QStringLiteral("A1"));
            press(p.view(), QKeySequence::Undo);
            QCOMPARE(shownAt(p, QStringLiteral("A1")), QStringLiteral("1"));
        }
        loader.cancelAndWait();
        session.reset();
    }

    // The width a column has in the sheet is the width the pane draws: one set in the file before it opens, and one changed while it is open (the grid showed the old one until now).
    void theGridDrawsTheWidthsOfTheSheet()
    {
        SheetPane p;
        const QString head = QStringLiteral("<cols><col min=\"1\" max=\"1\" width=\"25\" customWidth=\"1\"/></cols>");
        QString why;
        QVERIFY2(p.openBytes(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"), QString(), head)}), true, &why), qPrintable(why));
        p.resize(900, 500);
        p.show();
        auto sheetSays = [&](quint32 col) {
            const auto made = grid::GridSheet::makeGeometry(p.session()->calculation()->sheet(0), p.loader()->result()->book->styles());
            return made->layout.cols.size(col);
        };
        auto drawn = [&](qint64 col) { return p.view()->sheet().columnWidth(col); };
        QVERIFY(sheetSays(0) > sheetSays(1) * 2);   // (the file's 25 characters against the usual 8.43)
        QCOMPARE(drawn(0), sheetSays(0));
        QCOMPARE(drawn(1), sheetSays(1));
        const double usual = drawn(1);
        crunch::EditSession::SizeChange change;
        change.setSize = true;
        change.size = 40;
        QVERIFY(p.session()->resizeColumns(0, 1, 1, change, QString()).ok);
        QVERIFY(sheetSays(1) > usual * 4);
        QCOMPARE(drawn(1), sheetSays(1));
        QCOMPARE(p.view()->cellRect(0, 1).width(), int(std::lround(drawn(1) * p.view()->zoom())));
        QCOMPARE(drawn(0), sheetSays(0));
        p.session()->undoStack()->undo();   // (an undo draws the old width again)
        QCOMPARE(drawn(1), usual);
    }

    // A fill that is too large, asked for through the fill handle's path, is refused in words, once, and no step is made.
    void aFillThatIsTooLargeIsRefused()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        QSignalSpy refused(&p, &SheetPane::notice);
        const int steps = p.session()->undoStack()->count();
        const grid::GridRange source{0, 0, 1, 0};   // A1:A2
        const grid::GridRange extent{0, 0, 2000000, 0};   // down two million rows
        p.controller()->fillDragged(source, extent, false);
        QCOMPARE(refused.count(), 1);
        QVERIFY(!refused.first().at(1).toString().isEmpty());
        QCOMPARE(p.session()->undoStack()->count(), steps);
        QCOMPARE(shownAt(p, QStringLiteral("A11")), QString());
    }

    // A paste of megabytes into the cell's line or the formula bar is cut to what a cell holds, so a page is not made to wait.
    void aHugePasteIsCutToWhatACellHolds()
    {
        SheetPane p;
        QVERIFY(p.openBytes(tenRows(), true));
        p.resize(900, 500);
        p.show();
        select(p, QStringLiteral("E1"));
        typeText(p, QStringLiteral("1"));
        QVERIFY(p.controller()->isEditing());
        p.editor()->insert(QString(5000000, QLatin1Char('y')));
        QCOMPARE(p.editor()->text().size(), jp::office::sheet::kMaxCellChars);
        QTest::keyClick(p.editor(), Qt::Key_Escape);
        p.formulaBar()->clear();
        p.formulaBar()->insert(QString(5000000, QLatin1Char('y')));
        QCOMPARE(p.formulaBar()->text().size(), jp::office::sheet::kMaxCellChars);
    }

    // Delete on a selection of every cell of a 20,000-cell sheet clears them in one step that Undo takes back; Copy and Paste keys are not wired in the pane (the host owns the clipboard).
    void deleteClearsInOneStepAndCopyAndPasteDoNothing()
    {
        SheetPane p;
        QVERIFY(p.openBytes(manyCells(int(jp::crunch::kInThreadMaxCells)), true));
        p.resize(900, 500);
        p.show();
        select(p, QStringLiteral("A1"));
        press(p.view(), QKeySequence::Copy);
        select(p, QStringLiteral("Z1"));
        press(p.view(), QKeySequence::Paste);
        QCOMPARE(shownAt(p, QStringLiteral("Z1")), QString());
        QCOMPARE(p.session()->undoStack()->count(), 0);
        press(p.view(), QKeySequence::SelectAll);
        QTest::keyClick(p.view(), Qt::Key_Delete);
        QCOMPARE(p.session()->undoStack()->count(), 1);
        QCOMPARE(shownAt(p, QStringLiteral("A1")), QString());
        QCOMPARE(shownAt(p, QStringLiteral("T1000")), QString());
        press(p.view(), QKeySequence::Undo);
        QCOMPARE(shownAt(p, QStringLiteral("A1")), QStringLiteral("0"));
        QCOMPARE(shownAt(p, QStringLiteral("T1000")), QStringLiteral("19999"));
    }


    // Pictures of the pane, light and dark, when a folder for them is given.
    void picturesOfThePane()
    {
        const QString dir = qEnvironmentVariable("SHEETPANE_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("no folder for the pictures (SHEETPANE_SHOT_DIR)");
        QDir().mkpath(dir);
        for (const int theme : {1, 2}) {
            jp::applyUiTheme(theme);
            for (const QSize size : {QSize(640, 360), QSize(320, 200)}) {
                SheetPane p;
                QVERIFY(p.openBytes(twoSheets(), true));
                p.resize(size);
                p.show();
                QVERIFY(QTest::qWaitForWindowExposed(&p));
                const QString stem = QStringLiteral("%1/pane-%2-%3x%4").arg(dir, theme == 1 ? QStringLiteral("light") : QStringLiteral("dark")).arg(size.width()).arg(size.height());
                select(p, QStringLiteral("B2"));
                typeText(p, QStringLiteral("=A1+5"));
                QVERIFY(p.grab().save(stem + QStringLiteral("-typing.png")));
                QTest::keyClick(p.editor(), Qt::Key_Return);
                select(p, QStringLiteral("B2"));
                QVERIFY(p.grab().save(stem + QStringLiteral("-done.png")));
            }
        }
        jp::applyUiTheme(0);
    }
};

JP_TEST_CLASS(SheetPaneTests)
#include "tst_sheet_pane.moc"
