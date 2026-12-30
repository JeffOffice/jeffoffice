#include "sheet/chartmake.h"
#include "office/chart_write.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace jp::office::sheet {

using jp::office::Chart;
using jp::office::ChartAxis;
using jp::office::ChartGrouping;
using jp::office::ChartMarker;
using jp::office::ChartPlot;
using jp::office::ChartSeries;
using jp::office::ChartType;

namespace {

enum class Kind : quint8 { Empty, Number, Date, Text };

Kind kindAt(const ChartCells &cells, int sheet, quint32 row, quint32 col)
{
    const jp::calc::Value v = cells.value(sheet, row, col);
    if (v.isEmpty()) return Kind::Empty;
    if (v.isNumber()) {
        // a number shown with date marks is a date: its text is not its digits
        const QString t = cells.text(sheet, row, col);
        if (t.contains(QLatin1Char('/')) || t.contains(QLatin1Char(':')) || (t.contains(QLatin1Char('-')) && !t.startsWith(QLatin1Char('-')) && !t.endsWith(QLatin1Char('-')))) return Kind::Date;
        for (const QChar ch : t)
            if (ch.isLetter() && ch != QLatin1Char('E') && ch != QLatin1Char('e')) return Kind::Date;   // (a month's name)
        return Kind::Number;
    }
    if (v.isText() && v.text().isEmpty()) return Kind::Empty;
    return v.isBool() || v.isError() ? Kind::Number : Kind::Text;
}

CellRange rangeOf(quint32 r1, quint32 c1, quint32 r2, quint32 c2)
{
    CellRange r;
    r.row1 = r1;
    r.col1 = c1;
    r.row2 = r2;
    r.col2 = c2;
    r.valid = true;
    return r;
}

bool rowHasContent(const ChartCells &cells, int sheet, quint32 row, quint32 c1, quint32 c2, qint64 *budget)
{
    for (quint32 c = c1; c <= c2; ++c) {
        if (--*budget < 0) return false;
        if (!cells.value(sheet, row, c).isEmpty()) return true;
    }
    return false;
}
bool columnHasContent(const ChartCells &cells, int sheet, quint32 col, quint32 r1, quint32 r2, qint64 *budget)
{
    for (quint32 r = r1; r <= r2; ++r) {
        if (--*budget < 0) return false;
        if (!cells.value(sheet, r, col).isEmpty()) return true;
    }
    return false;
}

// The block of cells with something in them around the cell, as far as a budget of cells looked at allows.
CellRange regionAround(const ChartCells &cells, int sheet, quint32 row, quint32 col, quint32 rows, quint32 cols, quint32 maxRows = 0, quint32 maxCols = 0)
{
    quint32 r1 = row, r2 = row, c1 = col, c2 = col;
    qint64 budget = 600000;
    bool grew = true;
    while (grew && budget > 0) {
        grew = false;
        if ((!maxRows || r2 - r1 + 1 < maxRows) && r1 > 0 && rowHasContent(cells, sheet, r1 - 1, c1 > 0 ? c1 - 1 : c1, std::min(c2 + 1, cols ? cols - 1 : c2), &budget)) {
            --r1;
            grew = true;
        }
        if ((!maxRows || r2 - r1 + 1 < maxRows) && r2 + 1 < rows && rowHasContent(cells, sheet, r2 + 1, c1 > 0 ? c1 - 1 : c1, std::min(c2 + 1, cols ? cols - 1 : c2), &budget)) {
            ++r2;
            grew = true;
        }
        if ((!maxCols || c2 - c1 + 1 < maxCols) && c1 > 0 && columnHasContent(cells, sheet, c1 - 1, r1 > 0 ? r1 - 1 : r1, std::min(r2 + 1, rows ? rows - 1 : r2), &budget)) {
            --c1;
            grew = true;
        }
        if ((!maxCols || c2 - c1 + 1 < maxCols) && c2 + 1 < cols && columnHasContent(cells, sheet, c2 + 1, r1 > 0 ? r1 - 1 : r1, std::min(r2 + 1, rows ? rows - 1 : r2), &budget)) {
            ++c2;
            grew = true;
        }
    }
    return rangeOf(r1, c1, r2, c2);
}

bool plainOneCell(const CellRange &r) { return r.row1 == r.row2 && r.col1 == r.col2; }

} // namespace

QString chartRef(const QString &sheetName, const CellRange &range)
{
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z_\\\\][A-Za-z0-9_.]*$")), cellLike(QStringLiteral("^(?:[A-Za-z]{1,3}[0-9]+|[Rr][0-9]*[Cc][0-9]*|[Rr]|[Cc])$"));
    QString name = sheetName;
    if (!plain.match(name).hasMatch() || cellLike.match(name).hasMatch()) name = QLatin1Char('\'') + name.replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\'');
    auto cell = [](quint32 r, quint32 c) { return QStringLiteral("$%1$%2").arg(columnName(c)).arg(r + 1); };
    return name + QLatin1Char('!') + (plainOneCell(range) ? cell(range.row1, range.col1) : cell(range.row1, range.col1) + QLatin1Char(':') + cell(range.row2, range.col2));
}

