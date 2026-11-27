#pragma once
// Making a chart from cells: which of the cells a person selected are the series' names, the categories, and the values (the first row and column are headers when they look like
// them), how many series there are and whether they run down the columns or along the rows, and the chart model for a kind of chart with those series. The chart reads the cells by
// reference (the c:f of a chart part), so it follows them when they change; its numbers are put in by chartdata.h when it is drawn.
//
// Bounded: a selection of any size gives at most kMaxMadeSeries series of at most kMaxChartSeriesCells points, and not more than kMaxChartCells points between them.

#include "sheet/chartdata.h"


#include <QString>
#include <QVector>

namespace jp::office::sheet {

enum class ChartKind : quint8 {
    Column, ColumnStacked, ColumnPercent, Bar, BarStacked, BarPercent, Line, LineMarkers, LineStacked, Pie, Doughnut, Area, AreaStacked, Scatter, ScatterLines, ScatterSmooth, Combo, Radar, RadarMarkers, RadarFilled,
    StockHLC, StockOHLC, StockVHLC, StockVOHLC,  // stock: high-low-close, open-high-low-close, and the same with the volume first (a series of columns, the prices against a second axis)
    Bubble, Bubble3D                             // bubbles: a circle for each point, its size from a third column; the 3-D effect shades them (they stay flat circles)
};

// Where a series reads (empty: none).
struct ChartSeriesRefs {
    QString nameRef, categoryRef, valueRef, xRef, sizeRef;   // (xRef and sizeRef: a scatter's and a bubble's)
};

struct ChartPlan {
    QVector<ChartSeriesRefs> series;
    bool seriesInRows = false;      // each series is a row (else a column)
    bool headerRow = false, headerColumn = false;   // the first row holds the names, and the first column the categories (a scatter's x values)
    CellRange data;                 // the cells the values are in (without the headers)
    bool truncated = false;         // the selection was larger than a chart reads
    int points = 0;                 // the points of each series
    bool dates = false;             // the categories are dates (for a stock chart: it is spaced by the day)
    QString problem;                // why a bubble chart can't be made of the cells (no series then), in a sentence that says how the cells must be
};

constexpr int kMaxMadeSeries = 255;

// A reference as a chart part writes it: the sheet's name (in quotes when it needs them), then the cells with their dollar signs ("'My Sheet'!$B$2:$B$9", "Sheet1!$B$1").
QString chartRef(const QString &sheetName, const CellRange &range);

// The block of cells a selection stands for: a cell is the block around it that has something in it, whole columns or rows go as far as the sheet's cells do, and the empty rows and columns at the
// edges are left off. Invalid if there is none.
// With `maxRows` and `maxCols` (not 0) the block is no more than that many rows and columns: the selection is cut to them before any cell is looked at, and a block around one cell grows no
// further than they allow (a picture of a chart is drawn from a part of the cells, and finding the whole block first would look at all of them).
CellRange chartBlockOf(const ChartCells &cells, int sheet, const CellRange &selection, bool *truncated = nullptr, int maxRows = 0, int maxCols = 0);

// The plan for the cells selected on `sheet` (called `sheetName`). A selection of one cell is the block of cells around it that has something in it; whole columns or rows go as far as the
// sheet's cells do. `inRows`: 0 the series are columns, 1 they are rows, -1 whichever the shape of the selection says (more columns than rows: rows). The plan has no series if the selection
// has nothing to chart.
ChartPlan planChart(const ChartCells &cells, int sheet, const QString &sheetName, const CellRange &selection, ChartKind kind, int inRows = -1);

// The same, from a block of cells given as the data (no headers are looked for: `headerRow` and `headerColumn` say whether the block's first row and column are the names and categories).
ChartPlan planChartFrom(const QString &sheetName, const CellRange &block, bool headerRow, bool headerColumn, bool inRows, ChartKind kind);

// The kinds of chart that suit the cells a plan reads, best first (at most six): a column chart always; a line or an area for dates or many points; a pie for one series of a few positive
// values; bars for a few labels; points for two or more columns of numbers with no labels. The plan is the one for a column chart of the selection.
QVector<ChartKind> recommendChartKinds(const ChartCells &cells, int sheet, const ChartPlan &plan);

// A chart of the kind for the plan: the kind's plots and axes, the legend and title a new chart has, the series reading the plan's references, in the theme's colors. The pie's slices
// are given a color each (`slices` of them, at most 256).
jp::office::Chart makeChart(ChartKind kind, const ChartPlan &plan, const jp::office::Theme &theme, int slices = 0);

// What a series is drawn as: a kind of chart, and whether against the second pair of axes.
struct SeriesKind {
    ChartKind kind = ChartKind::Column;
    bool secondary = false;
};

// A chart for series of any kinds: the series are grouped into plots by what they are drawn as (areas, then bars, then lines, then points; those against the second axes after), with the
// axes they need. A pie or doughnut is its series alone, and bars across with other kinds are columns. `like`, if given, is a chart whose look is kept: its title, legend, page, and the
// titles, gridlines, and scale of its first axes.
jp::office::Chart chartFromSeries(const QVector<jp::office::ChartSeries> &series, const QVector<SeriesKind> &kinds, const jp::office::Theme &theme, const jp::office::Chart *like = nullptr);

// Why a stock kind cannot be made of `seriesCount` series, in a sentence that names the order they must be in; empty for a kind that is not stock, or whose series are as many as it needs. The forms are told apart by
// the number of series and their order, so a selection that does not fit one is refused with this, never drawn as something else.
QString stockProblem(ChartKind kind, int seriesCount);
// Whether the kind is one of the four stock kinds.
bool isStockKind(ChartKind kind);
// Whether the kind is a bubble kind. A bubble chart's cells are an x column (or row) and then a y and a size for each series; planChart refuses others with `problem`, never drawing them as something else.
bool isBubbleKind(ChartKind kind);

// The kind of one plot, as this makes it.
ChartKind kindOfPlot(const jp::office::ChartPlot &plot);

// The kind of the chart's first plot, as this makes it: the nearest of ChartKind for what the chart is (stacked, percent, markers, horizontal); a combo when there are two kinds of plot.
ChartKind kindOfChart(const jp::office::Chart &chart);

} // namespace jp::office::sheet
