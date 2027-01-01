// The charts of an OpenDocument spreadsheet against the shared chart model (see odschart.h). Writing makes the chart sub-document (`chart:chart` with its automatic styles, its axes, its series with the
// cells they read, and a table of the numbers they had); reading takes the same elements, and the chart-family styles by name, into the model. What the model has and the document has no element for
// (trendlines, error bars, a secondary axis) is named by the writer; what the model does not draw (stock and radar charts) is named by the reader.

#include "sheet/odschart.h"

#include "office/chart_write.h"
#include "office/xmlstream.h"
#include "sheet/cellref.h"
#include "sheet/odsformat.h"
#include "sheet/odsformula.h"
#include "sheet/xlsformula.h"
#include "sheet/odsdraw_p.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>
#include <atomic>
#include <utility>
#include <cmath>

namespace jp::office::sheet::odschart {

using jp::office::Chart;
using jp::office::ChartAxis;
using jp::office::ChartDataTable;
using jp::office::ChartFont;
using jp::office::ChartLine;
using jp::office::ChartPlot;
using jp::office::ChartSeries;
using jp::office::ChartType;

namespace {

constexpr double kEmuPerPoint = 12700.0;
const char kLocalTable[] = "local-table";

QString decimal(double v) { return QString::number(v, 'g', 12); }
// The most trendlines a series is written and read with.
constexpr int kMaxOdfTrendlines = 4;
QString hex(const QColor &c) { return QStringLiteral("#%1").arg(c.rgb() & 0xFFFFFF, 6, 16, QLatin1Char('0')); }
QString lengthPt(double pt) { return odsdraw::lengthText(qint64(std::llround(pt * kEmuPerPoint))); }

// ---- addresses

QString quoteSheet(const QString &name) { return quoteSheetName(name); }

QStringList splitOutsideQuotes(const QString &text, QChar separator)
{
    QStringList parts;
    QString part;
    bool quoted = false;
    for (const QChar c : text) {
        if (c == QLatin1Char('\'')) quoted = !quoted;
        if (c == separator && !quoted) {
            parts << part;
            part.clear();
        } else {
            part += c;
        }
    }
    parts << part;
    return parts;
}

// One area of the model's range ("Sheet1!$B$2:$B$4", "'My Data'!B2", "Sheet1!$B:$B", "Sheet1!3:3") as the standard writes it ("Sheet1.B2:Sheet1.B4"); empty if it is none. A whole column or row is the
// cells of it that a sheet has.
QString odfArea(const QString &ref)
{
    const QString r = ref.trimmed();
    const int bang = int(r.lastIndexOf(QLatin1Char('!')));
    if (bang < 0) return QString();
    QString sheet = r.left(bang), area = r.mid(bang + 1);
    // (only the area is looked at for what marks a formula or another book: a sheet's name may have a parenthesis in it)
    if (area.contains(QLatin1Char('(')) || area.contains(QLatin1Char(',')) || area.contains(QLatin1Char('[')) || sheet.startsWith(QLatin1Char('[')) ) return QString();
    if (sheet.startsWith(QLatin1Char('\'')) && sheet.endsWith(QLatin1Char('\'')) && sheet.size() >= 2) sheet = sheet.mid(1, sheet.size() - 2).replace(QStringLiteral("''"), QStringLiteral("'"));
    area.remove(QLatin1Char('$'));
    static const QRegularExpression cell(QStringLiteral("^[A-Za-z]{1,3}[0-9]+$")), column(QStringLiteral("^[A-Za-z]{1,3}$")), row(QStringLiteral("^[0-9]+$"));
    QStringList ends = area.split(QLatin1Char(':'));
    if (ends.isEmpty() || ends.size() > 2) return QString();
    if (ends.size() == 2 && column.match(ends[0]).hasMatch() && column.match(ends[1]).hasMatch()) {
        ends[0] += QStringLiteral("1");
        ends[1] += QString::number(kMaxRows);
    } else if (ends.size() == 2 && row.match(ends[0]).hasMatch() && row.match(ends[1]).hasMatch()) {
        ends[0] = QStringLiteral("A") + ends[0];
        ends[1] = QStringLiteral("XFD") + ends[1];
    }
    for (const QString &e : ends)
        if (!cell.match(e).hasMatch()) return QString();
    const QString q = quoteSheet(sheet);
    return ends.size() == 1 ? q + QLatin1Char('.') + ends[0].toUpper() : q + QLatin1Char('.') + ends[0].toUpper() + QLatin1Char(':') + q + QLatin1Char('.') + ends[1].toUpper();
}

// The model's range as the standard writes it: one area, or several ("(Sheet1!$B$2:$B$3,Sheet1!$B$4)") as areas with a space between; empty if any is none.
QString odfRange(const QString &ref)
{
    QString r = ref.trimmed();
    if (r.isEmpty()) return QString();
    if (r.startsWith(QLatin1Char('(')) && r.endsWith(QLatin1Char(')'))) r = r.mid(1, r.size() - 2);
    QStringList out;
    for (const QString &part : splitOutsideQuotes(r, QLatin1Char(','))) {
        const QString a = odfArea(part);
        if (a.isEmpty()) return QString();
        out << a;
    }
    return out.join(QLatin1Char(' '));
}

// The model's range for the standard's ("Sheet1.B2:Sheet1.B4", "$'My Data'.$B$2:.$B$4", or "Sheet1.B2"), every cell absolute, the sheet by the name it has in the workbook; empty if it is none.
QString xlsxArea(const QString &address, const QHash<QString, QString> *renames)
{
    const QString a = address.trimmed();
    if (a.isEmpty() || a.startsWith(QLatin1String(kLocalTable))) return QString();
    // each end: an optional sheet (quoted or not, with an optional $), a dot, and a cell
    static const QRegularExpression end(QStringLiteral("^\\$?(?:'((?:[^']|'')+)'|([^.:'\\s]+))?\\.\\$?([A-Za-z]{1,3})\\$?([0-9]+)$"));
    // (split at a colon outside quotes: a sheet's name may have one)
    QStringList ends;
    {
        bool quoted = false;
        QString part;
        for (const QChar c : a) {
            if (c == QLatin1Char('\'')) quoted = !quoted;
            if (c == QLatin1Char(':') && !quoted) {
                ends << part;
                part.clear();
            } else {
                part += c;
            }
        }
        ends << part;
    }
    if (ends.isEmpty() || ends.size() > 2) return QString();
    QString sheet;
    QStringList cells;
    for (int i = 0; i < ends.size(); ++i) {
        const QRegularExpressionMatch m = end.match(ends[i]);
        if (!m.hasMatch()) return QString();
        QString name = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1).replace(QStringLiteral("''"), QStringLiteral("'"));
        if (i == 0) sheet = name;
        else if (!name.isEmpty() && name != sheet) return QString();
        cells << QStringLiteral("$%1$%2").arg(m.captured(3).toUpper(), m.captured(4));
    }
    if (sheet.isEmpty()) return QString();
    if (renames) sheet = renames->value(sheet, sheet);
    return quoteSheet(sheet) + QLatin1Char('!') + cells.join(QLatin1Char(':'));
}

// The same for the range of a series, which may be several areas with a space between.
QString xlsxRange(const QString &address, const QHash<QString, QString> *renames)
{
    QStringList areas;
    for (const QString &part : splitOutsideQuotes(address.simplified(), QLatin1Char(' '))) {
        if (part.isEmpty()) continue;
        const QString a = xlsxArea(part, renames);
        if (a.isEmpty()) return QString();
        areas << a;
    }
    if (areas.isEmpty()) return QString();
    return areas.size() == 1 ? areas[0] : QLatin1Char('(') + areas.join(QLatin1Char(',')) + QLatin1Char(')');
}

// "local-table.B2:local-table.B4" as the column (from 0) and the rows (from 0, inclusive); false if it is not an address in the chart's own table.
bool localRange(const QString &address, int *col, int *row1, int *row2)
{
    const QString a = address.simplified();
    if (!a.startsWith(QLatin1String(kLocalTable))) return false;
    static const QRegularExpression re(QStringLiteral("^local-table\\.\\$?([A-Za-z]{1,3})\\$?([0-9]+)(?::(?:local-table)?\\.?\\$?([A-Za-z]{1,3})\\$?([0-9]+))?$"));
    const QRegularExpressionMatch m = re.match(a);
    if (!m.hasMatch()) return false;
    auto column = [](const QString &letters) {
        int c = 0;
        for (const QChar ch : letters.toUpper()) c = c * 26 + (ch.unicode() - 'A' + 1);
        return c - 1;
    };
    *col = column(m.captured(1));
    *row1 = m.captured(2).toInt() - 1;
    *row2 = m.captured(4).isEmpty() ? *row1 : m.captured(4).toInt() - 1;
    return *col >= 0 && *row1 >= 0 && *row2 >= *row1;
}

QString columnLetters(int col)
{
    QString s;
    for (int c = col + 1; c > 0; c = (c - 1) / 26) s.prepend(QChar('A' + (c - 1) % 26));
    return s;
}

// ================================================================== writing

struct Sty {
    QString chart, graphic, text, data;
};

// Most plots a file may make (the other chart reader's limit, kMaxPlots in office/chart.cpp, which is private to that file).
constexpr int kMaxPlotsOfAFile = 16;
std::atomic<bool> g_oneKindOnePlot{false};   // for tests: write as if no two plots shared a kind

// The kind of a plot: the reader puts the series that name no plot of their own (another program's) in one plot for each kind, in the order the kinds first appear.
int plotKindKey(ChartType type, bool filledRadar, bool stock, bool bubble)
{
    return int(type) * 2 + (type == ChartType::Radar && filledRadar ? 1 : 0) + (stock ? 100 : 0) + (bubble ? 200 : 0);
}

// The fill kinds a data table or a bar can have in a file that this reader keeps only as a color (none or solid): a gradient, a hatch, or a picture.
bool isOtherFill(const QString &fill)
{
    return !fill.isEmpty() && fill != QLatin1String("none") && fill != QLatin1String("solid");
}


class Writer {
public:
    Writer(const Chart &chart, qint64 w, qint64 h, QStringList *notes) : m_c(chart), m_w(w), m_h(h), m_notes(notes) {}

