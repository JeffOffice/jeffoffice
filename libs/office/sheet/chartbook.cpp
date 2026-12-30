#include "sheet/chartbook.h"

#include "sheet/blankbook.h"
#include "sheet/cellref.h"
#include "sheet/chartops.h"
#include "sheet/sheetreader.h"
#include "sheet/xlsxsave.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QSet>

#include <QHash>
#include <QList>

#include <atomic>
#include <cmath>
#include <functional>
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

// (a blank number has no cell to point at that the grid could hold: the grid holds no blank, so a chart with one keeps its numbers itself)
bool finite(const QVector<double> &v)
{
    for (double d : v)
        if (!std::isfinite(d)) return false;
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
            out->sized << p.bubbles;
        }
    }
    // (a chart of one kind of plot: the numbers a plot does not draw, left from another kind, are not laid out)
    if (out->series.isEmpty() || out->series.size() > kMostChartSeries || (scatter && other)) return false;
    const ChartSeries &first = *out->series.first();
    out->xy = scatter;
    out->points = out->xy ? int(first.xValues.size()) : int(std::max(first.values.size(), qsizetype(first.categories.size())));
    if (out->points < 1 || out->points > kMostChartCategories) return false;
    out->numericWords = !out->xy && first.categoryRefNumeric && first.categoryNumbers.size() == out->points && finite(first.categoryNumbers);
    int columns = 1;
    for (int i = 0; i < out->series.size(); ++i) {
        ChartSeries *s = out->series[i];
        if (!s->xRef.isEmpty() || !s->valueRef.isEmpty() || !s->categoryRef.isEmpty() || !s->nameRef.isEmpty() || !s->sizeRef.isEmpty()) return false;
        if (s->values.size() != out->points || !finite(s->values)) return false;
        if (out->xy) {
            if (s->xValues != first.xValues || !finite(s->xValues)) return false;
            // (a bubble series that has no sizes has bubbles of one size: its file says so, a list of 1s, and that is what is laid out)
            if (out->sized[i] && s->sizes.isEmpty()) s->sizes = QVector<double>(out->points, 1.0);
            if (out->sized[i] && (s->sizes.size() != out->points || !finite(s->sizes))) return false;
        } else {
            if (s->categories != first.categories) return false;
            if (s->categories.size() != out->points && !s->categories.isEmpty()) return false;
            // (the numbers of the words a series kept from another kind of chart, or from a file, that this chart does not plot are not laid out: its words are its words)
            if (out->numericWords && (!s->categoryRefNumeric || s->categoryNumbers != first.categoryNumbers || !finite(s->categoryNumbers))) return false;
        }
        columns += out->sized[i] ? 2 : 1;
    }
    return columns <= 2 * kMostChartSeries + 1;
}

// Words as a cell and the chart's cache both hold them (so a reader of either finds the same): no character XML refuses, none of the controls (a line break is a space), at most what the chart reader keeps of a
// label (kChartMaxLabel).
QString clean(const QString &text) { return cleanChartText(text, kChartMaxLabel); }

// The words a series' name has when it is given none (as the chart reader gives them), so that the chart is the same after it is saved and opened.
QString defaultName(int index) { return QCoreApplication::translate("Chart", "Series%1").arg(index + 1); }

// `sizeHeader` gives the text a file has over the column of a bubble series' sizes (a header in the person's language: it is not one the chart says); none, or an empty answer, takes the usual.
using HeaderOf = std::function<QString(quint32 col)>;