ChartPlan planChartFrom(const QString &sheetName, const CellRange &block, bool headerRow, bool headerColumn, bool inRows, ChartKind kind)
{
    ChartPlan plan;
    plan.seriesInRows = inRows;
    if (!block.valid) return plan;
    const bool scatter = kind == ChartKind::Scatter || kind == ChartKind::ScatterLines || kind == ChartKind::ScatterSmooth;
    const quint32 r1 = block.row1 + (headerRow ? 1 : 0), c1 = block.col1 + (headerColumn ? 1 : 0);
    if (r1 > block.row2 || c1 > block.col2) return plan;
    plan.headerRow = headerRow;
    plan.headerColumn = headerColumn;
    quint32 r2 = block.row2, c2 = block.col2;
    // the points of a series: the rows (series in columns) or the columns (series in rows) of the data, at most what a chart reads
    if (!inRows) {
        if (qint64(r2) - r1 + 1 > kMaxChartSeriesCells) {
            r2 = r1 + kMaxChartSeriesCells - 1;
            plan.truncated = true;
        }
        plan.points = int(r2 - r1 + 1);
    } else {
        if (qint64(c2) - c1 + 1 > kMaxChartSeriesCells) {
            c2 = c1 + kMaxChartSeriesCells - 1;
            plan.truncated = true;
        }
        plan.points = int(c2 - c1 + 1);
    }
    int count = inRows ? int(r2 - r1 + 1) : int(c2 - c1 + 1);
    int most = std::min(kMaxMadeSeries, std::max(1, kMaxChartCells / std::max(1, plan.points)));
    if (kind == ChartKind::Pie || kind == ChartKind::Doughnut) most = 1;
    if (count > most) {
        count = most;
        if (kind != ChartKind::Pie && kind != ChartKind::Doughnut) plan.truncated = true;
        if (inRows) r2 = r1 + quint32(count) - 1;
        else c2 = c1 + quint32(count) - 1;
    }
    plan.data = rangeOf(r1, c1, r2, c2);
    for (int i = 0; i < count; ++i) {
        ChartSeriesRefs s;
        if (!inRows) {
            const quint32 c = c1 + quint32(i);
            if (headerRow) s.nameRef = chartRef(sheetName, rangeOf(block.row1, c, block.row1, c));
            s.valueRef = chartRef(sheetName, rangeOf(r1, c, r2, c));
            if (headerColumn) (scatter ? s.xRef : s.categoryRef) = chartRef(sheetName, rangeOf(r1, block.col1, r2, block.col1));
        } else {
            const quint32 r = r1 + quint32(i);
            if (headerColumn) s.nameRef = chartRef(sheetName, rangeOf(r, block.col1, r, block.col1));
            s.valueRef = chartRef(sheetName, rangeOf(r, c1, r, c2));
            if (headerRow) (scatter ? s.xRef : s.categoryRef) = chartRef(sheetName, rangeOf(block.row1, c1, block.row1, c2));
        }
        plan.series.push_back(s);
    }
    return plan;
}

CellRange chartBlockOf(const ChartCells &cells, int sheet, const CellRange &selection, bool *truncatedOut, int maxRows, int maxCols)
{
    if (truncatedOut) *truncatedOut = false;
    if (!selection.valid) return CellRange();
    quint32 rows = 0, cols = 0;
    cells.extent(sheet, &rows, &cols);
    if (rows == 0 || cols == 0) return CellRange();
    CellRange r = selection;
    r.row2 = std::min(r.row2, rows - 1);
    r.col2 = std::min(r.col2, cols - 1);
    if (r.row1 > r.row2 || r.col1 > r.col2) return CellRange();
    if (maxRows > 0 && r.row2 - r.row1 + 1 > quint32(maxRows)) r.row2 = r.row1 + quint32(maxRows) - 1;   // (cut before anything is looked at)
    if (maxCols > 0 && r.col2 - r.col1 + 1 > quint32(maxCols)) r.col2 = r.col1 + quint32(maxCols) - 1;
    if (plainOneCell(r)) {
        r = regionAround(cells, sheet, r.row1, r.col1, rows, cols, quint32(std::max(0, maxRows)), quint32(std::max(0, maxCols)));
    } else if (r.cellCount() > 4000000) {
        // a selection too large to look through cell by cell: its first part
        r.row2 = std::min<quint32>(r.row2, r.row1 + 20000);
        if (truncatedOut) *truncatedOut = true;
    }
    // leave out the empty rows and columns at the far end (a whole column goes as far as the cells do), and at the near end
    qint64 budget = 2000000;
    while (r.row2 > r.row1 && !rowHasContent(cells, sheet, r.row2, r.col1, r.col2, &budget) && budget > 0) --r.row2;
    while (r.col2 > r.col1 && !columnHasContent(cells, sheet, r.col2, r.row1, r.row2, &budget) && budget > 0) --r.col2;
    while (r.row1 < r.row2 && !rowHasContent(cells, sheet, r.row1, r.col1, r.col2, &budget) && budget > 0) ++r.row1;
    while (r.col1 < r.col2 && !columnHasContent(cells, sheet, r.col1, r.row1, r.row2, &budget) && budget > 0) ++r.col1;
    return r;
}

namespace {

// How many series a stock kind is made of.
int stockSeriesCount(ChartKind kind)
{
    switch (kind) {
    case ChartKind::StockHLC: return 3;
    case ChartKind::StockOHLC:
    case ChartKind::StockVHLC: return 4;
    default: return 5;
    }
}

} // namespace

