#include "core/tablecolumnsettle.h"

#include "flow/tableflow.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <atomic>
#include <functional>

namespace jp::write {

namespace {
std::atomic<qint64> g_lastSteps{0};

// The grid columns of the grid that a record of a change of a table's grid keeps (-1: the record is not one).
int columnsOfGridRecord(const QByteArray &record)
{
    if (!record.contains("tblGridChange")) return -1;
    return int(record.count("<w:gridCol"));
}

// The columns a cell was across, by its record of properties (the old ones have no w:gridSpan when it was one column wide).
int oldSpanOf(const QByteArray &record)
{
    static const QRegularExpression pattern(QStringLiteral("<w:gridSpan\\s+w:val=\"(\\d+)\""));
    const QRegularExpressionMatch m = pattern.match(QString::fromUtf8(record));
    return m.hasMatch() ? m.captured(1).toInt() : 1;
}

} // namespace

qint64 columnSettleStepsForTest() { return g_lastSteps.load(); }

InsertedColumns insertedColumnsIn(const flow::TableLayout &t, const QVector<TableChange> &group)
{
    InsertedColumns none;
    int gridWas = -1;
    for (const TableChange &c : group)
        if (c.kind == TableChange::TableProps && gridWas < 0) gridWas = columnsOfGridRecord(c.record);
    const int total = int(t.data().columns.size());
    if (gridWas < 0 || gridWas >= total) return none;
    // The cells that are marked as put in, by column and row, and the old widths the cells say they had.
    QHash<int, QHash<int, int>> inserted;   // column -> row -> the cell
    QHash<int, int> was;                    // cell -> the columns it was across
    for (const TableChange &c : group) {
        const int ci = t.cellOfPosition(c.from);
        if (ci < 0) continue;
        if (c.kind == TableChange::CellInserted) {
            const flow::TableLayout::Cell &cell = t.cell(ci);
            if (cell.span != 1 || cell.rows != 1 || cell.covered || cell.rec->cell.vmerge != flow::CellData::VMerge::None || cell.from != c.from) return none;
            inserted[cell.col].insert(cell.row, ci);
        } else if (c.kind == TableChange::CellProps && !was.contains(ci)) {
            was.insert(ci, oldSpanOf(c.record));
        }
    }
    QVector<int> cand;
    for (auto it = inserted.cbegin(); it != inserted.cend(); ++it) cand.push_back(it.key());
    std::sort(cand.begin(), cand.end());
    // A column stays a candidate while each row has, where it is, a cell put in or a cell that records how many columns it had before the columns were put in. Each pass drops at least one
    // column or is the last, and all the passes together take no more steps than the table's cells allow (a table that arrives in a file may be made to need more).
    const qint64 budget = kMostColumnSettleStepsPerCell * qint64(t.cellCount()) + kColumnSettleStepsAtLeast;
    qint64 steps = 0;
    for (int pass = 0; pass <= cand.size() && !cand.isEmpty(); ++pass) {
        QSet<int> dropped;
        for (int r = 0; r < t.rowCount(); ++r) {
            const flow::TableLayout::Row &row = t.row(r);
            const int before = row.data ? row.data->before : 0, after = row.data ? row.data->after : 0;
            for (int col : std::as_const(cand)) {
                if (++steps > budget) {
                    g_lastSteps = steps;
                    none.tooMuch = true;
                    return none;
                }
                if (col < before || col >= total - after) {
                    dropped.insert(col);   // (a row that leaves the place empty)
                    continue;
                }
                // The cell of the row that the column is in: the last that begins at or before it (a row's cells are in the order of their columns).
                int lo = row.cell0, hi = row.cell0 + row.cells;
                while (lo < hi) {
                    const int mid = (lo + hi) / 2;
                    if (t.cell(mid).col <= col) lo = mid + 1;
                    else hi = mid;
                }
                const int cover = lo > row.cell0 && col < t.cell(lo - 1).col + t.cell(lo - 1).span ? lo - 1 : -1;
                if (cover < 0) {
                    dropped.insert(col);   // (a row with no cell there: not a column)
                    continue;
                }
                if (inserted.value(col).value(r, -1) == cover) continue;
                // A cell the column is inside of: it must say it had as many columns as it has less the new ones inside it.
                const flow::TableLayout::Cell &cell = t.cell(cover);
                const int inside = int(std::lower_bound(cand.cbegin(), cand.cend(), cell.col + cell.span) - std::lower_bound(cand.cbegin(), cand.cend(), cell.col));
                if (cell.span < 2 || cell.covered || cell.rows != 1 || !was.contains(cover) || was.value(cover) != cell.span - inside) dropped.insert(col);
            }
        }
        if (dropped.isEmpty()) break;
        QVector<int> kept;
        for (int col : std::as_const(cand))
            if (!dropped.contains(col)) kept.push_back(col);
        cand = kept;
    }
    g_lastSteps = steps;
    QSet<int> candidates(cand.cbegin(), cand.cend());
    if (candidates.isEmpty() || total - int(candidates.size()) != gridWas) return none;
    // Each row keeps a cell, and each of the new columns has a cell in every row.
    InsertedColumns out;
    QVector<int> cols = candidates.values().toVector();
    std::sort(cols.begin(), cols.end(), std::greater<int>());
    QSet<int> goes;
    for (int col : std::as_const(cols)) {
        const QHash<int, int> &rows = inserted.value(col);
        if (rows.isEmpty()) return none;
        int place = -1;
        for (auto it = rows.cbegin(); it != rows.cend(); ++it) {
            goes.insert(it.value());
            if (place < 0 || t.cell(it.value()).from < place) place = t.cell(it.value()).from;
        }
        out.columns.push_back(col);
        out.places.push_back(place);
        QVector<std::pair<int, int>> mine;
        for (auto it = rows.cbegin(); it != rows.cend(); ++it) mine.push_back({t.cell(it.value()).from, t.cell(it.value()).to});
        std::sort(mine.begin(), mine.end());
        out.cells.push_back(mine);
    }
    for (int r = 0; r < t.rowCount(); ++r) {
        int left = 0;
        for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i) left += !goes.contains(i);
        if (left == 0) return none;
    }
    for (int ci : goes) out.ranges.push_back({t.cell(ci).from, t.cell(ci).to});
    std::sort(out.ranges.begin(), out.ranges.end());
    // Nothing else is marked in a cell that goes: a change there that is not its own would be lost.
    for (const TableChange &c : group)
        for (const auto &range : std::as_const(out.ranges))
            if (c.from >= range.first && c.from < range.second && (c.kind == TableChange::CellDeleted || c.kind == TableChange::CellMerged || c.kind == TableChange::RowInserted || c.kind == TableChange::RowDeleted)) return none;
    for (const TableChange &c : group) out.cellChanges += goesWithTheColumns(out, c);
    return out;
}

int placeAfterCut(const QVector<std::pair<int, int>> &ranges, int p)
{
    int gone = 0;
    for (const auto &range : ranges) {
        if (range.second <= p) gone += range.second - range.first;
        else if (range.first <= p) return range.first - gone;
        else break;
    }
    return p - gone;
}

bool goesWithTheColumns(const InsertedColumns &cut, const TableChange &c)
{
    if (c.kind != TableChange::CellInserted && c.kind != TableChange::CellProps) return false;
    for (const auto &range : cut.ranges)
        if (c.from >= range.first && c.from < range.second) return true;
    return false;
}

} // namespace jp::write