    QByteArray run()
    {
        // the plots and their series, within the limits
        struct Entry {
            const ChartPlot *plot;
            ChartSeries series;   // as much of it as a chart may hold
        };
        std::vector<Entry> all;
        bool cutSeries = false, cutSeriesPoints = false, cutChartPoints = false;
        qint64 total = 0;
        for (const ChartPlot &p : m_c.plots)
            for (const ChartSeries &s : p.series) {
                if (int(all.size()) >= kMaxSeries) {
                    cutSeries = true;
                    continue;
                }
                // (the points of every series count against the chart's: what is past either is not written)
                const qint64 have = std::max<qint64>({s.values.size(), s.xValues.size(), s.categories.size()});
                qint64 allowed = std::min<qint64>(have, kMaxPoints);
                if (have > kMaxPoints) cutSeriesPoints = true;
                if (total + allowed > kMaxPointsInChart) {
                    allowed = std::max<qint64>(0, kMaxPointsInChart - total);
                    cutChartPoints = true;
                }
                total += allowed;
                ChartSeries kept = s;
                // (typed-in amounts of custom error bars are numbers of the chart too)
                for (int b = int(kept.errorBars.size()) - 1; b >= 0; --b) {
                    const ChartErrorBars &eb = kept.errorBars[b];
                    if (eb.valueType != QLatin1String("cust") || (!eb.plusRef.isEmpty() && !eb.minusRef.isEmpty())) continue;
                    const qint64 n = std::min<qint64>(eb.plus.size(), kMaxPoints) + std::min<qint64>(eb.minus.size(), kMaxPoints);
                    if (total + n > kMaxPointsInChart) {
                        kept.errorBars.remove(b);
                        cutChartPoints = true;
                    } else {
                        total += n;
                    }
                }
                kept.values = s.values.mid(0, int(allowed));
                kept.xValues = s.xValues.mid(0, int(allowed));
                kept.sizes = s.sizes.mid(0, int(allowed));
                kept.categories = s.categories.mid(0, int(allowed));
                all.push_back({&p, kept});
            }
        if (cutSeries) note(QCoreApplication::translate("Sheet", "series past the %1 a chart may have").arg(kMaxSeries));
        if (cutSeriesPoints) note(QCoreApplication::translate("Sheet", "points past the %1 a series may have").arg(kMaxPoints));
        if (cutChartPoints) note(QCoreApplication::translate("Sheet", "points past the %1 a chart may have").arg(kMaxPointsInChart));
        const bool scatter = m_c.type() == ChartType::Scatter;
        noteWhatIsLost();
        // the place of each plot with a series written, among the plots the reader rebuilds (in the order of their first series), and the place of each kind among the kinds; a kind that two
        // plots share makes every series name its plot
        QHash<int, int> plotsOfKind;
        for (const Entry &e : all) {
            const int key = plotKindKey(e.plot->type, e.plot->filled, e.plot->stock, e.plot->bubbles);
            if (!m_kindOrdinal.contains(key)) {
                m_kindOrdinal.insert(key, int(m_kindOrdinal.size()));
                m_firstOfKind.insert(key, int(m_plotIndex.size()));
            }
            if (m_plotIndex.contains(e.plot)) continue;
            m_plotIndex.insert(e.plot, int(m_plotIndex.size()));
            ++plotsOfKind[key];
        }
        for (auto it = m_plotIndex.constBegin(); it != m_plotIndex.constEnd(); ++it)
            if (plotsOfKind.value(plotKeyOf(*it.key())) > 1) m_sharedKind.insert(it.key());
        if (g_oneKindOnePlot.load()) m_sharedKind.clear();
        m_indexed = !m_sharedKind.isEmpty();

        // the table of numbers: the categories, then each series (a scatter's x values before its y values)
        const int rows = int(std::min<qint64>(kMaxPoints, longest(all)));
        QVector<QStringList> text;     // by column: the cells as text for the header and the categories
        QVector<QVector<double>> numbers;
        QStringList seriesXml;
        QString categoriesAddress;
        int col = 1;   // (column 0 holds the categories)
        QStringList categories;
        for (const Entry &e : all)
            if (categories.isEmpty() && !e.series.categories.isEmpty()) categories = e.series.categories.mid(0, rows);
        QVector<QPair<QString, QVector<double>>> columns;   // header and numbers, from column 1
        QVector<QPair<QString, QVector<double>>> extras;    // the typed-in amounts of custom error bars, in the columns after the series'
        int seriesColumns = 0;
        for (const Entry &e : all) seriesColumns += scatter ? (e.plot->bubbles ? 3 : 2) : 1;   // (a bubble series: its x, its y, and its sizes)
        QString firstCategoryRef;
        for (const Entry &e : all)
            if (firstCategoryRef.isEmpty()) firstCategoryRef = odfRange(e.series.categoryRef);
        for (const Entry &e : all) {
            const ChartSeries &s = e.series;
            QString domain;
            if (scatter) {
                QVector<double> xs = s.xValues.mid(0, rows);
                const QString ref = odfRange(s.xRef);
                const QString address = !ref.isEmpty() ? ref : localAddress(col, xs.size());
                columns.append({QString(), xs});
                domain = QStringLiteral("<chart:domain table:cell-range-address=\"%1\"/>").arg(odsdraw::xmlText(address));
                ++col;
            }
            const QVector<double> ys = s.values.mid(0, rows);
            columns.append({s.name, ys});
            const QString valueRef = odfRange(s.valueRef), nameRef = odfRange(s.nameRef);
            QString values = !valueRef.isEmpty() ? valueRef : localAddress(col, ys.size());
            const int nameCol = col;
            if (scatter && e.plot->bubbles) {
                // a bubble series: the sizes are the series' values, and its two domains are its x values and then its y values (as the reference program writes them)
                ++col;
                const QVector<double> sizes = s.sizes.mid(0, rows);
                columns.append({QString(), sizes});
                const QString sizeRef = odfRange(s.sizeRef);
                domain += QStringLiteral("<chart:domain table:cell-range-address=\"%1\"/>").arg(odsdraw::xmlText(values));
                values = !sizeRef.isEmpty() ? sizeRef : localAddress(col, sizes.size());
            }
            QString x = QStringLiteral("<chart:series chart:values-cell-range-address=\"%1\"").arg(odsdraw::xmlText(values));
            if (!nameRef.isEmpty() && !nameRef.contains(QLatin1Char(':'))) x += QStringLiteral(" chart:label-cell-address=\"%1\"").arg(odsdraw::xmlText(nameRef));
            else if (!s.name.isEmpty()) x += QStringLiteral(" chart:label-cell-address=\"%1\"").arg(odsdraw::xmlText(localHeader(nameCol)));
            x += QStringLiteral(" chart:class=\"%1\" chart:style-name=\"%2\"%3>").arg(classOfPlot(*e.plot), styleName(seriesStyle(s, *e.plot)), m_indexed ? QStringLiteral(" jo:plot=\"%1\"").arg(m_plotIndex.value(e.plot)) : QString()) + domain;
            x += curvesOf(s) + errorBarsOf(s, &extras, 1 + seriesColumns, rows) + pointsOf(s, *e.plot);
            x += QStringLiteral("</chart:series>");
            seriesXml << x;
            ++col;
        }
        for (const auto &x : std::as_const(extras)) columns.append(x);
        // the axes
        const ChartAxis *xAxis = nullptr, *yAxis = nullptr;
        for (const ChartAxis &a : m_c.axes) {
            if (scatter) {
                if (!xAxis) xAxis = &a;
                else if (!yAxis) yAxis = &a;
            } else if (a.kind == ChartAxis::Value) {
                if (!yAxis) yAxis = &a;
            } else if (!xAxis) {
                xAxis = &a;
            }
        }
        if (m_c.axes.size() > 2) note(QCoreApplication::translate("Sheet", "secondary axes of charts (their series are drawn on the first axes)"));
        QString axes;
        const bool noAxes = m_c.type() == ChartType::Pie || m_c.type() == ChartType::Doughnut;
        if (noAxes) {
            // (a pie has no axes to draw; the cells of its categories are named in the first one's place, as other programs write them)
            const QString cats = !firstCategoryRef.isEmpty() ? firstCategoryRef : (categories.isEmpty() ? QString() : localAddress(0, categories.size()));
            if (!cats.isEmpty()) axes += QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"><chart:categories table:cell-range-address=\"%1\"/></chart:axis>").arg(odsdraw::xmlText(cats));
        } else {
            if (xAxis) axes += axisXml(*xAxis, QStringLiteral("x"), QStringLiteral("primary-x"), scatter ? QString() : (!firstCategoryRef.isEmpty() ? firstCategoryRef : (categories.isEmpty() ? QString() : localAddress(0, categories.size()))));
            if (yAxis) axes += axisXml(*yAxis, QStringLiteral("y"), QStringLiteral("primary-y"), QString());
        }
        // the parts of the chart
        QString body;
        body += titleXml(m_c.title, "chart:title");
        body += legendXml();
        body += dataTableXml();
        QString plot = QStringLiteral("<chart:plot-area chart:style-name=\"%1\"").arg(styleName(plotAreaStyle()));
        if (m_c.plotManual) plot += QStringLiteral(" svg:x=\"%1\" svg:y=\"%2\" svg:width=\"%3\" svg:height=\"%4\"").arg(lengthEmu(m_c.plotX * double(m_w)), lengthEmu(m_c.plotY * double(m_h)), lengthEmu(m_c.plotW * double(m_w)), lengthEmu(m_c.plotH * double(m_h)));
        plot += QStringLiteral(" chart:data-source-has-labels=\"both\">") + axes + seriesXml.join(QString()) + plotSettingsXml() + barsXml();
        plot += QStringLiteral("<chart:wall chart:style-name=\"%1\"/>").arg(styleName(wallStyle())) + QStringLiteral("</chart:plot-area>");
        body += plot;
        body += tableXml(categories, columns, rows);
        const QString chartStyle = styleName(chartAreaStyle());
        QString head = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\""
                                      " xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\""
                                      " xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" xmlns:number=\"urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0\""
                                      " xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:chart=\"urn:oasis:names:tc:opendocument:xmlns:chart:1.0\" xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\" xmlns:jo=\"urn:jeffoffice:odf-extension\" office:version=\"1.2\">");
        head += QStringLiteral("<office:automatic-styles>") + m_data + m_styles + QStringLiteral("</office:automatic-styles><office:body><office:chart>");
        head += QStringLiteral("<chart:chart svg:width=\"%1\" svg:height=\"%2\" chart:class=\"%3\" chart:style-name=\"%4\">").arg(odsdraw::lengthText(m_w), odsdraw::lengthText(m_h), m_c.plots.isEmpty() ? classOf(m_c.type()) : classOfPlot(m_c.plots.first()), chartStyle);
        return (head + body + QStringLiteral("</chart:chart></office:chart></office:body></office:document-content>")).toUtf8();
    }

