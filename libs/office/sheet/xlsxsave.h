#pragma once
// Saving a workbook as .xlsx or .xlsm without writing it again: the new file is the old file's ZIP with only what changed put in anew. Every part the person did not change
// (the other sheets, the styles when no format was added, the theme, drawings, the VBA project, everything the program does not read) is copied as it is in the old file, compressed
// bytes and all, so it is the same to the last bit. A sheet that has changed is the old sheet's XML with the changed cells put in their places (and nothing else of it touched: its
// conditional formats, validations, drawings, and the rest are as they were); the shared strings and styles parts get what was added at their ends; and the calculation chain,
// which lists the formulas in the order a program last worked them out and which a program refuses to open when it names a cell that no longer holds one, is left out (the other
// program makes it again when it opens the file).
//
// The changes are handed over as plain data (`SaveChanges`), taken from the workbook when the save begins, so that the file can be made on a thread of its own while the window goes
// on: nothing here reads the workbook's cells.

#include "office/package.h"
#include "office/packageprops.h"
#include "sheet/drawingadd.h"
#include "sheet/drawingsave.h"
#include "sheet/customviews.h"
#include "sheet/formcontrol.h"
#include "sheet/links.h"
#include "sheet/notesave.h"
#include "sheet/pagesetupxml.h"
#include "sheet/protection.h"
#include "sheet/sparkline.h"
#include "sheet/refshift.h"
#include "sheet/sheetreader.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace jp::office::sheet {

// A value as a cell of the new file holds it.
struct SavedValue {
    enum class Kind : quint8 { Empty, Number, Text, Bool, Error } kind = Kind::Empty;
    double number = 0;          // a number; 1 or 0 for a bool; the error's place (CellError) for an error
    QString text;
    qint32 sharedString = -1;   // a text: its place in the shared strings if it has one (the file is given them), else it is written in the cell
    RichRuns richRuns;          // a text written in the cell with runs of formatting inside it: the runs, and the fonts they name
    QVector<FontSpec> richFonts;
};

// A cell the person changed, put in whole: what it holds, its format, and its formula.
struct SavedCell {
    quint32 row = 0;
    quint16 col = 0;
    quint32 style = 0;          // the place of its cell format
    SavedValue value;           // the value, or a formula's result
    bool isFormula = false;
    QString formula;            // as the file writes it, with no "=" in front
    bool hasResult = true;      // a formula's result is known (else the cell has the formula and no value)
    QString arrayRef;           // the first cell of an array formula: the cells it covers ("C3:C5"), else empty
    bool dynamic = false;       // the formula spills (a dynamic array): written as an array formula over `arrayRef`, with the cell metadata that says so (`cm`, set by the save)
    int cm = 0;                 // the number of that cell metadata in the file's metadata part (from 1), when the cell is written (the save finds or makes it)
};

// The result of a formula that the person did not change, worked out again after a change to what it reads.
struct SavedResult {
    quint32 row = 0;
    quint16 col = 0;
    SavedValue value;
};

// And the height of a row, or that it is hidden.
struct RowProps {
    quint32 row = 0;
    double height = -1;         // points; -1: the file's stays
    bool hidden = false;
    bool customHeight = false;
    bool styleKnown = false;    // `style` and `customFormat` are the row's own format (else the file's stays)
    bool customFormat = false;
    quint32 style = 0;
    bool outlineKnown = false;  // `outline` and `collapsed` are the row's own (else the file's stay)
    quint8 outline = 0;
    bool collapsed = false;
};

// A rule of conditional formatting the file had, as the file had it, kept when a change takes it away so that Undo can put the same bytes back: the rule's element (its opening tag, which has the
// cells and the table mark), the rule, and its 2010 entry (its element's opening tag, the entry, and the element of its cells).
struct CondRaw {
    int priority = 0;   // the rule's place among the priorities of the file as it is (kept in step by each save)
    QByteArray open, rule;
    QString id;
    QByteArray x14Open, x14Rule, x14Sqref;
};

// One rule of the sheet as the person has the list: a rule of the file (by its priority in the file), one made here (its place in `condNew`), or one brought back from bytes kept of it (its place in
// `condRestore`). `replaces` is the file priority of the rule that an edit took the place of (0 for none).
struct CondSlot {
    enum class Kind : quint8 { File, Made, Restored } kind = Kind::File;
    int key = 0;
    int replaces = 0;
};

// The priorities a save gave the rules (the patch numbers every rule of the sheet, those the list does not hold too, so only it knows them).
struct CondFinal {
    std::map<int, int> file;           // by priority in the file before: the priority it has now
    std::vector<int> made, restored;   // the priorities of `condNew` and of `condRestore`
};

