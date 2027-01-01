// Tests of libs/office: writing charts (office/chart_write.h): a chart written and read again is the chart; a part with more in it than the model holds is not written over.
#include "officehelpers.h"

#include "office/chart_write.h"

#include <QDomDocument>
#include <QRegularExpression>
#include <QXmlStreamReader>

using namespace jp::office;

namespace {

ChartSeries seriesOf(const QString &name, const QString &nameRef, const QString &catRef, const QString &valRef, const QStringList &cats, const QVector<double> &values, const QColor &color)
{
    ChartSeries s;
    s.name = name;
    s.nameRef = nameRef;
    s.categoryRef = catRef;
    s.valueRef = valRef;
    s.categories = cats;
    s.values = values;
    s.color = color;
    s.colorFromFile = true;
    return s;
}

ChartAxis *axisOf(Chart &c, qint64 id)
{
    for (ChartAxis &a : c.axes)
        if (a.id == id) return &a;
    return nullptr;
}

// Columns with a line over them, the line against a second value axis, with a title, axis titles, a legend at the bottom, and data labels on the line.
Chart comboChart()
{
    Chart c = blankChart(defaultTheme());
    ChartPlot bars;
    bars.type = ChartType::Bar;
    bars.axisIds[0] = 111;
    bars.axisIds[1] = 222;
    bars.gapWidth = 80;
    bars.series << seriesOf(QStringLiteral("East"), QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QColor("#4472C4"));
    bars.series << seriesOf(QStringLiteral("West"), QStringLiteral("Sheet1!$C$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$C$2:$C$4"), {"Q1", "Q2", "Q3"}, {5, 10, 15}, QColor("#ED7D31"));
    ChartPlot line;
    line.type = ChartType::Line;
    line.grouping = ChartGrouping::Standard;
    line.axisIds[0] = 333;
    line.axisIds[1] = 444;
    ChartSeries total = seriesOf(QStringLiteral("Total"), QString(), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$D$2:$D$4"), {"Q1", "Q2", "Q3"}, {15, 30, 45}, QColor("#70AD47"));
    total.labels.value = true;
    total.labels.position = QStringLiteral("t");
    total.smooth = true;
    line.series << total;
    c.plots << bars << line;
    ChartAxis cat, val, cat2, val2;
    cat.kind = ChartAxis::Category;
    cat.id = 111;
    cat.crossId = 222;
    cat.title.present = true;
    cat.title.text = QStringLiteral("Quarter");
    val.kind = ChartAxis::Value;
    val.id = 222;
    val.crossId = 111;
    val.position = QStringLiteral("l");
    val.majorGridlines = true;
    val.autoMax = false;
    val.max = 50;
    val.title.present = true;
    val.title.text = QStringLiteral("Units");
    cat2 = cat;
    cat2.id = 333;
    cat2.crossId = 444;
    cat2.deleted = true;
    cat2.title = ChartTitle();
    val2 = val;
    val2.id = 444;
    val2.crossId = 333;
    val2.position = QStringLiteral("r");
    val2.crosses = QStringLiteral("max");
    val2.majorGridlines = false;
    val2.autoMax = true;
    val2.title = ChartTitle();
    c.axes << cat << val << cat2 << val2;
    c.title.present = true;
    c.title.text = QStringLiteral("Sales & costs <2026>");
    c.legend.shown = true;
    c.legend.position = QStringLiteral("b");
    c.blanksAs = QStringLiteral("zero");
    c.plotVisibleOnly = false;
    return c;
}

} // namespace

class OfficeChartWriteTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // A fill's transparency is written inside its color, as 8 bits make it (128 of 255 is 50196 of 100000, not a whole percent), and is read from there or from beside the color, where released versions wrote it.
    void aFillsTransparencyIsWrittenInsideItsColorAndKeptExact()
    {
        Chart c = comboChart();
        QColor half("#4472C4");
        half.setAlpha(128);
        c.plots[0].series[0].color = half;
        const QByteArray xml = writeChartPart(c);
        QVERIFY2(xml.contains("<a:srgbClr val=\"4472C4\"><a:alpha val=\"50196\"/></a:srgbClr>"), xml.constData());
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QCOMPARE(r.plots[0].series[0].color.alpha(), 128);
        QCOMPARE(writeChartPart(r), xml);   // (an unedited save writes the same value)
        // the old placement: beside the color element
        QByteArray old = xml;
        old.replace("<a:srgbClr val=\"4472C4\"><a:alpha val=\"50196\"/></a:srgbClr>", "<a:srgbClr val=\"4472C4\"/><a:alpha val=\"50196\"/>");
        QVERIFY(old != xml);
        Chart o;
        QVERIFY2(readChart(old, defaultTheme(), ColorMap(), &o, &err), qPrintable(err));
        QCOMPARE(o.plots[0].series[0].color.alpha(), 128);
    }

    void aWrittenChartReadsBackAsTheChart()
    {
        const Chart c = comboChart();
        const QByteArray xml = writeChartPart(c);
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QCOMPARE(int(r.plots.size()), 2);
        QCOMPARE(int(r.plots[0].type), int(ChartType::Bar));
        QCOMPARE(int(r.plots[1].type), int(ChartType::Line));
        QCOMPARE(r.plots[0].gapWidth, 80);
        QCOMPARE(r.plots[0].series.size(), 2);
        QCOMPARE(r.plots[0].series[1].name, QStringLiteral("West"));
        QCOMPARE(r.plots[0].series[1].nameRef, QStringLiteral("Sheet1!$C$1"));
        QCOMPARE(r.plots[0].series[1].categoryRef, QStringLiteral("Sheet1!$A$2:$A$4"));
        QCOMPARE(r.plots[0].series[1].valueRef, QStringLiteral("Sheet1!$C$2:$C$4"));
        QCOMPARE(r.plots[0].series[1].values, (QVector<double>{5, 10, 15}));
        QCOMPARE(r.plots[0].series[0].categories, QStringList({"Q1", "Q2", "Q3"}));
        QCOMPARE(r.plots[0].series[0].color.name(), QStringLiteral("#4472c4"));
        QVERIFY(r.plots[1].series[0].smooth);
        QVERIFY(r.plots[1].series[0].labels.value);
        QCOMPARE(r.plots[1].series[0].labels.position, QStringLiteral("t"));
        QVERIFY(r.plots[1].series[0].nameRef.isEmpty());
        QCOMPARE(r.plots[1].series[0].name, QStringLiteral("Total"));
        // axes, with the second pair of them the line is drawn against
        QCOMPARE(r.axes.size(), 4);
        QCOMPARE(r.plots[1].axisIds[1], qint64(444));
        QVERIFY(r.axis(444) && r.axis(444)->crosses == QLatin1String("max"));
        QVERIFY(r.axis(333)->deleted);
        QVERIFY(r.axis(222)->majorGridlines);
        QVERIFY(!r.axis(222)->autoMax);
        QCOMPARE(r.axis(222)->max, 50.0);
        QCOMPARE(r.axis(222)->title.text, QStringLiteral("Units"));
        QCOMPARE(r.axis(111)->title.text, QStringLiteral("Quarter"));
        // the chart's own words, with what XML cannot hold in a text set right
        QCOMPARE(r.title.text, QStringLiteral("Sales & costs <2026>"));
        QVERIFY(r.legend.shown);
        QCOMPARE(r.legend.position, QStringLiteral("b"));
        QCOMPARE(r.blanksAs, QStringLiteral("zero"));
        QVERIFY(!r.plotVisibleOnly);
    }

    void aChartMadeOfTheModelIsDrawnAsTheModelIs()
    {
        // what a person sees of a chart made here is what the reader makes of the part it is saved as
        const Chart c = comboChart();
        Chart r;
        QVERIFY(readChart(writeChartPart(c), defaultTheme(), ColorMap(), &r));
        QCOMPARE(chartSvg(r, QSizeF(480, 288)), chartSvg(c, QSizeF(480, 288)));
    }

    // The legend key of a data label (the small square of the series' color) is kept, written, and drawn beside the label.
    // A series a chart filter leaves out is written as a filtered series of the extension (c15:filteredBarSeries and its kin) inside the plot's extLst, so another program shows it hidden too; it is read back hidden, in its place.
    void aFilteredSeriesIsWrittenAsAnExtensionAndReadBackHidden()
    {
        Chart c = comboChart();
        c.plots[0].series[0].filtered = true;
        c.plots[1].series[0].filtered = true;
        const QByteArray xml = writeChartPart(c);
        QDomDocument doc;
        QVERIFY(doc.setContent(xml, QDomDocument::ParseOption::UseNamespaceProcessing));
        const QString c15 = QStringLiteral("http://schemas.microsoft.com/office/drawing/2012/chart");
        const QString cns = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/chart");
        QCOMPARE(doc.elementsByTagNameNS(c15, QStringLiteral("filteredBarSeries")).size(), 1);
        QCOMPARE(doc.elementsByTagNameNS(c15, QStringLiteral("filteredLineSeries")).size(), 1);
        // the plain series list holds only the ones that are shown, and the extension comes last in the plot
        const QDomNodeList bars = doc.elementsByTagNameNS(cns, QStringLiteral("barChart"));
        QCOMPARE(bars.size(), 1);
        int plain = 0;
        for (QDomElement e = bars.at(0).toElement().firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) plain += e.localName() == QLatin1String("ser");
        QCOMPARE(plain, 1);
        QCOMPARE(bars.at(0).toElement().lastChildElement().localName(), QStringLiteral("extLst"));
        QCOMPARE(bars.at(0).toElement().lastChildElement().firstChildElement().attribute(QStringLiteral("uri")), QStringLiteral("{02D57815-91ED-43cb-92C2-25804820EDAC}"));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QCOMPARE(r.plots[0].series.size(), 2);
        QVERIFY(r.plots[0].series[0].filtered);
        QCOMPARE(r.plots[0].series[0].name, QStringLiteral("East"));
        QCOMPARE(r.plots[0].series[0].values, (QVector<double>{10, 20, 30}));
        QVERIFY(!r.plots[0].series[1].filtered);
        QVERIFY(r.plots[1].series[0].filtered);
        QCOMPARE(r.plots[1].series[0].name, QStringLiteral("Total"));
        // and writing it again changes nothing: the part is modeled, so it may be written over
        QCOMPARE(writeChartPart(r), xml);
        QVERIFY(chartIsFullyModeled(xml, nullptr));
    }

    // "Value from cells": the labels' words are the cells' (c15:showDataLabelsRange in the labels and c15:datalabelsRange with its cache in the series), written, read back, and drawn.
    void dataLabelsFromCellsAreKeptAndDrawn()
    {
        Chart c = comboChart();
        ChartSeries &s = c.plots[0].series[0];
        s.labels.cells = true;
        s.labelCellsRef = QStringLiteral("Sheet1!$E$2:$E$4");
        s.labelCellsText = QStringList{QStringLiteral("alpha"), QString(), QStringLiteral("gamma & co")};
        const QByteArray xml = writeChartPart(c);
        QDomDocument doc;
        QVERIFY(doc.setContent(xml, QDomDocument::ParseOption::UseNamespaceProcessing));
        const QString c15 = QStringLiteral("http://schemas.microsoft.com/office/drawing/2012/chart");
        QCOMPARE(doc.elementsByTagNameNS(c15, QStringLiteral("showDataLabelsRange")).size(), 1);
        QCOMPARE(doc.elementsByTagNameNS(c15, QStringLiteral("datalabelsRange")).size(), 1);
        QCOMPARE(doc.elementsByTagNameNS(c15, QStringLiteral("f")).at(0).toElement().text(), QStringLiteral("Sheet1!$E$2:$E$4"));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        const ChartSeries &back = r.plots[0].series[0];
        QVERIFY(back.labels.cells);
        QCOMPARE(back.labelCellsRef, QStringLiteral("Sheet1!$E$2:$E$4"));
        QCOMPARE(back.labelCellsText, s.labelCellsText);
        QVERIFY(!r.plots[0].series[1].labels.cells);
        QCOMPARE(writeChartPart(r), xml);
        QVERIFY(chartIsFullyModeled(xml, nullptr));
        const QByteArray svg = chartSvg(r, QSizeF(480, 288));
        QVERIFY(svg.contains("alpha") && svg.contains("gamma &amp; co"));
        // the same chart without it draws neither
        QVERIFY(!chartSvg(comboChart(), QSizeF(480, 288)).contains("alpha"));
    }

    // The markup of a label moved from its place (c:dLbl with a c:layout of fractions of the chart), as the file writes it.
    static QByteArray movedLabel(int at, const QByteArray &x, const QByteArray &y)
    {
        return "<c:dLbl xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:idx val=\"" + QByteArray::number(at) + "\"/><c:layout><c:manualLayout><c:x val=\"" + x + "\"/><c:y val=\"" + y
               + "\"/></c:manualLayout></c:layout><c:showLegendKey val=\"0\"/><c:showVal val=\"1\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/></c:dLbl>";
    }

    // The leader lines drawn in a picture: a group drawn in the color the test gives them holds each as a polyline; the box of its two ends.
    static QVector<QRectF> leaderStrokes(const QByteArray &svg)
    {
        QVector<QRectF> out;
        const QString text = QString::fromUtf8(svg);
        const QRegularExpression group(QStringLiteral("<g [^>]*stroke=\"#123456\"[^>]*>(.*?)(?=<g |</g>|$)"), QRegularExpression::DotMatchesEverythingOption);
        const QRegularExpression poly(QStringLiteral("<polyline[^>]*points=\"([^\"]*)\""));
        for (auto g = group.globalMatch(text); g.hasNext();) {
            const QString body = g.next().captured(1);
            for (auto it = poly.globalMatch(body); it.hasNext();) {
                const QStringList pairs = it.next().captured(1).split(QLatin1Char(' '), Qt::SkipEmptyParts);
                if (pairs.size() != 2) {
                    out << QRectF(-1e9, -1e9, 0, 0);   // (a line the test cannot read the ends of: it still counts, and fails the bounds)
                    continue;
                }
                const QStringList a = pairs[0].split(QLatin1Char(',')), b = pairs[1].split(QLatin1Char(','));
                if (a.size() != 2 || b.size() != 2) continue;
                out << QRectF(QPointF(a[0].toDouble(), a[1].toDouble()), QPointF(b[0].toDouble(), b[1].toDouble())).normalized();
            }
        }
        return out;
    }

    static Chart linesWithAMovedLabel(int leaders)
    {
        Chart c = comboChart();
        ChartSeries &s = c.plots[1].series[0];
        s.labels.kept.insert(1, movedLabel(1, "0.15", "-0.2"));
        s.labels.moved.insert(1, QPointF(0.15, -0.2));
        s.labels.leaderLines = leaders;
        s.labels.leaderLine.set = true;
        s.labels.leaderLine.color = QColor("#123456");
        s.labels.leaderLine.width = 1;
        return c;
    }

