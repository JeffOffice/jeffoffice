#include "sheet/chartembed.h"

#include "sheet/cellref.h"
#include "sheet/chartdata.h"
#include "sheet/chartedit.h"
#include "sheet/chartmake.h"
#include "sheet/xlsxsave.h"
#include "calc/numfmt.h"
#include "office/package.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QVector>
#include <QSet>

#include <cmath>
#include <memory>

namespace jp::office::sheet {

namespace {

// "Sheet1!$B$2:$B$13" or "'My Sheet'!$B$2": the sheet and the block; false for anything else (no sheet, a list of blocks, a name, a whole column).
bool splitRef(const QString &ref, QString *sheet, CellRange *range)
{
    QString text = ref.trimmed();
    if (text.startsWith(QLatin1Char('('))) return false;
    int bang = -1;
    if (text.startsWith(QLatin1Char('\''))) {
        QString name;
        int i = 1;
        for (; i < text.size(); ++i) {
            if (text[i] == QLatin1Char('\'')) {
                if (i + 1 < text.size() && text[i + 1] == QLatin1Char('\'')) {
                    name += QLatin1Char('\'');
                    ++i;
                    continue;
                }
                break;
            }
            name += text[i];
        }
        if (i + 1 >= text.size() || text[i + 1] != QLatin1Char('!')) return false;
        *sheet = name;
        bang = i + 1;
    } else {
        bang = text.indexOf(QLatin1Char('!'));
        if (bang <= 0) return false;
        *sheet = text.left(bang);
    }
    const QString block = text.mid(bang + 1);
    if (block.contains(QLatin1Char(',')) || block.contains(QLatin1Char('!'))) return false;
    return parseRangeRef(block, range) && range->valid;
}

// One column or one row of cells (or one cell) on a sheet.
struct Line {
    QString sheet;
    CellRange range;
    bool set = false;
    qint64 count() const { return range.cellCount(); }
    bool column() const { return range.col1 == range.col2; }   // (one cell is a column)
    QPair<quint32, quint32> at(qint64 i, bool down) const { return down ? QPair<quint32, quint32>(range.row1 + quint32(i), range.col1) : QPair<quint32, quint32>(range.row1, range.col1 + quint32(i)); }
    bool operator==(const Line &o) const { return sheet.compare(o.sheet, Qt::CaseInsensitive) == 0 && range == o.range; }
};

// The workbook, opened for reading and for saving.
struct Opened {
    Package package;
    Workbook book;
    Sheet sheet;
    int index = -1;
};

QString unreadable() { return QCoreApplication::translate("jp::ChartData", "The workbook kept with this chart can't be read, so its numbers can't be changed here."); }
QString notFollowed() { return QCoreApplication::translate("jp::ChartData", "This chart reads cells of the workbook kept with it that can't be followed (another sheet or file, a block that is not one column or one row, or cells past the sheet's), so its numbers can't be changed here."); }
QString notPlain() { return QCoreApplication::translate("jp::ChartData", "Some cells of the workbook kept with this chart hold a formula, a date, a formatted number used as a name, or something that is not a number or words, so its numbers can't be changed here."); }
QString tooLarge() { return QCoreApplication::translate("jp::ChartData", "The workbook kept with this chart is too large to edit here, so its numbers can't be changed here."); }
QString tooBig() { return QCoreApplication::translate("jp::ChartData", "Some numbers of this chart are larger than 1,000,000,000,000,000, so its numbers can't be changed here."); }
QString tooMany() { return QCoreApplication::translate("jp::ChartData", "This chart has more than %1 series or %2 points, so its numbers can't be changed here.").arg(kMostChartSeries).arg(kMostChartCategories); }

thread_local qint64 g_opened = 0;

// Opens the workbook with the limits of a chart's workbook: its file, what it comes to inflated, and the cells of a sheet (see chartembed.h).
bool openWorkbook(const QByteArray &bytes, const QString &sheetName, Opened *o, QString *problem)
{
    if (bytes.isEmpty()) {
        *problem = QCoreApplication::translate("jp::ChartData", "The numbers of this chart are in a workbook that is kept with it, so they can't be changed here.");
        return false;
    }
    if (bytes.size() > kMostEmbeddedWorkbookBytes) {
        *problem = tooLarge();
        return false;
    }
    ++g_opened;
    if (!o->package.readLazy(bytes, nullptr, kMostEmbeddedInflatedBytes)) {
        // (one that opens with the usual allowance is only too large)
        Package probe;
        *problem = probe.readLazy(bytes) ? tooLarge() : unreadable();
        return false;
    }
    Limits limits;
    limits.fileBytes = kMostEmbeddedWorkbookBytes;
    limits.cellsPerSheet = kMostEmbeddedSheetCells;
    limits.sheetBytes = kMostEmbeddedInflatedBytes;
    limits.sheets = 64;
    if (!o->book.open(o->package, nullptr, limits)) {
        *problem = unreadable();
        return false;
    }
    const QVector<SheetEntry> &sheets = o->book.info().sheets;
    for (int i = 0; i < sheets.size(); ++i)
        if (!sheets[i].deleted && sheets[i].kind == SheetKind::Worksheet && sheets[i].name.compare(sheetName, Qt::CaseInsensitive) == 0) o->index = i;
    if (o->index < 0) {
        *problem = notFollowed();
        return false;
    }
    if (!o->book.readSheet(o->index, &o->sheet) || !o->sheet.error.isEmpty() || o->sheet.partial) {
        // (past a limit of the reader, or damaged)
        const QString &why = o->sheet.error;
        *problem = why == QCoreApplication::translate("Sheet", "The sheet has more cells than any real file has.") || why == QCoreApplication::translate("Sheet", "The sheet would take more memory to hold than any real file's does.") ? tooLarge() : unreadable();
        return false;
    }
    return true;
}

// What the references of the chart say, checked.
struct Plan {
    QVector<ChartSeries *> series;
    // The lists the grid shows, in order: for each series its numbers, and after them a bubble chart's sizes (a list of sizes has no name cell: its words are "... size").
    struct List {
        int series = 0;
        bool sizes = false;
        Line values, name;         // a name that is not a cell: not `set`
    };
    QVector<List> lists;
    Line categories;               // shared by every series (not `set`: the words are the chart's own); a scatter's or bubble chart's x numbers
    QString sheet;
    bool down = true;              // the points run down a column (else along a row)
    bool xy = false;               // the first column is x numbers (a scatter's or bubble chart's)
    int points = 0;
};

QVector<ChartSeries *> allSeries(Chart &chart)
{
    QVector<ChartSeries *> out;
    for (ChartPlot &p : chart.plots)
        for (ChartSeries &s : p.series) out << &s;
    return out;
}

// The plan, or a reason it can't be had.
QString plan(Chart &chart, Plan *out)
{
    out->series = allSeries(chart);
    if (out->series.isEmpty()) return QCoreApplication::translate("jp::ChartData", "This chart has no series.");
    if (out->series.size() > kMostChartSeries) return tooMany();
    // (a scatter's and a bubble chart's series read x numbers and their y numbers, a bubble chart's also sizes; the others read words and numbers; never a mixture)
    bool scatter = false, other = false, bubbles = false;
    for (const ChartPlot &p : std::as_const(chart.plots)) {
        if (p.series.isEmpty()) continue;
        if (p.type == ChartType::Scatter) {
            scatter = true;
            bubbles = bubbles || p.bubbles;
        } else {
            other = true;
        }
    }
    if (scatter && other) return notFollowed();
    out->xy = scatter;
    bool first = true;
    for (int si = 0; si < out->series.size(); ++si) {
        ChartSeries *s = out->series[si];
        const QString &catRef = out->xy ? s->xRef : s->categoryRef;
        if ((out->xy && !s->categoryRef.isEmpty()) || (!out->xy && !s->xRef.isEmpty()) || s->sizeRef.isEmpty() == bubbles || s->valueRef.isEmpty()) return notFollowed();
        Line v;
        if (!splitRef(s->valueRef, &v.sheet, &v.range)) return notFollowed();
        v.set = true;
        if (v.range.row1 != v.range.row2 && v.range.col1 != v.range.col2) return notFollowed();
        if (first) {
            out->sheet = v.sheet;
            out->down = v.column();
            out->points = int(std::min<qint64>(v.count(), kMostChartCategories + 1));
            if (v.count() > kMostChartCategories) return tooMany();
        }
        // (one point reads as a column or a row: it takes the direction of the rest)
        if (v.sheet.compare(out->sheet, Qt::CaseInsensitive) != 0 || v.count() != out->points || (v.count() > 1 && v.column() != out->down)) return notFollowed();
        Plan::List list;
        list.series = si;
        list.values = v;
        Line n;
        if (!s->nameRef.isEmpty()) {
            if (!splitRef(s->nameRef, &n.sheet, &n.range) || n.count() != 1 || n.sheet.compare(out->sheet, Qt::CaseInsensitive) != 0) return notFollowed();
            n.set = true;
        }
        list.name = n;
        out->lists << list;
        if (bubbles) {
            Plan::List sizes;
            sizes.series = si;
            sizes.sizes = true;
            if (!splitRef(s->sizeRef, &sizes.values.sheet, &sizes.values.range) || sizes.values.sheet.compare(out->sheet, Qt::CaseInsensitive) != 0 || sizes.values.count() != out->points
                || (sizes.values.count() > 1 && sizes.values.column() != out->down) || (sizes.values.range.row1 != sizes.values.range.row2 && sizes.values.range.col1 != sizes.values.range.col2))
                return notFollowed();
            sizes.values.set = true;
            out->lists << sizes;
        }
        Line c;
        if (!catRef.isEmpty()) {
            if (!splitRef(catRef, &c.sheet, &c.range) || c.sheet.compare(out->sheet, Qt::CaseInsensitive) != 0 || c.count() != out->points || (c.count() > 1 && c.column() != out->down)) return notFollowed();
            c.set = true;
        }
        if (out->xy && !c.set) return notFollowed();
        if (first) out->categories = c;
        else if (c.set != out->categories.set || (c.set && !(c == out->categories))) return notFollowed();
        first = false;
    }
    // A cell is read for one thing only (a change to it would change two).
    QSet<quint64> cells;
    auto key = [](quint32 row, quint32 col) { return (quint64(row) << 20) | col; };
    for (const Plan::List &l : std::as_const(out->lists))
        for (qint64 i = 0; i < l.values.count(); ++i) {
            const auto [row, col] = l.values.at(i, out->down);
            if (cells.contains(key(row, col))) return notFollowed();
            cells.insert(key(row, col));
        }
    if (out->categories.set)
        for (qint64 i = 0; i < out->categories.count(); ++i) {
            const auto [row, col] = out->categories.at(i, out->down);
            if (cells.contains(key(row, col))) return notFollowed();
            cells.insert(key(row, col));
        }
    QSet<quint64> named;
    for (const Plan::List &l : std::as_const(out->lists)) {
        if (!l.name.set) continue;
        const quint64 k = key(l.name.range.row1, l.name.range.col1);
        if (cells.contains(k) || named.contains(k)) return notFollowed();
        named.insert(k);
    }
    return QString();
}

// Whether the cell's number format shows it as a date or time (a number in a date's format is not a plain number: the chart shows it as a date, which this can't type), and whether it is
// General (a number as a name or a word is shown and typed as it is only then).
calc::FormatKind formatKindOf(const Opened &o, const Cell &cell) { return calc::NumberFormat(o.book.styles().formatCode(cell.style)).kind(); }

// A cell's words (empty for a cell that is not there or holds nothing); false for one that holds more than words or a plain number (a formula, a date, a number with a format of its own,
// an error, a true or false).
bool cellText(const Opened &o, quint32 row, quint32 col, QString *text, bool *number)
{
    *text = QString();
    *number = false;
    const std::optional<Cell> cell = o.sheet.cells.find(row, col);
    if (!cell) return true;
    if (cell->hasFormula()) return false;
    switch (cell->type) {
    case CellType::Empty: return true;
    case CellType::SharedString:
    case CellType::InlineString:
        *text = o.sheet.text(*cell, o.book.sharedStrings());
        return true;
    case CellType::Number:
        if (!std::isfinite(cell->number) || formatKindOf(o, *cell) != calc::FormatKind::General) return false;
        *text = chartNumberText(cell->number);
        *number = true;
        return true;
    default: return false;
    }
}

// A number of the series: a number cell that is not a date (any other number format is fine: the chart stores the number, and its format code stays).
bool cellNumber(const Opened &o, quint32 row, quint32 col, double *value)
{
    const std::optional<Cell> cell = o.sheet.cells.find(row, col);
    if (!cell || cell->hasFormula() || cell->type != CellType::Number || !std::isfinite(cell->number) || formatKindOf(o, *cell) == calc::FormatKind::Date) return false;
    *value = cell->number;
    return true;
}

// The grid the cells make, and which of its words are numbers in their cells.
struct Grid {
    ChartData data;
    QVector<bool> categoryNumber, nameNumber;
};

QString gridOf(const Plan &p, const Opened &o, Grid *grid)
{
    Grid out;
    ChartData &data = out.data;
    const quint32 rows = o.sheet.extentRows, cols = o.sheet.extentCols;
    auto inside = [&](const Line &l) { return l.range.row2 < rows && l.range.col2 < cols; };
    if (p.categories.set) {
        if (!inside(p.categories)) return notFollowed();
        for (qint64 i = 0; i < p.categories.count(); ++i) {
            const auto [row, col] = p.categories.at(i, p.down);
            QString text;
            bool number = false;
            if (!cellText(o, row, col, &text, &number) || (p.xy && !number)) return notPlain();
            out.categoryNumber << number;
            data.categories << text;
        }
    } else {
        data.categories = p.series.first()->categories;
        if (data.categories.size() > p.points) return notFollowed();
        while (data.categories.size() < p.points) data.categories << QString();
        out.categoryNumber.fill(false, data.categories.size());
    }
    QString lastName;
    for (const Plan::List &l : p.lists) {
        if (!inside(l.values)) return notFollowed();
        QVector<double> values;
        for (qint64 i = 0; i < l.values.count(); ++i) {
            const auto [row, col] = l.values.at(i, p.down);
            double v = 0;
            if (!cellNumber(o, row, col, &v)) return notPlain();
            if (std::abs(v) > 1e15) return tooBig();
            values << v;
        }
        data.values << values;
        if (l.sizes) {
            // (a list of sizes is named for its series, as the grid names it)
            data.seriesNames << QCoreApplication::translate("jp::write::Pictures", "%1 size").arg(lastName);
            out.nameNumber << false;
        } else if (l.name.set) {
            if (!inside(l.name)) return notFollowed();
            QString text;
            bool number = false;
            if (!cellText(o, l.name.range.row1, l.name.range.col1, &text, &number)) return notPlain();
            data.seriesNames << text;
            out.nameNumber << number;
            lastName = text;
        } else {
            lastName = p.series[l.series]->name;
            data.seriesNames << lastName;
            out.nameNumber << false;
        }
    }
    if (const QString why = chartDataRefusal(data); !why.isEmpty()) return why;
    *grid = out;
    return QString();
}

// What a chart's workbook was said to hold, by the workbook (its digest) and what the chart reads: asked again and again (each refresh of the window's commands), the workbook is opened once.
struct Said {
    QByteArray digest;
    QString signature;
    QString problem;
    ChartData data;
};
thread_local QVector<Said> g_said;

// The digest of a workbook's bytes: found again by the buffer itself (the same bytes, shared) so that asking again costs no pass over them.
struct Digested {
    QByteArray bytes, digest;
};
// (it holds the buffers it knows, so a closed document's workbook stays in memory while it is here: at most 8 of them and 32 MB in all, oldest out first)
thread_local QVector<Digested> g_digested;
constexpr qint64 kMostDigestedBytes = 32 * 1024 * 1024;

QByteArray digestOf(const QByteArray &book)
{
    for (const Digested &d : std::as_const(g_digested))
        if (!d.bytes.isNull() && d.bytes.constData() == book.constData() && d.bytes.size() == book.size()) return d.digest;
    Digested made{book, QCryptographicHash::hash(book, QCryptographicHash::Sha1)};
    qint64 held = book.size();
    for (const Digested &d : std::as_const(g_digested)) held += d.bytes.size();
    while (!g_digested.isEmpty() && (g_digested.size() >= 8 || held > kMostDigestedBytes)) {
        held -= g_digested.first().bytes.size();
        g_digested.removeFirst();
    }
    if (book.size() <= kMostDigestedBytes) g_digested.append(made);
    return made.digest;
}

// What the grid depends on besides the workbook: where the chart reads, and the words it keeps itself.
QString signatureOf(Chart &chart)
{
    QString sig = chart.externalDataId;
    for (const ChartSeries *s : allSeries(chart)) sig += QLatin1Char('\x1f') + s->valueRef + QLatin1Char('\x1e') + s->nameRef + QLatin1Char('\x1e') + s->categoryRef + QLatin1Char('\x1e') + s->xRef + QLatin1Char('\x1e') + s->sizeRef + QLatin1Char('\x1e') + s->name + QLatin1Char('\x1e') + s->categories.join(QLatin1Char('\x1d'));
    return sig;
}

} // namespace

qint64 embeddedWorkbooksOpenedForTest() { return g_opened; }

QString embeddedChartProblem(const Chart &chart, const QByteArray &workbook, ChartData *data)
{
    Chart copy = chart;
    Plan p;
    if (const QString why = plan(copy, &p); !why.isEmpty()) return why;
    if (workbook.isEmpty()) return QCoreApplication::translate("jp::ChartData", "The numbers of this chart are in a workbook that is kept with it, so they can't be changed here.");
    const QByteArray digest = digestOf(workbook);
    const QString signature = signatureOf(copy);
    for (const Said &said : std::as_const(g_said))
        if (said.digest == digest && said.signature == signature) {
            if (said.problem.isEmpty() && data) *data = said.data;
            return said.problem;
        }
    Said made{digest, signature, QString(), ChartData()};
    auto o = std::make_unique<Opened>();
    Grid grid;
    if (openWorkbook(workbook, p.sheet, o.get(), &made.problem)) made.problem = gridOf(p, *o, &grid);
    made.data = grid.data;
    if (g_said.size() >= 16) g_said.clear();
    g_said.append(made);
    if (made.problem.isEmpty() && data) *data = made.data;
    return made.problem;
}

bool embeddedBookHasFormulas(const QByteArray &workbook)
{
    office::Package package;
    if (workbook.isEmpty() || !package.readLazy(workbook, nullptr, kMostEmbeddedInflatedBytes)) return false;
    for (const QString &name : package.partNames()) {
        if (!name.startsWith(QLatin1String("/xl/worksheets/"), Qt::CaseInsensitive) || !name.endsWith(QLatin1String(".xml"), Qt::CaseInsensitive)) continue;
        const QByteArray sheet = package.part(name);
        if (sheet.contains("<f>") || sheet.contains("<f ") || sheet.contains("<f/>")) return true;
    }
    return false;
}

QString embeddedChartSheetProblem(const Chart &chart)
{
    if (chart.externalDataId.isEmpty()) return QCoreApplication::translate("jp::ChartData", "The numbers of this chart are in a workbook that is kept with it, so they can't be changed here.");
    if (!chart.pivotName.isEmpty()) return QCoreApplication::translate("jp::ChartData", "This chart follows a pivot table, so its numbers are the table's.");
    Chart copy = chart;
    Plan p;
    return plan(copy, &p);
}


namespace {

// The block a chart reads, laid out as a chart made here has it (see chartReadsBlock).
struct BlockLayout {
    bool down = true;
    quint32 r1 = 0, c1 = 0;   // the first number of the first list
    int points = 0;
    bool words = false;
    QPair<quint32, quint32> cell(int list, qint64 j) const { return down ? QPair<quint32, quint32>(r1 + quint32(j), c1 + quint32(list)) : QPair<quint32, quint32>(r1 + quint32(list), c1 + quint32(j)); }
    QPair<quint32, quint32> head(int list) const { return down ? QPair<quint32, quint32>(r1 - 1, c1 + quint32(list)) : QPair<quint32, quint32>(r1 + quint32(list), c1 - 1); }
    QPair<quint32, quint32> word(qint64 j) const { return down ? QPair<quint32, quint32>(r1 + quint32(j), c1 - 1) : QPair<quint32, quint32>(r1 - 1, c1 + quint32(j)); }
};

bool blockOf(const Plan &p, BlockLayout *b)
{
    if (p.lists.isEmpty()) return false;
    const Line &first = p.lists.first().values;
    b->down = p.down;
    b->r1 = first.range.row1;
    b->c1 = first.range.col1;
    b->points = p.points;
    b->words = p.categories.set;
    if ((b->down && b->r1 < 1) || (!b->down && b->c1 < 1)) return false;
    auto at = [](const Line &l, const QPair<quint32, quint32> &c) { return l.range.row1 == c.first && l.range.col1 == c.second; };
    for (int l = 0; l < p.lists.size(); ++l) {
        const Plan::List &list = p.lists[l];
        if (!at(list.values, b->cell(l, 0))) return false;
        if (list.sizes) {
            if (list.name.set) return false;
        } else if (!list.name.set || !at(list.name, b->head(l))) {
            return false;
        }
    }
    if (b->words) {
        if ((b->down && b->c1 < 1) || (!b->down && b->r1 < 1)) return false;
        if (!at(p.categories, b->word(0))) return false;
    }
    return true;
}

QString sheetPrefix(const QString &sheet)
{
    bool plain = !sheet.isEmpty() && !sheet.at(0).isDigit();
    for (const QChar c : sheet) plain = plain && (c.isLetterOrNumber() || c == QLatin1Char('_'));
    if (plain) return sheet + QLatin1Char('!');
    QString q = sheet;
    q.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QLatin1Char('\'') + q + QStringLiteral("'!");
}

QString absCellOf(const QPair<quint32, quint32> &c) { return QStringLiteral("$") + columnName(c.second) + QStringLiteral("$") + QString::number(qint64(c.first) + 1); }
QString blockRefOf(const QString &prefix, const QPair<quint32, quint32> &a, const QPair<quint32, quint32> &b) { return prefix + absCellOf(a) + QLatin1Char(':') + absCellOf(b); }

} // namespace

bool chartReadsBlock(const Chart &chart)
{
    if (chart.externalDataId.isEmpty() || !chart.pivotName.isEmpty()) return false;
    Chart copy = chart;
    Plan p;
    BlockLayout b;
    return plan(copy, &p).isEmpty() && blockOf(p, &b);
}

bool chartGrowToCells(Chart *chart, const ChartCells &cells)
{
    Plan p;
    BlockLayout b;
    if (!plan(*chart, &p).isEmpty() || !blockOf(p, &b)) return false;
    const int sheet = cells.sheetIndex(p.sheet);
    if (sheet < 0) return false;
    auto filled = [&](const QPair<quint32, quint32> &c) { return !cells.value(sheet, c.first, c.second).isEmpty(); };
    auto number = [&](const QPair<quint32, quint32> &c) { return cells.value(sheet, c.first, c.second).isNumber(); };
    bool noNewSeries = false;
    for (const ChartPlot &pl : std::as_const(chart->plots)) noNewSeries = noNewSeries || pl.bubbles || pl.stock || pl.type == ChartType::Pie || pl.type == ChartType::Doughnut;
    const int lists = int(p.lists.size());
    auto isSizes = [&](int l) { return p.lists[l].sizes; };
    int keep = lists;   // the lists kept
    int n = b.points;
    auto columnEmpty = [&](int l, int rows) {
        if (!isSizes(l) && filled(b.head(l))) return false;
        for (int j = 0; j < rows; ++j)
            if (filled(b.cell(l, j))) return false;
        return true;
    };
    auto rowFilled = [&](qint64 j, int lastList) {
        if (b.words && filled(b.word(j))) return true;
        for (int l = 0; l < lastList; ++l)
            if (filled(b.cell(l, j))) return true;
        return false;
    };
    // (a series whose column is empty at the edge goes, as does a point whose row is: never the last of either)
    if (!noNewSeries)
        while (keep > 1 && columnEmpty(keep - 1, n)) --keep;
    while (n > 1 && !rowFilled(n - 1, keep)) --n;
    while (n < kMostChartCategories && rowFilled(n, keep)) ++n;
    int added = 0;
    if (!noNewSeries)
        while (keep + added < kMostChartSeries) {
            const int l = keep + added;
            bool any = false;
            for (int j = 0; j < n && !any; ++j) any = number(b.cell(l, j));
            if (!filled(b.head(l)) || !any) break;
            ++added;
        }
    if (keep == lists && n == b.points && added == 0) return false;
    // the series that go
    QVector<ChartSeries *> gone;
    for (int l = keep; l < lists; ++l) gone << p.series[p.lists[l].series];
    for (ChartPlot &pl : chart->plots)
        for (int i = int(pl.series.size()) - 1; i >= 0; --i)
            if (gone.contains(&pl.series[i])) pl.series.removeAt(i);
    for (int i = int(chart->plots.size()) - 1; i >= 0 && chart->plots.size() > 1; --i)
        if (chart->plots[i].series.isEmpty()) chart->plots.removeAt(i);
    // the series that come, like the last
    const int total = keep + added;
    if (added > 0) {
        ChartPlot &last = chart->plots.last();
        const ChartSeries like = last.series.isEmpty() ? ChartSeries() : last.series.last();
        const bool wasOne = chart->plots.size() == 1 && keep == 1;
        for (int a = 0; a < added; ++a) {
            ChartSeries s = like;
            s.trendlines.clear();
            s.errorBars.clear();
            s.pointColors.clear();
            s.keptPoints.clear();
            s.pointLooks.clear();
            s.kept = ChartKept();
            s.labelCellsRef.clear();
            s.labelCellsText.clear();
            s.filtered = false;
            s.values.clear();
            s.name = QString();
            s.color = QColor();
            s.colorFromFile = false;
            last.series << s;
        }
        int k = 0;
        for (ChartPlot &pl : chart->plots)
            for (ChartSeries &s : pl.series) {
                if (++k > keep) {
                    s.color = chartStyleSeriesColor(*chart, k - 1, total);
                    s.colorFromFile = true;
                }
            }
        if (wasOne && !chart->legend.shown) chart->legend.shown = true;
    }
    // the references of every series, from the block's new size
    const QString prefix = sheetPrefix(p.sheet);
    const QVector<ChartSeries *> all = allSeries(*chart);
    const int count = noNewSeries ? lists : total;
    for (int l = 0; l < count; ++l) {
        ChartSeries *s = all[noNewSeries ? p.lists[l].series : l];
        if (noNewSeries && isSizes(l)) {
            s->sizeRef = blockRefOf(prefix, b.cell(l, 0), b.cell(l, n - 1));
            continue;
        }
        s->nameRef = prefix + absCellOf(b.head(l));
        s->valueRef = blockRefOf(prefix, b.cell(l, 0), b.cell(l, n - 1));
        if (b.words) (p.xy ? s->xRef : s->categoryRef) = blockRefOf(prefix, b.word(0), b.word(n - 1));
    }
    return true;
}

QString chartBookMarkName() { return QStringLiteral("_JeffOfficeChartBook"); }

bool chartBookIsMarked(const QByteArray &workbook)
{
    if (workbook.isEmpty() || workbook.size() > kMostEmbeddedWorkbookBytes) return false;
    Package package;
    if (!package.readLazy(workbook, nullptr, kMostEmbeddedInflatedBytes)) return false;
    return package.part(QStringLiteral("/xl/workbook.xml")).contains(chartBookMarkName().toLatin1());
}

namespace {
bool sameNumbers(const QVector<double> &a, const QVector<double> &b)
{
    if (a.size() != b.size()) return false;
    for (qsizetype i = 0; i < a.size(); ++i)
        if (!(a[i] == b[i] || (std::isnan(a[i]) && std::isnan(b[i])))) return false;
    return true;
}
}

bool chartReattachRefs(const Chart &before, Chart *edited)
{
    QVector<const ChartSeries *> was;
    for (const ChartPlot &p : before.plots)
        for (const ChartSeries &s : p.series) was << &s;
    QVector<bool> used(was.size(), false);
    Chart out = *edited;
    for (ChartPlot &p : out.plots)
        for (ChartSeries &s : p.series) {
            int at = -1;
            for (int i = 0; i < was.size() && at < 0; ++i)
                if (!used[i] && was[i]->name == s.name && was[i]->categories == s.categories && sameNumbers(was[i]->values, s.values) && sameNumbers(was[i]->xValues, s.xValues) && sameNumbers(was[i]->sizes, s.sizes)) at = i;
            if (at < 0) return false;
            used[at] = true;
            s.nameRef = was[at]->nameRef;
            s.categoryRef = was[at]->categoryRef;
            s.valueRef = was[at]->valueRef;
            s.xRef = was[at]->xRef;
            s.sizeRef = was[at]->sizeRef;
        }
    if (used.contains(false)) return false;
    out.externalDataId = before.externalDataId;
    out.externalAutoUpdate = before.externalAutoUpdate;
    *edited = out;
    return true;
}

bool embeddedChartSetData(Chart &chart, const QByteArray &workbook, const ChartData &data, QByteArray *newWorkbook)
{
    Chart work = chart;
    Plan p;
    if (!plan(work, &p).isEmpty() || workbook.isEmpty()) return false;
    auto o = std::make_unique<Opened>();
    QString problem;
    if (!openWorkbook(workbook, p.sheet, o.get(), &problem)) return false;
    Grid grid;
    if (!gridOf(p, *o, &grid).isEmpty()) return false;
    const ChartData &was = grid.data;
    if (!chartDataIsUsable(data) || data.values.size() != was.values.size() || data.categories.size() != was.categories.size() || data.seriesNames.size() != was.seriesNames.size()) return false;
    SaveChanges changes;
    changes.activeTab = o->book.info().activeTab;
    changes.sharedStringsBefore = o->book.sharedStringsInFile();
    changes.cellFormatsBefore = o->book.cellFormatsInFile();
    // (a formula of the workbook that reads the cells is worked out again when the workbook is opened, so none shows the old numbers)
    changes.fullCalcOnLoad = true;
    SheetChanges &sheet = changes.sheets[o->index];
    std::map<std::pair<quint32, quint32>, SavedCell> edits;
    auto put = [&](quint32 row, quint32 col, const SavedValue &value) {
        SavedCell cell;
        cell.row = row;
        cell.col = quint16(col);
        if (const std::optional<Cell> old = o->sheet.cells.find(row, col)) cell.style = old->style;
        cell.value = value;
        edits[{row, col}] = cell;
    };
    // Words typed into a cell: a number stays a number where the cell held one, else words (nothing: an empty cell).
    auto words = [&](const QString &raw, bool wasNumber) {
        const QString text = cleanChartText(raw);
        SavedValue v;
        bool ok = false;
        const double n = text.toDouble(&ok);
        if (wasNumber && ok && std::isfinite(n)) {
            v.kind = SavedValue::Kind::Number;
            v.number = n;
        } else if (text.isEmpty()) {
            v.kind = SavedValue::Kind::Empty;
        } else {
            v.kind = SavedValue::Kind::Text;
            v.text = text;
        }
        return v;
    };
    // Only what the person changed is compared and written, each as it was typed against each as it was read: not the text a change would be cleaned to.
    bool categoriesChanged = false, namesChanged = false;
    bool categoriesNumeric = !grid.categoryNumber.contains(false);
    QStringList categories(data.categories);
    for (int r = 0; r < categories.size(); ++r) {
        const bool changed = data.categories[r] != was.categories[r];
        categoriesChanged = categoriesChanged || changed;
        categories[r] = changed ? cleanChartText(data.categories[r]) : was.categories[r];
        bool ok = false;
        const double x = categories[r].toDouble(&ok);
        // (a scatter's x numbers are numbers: words typed in their place are not taken)
        if (p.xy && changed && (!ok || !std::isfinite(x) || std::abs(x) > 1e15)) return false;
        if (changed && p.categories.set) {
            const auto [row, col] = p.categories.at(r, p.down);
            put(row, col, words(data.categories[r], grid.categoryNumber[r]));
        }
        categoriesNumeric = categoriesNumeric && ok;
    }
    QStringList names(data.seriesNames);
    for (int l = 0; l < p.lists.size(); ++l) {
        const Plan::List &list = p.lists[l];
        if (list.sizes) {
            names[l] = was.seriesNames[l];   // (the words of a list of sizes are made of its series' name)
        } else {
            const bool changed = data.seriesNames[l] != was.seriesNames[l];
            namesChanged = namesChanged || changed;
            names[l] = changed ? cleanChartText(data.seriesNames[l]) : was.seriesNames[l];
            if (changed && list.name.set) put(list.name.range.row1, list.name.range.col1, words(data.seriesNames[l], grid.nameNumber[l]));
        }
        for (int r = 0; r < data.values[l].size(); ++r) {
            if (data.values[l][r] == was.values[l][r]) continue;
            const auto [row, col] = list.values.at(r, p.down);
            SavedValue v;
            v.kind = SavedValue::Kind::Number;
            v.number = data.values[l][r];
            put(row, col, v);
        }
    }
    if (edits.empty() && !categoriesChanged && !namesChanged) return false;
    if (!edits.empty()) {
        for (const auto &e : edits) sheet.cells.push_back(e.second);
        QString why;
        QByteArray saved;
        if (!saveXlsx(o->book, changes, &saved, &why) || saved.isEmpty() || saved.size() > kMostEmbeddedWorkbookBytes) return false;
        if (newWorkbook) *newWorkbook = saved;
    } else if (newWorkbook) {
        *newWorkbook = workbook;
    }
    // The values the chart stores of the cells.
    for (int l = 0; l < p.lists.size(); ++l) {
        ChartSeries &series = *p.series[p.lists[l].series];
        if (p.lists[l].sizes) {
            series.sizes = data.values[l];
            continue;
        }
        series.values = data.values[l];
        series.name = names[l];
    }
    for (ChartSeries *sp : std::as_const(p.series)) {
        ChartSeries &series = *sp;
        if (p.xy) {
            // (the x numbers)
            series.xValues.clear();
            for (const QString &c : categories) series.xValues << c.toDouble();
            continue;
        }
        const bool whole = series.categories.size() != categories.size();
        for (int r = 0; r < categories.size(); ++r)
            if (whole || data.categories[r] != was.categories[r]) {
                if (series.categories.size() != categories.size()) series.categories.resize(categories.size());
                series.categories[r] = categories[r];
            }
        if (series.categoryRefNumeric) {
            series.categoryRefNumeric = categoriesNumeric;
            series.categoryNumbers.clear();
            if (categoriesNumeric)
                for (const QString &c : categories) series.categoryNumbers << c.toDouble();
        }
    }
    chart = work;
    return true;
}

namespace {

QString rowsNotBlock() { return QCoreApplication::translate("jp::ChartData", "The cells of this chart's numbers are not laid out with the names along one side and the words along the other, so a series can't be added, taken away, or swapped here. Edit Data changes the cells."); }
QString rowsKeepSeries() { return QCoreApplication::translate("jp::ChartData", "This kind of chart keeps the series it has, so one can't be added, taken away, or swapped here."); }

// The cells of the block are checked, and the layout found; the reason when they can't be.
QString rowsPlan(Chart &chart, Plan *p, BlockLayout *b, ChartRowsEdit how)
{
    if (const QString why = plan(chart, p); !why.isEmpty()) return why;
    if (!blockOf(*p, b)) return rowsNotBlock();
    bool fixed = p->xy;
    for (const ChartPlot &pl : std::as_const(chart.plots)) fixed = fixed || pl.bubbles || pl.stock;
    if (fixed) return rowsKeepSeries();
    const int lists = int(p->lists.size());
    if (how == ChartRowsEdit::RemoveSeries && lists < 2) return QCoreApplication::translate("jp::ChartData", "A chart needs at least one series, so the last one can't be taken away.");
    if (how == ChartRowsEdit::AddSeries) {
        for (const ChartPlot &pl : std::as_const(chart.plots))
            if (pl.type == ChartType::Pie || pl.type == ChartType::Doughnut) return rowsKeepSeries();
        if (lists >= kMostChartSeries) return QCoreApplication::translate("jp::ChartData", "A chart holds at most %1 series, so no more can be added.").arg(kMostChartSeries);
    }
    if (how == ChartRowsEdit::Swap) {
        if (!b->words || lists != int(p->series.size())) return rowsNotBlock();
        if (b->points > kMostChartSeries) return QCoreApplication::translate("jp::ChartData", "Swapping would make more than %1 series (a series for each of the %2 points), which is more than a chart holds.").arg(kMostChartSeries).arg(b->points);
        if (lists > kMostChartCategories) return tooMany();
    }
    return QString();
}

} // namespace

QString embeddedChartRowsProblem(const Chart &chart, const QByteArray &workbook, ChartRowsEdit how)
{
    if (const QString why = embeddedChartProblem(chart, workbook); !why.isEmpty()) return why;
    Chart copy = chart;
    Plan p;
    BlockLayout b;
    return rowsPlan(copy, &p, &b, how);
}

bool embeddedChartReshape(Chart &chart, const QByteArray &workbook, ChartRowsEdit how, int index, const Theme &theme, QByteArray *newWorkbook, QString *why)
{
    QString sink;
    QString &reason = why ? *why : sink;
    reason.clear();
    Chart work = chart;
    Plan p;
    BlockLayout b;
    ChartData was;
    if (reason = embeddedChartProblem(chart, workbook, &was); !reason.isEmpty()) return false;
    if (reason = rowsPlan(work, &p, &b, how); !reason.isEmpty()) return false;
    const int lists = int(p.lists.size());
    if (how == ChartRowsEdit::RemoveSeries && (index < 0 || index >= lists)) return false;
    if (how == ChartRowsEdit::Swap) {
        bool ok = false;
        Chart swapped = switchedRowsColumns(chart, theme, &ok);
        if (!ok) {
            reason = rowsNotBlock();
            return false;
        }
        swapped.externalDataId = chart.externalDataId;
        swapped.externalAutoUpdate = chart.externalAutoUpdate;
        swapped.userShapesId = chart.userShapesId;
        // the cells read the other way give the stored values; a swap that does not read back as the cells turned is refused, not drawn wrong
        ChartData now;
        if (reason = embeddedChartProblem(swapped, workbook, &now); !reason.isEmpty()) return false;
        const int newSeries = int(now.values.size());
        bool same = newSeries == was.categories.size() && now.categories.size() == was.seriesNames.size() && now.seriesNames == was.categories && now.categories == was.seriesNames;
        for (int k = 0; same && k < newSeries; ++k)
            for (int l = 0; same && l < was.values.size(); ++l) same = now.values[k].value(l) == was.values[l].value(k);
        if (!same) {
            reason = rowsNotBlock();
            return false;
        }
        QVector<ChartSeries *> made = allSeries(swapped);
        if (made.size() != newSeries) {
            reason = rowsNotBlock();
            return false;
        }
        for (int k = 0; k < newSeries; ++k) {
            made[k]->name = now.seriesNames[k];
            made[k]->values = now.values[k];
            made[k]->categories = now.categories;
            made[k]->categoryNumbers.clear();
            made[k]->categoryRefNumeric = false;
        }
        chart = swapped;
        if (newWorkbook) *newWorkbook = workbook;
        return true;
    }
    auto o = std::make_unique<Opened>();
    if (!openWorkbook(workbook, p.sheet, o.get(), &reason)) return false;
    Grid grid;
    if (reason = gridOf(p, *o, &grid); !reason.isEmpty()) return false;
    const quint32 rowLimit = 1048575, colLimit = 16383;
    SaveChanges changes;
    changes.activeTab = o->book.info().activeTab;
    changes.sharedStringsBefore = o->book.sharedStringsInFile();
    changes.cellFormatsBefore = o->book.cellFormatsInFile();
    changes.fullCalcOnLoad = true;
    std::map<std::pair<quint32, quint32>, SavedCell> edits;
    auto put = [&](const QPair<quint32, quint32> &at, const SavedValue &value) {
        SavedCell cell;
        cell.row = at.first;
        cell.col = quint16(at.second);
        if (const std::optional<Cell> old = o->sheet.cells.find(at.first, at.second)) cell.style = old->style;
        cell.value = value;
        edits[{at.first, at.second}] = cell;
    };
    auto number = [](double n) {
        SavedValue v;
        v.kind = SavedValue::Kind::Number;
        v.number = n;
        return v;
    };
    auto words = [](const QString &text, bool asNumber) {
        SavedValue v;
        bool ok = false;
        const double n = text.toDouble(&ok);
        if (asNumber && ok && std::isfinite(n)) {
            v.kind = SavedValue::Kind::Number;
            v.number = n;
        } else if (!text.isEmpty()) {
            v.kind = SavedValue::Kind::Text;
            v.text = text;
        }
        return v;
    };
    const SavedValue none;
    const QString prefix = sheetPrefix(p.sheet);
    const int n = b.points;
    if (how == ChartRowsEdit::AddSeries) {
        const int l = lists;
        const QPair<quint32, quint32> last = b.cell(l, n - 1);
        if (b.head(l).first > rowLimit || b.head(l).second > colLimit || last.first > rowLimit || last.second > colLimit) {
            reason = QCoreApplication::translate("jp::ChartData", "There is no room for another series next to the chart's numbers: the sheet ends there.");
            return false;
        }
        // (a cell that holds nothing but a format is not in the way)
        auto taken = [&](const QPair<quint32, quint32> &c) {
            const std::optional<Cell> cell = o->sheet.cells.find(c.first, c.second);
            return cell && (cell->hasFormula() || cell->type != CellType::Empty);
        };
        bool busy = taken(b.head(l));
        for (int j = 0; j < n && !busy; ++j) busy = taken(b.cell(l, j));
        if (busy) {
            reason = QCoreApplication::translate("jp::ChartData", "The cells next to the chart's numbers already hold something, so a series can't be added there. Clear them, or move that data, and try again.");
            return false;
        }
        QString name;
        for (int k = l + 1; name.isEmpty(); ++k)
            if (!was.seriesNames.contains(QCoreApplication::translate("jp::ChartData", "Series %1").arg(k))) name = QCoreApplication::translate("jp::ChartData", "Series %1").arg(k);
        put(b.head(l), words(name, false));
        for (int j = 0; j < n; ++j) put(b.cell(l, j), number(0));
        ChartPlot &lastPlot = work.plots.last();
        const ChartSeries like = lastPlot.series.isEmpty() ? ChartSeries() : lastPlot.series.last();
        ChartSeries s = like;
        s.trendlines.clear();
        s.errorBars.clear();
        s.pointColors.clear();
        s.keptPoints.clear();
        s.pointLooks.clear();
        s.kept = ChartKept();
        s.labelCellsRef.clear();
        s.labelCellsText.clear();
        s.filtered = false;
        s.name = name;
        s.values = QVector<double>(n, 0.0);
        s.nameRef = prefix + absCellOf(b.head(l));
        s.valueRef = blockRefOf(prefix, b.cell(l, 0), b.cell(l, n - 1));
        s.color = chartStyleSeriesColor(work, l, l + 1);
        s.colorFromFile = true;
        lastPlot.series << s;
        if (lists == 1 && work.plots.size() == 1 && !work.legend.shown) work.legend.shown = true;
    } else {
        // the later series move over by one, and the last one's cells are given up
        for (int l = index; l + 1 < lists; ++l) {
            put(b.head(l), words(was.seriesNames[l + 1], grid.nameNumber[l + 1]));
            for (int j = 0; j < n; ++j) put(b.cell(l, j), number(was.values[l + 1][j]));
        }
        put(b.head(lists - 1), none);
        for (int j = 0; j < n; ++j) put(b.cell(lists - 1, j), none);
        ChartSeries *gone = p.series[p.lists[index].series];
        for (ChartPlot &pl : work.plots)
            for (int i = 0; i < pl.series.size(); ++i)
                if (&pl.series[i] == gone) {
                    pl.series.removeAt(i);
                    break;
                }
        for (int i = int(work.plots.size()) - 1; i >= 0 && work.plots.size() > 1; --i)
            if (work.plots[i].series.isEmpty()) work.plots.removeAt(i);
        const QVector<ChartSeries *> rest = allSeries(work);
        for (int l = 0; l < rest.size(); ++l) {
            rest[l]->nameRef = prefix + absCellOf(b.head(l));
            rest[l]->valueRef = blockRefOf(prefix, b.cell(l, 0), b.cell(l, n - 1));
        }
    }
    SheetChanges &sheet = changes.sheets[o->index];
    for (const auto &e : edits) sheet.cells.push_back(e.second);
    QByteArray saved;
    QString saveWhy;
    if (!saveXlsx(o->book, changes, &saved, &saveWhy) || saved.isEmpty() || saved.size() > kMostEmbeddedWorkbookBytes) {
        reason = tooLarge();
        return false;
    }
    // what the chart stores must be what the saved cells hold
    ChartData after;
    if (reason = embeddedChartProblem(work, saved, &after); !reason.isEmpty()) return false;
    const QVector<ChartSeries *> all = allSeries(work);
    if (after.values.size() != all.size()) {
        reason = rowsNotBlock();
        return false;
    }
    for (int l = 0; l < all.size(); ++l) {
        all[l]->values = after.values[l];
        all[l]->name = after.seriesNames[l];
    }
    chart = work;
    if (newWorkbook) *newWorkbook = saved;
    return true;
}

} // namespace jp::office::sheet