private:
    const Chart &m_c;
    qint64 m_w, m_h;
    QStringList *m_notes;
    QString m_styles, m_data;
    QHash<QString, QString> m_named;
    QSet<QString> m_told;
    int m_count = 0, m_dataCount = 0;
    QHash<QString, QString> m_dataOfCode;   // the data style made for each number format: made once
    QHash<const ChartPlot *, int> m_plotIndex;   // the place of each plot among those written
    QHash<int, int> m_kindOrdinal, m_firstOfKind;   // by plot kind: its place among the kinds, and the place of its first plot
    bool m_indexed = false;                          // some kind is shared: every series names its plot, and so does every part of a plot
    QSet<const ChartPlot *> m_sharedKind;        // the plots that share their kind with another (their series carry the index, and their looks are written)

    void note(const QString &what)
    {
        if (m_notes && !m_told.contains(what)) {
            m_told.insert(what);
            *m_notes << what;
        }
    }

    void noteWhatIsLost()
    {
        for (const ChartPlot &p : m_c.plots) {
            if (p.bubbles && (p.bubbleScale != 100 || p.showNegBubbles || p.sizeAsWidth)) note(QCoreApplication::translate("Sheet", "the size scale, negative bubbles, and size as width of bubble charts"));
            for (const ChartSeries &s : p.series) {
                if (p.bubbles && s.bubble3D) note(QCoreApplication::translate("Sheet", "the 3-D effect of bubble charts"));
                if (p.bubbles && s.labels.value) note(QCoreApplication::translate("Sheet", "y values in the labels of bubble charts"));
                if (s.trendlines.size() > kMaxOdfTrendlines) note(QCoreApplication::translate("Sheet", "trendlines of charts past the %1 a series may have").arg(kMaxOdfTrendlines));
                if (s.kept.any()) note(QCoreApplication::translate("Sheet", "gradient and pattern fills of charts (they are written as one color)"));
                // (a point's marker is kept as a shape on a line-like plot only, and as any shape but Dot; its size, fill, and line are not written; a dash of its line is kept as "dash" or solid only)
                for (auto it = s.pointLooks.cbegin(); it != s.pointLooks.cend(); ++it) {
                    const bool markerLost = it->hasMarker && (!isLineLike(p) || it->marker.symbol == ChartMarker::Dot || it->marker.size != 5 || it->marker.fill.isValid() || it->marker.line.isValid()
                                                              || it->marker.noFill || it->marker.noLine);
                    const bool dashLost = it->line.set && !it->line.none && !it->line.dash.isEmpty() && it->line.dash != QLatin1String("solid") && it->line.dash != QLatin1String("dash");
                    if (markerLost || dashLost) {
                        note(QCoreApplication::translate("Sheet", "some markers and dashed lines of single data points of charts"));
                        break;
                    }
                }
                if (!s.labels.kept.isEmpty()) note(QCoreApplication::translate("Sheet", "the labels of single points of charts"));
                if (s.labels.series) note(QCoreApplication::translate("Sheet", "series names in the labels of charts"));
                if (s.labels.cells) note(QCoreApplication::translate("Sheet", "labels read from cells in charts"));
            }
        }
        if (m_c.dataTable.present && m_c.dataTable.kept.any()) note(QCoreApplication::translate("Sheet", "gradient and pattern fills of charts (they are written as one color)"));
        if (!m_c.pivotName.isEmpty()) note(QCoreApplication::translate("Sheet", "the pivot table a chart follows (the chart keeps its numbers)"));
        if (m_c.plots.size() > 1) {
            bool same = true;
            for (const ChartPlot &p : m_c.plots)
                if (p.axisIds[0] != m_c.plots[0].axisIds[0] || p.axisIds[1] != m_c.plots[0].axisIds[1]) same = false;
            if (!same) note(QCoreApplication::translate("Sheet", "secondary axes of charts (their series are drawn on the first axes)"));
        }
    }

    template <typename T>
    static qint64 longest(const T &all)
    {
        qint64 n = 0;
        for (const auto &e : all) n = std::max<qint64>({n, e.series.values.size(), e.series.categories.size(), e.series.xValues.size(), e.series.sizes.size()});
        return n;
    }

    // ---- styles
    QString styleName(const Sty &s)
    {
        const QString key = s.chart + QLatin1Char('|') + s.graphic + QLatin1Char('|') + s.text + QLatin1Char('|') + s.data;
        const auto it = m_named.constFind(key);
        if (it != m_named.cend()) return it.value();
        const QString name = QStringLiteral("ch%1").arg(++m_count);
        m_named.insert(key, name);
        QString x = QStringLiteral("<style:style style:name=\"%1\" style:family=\"chart\"").arg(name);
        if (!s.data.isEmpty()) x += QStringLiteral(" style:data-style-name=\"%1\"").arg(s.data);
        x += QLatin1Char('>');
        if (!s.chart.isEmpty()) x += QStringLiteral("<style:chart-properties%1/>").arg(s.chart);
        if (!s.graphic.isEmpty()) x += QStringLiteral("<style:graphic-properties%1/>").arg(s.graphic);
        if (!s.text.isEmpty()) x += QStringLiteral("<style:text-properties%1/>").arg(s.text);
        m_styles += x + QStringLiteral("</style:style>");
        return name;
    }

    QString dataStyle(const QString &code)
    {
        if (code.isEmpty() || code == QLatin1String("General")) return QString();
        const auto known = m_dataOfCode.constFind(code);
        if (known != m_dataOfCode.cend()) return known.value();
        OdfDataStyles d;
        QString name;
        if (m_dataCount >= 200) {
            note(QCoreApplication::translate("Sheet", "number formats past the 200 a chart's document holds (they show as General)"));
        } else if (odfDataStyles(code, QStringLiteral("NC%1").arg(m_dataCount + 1), &d)) {
            ++m_dataCount;
            m_data += d.xml;
            name = d.mainName;
        }
        m_dataOfCode.insert(code, name);
        return name;
    }

    static QString fillOf(const QColor &c, bool none)
    {
        if (none || !c.isValid()) return none ? QStringLiteral(" draw:fill=\"none\"") : QString();
        return QStringLiteral(" draw:fill=\"solid\" draw:fill-color=\"%1\"").arg(hex(c));
    }

    static QString lineOf(const ChartLine &l)
    {
        if (l.none) return QStringLiteral(" draw:stroke=\"none\"");
        if (!l.set) return QString();
        QString x = QStringLiteral(" draw:stroke=\"%1\"").arg(l.dash.isEmpty() || l.dash == QLatin1String("solid") ? QStringLiteral("solid") : QStringLiteral("dash"));
        if (l.width > 0) x += QStringLiteral(" svg:stroke-width=\"%1\"").arg(lengthPt(l.width));
        if (l.color.isValid()) x += QStringLiteral(" svg:stroke-color=\"%1\"").arg(hex(l.color));
        return x;
    }

    static QString textOf(const ChartFont &f)
    {
        QString x;
        if (f.size > 0) x += QStringLiteral(" fo:font-size=\"%1pt\"").arg(decimal(f.size));
        if (f.bold >= 0) x += QStringLiteral(" fo:font-weight=\"%1\"").arg(f.bold ? QStringLiteral("bold") : QStringLiteral("normal"));
        if (f.italic >= 0) x += QStringLiteral(" fo:font-style=\"%1\"").arg(f.italic ? QStringLiteral("italic") : QStringLiteral("normal"));
        if (f.color.isValid()) x += QStringLiteral(" fo:color=\"%1\"").arg(hex(f.color));
        if (!f.family.isEmpty()) x += QStringLiteral(" fo:font-family=\"%1\"").arg(odsdraw::xmlText(f.family));
        return x;
    }

    static int plotKeyOf(const ChartPlot &p) { return plotKindKey(p.type, p.filled, p.stock, p.bubbles); }
    static QString classOf(ChartType t)
    {
        switch (t) {
        case ChartType::Line: return QStringLiteral("chart:line");
        case ChartType::Pie: return QStringLiteral("chart:circle");
        case ChartType::Doughnut: return QStringLiteral("chart:ring");
        case ChartType::Area: return QStringLiteral("chart:area");
        case ChartType::Scatter: return QStringLiteral("chart:scatter");
        case ChartType::Radar: return QStringLiteral("chart:radar");
        default: return QStringLiteral("chart:bar");
        }
    }
    static QString classOfPlot(const ChartPlot &p)
    {
        if (p.stock) return QStringLiteral("chart:stock");
        if (p.bubbles) return QStringLiteral("chart:bubble");
        return p.type == ChartType::Radar && p.filled ? QStringLiteral("chart:filled-radar") : classOf(p.type);
    }
    // a series drawn as a line (a radar's too, unless it is filled)
    static bool isLineLike(const ChartPlot &p) { return p.type == ChartType::Line || (p.type == ChartType::Scatter && !p.bubbles) || (p.type == ChartType::Radar && !p.filled); }

    Sty chartAreaStyle() const
    {
        Sty s;
        s.graphic = fillOf(m_c.background, m_c.backgroundNone) + lineOf(m_c.border);
        s.text = textOf(m_c.font);
        return s;
    }
    Sty wallStyle() const
    {
        Sty s;
        s.graphic = fillOf(m_c.plotFill, false) + lineOf(m_c.plotBorder);
        return s;
    }
    Sty plotAreaStyle()
    {
        Sty s;
        if (m_c.plots.isEmpty()) return s;
        const ChartPlot &p = m_c.plots[0];
        if (p.horizontal) s.chart += QStringLiteral(" chart:vertical=\"true\"");
        if (p.grouping == jp::office::ChartGrouping::Stacked) s.chart += QStringLiteral(" chart:stacked=\"true\"");
        if (p.grouping == jp::office::ChartGrouping::PercentStacked) s.chart += QStringLiteral(" chart:percentage=\"true\"");
        if (p.type == ChartType::Bar) s.chart += QStringLiteral(" chart:gap-width=\"%1\" chart:overlap=\"%2\"").arg(p.gapWidth).arg(p.overlap);
        if (p.type == ChartType::Pie || p.type == ChartType::Doughnut) s.chart += QStringLiteral(" chart:angle-offset=\"%1\"").arg(((90 - p.firstSliceAngle) % 360 + 360) % 360);   // (counter-clockwise from three o'clock; the model counts clockwise from twelve)
        if (const ChartPlot *bars = firstBars(); bars && bars->upDownGap != 150) s.chart += QStringLiteral(" jo:up-down-gap=\"%1\"").arg(std::clamp(bars->upDownGap, 0, 500));
        if (p.stock) s.chart += QStringLiteral(" chart:japanese-candle-stick=\"%1\"").arg(p.upDownBars ? QStringLiteral("true") : QStringLiteral("false"));
        if (isLineLike(p) || p.type == ChartType::Radar) {
            s.chart += QStringLiteral(" chart:symbol-type=\"%1\"").arg(p.markers ? QStringLiteral("automatic") : QStringLiteral("none"));
            if (p.type == ChartType::Scatter) s.chart += QStringLiteral(" chart:lines=\"%1\"").arg(p.lines ? QStringLiteral("true") : QStringLiteral("false"));
        }
        s.chart += QStringLiteral(" chart:include-hidden-cells=\"%1\"").arg(m_c.plotVisibleOnly ? QStringLiteral("false") : QStringLiteral("true"));
        s.chart += QStringLiteral(" chart:treat-empty-cells=\"%1\"").arg(m_c.blanksAs == QLatin1String("zero") ? QStringLiteral("use-zero") : m_c.blanksAs == QLatin1String("span") ? QStringLiteral("ignore") : QStringLiteral("leave-gap"));
        return s;
    }

    static QString markerName(ChartMarker::Symbol s)
    {
        switch (s) {
        case ChartMarker::Circle: case ChartMarker::Dot: return QStringLiteral("circle");
        case ChartMarker::Diamond: return QStringLiteral("diamond");
        case ChartMarker::Square: return QStringLiteral("square");
        case ChartMarker::Triangle: return QStringLiteral("arrow-up");
        case ChartMarker::X: return QStringLiteral("x");
        case ChartMarker::Plus: return QStringLiteral("plus");
        case ChartMarker::Star: return QStringLiteral("star");
        case ChartMarker::Dash: return QStringLiteral("horizontal-bar");
        default: return QString();
        }
    }

    Sty seriesStyle(const ChartSeries &s, const ChartPlot &p)
    {
        Sty st;
        const bool lineLike = isLineLike(p);
        if (lineLike) {
            ChartLine l = s.outline;
            if (!l.color.isValid()) l.color = s.color;
            l.set = !l.none;
            st.graphic = lineOf(l) + (s.color.isValid() ? QStringLiteral(" draw:fill-color=\"%1\"").arg(hex(s.color)) : QString());
            if (p.type == ChartType::Scatter && !p.lines) st.graphic = QStringLiteral(" draw:stroke=\"none\"") + (s.color.isValid() ? QStringLiteral(" draw:fill-color=\"%1\"").arg(hex(s.color)) : QString());
            const bool markers = p.markers && s.marker.symbol != ChartMarker::None;
            st.chart += QStringLiteral(" chart:symbol-type=\"%1\"").arg(!markers ? QStringLiteral("none") : markerName(s.marker.symbol).isEmpty() ? QStringLiteral("automatic") : QStringLiteral("named-symbol"));
            if (markers && !markerName(s.marker.symbol).isEmpty()) st.chart += QStringLiteral(" chart:symbol-name=\"%1\"").arg(markerName(s.marker.symbol));
            if (s.smooth) st.chart += QStringLiteral(" chart:interpolation=\"cubic-spline\"");
        } else {
            st.graphic = fillOf(s.color, s.noFill && !s.color.isValid()) + lineOf(s.outline);
            if (s.noFill) st.graphic = QStringLiteral(" draw:fill=\"none\"") + lineOf(s.outline);
        }
        if (s.explosion > 0) st.chart += QStringLiteral(" chart:pie-offset=\"%1\"").arg(int(std::lround(s.explosion)));
        ChartDataLabels d = s.labels;
        if (p.bubbles) d.value = d.bubbleSize;   // (what this format calls the value of a bubble is its size)
        if (d.value && d.percent) st.chart += QStringLiteral(" chart:data-label-number=\"value-and-percentage\"");
        else if (d.value) st.chart += QStringLiteral(" chart:data-label-number=\"value\"");
        else if (d.percent) st.chart += QStringLiteral(" chart:data-label-number=\"percentage\"");
        if (d.category) st.chart += QStringLiteral(" chart:data-label-text=\"true\"");
        if (d.legendKey) st.chart += QStringLiteral(" chart:data-label-symbol=\"true\"");
        if (d.shown() && !d.position.isEmpty()) {
            static const QHash<QString, QString> positions = {{"outEnd", "outside"}, {"inEnd", "inside"}, {"ctr", "center"}, {"inBase", "near-origin"}, {"t", "top"}, {"b", "bottom"}, {"l", "left"}, {"r", "right"}, {"bestFit", "avoid-overlap"}};
            if (positions.contains(d.position)) st.chart += QStringLiteral(" chart:label-position=\"%1\"").arg(positions.value(d.position));
        }
        if (d.shown()) {
            st.text = textOf(d.font);
            if (!d.format.isEmpty()) {
                st.data = dataStyle(d.format);
                if (!st.data.isEmpty()) st.chart += QStringLiteral(" chart:link-data-style-to-source=\"false\"");
            }
        }
        return st;
    }

    // The trendlines of a series: a regression curve each, its kind and reach in the style (the attributes the format and the document foundation's extension name), and its equation.
    QString curvesOf(const ChartSeries &s)
    {
        static const QHash<QString, QString> kinds = {{"linear", "linear"}, {"exp", "exponential"}, {"log", "logarithmic"}, {"power", "power"}, {"poly", "polynomial"}, {"movingAvg", "moving-average"}};
        QString x;
        int count = 0;
        for (const ChartTrendline &t : s.trendlines) {
            if (!kinds.contains(t.type)) {
                note(QCoreApplication::translate("Sheet", "trendlines of a kind the format does not have"));
                continue;
            }
            if (++count > kMaxOdfTrendlines) {
                note(QCoreApplication::translate("Sheet", "trendlines of charts past the %1 a series may have").arg(kMaxOdfTrendlines));
                continue;
            }
            Sty st;
            st.chart = QStringLiteral(" chart:regression-type=\"%1\"").arg(kinds.value(t.type));
            if (t.type == QLatin1String("poly")) st.chart += QStringLiteral(" loext:regression-max-degree=\"%1\"").arg(std::clamp(t.order, 2, 6));
            if (t.type == QLatin1String("movingAvg")) st.chart += QStringLiteral(" loext:regression-period=\"%1\"").arg(std::max(2, t.period));
            if (t.forward != 0) st.chart += QStringLiteral(" loext:regression-extrapolate-forward=\"%1\"").arg(decimal(t.forward));
            if (t.backward != 0) st.chart += QStringLiteral(" loext:regression-extrapolate-backward=\"%1\"").arg(decimal(t.backward));
            if (t.hasIntercept) st.chart += QStringLiteral(" loext:regression-force-intercept=\"true\" loext:regression-intercept-value=\"%1\"").arg(decimal(t.intercept));
            if (!t.name.isEmpty()) st.chart += QStringLiteral(" loext:regression-name=\"%1\"").arg(odsdraw::xmlText(t.name.left(kChartMaxLabel)));
            st.graphic = lineOf(t.line);
            x += QStringLiteral("<chart:regression-curve chart:style-name=\"%1\">").arg(styleName(st));
            if (t.dispEq || t.dispRSqr)
                x += QStringLiteral("<chart:equation chart:display-equation=\"%1\" chart:display-r-square=\"%2\"/>").arg(t.dispEq ? QStringLiteral("true") : QStringLiteral("false"), t.dispRSqr ? QStringLiteral("true") : QStringLiteral("false"));
            x += QStringLiteral("</chart:regression-curve>");
        }
        return x;
    }

    // The error bars of a series: an error indicator each, what they run by in the style.
    QString errorBarsOf(const ChartSeries &s, QVector<QPair<QString, QVector<double>>> *extras, int firstExtraColumn, int rows)
    {
        QString x;
        int count = 0;
        for (const ChartErrorBars &b : s.errorBars) {
            if (++count > 2) {
                note(QCoreApplication::translate("Sheet", "error bars of charts past the 2 a series may have"));
                continue;
            }
            Sty st;
            QString category;
            if (b.valueType == QLatin1String("fixedVal")) category = QStringLiteral("constant");
            else if (b.valueType == QLatin1String("percentage")) category = QStringLiteral("percentage");
            else if (b.valueType == QLatin1String("stdDev")) category = QStringLiteral("standard-deviation");
            else if (b.valueType == QLatin1String("stdErr")) category = QStringLiteral("standard-error");
            else if (b.valueType == QLatin1String("cust") && ((!odfRange(b.plusRef).isEmpty() && !odfRange(b.minusRef).isEmpty()) || !b.plus.isEmpty() || !b.minus.isEmpty())) category = QStringLiteral("cell-range");
            if (category.isEmpty()) {
                note(QCoreApplication::translate("Sheet", "error bars of charts whose amounts are typed in, not read from cells"));
                continue;
            }
            st.chart = QStringLiteral(" chart:error-category=\"%1\"").arg(category);
            if (category == QLatin1String("constant")) st.chart += QStringLiteral(" chart:error-upper-limit=\"%1\" chart:error-lower-limit=\"%1\"").arg(decimal(b.value));
            if (category == QLatin1String("percentage")) st.chart += QStringLiteral(" chart:error-percentage=\"%1\"").arg(decimal(b.value));
            const QString multiple = category == QLatin1String("standard-deviation") && b.value != 1 ? QStringLiteral(" jo:std-dev-multiplier=\"%1\"").arg(decimal(b.value)) : QString();
            if (category == QLatin1String("cell-range")) {
                QString up = odfRange(b.plusRef), down = odfRange(b.minusRef);
                if (up.isEmpty() || down.isEmpty()) {
                    // (amounts typed in: they go into columns of the chart's own table, which the indicator's ranges name)
                    const qsizetype n = std::min<qsizetype>(std::max(b.plus.size(), b.minus.size()), rows);
                    QVector<double> plus = b.plus.mid(0, n), minus = b.minus.mid(0, n);
                    plus.resize(n);
                    minus.resize(n);
                    for (double &v : plus) if (!std::isfinite(v)) v = 0;
                    for (double &v : minus) if (!std::isfinite(v)) v = 0;
                    up = localAddress(firstExtraColumn + int(extras->size()), int(n));
                    extras->append({QString(), plus});
                    down = localAddress(firstExtraColumn + int(extras->size()), int(n));
                    extras->append({QString(), minus});
                }
                st.chart += QStringLiteral(" chart:error-upper-range=\"%1\" chart:error-lower-range=\"%2\"").arg(odsdraw::xmlText(up), odsdraw::xmlText(down));
            }
            st.chart += QStringLiteral(" chart:error-upper-indicator=\"%1\" chart:error-lower-indicator=\"%2\"").arg(b.barType != QLatin1String("minus") ? QStringLiteral("true") : QStringLiteral("false"),
                                                                                                                   b.barType != QLatin1String("plus") ? QStringLiteral("true") : QStringLiteral("false"));
            st.graphic = lineOf(b.line);
            x += QStringLiteral("<chart:error-indicator chart:style-name=\"%1\" chart:dimension=\"%2\"%3/>").arg(styleName(st), b.direction == QLatin1String("x") ? QStringLiteral("x") : QStringLiteral("y"), multiple);
        }
        return x;
    }

    // The slices, bars, or points that have a color or a look of their own: one data-point for each, the plain ones between them as a run. A look is written with the series' own property writers: the
    // border, "no fill", the marker's shape (a line's points only), and the pull-out.
    QString pointsOf(const ChartSeries &s, const ChartPlot &plot)
    {
        QSet<int> places;
        for (auto it = s.pointColors.cbegin(); it != s.pointColors.cend(); ++it) places.insert(it.key());
        for (auto it = s.pointLooks.cbegin(); it != s.pointLooks.cend(); ++it)
            if (it->any()) places.insert(it.key());
        if (places.isEmpty()) return QString();
        QList<int> order(places.cbegin(), places.cend());
        std::sort(order.begin(), order.end());
        QString x;
        int at = 0;
        for (int key : order) {
            if (key < at || key >= kMaxPoints) continue;
            if (key > at) x += QStringLiteral("<chart:data-point chart:repeated=\"%1\"/>").arg(key - at);
            Sty p;
            const QColor color = s.pointColors.value(key);
            const auto look = s.pointLooks.constFind(key);
            if (look != s.pointLooks.cend() && look->any()) {
                if (look->noFill) p.graphic = QStringLiteral(" draw:fill=\"none\"") + (color.isValid() ? QStringLiteral(" draw:fill-color=\"%1\"").arg(hex(color)) : QString());
                else p.graphic = fillOf(color, false);
                p.graphic += lineOf(look->line);
                if (look->hasMarker && isLineLike(plot)) {
                    const ChartMarker::Symbol symbol = look->marker.symbol;
                    p.chart += QStringLiteral(" chart:symbol-type=\"%1\"").arg(symbol == ChartMarker::None ? QStringLiteral("none") : markerName(symbol).isEmpty() ? QStringLiteral("automatic") : QStringLiteral("named-symbol"));
                    if (symbol != ChartMarker::None && !markerName(symbol).isEmpty()) p.chart += QStringLiteral(" chart:symbol-name=\"%1\"").arg(markerName(symbol));
                }
                if (look->hasExplosion) p.chart += QStringLiteral(" chart:pie-offset=\"%1\"").arg(int(std::lround(std::clamp(look->explosion, 0.0, 400.0))));
            } else {
                p.graphic = fillOf(color, false);
            }
            x += QStringLiteral("<chart:data-point chart:style-name=\"%1\"/>").arg(styleName(p));
            at = key + 1;
        }
        return x;
    }

    // The data table (the grid of the series' numbers under the plot): the extension element of the other office suites' form, after the legend, its look in its style (the borders and the series' keys
    // as the extension's chart properties, the line and fill, the text); what a chart's own c:spPr kept of it (a gradient, say) is not carried.
    QString dataTableXml()
    {
        const ChartDataTable &t = m_c.dataTable;
        if (!t.present) return QString();
        Sty st;
        const auto flag = [](bool on) { return on ? QStringLiteral("true") : QStringLiteral("false"); };
        st.chart = QStringLiteral(" loext:show-horizontal-border=\"%1\" loext:show-vertical-border=\"%2\" loext:show-outline=\"%3\" loext:show-keys=\"%4\"").arg(flag(t.horzBorder), flag(t.vertBorder), flag(t.outline), flag(t.keys));
        st.graphic = fillOf(t.fill, t.noFill) + lineOf(t.line);
        st.text = textOf(t.font);
        return QStringLiteral("<loext:data-table chart:style-name=\"%1\"/>").arg(styleName(st));
    }

    // Whether a plot's up and down bars have something to write. A stock plot is read back with its bars (four series) and its range line whatever the file says, so a stock plot whose bars and
    // lines say nothing of their own is written as it always was, with neither element.
    static bool hasBarsToWrite(const ChartPlot &p)
    {
        if (!p.upDownBars) return false;
        return !p.stock || p.upBarFill.isValid() || p.downBarFill.isValid() || p.upBarLine.set || p.upBarLine.none || p.downBarLine.set || p.downBarLine.none || p.upDownGap != 150;
    }
    static bool hasRangeToWrite(const ChartPlot &p)
    {
        return p.hiLowLines && (!p.stock || p.hiLowLine.set || p.hiLowLine.none);
    }
    // The plot whose bars are written as the standard's gain and loss markers (the first that has any, and is written at all).
    const ChartPlot *firstBars() const
    {
        for (const ChartPlot &p : m_c.plots)
            if (hasBarsToWrite(p) && m_kindOrdinal.contains(plotKeyOf(p))) return &p;
        return nullptr;
    }

    // The looks of a plot that the plot area's one style cannot hold for each plot: the project's jo:plot-settings, one for each plot that shares its kind with another, with that plot's place.
    QString plotSettingsXml() const
    {
        QString out;
        for (const ChartPlot &p : m_c.plots) {
            if (!m_sharedKind.contains(&p)) continue;
            static const char *const grouping[] = {"standard", "clustered", "stacked", "percent"};
            const int g = p.grouping == jp::office::ChartGrouping::Stacked ? 2 : p.grouping == jp::office::ChartGrouping::PercentStacked ? 3 : p.grouping == jp::office::ChartGrouping::Clustered ? 1 : 0;
            out += QStringLiteral("<jo:plot-settings jo:plot=\"%1\" jo:grouping=\"%2\" jo:horizontal=\"%3\" jo:gap-width=\"%4\" jo:overlap=\"%5\" jo:markers=\"%6\" jo:lines=\"%7\" jo:vary-colors=\"%8\" jo:smooth=\"%9\" jo:first-slice-angle=\"%10\" jo:hole-size=\"%11\"/>")
                       .arg(m_plotIndex.value(&p))
                       .arg(QLatin1String(grouping[g]), p.horizontal ? QStringLiteral("true") : QStringLiteral("false"))
                       .arg(std::clamp(p.gapWidth, 0, 500))
                       .arg(std::clamp(p.overlap, -100, 100))
                       .arg(p.markers ? QStringLiteral("true") : QStringLiteral("false"), p.lines ? QStringLiteral("true") : QStringLiteral("false"), p.varyColors ? QStringLiteral("true") : QStringLiteral("false"), p.smooth ? QStringLiteral("true") : QStringLiteral("false"))
                       .arg(((p.firstSliceAngle % 360) + 360) % 360)
                       .arg(std::clamp(p.holeSize, 0, 100));
        }
        return out;
    }

    // The lines and bars between the series, in the plot area, after the series. The standard has one set of stock elements for a plot area: the up and down bars (the gain and loss markers, each
    // with its fill and border in its style) and the high-low lines (the range line) are written in it for the first plot that has each, with the project's attribute jo:plot, the place of that
    // plot among the plots the reader rebuilds. The parts of any other plot are the project's own elements of the same names (jo:stock-gain-marker, jo:stock-loss-marker, jo:stock-range-line), each with its jo:plot
    // and its own style; the format has no drop lines, so each plot that has them gets a jo:drop-lines of its own.
    QString barsXml()
    {
        QString standard, own;
        QSet<int> doneBars, doneRange, doneDrop;
        bool standardBars = false, standardRange = false;
        for (const ChartPlot &p : m_c.plots) {
            // A part is named by the place of its kind (jo:plot: the first plot of each kind, which is what a reader without the plot index takes it for) and, when kinds are shared, by the place of its
            // plot (jo:plot-position); the parts of a later plot of a shared kind carry only the second, so that a reader without it leaves them out and does not put them on another plot. A plot with no
            // series of its own is written under its kind, as it always was.
            const int kind = plotKeyOf(p);
            const auto kindAt = m_kindOrdinal.constFind(kind);
            if (kindAt == m_kindOrdinal.constEnd()) continue;
            const auto found = m_plotIndex.constFind(&p);
            const bool hasSeries = found != m_plotIndex.constEnd();
            const int ordinal = hasSeries ? found.value() : m_firstOfKind.value(kind);
            QString at;
            if (!m_indexed) at = QStringLiteral(" jo:plot=\"%1\"").arg(kindAt.value());
            else if (hasSeries && m_firstOfKind.value(kind) != found.value()) at = QStringLiteral(" jo:plot-position=\"%1\"").arg(found.value());
            else at = QStringLiteral(" jo:plot=\"%1\"").arg(kindAt.value()) + (hasSeries ? QStringLiteral(" jo:plot-position=\"%1\"").arg(found.value()) : QString());
            if (hasBarsToWrite(p) && !doneBars.contains(ordinal)) {
                doneBars.insert(ordinal);
                Sty up, down;
                up.graphic = fillOf(p.upBarFill, false) + lineOf(p.upBarLine);
                down.graphic = fillOf(p.downBarFill, false) + lineOf(p.downBarLine);
                if (!standardBars) {
                    standardBars = true;
                    standard += QStringLiteral("<chart:stock-gain-marker%1 chart:style-name=\"%2\"/>").arg(at, styleName(up));
                    standard += QStringLiteral("<chart:stock-loss-marker%1 chart:style-name=\"%2\"/>").arg(at, styleName(down));
                } else {
                    const QString gap = QStringLiteral(" jo:up-down-gap=\"%1\"").arg(std::clamp(p.upDownGap, 0, 500));
                    own += QStringLiteral("<jo:stock-gain-marker%1%2 chart:style-name=\"%3\"/>").arg(at, gap, styleName(up));
                    own += QStringLiteral("<jo:stock-loss-marker%1 chart:style-name=\"%2\"/>").arg(at, styleName(down));
                }
            }
            if (hasRangeToWrite(p) && !doneRange.contains(ordinal)) {
                doneRange.insert(ordinal);
                Sty st;
                st.graphic = lineOf(p.hiLowLine);
                if (!standardRange) {
                    standardRange = true;
                    standard += QStringLiteral("<chart:stock-range-line%1 chart:style-name=\"%2\"/>").arg(at, styleName(st));
                } else {
                    own += QStringLiteral("<jo:stock-range-line%1 chart:style-name=\"%2\"/>").arg(at, styleName(st));
                }
            }
            if (p.dropLines && !doneDrop.contains(ordinal)) {
                doneDrop.insert(ordinal);
                Sty st;
                st.graphic = lineOf(p.dropLine);
                own += QStringLiteral("<jo:drop-lines%1 chart:style-name=\"%2\"/>").arg(at, styleName(st));
            }
        }
        return standard + own;
    }

    QString titleXml(const ChartTitle &t, const char *element) const
    {
        if (!t.present || (t.text.isEmpty())) return QString();
        QString paragraphs;
        for (const QString &line : t.text.split(QLatin1Char('\n'))) paragraphs += QStringLiteral("<text:p>%1</text:p>").arg(odsdraw::xmlText(line.left(kChartMaxLabel * 4)));
        QString position;
        if (t.manual) position = QStringLiteral(" svg:x=\"%1\" svg:y=\"%2\"").arg(lengthEmu(t.x * double(m_w)), lengthEmu(t.y * double(m_h)));
        Sty s;
        s.text = textOf(t.font);
        return QStringLiteral("<%1%2 chart:style-name=\"%3\">%4</%1>").arg(QLatin1String(element), position, const_cast<Writer *>(this)->styleName(s), paragraphs);
    }

    QString lengthEmu(double emu) const { return odsdraw::lengthText(qint64(std::llround(emu))); }

    QString legendXml()
    {
        const ChartLegend &l = m_c.legend;
        if (!l.shown) return QString();
        static const QHash<QString, QString> positions = {{"r", "end"}, {"l", "start"}, {"t", "top"}, {"b", "bottom"}, {"tr", "end"}};
        Sty s;
        s.graphic = fillOf(l.fill, false) + lineOf(l.border);
        s.text = textOf(l.font);
        QString x = QStringLiteral("<chart:legend chart:legend-position=\"%1\" style:legend-expansion=\"high\" chart:style-name=\"%2\"").arg(positions.value(l.position, QStringLiteral("end")), styleName(s));
        if (l.manual && l.edge) x += QStringLiteral(" svg:x=\"%1\" svg:y=\"%2\"").arg(lengthEmu(l.x * double(m_w)), lengthEmu(l.y * double(m_h)));
        return x + QStringLiteral("/>");
    }

    QString axisXml(const ChartAxis &a, const QString &dimension, const QString &name, const QString &categories)
    {
        Sty s;
        if (a.logBase > 0) s.chart += QStringLiteral(" chart:logarithmic=\"true\"");
        if (!a.autoMin) s.chart += QStringLiteral(" chart:minimum=\"%1\"").arg(decimal(a.min));
        if (!a.autoMax) s.chart += QStringLiteral(" chart:maximum=\"%1\"").arg(decimal(a.max));
        if (a.majorUnit > 0) s.chart += QStringLiteral(" chart:interval-major=\"%1\"").arg(decimal(a.majorUnit));
        if (a.minorUnit > 0 && a.majorUnit > 0) s.chart += QStringLiteral(" chart:interval-minor-divisor=\"%1\"").arg(std::max(1, int(std::lround(a.majorUnit / a.minorUnit))));
        if (a.reversed) s.chart += QStringLiteral(" chart:reverse-direction=\"true\"");
        if (a.deleted) s.chart += QStringLiteral(" chart:visible=\"false\"");
        if (a.labelPosition == QLatin1String("none")) s.chart += QStringLiteral(" chart:display-label=\"false\"");
        s.chart += QStringLiteral(" chart:tick-marks-major-inner=\"%1\" chart:tick-marks-major-outer=\"%2\"")
                       .arg(a.majorTick == QLatin1String("in") || a.majorTick == QLatin1String("cross") ? QStringLiteral("true") : QStringLiteral("false"))
                       .arg(a.majorTick == QLatin1String("out") || a.majorTick == QLatin1String("cross") ? QStringLiteral("true") : QStringLiteral("false"));
        if (!a.formatLinked && !a.format.isEmpty() && a.format != QLatin1String("General")) {
            s.data = dataStyle(a.format);
            if (!s.data.isEmpty()) s.chart += QStringLiteral(" chart:link-data-style-to-source=\"false\"");
        }
        s.graphic = lineOf(a.line);
        s.text = textOf(a.font);
        QString x = QStringLiteral("<chart:axis chart:dimension=\"%1\" chart:name=\"%2\" chart:style-name=\"%3\">").arg(dimension, name, styleName(s));
        x += titleXml(a.title, "chart:title");
        if (!categories.isEmpty()) x += QStringLiteral("<chart:categories table:cell-range-address=\"%1\"/>").arg(odsdraw::xmlText(categories));
        if (a.majorGridlines) {
            Sty g;
            g.graphic = lineOf(a.gridline);
            x += QStringLiteral("<chart:grid chart:class=\"major\" chart:style-name=\"%1\"/>").arg(styleName(g));
        }
        if (a.minorGridlines) x += QStringLiteral("<chart:grid chart:class=\"minor\"/>");
        return x + QStringLiteral("</chart:axis>");
    }

    // ---- the table of the numbers
    static QString localAddress(int col, int count) { return QStringLiteral("local-table.%1%2:local-table.%1%3").arg(columnLetters(col)).arg(2).arg(1 + std::max(1, count)); }
    static QString localHeader(int col) { return QStringLiteral("local-table.%1%2").arg(columnLetters(col)).arg(1); }

    QString tableXml(const QStringList &categories, const QVector<QPair<QString, QVector<double>>> &columns, int rows) const
    {
        QString x = QStringLiteral("<table:table table:name=\"local-table\"><table:table-header-columns><table:table-column/></table:table-header-columns><table:table-columns>");
        x += QStringLiteral("<table:table-column table:number-columns-repeated=\"%1\"/>").arg(std::max<qsizetype>(1, columns.size()));
        x += QStringLiteral("</table:table-columns><table:table-header-rows><table:table-row><table:table-cell/>");
        for (const auto &c : columns) x += c.first.isEmpty() ? QStringLiteral("<table:table-cell/>") : QStringLiteral("<table:table-cell office:value-type=\"string\"><text:p>%1</text:p></table:table-cell>").arg(odsdraw::xmlText(c.first));
        x += QStringLiteral("</table:table-row></table:table-header-rows><table:table-rows>");
        for (int r = 0; r < rows; ++r) {
            // (only the cells that are there: a column of a few numbers is not a column of empty cells all down the table)
            int last = r < categories.size() && !categories[r].isEmpty() ? 0 : -1;
            for (int c = 0; c < columns.size(); ++c)
                if (r < columns[c].second.size() && std::isfinite(columns[c].second[r])) last = c + 1;
            x += QStringLiteral("<table:table-row>");
            int gap = 0;
            auto flushGap = [&] {
                if (gap > 0) x += gap == 1 ? QStringLiteral("<table:table-cell/>") : QStringLiteral("<table:table-cell table:number-columns-repeated=\"%1\"/>").arg(gap);
                gap = 0;
            };
            for (int c = 0; c <= last; ++c) {
                if (c == 0) {
                    if (r < categories.size() && !categories[r].isEmpty()) {
                        x += QStringLiteral("<table:table-cell office:value-type=\"string\"><text:p>%1</text:p></table:table-cell>").arg(odsdraw::xmlText(categories[r]));
                    } else {
                        ++gap;
                    }
                    continue;
                }
                const auto &col = columns[c - 1];
                if (r < col.second.size() && std::isfinite(col.second[r])) {
                    flushGap();
                    x += QStringLiteral("<table:table-cell office:value-type=\"float\" office:value=\"%1\"/>").arg(QString::number(col.second[r], 'g', 17));
                } else {
                    ++gap;
                }
            }
            if (last < 0) x += QStringLiteral("<table:table-cell/>");
            x += QStringLiteral("</table:table-row>");
        }
        return x + QStringLiteral("</table:table-rows></table:table>");
    }
};


