#pragma once
// Typing in a shape: the one editor every app puts over a shape or text box that is being typed in (JeffWrite and JeffCrunch host it; JeffPub and JeffDeck, which edit
// a shape's words on their own canvas, share its keys and its font steps). It edits a story (a QTextDocument) as rich text: typing, selection, the caret keys,
// copy, cut, and paste (plain and rich), bold, italic, underline, font, size, color, alignment, bullets, the input method, and the spelling marks the host gives it.
// The host makes the story from the shape's own storage, shows the editor over the shape's frame, and writes the story back when the editor says it is finished
// (as one step of its own undo history: what was typed, and every format, is one step).

#include "core/export.h"
#include "text/textenginefwd.h"

#include <QColor>
#include <QMarginsF>
#include <QHash>
#include <QPair>
#include <QPointer>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextEdit>
#include <QTransform>
#include <QVector>
#include <functional>
#include <memory>
#include <optional>

class QKeyEvent;

namespace jp {

// How the shape sets its words.
struct ShapeTextLook {
    Qt::Alignment anchor = Qt::AlignTop;   // where the block of words sits in the frame: AlignTop, AlignVCenter, or AlignBottom
    bool wrap = true;                      // lines break at the frame's width
    bool autofit = false;                  // the words shrink to fit (the editor keeps the caret in view; the host's page shows the shrunk words)
    QMarginsF insets = QMarginsF(7.2, 3.6, 7.2, 3.6);   // in pixels of the editor
    // The words in columns, as the page sets them (needs `env` and `wrap`; words that run turned stay in one column): how many, and the space between them in points of the story.
    int columns = 1;
    double columnGap = 0;
    QColor textColor;                      // the color words with none of their own are drawn in (empty: black)
    int quarterTurns = 0;                  // the words run turned: 1 is a quarter turn clockwise (down the frame), 3 the other way (up); the frame given to begin() is the box as it stands, not turned
    double zoom = 1;                       // the pixels of the editor to the points of the story (sizes shown larger or smaller; the story keeps its points)
    // The outline the shape has, when it has one of the library's presets (empty: the words have the whole frame inside the insets): the page sets the words inside the outline's text
    // rectangle (an ellipse's, an arrow's shaft), so the editor does too. `adj` are the preset's adjustments (empty: its usual); `flipAcross` is that the shape is mirrored left to right.
    // (Words that run turned are set as before: their room is not worked out here.)
    QString shape;
    QVector<double> adj;
    bool flipAcross = false;
    // The shape's own turn and flips, as the page draws the shape: `angle` is in degrees clockwise about the frame's middle (the frame given to begin() is the box before the turn), `flipDown` is
    // that it is mirrored top to bottom. The words are never mirrored; `flipTurnsV` is that a flip top to bottom alone turns them 180 degrees (a workbook's or slide's shape, unless its body says upright).
    double angle = 0;
    bool flipDown = false;
    bool flipTurnsV = false;
    // How the page sets the words (its text engine's environment: fonts, line model): the editor sets its lines the way the page's layout does, so that a word does not move when the
    // edit begins. Empty: Qt's own lines.
    std::shared_ptr<const LayoutEnv> env;
    // Where the frame really is, when it is not on whole pixels (the page draws the words from it; the editor's frame is the whole pixels nearest): the editor keeps the difference in the room above the words.
    QRectF exactFrame;
};

// What a key does when a shape is selected and no words are being edited: the same in every app.
enum class SelectedShapeKey { None, Begin, BeginTyped };
JO_COMMON_EXPORT SelectedShapeKey keyOnSelectedShape(const QKeyEvent *e, QString *typed);
// The next size in the list of sizes (Ctrl+] up, Ctrl+[ down) from `points`.
JO_COMMON_EXPORT double nextFontSize(double points, int direction);

class JO_COMMON_EXPORT ShapeTextEdit : public QTextEdit {
    Q_OBJECT
public:
    explicit ShapeTextEdit(QWidget *parent = nullptr);
    ~ShapeTextEdit() override;

