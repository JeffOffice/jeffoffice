#pragma once
// Editing a workbook that is open: what a person types into a cell, Delete, and Undo and Redo, on the window's thread; and what saving needs to know about it. The cells and the
// formulas are the worker's while it works (WorkbookLoader), so a change is made while the window holds the worker back for it (WorkbookLoader::hold), and it is the cell and
// its place in the cells that are changed there; finding the formulas that read the cell, and working them out, is the worker's, and the results come back in batches as ever.
//
// Every edit is a command on a QUndoStack that holds the cells as they were and as they are, whole (content, formula, format) and nothing else: no copy of the workbook, no values
// of the formulas that depend (they are worked out again), so the memory it takes is what the edits changed. A cell typed into is one step. The session also keeps what saving needs: the
// cells that changed, and the formulas whose result is not what the file has (known from the batches the worker sends).

#include "sheet/rangebook.h"
#include "core/export.h"
#include "sheetedit/pivotadvice.h"
#include "sheetedit/resultmap.h"
#include "sheetedit/anchors.h"
#include "sheetedit/clipdata.h"
#include "sheetedit/rtftable.h"
#include "sheetedit/keyset.h"
#include "sheetedit/slicerface.h"
#include "sheetedit/pagesettings.h"
#include "sheetedit/loader.h"
#include "sheetedit/nametable.h"
#include "sheetedit/sortspec.h"
#include "sheetedit/objectstate.h"
#include "sheet/datasource.h"
#include "sheet/entry.h"
#include "sheet/fnnames.h"
#include "sheet/namerefs.h"
#include "sheet/pivotexternal.h"
#include "sheet/textmatch.h"

#include <QLocale>
#include <QMap>
#include <QSet>
#include <QVector>
#include <QObject>
#include <QTimer>
#include <QUndoStack>

#include <atomic>
#include "sheetedit/outline.h"

#include <functional>
#include <map>
#include <tuple>
#include <mutex>
#include <optional>
#include <memory>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace jp::crunch {

// (No enum above the class has its own underlying type, such as "enum class Kind : quint8": Qt 6.8's lupdate misread one and filed every tr() of
// EditSession under "EditSession", not "jp::crunch::EditSession", where the program looks for it. Qt 6.11.3's does not (tried on this header), but
// tools/check_translate_calls.py still checks this, for any older lupdate.)

// The most cells a Delete (or any one edit) changes: past it the edit is refused, with a message, so that it never holds the worker, or the window, for long.
constexpr qint64 kMaxCellsPerEdit = 100000;
// The most separate runs of repeated rows Remove Duplicates deletes (each is a delete of cells of its own).
constexpr int kMaxDuplicateRuns = 500;
// The most cells a formatting command changes the format of at once (a whole column of a sheet that is full of cells, or a block), a step of them being 20 bytes each.
constexpr qint64 kMaxStyledCells = 2000000;
// The most cells looked at one by one for a lock (a link put on, or taken off, a protected sheet).
constexpr qint64 kMaxCellsLockLooked = 50000;
// The steps Undo goes back (each a command of the stack).
constexpr int kUndoSteps = 1000;
// The most memory the steps hold, by an estimate of the bytes of the cells in them (as they were and as they are): past it the oldest steps are forgotten, the newest never.
constexpr qint64 kUndoBytes = 128 << 20;
// The dead cells (and the nodes of their formulas) one slice of the purge of forgotten steps lets go of.
constexpr qint64 kPurgeSliceCells = 20000;

struct CellChange {
    int sheet = 0;
    quint32 row = 0;
    quint16 col = 0;
    jp::office::sheet::Calculation::CellContent before, after;
    // What is to be settled in the workbook when the change is first made (it can't be before: the shared strings and the styles are changed with the worker held back): a text that
    // is to go in the shared strings, and a number format (a code) the cell's format is to be given.
    bool textToShare = false;
    QString formatCode;
    // A text of several lines (Alt+Enter) turns on Wrap Text for a cell that did not wrap, so that the lines show.
    bool wrapToSet = false;
    // Only the format of the cell changes (its value, formula, and the array it may be part of stay as they are).
    bool styleOnly = false;
    // The change puts an array formula in or takes one out, as a whole: the arrays the cells are part of are taken apart before any cell is put, and the cell that holds an array's formula (its
    // `arrayRange` valid) is put last, which makes the array again.
    bool array = false;
    // The format the change gives the cell keeps the borders the cell had (Paste Special > All Except Borders).
    bool keepBorders = false;
    // A look the cell is given in the workbook (a paste from another workbook), as the format it makes with the cell's own as the base: put when the change is first made, with the number
    // format after it. Held by the paste, so that every cell of a look shares it.
    std::shared_ptr<const jp::office::sheet::FormatChange> look;
};

// A table's column renamed by a step (its header cell is one of the step's cells): the table by its place in the workbook's tables, the column by its place in the table.
struct TableRename {
    int table = 0;
    int column = 0;
    QString before, after;
    std::vector<std::pair<QString, QString>> names;   // the defined names that named the column, as they were (made when the step is first done)
};

// A table made, taken out, or changed by a step: its place in the workbook's tables, and the table as it was and as it is. A table taken out or renamed has the formulas that named it written
// again (the cells' are in the step; the defined names' are made when the step is first done).
struct TableEdit {
    enum class Kind { Replace, Insert, Erase } kind = Kind::Replace;
    enum class Rewrite { None, Rename, ToRange, Remove } rewrite = Rewrite::None;
    int index = 0;
    jp::office::sheet::Table before, after;
    std::vector<std::pair<QString, QString>> names;   // the defined names that named the table, as they were (made when the step is first done)
};

// A pivot table, and the cache it is made from, changed by a step: the table (and the cache, when the step reads it again or changes its source) as it was and as it is. They are shared, not
// copied: the records of a cache are not held twice.
struct PivotEdit {
    int table = -1;
    std::shared_ptr<const jp::office::sheet::PivotTable> tableBefore, tableAfter;
    bool structureBefore = false, structureAfter = false;
    bool formatCodes = false;   // the table's values have number formats given by code: their ids are made when the step is first done
    int cache = -1;   // -1: the cache stays as it is
    std::shared_ptr<const jp::office::sheet::PivotCache> cacheBefore, cacheAfter;
    jp::office::sheet::CellRange sourceBefore, sourceAfter;
    int sheetBefore = -1, sheetAfter = -1;
    QString nameBefore, nameAfter;
    // A table that this step makes (done: it is in the book, with its cache when `newCache`; undone: it is gone again): its sheet and the definitions its parts are made from.
    bool created = false, newCache = false;
    int sheet = -1;
    QByteArray tableCreated, cacheCreated;
};

// A formula put in the cells of a column of a sheet by a step, rows `row1` to `row2`, each as it reads in its own row (the text is written for the row `base`): what a calculated column fills. The cells
// were empty, but those in `oldRuns` (runs of rows, from first to last), which held `oldFormula` (written for `oldBase`): it is the small description of very many cells, put in a slice at a time.
struct FillEdit {
    int sheet = 0;
    quint32 col = 0, row1 = 0, row2 = 0;
    QString formula;
    quint32 base = 0;
    QString oldFormula;
    quint32 oldBase = 0;
    std::vector<std::pair<quint32, quint32>> oldRuns;
};

// The width of columns or the height of rows changed by a step: the runs of columns (the specs of rows) in a range as they were and as they are.
struct SizeEdit {
    int sheet = 0;
    bool columns = true;
    quint32 first = 0, last = 0;   // the columns or rows
    std::vector<jp::office::sheet::ColumnSpan> columnsBefore, columnsAfter;
    std::vector<jp::office::sheet::RowSpec> rowsBefore, rowsAfter;
};

// A sheet added, copied, renamed, deleted, moved, shown or hidden, or given a tab color by a step. The sheets are never renumbered (see Calculation::addSheet): `sheet` is the sheet's place for
// good, and what a step changes of the order of the tabs is kept whole.
struct SheetEdit {
    enum class Kind { Insert, Copy, Delete, Rename, Move, State, TabColor, Sparklines, Validations, IgnoredErrors, Scenarios, RichText } kind = Kind::Insert;
    int sheet = 0;
    QString nameBefore, nameAfter;
    QVector<int> orderBefore, orderAfter;
    jp::office::sheet::SheetState stateBefore = jp::office::sheet::SheetState::Visible, stateAfter = jp::office::sheet::SheetState::Visible;
    jp::office::sheet::ColorSpec colorBefore, colorAfter;
    QVector<jp::office::sheet::SparklineGroup> sparksBefore, sparksAfter;   // Sparklines: the sheet's groups as they were and are
    QVector<jp::office::sheet::Validation> rulesBefore, rulesAfter;   // Validations: the sheet's rules of validation as they were and are
    QVector<jp::office::sheet::IgnoredError> ignoredBefore, ignoredAfter;   // IgnoredErrors: the sheet's checks left out for cells, as they were and are
    jp::office::sheet::ScenarioList scenariosBefore, scenariosAfter;   // Scenarios: the sheet's scenarios as they were and are
    // RichText: cells (by their mark) whose runs of formatting were and are as given (none: a plain text)
    struct RichChange {
        quint64 key = 0;
        std::optional<jp::office::sheet::RichText> before, after;
    };
    std::vector<RichChange> richChanges;
    QVector<jp::office::sheet::CustomView> viewsBefore;    // Delete: the custom views as they were (a deleted sheet is taken out of them)
    int copyOf = -1;                                       // Copy: the sheet it is a copy of
    std::optional<jp::office::sheet::SheetView> viewAfter;       // Insert: how the sheet is shown (put in when it is made, again by Redo): the sheet is one copied from another workbook
    std::optional<jp::office::sheet::SheetFormat> formatAfter;   // and its default sizes
    bool chartSheet = false;                               // Insert: the sheet is a chart sheet (it holds one chart and no cells)
    QStringList namesLeft;   // Copy: names of the first sheet alone that stayed behind; the copy's formulas that use one read the first sheet's (written with its name in front)
    QString copyOfName;      // Copy: the name of the sheet it is of
    std::vector<std::pair<QString, QString>> tableRenames;   // Copy: the tables that were copied, by the name they had and have (the copy's formulas name its own tables)
    jp::office::sheet::Calculation::SheetRewrite rewrite;  // Rename and Delete: what the formulas were (made when the step is done)
    // Whether the step changes what the file's parts name (and so can't be undone against a file that was saved after it).
    bool structural() const { return kind == Kind::Insert || kind == Kind::Copy || kind == Kind::Delete || kind == Kind::Rename || kind == Kind::Move; }
};

// A defined name made, changed, or taken away by a step: its place in the name table, the entry and what the name stands for (the text of its formula) as they were and as they are. A
// name given another name has the formulas that used it as they were (made when the step is first done).
struct NameEdit {
    int id = 0;
    NameEntry before, after;
    QString textBefore, textAfter;
    QString taggedBefore, taggedAfter;   // and as the calculation holds them (Calculation::nameTagged), empty for none: Undo and Redo put these back, which a text in places can't do for a line that was deleted
    jp::office::sheet::Calculation::SheetRewrite rewrite;
    bool renamed() const { return before.alive && after.alive && before.name.compare(after.name, Qt::CaseInsensitive) != 0; }
};

// How the workbook calculates: whether by itself, when it is told, or by itself except for tables; and whether a formula that reads itself is worked out by going round it, how many
// rounds it goes at the most, and the change that is small enough to stop at.
struct CalcSettings {
    jp::office::sheet::CalcMode mode = jp::office::sheet::CalcMode::Auto;
    bool iterate = false;
    int count = 100;
    double delta = 0.001;
    bool calcOnSave = true;   // by hand, the formulas are worked out before the workbook is saved
    bool precisionAsShown = false;   // the values are kept as the cells show them (only setPrecisionAsShown changes it: turning it on rounds the numbers already there)
    bool operator==(const CalcSettings &o) const { return mode == o.mode && calcOnSave == o.calcOnSave && iterate == o.iterate && count == o.count && delta == o.delta && precisionAsShown == o.precisionAsShown; }
    bool operator!=(const CalcSettings &o) const { return !(*this == o); }
};
struct CalcEdit {
    CalcSettings before, after;
};

// A number as its cell's number format shows it (what precision as displayed keeps), with the formats made once for each cell format.
class ShownRounder {
public:
    ShownRounder(const jp::office::sheet::Styles &styles, jp::calc::DateSystem system) : m_styles(styles), m_system(system) {}
    // The number a cell of this format shows of `value`; `value` itself for a format that shows it whole (or a number no section takes).
    double round(quint32 style, double value);

private:
    const jp::office::sheet::Styles &m_styles;
    jp::calc::DateSystem m_system;
    std::unordered_map<quint32, jp::calc::NumberFormat> m_formats;
};

// The default sizes of a sheet (the height of rows and the width of columns that have none of their own) changed by a step: as they were and as they are.
struct FormatEdit {
    int sheet = 0;
    jp::office::sheet::SheetFormat before, after;
};

// The merged ranges of a sheet changed by a step (a paste with merges, cells moved): as they were and as they are.
struct MergeEdit {
    int sheet = 0;
    QVector<jp::office::sheet::CellRange> before, after;
    qint64 countBefore = 0, countAfter = 0;
};

// The filter of a sheet changed by a step (its conditions, or turned on or off): as it was and as it is. The rows it shows and hides are in the step's `sizes`.
struct FilterEdit {
    int sheet = 0;
    jp::office::sheet::AutoFilter before, after;
};

// The records of edits of rows and columns whose steps are gone (the stack dropped them, or they were forgotten): the model lets go of what only those steps could bring back (the cells of
// rows and columns they deleted, and the ids they took) the next time the session has the workbook to itself.
struct LineDrops {
    std::mutex lock;
    std::vector<jp::office::sheet::Calculation::EditRecord> records;   // (the edit and its lines only)
};