// ================================================================== reading

using odsdraw::Node;
using odsdraw::NodePtr;
using Props = ods::Props;

class Reader {
public:
    Reader(const ods::StyleStore &store, const QHash<QString, QString> *renames, QStringList *notes) : m_store(store), m_renames(renames), m_notes(notes) {}

    bool run(const NodePtr &root, Chart *out, QString *error)
    {
        Chart c = jp::office::blankChart(jp::office::defaultTheme());
        const QString cls = root->attrs.value(QStringLiteral("chart:class"));
        ChartType type = ChartType::Bar;
        QString element;
        if (!typeOf(cls, &type, &element)) {
            if (error) *error = QCoreApplication::translate("jp::office::sheet::Ods", "The chart is of a kind this program does not read.");
            return false;
        }
        qint64 width = 0, height = 0;
        odsdraw::lengthEmu(root->attrs.value(QStringLiteral("svg:width")), &width);
        odsdraw::lengthEmu(root->attrs.value(QStringLiteral("svg:height")), &height);
        // the chart's own look
        {
            const Props p = props(root->attrs.value(QStringLiteral("chart:style-name")));
            const QString fill = p.value(QStringLiteral("graphic:draw:fill"));
            QColor color;
            if (colorOf(p.value(QStringLiteral("graphic:draw:fill-color")), &color) && fill != QLatin1String("none")) c.background = color;
            else if (fill == QLatin1String("none")) c.backgroundNone = true;
            c.border = lineOf(p);
            c.font = fontOf(p);
        }
        const NodePtr plotArea = child(root, "chart:plot-area");
        const Props plotProps = plotArea ? props(plotArea->attrs.value(QStringLiteral("chart:style-name"))) : Props();
        // title and legend
        if (const NodePtr t = child(root, "chart:title")) c.title = titleOf(t, width, height);
        if (child(root, "chart:subtitle") || child(root, "chart:footer")) note(QCoreApplication::translate("Sheet", "subtitles and footers of charts"));
        if (const NodePtr l = child(root, "chart:legend")) {
            c.legend.shown = true;
            const QString pos = l->attrs.value(QStringLiteral("chart:legend-position"));
            c.legend.position = pos == QLatin1String("start") ? QStringLiteral("l") : pos == QLatin1String("top") ? QStringLiteral("t") : pos == QLatin1String("bottom") ? QStringLiteral("b") : QStringLiteral("r");
            const Props lp = props(l->attrs.value(QStringLiteral("chart:style-name")));
            QColor fill;
            if (lp.value(QStringLiteral("graphic:draw:fill")) == QLatin1String("solid") && colorOf(lp.value(QStringLiteral("graphic:draw:fill-color")), &fill)) c.legend.fill = fill;
            c.legend.border = lineOf(lp);
            c.legend.font = fontOf(lp);
            qint64 x = 0, y = 0;
            if (width > 0 && height > 0 && odsdraw::lengthEmu(l->attrs.value(QStringLiteral("svg:x")), &x) && odsdraw::lengthEmu(l->attrs.value(QStringLiteral("svg:y")), &y)) {
                c.legend.manual = true;
                c.legend.edge = true;
                c.legend.x = double(x) / double(width);
                c.legend.y = double(y) / double(height);
            }
        }
        // the plot area
        if (plotArea) {
            if (const NodePtr wall = child(plotArea, "chart:wall")) {
                const Props wp = props(wall->attrs.value(QStringLiteral("chart:style-name")));
                QColor fill;
                if (wp.value(QStringLiteral("graphic:draw:fill")) == QLatin1String("solid") && colorOf(wp.value(QStringLiteral("graphic:draw:fill-color")), &fill)) c.plotFill = fill;
                c.plotBorder = lineOf(wp);
            }
            qint64 x = 0, y = 0, w = 0, h = 0;
            if (width > 0 && height > 0 && odsdraw::lengthEmu(plotArea->attrs.value(QStringLiteral("svg:x")), &x) && odsdraw::lengthEmu(plotArea->attrs.value(QStringLiteral("svg:y")), &y)
                && odsdraw::lengthEmu(plotArea->attrs.value(QStringLiteral("svg:width")), &w) && odsdraw::lengthEmu(plotArea->attrs.value(QStringLiteral("svg:height")), &h) && w > 0 && h > 0) {
                c.plotManual = true;
                c.plotX = double(x) / double(width);
                c.plotY = double(y) / double(height);
                c.plotW = double(w) / double(width);
                c.plotH = double(h) / double(height);
            }
            const QString blanks = plotProps.value(QStringLiteral("chart:chart:treat-empty-cells"));
            c.blanksAs = blanks == QLatin1String("use-zero") ? QStringLiteral("zero") : blanks == QLatin1String("continue") || blanks == QLatin1String("ignore") ? QStringLiteral("span") : QStringLiteral("gap");
            c.plotVisibleOnly = plotProps.value(QStringLiteral("chart:chart:include-hidden-cells")) != QLatin1String("true");
        }
        readTable(root);
        // the axes (the first of each dimension; a secondary one is named)
        const NodePtr xNode = axisNode(plotArea, QStringLiteral("x")), yNode = axisNode(plotArea, QStringLiteral("y"));
        QString categoriesAddress;
        if (xNode)
            if (const NodePtr cats = child(xNode, "chart:categories")) categoriesAddress = cats->attrs.value(QStringLiteral("table:cell-range-address"));
        // the series
        const QVector<QColor> palette = c.palette.isEmpty() ? defaultPalette() : c.palette;
        QVector<ChartPlot> plots;
        QHash<int, int> plotOfType;
        QHash<int, int> plotOfName;   // the plot a series' jo:plot names
        // The project's plot index is used only when it is what the writer makes: every series has one, the numbers are 0 up to the number of plots (at most kMaxPlotsOfAFile) with none missing, they first
        // appear in that order, and a number is one kind of drawing. Otherwise all of them are ignored and the series go by their kinds, as another program's do.
        bool indexed = false;
        QVector<int> labels;
        if (plotArea) {
            QHash<int, int> kindOfLabel;
            int seen = 0, next = 0;
            bool good = true, any = false;
            for (const NodePtr &n : plotArea->children) {
                if (n->name != QLatin1String("chart:series")) continue;
                if (int(labels.size()) >= kMaxSeries) break;
                bool ok = false;
                const QString text = n->attrs.value(QStringLiteral("plot"));
                const int v = n->attrs.contains(QStringLiteral("plot")) ? text.toInt(&ok) : -1;
                if (!ok || v < 0) {
                    good = false;
                    labels.append(-1);
                    continue;
                }
                any = true;
                labels.append(v);
                ChartType st = type;
                QString el = element;
                const QString sc = n->attrs.value(QStringLiteral("chart:class"));
                if (!sc.isEmpty()) typeOf(sc, &st, &el);
                const bool filled = (sc.isEmpty() ? cls : sc) == QLatin1String("chart:filled-radar");
                const int key = plotKindKey(st, filled, st == ChartType::Line && el == QLatin1String("stockChart"), st == ChartType::Scatter && el == QLatin1String("bubbleChart"));
                const auto at = kindOfLabel.constFind(v);
                if (at == kindOfLabel.constEnd()) {
                    if (v != next) good = false;   // (a number past the next one, or one that comes back later: not the writer's)
                    else ++next;
                    kindOfLabel.insert(v, key);
                    ++seen;
                } else if (at.value() != key) {
                    good = false;
                }
            }
            indexed = any && good && seen <= kMaxPlotsOfAFile;
        }
        int seriesNumber = -1;
        QVector<int> plotKeys;        // the kind of each plot
        int k = 0;
        qint64 total = 0;
        m_styledPoints = 0;
        m_pointsLeftOut = false;
        bool cutSeries = false, cutPoints = false;
        if (plotArea)
            for (const NodePtr &n : plotArea->children) {
                if (n->name != QLatin1String("chart:series")) continue;
                ++seriesNumber;
                if (k >= kMaxSeries) {
                    cutSeries = true;
                    continue;
                }
                ChartType st = type;
                QString el = element;
                const QString sc = n->attrs.value(QStringLiteral("chart:class"));
                if (!sc.isEmpty()) typeOf(sc, &st, &el);
                m_filledRadar = (sc.isEmpty() ? cls : sc) == QLatin1String("chart:filled-radar");
                const bool bubble = st == ChartType::Scatter && el == QLatin1String("bubbleChart");
                m_bubbleSeries = bubble;
                ChartSeries s = seriesOf(n, k, st, palette, categoriesAddress, &cutPoints, &total);
                const bool stock = st == ChartType::Line && el == QLatin1String("stockChart");
                const int key = plotKindKey(st, m_filledRadar, stock, bubble);
                // the project's own index of the plot (jo:plot) puts the series on the plot it was written for (when the file's indexes are the writer's: see `indexed`)
                const int named = indexed && seriesNumber < int(labels.size()) ? labels[seriesNumber] : -1;
                const auto namedPlot = named >= 0 ? plotOfName.constFind(named) : plotOfName.constEnd();
                if (namedPlot != plotOfName.constEnd() && plotKeys[namedPlot.value()] == key) {
                    plots[namedPlot.value()].series.append(s);
                    ++k;
                    continue;
                }
                const bool nameIsNew = named >= 0 && namedPlot == plotOfName.constEnd();
                if (nameIsNew || !plotOfType.contains(key)) {
                    ChartPlot p;
                    p.type = st;
                    p.element = st == ChartType::Other ? el : QString();
                    p.filled = st == ChartType::Radar && m_filledRadar;
                    p.stock = stock;
                    p.bubbles = bubble;
                    p.axisIds[0] = 111;
                    p.axisIds[1] = 222;
                    p.varyColors = st == ChartType::Pie || st == ChartType::Doughnut;
                    if (!plotOfType.contains(key)) plotOfType.insert(key, int(plots.size()));
                    if (nameIsNew) plotOfName.insert(named, int(plots.size()));
                    plotKeys.append(key);
                    plots.append(p);
                    plots.last().series.append(s);
                    ++k;
                    continue;
                }
                plots[plotOfType[key]].series.append(s);
                ++k;
            }
        if (cutSeries) note(QCoreApplication::translate("Sheet", "series past the %1 a chart may have").arg(kMaxSeries));
        if (cutPoints) note(QCoreApplication::translate("Sheet", "points past the %1 a series may have").arg(kMaxPoints));
        // what the plot area says of the kinds
        for (ChartPlot &p : plots) {
            if (plotProps.value(QStringLiteral("chart:chart:vertical")) == QLatin1String("true") && p.type == ChartType::Bar) p.horizontal = true;
            if (plotProps.value(QStringLiteral("chart:chart:percentage")) == QLatin1String("true")) p.grouping = jp::office::ChartGrouping::PercentStacked;
            else if (plotProps.value(QStringLiteral("chart:chart:stacked")) == QLatin1String("true")) p.grouping = jp::office::ChartGrouping::Stacked;
            else p.grouping = (p.type == ChartType::Line || p.type == ChartType::Area || p.type == ChartType::Radar) ? jp::office::ChartGrouping::Standard : jp::office::ChartGrouping::Clustered;
            bool ok = false;
            const int gap = plotProps.value(QStringLiteral("chart:chart:gap-width")).toInt(&ok);
            if (ok) p.gapWidth = std::clamp(gap, 0, 500);
            const int overlap = plotProps.value(QStringLiteral("chart:chart:overlap")).toInt(&ok);
            if (ok) p.overlap = std::clamp(overlap, -100, 100);
            const int angle = plotProps.value(QStringLiteral("chart:chart:angle-offset")).toInt(&ok);
            if (ok) p.firstSliceAngle = ((90 - angle) % 360 + 360) % 360;
            p.markers = plotProps.value(QStringLiteral("chart:chart:symbol-type")) != QLatin1String("none");
            if (p.type == ChartType::Radar) {
                // markers are off unless a symbol is said: on the plot, or on a series
                bool any = false;
                for (const ChartSeries &s : std::as_const(p.series)) any = any || s.marker.symbol != ChartMarker::None;
                const QString said = plotProps.value(QStringLiteral("chart:chart:symbol-type"));
                p.markers = said.isEmpty() ? any : said != QLatin1String("none");
            }
            if (p.type == ChartType::Scatter) p.lines = !p.bubbles && plotProps.value(QStringLiteral("chart:chart:lines")) != QLatin1String("false");
            if (p.stock) {
                p.grouping = jp::office::ChartGrouping::Standard;
                p.markers = false;
                p.hiLowLines = true;
                p.upDownBars = p.series.size() == 4;
            }
        }
        // the looks of the plots that share a kind with another (the project's jo:plot-settings, each with the place of its plot): the first for each plot is used, and one for a plot that is not
        // there, or a value that is not one, is ignored
        if (plotArea && indexed) {
            QSet<int> done;
            const auto flag = [](const NodePtr &e, const char *name, bool *out) {
                const QString v = e->attrs.value(QLatin1String(name));
                if (v == QLatin1String("true")) *out = true;
                else if (v == QLatin1String("false")) *out = false;
            };
            const auto number = [](const NodePtr &e, const char *name, int lo, int hi, int *out) {
                bool ok = false;
                const int v = e->attrs.value(QLatin1String(name)).toInt(&ok);
                if (ok) *out = std::clamp(v, lo, hi);
            };
            for (const NodePtr &n : plotArea->children) {
                if (n->name != QLatin1String("plot-settings")) continue;
                bool ok = false;
                const int at = n->attrs.value(QStringLiteral("plot")).toInt(&ok);
                if (!ok || at < 0 || at >= int(plots.size()) || done.contains(at)) continue;
                done.insert(at);
                ChartPlot &p = plots[at];
                // each setting only where the standard way of reading applies it
                const bool bar = p.type == ChartType::Bar, lineOrArea = (p.type == ChartType::Line || p.type == ChartType::Area) && !p.stock;
                const QString g = n->attrs.value(QStringLiteral("grouping"));
                if (bar || lineOrArea) {
                    if (g == QLatin1String("stacked")) p.grouping = jp::office::ChartGrouping::Stacked;
                    else if (g == QLatin1String("percent")) p.grouping = jp::office::ChartGrouping::PercentStacked;
                    else if (g == QLatin1String("clustered") && bar) p.grouping = jp::office::ChartGrouping::Clustered;
                    else if (g == QLatin1String("standard") && lineOrArea) p.grouping = jp::office::ChartGrouping::Standard;
                }
                if (bar) {
                    flag(n, "horizontal", &p.horizontal);
                    number(n, "gap-width", 0, 500, &p.gapWidth);
                    number(n, "overlap", -100, 100, &p.overlap);
                }
                if (!p.stock) flag(n, "markers", &p.markers);
                if (p.type == ChartType::Scatter && !p.bubbles) {
                    flag(n, "lines", &p.lines);
                    flag(n, "smooth", &p.smooth);
                }
                if (p.type == ChartType::Pie || p.type == ChartType::Doughnut) {
                    flag(n, "vary-colors", &p.varyColors);
                    bool good = false;
                    const int angle = n->attrs.value(QStringLiteral("first-slice-angle")).toInt(&good);
                    if (good) p.firstSliceAngle = ((angle % 360) + 360) % 360;
                }
                if (p.type == ChartType::Doughnut) number(n, "hole-size", 0, 100, &p.holeSize);
            }
        }
        // the lines and bars between the series: the plot area's own elements. Each names its plot by the project's jo:plot (the place among the chart's plots); with none (another program's file) it is for
        // the stock plot or else the first line or area plot. Of the elements that name one plot, the first of each kind is used and the rest are left out; one that names no plot, or a plot that
        // takes none of these (a bar chart, say), or whose number is not one, is ignored.
        if (plotArea) {
            const auto takes = [](const ChartPlot &p) { return p.stock || ((p.type == ChartType::Line || p.type == ChartType::Area) && !p.bubbles); };
            int fallback = -1;
            QSet<int> kindSeen;
            for (int i = 0; i < int(plots.size()) && fallback < 0; ++i)
                if (takes(plots[i])) fallback = i;
            QVector<int> kindFirst;   // the first plot of each kind, in the order of the kinds
            for (int i = 0; i < int(plots.size()); ++i) {
                const int key = plotKindKey(plots[i].type, plots[i].filled, plots[i].stock, plots[i].bubbles);
                if (!kindSeen.contains(key)) {
                    kindSeen.insert(key);
                    kindFirst.append(i);
                }
            }
            QVector<char> gotGain(plots.size(), 0), gotLoss(plots.size(), 0), gotRange(plots.size(), 0), gotDrop(plots.size(), 0);
            bool any = false, placed = false;
            const auto styleOf = [this](const NodePtr &n) { return props(n->attrs.value(QStringLiteral("chart:style-name"))); };
            const auto barFill = [this](const Props &pr, QColor *out) {
                const QString kind = pr.value(QStringLiteral("graphic:draw:fill"));
                QColor color;
                if (kind == QLatin1String("solid") && colorOf(pr.value(QStringLiteral("graphic:draw:fill-color")), &color)) *out = color;
                else if (isOtherFill(kind)) note(QCoreApplication::translate("Sheet", "gradient and pattern fills of charts (they are written as one color)"));
            };
            for (const NodePtr &n : plotArea->children) {
                const bool standard = n->name.startsWith(QLatin1String("chart:"));
                const QString local = standard ? n->name.mid(6) : n->name;
                enum { Gain, Loss, Range, Drop } kind;
                if (local == QLatin1String("stock-gain-marker")) kind = Gain;
                else if (local == QLatin1String("stock-loss-marker")) kind = Loss;
                else if (local == QLatin1String("stock-range-line")) kind = Range;
                else if (!standard && local == QLatin1String("drop-lines")) kind = Drop;
                else continue;
                any = true;
                int at = fallback;
                // a part names its plot by its place (jo:plot-position, when the file's indexes are the writer's) or by the place of its kind (jo:plot, which is the plot itself for a chart with one plot of each kind)
                if (n->attrs.contains(QStringLiteral("plot-position"))) {
                    bool ok = false;
                    const int named = n->attrs.value(QStringLiteral("plot-position")).toInt(&ok);
                    at = indexed && ok && named >= 0 && named < int(plots.size()) ? named : -1;
                } else if (n->attrs.contains(QStringLiteral("plot"))) {
                    bool ok = false;
                    const int named = n->attrs.value(QStringLiteral("plot")).toInt(&ok);
                    at = ok && named >= 0 && named < int(kindFirst.size()) ? kindFirst[named] : -1;
                }
                if (at < 0 || !takes(plots[at])) continue;
                placed = true;
                ChartPlot &target = plots[at];
                const Props sp = styleOf(n);
                char *got = kind == Gain ? gotGain.data() : kind == Loss ? gotLoss.data() : kind == Range ? gotRange.data() : gotDrop.data();
                if (got[at]) continue;
                got[at] = 1;
                if (kind == Range) {
                    target.hiLowLines = true;
                    target.hiLowLine = lineOf(sp);
                } else if (kind == Drop) {
                    target.dropLines = true;
                    target.dropLine = lineOf(sp);
                } else {
                    if (!target.stock) target.upDownBars = true;
                    if (!target.upDownBars) continue;
                    if (kind == Gain) {
                        barFill(sp, &target.upBarFill);
                        target.upBarLine = lineOf(sp);
                    } else {
                        barFill(sp, &target.downBarFill);
                        target.downBarLine = lineOf(sp);
                    }
                    bool ok = false;
                    const int gap = (standard ? plotProps.value(QStringLiteral("chart:up-down-gap")) : n->attrs.value(QStringLiteral("up-down-gap"))).toInt(&ok);
                    if (ok) target.upDownGap = std::clamp(gap, 0, 500);
                }
            }
            if (any && !placed && fallback < 0) note(QCoreApplication::translate("Sheet", "drop lines, high-low lines, and up-down bars of charts"));
        }
        // the data table, after the legend: its borders and keys, its line and fill, its text
        if (const NodePtr table = child(root, "loext:data-table")) {
            const Props tp = props(table->attrs.value(QStringLiteral("chart:style-name")));
            const auto on = [&tp](const char *name) { const QString v = tp.value(QStringLiteral("chart:loext:") + QLatin1String(name)); return v.isEmpty() || v == QLatin1String("true"); };   // (said nothing: shown)
            ChartDataTable &t = c.dataTable;
            t.present = true;
            t.horzBorder = on("show-horizontal-border");
            t.vertBorder = on("show-vertical-border");
            t.outline = on("show-outline");
            t.keys = on("show-keys");
            t.line = lineOf(tp);
            QColor fill;
            if (tp.value(QStringLiteral("graphic:draw:fill")) == QLatin1String("none")) t.noFill = true;
            else if (tp.value(QStringLiteral("graphic:draw:fill")) == QLatin1String("solid") && colorOf(tp.value(QStringLiteral("graphic:draw:fill-color")), &fill)) t.fill = fill;
            else if (isOtherFill(tp.value(QStringLiteral("graphic:draw:fill")))) note(QCoreApplication::translate("Sheet", "gradient and pattern fills of charts (they are written as one color)"));
            t.font = fontOf(tp);
        }
        c.plots = plots;
        c.pointsLeftOut = m_pointsLeftOut;
        // the axes of the model
        if (type != ChartType::Pie && type != ChartType::Doughnut) {
            ChartAxis ax;
            ax.id = 111;
            ax.crossId = 222;
            ChartAxis ay;
            ay.id = 222;
            ay.crossId = 111;
            ay.kind = ChartAxis::Value;
            const bool horizontal = !plots.isEmpty() && plots[0].horizontal;
            ax.kind = type == ChartType::Scatter ? ChartAxis::Value : ChartAxis::Category;
            ax.position = horizontal ? QStringLiteral("l") : QStringLiteral("b");
            ay.position = horizontal ? QStringLiteral("b") : QStringLiteral("l");
            fillAxis(&ax, xNode, width, height);
            fillAxis(&ay, yNode, width, height);
            if (!ay.majorGridlines && !yNode) ay.majorGridlines = false;
            c.axes = {ax, ay};
        }
        // a stock chart that fits no form (its volume, drawn here against a second axis this format does not model, among them) is drawn as the kinds not drawn yet are
        if (chartStockForm(c) == jp::office::ChartStockForm::None)
            for (ChartPlot &p : c.plots)
                if (p.stock) {
                    p.stock = false;
                    p.type = ChartType::Other;
                    p.hiLowLines = p.upDownBars = false;
                }
        *out = c;
        return true;
    }

private:
    const ods::StyleStore &m_store;
    const QHash<QString, QString> *m_renames;
    QStringList *m_notes;
    QSet<QString> m_told;
    // the chart's own table: its cells by row and column (the first row is the header when the table has header rows)
    struct Cell {
        bool number = false, text = false;
        double value = 0;
        QString string;
    };
    QVector<QVector<Cell>> m_grid;
    qint64 m_cells = 0;
    bool m_header = false;

