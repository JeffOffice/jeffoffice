#pragma once
// The grid as a widget: a scrolling view of the sheet (GridSheet) drawn by GridPainter, with the selection and the keys and mouse that change it (Navigator), the numbers of the
// selection for the status bar (StatsWalk), and zoom. It holds no cells; the window gives it the data. Scrolling by a row or a column at 100% moves the pixels already on the
// screen and draws only the strip that is left, so a frame costs the cells in a row, not those on the screen. Work that may be long (the edge of the data a Ctrl and an arrow
// look for, the numbers of a whole column) is done a few milliseconds at a time between events.

#include "core/export.h"
#include "grid/gridsheet.h"
#include "grid/overlay.h"
#include "grid/painter.h"
#include "grid/selection.h"
#include "grid/stats.h"
#include "grid/textwalk.h"
#include "text/composingtext.h"

#include <QAbstractScrollArea>
#include <QPointer>
#include <QInputMethodEvent>
#include <QElapsedTimer>
#include <QTimer>

#include <functional>
#include <memory>
#include <vector>

namespace jp::grid {

class JO_COMMON_EXPORT GridView : public QAbstractScrollArea {
    Q_OBJECT
public:
    // Whether a key with these modifiers and this text begins an entry in the cell: one that prints, and is not a shortcut. Ctrl (and Cmd on a Mac) with a character is a shortcut. AltGr,
    // which gives the characters some keyboards have on their letters, arrives as Ctrl and Alt together (Windows); on a Mac, Option gives them, and Cmd with Option is a shortcut.
    // `macKeyboard` says which of the two the keys are of (the platform's, as the grid asks it).
    static bool keyBeginsAnEntry(Qt::KeyboardModifiers modifiers, const QString &text, bool macKeyboard);
    explicit GridView(QWidget *parent = nullptr);
    ~GridView() override;

    GridSheet &sheet() { return m_sheet; }
    const GridSheet &sheet() const { return m_sheet; }
    GridPainter &painter() { return *m_painter; }
    // Gives the view the sheet to show; its geometry (sizes, frozen panes, zoom, where it was scrolled to) is the file's. With `keepView`, what the person has done (the scroll, the
    // zoom, the selection) is kept instead, for the same sheet read whole after its first rows were shown.
    void setData(const GridData &data, bool keepView = false);

    // What the person has done to the view: where it is scrolled, the zoom, the panes held, the gridlines and headings, and the selection.
    struct ViewState {
        Selection selection;
        qint64 scrollX = 0, scrollY = 0;
        qint64 frozenRows = 0, frozenCols = 0;   // where the frozen part ends, from the first row and column of the sheet
        qint64 skipRows = 0, skipCols = 0;       // and the rows and columns before where it begins, which are out of sight
        qint64 splitW = 0, splitH = 0;           // the bars of a split (in the grid's units, 0 for none); the held counts are then where the part that scrolls was split from
        double zoom = 1.0;
        bool gridlines = true, headings = true, showZeros = true;
        bool valid = false;
    };
    ViewState viewState() const;
    void setViewState(const ViewState &state);
    // Rows or columns of the sheet were put in or taken out (its cells already are): the picture follows in place. The sizes move with their lines; the selection follows the cells it was
    // on (rows put in at the selection are selected, as the lines taken out of it are replaced by the lines that move up); the part that scrolls stays at the row (column) it began at; and
    // only what the edit changed is drawn again (the lines from the one before the first changed to the end of the window; nothing for an edit below the window). False, with nothing
    // changed, when the sheet has to be shown again with setData.
    bool followEdit(const jp::office::sheet::StructEdit &edit);
    // What the paints have drawn, for a test: the rectangle the last asked for, and the pixels of all of them.
    QRect lastPaintRect() const { return m_lastPaintRect; }
    qint64 paintedPixels() const { return m_paintedPixels; }
    // Everything drawn since the log was cleared, as a region.
    // The rectangle the last followEdit asked to have drawn (empty for none).
    QRect lastEditBand() const { return m_lastEditBand; }
    QRegion paintedRegion() const { return m_paintedRegion; }
    void clearPaintedRegion() { m_paintedRegion = QRegion(); }