bool build(Chart &chart, bool point, QByteArray *workbook, const HeaderOf &sizeHeader = HeaderOf())
{
    Layout lay;
    if (!layoutOf(chart, &lay)) return false;
    const int n = lay.points;
    SaveChanges changes;
    SheetChanges &sheet = changes.sheets[0];
    // (a date axis's words are numbers in a date's format: that format is the first one the styles add)
    const bool dated = lay.numericWords && !lay.series.first()->categoryFormat.isEmpty() && lay.series.first()->categoryFormat != QLatin1String("General");
    auto text = [&](quint32 row, quint32 col, const QString &t) {
        if (t.isEmpty()) return;
        SavedCell c;
        c.row = row;
        c.col = quint16(col);
        c.value.kind = SavedValue::Kind::Text;
        c.value.text = t;
        sheet.cells.push_back(c);
    };
    auto number = [&](quint32 row, quint32 col, double v, quint32 style = 0) {
        SavedCell c;
        c.row = row;
        c.col = quint16(col);
        c.style = style;
        c.value.kind = SavedValue::Kind::Number;
        c.value.number = v;
        sheet.cells.push_back(c);
    };
    // The blank package, and what it holds, so that the cell formats added to it are numbered from its end.
    Package package;
    BlankDefaults defaults;
    defaults.date1904 = chart.dateSystem == jp::calc::DateSystem::Date1904;   // (its cells show the dates the chart does)
    if (!package.readLazy(blankWorkbookBytes(defaults))) return false;
    Workbook book;
    Limits limits;
    if (!book.open(package, nullptr, limits)) return false;
    changes.activeTab = book.info().activeTab;
    changes.sharedStringsBefore = book.sharedStringsInFile();
    changes.cellFormatsBefore = book.cellFormatsInFile();
    const quint32 dateStyle = quint32(changes.cellFormatsBefore);
    if (dated) {
        // (the plain short date is the built-in format 14, as a workbook another program makes has it; any other format is added to the workbook)
        const bool shortDate = lay.series.first()->categoryFormat.compare(QLatin1String("m/d/yyyy"), Qt::CaseInsensitive) == 0;
        if (!shortDate) changes.newNumberFormats.push_back({164, lay.series.first()->categoryFormat});
        SaveChanges::CellFormatAdded format;
        format.base = 0;
        format.numFmtId = shortDate ? 14 : 164;
        changes.newCellFormats.push_back(format);
    }
    // (the first column's header is a space, as the cell above the words is in a workbook another program makes: a table's header cells are never empty)
    QStringList headers{QStringLiteral(" ")};
    text(0, 0, headers.first());
    ChartSeries &first = *lay.series.first();
    // The words go in the cells as the cache has them, and both are the same words: the chart is changed to say them (a reader of the cells and of the chart then agree).
    if (!lay.xy && !lay.numericWords) {
        for (ChartSeries *s : std::as_const(lay.series)) {
            for (QString &c : s->categories) c = clean(c);
            s->categoryRefNumeric = false;
            s->categoryNumbers.clear();
        }
    }
    for (int r = 0; r < n; ++r) {
        if (lay.xy) number(quint32(r) + 1, 0, first.xValues[r]);
        else if (lay.numericWords) number(quint32(r) + 1, 0, first.categoryNumbers[r], dated ? dateStyle : 0);
        else if (r < first.categories.size()) text(quint32(r) + 1, 0, first.categories[r]);
    }
    const bool words = lay.xy || lay.numericWords || !first.categories.isEmpty();
    quint32 col = 1;
    bool tableOk = true;
    QSet<QString> seen{headers.first().toLower()};
    for (int si = 0; si < lay.series.size(); ++si) {
        ChartSeries *s = lay.series[si];
        QString name = clean(s->name);
        if (name.isEmpty()) name = defaultName(si);
        s->name = name;
        auto head = [&](quint32 c, const QString &t) {
            text(0, c, t);
            headers << t;
            if (t.trimmed().isEmpty() || t.contains(QLatin1Char('\n')) || t.contains(QLatin1Char('\r')) || seen.contains(t.toLower())) tableOk = false;
            seen.insert(t.toLower());
        };
        head(col, name);
        for (int r = 0; r < n; ++r) number(quint32(r) + 1, col, s->values[r]);
        if (point) {
            s->nameRef = absOne(col, 0);
            s->valueRef = absBlock(col, 1, quint32(n));
            if (lay.xy) s->xRef = absBlock(0, 1, quint32(n));
            else if (words) s->categoryRef = absBlock(0, 1, quint32(n));
        }
        ++col;
        if (lay.sized[si]) {
            const QString given = sizeHeader ? clean(sizeHeader(col)) : QString();
            head(col, given.isEmpty() ? clean(QCoreApplication::translate("jp::ChartBook", "%1 size").arg(name)) : given);
            for (int r = 0; r < n; ++r) number(quint32(r) + 1, col, s->sizes[r]);
            if (point) s->sizeRef = absBlock(col, 1, quint32(n));
            ++col;
        }
    }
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
QHash<QByteArray, bool> g_asked;   // what was found, by the digest of the part and of the workbook (their content, never the place a chart is)
QList<QByteArray> g_askedOrder;    // the same keys, oldest first
int g_askedMost = kMostChartBooksAsked;

void remember(const QByteArray &key, bool own)
{
    std::lock_guard<std::mutex> lock(g_askedLock);
    if (!g_asked.contains(key)) {
        while (!g_askedOrder.isEmpty() && g_askedOrder.size() >= g_askedMost) g_asked.remove(g_askedOrder.takeFirst());
        g_askedOrder.append(key);
    }
    g_asked.insert(key, own);
}

QByteArray keyOf(const QByteArray &part, const QByteArray &workbook)
{
    return QCryptographicHash::hash(part, QCryptographicHash::Sha1) + QCryptographicHash::hash(workbook, QCryptographicHash::Sha1);
}

// The cells over a bubble series' sizes in a workbook a file has: read once, when the layout asks for one (a workbook that has none of these is never opened).
class TheirHeaders {
public:
    explicit TheirHeaders(const QByteArray &bytes) : m_bytes(bytes) {}
    QString at(quint32 col)
    {
        if (!m_tried) {
            m_tried = true;
            Limits limits;
            limits.fileBytes = kMostOwnBookBytes;
            limits.cellsPerSheet = 100000;
            limits.sheetBytes = kMostOwnBookInflated;
            limits.sheets = 8;
            m_ok = m_package.readLazy(m_bytes, nullptr, kMostOwnBookInflated) && m_book.open(m_package, nullptr, limits) && m_book.readSheet(0, &m_sheet) && m_sheet.error.isEmpty();
        }
        if (!m_ok) return QString();
        const std::optional<Cell> cell = m_sheet.cells.find(0, col);
        if (!cell || cell->hasFormula() || (cell->type != CellType::SharedString && cell->type != CellType::InlineString)) return QString();
        return m_sheet.text(*cell, m_book.sharedStrings());
    }

private:
    QByteArray m_bytes;
    bool m_tried = false, m_ok = false;
    Package m_package;
    Workbook m_book;
    Sheet m_sheet;
};

// Whether two workbook packages are the same by their content: the same parts (by name), each of the same type and links and, inflated, the same bytes. The way they were compressed, the order of
// their entries, and the file's own bytes are of no account (another system's compression library, or another program's repacking, gives other ones). The file is bounded: past kMostOwnBookBytes, or
// past kMostOwnBookInflated once inflated (as the ZIP directory says, before anything is inflated), it is not ours.
bool sameWorkbook(const QByteArray &ours, const QByteArray &theirs)
{
    if (theirs.size() > kMostOwnBookBytes) return false;
    Package a, b;
    if (!a.read(ours, nullptr, kMostOwnBookInflated) || !b.read(theirs, nullptr, kMostOwnBookInflated)) return false;
    const QStringList names = a.partNames();
    if (names != b.partNames()) return false;
    auto same = [](const QVector<Relationship> &x, const QVector<Relationship> &y) {
        if (x.size() != y.size()) return false;
        for (int i = 0; i < x.size(); ++i)
            if (x[i].id != y[i].id || x[i].type != y[i].type || x[i].target != y[i].target || x[i].external != y[i].external) return false;
        return true;
    };
    if (!same(a.relationships(QStringLiteral("/")), b.relationships(QStringLiteral("/")))) return false;
    for (const QString &name : names)
        if (a.contentType(name) != b.contentType(name) || !same(a.relationships(name), b.relationships(name)) || a.part(name) != b.part(name)) return false;
    return true;
}
} // namespace

