#pragma once
// Settling the change of a column as a whole: rejecting one that a person put in with Track Changes on, or accepting one that a person took out with it. Rejecting a column put in: a cell marked as put in in every row, a grid that records the columns it had, and a cell that
// the new column is inside of, which records how wide it was. The cells of the column go with their words, the cells the column was inside of are narrower again, and the grid is
// as it was. (Taking the cells out one by one would leave each row short of the grid.) A column taken out is a cell marked as deleted in each row (a cell that is wider than the column,
// joined across it, has no mark and gets narrower); accepting it takes the columns out the same way, and rejecting it only takes the marks off, which needs nothing here.

#include "core/tableops.h"

#include <QVector>
#include <utility>

namespace jp::flow {
class TableLayout;
}

namespace jp::write {

// The steps looking for the columns may take: this many for each cell of the table, and at least the second (a column put in by a person takes about one for each of its cells).
constexpr qint64 kMostColumnSettleStepsPerCell = 4;
constexpr qint64 kColumnSettleStepsAtLeast = 1000;

enum class ColumnMark { Inserted, Deleted };

struct InsertedColumns {
    QVector<int> columns;                    // the grid columns that go (a run of next-door columns for a deleted one), from the last to the first
    QVector<int> places;                     // for each, a position in one of its cells (for a run, the cell of its first column; an inserted column's cell is one column wide, one row high)
    QVector<int> ends;                       // for each, where a selection from `places` reaches all of it (the end of the last paragraph of a cell of the last column of the run)
    QVector<QVector<std::pair<int, int>>> cells;   // for each, the paragraphs of its cells: [from, to), from the first
    QVector<std::pair<int, int>> ranges;     // the paragraphs of all the cells that go, from the first
    int cellChanges = 0;                     // how many changes the cells that go (and their records of properties) hold
    ColumnMark mark = ColumnMark::Inserted;
    bool tooMuch = false;                    // the table has more to look at than its cells allow: nothing is taken out as a column
    bool any() const { return !columns.isEmpty(); }
};

// How many steps the last look for columns took (for tests of cost).
qint64 columnSettleStepsForTest();

// The columns of the table `t` that `group` (the changes of the table) says were put in whole, and that can be taken out. None where a cell of one is joined with others, where a
// row would be left with no cell, where the grid does not record the columns the table has without them, or where a cell the new columns are inside of does not record its old width.
InsertedColumns insertedColumnsIn(const flow::TableLayout &t, const QVector<TableChange> &group);

// The same for the columns that `group` marks as deleted whole: the cells with the mark are one in each row where the column has a cell (they may be joined down, or across other deleted
// columns), and any other cell the column is in is wider than it. None where a row would be left with no cell, or where the marks are in some rows only.
InsertedColumns deletedColumnsIn(const flow::TableLayout &t, const QVector<TableChange> &group);

// Where the place `p` of the story is once the cells of `cut` are gone (a place in one of them is where the first of them was); `ranges` are paragraphs [from, to), from the first.
int placeAfterCut(const QVector<std::pair<int, int>> &ranges, int p);

// Whether the change `c` is one of those that `cut` takes out with the cells: the change of a cell that goes.
bool goesWithTheColumns(const InsertedColumns &cut, const TableChange &c);

} // namespace jp::write