    double zoom() const { return m_sheet.layout().zoom(); }
    void setZoom(double zoom);
    // Zooms (in whole percents, between the least and the most) so that the block of cells fills the window, and scrolls to put its top left corner at the corner of the window; false if the block
    // has no size (all its rows or columns are hidden).
    bool zoomToRange(qint64 row1, qint64 col1, qint64 row2, qint64 col2);
    bool showGridlines() const { return m_gridlines; }
    // Zeros shown or hidden on the sheet in view (the sheet view's showZeros).
    bool showZeros() const { return m_sheet.showZeros(); }
    void setShowZeros(bool on);
    void setShowGridlines(bool on);
    // The color the gridlines are drawn in (a view setting, not the sheet's).
    QColor gridlineColor() const { return m_gridColor; }
    // A picture tiled behind the cells (the sheet's background): the file's bytes, decoded within the bounds every picture is held to (null for none, or one that can't be made). It is drawn on the
    // screen only: a page that is printed or made into a PDF is painted without it.
    void setBackgroundPicture(const QByteArray &image);
    bool hasBackground() const { return !m_background.isNull(); }
    double backgroundScale() const { return m_backgroundScale; }   // (how much larger than the held picture the picture is: 1 unless it is over 2,400 pixels a side)
    void setGridlineColor(const QColor &color);
    // The sheet reads from the right (column A at the right edge): the grid is laid out and drawn mirrored. (Set when a sheet is shown; the data's own view says it first.)
    void setRightToLeft(bool on);
    // The sheet's rules of conditional formatting were changed: they are read again and the cells drawn.
    void conditionalFormatsChanged();
    bool showHeadings() const { return m_headings; }
    void setShowHeadings(bool on);
    // Shows the formulas of the cells in place of their results (or the results again). The columns with formulas are widened to show them whole, up to a limit, while they are shown; the
    // widths the sheet has are put back when they are not (a view change, not saved).
    void setShowFormulas(bool on);
    // Sizes this window gives columns and rows over the workbook's (a workbook open for reading only: what the person sees, never the workbook's). In the grid's pixels at 100%; kept for
    // each sheet, put over the workbook's sizes at every refresh. A size the workbook already has is no override.
    struct ViewSizes {
        std::map<qint64, int> cols, rows;
        bool empty() const { return cols.empty() && rows.empty(); }
    };
    void setViewSizes(bool column, qint64 first, qint64 last, int pixels);
    const std::map<int, ViewSizes> &viewSizes() const { return m_viewSizes; }
    void clearViewSizes();
    // Formulas were typed (or changed) in these cells: while the formulas show, a column is widened to the longest of them if it is not wide enough. Nothing else is measured.
    void formulaCellsChanged(const std::vector<std::pair<quint32, quint32>> &cells);
    // The first rows and columns held in place, now (a view change, not saved).
    void setFrozen(qint64 rows, qint64 cols);
    // Freezes as people expect: the rows from the first one in view down to (but not including) `row` stay in place, and the columns from the first in view to `col`; rows and columns
    // scrolled out of sight before them stay out of sight, and the part that scrolls begins at `row` and `col`. A row at or above the first in view freezes no rows (and the sheet is
    // left scrolled as it was); likewise columns.
    // What a point on the screen is over: 1 a column header, 2 a row header, 0 anything else.
    int headerAtGlobal(const QPoint &globalPos) const;
    void freezeAt(qint64 row, qint64 col);
    // Freezes the first row in view (and keeps the columns frozen), the first column in view (and keeps the rows), or lets everything go (the sheet stays scrolled as it was).
    void freezeTopRow();
    void freezeFirstColumn();
    void unfreeze();
    // Split panes: the bars are put at the top left of the cell (none in a direction where the cell is in the first row or column in view; none at all, no split, when it is in both), and
    // the view is cut in two or four parts that scroll on their own along their axis. Held rows and columns are let go first (a view has one or the other).
    void splitAt(qint64 row, qint64 col);
    // Takes away both bars, or the one that cuts the rows (`rows`) or the columns; the part that scrolls is what is left in view.
    void removeSplit(bool rows = true, bool cols = true);
    bool isSplit() const { return m_sheet.layout().isSplit(); }
    // Scrolls the top part (or the left part) by whole rows (columns), the other parts staying; false if there is no split to scroll.
    bool scrollSplitPart(bool rows, int count);
    // Split boxes: a small box at the top of the vertical scroll bar (it makes or moves the bar that cuts the rows) and at the left end of the horizontal one (the columns), dragged with the
    // mouse; there are none until asked for. A bar made by a box is moved by its box or by the bar itself, and taken away by a double click on the bar.
    void setSplitBoxes(bool on);
    bool splitBoxes() const { return m_splitBoxes; }
    QWidget *splitBox(bool rows) const { return rows ? m_boxRows.data() : m_boxCols.data(); }   // (null when there are none, or a style draws its scroll bars over the sheet and has no place for them)
    void splitBoxPress(bool rows);
    void splitBoxMove(bool rows, const QPoint &viewportPos);   // (the pointer, in the view's own coordinates)
    void splitBoxRelease();
    // The first row and column that are shown in the grid's top left: the frozen part's, or if there is none the part that scrolls's.
    qint64 firstRowInView() const;
    qint64 firstColInView() const;

    const Selection &selection() const { return m_selection; }
    void setSelection(const Selection &s);
    void selectCell(qint64 row, qint64 col);
    // A range, from its first cell to its last (a merged range at an edge taken whole); whole rows, whole columns, and everything.
    void selectRange(qint64 row1, qint64 col1, qint64 row2, qint64 col2);
    void selectRows(qint64 from, qint64 to);
    void selectColumns(qint64 from, qint64 to);
    void selectAll();
    // The block of cells around the cursor (Ctrl+Shift+*); false if there is none.
    bool selectCurrentRegion();
    // End mode (the key End, then an arrow goes to the edge of the data): whether it is on. The window shows it in the status bar.
    bool endMode() const { return m_endMode; }
    // The address of the cell with the cursor ("B7"; a merged range's first cell), and its text as the formula bar shows it: its formula, or what it holds. rangeName() is what
    // is selected ("A1:C5", "A:C", "2:4", or the cell's address).
    QString selectionName() const;
    QString rangeName() const;
    QString activeCellText() const;
    // The cells of the selection as tab-separated text (what is shown in them), for the clipboard; empty, with `tooMany` set, past a million cells. All at once: for a large
    // selection copyWalk() is the way (a walk to be stepped a little at a time; null when the selection holds nothing).
    QString selectionAsText(bool *tooMany = nullptr) const;
    std::unique_ptr<TextWalk> copyWalk() const;
    // The text of the numbers of the selection for the status bar ("" when there are none to show); empty while they are being added up.
    QString statsText() const { return m_statsText; }
    // Which numbers the status bar shows of the selection (jp::grid::StatChoice added together); the text is made again.
    void setStatChoices(int choices);
    int statChoices() const { return m_statChoices; }

