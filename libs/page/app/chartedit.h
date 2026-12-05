#pragma once
// Charts in the editor: Insert > Chart and the Chart tab's changes, each one step that undoes, and the small dialogs they ask with (the words of a title, the data editor). The
// presentation and publishing programs have these controls from here; the word processor asks with the same dialogs. The chart itself is core/chartobject.h's.

#include "app/editor.h"
#include "core/chartobject.h"

#include <QString>
#include <QWidget>
#include <functional>

namespace jp {

// A chart of the kind with the sample numbers, in the middle of the page or slide being edited (at the size a page's width allows), selected; one step. Returns its id, or nothing.
QString insertChart(Editor *ed, office::sheet::ChartForm form);
// The selected chart's numbers changed from the grid when they are cells of a workbook kept with it (core/chartobject.h changeChartDataOf), as one step named `label`; false (and no step) when
// that can't be done or changes nothing.
bool changeSelectedChartData(Editor *ed, const QString &label, const office::sheet::ChartData &data);
// The selected chart's workbook made as `book` (the bytes of a sheet's edit: formulas in it) and its stored values put by `putValues`, as ONE step named `label`; false (and no step) when that can't be done.
bool changeSelectedChartSheet(Editor *ed, const QString &label, const QByteArray &book, const std::function<bool(office::Chart &)> &putValues);
// The selected object if it is a chart object, else null.
PictureItem *selectedChart(Editor *ed);
// Changes the selected chart as one step named `label`; false (and no step) when it is no chart that can be changed or `edit` changes nothing.
bool changeSelectedChart(Editor *ed, const QString &label, const std::function<bool(office::Chart &)> &edit);
// What the selected chart is (not valid when none is selected).
office::sheet::ChartInfo selectedChartInfo(Editor *ed);

// Ask for the words of the chart's title (`text` in and out); false when cancelled.
bool askChartTitle(QWidget *parent, QString *text);
// Ask for the words of an axis's title (empty for none); false when cancelled.
bool askChartAxisTitle(QWidget *parent, bool values, QString *text);
// The data editor: a table with the words under the points in its first column, the names of the series in its first row, and numbers in the rest. False when cancelled; when it is
// accepted with a cell that is not a number, `notice` says so and the data is left as it was (false too).
// `fixedShape` is for numbers that are cells of a workbook kept with the chart: no row or column can be added or taken away.
// `readOnlyBecause` (the sentence chartGridReadOnlyReason gives) shows the numbers and changes none of them: nothing can be typed, and the only button is Close.
bool askChartData(QWidget *parent, office::sheet::ChartData *data, QString *notice, bool fixedShape = false, const QString &readOnlyBecause = QString());
// The sentence for a chart whose numbers come from formulas of its workbook (`workbook`: its bytes) and that can't be opened in the sheet; empty when the workbook holds no formula. The grid of numbers
// would write the formulas' results over them, so it is shown read-only with this sentence.
QString chartGridReadOnlyReason(const QByteArray &workbook);

} // namespace jp
