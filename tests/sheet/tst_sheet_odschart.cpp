// Tests of the charts of a spreadsheet in the OpenDocument form (libs/office/sheet/odschart.h): each kind of chart written to an .ods (a frame with an embedded chart object, `Object N/content.xml`)
// and read back keeps its kind, series with their cell ranges, categories, titles, legend, axes, labels, and colors; a chart another program wrote is read; what a chart may be is bounded.
// Every file is built in memory.
#include "drawinghelpers.h"
#include "odshelpers.h"

#include "io/zip.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "office/package.h"
#include "office/theme.h"
#include "sheet/chartedit.h"
#include "sheet/drawing.h"
#include "sheet/odschart.h"
#include "sheet/odsdraw.h"
#include "sheet/oldsave.h"
#include "sheet/xlsxsave.h"

#include <QDomDocument>
#include <QRegularExpression>
#include <functional>

namespace {

using namespace drawtest;
using jp::office::Chart;
using jp::office::ChartPlot;
using jp::office::ChartType;

// Turns the writer's test-only switch on for the scope and always turns it off again, even when a check fails.
struct OneKindOnePlotScope {
    OneKindOnePlotScope() { jp::office::sheet::odschart::setOneKindOnePlotForTest(true); }
    ~OneKindOnePlotScope() { jp::office::sheet::odschart::setOneKindOnePlotForTest(false); }
    OneKindOnePlotScope(const OneKindOnePlotScope &) = delete;
    OneKindOnePlotScope &operator=(const OneKindOnePlotScope &) = delete;
};

QByteArray sheetWithChart(const QString &anchors, const QByteArray &chart)
{
    return bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rId1"), 1, chart)});
}

struct Saved {
    QByteArray ods;
    QMap<QString, QByteArray> parts;
    jp::office::sheet::CopyReport report;
};

bool saveAsOds(const QByteArray &xlsx, Saved *s, QString *why)
{
    Package package;
    Workbook wb;
    if (!package.readLazy(xlsx, why) || !wb.open(package, why)) return false;
    if (!saveOds(wb, &s->ods, &s->report, why)) return false;
    return jp::readZip(s->ods, s->parts);
}

// What an .ods comes to as the .xlsx a save of it makes: its package, and the charts and drawing objects in it.
struct Back {
    QByteArray xlsx;
    Package package;
    Workbook book;
    SheetDrawing drawing;
    QVector<Chart> charts;
    Sheet sheet;
};

bool readBack(const QByteArray &ods, Back *b, QString *why, const Limits &limits = Limits())
{
    Workbook wb;
    if (!openBytes(ods, QStringLiteral("c.ods"), &wb, why, limits)) return false;
    if (!wb.readSheet(0, &b->sheet)) {
        *why = b->sheet.error;
        return false;
    }
    if (!saveXlsx(wb, SaveChanges(), &b->xlsx, why)) return false;
    if (!b->package.readLazy(b->xlsx, why) || !b->book.open(b->package, why)) return false;
    const QString part = drawingPartOf(b->package, b->book.info().sheets.value(0).part);
    if (part.isEmpty()) {
        *why = QStringLiteral("no drawing");
        return true;
    }
    if (!readDrawing(b->package, part, &b->drawing, why)) return false;
    for (const DrawingObject &o : std::as_const(b->drawing.objects)) {
        if (o.kind != ObjectKind::Chart) continue;
        Chart c;
        if (!jp::office::readChart(b->package.part(o.chartPart), jp::office::defaultTheme(), jp::office::ColorMap(), &c, why)) return false;
        b->charts.append(c);
    }
    return true;
}

Chart modelOf(const QByteArray &part)
{
    Chart c;
    QString why;
    jp::office::readChart(part, jp::office::defaultTheme(), jp::office::ColorMap(), &c, &why);
    return c;
}

QVector<SeriesSpec> twoSeries()
{
    return {SeriesSpec{QStringLiteral("Sheet1!$B$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("East"), {"Q1", "Q2", "Q3"}, {10, 20, 30}, QString()},
            SeriesSpec{QStringLiteral("Sheet1!$C$1"), QStringLiteral("Sheet1!$A$2:$A$4"), QStringLiteral("Sheet1!$C$2:$C$4"), QStringLiteral("West"), {"Q1", "Q2", "Q3"}, {5, 10, 15}, QString()}};
}

// The chart of the kind through an .ods and back, compared with the model it began as.
void roundTrip(const QString &kind, const QString &title, QByteArray part = QByteArray())
{
    if (part.isEmpty()) part = chartPart(kind, twoSeries(), title);
    const QString anchors = twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales")), QString(), 1000, 2000, 3000, 4000);
    Saved s;
    QString why;
    QVERIFY2(saveAsOds(sheetWithChart(anchors, part), &s, &why), qPrintable(why));
    const QByteArray content = s.parts.value(QStringLiteral("content.xml"));
    QVERIFY2(content.contains("<draw:object"), "no chart object in content.xml");
    QVERIFY2(s.parts.contains(QStringLiteral("Object 1/content.xml")), qPrintable(QStringList(s.parts.keys()).join(QLatin1Char('|'))));
    QVERIFY(s.parts.value(QStringLiteral("Object 1/content.xml")).contains("<chart:chart"));
    QVERIFY(s.parts.value(QStringLiteral("META-INF/manifest.xml")).contains("Object 1/content.xml"));
    QVERIFY(!s.report.notKept.contains(QStringLiteral("charts")));
    Back b;
    QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
    QCOMPARE(b.charts.size(), 1);
    const Chart before = modelOf(part), &after = b.charts[0];
    QCOMPARE(int(after.type()), int(before.type()));
    QCOMPARE(after.plots.size(), before.plots.size());
    QCOMPARE(after.plots[0].series.size(), before.plots[0].series.size());
    QCOMPARE(after.title.text, before.title.text);
    QCOMPARE(after.legend.shown, before.legend.shown);
    QCOMPARE(after.legend.position, before.legend.position);
    for (int i = 0; i < before.plots[0].series.size(); ++i) {
        const auto &x = before.plots[0].series[i], &y = after.plots[0].series[i];
        QCOMPARE(y.name, x.name);
        QCOMPARE(y.nameRef, x.nameRef);
        QCOMPARE(y.valueRef, x.valueRef);
        QCOMPARE(y.categoryRef, x.categoryRef);
        QCOMPARE(y.values, x.values);
        QCOMPARE(y.categories, x.categories);
        if (before.type() == ChartType::Scatter) QCOMPARE(y.xRef, x.xRef);
    }
    QCOMPARE(b.drawing.objects.size(), 1);
    const DrawingAnchor &a = b.drawing.objects[0].anchor;
    QCOMPARE(int(a.kind), int(AnchorKind::TwoCell));
    QCOMPARE(int(a.from.col), 1);
    QCOMPARE(int(a.from.row), 5);
    QCOMPARE(int(a.to.col), 6);
    QCOMPARE(int(a.to.row), 20);
    QVERIFY(std::abs(a.from.colOff - 1000) <= 3);
    QVERIFY(std::abs(a.to.rowOff - 4000) <= 3);
    QCOMPARE(b.drawing.objects[0].name, QStringLiteral("Sales"));
}

QString textOfTitle(const Chart &c) { return c.title.text; }

// A chart document of the standard's own elements: `plot` inside the plot area, `styles` as automatic styles, of the class, and `table` after the plot area.
QByteArray miniChart(const QString &cls, const QString &plot, const QString &styles = QString(), const QString &table = QString())
{
    return (QStringLiteral("<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
                           "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" "
                           "xmlns:chart=\"urn:oasis:names:tc:opendocument:xmlns:chart:1.0\"><office:automatic-styles>%3</office:automatic-styles><office:body><office:chart><chart:chart chart:class=\"%1\" svg:width=\"5cm\" svg:height=\"4cm\">"
                           "<chart:plot-area chart:style-name=\"p1\">%2</chart:plot-area>%4</chart:chart></office:chart></office:body></office:document-content>")
                .arg(cls, plot, styles, table)).toUtf8();
}

// An .ods with `frames` frames of charts that name Object 1, on sheets called `names`, and `inside` more shapes in each sheet.
QByteArray odsWithObject(const QByteArray &object, int frames, const QStringList &names = {QStringLiteral("S")}, const QString &inside = QString())
{
    QString shape;
    for (int i = 0; i < frames; ++i) shape += QStringLiteral("<draw:frame draw:name=\"C%1\" svg:width=\"1in\" svg:height=\"1in\" svg:x=\"0in\" svg:y=\"0in\"><draw:object xlink:href=\"./Object 1\"/></draw:frame>").arg(i);
    QString tables;
    for (const QString &n : names)
        tables += QStringLiteral("<table:table table:name=\"%1\"><table:shapes>%2%3</table:shapes><table:table-column table:number-columns-repeated=\"3\"/>"
                                 "<table:table-row><table:table-cell office:value-type=\"float\" office:value=\"7\"/></table:table-row></table:table>").arg(n, shape, inside);
    return buildOds(contentXml(tables), QString(), QByteArray(), {{QStringLiteral("Object 1/content.xml"), object}});
}

QString allNotes(const Saved &s) { return s.report.notKept.join(QLatin1Char('|')) + QLatin1Char('|') + s.report.trimmed.join(QLatin1Char('|')); }

// A line chart of the two series with the parts between the series and the data table as `change` sets them, saved as an .ods (the chart's own document is `xml`) and read back from the .xlsx its reopening comes to.
bool throughOds(void (*change)(Chart *), Chart *before, Chart *after, QByteArray *xml, QString *why)
{
    Chart c = modelOf(chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Parts")));
    change(&c);
    const QByteArray part = jp::office::writeChartPart(c);
    *before = modelOf(part);
    Saved s;
    if (!saveAsOds(sheetWithChart(twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales"))), part), &s, why)) return false;
    *xml = s.parts.value(QStringLiteral("Object 1/content.xml"));
    Back b;
    if (!readBack(s.ods, &b, why)) return false;
    if (b.charts.size() != 1) {
        *why = QStringLiteral("charts: %1").arg(b.charts.size());
        return false;
    }
    *after = b.charts[0];
    return true;
}

// A chart document of another program's form for a line chart: `inPlot` after the series in the plot area, `beforePlot` between the legend and the plot area, `styles` as automatic styles.
Chart readOfOtherForm(const QString &inPlot, const QString &beforePlot, const QString &styles, const QString &afterPlot = QString(), QStringList *notes = nullptr, const QString &seriesClass = QStringLiteral("chart:line"))
{
    const QString plot = QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
                                        "<chart:series chart:values-cell-range-address=\"local-table.B1:local-table.B3\" chart:class=\"%1\"/>").arg(seriesClass) + inPlot;
    const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows>"
                                         "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>a</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"3\"/></table:table-row>"
                                         "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>b</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"1\"/></table:table-row>"
                                         "</table:table-rows></table:table>");
    QByteArray doc = miniChart(QStringLiteral("chart:line"), plot, styles, table);
    doc.replace("<office:document-content ", "<office:document-content xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\" xmlns:jo=\"urn:jeffoffice:odf-extension\" ");
    doc.replace("<chart:plot-area", (beforePlot).toUtf8() + "<chart:plot-area");
    doc.replace("</chart:chart>", afterPlot.toUtf8() + "</chart:chart>");
    jp::office::sheet::ods::StyleStore store;
    QString why;
    Chart back;
    if (!jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why) || !jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, notes)) qWarning("%s", qPrintable(why));
    return back;
}

// A chart model written as an OpenDocument chart and read back with no other step between (a plot of any kind may hold what the model holds).
Chart throughOdf(const Chart &c, QByteArray *xml)
{
    *xml = jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr);
    jp::office::sheet::ods::StyleStore store;
    QString why;
    Chart back;
    if (!jp::office::sheet::odschart::parseStyles(*xml, Limits(), &store, &why) || !jp::office::sheet::odschart::chartFromOdf(*xml, store, nullptr, &back, &why, nullptr)) qWarning("%s", qPrintable(why));
    return back;
}

// A chart read straight from the bytes of its own document (no sheet around it), with the notes it gave.
bool chartOfDocument(const QByteArray &doc, Chart *out, QString *why, QStringList *notes = nullptr)
{
    jp::office::sheet::ods::StyleStore store;
    return jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, why) && jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, out, why, notes);
}

} // namespace

class SheetOdsChartTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // The lines of a title stay lines.
    void aTitleOfTwoLinesSurvivesInAnOds()
    {
        Chart c = modelOf(chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Sales")));
        c.title.present = true;
        c.title.text = QStringLiteral("Sales\nin 2025");
        jp::office::sheet::ods::StyleStore store;
        QString why;
        const QByteArray doc = jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr);
        QVERIFY2(jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QStringList notes;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, &notes), qPrintable(why));
        QCOMPARE(back.title.text, c.title.text);
    }
    void aColumnChartSurvivesSaveAsOds() { roundTrip(QStringLiteral("barChart"), QStringLiteral("Sales by quarter")); }
    // A theme set in the session is the one a copy as .ods draws the chart's own colors from, not the one the package has from the last save.
    void aChartInACopyUsesTheThemeInForce()
    {
        jp::office::Theme before = jp::office::defaultTheme();
        before.colors[jp::office::Theme::Accent1] = QColor(0x11, 0x22, 0x33);
        jp::office::Theme after = before;
        after.colors[jp::office::Theme::Accent1] = QColor(0xCC, 0x44, 0x00);
        after.xml = jp::office::writeTheme(after);
        const QString anchors = twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales")));
        const QByteArray xlsx = bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rId1"), 1, chartPart(QStringLiteral("barChart"), twoSeries(), QStringLiteral("T")))}, QStringList(), QString(), QByteArray(), 0,
                                                jp::office::writeTheme(before));
        Package package;
        Workbook wb;
        QString why;
        QVERIFY2(package.readLazy(xlsx, &why) && wb.open(package, &why), qPrintable(why));
        QVERIFY(wb.setTheme(after));
        Saved s;
        QVERIFY2(saveOds(wb, &s.ods, &s.report, &why), qPrintable(why));
        QVERIFY(jp::readZip(s.ods, s.parts));
        QByteArray chart;
        for (auto it = s.parts.cbegin(); it != s.parts.cend(); ++it)
            if (it.key().endsWith(QLatin1String("/content.xml")) && it.key().startsWith(QLatin1String("Object"))) chart += it.value().toLower();
        QVERIFY2(!chart.isEmpty(), "no chart document");
        QVERIFY2(chart.contains("#cc4400"), "the chart does not have the color of the theme in force");
        QVERIFY2(!chart.contains("#112233"), "the chart has the color of the earlier theme");
    }
    // Our extension attributes have one namespace: the chart part declares the prefix with the same URI as the content part does.
    void theChartPartAndTheContentPartDeclareOneExtensionNamespace()
    {
        const QString anchors = twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales")), QString(), 1000, 2000, 3000, 4000);
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(sheetWithChart(anchors, chartPart(QStringLiteral("barChart"), twoSeries(), QStringLiteral("T"))), &s, &why), qPrintable(why));
        const auto declared = [](const QByteArray &xml) {
            const qsizetype at = xml.indexOf("xmlns:jo=\"");
            return at < 0 ? QByteArray() : xml.mid(at + 10, xml.indexOf('"', at + 10) - at - 10);
        };
        const QByteArray content = declared(s.parts.value(QStringLiteral("content.xml")));
        const QByteArray chart = declared(s.parts.value(QStringLiteral("Object 1/content.xml")));
        QCOMPARE(content, QByteArray("urn:jeffoffice:odf-extension"));
        QCOMPARE(chart, content);
    }
    void aLineChartSurvivesSaveAsOds() { roundTrip(QStringLiteral("lineChart"), QStringLiteral("Trend")); }
    void anAreaChartSurvivesSaveAsOds() { roundTrip(QStringLiteral("areaChart"), QStringLiteral("Totals")); }
    void aPieChartSurvivesSaveAsOds()
    {
        const QVector<SeriesSpec> one = {twoSeries()[0]};
        roundTrip(QStringLiteral("pieChart"), QStringLiteral("Share"), chartPart(QStringLiteral("pieChart"), one, QStringLiteral("Share")));
    }
    void aScatterChartSurvivesSaveAsOds()
    {
        QVector<SeriesSpec> xy = twoSeries();
        for (SeriesSpec &s : xy) {
            s.xRef = QStringLiteral("Sheet1!$B$2:$B$4");
            s.categories = {"1", "2", "3"};
        }
        roundTrip(QStringLiteral("scatterChart"), QStringLiteral("Plot"), chartPart(QStringLiteral("scatterChart"), xy, QStringLiteral("Plot")));
    }
    void aDoughnutChartSurvivesSaveAsOds()
    {
        QByteArray part = chartPart(QStringLiteral("pieChart"), {twoSeries()[0]}, QStringLiteral("Ring"));
        part.replace("<c:pieChart>", "<c:doughnutChart>").replace("</c:pieChart>", "<c:holeSize val=\"60\"/></c:doughnutChart>");
        roundTrip(QStringLiteral("doughnutChart"), QStringLiteral("Ring"), part);
    }

    // A radar chart is a radar in the open-document form, filled or not, and is read back as one.
    void aRadarChartSurvivesSaveAsOds()
    {
        roundTrip(QStringLiteral("radarChart"), QStringLiteral("Skills"));
        const struct { const char *style; const char *cls; bool filled, markers; } looks[] = {{"standard", "chart:radar", false, false}, {"marker", "chart:radar", false, true}, {"filled", "chart:filled-radar", true, false}};
        for (const auto &look : looks) {
            QByteArray part = chartPart(QStringLiteral("radarChart"), twoSeries(), QStringLiteral("Skills"));
            part.replace("<c:radarStyle val=\"marker\"/>", QByteArray("<c:radarStyle val=\"") + look.style + "\"/>");
            if (look.filled) part.replace("<c:spPr>", "<c:spPr><a:solidFill><a:srgbClr val=\"336699\"/></a:solidFill>");
            Saved s;
            QString why;
            QVERIFY2(saveAsOds(sheetWithChart(twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales"))), part), &s, &why), qPrintable(why));
            const QByteArray object = s.parts.value(QStringLiteral("Object 1/content.xml"));
            QVERIFY2(object.contains(QByteArray("chart:class=\"") + look.cls + "\""), look.style);
            QCOMPARE(object.contains("chart:filled-radar"), look.filled);
            // the symbols are said for every look: none for the plain and the filled, automatic for the one with markers
            QCOMPARE(object.contains("chart:symbol-type=\"automatic\""), look.markers);
            QVERIFY2(object.contains("chart:symbol-type=\"none\"") == !look.markers, look.style);
            Back b;
            QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
            QCOMPARE(b.charts.size(), 1);
            QCOMPARE(int(b.charts[0].type()), int(ChartType::Radar));
            QCOMPARE(b.charts[0].plots[0].filled, look.filled);
            if (!look.filled) QCOMPARE(b.charts[0].plots[0].markers, look.markers);
            QCOMPARE(int(b.charts[0].plots[0].series.size()), 2);
        }
    }
    // A chart of another program, drawn as a radar by its class, is read as one (it was a column chart of its values before).
    void aRadarChartOfAnotherProgramIsRead()
    {
        for (const char *cls : {"chart:radar", "chart:filled-radar"}) {
            const QString plot = QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
                                                "<chart:series chart:values-cell-range-address=\"local-table.B1:local-table.B3\" chart:class=\"%1\"/>").arg(QLatin1String(cls));
            const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows>"
                                                 "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>a</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"3\"/></table:table-row>"
                                                 "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>b</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"1\"/></table:table-row>"
                                                 "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>c</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"2\"/></table:table-row>"
                                                 "</table:table-rows></table:table>");
            const QByteArray doc = miniChart(QLatin1String(cls), plot, QString(), table);
            jp::office::sheet::ods::StyleStore store;
            QString why;
            QVERIFY2(jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why), qPrintable(why));
            Chart back;
            QVERIFY2(jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, nullptr), qPrintable(why));
            QCOMPARE(int(back.plots.size()), 1);
            QCOMPARE(int(back.plots[0].type), int(ChartType::Radar));
            QCOMPARE(back.plots[0].filled, QLatin1String(cls) == QLatin1String("chart:filled-radar"));
            QCOMPARE(back.plots[0].series[0].values, (QVector<double>{3, 1, 2}));
        }
    }

    // A radar of another program has markers only when it says so (the plain and the filled say "none", the one with markers says "automatic"; one that says nothing has none), and "ignore" is
    // the setting that joins the points across empty cells.
    void aRadarChartOfAnotherProgramHasMarkersOnlyWhenItSaysSo()
    {
        const struct { const char *symbol; bool markers; } cases[] = {{"none", false}, {"automatic", true}, {"", false}};
        for (const auto &c : cases) {
            const QString symbol = *c.symbol ? QStringLiteral(" chart:symbol-type=\"%1\"").arg(QLatin1String(c.symbol)) : QString();
            const QString styles = QStringLiteral("<style:style style:name=\"s1\" style:family=\"chart\"><style:chart-properties%1/></style:style>"
                                                  "<style:style style:name=\"p1\" style:family=\"chart\"><style:chart-properties chart:treat-empty-cells=\"ignore\"/></style:style>").arg(symbol);
            const QString plot = QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
                                                "<chart:series chart:values-cell-range-address=\"local-table.B1:local-table.B3\" chart:class=\"chart:radar\" chart:style-name=\"s1\"/>");
            const QByteArray doc = miniChart(QStringLiteral("chart:radar"), plot, styles);
            jp::office::sheet::ods::StyleStore store;
            QString why;
            QVERIFY2(jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why), qPrintable(why));
            Chart back;
            QVERIFY2(jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, nullptr), qPrintable(why));
            QCOMPARE(int(back.plots.size()), 1);
            QCOMPARE(back.plots[0].markers, c.markers);
            QCOMPARE(back.blanksAs, QStringLiteral("span"));
        }
    }

    // A bubble chart is a bubble chart in the open-document form: its sizes are the series' values and its two domains are x, then y (as the reference program writes it); read back with the same x, y, and sizes (a blank stays blank), the
    // 3-D effect and the settings that form has no place for are told as not kept, and a bubble chart of another program is read by its class.
    void aBubbleChartSurvivesSaveAsOds()
    {
        QVector<jp::office::ChartSeries> series;
        for (int i = 0; i < 2; ++i) {
            jp::office::ChartSeries x;
            x.name = QStringLiteral("S%1").arg(i);
            x.values = {3.0 + i, 6.0, 2.0};
            x.xValues = {1, 2.5 + i, 4};
            x.sizes = {10.0 * (i + 1), std::numeric_limits<double>::quiet_NaN(), -30};
            series << x;
        }
        for (const bool shaded : {false, true}) {
            jp::office::Chart made = jp::office::sheet::chartFromSeries(series, QVector<jp::office::sheet::SeriesKind>(2, {shaded ? jp::office::sheet::ChartKind::Bubble3D : jp::office::sheet::ChartKind::Bubble, false}), jp::office::defaultTheme());
            made.plots[0].series[0].labels.bubbleSize = true;
            if (shaded) made.plots[0].bubbleScale = 150, made.plots[0].showNegBubbles = true, made.plots[0].sizeAsWidth = true;
            Saved s;
            QString why;
            QVERIFY2(saveAsOds(sheetWithChart(twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales"))), writeChartPart(made)), &s, &why), qPrintable(why));
            const QByteArray content = s.parts.value(QStringLiteral("Object 1/content.xml"));
            QVERIFY(content.contains("chart:class=\"chart:bubble\""));
            QCOMPARE(content.count("<chart:domain"), 4);   // (two for each series)
            // the first series' lists: the first domain is its x column, the second its y column, and the values are the sizes (columns B, C, and D of the table that holds them)
            const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("<chart:series chart:values-cell-range-address=\"([^\"]*)\"[^>]*><chart:domain table:cell-range-address=\"([^\"]*)\"/><chart:domain table:cell-range-address=\"([^\"]*)\"/>")).match(QString::fromUtf8(content));
            QVERIFY(m.hasMatch());
            QVERIFY2(m.captured(2).contains(QLatin1Char('B')) && m.captured(3).contains(QLatin1Char('C')) && m.captured(1).contains(QLatin1Char('D')), qPrintable(m.captured(1) + "|" + m.captured(2) + "|" + m.captured(3)));
            QVERIFY(content.contains("chart:three-dimensional=\"false\"") || !content.contains("chart:three-dimensional=\"true\""));   // (the 3-D look is not kept)
            Back b;
            QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
            QCOMPARE(b.charts.size(), 1);
            const ChartPlot &p = b.charts[0].plots[0];
            QVERIFY(p.bubbles && !p.lines && p.type == ChartType::Scatter);
            QCOMPARE(int(p.series.size()), 2);
            for (int i = 0; i < 2; ++i) {
                QCOMPARE(p.series[i].values, series[i].values);
                QCOMPARE(p.series[i].xValues, series[i].xValues);
                QCOMPARE(p.series[i].sizes.size(), 3);
                QCOMPARE(p.series[i].sizes[0], series[i].sizes[0]);
                QVERIFY(std::isnan(p.series[i].sizes[1]));
                QCOMPARE(p.series[i].sizes[2], -30.0);
            }
            QVERIFY(p.series[0].labels.bubbleSize && !p.series[0].labels.value);   // (this format's value of a bubble is its size)
            const QString told = s.report.notKept.join(QLatin1Char('|'));
            QCOMPARE(told.contains(QStringLiteral("3-D effect of bubble charts")), shaded);
            QCOMPARE(told.contains(QStringLiteral("size scale, negative bubbles, and size as width")), shaded);
            QVERIFY(!s.report.notKept.contains(QStringLiteral("charts")));
        }
        // by its class alone, in a chart of the reference program's own kind: x in the first domain, y in the second, the sizes the values
        const QString plot = QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
                                            "<chart:series chart:values-cell-range-address=\"local-table.D1:local-table.D3\" chart:class=\"chart:bubble\">"
                                            "<chart:domain table:cell-range-address=\"local-table.B1:local-table.B3\"/><chart:domain table:cell-range-address=\"local-table.C1:local-table.C3\"/></chart:series>");
        const QString cell = QStringLiteral("<table:table-cell office:value-type=\"float\" office:value=\"%1\"><text:p>%1</text:p></table:table-cell>");
        QString rows;
        for (int r = 0; r < 3; ++r) rows += QStringLiteral("<table:table-row><table:table-cell office:value-type=\"string\"><text:p>c%1</text:p></table:table-cell>%2%3%4</table:table-row>").arg(r).arg(cell.arg(r + 1), cell.arg(20 + r), cell.arg(100 * (r + 1)));
        const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows>") + rows + QStringLiteral("</table:table-rows></table:table>");
        const QByteArray doc = miniChart(QStringLiteral("chart:bubble"), plot, QString(), table);
        jp::office::sheet::ods::StyleStore store;
        QString why;
        QVERIFY2(jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, nullptr), qPrintable(why));
        QVERIFY(back.plots[0].bubbles);
        QCOMPARE(back.plots[0].series[0].xValues, (QVector<double>{1, 2, 3}));
        QCOMPARE(back.plots[0].series[0].values, (QVector<double>{20, 21, 22}));
        QCOMPARE(back.plots[0].series[0].sizes, (QVector<double>{100, 200, 300}));
        QCOMPARE(int(back.axes[0].kind), int(ChartAxis::Value));
    }

    // Fact 6: the reference program's own open-document bubble chart (three series sharing the x column, each with its y column and its sizes, the cells named with the sheet's name and no table kept in the chart):
    // values are the sizes, the first domain is x, the second is y, the label is the y header; and the 3-D look is not in the file. Fails when off: yes (the old reader took the first domain for y).
    void theReferenceProgramsOwnBubbleSeriesAreReadWithXThenYAndSizesAsValues()
    {
        QString plot = QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"><chart:grid chart:class=\"major\"/></chart:axis><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"><chart:grid chart:class=\"major\"/></chart:axis>");
        const char *cols[][3] = {{"B", "C", "A"}, {"D", "E", "A"}, {"F", "G", "A"}};   // (y, sizes, x)
        for (const auto &c : cols)
            plot += QStringLiteral("<chart:series chart:label-cell-address=\"Sheet1.$%1$1\" chart:values-cell-range-address=\"Sheet1.$%2$2:.$%2$6\" chart:class=\"chart:bubble\" chart:attached-axis=\"primary-y\">"
                                   "<chart:domain table:cell-range-address=\"Sheet1.$%3$2:.$%3$6\"/><chart:domain table:cell-range-address=\"Sheet1.$%1$2:.$%1$6\"/><chart:data-point chart:repeated=\"5\"/></chart:series>")
                        .arg(QLatin1String(c[0]), QLatin1String(c[1]), QLatin1String(c[2]));
        const QByteArray doc = miniChart(QStringLiteral("chart:bubble"), plot);
        jp::office::sheet::ods::StyleStore store;
        QString why;
        QVERIFY2(jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, nullptr), qPrintable(why));
        QVERIFY(back.plots[0].bubbles && !back.plots[0].lines);
        QCOMPARE(int(back.plots[0].series.size()), 3);
        const char *y[] = {"$B$2:$B$6", "$D$2:$D$6", "$F$2:$F$6"}, *sz[] = {"$C$2:$C$6", "$E$2:$E$6", "$G$2:$G$6"};
        for (int i = 0; i < 3; ++i) {
            const ChartSeries &s = back.plots[0].series[i];
            QCOMPARE(s.xRef, QStringLiteral("Sheet1!$A$2:$A$6"));
            QCOMPARE(s.valueRef, QStringLiteral("Sheet1!") + QLatin1String(y[i]));
            QCOMPARE(s.sizeRef, QStringLiteral("Sheet1!") + QLatin1String(sz[i]));
        }
        QVERIFY(!back.plots[0].series[0].bubble3D);
    }

    // A stock chart is a stock chart in the open-document form (high-low-close, and open-high-low-close with its bars) and is read back as one; a stock chart of another program is read by its class.
    void aStockChartSurvivesSaveAsOds()
    {
        for (const int count : {3, 4}) {
            QVector<SeriesSpec> series = twoSeries();
            while (series.size() < count) {
                SeriesSpec more = series[0];
                more.name = QStringLiteral("Third%1").arg(series.size());
                more.nameRef = QStringLiteral("Sheet1!$%1$1").arg(QChar(char('B' + int(series.size()))));
                more.valRef = QStringLiteral("Sheet1!$%1$2:$%1$4").arg(QChar(char('B' + int(series.size()))));
                series << more;
            }
            QByteArray part = chartPart(QStringLiteral("stockChart"), series, QStringLiteral("Prices"));
            part.replace("<c:axId val=\"111\"/><c:axId val=\"222\"/></c:stockChart>",
                         QByteArray("<c:hiLowLines/>") + (count == 4 ? "<c:upDownBars><c:gapWidth val=\"150\"/></c:upDownBars>" : "") + "<c:axId val=\"111\"/><c:axId val=\"222\"/></c:stockChart>");
            Saved s;
            QString why;
            QVERIFY2(saveAsOds(sheetWithChart(twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales"))), part), &s, &why), qPrintable(why));
            QVERIFY(s.parts.value(QStringLiteral("Object 1/content.xml")).contains("chart:class=\"chart:stock\""));
            Back b;
            QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
            QCOMPARE(b.charts.size(), 1);
            QCOMPARE(int(chartStockForm(b.charts[0])), int(count == 4 ? ChartStockForm::OpenHighLowClose : ChartStockForm::HighLowClose));
            QVERIFY(b.charts[0].plots[0].stock && b.charts[0].plots[0].hiLowLines);
            QCOMPARE(b.charts[0].plots[0].upDownBars, count == 4);
            QCOMPARE(int(b.charts[0].plots[0].series.size()), count);
        }
        // by its class alone, in a chart of another program
        const QString plot = QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
                                            "<chart:series chart:values-cell-range-address=\"local-table.B1:local-table.B3\" chart:class=\"chart:stock\"/>"
                                            "<chart:series chart:values-cell-range-address=\"local-table.C1:local-table.C3\" chart:class=\"chart:stock\"/>"
                                            "<chart:series chart:values-cell-range-address=\"local-table.D1:local-table.D3\" chart:class=\"chart:stock\"/>");
        const QString cell = QStringLiteral("<table:table-cell office:value-type=\"float\" office:value=\"%1\"><text:p>%1</text:p></table:table-cell>");
        QString rows;
        for (int r = 0; r < 3; ++r) rows += QStringLiteral("<table:table-row><table:table-cell office:value-type=\"string\"><text:p>c%1</text:p></table:table-cell>%2%3%4</table:table-row>").arg(r).arg(cell.arg(3 - r), cell.arg(1 + r), cell.arg(2));
        const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows>") + rows + QStringLiteral("</table:table-rows></table:table>");
        const QByteArray doc = miniChart(QStringLiteral("chart:stock"), plot, QString(), table);
        jp::office::sheet::ods::StyleStore store;
        QString why;
        QVERIFY2(jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, nullptr), qPrintable(why));
        QCOMPARE(int(chartStockForm(back)), int(ChartStockForm::HighLowClose));
        QCOMPARE(back.plots[0].series[0].values, (QVector<double>{3, 2, 1}));
        // two series fit no form: the columns of their values, as before
        QString two = plot;
        two.remove(two.indexOf(QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.D1")), 1000);
        const QByteArray fewer = miniChart(QStringLiteral("chart:stock"), two, QString(), table);
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(fewer, store, nullptr, &back, &why, nullptr), qPrintable(why));
        QCOMPARE(int(chartStockForm(back)), int(ChartStockForm::None));
        QCOMPARE(int(back.plots[0].type), int(ChartType::Other));
    }

    // The volume forms keep their volume on a second axis that this format has no place for: saved, the chart is told so and opens as columns of its values, never half drawn as stock.
    void aStockChartWithVolumeInAnOdsIsDrawnAsColumns()
    {
        QVector<jp::office::ChartSeries> series;
        for (int i = 0; i < 4; ++i) {
            jp::office::ChartSeries x;
            x.name = QStringLiteral("S%1").arg(i);
            x.nameRef = QStringLiteral("Sheet1!$%1$1").arg(QChar('B' + i));
            x.categoryRef = QStringLiteral("Sheet1!$A$2:$A$4");
            x.valueRef = QStringLiteral("Sheet1!$%1$2:$%1$4").arg(QChar('B' + i));
            x.categories = {"Q1", "Q2", "Q3"};
            x.values = {1.0 + i, 2.0 + i, 3.0 + i};
            series << x;
        }
        const jp::office::Chart made = jp::office::sheet::chartFromSeries(series, QVector<jp::office::sheet::SeriesKind>(4, {jp::office::sheet::ChartKind::StockVHLC, false}), jp::office::defaultTheme());
        QCOMPARE(int(chartStockForm(made)), int(ChartStockForm::VolumeHighLowClose));
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(sheetWithChart(twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales"))), writeChartPart(made)), &s, &why), qPrintable(why));
        Back b;
        QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
        QCOMPARE(b.charts.size(), 1);
        for (const ChartPlot &p : b.charts[0].plots) QVERIFY(!p.stock);
        QCOMPARE(int(chartStockForm(b.charts[0])), int(ChartStockForm::None));
        int total = 0;
        for (const ChartPlot &p : b.charts[0].plots) total += int(p.series.size());
        QCOMPARE(total, 4);
        QVERIFY2(s.report.notKept.join(QLatin1Char('|')).contains(QStringLiteral("secondary axes")), qPrintable(s.report.notKept.join(QLatin1Char('|'))));
    }

    // A chart with a look: stacked horizontal bars, a series color and outline, titles on its axes, a scale with a least and greatest value, a number format, data labels, and a legend at the bottom.
    void aChartKeepsItsLookThroughAnOds()
    {
        QByteArray part = chartPart(QStringLiteral("barChart"), twoSeries(), QStringLiteral("Look"));
        part.replace("<c:barDir val=\"col\"/><c:grouping val=\"clustered\"/>", "<c:barDir val=\"bar\"/><c:grouping val=\"stacked\"/>");
        part.replace("<c:order val=\"0\"/>", "<c:order val=\"0\"/>");
        part.replace("<c:cat>", "<c:spPr><a:solidFill><a:srgbClr val=\"3366CC\"/></a:solidFill><a:ln w=\"19050\"><a:solidFill><a:srgbClr val=\"112233\"/></a:solidFill></a:ln></c:spPr><c:dLbls><c:showLegendKey val=\"0\"/><c:showVal val=\"1\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/></c:dLbls><c:cat>");
        part.replace("<c:legendPos val=\"r\"/>", "<c:legendPos val=\"b\"/>");
        part.replace("<c:axPos val=\"b\"/>", "<c:axPos val=\"b\"/><c:title><c:tx><c:rich><a:bodyPr/><a:p><a:r><a:t>Quarter</a:t></a:r></a:p></c:rich></c:tx></c:title>");
        part.replace("<c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"l\"/><c:majorGridlines/>",
                     "<c:scaling><c:orientation val=\"minMax\"/><c:max val=\"80\"/><c:min val=\"-5\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"l\"/><c:majorGridlines/>"
                     "<c:title><c:tx><c:rich><a:bodyPr/><a:p><a:r><a:t>Amount</a:t></a:r></a:p></c:rich></c:tx></c:title><c:numFmt formatCode=\"#,##0.00\" sourceLinked=\"0\"/>");
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), part), &s, &why), qPrintable(why));
        Back b;
        QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
        QCOMPARE(b.charts.size(), 1);
        const Chart before = modelOf(part), &after = b.charts[0];
        QVERIFY(before.plots[0].horizontal);
        QCOMPARE(after.plots[0].horizontal, true);
        QCOMPARE(int(after.plots[0].grouping), int(jp::office::ChartGrouping::Stacked));
        QCOMPARE(after.legend.position, QStringLiteral("b"));
        const auto &y = after.plots[0].series[0];
        QCOMPARE(y.color.name(), QStringLiteral("#3366cc"));
        QVERIFY(y.labels.value);
        QCOMPARE(y.outline.color.name(), QStringLiteral("#112233"));
        QVERIFY(std::abs(y.outline.width - 1.5) < 0.2);
        const jp::office::ChartAxis *value = nullptr, *category = nullptr;
        for (const auto &ax : after.axes) (ax.kind == jp::office::ChartAxis::Value ? value : category) = &ax;
        QVERIFY(value && category);
        QCOMPARE(value->title.text, QStringLiteral("Amount"));
        QCOMPARE(category->title.text, QStringLiteral("Quarter"));
        QVERIFY(!value->autoMax && !value->autoMin);
        QCOMPARE(value->max, 80.0);
        QCOMPARE(value->min, -5.0);
        QCOMPARE(value->format, QStringLiteral("#,##0.00"));
        QVERIFY(!value->formatLinked);
        QVERIFY(value->majorGridlines);
    }

    // Two charts on one sheet, and a chart beside a picture: each is its own object, in the order they are drawn.
    void severalChartsAndAPictureAreKept()
    {
        const QByteArray one = chartPart(QStringLiteral("barChart"), twoSeries(), QStringLiteral("First")), two = chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Second"));
        const QString anchors = twoCell(0, 6, 4, 14, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("One"))) + twoCell(5, 6, 9, 14, chartFrame(3, QStringLiteral("rId2"), QStringLiteral("Two")))
                                + twoCell(0, 0, 2, 2, pictureElement(4, QStringLiteral("rId3"), QStringLiteral("Pic")));
        const QByteArray xlsx = bookWithDrawing({dataSheet()}, drawingPart(anchors), {chartTarget(QStringLiteral("rId1"), 1, one), chartTarget(QStringLiteral("rId2"), 2, two), imageTarget(QStringLiteral("rId3"), 1, pngBytes(4, 4, QColor(1, 2, 3)))});
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(xlsx, &s, &why), qPrintable(why));
        QVERIFY(s.parts.contains(QStringLiteral("Object 1/content.xml")));
        QVERIFY(s.parts.contains(QStringLiteral("Object 2/content.xml")));
        Back b;
        QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
        QCOMPARE(b.drawing.objects.size(), 3);
        QCOMPARE(int(b.drawing.objects[0].kind), int(ObjectKind::Chart));
        QCOMPARE(int(b.drawing.objects[1].kind), int(ObjectKind::Chart));
        QCOMPARE(int(b.drawing.objects[2].kind), int(ObjectKind::Picture));
        QCOMPARE(textOfTitle(b.charts[0]), QStringLiteral("First"));
        QCOMPARE(textOfTitle(b.charts[1]), QStringLiteral("Second"));
        QCOMPARE(int(b.charts[1].type()), int(ChartType::Line));
    }

    // What a chart has that an .ods chart does not is named in the copy's report: trendlines and error bars of a series.
    void whatIsNotKeptOfAChartIsNamed()
    {
        // (a trendline and error bars are kept now: what is named is the fifth trendline of a series, which a series may not have)
        QByteArray part = chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Fitted"));
        QByteArray lines;
        for (int i = 0; i < 5; ++i) lines += "<c:trendline><c:trendlineType val=\"linear\"/></c:trendline>";
        part.replace("<c:cat>", lines + "<c:cat>");
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), part), &s, &why), qPrintable(why));
        const QString notes = s.report.notKept.join(QLatin1Char('|'));
        QVERIFY2(notes.contains(QLatin1String("trendlines of charts past the 4")), qPrintable(notes));
        // (the four that fit are in the file)
        Back b;
        QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
        QCOMPARE(int(b.charts[0].plots[0].series[0].trendlines.size()), 4);
    }

    // Typed-in amounts of custom error bars are written into the chart's own table and read again, in a spreadsheet's chart and as a chart on its own.
    void customErrorBarAmountsAreKept()
    {
        QByteArray part = chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Bars"));
        part.replace("<c:cat>", "<c:errBars><c:errDir val=\"y\"/><c:errBarType val=\"both\"/><c:errValType val=\"cust\"/><c:noEndCap val=\"0\"/>"
                                "<c:plus><c:numLit><c:ptCount val=\"2\"/><c:pt idx=\"0\"><c:v>1.5</c:v></c:pt><c:pt idx=\"1\"><c:v>2.5</c:v></c:pt></c:numLit></c:plus>"
                                "<c:minus><c:numLit><c:ptCount val=\"2\"/><c:pt idx=\"0\"><c:v>0.5</c:v></c:pt><c:pt idx=\"1\"><c:v>0.25</c:v></c:pt></c:numLit></c:minus></c:errBars><c:cat>");
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), part), &s, &why), qPrintable(why));
        QVERIFY2(!s.report.notKept.join(QLatin1Char('|')).contains(QLatin1String("error bars")), qPrintable(s.report.notKept.join(QLatin1Char('|'))));
        Back b;
        QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
        const auto &bars = b.charts[0].plots[0].series[0].errorBars;
        QCOMPARE(int(bars.size()), 1);
        QCOMPARE(bars[0].valueType, QStringLiteral("cust"));
        QCOMPARE(bars[0].plus, (QVector<double>{1.5, 2.5}));
        QCOMPARE(bars[0].minus, (QVector<double>{0.5, 0.25}));
    }

    // A chart's kept parts, and what a chart without trendlines and error bars says: nothing is added to a chart that has neither.
    // A chart read from an OpenDocument file has no style of one color: Reset on a series gives it the palette's color, a color, however many series the chart has.
    void resetOnAChartFromOpenDocumentGivesThePaletteColor()
    {
        Chart model = jp::office::blankChart(jp::office::defaultTheme());
        jp::office::ChartPlot plot;
        plot.type = ChartType::Line;
        for (int i = 0; i < 3; ++i) {
            jp::office::ChartSeries sr;
            sr.name = QStringLiteral("S%1").arg(i);
            sr.values << 1 << 3 << 2;
            sr.categories << "a" << "b" << "c";
            plot.series.append(sr);
        }
        model.plots.append(plot);
        const QByteArray document = jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, nullptr);
        jp::office::sheet::ods::StyleStore store;
        QString why;
        QVERIFY2(jp::office::sheet::odschart::parseStyles(document, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(document, store, nullptr, &back, &why, nullptr), qPrintable(why));
        QVERIFY(!back.styleBase.isValid());
        for (int k = 0; k < 3; ++k) {
            jp::office::sheet::ChartPartLook look = jp::office::sheet::partLookOf(back, jp::office::sheet::ChartPart::Series, k);
            look.fill = QColor(0x12, 0x34, 0x56);
            jp::office::sheet::setPartLook(&back, jp::office::sheet::ChartPart::Series, k, look);
            jp::office::sheet::resetPartToStyle(&back, jp::office::sheet::ChartPart::Series, k);
            const QColor got = jp::office::sheet::partLookOf(back, jp::office::sheet::ChartPart::Series, k).fill;
            QVERIFY(got.isValid());
            QCOMPARE(got.name(), (back.palette.isEmpty() ? QColor(0x44, 0x72, 0xC4) : back.palette[k % back.palette.size()]).name());
        }
    }

    void aChartWithNeitherTrendlinesNorErrorBarsIsWrittenAsBefore()
    {
        Chart model = jp::office::blankChart(jp::office::defaultTheme());
        jp::office::ChartPlot plot;
        plot.type = ChartType::Line;
        jp::office::ChartSeries sr;
        sr.name = QStringLiteral("S");
        sr.values << 1 << 3 << 2;
        sr.categories << "a" << "b" << "c";
        plot.series.append(sr);
        model.plots.append(plot);
        QStringList notes;
        const QByteArray document = jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, &notes);
        QVERIFY(notes.isEmpty());
        QVERIFY(!document.contains("regression-curve") && !document.contains("error-indicator") && !document.contains("error-category"));
        jp::office::sheet::ods::StyleStore store;
        QString why;
        QVERIFY2(jp::office::sheet::odschart::parseStyles(document, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(document, store, nullptr, &back, &why, nullptr), qPrintable(why));
        const jp::office::ChartSeries &read = back.plots[0].series[0];
        QCOMPARE(read.values, sr.values);
        QCOMPARE(read.categories, sr.categories);
        QVERIFY(read.trendlines.isEmpty() && read.errorBars.isEmpty());
    }

    // The amounts of error bars count against the chart's points: past them the bars are left out, written and read, and said.
    void errorBarAmountsCountAgainstTheChartsPoints()
    {
        auto manyPoints = [](int n) {
            QVector<double> v;
            for (int i = 0; i < n; ++i) v << double(i % 7);
            return v;
        };
        Chart model = jp::office::blankChart(jp::office::defaultTheme());
        jp::office::ChartPlot plot;
        plot.type = ChartType::Line;
        for (int k = 0; k < 3; ++k) {
            jp::office::ChartSeries sr;
            sr.name = QStringLiteral("S%1").arg(k);
            sr.values = manyPoints(jp::office::sheet::odschart::kMaxPoints);
            plot.series.append(sr);
        }
        auto custom = [&](int n) {
            jp::office::ChartErrorBars bars;
            bars.valueType = QStringLiteral("cust");
            bars.plus = manyPoints(n);
            bars.minus = manyPoints(n);
            return bars;
        };
        plot.series[2].errorBars.append(custom(50000));   // (300,000 points and 100,000 more: the whole of what a chart may hold)
        plot.series[2].errorBars.append(custom(50000));   // (past it)
        model.plots.append(plot);
        QStringList notes;
        const QByteArray document = jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, &notes);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("points past the 400000 a chart may have")), qPrintable(notes.join(QLatin1Char('|'))));
        QCOMPARE(int(document.count("<chart:error-indicator")), 1);
        // (a file that has more: each series names the same two ranges again; what is read is held to the same total)
        QByteArray many = document;
        const int at = many.indexOf("<chart:error-indicator");
        const QByteArray indicator = many.mid(at, many.indexOf("/>", at) + 2 - at);
        many.replace("</chart:series>", indicator + "</chart:series>");
        QVERIFY(many.count("<chart:error-indicator") > 1);
        jp::office::sheet::ods::StyleStore store;
        QString why;
        QVERIFY2(jp::office::sheet::odschart::parseStyles(many, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QStringList readNotes;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(many, store, nullptr, &back, &why, &readNotes), qPrintable(why));
        int bars = 0;
        for (const auto &sr : back.plots[0].series) bars += int(sr.errorBars.size());
        QCOMPARE(bars, 2);   // (the first two series and their bars use up the total: the third series' numbers and bars are past it)
        QVERIFY2(readNotes.join(QLatin1Char('|')).contains(QStringLiteral("points past")), qPrintable(readNotes.join(QLatin1Char('|'))));
    }

    // A standard deviation keeps its multiple, and a variance (which the model has no kind for) is left out with a word, not read as a deviation; a third bar of a series is said.
    void deviationMultipleKeptAndVarianceNamed()
    {
        Chart model = jp::office::blankChart(jp::office::defaultTheme());
        jp::office::ChartPlot plot;
        plot.type = ChartType::Line;
        jp::office::ChartSeries sr;
        sr.name = QStringLiteral("S");
        sr.values << 1 << 3 << 2;
        jp::office::ChartErrorBars dev;
        dev.valueType = QStringLiteral("stdDev");
        dev.value = 2.5;
        sr.errorBars.append(dev);
        jp::office::ChartErrorBars x = dev;
        x.direction = QStringLiteral("x");
        sr.errorBars.append(x);
        sr.errorBars.append(dev);
        plot.series.append(sr);
        model.plots.append(plot);
        QStringList notes;
        const QByteArray document = jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, &notes);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("error bars of charts past the 2")), qPrintable(notes.join(QLatin1Char('|'))));
        auto read = [&](const QByteArray &doc, QStringList *readNotes) {
            jp::office::sheet::ods::StyleStore store;
            QString why;
            [&] { QVERIFY2(jp::office::sheet::odschart::parseStyles(doc, Limits(), &store, &why), qPrintable(why)); }();
            Chart back;
            [&] { QVERIFY2(jp::office::sheet::odschart::chartFromOdf(doc, store, nullptr, &back, &why, readNotes), qPrintable(why)); }();
            return back;
        };
        const Chart back = read(document, nullptr);
        QCOMPARE(int(back.plots[0].series[0].errorBars.size()), 2);
        QCOMPARE(back.plots[0].series[0].errorBars[0].valueType, QStringLiteral("stdDev"));
        QCOMPARE(back.plots[0].series[0].errorBars[0].value, 2.5);
        QByteArray variance = document;
        variance.replace("chart:error-category=\"standard-deviation\"", "chart:error-category=\"variance\"");
        QStringList readNotes;
        const Chart other = read(variance, &readNotes);
        QCOMPARE(int(other.plots[0].series[0].errorBars.size()), 0);
        QVERIFY2(readNotes.join(QLatin1Char('|')).contains(QStringLiteral("variance")), qPrintable(readNotes.join(QLatin1Char('|'))));
    }

    // A chart that another program wrote (the standard's own elements, a series' cells on a sheet with a quoted name, styles by name): a frame in a cell, and one between two cells.
    void readsAChartAnotherProgramWrote()
    {
        const QString chart = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?><office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" "
            "xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:chart=\"urn:oasis:names:tc:opendocument:xmlns:chart:1.0\" "
            "xmlns:number=\"urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0\" office:version=\"1.2\"><office:automatic-styles>"
            "<number:number-style style:name=\"N2\"><number:number number:decimal-places=\"2\" number:min-integer-digits=\"1\" number:grouping=\"true\"/></number:number-style>"
            "<style:style style:name=\"ch1\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"none\" svg:stroke-color=\"#b3b3b3\" draw:fill-color=\"#ffffff\"/></style:style>"
            "<style:style style:name=\"ch2\" style:family=\"chart\"><style:text-properties fo:font-size=\"13pt\" fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"ch3\" style:family=\"chart\"><style:chart-properties chart:vertical=\"false\" chart:stacked=\"false\" chart:gap-width=\"100\" chart:overlap=\"-10\"/></style:style>"
            "<style:style style:name=\"ch4\" style:family=\"chart\" style:data-style-name=\"N2\"><style:chart-properties chart:minimum=\"0\" chart:maximum=\"100\" chart:interval-major=\"20\" chart:logarithmic=\"false\" chart:link-data-style-to-source=\"false\"/></style:style>"
            "<style:style style:name=\"ch5\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-width=\"0.05cm\" svg:stroke-color=\"#00ff00\" draw:fill=\"solid\" draw:fill-color=\"#ff3300\"/>"
            "<style:chart-properties chart:data-label-number=\"value\"/></style:style>"
            "</office:automatic-styles><office:body><office:chart>"
            "<chart:chart svg:width=\"12cm\" svg:height=\"8cm\" chart:class=\"chart:bar\" chart:style-name=\"ch1\">"
            "<chart:title svg:x=\"4cm\" svg:y=\"0.3cm\" chart:style-name=\"ch2\"><text:p>Revenue</text:p></chart:title>"
            "<chart:legend chart:legend-position=\"top\" style:legend-expansion=\"high\"/>"
            "<chart:plot-area chart:style-name=\"ch3\" table:cell-range-address=\"'My Data'.A1:'My Data'.B4\" chart:data-source-has-labels=\"both\">"
            "<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"><chart:title><text:p>Month</text:p></chart:title><chart:categories table:cell-range-address=\"'My Data'.A2:'My Data'.A4\"/></chart:axis>"
            "<chart:axis chart:dimension=\"y\" chart:name=\"primary-y\" chart:style-name=\"ch4\"><chart:grid chart:class=\"major\"/></chart:axis>"
            "<chart:series chart:values-cell-range-address=\"'My Data'.B2:'My Data'.B4\" chart:label-cell-address=\"'My Data'.B1\" chart:class=\"chart:bar\" chart:style-name=\"ch5\"><chart:data-point chart:repeated=\"3\"/></chart:series>"
            "<chart:wall chart:style-name=\"ch1\"/></chart:plot-area>"
            "<table:table table:name=\"local-table\"><table:table-header-columns><table:table-column/></table:table-header-columns><table:table-columns><table:table-column/></table:table-columns>"
            "<table:table-header-rows><table:table-row><table:table-cell/><table:table-cell office:value-type=\"string\"><text:p>Sales</text:p></table:table-cell></table:table-row></table:table-header-rows>"
            "<table:table-rows>"
            "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>Jan</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"10\"/></table:table-row>"
            "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>Feb</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"40\"/></table:table-row>"
            "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>Mar</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"25\"/></table:table-row>"
            "</table:table-rows></table:table></chart:chart></office:chart></office:body></office:document-content>");
        const QString shapes = QStringLiteral("<draw:frame draw:name=\"Rev\" draw:z-index=\"0\" svg:width=\"3in\" svg:height=\"2in\" svg:x=\"1in\" svg:y=\"0.5in\" table:end-cell-address=\"'My Data'.D8\" table:end-x=\"0.2in\" table:end-y=\"0.1in\">"
                                              "<draw:object xlink:href=\"./Object 1\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/><svg:title>Revenue chart</svg:title><svg:desc>Bars by month</svg:desc></draw:frame>");
        const QString body = QStringLiteral("<table:table table:name=\"My Data\"><table:shapes>%1</table:shapes><table:table-column table:number-columns-repeated=\"10\"/>"
                                            "<table:table-row table:number-rows-repeated=\"10\"><table:table-cell table:number-columns-repeated=\"10\"/></table:table-row></table:table>").arg(shapes);
        const QByteArray ods = buildOds(contentXml(body), QString(), QByteArray(), {{QStringLiteral("Object 1/content.xml"), chart.toUtf8()}});
        Workbook probe;
        QString why;
        QVERIFY2(openBytes(ods, QStringLiteral("lo.ods"), &probe, &why), qPrintable(why));
        QVERIFY2(!probe.skippedFeatures().contains(QStringLiteral("charts")), qPrintable(probe.skippedFeatures().join(QLatin1Char('|'))));
        Back b;
        QVERIFY2(readBack(ods, &b, &why), qPrintable(why));
        QCOMPARE(b.charts.size(), 1);
        const Chart &c = b.charts[0];
        QCOMPARE(int(c.type()), int(ChartType::Bar));
        QCOMPARE(c.title.text, QStringLiteral("Revenue"));
        QVERIFY(c.legend.shown);
        QCOMPARE(c.legend.position, QStringLiteral("t"));
        QCOMPARE(c.plots[0].gapWidth, 100);
        QCOMPARE(c.plots[0].overlap, -10);
        QCOMPARE(c.plots[0].series.size(), 1);
        const auto &sr = c.plots[0].series[0];
        QCOMPARE(sr.valueRef, QStringLiteral("'My Data'!$B$2:$B$4"));
        QCOMPARE(sr.categoryRef, QStringLiteral("'My Data'!$A$2:$A$4"));
        QCOMPARE(sr.nameRef, QStringLiteral("'My Data'!$B$1"));
        QCOMPARE(sr.name, QStringLiteral("Sales"));
        QCOMPARE(sr.values, (QVector<double>{10, 40, 25}));
        QCOMPARE(sr.categories, (QStringList{"Jan", "Feb", "Mar"}));
        QCOMPARE(sr.color.name(), QStringLiteral("#ff3300"));
        QVERIFY(sr.labels.value);
        const jp::office::ChartAxis *value = nullptr, *category = nullptr;
        for (const auto &ax : c.axes) (ax.kind == jp::office::ChartAxis::Value ? value : category) = &ax;
        QVERIFY(value && category);
        QCOMPARE(category->title.text, QStringLiteral("Month"));
        QCOMPARE(value->min, 0.0);
        QCOMPARE(value->max, 100.0);
        QCOMPARE(value->majorUnit, 20.0);
        QCOMPARE(value->format, QStringLiteral("#,##0.00"));
        QCOMPARE(b.drawing.objects.size(), 1);
        QCOMPARE(b.drawing.objects[0].name, QStringLiteral("Rev"));
        QCOMPARE(int(b.drawing.objects[0].anchor.kind), int(AnchorKind::TwoCell));
        QCOMPARE(int(b.drawing.objects[0].anchor.from.col), 1);
        QCOMPARE(int(b.drawing.objects[0].anchor.to.col), 3);
        QCOMPARE(int(b.drawing.objects[0].anchor.to.row), 7);
    }

    // A chart's cells name a sheet by the name the document gave it, and a sheet whose name the .xlsx form does not allow is renamed when the file is opened: the chart follows it.
    void aChartFollowsASheetRenamedOnOpen()
    {
        const QString chart = QStringLiteral(
            "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:chart=\"urn:oasis:names:tc:opendocument:xmlns:chart:1.0\"><office:body><office:chart>"
            "<chart:chart chart:class=\"chart:line\" svg:width=\"5cm\" svg:height=\"4cm\"><chart:plot-area><chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"><chart:categories table:cell-range-address=\"$'Q1:Q2'.$A$2:.$A$4\"/></chart:axis>"
            "<chart:series chart:values-cell-range-address=\"'Q1:Q2'.B2:'Q1:Q2'.B4\" chart:label-cell-address=\"'Q1:Q2'.B1\" chart:class=\"chart:line\"/></chart:plot-area></chart:chart></office:chart></office:body></office:document-content>");
        const QString shapes = QStringLiteral("<draw:frame draw:name=\"C\" svg:width=\"3in\" svg:height=\"2in\" svg:x=\"0in\" svg:y=\"0in\"><draw:object xlink:href=\"./Object 1\"/></draw:frame>");
        const QString body = QStringLiteral("<table:table table:name=\"Q1:Q2\"><table:shapes>%1</table:shapes><table:table-column table:number-columns-repeated=\"3\"/>"
                                            "<table:table-row><table:table-cell office:value-type=\"float\" office:value=\"7\"/></table:table-row></table:table>").arg(shapes);
        Back b;
        QString why;
        QVERIFY2(readBack(buildOds(contentXml(body), QString(), QByteArray(), {{QStringLiteral("Object 1/content.xml"), chart.toUtf8()}}), &b, &why), qPrintable(why));
        QCOMPARE(b.charts.size(), 1);
        QCOMPARE(b.book.info().sheets.value(0).name, QStringLiteral("Q1_Q2"));
        const auto &sr = b.charts[0].plots[0].series[0];
        QCOMPARE(sr.valueRef, QStringLiteral("Q1_Q2!$B$2:$B$4"));
        QCOMPARE(sr.categoryRef, QStringLiteral("Q1_Q2!$A$2:$A$4"));
        QCOMPARE(sr.nameRef, QStringLiteral("Q1_Q2!$B$1"));
    }

    // Hostile: a chart of more series than a chart may have, of more points than a series may, inside a part larger than a chart part may be, or not XML at all, is capped or left out and named; the
    // cells of the sheet are read, and nothing crashes.
    void hugeAndBrokenChartsAreCappedNotCrashed()
    {
        auto odsWith = [](const QByteArray &chart) {
            const QString shapes = QStringLiteral("<draw:frame draw:name=\"C\" svg:width=\"3in\" svg:height=\"2in\" svg:x=\"0in\" svg:y=\"0in\"><draw:object xlink:href=\"./Object 1\"/></draw:frame>");
            const QString body = QStringLiteral("<table:table table:name=\"S\"><table:shapes>%1</table:shapes><table:table-column table:number-columns-repeated=\"3\"/>"
                                                "<table:table-row><table:table-cell office:value-type=\"float\" office:value=\"7\"/></table:table-row></table:table>").arg(shapes);
            return buildOds(contentXml(body), QString(), QByteArray(), {{QStringLiteral("Object 1/content.xml"), chart}});
        };
        auto chartWith = [](const QString &plot) {
            return (QStringLiteral("<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
                                   "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:chart=\"urn:oasis:names:tc:opendocument:xmlns:chart:1.0\">"
                                   "<office:body><office:chart><chart:chart chart:class=\"chart:line\" svg:width=\"5cm\" svg:height=\"4cm\"><chart:plot-area>%1</chart:plot-area></chart:chart></office:chart></office:body></office:document-content>")
                        .arg(plot)).toUtf8();
        };
        {
            // series past the most a chart has
            QString series;
            for (int i = 0; i < jp::office::sheet::odschart::kMaxSeries + 50; ++i) series += QStringLiteral("<chart:series chart:values-cell-range-address=\"S.A1:S.A3\" chart:class=\"chart:line\"/>");
            Back b;
            QString why;
            QVERIFY2(readBack(odsWith(chartWith(series)), &b, &why), qPrintable(why));
            QCOMPARE(b.charts.size(), 1);
            QCOMPARE(int(b.charts[0].plots[0].series.size()), jp::office::sheet::odschart::kMaxSeries);
            QVERIFY(b.sheet.importedDrawing.notRead.join(QLatin1Char('|')).contains(QLatin1String("series")));
        }
        {
            // points past the most a series has, in the chart's own table
            QString rows;
            const int points = jp::office::sheet::odschart::kMaxPoints + 500;
            for (int i = 0; i < points; ++i) rows += QStringLiteral("<table:table-row><table:table-cell office:value-type=\"float\" office:value=\"%1\"/></table:table-row>").arg(i);
            const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows>%1</table:table-rows></table:table>").arg(rows);
            QByteArray chart = chartWith(QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A%1\" chart:class=\"chart:line\"/>").arg(points));
            chart.replace("</chart:chart>", (table + QStringLiteral("</chart:chart>")).toUtf8());
            Back b;
            QString why;
            QVERIFY2(readBack(odsWith(chart), &b, &why), qPrintable(why));
            QCOMPARE(b.charts.size(), 1);
            QVERIFY(b.charts[0].plots[0].series[0].values.size() <= jp::office::sheet::odschart::kMaxPoints);
            QVERIFY(b.sheet.importedDrawing.notRead.join(QLatin1Char('|')).contains(QLatin1String("points")));
        }
        {
            // a part larger than a chart part may be is not read
            QByteArray huge = chartWith(QString());
            huge.replace("</chart:chart>", QByteArray(int(jp::office::sheet::odschart::kMaxPartBytes) + 1024, ' ') + "</chart:chart>");
            Back b;
            QString why;
            QVERIFY2(readBack(odsWith(huge), &b, &why), qPrintable(why));
            QCOMPARE(b.charts.size(), 0);
            QVERIFY(!b.sheet.importedDrawing.notRead.isEmpty());
            QCOMPARE(b.sheet.cells.cellCount(), qint64(1));
        }
        {
            // a part that is not XML, and one that is XML and not a chart
            for (const QByteArray &bad : {QByteArray("<<<not xml"), QByteArray("<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\"><office:body/></office:document-content>")}) {
                Back b;
                QString why;
                QVERIFY2(readBack(odsWith(bad), &b, &why), qPrintable(why));
                QCOMPARE(b.charts.size(), 0);
                QVERIFY(!b.sheet.importedDrawing.notRead.isEmpty());
            }
        }
        {
            // charts past the most a sheet may have: the frames count, and the Object they name is read, and kept, once
            const int count = jp::office::sheet::odschart::kMaxChartsPerSheet + 20;
            Workbook wb;
            QString why;
            const qint64 reads = odsdraw::testHooks().pictureReads.load();
            QVERIFY2(openBytes(odsWithObject(chartWith(QStringLiteral("<chart:series chart:values-cell-range-address=\"S.A1:S.A3\"/>")), count), QStringLiteral("many.ods"), &wb, &why), qPrintable(why));
            Sheet s;
            QVERIFY2(wb.readSheet(0, &s), qPrintable(s.error));
            QCOMPARE(int(s.importedDrawing.anchors.size()), jp::office::sheet::odschart::kMaxChartsPerSheet);
            QCOMPARE(int(s.importedDrawing.charts.size()), 1);
            QCOMPARE(odsdraw::testHooks().pictureReads.load() - reads, qint64(1));
            QVERIFY(s.importedDrawing.notRead.join(QLatin1Char('|')).contains(QLatin1String("charts")));
        }
    }

    // A chart made by another suite declares the math namespace on its root: one inflate reads it, however many frames name it, and charts past the sheet's limit are not read at all.
    void aChartThatDeclaresMathIsNotReadAsAFormulaFirst()
    {
        QByteArray chart = miniChart(QStringLiteral("chart:bar"), QStringLiteral("<chart:series chart:values-cell-range-address=\"S.A1:S.A3\"/>"));
        const int at = chart.indexOf("<office:document-content ");
        QVERIFY(at >= 0);
        chart.insert(at + 24, " xmlns:math=\"http://www.w3.org/1998/Math/MathML\"");
        {
            Workbook wb;
            QString why;
            const qint64 reads = odsdraw::testHooks().pictureReads.load();
            QVERIFY2(openBytes(odsWithObject(chart, 500), QStringLiteral("math.ods"), &wb, &why), qPrintable(why));
            Sheet s;
            QVERIFY2(wb.readSheet(0, &s), qPrintable(s.error));
            QCOMPARE(int(s.importedDrawing.charts.size()), 1);
            QCOMPARE(odsdraw::testHooks().pictureReads.load() - reads, qint64(1));
        }
        {
            const int count = jp::office::sheet::odschart::kMaxChartsPerSheet + 20;
            QString shape;
            QMap<QString, QByteArray> parts;
            for (int i = 1; i <= count; ++i) {
                shape += QStringLiteral("<draw:frame draw:name=\"C%1\" svg:width=\"1in\" svg:height=\"1in\" svg:x=\"0in\" svg:y=\"0in\"><draw:object xlink:href=\"./Object %1\"/></draw:frame>").arg(i);
                parts.insert(QStringLiteral("Object %1/content.xml").arg(i), chart);
            }
            const QString table = QStringLiteral("<table:table table:name=\"S\"><table:shapes>%1</table:shapes><table:table-column table:number-columns-repeated=\"3\"/>"
                                                 "<table:table-row><table:table-cell office:value-type=\"float\" office:value=\"7\"/></table:table-row></table:table>").arg(shape);
            Workbook wb;
            QString why;
            const qint64 reads = odsdraw::testHooks().pictureReads.load();
            QVERIFY2(openBytes(buildOds(contentXml(table), QString(), QByteArray(), parts), QStringLiteral("past.ods"), &wb, &why), qPrintable(why));
            Sheet s;
            QVERIFY2(wb.readSheet(0, &s), qPrintable(s.error));
            QCOMPARE(odsdraw::testHooks().pictureReads.load() - reads, qint64(jp::office::sheet::odschart::kMaxChartsPerSheet));
        }
    }

    // The charts of a whole workbook are bounded too, whatever sheets they are on.
    void chartsPastTheWorkbookLimitAreNamed()
    {
        QStringList names;
        for (int i = 0; i < 12; ++i) names << QStringLiteral("S%1").arg(i);
        Workbook wb;
        QString why;
        QVERIFY2(openBytes(odsWithObject(miniChart(QStringLiteral("chart:bar"), QStringLiteral("<chart:series chart:values-cell-range-address=\"S0.A1:S0.A3\"/>")), 190, names), QStringLiteral("wide.ods"), &wb, &why), qPrintable(why));
        int anchors = 0;
        QString notes;
        for (int i = 0; i < 12; ++i) {
            Sheet s;
            QVERIFY2(wb.readSheet(i, &s), qPrintable(s.error));
            anchors += int(s.importedDrawing.anchors.size());
            notes += s.importedDrawing.notRead.join(QLatin1Char('|'));
        }
        QVERIFY2(anchors <= jp::office::sheet::odschart::kMaxChartsPerWorkbook, qPrintable(QString::number(anchors)));
        QVERIFY2(notes.contains(QStringLiteral("a workbook may have")), qPrintable(notes));
    }

    // A chart sheet has no counterpart in an .ods: the copy says so.
    void aChartSheetIsNamedInTheCopyReport()
    {
        PackageWriter w;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        w.addPart(QStringLiteral("/xl/workbook.xml"), QByteArray("<?xml version=\"1.0\"?><workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                                                                  "<sheets><sheet name=\"Data\" sheetId=\"1\" r:id=\"rId1\"/><sheet name=\"Big chart\" sheetId=\"2\" r:id=\"rId2\"/></sheets></workbook>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + "officeDocument", QStringLiteral("/xl/workbook.xml"));
        w.addPart(QStringLiteral("/xl/worksheets/sheet1.xml"), dataSheet(), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
        w.addRelationship(QStringLiteral("/xl/workbook.xml"), rel + "worksheet", QStringLiteral("/xl/worksheets/sheet1.xml"));
        w.addPart(QStringLiteral("/xl/chartsheets/sheet1.xml"), QByteArray("<chartsheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><drawing r:id=\"rId1\"/></chartsheet>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.chartsheet+xml"));
        w.addRelationship(QStringLiteral("/xl/workbook.xml"), rel + "chartsheet", QStringLiteral("/xl/chartsheets/sheet1.xml"));
        w.addPart(QStringLiteral("/xl/drawings/drawing1.xml"), drawingPart(absolute(0, 0, 9525 * 640, 9525 * 480, chartFrame(2, QStringLiteral("rId1")))), QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"));
        w.addRelationship(QStringLiteral("/xl/chartsheets/sheet1.xml"), rel + "drawing", QStringLiteral("/xl/drawings/drawing1.xml"));
        w.addPart(QStringLiteral("/xl/charts/chart1.xml"), chartPart(QStringLiteral("barChart"), twoSeries()), QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
        w.addRelationship(QStringLiteral("/xl/drawings/drawing1.xml"), rel + "chart", QStringLiteral("/xl/charts/chart1.xml"));
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(w.finish(), &s, &why), qPrintable(why));
        QVERIFY2(allNotes(s).contains(QStringLiteral("chart sheet")), qPrintable(allNotes(s)));
    }

    // A chart in a place the reader does not look (inside a text box) is named, not hidden because the file holds chart documents.
    void aChartInsideATextBoxIsNamed()
    {
        const QString box = QStringLiteral("<draw:frame draw:name=\"Box\" svg:width=\"3in\" svg:height=\"2in\" svg:x=\"0in\" svg:y=\"0in\"><draw:text-box><draw:frame svg:width=\"1in\" svg:height=\"1in\"><draw:object xlink:href=\"./Object 1\"/></draw:frame></draw:text-box></draw:frame>");
        Workbook wb;
        QString why;
        QVERIFY2(openBytes(odsWithObject(miniChart(QStringLiteral("chart:bar"), QString()), 0, {QStringLiteral("S")}, box), QStringLiteral("nested.ods"), &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY2(wb.readSheet(0, &s), qPrintable(s.error));
        QVERIFY2(s.importedDrawing.notRead.join(QLatin1Char('|')).contains(QLatin1String("inside other objects")), qPrintable(s.importedDrawing.notRead.join(QLatin1Char('|'))));
    }

    // An object that holds a formula (math) is read as an equation, not named as a chart that could not be read.
    void anEquationObjectIsReadAsOne()
    {
        const QByteArray math = "<math:math xmlns:math=\"http://www.w3.org/1998/Math/MathML\"><math:mi>x</math:mi></math:math>";
        Workbook wb;
        QString why;
        QVERIFY2(openBytes(odsWithObject(math, 1), QStringLiteral("math.ods"), &wb, &why), qPrintable(why));
        Sheet s;
        QVERIFY2(wb.readSheet(0, &s), qPrintable(s.error));
        const QString notes = s.importedDrawing.notRead.join(QLatin1Char('|'));
        QVERIFY2(!notes.contains(QLatin1String("equations")) && !notes.contains(QLatin1String("charts that could not")), qPrintable(notes));
        QCOMPARE(s.importedDrawing.anchors.size(), 1);
    }

    // A sheet whose name looks like a cell (Q1) is quoted in the chart's references.
    void sheetNamesThatLookLikeCellsAreQuoted()
    {
        Back b;
        QString why;
        const QString series = QStringLiteral("<chart:series chart:values-cell-range-address=\"Q1.B2:Q1.B4\" chart:class=\"chart:bar\"/>");
        QVERIFY2(readBack(odsWithObject(miniChart(QStringLiteral("chart:bar"), series), 1, {QStringLiteral("Q1")}), &b, &why), qPrintable(why));
        QCOMPARE(b.charts.size(), 1);
        QCOMPARE(b.charts[0].plots[0].series[0].valueRef, QStringLiteral("'Q1'!$B$2:$B$4"));
        const DrawingObject &o = b.drawing.objects[0];
        QVERIFY(b.package.part(o.chartPart).contains("<c:f>'Q1'!$B$2:$B$4</c:f>"));
    }

    // A sheet called "Sheet1 (2)" (a copy of a sheet) keeps its link; whole columns and several ranges are written as the standard writes them.
    void rangesWithParenthesesColumnsAndSeveralAreConverted()
    {
        QVector<SeriesSpec> list = {SeriesSpec{QString(), QString(), QStringLiteral("'Sheet1 (2)'!$B$2:$B$4"), QStringLiteral("Copy"), {"Q1", "Q2", "Q3"}, {1, 2, 3}, QString()},
                                    SeriesSpec{QString(), QString(), QStringLiteral("Sheet1!$B:$B"), QStringLiteral("Column"), {"Q1", "Q2", "Q3"}, {1, 2, 3}, QString()},
                                    SeriesSpec{QString(), QString(), QStringLiteral("(Sheet1!$B$2:$B$3,Sheet1!$B$4)"), QStringLiteral("Several"), {"Q1", "Q2", "Q3"}, {1, 2, 3}, QString()}};
        Saved s;
        QString why;
        const QByteArray xlsx = bookWithDrawing({dataSheet(), dataSheet()}, drawingPart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1")))), {chartTarget(QStringLiteral("rId1"), 1, chartPart(QStringLiteral("barChart"), list))},
                                                {QStringLiteral("Sheet1"), QStringLiteral("Sheet1 (2)")});
        QVERIFY2(saveAsOds(xlsx, &s, &why), qPrintable(why));
        const QByteArray object = s.parts.value(QStringLiteral("Object 1/content.xml"));
        QVERIFY2(object.contains("chart:values-cell-range-address=\"'Sheet1 (2)'.B2:'Sheet1 (2)'.B4\""), object.left(3000).constData());
        QVERIFY2(object.contains("chart:values-cell-range-address=\"Sheet1.B1:Sheet1.B1048576\""), "whole column");
        QVERIFY2(object.contains("chart:values-cell-range-address=\"Sheet1.B2:Sheet1.B3 Sheet1.B4\""), "several ranges");
        Back b;
        QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
        QCOMPARE(b.charts.size(), 1);
        QCOMPARE(b.charts[0].plots[0].series[0].valueRef, QStringLiteral("'Sheet1 (2)'!$B$2:$B$4"));
        QCOMPARE(b.charts[0].plots[0].series[2].valueRef, QStringLiteral("(Sheet1!$B$2:$B$3,Sheet1!$B$4)"));
    }

    // The first slice of a pie starts where the standard says: its angle is counter-clockwise from three o'clock (90 is twelve o'clock); the model's is clockwise from twelve.
    void aPieStartsWhereTheStandardSaysItDoes()
    {
        QByteArray part = chartPart(QStringLiteral("pieChart"), {twoSeries()[0]}, QStringLiteral("Slices"));
        part.replace("</c:pieChart>", "<c:firstSliceAng val=\"30\"/></c:pieChart>");
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), part), &s, &why), qPrintable(why));
        QVERIFY2(s.parts.value(QStringLiteral("Object 1/content.xml")).contains("chart:angle-offset=\"60\""), "30 clockwise from the top is 60 counter-clockwise from the right");
        const QVector<QPair<QString, int>> cases = {{QStringLiteral("90"), 0}, {QStringLiteral("60"), 30}, {QStringLiteral("0"), 90}, {QStringLiteral("180"), 270}};
        for (const auto &c : cases) {
            Back b;
            const QString series = QStringLiteral("<chart:series chart:values-cell-range-address=\"S.A1:S.A3\" chart:class=\"chart:circle\"/>");
            const QString styles = QStringLiteral("<style:style style:name=\"p1\" style:family=\"chart\"><style:chart-properties chart:angle-offset=\"%1\"/></style:style>").arg(c.first);
            QVERIFY2(readBack(odsWithObject(miniChart(QStringLiteral("chart:circle"), series, styles), 1), &b, &why), qPrintable(why));
            QCOMPARE(b.charts.size(), 1);
            QCOMPARE(b.charts[0].plots[0].firstSliceAngle, c.second);
        }
    }

    // What the chart's own table repeats is kept, not cut to a few: a row repeated ten times is ten rows, a point color repeated a hundred times is a hundred points.
    void repeatedRowsCellsAndPointsAreKept()
    {
        const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows><table:table-row table:number-rows-repeated=\"10\"><table:table-cell office:value-type=\"float\" office:value=\"3\" table:number-columns-repeated=\"12\"/></table:table-row></table:table-rows></table:table>");
        const QString styles = QStringLiteral("<style:style style:name=\"d1\" style:family=\"chart\"><style:graphic-properties draw:fill-color=\"#123456\"/></style:style>");
        const QString series = QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A10\" chart:class=\"chart:bar\"><chart:data-point chart:style-name=\"d1\" chart:repeated=\"100\"/></chart:series>");
        Back b;
        QString why;
        QVERIFY2(readBack(odsWithObject(miniChart(QStringLiteral("chart:bar"), series, styles, table), 1), &b, &why), qPrintable(why));
        QCOMPARE(b.charts.size(), 1);
        const auto &sr = b.charts[0].plots[0].series[0];
        QCOMPARE(int(sr.values.size()), 10);
        QCOMPARE(int(sr.pointColors.size()), 100);
        // (a count of a thousand million is read as far as a series may go, and the cut is named)
        const QString huge = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows><table:table-row table:number-rows-repeated=\"1000000000\"><table:table-cell office:value-type=\"float\" office:value=\"3\"/></table:table-row></table:table-rows></table:table>");
        Back c;
        QVERIFY2(readBack(odsWithObject(miniChart(QStringLiteral("chart:bar"), QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A2000000\"/>"), QString(), huge), 1), &c, &why), qPrintable(why));
        QCOMPARE(c.charts.size(), 1);
        QVERIFY(c.charts[0].plots[0].series[0].values.size() <= jp::office::sheet::odschart::kMaxPoints);
        QVERIFY(c.charts[0].plots[0].series[0].values.size() > 1000);
        QVERIFY(c.sheet.importedDrawing.notRead.join(QLatin1Char('|')).contains(QLatin1String("points")));
    }

    // Series with the same number format share one data style; more different ones than a chart's document may hold are named.
    void numberFormatsAreSharedAndCounted()
    {
        auto many = [](int n, const std::function<QString(int)> &format) {
            QVector<SeriesSpec> v;
            for (int i = 0; i < n; ++i) v << SeriesSpec{QString(), QString(), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("S%1").arg(i), {"Q1", "Q2", "Q3"}, {1, 2, 3}, QString()};
            QByteArray part = chartPart(QStringLiteral("barChart"), v);
            int at = 0, i = 0;
            while ((at = int(part.indexOf("<c:cat>", at))) >= 0) {
                const QByteArray labels = "<c:dLbls><c:numFmt formatCode=\"" + format(i++).toHtmlEscaped().toUtf8() + "\" sourceLinked=\"0\"/><c:showLegendKey val=\"0\"/><c:showVal val=\"1\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/></c:dLbls>";
                part.insert(at, labels);
                at += int(labels.size()) + 7;
            }
            return part;
        };
        {
            Saved s;
            QString why;
            QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), many(250, [](int) { return QStringLiteral("0.0%"); })), &s, &why), qPrintable(why));
            const QByteArray object = s.parts.value(QStringLiteral("Object 1/content.xml"));
            QCOMPARE(int(object.count("<number:percentage-style ")), 1);
            QVERIFY2(!allNotes(s).contains(QStringLiteral("number formats")), qPrintable(allNotes(s)));
        }
        {
            Saved s;
            QString why;
            QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), many(250, [](int i) { return QStringLiteral("0 \"n%1\"").arg(i); })), &s, &why), qPrintable(why));
            QVERIFY2(allNotes(s).contains(QStringLiteral("number formats")), qPrintable(allNotes(s)));
        }
    }

    // The points a chart holds are bounded in all: a chart of one long series and many short ones is written small, and one past the total for a chart is cut and named.
    void aChartOfManyPointsWritesABoundedDocument()
    {
        auto series = [](int longOnes, int longLength, int shortOnes) {
            QVector<SeriesSpec> v;
            for (int i = 0; i < longOnes; ++i) {
                SeriesSpec sp{QString(), QString(), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("Long%1").arg(i), {}, {}, QString()};
                for (int k = 0; k < longLength; ++k) sp.values << double(k % 97);
                v << sp;
            }
            for (int i = 0; i < shortOnes; ++i) v << SeriesSpec{QString(), QString(), QStringLiteral("Sheet1!$C$2:$C$4"), QStringLiteral("Short%1").arg(i), {}, {1, 2, 3}, QString()};
            return v;
        };
        {
            Saved s;
            QString why;
            QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), chartPart(QStringLiteral("lineChart"), series(1, jp::office::sheet::odschart::kMaxPoints, 254))), &s, &why), qPrintable(why));
            const qint64 size = s.parts.value(QStringLiteral("Object 1/content.xml")).size();
            QVERIFY2(size < (qint64(24) << 20), qPrintable(QString::number(size)));
        }
        {
            // (a model of more points than a chart may hold, made here: the part a file can hold is smaller than that)
            Chart model = jp::office::blankChart(jp::office::defaultTheme());
            jp::office::ChartPlot plot;
            plot.type = ChartType::Line;
            for (int i = 0; i < 5; ++i) {
                jp::office::ChartSeries sr;
                sr.name = QStringLiteral("S%1").arg(i);
                for (int k = 0; k < jp::office::sheet::odschart::kMaxPoints; ++k) sr.values << double(k % 97);
                plot.series.append(sr);
            }
            model.plots.append(plot);
            QStringList notes;
            const QByteArray document = jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, &notes);
            QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("points past the 400000 a chart may have")), qPrintable(notes.join(QLatin1Char('|'))));
            QVERIFY(document.size() < (qint64(60) << 20));
            // (and what was written is read again as the points that were kept)
            QHash<QString, QString> none;
            jp::office::sheet::ods::StyleStore store;
            QString why;
            QVERIFY2(jp::office::sheet::odschart::parseStyles(document, Limits(), &store, &why), qPrintable(why));
            Chart back;
            QVERIFY2(jp::office::sheet::odschart::chartFromOdf(document, store, &none, &back, &why, nullptr), qPrintable(why));
            qint64 total = 0;
            QStringList sizes;
            for (const auto &sr : back.plots[0].series) {
                total += sr.values.size();
                sizes << QString::number(sr.values.size());
            }
            QVERIFY2(total == jp::office::sheet::odschart::kMaxPointsInChart, qPrintable(sizes.join(QLatin1Char(' '))));
        }
    }

    // The save of a chart that is itself past the limits writes what a chart may be, and says so.
    void aSaveWritesNoMoreThanTheChartLimits()
    {
        QVector<SeriesSpec> many;
        for (int i = 0; i < jp::office::sheet::odschart::kMaxSeries + 30; ++i)
            many << SeriesSpec{QString(), QString(), QStringLiteral("Sheet1!$B$2:$B$4"), QStringLiteral("S%1").arg(i), {"Q1", "Q2", "Q3"}, {1, 2, 3}, QString()};
        Saved s;
        QString why;
        QVERIFY2(saveAsOds(sheetWithChart(twoCell(0, 6, 5, 20, chartFrame(2, QStringLiteral("rId1"))), chartPart(QStringLiteral("barChart"), many)), &s, &why), qPrintable(why));
        QVERIFY2(s.report.notKept.join(QLatin1Char('|')).contains(QLatin1String("series")), qPrintable(s.report.notKept.join(QLatin1Char('|'))));
        Back b;
        QVERIFY2(readBack(s.ods, &b, &why), qPrintable(why));
        QVERIFY2(b.charts.size() == 1, qPrintable(b.sheet.importedDrawing.notRead.join(QLatin1Char('|')) + QLatin1String(" / ") + why));
        QCOMPARE(int(b.charts[0].plots[0].series.size()), jp::office::sheet::odschart::kMaxSeries);
    }

    // What a chart model with one series of three points holds, for the point-look tests: the series' values, and the point colors and looks the caller adds.
    static Chart threePointChart(ChartType type, const std::function<void(jp::office::ChartSeries &)> &change)
    {
        Chart model = jp::office::blankChart(jp::office::defaultTheme());
        jp::office::ChartPlot plot;
        plot.type = type;
        jp::office::ChartSeries sr;
        sr.name = QStringLiteral("S");
        sr.values << 1 << 3 << 2;
        sr.categories << "a" << "b" << "c";
        change(sr);
        plot.series.append(sr);
        model.plots.append(plot);
        return model;
    }

    // A point's own fill color, border, no fill, marker shape, and pull-out are kept in an OpenDocument chart; the size, fill, and line of a point's marker are not, and the person is told (once).
    void aPointsOwnLookBeyondWhatTheFormatHoldsIsToldOnSaving()
    {
        auto chartWith = [](int markerSize) {
            return threePointChart(ChartType::Line, [markerSize](jp::office::ChartSeries &sr) {
                sr.pointColors.insert(1, QColor("#ff8800"));
                jp::office::ChartPointLook own;
                own.line.set = true;
                own.line.color = QColor("#0000ff");
                own.noFill = true;
                own.hasExplosion = true;
                own.explosion = 10;
                own.hasMarker = true;
                own.marker.symbol = jp::office::ChartMarker::Diamond;
                own.marker.size = markerSize;
                sr.pointLooks.insert(1, own);
                sr.pointLooks.insert(2, own);
            });
        };
        QStringList none, told;
        jp::office::sheet::odschart::chartToOdf(chartWith(5), 4000000, 3000000, &none);
        QVERIFY2(none.isEmpty(), qPrintable(none.join(QLatin1Char('|'))));
        jp::office::sheet::odschart::chartToOdf(chartWith(9), 4000000, 3000000, &told);
        QCOMPARE(told.size(), 1);
        QCOMPARE(told[0], QStringLiteral("some markers and dashed lines of single data points of charts"));
    }

    // A point's marker on a plot that does not write it (a column, an area, a filled radar, a bubble), the Dot marker, and a dash the format cannot hold are told; a marker and a dash it holds are not.
    void aPointsMarkerAndDashTheFormatDoesNotHoldAreToldOnSaving()
    {
        using jp::office::ChartMarker;
        using jp::office::ChartPointLook;
        const QString text = QStringLiteral("some markers and dashed lines of single data points of charts");
        auto toldFor = [&](ChartType type, const std::function<void(ChartPointLook &)> &change, const std::function<void(jp::office::ChartPlot &)> &onPlot = nullptr) {
            Chart model = threePointChart(type, [&change](jp::office::ChartSeries &sr) {
                ChartPointLook look;
                change(look);
                sr.pointLooks.insert(1, look);
            });
            if (onPlot) onPlot(model.plots[0]);
            QStringList told;
            jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, &told);
            return told;
        };
        const auto marker = [](ChartMarker::Symbol symbol) { return [symbol](ChartPointLook &look) { look.hasMarker = true; look.marker.symbol = symbol; }; };
        // kept: a shape on a line, and a dash the format holds
        QVERIFY(toldFor(ChartType::Line, marker(ChartMarker::Square)).isEmpty());
        QVERIFY(toldFor(ChartType::Line, [](ChartPointLook &look) { look.line.set = true; look.line.color = QColor("#123456"); look.line.dash = QStringLiteral("dash"); }).isEmpty());
        // told: a marker where none is written
        QCOMPARE(toldFor(ChartType::Bar, marker(ChartMarker::Square)), QStringList{text});
        QCOMPARE(toldFor(ChartType::Area, marker(ChartMarker::Square)), QStringList{text});
        QCOMPARE(toldFor(ChartType::Radar, marker(ChartMarker::Square), [](jp::office::ChartPlot &p) { p.filled = true; }), QStringList{text});
        QCOMPARE(toldFor(ChartType::Scatter, marker(ChartMarker::Square), [](jp::office::ChartPlot &p) { p.bubbles = true; }), QStringList{text});
        // told: the Dot marker (written as a circle)
        QCOMPARE(toldFor(ChartType::Line, marker(ChartMarker::Dot)), QStringList{text});
        // told: a dash that becomes "dash"
        QCOMPARE(toldFor(ChartType::Line, [](ChartPointLook &look) { look.line.set = true; look.line.dash = QStringLiteral("sysDot"); }), QStringList{text});
        QCOMPARE(toldFor(ChartType::Pie, [](ChartPointLook &look) { look.line.set = true; look.line.dash = QStringLiteral("dashDot"); }), QStringList{text});
    }

    // A point's look is written in its data-point's style and read as that point's look again, for a slice, a column, and a point of a line; what was read and saved again keeps its points.
    void aPointsOwnLookIsWrittenAndReadAgain()
    {
        using jp::office::ChartMarker;
        using jp::office::ChartPointLook;
        // (a chart read and saved untouched keeps its points: the second reading holds the same colors and looks)
        auto keptBySecondSave = [](const Chart &read) {
            QByteArray ignored;
            const Chart second = throughOdf(read, &ignored);
            return second.plots.size() == read.plots.size() && !read.plots[0].series[0].pointLooks.isEmpty() && second.plots[0].series[0].pointLooks == read.plots[0].series[0].pointLooks
                   && second.plots[0].series[0].pointColors == read.plots[0].series[0].pointColors;
        };
        // a pie slice: its color, a dashed border, and pulled out
        const Chart pie = threePointChart(ChartType::Pie, [](jp::office::ChartSeries &sr) {
            sr.pointColors.insert(1, QColor("#ff8800"));
            ChartPointLook slice;
            slice.line.set = true;
            slice.line.color = QColor("#123456");
            slice.line.width = 3;
            slice.line.dash = QStringLiteral("dash");
            slice.hasExplosion = true;
            slice.explosion = 25;
            sr.pointLooks.insert(1, slice);
        });
        QByteArray xml;
        Chart back = throughOdf(pie, &xml);
        QVERIFY2(xml.contains("chart:pie-offset=\"25\""), qPrintable(QString::fromUtf8(xml)));
        QVERIFY2(back.plots[0].series[0].pointLooks.size() == 1, "the slice's look was not read");
        const ChartPointLook slice = back.plots[0].series[0].pointLooks.value(1);
        QVERIFY(slice.line.set && !slice.line.none);
        QCOMPARE(slice.line.color, QColor("#123456"));
        QVERIFY(qAbs(slice.line.width - 3) < 0.01);
        QCOMPARE(slice.line.dash, QStringLiteral("dash"));
        QVERIFY(slice.hasExplosion);
        QCOMPARE(slice.explosion, 25.0);
        QCOMPARE(back.plots[0].series[0].pointColors.value(1), QColor("#ff8800"));
        QVERIFY(keptBySecondSave(back));
        // a column with no fill of its own and no border
        const Chart bars = threePointChart(ChartType::Bar, [](jp::office::ChartSeries &sr) {
            ChartPointLook hollow;
            hollow.noFill = true;
            hollow.line.set = true;
            hollow.line.none = true;
            sr.pointLooks.insert(2, hollow);
            sr.pointColors.insert(2, QColor("#00aa00"));
        });
        back = throughOdf(bars, &xml);
        const ChartPointLook hollow = back.plots[0].series[0].pointLooks.value(2);
        QVERIFY(hollow.noFill);
        QVERIFY(hollow.line.set && hollow.line.none);
        QCOMPARE(back.plots[0].series[0].pointColors.value(2), QColor("#00aa00"));
        QCOMPARE(int(back.plots[0].series[0].pointLooks.size()), 1);
        QVERIFY(keptBySecondSave(back));
        // points of a line: a square marker, and none at all
        const Chart line = threePointChart(ChartType::Line, [](jp::office::ChartSeries &sr) {
            ChartPointLook square;
            square.hasMarker = true;
            square.marker.symbol = ChartMarker::Square;
            sr.pointLooks.insert(0, square);
            ChartPointLook bare;
            bare.hasMarker = true;
            bare.marker.symbol = ChartMarker::None;
            sr.pointLooks.insert(2, bare);
        });
        back = throughOdf(line, &xml);
        QCOMPARE(int(back.plots[0].series[0].pointLooks.size()), 2);
        QVERIFY(back.plots[0].series[0].pointLooks.value(0).hasMarker);
        QCOMPARE(int(back.plots[0].series[0].pointLooks.value(0).marker.symbol), int(ChartMarker::Square));
        QVERIFY(back.plots[0].series[0].pointLooks.value(2).hasMarker);
        QCOMPARE(int(back.plots[0].series[0].pointLooks.value(2).marker.symbol), int(ChartMarker::None));
        QVERIFY(!back.plots[0].series[0].pointLooks.contains(1));
        QVERIFY(keptBySecondSave(back));
    }

    // A point that has only a color, or a look that says nothing, is written as it always was: a run for the plain ones before it, then one data-point naming a style that holds the fill and nothing else.
    // The text is pinned, so that any added attribute (a border, a marker, a pull-out) fails this.
    void aPointWithOnlyAColorIsWrittenAsBefore()
    {
        const Chart plain = threePointChart(ChartType::Pie, [](jp::office::ChartSeries &sr) { sr.pointColors.insert(2, QColor("#ff8800")); });
        const Chart empty = threePointChart(ChartType::Pie, [](jp::office::ChartSeries &sr) {
            sr.pointColors.insert(2, QColor("#ff8800"));
            sr.pointLooks.insert(0, jp::office::ChartPointLook());
            sr.pointLooks.insert(2, jp::office::ChartPointLook());
        });
        QByteArray a, b;
        const Chart back = throughOdf(plain, &a);
        throughOdf(empty, &b);
        QCOMPARE(b, a);
        const QString text = QString::fromUtf8(a);
        const QRegularExpression run(QStringLiteral("<chart:data-point chart:repeated=\"2\"/><chart:data-point chart:style-name=\"(ch\\d+)\"/>"));
        const QRegularExpressionMatch m = run.match(text);
        QVERIFY2(m.hasMatch(), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("<style:style style:name=\"%1\" style:family=\"chart\"><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#ff8800\"/></style:style>").arg(m.captured(1))),
                 qPrintable(text));
        QCOMPARE(int(text.count(QStringLiteral("<chart:data-point"))), 2);
        QVERIFY(back.plots[0].series[0].pointLooks.isEmpty());
        QCOMPARE(back.plots[0].series[0].pointColors.value(2), QColor("#ff8800"));
    }

    // Points that have a color only, a look only, and both, with plain ones between them: one data-point for each, and every gap written as a run of the right count; read again, each place has what it had.
    void looksAndColorsWithGapsAreWrittenAsRunsOfTheRightCount()
    {
        using jp::office::ChartPointLook;
        const Chart model = threePointChart(ChartType::Bar, [](jp::office::ChartSeries &sr) {
            sr.values.clear();
            sr.categories.clear();
            for (int i = 0; i < 10; ++i) {
                sr.values << i + 1;
                sr.categories << QString::number(i);
            }
            ChartPointLook hollow;
            hollow.noFill = true;
            sr.pointLooks.insert(0, hollow);                   // look only
            sr.pointColors.insert(1, QColor("#111111"));       // color only
            sr.pointColors.insert(2, QColor("#222222"));       // both
            sr.pointLooks.insert(2, hollow);
            sr.pointLooks.insert(5, hollow);                   // look only, after a gap of two
            sr.pointColors.insert(6, QColor("#666666"));       // color only, next to it
            sr.pointColors.insert(9, QColor("#999999"));       // after a gap of two
        });
        QByteArray xml;
        const Chart back = throughOdf(model, &xml);
        // the data-points in order: "s" for one naming a style, "r<n>" for a run of n
        QStringList seen;
        const QRegularExpression point(QStringLiteral("<chart:data-point ([^/]*)/>"));
        for (auto it = point.globalMatch(QString::fromUtf8(xml)); it.hasNext();) {
            const QString attrs = it.next().captured(1);
            const QRegularExpressionMatch r = QRegularExpression(QStringLiteral("chart:repeated=\"(\\d+)\"")).match(attrs);
            seen << (r.hasMatch() ? QStringLiteral("r") + r.captured(1) : QStringLiteral("s"));
        }
        QCOMPARE(seen.join(QLatin1Char(',')), QStringLiteral("s,s,s,r2,s,s,r2,s"));
        const auto &sr = back.plots[0].series[0];
        QCOMPARE(QList<int>(sr.pointColors.keys()), (QList<int>{1, 2, 6, 9}));
        QCOMPARE(QList<int>(sr.pointLooks.keys()), (QList<int>{0, 2, 5}));
        QCOMPARE(sr.pointColors.value(2), QColor("#222222"));
        QVERIFY(sr.pointLooks.value(0).noFill && sr.pointLooks.value(2).noFill && sr.pointLooks.value(5).noFill);
    }

    // A point pulled out by 0 over a series that pulls its slices out: the 0 is written, read, and kept, so that point stays in while the others are out.
    void aPullOutOfZeroOnAPointOverASeriesPullOutIsKept()
    {
        const Chart model = threePointChart(ChartType::Pie, [](jp::office::ChartSeries &sr) {
            sr.explosion = 20;
            jp::office::ChartPointLook in;
            in.hasExplosion = true;
            in.explosion = 0;
            sr.pointLooks.insert(1, in);
        });
        QByteArray xml;
        const Chart back = throughOdf(model, &xml);
        QVERIFY2(xml.contains("chart:pie-offset=\"0\""), qPrintable(QString::fromUtf8(xml)));
        QVERIFY2(xml.contains("chart:pie-offset=\"20\""), qPrintable(QString::fromUtf8(xml)));
        const auto &sr = back.plots[0].series[0];
        QCOMPARE(sr.explosion, 20.0);
        QCOMPARE(QList<int>(sr.pointLooks.keys()), (QList<int>{1}));
        QVERIFY(sr.pointLooks.value(1).hasExplosion);
        QCOMPARE(sr.pointLooks.value(1).explosion, 0.0);
    }

    // A run of 2147483647 between two styled points: the place never wraps, the run ends the walk for the series, and the work is counted (entries made), not timed.
    void aRunAsLongAsAnIntegerEndsTheWalkAndNeverWraps()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"d1\" style:family=\"chart\"><style:graphic-properties draw:fill-color=\"#102030\" draw:stroke=\"solid\" svg:stroke-color=\"#112233\"/></style:style>");
        const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows><table:table-row table:number-rows-repeated=\"10\"><table:table-cell office:value-type=\"float\" office:value=\"3\"/></table:table-row></table:table-rows></table:table>");
        const QString series = QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A10\" chart:class=\"chart:circle\">"
                                              "<chart:data-point chart:style-name=\"d1\"/><chart:data-point chart:style-name=\"d1\" chart:repeated=\"2147483647\"/><chart:data-point chart:style-name=\"d1\"/></chart:series>");
        Chart c;
        QString why;
        QVERIFY2(chartOfDocument(miniChart(QStringLiteral("chart:circle"), series, styles, table), &c, &why), qPrintable(why));
        const auto &sr = c.plots[0].series[0];
        const int limit = jp::office::sheet::odschart::kMaxPoints;
        // (entries made: the first point, then the run up to the limit; the point after the run is never reached)
        QCOMPARE(int(sr.pointColors.size()), limit);
        QCOMPARE(int(sr.pointLooks.size()), limit);
        QCOMPARE(sr.pointColors.firstKey(), 0);
        QCOMPARE(sr.pointColors.lastKey(), limit - 1);
        QCOMPARE(sr.pointLooks.firstKey(), 0);
        QCOMPARE(sr.pointLooks.lastKey(), limit - 1);
    }

    // The points that carry a color or look are bounded together across the series of a chart: many series that each claim a series' most give the chart's total and no more, the rest are plain, and it is told.
    void theStyledPointsOfAChartAreBoundedTogether()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"d1\" style:family=\"chart\"><style:graphic-properties draw:fill-color=\"#102030\" draw:stroke=\"solid\" svg:stroke-color=\"#112233\"/></style:style>");
        const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows><table:table-row table:number-rows-repeated=\"10\"><table:table-cell office:value-type=\"float\" office:value=\"3\"/></table:table-row></table:table-rows></table:table>");
        auto read = [&](int seriesCount, Chart *c, QStringList *notes) {
            QString series;
            for (int i = 0; i < seriesCount; ++i)
                series += QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A10\" chart:class=\"chart:circle\"><chart:data-point chart:style-name=\"d1\" chart:repeated=\"100000\"/></chart:series>");
            QString why;
            const bool ok = chartOfDocument(miniChart(QStringLiteral("chart:circle"), series, styles, table), c, &why, notes);
            if (!ok) qWarning("%s", qPrintable(why));
            return ok;
        };
        const qint64 limit = jp::office::sheet::odschart::kMaxPointsInChart;
        Chart many;
        QStringList notes;
        QVERIFY(read(12, &many, &notes));
        qint64 colors = 0, looks = 0;
        for (const auto &s : many.plots[0].series) {
            colors += s.pointColors.size();
            looks += s.pointLooks.size();
        }
        QCOMPARE(colors, limit);
        QCOMPARE(looks, limit);
        QVERIFY(many.pointsLeftOut);
        QCOMPARE(notes.size(), 1);
        QVERIFY(many.plots[0].series.last().pointLooks.isEmpty());
        // (within the total, nothing is left out)
        Chart few;
        QStringList fewNotes;
        QVERIFY(read(4, &few, &fewNotes));
        QVERIFY(!few.pointsLeftOut);
        QVERIFY(fewNotes.isEmpty());
        QCOMPARE(int(few.plots[0].series.last().pointLooks.size()), jp::office::sheet::odschart::kMaxPoints);
    }

    // A point style that says only part of a line is no look of its own: the drawing is the series', as it was before a point's line was read. What it does say (a color, a width, a dash) is a look, and the rest is the series'.
    void aPartialLineOfAPointIsNoLookOfItsOwn()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"s1\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-width=\"2pt\" svg:stroke-color=\"#aa0000\"/></style:style>"
                                              "<style:style style:name=\"d1\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\"/></style:style>"
                                              "<style:style style:name=\"d2\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-color=\"#00ff00\"/></style:style>"
                                              "<style:style style:name=\"d3\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-color=\"#aa0000\" svg:stroke-width=\"2pt\"/></style:style>");
        const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows><table:table-row table:number-rows-repeated=\"10\"><table:table-cell office:value-type=\"float\" office:value=\"3\"/></table:table-row></table:table-rows></table:table>");
        auto read = [&](const QString &seriesStyle, Chart *c) {
            const QString series = QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A10\" chart:class=\"chart:circle\"%1>"
                                                  "<chart:data-point chart:style-name=\"d1\"/><chart:data-point chart:style-name=\"d2\"/><chart:data-point chart:style-name=\"d3\"/></chart:series>").arg(seriesStyle);
            QString why;
            const bool ok = chartOfDocument(miniChart(QStringLiteral("chart:circle"), series, styles, table), c, &why);
            if (!ok) qWarning("%s", qPrintable(why));
            return ok;
        };
        // a series with a border: "solid" alone, and the series' own color and width, say nothing more than the series; a color alone is the series' width with that color
        Chart with;
        QVERIFY(read(QStringLiteral(" chart:style-name=\"s1\""), &with));
        const auto &looks = with.plots[0].series[0].pointLooks;
        QCOMPARE(QList<int>(looks.keys()), (QList<int>{1}));
        QVERIFY(looks.value(1).line.set && !looks.value(1).line.none);
        QCOMPARE(looks.value(1).line.color, QColor("#00ff00"));
        QVERIFY(qAbs(looks.value(1).line.width - 2) < 0.01);
        QVERIFY(looks.value(1).line.dash.isEmpty());
        // a series with none: "solid" alone, and a color alone that the series' lack is not filled in, are as it was; a color is a border the style states
        Chart without;
        QVERIFY(read(QString(), &without));
        QCOMPARE(QList<int>(without.plots[0].series[0].pointLooks.keys()), (QList<int>{1, 2}));
        QVERIFY(!without.plots[0].series[0].pointLooks.contains(0));
    }

    // What a data-point's style says is that point's look, for each point of a repeated run; values past the bounds are brought in, a run of a thousand million is bounded by a series' points, and the
    // reading stays quick.
    void aRepeatedRunOfLooksGivesEachPointItsLook()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"d1\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-width=\"999999cm\" svg:stroke-color=\"#112233\"/><style:chart-properties chart:pie-offset=\"99999\"/></style:style>"
                                              "<style:style style:name=\"d2\" style:family=\"chart\"><style:chart-properties chart:pie-offset=\"abc\"/></style:style>");
        const QString table = QStringLiteral("<table:table table:name=\"local-table\"><table:table-rows><table:table-row table:number-rows-repeated=\"10\"><table:table-cell office:value-type=\"float\" office:value=\"3\"/></table:table-row></table:table-rows></table:table>");
        auto read = [&](const QString &points, Back *b) {
            const QString series = QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A10\" chart:class=\"chart:circle\">%1</chart:series>").arg(points);
            QString why;
            return readBack(odsWithObject(miniChart(QStringLiteral("chart:circle"), series, styles, table), 1), b, &why);
        };
        Back b;
        QVERIFY(read(QStringLiteral("<chart:data-point chart:repeated=\"2\"/><chart:data-point chart:style-name=\"d1\" chart:repeated=\"3\"/><chart:data-point chart:style-name=\"d2\"/>"), &b));
        QCOMPARE(b.charts.size(), 1);
        const auto &looks = b.charts[0].plots[0].series[0].pointLooks;
        QCOMPARE(int(looks.size()), 3);
        QVERIFY(!looks.contains(1) && !looks.contains(5));   // (a pull-out that is not a number says nothing)
        for (int i = 2; i <= 4; ++i) {
            QVERIFY(looks.contains(i));
            QVERIFY(looks.value(i).line.set);
            QCOMPARE(looks.value(i).line.color, QColor("#112233"));
            QVERIFY(looks.value(i).line.width > 0 && looks.value(i).line.width <= 1584.0);
            QVERIFY(looks.value(i).hasExplosion);
            QCOMPARE(looks.value(i).explosion, 400.0);
        }
        // a run of a thousand million, read straight from the chart's own document
        const QString series = QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.A1:local-table.A10\" chart:class=\"chart:circle\"><chart:data-point chart:style-name=\"d1\" chart:repeated=\"1000000000\"/></chart:series>");
        const QByteArray doc = miniChart(QStringLiteral("chart:circle"), series, styles, table);
        QString why;
        Chart huge;
        QVERIFY2(chartOfDocument(doc, &huge, &why), qPrintable(why));
        QCOMPARE(int(huge.plots[0].series[0].pointLooks.size()), jp::office::sheet::odschart::kMaxPoints);
        QVERIFY(huge.plots[0].series[0].pointLooks.value(0).line.width <= 1584.0);   // (and what each point got is bounded as a series' own properties are)
        QCOMPARE(huge.plots[0].series[0].pointLooks.value(0).explosion, 400.0);
    }

    // The whole path: an .xlsx chart whose points have looks, saved as an .ods and read and saved as an .xlsx again, keeps what the format can hold of each.
    void aPointsLookSurvivesXlsxToOdsToXlsx()
    {
        using jp::office::ChartMarker;
        using jp::office::ChartPointLook;
        auto through = [](const QString &kind, const std::function<void(jp::office::ChartSeries &)> &change) {
            Chart m = modelOf(chartPart(kind, twoSeries(), QStringLiteral("T")));
            change(m.plots[0].series[0]);
            const QString anchors = twoCell(1, 5, 6, 20, chartFrame(2, QStringLiteral("rId1"), QStringLiteral("Sales")), QString(), 1000, 2000, 3000, 4000);
            Saved s;
            QString why;
            Back b;
            if (!saveAsOds(sheetWithChart(anchors, jp::office::writeChartPart(m)), &s, &why) || !readBack(s.ods, &b, &why) || b.charts.size() != 1) {
                qWarning("%s", qPrintable(why));
                return Chart();
            }
            return b.charts[0];
        };
        const Chart pie = through(QStringLiteral("pieChart"), [](jp::office::ChartSeries &sr) {
            ChartPointLook slice;
            slice.line.set = true;
            slice.line.color = QColor("#123456");
            slice.line.width = 2;
            slice.hasExplosion = true;
            slice.explosion = 30;
            sr.pointLooks.insert(1, slice);
            sr.pointColors.insert(1, QColor("#ff8800"));
        });
        QVERIFY(!pie.plots.isEmpty());
        const ChartPointLook slice = pie.plots[0].series[0].pointLooks.value(1);
        QVERIFY(slice.line.set);
        QCOMPARE(slice.line.color, QColor("#123456"));
        QVERIFY(qAbs(slice.line.width - 2) < 0.01);
        QVERIFY(slice.hasExplosion);
        QCOMPARE(slice.explosion, 30.0);
        QCOMPARE(pie.plots[0].series[0].pointColors.value(1), QColor("#ff8800"));
        const Chart line = through(QStringLiteral("lineChart"), [](jp::office::ChartSeries &sr) {
            ChartPointLook mark;
            mark.hasMarker = true;
            mark.marker.symbol = ChartMarker::Star;
            sr.pointLooks.insert(2, mark);
        });
        QVERIFY(!line.plots.isEmpty());
        QVERIFY(line.plots[0].series[0].pointLooks.value(2).hasMarker);
        QCOMPARE(int(line.plots[0].series[0].pointLooks.value(2).marker.symbol), int(ChartMarker::Star));
        const Chart bars = through(QStringLiteral("barChart"), [](jp::office::ChartSeries &sr) {
            ChartPointLook hollow;
            hollow.noFill = true;
            sr.pointLooks.insert(0, hollow);
        });
        QVERIFY(!bars.plots.isEmpty());
        QVERIFY(bars.plots[0].series[0].pointLooks.value(0).noFill);
    }

    // Trendlines and error bars are written as the format's regression curves and error indicators, and read again as the same lines and bars; a series is held to four trendlines.
    void trendlinesAndErrorBarsAreWrittenAndReadAgain()
    {
        Chart model = jp::office::blankChart(jp::office::defaultTheme());
        jp::office::ChartPlot plot;
        plot.type = ChartType::Line;
        jp::office::ChartSeries sr;
        sr.name = QStringLiteral("S");
        sr.values << 1 << 3 << 2 << 5;
        sr.categories << "a" << "b" << "c" << "d";
        jp::office::ChartTrendline poly;
        poly.type = QStringLiteral("poly");
        poly.order = 3;
        poly.forward = 1.5;
        poly.dispEq = true;
        sr.trendlines.append(poly);
        jp::office::ChartTrendline average;
        average.type = QStringLiteral("movingAvg");
        average.period = 3;
        average.name = QStringLiteral("Smooth");
        sr.trendlines.append(average);
        for (int i = 0; i < 8; ++i) sr.trendlines.append(jp::office::ChartTrendline());
        jp::office::ChartErrorBars bars;
        bars.valueType = QStringLiteral("percentage");
        bars.value = 5;
        bars.barType = QStringLiteral("plus");
        sr.errorBars.append(bars);
        plot.series.append(sr);
        model.plots.append(plot);
        QStringList notes;
        const QByteArray document = jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, &notes);
        QCOMPARE(notes.size(), 1);
        QVERIFY2(notes[0].contains(QStringLiteral("trendlines of charts past the 4")), qPrintable(notes[0]));
        jp::office::sheet::ods::StyleStore store;
        QString why;
        QVERIFY2(jp::office::sheet::odschart::parseStyles(document, Limits(), &store, &why), qPrintable(why));
        Chart back;
        QVERIFY2(jp::office::sheet::odschart::chartFromOdf(document, store, nullptr, &back, &why, nullptr), qPrintable(why));
        const jp::office::ChartSeries &read = back.plots[0].series[0];
        QCOMPARE(int(read.trendlines.size()), 4);
        QCOMPARE(read.trendlines[0].type, QStringLiteral("poly"));
        QCOMPARE(read.trendlines[0].order, 3);
        QCOMPARE(read.trendlines[0].forward, 1.5);
        QVERIFY(read.trendlines[0].dispEq && !read.trendlines[0].dispRSqr);
        QCOMPARE(read.trendlines[1].type, QStringLiteral("movingAvg"));
        QCOMPARE(read.trendlines[1].period, 3);
        QCOMPARE(read.trendlines[1].name, QStringLiteral("Smooth"));
        QCOMPARE(int(read.errorBars.size()), 1);
        QCOMPARE(read.errorBars[0].valueType, QStringLiteral("percentage"));
        QCOMPARE(read.errorBars[0].value, 5.0);
        QCOMPARE(read.errorBars[0].barType, QStringLiteral("plus"));
    }

    // A trendline of a kind the format does not have is not written, and the copy's notes say so (the other trendlines stay).
    void aTrendlineOfAnUnknownKindIsToldAndTheRestAreKept()
    {
        Chart model = jp::office::blankChart(jp::office::defaultTheme());
        jp::office::ChartPlot plot;
        plot.type = ChartType::Line;
        jp::office::ChartSeries sr;
        sr.name = QStringLiteral("S");
        sr.values << 1 << 3 << 2;
        sr.categories << "a" << "b" << "c";
        jp::office::ChartTrendline odd;
        odd.type = QStringLiteral("spline");
        sr.trendlines.append(odd);
        jp::office::ChartTrendline linear;
        linear.type = QStringLiteral("linear");
        sr.trendlines.append(linear);
        plot.series.append(sr);
        model.plots.append(plot);
        QStringList notes;
        const QByteArray document = jp::office::sheet::odschart::chartToOdf(model, 4000000, 3000000, &notes);
        QCOMPARE(notes.size(), 1);
        QVERIFY2(notes[0].contains(QStringLiteral("trendlines of a kind the format does not have")), qPrintable(notes[0]));
        QCOMPARE(document.count("<chart:regression-curve "), 1);
    }

    // The data table, written as the extension element after the legend with its borders, keys, line, fill, and text in its style, and read again after an .ods is opened.
    void aDataTableSurvivesSaveAndReopenAsOds()
    {
        Chart before, after;
        QByteArray xml;
        QString why;
        QVERIFY2(throughOds([](Chart *c) {
            c->dataTable.present = true;
            c->dataTable.horzBorder = true;
            c->dataTable.vertBorder = false;
            c->dataTable.outline = true;
            c->dataTable.keys = true;
            c->dataTable.line.set = true;
            c->dataTable.line.color = QColor(0x22, 0x44, 0x66);
            c->dataTable.line.width = 2;
            c->dataTable.fill = QColor(0xEE, 0xDD, 0xCC);
            c->dataTable.font.size = 9;
            c->dataTable.font.bold = 1;
        }, &before, &after, &xml, &why), qPrintable(why));
        QVERIFY(before.dataTable.present);
        QVERIFY(xml.contains("<loext:data-table chart:style-name=\""));
        QVERIFY(xml.contains("loext:show-keys=\"true\"") && xml.contains("loext:show-vertical-border=\"false\"") && xml.contains("loext:show-horizontal-border=\"true\""));
        QVERIFY(xml.indexOf("<chart:legend") < 0 || xml.indexOf("<chart:legend") < xml.indexOf("<loext:data-table"));
        QVERIFY(xml.indexOf("<loext:data-table") < xml.indexOf("<chart:plot-area"));
        QVERIFY(after.dataTable.present);
        QCOMPARE(after.dataTable.horzBorder, before.dataTable.horzBorder);
        QCOMPARE(after.dataTable.vertBorder, before.dataTable.vertBorder);
        QCOMPARE(after.dataTable.outline, before.dataTable.outline);
        QCOMPARE(after.dataTable.keys, before.dataTable.keys);
        QCOMPARE(after.dataTable.line.color, before.dataTable.line.color);
        QCOMPARE(after.dataTable.line.width, before.dataTable.line.width);
        QCOMPARE(after.dataTable.fill, before.dataTable.fill);
        QCOMPARE(after.dataTable.font.size, before.dataTable.font.size);
        QCOMPARE(after.dataTable.font.bold, before.dataTable.font.bold);
    }

    // Drop lines have no form in the standard or in the other suites' extensions: the project's own element in the plot area, with the line's look in its style.
    void dropLinesSurviveSaveAndReopenAsOds()
    {
        Chart before, after;
        QByteArray xml;
        QString why;
        QVERIFY2(throughOds([](Chart *c) {
            c->plots[0].dropLines = true;
            c->plots[0].dropLine.set = true;
            c->plots[0].dropLine.color = QColor(0x80, 0x10, 0x20);
            c->plots[0].dropLine.width = 1.5;
        }, &before, &after, &xml, &why), qPrintable(why));
        QVERIFY(before.plots[0].dropLines);
        QVERIFY(xml.contains("<jo:drop-lines jo:plot=\"0\" chart:style-name=\""));
        QVERIFY(!xml.contains("stock-range-line") && !xml.contains("stock-gain-marker"));
        QVERIFY(after.plots[0].dropLines && !after.plots[0].hiLowLines && !after.plots[0].upDownBars);
        QCOMPARE(after.plots[0].dropLine.color, before.plots[0].dropLine.color);
        QCOMPARE(after.plots[0].dropLine.width, before.plots[0].dropLine.width);
    }

    // High-low lines are the standard's range line of the plot area.
    void highLowLinesSurviveSaveAndReopenAsOds()
    {
        Chart before, after;
        QByteArray xml;
        QString why;
        QVERIFY2(throughOds([](Chart *c) {
            c->plots[0].hiLowLines = true;
            c->plots[0].hiLowLine.set = true;
            c->plots[0].hiLowLine.color = QColor(0x10, 0x90, 0x30);
            c->plots[0].hiLowLine.width = 2.5;
        }, &before, &after, &xml, &why), qPrintable(why));
        QVERIFY(before.plots[0].hiLowLines);
        QVERIFY(xml.contains("<chart:stock-range-line jo:plot=\"0\" chart:style-name=\""));
        QVERIFY(!xml.contains("<jo:drop-lines") && !xml.contains("stock-gain-marker"));
        QVERIFY(after.plots[0].hiLowLines && !after.plots[0].dropLines && !after.plots[0].upDownBars);
        QCOMPARE(after.plots[0].hiLowLine.color, before.plots[0].hiLowLine.color);
        QCOMPARE(after.plots[0].hiLowLine.width, before.plots[0].hiLowLine.width);
    }

    // Up and down bars are the standard's gain and loss markers, each with its fill and border; their gap is the project's attribute of the plot area's style.
    void upAndDownBarsSurviveSaveAndReopenAsOds()
    {
        Chart before, after;
        QByteArray xml;
        QString why;
        QVERIFY2(throughOds([](Chart *c) {
            ChartPlot &p = c->plots[0];
            p.upDownBars = true;
            p.upBarFill = QColor(0x11, 0xAA, 0x33);
            p.downBarFill = QColor(0xCC, 0x22, 0x11);
            p.upBarLine.set = true;
            p.upBarLine.color = QColor(0x00, 0x55, 0x00);
            p.downBarLine.set = true;
            p.downBarLine.none = true;
            p.upDownGap = 80;
        }, &before, &after, &xml, &why), qPrintable(why));
        QVERIFY(before.plots[0].upDownBars);
        QVERIFY(xml.contains("<chart:stock-gain-marker jo:plot=\"0\" chart:style-name=\"") && xml.contains("<chart:stock-loss-marker jo:plot=\"0\" chart:style-name=\""));
        QVERIFY(xml.contains("jo:up-down-gap=\"80\""));
        QVERIFY(!xml.contains("<jo:drop-lines") && !xml.contains("stock-range-line"));
        const ChartPlot &p = after.plots[0];
        QVERIFY(p.upDownBars && !p.dropLines && !p.hiLowLines);
        QCOMPARE(p.upBarFill, before.plots[0].upBarFill);
        QCOMPARE(p.downBarFill, before.plots[0].downBarFill);
        QCOMPARE(p.upBarLine.color, before.plots[0].upBarLine.color);
        QVERIFY(p.downBarLine.none);
        QCOMPARE(p.upDownGap, 80);
    }

    // A chart with none of the four parts is written without any of their elements, whatever the unused settings hold, and the notice names none of them.
    void aChartWithoutTheFourPartsIsWrittenAsBefore()
    {
        Chart plain = modelOf(chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Plain")));
        QStringList notes;
        const QByteArray base = jp::office::sheet::odschart::chartToOdf(plain, 4000000, 3000000, &notes);
        QVERIFY(!base.contains("data-table") && !base.contains("stock-") && !base.contains("drop-lines") && !base.contains("up-down-gap"));
        QVERIFY(notes.isEmpty());
        // (settings of parts that are off change nothing)
        Chart unused = plain;
        unused.dataTable.keys = true;
        unused.dataTable.fill = QColor(Qt::red);
        unused.plots[0].dropLine.set = true;
        unused.plots[0].hiLowLine.color = QColor(Qt::blue);
        unused.plots[0].upBarFill = QColor(Qt::green);
        unused.plots[0].upDownGap = 20;
        QCOMPARE(jp::office::sheet::odschart::chartToOdf(unused, 4000000, 3000000, nullptr), base);
        // (and the four on are told no more)
        Chart all = plain;
        all.dataTable.present = true;
        all.plots[0].dropLines = all.plots[0].hiLowLines = all.plots[0].upDownBars = true;
        notes.clear();
        const QByteArray full = jp::office::sheet::odschart::chartToOdf(all, 4000000, 3000000, &notes);
        QVERIFY(full != base);
        QVERIFY2(notes.isEmpty(), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // The other suites' form: the extension's data table and the standard's stock elements in a line chart are read.
    void theDataTableAndTheBarsOfAnotherProgramAreRead()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"dt\" style:family=\"chart\"><style:chart-properties loext:show-horizontal-border=\"false\" loext:show-vertical-border=\"true\" loext:show-outline=\"false\" loext:show-keys=\"true\"/>"
                                              "<style:graphic-properties draw:stroke=\"solid\" svg:stroke-color=\"#336699\"/></style:style>"
                                              "<style:style style:name=\"up\" style:family=\"chart\"><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#00ff00\"/></style:style>"
                                              "<style:style style:name=\"dn\" style:family=\"chart\"><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#ff0000\"/></style:style>"
                                              "<style:style style:name=\"rg\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-color=\"#0000ff\"/></style:style>"
                                              "<style:style style:name=\"p1\" style:family=\"chart\"/>");
        const Chart c = readOfOtherForm(QStringLiteral("<chart:stock-gain-marker chart:style-name=\"up\"/><chart:stock-loss-marker chart:style-name=\"dn\"/><chart:stock-range-line chart:style-name=\"rg\"/>"),
                                        QStringLiteral("<loext:data-table chart:style-name=\"dt\"/>"), styles);
        QVERIFY(c.dataTable.present && c.dataTable.keys && c.dataTable.vertBorder && !c.dataTable.horzBorder && !c.dataTable.outline);
        QCOMPARE(c.dataTable.line.color, QColor(0x33, 0x66, 0x99));
        QVERIFY(c.plots[0].upDownBars && c.plots[0].hiLowLines && !c.plots[0].dropLines);
        QCOMPARE(c.plots[0].upBarFill, QColor(0, 255, 0));
        QCOMPARE(c.plots[0].downBarFill, QColor(255, 0, 0));
        QCOMPARE(c.plots[0].hiLowLine.color, QColor(0, 0, 255));
    }

    // An element in the wrong place (in the chart, inside a series, the table inside the plot area) is ignored; of the elements repeated thousands of times for one plot the FIRST of each kind is
    // the one read (the model holds the first one's look, and nothing is made for the others); junk values fall back to the defaults, and the gap is held to 0 to 500.
    void theFourPartsOfAHostileFileAreIgnoredOrBounded()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"dt\" style:family=\"chart\"><style:chart-properties loext:show-keys=\"maybe\" loext:show-outline=\"1\"/>"
                                              "<style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"nonsense\" draw:stroke=\"solid\" svg:stroke-width=\"-4pt\" svg:stroke-color=\"#12\"/></style:style>"
                                              "<style:style style:name=\"p1\" style:family=\"chart\"><style:chart-properties jo:up-down-gap=\"99999999999999999999\"/></style:style>");
        const QString parts = QStringLiteral("<chart:stock-range-line chart:style-name=\"dt\"/><chart:stock-gain-marker chart:style-name=\"dt\"/><jo:drop-lines chart:style-name=\"dt\"/><loext:data-table chart:style-name=\"dt\"/>");
        const Chart wrong = readOfOtherForm(QStringLiteral("<loext:data-table chart:style-name=\"dt\"/>"), QString(), styles, QStringLiteral("<chart:stock-range-line chart:style-name=\"dt\"/><chart:stock-gain-marker chart:style-name=\"dt\"/><jo:drop-lines chart:style-name=\"dt\"/>"));
        QVERIFY(!wrong.dataTable.present);
        QVERIFY(!wrong.plots.isEmpty());
        QVERIFY(!wrong.plots[0].hiLowLines && !wrong.plots[0].upDownBars && !wrong.plots[0].dropLines);
        // (inside a series: grandchildren of the plot area)
        const Chart inside = readOfOtherForm(QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.B1:local-table.B3\" chart:class=\"chart:line\">") + parts + QStringLiteral("</chart:series>"), QString(), styles);
        QVERIFY(!inside.dataTable.present);
        QCOMPARE(int(inside.plots.size()), 1);
        QCOMPARE(int(inside.plots[0].series.size()), 2);
        QVERIFY(!inside.plots[0].hiLowLines && !inside.plots[0].upDownBars && !inside.plots[0].dropLines);
        // repeated 5000 times, the first of each kind unlike the others: the first is the one read
        const QString looks = QStringLiteral("<style:style style:name=\"r1\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-color=\"#ff0000\"/></style:style>"
                                             "<style:style style:name=\"r2\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-color=\"#0000ff\"/></style:style>"
                                             "<style:style style:name=\"g1\" style:family=\"chart\"><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#00ff00\"/></style:style>"
                                             "<style:style style:name=\"g2\" style:family=\"chart\"><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#0000ff\"/></style:style>"
                                             "<style:style style:name=\"t1\" style:family=\"chart\"><style:chart-properties loext:show-keys=\"true\"/><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#112233\"/></style:style>"
                                             "<style:style style:name=\"t2\" style:family=\"chart\"><style:chart-properties loext:show-keys=\"false\"/><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#ffffff\"/></style:style>");
        QString many = QStringLiteral("<chart:stock-gain-marker chart:style-name=\"g1\"/><chart:stock-range-line chart:style-name=\"r1\"/><jo:drop-lines chart:style-name=\"r1\"/>");
        QString manyTables = QStringLiteral("<loext:data-table chart:style-name=\"t1\"/>");
        for (int i = 0; i < 5000; ++i) {
            many += QStringLiteral("<chart:stock-gain-marker chart:style-name=\"g2\"/><chart:stock-range-line chart:style-name=\"r2\"/><jo:drop-lines chart:style-name=\"r2\"/>");
            manyTables += QStringLiteral("<loext:data-table chart:style-name=\"t2\"/>");
        }
        QStringList notes;
        const Chart repeated = readOfOtherForm(many, manyTables, styles + looks, QString(), &notes);
        QCOMPARE(int(repeated.plots.size()), 1);
        QCOMPARE(int(repeated.plots[0].series.size()), 1);
        QVERIFY(notes.isEmpty());
        QVERIFY(repeated.dataTable.present && repeated.dataTable.keys);
        QCOMPARE(repeated.dataTable.fill, QColor(0x11, 0x22, 0x33));
        QVERIFY(repeated.plots[0].dropLines && repeated.plots[0].hiLowLines && repeated.plots[0].upDownBars);
        QCOMPARE(repeated.plots[0].hiLowLine.color, QColor(255, 0, 0));
        QCOMPARE(repeated.plots[0].dropLine.color, QColor(255, 0, 0));
        QCOMPARE(repeated.plots[0].upBarFill, QColor(0, 255, 0));
        QVERIFY(!repeated.plots[0].downBarFill.isValid());
        // junk values: no key, no color, no width
        const Chart junk = readOfOtherForm(QStringLiteral("<chart:stock-gain-marker chart:style-name=\"dt\"/>"), QStringLiteral("<loext:data-table chart:style-name=\"dt\"/>"), styles);
        QVERIFY(junk.dataTable.present && !junk.dataTable.keys && !junk.dataTable.outline);
        QVERIFY(!junk.dataTable.fill.isValid());
        QVERIFY(!(junk.dataTable.line.width < 0));
        QVERIFY(!junk.plots[0].upBarFill.isValid());
        // the gap: past the range it is held to it (an integer too large for a number is junk and leaves the usual 150)
        const auto gapOf = [&](const char *text) {
            const QString st = QStringLiteral("<style:style style:name=\"p1\" style:family=\"chart\"><style:chart-properties jo:up-down-gap=\"%1\"/></style:style>").arg(QLatin1String(text));
            return readOfOtherForm(QStringLiteral("<chart:stock-gain-marker chart:style-name=\"g1\"/>"), QString(), looks + st).plots[0].upDownGap;
        };
        QCOMPARE(gapOf("9999"), 500);
        QCOMPARE(gapOf("-5"), 0);
        QCOMPARE(gapOf("250"), 250);
        QCOMPARE(gapOf("99999999999999999999"), 150);
    }

    // With no jo:plot (another program's file) the elements go on the first line, area, or stock plot; a number that names no plot, or a plot that takes none (a bar plot), or is not a number, leaves them out.
    void thePlotAnElementNamesIsTheOneItGoesOn()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"r1\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-color=\"#ff0000\"/></style:style>"
                                              "<style:style style:name=\"p1\" style:family=\"chart\"/>");
        const QString bar = QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.B1:local-table.B3\" chart:class=\"chart:bar\"/>");
        const QString area = QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.B1:local-table.B3\" chart:class=\"chart:area\"/>");
        // plots: line (0), bar (1), area (2)
        const auto read = [&](const char *at) {
            return readOfOtherForm(bar + area + QStringLiteral("<jo:drop-lines %1 chart:style-name=\"r1\"/>").arg(QLatin1String(at)), QString(), styles);
        };
        const Chart none = read("");
        QCOMPARE(int(none.plots.size()), 3);
        QVERIFY(none.plots[0].dropLines && !none.plots[1].dropLines && !none.plots[2].dropLines);
        const Chart second = read("jo:plot=\"2\"");
        QVERIFY(!second.plots[0].dropLines && !second.plots[1].dropLines && second.plots[2].dropLines);
        QCOMPARE(second.plots[2].dropLine.color, QColor(255, 0, 0));
        for (const char *bad : {"jo:plot=\"1\"", "jo:plot=\"3\"", "jo:plot=\"-1\"", "jo:plot=\"x\"", "jo:plot=\"\""}) {
            const Chart c = read(bad);
            QVERIFY2(!c.plots[0].dropLines && !c.plots[1].dropLines && !c.plots[2].dropLines, bad);
        }
        // nothing in the chart takes them: the elements are told as left out
        QStringList notes;
        const Chart barOnly = readOfOtherForm(QStringLiteral("<chart:stock-range-line chart:style-name=\"r1\"/>"), QString(), styles, QString(), &notes, QStringLiteral("chart:bar"));
        QVERIFY(!barOnly.plots[0].hiLowLines);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("high-low lines")), qPrintable(notes.join(QLatin1Char('|'))));
        // (and a chart with none of the elements is told nothing)
        notes.clear();
        readOfOtherForm(QString(), QString(), styles, QString(), &notes, QStringLiteral("chart:bar"));
        QVERIFY(notes.isEmpty());
    }

    // Parts of a plot that is not the first are kept on it: a second drawing's drop lines stay on it, and two drawings keep their own high-low lines and bars.
    void thePartsOfASecondPlotStayOnIt()
    {
        {
            Chart before, after;
            QByteArray xml;
            QString why;
            QVERIFY2(throughOds([](Chart *c) {
                ChartPlot q = c->plots[0];
                q.type = ChartType::Area;
                for (auto &s : q.series) s.name += QStringLiteral(" (area)");
                q.dropLines = true;
                q.dropLine.set = true;
                q.dropLine.color = QColor(0x80, 0x10, 0x20);
                c->plots.append(q);
            }, &before, &after, &xml, &why), qPrintable(why));
            QCOMPARE(int(after.plots.size()), 2);
            QCOMPARE(int(after.plots[1].type), int(ChartType::Area));
            QVERIFY(!after.plots[0].dropLines);
            QVERIFY(after.plots[1].dropLines);
            QCOMPARE(after.plots[1].dropLine.color, QColor(0x80, 0x10, 0x20));
            QVERIFY(xml.contains("<jo:drop-lines jo:plot=\"1\" "));
        }
        Chart c = modelOf(chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Parts")));
        ChartPlot q = c.plots[0];
        q.type = ChartType::Area;
        for (auto &s : q.series) s.name += QStringLiteral(" (area)");
        for (ChartPlot *p : {&c.plots[0], &q}) {
            p->hiLowLines = true;
            p->upDownBars = true;
            p->hiLowLine.set = true;
            p->upBarFill = QColor(0x11, 0xAA, 0x33);
            p->downBarFill = QColor(0xCC, 0x22, 0x11);
        }
        c.plots[0].hiLowLine.color = QColor(0x10, 0x20, 0x30);
        c.plots[0].upDownGap = 60;
        q.hiLowLine.color = QColor(0x90, 0x80, 0x70);
        q.upBarFill = QColor(0x01, 0x02, 0x03);
        q.upDownGap = 300;
        c.plots.append(q);
        QByteArray xml;
        const Chart after = throughOdf(c, &xml);
        QCOMPARE(int(after.plots.size()), 2);
        QCOMPARE(after.plots[0].hiLowLine.color, QColor(0x10, 0x20, 0x30));
        QCOMPARE(after.plots[1].hiLowLine.color, QColor(0x90, 0x80, 0x70));
        QCOMPARE(after.plots[0].upBarFill, QColor(0x11, 0xAA, 0x33));
        QCOMPARE(after.plots[1].upBarFill, QColor(0x01, 0x02, 0x03));
        QCOMPARE(after.plots[0].downBarFill, QColor(0xCC, 0x22, 0x11));
        QCOMPARE(after.plots[1].downBarFill, QColor(0xCC, 0x22, 0x11));
        QCOMPARE(after.plots[0].upDownGap, 60);
        QCOMPARE(after.plots[1].upDownGap, 300);
        QVERIFY(xml.contains("<chart:stock-range-line jo:plot=\"0\" ") && xml.contains("<jo:stock-range-line jo:plot=\"1\" "));
        QVERIFY(xml.contains("<jo:stock-gain-marker jo:plot=\"1\" ") && xml.contains("<jo:stock-loss-marker jo:plot=\"1\" "));
    }

    // A gradient, pattern, or picture fill of a data table or of the bars is not kept (a solid color is); the loss is told, and a solid fill says nothing.
    void aFillTheDataTableOrTheBarsCannotKeepIsTold()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"up\" style:family=\"chart\"><style:graphic-properties draw:fill=\"gradient\" draw:fill-gradient-name=\"G1\"/></style:style>"
                                              "<style:style style:name=\"dn\" style:family=\"chart\"><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#ff0000\"/></style:style>"
                                              "<style:style style:name=\"dt\" style:family=\"chart\"><style:graphic-properties draw:fill=\"hatch\"/></style:style>"
                                              "<style:style style:name=\"ts\" style:family=\"chart\"><style:graphic-properties draw:fill=\"solid\" draw:fill-color=\"#00ff00\"/></style:style>"
                                              "<style:style style:name=\"p1\" style:family=\"chart\"/>");
        const QString fills = QStringLiteral("gradient and pattern fills of charts");
        QStringList notes;
        readOfOtherForm(QStringLiteral("<chart:stock-gain-marker chart:style-name=\"up\"/><chart:stock-loss-marker chart:style-name=\"dn\"/>"), QString(), styles, QString(), &notes);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(fills), qPrintable(notes.join(QLatin1Char('|'))));
        notes.clear();
        readOfOtherForm(QString(), QStringLiteral("<loext:data-table chart:style-name=\"dt\"/>"), styles, QString(), &notes);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(fills), qPrintable(notes.join(QLatin1Char('|'))));
        notes.clear();
        readOfOtherForm(QStringLiteral("<chart:stock-gain-marker chart:style-name=\"dn\"/>"), QStringLiteral("<loext:data-table chart:style-name=\"ts\"/>"), styles, QString(), &notes);
        QVERIFY2(notes.isEmpty(), qPrintable(notes.join(QLatin1Char('|'))));
        // a data table of a chart that keeps a gradient of its own is told on the save
        Chart c = modelOf(chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Kept")));
        c.dataTable.present = true;
        notes.clear();
        jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, &notes);
        QVERIFY(notes.isEmpty());
        c.dataTable.kept.fill = "<a:gradFill/>";
        jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, &notes);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(fills), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // A data table that says nothing of its borders or keys shows them (another program's file); the four our own writer writes are kept as they are.
    void aDataTableWithNoSettingsShowsEverything()
    {
        const Chart c = readOfOtherForm(QString(), QStringLiteral("<loext:data-table chart:style-name=\"dt\"/>"),
                                        QStringLiteral("<style:style style:name=\"dt\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\"/></style:style><style:style style:name=\"p1\" style:family=\"chart\"/>"));
        QVERIFY(c.dataTable.present && c.dataTable.horzBorder && c.dataTable.vertBorder && c.dataTable.outline && c.dataTable.keys);
        const Chart off = readOfOtherForm(QString(), QStringLiteral("<loext:data-table chart:style-name=\"dt\"/>"),
                                          QStringLiteral("<style:style style:name=\"dt\" style:family=\"chart\"><style:chart-properties loext:show-horizontal-border=\"false\" loext:show-vertical-border=\"false\" loext:show-outline=\"false\" loext:show-keys=\"false\"/></style:style>"
                                                         "<style:style style:name=\"p1\" style:family=\"chart\"/>"));
        QVERIFY(off.dataTable.present && !off.dataTable.horzBorder && !off.dataTable.vertBorder && !off.dataTable.outline && !off.dataTable.keys);
    }

    // A stock chart and a line chart with none of the parts are written as before: the plot area has the axes, the series, and the wall, and nothing between the legend and the plot area (the
    // shape of the code that wrote them before the parts: legend, then the plot area's opening tag with its axes, the series, and the wall closing it).
    void aStockChartAndALineChartWithNoPartsAreWrittenAsBefore()
    {
        const QRegularExpression plotArea(QStringLiteral("<chart:plot-area [^>]*chart:data-source-has-labels=\"both\">(<chart:axis [^>]*/>|<chart:axis [^>]*>.*?</chart:axis>)*(<chart:series .*?</chart:series>|<chart:series [^>]*/>)+<chart:wall chart:style-name=\"[^\"]*\"/></chart:plot-area>"),
                                          QRegularExpression::DotMatchesEverythingOption);
        for (const int count : {0, 3, 4}) {
            QVector<SeriesSpec> series = twoSeries();
            while (count && series.size() < count) {
                SeriesSpec more = series[0];
                more.name = QStringLiteral("Third%1").arg(series.size());
                more.nameRef = QStringLiteral("Sheet1!$%1$1").arg(QChar(char('B' + int(series.size()))));
                more.valRef = QStringLiteral("Sheet1!$%1$2:$%1$4").arg(QChar(char('B' + int(series.size()))));
                series << more;
            }
            QByteArray part = chartPart(count ? QStringLiteral("stockChart") : QStringLiteral("lineChart"), series, QStringLiteral("Prices"));
            if (count)
                part.replace("<c:axId val=\"111\"/><c:axId val=\"222\"/></c:stockChart>",
                             QByteArray("<c:hiLowLines/>") + (count == 4 ? "<c:upDownBars><c:gapWidth val=\"150\"/></c:upDownBars>" : "") + "<c:axId val=\"111\"/><c:axId val=\"222\"/></c:stockChart>");
            const Chart c = modelOf(part);
            if (count) QVERIFY(c.plots[0].stock && c.plots[0].hiLowLines && c.plots[0].upDownBars == (count == 4));
            const QString xml = QString::fromUtf8(jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr));
            QVERIFY2(!xml.contains(QStringLiteral("stock-range-line")) && !xml.contains(QStringLiteral("stock-gain-marker")) && !xml.contains(QStringLiteral("stock-loss-marker")) && !xml.contains(QStringLiteral("jo:")) && !xml.contains(QStringLiteral("data-table")), qPrintable(QString::number(count)));
            const QRegularExpressionMatch m = plotArea.match(xml);
            QVERIFY2(m.hasMatch(), qPrintable(QString::number(count)));
            QVERIFY(xml.contains(QStringLiteral("</chart:series><chart:wall chart:style-name=\"")));
            QVERIFY(xml.contains(count ? QStringLiteral("chart:japanese-candle-stick=\"%1\"").arg(count == 4 ? QStringLiteral("true") : QStringLiteral("false")) : QStringLiteral("chart:symbol-type")));
        }
    }

    // Two plots of one kind: each series names its plot (the project's jo:plot), and each plot keeps its own look; whatever the format cannot place is told.
    // The helper makes the chart: the first plot as the file has it, a second of the same kind with other colors, markers, smoothing, gap, overlap, and grouping.
    static Chart twoPlotsOfOneKind(const QString &kind, bool secondAxes)
    {
        Chart c = modelOf(chartPart(kind, twoSeries(), QStringLiteral("Two")));
        ChartPlot q = c.plots[0];
        for (auto &s : q.series) {
            s.name += QStringLiteral(" 2");
            s.color = QColor(0x20, 0x90, 0x30);
            s.smooth = true;
        }
        for (auto &s : c.plots[0].series) s.marker.symbol = ChartMarker::Circle;
        for (auto &s : q.series) s.marker.symbol = ChartMarker::None;   // (the second plot has no markers)
        q.markers = false;
        q.gapWidth = 30;
        q.overlap = -20;
        q.grouping = jp::office::ChartGrouping::Stacked;
        if (secondAxes) {
            ChartAxis a = c.axes[0], b = c.axes[1];
            a.id = 333;
            a.crossId = 444;
            b.id = 444;
            b.crossId = 333;
            b.position = QStringLiteral("r");
            c.axes << a << b;
            q.axisIds[0] = 333;
            q.axisIds[1] = 444;
        }
        c.plots.append(q);
        return c;
    }

    void twoPlotsOfOneKindOnTwoAxesComeBackAsTwo()
    {
        const Chart c = twoPlotsOfOneKind(QStringLiteral("lineChart"), true);
        QByteArray xml;
        QStringList notes;
        QVERIFY(jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, &notes).contains("jo:plot=\"1\""));
        const Chart after = throughOdf(c, &xml);
        QCOMPARE(int(after.plots.size()), 2);
        QCOMPARE(int(after.plots[0].series.size()), 2);
        QCOMPARE(int(after.plots[1].series.size()), 2);
        QCOMPARE(after.plots[1].series[0].name, QStringLiteral("East 2"));
        QCOMPARE(after.plots[0].series[0].name, QStringLiteral("East"));
        QCOMPARE(after.plots[1].series[0].color, QColor(0x20, 0x90, 0x30));
        QVERIFY(after.plots[1].series[0].smooth && !after.plots[0].series[0].smooth);
        QVERIFY(after.plots[0].markers && !after.plots[1].markers);
        // the second axes are not kept by this format, and the save says so
        QVERIFY(notes.contains(QStringLiteral("secondary axes of charts (their series are drawn on the first axes)")));
    }

    void twoPlotsOfOneKindOnTheSameAxisKeepTheirLooksAndTheDrawing()
    {
        for (const QString kind : {QStringLiteral("lineChart"), QStringLiteral("barChart")}) {
            const Chart c = twoPlotsOfOneKind(kind, false);
            QByteArray xml;
            const Chart after = throughOdf(c, &xml);
            QVERIFY2(after.plots.size() == 2, qPrintable(kind));
            QVERIFY2(after.plots[0].series.size() == 2 && after.plots[1].series.size() == 2, qPrintable(kind));
            QVERIFY2(after.plots[0].markers && !after.plots[1].markers, qPrintable(kind));
            QCOMPARE(int(after.plots[1].grouping), int(jp::office::ChartGrouping::Stacked));
            QCOMPARE(int(after.plots[0].grouping), int(c.plots[0].grouping));
            if (c.plots[0].type == ChartType::Bar) {
                QCOMPARE(after.plots[1].gapWidth, 30);
                QCOMPARE(after.plots[1].overlap, -20);
                QCOMPARE(after.plots[0].gapWidth, c.plots[0].gapWidth);
                QCOMPARE(after.plots[0].overlap, c.plots[0].overlap);
            }
            // what a person sees: the chart drawn from the model before and after is the same picture
            const QByteArray svgBefore = jp::office::chartSvg(c, QSizeF(400, 300)), svgAfter = jp::office::chartSvg(after, QSizeF(400, 300));
            qsizetype firstDifference = 0;
            while (firstDifference < svgBefore.size() && firstDifference < svgAfter.size() && svgBefore[firstDifference] == svgAfter[firstDifference]) ++firstDifference;
            QVERIFY2(svgBefore == svgAfter, qPrintable(kind + QStringLiteral(": the drawings differ at byte %1: before \"%2\", after \"%3\"").arg(firstDifference).arg(QString::fromUtf8(svgBefore.mid(firstDifference, 60)), QString::fromUtf8(svgAfter.mid(firstDifference, 60)))));
        }
    }

    void anIndexThatIsMissingOutOfRangeJunkOrOfAnotherKindIsIgnored()
    {
        const Chart c = twoPlotsOfOneKind(QStringLiteral("lineChart"), false);
        const QByteArray good = jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr);
        const auto read = [](const QByteArray &xml) {
            jp::office::sheet::ods::StyleStore store;
            QString why;
            Chart back;
            if (!jp::office::sheet::odschart::parseStyles(xml, Limits(), &store, &why) || !jp::office::sheet::odschart::chartFromOdf(xml, store, nullptr, &back, &why, nullptr)) qWarning("%s", qPrintable(why));
            return back;
        };
        QCOMPARE(int(read(good).plots.size()), 2);
        // another program's file (no index): one plot of the kind, as before
        QByteArray none = good;
        none.replace(" jo:plot=\"1\"", "").replace(" jo:plot=\"0\"", "");
        QCOMPARE(int(read(none).plots.size()), 1);
        for (const char *bad : {"abc", "-1", "9999999", "", "1.5", "99999999999999999999"}) {
            QByteArray x = good;
            x.replace("jo:plot=\"1\" chart:", QByteArray("jo:plot=\"") + bad + "\" chart:");
            x.replace(" jo:plot=\"1\">", QByteArray(" jo:plot=\"") + bad + "\">");
            const Chart back = read(x);
            QVERIFY2(back.plots.size() == 1 && back.plots[0].series.size() == 4, bad);
        }
        // two plots that name the same place are one plot; a series that names a plot of another kind than its own goes by its kind, and does not join that plot
        QByteArray same = good;
        same.replace(" jo:plot=\"1\">", " jo:plot=\"0\">");
        QCOMPARE(int(read(same).plots.size()), 1);
        QCOMPARE(int(read(same).plots[0].series.size()), 4);
        QByteArray other = good;
        const QRegularExpression second(QStringLiteral("chart:class=\"chart:line\"( chart:style-name=\"ch[0-9]+\") jo:plot=\"1\""));
        QString text = QString::fromUtf8(other);
        QVERIFY(text.contains(second));
        text.replace(second, QStringLiteral("chart:class=\"chart:bar\"\\1 jo:plot=\"0\""));
        const Chart back = read(text.toUtf8());
        QCOMPARE(int(back.plots.size()), 2);
        QCOMPARE(int(back.plots[0].type), int(ChartType::Line));
        QCOMPARE(int(back.plots[1].type), int(ChartType::Bar));
        QCOMPARE(int(back.plots[0].series.size()), 2);
        QCOMPARE(int(back.plots[1].series.size()), 2);
    }

    void thePartsOfASecondPlotOfTheSameKindStayOnIt()
    {
        Chart c = twoPlotsOfOneKind(QStringLiteral("lineChart"), false);
        c.plots[0].dropLines = true;
        c.plots[0].dropLine.set = true;
        c.plots[0].dropLine.color = QColor(0x10, 0x20, 0x30);
        c.plots[1].dropLines = true;
        c.plots[1].dropLine.set = true;
        c.plots[1].dropLine.color = QColor(0x80, 0x70, 0x60);
        c.plots[1].hiLowLines = true;
        c.plots[1].hiLowLine.set = true;
        c.plots[1].hiLowLine.color = QColor(0x01, 0x02, 0x03);
        QByteArray xml;
        const Chart after = throughOdf(c, &xml);
        QCOMPARE(int(after.plots.size()), 2);
        QVERIFY(after.plots[0].dropLines && after.plots[1].dropLines);
        QCOMPARE(after.plots[0].dropLine.color, QColor(0x10, 0x20, 0x30));
        QCOMPARE(after.plots[1].dropLine.color, QColor(0x80, 0x70, 0x60));
        QVERIFY(!after.plots[0].hiLowLines);
        QVERIFY(after.plots[1].hiLowLines);
        QCOMPARE(after.plots[1].hiLowLine.color, QColor(0x01, 0x02, 0x03));
        // a part of a later plot of a shared kind names its plot only by the new attribute (a build that does not know it leaves the part out, and does not put it on another plot)
        QVERIFY(xml.contains("<jo:drop-lines jo:plot-position=\"1\" chart:style-name="));
        QVERIFY(!xml.contains("<jo:drop-lines jo:plot=\"1\""));
        QVERIFY(xml.contains("<jo:drop-lines jo:plot=\"0\" jo:plot-position=\"0\" chart:style-name="));
    }

    // A chart with one plot of each kind is written as it always was. What this really proves: the text is the same with the switch on as off, so the new paths add nothing to such a chart (the text of
    // the old writer cannot be had here, so it does not prove the switch itself matches the old writer). What proves it has no plot attribute is the check that no jo:plot is in the text, and the series
    // start tag is also matched against the attribute order the old writer used. The last part shows the switch does change the text of a chart that has a shared kind, so the comparison is not empty.
    void aChartWithOnePlotOfEachKindIsWrittenAsBefore()
    {
        const QRegularExpression start(QStringLiteral("<chart:series chart:values-cell-range-address=\"[^\"]*\"( chart:label-cell-address=\"[^\"]*\")? chart:class=\"chart:[a-z-]+\" chart:style-name=\"[^\"]*\">"));
        for (const QString kind : {QStringLiteral("lineChart"), QStringLiteral("barChart"), QStringLiteral("pieChart")}) {
            Chart c = modelOf(chartPart(kind, twoSeries(), QStringLiteral("One")));
            if (kind == QLatin1String("barChart")) {
                ChartPlot q = c.plots[0];
                q.type = ChartType::Line;
                for (auto &s : q.series) s.name += QStringLiteral(" 2");
                c.plots.append(q);   // a bar plot and a line plot: one of each kind
            }
            const QByteArray now = jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr);
            QByteArray forced;
            {
                OneKindOnePlotScope forceOld;
                forced = jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr);
            }
            QVERIFY2(now == forced, qPrintable(kind));
            const QString xml = QString::fromUtf8(now);
            QVERIFY2(!xml.contains(QStringLiteral("jo:plot")) && !xml.contains(QStringLiteral("jo:plot-settings")), qPrintable(kind));
            const int tags = xml.count(QStringLiteral("<chart:series "));
            QVERIFY(tags >= 2);
            QCOMPARE(int(xml.count(start)), tags);
        }
        // a chart with a shared kind differs from the forced text (the switch is what it is said to be)
        const Chart shared = twoPlotsOfOneKind(QStringLiteral("lineChart"), false);
        const QByteArray with = jp::office::sheet::odschart::chartToOdf(shared, 4000000, 3000000, nullptr);
        QByteArray without;
        {
            OneKindOnePlotScope forceOld;
            without = jp::office::sheet::odschart::chartToOdf(shared, 4000000, 3000000, nullptr);
        }
        QVERIFY(with.contains("jo:plot"));
        QVERIFY(with != without && !without.contains("jo:plot"));
    }

    static Chart readOdf(const QByteArray &xml)
    {
        jp::office::sheet::ods::StyleStore store;
        QString why;
        Chart back;
        if (!jp::office::sheet::odschart::parseStyles(xml, Limits(), &store, &why) || !jp::office::sheet::odschart::chartFromOdf(xml, store, nullptr, &back, &why, nullptr)) qWarning("%s", qPrintable(why));
        return back;
    }

    // n plots of the same kind with one series each
    static Chart manyPlots(int n)
    {
        Chart c = modelOf(chartPart(QStringLiteral("lineChart"), twoSeries().mid(0, 1), QStringLiteral("Many")));
        const ChartPlot first = c.plots[0];
        for (int i = 1; i < n; ++i) {
            ChartPlot q = first;
            q.series[0].name += QString::number(i);
            c.plots.append(q);
        }
        return c;
    }

    // Only the project's own namespace names a plot: another program's attribute or element of the same names is ignored.
    void aForeignNamespaceDoesNotNameAPlot()
    {
        const QByteArray good = jp::office::sheet::odschart::chartToOdf(twoPlotsOfOneKind(QStringLiteral("lineChart"), false), 4000000, 3000000, nullptr);
        QCOMPARE(int(readOdf(good).plots.size()), 2);
        QByteArray foreign = good;
        foreign.replace("xmlns:jo=\"urn:jeffoffice:odf-extension\"", "xmlns:jo=\"urn:other:program\"");
        const Chart back = readOdf(foreign);
        QCOMPARE(int(back.plots.size()), 1);
        QCOMPARE(int(back.plots[0].series.size()), 4);
        // a foreign plot number on the series of a chart that has none of ours
        QByteArray plain = jp::office::sheet::odschart::chartToOdf(modelOf(chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("P"))), 4000000, 3000000, nullptr);
        plain.replace("<office:document-content ", "<office:document-content xmlns:x=\"urn:other:program\" ");
        plain.replace(" chart:style-name=\"ch", " x:plot=\"3\" chart:style-name=\"ch");
        QCOMPARE(int(readOdf(plain).plots.size()), 1);
        // a foreign drop-lines element does not set drop lines
        QByteArray drop = plain;
        drop.replace("<chart:wall ", "<x:drop-lines chart:style-name=\"ch1\"/><chart:wall ");
        QVERIFY(!readOdf(drop).plots[0].dropLines);
    }

    // A file whose own-namespace indexes would split the plots into two: with the same attributes in another program's namespace, they name nothing and the series are one plot.
    void aForeignPlotIndexDoesNotSplitPlots()
    {
        const QByteArray good = jp::office::sheet::odschart::chartToOdf(twoPlotsOfOneKind(QStringLiteral("lineChart"), false), 4000000, 3000000, nullptr);
        QCOMPARE(int(readOdf(good).plots.size()), 2);
        QByteArray moved = good;
        moved.replace("<office:document-content ", "<office:document-content xmlns:x=\"urn:other:program\" ");
        QVERIFY(moved.contains(" jo:plot=\"1\""));
        moved.replace(" jo:plot=\"", " x:plot=\"").replace(" jo:plot-position=\"", " x:plot-position=\"");
        QVERIFY(!moved.contains(" jo:plot=\"") && moved.contains(" x:plot=\"1\""));
        const Chart movedBack = readOdf(moved);
        QCOMPARE(int(movedBack.plots.size()), 1);
        QCOMPARE(int(movedBack.plots[0].series.size()), 4);
    }

    // The indexes are used only when they are what the writer makes; a gap, a label past the plots, a huge number, or more plots than a file may make: all are ignored.
    void indexesThatAreNotTheWritersAreAllIgnored()
    {
        const QByteArray good = jp::office::sheet::odschart::chartToOdf(twoPlotsOfOneKind(QStringLiteral("lineChart"), false), 4000000, 3000000, nullptr);
        QCOMPARE(int(readOdf(good).plots.size()), 2);
        const auto relabel = [&good](const char *zero, const char *one) {
            QByteArray x = good;
            x.replace(" jo:plot=\"0\">", QByteArray(" jo:plot=\"") + zero + "\">").replace(" jo:plot=\"1\">", QByteArray(" jo:plot=\"") + one + "\">");
            x.replace("<jo:plot-settings jo:plot=\"1\"", "<jo:plot-settings jo:plot=\"1\"");
            return readOdf(x);
        };
        for (const auto &pair : {std::pair<const char *, const char *>{"5", "9"}, {"0", "2"}, {"1", "0"}, {"0", "4294967296"}, {"0", "99999999999999999999"}, {"1", "2"}}) {
            const Chart back = relabel(pair.first, pair.second);
            QVERIFY2(back.plots.size() == 1 && back.plots[0].series.size() == 4 && back.plots[0].markers, pair.first);   // (the settings of plot 1 were not put on the one plot)
        }
        // the plots a file may make
        for (const int n : {16, 17}) {
            const Chart back = readOdf(jp::office::sheet::odschart::chartToOdf(manyPlots(n), 4000000, 3000000, nullptr));
            QCOMPARE(int(back.plots.size()), n == 16 ? 16 : 1);
            QCOMPARE(int(back.plots[0].series.size()), n == 16 ? 1 : 17);
        }
        // three plots of one kind
        const Chart three = readOdf(jp::office::sheet::odschart::chartToOdf(manyPlots(3), 4000000, 3000000, nullptr));
        QCOMPARE(int(three.plots.size()), 3);
        QCOMPARE(three.plots[2].series[0].name, QStringLiteral("East2"));
    }

    // The indexes count only when every series has one and each number is on series of one kind: otherwise all are ignored and the file is read by kind.
    void oneSeriesWithoutAnIndexOrOneNumberOnTwoKindsIgnoresAllIndexes()
    {
        const QByteArray good = jp::office::sheet::odschart::chartToOdf(twoPlotsOfOneKind(QStringLiteral("lineChart"), false), 4000000, 3000000, nullptr);
        QCOMPARE(int(readOdf(good).plots.size()), 2);
        const QRegularExpression startTag(QStringLiteral("<chart:series [^>]*>"));
        QString text = QString::fromUtf8(good);
        QList<QRegularExpressionMatch> tags;
        for (auto it = startTag.globalMatch(text); it.hasNext();) tags << it.next();
        QCOMPARE(int(tags.size()), 4);
        // one series of the second plot has no index
        {
            const QRegularExpressionMatch m = tags[2];
            QString tag = m.captured();
            QVERIFY(tag.contains(QStringLiteral(" jo:plot=\"1\"")));
            tag.remove(QStringLiteral(" jo:plot=\"1\""));
            QString t = text;
            t.replace(m.capturedStart(), m.capturedLength(), tag);
            const Chart back = readOdf(t.toUtf8());
            QCOMPARE(int(back.plots.size()), 1);
            QCOMPARE(int(back.plots[0].series.size()), 4);
            QVERIFY(back.plots[0].markers);   // (the second plot's settings were not used for it)
            QVERIFY(back.plots[0].grouping != jp::office::ChartGrouping::Stacked);
        }
        // the number 1 is on a line series and on a bar series: all indexes are ignored, so the file is read by kind (one line plot of three series, one bar plot)
        {
            const QRegularExpressionMatch m = tags[3];
            QString tag = m.captured();
            QVERIFY(tag.contains(QStringLiteral("chart:class=\"chart:line\"")) && tag.contains(QStringLiteral(" jo:plot=\"1\"")));
            tag.replace(QStringLiteral("chart:class=\"chart:line\""), QStringLiteral("chart:class=\"chart:bar\""));
            QString t = text;
            t.replace(m.capturedStart(), m.capturedLength(), tag);
            const Chart back = readOdf(t.toUtf8());
            QCOMPARE(int(back.plots.size()), 2);
            QCOMPARE(int(back.plots[0].type), int(ChartType::Line));
            QCOMPARE(int(back.plots[0].series.size()), 3);
            QCOMPARE(int(back.plots[1].type), int(ChartType::Bar));
            QCOMPARE(int(back.plots[1].series.size()), 1);
        }
    }

    // Series in another order in the file (the plots' series interleaved) still go to their plots; a lone kind beside a shared kind keeps its parts.
    void interleavedSeriesAndALoneKind()
    {
        Chart c = twoPlotsOfOneKind(QStringLiteral("lineChart"), false);
        ChartPlot lone = c.plots[0];
        lone.type = ChartType::Area;
        lone.series.resize(1);
        lone.series[0].name = QStringLiteral("Alone");
        lone.dropLines = true;
        lone.dropLine.set = true;
        lone.dropLine.color = QColor(0x44, 0x55, 0x66);
        c.plots.append(lone);
        QByteArray xml = jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr);
        Chart back = readOdf(xml);
        QCOMPARE(int(back.plots.size()), 3);
        QCOMPARE(int(back.plots[2].type), int(ChartType::Area));
        QVERIFY(back.plots[2].dropLines);
        QCOMPARE(back.plots[2].dropLine.color, QColor(0x44, 0x55, 0x66));
        QVERIFY(xml.contains("<jo:drop-lines jo:plot=\"1\" jo:plot-position=\"2\" "));   // (the area is the second kind, the third plot)
        // the second and third series swapped in the file
        const QRegularExpression one(QStringLiteral("<chart:series .*?</chart:series>"), QRegularExpression::DotMatchesEverythingOption);
        QString text = QString::fromUtf8(xml);
        QStringList parts;
        for (auto it = one.globalMatch(text); it.hasNext();) parts << it.next().captured();
        QCOMPARE(int(parts.size()), 5);
        const QString swapped = parts[0] + parts[2] + parts[1] + parts[3] + parts[4];
        text.replace(parts.join(QString()), swapped);
        back = readOdf(text.toUtf8());
        QCOMPARE(int(back.plots.size()), 3);
        QCOMPARE(int(back.plots[0].series.size()), 2);   // (the third series in the file is the first plot's second)
        QCOMPARE(int(back.plots[1].series.size()), 2);
        QCOMPARE(int(back.plots[2].series.size()), 1);
    }

    // A file as the writer without the plot index makes it is read as before.
    void aFileWithNoPlotIndexIsReadByKind()
    {
        const Chart c = twoPlotsOfOneKind(QStringLiteral("lineChart"), false);
        QByteArray old;
        {
            OneKindOnePlotScope forceOld;
            old = jp::office::sheet::odschart::chartToOdf(c, 4000000, 3000000, nullptr);
        }
        const Chart back = readOdf(old);
        QCOMPARE(int(back.plots.size()), 1);
        QCOMPARE(int(back.plots[0].series.size()), 4);
    }

    // Plot settings: the first for a plot is used, one for a missing plot or with junk values is ignored, and each setting applies only to the kinds the standard way applies it to.
    void plotSettingsAreFirstWinsBoundedAndKindBound()
    {
        const QByteArray good = jp::office::sheet::odschart::chartToOdf(twoPlotsOfOneKind(QStringLiteral("barChart"), false), 4000000, 3000000, nullptr);
        const QRegularExpression settings(QStringLiteral("<jo:plot-settings jo:plot=\"1\" [^>]*/>"));
        QString text = QString::fromUtf8(good);
        QVERIFY(text.contains(settings));
        const auto with = [&](const QString &element) {
            QString t = text;
            t.replace(settings, element);
            return readOdf(t.toUtf8());
        };
        // repeated: the first
        Chart back = with(QStringLiteral("<jo:plot-settings jo:plot=\"1\" jo:gap-width=\"41\"/><jo:plot-settings jo:plot=\"1\" jo:gap-width=\"42\"/>"));
        QCOMPARE(back.plots[1].gapWidth, 41);
        // a plot that is not there
        back = with(QStringLiteral("<jo:plot-settings jo:plot=\"7\" jo:gap-width=\"41\"/>"));
        QVERIFY(back.plots[1].gapWidth != 41);
        // junk and clamps
        back = with(QStringLiteral("<jo:plot-settings jo:plot=\"1\" jo:gap-width=\"abc\" jo:overlap=\"-9999\" jo:grouping=\"bogus\" jo:horizontal=\"maybe\"/>"));
        QCOMPARE(back.plots[1].overlap, -100);
        QVERIFY(!back.plots[1].horizontal);
        back = with(QStringLiteral("<jo:plot-settings jo:plot=\"1\" jo:gap-width=\"99999\"/>"));
        QCOMPARE(back.plots[1].gapWidth, 500);
        // by kind: every kind is checked (none is skipped); an angle of 390 wraps to 30 as the plot-settings reading does for a pie or a ring, and to nothing for any other kind
        const char *kinds[] = {"barChart", "lineChart", "areaChart", "pieChart", "doughnutChart", "scatterChart", "radarChart"};
        int checked = 0;
        for (const char *kind : kinds) {
            const Chart two = twoPlotsOfOneKind(QString::fromLatin1(kind), false);
            QVERIFY2(two.plots.size() == 2, kind);
            QString t = QString::fromUtf8(jp::office::sheet::odschart::chartToOdf(two, 4000000, 3000000, nullptr));
            QVERIFY2(t.contains(settings), kind);
            t.replace(settings, QStringLiteral("<jo:plot-settings jo:plot=\"1\" jo:grouping=\"percent\" jo:horizontal=\"true\" jo:gap-width=\"40\" jo:overlap=\"10\" jo:hole-size=\"20\" jo:first-slice-angle=\"390\"/>"));
            const Chart r = readOdf(t.toUtf8());
            QVERIFY2(r.plots.size() == 2, kind);
            const ChartPlot &p = r.plots[1];
            const bool bar = p.type == ChartType::Bar, ring = p.type == ChartType::Doughnut, pie = p.type == ChartType::Pie;
            QVERIFY2(p.horizontal == bar, kind);
            QVERIFY2((p.gapWidth == 40) == bar && (p.overlap == 10) == bar, kind);
            QVERIFY2((p.holeSize == 20) == ring, kind);
            QCOMPARE(p.firstSliceAngle, (pie || ring) ? 30 : 0);
            QVERIFY2((p.grouping == jp::office::ChartGrouping::PercentStacked) == (bar || p.type == ChartType::Line || p.type == ChartType::Area), kind);
            ++checked;
        }
        QCOMPARE(checked, int(sizeof(kinds) / sizeof(kinds[0])));
        // a negative angle wraps up: -30 is 330
        {
            QString t = QString::fromUtf8(jp::office::sheet::odschart::chartToOdf(twoPlotsOfOneKind(QStringLiteral("pieChart"), false), 4000000, 3000000, nullptr));
            QVERIFY(t.contains(settings));
            t.replace(settings, QStringLiteral("<jo:plot-settings jo:plot=\"1\" jo:first-slice-angle=\"-30\"/>"));
            const Chart r = readOdf(t.toUtf8());
            QCOMPARE(int(r.plots.size()), 2);
            QCOMPARE(r.plots[1].firstSliceAngle, 330);
        }
    }

    // A plot with no series of its own that holds parts: they are written under its kind, as they always were, and are read onto the first plot of that kind.
    void aPlotWithNoSeriesKeepsItsPartsUnderItsKind()
    {
        Chart c = modelOf(chartPart(QStringLiteral("lineChart"), twoSeries(), QStringLiteral("Empty")));
        ChartPlot empty;
        empty.type = ChartType::Line;
        empty.dropLines = true;
        empty.dropLine.set = true;
        empty.dropLine.color = QColor(0x31, 0x41, 0x59);
        c.plots.append(empty);
        QByteArray xml;
        const Chart back = throughOdf(c, &xml);
        QCOMPARE(int(back.plots.size()), 1);
        QVERIFY(back.plots[0].dropLines);
        QCOMPARE(back.plots[0].dropLine.color, QColor(0x31, 0x41, 0x59));
        QVERIFY(xml.contains("<jo:drop-lines jo:plot=\"0\" chart:style-name="));
    }

    // The same where the kind IS shared: the plot with no series is written under its kind (no plot-position), and its parts are read onto the first plot of that kind.
    void aPlotWithNoSeriesKeepsItsPartsWhereItsKindIsShared()
    {
        Chart c = twoPlotsOfOneKind(QStringLiteral("lineChart"), false);
        ChartPlot empty;
        empty.type = ChartType::Line;
        empty.dropLines = true;
        empty.dropLine.set = true;
        empty.dropLine.color = QColor(0x31, 0x41, 0x59);
        c.plots.append(empty);
        QByteArray xml;
        const Chart back = throughOdf(c, &xml);
        QCOMPARE(int(back.plots.size()), 2);
        QVERIFY(back.plots[0].dropLines);
        QCOMPARE(back.plots[0].dropLine.color, QColor(0x31, 0x41, 0x59));
        QVERIFY(!back.plots[1].dropLines);
        QVERIFY(xml.contains("<jo:drop-lines jo:plot=\"0\" chart:style-name="));
    }
};

JP_TEST_CLASS(SheetOdsChartTests)
#include "tst_sheet_odschart.moc"