void chartNoteOwnBook(const QByteArray &part, const QByteArray &workbook) { remember(keyOf(part, workbook), true); }

void setChartBookAnswersKeptForTest(int most)
{
    std::lock_guard<std::mutex> lock(g_askedLock);
    g_askedMost = most > 0 ? most : kMostChartBooksAsked;
    g_asked.clear();
    g_askedOrder.clear();
}

bool chartKeepsOwnBook(const Chart &chart, const QByteArray &part, const QByteArray &workbook)
{
    if (chart.externalDataId != chartBookRelationshipId() || workbook.isEmpty() || workbook.size() > kMostOwnBookBytes) return false;
    const QByteArray key = keyOf(part, workbook);
    {
        std::lock_guard<std::mutex> lock(g_askedLock);
        if (const auto it = g_asked.constFind(key); it != g_asked.cend()) return *it;
    }
    const bool own = keepsOwnBook(chart, workbook);
    remember(key, own);
    return own;
}

static bool keepsOwnBook(const Chart &chart, const QByteArray &workbook)
{
    Chart plain = chartWithoutBook(chart);
    Chart pointed = plain;
    QByteArray again;
    TheirHeaders theirs(workbook);
    // (the same references, then the same content)
    if (!build(pointed, true, &again, [&](quint32 col) { return theirs.at(col); }) || !sameWorkbook(again, workbook)) return false;
    for (int p = 0; p < plain.plots.size(); ++p)
        for (int s = 0; s < plain.plots[p].series.size(); ++s) {
            const ChartSeries &a = chart.plots[p].series[s], &b = pointed.plots[p].series[s];
            if (a.nameRef != b.nameRef || a.categoryRef != b.categoryRef || a.valueRef != b.valueRef || a.xRef != b.xRef || a.sizeRef != b.sizeRef) return false;
        }
    return true;
}

qint64 chartBooksMadeForTest() { return g_made.load(); }

} // namespace jp::office::sheet