namespace {

// The plan for a bubble chart: the first column (or row) holds the x values, and the others come in pairs, a y and a size for each series; a column left over (one alone, or the last of an odd number) is the y of a
// series with no sizes (its bubbles are all of one size). A header row (or column) of words names the series. Every selection of two or more columns (or rows) is made into a chart: the other program reads a
// selection of seven columns as rows, which helps nobody, so a selection is always read by columns (or by rows when its words run down the first column or it is three rows or fewer and wider than tall).
ChartPlan planBubbles(const ChartCells &cells, int sheet, const QString &sheetName, const CellRange &selection, int inRowsAsked)
{
    ChartPlan plan;
    auto need = [] { return QCoreApplication::translate("jp::ChartKinds", "A bubble chart needs at least two columns or rows of numbers: the x values first, then the y values of each series, each followed by its sizes. Select more cells."); };
    bool truncated = false;
    const CellRange r = chartBlockOf(cells, sheet, selection, &truncated);
    if (!r.valid) return plan;
    const quint32 n = r.row2 - r.row1 + 1, m = r.col2 - r.col1 + 1;
    if (m < 2) {
        // (one column of cells has no x and no y)
        plan.problem = need();
        return plan;
    }
    auto fits = [](quint32 count) { return count >= 2; };
    const bool colsFit = fits(m), rowsFit = fits(n);
    // words along the first row and down the first column, each without their shared corner
    quint32 rowWords = 0, rowNumbers = 0, colWords = 0, colNumbers = 0;
    for (quint32 c = r.col1 + 1; c <= r.col2 && c < r.col1 + 512; ++c) {
        const Kind k = kindAt(cells, sheet, r.row1, c);
        rowWords += k == Kind::Text;
        rowNumbers += k == Kind::Number || k == Kind::Date;
    }
    for (quint32 row = r.row1 + 1; row <= r.row2 && row < r.row1 + 512; ++row) {
        const Kind k = kindAt(cells, sheet, row, r.col1);
        colWords += k == Kind::Text;
        colNumbers += k == Kind::Number || k == Kind::Date;
    }
    bool inRows;
    if (inRowsAsked >= 0) inRows = inRowsAsked == 1;
    else if (colsFit != rowsFit) inRows = rowsFit;
    else if (colWords > 0 && colNumbers == 0 && !(rowWords > 0 && rowNumbers == 0)) inRows = true;   // (the series' names run down the first column)
    else if (rowWords > 0 && rowNumbers == 0 && !(colWords > 0 && colNumbers == 0)) inRows = false;   // (and across the first row)
    else inRows = n < m && n <= 3;   // (columns, unless the cells are three rows or fewer and wider than that: then x, y, and the sizes are rows)
    plan.seriesInRows = inRows;
    const quint32 k = (inRows ? n : m) - 1;   // the x values, and then k lines of y and sizes
    if (k < 1) {
        plan.problem = need();
        return plan;
    }
    const bool names = inRows ? (colWords > 0 && colNumbers == 0) : (rowWords > 0 && rowNumbers == 0);
    quint32 p1, p2;   // the points: rows (series down columns) or columns of the data
    if (!inRows) {
        p1 = r.row1 + (names ? 1 : 0);
        p2 = r.row2;
    } else {
        p1 = r.col1 + (names ? 1 : 0);
        p2 = r.col2;
    }
    if (p1 > p2) return plan;
    if (qint64(p2) - p1 + 1 > kMaxChartSeriesCells) {
        p2 = p1 + kMaxChartSeriesCells - 1;
        truncated = true;
    }
    plan.points = int(p2 - p1 + 1);
    plan.headerRow = inRows ? true : names;
    plan.headerColumn = inRows ? names : true;
    const int most = std::max(1, std::min(kMaxMadeSeries, kMaxChartCells / std::max(1, 3 * plan.points)));
    int made = int((k + 1) / 2);
    if (made > most) {
        made = most;
        truncated = true;
    }
    auto line = [&](quint32 at, quint32 from, quint32 to) { return inRows ? rangeOf(at, from, at, to) : rangeOf(from, at, to, at); };   // one column (or row) of the points
    const quint32 xAt = inRows ? r.row1 : r.col1, first = (inRows ? r.row1 : r.col1) + 1;
    const quint32 nameAt = inRows ? r.col1 : r.row1;
    for (int i = 0; i < made; ++i) {
        ChartSeriesRefs s;
        const quint32 yAt = first + quint32(2 * i), sizeAt = yAt + 1;
        s.xRef = chartRef(sheetName, line(xAt, p1, p2));
        s.valueRef = chartRef(sheetName, line(yAt, p1, p2));
        if (sizeAt < first + k) s.sizeRef = chartRef(sheetName, line(sizeAt, p1, p2));   // (a last column with no partner has no sizes)
        if (names) s.nameRef = chartRef(sheetName, inRows ? rangeOf(yAt, nameAt, yAt, nameAt) : rangeOf(nameAt, yAt, nameAt, yAt));
        plan.series.push_back(s);
    }
    // the cells of the data, without the x values
    plan.data = inRows ? rangeOf(r.row1 + 1, p1, r.row1 + k, p2) : rangeOf(p1, r.col1 + 1, p2, r.col1 + k);
    plan.truncated = truncated;
    return plan;
}

} // namespace

