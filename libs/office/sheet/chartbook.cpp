#include "sheet/chartbook.h"

#include "sheet/blankbook.h"
#include "sheet/cellref.h"
#include "sheet/chartops.h"
#include "sheet/sheetreader.h"
#include "sheet/xlsxsave.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QPair>
#include <QSet>

#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>

namespace jp::office::sheet {

namespace {
std::atomic<qint64> g_made{0};

const char *const kSheet = "Sheet1";

QString absCell(quint32 row, quint32 col) { return QStringLiteral("$") + columnName(col) + QStringLiteral("$") + QString::number(qint64(row) + 1); }
QString absBlock(quint32 col, quint32 row1, quint32 row2) { return QLatin1String(kSheet) + QStringLiteral("!") + absCell(row1, col) + QLatin1Char(':') + absCell(row2, col); }
QString absOne(quint32 col, quint32 row) { return QLatin1String(kSheet) + QStringLiteral("!") + absCell(row, col); }

struct Layout {
    QVector<ChartSeries *> series;
    QVector<bool> sized;     // the series has a column of sizes (a bubble plot's, with sizes)
    int points = 0;
    bool xy = false;         // the first column holds numbers every series is plotted against (a scatter's or bubble chart's x)
    bool numericWords = false;   // the words are numbers (a date axis's)
};

bool finite(const QVector<double> &v, bool allowBlank)
{
    for (double d : v)
        if (std::isnan(d) ? !allowBlank : !std::isfinite(d)) return false;
    return true;
}

// The series of the chart in order, and what they share; empty reason when the chart can be laid out.
bool layoutOf(Chart &chart, Layout *out)
{
    if (!chart.externalDataId.isEmpty() || !chart.pivotName.isEmpty() || chart.pivotTable >= 0) return false;
    bool scatter = false, other = false;
    for (ChartPlot &p : chart.plots) {
        (p.type == ChartType::Scatter ? scatter : other) = true;
        for (ChartSeries &s : p.series) {
            out->series << &s;
            out->sized << (p.bubbles && !s.sizes.isEmpty());
        }
    }
    // (a chart of one kind of plot: the numbers a plot does not draw, left from another kind, are not laid out)
    if (out->series.isEmpty() || out->series.size() > kMostChartSeries || (scatter && other)) return false;
    const ChartSeries &first = *out->series.first();
    out->xy = scatter;
    out->points = out->xy ? int(first.xValues.size()) : int(std::max(first.values.size(), qsizetype(first.categories.size())));
    if (out->points < 1 || out->points > kMostChartCategories) return false;
    out->numericWords = !out->xy && first.categoryRefNumeric && first.categoryNumbers.size() == out->points;
    int columns = 1;
    for (int i = 0; i < out->series.size(); ++i) {
        const ChartSeries *s = out->series[i];
        if (!s->xRef.isEmpty() || !s->valueRef.isEmpty() || !s->categoryRef.isEmpty() || !s->nameRef.isEmpty() || !s->sizeRef.isEmpty()) return false;
        if (s->values.size() != out->points || !finite(s->values, true)) return false;
        if (out->xy) {
            if (s->xValues != first.xValues || !finite(s->xValues, false)) return false;
            if (out->sized[i] && (s->sizes.size() != out->points || !finite(s->sizes, true))) return false;
        } else {
            if (s->categories != first.categories) return false;
            if (s->categories.size() != out->points && !s->categories.isEmpty()) return false;
            if (out->numericWords && (!s->categoryRefNumeric || s->categoryNumbers != first.categoryNumbers)) return false;
            if (!out->numericWords && s->categoryRefNumeric) return false;
        }
        columns += out->sized[i] ? 2 : 1;
    }
    return columns <= 2 * kMostChartSeries + 1;
}

QString clean(const QString &text) { return cleanChartText(text); }


bool build(Chart &chart, bool point, QByteArray *workbook)
{
    Layout lay;
    if (!layoutOf(chart, &lay)) return false;
    const int n = lay.points;
    SaveChanges changes;
    SheetChanges &sheet = changes.sheets[0];
    auto text = [&](quint32 row, quint32 col, const QString &t) {
        if (t.isEmpty()) return;
        SavedCell c;
        c.row = row;
        c.col = quint16(col);
        c.value.kind = SavedValue::Kind::Text;
        c.value.text = t;
        sheet.cells.push_back(c);
    };
    auto number = [&](quint32 row, quint32 col, double v) {
        if (std::isnan(v)) return;
        SavedCell c;
        c.row = row;
        c.col = quint16(col);
        c.value.kind = SavedValue::Kind::Number;
        c.value.number = v;
        sheet.cells.push_back(c);
    };
    // (the first column's header is a space, as the cell above the words is in a workbook another program makes: a table's header cells are never empty)
    QStringList headers{QStringLiteral(" ")};
    text(0, 0, headers.first());
    const ChartSeries &first = *lay.series.first();
    for (int r = 0; r < n; ++r) {
        if (lay.xy) number(quint32(r) + 1, 0, first.xValues[r]);
        else if (lay.numericWords) number(quint32(r) + 1, 0, first.categoryNumbers[r]);
        else if (r < first.categories.size()) text(quint32(r) + 1, 0, clean(first.categories[r]));
    }
    const bool words = lay.xy || lay.numericWords || !first.categories.isEmpty();
    quint32 col = 1;
    bool tableOk = true;
    QSet<QString> seen{headers.first().toLower()};
    for (int si = 0; si < lay.series.size(); ++si) {
        ChartSeries *s = lay.series[si];
        const QString name = clean(s->name);
        auto head = [&](quint32 c, const QString &t) {
            text(0, c, t);
            headers << t;
            if (t.trimmed().isEmpty() || t.contains(QLatin1Char('\n')) || t.contains(QLatin1Char('\r')) || seen.contains(t.toLower())) tableOk = false;
            seen.insert(t.toLower());
        };
        head(col, name);
        for (int r = 0; r < n; ++r) number(quint32(r) + 1, col, s->values[r]);
        if (point) {
            s->nameRef = name.isEmpty() ? QString() : absOne(col, 0);
            s->valueRef = absBlock(col, 1, quint32(n));
            if (lay.xy) s->xRef = absBlock(0, 1, quint32(n));
            else if (words) s->categoryRef = absBlock(0, 1, quint32(n));
        }
        ++col;
        if (lay.sized[si]) {
            head(col, name.isEmpty() ? QCoreApplication::translate("jp::ChartBook", "Size") : QCoreApplication::translate("jp::ChartBook", "%1 size").arg(name));
            for (int r = 0; r < n; ++r) number(quint32(r) + 1, col, s->sizes[r]);
            if (point) s->sizeRef = absBlock(col, 1, quint32(n));
            ++col;
        }
    }
    // The blank package, and the cells put in it.
    Package package;
    if (!package.readLazy(blankWorkbookBytes())) return false;
    Workbook book;
    Limits limits;
    if (!book.open(package, nullptr, limits)) return false;
    changes.activeTab = book.info().activeTab;
    changes.sharedStringsBefore = book.sharedStringsInFile();
    changes.cellFormatsBefore = book.cellFormatsInFile();
    if (tableOk) {
        const QString last = columnName(col - 1) + QString::number(n + 1);
        QString xml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Table1\" displayName=\"Table1\" ref=\"A1:%1\" totalsRowShown=\"0\"><tableColumns count=\"%2\">").arg(last).arg(headers.size());
        for (int i = 0; i < headers.size(); ++i) {
            QString h = headers[i];
            h.replace(QLatin1Char('&'), QStringLiteral("&amp;")).replace(QLatin1Char('<'), QStringLiteral("&lt;")).replace(QLatin1Char('>'), QStringLiteral("&gt;")).replace(QLatin1Char('"'), QStringLiteral("&quot;"));
            xml += QStringLiteral("<tableColumn id=\"%1\" name=\"%2\"/>").arg(i + 1).arg(h);
        }
        xml += QStringLiteral("</tableColumns><tableStyleInfo showFirstColumn=\"0\" showLastColumn=\"0\" showRowStripes=\"1\" showColumnStripes=\"0\"/></table>");
        changes.addedTables.push_back({0, QStringLiteral("/xl/tables/table1.xml"), xml.toUtf8()});
    }
    QByteArray saved;
    if (!saveXlsx(book, changes, &saved, nullptr) || saved.isEmpty()) return false;
    g_made.fetch_add(1);
    if (workbook) *workbook = saved;
    return true;
}
} // namespace