// Every kind of thing, apart from the cells themselves, that a delete of rows, columns, or cells can cut or shift in a sheet of a book, and whether it is PROVEN: a test on this branch deletes,
// saves, undoes, saves, closes, and opens again, and the file is equal to the one from before the delete (the test is named in the table, and it runs for every kind marked proven). This
// table is the one place that says which kinds Undo may give back into a saved file. A delete that cut or shifted a kind on a sheet that is not proven is forgotten at the save (Undo stops
// there, as it does for a sheet), so the file and the screen can never disagree about it. A kind is marked proven only with the test that shows it.
enum CutKind {
    CutObjects = 1u << 0,           // pictures, shapes, and charts (and a chart's data ranges)
    CutArrays = 1u << 1,            // array formulas and data tables
    CutSizes = 1u << 2,             // heights, widths, hidden lines, and outline groups
    CutMerges = 1u << 3,
    CutCondFormats = 1u << 4,
    CutValidation = 1u << 5,
    CutLinks = 1u << 6,             // hyperlinks
    CutNotes = 1u << 7,             // notes and their boxes
    CutNames = 1u << 8,             // defined names
    CutPrintSetup = 1u << 9,        // print areas and print titles
    CutPageBreaks = 1u << 10,
    CutTables = 1u << 11,
    CutFilter = 1u << 12,           // an autofilter and its criteria
    CutSort = 1u << 13,             // sort state
    CutSparklines = 1u << 14,
    CutControls = 1u << 15,         // form controls
    CutSlicers = 1u << 16,          // slicers and timelines
    CutPivots = 1u << 17,           // pivot tables and their source ranges
    CutDataLinks = 1u << 18,        // connections, queries, and the data model
    CutProtectedRanges = 1u << 19,
    CutThreads = 1u << 20,          // threaded comments
    CutScenarios = 1u << 21,
    CutIgnoredErrors = 1u << 22,
    CutOther = 1u << 23,            // anything else a sheet's part or its relationships hold that the program has no name for
};
struct CutKindInfo {
    unsigned bit;
    const char *name;
    bool proven;
    const char *test;   // the test that proves it (or, for a kind not proven, the test that shows a book holding it stops Undo at the save)
};
inline constexpr CutKindInfo kCutKinds[] = {
    {0, "cells", true, "aDeleteIsUndoneAfterASaveAndTheNextSaveGivesTheFileBack"},   // (the cells, formulas, values, and looks of cells: always)
    {CutObjects, "objects", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: M1: a chart's data ranges and an object's anchor are the file's own after a save
    {CutArrays, "arrays", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutSizes, "sizes", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutMerges, "merges", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutCondFormats, "condformats", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutValidation, "validation", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutLinks, "links", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutNotes, "notes", true, "aKindProvenByMeaningComesBackEqualAfterADeleteUndoneAfterASave"},   // by meaning: every field of every note, the formatted text the file has, and each box's shape in the file's drawing (fill, line, picture, size, alignment), come back equal (window and saved file) for rows, columns, cells up and left, a cut through the middle, and all of it
    {CutNames, "names", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutPrintSetup, "printsetup", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutPageBreaks, "pagebreaks", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutTables, "tables", true, "aKindProvenByMeaningComesBackEqualAfterADeleteUndoneAfterASave"},   // by meaning: every table (its cells, columns, style, totals, filter) comes back equal (window and saved file) for the deletes the book allows
    {CutFilter, "filter", true, "aKindProvenByMeaningComesBackEqualAfterADeleteUndoneAfterASave"},   // by meaning: the range and every column's criteria come back equal (window and saved file) for rows, columns, cells up and left, a cut through the middle, and all of it; the writer adds filterMode and the _FilterDatabase name, equal in meaning
    {CutSort, "sort", true, "aKindProvenByMeaningComesBackEqualAfterADeleteUndoneAfterASave"},   // by meaning: the sort state the filter keeps comes back equal (window and saved file) for every delete
    {CutSparklines, "sparklines", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: the sparkline part is kept as the file has it, and not given back
    {CutControls, "controls", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: no code gives the controls' anchors back
    {CutSlicers, "slicers", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: no code gives slicers back
    {CutPivots, "pivots", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: no code gives a pivot source range back
    {CutDataLinks, "datalinks", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: no code gives queries back
    {CutProtectedRanges, "protectedranges", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: no code gives protected ranges back
    {CutThreads, "threads", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: no code gives threaded comments back
    {CutScenarios, "scenarios", true, "aKindOnTheListComesBackExactlyAfterADeleteUndoneAfterASave"},
    {CutIgnoredErrors, "ignorederrors", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: the ignored errors are gone from the saved file
    {CutOther, "other", false, "aBookHoldingAKindNotProvenStopsUndoAtTheSave"},   // NOT PROVEN: a part the program has no name for
};
constexpr unsigned provenCuts()
{
    unsigned bits = 0;
    for (const CutKindInfo &k : kCutKinds)
        if (k.proven) bits |= k.bit;
    return bits;
}
constexpr unsigned kRestoredCuts = provenCuts();

// Rows, columns, or cells inserted or deleted by a step: the edit, what the model needs to undo it (made when it is first done), and the marks the session keeps by cell that it moved.
struct StructChange {
    StructChange() = default;
    StructChange(const StructChange &) = delete;
    StructChange &operator=(const StructChange &) = delete;
    ~StructChange();
    std::shared_ptr<LineDrops> drops;                                    // where the record of the edit of rows or columns goes when the step is gone
    bool done = false;                                                   // the cells are as the edit leaves them
    jp::office::sheet::StructEdit edit;
    jp::office::sheet::Calculation::EditRecord record;
    std::vector<jp::office::sheet::TablePlace> tables;                   // the tables it moved, where they were
    std::vector<jp::office::sheet::PivotBook::SourcePlace> pivotSources;   // the pivot caches whose source it moved, where each was
    std::vector<jp::office::sheet::PivotBook::TablePlaceWas> pivotTables;   // the pivot tables it moved, where each was
    std::vector<quint64> touchedGone, touchedAdded;                     // cells marked as changed that it deleted (cells shifted one by one: whole rows and columns are marked by ids, which they do not change), and those it marked
    std::vector<std::pair<quint64, jp::calc::Value>> resultsGone, engineGone, fileGone, keptGone;   // the results kept by cell that it deleted (the same)
    qint64 bytes() const;
    std::shared_ptr<AnchorDelta> anchors;                                // what the edit moved or took away of the notes and links
    int savedGen = 0;                                                    // how many saves had been made when it was done (an Undo after a later save is made against the saved file)
    int undoneGen = -1;                                                  // how many saves had been made when it was undone against the saved file (-1: not, or since done again after a later save)
    unsigned cutKinds = 0;                                               // the CutKind bits of what the edit took that the program holds apart from the cells (told by the cut hook when it was done)
};

// A cell whose cell format a step changed, and nothing else of it (a formatting command's: it is what a format given to a million cells holds, so it is small): where it is, and the
// formats it had and has.
// The specs of the rows of a sheet (their heights, which are hidden, and why) as they were and as they are, whole: what a filter that shows and hides very many rows changes, put in and taken out
// at once. The rows from `first` to `last` are those it looked at (what is saved of them).
struct RowSpecsEdit {
    int sheet = 0;
    QVector<jp::office::sheet::RowSpec> before, after;
    quint32 first = 0, last = 0;
};

// The protection of a sheet, or of the workbook's structure, changed by a step: as it was and as it is.
struct ProtectEdit {
    int sheet = -1;   // -1: the workbook's
    jp::office::sheet::SheetProtection sheetBefore, sheetAfter;
    jp::office::sheet::WorkbookProtection bookBefore, bookAfter;
};

// A number constant a step rounded (Precision as Displayed): where it is, and the number it was and is. Very many are kept this small.
struct NumberCell {
    qint32 sheet = 0;
    quint32 row = 0, col = 0;
    double before = 0, after = 0;
};

struct StyleCell {
    qint32 sheet = 0;
    quint32 row = 0, col = 0;
    quint32 before = 0, after = 0;
};

// What one step of the undo stack changes: cells (as they were and as they are), and whatever goes with them.
struct Step {
    std::vector<CellChange> cells;
    std::vector<StyleCell> styles;
    std::vector<NumberCell> numbers;           // or number constants rounded to what their cells show
    std::vector<TableRename> renames;
    std::vector<TableEdit> tables;
    std::vector<PivotEdit> pivots;
    std::vector<FillEdit> fills;
    std::vector<SizeEdit> sizes;
    std::vector<MergeEdit> merges;
    std::vector<FormatEdit> formats;
    std::vector<FilterEdit> filters;
    std::vector<RowSpecsEdit> rowSpecs;
    std::vector<std::shared_ptr<jp::office::sheet::CellPermute>> permutes;   // cells put in another order (what is tied to a cell goes with it when the file is written)
    std::vector<SheetEdit> sheets;
    std::shared_ptr<StructChange> structure;   // or rows, columns, or cells inserted or deleted
    std::vector<ObjectEdit> objects;           // or objects over the cells taken away (done: they are gone; undone: they are back)
    std::vector<PageEdit> pages;               // or how sheets print (the paper, margins, header and footer, breaks, print area, titles)
    std::vector<SideEdit> sides;               // or the notes and links of sheets
    std::vector<ProtectEdit> protections;      // or the protection of a sheet or the workbook
    std::vector<NameEdit> names;               // or defined names made, changed, or taken away
    std::vector<CalcEdit> calcs;               // or how the workbook calculates
    bool empty() const { return numbers.empty() && pivots.empty() && protections.empty() && sides.empty() && cells.empty() && styles.empty() && renames.empty() && tables.empty() && fills.empty() && sizes.empty() && merges.empty() && formats.empty() && filters.empty() && rowSpecs.empty() && permutes.empty() && sheets.empty() && !structure && objects.empty() && pages.empty() && names.empty() && calcs.empty(); }
};

// About how many bytes a cell's content takes in a step: the structure, and the texts in it.
qint64 contentBytes(const jp::office::sheet::Calculation::CellContent &c);
// And of a table (its names, columns, and filter).
qint64 tableBytes(const jp::office::sheet::Table &t);
// And of the records of a pivot cache.
qint64 pivotCacheBytes(const jp::office::sheet::PivotCache &c);

class JO_COMMON_EXPORT EditSession : public QObject {
    Q_OBJECT
public:
    EditSession(WorkbookLoader *loader, const std::shared_ptr<LoadedBook> &book, jp::grid::ValueStore *values, QObject *parent = nullptr);
    ~EditSession() override;

    // The locale a person types in, and the date a date without a year is in (the system's and today by default; a test sets them).
    void setLocale(const QLocale &locale)
    {
        m_locale = locale;
        m_symbolsReady = false;
    }
    void setToday(const QDate &today) { m_today = today; }
    QLocale locale() const { return m_locale; }
    // The display language the names in a formula are typed and shown in ("de"; empty for English, and for "Use English function names"), and the locale and language together the way
    // the entry code takes them. A formula is kept with the English names whatever is chosen.
    void setFormulaLanguage(const QString &language) { m_formulaLanguage = jp::office::sheet::formulaLanguageOf(language); }
    QString formulaLanguage() const { return m_formulaLanguage; }
    jp::office::sheet::EntryLocale formulaLocale() const;
    // The lists a fill goes through besides the weekdays and the months (Options > Custom Lists): a cell that holds an item of one is followed by the next, round to the first.
    // (at most kMaxCustomLists lists of kMaxCustomListItems items of kMaxCustomItemChars characters are kept: what a file of settings could otherwise multiply)
    static constexpr int kMaxCustomLists = 50, kMaxCustomListItems = 1000, kMaxCustomItemChars = 255;
    void setCustomLists(const QList<QStringList> &lists);
    const QList<QStringList> &customLists() const { return m_customLists; }

    QUndoStack *undoStack() { return &m_undo; }
    // Takes back every step after `index` and forgets them, so nothing is left to Redo (a step made only to take a snapshot, then not kept).
    void undoAndDiscard(int index);
    // The workbook and its calculation, to be read (on the window's thread, and not while an edit is being made).
    const jp::office::sheet::Calculation *calculation() const { return m_book ? m_book->calc.get() : nullptr; }
    const jp::office::sheet::Workbook *workbook() const { return m_book ? m_book->book.get() : nullptr; }
    // Whether there is a step to undo that is still held (the oldest steps may have been forgotten: see kUndoBytes).
    bool canUndo() const;
    int firstUndoableIndex() const { return firstHeldStep(); }   // (the history list shows the steps from the newest down to this index)
    // How many steps the last save made Undo forget (those up to a step that deleted rows, columns, or cells).
    int stepsForgottenBySave() const { return m_forgotBySave; }
    // The bytes the steps hold, and the most they may (a test sets it).
    qint64 undoBytes() const { return *m_undoBytes; }
    qint64 undoByteLimit() const { return m_undoByteLimit; }
    void setUndoByteLimit(qint64 bytes);

    // Whether the workbook can be changed now: it is read whole (the worker is ready), no sheet was left in part, and no save is going on; else why not.
    bool canEdit(QString *why = nullptr) const;
    // Whether a sheet has cells to change (a chart sheet has none).
    bool canEditSheet(int sheet, QString *why = nullptr) const;
    // Whether a cell can be: it is on a sheet of cells, and not part of an array or a data table.
    bool canEditCell(int sheet, quint32 row, quint32 col, QString *why = nullptr, bool ofArray = false) const;   // ofArray: a cell of an array may be opened to be looked at

    // What a cell is edited as (see editTextOfValue); a formula with its "=".
    QString editText(int sheet, quint32 row, quint32 col) const;
    // The value a cell shows (what the grid shows: the calculation's result for a formula, else what it holds); empty for no cell.
    jp::calc::Value valueAt(int sheet, quint32 row, quint32 col) const;

    // What the formula bar shows for a cell: the text the grid gives for it (`gridText`), written as the person types in the locale (a formula with its separators, a number with its
    // decimal mark); the grid's text itself where the locale needs no change.
    QString barText(int sheet, quint32 row, quint32 col, const QString &gridText) const;
    // The number format code of a cell as its format gives it ("General" for none).
    QString formatCodeOf(int sheet, quint32 row, quint32 col) const;

    struct Outcome {
        bool ok = true;
        QString problem;      // a sentence for the person, when not ok
        int problemAt = -1;   // and the character of what was typed it is about, or -1
        QString note;         // for an edit that was done: a sentence about a part of it that was left out, or empty
        jp::office::sheet::CellRange range;   // for a paste: the cells it covered
        // A rule of validation does not allow what was entered (`problem` is the rule's message, or one of ours): its style (Validation::Style: 0 stop, 1 warning, 2 information) and title. A
        // stop is refused; for the others the person is asked, and the same is done again with the rule left out (`checkRule` false). Only what is typed is held to the rules: a paste is not.
        bool rule = false;
        int ruleStyle = 0;
        // The step is bigger than Undo can hold: it is not done, and `problem` asks whether to go on (the same call after allowNextBigStep is made, and then neither it nor the steps before it
        // are undone).
        bool confirm = false;
        QString ruleTitle;
        // A step made a slice at a time is not over: call again (ok and `problem` empty so far).
        bool pending = false;
    };
    // The next step that moves cells is made though it is bigger than Undo holds (the person was asked, and said to go on).
    void allowNextBigStep() { m_bigStepAllowed = true; }
    // The most runs and ids the order of a sheet's rows and columns may have (a test of a very long session sets them small).
    void setLineLimitsForTest(int sheet, const jp::calc::LineLimits &rows, const jp::calc::LineLimits &cols);
    // The dead cells and the nodes of the formulas in them that the steps that were forgotten held (the rows and columns they deleted kept their cells while the step could be undone) are let go of
    // a few blocks at a time while the window is idle. `purgeSome` does one slice of about `budget` cells (with the worker held back), true if more is waiting; `purgeWaiting` is the number of dead cells
    // not let go of yet. A new edit of rows or columns does not wait for them (a compaction does).
    bool purgeSome(qint64 budget);
    qint64 purgeWaiting() const;
    void schedulePurge();   // (a step was forgotten, or dead cells wait: the slices begin when the loop is idle)
    // Types text into a cell, as the person typed it: a number, a percent, a date, TRUE, a formula, or text; the cell takes the format the entry asks for if it has none of its own. The
    // change is one step on the undo stack. Not ok, and nothing changed, if the text is a formula that is not one, or is too long, or the cell cannot be changed.
    // `rich`, when given, is the formatting inside the text typed (kept if the entry is a text): the entry and the formatting are one step.
    Outcome type(int sheet, quint32 row, quint32 col, const QString &typed, bool checkRule = true, const jp::office::sheet::RichText *rich = nullptr);
    // Whether the sheet may have text with runs of formatting (the file has some, or a person made some): the grid asks for the runs only then.
    bool mayHaveRich(int sheet) const;
    // The same entry in every cell of the block (Ctrl+Enter): a formula is written for the cell the cursor is on (`activeRow`, `activeCol`) and reads, in each of the others, as a copy of it
    // would. One step; nothing is changed if a cell cannot be, or the block is larger than kMaxCellsPerEdit.
    Outcome typeInto(int sheet, qint64 row1, qint64 col1, qint64 row2, qint64 col2, quint32 activeRow, quint32 activeCol, const QString &typed, bool checkRule = true);
    // Clears the contents of the cells in the range (their formats stay): one step. Not ok, and nothing changed, if a cell in it is part of an array, or there are more cells than
    // kMaxCellsPerEdit.
    Outcome clear(int sheet, qint64 row1, qint64 col1, qint64 row2, qint64 col2);
    // The same for several ranges (a cell in more than one is cleared once): one step, and nothing changed if one of them can't be.
    Outcome clearRanges(int sheet, const std::vector<jp::office::sheet::CellRange> &ranges);
    // The entry as an array formula over the block (Ctrl+Shift+Enter): one formula that fills the block, shown in braces, edited and cleared as a whole. A block of one cell inside an array stands for
    // that whole array (the array is entered again). One step. Nothing is changed, and the reason told, if the entry is no formula, the block is more than kMaxCellsPerEdit cells, holds merged cells,
    // a table, a data table, cells a formula spills into, or locked cells, or cuts through an array (an array that is wholly inside the block is replaced).
    Outcome typeArray(int sheet, qint64 row1, qint64 col1, qint64 row2, qint64 col2, const QString &typed);
    // The cells of the array formula the cell is part of; not valid if it is part of none.
    jp::office::sheet::CellRange arrayAt(int sheet, quint32 row, quint32 col) const;

    // ---- pivot tables (editpivot.cpp). A table is named by its place among the workbook's pivot tables (Workbook::pivots()); every change is one step of Undo that puts the cells right and the
    // table's parts as they are to be saved. A table nobody changed is saved as the file has it, to the byte.
    // The table whose cells (or filters above it) include the cell, or -1.
    int pivotAt(int sheet, quint32 row, quint32 col) const;
    // The GETPIVOTDATA formula (with its "=") that reads the value of a pivot table's cell, for a formula on `formulaSheet` (the table's sheet is named when it is another); empty for a cell that
    // is not a value of a table (a label, a filter, a cell outside).
    QString pivotDataFormula(int sheet, quint32 row, quint32 col, int formulaSheet) const;
    // Whether a table can be worked out and changed here; if not, why (the file has a part this does not read, or the data behind it is not kept).
    bool pivotUsable(int table, QString *why = nullptr) const;
    // Reads the data again from the source (the cells of a sheet, a table, or a name) and works out every table made from it. Keeps each table's layout and the widths of columns.
    Outcome refreshPivot(int table);
    // The files in other workbooks that Refresh of these pivot tables (all of them when `tables` is empty) would read, each with the name of a pivot table that needs it: the full path as it will be opened. A file on another computer is not listed (it is never read).
    std::vector<std::pair<QString, QString>> pivotExternalFiles(const std::vector<int> &tables, bool onOpenOnly = false) const;   // (`onOpenOnly`: only those set to be read again when the file opens)
    // The window's say over which of those files may be read again: asked with the path about to be opened (nothing set: all may). Only the window's own Refresh commands set it.
    void setPivotFileGate(std::function<bool(const QString &)> gate) { m_pivotFileGate = std::move(gate); }
    int pivotFileReads() const { return m_pivotFileReads; }   // (files opened for a pivot table, for tests)
    // Makes a pivot table from the cells or the table `source` names (as Change Data Source takes them), with an empty layout, at the cell (row, col) of the sheet `sheet`, or on a sheet of its own at A3
    // when `sheet` is -1 (the sheet is made first: a step of Undo of its own). The cells the empty table covers must be empty. `*made` is the new table's place.
    // `file`, when given, is a workbook file (or a file of values) on this computer: `source` is then a range, table, or name in it, and the pivot table is made from a copy of that data (the cache keeps it).
    Outcome createPivot(const QString &source, int sheet, quint32 row, quint32 col, int *made = nullptr, const QString &file = QString());
    // Recommended pivot tables: the layouts that suit the data `source` names (core/pivotadvice.h), best first; none, and `why` says why, if the data can't be read. And one of them made as a table
    // on a sheet of its own, with the fields placed: one step of Undo for the table (the sheet it is on is a step of its own, taken back with it).
    QVector<PivotAdvice> recommendPivots(const QString &source, QString *why = nullptr);
    Outcome createRecommendedPivot(const QString &source, const PivotAdvice &advice, int *made = nullptr);
    Outcome refreshAllPivots();
    // Drill Down and Drill Up: the item named by the label cell at (row, col) is opened (the lines of the next field under it are shown) or shut (only its total). Not ok if the cell is not the
    // name of an item of the rows that has another field under it.
    Outcome drillPivotItem(int sheet, quint32 row, quint32 col, bool open);
    // Sort A to Z or Z to A with the cursor on a cell of a pivot table: the items of the field the cell belongs to are put in order, never the cells. The cell is an item's name in the rows or the
    // columns, the caption of a field of the rows, or a value in a Grand Total column (the rows are then put in order by that value). One step of Undo; not ok, and nothing changed, for any other cell.
    Outcome sortPivotAt(int sheet, quint32 row, quint32 col, bool descending);
    // The field of the table's cache that the cell stands for (the item's or caption's field, or the row field a value's line is of), or -1; for Field Settings and Filter on a cell of a table.
    int pivotFieldAt(int sheet, quint32 row, quint32 col, int *table = nullptr) const;
    // Move pivot table: the table drawn again with its first cell at (row, col) of its own sheet, the cells it left emptied; one step of Undo. Not ok, and nothing changed, if what is there is in the way.
    Outcome movePivot(int table, quint32 row, quint32 col);
    // The pivot tables whose cache says to refresh when the file opens are refreshed, as one step (nothing is done when there are none, or when the calculation has not finished).
    Outcome refreshPivotsOnOpen(bool external = false);
    // How many pivot tables whose data is in another file say to be read again when the file opens. They are not read on open unless the person allows it (`external`).
    int externalPivotsOnOpen() const;
    // The most cells of source data that are read again when a file opens, all the tables together (0: the usual); for tests.
    static void setRefreshOnOpenLimit(qint64 cells);
    // Groups the dates (by the parts in `levels`: seconds, minutes, hours, days, months, quarters, years) or the numbers (no levels: from `start` to `end` in steps of `step`) of a field the table
    // has on an axis; a field is added for each coarser part of a date. Ungroup takes the grouping of the field away, and the fields that were added for it.
    Outcome groupPivotField(int table, int field, const QStringList &levels, double start, double end, double step, bool autoStart, bool autoEnd);
    Outcome ungroupPivotField(int table, int field);
    // A calculated field: a field made from a formula over the other fields (their totals in each cell, as in "=Sales*0.1"). With `field` below zero a new one is made (and put in the values); otherwise the
    // formula and name of that field are changed. Delete takes the field and the values made from it away. One step of Undo each; the pivot table must not share its data with another.
    Outcome setPivotCalculatedField(int table, int field, const QString &name, const QString &formula);
    Outcome deletePivotCalculatedField(int table, int field);
    // Calculated Item: an item of a field in the rows or columns that is worked out from other items of it (a formula over their names). `field` is the cache's field; an item of that name that is
    // calculated is changed, else a new one is made. Solve order: the order in which items that meet in a cell are worked out (the highest last); several are set in one step.
    Outcome setPivotCalculatedItem(int table, int field, const QString &name, const QString &formula);
    Outcome deletePivotCalculatedItem(int table, int field, const QString &name);
    Outcome setPivotSolveOrders(int table, const QStringList &fields, const QStringList &names, const QVector<int> &orders);
    // List Formulas: a new sheet that names each calculated field of the table and its formula (`made` is given the sheet's place). One step of Undo for the cells, and one for the sheet.
    Outcome listPivotFormulas(int table, int *made = nullptr);
    // The rows behind a value of a pivot table (the cell at `row`, `col` of `sheet`), put on a new sheet with the names of the fields above them: one step of Undo for the sheet, one for the rows.
    // `made` is the sheet's place. A cell that is no value, or a table that can't be read, is refused.
    Outcome showPivotDetail(int sheet, quint32 row, quint32 col, int *made = nullptr);
    // Report Filter Pages: a copy of the table on a new sheet for each item of one of its filters (the number of the filter among the table's), the filter set to that item and the sheet named
    // for it, all as one step of Undo. `firstSheet` gets the place of the first new sheet.
    Outcome showReportFilterPages(int table, int pageField, int *firstSheet = nullptr);
    // Whether the cell is a value of a pivot table (a double click on it shows its rows instead of editing it).
    bool isPivotValue(int sheet, quint32 row, quint32 col) const;
    // Whether the table's data is read again when the file opens (the cache's mark).
    Outcome setPivotRefreshOnOpen(int table, bool on);
    // ---- slicers: what the pane shows, and a click. A slicer's choice is its table's (the items the table shows), so Undo and the save follow the table.
    struct SlicerInfo {
        jp::office::sheet::SlicerCache cache;
        QString caption, style;
        int columns = 1;
        QStringList tables;                            // the tables it filters that were found
        int field = -1;                                // the field of the first of them
        QStringList itemTexts;                         // the field's items, by place
        QSet<qint32> shown;                            // the items the first table shows (the chosen)
    };
    std::vector<SlicerInfo> slicers() const;
    // What a click needs of a slicer, without the texts of its items: the places of the items its first table shows, and how many items its field has. False for a slicer that filters no table.
    bool slicerChoice(int slicer, QSet<qint32> *shown, qint64 *itemCount) const;
    // A number that changes when a pivot table changes (its version, or one is made or taken away): the slicers are looked at again then.
    quintptr pivotTablesStamp() const;
    // Chooses the items (by place) of the slicer: every table it filters shows only them (all, when none is given), as one step of Undo.
    Outcome chooseSlicerItems(int slicer, const QSet<qint32> &chosen);
    // A slicer as the sheet draws it (core/slicerface.h): its caption and look, and its buttons from the `first`th (in the order it shows them: sorted as its part says, without the items with no
    // data when it hides them). Only the `most` buttons asked for are made (a field has up to a million items). False for a slicer that is not one (a timeline), or filters no table that can be read (then the
    // face still has its caption, and `unusable` says why). With the name of a slicer of the sheet's drawing, its own caption, columns, and size are the face's (two slicers can read one cache).
    static constexpr int kMaxSlicerSorted = 20000;   // a slicer with more items than this shows them in the data's own order (sorting a million texts for each look is not done)
    bool slicerFace(int slicer, qint64 first, int most, SlicerFace *out, const QString &viewName = QString(), int sheet = -1) const;
    // The place of the slicer the file's drawing calls `name` (the slicer parts of the sheet, then the others), among slicers() (-1 if there is none).
    int slicerNamed(const QString &name, int sheet) const;
    // For tests: how many times the whole field of a slicer was worked through (its places, order, and chosen items: done once for a state of the table, not for each look), and how many buttons were made.
    qint64 slicerFieldsBuilt() const { return m_slicerFieldsBuilt; }
    qint64 slicerButtonsMade() const { return m_slicerButtonsMade; }
    // A click on the button of the item at `place`: it alone is chosen, or with `extend` (Ctrl) it is added to the chosen or taken from them; a click on the only one chosen clears the filter. One step of
    // Undo, as chooseSlicerItems; the same for the pane's buttons and the slicer on the sheet.
    Outcome clickSlicerItem(int slicer, qint32 place, bool extend);
    // A run of items chosen with one Shift-click (or Shift and Space): they are the choice, or with `extend` are added to it. At most kMaxSlicerRange places are taken (a run is cut off there).
    Outcome clickSlicerRun(int slicer, const QVector<int> &places, bool extend);
    // Makes the table from other cells ("Sheet1!A1:D100", "A1:D100" on the same sheet as the source now is, a table's name, or a defined name), then reads them.
    Outcome changePivotSource(int table, const QString &where, const QString &file = QString());   // (`file`: as for createPivot)
    // Puts the table's layout, fields, and options as `changed` has them (a copy of the table with its fields moved, its totals switched, a filter set): the cells are worked out again.
    Outcome setPivot(int table, const jp::office::sheet::PivotTable &changed, bool structureChanged, const QString &text);
    // Clear: every field out of the table (all), or the filters and hidden items only.
    Outcome clearPivot(int table, bool filtersOnly);
    // Where the data of a table's cache is, as the cache says it ("Data!A1:D100", or the name), for the dialog that changes it.
    QString pivotSourceText(int table) const;
    // The file a pivot table's data is in when it is not this workbook (its path, from this workbook's folder when the file stores it so), else empty; pivotSourceText then says the range, table, or name in it.
    QString pivotSourceFile(int table) const;

    // Sum and the functions of its menu (`function` is SUM, AVERAGE, COUNT, MAX, or MIN) for what is selected. With one cell: the numbers above it, or if there are none left of it,
    // are the range, and the formula is to be edited in the cell (`text`, with the cursor `cursorBack` characters before its end: inside the brackets of one with no range). With a
    // block of cells: a formula for each column under it, or for each row to the right of one row, in the empty cells at its end if its last row (column) is empty; one step.
    struct AutoSumResult {
        enum class Kind { Nothing, Edit, Done } kind = Kind::Nothing;
        quint32 row = 0, col = 0;
        QString text;
        int cursorBack = 0;
        Outcome outcome;
    };
    AutoSumResult autoSum(int sheet, const jp::office::sheet::CellRange &selection, const QString &function);

    // ---- Quick Analysis (editquick.cpp). Totals written as formulas for a block of cells: `down` puts them in the row under it (one per column), else in the column right of it (one per row); a
    // running total fills a block of the same shape beside it instead. A first row or column that holds only words is names, and is left out. The plan changes nothing; `apply` is one step of Undo.
    enum class QuickTotal { Sum, Average, Count, PercentOfTotal, RunningTotal };
    struct QuickCell {
        quint32 row = 0, col = 0;
        QString formula;   // without the "=", as the file writes it
        bool percent = false;
        jp::office::sheet::CellRange range;   // the cells it totals (what a look at it reads)
    };
    struct QuickTotalsPlan {
        bool ok = false;
        QString problem;                 // why not, in a sentence
        std::vector<QuickCell> cells;
        qint64 overwrites = 0;           // how many of the cells already hold something
        jp::office::sheet::CellRange data;   // the cells the totals are of
        qint64 blockCells = 0;           // the cells of the whole block (a share of the whole reads them once)
    };
    QuickTotalsPlan planQuickTotals(int sheet, const jp::office::sheet::CellRange &selection, QuickTotal kind, bool down) const;
    Outcome applyQuickTotals(int sheet, const QuickTotalsPlan &plan, const QString &text);
    // The most cells a plan looks at, and the fewest with data the button needs to be offered; whether the cells of the block hold at least two things (looking at no more than kQuickProbe).
    static constexpr qint64 kQuickScan = 250000;
    static constexpr qint64 kQuickProbe = 4096;
    static constexpr int kMostPreviewTries = 40;   // (tries to take a rule of a look out when the workbook is busy)
    bool quickHasData(int sheet, const jp::office::sheet::CellRange &selection) const;
    // What a look at totals shows: the first `most` cells of the plan worked out from the cells (the plan itself is not evaluated as formulas). It reads at most kQuickLookReads cells; a look that
    // would read more is `tooMany` and shows nothing. `quickCellsRead` counts the cells the last plan and look read (for tests).
    struct QuickLook {
        bool tooMany = false;
        std::vector<QString> shown;
    };
    static constexpr qint64 kQuickLookReads = 200000;
    QuickLook lookQuickTotals(int sheet, const QuickTotalsPlan &plan, QuickTotal kind, int most) const;
    qint64 quickCellsRead() const { return m_quickReads; }
    // The rule shown on the sheet while a choice is looked at: put in the sheet's rules without a step of Undo, and taken out again by `endCondPreview` (nothing else is changed, and the file
    // is as it was). Not ok, with the reason, when the sheet's rules can't be changed now.
    Outcome previewCondRule(int sheet, jp::office::sheet::CondRule rule, const jp::office::sheet::DifferentialFormat &format);
    void endCondPreview();   // (if the workbook is busy, the rule stays and is taken out at the next try: another look, a save, or the timer, a bounded number of times)
    bool condPreviewShown() const { return m_previewSheet >= 0; }

    // Fill: the cells past a block, in a direction, given what the block holds (the fill handle and Fill Series), or a copy of it (Ctrl+D, Ctrl+R). Each line of the block (a column
    // for down and up, a row for right and left) is taken by itself: numbers go on by their step (a trend through them when there are several), dates by days, weekdays, months, or
    // years, the names of weekdays and months (the locale's or English) in turn, and a text that ends in a number counts up; anything else is copied over and over. A formula is
    // copied with its references moved; every cell takes the format of the cell it follows. With `Auto` a single number is copied, and with `Linear` it counts up.
    enum class FillDirection { Down, Right, Up, Left };
    enum class FillKind { Auto, Copy, Linear, Growth, Date };
    enum class DateUnit { Day, Weekday, Month, Year };
    // What a fill carries over from the cells it goes from: the contents and the formats (as always), just the formats (the cells keep what they hold), or just the contents (the cells keep
    // their formats).
    enum class FillWhat { All, FormatsOnly, ValuesOnly };
    struct FillOptions {
        FillKind kind = FillKind::Auto;
        FillWhat what = FillWhat::All;
        DateUnit unit = DateUnit::Day;
        bool hasStep = false;
        double step = 1;
        bool hasStop = false;
        double stop = 0;
    };
    // Fills `count` cells past `source` in the direction (one step); nothing changed and the problem told if a cell there can't be changed.
    Outcome fill(int sheet, const jp::office::sheet::CellRange &source, FillDirection direction, quint32 count, const FillOptions &options);
    Outcome fill(int sheet, const jp::office::sheet::CellRange &source, FillDirection direction, quint32 count);   // (as the fill handle: Auto)
    // Fill > Justify: the text of the cells of one column of `range`, put into lines no wider than `width` (as `measure` says a text is wide), in the cells from the first one down, the cells of the
    // range left over emptied. A text that needs more cells than the range has is not put in (confirm, with a question in `problem`) unless `extend`; it then goes into the cells below.
    // Not ok, and nothing changed, if the range is of more than one column or a cell holds a number, a formula, or something that is not text.
    Outcome justify(int sheet, const jp::office::sheet::CellRange &range, double width, const std::function<double(const QString &)> &measure, bool extend = false);
    // Flash Fill: the cells of column `col` that hold what was typed by hand are the examples; how they come from the cells beside them (core/flashfill.h) is found, and the empty cells of the
    // column, in the rows round `row` that have something beside them, are filled with what the same steps make, as one step. Not ok, and nothing changed, if no pattern fits the examples,
    // there is nothing to fill, or a cell cannot be changed; `filled` is how many cells were filled.
    Outcome flashFill(int sheet, quint32 row, quint32 col, int *filled = nullptr);
    // Fill > Across Worksheets: the cells of `range` on `sheet` copied to the same cells of the sheets in `targets` (the places of the sheets), as one step: everything, just the formats, or
    // just the contents. Not ok, and nothing changed, if there is no sheet to copy to or one cannot be changed.
    Outcome fillAcrossSheets(int sheet, const jp::office::sheet::CellRange &range, const std::vector<int> &targets, FillWhat what);



    // ---- tables (edittables.cpp). A table is named by its place among the workbook's tables (Workbook::tables); each of these is one step of Undo, and nothing is changed when it is not ok.
    // The table whose cells include the cell, or -1; and the one whose header row, data, or totals row it is in is the same table.
    int tableAt(int sheet, quint32 row, quint32 col) const;
    // The cells the table (or pivot table) that includes the cell covers, header row and totals row too, or an invalid range when the cell is in none.
    jp::office::sheet::CellRange tableAreaAt(int sheet, quint32 row, quint32 col) const;
    jp::office::sheet::CellRange pivotAreaAt(int sheet, quint32 row, quint32 col) const;
    // Insert > Table: the cells of `range` become a table. With `hasHeaders` the first row holds the names of the columns (a cell that is not text becomes the text it shows, an empty one is
    // named, and two of one name are numbered); without, the table has no header row and its columns are named Column1, Column2, and so on. A table needs a row of data: a single row
    // with headers is given the empty row under it. `made` is the table's place.
    Outcome makeTable(int sheet, const jp::office::sheet::CellRange &range, bool hasHeaders, const QString &style, int *made = nullptr);
    // ---- Get Data (editdata.cpp). The rows of `data` become a table at the cell, with its header row first and each column in its kind ('t' text, 'n' number, 'b' true or false, 'd' date); `source` is kept in the
    // table (DataConnection::text). Cells that hold something are replaced only when `replace` says so (cellsHoldData tells the window to ask). refreshDataTable puts the rows of a table read again in the
    // table, which grows or shrinks to them; the columns must be the table's. `made` is the table's place.
    Outcome placeDataTable(int sheet, quint32 row, quint32 col, const jp::office::sheet::DataRows &data, const QVector<char> &kinds, const QString &source, bool replace, int *made = nullptr);
    // `fileColumns` are the names the file's columns had when the table was made (empty for an older link); the columns the person added beside them are kept, and the formulas of added columns are filled into new rows. `onlyCheck` says whether it would be done, and changes nothing. `newSource` (when not empty) is the table's source text from now on (when it ran and the rows it gave), in the same step of Undo.
    Outcome refreshDataTable(int table, const jp::office::sheet::DataRows &data, const QVector<char> &kinds, const QStringList &fileColumns = QStringList(), bool onlyCheck = false, const QString &newSource = QString());
    // The table takes the columns and rows the edited steps of its query made, in their order, in one step of Undo (refused when the table holds columns the person added, or a formula names a column that changes).
    Outcome reshapeDataTable(int table, const jp::office::sheet::DataRows &data, const QVector<char> &kinds, const QStringList &fileColumns, const QString &newSource);
    // The columns of a table that a reshape would change (a column goes, or another one is in its place; a column only renamed, with the same values, is not changed), as cells of the sheet, and what in the
    // workbook (a defined name, a conditional format, a formula in a cell) refers to those cells by address and would then read other data: each as words, at most `most`. Charts are the window's to look at.
    struct ChangedColumns {
        int sheet = 0;
        QVector<jp::office::sheet::CellRange> ranges;
        QStringList uses;
    };
    ChangedColumns usesOfChangedColumns(int table, const jp::office::sheet::DataRows &data, const QVector<char> &kinds, int most = 6);
    // Whether a reference in text (a cell, "$A$3", "Sheet1!B2:B5", or a formula), seen from the sheet `ownSheet`, is to cells of `changed`: the window asks it of what it holds (a form control's cell, a shape's link).
    bool readsChangedColumns(const QString &text, int ownSheet, const ChangedColumns &changed) const;
    Outcome removeDataLinks(int *removed = nullptr);   // the link to the file of every table that has one: the tables stay
    int dataLinkCount() const;
    bool cellsHoldData(int sheet, const jp::office::sheet::CellRange &range) const;
    QStringList dataTableNames(const QStringList &header) const;   // the names the columns of a loaded table get
    // Why a name can't be a table's (not `except`'s own), in a sentence; empty when it can: not a valid name, or another table's or a defined name, in any case.
    QString tableNameProblem(const QString &name, int except) const;
    // Whether a table (on a sheet that is there) has the name (any case): a defined name can't be the same.
    bool tableNamed(const QString &name) const;
    // Turns the table back into plain cells: the cells keep what they hold and how they look (the style is drawn no more), and the formulas that named the table's columns name the cells.
    Outcome tableToRange(int table);
    Outcome renameTable(int table, const QString &name);
    // Remove Duplicates: the rows of the table's data that repeat an earlier row in the columns given (by place in the table; the texts compared in any case, as they show) are taken out and the rows
    // under them move up; the table gets shorter and its row of totals moves up with it. `removed` is how many rows went. Not ok, and nothing changed, if no column is given or a row to be moved
    // holds a formula that is not its column's own.
    Outcome removeTableDuplicates(int table, const QList<int> &columns, int *removed = nullptr);
    // The engine under it (and the Data tab's command): the rows of `data` (its first and last data row and its columns; compared columns by place from its first column) that repeat an earlier row,
    // as the cells show in any case, are deleted as cells shifted up and as many empty cells put in under the end of the rows that move (`data` and `carried` rows under it); one step. Not ok,
    // and nothing changed, for no column, locked cells on a protected sheet, a sheet that can't be edited, or more than kMaxDuplicateRuns separate runs of repeats.
    Outcome removeDuplicateRows(int sheet, const jp::office::sheet::CellRange &data, const QList<int> &columns, int *removed = nullptr, quint32 carried = 0);
    // The same for a plain range as selected (the first row its names, when `hasHeader`).
    Outcome removeDuplicates(int sheet, const jp::office::sheet::CellRange &range, bool hasHeader, const QList<int> &columns, int *removed = nullptr);
    // The marks of a table's look and the filter buttons.
    struct TableMarks {
        QString style;
        bool firstColumn = false, lastColumn = false, rowStripes = true, columnStripes = false, filterButtons = true;
    };
    Outcome setTableMarks(int table, const TableMarks &marks);
    // A table style of the workbook's own, made of the looks of some parts of a table (one step of Undo; Undo takes it out again unless the file has been saved with it). Refused with a reason
    // when the name is empty or taken.
    Outcome defineTableStyle(const QString &name, const QVector<jp::office::sheet::Workbook::TableStylePart> &parts);
    // The row of column names on or off. Off: the names' cells are cleared and the table begins at the row under them. On: the row above the table (which must be empty) is the table's, with
    // the columns' names in it.
    Outcome setTableHeaderRow(int table, bool on);
    // The row of totals on or off. On: the row under the table (empty) holds a total for the last column and the word "Total" in the first; off: that row is cleared.
    Outcome setTableTotalsRow(int table, bool on);
    // What a column's total shows: one of the file's words (sum, average, count, countNums, max, min, stdDev, var), "custom" with its formula (no "="), or empty for none; the cell is written.
    Outcome setTableTotal(int table, int column, const QString &function, const QString &custom = QString());
    // A table's cells changed to `range` (it keeps its first cell and header row; it may grow or shrink down and right): the new rows get the calculated columns' formulas, new columns are
    // named, the totals row moves with the last row.
    Outcome resizeTable(int table, const jp::office::sheet::CellRange &range);
    // What a table's cells would be if a cell was typed into (sheet, row, col): the table it would grow, and how, or -1: typing in the row under a table, or the column beside it, adds it.
    struct TableGrowth {
        int table = -1;
        bool row = false, column = false;
    };
    TableGrowth growthByTyping(int sheet, quint32 row, quint32 col) const;
    // Whether a formula typed in the table's cell would make its column a calculated column (the column has no formula, and the cells of its other rows are empty), and the choice not to: the
    // last calculated column made by typing is undone (the cell keeps its formula).
    bool lastEntryMadeCalculatedColumn() const { return m_lastCalculated; }
    Outcome undoCalculatedColumn();
    // The columns' calculated formulas of a table, for a row: the formula (as the cell holds it, with no "=") of the column for that row, or empty for none.
    QString calculatedFormulaFor(const jp::office::sheet::Table &table, int column, quint32 row) const;
    // The table names for a list to offer, and a table's column names; at most `limit`.
    QStringList tableNames(int limit = 200) const;

    // ---- steps put in a slice at a time
    // A step of very many cells is put in a slice at a time (no turn of the window does more than a few thousand cells) and then lies on the undo stack as one step. While it is being put in, the
    // workbook is not changed by anything else (canEdit says so), and it cannot be saved.
    struct SlicedPush {
        Step step;
        QString text;
        size_t next = 0;
        bool began = false;
        bool tablesApplied = false;
        size_t nextNumber = 0;     // the numbers (Step::numbers) put in so far
        size_t fillAt = 0;         // the fill the slices are at, and its next row
        quint32 fillRow = 0;
    };
    std::shared_ptr<SlicedPush> beginSlicedPush(Step step, const QString &text);
    // Puts in about `budget` more cells (0: all); true when the step is all in and is on the undo stack.
    bool continueSlicedPush(SlicedPush &push, qint64 budget);
    bool isSlicing() const { return m_slicing; }
    // A step that fills a column with a formula (or changes a table, with many cells to fill) is put in a slice at a time by the session's own timer, as one step of Undo; a small one is put in at
    // once. `fillPending` says one is going on, and `finishFills` puts in what is left at once (for a save, a test, or a tool).
    // False when the in-thread mode refuses it for its size (see pushStep).
    bool startFill(Step step, const QString &text);
    bool fillPending() const { return bool(m_fill); }
    void finishFills();
    // The most cells a step is put in at once (more are put in by slices).
    static constexpr qint64 kFillAtOnce = 2000;
    // (a test makes a small fill go by slices: the number of cells put in at once, or 0 for the usual)
    static void setFillAtOnceForTest(qint64 cells) { s_fillAtOnceForTest = cells; }
    static inline qint64 s_fillAtOnceForTest = 0;
    // What the slices did (a test counts them): how many cells the biggest slice put in, and how many slices there have been.
    qint64 longestSlice() const { return m_longestSlice; }
    int slicesPushed() const { return m_slicesPushed; }
    // How many number formats have been made for the cells' formats (one for each format, not one for each cell that is shown through it).
    qint64 formatsMade() const { return m_formatsMade; }

    // ---- notes and links (editnotes.cpp)
    // The notes and links as the person has them now.
    const CellAnchors &anchors() const { return m_anchors; }
    // Whether the notes and links of the sheet can be changed; if not, why.
    bool canEditNotes(int sheet, QString *why = nullptr) const;
    bool bookTakesNotes(QString *why = nullptr) const;   // (the kind of file the workbook was read from has a place for notes)
    // Puts a note on the cell (a new one, or in place of the one there), written by `author`: one step named `stepText`. `shown` is whether it is shown all the time.
    Outcome setNote(int sheet, quint32 row, quint32 col, const QString &text, const QString &author, bool shown, const QString &stepText);
    Outcome deleteNotes(int sheet, const std::vector<std::pair<quint32, quint32>> &cells, const QString &stepText);
    // Shows or hides the notes on the cells (those of them that have one): one step.
    // Puts a note's box (where it sits and how large it is, as the file's anchor has it) somewhere else: one step. Not ok, with the reason, for a sheet whose notes can't be changed, a cell with no note,
    // and a note of a conversation of comments.
    Outcome setNoteBox(int sheet, quint32 row, quint32 col, const jp::office::sheet::NoteBox &box, const QString &stepText);
    // The box put back to the default (no place of its own: beside the cell, as large as its words need). Refused as setNoteBox is; nothing is done if it has none.
    Outcome resetNoteBox(int sheet, quint32 row, quint32 col, const QString &stepText);
    Outcome showNotes(int sheet, const std::vector<std::pair<quint32, quint32>> &cells, bool shown, const QString &stepText);
    // ---- comments: threads on cells (editcomments.cpp); each is one step. `author` is the name of the person who writes (a person of that name in the workbook's threads is reused).
    // New Comment starts a thread on a cell that has no note and no thread; Reply adds to the thread; Edit changes the words of comment `index` (0 is the first); Resolve marks the thread
    // resolved, or reopens it; Delete drops comment `index`, and the first comment drops the thread. A thread can be deleted whole, and notes can be made threads of one comment and back.
    Outcome newComment(int sheet, quint32 row, quint32 col, const QString &text, const QString &author, const QString &stepText);
    Outcome replyToComment(int sheet, quint32 row, quint32 col, const QString &text, const QString &author, const QString &stepText);
    Outcome editComment(int sheet, quint32 row, quint32 col, int index, const QString &text, const QString &stepText);
    Outcome resolveThread(int sheet, quint32 row, quint32 col, bool resolved, const QString &stepText);
    Outcome deleteComment(int sheet, quint32 row, quint32 col, int index, const QString &stepText);
    Outcome deleteThreads(int sheet, const std::vector<std::pair<quint32, quint32>> &cells, const QString &stepText);
    Outcome convertNotesToComments(int sheet, const std::vector<std::pair<quint32, quint32>> &cells, const QString &author, const QString &stepText);
    Outcome convertCommentsToNotes(int sheet, const std::vector<std::pair<quint32, quint32>> &cells, const QString &stepText);
    // Gives the cells of the range a link (taking the place of the links that are on those cells), or takes the links on the range away. One step.
    Outcome setLink(int sheet, const jp::office::sheet::CellRange &range, const jp::office::sheet::LinkSpec &link, const QString &stepText);
    // Not ok, with the reason, if a cell of the range is locked on a protected sheet (a cell with nothing in it has the lock of its row or column); the range is looked at cell by cell up to
    // kMaxCellsLockLooked of them, and a larger one is refused.
    Outcome lockedCellsIn(int sheet, const jp::office::sheet::CellRange &range) const;
    // Whether setLink would put the link there: not ok, with the reason, if not.
    Outcome checkLink(int sheet, const jp::office::sheet::CellRange &range, const jp::office::sheet::LinkSpec &link) const;
    Outcome removeLinks(int sheet, const jp::office::sheet::CellRange &range, const QString &stepText);
    // Remove Hyperlinks: the links the range touches are taken away, and the cells of those links that follow the Hyperlink style go back to the Normal style, as one step. Nothing is changed
    // (and the reason is told) for a protected sheet that does not allow links or formatting, or a locked cell on it.
    Outcome removeLinksAndLook(int sheet, const jp::office::sheet::CellRange &range, const QString &stepText);
    // Gives the cell the look of a link: the Hyperlink style, with every part of the cell's own formatting kept over it (its font, size, or color). A cell of a style other than Normal keeps that style.
    Outcome applyLinkLook(int sheet, quint32 row, quint32 col, const QString &stepText);
    // Takes the notes and the links off the cells of the range (what Clear All does besides the cells): one step; nothing to do is ok.
    Outcome clearNotesAndLinks(int sheet, const jp::office::sheet::CellRange &range, const QString &stepText);
    // The notes and links on the cells of the range, as a step's change to take them off.
    // (`keptCut`, if given, is told how many threads with more comments than are read were left, as they are not cleared)
    SideEdit notesAndLinksIn(int sheet, const jp::office::sheet::CellRange &range, int *keptCut = nullptr) const;

    // ---- protection (editprotect.cpp)
    // The things a protected sheet can allow.
    enum class Allow : quint8 { SelectLocked, SelectUnlocked, FormatCells, FormatColumns, FormatRows, InsertColumns, InsertRows, InsertLinks, DeleteColumns, DeleteRows, Sort, Filter, Pivot, Objects };
    // Whether the sheet lets a person do it (it does when it is not protected); if not, why, in a sentence that says what to do.
    bool allows(int sheet, Allow what, QString *why = nullptr) const;
    const jp::office::sheet::SheetProtection &protectionOf(int sheet) const;
    // Whether the cell has its protection setting "locked" (whether or not the sheet is protected).
    bool cellIsLocked(int sheet, quint32 row, quint32 col) const;
    // Whether a cell format (as a cell holds its place) locks the cell.
    bool styleIsLocked(quint32 style) const;
    // Allow Edit Ranges: whether the cell is in a range the protection leaves open (one with no password, or one whose password was given in this session); the title of the range with a
    // password that holds the cell and has not been opened ("" if none); the password of that range was given (it stays open until the workbook is closed); and the ranges replaced, in one step.
    bool inOpenEditRange(int sheet, quint32 row, quint32 col) const;
    QString passwordRangeAt(int sheet, quint32 row, quint32 col) const;
    bool openEditRange(int sheet, const QString &title);
    Outcome setEditRanges(int sheet, const QVector<jp::office::sheet::EditRange> &ranges, const QString &stepText);
    // Protects the sheet as the settings say (or takes the protection off): one step. The password is already a hash.
    Outcome setSheetProtection(int sheet, const jp::office::sheet::SheetProtection &protection, const QString &stepText);
    const jp::office::sheet::WorkbookProtection &workbookProtection() const;
    // Whether Undo (Redo, with `redo`) would take the protection off something a password guards: the hash of the password, and what it guards in words (a sheet's name, or "the workbook").
    bool stepDropsPassword(bool redo, jp::office::sheet::PasswordHash *hash, QString *what) const;
    Outcome setWorkbookProtection(const jp::office::sheet::WorkbookProtection &protection, const QString &stepText);
    // Whether the sheets can be added, deleted, renamed, moved, hidden, or shown; if not, why.
    bool structureOpen(QString *why = nullptr) const;

    // ---- notes, for Find
    // The notes of a sheet as the cells hold them now: the file's, moved with the cells by the edits made since (a note on a cell that was deleted is gone). Made once and kept until a change.
    std::shared_ptr<const std::map<quint64, QString>> notesOf(int sheet, bool *cannot = nullptr, QString *why = nullptr) const;

    // ---- Find and Replace (editfind.cpp)
    // What a cell shows, as text: its value through its number format (the person's marks for the decimal and the digits), a text as it is, TRUE and FALSE, an error's name; empty for no cell.
    QString displayText(int sheet, quint32 row, quint32 col) const;
    // The text of the first cell that holds words (a text value, typed or the text a formula gives; a number, a date, a yes or no, an error, and a formula that gives one of them are passed over, but a number typed as text is words), for the name Save As offers: the first visible worksheet only (a chart sheet there gives none), its cells row by row and in each row from the
    // left, as displayText shows them. Only kMostNameRows rows and kMostNameColumns columns are looked at (a name comes from the top corner; real sheets start in their first few rows), and no cell is worked
    // out: a formula shows the value it holds. An empty text and a text `usable` refuses are not usable; the search goes on past them. Empty when none is found.
    static constexpr quint32 kMostNameRows = 100, kMostNameColumns = 26;
    QString firstUsableText(const std::function<bool(const QString &)> &usable) const;
    // The same as a file writes it, with no language in it ("1,234.50", "1/15/2024"): what the lists of a filter are kept in, so that a file filtered in one language is filtered in another.
    QString neutralText(int sheet, quint32 row, quint32 col) const;
    QString shownText(int sheet, quint32 row, quint32 col, bool neutral) const;
    // The number format of a cell format, made once for each (not for each cell that has it).
    const jp::calc::NumberFormat &formatOfStyle(quint32 style) const;
    // The language the text of cells of the format `style` is checked in (a tag such as "fr-FR"; empty for the program's own), and whether it is not checked at all.
    QString proofingLanguageOfStyle(quint32 style, bool *noProof = nullptr) const;
    // The color as the number it comes to (0xRRGGBB), or -1 for none: a theme color and an RGB that look alike are the same.
    qint64 colorKey(const jp::office::sheet::ColorSpec &color) const;
    struct CellSpot {
        int sheet = 0;
        quint32 row = 0, col = 0;
    };
    // Whether the format of the cell is one that has every field `want` sets (Find by format).
    bool cellFormatMatches(int sheet, quint32 row, quint32 col, const jp::office::sheet::FormatChange &want) const;
    struct ReplaceResult {
        int cells = 0;          // cells that changed
        int occurrences = 0;    // and the places in them
        int threadedLeft = 0;   // notes that are conversations of comments and have the text (replace in notes): left as they are
    };
    // Replace All in notes: puts `with` in place of what matches the pattern in the note of each of these cells (the cells with no note are passed over), as one step for all the sheets.
    // A note that is a conversation of comments is left as it is and counted (`threadedLeft`); the plain notes are changed, and their dates are cleared (the words changed). Nothing is changed,
    // and the reason is told, if a sheet's notes cannot be changed (protected, too many notes), a note would be left with no words or with more than kMaxNoteLength characters, or there are
    // more than kMaxCellsPerEdit.
    Outcome replaceInNotes(const std::vector<CellSpot> &cells, const jp::office::sheet::TextPattern &pattern, const QString &with, ReplaceResult *result = nullptr);
    // Puts `with` in place of what matches the pattern in the text each of these cells holds (a formula with its "=", a constant as it is typed), and enters the new text as if typed: one
    // step. Nothing is changed, and the reason is told, if a cell is part of an array, is locked on a protected sheet, is in a table's header row, would not be a formula any more, or
    // there are more than kMaxCellsPerEdit. (A large one is made a slice at a time: planReplace, prepareReplace, and applyReplace; replaceInCells is all of them at once.)
    Outcome replaceInCells(const std::vector<CellSpot> &cells, const jp::office::sheet::TextPattern &pattern, const QString &with, ReplaceResult *result = nullptr);
    // Apply Names: puts each name in place of the references to exactly its cells, in the formulas of these cells, as one step (nothing is changed, and the reason is told, for the same causes
    // as replaceInCells). `result->occurrences` is how many references became names.
    Outcome applyNamesInCells(const std::vector<CellSpot> &cells, const std::vector<jp::office::sheet::NameTarget> &names, ReplaceResult *result = nullptr);
    // The names whose text is one block of cells on a sheet (the ones Apply Names can put in), in the order of the names.
    std::vector<jp::office::sheet::NameTarget> nameTargets() const;
    struct ReplacePlan;
    std::shared_ptr<ReplacePlan> planReplace(const std::vector<CellSpot> &cells, const jp::office::sheet::TextPattern &pattern, const QString &with, QString *why);
    // Works out the new text of about `budget` more cells (0: all); true when done (or when a cell cannot be changed: applyReplace says why).
    bool prepareReplace(ReplacePlan &plan, qint64 budget);
    Outcome applyReplace(ReplacePlan &plan, ReplaceResult *result = nullptr, qint64 budget = 0);
    // The text a search looks in for a cell: its formula with the "=", else what it holds (a text as it is; a number, true or false, or an error as it is typed). Faster than editText, which makes
    // a text that could be read as something else safe to type.
    QString searchText(int sheet, quint32 row, quint32 col) const;

    // ---- Sort (editsort.cpp)
    // A sort being made: what it reads of the cells (the keys, read a slice at a time by `prepareSort`), the order it comes to (`orderSort`, which reads only the keys and so may be done on another
    // thread while the window goes on), and the one step it is (`applySort`).
    struct SortPlan;
    // The plan for sorting the range; null, with the reason in `why`, if it cannot be: a cell in it is locked or part of an array, merged cells of different sizes (or that span the rows
    // sorted), a header row of a table, more cells than kMaxCellsPerEdit, no level, or a level that is not in the range.
    std::shared_ptr<SortPlan> planSort(int sheet, const jp::office::sheet::CellRange &range, const SortSpec &spec, QString *why);
    // Reads the keys of about `budget` more of the lines to sort (0: all of them); true when every key is read.
    bool prepareSort(SortPlan &plan, qint64 budget);
    // Works out the order from the keys; false if `cancel` was set (nothing then comes of the plan). Reads nothing of the workbook.
    static bool orderSort(SortPlan &plan, const std::atomic<bool> *cancel = nullptr);
    // Puts the cells in the order: one step. Not ok, and nothing changed, if the plan is not ready or the workbook has changed since it was made.
    // With a budget the step is made and put in a slice at a time (`pending` is set while there is more).
    Outcome applySort(SortPlan &plan, qint64 budget = 0);
    // All of it at once (for the tools and the tests): a plan, its keys, its order, and the step.
    Outcome sortRange(int sheet, const jp::office::sheet::CellRange &range, const SortSpec &spec);
    // The sort that a filter (`table` -1: the sheet's) or a table keeps in the file: the cells it was made on, as Sort takes them (with the header row, when the sort left one out), and what each
    // level asked. A sort made inside the range of a filter or a table is kept (as one step with the sort, and undone with it), saved with the file, and made again by Reapply.
    struct SavedSort {
        bool valid = false;
        jp::office::sheet::CellRange range;
        SortSpec spec;
    };
    SavedSort savedSort(int sheet, int table = -1) const;
    // Whether the first row of the range looks like names of columns: all text, with something that is not text in one of the cells under it.
    bool looksLikeHeader(int sheet, const jp::office::sheet::CellRange &range) const;
    // The distinct colors of the cells (cell colors, or font colors) of a column of the range, in the order they first appear, at most `limit`; with `none` set if some cell has no color.
    std::vector<jp::office::sheet::ColorSpec> colorsIn(int sheet, const jp::office::sheet::CellRange &range, bool font, bool *none, int limit = 64) const;

    // ---- Data tools (editdatatools.cpp)
    // Text to Columns: how the text of a column is cut into several.
    struct SplitSpec {
        bool fixedWidth = false;
        QString delimiters;                  // each character cuts ("\t" is a tab)
        bool consecutiveAsOne = false;       // delimiters in a row cut once
        QChar qualifier = QLatin1Char('"');  // text between two of these is not cut (a null character for none)
        std::vector<int> breaks;             // fixed width: the places (counted in characters, from 1) at which a new column begins
        std::vector<int> types;              // for each column that comes of it: 0 General (read as typed), 1 Text (kept as text), 2 not imported, 3 Date as month-day-year, 4 as day-month-year, 5 as year-month-day (text that is not a date in that order stays as it is); General for the ones not told
    };
    // The pieces of each line.
    static QVector<QStringList> splitText(const QStringList &lines, const SplitSpec &spec);
    // The text of the cells of a column (one at a time, as a person would copy it), cut as the spec says and put at (destRow, destCol) as if typed; one step. `*covered` is the cells it filled.
    Outcome textToColumns(int sheet, const jp::office::sheet::CellRange &source, const SplitSpec &spec, quint32 destRow, quint32 destCol, jp::office::sheet::CellRange *covered = nullptr);

    // ---- Filter (editfilter.cpp)
    // A filter being put on a sheet: the conditions it will have, the rows they hide (worked out a slice at a time by `prepareFilter`), and the one step it is (`applyFilter`). The rows hidden
    // by a filter are kept apart from the rows a person hid.
    struct FilterPlan;
    // The most a filter may be asked to do: its rows times its conditions (a filter with more says so, and is not made). A filter with no condition (Clear, Filter off) has none of it.
    static constexpr qint64 kMaxFilterWork = 40000000;
    // The plan for the filter `after` (its range, and the conditions of its columns); null, with the reason in `why`, if it cannot be: the work (rows times conditions) is past kMaxFilterWork, the range is in a table, a column's condition
    // is none that can be worked out, or the sheet cannot be changed. An `after` that is not valid takes the sheet's filter away (the rows it hid are shown).
    std::shared_ptr<FilterPlan> planFilter(int sheet, const jp::office::sheet::AutoFilter &after, QString *why, int table = -1);
    // With a `table`, the filter is the table's own (its buttons and conditions, over its rows of data): the plan is of the table's filter, and it is put in the table (planFilter's other rules
    // hold; a table's filter and another filter on the same rows are refused). tableFilter is the table's filter as a filter over cells (not valid for a table with no buttons).
    jp::office::sheet::AutoFilter tableFilter(int table) const;
    // Works out which rows the conditions hide, a slice (about `budget` cells; 0 for all) at a time; true when it is done.
    bool prepareFilter(FilterPlan &plan, qint64 budget);
    // Puts the filter in, and shows and hides the rows: one step. Not ok if the plan is not done or the cells have been changed since it was made.
    Outcome applyFilter(FilterPlan &plan, const QString &text);
    // How many things the plan does in all (rows and cells looked at): what a window decides by whether to work it out a slice at a time.
    static qint64 filterWork(const FilterPlan &plan);
    // All of it at once: the sheet's filter is `after`.
    Outcome setFilter(int sheet, const jp::office::sheet::AutoFilter &after, const QString &text, int table = -1);
    // The sheet's filter with the condition of one column (from the first column of its range) put in (a condition of kind None takes the column's away).
    jp::office::sheet::AutoFilter filterWith(int sheet, quint32 column, const jp::office::sheet::FilterColumn &condition, int table = -1) const;
    // The same with every column's condition taken away (the buttons stay).
    jp::office::sheet::AutoFilter filterCleared(int sheet, int table = -1) const;
    // Whether a row is hidden by the sheet's filter (and not by hand).
    bool rowFilteredOut(int sheet, quint32 row) const;
    // The rows from `first` to `last` that a filter hides (or, with `any`, that are hidden at all), in order: what a paste or a fill passes over, and a copy leaves out.
    std::vector<quint32> hiddenRowsIn(int sheet, quint32 first, quint32 last, bool any = false) const;
    // The color a color condition asks for, as a color: the one it names, or the one its format in the file has.
    jp::office::sheet::ColorSpec colorOfCondition(const jp::office::sheet::FilterColumn &condition) const;
    // What a filter by icon asks about a cell: the icon its conditional formats give it, as "set:place" (places from 0, the lowest), or nothing. The session does not draw the sheet, so
    // the window gives it (as a sort's spec does); without it a filter by icon is refused.
    // A plan takes the source it is made with and keeps it; the window clears this one after making the plan.
    void setIconSource(std::function<QString(int sheet, quint32 row, quint32 col)> source) { m_iconSource = std::move(source); }
    // The icon an icon condition asks for, as "set:place"; empty for cells with none.
    static QString iconKeyOfCondition(const jp::office::sheet::FilterColumn &condition);

    // Inserts or deletes rows, columns, or cells: the cells after them move over (down, right, left, or up) and everything that refers to them follows (formulas on every sheet, defined
    // names, merged cells, tables, and, in the file, conditional formats, validations, hyperlinks, charts, print areas, and the rest); a reference to cells that are deleted becomes #REF!.
    // One step. Not ok, and nothing changed, if it would cut through an array formula or a table, push cells off the sheet, or the sheet is protected. Rows, columns, and cells are counted
    // from 0; `block` is the cells that are made room for or closed up.
    Outcome insertRows(int sheet, quint32 first, quint32 count);
    Outcome deleteRows(int sheet, quint32 first, quint32 count);
    Outcome insertColumns(int sheet, quint32 first, quint32 count);
    Outcome deleteColumns(int sheet, quint32 first, quint32 count);
    Outcome insertCells(int sheet, const jp::office::sheet::CellRange &block, bool shiftDown);
    Outcome deleteCells(int sheet, const jp::office::sheet::CellRange &block, bool shiftUp);
    // Whether the edit can be made now, and if not, why (a sentence).
    bool canMove(const jp::office::sheet::StructEdit &edit, QString *why = nullptr) const;
    // The worker held back for a read of the formulas' nodes (Calculation::content with its nodes, the graph): null when this thread has it held already, or no worker serves. Let it go (reset, or the end of
    // the scope) before anything that takes a hold of its own, such as pushStep: a second hold on one thread waits for the first for ever.
    std::shared_ptr<void> holdForReads() const;
    // For a change the rules of a step make (what Undo and Redo do run under a hold of the caller's, or not): true when the worker is held back for it now, in `held`, or by this thread already (a second hold on
    // one thread would wait for the first for ever, and is refused: the change must not be dropped for that); false when the worker can't be held, as before the workbook is open.
    bool holdOrHere(std::shared_ptr<void> *held);
    // The whole content of one cell (its nodes too), read with the worker held back for that one read unless this thread has it.
    jp::office::sheet::Calculation::CellContent contentHeld(int sheet, quint32 row, quint32 col) const;
    // The results the worker tells name cells by the ids of their rows and columns, which edits of rows and columns do not change, so a batch in flight when one is made lands on the right cells.
    // `dropStale` takes out of a batch those worked out under an epoch older than the stamp of the cell's formula (an edit moved cells one by one, or put the ids in order again, after they were
    // worked out: they name what was at the place then); the formula is worked out again.
    void dropStale(std::vector<jp::grid::ValueStore::Item> *items);   // (the window counts the values it takes with Calculation::valuesTaken, before it calls this)
    // A batch of results (or items made from the ids of cells) with the places of the cells, in the order they are now, for the view to draw them again; those whose row or column is deleted are left out.
    std::vector<jp::grid::ValueStore::Item> placed(const std::vector<jp::grid::ValueStore::Item> &items) const;
    // The stamps of values in flight that no value still on its way is older than (a last batch of the worker's: `epochs` are the sheets' when it was sent) are let go of.
    void pruneStamps(const std::vector<quint32> &epochs);
    // Takes out of a batch of results those for a sheet that is not there any more (a sheet added and taken away by Undo while the worker was still working out its formulas).
    void dropRemovedSheets(std::vector<jp::grid::ValueStore::Item> *items) const;

    // ---- the clipboard
    // What a paste puts: everything the cells have (All), their formulas or values, their values (a formula's result), or their formats; an operation made with the cells already there (the
    // numbers of the copy added to them, ...); the cells that are empty in the copy left alone; the block turned over (rows become columns).
    struct PasteOptions {
        enum class What { All, Formulas, Values, Formats, AllExceptBorders, FormulasAndNumberFormats, ValuesAndNumberFormats, ColumnWidths, Comments, Validation, MatchDestinationTheme } what = What::All;
        enum class Operation { None, Add, Subtract, Multiply, Divide } operation = Operation::None;
        bool skipBlanks = false;
        bool transpose = false;
        // (MatchDestinationTheme is All, with the colors and fonts that name the theme following this workbook's theme: otherwise a paste from another workbook keeps what the cells showed there)
        bool destinationTheme = false;   // the session's own: set from MatchDestinationTheme
        bool useDefault = false; // the window decides `what` when it has read the clipboard (Set Default Paste: by where the cells were copied); not read by the session
        bool fileForm = false;   // pasteText: the texts are in the form a file has them (a point in a number, a formula in its English form), whatever the person's locale
        bool richText = false;   // Paste Special > Formatted Text: a table of Rich Text Format is read even where the clipboard offers HTML too (the window reads it; the session does not)
    };
    // This workbook's name for the clipboard: a copy made here carries it.
    qint64 token() const { return m_token; }
    // The cells of a range as the clipboard holds them (the block less the rows and columns past the last the sheet has cells in; invalid, with no cells, past kMaxCellsPerEdit). Reads the
    // sheet, holds nothing.
    ClipData copyCells(int sheet, const jp::office::sheet::CellRange &range, bool cut) const;
    // What a copy took, as a small workbook with the look of its cells, its column widths and row heights, and merges (the range as an object on a page).
    jp::office::sheet::RangeBook rangeBookOf(const ClipData &clip) const;
    // Pastes at the first cell of `target` (or, if `target` is a whole number of times the block, over all of it): one step. Not ok, and nothing changed, if a cell it would change is part of
    // an array or a table's header or locked, or there are too many.
    Outcome paste(int sheet, const jp::office::sheet::CellRange &target, const ClipData &clip, const PasteOptions &options);
    // The same for texts in a table (from another program), entered as if typed. `rich` (a table of Rich Text Format, whose rows are `table`) brings each cell's look and the merged cells with the
    // words, as a paste of everything does (not under Values, Formulas, or an operation), and says what the table had that cells cannot take.
    Outcome pasteText(int sheet, const jp::office::sheet::CellRange &target, const QVector<QStringList> &table, const PasteOptions &options, const RichTable *rich = nullptr);
    // Cut and paste: the cells of the block go to the other place over what is there, and what refers to them follows. One step.
    Outcome moveCells(int sheet, const jp::office::sheet::CellRange &source, int toSheet, quint32 toRow, quint32 toCol);
    // The same, but the cells in the way are not written over: room is made for the block first (the cells at its place move down, or right), and the block goes there. One step; what points at
    // the cells follows. Not ok, and nothing changed, if either part is refused (a protected sheet, a merged range or an array that would be cut, a pivot table), or the block is in its own way
    // (some of its cells would be shifted and some would not).
    Outcome moveCellsInserting(int sheet, const jp::office::sheet::CellRange &source, quint32 toRow, quint32 toCol, bool shiftDown);
    // Copied cells put between others: room is made at the place for a block of the clip's size (the cells there move down, or right), and the clip is pasted in it as `options` say. One step;
    // not ok, and nothing changed, if either part is refused. The room is for the cells the paste writes: it covers the rows a filter hides in the way, as a paste passes over them.
    Outcome insertCellsPasting(int sheet, quint32 row, quint32 col, const ClipData &clip, bool shiftDown, const PasteOptions &options);
    // For a test: called between the two parts of the one above, to change something the second part would then refuse.
    void setBetweenStepsHook(const std::function<void()> &hook) { m_betweenStepsHook = hook; }

    // The width of columns and the height of rows: one step. A `SizeChange` sets the size (the width in characters of the widest digit, with the padding; the height in points), hides or
    // shows, or both; `custom` says that a person set the size (a fit to the contents is not custom, and a column that is not custom is widened to fit a number typed in it).
    struct SizeChange {
        bool setSize = false;
        double size = 0;
        bool custom = true;
        bool setHidden = false;
        bool hidden = false;
    };
    // The outline of the rows or columns changed (see outline.h): the levels, which lines are hidden, and which summary lines say their group is collapsed; one step.
    Outcome changeOutline(int sheet, bool columns, const std::vector<OutlineChange> &changes, const QString &text);
    // Auto Outline: the rows and the columns get the groups the formulas of the sheet call for (a formula that reads two lines or more of cells that lie wholly before or after its own line
    // makes them a group; a block of both kinds makes one, in the direction the formula lies from it), replacing the outline there is, as one step. The formulas are read with the worker held
    // back. A sheet that has an outline is not changed until `replace` says to (the same call is made again with it): it is refused with `confirm`, and `problem` asks. At most `maxFormulas`
    // formulas are read (more is refused, with nothing done). Clear Outline takes the outline of both away, as one step. Both leave the sheet as it was when either part is refused.
    struct AutoOutlineReport {
        bool groupsFound = false;     // some formula called for a group (else nothing is changed, whatever outline the sheet has)
        bool changed = false;         // the outline is now different (a step was made)
        bool tooDeep = false;         // groups lay inside others deeper than an outline holds: the deepest are one level
        int tooLong = 0;              // groups left out for covering too many lines
        qint64 cellsRead = 0;         // the cells whose content was looked at: the cells that hold a formula, not every cell of the sheet
    };
    Outcome autoOutline(int sheet, AutoOutlineReport *report = nullptr, bool replace = false, qint64 maxFormulas = kMaxAutoOutlineFormulas);
    Outcome clearOutline(int sheet);
    // Gives the summary rows and summary columns of the outline their level styles (RowLevel_1, ColLevel_1, and so on: level 1 is the outermost; a line that sums up groups of two levels
    // takes the outer one): those of the groups that have a line in the range, or of the whole sheet when the range is one cell. The places come from the outline and the sheet's summary
    // settings. One step of Undo; `styled` is the number of rows and columns given a style (0 when nothing is grouped, and then nothing is done).
    // With `lenient` (Auto Outline and Subtotal, which have made the outline already): a sheet that cannot be given the styles, or has more lines than `kMaxOutlineStyled`, is left unstyled, with
    // `note` telling why when the person can do something about it, and no step is undone.
    Outcome applyOutlineStyles(int sheet, const jp::office::sheet::CellRange &range, const QString &text, int *styled = nullptr, bool lenient = false);
    static constexpr qint64 kMaxOutlineStyled = 1000;   // the most summary rows and columns styled at once (a real outline has a few hundred; this many take about a second, and the time grows with the square)
    static constexpr qint64 kMaxAutoOutlineFormulas = 1000000;
    // The most lines a group made by Auto Outline may have (a longer run, as one that reads to the bottom of the sheet, is not a group a person made).
    static constexpr qint64 kMaxAutoOutlineLines = 100000;
    // The outline the rows (or the columns) of a sheet have now.
    Outline outlineOf(int sheet, bool columns) const;
    // The sheet's default sizes and where its outline puts the summary lines (summaryBelow, summaryRight).
    jp::office::sheet::SheetFormat sheetFormat(int sheet) const;
    // How many outlines have been made so far (counted, for tests), and a number that changes whenever the rows' or columns' sizes, hiding, or outline, or their places, may have (a step
    // done, undone, or redone): an outline made at one number is the outline until the number changes.
    qint64 outlinesBuilt() const { return m_outlinesBuilt; }
    qint64 outlineRevision() const { return m_outlineRevision; }
    Outcome resizeColumns(int sheet, quint32 first, quint32 last, const SizeChange &change, const QString &text);
    Outcome resizeRows(int sheet, quint32 first, quint32 last, const SizeChange &change, const QString &text);
    // Columns each given its width in one step (a fit to the contents of several): the column and the width.
    Outcome fitColumns(int sheet, const std::vector<std::pair<quint32, double>> &widths);
    Outcome fitRows(int sheet, const std::vector<std::pair<quint32, double>> &heights);
    // Heights (in points) that the text of rows needs, for the rows whose height is not a person's: put in the sheet with no step of Undo (see editsize.cpp). The number of rows changed.
    int setAutoRowHeights(int sheet, const std::vector<std::pair<quint32, double>> &heights);
    // A number typed in a column that has the width it began with widens it to hold it: the width is added to the step of the entry (the last on the stack, which must be an entry in
    // that column); false if it was not.
    bool widenColumnWithEntry(int sheet, quint32 col, double width);
    // The default width of the columns of a sheet and the default height of its rows (those that have no size of their own): one step. The width is as a SizeChange has it (characters
    // of the widest digit, with the padding), the height in points; one that is not given is left as it is.
    Outcome setDefaultSizes(int sheet, std::optional<double> columnWidth, std::optional<double> rowHeight, const QString &text);
    // Where the outline of a sheet puts its summary lines: below the rows it sums up or above them, and right of the columns or left of them. One step of Undo (called `text`); nothing is
    // done when they are there already.
    Outcome setOutlineDirection(int sheet, bool summaryBelow, bool summaryRight, const QString &text, bool bySubtotal = false, std::optional<bool> applyStyles = std::nullopt);
    // What Subtotal remembers of the rows' summary places, for Remove All: they were `was` before the first Subtotal that changed them to `now`. Any change of the places that is not Subtotal's or Remove All's (`bySubtotal`)
    // forgets it; it is given back only while the sheet still has `now`.
    void noteSubtotalDirection(int sheet, bool was, bool now) { m_subtotalDirection[sheet] = std::make_pair(was, now); }
    std::optional<bool> subtotalDirectionBefore(int sheet) const;
    // ---- the sheets (one step each, undone, redone, and saved: the formulas that name a sheet follow it when it is renamed, and have #REF! for it when it is deleted)
    // The places of the sheets in the order of the tabs (those deleted are not among them, and hidden ones are).
    QVector<int> sheetOrder() const;
    // Whether a name can be a sheet's (not `except`'s own): 1 to 31 characters, none of : \ / ? * [ ], not beginning or ending with an apostrophe, not "History", and not another sheet's, in any
    // case; else why.
    bool validSheetName(const QString &name, int except, QString *why = nullptr) const;
    // The name a new sheet is given ("Sheet4"), and a copy of `sheet` ("Data (2)").
    QString newSheetName() const;
    QString copyName(int sheet) const;
    // A new sheet, or a copy of one, put before the sheet `before` in the order (-1: at the end); `made` is its place. `name` empty is the name given by newSheetName (copyName for a copy).
    // A copy has the cells, formats, sizes, merged ranges, and rules of the sheet, and what its file says of its protection, filter, links, page setup, page breaks, outline, and the look of
    // its data bars; a sheet with a table can't be copied. What is left out (pictures, charts, notes, and the like) is said by the outcome's `problem`, with `ok` true.
    Outcome insertSheet(int before, const QString &name, int *made = nullptr);
    // A new chart sheet (no cells; it holds one chart), put as insertSheet puts a sheet.
    Outcome insertChartSheet(int before, const QString &name, int *made = nullptr);
    // Whether a sheet can be added (or, with `adding` false, deleted) now: the checks those steps make, asked before a group of steps is begun; else why.
    bool canChangeSheetList(bool adding, QString *why = nullptr);
    // `drawn`, when given, says that the window carries the objects over the cells to the copy itself: the note then names what it could not carry (this list) and not the pictures and charts.
    Outcome copySheet(int sheet, int before, const QString &name, int *made = nullptr, const QStringList *drawn = nullptr, const QStringList *namesLeft = nullptr);
    // ---- a sheet copied to ANOTHER workbook (sheettransfer.cpp). The first workbook's session makes a snapshot of the sheet (plain data: nothing in it points into the first workbook), and the
    // second's puts it in as a new sheet, in one step of Undo. The two never hold each other's cells: the snapshot is made with the first held back and let go, and then the second is held.
    struct TransferCell {
        quint32 row = 0, col = 0;
        jp::office::sheet::Calculation::CellContent content;   // a formula is as the first workbook writes it; `style` is its place THERE
        jp::calc::Value shown;                                // what the cell showed (a formula's result)
        qint32 look = -1;                                     // the place in `SheetExport::looks` of its format (-1: the first format)
        bool freeze = false;                                  // the cell comes as the value it shows (it uses a name, a table, or is part of an array)
        std::optional<jp::office::sheet::RichText> rich, richResolved;   // a text with formatting inside it: the runs, with the fonts they name (the second: with the colors given as the colors they show, when that differs)
        bool link = false;                                    // the formula reads another sheet of the first workbook (it becomes a link, and shows what the first workbook shows now)
    };
    struct SheetExport {
        QString bookName;               // the first workbook's file name (empty when it has never been saved)
        QString bookPath;               // and the file (empty when it has never been saved)
        QString sheetName;
        QString themeKey;               // the first workbook's theme as text (themeKeyOf)
        bool date1904 = false;
        bool bookChanged = false;       // it has changes that are not saved
        bool readsOtherSheets = false;  // some formula reads another sheet of the first workbook (it becomes a link, which needs the file)
        QStringList together;           // the sheets that travel with this one (their names here): a formula that reads one of them reads its copy, and needs no link
        QStringList linkedSheets;       // the other sheets of the first workbook that the formulas read (the names the link's part lists)
        std::vector<jp::office::sheet::SaveChanges::ExternalCachedCell> linkedValues;   // with changes not saved: what those sheets hold now (the link's cache is made from it)
        std::vector<TransferCell> cells;
        std::vector<jp::office::sheet::FormatChange> looks, resolvedLooks;   // each distinct format of the cells, as it is and with its colors given as the colors they show
        QVector<jp::office::sheet::CellRange> merges;
        std::vector<jp::office::sheet::ColumnSpan> columns;
        std::vector<jp::office::sheet::RowSpec> rows;
        std::vector<qint32> columnLook, rowLook;   // the place in `looks` of each column's and row's own format, by place in `columns` and `rows` (-1: none)
        jp::office::sheet::SheetView view;          // how the sheet is shown: frozen panes, zoom, gridlines, headings, zeros, and the way it reads (where the cursor is and what is scrolled to is not kept)
        jp::office::sheet::SheetFormat format;      // its default row height and column width
        // what else the sheet holds and the copy has: rules of conditional formatting and the looks they apply (each also with its colors given as the colors they show, for a workbook with another
        // theme), rules of validation, notes (by place of the cell), links in cells, the sheet's print setup, its tab color, and the names that belong to it alone (as a file writes them)
        QVector<jp::office::sheet::CondRule> condRules, condRulesResolved;
        std::vector<jp::office::sheet::DifferentialFormat> condLooks, condLooksResolved;
        QVector<jp::office::sheet::Validation> validations;
        std::vector<std::pair<quint64, jp::office::sheet::NoteInfo>> notes;
        std::vector<jp::office::sheet::LinkSpec> links;
        jp::office::sheet::AutoFilter filter;       // the sheet's filter, when it has one the copy can have (its range, and the conditions of its columns by value, text, number, or date)
        bool hasFilter = false;
        jp::office::sheet::PageSetup page;
        jp::office::sheet::ColorSpec tabColor, tabColorResolved;
        struct OwnName {
            QString name, text, comment;
            bool hidden = false;
        };
        std::vector<OwnName> ownNames;
        QVector<jp::office::sheet::SparklineGroup> sparks, sparksResolved;   // the sparklines that read only the sheet itself (and the sheets it goes with), also with the colors given as the colors they show
        std::vector<jp::office::sheet::Table> tables;   // the tables on the sheet (their parts and ids are the other workbook's to make); a formula that names one of them follows its new name
        QVector<jp::office::sheet::IgnoredError> ignoredErrors;              // the cells left out of Error Checking
        jp::office::sheet::ScenarioList scenarios;
        jp::office::sheet::SheetProtection protection;   // the sheet's protection as held: what stays allowed, the stored proof of the password, and the ranges left open (put on last, so the copy is filled first)
        QStringList notCopied;          // what the copy will not have, as words
        QStringList frozenKinds;        // what the cells that come as values were (a fixed list of phrases, in a fixed order; empty when there are none)
        qint64 frozen = 0;              // the cells that come as values
        bool ok = true;
        QString problem;                // when not ok: why
    };
    // The most cells a sheet may have to be copied to another workbook (a test lowers it; 0 puts it back to kMaxCellsPerEdit).
    static void setTransferCapForTest(qint64 cells);
    // Takes the snapshot (`filePath` is the file of the workbook, from the window). Not ok, with the reason, when the sheet can't be copied.
    // `drawn`: what the window's drawing layer has on the sheet, as words (pictures, charts, and shapes made in this session are not in the file yet): they are told with the rest of what is left out.
    // `together`: the names of the other sheets that are copied or moved with this one; what reads them stays a plain reference to their copies, not a link to the file.
    SheetExport exportSheet(int sheet, const QString &filePath, const QStringList &drawn = QStringList(), const QStringList &together = QStringList(), bool extrasOnly = false) const;
    // `extrasOnly`: the cells are not taken (for a copy inside the workbook, which has them already): the notes, links, names of the sheet alone, and sparklines are.
    // Puts what a copy inside the workbook does not make by itself on the new sheet `sheet`, named `name`: the notes and links, the names of the first sheet alone (as names of the copy), and with
    // `sparklines` the sparklines, all reading the copy where they read the first sheet. Answers what could not be put in, in words.
    // The items as a sentence lists them ("a, b, and c"), in the person's language.
    static QString spokenList(const QStringList &items);
    QStringList putExtrasOfCopy(const SheetExport &data, int sheet, const QString &name, bool sparklines);
    // What copying the sheet to the workbook the session has would say before it is done: the reason it can't be (ok false), else what it leaves out and what it makes links of.
    // (what this workbook can't take of a sheet's snapshot, worded as importSheets words it when it leaves it out)
    QStringList transferRefusals(const SheetExport &data) const;
    QStringList transferRefusalLines(const SheetExport &data) const;   // (the same, as the lines of the list in the box that says what will be lost)
    QString condConvertedRefusal() const;   // (why a workbook read from another kind of file takes no rules of conditional formatting; empty when it does)
    // `move`: the first workbook loses the sheet, so what can't come is said as lost.
    Outcome checkImport(const SheetExport &data, bool move = false) const;
    // The same for a new workbook, before one is made (nothing in it can refuse what a workbook can).
    static Outcome checkImportNew(const SheetExport &data, bool move);
    static Outcome judgeImport(const SheetExport &data, bool move, bool date1904, bool noBase, bool noRoom, const QStringList &refusals);
    // Puts the snapshot in as a new sheet (named `name`, else the sheet's own name made fit) before the sheet `before` (-1: last). The outcome's `problem` says what was left out.
    Outcome importSheet(const SheetExport &data, int before, const QString &name, int *made = nullptr);
    // Several snapshots as one step of Undo, all or none: the sheets are made first (so that they read each other), then filled. `names` gives a name each (empty: the sheet's own, made fit); `made`
    // gets their places; `thenDelete` are sheets of this workbook taken out when the others are in (the blank sheets of a new workbook). With `strict` nothing is left out: a part this workbook
    // refuses that checkImport did not say (it is `move`: the first workbook is about to lose the sheet) undoes everything and is refused, with no step left to redo.
    // `carry`, when given, is asked for each sheet once its cells and the rest are in (the sheet's place in `data`, its place here, its name here, and the names here of the sheets it travels with, by the names they had, in lower case) and puts in what the session does not hold, the objects
    // over the cells, as steps of the same Undo; it answers what it could not put in, as words (empty: all of it), and a move that is told something here is undone whole.
    using CarryObjects = std::function<QString(size_t index, int sheet, const QString &name, const QHash<QString, QString> &mates)>;
    Outcome importSheets(const std::vector<const SheetExport *> &data, int before, const QStringList &names, QVector<int> *made, bool strict, const QVector<int> &thenDelete = QVector<int>(), const CarryObjects &carry = CarryObjects());
    // Deletes a sheet (the last that is shown can't be); the sheet and everything in it, its tables too, are kept for Undo, and what named a table of it on another sheet is #REF!.
    Outcome deleteSheet(int sheet);
    Outcome renameSheet(int sheet, const QString &name);
    // Puts a sheet before another in the order of the tabs (-1: at the end).
    Outcome moveSheet(int sheet, int before);
    Outcome setSheetHidden(int sheet, bool hidden);
    Outcome setTabColor(int sheet, const jp::office::sheet::ColorSpec &color);
    // The sparklines of a sheet made into these groups (one step of Undo, called `text`): a group with none left is dropped. Saved as the sheet's extension.
    // The rules of validation (what may be entered) a sheet has, and the same changed: one step. The ranges of a rule are the cells it is for.
    const QVector<jp::office::sheet::Validation> &validationsOf(int sheet) const;
    Outcome setValidations(int sheet, QVector<jp::office::sheet::Validation> rules, const QString &text);
    // Whether the rules of the cells in `where` may be changed: not ok, with the message the app gives for a protected cell, when the sheet is protected and one of the cells is locked.
    Outcome rulesMayChangeOn(int sheet, const QVector<jp::office::sheet::CellRange> &where) const;
    // The checks of Error Checking left out for cells (kept in the file as `ignoredErrors`), and the same changed: one step.
    const QVector<jp::office::sheet::IgnoredError> &ignoredErrorsOf(int sheet) const;
    Outcome setIgnoredErrors(int sheet, QVector<jp::office::sheet::IgnoredError> list, const QString &text);
    // The sheet's scenarios (kept in the file as `scenarios`), and the same changed: one step.
    const jp::office::sheet::ScenarioList &scenariosOf(int sheet) const;
    Outcome setScenarios(int sheet, jp::office::sheet::ScenarioList list, const QString &text);

    // The formatting inside the text of a cell (runs of bold, italic, underline, color, font, and size): what the cell holds, if it is a text that has runs (read from the file, or put in by a
    // step). setRichText gives a text cell the runs (the text is the cell's: one step), or takes them away with none.
    std::optional<jp::office::sheet::RichText> richOf(int sheet, quint32 row, quint32 col) const;
    Outcome setRichText(int sheet, quint32 row, quint32 col, const jp::office::sheet::RichText &rich, const QString &text);
    Outcome setSparklines(int sheet, QVector<jp::office::sheet::SparklineGroup> groups, const QString &text);
    const QVector<jp::office::sheet::SparklineGroup> &sparklinesOf(int sheet) const;
    // Whether a sheet holds any cells (what a person is asked about before it is deleted).
    bool sheetHasCells(int sheet) const;
    // The most rows one resize changes.
    static constexpr qint64 kMaxRowsPerResize = 100000;

    // ---- formatting (one step each; undone, redone, and saved as styles of the file with no format made twice)
    // The cells of a range given a change of their formats: the font, the fill, the borders, the number format, the alignment, or protection (see FormatChange). Whole columns (or whole rows)
    // are given the format as the columns' (rows') own, and the cells in them that have formats of their own are changed too; any other block must be no more than kMaxCellsPerEdit cells.
    // Not ok, and nothing changed, if a cell in it is locked on a protected sheet. `text` is the name of the step in the Edit menu.
    Outcome formatCells(int sheet, const jp::office::sheet::CellRange &range, const jp::office::sheet::FormatChange &change, const QString &text);
    // Replace Fonts: the fonts the cells of the workbook are set in, by name, with how many cells each (a cell that follows the theme's font names none), and the change of one for another in
    // every cell that has it, on every sheet, as one step of Undo. `cells` is how many cells changed. Not ok when a sheet that is protected, or a cell that is locked on it, can't be changed.
    // `styles`, when given, gets the fonts only styles name (the named cell styles, the Normal style among them) and the theme's own fonts are left out; the names are counted once each.
    // `theme`, when given, gets how many cells use the theme's heading font ("+Heading") and body font ("+Body"), for the theme fonts the workbook has.
    QMap<QString, qint64> cellFontsUsed(QMap<QString, qint64> *styles = nullptr, QMap<QString, QString> *theme = nullptr, QMap<QString, qint64> *themeCells = nullptr) const;
    // The fonts are renamed where they stand in the workbook's styles (so every cell format, named style, and the default follow, and the file's own list of fonts is written with the new name in
    // place), as one step of Undo. `cells` is how many cells use the font. Not ok, and nothing changed, when a sheet that has cells in it is protected against formatting.
    Outcome replaceCellFont(const QString &from, const QString &to, qint64 *cells = nullptr);
    // (the steps of Replace Fonts: Undo and Redo give the fonts their names; false when the workbook could not be held)
    // What Replace Fonts changed in memory besides the fonts of the styles: the bytes of the parts that name fonts in their text (before and after), and the fonts the runs of rich text name
    // (the places with the names they had); Undo and Redo give them back, and the window's drawings, charts, and cells are made from them again.
    struct FontText {
        QVector<QPair<QString, QByteArray>> partsBefore, partsAfter;
        QVector<QPair<quint32, QString>> shared;
        QVector<std::tuple<int, quint32, QString>> sheets;
        QString to;
    };
    bool setFontNames(const QVector<QPair<quint32, QString>> &fonts, const QString &from, const QString &to, bool doing, const FontText *text = nullptr);
    bool setThemeFontName(bool major, const QString &name);
    // The workbook's theme (its colors, fonts, and the part they ride on); hasTheme is false for a workbook that has no theme part (a file converted from another format), which can't take one.
    bool hasTheme() const;
    jp::office::Theme theme() const;
    // Gives the workbook this theme as one step of Undo: the cells, cell styles, table styles, shapes, and charts that name the theme's colors and fonts follow it. Nothing is changed (and no step
    // is made) where the workbook has no theme or already has it; `problem` says why not.
    Outcome applyTheme(const jp::office::Theme &theme, const QString &text);
    bool setThemeNow(const jp::office::Theme &theme);   // the step's own work (and Undo's, and Redo's)
    // The steps of a theme change hold each theme's part once, however many steps name it (the history keeps up to kUndoSteps steps); how many such parts are held now, for tests.
    std::shared_ptr<const QByteArray> sharedThemePart(const QByteArray &xml);
    int themePartsHeld() const;
    // The fonts the cells use, by name (a theme font by the typeface it means), each with the names of the sheets whose cells use it, in the order first met (the missing-fonts bar's list).
    struct FontUse {
        QString family;
        QStringList sheets;
    };
    QList<FontUse> fontsInUse() const;
    // Gives every cell that has font `from` the font `to` (the rest of each cell's look stays): one step of the Edit menu for each sheet that has such cells, named `text`; `cells` gets how many
    // cells changed. Not ok, and nothing changed in the sheets after the one that stopped it, when a sheet can't be changed (protected).
    Outcome replaceFont(const QString &from, const QString &to, const QString &text, int *cells = nullptr);
    // The borders of a block: which of its edges (the sides on the outside of the block, the lines between its cells, a diagonal) are given the line; a line of no style takes them away. The
    // cells beside the block that share its outer edges are given the same line on the side that meets it, as in the programs people know.
    enum BorderEdge { EdgeLeft = 1, EdgeRight = 2, EdgeTop = 4, EdgeBottom = 8, EdgeInsideHorizontal = 16, EdgeInsideVertical = 32, EdgeDiagonalUp = 64, EdgeDiagonalDown = 128 };
    Outcome setBorders(int sheet, const jp::office::sheet::CellRange &range, int edges, const jp::office::sheet::BorderSide &line, const QString &text);
    // Clears the formats of the cells in the range (they show General in the first cell format, with no fill or border), the contents and the formats, or both of them.
    Outcome clearFormats(int sheet, const jp::office::sheet::CellRange &range);
    Outcome clearAll(int sheet, const jp::office::sheet::CellRange &range);
    // Merges the cells of the range into one (the cell at the top left keeps its value; the others are emptied, which is asked about first when they hold anything: `confirm` in the outcome,
    // and the same call again with `discard`), merges each row of the range alone (Across), or takes the merges of the range away. Merge and center also centers the cell.
    enum class MergeKind { Merge, MergeAndCenter, Across, Unmerge };
    Outcome mergeCells(int sheet, const jp::office::sheet::CellRange &range, MergeKind kind, bool discard = false);
    // Gives the cells a named style (its place among the style formats: see Workbook::styleNamed), which sets their fonts, fills, borders, number format, alignment, and protection.
    Outcome applyStyle(int sheet, const jp::office::sheet::CellRange &range, quint32 style, const QString &text);
    // The same by the style's name: a style the workbook has, or a built-in one it is given now. Not ok if there is no such style, or the file has no place to keep one.
    Outcome applyStyleNamed(int sheet, const jp::office::sheet::CellRange &range, const QString &name, const QString &text);
    // New Cell Style: a style of the person's own, called `name`, with the look of the cell at `row`, `col` (its number format, font, fill, border, alignment, and protection); it is then
    // offered with the others, and the selected cells are given it. Not ok, with the reason, if the name is empty or taken.
    // ---- conditional formatting (editcond.cpp)
    // The rules of a sheet now, by priority.
    QVector<jp::office::sheet::CondRule> condRules(int sheet) const;
    // Puts a rule on the cells of `rule.ranges` with the look `format` (a font color, a fill, bold, or italic): it goes first (it has the highest priority), as one step of Undo. Not ok, with the
    // reason, if the sheet can't be changed, the rule has no cells, or the sheet has data bars with extensions (which are written back only as they were).
    Outcome addCondRule(int sheet, jp::office::sheet::CondRule rule, const jp::office::sheet::DifferentialFormat &format);
    // Takes away the rules that are on any of the cells of `range` (all the sheet's when it is not valid): one step.
    Outcome clearCondRules(int sheet, const jp::office::sheet::CellRange &range);
    // Manage Rules: the sheet's rules as the manager left them, in priority order, as one step of Undo. A rule that is `changed` (or has no `uid`) is a new one made from `rule` (and `look`, when
    // `newLook`); the others are the sheet's own, by `rule.uid`, and are kept as they are (the file's own element of a rule is not written again, only its priority changes). The order shown is the
    // order the file has after the save. Not ok, with the reason, as addCondRule's.
    struct CondManaged {
        jp::office::sheet::CondRule rule;
        bool changed = false, newLook = false;
        jp::office::sheet::DifferentialFormat look;
    };
    Outcome setManagedCondRules(int sheet, const QVector<CondManaged> &list);
    // The sheet's rules as `after`, one step (a paste of cells with rules).
    Outcome putCondRules(int sheet, const QVector<jp::office::sheet::CondRule> &after, const QString &text);
    // The look (differential format) a rule has, or an empty one.
    jp::office::sheet::DifferentialFormat condLookOf(const jp::office::sheet::CondRule &rule) const;
    // (what a step of the rules does, and what the save puts in the file)
    void setCondRules(int sheet, const QVector<jp::office::sheet::CondRule> &rules);
    void ensureCondUids(int sheet);
    void condFixStale(int sheet);
    void condSaved();
    // What a save puts in the file for the sheet's rules (see editcond.cpp); `sc` gets it (null: only the rules as the save will have them are worked out).
    void condForSave(int sheet, jp::office::sheet::SheetChanges *sc, bool writtenWhole = false);
    void rememberDxf(const jp::office::sheet::DifferentialFormat &format);
    void forgetDxf(qint32 place);
    // Why the rules of the sheet are not changed (empty when they may be).
    QString condRulesRefusal(int sheet);
    // Delete Cell Style: the cells that use the style (their format follows it) go back to Normal, and the style is taken out of the lists of styles (the file keeps it, marked hidden), as one
    // step. Not ok, and nothing changed, for Normal, a name the workbook does not have, or a style used by more runs of cells than are changed at once.
    Outcome deleteCellStyle(const QString &name);
    // Modify (a cell style): the style's look gets the change (what the Format Cells dialog changed), and every cell that follows the style gets the same change, as one step; a cell's own look
    // in what the change leaves alone stays. Not ok, and nothing changed, for Normal, a name the workbook does not have, a sheet that is protected against formatting that has a cell that follows
    // the style, or a style used by more runs of cells than are changed at once.
    Outcome modifyCellStyle(const QString &name, const jp::office::sheet::FormatChange &change);
    // The styles of the workbook that are shown in its lists (not hidden), each as the change that gives its look: what Merge Styles takes from a workbook.
    struct StyleLook {
        QString name;
        jp::office::sheet::FormatChange look;       // as the workbook has it: colors that name its theme stay so
        jp::office::sheet::FormatChange resolved;   // the same with every color as it shows, and the font by its name (what a workbook with another theme takes)
    };
    struct StyleLooks {
        bool busy = false;      // the workbook's worker could not be held back: nothing was read, try again
        QString themeKey;       // the workbook's theme, as text (see themeKeyOf)
        std::vector<StyleLook> styles;
    };
    StyleLooks namedStyleLooks() const;
    static constexpr int kMaxMergedStyles = 1000;
    // Merge Styles: the styles are put in this workbook: one it does not have is added, and one it has by that name (whatever the capitals) with another look is changed to the new look, as
    // Modify does, only if `same` says Replace (Ask: nothing is changed, and the outcome asks, with the number in `problem`; Keep: the workbook's own are left). Styles with the look the
    // workbook's has are passed over. One step; nothing is changed if one cannot be (no room for the style, a protected sheet).
    enum class Same { Ask, Replace, Keep };
    struct MergeReport {
        int added = 0, replaced = 0, kept = 0, alike = 0, left = 0, conflicts = 0;
    };
    Outcome mergeStyles(const StyleLooks &styles, Same same, MergeReport *report = nullptr);
    // (the steps of New Cell Style: pushed after the style is made, and Undo and Redo take it out and put it in again)
    void pushStyleMade(const QString &name, quint32 format);
    bool forgetNewStyle(const QString &name);
    bool rememberNewStyle(const QString &name, quint32 format);
    Outcome newCellStyle(int sheet, quint32 row, quint32 col, const jp::office::sheet::CellRange &range, const QString &name);
    // (the step of Delete Cell Style that takes the style out of the lists: pushed after it is hidden, and Undo and Redo show it and hide it again)
    void pushStyleHidden(const QString &name);
    bool hideStyleNamed(const QString &name, bool hidden);
    bool setStyleLookNow(quint32 xfId, const jp::office::sheet::CellFormat &look);
    bool setDefaultLookNow(const jp::office::sheet::FontSpec &font, const jp::office::sheet::CellFormat &format);
    // The first font changed: the widths of columns are counted in its digits, so every sheet is laid out again.
    void defaultFontChanged();
    // The step that gives the rows with no height of their own the height the new first font needs (`before` and `after` are its height as drawn, in whole pixels): on every sheet whose
    // default height is not one a person gave.
    void pushDefaultHeights(int before, int after, const QString &text);

    // An object over the cells is taken away (Delete with it picked), put there, moved, or changed: one step, which Undo gives back. The hook (setObjectHook) is told the change when the step is
    // done, undone, and done again (`forward`: the object is to have the state after). A step that took an object away is like one that deleted rows: Undo goes back as far as the last such
    // step saved, no further; a step that put one there cannot be done again once the object was taken away and the file saved.
    using ObjectHook = std::function<void(const ObjectEdit &edit, bool forward)>;
    void setObjectHook(ObjectHook hook) { m_objectHook = std::move(hook); }
    // Told when a step that took an object away is forgotten (Undo is given up for it, to stay within kUndoBytes): what the program kept of the object for Undo can go.
    using ObjectForgetHook = std::function<void(int sheet, int id)>;
    void setObjectForgetHook(ObjectForgetHook hook) { m_objectForgetHook = std::move(hook); }
    // Asked, once a delete of rows, columns, or cells is done, which CutKind bits of what is outside the cells (the window's objects) it took. Without one, nothing is.
    using CutHook = std::function<unsigned(const jp::office::sheet::StructEdit &edit)>;
    void setCutHook(CutHook hook) { m_cutHook = std::move(hook); }
    // The kinds a delete may cut and still be undone after a save (kRestoredCuts; a test sets other lists).
    void setRestoredCuts(unsigned kinds) { m_restoredCuts = kinds; }
    void objectForgotten(int sheet, int id)
    {
        if (m_objectForgetHook) m_objectForgetHook(sheet, id);
    }
    Outcome deleteObject(int sheet, int id, const QString &text, const ObjectState &before, const ObjectState &after);
    // The same for any change of objects (all in one step).
    Outcome changeObjects(std::vector<ObjectEdit> edits, const QString &text);
    // The same changes made part of the step that is on top of the stack, if that is a step that changed cells and Redo has nothing: Undo then takes the cells and the objects back together, and Redo
    // does both again (a barcode made again from the cell the step changed). False, and nothing done, if the top step is not such a step (the caller then makes a step of its own).
    bool amendLastStep(std::vector<ObjectEdit> edits);
    // The text of a cell for what is made from it (a barcode linked to the cell): empty for a cell that is empty, holds an error, or is a formula not worked out yet.
    QString linkText(int sheet, quint32 row, quint32 col) const;
    // The text a cell shows (as its format makes it; an error as its name), for a shape that shows the cell. A formula with no value shows nothing.
    bool linkShownText(int sheet, quint32 row, quint32 col, QString *text) const;

    // ---- how the sheets print (editpage.cpp)
    // How a sheet prints now; and a change to it, one step of Undo (nothing if it is as it is). The print area, titles, and breaks follow rows, columns, and cells inserted and deleted.
    const PageSettings &pages() const { return m_pages; }
    Outcome setPageSetup(int sheet, const jp::office::sheet::PageSetup &setup, const QString &text);
    // How a sheet is shown (0 the cells, 1 the page breaks, 2 the pages) and at what zoom in percent: kept for saving, not a step of Undo.
    void setSheetView(int sheet, int kind, int zoom) { m_pages.setView(sheet, kind, zoom); }
    void setSheetPane(int sheet, const jp::office::sheet::SheetView &pane) { m_pages.setPane(sheet, pane); }
    bool viewsChanged() const { return m_pages.viewsChanged() || customViewsChanged(); }
    // The workbook's custom views (named ways to look at it), and the same changed: kept for saving, not a step of Undo.
    const QVector<jp::office::sheet::CustomView> &customViews() const;
    bool customViewsChanged() const;
    void setCustomViews(const QVector<jp::office::sheet::CustomView> &views);

    // The edits that insert or delete rows, columns, or cells since the file was read or saved that are done (not undone), in order: what the objects over the cells are moved by.
    const std::vector<jp::office::sheet::StructEdit> &structureEdits() const { return m_edits; }
    // The sheet the sheet is a copy of (made since the file was read or saved, and done), or -1.
    int copiedFrom(int sheet) const;
    // The renames and deletes of sheets since the file was read or saved that are done (not undone), in order: what the charts' references follow.
    const std::vector<jp::office::sheet::SheetOp> &sheetOperations() const { return m_sheetOps; }

    // The worker's results, as they reach the window (before the window's store has them: the store's value is the engine's before it): kept for saving, those that the engine changed and that
    // differ from what the file holds.
    void noteResults(const std::vector<jp::grid::ValueStore::Item> &items);
    // The worker has told every result there is to tell (the calculation is finished, with no change after it unworked).
    void calculationFinished();

    // ---- links to other workbooks (Inspect Workbook): every cell that reads one keeps the value it shows (each is a step of Undo, which is forgotten after, since the links are gone), a defined
    // name that stands for one becomes #REF!, and the next save leaves the link parts out. `cells` and `names` count what was changed; not ok, with a sentence, when a cell can't be (locked, or in an array).
    int externalLinkCells() const;
    // Edit Links: the workbooks this one reads, in the order of the numbers in its formulas ("[1]Prices!A1" is the first): where each is, as the file says and as a person reads it.
    struct ExternalSource {
        int index = 0;        // from 1, the number in the formulas
        QString target;       // as the file writes it ("file:///C:/data/prices.xlsx", "prices.xlsx", "https://example.org/prices.xlsx")
        QString shown;        // the same as a path or address a person reads (the file: marks and the percent escapes taken off)
        bool web = false;     // an address on the web: never fetched
        bool local = false;   // a file on this computer, not an address on the web
        int state = 0;        // jp::office::sheet::ExternalBooks::State: 0 Ok, 1 Missing, 2 Newer, 3 Unreadable
        bool live = false;    // the formulas read the source file (its values were updated), not what the link stores
        bool network = false; // on another computer: not read, or asked about, until the person asks for this source
    };
    // `withState` asks about the files (it touches them); the list a window makes before the person has said anything is made without.
    std::vector<ExternalSource> externalLinkSources(bool withState = true) const;
    jp::office::sheet::ExternalBooks *externals() const { return m_book ? m_book->externals.get() : nullptr; }
    bool newLinkInUse(int index) const;
    // Breaks the links to one of them (`only`, from 1), or to all (0): each cell that reads it keeps the value it shows, and each name that stands for a place in it is #REF!. When no
    // link is left the saver leaves the link parts out.
    Outcome breakExternalLinks(int *cells = nullptr, int *names = nullptr, int only = 0);
    bool externalLinksDropped() const { return m_dropExternalLinks; }
    void setExternalLinksDropped(bool dropped) { m_dropExternalLinks = dropped; }   // (Break Link and its Undo)
    std::map<QString, std::vector<jp::office::sheet::SaveChanges::ExternalCachedCell>> externalCachedValues() const;   // by link part
    // Update Values: reads the workbook at `path` (the source numbered `index`, from 1) and gives each cell whose formula is only a reference to a cell of it the value that cell has there now. A cell
    // whose formula does more with such a value (`[1]Prices!A1*2`) keeps what its file stored, since the engine does not work out formulas that read another workbook; those are counted in
    // `kept`, with those whose place the source does not have. One step of Undo. Not ok, with a sentence, when the file can't be read.
    struct ExternalUpdate {
        int updated = 0;   // cells given a value from the source
        int kept = 0;      // cells that read the source and keep the value their file stored
        bool cut = false;  // more formulas than are looked at: the rest were not read
    };
    Outcome updateExternalValues(int index, const QString &path, ExternalUpdate *result = nullptr, int onlySheet = -1);   // onlySheet: only the formulas of that sheet
    // What happens to the links when the workbook is opened: ask (the file says userSet), update, or leave the values as stored. Stored in the file (workbookPr updateLinks); one step of Undo.
    enum class UpdateLinks { Ask = 0, Always = 1, Never = 2 };
    UpdateLinks updateLinksMode() const;   // what the file says (and what the person set)
    UpdateLinks openingChoice() const;     // what happens when it opens: the file's "update" is a question; only the person's own choice here updates without asking
    bool updateLinksChosen() const { return m_updateLinks >= 0; }   // the person set the Startup prompt in this session (it then decides, over Options > Security)
    Outcome setUpdateLinksMode(UpdateLinks mode);
    void setUpdateLinksValue(int mode);   // (the step of Undo that the choice makes: -1 for what the file has)
    // The language the text of cells that state none is checked in, for the whole workbook ("fr-FR"; empty: the program's own). Kept in the file (an .ods in its default cell style, an .xlsx in
    // an extension of the workbook part); the old binary forms have no place for it, and a copy in them says so. One step of Undo. A cell with a language of its own keeps it.
    QString workbookProofingLanguage() const;
    Outcome setWorkbookProofingLanguage(const QString &tag);
    void setWorkbookProofingLanguageValue(const QString &tag);   // (the step of Undo that the choice makes)
    // Updates every link whose file is on this computer (the choice "update" at open); `updated` counts the cells given values.
    Outcome updateAllExternalLinks(int *updated = nullptr);
    // A formula typed with the name of another open workbook (`'[Book2.xlsx]Sheet1'!A1`, or `[Book2.xlsx]Sheet1!A1`) reads it through a link made then: the finder (set by the window) gives the file
    // of the open workbook of a file name, or an empty text; the text given back has the number of the link in place of the name. Not changed when no workbook of that name is open.
    void setOpenBookFinder(std::function<QString(const QString &fileName)> finder) { m_openBookFinder = std::move(finder); }
    // The same typed name for a workbook that is not open (`[Budget.xlsx]Sheet1!A1`): the window turns it into a file on this computer, asks the person (naming the whole path), reads it ahead, and gives
    // the path back; or gives an empty text and says in `why` why it is not read (not asked, not found, on the web or another computer, nothing saved yet). It is called when an entry is committed,
    // never when it is only checked. No finder, no link: the entry is refused as before.
    using ClosedBookFinder = std::function<QString(const QString &typedName, QString *why)>;
    void setClosedBookFinder(ClosedBookFinder finder) { m_closedBookFinder = std::move(finder); }
    // Only text a person typed may raise that question. While one of these lives, entries are the person's own (the cell editor's entry, a field of the data form); any other entry of text, from a
    // file or a tool (a scenario's value, a fix, a form control, a choice in a list, a word from the thesaurus), is refused when it names a workbook that is not open, and nothing is asked or read.
    struct PersonTyping {
        explicit PersonTyping(EditSession *s) : m_s(s), m_was(s ? s->m_personTyping : false)
        {
            if (m_s) m_s->m_personTyping = true;
        }
        ~PersonTyping()
        {
            if (m_s) m_s->m_personTyping = m_was;
        }
        PersonTyping(const PersonTyping &) = delete;
        PersonTyping &operator=(const PersonTyping &) = delete;
        EditSession *m_s;
        bool m_was;
    };
    // For a sheet that another program hosts (a sheet on a page, in the in-thread mode of the loader), both off by default, so that JeffCrunch's session is as it was. Links to other workbooks are never
    // followed: no file is asked about or read for a formula, and the cells keep the values the file stored for them, as a link that is not updated does. A formula that names a function which fetches
    // from the web (WEBSERVICE, STOCKHISTORY, IMAGE, RTD) is not accepted when typed: no function of the engine does fetch, and this keeps it so.
    void setNeverFollowLinks(bool on);
    bool neverFollowLinks() const { return m_neverFollowLinks; }
    // In the in-thread mode a macro (beginMacro ... endMacro) is worked out and told when it ends, not at each step in it: the values are final at endMacro (call loader.settle() to force them sooner),
    // as they are at the return of every edit made outside one. The same for a step made while a Hold is taken or from a calcBatch handler: settle() does nothing there, and the next edit's settle does it.
    // Whether every formula is worked out as of the last pass (false while some have the error for want of steps: see kInThreadRecalcSteps), and the sentence that says so for the person (empty when
    // all are): the page that hosts the sheet shows these words, it does not make its own. Recalculate (the loader's) tries the formulas again.
    bool calculationComplete() const { return !m_loader || m_loader->calculationComplete(); }
    QString calculationNote() const;
    void setNoFetchFunctions(bool on) { m_noFetch = on; }
    bool noFetchFunctions() const { return m_noFetch; }
    QString linkTypedReferences(const QString &typed);
    // The links a typed entry needs are made when it is committed, not when it is checked.
    void commitLinkPlan();
    // The links made this way, for the next save.
    std::vector<jp::office::sheet::SaveChanges::NewExternalLink> newExternalLinksForSave() const;
    // Change Source: the source numbered `index` is another file, `path` (a file on this computer). The formulas are not changed; the file's link to it is, at the next save. One step of Undo.
    Outcome changeExternalSource(int index, const QString &path);
    // Used by the step of Undo that Change Source makes: the address the link has (empty for the one the file has).
    void setExternalTarget(int index, const QString &target);
    // The links pointed at another file, for the next save: the address by the name of the link's part.
    std::map<QString, QString> externalSourceParts() const;
    // The custom XML data (what other programs added to the file) is left out at the next save.
    void dropCustomXml() { m_dropCustomXml = true; }
    bool customXmlDropped() const { return m_dropCustomXml; }
    // ---- defined names (see core/nametable.h). Each of these is one step of Undo.
    struct NameDraft {
        QString name;
        int scope = -1;       // the place of the sheet it belongs to; -1 for the workbook
        QString text;         // what it stands for, as typed in the person's locale ("=" in front is allowed)
        QString comment;
        bool hidden = false;
    };
    const NameTable &names() const { return m_nameTable; }
    // The names looked at, counted where every look at one goes through (NameTable::at), for tests: to write a typed name as the workbook defines it they are looked at once for each change
    // of the names, not for each word typed.
    qint64 namesLookedAt() const { return m_nameTable.reads(); }
    // Whether the name is one to show: alive, and not of a sheet that is deleted.
    bool nameListed(int id) const;
    // What the name stands for as the person types it ("=Sheet1!$A$1"), and the value it has (a block of cells is "{…}"); empty for none.
    QString nameTextOf(int id) const;
    QString nameValueOf(int id) const;
    // What a formula typed for the cell (sheet, row, col) comes to, worked out on the spot without writing it (the cells it reads keep the values they have; nothing is recalculated), shown as a
    // person reads it: 12.5, "text", TRUE, {1,2,3;4,5,6}. `typed` has no "=" and is as the person types it. An error is `problem` in plain words; so is a formula that can't be read, and a
    // formula that takes too much working out (`tooMuch`).
    struct Preview {
        bool ok = false;           // a value came out
        bool error = false;        // the value is an error (`shown` is its name, `problem` says it in words)
        bool tooMuch = false;      // too long or too large to work out here (`problem` says which)
        bool busy = false;         // the worker could not be held back just now: try again in a moment
        bool unsupported = false;  // it reads what JeffCrunch does not work out yet, so no value is shown
        bool volatileValue = false;   // it has a different value each time (RAND, NOW, ...): not to be kept
        QString shown, problem;
    };
    Preview previewFormula(const QString &typed, int sheet, quint32 row, quint32 col) const;
    // Why a name can't be made or changed to this, in a sentence (empty when it can); `id` is the name being changed, -1 for a new one.
    QString nameProblem(const NameDraft &draft, int id) const;
    Outcome defineName(const NameDraft &draft, int *made = nullptr);
    Outcome changeName(int id, const NameDraft &draft);
    // Every name that is set to be hidden is shown, as one step of Undo (one pass over the names, which are at most kMaxDefinedNames); `shown` is how many.
    Outcome showHiddenNames(int *shown = nullptr);
    Outcome removeName(int id);
    // Names made from the labels round a block of cells, as one step (core/namesfromcells.h): how many were made, and how many were left out (a label that made no name, a repeat, and a name
    // that is there already is not made again).
    Outcome defineNamesFromLabels(int sheet, const jp::office::sheet::CellRange &block, int edges, int *made = nullptr, int *skipped = nullptr);
    // ---- how the workbook calculates
    CalcSettings calcSettings() const { return m_calcNow; }
    Outcome setCalcSettings(const CalcSettings &settings);
    // ---- precision as displayed (editprecision.cpp)
    // Turning it on rounds every number constant of every sheet to what its cell's number format shows (General keeps the number; a percent, fixed decimals, a currency, a fraction, scientific
    // notation, and a date or time by the least unit shown), and from then on a number typed, pasted, or given by a formula is kept rounded so (the formulas themselves are not changed: the
    // cells that put a value in, `apply`, and the calculation, `storeResult`, round it). It is one step of Undo, with the setting. Turning it off only stops the rounding.
    // A plan is made first (nothing is changed by it, so it may be dropped to cancel), its cells looked at about `budget` at a time (0: all), then it is put in (a slice at a time, with `pending` set while there is more).
    struct PrecisionPlan;
    std::shared_ptr<PrecisionPlan> planPrecisionAsShown(QString *why);
    bool preparePrecision(PrecisionPlan &plan, qint64 budget);
    Outcome applyPrecision(PrecisionPlan &plan, qint64 budget = 0);
    // How many cells the plan has looked at, and how many there are to look at (for a progress bar), and how many numbers it changes.
    static qint64 precisionLooked(const PrecisionPlan &plan);
    static qint64 precisionTotal(const PrecisionPlan &plan);
    static qint64 precisionChanges(const PrecisionPlan &plan);
    // All of it at once (for the tools and the tests). `on` false: the setting is turned off.
    Outcome setPrecisionAsShown(bool on);
    // The most numbers one such step changes.
    static constexpr qint64 kMaxPrecisionNumbers = 8000000;
    // The most one step can change that Undo keeps (what the undo budget holds, kUndoBytes, if less).
    qint64 precisionHolds() const;

    // ---- saving
    // Whether there is anything the file lacks: the undo stack is not at the state that was last saved.
    bool isModified() const { return !m_undo.isClean(); }
    // How many taken-away conditional-format rules of the sheet the last snapshot's save has told the session of (for tests: a copy made for recovery tells nobody).
    qint64 condRawKept(int sheet) const
    {
        const auto it = m_condSnap.find(sheet);
        return it == m_condSnap.end() || !it->second.raw ? 0 : qint64(it->second.raw->size());
    }
    // What the file needs to be made, taken now (nothing is held on to): false, with a message, if it can't be made.
    struct Snapshot {
        jp::office::sheet::SaveChanges changes;
        int strings = 0, numberFormats = 0, cellFormats = 0, fonts = 0, fills = 0, borders = 0, styles = 0, dxfs = 0, tableStyles = 0;   // how many of the workbook's additions are in it
        std::map<quint64, jp::calc::Value> results;            // the results it holds (to be the file's, once it is written)
        std::vector<std::array<quint32, 4>> resizedSpills;      // the formulas of spills it writes whole because their block was resized (see Calculation::resizedSpills)
        std::vector<quint64> touchedFormulas;                  // the formula cells it holds whole, with the results they were given
        std::map<quint64, jp::calc::Value> touchedResults;
        std::map<int, QString> backgroundRels;                 // set by the save: the relationship each sheet names its background picture by now (see SaveReport)
        std::map<int, QString> headerDrawings;                 // set by the save: the drawing of header and footer pictures each sheet names now (see SaveReport)
    };
    // `pivotParts` false: the pivot tables' changed parts are not made (a copy as .xls does not keep the tables, only what they show in the cells; an .ods copy is made from them)
    // `savePath`, when given, is the file the snapshot is written as: a pivot source in another file that the workbook stores by a path from its folder is then written to name the same file from the folder of `savePath`.
    bool takeSnapshot(Snapshot *out, QString *why, bool pivotParts = true, const QString &savePath = QString());
    // The file was written from this snapshot: it is the base now. `package` is the new file's.
    void saved(const Snapshot &snapshot, const jp::office::Package &package);

    // How many cells have been changed since the file was read or saved, and how many formulas' results differ from the file's (for tests and the status).
    // (the marks of cells in rows or columns that are deleted are held, for Undo brings them back; they are not counted, and are not in the file)
    qint64 changedCells() const;
    qint64 changedResults() const;
    // How many results the session keeps by cell for the saver (what differs from the file, what the engine had before, and what the file holds).
    qint64 resultMarks() const { return qint64(m_results.size() + m_engineAtStart.size() + m_fileResults.size()); }
    // How many marks the session has gone through to follow edits of cells moved one by one (the cells marked as changed, the results kept by cell; whole rows and columns move none, for the marks are
    // by the ids of rows and columns: counted, for tests and tools). The marks themselves: how many of each kind (the columns and rows marked as resized by ids).
    // The marks looked at to let go of those on dead ids (counted, for tests: it is 0 for edits that let go of no line).
    qint64 marksSwept() const { return m_marksSwept; }
    qint64 resizedMarks() const { return qint64(m_columnsResized.size() + m_rowsResized.size()); }
    qint64 marksFollowed() const { return m_marksFollowed; }
    // The longest the window waited for the worker to let go (microseconds, by the wall), and the last wait: what an edit costs besides the work of putting the cell in.
    qint64 longestHoldWaitMicros() const { return m_longestHoldWait; }
    qint64 lastHoldWaitMicros() const { return m_lastHoldWait; }
    // For tests: called with the calculation while the worker is held, before the changes of an edit are put in and after (so that a test can count what the edit did to it).
    void setHoldHook(const std::function<void(jp::office::sheet::Calculation *calc, bool after)> &hook) { m_holdHook = hook; }
    // Edits are held off (a save is going on).
    void setBusy(bool busy) { m_busy = busy; }
    bool isBusy() const { return m_busy; }

    // The key of a mark or result kept by cell: the sheet and the ids of the cell's row and column (see Cell::rowId). A row id has 24 bits and a column id 16.
    static quint64 keyOf(int sheet, quint32 rowId, quint32 colId) { return (quint64(sheet) << 40) | (quint64(rowId) << 16) | quint64(colId); }
    static constexpr quint64 kNoKey = ~quint64(0);
    // The key of the cell at a place (kNoKey if the place is off the sheet), and the place a key is at now (false if its row or column is deleted: the cell is not in the file as it is saved).
    quint64 markOf(int sheet, quint32 row, quint32 col) const;
    void markFormatted(int sheet, quint32 row, quint32 col);   // as markTouched for a cell whose format only changed (see m_formatKept)
    bool storedOf(int sheet, quint32 rowId, quint32 colId, jp::calc::Value *out) const;   // what the file holds for a formula's cell, as the model has read it
    void markTouched(int sheet, quint32 row, quint32 col);   // the cell at the place is marked as changed (written whole when the file is made)
    void markColumnResized(int sheet, quint32 col);
    void markRowResized(int sheet, quint32 row);
    bool placeOfMark(quint64 key, int *sheet, quint32 *row, quint32 *col) const;

Q_SIGNALS:
    // The styles changed where they stand (fonts renamed, by a step, Undo, or Redo): the window makes the looks again and draws.
    void stylesChanged();
    // The workbook's theme changed (by a step, Undo, or Redo): what is made from its colors and fonts (shapes, charts, the colors the pickers offer) is made again.
    void themeChanged();
    // The parts that name fonts in their text (shapes, charts, comments), or the runs of rich text, got other fonts, by a step, Undo, or Redo: `parts` are the parts' names.
    void fontTextChanged(const QStringList &parts);
    // The sheets were changed (added, deleted, renamed, moved, shown, hidden, or given a color) by a step, Undo, or Redo: the window makes its tabs again.
    void sheetsChanged();
    // The formatting inside the text of cells of a sheet changed (a step, Undo, or Redo): the window draws the sheet's texts again.
    void richTextChanged(int sheet);
    // The sparklines of a sheet were changed by a step, undone, or redone.
    void sparklinesChanged(int sheet);
    void conditionalFormatsChanged(int sheet);
    // How the workbook calculates was changed (by a step, or by Undo of one).
    void calcSettingsChanged();
    // Cells were changed by an edit, Undo, or Redo (the window draws them again).
    void cellsChanged(int sheet, const std::vector<jp::grid::ValueStore::Item> &cells);
    // Rows, columns, or cells were inserted or deleted (or put back by Undo: `edit` is what was done to the cells then); the window makes its picture of the sheet again.
    void cellsMoved(const jp::office::sheet::StructEdit &edit);
    // The width of columns or the height of rows of a sheet changed (by a step, Undo, or Redo): the window makes its picture of the sheet again.
    void sizesChanged(int sheet);
    // A step of the undo stack could not be undone or done again (the workbook could not be held, or the edit was refused): Undo and Redo of every step are given up, and this says so.
    void stepFailed(const QString &what);
    // A fill that was put in slice by slice is all in (startFill).
    void fillFinished();
    // The tables of a sheet changed (made, taken out, resized, restyled, or renamed, by a step, Undo, or Redo): the window draws the sheet again.
    void tablesChanged(int sheet);
    // How a sheet prints changed (a command, Undo or Redo of one, or an edit of rows, columns, or cells that moved its print area, titles, or breaks).
    void pageSetupChanged(int sheet);
    // The notes or the links of a sheet changed (a command, Undo, Redo, or rows or columns inserted or deleted).
    void anchorsChanged(int sheet);
    // The protection of a sheet changed (-1: the workbook's).
    void protectionChanged(int sheet);

private:
    friend class ChangeCells;
    friend class StyleMade;
    friend class StyleLookChanged;
    friend class DefaultLookChanged;
    friend class StyleHidden;
    friend class FontsRenamed;
    friend class ThemeFontRenamed;
    friend class ThemeChanged;
    std::vector<std::weak_ptr<const QByteArray>> m_themeParts;   // the theme parts the steps of Undo hold (see sharedThemePart)
    // A step could not be undone or done again: every step is forgotten (the workbook is not as the stack says), and `stepFailed` says so.
    void giveUpUndo(const QString &stepText, bool redoing);
    // Forgets every step that is done (and what each holds): Undo does not go back over them.
    void forgetStepsDone();
    // Makes the changes (forward: to `after`; else back to `before`) with the worker held back. False if the worker could not be held.
    bool apply(Step *step, bool forward);
    bool applyStructure(Step *step, bool forward);
    void applySizes(Step *step, bool forward, jp::office::sheet::Calculation *calc);
    bool widenLastStep(int index, int sheet, quint32 col, double width);
    Outcome resize(const SizeEdit &edit, const QString &text);
    // The format a cell that holds nothing has: its row's when the row has one, else its column's, else the first.
    quint32 implicitStyle(int sheet, quint32 row, quint32 col) const;
    // The formats of cells changed: each target is a cell given a change (or its formats cleared); the formats are made with the worker held back, then the step is pushed. Whole columns
    // and rows of the range get their own formats.
    struct RestyleTarget {
        quint32 row = 0, col = 0;
        const jp::office::sheet::FormatChange *change = nullptr;   // the change (the caller holds it until the call is over), or none to clear the formats
    };
    using SizeBuilder = std::function<void(jp::office::sheet::Workbook &, const jp::office::sheet::Calculation &, Step *)>;
    // A style whose look changes (Modify, Merge Styles): its place, the look it had, and the fields that change (with their new values). The cells, columns, and rows that follow it are
    // found (followersOf) before anything is changed, and take only the fields they have what the style had in (restyleFollowers).
    struct StyleChange {
        quint32 place = 0;
        jp::office::sheet::CellFormat before;
        jp::office::sheet::FormatChange change;
        bool defaultFont = false, defaultFormat = false;   // (Normal: the first font, and the first cell format, are changed where they stand, so what uses them follows with no change of its own)
        bool keepsFont = false;                            // (another style whose font is the first one, which Normal is changing: what uses that font by this style is given the look it had, `change`)
    };
    struct FollowPlan;
    bool followersOf(const std::vector<StyleChange> &styles, FollowPlan *plan, QString *why) const;
    Outcome restyleFollowers(const FollowPlan &plan, const QString &text);
    bool normalAllowed(const jp::office::sheet::FormatChange &change, QString *why) const;
    Outcome restyle(int sheet, const std::vector<RestyleTarget> &targets, const QString &text, const SizeBuilder &sizes = nullptr);
    Outcome restyleRange(int sheet, const jp::office::sheet::CellRange &range, const std::shared_ptr<const jp::office::sheet::FormatChange> &change, const QString &text);
    Outcome structure(const jp::office::sheet::StructEdit &edit, const QString &text);
    // The changes a paste makes: the block (`blockRows` by `blockCols`) is put at the first cell of `target`, or over all of it when it is a whole number of times the block. `make` is
    // asked for the change at each place of the block, and says false, with the problem, if the paste can't be made. `merges` are those of the block (from its first cell), put with it.
    struct PasteSpot {
        quint32 row, col;      // the cell the change is for
        quint32 dRow, dCol;    // and its place in the block
    };
    using PasteMaker = std::function<bool(const PasteSpot &spot, CellChange *change, Outcome *problem)>;
    // Where a block put at the first cell of `target` lands: how many times it is tiled over the target, and the sheet's row each row of it is at (the rows a filter hides are passed over; empty when none
    // are in the way). `problem` is set when it would go past the edge of the sheet or is more cells than are pasted at once.
    struct PasteShape {
        quint32 tilesRows = 1, tilesCols = 1;
        quint64 totalRows = 0, totalCols = 0;
        std::vector<quint32> rowAt;
        QString problem;
        quint32 row(const jp::office::sheet::CellRange &target, quint64 place) const { return rowAt.empty() ? quint32(target.row1 + place) : rowAt[size_t(place)]; }
    };
    PasteShape pasteShapeOf(int sheet, const jp::office::sheet::CellRange &target, quint32 blockRows, quint32 blockCols) const;
    // The copy's rules for what may be entered put on the cells a paste wrote (those it had on them are taken off first, as the cells' other contents are written over), as a step of its own to
    // be one step of Undo with the paste. `problem` says what could not be done (nothing is changed then, for the rules).
    // The conditional formats of the copy put on the cells pasted over (those the cells had there are taken off them), as one step; `problem` gets what could not be followed.
    Outcome pasteConds(int sheet, const jp::office::sheet::CellRange &target, const ClipData &clip, const PasteOptions &o, quint32 blockRows, quint32 blockCols, QString *problem);
    // The links and the notes of the copy put on the cells pasted over (a paste of everything: the links those cells had are taken off them first), the links as one step; `problem` gets what
    // could not be done. The cells have been pasted before.
    void pasteLinksAndNotes(int sheet, const jp::office::sheet::CellRange &target, const ClipData &clip, const PasteOptions &o, quint32 blockRows, quint32 blockCols, QString *problem);
    Outcome pasteRules(int sheet, const jp::office::sheet::CellRange &target, const ClipData &clip, const PasteOptions &o, quint32 blockRows, quint32 blockCols, QString *problem, const Outcome *lockBefore = nullptr, bool lockOnly = false);
    Outcome pasteChanges(int sheet, const jp::office::sheet::CellRange &target, quint32 blockRows, quint32 blockCols, const PasteMaker &make, const std::vector<jp::office::sheet::CellRange> &merges,
                         bool withMerges, const QString &text);
    // Whether the rule of validation for a cell allows a value (not ok, with the rule's message, if not).
    Outcome checkRule(int sheet, quint32 row, quint32 col, const jp::calc::Value &value, bool isFormula, const QString &typed) const;
    // The marks kept by cell follow an edit (forward) or its undoing: `edit` is what was done to the cells.
    void followEdit(const jp::office::sheet::StructEdit &edit, StructChange *change, bool forward);
    // Puts in the step the change a sort makes to the state its filter or its table keeps (nothing if it is not inside one, or the state is as it was).
    void addSortState(const SortPlan &plan, Step *step);
    // After a save: forgets the steps up to the last one the saved file can't take back (a sheet added, copied, renamed, deleted, or moved, or an object of the file taken away with nothing kept of it). Every
    // other step stays, rows, columns, and cells deleted among them: Undo of it is made against the saved file (the edit that undoes it goes in the list for the file, and what the file lost is written).
    void forgetDeletesInFile();
    // Puts a step on the undo stack (done, as pushed) and keeps the stack within its bytes.
    // `alreadyDone`: the step was put in a slice at a time already (see SlicedPush): it is put on the stack and not done again.
    // False when the loader's in-thread mode refuses the step for what it would add to the workbook (see refuseGrowth): nothing is done, and m_growthRefusal says why.
    bool pushStep(Step step, const QString &text, bool alreadyDone = false);
    // In the in-thread mode: whether `cells` more cells or `formulas` more formulas would take the workbook past kInThreadMaxCells or kInThreadMaxFormulas (the numbers are what the change adds
    // at the most, counted before it is made); true, with m_growthRefusal set, if they would. Always false with a worker.
    bool refuseGrowth(qint64 cells, qint64 formulas);
    bool refuseGrowthOf(const Step &step);
    // How a command puts in its step. A command that can add cells or formulas (a style on an empty cell, a sum, a fill) uses pushGrowing: a refused step leaves `out` not done, with the session's own sentence,
    // and nothing changed. A command that cannot add any (sizes, names, notes, protection, a sort, a replace) uses pushNoGrowth: refuseGrowthOf counts only cells, fills, and copied sheets, so it never refuses.
    bool pushGrowing(Outcome &out, Step step, const QString &text);
    void pushNoGrowth(Step step, const QString &text);
    QString m_growthRefusal;
    bool amendTopStep(std::vector<ObjectEdit> edits);
    // A text typed in a cell of a table's header row: the column is renamed (the formulas that name it follow, and the table's part when the workbook is saved).
    Outcome typeInHeader(int sheet, quint32 row, quint32 col, int table, int column, const QString &typed);
    // After a typed entry in a table's cell: the table grows, and a formula typed in an empty column becomes the column's (edittables.cpp).
    // These three say false when their step was refused for its size (the entry itself is done; the table is not changed).
    bool growTableAfterEntry(int sheet, quint32 row, quint32 col, const CellChange &entry);
    bool fillTableAfterInsert(int sheet, bool rows, quint32 first, quint32 count);
    Outcome insertAmongTable(int sheet, bool rows, quint32 first, quint32 count, const jp::office::sheet::StructEdit &edit, const QString &text);
    bool tableInsertFills(int sheet, bool rows, quint32 first, quint32 count, qint64 *cells, qint64 *formulas);
    bool calculatedColumnAfterEntry(int sheet, quint32 row, quint32 col, const CellChange &entry);
    void applyTableEdits(Step *step, bool forward, jp::office::sheet::Calculation *calc, jp::office::sheet::Workbook &book, std::set<int> *sheets);
    void applyPivotEdits(Step *step, bool forward, jp::office::sheet::Workbook &book);
    Outcome pushTableStep(Step step, const QString &text);
    bool tableCopiesOf(const std::vector<const jp::office::sheet::Table *> &from, int toSheet, bool sameWorkbook, std::vector<TableEdit> *out, std::vector<std::pair<QString, QString>> *renames, QString *why) const;
    // The work a change of pivot tables is: the tables as they are to be, and the cache when it is read again.
    struct PivotChange {
        int table = -1;
        std::shared_ptr<jp::office::sheet::PivotTable> now;
        bool structure = false;
        int cache = -1;
        std::shared_ptr<jp::office::sheet::PivotCache> cacheNow;
        jp::office::sheet::CellRange source;
        int sourceSheet = -1;
        QString sourceName;
        qint64 moveRow = -1, moveCol = -1;   // the table's first cell, when it is moved
        bool cellsMoved = false;             // its cells are at the new place already
    };
    Outcome pivotStep(std::vector<PivotChange> changes, const QString &text, QStringList *skipped = nullptr);
    // Where a cache's data is now: the sheet and the cells (a table or a name resolved). `over`, if given, is where the person has just said it is.
    struct SourceOver {
        int cache = -1;
        int sheet = -1;
        jp::office::sheet::CellRange range;
        QString name;
        bool external = false;   // the data is in the file `file` (a path the person chose), at `where`
        QString file, where;   // (`file` as a path on this computer)
        QString target;        // the address the cache keeps, when the file is the one it has (as the file stores it)
    };
    // A source in another file, read: the cells, and what the cache stores of where they are. `chosen`: a path the person picked just now (else the cache's address). False, with the notice to show, when the file can't be read (`keeps`: the notice says the pivot table keeps the data it has).
    bool readExternalPivotSource(const QString &target, bool keeps, const QString &where, jp::office::sheet::PivotExternalReads *reads, jp::office::sheet::PivotSource *ps, QString *sheet, QString *ref, QString *name, QString *why) const;
    // A file the person chose or typed for a source: a path on this computer (a relative one from this workbook's folder, which it must have), with the checks an address in a file has. False, with `why`.
    bool chosenPivotFile(const QString &file, QString *path, QString *why) const;
    bool pivotSourceRange(int cache, int *sheet, jp::office::sheet::CellRange *range, QString *why, const SourceOver *over = nullptr) const;
    // A pivot source's cells and their number formats, read from the sheet as the calculation has them.
    // What the text of a source says: a range (of the sheet named, else `defaultSheet`), or the name of a table or defined name (given in `*name`, with its cells in `*sheet` and `*range`). False, with `why`.
    bool parsePivotSource(const QString &text, int defaultSheet, int *sheet, jp::office::sheet::CellRange *range, QString *name, QString *why) const;
    bool pivotNameRange(const QString &name, int *sheet, jp::office::sheet::CellRange *range) const;
    void fillPivotSource(jp::office::sheet::PivotSource *source, int sheet, const jp::office::sheet::CellRange &range);
    std::function<bool(const QString &)> m_pivotFileGate;
    mutable int m_pivotFileReads = 0;
    Outcome refreshPivotCaches(const std::vector<int> &caches, const QString &text, const SourceOver *over = nullptr, bool partial = false);
    // A change that puts text (never read as anything else) or a formula (as the file writes it) in a cell, or clears it.
    CellChange textCell(int sheet, quint32 row, quint32 col, const QString &text);
    CellChange formulaCell(int sheet, quint32 row, quint32 col, const QString &formula);
    CellChange clearedCell(int sheet, quint32 row, quint32 col);
    bool tableFree(int sheet, const jp::office::sheet::CellRange &range, int except, QString *why) const;
    bool cellsEmpty(int sheet, const jp::office::sheet::CellRange &range) const;
    CellChange dataCell(int sheet, quint32 row, quint32 col, const jp::office::sheet::DataCell &cell, char kind);
    bool cellsHoldAnything(int sheet, quint32 row, quint32 col) const;
    jp::office::sheet::EntryOptions entryOptions(int sheet, bool textFormat) const;
    // The change typing `typed` into a cell makes (not a header cell's, not checked against the cell's rule): false, with the problem, if it can't be put in; `none` if it changes nothing.
    bool typedChange(int sheet, quint32 row, quint32 col, const QString &typed, CellChange *change, bool *none, Outcome *problem);
    // Whether a cell of that format on the sheet can't be changed: the sheet is protected and the cell is locked.
    bool isLocked(int sheet, quint32 style, quint32 row, quint32 col) const;
    static QString editRangeKey(int sheet, const jp::office::sheet::EditRange &range);
    QSet<QString> m_openEditRanges;   // the ranges with a password whose password was given in this session (as sheet and title)
    bool formulaHidden(int sheet, quint32 style) const;
    QString shownFormula(const jp::office::sheet::Calculation::CellContent &c) const;
    QString lockedMessage() const;
    bool storedEquals(int sheet, quint32 rowId, quint32 colId, const jp::calc::Value &value) const;   // (the cell named by the ids of its row and column)
    void cleanChanged(bool clean);
    // The steps past the byte limit, oldest first, are forgotten (never the newest that is done).
    void trimUndo();
    int firstHeldStep() const;

    WorkbookLoader *m_loader;
    std::shared_ptr<LoadedBook> m_book;
    jp::grid::ValueStore *m_values;
    bool m_neverFollowLinks = false, m_noFetch = false;   // (see setNeverFollowLinks)
    bool m_movingPivot = false;   // Move Pivot Table is moving the cells of a pivot table
    QUndoStack m_undo;
    std::shared_ptr<qint64> m_undoBytes = std::make_shared<qint64>(0);   // (shared with the steps, which count themselves off as they go, whenever that is)
    qint64 m_undoByteLimit = kUndoBytes;
    QLocale m_locale;
    QString m_formulaLanguage;
    bool m_entryInFileForm = false;   // what is typed is read in the form a file has it (pasteText with fileForm), not as the person's locale writes it
    QList<QStringList> m_customLists;
    int m_previewSheet = -1;   // the sheet that shows a rule of Quick Analysis (previewCondRule), and what it had to give back
    QVector<jp::office::sheet::CondRule> m_previewBefore;
    int m_previewTries = 0;
    QTimer m_previewTimer;
    mutable qint64 m_quickReads = 0;
    qint32 m_previewDxf = -1;
    quint32 m_condUid = 0, m_condUidMark = 0;   // (the uid the last rule made had, and the one it had when the file was last saved)
    struct CondSnap {
        std::map<quint32, int> fileOf;   // the priority each rule has in the file the save writes (known when the save is done: the patch numbers them)
        QVector<jp::office::sheet::CondRule> after;
        std::vector<std::pair<quint32, jp::office::sheet::CondSlot>> slots;   // each rule of the list (by uid) as the patch is told of it
        std::set<int> removed;
        std::set<quint32> restored;
        std::shared_ptr<std::map<int, jp::office::sheet::CondRaw>> raw;
        std::shared_ptr<jp::office::sheet::CondFinal> numbered;
    };
    std::map<int, CondSnap> m_condSnap;        // by sheet: the rules the save in hand writes
    std::set<int> m_condChangedDuringSave;     // the sheets whose rules were changed after that
    std::map<int, std::map<quint32, int>> m_condFileOf;   // by sheet: the priority each rule has in the file, as of the last save
    std::map<int, std::map<int, quint32>> m_condBaseUid;  // by sheet: who each rule of the file is (by its priority in the file)
    std::map<int, std::map<quint32, jp::office::sheet::CondRaw>> m_condRaw;   // by sheet: the bytes of the file's rules that a clear took away, by uid
    std::map<int, std::set<int>> m_condBase;   // by sheet: the priorities of the rules of the file, as they were before the first change since it was read or saved
    std::map<int, bool> m_condWhole;   // by sheet: whether the file's rules are all held whole (looked at once)
    std::set<int> m_condTouched;   // the sheets whose rules differ from the file's
    QHash<QString, QPair<int, int>> m_customIndex;   // each item (in lower case) to its list and its place in it
    QDate m_today;
    bool m_busy = false;
    std::function<void(jp::office::sheet::Calculation *, bool)> m_holdHook;
    std::function<void()> m_betweenStepsHook;
    qint64 m_longestHoldWait = 0, m_lastHoldWait = 0;
    bool m_tracking = false;               // an edit has been made: results are compared with the file's
    bool m_sheetRemoved = false;                     // a sheet added was taken away by Undo (so results may come for sheets that are not there)
    void forgetSheet(int sheet);                     // what is kept by cell for a sheet taken away is let go of
    KeySet m_touched;                                // cells changed by the person (written whole), by sheet, row id, column id
    ResultMap m_results;      // formulas whose value is not the file's
    ResultMap m_formatKept;   // formulas whose cell only had its format changed: the result the file holds, which the saver writes for one that the engine left unworked for want of steps (takeSnapshot has the whole rule); a result the engine worked out is always what is saved
    ResultMap m_engineAtStart;  // for a formula whose result has changed: the engine's value before its first change since the file was read or saved
    qint64 m_token;
    mutable qint64 m_outlinesBuilt = 0;
    qint64 m_outlineRevision = 0;
    std::map<int, std::pair<bool, bool>> m_subtotalDirection;   // by sheet: the rows' summary place before Subtotal changed it, and the place Subtotal gave
    std::map<int, std::tuple<bool, bool, bool>> m_summaryOnDisk;   // by sheet: where the file puts the outline's summary lines (below the rows, right of the columns) and whether it applies the level styles, for a sheet whose step changed them since it was read or saved
    std::set<int> m_formatsChanged;  // the sheets whose default sizes a step changed since the file was read or saved
    bool m_sheetsListed = false;                          // a step changed the list of sheets since the file was read or saved
    std::set<int> m_sheetsRestyled;                       // the sheets a step gave the format of very many cells (drawn again whole)
    std::set<int> m_statesChanged;                        // the sheets a step hid or showed
    std::set<int> m_ignoredChanged;                       // the sheets whose ignored errors a step changed
    std::set<int> m_scenariosChanged;                     // the sheets whose scenarios a step changed
    std::map<quint64, jp::office::sheet::RichText> m_rich;   // the formatting inside the text of cells a person made (by mark): written as runs
    std::set<int> m_validationExtensionChanged;           // those of them whose rules in the 2010 extension list changed (the entry in the file is made again from the rules)
    std::set<int> m_validationsChanged;                   // the sheets whose rules of validation a step changed
    std::set<int> m_sparklinesChanged;                    // the sheets whose sparklines a step changed
    std::set<int> m_tabColorsChanged;                     // the sheets whose tab color a step changed
    std::vector<jp::office::sheet::SheetOp> m_sheetOps;   // renames and deletes of sheets since the file was read or saved that are done (not undone), for the file
    // The sheets copied since the file was read or saved that are done (not undone): the copy, the sheet it is a copy of, and how many edits to rows and columns (m_edits) there were then.
    // The copy's file begins as the file of the sheet, with the edits made to it before the copy (the copy's own cells come from the model).
    struct CopyPoint {
        int sheet = 0, source = 0;
        size_t edits = 0;
    };
    std::vector<CopyPoint> m_copies;
    const CopyPoint *copyPointOf(int sheet) const;
    QString notCopiedNote(int sheet, const QStringList *drawn = nullptr) const;
    void putSparks(QVector<jp::office::sheet::SparklineGroup> groups, int sheet, const std::function<QString(const QString &)> &own, const QString &text, QStringList *notPut);
    void putNotesAndLinks(const SheetExport &data, int sheet, const std::function<QString(const QString &)> &own, const QString &text, QStringList *notPut);
    void putOwnNames(const SheetExport &data, int sheet, const std::function<QString(const QString &)> &own, QStringList *notPut);
    QStringList notCopiedKinds(int sheet) const;
    void applyPermute(jp::office::sheet::CellPermute &p, bool forward);
    void forgetNotes();
    unsigned cutKindsOn(int sheet) const;   // the CutKind bits of what a book holds on (or for) the sheet that a delete of its rows, columns, or cells can cut or shift
    mutable std::map<int, std::pair<qint64, unsigned>> m_rawCuts;   // by sheet: the kinds the file's own part of the sheet and its relationships name (by the part's size, which is what changes when it is saved)
    // Threads (editcomments.cpp): not ok, with the reason, if the notes of the cell cannot be changed; and the changes to cells' notes put as one step.
    Outcome checkThreadCell(int sheet, quint32 row, quint32 col) const;
    QString pasteThreads(int sheet, const jp::office::sheet::CellRange &target, const ClipData &clip, quint32 blockRows, quint32 blockCols);
    Outcome pushNoteChanges(int sheet, std::vector<SideEdit::Note> notes, const QString &stepText);
    bool applySheetEdits(Step *step, bool forward, jp::office::sheet::Calculation *calc, jp::office::sheet::Workbook &book);
    Outcome insertSheetOfKind(int before, const QString &name, int *made, bool chartSheet, const jp::office::sheet::SheetView *view = nullptr, const jp::office::sheet::SheetFormat *format = nullptr);
    Outcome pushSheetEdit(SheetEdit edit, const QString &text, std::vector<TableEdit> tables = {}, std::vector<CellChange> cells = {});
    bool sheetStepsRefused(QString *why);
    bool applyNameEdits(Step *step, bool forward, jp::office::sheet::Calculation *calc);
    void applyCalcEdits(Step *step, bool forward, jp::office::sheet::Calculation *calc);
    void nameChangesForSave(std::vector<jp::office::sheet::NameChange> *out) const;
    std::vector<int> shadowingSheets(const QString &name) const;
    NameTable m_nameTable;
    QString definedNameCase(const QString &word) const;
    mutable QHash<QString, QString> m_nameCases;   // the names that are alive, by their name case-folded, as they are written (for the table's generation m_nameCasesOf)
    mutable qint64 m_nameCasesOf = -1;
    std::vector<jp::office::sheet::NameRename> m_nameRenames;   // names given other names since the file was read or saved that are done (not undone), for the file
    std::function<QString(int, quint32, quint32)> m_iconSource;   // the icons the conditional formats give (see setIconSource)
    CalcSettings m_calcNow, m_calcFile;                          // how it calculates, and how the file says
    std::set<int> m_mergesChanged;   // the sheets whose merged ranges a step changed since the file was read or saved
    std::set<int> m_filtersChanged;  // and those whose filter a step changed
    std::map<int, std::pair<quint32, quint32>> m_filterRows;   // and the rows (from the first to the last) of each whose rows a filter showed or hid
    bool m_slicing = false;          // a step is being put in a slice at a time
    qint64 m_longestSlice = 0;
    int m_slicesPushed = 0;
    mutable qint64 m_formatsMade = 0;
    // The whole field of the slicer last looked at, kept while its table, its data, and the workbook stay the same objects (a look asks only for the buttons that show).
    struct SlicerField {
        const void *book = nullptr, *table = nullptr, *cache = nullptr;
        int slicer = -1;
        struct Place {
            qint32 x;
            bool noData;
        };
        std::vector<Place> places;
        QSet<qint32> shown;
        bool filtered = false;
        qint64 chosenCount = 0;
    };
    mutable SlicerField m_slicerField;
    mutable qint64 m_slicerFieldsBuilt = 0, m_slicerButtonsMade = 0;
    mutable std::unordered_map<quint32, std::shared_ptr<jp::calc::NumberFormat>> m_formats;   // the number formats of the cell formats, made when first wanted
    mutable jp::calc::NumberSymbols m_symbols;   // the marks of the locale, made when first wanted
    mutable bool m_symbolsReady = false;
    std::vector<jp::office::sheet::CellPermute> m_permutes;   // cells put in another order since the file was read or saved, in order, for the file (and for where the notes are)
    struct NotesOfSheet {
        std::shared_ptr<const std::map<quint64, QString>> notes;   // the texts of the sheet's notes now, for Find
    };
    mutable std::map<int, NotesOfSheet> m_notes;
    std::set<quint64> m_columnsResized, m_rowsResized;   // the columns and rows (by sheet and id: keyOf(sheet, 0, column id) and keyOf(sheet, row id, 0)) whose size a step changed since the file was read or saved
    // Marks of cells that an edit of whole rows or columns would have left in the dead (a deleted row's) are let go of when nothing can name the id any more, and the ids of every mark of a sheet are renumbered
    // with the cells when the order is put back to one run.
    void eachStepData(const std::function<void(Step *)> &f);              // (every step on the stack, done or undone)
    void eachStructChange(const std::function<void(StructChange *)> &f);   // (every step on the stack that edited rows, columns, or cells, done or undone)
    void sweepMarks(int sheet, bool rows, const std::vector<jp::calc::IdRun> &released);   // (the marks on ids of these lines that nothing can name)
    qint64 m_marksSwept = 0;
    void renumberMarks(int sheet, bool rows, const std::vector<jp::calc::LineMapCore::Renumber> &table);
    ObjectHook m_objectHook;
    ObjectForgetHook m_objectForgetHook;
    bool m_fileOrderLost = false;   // the file was saved with rows or columns edited (or the ids were numbered again by their places): its formulas are no longer the text of the ids as they were numbered (see takeSnapshot)
    std::vector<jp::office::sheet::StructEdit> m_edits;   // those since the file was read or saved that are done (not undone), for the file
    PageSettings m_pages;
    qint64 m_marksFollowed = 0;
    CellAnchors m_anchors;
    std::vector<jp::office::sheet::SheetProtection> m_fileProtection;   // the protection of each sheet as the file has it now (read, or last saved)
    jp::office::sheet::WorkbookProtection m_fileBookProtection;
    QVector<jp::office::sheet::CustomView> m_fileCustomViews;   // the custom views as the file has them now
    QString m_fileProofingLanguage;   // the workbook's language as the file has it now
    std::vector<jp::office::sheet::ColumnRename> m_renames;   // and the table columns renamed, for the names, validations, rules, and charts that name them
    std::vector<jp::office::sheet::TableRewrite> m_tableRewrites;   // and the tables renamed or made plain cells, for the same
    std::shared_ptr<SlicedPush> m_fill;
    QTimer m_fillTimer;
    qint64 m_fillBudget = 2000;
    void stepFill();
    int m_opSeq = 0;                   // the order renames of columns and tables are made in
    bool m_lastCalculated = false;     // the last entry made its column a calculated column (see lastEntryMadeCalculatedColumn)
    int m_calculatedIndex = -1;        // the place on the undo stack of the step that made it
    Outcome changeNoteBox(int sheet, quint32 row, quint32 col, const jp::office::sheet::NoteBox &box, const QString &stepText, bool reset);
    Outcome pairedWithRoom(const jp::office::sheet::StructEdit &room, const jp::office::sheet::StructEdit *alsoHeld, const std::function<Outcome()> &second, const QString &macroText);
    bool m_pairing = false;            // moveCellsInserting or insertCellsPasting (see pairedWithRoom) is between its two parts: they were asked about together, and the history is not let go of until both are done
    bool m_bigStepAllowed = false;     // see allowNextBigStep
    std::shared_ptr<LineDrops> m_lineDrops = std::make_shared<LineDrops>();
    // With the workbook held: lets go of what the steps that are gone held of the order of rows and columns.
    void letGoOfLines(jp::office::sheet::Calculation *calc);
    // With the workbook held: one slice of the purge of dead cells (see purgeSome), and the window's values and the session's marks of what it let go of.
    bool purgeSliceHeld(jp::office::sheet::Calculation *calc, qint64 budget, bool *dropped);
    QTimer m_purgeTimer;
    // Before an edit of whole rows or columns: if the order of them is near what it may hold, every step that edited it is forgotten and the order is put back to one run (Undo does not go back over those).
    void compactLinesFor(const jp::office::sheet::StructEdit &edit);
    void forgetLineSteps(int sheet, bool rows);
    int m_saveGen = 0;                 // how many times the workbook has been saved
    bool m_dropCustomXml = false;
    std::map<int, QString> m_externalTargets;   // the address each source was changed to (Change Source), by its number; the file's own is not in it
    std::function<QString(const QString &)> m_openBookFinder;
    ClosedBookFinder m_closedBookFinder;
    bool m_personTyping = false;   // (see PersonTyping)
    std::map<QString, std::pair<QString, QString>> m_closedAnswers;   // (this entry: what the window said of each name typed, path and reason, so that one entry asks once)
    QString m_linkRefusal;   // why the last typed workbook was not read (told in place of "the formula can't be read")
    struct LinkPlan {
        QString path;
        int number;
        QString place;   // for a workbook that was not open: the place the person was shown and said yes to (the link reads that one place)
    };
    std::vector<LinkPlan> m_linkPlan;   // the links the entry being typed will make, with their numbers
    int m_planDepth = 0;
    struct PlanScope {
        explicit PlanScope(EditSession *s) : m_s(s) { ++m_s->m_planDepth; }
        ~PlanScope()
        {
            if (--m_s->m_planDepth == 0) {
                m_s->m_linkPlan.clear();
                m_s->m_closedAnswers.clear();
                m_s->m_linkRefusal.clear();
            }
        }
        EditSession *m_s;
    };
    std::set<int> m_savedLinks;        // the links that were made this way and are in the file now
    std::map<int, std::vector<jp::office::sheet::SaveChanges::ExternalCachedCell>> m_linkOpenValues;   // links of a copied sheet whose source had changes not saved: the values it showed, for the cache
    std::set<int> m_newLinks;          // the links made by typing the name of an open workbook, by number (after the file's own)
    int m_updateLinks = -1;            // Startup prompt as a person set it (an UpdateLinks), or -1 for the file's
    std::set<int> m_externalUpdated;   // the links whose values were read again (Update Values): the saver puts those values in the links' own parts
    bool m_dropExternalLinks = false;  // the links to other workbooks are taken out at the next save (see breakExternalLinks)
    int m_forgotBySave = 0;            // the steps the last save made Undo forget (see forgetDeletesInFile)
    CutHook m_cutHook;
    unsigned m_restoredCuts = kRestoredCuts;
    ResultMap m_fileResults;  // what the file holds for formulas whose value there is not the one the workbook was read with (after a save)
};

} // namespace jp::crunch
