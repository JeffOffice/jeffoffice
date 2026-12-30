#include "grid/gridview.h"
#include "render/svgscan.h"

#include "app/icons.h"
#include "core/threadtime.h"
#include "grid/gridaccessible.h"
#include "grid/hfpicturecache.h"
#include "grid/textwalk.h"
#include "sheet/cellref.h"

#include <QApplication>
#include <QBuffer>
#include <QImageReader>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>

#include <algorithm>
#include <set>
#include <climits>
#include <cmath>

namespace jp::grid {

using jp::office::sheet::cellName;
using jp::office::sheet::columnName;

class GridView::Nav : public NavSource {
public:
    explicit Nav(const GridSheet *sheet) : m_sheet(sheet) {}
    bool hasValue(qint64 row, qint64 col) const override
    {
        const std::optional<Cell> c = m_sheet->cellAt(quint32(row), quint32(col));
        return c && (c->type != jp::office::sheet::CellType::Empty || c->hasFormula());
    }
    void usedExtent(qint64 *rows, qint64 *cols) const override
    {
        quint32 r = 0, c = 0;
        m_sheet->usedExtent(&r, &c);
        *rows = r;
        *cols = c;
    }

private:
    const GridSheet *m_sheet;
};

GridView::GridView(QWidget *parent) : QAbstractScrollArea(parent)
{
    setObjectName(QStringLiteral("gridView"));
    installGridAccessibility();
    setAccessibleName(QCoreApplication::translate("ScreenReader", "Sheet"));
    setProperty("jpOwnFocus", true);   // the selection shows the focus: no focus ring around the sheet
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled, true);
    setFrameShape(QFrame::NoFrame);
    viewport()->setAttribute(Qt::WA_OpaquePaintEvent);
    viewport()->setBackgroundRole(QPalette::Window);
    m_painter = std::make_unique<GridPainter>(&m_sheet);
    m_nav = std::make_unique<Nav>(&m_sheet);
    m_conditionalTimer.setSingleShot(true);
    connect(&m_conditionalTimer, &QTimer::timeout, this, [this] { conditionalWork(); });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        if (!m_syncingBars) scrollTo(horizontalScrollBar()->value(), m_sheet.layout().scrollY());
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        if (!m_syncingBars) scrollTo(m_sheet.layout().scrollX(), verticalScrollBar()->value());
    });
    m_autoScroll.setInterval(50);
    connect(&m_autoScroll, &QTimer::timeout, this, [this] { dragTo(m_lastMouse); });
    viewport()->setMouseTracking(true);
    // the dashes round copied cells move
    m_copyTimer.setInterval(110);
    connect(&m_copyTimer, &QTimer::timeout, this, [this] {
        m_copyPhase = (m_copyPhase + 1) % 7;
        viewport()->update();
    });
    m_walkTimer.setSingleShot(true);
    connect(&m_walkTimer, &QTimer::timeout, this, [this] {
        if (m_jump) stepJump();
        if (m_statsWalk) stepStats();
    });
    layoutChanged();
}

GridView::~GridView() = default;

// ---- the data, the view, and the scroll

GridView::ViewState GridView::viewState() const
{
    ViewState v;
    v.selection = m_selection;
    v.scrollX = m_sheet.layout().scrollX();
    v.scrollY = m_sheet.layout().scrollY();
    v.frozenRows = m_sheet.layout().frozenRows();
    v.frozenCols = m_sheet.layout().frozenCols();
    v.skipRows = m_sheet.layout().skippedRows();
    v.skipCols = m_sheet.layout().skippedCols();
    v.splitW = m_sheet.layout().splitWidth();
    v.splitH = m_sheet.layout().splitHeight();
    v.zoom = zoom();
    v.gridlines = m_gridlines;
    v.headings = m_headings;
    v.showZeros = m_sheet.showZeros();
    v.valid = true;
    return v;
}

void GridView::setViewState(const ViewState &v)
{
    if (!v.valid) return;
    GridLayout &L = m_sheet.layout();
    m_gridlines = v.gridlines;
    m_headings = v.headings;
    m_sheet.setShowZeros(v.showZeros);
    L.setZoom(v.zoom);
    L.setSkipped(v.skipRows, v.skipCols);
    L.setFrozen(v.frozenRows, v.frozenCols);
    L.setSplit(v.splitW, v.splitH);
    L.setScroll(v.scrollX, v.scrollY);
    // (clamped to the sheet it is now: a sheet read whole may have fewer rows than the one the state was made for, never more than a sheet can have)
    m_selection = v.selection;
    m_extra.clear();   // (the other ranges were of the sheet that was shown: a view state keeps one)
    m_selection.activeRow = std::min(m_selection.activeRow, L.rows.count() - 1);
    m_selection.activeCol = std::min(m_selection.activeCol, L.cols.count() - 1);
    m_selection.headRow = std::min(m_selection.headRow, L.rows.count() - 1);
    m_selection.headCol = std::min(m_selection.headCol, L.cols.count() - 1);
    m_selection.range.row2 = std::min(m_selection.range.row2, L.rows.count() - 1);
    m_selection.range.col2 = std::min(m_selection.range.col2, L.cols.count() - 1);
    m_painter->resetFonts();
    layoutChanged();
    Q_EMIT zoomChanged(zoom());
    Q_EMIT selectionChanged();
    startStats();
}

void GridView::announceSheetShown()
{
    const int sheet = m_sheet.data().sheetIndex;
    if (sheet == m_announcedSheet) return;   // (the same sheet shown again, after an edit: nothing new to say)
    m_announcedSheet = sheet;
    announceGridSheet(this);
}

void GridView::setData(const GridData &data, bool keepView)
{
    const ViewState kept = viewState();
    m_jump.reset();
    m_statsWalk.reset();
    m_sheet.setData(data);
    announceGridReset(this);
    if (!keepView) {
        m_followed.clear();
        m_unfollowed.clear();
    }
    m_painter->resetFonts();
    if (data.sheet) {
        m_gridlines = data.sheet->view.showGridLines;
        m_headings = data.sheet->view.showHeadings;
        m_sheet.setShowZeros(data.sheet->view.showZeros);
    }
    m_sheet.layout().setViewport(viewport()->size());
    m_widened.clear();   // (the sizes are the data's again)
    if (!keepView) m_formulaFit.clear();
    applyViewSizes();
    if (keepView) {
        setViewState(kept);
        widenForFormulas();
        return;
    }
    Navigator nav(&m_sheet.layout(), m_nav.get());
    const jp::office::sheet::SheetView v = data.sheet ? data.sheet->view : jp::office::sheet::SheetView();
    m_selection = nav.click(qint64(v.activeRow), qint64(v.activeCol));
    m_extra.clear();   // (the ranges were of the sheet that was shown)
    widenForFormulas();
    layoutChanged();
    Q_EMIT zoomChanged(zoom());
    Q_EMIT selectionChanged();
    startStats();
}

void GridView::setShowFormulas(bool on)
{
    // (the widths the sheet has come back before the formulas go)
    GridLayout &L = m_sheet.layout();
    for (const Widened &w : m_widened)
        if (L.cols.size(w.column) == w.to) L.cols.setSize(w.column, w.from);
    m_widened.clear();
    m_formulaFit.clear();
    m_sheet.setShowFormulas(on);
    widenForFormulas();
    m_sheet.invalidateTexts();
    layoutChanged();
}

void GridView::applyViewSizes()
{
    const auto it = m_viewSizes.find(m_sheet.data().sheetIndex);
    if (it == m_viewSizes.end()) return;
    GridLayout &L = m_sheet.layout();
    for (const auto &c : it->second.cols) L.cols.setSize(c.first, c.second);
    for (const auto &r : it->second.rows) L.rows.setSize(r.first, r.second);
}

void GridView::setViewSizes(bool column, qint64 first, qint64 last, int pixels)
{
    GridLayout &L = m_sheet.layout();
    const int sheet = m_sheet.data().sheetIndex;
    Axis &axis = column ? L.cols : L.rows;
    pixels = std::clamp(pixels, 1, int(Axis::kMaxSize));
    for (qint64 i = std::max<qint64>(0, first); i <= last && i < axis.count(); ++i) {
        if (axis.size(i) == 0) continue;   // (a hidden one stays hidden)
        ViewSizes &mine = m_viewSizes[sheet];
        ViewSizes &base = m_viewBase[sheet];
        auto &over = column ? mine.cols : mine.rows;
        auto &was = column ? base.cols : base.rows;
        if (!over.count(i)) was[i] = axis.size(i);
        if (pixels == was[i]) {
            over.erase(i);
            was.erase(i);
        } else {
            over[i] = pixels;
        }
        axis.setSize(i, pixels);
    }
    if (const auto it = m_viewSizes.find(sheet); it != m_viewSizes.end() && it->second.empty()) {
        m_viewSizes.erase(it);
        m_viewBase.erase(sheet);
    }
    m_sheet.invalidateTexts();
    layoutChanged();
}

void GridView::clearViewSizes()
{
    m_viewSizes.clear();
    m_viewBase.clear();
}

void GridView::applyFormulaFit(qint64 column, int wanted)
{
    GridLayout &L = m_sheet.layout();
    const int now = L.cols.size(column);
    if (now <= 0 || wanted <= now) return;   // (a hidden column stays hidden, and a column that is wide enough is left)
    L.cols.setSize(column, wanted);
    m_widened.push_back({column, now, wanted});
}

// While the formulas show, the columns in view that hold formulas are as wide as the longest needs (to at most 400 pixels): every column in view is measured once for the sheet shown (the work is bounded by the columns in view), from at most 2,000 of its
// cells, and what was measured is used again when the sheet is read again after an edit.
void GridView::widenForFormulas()
{
    if (!m_sheet.showFormulas() || !m_sheet.data().sheet) return;
    const GridLayout &L = m_sheet.layout();
    int seen = 0;
    for (Pane which : {Pane::Left, Pane::Body}) {
        const PaneView pv = L.pane(which);
        for (qint64 col = pv.firstCol; !pv.isEmpty() && col <= pv.lastCol; ++col, ++seen)
            if (!m_formulaFit.count(col)) m_formulaFit[col] = int(std::min(400.0, std::ceil(m_sheet.fitPixels(quint32(col), 2000, true))));
    }
    for (const auto &fit : m_formulaFit) applyFormulaFit(fit.first, fit.second);
}

void GridView::formulaCellsChanged(const std::vector<std::pair<quint32, quint32>> &cells)
{
    if (!m_sheet.showFormulas() || !m_sheet.data().sheet) return;
    bool changed = false;
    for (const auto &cell : cells) {
        const double px = m_sheet.formulaPixels(cell.first, cell.second);
        if (px <= 0) continue;
        const int wanted = int(std::min(400.0, std::ceil(px)));
        int &fit = m_formulaFit[qint64(cell.second)];
        if (wanted <= fit) continue;
        fit = wanted;
        const std::size_t before = m_widened.size();
        applyFormulaFit(qint64(cell.second), wanted);
        // (a column widened before is widened further: its entry keeps the width it began with)
        if (m_widened.size() > before) {
            for (std::size_t i = 0; i + 1 < m_widened.size(); ++i)
                if (m_widened[i].column == qint64(cell.second)) {
                    m_widened[i].to = wanted;
                    m_widened.pop_back();
                    break;
                }
            changed = true;
        }
    }
    if (changed) {
        m_sheet.invalidateTexts();
        layoutChanged();
    }
}

void GridView::layoutChanged()
{
    updateHeaderWidth();
    m_sheet.layout().setViewport(viewport()->size());
    updateScrollBars();
    if (m_overlay) m_overlay->layoutChanged();
    viewport()->update();
    Q_EMIT viewChanged();
}

void GridView::updateHeaderWidth()
{
    GridLayout &L = m_sheet.layout();
    int digits = 3;
    if (m_headings) {
        const PaneView pv = L.pane(Pane::Body);
        const qint64 last = pv.isEmpty() ? L.rows.count() : std::max(pv.lastRow, L.frozenRows());
        digits = std::max(3, int(QString::number(std::min(L.rows.count(), last + 1)).size()));
    }
    if (digits != m_headerDigits || (L.headerWidth() > 0) != m_headings) {
        m_headerDigits = digits;
        L.setHeaders(m_headings, digits * 8 + 14, 20);
    }
}

