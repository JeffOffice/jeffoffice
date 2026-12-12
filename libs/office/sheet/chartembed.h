#pragma once
// A chart that another program saved keeps its series as references (c:f) into a workbook kept beside the chart (c:externalData, an .xlsx part). This reads the cells those references
// name, as the grid of the chart's data (ChartData: the words under the points, the names of the series, the numbers), and writes an edit of the grid back: the changed cells in the
// workbook (its other cells, sheets, and parts stay as they are: sheet/xlsxsave.h) and the values the chart stores of them (the number and string caches of its series), so that other
// programs and our drawing agree. The grid keeps the shape the references give: no row or column is added or taken away.
//
// Followed only when each reference is plain: one block of one sheet that is there, one column (or one row) of the same length for every series (a scatter's or bubble chart's x numbers, and a bubble chart's sizes, are such blocks too, and the grid shows the sizes as lists after their series' numbers), the numbers in cells that hold
// numbers (no formula, date, text, or blank), names and words in cells that hold words or plain (General) numbers, or none; no cell read for two things; nothing past the sheet's cells; else
// the chart's numbers stay read-only, with the reason (embeddedChartProblem). A workbook comes from a file, so it is bounded: at most kMostEmbeddedWorkbookBytes of file, at most
// kMostEmbeddedInflatedBytes once inflated, at most kMostEmbeddedSheetCells cells in the sheet read, and no more series and points than a chart made here has (kMostChartSeries and
// kMostChartCategories). A number past +-1e15 can't be a chart's. After an edit the saved workbook asks to be worked out again when it is opened (fullCalcOnLoad), so that formulas of
// its that read the cells show the new numbers.

#include "office/chart.h"
#include "sheet/chartdata.h"
#include "sheet/chartops.h"

#include <QByteArray>
#include <QString>

namespace jp::office::sheet {

constexpr qint64 kMostEmbeddedWorkbookBytes = kMostChartBytesInFile;   // 16 MB, the most the chart parts of one file come to
constexpr qint64 kMostEmbeddedInflatedBytes = qint64(64) << 20;
constexpr qint64 kMostEmbeddedSheetCells = 1000000;                   // cells of the sheet that are read (Limits::cellsPerSheet: a cell with only a format counts)
// How many workbooks have been opened to say what a chart's cells hold, on this thread since the program began: a count for tests of cost (a chart is asked about again and again, and its
// workbook is opened once for each workbook and set of references).
qint64 embeddedWorkbooksOpenedForTest();

// Why the numbers of a chart that keeps a workbook can't be edited, in a sentence; empty when they can, and then `data` (when given) is the grid read from the workbook's cells.
// `workbook` is the .xlsx part's bytes (empty: none to be read).
QString embeddedChartProblem(const Chart &chart, const QByteArray &workbook, ChartData *data = nullptr);

// Whether the chart's references can be followed into the workbook's sheet (one block of one sheet for each series, as above, with no check of what the cells hold: a cell may hold a formula);
// empty when they can, else the sentence. The chart given is the one that names the workbook (externalDataId), not the one chartWithoutBook makes of it.
QString embeddedChartSheetProblem(const Chart &chart);

// Whether any sheet of the workbook holds a formula (a cell that is worked out, not typed): its numbers are then not all the person's own, and a grid of numbers must not write them over.
bool embeddedBookHasFormulas(const QByteArray &workbook);

// The block layout of a chart made here: the points run down one column (or along one row) for each series, the series' columns are side by side (the rows, for the other way), each series' name is
// the cell just over (before) its numbers, and the words under the points (a scatter's x numbers) are the column just before the first series (the row over it). A chart that reads that layout
// is one whose numbers a person can rearrange (Select Data, Swap Rows and Columns) whatever its cells now hold.
bool chartReadsBlock(const Chart &chart);
// What the cells just past the chart's block say: a series is added for a column filled just right of the last (a name over it, and a number in it), a point for a row filled just below the last
// (a word or a number in it), and a series or point whose last column or row is empty in all its cells is taken away (never the last one); a gap column or row is not taken. The references
// are made to say so (the values come from the cells afterward: applyChartCells). False, the chart as it was, when it reads no block, or nothing changed. No series is added to a pie,
// doughnut, stock, or bubble chart (they hold the number of series they have).
bool chartGrowToCells(Chart *chart, const ChartCells &cells);
// The mark a workbook made here keeps after a sheet's edit (a hidden name), so that a chart that reads its block is known for one made here.
QString chartBookMarkName();
bool chartBookIsMarked(const QByteArray &workbook);
// `edited` is `before` (with its references: the chart as its part names its cells) after an edit that had them taken away (chartWithoutBook); when it still has, series for series in any order, the
// numbers `before` had, the references go back on it (and the workbook it names) and this is true; else nothing changed.
bool chartReattachRefs(const Chart &before, Chart *edited);

// The edit: the chart's stored values and the workbook's cells made as `data` says (the same shape the grid had). `newWorkbook` is the workbook's bytes after. False, nothing changed, when
// the chart can't be followed (embeddedChartProblem says why), the data has another shape, or it is not usable. A chart and workbook that are changed only in what the data changed.
bool embeddedChartSetData(Chart &chart, const QByteArray &workbook, const ChartData &data, QByteArray *newWorkbook);

// Adding, taking away, and swapping the series of a chart whose numbers are plain cells of the workbook kept with it, laid out as a block (names along one side, words along the other:
// chartReadsBlock). A series added is the cells just past the block (a name, "Series N", and a 0 for each point); a series taken away has its cells given up by shifting the later ones over and
// emptying the last; a swap turns the references the other way and leaves every cell alone (a point of each series becomes a series, a series name a word under the points). The workbook is
// changed in those cells only, the chart's stored values are made as the cells hold them, and the two stay in step; nothing is changed when it can't be done.
enum class ChartRowsEdit { Swap, AddSeries, RemoveSeries };
// Why the edit can't be made to this chart and workbook, in a sentence; empty when it can. (The cells must be plain numbers and words: embeddedChartProblem.)
QString embeddedChartRowsProblem(const Chart &chart, const QByteArray &workbook, ChartRowsEdit how);
// Makes the edit: `index` is the series taken away (0 to the last). `newWorkbook` is the workbook's bytes after. `why`, when given, is the sentence on a false return.
bool embeddedChartReshape(Chart &chart, const QByteArray &workbook, ChartRowsEdit how, int index, const Theme &theme, QByteArray *newWorkbook, QString *why = nullptr);

} // namespace jp::office::sheet
