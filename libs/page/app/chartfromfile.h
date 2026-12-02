#pragma once
// Insert > Chart > From File: a chart (with the workbook behind it, when the file keeps one) taken from a presentation, document, or workbook file into the page or slide being edited. The file
// is picked, the charts it holds are listed when there is more than one, and the one chosen goes in as one step that undoes. The chart is a copy: no link to the file is kept.

#include "app/editor.h"
#include "core/chartimport.h"

#include <QString>
#include <QStringList>
#include <QWidget>
#include <functional>

namespace jp {

// Puts chart `index` of the opened file on the page being edited, selected, as one step named "Insert Chart from File" (its kept parts as slice-wide limits allow: core/chartobject.h). Returns the
// new picture's id, or nothing with `problem` in words. `told` collects what the person is to be told of the chart that went in.
QString insertChartFromFile(Editor *ed, const ChartFile &file, int index, QString *problem, QStringList *told);

// The command: asks for a file, lists its charts when it holds several, inserts the one chosen. What the person is to be told goes to `notice` (when given); a file or chart that can't be used is
// said in a box. Returns the new picture's id, or nothing.
QString insertChartFromFileCommand(Editor *ed, QWidget *window, const std::function<void(const QString &)> &notice);

// The questions of the command, for a program that puts the chart in its own way: asks for a file and, when it holds several charts, which one. False when the person cancels or the file can't be
// used (said, in a box). `refuseChartFromFile` says a refusal the same way (to a test's seam when it has one).
bool askForChartFromFile(QWidget *window, ChartFile *file, int *index);
void refuseChartFromFile(QWidget *window, const QString &text);

// What the list dialog says when the list is not the whole file (empty when it is): cut at the most charts it shows, or the charts of only the first part of a file that is larger than is looked through.
QString chartListCutNote(const ChartFile &file);

// The way a test answers what the command asks, without a dialog: the file to pick (empty: cancel), the chart to choose of those listed (-1: cancel), and where a refusal is said. Cleared by a
// default-constructed Seam.
struct ChartFromFileSeam {
    std::function<QString()> pickFile;
    std::function<int(const ChartFile &)> pickChart;
    std::function<void(const QString &)> refuse;
};
void setChartFromFileSeamForTest(const ChartFromFileSeam &seam);

} // namespace jp