ChartPlan planChart(const ChartCells &cells, int sheet, const QString &sheetName, const CellRange &selection, ChartKind kind, int inRowsAsked)
{
    if (isBubbleKind(kind)) return planBubbles(cells, sheet, sheetName, selection, inRowsAsked);
    ChartPlan none;
    bool truncated = false;
    const CellRange r = chartBlockOf(cells, sheet, selection, &truncated);
    if (!r.valid) return none;
    const quint32 n = r.row2 - r.row1 + 1, m = r.col2 - r.col1 + 1;
    const bool scatter = kind == ChartKind::Scatter || kind == ChartKind::ScatterLines || kind == ChartKind::ScatterSmooth;

    // what the first row and column look like (only the cells that decide are looked at)
    auto kindOfCell = [&](quint32 row, quint32 col) { return kindAt(cells, sheet, row, col); };
    const bool topLeftEmpty = kindOfCell(r.row1, r.col1) == Kind::Empty;
    bool headerRow = false, headerColumn = false;
    if (n >= 2 && m >= 2 && topLeftEmpty) {
        headerRow = headerColumn = true;
    } else {
        if (n >= 2) {
            // the first row is the names when it holds words only and the rows below it have numbers
            quint32 words = 0, numbers = 0;
            const quint32 from = r.col1;
            for (quint32 c = from; c <= r.col2 && c < from + 512; ++c) {
                const Kind k = kindOfCell(r.row1, c);
                if (k == Kind::Text) ++words;
                else if (k == Kind::Number || k == Kind::Date) ++numbers;
            }
            bool below = false;
            for (quint32 c = r.col1; c <= r.col2 && c < r.col1 + 512 && !below; ++c)
                for (quint32 row = r.row1 + 1; row <= r.row2 && row < r.row1 + 64; ++row)
                    if (kindOfCell(row, c) == Kind::Number) {
                        below = true;
                        break;
                    }
            headerRow = words > 0 && numbers == 0 && below;
        }
        if (m >= 2 || scatter) {
            // the first column is the categories when it holds words or dates only
            quint32 words = 0, dates = 0, numbers = 0;
            for (quint32 row = r.row1 + (headerRow ? 1 : 0); row <= r.row2 && row < r.row1 + 4096; ++row) {
                const Kind k = kindOfCell(row, r.col1);
                if (k == Kind::Text) ++words;
                else if (k == Kind::Date) ++dates;
                else if (k == Kind::Number) ++numbers;
            }
            headerColumn = words + dates > 0 && numbers == 0;
            if (scatter && m >= 2) headerColumn = true;
            // a stock chart's first column is its days when they are numbers that rise (1, 2, 3, or 45000, 45001) and the other columns are as many as the form has series
            if (isStockKind(kind) && !headerColumn && words == 0 && dates == 0 && numbers >= 2 && int(m) - 1 == stockSeriesCount(kind)) {
                bool rising = true;
                double last = 0;
                bool first = true;
                for (quint32 row = r.row1 + (headerRow ? 1 : 0); row <= r.row2 && row < r.row1 + 4096 && rising; ++row) {
                    const jp::calc::Value v = cells.value(sheet, row, r.col1);
                    if (!v.isNumber()) continue;
                    rising = first || v.number() > last;
                    last = v.number();
                    first = false;
                }
                headerColumn = rising;
            }
        }
        // one row of words and numbers ("Total 4 5 6"): the words are the series' name
        if (n == 1 && m >= 2) headerRow = false;
    }
    if (n == 1 && m == 1) headerRow = headerColumn = false;
    // which way the series run
    const quint32 dataRows = n - (headerRow ? 1 : 0), dataCols = m - (headerColumn ? 1 : 0);
    bool inRows = inRowsAsked >= 0 ? inRowsAsked == 1 : dataCols > dataRows;
    if (scatter || isStockKind(kind)) inRows = inRowsAsked == 1;   // (a stock chart's series are its columns, whatever the shape of the cells)
    ChartPlan plan = planChartFrom(sheetName, r, headerRow, headerColumn, inRows, kind);
    plan.truncated = plan.truncated || truncated;
    if (isStockKind(kind) && headerColumn && !inRows) {
        // the first column is days when every cell of it that has something is a date
        quint32 dates = 0, others = 0;
        for (quint32 row = r.row1 + (headerRow ? 1 : 0); row <= r.row2 && row < r.row1 + 4096; ++row) {
            const Kind k = kindOfCell(row, r.col1);
            if (k == Kind::Date) ++dates;
            else if (k != Kind::Empty) ++others;
        }
        plan.dates = dates > 0 && others == 0;
    }
    return plan;
}

namespace {

ChartAxis axisOf(ChartAxis::Kind kind, qint64 id, qint64 cross, const QString &position)
{
    ChartAxis a;
    a.kind = kind;
    a.id = id;
    a.crossId = cross;
    a.position = position;
    return a;
}

constexpr qint64 kCatId = 1001, kValId = 1002, kCat2Id = 1003, kVal2Id = 1004;

// The plot a kind of chart draws its series with (no series, no axes yet).
ChartPlot plotOf(ChartKind kind)
{
    ChartPlot p;
    switch (kind) {
    case ChartKind::Column:
    case ChartKind::Combo: p.type = ChartType::Bar; break;
    case ChartKind::ColumnStacked: p.type = ChartType::Bar; p.grouping = ChartGrouping::Stacked; p.overlap = 100; break;
    case ChartKind::ColumnPercent: p.type = ChartType::Bar; p.grouping = ChartGrouping::PercentStacked; p.overlap = 100; break;
    case ChartKind::Bar: p.type = ChartType::Bar; p.horizontal = true; break;
    case ChartKind::BarStacked: p.type = ChartType::Bar; p.grouping = ChartGrouping::Stacked; p.overlap = 100; p.horizontal = true; break;
    case ChartKind::BarPercent: p.type = ChartType::Bar; p.grouping = ChartGrouping::PercentStacked; p.overlap = 100; p.horizontal = true; break;
    case ChartKind::Line: p.type = ChartType::Line; p.grouping = ChartGrouping::Standard; p.markers = false; break;
    case ChartKind::LineMarkers: p.type = ChartType::Line; p.grouping = ChartGrouping::Standard; p.markers = true; break;
    case ChartKind::LineStacked: p.type = ChartType::Line; p.grouping = ChartGrouping::Stacked; p.markers = false; break;
    case ChartKind::Area: p.type = ChartType::Area; p.grouping = ChartGrouping::Standard; break;
    case ChartKind::AreaStacked: p.type = ChartType::Area; p.grouping = ChartGrouping::Stacked; break;
    case ChartKind::Pie: p.type = ChartType::Pie; p.grouping = ChartGrouping::Standard; p.varyColors = true; break;
    case ChartKind::Doughnut: p.type = ChartType::Doughnut; p.grouping = ChartGrouping::Standard; p.varyColors = true; break;
    case ChartKind::Scatter: p.type = ChartType::Scatter; p.grouping = ChartGrouping::Standard; p.lines = false; break;
    case ChartKind::ScatterLines: p.type = ChartType::Scatter; p.grouping = ChartGrouping::Standard; p.lines = true; break;
    case ChartKind::ScatterSmooth: p.type = ChartType::Scatter; p.grouping = ChartGrouping::Standard; p.lines = true; p.smooth = true; break;
    case ChartKind::Radar: p.type = ChartType::Radar; p.grouping = ChartGrouping::Standard; p.markers = false; break;
    case ChartKind::RadarMarkers: p.type = ChartType::Radar; p.grouping = ChartGrouping::Standard; p.markers = true; break;
    case ChartKind::RadarFilled: p.type = ChartType::Radar; p.grouping = ChartGrouping::Standard; p.filled = true; break;
    case ChartKind::Bubble:
    case ChartKind::Bubble3D:
        p.type = ChartType::Scatter;
        p.grouping = ChartGrouping::Standard;
        p.lines = false;
        p.bubbles = true;
        p.bubble3D = kind == ChartKind::Bubble3D;
        break;
    case ChartKind::StockHLC:
    case ChartKind::StockVHLC:
    case ChartKind::StockOHLC:
    case ChartKind::StockVOHLC: {
        p.type = ChartType::Line;
        p.stock = true;
        p.grouping = ChartGrouping::Standard;
        p.markers = false;
        // (the high-low lines and the bars say nothing of their looks, as other programs write them: the chart draws them thin black, a rise near white and a fall dark gray)
        p.hiLowLines = true;
        p.upDownBars = kind == ChartKind::StockOHLC || kind == ChartKind::StockVOHLC;
        p.upDownGap = 150;
        break;
    }
    }
    return p;
}

// The series of a chart told in their kinds, as the stock forms need them: a stock kind on every series (the form chosen) or a column first and stock kinds after it (a stock chart as it is), the forms
// fitting the number of series. What fits is laid out for chartFromSeries (the volume a column, the prices stock on the second axes, their kind by their number); what does not is made lines.
QVector<SeriesKind> resolveStock(const QVector<SeriesKind> &in, int count)
{
    QVector<SeriesKind> out;
    bool any = false;
    for (int i = 0; i < count; ++i) {
        out << in.value(i, SeriesKind{ChartKind::Column, false});
        any = any || isStockKind(out.last().kind);
    }
    if (!any) return out;
    const ChartKind lead = out[0].kind;
    const bool volume = lead == ChartKind::StockVHLC || lead == ChartKind::StockVOHLC || !isStockKind(lead);
    const int first = volume ? 1 : 0, prices = count - first;
    bool fits = prices == 3 || prices == 4;
    if (volume && !isStockKind(lead)) fits = fits && lead == ChartKind::Column && !out[0].secondary;
    for (int i = first; i < count && fits; ++i) fits = isStockKind(out[i].kind);
    if (fits) {
        const ChartKind declared = out[first].kind;
        const bool oneOfFour = declared == ChartKind::StockHLC || declared == ChartKind::StockVHLC;
        fits = oneOfFour == (prices == 3);
    }
    for (int i = 0; i < count; ++i) {
        if (!fits) {
            if (isStockKind(out[i].kind)) out[i] = SeriesKind{ChartKind::Line, false};
            continue;
        }
        out[i] = i < first ? SeriesKind{ChartKind::Column, false} : SeriesKind{prices == 3 ? ChartKind::StockHLC : ChartKind::StockOHLC, volume};
    }
    return out;
}

bool samePlot(const ChartPlot &a, const ChartPlot &b)
{
    return a.type == b.type && a.grouping == b.grouping && a.horizontal == b.horizontal && a.markers == b.markers && a.lines == b.lines && a.smooth == b.smooth && a.filled == b.filled && a.stock == b.stock && a.upDownBars == b.upDownBars && a.bubbles == b.bubbles && a.bubble3D == b.bubble3D;
}

int rankOf(ChartType t)
{
    switch (t) {
    case ChartType::Area: return 0;
    case ChartType::Bar:
    case ChartType::Other: return 1;
    case ChartType::Line: return 2;
    default: return 3;
    }
}

} // namespace

