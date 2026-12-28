#include "sheet/chartops.h"
#include "sheet/chartembed.h"
#include "sheet/chartmake.h"

#include "office/chart_write.h"

#include <QCoreApplication>
#include <QLocale>
#include <algorithm>
#include <cmath>
#include <limits>

namespace jp::office::sheet {

// (The words here keep the context "jp::write::Pictures" they had when only the word processor made charts, so their translations stay.)
namespace {

ChartKind kindOfForm(ChartForm form)
{
    using K = ChartKind;
    switch (form) {
    case ChartForm::Column: return K::Column;
    case ChartForm::ColumnStacked: return K::ColumnStacked;
    case ChartForm::ColumnPercent: return K::ColumnPercent;
    case ChartForm::Bar: return K::Bar;
    case ChartForm::BarStacked: return K::BarStacked;
    case ChartForm::Line: return K::Line;
    case ChartForm::LineMarkers: return K::LineMarkers;
    case ChartForm::Pie: return K::Pie;
    case ChartForm::Doughnut: return K::Doughnut;
    case ChartForm::Area: return K::Area;
    case ChartForm::AreaStacked: return K::AreaStacked;
    case ChartForm::Scatter: return K::Scatter;
    case ChartForm::Radar: return K::Radar;
    case ChartForm::RadarMarkers: return K::RadarMarkers;
    case ChartForm::RadarFilled: return K::RadarFilled;
    case ChartForm::StockHighLowClose: return K::StockHLC;
    case ChartForm::StockOpenHighLowClose: return K::StockOHLC;
    case ChartForm::StockVolumeHighLowClose: return K::StockVHLC;
    case ChartForm::StockVolumeOpenHighLowClose: return K::StockVOHLC;
    case ChartForm::Bubble: return K::Bubble;
    case ChartForm::Bubble3D: return K::Bubble3D;
    }
    return K::Column;
}

ChartForm formOfKind(ChartKind kind)
{
    using K = ChartKind;
    switch (kind) {
    case K::ColumnStacked: return ChartForm::ColumnStacked;
    case K::ColumnPercent: return ChartForm::ColumnPercent;
    case K::Bar:
    case K::BarPercent: return ChartForm::Bar;
    case K::BarStacked: return ChartForm::BarStacked;
    case K::Line:
    case K::LineStacked: return ChartForm::Line;
    case K::LineMarkers: return ChartForm::LineMarkers;
    case K::Pie: return ChartForm::Pie;
    case K::Doughnut: return ChartForm::Doughnut;
    case K::Area: return ChartForm::Area;
    case K::AreaStacked: return ChartForm::AreaStacked;
    case K::Scatter:
    case K::ScatterLines:
    case K::ScatterSmooth: return ChartForm::Scatter;
    case K::Radar: return ChartForm::Radar;
    case K::RadarMarkers: return ChartForm::RadarMarkers;
    case K::RadarFilled: return ChartForm::RadarFilled;
    case K::StockHLC: return ChartForm::StockHighLowClose;
    case K::StockOHLC: return ChartForm::StockOpenHighLowClose;
    case K::StockVHLC: return ChartForm::StockVolumeHighLowClose;
    case K::StockVOHLC: return ChartForm::StockVolumeOpenHighLowClose;
    case K::Bubble: return ChartForm::Bubble;
    case K::Bubble3D: return ChartForm::Bubble3D;
    default: return ChartForm::Column;
    }
}

// The series of a chart from the data: each its name, the categories, and its numbers. A scatter's categories are its x numbers (or 1, 2, 3 for words).
QVector<ChartSeries> seriesOfData(const ChartData &data, bool scatter, bool bubbles = false)
{
    QVector<ChartSeries> out;
    QVector<double> xs;
    if (scatter || bubbles) {
        for (int i = 0; i < data.categories.size(); ++i) {
            bool ok = false;
            const double v = data.categories[i].toDouble(&ok);
            xs << (ok && std::isfinite(v) ? v : double(i + 1));
        }
    }
    for (int s = 0; s < data.values.size(); ++s) {
        ChartSeries series;
        series.name = data.seriesNames.value(s, QCoreApplication::translate("jp::write::Pictures", "Series %1").arg(s + 1));
        series.categories = data.categories;
        series.values = data.values[s];
        series.xValues = xs;
        if (bubbles) {
            // (a bubble chart's lists come in pairs: the y numbers, then the sizes of the same series)
            if (s + 1 < data.values.size()) series.sizes = data.values[++s];
        }
        out << series;
    }
    return out;
}

bool isBubbleForm(ChartForm form) { return form == ChartForm::Bubble || form == ChartForm::Bubble3D; }

// The lists a chart's series make as data: a bubble chart's series each as two, the y numbers and the sizes.
void dataOfSeries(const QVector<ChartSeries> &series, bool bubbles, ChartData *out)
{
    for (const ChartSeries &s : series) {
        out->seriesNames << s.name;
        out->values << s.values;
        if (!bubbles) continue;
        QVector<double> sizes = s.sizes;
        if (s.sizes.isEmpty() && s.sizeRef.isEmpty()) sizes = QVector<double>(s.values.size(), 1.0);   // (a series with no sizes has bubbles of one size)
        sizes.resize(s.values.size(), std::numeric_limits<double>::quiet_NaN());
        out->seriesNames << QCoreApplication::translate("jp::write::Pictures", "%1 size").arg(s.name);
        out->values << sizes;
    }
}

// The categories the grid shows for a chart's series: the first series' (a scatter's x numbers are its categories); for a chart that has none, the places 1, 2, 3 it labels its points with, when its
// series all have as many values.
QStringList gridCategories(const QVector<ChartSeries> &series)
{
    QStringList out = series.first().categories;
    if (out.isEmpty())
        for (double x : series.first().xValues) out << chartNumberText(x);
    if (!out.isEmpty()) return out;
    const qsizetype n = series.first().values.size();
    for (const ChartSeries &s : series)
        if (s.values.size() != n) return out;
    for (qsizetype i = 1; i <= n && i <= kMostChartCategories + 1; ++i) out << QString::number(i);
    return out;
}

// A chart made again from its series keeps the links to the parts it came with (the workbook it was made from, the shapes over it), which the part's relationships name.
void keepPartLinks(Chart &chart, const Chart &like)
{
    chart.userShapesId = like.userShapesId;
    chart.externalDataId = like.externalDataId;
    chart.externalAutoUpdate = like.externalAutoUpdate;
}

} // namespace

const QVector<ChartForm> &chartForms()
{
    static const QVector<ChartForm> forms = {ChartForm::Column, ChartForm::ColumnStacked, ChartForm::ColumnPercent, ChartForm::Bar, ChartForm::BarStacked, ChartForm::Line, ChartForm::LineMarkers,
                                             ChartForm::Pie, ChartForm::Doughnut, ChartForm::Area, ChartForm::AreaStacked, ChartForm::Scatter,
                                             ChartForm::Radar, ChartForm::RadarMarkers, ChartForm::RadarFilled,
                                             ChartForm::StockHighLowClose, ChartForm::StockOpenHighLowClose, ChartForm::StockVolumeHighLowClose, ChartForm::StockVolumeOpenHighLowClose,
                                             ChartForm::Bubble, ChartForm::Bubble3D};
    return forms;
}

ChartData sampleChartData()
{
    ChartData d;
    d.categories = {QCoreApplication::translate("jp::write::Pictures", "Category 1"), QCoreApplication::translate("jp::write::Pictures", "Category 2"), QCoreApplication::translate("jp::write::Pictures", "Category 3")};
    d.seriesNames = {QCoreApplication::translate("jp::write::Pictures", "Series 1"), QCoreApplication::translate("jp::write::Pictures", "Series 2")};
    d.values = {{4.3, 2.5, 3.5}, {2.4, 4.4, 1.8}};
    return d;
}

ChartData sampleChartData(ChartForm form)
{
    ChartData d = sampleChartData();
    if (isBubbleForm(form)) {
        // four bubbles of two series: their x numbers, then each series' y numbers and sizes
        const QString first = QCoreApplication::translate("jp::write::Pictures", "Series %1").arg(1), second = QCoreApplication::translate("jp::write::Pictures", "Series %1").arg(2);
        d.categories = {QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("4")};
        d.seriesNames = {first, QCoreApplication::translate("jp::write::Pictures", "%1 size").arg(first), second, QCoreApplication::translate("jp::write::Pictures", "%1 size").arg(second)};
        d.values = {QVector<double>{3, 6, 2, 5}, QVector<double>{10, 30, 20, 40}, QVector<double>{5, 3, 6, 2}, QVector<double>{35, 15, 45, 25}};
        return d;
    }
    if (form != ChartForm::StockHighLowClose && form != ChartForm::StockOpenHighLowClose && form != ChartForm::StockVolumeHighLowClose && form != ChartForm::StockVolumeOpenHighLowClose) return d;
    const bool volume = form == ChartForm::StockVolumeHighLowClose || form == ChartForm::StockVolumeOpenHighLowClose;
    const bool open = form == ChartForm::StockOpenHighLowClose || form == ChartForm::StockVolumeOpenHighLowClose;
    d.categories = {QCoreApplication::translate("jp::write::Pictures", "Day 1"), QCoreApplication::translate("jp::write::Pictures", "Day 2"), QCoreApplication::translate("jp::write::Pictures", "Day 3"), QCoreApplication::translate("jp::write::Pictures", "Day 4")};
    d.seriesNames.clear();
    d.values.clear();
    if (volume) d.seriesNames << QCoreApplication::translate("jp::write::Pictures", "Volume"), d.values << QVector<double>{5300, 7100, 4600, 6200};
    if (open) d.seriesNames << QCoreApplication::translate("jp::write::Pictures", "Open"), d.values << QVector<double>{44, 45, 48, 47};
    d.seriesNames << QCoreApplication::translate("jp::write::Pictures", "High") << QCoreApplication::translate("jp::write::Pictures", "Low") << QCoreApplication::translate("jp::write::Pictures", "Close");
    d.values << QVector<double>{46, 49, 50, 49} << QVector<double>{43, 44, 46, 45} << QVector<double>{45, 48, 47, 48};
    return d;
}

bool chartDataIsUsable(const ChartData &data)
{
    if (data.categories.isEmpty() || data.values.isEmpty() || data.categories.size() > kMostChartCategories || data.values.size() > kMostChartSeries) return false;
    for (const QVector<double> &v : data.values) {
        if (v.size() != data.categories.size()) return false;
        for (double x : v)
            if (!std::isfinite(x) || std::abs(x) > 1e15) return false;
    }
    return true;
}

QString chartDataRefusal(const ChartData &data)
{
    if (chartDataIsUsable(data)) return QString();
    bool anyNumber = false;
    for (const QVector<double> &v : data.values) anyNumber = anyNumber || !v.isEmpty();
    if (!anyNumber) return QCoreApplication::translate("jp::ChartData", "The file stores no numbers for this chart, so it is shown empty, and its numbers can't be typed in here.");
    if (data.categories.size() > kMostChartCategories || data.values.size() > kMostChartSeries)
        return QCoreApplication::translate("jp::ChartData", "This chart has more than %1 series or %2 points, so its numbers can't be changed here.").arg(kMostChartSeries).arg(kMostChartCategories);
    for (const QVector<double> &v : data.values)
        if (v.size() != data.categories.size()) return QCoreApplication::translate("jp::ChartData", "The series of this chart are of unequal length, so its numbers can't be changed here.");
    return QCoreApplication::translate("jp::ChartData", "Some values of this chart are not numbers, or are larger than 1,000,000,000,000,000, so its numbers can't be changed here.");
}

QString chartNumberText(double value) { return QLocale::c().toString(value, 'g', QLocale::FloatingPointShortest); }

QString cleanChartText(const QString &text, int limit)
{
    QString clean;
    clean.reserve(int(std::min<qsizetype>(text.size(), limit)));
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar ch = text[i];
        const ushort u = ch.unicode();
        if (ch.isHighSurrogate()) {
            if (i + 1 < text.size() && text[i + 1].isLowSurrogate()) {
                if (clean.size() + 2 > limit) break;
                clean += ch;
                clean += text[i + 1];
                ++i;
            }
            continue;
        }
        if (ch.isLowSurrogate() || u == 0xFFFE || u == 0xFFFF) continue;
        if (clean.size() >= limit) break;
        clean += u < 0x20 && u != 0x09 ? QChar(QLatin1Char(' ')) : ch;
    }
    return clean;
}

