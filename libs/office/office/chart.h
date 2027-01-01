#pragma once
// Charts (DrawingML Charts, ECMA-376 Part 1, chapter 21): the chart parts
// that presentations, documents, and workbooks hold. A chart part is read
// into a model of what it draws, from the values the file stores in each
// series (the cached ones: the file's own numbers are not looked up in an
// embedded workbook), and drawn as SVG so it scales crisply.
//
// Where the file says nothing about how something looks, it looks as the
// chart's style (c:style, 2 when it has none) makes it: the colorful
// style's gray lines and black text, series in the theme's accent colors.

#include "calc/dates.h"
#include "office/drawingml_color.h"
#include "office/theme.h"

#include <QByteArray>
#include <QColor>
#include <QDomElement>
#include <QMap>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <functional>
#include <QStringList>
#include <QVector>

#include <optional>

namespace jp::office {

// Whether the graphic frame (p:graphicFrame) holds a chart: its
// a:graphicData names the chart's URI.
bool isChartFrame(const QDomElement &graphicFrame);
// The relationship (r:id) of the frame's c:chart, which names the chart
// part; empty if the frame has none.
QString chartFrameRelId(const QDomElement &graphicFrame);

enum class ChartType {
    Bar,        // bars and columns (see ChartPlot::horizontal)
    Line,
    Pie,
    Doughnut,
    Area,
    Scatter,
    Radar,      // each category a spoke from the middle, each series a closed shape through its values (ChartPlot::filled: filled)
    Other       // a kind not drawn yet (surface, and a stock chart that fits none of the four forms): drawn as columns of its values
};

enum class ChartGrouping { Clustered, Stacked, PercentStacked, Standard };

// What a text says about its look; a value left at its default is "not said".
struct ChartFont {
    double size = 0;                // points; 0: the chart's default for it
    int bold = -1, italic = -1;     // 1 or 0 when said
    QColor color;                   // invalid: the chart's text color
    QString family;                 // empty: the theme's body font
};

// Parts of a chart part that the model neither draws nor edits, kept as the file wrote them so that a part written from the model still has them (a rewritten chart keeps its gradient,
// shadow, and the like). They ride along with the object they were read on (a series, a point, the legend); nothing here changes how a chart is drawn.
struct ChartKept {
    QByteArray fill;                // a gradient or pattern fill of a c:spPr, and
    QColor fillColor;               // the color the model took of it: the fill is written only while the object still has that color (a person's new color replaces it)
    QByteArray effects;             // the effects of a c:spPr (shadow, glow, 3-D look), written after the line
    bool any() const { return !fill.isEmpty() || !effects.isEmpty(); }
};

struct ChartLine {
    bool set = false;               // the file says how the line looks
    bool none = false;              // no line
    QColor color;
    double width = 0;               // points; 0: the usual
    QString dash;                   // the preset dash name ("dash", "sysDot"...); empty: solid
};

struct ChartTitle {
    bool present = false;
    QString text;                   // paragraphs separated by newlines; empty with `present`: the automatic text
    ChartFont font;
    bool overlay = false;           // drawn over the plot, not above it
    bool hasRotation = false;       // the file turns it (degrees clockwise); an axis title's usual turn is not written here
    double rotation = 0;
    QString ref;                    // the cells the text is read from (c:strRef's c:f), else empty
    bool automatic = false;         // a chart title with no text of its own, named for its series
    // Where the file puts the title (c:layout's c:manualLayout, from the chart's edges): its top left corner, as fractions of the chart.
    bool manual = false;
    double x = 0, y = 0;
};

struct ChartMarker {
    enum Symbol { Auto, None, Circle, Dash, Diamond, Dot, Plus, Square, Star, Triangle, X };
    Symbol symbol = Auto;
    double size = 5;                // points
    QColor fill, line;              // invalid: the series' color
    bool noFill = false, noLine = false;
};

struct ChartDataLabels {
    bool value = false, category = false, series = false, percent = false;
    bool legendKey = false;         // the small square (or line) of the series' look beside each label
    QByteArray ext;                 // the labels' extension list (c:extLst), as the file wrote it
    QMap<int, QByteArray> kept;     // the labels of single points (c:dLbl), by the point's place, as the file wrote them
    QString position;               // c:dLblPos: "outEnd", "ctr", "inEnd", "inBase", "bestFit", "l", "r", "t", "b"; empty: the usual for the chart
    QString format;                 // a number format; empty: the values' own
    ChartFont font;
    QString separator;              // empty: ", "
    bool cells = false;             // "value from cells": each label holds the text of a cell of the series' labelCellsRef (the extension's c15:showDataLabelsRange)
    bool bubbleSize = false;        // a bubble's size (c:showBubbleSize)
    int leaderLines = -1;           // the thin line from a label moved away from its point back to the point: 1 on, 0 off, -1 the file says nothing (a pie's are on)
    ChartLine leaderLine;           // how those lines look, when the file says
    QMap<int, QPointF> moved;       // by the point's place: how far its label is moved from its usual place, as fractions of the chart's width and height (c:dLbl's c:layout; the label itself is in `kept`)
    bool shown() const { return value || category || series || percent || legendKey || cells || bubbleSize; }
};

// The most trendlines a chart is read with, and the points they are fitted to in all (a line of a series counts the series' values).
constexpr qint64 kChartMaxTrendlines = 64, kChartMaxTrendlinePoints = 400000;

// A line fitted to a series' values (c:trendline): what kind of line, how far it runs past the data, and whether its equation and R-squared are written on the chart.
struct ChartTrendline {
    QString type = QStringLiteral("linear");    // "linear", "exp", "log", "poly", "power", or "movingAvg"
    QString name;                   // its own name in the legend; empty: the usual ("Linear (Series1)")
    int order = 2;                  // a polynomial's, 2 to 6
    int period = 2;                 // a moving average's, 2 up
    double forward = 0, backward = 0;   // how far past the last and before the first point it runs, in the units of the categories or of x
    bool hasIntercept = false;      // the line is made to pass through (0, intercept)
    double intercept = 0;
    bool dispRSqr = false, dispEq = false;
    ChartLine line;                 // how it looks (the series' color, dotted, when the file says nothing)
    QByteArray label;               // the file's c:trendlineLbl, as it wrote it
};

// Error bars of a series (c:errBars): how far above and below each value a bar runs.
struct ChartErrorBars {
    QString direction;              // "x" or "y" (a scatter has both); empty: the usual (y)
    QString barType = QStringLiteral("both");        // "both", "plus", or "minus"
    QString valueType = QStringLiteral("fixedVal");  // "fixedVal", "percentage", "stdDev", "stdErr", or "cust"
    bool noEndCap = false;
    double value = 1;               // the fixed value, the percentage, or the number of standard deviations
    // A custom amount: the cells each reads (empty for a literal) and the numbers it had, one for each point (or a single one for all).
    QString plusRef, minusRef;
    QVector<double> plus, minus;
    ChartLine line;
};

// The amounts (above, below) the bars run for each of a series' values (0 for a side the bars do not have, and for a blank).
void chartErrorBarAmounts(const ChartErrorBars &bars, const QVector<double> &values, QVector<double> *above, QVector<double> *below);

// What one data point (c:dPt) says beyond its fill color: its own border (or stroke), its own marker, a pie slice's pull-out, and no fill. A point with none of it follows its series.
struct ChartPointLook {
    ChartLine line;
    bool hasMarker = false;
    ChartMarker marker;
    bool hasExplosion = false;
    double explosion = 0;           // percent of the radius
    bool noFill = false;
    bool any() const { return line.set || hasMarker || hasExplosion || noFill; }
    bool operator==(const ChartPointLook &o) const
    {
        return line.set == o.line.set && line.none == o.line.none && line.color == o.line.color && line.width == o.line.width && line.dash == o.line.dash && hasMarker == o.hasMarker
               && (!hasMarker || (marker.symbol == o.marker.symbol && marker.size == o.marker.size && marker.fill == o.marker.fill && marker.line == o.marker.line && marker.noFill == o.marker.noFill
                                  && marker.noLine == o.marker.noLine))
               && hasExplosion == o.hasExplosion && (!hasExplosion || explosion == o.explosion) && noFill == o.noFill;
    }
};

// A data point's own look as an OpenDocument data-point style says it. `get` gives the value of an attribute of the style's graphic or chart properties by its name ("draw:stroke", "svg:stroke-width",
// "svg:stroke-color", "draw:fill", "chart:symbol-type", "chart:symbol-name", "chart:pie-offset"), empty for one it does not have. The bounds are those of a series' own properties. `series` is the line of the series: a style that says only part of a line (solid, with no color or width) is no look of its own, and what it leaves out is the series'.
ChartPointLook chartPointLookFromOdf(const std::function<QString(const char *)> &get, const ChartLine &series = ChartLine());

struct ChartSeries {
    QString name;
    // What the file stores for each point; a point it stores none for is a
    // blank: an empty category, NaN for a value.
    QStringList categories;
    QVector<double> values;
    QVector<double> xValues;        // a scatter's, and a bubble's: its c:xVal
    QVector<double> sizes;          // a bubble's sizes (c:bubbleSize): a number for each point, NaN for a blank; none at all (empty) for a series that has no sizes
    bool bubble3D = false;          // a bubble's "3-D effect" (c:bubble3D): the bubbles are shaded like spheres; they stay flat circles
    QString format;                 // the number format of the values ("General")
    // The series' own color: the fill of its bars, area, and slices, the
    // stroke of its line. The file's, else the theme's accent for its place
    // in the chart (the accents in order, then each again darker and lighter).
    QColor color;
    bool colorFromFile = false;
    bool noFill = false;            // the file says no fill
    ChartLine outline;              // the border of bars, areas, and slices; the stroke of a line
    QMap<int, QColor> pointColors;  // a point (or a slice) of another color, by its place
    struct KeptPoint {
        QByteArray xml;             // the file's c:dPt for the place
        QColor color;               // the color the model took of it: written as it was while the point still has that color
        ChartPointLook look;        // and the look the model took of it: the same
        QByteArray earlier;         // the same place named before in the file (the last one says what is drawn): written back as it was
        bool ownFill = false;       // the point's fill is a gradient, pattern, or picture: a color scheme leaves it as it is
    };
    QMap<int, KeptPoint> keptPoints;
    QMap<int, QByteArray> farPoints;   // c:dPt of places past the most the model holds (kMaxPoints), as the file wrote them: not drawn, written back
    ChartKept kept;                 // of the series' c:spPr
    // Where a chart in a workbook reads the series' data (the c:f of its name, its categories, and its values, or of a scatter's x and y values); empty when
    // the file gives a literal or says nothing. The name, categories, and values above are what the file stored; a program that has the cells puts theirs in.
    QString nameRef, categoryRef, valueRef, xRef, sizeRef;   // (sizeRef: a bubble's c:bubbleSize)
    bool categoryRefNumeric = false;    // the categories are numbers (c:numRef): `categories` shows them through the category axis's number format when that is not linked to the source, else the source's
    QVector<double> categoryNumbers;    // and these are the numbers (NaN for a blank); empty for text categories
    QString categoryFormat;             // the number format of the source (c:formatCode of the cache)
    ChartMarker marker;
    QMap<int, ChartPointLook> pointLooks;  // a point with a border, marker, pull-out, or no fill of its own (c:dPt), by its place; the fill color is in pointColors
    bool smooth = false;
    ChartDataLabels labels;
    double explosion = 0;           // a pie's slice pulled out, percent of the radius
    QVector<ChartTrendline> trendlines;
    QVector<ChartErrorBars> errorBars;   // at most two (a scatter's x and y)
    QString labelCellsRef;          // where "value from cells" reads the labels' words (the extension's c15:datalabelsRange c15:f)
    QStringList labelCellsText;     // and the words it had (c15:dlblRangeCache), a blank for a cell with none
    bool filtered = false;          // left out of the drawing by a chart filter (not in the file: it is written like the other series, so a file keeps every series)
};

// A kind of drawing in the plot area (c:barChart, c:lineChart, ...); a chart
// may have several (columns with a line over them).
struct ChartPlot {
    ChartType type = ChartType::Bar;
    QString element;                // the file's name for it ("barChart"), for what is drawn as Other
    ChartGrouping grouping = ChartGrouping::Clustered;
    bool horizontal = false;        // bars along the horizontal axis (c:barDir "bar"); else columns
    int gapWidth = 150;             // between bars, percent of a bar
    int overlap = 0;                // of bars in a group, percent of a bar
    bool varyColors = false;        // each point, not each series, takes a color
    bool markers = true;            // a line chart's markers (c:marker); a radar's too (its style "marker")
    bool filled = false;            // radar: the shape of each series is filled (the style "filled")
    bool stock = false;             // a line plot that is a stock chart (c:stockChart): high-low lines, up-down bars, and a mark for the close, no lines through the series; see chartStockForm
    int firstSliceAngle = 0;        // pie: degrees clockwise from twelve o'clock
    int holeSize = 50;              // doughnut: percent of the diameter
    bool lines = true;              // scatter: the points are joined (else markers only)
    // A scatter plot that is a bubble chart (c:bubbleChart): a circle for each point, its size from the series' sizes; see ChartSeries::sizes. A bubble plot has no lines and no markers.
    bool bubbles = false;
    int bubbleScale = 100;          // percent of the usual size of the largest bubble, 0 to 300
    bool showNegBubbles = false;    // bubbles of negative size are drawn (else left out)
    bool sizeAsWidth = false;       // the size is the bubble's width (else its area)
    bool bubble3D = false;          // the plot's own c:bubble3D (a series says its own; this is what a series that says none has)
    bool smooth = false;            // scatter: made with smooth lines (each series says so in the file: the kind of a plot read from a file is told from its series)
    qint64 axisIds[2] = {0, 0};     // the category (or horizontal) and the value axes it is drawn against
    // Lines and bars a line or area plot draws between its series: drop lines (from a category's highest point down to the axis), high-low lines (from its highest point to its lowest), and
    // up-down bars (between its first and last series; up when the last is higher). The file's looks for them; the up bar is white and the down bar black when it says nothing.
    bool dropLines = false, hiLowLines = false, upDownBars = false;
    ChartLine dropLine, hiLowLine, upBarLine, downBarLine;
    QColor upBarFill, downBarFill;
    int upDownGap = 150;            // percent of a bar
    QVector<ChartSeries> series;
};

struct ChartAxis {
    enum Kind { Category, Value, Date, Series };
    Kind kind = Category;
    qint64 id = 0, crossId = 0;
    QString position = QStringLiteral("b");   // "b", "t", "l", "r"
    bool deleted = false;
    bool reversed = false;          // c:orientation "maxMin"
    double logBase = 0;             // c:logBase (2 to 1000): a logarithmic scale of that base; 0: linear
    bool autoMin = true, autoMax = true;
    double min = 0, max = 0;        // when not automatic
    double majorUnit = 0, minorUnit = 0;     // 0: automatic
    bool majorGridlines = false, minorGridlines = false;
    ChartLine gridline;
    QString format = QStringLiteral("General");   // the labels' number format
    bool formatLinked = true;       // the labels take the values' own format
    ChartTitle title;
    QString labelPosition = QStringLiteral("nextTo");   // "nextTo", "low", "high", or "none"
    QString majorTick = QStringLiteral("out"), minorTick = QStringLiteral("none");   // "out", "in", "cross", "none"
    ChartLine line;
    ChartFont font;                 // of its labels
    double labelRotation = 0;       // degrees, when `hasRotation`
    bool hasRotation = false;
    QString crosses = QStringLiteral("autoZero");   // where the other axis crosses it: "autoZero", "min", "max"
    bool hasCrossesAt = false;
    double crossesAt = 0;
    int labelSkip = 0;              // every nth category label; 0: as many as fit
    bool between = true;            // a value axis: the categories sit between ticks (else on them)
    // A date axis (c:dateAx): the unit its dates are counted in and the units of its ticks ("days", "months", "years"; empty: the file says none), and whether it takes its kind from the data
    QString baseTimeUnit, majorTimeUnit, minorTimeUnit;
    bool autoKind = true;           // c:auto
    bool fromFile = false;          // read from a file: written with the axis element the file had, never turned into a date axis
    int tickMarkSkip = 0;           // every nth tick mark; 0: the usual
    ChartKept lineKept;             // of the axis line's c:spPr
    // A value axis' display units (c:dispUnits): its labels show the numbers divided by the unit. A built-in unit ("hundreds", "thousands", "tenThousands", "hundredThousands", "millions",
    // "tenMillions", "hundredMillions", "billions", "trillions"), or "custom" with `dispUnitCustom`; empty for none. `dispUnitsLabel` is the file's c:dispUnitsLbl, kept as it was written.
    QString dispUnit;
    double dispUnitCustom = 0;
    QByteArray dispUnitsLabel;
    bool dispUnitShowLabel = false;     // the unit's name is on the chart (the file has a c:dispUnitsLbl)
    // What the labels are divided by (1 for none).
    double dispUnitFactor() const;
    // The unit's name as the label shows it ("Thousands"); empty for none.
    QString dispUnitName() const;
};

struct ChartLegend {
    bool shown = false;
    QString position = QStringLiteral("r");   // "r", "l", "t", "b", "tr"
    bool overlay = false;
    ChartFont font;
    // Where the file puts the legend (c:layout's c:manualLayout), as fractions of the chart: its top left corner (`edge`), or how far it is moved from where its position puts it
    // (not `edge`); `w` and `h` are its size, 0 if the file does not give one (the entries' own).
    bool manual = false, edge = true;
    double x = 0, y = 0, w = 0, h = 0;
    QColor fill;                    // the legend's own fill; invalid for none
    ChartLine border;               // and its border
    ChartKept kept;
    QVector<QByteArray> entries;    // its c:legendEntry elements (an entry taken off the legend), as the file wrote them
};

// The data table (c:dTable): the series' values in a grid under the plot area, one column for each category, with the series' names down its left side. A chart with more categories or series
// than kChartDataTableMax is drawn without it (the file keeps it).
constexpr int kChartDataTableMax = 64;
struct ChartDataTable {
    bool present = false;
    bool horzBorder = false, vertBorder = false, outline = false, keys = false;   // the lines between the rows, between the columns, around the table, and the series' keys beside the names
    ChartLine line;                 // how the lines look
    QColor fill;                    // the table's own fill; invalid for none said
    bool noFill = false;            // the file says no fill
    ChartFont font;
    ChartKept kept;                 // of the table's c:spPr
};

struct Chart {
    QVector<ChartPlot> plots;
    QVector<ChartAxis> axes;
    ChartTitle title;
    ChartLegend legend;
    ChartDataTable dataTable;
    int style = 2;                  // c:style, 1 to 48
    calc::DateSystem dateSystem = calc::DateSystem::Date1900;   // c:date1904: the year its dates are counted from (its workbook's, for a chart that reads cells)
    bool drawTrendlines = false;    // the series' trendlines are drawn (and named in the legend); a program that has not asked for them draws a chart as it always has
    // What it is set in and drawn on, from the theme and the color map.
    QVector<QColor> palette;        // the colors series (and slices) take when the file gives none, in order
    QVector<QColor> originalPalette;    // the palette before a color scheme was chosen (empty until one is): the scheme named "default" gives it back
    QColor styleBase;               // the color the chart's style shades the series from (its styles of one color); invalid when the style colors them from the palette in turn
    QString fontFamily;
    ChartFont font;                 // c:txPr of the chart: its text, unless a part says otherwise
    QColor textColor, backgroundColor;
    // The chart was made in this program (Insert Chart, or remade from one that was): its lines that say no look are written with the look they are drawn with. A chart read
    // from a file is not, so the lines another program left unsaid stay unsaid and that program draws them its own way.
    bool madeHere = false;
    QColor styleText;               // the text color the theme gives (invalid for a chart that was not read from a theme): what a reset of the chart area gives back
    QColor background;              // the chart area's fill; invalid for none
    ChartLine border;               // the chart area's border
    QColor plotFill;                // the plot area's fill; invalid for none
    bool plotNone = false;          // the file says the plot area has no fill
    ChartLine plotBorder;
    ChartKept backgroundKept, plotKept;   // of the c:spPr of the chart area and of the plot area
    bool backgroundNone = false;    // the file says the chart area has no fill
    // The relationships of the chart part's own (xl/charts/_rels) that it names: the drawing of shapes over the chart (c:userShapes) and the workbook it was made from (c:externalData). They
    // are good only for the part they were read in: a chart put in another part has them cleared (clearPartLinks).
    QString userShapesId, externalDataId;
    // A chart that follows a pivot table (c:pivotSource): the table's name as the file writes it ("[Book.xlsx]Sheet1!Table1", or just the table's name) and the chart's format id.
    QString pivotName;
    int pivotFmtId = 0;
    QByteArray pivotSourceExt;      // the extensions of c:pivotSource other than the field buttons' (another program's pivot options, say), as the file wrote them
    QByteArray pivotFmts;           // c:pivotFmts (the looks the pivot table gave the chart's parts), as the file wrote it
    // The field buttons of a pivot chart (the file's pivot options): which kinds are shown, and the names of the fields they stand for (not in the file: the program fills the names in from the
    // table the chart follows each time it reads the chart's cells).
    struct PivotButtons {
        bool set = false;               // the file says (or the program set) which are shown
        bool filter = true, categories = true, data = true, series = true;   // the report filter, axis, value, and legend fields
        bool visible = true;            // the buttons are shown at all
        quint8 present = 0;             // which of the five elements the file wrote (bits 0 to 4: filter, categories, data, series, visible): one it did not write is not written back unless it is on
        QByteArray innerExtra;          // what else the file's pivotOptions holds, as it wrote it
        QByteArray extExtra;            // what else the file's extension holds beside pivotOptions, as it wrote it
        QStringList filterNames, categoryNames, dataNames, seriesNames;
        static bool named(const QStringList &names)
        {
            for (const QString &n : names)
                if (!n.isEmpty()) return true;
            return false;
        }
        bool any() const { return set && visible && ((filter && named(filterNames)) || (categories && named(categoryNames)) || (data && named(dataNames)) || (series && named(seriesNames))); }
    } pivotButtons;
    int pivotTable = -1;   // (not in the file) for a chart made here: the place of its table among the workbook's, so that the name above is made again from the table's name when the file is saved
    bool externalAutoUpdate = false;
    void clearPartLinks() { userShapesId.clear(); externalDataId.clear(); }
    // The plot area's place when the file fixes it, as fractions of the chart.
    bool plotManual = false, plotInner = true;
    double plotX = 0, plotY = 0, plotW = 0, plotH = 0;
    QString blanksAs = QStringLiteral("gap");   // c:dispBlanksAs: "gap", "zero", or "span"
    bool plotVisibleOnly = true;                // c:plotVisOnly: the cells in hidden rows and columns are left out
    bool pointsLeftOut = false;                 // the look of some points was more than a part may keep as the file wrote it, and is not in the model (not written back)