    // Scrolls so that the cell is in view; true if it moved.
    bool ensureVisible(qint64 row, qint64 col);
    // The same for a whole row, up or down only, and for a whole column, sideways only. Where it is hidden, the next one that shows is.
    bool ensureRowVisible(qint64 row) { return ensureLineVisible(true, row); }
    bool ensureColumnVisible(qint64 col) { return ensureLineVisible(false, col); }
    // The shown rows that are whole in the part of the grid that scrolls (at least one): what Page Down moves by.
    int wholeRowsInView() const;
    void invalidateValues();
    // Values the calculation worked out for cells of a sheet were put in the store the grid reads: when the sheet is the one in view, the texts of those cells are made again and the
    // part of the screen they are in is drawn again (the whole of it, if there are many), and the numbers of the selection are worked out again if one of them is in it. True if
    // the cell with the cursor is one of them (what the formula bar says of it is new). Cost is in proportion to the items.
    bool valuesChanged(int sheetIndex, const std::vector<ValueStore::Item> &items);   // values (or formats) changed: draw again

    // For measuring: the time of each paint, in milliseconds, since the last clear; and the work the last paint did.
    // How long each paint took (milliseconds, by the wall and by the thread's own processor time, which another program using the machine does not change).
    const std::vector<double> &paintTimes() const { return m_paintTimes; }
    const std::vector<double> &paintCpuTimes() const { return m_paintCpuTimes; }
    void clearPaintTimes()
    {
        m_paintTimes.clear();
        m_paintCpuTimes.clear();
    }
    const PaintStats &lastPaintStats() const { return m_painter->stats(); }
    // Scrolls done by moving the pixels already on the screen (and drawing the strip they left), and by drawing the window again: counted, so that a test can see which a scroll was
    // on a window system that may not move pixels (the strip is then drawn as part of a larger piece).
    qint64 blitScrolls() const { return m_blits; }
    qint64 fullScrolls() const { return m_fullScrolls; }
    // True while a walk for the edge of the data or the numbers of a selection is going on.
    bool busy() const { return m_jump || m_statsWalk; }

    // ---- for a window that edits
    // Where a cell is in the view, in the viewport's pixels (a merged range's whole rectangle for a cell in one); empty if the cell is scrolled out of sight.
    QRect cellRect(qint64 row, qint64 col) const;
    // The moves that follow an entry, as the keys make them: Enter and Shift+Enter (down and up, through the cells of a selection), Tab and Shift+Tab (right and left), and an arrow.
    void moveAfterEnter(bool up);
    void moveAfterTab(bool back);
    void moveAfterArrow(int dRow, int dCol);
    // The fill handle: the small square at the corner of a selection of cells, in the viewport's pixels (empty when there is none to drag). Dragging it over cells (along one row or one
    // column) and letting go asks for a fill: the block it began from, and the block with the cells it reached.
    QRect fillHandleRect() const;
    // The cells that were copied or cut have a dashed border that moves; none to show with an empty range (clearCopyBorder).
    void setCopyBorder(const GridRange &range);
    void clearCopyBorder();
    bool hasCopyBorder() const { return m_copyBorder.row1 >= 0; }
    GridRange copyBorder() const { return m_copyBorder; }
    // The cell with the cursor offers a list to choose from (a rule of validation): a small button at the right edge of it opens the list (dropDownRequested), as Alt+Down does. -1 for none.
    void setDropDownCell(qint64 row, qint64 col);
    QRect dropDownRect() const;       // the button, in the viewport's pixels (empty when the cell is out of sight or too narrow)
    QRect dropDownCellRect() const;   // and the cell it is on
    // Cells marked as what a search found (Go To Special): tinted over the cells, apart from the selection. An empty list takes the marks away.
    // ---- notes (gridview_notes.cpp)
    // A note that is shown all the time: the cell it is on, and its words (drawn in a box beside the cell, for those in view).
    struct ShownNote {
        qint64 row = 0, col = 0;
        QString text;
        bool placed = false;   // `box` is where the box is (else it is drawn beside the cell, as large as its words need)
        QRect box;             // from the cell's top left, in pixels at 100%: where the box is and how large
    };
    // The cells that have notes (sorted by row, then column; each is `(row << 32) | col`): a small mark is drawn in the corner of each that is in view.
    void setNoteCells(std::vector<quint64> sortedKeys);
    size_t noteCellCount() const { return m_noteCells.size(); }
    // How many boxes of shown notes have been laid out so far (for tests: a box is laid out once for a zoom, not at every paint).
    qint64 shownNoteLayouts() const { return m_shownLayouts; }
    // Whether the small mark in the corner of a cell with a note is drawn (the notes that are shown all the time are drawn either way).
    void setNoteMarks(bool on) { if (m_noteMarks == on) return; m_noteMarks = on; viewport()->update(); }
    bool noteMarks() const { return m_noteMarks; }
    void setShownNotes(std::vector<ShownNote> notes);
    // The cell the pointer is on (-1 for none), and the place a note about it is to appear (the cell's right edge, in the viewport's pixels).
    qint64 hoverRow() const { return m_hoverRow; }
    qint64 hoverCol() const { return m_hoverCol; }
    QRect cellRectAt(qint64 row, qint64 col) const { return cellRect(row, col); }
    // The box of a shown note as it is drawn now (in the viewport's pixels; empty if the note is not shown or its cell is out of sight), and the one picked (clicked: it has handles to
    // size it by, and is moved by dragging it; -1 for none).
    QRect shownNoteRect(qint64 row, qint64 col) const;
    void pickShownNote(qint64 row, qint64 col);
    bool hasPickedNote() const { return m_pickRow >= 0; }
    qint64 pickedNoteRow() const { return m_pickRow; }
    qint64 pickedNoteCol() const { return m_pickCol; }
    // The handles of the picked note's box (eight, numbered from the top left corner round the box: corner, edge, corner, edge, ...), in the viewport's pixels.
    QRect noteHandleRect(int handle) const;
    // Moving and sizing a shown note's box with the keys, for a person who does not use a pointer: the arrow keys move the box by a step (Shift with an arrow sizes it, Ctrl makes the steps
    // fine), Enter keeps it (noteBoxRequested, as a drag does), and Escape, a click, or the note changing gives it up. `noteKeysChanged` is sent at every step and at the end. False (and
    // nothing begins) if the note is not shown and in view. `noteKeysBox` is the box now, from the cell's top left, in pixels at 100%.
    // Beginning again while the keys have the box does nothing (what was moved is kept as it is). No key that is not the box's reaches the sheet meanwhile, and none of them is said twice: a key
    // that repeats (held down) is said when it is let go.
    bool beginNoteKeys(qint64 row, qint64 col);
    void endNoteKeys(bool keep);
    bool inNoteKeys() const { return m_noteKeys; }
    QRect noteKeysBox() const { return m_noteKeyRel; }
    // The key that makes the steps fine (Ctrl; on a Mac, where Qt's Control is the Command key and Command with an arrow is the sheet's, it is Option).
    static Qt::KeyboardModifier noteFineModifier();
    // For tests: the choice of the other platform (NoModifier gives this platform's back).
    static void forceNoteFineModifier(Qt::KeyboardModifier m);
    enum class NoteKeys { Began, Moved, Kept, GivenUp };

