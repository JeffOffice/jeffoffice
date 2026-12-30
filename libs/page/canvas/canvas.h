#pragma once
// The workspace: gray scratch area, the current page or two-page spread,
// rulers, guides, selection handles and all direct manipulation.

#include "core/export.h"
#include "app/editor.h"
#include "core/comments.h"
#include "text/composingtext.h"

#include <QAbstractScrollArea>
#include <QPainterPath>
#include <QPolygonF>
#include <QElapsedTimer>
#include <QTimer>

namespace jp {

class Canvas;

class JO_COMMON_EXPORT Ruler : public QWidget {
    Q_OBJECT
public:
    Ruler(Canvas *c, Qt::Orientation o);
    QSize sizeHint() const override;
    void setMouse(double scenePos) { m_mouse = scenePos; update(); }
    // Where this ruler counts from, in points from the page's corner (the
    // corner itself until moved). It is kept in the publication, and moving
    // it is an undo step.
    double zero() const;
    void setZero(double pagePt);
    // What the ruler reads at `pagePt` (points from the page's corner), in
    // the current unit, counting from its zero: negative before it.
    double valueAt(double pagePt) const;

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    QPointF viewAt(const QMouseEvent *e) const;
    double pageAlong(const QMouseEvent *e) const;
    struct TextRuler { bool on = false; double left = 0, right = 0; double firstIndent = 0, leftIndent = 0, rightIndent = 0; QList<QTextOption::Tab> tabs; QTransform map; };
    TextRuler textRuler() const;
    Canvas *m_c;
    Qt::Orientation m_o;
    double m_mouse = -1e9;
    int m_dragMarker = -1;     // 0 first-line, 1 left, 2 right, 10+ tab index
    bool m_dragGuide = false;
    bool m_dragZero = false;   // the zero point is being dragged
    Qt::MouseButton m_zeroButton = Qt::NoButton;
};

class JO_COMMON_EXPORT Canvas : public QAbstractScrollArea {
    Q_OBJECT
public:
    explicit Canvas(Editor *ed, QWidget *parent = nullptr);

    Editor *editor() const { return m_ed; }
    double zoom() const { return m_zoom; }
    double ppp() const;                                 // device-independent pixels per point
    void setZoom(double z, const QPointF &anchorView = QPointF(-1, -1));
    enum class Fit { None, WholePage, PageWidth, Selection };
    void zoomToFit(Fit f);
    Fit fitMode() const { return m_fit; }

    struct Slot { int page = -1; QPointF origin; QSizeF size; };
    QVector<Slot> slots() const;
    QPointF currentOrigin() const;                      // scene origin of the editable surface
    QRectF sceneRect() const;
    QPointF toScene(const QPointF &view) const;
    QPointF toView(const QPointF &scene) const;
    QPointF toPage(const QPointF &view) const { return toScene(view) - currentOrigin(); }
    QPointF pageToView(const QPointF &page) const { return toView(page + currentOrigin()); }

    // Comments: while shown, each comment of the page being edited has a marker (a speech bubble with the writer's initials) where its place is;
    // a click opens the comment, and dragging a marker that is not attached to an object moves the comment.
    bool commentsShown() const { return m_comments; }
    void setCommentsShown(bool on);
    // The comment the markers mark as open (the one the Comments pane has).
    QString activeComment() const { return m_activeComment; }
    void setActiveComment(const QString &id);
    // The comment whose marker is at a point of the view, or empty.
    QString commentAt(const QPointF &view) const;

