#pragma once
// The data of a mail merge: a list of recipients read from a file (a CSV or tab-separated text file, a spreadsheet (.xlsx, .xlsm, .xls, .ods), or a contacts file (.vcf)), and written
// back as a CSV file. The first row of a file of columns holds the column names.

#include "core/document.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace jp {

// What a list may hold: the most columns, and the most cells in all (rows times columns, so a list of a hundred thousand recipients with a dozen columns fits, and a hostile file's wide
// header or far-away cell cannot make memory grow past about a few hundred megabytes). What is past them is left out, and the list says so (MergeSource::truncated).
constexpr int kMostMergeColumns = 1000;
constexpr qint64 kMostMergeCells = 4000000;
// The most rows and cells looked at to empty the cells that merged blocks cover (real sheets use thousands; many merges side by side over many rows are cut there, and the list says so).
constexpr qint64 kMostMergeBlankSteps = 4000000;
inline int mostMergeColumns() { return kMostMergeColumns; }
inline qint64 mostMergeCells() { return kMostMergeCells; }

// The rows of text of a file of delimited values, with quotes as CSV has them. A row keeps its first kMostMergeColumns cells, and the rows stop where the cells come to kMostMergeCells (`truncated` says so).
QVector<QStringList> parseDelimited(const QString &text, QChar sep, bool *truncated = nullptr);
// A spreadsheet file as rows of text, the cells as they show (a number in its format): the first sheet whole, or what `pick` says (a sheet, a block of cells, a named range, or a table); the
// cells hold the values the file stores (a formula is not worked out again). Rows with no cell in them are not rows, and empty rows and columns at the end of what is read are left off. A block past
// kMostMergeColumns columns or kMostMergeCells cells is cut there (`truncated`). False, with the reason, where the file can't be read or what `pick` names is not in it.
bool readSpreadsheetRows(const QString &path, QVector<QStringList> *rows, QString *error, bool *truncated = nullptr, const SheetPick *pick = nullptr, qint64 *mergeSteps = nullptr);
// (`mergeSteps`, for tests, gets the rows and cells looked at to empty the cells a merged block covers; that work stops at kMostMergeBlankSteps, and `truncated` says so.)
// Whether the file is a workbook (.xlsx, .xlsm, .xls, .ods, .fods), by its name.
bool isWorkbookFile(const QString &path);
// What a person may pick in a workbook: the names of its sheets (in the order of the tabs), of its named ranges, and of its tables. False, with the reason, where the file can't be read.
// `names` are as they are shown ("Total (Sheet2)" for a name that belongs to one sheet, the plain name for a name of the whole workbook); `nameBare` and `nameSheets` (empty for the whole workbook) are
// what a pick keeps, at the same places.
struct WorkbookParts {
    QStringList sheets, names, tables;
    QStringList nameBare, nameSheets;
};
bool listWorkbookParts(const QString &path, WorkbookParts *out, QString *error);
// The block of cells a typed range names, "A1:F200" (with or without $, in either order of corners), as the text it is kept as; empty where the text is not one.
QString normalizedRangeText(const QString &typed);
// What to tell a person whose typed range is not a block of cells: that a whole column or a whole row can't be used, or what to type.
QString rangeProblem(const QString &typed);
// The most a file of recipients may be; a larger one is refused before it is read (`most` is for tests).
constexpr qint64 kMostMergeFileBytes = qint64(64) << 20;
// `pick` is what of a workbook is read (ignored for other files); `out->pick` is what was read.
bool loadMergeSource(const QString &path, MergeSource *out, QString *error, qint64 most = kMostMergeFileBytes, const SheetPick *pick = nullptr);
bool saveMergeCsv(const MergeSource &m, const QString &path);

} // namespace jp