    // Several ranges selected (Ctrl with a click or a drag adds one): the selection's own range is the last one added (where the cursor is), and these are the ones before it. Any other change of
    // the selection leaves one range. A command that works on the selection but not on several ranges asks `hasSeveralRanges`.
    const std::vector<GridRange> &extraRanges() const { return m_extra; }
    bool hasSeveralRanges() const { return !m_extra.empty(); }
    // Every selected range: the earlier ones, then the selection's own.
    std::vector<GridRange> allRanges() const;
    // Selects the ranges (the last is the selection's own, the cursor at its first cell); empty ones are left out.
    void selectRanges(const std::vector<GridRange> &ranges);
    void setMarks(const std::vector<GridRange> &ranges);
    const std::vector<GridRange> &marks() const { return m_marks; }
    // Notes over the cells while a person checks formulas: cells outlined as circular, and arrows from the cells a formula reads to the formula (or from a cell to the formulas that read
    // it). An arrow starts at a cell or a block (a dot where it starts) and ends at a cell (the head); an end that is on another sheet is a small sheet icon beside the other end. The
    // notes are not the sheet's. At most kMaxCheckArrows arrows and kMaxCheckCircles outlined cells are kept.
    struct CheckArrow {
        GridRange from;                   // the cell or block it starts at (ignored with fromOtherSheet)
        qint64 toRow = 0, toCol = 0;      // the cell it ends at (ignored with toOtherSheet)
        bool fromOtherSheet = false;      // it starts on another sheet: an icon stands for the start, beside the end
        bool toOtherSheet = false;        // it ends on another sheet: an icon stands for the end, beside the start
    };
    static constexpr size_t kMaxCheckArrows = 2000;
    static constexpr size_t kMaxCheckCircles = 10000;
    void setCheckMarks(std::vector<GridRange> circles, std::vector<CheckArrow> arrows);
    // Notes over cells that a check found: a red oval round each cell with data that a rule does not allow, and a small green triangle in the corner of each cell with a problem found by Error
    // Checking. At most kMaxCellFlags of each are kept.
    static constexpr size_t kMaxCellFlags = 10000;
    void setCellFlags(std::vector<GridRange> invalid, std::vector<GridRange> corners);
    const std::vector<GridRange> &invalidCircles() const { return m_invalidCircles; }
    const std::vector<GridRange> &errorCorners() const { return m_errorCorners; }
    const std::vector<CheckArrow> &checkArrows() const { return m_checkArrows; }
    const std::vector<GridRange> &checkCircles() const { return m_checkCircles; }
    // Buttons on cells (the drop-downs of a filter's header row): one at the bottom right of each cell, drawn as a funnel when `filtered`, with an arrow up or down when the cells are sorted
    // by it (`sort` 1 or -1). A click on one is told by headerButtonClicked instead of selecting the cell. At most kMaxHeaderButtons.
    struct HeaderButton {
        qint64 row = 0, col = 0;
        bool filtered = false;
        int sort = 0;
    };
    static constexpr size_t kMaxHeaderButtons = 16384;
    void setHeaderButtons(std::vector<HeaderButton> buttons);
    size_t headerButtonCount() const { return m_headerButtons.size(); }
    // The filter button on the cell, or null (what a screen reader is told about the cell).
    const HeaderButton *headerButtonAt(qint64 row, qint64 col) const;
    // Plain words about a cell that only the window knows (it has a note, a link, a list of choices), as a screen reader is told them; asked only for the cell being read.
    using CellFacts = std::function<QStringList(qint64 row, qint64 col)>;
    void setCellFacts(CellFacts facts) { m_cellFacts = std::move(facts); }
    QStringList cellFacts(qint64 row, qint64 col) const { return m_cellFacts ? m_cellFacts(row, col) : QStringList(); }
    // How many times the view told a screen reader something (for a test: none while no screen reader is attached).
    qint64 accessibleEventsForTest() const { return m_accessEvents; }
    // The window has finished showing a sheet: when it is another than the last, a screen reader is told its name and the cell with the cursor. Nothing, at no cost, while none is attached.
    void announceSheetShown();
    void countAccessibleEvent() const { ++m_accessEvents; }
    QRect headerButtonRect(qint64 row, qint64 col) const;   // in the viewport's pixels; empty when the cell is out of sight or too small
    // Lines where the pages of a printed sheet begin: a horizontal line above row `before` across the columns `from` to `to` (a row break), or a vertical line left of column `before`
    // across the rows `from` to `to`; a break a person set is drawn solid and one the program worked out dashed. Each list is in order of `before`. Drawn over the cells, clipped to
    // what shows; none of it is the sheet's.
    struct PageBreakLine {
        qint64 before = 0, from = 0, to = 0;
        bool manual = false;
    };
    void setPageBreaks(std::vector<PageBreakLine> rows, std::vector<PageBreakLine> cols);
    const std::vector<PageBreakLine> &pageBreakRows() const { return m_breakRows; }
    const std::vector<PageBreakLine> &pageBreakCols() const { return m_breakCols; }
    bool hasPageBreaks() const { return !m_breakRows.empty() || !m_breakCols.empty(); }
    // The sheet shown as the pages it prints on: the cells that print as they are and the rest shaded, each page numbered over its cells, the lines where pages begin and the edges of the
    // printed blocks (`areas`) grabbed and dragged. A page is the block of cells it prints (its number is what its fields show). Nothing here is the sheet's; the window gives the lists
    // and does what a drag asks for. With `editRows` (`editCols`) off (breaks set by hand are not used in a direction the sheet is fitted to a number of pages) the lines across the rows (the columns) cannot be dragged, and with both off, nor can the edges.
    struct BreakPage {
        qint64 row1 = 0, row2 = -1, col1 = 0, col2 = -1;
        int number = 1;
    };
    void setBreakView(bool on);
    bool breakView() const { return m_breakView; }
    void setBreakPages(std::vector<GridRange> areas, std::vector<BreakPage> pages, bool editRows, bool editCols);
    const std::vector<GridRange> &breakAreas() const { return m_breakAreas; }
    // What is under a point of the viewport in the break view: a line where a page begins, or an edge of a printed block (0 top, 1 bottom, 2 left, 3 right).
    struct BreakGrab {
        enum class Kind { None, Line, Edge } kind = Kind::None;
        bool column = false;     // a line between columns
        qint64 before = 0;       // the row (column) the page begins at
        int area = -1, side = 0;
    };
    BreakGrab breakGrabAt(const QPoint &p) const;
    // Something drawn over the cells (the objects of a sheet) that also takes the clicks that land on it and the keys while it has something picked. Not owned: the owner takes it away
    // (setOverlay(nullptr)) before it is destroyed.
    void setOverlay(GridOverlay *overlay);
    GridOverlay *overlay() const { return m_overlay; }
    // The cells can be acted on (the usual): when not (a chart sheet, which shows a chart and no cells) there is no cell cursor, and a click, a key, a double click, and an input method
    // do nothing to the cells.
    void setCellsEnabled(bool enabled);
    bool cellsEnabled() const { return m_cellsEnabled; }
    // The fill handle at the corner of the selection and the drag of the selection's border (move or copy cells) are on; off, a drag only selects.
    void setDragEditing(bool on) { m_dragEditing = on; viewport()->update(); }
    bool dragEditing() const { return m_dragEditing; }
    // A dragged block let go with Alt held, with the pointer's place on the screen: the window says whether the pointer is over something that takes the block (another sheet's tab) and
    // does it (true), else the block is moved as any other drag.
    void setAltDropHandler(std::function<bool(const GridRange &source, bool copy, const QPoint &globalPos)> handler) { m_altDrop = std::move(handler); }
    // A hook asked before a click changes the selection: false, and the click is ignored (the window finishes an entry first, and does not go on when it can't).
    void setClickGuard(std::function<bool()> guard) { m_clickGuard = std::move(guard); }
    // A double click on a cell asks this first; true says it was taken (the cell is not edited).
    void setDoubleClickGuard(std::function<bool()> guard) { m_doubleClickGuard = std::move(guard); }
    // Asked first of a click on a cell (its row and column): true when it was used for something else (a cell pointed at while a formula is typed), and the click then does nothing more.
    void setPointGuard(std::function<bool(qint64, qint64)> guard) { m_pointGuard = std::move(guard); }
    // The cells a press, and a drag from it, point at while a formula is typed: a cell, a block, whole rows, or whole columns (a click on a header). Asked after the point guard; `first`
    // is for the press. True on a press when the cells were used (the press then begins a drag that asks again as it moves, and the selection stays where it was).
    struct PointSpan {
        enum class Kind { Cells, Rows, Columns } kind = Kind::Cells;
        GridRange range;
    };
    void setPointer(std::function<bool(const PointSpan &, bool first, Qt::KeyboardModifiers)> pointer) { m_pointer = std::move(pointer); }
    // The blocks drawn with colored borders (the cells a formula being typed names).
    void setPointMarks(std::vector<PointMark> marks);
    const std::vector<PointMark> &pointMarks() const { return m_pointMarks; }
    // A mark's border dragged moves its block, and its corner square dragged stretches it: told with the mark's id and the block it comes to (`final` when the button is let go).
    void setPointAdjuster(std::function<void(int, const GridRange &, bool)> adjuster) { m_pointAdjuster = std::move(adjuster); }
    // The cell Ctrl and an arrow go to from a cell, as on the sheet (the walk is made whole at once).
    // The cell an arrow goes to from a cell, as the cell cursor goes (over hidden rows and columns, a merged range in one step).
    // The block made larger until no merged range is half in it.
    GridRange expandMerges(GridRange range) const;
    void stepFrom(qint64 row, qint64 col, int dRow, int dCol, qint64 *toRow, qint64 *toCol);
    void edgeFrom(qint64 row, qint64 col, int dRow, int dCol, qint64 *toRow, qint64 *toCol);

Q_SIGNALS:
    void selectionChanged();
    // The selection is where the person left it: a key moved it, or the button was let go after a click or a drag (during a drag it is only changed).
    void selectionSettled();
    void endModeChanged(bool on);
    void zoomChanged(double zoom);
    void statsChanged(const QString &text);
    void contextMenuRequested(const QPoint &globalPos);
    // The pointer moved onto another cell (row and column -1 when it left the cells), and a cell was clicked (pressed and let go, without moving to another).
    void hoverCellChanged(qint64 row, qint64 col);
    void cellClicked(qint64 row, qint64 col, Qt::KeyboardModifiers modifiers);
    void viewChanged();   // the scroll, frozen panes, or what is shown changed
    void splitChanged();  // a split was made, a bar was moved, or a split was taken away
    // Something the rules of conditional formatting could not do for want of room (a limit): a sentence for the status bar, said once.
    void noticeRaised(const QString &text);
    // Keys that start an entry: a character that prints (with no Ctrl or Alt) is typed into the cell with the cursor in place of what it holds, and Backspace starts an entry with
    // nothing; F2 and a double click on a cell edit what it holds; Delete clears the selection.
    void typingStarted(const QString &text);
    void editRequested();
    void clearRequested();
    // The fill handle was dragged and let go: the block it began from, the block with the cells it reached, and whether Ctrl was held (a copy, not a series).
    void fillRequested(const jp::grid::GridRange &source, const jp::grid::GridRange &extent, bool ctrl);
    // The fill handle was double-clicked: the block it is on (to be filled down as far as the data beside it goes).
    void fillHandleDoubleClicked(const jp::grid::GridRange &source);
    // The selection's border was dragged and let go: the block, where it was dropped (the same size), and whether Ctrl was held (a copy, not a move).
    void moveRequested(const jp::grid::GridRange &source, const jp::grid::GridRange &target, bool copy);
    // The same with Shift held: the block is to be put between the cells (those in the way move over) and not on them.
    void moveInsertRequested(const jp::grid::GridRange &source, const jp::grid::GridRange &target);
    // A shown note's box was dragged (moved, or sized by a handle) and let go: its cell, and where the box is now (from the cell's top left, in pixels at 100%).
    void noteBoxRequested(qint64 row, qint64 col, const QRect &box);
    // The keyboard mode for a note's box began, went a step, or ended.
    void noteKeysChanged(jp::grid::GridView::NoteKeys what);
    // The button of a list was clicked, or Alt+Down was pressed on a cell that has one.
    void dropDownRequested();
    // Esc took away the dashed border of the cells that were copied or cut.
    void copyBorderCleared();
    // A button put on a cell (setHeaderButtons) was clicked.
    void headerButtonClicked(qint64 row, qint64 col);
    // The small green triangle in the corner of a cell (setCellFlags) was clicked; the cell is not selected by the click.
    void errorCornerClicked(qint64 row, qint64 col);
    // The border of a column (row) was dragged and let go: which, and the size it was given, in the grid's units at 100% (0 hides it).
    void resizeRequested(bool column, qint64 index, int size);
    // A double click on the border at the end of a column (row): fit it to what it holds.
    void fitRequested(bool column, qint64 index);
    // In the break view, a line where a page begins was dragged and let go: the row (column) it began at, and the row (column) it was let go at (-1: let go away from the printed cells, so it is
    // to be taken away).
    void breakMoveRequested(bool column, qint64 from, qint64 to);
    // An edge of a printed block was dragged and let go: which block, which side (0 top, 1 bottom, 2 left, 3 right), and the row (column) the edge is now at (the first row of the block for the
    // top, the last for the bottom).
    void printEdgeRequested(int area, int side, qint64 to);

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;
    bool focusNextPrevChild(bool) override { return false; }
    void inputMethodEvent(QInputMethodEvent *e) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void scrollContentsBy(int, int) override {}

private:
    class Nav;
    struct Widened {
        qint64 column;
        int from, to;
    };
    std::vector<Widened> m_widened;
    std::map<qint64, int> m_formulaFit;   // the width each column in view needed for its formulas, measured once for the sheet shown
    std::map<int, ViewSizes> m_viewSizes;   // by sheet
    std::map<int, ViewSizes> m_viewBase;    // the sizes the workbook gave the same places (what an override is measured against)
    void applyViewSizes();
    void applyFormulaFit(qint64 column, int wanted);   // the columns widened for the formulas shown: the width they had and the one they were given
    void applySheetView();
    void widenForFormulas();
    void layoutChanged();
    void updateScrollBars();
    void barsFollowData();   // (the bars when the cells in use reach further or less far)
    void scrollTo(qint64 x, qint64 y);
    bool ensureLineVisible(bool isRow, qint64 index);
    void scrollRows(int rows);
    void scrollColumns(int columns);
    void setSelectionInternal(const Selection &s, bool keepActiveInView = true);
    void showActive();
    void startJump(int dRow, int dCol, bool extend);
    void stepJump();
    void startStats();
    void stepStats();
    void updateHeaderWidth();
    void dragTo(const QPoint &p);
    PaintOptions paintOptions() const;
    // A sheet that reads right to left has its columns laid out as ever and drawn mirrored: everything inside the view is in the layout's places, and what comes in from the screen (the mouse, the
    // area to draw) and goes out to it (a rectangle to draw again, a cell's place) is mirrored at the edge. `mirror` is its own inverse.
    bool mirrored() const { return m_sheet.rightToLeft(); }
    QRect mirror(const QRect &r) const { return mirrored() && !r.isEmpty() ? QRect(viewport()->width() - r.right() - 1, r.top(), r.width(), r.height()) : r; }
    QPoint mirror(const QPoint &p) const { return mirrored() ? QPoint(viewport()->width() - 1 - p.x(), p.y()) : p; }
    QRegion mirror(const QRegion &region) const
    {
        if (!mirrored()) return region;
        QRegion out;
        for (const QRect &r : region) out += mirror(r);
        return out;
    }
    QRect cellRectInLayout(qint64 row, qint64 col, QRect *whole = nullptr, QRect *part = nullptr) const;   // (cut to the part of the grid that shows it; `whole` is the cell uncut, `part` that part)
    QRect fillHandleRectInLayout() const;
    // Whether the point is on the border of the selected block (a few pixels either side of its edge), where a drag moves the block.
    bool selectionBorderAtInLayout(const QPoint &lp) const;
    QRect dropDownRectInLayout() const;
    QRect headerButtonRectInLayout(qint64 row, qint64 col) const;
    std::vector<std::size_t> cutHeaderButtonCells() const;   // (the buttons whose cell the edge of its part of the grid cuts, by their place in the list)
    void redrawCutHeaderButtonCells(const std::vector<std::size_t> &cutBefore);
    void paintMarks(QPainter *painter, const QRect &clip);
    void paintNotes(QPainter *painter, const QRect &clip);
    void leaveEvent(QEvent *e) override;
    void paintChecks(QPainter *painter, const QRect &clip);
    bool headerButtonPress(const QPoint &layoutPoint);
    bool errorCornerPress(const QPoint &layoutPoint);
    bool borderAtInLayout(const QPoint &p, bool *column, qint64 *index) const;
    // The bar of a split at a point of the layout: 1 the vertical one, 2 the horizontal one, 3 both at their crossing, 0 none.
    int splitBarAt(const QPoint &p) const;
    void paintOverlay(QPainter *painter, const QRect &clip);
    void paintPageBreaks(QPainter *painter, const QRect &clip);
    void paintBreakView(QPainter *painter, const QRect &clip);
    bool breakPress(const QPoint &lp);
    bool breakMove(const QPoint &lp);
    bool breakRelease();
    qint64 breakTargetAt(const QPoint &lp, bool column, bool *inside) const;
    bool overlayPress(QMouseEvent *e);
    bool overlayMove(QMouseEvent *e);
    bool overlayRelease(QMouseEvent *e);
    bool overlayContext(QMouseEvent *e);
    bool overlayDoubleClick(QMouseEvent *e);
    QRect bodyScrollRect(bool vertical) const;

