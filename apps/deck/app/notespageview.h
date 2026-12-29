#pragma once
// The Notes Page view and the Notes Master and Handout Master views: one page the way it prints, in a scroll area with its own zoom.
//
// Notes Page shows the page of the slide being edited: the slide's picture above its notes, laid out from the notes master (header, date, footer, and number where they are
// on). The notes are in a box on the page that is typed in; what is typed is saved as one undo step once typing pauses, as the notes under the slide are. PageUp and PageDown
// go to the previous and next slide.
// Notes Master shows the places of the notes page (the slide picture, the notes, the header, date, footer, and number) and Handout Master those of a handout (where its slides
// go, and the header, date, footer, and number). Each is dragged to move it and by its lower right corner to size it; each change is one undo step.

#include "core/notesmaster.h"
#include "render/renderer.h"

#include <QAbstractScrollArea>
#include <QColor>
#include <QRectF>
#include <QTimer>

namespace jp {

class Editor;
class NotesPane;

class NotesPageView : public QAbstractScrollArea {
    Q_OBJECT
public:
    enum class Mode { NotesPage, NotesMaster, HandoutMaster };
    explicit NotesPageView(Editor *ed, QWidget *parent = nullptr);
    ~NotesPageView() override;

    Mode mode() const { return m_mode; }
    void setMode(Mode mode);
    // Pixels across the screen for each point of the page is zoom * the screen's dots to the inch / 72; 1 is a page as wide as it is printed.
    double zoom() const { return m_zoom; }
    void setZoom(double zoom);
    double fitZoom() const;
    // Zooms to fit the page in the view: now when the view has its size, else as soon as it has.
    void fitToView();
    // The page's size in points: the locale's paper (a handout's turned across when its master says so).
    QSizeF paper() const;
    // Where the page and its places are in the viewport.
    QRectF pageRect() const;
    QRectF slideImageRect() const;   // the slide's picture (the notes page: as drawn, in the slide's shape)
    QRectF notesRect() const;
    QRectF placeRect(deck::NotesPart part) const;
    QRectF placeRect(deck::HandoutPart part) const;
    NotesPane *notesBox() const { return m_box; }
    // The label of a place, as drawn: its words cut short with "..." to the box's width, in a size that fits its height (a box too small for any words has none). Static so a test can check
    // that what is drawn fits at every zoom.
    static QFont labelFont(const QFont &base, const QRectF &box, double scale);
    static QString labelText(const QString &text, const QFont &font, const QRectF &box);
    // How many times the layout was read from the presentation (the layouts are kept while the document is as it was, so a drag does not read them for each move).
    int layoutReads() const { return m_reads; }
    // The size the printed page gives the notes so that they fit their place (1 when they do): the same steps and the same layout the printed page and its PDF use, asked for when
    // the page, the notes' place, or the notes' story changes and once typing pauses, never for each key. The box shows the notes at the zoom times this.
    double notesFit() const { return m_fit; }
    // Whether the printed page cuts the notes off (they are longer than their place even at the smallest size it sets them): the page shows a mark under the box then, and the
    // box, once it is the person's to edit, shows every word and scrolls.
    bool notesCut() const { return m_cut; }
    // The box is the person's to edit (it has the keyboard, or the Editor's caret is in its story): it draws the notes itself and scrolls. Until then the page draws them with the
    // layout the printed page uses, so what is seen is what prints (the box's own text view lays words out a little differently: the printed page's line heights are its own).
    bool boxIsEditing() const;
    // The page itself draws the words, and the caret, the selection, and the marks under words, while they are edited (the box is then only what the keys and the mouse reach): every line
    // stays where the printed page has it when the first click lands. A note the page cannot show whole (cut at the page's foot) or that is long (more than a few thousand letters, so
    // that a key's work does not grow with it) is drawn by the box, which scrolls.
    bool pageDrawsNotes() const;
    // The caret as the page draws it while it draws the words (in the viewport; an empty rectangle when it does not).
    QRectF caretRectInView() const;
    // How many times that fit was asked for (for the tests of cost).
    static int fitRuns() { return s_fitRuns; }
    void commit();   // saves the notes typed
    void reload();

    // Changes the selected place's rectangle and records it as a step (what a drag does when it ends), or clears the layout to the standard.
    void setPlace(deck::NotesPart part, const QRectF &fractions);
    void setPlace(deck::HandoutPart part, const QRectF &fractions);
    void resetLayout();
    void setBackground(const QColor &color);   // an invalid color: the page's own white
    void setSlideFrame(bool on);               // the line round the slide picture of the notes page, one step
    // The level (0 is the first) of the notes master's text styles the person picked in the notes place of the Notes Master view, or -1: the font, size, color, and indent commands change its style.
    int selectedLevel() const { return m_mode == Mode::NotesMaster ? m_level : -1; }
    void selectLevel(int level);
    // The sample words of a level as the view draws them: its mark (a bullet, or the first number) and which kind of mark it has, in words when it is a number or a picture.
    QString levelWords(int level) const;
    QRectF levelRect(int level) const;   // the row the level's sample words are drawn in (in the viewport)
    void setNotesLevelStyle(int level, const deck::NotesLevel &style);   // the notes master's text style of an outline level (0 is the first), one step
    void setHandoutCount(int perPage);
    void setHandoutLandscape(bool landscape);

Q_SIGNALS:
    void zoomChanged(double zoom);
    void levelPicked();   // the picked level of the notes master's text styles changed

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *e) override;

private:
    void paintEditing(QPainter &p);
    int printedPosition(const QPointF &boxPoint);   // the document position of the printed words under a point of the box's viewport (-1: none)
    void syncBox();   // the box draws its words, and scrolls, only while it is the person's to edit
    LayoutCache::FrameLayout printedNotes(int *slide = nullptr);   // the layout of the notes the printed page makes (null where there are none)
    struct Hit {
        int part = -1;   // NotesPart or HandoutPart as an int, -1 for none
        bool corner = false;
    };
    double scale() const;   // pixels to the point
    void layoutBox();
    void updateRanges();
    Hit hitAt(const QPointF &at) const;
    QRectF toView(const QRectF &fractions) const;
    QRectF toFractions(const QRectF &view) const;
    const deck::NotesMaster &notesNow() const;
    const deck::HandoutMaster &handoutNow() const;
    void paintMaster(QPainter &p);
    void refit();
    void change(const QString &label, const std::function<void(Document &)> &fn);

    Editor *m_ed;
    NotesPane *m_box;
    Mode m_mode = Mode::NotesPage;
    double m_zoom = 1;
    Hit m_drag;
    QPointF m_dragFrom;
    QRectF m_dragStart, m_dragNow;   // fractions
    int m_selected = -1;
    int m_level = -1;
    mutable bool m_notesKept = false, m_handoutKept = false;
    mutable deck::NotesMaster m_notesLayout;
    mutable deck::HandoutMaster m_handoutLayout;
    mutable int m_reads = 0;
    bool m_fitPending = false;
    double m_fit = 1;
    bool m_cut = false;
    double m_printHeight = 0;
    QTimer m_fitTimer, m_caretTimer;
    bool m_caretOn = true, m_dragging = false;
    static inline int s_fitRuns = 0;
};

} // namespace jp