bool chartLabelIsCut(const QString &text, int limit) { return text.size() > limit || text.contains(QLatin1Char('\n')) || text.contains(QLatin1Char('\r')); }

QString chartLabelCutNote(const QString &text, int limit)
{
    QStringList said;
    if (text.size() > limit) said << QCoreApplication::translate("jp::ChartData", "This is longer than %1 characters, so only the first %1 are kept.").arg(limit);
    if (text.contains(QLatin1Char('\n')) || text.contains(QLatin1Char('\r'))) said << QCoreApplication::translate("jp::ChartData", "This has a line break, so it is kept as one line.");
    return said.join(QLatin1Char(' '));
}

int chartLabelsCut(const ChartData &data)
{
    int n = 0;
    for (const QString &name : data.seriesNames) n += chartLabelIsCut(name, kChartMaxLabel) ? 1 : 0;
    for (const QString &word : data.categories) n += chartLabelIsCut(word, kChartMaxLabel) ? 1 : 0;
    return n;
}

ChartAxis *chartAxisOf(Chart &chart, ChartAxisKind which)
{
    ChartAxis *category = nullptr;
    for (ChartAxis &a : chart.axes)
        if (!category && (a.kind == ChartAxis::Category || a.kind == ChartAxis::Date)) category = &a;
    for (ChartAxis &a : chart.axes)
        if (!category && (a.position == QLatin1String("b") || a.position == QLatin1String("t"))) category = &a;   // (a scatter's x axis)
    if (which == ChartAxisKind::Category) return category;
    for (ChartAxis &a : chart.axes)
        if (&a != category && a.kind == ChartAxis::Value) return &a;
    return nullptr;
}

