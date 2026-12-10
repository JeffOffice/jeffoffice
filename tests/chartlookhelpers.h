#pragma once
// One chart file for the three programs that hold charts (JeffDeck, JeffWrite, JeffCrunch): a chart with a style other than the usual, a font of its own, and two series with colors of their own, in a
// presentation, a document, and a workbook. Each program's own test opens its file and asks sameLookProblem() whether the chart it holds is the chart the shared reader reads from the part, and
// draws the same picture of it (the programs cannot be linked into one test: some of their window classes share a name).

#include "chartfilehelpers.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "office/package.h"
#include "office/theme.h"
#include "sheet/chartops.h"

#include <QByteArray>
#include <QColor>
#include <QString>

namespace jp::testing {

// The chart part every file holds.
inline QByteArray styledChartPart()
{
    office::sheet::ChartData data;
    data.categories = {QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Q3")};
    data.seriesNames = {QStringLiteral("Sales"), QStringLiteral("Costs")};
    data.values = {{1, 2, 3}, {4, 5, 6}};
    office::Chart chart = office::sheet::chartOfData(office::sheet::ChartForm::Column, data, office::defaultTheme());
    chart.style = 26;
    chart.font.family = QStringLiteral("Courier New");
    chart.font.size = 13;
    chart.font.bold = 1;
    chart.plots[0].series[0].color = QColor(0xC0, 0x00, 0x00);
    chart.plots[0].series[0].colorFromFile = true;
    chart.plots[0].series[1].color = QColor(0x00, 0x70, 0xC0);
    chart.plots[0].series[1].colorFromFile = true;
    return office::writeChartPart(chart);
}

// The file `in` with its chart parts replaced by the styled one (and, in a workbook, the drawing that places the chart on its sheet, when given).
inline QByteArray withStyledChart(const QByteArray &in, const QByteArray &drawing = QByteArray())
{
    office::Package p;
    if (!p.readLazy(in)) return {};
    office::PackageWriter w;
    QStringList sources{QStringLiteral("/")};
    for (const QString &name : p.partNames()) {
        QByteArray bytes = p.part(name);
        if (name.contains(QStringLiteral("/charts/chart")) && name.endsWith(QStringLiteral(".xml")) && bytes.contains("chartSpace")) bytes = styledChartPart();
        if (!drawing.isEmpty() && name == QStringLiteral("/xl/drawings/drawing1.xml")) bytes = drawing;
        w.addPart(name, bytes, p.contentType(name));
        sources << name;
    }
    for (const QString &source : std::as_const(sources))
        for (const office::Relationship &r : p.relationships(source)) w.addRelationshipWithId(source, r.id, r.type, r.target, r.external);
    return w.finish();
}

// The drawing part that puts the chart on the first sheet of workbookWithCharts().
inline QByteArray sheetDrawingForChart()
{
    const QString ns = QStringLiteral("xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                                      "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"");
    return (headXml() + QStringLiteral("<xdr:wsDr %1><xdr:twoCellAnchor><xdr:from><xdr:col>1</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>5</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>"
                                       "<xdr:to><xdr:col>7</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>20</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to><xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr>"
                                       "<xdr:cNvPr id=\"2\" name=\"Chart 1\"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm>"
                                       "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart r:id=\"rId1\"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/>"
                                       "</xdr:twoCellAnchor></xdr:wsDr>").arg(ns)).toUtf8();
}

// Empty when the chart a program holds is the chart the part says (as the shared reader reads it), in the same style, font, and colors, and it draws the same picture; else what differs.
inline QString sameLookProblem(const office::Chart &held)
{
    office::Chart wanted;
    if (!office::readChart(styledChartPart(), office::defaultTheme(), office::ColorMap(), &wanted)) return QStringLiteral("the shared reader cannot read the part");
    if (held.style != 26) return QStringLiteral("style %1, not 26").arg(held.style);
    if (held.font.family != QLatin1String("Courier New")) return QStringLiteral("font \"%1\", not Courier New").arg(held.font.family);
    if (held.plots.isEmpty() || held.plots[0].series.size() < 2 || held.plots[0].series[0].color != QColor(0xC0, 0, 0) || held.plots[0].series[1].color != QColor(0, 0x70, 0xC0))
        return QStringLiteral("the series' colors are not the file's");
    if (office::writeChartPart(held) != office::writeChartPart(wanted)) return QStringLiteral("the chart is not the chart the part says");
    if (office::chartSvg(held, QSizeF(360, 216)) != office::chartSvg(wanted, QSizeF(360, 216))) return QStringLiteral("it draws another picture");
    return QString();
}

} // namespace jp::testing