struct SheetChanges {
    std::vector<SavedCell> cells;       // sorted by row, then column
    std::vector<SavedResult> results;   // sorted the same way
    // The runs of columns the sheet has now (their widths, whether they are hidden, and what else the file says of them), when the file's `cols` is to be written from them: columns
    // inserted or deleted or sized by a person. Sorted, none twice.
    bool replaceColumns = false;
    std::vector<ColumnSpan> columns;
    // And the merged ranges, when a paste or a cut and paste changed them.
    bool replaceMerges = false;
    std::vector<CellRange> merges;
    // And the rules of validation, when a person changed them: the file's `dataValidations` is made from these (see validationsXml).
    bool replaceValidations = false;
    bool replaceValidationExtension = false;   // (and the 2010 extension entry the rules that read other sheets are in: left as the file has it unless a rule in it changed)
    QVector<Validation> validations;
    // And the checks of Error Checking left out for cells: the file's `ignoredErrors` is made from these.
    bool replaceIgnoredErrors = false;
    QVector<IgnoredError> ignoredErrors;
    // And the scenarios of the Scenario Manager: the file's `scenarios` is made from these.
    bool replaceScenarios = false;
    ScenarioList scenarios;
    // The default sizes (`sheetFormatPr`), when a person changed them: the default height of rows (and whether it is a person's), and the default width of columns (none when 0).
    bool replaceFormat = false;
    SheetFormat format;
    bool formatOutline = false;   // `format` also says how deep the outline of the rows and of the columns goes (`outlineLevelRow` and `outlineLevelCol`): they are written; else the file's stay
    std::vector<RowProps> rows;         // sorted by row
    // The color of the sheet's tab, when a person changed it (none: the sheet has no color).
    bool replaceTabColor = false;
    ColorSpec tabColor;
    // Whether the sheet's tab is the one that is open (`tabSelected` of its first view), when the sheets a person changed make it so (-1: the file's stays, 0: not, 1: it is).
    int tabSelected = -1;
    // The sheet's filter, when a person set it, changed it, or took it off (the element is made from it, in place of the file's, or put where the format has it; an `autoFilter` that is
    // not valid takes the file's away), and whether the sheet says it is filtered (`filterMode` of its `sheetPr`: 1 yes, 0 no, -1 the file's stays).
    bool replaceAutoFilter = false;
    AutoFilter autoFilter;
    int filterMode = -1;
    // How the sheet's first view shows it (`view` of the sheet view): -1 as the file has it, else 0 normal, 1 the pages' breaks, 2 the pages themselves; with the zoom (percent, 0 for the file's)
    // it is shown at, which is also written as the zoom of that kind of view.
    int viewKind = -1;
    int viewZoom = 0;
    int viewNormalZoom = 0;   // the zoom of the cells as they are, kept in the view's own attribute whichever view the sheet is left in (0: the file's stays)
    // The panes of the first view, when a person froze or unfroze them: the view's `pane` (and its `selection` of each pane, with the cell the cursor is on) is made from this, in place of
    // the file's; `frozenRows` and `frozenCols` count the rows and columns held, `topRow` and `leftCol` are where they begin, `paneRow` and `paneCol` where the part that scrolls does.
    bool setPane = false;
    SheetView pane;
    // A pivot table on the sheet was changed: the selection the view keeps for a table (`pivotSelection`) names lines the table had, and is taken out (the sheet's other changes are written when it is
    // written at all; this alone does not make the sheet be).
    bool dropPivotSelection = false;
    // The relationship the sheet's `legacyDrawingHF` is to name (empty: the element is taken out), when the pictures of its headers and footers are not as the file has them (saving sets
    // this from the page setup's pictures; whoever asks for a save does not).
    bool hfSet = false;
    QString hfRel;
    // The relationship the sheet's `picture` (its background) is to name (empty: the element is taken out), when the picture is not as the file has it (set by saving from the page setup).
    bool bgSet = false;
    QString bgRel;
    // The sparklines the sheet has now, when a person changed them: the extension that holds them is made from these in place of the file's (none left: it is taken out).
    // Rules of conditional formatting a person made or cleared. The file's own elements stay as they are, byte for byte, but for their priorities, the cells of a rule that was trimmed, and the rules
    // taken away (`condRemoved`, by priority in the file, with the 2010 entries that go with them); the rules made here (`condNew`) are written from the model. The 2010 block of the sheet's
    // extension list is kept the same way. `condOrder` is the list as the person has it: the rules of the file are numbered in that order, a rule that is not in the list (a 2010 rule that has no rule of the
    // main list) stays where it was among the rules that did not move, and what is made or brought back goes after the rule before it in the list (first when none is).
    bool condEdit = false;
    std::vector<CondSlot> condOrder;
    std::shared_ptr<CondFinal> condFinalOut;
    // What a rule taken away was in the file (see CondRaw), filled in by the patch for every rule it takes away (by priority in the file), and the rules brought back with it (their cells now).
    std::shared_ptr<std::map<int, CondRaw>> condRawOut;
    std::vector<std::pair<QVector<CellRange>, CondRaw>> condRestore;
    QVector<CondRule> condNew;
    std::set<int> condRemoved;
    std::map<int, QVector<CellRange>> condRanges;   // by priority in the file: the cells of each rule of the file that is still there
    bool replaceSparklines = false;
    QVector<SparklineGroup> sparklines;
    // For a sheet a person added: the XML it begins as (its view, default sizes, rules, and no cells: the cells, sizes of rows and columns, and merged ranges above are put in it).
    QByteArray skeleton;
    // For a sheet a person copied: the part of the sheet it was copied from (in the file as it was read or last saved), and the edits to rows and columns made to the cells it was copied from
    // before the copy, as the copy's own (its place is `sheet` of the edit). What the copied sheet's file has that the program keeps no model of (its protection, filter, links, page setup, and
    // breaks) is taken from that part and put in, following the edits.
    QString copyFromPart;
    std::vector<StructEdit> copyEdits;
    // Rows of the file in this range (from 0, both ends in it) that the list above does not name are shown: a filter that was changed hid and showed rows, and the file's rows it showed are
    // told so. The rows of the sheet that are hidden in the range are in `rows`.
    bool showRows = false;
    quint32 showFirst = 0, showLast = 0;
    bool isProtected = false;           // for a sheet a person added: it is protected (a copy of a protected sheet has the protection the sheet had)
    // And the sheet's page setup as it is now, when a person changed how it prints (or any of it may differ from the file's): the part is changed where it differs from this and nowhere else.
    bool setPage = false;
    PageSetup page;
    // Notes put or taken away, by cell in the places the sheet's cells have after the edits to rows and columns (the notes of the file the change does not name stay as they are: see
    // notesave.h). `legacyRelId` is the id of the relationship to a drawing of notes that is made, for a sheet that had none (saving sets it, and the sheet is given the element that names it).
    std::vector<NoteOp> noteOps;
    QString legacyRelId;
    // Form controls that changed or were made (see formcontrol.h): `controlsNow` are they as they are, `controlsWas` (the same controls, in the same order, for those the file has) as the file has them.
    // Their shapes in the drawing, and their properties parts, are changed where they differ; a new control is a shape put at the end of the sheet's legacy drawing (made if it has none).
    std::vector<FormControl> controlsWas, controlsNow;
    // Told back: the shape numbers the new controls were given where the ones they asked for were taken (asked number to number given).
    std::shared_ptr<std::map<qint64, qint64>> controlIdsOut;
    // Links: those of the file with exactly the ranges of `unlinks` are taken out, and `links` put in. For one that goes outside the workbook `relId` is the id of the relationship that
    // names its address (saving sets it).
    std::vector<CellRange> unlinks;
    std::vector<LinkSpec> links;
    // The sheet's protection, made into the element `sheetProtection` in place of the file's (no element when it is not enabled).
    bool setProtection = false;
    SheetProtection protection;
    // For a sheet a person put an object on that had no drawing: the id of the relationship from the sheet to the drawing that is made (saving sets it, from SaveChanges::addedObjects), and the
    // sheet is given the element that names it.
    QString drawingRelId;
    // The links from the sheet to its tables' parts: the ids of the relationships of tables made here (saving sets them, from SaveChanges::addedTables), and of tables taken out.
    std::vector<QString> addTableRels, removeTableRels;
    // The sheet's embedded objects (see drawing.h): the children of its `oleObjects` taken out, those given other relationships, and new elements (saving plans the parts and relationships from
    // SaveChanges::oleObjects and sets this; whoever asks for a save does not).
    bool oleSet = false;
    OleTailEdit ole;
    bool empty() const { return !replaceSparklines && !replaceValidations && !replaceIgnoredErrors && !replaceScenarios && !condEdit && drawingRelId.isEmpty() && addTableRels.empty() && removeTableRels.empty() && !showRows && !replaceAutoFilter && filterMode < 0 && cells.empty() && results.empty() && !replaceColumns && !replaceMerges && !replaceFormat && !replaceTabColor && tabSelected < 0 && viewKind < 0 && viewZoom == 0 && viewNormalZoom == 0 && !setPane && !hfSet && !bgSet && !oleSet && noteOps.empty() && controlsNow.empty() && unlinks.empty() && links.empty() && !setProtection && skeleton.isEmpty() && rows.empty() && copyFromPart.isEmpty() && !setPage; }
};