void GridView::updateScrollBars()
{
    const GridLayout &L = m_sheet.layout();
    m_syncingBars = true;
    const PaneView body = L.pane(Pane::Body);
    const int pageX = int(std::floor(double(std::max(0, body.rect.width())) / L.zoom())), pageY = int(std::floor(double(std::max(0, body.rect.height())) / L.zoom()));
    // The bars cover the cells in use, the selection, and wherever the view already is, not the whole sheet (a million rows and 16,384 columns made the
    // thumb a sliver and a small drag a jump of thousands of rows). The last of those can come to the top (or the left), and at least a screen is kept, so a
    // sheet with little in it still has a bar to drag. The wheel, the arrow keys and Go To go further, the bar growing with them; it never shrinks below the view.
    quint32 usedRows = 0, usedCols = 0;
    m_sheet.usedExtent(&usedRows, &usedCols);
    m_barRows = usedRows;
    m_barCols = usedCols;
    const bool whole = m_selection.whole != Selection::Whole::None;   // (a whole row or column reaches the end of the sheet: only its cursor counts)
    auto reach = [](const Axis &a, qint64 frozen, qint64 last, qint64 page, qint64 scroll, qint64 lo, qint64 hi) {
        last = std::clamp<qint64>(last, 0, std::max<qint64>(0, a.lastVisible()));
        const qint64 upTo = last < frozen ? 0 : a.position(last) - a.position(frozen);
        return std::clamp<qint64>(std::max({upTo, page, scroll}), lo, std::max(lo, hi));
    };
    const qint64 lastRow = std::max<qint64>({qint64(usedRows) - 1, m_selection.activeRow, whole ? 0 : m_selection.headRow});
    const qint64 lastCol = std::max<qint64>({qint64(usedCols) - 1, m_selection.activeCol, whole ? 0 : m_selection.headCol});
    const qint64 maxY = reach(L.rows, L.frozenRows(), lastRow, pageY, L.scrollY(), L.minScrollY(), L.maxScrollY());
    const qint64 maxX = reach(L.cols, L.frozenCols(), lastCol, pageX, L.scrollX(), L.minScrollX(), L.maxScrollX());
    verticalScrollBar()->setRange(int(std::max<qint64>(L.minScrollY(), INT_MIN)), int(std::min<qint64>(maxY, INT_MAX)));
    verticalScrollBar()->setPageStep(std::max(1, pageY));
    verticalScrollBar()->setSingleStep(std::max(1, L.rows.defaultSize()));
    verticalScrollBar()->setValue(int(std::min<qint64>(L.scrollY(), INT_MAX)));
    horizontalScrollBar()->setInvertedAppearance(mirrored());   // (the sheet's first column is at the right)
    horizontalScrollBar()->setRange(int(std::max<qint64>(L.minScrollX(), INT_MIN)), int(std::min<qint64>(maxX, INT_MAX)));
    horizontalScrollBar()->setPageStep(std::max(1, pageX));
    horizontalScrollBar()->setSingleStep(std::max(1, L.cols.defaultSize()));
    horizontalScrollBar()->setValue(int(std::min<qint64>(L.scrollX(), INT_MAX)));
    m_syncingBars = false;
}

void GridView::barsFollowData()
{
    quint32 rows = 0, cols = 0;
    m_sheet.usedExtent(&rows, &cols);
    if (rows != m_barRows || cols != m_barCols) updateScrollBars();
}

QRect GridView::bodyScrollRect(bool vertical) const
{
    const GridLayout &L = m_sheet.layout();
    const QSize v = viewport()->size();
    const PaneView body = L.pane(Pane::Body);
    // what moves with a scroll in one direction: along it, the part that scrolls (and the headers and the frozen part beside it); across it, everything
    return vertical ? QRect(0, body.rect.top(), v.width(), std::max(0, v.height() - body.rect.top())) : QRect(body.rect.left(), 0, std::max(0, v.width() - body.rect.left()), v.height());
}

void GridView::scrollTo(qint64 x, qint64 y)
{
    GridLayout &L = m_sheet.layout();
    const qint64 ox = L.scrollX(), oy = L.scrollY();
    const std::vector<std::size_t> cutBefore = cutHeaderButtonCells();
    L.setScroll(x, y);
    if (L.scrollX() == ox && L.scrollY() == oy) return;
    // while the formulas show, a column is widened the first time it is in view (measured once, from at most 2,000 of its cells); the columns then stand elsewhere, so the view is drawn anew
    if (m_sheet.showFormulas()) {
        const std::size_t measured = m_formulaFit.size();
        widenForFormulas();
        if (m_formulaFit.size() != measured) {
            m_sheet.invalidateTexts();
            layoutChanged();
            return;
        }
    }
    const int digits = m_headerDigits;
    updateHeaderWidth();
    updateScrollBars();
    const double z = L.zoom();
    const double exactX = double(L.scrollX() - ox) * z, exactY = double(L.scrollY() - oy) * z;
    const int dx = int(std::lround(exactX)), dy = int(std::lround(exactY));
    const PaneView body = L.pane(Pane::Body);
    // (the pixels already drawn are the pixels that are wanted when the scroll is a whole number of them at this zoom: every edge is then where it was, that far on; at 100% always)
    const bool exact = digits == m_headerDigits && std::abs(exactX - dx) < 1e-9 && std::abs(exactY - dy) < 1e-9;
    if (exact && dx == 0 && dy != 0 && std::abs(dy) < body.rect.height()) {
        viewport()->scroll(0, -dy, mirror(bodyScrollRect(true)));
        ++m_blits;
    } else if (exact && dy == 0 && dx != 0 && std::abs(dx) < body.rect.width()) {
        viewport()->scroll(mirrored() ? dx : -dx, 0, mirror(bodyScrollRect(false)));
        ++m_blits;
    } else {
        viewport()->update();
        ++m_fullScrolls;
    }
    redrawCutHeaderButtonCells(cutBefore);
    Q_EMIT viewChanged();
}

void GridView::scrollRows(int rows)
{
    GridLayout &L = m_sheet.layout();
    qint64 top = L.rows.indexAt(L.rows.position(L.frozenRows()) + L.scrollY());
    if (top < 0) top = L.rows.lastVisible();
    for (int i = 0; i < std::abs(rows); ++i) {
        const qint64 next = rows > 0 ? L.rows.nextVisible(top) : L.rows.previousVisible(top);
        if (next < 0 || next >= L.rows.count() || (rows < 0 && next < (L.splitHeight() > 0 ? L.rows.skipped() : L.frozenRows()))) break;
        top = next;
    }
    scrollTo(L.scrollX(), L.rows.position(top) - L.rows.position(L.frozenRows()));
}

int GridView::wholeRowsInView() const
{
    const GridLayout &L = m_sheet.layout();
    const PaneView body = L.pane(Pane::Body);
    int rows = 0;
    for (qint64 r = body.firstRow; !body.isEmpty() && r <= body.lastRow && rows < 4096; r = L.rows.nextVisible(r))
        if (L.yEdge(r, false) >= body.rect.top() && L.yEdge(r + 1, false) <= body.rect.bottom() + 1) ++rows;
    return std::max(1, rows);
}

void GridView::scrollColumns(int columns)
{
    GridLayout &L = m_sheet.layout();
    qint64 left = L.cols.indexAt(L.cols.position(L.frozenCols()) + L.scrollX());
    if (left < 0) left = L.cols.lastVisible();
    for (int i = 0; i < std::abs(columns); ++i) {
        const qint64 next = columns > 0 ? L.cols.nextVisible(left) : L.cols.previousVisible(left);
        if (next < 0 || next >= L.cols.count() || (columns < 0 && next < (L.splitWidth() > 0 ? L.cols.skipped() : L.frozenCols()))) break;
        left = next;
    }
    scrollTo(L.cols.position(left) - L.cols.position(L.frozenCols()), L.scrollY());
}

bool GridView::ensureVisible(qint64 row, qint64 col)
{
    GridLayout &L = m_sheet.layout();
    // a row or column before where the top (left) part of a split begins is shown by that part, brought back to it: no part shows a line it has scrolled past
    bool brought = false;
    if (L.splitHeight() > 0 && row >= 0 && row < L.rows.skipped()) brought = L.scrollSplitStart(true, row) || brought;
    if (L.splitWidth() > 0 && col >= 0 && col < L.cols.skipped()) brought = L.scrollSplitStart(false, col) || brought;
    if (brought) layoutChanged();
    qint64 x = L.scrollX(), y = L.scrollY();
    if (!L.scrollToShow(row, col, &x, &y)) return brought;
    // (the scroll is set by scrollTo, so that the pixels already drawn are moved and not drawn again)
    scrollTo(x, y);
    return true;
}

bool GridView::ensureLineVisible(bool isRow, qint64 index)
{
    GridLayout &L = m_sheet.layout();
    const Axis &axis = isRow ? L.rows : L.cols;
    if (index < 0 || index >= axis.count()) return false;
    if (axis.isHidden(index)) {
        index = axis.nextVisible(index);
        if (index < 0 || index >= axis.count()) return false;
    }
    // (the part before a split is brought back to a line it has scrolled past, as for a cell)
    const bool brought = (isRow ? L.splitHeight() : L.splitWidth()) > 0 && index < axis.skipped() && L.scrollSplitStart(isRow, index);
    if (brought) layoutChanged();
    // (the scroll the other way that the first cell of the line would take is let go)
    qint64 x = L.scrollX(), y = L.scrollY();
    L.scrollToShow(isRow ? index : 0, isRow ? 0 : index, &x, &y);
    if (isRow ? y == L.scrollY() : x == L.scrollX()) return brought;
    scrollTo(isRow ? L.scrollX() : x, isRow ? y : L.scrollY());
    return true;
}

void GridView::setZoom(double z)
{
    GridLayout &L = m_sheet.layout();
    if (std::abs(L.zoom() - std::min(GridLayout::kMaxZoom, std::max(GridLayout::kMinZoom, z))) < 1e-9) return;
    L.setZoom(z);
    m_painter->resetFonts();
    layoutChanged();
    Q_EMIT zoomChanged(L.zoom());
}

bool GridView::zoomToRange(qint64 row1, qint64 col1, qint64 row2, qint64 col2)
{
    GridLayout &L = m_sheet.layout();
    if (row1 > row2) std::swap(row1, row2);
    if (col1 > col2) std::swap(col1, col2);
    row1 = std::max<qint64>(row1, 0);
    col1 = std::max<qint64>(col1, 0);
    row2 = std::min(row2, L.rows.count() - 1);
    col2 = std::min(col2, L.cols.count() - 1);
    if (row2 < row1 || col2 < col1) return false;
    const qint64 w = L.cols.position(col2 + 1) - L.cols.position(col1), h = L.rows.position(row2 + 1) - L.rows.position(row1);
    if (w <= 0 || h <= 0) return false;
    const double freeW = std::max(1, L.viewport().width() - L.headerWidth()), freeH = std::max(1, L.viewport().height() - L.headerHeight());
    const double fit = std::floor(std::min(freeW / double(w), freeH / double(h)) * 100) / 100;
    setZoom(std::min(GridLayout::kMaxZoom, std::max(GridLayout::kMinZoom, fit)));
    const qint64 x = col1 >= L.frozenCols() ? L.cols.position(col1) - L.cols.position(L.frozenCols()) : L.scrollX();
    const qint64 y = row1 >= L.frozenRows() ? L.rows.position(row1) - L.rows.position(L.frozenRows()) : L.scrollY();
    scrollTo(x, y);
    return true;
}

void GridView::setShowGridlines(bool on)
{
    m_gridlines = on;
    viewport()->update();
}

void GridView::setShowZeros(bool on)
{
    if (m_sheet.showZeros() == on) return;
    m_sheet.setShowZeros(on);
    viewport()->update();
}

void GridView::setRightToLeft(bool on)
{
    if (m_sheet.rightToLeft() == on) return;
    m_sheet.setRightToLeft(on);
    layoutChanged();
}

void GridView::conditionalFormatsChanged()
{
    m_sheet.resetConditional();
    m_sheet.invalidateLooks();
    viewport()->update();
}

void GridView::setShowHeadings(bool on)
{
    m_headings = on;
    layoutChanged();
}

void GridView::setFrozen(qint64 rows, qint64 cols)
{
    GridLayout &L = m_sheet.layout();
    L.setFrozen(rows, cols);
    layoutChanged();
}

qint64 GridView::firstRowInView() const
{
    const GridLayout &L = m_sheet.layout();
    const qint64 first = L.rows.nextVisible(-1);
    if (first < L.frozenRows() || L.splitHeight() > 0) return first;   // (the frozen rows, or the top part of a split, are the top of the view)
    const qint64 top = L.rows.indexAt(L.rows.position(L.frozenRows()) + L.scrollY());
    return top >= 0 ? top : L.rows.lastVisible();
}

qint64 GridView::firstColInView() const
{
    const GridLayout &L = m_sheet.layout();
    const qint64 first = L.cols.nextVisible(-1);
    if (first < L.frozenCols() || L.splitWidth() > 0) return first;
    const qint64 left = L.cols.indexAt(L.cols.position(L.frozenCols()) + L.scrollX());
    return left >= 0 ? left : L.cols.lastVisible();
}

void GridView::freezeAt(qint64 row, qint64 col)
{
    GridLayout &L = m_sheet.layout();
    if (L.isSplit()) removeSplit();
    // where the view begins now (before what is frozen is changed)
    const qint64 viewTop = firstRowInView(), viewLeft = firstColInView();
    const bool rowsFrozen = row > viewTop, colsFrozen = col > viewLeft;
    L.setFrozen(0, 0);
    L.setSkipped(0, 0);
    L.setSkipped(rowsFrozen ? viewTop : 0, colsFrozen ? viewLeft : 0);
    L.setFrozen(rowsFrozen ? row : 0, colsFrozen ? col : 0);
    // the part that scrolls begins at the cell (the frozen part ends there), or where the view was when nothing is frozen in that direction
    const qint64 bodyRow = rowsFrozen ? row : viewTop, bodyCol = colsFrozen ? col : viewLeft;
    L.setScroll(L.cols.position(bodyCol) - L.cols.position(L.frozenCols()), L.rows.position(bodyRow) - L.rows.position(L.frozenRows()));
    layoutChanged();
}

