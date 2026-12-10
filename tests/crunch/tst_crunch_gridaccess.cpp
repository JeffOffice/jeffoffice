// Tests of what a screen reader gets from the grid: the sheet as a table, a cell made for any row and column on demand (and no more than a few kept), each cell named by its address and
// what it shows, what is said about it besides, and the cell the selection moves to told as the focus. They ask the way a client does, through QAccessible, and record what is sent to a
// client with an update handler. Every workbook is built here.
#include "app/anchordialogs.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/sheettabs.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "editwindow.h"
#include "grid/gridaccessible.h"
#include "grid/gridview.h"
#include "testrunner.h"

#include <QAccessible>
#include <QAction>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace jp;
using namespace crunchtest;
using jp::grid::GridAccessible;

namespace {

struct Heard {
    QAccessible::Event type;
    QString role;
    QString name;
    QString description;
    QAccessible::Id id = 0;
    bool focused = false, selected = false;
};

QList<Heard> g_heard;

void record(QAccessibleEvent *event)
{
    Heard h{event->type(), QString(), QString()};
    // (an object that is being destroyed is not asked: its widget is half gone)
    if (event->type() == QAccessible::ObjectDestroyed) {
        g_heard.append(h);
        return;
    }
    if (QAccessibleInterface *i = event->accessibleInterface()) {
        h.role = QString::number(int(i->role()));
        h.name = i->text(QAccessible::Name);
        h.description = i->text(QAccessible::Description);
        h.id = QAccessible::uniqueId(i);
        h.focused = i->state().focused;
        h.selected = i->state().selected;
    }
    g_heard.append(h);
}

// A screen reader attached for the life of the object: the application says it is active and the events go to `record`; both are put back.
struct ScreenReader {
    bool wasActive;
    QAccessible::UpdateHandler old;
    ScreenReader() : wasActive(QAccessible::isActive())
    {
        g_heard.clear();
        QAccessible::setActive(true);
        old = QAccessible::installUpdateHandler(record);
    }
    ~ScreenReader()
    {
        QAccessible::installUpdateHandler(old);
        QAccessible::setActive(wasActive);
        g_heard.clear();
    }
    static QStringList focused()
    {
        QStringList out;
        for (const Heard &h : std::as_const(g_heard))
            if (h.type == QAccessible::Focus) out << h.name;
        return out;
    }
    static Heard lastFocus()
    {
        for (int k = int(g_heard.size()) - 1; k >= 0; --k)
            if (g_heard[k].type == QAccessible::Focus) return g_heard[k];
        return Heard{QAccessible::Focus, QString(), QString(), QString(), 0, false, false};
    }
    static int count(QAccessible::Event type)
    {
        int n = 0;
        for (const Heard &h : std::as_const(g_heard)) n += h.type == type;
        return n;
    }
};

QAccessibleInterface *tableOf(EditWindow &e) { return QAccessible::queryAccessibleInterface(e.view()); }

QString nameAt(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return tableOf(e)->tableInterface()->cellAt(int(r), int(c))->text(QAccessible::Name);
}

QString descriptionAt(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return tableOf(e)->tableInterface()->cellAt(int(r), int(c))->text(QAccessible::Description);
}

// A1 1, B1 a formula, C1 text, A2 an error (a formula), B2 and C2 merged with A3.. (B2:C3), E1 a list of choices, F1 a link, G1 a number. The rows below are for the sheet to be long.
QByteArray describedBook()
{
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f>A1*2</f><v>2</v></c><c r=\"C1\" t=\"inlineStr\"><is><t>hello</t></is></c><c r=\"E1\"><v>1</v></c><c r=\"F1\"><v>2</v></c><c r=\"G1\"><v>1234.5</v></c></row>"
                                         "<row r=\"2\"><c r=\"A2\"><f>1/0</f></c><c r=\"B2\"><v>7</v></c></row><row r=\"3\"><c r=\"A3\"><v>3</v></c></row>");
    const QString after = QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"B2:C3\"/></mergeCells>"
                                         "<dataValidations count=\"1\"><dataValidation type=\"list\" sqref=\"E1\"><formula1>\"a,b\"</formula1></dataValidation></dataValidations>"
                                         "<hyperlinks><hyperlink ref=\"F1\" location=\"Sheet1!A1\"/></hyperlinks>");
    return buildXlsx({worksheet(rows, after)});
}