    void note(const QString &what)
    {
        if (m_notes && !m_told.contains(what)) {
            m_told.insert(what);
            *m_notes << what;
        }
    }

    static QVector<QColor> defaultPalette()
    {
        QVector<QColor> v;
        for (const char *c : {"#004586", "#ff420e", "#ffd320", "#579d1c", "#7e0021", "#83caff", "#314004", "#aecf00", "#4b1f6f", "#ff950e", "#c5000b", "#0084d1"}) v << QColor(QLatin1String(c));
        return v;
    }

    Props props(const QString &style) const { return style.isEmpty() ? Props() : m_store.resolve(QStringLiteral("chart"), style); }

    static NodePtr child(const NodePtr &n, const char *name)
    {
        if (!n) return nullptr;
        for (const NodePtr &c : n->children)
            if (c->name == QLatin1String(name)) return c;
        return nullptr;
    }

    static bool colorOf(const QString &text, QColor *color)
    {
        quint32 rgb = 0;
        if (!ods::colorOf(text, &rgb)) return false;
        *color = QColor::fromRgb(rgb);
        return true;
    }

    static bool typeOf(const QString &cls, ChartType *type, QString *element)
    {
        if (cls == QLatin1String("chart:bar")) *type = ChartType::Bar;
        else if (cls == QLatin1String("chart:line")) *type = ChartType::Line;
        else if (cls == QLatin1String("chart:area")) *type = ChartType::Area;
        else if (cls == QLatin1String("chart:circle")) *type = ChartType::Pie;
        else if (cls == QLatin1String("chart:ring")) *type = ChartType::Doughnut;
        else if (cls == QLatin1String("chart:scatter")) *type = ChartType::Scatter;
        else if (cls == QLatin1String("chart:radar") || cls == QLatin1String("chart:filled-radar")) *type = ChartType::Radar;
        else if (cls == QLatin1String("chart:stock")) {
            *type = ChartType::Line;   // (a stock chart is a line plot of its own look; the chart is made Other below when its series fit no form)
            *element = QStringLiteral("stockChart");
        } else if (cls == QLatin1String("chart:bubble")) {
            *type = ChartType::Scatter;   // (a scatter plot that is a bubble chart; the element says so)
            *element = QStringLiteral("bubbleChart");
        } else if (cls == QLatin1String("chart:gantt")) {
            *type = ChartType::Other;
            *element = QStringLiteral("bubbleChart");
        } else if (cls.isEmpty()) {
            *type = ChartType::Bar;
        } else {
            return false;
        }
        return true;
    }

