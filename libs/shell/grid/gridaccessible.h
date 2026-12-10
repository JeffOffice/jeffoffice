#pragma once
// What a screen reader sees of the grid. The grid is drawn by hand, so the toolkit knows nothing of its cells: this gives it a table. The table's children are what is in the window (a
// header for each column and row shown, then the cells where they cross), and any cell of the sheet can be had by its row and column (cellAt); a cell's object is made when it is asked
// for and only the last few are kept, so a sheet of a million rows costs what the window shows. A cell is named by its address and what it shows ("B3, 1,234.50", "C7, empty"), and
// its description says what a person sees beside the words (a formula, an error, a note, a link, a list of choices, merged cells, a filter button, the corners of a selection). When the
// selection moves, the cell it lands on is told as the focus.
//
// An object a client may still hold is never deleted under it. A client call that collects a list keeps plain pointers, and the toolkit's own table views never free a cell while the
// table lives (they let go of all of them when the model is reset, and the table's death takes the rest). Here, when the objects kept are too many, or the sheet is shown again or
// changed, the object is retired: it says it is invalid (and has nothing else to say) and is left registered in the toolkit's cache, which frees it later, when a great many retired
// ones have piled up or the table dies.

#include "core/export.h"

#include <QAccessibleWidget>
#include <QHash>
#include <QPointer>

#include <deque>
#include <vector>

namespace jp::grid {

class GridView;

// Registers the grid's accessibility (once; the grid's constructor calls it).
void installGridAccessibility();

// The selection of the view moved or changed: a screen reader is told the cell the selection reached, and a range says its corners (does nothing, at no cost, while none is attached).
void announceGridSelection(GridView *view);
// What the cell with the cursor shows has changed.
void announceGridCellChanged(GridView *view);
// The sheet shown is another, or its rows and columns changed.
void announceGridReset(GridView *view);
// Another sheet is shown and the view has its cursor where it goes: the name of the sheet changed, and the cell with the cursor is the focus.
void announceGridSheet(GridView *view);

enum class GridPart : quint8 { Cell, ColumnHeader, RowHeader };

// One cell of the sheet, or the header of a column or a row.
class GridCellAccessible : public QAccessibleInterface, public QAccessibleTableCellInterface {
public:
    GridCellAccessible(GridView *view, GridPart part, qint64 row, qint64 col) : m_view(view), m_part(part), m_row(row), m_col(col) {}
    GridPart part() const { return m_part; }
    // Makes the object say it is invalid from now on (it stays registered and safe to ask).
    void retire() { m_retired = true; }
    bool isRetired() const { return m_retired; }
    qint64 row() const { return m_row; }
    qint64 col() const { return m_col; }

    bool isValid() const override;
    QObject *object() const override { return nullptr; }
    QWindow *window() const override;
    QAccessibleInterface *parent() const override;
    QAccessibleInterface *child(int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface *) const override { return -1; }
    QAccessibleInterface *childAt(int, int) const override { return nullptr; }
    QAccessibleInterface *focusChild() const override { return nullptr; }
    QString text(QAccessible::Text t) const override;
    void setText(QAccessible::Text, const QString &) override {}
    QRect rect() const override;
    QAccessible::Role role() const override;
    QAccessible::State state() const override;
    void *interface_cast(QAccessible::InterfaceType t) override;

    bool isSelected() const override;
    QList<QAccessibleInterface *> columnHeaderCells() const override;
    QList<QAccessibleInterface *> rowHeaderCells() const override;
    int columnIndex() const override { return int(m_col); }
    int rowIndex() const override { return int(m_row); }
    int columnExtent() const override;
    int rowExtent() const override;
    QAccessibleInterface *table() const override { return parent(); }

