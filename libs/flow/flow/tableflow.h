#pragma once
// Tables in the flow of a document: finding them in the story, laying them out, and drawing them. A table is the paragraphs of its cells (see
// tabledata.h); here those are grouped into rows and cells, the cells are laid out with the text engine, each in a frame as wide as the cell, and
// the rows are given their heights. The paginator treats a table as a block of rows that it places down the page like lines and breaks between,
// and a page that has some of a table's rows makes a TableFragment of them to draw.

#include "flow/flowdocument.h"
#include "flow/tabledata.h"

#include <QHash>
#include <QLineF>
#include <QPainter>
#include <QPointF>
#include <QRectF>
#include <QTransform>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <vector>

class QTextDocument;

namespace jp::flow {

// How many rows kept with the next are kept together (the rows of one table, or those that end it before a paragraph): a chain of more is no chain, and the page is cut where it runs out of room.
inline constexpr int kMostKeptRows = 32;

// A paragraph of a table, where it is, and which cell it is in.
struct BlockRef {
    int pos = 0, end = 0;       // the paragraph's first position, and the one after it (the next paragraph's first)
    int key = 0;                // its cell's key
    int foot = 0, endNotes = 0; // the footnotes and the endnotes in the story before the paragraph (counted only where the document has notes)
    int notes = 0;              // the footnotes the paragraph cites
};

// A footnote cited in a table's cell: where its reference is, which note, and the number it shows.
struct NoteRef {
    int pos = 0;
    QString id;
    int number = 0;
};

// The tables of a story at one moment: each outermost table as a stretch of paragraphs. (Built by looking at every paragraph's format once; the paginator
// builds it again when the story has been edited.)
class TableIndex {
public:
    struct Span {
        int from = 0, to = 0;               // positions: the table's first paragraph's first, and just after its last
        int first = 0, last = 0;            // its paragraphs: refs()[first, last)
        std::shared_ptr<const TableData> table;
    };
    // `doc` has the notes' numbers: where it has notes (FlowDocument::fields), each paragraph is given how many are before it.
    void rebuild(const QTextDocument *story, const TableStore &store, const FlowDocument *doc = nullptr);
    const std::vector<Span> &spans() const { return m_spans; }
    const std::vector<BlockRef> &refs() const { return m_refs; }
    // The table whose paragraphs hold the position (an index into spans(), -1 for none).
    int spanAt(int pos) const;
    // The first table that starts at the position or after it (spans().size() for none).
    int firstFrom(int pos) const;
    // The cells a paragraph is in, the outermost first: the table's own cell, and for a nested table the cells it is in.
    const QVector<const CellRecord *> &chain(int key) const;
    // An edit in the story at `position` that took out `removed` characters and put in `added`, where it is not in a table or beside one: the tables' places move
    // with the text. False (nothing done) when it touches a table, which is to be found again.
    bool shift(int position, int removed, int added);
    // The paragraphs from `from` to `to` (positions) are the same paragraphs in the same places but hold other cells (a table made again in place): their keys and the tables of the
    // spans that cover them are read again. False (nothing to rely on: build the index again) when a paragraph is not where it was.
    bool refresh(const QTextDocument *story, int from, int to);

private:
    std::vector<Span> m_spans;
    std::vector<BlockRef> m_refs;
    const TableStore *m_store = nullptr;
    mutable QHash<int, QVector<const CellRecord *>> m_chains;
};

class TableFlow;
class TableLayout;
struct TableFragment;

// What is in a cell, laid out: stretches of paragraphs and tables, one under the other, from the top of the cell's text area.
struct CellContent {
    double height = 0;
    int turn = 0;                           // the text is turned: 1 reads from the top down, 2 from the bottom up (the parts' lines are laid out along the cell's height: `height` is that length, and
                                            // `stack` how thick the lines stack across the cell)
    double stack = 0;
    struct Part {
        double y = 0;
        std::shared_ptr<StoryLayout> text;      // a stretch of paragraphs (its lines are frame 0, from the top of the part)
        int from = 0, to = 0;                   // its document positions
        std::shared_ptr<TableFragment> table;   // or a table inside the cell, whole
        int foot = 0, end = 0;                  // the footnotes and endnotes before it, in the story
        QVector<NoteRef> notes;                 // the footnotes its text cites, in order
        int dummyFrom = -1;                     // the position where the empty last paragraph of a cell after a table in it begins: the program's mark of the cell's end, which takes no room (-1: none)
    };
    std::vector<Part> parts;
};

// The cells that were laid out lately, so that a cell is not laid out again for each use of it (to measure its row, to find where a row may be cut, to draw it): the most
// lately used are kept, as many as hold so many paragraphs, and all are dropped when the story is edited (their places in it have moved).
class CellContentCache {
public:
    // The content of the cell with that key at that width, or none.
    std::shared_ptr<CellContent> find(int key, double width);
    // Keeps a content (`paragraphs` is what it costs): the ones used least lately go when there are too many.
    void insert(int key, double width, const std::shared_ptr<CellContent> &content, int paragraphs);
    // Keeps a content among the last few that were only measured: the row that is measured last may be asked for again at once (to see where it can be cut), the others are not.
    void insertJustMeasured(int key, double width, const std::shared_ptr<CellContent> &content);
    void clear();
    int paragraphs() const { return m_paragraphs; }

private:
    struct Entry {
        std::shared_ptr<CellContent> content;
        std::list<qint64>::iterator at;
        int paragraphs = 0;
    };
    static qint64 keyOf(int key, double width) { return (qint64(key) << 24) | qint64(std::clamp(int(std::lround(width * 16)), 0, (1 << 24) - 1)); }
    std::list<qint64> m_order;      // most lately used first
    QHash<qint64, Entry> m_entries;
    int m_paragraphs = 0;
    static constexpr int kJustMeasured = 32;
    struct Recent {
        qint64 key = -1;
        std::shared_ptr<CellContent> content;
    };
    Recent m_recent[kJustMeasured];
    int m_recentAt = 0;
};

// Where the layout of a table finds the story and the index, while the story is as it was when they were made; after an edit a layout keeps the
// heights it has and measures no more.
struct TableContext {
    struct Live { quint64 epoch = 0; };
    // The heights rows were measured to, kept through edits that do not touch them: by the row and the table (a table that has other columns is another).
    using Heights = QHash<QPair<const RowData *, const TableData *>, double>;
    FlowDocument *doc = nullptr;
    Heights *heights = nullptr;
    qint64 *measured = nullptr;     // counts the rows that were measured (not found in `heights`)
    qint64 *laidOut = nullptr;      // counts the cells that were laid out (not found among those laid out lately)
    CellContentCache *contents = nullptr;   // cells laid out lately
    const TableIndex *index = nullptr;
    std::shared_ptr<Live> live;
    quint64 at = 0;
    bool valid() const { return live && live->epoch == at; }
};

// The shape of a table: its columns and rows, and where each cell is. (The heights of rows are worked out as they are asked for, in order: a table of
// thousands of rows is only measured as far as the pages that are looked at need.)
class TableLayout {
public:
    struct Cell {
        const CellRecord *rec = nullptr;
        int row = 0, col = 0, span = 1;     // where it is in the grid
        int rows = 1;                       // the rows it covers (more than one for the first of cells joined down)
        bool covered = false;               // a cell that continues the one above: it is drawn as part of that one
        int r0 = 0, r1 = 0;                 // its paragraphs: the index's refs()[r0, r1)
        int from = 0, to = 0;               // their positions
        double x = 0, w = 0;                // from the table's left edge, as wide as the columns it covers
        double need = -1;                   // the height its content needs with its margins (-1: not measured)
        QMarginsF margins;                  // (the top and the bottom have the room of the lines at the cell's top, and at the table's foot, added)
        int last = -1;                      // a cell joined down: the one that continues it in the last row it covers, whose bottom edge is the whole's (-1: none)
        double inLeft = 0, inRight = 0;     // in a table with space between its cells: how far its box (its fill and its lines) is in from its place on each side (the margins have it added)
    };
    // A line of a cell's content: where it is, and the notes it cites.
    struct UnitLine {
        double top = 0, bottom = 0;
        QVector<NoteRef> notes;
        double pad = 0;                     // the room a part that begins at it has above it: the margin and lines at the top of the cell of a table in the cell that the row goes on in
    };
    struct Row {
        const RowData *data = nullptr;
        int cell0 = 0, cells = 0;           // its cells: cells()[cell0, cell0 + cells)
        int from = 0, to = 0;               // positions
        double height = 0;
        double top = 0, foot = 0;           // the room of the lines at its top edge (the heaviest of its cells'), and for the last row the foot of the table: in its height
        double least = 0;                   // the height a row set to one has at least: that is for the room inside its cells' margins and lines (0: not set)
        bool seated = false;                // it is set to a height and has a cell with its content in the middle or at the foot: it is not begun in less room than that height
        double breakTop = 0;                // the room more its top line takes where the table goes on after a page break (the table's own top line is there, not the one between rows)
        double breakFoot = 0;               // and the room its foot takes where a page ends with it (the table's foot line, as the last row has)
    };