QString chartBookRelationshipId() { return QStringLiteral("rId1"); }

bool chartMakeBook(Chart &chart, QByteArray *workbook)
{
    Chart work = chart;
    if (!build(work, true, workbook)) return false;
    work.externalDataId = chartBookRelationshipId();
    work.externalAutoUpdate = false;
    chart = work;
    return true;
}

Chart chartWithoutBook(const Chart &chart)
{
    Chart out = chart;
    out.externalDataId.clear();
    for (ChartPlot &p : out.plots)
        for (ChartSeries &s : p.series) s.nameRef = s.categoryRef = s.valueRef = s.xRef = s.sizeRef = QString();
    return out;
}

static bool keepsOwnBook(const Chart &chart, const QByteArray &workbook);

namespace {
std::mutex g_askedLock;
QVector<QPair<QByteArray, bool>> g_asked;   // the last pairs (the digest of the part and of the workbook) and what was found
constexpr int kAskedKept = 32;
} // namespace

void chartNoteOwnBook(const QByteArray &part, const QByteArray &workbook)
{
    const QByteArray key = QCryptographicHash::hash(part, QCryptographicHash::Sha1) + QCryptographicHash::hash(workbook, QCryptographicHash::Sha1);
    std::lock_guard<std::mutex> lock(g_askedLock);
    if (g_asked.size() >= kAskedKept) g_asked.removeFirst();
    g_asked.append({key, true});
}

