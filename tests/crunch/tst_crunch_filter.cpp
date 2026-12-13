// Tests of the filter on the edit session: every kind of condition, the rows it hides kept apart from rows hidden by hand, Clear and Reapply, turning it off, one step for Undo, the filter
// following rows and columns that are inserted and deleted, and the saved file holding the conditions and the hidden rows.
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/filterdialogs.h"
#include "app/filterpopup.h"
#include "app/theme.h"
#include "core/appinfo.h"
#include "core/filterlist.h"
#include "sheetedit/sortspec.h"
#include "grid/condformat.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "findbooks.h"

#include <QAction>
#include <QApplication>
#include <QScreen>
#include <QWindow>
#include <QScrollBar>
#include <QWheelEvent>
#include <QComboBox>
#include <QDateEdit>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMenu>
#include <QDir>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QTreeWidget>
#include <QXmlStreamReader>
#include <QSignalSpy>
#include <QUndoStack>
#include "../localepin.h"

#include <memory>

using namespace jp;
using namespace crunchtest;
using jp::office::sheet::AutoFilter;
using jp::office::sheet::FilterColumn;

namespace {

//      A            B     C            D
//  1   Name         Qty   Date         Tag
//  2   apple        5     2024-01-15   (red fill)
//  3   banana       12    2024-02-20
//  4   Apple pie    7     2024-03-05   (red fill)
//  5   cherry       3     2024-01-20
//  6   (nothing)    9     (nothing)
//  7   date         20    2024-12-31   (red fill)
//  8   egg          1     2023-06-01
//  9   fig          15    2024-02-02
QStringList fruit()
{
    return {"A1=Name", "B1=Qty", "C1=Date", "D1=Tag", "A2=apple", "B2=5", "C2=@2024-01-15", "D2=r~3", "A3=banana", "B3=12", "C3=@2024-02-20", "A4=Apple pie", "B4=7", "C4=@2024-03-05",
            "D4=r~3", "A5=cherry", "B5=3", "C5=@2024-01-20", "B6=9", "A7=date", "B7=20", "C7=@2024-12-31", "D7=r~3", "A8=egg", "B8=1", "C8=@2023-06-01", "A9=fig", "B9=15", "C9=@2024-02-02"};
}

AutoFilter range(const QString &ref = QStringLiteral("A1:D9"))
{
    AutoFilter f;
    f.ref = rangeOf(ref);
    return f;
}

FilterColumn values(const QStringList &texts, bool blank = false)
{
    FilterColumn c;
    c.kind = FilterColumn::Kind::Values;
    c.values = texts;
    c.blank = blank;
    return c;
}

FilterColumn custom(FilterColumn::Op op, const QString &value, bool both = true, FilterColumn::Op op2 = FilterColumn::Op::Equal, const QString &value2 = QString())
{
    FilterColumn c;
    c.kind = FilterColumn::Kind::Custom;
    c.conditions.append({op, value});
    if (!value2.isEmpty()) c.conditions.append({op2, value2});
    c.both = both;
    return c;
}

FilterColumn dynamic(const QString &type)
{
    FilterColumn c;
    c.kind = FilterColumn::Kind::Dynamic;
    c.dynamic = type;
    return c;
}

// The rows (from 1) of the data that show.
QString shownRows(EditWindow &e, int first = 2, int last = 9)
{
    QStringList out;
    for (int r = first; r <= last; ++r) {
        bool hidden = false;
        for (const jp::office::sheet::RowSpec &spec : e.win.w.session()->calculation()->rowSpecsIn(0, quint32(r - 1), quint32(r - 1)))
            if (spec.row == quint32(r - 1)) hidden = spec.hidden;
        if (!hidden) out << QString::number(r);
    }
    return out.join(QLatin1Char(' '));
}

// Whether the row (from 0) is hidden.
bool rowHidden(EditWindow &e, quint32 row)
{
    for (const jp::office::sheet::RowSpec &spec : e.win.w.session()->calculation()->rowSpecsIn(0, row, row))
        if (spec.row == row) return spec.hidden;
    return false;
}

jp::crunch::SortSpec byColumnSpec()
{
    jp::crunch::SortSpec spec;
    jp::crunch::SortLevel level;
    level.key = 0;
    spec.levels.append(level);
    return spec;
}

bool filterWith(EditWindow &e, const AutoFilter &f)
{
    const crunch::EditSession::Outcome o = e.win.w.session()->setFilter(0, f, QStringLiteral("Filtering"));
    if (!o.ok) qWarning("%s", qPrintable(o.problem));
    return o.ok;
}

// The sheet's filter (or one over the whole table, if it has none) with the condition of a column put in.
AutoFilter with(EditWindow &e, quint32 column, const FilterColumn &c)
{
    if (e.win.w.session()->calculation()->autoFilterOf(0).valid()) return e.win.w.session()->filterWith(0, column, c);
    AutoFilter f = range();
    FilterColumn put = c;
    put.column = column;
    f.columns.append(put);
    return f;
}

jp::office::sheet::Sheet savedSheet(const QString &path, QByteArray *part = nullptr, QByteArray *styles = nullptr)
{
    jp::office::Package p;
    jp::office::sheet::Workbook b;
    jp::office::sheet::Sheet s;
    if (p.readLazyFile(path) && b.open(p)) {
        b.readSheet(0, &s);
        if (part) *part = p.part(b.info().sheets[0].part);
        if (styles) *styles = p.part(b.stylesPart());
    }
    return s;
}

bool saveIt(EditWindow &e)
{
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    if (!e.win.w.save()) return false;
    return saved.wait(20000) && saved.last().last().toBool();
}

// A made-up wide sheet: 30 columns with their own widths, a header row of words that wrap on a fill, seven rows of numbers, and a filter over all of it (or none); the first
// `frozenCols` columns and `frozenRows` rows are frozen.
QByteArray wideBook(int frozenCols, int frozenRows, bool filter, const QString &ref = QStringLiteral("A1:AD8"), const QString &extra = QString())
{
    QString cols = QStringLiteral("<cols>");
    for (int c = 0; c < 30; ++c) cols += QStringLiteral("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(c + 1).arg(8 + (c * 7) % 37);
    cols += QStringLiteral("</cols>");
    QString view = QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\">");
    if (frozenCols > 0 || frozenRows > 0) {
        view += QStringLiteral("<pane");
        if (frozenCols > 0) view += QStringLiteral(" xSplit=\"%1\"").arg(frozenCols);
        if (frozenRows > 0) view += QStringLiteral(" ySplit=\"%1\"").arg(frozenRows);
        view += QStringLiteral(" topLeftCell=\"%1\" activePane=\"%2\" state=\"frozen\"/>")
                    .arg(QStringLiteral("%1%2").arg(QChar('A' + frozenCols)).arg(frozenRows + 1), frozenCols && frozenRows ? QStringLiteral("bottomRight") : frozenRows ? QStringLiteral("bottomLeft") : QStringLiteral("topRight"));
    }
    view += QStringLiteral("</sheetView></sheetViews>");
    QString rows;
    for (int r = 1; r <= 8; ++r) {
        rows += QStringLiteral("<row r=\"%1\">").arg(r);
        for (int c = 0; c < 30; ++c) {
            const QString name = QStringLiteral("%1%2").arg(c < 26 ? QString(QChar('A' + c)) : QStringLiteral("A") + QChar('A' + c - 26)).arg(r);
            rows += r == 1 ? QStringLiteral("<c r=\"%1\" s=\"3\" t=\"inlineStr\"><is><t>Heading %2</t></is></c>").arg(name).arg(c + 1) : QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(name).arg(r * c);
        }
        rows += QStringLiteral("</row>");
    }
    const QString after = (filter ? QStringLiteral("<autoFilter ref=\"%1\"/>").arg(ref) : QString()) + extra;
    return buildXlsx({worksheet(rows, after, view + cols)}, QByteArray(), QString(), QString(), findStyles());
}

// The window is scrolled step by step (the pixels already drawn are moved, only what is uncovered is drawn), and after each step what the window holds must be what a whole new paint draws.
// (The button of a cell that an edge cuts is drawn at the edge, so it does not move with the cell: each step left the old one behind, and a row of them smeared across the header.)
// Each button that shows must also be drawn in its place: the new paint differs from the same sheet without a filter there. Returns what is wrong, or nothing.
QString buttonsAfterScrolling(int frozenCols, int frozenRows, const QString &ref, double zoom, bool wheel)
{
    EditWindow on, off;
    if (!on.open(wideBook(frozenCols, frozenRows, true, ref)) || !off.open(wideBook(frozenCols, frozenRows, false)) || !on.settle() || !off.settle()) return QStringLiteral("could not open");
    for (EditWindow *e : {&on, &off}) {
        e->win.w.resize(1200, 700);
        e->win.w.show();
        if (zoom != 1.0) e->view()->setZoom(zoom);
    }
    if (!QTest::qWaitForWindowExposed(&on.win.w) || !QTest::qWaitForWindowExposed(&off.win.w)) return QStringLiteral("not shown");
    grid::GridView *v = on.view(), *plain = off.view();
    for (grid::GridView *g : {v, plain}) g->selectCell(6, 3);   // (the outline of the cell with the cursor is not the buttons: it is kept off the edge of the frozen part)
    QScrollBar *bar = v->horizontalScrollBar();
    QString problem;
    int checked = 0, maxButtons = 0, cut = 0;
    for (int step = 0; step < 60 && problem.isEmpty(); ++step) {
        if (step > 0) {
            if (wheel) QApplication::sendEvent(v->viewport(), new QWheelEvent(QPointF(600, 100), v->viewport()->mapToGlobal(QPointF(600, 100)), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::ShiftModifier, Qt::NoScrollPhase, false));
            else bar->setValue(bar->value() + 37);
        }
        QCoreApplication::processEvents();
        plain->horizontalScrollBar()->setValue(bar->value());
        const QImage held = on.win.w.screen()->grabWindow(on.win.w.winId()).toImage().convertToFormat(QImage::Format_ARGB32);
        const QImage clean = plain->viewport()->grab().toImage().convertToFormat(QImage::Format_ARGB32);
        const QPoint origin = v->viewport()->mapTo(&on.win.w, QPoint(0, 0));
        if (held.isNull() || held.width() < origin.x() + clean.width()) return QStringLiteral("the window cannot be grabbed here");
        const double ratio = held.devicePixelRatio();
        if (ratio != 1.0) return QStringLiteral("scaled grab");
        QVector<QRect> places;
        QStringList placed;
        int buttons = 0;
        for (qint64 col = ref.at(0).toLatin1() - 'A'; col < 30; ++col) {
            const QRect r = v->headerButtonRect(0, col);
            if (r.isEmpty()) continue;
            places << r;
            placed << QStringLiteral("%1:%2,%3").arg(col).arg(r.x()).arg(r.y());
            ++buttons;
        }
        maxButtons = std::max(maxButtons, buttons);
        // what the window holds must be what a whole new paint draws (a button left behind is a difference), and each button that shows is drawn in its place
        const QImage whole = v->viewport()->grab().toImage().convertToFormat(QImage::Format_ARGB32);
        const int rows = std::min(clean.height(), 70);
        int left = 0;
        QPoint firstLeft;
        QRegion differs;
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < clean.width(); ++x) {
                if (held.pixel(x + origin.x(), y + origin.y()) != whole.pixel(x, y) && ++left == 1) firstLeft = QPoint(x, y);
                if (whole.pixel(x, y) != clean.pixel(x, y)) differs += QRect(x, y, 1, 1);
            }
        if (left > 0) problem = QStringLiteral("step %1: %2 pixels of the window differ from a new paint, the first at %3,%4").arg(step).arg(left).arg(firstLeft.x()).arg(firstLeft.y());
        int drawn = 0;
        for (const QRect &r : places) drawn += differs.intersects(r) ? 1 : 0;
        if (problem.isEmpty() && drawn != places.size()) problem = QStringLiteral("step %1: %2 of %3 buttons are drawn (%4)").arg(step).arg(drawn).arg(places.size()).arg(placed.join(QLatin1Char(' ')));
        ++checked;
        if (step > 0 && bar->value() >= bar->maximum()) break;
    }
    if (problem.isEmpty() && (checked < 10 || maxButtons < 3)) problem = QStringLiteral("the check saw too little: %1 steps, %2 buttons").arg(checked).arg(maxButtons);
    return problem;
}


} // namespace

class CrunchFilterTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
        m_localeBefore = QLocale();
        m_pin = std::make_unique<PinnedLocale>();   // (put back when the class is done)
    }

    void cleanupTestCase()
    {
        // the computer's language is back, whatever this class pinned (a class that is run after this one in the same process is not told it was English)
        m_pin.reset();
        QCOMPARE(QLocale().name(), m_localeBefore.name());
    }

    // A filter hides rows by what their cells hold, as the original does: the first row of a merged area holds the area's value and the rows below it hold nothing, so they are shown only by a list
    // that lets the empty cells through. The rows are hidden whole, and the merged area itself is not changed.
    void aMergedAreaIsFilteredByTheCellsItsRowsHold()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Group", "B1=Number", "A2=one", "B2=1", "A3=two", "B3=2", "B4=3", "A5=three", "B5=4"}}, {{0, QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"A3:A4\"/></mergeCells>")}})));
        QCOMPARE(e.win.w.session()->calculation()->mergesOf(0).size(), qsizetype(1));
        AutoFilter f = range(QStringLiteral("A1:B5"));
        FilterColumn c = values({"two"});
        c.column = 0;
        f.columns.append(c);
        QVERIFY(filterWith(e, f));
        QCOMPARE(shownRows(e, 2, 5), QStringLiteral("3"));
        QCOMPARE(e.win.w.session()->calculation()->mergesOf(0).size(), qsizetype(1));
        FilterColumn withBlank = values({"two"}, true);
        withBlank.column = 0;
        AutoFilter g = range(QStringLiteral("A1:B5"));
        g.columns.append(withBlank);
        QVERIFY(filterWith(e, g));
        QCOMPARE(shownRows(e, 2, 5), QStringLiteral("3 4"));
    }

    void aListOfValuesLetsThroughTheCellsThatShowThem()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        e.win.w.session()->setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        QVERIFY(filterWith(e, with(e, 0, values({"APPLE", "banana"}))));                        // (case does not matter)
        QCOMPARE(shownRows(e), QStringLiteral("2 3"));
        QVERIFY(filterWith(e, with(e, 0, values({"apple", "date"}, true))));                      // (and the cells with nothing)
        QCOMPARE(shownRows(e), QStringLiteral("2 6 7"));
        // one step, and Undo shows the rows and takes the filter off
        QCOMPARE(e.win.w.undoStack()->count(), 2);
        pressUndo(&e.win.w);
        QCOMPARE(shownRows(e), QStringLiteral("2 3"));
        pressUndo(&e.win.w);
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 6 7 8 9"));
        QVERIFY(!e.win.w.session()->calculation()->autoFilterOf(0).valid());
        pressRedo(&e.win.w);
        pressRedo(&e.win.w);
        QCOMPARE(shownRows(e), QStringLiteral("2 6 7"));
        QVERIFY(e.win.w.session()->calculation()->autoFilterOf(0).active());
    }

    void comparisonsAndAndOrCombinations()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("5")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 4 6 7 9"));
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("5"), true, Op::LessEqual, QStringLiteral("12")))));       // between
        QCOMPARE(shownRows(e), QStringLiteral("3 4 6"));
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Less, QStringLiteral("3"), false, Op::Greater, QStringLiteral("15")))));           // either
        QCOMPARE(shownRows(e), QStringLiteral("7 8"));
        QVERIFY(filterWith(e, with(e, 1, custom(Op::NotEqual, QStringLiteral("5")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 4 5 6 7 8 9"));
        // text: begins with, ends with, contains, does not contain, are patterns for the whole cell
        QVERIFY(filterWith(e, e.win.w.session()->filterCleared(0)));
        QVERIFY(filterWith(e, with(e, 0, custom(Op::Equal, QStringLiteral("a*")))));
        QCOMPARE(shownRows(e), QStringLiteral("2 4"));
        QVERIFY(filterWith(e, with(e, 0, custom(Op::Equal, QStringLiteral("*e")))));
        QCOMPARE(shownRows(e), QStringLiteral("2 4 7"));
        QVERIFY(filterWith(e, with(e, 0, custom(Op::Equal, QStringLiteral("*an*")))));
        QCOMPARE(shownRows(e), QStringLiteral("3"));
        QVERIFY(filterWith(e, with(e, 0, custom(Op::NotEqual, QStringLiteral("*e*")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 6 9"));                                                                                // (a cell with nothing has no "e")
        QVERIFY(filterWith(e, with(e, 0, custom(Op::GreaterEqual, QStringLiteral("d")))));
        QCOMPARE(shownRows(e), QStringLiteral("7 8 9"));
        // an empty list of conditions is refused
        QString why;
        FilterColumn none;
        none.kind = FilterColumn::Kind::Custom;
        QVERIFY(!e.win.w.session()->planFilter(0, with(e, 2, none), &why));
        QVERIFY(!why.isEmpty());
    }

    void theTopAndBottomOfTheValuesAndTheAverage()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        FilterColumn top;
        top.kind = FilterColumn::Kind::Top10;
        top.count = 3;
        QVERIFY(filterWith(e, with(e, 1, top)));
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));                    // 20, 15, 12
        top.top = false;
        top.count = 2;
        QVERIFY(filterWith(e, with(e, 1, top)));
        QCOMPARE(shownRows(e), QStringLiteral("5 8"));                      // 1, 3
        top.top = true;
        top.percent = true;
        top.count = 25;                                                      // a quarter of eight numbers: two
        QVERIFY(filterWith(e, with(e, 1, top)));
        QCOMPARE(shownRows(e), QStringLiteral("7 9"));
        QVERIFY(filterWith(e, with(e, 1, dynamic(QStringLiteral("aboveAverage")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));                    // the mean is 9: 12, 20, 15 (9 is not above it)
        QVERIFY(filterWith(e, with(e, 1, dynamic(QStringLiteral("belowAverage")))));
        QCOMPARE(shownRows(e), QStringLiteral("2 4 5 8"));
    }

    void datesByPeriodByMonthAndByGroup()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        e.win.w.session()->setToday(QDate(2024, 2, 10));                    // (a Saturday: the week of Sunday the 4th)
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("thisMonth")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 9"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("lastMonth")))));
        QCOMPARE(shownRows(e), QStringLiteral("2 5"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("nextMonth")))));
        QCOMPARE(shownRows(e), QStringLiteral("4"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("thisYear")))));
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 7 9"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("lastYear")))));
        QCOMPARE(shownRows(e), QStringLiteral("8"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("yearToDate")))));
        QCOMPARE(shownRows(e), QStringLiteral("2 5 9"));                     // (up to the 10th of February)
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("thisQuarter")))));
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 9"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("Q1")))));      // the first quarter of any year
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 9"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("M12")))));
        QCOMPARE(shownRows(e), QStringLiteral("7"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("thisWeek")))));
        QCOMPARE(shownRows(e), QStringLiteral(""));
        e.win.w.session()->setToday(QDate(2024, 2, 20));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("today")))));
        QCOMPARE(shownRows(e), QStringLiteral("3"));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("tomorrow")))));
        QCOMPARE(shownRows(e), QStringLiteral(""));
        QVERIFY(filterWith(e, with(e, 2, dynamic(QStringLiteral("yesterday")))));
        QCOMPARE(shownRows(e), QStringLiteral(""));
        // a kind that is not known is refused, in words
        QString why;
        QVERIFY(!e.win.w.session()->planFilter(0, with(e, 2, dynamic(QStringLiteral("someday"))), &why));
        QVERIFY(why.contains(QLatin1String("someday")));
        // groups of dates in a list: a year, a month, a day
        FilterColumn groups = values({});
        FilterColumn::DateGroup year, month, day;
        year.unit = FilterColumn::DateGroup::Unit::Year;
        year.year = 2023;
        month.unit = FilterColumn::DateGroup::Unit::Month;
        month.year = 2024;
        month.month = 2;
        day.unit = FilterColumn::DateGroup::Unit::Day;
        day.year = 2024;
        day.month = 12;
        day.day = 31;
        groups.dates = {year, month, day};
        QVERIFY(filterWith(e, with(e, 2, groups)));
        QCOMPARE(shownRows(e), QStringLiteral("3 7 8 9"));
    }

    void cellsCanBeFilteredByTheirColor()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        FilterColumn red;
        red.kind = FilterColumn::Kind::Color;
        red.color = jp::office::sheet::ColorSpec::fromRgb(0xFF0000);
        QVERIFY(filterWith(e, with(e, 3, red)));
        QCOMPARE(shownRows(e), QStringLiteral("2 4 7"));
        red.color = jp::office::sheet::ColorSpec();                          // cells with no color
        QVERIFY(filterWith(e, with(e, 3, red)));
        QCOMPARE(shownRows(e), QStringLiteral("3 5 6 8 9"));
        FilterColumn blue;
        blue.kind = FilterColumn::Kind::Color;
        blue.fontColor = true;
        blue.color = jp::office::sheet::ColorSpec::fromRgb(0x0000FF);
        QVERIFY(filterWith(e, with(e, 3, blue)));
        QCOMPARE(shownRows(e), QStringLiteral(""));
    }

    void conditionsOfSeveralColumnsAllHaveToHold()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 0, custom(Op::Equal, QStringLiteral("a*")))));
        AutoFilter f = with(e, 1, custom(Op::Greater, QStringLiteral("5")));
        QVERIFY(filterWith(e, f));
        QCOMPARE(shownRows(e), QStringLiteral("4"));                          // apple (5) does not pass, Apple pie (7) does
        FilterColumn red;
        red.kind = FilterColumn::Kind::Color;
        red.color = jp::office::sheet::ColorSpec::fromRgb(0xFF0000);
        QVERIFY(filterWith(e, with(e, 3, red)));
        QCOMPARE(shownRows(e), QStringLiteral("4"));
        QCOMPARE(e.win.w.session()->calculation()->autoFilterOf(0).conditionColumns().size(), 3);
    }

    void clearReapplyAndTurningItOffGoThroughOneStepEach()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));
        // a value changes: the rows stay as they were until the filter is applied again
        QVERIFY(s->type(0, 4, 1, QStringLiteral("30")).ok);                      // B5 = 30
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(filterWith(e, s->calculation()->autoFilterOf(0)));              // Reapply
        QCOMPARE(shownRows(e), QStringLiteral("3 5 7 9"));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        // Clear: the conditions go, the buttons stay, the rows show
        QVERIFY(filterWith(e, s->filterCleared(0)));
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 6 7 8 9"));
        QVERIFY(s->calculation()->autoFilterOf(0).valid());
        QVERIFY(!s->calculation()->autoFilterOf(0).active());
        // the same again changes nothing: no step
        const int now = e.win.w.undoStack()->count();
        QVERIFY(filterWith(e, s->filterCleared(0)));
        QCOMPARE(e.win.w.undoStack()->count(), now);
        // off: no filter at all
        QVERIFY(filterWith(e, AutoFilter()));
        QVERIFY(!s->calculation()->autoFilterOf(0).valid());
        QCOMPARE(e.win.w.undoStack()->count(), now + 1);
        pressUndo(&e.win.w);
        QVERIFY(s->calculation()->autoFilterOf(0).valid());
    }

    void rowsAFilterHidesAreKeptApartFromRowsAPersonHid()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        crunch::EditSession::SizeChange hide;
        hide.setHidden = true;
        hide.hidden = true;
        QVERIFY(s->resizeRows(0, 2, 2, hide, QStringLiteral("Hide")).ok);               // row 3 by hand
        QCOMPARE(shownRows(e), QStringLiteral("2 4 5 6 7 8 9"));
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));        // rows 3, 7, 9 pass; row 3 is hidden by hand too
        QCOMPARE(shownRows(e), QStringLiteral("7 9"));
        QVERIFY(filterWith(e, s->filterCleared(0)));
        QCOMPARE(shownRows(e), QStringLiteral("2 4 5 6 7 8 9"));                         // (row 3 is still hidden by hand)
        // unhiding rows does not show the ones the filter hides, and shows the ones hand hid
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        crunch::EditSession::SizeChange show;
        show.setHidden = true;
        show.hidden = false;
        QVERIFY(s->resizeRows(0, 1, 8, show, QStringLiteral("Unhide")).ok);
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));
        QVERIFY(filterWith(e, s->filterCleared(0)));
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 6 7 8 9"));
        // hiding by hand a row the filter hides, then clearing the filter: it stays hidden
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QVERIFY(s->resizeRows(0, 1, 1, hide, QStringLiteral("Hide")).ok);               // row 2, which the filter hides
        QVERIFY(filterWith(e, s->filterCleared(0)));
        QCOMPARE(shownRows(e), QStringLiteral("3 4 5 6 7 8 9"));
    }

    void sortingAFilteredBlockPutsOnlyTheRowsThatShowInOrder()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("5")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 4 6 7 9"));
        jp::crunch::SortSpec spec;
        jp::crunch::SortLevel level;
        level.key = 1;
        spec.levels.append(level);
        spec.hasHeader = true;
        QVERIFY(e.win.w.session()->sortRange(0, rangeOf(QStringLiteral("A1:D9")), spec).ok);
        QCOMPARE(shown(e, QStringLiteral("B2:B9")), QStringLiteral("5|7|9|3|12|15|1|20"));
        QCOMPARE(shownRows(e), QStringLiteral("3 4 6 7 9"));                 // (the rows that hide are where they were)
        // the names went with their numbers: apple pie (7) is first of those that show
        QCOMPARE(shown(e, QStringLiteral("A3:A3")), QStringLiteral("Apple pie"));
        pressUndo(&e.win.w);
        QCOMPARE(shown(e, QStringLiteral("B2:B9")), QStringLiteral("5|12|7|3|9|20|1|15"));
        // one row showing is nothing to sort
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("19")))));
        QVERIFY(!e.win.w.session()->sortRange(0, rangeOf(QStringLiteral("A1:D9")), spec).ok);
    }

    void aFilterOnlyHidesRowsUnderItsButtons()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        using Op = FilterColumn::Op;
        AutoFilter f = range(QStringLiteral("A1:D5"));
        FilterColumn c = custom(Op::Greater, QStringLiteral("5"));
        c.column = 1;
        f.columns.append(c);
        QVERIFY(filterWith(e, f));
        QCOMPARE(shownRows(e), QStringLiteral("3 4 6 7 8 9"));                           // (rows 6 and below are not in the filter)
        // moving the range down shows the row that is no longer in it
        AutoFilter g = range(QStringLiteral("A1:D3"));
        g.columns.append(c);
        QVERIFY(filterWith(e, g));
        QCOMPARE(shownRows(e), QStringLiteral("3 4 5 6 7 8 9"));
    }

    void aConditionForAColumnTheRangeDoesNotHaveIsRefused()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        QString why;
        AutoFilter f = range();
        FilterColumn c = values({"x"});
        c.column = 9;
        f.columns.append(c);
        QVERIFY(!e.win.w.session()->planFilter(0, f, &why));
        QCOMPARE(e.win.w.undoStack()->count(), 0);
    }

    void theRowsAreWorkedOutASliceAtATime()
    {
        QStringList cells;
        for (int r = 2; r <= 3001; ++r) cells << QStringLiteral("A%1=%2").arg(r).arg(r % 7);
        cells << "A1=Head";
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({cells})));
        crunch::EditSession *s = e.win.w.session();
        AutoFilter f = range(QStringLiteral("A1:A3001"));
        FilterColumn c;
        c.kind = FilterColumn::Kind::Custom;
        c.conditions.append({FilterColumn::Op::Equal, QStringLiteral("3")});
        f.columns.append(c);
        QString why;
        const auto plan = s->planFilter(0, f, &why);
        QVERIFY2(plan, qPrintable(why));
        int slices = 0;
        while (!s->prepareFilter(*plan, 1000)) QVERIFY(++slices < 10);
        QCOMPARE(slices, 8);                                                    // (3,000 rows: each looks at the row and its one condition, and then the specs of the rows are made; 1,000 at a time)
        QVERIFY(s->applyFilter(*plan, QStringLiteral("Filtering")).ok);
        int shown = 0;
        for (int r = 2; r <= 3001; ++r) {
            bool hidden = false;
            for (const auto &spec : s->calculation()->rowSpecsIn(0, quint32(r - 1), quint32(r - 1)))
                if (spec.row == quint32(r - 1)) hidden = spec.hidden;
            if (!hidden) ++shown;
        }
        QCOMPARE(shown, 429);                                                   // r % 7 == 3 for r up to 3001
        // a plan is for the cells as they were
        const auto stale = s->planFilter(0, s->filterCleared(0), &why);
        QVERIFY(stale);
        QVERIFY(s->type(0, 1, 0, QStringLiteral("9")).ok);
        s->prepareFilter(*stale, 0);
        QVERIFY(!s->applyFilter(*stale, QStringLiteral("Filtering")).ok);
    }

    // ---- very many rows, and the most a filter is asked to do
    void aFilterOverAMillionRowsIsWorkedOutInSlicesAndIsUndoneAtOnce()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Head", "A2=a", "A3=b", "A4=a", "A1048576=b"}})));
        crunch::EditSession *s = e.win.w.session();
        AutoFilter f = range(QStringLiteral("A1:A1048576"));
        FilterColumn c = values({"a"}, true);
        c.column = 0;
        f.columns.append(c);
        QString why;
        const auto plan = s->planFilter(0, f, &why);
        QVERIFY2(plan, qPrintable(why));
        const qint64 work = crunch::EditSession::filterWork(*plan);
        QVERIFY(work >= 3 * 1048575);                                           // (each row looked at, its condition, and its spec made)
        int slices = 0;
        while (!s->prepareFilter(*plan, 100000)) ++slices;
        QVERIFY2(slices >= work / 100000 - 2 && slices <= work / 100000 + 1, qPrintable(QString::number(slices)));   // (counted work, not a time)
        QVERIFY(s->applyFilter(*plan, QStringLiteral("Filtering")).ok);
        QVERIFY(!rowHidden(e, 1));
        QVERIFY(rowHidden(e, 2));
        QVERIFY(!rowHidden(e, 3));
        QVERIFY(rowHidden(e, 1048575));
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        // Clear, and Filter off, work over as many rows as there are
        QVERIFY(filterWith(e, s->filterCleared(0)));
        QVERIFY(!rowHidden(e, 2));
        QVERIFY(!rowHidden(e, 1048575));
        QVERIFY(filterWith(e, AutoFilter()));
        QVERIFY(!s->calculation()->autoFilterOf(0).valid());
        QCOMPARE(e.win.w.undoStack()->count(), 3);
        pressUndo(&e.win.w);
        pressUndo(&e.win.w);
        QVERIFY(rowHidden(e, 2));
        QVERIFY(rowHidden(e, 1048575));
        pressUndo(&e.win.w);
        QVERIFY(!rowHidden(e, 2));
    }

    void aFilterWithMoreWorkThanItCanDoIsRefusedAndClearAndOffAreNot()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Head", "AM1048576=x"}})));
        crunch::EditSession *s = e.win.w.session();
        AutoFilter f = range(QStringLiteral("A1:AM1048576"));
        for (int i = 0; i < 39; ++i) {
            FilterColumn c = values({"x"});
            c.column = quint32(i);
            f.columns.append(c);
        }
        QString why;
        // (1,048,575 rows for each of 39 conditions is past the 40 million checks a filter may be asked for)
        QVERIFY(!s->planFilter(0, f, &why));
        QVERIFY2(why.contains(QLatin1String("fewer conditions")), qPrintable(why));
        QVERIFY2(why.contains(QLatin1String("40,000,000")), qPrintable(why));
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        f.columns.removeLast();
        QVERIFY2(s->planFilter(0, f, &why), qPrintable(why));                // (38 are not)
        f.columns.clear();
        QVERIFY2(s->planFilter(0, f, &why), qPrintable(why));                // (and none is none)
    }

    void theListOfAColumnCoversAllItsRows()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Head", "A2=x", "A1048576=zzz"}})));
        AutoFilter f = range(QStringLiteral("A1:A1048576"));
        crunch::FilterListRun run(e.win.w.session(), 0, f, 0);
        int slices = 0;
        while (!run.step(100000)) ++slices;
        QVERIFY(slices >= 9);                                                   // (1,048,575 cells, 100,000 at a time)
        QCOMPARE(run.list().cells, qint64(1048575));
        QStringList texts;
        for (const auto &item : run.list().items) texts << item.text;
        QCOMPARE(texts, (QStringList{"x", "zzz"}));                             // (the last row is in the list)
        QVERIFY(run.list().blanks);
    }

    // ---- tables, languages, colors, and the order of text
    void aFilterOverATableIsRefusedAndASheetFilterOverOneIsNotSaved()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Region</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>Q1</t></is></c></row>"
                                            "<row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>East</t></is></c><c r=\"B2\"><v>5</v></c></row>"
                                            "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><t>West</t></is></c><c r=\"B3\"><v>7</v></c></row>");
        const QString table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Sales\" "
                                             "displayName=\"Sales\" ref=\"A1:B3\"><autoFilter ref=\"A1:B3\"/><tableColumns count=\"2\"><tableColumn id=\"1\" name=\"Region\"/><tableColumn id=\"2\" name=\"Q1\"/>"
                                             "</tableColumns></table>");
        // a file that has a sheet filter over its table as well (other programs do not open one like that)
        const QByteArray book = withTables(buildXlsx({worksheet(rows, QStringLiteral("<autoFilter ref=\"A1:B3\"/>"))}), {table});
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QString why;
        QVERIFY(!s->planFilter(0, range(QStringLiteral("A1:B3")), &why));
        QVERIFY2(why.contains(QLatin1String("Sales")), qPrintable(why));
        QVERIFY(!s->planFilter(0, range(QStringLiteral("B2:D6")), &why));      // (part of it is the table's)
        QVERIFY(s->planFilter(0, range(QStringLiteral("D1:E3")), &why));       // (cells clear of it are not)
        // the filter the file had is turned off and back on: it is not written over the table
        QVERIFY(s->calculation()->autoFilterOf(0).valid());
        QVERIFY(s->type(0, 4, 4, QStringLiteral("9")).ok);                      // (a change, so that there is something to save)
        QVERIFY(filterWith(e, AutoFilter()));
        pressUndo(&e.win.w);
        QVERIFY(s->calculation()->autoFilterOf(0).valid());
        QVERIFY2(saveIt(e), "saved");
        QVERIFY(!savedSheet(e.path).autoFilter.valid());
    }

    void savedValuesAreMatchedInTheComputersLanguageAndAsAFileWritesThem()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Head", "A2=1234.5~5", "A3=99~5", "A4=text"}})));
        crunch::EditSession *s = e.win.w.session();
        s->setLocale(QLocale(QLocale::German, QLocale::Germany));
        QCOMPARE(s->displayText(0, 1, 0), QStringLiteral("1.234,50"));
        QCOMPARE(s->neutralText(0, 1, 0), QStringLiteral("1,234.50"));
        // a list a file has (no language in its numbers), and one made in this language: both let the cell through
        QVERIFY(filterWith(e, [&] {
            AutoFilter f = range(QStringLiteral("A1:A4"));
            FilterColumn c = values({"1,234.50"});
            c.column = 0;
            f.columns.append(c);
            return f;
        }()));
        QCOMPARE(shownRows(e, 2, 4), QStringLiteral("2"));
        QVERIFY(filterWith(e, [&] {
            AutoFilter f = range(QStringLiteral("A1:A4"));
            FilterColumn c = values({"1.234,50", "99,00"});
            c.column = 0;
            f.columns.append(c);
            return f;
        }()));
        QCOMPARE(shownRows(e, 2, 4), QStringLiteral("2 3"));
        // the list keeps each value as a file writes it
        crunch::FilterListRun run(s, 0, range(QStringLiteral("A1:A4")), 0);
        QVERIFY(run.step(0));
        QStringList stored, shown;
        for (const auto &item : run.list().items) {
            stored << item.stored;
            shown << item.text;
        }
        QCOMPARE(shown, (QStringList{"99,00", "1.234,50", "text"}));
        QCOMPARE(stored, (QStringList{"99.00", "1,234.50", "text"}));
    }

    void aColumnOfDatesListsTheValuesThatAreNotDates()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Head", "A2=@2024-01-15", "A3=@2024-02-20", "A4=n/a", "A5=@2023-06-01", "A6=none yet"}})));
        crunch::EditSession *s = e.win.w.session();
        crunch::FilterListRun run(s, 0, range(QStringLiteral("A1:A6")), 0);
        QVERIFY(run.step(0));
        QCOMPARE(int(run.list().kind), int(crunch::FilterList::Kind::Date));
        QStringList texts;
        for (const auto &item : run.list().items) texts << item.text;
        QCOMPARE(texts, (QStringList{"n/a", "none yet"}));                      // (the dates are in the years, months, and days)
        QCOMPARE(int(run.list().dates.size()), 2);
        // a filter by dates and a value lets both through
        AutoFilter f = range(QStringLiteral("A1:A6"));
        FilterColumn c = values({"n/a"});
        c.column = 0;
        FilterColumn::DateGroup g;
        g.unit = FilterColumn::DateGroup::Unit::Year;
        g.year = 2024;
        c.dates.append(g);
        f.columns.append(c);
        QVERIFY(filterWith(e, f));
        QCOMPARE(shownRows(e, 2, 6), QStringLiteral("2 3 4"));
    }

    void aColorIsTheColorItComesToWhateverWayTheFileNamesIt()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        crunch::EditSession *s = e.win.w.session();
        jp::office::sheet::ColorSpec theme;
        theme.kind = jp::office::sheet::ColorSpec::Kind::Theme;
        theme.index = 4;
        const quint32 rgb = s->workbook()->styles().resolve(theme, 0);
        QVERIFY(s->colorKey(theme) >= 0);
        QCOMPARE(s->colorKey(theme), s->colorKey(jp::office::sheet::ColorSpec::fromRgb(rgb)));
        QVERIFY(s->colorKey(theme) != s->colorKey(jp::office::sheet::ColorSpec::fromRgb(rgb ^ 0x010101)));
        QCOMPARE(s->colorKey(jp::office::sheet::ColorSpec()), qint64(-1));
    }

    void aClearedFilterShowsTheRowsTheFileHadHiddenOnceItIsSaved()
    {
        using Op = FilterColumn::Op;
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QVERIFY2(saveIt(e), "saved");
        auto hiddenIn = [](const QString &path) {
            QStringList rows;
            for (const jp::office::sheet::RowSpec &r : savedSheet(path).rowSpecs)
                if (r.hidden) rows << QString::number(r.row + 1);
            return rows.join(QLatin1Char(' '));
        };
        QCOMPARE(hiddenIn(e.path), QStringLiteral("2 4 5 6 8"));
        // a filter that is undone after the save: the model no longer has those rows at all, and the file still has them hidden until it is saved again
        pressUndo(&e.win.w);
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 6 7 8 9"));
        QVERIFY2(saveIt(e), "saved");
        QCOMPARE(hiddenIn(e.path), QString());
        pressRedo(&e.win.w);
        QVERIFY2(saveIt(e), "saved");
        QCOMPARE(hiddenIn(e.path), QStringLiteral("2 4 5 6 8"));
        // a second window opens that file: the rows are hidden in the file and not listed by anything the window changes, but for the filter
        QFile f(e.copyOfFile());
        QVERIFY(f.open(QIODevice::ReadOnly));
        EditWindow second;
        QVERIFY(second.open(f.readAll()));
        QVERIFY(filterWith(second, second.win.w.session()->filterCleared(0)));
        QCOMPARE(shownRows(second), QStringLiteral("2 3 4 5 6 7 8 9"));
        QVERIFY2(saveIt(second), "saved");
        QCOMPARE(hiddenIn(second.path), QString());
        // and the same window, that saved, clears it as well
        QVERIFY(filterWith(e, e.win.w.session()->filterCleared(0)));
        QVERIFY2(saveIt(e), "saved");
        QCOMPARE(hiddenIn(e.path), QString());
    }

    void textIsPutInOrderByAFilterAsASortDoesIt()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Head", "A2=apple", "A3=Banana", "A4=cherry", "A5=\xc3\x84pfel", "A6=zebra"}})));
        crunch::EditSession *s = e.win.w.session();
        // the order a sort puts the texts in
        QVERIFY(s->sortRange(0, rangeOf(QStringLiteral("A2:A6")), byColumnSpec()).ok);
        QStringList sorted;
        for (int r = 2; r <= 6; ++r) sorted << s->displayText(0, quint32(r - 1), 0);
        QCOMPARE(sorted, (QStringList{"\xc3\x84pfel", "apple", "Banana", "cherry", "zebra"}));        // (the letter with the dots is an "A" first, and "Apfel" comes before "apple")
        pressUndo(&e.win.w);
        // is the order "greater than" goes by: the "A" with the two dots over it is not after "B"
        AutoFilter f = range(QStringLiteral("A1:A6"));
        FilterColumn c = custom(FilterColumn::Op::Greater, QStringLiteral("Banana"));
        c.column = 0;
        f.columns.append(c);
        QVERIFY(filterWith(e, f));
        QCOMPARE(shownRows(e, 2, 6), QStringLiteral("4 6"));
    }

    void theFilterFollowsRowsAndColumnsThatAreInsertedAndDeleted()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QVERIFY(s->insertRows(0, 0, 2).ok);
        const AutoFilter moved = s->calculation()->autoFilterOf(0);
        QCOMPARE(rangeName(moved.ref), QStringLiteral("A3:D11"));
        QCOMPARE(moved.columns.size(), 1);
        pressUndo(&e.win.w);
        QCOMPARE(rangeName(s->calculation()->autoFilterOf(0).ref), QStringLiteral("A1:D9"));
        // a column inserted inside the range: the condition goes with its column
        QVERIFY(s->insertColumns(0, 1, 1).ok);
        AutoFilter f = s->calculation()->autoFilterOf(0);
        QCOMPARE(rangeName(f.ref), QStringLiteral("A1:E9"));
        QCOMPARE(f.columns[0].column, quint32(2));
        pressUndo(&e.win.w);
        // a column deleted before it
        QVERIFY(s->deleteColumns(0, 0, 1).ok);
        f = s->calculation()->autoFilterOf(0);
        QCOMPARE(rangeName(f.ref), QStringLiteral("A1:C9"));
        QCOMPARE(f.columns[0].column, quint32(0));
        pressUndo(&e.win.w);
        // the column the condition is for is deleted: the condition is gone
        QVERIFY(s->deleteColumns(0, 1, 1).ok);
        f = s->calculation()->autoFilterOf(0);
        QVERIFY(f.columns.isEmpty());
        pressUndo(&e.win.w);
        QCOMPARE(s->calculation()->autoFilterOf(0).columns.size(), 1);
        // the rows are deleted: the filter goes
        QVERIFY(s->deleteRows(0, 0, 9).ok);
        QVERIFY(!s->calculation()->autoFilterOf(0).valid());
        pressUndo(&e.win.w);
        QVERIFY(s->calculation()->autoFilterOf(0).valid());
    }

    void aSavedFileHoldsTheConditionsAndTheRowsTheFilterHides()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        crunch::EditSession::SizeChange hide;
        hide.setHidden = true;
        hide.hidden = true;
        QVERIFY(s->resizeRows(0, 4, 4, hide, QStringLiteral("Hide")).ok);                 // row 5 by hand
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 6 7 9").replace(QLatin1String("6 "), QString()));
        QVERIFY2(saveIt(e), "saved");
        keepFile(e.path, QStringLiteral("filtered-values.xlsx"));
        QByteArray part;
        jp::office::sheet::Sheet saved = savedSheet(e.path, &part);
        QVERIFY(saved.autoFilter.valid());
        QCOMPARE(rangeName(saved.autoFilter.ref), QStringLiteral("A1:D9"));
        QCOMPARE(saved.autoFilter.columns.size(), 1);
        QCOMPARE(int(saved.autoFilter.columns[0].kind), int(FilterColumn::Kind::Custom));
        QCOMPARE(saved.autoFilter.columns[0].column, quint32(1));
        QVERIFY(part.indexOf("</sheetData>") < part.indexOf("<autoFilter"));
        QVERIFY(part.contains("filterMode=\"1\""));
        {
            // other programs keep the filter's range as a hidden name too
            jp::office::Package pk;
            QVERIFY(pk.readLazyFile(e.path));
            const QByteArray workbook = pk.part(pk.mainPart());
            QVERIFY2(workbook.contains("<definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"0\" hidden=\"1\">'Sheet1'!$A$1:$D$9</definedName>"), workbook.constData());
        }
        // the rows are hidden in the file, and the file read again tells the filter's from the hand's
        QString hidden;
        for (const jp::office::sheet::RowSpec &r : saved.rowSpecs)
            if (r.hidden) hidden += QStringLiteral("%1%2 ").arg(r.row + 1).arg(r.filtered ? QLatin1String("f") : QLatin1String("h"));
        QCOMPARE(hidden.trimmed(), QStringLiteral("2f 4f 5f 6f 8f"));                // (row 5 was hidden by hand too: the file cannot tell)
        // opened again, the window has the same filter and the same rows
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QVERIFY(second.w.session()->calculation()->autoFilterOf(0) == s->calculation()->autoFilterOf(0));
        QCOMPARE(second.w.view()->sheet().layout().rows.size(1), 0);            // (row 2 is not shown)
        // turned off and saved again: nothing of the filter is left in the file, and the rows are shown (but the one hidden by hand)
        QVERIFY(filterWith(e, AutoFilter()));
        QVERIFY2(saveIt(e), "saved again");
        saved = savedSheet(e.path, &part);
        QVERIFY(!saved.autoFilter.valid());
        QVERIFY(!part.contains("autoFilter"));
        QVERIFY(!part.contains("filterMode"));
        {
            jp::office::Package pk;
            QVERIFY(pk.readLazyFile(e.path));
            QVERIFY(!pk.part(pk.mainPart()).contains("_FilterDatabase"));
        }
        hidden.clear();
        for (const jp::office::sheet::RowSpec &r : saved.rowSpecs)
            if (r.hidden) hidden += QString::number(r.row + 1) + QLatin1Char(' ');
        QCOMPARE(hidden.trimmed(), QStringLiteral("5"));
    }

    // A list that is filtered: a paste, a fill, and a copy of it touch the rows that show and leave the rows the filter hides as they are.
    void aPasteIntoAFilteredListLandsOnTheRowsThatShow()
    {
        EditWindow e;
        QStringList cells = fruit();
        cells << "J1=x" << "J2=y" << "J3=z";
        QVERIFY(e.open(bookOfSheets({cells})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        const crunch::ClipData three = s->copyCells(0, rangeOf(QStringLiteral("J1:J3")), false);
        const crunch::ClipData one = s->copyCells(0, rangeOf(QStringLiteral("J1")), false);
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));
        // three cells go to the next three rows that show
        const int before = e.win.w.undoStack()->count();
        QVERIFY(s->paste(0, rangeOf(QStringLiteral("L3")), three, crunch::EditSession::PasteOptions()).ok);
        QCOMPARE(shown(e, QStringLiteral("L2:L9")), QStringLiteral("|x||||y||z"));
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        e.win.w.undoStack()->undo();
        QCOMPARE(shown(e, QStringLiteral("L1:L9")), QString(8, QLatin1Char('|')));
        // one cell into a selection that has hidden rows in it: only the rows that show take it
        QVERIFY(s->paste(0, rangeOf(QStringLiteral("L3:L9")), one, crunch::EditSession::PasteOptions()).ok);
        QCOMPARE(shown(e, QStringLiteral("L2:L9")), QStringLiteral("|x||||x||x"));
        // a paste of text from another program goes the same way
        QVector<QStringList> table;
        table << QStringList{QStringLiteral("p")} << QStringList{QStringLiteral("q")};
        QVERIFY(s->pasteText(0, rangeOf(QStringLiteral("N3")), table, crunch::EditSession::PasteOptions()).ok);
        QCOMPARE(shown(e, QStringLiteral("N2:N9")), QStringLiteral("|p||||q||"));
    }

    // Copied cells put between others in a filtered list: a paste passes over the rows the filter hides, so the room made for it holds them too and ends at the block's last row. Nothing outside
    // the room is changed, and nothing the room shifted is written over.
    void insertingCopiedCellsIntoAFilteredListMakesRoomForWhatIsPasted()
    {
        EditWindow e;
        QStringList cells = fruit();
        cells << "J1=x" << "J2=y" << "J3=z";
        for (int r = 3; r <= 10; ++r) cells << QStringLiteral("L%1=c%1").arg(r);
        QVERIFY(e.open(bookOfSheets({cells})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        const crunch::ClipData three = s->copyCells(0, rangeOf(QStringLiteral("J1:J3")), false);
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));
        const int before = e.win.w.undoStack()->count();
        // down, at row 3: the block goes into rows 3, 7, and 9, and the room is rows 3 to 9 (seven rows), so what was in L3:L10 moves seven rows down
        QVERIFY(s->insertCellsPasting(0, 2, 11, three, true, crunch::EditSession::PasteOptions()).ok);
        QCOMPARE(shown(e, QStringLiteral("L3:L17")), QStringLiteral("x||||y||z|c3|c4|c5|c6|c7|c8|c9|c10"));
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        e.win.w.undoStack()->undo();
        QCOMPARE(shown(e, QStringLiteral("L3:L17")), QStringLiteral("c3|c4|c5|c6|c7|c8|c9|c10|||||||"));
        // to the right, from K: the room is K3:K9, and what was in L3:L9 moves one column right; L10 is outside the room and stays
        QVERIFY(s->insertCellsPasting(0, 2, 10, three, false, crunch::EditSession::PasteOptions()).ok);
        QCOMPARE(shown(e, QStringLiteral("K3:K9")), QStringLiteral("x||||y||z"));
        QCOMPARE(shown(e, QStringLiteral("L3:L10")), QStringLiteral("|||||||c10"));
        QCOMPARE(shown(e, QStringLiteral("M3:M9")), QStringLiteral("c3|c4|c5|c6|c7|c8|c9"));
    }

    void aFillOfAFilteredListGoesOnlyIntoTheRowsThatShow()
    {
        EditWindow e;
        QStringList cells = fruit();
        cells << "J1=item1";
        for (int r = 1; r <= 9; ++r) cells << QStringLiteral("L%1=%1").arg(r);
        QVERIFY(e.open(bookOfSheets({cells})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        const int before = e.win.w.undoStack()->count();
        QVERIFY(s->fill(0, rangeOf(QStringLiteral("J1")), crunch::EditSession::FillDirection::Down, 8).ok);
        QCOMPARE(shown(e, QStringLiteral("J1:J9")), QStringLiteral("item1||item2||||item3||item4"));   // (the series goes on from row to row that shows)
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        // to the right, the rows that show are filled and the rows that do not are not
        QVERIFY(s->fill(0, rangeOf(QStringLiteral("L1:L9")), crunch::EditSession::FillDirection::Right, 1).ok);
        QCOMPARE(shown(e, QStringLiteral("M1:M9")), QStringLiteral("1||3||||7||9"));
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QCOMPARE(shown(e, QStringLiteral("J2:J9")), QString(7, QLatin1Char('|')));
    }

    void copyingAFilteredListCopiesOnlyTheRowsThatShow()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        crunch::EditSession *s = e.win.w.session();
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        const crunch::ClipData clip = s->copyCells(0, rangeOf(QStringLiteral("A1:B9")), false);
        QCOMPARE(int(clip.rows), 4);                                                      // (the header and the three that show)
        QVERIFY(filterWith(e, AutoFilter()));
        QVERIFY(s->paste(0, rangeOf(QStringLiteral("F1")), clip, crunch::EditSession::PasteOptions()).ok);
        QCOMPARE(shown(e, QStringLiteral("F1:G4")), QStringLiteral("Name|Qty|banana|12|date|20|fig|15"));
        // a copy that is formulas keeps what they read: the rows that were left out do not move the ones that are copied
        EditWindow f;
        QVERIFY(f.open(bookOfSheets({{"A1=h", "B1=h", "A2=1", "B2==A2*2", "A3=2", "B3==A3*2", "A4=3", "B4==A4*2"}})));
        QVERIFY(filterWith(f, [&] {
            AutoFilter g = range(QStringLiteral("A1:B4"));
            g.columns.append(values({"3"}));
            return g;
        }()));
        const crunch::ClipData formulas = f.win.w.session()->copyCells(0, rangeOf(QStringLiteral("A1:B4")), false);
        QCOMPARE(int(formulas.rows), 2);
        QVERIFY(filterWith(f, AutoFilter()));
        QVERIFY(f.win.w.session()->paste(0, rangeOf(QStringLiteral("D1")), formulas, crunch::EditSession::PasteOptions()).ok);
        QVERIFY(f.settle());
        QCOMPARE(shown(f, QStringLiteral("D1:E2")), QStringLiteral("h|h|3|6"));
        // and the copy that the window makes goes the same way, as text and as cells
        QVERIFY(filterWith(e, [&] {
            AutoFilter g = range();
            g.columns.append(custom(Op::Greater, QStringLiteral("10")));
            g.columns.last().column = 1;
            return g;
        }()));
        copyRange(e, QStringLiteral("A1:B9"));
        QVERIFY(filterWith(e, AutoFilter()));
        paste(e, QStringLiteral("H1"));
        QCOMPARE(shown(e, QStringLiteral("H1:I5")), QStringLiteral("Name|Qty|banana|12|date|20|fig|15||"));
    }

    void selectVisibleCellsIsOnAltSemicolonAndSkipsTheRowsAFilterHides()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QAction *visible = e.win.w.act(QStringLiteral("find.selectVisible"));
        QVERIFY(visible);
        QCOMPARE(visible->shortcut().toString(QKeySequence::PortableText), QStringLiteral("Alt+;"));
        e.view()->selectRange(0, 0, 8, 3);
        visible->trigger();
        QCOMPARE(e.view()->rangeName(), QStringLiteral("A1:D1"));
        QCOMPARE(int(e.view()->marks().size()), 3);                                       // (the other three runs of rows are tinted)
    }

    // The status bar says how many of the rows of a filter show, while the filter has a condition.
    void theStatusBarCountsTheRecordsAFilterLetsThrough()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        CrunchWindow &w = e.win.w;
        QLabel *count = w.findChild<QLabel *>(QStringLiteral("filterCount"));
        QVERIFY(count);
        QVERIFY(!count->isVisible() && count->text().isEmpty());
        using Op = FilterColumn::Op;
        QVERIFY(filterWith(e, with(e, 1, custom(Op::Greater, QStringLiteral("10")))));
        QCOMPARE(count->text(), QStringLiteral("3 of 8 records found"));
        QVERIFY(!count->isHidden());
        // a filter with no condition (only buttons) says nothing; Undo and Redo move the count with the filter
        w.undoStack()->undo();
        QVERIFY(count->text().isEmpty() && count->isHidden());
        w.undoStack()->redo();
        QCOMPARE(count->text(), QStringLiteral("3 of 8 records found"));
        QVERIFY(filterWith(e, with(e, 0, values({"banana", "fig", "egg"}))));
        QCOMPARE(count->text(), QStringLiteral("2 of 8 records found"));
        w.act(QStringLiteral("filter.clear"))->trigger();
        QTRY_VERIFY(count->isHidden());
        QVERIFY(count->text().isEmpty());
    }

    // The sort a person made inside a filter's range is kept with the filter (one step with the sort), saved in the file, read back, and made again by Reapply, and the Sort dialog starts with it.
    void theSortOfAFilterIsSavedInTheFileAndReappliedAndOffersItself()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(filterWith(e, range()));
        QVERIFY(!s->savedSort(0).valid);
        jp::crunch::SortSpec spec = byColumnSpec();
        spec.levels[0].key = 1;
        spec.levels[0].descending = true;
        spec.hasHeader = true;
        const int before = e.win.w.undoStack()->count();
        QVERIFY(s->sortRange(0, rangeOf(QStringLiteral("A1:D9")), spec).ok);
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        QCOMPARE(shown(e, QStringLiteral("B2:B4")), QStringLiteral("20|15|12"));
        {
            const crunch::EditSession::SavedSort saved = s->savedSort(0);
            QVERIFY(saved.valid);
            QCOMPARE(rangeName(saved.range), QStringLiteral("A1:D9"));
            QVERIFY(saved.spec.hasHeader);
            QCOMPARE(saved.spec.levels.size(), 1);
            QCOMPARE(saved.spec.levels[0].key, 1);
            QVERIFY(saved.spec.levels[0].descending);
        }
        QVERIFY2(saveIt(e), "saved");
        keepFile(e.path, QStringLiteral("filter-sortstate.xlsx"));
        QByteArray part;
        const jp::office::sheet::Sheet saved = savedSheet(e.path, &part);
        QVERIFY(saved.autoFilter.sortState.contains(QLatin1String("<sortState ref=\"A2:D9\"")));
        QVERIFY2(saved.autoFilter.sortState.contains(QLatin1String("<sortCondition ref=\"B2:B9\" descending=\"1\"/>")), qPrintable(saved.autoFilter.sortState));
        QVERIFY(part.indexOf("<autoFilter") < part.indexOf("<sortState"));
        // opened again, the filter has the sort, and Reapply puts a row that no longer fits where it goes
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        CrunchWindow &w = second.w;
        {
            const crunch::EditSession::SavedSort again = w.session()->savedSort(0);
            QVERIFY(again.valid);
            QCOMPARE(rangeName(again.range), QStringLiteral("A1:D9"));
            QVERIFY(again.spec.hasHeader);
            QCOMPARE(again.spec.levels[0].key, 1);
            QVERIFY(again.spec.levels[0].descending);
        }
        QVERIFY(w.session()->type(0, 8, 1, QStringLiteral("100")).ok);   // (B9: the last row now has the most)
        w.act(QStringLiteral("filter.reapply"))->trigger();
        QTRY_VERIFY(!w.isFiltering());
        QTRY_COMPARE(w.session()->displayText(0, 1, 1), QStringLiteral("100"));
        QCOMPARE(w.session()->displayText(0, 2, 1), QStringLiteral("20"));
        // the Sort dialog starts with the levels the filter keeps
        jp::crunch::SortSpec asked;
        w.setSortAsker([&asked](const jp::office::sheet::CellRange &, jp::crunch::SortSpec *given) {
            asked = *given;
            return false;
        });
        second.w.view()->selectCell(1, 0);
        w.act(QStringLiteral("sort.custom"))->trigger();
        QCOMPARE(asked.levels.size(), 1);
        QCOMPARE(asked.levels[0].key, 1);
        QVERIFY(asked.levels[0].descending);
        // Undo takes the sort and what the filter keeps of it away together
        e.win.w.undoStack()->undo();
        QVERIFY(!s->savedSort(0).valid);
        QCOMPARE(shown(e, QStringLiteral("B2:B4")), QStringLiteral("5|12|7"));
        e.win.w.undoStack()->redo();
        QVERIFY(s->savedSort(0).valid);
    }

    // The choice "Numbers in text count by value" is kept for the kept sort as long as the window lives: Reapply sorts that way, and a later plain sort takes the note for the file away.
    void reapplyKeepsTheNaturalChoiceOfTheSortOfAFilter()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=Item 10", "B2=1", "A3=Item 2", "B3=2", "A4=Item 1", "B4=3"}})));
        CrunchWindow &w = e.win.w;
        QVERIFY(filterWith(e, range(QStringLiteral("A1:B4"))));
        auto sortAs = [&](bool natural) {
            jp::crunch::SortSpec spec = byColumnSpec();
            spec.hasHeader = true;
            spec.natural = natural;
            QSignalSpy sorted(&w, &CrunchWindow::sortFinished);
            QVERIFY(w.sortRange(rangeOf(QStringLiteral("A1:B4")), spec));
            QTRY_COMPARE(sorted.count(), 1);
        };
        sortAs(true);
        QCOMPARE(shown(e, QStringLiteral("A2:A4")), QStringLiteral("Item 1|Item 2|Item 10"));
        QVERIFY(w.keepsNaturalSort());
        QVERIFY(w.session()->type(0, 1, 0, QStringLiteral("Item 100")).ok);
        QSignalSpy sorted(&w, &CrunchWindow::sortFinished);
        w.act(QStringLiteral("filter.reapply"))->trigger();
        QTRY_COMPARE(sorted.count(), 1);
        QCOMPARE(shown(e, QStringLiteral("A2:A4")), QStringLiteral("Item 2|Item 10|Item 100"));
        QVERIFY(w.keepsNaturalSort());   // (Reapply did not lose it)
        sortAs(false);
        QVERIFY(!w.keepsNaturalSort());
    }

    // A filter by icon: the session cannot see the icons (the window says them), the drop-down lists them with Keep a Color, and the rows with the icon chosen are what shows.
    void aFilterByIconShowsOnlyTheRowsWithThatIcon()
    {
        EditWindow e;
        e.win.w.setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        const QString icons = QStringLiteral("<conditionalFormatting sqref=\"B2:B6\"><cfRule type=\"iconSet\" priority=\"1\"><iconSet iconSet=\"3Arrows\"><cfvo type=\"percent\" val=\"0\"/>"
                                             "<cfvo type=\"num\" val=\"3\"/><cfvo type=\"num\" val=\"5\"/></iconSet></cfRule></conditionalFormatting>");
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=e", "B2=5", "A3=a", "B3=1", "A4=c", "B4=3", "A5=b", "B5=2", "A6=d", "B6=4", "A7=f", "B7=text"}}, {{0, icons}})));
        CrunchWindow &w = e.win.w;
        // the session alone does not know the icons: it says so and changes nothing
        FilterColumn low;
        low.kind = FilterColumn::Kind::Icon;
        low.iconSet = QStringLiteral("3Arrows");
        low.iconId = 0;
        AutoFilter f = range(QStringLiteral("A1:B7"));
        low.column = 1;
        f.columns.append(low);
        QVERIFY(!w.session()->setFilter(0, f, QStringLiteral("Filtering")).ok);
        QCOMPARE(w.undoStack()->count(), 0);
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 1);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QMenu *keep = popup->findChild<QMenu *>(QStringLiteral("filterColors"));
        QVERIFY(keep->isEnabled());
        QStringList names;
        QAction *lowest = nullptr, *none = nullptr;
        for (QAction *a : keep->actions()) {
            names << a->text();
            if (a->text() == QLatin1String("Red down arrow")) lowest = a;
            if (a->text() == QLatin1String("No icon")) none = a;
        }
        QVERIFY2(lowest && none, qPrintable(names.join(QLatin1Char('|'))));
        lowest->trigger();
        QTRY_VERIFY(w.session()->calculation()->autoFilterOf(0).active());
        QCOMPARE(shownRows(e, 2, 7), QStringLiteral("3 5"));
        const FilterColumn made = w.session()->calculation()->autoFilterOf(0).columns[0];
        QCOMPARE(int(made.kind), int(FilterColumn::Kind::Icon));
        QCOMPARE(made.iconSet, QStringLiteral("3Arrows"));
        QCOMPARE(made.iconId, 0);
        QCOMPARE(w.undoStack()->count(), 2);                                                 // (the buttons, and the filter)
        QVERIFY(w.iconSourcesMade() > 0);
        // saved as the standard iconFilter, and read back
        QVERIFY2(saveIt(e), "saved");
        QByteArray part;
        const jp::office::sheet::Sheet back = savedSheet(e.path, &part);
        QVERIFY2(part.contains("<iconFilter iconSet=\"3Arrows\" iconId=\"0\"/>"), part.constData());
        QCOMPARE(int(back.autoFilter.columns[0].kind), int(FilterColumn::Kind::Icon));
        QCOMPARE(back.autoFilter.columns[0].iconId, 0);
        // the cells with no icon
        w.showFilterPopup(0, 1);
        popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        for (QAction *a : popup->findChild<QMenu *>(QStringLiteral("filterColors"))->actions())
            if (a->text() == QLatin1String("No icon")) a->trigger();
        QTRY_COMPARE(shownRows(e, 2, 7), QStringLiteral("7"));
        // Undo brings the rows back
        w.undoStack()->undo();
        QCOMPARE(shownRows(e, 2, 7), QStringLiteral("3 5"));
    }

    // Every icon of every set has a plain name by color and shape, different from the others in its set; the lists keep one order (the sets' own, then the lowest icon first), and both menus
    // show the same names, each with its picture.
    void theIconsHavePlainNamesAndOneOrderInBothMenus()
    {
        for (const QString &set : jp::grid::iconSetNames()) {
            QStringList seen;
            for (int i = 0; i < jp::grid::iconSetCount(set); ++i) {
                const QString name = jp::crunch::iconLabel(set + QLatin1Char(':') + QString::number(i));
                QVERIFY2(!name.isEmpty() && !name.contains(QLatin1String("icon ")), qPrintable(set + QLatin1Char(' ') + name));
                QVERIFY2(!seen.contains(name), qPrintable(set + QStringLiteral(" repeats ") + name));
                seen << name;
                QVERIFY(!jp::grid::iconSetPixmap(set, i, 16).isNull());
            }
        }
        QCOMPARE(jp::crunch::iconLabel(QStringLiteral("3Arrows:0")), QStringLiteral("Red down arrow"));
        QCOMPARE(jp::crunch::iconLabel(QStringLiteral("3Arrows:1")), QStringLiteral("Yellow sideways arrow"));
        QCOMPARE(jp::crunch::iconLabel(QStringLiteral("3Arrows:2")), QStringLiteral("Green up arrow"));
        QCOMPARE(jp::crunch::iconLabel(QStringLiteral("3TrafficLights1:2")), QStringLiteral("Green circle"));
        QCOMPARE(jp::crunch::iconLabel(QStringLiteral("5Arrows:1")), QStringLiteral("Yellow angled down arrow"));
        QCOMPARE(jp::crunch::iconLabel(QStringLiteral("3Flags:0")), QStringLiteral("Red flag"));
        QCOMPARE(jp::crunch::iconLabel(QString()), QStringLiteral("No icon"));
        QCOMPARE(jp::crunch::sortedIconKeys({QStringLiteral("3Flags:1"), QStringLiteral("3Arrows:2"), QStringLiteral("3Arrows:0"), QStringLiteral("3Flags:0")}),
                 (QStringList{QStringLiteral("3Arrows:0"), QStringLiteral("3Arrows:2"), QStringLiteral("3Flags:0"), QStringLiteral("3Flags:1")}));
        EditWindow e;
        const QString icons = QStringLiteral("<conditionalFormatting sqref=\"B2:B6\"><cfRule type=\"iconSet\" priority=\"1\"><iconSet iconSet=\"3Arrows\"><cfvo type=\"percent\" val=\"0\"/>"
                                             "<cfvo type=\"num\" val=\"3\"/><cfvo type=\"num\" val=\"5\"/></iconSet></cfRule></conditionalFormatting>");
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=e", "B2=5", "A3=a", "B3=1", "A4=c", "B4=3", "A5=b", "B5=2", "A6=d", "B6=4", "A7=f", "B7=text"}}, {{0, icons}})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 1);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QStringList keep, sort;
        for (const char *menuName : {"filterColors", "filterSortColors"}) {
            QStringList &into = menuName[6] == 'C' ? keep : sort;
            for (QAction *a : popup->findChild<QMenu *>(QString::fromLatin1(menuName))->actions()) {
                if (!a->isEnabled() || a->isSeparator()) continue;
                into << a->text();
                if (a->text() != QLatin1String("No icon")) QVERIFY2(!a->icon().isNull(), qPrintable(a->text()));
            }
        }
        QCOMPARE(keep, (QStringList{QStringLiteral("Red down arrow"), QStringLiteral("Yellow sideways arrow"), QStringLiteral("Green up arrow"), QStringLiteral("No icon")}));
        QCOMPARE(sort, keep);
    }

    // A picture of the drop-down with the icons listed under Keep a Color (set JC_SHOT_DIR).
    void aPictureOfTheIconFilter()
    {
        const QString dir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (dir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the picture");
        QDir().mkpath(dir);
        EditWindow e;
        const QString icons = QStringLiteral("<conditionalFormatting sqref=\"B2:B6\"><cfRule type=\"iconSet\" priority=\"1\"><iconSet iconSet=\"3Arrows\"><cfvo type=\"percent\" val=\"0\"/>"
                                             "<cfvo type=\"num\" val=\"3\"/><cfvo type=\"num\" val=\"5\"/></iconSet></cfRule></conditionalFormatting>");
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=e", "B2=5", "A3=a", "B3=1", "A4=c", "B4=3", "A5=b", "B5=2", "A6=d", "B6=4", "A7=f", "B7=text"}}, {{0, icons}})));
        CrunchWindow &w = e.win.w;
        w.resize(1100, 640);
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 1);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QMenu *keep = popup->findChild<QMenu *>(QStringLiteral("filterColors"));
        const QRect where = popup->actionGeometry(keep->menuAction());
        keep->popup(popup->mapToGlobal(QPoint(popup->width() - 2, where.top())));
        QCoreApplication::processEvents();
        QPixmap shot = w.grab();
        QPainter p(&shot);
        p.drawPixmap(w.mapFromGlobal(popup->pos()), popup->grab());
        p.drawPixmap(w.mapFromGlobal(keep->pos()), keep->grab());
        p.end();
        QVERIFY(shot.save(dir + QStringLiteral("/icon-filter.png")));
    }

    // A filter that has no icon condition never asks for the cells' icons (which works out every conditional format first): not a list of values, not Clear, not Reapply; and the drop-down
    // lists every icon the column's rules can give without looking at the cells. A rule with no set name is the default set.
    void onlyAFilterByIconAsksForTheIcons()
    {
        EditWindow e;
        e.win.w.setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        const QString icons = QStringLiteral("<conditionalFormatting sqref=\"B2:B6\"><cfRule type=\"iconSet\" priority=\"1\"><iconSet><cfvo type=\"percent\" val=\"0\"/>"
                                             "<cfvo type=\"num\" val=\"3\"/><cfvo type=\"num\" val=\"5\"/></iconSet></cfRule></conditionalFormatting>");
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=e", "B2=5", "A3=a", "B3=1", "A4=c", "B4=3"}}, {{0, icons}})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 1);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QCOMPARE(w.iconSourcesMade(), 0);                                                    // (listing the icons, and the list of values)
        QStringList names;
        for (QAction *a : popup->findChild<QMenu *>(QStringLiteral("filterColors"))->actions())
            if (a->isEnabled() && !a->isSeparator()) names << a->text();
        QCOMPARE(names, (QStringList{QStringLiteral("Red circle"), QStringLiteral("Yellow circle"), QStringLiteral("Green circle"), QStringLiteral("No icon")}));
        popup->close();
        QVERIFY(filterWith(e, with(e, 1, values({QStringLiteral("1"), QStringLiteral("5")}))));
        QVERIFY(w.applyFilter(w.session()->filterWith(0, 1, FilterColumn()), QStringLiteral("Clearing")));
        QCOMPARE(w.iconSourcesMade(), 0);
        QCOMPARE(jp::grid::iconSetOrDefault(QString()), QStringLiteral("3TrafficLights1"));
        QCOMPARE(jp::grid::iconSetOrDefault(QStringLiteral("3Arrows")), QStringLiteral("3Arrows"));
    }

    // A filter by icon is made with the icons its plan was made with: the session lets go of the source at once, and a plan made without one is refused.
    void theSessionKeepsNoIconSourceAfterAPlan()
    {
        EditWindow e;
        const QString icons = QStringLiteral("<conditionalFormatting sqref=\"B2:B3\"><cfRule type=\"iconSet\" priority=\"1\"><iconSet iconSet=\"3Arrows\"><cfvo type=\"percent\" val=\"0\"/>"
                                             "<cfvo type=\"num\" val=\"3\"/><cfvo type=\"num\" val=\"5\"/></iconSet></cfRule></conditionalFormatting>");
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=e", "B2=5", "A3=a", "B3=1"}}, {{0, icons}})));
        FilterColumn top;
        top.kind = FilterColumn::Kind::Icon;
        top.iconSet = QStringLiteral("3Arrows");
        top.iconId = 2;
        top.column = 1;
        AutoFilter f = range(QStringLiteral("A1:B3"));
        f.columns.append(top);
        crunch::EditSession *s = e.win.w.session();
        s->setIconSource([](int, quint32 row, quint32) { return row == 1 ? QStringLiteral("3Arrows:2") : QStringLiteral("3Arrows:0"); });
        QString why;
        const auto plan = s->planFilter(0, f, &why);
        QVERIFY(plan);
        s->setIconSource({});
        QVERIFY(s->prepareFilter(*plan, 0));
        QVERIFY(s->applyFilter(*plan, QStringLiteral("Filtering")).ok);
        QCOMPARE(shownRows(e, 2, 3), QStringLiteral("2"));
        QVERIFY(!s->planFilter(0, f, &why));
    }

    // A file's filter by icon is read from a sheet and kept when the sheet is saved again.
    void aFileWithAFilterByIconKeepsIt()
    {
        EditWindow e;
        const QString icons = QStringLiteral("<conditionalFormatting sqref=\"B2:B6\"><cfRule type=\"iconSet\" priority=\"1\"><iconSet iconSet=\"3Arrows\"><cfvo type=\"percent\" val=\"0\"/>"
                                             "<cfvo type=\"num\" val=\"3\"/><cfvo type=\"num\" val=\"5\"/></iconSet></cfRule></conditionalFormatting>");
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=e", "B2=5", "A3=a", "B3=1"}}, {{0, icons}})));
        FilterColumn top;
        top.kind = FilterColumn::Kind::Icon;
        top.iconSet = QStringLiteral("3Arrows");
        top.iconId = 2;
        e.win.w.session()->setIconSource([](int, quint32 row, quint32) { return row == 1 ? QStringLiteral("3Arrows:2") : QStringLiteral("3Arrows:0"); });
        AutoFilter f = range(QStringLiteral("A1:B3"));
        top.column = 1;
        f.columns.append(top);
        QVERIFY(filterWith(e, f));
        QVERIFY2(saveIt(e), "saved");
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const AutoFilter again = second.w.session()->calculation()->autoFilterOf(0);
        QCOMPARE(int(again.columns[0].kind), int(FilterColumn::Kind::Icon));
        QCOMPARE(again.columns[0].iconSet, QStringLiteral("3Arrows"));
        QCOMPARE(again.columns[0].iconId, 2);
    }

    // The drop-down's Sort by a Color also lists the icons of conditional formats in the column, and sorts by the one that is chosen.
    void theDropDownSortsByTheIconsOfConditionalFormats()
    {
        EditWindow e;
        const QString icons = QStringLiteral("<conditionalFormatting sqref=\"B2:B6\"><cfRule type=\"iconSet\" priority=\"1\"><iconSet iconSet=\"3Arrows\"><cfvo type=\"percent\" val=\"0\"/>"
                                             "<cfvo type=\"num\" val=\"3\"/><cfvo type=\"num\" val=\"5\"/></iconSet></cfRule></conditionalFormatting>");
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=e", "B2=5", "A3=a", "B3=1", "A4=c", "B4=3", "A5=b", "B5=2", "A6=d", "B6=4"}}, {{0, icons}})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 1);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QMenu *sortColors = popup->findChild<QMenu *>(QStringLiteral("filterSortColors"));
        QVERIFY(sortColors->isEnabled());
        QAction *middle = nullptr;
        for (QAction *a : sortColors->actions())
            if (a->text() == QLatin1String("Yellow sideways arrow")) middle = a;
        QVERIFY(middle);
        middle->trigger();
        QTRY_VERIFY(!w.isSorting());
        QCOMPARE(shown(e, QStringLiteral("B2:B6")), QStringLiteral("3|4|5|1|2"));
        QCOMPARE(w.undoStack()->count(), 2);                                                 // (the filter's buttons, and the sort)
        // the sort is the filter's: saved with it
        const crunch::EditSession::SavedSort saved = w.session()->savedSort(0);
        QVERIFY(saved.valid);
        QCOMPARE(int(saved.spec.levels[0].by), int(jp::crunch::SortLevel::By::Icon));
        QCOMPARE(saved.spec.levels[0].icon, QStringLiteral("3Arrows:1"));
        QVERIFY2(saveIt(e), "saved");
        const jp::office::sheet::Sheet back = savedSheet(e.path);
        QVERIFY2(back.autoFilter.sortState.contains(QLatin1String("sortBy=\"icon\" iconSet=\"3Arrows\" iconId=\"1\"")), qPrintable(back.autoFilter.sortState));
        // the Sort dialog's icon levels and a cell color are kept in the file too
        jp::crunch::SortSpec spec;
        jp::crunch::SortLevel level;
        level.key = 1;
        level.by = jp::crunch::SortLevel::By::CellColor;
        level.color = jp::office::sheet::ColorSpec::fromRgb(0xFF0000);
        level.onTop = false;
        spec.levels.append(level);
        spec.hasHeader = true;
        QVERIFY(w.sortRange(rangeOf(QStringLiteral("A1:B6")), spec));
        QVERIFY2(saveIt(e), "saved again");
        QByteArray part, styles;
        const jp::office::sheet::Sheet second = savedSheet(e.path, &part, &styles);
        QVERIFY2(second.autoFilter.sortState.contains(QLatin1String("sortBy=\"cellColor\"")), qPrintable(second.autoFilter.sortState));
        QVERIFY(second.autoFilter.sortState.contains(QLatin1String("descending=\"1\"")));
        QVERIFY(styles.contains("FFFF0000"));
        Window third;
        QVERIFY(third.open(e.copyOfFile()));
        const crunch::EditSession::SavedSort again = third.w.session()->savedSort(0);
        QVERIFY(again.valid);
        QCOMPARE(int(again.spec.levels[0].by), int(jp::crunch::SortLevel::By::CellColor));
        QCOMPARE(again.spec.levels[0].color.rgb, quint32(0xFF0000));
        QVERIFY(!again.spec.levels[0].onTop);
    }

    void aFilterByColorIsSavedWithTheColorsFormat()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        FilterColumn red;
        red.kind = FilterColumn::Kind::Color;
        red.color = jp::office::sheet::ColorSpec::fromRgb(0xFF0000);
        QVERIFY(filterWith(e, with(e, 3, red)));
        QVERIFY2(saveIt(e), "saved");
        keepFile(e.path, QStringLiteral("filtered-color.xlsx"));
        QByteArray part, styles;
        const jp::office::sheet::Sheet saved = savedSheet(e.path, &part, &styles);
        QVERIFY(saved.autoFilter.valid());
        QCOMPARE(saved.autoFilter.columns.size(), 1);
        const FilterColumn &c = saved.autoFilter.columns[0];
        QCOMPARE(int(c.kind), int(FilterColumn::Kind::Color));
        QVERIFY(c.dxf >= 0);
        QVERIFY(!c.fontColor);
        QVERIFY2(styles.contains("<dxfs count=\"1\">"), styles.constData());
        QVERIFY(styles.contains("FFFF0000"));
        // read again, the condition's color is the one its format has
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const FilterColumn &again = second.w.session()->calculation()->autoFilterOf(0).columns[0];
        QCOMPARE(second.w.session()->colorOfCondition(again).rgb, quint32(0xFF0000));
        QCOMPARE(second.w.session()->colorOfCondition(again).kind, jp::office::sheet::ColorSpec::Kind::Rgb);
        // saved again with no change to the filter: the same format is used, none is added
        FilterColumn font;
        font.kind = FilterColumn::Kind::Color;
        font.fontColor = true;
        font.color = jp::office::sheet::ColorSpec::fromRgb(0x0000FF);
        QVERIFY(filterWith(e, e.win.w.session()->filterWith(0, 3, font)));
        QVERIFY2(saveIt(e), "saved again");
        savedSheet(e.path, &part, &styles);
        QVERIFY(styles.contains("<dxfs count=\"2\">"));
        QVERIFY(part.contains("cellColor=\"0\""));
    }

    // ---- the window
    void filterTurnsTheButtonsOnOverTheBlockAndOffAgain()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit(), {"A1=other"}})));
        CrunchWindow &w = e.win.w;
        QVERIFY(w.act(QStringLiteral("filter.toggle"))->isEnabled());
        QVERIFY(!w.act(QStringLiteral("filter.toggle"))->isChecked());
        QCOMPARE(int(e.view()->headerButtonCount()), 0);
        e.select(QStringLiteral("B4"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        const AutoFilter f = w.session()->calculation()->autoFilterOf(0);
        QVERIFY(f.valid());
        QCOMPARE(rangeName(f.ref), QStringLiteral("A1:D9"));
        QCOMPARE(int(e.view()->headerButtonCount()), 4);
        QVERIFY(w.act(QStringLiteral("filter.toggle"))->isChecked());
        QVERIFY(!e.view()->headerButtonRect(0, 1).isEmpty());
        // another sheet has none
        w.setActiveSheet(1);
        QCOMPARE(int(e.view()->headerButtonCount()), 0);
        QVERIFY(!w.act(QStringLiteral("filter.toggle"))->isChecked());
        w.setActiveSheet(0);
        QCOMPARE(int(e.view()->headerButtonCount()), 4);
        // off
        w.act(QStringLiteral("filter.toggle"))->trigger();
        QVERIFY(!w.session()->calculation()->autoFilterOf(0).valid());
        QCOMPARE(int(e.view()->headerButtonCount()), 0);
        pressUndo(&w);
        QCOMPARE(int(e.view()->headerButtonCount()), 4);
        // a cell with nothing around it is told so
        pressUndo(&w);
        e.win.told.clear();
        e.select(QStringLiteral("H20"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        QVERIFY(!e.win.told.isEmpty());
        QVERIFY(!w.session()->calculation()->autoFilterOf(0).valid());
        // the selected cells, when there are many
        e.view()->selectRange(0, 0, 4, 1);
        w.act(QStringLiteral("filter.toggle"))->trigger();
        QCOMPARE(rangeName(w.session()->calculation()->autoFilterOf(0).ref), QStringLiteral("A1:B5"));
        QCOMPARE(int(e.view()->headerButtonCount()), 2);
    }

    void theDropDownListsTheValuesAndOkFiltersByTheCheckedOnes()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        CrunchWindow &w = e.win.w;
        w.session()->setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        // a click on the button of column A
        const QRect button = e.view()->headerButtonRect(0, 0);
        QVERIFY(!button.isEmpty());
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, button.center());
        FilterPopup *popup = w.filterPopup();
        QVERIFY(popup);
        QTRY_VERIFY(popup->listed());
        saveShot(popup, QStringLiteral("filter-dropdown"));
        saveShot(&w, QStringLiteral("filter-window"));
        QTreeWidget *tree = popup->tree();
        QTreeWidgetItem *all = tree->topLevelItem(0);
        QCOMPARE(all->text(0), QStringLiteral("(Everything)"));
        QCOMPARE(all->childCount(), 8);                                           // seven values and the blanks
        QCOMPARE(all->child(0)->text(0), QStringLiteral("apple"));
        QCOMPARE(all->child(7)->text(0), QStringLiteral("(Empty)"));
        QCOMPARE(int(all->checkState(0)), int(Qt::Checked));
        // Everything off, then two values on
        all->setCheckState(0, Qt::Unchecked);
        QCOMPARE(int(all->child(3)->checkState(0)), int(Qt::Unchecked));
        all->child(0)->setCheckState(0, Qt::Checked);
        all->child(2)->setCheckState(0, Qt::Checked);
        QCOMPARE(int(all->checkState(0)), int(Qt::PartiallyChecked));
        popup->findChild<QPushButton *>(QStringLiteral("filterOk"))->click();
        QTRY_VERIFY(!w.isFiltering());
        QCOMPARE(shownRows(e), QStringLiteral("2 3"));                           // apple, banana
        const FilterColumn c = w.session()->calculation()->autoFilterOf(0).columns[0];
        QCOMPARE(c.values, (QStringList{"apple", "banana"}));
        QVERIFY(!c.blank);
        QCOMPARE(w.undoStack()->count(), 2);                                       // (on, and the values)
        // the button shows a filter is on it; opened again, the list has the values checked that were let through
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, e.view()->headerButtonRect(0, 0).center());
        popup = w.filterPopup();
        QVERIFY(popup);
        QTRY_VERIFY(popup->listed());
        all = popup->tree()->topLevelItem(0);
        QCOMPARE(int(all->child(0)->checkState(0)), int(Qt::Checked));
        QCOMPARE(int(all->child(1)->checkState(0)), int(Qt::Unchecked));
        QVERIFY(popup->findChild<QAction *>(QStringLiteral("filterClear"))->isEnabled());
        // Show All of the column
        popup->findChild<QAction *>(QStringLiteral("filterClear"))->trigger();
        QTRY_VERIFY(!w.isFiltering());
        QCOMPARE(shownRows(e), QStringLiteral("2 3 4 5 6 7 8 9"));
        QVERIFY(!w.session()->calculation()->autoFilterOf(0).active());
        // Cancel does nothing, and everything checked is no condition
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, e.view()->headerButtonRect(0, 0).center());
        popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        const int steps = w.undoStack()->count();
        popup->findChild<QPushButton *>(QStringLiteral("filterOk"))->click();
        QTRY_VERIFY(!w.isFiltering());
        QCOMPARE(w.undoStack()->count(), steps);
    }

    void searchingTheListChecksOnlyWhatShows()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 0);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        popup->search()->setText(QStringLiteral("APPLE"));
        QTreeWidgetItem *all = popup->tree()->topLevelItem(0);
        QCOMPARE(all->text(0), QStringLiteral("(Everything Found)"));
        int visible = 0;
        for (int i = 0; i < all->childCount(); ++i) visible += all->child(i)->isHidden() ? 0 : 1;
        QCOMPARE(visible, 2);                                                       // apple, Apple pie
        all->setCheckState(0, Qt::Unchecked);                                         // (only those two)
        QCOMPARE(int(all->child(3)->checkState(0)), int(Qt::Checked));                // cherry still is
        all->setCheckState(0, Qt::Checked);
        popup->search()->clear();
        all->setCheckState(0, Qt::Unchecked);
        all->child(1)->setCheckState(0, Qt::Checked);                                  // Apple pie only
        popup->findChild<QPushButton *>(QStringLiteral("filterOk"))->click();
        QTRY_VERIFY(!w.isFiltering());
        QCOMPARE(shownRows(e), QStringLiteral("4"));
    }

    void aColumnOfDatesIsListedByYearMonthAndDay()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 2);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QTreeWidgetItem *all = popup->tree()->topLevelItem(0);
        QCOMPARE(all->child(0)->text(0), QStringLiteral("2023"));
        QCOMPARE(all->child(1)->text(0), QStringLiteral("2024"));
        QCOMPARE(all->child(1)->childCount(), 4);                                  // January, February, March, December
        QCOMPARE(all->child(1)->child(0)->childCount(), 2);                        // the 15th and the 20th
        all->setCheckState(0, Qt::Unchecked);
        all->child(0)->setCheckState(0, Qt::Checked);                              // all of 2023
        all->child(1)->child(1)->setCheckState(0, Qt::Checked);                    // all of February 2024
        all->child(1)->child(0)->child(1)->setCheckState(0, Qt::Checked);          // and the 20th of January
        QCOMPARE(int(all->child(1)->child(0)->checkState(0)), int(Qt::PartiallyChecked));
        popup->findChild<QPushButton *>(QStringLiteral("filterOk"))->click();
        QTRY_VERIFY(!w.isFiltering());
        const FilterColumn c = w.session()->calculation()->autoFilterOf(0).columns[0];
        QCOMPARE(c.dates.size(), 3);
        QCOMPARE(int(c.dates[0].unit), int(FilterColumn::DateGroup::Unit::Year));
        QCOMPARE(int(c.dates[1].unit), int(FilterColumn::DateGroup::Unit::Day));                  // the 20th of January
        QCOMPARE(int(c.dates[2].unit), int(FilterColumn::DateGroup::Unit::Month));                // February
        QCOMPARE(c.column, quint32(2));
        QCOMPARE(shownRows(e), QStringLiteral("3 5 8 9"));
    }

    // A window that goes with its dropdown open takes the dropdown and its listing with it (the dropdown's destroyed signal reaches nothing of the window that is gone).
    void aWindowDeletedWithItsDropdownOpenTakesTheDropdownWithIt()
    {
        for (const bool listed : {false, true}) {
            auto e = std::make_unique<EditWindow>();
            QVERIFY(e->open(bookOfSheets({fruit()})));
            CrunchWindow &w = e->win.w;
            e->select(QStringLiteral("A3"));
            w.act(QStringLiteral("filter.toggle"))->trigger();
            w.showFilterPopup(0, 1);
            QPointer<FilterPopup> popup = w.filterPopup();
            QVERIFY(popup);
            if (listed) QTRY_VERIFY(popup->listed());
            e.reset();
            QVERIFY(!popup);
        }
    }

    void theFiltersByConditionAskAndPutTheConditionOnTheColumn()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        FilterAsk asked = FilterAsk::Custom;
        QString askedColumn;
        bool askedDates = true;
        w.setFilterAsker([&](FilterAsk what, const QString &column, bool dates, const FilterColumn *, FilterColumn *chosen) {
            asked = what;
            askedColumn = column;
            askedDates = dates;
            *chosen = custom(FilterColumn::Op::Greater, QStringLiteral("10"));
            return true;
        });
        w.showFilterPopup(0, 1);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QMenu *kinds = popup->findChild<QMenu *>(QStringLiteral("filterKinds"));
        QCOMPARE(kinds->title(), QStringLiteral("Number Conditions"));
        QAction *greater = nullptr;
        for (QAction *a : kinds->actions())
            if (a->text() == QStringLiteral("Above…")) greater = a;
        QVERIFY(greater);
        greater->trigger();
        QTRY_VERIFY(!w.isFiltering());
        QCOMPARE(int(asked), int(FilterAsk::Greater));
        QCOMPARE(askedColumn, QStringLiteral("Qty"));
        QVERIFY(!askedDates);
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));
        // Over the Average is a condition without a question
        w.showFilterPopup(0, 1);
        popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        for (QAction *a : popup->findChild<QMenu *>(QStringLiteral("filterKinds"))->actions())
            if (a->text() == QStringLiteral("Over the Average")) a->trigger();
        QTRY_VERIFY(!w.isFiltering());
        QCOMPARE(shownRows(e), QStringLiteral("3 7 9"));
        QCOMPARE(w.session()->calculation()->autoFilterOf(0).columns[0].dynamic, QStringLiteral("aboveAverage"));
        // a text column has text filters; a date column, date filters
        w.showFilterPopup(0, 0);
        popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QCOMPARE(popup->findChild<QMenu *>(QStringLiteral("filterKinds"))->title(), QStringLiteral("Text Conditions"));
        w.showFilterPopup(0, 2);
        popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QCOMPARE(popup->findChild<QMenu *>(QStringLiteral("filterKinds"))->title(), QStringLiteral("Date Conditions"));
        // giving the question up changes nothing
        w.setFilterAsker([](FilterAsk, const QString &, bool, const FilterColumn *, FilterColumn *) { return false; });
        const int steps = w.undoStack()->count();
        for (QAction *a : popup->findChild<QMenu *>(QStringLiteral("filterKinds"))->actions())
            if (a->text() == QStringLiteral("Your Own Condition…")) a->trigger();
        QCOMPARE(w.undoStack()->count(), steps);
    }

    void filteringAndSortingByColorAreOnTheDropDown()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 3);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QMenu *colors = popup->findChild<QMenu *>(QStringLiteral("filterColors"));
        QVERIFY(colors->isEnabled());
        QAction *red = nullptr;
        for (QAction *a : colors->actions())
            if (a->text() == QLatin1String("#FF0000")) red = a;
        QVERIFY(red);
        red->trigger();
        QTRY_VERIFY(!w.isFiltering());
        QCOMPARE(shownRows(e), QStringLiteral("2 4 7"));
        QCOMPARE(int(w.session()->calculation()->autoFilterOf(0).columns[0].kind), int(FilterColumn::Kind::Color));
        // sorting by the color puts the red ones first (of the rows that show)
        w.showFilterPopup(0, 3);
        popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QMenu *sortColors = popup->findChild<QMenu *>(QStringLiteral("filterSortColors"));
        QVERIFY(sortColors->isEnabled());
    }

    void sortingFromTheDropDownSortsTheFilteredBlockByTheColumn()
    {
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        w.showFilterPopup(0, 1);
        FilterPopup *popup = w.filterPopup();
        QTRY_VERIFY(popup->listed());
        QSignalSpy sorted(&w, &CrunchWindow::sortFinished);
        popup->findChild<QAction *>(QStringLiteral("filterSortDescending"))->trigger();
        QTRY_COMPARE(sorted.count(), 1);
        QCOMPARE(shown(e, QStringLiteral("B1:B9")), QStringLiteral("Qty|20|15|12|9|7|5|3|1"));
        QCOMPARE(shown(e, QStringLiteral("A2:A2")), QStringLiteral("date"));                  // (the names went with their numbers)
        QCOMPARE(shown(e, QStringLiteral("A1:A1")), QStringLiteral("Name"));                  // (the header stayed)
    }

    void aLargeFilterIsWorkedOutASliceAtATimeAndEscGivesItUp()
    {
        QStringList cells = {"A1=Head"};
        for (int r = 2; r <= 6000; ++r) cells << QStringLiteral("A%1=%2").arg(r).arg(r % 10);
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({cells})));
        CrunchWindow &w = e.win.w;
        w.setFixedSlices(400);                                                      // (every slice the same size: how many turns it takes is counted, not timed)
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("filter.toggle"))->trigger();
        QTRY_VERIFY(!w.isFiltering());                  // (the buttons go on over 6,000 rows a slice at a time too)
        QSignalSpy finished(&w, &CrunchWindow::filterFinished);
        AutoFilter f = w.session()->calculation()->autoFilterOf(0);
        FilterColumn c = custom(FilterColumn::Op::Equal, QStringLiteral("3"));
        c.column = 0;
        f.columns.append(c);
        QCOMPARE(rangeName(f.ref), QStringLiteral("A1:A6000"));
        QVERIFY(w.applyFilter(f, QStringLiteral("Filtering")));
        QVERIFY(w.isFiltering());
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(finished.last().first().toBool());
        QCOMPARE(w.undoStack()->count(), 2);
        // Esc before it is done changes nothing
        QVERIFY(w.applyFilter(w.session()->filterWith(0, 0, custom(FilterColumn::Op::Equal, QStringLiteral("4"))), QStringLiteral("Filtering again")));
        QVERIFY(w.isFiltering());
        QTest::keyClick(&w, Qt::Key_Escape);
        QTRY_COMPARE(finished.count(), 2);
        QVERIFY(!finished.last().first().toBool());
        QCOMPARE(w.undoStack()->count(), 2);
        QVERIFY(w.session()->calculation()->autoFilterOf(0).active());
    }

    void filterCommandsAreOnTheRibbonAndOffWithoutAWorkbook()
    {
        Window blank;
        for (const char *id : {"filter.toggle", "filter.clear", "filter.reapply"}) {
            QVERIFY2(blank.w.act(QString::fromLatin1(id)), id);
            QVERIFY2(!blank.w.act(QString::fromLatin1(id))->isEnabled(), id);
        }
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({fruit()})));
        for (const char *id : {"filter.toggle", "filter.clear", "filter.reapply"}) QVERIFY2(e.win.w.act(QString::fromLatin1(id))->isEnabled(), id);
        QVERIFY(e.win.w.ribbonErrors().isEmpty());
        // Clear and Reapply with no filter do nothing
        e.win.w.act(QStringLiteral("filter.clear"))->trigger();
        e.win.w.act(QStringLiteral("filter.reapply"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), 0);
    }

    // ---- the questions
    void theCustomFilterDialogMakesTheConditionsOfTheComparisonsAndPatternsOfText()
    {
        using Op = FilterColumn::Op;
        CustomFilterDialog d(QStringLiteral("Name"), false, jp::calc::DateSystem::Date1900, FilterAsk::BeginsWith, nullptr);
        d.valueEdit(0)->setText(QStringLiteral("a*b?~"));
        FilterColumn c = d.result();
        QCOMPARE(c.conditions.size(), 1);
        QCOMPARE(int(c.conditions[0].op), int(Op::Equal));
        QCOMPARE(c.conditions[0].value, QStringLiteral("a~*b~?~~*"));                  // (the marks in the text are the text's own)
        // contains, and does not contain
        d.operatorBox(0)->setCurrentIndex(10);
        d.valueEdit(0)->setText(QStringLiteral("x"));
        c = d.result();
        QCOMPARE(c.conditions[0].value, QStringLiteral("*x*"));
        d.operatorBox(0)->setCurrentIndex(11);
        QCOMPARE(int(d.result().conditions[0].op), int(Op::NotEqual));
        // a number is the number
        d.operatorBox(0)->setCurrentIndex(2);
        d.valueEdit(0)->setText(QStringLiteral("1,500"));
        QCOMPARE(d.result().conditions[0].value, QStringLiteral("1500"));            // (the person's marks: the US ones read a comma as grouping)
        d.valueEdit(0)->setText(QStringLiteral("2.5"));
        QCOMPARE(d.result().conditions[0].value, QStringLiteral("2.5"));
        QCOMPARE(int(d.result().conditions[0].op), int(Op::Greater));
        // a second comparison, joined with Or
        d.operatorBox(1)->setCurrentIndex(1 + 4);
        d.valueEdit(1)->setText(QStringLiteral("0"));
        d.orButton()->setChecked(true);
        c = d.result();
        QCOMPARE(c.conditions.size(), 2);
        QVERIFY(!c.both);
        QCOMPARE(int(c.conditions[1].op), int(Op::Less));
        // Between begins as two comparisons
        CustomFilterDialog between(QStringLiteral("Qty"), false, jp::calc::DateSystem::Date1900, FilterAsk::Between, nullptr);
        QCOMPARE(between.operatorBox(0)->currentIndex(), 3);
        QCOMPARE(between.operatorBox(1)->currentIndex(), 5 + 1);
        QVERIFY(between.andButton()->isChecked());
        // a condition the column has is shown as it was made: begins with
        FilterColumn have;
        have.kind = FilterColumn::Kind::Custom;
        have.conditions.append({Op::Equal, QStringLiteral("ab~*c*")});
        have.both = true;
        CustomFilterDialog again(QStringLiteral("Name"), false, jp::calc::DateSystem::Date1900, FilterAsk::Custom, &have);
        QCOMPARE(again.operatorBox(0)->currentIndex(), 6);
        QCOMPARE(again.valueEdit(0)->text(), QStringLiteral("ab*c"));
        QCOMPARE(again.result().conditions[0].value, QStringLiteral("ab~*c*"));
    }

    void theCustomFilterDialogOfDatesMakesWholeDays()
    {
        using Op = FilterColumn::Op;
        CustomFilterDialog d(QStringLiteral("Date"), true, jp::calc::DateSystem::Date1900, FilterAsk::After, nullptr);
        d.dateEdit(0)->setDate(QDate(2024, 3, 5));
        double serial = 0;
        jp::calc::dateToSerial(2024, 3, 5, jp::calc::DateSystem::Date1900, &serial);
        FilterColumn c = d.result();
        QCOMPARE(c.conditions.size(), 1);
        QCOMPARE(int(c.conditions[0].op), int(Op::GreaterEqual));                      // (after the day: from the start of the next)
        QCOMPARE(c.conditions[0].value, jp::calc::numberToText(serial + 1));
        d.operatorBox(0)->setCurrentIndex(4);                                          // is before
        c = d.result();
        QCOMPARE(int(c.conditions[0].op), int(Op::Less));
        QCOMPARE(c.conditions[0].value, jp::calc::numberToText(serial));
        d.operatorBox(0)->setCurrentIndex(5);                                          // on or before
        c = d.result();
        QCOMPARE(c.conditions[0].value, jp::calc::numberToText(serial + 1));
        d.operatorBox(0)->setCurrentIndex(0);                                          // equals: the whole day
        c = d.result();
        QCOMPARE(c.conditions.size(), 2);
        QVERIFY(c.both);
        QCOMPARE(c.conditions[0].value, jp::calc::numberToText(serial));
        QCOMPARE(c.conditions[1].value, jp::calc::numberToText(serial + 1));
    }

    void theTopDialogMakesATopCondition()
    {
        TopFilterDialog d(QStringLiteral("Qty"), nullptr);
        QCOMPARE(d.countBox()->value(), 10.0);
        d.whichBox()->setCurrentIndex(1);
        d.countBox()->setValue(3);
        d.unitBox()->setCurrentIndex(1);
        const FilterColumn c = d.result();
        QCOMPARE(int(c.kind), int(FilterColumn::Kind::Top10));
        QVERIFY(!c.top && c.percent);
        QCOMPARE(c.count, 3.0);
        d.unitBox()->setCurrentIndex(1);
        d.countBox()->setValue(500);
        QCOMPARE(d.countBox()->value(), 100.0);                                         // (a percent is up to a hundred)
        FilterColumn have;
        have.kind = FilterColumn::Kind::Top10;
        have.top = false;
        have.count = 7;
        TopFilterDialog again(QStringLiteral("Qty"), &have);
        QCOMPARE(again.whichBox()->currentIndex(), 1);
        QCOMPARE(again.countBox()->value(), 7.0);
    }

    void theValuesInAColumnAreListedASliceAtATime()
    {
        QStringList cells = fruit();
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({cells})));
        crunch::EditSession *s = e.win.w.session();
        e.win.w.session()->setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        AutoFilter f = range();
        crunch::FilterListRun names(s, 0, f, 0);
        int slices = 0;
        while (!names.step(3)) QVERIFY(++slices < 10);
        QCOMPARE(slices, 2);
        const crunch::FilterList &list = names.list();
        QVERIFY(list.blanks);
        QCOMPARE(int(list.items.size()), 7);
        QCOMPARE(list.items[0].text, QStringLiteral("apple"));
        QCOMPARE(list.items[1].text, QStringLiteral("Apple pie"));
        QCOMPARE(list.items[6].text, QStringLiteral("fig"));
        QCOMPARE(int(list.kind), int(crunch::FilterList::Kind::Text));
        // numbers in order, and what a cell with a number shows
        crunch::FilterListRun qty(s, 0, f, 1);
        qty.step(0);
        QCOMPARE(int(qty.list().kind), int(crunch::FilterList::Kind::Number));
        QCOMPARE(qty.list().items.front().text, QStringLiteral("1"));
        QCOMPARE(qty.list().items.back().text, QStringLiteral("20"));
        // dates: the years with months and days
        crunch::FilterListRun dates(s, 0, f, 2);
        dates.step(0);
        QCOMPARE(int(dates.list().kind), int(crunch::FilterList::Kind::Date));
        QCOMPARE(int(dates.list().dates.size()), 2);
        QCOMPARE(int(dates.list().dates.at(2024).size()), 4);
        QVERIFY(dates.list().blanks);
        // colors
        crunch::FilterListRun tags(s, 0, f, 3);
        tags.step(0);
        QCOMPARE(int(tags.list().cellColors.size()), 1);
        QVERIFY(tags.list().noCellColor);
        // a search in the list
        QCOMPARE(crunch::FilterListRun::search(list, QStringLiteral("APPLE")).size(), size_t(2));
        QCOMPARE(crunch::FilterListRun::search(list, QStringLiteral("apple pie")).size(), size_t(1));
        QCOMPARE(crunch::FilterListRun::search(list, QStringLiteral("zzz")).size(), size_t(0));
    }

    void aColumnWithManyDistinctValuesIsListedUpToTheMost()
    {
        QStringList cells = {"A1=Head"};
        for (int r = 2; r <= 6000; ++r) cells << QStringLiteral("A%1=v%2").arg(r).arg(r);
        EditWindow e;
        QVERIFY(e.open(bookOfSheets({cells})));
        crunch::FilterListRun run(e.win.w.session(), 0, range(QStringLiteral("A1:A6000")), 0);
        run.step(0);
        QCOMPARE(int(run.list().items.size()), crunch::kMaxFilterItems);
        QVERIFY(run.list().truncated);
    }
    // Developer tool: a picture of what the window holds (as the scrolls left it) at the place where the last column is cut by the right edge, with the first column and row frozen.
    void grabWideSheetWhereTheLastColumnIsCut()
    {
        const QString shots = qEnvironmentVariable("JO_SHOT_DIR");
        if (shots.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        applyUiTheme(1);
        QDir().mkpath(shots);
        EditWindow e;
        QVERIFY(e.open(wideBook(1, 1, true)));
        QVERIFY(e.settle());
        e.win.w.resize(2000, 600);
        e.win.w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e.win.w));
        grid::GridView *v = e.view();
        QScrollBar *bar = v->horizontalScrollBar();
        for (int i = 0; i < 400 && !(v->cellRect(0, 29).left() > 0 && v->cellRect(0, 29).left() < v->viewport()->width() - 120); ++i) {
            bar->setValue(bar->value() + 37);
            QCoreApplication::processEvents();
        }
        QTest::qWait(100);
        const QImage held = e.win.w.screen()->grabWindow(e.win.w.winId()).toImage();
        const QPoint origin = v->viewport()->mapTo(&e.win.w, QPoint(0, 0));
        QVERIFY(held.copy(origin.x(), origin.y(), v->viewport()->width(), 120).save(shots + QStringLiteral("/wide-reported-%1.png").arg(qEnvironmentVariable("JO_SHOT_NAME", QStringLiteral("after")))));
    }

    // Developer tool: a picture of each workbook named in the list as it opens (nothing is checked without JO_SHOT_DIR and JO_FILE_LIST, a text file of paths).
    void grabEachWorkbookInAListAsItOpens()
    {
        const QString shots = qEnvironmentVariable("JO_SHOT_DIR"), list = qEnvironmentVariable("JO_FILE_LIST");
        if (shots.isEmpty() || list.isEmpty()) QSKIP("JO_SHOT_DIR or JO_FILE_LIST is not set");
        applyUiTheme(1);
        QDir().mkpath(shots);
        QFile f(list);
        QVERIFY(f.open(QIODevice::ReadOnly));
        int n = 0;
        for (const QByteArray &line : f.readAll().split('\n')) {
            if (line.trimmed().isEmpty()) continue;
            Window w;
            QVERIFY(w.open(QString::fromLocal8Bit(line.trimmed())));
            w.w.resize(2000, 600);
            w.w.show();
            QVERIFY(QTest::qWaitFor([&] { return !w.w.isCalculating(); }, 20000));
            QTest::qWait(150);
            QVERIFY(w.w.view()->viewport()->grab().save(shots + QStringLiteral("/file%1.png").arg(++n, 2, 10, QLatin1Char('0'))));
        }
    }

private:
    QLocale m_localeBefore;
    std::unique_ptr<PinnedLocale> m_pin;
};

JP_TEST_CLASS(CrunchFilterTests)
#include "tst_crunch_filter.moc"