    void ensureVisible(const QRectF &pageRect);
    void scrollToPage();
    QPointF lastMousePage() const { return m_lastPage; }
    void startGuideDrag(Qt::Orientation o, const QPoint &globalPos);
    void updateGuideDrag(const QPoint &globalPos);
    void endGuideDrag(const QPoint &globalPos);
    Ruler *hRuler() const { return m_hRuler; }
    Ruler *vRuler() const { return m_vRuler; }
    QWidget *rulerCorner() const { return m_corner; }   // the box where the rulers meet
    void setRulersVisible(bool on);
    QRectF caretViewRect(int atPos = -1) const;
    // Where the menu opens when the keyboard asks for it (Shift+F10, the Menu key), on the screen: below the text cursor, else in the middle of the selection, else in the middle of the view.
    QPoint menuAnchor() const;
    // For screen readers: a rectangle of the page on the screen, and where
    // the character at `pos` of the text being typed is.
    QRect screenRect(const QRectF &pageRect) const;
    QRect caretScreenRect(int pos) const;
    // What a screen reader is told of the page, for an app to add to: a word for the kind of an object ("Title" for a slide's title; empty for none), and the order the
    // objects are read in (`ids` holds them in the order they are drawn; an app puts them in reading order).
    virtual QString accessibleKind(const Item &) const { return QString(); }
    virtual void accessibleReadingOrder(QStringList &) const {}

Q_SIGNALS:
    void zoomChanged(double zoom);
    void mouseMovedPage(const QPointF &pagePos);
    void contextMenuWanted(const QPoint &globalPos);
    void insertPictureWanted(const QString &itemId);   // empty = new picture at the last drawn rect
    void editTextArtWanted(const QString &itemId);
    void editEquationWanted(const QString &itemId);
    void editBarcodeWanted();   // a barcode was double-clicked (and selected)
    void tabsDialogWanted();   // the horizontal ruler was double-clicked while typing
    void openFileWanted(const QString &path);
    void insertFilesWanted(const QStringList &paths, const QPointF &pagePos);
    void pictureTabWanted();
    void pictureActivated(const QString &itemId);   // Enter or F2 with one picture selected (a window may edit what it shows, as a double click does)
    void commentClicked(const QString &id);

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void scrollContentsBy(int dx, int dy) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    // Tab is the page's own (a tab character, or the next object), never a
    // move to another control: F6 leaves the page.
    bool focusNextPrevChild(bool) override { return false; }
    // Tells screen readers what has the focus (the page or its selected
    // object) and, while typing, that the text or cursor changed.
    void announceFocus();
    void announceText(bool changed);
    QString m_cellTold;   // the table cell last told as the focus (item:row:column), while a reader is listening
    void inputMethodEvent(QInputMethodEvent *e) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery q) const override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    bool viewportEvent(QEvent *e) override;

public:
    enum class HitKind { None, Item, Handle, Rotate, LineEnd, LineBend, Adjust, Crop, Overflow, LinkPrev, LinkNext, ColBorder, RowBorder, Guide, Point, PointEdge, WrapPoint, WrapEdge };
    struct Hit {
        HitKind kind = HitKind::None;
        QString id;
        int index = -1;
        bool textInterior = false;
        int row = -1, col = -1;   // table cell
        int half = 0;             // 1: the second half of a cell divided by a diagonal
    };
    Hit hitTest(const QPointF &view) const;
    QString itemAt(const QPointF &page, bool enterGroups = false, int *row = nullptr, int *col = nullptr, bool *textInterior = nullptr) const;
    // half: the half of a divided cell (-1: the one the point is in).
    int textPosAt(const QString &itemId, const QPointF &page, int row = -1, int col = -1, int half = -1) const;
    // The bullets and numbers of a text box's or shape's list items, each as where its paragraph begins (a position of the story) and the box it covers on the page; with nothing in a
    // table cell or in text set on a path. numberAt gives the paragraph of the one under a point of the page (-1 for none).
    QVector<QPair<int, QRectF>> numberBoxes(const QString &itemId) const;   // (the box round each marker: of a turned item, the box round the turned marker)
    QVector<QPair<int, QPolygonF>> numberShapes(const QString &itemId) const;   // (the marker's own four corners, turned with its item: what a click and the highlight follow)
    int numberAt(const QString &itemId, const QPointF &page) const;

private:
    enum class Drag { None, Pending, Move, Resize, Rotate, LineEnd, LineBend, Free, Adjust, Marquee, Draw, TableLine, TextSelect, CellBlock, TextMove, Guide, Crop, CropMove, ColResize, RowResize, Pan, Point, WrapPoint, RemoveBg };