    ChartLine lineOf(const Props &p) const
    {
        ChartLine l;
        const QString stroke = p.value(QStringLiteral("graphic:draw:stroke"));
        if (stroke.isEmpty()) return l;
        l.set = true;
        if (stroke == QLatin1String("none")) {
            l.none = true;
            return l;
        }
        QColor color;
        if (colorOf(p.value(QStringLiteral("graphic:svg:stroke-color")), &color)) l.color = color;
        qint64 w = 0;
        if (odsdraw::lengthEmu(p.value(QStringLiteral("graphic:svg:stroke-width")), &w) && w > 0) l.width = std::min(1584.0, double(w) / kEmuPerPoint);
        if (stroke == QLatin1String("dash")) {
            const QString d = p.value(QStringLiteral("graphic:draw:stroke-dash")).toLower();
            l.dash = d.contains(QLatin1String("dot")) && d.contains(QLatin1String("dash")) ? QStringLiteral("dashDot") : d.contains(QLatin1String("dot")) ? QStringLiteral("sysDot") : QStringLiteral("dash");
        }
        return l;
    }

    ChartFont fontOf(const Props &p) const
    {
        ChartFont f;
        qint64 emu = 0;
        if (odsdraw::lengthEmu(p.value(QStringLiteral("text:fo:font-size")), &emu) && emu > 0) f.size = std::min(409.0, double(emu) / kEmuPerPoint);
        const QString weight = p.value(QStringLiteral("text:fo:font-weight"));
        if (!weight.isEmpty()) f.bold = weight == QLatin1String("bold") || weight.toInt() >= 600 ? 1 : 0;
        const QString italic = p.value(QStringLiteral("text:fo:font-style"));
        if (!italic.isEmpty()) f.italic = italic == QLatin1String("italic") || italic == QLatin1String("oblique") ? 1 : 0;
        QColor color;
        if (colorOf(p.value(QStringLiteral("text:fo:color")), &color)) f.color = color;
        QString family = p.value(QStringLiteral("text:fo:font-family"));
        if (family.isEmpty()) family = p.value(QStringLiteral("text:style:font-name"));
        family.remove(QLatin1Char('\''));
        if (family.size() < 200) f.family = family;
        return f;
    }

