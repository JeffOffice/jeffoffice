#include "core/picturecrop.h"

#include <algorithm>
#include <cmath>

namespace jp {

namespace {

bool usable(const QSizeF &s) { return std::isfinite(s.width()) && std::isfinite(s.height()) && s.width() > 0 && s.height() > 0; }

}

CropPlan planCropAspect(const QSizeF &frame, const CropShares &now, double ratioWidth, double ratioHeight)
{
    CropPlan plan;
    if (!usable(frame) || !std::isfinite(ratioWidth) || !std::isfinite(ratioHeight) || ratioWidth <= 0 || ratioHeight <= 0) return plan;
    const double showW = 1.0 - now.left - now.right, showH = 1.0 - now.top - now.bottom;
    if (!std::isfinite(showW) || !std::isfinite(showH) || showW < kLeastPictureShown || showH < kLeastPictureShown) return plan;
    const double aspect = frame.width() / frame.height(), target = ratioWidth / ratioHeight;
    plan.shares = now;
    plan.frame = frame;
    if (aspect > target) {
        const double f = target / aspect;   // the share of the width that stays
        const double cut = showW * (1.0 - f) / 2.0;
        plan.shares.left += cut;
        plan.shares.right += cut;
        plan.frame.setWidth(frame.width() * f);
    } else if (aspect < target) {
        const double f = aspect / target;
        const double cut = showH * (1.0 - f) / 2.0;
        plan.shares.top += cut;
        plan.shares.bottom += cut;
        plan.frame.setHeight(frame.height() * f);
    }
    plan.valid = 1.0 - plan.shares.left - plan.shares.right >= kLeastPictureShown && 1.0 - plan.shares.top - plan.shares.bottom >= kLeastPictureShown;
    return plan;
}

CropPlan planCropFill(const QSizeF &frame, const QSizeF &picture)
{
    CropPlan plan;
    if (!usable(frame) || !usable(picture)) return plan;
    const double a = picture.width() / picture.height(), f = frame.width() / frame.height();
    plan.frame = frame;
    if (a > f) plan.shares.left = plan.shares.right = (1.0 - f / a) / 2.0;
    else plan.shares.top = plan.shares.bottom = (1.0 - a / f) / 2.0;
    plan.valid = 1.0 - plan.shares.left - plan.shares.right >= kLeastPictureShown && 1.0 - plan.shares.top - plan.shares.bottom >= kLeastPictureShown;
    return plan;
}

CropPlan planCropFit(const QSizeF &frame, const QSizeF &picture, bool room)
{
    CropPlan plan;
    if (!usable(frame) || !usable(picture)) return plan;
    const double a = picture.width() / picture.height(), f = frame.width() / frame.height();
    plan.frame = frame;
    // How much more than the picture the frame shows, across or down.
    const double more = a > f ? a / f : f / a;
    if (room && (more - 1.0) / 2.0 <= kMostRoomShare) {
        const double share = -(more - 1.0) / 2.0;
        if (a > f) plan.shares.top = plan.shares.bottom = share;
        else plan.shares.left = plan.shares.right = share;
    } else if (a > f) {
        plan.frame.setHeight(frame.width() / a);
    } else {
        plan.frame.setWidth(frame.height() * a);
    }
    plan.valid = true;
    return plan;
}

QPointF cropHandlePoint(const QRectF &f, int handle)
{
    static const int hx[kCropHandles] = {-1, 0, 1, 1, 1, 0, -1, -1}, hy[kCropHandles] = {-1, -1, -1, 0, 1, 1, 1, 0};
    const int i = std::clamp(handle, 0, kCropHandles - 1);
    return QPointF(hx[i] < 0 ? f.left() : hx[i] > 0 ? f.right() : f.center().x(), hy[i] < 0 ? f.top() : hy[i] > 0 ? f.bottom() : f.center().y());
}

CropView cropByHandle(const CropView &start, int handle, const QPointF &pointer)
{
    static const int hx[kCropHandles] = {-1, 0, 1, 1, 1, 0, -1, -1}, hy[kCropHandles] = {-1, -1, -1, 0, 1, 1, 1, 0};
    if (handle < 0 || handle >= kCropHandles || !std::isfinite(pointer.x()) || !std::isfinite(pointer.y())) return start;
    double x0 = start.frame.left(), x1 = start.frame.right(), y0 = start.frame.top(), y1 = start.frame.bottom();
    if (hx[handle] == 1) x1 = std::max(x0 + kLeastCropFrame, pointer.x());
    else if (hx[handle] == -1) x0 = std::min(x1 - kLeastCropFrame, pointer.x());
    if (hy[handle] == 1) y1 = std::max(y0 + kLeastCropFrame, pointer.y());
    else if (hy[handle] == -1) y0 = std::min(y1 - kLeastCropFrame, pointer.y());
    CropView out = start;
    out.frame = QRectF(QPointF(x0, y0), QPointF(x1, y1));
    return out;
}

CropView cropMoveImage(const CropView &start, const QPointF &delta)
{
    CropView out = start;
    if (std::isfinite(delta.x()) && std::isfinite(delta.y())) out.image.translate(delta);
    return out;
}

CropPlan cropPlanOf(const CropView &v)
{
    CropPlan plan;
    if (!usable(v.frame.size()) || !usable(v.image.size())) return plan;
    plan.frame = v.frame.size();
    plan.shares.left = (v.frame.left() - v.image.left()) / v.image.width();
    plan.shares.right = (v.image.right() - v.frame.right()) / v.image.width();
    plan.shares.top = (v.frame.top() - v.image.top()) / v.image.height();
    plan.shares.bottom = (v.image.bottom() - v.frame.bottom()) / v.image.height();
    plan.valid = 1.0 - plan.shares.left - plan.shares.right >= kLeastPictureShown && 1.0 - plan.shares.top - plan.shares.bottom >= kLeastPictureShown
                 && plan.shares.left >= -kMostRoomShare && plan.shares.right >= -kMostRoomShare && plan.shares.top >= -kMostRoomShare && plan.shares.bottom >= -kMostRoomShare;
    return plan;
}

CropView cropViewOf(const QSizeF &frame, const CropShares &s)
{
    CropView v;
    v.frame = QRectF(QPointF(0, 0), frame);
    const double showW = 1.0 - s.left - s.right, showH = 1.0 - s.top - s.bottom;
    if (!usable(frame) || showW < kLeastPictureShown || showH < kLeastPictureShown) {
        v.image = v.frame;
        return v;
    }
    const double w = frame.width() / showW, h = frame.height() / showH;
    v.image = QRectF(-s.left * w, -s.top * h, w, h);
    return v;
}

} // namespace jp
