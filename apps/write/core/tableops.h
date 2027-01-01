#pragma once
// What the editing commands do in a table: a paragraph belongs to a cell (its format has the cell's key), so typing, Enter, and the formatting commands work
// in a cell as they do anywhere; this adds what is particular to a table. Paragraphs of different cells are never joined; Tab goes from cell to cell (and
// adds a row after the last); a selection across cells empties them and takes with it the tables it holds whole; and rows and columns are added and taken
// away. Each is one step that undoes.

#include "core/writedoc.h"

#include "flow/tabledata.h"
#include "flow/tableflow.h"
#include "wml/wmlhtmlread.h"

#include <QTextBlock>
#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QTextCursor>
#include <QVector>
#include <optional>

namespace jp::write {

// The key of the cell a paragraph is in (0: it is not in a table).
int cellKeyOf(const QTextBlock &block);
inline bool inTable(const QTextBlock &block) { return cellKeyOf(block) != 0; }
// Whether the paragraph `second`, which follows `first`, may be joined with it (Delete and Backspace at their meeting): in the same cell, or neither in a table.
bool canJoinBlocks(const QTextBlock &first, const QTextBlock &second);

// Where the cursor is in the innermost table it is in.
struct CellPlace {
    bool inTable = false;
    int row = 0, column = 0;            // from 0, of the cell the cursor is in (its first column)
    int rows = 0, columns = 0;          // the table's
};
CellPlace cellPlace(WriteDoc &doc, const QTextCursor &c);
// The room for what is put in the innermost cell that has the position (in the text, a header, or a footer): how wide the cell is inside its margins, in points, and whether its text is turned,
// so that its lines stack across that width. A sliver of a cell counts as kLeastCellRoom wide. No width (0) for a place that is not in a table.
constexpr double kLeastCellRoom = 36;
struct CellRoom {
    double width = 0;
    bool turned = false;
};
CellRoom cellRoomAt(WriteDoc &doc, QTextDocument *story, int position);

// A selection that has more than one cell in it, or a cell and what is outside it: deleted a cell at a time, the tables it holds whole taken out. False (nothing
// done) for a selection that is not like that.
bool removeSelectionAcrossCells(WriteDoc &doc, QTextCursor &c);
// Tab and Shift+Tab in a table go to the next and the previous cell, with its text selected; Tab in the last cell adds a row. False when not in a table.
bool tabThroughCells(WriteDoc &doc, QTextCursor &c, bool back);
// A paragraph pasted into a cell is in the cell, and one pasted outside a table is not in one.
void giveCellKey(QTextBlock first, QTextBlock last, int key);

// The rows and columns of the cells the selection is in (the cell the cursor is in, with no selection) get another beside them, or are taken away. A table
// that is left with no row or no column is taken away. All of these work on the innermost table of the cursor.
void insertTableRow(WriteDoc &doc, QTextCursor &c, bool below);
// `rows` rows (1 or more) beside the row the caret is in, in one command and with one layout of the table (0: as many as the rows the selection covers, as Insert Row does).
void insertTableRows(WriteDoc &doc, QTextCursor &c, bool below, int rows);
// Runs of rows beside rows of ONE table (the table of the first run's place), all in one command with one layout of the table and one rebuild of its index: `count` rows beside the row the cursor is in, above or
// below it. False, with nothing done, when a content control keeps the table, or the table would be past the limits.
struct RowRun {
    QTextCursor at;
    bool below = true;
    int count = 1;
};
bool insertTableRowRuns(WriteDoc &doc, const QVector<RowRun> &runs);
void insertTableColumn(WriteDoc &doc, QTextCursor &c, bool right);
// `count` columns (at least 1) beside the cursor's, all or none, as one step.
void insertTableColumns(WriteDoc &doc, QTextCursor &c, bool right, int count);
void deleteTableRows(WriteDoc &doc, QTextCursor &c);
void deleteTableColumns(WriteDoc &doc, QTextCursor &c);
// Delete Cells, shifting the cells to the right of them left: the cells the selection touches go (with their words), and the rest of each row moves left, the row ending in an empty
// space instead of a cell. One step. False, with nothing done, where a cell is joined with others down or across rows, or where no cell of a row would be left (Delete Rows is that).
bool deleteTableCellsShiftLeft(WriteDoc &doc, QTextCursor &c, bool apply = true);   // (not `apply`: only whether it could be)
// Delete Cells, shifting the cells below them up: the cells the selection touches go (with their words), the words of the cells under them move up in their columns, and the
// last cells of the columns are empty. The cells keep their places, widths, and looks; only the words move. One step. False, with nothing done, where a cell in the columns from the first row of
// the selection to the end of the table is joined with others down, or holds a table, or where those rows do not have their cells in the same columns.
bool deleteTableCellsShiftUp(WriteDoc &doc, QTextCursor &c, bool apply = true);   // (not `apply`: only whether it could be)
void deleteTable(WriteDoc &doc, QTextCursor &c);

// ---- Tables in a copy (a copy or a saved block that holds a whole table keeps it as a table, in this document or another)
// A table as the file says its start, its rows', and its cells' (the pieces a table is made again from), with the cells' keys in the document it was copied from.
struct CopiedTable {
    struct Cell {
        QByteArray open;
        int key = 0;
    };
    struct Row {
        QByteArray open;
        QVector<Cell> cells;
    };
    QByteArray open;
    QVector<double> columns;
    QVector<Row> rows;
    int parent = 0;     // the key of the cell it is in (a table in a cell), else 0
    QString style;      // its table style's id, if it has one
};
constexpr int kMostCopiedTables = 100;      // tables kept as tables in one copy; the rest are their words
constexpr int kMostCopiedCells = 20000;     // cells of all of them together
struct CopiedTables {
    QVector<CopiedTable> tables;            // outer tables before the ones in their cells
    int asWords = 0;                        // tables the selection held a part of, or held more of than a copy keeps: copied as their words
    int wholeAsWords = 0;                   // of those, the ones it held whole (with a tracked change of their own, or more than a copy keeps)
    bool changedAsWords = false;            // one of them is one with a tracked change
    bool startsInTable = false, endsInTable = false;   // the copy begins at the first paragraph of a table, or ends inside one's last
};
// The tables a selection in the text holds whole. A table with a tracked change of its own is words unless `keepChanged`.
CopiedTables copyTables(const WriteDoc &doc, const QTextCursor &selection, bool keepChanged = false);
// For tests: the most tables and the most cells a copy keeps as tables (0 for each: the constants above).
void setCopyLimitsForTest(int tables, qint64 cells);
// For tests of cost: how many times a copy made the places of the document's tables, since the program began.
qint64 copyTableIndexBuildsForTest();
// While it lives the commands work in `story`, as they do while the changes of a header's table are being resolved.
class TableStoryOpenForTest {
public:
    TableStoryOpenForTest(WriteDoc &doc, QTextDocument *story);
    ~TableStoryOpenForTest();
    TableStoryOpenForTest(const TableStoryOpenForTest &) = delete;
    TableStoryOpenForTest &operator=(const TableStoryOpenForTest &) = delete;
private:
    QTextDocument *m_was;
};
// The id of the table style a table's start names ("" for none).
QString tableStyleIdOf(const QByteArray &open);
// Makes the records of copied tables in this document (the story given, the text's when none, is the one they are made for) (its table styles must be here already): the key of each cell that now holds the paragraphs of the cell of that key in the copy.
// `tracked`: each row made is a tracked insertion of the reviewer's.
QHash<int, int> makeCopiedTables(WriteDoc &doc, const QVector<CopiedTable> &tables, bool tracked = false, QTextDocument *story = nullptr);
// The paragraphs from `first` to `last` take the keys `keys` says (a key it has no entry for: no cell).
void giveCellKeys(QTextBlock first, QTextBlock last, const QHash<int, int> &keys);
// The empty paragraphs a copy that began or ended in a table came to leave beside it (where it was pasted at the start of a paragraph, or at the end of one) go: `head` before the table, `tail` after it
// (not the last paragraph of the story, nor one that is followed by another table).
void dropBracketParagraphs(WriteDoc &doc, QTextDocument *story, int from, int to, bool head, bool tail);
// The records made while it lives go with the step of the edit that uses them, as a table command's do.
class TableRecordScope {
public:
    explicit TableRecordScope(WriteDoc &doc);
    ~TableRecordScope();
    TableRecordScope(const TableRecordScope &) = delete;
    TableRecordScope &operator=(const TableRecordScope &) = delete;

private:
    void *m_command;
};

// ---- Tracked changes of tables
// The story has the address of the document's records of cells as this property, for the code that looks through a story alone (the list of its changes).
inline constexpr char kTableStoreProperty[] = "jw.tableStore";
// What a table's start, a row's, or a cell's properties record as tracked changes (w:ins and w:del in a row's, w:cellIns, w:cellDel, and w:cellMerge in a cell's, and w:tblPrChange,
// w:tblGridChange, w:trPrChange, and w:tcPrChange in the properties of a table, a row, or a cell). Each is at the first paragraph of the row, cell, or table, and covers its paragraphs.
struct TableChange {
    enum Kind { RowInserted, RowDeleted, CellInserted, CellDeleted, CellMerged, TableProps, RowProps, CellProps };
    Kind kind = RowInserted;
    QByteArray record;       // the element that records the change, as written (it has the Id, the person, and the time)
    int from = 0, to = 0;    // the places in the story: the first paragraph's start, and the end of the last one
    int block = 0;           // the number of the first paragraph
    int depth = -1;          // how many cells deep the table is that holds the changed row, cell, or table (-1: the innermost table that has the place)
    int level = 0;           // for a row: how many cells hold the paragraph inside its own row's cell (0 when the row is the paragraph's own row, more for a row that holds the paragraph's table)
    bool folded = false;     // a change of properties that the table's own record covers (a grid's, a row's, or a cell's by the same person): it is not listed apart, and goes with the table's
};
// Whether the paragraph is in a row (or in a row that holds its table) that is marked as an inserted or a deleted row.
bool inTrackedRow(const QTextBlock &b);
// The changes that the paragraph begins (it is the first of a cell, and may be of a row and a table too); `store` has the records of the document's cells.
void tableChangesAt(const flow::TableStore &store, const QTextBlock &b, QVector<TableChange> *out);
// Whether what is marked at the paragraph `b` is part of the change of a row that is marked as inserted (`inserted`) or deleted by `author`: the paragraph's own row, or a row that holds its table.
// (The words and paragraph marks of such a row, and the rows of tables in it, are listed as the row's one change.) Only the rows from `fromLevel` up count: 0 is the paragraph's own row, 1 the row that holds its table, and so on.
bool coveredByRowChange(const flow::TableStore &store, const QTextBlock &b, bool inserted, const QString &author, int fromLevel);
// For tests of cost: how many starts of tables, rows, and cells were parsed to look for records of changes, since the program began.
qint64 tableRecordParsesForTest();
// Accepts or rejects the changes of tables, which `which` has as tableChangesAt found them in the story as it is now: a record that is accepted (an inserted row, a deleted row that is gone)
// or rejected (a deleted row that stays) is taken out, a row or cell that a rejected insertion or an accepted deletion removes goes (with its words), a rejected change of properties gives
// the old ones back, and a rejected merge splits the cells again. A cell that cannot go (it is joined with others) keeps its change. One step; returns how many were done.
// `story` is the one `which` is in (the text, or a header, footer, or note); `kept` gets how many were settled by keeping a cell or a grid that could not go (see resolveRevisions).
int resolveTableChanges(WriteDoc &doc, QTextDocument *story, const QVector<TableChange> &which, bool accept, int *kept = nullptr);

// ---- Making and changing tables (each is one step that undoes, and is written to the file so that it opens the same)

// How a table is fitted to the text area: columns of a fixed width, widths that follow the cells' text, or the window (the text area's width).
enum class TableFit { Fixed, Contents, Window };

struct NewTable {
    int rows = 2, columns = 2;
    TableFit fit = TableFit::Fixed;
    QString style = QStringLiteral("TableGrid");
    double columnWidth = 0;             // points; 0: the columns share the text area's width
    bool nested = false;                // allowed in a cell: the table goes in the cell the cursor is in
};
// A table at the cursor: before the paragraph the cursor is in (the paragraph is cut in two when the cursor is inside its text), with the cursor in its first cell.
// False (nothing done) in a table, or for a table of no rows or columns, or more than the file can hold.
bool insertTable(WriteDoc &doc, QTextCursor &c, const NewTable &table);
// Ready-Made Tables: a table with its words in place, at the cursor as insertTable puts one (one step). A calendar has the month of `month` (its days under the days' names), a matrix a header row
// and first column, a list a header row with four columns, and a schedule a time in the first column and a day over each of the others.
enum class ReadyTable { Calendar, Matrix, List, Schedule };
bool insertReadyTable(WriteDoc &doc, QTextCursor &c, ReadyTable kind, const QDate &month = QDate::currentDate());
// ---- Pasting spreadsheet cells (the cells of a clipboard table, plain words each): one step that undoes. A new table, a table in the cell the cursor is in, or, with the cursor in a table: new rows
// below its row that the cells fill (Merge also adds the columns the cells need), or the cells written over the table's from the cursor's cell on. What does not fit the table is left out
// (the table's `tableNotice` says so). False, nothing done, when the choice does not fit where the cursor is (a table needs the cursor out of one; the rest need it in one).
enum class TablePaste { NewTable, Nest, Merge, NewRows, Overwrite };
bool canPasteCells(WriteDoc &doc, const QTextCursor &c, TablePaste how);
bool pasteCells(WriteDoc &doc, QTextCursor &c, const office::wml::ClipTable &cells, TablePaste how);
// The width in points of the text area the cursor's paragraph is set in.
double textWidthAt(WriteDoc &doc, int position);

// How many times the tables of a story have been looked at to find the one a place is in, and how many cells the commands that join cells have looked at, since the program
// began (cost tests: a caret that moves about a table looks once, and a join looks at the cells near it).
qint64 tableViewsBuiltForTest();
qint64 textToTableFragmentsMadeForTest();
qint64 formulaRangeCellsScannedForTest();
qint64 tableIndexRebuildsForTest();
// How many cell records the story and the history of the document can reach (the records held beyond them are let go by the next table command).
int tableRecordsReachableForTest(WriteDoc &doc);
qint64 tableCellsScannedForTest();
// How many sets of a font's measures fitting columns to their cells has made.
qint64 tableFontMeasuresMadeForTest();

// The cell, row, column, or whole table the cursor is in selected.
enum class TableUnit { Cell, Row, Column, Table };
void selectInTable(WriteDoc &doc, QTextCursor &c, TableUnit unit);

// Moves the table (the innermost one) that the position `tablePosition` is in to just before the paragraph at `to`, which must be outside every table. One step that undoes;
// the table is selected afterward (`c`). The table keeps its cells' words, formatting, shading, and borders. False (nothing done, and `tableNotice` says why) where `to` is in a
// table, or is the table's own place, or is where the story is locked.
bool moveTable(WriteDoc &doc, QTextCursor &c, int tablePosition, int to);

// Moves the table the caret is in up past the paragraph before it, or down past the one after it (the keyboard's way of moving a table). One step that undoes; the table is
// selected afterward. False (and `tableNotice` says why) when there is no paragraph outside a table in that direction.
bool moveTableByParagraph(WriteDoc &doc, QTextCursor &c, bool up);
bool canMoveTableByParagraph(WriteDoc &doc, const QTextCursor &c, bool up);
// What moving the table the caret is in up or down past one paragraph would do, from one look at the paragraphs just before and after the table: the place before which it would go
// (-1: it can't), why not (a notice that is true), and the place of the table's first paragraph. For a caret that is not in a table, both directions say nothing.
struct TableMoveRoom {
    int first = -1, upTarget = -1, downTarget = -1;
    QString upWhy, downWhy;
};
TableMoveRoom tableMoveRoom(WriteDoc &doc, const QTextCursor &c);
// For tests of cost: how many looks were taken, and how many paragraphs they looked at.
qint64 tableMoveLooksForTest();
qint64 tableMoveBlocksLookedAtForTest();

// The cells the selection covers are made one (the text of each in turn; empty cells add no paragraph), or one cell is made columns by rows cells.
bool canMergeCells(WriteDoc &doc, const QTextCursor &c);
bool mergeCells(WriteDoc &doc, QTextCursor &c);
bool canSplitCell(WriteDoc &doc, const QTextCursor &c);
bool splitCells(WriteDoc &doc, QTextCursor &c, int columns, int rows);

// Borders: the sides of the selected cells as a whole (top, left, bottom, right), or between them (inside).
namespace BorderSide {
enum : int { Top = 1, Left = 2, Bottom = 4, Right = 8, InsideH = 16, InsideV = 32, Outside = 15, Inside = 48, All = 63 };
}
void setBorders(WriteDoc &doc, QTextCursor &c, int sides, const flow::TableLine &line);
// The border painter: each (cell, side) has the line put on it, or taken off with a line that is not visible. `cell` is the place in the story of the
// cell's first paragraph (flow::TableFragment::CellBox::from), `side` one of BorderSide::Top, Left, Bottom, and Right. The cells are those of the table the first
// one is in, at `depth` cells deep (-1: the innermost; a cell that begins with a table inside it has its first paragraph in that one, so the outer table says its depth); one step that undoes. `story`: the header's or the footer's story the cells are in (none: the text's); any other story is turned down. False (nothing done) when nothing was changed. Changes of borders are not recorded as tracked changes, as the Borders commands are not.
struct BorderEdge {
    int cell = 0;
    int side = 0;
};
bool paintBorderEdges(WriteDoc &doc, const QVector<BorderEdge> &edges, const flow::TableLine &line, int depth = -1, QTextDocument *story = nullptr);
// Shading of the selected cells (an invalid color: none).
void setShading(WriteDoc &doc, QTextCursor &c, const QColor &fill);
// The nine positions of text in a cell: across as the paragraphs' alignment, down as the cell's.
void setCellAlignment(WriteDoc &doc, QTextCursor &c, Qt::Alignment across, flow::CellAlign down);
// Turns the text of the cells selected (or the cell the caret is in): across, from the top down, or from the bottom up. One step that undoes.
void setCellTextDirection(WriteDoc &doc, QTextCursor &c, flow::CellDirection direction);
// Whether the text of any cell selected (or of the cell the caret is in) runs another way than across.
bool hasTurnedText(WriteDoc &doc, const QTextCursor &c);

// Size: the width of the selected columns, the height of the selected rows (0: as tall as the cells need), the columns or the rows made equal, and the fit.
void setColumnWidth(WriteDoc &doc, QTextCursor &c, double points);
void setRowHeight(WriteDoc &doc, QTextCursor &c, double points, bool exact);
// The whole table made that wide (points), every column in the same proportion.
void setTableWidth(WriteDoc &doc, QTextCursor &c, double points);
void distributeColumns(WriteDoc &doc, QTextCursor &c);
void distributeRows(WriteDoc &doc, QTextCursor &c);
void fitTable(WriteDoc &doc, QTextCursor &c, TableFit fit);

// Table Properties.
// The farthest a table's place is kept from where it is measured from (a distance in points, either way), and the most room the text keeps from it.
constexpr double kMostTablePlaceDistance = 10000;
// The place a table gets when the text is set to go round it: from the margin at the left, from the text down, a little in from the text on either side.
flow::TableData::Place defaultTablePlace();
// The place as the table keeps it: distances inside the most kept, to a twentieth of a point, and no offset where the place is by an alignment (the file has no offset then).
flow::TableData::Place keptTablePlace(const flow::TableData::Place &place);
bool sameTablePlace(const flow::TableData::Place &a, const flow::TableData::Place &b);
// A table with text around it pulled by `delta` points (by its move handle): the pull kept so the table (`table`, where it is drawn on its page) stays within `bound` (a table that is
// outside it, or bigger, goes no farther out), and the place that gives it: a distance from the anchors the layout measures from (`from`, which the fragment has), where it is drawn.
QPointF keptTablePull(const QPointF &delta, const QRectF &table, const QRectF &bound);
flow::TableData::Place pulledTablePlace(const flow::TableData::Place &was, const QPointF &delta, const QRectF &table, const QRectF &bound, const flow::TableFragment::PlacedFrom &from);
// Whether a drawn table is one a pull can set: set at a place by its own properties (not by its paragraphs' frames), and `position` is not in a table inside it. Reads only what the layout holds.
bool tablePullable(const flow::TableFragment &fragment, int position);
// The table at `position` set at `now`, as one step, when it still has the place `was` (another window may have changed it) and the layout sets it at a place. False when it was not.
bool setTablePlace(WriteDoc &doc, QTextCursor &c, int position, const flow::TableData::Place &was, const flow::TableData::Place &now);
// Whether the layout can set a table at a place: one of the body text of the page, not in a header, a footer, a footnote, an endnote, a text box, or another table (`depth` is how many tables it is inside).
bool tableFloatsAt(WriteDoc &doc, const QTextDocument *story, const QTextBlock &block, int depth);

struct TableProps {
    // the table
    flow::TableData::Align align = flow::TableData::Align::Left;
    double indent = 0;
    enum class Width { Auto, Points, Percent } widthKind = Width::Auto;
    double width = 0;                   // points, or percent
    bool fixedLayout = false;
    QMarginsF margins;                  // default cell margins
    double spacing = 0;
    QString altTitle, altText;
    bool decorative = false;            // Mark as Decorative: the table adds nothing a screen reader should read (its alt text is taken off)
    QString style;
    int look = 0;                       // 0x20 header row, 0x40 total row, 0x80 first column, 0x100 last column, 0x200 no banded rows, 0x400 no banded columns
    // the row the selection starts in
    double rowHeight = 0;
    bool rowExact = false, cantSplit = false, header = false;
    // the column and the cell
    double columnWidth = 0;
    double columnPercent = 0;           // set by the caller with a new columnWidth when the person gave the width as a percent of the table: the cells say it so (tcW in percent)
    double gridWidth = 0;               // (the columns' widths together; not set by setTableProps)
    flow::CellAlign valign = flow::CellAlign::Top;
    bool noWrap = false;
    bool fitText = false;               // the text of each line of the cell is spaced to fill the cell's width (w:tcFitText)
    flow::CellDirection direction = flow::CellDirection::Horizontal;
    bool wrapAround = false;            // the table is set at a place with the text going round it (w:tblpPr)
    // Where a table that wraps goes (what the table keeps of its file's w:tblpPr and w:tblOverlap); a table that does not wrap has the usual place, which turning wrapping on gives it.
    flow::TableData::Place place = defaultTablePlace();
    bool canFloat = true;               // false for a table the layout does not set at a place (tableFloatsAt), or one its paragraphs' frame settings place
    bool placedByFrames = false;        // the place is the paragraphs' frame settings, not the table's own (w:tblpPr): it shows as around, and is not changed here
    bool placeLeftOutOfRtf = false;     // the table has a place that the .rtf the program writes does not hold (set by its frames, a table in a table, or no w:tblpPr of its own to write)
    bool operator==(const TableProps &o) const;
};
TableProps tablePropsAt(WriteDoc &doc, const QTextCursor &c);
// The properties that differ between `was` and `now` are applied to the table, the rows, the columns, and the cells the selection is in.
void setTableProps(WriteDoc &doc, QTextCursor &c, const TableProps &was, const TableProps &now);
// The table's style (a built-in one is added to the document when it lacks it), and the options: which of the look's bits are set.
void setTableStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId);
// The tables that have one of these styles made again from the style sheet as it is (after a table style changed), as part of the step in progress.
void restyleTablesOfStyles(WriteDoc &doc, const QSet<QString> &styleIds);
void setTableLook(WriteDoc &doc, QTextCursor &c, int mask, bool on);