// A column of a table renamed (by a person, in its header): the formulas outside the cells that name it (defined names, validations, conditional formats, charts) follow.
struct ColumnRename {
    QString table, oldName, newName;
    int seq = 0;   // the order it was made in, among the renames of columns and of tables (they are followed in that order)
    bool operator==(const ColumnRename &o) const { return table == o.table && oldName == o.oldName && newName == o.newName; }
};

// A table renamed by a person, or turned back into plain cells (the formulas of the file's other parts that name it follow: a rename writes the new name; a table made plain cells has its
// references written as cells, and the references that cannot be, such as a reference to the formula's own row, are #REF!). `table` is the table as it was; `sheetName` the name of its sheet.
struct TableRewrite {
    enum class Kind : quint8 { Rename, ToRange, Remove } kind = Kind::Rename;
    QString oldName, newName;
    Table table;
    QString sheetName;
    int seq = 0;
    bool operator==(const TableRewrite &o) const { return kind == o.kind && oldName == o.oldName && newName == o.newName; }
};

// A sheet renamed or deleted by a person (the formulas of the file that name it follow; see structsave.h): the name it had, and for a rename the name it has.
struct SheetOp {
    enum class Kind : quint8 { Rename, Delete } kind = Kind::Rename;
    QString name, newName;
    bool operator==(const SheetOp &o) const { return kind == o.kind && name == o.name && newName == o.newName; }
};

