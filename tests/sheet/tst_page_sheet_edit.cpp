// Tests of PageSheetEdit (libs/shell/app/pagesheetedit.h): the grid shown over the frame of a worksheet object on a page, in any app. A bare widget stands for the page view's viewport. Every workbook
// is made here from text. What the apps do with the result (one undo step, saving, refusals of their own) is tested in each app's own object tests.
#include "sheethelpers.h"
#include "../localepin.h"

#include "app/pagesheetedit.h"
#include "app/sheettabs.h"
#include "core/fonts.h"
#include "grid/gridview.h"
#include "io/zip.h"
#include "ole/embedobj.h"
#include "sheet/cellref.h"
#include "sheet/externalbooks.h"
#include "sheetedit/sheetpane.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QKeyEvent>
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

// A workbook whose A1 reads a link (the file stores 42 for it) to `source`, and whose A2 holds a formula that fetches from the web (stored as it is).
QByteArray linkedBook(const QString &source)
{
    QMap<QString, QByteArray> parts;
    if (!jp::readZip(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>[1]Sheet1!A1</f><v>42</v></c></row><row r=\"2\"><c r=\"A2\" t=\"str\"><f>WEBSERVICE(\"https://example.invalid/x\")</f><v>stored</v></c></row>"))}), parts)) return QByteArray();
    parts[QStringLiteral("xl/externalLinks/externalLink1.xml")] =
        QByteArrayLiteral("<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><externalBook r:id=\"rId1\">"
                          "<sheetNames><sheetName val=\"Sheet1\"/></sheetNames><sheetDataSet><sheetData sheetId=\"0\"><row r=\"1\"><cell r=\"A1\"><v>42</v></cell></row></sheetData></sheetDataSet></externalBook></externalLink>");
    parts[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")] =
        ("<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLinkPath\" Target=\""
         + source.toHtmlEscaped() + "\" TargetMode=\"External\"/></Relationships>").toUtf8();
    parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", "<Override PartName=\"/xl/externalLinks/externalLink1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml\"/></Types>");
    parts[QStringLiteral("xl/_rels/workbook.xml.rels")].replace("</Relationships>", "<Relationship Id=\"rIdEx\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLink\" Target=\"externalLinks/externalLink1.xml\"/></Relationships>");
    parts[QStringLiteral("xl/workbook.xml")].replace("</sheets>", "</sheets><externalReferences><externalReference r:id=\"rIdEx\"/></externalReferences>");
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

