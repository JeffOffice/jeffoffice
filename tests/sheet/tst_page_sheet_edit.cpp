// Tests of PageSheetEdit (libs/shell/app/pagesheetedit.h): the grid shown over the frame of a worksheet object on a page, in any app. A bare widget stands for the page view's viewport. Every workbook
// is made here from text. What the apps do with the result (one undo step, saving, refusals of their own) is tested in each app's own object tests.
#include "sheethelpers.h"
#include "../localepin.h"

#include "app/pagesheetedit.h"
#include "app/sheettabs.h"
#include "core/fonts.h"
#include "grid/gridview.h"
#include "ole/embedobj.h"
#include "sheet/cellref.h"
#include "sheetedit/sheetpane.h"

#include <QApplication>
#include <QKeySequence>
#include <QLineEdit>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>

using namespace jp;
using jp::crunch::SheetPane;

namespace {

QByteArray smallBook()
{
    QString rows;
    for (int r = 1; r <= 6; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%1</v></c><c r=\"B%1\"><v>%2</v></c></row>").arg(r).arg(r * 2);
    return sheettest::buildXlsx({sheettest::worksheet(rows)});
}

QByteArray twoSheetBook()
{
    return sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")), sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>2</v></c></row>"))});
}

// A sheet of `cells` numbers, in rows of 20.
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

// The size of the frame the objects here have: 3 by 2 inches.
constexpr qint64 kW = 3 * 914400, kH = 2 * 914400;

// What the page view's viewport is: a window the visit is shown in.
struct Host {
    QWidget w;
    QWidget *other = nullptr;   // a part of the window that is not the visit (a stand-in for the page)
    Host()
    {
        w.resize(900, 700);
        other = new QWidget(&w);
        other->setFocusPolicy(Qt::StrongFocus);
        other->setGeometry(0, 0, 50, 50);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
    }
};

void select(SheetPane *p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    p->view()->selectCell(r, c);
}

void typeText(SheetPane *p, const QString &text)
{
    QTest::keyClick(p->view(), text.at(0).toLatin1());
    if (text.size() > 1) QTest::keyClicks(p->editor(), text.mid(1));
    QTest::keyClick(p->editor(), Qt::Key_Return);
}

QString shownAt(SheetPane &p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    const std::optional<grid::Cell> cell = p.view()->sheet().cellAt(r, c);
    return cell ? p.view()->sheet().textOf(r, c, *cell) : QString();
}

PageSheetEdit::Frame frameAt(const QRect &r, double zoom = 1) { return {r, zoom}; }

// The result of the visit's end, read from the signal.
PageSheetEdit::Result resultOf(QSignalSpy &spy) { return spy.at(0).at(0).value<PageSheetEdit::Result>(); }

} // namespace

Q_DECLARE_METATYPE(jp::PageSheetEdit::Result)

class PageSheetEditTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        jp::initCore();
        qRegisterMetaType<PageSheetEdit::Result>();
    }

    // The grid's cell area is the frame's rectangle, at 100% and at another zoom; the name box and formula bar sit just above it and the cells have no headings and no scroll bars.
    void theGridIsExactlyTheFrame()
    {
        Host h;
        PageSheetEdit e;
        QString why;
        const QRect frame(100, 150, 300, 200);
        QVERIFY2(e.begin(&h.w, smallBook(), kW, kH, frameAt(frame), &why), qPrintable(why));
        QCOMPARE(e.gridRect(), frame);
        QCOMPARE(e.barRect().left(), frame.left());
        QCOMPARE(e.barRect().bottom() + 1, frame.top());
        QVERIFY(!e.pane()->view()->showHeadings());
        QVERIFY(e.pane()->view()->verticalScrollBar()->isHidden() || e.pane()->view()->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff);
        const double zoomAt100 = e.pane()->view()->zoom();
        const QRect bigger(60, 120, 450, 300);
        e.setFrame(frameAt(bigger, 1.5));
        QCOMPARE(e.gridRect(), bigger);
        QCOMPARE(e.barRect().bottom() + 1, bigger.top());
        QCOMPARE(e.pane()->view()->zoom(), zoomAt100 * 1.5);
        e.end();
    }

    // A frame at the top of the view has no room for the bar above it: the bar is under it, and never off the window.
    void theBarGoesBelowWhenThereIsNoRoomAbove()
    {
        Host h;
        PageSheetEdit e;
        const QRect frame(100, 0, 300, 200);
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(frame)));
        QCOMPARE(e.gridRect(), frame);
        QCOMPARE(e.barRect().top(), frame.bottom() + 1);
        QVERIFY(h.w.rect().contains(e.barRect()));
        // (and when the frame fills the view there is no room anywhere: the bar covers the top rows of the cells, inside the window)
        e.setFrame(frameAt(QRect(0, 0, 900, 700)));
        QCOMPARE(e.gridRect(), QRect(0, 0, 900, 700));
        QVERIFY(h.w.rect().contains(e.barRect()));
        e.end();
    }

    // Tabs show under the frame for a workbook of several sheets.
    void theTabsAreUnderTheFrame()
    {
        Host h;
        PageSheetEdit e;
        const QRect frame(100, 150, 300, 200);
        QVERIFY(e.begin(&h.w, twoSheetBook(), kW, kH, frameAt(frame)));
        QCOMPARE(e.gridRect(), frame);
        QVERIFY(!e.tabsRect().isEmpty());
        QCOMPARE(e.tabsRect().top(), frame.bottom() + 1);
        e.end();
    }

    // A value and a formula are typed; Esc ends the visit keeping them: the bytes hold them and the picture is made. The grid's own Undo stays inside the visit.
    void escKeepsWhatWasDone()
    {
        Host h;
        PageSheetEdit e;
        QSignalSpy done(&e, &PageSheetEdit::finished);
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        QVERIFY(!e.changed());
        select(e.pane(), QStringLiteral("D1"));
        typeText(e.pane(), QStringLiteral("40"));
        select(e.pane(), QStringLiteral("D2"));
        typeText(e.pane(), QStringLiteral("=D1+A3"));
        QCOMPARE(shownAt(*e.pane(), QStringLiteral("D2")), QStringLiteral("43"));
        QVERIFY(e.changed());
        QVERIFY(QTest::qWaitFor([&] { return QApplication::focusWidget() && e.owns(QApplication::focusWidget()); }));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QCOMPARE(done.count(), 1);
        QVERIFY(!e.isOpen());
        const PageSheetEdit::Result r = resultOf(done);
        QVERIFY2(r.changed, qPrintable(r.why));
        QVERIFY(QImage::fromData(r.png, "PNG").width() > 0);
        // (the bytes are the workbook with the new cells)
        SheetPane again;
        QString why;
        QVERIFY2(again.openBytes(r.bytes, true, &why), qPrintable(why));
        QCOMPARE(shownAt(again, QStringLiteral("D1")), QStringLiteral("40"));
        QCOMPARE(shownAt(again, QStringLiteral("D2")), QStringLiteral("43"));
        QVERIFY(r.png != QByteArray());
    }

    // Esc in a cell being typed gives the entry up and leaves the visit open; the next Esc ends it.
    void escInAnEntryOnlyGivesTheEntryUp()
    {
        Host h;
        PageSheetEdit e;
        QSignalSpy done(&e, &PageSheetEdit::finished);
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        select(e.pane(), QStringLiteral("D1"));
        QTest::keyClick(e.pane()->view(), '7');
        QVERIFY(e.pane()->controller()->isEditing());
        QTest::keyClick(e.pane()->editor(), Qt::Key_Escape);
        QVERIFY(!e.pane()->controller()->isEditing());
        QCOMPARE(done.count(), 0);
        QVERIFY(e.isOpen());
        QTest::keyClick(e.pane()->view(), Qt::Key_Escape);
        QCOMPARE(done.count(), 1);
        QVERIFY(!resultOf(done).changed);
    }

    // A visit in which nothing was done, or what was done was undone, gives no result: the page makes no step.
    void nothingDoneGivesNothing()
    {
        Host h;
        PageSheetEdit e;
        QSignalSpy done(&e, &PageSheetEdit::finished);
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        e.end();
        QCOMPARE(done.count(), 1);
        QVERIFY(!resultOf(done).changed);
        QVERIFY(resultOf(done).bytes.isEmpty());
        // typed, then undone with the keys of the platform, inside the visit
        PageSheetEdit f;
        QSignalSpy again(&f, &PageSheetEdit::finished);
        QVERIFY(f.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        select(f.pane(), QStringLiteral("D1"));
        typeText(f.pane(), QStringLiteral("5"));
        QVERIFY(f.changed());
        const QKeyCombination undo = QKeySequence(QKeySequence::Undo)[0];
        QTest::keyClick(f.pane()->view(), undo.key(), undo.keyboardModifiers());
        QVERIFY(!f.changed());
        QCOMPARE(shownAt(*f.pane(), QStringLiteral("D1")), QString());
        f.end();
        QVERIFY(!resultOf(again).changed);
    }

    // A click on another part of the window ends the visit, keeping the changes; so does the keyboard going to another part.
    void aClickOutsideAndFocusLossEndTheVisit()
    {
        Host h;
        {
            PageSheetEdit e;
            QSignalSpy done(&e, &PageSheetEdit::finished);
            QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
            select(e.pane(), QStringLiteral("D1"));
            typeText(e.pane(), QStringLiteral("9"));
            QTest::mouseClick(h.other, Qt::LeftButton, Qt::NoModifier, QPoint(10, 10));
            QCOMPARE(done.count(), 1);
            QVERIFY(resultOf(done).changed);
            QCOMPARE(QGuiApplication::mouseButtons(), Qt::NoButton);
        }
        {
            PageSheetEdit e;
            QSignalSpy done(&e, &PageSheetEdit::finished);
            QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
            select(e.pane(), QStringLiteral("D1"));
            typeText(e.pane(), QStringLiteral("9"));
            h.other->setFocus(Qt::TabFocusReason);
            QTRY_COMPARE(done.count(), 1);
            QVERIFY(resultOf(done).changed);
        }
        {
            // (a click inside the grid does not end it)
            PageSheetEdit e;
            QSignalSpy done(&e, &PageSheetEdit::finished);
            QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
            QTest::mouseClick(e.pane()->view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(20, 20));
            QCOMPARE(done.count(), 0);
            QVERIFY(e.isOpen());
            e.end();
        }
    }

    // A workbook over the in-thread limits is refused, in words, and nothing is shown; so is a second visit while one is open.
    void aWorkbookOverTheLimitsIsRefused()
    {
        Host h;
        PageSheetEdit e;
        QString why;
        QVERIFY(!e.begin(&h.w, manyCells(30000), kW, kH, frameAt(QRect(100, 150, 300, 200)), &why));
        QVERIFY(!why.isEmpty());
        QVERIFY(!e.isOpen());
        QVERIFY(e.gridRect().isEmpty());
        QVERIFY(!e.begin(&h.w, QByteArray("not a workbook"), kW, kH, frameAt(QRect(100, 150, 300, 200)), &why));
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        why.clear();
        QVERIFY(!e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200)), &why));
        QVERIFY(!why.isEmpty());
        QVERIFY(e.isOpen());
        e.end();
    }

    // The safety switches are on: no link is followed and no fetching function is taken when typed.
    void theSafetySwitchesAreOn()
    {
        Host h;
        PageSheetEdit e;
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        QVERIFY(e.pane()->session()->neverFollowLinks());
        QVERIFY(e.pane()->session()->noFetchFunctions());
        select(e.pane(), QStringLiteral("D1"));
        typeText(e.pane(), QStringLiteral("=WEBSERVICE(\"x\")"));
        QVERIFY(!e.changed());
        e.end();
    }

    // The frame follows the page: the host says where it is now; a frame out of sight ends the visit.
    void theFrameFollowsAScrollAndAZoom()
    {
        Host h;
        PageSheetEdit e;
        QSignalSpy done(&e, &PageSheetEdit::finished);
        QRect where(100, 150, 300, 200);
        double zoom = 1;
        e.setLocator([&](PageSheetEdit::Frame *f) {
            f->rect = where;
            f->zoom = zoom;
            return true;
        });
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(where)));
        where = QRect(100, 90, 300, 200);
        e.relocate();
        QCOMPARE(e.gridRect(), where);
        zoom = 2;
        where = QRect(40, 90, 600, 400);
        e.relocate();
        QCOMPARE(e.gridRect(), where);
        QCOMPARE(done.count(), 0);
        where = QRect(100, 5000, 300, 200);   // (scrolled out of sight)
        e.relocate();
        QCOMPARE(done.count(), 1);
        QVERIFY(!e.isOpen());
    }

    // A frame only partly in the view is shown clipped by the view, and the bar stays in the window.
    void aFramePartlyOutOfTheViewKeepsTheBarInside()
    {
        Host h;
        PageSheetEdit e;
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, -80, 300, 200))));
        QVERIFY(h.w.rect().contains(e.barRect()));
        e.setFrame(frameAt(QRect(700, 600, 300, 200)));
        QVERIFY(h.w.rect().contains(e.barRect()));
        e.end();
    }
};

JP_TEST_CLASS(PageSheetEditTests)
#include "tst_page_sheet_edit.moc"