// A defined name given another name by a person (the formulas of the file that use it follow; see structsave.h): the names it had and has, the place of the sheet it belongs to (-1 for the
// workbook's), and the places of the sheets that had a name of the same text of their own then (a use of the workbook's name on such a sheet is of the sheet's name).
struct NameRename {
    QString oldName, newName;
    int scope = -1;
    std::vector<int> shadowed;
    bool operator==(const NameRename &o) const { return oldName == o.oldName && newName == o.newName && scope == o.scope && shadowed == o.shadowed; }
};

// A defined name a person made, changed, or took away. It is found in the file by the name it had and the place of its sheet (`hadOld`: it is in the file; else it is added at the end of the
// list); `remove` takes it away; else it is as `name`, `text`, `comment`, and `hidden` say, and `place` is where it belongs (-1: the workbook).
struct NameChange {
    bool hadOld = false;
    QString oldName;
    int oldPlace = -1;
    bool remove = false;
    QString name, text, comment;
    int place = -1;
    bool hidden = false;
};

// Cells put in another order in place (a sort): in the cells of the sheet from `first` on that are in the lines (rows, or columns with `columns`) of `lines`, line `i` of the range
// went to line `to[i]` of it. The notes and links on the cells go with them. `after` is how many of the edits to rows, columns, and cells (SaveChanges::edits) had been made when it was.
struct CellPermute {
    int sheet = 0;
    bool columns = false;
    quint32 first = 0;                  // the first line it covers
    quint32 otherFirst = 0, otherLast = 0;   // the cells of the lines that it moves: these columns (rows, with `columns`)
    std::vector<quint32> to;            // the line each of them went to (as a line number, not counted from `first`)
    size_t after = 0;
};

