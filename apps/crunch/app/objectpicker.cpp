#include "app/objectpicker.h"

#include "grid/layout.h"

#include <QPainter>
#include <QPen>

#include <algorithm>

namespace jp {

ObjectPicker::ObjectPicker(grid::ObjectLayer *layer, QObject *parent) : QObject(parent), m_layer(layer)
{
    connect(layer, &grid::ObjectLayer::selectionChanged, this, [this](int id) {
        if (m_syncing) return;
        changed(id >= 0 ? std::vector<int>{id} : std::vector<int>());
    });
}

void ObjectPicker::changed(const std::vector<int> &ids)
{
    if (ids == m_picked) return;
    m_picked = ids;
    if (m_cropId >= 0 && !(ids.size() == 1 && ids.front() == m_cropId)) endCrop();
    Q_EMIT pickedChanged();
    requestRepaint();
}

void ObjectPicker::setPicked(const std::vector<int> &ids)
{
    std::vector<int> clean;
    for (const int id : ids)
        if (id >= 0 && !m_layer->isDeleted(id) && std::find(clean.begin(), clean.end(), id) == clean.end()) clean.push_back(id);
    m_syncing = true;
    m_layer->select(clean.size() == 1 ? clean.front() : -1);
    m_syncing = false;
    changed(clean);
}

void ObjectPicker::setCrop(int id, const jp::CropShares &shares, const QImage &whole)
{
    m_cropDrag = CropDrag();
    m_cropId = id;
    m_cropShares = shares;
    m_cropWhole = id >= 0 ? whole : QImage();
    requestRepaint();
}

void ObjectPicker::endCrop()
{
    if (m_cropId < 0) return;
    setCrop(-1, jp::CropShares());
    Q_EMIT cropEnded();
}

// The frame as it is on the screen and the whole picture round it, in the viewport's pixels.
jp::CropView ObjectPicker::cropStartView() const
{
    const QRect f = m_layer->deviceRect(m_cropId, grid::Pane::Body);
    jp::CropView v = jp::cropViewOf(QSizeF(f.size()), m_cropShares);
    v.frame.translate(f.topLeft());
    v.image.translate(f.topLeft());
    return v;
}

namespace {
constexpr Qt::CursorShape kCursors[8] = {Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor, Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor};
constexpr double kMostCut = 0.9;   // the most of a picture a sheet's crop cuts off one side, or two sides together (what the saved file keeps)
constexpr int kCropGrab = 6;   // how near a handle's middle a press takes it (pixels)
}

bool ObjectPicker::cropPress(const QPoint &point)
{
    const QRect f = m_layer->deviceRect(m_cropId, grid::Pane::Body);
    if (f.isEmpty()) {
        endCrop();
        return false;
    }
    const jp::CropView v = cropStartView();
    for (int i = 0; i < jp::kCropHandles; ++i) {
        if (QRectF(jp::cropHandlePoint(v.frame, i) - QPointF(kCropGrab, kCropGrab), QSizeF(2 * kCropGrab, 2 * kCropGrab)).contains(point)) {
            m_cropDrag = CropDrag{true, false, i, point, v, v};
            return true;
        }
    }
    if (f.contains(point)) {
        m_cropDrag = CropDrag{true, false, -1, point, v, v};
        return true;
    }
    endCrop();   // a click away ends the crop (what is cropped stays) and picks what is there
    return false;
}

void ObjectPicker::paintCropHandlesAndGhost(QPainter *painter) const
{
    const jp::CropView v = m_cropDrag.active ? m_cropDrag.now : cropStartView();
    painter->save();
    // The cut-off part: the whole picture dim over the cells, the frame's part at full strength.
    if (!m_cropWhole.isNull()) {
        painter->setOpacity(0.45);
        painter->drawImage(v.image, m_cropWhole);
        painter->setOpacity(1.0);
        painter->setClipRect(v.frame);
        painter->drawImage(v.image, m_cropWhole);
        painter->setClipping(false);
    }
    painter->setPen(QPen(Qt::black, 1));
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(v.frame.adjusted(0, 0, -1, -1));
    painter->setBrush(Qt::black);
    painter->setPen(QPen(Qt::white, 1));
    for (int i = 0; i < jp::kCropHandles; ++i) {
        const QPointF c = jp::cropHandlePoint(v.frame, i);
        painter->drawRect(QRectF(c - QPointF(3.5, 3.5), QSizeF(7, 7)));
    }
    painter->restore();
}

void ObjectPicker::setBoxMode(bool on)
{
    m_boxMode = on;
    if (!on && m_dragging) {
        m_dragging = false;
        requestRepaint();
    }
}

void ObjectPicker::paint(QPainter *painter, const grid::GridLayout &layout, grid::Pane pane, const QRect &clip)
{
    m_layer->paint(painter, layout, pane, clip);
    if (m_picked.size() > 1) {
        painter->save();
        QPen pen(QColor(0x2E, 0x75, 0xB6), 1, Qt::DashLine);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        for (const int id : m_picked) {
            const QRect r = m_layer->deviceRect(id, pane);
            if (!r.isEmpty()) painter->drawRect(r.adjusted(-2, -2, 2, 2));
        }
        painter->restore();
    }
    if (m_cropId >= 0 && pane == grid::Pane::Body) paintCropHandlesAndGhost(painter);
    if (m_dragging && pane == grid::Pane::Body) {
        painter->save();
        painter->setPen(QPen(QColor(0x2E, 0x75, 0xB6), 1, Qt::DotLine));
        painter->setBrush(QColor(0x2E, 0x75, 0xB6, 40));
        painter->drawRect(QRect(m_from, m_to).normalized());
        painter->restore();
    }
}

bool ObjectPicker::press(const QPoint &point, const grid::GridLayout &layout, Qt::KeyboardModifiers modifiers)
{
    // (a box being drawn takes every press, whatever is under it)
    if (m_layer->boxArmed()) return m_layer->press(point, layout, modifiers);
    if (m_cropId >= 0 && cropPress(point)) return true;
    // (a handle of the one object picked is the layer's: Shift on a corner keeps the proportions)
    if ((modifiers & (Qt::ShiftModifier | Qt::ControlModifier)) && m_layer->handleAt(point) < 0) {
        const int hit = m_layer->objectAt(point);
        if (hit >= 0 && !m_layer->worksAt(point, layout)) {   // (a slicer's buttons are clicked with Ctrl or Shift, its caption and frame pick it)
            std::vector<int> ids = m_picked;
            const auto at = std::find(ids.begin(), ids.end(), hit);
            if (at != ids.end()) ids.erase(at);
            else ids.push_back(hit);
            setPicked(ids);
            return true;
        }
    }
    if (m_boxMode && m_layer->objectAt(point) < 0 && m_layer->handleAt(point) < 0) {
        m_dragging = true;
        m_from = m_to = point;
        requestRepaint();
        return true;
    }
    const int hit = m_layer->objectAt(point);
    const bool works = hit >= 0 && m_layer->takesKeys(hit) && m_layer->worksAt(point, layout);
    const bool took = m_layer->press(point, layout, modifiers);
    if (took && works && !m_picked.empty()) setPicked({});   // (a press on what a slicer works lets go of the whole pick, as one on a control does)
    return took;
}

bool ObjectPicker::mouseMove(const QPoint &point, const grid::GridLayout &layout, Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers)
{
    if (m_cropDrag.active) {
        auto held = [](double v, double low, double high) { return std::max(low, std::min(v, high)); };
        // (a sheet's crop holds no room round the picture and no more than 90 percent cut off a side or two sides together: the pull stops at the picture's edge or at that limit, exactly,
        // however far or fast the mouse goes past it)
        const jp::CropView &first = m_cropDrag.start;
        const double w = first.image.width(), h = first.image.height();
        QPointF at(point);
        QPointF shift = QPointF(point - m_cropDrag.from);
        if (m_cropDrag.handle >= 0 && w > 0 && h > 0) {
            const double left = (first.frame.left() - first.image.left()) / w, right = (first.image.right() - first.frame.right()) / w;
            const double top = (first.frame.top() - first.image.top()) / h, bottom = (first.image.bottom() - first.frame.bottom()) / h;
            const int handle = m_cropDrag.handle;
            if (handle == 0 || handle == 6 || handle == 7) at.setX(held(at.x(), first.image.left(), first.image.left() + (kMostCut - right) * w));
            if (handle >= 2 && handle <= 4) at.setX(held(at.x(), first.image.right() - (kMostCut - left) * w, first.image.right()));
            if (handle >= 0 && handle <= 2) at.setY(held(at.y(), first.image.top(), first.image.top() + (kMostCut - bottom) * h));
            if (handle >= 4 && handle <= 6) at.setY(held(at.y(), first.image.bottom() - (kMostCut - top) * h, first.image.bottom()));
        } else if (m_cropDrag.handle < 0) {
            // (the picture moves in its frame, and covers it still)
            shift.setX(held(shift.x(), first.frame.right() - first.image.right(), first.frame.left() - first.image.left()));
            shift.setY(held(shift.y(), first.frame.bottom() - first.image.bottom(), first.frame.top() - first.image.top()));
        }
        const jp::CropView next = m_cropDrag.handle >= 0 ? jp::cropByHandle(m_cropDrag.start, m_cropDrag.handle, at) : jp::cropMoveImage(m_cropDrag.start, shift);
        const jp::CropPlan plan = jp::cropPlanOf(next);
        const jp::CropShares &s = plan.shares;
        constexpr double kSlack = 1e-9;   // (a share that is nothing, worked out from pixels)
        if (plan.valid && s.left >= -kSlack && s.top >= -kSlack && s.right >= -kSlack && s.bottom >= -kSlack) {
            m_cropDrag.now = next;
            m_cropDrag.changed = next.frame != m_cropDrag.start.frame || next.image != m_cropDrag.start.image;
            requestRepaint();
        }
        return true;
    }
    if (m_dragging) {
        m_to = point;
        requestRepaint();
        return true;
    }
    return m_layer->mouseMove(point, layout, buttons, modifiers);
}

bool ObjectPicker::mouseRelease(const QPoint &point, const grid::GridLayout &layout, Qt::KeyboardModifiers modifiers)
{
    if (m_cropDrag.active) {
        const CropDrag d = m_cropDrag;
        m_cropDrag = CropDrag();
        requestRepaint();
        bool ok = false;
        const grid::ObjectBox box = m_layer->boxNow(m_cropId, &ok);
        const jp::CropPlan was = jp::cropPlanOf(d.start), now = jp::cropPlanOf(d.now);
        if (d.changed && ok && was.valid && now.valid) {
            // (worked from the shares, not the pixels: the whole picture in the grid's units is the frame's size over what shows of it, and a side that is back at the picture's edge is there exactly)
            const double wholeW = box.w / (1.0 - was.shares.left - was.shares.right), wholeH = box.h / (1.0 - was.shares.top - was.shares.bottom);
            const bool sides = d.handle >= 0;   // (a pull inside the frame moves the picture, not the frame)
            // (the shares as the file keeps them, in hundred-thousandths: the frame is the size they give, so the next pull starts from the same whole picture)
            auto kept = [](double v) { return std::round(std::max(0.0, v) * 100000.0) / 100000.0; };
            const double l = kept(now.shares.left), t = kept(now.shares.top), r = kept(now.shares.right), b = kept(now.shares.bottom);
            const QRectF units(box.x + (sides ? (l - was.shares.left) * wholeW : 0.0), box.y + (sides ? (t - was.shares.top) * wholeH : 0.0), wholeW * (1.0 - l - r), wholeH * (1.0 - t - b));
            Q_EMIT cropDragged(m_cropId, jp::CropShares{l, t, r, b}, units);
        }
        return true;
    }
    if (m_dragging) {
        m_dragging = false;
        m_to = point;
        const QRect box = QRect(m_from, m_to).normalized();
        std::vector<int> ids;
        // (the objects wholly inside the box, back to front)
        for (int i = 0; i < m_layer->count(); ++i) {
            const int id = m_layer->object(i).id;
            if (m_layer->isDeleted(id)) continue;
            const QRect r = m_layer->deviceRect(id, grid::Pane::Body);
            if (!r.isEmpty() && box.contains(r)) ids.push_back(id);
        }
        setPicked(ids);
        requestRepaint();
        return true;
    }
    return m_layer->mouseRelease(point, layout, modifiers);
}

std::optional<Qt::CursorShape> ObjectPicker::cursorAt(const QPoint &point, const grid::GridLayout &layout)
{
    if (m_boxMode && m_layer->objectUnder(point) < 0) return Qt::CrossCursor;
    if (m_cropId >= 0) {
        const jp::CropView v = m_cropDrag.active ? m_cropDrag.now : cropStartView();
        for (int i = 0; i < jp::kCropHandles; ++i)
            if (QRectF(jp::cropHandlePoint(v.frame, i) - QPointF(kCropGrab, kCropGrab), QSizeF(2 * kCropGrab, 2 * kCropGrab)).contains(point))
                return kCursors[i];
        if (v.frame.contains(point)) return Qt::OpenHandCursor;
    }
    return m_layer->cursorAt(point, layout);
}

bool ObjectPicker::contextMenu(const QPoint &point, const QPoint &global, const grid::GridLayout &layout) { return m_layer->contextMenu(point, global, layout); }
bool ObjectPicker::doubleClick(const QPoint &point, const grid::GridLayout &layout) { return m_layer->doubleClick(point, layout); }
bool ObjectPicker::wheel(const QPoint &point, const grid::GridLayout &layout, double steps) { return m_layer->wheel(point, layout, steps); }

bool ObjectPicker::key(QKeyEvent *event)
{
    if (m_cropId >= 0 && (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        if (m_cropDrag.active) {   // (Esc in the middle of a drag gives the drag up; Enter ends the crop with the drag let go where it is)
            m_cropDrag = CropDrag();
            requestRepaint();
        }
        endCrop();
        return true;
    }
    if (m_cropId >= 0) {
        // (the crop frame is up: the keys that only scroll or are only a modifier change nothing; any other key ends the crop first, which stays, and then acts as usual)
        const int k = event->key();
        if (k != Qt::Key_PageUp && k != Qt::Key_PageDown && k != Qt::Key_Shift && k != Qt::Key_Control && k != Qt::Key_Alt && k != Qt::Key_Meta) endCrop();
    }
    if (m_picked.size() > 1 && event->key() == Qt::Key_Delete) {
        Q_EMIT deleteRequested();
        return true;
    }
    if (m_dragging && event->key() == Qt::Key_Escape) {
        m_dragging = false;
        requestRepaint();
        return true;
    }
    return m_layer->key(event);
}

void ObjectPicker::layoutChanged() { m_layer->layoutChanged(); }
void ObjectPicker::setMirrored(bool mirrored) { m_layer->setMirrored(mirrored); }

} // namespace jp