QVector<ChartSeries> chartAllSeries(const Chart &chart)
{
    QVector<ChartSeries> out;
    for (const ChartPlot &p : chart.plots) out << p.series;
    return out;
}

Chart chartOfData(ChartForm form, const ChartData &data, const Theme &theme)
{
    const ChartKind kind = kindOfForm(form);
    const QVector<ChartSeries> series = seriesOfData(data, form == ChartForm::Scatter, isBubbleForm(form));
    const QVector<SeriesKind> kinds(series.size(), SeriesKind{kind, false});
    return chartFromSeries(series, kinds, theme);
}

ChartInfo chartInfoOf(const Chart &made, const QByteArray &part, const QByteArray &workbook)
{
    ChartInfo info;
    Chart chart = made;
    info.valid = true;
    info.form = formOfKind(kindOfChart(chart));
    info.titleShown = chart.title.present;
    info.title = chart.title.text;
    info.legendShown = chart.legend.shown;
    info.legendPosition = chart.legend.position;
    info.style = chart.style;
    if (ChartAxis *a = chartAxisOf(chart, ChartAxisKind::Category)) {
        info.hasAxes = true;
        info.categoryAxisShown = !a->deleted;
        info.categoryGridlines = a->majorGridlines;
        info.categoryAxisTitle = a->title.present ? a->title.text : QString();
    }
    if (ChartAxis *a = chartAxisOf(chart, ChartAxisKind::Value)) {
        info.hasAxes = true;
        info.valueAxisShown = !a->deleted;
        info.valueGridlines = a->majorGridlines;
        info.valueMinorGridlines = a->minorGridlines;
        info.valueAxisTitle = a->title.present ? a->title.text : QString();
    }
    const QVector<ChartSeries> series = chartAllSeries(chart);
    ChartData embedded;   // (the cells of a workbook kept with the chart)
    info.dataEditable = !series.isEmpty() && chartIsFullyModeled(part) && chartDataProblem(chart, &embedded, workbook).isEmpty();
    for (const ChartSeries &s : series) info.dataLabels = info.dataLabels || s.labels.shown();
    info.dataInSheet = !series.isEmpty() && !workbook.isEmpty() && chartIsFullyModeled(part) && embeddedChartSheetProblem(chart).isEmpty();
    if (info.dataEditable && !chart.externalDataId.isEmpty()) {
        info.data = embedded;
        info.dataFromWorkbook = true;
        return info;
    }
    if (!series.isEmpty()) {
        info.data.categories = gridCategories(series);
    }
    dataOfSeries(series, isBubbleForm(info.form), &info.data);
    return info;
}

