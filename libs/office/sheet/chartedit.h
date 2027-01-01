#pragma once
// Changing a chart's model as a person does from the chart's menus and dialogs: its title, axes, gridlines, legend, and data labels on or off and placed; its colors and look from a
// small set of our own; its kind, for the chart and for each series (columns with a line over them, a series on the second axes); and its series (added, removed, put in another order).
// Each function changes the model it is given and nothing else; saving writes the model (office/chart_write.h).

#include "sheet/chartmake.h"

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

namespace jp::office::sheet {

// ---- what the chart shows now (for the checks of a menu)
struct ChartElements {
    bool title = false, titleOverlay = false;
    bool axisHorizontal = false, axisVertical = false;          // shown (a chart with none of that axis: false)
    bool hasHorizontal = false, hasVertical = false;            // the chart has the axis at all (a pie has neither)
    bool axisTitleHorizontal = false, axisTitleVertical = false;
    bool gridHorizontal = false, gridVertical = false, minorGridHorizontal = false, minorGridVertical = false;   // lines across the chart, and lines up and down it
    bool legend = false;
    QString legendPosition;                                     // "r", "l", "t", "b", or empty
    bool labels = false;
    QString labelPosition;                                      // as the labels say it ("outEnd"), empty for the usual
    bool legendOverlay = false;                                 // the legend lays over the plot
    // The axes of the plots drawn against a second pair (a series on the second axes): the chart has them, they are shown, and have titles.
    bool hasSecondaryHorizontal = false, hasSecondaryVertical = false;
    bool axisSecondaryHorizontal = false, axisSecondaryVertical = false;
    bool axisTitleSecondaryHorizontal = false, axisTitleSecondaryVertical = false;
    // The trendline the series have ("linear", "exp", "log", "poly", "power", "movingAvg"), empty for none or for series that differ, and whether the first one shows its equation and R-squared.
    QString trendline;
    bool trendlineEquation = false, trendlineRSquared = false;
};
ChartElements elementsOf(const Chart &chart);

// The first plot's axis that runs across the chart (`horizontal`) or up it, or null (a pie).
ChartAxis *primaryAxis(Chart *chart, bool horizontal);
const ChartAxis *primaryAxis(const Chart &chart, bool horizontal);

// The axis of the plots drawn against the second pair of axes that runs across the chart (`horizontal`) or up it, or null.
ChartAxis *secondaryAxis(Chart *chart, bool horizontal);
const ChartAxis *secondaryAxis(const Chart &chart, bool horizontal);

enum class TitleMode : quint8 { None, Above, Overlay };
void setChartTitle(Chart *chart, TitleMode mode);
// The words of the chart title, or the cell it reads them from (`ref` such as "Sheet1!$A$1": the words follow that cell); the title is shown.
void setChartTitleText(Chart *chart, const QString &text, const QString &ref = QString());
// The same for the title of an axis.
void setAxisTitleText(Chart *chart, bool horizontal, const QString &text, const QString &ref = QString(), bool secondary = false);
void setAxisShown(Chart *chart, bool horizontal, bool shown, bool secondary = false);
void setAxisTitle(Chart *chart, bool horizontal, bool shown, bool secondary = false);
// Gridlines across the chart (`horizontal`) or up and down it, major or minor.
void setGridlines(Chart *chart, bool horizontal, bool minor, bool shown);
// A chart as a template file (.crtx): a package that holds the chart's part. Its look is what a template is for; the data it shows goes with it, as a chart's file has it.
QByteArray chartTemplateFile(const Chart &chart);
// The chart a template file holds; false, with a reason, if it is not one.
bool readChartTemplate(const QByteArray &file, Chart *out, QString *why = nullptr);
// `target` in the look of `look`: its kinds, axes, legend, title and text settings, fills, and the look of each series (a series past those of `look` takes the look of its last); the data,
// the names, and the cells it reads stay `target`'s.
Chart chartWithLook(const Chart &target, const Chart &look);
// "" takes the legend away; else "r", "l", "t", or "b".
void setLegend(Chart *chart, const QString &position, bool overlay = false);
// A trendline of this kind on every series that can have one (none, with an empty `kind`); a series that has one of another kind is given this kind and keeps how far it runs and what it shows.
// `order` is a polynomial's, `period` a moving average's (below 0: the series' own stay, and a new trendline has 2).
void setTrendlines(Chart *chart, const QString &kind, int order = -1, int period = -1);
// The equation and R-squared of the series' trendlines shown or not.
void setTrendlineDisplay(Chart *chart, bool equation, bool rSquared);
// The parts of an axis a format pane sets: its bounds and units, its order, where the other axis crosses it, the labels' number format, turn, and place, and its tick marks, taken from `from`
// (the axis as the pane made it); the rest of the axis (its title, line, gridlines, and fonts) is left as it is. Nothing for an axis the chart does not have.
void setAxisFormat(Chart *chart, bool horizontal, bool secondary, const ChartAxis &from);
// Whether two axes have the same of what setAxisFormat sets.
bool sameAxisFormat(const ChartAxis &a, const ChartAxis &b);
// Why the axis a format pane made can't be used, in a sentence (the lowest value is not under the highest, a unit is negative); empty when it can.
QString axisFormatProblem(const ChartAxis &axis);
// The positions data labels may be given for this chart (empty means the usual only).
QStringList labelPositionsFor(const Chart &chart);
// Labels of the values on every series (`position` empty: the usual), or none.
void setDataLabels(Chart *chart, bool shown, const QString &position = QString());

// What the data labels hold: the value, the category's name, the series' name, and the percentage, with what stands between them ("" for the usual comma and space) and a number format
// ("" for the values' own). Read from the first series that has labels; set on every series: one that has none gets labels in the usual place, and none chosen takes the labels away.
struct ChartLabelParts {
    bool value = false, category = false, series = false, percent = false, legendKey = false, bubbleSize = false;
    QString separator, format;
};
ChartLabelParts labelPartsOf(const Chart &chart);
// "Value from cells": every series' labels show the words of the cells of `ref` ("Sheet1!$D$2:$D$4"), one cell for each point, along with what else the labels hold; a series that has no labels is
// given these alone. An empty `ref` takes it away (the labels left are the other parts', or none). The words come from the cells when the chart next reads them (applyChartCells).
void setDataLabelsFromCells(Chart *chart, const QString &ref);
// The cells the first series' labels read the words of; empty for none.
QString dataLabelsCellsRef(const Chart &chart);
void setDataLabelParts(Chart *chart, const ChartLabelParts &parts);
// Leader lines: the thin lines from a label moved away from its point back to the point. On for a series that says so, and, when the file says nothing, for a pie or doughnut.
bool dataLabelLeaderLines(const Chart &chart);
void setDataLabelLeaderLines(Chart *chart, bool on);   // every series that has labels

// Whether any plot of the chart takes error bars (bars, lines, scatter, and areas, but not a percent-stacked area).
bool errorBarsApply(const Chart &chart);
// Error bars on every series of those plots: "fixedVal" (`value` each way), "percentage" (`value` percent), "stdDev" (`value` standard deviations), or "stdErr"; an empty `kind` takes them
// all away. A kind replaces the bars of the vertical direction only (a scatter's x bars stay), and they keep their line and end caps; a custom pair is left as it is by "cust" (no change).
void setErrorBars(Chart *chart, const QString &kind, double value = 1);
// Custom error bars on the same plots: the amounts above come from the cells `plusRef` names, those below from `minusRef` (either may be empty for a one-sided bar). The numbers come
// from applyChartCells.
void setCustomErrorBars(Chart *chart, const QString &plusRef, const QString &minusRef);
// The two references (above, below) of the first series' custom error bars; empty when they are not custom.
QStringList customErrorBarRefs(const Chart &chart);
// The field buttons of a pivot chart: which kinds are shown (the report filter's, the axis's, the legend's, and the values'). `All` turns every kind on or off. Only a chart that follows a pivot table has them.
enum class PivotButton { Filter, Axis, Legend, Value, All };
void setPivotButtons(Chart *chart, PivotButton which, bool on);
bool pivotButtonsOn(const Chart &chart, PivotButton which);
// The kind the first series' error bars have ("" for none).
QString errorBarsKind(const Chart &chart);

// Drop lines, high-low lines, and up-down bars of the chart's line plots (drop lines also of area plots). `appliesTo` says whether the chart can have them (high-low lines and up-down bars need a
// line plot of two series or more); `on` whether every plot that can has them.
enum class PlotLines : quint8 { Drop, HighLow, UpDown };
bool plotLinesApply(const Chart &chart, PlotLines kind);
bool plotLinesOn(const Chart &chart, PlotLines kind);
void setPlotLines(Chart *chart, PlotLines kind, bool on);

// A bubble chart's own settings: the scale of its bubbles (0 to 300 percent, 100 the usual size of the largest), whether bubbles of negative size are drawn (in white, with a thin black outline), and
// whether the size is the bubble's area or its width. `bubbleOptionsApply` says whether the chart is a bubble chart; the setters change every bubble plot and keep the scale to 0 to 300.
struct BubbleOptions {
    int scale = 100;
    bool showNegative = false;
    bool sizeIsWidth = false;
};
bool bubbleOptionsApply(const Chart &chart);
BubbleOptions bubbleOptions(const Chart &chart);
void setBubbleOptions(Chart *chart, const BubbleOptions &options);

// The data table under the plot area: the series' values in a grid lined up with the categories. Offered for columns, lines, and areas (not for bars across, scatter, or pie). Turning it on gives
// the lines between rows and columns and the outline, without the keys; the four parts are each set alone.
enum class DataTablePart : quint8 { Table, RowLines, ColumnLines, Outline, Keys };
bool dataTableApplies(const Chart &chart);
bool dataTableOn(const Chart &chart, DataTablePart part);
void setDataTable(Chart *chart, DataTablePart part, bool on);

// ---- colors and looks of our own
int chartColorSchemeCount();
QString chartColorSchemeName(int index);
// The colors of a scheme (as many as the chart has series or slices, the scheme's own repeated).
QColor chartSchemeColor(const Chart &chart, int scheme, int n);
void applyColorScheme(Chart *chart, int scheme);
int chartStyleCount();
QString chartStyleName(int index);
void applyChartStyle(Chart *chart, int style);
// A few layouts that set several elements at once (title, legend, labels, gridlines).
int chartLayoutCount();
QString chartLayoutName(int index);
void applyChartLayout(Chart *chart, int layout);

// The looks a format pane sets one part at a time: the chart area (the page the chart is drawn on), the plot area (the box the marks stand in), and each series (the fill of its bars, areas, and slices, or
// the color of its line; the stroke round them; whether its line is smooth; and the mark at each point).
enum class ChartPart : quint8 { Area, Plot, Series };
struct ChartPartLook {
    QColor fill;                // invalid: none was set (the usual)
    bool noFill = false;
    ChartLine line;
    bool smooth = false;        // a series only
    ChartMarker::Symbol marker = ChartMarker::Auto;   // a series only
};
// The look of the part now. `series` is the place of the series (in order, plot by plot) for ChartPart::Series; a place the chart has none at gives an empty look.
ChartPartLook partLookOf(const Chart &chart, ChartPart part, int series = 0);
// Gives the part the look: a fill color replaces what the file had (a gradient too), and `noFill` takes the fill away. Nothing for a series the chart does not have.
void setPartLook(Chart *chart, ChartPart part, int series, const ChartPartLook &look);
// Reset to Match Style: takes away what was set on the part itself and leaves what the chart's style gives it. The chart area has no fill and no line of its own again, and the text color of the
// chart is the theme's (what a look sets with a dark page goes with the page); the plot area has no fill and no line of its own; a series has the color its style (or the colors chosen for the chart)
// gives it, no outline, the stroke and marks of its kind (a smooth line stays in a chart of a smooth kind, a kind without marks has none), and its points (and slices) in those colors. Nothing for a
// series the chart does not have.
void resetPartToStyle(Chart *chart, ChartPart part, int series);

// One data point of a series, formatted alone (a point of a column or bar, a slice of a pie or doughnut, a marker of a line, scatter, or radar, a bubble). A point with no override follows its series;
// `series` is the series' place (in order, plot by plot) and `point` the point's place in its data (0 for the first). A point the chart does not have, or a series it does not have, gives an empty
// format and changes nothing.
struct ChartPointFormat {
    ChartPartLook look;         // fill, line (border), marker symbol; what the override leaves unsaid follows the series
    double explosion = 0;       // a slice's pull-out, percent of the radius
    bool overridden = false;    // the point has a look of its own
};
// Which parts of a point's format its chart type draws: the fill and the border (columns, bars, pie, doughnut, and bubbles), the marker (line, scatter, radar), and the pull-out (pie, doughnut). An area
// chart draws none of them. What is not drawn is not offered, and setPointFormat leaves it alone.
struct ChartPointParts {
    bool fill = false;
    bool border = false;
    bool marker = false;
    bool pullOut = false;
};
ChartPointParts chartPointParts(const Chart &chart, int series);
// How many points the series has (the longest of its values and categories); 0 for no such series.
int chartPointCount(const Chart &chart, int series);
ChartPointFormat pointFormatOf(const Chart &chart, int series, int point);
// Gives the point a look of its own from `format` (its fill color, no fill, line, marker symbol, and pull-out); what equals the series' is not kept as an override. Returns true when the chart changed.
bool setPointFormat(Chart *chart, int series, int point, const ChartPointFormat &format);
// Reset to Match Style for one point: takes its own look away so that it follows the series. True when the point had one.
bool resetPointFormat(Chart *chart, int series, int point);
// True when the point has a look of its own that Reset to Match Style would take away (a fill color, border, marker, pull-out, or no fill).
bool pointHasOwnLook(const Chart &chart, int series, int point);

// ---- text looks
// The text of a chart that has a look of its own, one element at a time: the chart title, the title of each axis, the labels along each axis, the legend, and the data labels. A look names the
// font, size, bold, italic, and color; what it leaves unsaid follows the chart's own text.
enum class ChartTextPart : quint8 { Title, AxisTitleH, AxisTitleV, AxisLabelsH, AxisLabelsV, Legend, DataLabels };
constexpr int kChartTextParts = 7;
// Whether the chart has the element on show (a title that is off, an axis it lacks or has taken away, and a legend or labels that are not there have no text to set).
bool chartTextPartApplies(const Chart &chart, ChartTextPart part);
// The look of the element now (the first series' for data labels); an empty look for an element the chart does not have.
ChartFont textLookOf(const Chart &chart, ChartTextPart part);
// Gives the element the look: for the data labels every series that has labels; true when the chart changed. Nothing for an element the chart does not have.
bool setTextLook(Chart *chart, ChartTextPart part, const ChartFont &look);
// Whether the element is drawn bold or italic now, by the same rule the drawing uses (its own look, else the chart's text, else what the element is drawn with: the title and the axis titles bold).
// What the element is drawn with when nothing says: bold for the title and the axis titles.
bool textPartDefaultBold(ChartTextPart part);
bool textPartDrawnBold(const Chart &chart, ChartTextPart part);
bool textPartDrawnItalic(const Chart &chart, ChartTextPart part);

// ---- kinds
// What each series is drawn as, in the order of the chart's series (the plots' in turn).
QVector<SeriesKind> seriesKindsOf(const Chart &chart);
// The chart drawn as the kinds say (one for each series, the same number as the chart has), keeping what can be kept of its look; the chart as a whole of one kind is all the same.
Chart withSeriesKinds(const Chart &chart, const QVector<SeriesKind> &kinds, const jp::office::Theme &theme);
Chart withKind(const Chart &chart, ChartKind kind, const jp::office::Theme &theme);

// ---- series
// The chart's series in order (plot by plot), and the chart made again from series in another order or number, each as it was drawn.
QVector<ChartSeries> seriesOf(const Chart &chart);
int seriesCount(const Chart &chart);
// Replaces the series (the kinds as they were, the same number; or `kinds` if given) keeping the look.
Chart withSeries(const Chart &chart, const QVector<ChartSeries> &series, const QVector<SeriesKind> &kinds, const jp::office::Theme &theme);
// The chart with its rows and columns switched: where the series ran down columns they run along rows, and the other way. The cells are the same block (the names and categories the
// series had stay the names and categories). Empty (`ok` false) if the series do not read one block that way.
Chart switchedRowsColumns(const Chart &chart, const jp::office::Theme &theme, bool *ok);
// The cells all the chart's series read as one reference ("Sheet1!$A$1:$D$8"): the smallest block that holds them; empty if they read none, or more than one sheet.
QString chartDataRange(const Chart &chart);
// Whether the chart's series run down columns of one block (false: along rows, or no block).
bool seriesRunDownColumns(const Chart &chart);

} // namespace jp::office::sheet