// A page view stand-in: a scroll area whose viewport is the host, with a "page" whose frame moves as the scroll bars do.
struct ScrollHost {
    QAbstractScrollArea area;
    QRect page;   // the frame on the page, in page pixels
    ScrollHost(const QRect &pageFrame, int hScroll, int vScroll) : page(pageFrame)
    {
        area.resize(900, 700);
        area.horizontalScrollBar()->setRange(0, 3000);
        area.verticalScrollBar()->setRange(0, 3000);
        area.horizontalScrollBar()->setValue(hScroll);
        area.verticalScrollBar()->setValue(vScroll);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
    }
    QWidget *host() { return area.viewport(); }
    QRect frame() const { return page.translated(-area.horizontalScrollBar()->value(), -area.verticalScrollBar()->value()); }
    void follow(PageSheetEdit *e)
    {
        e->setLocator([this](PageSheetEdit::Frame *f) {
            f->rect = frame();
            f->zoom = 1;
            return true;
        });
    }
};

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

    // A row typed with Tabs: Enter goes back to the column the row began in, with a date in the row too.
    void enterAfterTabsAndADateGoesToTheStartOfTheRow()
    {
        Host h;
        PageSheetEdit e;
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        SheetPane *p = e.pane();
        const auto type = [p](const QString &text, Qt::Key end) {
            QTest::keyClick(p->view(), text.at(0).toLatin1());
            if (text.size() > 1) QTest::keyClicks(p->editor(), text.mid(1));
            QTest::keyClick(p->editor(), end);
        };
        select(p, QStringLiteral("B6"));
        type(QStringLiteral("x"), Qt::Key_Tab);
        type(QStringLiteral("2021-01-05"), Qt::Key_Tab);
        type(QStringLiteral("b"), Qt::Key_Return);
        QCOMPARE(p->view()->selectionName(), QStringLiteral("B7"));
    }

    // A character of the second level (@, a euro sign) comes with Ctrl and Alt together (AltGr on Windows and Linux), or Option alone on a Mac: in a visit it starts an entry and goes into one that is open.
    void aCharacterOfTheSecondLevelTypesInAVisit()
    {
#ifdef Q_OS_MACOS
        const Qt::KeyboardModifiers second = Qt::AltModifier;
#else
        const Qt::KeyboardModifiers second = Qt::ControlModifier | Qt::AltModifier;
#endif
        Host h;
        PageSheetEdit e;
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        select(e.pane(), QStringLiteral("D1"));
        QVERIFY(!e.pane()->controller()->isEditing());
        QKeyEvent at(QEvent::KeyPress, Qt::Key_Q, second, QStringLiteral("@"));
        QApplication::sendEvent(e.pane()->view(), &at);
        QVERIFY(e.pane()->controller()->isEditing());
        QCOMPARE(e.pane()->editor()->text(), QStringLiteral("@"));
        QKeyEvent euro(QEvent::KeyPress, Qt::Key_E, second, QStringLiteral("\u20ac"));
        QApplication::sendEvent(e.pane()->editor(), &euro);
        QCOMPARE(e.pane()->editor()->text(), QStringLiteral("@\u20ac"));
        QTest::keyClick(e.pane()->editor(), Qt::Key_Escape);
        QVERIFY(!e.pane()->controller()->isEditing());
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

    // The sheet the person was looking at is the one the saved workbook has open (and the picture shows): reading the bytes again, and a second visit, show it.
    void theSheetLookedAtIsTheOneSavedOpen()
    {
        Host h;
        PageSheetEdit e;
        QSignalSpy done(&e, &PageSheetEdit::finished);
        QVERIFY(e.begin(&h.w, twoSheetBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        e.pane()->tabs()->setCurrentIndex(1);
        QCOMPARE(e.pane()->controller()->sheet(), 1);
        select(e.pane(), QStringLiteral("D1"));
        typeText(e.pane(), QStringLiteral("5"));
        e.end();
        QCOMPARE(done.count(), 1);
        const PageSheetEdit::Result r = resultOf(done);
        QVERIFY2(r.changed, qPrintable(r.why));
        SheetPane again;
        QString why;
        QVERIFY2(again.openBytes(r.bytes, true, &why), qPrintable(why));
        QCOMPARE(again.loader()->result()->book->activeTabNow(), 1);   // (the workbook's own reader reports it)
        PageSheetEdit second;
        QVERIFY(second.begin(&h.w, r.bytes, kW, kH, frameAt(QRect(100, 150, 300, 200))));
        QCOMPARE(second.pane()->controller()->sheet(), 1);
        QCOMPARE(shownAt(*second.pane(), QStringLiteral("D1")), QStringLiteral("5"));
        second.end();
    }

    // Keeping can fail (the host cannot take the result in): the visit stays open, with the words and the choice; keeping editing then works the next time; ending without keeping lets the changes go.
    void aKeepThatFailsLeavesTheVisitOpen()
    {
        Host h;
        PageSheetEdit e;
        QSignalSpy done(&e, &PageSheetEdit::finished);
        bool full = true;
        e.setKeeper([&](const PageSheetEdit::Result &) { return full ? QStringLiteral("The file is full.") : QString(); });
        QStringList asked;
        bool leave = false;
        e.setFailureAsker([&](const QString &why, bool must) {
            asked << why + (must ? QStringLiteral("|must") : QStringLiteral("|ask"));
            return leave;
        });
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        select(e.pane(), QStringLiteral("D1"));
        typeText(e.pane(), QStringLiteral("9"));
        e.end();   // (the person chooses to keep editing)
        QCOMPARE(asked, QStringList{QStringLiteral("The file is full.|ask")});
        QVERIFY(e.isOpen());
        QCOMPARE(done.count(), 0);
        QCOMPARE(shownAt(*e.pane(), QStringLiteral("D1")), QStringLiteral("9"));   // (the work is still there)
        full = false;
        e.end();
        QCOMPARE(done.count(), 1);
        QVERIFY(resultOf(done).changed);
        QVERIFY(!e.isOpen());
        // (a visit that must end says it and ends without the changes)
        done.clear();
        asked.clear();
        full = true;
        PageSheetEdit f;
        QSignalSpy doneF(&f, &PageSheetEdit::finished);
        f.setKeeper([&](const PageSheetEdit::Result &) { return QStringLiteral("The file is full."); });
        f.setFailureAsker([&](const QString &why, bool must) {
            asked << why + (must ? QStringLiteral("|must") : QStringLiteral("|ask"));
            return false;   // (keep editing: ignored when the visit must end)
        });
        QVERIFY(f.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        select(f.pane(), QStringLiteral("D1"));
        typeText(f.pane(), QStringLiteral("9"));
        f.endNow();
        QCOMPARE(asked, QStringList{QStringLiteral("The file is full.|must")});
        QVERIFY(!f.isOpen());
        QCOMPARE(doneF.count(), 1);
        QVERIFY(!resultOf(doneF).changed);
        QVERIFY(resultOf(doneF).failed);
        // (and a person who ends it without keeping)
        PageSheetEdit g;
        QSignalSpy doneG(&g, &PageSheetEdit::finished);
        g.setKeeper([&](const PageSheetEdit::Result &) { return QStringLiteral("The file is full."); });
        g.setFailureAsker([&](const QString &, bool) { return true; });
        QVERIFY(g.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        select(g.pane(), QStringLiteral("D1"));
        typeText(g.pane(), QStringLiteral("9"));
        g.end();
        QVERIFY(!g.isOpen());
        QVERIFY(!resultOf(doneG).changed);
    }

    // The grid, its name box, and its formula bar have names a screen reader speaks.
    void thePartsHaveNames()
    {
        Host h;
        PageSheetEdit e;
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        QCOMPARE(e.pane()->view()->accessibleName(), QStringLiteral("Worksheet"));
        QCOMPARE(e.pane()->nameBox()->accessibleName(), QStringLiteral("Name box"));
        QCOMPARE(e.pane()->formulaBar()->accessibleName(), QStringLiteral("Formula bar"));
        e.end();
    }

    // A frame partly out of the view, and a cell far along it: the page is scrolled so that the active cell, and the name box and formula bar, are in the view.
    void theActiveCellAndTheBarAreScrolledIntoView()
    {
        ScrollHost s(QRect(150, 300, 1600, 300), 260, 100);   // (the frame starts 110 pixels left of the view, and is wider than it)
        PageSheetEdit e;
        s.follow(&e);
        QVERIFY(e.begin(s.host(), smallBook(), kW * 2, kH, frameAt(s.frame())));
        const QRect view = s.host()->rect();
        auto cellInHost = [&](qint64 row, qint64 col) {
            const QRect c = e.pane()->view()->cellRect(row, col);
            return QRect(e.pane()->view()->viewport()->mapTo(s.host(), c.topLeft()), c.size());
        };
        QVERIFY2(view.contains(cellInHost(0, 0)), "the first cell is in the view at the start");
        QVERIFY(view.contains(e.barRect()));
        // (a column whose cell is past the right edge of the view)
        qint64 far = 1;
        while (far < 60 && cellInHost(0, far).right() <= view.right()) ++far;
        QVERIFY(far < 60);
        e.pane()->view()->selectCell(0, far);
        QVERIFY2(view.contains(cellInHost(0, far)), "the cell moved to is in the view");
        QVERIFY(view.contains(e.barRect()));
        e.end();
    }

    // A link to a file and to the web, and a fetching function, are all stored as the file has them: no file is asked about or read, from the first calculation on.
    void aWorkbookWithLinksReadsNothing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = dir.path() + QStringLiteral("/source.xlsx");
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1000</v></c></row>"))}));
        }
        for (const QString &target : {source, QStringLiteral("https://example.invalid/source.xlsx")}) {
            Host h;
            PageSheetEdit e;
            QVERIFY(e.begin(&h.w, linkedBook(target), kW, kH, frameAt(QRect(100, 150, 300, 200))));
            const auto externals = e.pane()->loader()->result()->externals;
            QVERIFY(externals);
            QVERIFY(externals->neverRead());
            QCOMPARE(externals->fileTouches(), 0);
            QCOMPARE(shownAt(*e.pane(), QStringLiteral("A1")), QStringLiteral("42"));
            QCOMPARE(shownAt(*e.pane(), QStringLiteral("A2")), QStringLiteral("stored"));
            e.end();
        }
    }

    // A cell with a formula shows its result in the grid (also when the file stored none); a cell that holds the TEXT "=A1*B1" shows that text, as the sheet does anywhere: a range copied
    // from a table, which keeps the words it showed, is made of such cells.
    void aFormulaShowsItsResultAndATextThatLooksLikeOneDoesNot()
    {
        const QByteArray book = sheettest::buildXlsx({sheettest::worksheet(QStringLiteral(
            "<row r=\"1\"><c r=\"A1\"><v>2</v></c><c r=\"B1\"><v>3</v></c><c r=\"C1\"><f>A1*B1</f></c><c r=\"D1\"><f>SUM(A1:B1)</f><v>5</v></c><c r=\"E1\" t=\"inlineStr\"><is><t>=A1*B1</t></is></c></row>"))});
        Host h;
        PageSheetEdit e;
        QVERIFY(e.begin(&h.w, book, kW, kH, frameAt(QRect(100, 150, 300, 200))));
        QCOMPARE(shownAt(*e.pane(), QStringLiteral("C1")), QStringLiteral("6"));
        QCOMPARE(shownAt(*e.pane(), QStringLiteral("D1")), QStringLiteral("5"));
        QCOMPARE(shownAt(*e.pane(), QStringLiteral("E1")), QStringLiteral("=A1*B1"));
        e.end();
    }

    // The page scrolling under the grid, with no zoom or resize before it, moves the grid with it (the scroll bars' own changes are heard).
    void theGridFollowsTheScrollBarsAlone()
    {
        ScrollHost s(QRect(150, 300, 400, 250), 0, 100);
        PageSheetEdit e;
        s.follow(&e);
        QVERIFY(e.begin(s.host(), smallBook(), kW, kH, frameAt(s.frame())));
        QCOMPARE(e.gridRect(), s.frame());
        s.area.verticalScrollBar()->setValue(160);
        QTRY_COMPARE(e.gridRect(), s.frame());
        s.area.horizontalScrollBar()->setValue(40);
        QTRY_COMPARE(e.gridRect(), s.frame());
        QCOMPARE(e.gridRect().topLeft(), QPoint(110, 140));
        e.end();
    }

    // A workbook that inflates to far more than it holds (a decompression bomb) is refused in words, and nothing is shown.
    void aPackageThatInflatesPastTheLimitIsRefused()
    {
        Host h;
        PageSheetEdit e;
        QString why;
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(smallBook(), parts));
        QByteArray &sheet = parts[QStringLiteral("xl/worksheets/sheet1.xml")];
        sheet.replace("<sheetData>", QByteArray("<sheetData>") + QByteArray(48 << 20, ' '));   // (compresses to almost nothing)
        jp::ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        const QByteArray bomb = z.finish();
        QVERIFY(bomb.size() < (4 << 20));
        QVERIFY(!e.begin(&h.w, bomb, kW, kH, frameAt(QRect(100, 150, 300, 200)), &why));
        QVERIFY(!why.isEmpty());
        QVERIFY(e.workbookRefused());
        QVERIFY(!e.isOpen());
        QVERIFY(e.gridRect().isEmpty());
    }

    // Thirty thousand rows inserted at once: the session says what it did (refused in words, or done within the limits), and the cells that were there are where they were.
    void aHugeInsertDoesNotMoveOrLoseCells()
    {
        Host h;
        PageSheetEdit e;
        QVERIFY(e.begin(&h.w, smallBook(), kW, kH, frameAt(QRect(100, 150, 300, 200))));
        const jp::crunch::EditSession::Outcome out = e.pane()->session()->insertRows(0, 0, 30000);
        if (!out.ok) QVERIFY(!out.problem.isEmpty());
        QCOMPARE(shownAt(*e.pane(), out.ok ? QStringLiteral("A30001") : QStringLiteral("A1")), QStringLiteral("1"));
        e.end();
    }

    // A hidden sheet has no tab and is not the one shown; a protected sheet is shown, and refuses a typed entry in a locked cell as the workbook's own program does (the cell is as it was).
    void aHiddenSheetAndAProtectedSheetAreAsTheProgramHasThem()
    {
        {
            const QByteArray book = sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>7</v></c></row>")), sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>8</v></c></row>"))},
                                                          QByteArray(), QString(), QString(), QByteArray(), QStringList(), QString(), QByteArray(), QString(), QList<int>{0});
            Host h;
            PageSheetEdit e;
            QVERIFY(e.begin(&h.w, book, kW, kH, frameAt(QRect(100, 150, 300, 200))));
            QCOMPARE(e.pane()->controller()->sheet(), 1);
            QCOMPARE(shownAt(*e.pane(), QStringLiteral("A1")), QStringLiteral("8"));
            QCOMPARE(e.pane()->tabs()->count(), 1);
            e.end();
        }
        {
            const QByteArray book = sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>7</v></c></row>"), QStringLiteral("<sheetProtection sheet=\"1\"/>"))});
            Host h;
            PageSheetEdit e;
            QSignalSpy done(&e, &PageSheetEdit::finished);
            QVERIFY(e.begin(&h.w, book, kW, kH, frameAt(QRect(100, 150, 300, 200))));
            QCOMPARE(shownAt(*e.pane(), QStringLiteral("A1")), QStringLiteral("7"));
            select(e.pane(), QStringLiteral("A1"));
            QTest::keyClick(e.pane()->view(), '9');
            if (e.pane()->controller()->isEditing()) {
                QTest::keyClicks(e.pane()->editor(), QString());
                QTest::keyClick(e.pane()->editor(), Qt::Key_Return);
            }
            QCOMPARE(shownAt(*e.pane(), QStringLiteral("A1")), QStringLiteral("7"));
            QVERIFY(!e.changed());
            e.end();
            QVERIFY(!resultOf(done).changed);
        }
    }
};

JP_TEST_CLASS(PageSheetEditTests)
#include "tst_page_sheet_edit.moc"
