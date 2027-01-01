#include "sheet/chartedit.h"

#include "io/zip.h"
#include "office/chart_write.h"
#include "office/theme.h"
#include <QCoreApplication>

#include <algorithm>
#include <tuple>

namespace jp::office::sheet {

using jp::office::Chart;
using jp::office::ChartAxis;
using jp::office::ChartPlot;
using jp::office::ChartSeries;
using jp::office::ChartTrendline;
using jp::office::kChartMaxTrendlines;
using jp::office::kChartMaxTrendlinePoints;
using jp::office::ChartType;

namespace {


bool isPie(const Chart &c) { return !c.plots.isEmpty() && (c.plots.first().type == ChartType::Pie || c.plots.first().type == ChartType::Doughnut); }

int totalSeries(const Chart &c)
{
    int n = 0;
    for (const ChartPlot &p : c.plots) n += int(p.series.size());
    return n;
}

// The axis found in a chart, in that chart's own list of axes, to be changed. (A copy of a chart shares its list of axes with the chart it was copied from until one of them is changed,
// so a change written through the axis the reading found would change every copy: the chart before the change, the one kept for Undo, and the one the change was measured against.)
ChartAxis *ownAxis(Chart *chart, const ChartAxis *found)
{
    if (!found) return nullptr;
    const qsizetype at = found - chart->axes.constData();
    return chart->axes.data() + at;   // (data() makes the list this chart's own first)
}

} // namespace

const ChartAxis *primaryAxis(const Chart &chart, bool horizontal)
{
    if (chart.plots.isEmpty()) return nullptr;
    const ChartPlot &p = chart.plots.first();
    for (const qint64 id : {p.axisIds[0], p.axisIds[1]}) {
        const ChartAxis *a = chart.axis(id);
        if (!a) continue;
        const bool across = a->position == QLatin1String("b") || a->position == QLatin1String("t");
        if (across == horizontal) return a;
    }
    return nullptr;
}

const ChartAxis *secondaryAxis(const Chart &chart, bool horizontal)
{
    if (chart.plots.size() < 2) return nullptr;
    const ChartPlot &first = chart.plots.first();
    for (int i = 1; i < chart.plots.size(); ++i) {
        const ChartPlot &p = chart.plots[i];
        if (p.axisIds[0] == first.axisIds[0] && p.axisIds[1] == first.axisIds[1]) continue;
        for (const qint64 id : {p.axisIds[0], p.axisIds[1]}) {
            if (id == first.axisIds[0] || id == first.axisIds[1]) continue;
            const ChartAxis *a = chart.axis(id);
            if (!a) continue;
            const bool across = a->position == QLatin1String("b") || a->position == QLatin1String("t");
            if (across == horizontal) return a;
        }
    }
    return nullptr;
}

ChartAxis *secondaryAxis(Chart *chart, bool horizontal) { return ownAxis(chart, secondaryAxis(*chart, horizontal)); }

ChartAxis *primaryAxis(Chart *chart, bool horizontal) { return ownAxis(chart, primaryAxis(*chart, horizontal)); }

ChartElements elementsOf(const Chart &chart)
{
    ChartElements e;
    e.title = chart.title.present;
    e.titleOverlay = chart.title.present && chart.title.overlay;
    for (const bool horizontal : {true, false}) {
        const ChartAxis *a = primaryAxis(chart, horizontal);
        bool &has = horizontal ? e.hasHorizontal : e.hasVertical;
        has = a != nullptr;
        if (!a) continue;
        (horizontal ? e.axisHorizontal : e.axisVertical) = !a->deleted;
        (horizontal ? e.axisTitleHorizontal : e.axisTitleVertical) = a->title.present;
    }
    // a line across the chart belongs to the axis that runs up it
    if (const ChartAxis *v = primaryAxis(chart, false)) {
        e.gridHorizontal = v->majorGridlines;
        e.minorGridHorizontal = v->minorGridlines;
    }
    if (const ChartAxis *h = primaryAxis(chart, true)) {
        e.gridVertical = h->majorGridlines;
        e.minorGridVertical = h->minorGridlines;
    }
    for (const bool horizontal : {true, false}) {
        const ChartAxis *a = secondaryAxis(chart, horizontal);
        if (!a) continue;
        (horizontal ? e.hasSecondaryHorizontal : e.hasSecondaryVertical) = true;
        (horizontal ? e.axisSecondaryHorizontal : e.axisSecondaryVertical) = !a->deleted;
        (horizontal ? e.axisTitleSecondaryHorizontal : e.axisTitleSecondaryVertical) = a->title.present;
    }
    e.legend = chart.legend.shown;
    e.legendOverlay = chart.legend.shown && chart.legend.overlay;
    e.legendPosition = chart.legend.shown ? chart.legend.position : QString();
    {
        bool first = true, same = true;
        for (const ChartPlot &p : chart.plots)
            for (const ChartSeries &s : p.series) {
                const QString kind = s.trendlines.isEmpty() ? QString() : s.trendlines.first().type;
                if (first) {
                    e.trendline = kind;
                    if (!s.trendlines.isEmpty()) {
                        e.trendlineEquation = s.trendlines.first().dispEq;
                        e.trendlineRSquared = s.trendlines.first().dispRSqr;
                    }
                    first = false;
                } else if (kind != e.trendline) {
                    same = false;
                }
            }
        if (!same) e.trendline.clear();
    }
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (s.labels.shown()) {
                e.labels = true;
                e.labelPosition = s.labels.position;
            }
    return e;
}

void setChartTitle(Chart *chart, TitleMode mode)
{
    ChartTitle &t = chart->title;
    if (mode == TitleMode::None) {
        t = ChartTitle();
        return;
    }
    if (!t.present) {
        t = ChartTitle();
        t.present = true;
        if (totalSeries(*chart) == 1 && chart->type() != ChartType::Scatter) t.automatic = true;
        t.text = QCoreApplication::translate("Chart", "Chart Title");
    }
    t.overlay = mode == TitleMode::Overlay;
}

void setChartTitleText(Chart *chart, const QString &text, const QString &ref)
{
    ChartTitle &t = chart->title;
    t.present = true;
    t.automatic = false;
    t.text = text;
    t.ref = ref;
}

void setAxisTitleText(Chart *chart, bool horizontal, const QString &text, const QString &ref, bool secondary)
{
    ChartAxis *a = secondary ? secondaryAxis(chart, horizontal) : primaryAxis(chart, horizontal);
    if (!a) return;
    a->title.present = true;
    a->title.automatic = false;
    a->title.text = text;
    a->title.ref = ref;
}

void setAxisShown(Chart *chart, bool horizontal, bool shown, bool secondary)
{
    ChartAxis *a = secondary ? secondaryAxis(chart, horizontal) : primaryAxis(chart, horizontal);
    if (!a) return;
    if (shown && a->deleted) jp::office::lookForNewAxisLine(*chart, a);
    a->deleted = !shown;
}

void setAxisTitle(Chart *chart, bool horizontal, bool shown, bool secondary)
{
    ChartAxis *a = secondary ? secondaryAxis(chart, horizontal) : primaryAxis(chart, horizontal);
    if (!a) return;
    if (!shown) {
        a->title = ChartTitle();
        return;
    }
    if (a->title.present) return;
    a->title = ChartTitle();
    a->title.present = true;
    a->title.text = QCoreApplication::translate("Chart", "Axis Title");
}

void setGridlines(Chart *chart, bool horizontal, bool minor, bool shown)
{
    // the lines across the chart are those of the axis that runs up it
    ChartAxis *a = primaryAxis(chart, !horizontal);
    if (!a) return;
    if (shown && !minor && !a->majorGridlines) jp::office::lookForNewGridlines(*chart, a);
    (minor ? a->minorGridlines : a->majorGridlines) = shown;
}

void setLegend(Chart *chart, const QString &position, bool overlay)
{
    if (position.isEmpty()) {
        chart->legend.shown = false;
        return;
    }
    chart->legend.shown = true;
    chart->legend.position = position;
    chart->legend.overlay = overlay;
    chart->legend.manual = false;
}

void setTrendlines(Chart *chart, const QString &kind, int order, int period)
{
    qint64 total = 0;
    for (const ChartPlot &p : chart->plots)
        for (const ChartSeries &s : p.series) total += s.trendlines.size();
    for (ChartPlot &p : chart->plots) {
        if (p.type == ChartType::Pie || p.type == ChartType::Doughnut || p.type == ChartType::Radar) continue;
        for (ChartSeries &s : p.series) {
            if (kind.isEmpty()) {
                s.trendlines.clear();
                continue;
            }
            // the first trendline takes the kind; its order, period, name, reach, and look stay, and so do the others the series has
            ChartTrendline t;
            const bool had = !s.trendlines.isEmpty();
            if (!had && (total >= kChartMaxTrendlines || s.values.size() > kChartMaxTrendlinePoints / 8)) continue;   // (a chart has only so many)
            if (!had) ++total;
            if (had) t = s.trendlines.first();
            else {
                t.line.set = true;
                t.line.color = s.color;
                t.line.width = 2.25;
                t.line.dash = QStringLiteral("sysDot");
            }
            t.type = kind;
            if (order >= 0) t.order = std::clamp(order, 2, 6);
            if (period >= 0) t.period = std::clamp(period, 2, 255);
            if (had) s.trendlines[0] = t;
            else s.trendlines = {t};
        }
    }
}

void setTrendlineDisplay(Chart *chart, bool equation, bool rSquared)
{
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series)
            for (ChartTrendline &t : s.trendlines) {
                t.dispEq = equation;
                t.dispRSqr = rSquared;
            }
}

