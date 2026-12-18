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

namespace {

InsertedColumns columnsIn(const flow::TableLayout &t, const QVector<TableChange> &group, ColumnMark mark)
{
    const bool del = mark == ColumnMark::Deleted;
    InsertedColumns none;
    none.mark = mark;
    int gridWas = -1;
    for (const TableChange &c : group)
        if (c.kind == TableChange::TableProps && gridWas < 0) gridWas = columnsOfGridRecord(c.record);
    const int total = int(t.data().columns.size());
    if (!del && (gridWas < 0 || gridWas >= total)) return none;
    const qint64 budget = kMostColumnSettleStepsPerCell * qint64(t.cellCount()) + kColumnSettleStepsAtLeast;
    qint64 steps = 0;
    // The cells that are marked as put in, by column and row, and the old widths the cells say they had.
    QHash<int, QHash<int, int>> inserted;   // column -> row -> the cell
    QHash<int, int> was;                    // cell -> the columns it was across
    for (const TableChange &c : group) {
        const int ci = t.cellOfPosition(c.from);
        if (ci < 0) continue;
        if (c.kind == (del ? TableChange::CellDeleted : TableChange::CellInserted)) {
            const flow::TableLayout::Cell &cell = t.cell(ci);
            if (cell.from != c.from) return none;
            if (del) {
                // (A cell may be joined across columns that are taken out with it, and down: the cells below it are marked too, or the column is not taken out whole.)
                if (cell.col < 0 || cell.col + cell.span > total) return none;
                for (int k = cell.col; k < cell.col + cell.span; ++k) {
                    if (++steps > budget) {
                        g_lastSteps = steps;
                        none.tooMuch = true;
                        return none;
                    }
                    inserted[k].insert(cell.row, ci);
                }
            } else {
                if (cell.span != 1 || cell.rows != 1 || cell.covered || cell.rec->cell.vmerge != flow::CellData::VMerge::None) return none;
                inserted[cell.col].insert(cell.row, ci);
            }
        } else if (!del && c.kind == TableChange::CellProps && !was.contains(ci)) {
            was.insert(ci, oldSpanOf(c.record));
        }
    }
    QVector<int> cand;
    for (auto it = inserted.cbegin(); it != inserted.cend(); ++it) cand.push_back(it.key());
    std::sort(cand.begin(), cand.end());
    // A column stays a candidate while each row has, where it is, a cell put in or a cell that records how many columns it had before the columns were put in. Each pass drops at least one
    // column or is the last, and all the passes together take no more steps than the table's cells allow (a table that arrives in a file may be made to need more).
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
                    if (!del) dropped.insert(col);   // (a row that leaves the place empty: for a column put in, not a column; for one taken out, the row has nothing there to take)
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
                    if (!del) dropped.insert(col);   // (a row with no cell there: not a column put in)
                    continue;
                }
                if (inserted.value(col).value(r, -1) == cover) {
                    // (A marked cell that is joined across several columns goes with all of them or with none.)
                    const flow::TableLayout::Cell &marked = t.cell(cover);
                    for (int k = marked.col; del && k < marked.col + marked.span; ++k)
                        if (!std::binary_search(cand.cbegin(), cand.cend(), k)) dropped.insert(col);
                    continue;
                }
                // A cell the column is inside of: it must say it had as many columns as it has less the new ones inside it.
                const flow::TableLayout::Cell &cell = t.cell(cover);
                const int inside = int(std::lower_bound(cand.cbegin(), cand.cend(), cell.col + cell.span) - std::lower_bound(cand.cbegin(), cand.cend(), cell.col));
                if (del) {
                    // (A cell that is not marked and is across the column loses it, and keeps at least one column.)
                    if (cell.span - inside < 1) dropped.insert(col);
                } else if (cell.span < 2 || cell.covered || cell.rows != 1 || !was.contains(cover) || was.value(cover) != cell.span - inside) {
                    dropped.insert(col);
                }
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
    if (candidates.isEmpty() || (!del && total - int(candidates.size()) != gridWas)) return none;
    // Each row keeps a cell, and each of the new columns has a cell in every row.
    InsertedColumns out;
    out.mark = mark;
    QVector<int> cols = candidates.values().toVector();
    std::sort(cols.begin(), cols.end(), std::greater<int>());
    QSet<int> goes;
    if (del) {
        // The columns go in runs of next-door columns, each by one selection from a cell of its first column to a cell of its last, from the last run to the first.
        for (int col : std::as_const(cols)) {
            const QHash<int, int> rows = inserted.value(col);
            if (rows.isEmpty()) return none;
            for (auto it = rows.cbegin(); it != rows.cend(); ++it) goes.insert(it.value());
        }
        for (qsizetype k = 0; k < cols.size();) {
            const int last = cols[k];
            qsizetype e = k;
            while (e + 1 < cols.size() && cols[e + 1] == cols[e] - 1) ++e;
            const int first = cols[e];
            // A row that has a marked cell at both ends of the run (one that is not joined down, if there is one), the first such row.
            int pick = -1;
            bool pickFlat = false;
            const QHash<int, int> firstRows = inserted.value(first), lastRows = inserted.value(last);
            for (auto it = firstRows.cbegin(); it != firstRows.cend(); ++it) {
                const auto other = lastRows.constFind(it.key());
                if (other == lastRows.constEnd()) continue;
                const bool flat = !t.cell(it.value()).covered && !t.cell(other.value()).covered;
                if (pick < 0 || (flat && !pickFlat) || (flat == pickFlat && it.key() < pick)) {
                    pick = it.key();
                    pickFlat = flat;
                }
            }
            if (pick < 0) return none;
            QSet<int> mine;
            for (int col = first; col <= last; ++col) {
                const QHash<int, int> colRows = inserted.value(col);
                for (auto it = colRows.cbegin(); it != colRows.cend(); ++it) mine.insert(it.value());
            }
            QVector<std::pair<int, int>> ranges;
            for (const int ci : std::as_const(mine)) ranges.push_back({t.cell(ci).from, t.cell(ci).to});
            std::sort(ranges.begin(), ranges.end());
            out.columns.push_back(first);
            out.places.push_back(t.cell(inserted.value(first).value(pick)).from);
            out.ends.push_back(t.cell(inserted.value(last).value(pick)).to - 1);   // (inside the cell: a selection that ends where a paragraph with words begins is not in it)
            out.cells.push_back(ranges);
            k = e + 1;
        }
    }
    const QVector<int> insertedCols = del ? QVector<int>() : cols;
    for (int col : insertedCols) {
        const QHash<int, int> rows = inserted.value(col);
        if (rows.isEmpty()) return none;
        int place = -1;
        for (auto it = rows.cbegin(); it != rows.cend(); ++it) {
            goes.insert(it.value());
            if (place < 0 || t.cell(it.value()).from < place) place = t.cell(it.value()).from;
        }
        out.columns.push_back(col);
        out.places.push_back(place);
        out.ends.push_back(place);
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
            if (c.from >= range.first && c.from < range.second &&
                (del ? c.kind == TableChange::CellMerged   // (a row's mark is in the row's own properties: it stays when its first cell goes)
                     : (c.kind == TableChange::CellMerged || c.kind == TableChange::RowInserted || c.kind == TableChange::RowDeleted)))   // (a cell put in that another person took out goes with the column: both marks go)
                return none;
    for (const TableChange &c : group) out.cellChanges += goesWithTheColumns(out, c);
    return out;
}

} // namespace

InsertedColumns insertedColumnsIn(const flow::TableLayout &t, const QVector<TableChange> &group) { return columnsIn(t, group, ColumnMark::Inserted); }

InsertedColumns deletedColumnsIn(const flow::TableLayout &t, const QVector<TableChange> &group) { return columnsIn(t, group, ColumnMark::Deleted); }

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
    if (c.kind != TableChange::CellInserted && c.kind != TableChange::CellProps && c.kind != TableChange::CellDeleted) return false;
    for (const auto &range : cut.ranges)
        if (c.from >= range.first && c.from < range.second) return true;
    return false;
}

} // namespace jp::write