struct SaveChanges {
    // The kind the file is saved as when it is not the kind it was read as ("xlsx", "xlsm", "xltx", "xltm", or "xlam"; empty: the same kind). The main part's type follows it; going to a kind
    // that holds no macros leaves the macro project, its signature, and what names them out.
    QString targetKind;
    // For a workbook read from an OpenDocument file: the embedded objects of other kinds it holds are kept whole when the file written goes on to be an OpenDocument one; else (the default) they are
    // written as their pictures alone.
    bool keepOdfObjects = false;
    // For a workbook read from the older binary form: the file is made to be read back and saved on as an .xls, and carries the macro project it keeps (Workbook::oldKept) in a part of our own that no other
    // program is given (a plain save writes none), with the names the workbook and its sheets have in it. Without it, the macro project is written as the project part when `targetKind` is a
    // macro-enabled kind, and nothing of it is written for any other.
    bool keepOldStorages = false;
    // The file is made to be read back and saved on as an OpenDocument or an .xls one: what an .xlsx cannot hold of a note (its date, and that it has no box of its own) is carried in the comments and
    // the drawing, in a form of our own that no other program is given (a plain save writes neither).
    bool keepOdfNotes = false;
    std::vector<CellPermute> permutes;
    std::map<int, SheetChanges> sheets;           // by the sheet's place in the workbook
    // The print area and titles of the sheets whose page setup may differ from the file's: the workbook's names are changed where they differ from these.
    std::vector<PrintNameChange> printNames;
    // Strings added to the end of the shared strings (the first is at the place `sharedStringsBefore`), and the number of strings the file has now.
    QStringList newSharedStrings;
    qint64 sharedStringsBefore = 0;
    // Number formats and cell formats added to the styles: each cell format is an old one with another number format (the first is at the place `cellFormatsBefore`).
    struct NumberFormat {
        int id = 0;
        QString code;
    };
    struct CellFormatAdded {
        quint32 base = 0;       // the cell format it is a copy of
        int numFmtId = 0;
        // With `full`, the new cell format is `format`, whole (its number format, font, fill, border, alignment, and protection; the places are those of the file as it will be written),
        // and the copy of `base` has only what the file says besides (a link to a named style, say) kept. Without, it is `base` with the number format `numFmtId`.
        bool full = false;
        CellFormat format;
    };
    QVector<NumberFormat> newNumberFormats;
    QVector<CellFormatAdded> newCellFormats;
    qint64 cellFormatsBefore = 0;
    // And fonts, fills, and borders added (each list begins at the place the `...Before` says), and named styles with their formats among the style formats (cellStyleXfs).
    QVector<FontSpec> newFonts;
    // Fonts of the file given other names (by place among the file's fonts, with the name now): each `font` is written again with its new name, where it stands.
    std::map<quint32, QString> renamedFonts;
    // And the fonts that the text of parts names (rich runs, shapes, charts, comments): each rename in order, applied to every such part of the file when it is written.
    QVector<QPair<QString, QString>> fontTextRenames;
    // The sheets whose inline strings have runs with fonts (their sheet parts are written with the renames too, whatever else is changed in them).
    QSet<int> richTextSheets;
    QVector<FillSpec> newFills;
    QVector<BorderSpec> newBorders;
    qint64 fontsBefore = 0, fillsBefore = 0, bordersBefore = 0;
    // And differential formats added (for the colors a filter asks for), at the end of the file's `dxfs`.
    QVector<DifferentialFormat> newDxfs;
    // The file's own entries that some of `newDxfs` were made from (`baseEntry`), as the model holds them: a new entry is the file's element with only the parts that differ from these put in.
    std::map<qint32, DifferentialFormat> dxfBases;
    // And the table styles the workbook defines (the file's `tableStyles`), each part naming a differential format by its place.
    QVector<CustomTableStyle> newTableStyles;
    struct StyleAdded {
        CellFormat format;
        CellStyleName name;
    };
    QVector<StyleAdded> newStyles;
    // Styles of the file whose look was changed: the place among `cellStyleXfs` and the style format it now is (written in place of the one the file has).
    struct StyleChanged {
        quint32 xfId = 0;
        CellFormat format;
    };
    QVector<StyleChanged> changedStyles;
    // The first font and the first cell format, when the Normal style was changed: written in place of the ones the file has.
    std::optional<FontSpec> defaultFont;
    std::optional<CellFormat> defaultFormat;
    bool defaultLookChanged = false;   // since the workbook was opened: a copy in another form is told it (Workbook::setDefaultLookChanged)
    qint64 styleXfsBefore = 0;
    // Named styles hidden or shown since the file was opened (the name and whether it is hidden now): the `hidden` of its `cellStyle` is set to say so.
    QVector<QPair<QString, bool>> styleVisibility;
    // Parts to be written anew whole, by the part's name (the table parts that changed).
    std::map<QString, QByteArray> replacedParts;
    // Tables made here: the sheet they are on, the part they are written to, and its bytes (the part, its type, and the sheet's link to it are made); and the parts of tables taken out (the
    // part, the link to it, and its type go).
    struct AddedTable {
        int sheet = 0;
        QString part;
        QByteArray xml;
    };
    std::vector<AddedTable> addedTables;
    // Pivot tables made here: the sheet, the names of the parts (the cache's are those of the first table made from the cache), and what makes each part's bytes when the file is written (the table
    // takes the id the file's list of caches gives its cache). The parts, their types, the sheet's link to the table, and the workbook's link to a new cache are made.
    struct AddedPivot {
        int sheet = 0;
        QString tablePart, definitionPart, recordsPart;
        bool newCache = false;
        QString externalTarget;   // the file the new cache's data is in (a relationship of the definition, rId2, that its source names), or empty
        std::function<QByteArray(int cacheId)> table;
        std::function<QByteArray()> definition, records;
    };
    std::vector<AddedPivot> addedPivots;
    struct RemovedTable {
        int sheet = 0;
        QString part;
    };
    std::vector<RemovedTable> removedTables;
    // Rows, columns, and cells inserted and deleted since the file was read, in the order they were made. Every part of the file that has cells in it, or names them, is changed by them
    // (see structsave.h) before the cells above are put in, which are in the places the edits leave.
    std::vector<StructEdit> edits;
    // The formulas that read rows and columns that these edits moved are written by the saver with the text they have now (see sheet/linereplay.h), and the model does not list them among the cells
    // that changed. Without, a formula the edits changed is among the cells.
    bool rewriteFormulas = false;
    // And the columns of tables renamed since, in order.
    std::vector<ColumnRename> renames;
    // And the tables renamed or made plain cells since, in order.
    std::vector<TableRewrite> tableRewrites;
    // And the defined names given other names since, in order, and the names a person made, changed, or took away (written into the workbook's list of names).
    std::vector<NameRename> nameRenames;
    std::vector<NameChange> nameChanges;
    // How the workbook calculates, when a person changed it (the workbook's calcPr is made to say so): the mode, whether circular references are worked out by going round them, and how.
    bool calcChanged = false;
    CalcMode calcMode = CalcMode::Auto;
    // What happens to the links to other workbooks when the file opens (workbookPr updateLinks): 0 ask, 1 update, 2 leave; -1 leaves what the file has.
    int updateLinks = -1;
    // The language the text of cells that state none is checked in, when a person changed it (written into an extension of the workbook part, proofingext.h); empty for none.
    bool setProofingLanguage = false;
    QString proofingLanguage;
    bool calcOnSave = true;
    bool precisionAsShown = false;   // calcPr fullPrecision="0"
    bool iterate = false;
    int iterateCount = 100;
    double iterateDelta = 0.001;
    // Chart parts whose caches (the numbers and texts a chart stores for the cells it reads) are made again, by the part's name: for each reference as the part writes it (its c:f), what
    // the cells hold now. A cache that holds that already is left alone (drawingsave.h).
    std::map<QString, ChartCaches> chartCaches;
    // Drawing objects a person deleted: for each drawing part (by its name), the places of their elements among the children of the part's root (DrawingObject::ordinal). What they leave
    // unused (the relationships of the drawing, and the chart or picture parts nothing else in the package relates to, with their own relationships and types) goes with them.
    std::map<QString, std::vector<int>> removedObjects;
    // Slicers a person deleted, as (the sheet, the slicer's name): the slicer is taken out of its part (the part and its link go with the last one), and the cache, with its link, its entry, and its name,
    // when no slicer left reads it (see planSlicerRemovals). The frame and stand-in of each are taken away with `removedObjects`, by the place of their element in the drawing.
    std::vector<std::pair<int, QString>> removedSlicers;
    // Drawing parts (by name) whose hidden objects that are inside groups that stay are taken out (the objects hidden on their own are in removedObjects): found in the part as it is when it is
    // saved, with what only they used.
    std::set<QString> removedNestedHidden;
    // Two-cell anchors whose places are written again, by the drawing part and the place of the element (DrawingObject::ordinal): an object that keeps its size when cells are resized (editAs
    // "oneCell" or "absolute") is where its size and place now put it. Applied before the objects are taken away (the places are the part's as it was).
    std::map<QString, std::map<int, DrawingAnchor>> anchors;
    // Objects a person named: for each drawing part (by its name), the new name of the object at a place (DrawingObject::ordinal). Applied with the anchors, before objects are taken away.
    std::map<QString, std::map<int, QString>> objectNames;
    // The same for the alternative text of objects (descr): the new text of the object at a place, applied with the names.
    std::map<QString, std::map<int, QString>> objectDescriptions;
    // The barcodes whose marker (the settings that say what they hold, and the hashes of their pictures) is written again, by the drawing part and the place of the object: each value is the
    // marker's a:ext (office/barcodemarker.h). Applied with the names.
    std::map<QString, std::map<int, QByteArray>> objectBarcodeMarkers;
    // Shapes and text boxes that show a cell's text: for each drawing part, the reference (textlink) and the text of the object at a place. Applied with the names.
    std::map<QString, std::map<int, TextLinkWrite>> objectTextLinks;
    // Objects a person took off the printed pages or put back on them: for each drawing part, whether the object at a place prints. Applied with the names.
    std::map<QString, std::map<int, bool>> objectPrints;
    // Objects a person locked, unlocked, hid, or showed: for each drawing part, the marks of the object at a place (drawingsave.h). Applied with the names.
    std::map<QString, std::map<int, ObjectMarks>> objectMarks;
    // Objects a person put on sheets (a chart, a picture, a shape): by the sheet's place, what the drawing part gets and the parts it relates to (drawingadd.h). A sheet with no drawing is given one.
    std::map<int, AddedDrawing> addedObjects;
    // Embedded objects a person put on sheets, replaced, or took out, by the sheet's place (drawing.h): the parts and relationships are made and the old ones let go of when nothing else names them.
    // The objects of the whole workbook are held to ole::limits() (their count and bytes, over every sheet); a save that would pass them fails.
    std::map<int, OleObjectEdit> oleObjects;
    // Part names the caller has chosen for what it adds (lower case): a part the saver names itself (one that comes back with an object) takes none of them.
    std::set<QString> reservedParts;
    // Drawings whose objects are drawn in another order: for each drawing part (by its name), the order of all the children of its root as they are after what is above is done (the objects taken
    // away gone, those added at the end): the child at place k is the one this says (drawingsave.h, reorderDrawingChildren).
    std::map<QString, std::vector<int>> drawingOrder;
    // Parts to be written anew whole, made by the thread that writes the file (replacedParts' kind, for what takes time to make: a chart part from a model).
    std::map<QString, std::function<QByteArray()>> producedParts;
    // Ask the program that opens the file to work every formula out again (a result that could not be worked out here is stale).
    bool fullCalcOnLoad = false;
    // The cells an embedded workbook shows in its frame (the workbook part's oleSize ref, "A1:G10"): written when not empty, in its place after calcPr, over the one the file has. Empty leaves the file's own.
    QString oleSizeRef;
    // The links to other workbooks are taken out: their parts, the workbook's list of them, its relationships to them, and their types. (The cells and names that read them are changed first.)
    bool dropExternalLinks = false;
    // Links to other workbooks pointed at another file (Change Source): for each link's part (by its name), the address its relationship of the kind externalLinkPath gets as its Target.
    std::map<QString, QString> externalTargets;
    // The values a link's part keeps of the other workbook's cells (Update Values): for each link's part (by its name), the cells to put in its sheetDataSet, in place of what it has for them.
    struct ExternalCachedCell {
        QString sheet;               // the other workbook's sheet, by name
        quint32 row = 0, col = 0;
        char kind = 'n';             // n (a number), s (text), b (true or false), or e (an error, its number in `text` as the file spells it)
        double number = 0;
        QString text;
    };
    std::map<QString, std::vector<ExternalCachedCell>> externalValues;
    // Links made after the file was opened (a formula typed to read another open workbook): the parts are made, numbered after the file's own in this order.
    struct NewExternalLink {
        QString target;              // the address of the other workbook's file
        QStringList sheetNames;      // the sheets of it the formulas read
        std::vector<ExternalCachedCell> cells;
    };
    std::vector<NewExternalLink> newExternalLinks;
    // The custom XML parts (data other programs added: the workbook's relationships to them, the parts, what they relate to, and their types) are taken out.
    bool dropCustomXml = false;
    // The sheets: when a person added, deleted, renamed, moved, hid, or showed one (the workbook's own list is then made from the Workbook's: names, states, and the order of the tabs, with the
    // parts and relationships of the new sheets it has planned), and the renames and deletes in the order made (everything in the file that names a sheet follows them).
    // The workbook's protection of its structure, when a person changed it (made into the element `workbookProtection` in place of the file's).
    bool setWorkbookProtection = false;
    WorkbookProtection workbookProtection;
    // The workbook's custom views, when a person changed them (made into the element `customWorkbookViews` in place of the file's).
    bool setCustomViews = false;
    QVector<CustomView> customViews;
    // The guids of custom views that were deleted: the sheets' `customSheetView` entries that name them go too.
    QStringList dropViewGuids;
    // The workbook's properties, when a person changed them: the core, extended, and custom parts get them (a part the file lacks is made, with its type and the package's relationship to it;
    // the custom part goes when no property is left).
    bool setProperties = false;
    PackageProps properties;
    bool sheetsChanged = false;
    std::vector<SheetOp> sheetOps;
    int activeTab = 0;                           // the sheet that is open, by its place in the order of the tabs
};