// Asks a (stale) interface everything a client can ask; it must answer without trouble and say it is invalid.
void touchAll(QAccessibleInterface *i)
{
    QVERIFY(i);
    QVERIFY2(!i->isValid(), qPrintable(QString::number(int(i->role()))));
    QVERIFY(i->state().invalid);
    for (QAccessible::Text t : {QAccessible::Name, QAccessible::Description, QAccessible::Value, QAccessible::Help, QAccessible::Accelerator, QAccessible::DebugDescription})
        QVERIFY(i->text(t).isEmpty() || t == QAccessible::DebugDescription);
    (void)i->rect();
    (void)i->role();
    (void)i->window();
    (void)i->object();
    (void)i->parent();
    (void)i->childCount();
    (void)i->child(0);
    (void)i->indexOfChild(i);
    (void)i->childAt(1, 1);
    (void)i->focusChild();
    if (QAccessibleTableCellInterface *c = i->tableCellInterface()) {
        (void)c->isSelected();
        QVERIFY(c->columnHeaderCells().isEmpty());
        QVERIFY(c->rowHeaderCells().isEmpty());
        (void)c->columnIndex();
        (void)c->rowIndex();
        (void)c->columnExtent();
        (void)c->rowExtent();
        QVERIFY(!c->table());
    }
}

// A cell, a column header, and a row header, held the way a client holds them: by pointer, with the id the toolkit gave.
struct Held {
    QAccessibleInterface *iface[3];
    QAccessible::Id id[3];
    explicit Held(GridAccessible *table)
    {
        iface[0] = table->objectFor(jp::grid::GridPart::Cell, 2, 1);
        iface[1] = table->objectFor(jp::grid::GridPart::ColumnHeader, 0, 1);
        iface[2] = table->objectFor(jp::grid::GridPart::RowHeader, 2, 0);
        for (int k = 0; k < 3; ++k) id[k] = QAccessible::uniqueId(iface[k]);
    }
    // Still registered (the toolkit has not freed them), so a call on them is safe, and they say they are invalid.
    void checkStale() const
    {
        for (int k = 0; k < 3; ++k) {
            QVERIFY(QAccessible::accessibleInterface(id[k]) == iface[k]);
            touchAll(iface[k]);
        }
    }
};

} // namespace