void GridView::freezeTopRow()
{
    const GridLayout &L = m_sheet.layout();
    const qint64 keptCols = L.frozenCols() > L.skippedCols() ? L.frozenCols() : 0;
    freezeAt(L.rows.nextVisible(firstRowInView()), keptCols);
}

void GridView::freezeFirstColumn()
{
    const GridLayout &L = m_sheet.layout();
    const qint64 keptRows = L.frozenRows() > L.skippedRows() ? L.frozenRows() : 0;
    freezeAt(keptRows, L.cols.nextVisible(firstColInView()));
}

void GridView::unfreeze() { freezeAt(0, 0); }

void GridView::splitAt(qint64 row, qint64 col)
{
    GridLayout &L = m_sheet.layout();
    if (L.frozenRows() > L.skippedRows() || L.frozenCols() > L.skippedCols()) freezeAt(0, 0);
    if (L.isSplit()) removeSplit();
    const qint64 viewTop = firstRowInView(), viewLeft = firstColInView();
    const bool rowsSplit = row > viewTop, colsSplit = col > viewLeft;
    if (!rowsSplit && !colsSplit) return;
    const qint64 absX = L.scrollX(), absY = L.scrollY();
    // (the layout keeps a bar clear of the far edges of the window when it draws it, so what is kept here is where the cell is, whatever the size of the window now: a window not shown yet is small)
    constexpr qint64 kFar = 200000;
    const qint64 width = colsSplit ? std::min(L.cols.position(col) - L.cols.position(viewLeft), kFar) : 0;
    const qint64 height = rowsSplit ? std::min(L.rows.position(row) - L.rows.position(viewTop), kFar) : 0;
    L.setSkipped(rowsSplit ? viewTop : 0, colsSplit ? viewLeft : 0);
    L.setFrozen(rowsSplit ? row : 0, colsSplit ? col : 0);
    L.setSplit(width, height);
    L.setScroll(colsSplit ? 0 : absX, rowsSplit ? 0 : absY);
    layoutChanged();
    Q_EMIT splitChanged();
}

void GridView::removeSplit(bool rows, bool cols)
{
    GridLayout &L = m_sheet.layout();
    if (!L.isSplit()) return;
    rows = rows && L.splitHeight() > 0;
    cols = cols && L.splitWidth() > 0;
    if (!rows && !cols) return;
    // what is left in view is the part that scrolls (the lower right one)
    const PaneView body = L.pane(Pane::Body);
    const qint64 bodyRow = body.isEmpty() ? 0 : body.firstRow, bodyCol = body.isEmpty() ? 0 : body.firstCol;
    const qint64 keepRows = rows ? 0 : L.frozenRows(), keepCols = cols ? 0 : L.frozenCols();
    const qint64 skipRows = rows ? 0 : L.skippedRows(), skipCols = cols ? 0 : L.skippedCols();
    const qint64 absX = L.scrollX(), absY = L.scrollY();
    L.setSplit(cols ? 0 : L.splitWidth(), rows ? 0 : L.splitHeight());
    L.setFrozen(keepRows, keepCols);
    L.setSkipped(skipRows, skipCols);
    L.setScroll(cols ? L.cols.position(bodyCol) : absX, rows ? L.rows.position(bodyRow) : absY);
    layoutChanged();
    Q_EMIT splitChanged();
}

bool GridView::scrollSplitPart(bool rows, int count)
{
    GridLayout &L = m_sheet.layout();
    if (!(rows ? L.splitHeight() : L.splitWidth()) || count == 0) return false;
    // (the lines before where the part begins are seen through a copy that skips none)
    Axis axis = rows ? L.rows : L.cols;
    qint64 first = axis.nextVisible(-1);
    axis.setSkipped(0);
    for (int i = 0; i < std::abs(count); ++i) {
        const qint64 next = count > 0 ? axis.nextVisible(first) : axis.previousVisible(first);
        if (next < 0 || next >= axis.count()) break;
        first = next;
    }
    if (!L.scrollSplitStart(rows, first)) return false;
    layoutChanged();
    return true;
}

void GridView::invalidateValues()
{
    m_sheet.invalidateTexts();
    barsFollowData();
    viewport()->update();
    startStats();
}

bool GridView::valuesChanged(int sheetIndex, const std::vector<ValueStore::Item> &items)
{
    if (sheetIndex != m_sheet.data().sheetIndex) return false;
    barsFollowData();
    const GridLayout &L = m_sheet.layout();
    struct Part {
        Pane pane;
        PaneView view;
    };
    std::vector<Part> parts;
    for (Pane p : {Pane::Corner, Pane::Top, Pane::Left, Pane::Body}) {
        const PaneView v = L.pane(p);
        if (!v.isEmpty()) parts.push_back({p, v});
    }
    const GridRange &sel = m_selection.range;
    bool active = false, inSelection = false, all = false;
    int visible = 0;
    QRegion dirty;
    for (const ValueStore::Item &it : items) {
        if (it.sheet != sheetIndex) continue;
        m_sheet.invalidateText(it.row, it.col);
        if (qint64(it.row) == m_selection.activeRow && qint64(it.col) == m_selection.activeCol) active = true;
        if (qint64(it.row) >= sel.row1 && qint64(it.row) <= sel.row2 && qint64(it.col) >= sel.col1 && qint64(it.col) <= sel.col2) inSelection = true;
        if (all) continue;
        for (const Part &p : parts) {
            if (qint64(it.row) < p.view.firstRow || qint64(it.row) > p.view.lastRow || qint64(it.col) < p.view.firstCol || qint64(it.col) > p.view.lastCol) continue;
            // (the strip of the part that the row crosses: text may run into the cells beside it)
            if (++visible > 200) {
                all = true;
                break;
            }
            dirty += L.rangeRectIn(p.pane, it.row, p.view.firstCol, it.row, p.view.lastCol) & p.view.rect;
        }
    }
    if (m_sheet.hasConditionalFormats() && !items.empty()) {
        // (a rule of conditional formatting can make any cell look different when a value changes: the figures it keeps are let go, the texts are made again as they are drawn, and
        // the whole of what is shown is drawn again)
        m_sheet.invalidateLooks();
        all = true;
    }
    if (all) viewport()->update();
    else if (!dirty.isEmpty()) viewport()->update(mirror(dirty));
    if (inSelection) startStats();
    if (active) announceGridCellChanged(this);
    return active;
}

// ---- the selection

void GridView::setSelection(const Selection &s) { setSelectionInternal(s); }

void GridView::selectCell(qint64 row, qint64 col)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.click(row, col));
}

void GridView::selectRange(qint64 row1, qint64 col1, qint64 row2, qint64 col2)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.extendTo(nav.click(row1, col1), row2, col2));
}

std::vector<GridRange> GridView::allRanges() const
{
    std::vector<GridRange> all = m_extra;
    all.push_back(m_selection.range);
    return all;
}

void GridView::selectRanges(const std::vector<GridRange> &ranges)
{
    if (ranges.empty()) return;
    std::vector<GridRange> before(ranges.begin(), ranges.end() - 1);
    // (whole columns and rows are selected as such: as a range of cells they would grow to take in every merged cell that crosses them)
    const GridRange &own = ranges.back();
    if (own.row1 == 0 && own.row2 == m_sheet.layout().rows.count() - 1) selectColumns(own.col1, own.col2);
    else if (own.col1 == 0 && own.col2 == m_sheet.layout().cols.count() - 1) selectRows(own.row1, own.row2);
    else selectRange(own.row1, own.col1, own.row2, own.col2);
    m_extra = std::move(before);
    viewport()->update();
    Q_EMIT selectionChanged();
    startStats();
}

void GridView::selectRows(qint64 from, qint64 to)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.selectRows(from, to), false);
}

void GridView::selectColumns(qint64 from, qint64 to)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.selectColumns(from, to), false);
}

void GridView::selectAll()
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.selectAll(m_selection), false);
}

bool GridView::selectCurrentRegion()
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    bool found = false;
    const Selection region = nav.currentRegion(m_selection, &found);
    if (found) setSelectionInternal(region);
    return found;
}

void GridView::showActive()
{
    // the corner that moved is the one to keep in view: the head when the selection is extended
    const bool extended = !m_selection.isOneCell() || m_selection.whole != Selection::Whole::None;
    if (m_selection.whole == Selection::Whole::Rows || m_selection.whole == Selection::Whole::All) return;
    if (m_selection.whole == Selection::Whole::Columns) return;
    if (extended && (m_selection.headRow != m_selection.activeRow || m_selection.headCol != m_selection.activeCol)) ensureVisible(m_selection.headRow, m_selection.headCol);
    else ensureVisible(m_selection.activeRow, m_selection.activeCol);
}

void GridView::setSelectionInternal(const Selection &s, bool keepActiveInView)
{
    const Selection old = m_selection;
    const bool hadExtra = !m_extra.empty();
    if (!m_adding) m_extra.clear();   // (a selection that is not one more range is the only one)
    if (hadExtra && m_extra.empty()) viewport()->update();   // (the ranges that were tinted are drawn as they were)
    if (s == old) {
        if (hadExtra && m_extra.empty()) Q_EMIT selectionChanged();   // (the cell is the same, the selection is not: it was several ranges)
        return;
    }
    m_selection = s;
    if (keepActiveInView) showActive();
    // draw again what the old selection covered, what the new one covers, and the headers
    const GridLayout &L = m_sheet.layout();
    QRegion dirty;
    const Selection *both[] = {&old, &m_selection};
    for (const Selection *sel : both)
        for (Pane pane : {Pane::Corner, Pane::Top, Pane::Left, Pane::Body}) {
            const QRect r = L.rangeRectIn(pane, sel->range.row1, sel->range.col1, sel->range.row2, sel->range.col2).adjusted(-2, -2, 2, 2) & L.pane(pane).rect;
            if (!r.isEmpty()) dirty += r;
        }
    dirty += QRect(0, 0, viewport()->width(), L.headerHeight());
    dirty += QRect(0, 0, L.headerWidth(), viewport()->height());
    viewport()->update(mirror(dirty));
    Q_EMIT selectionChanged();
    announceGridSelection(this);
    startStats();
    if (m_drag == Drag::None) Q_EMIT selectionSettled();
}

const GridView::HeaderButton *GridView::headerButtonAt(qint64 row, qint64 col) const
{
    for (const HeaderButton &b : m_headerButtons)
        if (b.row == row && b.col == col) return &b;
    return nullptr;
}

QString GridView::selectionName() const
{
    return cellName(quint32(std::max<qint64>(0, m_selection.activeRow)), quint32(std::max<qint64>(0, m_selection.activeCol)));
}

QString GridView::rangeName() const
{
    const GridRange &r = m_selection.range;
    if (m_selection.whole == Selection::Whole::All) return QStringLiteral("A1:%1").arg(cellName(quint32(r.row2), quint32(r.col2)));
    if (m_selection.whole == Selection::Whole::Columns) return r.col1 == r.col2 ? QStringLiteral("%1:%1").arg(columnName(quint32(r.col1))) : QStringLiteral("%1:%2").arg(columnName(quint32(r.col1)), columnName(quint32(r.col2)));
    if (m_selection.whole == Selection::Whole::Rows) return QStringLiteral("%1:%2").arg(r.row1 + 1).arg(r.row2 + 1);
    if (m_selection.isOneCell()) return cellName(quint32(r.row1), quint32(r.col1));
    return QStringLiteral("%1:%2").arg(cellName(quint32(r.row1), quint32(r.col1)), cellName(quint32(r.row2), quint32(r.col2)));
}

QString GridView::activeCellText() const
{
    const std::optional<Cell> cell = m_sheet.cellAt(quint32(m_selection.activeRow), quint32(m_selection.activeCol));
    if (!cell || !m_sheet.data().sheet) return QString();
    using jp::calc::Value;
    if (cell->hasFormula() || (cell->flags & jp::office::sheet::ArrayMember)) {
        // (a cell of an array does not hold the formula flag: it reads the first cell's formula, shown in braces as the whole array is)
        jp::office::sheet::Cell own = *cell;
        own.flags |= jp::office::sheet::HasFormula;
        const QString f = displayFormula(m_sheet.data().sheet->formulaText(own));
        if (!f.isEmpty()) return (cell->flags & (jp::office::sheet::ArrayFormula | jp::office::sheet::ArrayMember)) && !(cell->flags & (jp::office::sheet::SpillFormula | jp::office::sheet::SpillMember)) ? QStringLiteral("{=%1}").arg(f) : QStringLiteral("=%1").arg(f);
    }
    const Value v = m_sheet.valueOf(quint32(m_selection.activeRow), quint32(m_selection.activeCol), *cell);
    switch (v.kind()) {
    case Value::Kind::Text: return v.text();
    case Value::Kind::Bool: return v.boolean() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    case Value::Kind::Error: return jp::calc::errorKindText(v.errorKind());
    case Value::Kind::Number: {
        // (a date, a time, or a percentage shows as its format makes it; any other number as it is stored)
        const CellLook &look = m_sheet.looks().look(cell->style);
        if (look.hasFormat && (look.format.kind() == jp::calc::FormatKind::Date || look.format.code().contains(QLatin1Char('%')))) {
            const jp::calc::Formatted f = look.format.format(v.number(), m_sheet.data().dateSystem, 0);   // (as wide as it is: the bar has no cell to fit)
            if (!f.failed) return f.text.trimmed();
        }
        return jp::calc::numberToText(v.number());
    }
    default: return QString();
    }
}