QString chartFormProblem(const Chart &chart, ChartForm form) { return stockProblem(kindOfForm(form), int(chartAllSeries(chart).size())); }

bool chartSetForm(Chart &chart, ChartForm form, const Theme &theme)
{
    if (formOfKind(kindOfChart(chart)) == form && (chart.plots.size() == 1 || chartStockForm(chart) != ChartStockForm::None)) return false;
    QVector<ChartSeries> series = chartAllSeries(chart);
    if (series.isEmpty() || !chartFormProblem(chart, form).isEmpty()) return false;
    // (A scatter's x numbers are the categories of a chart of another kind.)
    for (ChartSeries &s : series)
        if (s.categories.isEmpty())
            for (double x : s.xValues) s.categories << chartNumberText(x);
    // (A scatter's points are placed by x numbers: the categories, read as numbers, or 1, 2, 3.)
    if (form == ChartForm::Scatter || isBubbleForm(form))
        for (ChartSeries &s : series)
            if (s.xValues.isEmpty())
                for (int i = 0; i < s.values.size(); ++i) {
                    bool ok = false;
                    const double v = s.categories.value(i).toDouble(&ok);
                    s.xValues << (ok && std::isfinite(v) ? v : double(i + 1));
                }
    const QVector<SeriesKind> kinds(series.size(), SeriesKind{kindOfForm(form), false});
    const Chart like = chart;
    chart = chartFromSeries(series, kinds, theme, &like);
    keepPartLinks(chart, like);
    return true;
}