    QString m_tableLineItem;   // the table a stroke of the table pen or eraser is on
    void updateScrollBars();
    // The comment markers (canvas_comments.cpp): drawn, and the mouse events they take before the page's own.
    void paintComments(QPainter &p);
    QRectF commentMarker(const QPointF &page) const;
    bool commentPress(QMouseEvent *e);
    bool commentMove(QMouseEvent *e);
    bool commentRelease(QMouseEvent *e);
    // The markers of the page being edited, as drawing and clicking use them: made again only after the page's comments or objects (or the page) change.
    const QVector<comments::CommentMark> &commentMarkList() const;
    mutable QVector<comments::CommentMark> m_commentMarks;
    mutable bool m_commentMarksValid = false;
    mutable QString m_commentMarksPage;
    bool m_comments = false;
    QString m_activeComment;
    QString m_commentDragId;                  // the comment whose marker is being dragged
    QPointF m_commentDragFrom, m_commentDragOffset, m_commentDragAt;
    bool m_commentDragMoved = false;
    void paintPageSlot(QPainter &p, const Slot &s, bool current);
    void paintPickedNumbers(QPainter &p);
    QString m_descriptionBeforePick;   // (the canvas's accessible description while numbers are picked: it says so, and this is given back)
    void paintGuides(QPainter &p, const Slot &s);
    void paintCatalogArea(QPainter &p, const Slot &s);
    void paintPrompts(QPainter &p, const Slot &s);
    void paintOverlay(QPainter &p);
    void paintHandles(QPainter &p, Item *it);
    void paintCroppedAway(QPainter &p, PictureItem *pic);
    QVector<QPointF> handlePoints(const Item *it) const;     // 8 resize handles in view coordinates
    QPointF rotateHandle(const Item *it) const;
    PaintContext paintContext() const;
    bool caretInfo(QLineF *pageLine, QString *frameId, int atPos = -1) const;   // atPos: another place in the text
    QPointF snapPoint(const QPointF &page, QVector<QLineF> *lines, const QSet<QString> &exclude) const;
    QPointF snapMove(const QRectF &box, QVector<QLineF> *lines, const QSet<QString> &exclude) const;
    void collectSnapTargets(QVector<double> &xs, QVector<double> &ys, const QSet<QString> &exclude) const;
    void finishDraw(const QRectF &r, bool clicked);
    void finishFreeform(bool closed);
    void handleTextKey(QKeyEvent *e);
    void moveCaret(QTextCursor::MoveOperation op, bool select, int n = 1);
    void verticalCaret(int dir, bool select);
    void beginResize(const Hit &h, const QPointF &page);
    void updateCursorShape(const QPointF &view);
    void applyFormatPainter(const QString &id);
    QStringList moveSet() const;
    // A connection site near a point: the object under it (or whose frame
    // it's near) and, when close enough to snap, its nearest site.
    struct SiteHit {
        QString over;      // the object whose sites to show
        QString id;        // the object snapped to, or empty
        int site = -1;
        QPointF at;
    };
    SiteHit siteNear(const QPointF &page, const QSet<QString> &exclude) const;

    Editor *m_ed;
    double m_zoom = 1.0;
    Fit m_fit = Fit::WholePage;
    Ruler *m_hRuler, *m_vRuler;
    QWidget *m_corner;
    QTimer m_caretTimer;
    bool m_caretOn = true;
    ComposingText m_composing;   // what an input method is composing at the caret: drawn, and no part of the text yet
    QRectF composingCaret() const;   // (the start of a selection it will replace)
    ComposingText::Look composingLook(const QRectF &caret) const;

    // drag state
    Drag m_drag = Drag::None;
    QPointF m_pressView, m_pressPage, m_lastPage;
    Qt::KeyboardModifiers m_mods;
    Hit m_hit;
    QPainterPath m_origPath;
    QPolygonF m_origWrap;              // shape outline when a point drag started
    QPointF m_origPoint;                  // that point, frame-local
    QHash<QString, QJsonObject> m_orig;   // item states at drag start
    QRectF m_origBox;
    QRectF m_rubber;
    QVector<QLineF> m_snapLines;
    SiteHit m_siteStart, m_siteHover;   // connection sites while drawing or dragging a line's end
    QVector<QPointF> m_rbStroke;         // a stroke of the Remove Background mode, in page points
    QVector<QPointF> m_freePts;          // a curve, freeform or scribble being drawn
    double m_rotStart = 0;
    QString m_tip;
    QPointF m_tipPos;
    Qt::Orientation m_guideOrient = Qt::Horizontal;
    int m_guideIndex = -1;
    double m_guidePos = 0;
    bool m_guideOnMaster = false;
    int m_clicks = 0;
    int m_textPress = -1;               // where a text selection drag started
    int m_moveFrom = -1, m_moveTo = -1;  // the selected text being dragged
    int m_movePos = -1;                  // where it would drop
    QElapsedTimer m_clickTimer;
    QPointF m_lastClickView;
    bool m_copyDrag = false;
    QString m_swapTarget;                // a picture the dragged picture would swap with
};

} // namespace jp
