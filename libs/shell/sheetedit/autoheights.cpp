#include "sheetedit/autoheights.h"

#include "grid/gridview.h"
#include "sheet/calculation.h"
#include "sheetedit/editsession.h"

#include <algorithm>
#include <cmath>

namespace jp::crunch {

namespace {
// The work done in one slice of the measuring (in units of work: 20 for each cell shown, and one for each character wrapped).
constexpr qint64 kCellsPerSlice = 6000;
// The most cells of one row looked at, and the most rows an edit marks to be measured one by one (past it, only the rows in view are measured as they come into view).
constexpr qint64 kCellsPerRow = 2000;
constexpr size_t kMaxDirtyRows = 20000;
constexpr size_t kMaxMarkedAtOnce = 2000;
} // namespace

bool AutoRowHeights::noteChanged(int sheet, const std::vector<jp::grid::ValueStore::Item> &cells)
{
    if (m_applying || cells.empty()) return false;
    std::set<quint32> &dirty = m_dirty[sheet];
    if (cells.size() > kMaxMarkedAtOnce || dirty.size() + cells.size() > kMaxDirtyRows) {
        // (so many: the rows in view are measured as they are looked at, and no row is marked one by one on the window's thread)
        dirty.clear();
        ++m_gen[sheet];
    } else {
        for (const auto &c : cells) dirty.insert(c.row);
    }
    return true;
}

// Rows inserted or deleted: the rows waiting to be measured, and the rows measured, are the rows they were (by their place) before the edit; they follow their rows.
void AutoRowHeights::noteMoved(const jp::office::sheet::StructEdit &edit)
{
    if (!edit.changesRows()) return;
    auto follow = [&](quint32 row, quint32 *to) {
        int sheet = edit.sheet;
        quint32 col = 0;
        *to = row;
        if (jp::office::sheet::adjustCell(edit, &sheet, to, &col) == jp::office::sheet::RefFate::Gone) return false;
        return true;
    };
    const auto dirty = m_dirty.find(edit.sheet);
    if (dirty != m_dirty.end()) {
        std::set<quint32> moved;
        for (const quint32 row : dirty->second) {
            quint32 to = 0;
            if (follow(row, &to)) moved.insert(to);
        }
        dirty->second = std::move(moved);
    }
    const auto seen = m_seen.find(edit.sheet);
    if (seen != m_seen.end()) {
        std::unordered_map<quint32, int> moved;
        for (const auto &entry : seen->second) {
            quint32 to = 0;
            if (follow(entry.first, &to)) moved[to] = entry.second;
        }
        seen->second = std::move(moved);
    }
}

bool AutoRowHeights::noteWidths(int sheet)
{
    if (m_applying) return false;
    ++m_gen[sheet];
    return true;
}

bool AutoRowHeights::step(EditSession *session, const jp::office::sheet::Calculation *calc, jp::grid::GridView *view, int sheet)
{
    const int gen = m_gen[sheet];
    std::set<quint32> &dirty = m_dirty[sheet];
    std::unordered_map<quint32, int> &seen = m_seen[sheet];
    const jp::grid::GridSheet &gs = view->sheet();
    const double defaultPoints = std::max(1.0, calc->sheet(sheet).format.defaultRowHeight);
    // the rows to look at: those in view, then the rows an edit changed
    std::vector<quint32> order;
    const qint64 first = std::max<qint64>(0, view->firstRowInView());
    const qint64 count = std::max<qint64>(1, view->wholeRowsInView()) + 4;
    for (qint64 r = first; r < first + count && r < qint64(jp::office::sheet::kMaxRows); ++r) order.push_back(quint32(r));
    for (const quint32 r : dirty)
        if (order.size() < order.capacity() + 20000 && (r < first || r >= first + count)) order.push_back(r);
    qint64 cells = 0;
    std::vector<std::pair<quint32, double>> heights;
    bool more = false;
    for (const quint32 row : order) {
        const bool isDirty = dirty.count(row) != 0;
        const auto s = seen.find(row);
        const bool stale = isDirty || s == seen.end() || s->second != gen;
        if (!stale) continue;
        if (cells >= kCellsPerSlice) {
            more = true;
            break;
        }
        if (gs.layout().rows.size(row) == 0) {   // (hidden)
            seen[row] = gen;
            dirty.erase(row);
            continue;
        }
        const std::vector<jp::office::sheet::RowSpec> specs = calc->rowSpecsIn(sheet, row, row);
        const bool custom = !specs.empty() && specs.front().customHeight;
        // a row the file gave a height that is not a person's, and that nothing has changed: its height is what the program that wrote the file worked out, and stays
        const bool trusted = !specs.empty() && specs.front().height > 0 && !isDirty && gen == 0 && s == seen.end();
        if (custom || trusted) {
            seen[row] = gen;
            dirty.erase(row);
            continue;
        }
        qint64 work = 20;   // (the row looked at)
        const double needed = gs.autoHeight(row, kCellsPerRow, &work);
        cells += work;
        heights.emplace_back(row, std::max(defaultPoints, needed));
        seen[row] = gen;
        dirty.erase(row);
    }
    ++m_slices;
    m_mostRows = std::max(m_mostRows, int(heights.size()));
    if (!heights.empty()) {
        // (a row that needs only the default height, and has no height of its own, has nothing put in it)
        std::vector<std::pair<quint32, double>> put;
        for (const auto &h : heights) {
            const std::vector<jp::office::sheet::RowSpec> specs = calc->rowSpecsIn(sheet, h.first, h.first);
            if (specs.empty() && std::abs(h.second - defaultPoints) < 0.01) continue;
            put.push_back(h);
        }
        m_applying = true;
        session->setAutoRowHeights(sheet, put);
        m_applying = false;
    }
    return more;
}

} // namespace jp::crunch
