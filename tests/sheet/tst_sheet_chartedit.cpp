// Tests of changing a chart's model (libs/office/sheet/chartedit.h): its elements on and off, colors and looks, kinds, series, and the rows and columns switched. Each change is also written and read
// back, since a change that is not saved is not made.
#include "drawinghelpers.h"

#include "core/fonts.h"
#include "office/chart_write.h"
#include "office/theme.h"
#include "sheet/chartbook.h"
#include "sheet/chartedit.h"
#include "sheet/chartops.h"
#include "sheet/chartembed.h"
#include "sheet/chartmake.h"
#include "../chartembedhelpers.h"
#include "../chartowncases.h"

#include "io/zip.h"

#include <QRandomGenerator>
#include <QScopeGuard>

#include <algorithm>
#include <limits>

using namespace jp::office;

namespace {

CellRange range(const QString &text)
{
    CellRange r;
    parseRangeRef(text, &r);
    return r;
}

ChartPlan planOf(const QString &sel, ChartKind kind, int inRows = -1)
{
    // the cells of "Sheet1" A1:C4 are headers and numbers: the plan is made from the block as it is
    Q_UNUSED(inRows);
    const CellRange r = range(sel);
    return planChartFrom(QStringLiteral("Sheet1"), r, true, true, false, kind);
}

Chart columns(ChartKind kind = ChartKind::Column)
{
    return makeChart(kind, planOf(QStringLiteral("A1:C4"), kind), defaultTheme(), 3);
}

// A chart of the cells A1:C4 that keeps the workbook it reads beside it.
Chart bookChart()
{
    Chart c = columns();
    c.externalDataId = QStringLiteral("rId1");
    return c;
}

Chart roundTrip(const Chart &c)
{
    Chart r;
    QString why;
    if (!readChart(writeChartPart(c), defaultTheme(), ColorMap(), &r, &why)) qFatal("%s", qPrintable(why));
    return r;
}

} // namespace

class SheetChartEditTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // Error bars go on every series of a bar, line, or scatter chart by kind, come off again, and are kept through writing.
    void errorBarsGoOnAndOff()
    {
        Chart c = columns();
        QVERIFY(errorBarsKind(c).isEmpty());
        setErrorBars(&c, QStringLiteral("percentage"), 7);
        QCOMPARE(errorBarsKind(c), QStringLiteral("percentage"));
        for (const ChartSeries &s : seriesOf(c)) {
            QCOMPARE(s.errorBars.size(), 1);
            QCOMPARE(s.errorBars[0].value, 7.0);
        }
        const Chart back = roundTrip(c);
        QCOMPARE(errorBarsKind(back), QStringLiteral("percentage"));
        QCOMPARE(seriesOf(back)[1].errorBars[0].value, 7.0);
        setErrorBars(&c, QStringLiteral("stdErr"));
        QCOMPARE(errorBarsKind(c), QStringLiteral("stdErr"));
        setErrorBars(&c, QString());
        QVERIFY(errorBarsKind(c).isEmpty());
        Chart pie = columns(ChartKind::Pie);
        setErrorBars(&pie, QStringLiteral("fixedVal"));
        QVERIFY(errorBarsKind(pie).isEmpty());
    }

    // An area chart takes error bars too: they are set on its series, drawn, and kept through writing.
    void areaChartsTakeErrorBars()
    {
        Chart area = columns(ChartKind::Area);
        const QByteArray plain = chartSvg(area, QSizeF(480, 288));
        setErrorBars(&area, QStringLiteral("fixedVal"), 2);
        QCOMPARE(errorBarsKind(area), QStringLiteral("fixedVal"));
        QVERIFY(chartSvg(area, QSizeF(480, 288)) != plain);
        QCOMPARE(errorBarsKind(roundTrip(area)), QStringLiteral("fixedVal"));
    }

    // Custom error bars name the cells for each side, are kept through writing, and a one-sided pair makes a one-sided bar.
    void customErrorBarsNameTheirCells()
    {
        Chart c = columns();
        QVERIFY(customErrorBarRefs(c).isEmpty());
        setCustomErrorBars(&c, QStringLiteral("Sheet1!$E$2:$E$4"), QString());
        QCOMPARE(customErrorBarRefs(c), (QStringList{"Sheet1!$E$2:$E$4", QString()}));
        QCOMPARE(seriesOf(c)[0].errorBars[0].barType, QStringLiteral("plus"));
        const Chart back = roundTrip(c);
        QCOMPARE(errorBarsKind(back), QStringLiteral("cust"));
        QCOMPARE(customErrorBarRefs(back).value(0), QStringLiteral("Sheet1!$E$2:$E$4"));
        setErrorBars(&c, QStringLiteral("fixedVal"));
        QVERIFY(customErrorBarRefs(c).isEmpty());
    }

    // A scatter chart's x bars stay when the vertical ones are set, and the vertical bars keep their line and end caps when set again.
    void settingBarsKeepsTheOtherDirectionAndTheLook()
    {
        Chart c = columns(ChartKind::Scatter);
        for (ChartSeries &s : c.plots[0].series) {
            ChartErrorBars x;
            x.direction = QStringLiteral("x");
            x.valueType = QStringLiteral("fixedVal");
            x.value = 3;
            x.line.set = true;
            x.line.color = QColor("#00FF00");
            ChartErrorBars y;
            y.direction = QStringLiteral("y");
            y.valueType = QStringLiteral("percentage");
            y.noEndCap = true;
            y.line.set = true;
            y.line.color = QColor("#FF0000");
            s.errorBars = QVector<ChartErrorBars>{x, y};
        }
        setCustomErrorBars(&c, QStringLiteral("Sheet1!$E$2:$E$4"), QString());
        for (const ChartSeries &s : c.plots[0].series) {
            QCOMPARE(s.errorBars.size(), 2);
            QCOMPARE(s.errorBars[0].direction, QStringLiteral("x"));
            QCOMPARE(s.errorBars[0].value, 3.0);
            QCOMPARE(s.errorBars[0].line.color.name(), QStringLiteral("#00ff00"));
            QCOMPARE(s.errorBars[1].valueType, QStringLiteral("cust"));
            QVERIFY(s.errorBars[1].noEndCap);
            QCOMPARE(s.errorBars[1].line.color.name(), QStringLiteral("#ff0000"));
        }
        setErrorBars(&c, QStringLiteral("fixedVal"), 2);
        QCOMPARE(c.plots[0].series[0].errorBars.size(), 2);
        QCOMPARE(c.plots[0].series[0].errorBars[1].value, 2.0);
        QVERIFY(c.plots[0].series[0].errorBars[1].noEndCap);
    }

    // A percent-stacked area is drawn in percent, so it does not take error bars (in the units of the values): none are offered, set, or drawn; a stacked area does take them.
    void percentStackedAreasTakeNoErrorBars()
    {
        Chart area = columns(ChartKind::Area);
        QVERIFY(errorBarsApply(area));
        area.plots[0].grouping = ChartGrouping::PercentStacked;
        QVERIFY(!errorBarsApply(area));
        const QByteArray plain = chartSvg(area, QSizeF(480, 288));
        setErrorBars(&area, QStringLiteral("fixedVal"), 2);
        QVERIFY(errorBarsKind(area).isEmpty());
        for (ChartSeries &s : area.plots[0].series) {
            ChartErrorBars b;
            b.valueType = QStringLiteral("fixedVal");
            s.errorBars << b;
        }
        QCOMPARE(chartSvg(area, QSizeF(480, 288)), plain);   // (a file's bars are kept but not drawn out of scale)
        area.plots[0].grouping = ChartGrouping::Stacked;
        QVERIFY(errorBarsApply(area));
    }

    // A chart too small for the strips of field buttons draws without them and without a negative plot; a button with no name is not drawn.
    void tinyPivotChartsAndBlankNamesDrawNoButtons()
    {
        Chart c = columns();
        c.pivotName = QStringLiteral("[Book1.xlsx]Sheet1!PivotTable1");
        setPivotButtons(&c, PivotButton::All, true);
        c.pivotButtons.categoryNames = QStringList{QString(), QStringLiteral("Region")};
        c.pivotButtons.filterNames = QStringList{QStringLiteral("Year")};
        const QByteArray small = chartSvg(c, QSizeF(120, 60));
        QVERIFY(!small.contains("Region") && !small.contains("Year"));
        QVERIFY(!small.contains("NaN") && !small.contains("-nan"));
        c.pivotButtons.categoryNames = QStringList{QString()};
        c.pivotButtons.filterNames.clear();
        const QByteArray blank = chartSvg(c, QSizeF(480, 288));
        c.pivotButtons.categoryNames.clear();
        QCOMPARE(blank, chartSvg(c, QSizeF(480, 288)));
    }

    // The field buttons of a pivot chart go on and off by kind and are kept through writing; a chart that follows no table has none.
    void pivotChartFieldButtonsGoOnAndOff()
    {
        Chart c = columns();
        setPivotButtons(&c, PivotButton::All, true);
        QVERIFY(!pivotButtonsOn(c, PivotButton::All));   // (no table: no buttons)
        c.pivotName = QStringLiteral("[Book1.xlsx]Sheet1!PivotTable1");
        setPivotButtons(&c, PivotButton::All, true);
        QVERIFY(pivotButtonsOn(c, PivotButton::All));
        setPivotButtons(&c, PivotButton::Legend, false);
        QVERIFY(!pivotButtonsOn(c, PivotButton::Legend) && pivotButtonsOn(c, PivotButton::Axis) && !pivotButtonsOn(c, PivotButton::All));
        const Chart back = roundTrip(c);
        QVERIFY(!pivotButtonsOn(back, PivotButton::Legend) && pivotButtonsOn(back, PivotButton::Filter) && pivotButtonsOn(back, PivotButton::Value));
        // the buttons are drawn with the fields' names, and take room of their own
        const QByteArray plain = chartSvg(c, QSizeF(480, 288));
        c.pivotButtons.categoryNames = QStringList{QStringLiteral("Region")};
        c.pivotButtons.filterNames = QStringList{QStringLiteral("Year")};
        const QByteArray drawn = chartSvg(c, QSizeF(480, 288));
        QVERIFY(drawn != plain && drawn.contains("Region") && drawn.contains("Year"));
        setPivotButtons(&c, PivotButton::All, false);
        QVERIFY(!chartSvg(c, QSizeF(480, 288)).contains("Region"));
    }

    // Drop lines, high-low lines, and up-down bars are offered for line plots (the last two with two series or more), set on every plot that takes them, and kept through writing.
    void linesBetweenSeriesGoOnAndOff()
    {
        Chart col = columns();
        QVERIFY(!plotLinesApply(col, PlotLines::Drop));
        Chart c = columns(ChartKind::Line);
        QVERIFY(plotLinesApply(c, PlotLines::Drop) && plotLinesApply(c, PlotLines::HighLow) && plotLinesApply(c, PlotLines::UpDown));
        QVERIFY(!plotLinesOn(c, PlotLines::HighLow));
        setPlotLines(&c, PlotLines::HighLow, true);
        setPlotLines(&c, PlotLines::UpDown, true);
        QVERIFY(plotLinesOn(c, PlotLines::HighLow) && plotLinesOn(c, PlotLines::UpDown) && !plotLinesOn(c, PlotLines::Drop));
        const Chart back = roundTrip(c);
        QVERIFY(plotLinesOn(back, PlotLines::HighLow) && plotLinesOn(back, PlotLines::UpDown));
        setPlotLines(&c, PlotLines::HighLow, false);
        QVERIFY(!plotLinesOn(c, PlotLines::HighLow));
        Chart area = columns(ChartKind::Area);
        QVERIFY(plotLinesApply(area, PlotLines::Drop) && !plotLinesApply(area, PlotLines::HighLow));
    }

    // The data table is offered for columns, lines, and areas, comes on with the lines and outline (no keys), has each of its four options set alone, and is kept through writing.
    void theDataTableGoesOnAndOffWithItsOptions()
    {
        Chart c = columns();
        QVERIFY(dataTableApplies(c) && !dataTableOn(c, DataTablePart::Table));
        setDataTable(&c, DataTablePart::Keys, true);   // (nothing to set while the table is off)
        QVERIFY(!dataTableOn(c, DataTablePart::Table) && !dataTableOn(c, DataTablePart::Keys));
        setDataTable(&c, DataTablePart::Table, true);
        QVERIFY(dataTableOn(c, DataTablePart::Table) && dataTableOn(c, DataTablePart::RowLines) && dataTableOn(c, DataTablePart::ColumnLines) && dataTableOn(c, DataTablePart::Outline));
        QVERIFY(!dataTableOn(c, DataTablePart::Keys));
        setDataTable(&c, DataTablePart::Keys, true);
        setDataTable(&c, DataTablePart::ColumnLines, false);
        const Chart back = roundTrip(c);
        QVERIFY(dataTableOn(back, DataTablePart::Keys) && !dataTableOn(back, DataTablePart::ColumnLines) && dataTableOn(back, DataTablePart::RowLines) && dataTableOn(back, DataTablePart::Outline));
        setDataTable(&c, DataTablePart::Table, false);
        QVERIFY(!dataTableOn(c, DataTablePart::Table) && !roundTrip(c).dataTable.present);
        QVERIFY(dataTableApplies(columns(ChartKind::Line)) && dataTableApplies(columns(ChartKind::Area)));
        // a change of kind to one that has no table leaves it out of the file
        Chart withTable = columns();
        setDataTable(&withTable, DataTablePart::Table, true);
        QVERIFY(writeChartPart(withTable).contains("c:dTable"));
        for (ChartKind kind : {ChartKind::Pie, ChartKind::Bar, ChartKind::Scatter}) {
            const Chart changed = withKind(withTable, kind, defaultTheme());
            QVERIFY(!dataTableApplies(changed));
            QVERIFY(!writeChartPart(changed).contains("c:dTable"));
        }
        QVERIFY(!dataTableApplies(columns(ChartKind::Pie)) && !dataTableApplies(columns(ChartKind::Bar)) && !dataTableApplies(columns(ChartKind::Scatter)));
    }

    // "Value from cells" is set for every series from a reference, taken away again, and kept through writing and reading.
    void dataLabelsReadTheirWordsFromCells()
    {
        Chart c = columns();
        QVERIFY(dataLabelsCellsRef(c).isEmpty());
        setDataLabelsFromCells(&c, QStringLiteral("Sheet1!$D$2:$D$4"));
        QCOMPARE(dataLabelsCellsRef(c), QStringLiteral("Sheet1!$D$2:$D$4"));
        for (const ChartSeries &s : seriesOf(c)) {
            QVERIFY(s.labels.cells);
            QCOMPARE(s.labelCellsRef, QStringLiteral("Sheet1!$D$2:$D$4"));
        }
        const Chart back = roundTrip(c);
        QCOMPARE(dataLabelsCellsRef(back), QStringLiteral("Sheet1!$D$2:$D$4"));
        QVERIFY(seriesOf(back)[1].labels.cells);
        setDataLabelsFromCells(&c, QString());
        QVERIFY(dataLabelsCellsRef(c).isEmpty());
        QVERIFY(!seriesOf(c)[0].labels.shown());
    }

    // The elements of a chart on and off, and what the checks of a menu are told; each change is the same after the chart is written and read.
    void elementsGoOnAndOffAndStay()
    {
        Chart c = columns();
        ChartElements e = elementsOf(c);
        QVERIFY(!e.title && e.hasHorizontal && e.hasVertical && e.axisHorizontal && e.axisVertical && e.gridHorizontal && !e.gridVertical && e.legend);
        QCOMPARE(e.legendPosition, QStringLiteral("b"));
        setChartTitle(&c, TitleMode::Above);
        setAxisTitle(&c, true, true);
        setAxisTitle(&c, false, true);
        setGridlines(&c, false, false, true);   // (lines up and down)
        setGridlines(&c, true, true, true);     // (minor lines across)
        setLegend(&c, QStringLiteral("t"));
        setDataLabels(&c, true, QStringLiteral("outEnd"));
        setAxisShown(&c, true, false);
        for (const Chart &x : {c, roundTrip(c)}) {
            e = elementsOf(x);
            QVERIFY(e.title && !e.titleOverlay);
            QVERIFY(e.axisTitleHorizontal && e.axisTitleVertical);
            QVERIFY(e.gridVertical && e.gridHorizontal && e.minorGridHorizontal && !e.minorGridVertical);
            QCOMPARE(e.legendPosition, QStringLiteral("t"));
            QVERIFY(e.labels);
            QCOMPARE(e.labelPosition, QStringLiteral("outEnd"));
            QVERIFY(!e.axisHorizontal && e.axisVertical);
        }
        QCOMPARE(roundTrip(c).title.text, QStringLiteral("Chart Title"));
        QCOMPARE(primaryAxis(roundTrip(c), true)->title.text, QStringLiteral("Axis Title"));
        setChartTitle(&c, TitleMode::Overlay);
        QVERIFY(roundTrip(c).title.overlay);
        setChartTitle(&c, TitleMode::None);
        setLegend(&c, QString());
        setDataLabels(&c, false);
        setAxisShown(&c, true, true);
        setAxisTitle(&c, true, false);
        setGridlines(&c, false, false, false);
        e = elementsOf(roundTrip(c));
        QVERIFY(!e.title && !e.legend && !e.labels && e.axisHorizontal && !e.axisTitleHorizontal && !e.gridVertical);
        // bars across: the category axis runs up the chart, so lines across it are the value axis' ... the other way round
        Chart bars = columns(ChartKind::Bar);
        QVERIFY(primaryAxis(bars, false)->kind == ChartAxis::Category);
        setGridlines(&bars, true, false, false);   // (across: those of the axis that runs up, the categories')
        QVERIFY(!primaryAxis(bars, false)->majorGridlines);
        setGridlines(&bars, false, false, true);   // (up and down: the value axis, along the bottom)
        QVERIFY(primaryAxis(bars, true)->majorGridlines);
        // a pie has no axes: the changes to them do nothing and nothing breaks
        Chart pie = columns(ChartKind::Pie);
        e = elementsOf(pie);
        QVERIFY(!e.hasHorizontal && !e.hasVertical);
        setAxisTitle(&pie, true, true);
        setGridlines(&pie, true, false, true);
        setDataLabels(&pie, true, QStringLiteral("bestFit"));
        QVERIFY(pie.plots[0].series[0].labels.percent);
        QVERIFY(roundTrip(pie).plots[0].series[0].labels.percent);
    }

    // Lines a person turns on in a chart that was read from a file are saved with the gray and the width they are drawn with, as those of a new chart are. The other lines of the chart, which its file
    // left with no look, stay as they were.
    void linesTurnedOnInAChartFromAFileAreSavedWithTheirLook()
    {
        const auto fromFile = [](const Chart &made) {   // (as another program writes it: the lines with no look)
            Chart r;
            QString why;
            if (!readChart(writeChartPart(made, false), defaultTheme(), ColorMap(), &r, &why)) qFatal("%s", qPrintable(why));
            return r;
        };
        const QColor gray = chartLineColor(columns());
        const auto gridHasLook = [&](const Chart &c, bool horizontal) {
            const ChartLine l = primaryAxis(roundTrip(c), horizontal)->gridline;
            return l.set && !l.none && l.color == gray && l.width == kChartLineWidth;
        };
        const auto lineHasLook = [&](const Chart &c, bool horizontal) {
            const ChartLine l = primaryAxis(roundTrip(c), horizontal)->line;
            return l.set && !l.none && l.color == gray && l.width == kChartLineWidth;
        };
        Chart c = fromFile(columns());
        QVERIFY(!c.madeHere && primaryAxis(c, false)->majorGridlines);
        QVERIFY(!gridHasLook(c, false) && !lineHasLook(c, true));
        setGridlines(&c, false, false, true);
        QVERIFY(gridHasLook(c, true));
        QVERIFY(!primaryAxis(roundTrip(c), false)->gridline.set);   // (the ones of the file)
        setGridlines(&c, true, false, true);                        // (on already: nothing is turned on)
        QVERIFY(!primaryAxis(c, false)->gridline.set);
        // the same by the call the word processor makes
        Chart word = fromFile(columns());
        QVERIFY(chartSetGridlines(word, ChartAxisKind::Category, true, false));
        QVERIFY(gridHasLook(word, true));
        QVERIFY(!primaryAxis(word, false)->gridline.set);
        // an axis taken away and shown again
        setAxisShown(&c, true, false);
        c = fromFile(c);
        QVERIFY(!primaryAxis(c, true)->line.set);
        setAxisShown(&c, true, true);
        QVERIFY(lineHasLook(c, true) && !primaryAxis(c, false)->line.set);
        QVERIFY(chartSetAxis(word, ChartAxisKind::Value, false));
        word = fromFile(word);
        QVERIFY(chartSetAxis(word, ChartAxisKind::Value, true));
        QVERIFY(lineHasLook(word, false) && !primaryAxis(word, true)->line.set);
        // a look the file gives is kept when the lines are turned off and on
        Chart red = fromFile(columns());
        primaryAxis(&red, false)->gridline.set = true;
        primaryAxis(&red, false)->gridline.color = QColor(Qt::red);
        primaryAxis(&red, false)->gridline.width = 2;
        setGridlines(&red, true, false, false);
        setGridlines(&red, true, false, true);
        QCOMPARE(primaryAxis(roundTrip(red), false)->gridline.color, QColor(Qt::red));
        QCOMPARE(primaryAxis(roundTrip(red), false)->gridline.width, 2.0);
        // a pie from a file made a column chart: its axes and gridlines are new; a column chart made a line chart has the ones it had
        Chart pie = fromFile(columns(ChartKind::Pie));
        QVERIFY(chartSetForm(pie, ChartForm::Column, defaultTheme()));
        QVERIFY(!pie.madeHere && gridHasLook(pie, false) && lineHasLook(pie, true) && lineHasLook(pie, false));
        Chart lines = fromFile(columns());
        QVERIFY(chartSetForm(lines, ChartForm::Line, defaultTheme()));
        QVERIFY(primaryAxis(lines, false)->majorGridlines && !primaryAxis(lines, false)->gridline.set && !primaryAxis(lines, true)->line.set);
    }

    // Leader lines are on or off for every series that has labels, and a file keeps which.
    void leaderLinesAreSetForTheSeriesWithLabels()
    {
        Chart c = columns();
        QVERIFY(!dataLabelLeaderLines(c));   // (no labels: nothing to lead)
        setDataLabels(&c, true);
        QVERIFY(!dataLabelLeaderLines(c));
        setDataLabelLeaderLines(&c, true);
        QVERIFY(dataLabelLeaderLines(c));
        for (const ChartPlot &p : c.plots)
            for (const ChartSeries &s : p.series) QCOMPARE(s.labels.leaderLines, 1);
        QVERIFY(dataLabelLeaderLines(roundTrip(c)));
        setDataLabelLeaderLines(&c, false);
        QVERIFY(!dataLabelLeaderLines(c));
        QVERIFY(!dataLabelLeaderLines(roundTrip(c)));
    }

    // What a data label holds (the value, the category's name, the series' name, the percentage), what stands between them, and the number format: set for every series, kept by a save and a read.
    void dataLabelsHoldWhatIsChosen()
    {
        Chart c = columns();
        QVERIFY(!labelPartsOf(c).value);
        ChartLabelParts parts;
        parts.value = true;
        parts.category = true;
        parts.separator = QStringLiteral("; ");
        parts.format = QStringLiteral("0.0");
        setDataLabelParts(&c, parts);   // (none were shown: the labels come on, in the usual place)
        for (const Chart &x : {c, roundTrip(c)}) {
            const ChartLabelParts got = labelPartsOf(x);
            QVERIFY(got.value && got.category && !got.series && !got.percent);
            QCOMPARE(got.separator, QStringLiteral("; "));
            QCOMPARE(got.format, QStringLiteral("0.0"));
            for (const ChartPlot &p : x.plots)
                for (const ChartSeries &s : p.series) QVERIFY(s.labels.shown());
        }
        QVERIFY(elementsOf(c).labels);
        // the position is kept when the contents change
        setDataLabels(&c, true, QStringLiteral("outEnd"));
        parts.series = true;
        parts.value = false;
        setDataLabelParts(&c, parts);
        QCOMPARE(elementsOf(c).labelPosition, QStringLiteral("outEnd"));
        QVERIFY(labelPartsOf(roundTrip(c)).series && !labelPartsOf(roundTrip(c)).value);
        // everything off takes the labels away
        setDataLabelParts(&c, ChartLabelParts());
        QVERIFY(!elementsOf(c).labels);
    }

    // An axis formatted as a person does in its pane: bounds, units, order, where the other axis crosses, number format, tick marks, label place and turn; only those parts change, the rest of
    // the axis is as it was, and the file holds them.
    void anAxisIsFormatted()
    {
        Chart c = columns();
        const ChartAxis before = *primaryAxis(c, false);
        ChartAxis edit = before;
        edit.autoMin = false;
        edit.min = 5;
        edit.autoMax = false;
        edit.max = 50;
        edit.majorUnit = 10;
        edit.minorUnit = 2;
        edit.reversed = true;
        edit.crosses = QStringLiteral("max");
        edit.format = QStringLiteral("0.0");
        edit.formatLinked = false;
        edit.majorTick = QStringLiteral("in");
        edit.minorTick = QStringLiteral("cross");
        edit.labelPosition = QStringLiteral("low");
        edit.hasRotation = true;
        edit.labelRotation = -45;
        edit.title.text = QStringLiteral("not changed by this");
        setAxisFormat(&c, false, false, edit);
        for (const Chart &x : {c, roundTrip(c)}) {
            const ChartAxis *a = primaryAxis(x, false);
            QVERIFY(!a->autoMin && !a->autoMax);
            QCOMPARE(a->min, 5.0);
            QCOMPARE(a->max, 50.0);
            QCOMPARE(a->majorUnit, 10.0);
            QCOMPARE(a->minorUnit, 2.0);
            QVERIFY(a->reversed);
            QCOMPARE(a->crosses, QStringLiteral("max"));
            QCOMPARE(a->format, QStringLiteral("0.0"));
            QVERIFY(!a->formatLinked);
            QCOMPARE(a->majorTick, QStringLiteral("in"));
            QCOMPARE(a->minorTick, QStringLiteral("cross"));
            QCOMPARE(a->labelPosition, QStringLiteral("low"));
            QVERIFY(a->hasRotation);
            QCOMPARE(a->labelRotation, -45.0);
            QCOMPARE(a->title.text, before.title.text);   // (the title is not part of what the pane sets)
            QCOMPARE(a->id, before.id);
        }
        // the other axis is not touched
        QCOMPARE(primaryAxis(c, true)->reversed, false);
        // back to automatic
        setAxisFormat(&c, false, false, before);
        QVERIFY(primaryAxis(roundTrip(c), false)->autoMin);
        QVERIFY(!primaryAxis(roundTrip(c), false)->reversed);
        // an axis the chart does not have: nothing happens (a pie)
        Chart pie = columns(ChartKind::Pie);
        setAxisFormat(&pie, false, false, edit);
        QVERIFY(!primaryAxis(pie, false));
    }

    // Issue 400: a change to an axis of a copy of a chart changes that copy only. (The copies share their axes until one is changed, so a change written into the shared axes changed the
    // chart it was copied from too, and Format Chart Text then found nothing new to set.)
    void anAxisChangedOnACopyLeavesTheChartItWasCopiedFrom()
    {
        for (const ChartKind kind : {ChartKind::Line, ChartKind::Column}) {
            Chart c = columns(kind);
            setAxisTitleText(&c, true, QStringLiteral("Months"));
            setAxisTitleText(&c, false, QStringLiteral("Amount"));
            const Chart first = c;
            Chart copy = c;
            ChartFont f;
            f.size = 7;
            QVERIFY(setTextLook(&copy, ChartTextPart::AxisTitleH, f));
            f.bold = 1;
            QVERIFY(setTextLook(&copy, ChartTextPart::AxisLabelsV, f));
            setAxisTitleText(&copy, false, QStringLiteral("Total"));
            setAxisShown(&copy, true, false);
            QCOMPARE(textLookOf(copy, ChartTextPart::AxisTitleH).size, 7.0);
            QCOMPARE(textLookOf(copy, ChartTextPart::AxisLabelsV).bold, 1);
            QCOMPARE(primaryAxis(copy, false)->title.text, QStringLiteral("Total"));
            QVERIFY(primaryAxis(copy, true)->deleted);
            // (the chart it was copied from, and the one copied before, are as they were)
            for (const Chart &x : {c, first}) {
                QCOMPARE(textLookOf(x, ChartTextPart::AxisTitleH).size, 0.0);
                QCOMPARE(textLookOf(x, ChartTextPart::AxisLabelsV).bold, -1);
                QCOMPARE(primaryAxis(x, false)->title.text, QStringLiteral("Amount"));
                QVERIFY(!primaryAxis(x, true)->deleted);
            }
            // (and the same set again on the copy is no change)
            QVERIFY(!setTextLook(&copy, ChartTextPart::AxisLabelsV, f));
        }
    }

    // An axis a pane made is refused when its lowest value is not under its highest (both set) or a unit is negative; automatic values are not compared.
    void anAxisThatCannotBeUsedIsFound()
    {
        Chart c = columns();
        ChartAxis a = *primaryAxis(c, false);
        QVERIFY(axisFormatProblem(a).isEmpty());
        a.autoMin = false;
        a.min = 10;
        QVERIFY(axisFormatProblem(a).isEmpty());   // (the highest is automatic)
        a.autoMax = false;
        a.max = 10;
        QVERIFY(!axisFormatProblem(a).isEmpty());
        a.max = 5;
        QVERIFY(!axisFormatProblem(a).isEmpty());
        a.max = 20;
        QVERIFY(axisFormatProblem(a).isEmpty());
        a.majorUnit = -1;
        QVERIFY(!axisFormatProblem(a).isEmpty());
        a.majorUnit = 0;
        a.minorUnit = -0.5;
        QVERIFY(!axisFormatProblem(a).isEmpty());
    }

    void aSingleSeriesTitleIsItsName()
    {
        Chart c = makeChart(ChartKind::Column, planOf(QStringLiteral("A1:B4"), ChartKind::Column), defaultTheme());
        QVERIFY(c.title.present && c.title.automatic);
        setChartTitle(&c, TitleMode::None);
        setChartTitle(&c, TitleMode::Above);
        QVERIFY(c.title.automatic);
        Chart two = columns();
        setChartTitle(&two, TitleMode::Above);
        QVERIFY(two.title.present && !two.title.automatic);
    }

    void labelPositionsFollowTheKind()
    {
        QVERIFY(labelPositionsFor(columns()).contains(QStringLiteral("outEnd")));
        QVERIFY(!labelPositionsFor(columns(ChartKind::ColumnStacked)).contains(QStringLiteral("outEnd")));
        QVERIFY(labelPositionsFor(columns(ChartKind::Line)).contains(QStringLiteral("t")));
        QVERIFY(labelPositionsFor(columns(ChartKind::Pie)).contains(QStringLiteral("bestFit")));
        QVERIFY(labelPositionsFor(columns(ChartKind::Area)).isEmpty());
    }

    // The looks of the chart area, the plot area, and a series are set one part at a time, written, and read again.
    void thePartsOfAChartTakeALookEachAndItIsWritten()
    {
        Chart c = columns();
        QVERIFY(!partLookOf(c, ChartPart::Area).fill.isValid() || partLookOf(c, ChartPart::Area).fill != QColor(Qt::yellow));
        ChartPartLook area;
        area.fill = QColor(Qt::yellow);
        setPartLook(&c, ChartPart::Area, 0, area);
        ChartPartLook plot;
        plot.fill = QColor(0xEE, 0xEE, 0xFF);
        plot.line.set = true;
        plot.line.color = QColor(Qt::blue);
        plot.line.width = 2;
        setPartLook(&c, ChartPart::Plot, 0, plot);
        ChartPartLook series = partLookOf(c, ChartPart::Series, 1);
        series.fill = QColor(0x12, 0x34, 0x56);
        series.line.set = true;
        series.line.color = QColor(Qt::red);
        series.line.width = 3;
        setPartLook(&c, ChartPart::Series, 1, series);
        const Chart back = roundTrip(c);
        QCOMPARE(partLookOf(back, ChartPart::Area).fill.name(), QStringLiteral("#ffff00"));
        QCOMPARE(partLookOf(back, ChartPart::Plot).fill.name(), QStringLiteral("#eeeeff"));
        QCOMPARE(partLookOf(back, ChartPart::Plot).line.width, 2.0);
        QCOMPARE(partLookOf(back, ChartPart::Series, 1).fill.name(), QStringLiteral("#123456"));
        QCOMPARE(partLookOf(back, ChartPart::Series, 1).line.color.name(), QStringLiteral("#ff0000"));
        // the other series is as it was, and a place with no series gives an empty look
        QCOMPARE(partLookOf(back, ChartPart::Series, 0).fill.name(), partLookOf(columns(), ChartPart::Series, 0).fill.name());
        QVERIFY(!partLookOf(back, ChartPart::Series, 9).fill.isValid());
        // no fill takes the fill away, for the page and for the plot (which is written as no fill, not as a fill that was never set)
        ChartPartLook none;
        none.noFill = true;
        setPartLook(&c, ChartPart::Area, 0, none);
        QVERIFY(roundTrip(c).backgroundNone);
        setPartLook(&c, ChartPart::Plot, 0, none);
        const Chart noPlot = roundTrip(c);
        QVERIFY(noPlot.plotNone && !noPlot.plotFill.isValid());
        QVERIFY(partLookOf(noPlot, ChartPart::Plot).noFill);
        plot.fill = QColor(0xAA, 0xBB, 0xCC);
        setPartLook(&c, ChartPart::Plot, 0, plot);
        QVERIFY(!roundTrip(c).plotNone);
    }

    // Reset to Match Style takes away what was set on one part and leaves the others; what it leaves is what the style gives, for a style of accents in turn and for one of shades.
    void aPartIsResetToMatchItsStyle()
    {
        for (int style : {2, 3}) {
            Chart c = columns();
            c.style = style;
            c = roundTrip(c);
            QCOMPARE(c.styleBase.isValid(), style == 3);
            const QColor first = chartStyleSeriesColor(c, 0, 2), second = chartStyleSeriesColor(c, 1, 2);
            QVERIFY(first != second);
            if (style == 3) QVERIFY(second != c.palette[1]);
            ChartPartLook area;
            area.fill = QColor(Qt::yellow);
            area.line.set = true;
            area.line.width = 3;
            setPartLook(&c, ChartPart::Area, 0, area);
            setPartLook(&c, ChartPart::Plot, 0, area);
            ChartPartLook look = partLookOf(c, ChartPart::Series, 0);
            look.fill = QColor(0x12, 0x34, 0x56);
            look.line.set = true;
            look.line.width = 4;
            look.smooth = true;
            look.marker = ChartMarker::Star;
            setPartLook(&c, ChartPart::Series, 0, look);
            look = partLookOf(c, ChartPart::Series, 1);
            look.noFill = true;
            setPartLook(&c, ChartPart::Series, 1, look);
            // the series alone: its color is the style's, its stroke, line, and marks are gone, and nothing else changed
            resetPartToStyle(&c, ChartPart::Series, 0);
            const ChartPartLook now = partLookOf(c, ChartPart::Series, 0);
            QCOMPARE(now.fill, first);
            QVERIFY(!now.noFill && !now.line.set && !now.smooth && now.marker == ChartMarker::Auto);
            QVERIFY(partLookOf(c, ChartPart::Series, 1).noFill);
            QCOMPARE(partLookOf(c, ChartPart::Area).fill, QColor(Qt::yellow));
            // the other series, then the page and the plot
            resetPartToStyle(&c, ChartPart::Series, 1);
            QCOMPARE(partLookOf(c, ChartPart::Series, 1).fill, second);
            QVERIFY(!partLookOf(c, ChartPart::Series, 1).noFill);
            resetPartToStyle(&c, ChartPart::Area, 0);
            QVERIFY(!partLookOf(c, ChartPart::Area).fill.isValid() && !partLookOf(c, ChartPart::Area).line.set);
            QCOMPARE(partLookOf(c, ChartPart::Plot).fill, QColor(Qt::yellow));
            resetPartToStyle(&c, ChartPart::Plot, 0);
            QVERIFY(!partLookOf(c, ChartPart::Plot).fill.isValid() && !partLookOf(c, ChartPart::Plot).line.set);
            // a series the chart does not have changes nothing, and a reset of what matches the style is no change
            const QByteArray written = writeChartPart(c);
            resetPartToStyle(&c, ChartPart::Series, 9);
            resetPartToStyle(&c, ChartPart::Series, 0);
            QCOMPARE(writeChartPart(c), written);
            // and what was reset is what the file keeps
            const Chart back = roundTrip(c);
            QCOMPARE(partLookOf(back, ChartPart::Series, 0).fill.name(), chartStyleSeriesColor(back, 0, 2).name());
            QVERIFY(!partLookOf(back, ChartPart::Area).fill.isValid());
        }
    }

    // Reset on the chart area takes away what a look set on the page and on its text: after the dark look the page has no fill and the text is the theme's again, not white on nothing.
    void resetOfTheChartAreaGivesBackTheTextOfTheStyle()
    {
        Chart c = roundTrip(columns());
        QVERIFY(c.styleText.isValid());
        const QColor text = c.textColor;
        applyChartStyle(&c, 2);
        QCOMPARE(c.textColor, QColor(Qt::white));
        QVERIFY(c.font.color.isValid() && c.background.isValid());
        resetPartToStyle(&c, ChartPart::Series, 0);   // (another part: the page and its text stay)
        QVERIFY(c.background.isValid() && c.textColor == QColor(Qt::white) && c.font.color.isValid());
        resetPartToStyle(&c, ChartPart::Area, 0);
        QVERIFY(!c.background.isValid() && !c.border.set);
        QVERIFY(!c.font.color.isValid());
        QCOMPARE(c.textColor, text);
        // and what is written has no light text left
        QVERIFY(!roundTrip(c).font.color.isValid());
    }

    // Reset on a series takes away what the series has of its own and leaves what its kind gives it: a smooth line of a kind that is smooth stays, and a scatter kind without marks gets none.
    void resetOfASeriesKeepsWhatItsKindGives()
    {
        Chart smooth = roundTrip(withKind(columns(), ChartKind::ScatterSmooth, defaultTheme()));
        QCOMPARE(kindOfChart(smooth), ChartKind::ScatterSmooth);
        resetPartToStyle(&smooth, ChartPart::Series, 0);
        QCOMPARE(kindOfChart(smooth), ChartKind::ScatterSmooth);
        QVERIFY(partLookOf(smooth, ChartPart::Series, 0).smooth && partLookOf(smooth, ChartPart::Series, 1).smooth);
        // straight lines: one series set smooth by hand goes back to straight
        Chart lines = roundTrip(withKind(columns(), ChartKind::ScatterLines, defaultTheme()));
        ChartPartLook look = partLookOf(lines, ChartPart::Series, 0);
        look.smooth = true;
        setPartLook(&lines, ChartPart::Series, 0, look);
        QVERIFY(partLookOf(lines, ChartPart::Series, 0).smooth && kindOfChart(lines) == ChartKind::ScatterLines);
        resetPartToStyle(&lines, ChartPart::Series, 0);
        QVERIFY(!partLookOf(lines, ChartPart::Series, 0).smooth);
        // lines with no marks (every series says none): reset puts none on
        Chart bare = roundTrip(withKind(columns(), ChartKind::ScatterLines, defaultTheme()));
        for (ChartPlot &p : bare.plots)
            for (ChartSeries &sr : p.series) sr.marker.symbol = ChartMarker::None;
        resetPartToStyle(&bare, ChartPart::Series, 1);
        QCOMPARE(partLookOf(bare, ChartPart::Series, 1).marker, ChartMarker::None);
        QCOMPARE(partLookOf(bare, ChartPart::Series, 0).marker, ChartMarker::None);
        // marks only: never smooth; a line chart without marks has none after a reset
        Chart marks = roundTrip(withKind(columns(), ChartKind::Scatter, defaultTheme()));
        look = partLookOf(marks, ChartPart::Series, 0);
        look.smooth = true;
        setPartLook(&marks, ChartPart::Series, 0, look);
        resetPartToStyle(&marks, ChartPart::Series, 0);
        QVERIFY(!partLookOf(marks, ChartPart::Series, 0).smooth);
        Chart line = roundTrip(withKind(columns(), ChartKind::Line, defaultTheme()));
        look = partLookOf(line, ChartPart::Series, 0);
        look.marker = ChartMarker::Star;
        setPartLook(&line, ChartPart::Series, 0, look);
        resetPartToStyle(&line, ChartPart::Series, 0);
        QCOMPARE(partLookOf(line, ChartPart::Series, 0).marker, ChartMarker::None);
    }

    // After Colors, Reset gives a series the color the scheme gave it (not the color of the file's style), for a style of one color and for one of accents in turn, and the scheme named "default"
    // gives the theme's own back; a look does not recolor the series, so Reset gives what it did before.
    void resetAfterColorsGivesTheSchemesColor()
    {
        for (int style : {2, 3}) {
            Chart c = columns();
            c.style = style;
            c = roundTrip(c);
            const QColor before = chartStyleSeriesColor(c, 1, 2);
            applyChartStyle(&c, 2);
            resetPartToStyle(&c, ChartPart::Series, 1);
            QCOMPARE(partLookOf(c, ChartPart::Series, 1).fill, before);
            const int scheme = 3;
            applyColorScheme(&c, scheme);
            const QColor given = chartSchemeColor(c, scheme, 1);
            QVERIFY(given.isValid() && given != before);
            QCOMPARE(partLookOf(c, ChartPart::Series, 1).fill, given);
            ChartPartLook look = partLookOf(c, ChartPart::Series, 1);
            look.fill = QColor(0x12, 0x34, 0x56);
            setPartLook(&c, ChartPart::Series, 1, look);
            resetPartToStyle(&c, ChartPart::Series, 1);
            QCOMPARE(partLookOf(c, ChartPart::Series, 1).fill.name(), given.name());
            QCOMPARE(chartStyleSeriesColor(c, 0, 2).name(), chartSchemeColor(c, scheme, 0).name());
            // the scheme of the theme's own colors (the first): its colors are the chart's palette as it was read
            const QVector<QColor> palette = c.originalPalette;
            QVERIFY(!palette.isEmpty());
            applyColorScheme(&c, 0);
            QCOMPARE(c.palette, palette);
            look.fill = QColor(0x65, 0x43, 0x21);
            setPartLook(&c, ChartPart::Series, 1, look);
            resetPartToStyle(&c, ChartPart::Series, 1);
            QCOMPARE(partLookOf(c, ChartPart::Series, 1).fill.name(), palette[1 % palette.size()].name());
        }
    }

    // Chart Kind after a Reset leaves each series its color: the kinds' own coloring and the reset's are one rule.
    void chartKindAfterResetKeepsTheSeriesColors()
    {
        for (int style : {2, 3}) {
            Chart c = columns();
            c.style = style;
            c = roundTrip(c);
            ChartPartLook look = partLookOf(c, ChartPart::Series, 1);
            look.fill = QColor(0x12, 0x34, 0x56);
            setPartLook(&c, ChartPart::Series, 1, look);
            resetPartToStyle(&c, ChartPart::Series, 1);
            QVERIFY(!seriesOf(c)[1].colorFromFile);
            const QColor first = seriesOf(c)[0].color, second = seriesOf(c)[1].color;
            const Chart other = withKind(c, ChartKind::Line, defaultTheme());
            QCOMPARE(seriesOf(other)[0].color.name(), first.name());
            QCOMPARE(seriesOf(other)[1].color.name(), second.name());
            // and after Colors the kind change keeps the scheme's
            Chart colored = c;
            applyColorScheme(&colored, 3);
            resetPartToStyle(&colored, ChartPart::Series, 1);
            const QColor chosen = seriesOf(colored)[1].color;
            QCOMPARE(seriesOf(withKind(colored, ChartKind::Area, defaultTheme()))[1].color.name(), chosen.name());
        }
    }

    // Reset gives the palette's color and never an invalid one for a chart of any origin that has no style of one color: made here, read from a part, or given no palette at all.
    void resetGivesAValidColorForCharts()
    {
        Chart made = columns();
        QVERIFY(!made.styleBase.isValid());
        Chart read = roundTrip(columns());
        Chart bare = read;
        bare.palette.clear();
        bare.styleBase = QColor();
        for (Chart *c : {&made, &read, &bare}) {
            for (int k = 0; k < 2; ++k) {
                ChartPartLook look = partLookOf(*c, ChartPart::Series, k);
                look.fill = QColor(0x12, 0x34, 0x56);
                setPartLook(c, ChartPart::Series, k, look);
                resetPartToStyle(c, ChartPart::Series, k);
                const QColor got = partLookOf(*c, ChartPart::Series, k).fill;
                QVERIFY(got.isValid());
                QCOMPARE(got.name(), (c->palette.isEmpty() ? QColor(0x44, 0x72, 0xC4) : c->palette[k % c->palette.size()]).name());
            }
        }
    }

    void colorsAndLooksAreOurOwnAndStay()
    {
        QVERIFY(chartColorSchemeCount() >= 6 && chartStyleCount() >= 4 && chartLayoutCount() >= 4);
        for (int i = 0; i < chartColorSchemeCount(); ++i) QVERIFY(!chartColorSchemeName(i).isEmpty());
        Chart c = columns();
        const QColor before = c.plots[0].series[0].color;
        applyColorScheme(&c, 2);   // (greens)
        QVERIFY(c.plots[0].series[0].color != before);
        const Chart back = roundTrip(c);
        QCOMPARE(back.plots[0].series[0].color.name(), c.plots[0].series[0].color.name());
        QCOMPARE(back.plots[0].series[1].color.name(), chartSchemeColor(c, 2, 1).name());
        QVERIFY(back.plots[0].series[0].color != back.plots[0].series[1].color);
        // a pie's slices take the scheme too
        Chart pie = columns(ChartKind::Pie);
        applyColorScheme(&pie, 3);
        QCOMPARE(roundTrip(pie).plots[0].series[0].pointColors.value(1).name(), chartSchemeColor(pie, 3, 1).name());
        // a dark look turns the page and the text over, and is written
        applyChartStyle(&c, 2);
        const Chart dark = roundTrip(c);
        QCOMPARE(dark.background.name(), QStringLiteral("#262626"));
        QCOMPARE(dark.font.color.name(), QStringLiteral("#f2f2f2"));
        QVERIFY(chartSvg(dark, QSizeF(300, 200)) != chartSvg(roundTrip(columns()), QSizeF(300, 200)));
        applyChartStyle(&c, 1);
        const Chart clean = roundTrip(c);
        QVERIFY(clean.border.none);
        QVERIFY(!elementsOf(clean).gridHorizontal);
        applyChartStyle(&c, 0);
        QVERIFY(elementsOf(roundTrip(c)).gridHorizontal);
        applyChartStyle(&c, 3);
        QCOMPARE(roundTrip(c).plotFill.name(), QStringLiteral("#f2f2f2"));
        // the layouts set several things at once
        applyChartLayout(&c, 1);
        ChartElements e = elementsOf(roundTrip(c));
        QVERIFY(e.title && !e.legend && e.labels && !e.gridHorizontal);
        applyChartLayout(&c, 2);
        e = elementsOf(roundTrip(c));
        QVERIFY(e.axisTitleHorizontal && e.axisTitleVertical);
        QCOMPARE(e.legendPosition, QStringLiteral("r"));
        applyChartLayout(&c, 3);
        e = elementsOf(c);
        QVERIFY(!e.title && !e.legend && !e.labels && !e.gridHorizontal);
    }

    // The chart as another kind keeps its series and where they read, its words, and its look; columns with a line over them, the line against the second axes.
    void aChartChangesKindAndKeepsItsSeries()
    {
        Chart c = columns();
        c.plots[0].series[0].name = QStringLiteral("East");
        c.plots[0].series[0].color = QColor("#123456");
        setChartTitle(&c, TitleMode::Above);
        c.title.text = QStringLiteral("Sales");
        setAxisTitle(&c, false, true);
        c.legend.position = QStringLiteral("t");
        const Theme theme = defaultTheme();
        const ChartKind kinds[] = {ChartKind::Line, ChartKind::Area, ChartKind::Pie, ChartKind::Bar, ChartKind::ColumnStacked, ChartKind::Scatter, ChartKind::Doughnut, ChartKind::Combo, ChartKind::Radar, ChartKind::RadarMarkers, ChartKind::RadarFilled};
        for (const ChartKind kind : kinds) {
            const Chart k = roundTrip(withKind(c, kind, theme));
            QCOMPARE(int(kindOfChart(k)), int(kind));
            QCOMPARE(seriesCount(k), kind == ChartKind::Pie || kind == ChartKind::Doughnut ? 2 : 2);
            const QVector<ChartSeries> s = seriesOf(k);
            QCOMPARE(s[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
            QCOMPARE(s[1].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
            QCOMPARE(k.title.text, QStringLiteral("Sales"));
        }
        // a pie: slices have colors; the series' own color is not what is drawn
        const Chart pie = withKind(c, ChartKind::Pie, theme);
        QCOMPARE(pie.plots[0].series.size(), 2);
        QVERIFY(!pie.plots[0].series[0].pointColors.isEmpty() || c.plots[0].series[0].values.isEmpty());
        // the old look: the legend's place and the vertical axis' title stay for a chart of the same shape
        const Chart line = withKind(c, ChartKind::Line, theme);
        QCOMPARE(line.legend.position, QStringLiteral("t"));
        QVERIFY(primaryAxis(line, false)->title.present);
        QCOMPARE(line.plots[0].series[0].color.name(), QStringLiteral("#123456"));
        // bars across turn the sides round: the title of the axis that ran up it is on the side that does now
        const Chart bars = withKind(c, ChartKind::Bar, theme);
        QVERIFY(primaryAxis(bars, false)->title.present);
        // a combo: the line against the second axes
        const Chart combo = roundTrip(withKind(c, ChartKind::Combo, theme));
        QCOMPARE(combo.plots.size(), 2);
        const QVector<SeriesKind> k = seriesKindsOf(combo);
        QVERIFY(!k[0].secondary && k[1].secondary);
        QCOMPARE(int(k[0].kind), int(ChartKind::Column));
        QCOMPARE(int(k[1].kind), int(ChartKind::LineMarkers));
        QCOMPARE(combo.axes.size(), 4);
    }

    // Choosing another kind changes the kind and nothing else of the trendline: its order, period, name, reach, and look stay, and so do the other trendlines of the series.
    void aChosenKindKeepsTheRestOfTheTrendlines()
    {
        Chart c = columns(ChartKind::Line);
        ChartTrendline first;
        first.type = QStringLiteral("poly");
        first.order = 4;
        first.period = 7;
        first.name = QStringLiteral("My fit");
        first.forward = 2;
        first.hasIntercept = true;
        first.intercept = 1.5;
        ChartTrendline second;
        second.type = QStringLiteral("movingAvg");
        second.period = 5;
        c.plots[0].series[0].trendlines = {first, second};
        setTrendlines(&c, QStringLiteral("exp"));
        const QVector<ChartTrendline> now = c.plots[0].series[0].trendlines;
        QCOMPARE(int(now.size()), 2);
        QCOMPARE(now[0].type, QStringLiteral("exp"));
        QCOMPARE(now[0].order, 4);
        QCOMPARE(now[0].period, 7);
        QCOMPARE(now[0].name, QStringLiteral("My fit"));
        QCOMPARE(now[0].forward, 2.0);
        QVERIFY(now[0].hasIntercept && now[0].intercept == 1.5);
        QCOMPARE(now[1].type, QStringLiteral("movingAvg"));
        QCOMPARE(now[1].period, 5);
        // a series with none is given one of the usual order and period
        QCOMPARE(c.plots[0].series[1].trendlines.value(0).type, QStringLiteral("exp"));
        QCOMPARE(c.plots[0].series[1].trendlines.value(0).order, 2);
        // an order asked for is the order
        setTrendlines(&c, QStringLiteral("poly"), 3);
        QCOMPARE(c.plots[0].series[0].trendlines[0].order, 3);
        QCOMPARE(c.plots[0].series[0].trendlines[0].period, 7);
    }

    // The trendline element: every series has one of the kind chosen, it keeps what it shows when the kind changes, it is written and read, and "none" takes it away.
    void trendlinesGoOnAndOff()
    {
        Chart c = columns(ChartKind::Line);
        QVERIFY(elementsOf(c).trendline.isEmpty());
        setTrendlines(&c, QStringLiteral("linear"));
        setTrendlineDisplay(&c, true, true);
        for (const Chart &x : {c, roundTrip(c)}) {
            const ChartElements e = elementsOf(x);
            QCOMPARE(e.trendline, QStringLiteral("linear"));
            QVERIFY(e.trendlineEquation && e.trendlineRSquared);
            for (const ChartSeries &s : seriesOf(x)) QCOMPARE(int(s.trendlines.size()), 1);
        }
        setTrendlines(&c, QStringLiteral("poly"), 4);
        const Chart back = roundTrip(c);
        QCOMPARE(elementsOf(back).trendline, QStringLiteral("poly"));
        QCOMPARE(seriesOf(back)[0].trendlines[0].order, 4);
        QVERIFY(elementsOf(back).trendlineEquation);   // (kept across the change of kind)
        QCOMPARE(seriesOf(back)[0].trendlines[0].line.color, seriesOf(back)[0].color);
        setTrendlines(&c, QStringLiteral("movingAvg"), 2, 3);
        QCOMPARE(roundTrip(c).plots[0].series[0].trendlines[0].period, 3);
        // a pie has no trendlines
        Chart pie = columns(ChartKind::Pie);
        setTrendlines(&pie, QStringLiteral("linear"));
        QVERIFY(pie.plots[0].series[0].trendlines.isEmpty());
        setTrendlines(&c, QString());
        QVERIFY(elementsOf(roundTrip(c)).trendline.isEmpty());
        // columns and a scatter take them too
        Chart bars = columns();
        setTrendlines(&bars, QStringLiteral("exp"));
        QCOMPARE(elementsOf(roundTrip(bars)).trendline, QStringLiteral("exp"));
        Chart sc = columns(ChartKind::Scatter);
        setTrendlines(&sc, QStringLiteral("power"));
        QCOMPARE(elementsOf(roundTrip(sc)).trendline, QStringLiteral("power"));
    }

    // The legend over the plot, and the elements of the second pair of axes (a series against them).
    void theLegendOverTheChartAndTheSecondAxes()
    {
        Chart c = columns();
        setLegend(&c, QStringLiteral("r"), true);
        QVERIFY(elementsOf(c).legendOverlay);
        QVERIFY(elementsOf(roundTrip(c)).legendOverlay);
        setLegend(&c, QStringLiteral("r"));
        QVERIFY(!elementsOf(roundTrip(c)).legendOverlay);
        // no second axes on a plain chart
        ChartElements e = elementsOf(c);
        QVERIFY(!e.hasSecondaryHorizontal && !e.hasSecondaryVertical);
        const Chart combo = roundTrip(withKind(c, ChartKind::Combo, defaultTheme()));
        e = elementsOf(combo);
        QVERIFY(e.hasSecondaryVertical && e.hasSecondaryHorizontal);
        QVERIFY(!e.axisSecondaryHorizontal);   // (a second horizontal axis is not shown: the usual of such a chart)
        Chart d = combo;
        setAxisTitle(&d, false, true, true);
        setAxisShown(&d, true, true, true);
        e = elementsOf(roundTrip(d));
        QVERIFY(e.axisTitleSecondaryVertical && !e.axisTitleVertical);
        QVERIFY(e.axisSecondaryHorizontal && e.axisSecondaryVertical);
        setAxisShown(&d, false, false, true);
        QVERIFY(!elementsOf(roundTrip(d)).axisSecondaryVertical);
        QVERIFY(elementsOf(roundTrip(d)).axisVertical);   // (the first pair is as it was)
    }

    void eachSeriesHasItsOwnKind()
    {
        Chart c = makeChart(ChartKind::Column, planOf(QStringLiteral("A1:D4"), ChartKind::Column), defaultTheme());
        QCOMPARE(seriesCount(c), 3);
        const QVector<SeriesKind> want = {{ChartKind::Area, false}, {ChartKind::ColumnStacked, false}, {ChartKind::Line, true}};
        const Chart k = roundTrip(withSeriesKinds(c, want, defaultTheme()));
        QCOMPARE(k.plots.size(), 3);
        // areas first, then bars, then the line against the second axes
        QCOMPARE(int(k.plots[0].type), int(ChartType::Area));
        QCOMPARE(int(k.plots[1].type), int(ChartType::Bar));
        QCOMPARE(int(k.plots[2].type), int(ChartType::Line));
        const QVector<SeriesKind> back = seriesKindsOf(k);
        QCOMPARE(back.size(), 3);
        QVERIFY(back[2].secondary && !back[0].secondary && !back[1].secondary);
        // a pie holds only pie; bars across with other kinds are columns
        const Chart pie = withSeriesKinds(c, {{ChartKind::Pie, false}, {ChartKind::Column, false}, {ChartKind::Line, false}}, defaultTheme());
        QCOMPARE(int(pie.plots[0].type), int(ChartType::Pie));
        QCOMPARE(pie.plots.size(), 1);
        const Chart mixed = withSeriesKinds(c, {{ChartKind::Bar, false}, {ChartKind::Line, false}, {ChartKind::Line, false}}, defaultTheme());
        QVERIFY(!mixed.plots[0].horizontal);
        // fewer kinds than series: the last goes on
        const Chart few = withSeriesKinds(c, {{ChartKind::Line, false}}, defaultTheme());
        QCOMPARE(int(few.plots[0].type), int(ChartType::Line));
        QCOMPARE(few.plots[0].series.size(), 3);
    }

    // Series added, taken away, and put in another order, each keeping the chart's look.
    void seriesAreAddedRemovedAndMoved()
    {
        Chart c = columns();
        c.title = ChartTitle();
        setChartTitle(&c, TitleMode::Above);
        QVector<ChartSeries> s = seriesOf(c);
        QCOMPARE(s.size(), 2);
        ChartSeries extra = s[0];
        extra.nameRef = QStringLiteral("Sheet1!$D$1");
        extra.valueRef = QStringLiteral("Sheet1!$D$2:$D$4");
        extra.name = QStringLiteral("Extra");
        s << extra;
        Chart more = withSeries(c, s, seriesKindsOf(c), defaultTheme());
        QCOMPARE(seriesCount(more), 3);
        QCOMPARE(seriesOf(more)[2].valueRef, QStringLiteral("Sheet1!$D$2:$D$4"));
        QVERIFY(more.title.present);
        // taken away
        s.removeAt(0);
        Chart fewer = roundTrip(withSeries(more, s, seriesKindsOf(more), defaultTheme()));
        QCOMPARE(seriesCount(fewer), 2);
        QCOMPARE(seriesOf(fewer)[0].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        // another order
        std::swap(s[0], s[1]);
        const Chart swapped = roundTrip(withSeries(fewer, s, seriesKindsOf(fewer), defaultTheme()));
        QCOMPARE(seriesOf(swapped)[0].valueRef, QStringLiteral("Sheet1!$D$2:$D$4"));
        // none left: an empty chart that can still be written
        const Chart none = withSeries(fewer, {}, {}, defaultTheme());
        QCOMPARE(seriesCount(none), 0);
        QVERIFY(!writeChartPart(none).isEmpty());
    }

    // Rows and columns switched: the series that ran down columns run along rows, and back again to where they were.
    void rowsAndColumnsAreSwitched()
    {
        Chart c = columns();   // A1:C4: two series down columns B and C, names above, categories A2:A4
        QVERIFY(seriesRunDownColumns(c));
        bool ok = false;
        const Chart rows = switchedRowsColumns(c, defaultTheme(), &ok);
        QVERIFY(ok);
        QVERIFY(!seriesRunDownColumns(rows));
        QCOMPARE(seriesCount(rows), 3);   // the three rows
        QVector<ChartSeries> s = seriesOf(rows);
        QCOMPARE(s[0].nameRef, QStringLiteral("Sheet1!$A$2"));
        QCOMPARE(s[0].valueRef, QStringLiteral("Sheet1!$B$2:$C$2"));
        QCOMPARE(s[0].categoryRef, QStringLiteral("Sheet1!$B$1:$C$1"));
        QCOMPARE(s[2].valueRef, QStringLiteral("Sheet1!$B$4:$C$4"));
        // and back
        const Chart again = switchedRowsColumns(rows, defaultTheme(), &ok);
        QVERIFY(ok);
        s = seriesOf(again);
        QCOMPARE(s.size(), 2);
        QCOMPARE(s[0].nameRef, QStringLiteral("Sheet1!$B$1"));
        QCOMPARE(s[0].categoryRef, QStringLiteral("Sheet1!$A$2:$A$4"));
        QCOMPARE(s[1].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        QCOMPARE(chartDataRange(c), QStringLiteral("Sheet1!$A$1:$C$4"));
        QCOMPARE(chartDataRange(rows), QStringLiteral("Sheet1!$A$1:$C$4"));
        // series that read no block that way: refused
        Chart odd = columns();
        odd.plots[0].series[0].valueRef = QStringLiteral("Sheet1!$B$2:$C$4");
        switchedRowsColumns(odd, defaultTheme(), &ok);
        QVERIFY(!ok);
        Chart other = columns();
        other.plots[0].series[1].valueRef = QStringLiteral("Sheet2!$C$2:$C$4");
        switchedRowsColumns(other, defaultTheme(), &ok);
        QVERIFY(!ok);
        QVERIFY(chartDataRange(other).isEmpty());
        Chart literal = columns();
        literal.plots[0].series[1].valueRef.clear();
        switchedRowsColumns(literal, defaultTheme(), &ok);
        QVERIFY(!ok);
    }

    // A chart saved as a template file and read again keeps its look; applied to another chart it gives that chart the look and keeps its data.
    void aChartTemplateKeepsTheLookAndNotTheData()
    {
        Chart look = columns(ChartKind::Line);
        setLegend(&look, QStringLiteral("t"));
        setChartTitleText(&look, QStringLiteral("Template title"));
        look.plots[0].series[0].color = QColor("#FF0000");
        look.plots[0].series[0].colorFromFile = true;
        const QByteArray file = chartTemplateFile(look);
        QVERIFY(!file.isEmpty());
        Chart back;
        QString why;
        QVERIFY2(readChartTemplate(file, &back, &why), qPrintable(why));
        QCOMPARE(int(back.type()), int(ChartType::Line));
        QCOMPARE(elementsOf(back).legendPosition, QStringLiteral("t"));
        QVERIFY(!readChartTemplate(QByteArray("not a package"), &back, &why));
        QVERIFY(!why.isEmpty());
        // one series of the target against two of the look
        Chart target = columns(ChartKind::Column);
        setChartTitleText(&target, QStringLiteral("Mine"));
        const QString valueRef = target.plots[0].series[0].valueRef;
        target.plots[0].series.removeLast();
        const Chart made = chartWithLook(target, back);
        QCOMPARE(int(made.type()), int(ChartType::Line));
        QCOMPARE(elementsOf(made).legendPosition, QStringLiteral("t"));
        QCOMPARE(made.plots[0].series.size(), 1);
        QCOMPARE(made.plots[0].series[0].valueRef, valueRef);
        QCOMPARE(made.plots[0].series[0].values, target.plots[0].series[0].values);
        QCOMPARE(made.plots[0].series[0].color, QColor("#FF0000"));
        QCOMPARE(made.title.text, QStringLiteral("Mine"));
        // three series against the look's two: the third has the look of the second
        Chart wide = columns(ChartKind::Column);
        ChartSeries extra = wide.plots[0].series[1];
        extra.name = QStringLiteral("Extra");
        extra.valueRef = QStringLiteral("Sheet1!$D$2:$D$4");
        wide.plots[0].series.push_back(extra);
        const Chart three = chartWithLook(wide, back);
        int count = 0;
        for (const ChartPlot &p : three.plots) count += int(p.series.size());
        QCOMPARE(count, 3);
        QCOMPARE(three.plots[0].series.last().valueRef, QStringLiteral("Sheet1!$D$2:$D$4"));
        // and the result is a chart that is written and read again
        QCOMPARE(roundTrip(three).plots[0].series.size(), three.plots[0].series.size());
    }

    // ---- a chart that keeps its numbers in a workbook beside it (c:externalData)
    // The grid is what the cells the references name hold.
    void theCellsOfAnEmbeddedWorkbookAreTheGridOfTheChartsData()
    {
        const Chart chart = bookChart();
        ChartData grid;
        QCOMPARE(embeddedChartProblem(chart, jp::testing::salesBook(), &grid), QString());
        QCOMPARE(grid.categories, QStringList({"Q1", "Q2", "Q3"}));
        QCOMPARE(grid.seriesNames, QStringList({"Sales", "Costs"}));
        QCOMPARE(grid.values, (QVector<QVector<double>>{{1, 2, 3}, {4, 5, 6}}));
        // The same through the one rule of whether the data is editable.
        QCOMPARE(chartDataProblem(chart, nullptr, jp::testing::salesBook()), QString());
        QVERIFY(chartDataProblem(chart).contains(QStringLiteral("workbook")));
        QVERIFY(chartInfoOf(chart, writeChartPart(chart), jp::testing::salesBook()).dataEditable);
        QCOMPARE(chartInfoOf(chart, writeChartPart(chart), jp::testing::salesBook()).data.values, grid.values);
        QVERIFY(!chartInfoOf(chart, writeChartPart(chart)).dataEditable);
    }

    // A reference the code can't follow keeps the chart read-only, with a reason that says the workbook.
    void aReferenceThatCantBeFollowedKeepsTheNumbersReadOnly()
    {
        using namespace jp::testing;
        auto problem = [](const Chart &c, const QByteArray &book) { return embeddedChartProblem(c, book); };
        const QByteArray book = salesBook();
        QVERIFY(problem(bookChart(), book).isEmpty());
        // another sheet that is not there, an address in another file, a list of blocks, a whole column, a name
        for (const QString &ref : {QStringLiteral("Other!$B$2:$B$4"), QStringLiteral("[1]Sheet1!$B$2:$B$4"), QStringLiteral("(Sheet1!$B$2:$B$3,Sheet1!$B$4)"), QStringLiteral("Sheet1!$B:$B"), QStringLiteral("Sales")}) {
            Chart c = bookChart();
            c.plots[0].series[0].valueRef = ref;
            QVERIFY2(problem(c, book).contains(QStringLiteral("workbook")), qPrintable(ref));
        }
        // a block that is not a line, one that is longer than the other series', and one past the cells of the sheet
        for (const QString &ref : {QStringLiteral("Sheet1!$B$2:$C$4"), QStringLiteral("Sheet1!$B$2:$B$3"), QStringLiteral("Sheet1!$B$2:$B$9"), QStringLiteral("Sheet1!$H$2:$H$4")}) {
            Chart c = bookChart();
            c.plots[0].series[0].valueRef = ref;
            QVERIFY2(problem(c, book).contains(QStringLiteral("workbook")), qPrintable(ref));
        }
        // two series on the same numbers, a name that is one of the numbers, a scatter's x numbers, categories that differ
        Chart same = bookChart();
        same.plots[0].series[1].valueRef = same.plots[0].series[0].valueRef;
        QVERIFY(!problem(same, book).isEmpty());
        Chart named = bookChart();
        named.plots[0].series[0].nameRef = QStringLiteral("Sheet1!$B$2");
        QVERIFY(!problem(named, book).isEmpty());
        Chart scatter = bookChart();
        scatter.plots[0].series[0].xRef = QStringLiteral("Sheet1!$A$2:$A$4");
        QVERIFY(!problem(scatter, book).isEmpty());
        Chart cats = bookChart();
        cats.plots[0].series[1].categoryRef = QStringLiteral("Sheet1!$C$2:$C$4");
        QVERIFY(!problem(cats, book).isEmpty());
        // no workbook, and one that is not
        QVERIFY(problem(bookChart(), QByteArray()).contains(QStringLiteral("workbook")));
        QVERIFY(problem(bookChart(), QByteArray("PK not a workbook")).contains(QStringLiteral("workbook")));
        // cells that hold a formula, words where numbers are, nothing where numbers are
        const QString names = bookRow(1, {bookText(QStringLiteral("B1"), QStringLiteral("Sales")), bookText(QStringLiteral("C1"), QStringLiteral("Costs"))});
        const QString cats3 = bookRow(2, {bookText(QStringLiteral("A2"), QStringLiteral("Q1")), bookNumber(QStringLiteral("B2"), 1), bookNumber(QStringLiteral("C2"), 4)});
        const QString rest = bookRow(4, {bookText(QStringLiteral("A4"), QStringLiteral("Q3")), bookNumber(QStringLiteral("B4"), 3), bookNumber(QStringLiteral("C4"), 6)});
        const QString formula = bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), QStringLiteral("<c r=\"B3\"><f>1+1</f><v>2</v></c>"), bookNumber(QStringLiteral("C3"), 5)});
        const QString words = bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), bookText(QStringLiteral("B3"), QStringLiteral("two")), bookNumber(QStringLiteral("C3"), 5)});
        const QString blank = bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), bookNumber(QStringLiteral("C3"), 5)});
        QVERIFY(problem(bookChart(), bookOf(names + cats3 + bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), bookNumber(QStringLiteral("B3"), 2), bookNumber(QStringLiteral("C3"), 5)}) + rest)).isEmpty());
        for (const QString &row : {formula, words, blank}) QVERIFY2(problem(bookChart(), bookOf(names + cats3 + row + rest)).contains(QStringLiteral("workbook")), qPrintable(row));
    }

    // The edit changes the cells that changed, in the workbook and in what the chart stores; nothing else of the workbook.
    void aChangedGridIsWrittenToTheCellsAndToTheChartsStoredValues()
    {
        using namespace jp::testing;
        const QByteArray book = salesBook();
        Chart chart = bookChart();
        ChartData grid;
        QVERIFY(embeddedChartProblem(chart, book, &grid).isEmpty());
        grid.values[0][1] = 20;
        grid.seriesNames[1] = QStringLiteral("Expenses");
        grid.categories[2] = QStringLiteral("Q3 late");
        QByteArray after;
        QVERIFY(embeddedChartSetData(chart, book, grid, &after));
        // the workbook, opened as another program would: the cells are new, the others as they were, and the parts the edit does not name are the same
        ChartData again;
        QVERIFY(embeddedChartProblem(chart, after, &again).isEmpty());
        QCOMPARE(again.values, grid.values);
        QCOMPARE(again.seriesNames, grid.seriesNames);
        QCOMPARE(again.categories, grid.categories);
        Package was, now;
        QVERIFY(was.read(book));
        QVERIFY(now.read(after));
        QCOMPARE(now.partNames(), was.partNames());
        QCOMPARE(now.part(QStringLiteral("/docProps/custom-note.xml")), was.part(QStringLiteral("/docProps/custom-note.xml")));
        QVERIFY(now.part(QStringLiteral("/xl/worksheets/sheet1.xml")) != was.part(QStringLiteral("/xl/worksheets/sheet1.xml")));
        // what the chart stores follows (written and read again)
        const Chart back = roundTrip(chart);
        QCOMPARE(back.plots[0].series[0].values, (QVector<double>{1, 20, 3}));
        QCOMPARE(back.plots[0].series[1].name, QStringLiteral("Expenses"));
        QCOMPARE(back.plots[0].series[0].categories, QStringList({"Q1", "Q2", "Q3 late"}));
        QCOMPARE(back.plots[0].series[0].valueRef, chart.plots[0].series[0].valueRef);
        QCOMPARE(back.externalDataId, QStringLiteral("rId1"));
        // a grid of another shape, and one that changes nothing, change nothing
        ChartData wider = grid;
        wider.categories << QStringLiteral("Q4");
        for (QVector<double> &v : wider.values) v << 7;
        Chart untouched = chart;
        QVERIFY(!embeddedChartSetData(untouched, after, wider, nullptr));
        QVERIFY(!embeddedChartSetData(untouched, after, again, nullptr));
        QCOMPARE(writeChartPart(untouched), writeChartPart(chart));
    }

    // Numbers as categories (years) stay numbers in their cells and in the chart's numeric cache.
    void aNumberCategoryStaysANumberInItsCell()
    {
        using namespace jp::testing;
        const QByteArray book = bookOf(bookRow(1, {bookText(QStringLiteral("B1"), QStringLiteral("Sales"))}) + bookRow(2, {bookNumber(QStringLiteral("A2"), 2019), bookNumber(QStringLiteral("B2"), 1)}) +
                                       bookRow(3, {bookNumber(QStringLiteral("A3"), 2020), bookNumber(QStringLiteral("B3"), 2)}));
        Chart chart = makeChart(ChartKind::Column, planOf(QStringLiteral("A1:B3"), ChartKind::Column), defaultTheme());
        chart.externalDataId = QStringLiteral("rId1");
        ChartData grid;
        QVERIFY2(embeddedChartProblem(chart, book, &grid).isEmpty(), qPrintable(embeddedChartProblem(chart, book)));
        QCOMPARE(grid.categories, QStringList({"2019", "2020"}));
        grid.categories[1] = QStringLiteral("2021");
        QByteArray after;
        QVERIFY(embeddedChartSetData(chart, book, grid, &after));
        Package p;
        QVERIFY(p.read(after));
        const QByteArray xml = p.part(QStringLiteral("/xl/worksheets/sheet1.xml"));
        QVERIFY(xml.contains("<v>2021</v>"));
        QVERIFY(!xml.contains("2021</t>"));
    }
    // ---- review fixes
    // The cells of a chart that sits on a richer workbook (two sheets, shared strings, styles, a formula, a defined name) are edited, and all the rest of it is as it was.
    void aRicherWorkbookIsLeftAsItWasButForTheChangedCells()
    {
        using namespace jp::testing;
        const QString rows = bookRow(1, {bookShared(QStringLiteral("B1"), 0), bookShared(QStringLiteral("C1"), 1)}) + bookRow(2, {bookShared(QStringLiteral("A2"), 2), bookStyled(QStringLiteral("B2"), 2, 1), bookNumber(QStringLiteral("C2"), 4)}) +
                             bookRow(3, {bookShared(QStringLiteral("A3"), 3), bookNumber(QStringLiteral("B3"), 2), bookNumber(QStringLiteral("C3"), 5)}) + bookRow(4, {bookShared(QStringLiteral("A4"), 4), bookNumber(QStringLiteral("B4"), 3), bookNumber(QStringLiteral("C4"), 6)});
        const QByteArray book = richBook(rows);
        Chart chart = bookChart();
        ChartData grid;
        QVERIFY2(embeddedChartProblem(chart, book, &grid).isEmpty(), qPrintable(embeddedChartProblem(chart, book)));
        QCOMPARE(grid.categories, QStringList({"Q1", "Q2", "Q3"}));
        grid.values[0][1] = 22;
        grid.categories[0] = QStringLiteral("First");
        QByteArray after;
        QVERIFY(embeddedChartSetData(chart, book, grid, &after));
        Package was, now;
        QVERIFY(was.read(book));
        QVERIFY(now.read(after));
        QCOMPARE(now.partNames(), was.partNames());
        for (const char *part : {"/xl/worksheets/sheet2.xml", "/xl/styles.xml", "/xl/sharedStrings.xml"}) QCOMPARE(now.part(QString::fromLatin1(part)), was.part(QString::fromLatin1(part)));
        const QByteArray names = now.part(QStringLiteral("/xl/workbook.xml"));
        QVERIFY(names.contains("definedName name=\"Total\"") && names.contains("Sheet1!$B$2:$B$4"));
        // (the formula that reads the cells is worked out again when the workbook is opened)
        QVERIFY(names.contains("fullCalcOnLoad=\"1\""));
        QVERIFY(!was.part(QStringLiteral("/xl/workbook.xml")).contains("fullCalcOnLoad"));
        const QByteArray sheet = now.part(QStringLiteral("/xl/worksheets/sheet1.xml"));
        QVERIFY(sheet.contains("22"));
        QVERIFY(sheet.contains("s=\"2\""));   // (the changed cell keeps its cell format)
        ChartData again;
        QVERIFY(embeddedChartProblem(chart, after, &again).isEmpty());
        QCOMPARE(again.values[0], (QVector<double>{1, 22, 3}));
        QCOMPARE(again.categories[0], QStringLiteral("First"));
        QCOMPARE(again.categories[1], QStringLiteral("Q2"));
    }

    // Dates are not plain numbers: a cell in a date's format keeps the chart's numbers read-only, with the reason; a number with a format of its own is fine as a value (its format code stays) but not as a name or a word.
    void aDateFormattedCellKeepsTheNumbersReadOnlyWithTheReason()
    {
        using namespace jp::testing;
        auto rows = [](int catStyle, int valueStyle) {
            return bookRow(1, {bookShared(QStringLiteral("B1"), 0), bookShared(QStringLiteral("C1"), 1)}) + bookRow(2, {bookStyled(QStringLiteral("A2"), catStyle, 45292), bookStyled(QStringLiteral("B2"), valueStyle, 1), bookNumber(QStringLiteral("C2"), 4)}) +
                   bookRow(3, {bookStyled(QStringLiteral("A3"), catStyle, 45293), bookNumber(QStringLiteral("B3"), 2), bookNumber(QStringLiteral("C3"), 5)}) + bookRow(4, {bookStyled(QStringLiteral("A4"), catStyle, 45294), bookNumber(QStringLiteral("B4"), 3), bookNumber(QStringLiteral("C4"), 6)});
        };
        // dates as the words under the points, and as numbers
        const QString dateWhy = embeddedChartProblem(bookChart(), richBook(rows(1, 0)));
        QVERIFY2(dateWhy.contains(QStringLiteral("date")), qPrintable(dateWhy));
        QVERIFY(embeddedChartProblem(bookChart(), richBook(rows(0, 1))).contains(QStringLiteral("date")));
        // a number with a format of its own as a word (0.00) is not read as a plain one; as a value it is, and the format code the chart stores stays
        QVERIFY(embeddedChartProblem(bookChart(), richBook(rows(2, 0))).contains(QStringLiteral("workbook")));
        Chart chart = bookChart();
        chart.plots[0].series[0].format = QStringLiteral("0.00");
        ChartData grid;
        const QByteArray plain = richBook(rows(3, 2));
        QVERIFY2(embeddedChartProblem(chart, plain, &grid).isEmpty(), qPrintable(embeddedChartProblem(chart, plain)));
        grid.values[0][2] = 9;
        QByteArray after;
        QVERIFY(embeddedChartSetData(chart, plain, grid, &after));
        QCOMPARE(roundTrip(chart).plots[0].series[0].format, QStringLiteral("0.00"));
    }

    // Only the cells that were changed are written: long words, 17-digit numbers, and a number as a name are as they were.
    void onlyTheChangedCellsAreWrittenAndNumbersKeepEveryDigit()
    {
        using namespace jp::testing;
        const QString longWords(600, QLatin1Char('w'));
        const QString rows = bookRow(1, {bookNumber(QStringLiteral("B1"), 2020), bookText(QStringLiteral("C1"), QStringLiteral("Costs"))}) +
                             bookRow(2, {bookText(QStringLiteral("A2"), longWords), bookStyled(QStringLiteral("B2"), 0, 0.30000000000000004), bookStyled(QStringLiteral("C2"), 0, 1234567890.1234567)}) +
                             bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), bookNumber(QStringLiteral("B3"), 2), bookNumber(QStringLiteral("C3"), 5)}) + bookRow(4, {bookText(QStringLiteral("A4"), QStringLiteral("Q3")), bookNumber(QStringLiteral("B4"), 3), bookNumber(QStringLiteral("C4"), 6)});
        const QByteArray book = bookOf(rows);
        Chart chart = bookChart();
        ChartData grid;
        QVERIFY2(embeddedChartProblem(chart, book, &grid).isEmpty(), qPrintable(embeddedChartProblem(chart, book)));
        QCOMPARE(chartNumberText(grid.values[0][0]), QStringLiteral("0.30000000000000004"));
        QCOMPARE(grid.seriesNames[0], QStringLiteral("2020"));
        QCOMPARE(grid.categories[0].size(), 600);
        // another cell changes, and the name that is a number changes as a number
        grid.values[0][2] = 30;
        grid.seriesNames[0] = QStringLiteral("2021");
        QByteArray after;
        QVERIFY(embeddedChartSetData(chart, book, grid, &after));
        Package p;
        QVERIFY(p.read(after));
        const QByteArray sheet = p.part(QStringLiteral("/xl/worksheets/sheet1.xml"));
        QVERIFY(sheet.contains(longWords.toUtf8()));                  // (not cut to what a chart keeps of words)
        QVERIFY(sheet.contains("0.30000000000000004"));
        QVERIFY(sheet.contains("1234567890.1234567"));
        QVERIFY(sheet.contains("<v>2021</v>") && !sheet.contains("2021</t>"));   // (a number as a name stays a number)
    }

    // A number past 1e15 has its own reason.
    void aNumberPastTheOneAChartHoldsSaysSo()
    {
        using namespace jp::testing;
        const QString rows = bookRow(1, {bookText(QStringLiteral("B1"), QStringLiteral("Sales")), bookText(QStringLiteral("C1"), QStringLiteral("Costs"))}) + bookRow(2, {bookText(QStringLiteral("A2"), QStringLiteral("Q1")), bookNumber(QStringLiteral("B2"), 2e15), bookNumber(QStringLiteral("C2"), 4)}) +
                             bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), bookNumber(QStringLiteral("B3"), 2), bookNumber(QStringLiteral("C3"), 5)}) + bookRow(4, {bookText(QStringLiteral("A4"), QStringLiteral("Q3")), bookNumber(QStringLiteral("B4"), 3), bookNumber(QStringLiteral("C4"), 6)});
        const QString why = embeddedChartProblem(bookChart(), bookOf(rows));
        QVERIFY2(why.contains(QStringLiteral("1,000,000,000,000,000")) && !why.contains(QStringLiteral("series")), qPrintable(why));
    }

    // The limits: a workbook file of more than 16 MB, one that inflates past 64 MB (a bomb of zeros), a sheet of more than a million cells (but not one with a large formatted blank area), a
    // whole-column reference, and more series than a chart made here has. Each fails if its limit is removed.
    void aWorkbookPastTheLimitsIsNotReadAndSaysItIsTooLarge()
    {
        using namespace jp::testing;
        const QString names = bookRow(1, {bookText(QStringLiteral("B1"), QStringLiteral("Sales")), bookText(QStringLiteral("C1"), QStringLiteral("Costs"))});
        const QString rows = names + bookRow(2, {bookText(QStringLiteral("A2"), QStringLiteral("Q1")), bookNumber(QStringLiteral("B2"), 1), bookNumber(QStringLiteral("C2"), 4)}) +
                             bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("Q2")), bookNumber(QStringLiteral("B3"), 2), bookNumber(QStringLiteral("C3"), 5)}) + bookRow(4, {bookText(QStringLiteral("A4"), QStringLiteral("Q3")), bookNumber(QStringLiteral("B4"), 3), bookNumber(QStringLiteral("C4"), 6)});
        QVERIFY(embeddedChartProblem(bookChart(), bookOf(rows)).isEmpty());
        // more than 16 MB of file (random bytes do not shrink)
        QByteArray noise(kMostEmbeddedWorkbookBytes, '\0');
        for (qsizetype i = 0; i < noise.size(); i += 4) {
            const quint32 r = QRandomGenerator::global()->generate();
            memcpy(noise.data() + i, &r, 4);
        }
        const QByteArray fat = bookOf(rows, QStringLiteral("Sheet1"), noise);
        QVERIFY(fat.size() > kMostEmbeddedWorkbookBytes);
        QVERIFY2(embeddedChartProblem(bookChart(), fat).contains(QStringLiteral("too large to edit here")), qPrintable(embeddedChartProblem(bookChart(), fat)));
        // a file that is small and inflates to more than 64 MB
        const QByteArray bomb = bookOf(rows, QStringLiteral("Sheet1"), QByteArray(kMostEmbeddedInflatedBytes + (1 << 20), '\0'));
        QVERIFY(bomb.size() < (4 << 20));
        QVERIFY2(embeddedChartProblem(bookChart(), bomb).contains(QStringLiteral("too large to edit here")), qPrintable(embeddedChartProblem(bookChart(), bomb)));
        // a sheet of more than a million cells is too large; one with 150,000 formatted blank cells (more than the old limit) is edited
        auto blanks = [&](int cells) {
            QString out;
            for (int r = 10; cells > 0; ++r) {
                QString row = QStringLiteral("<row r=\"%1\">").arg(r);
                for (int c = 0; c < 100 && cells > 0; ++c, --cells) row += QStringLiteral("<c r=\"%1%2\" s=\"1\"/>").arg(columnName(quint32(c))).arg(r);
                out += row + QStringLiteral("</row>");
            }
            return out;
        };
        const QString big = embeddedChartProblem(bookChart(), bookOf(rows + blanks(int(kMostEmbeddedSheetCells) + 100)));
        QVERIFY2(big.contains(QStringLiteral("too large to edit here")), qPrintable(big));
        QVERIFY2(embeddedChartProblem(bookChart(), bookOf(rows + blanks(150000))).isEmpty(), qPrintable(embeddedChartProblem(bookChart(), bookOf(rows + blanks(150000)))));
        // a whole column is not followed (it is not read as a million points), and more series than a chart made here has
        Chart column = bookChart();
        column.plots[0].series[0].valueRef = QStringLiteral("Sheet1!$A:$A");
        QVERIFY(embeddedChartProblem(column, bookOf(rows)).contains(QStringLiteral("can't be followed")));
        Chart wide = bookChart();
        while (wide.plots[0].series.size() < kMostChartSeries + 1) wide.plots[0].series.append(wide.plots[0].series.last());
        QVERIFY(embeddedChartProblem(wide, bookOf(rows)).contains(QString::number(kMostChartSeries)));
    }

    // A chart is asked about again and again (each refresh of the window's commands), and its workbook is opened once.
    void aWorkbookIsOpenedOnceForAChartThatIsAskedAboutAgainAndAgain()
    {
        const QByteArray book = jp::testing::salesBook();
        const Chart chart = bookChart();
        QVERIFY(chartInfoOf(chart, writeChartPart(chart), book).dataEditable);
        const qint64 before = embeddedWorkbooksOpenedForTest();
        for (int i = 0; i < 20; ++i) {
            QVERIFY(chartInfoOf(chart, writeChartPart(chart), book).dataEditable);
            QVERIFY(chartDataProblem(chart, nullptr, QByteArray(book)).isEmpty());
        }
        QCOMPARE(embeddedWorkbooksOpenedForTest() - before, qint64(0));
        // (another workbook, or other cells to read, is asked once each)
        Chart other = chart;
        other.plots[0].series[0].valueRef = QStringLiteral("Sheet1!$C$2:$C$4");
        other.plots[0].series[1].valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
        for (int i = 0; i < 5; ++i) QVERIFY(chartDataProblem(other, nullptr, book).isEmpty());
        QCOMPARE(embeddedWorkbooksOpenedForTest() - before, qint64(1));
    }

    // A bubble chart's settings are changed together and kept through the file; the scale stays from 0 to 300, and a chart of another kind has none of them. Fails when off: yes (the scale is written as given).
    void bubbleSettingsAreSetClampedAndKept()
    {
        QVERIFY(!bubbleOptionsApply(columns()));
        Chart c = columns(ChartKind::Bubble);
        QVERIFY(bubbleOptionsApply(c));
        QCOMPARE(bubbleOptions(c).scale, 100);
        BubbleOptions o;
        o.scale = 450;
        o.showNegative = true;
        o.sizeIsWidth = true;
        setBubbleOptions(&c, o);
        QCOMPARE(bubbleOptions(c).scale, 300);
        o.scale = -20;
        setBubbleOptions(&c, o);
        QCOMPARE(bubbleOptions(c).scale, 0);
        o.scale = 175;
        setBubbleOptions(&c, o);
        const BubbleOptions back = bubbleOptions(roundTrip(c));
        QVERIFY(back.scale == 175 && back.showNegative && back.sizeIsWidth);
        Chart plain = columns();
        setBubbleOptions(&plain, o);   // (a chart without bubbles is left as it is)
        QCOMPARE(writeChartPart(plain), writeChartPart(columns()));
    }
    // ---- the small workbook behind a chart made here (sheet/chartbook.h)

    // A chart whose dates are counted from 1904 is given a workbook that counts from 1904, so that its cells show the days the chart does (#645).
    void aMadeWorkbookCountsDatesAsItsChartDoes()
    {
        using namespace jp::office::sheet;
        for (const jp::calc::DateSystem system : {jp::calc::DateSystem::Date1900, jp::calc::DateSystem::Date1904}) {
            Chart chart = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
            chart.dateSystem = system;
            QByteArray bytes;
            QVERIFY(chartMakeBook(chart, &bytes));
            jp::office::Package package;
            QVERIFY(package.readLazy(bytes));
            Workbook book;
            QVERIFY(book.open(package));
            QVERIFY(book.info().dateSystem == system);
        }
    }

    // The layout is the one a workbook another program makes has: one sheet, "Sheet1", a space over the words, the series' names on top of their columns, a table over the block; the series name
    // absolute cells of it, with the values beside them.
    void aMadeChartIsLaidOutInAWorkbook()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
        QByteArray book;
        QVERIFY(chartMakeBook(chart, &book));
        QCOMPARE(chart.externalDataId, QStringLiteral("rId1"));
        const ChartSeries &first = chart.plots[0].series[0];
        QCOMPARE(first.nameRef, QStringLiteral("Sheet1!$B$1"));
        QCOMPARE(first.categoryRef, QStringLiteral("Sheet1!$A$2:$A$4"));
        QCOMPARE(first.valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(chart.plots[0].series[1].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(book, parts));
        QVERIFY(parts.contains(QStringLiteral("xl/worksheets/sheet1.xml")));
        QVERIFY(parts.contains(QStringLiteral("xl/tables/table1.xml")));
        QVERIFY(parts.value(QStringLiteral("xl/workbook.xml")).contains("name=\"Sheet1\""));
        QVERIFY(parts.value(QStringLiteral("xl/tables/table1.xml")).contains("ref=\"A1:C4\""));
        const QByteArray sheet = parts.value(QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY(sheet.contains("r=\"A1\""));
        QVERIFY(sheet.contains("r=\"C4\""));
        QVERIFY(!sheet.contains("r=\"D1\""));
        // the chart part names the workbook and carries the references with their values
        const QByteArray part = writeChartPart(chart);
        QVERIFY(part.contains("<c:externalData"));
        QVERIFY(part.contains("<c:f>Sheet1!$B$2:$B$4</c:f>"));
        QVERIFY(part.contains("<c:numCache>"));
        QVERIFY(!part.contains("c:numLit"));
        QVERIFY(!part.contains("c:strLit"));
        // one made workbook, in bytes: a document of charts must stay far under what a file keeps
        QVERIFY(book.size() < 8000);
        qInfo("a made workbook of three categories and two series is %lld bytes", qint64(book.size()));
    }

    // The same chart gives the same bytes, and a chart read back from its part is the same chart (the workbook is told from another program's by being what this makes of it).
    void aMadeWorkbookIsTheSameEachTime()
    {
        using namespace jp::office::sheet;
        QByteArray a, b;
        Chart one = chartOfData(ChartForm::Line, sampleChartData(ChartForm::Line), defaultTheme()), two = one;
        QVERIFY(chartMakeBook(one, &a));
        QVERIFY(chartMakeBook(two, &b));
        QCOMPARE(a, b);
        const qint64 made = chartBooksMadeForTest();
        const QByteArray part = writeChartPart(one);
        const Chart back = roundTrip(one);
        QVERIFY(chartKeepsOwnBook(back, part, a));
        QCOMPARE(chartBooksMadeForTest(), made + 1);
        // asking again about the same part and workbook makes none
        QVERIFY(chartKeepsOwnBook(back, part, a));
        QCOMPARE(chartBooksMadeForTest(), made + 1);
        // another program's workbook, or ours with a number changed, is not ours
        QVERIFY(!chartKeepsOwnBook(back, part, jp::testing::bookOf(jp::testing::bookRow(1, {jp::testing::bookNumber(QStringLiteral("A1"), 1)}))));
        Chart changed = chartWithoutBook(back);
        changed.plots[0].series[0].values[0] += 1;
        Chart pointed = changed;
        QByteArray other;
        QVERIFY(chartMakeBook(pointed, &other));
        QVERIFY(other != a);
        QVERIFY(!chartKeepsOwnBook(back, part, other));
    }

    // Every kind Insert offers is given one, reads back from its part as a chart with the same numbers, and is told to be its own; the kinds a grid can follow are read by it too.
    void everyKindOfChartMadeHereGetsAWorkbook()
    {
        using namespace jp::office::sheet;
        for (const ChartForm form : chartForms()) {
            const ChartData data = sampleChartData(form);
            Chart chart = chartOfData(form, data, defaultTheme());
            const Chart saved = roundTrip(chart);
            const ChartInfo literal = chartInfoOf(saved, writeChartPart(saved));   // (what the chart held before, as a file keeps it: a scatter's words are its x numbers)
            QByteArray book;
            QVERIFY2(chartMakeBook(chart, &book), qPrintable(QString::number(int(form))));
            const QByteArray part = writeChartPart(chart);
            QVERIFY(part.contains("<c:f>"));
            const Chart back = roundTrip(chart);
            QVERIFY2(chartKeepsOwnBook(back, part, book), qPrintable(QString::number(int(form))));
            // the numbers the chart stores are the ones it had
            const ChartInfo info = chartInfoOf(chartWithoutBook(back), writeChartPart(chartWithoutBook(back)));
            QVERIFY(info.valid);
            QCOMPARE(info.data.values, literal.data.values);
            QCOMPARE(info.data.seriesNames, literal.data.seriesNames);
            QCOMPARE(info.data.categories, literal.data.categories);
            QCOMPARE(info.data.values, data.values);
            ChartData read;
            const QString why = embeddedChartProblem(back, book, &read);
            if (why.isEmpty()) QCOMPARE(read.values, data.values);   // (a scatter's and a bubble chart's references are not ones a grid follows: those are edited as the chart's own)
        }
    }

    // A chart whose stored numbers and workbook cells disagree: the numbers the chart stores are what is drawn (nothing is fetched or worked out when it is read), the workbook's cells are what the
    // grid shows and changes, and the chart is not told to be its own, so it is never made over from its stored numbers.
    void aChartAndItsWorkbookThatDisagreeAreNotMadeOver()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
        QByteArray book;
        QVERIFY(chartMakeBook(chart, &book));
        const double cell = chart.plots[0].series[0].values[0];
        chart.plots[0].series[0].values[0] = cell + 100;
        const QByteArray part = writeChartPart(chart);
        const Chart back = roundTrip(chart);
        QCOMPARE(back.plots[0].series[0].values[0], cell + 100);
        QVERIFY(!chartKeepsOwnBook(back, part, book));
        ChartData cells;
        QVERIFY(embeddedChartProblem(back, book, &cells).isEmpty());
        QCOMPARE(cells.values[0][0], cell);
    }

    // A chart that can't be laid out (no series, a chart another program made with its workbook, a pivot chart) is not given one, and is left as it was.
    void aChartThatCannotBeLaidOutIsLeftAlone()
    {
        using namespace jp::office::sheet;
        QByteArray book;
        Chart none;
        QVERIFY(!chartMakeBook(none, &book));
        Chart foreign = bookChart();
        const Chart before = foreign;
        QVERIFY(!chartMakeBook(foreign, &book));
        QCOMPARE(writeChartPart(foreign), writeChartPart(before));
        Chart pivot = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
        pivot.pivotName = QStringLiteral("Table1");
        QVERIFY(!chartMakeBook(pivot, &book));
        ChartData many = sampleChartData(ChartForm::Column);
        while (many.categories.size() < kMostChartCategories + 1) {
            many.categories << QStringLiteral("c");
            for (auto &v : many.values) v << 1.0;
        }
        Chart tooMany = chartOfData(ChartForm::Column, many, defaultTheme());
        QVERIFY(!chartMakeBook(tooMany, &book));
    }

    // ---- ownership is by content (the parts of the package and their inflated bytes), never the bytes of the file

    // The same workbook packed another way (stored, entries in the other order), or with the header of its sizes in another language, is still ours; one with a part more, a cell changed, a formula, or a row
    // more is not; and one that inflates past the most a made workbook comes to, or is a file larger than that, is not, whatever it holds.
    void aWorkbookIsOursByItsContentNotByItsBytes()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Bubble, sampleChartData(ChartForm::Bubble), defaultTheme());
        QByteArray book;
        QVERIFY(chartMakeBook(chart, &book));
        const QByteArray part = writeChartPart(chart);
        const Chart back = roundTrip(chart);
        QVERIFY(chartKeepsOwnBook(back, part, book));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(book, parts));
        auto pack = [](const QMap<QString, QByteArray> &entries, bool reversed, bool compress) {
            jp::ZipWriter z;
            QStringList names = entries.keys();
            if (reversed) std::reverse(names.begin(), names.end());
            for (const QString &n : names) z.add(n, entries.value(n), compress);
            return z.finish();
        };
        auto asked = [&](const QByteArray &other) {
            return chartKeepsOwnBook(back, part, other);
        };
        const QByteArray stored = pack(parts, true, false), deflated = pack(parts, false, true);
        QVERIFY(stored != book);
        QVERIFY(asked(stored));
        QVERIFY(asked(deflated));
        // the header over a sizes column in another language (its cell and the table's column)
        QMap<QString, QByteArray> german = parts;
        int changed = 0;
        for (const QString &n : {QStringLiteral("xl/worksheets/sheet1.xml"), QStringLiteral("xl/tables/table1.xml")}) {
            QByteArray &bytes = german[n];
            changed += bytes.count("Series 1 size");
            bytes.replace("Series 1 size", "Serie 1 Gr\xc3\xb6\xc3\x9f" "e");
        }
        QVERIFY(changed >= 2);
        QVERIFY(asked(pack(german, false, true)));
        // a part more, a changed number, a formula, a row more, a different header over a series' numbers
        QMap<QString, QByteArray> more = parts;
        more[QStringLiteral("docProps/extra.xml")] = "<x/>";
        QVERIFY(!asked(pack(more, false, true)));
        QMap<QString, QByteArray> number = parts;
        QVERIFY(number[QStringLiteral("xl/worksheets/sheet1.xml")].contains("<v>3</v>"));
        number[QStringLiteral("xl/worksheets/sheet1.xml")].replace("<v>3</v>", "<v>3.5</v>");
        QVERIFY(!asked(pack(number, false, true)));
        QMap<QString, QByteArray> formula = parts;
        formula[QStringLiteral("xl/worksheets/sheet1.xml")].replace("<v>3</v>", "<f>1+2</f><v>3</v>");
        QVERIFY(!asked(pack(formula, false, true)));
        QMap<QString, QByteArray> row = parts;
        QVERIFY(row[QStringLiteral("xl/worksheets/sheet1.xml")].contains("</sheetData>"));
        row[QStringLiteral("xl/worksheets/sheet1.xml")].replace("</sheetData>", "<row r=\"9\"><c r=\"A9\"><v>1</v></c></row></sheetData>");
        QVERIFY(!asked(pack(row, false, true)));
        QMap<QString, QByteArray> name = parts;
        name[QStringLiteral("xl/worksheets/sheet1.xml")].replace("Series 1<", "Series 9<");
        QVERIFY(!asked(pack(name, false, true)));
        // bounds: past what a made workbook inflates to (its parts are not inflated: the directory says so), and a file past what it is
        QMap<QString, QByteArray> big = parts;
        big[QStringLiteral("docProps/pad.bin")] = QByteArray(int(kMostOwnBookInflated) + 1, '\0');
        const QByteArray bigBook = pack(big, false, true);
        QVERIFY(bigBook.size() < kMostOwnBookBytes);
        QVERIFY(!asked(bigBook));
        QMap<QString, QByteArray> noise = parts;
        QByteArray random(int(kMostOwnBookBytes) + 10, '\0');
        quint32 x = 12345;
        for (char &c : random) {
            x = x * 1664525u + 1013904223u;
            c = char(x >> 24);
        }
        noise[QStringLiteral("docProps/pad.bin")] = random;
        const QByteArray noisy = pack(noise, false, true);
        QVERIFY(noisy.size() > kMostOwnBookBytes);
        QVERIFY(!asked(noisy));
    }

    // Asking whether a chart's workbook is ours makes one workbook, once, and the answer is kept by content: through a hundred charts, twice, makes a hundred and none more; with the answers kept
    // for fewer charts than there are (the old number, 32), the second pass makes them all again.
    void theAnswerForAChartIsMadeOnceUntilItOrItsWorkbookChanges()
    {
        using namespace jp::office::sheet;
        struct Made {
            Chart back;
            QByteArray part, book;
        };
        QVector<Made> all;
        for (int i = 0; i < 100; ++i) {
            ChartData data = sampleChartData(ChartForm::Column);
            data.values[0][0] = 100 + i;
            Chart chart = chartOfData(ChartForm::Column, data, defaultTheme());
            Made m;
            QVERIFY(chartMakeBook(chart, &m.book));
            m.part = writeChartPart(chart);
            m.back = roundTrip(chart);
            all << m;
        }
        for (const int most : {0, 32}) {
            setChartBookAnswersKeptForTest(most);   // (it forgets what was asked)
            const auto restore = qScopeGuard([] { setChartBookAnswersKeptForTest(0); });
            const qint64 before = chartBooksMadeForTest();
            for (const Made &m : std::as_const(all)) QVERIFY(chartKeepsOwnBook(m.back, m.part, m.book));
            QCOMPARE(chartBooksMadeForTest() - before, qint64(100));
            for (const Made &m : std::as_const(all)) QVERIFY(chartKeepsOwnBook(m.back, m.part, m.book));
            QCOMPARE(chartBooksMadeForTest() - before, most == 0 ? qint64(100) : qint64(200));
        }
    }

    // Every kind Insert offers, with every case of data a person can type, is laid out in a workbook that is ours after the chart is written and read again, and every referenced cell holds what
    // the chart stores beside the reference (read back with the workbook reader); a chart that has a text like "=1+1" has it as text. What the grid shows of it is what was typed, the words as the
    // chart keeps them. The kinds the grid follows by their references (the columns, lines, and the rest, and a scatter's and a bubble chart's x and sizes) are read by it as the numbers made.
    void everyKindOfChartWithEveryCaseOfDataStaysOursAndItsCellsAgree()
    {
        using namespace jp::office::sheet;
        int laidOut = 0, shown = 0;
        for (const ChartForm form : chartForms()) {
            for (const QString &name : jp::testing::ownCaseNames()) {
                bool applies = true;
                const ChartData data = jp::testing::ownCaseData(form, name, &applies);
                if (!applies) continue;
                const QString where = QStringLiteral("form %1, case %2").arg(int(form)).arg(name);
                QVERIFY2(chartDataIsUsable(data), qPrintable(where));
                Chart chart = chartOfData(form, data, defaultTheme());
                QByteArray book;
                QVERIFY2(chartMakeBook(chart, &book), qPrintable(where));
                ++laidOut;
                const QByteArray part = writeChartPart(chart);
                const Chart back = roundTrip(chart);
                QVERIFY2(chartKeepsOwnBook(back, part, book), qPrintable(where));
                QCOMPARE(jp::testing::ownBookDisagreesWithChart(back, book), QString());
                // the chart is the same after it is read, and the workbook made of it again is the same
                QCOMPARE(writeChartPart(back), part);
                Chart again = chartWithoutBook(back);
                QByteArray bookAgain;
                QVERIFY2(chartMakeBook(again, &bookAgain), qPrintable(where));
                QCOMPARE(bookAgain, book);
                // edited in the grid as the chart's own: the words as kept, the numbers as typed
                ChartData grid;
                QVERIFY2(chartDataProblem(chartWithoutBook(back), &grid).isEmpty(), qPrintable(where));
                QCOMPARE(grid.values, data.values);
                const bool bubble = jp::testing::ownFormIsBubble(form), xy = jp::testing::ownFormIsXy(form);
                for (int i = 0; i < data.seriesNames.size(); ++i)
                    if (!bubble || i % 2 == 0) QCOMPARE(grid.seriesNames[i], jp::testing::ownNameKept(data.seriesNames[i], bubble ? i / 2 : i));
                if (!xy)
                    for (int i = 0; i < data.categories.size(); ++i) QCOMPARE(grid.categories[i], jp::testing::ownWordKept(data.categories[i]));
                // followed by its references too (the grid of the workbook's cells), where the cells are plain
                ChartData cells;
                const QString why = embeddedChartProblem(back, book, &cells);
                QVERIFY2(why.isEmpty(), qPrintable(where + QStringLiteral(": ") + why));
                QCOMPARE(cells.values, grid.values);
                if (!xy) QCOMPARE(cells.categories, grid.categories);
                ++shown;
                if (name == QLatin1String("formulaText")) {
                    jp::testing::OwnBookCells c(book);
                    QString text;
                    QVERIFY(c.text(0, 1, &text));
                    QCOMPARE(text, QStringLiteral("=1+1"));
                    QVERIFY(!c.anyFormula());
                }
            }
        }
        QVERIFY(laidOut > 200);
        QCOMPARE(shown, laidOut);
        qInfo("%d kinds-by-cases were laid out, read back, and edited as ours", laidOut);
    }

    // What a chart that holds a scatter's or bubble chart's references says, read by its references: x numbers, y numbers, sizes; an edit of each changes the cells and the stored numbers, as one.
    void aScatterAndABubbleChartAreFollowedByTheirReferencesAndEditedThroughThem()
    {
        using namespace jp::office::sheet;
        for (const ChartForm form : {ChartForm::Scatter, ChartForm::Bubble}) {
            Chart chart = chartOfData(form, sampleChartData(form), defaultTheme());
            QByteArray book;
            QVERIFY(chartMakeBook(chart, &book));
            const Chart back = roundTrip(chart);
            QVERIFY(!back.plots[0].series[0].xRef.isEmpty());
            ChartData cells;
            QVERIFY2(embeddedChartProblem(back, book, &cells).isEmpty(), qPrintable(embeddedChartProblem(back, book)));
            QCOMPARE(cells.values, sampleChartData(form).values);
            ChartData edited = cells;
            edited.categories[1] = QStringLiteral("2.5");
            edited.values[0][2] = 77;
            if (form == ChartForm::Bubble) edited.values[1][0] = 9;
            Chart changed = back;
            QByteArray newBook;
            QVERIFY(embeddedChartSetData(changed, book, edited, &newBook));
            QCOMPARE(changed.plots[0].series[0].xValues[1], 2.5);
            QCOMPARE(changed.plots[0].series[0].values[2], 77.0);
            if (form == ChartForm::Bubble) QCOMPARE(changed.plots[0].series[0].sizes[0], 9.0);
            QCOMPARE(jp::testing::ownBookDisagreesWithChart(changed, newBook), QString());
            // a word is no x number
            ChartData words = cells;
            words.categories[0] = QStringLiteral("north");
            Chart refused = back;
            QVERIFY(!embeddedChartSetData(refused, book, words, nullptr));
        }
    }

    // A chart with a blank number has no cell for the grid to hold, so it keeps its numbers itself; nothing is made of it and it is left as it was.
    void aChartWithABlankNumberIsNotLaidOut()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
        chart.plots[0].series[0].values[1] = std::numeric_limits<double>::quiet_NaN();
        const Chart before = chart;
        QByteArray book;
        QVERIFY(!chartMakeBook(chart, &book));
        QCOMPARE(writeChartPart(chart), writeChartPart(before));
        Chart bubble = chartOfData(ChartForm::Bubble, sampleChartData(ChartForm::Bubble), defaultTheme());
        bubble.plots[0].series[0].sizes[2] = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!chartMakeBook(bubble, &book));
    }

    // A bubble series with no sizes has bubbles of one size, as its file says (a list of 1s): it is laid out with them, and is the same after it is written and read.
    void aBubbleSeriesWithNoSizesIsLaidOutWithOnes()
    {
        using namespace jp::office::sheet;
        ChartData data = sampleChartData(ChartForm::Bubble);
        data.values.removeLast();
        data.seriesNames.removeLast();
        Chart chart = chartOfData(ChartForm::Bubble, data, defaultTheme());
        QVERIFY(chart.plots[0].series[1].sizes.isEmpty());
        QByteArray book;
        QVERIFY(chartMakeBook(chart, &book));
        QCOMPARE(chart.plots[0].series[1].sizes, QVector<double>(4, 1.0));
        const QByteArray part = writeChartPart(chart);
        QVERIFY(chartKeepsOwnBook(roundTrip(chart), part, book));
        QCOMPARE(jp::testing::ownBookDisagreesWithChart(roundTrip(chart), book), QString());
    }

    // A chart that was a scatter and is a column chart now still says its x numbers are numbers (a flag left on its series): it is laid out with the words it has, and is ours after it is written and read.
    void aChartChangedFromAScatterIsLaidOutWithItsWords()
    {
        using namespace jp::office::sheet;
        Chart scatter = chartOfData(ChartForm::Scatter, sampleChartData(ChartForm::Scatter), defaultTheme());
        QByteArray first;
        QVERIFY(chartMakeBook(scatter, &first));
        Chart chart = chartWithoutBook(roundTrip(scatter));
        QVERIFY(chart.plots[0].series[0].categoryRefNumeric);
        QVERIFY(chartSetForm(chart, ChartForm::Column, defaultTheme()));
        QByteArray book;
        QVERIFY(chartMakeBook(chart, &book));
        QVERIFY(!chart.plots[0].series[0].categoryRefNumeric);
        const QByteArray part = writeChartPart(chart);
        QVERIFY(chartKeepsOwnBook(roundTrip(chart), part, book));
        QCOMPARE(jp::testing::ownBookDisagreesWithChart(roundTrip(chart), book), QString());
    }

    // A date axis's words are numbers in the cells, in the number format the chart names for them (as a workbook another program makes has them): laid out, ours after reading, and the cells agree.
    void aDateAxisIsLaidOutAsDateCells()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Line, sampleChartData(ChartForm::Line), defaultTheme());
        for (ChartSeries &s : chart.plots[0].series) {
            s.categoryRefNumeric = true;
            s.categoryNumbers = {46027, 46058, 46086};
            s.categoryFormat = QStringLiteral("m/d/yyyy");
            s.categories = {QStringLiteral("1/5/2026"), QStringLiteral("2/5/2026"), QStringLiteral("3/5/2026")};
        }
        QByteArray book;
        QVERIFY(chartMakeBook(chart, &book));
        const QByteArray part = writeChartPart(chart);
        QVERIFY(part.contains("<c:numRef>"));
        const Chart back = roundTrip(chart);
        QVERIFY(chartKeepsOwnBook(back, part, book));
        QCOMPARE(jp::testing::ownBookDisagreesWithChart(back, book), QString());
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(book, parts));
        QVERIFY(parts.value(QStringLiteral("xl/styles.xml")).contains("numFmtId=\"14\""));   // (the plain short date is the built-in format)
        QVERIFY(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("r=\"A2\" s=\""));
        // numbers that are not dates (a year: General) stay plain cells
        Chart years = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
        for (ChartSeries &s : years.plots[0].series) {
            s.categoryRefNumeric = true;
            s.categoryNumbers = {2024, 2025, 2026};
        }
        QByteArray plain;
        QVERIFY(chartMakeBook(years, &plain));
        QVERIFY(chartKeepsOwnBook(roundTrip(years), writeChartPart(years), plain));
    }

    // A chart of dates is written on a date axis, and its workbook holds the dates in the built-in short date format (no format of its own).
    void aChartOfDatesIsWrittenOnADateAxisWithTheBuiltInDateFormat()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Line, sampleChartData(ChartForm::Line), defaultTheme());
        for (ChartSeries &s : chart.plots[0].series) {
            s.categoryRefNumeric = true;
            s.categoryNumbers = {46027, 46058, 46086};
            s.categoryFormat = QStringLiteral("m/d/yyyy");
            s.categories = {QStringLiteral("1/5/2026"), QStringLiteral("2/5/2026"), QStringLiteral("3/5/2026")};
        }
        QByteArray book;
        QVERIFY(chartMakeBook(chart, &book));
        const QByteArray part = writeChartPart(chart);
        QVERIFY(part.contains("<c:dateAx>"));
        QVERIFY(!part.contains("<c:catAx>"));
        QVERIFY(part.contains("<c:baseTimeUnit val=\"days\"/>"));
        QVERIFY(part.contains("<c:numFmt formatCode=\"m/d/yyyy\" sourceLinked=\"1\"/>"));
        const Chart back = roundTrip(chart);
        QCOMPARE(int(back.axes[0].kind), int(ChartAxis::Date));
        QCOMPARE(back.plots[0].series[0].categories, chart.plots[0].series[0].categories);
        QCOMPARE(writeChartPart(back), part);
        QVERIFY(chartKeepsOwnBook(back, part, book));
        QCOMPARE(jp::testing::ownBookDisagreesWithChart(back, book), QString());
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(book, parts));
        QVERIFY(!parts.value(QStringLiteral("xl/styles.xml")).contains("<numFmt "));
        QVERIFY(parts.value(QStringLiteral("xl/styles.xml")).contains("numFmtId=\"14\""));
        // a date format of its own is a format of the workbook's, and a text axis the person chose stays one
        Chart own = chartOfData(ChartForm::Line, sampleChartData(ChartForm::Line), defaultTheme());
        for (ChartSeries &s : own.plots[0].series) {
            s.categoryRefNumeric = true;
            s.categoryNumbers = {46027, 46058, 46086};
            s.categoryFormat = QStringLiteral("d mmm yyyy");
            s.categories = {QStringLiteral("5 Jan 2026"), QStringLiteral("5 Feb 2026"), QStringLiteral("5 Mar 2026")};
        }
        QByteArray ownBook;
        QVERIFY(chartMakeBook(own, &ownBook));
        QVERIFY(jp::readZip(ownBook, parts));
        QVERIFY(parts.value(QStringLiteral("xl/styles.xml")).contains("numFmtId=\"164\""));
        Chart text = chart;
        text.axes[0].autoKind = false;
        QVERIFY(writeChartPart(text).contains("<c:catAx>"));
    }

    // A chart read from a file is written with the axis element the file had: a category axis with date-formatted numbers stays one (and the chart stays fully modeled and editable), a date axis stays a
    // date axis; a chart made here with dates is written on a date axis.
    void aChartFromAFileKeepsItsKindOfAxis()
    {
        using namespace jp::office::sheet;
        Chart made = chartOfData(ChartForm::Line, sampleChartData(ChartForm::Line), defaultTheme());
        for (ChartSeries &s : made.plots[0].series) {
            s.categoryRefNumeric = true;
            s.categoryNumbers = {46027, 46058, 46086};
            s.categoryFormat = QStringLiteral("m/d/yyyy");
            s.categories = {QStringLiteral("1/5/2026"), QStringLiteral("2/5/2026"), QStringLiteral("3/5/2026")};
        }
        QByteArray madeBook;
        QVERIFY(chartMakeBook(made, &madeBook));
        QVERIFY(writeChartPart(made).contains("<c:dateAx>"));
        // the part another program made: a category axis that chooses its own kind
        Chart plain = made;
        plain.axes[0].autoKind = false;
        QByteArray part = writeChartPart(plain);
        QVERIFY(part.contains("<c:auto val=\"0\"/>"));
        part.replace("<c:auto val=\"0\"/>", "<c:auto val=\"1\"/>");
        QString why;
        QVERIFY2(chartIsFullyModeled(part, &why), qPrintable(why));
        Chart back;
        QVERIFY(readChart(part, defaultTheme(), ColorMap(), &back, &why));
        QCOMPARE(int(back.axes[0].kind), int(ChartAxis::Category));
        QVERIFY(back.plots[0].series[0].categoryRefNumeric);
        QCOMPARE(writeChartPart(back), part);
        // and one with no automatic element at all
        QByteArray bare = part;
        bare.replace("<c:auto val=\"1\"/>", "");
        QVERIFY2(chartIsFullyModeled(bare, &why), qPrintable(why));
        Chart bareBack;
        QVERIFY(readChart(bare, defaultTheme(), ColorMap(), &bareBack, &why));
        QCOMPARE(writeChartPart(bareBack).contains("<c:dateAx>"), false);
        // a date axis stays a date axis
        const QByteArray dated = writeChartPart(made);
        Chart datedBack;
        QVERIFY(readChart(dated, defaultTheme(), ColorMap(), &datedBack, &why));
        QCOMPARE(writeChartPart(datedBack), dated);
        QVERIFY2(chartIsFullyModeled(dated, &why), qPrintable(why));
    }

    // Each kind of scatter chart is written with the style its kind has (the markers-only and the straight-line kinds "lineMarker", the smooth kinds "smoothMarker", with or without markers; the
    // lines of a markers-only chart are left out in its series), and is read as the kind it was.
    void eachKindOfScatterIsWrittenWithTheStyleItsKindHasAndReadAsItself()
    {
        using namespace jp::office::sheet;
        for (int variant = 0; variant < 5; ++variant) {
            Chart chart = chartOfData(ChartForm::Scatter, sampleChartData(ChartForm::Scatter), defaultTheme());
            const bool smooth = variant >= 3;
            chart.plots[0].lines = variant > 0;
            chart.plots[0].smooth = smooth;
            for (ChartSeries &s : chart.plots[0].series) {
                s.smooth = smooth;
                if (variant == 2 || variant == 4) s.marker.symbol = ChartMarker::None;
            }
            const ChartKind kind = variant == 0 ? ChartKind::Scatter : smooth ? ChartKind::ScatterSmooth : ChartKind::ScatterLines;
            QCOMPARE(int(kindOfChart(chart)), int(kind));
            const QByteArray part = writeChartPart(chart);
            const char *style = smooth ? "<c:scatterStyle val=\"smoothMarker\"/>" : "<c:scatterStyle val=\"lineMarker\"/>";
            QVERIFY2(part.contains(style), qPrintable(QString::number(variant)));
            QCOMPARE(part.contains("<c:symbol val=\"none\"/>"), variant == 2 || variant == 4);
            const Chart back = roundTrip(chart);
            QCOMPARE(int(kindOfChart(back)), int(kind));
            QCOMPARE(back.plots[0].lines, variant > 0);
            QCOMPARE(back.plots[0].series[0].smooth, smooth);
            QCOMPARE(chartSvg(back, QSizeF(480, 288)), chartSvg(chart, QSizeF(480, 288)));
            QCOMPARE(writeChartPart(back), part);
        }
    }

    // The places 1, 2, 3 are dropped only when no series had categories: a later series with real categories keeps them.
    void aLaterSeriesWithCategoriesKeepsThemOnSave()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
        QVERIFY(chart.plots[0].series.size() >= 2);
        chart.plots[0].series[0].categories.clear();
        chart.plots[0].series[1].categories = {QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3")};
        ChartData grid;
        QCOMPARE(chartDataProblem(chart, &grid), QString());
        QCOMPARE(grid.categories, QStringList({"1", "2", "3"}));
        QVERIFY(chartSetData(chart, grid, defaultTheme()));
        QCOMPARE(chart.plots[0].series[1].categories, QStringList({"1", "2", "3"}));
    }

    // A chart with no categories shows the places 1, 2, 3 in the grid; saved after an edit that left them as they were, it still has none.
    void theLabelsTheGridSuppliesAreNotSavedAsCategories()
    {
        using namespace jp::office::sheet;
        Chart chart = chartOfData(ChartForm::Column, sampleChartData(ChartForm::Column), defaultTheme());
        for (ChartSeries &s : chart.plots[0].series) s.categories.clear();
        ChartData grid;
        QCOMPARE(chartDataProblem(chart, &grid), QString());
        QCOMPARE(grid.categories, QStringList({"1", "2", "3"}));
        grid.values[0][1] = 99;
        QVERIFY(chartSetData(chart, grid, defaultTheme()));
        QVERIFY(chart.plots[0].series[0].categories.isEmpty());
        QCOMPARE(chart.plots[0].series[0].values[1], 99.0);
        // a longer list of places is still the places
        grid.categories << QStringLiteral("4");
        for (QVector<double> &v : grid.values) v << 7;
        QVERIFY(chartSetData(chart, grid, defaultTheme()));
        QVERIFY(chart.plots[0].series[0].categories.isEmpty());
        // a label the person changed is kept
        grid.categories[1] = QStringLiteral("two");
        QVERIFY(chartSetData(chart, grid, defaultTheme()));
        QCOMPARE(chart.plots[0].series[0].categories, grid.categories);
    }
    // One data point formatted alone: its own fill, line, marker, and pull-out are an override of that point only; what equals the series' is no override; reset takes it away; a point or series the
    // chart does not have changes nothing; and the override is kept by a save.
    // A chart read from a file with a point that has a gradient and a dashed, transparent border of its own, and another with a plain color.
    static Chart withOwnLookPoints()
    {
        QByteArray xml = writeChartPart(sheet::chartOfData(ChartForm::Column, sheet::sampleChartData(), defaultTheme()));
        const QByteArray points =
            "<c:dPt><c:idx val=\"1\"/><c:spPr><a:gradFill><a:gsLst><a:gs pos=\"0\"><a:srgbClr val=\"FF0000\"/></a:gs></a:gsLst></a:gradFill><a:ln w=\"12700\"><a:solidFill><a:srgbClr val=\"00FF00\"><a:alpha val=\"50000\"/></a:srgbClr></a:solidFill>"
            "<a:prstDash val=\"dash\"/></a:ln></c:spPr></c:dPt><c:dPt><c:idx val=\"2\"/><c:spPr><a:solidFill><a:srgbClr val=\"123456\"/></a:solidFill></c:spPr></c:dPt>";
        xml.insert(int(xml.indexOf("<c:cat>")), points);
        Chart r;
        QString why;
        if (!readChart(xml, defaultTheme(), ColorMap(), &r, &why)) qFatal("%s", qPrintable(why));
        return r;
    }

    static QByteArray pointMarkup(const Chart &c, int idx)
    {
        const QByteArray xml = writeChartPart(c);
        const QByteArray key = "<c:dPt><c:idx val=\"" + QByteArray::number(idx) + "\"/>";
        const int at = int(xml.indexOf(key));
        return at < 0 ? QByteArray() : xml.mid(at, int(xml.indexOf("</c:dPt>", at)) - at);
    }

    // A color scheme leaves a point with a fill of its own as it is, and a point whose color it does not change is not rewritten.
    void aColorSchemeKeepsAPointsOwnGradient()
    {
        Chart c = withOwnLookPoints();
        QVERIFY(pointMarkup(c, 1).contains("<a:gradFill>"));
        applyColorScheme(&c, 3);
        const QByteArray gradient = pointMarkup(c, 1);
        QVERIFY(gradient.contains("<a:gradFill>") && gradient.contains("<a:prstDash val=\"dash\"/>") && gradient.contains("<a:alpha val=\"50000\"/>"));
        QVERIFY(!pointMarkup(c, 2).contains("123456"));   // (a plain color is the scheme's now)
    }

    // Editing a point's border color keeps the dash and the transparency of the border.
    void aPointsBorderColorEditKeepsItsDashAndTransparency()
    {
        Chart c = withOwnLookPoints();
        ChartPointFormat f = pointFormatOf(c, 0, 1);
        f.look.line.dash.clear();   // (the pane's border rows have no dash: what they hand back has none)
        f.look.line.color = QColor("#0000FF");
        f.look.line.set = true;
        QVERIFY(setPointFormat(&c, 0, 1, f));
        const QByteArray dpt = pointMarkup(c, 1);
        QVERIFY(dpt.contains("0000FF") && !dpt.contains("00FF00"));
        QVERIFY(dpt.contains("<a:prstDash val=\"dash\"/>") && dpt.contains("<a:alpha val=\"50000\"/>") && dpt.contains("<a:gradFill>"));
    }

    // Reset to Match Style on a point takes away its fill color and look; the file then holds no element for it, unless the file held more for it (an effect here), which stays.
    void aPointResetLeavesNoElementOrOnlyWhatElseTheFileHeld()
    {
        Chart c = withOwnLookPoints();
        QVERIFY(pointHasOwnLook(c, 0, 2));
        QVERIFY(pointMarkup(c, 2).contains("123456"));
        QVERIFY(resetPointFormat(&c, 0, 2));
        QVERIFY(!pointHasOwnLook(c, 0, 2));
        QVERIFY(pointMarkup(c, 2).isEmpty());
        QVERIFY(!resetPointFormat(&c, 0, 2));   // (nothing left to reset)
        QVERIFY(!pointHasOwnLook(c, 0, 99) && !pointHasOwnLook(c, 9, 0));
        QByteArray xml = writeChartPart(sheet::chartOfData(ChartForm::Column, sheet::sampleChartData(), defaultTheme()));
        xml.insert(int(xml.indexOf("<c:cat>")), "<c:dPt><c:idx val=\"2\"/><c:spPr><a:solidFill><a:srgbClr val=\"123456\"/></a:solidFill><a:effectLst><a:outerShdw blurRad=\"40000\"/></a:effectLst></c:spPr></c:dPt>");
        Chart kept;
        QString why;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &kept, &why), qPrintable(why));
        QVERIFY(pointMarkup(kept, 2).contains("outerShdw"));
        QVERIFY(resetPointFormat(&kept, 0, 2));
        const QByteArray after = pointMarkup(kept, 2);
        QVERIFY(after.contains("outerShdw") && !after.contains("123456"));
        QVERIFY(!pointFormatOf(kept, 0, 2).look.fill.name().contains(QStringLiteral("123456")));
    }

    void aPointIsOfferedOnlyWhatItsKindOfChartDraws()
    {
        auto made = [](ChartForm form) { return sheet::chartOfData(form, sheet::sampleChartData(), defaultTheme()); };
        auto area = [](const ChartPointParts &p) { return p.fill || p.border || p.marker || p.pullOut; };
        const Chart column = made(ChartForm::Column), line = made(ChartForm::Line), pie = made(ChartForm::Pie), areaChart = made(ChartForm::Area);
        QVERIFY(chartPointParts(column, 0).fill && chartPointParts(column, 0).border && !chartPointParts(column, 0).marker);
        QVERIFY(chartPointParts(pie, 0).fill && chartPointParts(pie, 0).border && chartPointParts(pie, 0).pullOut);
        QVERIFY(!chartPointParts(line, 0).fill && !chartPointParts(line, 0).border && chartPointParts(line, 0).marker);
        QVERIFY(!area(chartPointParts(areaChart, 0)));
        // a fill, a border, or no fill on a point that draws none of them is no edit, and changes nothing (the document is not marked changed)
        for (const Chart &base : {line, areaChart}) {
            Chart c = base;
            ChartPointFormat f = pointFormatOf(c, 0, 1);
            f.look.fill = QColor("#112233");
            f.look.line.color = QColor("#445566");
            f.look.line.width = 3;
            f.look.line.set = true;
            f.look.noFill = true;
            QVERIFY(!setPointFormat(&c, 0, 1, f));
            QCOMPARE(writeChartPart(c), writeChartPart(base));
        }
        // the marker of a line's point is an edit
        Chart c = line;
        ChartPointFormat mark = pointFormatOf(c, 0, 1);
        mark.look.marker = ChartMarker::Square;
        QVERIFY(setPointFormat(&c, 0, 1, mark));
    }

    void aSingleDataPointIsFormattedAloneAndResetToItsSeries()
    {
        auto made = [](ChartForm form) { return sheet::chartOfData(form, sheet::sampleChartData(), defaultTheme()); };
        Chart c = made(ChartForm::Column);
        QVERIFY(chartPointCount(c, 0) >= 3);
        QVERIFY(!pointFormatOf(c, 0, 1).overridden);
        ChartPointFormat f = pointFormatOf(c, 0, 1);
        const QColor seriesFill = f.look.fill;
        QVERIFY(!setPointFormat(&c, 0, 1, f));   // (no change: no override)
        QVERIFY(!pointFormatOf(c, 0, 1).overridden);
        f.look.fill = QColor("#112233");
        f.look.line.color = QColor("#445566");
        f.look.line.width = 2;
        f.look.line.set = true;
        QVERIFY(setPointFormat(&c, 0, 1, f));
        QVERIFY(pointFormatOf(c, 0, 1).overridden);
        QCOMPARE(pointFormatOf(c, 0, 1).look.fill.name(), QStringLiteral("#112233"));
        QCOMPARE(pointFormatOf(c, 0, 1).look.line.width, 2.0);
        for (const int other : {0, 2}) QVERIFY(!pointFormatOf(c, 0, other).overridden);
        QVERIFY(!pointFormatOf(c, 1, 1).overridden);
        QCOMPARE(partLookOf(c, ChartPart::Series, 0).fill, seriesFill);
        QVERIFY(!partLookOf(c, ChartPart::Series, 0).line.set);
        const Chart back = roundTrip(c);
        QCOMPARE(pointFormatOf(back, 0, 1).look.fill.name(), QStringLiteral("#112233"));
        QCOMPARE(pointFormatOf(back, 0, 1).look.line.color.name(), QStringLiteral("#445566"));
        // set to what the series has: no override any more
        ChartPointFormat same = pointFormatOf(made(ChartForm::Column), 0, 1);
        QVERIFY(setPointFormat(&c, 0, 1, same));
        QVERIFY(!pointFormatOf(c, 0, 1).overridden);
        // reset
        QVERIFY(setPointFormat(&c, 1, 2, f));
        QVERIFY(resetPointFormat(&c, 1, 2));
        QVERIFY(!pointFormatOf(c, 1, 2).overridden);
        QVERIFY(!resetPointFormat(&c, 1, 2));
        // nothing for what the chart does not have
        QVERIFY(!setPointFormat(&c, 0, 999, f));
        QVERIFY(!setPointFormat(&c, 99, 0, f));
        QVERIFY(!resetPointFormat(&c, 99, 0));
        QVERIFY(!pointFormatOf(c, 99, 0).overridden);
        // a pie has a pull-out and no marker; a line has a marker and no pull-out
        Chart pie = made(ChartForm::Pie);
        QVERIFY(chartPointParts(pie, 0).pullOut && !chartPointParts(pie, 0).marker);
        ChartPointFormat slice = pointFormatOf(pie, 0, 0);
        slice.explosion = 30;
        QVERIFY(setPointFormat(&pie, 0, 0, slice));
        QCOMPARE(roundTrip(pie).plots[0].series[0].pointLooks.value(0).explosion, 30.0);
        QCOMPARE(pointFormatOf(pie, 0, 1).explosion, 0.0);
        Chart line = made(ChartForm::Line);
        QVERIFY(chartPointParts(line, 0).marker && !chartPointParts(line, 0).pullOut);
        ChartPointFormat mark = pointFormatOf(line, 0, 2);
        mark.look.marker = ChartMarker::Square;
        QVERIFY(setPointFormat(&line, 0, 2, mark));
        QCOMPARE(int(roundTrip(line).plots[0].series[0].pointLooks.value(2).marker.symbol), int(ChartMarker::Square));
        QVERIFY(!roundTrip(line).plots[0].series[0].pointLooks.contains(1));
    }
};

JP_TEST_CLASS(SheetChartEditTests)
#include "tst_sheet_chartedit.moc"