    // What the cell shows, and the words about it.
    QString shownText() const;
    QString describe() const;

private:
    QPointer<GridView> m_view;
    GridPart m_part;
    qint64 m_row, m_col;
    bool m_retired = false;
};

// The sheet as a table.
class JO_COMMON_EXPORT GridAccessible : public QAccessibleWidget, public QAccessibleTableInterface {
public:
    // The most cells (and headers) kept as objects, the most rows and columns taken for the window, and the most cells told as selected.
    static constexpr int kMaxKeptObjects = 1024;
    // The most retired objects left registered. A single client call hands out at most one object for each column of the sheet (16,384), so this is four times more than that.
    static constexpr int kMaxRetiredObjects = 65536;
    static constexpr int kMaxWindowRows = 1000;
    static constexpr int kMaxWindowCols = 256;
    static constexpr int kMaxSelectedCells = 500;

    explicit GridAccessible(GridView *view);
    ~GridAccessible() override;

    int childCount() const override;
    QAccessibleInterface *child(int index) const override;
    int indexOfChild(const QAccessibleInterface *child) const override;
    QAccessibleInterface *childAt(int x, int y) const override;
    QAccessibleInterface *focusChild() const override;
    QAccessible::State state() const override;
    void *interface_cast(QAccessible::InterfaceType t) override;
    // The name is the name of the sheet shown.
    QString text(QAccessible::Text t) const override;
    // The name of the sheet shown (empty when it has none), and whether the cell with the cursor says it for now (from another sheet being shown until the selection next moves: a reader
    // says the name of a thing only when the focus comes to it, and the table is the same one as before).
    QString sheetName() const;
    bool sayingSheet() const { return m_sayingSheet; }
    void saySheet(bool on) { m_sayingSheet = on; }

    // The table.
    QAccessibleInterface *caption() const override { return nullptr; }
    QAccessibleInterface *summary() const override { return nullptr; }
    QAccessibleInterface *cellAt(int row, int column) const override;
    int selectedCellCount() const override;
    QList<QAccessibleInterface *> selectedCells() const override;
    QString columnDescription(int column) const override;
    QString rowDescription(int row) const override;
    int selectedColumnCount() const override;
    int selectedRowCount() const override;
    int columnCount() const override;
    int rowCount() const override;
    QList<int> selectedColumns() const override;
    QList<int> selectedRows() const override;
    bool isColumnSelected(int column) const override;
    bool isRowSelected(int row) const override;
    bool selectRow(int row) override;
    bool selectColumn(int column) override;
    bool unselectRow(int row) override;
    bool unselectColumn(int column) override;
    void modelChange(QAccessibleTableModelChangeEvent *) override {}

    // The object for a cell or a header (made once, then kept while it is among the last kept).
    QAccessibleInterface *objectFor(GridPart part, qint64 row, qint64 col) const;
    // The cell to tell as the focus. A reader drops a focus on the object it already has, so when the cell is the one last told (a whole sheet selected with the cursor where it was, say) it
    // gets a new object, which the reader hears as a new thing.
    QAccessibleInterface *focusObject(qint64 row, qint64 col);
    // How many objects have been made since the table was, and how many are kept now (for tests).
    qint64 objectsMadeForTest() const { return m_made; }
    int objectsKeptForTest() const { return int(m_ids.size()); }
    int objectsRetiredForTest() const { return int(m_retired.size()); }
    // The sheet shown is another, or its rows and columns changed: every object made says it is invalid from now on.
    void retireAll();

private:
    GridView *view() const;
    struct InWindow {
        std::vector<qint64> rows, cols;
    };
    const InWindow &shownWindow() const;
    int ownCount() const;
    mutable QHash<quint64, QAccessible::Id> m_ids;
    mutable std::deque<quint64> m_order;
    mutable std::deque<QAccessible::Id> m_retired;
    void retire(QAccessible::Id id) const;
    void forget(quint64 key) const;
    mutable quint64 m_lastFocus = ~quint64(0);
    bool m_sayingSheet = false;
    mutable qint64 m_made = 0;
    mutable InWindow m_window;
    mutable std::vector<qint64> m_windowKey;
};

} // namespace jp::grid