    // The table whose paragraphs are the index's refs()[i0, i1), its cells `depth` cells deep (0 for a table that is not in a cell).
    static std::shared_ptr<TableLayout> make(const TableContext &ctx, int i0, int i1, int depth);

    int rowCount() const { return int(m_rows.size()); }
    const Row &row(int r) const { return m_rows[size_t(r)]; }
    const Cell &cell(int i) const { return m_cells[size_t(i)]; }
    int cellCount() const { return int(m_cells.size()); }
    const TableData &data() const { return *m_data; }
    double width() const { return m_width; }                // all the columns
    int depth() const { return m_depth; }
    // Where grid column `col` begins, from the table's left edge (the table's width for one past the last).
    double columnLeft(int col) const { return m_xs.isEmpty() ? 0.0 : m_xs[std::clamp(col, 0, int(m_xs.size()) - 1)]; }
    // The most rows a cell covers (1 when none is joined down).
    int mostRowsJoined() const { return m_maxRows; }
    // The row that has the position (the last, for one after them all; -1 for a table with none).
    int rowOfPosition(int pos) const;
    // The cell that has the position as one of its own paragraphs' (an index into the cells; -1 for none).
    int cellOfPosition(int pos) const;
    // The heights of the rows up to and including `r`, measured if they have not been (each row is measured after the ones before it).
    void measure(int r);
    double rowHeight(int r) { measure(r); return m_rows[size_t(r)].height; }
    // How far down the top of row `r` is from the top of row `from`.
    double rowOffset(int from, int r);
    // How many rows at the top repeat on the pages the table goes on to, and how tall they are.
    int headerRows() const { return m_headers; }
    double headerHeight();
    // The place of the table's left edge from the left of a text area of the width it is set in.
    double leftEdgeIn(double area) const;
    // The text area a cell's content is laid out in, from the table's left edge: the cell without its margins.
    double innerWidth(const Cell &c) const;
    // The cell's content, laid out.
    std::shared_ptr<CellContent> contentOf(const Cell &c) const { return contentFor(c, true); }