Chart chartFromSeries(const QVector<ChartSeries> &series, const QVector<SeriesKind> &kindsAsked, const jp::office::Theme &theme, const Chart *like)
{
    const QVector<SeriesKind> kinds = resolveStock(kindsAsked, std::min(int(series.size()), kMaxMadeSeries));
    Chart c = jp::office::blankChart(theme);
    c.background = QColor(Qt::white);
    c.border.set = true;
    c.border.color = QColor(0xD9, 0xD9, 0xD9);
    c.border.width = 0.75;
    c.style = 2;
    c.madeHere = like ? like->madeHere : true;   // (a chart remade from one keeps where that one came from)
    if (like) {
        // the colors a series takes are the chart's own (its style's, or the scheme chosen for it), the same ones a reset gives back
        if (!like->palette.isEmpty()) c.palette = like->palette;
        c.originalPalette = like->originalPalette;
        c.styleBase = like->styleBase;
        c.dateSystem = like->dateSystem;
    }
    const int count = std::min(int(series.size()), kMaxMadeSeries);
    // the plots: one for each kind of drawing (and each side), the areas first and the lines over the bars
    struct Group {
        ChartPlot plot;
        bool secondary = false;
    };
    QVector<Group> groups;
    const bool onlyPie = count > 0 && kinds.value(0).kind != ChartKind::Combo && (plotOf(kinds.value(0).kind).type == ChartType::Pie || plotOf(kinds.value(0).kind).type == ChartType::Doughnut);
    // (a radar holds only radar, all of one look: the first series' kind)
    const bool onlyRadar = count > 0 && kinds.value(0).kind != ChartKind::Combo && plotOf(kinds.value(0).kind).type == ChartType::Radar;
    // (and so is a bubble chart: of one look, the first series' kind)
    const bool onlyBubble = count > 0 && kinds.value(0).kind != ChartKind::Combo && plotOf(kinds.value(0).kind).bubbles;
    bool stockLike = false, newVolume = false;   // the chart this one is made from has a stock plot, and this one is a volume form
    if (like)
        for (const ChartPlot &lp : like->plots) stockLike = stockLike || lp.stock;
    for (const SeriesKind &k : kinds) newVolume = newVolume || (k.kind == ChartKind::StockHLC || k.kind == ChartKind::StockOHLC);
    newVolume = newVolume && kinds.value(0).kind == ChartKind::Column;
    bool anyOther = false, anyHorizontal = false;
    for (int i = 0; i < count; ++i) {
        const ChartPlot p = plotOf(kinds.value(i).kind);
        if (p.type == ChartType::Pie || p.type == ChartType::Doughnut) continue;
        anyOther = true;
        if (p.horizontal) anyHorizontal = true;
    }
    for (int i = 0; i < count; ++i) {
        SeriesKind k = kinds.value(i, SeriesKind{ChartKind::Column, false});
        ChartPlot p = plotOf(k.kind);
        const bool pie = p.type == ChartType::Pie || p.type == ChartType::Doughnut;
        if (onlyPie && !pie) k.kind = kinds.value(0).kind, p = plotOf(k.kind);   // (a pie holds only pie)
        if (!onlyPie && pie) p = plotOf(ChartKind::Column);
        if (onlyRadar) k.kind = kinds.value(0).kind, p = plotOf(k.kind), k.secondary = false;
        else if (p.type == ChartType::Radar) p = plotOf(ChartKind::Column);
        if (onlyBubble) k.kind = kinds.value(0).kind, p = plotOf(k.kind), k.secondary = false;
        else if (p.bubbles) p = plotOf(ChartKind::Column);
        if (p.horizontal && count > 1) {
            // bars across mix with nothing: with other kinds they are columns
            bool others = false;
            for (int j = 0; j < count; ++j)
                if (!plotOf(kinds.value(j).kind).horizontal) others = true;
            if (others) p = plotOf(p.grouping == ChartGrouping::Stacked ? ChartKind::ColumnStacked : p.grouping == ChartGrouping::PercentStacked ? ChartKind::ColumnPercent : ChartKind::Column);
        }
        int at = -1;
        for (int g = 0; g < groups.size(); ++g)
            if (samePlot(groups[g].plot, p) && groups[g].secondary == (k.secondary && !onlyPie)) at = g;
        if (at < 0) {
            groups.push_back(Group{p, k.secondary && !onlyPie});
            at = int(groups.size()) - 1;
        }
        ChartSeries s = series[i];
        if (s.color.isValid() == false || !s.colorFromFile) {
            s.color = chartStyleSeriesColor(c, i, count);
            s.colorFromFile = true;
        }
        if (p.type == ChartType::Scatter) s.smooth = p.lines && p.smooth;
        if (p.bubbles) s.bubble3D = p.bubble3D;
        if (p.stock) {
            // a stock chart's series are not joined; the close has a dot where there are no bars (3 points, 5 with a volume), and nothing else has a mark
            const bool withVolume = kinds.value(0).kind == ChartKind::Column;
            const int price = i - (withVolume ? 1 : 0), prices = p.upDownBars ? 4 : 3;
            s.outline = ChartLine();
            s.outline.set = s.outline.none = true;
            s.marker = ChartMarker();
            s.marker.size = withVolume ? 5 : 3;
            s.marker.symbol = !p.upDownBars && price == prices - 1 ? ChartMarker::Dot : ChartMarker::None;
            s.smooth = false;
        } else if (like && stockLike) {
            s.outline = ChartLine();   // (what a stock chart's series said of their lines and marks belongs to it)
            s.marker = ChartMarker();
        }
        if (p.stock) {
        } else if ((p.type == ChartType::Line || p.type == ChartType::Radar) && !p.markers) s.marker.symbol = ChartMarker::None;
        else if (s.marker.symbol == ChartMarker::None) s.marker.symbol = ChartMarker::Auto;
        groups[at].plot.series << s;
    }
    std::stable_sort(groups.begin(), groups.end(), [](const Group &a, const Group &b) { return a.secondary == b.secondary ? rankOf(a.plot.type) < rankOf(b.plot.type) : !a.secondary; });
    bool anySecondary = false;
    for (const Group &g : groups) anySecondary = anySecondary || g.secondary;
    Q_UNUSED(anyOther);
    Q_UNUSED(anyHorizontal);
    const ChartType first = groups.isEmpty() ? ChartType::Bar : groups.first().plot.type;
    const bool noAxes = first == ChartType::Pie || first == ChartType::Doughnut;
    const bool horizontal = !groups.isEmpty() && groups.first().plot.horizontal;
    bool scatterOnly = !groups.isEmpty();
    for (const Group &g : groups) scatterOnly = scatterOnly && g.plot.type == ChartType::Scatter;
    for (Group &g : groups) {
        if (!noAxes) {
            g.plot.axisIds[0] = g.secondary ? kCat2Id : kCatId;
            g.plot.axisIds[1] = g.secondary ? kVal2Id : kValId;
        } else {
            g.plot.axisIds[0] = g.plot.axisIds[1] = 0;
        }
        c.plots << g.plot;
    }
    if (!noAxes) {
        ChartAxis cat = axisOf(scatterOnly ? ChartAxis::Value : ChartAxis::Category, kCatId, kValId, horizontal ? QStringLiteral("l") : QStringLiteral("b"));
        ChartAxis val = axisOf(ChartAxis::Value, kValId, kCatId, horizontal ? QStringLiteral("b") : QStringLiteral("l"));
        val.majorGridlines = true;
        if (scatterOnly) cat.between = false;
        if (first == ChartType::Radar) cat.majorGridlines = true;   // (the spokes)
        if (!groups.isEmpty() && groups.first().plot.grouping == ChartGrouping::PercentStacked) {
            val.format = QStringLiteral("0%");
            val.formatLinked = false;
        }
        // (a stock chart of days: the categories are on a date axis, by the day, as the common programs make it)
        bool stockOfDays = false;
        for (const Group &g : groups) stockOfDays = stockOfDays || (g.plot.stock && !g.plot.series.isEmpty() && g.plot.series.first().categoryRefNumeric);
        const auto asDays = [&](ChartAxis &a) {
            if (!stockOfDays) return;
            a.kind = ChartAxis::Date;
            a.baseTimeUnit = QStringLiteral("days");
            a.format = QStringLiteral("m/d/yyyy");
            a.formatLinked = false;   // (the days are shown as month, day, and year whatever the cells show: a day with no cell, a weekend, is labeled the same way)
        };
        asDays(cat);
        c.axes << cat << val;
        if (anySecondary) {
            ChartAxis cat2 = axisOf(ChartAxis::Category, kCat2Id, kVal2Id, QStringLiteral("b"));
            cat2.deleted = true;
            asDays(cat2);
            ChartAxis val2 = axisOf(ChartAxis::Value, kVal2Id, kCat2Id, QStringLiteral("r"));
            val2.crosses = QStringLiteral("max");
            c.axes << cat2 << val2;
        }
    }
    const bool pieLike = noAxes;
    if (count == 1 && !scatterOnly) {
        c.title.present = true;
        c.title.automatic = true;
        c.title.text = QCoreApplication::translate("Chart", "Chart Title");
    }
    c.legend.shown = count > 1 || pieLike;
    c.legend.position = pieLike ? QStringLiteral("r") : QStringLiteral("b");
    if (like) {
        // what the person set on the chart stays: its words, where things are, how the page looks
        c.title = like->title;
        if (c.title.automatic && count != 1) {
            c.title.automatic = false;   // (a title named for the one series is only a title when there are more)
            c.title.text = QCoreApplication::translate("Chart", "Chart Title");
        }
        c.legend = like->legend;
        if (pieLike != (like->type() == ChartType::Pie || like->type() == ChartType::Doughnut)) c.legend.position = pieLike ? QStringLiteral("r") : QStringLiteral("b");
        c.legend.shown = like->legend.shown;
        c.background = like->background;
        c.border = like->border;
        c.plotFill = like->plotFill;
        c.plotNone = like->plotNone;
        c.plotBorder = like->plotBorder;
        c.font = like->font;
        c.textColor = like->textColor;
        c.styleText = like->styleText;
        c.style = like->style;
        c.blanksAs = like->blanksAs;
        c.plotVisibleOnly = like->plotVisibleOnly;
        // (the lines the old chart had: what it left unsaid of their look stays so)
        QSet<qint64> keptGridlines, keptLines;
        if (!noAxes && !like->axes.isEmpty()) {
            // the first pair of axes: the titles, gridlines, scale, and numbers the old first pair had (the horizontal one is the one along the bottom or, for bars, the vertical one is the categories')
            const ChartPlot &lp = like->plots.isEmpty() ? ChartPlot() : like->plots.first();
            const ChartAxis *oldCat = like->axis(lp.axisIds[0]), *oldVal = like->axis(lp.axisIds[1]);
            const bool oldHorizontal = lp.horizontal;
            // (the spokes and rings of a radar are not the gridlines of the other kinds: a chart changed to or from radar takes the new kind's own)
            const bool keepGridlines = (lp.type == ChartType::Radar) == (first == ChartType::Radar);
            for (ChartAxis &a : c.axes) {
                const bool isCat = a.id == kCatId, isVal = a.id == kValId;
                if (!isCat && !isVal) continue;
                const ChartAxis *old = isCat ? oldCat : oldVal;
                if (!old) continue;
                // titles and gridlines belong to the side of the chart (across or up) they are on
                const bool sameSide = oldHorizontal == horizontal;
                const ChartAxis *source = sameSide ? old : (isCat ? oldVal : oldCat);
                if (!source) continue;
                a.title = source->title;
                if (keepGridlines) {
                    a.majorGridlines = source->majorGridlines;
                    a.minorGridlines = source->minorGridlines;
                    a.gridline = source->gridline;
                    keptGridlines.insert(a.id);
                }
                a.deleted = source->deleted;
                a.font = source->font;
                a.line = source->line;
                if (lp.type != ChartType::Radar) keptLines.insert(a.id);   // (a radar draws no line for its axes)
                // (the scale of the prices is not the volume's: a chart changed to or from a volume form takes the new kind's own)
                const bool likeVolume = stockLike && like->plots.size() > 1;
                if (isVal && source->kind == ChartAxis::Value && a.kind == ChartAxis::Value && !likeVolume && !newVolume) {
                    a.autoMin = source->autoMin;
                    a.autoMax = source->autoMax;
                    a.min = source->min;
                    a.max = source->max;
                    a.majorUnit = source->majorUnit;
                    if (c.plots.value(0).grouping != ChartGrouping::PercentStacked) {
                        a.format = source->format;
                        a.formatLinked = source->formatLinked;
                    }
                }
            }
        }
        // the lines this kind has and the old one had not are new
        for (ChartAxis &a : c.axes) {
            if (a.majorGridlines && !keptGridlines.contains(a.id)) jp::office::lookForNewGridlines(c, &a);
            const bool second = a.id == kCat2Id || a.id == kVal2Id;
            if (!a.deleted && !keptLines.contains(a.id) && !(second && like->axes.size() > 2)) jp::office::lookForNewAxisLine(c, &a);
        }
    }
    return c;
}