QStringList labelPositionsFor(const Chart &chart)
{
    if (chart.plots.isEmpty()) return {};
    const ChartPlot &p = chart.plots.first();
    switch (p.type) {
    case ChartType::Bar:
    case ChartType::Other:
        return p.grouping == ChartGrouping::Clustered ? QStringList{"ctr", "inEnd", "inBase", "outEnd"} : QStringList{"ctr", "inEnd", "inBase"};
    case ChartType::Line:
    case ChartType::Scatter: return {"ctr", "l", "r", "t", "b"};
    case ChartType::Pie: return {"ctr", "inEnd", "outEnd", "bestFit"};
    case ChartType::Doughnut:
    case ChartType::Radar:
    case ChartType::Area: return {};
    }
    return {};
}

QString axisFormatProblem(const ChartAxis &axis)
{
    if (axis.kind == ChartAxis::Value && !axis.autoMin && !axis.autoMax && axis.min >= axis.max) return QCoreApplication::translate("Chart", "The lowest value has to be less than the highest.");
    if (axis.kind == ChartAxis::Value && axis.logBase != 0 && !(axis.logBase >= 2 && axis.logBase <= 1000)) return QCoreApplication::translate("Chart", "The base of a logarithmic scale has to be from 2 to 1000.");
    if (axis.kind == ChartAxis::Value && axis.logBase != 0 && ((!axis.autoMin && axis.min <= 0) || (!axis.autoMax && axis.max <= 0))) return QCoreApplication::translate("Chart", "A logarithmic scale needs a lowest and a highest value that are more than 0.");
    if (axis.majorUnit < 0 || axis.minorUnit < 0) return QCoreApplication::translate("Chart", "A unit can't be negative.");
    return QString();
}

// The parts of an axis a format pane sets, in one list for setting and for comparing them.
template <typename Axis> static auto axisFormatOf(Axis &a)
{
    return std::tie(a.autoMin, a.autoMax, a.min, a.max, a.majorUnit, a.minorUnit, a.reversed, a.logBase, a.dispUnit, a.dispUnitCustom,
                    a.dispUnitShowLabel, a.crosses, a.hasCrossesAt, a.crossesAt, a.format, a.formatLinked, a.majorTick, a.minorTick, a.labelPosition,
                    a.hasRotation, a.labelRotation);
}

void setAxisFormat(Chart *chart, bool horizontal, bool secondary, const ChartAxis &from)
{
    if (ChartAxis *a = secondary ? secondaryAxis(chart, horizontal) : primaryAxis(chart, horizontal)) axisFormatOf(*a) = axisFormatOf(from);
}

bool sameAxisFormat(const ChartAxis &a, const ChartAxis &b) { return axisFormatOf(a) == axisFormatOf(b); }

QByteArray chartTemplateFile(const Chart &chart)
{
    jp::ZipWriter zip;
    zip.add(QStringLiteral("[Content_Types].xml"),
            QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                       "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                       "<Override PartName=\"/chart.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/></Types>"),
            true);
    zip.add(QStringLiteral("_rels/.rels"),
            QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                       "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"chart.xml\"/></Relationships>"),
            true);
    Chart held = chart;
    held.clearPartLinks();
    zip.add(QStringLiteral("chart.xml"), writeChartPart(held), true);
    return zip.finish();
}

bool readChartTemplate(const QByteArray &file, Chart *out, QString *why)
{
    QMap<QString, QByteArray> parts;
    QString problem;
    if (!jp::readZip(file, parts, &problem)) {
        if (why) *why = QCoreApplication::translate("Chart", "This is not a chart template.");
        return false;
    }
    // (the part the package's relationships call its document, else any part that is a chart)
    QByteArray xml;
    const QByteArray rels = parts.value(QStringLiteral("_rels/.rels"));
    const int at = int(rels.indexOf("officeDocument\""));
    if (at >= 0) {
        const int t = int(rels.indexOf("Target=\"", at));
        if (t >= 0) {
            const int e = int(rels.indexOf('"', t + 8));
            if (e > t) {
                QString target = QString::fromUtf8(rels.mid(t + 8, e - t - 8));
                if (target.startsWith(QLatin1Char('/'))) target.remove(0, 1);
                xml = parts.value(target);
            }
        }
    }
    if (xml.isEmpty())
        for (auto it = parts.cbegin(); it != parts.cend() && xml.isEmpty(); ++it)
            if (it.key().endsWith(QLatin1String(".xml")) && it.value().contains("chartSpace")) xml = it.value();
    QString error;
    if (xml.isEmpty() || !readChart(xml, defaultTheme(), ColorMap(), out, &error)) {
        if (why) *why = QCoreApplication::translate("Chart", "This is not a chart template.");
        return false;
    }
    return true;
}