// ---- Convert, split, sort, and formulas

// How the text that becomes a table is cut into cells, and how a table's cells are told apart in the text it becomes.
enum class TextSeparator { Paragraphs, Tabs, Commas, Other };
// The paragraphs the selection touches (the cursor's paragraph, with no selection) become the rows of a table: each is cut into cells at the separator (`other` is the character for
// Other); with Paragraphs each paragraph is a cell and `columns` of them make a row. The table has as many columns as the most cells of a row (at least `columns`). The words keep their
// formatting. False (nothing done) for text that is in a table, or that has too many cells.
bool canConvertTextToTable(WriteDoc &doc, const QTextCursor &c);
bool convertTextToTable(WriteDoc &doc, QTextCursor &c, TextSeparator separator, QChar other, int columns);
// The table the cursor is in (not one that has a table in a cell) becomes paragraphs: each row is one paragraph with its cells' words between the separator (Paragraphs: each
// paragraph of the cells stays one).
bool convertTableToText(WriteDoc &doc, QTextCursor &c, TextSeparator separator, QChar other);
// The table is cut in two above the row the cursor is in, with an empty paragraph between them. False for the first row, and where a cell that is joined down goes across the cut.
// Whether splitTable would cut the table the cursor is in (not at its first row, and not through a cell that is joined down).
bool canSplitTable(WriteDoc &doc, const QTextCursor &c);
bool splitTable(WriteDoc &doc, QTextCursor &c);
// Sort the rows by up to three columns. The selected rows are sorted when the selection takes more than one row, else the whole table (but the first row, with `header`). The
// text of the cells moves; what belongs to a cell (its shading and borders) stays where it is.
struct TableSortKey {
    enum class Kind { Text, Number, Date } kind = Kind::Text;
    int column = 0;                     // from 0
    bool ascending = true;
};
bool sortTableRows(WriteDoc &doc, QTextCursor &c, const QVector<TableSortKey> &keys, bool header);
// The numbers in the cells a name of a formula stands for in the table that the position is in: "A1" (column letters, row number), "A1:B3", or ABOVE, BELOW, LEFT, RIGHT (the
// cells that have numbers, up to the first empty one). None when the position is not in a table or the name is not one.
std::optional<QVector<double>> tableCellValues(WriteDoc &doc, int position, const QString &name, qint64 *scanned = nullptr, QTextDocument *story = nullptr);