    GridSheet m_sheet;
    ComposingText m_composing;   // what an input method is composing for the active cell: drawn over it, and no entry yet
    QRectF composingPlace(ComposingText::Look *look) const;
    std::unique_ptr<GridPainter> m_painter;
    std::unique_ptr<Nav> m_nav;
    Selection m_selection;
    bool m_gridlines = true, m_headings = true;
    QColor m_gridColor = QColor(0xD4, 0xD4, 0xD4);
    QImage m_background;
    QByteArray m_backgroundBytes;
    double m_backgroundScale = 1;
    // the mouse
    enum class Drag { None, Cells, Rows, Columns, Fill, MoveCells, NoteMove, NoteResize, Resize, BreakLine, BreakEdge, Point, MarkMove, MarkResize, SplitBar } m_drag = Drag::None;
    bool m_splitDragCols = false, m_splitDragRows = false;   // the bars being dragged: the vertical one (the columns' split), the horizontal, or both at their crossing
    PointSpan::Kind m_pointKind = PointSpan::Kind::Cells;
    qint64 m_pointRow = 0, m_pointCol = 0;   // where a drag that points began
    std::function<bool(const PointSpan &, bool, Qt::KeyboardModifiers)> m_pointer;
    std::vector<PointMark> m_pointMarks;
    std::function<void(int, const GridRange &, bool)> m_pointAdjuster;
    int m_markId = -1;
    GridRange m_pointLast;                   // the block the drag last reported (a move to the same cells reports nothing)
    GridRange m_markFrom;                    // the block of the mark being dragged, as it was
    GridRange markRect(const PointMark &mark, QRect *rect) const;
    bool markGrab(const QPoint &lp, int *index, bool *corner) const;
    bool m_resizeColumn = false;
    qint64 m_resizeIndex = -1;
    int m_resizeFrom = 0, m_resizeEdge = 0, m_resizeSize0 = 0, m_resizeSize = 0;
    qint64 m_dropRow = -1, m_dropCol = -1;
    std::vector<GridRange> m_marks;
    std::vector<GridRange> m_extra;   // the ranges selected before the selection's own (see extraRanges)
    bool m_endMode = false;           // the key End was pressed: the next arrow goes to the edge of the data
    bool m_adding = false;            // a press with Ctrl: the drag that follows makes one more range
    std::vector<quint64> m_noteCells;
    CellFacts m_cellFacts;
    mutable qint64 m_accessEvents = 0;
    int m_announcedSheet = -1;   // the sheet a screen reader was last told of
    std::vector<ShownNote> m_shownNotes;
    qint64 m_pickRow = -1, m_pickCol = -1;   // the note picked
    int m_noteHandle = -1;                   // the handle being dragged (-1: the box itself)
    QPoint m_noteFrom;                       // where the press was
    QRect m_noteRect0, m_noteRectNow;        // the box as it was at the press, and as the drag has it (viewport pixels)
    bool m_noteMoved = false;
    bool m_noteKeysSaid = true;              // what the keys did has been said (a key that repeats is said when it is let go)
    bool m_noteKeys = false;                 // the picked note's box is being moved or sized with the keys
    QRect m_noteKeyRel, m_noteKeyRel0;       // the box now, and as it was when the mode began (from the cell's top left, pixels at 100%)
    bool m_moveInsert = false;               // the block being dragged goes between cells (Shift was held at the press)
    bool m_shiftBorder = false;              // a press with Shift on the selection's border: a click extends the selection, a drag past the drag distance moves the block between cells
    Selection m_shiftSelection;              // the selection (and its other ranges) as it was before that press
    std::vector<GridRange> m_shiftExtra;
    QPoint m_shiftFrom;
    int shownIndexAt(qint64 row, qint64 col) const;
    bool shownBoxRect(size_t index, QRect *out, QRect *pane = nullptr) const;   // (and the cells of the pane it belongs to, where it is drawn and takes presses)
    QSize shownSize(size_t index) const;
    bool noteBoxPress(const QPoint &lp, Qt::KeyboardModifiers modifiers);
    void noteBoxDrag(const QPoint &lp);
    void noteBoxRelease();
    bool noteKeyPress(QKeyEvent *e);
    mutable std::vector<QSize> m_shownSizes;
    mutable double m_shownZoom = 0;
    mutable qint64 m_shownLayouts = 0;
    qint64 m_hoverRow = -1, m_hoverCol = -1, m_pressRow = -1, m_pressCol = -1;
    std::vector<GridRange> m_checkCircles;
    std::vector<GridRange> m_invalidCircles, m_errorCorners;
    std::vector<CheckArrow> m_checkArrows;
    std::vector<HeaderButton> m_headerButtons;
    GridRange m_fillSource, m_fillExtent;
    GridRange m_moveSource, m_moveTarget;   // a drag of the selection's border: the block, and where it would land
    bool m_moveCopy = false;
    bool m_fillCtrl = false;
    GridRange m_copyBorder{-1, -1, -1, -1};
    int m_copyPhase = 0;
    QTimer m_copyTimer;
    QTimer m_autoScroll;
    QPoint m_lastMouse;
    // walks done between events
    std::unique_ptr<JumpWalk> m_jump;
    bool m_jumpExtend = false;
    Selection m_jumpFrom;
    QTimer m_walkTimer;
    std::unique_ptr<StatsWalk> m_statsWalk;
    QString m_statsText;
    Stats m_lastStats;
    bool m_haveLastStats = false;
    int m_statChoices = kDefaultStatChoices;
    int m_headerDigits = 0;
    bool m_syncingBars = false;
    quint32 m_barRows = 0, m_barCols = 0;   // (the cells in use the bars were made for)
    qint64 m_lastScrollX = 0, m_lastScrollY = 0;
    std::vector<double> m_paintTimes, m_paintCpuTimes;
    QTimer m_conditionalTimer;   // the work of the rules of conditional formatting that a paint left (figures to make, formulas to work out for more cells), done a slice at a time
    void conditionalWork();
    void afterPaint();
    qint64 m_blits = 0, m_fullScrolls = 0;
    QRect m_lastPaintRect;
    QRegion m_paintedRegion;
    QRect m_lastEditBand;
    // The edits of rows and columns followed, with the selection before and after each, so that Undo gives the selection back where it was and Redo where it went (an edit that is the inverse of the last followed, with the selection still where that left it).
    struct FollowedEdit {
        jp::office::sheet::StructEdit edit;
        Selection before, after;
    };
    std::vector<FollowedEdit> m_followed, m_unfollowed;
    qint64 m_paintedPixels = 0;
    std::function<bool()> m_clickGuard;
    std::function<bool()> m_doubleClickGuard;
    std::function<bool(qint64, qint64)> m_pointGuard;
    GridOverlay *m_overlay = nullptr;
    bool m_cellsEnabled = true;
    bool m_splitBoxes = false;
    QPointer<QWidget> m_boxRows, m_boxCols;   // (children of the scroll bars' containers: they go if a container does)
    void moveSplitBar(const QPoint &lp);
    void addingPress(bool add, const std::function<void()> &select);
    bool m_dragEditing = true;
    bool m_noteMarks = true;
    std::function<bool(const GridRange &, bool, const QPoint &)> m_altDrop;
    std::vector<PageBreakLine> m_breakRows, m_breakCols;
    bool m_breakView = false, m_breakEditRows = true, m_breakEditCols = true;
    std::vector<GridRange> m_breakAreas;
    std::vector<BreakPage> m_breakPageList;
    BreakGrab m_breakGrab;
    QPoint m_breakAt;   // where the dragged line or edge is now
};

} // namespace jp::grid