Chart chartWithLook(const Chart &target, const Chart &look)
{
    std::vector<const ChartSeries *> mine;
    for (const ChartPlot &p : target.plots)
        for (const ChartSeries &s : p.series) mine.push_back(&s);
    struct Slot {
        int plot, series;
    };
    std::vector<Slot> slots;
    for (int p = 0; p < look.plots.size(); ++p)
        for (int s = 0; s < look.plots[p].series.size(); ++s) slots.push_back({p, s});
    if (mine.empty() || slots.empty()) return target;
    Chart out = look;
    // what is the target's own: the colors its series take, where it is drawn from, and the links its part has
    out.palette = target.palette;
    out.dateSystem = target.dateSystem;
    out.pivotName = target.pivotName;
    out.pivotFmtId = target.pivotFmtId;
    out.pivotTable = target.pivotTable;
    out.externalAutoUpdate = target.externalAutoUpdate;
    out.userShapesId = target.userShapesId;
    out.externalDataId = target.externalDataId;
    out.blanksAs = target.blanksAs;
    out.plotVisibleOnly = target.plotVisibleOnly;
    out.drawTrendlines = target.drawTrendlines;
    if (target.title.present && out.title.present) {
        out.title.text = target.title.text;
        out.title.ref = target.title.ref;
        out.title.automatic = target.title.automatic;
    }
    // (series past the look's take the look of its last, in the colors of the palette; series the target lacks are left out)
    const int had = int(slots.size());
    while (slots.size() < mine.size()) {
        const Slot last = slots.back();
        ChartSeries more = out.plots[last.plot].series[last.series];
        more.colorFromFile = false;
        more.pointColors.clear();
        more.keptPoints.clear();
        more.pointLooks.clear();
        if (!out.palette.isEmpty()) more.color = out.palette[int(slots.size()) % out.palette.size()];
        out.plots[last.plot].series.push_back(more);
        slots.push_back({last.plot, int(out.plots[last.plot].series.size()) - 1});
    }
    for (int j = int(slots.size()) - 1; j >= int(mine.size()); --j) out.plots[slots[size_t(j)].plot].series.remove(slots[size_t(j)].series);
    slots.resize(mine.size());
    for (size_t j = 0; j < mine.size(); ++j) {
        ChartSeries &s = out.plots[slots[j].plot].series[slots[j].series];
        const ChartSeries &t = *mine[j];
        s.name = t.name;
        s.categories = t.categories;
        s.values = t.values;
        s.xValues = t.xValues;
        s.format = t.format;
        s.nameRef = t.nameRef;
        s.categoryRef = t.categoryRef;
        s.valueRef = t.valueRef;
        s.xRef = t.xRef;
        s.sizes = t.sizes;
        s.sizeRef = t.sizeRef;
        s.categoryRefNumeric = t.categoryRefNumeric;
        s.categoryNumbers = t.categoryNumbers;
        s.categoryFormat = t.categoryFormat;
        if (int(j) >= had && out.palette.isEmpty()) s.color = t.color;
    }
    for (int p = int(out.plots.size()) - 1; p >= 0; --p)
        if (out.plots[p].series.isEmpty()) out.plots.remove(p);
    return out;
}

void setDataLabels(Chart *chart, bool shown, const QString &position)
{
    const bool pie = isPie(*chart);
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series) {
            if (!shown) {
                s.labels = ChartDataLabels();
                continue;
            }
            s.labels.value = !pie;
            s.labels.percent = pie;
            s.labels.position = position;
        }
}

ChartLabelParts labelPartsOf(const Chart &chart)
{
    ChartLabelParts out;
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (s.labels.shown()) {
                out.value = s.labels.value;
                out.category = s.labels.category;
                out.series = s.labels.series;
                out.percent = s.labels.percent;
                out.bubbleSize = s.labels.bubbleSize;
                out.legendKey = s.labels.legendKey;
                out.separator = s.labels.separator;
                out.format = s.labels.format;
                return out;
            }
    return out;
}

void setDataLabelParts(Chart *chart, const ChartLabelParts &parts)
{
    const bool any = parts.value || parts.category || parts.series || parts.percent || parts.legendKey || parts.bubbleSize;
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series) {
            if (!any && !s.labels.cells) {
                s.labels = ChartDataLabels();
                continue;
            }
            s.labels.value = parts.value;
            s.labels.category = parts.category;
            s.labels.series = parts.series;
            s.labels.percent = parts.percent;
            s.labels.bubbleSize = parts.bubbleSize;
            s.labels.legendKey = parts.legendKey;
            s.labels.separator = parts.separator;
            s.labels.format = parts.format;
        }
}

bool dataLabelLeaderLines(const Chart &chart)
{
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (s.labels.shown()) return s.labels.leaderLines == 1 || (s.labels.leaderLines < 0 && (p.type == ChartType::Pie || p.type == ChartType::Doughnut));
    return false;
}

void setDataLabelLeaderLines(Chart *chart, bool on)
{
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series)
            if (s.labels.shown()) s.labels.leaderLines = on ? 1 : 0;
}

void setDataLabelsFromCells(Chart *chart, const QString &ref)
{
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series) {
            s.labels.cells = !ref.isEmpty();
            s.labelCellsRef = ref;
            if (ref.isEmpty()) s.labelCellsText.clear();
        }
}

QString dataLabelsCellsRef(const Chart &chart)
{
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (s.labels.cells && !s.labelCellsRef.isEmpty()) return s.labelCellsRef;
    return QString();
}

namespace {

// Whether a plot takes error bars: bars, lines, scatter, and areas (not a percent-stacked area: its bars would be in the units of the values, and the area is drawn in percent).
bool takesErrorBars(const ChartPlot &p)
{
    if (p.type == ChartType::Area) return p.grouping != ChartGrouping::PercentStacked;
    return p.type == ChartType::Bar || p.type == ChartType::Line || p.type == ChartType::Scatter;
}

// Puts `bars` among the series' error bars in place of the ones in its direction (x for a scatter's x, else y), which lend it their line and end caps; the other direction's stay as they are.
void putBars(ChartSeries &s, ChartErrorBars bars)
{
    const bool xDirection = bars.direction == QLatin1String("x");
    for (ChartErrorBars &old : s.errorBars) {
        if ((old.direction == QLatin1String("x")) != xDirection) continue;
        bars.line = old.line;
        bars.noEndCap = old.noEndCap;
        old = bars;
        return;
    }
    s.errorBars.append(bars);
}

} // namespace

bool errorBarsApply(const Chart &chart)
{
    for (const ChartPlot &p : chart.plots)
        if (takesErrorBars(p)) return true;
    return false;
}

void setErrorBars(Chart *chart, const QString &kind, double value)
{
    if (kind == QLatin1String("cust")) return;
    for (ChartPlot &p : chart->plots) {
        if (!takesErrorBars(p)) continue;
        for (ChartSeries &s : p.series) {
            if (kind.isEmpty()) {
                s.errorBars.clear();
                continue;
            }
            ChartErrorBars b;
            b.valueType = kind;
            b.value = std::max(0.0, value);
            if (p.type == ChartType::Scatter) b.direction = QStringLiteral("y");
            putBars(s, b);
        }
    }
}

void setCustomErrorBars(Chart *chart, const QString &plusRef, const QString &minusRef)
{
    for (ChartPlot &p : chart->plots) {
        if (!takesErrorBars(p)) continue;
        for (ChartSeries &s : p.series) {
            ChartErrorBars b;
            b.valueType = QStringLiteral("cust");
            b.plusRef = plusRef;
            b.minusRef = minusRef;
            if (plusRef.isEmpty()) b.barType = QStringLiteral("minus");
            else if (minusRef.isEmpty()) b.barType = QStringLiteral("plus");
            if (p.type == ChartType::Scatter) b.direction = QStringLiteral("y");
            putBars(s, b);
        }
    }
}

