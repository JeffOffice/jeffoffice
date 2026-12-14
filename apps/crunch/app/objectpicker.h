#pragma once
// The objects of a sheet picked together. The object layer picks one object; this is the overlay the grid view has in its place, which gives the layer the mouse and keys except where a person
// picks more: Shift or Ctrl and a click adds an object to the picked ones (or takes it off), and, with Select Objects on, a drag over empty cells draws a box and picks the objects inside it.
// With one object picked the layer draws its handles; with more, each picked object gets a dashed frame here.

#include "core/picturecrop.h"
#include "grid/objectlayer.h"

#include <QImage>
#include <QRectF>

#include <QObject>

#include <vector>

namespace jp {

class ObjectPicker : public QObject, public grid::GridOverlay {
    Q_OBJECT
public:
    explicit ObjectPicker(grid::ObjectLayer *layer, QObject *parent = nullptr);

    // The ids picked, in the order they were picked (one when the layer has one picked; none when the layer has none).
    const std::vector<int> &picked() const { return m_picked; }
    void setPicked(const std::vector<int> &ids);
    // Select Objects: a drag over cells with no object under it draws a box (and the cells do not see the mouse).
    void setBoxMode(bool on);
    bool boxMode() const { return m_boxMode; }

    // Crop mode (Picture Format > Crop > Crop With Handles): the picture `id` shows its crop handles (the rule of every app's crop, core/picturecrop.h), with the whole picture drawn dim
    // behind the frame (`whole`, none for a picture that can't be drawn here). A drag of a handle moves that side of the frame, a drag inside moves the picture in its frame; each is told
    // by cropDragged when the button is let go, and the window makes it one step. A shade of the cut is never negative here (the file's crop has no room round the picture). id -1 ends it.
    void setCrop(int id, const jp::CropShares &shares, const QImage &whole = QImage());
    int cropId() const { return m_cropId; }
    // Ends crop mode as a click away does: what is cropped stays. Nothing happens when it is not on.
    void endCrop();

    void paint(QPainter *painter, const grid::GridLayout &layout, grid::Pane pane, const QRect &clip) override;
    bool press(const QPoint &point, const grid::GridLayout &layout, Qt::KeyboardModifiers modifiers) override;
    bool mouseMove(const QPoint &point, const grid::GridLayout &layout, Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers) override;
    bool mouseRelease(const QPoint &point, const grid::GridLayout &layout, Qt::KeyboardModifiers modifiers) override;
    std::optional<Qt::CursorShape> cursorAt(const QPoint &point, const grid::GridLayout &layout) override;
    bool contextMenu(const QPoint &point, const QPoint &global, const grid::GridLayout &layout) override;
    bool menuPointOfPicked(QPoint *point) const override { return m_layer->menuPointOfPicked(point); }
    bool doubleClick(const QPoint &point, const grid::GridLayout &layout) override;
    bool wheel(const QPoint &point, const grid::GridLayout &layout, double steps) override;
    bool key(QKeyEvent *event) override;
    void layoutChanged() override;
    void setMirrored(bool mirrored) override;

Q_SIGNALS:
    void pickedChanged();
    // Delete was pressed with more than one object picked.
    void deleteRequested();
    // A crop drag ended: the shares of the whole picture cut off each side, and where the frame is now (the grid's units).
    void cropDragged(int id, const jp::CropShares &shares, const QRectF &box);
    // Crop mode ended (Enter, Esc, a click away, or another pick).
    void cropEnded();

private:
    void changed(const std::vector<int> &ids);
    bool cropPress(const QPoint &point);
    void paintCropHandlesAndGhost(QPainter *painter) const;
    jp::CropView cropStartView() const;
    grid::ObjectLayer *m_layer;
    int m_cropId = -1;
    jp::CropShares m_cropShares;
    QImage m_cropWhole;
    struct CropDrag {
        bool active = false, changed = false;
        int handle = -1;   // -1: the picture inside the frame
        QPoint from;
        jp::CropView start, now;
    } m_cropDrag;
    std::vector<int> m_picked;
    bool m_boxMode = false, m_syncing = false;
    bool m_dragging = false;
    QPoint m_from, m_to;
};

} // namespace jp