struct SaveReport {
    int sheetsRewritten = 0;
    int partsCopied = 0;                 // copied as they were
    int partsChanged = 0;                // and written anew (sheets, shared strings, styles, content types, relationships, workbook)
    qint64 cellsChanged = 0, resultsChanged = 0;
    bool calcChainDropped = false;
    QStringList changedParts;            // the names, as the file has them
    QStringList notes;                   // what the file written could not keep, in words (an embedded object of another kind of file, written as its picture)
    std::map<int, QString> backgroundRels;   // by the sheet's place: the relationship its background picture is named by now (empty: it has none), for the sheets whose picture was written
    std::map<int, QString> headerDrawings;   // by the sheet's place: the relationship its header and footer pictures are named by now (empty: it has none), for the sheets whose pictures were written
};

// Makes the new file's bytes from the old (the lazy package `book` was opened from) and the changes. `cancel`, if given, is looked at as the sheets are copied. False, with a message, if
// the file cannot be made (a sheet is not XML this can change, the package is not lazy, the workbook has no part to put a change in).
// The metadata part made for a workbook that has none when it is given a formula that spills (see SavedCell::dynamic).
QByteArray dynamicArrayMetadataXml();
bool saveXlsx(const Workbook &book, const SaveChanges &changes, QByteArray *out, QString *error = nullptr, SaveReport *report = nullptr, const std::atomic<bool> *cancel = nullptr);