QStringList customErrorBarRefs(const Chart &chart)
{
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (!s.errorBars.isEmpty() && s.errorBars.first().valueType == QLatin1String("cust")) return {s.errorBars.first().plusRef, s.errorBars.first().minusRef};
    return {};
}

void setPivotButtons(Chart *chart, PivotButton which, bool on)
{
    if (chart->pivotName.isEmpty()) return;
    Chart::PivotButtons &b = chart->pivotButtons;
    if (!b.set) b.present = 0x1F;   // (options made here are written whole)
    b.set = true;
    b.visible = true;
    switch (which) {
    case PivotButton::Filter: b.filter = on; break;
    case PivotButton::Axis: b.categories = on; break;
    case PivotButton::Legend: b.series = on; break;
    case PivotButton::Value: b.data = on; break;
    case PivotButton::All: b.filter = b.categories = b.series = b.data = on; break;
    }
}

bool pivotButtonsOn(const Chart &chart, PivotButton which)
{
    const Chart::PivotButtons &b = chart.pivotButtons;
    if (chart.pivotName.isEmpty() || !b.set || !b.visible) return false;
    switch (which) {
    case PivotButton::Filter: return b.filter;
    case PivotButton::Axis: return b.categories;
    case PivotButton::Legend: return b.series;
    case PivotButton::Value: return b.data;
    case PivotButton::All: return b.filter && b.categories && b.series && b.data;
    }
    return false;
}

QString errorBarsKind(const Chart &chart)
{
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (!s.errorBars.isEmpty()) return s.errorBars.first().valueType;
    return QString();
}

namespace {

bool plotTakes(const ChartPlot &p, PlotLines kind)
{
    if (kind == PlotLines::Drop) return p.type == ChartType::Line || p.type == ChartType::Area;
    return p.type == ChartType::Line && p.series.size() >= 2;
}

} // namespace

bool plotLinesApply(const Chart &chart, PlotLines kind)
{
    for (const ChartPlot &p : chart.plots)
        if (plotTakes(p, kind)) return true;
    return false;
}

bool plotLinesOn(const Chart &chart, PlotLines kind)
{
    bool any = false;
    for (const ChartPlot &p : chart.plots) {
        if (!plotTakes(p, kind)) continue;
        any = true;
        if (!(kind == PlotLines::Drop ? p.dropLines : kind == PlotLines::HighLow ? p.hiLowLines : p.upDownBars)) return false;
    }
    return any;
}

void setPlotLines(Chart *chart, PlotLines kind, bool on)
{
    for (ChartPlot &p : chart->plots) {
        if (!plotTakes(p, kind)) continue;
        (kind == PlotLines::Drop ? p.dropLines : kind == PlotLines::HighLow ? p.hiLowLines : p.upDownBars) = on;
    }
}

// ---- bubbles

bool bubbleOptionsApply(const Chart &chart)
{
    for (const ChartPlot &p : chart.plots)
        if (p.bubbles) return true;
    return false;
}

BubbleOptions bubbleOptions(const Chart &chart)
{
    BubbleOptions o;
    for (const ChartPlot &p : chart.plots)
        if (p.bubbles) {
            o.scale = p.bubbleScale;
            o.showNegative = p.showNegBubbles;
            o.sizeIsWidth = p.sizeAsWidth;
            break;
        }
    return o;
}

void setBubbleOptions(Chart *chart, const BubbleOptions &options)
{
    for (ChartPlot &p : chart->plots)
        if (p.bubbles) {
            p.bubbleScale = std::clamp(options.scale, 0, 300);
            p.showNegBubbles = options.showNegative;
            p.sizeAsWidth = options.sizeIsWidth;
        }
}

// ---- the data table

bool dataTableApplies(const Chart &chart)
{
    return chartAllowsDataTable(chart);
}

bool dataTableOn(const Chart &chart, DataTablePart part)
{
    const ChartDataTable &t = chart.dataTable;
    if (!t.present) return false;
    switch (part) {
    case DataTablePart::Table: return true;
    case DataTablePart::RowLines: return t.horzBorder;
    case DataTablePart::ColumnLines: return t.vertBorder;
    case DataTablePart::Outline: return t.outline;
    case DataTablePart::Keys: return t.keys;
    }
    return false;
}

void setDataTable(Chart *chart, DataTablePart part, bool on)
{
    ChartDataTable &t = chart->dataTable;
    if (part == DataTablePart::Table) {
        t.present = on;
        if (on && !t.horzBorder && !t.vertBorder && !t.outline && !t.keys) t.horzBorder = t.vertBorder = t.outline = true;
        return;
    }
    if (!t.present) return;
    switch (part) {
    case DataTablePart::RowLines: t.horzBorder = on; break;
    case DataTablePart::ColumnLines: t.vertBorder = on; break;
    case DataTablePart::Outline: t.outline = on; break;
    case DataTablePart::Keys: t.keys = on; break;
    default: break;
    }
}

// ---- colors and looks

namespace {

struct Scheme {
    const char *name;
    QList<QRgb> colors;   // empty: the theme's own
};

const QList<Scheme> &schemes()
{
    static const QList<Scheme> list = {
        {QT_TRANSLATE_NOOP("Chart", "Colorful"), {}},
        {QT_TRANSLATE_NOOP("Chart", "Blues"), {0x1F4E79, 0x2E75B6, 0x5B9BD5, 0x9DC3E6, 0xBDD7EE, 0xDEEBF7}},
        {QT_TRANSLATE_NOOP("Chart", "Greens"), {0x375623, 0x548235, 0x70AD47, 0xA9D18E, 0xC5E0B4, 0xE2F0D9}},
        {QT_TRANSLATE_NOOP("Chart", "Oranges"), {0x843C0C, 0xC55A11, 0xED7D31, 0xF4B183, 0xF8CBAD, 0xFBE5D6}},
        {QT_TRANSLATE_NOOP("Chart", "Grays"), {0x262626, 0x595959, 0x7F7F7F, 0xA5A5A5, 0xC9C9C9, 0xE7E7E7}},
        {QT_TRANSLATE_NOOP("Chart", "Warm"), {0xA5002E, 0xC00000, 0xED7D31, 0xFFC000, 0xF4B183, 0xFFE699}},
        {QT_TRANSLATE_NOOP("Chart", "Cool"), {0x264478, 0x2E75B6, 0x00B0A0, 0x7030A0, 0x5B9BD5, 0x70AD47}},
        {QT_TRANSLATE_NOOP("Chart", "Vivid"), {0xE6194B, 0x3CB44B, 0x4363D8, 0xF58231, 0x911EB4, 0x46C7C7, 0xF032E6, 0xBCF60C}},
    };
    return list;
}

} // namespace

int chartColorSchemeCount() { return int(schemes().size()); }

QString chartColorSchemeName(int index)
{
    return index >= 0 && index < schemes().size() ? QCoreApplication::translate("Chart", schemes()[index].name) : QString();
}

