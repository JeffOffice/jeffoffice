#pragma once
// The small workbook behind a chart made here. A chart another program makes names a workbook that holds its numbers (c:externalData), and its series read cells of that workbook (c:f),
// so that the program's Edit Data has something to open. A chart made here is given the same: one sheet, "Sheet1", with the words under the points down the first column (a scatter's or
// bubble chart's x numbers), the name of each series on top of its column, and the numbers below the name (a bubble chart's sizes in the column after its y numbers), and a table over
// the block (words are written in their cells: the blank package has no shared strings). The series then point at those cells (absolute references with the sheet's name), with the values the chart stores beside them. The workbook is written by the workbook
// writer (sheet/xlsxsave.h) from a blank package (sheet/blankbook.h); it holds no time and no random number, so the same chart gives the same bytes.
//
// A chart that is given one is edited as a chart that holds its own numbers (chartWithoutBook): its workbook is made again from the chart after each change, and it is told from another
// program's workbook by being the very workbook this makes of the chart (chartKeepsOwnBook). One that is not is left as it is: its numbers are its workbook's.

#include "office/chart.h"

#include <QByteArray>

namespace jp::office::sheet {

// The id of the relationship from the chart part to its workbook that a chart made here names (the part's only relationship that matters here).
QString chartBookRelationshipId();
// Lays out the chart's numbers in a workbook, points its series at the cells (their references and the id of the relationship), and returns the workbook's bytes; the chart is as it was, and
// false, when it can't be laid out: no series, more series or points than a chart made here has, series that don't share their words (or their x numbers), a number that is not finite, a
// chart that follows a pivot table, or one that reads a workbook already (it is not made one: it has its own).
bool chartMakeBook(Chart &chart, QByteArray *workbook);
// The chart as one that holds its own numbers: no references to cells and no workbook named. Its words, names, and numbers stay (what the file stores of them).
Chart chartWithoutBook(const Chart &chart);
// Whether `workbook` is the one this makes of the chart (the numbers it stores) and the chart reads it (its series name the cells of that layout): the chart is then edited as its own.
// `part` is the chart part the chart was read from: the answer is kept for the last few pairs of part and workbook, so that asking again and again (every refresh of a window's commands) makes no workbook.
bool chartKeepsOwnBook(const Chart &chart, const QByteArray &part, const QByteArray &workbook);
// Says that the chart part `part` and the workbook made for it go together (just made from the chart that was written as `part`): chartKeepsOwnBook then answers for them without making the workbook again.
void chartNoteOwnBook(const QByteArray &part, const QByteArray &workbook);
// How many workbooks have been made since the program began since the program began: a count for tests of cost.
qint64 chartBooksMadeForTest();

} // namespace jp::office::sheet