// The cells of the table that has the position `first`, in the rows from the one that has `first` to the one that has `last`: each cell's first grid column and how many it takes, and the
// stretches of paragraphs that are its own (a table nested in it is not), as places from the start of a stretch's first paragraph to the end of its last one's text. The grid has `*columns`
// columns. False, with nothing given, when `first` is in no table, `last` is not in the same one, the story is not the document's text, or the rows hold more than `mostCells` cells.
struct GridCell {
    int col = 0, span = 1;
    QVector<QPair<int, int>> stretches;
};
bool gridCellsBetween(WriteDoc &doc, QTextDocument *story, int first, int last, int mostCells, int *columns, QVector<GridCell> *out);

// A selection from `from` to `to` that takes in whole cells of one table, in one or more adjacent columns and one or more rows (a cell or a column selected, or a drag across cells), as a part
// for table columns: the first and last grid column (from zero), the places the marks go (the start of the first selected cell's text, the end of the last one's), and the stretch of paragraphs of each
// selected cell. False, with nothing given, when the selection is in one cell or none, reaches outside one table, is not a full rectangle (a merged cell reaches out of it, or a row lacks cells
// there), has a table nested in a selected cell, or its rows hold more than `mostCells` cells (what gridCellsBetween counts).
struct ColumnPick {
    int colFirst = 0, colLast = 0, startAt = 0, endAt = 0;
    QVector<QPair<int, int>> stretches;
};
bool selectedColumnPart(WriteDoc &doc, QTextDocument *story, int from, int to, int mostCells, ColumnPick *out);

} // namespace jp::write