QColor chartSchemeColor(const Chart &chart, int scheme, int n)
{
    if (scheme < 0 || scheme >= schemes().size()) return QColor();
    const Scheme &s = schemes()[scheme];
    if (s.colors.isEmpty()) {
        const QVector<QColor> &own = chart.originalPalette.isEmpty() ? chart.palette : chart.originalPalette;
        return own.isEmpty() ? QColor(0x44, 0x72, 0xC4) : own.value(n % own.size());
    }
    return QColor(s.colors[n % s.colors.size()]);
}

void applyColorScheme(Chart *chart, int scheme)
{
    if (scheme < 0 || scheme >= schemes().size()) return;
    // The scheme is the chart's palette from now on (what a reset of a series gives back, and what a series added later takes); the style's one color no longer shades it.
    if (chart->originalPalette.isEmpty()) chart->originalPalette = chart->palette;
    const Scheme &chosen = schemes()[scheme];
    if (chosen.colors.isEmpty()) {
        chart->palette = chart->originalPalette;
    } else {
        chart->palette.clear();
        for (const QRgb rgb : chosen.colors) chart->palette << QColor(rgb);
    }
    chart->styleBase = QColor();
    int n = 0;
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series) {
            s.color = chartSchemeColor(*chart, scheme, n);
            s.colorFromFile = true;
            s.noFill = false;
            for (auto it = s.pointColors.begin(); it != s.pointColors.end(); ++it) {
                // (a point with a gradient, pattern, or picture of its own keeps it; a point whose color the scheme gives the same is not touched)
                const auto own = s.keptPoints.constFind(it.key());
                if (own != s.keptPoints.cend() && own->ownFill) continue;
                it.value() = chartSchemeColor(*chart, scheme, it.key());
            }
            if (s.marker.fill.isValid()) s.marker.fill = s.color;
            ++n;
        }
}

namespace {

struct LookName {
    const char *name;
};
const char *const kStyleNames[] = {QT_TRANSLATE_NOOP("Chart", "Plain"), QT_TRANSLATE_NOOP("Chart", "Clean"), QT_TRANSLATE_NOOP("Chart", "Dark"), QT_TRANSLATE_NOOP("Chart", "Soft")};
const char *const kLayoutNames[] = {QT_TRANSLATE_NOOP("Chart", "Title and legend below"), QT_TRANSLATE_NOOP("Chart", "Values on the marks"), QT_TRANSLATE_NOOP("Chart", "Legend at the side, axes named"),
                                    QT_TRANSLATE_NOOP("Chart", "Marks only")};

void gridColor(Chart *c, const QColor &color, bool on)
{
    for (ChartAxis &a : c->axes) {
        if (a.id != c->plots.value(0).axisIds[0] && a.id != c->plots.value(0).axisIds[1]) continue;
        a.gridline = ChartLine();
        if (color.isValid()) {
            a.gridline.set = true;
            a.gridline.color = color;
            a.gridline.width = 0.75;
        }
        if (!on) a.majorGridlines = a.minorGridlines = false;
    }
}

} // namespace

int chartStyleCount() { return 4; }

QString chartStyleName(int index) { return index >= 0 && index < 4 ? QCoreApplication::translate("Chart", kStyleNames[index]) : QString(); }

void applyChartStyle(Chart *c, int style)
{
    const QColor border(0xD9, 0xD9, 0xD9);
    c->background = QColor(Qt::white);
    c->border = ChartLine();
    c->plotFill = QColor();
    c->plotNone = false;
    c->plotBorder = ChartLine();
    c->font.color = QColor();
    c->textColor = QColor(Qt::black);
    switch (style) {
    case 0:
        c->border.set = true;
        c->border.color = border;
        c->border.width = 0.75;
        gridColor(c, QColor(0xD9, 0xD9, 0xD9), true);
        // the axis that runs up the chart has the lines across it, as a plain chart does
        if (ChartAxis *v = primaryAxis(c, false)) v->majorGridlines = true;
        break;
    case 1:
        c->border.set = true;
        c->border.none = true;
        gridColor(c, QColor(), false);
        break;
    case 2:
        c->background = QColor(0x26, 0x26, 0x26);
        c->border.set = true;
        c->border.none = true;
        c->textColor = QColor(Qt::white);
        c->font.color = QColor(0xF2, 0xF2, 0xF2);
        gridColor(c, QColor(0x59, 0x59, 0x59), true);
        break;
    case 3:
        c->border.set = true;
        c->border.none = true;
        c->plotFill = QColor(0xF2, 0xF2, 0xF2);
        c->plotNone = false;
        gridColor(c, QColor(Qt::white), true);
        break;
    default: break;
    }
}

int chartLayoutCount() { return 4; }

QString chartLayoutName(int index) { return index >= 0 && index < 4 ? QCoreApplication::translate("Chart", kLayoutNames[index]) : QString(); }

void applyChartLayout(Chart *c, int layout)
{
    const bool pie = isPie(*c);
    switch (layout) {
    case 0:
        setChartTitle(c, TitleMode::Above);
        setLegend(c, QStringLiteral("b"));
        setDataLabels(c, false);
        setGridlines(c, true, false, true);
        break;
    case 1:
        setChartTitle(c, TitleMode::Above);
        setLegend(c, QString());
        setDataLabels(c, true, pie ? QStringLiteral("outEnd") : QString());
        setGridlines(c, true, false, false);
        setGridlines(c, false, false, false);
        break;
    case 2:
        setChartTitle(c, TitleMode::Above);
        setLegend(c, QStringLiteral("r"));
        setAxisTitle(c, true, true);
        setAxisTitle(c, false, true);
        break;
    case 3:
        setChartTitle(c, TitleMode::None);
        setLegend(c, QString());
        setGridlines(c, true, false, false);
        setGridlines(c, false, false, false);
        setDataLabels(c, false);
        break;
    default: break;
    }
}

// ---- kinds and series

QVector<ChartSeries> seriesOf(const Chart &chart)
{
    QVector<ChartSeries> out;
    for (const ChartPlot &p : chart.plots) out += p.series;
    return out;
}

int seriesCount(const Chart &chart) { return totalSeries(chart); }

QVector<SeriesKind> seriesKindsOf(const Chart &chart)
{
    QVector<SeriesKind> out;
    const qint64 first = chart.plots.isEmpty() ? 0 : chart.plots.first().axisIds[0];
    for (const ChartPlot &p : chart.plots) {
        const SeriesKind k{kindOfPlot(p), p.axisIds[0] != first};
        for (int i = 0; i < p.series.size(); ++i) out << k;
    }
    return out;
}

Chart withSeriesKinds(const Chart &chart, const QVector<SeriesKind> &kinds, const jp::office::Theme &theme)
{
    return withSeries(chart, seriesOf(chart), kinds, theme);
}

