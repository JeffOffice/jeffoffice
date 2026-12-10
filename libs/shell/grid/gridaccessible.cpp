#include "grid/gridaccessible.h"

#include "grid/gridview.h"
#include "sheet/cellref.h"

#include <QCoreApplication>
#include <QWindow>

#include <algorithm>
#include <limits>

namespace jp::grid {

using jp::office::sheet::cellName;
using jp::office::sheet::columnName;

namespace {

QAccessibleInterface *factory(const QString &className, QObject *object)
{
    if (className == QLatin1String("jp::grid::GridView") && object && object->isWidgetType()) return new GridAccessible(static_cast<GridView *>(object));
    return nullptr;
}

quint64 keyOf(GridPart part, qint64 row, qint64 col) { return (quint64(part) << 60) | (quint64(row) << 24) | quint64(col); }

GridAccessible *tableOf(GridView *view)
{
    return view ? static_cast<GridAccessible *>(QAccessible::queryAccessibleInterface(view)) : nullptr;
}

int clampInt(qint64 n) { return int(std::min<qint64>(n, std::numeric_limits<int>::max())); }

// Whether more than the cell with the cursor is selected (a merged range selected whole is one cell to a listener).
bool selectionIsRange(const GridView *view)
{
    const Selection &sel = view->selection();
    if (sel.whole == Selection::Whole::None && sel.isOneCell()) return false;
    if (sel.whole == Selection::Whole::None && sel.activeRow >= 0 && sel.activeCol >= 0) {
        const GridLayout &L = view->sheet().layout();
        const int merge = L.merges.at(quint32(sel.activeRow), quint32(sel.activeCol));
        if (merge >= 0) {
            const jp::office::sheet::CellRange &r = L.merges.range(merge);
            if (sel.range.row1 == r.row1 && sel.range.row2 == r.row2 && sel.range.col1 == r.col1 && sel.range.col2 == r.col2) return false;
        }
    }
    return true;
}

// The cell the selection reached: the corner that moves when a range is extended (the cursor stays at the other), and the cursor cell when a whole row, column, or sheet is selected.
void focusCell(const GridView *view, qint64 *row, qint64 *col)
{
    const Selection &sel = view->selection();
    *row = std::max<qint64>(0, sel.activeRow);
    *col = std::max<qint64>(0, sel.activeCol);
    if (sel.whole == Selection::Whole::None && selectionIsRange(view)) {
        *row = std::max<qint64>(0, sel.headRow);
        *col = std::max<qint64>(0, sel.headCol);
    }
}

// What a range is, in the words a listener wants: the corners, or the rows or columns, or all of it.
QString rangeWords(const GridView *view)
{
    const Selection &sel = view->selection();
    const GridRange &r = sel.range;
    switch (sel.whole) {
    case Selection::Whole::All: return QCoreApplication::translate("GridAccessible", "All cells");
    case Selection::Whole::Rows:
        return r.row1 == r.row2 ? QCoreApplication::translate("GridAccessible", "Row %1").arg(r.row1 + 1) : QCoreApplication::translate("GridAccessible", "Rows %1 through %2").arg(r.row1 + 1).arg(r.row2 + 1);
    case Selection::Whole::Columns:
        return r.col1 == r.col2 ? QCoreApplication::translate("GridAccessible", "Column %1").arg(columnName(quint32(r.col1)))
                                : QCoreApplication::translate("GridAccessible", "Columns %1 through %2").arg(columnName(quint32(r.col1)), columnName(quint32(r.col2)));
    case Selection::Whole::None: break;
    }
    return QCoreApplication::translate("GridAccessible", "%1 through %2").arg(cellName(quint32(r.row1), quint32(r.col1)), cellName(quint32(r.row2), quint32(r.col2)));
}

} // namespace

void installGridAccessibility()
{
    static bool done = false;
    if (done) return;
    done = true;
    QAccessible::installFactory(factory);
}

// ---------------- telling a screen reader ----------------
void announceGridSelection(GridView *view)
{
    if (!view || !QAccessible::isActive()) return;
    GridAccessible *table = tableOf(view);
    if (!table) return;
    table->saySheet(false);
    qint64 row = 0, col = 0;
    focusCell(view, &row, &col);
    QAccessibleInterface *cell = table->focusObject(row, col);
    if (!cell) return;
    view->countAccessibleEvent();
    QAccessibleEvent focus(cell, QAccessible::Focus);
    QAccessible::updateAccessibility(&focus);
    if (!selectionIsRange(view)) {
        QAccessibleEvent chosen(cell, QAccessible::Selection);
        QAccessible::updateAccessibility(&chosen);
    } else {
        QAccessibleEvent within(table, QAccessible::SelectionWithin);
        QAccessible::updateAccessibility(&within);
    }
}

void announceGridCellChanged(GridView *view)
{
    if (!view || !QAccessible::isActive()) return;
    GridAccessible *table = tableOf(view);
    if (!table) return;
    const Selection &sel = view->selection();
    QAccessibleInterface *cell = table->objectFor(GridPart::Cell, std::max<qint64>(0, sel.activeRow), std::max<qint64>(0, sel.activeCol));
    if (!cell) return;
    view->countAccessibleEvent();
    QAccessibleEvent name(cell, QAccessible::NameChanged);
    QAccessible::updateAccessibility(&name);
}

void announceGridReset(GridView *view)
{
    if (!view || !QAccessible::isActive()) return;
    GridAccessible *table = tableOf(view);
    if (!table) return;
    table->retireAll();
    view->countAccessibleEvent();
    QAccessibleTableModelChangeEvent reset(table, QAccessibleTableModelChangeEvent::ModelReset);
    QAccessible::updateAccessibility(&reset);
}

void announceGridSheet(GridView *view)
{
    if (!view || !QAccessible::isActive()) return;
    GridAccessible *table = tableOf(view);
    if (!table) return;
    view->countAccessibleEvent();
    QAccessibleEvent name(table, QAccessible::NameChanged);
    QAccessible::updateAccessibility(&name);
    table->saySheet(true);   // (a reader does not say the name of the table again, as it is the one it was in: the cell says which sheet it is on)
    qint64 row = 0, col = 0;
    focusCell(view, &row, &col);
    if (QAccessibleInterface *cell = table->focusObject(row, col)) {
        view->countAccessibleEvent();
        QAccessibleEvent focus(cell, QAccessible::Focus);
        QAccessible::updateAccessibility(&focus);
    }
}

// ---------------- one cell ----------------
bool GridCellAccessible::isValid() const
{
    if (m_retired || !m_view) return false;
    const GridLayout &L = m_view->sheet().layout();
    if (m_row < 0 || m_col < 0) return false;
    switch (m_part) {
    case GridPart::Cell: return m_row < L.rows.count() && m_col < L.cols.count();
    case GridPart::ColumnHeader: return m_col < L.cols.count();
    case GridPart::RowHeader: return m_row < L.rows.count();
    }
    return false;
}

QWindow *GridCellAccessible::window() const { return m_view && m_view->window() ? m_view->window()->windowHandle() : nullptr; }

QAccessibleInterface *GridCellAccessible::parent() const { return isValid() ? QAccessible::queryAccessibleInterface(m_view.data()) : nullptr; }

QString GridCellAccessible::shownText() const
{
    if (!m_view || m_part != GridPart::Cell) return QString();
    const GridSheet &sheet = m_view->sheet();
    quint32 row = quint32(m_row), col = quint32(m_col);
    const int merge = sheet.layout().merges.at(row, col);
    if (merge >= 0) {   // (a merged range holds what its first cell does)
        const jp::office::sheet::CellRange &r = sheet.layout().merges.range(merge);
        row = r.row1;
        col = r.col1;
    }
    const std::optional<jp::office::sheet::Cell> cell = sheet.cellAt(row, col);
    return cell ? sheet.textOf(row, col, *cell) : QString();
}

QString GridCellAccessible::text(QAccessible::Text t) const
{
    if (!isValid()) return QString();
    switch (m_part) {
    case GridPart::ColumnHeader:
        if (t == QAccessible::Name) return QCoreApplication::translate("GridAccessible", "Column %1").arg(columnName(quint32(m_col)));
        return QString();
    case GridPart::RowHeader:
        if (t == QAccessible::Name) return QCoreApplication::translate("GridAccessible", "Row %1").arg(m_row + 1);
        return QString();
    case GridPart::Cell: break;
    }
    const QString address = cellName(quint32(m_row), quint32(m_col));
    switch (t) {
    case QAccessible::Name: {
        // (what the cell shows first, then where it is: said once, as the Value would repeat it; an empty cell says its address first)
        const QString shown = shownText();
        return shown.isEmpty() ? QCoreApplication::translate("GridAccessible", "%1, empty").arg(address) : QCoreApplication::translate("GridAccessible", "%1, %2").arg(shown, address);
    }
    case QAccessible::Description: return describe();
    default: return QString();
    }
}

QString GridCellAccessible::describe() const
{
    if (!m_view || m_part != GridPart::Cell) return QString();
    const GridSheet &sheet = m_view->sheet();
    QStringList facts;
    quint32 row = quint32(m_row), col = quint32(m_col);
    const int merge = sheet.layout().merges.at(row, col);
    if (merge >= 0) {
        const jp::office::sheet::CellRange &r = sheet.layout().merges.range(merge);
        facts << QCoreApplication::translate("GridAccessible", "Merged cells, %1 to %2").arg(cellName(r.row1, r.col1), cellName(r.row2, r.col2));
        row = r.row1;
        col = r.col1;
    }
    if (const std::optional<jp::office::sheet::Cell> cell = sheet.cellAt(row, col)) {
        if (cell->hasFormula() || (cell->flags & jp::office::sheet::ArrayMember)) facts << QCoreApplication::translate("GridAccessible", "Holds a formula");
        if (sheet.valueOf(row, col, *cell).kind() == jp::calc::Value::Kind::Error) facts << QCoreApplication::translate("GridAccessible", "Shows an error");
    }
    facts << m_view->cellFacts(qint64(row), qint64(col));
    if (const GridView::HeaderButton *b = m_view->headerButtonAt(qint64(row), qint64(col))) {
        facts << (b->filtered ? QCoreApplication::translate("GridAccessible", "Filter button, a filter is on") : QCoreApplication::translate("GridAccessible", "Filter button"));
        if (b->sort != 0) facts << QCoreApplication::translate("GridAccessible", "Sorted by this column");
    }
    // What is selected, said at the cell the selection reached, and the sheet when it has just been shown.
    qint64 focusRow = 0, focusCol = 0;
    focusCell(m_view, &focusRow, &focusCol);
    if (m_row == focusRow && m_col == focusCol && selectionIsRange(m_view)) facts << rangeWords(m_view);
    if (m_row == focusRow && m_col == focusCol)
        if (const auto *table = static_cast<GridAccessible *>(QAccessible::queryAccessibleInterface(m_view.data())))
            if (table->sayingSheet() && !table->sheetName().isEmpty()) facts.prepend(QCoreApplication::translate("GridAccessible", "On sheet %1").arg(table->sheetName()));
    return facts.join(QStringLiteral(". "));
}

QRect GridCellAccessible::rect() const
{
    if (!m_view || !isValid() || m_part != GridPart::Cell) return QRect();
    const QRect inView = m_view->cellRect(m_row, m_col);
    if (inView.isEmpty() || !m_view->viewport()->rect().intersects(inView)) return QRect();
    return QRect(m_view->viewport()->mapToGlobal(inView.topLeft()), inView.size());
}

QAccessible::Role GridCellAccessible::role() const
{
    switch (m_part) {
    case GridPart::ColumnHeader: return QAccessible::ColumnHeader;
    case GridPart::RowHeader: return QAccessible::RowHeader;
    case GridPart::Cell: break;
    }
    return QAccessible::Cell;
}

QAccessible::State GridCellAccessible::state() const
{
    QAccessible::State st;
    if (!isValid()) {
        st.invalid = true;
        return st;
    }
    if (m_part == GridPart::Cell) {
        st.focusable = st.selectable = st.multiSelectable = st.extSelectable = true;
        if (isSelected()) st.selected = true;
        qint64 focusRow = 0, focusCol = 0;
        focusCell(m_view, &focusRow, &focusCol);
        if (m_row == focusRow && m_col == focusCol) st.focused = true;
        if (!m_view->isEnabled()) st.disabled = true;
        if (rect().isEmpty()) st.offscreen = true;
    } else {
        st.selectable = true;
        st.selected = isSelected();
    }
    return st;
}

void *GridCellAccessible::interface_cast(QAccessible::InterfaceType t)
{
    if (t == QAccessible::TableCellInterface && m_part == GridPart::Cell) return static_cast<QAccessibleTableCellInterface *>(this);
    return nullptr;
}

bool GridCellAccessible::isSelected() const
{
    if (!m_view) return false;
    const Selection &sel = m_view->selection();
    switch (m_part) {
    case GridPart::ColumnHeader: return (sel.whole == Selection::Whole::Columns || sel.whole == Selection::Whole::All) && m_col >= sel.range.col1 && m_col <= sel.range.col2;
    case GridPart::RowHeader: return (sel.whole == Selection::Whole::Rows || sel.whole == Selection::Whole::All) && m_row >= sel.range.row1 && m_row <= sel.range.row2;
    case GridPart::Cell: break;
    }
    if (sel.range.contains(m_row, m_col)) return true;
    for (const GridRange &r : m_view->extraRanges())
        if (r.contains(m_row, m_col)) return true;
    return false;
}

// A reader says a cell's row and column numbers itself; headers named "Row 3" and "Column B" on top of that make it say each twice, so a cell names none (the headers are still the table's
// children, with their names, for a reader that walks them).
QList<QAccessibleInterface *> GridCellAccessible::columnHeaderCells() const { return {}; }
QList<QAccessibleInterface *> GridCellAccessible::rowHeaderCells() const { return {}; }

int GridCellAccessible::columnExtent() const
{
    if (!m_view) return 1;
    const int merge = m_view->sheet().layout().merges.at(quint32(m_row), quint32(m_col));
    if (merge < 0) return 1;
    const jp::office::sheet::CellRange &r = m_view->sheet().layout().merges.range(merge);
    return clampInt(qint64(r.col2) - qint64(r.col1) + 1);
}

int GridCellAccessible::rowExtent() const
{
    if (!m_view) return 1;
    const int merge = m_view->sheet().layout().merges.at(quint32(m_row), quint32(m_col));
    if (merge < 0) return 1;
    const jp::office::sheet::CellRange &r = m_view->sheet().layout().merges.range(merge);
    return clampInt(qint64(r.row2) - qint64(r.row1) + 1);
}

// ---------------- the table ----------------
GridAccessible::GridAccessible(GridView *view) : QAccessibleWidget(view, QAccessible::Table) {}

GridAccessible::~GridAccessible()
{
    for (QAccessible::Id id : std::as_const(m_ids)) QAccessible::deleteAccessibleInterface(id);
    for (QAccessible::Id id : std::as_const(m_retired)) QAccessible::deleteAccessibleInterface(id);
}

// An object a client may hold is made to say it is invalid and left registered; the oldest retired ones are freed only when there are very many.
void GridAccessible::retire(QAccessible::Id id) const
{
    if (auto *cell = dynamic_cast<GridCellAccessible *>(QAccessible::accessibleInterface(id))) cell->retire();
    m_retired.push_back(id);
    while (int(m_retired.size()) > kMaxRetiredObjects) {
        QAccessible::deleteAccessibleInterface(m_retired.front());
        m_retired.pop_front();
    }
}

void GridAccessible::retireAll()
{
    for (const QAccessible::Id id : std::as_const(m_ids)) retire(id);
    m_ids.clear();
    m_order.clear();
    m_lastFocus = ~quint64(0);
}

// The object for the key is let go of (retired), and no longer in the order of those kept.
void GridAccessible::forget(quint64 key) const
{
    const auto found = m_ids.constFind(key);
    if (found != m_ids.constEnd()) {
        retire(*found);
        m_ids.erase(found);
    }
    const auto at = std::find(m_order.begin(), m_order.end(), key);
    if (at != m_order.end()) m_order.erase(at);
}

QAccessibleInterface *GridAccessible::focusObject(qint64 row, qint64 col)
{
    const quint64 key = keyOf(GridPart::Cell, row, col);
    if (key == m_lastFocus) forget(key);
    m_lastFocus = key;
    return objectFor(GridPart::Cell, row, col);
}

GridView *GridAccessible::view() const { return static_cast<GridView *>(widget()); }

QAccessible::State GridAccessible::state() const
{
    QAccessible::State st = QAccessibleWidget::state();
    st.multiSelectable = st.extSelectable = true;
    return st;
}

QString GridAccessible::sheetName() const
{
    const GridData &d = view()->sheet().data();
    return d.sheetIndex >= 0 && d.sheetIndex < d.sheetNames.size() ? d.sheetNames[d.sheetIndex] : QString();
}

QString GridAccessible::text(QAccessible::Text t) const
{
    if (t == QAccessible::Name) {
        const QString name = sheetName();
        if (!name.isEmpty()) return name;
    }
    return QAccessibleWidget::text(t);
}

void *GridAccessible::interface_cast(QAccessible::InterfaceType t)
{
    if (t == QAccessible::TableInterface) return static_cast<QAccessibleTableInterface *>(this);
    return QAccessibleWidget::interface_cast(t);
}

// The rows and columns the window shows (the frozen ones, then those that scroll; hidden ones left out), made again only when what they come from changes.
const GridAccessible::InWindow &GridAccessible::shownWindow() const
{
    const GridView *v = view();
    const GridLayout &L = v->sheet().layout();
    const std::vector<qint64> key = {L.scrollX(), L.scrollY(), L.frozenRows(), L.frozenCols(), L.skippedRows(), L.skippedCols(), L.splitWidth(), L.splitHeight(),
        L.rows.count(), L.cols.count(), L.rows.total(), L.cols.total(), v->viewport()->width(), v->viewport()->height(), qint64(L.zoom() * 1000), L.headerWidth(), L.headerHeight()};
    if (key == m_windowKey) return m_window;
    m_windowKey = key;
    m_window.rows.clear();
    m_window.cols.clear();
    for (Pane p : {Pane::Top, Pane::Body}) {
        const PaneView pv = L.pane(p);
        if (pv.isEmpty()) continue;
        for (qint64 r = pv.firstRow; r <= pv.lastRow && int(m_window.rows.size()) < kMaxWindowRows && r < L.rows.count(); r = L.rows.nextVisible(r)) {
            if (!m_window.rows.empty() && r <= m_window.rows.back()) break;
            m_window.rows.push_back(r);
        }
    }
    for (Pane p : {Pane::Left, Pane::Body}) {
        const PaneView pv = L.pane(p);
        if (pv.isEmpty()) continue;
        for (qint64 c = pv.firstCol; c <= pv.lastCol && int(m_window.cols.size()) < kMaxWindowCols && c < L.cols.count(); c = L.cols.nextVisible(c)) {
            if (!m_window.cols.empty() && c <= m_window.cols.back()) break;
            m_window.cols.push_back(c);
        }
    }
    return m_window;
}

int GridAccessible::ownCount() const
{
    const InWindow &w = shownWindow();
    if (w.rows.empty() || w.cols.empty()) return 0;
    return int(w.cols.size() + w.rows.size() + w.rows.size() * w.cols.size());
}

QAccessibleInterface *GridAccessible::objectFor(GridPart part, qint64 row, qint64 col) const
{
    GridView *v = view();
    const GridLayout &L = v->sheet().layout();
    if (row < 0 || col < 0) return nullptr;
    if ((part != GridPart::ColumnHeader && row >= L.rows.count()) || (part != GridPart::RowHeader && col >= L.cols.count())) return nullptr;
    if (part == GridPart::ColumnHeader) row = 0;
    if (part == GridPart::RowHeader) col = 0;
    const quint64 key = keyOf(part, row, col);
    const auto found = m_ids.constFind(key);
    if (found != m_ids.constEnd()) {
        if (QAccessibleInterface *iface = QAccessible::accessibleInterface(*found)) return iface;
        m_ids.erase(found);   // (the toolkit let it go)
        const auto at = std::find(m_order.begin(), m_order.end(), key);
        if (at != m_order.end()) m_order.erase(at);
    }
    // (the oldest objects are retired when there are too many: they say they are invalid, and a client holding one asks again)
    while (int(m_order.size()) >= kMaxKeptObjects) {
        const auto old = m_ids.constFind(m_order.front());
        if (old != m_ids.constEnd()) {
            retire(*old);
            m_ids.erase(old);
        }
        m_order.pop_front();
    }
    auto *iface = new GridCellAccessible(v, part, row, col);
    ++m_made;
    m_ids.insert(key, QAccessible::registerAccessibleInterface(iface));
    m_order.push_back(key);
    return iface;
}

int GridAccessible::childCount() const { return ownCount() + QAccessibleWidget::childCount(); }

QAccessibleInterface *GridAccessible::child(int index) const
{
    if (index < 0) return nullptr;
    const int own = ownCount();
    if (index >= own) return QAccessibleWidget::child(index - own);
    const InWindow &w = shownWindow();
    const int nc = int(w.cols.size()), nr = int(w.rows.size());
    if (index < nc) return objectFor(GridPart::ColumnHeader, 0, w.cols[size_t(index)]);
    index -= nc;
    if (index < nr) return objectFor(GridPart::RowHeader, w.rows[size_t(index)], 0);
    index -= nr;
    return objectFor(GridPart::Cell, w.rows[size_t(index / nc)], w.cols[size_t(index % nc)]);
}

int GridAccessible::indexOfChild(const QAccessibleInterface *child) const
{
    if (!child) return -1;
    const InWindow &w = shownWindow();
    const int nc = int(w.cols.size()), nr = int(w.rows.size());
    if (const auto *cell = dynamic_cast<const GridCellAccessible *>(child)) {
        if (cell->parent() != this) return -1;
        const auto col = std::find(w.cols.begin(), w.cols.end(), cell->col());
        const auto row = std::find(w.rows.begin(), w.rows.end(), cell->row());
        switch (cell->part()) {
        case GridPart::ColumnHeader: return col == w.cols.end() ? -1 : int(col - w.cols.begin());
        case GridPart::RowHeader: return row == w.rows.end() ? -1 : nc + int(row - w.rows.begin());
        case GridPart::Cell:
            if (col == w.cols.end() || row == w.rows.end()) return -1;
            return nc + nr + int(row - w.rows.begin()) * nc + int(col - w.cols.begin());
        }
    }
    const int other = QAccessibleWidget::indexOfChild(child);
    return other < 0 ? -1 : ownCount() + other;
}

QAccessibleInterface *GridAccessible::childAt(int x, int y) const
{
    GridView *v = view();
    const QPoint p = v->viewport()->mapFromGlobal(QPoint(x, y));
    if (v->viewport()->rect().contains(p)) {
        // the editor, if it is over the point, answers for itself
        if (QAccessibleInterface *other = QAccessibleWidget::childAt(x, y))
            if (other->role() != QAccessible::Pane && other->object() != v->viewport()) return other;
        const Hit hit = v->sheet().layout().hit(p);
        if (hit.kind == Hit::Kind::Cell) return objectFor(GridPart::Cell, hit.row, hit.col);
    }
    return QAccessibleWidget::childAt(x, y);
}

QAccessibleInterface *GridAccessible::focusChild() const
{
    GridView *v = view();
    if (!v->hasFocus()) return QAccessibleWidget::focusChild();
    qint64 row = 0, col = 0;
    focusCell(v, &row, &col);
    return objectFor(GridPart::Cell, row, col);
}

QAccessibleInterface *GridAccessible::cellAt(int row, int column) const { return objectFor(GridPart::Cell, row, column); }

int GridAccessible::columnCount() const { return clampInt(view()->sheet().layout().cols.count()); }
int GridAccessible::rowCount() const { return clampInt(view()->sheet().layout().rows.count()); }

QString GridAccessible::columnDescription(int column) const { return QCoreApplication::translate("GridAccessible", "Column %1").arg(columnName(quint32(std::max(0, column)))); }
QString GridAccessible::rowDescription(int row) const { return QCoreApplication::translate("GridAccessible", "Row %1").arg(std::max(0, row) + 1); }

int GridAccessible::selectedCellCount() const
{
    qint64 n = 0;
    for (const GridRange &r : view()->allRanges()) n += r.rows() * r.cols();
    return clampInt(n);
}

QList<QAccessibleInterface *> GridAccessible::selectedCells() const
{
    QList<QAccessibleInterface *> out;
    for (const GridRange &r : view()->allRanges())
        for (qint64 row = r.row1; row <= r.row2; ++row)
            for (qint64 col = r.col1; col <= r.col2; ++col) {
                if (out.size() >= kMaxSelectedCells) return out;
                if (QAccessibleInterface *c = objectFor(GridPart::Cell, row, col)) out << c;
            }
    return out;
}

// Only whole columns (rows) count as selected. The counts are the real ones (a whole sheet is 1,048,576 rows and 16,384 columns); the lists hold no more than the window's worth.
int GridAccessible::selectedColumnCount() const
{
    const Selection &sel = view()->selection();
    return sel.whole == Selection::Whole::Columns || sel.whole == Selection::Whole::All ? clampInt(sel.range.cols()) : 0;
}

int GridAccessible::selectedRowCount() const
{
    const Selection &sel = view()->selection();
    return sel.whole == Selection::Whole::Rows || sel.whole == Selection::Whole::All ? clampInt(sel.range.rows()) : 0;
}

QList<int> GridAccessible::selectedColumns() const
{
    QList<int> out;
    const Selection &sel = view()->selection();
    if (sel.whole == Selection::Whole::Columns || sel.whole == Selection::Whole::All)
        for (qint64 c = sel.range.col1; c <= sel.range.col2 && out.size() < kMaxWindowCols * 4; ++c) out << int(c);
    return out;
}

QList<int> GridAccessible::selectedRows() const
{
    QList<int> out;
    const Selection &sel = view()->selection();
    if (sel.whole == Selection::Whole::Rows || sel.whole == Selection::Whole::All)
        for (qint64 r = sel.range.row1; r <= sel.range.row2 && out.size() < kMaxWindowRows * 4; ++r) out << int(r);
    return out;
}

bool GridAccessible::isColumnSelected(int column) const
{
    const Selection &sel = view()->selection();
    return (sel.whole == Selection::Whole::Columns || sel.whole == Selection::Whole::All) && column >= sel.range.col1 && column <= sel.range.col2;
}

bool GridAccessible::isRowSelected(int row) const
{
    const Selection &sel = view()->selection();
    return (sel.whole == Selection::Whole::Rows || sel.whole == Selection::Whole::All) && row >= sel.range.row1 && row <= sel.range.row2;
}

bool GridAccessible::selectRow(int row)
{
    if (row < 0 || row >= rowCount()) return false;
    view()->selectRows(row, row);
    return true;
}

bool GridAccessible::selectColumn(int column)
{
    if (column < 0 || column >= columnCount()) return false;
    view()->selectColumns(column, column);
    return true;
}

bool GridAccessible::unselectRow(int row)
{
    if (!isRowSelected(row)) return false;
    view()->selectCell(row, std::max<qint64>(0, view()->selection().activeCol));
    return true;
}

bool GridAccessible::unselectColumn(int column)
{
    if (!isColumnSelected(column)) return false;
    view()->selectCell(std::max<qint64>(0, view()->selection().activeRow), column);
    return true;
}

} // namespace jp::grid