QString GridView::selectionAsText(bool *tooMany) const
{
    if (tooMany) *tooMany = false;
    const std::unique_ptr<TextWalk> walk = copyWalk();
    if (!walk) return QString();
    if (walk->tooMany()) {
        if (tooMany) *tooMany = true;
        return QString();
    }
    walk->step(0);
    return walk->text();
}

std::unique_ptr<TextWalk> GridView::copyWalk() const
{
    GridRange r = m_selection.range;
    quint32 usedRows = 0, usedCols = 0;
    m_sheet.usedExtent(&usedRows, &usedCols);
    // (rows and columns past the last cell hold nothing: a whole column is its used rows)
    r.row2 = std::min<qint64>(r.row2, std::max<qint64>(0, qint64(usedRows) - 1));
    r.col2 = std::min<qint64>(r.col2, std::max<qint64>(0, qint64(usedCols) - 1));
    if (r.row2 < r.row1 || r.col2 < r.col1) return nullptr;
    return std::make_unique<TextWalk>(&m_sheet, r);
}

// ---- the numbers of the selection, and the walk for the edge of the data

void GridView::startStats()
{
    m_statsWalk.reset();
    m_statsText.clear();
    m_haveLastStats = false;
    const GridSheet &sheet = m_sheet;
    GridRange r = m_selection.range;
    quint32 usedRows = 0, usedCols = 0;
    sheet.usedExtent(&usedRows, &usedCols);
    const bool single = m_selection.isOneCell();
    // (only the cells the sheet has can hold anything: a whole column is added up as far as its last row)
    r.row2 = std::min<qint64>(r.row2, qint64(usedRows) - 1);
    r.col2 = std::min<qint64>(r.col2, qint64(usedCols) - 1);
    if (single || !m_extra.empty() || r.row2 < r.row1 || r.col2 < r.col1) {   // (with several ranges there is no one total: nothing is shown)
        Q_EMIT statsChanged(QString());
        return;
    }
    m_statsWalk = std::make_unique<StatsWalk>(&m_sheet, r);
    stepStats();
}

void GridView::stepStats()
{
    if (!m_statsWalk) return;
    QElapsedTimer t;
    t.start();
    bool done = false;
    while (!done && t.elapsed() < 4) done = m_statsWalk->step(StatsWalk::kWorkPerSlice);
    if (!done) {
        m_walkTimer.start(0);
        return;
    }
    m_lastStats = m_statsWalk->stats();
    m_haveLastStats = true;
    m_statsText = jp::grid::statsText(m_lastStats, m_statChoices);
    m_statsWalk.reset();
    Q_EMIT statsChanged(m_statsText);
}

void GridView::setStatChoices(int choices)
{
    if (choices == m_statChoices) return;
    m_statChoices = choices;
    if (m_statsWalk || !m_haveLastStats) return;   // (the walk in hand makes its text with the choices then)
    const QString text = jp::grid::statsText(m_lastStats, m_statChoices);
    if (text == m_statsText) return;
    m_statsText = text;
    Q_EMIT statsChanged(m_statsText);
}

void GridView::startJump(int dRow, int dCol, bool extend)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    m_jump = std::make_unique<JumpWalk>(nav.jump(m_selection, dRow, dCol, extend));
    m_jumpExtend = extend;
    m_jumpFrom = m_selection;
    stepJump();
}

void GridView::stepJump()
{
    if (!m_jump) return;
    QElapsedTimer t;
    t.start();
    bool done = false;
    while (!done && t.elapsed() < 6) done = m_jump->step(20000);
    if (!done) {
        m_walkTimer.start(0);
        return;
    }
    Navigator nav(&m_sheet.layout(), m_nav.get());
    const qint64 row = m_jump->row(), col = m_jump->col();
    m_jump.reset();
    setSelectionInternal(nav.arrive(m_jumpFrom, row, col, m_jumpExtend));
}

// The place a mark is drawn at in the layout (empty when a corner of it is out of view: such a mark, a whole column say, cannot be taken hold of).
GridRange GridView::markRect(const PointMark &mark, QRect *rect) const
{
    const QRect a = cellRectInLayout(mark.range.row1, mark.range.col1), b = cellRectInLayout(mark.range.row2, mark.range.col2);
    *rect = (a.isEmpty() || b.isEmpty() || mark.range.row2 - mark.range.row1 > 100000 || mark.range.col2 - mark.range.col1 > 1000) ? QRect() : a.united(b);
    return mark.range;
}

// Whether a point is on a mark's corner square, or on its border (the last mark that has it, as it is drawn on top).
bool GridView::markGrab(const QPoint &lp, int *index, bool *corner) const
{
    for (int i = int(m_pointMarks.size()) - 1; i >= 0; --i) {
        QRect r;
        markRect(m_pointMarks[size_t(i)], &r);
        if (r.isEmpty()) continue;
        if (QRect(r.right() - 4, r.bottom() - 4, 9, 9).contains(lp)) {
            *index = i;
            *corner = true;
            return true;
        }
        if (r.adjusted(-3, -3, 3, 3).contains(lp) && !r.adjusted(3, 3, -3, -3).contains(lp)) {
            *index = i;
            *corner = false;
            return true;
        }
    }
    return false;
}

GridRange GridView::expandMerges(GridRange range) const { return Navigator(&m_sheet.layout(), m_nav.get()).expanded(range); }

void GridView::stepFrom(qint64 row, qint64 col, int dRow, int dCol, qint64 *toRow, qint64 *toCol)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    const Selection moved = nav.move(nav.click(row, col), dRow, dCol, false);
    *toRow = moved.activeRow;
    *toCol = moved.activeCol;
}

void GridView::edgeFrom(qint64 row, qint64 col, int dRow, int dCol, qint64 *toRow, qint64 *toCol)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    JumpWalk walk = nav.jump(nav.click(row, col), dRow, dCol, false);
    walk.step(0);
    *toRow = walk.row();
    *toCol = walk.col();
}

void GridView::setPointMarks(std::vector<PointMark> marks)
{
    if (marks.size() == m_pointMarks.size() && std::equal(marks.begin(), marks.end(), m_pointMarks.begin(), [](const PointMark &a, const PointMark &b) { return a.range == b.range && a.color == b.color; })) return;
    m_pointMarks = std::move(marks);
    viewport()->update();
}

// ---- painting

void GridView::setGridlineColor(const QColor &color)
{
    if (!color.isValid() || color == m_gridColor) return;
    m_gridColor = color;
    viewport()->update();
}

void GridView::setBackgroundPicture(const QByteArray &image)
{
    // (the same bytes held again, as a page setup read after each step gives them, are not compared: they are one buffer)
    if (image.constData() == m_backgroundBytes.constData() && image.size() == m_backgroundBytes.size()) return;
    if (image == m_backgroundBytes) return;
    m_backgroundBytes = image;
    m_background = image.isEmpty() ? QImage() : HeaderPictureCache::instance().get(image, true, nullptr);
    // a picture is held at most 2,400 pixels on a side: it is tiled at the size it really is
    m_backgroundScale = 1;
    if (!m_background.isNull()) {
        QBuffer buffer(&m_backgroundBytes);
        buffer.open(QIODevice::ReadOnly);
        const QSize real = jp::svg::imageSizeOf(m_backgroundBytes);
        if (real.isValid() && m_background.width() > 0) m_backgroundScale = double(real.width()) / m_background.width();
    }
    viewport()->update();
}

PaintOptions GridView::paintOptions() const
{
    PaintOptions o;
    o.gridlines = m_gridlines;
    o.gridColor = m_gridColor;
    o.background = m_background.isNull() ? nullptr : &m_background;
    o.backgroundScale = m_backgroundScale;
    o.headers = m_headings;
    o.selection = m_cellsEnabled ? &m_selection : nullptr;
    o.fillHandle = m_cellsEnabled && m_dragEditing;
    o.fillPreview = m_drag == Drag::Fill && !(m_fillExtent == m_fillSource) ? &m_fillExtent : nullptr;
    if (m_drag == Drag::MoveCells && !(m_moveTarget == m_moveSource)) o.fillPreview = &m_moveTarget;
    o.pointMarks = m_pointMarks.empty() ? nullptr : &m_pointMarks;
    o.copyRange = hasCopyBorder() ? &m_copyBorder : nullptr;
    o.copyPhase = m_copyPhase;
    o.dropDown = dropDownRectInLayout();
    for (const HeaderButton &b : m_headerButtons) {
        const QRect r = headerButtonRectInLayout(b.row, b.col);
        if (!r.isEmpty() && r.intersects(QRect(QPoint(0, 0), viewport()->size()))) o.cellButtons.push_back(r);
    }
    if (m_drag == Drag::Resize) {
        o.resizeGuide = m_resizeEdge + int(std::lround((m_resizeSize - m_resizeSize0) * m_sheet.layout().zoom()));
        o.resizeGuideColumn = m_resizeColumn;
    }
    o.accent = uiAccent();
    o.headerBackground = uiPanel();
    o.headerText = uiText();
    o.headerLine = uiLine();
    QColor selected = o.accent;
    selected.setAlpha(uiDark() ? 90 : 55);
    o.headerSelected = QColor(uiPanel());
    o.headerSelected = QColor((o.headerBackground.red() * (255 - selected.alpha()) + selected.red() * selected.alpha()) / 255,
                              (o.headerBackground.green() * (255 - selected.alpha()) + selected.green() * selected.alpha()) / 255,
                              (o.headerBackground.blue() * (255 - selected.alpha()) + selected.blue() * selected.alpha()) / 255);
    o.backdrop = uiWindow();
    QFont f = font();
    f.setPixelSize(11);
    o.headerFont = f;
    return o;
}

namespace {

// A selection's extent along one side (rows or columns), and where its active and moving cells are along it.
struct Reach {
    qint64 first, last, active, head;
};

// Where the selection goes when `count` lines are put in at `at`, or taken out from there: lines put in above it, or taken out above it, move it; lines put in where it begins are selected
// (as the ones that come back are, with Undo); lines put in inside it grow it; lines taken out that hold all of it leave it where the lines after them are; lines taken out of its start or
// end make it shorter. `whole`: the selection reaches every line (whole columns, for the rows), which no edit of this side changes. `limit`: the number of lines.
Reach followLines(Reach in, bool insert, qint64 at, qint64 count, qint64 limit, bool whole)
{
    Reach out = in;
    auto clip = [&](qint64 p) { return std::max<qint64>(0, std::min(p, limit - 1)); };
    if (insert) {
        const bool straddles = in.first < at && in.last >= at;
        const bool after = in.first > at;   // (a selection that begins at the first new line is on the new lines, and stays; one that begins after it is on cells that move)
        auto move = [&](qint64 p) { return after || (straddles && p >= at) ? p + count : p; };
        out.active = move(in.active);
        out.head = move(in.head);
        if (!whole) {
            if (after) {
                out.first += count;
                out.last += count;
            } else if (straddles) {
                out.last += count;
            }
        }
    } else {
        const bool inside = in.first >= at && in.last < at + count;
        if (!whole && !inside && in.last >= at) {
            out.first = in.first >= at + count ? in.first - count : std::min(in.first, at);
            out.last = in.last >= at + count ? in.last - count : at - 1;
        }
        auto move = [&](qint64 p) {
            if (p < at) return p;
            if (p >= at + count) return p - count;
            return inside ? p : std::max(out.first, std::min(at, out.last));   // (a line that is gone: the line that took its place)
        };
        out.active = move(in.active);
        out.head = move(in.head);
    }
    if (!whole) {
        out.first = clip(out.first);
        out.last = clip(out.last);
    }
    out.active = clip(out.active);
    out.head = clip(out.head);
    return out;
}

} // namespace