Chart withSeries(const Chart &chart, const QVector<ChartSeries> &series, const QVector<SeriesKind> &kindsIn, const jp::office::Theme &theme)
{
    QVector<SeriesKind> kinds = kindsIn;
    const QVector<SeriesKind> before = seriesKindsOf(chart);
    // series beyond the kinds given are drawn as the last was
    while (kinds.size() < series.size()) kinds << (kinds.isEmpty() ? (before.isEmpty() ? SeriesKind() : before.last()) : kinds.last());
    kinds.resize(series.size());
    Chart c = chartFromSeries(series, kinds, theme, &chart);
    // a scatter or bubble plot places its points by x: the cells of a series' categories (words make the places 1, 2, 3), or their numbers, when the series has none of its own
    for (ChartPlot &p : c.plots)
        if (p.type == ChartType::Scatter)
            for (ChartSeries &s : p.series) {
                if (!s.xValues.isEmpty() || !s.xRef.isEmpty()) continue;
                if (!s.categoryRef.isEmpty()) s.xRef = s.categoryRef;
                for (int i = 0; i < s.values.size(); ++i) {
                    bool ok = false;
                    const double v = s.categories.value(i).toDouble(&ok);
                    s.xValues << (ok && std::isfinite(v) ? v : double(i + 1));
                }
            }
    // what a series was kept to say of single points (their looks and labels) was said of the kind it was drawn as
    bool sameKinds = kinds.size() == before.size();
    for (int i = 0; sameKinds && i < kinds.size(); ++i) sameKinds = kinds[i].kind == before[i].kind && kinds[i].secondary == before[i].secondary;
    if (!sameKinds)
        for (ChartPlot &p : c.plots)
            for (ChartSeries &s : p.series) {
                s.keptPoints.clear();
                s.pointLooks.clear();
                s.labels.kept.clear();
            }
    if (!c.plots.isEmpty() && (c.plots[0].type == ChartType::Pie || c.plots[0].type == ChartType::Doughnut) && !c.plots[0].series.isEmpty()) {
        ChartSeries &s = c.plots[0].series[0];
        if (s.pointColors.isEmpty()) {
            const int slices = std::min<int>(256, std::max<int>(s.values.size(), s.categories.size()));
            for (int k = 0; k < slices; ++k) s.pointColors.insert(k, c.palette.isEmpty() ? QColor(0x44, 0x72, 0xC4) : c.palette.value(k % c.palette.size()));
        }
    } else {
        for (ChartPlot &p : c.plots)
            for (ChartSeries &s : p.series) s.pointColors.clear();   // (slices' colors mean nothing to a series drawn another way)
    }
    return c;
}

Chart withKind(const Chart &chart, ChartKind kind, const jp::office::Theme &theme)
{
    const int n = totalSeries(chart);
    QVector<SeriesKind> kinds;
    const bool combo = kind == ChartKind::Combo && n >= 2;
    for (int i = 0; i < n; ++i) kinds << (combo && i == n - 1 ? SeriesKind{ChartKind::LineMarkers, true} : SeriesKind{kind == ChartKind::Combo ? ChartKind::Column : kind, false});
    return withSeriesKinds(chart, kinds, theme);
}


namespace {

// A reference of one area on one sheet: the sheet's name and the cells.
bool parseOneArea(const QString &ref, QString *sheet, CellRange *range)
{
    const int bang = int(ref.lastIndexOf(QLatin1Char('!')));
    if (bang <= 0 || ref.contains(QLatin1Char(',')) || ref.contains(QLatin1Char('('))) return false;
    QString name = ref.left(bang);
    if (name.size() >= 2 && name.startsWith(QLatin1Char('\'')) && name.endsWith(QLatin1Char('\''))) name = name.mid(1, name.size() - 2).replace(QStringLiteral("''"), QStringLiteral("'"));
    CellRange r;
    if (!parseRangeRef(QStringView(ref).mid(bang + 1), &r) || !r.valid) return false;
    *sheet = name;
    *range = r;
    return true;
}

} // namespace

QString chartDataRange(const Chart &chart)
{
    QString sheet;
    CellRange hull;
    for (const ChartSeries &s : seriesOf(chart))
        for (const QString &ref : {s.nameRef, s.categoryRef, s.valueRef, s.xRef, s.sizeRef}) {
            if (ref.isEmpty()) continue;
            QString name;
            CellRange r;
            if (!parseOneArea(ref, &name, &r)) return QString();
            if (hull.valid) {
                if (name.compare(sheet, Qt::CaseInsensitive) != 0) return QString();
                hull.row1 = std::min(hull.row1, r.row1);
                hull.col1 = std::min(hull.col1, r.col1);
                hull.row2 = std::max(hull.row2, r.row2);
                hull.col2 = std::max(hull.col2, r.col2);
            } else {
                sheet = name;
                hull = r;
            }
        }
    return hull.valid ? chartRef(sheet, hull) : QString();
}

bool seriesRunDownColumns(const Chart &chart)
{
    const QVector<ChartSeries> all = seriesOf(chart);
    if (all.isEmpty()) return false;
    QString sheet;
    CellRange r;
    if (!parseOneArea(all.first().valueRef, &sheet, &r)) return false;
    return r.col1 == r.col2;
}

Chart switchedRowsColumns(const Chart &chart, const jp::office::Theme &theme, bool *ok)
{
    *ok = false;
    const QVector<ChartSeries> all = seriesOf(chart);
    if (all.isEmpty()) return Chart();
    if (!chart.plots.isEmpty() && chart.plots.first().bubbles) return Chart();   // (a bubble chart's x, y, and sizes are not cells that can be read the other way round: refused, never drawn as something else)
    QString sheet;
    CellRange hull;
    bool columns = true, rows = true, names = true, cats = false;
    auto take = [&](const QString &ref) {
        QString name;
        CellRange r;
        if (!parseOneArea(ref, &name, &r)) return false;
        if (hull.valid) {
            if (name.compare(sheet, Qt::CaseInsensitive) != 0) return false;
            hull.row1 = std::min(hull.row1, r.row1);
            hull.col1 = std::min(hull.col1, r.col1);
            hull.row2 = std::max(hull.row2, r.row2);
            hull.col2 = std::max(hull.col2, r.col2);
        } else {
            sheet = name;
            hull = r;
        }
        return true;
    };
    for (const ChartSeries &s : all) {
        QString name;
        CellRange v;
        if (!parseOneArea(s.valueRef, &name, &v)) return Chart();
        columns = columns && v.col1 == v.col2;
        rows = rows && v.row1 == v.row2;
        if (!take(s.valueRef)) return Chart();
        if (s.nameRef.isEmpty()) names = false;
        else if (!take(s.nameRef)) return Chart();
        const QString &catRef = chart.plots.isEmpty() || chart.plots.first().type != ChartType::Scatter ? s.categoryRef : s.xRef;
        if (!catRef.isEmpty()) {
            cats = true;
            if (!take(catRef)) return Chart();
        }
    }
    if (!columns && !rows) return Chart();
    const bool downColumns = columns;   // (one cell each is a column)
    const bool scatter = !chart.plots.isEmpty() && chart.plots.first().type == ChartType::Scatter;
    const ChartKind kind = seriesKindsOf(chart).value(0).kind;
    ChartKind planKind = scatter ? ChartKind::Scatter : kind;
    const bool headerRow = downColumns ? names : cats, headerColumn = downColumns ? cats : names;
    const ChartPlan plan = planChartFrom(sheet, hull, headerRow, headerColumn, downColumns, planKind);
    if (plan.series.isEmpty()) return Chart();
    // the new plan is for series that run the other way: rows if they ran down columns
    QVector<ChartSeries> fresh;
    QVector<SeriesKind> kinds;
    for (int i = 0; i < plan.series.size(); ++i) {
        ChartSeries s;
        s.name = QCoreApplication::translate("Chart", "Series%1").arg(i + 1);
        s.nameRef = plan.series[i].nameRef;
        s.categoryRef = plan.series[i].categoryRef;
        s.valueRef = plan.series[i].valueRef;
        s.xRef = plan.series[i].xRef;
        fresh << s;
        kinds << SeriesKind{kind == ChartKind::Combo ? ChartKind::Column : kind, false};
    }
    *ok = true;
    return chartFromSeries(fresh, kinds, theme, &chart);
}