    // A label moved away from its point is joined to it by a line: one line for the one label moved, none when leader lines are off, none for a label at its usual place, and a pie's outside labels too.
    void aMovedLabelHasALeaderLine()
    {
        const QSizeF size(480, 288);
        const QVector<QRectF> on = leaderStrokes(chartSvg(linesWithAMovedLabel(1), size));
        QCOMPARE(on.size(), 1);
        QVERIFY(on[0].width() > 1 || on[0].height() > 1);   // (it has a length)
        QVERIFY(on[0].left() >= 0 && on[0].top() >= 0 && on[0].right() <= size.width() && on[0].bottom() <= size.height());
        QVERIFY(leaderStrokes(chartSvg(linesWithAMovedLabel(0), size)).isEmpty());
        // at its usual place (the label of the series is not moved) there is none
        Chart usual = linesWithAMovedLabel(1);
        usual.plots[1].series[0].labels.moved.clear();
        QVERIFY(leaderStrokes(chartSvg(usual, size)).isEmpty());
        // a pie's labels outside the slices: only the moved one has a line, and a pie's are on when the file says nothing
        Chart pie = blankChart(defaultTheme());
        ChartPlot plot;
        plot.type = ChartType::Pie;
        plot.series << seriesOf(QStringLiteral("Share"), QString(), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), {"A", "B", "C"}, {50, 30, 20}, QColor("#4472C4"));
        ChartDataLabels &l = plot.series[0].labels;
        l.value = true;
        l.position = QStringLiteral("outEnd");
        l.leaderLine.set = true;
        l.leaderLine.color = QColor("#123456");
        pie.plots << plot;
        QVERIFY(leaderStrokes(chartSvg(pie, size)).isEmpty());
        pie.plots[0].series[0].labels.moved.insert(1, QPointF(0.12, 0.15));
        QCOMPARE(leaderStrokes(chartSvg(pie, size)).size(), 1);
        pie.plots[0].series[0].labels.leaderLines = 0;
        QVERIFY(leaderStrokes(chartSvg(pie, size)).isEmpty());
    }

    static Chart roundTripOf(const QByteArray &xml)
    {
        Chart r;
        QString err;
        if (!readChart(xml, defaultTheme(), ColorMap(), &r, &err)) qFatal("%s", qPrintable(err));
        return r;
    }

    // The leader-line look a file gives (a theme color with transparency, which the model does not hold) is kept as the file wrote it, once, through reading, writing, and turning the lines off and on.
    void aLeaderLineLookTheFileGivesIsKeptAsWritten()
    {
        Chart c = linesWithAMovedLabel(1);
        c.plots[1].series[0].labels.leaderLine = ChartLine();
        QByteArray xml = writeChartPart(c);
        const QByteArray look = "<c15:leaderLines><c:spPr><a:ln w=\"9525\"><a:solidFill><a:schemeClr val=\"accent2\"><a:alpha val=\"40000\"/></a:schemeClr></a:solidFill></a:ln></c:spPr></c15:leaderLines>";
        // (the writer puts the namespace declaration on the element; what is inside it is the file's, byte for byte)
        const QByteArray inner = look.mid(look.indexOf("<c:spPr>"));
        QVERIFY(xml.contains("<c15:showLeaderLines val=\"1\"/>"));
        xml.replace("<c15:showLeaderLines val=\"1\"/>", "<c15:showLeaderLines val=\"1\"/>" + look);
        Chart r = roundTripOf(xml);
        QVERIFY(r.plots[1].series[0].labels.leaderLine.set);   // (read, for drawing)
        QByteArray back = writeChartPart(r);
        QCOMPARE(back.count("<c15:leaderLines"), 1);
        QVERIFY2(back.contains(inner), "the look is as the file wrote it");
        r.plots[1].series[0].labels.leaderLines = 0;   // (what Leader Lines in the menu sets, off and on)
        r.plots[1].series[0].labels.leaderLines = 1;
        back = writeChartPart(r);
        QCOMPARE(back.count("<c15:leaderLines"), 1);
        QCOMPARE(back.count("<c15:showLeaderLines"), 1);
        QVERIFY(back.contains(inner));
    }

    // The setting, the look, and the moved label are kept by the part: written, read back, written again the same, and a chart with none of them writes what it wrote before.
    void leaderLinesAreKeptInThePart()
    {
        const Chart c = linesWithAMovedLabel(1);
        const QByteArray xml = writeChartPart(c);
        QVERIFY(xml.contains("showLeaderLines val=\"1\"") && xml.contains("c15:leaderLines") && xml.contains("123456"));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        const ChartDataLabels &back = r.plots[1].series[0].labels;
        QCOMPARE(back.leaderLines, 1);
        QVERIFY(back.leaderLine.set);
        QCOMPARE(back.leaderLine.color.name(), QStringLiteral("#123456"));
        QCOMPARE(back.leaderLine.width, 1.0);
        QCOMPARE(back.moved.value(1), QPointF(0.15, -0.2));
        QCOMPARE(writeChartPart(roundTripOf(writeChartPart(r))), writeChartPart(r));   // (a look the file gives is kept as written: see the next test)
        QVERIFY(chartIsFullyModeled(xml, nullptr));
        // off is kept as off; nothing said is not written
        QCOMPARE(roundTripLabels(linesWithAMovedLabel(0)).leaderLines, 0);
        const QByteArray plain = writeChartPart(comboChart());
        QVERIFY(!plain.contains("eaderLines"));
        // a pie says its lines are on, as it always did, with no look unless it has one
        Chart pie = blankChart(defaultTheme());
        ChartPlot plot;
        plot.type = ChartType::Pie;
        plot.series << seriesOf(QStringLiteral("Share"), QString(), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), {"A", "B", "C"}, {50, 30, 20}, QColor("#4472C4"));
        plot.series[0].labels.value = true;
        pie.plots << plot;
        QByteArray pieXml = writeChartPart(pie);
        QVERIFY(pieXml.contains("<c:showLeaderLines val=\"1\"/>") && !pieXml.contains("<c:leaderLines"));
        pie.plots[0].series[0].labels.leaderLines = 0;
        pie.plots[0].series[0].labels.leaderLine.set = true;
        pie.plots[0].series[0].labels.leaderLine.color = QColor("#123456");
        pieXml = writeChartPart(pie);
        QVERIFY(pieXml.contains("<c:showLeaderLines val=\"0\"/>") && pieXml.contains("<c:leaderLines"));
        Chart pieBack;
        QVERIFY2(readChart(pieXml, defaultTheme(), ColorMap(), &pieBack, &err), qPrintable(err));
        QCOMPARE(pieBack.plots[0].series[0].labels.leaderLines, 0);
        QCOMPARE(pieBack.plots[0].series[0].labels.leaderLine.color.name(), QStringLiteral("#123456"));
    }

    static ChartDataLabels roundTripLabels(const Chart &c)
    {
        Chart r;
        QString err;
        if (!readChart(writeChartPart(c), defaultTheme(), ColorMap(), &r, &err)) qFatal("%s", qPrintable(err));
        return r.plots[1].series[0].labels;
    }

    // A file with junk label positions (huge, infinite, not a number, far past the chart) draws no runaway line: the labels stay on the chart.
    void hostileLabelPositionsDrawNoRunawayLine()
    {
        const QSizeF size(480, 288);
        const QByteArray xml = writeChartPart(linesWithAMovedLabel(1));
        const QByteArray good = movedLabel(1, "0.15", "-0.2");
        // the writer wrote the label as the model kept it
        QVERIFY2(xml.contains("<c:x val=\"0.15\"/>"), "the label is where the test looks for it");
        for (const QByteArray &junk : {QByteArray("1e308"), QByteArray("NaN"), QByteArray("inf"), QByteArray("-9999999"), QByteArray("1e999"), QByteArray("abc")}) {
            QByteArray bad = xml;
            bad.replace("<c:x val=\"0.15\"/>", "<c:x val=\"" + junk + "\"/>");
            bad.replace("<c:y val=\"-0.2\"/>", "<c:y val=\"" + junk + "\"/>");
            Chart r;
            QString err;
            QVERIFY2(readChart(bad, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
            const QByteArray svg = chartSvg(r, size);
            QVERIFY2(!svg.toLower().contains("nan") && !svg.toLower().contains("inf"), junk.constData());
            for (const QRectF &line : leaderStrokes(svg)) {
                QVERIFY2(line.left() >= 0 && line.top() >= 0 && line.right() <= size.width() && line.bottom() <= size.height(), junk.constData());
            }
        }
        // many labels moved: still at most one line for each label drawn, and the picture is made in bounded work
        Chart many = linesWithAMovedLabel(1);
        ChartSeries &s = many.plots[1].series[0];
        s.values.clear();
        s.categories.clear();
        for (int i = 0; i < 3000; ++i) {
            s.values << i % 50;
            s.categories << QString::number(i);
            s.labels.moved.insert(i, QPointF(0.1, 0.1));
        }
        QVERIFY(leaderStrokes(chartSvg(many, size)).size() <= 500);
    }

    // ---- one data point formatted alone (c:dPt): its border, marker, pull-out, and no fill are read, drawn, and written back.
    static Chart onePlot(ChartType type, int points, bool bubbles = false)
    {
        Chart c = blankChart(defaultTheme());
        ChartPlot plot;
        plot.type = type;
        plot.bubbles = bubbles;
        plot.axisIds[0] = 111;
        plot.axisIds[1] = 222;
        QStringList cats;
        QVector<double> values;
        for (int i = 0; i < points; ++i) {
            cats << QString::number(i);
            values << 10 + 7 * i;
        }
        ChartSeries s = seriesOf(QStringLiteral("S"), QString(), QString(), QString(), cats, values, QColor("#4472C4"));
        if (type == ChartType::Scatter) {
            for (int i = 0; i < points; ++i) s.xValues << 1 + i;
            if (bubbles)
                for (int i = 0; i < points; ++i) s.sizes << 3 + i;
        }
        plot.series << s;
        c.plots << plot;
        if (type != ChartType::Pie) {
            ChartAxis cat, val;
            cat.kind = type == ChartType::Scatter ? ChartAxis::Value : ChartAxis::Category;
            cat.id = 111;
            cat.crossId = 222;
            val.kind = ChartAxis::Value;
            val.id = 222;
            val.crossId = 111;
            val.position = QStringLiteral("l");
            c.axes << cat << val;
        }
        return c;
    }

    static ChartPointLook lookWithLine(const QString &color)
    {
        ChartPointLook look;
        look.line.set = true;
        look.line.color = QColor(color);
        look.line.width = 3;
        return look;
    }

    void aPointsOwnLookIsKeptByThePart()
    {
        Chart pie = onePlot(ChartType::Pie, 4);
        ChartPointLook slice = lookWithLine(QStringLiteral("#123456"));
        slice.hasExplosion = true;
        slice.explosion = 25;
        pie.plots[0].series[0].pointLooks.insert(2, slice);
        pie.plots[0].series[0].pointColors.insert(2, QColor("#ABCDEF"));
        Chart line = onePlot(ChartType::Line, 4);
        ChartPointLook mark;
        mark.hasMarker = true;
        mark.marker.symbol = ChartMarker::Square;
        mark.marker.size = 9;
        line.plots[0].series[0].pointLooks.insert(1, mark);
        Chart bars = onePlot(ChartType::Bar, 4);
        ChartPointLook hollow = lookWithLine(QStringLiteral("#00AA00"));
        hollow.noFill = true;
        bars.plots[0].series[0].pointLooks.insert(3, hollow);
        for (const Chart &c : {pie, line, bars}) {
            const QByteArray xml = writeChartPart(c);
            const Chart r = roundTripOf(xml);
            const ChartSeries &was = c.plots[0].series[0], &now = r.plots[0].series[0];
            QCOMPARE(now.pointLooks.size(), 1);
            QVERIFY(now.pointLooks == was.pointLooks);
            QCOMPARE(now.pointColors, was.pointColors);
            QCOMPARE(writeChartPart(r), xml);   // (read and written again: the same bytes)
        }
        // a point the program does not change is written as the file wrote it, whatever else its element says
        QByteArray xml = writeChartPart(pie);
        const int at = xml.indexOf("<c:dPt>");
        QVERIFY(at >= 0);
        QByteArray marked = xml;
        marked.insert(xml.indexOf("</c:dPt>", at), "<c:extLst><c:ext uri=\"{00000000-0000-0000-0000-000000000001}\"/></c:extLst>");
        Chart r = roundTripOf(marked);
        QByteArray back = writeChartPart(r);
        QVERIFY(back.contains("{00000000-0000-0000-0000-000000000001}"));
        // and one the program changes keeps what the model has no place for, and has the change
        r.plots[0].series[0].pointLooks[2].explosion = 40;
        back = writeChartPart(r);
        QVERIFY(back.contains("{00000000-0000-0000-0000-000000000001}"));
        QVERIFY(back.contains("<c:explosion val=\"40\"/>"));
        QVERIFY(!back.contains("<c:explosion val=\"25\"/>"));
    }

    // The c:dPt elements of a part, as written.
    static QList<QByteArray> pointsOf(const QByteArray &xml)
    {
        QList<QByteArray> out;
        for (int at = int(xml.indexOf("<c:dPt")); at >= 0; at = int(xml.indexOf("<c:dPt", at + 1))) out << xml.mid(at, int(xml.indexOf("</c:dPt>", at)) + 8 - at);
        return out;
    }

    // A chart part of a few bars with the given c:dPt elements in the first series.
    static QByteArray partWithPoints(const QByteArray &points, ChartType type = ChartType::Bar)
    {
        QByteArray xml = writeChartPart(onePlot(type, 3));
        const int at = int(xml.indexOf("<c:cat>"));
        Q_ASSERT(at >= 0);
        return xml.insert(at, points);
    }

    // A point the file gave a gradient, a line with a dash, a transparency, and a round cap, effects, flags, and an extension.
    static QByteArray richPoint(int idx)
    {
        return "<c:dPt><c:idx val=\"" + QByteArray::number(idx) + "\"/><c:invertIfNegative val=\"1\"/><c:bubble3D val=\"1\"/><c:spPr><a:gradFill><a:gsLst><a:gs pos=\"0\"><a:srgbClr val=\"FF0000\"/></a:gs>"
               "<a:gs pos=\"100000\"><a:srgbClr val=\"0000AA\"/></a:gs></a:gsLst></a:gradFill><a:ln w=\"12700\" cap=\"rnd\"><a:solidFill><a:srgbClr val=\"00FF00\"><a:alpha val=\"50000\"/></a:srgbClr></a:solidFill>"
               "<a:prstDash val=\"dash\"/><a:round/></a:ln><a:effectLst><a:outerShdw blurRad=\"40000\"/></a:effectLst></c:spPr>"
               "<c:extLst><c:ext uri=\"{00000000-0000-0000-0000-000000000002}\"/></c:extLst></c:dPt>";
    }

    // A changed point is the file's own markup with only the change put in: the fill it did not change, its effects, flags, extension, and what its line says besides the color or width stay.
    void aChangedPointKeepsWhatTheModelHasNoPlaceFor()
    {
        const QByteArray xml = partWithPoints(richPoint(1));
        Chart r = roundTripOf(xml);
        QVERIFY(pointsOf(writeChartPart(r)).value(0).contains("<a:gradFill>"));   // (untouched: as the file wrote it)
        // the border color
        r.plots[0].series[0].pointLooks[1].line.color = QColor("#0000FF");
        QByteArray dpt = pointsOf(writeChartPart(r)).value(0);
        QVERIFY(dpt.contains("0000FF"));
        QVERIFY(!dpt.contains("00FF00"));
        for (const char *kept : {"<a:gradFill>", "<a:outerShdw", "<c:invertIfNegative val=\"1\"/>", "<c:bubble3D val=\"1\"/>", "{00000000-0000-0000-0000-000000000002}", "<a:prstDash val=\"dash\"/>", "<a:alpha val=\"50000\"/>",
                                 "cap=\"rnd\"", "<a:round/>", "w=\"12700\""})
            QVERIFY2(dpt.contains(kept), kept);
        // in the schema's order
        QVERIFY(dpt.indexOf("<c:idx") < dpt.indexOf("<c:invertIfNegative") && dpt.indexOf("<c:invertIfNegative") < dpt.indexOf("<c:bubble3D") && dpt.indexOf("<c:bubble3D") < dpt.indexOf("<c:spPr"));
        QVERIFY(dpt.indexOf("<a:gradFill>") < dpt.indexOf("<a:ln") && dpt.indexOf("<a:ln") < dpt.indexOf("<a:effectLst>") && dpt.indexOf("<a:effectLst>") < dpt.indexOf("<c:extLst>"));
        QVERIFY(dpt.indexOf("<a:solidFill>", dpt.indexOf("<a:ln")) < dpt.indexOf("<a:prstDash") && dpt.indexOf("<a:prstDash") < dpt.indexOf("<a:round/>"));
        // the width, and the dash
        r.plots[0].series[0].pointLooks[1].line.width = 4;
        dpt = pointsOf(writeChartPart(r)).value(0);
        QVERIFY(dpt.contains("w=\"50800\"") && dpt.contains("<a:alpha val=\"50000\"/>") && dpt.contains("<a:gradFill>"));
        r.plots[0].series[0].pointLooks[1].line.dash = QStringLiteral("sysDot");
        dpt = pointsOf(writeChartPart(r)).value(0);
        QVERIFY(dpt.contains("<a:prstDash val=\"sysDot\"/>") && !dpt.contains("\"dash\"") && dpt.contains("cap=\"rnd\""));
        // a new fill replaces the gradient and nothing else; the border of the point is no border
        r.plots[0].series[0].pointColors.insert(1, QColor("#123456"));
        dpt = pointsOf(writeChartPart(r)).value(0);
        QVERIFY(dpt.contains("123456") && !dpt.contains("<a:gradFill>") && dpt.contains("<a:outerShdw") && dpt.contains("<c:invertIfNegative val=\"1\"/>"));
        QVERIFY(dpt.indexOf("123456") < dpt.indexOf("<a:ln"));
        r.plots[0].series[0].pointLooks[1].line.none = true;
        dpt = pointsOf(writeChartPart(r)).value(0);
        QVERIFY(dpt.contains("<a:noFill/>") && dpt.contains("<a:outerShdw"));
        // and what is written reads as what was chosen
        const Chart back = roundTripOf(writeChartPart(r));
        QCOMPARE(back.plots[0].series[0].pointColors.value(1).name(), QStringLiteral("#123456"));
        QVERIFY(back.plots[0].series[0].pointLooks.value(1).line.none);
    }

    // A marker and a pull-out put into a point the file wrote are put in their place, and the rest of the point is kept.
    void aChangedMarkerIsPutIntoThePointsOwnMarkup()
    {
        const QByteArray xml = partWithPoints("<c:dPt><c:idx val=\"1\"/><c:marker><c:symbol val=\"circle\"/><c:size val=\"7\"/></c:marker><c:bubble3D val=\"1\"/><c:spPr><a:effectLst><a:glow rad=\"9\"/></a:effectLst></c:spPr></c:dPt>",
                                                ChartType::Line);
        Chart r = roundTripOf(xml);
        QVERIFY(r.plots[0].series[0].pointLooks.value(1).hasMarker);
        r.plots[0].series[0].pointLooks[1].marker.symbol = ChartMarker::Square;
        const QByteArray dpt = pointsOf(writeChartPart(r)).value(0);
        QVERIFY(dpt.contains("<c:symbol val=\"square\"/>") && !dpt.contains("\"circle\""));
        QVERIFY(dpt.contains("<a:glow") && dpt.contains("<c:bubble3D val=\"1\"/>"));
        QVERIFY(dpt.indexOf("<c:marker>") < dpt.indexOf("<c:bubble3D") && dpt.indexOf("<c:bubble3D") < dpt.indexOf("<c:spPr>"));
    }

    // A chart that spends the bytes a part may keep: the points whose markup did not fit are written from the model, and no point loses its color.
    void aPointWhoseMarkupDidNotFitIsStillWritten()
    {
        QByteArray points;
        for (int i = 0; i < 300; ++i)
            points += "<c:dPt><c:idx val=\"" + QByteArray::number(i) + "\"/><c:spPr><a:solidFill><a:srgbClr val=\"00FF00\"/></a:solidFill><a:ln w=\"9525\"/></c:spPr><c:extLst><c:ext uri=\"{00000000-0000-0000-0000-000000000003}\"><junk>" +
                      QByteArray(1000, 'x') + "</junk></c:ext></c:extLst></c:dPt>";
        const Chart r = roundTripOf(partWithPoints(points));
        QCOMPARE(r.plots[0].series[0].pointColors.size(), 300);
        QVERIFY(r.pointsLeftOut);   // (the extensions that did not fit are said to be left out)
        const Chart back = roundTripOf(writeChartPart(r));   // (an untouched save)
        QCOMPARE(back.plots[0].series[0].pointColors.size(), 300);
        QCOMPARE(back.plots[0].series[0].pointColors.value(299).name(), QStringLiteral("#00ff00"));
    }

    // A place number too large for a place is no place: it does not turn into another one.
    void aPlaceNumberTooLargeForAPlaceIsSkipped()
    {
        const QByteArray xml = partWithPoints("<c:dPt><c:idx val=\"5\"/><c:spPr><a:solidFill><a:srgbClr val=\"00FF00\"/></a:solidFill></c:spPr></c:dPt>"
                                              "<c:dPt><c:idx val=\"4294967301\"/><c:spPr><a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill></c:spPr></c:dPt>");
        const Chart read = roundTripOf(xml);   // (held by name: a reference into a temporary is gone at once)
        const ChartSeries &s = read.plots[0].series[0];
        QCOMPARE(s.pointColors.size(), 1);
        QCOMPARE(s.pointColors.value(5).name(), QStringLiteral("#00ff00"));
        QVERIFY(s.farPoints.isEmpty());
    }

    // A flag a point has turned on says something, and is written back as it was read.
    void aPlainPointKeepsItsFlagsTurnedOn()
    {
        const QByteArray xml = partWithPoints("<c:dPt><c:idx val=\"1\"/><c:invertIfNegative val=\"1\"/><c:bubble3D val=\"1\"/><c:spPr><a:solidFill><a:srgbClr val=\"00FF00\"/></a:solidFill></c:spPr></c:dPt>");
        const QByteArray back = writeChartPart(roundTripOf(xml));
        const QByteArray dpt = pointsOf(back).value(0);
        QVERIFY(dpt.contains("<c:invertIfNegative val=\"1\"/>") && dpt.contains("<c:bubble3D val=\"1\"/>") && dpt.contains("00FF00"));
    }

    // A point the file names twice: the last is what is drawn, and both are written back.
    void aPointNamedTwiceIsWrittenBackTwice()
    {
        const QByteArray xml = partWithPoints(richPoint(2) + "<c:dPt><c:idx val=\"2\"/><c:spPr><a:solidFill><a:srgbClr val=\"ABCDEF\"/></a:solidFill></c:spPr></c:dPt>");
        const Chart r = roundTripOf(xml);
        QCOMPARE(r.plots[0].series[0].pointColors.value(2).name(), QStringLiteral("#abcdef"));
        const QList<QByteArray> points = pointsOf(writeChartPart(r));
        QCOMPARE(points.size(), 2);
        QVERIFY(points[0].contains("<a:gradFill>") && points[0].contains("<a:outerShdw"));
        QVERIFY(points[1].contains("ABCDEF"));
    }

    // Places past the limit are kept as the file wrote them and written back; what the bytes a part may keep cannot hold is said to be left out.
    void pointsPastTheLimitAreKeptOrSaid()
    {
        const Chart r = roundTripOf(partWithPoints(richPoint(20000) + richPoint(10001)));
        QVERIFY(!r.pointsLeftOut);
        QCOMPARE(r.plots[0].series[0].farPoints.size(), 2);
        const QList<QByteArray> points = pointsOf(writeChartPart(r));
        QCOMPARE(points.size(), 2);
        QVERIFY(points[0].contains("<c:idx val=\"10001\"/>") && points[1].contains("<c:idx val=\"20000\"/>") && points[1].contains("<a:outerShdw"));
        QByteArray many;
        for (int i = 0; i < 600; ++i) many += richPoint(20000 + i) + QByteArray(800, ' ');
        QVERIFY(roundTripOf(partWithPoints(many)).pointsLeftOut);
    }

    // Own markers are part of the markers a picture may have: a file with thousands of them makes a picture of the size the limit gives.
    void ownMarkersAreCountedInTheMarkerLimit()
    {
        Chart c = onePlot(ChartType::Line, 300);
        ChartPointLook mark;
        mark.hasMarker = true;
        mark.marker.symbol = ChartMarker::Square;
        mark.marker.size = 7;
        mark.marker.fill = QColor("#00ffee");
        for (int i = 0; i < 300; ++i) c.plots[0].series[0].pointLooks.insert(i, mark);
        const QByteArray svg = chartSvgTuned(c, QSizeF(480, 288), -1, -1, 20).toLower();
        const int drawn = int(svg.count("#00ffee")) + int(svg.count("rgb(0,255,238)"));
        QVERIFY2(drawn > 0 && drawn <= 60, qPrintable(QString::number(drawn)));
    }

    // ---- what a picture holds, by what it is filled with: the group the drawing puts each shape in, and the numbers of its path.
    static QByteArray groupWithFill(const QByteArray &svg, const QByteArray &fill, int nth = 0)
    {
        const QByteArray open = "<g fill=\"" + fill + "\"";
        int at = -1;
        for (int i = 0; i <= nth; ++i) at = int(svg.indexOf(open, at + 1));
        if (at < 0) return QByteArray();
        return svg.mid(at, int(svg.indexOf("</g>", at)) - at);
    }
    static QVector<double> pathNumbers(const QByteArray &group)
    {
        const int at = int(group.indexOf(" d=\""));
        QVector<double> out;
        if (at < 0) return out;
        QByteArray d = group.mid(at + 4, int(group.indexOf('"', at + 4)) - at - 4);
        for (const QByteArray &part : d.replace(',', ' ').simplified().split(' ')) {
            bool ok = false;
            const double v = QString::fromLatin1(part).remove(QRegularExpression(QStringLiteral("[A-Za-z]"))).toDouble(&ok);
            if (ok) out << v;
        }
        return out;
    }
    static double reachOf(const QVector<double> &n, const QPointF &from)
    {
        double far = 0;
        for (int i = 0; i + 1 < n.size(); i += 2) far = std::max(far, std::hypot(n[i] - from.x(), n[i + 1] - from.y()));
        return far;
    }

    // A slice pulled out by its own amount moves away from the middle by that part of the radius along its middle line, does what the series' pull-out does, and makes the whole pie smaller the same way.
    void aSlicesOwnPullOutMovesItOutwardAndShrinksTheRing()
    {
        const QSizeF size(480, 288);
        for (const ChartType type : {ChartType::Pie, ChartType::Doughnut}) {
            Chart plain = onePlot(type, 3);
            plain.plots[0].series[0].pointColors.insert(1, QColor("#ff8800"));
            plain.plots[0].series[0].pointColors.insert(0, QColor("#0000aa"));
            Chart own = plain, series = plain;
            ChartPointLook pull;
            pull.hasExplosion = true;
            pull.explosion = 30;
            own.plots[0].series[0].pointLooks.insert(1, pull);
            series.plots[0].series[0].explosion = 30;
            const QByteArray a = chartSvg(plain, size), b = chartSvg(own, size), c = chartSvg(series, size);
            const QVector<double> flat = pathNumbers(groupWithFill(a, "#ff8800")), pulled = pathNumbers(groupWithFill(b, "#ff8800")), bySeries = pathNumbers(groupWithFill(c, "#ff8800"));
            QVERIFY(flat.size() > 6 && pulled.size() == flat.size());
            // (the middle of the pie: the first point of the slice that is not pulled is on its rim or inner rim; the pie's middle is the chart's middle)
            const QPointF middle = type == ChartType::Pie ? QPointF(flat[0], flat[1]) : QPointF(240, 144);
            const double r0 = reachOf(pathNumbers(groupWithFill(a, "#0000aa")), middle), r1 = reachOf(pathNumbers(groupWithFill(b, "#0000aa")), middle);
            QVERIFY2(r1 < r0 - 1, qPrintable(QStringLiteral("the ring shrinks: %1 to %2").arg(r0).arg(r1)));
            // (the same as the series' own pull-out, for the slice that is pulled, and the slices that are not pulled are the same size)
            QCOMPARE(pulled.size(), bySeries.size());
            for (int i = 0; i < pulled.size(); ++i) QVERIFY2(std::fabs(pulled[i] - bySeries[i]) < 0.01, qPrintable(QStringLiteral("number %1").arg(i)));
            if (type == ChartType::Pie) {
                // (its tip moved 30 percent of the radius, away from the middle, along the line through the slice's middle)
                const double radius = std::hypot(pulled[2] - pulled[0], pulled[3] - pulled[1]);
                QVERIFY2(std::fabs(std::hypot(pulled[0] - 240, pulled[1] - 144) - 0.3 * radius) < 0.05, qPrintable(QString::number(radius)));
                QVERIFY(radius < std::hypot(flat[2] - flat[0], flat[3] - flat[1]) - 1);   // (the ring is smaller than without the pull-out)
                QCOMPARE(QPointF(flat[0], flat[1]), QPointF(240, 144));
            } else {
                QVERIFY(flat != pulled);
            }
        }
    }

    // A column or bar with a border of its own and one with no fill: the border is its color and width, and no fill leaves the shape without one (the others keep theirs).
    void aColumnsOwnBorderAndNoFillAreDrawn()
    {
        const QSizeF size(480, 288);
        for (const bool horizontal : {false, true}) {
            Chart plain = onePlot(ChartType::Bar, 4);
            plain.plots[0].horizontal = horizontal;
            plain.plots[0].series[0].color = QColor("#4472C4");
            const QByteArray a = chartSvg(plain, size);
            const int bars = int(a.count("<g fill=\"#4472c4\""));
            QVERIFY(bars >= 4);
            Chart own = plain;
            ChartPointLook border = lookWithLine(QStringLiteral("#ff00ff"));
            own.plots[0].series[0].pointLooks.insert(1, border);
            own.plots[0].series[0].pointColors.insert(1, QColor("#ff8800"));
            ChartPointLook hollow = lookWithLine(QStringLiteral("#00aa00"));
            hollow.noFill = true;
            own.plots[0].series[0].pointLooks.insert(2, hollow);
            const QByteArray b = chartSvg(own, size);
            const QByteArray framed = groupWithFill(b, "#ff8800");
            QVERIFY(framed.contains("stroke=\"#ff00ff\""));
            QVERIFY(framed.contains("stroke-width=\"3\"") || framed.contains("stroke-width=\"4\""));
            // (two bars now have a look of their own: the fill of one is not the series', the other has none)
            QCOMPARE(int(b.count("<g fill=\"#4472c4\"")), bars - 2);
            const int hollowAt = int(b.indexOf("stroke=\"#00aa00\""));
            QVERIFY(hollowAt > 0);
            QVERIFY(b.mid(std::max(0, hollowAt - 200), 200).contains("fill=\"none\""));
            // (the bar the same size as before: only its look changed)
            QCOMPARE(pathNumbers(groupWithFill(b, "#ff8800")).size(), pathNumbers(groupWithFill(a, "#4472c4", 1)).size());
        }
    }

    // The marker of one point of a line, scatter, or radar is a square of its own size and fill; the other points keep the series' marker.
    void aPointsOwnMarkerIsDrawnAtItsSizeAndFill()
    {
        const QSizeF size(480, 288);
        for (const ChartType type : {ChartType::Line, ChartType::Scatter}) {
            Chart c = onePlot(type, 5);
            const QByteArray plain = chartSvg(c, size);
            QVERIFY(!plain.toLower().contains("#00ffee"));
            ChartPointLook mark;
            mark.hasMarker = true;
            mark.marker.symbol = ChartMarker::Square;
            mark.marker.size = 12;
            mark.marker.fill = QColor("#00ffee");
            c.plots[0].series[0].pointLooks.insert(2, mark);
            const QByteArray svg = chartSvg(c, size);
            QCOMPARE(int(svg.toLower().count("<g fill=\"#00ffee\"")), 1);
            const QByteArray group = groupWithFill(svg.toLower(), "#00ffee");
            auto attribute = [&](const char *name) {
                const int at = int(group.indexOf(QByteArray(" ") + name + "=\""));
                return at < 0 ? -1.0 : group.mid(at + int(strlen(name)) + 3, 8).split('"').value(0).toDouble();
            };
            QVERIFY2(group.contains("<rect") && std::fabs(attribute("width") - 12) < 0.01 && std::fabs(attribute("height") - 12) < 0.01, group.constData());
        }
    }

    // A bubble's own point color is drawn: the file format's data point element (the same one a column uses, and the bubble series may have it) gives the look of that one bubble. The color is read, drawn, and written back.
    void aBubblesOwnPointColorIsDrawn()
    {
        const QSizeF size(480, 288);
        Chart c = onePlot(ChartType::Scatter, 4, true);
        const QByteArray plain = chartSvg(c, size);
        c.plots[0].series[0].pointColors.insert(2, QColor("#ff8800"));
        const QByteArray written = writeChartPart(c);
        QVERIFY(written.contains("<c:dPt>") && written.contains("FF8800"));
        Chart back;
        QString err;
        QVERIFY2(readChart(written, defaultTheme(), ColorMap(), &back, &err), qPrintable(err));
        QCOMPARE(back.plots[0].series[0].pointColors.value(2).name(), QStringLiteral("#ff8800"));
        QVERIFY(!plain.toLower().contains("#ff8800"));
        QVERIFY(chartSvg(back, size).toLower().contains("#ff8800"));
    }

    void aPointsOwnLookIsDrawnInEveryKindOfChart()
    {
        const QSizeF size(480, 288);
        struct Case {
            ChartType type;
            bool bubbles;
            ChartPointLook look;
            QColor color;   // the point's fill
        };
        ChartPointLook border = lookWithLine(QStringLiteral("#ff00ff"));
        ChartPointLook marker;
        marker.hasMarker = true;
        marker.marker.symbol = ChartMarker::Square;
        marker.marker.size = 12;
        marker.marker.fill = QColor("#00ffff");
        ChartPointLook pull;
        pull.hasExplosion = true;
        pull.explosion = 30;
        const QVector<Case> cases = {{ChartType::Bar, false, border, QColor("#ff8800")}, {ChartType::Pie, false, border, QColor("#ff8800")}, {ChartType::Pie, false, pull, QColor()},
                                     {ChartType::Doughnut, false, border, QColor("#ff8800")}, {ChartType::Line, false, marker, QColor()}, {ChartType::Scatter, false, marker, QColor()},
                                     {ChartType::Scatter, true, border, QColor("#ff8800")}, {ChartType::Radar, false, marker, QColor()}};
        for (const Case &k : cases) {
            Chart c = onePlot(k.type, 5, k.bubbles);
            const QByteArray plain = chartSvg(c, size);
            c.plots[0].series[0].pointLooks.insert(2, k.look);
            if (k.color.isValid()) c.plots[0].series[0].pointColors.insert(2, k.color);
            const QByteArray svg = chartSvg(c, size);
            QVERIFY2(svg != plain, qPrintable(QStringLiteral("type %1").arg(int(k.type))));
            const QByteArray lower = svg.toLower();
            if (k.look.line.set) QVERIFY2(lower.contains("#ff00ff") || lower.contains("rgb(255,0,255)"), qPrintable(QStringLiteral("line, type %1").arg(int(k.type))));
            if (k.look.hasMarker) QVERIFY2(lower.contains("#00ffff") || lower.contains("rgb(0,255,255)"), qPrintable(QStringLiteral("marker, type %1").arg(int(k.type))));
            QVERIFY(!lower.contains("nan"));
        }
        // a point past the data draws nothing and breaks nothing
        Chart c = onePlot(ChartType::Bar, 3);
        const QByteArray plain = chartSvg(c, size);
        c.plots[0].series[0].pointLooks.insert(9000, border);
        QCOMPARE(chartSvg(c, size), plain);
    }

    // A file with thousands of point elements, indexes past the data, and a point named twice: at most the limit is kept, the last says for a repeated one, and the chart is still drawn.
    void hostilePointElementsAreBounded()
    {
        const QByteArray good = writeChartPart(onePlot(ChartType::Bar, 3));
        QByteArray points;
        for (int i = 0; i < 30000; ++i)
            points += "<c:dPt><c:idx val=\"" + QByteArray::number(i) + "\"/><c:invertIfNegative val=\"0\"/><c:bubble3D val=\"0\"/><c:spPr><a:ln w=\"12700\"><a:solidFill><a:srgbClr val=\"00FF00\"/></a:solidFill></a:ln></c:spPr></c:dPt>";
        // the same point twice: the last one's line color says
        points += "<c:dPt><c:idx val=\"1\"/><c:spPr><a:ln w=\"12700\"><a:solidFill><a:srgbClr val=\"0000FF\"/></a:solidFill></a:ln></c:spPr></c:dPt>";
        QByteArray xml = good;
        const int at = xml.indexOf("<c:cat>");
        QVERIFY(at >= 0);
        xml.insert(at, points);
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        const ChartSeries &s = r.plots[0].series[0];
        QCOMPARE(s.pointLooks.size(), 10000);   // (the limit is kMaxPoints; a place past it is kept as it was, and said to be left out when the kept bytes are spent)
        QVERIFY(r.pointsLeftOut);
        QVERIFY(s.farPoints.size() <= 10000);
        QCOMPARE(s.pointLooks.value(1).line.color.name(), QStringLiteral("#0000ff"));
        QVERIFY(s.pointLooks.contains(0));
        QVERIFY(!s.pointLooks.contains(10001));
        const QByteArray svg = chartSvg(r, QSizeF(480, 288));
        QVERIFY(!svg.isEmpty());
        QVERIFY(writeChartPart(r).size() < 20 * 1000 * 1000);
    }

    // What another program writes that says nothing is no loss (Dec 5, a document saved by another program: an empty effect list in the shape properties of the data labels made Edit Data fall back to the
    // grid of numbers): an empty effect list, the end of a paragraph with no properties, the turn that stands for "as the chart sees fit", and a flat line end. What says something stays one.
    // Each is also read and written again: it is dropped by the writer (the model has no place for it) or kept as it was (the series' own effect list), and the part written is still fully modeled.
    void anElementThatIsEmptyAndSaysNothingIsNoLoss()
    {
        Chart c = comboChart();
        c.plots[0].series[0].labels.value = true;
        // (a line with no end of its own, for the case of the flat line end: the gridlines', given a look of their own)
        axisOf(c, 222)->gridline.set = true;
        axisOf(c, 222)->gridline.color = QColor(0x80, 0x80, 0x80);
        axisOf(c, 222)->gridline.width = 0.75;
        const QByteArray plain = writeChartPart(c);
        QVERIFY(chartIsFullyModeled(plain, nullptr));
        QVERIFY(plain.contains("<a:ln w=") && plain.contains("<a:bodyPr/>") && plain.contains("</a:p>"));
        auto put = [&](const QByteArray &from, const QByteArray &to, int after = 0) {
            QByteArray out = plain;
            int at = out.indexOf(from, after);
            // (a line that has an end of its own already is not the one: a line end is said once)
            while (from == "<a:ln w=" && at >= 0 && out.mid(at, int(out.indexOf('>', at)) - at).contains("cap=")) at = int(out.indexOf(from, at + 1));
            Q_ASSERT(at >= 0);
            return out.replace(at, from.size(), to);
        };
        const int ser = int(plain.indexOf("<c:ser>"));
        const int seriesShape = int(plain.indexOf("</c:spPr>", ser));
        QVERIFY(ser >= 0 && seriesShape > ser);
        struct Case {
            const char *what;
            QByteArray xml;
            bool kept;   // the empty element is in the part written again
            QByteArray element;
        };
        const QVector<Case> cases{
            {"an empty effect list in the labels' shape properties", put("<c:dLbls>", "<c:dLbls><c:spPr><a:noFill/><a:ln><a:noFill/></a:ln><a:effectLst/></c:spPr>"), false, "<a:effectLst/>"},
            {"an empty effect list in a series' shape properties", put("</c:spPr>", "<a:effectLst/></c:spPr>", ser), true, "<a:effectLst/>"},
            {"the end of a paragraph with no properties", put("</a:p>", "<a:endParaRPr/></a:p>"), false, "<a:endParaRPr/>"},
            {"the turn that means as the chart sees fit", put("<a:bodyPr/>", "<a:bodyPr rot=\"-60000000\" vert=\"horz\"/>"), false, "-60000000"},
            {"a flat line end", put("<a:ln w=", "<a:ln cap=\"flat\" w="), false, "cap=\"flat\""},
        };
        for (const Case &k : cases) {
            QString why;
            QVERIFY2(chartLosses(k.xml, false).isEmpty(), qPrintable(QLatin1String(k.what) + QLatin1String(": ") + chartLosses(k.xml, false).join(QLatin1Char('|'))));
            QVERIFY2(chartIsFullyModeled(k.xml, &why), qPrintable(QLatin1String(k.what) + QLatin1String(": ") + why));
            Chart r;
            QString err;
            QVERIFY2(readChart(k.xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
            const QByteArray again = writeChartPart(r);
            QVERIFY2(chartIsFullyModeled(again, nullptr), k.what);
            QVERIFY2(again.contains(k.element) == k.kept, k.what);
            QCOMPARE(again.contains("<a:effectLst/>"), k.kept && k.element == "<a:effectLst/>");
            QCOMPARE(r.plots[0].series[0].values, (QVector<double>{10, 20, 30}));
        }
        // an effect list with an effect in it, and an end of a paragraph that has a size, are not nothing
        const QByteArray shadow = put("<c:dLbls>", "<c:dLbls><c:spPr><a:effectLst><a:outerShdw blurRad=\"50800\"/></a:effectLst></c:spPr>");
        QString why;
        QVERIFY(!chartIsFullyModeled(shadow, &why));
        QCOMPARE(why, QStringLiteral("effectLst"));
        const QByteArray sized = put("</a:p>", "<a:endParaRPr sz=\"2000\"/></a:p>");
        QVERIFY(!chartIsFullyModeled(sized, &why));
        QVERIFY2(why.startsWith(QStringLiteral("endParaRPr")), qPrintable(why));
        // a turn that is a real one is the model's (kept), so it is no loss either, and it is written back
        const QByteArray turned = put("<a:bodyPr/>", "<a:bodyPr rot=\"-2700000\" vert=\"horz\"/>");
        QVERIFY(chartIsFullyModeled(turned, nullptr));
    }

    // Display units of a value axis (c:dispUnits): written after the axis' units, read back, and the labels drawn divided by the unit.
    void displayUnitsAreKeptAndDrawn()
    {
        Chart c = comboChart();
        axisOf(c, 222)->dispUnit = QStringLiteral("thousands");
        axisOf(c, 222)->majorUnit = 10;
        QCOMPARE(axisOf(c, 222)->dispUnitFactor(), 1000.0);
        const QByteArray xml = writeChartPart(c);
        QDomDocument doc;
        QVERIFY(doc.setContent(xml, QDomDocument::ParseOption::UseNamespaceProcessing));
        const QDomNodeList units = doc.elementsByTagNameNS(QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/chart"), QStringLiteral("dispUnits"));
        QCOMPARE(units.size(), 1);
        QCOMPARE(units.at(0).toElement().firstChildElement().localName(), QStringLiteral("builtInUnit"));
        QCOMPARE(units.at(0).toElement().firstChildElement().attribute(QStringLiteral("val")), QStringLiteral("thousands"));
        QCOMPARE(units.at(0).previousSiblingElement().localName(), QStringLiteral("majorUnit"));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QCOMPARE(r.axis(222)->dispUnit, QStringLiteral("thousands"));
        QCOMPARE(writeChartPart(r), xml);
        QVERIFY(chartIsFullyModeled(xml, nullptr));
        // a custom unit
        Chart d = comboChart();
        axisOf(d, 222)->dispUnit = QStringLiteral("custom");
        axisOf(d, 222)->dispUnitCustom = 250;
        Chart back;
        QVERIFY(readChart(writeChartPart(d), defaultTheme(), ColorMap(), &back, &err));
        QCOMPARE(back.axis(222)->dispUnitFactor(), 250.0);
        // the labels: 10, 20, 30 ... thousands of a thousand are 0.01 ... so divide the values 10000s
        Chart big = comboChart();
        for (ChartSeries &s : big.plots[0].series)
            for (double &v : s.values) v *= 1000;
        axisOf(big, 222)->autoMax = true;
        const QByteArray plain = chartSvg(big, QSizeF(480, 288));
        axisOf(big, 222)->dispUnit = QStringLiteral("thousands");
        const QByteArray divided = chartSvg(big, QSizeF(480, 288));
        QVERIFY(plain.contains("30000") || plain.contains("30,000"));
        QVERIFY(!divided.contains("30000") && !divided.contains("30,000"));
    }

    // Drop lines, high-low lines, and up-down bars of a line plot: written in the schema's place (after the series, before the markers), read back, and drawn.
    void linesAndBarsBetweenSeriesAreKeptAndDrawn()
    {
        Chart c = comboChart();
        ChartPlot &line = c.plots[1];
        line.series << seriesOf(QStringLiteral("Low"), QString(), QString(), QString(), {"Q1", "Q2", "Q3"}, {20, 40, 60}, QColor("#A5A5A5"));
        const QByteArray plain = chartSvg(c, QSizeF(480, 288));
        line.dropLines = true;
        line.hiLowLines = true;
        line.hiLowLine.set = true;
        line.hiLowLine.color = QColor("#FF0000");
        line.upDownBars = true;
        line.upDownGap = 80;
        line.upBarFill = QColor("#00FF00");
        const QByteArray xml = writeChartPart(c);
        QDomDocument doc;
        QVERIFY(doc.setContent(xml, QDomDocument::ParseOption::UseNamespaceProcessing));
        const QString cns = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/chart");
        const QDomElement lineChart = doc.elementsByTagNameNS(cns, QStringLiteral("lineChart")).at(0).toElement();
        QStringList order;
        for (QDomElement e = lineChart.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
            if (e.localName() != QLatin1String("ser") && e.localName() != QLatin1String("axId")) order << e.localName();
        QCOMPARE(order, (QStringList{"grouping", "varyColors", "dropLines", "hiLowLines", "upDownBars", "marker"}));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        const ChartPlot &back = r.plots[1];
        QVERIFY(back.dropLines && back.hiLowLines && back.upDownBars);
        QCOMPARE(back.upDownGap, 80);
        QCOMPARE(back.hiLowLine.color.name(), QStringLiteral("#ff0000"));
        QCOMPARE(back.upBarFill.name(), QStringLiteral("#00ff00"));
        QVERIFY(!r.plots[0].dropLines);
        QCOMPARE(writeChartPart(r), xml);
        QVERIFY(chartIsFullyModeled(xml, nullptr));
        const QByteArray drawn = chartSvg(r, QSizeF(480, 288));
        QVERIFY(drawn != plain);
        QVERIFY(drawn.contains("#ff0000") || drawn.contains("#FF0000") || drawn.contains("rgb(255,0,0)"));
        QVERIFY(drawn.contains("#00ff00") || drawn.contains("#00FF00") || drawn.contains("rgb(0,255,0)"));
    }

    // How far error bars run for each kind, and that custom amounts, a single custom amount for all, a missing side, and blanks come out right.
    void errorBarAmountsFollowTheirKind()
    {
        const QVector<double> values{10, -20, 30, std::numeric_limits<double>::quiet_NaN()};
        QVector<double> up, down;
        ChartErrorBars b;
        b.valueType = QStringLiteral("fixedVal");
        b.value = 2.5;
        chartErrorBarAmounts(b, values, &up, &down);
        QCOMPARE(up, (QVector<double>{2.5, 2.5, 2.5, 0}));
        QCOMPARE(down, up);
        b.valueType = QStringLiteral("percentage");
        b.value = 10;
        chartErrorBarAmounts(b, values, &up, &down);
        QCOMPARE(up, (QVector<double>{1, 2, 3, 0}));
        b.valueType = QStringLiteral("stdDev");
        b.value = 1;
        chartErrorBarAmounts(b, values, &up, &down);
        QVERIFY(qAbs(up[0] - std::sqrt(((10 - 20.0 / 3) * (10 - 20.0 / 3) + (-20 - 20.0 / 3) * (-20 - 20.0 / 3) + (30 - 20.0 / 3) * (30 - 20.0 / 3)) / 2)) < 1e-9);
        b.valueType = QStringLiteral("stdErr");
        QVector<double> sd;
        chartErrorBarAmounts(b, values, &up, &down);
        b.valueType = QStringLiteral("stdDev");
        chartErrorBarAmounts(b, values, &sd, &down);
        QVERIFY(qAbs(up[1] * std::sqrt(3.0) - sd[1]) < 1e-9);
        b.valueType = QStringLiteral("cust");
        b.plus = QVector<double>{1, 2};
        b.minus = QVector<double>{5};
        chartErrorBarAmounts(b, values, &up, &down);
        QCOMPARE(up, (QVector<double>{1, 2, 0, 0}));
        QCOMPARE(down, (QVector<double>{5, 5, 5, 0}));
        b.barType = QStringLiteral("plus");
        chartErrorBarAmounts(b, values, &up, &down);
        QCOMPARE(down, (QVector<double>{0, 0, 0, 0}));
    }

    // Error bars of a series (c:errBars): written between the trendlines and the data in the schema's order, read back with their kind, ends, and look, and drawn.
    void errorBarsAreKeptAndDrawn()
    {
        Chart c = comboChart();
        const QByteArray plain = chartSvg(c, QSizeF(480, 288));
        ChartErrorBars b;
        b.valueType = QStringLiteral("percentage");
        b.value = 20;
        b.barType = QStringLiteral("plus");
        b.noEndCap = true;
        b.line.set = true;
        b.line.color = QColor("#FF0000");
        c.plots[0].series[0].errorBars << b;
        ChartErrorBars custom;
        custom.valueType = QStringLiteral("cust");
        custom.plusRef = QStringLiteral("Sheet1!$F$2:$F$4");
        custom.plus = QVector<double>{1, 2, 3};
        custom.minus = QVector<double>{3, 2, 1};
        c.plots[0].series[1].errorBars << custom;
        const QByteArray xml = writeChartPart(c);
        QDomDocument doc;
        QVERIFY(doc.setContent(xml, QDomDocument::ParseOption::UseNamespaceProcessing));
        const QDomNodeList bars = doc.elementsByTagNameNS(QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/chart"), QStringLiteral("errBars"));
        QCOMPARE(bars.size(), 2);
        QStringList order;
        for (QDomElement e = bars.at(0).toElement().firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) order << e.localName();
        QCOMPARE(order, (QStringList{"errBarType", "errValType", "noEndCap", "val", "spPr"}));
        QCOMPARE(bars.at(0).nextSiblingElement().localName(), QStringLiteral("cat"));
        order.clear();
        for (QDomElement e = bars.at(1).toElement().firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) order << e.localName();
        QCOMPARE(order, (QStringList{"errBarType", "errValType", "noEndCap", "plus", "minus"}));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        const ChartErrorBars first = r.plots[0].series[0].errorBars.value(0), second = r.plots[0].series[1].errorBars.value(0);
        QCOMPARE(first.valueType, QStringLiteral("percentage"));
        QCOMPARE(first.value, 20.0);
        QCOMPARE(first.barType, QStringLiteral("plus"));
        QVERIFY(first.noEndCap);
        QCOMPARE(first.line.color.name(), QStringLiteral("#ff0000"));
        QCOMPARE(second.valueType, QStringLiteral("cust"));
        QCOMPARE(second.plusRef, QStringLiteral("Sheet1!$F$2:$F$4"));
        QCOMPARE(second.plus, (QVector<double>{1, 2, 3}));
        QCOMPARE(second.minus, (QVector<double>{3, 2, 1}));
        QCOMPARE(writeChartPart(r), xml);
        QVERIFY(chartIsFullyModeled(xml, nullptr));
        const QByteArray drawn = chartSvg(r, QSizeF(480, 288));
        QVERIFY(drawn != plain);
        QVERIFY(drawn.contains("#ff0000") || drawn.contains("#FF0000") || drawn.contains("rgb(255,0,0)"));
    }

    // A pivot chart as another program writes it (pivotSource with its field-button options and a second extension of its own, and pivotFmts) can be edited: what the model does not hold is
    // written back as it was, an element of the options the file did not write is not made, and an extension in another namespace or under another identifier is not taken for the options.
    void aPivotChartOfAnotherProgramIsEditableAndKeptWhole()
    {
        Chart c = comboChart();
        c.pivotName = QStringLiteral("[Book1.xlsx]Sheet1!PivotTable1");
        c.pivotFmtId = 3;
        QByteArray xml = writeChartPart(c);
        const QByteArray ext =
            "<c:extLst>"
            "<c:ext uri=\"{781A3756-C4B2-4CAC-9D66-4F8BD8637D16}\" xmlns:c14=\"http://schemas.microsoft.com/office/drawing/2007/8/2/chart\">"
            "<c14:pivotOptions><c14:dropZoneFilter val=\"1\"/><c14:dropZoneData val=\"1\"/><c14:dropZonesVisible val=\"1\"/><c14:madeUpOption val=\"7\"/></c14:pivotOptions>"
            "<c14:madeUpSibling foo=\"bar\"/></c:ext>"
            "<c:ext uri=\"{E28EC0CA-F0BB-4C9C-879D-F8772B89E7AC}\" xmlns:c16=\"http://schemas.microsoft.com/office/drawing/2014/chart\">"
            "<c16:pivotOptions16><c16:showExpandCollapseFieldButtons val=\"1\"/></c16:pivotOptions16></c:ext>"
            "</c:extLst>";
        QVERIFY(xml.contains("</c:pivotSource>"));
        xml.replace("</c:pivotSource>", ext + "</c:pivotSource>");
        const QByteArray fmts = "<c:pivotFmts><c:pivotFmt><c:idx val=\"0\"/><c:spPr><a:solidFill><a:srgbClr val=\"123456\"/></a:solidFill></c:spPr><c:marker><c:symbol val=\"none\"/></c:marker></c:pivotFmt></c:pivotFmts>";
        xml.replace("<c:plotArea>", fmts + "<c:plotArea>");
        QString why;
        QVERIFY2(chartIsFullyModeled(xml, &why), qPrintable(why));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QVERIFY(r.pivotButtons.set && r.pivotButtons.filter && r.pivotButtons.data && r.pivotButtons.visible && !r.pivotButtons.categories && !r.pivotButtons.series);
        // an edit: the legend's buttons go on; the rest comes back as it was
        r.pivotButtons.series = true;
        const QByteArray out = writeChartPart(r);
        QVERIFY(out.contains("pivotOptions16") && out.contains("showExpandCollapseFieldButtons"));
        QVERIFY(out.contains("madeUpOption") && out.contains("madeUpSibling"));
        QVERIFY(out.contains("<c:pivotFmts>") && out.contains("123456"));
        QVERIFY(out.indexOf("<c:pivotFmts>") < out.indexOf("<c:plotArea>"));
        QVERIFY(!out.contains("dropZoneCategories"));                     // (the file did not say it, and it is off)
        QVERIFY(out.contains("c14:dropZoneSeries"));                      // (now on)
        QVERIFY(chartIsFullyModeled(out, &why));
        Chart again;
        QVERIFY2(readChart(out, defaultTheme(), ColorMap(), &again, &err), qPrintable(err));
        QCOMPARE(writeChartPart(again), out);
        // options in another namespace, or under another identifier, are not the field buttons
        QByteArray other = writeChartPart(c);
        other.replace("</c:pivotSource>", "<c:extLst><c:ext uri=\"{781A3756-C4B2-4CAC-9D66-4F8BD8637D16}\" xmlns:x=\"urn:other\"><x:pivotOptions><x:dropZoneFilter val=\"1\"/></x:pivotOptions></c:ext></c:extLst></c:pivotSource>");
        Chart o;
        QVERIFY2(readChart(other, defaultTheme(), ColorMap(), &o, &err), qPrintable(err));
        QVERIFY(!o.pivotButtons.set);
        QVERIFY(writeChartPart(o).contains("urn:other"));
    }

    // The display units' label (c:dispUnitsLbl): kept, and the unit's name drawn with the axis, as its title or added to the title.
    void theDisplayUnitsLabelIsKeptAndDrawn()
    {
        Chart c = comboChart();
        axisOf(c, 222)->dispUnit = QStringLiteral("thousands");
        const QByteArray without = chartSvg(c, QSizeF(480, 288));
        QVERIFY(!without.contains("Thousands"));
        QCOMPARE(axisOf(c, 222)->dispUnitName(), QStringLiteral("Thousands"));
        axisOf(c, 222)->dispUnitShowLabel = true;
        const QByteArray xml = writeChartPart(c);
        QVERIFY(xml.contains("dispUnitsLbl"));
        Chart r;
        QString err;
        QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QVERIFY(axisOf(r, 222)->dispUnitShowLabel);
        QCOMPARE(writeChartPart(r), xml);
        QVERIFY(chartIsFullyModeled(xml, nullptr));
        // with an axis title the name goes in brackets after it
        QCOMPARE(axisOf(r, 222)->title.text, QStringLiteral("Units"));
        QVERIFY(chartSvg(r, QSizeF(480, 288)).contains("Units (Thousands)"));
        // none shown: the writer leaves the element out
        axisOf(r, 222)->dispUnitShowLabel = false;
        QVERIFY(!writeChartPart(r).contains("dispUnitsLbl"));
    }

    void aLabelsLegendKeyIsKeptAndDrawn()
    {
        Chart c = comboChart();
        c.plots[0].series[0].labels.value = true;
        const QByteArray plain = chartSvg(c, QSizeF(480, 288));
        c.plots[0].series[0].labels.legendKey = true;
        const QByteArray xml = writeChartPart(c);
        QVERIFY(xml.contains("<c:showLegendKey val=\"1\"/>"));
        Chart r;
        QVERIFY(readChart(xml, defaultTheme(), ColorMap(), &r));
        QVERIFY(r.plots[0].series[0].labels.legendKey);
        QVERIFY(!r.plots[0].series[1].labels.legendKey);
        QVERIFY(chartSvg(r, QSizeF(480, 288)) != plain);
        // a key alone is a label, too
        c.plots[0].series[0].labels.value = false;
        QVERIFY(c.plots[0].series[0].labels.shown());
        QVERIFY(writeChartPart(c).contains("<c:showLegendKey val=\"1\"/>"));
    }

    // A logarithmic value axis (c:logBase) is kept, written back, and drawn with a mark at each power of its base.
    void aLogarithmicAxisIsKeptAndDrawn()
    {
        Chart c = comboChart();
        ChartAxis *value = nullptr;
        for (ChartAxis &a : c.axes)
            if (a.kind == ChartAxis::Value && !value) value = &a;
        QVERIFY(value);
        const QByteArray linear = chartSvg(c, QSizeF(480, 288));
        QVERIFY(!linear.contains(">1000<"));
        value->logBase = 10;
        const QByteArray xml = writeChartPart(c);
        QVERIFY(xml.contains("<c:logBase val=\"10\"/>"));
        QVERIFY(xml.contains("<c:logBase val=\"10\"/><c:orientation"));
        Chart r;
        QVERIFY(readChart(xml, defaultTheme(), ColorMap(), &r));
        const ChartAxis *back = nullptr;
        for (const ChartAxis &a : r.axes)
            if (a.kind == ChartAxis::Value && !back) back = &a;
        QVERIFY(back && back->logBase == 10);
        const QByteArray logged = chartSvg(r, QSizeF(480, 288));
        QVERIFY(logged != linear);
        // (the axis found is the one on the right: the line's values, 5 to 15, are marked at 1 and 10)
        QVERIFY(logged.contains(">1<") && logged.contains(">10<"));
        QVERIFY(!linear.contains(">1<"));
        QCOMPARE(chartSvg(c, QSizeF(480, 288)), logged);
    }

    void everyKindOfChartIsWrittenAndReadBack()
    {
        const ChartType kinds[] = {ChartType::Bar, ChartType::Line, ChartType::Pie, ChartType::Doughnut, ChartType::Area, ChartType::Scatter, ChartType::Radar};
        for (const ChartType kind : kinds) {
            Chart c = blankChart(defaultTheme());
            ChartPlot p;
            p.type = kind;
            p.grouping = kind == ChartType::Bar ? ChartGrouping::Clustered : ChartGrouping::Standard;
            if (kind != ChartType::Pie && kind != ChartType::Doughnut) {
                p.axisIds[0] = 1;
                p.axisIds[1] = 2;
                ChartAxis a, b;
                a.id = 1;
                a.crossId = 2;
                a.kind = kind == ChartType::Scatter ? ChartAxis::Value : ChartAxis::Category;
                b.kind = ChartAxis::Value;
                b.id = 2;
                b.crossId = 1;
                b.position = QStringLiteral("l");
                c.axes << a << b;
            }
            ChartSeries s = seriesOf(QStringLiteral("S"), QString(), QStringLiteral("Sheet1!$A$2:$A$3"), QStringLiteral("Sheet1!$B$2:$B$3"), {"a", "b"}, {1, 2}, QColor("#112233"));
            if (kind == ChartType::Scatter) {
                s.categories.clear();
                s.xRef = QStringLiteral("Sheet1!$A$2:$A$3");
                s.categoryRef.clear();
                s.xValues = {1, 2};
            }
            p.series << s;
            c.plots << p;
            Chart r;
            QString err;
            QVERIFY2(readChart(writeChartPart(c), defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
            QCOMPARE(int(r.plots.size()), 1);
            QCOMPARE(int(r.plots[0].type), int(kind));
            QCOMPARE(r.plots[0].series[0].values, (QVector<double>{1, 2}));
            QCOMPARE(r.plots[0].series[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$3"));
            if (kind == ChartType::Scatter) QCOMPARE(r.plots[0].series[0].xRef, QStringLiteral("Sheet1!$A$2:$A$3"));
            else QCOMPARE(r.plots[0].series[0].categoryRef, QStringLiteral("Sheet1!$A$2:$A$3"));
            QString why;
            QVERIFY2(chartIsFullyModeled(writeChartPart(c), &why), qPrintable(why));
        }
    }

    // A chart that says nothing of the look of its gridlines and axis lines is written with the look they are drawn with (gray, and as wide as drawn), so another program draws what a person
    // saw; read back, it is drawn the same and written the same. A look the chart has of its own is written as it is, and its titles are left as they are (no size or weight of their own).
    void theLookAChartIsDrawnWithIsWritten()
    {
        const ChartType kinds[] = {ChartType::Bar, ChartType::Line, ChartType::Area, ChartType::Scatter, ChartType::Radar};
        for (const ChartType kind : kinds) {
            const QByteArray where = QByteArray::number(int(kind));
            Chart c = blankChart(defaultTheme());
            c.madeHere = true;   // (as Insert Chart makes it)
            ChartPlot p;
            p.type = kind;
            p.grouping = kind == ChartType::Bar ? ChartGrouping::Clustered : ChartGrouping::Standard;
            p.axisIds[0] = 1;
            p.axisIds[1] = 2;
            ChartAxis a, b;
            a.id = 1;
            a.crossId = 2;
            a.kind = kind == ChartType::Scatter ? ChartAxis::Value : ChartAxis::Category;
            a.title.present = true;
            a.title.text = QStringLiteral("Month");
            b.kind = ChartAxis::Value;
            b.id = 2;
            b.crossId = 1;
            b.position = QStringLiteral("l");
            b.majorGridlines = true;
            c.axes << a << b;
            ChartSeries s = seriesOf(QStringLiteral("S"), QString(), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), {"a", "b", "c"}, {1, 3, 2}, QColor("#112233"));
            if (kind == ChartType::Scatter) {
                s.categories.clear();
                s.categoryRef.clear();
                s.xRef = QStringLiteral("Sheet1!$A$2:$A$4");
                s.xValues = {1, 2, 3};
            }
            p.series << s;
            c.plots << p;
            c.title.present = true;
            c.title.text = QStringLiteral("Sales");
            const QByteArray xml = writeChartPart(c);
            QVERIFY2(!xml.contains("<c:majorGridlines/>"), where.constData());
            Chart r;
            QString err;
            QVERIFY2(readChart(xml, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
            // the gridlines: the gray and the width they are drawn with
            const ChartLine grid = r.axis(2)->gridline;
            QVERIFY2(grid.set && !grid.none && grid.color.isValid(), where.constData());
            QCOMPARE(grid.width, 0.75);
            const QByteArray drawn = chartSvg(c, QSizeF(480, 288));
            QVERIFY2(drawn.contains(QByteArray("stroke=\"") + grid.color.name().toLatin1() + "\""), where.constData());
            QVERIFY2(grid.color != QColor(Qt::black), where.constData());
            // the axis lines as they are drawn (a radar draws none where it says none)
            for (const qint64 id : {qint64(1), qint64(2)}) {
                const ChartLine axisLine = r.axis(id)->line;
                if (kind == ChartType::Radar) {
                    QVERIFY2(!axisLine.set, where.constData());
                } else {
                    QVERIFY2(axisLine.set && axisLine.color == grid.color, where.constData());
                    QCOMPARE(axisLine.width, 0.75);
                }
            }
            // the titles say no size or weight of their own: they are drawn as the chart's titles are
            QCOMPARE(r.title.font.size, 0.0);
            QVERIFY(r.title.font.bold < 0);
            QCOMPARE(r.axis(1)->title.font.size, 0.0);
            QVERIFY(r.axis(1)->title.font.bold < 0);
            QVERIFY2(!xml.contains(" sz=\"") && !xml.contains(" b=\""), xml.constData());
            // read back, it is drawn as it was, and written again it is the same
            QCOMPARE(chartSvg(r, QSizeF(480, 288)), drawn);
            QCOMPARE(writeChartPart(r), xml);
            QString why;
            QVERIFY2(chartIsFullyModeled(xml, &why), qPrintable(why));
        }
        // a look the chart has is its own: written as it is
        Chart c = comboChart();
        c.madeHere = true;
        axisOf(c, 222)->gridline.set = true;
        axisOf(c, 222)->gridline.color = QColor(Qt::red);
        axisOf(c, 222)->gridline.width = 2;
        axisOf(c, 111)->line.set = true;
        axisOf(c, 111)->line.none = true;
        Chart r;
        QVERIFY(readChart(writeChartPart(c), defaultTheme(), ColorMap(), &r));
        QCOMPARE(r.axis(222)->gridline.color, QColor(Qt::red));
        QCOMPARE(r.axis(222)->gridline.width, 2.0);
        QVERIFY(r.axis(111)->line.none);
        QCOMPARE(chartSvg(r, QSizeF(480, 288)), chartSvg(c, QSizeF(480, 288)));
    }

    // Another program's chart, changed here and saved: the lines it left unsaid stay unsaid (that program draws them its own way); one made here is given the look.
    void anotherProgramsChartKeepsTheLinesItLeftUnsaid()
    {
        const QByteArray theirs = writeChartPart(comboChart());   // (comboChart is not made here: as another program writes it, lines with no look)
        QVERIFY(theirs.contains("<c:majorGridlines/>"));
        Chart r;
        QVERIFY(readChart(theirs, defaultTheme(), ColorMap(), &r));
        QVERIFY(!r.madeHere);
        r.title.present = true;
        r.title.text = QStringLiteral("Changed here");
        const QByteArray saved = writeChartPart(r);
        QVERIFY(saved.contains("Changed here"));
        QVERIFY2(saved.contains("<c:majorGridlines/>"), saved.constData());
        QVERIFY(!r.axis(222)->gridline.set);
        Chart again;
        QVERIFY(readChart(saved, defaultTheme(), ColorMap(), &again));
        QVERIFY(!again.axis(222)->gridline.set && !again.axis(111)->line.set);
        // the same chart made here is given the look
        Chart mine = comboChart();
        mine.madeHere = true;
        QVERIFY(!writeChartPart(mine).contains("<c:majorGridlines/>"));
    }

    // A chart that a reader of another kind of file makes into a part is written as it was read, with no look the file did not give.
    void aChartReadFromAnotherKindOfFileIsWrittenAsItWasRead()
    {
        const QByteArray plain = writeChartPart(comboChart(), false);
        QVERIFY(plain.contains("<c:majorGridlines/>"));
        QVERIFY(!plain.contains("<a:ln w=\"9525\">"));
    }

    // A radar chart is written as c:radarChart with the style of its look, its series as a line's less the smoothing, and read back the same, in each of its three looks.
    void aRadarChartIsWrittenInItsThreeStylesAndReadBack()
    {
        const struct { bool filled, markers; const char *style; } looks[] = {{false, false, "marker"}, {false, true, "marker"}, {true, false, "filled"}};
        for (const auto &look : looks) {
            Chart c = blankChart(defaultTheme());
            ChartPlot p;
            p.type = ChartType::Radar;
            p.grouping = ChartGrouping::Standard;
            p.filled = look.filled;
            p.markers = look.markers;
            p.axisIds[0] = 1;
            p.axisIds[1] = 2;
            ChartAxis a, b;
            a.id = 1;
            a.crossId = 2;
            a.majorGridlines = true;
            b.kind = ChartAxis::Value;
            b.id = 2;
            b.crossId = 1;
            b.position = QStringLiteral("l");
            b.majorGridlines = true;
            c.axes << a << b;
            p.series << seriesOf(QStringLiteral("S"), QString(), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), {"a", "b", "c"}, {1, 2, 3}, QColor("#112233"));
            c.plots << p;
            const QByteArray part = writeChartPart(c);
            QVERIFY2(part.contains(QByteArray("<c:radarChart><c:radarStyle val=\"") + look.style + "\"/>"), look.style);
            // the plain radar and the one with markers are both the style "marker": the plain one's series say the symbol is none, the other's say nothing
            QCOMPARE(part.contains("<c:marker><c:symbol val=\"none\"/></c:marker>"), !look.filled && !look.markers);
            QCOMPARE(part.count("<c:marker>"), !look.filled && !look.markers ? 1 : 0);
            QVERIFY(!part.contains("c:smooth") && !part.contains("c:bubble3D") && !part.contains("c:barChart"));
            if (look.filled) QVERIFY(part.contains("<c:spPr><a:solidFill><a:srgbClr val=\"112233\"/>"));
            else QVERIFY(part.contains("<a:ln") && part.contains("<a:srgbClr val=\"112233\"/>"));
            Chart r;
            QString err;
            QVERIFY2(readChart(part, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
            QCOMPARE(int(r.plots[0].type), int(ChartType::Radar));
            QCOMPARE(r.plots[0].filled, look.filled);
            QCOMPARE(r.plots[0].markers, look.markers);
            QCOMPARE(r.plots[0].series[0].color, QColor("#112233"));
            QCOMPARE(chartSvg(r, QSizeF(480, 288)), chartSvg(c, QSizeF(480, 288)));
            QString why;
            QVERIFY2(chartIsFullyModeled(part, &why), qPrintable(why));
            // a part written from what was read is the part
            QCOMPARE(writeChartPart(r), part);
        }
    }

    // A series a filter leaves out of a radar is written the way the program that made the kind writes it: in the plot's extension after the axes, with the cells it reads in the extension's
    // formula form in place of c:f; and it is read back, hidden, with those cells.
    void aHiddenRadarSeriesIsWrittenInTheFilteredFormAndReadBack()
    {
        Chart c = blankChart(defaultTheme());
        ChartPlot p;
        p.type = ChartType::Radar;
        p.grouping = ChartGrouping::Standard;
        p.axisIds[0] = 1;
        p.axisIds[1] = 2;
        ChartAxis a, b;
        a.id = 1;
        a.crossId = 2;
        a.majorGridlines = true;
        b.kind = ChartAxis::Value;
        b.id = 2;
        b.crossId = 1;
        b.position = QStringLiteral("l");
        b.majorGridlines = true;
        c.axes << a << b;
        p.series << seriesOf(QStringLiteral("A"), QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), {"a", "b", "c"}, {1, 2, 3}, QColor("#112233"));
        p.series << seriesOf(QStringLiteral("B"), QStringLiteral("Sheet1!$C$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$C$2:$C$4"), {"a", "b", "c"}, {3, 2, 1}, QColor("#445566"));
        p.series[0].marker.symbol = p.series[1].marker.symbol = ChartMarker::None;
        p.series[0].filtered = true;
        c.plots << p;
        const QByteArray part = writeChartPart(c);
        const QByteArray hidden = part.mid(part.indexOf("<c15:filteredRadarSeries>"), part.indexOf("</c15:filteredRadarSeries>") - part.indexOf("<c15:filteredRadarSeries>"));
        QVERIFY(!hidden.isEmpty());
        QVERIFY2(!hidden.contains("<c:f>"), "a hidden series' cells are not in c:f");
        QVERIFY(hidden.contains("<c15:formulaRef><c15:sqref>Sheet1!$B$1</c15:sqref></c15:formulaRef>"));
        QVERIFY(hidden.contains("<c15:formulaRef><c15:sqref>Sheet1!$A$2:$A$4</c15:sqref></c15:formulaRef>"));
        QVERIFY(hidden.contains("<c15:formulaRef><c15:sqref>Sheet1!$B$2:$B$4</c15:sqref></c15:formulaRef>"));
        // after the two axes ids, directly in the plot
        QVERIFY(part.indexOf("<c:axId val=\"2\"/><c:extLst>") > 0 && part.indexOf("<c:extLst>", part.indexOf("<c:axId val=\"2\"/>")) < part.indexOf("<c15:filteredRadarSeries>"));
        // the shown series keeps c:f
        QVERIFY(part.contains("<c:f>Sheet1!$C$2:$C$4</c:f>"));
        Chart r;
        QString err;
        QVERIFY2(readChart(part, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QCOMPARE(int(r.plots[0].series.size()), 2);
        QVERIFY(r.plots[0].series[0].filtered);
        QCOMPARE(r.plots[0].series[0].valueRef, QStringLiteral("Sheet1!$B$2:$B$4"));
        QCOMPARE(r.plots[0].series[0].nameRef, QStringLiteral("Sheet1!$B$1"));
        QCOMPARE(r.plots[0].series[0].categoryRef, QStringLiteral("Sheet1!$A$2:$A$4"));
        QString why;
        QVERIFY2(chartIsFullyModeled(part, &why), qPrintable(why));
        QCOMPARE(writeChartPart(r), part);
    }

    void aPartWithMoreInItThanTheModelHoldsIsNotWrittenOver()
    {
        const QByteArray ours = writeChartPart(comboChart());
        QString why;
        QVERIFY2(chartIsFullyModeled(ours, &why), qPrintable(why));
        // a trend line and a three-dimensional chart are drawn another way, or not at all, by a chart written from the model
        QByteArray gradient = ours;
        gradient.replace("<a:solidFill><a:srgbClr val=\"4472C4\"/></a:solidFill>", "<a:gradFill><a:gsLst><a:gs pos=\"0\"><a:srgbClr val=\"4472C4\"/></a:gs></a:gsLst></a:gradFill>");
        QVERIFY(gradient != ours);
        QVERIFY2(chartIsFullyModeled(gradient, &why), qPrintable(why));   // (a gradient is kept: see whatTheModelKeepsIsWrittenBack)
        QByteArray trend = ours;
        trend.replace("<c:cat>", "<c:pictureOptions><c:pictureFormat val=\"stack\"/></c:pictureOptions><c:cat>");
        QVERIFY(!chartIsFullyModeled(trend, &why));
        QCOMPARE(why, QStringLiteral("pictureFormat"));
        QByteArray threeD = ours;
        threeD.replace("<c:barChart>", "<c:bar3DChart>").replace("</c:barChart>", "</c:bar3DChart>");
        QVERIFY(!chartIsFullyModeled(threeD, &why));
        QVERIFY(!chartIsFullyModeled(QByteArray("<c:chartSpace"), &why));
    }


    // A chart is read with only so many trendlines in all (a hostile file asks for one on every series, eight on each), and with the points they are fitted to counted.
    void aChartIsReadWithABoundedNumberOfTrendlines()
    {
        Chart c = comboChart();
        ChartSeries proto = c.plots[0].series[0];
        c.plots[0].series.clear();
        c.plots[1].series.clear();
        for (int i = 0; i < 100; ++i) {
            ChartSeries s = proto;
            s.name = QStringLiteral("S%1").arg(i);
            ChartTrendline t;
            s.trendlines << t << t << t;
            c.plots[0].series << s;
        }
        QByteArray part = writeChartPart(c);
        Chart r;
        QString err;
        QVERIFY2(readChart(part, defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        qint64 lines = 0;
        for (const ChartPlot &p : r.plots)
            for (const ChartSeries &s : p.series) lines += s.trendlines.size();
        QCOMPARE(lines, jp::office::kChartMaxTrendlines);
        // the ones kept are the first in the order of the series
        QCOMPARE(int(r.plots[0].series[0].trendlines.size()), 3);
        QCOMPARE(int(r.plots[0].series.last().trendlines.size()), 0);
    }

    // A trendline is read, written in the schema's order, and drawn: with its kind, how far it runs, its look, and the equation shown.
    void aTrendlineIsKeptAndDrawn()
    {
        Chart c = comboChart();
        ChartTrendline t;
        t.type = QStringLiteral("poly");
        t.order = 2;
        t.forward = 1.5;
        t.backward = 0.5;
        t.hasIntercept = true;
        t.intercept = 2;
        t.dispEq = true;
        t.dispRSqr = true;
        t.name = QStringLiteral("Fit");
        t.line.set = true;
        t.line.color = QColor("#C00000");
        t.line.width = 1.5;
        t.line.dash = QStringLiteral("dash");
        c.plots[0].series[0].trendlines << t;
        ChartTrendline m;
        m.type = QStringLiteral("movingAvg");
        m.period = 3;
        c.plots[1].series[0].trendlines << m;
        const QByteArray part = writeChartPart(c);
        QString why;
        QVERIFY2(chartIsFullyModeled(part, &why), qPrintable(why));
        // the elements follow the schema: name, spPr, trendlineType, order, period, forward, backward, intercept, dispRSqr, dispEq; and they come after the labels and before the data
        const int at = part.indexOf("<c:trendline>");
        QVERIFY(at > part.indexOf("<c:tx>"));
        QVERIFY(at < part.indexOf("<c:cat>"));
        const QByteArray body = part.mid(at, part.indexOf("</c:trendline>", at) - at);
        QByteArrayList order = {"<c:name>", "<c:spPr>", "<c:trendlineType val=\"poly\"/>", "<c:order val=\"2\"/>", "<c:forward val=\"1.5\"/>", "<c:backward val=\"0.5\"/>",
                                "<c:intercept val=\"2\"/>", "<c:dispRSqr val=\"1\"/>", "<c:dispEq val=\"1\"/>"};
        int last = -1;
        for (const QByteArray &e : order) {
            const int where = body.indexOf(e);
            QVERIFY2(where > last, e.constData());
            last = where;
        }
        Chart r;
        QVERIFY(readChart(part, defaultTheme(), ColorMap(), &r, &why));
        const ChartTrendline got = r.plots[0].series[0].trendlines.value(0);
        QCOMPARE(got.type, QStringLiteral("poly"));
        QCOMPARE(got.order, 2);
        QCOMPARE(got.forward, 1.5);
        QCOMPARE(got.backward, 0.5);
        QVERIFY(got.hasIntercept);
        QCOMPARE(got.intercept, 2.0);
        QVERIFY(got.dispEq && got.dispRSqr);
        QCOMPARE(got.name, QStringLiteral("Fit"));
        QCOMPARE(got.line.color, QColor("#C00000"));
        QCOMPARE(r.plots[1].series[0].trendlines.value(0).period, 3);
        QCOMPARE(writeChartPart(r), part);
        // it is drawn: the picture has the equation, the legend names the line, and without it there is neither
        // (only for a program that asks: a deck draws a chart with trendlines as it always has)
        const QByteArray notAsked = chartSvg(c, QSizeF(480, 288));
        c.drawTrendlines = true;
        const QByteArray with = chartSvg(c, QSizeF(480, 288));
        Chart plain = comboChart();
        QVERIFY(notAsked == chartSvg(plain, QSizeF(480, 288)));
        const QByteArray without = chartSvg(plain, QSizeF(480, 288));
        QVERIFY(with != without);
        QVERIFY(with.contains("Fit"));
        QVERIFY(with.contains("3 per. Mov. Avg. (Total)"));
        QVERIFY(with.contains("R"));
        QVERIFY(!without.contains("Fit"));
    }

    // A data table is read with its four options, kept through writing in the schema's place (after the axes, before the plot area's look), drawn under the plot area (which gives way for it, and
    // whose categories move into the table's top row), and left out of the drawing for a chart it does not suit or one with more series or categories than it is drawn for.
    void aDataTableIsReadWrittenAndDrawn()
    {
        Chart c = comboChart();
        c.legend.shown = false;
        c.plotBorder.set = true;
        c.plotBorder.color = QColor("#123456");
        c.plots[0].series[0].values = {1234, 2345, 3456};
        const QByteArray plain = chartSvg(c, QSizeF(480, 288));
        QVERIFY(!plain.contains(">1234<"));
        QVERIFY(!writeChartPart(c).contains("c:dTable"));
        c.dataTable.present = true;
        c.dataTable.horzBorder = true;
        c.dataTable.vertBorder = false;
        c.dataTable.outline = true;
        c.dataTable.keys = true;
        const QByteArray part = writeChartPart(c);
        QString why;
        QVERIFY2(chartIsFullyModeled(part, &why), qPrintable(why));
        const int at = part.indexOf("<c:dTable>");
        QVERIFY(at > part.lastIndexOf("</c:valAx>") && at < part.lastIndexOf("</c:plotArea>"));
        QVERIFY(part.mid(at, 200).startsWith("<c:dTable><c:showHorzBorder val=\"1\"/><c:showVertBorder val=\"0\"/><c:showOutline val=\"1\"/><c:showKeys val=\"1\"/>"));
        Chart r;
        QVERIFY(readChart(part, defaultTheme(), ColorMap(), &r, &why));
        QVERIFY(r.dataTable.present && r.dataTable.horzBorder && !r.dataTable.vertBorder && r.dataTable.outline && r.dataTable.keys);
        QCOMPARE(writeChartPart(r), part);
        // each of the four is kept alone
        for (int flags = 0; flags < 16; ++flags) {
            Chart f = c;
            f.dataTable.horzBorder = flags & 1;
            f.dataTable.vertBorder = flags & 2;
            f.dataTable.outline = flags & 4;
            f.dataTable.keys = flags & 8;
            Chart back;
            QVERIFY(readChart(writeChartPart(f), defaultTheme(), ColorMap(), &back, &why));
            QVERIFY(back.dataTable.present);
            QCOMPARE(int(back.dataTable.horzBorder) | int(back.dataTable.vertBorder) << 1 | int(back.dataTable.outline) << 2 | int(back.dataTable.keys) << 3, flags);
        }
        // drawn: the values are in the picture, and the plot area is shorter
        const QByteArray with = chartSvg(c, QSizeF(480, 288));
        QVERIFY(with.contains(">1234<") && with.contains(">3456<") && with.contains("East") && with.contains("Total"));
        auto plotHeight = [](const QByteArray &svg) {
            // (the plot area's border is the first rectangle after the group stroked in its color)
            QXmlStreamReader xml(svg);
            bool inGroup = false;
            while (!xml.atEnd()) {
                if (xml.readNext() != QXmlStreamReader::StartElement) continue;
                if (xml.name() == QLatin1String("g")) inGroup = xml.attributes().value(QLatin1String("stroke")) == QLatin1String("#123456");
                else if (inGroup && xml.name() == QLatin1String("rect")) return xml.attributes().value(QLatin1String("height")).toDouble();
            }
            return -1.0;
        };
        QVERIFY(plotHeight(plain) > 0);
        QVERIFY(plotHeight(with) > 0 && plotHeight(with) < plotHeight(plain) - 40);
        // the categories are in the table's top row: without the table's own values they are drawn once more by the axis, and with it once
        QCOMPARE(with.count(">Q2<"), plain.count(">Q2<"));
        // a chart it does not suit is drawn as before, and so is one with too many categories
        Chart across = c;
        across.plots[0].horizontal = true;
        Chart bars = across;
        bars.dataTable.present = false;
        QCOMPARE(chartSvg(across, QSizeF(480, 288)), chartSvg(bars, QSizeF(480, 288)));
        QVERIFY(!chartAllowsDataTable(across) && chartAllowsDataTable(c));
        // (the same rule for the writer: a chart of a kind that has none is written without it, and a combo with a plot that is not columns, lines, or areas has none)
        QVERIFY(!writeChartPart(across).contains("c:dTable"));
        Chart other = c;
        other.plots[1].type = ChartType::Other;
        QVERIFY(!chartAllowsDataTable(other) && !writeChartPart(other).contains("c:dTable"));
        Chart withPie = c;
        withPie.plots[1].type = ChartType::Pie;
        QVERIFY(!chartAllowsDataTable(withPie));
        Chart otherFirst = c;
        otherFirst.plots.swapItemsAt(0, 1);
        QVERIFY(chartAllowsDataTable(otherFirst));
        otherFirst.plots[0].type = ChartType::Other;
        QVERIFY(!chartAllowsDataTable(otherFirst));
        Chart wide = c;
        QStringList cats;
        QVector<double> values;
        for (int i = 0; i < kChartDataTableMax + 1; ++i) {
            cats << QString::number(i);
            values << 7000 + i;
        }
        for (ChartPlot &p : wide.plots)
            for (ChartSeries &s : p.series) {
                s.categories = cats;
                s.values = values;
            }
        Chart wideNone = wide;
        wideNone.dataTable.present = false;
        QCOMPARE(chartSvg(wide, QSizeF(480, 288)), chartSvg(wideNone, QSizeF(480, 288)));
        QVERIFY(writeChartPart(wide).contains("c:dTable"));
        // and so does one with more series than it is drawn for
        Chart many = c;
        many.plots.resize(1);
        many.plots[0].series.clear();
        for (int i = 0; i < kChartDataTableMax + 1; ++i) many.plots[0].series << seriesOf(QStringLiteral("S%1").arg(i), QString(), QString(), QString(), {"Q1", "Q2", "Q3"}, {7001.0 + i, 2, 3}, QColor("#445566"));
        Chart manyNone = many;
        manyNone.dataTable.present = false;
        QCOMPARE(chartSvg(many, QSizeF(480, 3000)), chartSvg(manyNone, QSizeF(480, 3000)));
        many.plots[0].series.removeLast();
        QVERIFY(chartSvg(many, QSizeF(480, 3000)).contains(">7001<"));
        // a font so large that the table would take over the chart leaves it out
        Chart big = c;
        big.dataTable.font.size = 200;
        Chart bigNone = big;
        bigNone.dataTable.present = false;
        QCOMPARE(chartSvg(big, QSizeF(480, 288)), chartSvg(bigNone, QSizeF(480, 288)));
    }

    // A fixed inner place of the plot area gives way to the table, which stays inside the chart and clear of the legend; a table of a file that has parts the model does not hold (an extension) is not
    // written over, and one with its own fill keeps it.
    void aDataTableStaysInTheChartAndKeepsWhatTheFileHas()
    {
        Chart c = comboChart();
        c.legend.shown = true;
        c.legend.position = QStringLiteral("b");
        c.plotManual = true;
        c.plotInner = true;
        c.plotX = 0.1;
        c.plotY = 0.1;
        c.plotW = 0.85;
        c.plotH = 0.8;
        c.plotBorder.set = true;
        c.plotBorder.color = QColor("#123456");
        c.dataTable.present = true;
        c.dataTable.horzBorder = c.dataTable.vertBorder = c.dataTable.outline = true;
        c.dataTable.line.set = true;
        c.dataTable.line.color = QColor("#654321");
        const QSizeF size(480, 288);
        const QByteArray svg = chartSvg(c, size);
        // the plot's rectangle (stroked #123456) and the table's outline (stroked #654321) lie inside the chart, and the table is under the plot
        auto rectAfter = [&](const char *stroke) {
            QXmlStreamReader xml(svg);
            bool inGroup = false;
            while (!xml.atEnd()) {
                if (xml.readNext() != QXmlStreamReader::StartElement) continue;
                if (xml.name() == QLatin1String("g")) inGroup = xml.attributes().value(QLatin1String("stroke")) == QLatin1String(stroke);
                else if (inGroup && xml.name() == QLatin1String("rect")) {
                    const auto a = xml.attributes();
                    return QRectF(a.value(QLatin1String("x")).toDouble(), a.value(QLatin1String("y")).toDouble(), a.value(QLatin1String("width")).toDouble(), a.value(QLatin1String("height")).toDouble());
                }
            }
            return QRectF();
        };
        const QRectF plot = rectAfter("#123456"), table = rectAfter("#654321");
        QVERIFY(plot.isValid() && table.isValid());
        QVERIFY(QRectF(QPointF(0, 0), size).contains(table));
        QVERIFY(table.top() >= plot.bottom() - 0.5);
        QVERIFY(table.bottom() < size.height() * 0.9);   // (the legend is along the bottom: the table ends above it)
        // a table in a file with an extension of its own is read, but the part is not one that may be written over
        const QByteArray part = writeChartPart(c);
        QString why;
        QVERIFY2(chartIsFullyModeled(part, &why), qPrintable(why));
        QByteArray extended = part;
        const int end = extended.indexOf("</c:dTable>");
        QVERIFY(end > 0);
        extended.insert(end, "<c:extLst><c:ext uri=\"{00000000-0000-0000-0000-000000000000}\" xmlns:x=\"urn:test\"><x:thing/></c:ext></c:extLst>");
        QVERIFY(!chartIsFullyModeled(extended, &why));
        // its fill is kept
        Chart filled = c;
        filled.dataTable.fill = QColor("#EEDDCC");
        Chart back;
        QVERIFY(readChart(writeChartPart(filled), defaultTheme(), ColorMap(), &back, &why));
        QCOMPARE(back.dataTable.fill, QColor("#EEDDCC"));
        QVERIFY(chartIsFullyModeled(writeChartPart(filled), &why));
    }

    // What the model has no place for but keeps as the file wrote it, or carries as a field, is written back: for each, the part is one that may be written over, what is written has the element,
    // and what is written and read again is written the same (read, write, read: equal).
    void whatTheModelKeepsIsWrittenBack()
    {
        const QByteArray ours = writeChartPart(comboChart());
        auto roundTrip = [&](const QByteArray &xml, const char *marker, Chart *model = nullptr) {
            QString why;
            if (!chartIsFullyModeled(xml, &why)) {
                QTest::qFail(qPrintable(QStringLiteral("not fully modeled (%1): %2").arg(why, QString::fromLatin1(marker))), __FILE__, __LINE__);
                return QByteArray();
            }
            Chart a, b;
            if (!readChart(xml, defaultTheme(), ColorMap(), &a, &why)) return QByteArray();
            const QByteArray written = writeChartPart(a);
            if (!written.contains(marker)) QTest::qFail(qPrintable(QStringLiteral("the written part has no %1").arg(QString::fromLatin1(marker))), __FILE__, __LINE__);
            if (!readChart(written, defaultTheme(), ColorMap(), &b, &why)) return QByteArray();
            if (writeChartPart(b) != written) QTest::qFail(qPrintable(QStringLiteral("written again, it differs: %1").arg(QString::fromLatin1(marker))), __FILE__, __LINE__);
            if (model) *model = a;
            return written;
        };
        // the units of a date axis, and its kind from the data, and every nth tick mark
        Chart dates = comboChart();
        dates.axes[0].kind = ChartAxis::Date;
        dates.axes[0].baseTimeUnit = QStringLiteral("months");
        dates.axes[0].majorUnit = 2;
        dates.axes[0].majorTimeUnit = QStringLiteral("months");
        dates.axes[0].minorUnit = 1;
        dates.axes[0].minorTimeUnit = QStringLiteral("days");
        dates.axes[0].autoKind = false;
        Chart d;
        const QByteArray dated = roundTrip(writeChartPart(dates), "<c:baseTimeUnit val=\"months\"/>", &d);
        for (const char *marker : {"<c:majorUnit val=\"2\"/>", "<c:majorTimeUnit val=\"months\"/>", "<c:minorUnit val=\"1\"/>", "<c:minorTimeUnit val=\"days\"/>", "<c:auto val=\"0\"/>"})
            QVERIFY2(dated.contains(marker), marker);
        QCOMPARE(d.axes[0].baseTimeUnit, QStringLiteral("months"));
        QCOMPARE(d.axes[0].majorUnit, 2.0);
        QVERIFY(!d.axes[0].autoKind);
        Chart skipped = comboChart();
        skipped.axes[0].tickMarkSkip = 3;
        QVERIFY(roundTrip(writeChartPart(skipped), "<c:tickMarkSkip val=\"3\"/>", &d).size() > 0);
        QCOMPARE(d.axes[0].tickMarkSkip, 3);
        // a gradient fill of a series, and its shadow: written back while the series has the color that was read, and not when a person gave it another
        QByteArray gradient = ours;
        gradient.replace("<c:spPr><a:solidFill><a:srgbClr val=\"4472C4\"/></a:solidFill></c:spPr>",
                         "<c:spPr><a:gradFill><a:gsLst><a:gs pos=\"0\"><a:srgbClr val=\"4472C4\"/></a:gs><a:gs pos=\"100000\"><a:srgbClr val=\"112233\"/></a:gs></a:gsLst><a:lin ang=\"5400000\"/></a:gradFill><a:effectLst><a:outerShdw blurRad=\"40000\"/></a:effectLst></c:spPr>");
        QVERIFY2(gradient != ours, "the first series' look is where the test looks for it");
        Chart g;
        const QByteArray gradientWritten = roundTrip(gradient, "<a:gradFill>", &g);
        QVERIFY(gradientWritten.contains("<a:outerShdw blurRad=\"40000\"/>"));
        QVERIFY(gradientWritten.contains("<a:srgbClr val=\"112233\"/>"));
        QCOMPARE(g.plots[0].series[0].color, QColor("#4472C4"));
        g.plots[0].series[0].color = QColor("#FF0000");
        const QByteArray recolored = writeChartPart(g);
        QVERIFY(!recolored.contains("<a:gradFill>"));
        QVERIFY(recolored.contains("<a:srgbClr val=\"FF0000\"/>"));
        QVERIFY(recolored.contains("<a:outerShdw blurRad=\"40000\"/>"));   // (the shadow is the series' still)
        // a point with an outline of its own, and a label of one point with its extension
        QByteArray point = ours;
        point.replace("<c:cat>", "<c:dPt><c:idx val=\"1\"/><c:spPr><a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill><a:ln w=\"19050\"><a:solidFill><a:srgbClr val=\"000000\"/></a:solidFill></a:ln></c:spPr></c:dPt><c:cat>");
        Chart p;
        const QByteArray pointWritten = roundTrip(point, "w=\"19050\"", &p);
        QVERIFY(pointWritten.contains("<c:dPt>"));
        for (ChartPlot &plot : p.plots)
            for (ChartSeries &series : plot.series) series.pointColors[1] = QColor("#00FF00");
        // (the fill is the only change: the point's outline stays as the file wrote it, and the new fill is in)
        const QByteArray recoloredPoint = writeChartPart(p);
        QVERIFY(recoloredPoint.contains("w=\"19050\"") && recoloredPoint.contains("<a:srgbClr val=\"00FF00\"/>") && !recoloredPoint.contains("<a:srgbClr val=\"FF0000\"/></a:solidFill><a:ln"));
        QByteArray label = ours;
        label.replace("<c:dLbls>", "<c:dLbls><c:dLbl><c:idx val=\"1\"/><c:dLblPos val=\"r\"/><c:showLegendKey val=\"0\"/><c:showVal val=\"1\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/>"
                                  "<c:extLst><c:ext uri=\"{CE6537A1-D6FC-4f65-9D91-7224C49458BB}\" xmlns:c15=\"http://schemas.microsoft.com/office/drawing/2012/chart\"><c15:layout/></c:ext></c:extLst></c:dLbl>");
        QVERIFY2(label != ours, "the line's labels are where the test looks for them");
        const QByteArray labelWritten = roundTrip(label, "<c:dLbl>");
        QVERIFY(labelWritten.contains("c15:layout"));
        QByteArray labelsExt = ours;
        labelsExt.replace("</c:dLbls>", "<c:extLst><c:ext uri=\"{CE6537A1-D6FC-4f65-9D91-7224C49458BB}\" xmlns:c15=\"http://schemas.microsoft.com/office/drawing/2012/chart\"><c15:layout/></c:ext></c:extLst></c:dLbls>");
        QVERIFY(roundTrip(labelsExt, "c15:layout").size() > 0);
        // an entry taken off the legend
        QByteArray entry = ours;
        entry.replace("<c:legendPos val=\"b\"/>", "<c:legendPos val=\"b\"/><c:legendEntry><c:idx val=\"1\"/><c:delete val=\"1\"/></c:legendEntry>");
        QVERIFY2(entry != ours, "the legend is where the test looks for it");
        QVERIFY(roundTrip(entry, "<c:legendEntry>").size() > 0);
        // the drawing of shapes over the chart, and the workbook it was made from: links of the part, good for the part only
        QByteArray links = ours;
        links.replace("</c:chartSpace>", "<c:externalData r:id=\"rId2\"><c:autoUpdate val=\"0\"/></c:externalData><c:userShapes r:id=\"rId1\"/></c:chartSpace>");
        Chart l;
        const QByteArray linked = roundTrip(links, "<c:userShapes", &l);
        QVERIFY(linked.contains("<c:externalData"));
        QCOMPARE(l.userShapesId, QStringLiteral("rId1"));
        QCOMPARE(l.externalDataId, QStringLiteral("rId2"));
        l.clearPartLinks();
        QVERIFY(!writeChartPart(l).contains("userShapes") && !writeChartPart(l).contains("externalData"));
        // a chart that follows a pivot table: the table's name and the format id are kept, in the place the schema has them (before the chart)
        QByteArray pivot = ours;
        pivot.replace("<c:chart>", "<c:pivotSource><c:name>[Book.xlsx]Sheet1!PivotTable1</c:name><c:fmtId val=\"3\"/></c:pivotSource><c:chart>");
        QVERIFY2(pivot != ours, "the chart is where the test looks for it");
        Chart pc;
        const QByteArray pivoted = roundTrip(pivot, "<c:pivotSource>", &pc);
        QCOMPARE(pc.pivotName, QStringLiteral("[Book.xlsx]Sheet1!PivotTable1"));
        QCOMPARE(pc.pivotFmtId, 3);
        QVERIFY(pivoted.indexOf("<c:pivotSource>") < pivoted.indexOf("<c:chart>"));
        QVERIFY(pivoted.indexOf("<c:style") < pivoted.indexOf("<c:pivotSource>"));
        // a chart area with no fill
        QByteArray none = ours;
        none.replace("</c:chart>", "</c:chart><c:spPr><a:noFill/></c:spPr>");
        QVERIFY2(none != ours, "the chart area is where the test looks for it");
        Chart n;
        QVERIFY(roundTrip(none, "</c:chart><c:spPr><a:noFill/>", &n).size() > 0);
        QVERIFY(n.backgroundNone);
        // what is kept does not change how the chart is drawn
        Chart plain, kept;
        QVERIFY(readChart(ours, defaultTheme(), ColorMap(), &plain));
        QVERIFY(readChart(gradient, defaultTheme(), ColorMap(), &kept));
        QCOMPARE(chartSvg(plain, QSizeF(480, 288)), chartSvg(plain, QSizeF(480, 288)));
    }

    // A negative zero keeps its sign in the numbers of a chart.
    void aNegativeZeroIsWrittenWithItsSign()
    {
        Chart c = comboChart();
        c.plots[0].series[0].values = {-0.0, 0.0, 5};
        const QByteArray part = writeChartPart(c);
        QVERIFY(part.contains("<c:v>-0</c:v>"));
        Chart back;
        QString why;
        QVERIFY2(readChart(part, defaultTheme(), ColorMap(), &back, &why), qPrintable(why));
        QVERIFY(std::signbit(back.plots[0].series[0].values[0]));
        QVERIFY(!std::signbit(back.plots[0].series[0].values[1]));
    }

    // Whether a part may be written over is decided by writing what is read of it and looking at what is lost: an element or attribute the writer does not carry, a part of the extensions, a value
    // that is only written as the usual one, or a picture that is not the same. What only says how the part was set up, or how a color is made, is not a loss.
    void aPartIsWrittenOverOnlyIfTheRoundTripLosesNothing()
    {
        const QByteArray ours = writeChartPart(comboChart());
        QString why;
        QVERIFY2(chartIsFullyModeled(ours, &why), qPrintable(why));
        // a date axis that says the unit of its dates is kept (see whatTheModelKeepsIsWrittenBack); an element of it that is not the schema's has nowhere to go
        Chart dates = comboChart();
        dates.axes[0].kind = ChartAxis::Date;
        const QByteArray dateAxis = writeChartPart(dates);
        QVERIFY2(chartIsFullyModeled(dateAxis, &why), qPrintable(why));
        QByteArray unit = dateAxis;
        unit.replace("<c:lblOffset val=\"100\"/>", "<c:lblOffset val=\"100\"/><c:baseTimeUnit val=\"days\"/>");
        QVERIFY(unit != dateAxis);
        QVERIFY2(chartIsFullyModeled(unit, &why), qPrintable(why));
        QByteArray strange = dateAxis;
        strange.replace("<c:lblOffset val=\"100\"/>", "<c:lblOffset val=\"100\"/><c:dispUnits><c:builtInUnit val=\"thousands\"/></c:dispUnits>");
        QVERIFY(!chartIsFullyModeled(strange, &why));
        QCOMPARE(why, QStringLiteral("builtInUnit"));
        // the style offered twice (newer programs' form, and the plain one as the fallback) is the plain one; any other offer is not kept
        QByteArray offered = ours;
        offered.replace("<c:style val=\"2\"/>", "<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice Requires=\"c14\" xmlns:c14=\"http://schemas.microsoft.com/office/drawing/2007/8/2/chart\"><c14:style val=\"102\"/></mc:Choice><mc:Fallback><c:style val=\"2\"/></mc:Fallback></mc:AlternateContent>");
        QVERIFY2(offered != ours, "the style is where the test looks for it");
        QVERIFY2(chartIsFullyModeled(offered, &why), qPrintable(why));
        QByteArray other = offered;
        other.replace("<c14:style val=\"102\"/>", "<c14:style val=\"102\"/><c14:extra val=\"1\"/>");
        QVERIFY(!chartIsFullyModeled(other, &why));
        QCOMPARE(why, QStringLiteral("AlternateContent (extra)"));
        // what draws nothing and is only how another program wrote the part is no loss: a series' bubble3D off, leader lines off, labels that are all off; the same turned on are
        const QByteArray unlabelled = QString::fromUtf8(ours).remove(QRegularExpression(QStringLiteral("<c:dLbls>.*?</c:dLbls>"))).toUtf8();
        QByteArray quiet = unlabelled;
        quiet.replace("<c:ser>", "<c:ser><c:bubble3D val=\"0\"/><c:dLbls><c:showLegendKey val=\"0\"/><c:showVal val=\"0\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/><c:extLst><c:ext uri=\"{CE6537A1-D6FC-4f65-9D91-7224C49458BB}\"><c15:showLeaderLines xmlns:c15=\"http://schemas.microsoft.com/office/drawing/2012/chart\" val=\"0\"/></c:ext></c:extLst></c:dLbls>");
        QVERIFY2(quiet != ours, "a series is where the test looks for it");
        QVERIFY2(chartIsFullyModeled(quiet, &why), qPrintable(why));
        QByteArray bubbles = unlabelled;
        bubbles.replace("<c:ser>", "<c:ser><c:bubble3D val=\"1\"/>");
        QVERIFY(!chartIsFullyModeled(bubbles, &why));
        QCOMPARE(why, QStringLiteral("bubble3D"));
        QByteArray labelled = unlabelled;
        labelled.replace("<c:ser>", "<c:ser><c:dLbls><c:showVal val=\"1\"/></c:dLbls>");
        QVERIFY(labelled != unlabelled);
        QVERIFY2(chartIsFullyModeled(labelled, &why), qPrintable(why));   // (labels that are on are the model's: the writer writes them)
        QByteArray oneLabel = unlabelled;
        oneLabel.replace("<c:ser>", "<c:ser><c:dLbls><c:dLbl><c:idx val=\"0\"/><c:showVal val=\"1\"/></c:dLbl><c:showVal val=\"0\"/></c:dLbls>");
        QVERIFY2(chartIsFullyModeled(oneLabel, &why), qPrintable(why));   // (a label of one point is kept)
        // text that is not raised or lowered says so (baseline 0) and loses nothing; one that is raised does
        QByteArray level = ours;
        level.replace("<a:defRPr", "<a:defRPr baseline=\"0\"");
        QVERIFY2(level != ours, "the text's properties are where the test looks for them");
        QVERIFY2(chartIsFullyModeled(level, &why), qPrintable(why));
        QByteArray raised = ours;
        raised.replace("<a:defRPr", "<a:defRPr baseline=\"30000\"");
        QVERIFY(!chartIsFullyModeled(raised, &why));
        QCOMPARE(why, QStringLiteral("defRPr@baseline"));
        // a title that holds a field (the text of a cell, the page): a run is not that
        QByteArray field = ours;
        field.replace("<a:r><a:rPr lang=\"en-US\"/><a:t>Sales &amp; costs &lt;2026&gt;</a:t></a:r>", "<a:fld id=\"{00000000-0000-0000-0000-000000000000}\" type=\"CELLRANGE\"><a:rPr lang=\"en-US\"/><a:t>Sales &amp; costs &lt;2026&gt;</a:t></a:fld>");
        QVERIFY2(field != ours, "the title's run is where the test looks for it");
        QVERIFY(!chartIsFullyModeled(field, &why));
        QCOMPARE(why, QStringLiteral("fld"));
        // things the model has no place for
        for (const char *extra : {"<c:legendEntry><c:idx val=\"0\"/><c:txPr/></c:legendEntry>"}) {   // (an entry's own text look is the entry's, kept with it)
            QByteArray with = ours;
            with.replace("<c:legendPos val=\"b\"/>", QByteArray("<c:legendPos val=\"b\"/>") + extra);
            QVERIFY2(chartIsFullyModeled(with, &why), qPrintable(why));
        }
        QByteArray hidden = ours;
        hidden.replace("<c:legendPos val=\"b\"/>", "<c:legendPos val=\"b\"/><c:legendEntry><c:idx val=\"0\"/><c:delete val=\"1\"/></c:legendEntry>");
        QVERIFY2(chartIsFullyModeled(hidden, &why), qPrintable(why));
        QByteArray colorMap = ours;
        colorMap.replace("<c:chart>", "<c:clrMapOvr bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/><c:chart>");
        QVERIFY(!chartIsFullyModeled(colorMap, &why));
        QCOMPARE(why, QStringLiteral("clrMapOvr"));
        QByteArray tick = ours;
        tick.replace("<c:lblOffset val=\"100\"/>", "<c:lblOffset val=\"100\"/><c:tickMarkSkip val=\"2\"/>");
        QVERIFY2(chartIsFullyModeled(tick, &why), qPrintable(why));   // (carried: see whatTheModelKeepsIsWrittenBack)
        QByteArray strangeTick = ours;
        strangeTick.replace("<c:lblOffset val=\"100\"/>", "<c:lblOffset val=\"100\"/><c:noMultiLvlLbl val=\"1\"/>");
        QVERIFY2(chartIsFullyModeled(strangeTick, &why), qPrintable(why));
        QByteArray external = ours;
        external.replace("</c:chartSpace>", "<c:externalData r:id=\"rId1\"><c:autoUpdate val=\"0\"/><c:extra/></c:externalData></c:chartSpace>");
        QVERIFY(!chartIsFullyModeled(external, &why));
        QCOMPARE(why, QStringLiteral("extra"));
        QByteArray arrow = ours;
        arrow.replace("<a:ln w=\"28575\" cap=\"rnd\">", "<a:ln w=\"28575\" cap=\"rnd\"><a:headEnd type=\"triangle\"/>");
        if (arrow != ours) {
            QVERIFY(!chartIsFullyModeled(arrow, &why));
            QCOMPARE(why, QStringLiteral("headEnd"));
        }
        // an attribute the writer does not carry (underline of a title's run) is a loss; the compound kind of a line is not
        QByteArray underline = ours;
        underline.replace("<a:rPr lang=\"en-US\"/>", "<a:rPr lang=\"en-US\" u=\"sng\"/>");
        QVERIFY(underline != ours);
        QVERIFY(!chartIsFullyModeled(underline, &why));
        QCOMPARE(why, QStringLiteral("rPr@u"));
        QByteArray harmless = ours;
        harmless.replace("<c:spPr><a:solidFill><a:srgbClr val=\"4472C4\"/></a:solidFill></c:spPr>", "<c:spPr><a:solidFill><a:schemeClr val=\"accent1\"><a:lumMod val=\"75000\"/></a:schemeClr></a:solidFill><a:ln cmpd=\"sng\"><a:noFill/></a:ln></c:spPr>");
        harmless.replace("<a:rPr lang=\"en-US\"/>", "<a:rPr lang=\"en-US\"><a:latin typeface=\"Calibri\"/><a:ea typeface=\"+mn-ea\"/><a:cs typeface=\"+mn-cs\"/></a:rPr>");
        QVERIFY2(chartIsFullyModeled(harmless, &why), qPrintable(why));
        // extensions that name only the chart, and print settings, are not a loss; an extension that does something is
        QByteArray ext = ours;
        ext.replace("</c:chartSpace>", "<c:printSettings><c:headerFooter/><c:pageMargins b=\"0.75\" l=\"0.7\" r=\"0.7\" t=\"0.75\" header=\"0.3\" footer=\"0.3\"/><c:pageSetup/></c:printSettings></c:chartSpace>");
        QVERIFY2(chartIsFullyModeled(ext, &why), qPrintable(why));
        QByteArray idOnly = ours;
        idOnly.replace("</c:ser>", "<c:extLst><c:ext uri=\"{C3380CC4-5D6E-409C-BE32-E72D297353CC}\" xmlns:c16=\"http://schemas.microsoft.com/office/drawing/2014/chart\"><c16:uniqueId val=\"{00000000-0000-0000-0000-000000000001}\"/></c:ext></c:extLst></c:ser>");
        QVERIFY2(chartIsFullyModeled(idOnly, &why), qPrintable(why));
        QByteArray doing = ours;
        doing.replace("</c:ser>", "<c:extLst><c:ext uri=\"{02D57815-91ED-43cb-92C2-25804820EDAC}\" xmlns:c15=\"http://schemas.microsoft.com/office/drawing/2012/chart\"><c15:datalabelsRange><c15:f>Sheet1!$A$1</c15:f></c15:datalabelsRange></c:ext></c:extLst></c:ser>");
        QVERIFY(!chartIsFullyModeled(doing, &why));
        QVERIFY2(why.startsWith(QLatin1String("extLst")) || why == QLatin1String("what the series read"), qPrintable(why));   // (the cells the labels read are modeled now: a range with no flag that shows them is a loss all the same)
        // labels over the largest value shown
        QByteArray over = ours;
        over.replace("<c:showDLblsOverMax val=\"0\"/>", "<c:showDLblsOverMax val=\"1\"/>");
        QVERIFY(over != ours);
        QVERIFY(!chartIsFullyModeled(over, &why));
        QCOMPARE(why, QStringLiteral("showDLblsOverMax"));
    }

    void textThatXmlCannotHoldIsLeftOut()
    {
        Chart c = comboChart();
        c.title.text = QStringLiteral("a\x01 b\x0B") + QChar(0xFFFE) + QStringLiteral("c");
        c.plots[0].series[0].name = QStringLiteral("x\x02y");
        c.plots[0].series[0].nameRef.clear();
        Chart r;
        QString err;
        QVERIFY2(readChart(writeChartPart(c), defaultTheme(), ColorMap(), &r, &err), qPrintable(err));
        QCOMPARE(r.title.text, QStringLiteral("a bc"));
        QCOMPARE(r.plots[0].series[0].name, QStringLiteral("xy"));
    }
};

JP_TEST_CLASS(OfficeChartWriteTests)
#include "tst_office_chartwrite.moc"