Chart makeChart(ChartKind kind, const ChartPlan &plan, const jp::office::Theme &theme, int slices)
{
    QVector<ChartSeries> series;
    QVector<SeriesKind> kinds;
    const int count = int(plan.series.size());
    const bool combo = kind == ChartKind::Combo && count >= 2;
    for (int i = 0; i < count; ++i) {
        ChartSeries s;
        s.name = QCoreApplication::translate("Chart", "Series%1").arg(i + 1);
        s.nameRef = plan.series[i].nameRef;
        s.categoryRef = plan.series[i].categoryRef;
        s.valueRef = plan.series[i].valueRef;
        s.xRef = plan.series[i].xRef;
        s.sizeRef = plan.series[i].sizeRef;
        s.categoryRefNumeric = plan.dates && isStockKind(kind);   // (the days of a stock chart are numbers: the chart is spaced by the day)
        if (s.categoryRefNumeric) s.categoryFormat = QStringLiteral("m/d/yyyy");
        series << s;
        // a combo: columns, and the last series a line on a second pair of axes
        kinds << (combo && i == count - 1 ? SeriesKind{ChartKind::LineMarkers, true} : SeriesKind{kind == ChartKind::Combo ? ChartKind::Column : kind, false});
    }
    Chart c = chartFromSeries(series, kinds, theme, nullptr);
    if (!c.plots.isEmpty() && (c.plots[0].type == ChartType::Pie || c.plots[0].type == ChartType::Doughnut) && !c.plots[0].series.isEmpty()) {
        // each slice its own color
        for (int k = 0; k < std::min(256, slices); ++k) c.plots[0].series[0].pointColors.insert(k, c.palette.isEmpty() ? QColor(0x44, 0x72, 0xC4) : c.palette.value(k % c.palette.size()));
    }
    return c;
}