    // Begins editing `story` (kept by the editor) in `frame`, in the parent's pixels. `typed` is what was typed on the selected shape to start the edit: it goes at the end
    // of the words (or replaces them, when `replace`).
    void begin(std::unique_ptr<QTextDocument> story, const QRect &frame, const ShapeTextLook &look, const QString &typed = QString(), bool replace = false);
    // The story, edited; and whether anything in it changed since begin().
    QTextDocument *story() const { return document(); }
    bool changed() const { return m_changed; }
    // A copy of the story as it is now, in the story's own points (the edit goes on): for a host that puts the words in its document without ending it.
    std::unique_ptr<QTextDocument> snapshot() const;
    // How many paragraphs the page's layout has been run over for the lines since begin() (a key lays out the paragraphs it touched, not the whole story).
    int paragraphsLaidOut() const { return m_laidOut; }
    // The frame is now somewhere else or another size (the shape grew with its words): the words are set in it again. `exact` is as in ShapeTextLook::exactFrame.
    void setFrame(const QRect &frame, const QRectF &exact = QRectF());
    // Where each line of the story is drawn, in the frame's own axes (before any turn of the shape): its column (0 when the words are in one), the document position of its first
    // letter, and the left end of its baseline, in the editor's pixels. The lines of a box in columns are the page's.
    struct DrawnLine {
        int column = 0;
        int docPos = 0;
        QPointF origin;
    };
    QVector<DrawnLine> drawnLines() const;
    // How many columns the words are laid out in now (1 when they are not in columns, or are too long to lay out in them).
    int columnsInUse() const { return m_cuts.size() > 1 ? m_look.columns : 1; }
    // Ends the edit: the story is taken from the editor (the host writes it back); `finished` is sent once.
    std::unique_ptr<QTextDocument> take();

    // Formats (of the selection, or of what is typed next; of the word at the caret where nothing is selected).
    void setBold(bool on);
    void setItalic(bool on);
    void setUnderline(bool on);
    void toggleBold() { setBold(!charFormat().font().bold()); }
    void toggleItalic() { setItalic(!charFormat().font().italic()); }
    void toggleUnderline() { setUnderline(!charFormat().font().underline()); }
    void setFontFamilyName(const QString &family);
    void setFontSizePt(double points);
    void growFont(int direction);
    void setColor(const QColor &color);
    void setAlign(Qt::Alignment alignment);
    QTextCharFormat charFormat() const { return currentCharFormat(); }
    // The size at the caret in the story's points (0 where it has none of its own).
    double fontSizePt() const;
    // Bullets on or off for the paragraphs of the selection, and a level in or out.
    void setBullets(bool on);
    bool hasBullets() const;
    void indent(int direction);

    // The misspelled words of the story, each as its first position and its end (the host's check, asked as the words change); they are underlined.
    using SpellCheck = std::function<QVector<QPair<int, int>>(QTextDocument *story)>;
    void setSpellCheck(SpellCheck check);
    // Bullets made by the host (its own list model): called with the cursor and whether to turn them on; without it the editor makes plain lists.
    using BulletMaker = std::function<void(QTextCursor &, bool on)>;
    void setBulletMaker(BulletMaker maker) { m_bullets = std::move(maker); }
    int spellMarks() const { return m_marks; }