bool GridView::followEdit(const jp::office::sheet::StructEdit &edit)
{
    GridLayout &L = m_sheet.layout();
    const bool rows = edit.changesRows(), cols = edit.changesColumns();
    if (!rows && !cols) return false;
    const bool insert = edit.kind == jp::office::sheet::StructEdit::Kind::InsertRows || edit.kind == jp::office::sheet::StructEdit::Kind::InsertColumns;
    const qint64 first = qint64(edit.first), count = qint64(edit.count);
    // where the part that scrolls begins, as a line and how far into it: the view stays at the line (the row or column number) it was at, whatever the sizes above it have become
    const Axis &axis = rows ? L.rows : L.cols;
    const qint64 frozen = rows ? L.frozenRows() : L.frozenCols();
    const qint64 scroll = rows ? L.scrollY() : L.scrollX();
    const qint64 origin = axis.position(frozen);
    const qint64 top = axis.indexAt(origin + scroll);
    const qint64 into = top >= 0 ? origin + scroll - axis.position(top) : 0;
    if (!m_sheet.followEdit(edit)) return false;
    announceGridReset(this);   // (the objects a screen reader holds are of the lines as they were)
    m_jump.reset();
    m_statsWalk.reset();
    const bool hadExtra = !m_extra.empty();
    m_extra.clear();   // (the other ranges of a selection of several are where they were, not where the lines now are: the selection is the one range)
    if (cols) {
        // the widths the shown formulas gave are kept by column number: they move with their columns, and go with the ones taken away
        const auto moved = [&](qint64 column, qint64 *to) {
            if (column < first) *to = column;
            else if (insert) *to = column + count;
            else if (column < first + count) return false;
            else *to = column - count;
            return true;
        };
        std::vector<Widened> widened;
        for (Widened w : m_widened)
            if (moved(w.column, &w.column)) widened.push_back(w);
        m_widened = std::move(widened);
        std::map<qint64, int> fit;
        for (const auto &f : m_formulaFit) {
            qint64 to = 0;
            if (moved(f.first, &to)) fit[to] = f.second;
        }
        m_formulaFit = std::move(fit);
    }
    if (m_hoverRow >= 0 || m_hoverCol >= 0) {
        m_hoverRow = m_hoverCol = -1;
        Q_EMIT hoverCellChanged(-1, -1);
    }
    // the selection
    const Selection was = m_selection;
    const bool whole = m_selection.whole == Selection::Whole::All || m_selection.whole == (rows ? Selection::Whole::Columns : Selection::Whole::Rows);
    if (rows) {
        const Reach r = followLines({m_selection.range.row1, m_selection.range.row2, m_selection.activeRow, m_selection.headRow}, insert, first, count, L.rows.count(), whole);
        m_selection.range.row1 = r.first;
        m_selection.range.row2 = r.last;
        m_selection.activeRow = r.active;
        m_selection.headRow = r.head;
    } else {
        const Reach r = followLines({m_selection.range.col1, m_selection.range.col2, m_selection.activeCol, m_selection.headCol}, insert, first, count, L.cols.count(), whole);
        m_selection.range.col1 = r.first;
        m_selection.range.col2 = r.last;
        m_selection.activeCol = r.active;
        m_selection.headCol = r.head;
    }
    {
        const auto same = [](const jp::office::sheet::StructEdit &a, const jp::office::sheet::StructEdit &b) { return a.kind == b.kind && a.sheet == b.sheet && a.first == b.first && a.count == b.count; };
        if (!m_followed.empty() && same(edit, m_followed.back().edit.inverse()) && was == m_followed.back().after) {
            // Undo of the last edit followed: the selection is where it was before it
            m_selection = m_followed.back().before;
            m_unfollowed.push_back(std::move(m_followed.back()));
            m_followed.pop_back();
        } else if (!m_unfollowed.empty() && same(edit, m_unfollowed.back().edit) && was == m_unfollowed.back().before) {
            m_selection = m_unfollowed.back().after;
            m_followed.push_back(std::move(m_unfollowed.back()));
            m_unfollowed.pop_back();
        } else {
            m_unfollowed.clear();
            if (m_followed.size() >= 200) m_followed.erase(m_followed.begin());
            m_followed.push_back({edit, was, m_selection});
        }
        m_selection.activeRow = std::min(m_selection.activeRow, L.rows.count() - 1);
        m_selection.activeCol = std::min(m_selection.activeCol, L.cols.count() - 1);
    }
    // the scroll
    if (top >= 0) {
        const Axis &now = rows ? L.rows : L.cols;
        const qint64 by = now.position(top) + std::min(into, std::max<qint64>(0, now.size(top) - 1)) - now.position(frozen);
        if (rows) L.setScroll(L.scrollX(), by);
        else L.setScroll(by, L.scrollY());
    }
    // what is drawn again: from the line before the first that changed (it shares a border with it) to the end of the window; none of it when that is below the window, and all of the part that
    // scrolls when it is above the part in view. Things that are drawn from more than their own lines (merged ranges, rules of formatting, the borders of a copy) draw the whole window.
    QRect dirty;
    const QSize vp = viewport()->size();
    // (columns: a text that spills over empty cells to the left, right-aligned or centered, can change in cells left of the first column changed, so the whole window is drawn)
    const bool wholeWindow = hadExtra || !rows || mirrored() || m_breakView || L.merges.count() > 0 || m_sheet.hasConditionalFormats() || m_sheet.hasTableSkins() || m_copyBorder.row1 >= 0 || !m_marks.empty();
    if (wholeWindow) {
        dirty = QRect(QPoint(0, 0), vp);
    } else {
        // (the last shown line before the first changed: it shares a border with it, and hidden lines between have none)
        qint64 line = std::max<qint64>(0, first - 1);
        while (line > 0 && axis.isHidden(line)) --line;
        const PaneView body = L.pane(Pane::Body);
        const int edge = rows ? L.yOf(line) : L.xOf(line);
        const int bodyStart = rows ? body.rect.top() : body.rect.left();
        const int from = line < frozen ? edge : std::max(edge, bodyStart);
        if (rows && from < vp.height()) dirty = QRect(0, from, vp.width(), vp.height() - from);
        else if (!rows && from < vp.width()) dirty = QRect(from, 0, vp.width() - from, vp.height());
    }
    const int digits = m_headerDigits;
    updateHeaderWidth();
    if (digits != m_headerDigits) dirty = QRect(QPoint(0, 0), vp);   // (the numbers of the rows are wider or narrower: everything moves)
    L.setViewport(vp);
    updateScrollBars();
    if (m_overlay) m_overlay->layoutChanged();
    m_lastEditBand = dirty;
    if (!dirty.isEmpty()) viewport()->update(dirty);
    Q_EMIT viewChanged();
    if (hadExtra || !(m_selection == was)) Q_EMIT selectionChanged();
    startStats();
    return true;
}

void GridView::paintEvent(QPaintEvent *e)
{
    m_lastPaintRect = e->rect();
    m_paintedRegion += e->rect();

    m_paintedPixels += qint64(e->rect().width()) * e->rect().height();
    QElapsedTimer t;
    t.start();
    const qint64 cpu0 = jp::threadCpuMicros();
    QPainter p(viewport());
    m_painter->paint(&p, mirror(e->rect()), paintOptions());
    paintPageBreaks(&p, e->rect());
    paintOverlay(&p, e->rect());
    paintMarks(&p, e->rect());
    paintNotes(&p, e->rect());
    if (ComposingText::Look look; m_composing.active()) {
        if (const QRectF at = composingPlace(&look); at.isValid()) m_composing.paint(p, at, viewport()->rect(), look);
    }
    p.end();
    if (m_paintTimes.size() < 100000) {
        m_paintTimes.push_back(double(t.nsecsElapsed()) / 1e6);
        m_paintCpuTimes.push_back(double(jp::threadCpuMicros() - cpu0) / 1e3);
    }
    afterPaint();
}

// What the rules of conditional formatting left after a paint is done in slices between the paints, and what stopped one altogether is said once.
void GridView::afterPaint()
{
    const CondFormats &rules = m_sheet.conditional();
    if (rules.wantsMore() && !m_conditionalTimer.isActive()) m_conditionalTimer.start(0);
    const QString notice = rules.takeNotice();
    if (!notice.isEmpty()) Q_EMIT noticeRaised(notice);
}

void GridView::conditionalWork()
{
    CondFormats &rules = m_sheet.conditional();
    const bool more = rules.step(3000);
    // (what was shown plain while the figures were not ready is made again, and drawn again)
    m_sheet.invalidateLooks();
    viewport()->update();
    if (more) m_conditionalTimer.start(0);
}

void GridView::setPageBreaks(std::vector<PageBreakLine> rows, std::vector<PageBreakLine> cols)
{
    auto order = [](const PageBreakLine &a, const PageBreakLine &b) { return a.before < b.before; };
    std::stable_sort(rows.begin(), rows.end(), order);
    std::stable_sort(cols.begin(), cols.end(), order);
    m_breakRows = std::move(rows);
    m_breakCols = std::move(cols);
    viewport()->update();
}

// The lines are found by the rows and columns each part of the grid shows, so a sheet with a hundred thousand of them costs the few on the screen.
void GridView::paintPageBreaks(QPainter *p, const QRect &clip)
{
    if (m_breakView) paintBreakView(p, clip);
    if (m_breakRows.empty() && m_breakCols.empty()) return;
    const GridLayout &L = m_sheet.layout();
    const QColor ink = uiDark() ? QColor(0x7F, 0xA8, 0xFF) : QColor(0x1F, 0x3F, 0xA8);
    p->save();
    p->setRenderHint(QPainter::Antialiasing, false);
    for (const Pane pane : {Pane::Body, Pane::Left, Pane::Top, Pane::Corner}) {
        const PaneView pv = L.pane(pane);
        const QRect area = pv.rect & clip;
        if (pv.isEmpty() || area.isEmpty()) continue;
        const bool fr = pane == Pane::Corner || pane == Pane::Top, fc = pane == Pane::Corner || pane == Pane::Left;
        p->setClipRect(area);
        auto draw = [&](const PageBreakLine &line, bool horizontal) {
            QPen pen(ink, line.manual ? 2 : 1, line.manual ? Qt::SolidLine : Qt::DashLine);
            pen.setCosmetic(true);
            p->setPen(pen);
            if (horizontal) {
                const int y = L.yEdge(line.before, fr), x0 = L.xEdge(line.from, fc), x1 = L.xEdge(line.to + 1, fc);
                p->drawLine(x0, y, x1, y);
            } else {
                const int x = L.xEdge(line.before, fc), y0 = L.yEdge(line.from, fr), y1 = L.yEdge(line.to + 1, fr);
                p->drawLine(x, y0, x, y1);
            }
        };
        auto first = [](const std::vector<PageBreakLine> &v, qint64 at) {
            return std::lower_bound(v.begin(), v.end(), at, [](const PageBreakLine &l, qint64 value) { return l.before < value; });
        };
        for (auto it = first(m_breakRows, pv.firstRow); it != m_breakRows.end() && it->before <= pv.lastRow + 1; ++it) draw(*it, true);
        for (auto it = first(m_breakCols, pv.firstCol); it != m_breakCols.end() && it->before <= pv.lastCol + 1; ++it) draw(*it, false);
    }
    p->restore();
}

void GridView::resizeEvent(QResizeEvent *e)
{
    QAbstractScrollArea::resizeEvent(e);
    layoutChanged();
}

// What an input method (for Chinese, Japanese, and Korean, or accents made of two keys) finishes writing starts an entry in the cell; what it is still composing is drawn over the cell, in the cell's font.
void GridView::inputMethodEvent(QInputMethodEvent *e)
{
    if (m_composing.take(*e)) {
        if (!m_cellsEnabled) m_composing.clear();
        viewport()->update();
        updateMicroFocus(Qt::ImCursorRectangle);
    }
    if (m_cellsEnabled && !e->commitString().isEmpty()) Q_EMIT typingStarted(e->commitString());
    e->accept();
}

// The left edge of the active cell, and how its letters look.
QRectF GridView::composingPlace(ComposingText::Look *look) const
{
    const QRect cell = cellRect(m_selection.activeRow, m_selection.activeCol);
    if (!cell.isValid()) return QRectF();
    const quint32 row = quint32(m_selection.activeRow), col = quint32(m_selection.activeCol);
    const CellLook &l = m_sheet.looks().look(m_sheet.styleOf(row, col, m_sheet.cellAt(row, col)));
    look->font = QFont(l.family);
    look->font.setBold(l.bold);
    look->font.setItalic(l.italic);
    look->font.setPixelSize(std::max(1, int(std::lround(l.pointSize * 96.0 / 72.0 * m_sheet.layout().zoom()))));
    look->ink = QColor::fromRgb(l.textColor);
    return QRectF(cell.left() + 2, cell.top(), 1, cell.height());
}

QVariant GridView::inputMethodQuery(Qt::InputMethodQuery query) const
{
    if (query == Qt::ImEnabled) return true;
    if (ComposingText::Look look; query == Qt::ImCursorRectangle) {
        const QRectF at = composingPlace(&look);
        if (at.isValid()) return m_composing.caretRect(at, viewport()->rect(), look).translated(viewport()->pos()).toAlignedRect();
    }
    return QAbstractScrollArea::inputMethodQuery(query);
}

void GridView::focusInEvent(QFocusEvent *e)
{
    QAbstractScrollArea::focusInEvent(e);
}

void GridView::focusOutEvent(QFocusEvent *e)
{
    QAbstractScrollArea::focusOutEvent(e);
    if (m_composing.clear()) viewport()->update();
    if (m_noteKeys && e->reason() != Qt::PopupFocusReason && e->reason() != Qt::MenuBarFocusReason) endNoteKeys(false);   // (a box being moved with the keys is let go of when the keys go elsewhere)
}

// ---- the mouse

