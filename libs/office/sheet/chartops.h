#pragma once
// Making and changing the charts a person puts in a document by hand (Insert > Chart): the kinds Insert offers, the sample numbers a new chart begins with, the words and numbers a chart
// plots (what the data editor shows), and one change to the model of chart.h for each thing the Chart tab sets (its kind, title, legend, labels, axes, gridlines, and style). The word
// processor, the presentation program, and the publishing program all make and change their charts with these, so a chart means the same wherever it is; each keeps the chart part
// (chart_write.h) its own way and draws it with chartSvg.

#include "core/itemsfwd.h"
#include "office/chart.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace jp::office::sheet {

// The kinds of chart Insert offers (and a chart's kind, as nearly as these say it).
enum class ChartForm { Column, ColumnStacked, ColumnPercent, Bar, BarStacked, Line, LineMarkers, Pie, Doughnut, Area, AreaStacked, Scatter, Radar, RadarMarkers, RadarFilled,
                     StockHighLowClose, StockOpenHighLowClose, StockVolumeHighLowClose, StockVolumeOpenHighLowClose, Bubble, Bubble3D };
const QVector<ChartForm> &chartForms();
// What a chart plots: the words under the points (or a scatter's or a bubble chart's x numbers), the name of each series, and the numbers (a list for each series, a number for each category). A bubble chart's
// series come in pairs of lists: the y numbers of a series, then its sizes (a last list alone is a series with no sizes).
struct ChartData {
    QStringList categories, seriesNames;
    QVector<QVector<double>> values;
};
// The most categories and series a chart made here has.
constexpr int kMostChartCategories = 200, kMostChartSeries = 24;
// The most charts one file holds as charts (a chart past it is kept as the picture it is drawn as: the same as the most charts a presentation is read with), the most bytes of a
// chart part kept for one, and the most the parts of one file come to.
constexpr int kMostChartsInFile = 300;
constexpr qint64 kMostChartPartBytes = jp::kMaxChartPartBytes, kMostChartBytesInFile = 16 << 20;
// Three categories and two series, to begin with; the stock forms begin with the prices of four days, in the series their order asks for.
ChartData sampleChartData();
ChartData sampleChartData(ChartForm form);
// Whether the data can be a chart: some of each, no more than the most, a number for each category of each series, and numbers that are numbers.
bool chartDataIsUsable(const ChartData &data);
// Why the grid can't hold these lists, in words (empty when it can): the file stores no numbers for the chart, more series or points than the grid holds, series of unequal length, or values
// that are not numbers.
QString chartDataRefusal(const ChartData &data);
enum class ChartAxisKind { Category, Value };
// What a chart is: its kind, its title (its words; shown or not), its legend (shown, and where: "r", "l", "t", "b"), whether its points are labeled, and its data when the chart holds the
// numbers itself (a chart that reads cells of a workbook it is kept with can be changed in all but its data).
struct ChartInfo {
    bool valid = false;
    ChartForm form = ChartForm::Column;
    bool titleShown = false;
    QString title;
    bool legendShown = false;
    QString legendPosition;
    bool dataLabels = false;
    bool dataEditable = false;
    bool dataInSheet = false;        // the chart reads cells of a workbook kept with it that its sheet can show (formulas allowed): Edit Data opens that sheet
    bool dataFromWorkbook = false;   // the numbers are the cells of a workbook kept with the chart: they can be edited, but no row or column added, taken away, or swapped
    ChartData data;
    // The axes: whether each is shown (a pie has none), whether the value axis has major and minor gridlines and the category axis major ones, the words of each axis's title (empty for
    // none), and the style number (1 to 48).
    bool hasAxes = false, categoryAxisShown = false, valueAxisShown = false;
    bool valueGridlines = false, valueMinorGridlines = false, categoryGridlines = false;
    QString categoryAxisTitle, valueAxisTitle;
    int style = 2;
};

// A chart of the kind plotting the data, in the theme's colors; the usual look of a new chart (a legend, a title only when asked). The data must be usable.
Chart chartOfData(ChartForm form, const ChartData &data, const Theme &theme);
// The chart's kind, looks, and data as ChartInfo says them; `part` is the chart part it was read from (for whether it is only what this writes). Not valid for a chart with no plot.
ChartInfo chartInfoOf(const Chart &chart, const QByteArray &part, const QByteArray &workbook = QByteArray());
// Text as a chart keeps it: a character XML refuses is a space, a pair of surrogates whole and a lone one dropped, at most `limit` UTF-16 units.
// A number as the data grid shows it and reads it again: the shortest text that is the same number (0.30000000000000004 stays that, 2 is "2").
QString chartNumberText(double value);
constexpr int kChartMaxTitleText = 500;   // the characters of a title that a chart edit keeps
QString cleanChartText(const QString &text, int limit = kChartMaxTitleText);
// Whether a label is kept shorter or on one line (a line break in it, or more than `limit` characters), and the sentence that tells the person so; empty when it is kept as typed.
bool chartLabelIsCut(const QString &text, int limit);
QString chartLabelCutNote(const QString &text, int limit);
// How many of the data's series names and words under the points are kept shorter or on one line (as a chart's own workbook keeps them: kChartMaxLabel).
int chartLabelsCut(const ChartData &data);
// The axis of the chart that is its category (or x) axis or its value axis, or null (a chart with no axes, a pie).
ChartAxis *chartAxisOf(Chart &chart, ChartAxisKind which);
// Every series of the chart, plot by plot.
QVector<ChartSeries> chartAllSeries(const Chart &chart);

// One change each; true when the chart changed (false for no difference, or a chart the change does not suit: a pie has no axes). The look the chart had is kept.
bool chartSetForm(Chart &chart, ChartForm form, const Theme &theme);
// Why the chart cannot be made of that kind, in a sentence; empty when it can. A stock form needs its series in a number and an order (stockProblem names them), so a chart of other series is refused, never changed.
QString chartFormProblem(const Chart &chart, ChartForm form);
bool chartSetTitle(Chart &chart, bool shown, const QString &text);
// `legendPosition` is "r", "l", "t", or "b"; empty takes the legend off.
bool chartSetLegend(Chart &chart, const QString &legendPosition);
bool chartSetDataLabels(Chart &chart, bool shown);
bool chartSetAxis(Chart &chart, ChartAxisKind axis, bool shown);
bool chartSetGridlines(Chart &chart, ChartAxisKind axis, bool major, bool minor);
bool chartSetAxisTitle(Chart &chart, ChartAxisKind axis, const QString &text);
bool chartSetStyle(Chart &chart, int style);
// Why the numbers of the chart can't be edited as the chart's own, in a sentence; empty when they can. They can't when the chart reads cells or a workbook kept with it (what the chart stores is a
// copy of that workbook's numbers, and a copy changed here would drift from it), is a pivot chart, has no series, or has more series or points than a chart made here holds. `data`, when given, is
// what the chart plots (set when the chart has series).
// A chart that keeps a workbook beside it (c:externalData) can have them edited when `workbook` (its bytes) is given and every reference can be followed (sheet/chartembed.h): `data` is then
// what the workbook's cells hold, and a reference that can't be followed is the reason.
QString chartDataProblem(const Chart &chart, ChartData *data = nullptr, const QByteArray &workbook = QByteArray());
// New numbers and words; false for a chart that reads cells (its data is theirs) or data that is not usable. The look of the series that were there stays with them.
bool chartSetData(Chart &chart, const ChartData &data, const Theme &theme);

} // namespace jp::office::sheet