    // A row that goes over a page break is shown a part at a time: each cell's lines that fit the page, and the rest on the next, as a word processor sets a row that
    // may be split. A part is told by its number: 0 for the row whole or the part at its top, else the number of the part (1 and up), and the page that starts with it
    // says where in the cells it begins.
    struct Piece {
        double height = 0;                  // as tall as its room when more of the row comes after it, else as the cells that are left need
        QVector<double> offsets;            // for each cell of the row: how far down its content the part begins (from the top of the cell's text area)
        QVector<double> ends;               // for each cell: how far down its content the part goes (where the lines left for the next part begin; very large when none are)
        QVector<double> pads;               // for each cell: the room above the lines of the part, besides the cell's own margin (see UnitLine::pad)
        QVector<NoteRef> notes;             // the notes cited by the lines in the part, which the page sets at its foot
        double noteHeight = 0;              // their height, with the rule above them where it is theirs
        bool progress = false;              // some cell has a line in the part (without, the row is not split there: it goes to the next page whole)
        int next = 0;                       // the number of the part after it (0: the row ends in this one)
    };
    // The most parts a row is shown in: what a row has left after that many is in the last part, whole (so that a row, however much it holds, ends).
    static constexpr int kMostParts = 50000;
    // The most a cell of turned text lays out to along its row when the row has no height of its own, in points.
    static constexpr double kMostTurnedLength = 200;
    // The most footnotes of one row (or of one part of it) the page makes room for: a file with more has the rest of its references set without notes.
    static constexpr int kMostRowNotes = 2000;
    // How far down the cell's text area the line of the position is (the top of the line; -1 when the cell has no line with it).
    double lineTopIn(int cell, int position) const;
    // Whether row `r` can go over a page break: not one that says it can't, one of an exact height, or one with cells joined down in it (or covered by those).
    // With `fitsNowhere`, a row that says it can't be split is not refused for that: it has been tried on a page by itself and does not fit one, so it is cut between lines.
    bool splittable(int r, bool fitsNowhere = false) const;
    // Whether row `r` is kept with the one after it: a paragraph in one of its cells asks to be kept with the next. Such a row is not cut at a page's foot, and goes with the first lines
    // of the next row, to a page that has room for both.
    bool keepsWithNext(int r) const;
    // The least the first part of row `r` takes: the row whole where it can't be cut, else the first line of each cell with the cell's margins.
    double leastPart(int r);
    // The part of row `r` that is number `index` and begins at `from` (for each cell of the row, how far down its content: empty for the first part, at the top): the lines
    // of each cell that fit `room` (what the page has for it, the notes already at its foot taken out), the notes its lines cite, and where the next part begins (`ends`). The
    // notes take room at the page's foot, with a rule above them (`ruleGap`) when the page has none yet (`ruleNeeded`). A part at the top of a page is given a line of each
    // cell even if none fits (`force`), so that a row taller than a page ends. A part at the top of a page that the table goes on to has `topExtra` more room above its lines.
    Piece pieceOf(int r, int index, const QVector<double> &from, double room, bool ruleNeeded, double ruleGap, bool force, double topExtra = 0);
    // How tall a note is when set at the column's width (set by the paginator, which has the notes' stories), for the room a part's notes take.
    void setNoteHeights(std::function<double(const QString &)> height) { m_noteHeight = std::move(height); }
    // The notes cited by the lines of the row's cells (the cells that begin in it), in order.
    QVector<NoteRef> rowNotes(int r);
    // Whether any paragraph of the row's cells cites a footnote (without laying anything out).
    bool rowHasNotes(int r) const;

private:
    friend class TableFlow;
    TableLayout() = default;
    double measureCell(Cell &c);
    // The room of the lines in the rows and in the cells' margins (once the cells are in the grid).
    void setLineRooms();
    // `keep`: the content is kept with the cells laid out lately (what is only measured is not, if it is small: it is not the one that will be asked for again).
    std::shared_ptr<CellContent> contentFor(const Cell &c, bool keep) const;
    std::shared_ptr<const TableData> m_data;
    std::vector<Row> m_rows;
    std::vector<Cell> m_cells;
    QVector<double> m_xs;
    double m_width = 0;
    int m_headers = 0;
    int m_measured = 0;                     // the rows before this one have their heights
    int m_depth = 0;
    int m_maxRows = 1;                      // the most rows a cell covers
    TableContext m_ctx;
    struct Units {
        std::vector<UnitLine> lines;        // each line of a cell's content (a table in it as one), from the top of its text area
        double height = 0;
    };
    std::shared_ptr<const Units> unitsOf(int cell);
    QHash<int, std::shared_ptr<const Units>> m_units;
    // How long a cell of turned text lays its lines out (along its row): the row's set height inside the cell's margins, else the text's own length (at most kMostTurnedLength).
    double turnedLength(const Cell &c) const;
    mutable QHash<int, double> m_turnedNatural;
    std::function<double(const QString &)> m_noteHeight;
};

// The cells of paragraphs [i0, i1) of the index laid out as the content of a cell `direct` cells deep, at a width (the paragraphs of the cell itself and
// the tables in it, one under the other).
std::shared_ptr<CellContent> layoutCellContent(const TableContext &ctx, int i0, int i1, int direct, double width);

// How a table is drawn.
struct TableFragment;
struct TablePaint {
    TextOutput output = TextOutput::Picture;
    bool marks = false;                     // paragraph marks and the like
    int markKinds = tp::special::All;       // which of them (tp::special bits)
    int selFrom = -1, selTo = -1;           // the selected text, as document positions
    QVector<QPair<int, int>> selMore;       // more selected stretches, likewise
    bool inBoxes = true;                    // draws the tables that are in text boxes (those set at a place in a box on the page); off leaves them out
    // Draws the objects set in the text of a stretch of a cell (its inline pictures and shapes), the painter placed as the text's lines are; none are drawn when unset.
    std::function<void(QPainter *, const StoryLayout &)> objects;
    // For a caller that tags the output (see render/pagetags.h): called just before and just after a fragment of a table on the page is painted, and around the text of each of its
    // cells (given the cell's index in the layout), `opens` saying which; what a fragment paints between those is decoration. Tables in cells are not marked apart. `markArtifact`
    // is called around the tables of a header and a footer, which are decoration. Unset, nothing is called.
    std::function<void(QPainter *, const TableFragment &, bool opens)> markTable;
    std::function<void(QPainter *, const TableFragment &, int cell, bool opens)> markCell;
    std::function<void(QPainter *, bool opens)> markArtifact;
};

// Some rows of a table, with what is in their cells laid out, ready to draw at a place on a page.
struct TableFragment {
    std::shared_ptr<TableLayout> layout;
    int firstRow = 0, endRow = 0;           // the rows [firstRow, endRow) it shows
    bool header = false;                    // with the table's header rows above them
    QPointF origin;                         // where the table's left edge and the top of the fragment are (page coordinates)
    bool floating = false;                  // a table set at a place of its own on the page, with the text going round it: not among the lines of the text, nor held to its text area
    // Of a floating table, what its place is measured from where the layout drew it (page coordinates): the section's margin (its left and its top, not the text area's, which a tall
    // header pushes down), the left of the column its paragraph is in, and the top of that paragraph.
    struct PlacedFrom {
        QPointF margin;
        double columnLeft = 0, paragraphTop = 0;
    };
    PlacedFrom placedFrom;
    QRectF clip;                            // the rows are drawn inside this (page coordinates; a text box's): none for the rest
    double height = 0;                      // all of it, the header rows too
    struct Item {
        int cell = 0;                       // an index into the layout's cells
        std::shared_ptr<CellContent> content;
    };
    std::vector<Item> items;                // the cells that show
    // Rows that are shown in part: the row, and the part (see TableLayout::Piece).
    struct Part {
        int row = 0;
        TableLayout::Piece piece;
    };
    std::vector<Part> parts;