ChartKind kindOfPlot(const ChartPlot &p)
{
    const bool stacked = p.grouping == ChartGrouping::Stacked, percent = p.grouping == ChartGrouping::PercentStacked;
    switch (p.type) {
    case ChartType::Bar:
    case ChartType::Other:
        if (p.horizontal) return percent ? ChartKind::BarPercent : stacked ? ChartKind::BarStacked : ChartKind::Bar;
        return percent ? ChartKind::ColumnPercent : stacked ? ChartKind::ColumnStacked : ChartKind::Column;
    case ChartType::Line: {
        if (p.stock) {
            int drawn = 0;
            for (const ChartSeries &s : p.series) drawn += !s.filtered;
            return drawn == 4 ? ChartKind::StockOHLC : ChartKind::StockHLC;
        }
        return stacked ? ChartKind::LineStacked : p.markers ? ChartKind::LineMarkers : ChartKind::Line;
    }
    case ChartType::Area: return stacked || percent ? ChartKind::AreaStacked : ChartKind::Area;
    case ChartType::Pie: return ChartKind::Pie;
    case ChartType::Doughnut: return ChartKind::Doughnut;
    case ChartType::Radar: return p.filled ? ChartKind::RadarFilled : p.markers ? ChartKind::RadarMarkers : ChartKind::Radar;
    case ChartType::Scatter: {
        if (p.bubbles) {
            bool shaded = !p.series.isEmpty();
            for (const ChartSeries &s : p.series) shaded = shaded && s.bubble3D;
            return shaded ? ChartKind::Bubble3D : ChartKind::Bubble;
        }
        if (!p.lines) return ChartKind::Scatter;
        bool smooth = p.smooth || !p.series.isEmpty();
        for (const ChartSeries &s : p.series) smooth = smooth && s.smooth;
        return smooth ? ChartKind::ScatterSmooth : ChartKind::ScatterLines;
    }
    }
    return ChartKind::Column;
}

