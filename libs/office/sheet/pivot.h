#pragma once
// Pivot tables: a pivot cache (the list a table is made from: xl/pivotCache/pivotCacheDefinitionN.xml with its records) and a pivot table
// (xl/pivotTables/pivotTableN.xml: which fields are rows, columns, filters, and values), and the cells the table shows, worked out from the two.
//
// A file stores the cells a table shows in the sheet, and the table's rowItems and colItems (the lines of each axis); working them out here is
// what Refresh does after the cache is read again from the source, and what a change of layout does. A table nobody changed is never written
// again: its parts are kept as the file has them.

#include "calc/dates.h"

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <memory>
#include <vector>

namespace jp::office::sheet {

// What the engine will take in, bounded. A file that has more is refused (the cells stay as it stored them).
constexpr int kPivotMaxFields = 2000;
constexpr qint64 kPivotMaxItemsPerField = 1000000;
constexpr qint64 kPivotMaxRecords = 5000000;
constexpr qint64 kPivotMaxRecordCells = 60000000;   // records times fields
constexpr qint64 kPivotMaxOutputCells = 4000000;
constexpr qint64 kPivotMaxLeaves = 8000000;
constexpr qint64 kPivotMaxItemsPerTable = 2000000;   // the items of all the fields of one table together
constexpr int kPivotMaxDataFields = 1000;
constexpr int kPivotMaxLevels = 64;                    // the fields on one axis
constexpr qint64 kPivotMaxLevelCells = 40000000;       // the leaves of an axis times its levels
constexpr qint64 kPivotMaxFanOut = 60000000;           // each group of records is put in the lines it is a part of, on both axes: the most of those it is put in
constexpr qint64 kPivotMaxCreateCells = 10000000;      // the cells of the data a pivot table is made of on the window's thread
constexpr int kPivotMaxSubtotalKinds = 12;             // the functions a field has for its subtotal lines, one line of each
constexpr int kPivotMaxCalcItems = 500;
constexpr int kPivotMaxCalcDepth = 50;                 // calculated items worked out from one another, one inside the next (1.4 KB of stack each here, more on Windows: see pivotcalc.cpp)                // the calculated items of one cache
constexpr qint64 kPivotMaxCalcWork = 30000000;         // the names a table's calculated items look up, all the cells together
constexpr qint64 kPivotMaxRows = 1048576;            // lines of the rows' axis, and of the columns' (a sheet's rows and columns)
constexpr qint64 kPivotMaxCols = 16384;
// What a part of a pivot table or cache may be once inflated (a table's, a cache definition's, the records').
// (the biggest of the practice workbooks' parts are a table of 0.9 MB, a definition of 0.12 MB, and records of 10 MB; the limits are about thirty times those)
constexpr qint64 kPivotMaxTablePartBytes = qint64(32) << 20;
constexpr qint64 kPivotMaxDefinitionBytes = qint64(64) << 20;
constexpr qint64 kPivotMaxRecordsBytes = qint64(256) << 20;
constexpr int kPivotMaxXmlDepth = 64;
constexpr qint64 kPivotMaxDomElements = 1200000;   // the elements of a part that is made again through a document tree (about a kilobyte and a half each)
// For the tests: other limits for the parts a pivot book takes in (0 for the usual ones).
void pivotSetPartLimitsForTest(qint64 table, qint64 definition, qint64 records);

struct PivotValue {
    enum Kind : quint8 { Missing, Number, Text, Bool, Error, Date };
    Kind kind = Missing;
    bool reading = false;        // (of a text asked for in GETPIVOTDATA only) it also reads as the number in `number`
    double number = 0;   // a number, a day count (Date), a bool (0 or 1)
    QString text;        // text, or the error as the file spells it
    bool isNumeric() const { return kind == Number || kind == Date; }
    bool operator==(const PivotValue &o) const { return kind == o.kind && number == o.number && text == o.text; }
};

// How a field of the cache is grouped (the file's fieldGroup): the dates of a field by their seconds, minutes, hours, days, months, quarters, or years; the numbers of a field in steps of a width;
// or items of a field put in groups by a person. The items of such a field, as the table sees them, are the groups (`items`, the labels), and each record's place in them; the field's own values
// are kept apart (`raw...`) to be written back.
struct PivotFieldGroup {
    enum Kind : quint8 { None, Range, Dates, Discrete } kind = None;
    QString groupBy;               // Dates: seconds, minutes, hours, days, months, quarters, or years; Range: range
    double start = 0, end = 0, interval = 1;   // the bounds (a day number for dates) and the width of a number range
    bool autoStart = true, autoEnd = true;      // the bound is the least (greatest) value, worked out again when the data is read again
    int base = -1, par = -1;       // the field the group is made from, and the field that groups this one in a finer way (its parent)
    bool databaseField = true;     // false: a field the records have no values for (the group of another field)
    QStringList labels;            // the group items' names, in order
    QVector<qint32> discrete;      // (Discrete) for each shared item of the base field, the group it is in
    QString extra;                 // (not in the file) why a group can't be worked out
};

struct PivotCacheField {
    QString name;
    int numFmtId = 0;
    QVector<PivotValue> items;   // the distinct values: the shared items first, then those only the records have
    int sharedCount = 0;         // the shared items the file lists
    bool hasShared = false;      // the file lists shared items (`items` begins with them)
    QVector<qint32> records;     // for each record, the place of its value in `items`
    QString sharedAttrs;         // the attributes of <sharedItems> (kept for writing: containsBlank and the like are made again when written)
    PivotFieldGroup group;
    QString formula;             // a calculated field: its formula over the other fields (it has no records; group.databaseField is false)
    bool hasRaw = false;               // (a field that is the base of a group) `items` and `records` are the groups; these are the field's own
    QVector<PivotValue> rawItems;
    QVector<qint32> rawRecords;
    int rawSharedCount = 0;
    bool rawHasShared = false;
    QString rawSharedAttrs;
    bool isCalculated() const { return !formula.isEmpty(); }
    const QVector<PivotValue> &storedItems() const { return hasRaw ? rawItems : items; }
    const QVector<qint32> &storedRecords() const { return hasRaw ? rawRecords : records; }
    bool storedHasShared() const { return hasRaw ? rawHasShared : hasShared; }
    int storedSharedCount() const { return hasRaw ? rawSharedCount : sharedCount; }
    qint8 numericKnown = -1;   // whether the field holds numbers only, worked out when the cache is read or made (-1: not worked out: pivotFieldIsNumeric then reads the items, and keeps nothing)
};

// A calculated item: an item of a field that is worked out in each cell from other items of the same field (East+West). It is one of the field's shared items that no record has. When a cell
// has two (one on the rows and one on the columns), the one with the higher solve order is worked out last, from cells that have the lower one already. The file's order of the items is the solve order.
struct PivotCalcItem {
    QString field;               // the cache field's name
    QString name;                // the item's name (it is also the text of one of the field's shared items)
    QString formula;             // over the names of other items of the field; no "="
    int solveOrder = 1;
};

struct PivotCache {
    QString sourceType = QStringLiteral("worksheet");
    QString sheet, ref, name;    // the source: a range on a sheet, or a table or a name
    bool externalSource = false; // the source names another workbook (sheet, ref, and name are in that file)
    QString externalRelId;       // (as the file has it) the relationship id the source's r:id names
    QString externalTarget;      // the file the source is in, as the file's relationship (or a person's choice, an absolute address) stores it
    QVector<PivotCacheField> fields;
    QVector<PivotCalcItem> calcItems;
    bool calcItemsEdited = false;   // (not in the file) the items were changed here: the part's calculatedItems are written again, else the file's own stay as they are
    qint64 recordCount = 0;
    bool saveData = true, refreshOnLoad = false;
    QString unsupported;         // why the cache can't be worked from or read again (grouped or calculated fields, ...); empty when it can
    QVector<QVector<qint32>> remap;   // after buildPivotCache: for each field of the previous cache, where each of its shared items went
    QVector<int> fromField;      // after buildPivotCache: for each field, the place of the previous cache's field of the same name (-1: new)
};

struct PivotAxisItem {
    QString t;                   // "" for a line of data; default, grand, sum, countA, avg, max, min, product, count, stdDev, stdDevP, var, varP, blank
    int r = 0;                   // how many of the fields' items are those of the line before
    int i = 0;                   // which data field (when the values are on this axis)
    QVector<int> x;              // the places of the items in each field's list, from field r on
    bool labelOnly = false;      // (not in the file) a line that names an item and shows no values: the line of an item whose group is under it
};

struct PivotTableItem {
    int x = -1;                  // the place in the cache field's shared items (for a data item)
    QString t;                   // "" for an item; default for the subtotal line, or sum, avg, ...
    bool hidden = false, missing = false;
    bool showDetails = true;     // false: collapsed, the items under it are not shown
    QString n;                   // the name given to it
};

struct PivotField {
    QString name;                // the name given to the field here (empty: the cache's)
    QString axis;                // axisRow, axisCol, axisPage, or empty
    bool dataField = false;
    bool defaultSubtotal = true;
    QStringList subtotals;       // the custom subtotals (sum, countA, avg, ...)
    int numFmtId = 0;
    QString sortType = QStringLiteral("manual");
    bool showAll = false;
    bool subtotalTop = true;
    bool compact = true, outline = true;
    bool insertBlankRow = false;
    bool fillDownLabels = false;   // (the tabular and outline forms) the label of an outer item is repeated on each of its lines
    QVector<PivotTableItem> items;
    bool hasItems = false;
    int sortByData = -1;         // the field is sorted by the values of this data field (autoSortScope)
    int src = -1;                // the place of its element in the part the table was read from (-1: a field made here)
    bool calculated = false;     // (a field made here from a formula) it is not offered to the rows, columns, or filters, and has no subtotals
};

struct PivotDataField {
    QString name;
    int fld = 0;
    QString subtotal = QStringLiteral("sum");
    QString showDataAs = QStringLiteral("normal");
    int numFmtId = 0;
    QString numFmtCode;          // (not in the file) a number format by its code, to be given an id when the step that sets it is made; the cells then name it as -2 less the value's place
    int baseField = 0;           // (for difference, percent, percentDiff, and runTotal) the field whose items the value is shown against
    int baseItem = 0;            // its item's place in the field's items; kPivotPreviousItem and kPivotNextItem for the one before or after
};
constexpr int kPivotPreviousItem = 1048828;
constexpr int kPivotNextItem = 1048829;
// A value shown against the items of a base field (all but a share of a total, an index, or a parent row or column total), and the ones that also name one item of it.
inline bool pivotShowsAgainstBaseField(const QString &as)
{
    return as == QLatin1String("difference") || as == QLatin1String("percent") || as == QLatin1String("percentDiff") || as == QLatin1String("runTotal") || as == QLatin1String("percentOfParent") ||
           as == QLatin1String("percentOfRunningTotal") || as == QLatin1String("rankAscending") || as == QLatin1String("rankDescending");
}
inline bool pivotShowsAgainstBaseItem(const QString &as) { return as == QLatin1String("difference") || as == QLatin1String("percent") || as == QLatin1String("percentDiff"); }
// The choices the schema's own showDataAs has no word for: they are kept in the value field's extension.
inline bool pivotShowAsIsExtension(const QString &as)
{
    return as == QLatin1String("rankAscending") || as == QLatin1String("rankDescending") || as == QLatin1String("percentOfParentRow") || as == QLatin1String("percentOfParentCol") ||
           as == QLatin1String("percentOfParent") || as == QLatin1String("percentOfRunningTotal");
}

struct PivotPageField {
    int fld = 0;
    int item = -1;               // the place in the field's items; -1 for all
};

struct PivotTable {
    QString name;
    int cacheId = 0;
    QString ref;                 // location
    QString coverRef;            // cells the table's last layout took besides `ref` (an .ods table's target range, which is larger than the grid this program lays): the next work-out clears them, then this is empty
    int firstHeaderRow = 1, firstDataRow = 1, firstDataCol = 1;
    int rowPageCount = 0, colPageCount = 0;
    bool dataOnRows = false;
    QString dataCaption = QStringLiteral("Values");
    QString grandTotalCaption = QStringLiteral("Grand Total");
    QString rowHeaderCaption, colHeaderCaption;
    QString missingCaption, errorCaption;
    bool showMissing = true, showError = false;
    bool rowGrandTotals = true, colGrandTotals = true;
    bool compact = true, outline = false;
    bool mergeItem = false;
    bool gridDropZones = false;
    // the table's style (pivotTableStyleInfo) and its options
    bool hasStyleInfo = false;
    QString styleName;
    bool showRowHeaders = true, showColHeaders = true, showRowStripes = false, showColStripes = false, showLastColumn = true;
    bool preserveFormatting = true, useAutoFormatting = false, showHeaders = true, multipleFieldFilters = true, showDrill = true;
    int autoFormatId = 0;   // the format the table was drawn with; 4097 (none) draws the classic table without the line of captions over the columns
    QVector<PivotField> fields;
    QVector<int> rowFields, colFields;   // a field's place; -2 for the values
    QVector<PivotPageField> pageFields;
    QVector<PivotDataField> dataFields;
    QVector<PivotAxisItem> rowItems, colItems;   // as the file has them
    QString unsupported;         // why the table can't be worked out
};

// What one cell of the table shows.
struct PivotCell {
    enum Kind : quint8 { Empty, Number, Text, Bool, Error };
    Kind kind = Empty;
    double number = 0;
    QString text;
    int numFmtId = -1;           // the format the table gives it (-1: none)
    bool isValue = false;        // a cell of the data, not a label
    bool operator==(const PivotCell &o) const { return kind == o.kind && number == o.number && text == o.text; }
};

struct PivotGrid {
    int rows = 0, cols = 0;
    QVector<PivotCell> cells;    // rows * cols, by row
    int firstHeaderRow = 1, firstDataRow = 1, firstDataCol = 1;
    bool rowsCompact = false;    // the row fields are drawn in the compact form (all their items in the first column), by the first row field's own layout
    QVector<PivotAxisItem> rowItems, colItems;
    QVector<PivotCell> pageLabels;   // the page fields: a field's caption and its value, as two cells each, in order
    const PivotCell &at(int r, int c) const { return cells[qsizetype(r) * cols + c]; }
    PivotCell &at(int r, int c) { return cells[qsizetype(r) * cols + c]; }
};

// ---- reading
// A cache from its definition and its records (empty when the table doesn't keep them: it is then not usable). False, with `why`, when a part is not
// well formed or is past a bound.
bool readPivotCache(const QByteArray &definition, const QByteArray &records, jp::calc::DateSystem dates, PivotCache *out, QString *why);
bool readPivotTable(const QByteArray &xml, PivotTable *out, QString *why);
// Only where a cache's data is (the source type, sheet, range, and name), from the head of its definition: cheap, whatever else the part holds.
bool readPivotCacheSource(const QByteArray &definition, PivotCache *out);
// Only the cells a table covers, read by streaming: for a table that can't be read whole.
bool readPivotTableLocation(const QByteArray &xml, QString *ref);

// ---- grouping
// The group items (their labels) a grouping of a field's values makes, with the place of each of the field's items among them (`map`: -1 for a value that can't be grouped). Dates group by their
// parts (`groupBy`), numbers in steps; `group.start` and `group.end` are worked out from the items when they are automatic. False, with `why`, for what can't be grouped (text, blanks, errors).
// `budget` is the most labels it may make (the cache's share: all the items of all its fields together are held to kPivotMaxItemsPerTable).
bool pivotGroupItems(const QVector<PivotValue> &items, PivotFieldGroup *group, jp::calc::DateSystem dates, QVector<qint32> *map, QString *why, qint64 budget = kPivotMaxItemsPerTable);
// Makes a cache field's items and records the groups it has (the field's own are kept in `raw...`): the cache as it is read has this done to it. False, with `why`, when a group can't be worked out.
bool pivotApplyGroup(PivotCache *cache, int field, jp::calc::DateSystem dates, QString *why);
// Groups a field of a cache as a person asks: dates by the parts in `levels` (the finest last, as the original program makes them: a field for each coarser level is added at the end of the cache),
// or numbers by a step. Returns the places of the new cache fields (those added, then the field itself first), empty with `why` set on failure. `dates` is the workbook's date system.
bool pivotGroupField(PivotCache *cache, int field, const QStringList &levels, double start, double end, double step, bool autoStart, bool autoEnd, jp::calc::DateSystem dates, QVector<int> *added, QString *why);
// Takes the grouping of a field away (and the fields that were added for it): returns the places of the fields taken out, which the caller takes out of its table.
bool pivotUngroupField(PivotCache *cache, int field, QVector<int> *removed);

// Takes the fields at these places (ascending or not) out of a table, and moves the places the rest of the table names.
void pivotRemoveFields(PivotTable *table, const QVector<int> &removed);

// ---- working out
// The cells the table shows. The table's `location` is not read, the grid has the size the table needs. False, with `why`, when the table or the
// cache has something this does not work out (a grouped field, a "show values as"), or is past a bound.
struct PivotOptions {
    // How a number shows in text (the "7/1/2001" of "7/1/2001 Total"): by a number format's id; empty for the plain number.
    std::function<QString(double value, int numFmtId, int gridRow, int gridCol)> format;
    // The work the calculated items may take (names looked up and lines made; kPivotMaxCalcWork), and where the work done is put when asked.
    qint64 calcWorkLimit = kPivotMaxCalcWork;
    qint64 *calcWorkDone = nullptr;
    // Where the work of the places of a rank is put when asked (the values sorted and looked up).
    qint64 *rankWorkDone = nullptr;
};
bool computePivot(const PivotTable &table, const PivotCache &cache, PivotGrid *out, QString *why, const PivotOptions &options = PivotOptions());

// ---- GETPIVOTDATA
// What GETPIVOTDATA needs of a table, made once for the table, its cache, and the cells they work out to (the lines of the axes with the places of their items, and the items by what they say), so that
// each ask is a few lookups however many lines the table has. Not changed after it is made, so any thread may ask.
class PivotLookup {
public:
    PivotLookup(std::shared_ptr<const PivotTable> table, std::shared_ptr<const PivotCache> cache, std::shared_ptr<const PivotGrid> grid);
    ~PivotLookup();
    // The value a table shows for a data field (by its name, or the name of the field it adds up) at the lines the items name: the pairs are a field's name and one of its items, in any order. The
    // fields must be the first fields of an axis, in order (the values count as a field wherever they are): the line is then the group those items name, or the subtotal or the grand total when fewer
    // are named. False when no such value is shown. A text may be given with `reading` set and the number it reads as in `number` (a date written as text); it then also names the item that number is.
    bool find(const QString &dataField, const std::vector<std::pair<QString, PivotValue>> &items, PivotCell *cell) const;
    // The other way: for the cell of the grid (counted from the table's first cell) that is a value, the name of its data field and the fields and items that name its lines, as GETPIVOTDATA takes
    // them. False for any other cell.
    bool arguments(int gridRow, int gridCol, QString *dataField, std::vector<std::pair<QString, PivotValue>> *items) const;

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
// The same without keeping the lookup (a table that is asked once).
bool pivotGetData(const PivotTable &table, const PivotCache &cache, const PivotGrid &grid, const QString &dataField, const std::vector<std::pair<QString, PivotValue>> &items, PivotCell *cell);
bool pivotGetDataArguments(const PivotTable &table, const PivotCache &cache, const PivotGrid &grid, int gridRow, int gridCol, QString *dataField, std::vector<std::pair<QString, PivotValue>> *items);

// ---- the rows behind a value
// The records of the cache (their places) that make up the cell of the grid at (gridRow, gridCol) (counted from the table's first cell): those that are on the lines and columns the cell is
// in, among the items the table shows (an item left out by a filter or hidden has no records here). False for a cell that is no value.
// `limit` (when it is not negative) is the most records wanted: past it the scan stops, `records` is empty, and `tooMany` is set.
bool pivotDetailRecords(const PivotTable &table, const PivotCache &cache, const PivotGrid &grid, int gridRow, int gridCol, QVector<qint64> *records, qint64 limit = -1, bool *tooMany = nullptr);

// ---- reading the list again from the sheet
// What a cell of the source holds, by row and column.
using PivotSourceCell = std::function<PivotValue(quint32 row, quint32 col)>;
struct PivotSource {
    PivotSourceCell cell;
    quint32 row1 = 0, col1 = 0, row2 = 0, col2 = 0;   // the range: its first row has the names of the fields
    QVector<int> numFmtIds;                            // the number format of each column's first cell of data (empty: those the cache had)
    QSet<int> axisFields;                              // the fields (by their place in the cache being replaced) a table has on an axis or a page: their items are shared
    jp::calc::DateSystem dates = jp::calc::DateSystem::Date1900;   // (the workbook's: the groups of dates are worked out by it)
};
// A new cache from the cells of a range. A field of the same name in `previous` keeps the order of its shared items that remain, new ones are put after them;
// `remap` of the result says where each shared item of the previous cache went (-1: gone). False, with `why`, past a bound or for a source with no fields.
bool buildPivotCache(const PivotSource &source, const PivotCache &previous, PivotCache *out, QString *why);
// Makes the table fit a cache that was read again: items that are gone are taken out, those new are added (at the end, or in order when the field is sorted),
// fields that are new or gone are matched by name, and a filter on an item that is gone is All. The lines of the axes are made again by computePivot.
void matchPivotItems(PivotTable *table, const PivotCache &previous, const PivotCache &fresh);
// The layout rules a person's changes keep: the values (-2) are on an axis when there is more than one, once; and `dataOnRows` says which.
void pivotNormalizeLayout(PivotTable *table);
// Makes sure each field on an axis or a page has shared items in the cache and a list of items in the table (all the field's items, in order, and the subtotal line). True if the cache changed.
bool pivotPrepareFields(PivotTable *table, PivotCache *cache);
// Whether pivotPrepareFields would change the cache (a field on an axis or a page has no shared items yet): a copy of the cache is made only when it would.
bool pivotNeedsSharedItems(const PivotTable &table, const PivotCache &cache);
// Whether the field holds numbers only (blanks apart): a field that is checked in goes to the values if it does, else to the rows.
bool pivotFieldIsNumeric(const PivotCache &cache, int field);
// Works out and keeps the answer of pivotFieldIsNumeric for every field (done when a cache is read or made, on the thread that does it: the cache is read only after).
void pivotKeepNumericFlags(PivotCache *cache);
// "Sum" for sum, "Count Numbers" for countNums, and so on; and the name a value gets, "Sum of Amount", made different from every field's and every value's name by spaces after it.
QString pivotFunctionName(const QString &function);
QString pivotDataFieldName(const PivotTable &table, const PivotCache &cache, int field, const QString &function);
// Sets each field's axis and data marks from the lists of row, column, page, and value fields.
void pivotSyncRoles(PivotTable *table);
// Puts the text of a cell value in the order a sorted field has: numbers first (in number order), then text (without regard to case), then errors, then the blank.
bool pivotValueLess(const PivotValue &a, const PivotValue &b);

// ---- sorting and filtering a field's items
enum class PivotSort { Manual, Ascending, Descending };
// Puts the field's items in the order of their labels (numbers first, then text without regard to case, then errors, then the blank), and keeps the sort so that items that come later are put in order.
// Manual leaves the order as it is and lets later items go at the end.
void pivotSortField(PivotTable *table, const PivotCache &cache, int field, PivotSort how);
// The field's items sorted by the values of a data field, as the original program does: the order is worked out when the table is.
bool pivotSortFieldByValue(PivotTable *table, int field, int dataField, bool descending);
// A filter on a field's items: by what the labels say, by the total of a data field for each item, or the first or last items by that total. What it leaves out is hidden (as the checks of the items do).
struct PivotFilter {
    enum Kind : quint8 {
        None, LabelBeginsWith, LabelEndsWith, LabelContains, LabelNotContains, LabelEquals, LabelNotEquals,
        ValueGreater, ValueGreaterOrEqual, ValueLess, ValueLessOrEqual, ValueEquals, ValueNotEquals, ValueBetween, ValueNotBetween, TopItems, BottomItems
    };
    Kind kind = None;
    QString text;              // for a label filter
    double a = 0, b = 0;       // for a value filter (b is the upper end of a Between); for a top or bottom filter, a is how many
    int dataField = 0;         // the value the filter looks at
};
// Applies the filter: false, with `why`, when the field or the data field is not there.
bool pivotFilterField(PivotTable *table, const PivotCache &cache, int field, const PivotFilter &filter, QString *why);

// ---- writing (a part is made from the one the file has: what the program doesn't model is kept)
QByteArray writePivotCacheDefinition(const QByteArray &original, const PivotCache &cache, qint64 recordCount, double refreshedDate, jp::calc::DateSystem dates);
QByteArray writePivotCacheRecords(const PivotCache &cache, jp::calc::DateSystem dates);
// The table's definition with its location, fields, lines, and values as the table has them; the original's other parts stay. `structureChanged` drops the formats that name the fields' items.
QByteArray writePivotTable(const QByteArray &original, const PivotTable &table, bool structureChanged);
// Puts the lines and the place of the header of a worked-out grid in the table (what writePivotTable writes), and the grid's place at `row`, `col`.
void pivotApplyGrid(PivotTable *table, const PivotGrid &grid, quint32 row, quint32 col);

// The file's way of writing a character XML can't hold (_xHHHH_), and of writing an underscore that starts the same: the text a file's string is, and the string a text is written as.
QString pivotDecodeXString(const QString &s);
QString pivotEncodeXString(const QString &s);
// How deep the elements of a part nest (at most the limit counted; a part that is not well formed is taken to be as deep as it is).
int pivotXmlDepth(const QByteArray &xml, int limit);
// The data fields of `old` that are in `now` (by name, else by field and function): the places in `now` of the data fields of `old`, -1 for one that is gone; and the sorts by value follow them.
void pivotRemapDataFields(const PivotTable &old, PivotTable *now);
// Checks that the parts of a pivot table, its cache, and the records are as the schema has them: the order of the elements, the counts, the places an index points to, the marks of the shared
// items, and the dates. `records` may be empty. False, with the first thing wrong in `why`.
bool pivotCheckShape(const QByteArray &table, const QByteArray &definition, const QByteArray &records, QString *why);
// Checks the selection a sheet's view keeps for a pivot table (`selectionXml` is its `pivotSelection` element): the lines it reaches (`start`, `max`, `activeRow`, ...) must lie in the lines
// the table has (its row items or column items, by the axis the selection names), as the original program refuses a file whose selection lies outside the table.
bool pivotCheckSelection(const QByteArray &selectionXml, const QByteArray &table, QString *why);

// A cache definition with its source (the sheet and the range) put in, and nothing else of it changed.
QByteArray patchPivotCacheSource(const QByteArray &definition, const QString &sheet, const QString &ref);

// "A1:C9" for the cells of a grid placed at a row and column.
QString pivotRangeRef(quint32 row1, quint32 col1, quint32 row2, quint32 col2);

} // namespace jp::office::sheet