bool chartSetTitle(Chart &chart, bool shown, const QString &text)
{
    const QString clean = cleanChartText(text);
    const bool same = chart.title.present == shown && (!shown || (chart.title.text == clean && !chart.title.automatic));
    if (same) return false;
    chart.title.present = shown;
    if (shown) {
        chart.title.text = clean.isEmpty() ? QCoreApplication::translate("jp::write::Pictures", "Chart Title") : clean;
        chart.title.automatic = false;
        chart.title.ref.clear();
    }
    return true;
}

bool chartSetLegend(Chart &chart, const QString &legendPosition)
{
    if (!legendPosition.isEmpty() && !QStringList{QStringLiteral("r"), QStringLiteral("l"), QStringLiteral("t"), QStringLiteral("b")}.contains(legendPosition)) return false;
    const bool shown = !legendPosition.isEmpty();
    if (chart.legend.shown == shown && (!shown || chart.legend.position == legendPosition)) return false;
    chart.legend.shown = shown;
    if (shown) {
        chart.legend.position = legendPosition;
        chart.legend.manual = false;
    }
    return true;
}

bool chartSetDataLabels(Chart &chart, bool shown)
{
    bool now = false;
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series) now = now || s.labels.shown();
    if (now == shown) return false;
    for (ChartPlot &p : chart.plots)
        for (ChartSeries &s : p.series) {
            s.labels.value = shown;
            if (!shown) s.labels.category = s.labels.series = s.labels.percent = s.labels.legendKey = false;
        }
    return true;
}

bool chartSetAxis(Chart &chart, ChartAxisKind which, bool shown)
{
    ChartAxis *a = chartAxisOf(chart, which);
    if (!a || a->deleted == !shown) return false;
    if (shown) jp::office::lookForNewAxisLine(chart, a);
    a->deleted = !shown;
    return true;
}

bool chartSetGridlines(Chart &chart, ChartAxisKind which, bool major, bool minor)
{
    ChartAxis *a = chartAxisOf(chart, which);
    if (!a || (a->majorGridlines == major && a->minorGridlines == minor)) return false;
    if (major && !a->majorGridlines) jp::office::lookForNewGridlines(chart, a);
    a->majorGridlines = major;
    a->minorGridlines = minor;
    return true;
}

bool chartSetAxisTitle(Chart &chart, ChartAxisKind which, const QString &text)
{
    const QString clean = cleanChartText(text);
    ChartAxis *a = chartAxisOf(chart, which);
    if (!a || (a->title.present == !clean.isEmpty() && a->title.text == clean)) return false;
    a->title.present = !clean.isEmpty();
    a->title.text = clean;
    return true;
}

bool chartSetStyle(Chart &chart, int style)
{
    if (style < 1 || style > 48 || chart.style == style) return false;
    chart.style = style;
    return true;
}

