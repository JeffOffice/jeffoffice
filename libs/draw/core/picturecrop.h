#pragma once
// What Crop's commands do to a picture that a file keeps as the shares of the whole picture cut off each side (DrawingML's srcRect), for the apps whose pictures are not
// page items: Aspect Ratio, Fill, and Fit, worked out once here from the frame and the picture's own size. (The page items' own crops are in app/pictureedit.h.) A negative
// share leaves room round the picture. Sizes are in any one unit.

#include <QPointF>
#include <QRectF>
#include <QSizeF>

namespace jp {

struct CropShares {
    double left = 0, top = 0, right = 0, bottom = 0;
};

// The crop a command makes and the frame that goes with it; `valid` is false when the sizes can't be used or nothing is left of the picture.
struct CropPlan {
    bool valid = false;
    CropShares shares;
    QSizeF frame;
};

// The most of the picture that may be cut off (the pair of a side keeps at least this much), and the most room round it a share may leave.
constexpr double kLeastPictureShown = 0.02;
constexpr double kMostRoomShare = 1.0;

// Aspect Ratio: the part that shows is cut, from its middle, to the shape width : height, and the frame shrinks with it so that the picture keeps its scale.
CropPlan planCropAspect(const QSizeF &frame, const CropShares &now, double ratioWidth, double ratioHeight);
// Fill: the frame stays and the picture covers all of it, cut evenly on the two sides that reach past it.
CropPlan planCropFill(const QSizeF &frame, const QSizeF &picture);
// Fit: the whole picture shows inside the frame. With `room`, the frame stays and the picture has room round it on two sides (a negative share; more room than the picture's own size
// is not made); without, or when that is too much, the frame shrinks to the picture's shape and no room is left.
CropPlan planCropFit(const QSizeF &frame, const QSizeF &picture, bool room);

// ---- Crop by dragging the handles (every app's crop mode: the canvas of JeffPub and JeffDeck, the picture of JeffWrite, the object layer of JeffCrunch)
// A crop in progress is a frame and where the whole picture sits, both in one coordinate system (any unit). The handles are numbered from the top left going clockwise: 0 top left, 1 top,
// 2 top right, 3 right, 4 bottom right, 5 bottom, 6 bottom left, 7 left.
constexpr int kCropHandles = 8;
// The least a frame may be dragged to, in the unit of the view.
constexpr double kLeastCropFrame = 2.0;

struct CropView {
    QRectF frame;   // what shows
    QRectF image;   // the whole picture (the frame cuts it; a part past the frame is the cropped part, a part of the frame past the picture is room)
};

// The place of a handle on a frame.
QPointF cropHandlePoint(const QRectF &frame, int handle);
// A handle dragged to `pointer`: the frame's side (or sides) goes to it, the frame keeping at least kLeastCropFrame; the picture stays where it is.
CropView cropByHandle(const CropView &start, int handle, const QPointF &pointer);
// The picture dragged inside its frame by `delta`; the frame stays.
CropView cropMoveImage(const CropView &start, const QPointF &delta);
// The shares of the whole picture cut off each side, and the frame's size, that a view comes to (valid: false where the picture or the frame is empty or too little of it shows).
CropPlan cropPlanOf(const CropView &view);
// The view of a frame of the size given, cut by the shares: the frame at the origin and the whole picture round it.
CropView cropViewOf(const QSizeF &frame, const CropShares &shares);

} // namespace jp