void GridView::dragTo(const QPoint &pos)
{
    if (m_drag == Drag::None) return;
    GridLayout &L = m_sheet.layout();
    const PaneView body = L.pane(Pane::Body);
    // a point outside the body is as far as the edge, and the view scrolls toward it
    QPoint p = pos;
    const QRect inner = body.rect.isEmpty() ? viewport()->rect() : body.rect;
    int scrollX = 0, scrollY = 0;
    if (pos.x() < inner.left()) scrollX = -1;
    else if (pos.x() > inner.right()) scrollX = 1;
    if (pos.y() < inner.top()) scrollY = -1;
    else if (pos.y() > inner.bottom()) scrollY = 1;
    const bool byRows = m_drag == Drag::Rows || (m_drag == Drag::Point && m_pointKind == PointSpan::Kind::Rows);
    const bool byColumns = m_drag == Drag::Columns || (m_drag == Drag::Point && m_pointKind == PointSpan::Kind::Columns);
    if (!byRows) p.setX(std::max(inner.left(), std::min(pos.x(), inner.right())));
    if (!byColumns) p.setY(std::max(inner.top(), std::min(pos.y(), inner.bottom())));
    if (scrollY && !byColumns) scrollRows(scrollY);
    if (scrollX && !byRows) scrollColumns(scrollX);
    const Hit h = L.hit(p);
    Navigator nav(&L, m_nav.get());
    if (m_drag == Drag::Fill && h.kind == Hit::Kind::Cell) {
        // along one row or one column: the way the cell under the mouse is farthest from the block
        const GridRange &src = m_fillSource;
        const qint64 down = h.row > src.row2 ? h.row - src.row2 : 0, up = h.row < src.row1 ? src.row1 - h.row : 0;
        const qint64 right = h.col > src.col2 ? h.col - src.col2 : 0, left = h.col < src.col1 ? src.col1 - h.col : 0;
        const qint64 most = std::max({down, up, right, left});
        GridRange extent = src;
        if (most > 0) {
            if (down == most) extent.row2 = h.row;
            else if (up == most) extent.row1 = h.row;
            else if (right == most) extent.col2 = h.col;
            else extent.col1 = h.col;
        }
        if (!(extent == m_fillExtent)) {
            m_fillExtent = extent;
            viewport()->update();
        }
    } else if (m_drag == Drag::MoveCells && h.kind == Hit::Kind::Cell) {
        constexpr qint64 kRows = jp::office::sheet::kMaxRows, kCols = jp::office::sheet::kMaxColumns;
        const GridRange &src = m_moveSource;
        const qint64 dRow = std::clamp(h.row - m_pressRow, -src.row1, kRows - 1 - src.row2), dCol = std::clamp(h.col - m_pressCol, -src.col1, kCols - 1 - src.col2);
        const GridRange to{src.row1 + dRow, src.col1 + dCol, src.row2 + dRow, src.col2 + dCol};
        if (!(to == m_moveTarget)) {
            m_moveTarget = to;
            viewport()->update();
        }
    } else if ((m_drag == Drag::MarkMove || m_drag == Drag::MarkResize) && h.kind == Hit::Kind::Cell && m_pointAdjuster) {
        GridRange r = m_markFrom;
        constexpr qint64 kRows = jp::office::sheet::kMaxRows, kCols = jp::office::sheet::kMaxColumns;
        if (m_drag == Drag::MarkMove) {
            const qint64 dRow = std::clamp(h.row - m_pointRow, -r.row1, kRows - 1 - r.row2), dCol = std::clamp(h.col - m_pointCol, -r.col1, kCols - 1 - r.col2);
            r = GridRange{r.row1 + dRow, r.col1 + dCol, r.row2 + dRow, r.col2 + dCol};
        } else {
            r = GridRange{std::min(r.row1, h.row), std::min(r.col1, h.col), std::max(r.row1, h.row), std::max(r.col1, h.col)};
        }
        if (!(r == m_pointLast)) {
            m_pointLast = r;
            m_pointAdjuster(m_markId, r, false);
        }
    } else if (m_drag == Drag::Point) {
        const bool here = m_pointKind == PointSpan::Kind::Cells ? h.kind == Hit::Kind::Cell : m_pointKind == PointSpan::Kind::Rows ? h.row >= 0 : h.col >= 0;
        if (here && m_pointer) {
            PointSpan span;
            span.kind = m_pointKind;
            span.range = GridRange{std::min(m_pointRow, h.row), std::min(m_pointCol, h.col), std::max(m_pointRow, h.row), std::max(m_pointCol, h.col)};
            if (span.kind == PointSpan::Kind::Cells) span.range = nav.expanded(span.range);
            if (!(span.range == m_pointLast)) {
                m_pointLast = span.range;
                m_pointer(span, false, Qt::NoModifier);
            }
        }
    } else if (m_drag == Drag::Cells && h.kind == Hit::Kind::Cell) setSelectionInternal(nav.extendTo(m_selection, h.row, h.col), false);
    else if (m_drag == Drag::Rows && h.row >= 0) setSelectionInternal(nav.extendRows(m_selection, h.row), false);
    else if (m_drag == Drag::Columns && h.col >= 0) setSelectionInternal(nav.extendColumns(m_selection, h.col), false);
    if (scrollX || scrollY) {
        if (!m_autoScroll.isActive()) m_autoScroll.start();
    } else {
        m_autoScroll.stop();
    }
}