QString chartDataProblem(const Chart &chart, ChartData *data, const QByteArray &workbook)
{
    const QVector<ChartSeries> series = chartAllSeries(chart);
    if (series.isEmpty()) return QCoreApplication::translate("jp::ChartData", "This chart has no series.");
    if (!chart.pivotName.isEmpty()) return QCoreApplication::translate("jp::ChartData", "This chart follows a pivot table, so its numbers are the table's.");
    if (!chart.externalDataId.isEmpty()) {
        if (workbook.isEmpty()) return QCoreApplication::translate("jp::ChartData", "The numbers of this chart are in a workbook that is kept with it, so they can't be changed here.");
        return embeddedChartProblem(chart, workbook, data);
    }
    for (const ChartSeries &s : series)
        if (!s.valueRef.isEmpty() || !s.categoryRef.isEmpty() || !s.nameRef.isEmpty() || !s.xRef.isEmpty() || !s.sizeRef.isEmpty()) return QCoreApplication::translate("jp::ChartData", "This chart reads its numbers from cells, so they can't be changed here.");
    ChartData out;
    out.categories = gridCategories(series);
    dataOfSeries(series, !chart.plots.isEmpty() && chart.plots.first().bubbles, &out);
    if (data) *data = out;
    return chartDataRefusal(out);
}

bool chartSetData(Chart &chart, const ChartData &data, const Theme &theme)
{
    if (!chartDataIsUsable(data)) return false;
    if (!chart.externalDataId.isEmpty()) return false;
    const QVector<ChartSeries> old = chartAllSeries(chart);
    if (old.isEmpty()) return false;
    for (const ChartSeries &s : old)
        if (!s.valueRef.isEmpty() || !s.categoryRef.isEmpty() || !s.nameRef.isEmpty()) return false;
    const ChartKind kind = kindOfChart(chart);
    if (chartStockForm(chart) != ChartStockForm::None && data.values.size() != old.size()) return false;   // (a stock chart's series are fixed in number and order)
    if (kind == ChartKind::Bubble || kind == ChartKind::Bubble3D) {
        if (data.values.size() != 2 * old.size()) return false;   // (a bubble chart's lists come in pairs, the y numbers and the sizes of each series: a list taken away or added would pair the wrong ones)
    }
    // (a chart with no categories shows the places 1, 2, 3 in the grid: left as the grid gave them, they are not categories)
    const bool scatterKind = kind == ChartKind::Scatter || kind == ChartKind::ScatterLines || kind == ChartKind::ScatterSmooth;
    bool placesOnly = !scatterKind && !isBubbleKind(kind) && !data.categories.isEmpty();
    for (const ChartSeries &o : old)
        if (!o.categories.isEmpty() || !o.xValues.isEmpty()) placesOnly = false;
    for (qsizetype i = 0; placesOnly && i < data.categories.size(); ++i) placesOnly = data.categories[i] == QString::number(i + 1);
    QVector<ChartSeries> series = seriesOfData(data, kind == ChartKind::Scatter || kind == ChartKind::ScatterLines || kind == ChartKind::ScatterSmooth, isBubbleKind(kind));
    // The look of the series that were there stays with them (their colors, lines, and markers).
    for (int i = 0; i < series.size() && i < old.size(); ++i) {
        ChartSeries made = old[i];
        made.name = series[i].name;
        made.categories = placesOnly ? QStringList() : series[i].categories;
        made.values = series[i].values;
        made.xValues = series[i].xValues;
        if (isBubbleKind(kind)) made.sizes = series[i].sizes;
        made.categoryNumbers.clear();
        made.categoryRefNumeric = false;
        made.filtered = false;   // (a filter belongs to the series that was there: new numbers are new series, all shown)
        series[i] = made;
    }
    if (placesOnly)
        for (ChartSeries &s : series) s.categories.clear();
    QVector<SeriesKind> kinds;
    for (const ChartPlot &p : chart.plots)
        for (int i = 0; i < p.series.size(); ++i) kinds << SeriesKind{kindOfPlot(p), false};
    while (kinds.size() < series.size()) kinds << SeriesKind{kinds.isEmpty() ? ChartKind::Column : kinds.last().kind, false};
    kinds.resize(series.size());
    const Chart like = chart;
    chart = chartFromSeries(series, kinds, theme, &like);
    keepPartLinks(chart, like);
    return true;
}

} // namespace jp::office::sheet