    // The first plot's kind; Bar for a chart with none.
    ChartType type() const { return plots.isEmpty() ? ChartType::Bar : plots.first().type; }
    // The axis with the id, or null.
    const ChartAxis *axis(qint64 id) const;
};

// The four forms of stock chart, told apart by how many series the stock plot has and, for the volume forms, the column plot of one series on the first axes before it: high, low, close
// (3 series); open, high, low, close (4); volume, high, low, close; volume, open, high, low, close. None for a chart that has no stock plot or whose stock plots fit no form (one stock plot of
// three or four series, alone or with one plot of columns of one series against another pair of value axes).
enum class ChartStockForm { None, HighLowClose, OpenHighLowClose, VolumeHighLowClose, VolumeOpenHighLowClose };
ChartStockForm chartStockForm(const Chart &chart);

// Reads a chart part (c:chartSpace). `theme` and `colors` say what the
// theme's colors and the slide's color names stand for. False, with a
// message, if the XML isn't a chart: a chart that has nothing to draw
// (no series) is still one.
bool readChart(const QByteArray &chartPartXml, const Theme &theme, const ColorMap &colors, Chart *out, QString *error = nullptr);

// How many characters of number format codes were parsed on this thread since it began (a code past what a spreadsheet allows is not parsed): a count for tests of cost.
qint64 chartFormatCharsReadForTest();
// The color the chart's style gives series number `k` of `total` when nothing sets it (the palette in turn, or shades of the style's one color).
QColor chartStyleSeriesColor(const Chart &chart, int k, int total);

// Whether a chart can have a data table: every plot is columns, lines, or areas (not bars across, scatter, pie, or a kind drawn as Other). One rule for what is drawn, what is written, and what the
// menus offer.
bool chartAllowsDataTable(const Chart &chart);

// Whether text with the look `own` is drawn bold or italic: what the look says, else what the chart's own text says, else (bold only) `partDefault`, which is what the part is drawn with when
// nothing says (kChartTitleDefaultBold for the chart title and the axis titles, off for the rest). The drawing and the Format Chart Text window both ask here.
constexpr bool kChartTitleDefaultBold = true;
bool chartTextBold(const Chart &chart, const ChartFont &own, bool partDefault);
bool chartTextItalic(const Chart &chart, const ChartFont &own);

// The largest a chart is drawn on a side, in points: the longest side a
// slide has (56 inches). A frame that asks for more is drawn this large.
constexpr double kChartMaxSide = 4032;
// The most of the text a chart keeps for a label, name, or title; real ones
// are a few dozen characters, and a longer text can't be read as a label.
constexpr int kChartMaxLabel = 256;

// The chart as SVG, `size` points across and high (at most kChartMaxSide):
// shapes, and the text as text in the chart's fonts. A chart with more to
// draw than a picture can show (tens of thousands of points) is drawn
// coarser, from every nth point, and leaves out the labels that crowd it;
// `coarser` is told whether it was.
QByteArray chartSvg(const Chart &chart, const QSizeF &size, bool *coarser = nullptr);
// How coarse chartSvg draws the chart at that size: 0 as it is, and one more for each time it is drawn again from fewer points for its picture to be within what a reader takes. (The chart is drawn to tell.)
int chartDrawnLevel(const Chart &chart, const QSizeF &size);
// The scale chartSvg draws a value axis with: its ends and the steps of its marks, whether the axis gives them or they are automatic. (On a logarithmic scale the steps are its base.)
struct ChartAxisScale {
    double min = 0, max = 1, major = 0.2, minor = 0.04;
    bool logarithmic = false;   // (an axis with a base is drawn on a linear scale all the same where its numbers have no logarithm)
};
// The scale of the value axis `axisId` in the chart drawn at that size and `level` (chartDrawnLevel); empty for an axis that has none (of categories, or of a chart that draws no such axis).
std::optional<ChartAxisScale> chartAxisScale(const Chart &chart, const QSizeF &size, qint64 axisId, int level = 0);
// The look chartSvg gives the lines of a chart (gridlines, axes, borders) that say no look of their own: kChartLineWidth points wide, in chartLineColor.
constexpr double kChartLineWidth = 0.75;
// The gray of those lines: the text's color a quarter of the way to the background.
QColor chartLineColor(const Chart &chart);
// A chart made here (madeHere), with that look written into what it leaves unsaid of its major gridlines and its axis lines: drawn the same, and saying so to a program that draws them its own way.
// (A line said to be none stays none; a radar's or a pie's axes, which draw no line unless they say so, are left as they are. Titles are left as they are.)
Chart chartWithDrawnLooks(const Chart &chart);
// That look for the major gridlines, or the line, of an axis that a person turns on in a chart read from a file: nothing says later that these were made here, so they are given it then. A line with
// a look of its own keeps it, and a chart made here is left to chartWithDrawnLooks.
void lookForNewGridlines(const Chart &chart, ChartAxis *axis);
void lookForNewAxisLine(const Chart &chart, ChartAxis *axis);

// How many times chartSvg has drawn a chart on this thread since the program began: a count for tests of cost (a chart used by many frames is drawn once).
qint64 chartSvgsMadeForTest();
// The same, drawn as a test wants to see it: gridlines and the marks of axes
// drawn one by one while the chart has this many of them (more are one path;
// the usual is 300), a line of many points drawn in paths of this many
// segments (the usual is 32; it is drawn so only if it has more than 256
// points), and markers drawn one by one while the chart has this many (more
// are one path for a series; the usual is 1,500). -1 (0 for the segments)
// leaves the usual. The picture is the same however they are set.
QByteArray chartSvgTuned(const Chart &chart, const QSizeF &size, int separateLines, int segmentsPerPath, int separateMarkers = -1);

// A number as a cell of that format code shows it ("0.0%", "#,##0", "$#,##0.00;($#,##0.00)",
// "mmm-yy"...: calc/numfmt.h); "General", or no code, shows it as short as it can be, and so
// does a code that can't show the number (a date before the first day).
// A date is counted from the year `dates` says.
QString formatChartNumber(double value, const QString &formatCode, calc::DateSystem dates = calc::DateSystem::Date1900);

} // namespace jp::office