class CrunchGridAccessTests : public QObject {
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
        m_oldLocale = QLocale();
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }
    void cleanupTestCase() { QLocale::setDefault(m_oldLocale); }

    // The grid is a table with a row and a column for each of the sheet's, and it is still named for what it is.
    void theGridIsATable()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QAccessibleInterface *t = tableOf(e);
        QVERIFY(t);
        QCOMPARE(t->role(), QAccessible::Table);
        QVERIFY(t->tableInterface());
        QCOMPARE(t->tableInterface()->rowCount(), int(e.view()->sheet().layout().rows.count()));
        QCOMPARE(t->tableInterface()->columnCount(), int(e.view()->sheet().layout().cols.count()));
        QVERIFY(t->tableInterface()->rowCount() > 1000);
        // (named for the sheet it shows, not "Sheet")
        const QString sheetName = e.view()->sheet().data().sheetNames.value(e.view()->sheet().data().sheetIndex);
        QVERIFY(!sheetName.isEmpty());
        QCOMPARE(t->text(QAccessible::Name), sheetName);
    }

    // A cell is named by its address and what it shows; an empty one says so; the headers say which row and column they are.
    void cellsAreNamedByAddressAndText()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        QCOMPARE(nameAt(e, QStringLiteral("A1")), QStringLiteral("1, A1"));
        QCOMPARE(nameAt(e, QStringLiteral("C1")), QStringLiteral("hello, C1"));
        QCOMPARE(nameAt(e, QStringLiteral("B1")), QStringLiteral("2, B1"));
        QCOMPARE(nameAt(e, QStringLiteral("A3")), e.shownAt(QStringLiteral("A3")) + QStringLiteral(", A3"));
        QVERIFY(nameAt(e, QStringLiteral("A3")).endsWith(QLatin1String("%, A3")));
        QCOMPARE(nameAt(e, QStringLiteral("E5")), QStringLiteral("E5, empty"));
        QAccessibleInterface *cell = tableOf(e)->tableInterface()->cellAt(2, 1);   // B3
        QCOMPARE(cell->role(), QAccessible::Cell);
        // (said once: in the name, not again as a value)
        QCOMPARE(cell->text(QAccessible::Name), e.shownAt(QStringLiteral("B3")) + QStringLiteral(", B3"));
        QVERIFY(cell->text(QAccessible::Value).isEmpty());
        QCOMPARE(cell->tableCellInterface()->rowIndex(), 2);
        QCOMPARE(cell->tableCellInterface()->columnIndex(), 1);
        QCOMPARE(cell->tableCellInterface()->table(), tableOf(e));
        QCOMPARE(cell->parent(), tableOf(e));
        // a cell names no header cells (a reader would say the row and the column twice); the headers are the table's children, named for their row and column
        QVERIFY(cell->tableCellInterface()->columnHeaderCells().isEmpty());
        QVERIFY(cell->tableCellInterface()->rowHeaderCells().isEmpty());
        auto *table = static_cast<GridAccessible *>(tableOf(e));
        QAccessibleInterface *column = table->objectFor(jp::grid::GridPart::ColumnHeader, 0, 1), *row = table->objectFor(jp::grid::GridPart::RowHeader, 2, 0);
        QCOMPARE(column->text(QAccessible::Name), QStringLiteral("Column B"));
        QCOMPARE(row->text(QAccessible::Name), QStringLiteral("Row 3"));
        QCOMPARE(column->role(), QAccessible::ColumnHeader);
        QCOMPARE(row->role(), QAccessible::RowHeader);
        QVERIFY(tableOf(e)->indexOfChild(column) >= 0);
        QVERIFY(tableOf(e)->indexOfChild(row) >= 0);
        QCOMPARE(tableOf(e)->tableInterface()->columnDescription(27), QStringLiteral("Column AB"));
        QCOMPARE(tableOf(e)->tableInterface()->rowDescription(0), QStringLiteral("Row 1"));
    }

    // The cell with the cursor is the focused one, the cells of the selection are selected, a cell in the window has a place, and one far off the screen is told to be off it.
    void statesFollowTheSelection()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QAccessibleInterface *t = tableOf(e);
        e.select(QStringLiteral("B2"));
        QAccessibleInterface *b2 = t->tableInterface()->cellAt(1, 1), *a1 = t->tableInterface()->cellAt(0, 0);
        QVERIFY(b2->state().focused);
        QVERIFY(b2->state().selected);
        QVERIFY(!a1->state().selected);
        QVERIFY(!a1->state().focused);
        QVERIFY(b2->state().selectable);
        QVERIFY(!b2->rect().isEmpty());
        QVERIFY(!b2->state().offscreen);
        e.view()->selectRange(1, 1, 2, 2);
        QCOMPARE(t->tableInterface()->selectedCellCount(), 4);
        QCOMPARE(t->tableInterface()->selectedCells().size(), 4);
        QVERIFY(t->tableInterface()->cellAt(2, 2)->state().selected);
        QVERIFY(!t->tableInterface()->cellAt(0, 2)->state().selected);
        QAccessibleInterface *far = t->tableInterface()->cellAt(500000, 3);
        QVERIFY(far->state().offscreen);
        QVERIFY(far->rect().isEmpty());
        e.view()->selectColumns(2, 2);
        QVERIFY(t->tableInterface()->isColumnSelected(2));
        QVERIFY(static_cast<GridAccessible *>(t)->objectFor(jp::grid::GridPart::ColumnHeader, 0, 2)->state().selected);
    }

    // The table's children are what the window shows, not what the sheet holds, and the objects kept are few however many cells are asked for.
    void aMillionRowsCostWhatTheWindowShows()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QAccessibleInterface *t = tableOf(e);
        auto *table = static_cast<GridAccessible *>(t);
        QVERIFY(t->tableInterface()->rowCount() > 1000000 - 1);
        const int children = t->childCount();
        QVERIFY(children > 10);
        QVERIFY2(children < 200000, qPrintable(QString::number(children)));
        for (int i = 0; i < children; i += qMax(1, children / 300)) {
            QAccessibleInterface *c = t->child(i);
            QVERIFY2(c, qPrintable(QString::number(i)));
            QCOMPARE(t->indexOfChild(c), i);
        }
        for (int r = 0; r < 20000; r += 7) QVERIFY(t->tableInterface()->cellAt(r * 40 % 1000000, r % 16000));
        QVERIFY(table->objectsKeptForTest() <= GridAccessible::kMaxKeptObjects);
        QVERIFY(table->objectsMadeForTest() > GridAccessible::kMaxKeptObjects);
        // a cell that was let go of is made again, with its words
        QCOMPARE(t->tableInterface()->cellAt(0, 0)->text(QAccessible::Name), QStringLiteral("1, A1"));
        // the cell at a point of the screen is the one drawn there
        const QRect r = e.view()->cellRect(1, 1);
        const QPoint global = e.view()->viewport()->mapToGlobal(r.center());
        QAccessibleInterface *hit = t->childAt(global.x(), global.y());
        QVERIFY(hit);
        QVERIFY(hit->text(QAccessible::Name).endsWith(QLatin1String(", B2")));
    }

    // Keys, a click, Go To, and a range told as it grows: each sends the focus for the cell the cursor is on, and a range says its corners.
    void movingTheSelectionTellsTheCell()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        e.select(QStringLiteral("A1"));
        ScreenReader reader;
        QTest::keyClick(e.view(), Qt::Key_Down);
        QCOMPARE(ScreenReader::focused(), QStringList{QStringLiteral("10, A2")});
        QTest::keyClick(e.view(), Qt::Key_Right);
        QCOMPARE(ScreenReader::focused().last(), QStringLiteral("11, B2"));
        QVERIFY(ScreenReader::count(QAccessible::Selection) >= 2);
        // a click
        g_heard.clear();
        const QRect r = e.view()->cellRect(0, 2);
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
        QCOMPARE(ScreenReader::focused(), QStringList{QStringLiteral("hello, C1")});
        // Go To
        g_heard.clear();
        QVERIFY(e.win.w.goToReference(QStringLiteral("D2")));
        QVERIFY(!ScreenReader::focused().isEmpty());
        QVERIFY2(ScreenReader::focused().last().endsWith(QLatin1String(", D2")), qPrintable(ScreenReader::focused().join('|')));
        // a range: the cell the selection reached is told as the focus, and says the corners
        e.select(QStringLiteral("A1"));
        g_heard.clear();
        QTest::keyClick(e.view(), Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(ScreenReader::focused(), QStringList{QStringLiteral("10, A2")});
        QCOMPARE(ScreenReader::lastFocus().description, QStringLiteral("A1 through A2"));
        QVERIFY(ScreenReader::lastFocus().focused);
        QVERIFY(ScreenReader::lastFocus().selected);
        QTest::keyClick(e.view(), Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(ScreenReader::focused().last(), QStringLiteral("11, B2"));
        QVERIFY2(ScreenReader::lastFocus().description.endsWith(QLatin1String("A1 through B2")), qPrintable(ScreenReader::lastFocus().description));   // (B2 holds a formula: that is said first)
        QVERIFY(ScreenReader::count(QAccessible::SelectionWithin) >= 2);
        QVERIFY(descriptionAt(e, QStringLiteral("B2")).endsWith(QLatin1String("A1 through B2")));
        QVERIFY(descriptionAt(e, QStringLiteral("A1")).isEmpty());
        QAccessibleInterface *a1 = tableOf(e)->tableInterface()->cellAt(0, 0);
        QVERIFY(a1->state().selected);
        QVERIFY(!a1->state().focused);
        // a value that changes where the cursor is, from a sort, a paste, or an edit, is told as the cell's new words
        e.select(QStringLiteral("A1"));
        g_heard.clear();
        e.enter(QStringLiteral("42"));
        QVERIFY(e.settle());
        QTRY_VERIFY(std::any_of(g_heard.cbegin(), g_heard.cend(), [](const Heard &h) { return h.type == QAccessible::NameChanged && h.name == QLatin1String("42, A1"); }));
        QCOMPARE(ScreenReader::count(QAccessible::ValueChanged), 0);   // (the words are the name: a value event too would be heard as them again)
    }

    // A whole sheet, a run of rows or columns, and a range made with Ctrl+Shift+End say what they are, and a reader that drops a focus on the object it already has still hears them: the
    // cell told is a new object when it is the one told last.
    void wholeSelectionsAreSpoken()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        ScreenReader reader;
        e.select(QStringLiteral("B2"));
        const Heard first = ScreenReader::lastFocus();
        QCOMPARE(first.name, nameAt(e, QStringLiteral("B2")));
        g_heard.clear();
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);   // (in data the first press takes the block around the cursor)
        QVERIFY2(ScreenReader::lastFocus().description.contains(QLatin1String(" through ")), qPrintable(ScreenReader::lastFocus().description));
        const Heard block = ScreenReader::lastFocus();
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);   // (and the next the whole sheet)
        const Heard all = ScreenReader::lastFocus();
        QCOMPARE(all.name, nameAt(e, QStringLiteral("B2")));
        QVERIFY2(all.description.endsWith(QLatin1String("All cells")), qPrintable(all.description));
        QVERIFY(all.id != 0 && all.id != block.id);   // (the focus moved from the block's corner to the cursor cell)
        QVERIFY(all.selected);
        // the cell told is the one told last: a reader would drop it, so it is a new object
        e.select(QStringLiteral("A2"));
        const Heard before = ScreenReader::lastFocus();
        e.view()->selectRows(1, 1);
        QCOMPARE(ScreenReader::lastFocus().name, before.name);
        QVERIFY2(ScreenReader::lastFocus().description.endsWith(QLatin1String("Row 2")), qPrintable(ScreenReader::lastFocus().description));
        QVERIFY(ScreenReader::lastFocus().id != before.id);
        e.select(QStringLiteral("A1"));
        g_heard.clear();
        QTest::keyClick(e.view(), Qt::Key_End, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(ScreenReader::lastFocus().name, QStringLiteral("D3, empty"));
        QCOMPARE(ScreenReader::lastFocus().description, QStringLiteral("A1 through D3"));
        g_heard.clear();
        e.view()->selectRows(1, 2);
        QVERIFY2(ScreenReader::lastFocus().description.endsWith(QLatin1String("Rows 2 through 3")), qPrintable(ScreenReader::lastFocus().description));
        e.view()->selectRows(4, 4);
        QVERIFY2(ScreenReader::lastFocus().description.endsWith(QLatin1String("Row 5")), qPrintable(ScreenReader::lastFocus().description));
        e.view()->selectColumns(1, 2);
        QVERIFY2(ScreenReader::lastFocus().description.endsWith(QLatin1String("Columns B through C")), qPrintable(ScreenReader::lastFocus().description));
        e.view()->selectColumns(3, 3);
        QVERIFY2(ScreenReader::lastFocus().description.endsWith(QLatin1String("Column D")), qPrintable(ScreenReader::lastFocus().description));
    }

    // Showing another sheet names it (the grid is named for the sheet) and tells the cell with the cursor there as the focus; showing the same sheet again says nothing.
    void changingSheetSaysTheSheetAndTheCell()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")), worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>2</v></c></row><row r=\"2\"><c r=\"B2\"><v>5</v></c></row>"))},
            QByteArray(), QString(), QString(), QByteArray(), QStringList({QStringLiteral("Totals"), QStringLiteral("Second")}))));
        QVERIFY(e.settle());
        QCOMPARE(tableOf(e)->text(QAccessible::Name), QStringLiteral("Totals"));
        ScreenReader reader;
        auto *tabs = e.win.w.sheetTabs();
        tabs->setCurrentIndex(1);
        QTRY_COMPARE(e.win.w.view()->sheet().data().sheetIndex, 1);
        QCOMPARE(tableOf(e)->text(QAccessible::Name), QStringLiteral("Second"));
        QVERIFY(std::any_of(g_heard.cbegin(), g_heard.cend(), [](const Heard &h) { return h.type == QAccessible::NameChanged && h.name == QLatin1String("Second") && h.role == QString::number(int(QAccessible::Table)); }));
        QCOMPARE(ScreenReader::lastFocus().name, QStringLiteral("2, A1"));
        QVERIFY(ScreenReader::lastFocus().focused);
        // (a reader does not say the table's name again, as the focus was in the table: the cell says which sheet it is on, until the selection next moves)
        QCOMPARE(ScreenReader::focused(), QStringList{QStringLiteral("2, A1")});
        QVERIFY2(ScreenReader::lastFocus().description.startsWith(QLatin1String("On sheet Second")), qPrintable(ScreenReader::lastFocus().description));
        QCOMPARE(descriptionAt(e, QStringLiteral("A1")), QStringLiteral("On sheet Second"));
        QTest::keyClick(e.view(), Qt::Key_Down);
        QCOMPARE(descriptionAt(e, QStringLiteral("A1")), QString());
        QVERIFY(!ScreenReader::lastFocus().description.contains(QLatin1String("On sheet")));
        // the cursor is where it was left on that sheet, and the name and the cell come together on the way back
        e.select(QStringLiteral("B2"));
        g_heard.clear();
        tabs->setCurrentIndex(0);
        QTRY_COMPARE(e.win.w.view()->sheet().data().sheetIndex, 0);
        QCOMPARE(ScreenReader::lastFocus().name, QStringLiteral("1, A1"));
        QCOMPARE(ScreenReader::lastFocus().description, QStringLiteral("On sheet Totals"));
        QVERIFY(std::any_of(g_heard.cbegin(), g_heard.cend(), [](const Heard &h) { return h.type == QAccessible::NameChanged && h.name == QLatin1String("Totals"); }));
        tabs->setCurrentIndex(1);
        QTRY_COMPARE(e.win.w.view()->sheet().data().sheetIndex, 1);
        QCOMPARE(ScreenReader::lastFocus().name, QStringLiteral("5, B2"));
        // the same sheet again
        g_heard.clear();
        e.view()->announceSheetShown();
        QCOMPARE(ScreenReader::count(QAccessible::Focus), 0);
        QCOMPARE(ScreenReader::count(QAccessible::NameChanged), 0);
    }

    // After a whole sheet, rows, or columns are selected the table counts what is selected as it is, not the most it lists.
    void selectedCountsAreTheRealOnes()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QAccessibleInterface *t = tableOf(e);
        QAccessibleTableInterface *table = t->tableInterface();
        const qint64 rows = e.view()->sheet().layout().rows.count(), cols = e.view()->sheet().layout().cols.count();
        QVERIFY(rows > GridAccessible::kMaxWindowRows * 4);
        e.select(QStringLiteral("B2"));
        QCOMPARE(table->selectedRowCount(), 0);
        QCOMPARE(table->selectedColumnCount(), 0);
        QCOMPARE(table->selectedCellCount(), 1);
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);   // (the block around the cursor)
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);   // (the sheet)
        QCOMPARE(qint64(table->selectedRowCount()), rows);
        QCOMPARE(qint64(table->selectedColumnCount()), cols);
        QVERIFY(table->selectedCellCount() > 1000000);   // (more than a count can hold: the most it holds)
        QVERIFY(table->selectedRows().size() <= GridAccessible::kMaxWindowRows * 4);   // (the lists are cut, the counts are not)
        QVERIFY(table->selectedColumns().size() <= GridAccessible::kMaxWindowCols * 4);
        e.view()->selectRows(10, 5000);
        QCOMPARE(table->selectedRowCount(), 4991);
        QCOMPARE(table->selectedColumnCount(), 0);
        e.view()->selectColumns(2, 8);
        QCOMPARE(table->selectedColumnCount(), 7);
        QCOMPARE(table->selectedRowCount(), 0);
    }

    // With no screen reader attached the grid sends nothing and makes no object; with one, a move costs a few objects whatever the sheet's size.
    void noReaderNoCostAndAReaderABoundedOne()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(!QAccessible::isActive());
        e.select(QStringLiteral("A1"));
        for (int i = 0; i < 20; ++i) QTest::keyClick(e.view(), Qt::Key_Down);
        QTest::keyClick(e.view(), Qt::Key_End, Qt::ControlModifier);
        e.win.w.goToReference(QStringLiteral("B50"));
        QCOMPARE(e.view()->accessibleEventsForTest(), qint64(0));
        auto *table = static_cast<GridAccessible *>(tableOf(e));
        QCOMPARE(table->objectsMadeForTest(), qint64(0));
        {
            ScreenReader reader;
            const qint64 before = table->objectsMadeForTest();
            for (int i = 0; i < 100; ++i) QTest::keyClick(e.view(), Qt::Key_Down);
            QVERIFY(e.view()->accessibleEventsForTest() >= 100);
            QVERIFY2(table->objectsMadeForTest() - before <= 100 + 10, qPrintable(QString::number(table->objectsMadeForTest() - before)));
            QVERIFY(table->objectsKeptForTest() <= GridAccessible::kMaxKeptObjects);
        }
        QVERIFY(!QAccessible::isActive());
    }

    // What a sighted person sees beside the words is said in the description: a formula, an error, merged cells, a list of choices, a link, a note, a filter button.
    void descriptionsSayWhatASightedPersonSees()
    {
        EditWindow e;
        QVERIFY(e.open(describedBook()));
        QVERIFY(e.settle());
        QCOMPARE(descriptionAt(e, QStringLiteral("A1")), QString());
        QCOMPARE(descriptionAt(e, QStringLiteral("B1")), QStringLiteral("Holds a formula"));
        QCOMPARE(descriptionAt(e, QStringLiteral("A2")), QStringLiteral("Holds a formula. Shows an error"));
        QVERIFY(nameAt(e, QStringLiteral("A2")).startsWith(QLatin1String("#")));
        QVERIFY(nameAt(e, QStringLiteral("A2")).endsWith(QLatin1String(", A2")));
        QCOMPARE(descriptionAt(e, QStringLiteral("B2")), QStringLiteral("Merged cells, B2 to C3"));
        QCOMPARE(descriptionAt(e, QStringLiteral("C3")), QStringLiteral("Merged cells, B2 to C3"));
        QCOMPARE(nameAt(e, QStringLiteral("C3")), QStringLiteral("7, C3"));
        QAccessibleInterface *merged = tableOf(e)->tableInterface()->cellAt(1, 1);
        QCOMPARE(merged->tableCellInterface()->rowExtent(), 2);
        QCOMPARE(merged->tableCellInterface()->columnExtent(), 2);
        QCOMPARE(descriptionAt(e, QStringLiteral("E1")), QStringLiteral("Has a list of choices"));
        QCOMPARE(descriptionAt(e, QStringLiteral("F1")), QStringLiteral("Has a link"));
        QCOMPARE(nameAt(e, QStringLiteral("G1")), e.shownAt(QStringLiteral("G1")) + QStringLiteral(", G1"));
        // a note
        e.select(QStringLiteral("G1"));
        e.win.w.anchorHooks().noteAsker = [](NoteRequest *r) {
            r->text = QStringLiteral("check this");
            return true;
        };
        e.win.w.act(QStringLiteral("notes.edit"))->trigger();
        QCOMPARE(descriptionAt(e, QStringLiteral("G1")), QStringLiteral("Has a note"));
        // a filter button
        e.select(QStringLiteral("A1"));
        e.win.w.act(QStringLiteral("filter.toggle"))->trigger();
        QTRY_COMPARE(descriptionAt(e, QStringLiteral("A1")), QStringLiteral("Filter button"));
    }

    // While a cell is being typed in, its editor is an editable text with what has been typed, and it is among the table's children.
    void theEditorIsAnEditableText()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        e.select(QStringLiteral("C1"));
        QTest::keyClick(e.view(), Qt::Key_F2);
        QVERIFY(e.win.w.cellEditor()->isVisible());
        QAccessibleInterface *editor = QAccessible::queryAccessibleInterface(e.win.w.cellEditor());
        QVERIFY(editor);
        QCOMPARE(editor->role(), QAccessible::EditableText);
        QCOMPARE(editor->text(QAccessible::Value), QStringLiteral("hello"));
        QVERIFY(editor->textInterface());
        QCOMPARE(editor->textInterface()->text(0, editor->textInterface()->characterCount()), QStringLiteral("hello"));
        QTest::keyClicks(e.win.w.cellEditor(), QStringLiteral("!"));
        QCOMPARE(editor->text(QAccessible::Value), QStringLiteral("hello!"));
        // reachable from the table, so that a client walking the tree finds where the typing goes
        bool found = false;
        std::function<void(QAccessibleInterface *, int)> walk = [&](QAccessibleInterface *i, int depth) {
            if (i == editor) found = true;
            if (depth > 3 || found) return;
            for (int k = qMax(0, i->childCount() - 8); k < i->childCount(); ++k)   // (the cells come first: the window's own widgets are last)
                if (QAccessibleInterface *c = i->child(k)) walk(c, depth + 1);
        };
        walk(tableOf(e), 0);
        QVERIFY(found);
        QTest::keyClick(e.win.w.cellEditor(), Qt::Key_Escape);
    }

    // The sheet tabs have a tab for each sheet named for it, and the one shown is the chosen one.
    void sheetTabsSayWhichIsCurrent()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")), worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>2</v></c></row>"))})));
        auto *tabs = e.win.w.sheetTabs();
        QAccessibleInterface *t = QAccessible::queryAccessibleInterface(tabs);
        QVERIFY(t);
        QCOMPARE(tabs->count(), 2);
        QStringList names;
        int current = -1;
        for (int i = 0; i < t->childCount(); ++i) {
            QAccessibleInterface *c = t->child(i);
            if (c->role() != QAccessible::PageTab) continue;
            names << c->text(QAccessible::Name);
            if (c->state().selected || c->state().checked) current = names.size() - 1;
        }
        QCOMPARE(names, QStringList({tabs->tabText(0), tabs->tabText(1)}));
        QCOMPARE(current, tabs->currentIndex());
        tabs->setCurrentIndex(1);
        QTRY_COMPARE(e.win.w.view()->sheet().data().sheetIndex, 1);
        current = -1;
        int n = 0;
        for (int i = 0; i < t->childCount(); ++i) {
            QAccessibleInterface *c = t->child(i);
            if (c->role() != QAccessible::PageTab) continue;
            if (c->state().selected || c->state().checked) current = n;
            ++n;
        }
        QCOMPARE(current, 1);
    }

    // An object a client holds is never freed under it: after rows are deleted, another sheet is shown, or a walk of thousands of cells has made the table let go of the old objects, a held
    // cell, row header, and column header are still there to be asked, and each says it is invalid. When the workbook is closed the toolkit frees them (their ids answer nothing).
    void heldObjectsSayInvalidAndAreNeverFreedUnderAClient()
    {
        ScreenReader reader;
        const QByteArray two = buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")), worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>2</v></c></row>"))});
        {   // rows deleted
            EditWindow e;
            QVERIFY(e.open(editBook()));
            auto *table = static_cast<GridAccessible *>(tableOf(e));
            Held held(table);
            QVERIFY(held.iface[0]->isValid());
            QVERIFY(held.iface[1]->isValid());
            QVERIFY(held.iface[2]->isValid());
            e.view()->selectRows(1, 1);
            e.win.w.act(QStringLiteral("cells.delete.rows"))->trigger();
            QVERIFY(e.settle());
            QTRY_VERIFY(!held.iface[0]->isValid());   // (the sheet is read again when the worker has changed it)
            held.checkStale();
        }
        {   // another sheet shown
            EditWindow e;
            QVERIFY(e.open(two));
            auto *table = static_cast<GridAccessible *>(tableOf(e));
            Held held(table);
            e.win.w.sheetTabs()->setCurrentIndex(1);
            QTRY_COMPARE(e.win.w.view()->sheet().data().sheetIndex, 1);
            held.checkStale();
        }
        {   // a walk of 5,000 cells; a list of what a client was given is all still there to ask; and the retired are few
            EditWindow e;
            QVERIFY(e.open(editBook()));
            auto *table = static_cast<GridAccessible *>(tableOf(e));
            Held held(table);
            QList<QAccessibleInterface *> given;
            QList<QAccessible::Id> ids;
            for (int r = 0; r < 5000; ++r) {
                QAccessibleInterface *c = table->cellAt(r, r % 40);
                given << c;
                ids << QAccessible::uniqueId(c);
            }
            QVERIFY(table->objectsKeptForTest() <= GridAccessible::kMaxKeptObjects);
            held.checkStale();
            for (int k = 0; k < given.size(); ++k) QVERIFY2(QAccessible::accessibleInterface(ids[k]) == given[k], qPrintable(QString::number(k)));
            for (int k = 0; k < given.size() - GridAccessible::kMaxKeptObjects; ++k) touchAll(given[k]);
            // (the most that are kept registered; the oldest are freed past it)
            for (int r = 0; r < GridAccessible::kMaxRetiredObjects + GridAccessible::kMaxKeptObjects; ++r) table->cellAt(r + 5000, 3);
            QVERIFY(table->objectsRetiredForTest() <= GridAccessible::kMaxRetiredObjects);
            QVERIFY(!QAccessible::accessibleInterface(ids[0]));
        }
        {   // the workbook closed: nothing is left registered
            auto e = std::make_unique<EditWindow>();
            QVERIFY(e->open(editBook()));
            Held held(static_cast<GridAccessible *>(tableOf(*e)));
            const QAccessible::Id tableId = QAccessible::uniqueId(tableOf(*e));
            e.reset();
            for (int k = 0; k < 3; ++k) QVERIFY(!QAccessible::accessibleInterface(held.id[k]));
            QVERIFY(!QAccessible::accessibleInterface(tableId));
        }
    }

private:
    QLocale m_oldLocale;
};

JP_TEST_CLASS(CrunchGridAccessTests)
#include "tst_crunch_gridaccess.moc"