ChartPartLook partLookOf(const Chart &chart, ChartPart part, int series)
{
    ChartPartLook look;
    switch (part) {
    case ChartPart::Area:
        look.fill = chart.background;
        look.noFill = chart.backgroundNone;
        look.line = chart.border;
        break;
    case ChartPart::Plot:
        look.fill = chart.plotFill;
        look.noFill = chart.plotNone;
        look.line = chart.plotBorder;
        break;
    case ChartPart::Series: {
        int n = 0;
        for (const ChartPlot &p : chart.plots)
            for (const ChartSeries &s : p.series)
                if (n++ == series) {
                    look.fill = s.color;
                    look.noFill = s.noFill;
                    look.line = s.outline;
                    look.smooth = s.smooth;
                    look.marker = s.marker.symbol;
                }
        break;
    }
    }
    return look;
}

void setPartLook(Chart *chart, ChartPart part, int series, const ChartPartLook &look)
{
    switch (part) {
    case ChartPart::Area:
        chart->background = look.noFill ? QColor() : look.fill;
        chart->backgroundNone = look.noFill;
        chart->backgroundKept = ChartKept();
        chart->border = look.line;
        break;
    case ChartPart::Plot:
        chart->plotFill = look.noFill ? QColor() : look.fill;
        chart->plotNone = look.noFill;
        chart->plotKept = ChartKept();
        chart->plotBorder = look.line;
        break;
    case ChartPart::Series: {
        int n = 0;
        for (ChartPlot &p : chart->plots)
            for (ChartSeries &s : p.series)
                if (n++ == series) {
                    s.noFill = look.noFill;
                    ChartLine line = look.line;
                    if (look.fill.isValid() && !look.noFill && look.fill != s.color) {
                        // (a line that was the series' color stays the series' color)
                        if (line.color.isValid() && line.color == s.outline.color && s.outline.color == s.color) line.color = look.fill;
                        s.color = look.fill;
                        s.colorFromFile = true;
                        s.kept.fill.clear();
                        if (s.marker.fill.isValid()) s.marker.fill = s.color;
                    }
                    s.outline = line;
                    s.smooth = look.smooth;
                    s.marker.symbol = look.marker;
                }
        break;
    }
    }
}

void resetPartToStyle(Chart *chart, ChartPart part, int series)
{
    switch (part) {
    case ChartPart::Area:
        chart->background = QColor();
        chart->backgroundNone = false;
        chart->backgroundKept = ChartKept();
        chart->border = ChartLine();
        // the text a look sets (white on a dark page) goes with the page it was set for
        chart->font.color = QColor();
        chart->textColor = chart->styleText.isValid() ? chart->styleText : QColor(Qt::black);
        break;
    case ChartPart::Plot:
        chart->plotFill = QColor();
        chart->plotNone = false;
        chart->plotKept = ChartKept();
        chart->plotBorder = ChartLine();
        break;
    case ChartPart::Series: {
        const int total = seriesCount(*chart);
        int n = 0;
        for (ChartPlot &p : chart->plots) {
            // a scatter whose series are all smooth (or all without marks) is of that kind: the kind is not formatting a series has of its own
            bool kindSmooth = !p.series.isEmpty(), kindBare = !p.series.isEmpty();
            for (const ChartSeries &o : std::as_const(p.series)) {
                kindSmooth = kindSmooth && o.smooth;
                kindBare = kindBare && o.marker.symbol == ChartMarker::None;
            }
            const bool lines = p.type == ChartType::Scatter && p.lines;
            for (ChartSeries &s : p.series) {
                if (n++ != series) continue;
                s.color = chartStyleSeriesColor(*chart, series, total);
                s.colorFromFile = false;
                s.noFill = false;
                s.outline = ChartLine();
                s.kept = ChartKept();
                s.pointColors.clear();
                s.keptPoints.clear();
                s.pointLooks.clear();
                s.smooth = lines && (p.smooth || kindSmooth);
                s.marker = ChartMarker();
                if (((p.type == ChartType::Line || p.type == ChartType::Radar) && !p.markers) || (lines && kindBare)) s.marker.symbol = ChartMarker::None;
            }
        }
        break;
    }
    }
}

namespace {

// The series at a place (in order, plot by plot) with its plot, or null.
ChartSeries *seriesAtPlace(Chart *chart, int place, const ChartPlot **plotOut = nullptr)
{
    int n = 0;
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series)
            if (n++ == place) {
                if (plotOut) *plotOut = &p;
                return &s;
            }
    return nullptr;
}

} // namespace

ChartPointParts chartPointParts(const Chart &chart, int series)
{
    ChartPointParts parts;
    int n = 0;
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series) {
            Q_UNUSED(s);
            if (n++ != series) continue;
            parts.fill = parts.border = p.type == ChartType::Bar || p.type == ChartType::Pie || p.type == ChartType::Doughnut || p.bubbles;
            parts.pullOut = p.type == ChartType::Pie || p.type == ChartType::Doughnut;
            parts.marker = (p.type == ChartType::Line || p.type == ChartType::Radar || p.type == ChartType::Scatter) && !p.bubbles;
        }
    return parts;
}

int chartPointCount(const Chart &chart, int series)
{
    int n = 0;
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (n++ == series) return int(std::min<qsizetype>(std::max(s.values.size(), s.categories.size()), 1000000));
    return 0;
}

namespace {

// The format of a point; `followSeries`: as if it had no look of its own.
ChartPointFormat pointFormatIn(const Chart &chart, const ChartPlot &p, const ChartSeries &s, int point, bool followSeries)
{
    ChartPointFormat out;
    const bool slice = p.type == ChartType::Pie || p.type == ChartType::Doughnut;
    const auto own = s.pointLooks.constFind(point);
    const bool hasLook = !followSeries && own != s.pointLooks.cend();
    const bool hasColor = !followSeries && s.pointColors.contains(point);
    out.overridden = !followSeries && (hasLook || hasColor || s.keptPoints.contains(point));
    out.look.fill = hasColor ? s.pointColors.value(point) : slice && !chart.palette.isEmpty() ? chart.palette.value(point % chart.palette.size()) : s.color;
    out.look.noFill = hasLook ? own->noFill || s.noFill : s.noFill;
    out.look.line = hasLook && own->line.set ? own->line : s.outline;
    out.look.marker = hasLook && own->hasMarker ? own->marker.symbol : s.marker.symbol;
    out.explosion = hasLook && own->hasExplosion ? own->explosion : s.explosion;
    return out;
}

bool sameFormat(const ChartPointFormat &a, const ChartPointFormat &b)
{
    return a.look.fill == b.look.fill && a.look.noFill == b.look.noFill && a.look.line.none == b.look.line.none && a.look.line.color == b.look.line.color && a.look.line.width == b.look.line.width
           && a.look.marker == b.look.marker && a.explosion == b.explosion && a.overridden == b.overridden;
}

} // namespace