    static QString textOfNode(const NodePtr &n, int depth = 0)
    {
        QString s;
        if (!n || depth > 8) return s;
        for (int i = 0; i <= int(n->children.size()); ++i) {
            s += n->texts.value(i);
            if (i < n->children.size()) {
                const NodePtr &c = n->children[i];
                if (c->name == QLatin1String("text:s")) s += QLatin1Char(' ');
                else if (c->name == QLatin1String("text:tab")) s += QLatin1Char('\t');
                else s += textOfNode(c, depth + 1);
            }
        }
        return s;
    }

    ChartTitle titleOf(const NodePtr &t, qint64 width, qint64 height) const
    {
        ChartTitle title;
        QStringList lines;
        for (const NodePtr &p : t->children)
            if (p->name == QLatin1String("text:p")) lines << textOfNode(p).left(kChartMaxLabel * 4);
        title.text = lines.join(QLatin1Char('\n'));
        title.present = !title.text.isEmpty();
        title.font = fontOf(props(t->attrs.value(QStringLiteral("chart:style-name"))));
        qint64 x = 0, y = 0;
        if (width > 0 && height > 0 && odsdraw::lengthEmu(t->attrs.value(QStringLiteral("svg:x")), &x) && odsdraw::lengthEmu(t->attrs.value(QStringLiteral("svg:y")), &y)) {
            title.manual = true;
            title.x = std::clamp(double(x) / double(width), 0.0, 1.0);
            title.y = std::clamp(double(y) / double(height), 0.0, 1.0);
        }
        return title;
    }

    NodePtr axisNode(const NodePtr &plotArea, const QString &dimension)
    {
        if (!plotArea) return nullptr;
        NodePtr found;
        for (const NodePtr &n : plotArea->children) {
            if (n->name != QLatin1String("chart:axis") || n->attrs.value(QStringLiteral("chart:dimension")) != dimension) continue;
            if (n->attrs.value(QStringLiteral("chart:name")).startsWith(QLatin1String("secondary"))) {
                note(QCoreApplication::translate("Sheet", "secondary axes of charts"));
                continue;
            }
            if (!found) found = n;
        }
        return found;
    }

    void fillAxis(ChartAxis *a, const NodePtr &n, qint64 width, qint64 height)
    {
        Q_UNUSED(width);
        Q_UNUSED(height);
        if (!n) {
            a->deleted = false;
            return;
        }
        const QString styleName = n->attrs.value(QStringLiteral("chart:style-name"));
        const Props p = props(styleName);
        if (p.value(QStringLiteral("chart:chart:logarithmic")) == QLatin1String("true")) a->logBase = 10;
        bool ok = false;
        double v = p.value(QStringLiteral("chart:chart:minimum")).toDouble(&ok);
        if (ok && std::isfinite(v)) {
            a->autoMin = false;
            a->min = v;
        }
        v = p.value(QStringLiteral("chart:chart:maximum")).toDouble(&ok);
        if (ok && std::isfinite(v)) {
            a->autoMax = false;
            a->max = v;
        }
        v = p.value(QStringLiteral("chart:chart:interval-major")).toDouble(&ok);
        if (ok && std::isfinite(v) && v > 0) a->majorUnit = v;
        const int divisor = p.value(QStringLiteral("chart:chart:interval-minor-divisor")).toInt(&ok);
        if (ok && divisor > 1 && a->majorUnit > 0) a->minorUnit = a->majorUnit / divisor;
        a->reversed = p.value(QStringLiteral("chart:chart:reverse-direction")) == QLatin1String("true");
        a->deleted = p.value(QStringLiteral("chart:chart:visible")) == QLatin1String("false");
        if (p.value(QStringLiteral("chart:chart:display-label")) == QLatin1String("false")) a->labelPosition = QStringLiteral("none");
        const bool inner = p.value(QStringLiteral("chart:chart:tick-marks-major-inner")) == QLatin1String("true"), outer = p.value(QStringLiteral("chart:chart:tick-marks-major-outer")) != QLatin1String("false");
        a->majorTick = inner && outer ? QStringLiteral("cross") : inner ? QStringLiteral("in") : outer ? QStringLiteral("out") : QStringLiteral("none");
        const QString dataStyle = m_store.dataStyleOf(QStringLiteral("chart"), styleName);
        if (!dataStyle.isEmpty() && p.value(QStringLiteral("chart:chart:link-data-style-to-source")) == QLatin1String("false")) {
            a->format = m_store.dataStyleCode(dataStyle);
            a->formatLinked = false;
        }
        a->line = lineOf(p);
        a->font = fontOf(p);
        if (const NodePtr t = child(n, "chart:title")) a->title = titleOf(t, 0, 0);
        for (const NodePtr &g : n->children) {
            if (g->name != QLatin1String("chart:grid")) continue;
            if (g->attrs.value(QStringLiteral("chart:class")) == QLatin1String("minor")) a->minorGridlines = true;
            else {
                a->majorGridlines = true;
                a->gridline = lineOf(props(g->attrs.value(QStringLiteral("chart:style-name"))));
            }
        }
    }

    // ---- the table
    void collectRows(const NodePtr &n, bool inHeader, int depth, int *headerRows)
    {
        if (depth > 6) return;
        for (const NodePtr &c : n->children) {
            if (c->name == QLatin1String("table:table-header-rows")) {
                collectRows(c, true, depth + 1, headerRows);
            } else if (c->name == QLatin1String("table:table-rows") || c->name == QLatin1String("table:table-row-group")) {
                collectRows(c, inHeader, depth + 1, headerRows);
            } else if (c->name == QLatin1String("table:table-row")) {
                bool ok = false;
                int repeat = c->attrs.value(QStringLiteral("table:number-rows-repeated")).toInt(&ok);
                if (!ok || repeat < 1) repeat = 1;
                QVector<Cell> row;
                for (const NodePtr &cell : c->children) {
                    if (cell->name != QLatin1String("table:table-cell") && cell->name != QLatin1String("table:covered-table-cell")) continue;
                    if (row.size() >= 2 * kMaxSeries + 4) {
                        note(QCoreApplication::translate("Sheet", "series past the %1 a chart may have").arg(kMaxSeries));
                        break;
                    }
                    int cols = cell->attrs.value(QStringLiteral("table:number-columns-repeated")).toInt(&ok);
                    if (!ok || cols < 1) cols = 1;
                    Cell v;
                    const QString type = cell->attrs.value(QStringLiteral("office:value-type"));
                    if (type == QLatin1String("float") || type == QLatin1String("percentage") || type == QLatin1String("currency")) {
                        double d = cell->attrs.value(QStringLiteral("office:value")).toDouble(&ok);
                        if (ok && std::isfinite(d)) {
                            v.number = true;
                            v.value = d;
                        }
                    }
                    if (type == QLatin1String("string") || v.number) {
                        v.text = true;
                        v.string = textOfNode(cell).left(kChartMaxLabel * 4);
                    }
                    for (int i = 0; i < cols && row.size() < 2 * kMaxSeries + 4; ++i) row.append(v);
                }
                for (int i = 0; i < repeat; ++i) {
                    if (m_grid.size() > kMaxPoints || m_cells + row.size() > kMaxPointsInChart * 2) {
                        note(QCoreApplication::translate("Sheet", "points past the %1 a series may have").arg(kMaxPoints));
                        return;
                    }
                    m_cells += row.size();
                    m_grid.append(row);
                }
                if (inHeader) *headerRows += 1;
            }
        }
    }

    void readTable(const NodePtr &root)
    {
        const NodePtr table = child(root, "table:table");
        if (!table) return;
        int header = 0;
        collectRows(table, false, 0, &header);
        m_header = header > 0;
    }

    int bodyStart() const { return m_header ? 1 : 0; }
    Cell cellAt(int row, int col) const { return row >= 0 && row < m_grid.size() && col >= 0 && col < m_grid[row].size() ? m_grid[row][col] : Cell(); }

    // The numbers of a column of the table, between two rows (from 0).
    QVector<double> numbersOf(int col, int row1, int row2, bool *cut) const
    {
        QVector<double> v;
        for (int r = row1; r <= row2 && r < m_grid.size(); ++r) {
            if (int(v.size()) >= kMaxPoints) {
                if (cut) *cut = true;
                break;
            }
            const Cell c = cellAt(r, col);
            v.append(c.number ? c.value : std::numeric_limits<double>::quiet_NaN());
        }
        return v;
    }
    QStringList textsOf(int col, int row1, int row2) const
    {
        QStringList v;
        for (int r = row1; r <= row2 && r < m_grid.size() && int(v.size()) < kMaxPoints; ++r) v << cellAt(r, col).string;
        return v;
    }