bool chartKeepsOwnBook(const Chart &chart, const QByteArray &part, const QByteArray &workbook)
{
    if (chart.externalDataId != chartBookRelationshipId() || workbook.isEmpty()) return false;
    const QByteArray key = QCryptographicHash::hash(part, QCryptographicHash::Sha1) + QCryptographicHash::hash(workbook, QCryptographicHash::Sha1);
    {
        std::lock_guard<std::mutex> lock(g_askedLock);
        for (const auto &a : std::as_const(g_asked))
            if (a.first == key) return a.second;
    }
    const bool own = keepsOwnBook(chart, workbook);
    std::lock_guard<std::mutex> lock(g_askedLock);
    if (g_asked.size() >= kAskedKept) g_asked.removeFirst();
    g_asked.append({key, own});
    return own;
}

static bool keepsOwnBook(const Chart &chart, const QByteArray &workbook)
{
    Chart plain = chartWithoutBook(chart);
    Chart pointed = plain;
    QByteArray again;
    // (the same references, then the same bytes)
    if (!build(pointed, true, &again) || again != workbook) return false;
    for (int p = 0; p < plain.plots.size(); ++p)
        for (int s = 0; s < plain.plots[p].series.size(); ++s) {
            const ChartSeries &a = chart.plots[p].series[s], &b = pointed.plots[p].series[s];
            if (a.nameRef != b.nameRef || a.categoryRef != b.categoryRef || a.valueRef != b.valueRef || a.xRef != b.xRef || a.sizeRef != b.sizeRef) return false;
        }
    return true;
}

qint64 chartBooksMadeForTest() { return g_made.load(); }

} // namespace jp::office::sheet