void GridView::mousePressEvent(QMouseEvent *e)
{
    m_composing.finish();
    if (m_endMode) {
        // (a click ends End mode, as any other key does)
        m_endMode = false;
        Q_EMIT endModeChanged(false);
    }
    if (e->button() == Qt::LeftButton && m_pointGuard && m_cellsEnabled && !m_breakView) {
        const Hit pointed = m_sheet.layout().hit(mirror(e->pos()));
        if (pointed.kind == Hit::Kind::Cell && m_pointGuard(pointed.row, pointed.col)) return;
    }
    if (e->button() == Qt::LeftButton && m_pointAdjuster && !m_pointMarks.empty() && m_cellsEnabled && !m_breakView) {
        const QPoint lp = mirror(e->pos());
        int index = -1;
        bool corner = false;
        const Hit at = m_sheet.layout().hit(lp);
        if (at.kind == Hit::Kind::Cell && markGrab(lp, &index, &corner)) {
            m_drag = corner ? Drag::MarkResize : Drag::MarkMove;
            m_pointLast = GridRange{-1, -1, -1, -1};
            m_markId = m_pointMarks[size_t(index)].id;
            m_markFrom = m_pointMarks[size_t(index)].range;
            m_pointRow = at.row;
            m_pointCol = at.col;
            m_lastMouse = lp;
            return;
        }
    }
    if (e->button() == Qt::LeftButton && m_pointer && m_cellsEnabled && !m_breakView) {
        const QPoint lp = mirror(e->pos());
        bool column = false;
        qint64 index = -1;
        const Hit pointed = m_sheet.layout().hit(lp);
        if (!borderAtInLayout(lp, &column, &index) && (pointed.kind == Hit::Kind::Cell || pointed.kind == Hit::Kind::RowHeader || pointed.kind == Hit::Kind::ColumnHeader)) {
            PointSpan span;
            span.kind = pointed.kind == Hit::Kind::Cell ? PointSpan::Kind::Cells : pointed.kind == Hit::Kind::RowHeader ? PointSpan::Kind::Rows : PointSpan::Kind::Columns;
            const qint64 row = std::max<qint64>(0, pointed.row), col = std::max<qint64>(0, pointed.col);
            span.range = GridRange{row, col, row, col};
            if (span.kind == PointSpan::Kind::Cells) span.range = Navigator(&m_sheet.layout(), m_nav.get()).expanded(span.range);   // (a merged range is one cell)
            if (m_pointer(span, true, e->modifiers())) {
                m_drag = Drag::Point;
                m_pointLast = span.range;
                m_pointKind = span.kind;
                m_pointRow = row;
                m_pointCol = col;
                m_lastMouse = lp;
                return;
            }
        }
    }
    if (e->button() == Qt::LeftButton && m_clickGuard && !m_clickGuard()) return;
    setFocus(Qt::MouseFocusReason);
    if (e->button() == Qt::LeftButton && m_cellsEnabled && !m_breakView) {
        const int bar = splitBarAt(mirror(e->pos()));
        if (bar != 0) {
            m_drag = Drag::SplitBar;
            m_splitDragCols = bar & 1;
            m_splitDragRows = bar & 2;
            return;
        }
    }
    if (m_breakView && e->button() == Qt::LeftButton && m_cellsEnabled && breakPress(mirror(e->pos()))) return;
    if (overlayContext(e) || overlayPress(e) || !m_cellsEnabled) return;
    m_jump.reset();
    const GridLayout &L = m_sheet.layout();
    const QPoint lp = mirror(e->pos());
    const Hit h = L.hit(lp);
    Navigator nav(&m_sheet.layout(), m_nav.get());
    const bool shift = e->modifiers() & Qt::ShiftModifier, ctrl = e->modifiers() & Qt::ControlModifier;
    if (e->button() == Qt::RightButton) {
        // a right click inside the selection keeps it; outside, it selects what is under it
        const auto inAnyRange = [&] {
            for (const GridRange &r : allRanges())
                if (r.contains(h.row, h.col)) return true;
            return false;
        };
        if (h.kind == Hit::Kind::Cell && !inAnyRange()) setSelectionInternal(nav.click(h.row, h.col));
        else if (h.kind == Hit::Kind::RowHeader && !((m_selection.whole == Selection::Whole::Rows || m_selection.whole == Selection::Whole::All) && h.row >= m_selection.range.row1 && h.row <= m_selection.range.row2)) setSelectionInternal(nav.selectRows(h.row, h.row));
        else if (h.kind == Hit::Kind::ColumnHeader && !((m_selection.whole == Selection::Whole::Columns || m_selection.whole == Selection::Whole::All) && h.col >= m_selection.range.col1 && h.col <= m_selection.range.col2)) setSelectionInternal(nav.selectColumns(h.col, h.col));
        Q_EMIT contextMenuRequested(e->globalPosition().toPoint());
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    if (headerButtonPress(lp)) return;
    if (errorCornerPress(lp)) return;
    if (noteBoxPress(lp, e->modifiers())) return;
    if (dropDownRectInLayout().contains(lp)) {
        Q_EMIT dropDownRequested();
        return;
    }
    bool borderColumn = false;
    qint64 borderIndex = -1;
    if (borderAtInLayout(lp, &borderColumn, &borderIndex)) {
        const GridLayout &LL = m_sheet.layout();
        m_drag = Drag::Resize;
        m_resizeColumn = borderColumn;
        m_resizeIndex = borderIndex;
        m_resizeFrom = borderColumn ? lp.x() : lp.y();
        m_resizeSize0 = m_resizeSize = borderColumn ? LL.cols.size(borderIndex) : LL.rows.size(borderIndex);
        m_resizeEdge = borderColumn ? LL.xEdge(borderIndex + 1, borderIndex < LL.frozenCols()) : LL.yEdge(borderIndex + 1, borderIndex < LL.frozenRows());
        m_lastMouse = lp;
        viewport()->update();
        return;
    }
    if (fillHandleRectInLayout().contains(lp)) {
        m_drag = Drag::Fill;
        m_fillSource = m_fillExtent = m_selection.range;
        m_fillCtrl = e->modifiers() & Qt::ControlModifier;
        m_lastMouse = lp;
        return;
    }
    m_shiftBorder = false;
    if (h.kind == Hit::Kind::Cell && m_cellsEnabled && m_dragEditing && !(e->modifiers() & Qt::AltModifier) && h.row >= m_selection.range.row1 && h.row <= m_selection.range.row2
        && h.col >= m_selection.range.col1 && h.col <= m_selection.range.col2 && selectionBorderAtInLayout(lp)) {
        if (!shift) {
            m_drag = Drag::MoveCells;
            m_moveSource = m_moveTarget = m_selection.range;
            m_moveCopy = e->modifiers() & Qt::ControlModifier;
            m_moveInsert = false;
            m_pressRow = h.row;
            m_pressCol = h.col;
            m_lastMouse = lp;
            return;
        }
        // (Shift on the border: a click extends the selection as anywhere else; a move past the drag distance turns it into a block dragged to be put between cells, see mouseMoveEvent)
        m_shiftBorder = !ctrl;
        m_shiftSelection = m_selection;
        m_shiftExtra = m_extra;
        m_shiftFrom = lp;
    }
    switch (h.kind) {
    case Hit::Kind::Cell:
        m_drag = Drag::Cells;   // (before the selection is set: it is settled when the button is let go)
        m_pressRow = h.kind == Hit::Kind::Cell ? h.row : -1;
        m_pressCol = h.kind == Hit::Kind::Cell ? h.col : -1;
        addingPress(ctrl && !shift, [&] { setSelectionInternal(shift ? nav.extendTo(m_selection, h.row, h.col) : nav.click(h.row, h.col), false); });
        break;
    case Hit::Kind::RowHeader:
        m_drag = Drag::Rows;
        addingPress(ctrl && !shift, [&] { setSelectionInternal(shift ? nav.extendRows(m_selection, h.row) : nav.selectRows(h.row, h.row), false); });
        break;
    case Hit::Kind::ColumnHeader:
        m_drag = Drag::Columns;
        addingPress(ctrl && !shift, [&] { setSelectionInternal(shift ? nav.extendColumns(m_selection, h.col) : nav.selectColumns(h.col, h.col), false); });
        break;
    case Hit::Kind::Corner: setSelectionInternal(nav.selectAll(m_selection), false); break;
    case Hit::Kind::None: break;
    }
    m_lastMouse = lp;
}

// A press that selects: with `add`, the range that was selected stays selected, and the drag makes one more (the press inside the one that is selected adds nothing).
void GridView::addingPress(bool add, const std::function<void()> &select)
{
    if (!add) {
        select();
        return;
    }
    const GridRange was = m_selection.range;
    std::vector<GridRange> kept = m_extra;
    m_adding = true;
    select();
    m_extra = std::move(kept);
    if (!(m_selection.range == was) && std::find(m_extra.begin(), m_extra.end(), was) == m_extra.end()) m_extra.push_back(was);
    viewport()->update();
    Q_EMIT selectionChanged();
    startStats();
}

void GridView::moveSplitBar(const QPoint &lp)
{
    // (a bar stays clear of both edges of its part, so that each side keeps room for a row or a column)
    GridLayout &L = m_sheet.layout();
    const double z = L.zoom();
    const qint64 room = qint64(std::max(0, viewport()->width() - L.headerWidth()) / z) - 24, roomY = qint64(std::max(0, viewport()->height() - L.headerHeight()) / z) - 24;
    const qint64 w = m_splitDragCols ? std::clamp<qint64>(qint64(std::lround((lp.x() - L.headerWidth()) / z)), 24, std::max<qint64>(24, room)) : L.splitWidth();
    const qint64 h = m_splitDragRows ? std::clamp<qint64>(qint64(std::lround((lp.y() - L.headerHeight()) / z)), 12, std::max<qint64>(12, roomY)) : L.splitHeight();
    if (w != L.splitWidth() || h != L.splitHeight()) {
        L.setSplit(w, h);
        layoutChanged();   // (the window is told once, when the bar is let go)
    }
}

void GridView::mouseMoveEvent(QMouseEvent *e)
{
    if (m_drag == Drag::None && overlayMove(e)) return;
    const QPoint lp = mirror(e->pos());
    if (breakMove(lp)) return;
    m_lastMouse = lp;
    if (m_drag == Drag::SplitBar) {
        moveSplitBar(lp);
        return;
    }
    if (m_drag == Drag::NoteMove || m_drag == Drag::NoteResize) {
        noteBoxDrag(lp);
        return;
    }
    if (m_shiftBorder && m_drag == Drag::Cells && (lp - m_shiftFrom).manhattanLength() >= QApplication::startDragDistance()) {
        // the press was Shift on the selection's border and the pointer has moved: the selection goes back to what it was, and the block is dragged to be put between the cells
        m_shiftBorder = false;
        m_extra = m_shiftExtra;
        setSelectionInternal(m_shiftSelection, false);
        m_drag = Drag::MoveCells;
        m_moveSource = m_moveTarget = m_selection.range;
        m_moveCopy = false;
        m_moveInsert = true;
    }
    if (m_drag == Drag::Resize) {
        const int at = m_resizeColumn ? lp.x() : lp.y();
        m_resizeSize = std::clamp(m_resizeSize0 + int(std::lround((at - m_resizeFrom) / m_sheet.layout().zoom())), 0, Axis::kMaxSize);
        viewport()->update();
        return;
    }
    if (e->buttons() & Qt::LeftButton) {
        dragTo(lp);
        return;
    }
    bool column = false;
    qint64 index = -1;
    if (const int bar = splitBarAt(lp)) {
        viewport()->setCursor(bar == 3 ? Qt::SizeAllCursor : bar == 1 ? Qt::SplitHCursor : Qt::SplitVCursor);
        return;
    }
    if (m_breakView) {
        const BreakGrab g = breakGrabAt(e->pos());
        if (g.kind != BreakGrab::Kind::None) {
            const bool vertical = g.kind == BreakGrab::Kind::Line ? g.column : g.side >= 2;
            viewport()->setCursor(vertical ? Qt::SizeHorCursor : Qt::SizeVerCursor);
            return;
        }
    }
    int markIndex = -1;
    bool markCorner = false;
    if (m_pointAdjuster && !m_pointMarks.empty() && markGrab(lp, &markIndex, &markCorner)) viewport()->setCursor(markCorner ? Qt::SizeFDiagCursor : Qt::SizeAllCursor);
    else if (borderAtInLayout(lp, &column, &index)) viewport()->setCursor(column ? Qt::SplitHCursor : Qt::SplitVCursor);
    else viewport()->setCursor(fillHandleRectInLayout().contains(lp) ? Qt::CrossCursor : m_cellsEnabled && selectionBorderAtInLayout(lp) ? Qt::SizeAllCursor : Qt::ArrowCursor);
    const Hit over = m_sheet.layout().hit(lp);
    const qint64 hr = over.kind == Hit::Kind::Cell ? over.row : -1, hc = over.kind == Hit::Kind::Cell ? over.col : -1;
    if (hr != m_hoverRow || hc != m_hoverCol) {
        m_hoverRow = hr;
        m_hoverCol = hc;
        Q_EMIT hoverCellChanged(hr, hc);
    }
}

void GridView::leaveEvent(QEvent *e)
{
    QAbstractScrollArea::leaveEvent(e);
    if (m_hoverRow >= 0) {
        m_hoverRow = m_hoverCol = -1;
        Q_EMIT hoverCellChanged(-1, -1);
    }
}

int GridView::splitBarAt(const QPoint &p) const
{
    const GridLayout &L = m_sheet.layout();
    if (!L.isSplit()) return 0;
    const int bx = L.splitBarX(), by = L.splitBarY();
    const bool v = bx >= 0 && std::abs(p.x() - bx) <= 3 && p.y() >= L.headerHeight(), h = by >= 0 && std::abs(p.y() - by) <= 3 && p.x() >= L.headerWidth();
    return (v ? 1 : 0) | (h ? 2 : 0);
}

bool GridView::borderAtInLayout(const QPoint &p, bool *column, qint64 *index) const
{
    if (!m_headings) return false;
    const GridLayout &L = m_sheet.layout();
    constexpr int kGrab = 4;
    const bool inColumns = p.y() >= 0 && p.y() < L.headerHeight() && p.x() >= L.headerWidth();
    const bool inRows = p.x() >= 0 && p.x() < L.headerWidth() && p.y() >= L.headerHeight();
    if (!inColumns && !inRows) return false;
    // the columns (rows) a few pixels either side of the point: the one whose end is near it
    for (const int d : {0, -kGrab, kGrab}) {
        const QPoint q = inColumns ? QPoint(p.x() + d, p.y()) : QPoint(p.x(), p.y() + d);
        const Hit h = L.hit(q);
        const qint64 at = inColumns ? (h.kind == Hit::Kind::ColumnHeader ? h.col : -1) : (h.kind == Hit::Kind::RowHeader ? h.row : -1);
        if (at < 0) continue;
        const int edge = inColumns ? L.xEdge(at + 1, at < L.frozenCols()) : L.yEdge(at + 1, at < L.frozenRows());
        const int here = inColumns ? p.x() : p.y();
        if (std::abs(here - edge) <= kGrab) {
            *column = inColumns;
            *index = at;
            return true;
        }
    }
    return false;
}

void GridView::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_drag == Drag::None && overlayRelease(e)) return;
    if (m_drag == Drag::SplitBar) {
        m_drag = Drag::None;
        Q_EMIT splitChanged();
        return;
    }
    if (breakRelease()) return;
    if (m_drag == Drag::NoteMove || m_drag == Drag::NoteResize) {
        noteBoxRelease();
        return;
    }
    if (m_drag == Drag::Resize) {
        m_drag = Drag::None;
        viewport()->update();
        if (m_resizeSize != m_resizeSize0) Q_EMIT resizeRequested(m_resizeColumn, m_resizeIndex, m_resizeSize);
        return;
    }
    if (m_drag == Drag::Point) {
        m_drag = Drag::None;
        m_autoScroll.stop();
        return;
    }
    if (m_drag == Drag::MarkMove || m_drag == Drag::MarkResize) {
        m_drag = Drag::None;
        m_autoScroll.stop();
        if (m_pointAdjuster) m_pointAdjuster(m_markId, m_markFrom, true);   // (the block it was: the window keeps what the last move wrote, and takes the focus back)
        return;
    }
    if (m_drag == Drag::MoveCells) {
        const GridRange source = m_moveSource, target = m_moveTarget;
        const bool copy = m_moveCopy || (e && (e->modifiers() & Qt::ControlModifier));
        const qint64 pressRow = m_pressRow, pressCol = m_pressCol;
        m_drag = Drag::None;
        m_autoScroll.stop();
        viewport()->update();
        const bool insert = m_moveInsert && !copy;
        m_moveInsert = false;
        if (!insert && e && (e->modifiers() & Qt::AltModifier) && m_altDrop && m_altDrop(source, copy, e->globalPosition().toPoint())) {
            m_pressRow = m_pressCol = -1;
            return;
        }
        if (!(target == source)) {
            if (insert) Q_EMIT moveInsertRequested(source, target);
            else Q_EMIT moveRequested(source, target, copy);
        } else {
            // (not moved: a click on the border changes nothing, and a selection of several cells stays)
            (void)pressRow;
            (void)pressCol;
        }
        m_pressRow = m_pressCol = -1;
        return;
    }
    m_adding = false;
    const bool fill = m_drag == Drag::Fill;
    const bool selecting = m_drag == Drag::Cells || m_drag == Drag::Rows || m_drag == Drag::Columns;
    const bool clicking = m_drag == Drag::Cells && e && e->button() == Qt::LeftButton && m_pressRow >= 0;
    const GridRange source = m_fillSource, extent = m_fillExtent;
    const bool ctrl = m_fillCtrl || (e && (e->modifiers() & Qt::ControlModifier));
    m_drag = Drag::None;
    m_autoScroll.stop();
    if (fill) {
        viewport()->update();
        if (!(extent == source)) Q_EMIT fillRequested(source, extent, ctrl);
    }
    if (selecting) Q_EMIT selectionSettled();
    if (clicking) {
        const Hit up = m_sheet.layout().hit(mirror(e->pos()));
        if (up.kind == Hit::Kind::Cell && up.row == m_pressRow && up.col == m_pressCol) Q_EMIT cellClicked(up.row, up.col, e->modifiers());
    }
    m_pressRow = m_pressCol = -1;
}

QRect GridView::fillHandleRect() const { return mirror(fillHandleRectInLayout()); }

bool GridView::selectionBorderAtInLayout(const QPoint &lp) const
{
    if (m_selection.whole != Selection::Whole::None || !m_extra.empty() || fillHandleRectInLayout().contains(lp)) return false;   // (several ranges are not moved or filled by their border)
    const GridRange &r = m_selection.range;
    const QRect a = cellRectInLayout(r.row1, r.col1), b = cellRectInLayout(r.row2, r.col2);
    if (a.isEmpty() || b.isEmpty()) return false;   // (a corner of it is out of view: not grabbed)
    const QRect rect = a.united(b);
    // (the border line itself: the two pixels inside the edge of the block and the one the gridline takes outside it; a press a little off it selects as ever)
    return rect.adjusted(-1, -1, 1, 1).contains(lp) && !rect.adjusted(2, 2, -2, -2).contains(lp);
}

QRect GridView::fillHandleRectInLayout() const
{
    if (!m_dragEditing || m_selection.whole != Selection::Whole::None || !m_extra.empty()) return QRect();
    const QRect corner = cellRectInLayout(m_selection.range.row2, m_selection.range.col2);
    if (corner.isEmpty()) return QRect();
    return QRect(corner.right() - 4, corner.bottom() - 4, 9, 9);
}

void GridView::setDropDownCell(qint64 row, qint64 col)
{
    if (row == m_dropRow && col == m_dropCol) return;
    m_dropRow = row;
    m_dropCol = col;
    viewport()->update();
}

QRect GridView::dropDownCellRect() const { return mirror(m_dropRow < 0 ? QRect() : cellRectInLayout(m_dropRow, m_dropCol)); }

QRect GridView::dropDownRect() const { return mirror(dropDownRectInLayout()); }

QRect GridView::dropDownRectInLayout() const
{
    if (m_dropRow < 0 || m_dropRow != m_selection.activeRow || m_dropCol != m_selection.activeCol) return QRect();
    const QRect cell = m_dropRow < 0 ? QRect() : cellRectInLayout(m_dropRow, m_dropCol);
    if (cell.isEmpty() || cell.width() < 30 || cell.height() < 12) return QRect();
    const int size = std::min(cell.height() - 2, 17);
    return QRect(cell.right() - size, cell.bottom() - size, size, size);
}

void GridView::setCopyBorder(const GridRange &range)
{
    m_copyBorder = range;
    m_copyPhase = 0;
    m_copyTimer.start();
    viewport()->update();
}

void GridView::clearCopyBorder()
{
    if (!hasCopyBorder()) return;
    m_copyBorder = GridRange{-1, -1, -1, -1};
    m_copyTimer.stop();
    viewport()->update();
}

int GridView::headerAtGlobal(const QPoint &globalPos) const
{
    const Hit h = m_sheet.layout().hit(mirror(viewport()->mapFromGlobal(globalPos)));
    return h.kind == Hit::Kind::ColumnHeader ? 1 : h.kind == Hit::Kind::RowHeader ? 2 : 0;
}