    bool m_filledRadar = false;   // the series being read is of a filled radar
    bool m_bubbleSeries = false;  // and of a bubble chart
    qint64 m_styledPoints = 0;    // the points of the chart being read that carry a color or look of their own, in all its series
    bool m_pointsLeftOut = false; // some of them were left plain for the limit
    ChartSeries seriesOf(const NodePtr &n, int k, ChartType type, const QVector<QColor> &palette, const QString &categoriesAddress, bool *cutPoints, qint64 *total)
    {
        ChartSeries s;
        const Props p = props(n->attrs.value(QStringLiteral("chart:style-name")));
        const QString valuesAddress = n->attrs.value(QStringLiteral("chart:values-cell-range-address")), labelAddress = n->attrs.value(QStringLiteral("chart:label-cell-address"));
        int col = 0, r1 = 0, r2 = 0;
        // the numbers
        if (m_bubbleSeries) {
            // a bubble series: its values are the sizes, and its domains are x, then y
            QVector<QString> domains;
            for (const NodePtr &d : n->children)
                if (d->name == QLatin1String("chart:domain") && domains.size() < 2) domains << d->attrs.value(QStringLiteral("table:cell-range-address"));
            auto column = [&](const QString &address, int fallback, QVector<double> *out, QString *ref, int *usedCol) {
                int c = 0, a = 0, b = 0;
                if (localRange(address, &c, &a, &b)) {
                    *out = numbersOf(c, a, b, cutPoints);
                } else {
                    *ref = xlsxRange(address, m_renames);
                    c = fallback;
                    *out = numbersOf(c, bodyStart(), m_grid.size() - 1, cutPoints);
                }
                if (usedCol) *usedCol = c;
                if (*total + out->size() > kMaxPointsInChart) {
                    out->clear();
                    *cutPoints = true;
                }
                *total += out->size();
            };
            int yCol = 3 * k + 2;
            if (domains.size() >= 2) {
                column(domains[0], 3 * k + 1, &s.xValues, &s.xRef, nullptr);
                column(domains[1], 3 * k + 2, &s.values, &s.valueRef, &yCol);
                column(valuesAddress, 3 * k + 3, &s.sizes, &s.sizeRef, nullptr);
            } else {
                // (one domain: the x values, and the values are y; no sizes)
                if (!domains.isEmpty()) column(domains[0], 3 * k + 1, &s.xValues, &s.xRef, nullptr);
                column(valuesAddress, 3 * k + 2, &s.values, &s.valueRef, &yCol);
            }
            col = yCol;
        } else if (localRange(valuesAddress, &col, &r1, &r2)) {
            s.values = numbersOf(col, r1, r2, cutPoints);
        } else {
            s.valueRef = xlsxRange(valuesAddress, m_renames);
            col = type == ChartType::Scatter ? 2 * k + 2 : k + 1;
            s.values = numbersOf(col, bodyStart(), m_grid.size() - 1, cutPoints);
        }
        if (!m_bubbleSeries) {
            if (*total + s.values.size() > kMaxPointsInChart) {
                s.values.clear();
                *cutPoints = true;
            }
            *total += s.values.size();
        }
        const int valuesCol = col;
        // the name
        if (localRange(labelAddress, &col, &r1, &r2)) {
            s.name = cellAt(r1, col).string;
        } else {
            s.nameRef = xlsxRange(labelAddress, m_renames);
            s.name = cellAt(0, valuesCol).string;
            if (!m_header) s.name.clear();
        }
        // the categories
        int ccol = 0, c1 = 0, c2 = 0;
        if (localRange(categoriesAddress, &ccol, &c1, &c2)) {
            s.categories = textsOf(ccol, c1, c2);
        } else {
            s.categoryRef = xlsxRange(categoriesAddress, m_renames);
            if (!m_grid.isEmpty()) s.categories = textsOf(0, bodyStart(), m_grid.size() - 1);
        }
        if (s.categories.size() > s.values.size() && !s.values.isEmpty()) s.categories = s.categories.mid(0, s.values.size());
        // a scatter's x values
        if (type == ChartType::Scatter && !m_bubbleSeries)
            for (const NodePtr &d : n->children)
                if (d->name == QLatin1String("chart:domain")) {
                    const QString address = d->attrs.value(QStringLiteral("table:cell-range-address"));
                    int xcol = 0, x1 = 0, x2 = 0;
                    if (localRange(address, &xcol, &x1, &x2)) s.xValues = numbersOf(xcol, x1, x2, cutPoints);
                    else {
                        s.xRef = xlsxRange(address, m_renames);
                        if (!m_grid.isEmpty()) s.xValues = numbersOf(2 * k + 1, bodyStart(), m_grid.size() - 1, cutPoints);
                    }
                    break;
                }
        // how it looks
        const bool lineLike = type == ChartType::Line || (type == ChartType::Scatter && !m_bubbleSeries) || (type == ChartType::Radar && !m_filledRadar);
        s.color = palette.isEmpty() ? QColor(Qt::gray) : palette[k % palette.size()];
        QColor color;
        const QString fill = p.value(QStringLiteral("graphic:draw:fill"));
        ChartLine line = lineOf(p);
        if (lineLike) {
            if (line.color.isValid()) {
                s.color = line.color;
                s.colorFromFile = true;
            } else if (colorOf(p.value(QStringLiteral("graphic:draw:fill-color")), &color)) {
                s.color = color;
                s.colorFromFile = true;
            }
            line.color = QColor();
            s.outline = line;
            s.outline.color = s.color;
        } else {
            if (fill == QLatin1String("none")) s.noFill = true;
            else if (colorOf(p.value(QStringLiteral("graphic:draw:fill-color")), &color)) {
                s.color = color;
                s.colorFromFile = true;
            }
            s.outline = line;
        }
        const QString symbol = p.value(QStringLiteral("chart:chart:symbol-type"));
        if (symbol == QLatin1String("none") || (type == ChartType::Radar && symbol.isEmpty())) s.marker.symbol = ChartMarker::None;
        else if (symbol == QLatin1String("named-symbol")) {
            static const QHash<QString, ChartMarker::Symbol> names = {{"circle", ChartMarker::Circle}, {"diamond", ChartMarker::Diamond}, {"square", ChartMarker::Square}, {"arrow-up", ChartMarker::Triangle},
                                                                      {"x", ChartMarker::X}, {"plus", ChartMarker::Plus}, {"star", ChartMarker::Star}, {"horizontal-bar", ChartMarker::Dash}};
            s.marker.symbol = names.value(p.value(QStringLiteral("chart:chart:symbol-name")), ChartMarker::Auto);
        }
        s.smooth = p.value(QStringLiteral("chart:chart:interpolation")).startsWith(QLatin1String("cubic"));
        bool ok = false;
        const int explosion = p.value(QStringLiteral("chart:chart:pie-offset")).toInt(&ok);
        if (ok) s.explosion = std::clamp(explosion, 0, 400);
        const QString number = p.value(QStringLiteral("chart:chart:data-label-number"));
        s.labels.value = number == QLatin1String("value") || number == QLatin1String("value-and-percentage");
        if (m_bubbleSeries) s.labels.bubbleSize = std::exchange(s.labels.value, false);   // (the value of a bubble, in this format, is its size)
        s.labels.percent = number == QLatin1String("percentage") || number == QLatin1String("value-and-percentage");
        s.labels.category = p.value(QStringLiteral("chart:chart:data-label-text")) == QLatin1String("true");
        s.labels.legendKey = p.value(QStringLiteral("chart:chart:data-label-symbol")) == QLatin1String("true");
        if (s.labels.shown()) {
            static const QHash<QString, QString> positions = {{"outside", "outEnd"}, {"inside", "inEnd"}, {"center", "ctr"}, {"near-origin", "inBase"}, {"top", "t"}, {"bottom", "b"}, {"left", "l"}, {"right", "r"},
                                                              {"avoid-overlap", "bestFit"}};
            s.labels.position = positions.value(p.value(QStringLiteral("chart:chart:label-position")));
            s.labels.font = fontOf(p);
            const QString ds = m_store.dataStyleOf(QStringLiteral("chart"), n->attrs.value(QStringLiteral("chart:style-name")));
            if (!ds.isEmpty() && p.value(QStringLiteral("chart:chart:link-data-style-to-source")) == QLatin1String("false")) s.labels.format = m_store.dataStyleCode(ds);
        }
        // the trendlines and the error bars
        for (const NodePtr &d : n->children) {
            if (d->name == QLatin1String("chart:regression-curve") && s.trendlines.size() < kMaxOdfTrendlines) {
                const Props rp = props(d->attrs.value(QStringLiteral("chart:style-name")));
                auto attr = [&](const char *name) { return rp.value(QStringLiteral("chart:chart:") + QLatin1String(name)); };
                auto extra = [&](const char *name) {
                    const QString v = rp.value(QStringLiteral("chart:loext:regression-") + QLatin1String(name));
                    return v.isEmpty() ? rp.value(QStringLiteral("chart:chart:regression-") + QLatin1String(name)) : v;
                };
                static const QHash<QString, QString> kinds = {{"linear", "linear"}, {"exponential", "exp"}, {"logarithmic", "log"}, {"power", "power"}, {"polynomial", "poly"}, {"moving-average", "movingAvg"}};
                if (!kinds.contains(attr("regression-type"))) continue;
                ChartTrendline t;
                t.type = kinds.value(attr("regression-type"));
                bool good = false;
                if (const int order = extra("max-degree").toInt(&good); good) t.order = std::clamp(order, 2, 6);
                if (const int period = extra("period").toInt(&good); good) t.period = std::clamp(period, 2, 1000);
                if (const double forward = extra("extrapolate-forward").toDouble(&good); good && std::isfinite(forward)) t.forward = std::clamp(forward, 0.0, 1e9);
                if (const double backward = extra("extrapolate-backward").toDouble(&good); good && std::isfinite(backward)) t.backward = std::clamp(backward, 0.0, 1e9);
                if (extra("force-intercept") == QLatin1String("true")) {
                    const double at0 = extra("intercept-value").toDouble(&good);
                    if (good && std::isfinite(at0)) {
                        t.hasIntercept = true;
                        t.intercept = at0;
                    }
                }
                t.name = extra("name").left(kChartMaxLabel);
                if (const NodePtr eq = child(d, "chart:equation")) {
                    t.dispEq = eq->attrs.value(QStringLiteral("chart:display-equation")) == QLatin1String("true");
                    t.dispRSqr = eq->attrs.value(QStringLiteral("chart:display-r-square")) == QLatin1String("true");
                }
                t.line = lineOf(rp);
                s.trendlines.append(t);
            } else if (d->name == QLatin1String("chart:error-indicator") && s.errorBars.size() < 2) {
                const Props ep = props(d->attrs.value(QStringLiteral("chart:style-name")));
                auto attr = [&](const char *name) { return ep.value(QStringLiteral("chart:chart:") + QLatin1String(name)); };
                const QString category = attr("error-category");
                ChartErrorBars b;
                bool good = false;
                if (category == QLatin1String("constant")) {
                    b.valueType = QStringLiteral("fixedVal");
                    const double v = attr("error-upper-limit").toDouble(&good);
                    if (!good) b.value = attr("error-lower-limit").toDouble(&good);
                    else b.value = v;
                    if (!good || !std::isfinite(b.value)) continue;
                } else if (category == QLatin1String("percentage")) {
                    b.valueType = QStringLiteral("percentage");
                    b.value = attr("error-percentage").toDouble(&good);
                    if (!good || !std::isfinite(b.value)) continue;
                } else if (category == QLatin1String("variance")) {
                    note(QCoreApplication::translate("Sheet", "error bars of charts that run by the variance"));
                    continue;
                } else if (category == QLatin1String("standard-deviation")) {
                    b.valueType = QStringLiteral("stdDev");
                    if (const double m = d->attrs.value(QStringLiteral("std-dev-multiplier")).toDouble(&good); good && std::isfinite(m) && m > 0 && m < 1e6) b.value = m;
                } else if (category == QLatin1String("standard-error")) {
                    b.valueType = QStringLiteral("stdErr");
                } else if (category == QLatin1String("cell-range")) {
                    b.valueType = QStringLiteral("cust");
                    const QString up = attr("error-upper-range"), down = attr("error-lower-range");
                    int ucol = 0, u1 = 0, u2 = 0, dcol = 0, d1 = 0, d2 = 0;
                    bool cut = false;
                    if (localRange(up, &ucol, &u1, &u2) && localRange(down, &dcol, &d1, &d2)) {
                        // (the amounts are numbers of the chart: they count against its total)
                        const qint64 wanted = qint64(std::max(u2 - u1, 0)) + std::max(d2 - d1, 0) + 2;
                        if (*total + wanted > kMaxPointsInChart) {
                            *cutPoints = true;
                            continue;
                        }
                        *total += wanted;
                        b.plus = numbersOf(ucol, u1, u2, &cut);
                        b.minus = numbersOf(dcol, d1, d2, &cut);
                    } else {
                        b.plusRef = xlsxRange(up, m_renames);
                        b.minusRef = xlsxRange(down, m_renames);
                    }
                    if ((b.plusRef.isEmpty() || b.minusRef.isEmpty()) && (b.plus.isEmpty() || b.minus.isEmpty())) continue;
                } else {
                    continue;
                }
                const bool upper = attr("error-upper-indicator") != QLatin1String("false"), lower = attr("error-lower-indicator") != QLatin1String("false");
                b.barType = upper && lower ? QStringLiteral("both") : upper ? QStringLiteral("plus") : lower ? QStringLiteral("minus") : QStringLiteral("both");
                b.direction = d->attrs.value(QStringLiteral("chart:dimension")) == QLatin1String("x") ? QStringLiteral("x") : QStringLiteral("y");
                b.line = lineOf(ep);
                s.errorBars.append(b);
            }
        }
        // the points that have a color of their own
        int at = 0;
        for (const NodePtr &d : n->children) {
            if (d->name != QLatin1String("chart:data-point")) continue;
            int repeat = d->attrs.value(QStringLiteral("chart:repeated")).toInt(&ok);
            if (!ok || repeat < 1) repeat = 1;
            repeat = std::min(repeat, kMaxPoints);   // (a run past the limit ends the walk below; the place never wraps)
            const QString sn = d->attrs.value(QStringLiteral("chart:style-name"));
            if (!sn.isEmpty()) {
                const Props pp = props(sn);
                QColor pc;
                const bool hasColor = colorOf(pp.value(QStringLiteral("graphic:draw:fill-color")), &pc);
                const ChartPointLook look = jp::office::chartPointLookFromOdf([&pp](const char *name) {
                    const QString key = QLatin1String(name);
                    return pp.value(key.startsWith(QLatin1String("chart:")) ? QStringLiteral("chart:") + key : QStringLiteral("graphic:") + key);
                }, s.outline);
                if (hasColor || look.any())
                    for (int i = 0; i < repeat && at + i < kMaxPoints; ++i) {
                        // (the points of all the series of a chart that carry a color or look are bounded together; past that they are left plain and told)
                        if (m_styledPoints >= kMaxPointsInChart) {
                            m_pointsLeftOut = true;
                            note(QCoreApplication::translate("Sheet", "points past the %1 a chart may have").arg(kMaxPointsInChart));
                            break;
                        }
                        ++m_styledPoints;
                        if (hasColor) s.pointColors.insert(at + i, pc);
                        if (look.any()) s.pointLooks.insert(at + i, look);
                    }
            }
            at += repeat;
            if (at >= kMaxPoints) break;
        }
        return s;
    }
};

} // namespace

QByteArray chartToOdf(const jp::office::Chart &chart, qint64 widthEmu, qint64 heightEmu, QStringList *notes)
{
    Writer w(chart, std::max<qint64>(widthEmu, 1), std::max<qint64>(heightEmu, 1), notes);
    return w.run();
}

bool chartFromOdf(const QByteArray &content, const ods::StyleStore &store, const QHash<QString, QString> *renames, jp::office::Chart *out, QString *error, QStringList *notes)
{
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    if (content.size() > kMaxPartBytes) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The chart is larger than this program reads."));
    QBuffer buffer;
    buffer.setData(content);
    buffer.open(QIODevice::ReadOnly);
    jp::office::XmlGuardDevice guard(&buffer, qint64(64) << 20);
    guard.open(QIODevice::ReadOnly);
    QXmlStreamReader xml(&guard);
    odsdraw::Counters counters;
    counters.maxNodes = 1200000;   // (a cell for each of the points a chart may hold, and the rows they are in)
    odsdraw::NodePtr root;
    int depth = 0;
    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType t = xml.readNext();
        if (t == QXmlStreamReader::StartElement) {
            if (xml.namespaceUri() == QLatin1String("urn:oasis:names:tc:opendocument:xmlns:chart:1.0") && xml.name() == QLatin1String("chart")) {
                if (!odsdraw::readNode(xml, 100, &counters, &root)) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The chart is damaged."));
                break;
            }
            if (++depth > 20) return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The chart is damaged."));
        } else if (t == QXmlStreamReader::EndElement) {
            --depth;
        } else if (t == QXmlStreamReader::DTD || t == QXmlStreamReader::EntityReference || t == QXmlStreamReader::Invalid) {
            return fail(QCoreApplication::translate("jp::office::sheet::Ods", "The chart is damaged."));
        }
    }
    if (!root) return fail(xml.hasError() || guard.refused() ? QCoreApplication::translate("jp::office::sheet::Ods", "The chart is damaged.") : QCoreApplication::translate("jp::office::sheet::Ods", "The file holds no chart there."));
    if (counters.over && notes) *notes << QCoreApplication::translate("jp::office::sheet::Ods", "parts of a chart past the limits on drawings");
    Reader reader(store, renames, notes);
    return reader.run(root, out, error);
}

void setOneKindOnePlotForTest(bool on) { g_oneKindOnePlot.store(on); }

} // namespace jp::office::sheet::odschart