ChartPointFormat pointFormatOf(const Chart &chart, int series, int point)
{
    ChartPointFormat out;
    int n = 0;
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (n++ == series) out = pointFormatIn(chart, p, s, point, false);
    return out;
}

bool setPointFormat(Chart *chart, int series, int point, const ChartPointFormat &format)
{
    if (point < 0 || point >= chartPointCount(*chart, series)) return false;
    const ChartPointParts parts = chartPointParts(*chart, series);
    int n = 0;
    for (ChartPlot &p : chart->plots)
        for (ChartSeries &s : p.series) {
            if (n++ != series) continue;
            const ChartPointFormat before = pointFormatIn(*chart, p, s, point, false);
            const ChartPointFormat base = pointFormatIn(*chart, p, s, point, true);
            const ChartPartLook &l = format.look;
            ChartPointLook look = s.pointLooks.value(point);
            // Only what differs from the series is the point's own.
            if (parts.fill) look.noFill = l.noFill && !base.look.noFill;
            const bool sameLine = l.line.none == base.look.line.none && l.line.color == base.look.line.color && l.line.width == base.look.line.width;
            if (parts.border) {
                // (a border the point already has keeps its dash: the color, width, and none are what the person changes)
                const ChartLine had = look.line;
                look.line = sameLine ? ChartLine() : l.line;
                if (!sameLine) {
                    look.line.set = true;
                    if (had.set) look.line.dash = had.dash;
                }
            }
            if (parts.marker && l.marker != base.look.marker) {
                if (!look.hasMarker) look.marker = s.marker;
                look.hasMarker = true;
                look.marker.symbol = l.marker;
            } else if (parts.marker) {
                look.hasMarker = false;
            }
            look.hasExplosion = parts.pullOut && std::fabs(format.explosion - base.explosion) > 1e-9;
            look.explosion = look.hasExplosion ? std::clamp(format.explosion, 0.0, 400.0) : 0;
            if (parts.fill) {   // (a kind of chart that draws no fill of a point keeps what the file had)
                if (l.fill.isValid() && !l.noFill && l.fill != base.look.fill) s.pointColors.insert(point, l.fill);
                else s.pointColors.remove(point);
            }
            if (look.any()) s.pointLooks.insert(point, look);
            else s.pointLooks.remove(point);
            return !sameFormat(before, pointFormatIn(*chart, p, s, point, false));
        }
    return false;
}

bool pointHasOwnLook(const Chart &chart, int series, int point)
{
    int n = 0;
    for (const ChartPlot &p : chart.plots)
        for (const ChartSeries &s : p.series)
            if (n++ == series) return s.pointLooks.contains(point) || s.pointColors.contains(point);
    return false;
}

bool resetPointFormat(Chart *chart, int series, int point)
{
    ChartSeries *s = seriesAtPlace(chart, series);
    if (!s) return false;
    const bool had = s->pointLooks.contains(point) || s->pointColors.contains(point);
    // (what the file holds for the place beyond the look stays: the writer leaves out the element when nothing else is kept in it)
    s->pointLooks.remove(point);
    s->pointColors.remove(point);
    return had;
}

} // namespace jp::office::sheet

namespace jp::office::sheet {

namespace {

bool sameLook(const ChartFont &a, const ChartFont &b)
{
    return a.size == b.size && a.bold == b.bold && a.italic == b.italic && a.color == b.color && a.family == b.family;
}

// The title or the labels of the axis an element names, or null.
ChartAxis *textAxisOf(Chart *chart, ChartTextPart part)
{
    switch (part) {
    case ChartTextPart::AxisTitleH:
    case ChartTextPart::AxisLabelsH: return primaryAxis(chart, true);
    case ChartTextPart::AxisTitleV:
    case ChartTextPart::AxisLabelsV: return primaryAxis(chart, false);
    default: return nullptr;
    }
}

} // namespace

bool chartTextPartApplies(const Chart &chart, ChartTextPart part)
{
    Chart copy = chart;
    switch (part) {
    case ChartTextPart::Title: return chart.title.present;
    case ChartTextPart::Legend: return chart.legend.shown;
    case ChartTextPart::DataLabels:
        for (const ChartPlot &p : chart.plots)
            for (const ChartSeries &s : p.series)
                if (s.labels.shown()) return true;
        return false;
    case ChartTextPart::AxisTitleH:
    case ChartTextPart::AxisTitleV: {
        const ChartAxis *a = textAxisOf(&copy, part);
        return a && a->title.present;
    }
    case ChartTextPart::AxisLabelsH:
    case ChartTextPart::AxisLabelsV: {
        const ChartAxis *a = textAxisOf(&copy, part);
        return a && !a->deleted;
    }
    }
    return false;
}

ChartFont textLookOf(const Chart &chart, ChartTextPart part)
{
    Chart copy = chart;
    if (!chartTextPartApplies(chart, part)) return ChartFont();
    switch (part) {
    case ChartTextPart::Title: return chart.title.font;
    case ChartTextPart::Legend: return chart.legend.font;
    case ChartTextPart::DataLabels:
        for (const ChartPlot &p : chart.plots)
            for (const ChartSeries &s : p.series)
                if (s.labels.shown()) return s.labels.font;
        return ChartFont();
    case ChartTextPart::AxisTitleH:
    case ChartTextPart::AxisTitleV: return textAxisOf(&copy, part)->title.font;
    case ChartTextPart::AxisLabelsH:
    case ChartTextPart::AxisLabelsV: return textAxisOf(&copy, part)->font;
    }
    return ChartFont();
}

bool textPartDefaultBold(ChartTextPart part)
{
    return (part == ChartTextPart::Title || part == ChartTextPart::AxisTitleH || part == ChartTextPart::AxisTitleV) && kChartTitleDefaultBold;
}

bool textPartDrawnBold(const Chart &chart, ChartTextPart part)
{
    return chartTextBold(chart, textLookOf(chart, part), textPartDefaultBold(part));
}

bool textPartDrawnItalic(const Chart &chart, ChartTextPart part)
{
    return chartTextItalic(chart, textLookOf(chart, part));
}

bool setTextLook(Chart *chart, ChartTextPart part, const ChartFont &look)
{
    if (!chartTextPartApplies(*chart, part)) return false;
    ChartFont clean = look;
    clean.size = clean.size > 0 ? std::clamp(clean.size, 1.0, 400.0) : 0;
    clean.bold = clean.bold < 0 ? -1 : (clean.bold ? 1 : 0);
    clean.italic = clean.italic < 0 ? -1 : (clean.italic ? 1 : 0);
    clean.family = clean.family.left(200);
    bool changed = false;
    auto put = [&](ChartFont &f) {
        if (sameLook(f, clean)) return;
        f = clean;
        changed = true;
    };
    switch (part) {
    case ChartTextPart::Title: put(chart->title.font); break;
    case ChartTextPart::Legend: put(chart->legend.font); break;
    case ChartTextPart::DataLabels:
        for (ChartPlot &p : chart->plots)
            for (ChartSeries &s : p.series)
                if (s.labels.shown()) put(s.labels.font);
        break;
    case ChartTextPart::AxisTitleH:
    case ChartTextPart::AxisTitleV: put(textAxisOf(chart, part)->title.font); break;
    case ChartTextPart::AxisLabelsH:
    case ChartTextPart::AxisLabelsV: put(textAxisOf(chart, part)->font); break;
    }
    return changed;
}

} // namespace jp::office::sheet