    QRectF rect() const { return QRectF(origin, QSizeF(layout->width(), height)); }
    // The part of a row this shows (null for a row whole), and how tall the row is here.
    const Part *partOf(int row) const;
    double heightOf(int row) const;
    // What the row has more of its height here for the table's outer lines at a page break (see TableLayout::Row): above, when it is the first row of a page that the table goes on to
    // (the header rows, if the page has them, have the table's top), and below, when it is the last of a page that the table goes on from.
    double topExtraOf(int row) const;
    double footExtraOf(int row) const;
    void paint(QPainter *p, const TablePaint &o) const;
    // The text caret for a position in one of its cells: the line, in page coordinates. False when none of its cells has the position.
    bool caretLine(int pos, QLineF *line) const;
    // The position nearest a page point, in the cell the point is in or the nearest one (-1: the fragment has no cell with text).
    int positionAt(const QPointF &point) const;
    // The start or the end of the line that has a position in one of its cells (false when it is in none).
    bool lineEdge(int pos, bool end, int *result) const;
    // The line that has a position in one of its cells, counted from the top of the cell (from 1; the text of the cell's own stretches, a table in it not counted), and the position
    // the line starts at. False when it is in none.
    bool lineInCell(int pos, int *lineNumber, int *lineStart) const;
    // The number or bullet of each list item in its cells (and in the tables in them): the position of the item's first character, and the marker's rectangle in page coordinates.
    void forMarkers(const std::function<void(int pos, const QRectF &rect)> &visit) const;
    // Up or Down from a position in one of its cells, along `wantedX` (page coordinates; a negative one is the caret's own, and is set): the line above or below in the
    // cell, else the cell above or below in the fragment; `pos` when there is none.
    int moveVertical(int pos, int direction, double *wantedX) const;
    bool contains(int pos) const;
    // The lines of text the fragment shows, with the rectangle each has on the page (the lines of the part of a row that the next page shows are not among them): for the
    // places that objects anchored in cells are set from.
    void forLines(const std::function<void(const StoryLayout::LineBrief &line, const QRectF &rect)> &visit) const;
    // The layouts of the stretches of text in its cells (and in the tables in them).
    void forTexts(const std::function<void(const StoryLayout &text)> &visit) const;
    // The page rectangle of the cell that has the position (empty for none).
    QRectF cellRect(int pos) const;
    // The page rectangle of each cell the fragment shows (those that continue a cell above are not among them), for drawing the cells' edges where they have no line.
    void forCellBoxes(const std::function<void(const QRectF &box, int from, int span, int rows)> &visit) const;
    // The same, as a list that is made once for the fragment (the pointer's hit tests and the drawing of the edges ask for it again and again).
    struct CellBox {
        QRectF box;
        int from = 0, span = 1, rows = 1;
        bool continues = false, continued = false;   // the cell goes on below the page's foot, or goes on from the page before (a row shown in parts, or a cell joined down past the fragment)
    };
    const std::vector<CellBox> &cellBoxes() const;
    static qint64 cellBoxListsMadeForTest();
    // This table and then each table in its cells (and in theirs), each given as a fragment of its own at its place on the page, so that its cellBoxes() are in page coordinates,
    // with how many cells deep it is (this one: `depth`, 0 unless the caller says).
    void forTables(const std::function<void(const TableFragment &table, int depth)> &visit, int depth = 0) const;

private:
    struct Placed {
        int item = 0;
        QRectF rect;                        // page coordinates
        QRectF clip;                        // the part of it on the page (a cell joined down may reach past)
        QRectF box;                         // the cell itself, in its place: the same, or in from it where the table has space between its cells (what its fill and its lines are drawn in)
        QPointF text;                       // where the cell's text area begins
        bool turned = false;                // its text is turned (CellContent::turn): `map` takes the content's own coordinates to the page's, the text's area being laid out along the row
        double cut = 1e18;                  // the page height below which its text is not drawn (a part of a row ends there, with lines left for the next)
        double from = -1e18;                // the page height above which it is not drawn (a part of a row that goes on from the one before begins its text there)
        QTransform map;                     // (turned cells)
    };
    std::vector<Placed> place() const;
    mutable std::vector<CellBox> m_boxes;
    mutable bool m_boxesMade = false;
};

class TableFlow {
public:
    explicit TableFlow(FlowDocument *doc);
    ~TableFlow();
    // Whether the story has tables at all (what the paginator asks before anything else, so a document without them is laid out as before).
    bool any() const { return !m_doc->tables.isEmpty(); }
    // The story was edited at `position` (`removed` characters taken out, `added` put in): the tables laid out are gone, and so are the heights of the rows it touched;
    // what was found of the tables is made again, unless the edit was not near one.
    void edited(int position, int removed, int added);
    // The edits made while the tables were not found, dealt with now (the tables are found): what `takeDirty` says is then said of them as well.
    void settleEdits();
    // The places [from, to) in the story, as they are now, that the edits since this was last asked touched in tables: the rows they touched and those that cells joined down tie
    // them to. A page that begins in them is laid out again, as a page that begins where it did is not the same as it was when the height of a row on it comes from a row on an
    // earlier page (a cell joined down is as tall as its text, and the rows it covers share that). False when there are none.
    bool takeDirty(int *from, int *to);
    // Everything about the tables is to be found afresh (the sections or the fonts changed).
    void reset();
    const TableIndex &index();
    TableContext context();
    // How many rows (of tables, and of the tables in their cells) have been measured, as they were not known: what edits cost.
    qint64 rowsMeasured() const { return m_measured; }
    // How many cells have been laid out (a cell that is asked for again soon is not: see CellContentCache).
    qint64 cellsLaidOut() const { return m_laidOut; }
    // How many paragraphs the tables were found among since this was made (the story's paragraphs, each time they are found): what an edit that finds them again costs.
    qint64 blocksIndexed() const { return m_blocksIndexed; }
    // The table at index `span` of the index, laid out (the same one again while the story is as it was).
    std::shared_ptr<TableLayout> layout(int span);
    // A fragment of rows [first, end) of a table, with the cells it shows laid out; `parts` are those of its rows that it shows only a part of.
    std::shared_ptr<TableFragment> fragment(const std::shared_ptr<TableLayout> &layout, int firstRow, int endRow, double columnHeight, const std::vector<TableFragment::Part> &parts = {});
    // Whether a page that starts with row `first` of the table has the header rows above it: it does when the table has gone on from earlier pages, unless the header is more
    // than a third of the column (a word processor does not repeat what leaves too little room for the rest).
    static bool repeatsHeader(TableLayout &t, int first, double columnHeight) { return t.headerRows() > 0 && first >= t.headerRows() && t.headerHeight() <= columnHeight / 3 + 0.01; }

private:
    FlowDocument *m_doc;
    TableIndex m_index;
    bool m_valid = false;
    // Where the story's footnote references are (in order), once the tables are found: to know whether an edit took one out, which changes the numbers of the notes after it.
    std::vector<int> m_refs;
    bool m_refsValid = false;
    int m_blockCount = 0;   // how many paragraphs the story had when the tables were found, and after each edit since
    void findRefs();
    std::shared_ptr<TableContext::Live> m_live;
    QHash<int, std::shared_ptr<TableLayout>> m_layouts;
    TableContext::Heights m_heights;
    CellContentCache m_contents;
    qint64 m_measured = 0, m_laidOut = 0, m_blocksIndexed = 0;
    // Edits made while the tables were not found (the index is made when it is asked for): where they were, as places in the story now, with what is beside them. The
    // heights of the rows in them are dropped when the tables are found.
    std::vector<std::pair<int, int>> m_touched;
    int m_dirtyFrom = 0x7fffffff, m_dirtyTo = -1;   // (see takeDirty)
    // Drops the heights of the rows that the places [lo, hi] are in, in the table and in the tables in its cells; whether one of the tables was there.
    bool dropHeights(int lo, int hi);
    void dropHeightsIn(const std::shared_ptr<TableLayout> &t, int lo, int hi);
};

} // namespace jp::flow
