#pragma once
// What Copy and Cut put on the clipboard, and what Paste reads from it. Besides the tab-separated text and the HTML table other programs take, the clipboard holds the cells whole (their
// values, formulas as they were written for the cell they came from, formats, and merged ranges) in a form of this program's own, so that a paste in the workbook they were copied from
// puts back everything, and one in another workbook what both can hold. Text and HTML from other programs are read into a table of texts, which are entered as if typed.

#include "sheet/calculation.h"
#include "sheet/csvimport.h"
#include "sheet/styles.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

#include <vector>

namespace jp::crunch {

constexpr const char *kClipMime = "application/x-jeffcrunch-cells";
// Most cells made from what another program puts on the clipboard as text or an HTML table (a span of columns counts for all its cells): what is past it is not read, and the paste says
// that it is too much. A paste is at most a tenth of this.
constexpr qint64 kMaxClipCells = 1000000;

struct ClipCell {
    quint32 dRow = 0, dCol = 0;                          // from the block's first cell
    jp::office::sheet::Calculation::CellContent content; // formulas as written for the cell they were copied from
    QString formatCode;                                  // the number format's code ("General" for none): a workbook that does not have the formats takes this
    jp::calc::Value shown;                               // what the cell showed when it was copied: a formula's result
    qint32 look = -1;                                    // its place in ClipData::looks (-1: the cell had no look of its own)
};

// The looks of the cells of a copy (fonts, fills, borders, alignment, number format), each as a change that makes that look in any workbook: they do not depend on the workbook the cells
// came from. A workbook has a few dozen distinct looks and a big one a few hundred (the most one sheet of 1,408 practice files uses is 618); past kMaxClipLooks the cells that have another look are copied without it and the paste says so.
constexpr int kMaxClipLooks = 4000;
constexpr qint32 kMaxClipLookText = 512;   // the most characters of a name, code, or tag in a look

// A rule for what may be entered that covers cells of the copy: the rule with its ranges as places in the block (from its first cell), and the cell the rule's formulas were written for
// (the first cell of its first range on the sheet it was copied from; the formulas are relative to it).
constexpr int kMaxClipRules = 200;          // the most rules a copy holds (a block of real sheets is covered by a few; the rest is left out and the paste says so)
constexpr int kMaxClipRulePlaces = 5000;    // and the most places (ranges of the block) they cover in all
constexpr qint64 kMaxClipRuleCells = 100000;   // the most cells the block of a copy's rules holds (what a copy of cells holds at most)
constexpr qsizetype kMaxClipRuleFormula = 8192;
// What one paste of rules does at most (a copy of real sheets is a few rules of short formulas over some rows; past these the paste leaves its rules out and says so): the places of the rules
// times the tiles of the paste (and the cells it takes rules off), and the characters of the formulas that are read to follow them.
constexpr quint64 kMostRulePasteWork = 1000000;
constexpr qint64 kMostRuleFormulaChars = 200000;
struct ClipRule {
    jp::office::sheet::Validation rule;                   // `ranges`: the places in the block
    quint32 anchorRow = 0, anchorCol = 0;
};

// A rule of conditional formatting that covers cells of the copy: the rule with its ranges as places in the block (from its first cell), the look it gives (the workbook's own list of looks is
// not carried, so the look is), and the cell its formulas were written for (the first cell of its first range on the sheet it was copied from). Colors are the colors they showed.
constexpr int kMaxClipConds = 200;            // the most rules a copy holds (a block of real sheets is covered by a few; the rest is left out and the paste says so)
constexpr int kMaxClipCondPlaces = 5000;      // and the most places (ranges of the block) they cover in all
constexpr int kMaxClipCondValues = 16;        // the most values or colors of one rule (a color scale has three, an icon set five)
constexpr qsizetype kMaxClipCondFormula = 8192;
// What one paste of rules does at most: the places of the rules times the tiles of the paste, and the characters of the formulas that are read to follow them.
constexpr quint64 kMostCondPasteWork = 1000000;
constexpr qint64 kMostCondFormulaChars = 200000;
struct ClipCond {
    jp::office::sheet::CondRule rule;                    // `ranges`: the places in the block; `dxf` is not used
    jp::office::sheet::DifferentialFormat look;
    quint32 anchorRow = 0, anchorCol = 0;
};

// A link on cells of the copy (a web address, a file, or a place in a workbook): the link with its place in the block (from its first cell). A sheet holds at most
// jp::office::sheet::kMaxLinks links, so a copy holds no more.
struct ClipLink {
    jp::office::sheet::CellRange place;
    QString target, location, display, tip;
};

struct ClipNote {
    quint32 dRow = 0, dCol = 0;
    QString text, author;
    bool shown = false;
};

// A thread of comments that was copied: its comments in order, each naming the one it replies to by place (so that a paste makes new ids).
struct ClipThreadComment {
    QString author, userId, providerId, personId, time, text;
    bool done = false;
    qint32 parent = -1;   // the place in the thread of the comment this one replies to, or -1
};
struct ClipThread {
    quint32 dRow = 0, dCol = 0;
    bool shown = false;
    std::vector<ClipThreadComment> comments;
};

struct ClipData {
    qint64 token = 0;                                    // the workbook it was copied in (0 for none)
    qint64 serial = 0;                                   // and which copy it was there (a cut is pasted as a move only while it is the last copy)
    int sheet = 0;
    jp::office::sheet::CellRange source;                 // where the block was, as selected
    quint32 rows = 0, cols = 0;                          // the block that is copied: the selection, less the rows and columns past the last cell the sheet has
    bool cut = false;
    std::vector<ClipCell> cells;                         // those that exist
    std::vector<jp::office::sheet::CellRange> merges;    // inside the block, from its first cell
    std::vector<ClipThread> threads;                     // the threads of comments on the cells (a paste of everything makes each again, with ids of its own)
    std::vector<ClipNote> notes;                         // the notes of the cells (not those that are a conversation of comments)
    std::vector<double> columnWidths;                    // the width of each column of the block, in the sheet's units; below 0 for the sheet's usual
    // A copy leaves out the rows that are hidden: the row of the block at `dRow` was this many rows below the first of `source` (empty: every row is there).
    std::vector<quint32> rowOffsets;
    // Each look the cells have (as the workbook has it: a color that names its theme stays so) and the same with every color as it showed in the workbook it came from (and the font by its
    // name): a paste in a workbook with the same theme, or one that is to follow its own, takes the first; any other keeps what the cells showed. `themeKey` is that workbook's theme.
    // Written after everything else, and only when a cell has a look.
    std::vector<jp::office::sheet::FormatChange> looks, resolvedLooks;
    std::vector<ClipLink> links;                         // the links on the cells (a paste of everything brings them; written after the conditional formats)
    std::vector<ClipCond> conds;                         // the conditional formats that cover the block (a paste of everything, or of formats, brings them)
    bool condsLeftOut = false;                           // there were more than a copy holds, or some a copy cannot hold (a data bar with settings of its own)
    QString themeKey;
    bool looksLeftOut = false;                           // some cell had a look that the copy does not hold (there were more looks than kMaxClipLooks)
    std::vector<ClipRule> rules;                         // the rules for what may be entered that cover the block (Paste Special > Validation)
    bool rulesLeftOut = false;                           // there were more than a copy holds
    // The block the rules are placed in: the cells and every cell a rule covers. Rules on empty cells past the last cell the sheet has are copied too, so this can be larger than `rows` and
    // `cols` (0: the same). The cells of the copy stay in `rows` by `cols`.
    quint32 ruleRows = 0, ruleCols = 0;
    quint32 rulesRows() const { return ruleRows > rows ? ruleRows : rows; }
    quint32 rulesCols() const { return ruleCols > cols ? ruleCols : cols; }
    quint32 sourceRow(quint32 dRow) const { return source.row1 + (dRow < rowOffsets.size() ? rowOffsets[dRow] : dRow); }
    bool valid() const { return rows > 0 && cols > 0; }
    QByteArray toBytes() const;
    static bool fromBytes(const QByteArray &bytes, ClipData *out);
};

// Text a program puts on the clipboard for a block of cells: rows on lines, cells apart by tabs, a cell with a tab, a line break, or a quote in it in quotes (a quote doubled); and an
// HTML table. The table's cells as read back are the rows of texts.
QVector<QStringList> parseTabSeparated(const QString &text);
QVector<QStringList> parseHtmlTable(const QString &html);

// Text split into fields the way a person chose in the Text Import dialog: by any of the separators (several in a row as one if asked), a field in the quote kept whole (with separators and
// line breaks in it; the quote written twice is one), the rows before `firstRow` left out, a column read as text kept as the text it is (an apostrophe in front, which an entry reads as
// text), a column read as a date turned to year-month-day when it is one in the order given, and a column to skip left out. At most kMaxClipCells fields are made.
// What a split is held to when a file (not pasted text) is brought into cells: `maxFields` (the split stops at the end of the row that spends it), and `fileRules`: a field that begins with =, +, -, or @ is
// kept as the text it is unless it is a plain number (or, for =, the person ticked Read formulas), and the decimal and thousands marks and trailing minus the person chose are turned to the form a file has.
// The report says how many fields were made and, if the split stopped early, the character where the rows it left out begin.
struct SplitLimits {
    qint64 maxFields = kMaxClipCells;
    bool fileRules = false;
};
struct SplitReport {
    qint64 fields = 0;
    bool cut = false;
    qsizetype stoppedAt = 0;
};
QVector<QStringList> splitDelimitedText(const QString &text, const jp::office::sheet::CsvImport &choices, const SplitLimits *limits = nullptr, SplitReport *report = nullptr);

// Whether text that came from another program is clearly delimited text, and how: no tab in it (tab-separated text goes straight into cells), at least two lines, and either the
// same number of fields on every line by commas, semicolons, or bars (a semicolon or bar wins over a comma that is there too; quotes are kept whole; a semicolon file whose
// numbers have commas in them reads them as decimal marks), or, from three lines, columns of fixed width (the same gaps of spaces in every line, at least two of them). Only the first
// kGuessBytes of the text and kGuessLines lines are looked at. `strict` (a paste or a drop: it asks without being asked) wants three or more fields on every line, no column empty on every
// line, and no numbers with thousands marks; not strict (Paste Text Import, which was asked for) takes two fields. The choices come back set to what was found (the rest left as they are); false when it is not clear.
constexpr qsizetype kGuessBytes = 65536;
constexpr int kGuessLines = 100;
constexpr qint64 kMostImportBytes = qint64(32) << 20;   // the most bytes of a text file that are read to bring it into cells (a step takes at most 100,000 cells, which real files of that many cells are far below)
constexpr qint64 kMostPastedChars = qint64(32) << 20;   // the most characters of pasted or dropped text that are split (kMaxClipCells fields need no more)
bool guessDelimitedText(const QString &text, jp::office::sheet::CsvImport *choices, bool strict = true);

// How a text file of values is read when the command line says (--separator, --encoding, --decimal; each may be empty for "as the file is found to be"). The separator is comma,
// semicolon, tab, space, or bar, or one character; the encoding is utf-8, utf-8-bom, utf-16le, utf-16be, latin1, mac-roman, windows-NNNN (a code page such as 1250), or iso-8859-N;
// the decimal mark is a point, a comma, or the word point or comma. False, with `error` saying which value is not understood, otherwise.
bool textImportFromOptions(const QString &separator, const QString &encoding, const QString &decimal, jp::office::sheet::CsvImport *out, QString *error);

} // namespace jp::crunch
