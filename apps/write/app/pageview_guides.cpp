// The guides the person pulls out of the rulers (Print Layout): lines across every page at a place measured from the page's top-left, kept in the document (WriteDoc::rulerGuides), not a step of Undo.
// The rulers start a drag (ruler.cpp) and the view carries it on and ends it; a press on a guide in the page takes it up again. The places are the data of RulerGuides (libs/page/core);
// snapping to them is the alignment engine's, with the guides as more targets (pageview.cpp, snapTargetsOnPage).

#include "app/pageview.h"

#include <QPainter>
#include <QScrollBar>
#include <algorithm>
#include <cmath>

namespace jp::write {

namespace {
constexpr int kGuideHit = 3;   // how near, in the window, a press must be to take a guide up
}

// The page the pointer is on, or the nearest in the way the pages run.
int PageView::guidePageAt(const QPoint &at) const
{
    int best = -1;
    double bestGap = 0;
    const int pages = int(m_rects.size());
    for (int i = firstPageOnShow(); i < pages; ++i) {
        const QRect r = pageRect(i);
        const double gap = m_sideToSide ? std::max({0, r.left() - at.x(), at.x() - r.right()}) : std::max({0, r.top() - at.y(), at.y() - r.bottom()});
        if (best < 0 || gap < bestGap) {
            best = i;
            bestGap = gap;
        }
        if (gap == 0 || (m_sideToSide ? r.left() : r.top()) > (m_sideToSide ? viewport()->width() : viewport()->height())) break;
    }
    return best;
}

const office::wml::RulerGuideSet &PageView::pageGuides() const
{
    static const office::wml::RulerGuideSet none;
    return m_doc ? m_doc->rulerGuides() : none;
}

const office::wml::RulerGuideSet &PageView::shownGuides() const
{
    static const office::wml::RulerGuideSet none;
    return m_showGuides ? pageGuides() : none;
}

bool PageView::beginGuideDrag(bool horizontal, int index)
{
    if (!m_doc || m_draft || m_web || !m_showGuides || m_readOnly || m_guideDrag.active) return false;
    const QVector<double> &list = horizontal ? pageGuides().h : pageGuides().v;
    if (index >= list.size()) return false;
    if (index < 0 && guideCount() >= kMostGuides) return false;
    m_guideDrag = GuideDrag();
    m_guideDrag.active = true;
    m_guideDrag.horizontal = horizontal;
    m_guideDrag.index = index;
    m_guideDrag.value = index >= 0 ? list[index] : 0;
    m_guideDrag.onRuler = index < 0;   // (a new one is on its ruler until the pointer is on the page)
    viewport()->update();
    return true;
}

void PageView::moveGuideDrag(const QPoint &at)
{
    if (!m_guideDrag.active) return;
    const bool horizontal = m_guideDrag.horizontal;
    m_guideDrag.onRuler = horizontal ? at.y() < 0 : at.x() < 0;
    const int page = guidePageAt(at);
    if (page >= 0) {
        const QRect r = pageRect(page);
        const double s = scale();
        const double along = horizontal ? (at.y() - r.top()) / s : (at.x() - r.left()) / s;
        m_guideDrag.value = std::clamp(along, 0.0, (horizontal ? r.height() : r.width()) / s);
    }
    viewport()->update();
}

void PageView::endGuideDrag()
{
    if (!m_guideDrag.active) return;
    const GuideDrag d = m_guideDrag;
    m_guideDrag = GuideDrag();
    if (!m_doc || m_readOnly) return;
    office::wml::RulerGuideSet now = pageGuides();
    QVector<double> &list = d.horizontal ? now.h : now.v;
    if (d.index >= 0) {
        if (d.index < list.size()) {
            if (d.onRuler) list.removeAt(d.index);
            else list[d.index] = d.value;
        }
    } else if (!d.onRuler && guideCount() < kMostGuides) {
        RulerGuides::addSeries(&list, d.value, 0, 1, d.value);   // (not where one is already)
    }
    m_doc->setRulerGuides(now);
    viewport()->update();
}

void PageView::cancelGuideDrag()
{
    if (!m_guideDrag.active) return;
    m_guideDrag = GuideDrag();
    viewport()->update();
}

int PageView::guideAt(const QPoint &at, bool *horizontal) const
{
    if (m_draft || m_web || (shownGuides().h.isEmpty() && shownGuides().v.isEmpty())) return -1;
    const int page = guidePageAt(at);
    if (page < 0) return -1;
    const QRect r = pageRect(page);
    if (!r.adjusted(-kGuideHit, -kGuideHit, kGuideHit, kGuideHit).contains(at)) return -1;
    const double s = scale();
    for (int i = 0; i < shownGuides().h.size(); ++i)
        if (shownGuides().h[i] * s <= r.height() && std::abs(r.top() + shownGuides().h[i] * s - at.y()) <= kGuideHit) {
            *horizontal = true;
            return i;
        }
    for (int i = 0; i < shownGuides().v.size(); ++i)
        if (shownGuides().v[i] * s <= r.width() && std::abs(r.left() + shownGuides().v[i] * s - at.x()) <= kGuideHit) {
            *horizontal = false;
            return i;
        }
    return -1;
}

// Every guide on every page that shows, as one line across it (the one being dragged where the pointer has it, and not at all when it is back on its ruler).
void PageView::paintGuides(QPainter &p)
{
    if (m_draft || m_web || (shownGuides().h.isEmpty() && shownGuides().v.isEmpty() && !m_guideDrag.active)) return;
    QVector<double> h = shownGuides().h, v = shownGuides().v;
    if (m_guideDrag.active) {
        QVector<double> &list = m_guideDrag.horizontal ? h : v;
        if (m_guideDrag.index >= 0 && m_guideDrag.index < list.size()) list.removeAt(m_guideDrag.index);
        if (!m_guideDrag.onRuler) list << m_guideDrag.value;
    }
    const double s = scale();
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(QPen(QColor(0, 150, 200), 1));
    const int pages = int(m_rects.size());
    for (int i = firstPageOnShow(); i < pages; ++i) {
        const QRect r = pageRect(i);
        if (m_sideToSide ? r.left() > viewport()->width() : r.top() > viewport()->height()) break;
        for (const double y : h)
            if (y * s <= r.height()) p.drawLine(r.left(), r.top() + int(std::lround(y * s)), r.right(), r.top() + int(std::lround(y * s)));
        for (const double x : v)
            if (x * s <= r.width()) p.drawLine(r.left() + int(std::lround(x * s)), r.top(), r.left() + int(std::lround(x * s)), r.bottom());
    }
    p.restore();
}

} // namespace jp::write