    // The numbers or bullets of a list (the host's list model): the editor draws its own markers in the story's font, and a host that lets the person pick the numbers of a list (a click on
    // a marker) gives the editor what it needs to show and take that. Every hook is optional; a story with none of them is edited as before.
    struct NumberHooks {
        // The look of one item's marker when it has one of its own: the character format it is drawn in (sizes in the story's points) and its text. False: the marker is the editor's usual.
        std::function<bool(const QTextBlock &block, QTextCharFormat *look, QString *label)> markerLook;
        std::function<bool(const QTextBlock &block)> picked;   // whether this item's marker is one of the picked numbers (it is drawn highlighted)
        std::function<bool()> anyPicked;                       // whether any are picked in this story
        std::function<void()> release;                         // lets the picked numbers go (asked before a key, a click in the words, or Escape acts)
        std::function<void(const QTextBlock &block)> pick;     // a click on this item's marker
    };
    void setNumberHooks(NumberHooks hooks) { m_numbers = std::move(hooks); viewport()->update(); }
    // Where the marker of a list item is, in the editor's viewport pixels (the box the click on it is taken in, and the highlight); empty for a paragraph that is no list item, and for words that run turned.
    QRectF markerRect(const QTextBlock &block) const;
    // Where the story's own layout (its top left at the words' own origin) is in the viewport's pixels, when the words are shown turned (a quarter turn, the shape's angle, or a flip); the
    // identity for words that run level in a shape that is not turned.
    QTransform storyToViewport() const;

Q_SIGNALS:
    // Esc: the host takes the story and writes it (`keep` is true: Esc keeps the words, as it does in every app).
    void finished(bool keep);
    // The focus went to another place (a click on the page, another control): the host decides whether that ends the edit.
    void focusLeft();
    // A word was typed or a format was changed (for a host that shows the state of its ribbon).
    void formatChanged();

protected:
    bool event(QEvent *e) override;
    bool viewportEvent(QEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void moveEvent(QMoveEvent *e) override;
    void insertFromMimeData(const QMimeData *source) override;
    // What copy, cut, and drag put out: the words as the story holds them, without the line heights the editor gave its paragraphs.
    QMimeData *createMimeDataFromSelection() const override;

private:
    double scaled(double points);
    double unscaled(double shown) const;
    void refit();
    // Sets each paragraph's lines to the height the page's layout gives them (look.env), and works out how far the first line's baseline is from where the page has it.
    // Only the paragraphs from the one at position `from` to the one at `to` (all of them when `all`): a paragraph's lines depend on that paragraph alone, so the others keep theirs.
    void fitLines(double width, bool all, int from, int to);
    // Lays out the paragraphs `first` to `last` (no longer than the limit) as the page does and appends each one's pitch (pixels; 0: none) to `heights`; `baseline` is the first line's, when `first` begins the story.
    void pitchesOf(const QTextBlock &first, const QTextBlock &last, double width, double k, QVector<double> *heights, double *baseline);
    void setLineHeights(const QTextBlock &first, const QVector<double> &heights);   // (heights for the paragraphs from `first`; a height of 0 gives the paragraph its own back, a negative one leaves it as it is)
    void restoreLineHeights(QTextDocument *story) const;
    // Whether the words are set in the page's columns (a box with several, whose words wrap, and are not turned); and, as of the last fit, whether they are short enough to be.
    bool columnsOn() const { return m_look.columns > 1 && m_look.wrap && m_look.env && !turned(); }
    int columnWidthFor(int availWidth) const;
    void planColumns(int roomWidth, double availHeight);
    bool atColumns(const QPointF &own, QPointF *story) const;
    bool turned() const { return m_look.quarterTurns == 1 || m_look.quarterTurns == 3; }
    QTransform turnTransform() const;   // the turned words' own place to the editor's pixels
    QTransform frameTransform() const;  // the frame's own axes to the editor's pixels (the shape's angle and flips)
    void placeOver();
    void placeRoom();   // the room the outline gives the words, from the frame and the insets the host gave
    void wrapAt(int width);
    bool turnedViewportEvent(QEvent *e);
    void marksChanged();
    void mergeFormat(const QTextCharFormat &f);

    ShapeTextLook m_look;
    QMarginsF m_givenInsets;   // the insets the host gave (m_look's are those with the room of the outline added)
    SpellCheck m_check;
    BulletMaker m_bullets;
    NumberHooks m_numbers;
    bool m_changed = false, m_done = false, m_refitting = false;
    int m_marks = 0;
    int m_laidOut = 0;
    bool m_fitAll = true;   // every paragraph's lines are to be worked out again (the words were just given, or the width changed)
    int m_dirtyFrom = -1, m_dirtyTo = -1;   // the words changed since the lines were last fitted: from here to here (-1: nothing)
    int m_fitWidth = -1;
    std::optional<double> m_pageBaseline;   // the page's first baseline in the editor's pixels, as of the last fit
    double m_lineShift = 0;   // pixels: how far the editor's first baseline is moved to sit where the page's is (look.env)
    QString m_defaultName;   // the name of the font the words that name none follow (the page's body or heading font)
    QString styleNameFor(int weight, bool italic) const;
    void restoreStyleNames();
    bool m_styledRuns = false;   // runs were given a style name for the editor (taken off again in take() and snapshot())
    QFont::HintingPreference m_hinting = QFont::PreferDefaultHinting;   // the story's own, given back by take()
    QRect m_frame;          // the box given to begin(): the shape before its turn, in the parent's pixels
    QRectF m_room;          // the room the outline gives the words, in the frame's own axes (the whole frame when it gives none)
    bool m_own = false;     // the words are laid out in the frame's own axes and painted by the editor through a transform (a quarter turn, the shape's angle, or a flip down)
    QPointF m_turnOrigin;   // turned words: where the story's top left is, in the words' own axes (the insets, and the anchor's room)
    bool m_turnDragging = false;
    std::unique_ptr<QTextDocument> m_story;
    QPointer<QWidget> m_back;
    // Where each column's lines are drawn (empty: the words are drawn as one column): the story's y where the column's first line begins, the column's place across, and how
    // far the lines sit down from where the story's own layout has them (so that each line is where the page has it).
    struct ColumnCut {
        int column = 0;
        double top = 0, dx = 0, dy = 0;
    };
    QVector<ColumnCut> m_cuts;
    double m_columnPitch = 0;   // the distance across from one column's left to the next's
    QString m_planKey;          // what the cuts were made for
    QHash<qint64, double> m_originals;   // the sizes shown at a zoom, each with the size it was (so that they are given back exactly)
};

} // namespace jp