ChartKind kindOfChart(const Chart &chart)
{
    if (chart.plots.isEmpty()) return ChartKind::Column;
    switch (chartStockForm(chart)) {
    case ChartStockForm::VolumeHighLowClose: return ChartKind::StockVHLC;
    case ChartStockForm::VolumeOpenHighLowClose: return ChartKind::StockVOHLC;
    default: break;
    }
    if (chart.plots.size() > 1) return ChartKind::Combo;
    return kindOfPlot(chart.plots.first());
}

QVector<ChartKind> recommendChartKinds(const ChartCells &cells, int sheet, const ChartPlan &plan)
{
    QVector<ChartKind> out;
    const int n = int(plan.series.size());
    if (n == 0 || !plan.data.valid) return out;
    const bool labels = plan.seriesInRows ? plan.headerRow : plan.headerColumn;
    // the first series' values (the first column of the data, or its first row)
    QVector<double> first;
    bool allNumbers = true;
    const quint32 steps = plan.seriesInRows ? plan.data.col2 - plan.data.col1 + 1 : plan.data.row2 - plan.data.row1 + 1;
    for (quint32 i = 0; i < steps && i < 64; ++i) {
        const jp::calc::Value v = plan.seriesInRows ? cells.value(sheet, plan.data.row1, plan.data.col1 + i) : cells.value(sheet, plan.data.row1 + i, plan.data.col1);
        if (v.isNumber()) first.append(v.number());
        else if (!v.isEmpty()) allNumbers = false;
    }
    bool positive = allNumbers && !first.isEmpty();
    for (double d : first) positive = positive && d >= 0;
    // dates for the labels: numbers shown as dates
    bool dates = false;
    if (labels) {
        const quint32 r = plan.seriesInRows ? plan.data.row1 - 1 : plan.data.row1;
        const quint32 c = plan.seriesInRows ? plan.data.col1 : plan.data.col1 - 1;
        dates = kindAt(cells, sheet, r, c) == Kind::Date;
    }
    const int points = plan.points;
    auto add = [&](ChartKind k) {
        if (!out.contains(k) && out.size() < 6) out.append(k);
    };
    if (!labels && n >= 2 && points >= 5) add(ChartKind::Scatter);
    add(ChartKind::Column);
    if (dates || points >= 6) add(dates ? ChartKind::LineMarkers : ChartKind::Line);
    if (n == 1 && positive && points >= 2 && points <= 8 && labels) add(ChartKind::Pie);
    if (points <= 12 && !dates) add(ChartKind::Bar);
    if (n >= 2) add(ChartKind::ColumnStacked);
    if (dates || (n >= 2 && points >= 4)) add(ChartKind::Area);
    if (n >= 2 && points <= 12 && !dates) add(ChartKind::ColumnPercent);
    if (!labels || n == 1) add(ChartKind::Line);
    return out;
}

bool isBubbleKind(ChartKind kind) { return kind == ChartKind::Bubble || kind == ChartKind::Bubble3D; }

bool isStockKind(ChartKind kind) { return kind == ChartKind::StockHLC || kind == ChartKind::StockOHLC || kind == ChartKind::StockVHLC || kind == ChartKind::StockVOHLC; }

QString stockProblem(ChartKind kind, int seriesCount)
{
    switch (kind) {
    case ChartKind::StockHLC:
        if (seriesCount == 3) break;
        return QCoreApplication::translate("jp::ChartKinds", "A high-low-close chart needs exactly three series, in this order: high, low, and close. Select the cells again, with one column or row for each, in that order.");
    case ChartKind::StockOHLC:
        if (seriesCount == 4) break;
        return QCoreApplication::translate("jp::ChartKinds", "An open-high-low-close chart needs exactly four series, in this order: open, high, low, and close. Select the cells again, with one column or row for each, in that order.");
    case ChartKind::StockVHLC:
        if (seriesCount == 4) break;
        return QCoreApplication::translate("jp::ChartKinds", "A volume-high-low-close chart needs exactly four series, in this order: volume, high, low, and close. Select the cells again, with one column or row for each, in that order.");
    case ChartKind::StockVOHLC:
        if (seriesCount == 5) break;
        return QCoreApplication::translate("jp::ChartKinds", "A volume-open-high-low-close chart needs exactly five series, in this order: volume, open, high, low, and close. Select the cells again, with one column or row for each, in that order.");
    default: break;
    }
    return QString();
}

} // namespace jp::office::sheet