void GridView::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (overlayDoubleClick(e)) return;
    if (e->button() != Qt::LeftButton || !m_cellsEnabled) return;
    bool column = false;
    qint64 index = -1;
    const QPoint lp = mirror(e->pos());
    if (const int bar = splitBarAt(lp)) {
        m_drag = Drag::None;
        removeSplit(bar & 2, bar & 1);
        return;
    }
    if (borderAtInLayout(lp, &column, &index)) {
        m_drag = Drag::None;
        Q_EMIT fitRequested(column, index);
        return;
    }
    if (m_selection.whole == Selection::Whole::None && fillHandleRectInLayout().contains(lp)) {
        m_drag = Drag::None;
        Q_EMIT fillHandleDoubleClicked(m_selection.range);
        return;
    }
    const Hit h = m_sheet.layout().hit(lp);
    if (h.kind == Hit::Kind::Cell && !(m_doubleClickGuard && m_doubleClickGuard())) Q_EMIT editRequested();
}

QRect GridView::cellRect(qint64 row, qint64 col) const { return mirror(cellRectInLayout(row, col)); }

QRect GridView::cellRectInLayout(qint64 row, qint64 col, QRect *whole, QRect *part) const
{
    const GridLayout &L = m_sheet.layout();
    GridRange r{row, col, row, col};
    const int m = row >= 0 && col >= 0 ? L.merges.at(quint32(row), quint32(col)) : -1;
    if (m >= 0) {
        const jp::office::sheet::CellRange &range = L.merges.range(m);
        r = GridRange{qint64(range.row1), qint64(range.col1), qint64(range.row2), qint64(range.col2)};
    }
    for (Pane p : {Pane::Corner, Pane::Top, Pane::Left, Pane::Body}) {
        const PaneView v = L.pane(p);
        if (v.isEmpty() || row < v.firstRow || row > v.lastRow || col < v.firstCol || col > v.lastCol) continue;
        const QRect rect = L.rangeRectIn(p, r.row1, r.col1, r.row2, r.col2);
        if (whole) *whole = rect;
        if (part) *part = v.rect;
        return rect & v.rect;
    }
    return QRect();
}

void GridView::moveAfterEnter(bool up)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.enter(m_selection, up));
}

void GridView::moveAfterTab(bool back)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.tab(m_selection, back));
}

void GridView::moveAfterArrow(int dRow, int dCol)
{
    Navigator nav(&m_sheet.layout(), m_nav.get());
    setSelectionInternal(nav.move(m_selection, dRow, dCol, false));
}

void GridView::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        const int steps = e->angleDelta().y() / 120;
        if (steps != 0) setZoom(std::round((zoom() + steps * 0.1) * 10) / 10);
        e->accept();
        return;
    }
    if (m_overlay) {
        // (an object that scrolls inside itself, a slicer, takes the wheel over it, by the amount of the turn: a notch is 120 of the angle or 40 pixels)
        const double notches = !e->pixelDelta().isNull() ? e->pixelDelta().y() / 40.0 : e->angleDelta().y() / 120.0;
        if (notches != 0 && m_overlay->wheel(mirror(e->position().toPoint()), m_sheet.layout(), notches)) {
            e->accept();
            return;
        }
    }
    const double z = zoom();
    // over the top part (or the left part) of a split a turn of the wheel moves that part alone
    const GridLayout &L = m_sheet.layout();
    const Hit over = L.isSplit() ? L.hit(mirror(e->position().toPoint())) : Hit();
    const bool topPart = L.splitHeight() > 0 && over.kind == Hit::Kind::Cell && (over.pane == Pane::Corner || over.pane == Pane::Top);
    const bool leftPart = L.splitWidth() > 0 && over.kind == Hit::Kind::Cell && (over.pane == Pane::Corner || over.pane == Pane::Left);
    auto stepsOf = [&](double pixels) {
        const int n = int(std::lround(pixels / z / std::max(1, L.rows.defaultSize())));
        return n != 0 ? n : pixels > 0 ? 1 : pixels < 0 ? -1 : 0;
    };
    if (!e->pixelDelta().isNull()) {
        if (!topPart && !leftPart) {
            scrollTo(m_sheet.layout().scrollX() + (mirrored() ? 1 : -1) * qint64(std::lround(e->pixelDelta().x() / z)), m_sheet.layout().scrollY() - qint64(std::lround(e->pixelDelta().y() / z)));
        } else {
            const int dy = e->pixelDelta().y(), dx = e->pixelDelta().x();
            if (topPart && dy != 0) scrollSplitPart(true, -stepsOf(dy));
            else if (dy != 0) scrollTo(L.scrollX(), L.scrollY() - qint64(std::lround(dy / z)));
            if (leftPart && dx != 0) scrollSplitPart(false, (mirrored() ? 1 : -1) * stepsOf(dx));
            else if (dx != 0) scrollTo(L.scrollX() + (mirrored() ? 1 : -1) * qint64(std::lround(dx / z)), L.scrollY());
        }
    } else {
        const int steps = e->angleDelta().y() / 120;
        const int across = e->angleDelta().x() / 120;
        const bool sideways = (e->modifiers() & Qt::ShiftModifier) && steps != 0;
        if (sideways) {
            if (leftPart) scrollSplitPart(false, -steps * 3);
            else scrollColumns(-steps * 3);
        } else if (steps != 0) {
            if (topPart) scrollSplitPart(true, -steps * 3);
            else scrollRows(-steps * 3);
        }
        if (across != 0) {
            if (leftPart) scrollSplitPart(false, (mirrored() ? across : -across) * 3);
            else scrollColumns((mirrored() ? across : -across) * 3);
        }
    }
    e->accept();
}

// ---- the keys

bool GridView::keyBeginsAnEntry(Qt::KeyboardModifiers m, const QString &text, bool macKeyboard)
{
    const bool ctrl = m & Qt::ControlModifier, alt = m & Qt::AltModifier, meta = m & Qt::MetaModifier;
    // (on a Mac, Qt gives Cmd as Control and Ctrl as Meta, and Option alone gives the characters of the layout's second level: é, @, a bracket; Cmd or Ctrl with anything is a shortcut.
    // Elsewhere AltGr arrives as Ctrl and Alt together, and Alt alone is a shortcut)
    const bool characterKey = macKeyboard ? !ctrl && !meta : ((ctrl && alt && !meta) || (!ctrl && !alt && !meta));
    return characterKey && !text.isEmpty() && text.front().isPrint();
}

void GridView::keyPressEvent(QKeyEvent *e)
{
    if (m_overlay && m_overlay->key(e)) {
        e->accept();
        return;
    }
    // The menu of the picked object from the keyboard (the cells' own menu comes from the platform's request); a view with its cells off (a chart sheet) has the objects' menu all the same.
    if (m_overlay && (e->key() == Qt::Key_Menu || (e->key() == Qt::Key_F10 && e->modifiers() == Qt::ShiftModifier))) {
        QPoint at;
        if (m_overlay->menuPointOfPicked(&at) && m_overlay->contextMenu(mirror(at), viewport()->mapToGlobal(at), m_sheet.layout())) {
            e->accept();
            return;
        }
    }
    if (!m_cellsEnabled) {
        e->ignore();
        return;
    }
    if (m_noteKeys && noteKeyPress(e)) {
        e->accept();
        return;
    }
    const bool shift = e->modifiers() & Qt::ShiftModifier, ctrl = e->modifiers() & Qt::ControlModifier;
    const bool plain = !(e->modifiers() & (Qt::AltModifier | Qt::MetaModifier));
    // End mode: the key End, then an arrow goes to the edge of the data (any other key ends the mode)
    if (m_endMode && e->key() != Qt::Key_Shift && e->key() != Qt::Key_Control) {
        const int endRow = e->key() == Qt::Key_Up ? -1 : e->key() == Qt::Key_Down ? 1 : 0;
        const int endCol = e->key() == Qt::Key_Left ? (mirrored() ? 1 : -1) : e->key() == Qt::Key_Right ? (mirrored() ? -1 : 1) : 0;
        m_endMode = false;
        Q_EMIT endModeChanged(false);
        if ((endRow || endCol) && plain && !ctrl) {
            startJump(endRow, endCol, shift);
            e->accept();
            return;
        }
        if (e->key() == Qt::Key_End) {
            e->accept();   // (End again turns it off)
            return;
        }
    }
    if (m_jump) {
        // any key ends a search for the edge that is still going
        m_jump.reset();
        if (e->key() == Qt::Key_Escape) return;
    }
    if (e->key() == Qt::Key_Down && (e->modifiers() & Qt::AltModifier)) {   // (a cell with no list of its own: the window may offer the words of its column)
        Q_EMIT dropDownRequested();
        return;
    }
    if (e->key() == Qt::Key_Escape && hasCopyBorder()) {
        clearCopyBorder();
        Q_EMIT copyBorderCleared();
        return;
    }
    Navigator nav(&m_sheet.layout(), m_nav.get());
    auto go = [&](const Selection &s) { setSelectionInternal(s); };
    // a character that prints starts an entry
    auto typed = [&]() {
#ifdef Q_OS_MACOS
        constexpr bool kMacKeyboard = true;
#else
        constexpr bool kMacKeyboard = false;
#endif
        if (!keyBeginsAnEntry(e->modifiers(), e->text(), kMacKeyboard)) return false;
        Q_EMIT typingStarted(e->text());
        e->accept();
        return true;
    };
    if (plain && !ctrl) {
        if (e->key() == Qt::Key_F2 && !shift) {
            Q_EMIT editRequested();
            e->accept();
            return;
        }
        if (e->key() == Qt::Key_Delete) {
            Q_EMIT clearRequested();
            e->accept();
            return;
        }
        if (e->key() == Qt::Key_Backspace) {
            Q_EMIT typingStarted(QString());
            e->accept();
            return;
        }
    }
    int dRow = 0, dCol = 0;
    switch (e->key()) {
    case Qt::Key_Left: dCol = mirrored() ? 1 : -1; break;   // (in a sheet that reads right to left the next column is to the left)
    case Qt::Key_Right: dCol = mirrored() ? -1 : 1; break;
    case Qt::Key_Up: dRow = -1; break;
    case Qt::Key_Down: dRow = 1; break;
    default: break;
    }
    if ((dRow || dCol) && plain) {
        if (ctrl) startJump(dRow, dCol, shift);
        else go(nav.move(m_selection, dRow, dCol, shift));
        e->accept();
        return;
    }
    if (!plain) {
        // (AltGr is Ctrl and Alt together, and Option alone on a Mac: a character of the second level starts an entry; the other keys with Alt or Meta are shortcuts)
        // (with Ctrl and Alt, the key's own letter or digit as the text is a shortcut pressed as keys, not the character of the second level, which is another one)
        const QString text = e->text();
        const int k = e->key();
        const bool ownCharacter = ctrl && (e->modifiers() & Qt::AltModifier) && text.size() == 1 && ((k >= Qt::Key_A && k <= Qt::Key_Z) || (k >= Qt::Key_0 && k <= Qt::Key_9)) && text.front().toUpper() == QChar(k);
        if (ownCharacter || !typed()) QAbstractScrollArea::keyPressEvent(e);
        return;
    }
    switch (e->key()) {
    case Qt::Key_Home: go(nav.home(m_selection, ctrl, shift)); break;
    case Qt::Key_End:
        if (ctrl) {
            go(nav.end(m_selection, shift));
        } else {
            m_endMode = true;
            Q_EMIT endModeChanged(true);
            e->accept();
        }
        return;
    case Qt::Key_PageDown:
    case Qt::Key_PageUp: {
        // a screen of rows: the sheet goes that far, and the cursor with it (it stays where it was in the window)
        const int direction = e->key() == Qt::Key_PageDown ? 1 : -1, rows = wholeRowsInView();
        scrollRows(direction * rows);
        go(nav.page(m_selection, direction, rows, shift));
        break;
    }
    case Qt::Key_Tab: go(nav.tab(m_selection, false)); break;
    case Qt::Key_Backtab: go(nav.tab(m_selection, true)); break;
    case Qt::Key_Return:
    case Qt::Key_Enter: go(nav.enter(m_selection, shift)); break;
    case Qt::Key_Space:
        if (ctrl) go(nav.selectWholeColumns(m_selection));
        else if (shift) go(nav.selectWholeRows(m_selection));
        else if (!typed()) QAbstractScrollArea::keyPressEvent(e);
        return;
    case Qt::Key_Asterisk:
        if (ctrl && selectCurrentRegion()) {
            e->accept();
            return;
        }
        if (!typed()) QAbstractScrollArea::keyPressEvent(e);
        return;
    case Qt::Key_8:
        if (ctrl && shift) {
            selectCurrentRegion();
            e->accept();
            return;
        }
        if (!typed()) QAbstractScrollArea::keyPressEvent(e);
        return;
    case Qt::Key_A:
        if (ctrl) {
            // (in data, the first press selects the block around the cursor, and the next the whole sheet)
            bool found = false;
            const Selection region = nav.currentRegion(m_selection, &found);
            const GridRange &have = m_selection.range, &block = region.range;
            const bool inside = have.row1 >= block.row1 && have.row2 <= block.row2 && have.col1 >= block.col1 && have.col2 <= block.col2;   // (a selection already past the block goes to the sheet: it does not shrink)
            if (found && inside && !(block == have) && m_selection.whole == Selection::Whole::None && m_extra.empty()) go(region);
            else go(nav.selectAll(m_selection));
        }
        else if (!typed()) QAbstractScrollArea::keyPressEvent(e);
        return;
    default:
        if (!typed()) QAbstractScrollArea::keyPressEvent(e);
        return;
    }
    e->accept();
}

} // namespace jp::grid