// Writes the bytes to `path` without touching a file that is already there until they are all written: they go to a file of their own in the same folder, which then takes the place
// of the old (renamed over it). False, with a message, if anything failed; the old file is then as it was.
bool writeFileAtomically(const QString &path, const QByteArray &bytes, QString *error = nullptr);

// ---- the parts' changes, one by one (saveXlsx puts them together; they are public for the tests)

// A sheet's XML with the changes put in. `in` is read to its end and the new XML written to `out` (a ZipWriter stream, or any sink); false, with a message, if it cannot be made.
class PartSink {
public:
    virtual ~PartSink() = default;
    virtual void write(const char *data, qsizetype size) = 0;
};
bool patchSheet(QIODevice *in, PartSink *out, const SheetChanges &changes, bool hasSharedStrings, QString *error = nullptr, const std::atomic<bool> *cancel = nullptr);
// The shared strings part with the strings added at its end (and its counts raised).
bool patchSharedStrings(const QByteArray &xml, const QStringList &added, QByteArray *out, QString *error = nullptr);
// The styles part with the number formats and cell formats added.
bool patchStyles(const QByteArray &xml, const SaveChanges &changes, QByteArray *out, QString *error = nullptr);
// The workbook part with its list of sheets made from the workbook's own (names, shown or hidden, the order of the tabs, those added and deleted), the names that belong to a sheet
// following it, and the open tab where it is now.
bool patchWorkbookSheets(const QByteArray &xml, const Workbook &book, QByteArray *out, QString *error = nullptr);
// [Content_Types].xml without the Override of a part, and a relationships part without the link of a type (whose Type ends with the given words); false (nothing changed) if there is none.
bool removeContentTypeOverride(const QByteArray &xml, const QString &partName, QByteArray *out);
bool removeRelationshipOfType(const QByteArray &xml, const QString &typeSuffix, QByteArray *out);
// A relationships part without the links with these ids; false (nothing changed) if there is none of them.
bool removeRelationshipsById(const QByteArray &xml, const QStringList &ids, QByteArray *out);
// The workbook part with fullCalcOnLoad="1" on its calcPr (made if there is none).
bool setFullCalcOnLoad(const QByteArray &xml, QByteArray *out);
// The workbook part with oleSize ref="..." (made if there is none: after calcPr, else after the last of the elements the format puts before it, else not made: false).
bool setOleSize(const QByteArray &xml, const QString &ref, QByteArray *out);
// The workbook part with the defined names changed as the list says (names not in it are left byte for byte as they are). `order` is the places of the sheets in the order of the tabs, which the
// file's `localSheetId` counts by (the part is as patchWorkbookSheets left it). False (nothing changed) if the part is not in a form this changes.
bool patchDefinedNames(const QByteArray &xml, const std::vector<NameChange> &changes, const QVector<int> &order, QByteArray *out);
// For tests: the elements and lookups patchDefinedNames has made in all (it is linear in the names and the changes).
qint64 patchDefinedNamesWork();
// The workbook part with its calcPr saying how the workbook calculates (made if there is none).
// The workbook part with `pivotCache` elements added to its list of caches (the list made if there is none): the elements take the prefix of the list and the file's own prefix for relationships.
bool addPivotCaches(const QByteArray &xml, const std::vector<std::pair<int, QString>> &caches, QByteArray *out);
bool patchUpdateLinks(const QByteArray &xml, int mode, QByteArray *out);
bool patchCalcPr(const QByteArray &xml, CalcMode mode, bool iterate, int iterateCount, double iterateDelta, QByteArray *out, bool calcOnSave = true, bool precisionAsShown = false);
// The hidden name that other programs keep for the range of a sheet's filter (`_xlnm._FilterDatabase`, of the sheet at `localSheetId` in the workbook's list of sheets) made, changed, or taken
// away: `range` is the range as a name writes it ("'Sheet1'!$A$1:$D$9"), or empty to take the name away.
struct FilterName {
    int localSheetId = 0;
    QString range;
};
bool patchFilterNames(const QByteArray &xml, const std::vector<FilterName> &names, QByteArray *out, QString *error = nullptr);

// An extension list with the 2010 entries that have no cells left taken out (and the container, the extension, and the list when nothing is left in them); empty if the list goes.
QByteArray dropEmptyExtensionRules(const QByteArray &extLst);

} // namespace jp::office::sheet
