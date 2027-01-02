#pragma once
namespace jp { class ShapeTextEdit; }
// The view of the document's pages: a continuous column of pages on a gray ground, or several across, drawn at a zoom of 10% to 500%.
// Only the pages in view are made (the paginator keeps where each starts, and makes a page when it is asked for) and the rest of the
// document is laid out in the background, so the first page shows at once, and the number of pages grows while a long document is
// worked out. The view also takes the keyboard and the mouse: the caret is drawn on the page that holds it, and what is typed goes to
// the story through the commands of core/editops.h.

#include "core/chartimport.h"
#include "flow/tabledata.h"
#include "flow/tableflow.h"
#include <vector>
#include "app/pagepaint.h"
#include "app/pastedefaults.h"
#include "app/pasteoffer.h"
#include "app/stylearea.h"
#include "core/autoops.h"
#include "core/snapguides.h"
#include "core/contentcontrolops.h"
#include "core/document.h"
#include "core/editops.h"
#include "core/formfieldops.h"
#include "core/permranges.h"
#include "core/pictureops.h"
#include "core/picturecrop.h"
#include "core/tableops.h"
#include "core/pathops.h"
#include "core/writedoc.h"
#include "ole/embedobj.h"
#include "text/composingtext.h"
#include "wml/wmlhtmlread.h"

#include <QAbstractScrollArea>
#include <QPixmap>
#include <QPointer>
#include <QTextCursor>
#include <QTimer>
#include <atomic>
#include <functional>
#include <QHash>
#include <memory>
#include <optional>

class QMenu;
class QMimeData;
class QMouseEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QTextDocument;

namespace jp {
class LayoutCache;
}

class QToolButton;

namespace jp {
class GrammarCheck;
}

namespace jp::write {

namespace mail {
struct BarcodeField;
}

class SpellCheck;

class PageView : public QAbstractScrollArea {
    Q_OBJECT
public:
    enum class ZoomMode { Percent, PageWidth, OnePage, ManyPages };
    // The local document files (.docx, .doc, .rtf...) a drag holds, at most 20.
    static QStringList documentFilesIn(const QMimeData *mime);
    // A document opened read-only: the keys that move the caret work, and nothing is typed, dropped, or dragged.
    void setReadOnly(bool on)
    {
        m_readOnly = on;
        if (on) cancelGuideDrag();   // (the guides stay as the document has them; none is pulled while it is held)
    }
    bool readOnly() const { return m_readOnly; }
    // A counted block on every change of the text while a search that reads a copy of it is under way: it is not the read-only state, which it never touches. Typing, pasting, dropping, an input method,
    // Undo, Redo, and the commands of the window all stop at editsBlocked().
    void beginSearchBlock() { ++m_searchBlocks; }
    void endSearchBlock() { if (m_searchBlocks > 0) --m_searchBlocks; }
    bool searchBlocked() const { return m_searchBlocks > 0; }
    // True while the whole document is held (read only, or a search under way): what the commands that are never allowed in a document protected for forms ask.
    bool editsBlocked() const { return m_readOnly || m_searchBlocks > 0; }
    // What an edit that lands on the range from..to of a story asks: held as above, except that a document protected for forms lets text be edited where the protection leaves sections out (and
    // there only: a range that reaches into a section it holds is refused). Every edit asks for the place it will change, never where the caret is.
    bool editsBlockedAt(QTextDocument *story, int from, int to) const;
    // The numbers (or bullets) of a list, picked out by a click on one of them or by the command: the commands of the look of characters change them, and nothing is typed, deleted, pasted, or
    // dragged while they are (the caret's move, Escape, or a click in the text lets them go).
    bool numbersPicked() const;
    // Picks out the numbers of the level of the list that the paragraph at `position` is an item of; false where it is none.
    bool pickNumbers(int position);
    void releaseNumbers();
    // The same for the list item `block` of the words being typed in a text box (the editor draws its own markers, so it asks for the pick); false where the paragraph is no list item.
    bool pickBoxNumbers(const QTextBlock &block);
    // The editor of the words of a box when the commands of the look of characters are for them: none while the numbers of a list in the box are picked (those commands change the numbers).
    ShapeTextEdit *typingEditor() const { return m_shapeEditor && !boxNumbersPicked() ? m_shapeEditor : nullptr; }
    bool boxNumbersPicked() const;
    // The number or bullet of each list item on a page (in the text, and in the cells of tables): the item's first position, and the marker's rectangle in page coordinates.
    QVector<QPair<int, QRectF>> pageMarkers(int page);
    // The paragraph (where it begins) whose number or bullet is under the point of the view, -1 for none.
    int numberAt(const QPoint &viewPoint);
    // Where the number or bullet of the paragraph at `position` is in the view (false where the page that has it is not laid out, or it has none).
    bool numberRect(int position, QRect *rect);
    // `entry`: the key puts a letter in or takes one out (a document protected for forms lets that be done inside a content control that a person fills in).
    bool keyEditsBlocked(int key, Qt::KeyboardModifiers m, bool entry = false) const;
    // What typing, choosing, or ticking that lands on the range from..to asks: held as editsBlockedAt says, except inside a content control that is filled in (a document protected for forms).
    bool fillBlockedAt(QTextDocument *story, int from, int to) const;
    bool fillBlockedAtSelection() const { return fillBlockedAt(m_cursor.document(), m_cursor.selectionStart(), m_cursor.selectionEnd()); }
    // The tools that put something where a press lands (a shape, a table line) are held as above; in a document protected for forms each press is judged at the place it begins.
    bool toolsBlocked() const { return m_searchBlocks > 0 || (m_readOnly && !m_formsOnly); }
    // For a command that changes whole paragraphs (alignment, indents, list, style) or a whole table: held unless every paragraph the selection touches (the table the caret is in, all of it) lies wholly inside open
    // parts, as a document protected so that only parts may be edited has it. As editsBlockedAtSelection in any other case.
    bool editsBlockedAtParagraphs() const;
    bool editsBlockedAtTable() const;
    bool editsBlockedAtSelection() const { return editsBlockedAt(m_cursor.document(), m_cursor.selectionStart(), m_cursor.selectionEnd()); }
    // A document protected for filling in forms: the text is held read only, but the form fields can be filled in (typing, Space on a check box, a click on a drop-down, and Tab and
    // Shift+Tab from field to field), and so can a section the protection leaves out. Undo and Redo take back and do again the fills made since (and only those).
    void setFormsOnly(bool on);
    bool formsOnly() const { return m_formsOnly; }
    // A document protected as read only or for comments only that has parts everyone may edit (range permissions, w:permStart with w:edGrp "everyone"): the text is held read only, except
    // inside those parts (typing, deleting, pasting, formatting, and Undo and Redo of those edits). Named people and other groups stay locked.
    void setPartsOpen(bool on);
    void setPartsShaded(bool on) { m_partsShaded = on; viewport()->update(); }
    bool partsOpen() const { return hasOpenParts(); }   // (a document with no part left open is held as before: the new path is for one that has some)
    // Whether any part everyone may edit is honored (so that commands that act where the caret is are worth offering).
    bool hasOpenParts() const { return m_partsOpen && m_doc && !permRanges().tooMany && !permRanges().open.isEmpty(); }
    // Whether the place is inside a part everyone may edit (the same answer the edits are judged by); false where the document has none or the view does not honor them.
    bool inOpenPart(int from, int to) const;
    // The text field typed in last is finished (a number or a date put in its picture): done when the caret leaves it, and by the window before a save or a print.
    void finishFormEntry(bool wherever = false);

    explicit PageView(QWidget *parent = nullptr);
    ~PageView() override;

    // The document shown (not owned; it must outlast the view or be taken away with null first).
    void setDocument(WriteDoc *doc);
    WriteDoc *document() const { return m_doc; }
    QTextCursor &cursor() { return m_cursor; }
    const QTextCursor &cursor() const { return m_cursor; }
    void setCursor(const QTextCursor &c);
    // Puts the cursor (a selection, as a search finds it) where `c` is and shows it: the pages are laid out as far as it if they are not yet, and the window
    // scrolls to put it in the middle when it was out of the window.
    void showCursor(const QTextCursor &c);

    // ---- marks over the pages for review: a bar in the margin beside each line a tracked change touches, a marker in the margin for each comment, and (with `deletions`) a balloon
    // for each deletion in place of its text. Nothing here is the document's.
    struct ReviewMarks {
        bool changeBars = false, formatBars = false, comments = false, deletions = false, carets = false;   // carets: a mark where deleted words were left out of the line
        bool operator==(const ReviewMarks &o) const { return changeBars == o.changeBars && formatBars == o.formatBars && comments == o.comments && deletions == o.deletions && carets == o.carets; }
    };
    void setReviewMarks(const ReviewMarks &marks);
    ReviewMarks reviewMarks() const { return m_reviewMarks; }

    // ---- zoom: 1 is 100%, from 0.1 to 5
    static constexpr double kLeastZoom = 0.1, kMostZoom = 5.0;
    double zoom() const { return m_zoom; }
    ZoomMode zoomMode() const { return m_mode; }
    void setZoom(double zoom);
    // Page Width fits the page to the width of the window, One Page the whole page in the window, Many Pages `across` pages by `down`.
    void setZoomMode(ZoomMode mode, int across = 2, int down = 1);
    int pagesAcross() const { return m_across; }
    // Page movement: the pages in a column (the usual), or all in one row that the window scrolls side to side.
    // Draft: the pages run on without edges, shadows, headers, or footers, a dotted line (named for a page or section break) where each ends.
    void setDraft(bool on);
    // Web Layout: the text is set as one column as wide as the window, with no page edges or breaks shown (the document's own pages come back when it ends).
    void setWebLayout(bool on);
    bool webLayout() const { return m_web; }
    bool draft() const { return m_draft; }
    // The style area (a strip at the left that names each paragraph's style beside its first line, in Draft view only): its width in pixels as the person set it, 0 for none (the strip is
    // not made until a width is set). Read Mode and the other views leave it out. A click on a name selects the paragraph; a double click on it asks for its style's box.
    void setStyleAreaWidth(int width);
    int styleAreaWidth() const { return m_styleWidth; }
    void setStyleAreaSuppressed(bool on);
    StyleArea *styleArea() const { return m_styleArea; }
    // The names of the paragraphs that begin on the pages on show, with where their first lines are in the viewport; how many paragraphs were looked at to find them since the view was made.
    QVector<StyleRow> styleRows();
    qint64 styleParagraphsLooked() const { return m_styleLooked; }
    // Selects the paragraph that has a position.
    void selectParagraphAt(int position);
    // While a header or footer is edited the page's own text is shown dimmed (the usual), or left out.
    void setShowBodyWhileEditingHeader(bool on);
    bool showBodyWhileEditingHeader() const { return m_showBodyInHeader; }
    void setSideToSide(bool on);
    bool sideToSide() const { return m_sideToSide; }

    // ---- pages
    // The number of pages a page made for the view shows (NUMPAGES), -1 where the page isn't made or shows none: what the page says, for the tests.
    int shownTotal(int index) const;
    int pageCount() const;         // the pages laid out so far
    bool pagesComplete() const;    // whether those are all the document has
    int currentPage() const;       // the page the caret is on, from 0
    int topPage() const;           // the page at the top of the window
    int firstPageOnShow() const;   // the first page that is not wholly above the window (or just above it)
    int sectionOfPage(int index);  // the section the page begins in (the caret's section for a page not laid out, and in a header, footer, or note)
    void goToPage(int index);
    // The pages that are drawn: the rectangle of page `index` in the window.
    QRect pageRect(int index) const;
    // A page made into a picture `width` pixels wide, as printed (for tests and thumbnails).
    QImage pageImage(int index, int width, bool drawings = true);
    // The caret: where it is in the window, if it is on a page that is shown.
    bool caretRect(QRect *rect);
    // The line of text at a position of the document, as a rectangle of the viewport (a caret's place); false when that page is not laid out.
    bool positionRect(int position, QRect *rect);
    // The caret's line on its page (from 1, counted from the top of the page) and column in that line (from 1); false where the caret is not in the page's own text.
    bool caretLineColumn(int *line, int *column);
    // Draws the caret while the view has not the keyboard (for screenshots).
    void setCaretWithoutFocus(bool on) { m_caretWithoutFocus = on; viewport()->update(); }

    // ---- showing
    void setShowMarks(bool on);
    void setShadeFields(bool on);   // the fields shaded gray on the screen (never in print or a PDF)
    bool shadeFields() const { return m_shadeFields; }
    bool showMarks() const { return m_marks; }
    // The kinds of mark (tp::special bits) shown whether or not Show/Hide is on (Options > Display), and the kinds the page shows now.
    void setAlwaysMarks(int kinds);
    int alwaysMarks() const { return m_alwaysMarks; }
    int shownMarks() const { return m_marks ? int(tp::special::All) : m_alwaysMarks; }
    // The words the Find pane found, as ranges of the document's text: drawn on a yellow band until it sets none.
    void setFindHighlights(const QVector<QPair<int, int>> &ranges);
    const QVector<QPair<int, int>> &findHighlights() const { return m_findHighlights; }
    // How the Find pane says where its words are in the story of a header, a footer, or a note (given that story): drawn with the others.
    void setFindSideMatcher(const std::function<QVector<QPair<int, int>>(const QTextDocument *)> &matcher);
    // The header, footer, or note being edited (null while the text is), and how to go to one: edits the one that has the story on a page that shows it (`page`, from 0, says which);
    // false where no page shows it.
    const QTextDocument *editedSideStory() const { return sideStory(); }
    // Collapses or opens the heading whose paragraph holds the position (what the little triangle by a heading does); false where there is no such heading.
    bool toggleHeadingCollapsed(int position);
    bool enterSideStory(QTextDocument *story, int *page = nullptr);
    // Whether a page shows the header, footer, or note, so that enterSideStory can take the view there (not in the Web and Draft views, and not for one no page uses).
    bool showsSideStory(QTextDocument *story);
    // Where in the text the text box whose words are being typed in is (-1 when no box is).
    int shapeEditorAt() const { return m_shapeEditorAt; }
    // The faint edges of the cells of tables that have no lines (View Gridlines).
    void setShowGridlines(bool on);
    // The drawing grid and the alignment guides for objects set at a place on the page (a person's choice, not part of the document): what shows, and what an object dragged or sized by the
    // mouse snaps to. Nothing is looked at while a drag runs when neither snaps. Alt held keeps one drag free.
    void setObjectSnap(const SnapOptions &options);
    const SnapOptions &objectSnap() const { return m_snap; }
    // How many sets of targets were gathered and how many snaps worked out since the view was made (a drag with both off adds none).
    int snapGathersForTest() const { return m_snapGathers; }
    int snapStepsForTest() const { return m_snapSteps; }
    int snapLineCountForTest() const { return m_pictureDrag.lines.size(); }
    // Where Edit Points shows the points of the selected shape now, in the window's pixels (empty when it is not on).
    QVector<QPointF> shapePointPositionsForTest() { return pointViewPositions(); }
    // Guides the person pulls out of the rulers (Print Layout): a thin line across every page at a place measured from the page's top-left, `h` for the horizontal lines (from the top), `v` for
    // the vertical ones (from the left), in points. Objects dragged or sized by the mouse snap to them (Alt keeps a drag free). They belong to the document (WriteDoc::rulerGuides: its windows
    // agree, and a .docx or .odt file keeps them); they are not printed or exported, and Undo does not take them back. The window can hide them (View > Ruler Guides): hidden, none shows,
    // snaps, or is taken up, and none is pulled out.
    static constexpr int kMostGuides = 100;
    const office::wml::RulerGuideSet &pageGuides() const;
    int guideCount() const { return int(pageGuides().h.size() + pageGuides().v.size()); }
    bool showGuides() const { return m_showGuides; }
    void setShowGuides(bool on);
    // A drag of a guide begins (a new one from a ruler, or the existing one at `index` of the list of its direction); false where none can (not the print layout, or the limit is reached).
    bool beginGuideDrag(bool horizontal, int index = -1);
    // The pointer is at this place of the view's window: left of or above the window means the guide is back on its ruler, and is let go of at the release.
    void moveGuideDrag(const QPoint &at);
    void endGuideDrag();
    void cancelGuideDrag();
    bool guideDragging() const { return m_guideDrag.active; }
    SnapTargets snapTargetsForTest(int page, const QVector<int> &except, const QRectF &near = QRectF()) { return snapTargetsOnPage(page, except, near); }
    bool showGridlines() const { return m_gridlines; }
    // Spelling as you type: misspelled words get a red wave on the screen. The checking is the document's own, found a paragraph at a time for the pages in view.
    // (The check of what is being edited: the header's or footer's while one is, else the text's.)
    SpellCheck *editedSpelling() const { return (m_hf.active || m_note.active) && m_hfSpell ? m_hfSpell.get() : m_spell.get(); }
    SpellCheck *spelling() const { return m_spell.get(); }
    bool spellingEnabled() const { return m_spellOn; }
    // Grammar as you type: grammar and style issues of the text get a blue dotted line on the screen (the check is on a thread of its own, a paragraph at a time).
    GrammarCheck *grammar() const { return m_grammar.get(); }
    bool grammarEnabled() const { return m_grammarOn; }
    void setGrammarEnabled(bool on);
    // Follows the link at a position of the text as a Ctrl+click does (a web or email address is handed on, a link to a bookmark or a reference moves the caret); false where there is none.
    bool followLinkAt(int position);
    // Content controls: a click on one acts on it (a check box flips; a list or a date asks the window, with controlChoiceWanted, to show its choices; the placeholder of a text box is
    // selected). The same for Enter, Space, or Alt+Down with the caret inside one. False where there is no control to act on (the click or the key is an ordinary one).
    bool clickInControl(int position, const QPoint &viewportPos, const QPoint &globalPos, int clicks = 1);
    // The control whose words (on one line: its box) the point of the window is on; the caret position a click there gives is beside the control's atoms, not always inside them.
    write::ContentControl controlUnder(int position, const QPoint &viewportPos);
    bool activateControlAtCaret(int key, const QPoint &globalPos);
    // Legacy form fields: a click on a check box ticks or clears it, on a drop-down asks the window (formChoiceWanted) to show its entries; false where it is no such field or it can't be
    // filled in here (a read-only document, or one held for comments). The keys: filling in a text field (typing, Backspace, Delete), Space on a check box, Enter or Alt+Down on a
    // drop-down, and, with the document protected for forms, Tab and Shift+Tab.
    bool clickInFormField(int position, const QPoint &globalPos, int clicks);
    bool formKey(QKeyEvent *e);
    bool formHistoryOpen(bool redo) const;
    void goToFormField(const write::FormField &here, bool backward);
    void announceFormStop(const QString &name, const QString &kind);   // what a screen reader is told when Tab lands on a field or a control
    bool formEntryField(write::FormField *out) const;
    void enterInFormField(const write::FormField &field, int key, const QString &typed);
    bool pasteIntoFormField();
    // A click on the button at the end of the repeating section the caret is in adds an item; a picture put in the picture control at the place (a drop): false where there is none.
    bool clickOnAddItem(const QPoint &viewportPos);
    bool putInPictureControl(int at, const QByteArray &bytes, const QString &name);
    // The controls drawn with a box (the caret's has an outline and its title), worked out again when the text changes.
    const QVector<ControlMark> &controlMarks();
    // Field shading on the screen (never in print or a PDF): 0 never, 1 always, 2 only the field the caret is in. Kept in Options > Display. The places of the fields it shades.
    void setFieldShading(int mode);
    int fieldShading() const { return m_fieldShading; }
    const QVector<ControlMark> &fieldMarks();
    // The parts everyone may edit, shown (shaded) while no protection holds the rest, so that the person sees what will stay open.
    const QVector<ControlMark> &partMarks();
    // Edits the footnote whose mark is at the position (a double click on a mark), at the foot of its page; false where there is no mark.
    bool openNoteAt(int position);
    // An endnote is edited where the pages set it, in the text's own story: the caret is in its words (not in a footnote, a header, or a footer).
    bool inEndnote() const;
    // The caret into the words of the endnote whose reference is at `position` (or just before it), at their start; false where there is none.
    bool openEndnoteAt(int position);
    // From the words of an endnote back to just after its reference; false where the caret is in none.
    bool leaveEndnoteAtReference();
    // The place a menu is for: where the last right click was (a click inside a selection leaves the selection and the caret as they were), else the caret.
    int contextPosition() const { return m_contextAt >= 0 ? m_contextAt : m_cursor.position(); }
    void setSpellingEnabled(bool on);

    // ---- editing (each is a step that undoes)
    // The words typed in the last run of typing: letters typed one after the other with the caret where the last one left it, and nothing done in between. Empty when there is no run, or
    // the run is longer than kMaxTypedRun (it is not kept). typedRunChanged() is said when a run begins and when one is let go, not for each letter.
    static constexpr int kMaxTypedRun = 1000;
    QString typedRun() const { return m_typedRun; }
    void endTypedRun();
    // Types `run` again at the caret (over the selection), letter by letter as typing does, with the same corrections, as one step. The run it is given is not a new run.
    void repeatTyping(const QString &run);
    void undo();
    void redo();
    static bool smartCutPaste();
    void cut();
    void copy();
    void paste();
    // Paste in the form Set Default Paste says for where the clipboard's content came from (this document, another, or another program); Keep Source Formatting, Merge Formatting, or Keep Text Only.
    void pasteDefault();
    static QVector<PasteDefaultRow> pasteDefaultRows();
    // Set Default Paste for list items beside a list (edit/pasteDefaultLists: -1, as they come, or a ListPaste) and for spreadsheet cells (edit/pasteDefaultCells: -1, as words; kCellsWithTheirLook, or no value, a table with the look the cells had; or a TablePaste);
    // Paste (Ctrl+V and the ribbon) does what is set when the clipboard holds that, the choice fits where the caret is, and the form set for where it came from is Keep Source Formatting.
    static std::optional<ListPaste> pasteDefaultLists();
    static std::optional<TablePaste> pasteDefaultCells();
    // The stored value of edit/pasteDefaultCells that says: a table with the look the cells had (what a person who never chose gets).
    static constexpr int kCellsWithTheirLook = 99;
    static bool cellsPasteAsWords();   // the box was set to As words (-1): what it always meant
    // The Spike: Ctrl+F3 cuts the selection onto it (each cut is added after the ones before), Ctrl+Shift+F3 pastes everything on it, in order, as one step, and empties it. It is kept
    // while the program runs, and is the same for every window. (Formatting stays, as it does for a cut.)
    void cutToSpike();
    void pasteSpike();
    static int spikeCount();
    static void emptySpike();
    // The Clipboard pane's history keeps what the last copy left in this file's statics with each item, and gives it back when the item is put back, so that an older item pastes as it did when it was the newest.
    static void keepOwnCopiesInClipboardHistory();
    // Everything done between these two is one step of Undo (the Clipboard pane's Paste All).
    void beginPasteGroup();
    void endPasteGroup();
    static void setSpikeByteLimit(qint64 bytes);   // (the tests make it small)
    // Paste with a choice: keep the source's formatting (as Paste), merge with the formatting around (the emphasis stays), text only, a picture, or the clipboard's HTML. Which of them the
    // clipboard can give now.
    enum class PasteKind { Keep, Merge, TextOnly, Picture, Html, Rtf };
    bool canPaste(PasteKind kind) const;
    void pasteAs(PasteKind kind);
    // After a paste, the Paste Options button offers the other ways to paste the same clipboard. The offer holds until anything else changes the text or the caret moves.
    bool pasteOptionsAvailable() const;
    // Takes the last paste back (one step) and pastes the clipboard again the way `kind` says; false when the offer is over or the clipboard has nothing for `kind`.
    bool changeLastPaste(PasteKind kind);
    // The choices for what a paste brings: list paragraphs go on with the list beside them, begin one of their own, or take the look of the list beside them; spreadsheet cells (the clipboard's HTML
    // table, or text of tab-separated lines) are a table, a table in the cell the caret is in, or, with the caret in a table, new rows or cells written over its own (core/tableops.h, TablePaste).
    // A choice is one step that undoes. Paste itself (Ctrl+V) is none of them: list items and tab-separated words go in as they came.
    void pasteListAs(ListPaste how);
    bool caretBesideList() const;   // the caret is in a list item, or in the paragraph after one
    // Whether the clipboard may hold cells (a look that parses nothing, for commands to be on or off by), and whether it does (parsed once for every clipboard, and kept).
    bool clipboardMayHaveCells() const;
    bool clipboardHasCells() const;
    // Whether a plain paste of the clipboard makes a table that keeps the look its page gave it (the caret is not in a table, and the page has one).
    bool clipboardHasStyledTable() const;
    bool canPasteCellsAs(TablePaste how) const;
    void pasteCellsAs(TablePaste how);
    // The cells on the clipboard as one picture (the picture the copy carries, else drawn from the cells), put in as a picture is.
    bool canPasteCellsAsPicture() const;
    void pasteCellsAsPicture();
    bool changeLastPasteCellsPicture();
    // The cells as new columns of the table the caret is in (after the caret's cell, filled from its row down).
    bool canPasteCellsAsColumns() const;
    QString columnsRefusal() const;   // why not, in words (empty when they can)
    void pasteCellsAsColumns();
    bool changeLastPasteColumns();
    // Opens the menu of the Paste Options button (the Ctrl key tapped after a paste does this); false when there is no offer. Esc ends the offer (false when there is none).
    bool openPasteOptions();
    bool endPasteOptions();
    // The key whose tap opens them: Ctrl (on a Mac the key named Control, which Qt calls Meta); tests can force another (0: the system's).
    static int pasteOptionsKey();
    static QString pasteOptionsKeyName();
    static void setPasteOptionsKeyForTest(int key);
    bool changeLastPasteList(ListPaste how);
    bool changeLastPasteCells(TablePaste how);
    // What the last paste has choices for.
    bool lastPasteHasListItems() const { return m_lastPaste.lists; }
    bool lastPasteWasCells() const { return m_lastPaste.cells; }
    bool lastPasteStartedInTable() const { return m_lastPaste.inTable; }
    // After AutoCorrect changes a word as it is typed, a button offers three things: take the change back (one step that undoes; the word stays as typed), stop making that change (it is taken
    // back, and the list or switch it came from is changed), and open the AutoCorrect settings. The offer holds until anything else changes the text or the caret moves; Alt+Shift+F10 opens the menu.
    bool autoFixAvailable() const;
    const write::AutoFix &autoFix() const { return m_autoFix; }
    bool undoAutoFix();
    bool stopAutoFix();
    void openAutoCorrectOptions();
    // Opens the button's menu (the command "AutoCorrect Options Menu", Alt+Shift+F10 unless the person changed it); false when no change is offered.
    bool openAutoFixMenu();
    void selectAll();
    void insertText(const QString &text);
    void typeKey(int key, Qt::KeyboardModifiers modifiers);   // the keys that edit and move, as the keyboard sends them

    // ---- headers and footers
    // A header or footer being edited: the text of the page dims, the caret and every edit are in its story, and Esc, a double click in the text of a page, or leaveHeaderFooter ends it.
    struct HeaderFooterEdit {
        bool active = false;
        int section = 0, slot = 0, page = 0;   // the section and slot it is of, and the page it is edited on
        bool footer = false;
        QTextDocument *story = nullptr;
    };
    // The part of a page a point is in: the text, the area of the header above it, or the area of the footer below it.
    enum class Area { Body, Header, Footer };
    bool inHeaderFooter() const { return m_hf.active; }
    const HeaderFooterEdit &headerFooterEdit() const { return m_hf; }
    // Edits the header (footer) a page uses: its section's, in the slot that the page's number and place in the section choose. A blank one is made where there is none.
    // (Where there is none, an empty one is shown to be typed in, and is made in the document when something is put in it: leaving it as it is leaves the document as it was. With
    // `makeNow` it is made at once. A blank page, which an odd-page or even-page section break leaves, has none to edit.)
    bool enterHeaderFooter(int page, bool footer, bool makeNow = false);
    bool enterHeaderFooterFor(int section, bool footer, int slot, int page, bool makeNow = false);
    bool enterHeaderFooterAtCaret(bool footer);
    // Previous and Next section (-1 and 1) while a header or footer is edited: the same kind of one (header or footer) on the first page of the section before or after. False where there is none.
    bool enterNeighborSection(int step);
    // Go to Header and Go to Footer: the other one on the page being edited.
    bool enterOtherHeaderFooter(bool footer);   // for the page the caret is on (made at once: Insert > Header)
    void leaveHeaderFooter();
    // After a change to the sections or to their options: the header (footer) being edited is the one that its page uses now (else the one that is, made blank if `create`, else editing ends).
    void refreshHeaderFooter(bool create);
    Area areaAt(const QPoint &viewportPos);

    // ---- footnotes
    // A footnote being edited in place, at the foot of a page: the caret and every edit are in the note's own story (its number mark and the separator are not to be edited), and
    // Up and Down at the edges of its lines, Esc, or a click in the text leave it.
    struct NoteEdit {
        bool active = false;
        int id = 0, page = 0;   // the note (its w:id) and the page it is edited on
        QTextDocument *story = nullptr;
        int copy = 0;           // of the copies the pages set of it (it is set again for each citation), the one that is edited: its place in the order of the pages
        int number = 0;         // the number that copy has now (to tell its box from another copy's on the same page)
    };
    bool inNote() const { return m_note.active; }
    const NoteEdit &noteEdit() const { return m_note; }
    // Edits footnote `id` where the pages set it (the first page that has it). False where no page has it.
    bool enterFootnote(int id);
    // Back to the text: the caret where it was, or with `atReference` just after the note's reference.
    void leaveNote(bool atReference = false);
    // A header or footer and a note are never edited together: at most one of inHeaderFooter() and inNote() holds.
    bool sideModesExclusive() const { return !(m_hf.active && m_note.active); }
    // The section the caret is in (the text's, or that of the page whose header, footer, or note is being edited).
    int cursorSection();

    // ---- pictures
    // A picture in line with the words of the header or footer being edited: selected when the selection is the one character that is a picture there. Only the commands that
    // hold for it (its size, alt text, and Delete) reach it; the rest of the picture commands are for the text's pictures.
    int selectedSidePicture() const;
    void selectSidePicture(int position);
    bool sidePictureRect(int position, QRectF *rect);
    int sidePictureAtPoint(const QPoint &pos);
    // The picture the size, alt text, and decorative commands are for: the text's, or the header's or footer's being edited.
    int selectedPictureForCommands() const { return m_hf.active ? selectedSidePicture() : selectedPicture(); }
    // A picture is selected when the selection is the one character that is a picture; handles at its corners and sides then change its size, and a drag on it moves it (a
    // picture in line goes to another place in the text, one set at a place on the page to another place there). Each is one step.
    enum class PictureHandle { None, TopLeft, Top, TopRight, Right, BottomRight, Bottom, BottomLeft, Left, Body, Rotate, Adjust, Point };
    // Crop With Handles on the selected picture of the text (the rule every app's crop follows, core/picturecrop.h): the picture shows its frame's eight handles; a drag of one moves that side
    // of the frame, a drag inside moves the picture in its frame, and each drag is one step when the button is let go. Enter, Esc, a click away, or another selection ends it. False where the
    // picture can't be cropped this way (not a picture, one that can't be changed, or one turned or flipped, whose handles would not lie on its sides).
    bool setCropMode(bool on);
    bool cropMode() const { return cropOn(); }
    // The place in the text of the selected picture, -1 for none.
    int selectedPicture() const;
    void selectPicture(int position);
    // The drawn objects selected together: the one selected (selectedPicture) and those added with Ctrl+click, in the order of the text; the same as selectedPicture alone where
    // none was added. The added ones go when the text changes or another object is selected on its own.
    QVector<int> selectedObjects() const;
    // Adds the object at `position` to the selection, or takes it out when it is in; the first one selected stays the selected picture. False where it can't be (none selected, or
    // not a drawn object).
    bool toggleObjectInSelection(int position);
    // Selects these objects together (the first is the selected picture).
    void selectObjects(const QVector<int> &positions);
    // Select Objects: a click chooses the drawn object under it and a drag draws a rectangle that chooses every object inside it (the way text is not selected, and no caret is put in the
    // words); Esc, or the command again, goes back to the text. The objects of the first kMostSelectableObjects in the text are looked at.
    void setSelectObjectsMode(bool on);
    bool selectObjectsMode() const { return m_selectObjectsMode; }
    static constexpr int kMostSelectableObjects = 5000;
    bool deleteSelectedObjects();
    void selectObjectsOfPage();
    // Group joins the selected objects into one (two or more, each set at a place on one page), Ungroup takes the selected group apart; each is one step, and false with a notice
    // when it can't be done.
    bool groupSelectedObjects();
    // Merge Shapes: the shapes selected together (two or more shapes or text boxes set at a place on one page, at most 64) become one outline, or the pieces they cut one another into; the first
    // selected keeps its look, words, and place in the text, the others go; one step. `*why` says it when nothing is done (and a notice is not sent); `*made` is the number of shapes made;
    // `*wordsLost` the number of the shapes taken out that held words (their words go; the window asks first, with mergeWordsLost). Work past a quick one runs on a thread of its own
    // between mergeBusy and mergeBusyEnded; the box that cancels it is the window's.
    bool canMergeSelectedShapes();
    // A merge that is running (it waits in a loop of its own) is told to stop: the window is closing.
    void cancelMerge();
    int mergeWordsLost();
    bool mergeSelectedShapes(pathops::Op op, QString *why = nullptr, int *made = nullptr, int *wordsLost = nullptr);
    std::function<void(int step, std::atomic<bool> &cancel)> mergeStepHook;   // (for tests: called on the worker before each step)
    // Distribute: the three or more objects selected together (each set at a place, on one page) are spread to equal gaps across or down, as one step.
    bool distributeSelectedObjects(bool horizontal);
    // An arrow key with a drawn object set at a place on the page selected moves it (and the others selected with it) one step: the grid's spacing with Snap to Grid on, else the program's nudge, or one pixel
    // with Ctrl. False (the key keeps its meaning in the text) for an in-line object, text being edited, or a document that cannot be changed. A run of the same key is one step of Undo.
    bool nudgeSelectedObjects(int key, Qt::KeyboardModifiers modifiers);
    // Edit Points: the points of the selected shape's outline are shown and pulled (Ctrl+click a point takes it away, Ctrl+click the outline puts one in); Escape, or another selection, ends it.
    void setEditPoints(bool on);
    void endShapePointsForStoryChange();
    // Edit Wrap Points: the outline of the selected picture's tight wrap, with a point to drag at each corner (Ctrl and a click on the outline puts one in, on a point takes it away).
    void setEditWrap(bool on);
    bool editingWrap() const { return m_editWrap; }
    bool editingPoints() const { return pointsActive(); }
    // Edit Points of a shape only (not Edit Wrap Points, which shows points too).
    bool editingShapePoints() const { return m_editPoints && pointsActive(); }
    // Connect joins the two objects selected with a glued connector of this kind (see connectObjects); the connector is then selected.
    bool connectSelectedObjects(const QString &preset);
    bool ungroupSelectedObject();
    // Regroup puts the parts of the group last taken apart back into one (each still there, set at a place, on one page); the parts are remembered as the file numbers them, for this document.
    bool canRegroup();
    bool regroupObjects();
    // Flip mirrors each selected object left to right or top to bottom, all as one step.
    bool flipSelectedObjects(bool horizontal);
    // The picture's rectangle in the window; false where it is not on a page that is drawn.
    bool pictureRect(int position, QRectF *rect);
    // The same on its page, in points from the page's corner (false for a picture in line, or one not on a page that is drawn).
    bool pictureOnPage(int position, QRectF *onPage);
    // Where the menu opens when the keyboard asks for it (the Menu key, Shift+F10), on the screen.
    QPoint menuAnchor();
    // A barcode field (a DISPLAYBARCODE field, which the page shows as its bars): its box in the window, by the position its field begins at (false where it is not on a page that is drawn), and the
    // field under a point of the window (its position, -1 for none).
    bool barcodeFieldRect(int begin, QRect *rect);
    // How many times the barcode fields have been looked for in the text (for tests).
    static int barcodeScansForTest();
    static int barcodeBoxesForTest();   // ... and how many boxes were worked out for them
    int barcodeFieldAtPoint(const QPoint &viewportPos);
    // The handle (or the picture itself) at a point of the window; and the point a handle is at.
    PictureHandle pictureHandleAt(const QPoint &viewportPos);
    bool pictureHandlePoint(PictureHandle handle, QPointF *point);   // (on the turned outline of a turned object)
    // The pointer over a sizing handle of an object turned by `degrees`: the nearest of the four sizing pointers to the way the handle points.
    static Qt::CursorShape sizeCursorFor(PictureHandle handle, double degrees);
    // How many times the rectangle of a picture has been worked out since the program began (a cost test).
    static qint64 pictureRectsComputedForTest();
    // The place in the text of the picture at a point of the window, -1 for none.
    int pictureAtPoint(const QPoint &viewportPos);
    // A picture from the bytes of a file, or an image (the clipboard's), at the caret in place of a selection; the picture is then the selection. The reason is told (notice) when it fails.
    bool insertPictureBytes(const QByteArray &bytes, const QString &name, PictureWrap wrap = PictureWrap::Inline);
    // A barcode (core/barcodeitem.h makes it from the settings) at the caret, as a floating picture; false, with the reason as a notice, where it can't be put.
    bool insertBarcodeSettings(const QJsonObject &settings);
    // An object of another app (libs/office/ole) at the caret, in place of a selection; it is selected when it is in. False, with a notice, where it can't be put in.
    bool insertObjectAtCaret(const office::ole::EmbeddedObject &object);
    // The positions of the objects of the body, in the order of the text (ours and other programs').
    QVector<int> objectPositions() const;
    // The rectangle of the object at `position` in the window (false where it is not on a page that is drawn), and the object under a point of the window (its position, -1 for none).
    bool objectRect(int position, QRectF *rect);
    int objectAtPoint(const QPoint &pos);
    // How many pixels of the window a point of the page takes now (what an object's frame is shown at).
    double pixelsPerPoint() const { return scale(); }
    // The object at `position` given new bytes and a picture (its size and place stay), as one step that undoes.
    bool replaceObject(int position, const office::ole::EmbeddedObject &object);
    // The object at `position` made a picture of what it shows, one step that undoes (its package goes from the file); or taken out.
    bool convertObjectToPicture(int position);
    bool deleteObject(int position);
    // An online picture with its title (its alt text) and, when `credit` is not empty, its credit line under it: one step.
    bool insertOnlinePictureBytes(const QByteArray &bytes, const QString &title, const QString &credit);
    bool insertPictureImage(const QImage &image, PictureWrap wrap = PictureWrap::Inline);
    // Replace with ^c: what Paste (keep source formatting) would put in, read from the clipboard once (the picture kept once, the page parsed once). None when the clipboard holds only plain words.
    struct ReplaceFill;
    std::shared_ptr<ReplaceFill> clipboardFillForReplace();
    // Puts it in place of the selection of `at` (a cursor in the text, a header, a footer, or a note), as Paste does, with Track Changes as it is; false, with nothing changed, where this place can't take it.
    bool fillWithClipboard(ReplaceFill &fill, QTextCursor &at);
    static bool fillIsOnlyAPicture(const ReplaceFill &fill);
    // A shape of the gallery, or a text box of a design, at the cursor; it is selected when it is in.
    bool insertShapeObject(const QString &preset);
    // Insert > Shapes: the next drag on the page draws this shape (a click puts in one of its usual size); Escape puts the tool down.
    void beginShapeDraw(const QString &preset);
    // The words of the selected shape or text box are typed in place: an editor over the shape (a double click, or a key typed with the shape selected). Escape, or a click elsewhere, puts the
    // words in the shape as one step that undoes.
    // (`typed` is what was typed with the shape selected, and goes after its words.)
    bool beginShapeTextEdit(const QString &typed = QString());
    // False when the words are refused (more than a box may hold): the person is told, and the edit stays open.
    bool endShapeTextEdit(bool keep = true);
    // The words being typed are put in the document: with `close` the edit ends, without it goes on (a recovery copy, a file written while the person types). False when refused.
    bool commitShapeText(bool close);
    // Shows words of a text box or shape of the text: the page scrolls to it, it is opened for editing, and the words from `from` to `to` of its story are selected. False when the box can't be opened for
    // editing (the document is read only, or the view shows no pages): it is then only chosen and brought into view.
    bool showTextBoxWords(int position, int from, int to);
    bool editingShapeText() const { return m_shapeEditor != nullptr; }
    // The editor over the shape while its words are typed in (the commands of the ribbon and the keys go to it), and the keyboard put back where the words are typed.
    ShapeTextEdit *shapeEditor() const { return m_shapeEditor; }
    void focusText();
Q_SIGNALS:
    // The look of the words being typed in a shape changed (the caret moved, or a format was set): the ribbon follows.
    void shapeTextLookChanged();
public:
    bool drawingShape() const { return !m_shapeDraw.isEmpty(); }
    bool insertIconObject(const QString &name);
    bool insertTextBoxObject(const TextBoxDesign &design);
    // Create Link: the selected text box is to be followed by the text box that the next click is on (an empty one); Esc, or a click elsewhere, leaves it. Break Link: the boxes after the selected one
    // become boxes of their own.
    void beginTextBoxLink();
    bool linkingTextBoxes() const { return m_linkFrom >= 0; }
    bool breakTextBoxLink();
    bool insertChartObject(ChartForm form);
    // The chart `index` of a file listed by core/chartimport.h at the caret, with its workbook as far as a document keeps it; false, with `problem`, when nothing went in. What the person is told goes to `notice`.
    bool insertChartFromFile(const jp::ChartFile &file, int index, QString *problem);
    // A Text Art in a style of the gallery at the cursor (its words to start from, the program's); it is selected when it is in.
    bool insertTextArtObject(const QString &styleId);
    // A drawing canvas at the cursor (a frame for shapes that go together); it is selected when it is in.
    bool insertDrawingCanvasObject();
    // The picture's size, wrap, and alt text, with the notice told when the change cannot be made.
    bool changeSelectedPicture(const std::function<bool(WriteDoc &, int)> &change);
    // A change to the document's drawn objects that is not made on the selected one (the Selection Pane's names, hiding, and order): made, and the pages drawn again.
    bool changeObjects(const std::function<bool(WriteDoc &)> &change);
    // `change` for every object picked (the first, and those added with Ctrl), as one step; the pick stays.
    bool changePickedObjects(const std::function<bool(WriteDoc &, const QVector<int> &)> &change);

    // ---- dragging text
    // The selected text as a drag carries it: its words, and a mark that it is this view's own; a drop of it on the view moves it (copies it, with the Ctrl key) as one step of the
    // history, and the text is selected where it went. Null where nothing is selected or the selection is in a header, footer, or note. The caller owns what it returns. (A press inside
    // the selection and a pull makes such a drag; test code drops what this returns.)
    QMimeData *prepareTextDrag();
    // Whether a press inside the selection begins a drag of it (Copy Formatting turns it off: a press there is the start of a new selection).
    void setTextDragAllowed(bool allowed) { m_textDragAllowed = allowed; }
    // Options > Advanced: whether a link is followed by Ctrl+click (true, the default) or by a plain click, and whether selected text can be dragged to move or copy it.
    void setLinkNeedsCtrl(bool on) { m_linkNeedsCtrl = on; }
    bool linkNeedsCtrl() const { return m_linkNeedsCtrl; }
    void setDragTextOption(bool on) { m_dragTextOption = on; }
    // What Options > Advanced starts with (the one place to change it): whole words on, smart paragraph selection on (turned off, a drag over a whole paragraph leaves its mark out).
    static constexpr bool kSelectWholeWordDefault = true, kSmartParagraphDefault = true;
    // Options > Advanced: a drag that takes in more than one word goes to the whole of the words at both ends, and a drag from the start of a paragraph to the end of its words takes the paragraph mark too.
    void setSelectWholeWordOption(bool on) { m_selectWholeWord = on; }
    void setSmartParagraphOption(bool on) { m_smartParagraph = on; }
    // Options > Advanced: typing over a selection replaces it (true, the default) or puts the new letters after it; the Insert key turns overtype mode (each letter typed replaces the one after the caret) on and off when it is let to.
    void setTypingReplaces(bool on) { m_typingReplaces = on; }
    void setInsertKeyOvertype(bool on) { m_insertKeyOvertype = on; if (!on) m_overtype = false; }
    bool overtype() const { return m_overtype; }
    // Extend mode (F8): the arrow keys, Home, End, Page Up, Page Down, and a click extend the selection from where it began, as with Shift. F8 again selects the word at the place where the mode
    // began, then its sentence, its paragraph, and the whole story (a step that selects no more than the step before is skipped); Shift+F8 goes one step back. Esc leaves the mode and keeps the
    // selection; any change to the text leaves it too, and that change is made to the selection.
    bool extendMode() const { return m_extend; }
    void extendSelection();
    void shrinkExtendedSelection();
    void leaveExtendMode();

    // Several selections at once: a press with Ctrl (and a drag, or a double click for a word) keeps the selection there is and adds another. The cursor() is the range made last; the
    // others are kept beside it. The commands of the look of characters and of paragraphs (lists, styles, borders, and their boxes), Copy, Cut, Delete, Backspace, and typing act on all of
    // them (a replacement or a removal is one step of the history); Paste is refused; every other command acts on the cursor()'s range alone, and any other click, key, or move of the caret
    // leaves the others.
    bool hasMoreRanges() const { return !m_more.isEmpty(); }
    // Every selected range, in the order of the document, as positions (those that touch are one).
    QVector<QPair<int, int>> selectedRanges() const;
    // Calls `fn` with a cursor on each range in turn (with the view's own cursor when there is one range); the changes it makes are one step of the history. With `byParagraph`
    // (a command of paragraphs) the ranges that share a paragraph are one, so that each paragraph is changed once.
    void forEachRange(const std::function<void(QTextCursor &)> &fn, bool byParagraph = false);
    // A cursor on each range, in the order of the document (a copy of the view's own cursor when there is one range); with `byParagraph` those that share a paragraph are one.
    QVector<QTextCursor> rangeCursors(bool byParagraph = false) const;
    // Whether `test` is true of every range.
    bool everyRange(const std::function<bool(const QTextCursor &)> &test) const;
    // True, with the person told to select one place, when several ranges are selected: a paste has no one place to go.
    bool refusePasteAtRanges();
    void clearMoreRanges();
    // Makes `ranges` (places in the body text, in any order) the selection: the first at or after the caret is the cursor's own, the rest are kept beside it. False when there is nothing to
    // select or the view is not on the body text. Nothing is changed in the document (a protected one too).
    bool selectRanges(const QVector<QPair<int, int>> &ranges);
    // Select Text with Similar Formatting: selects every stretch of the body text that looks like the selection's first run (core/similarops.h); the person is told when the search was cut short.
    void selectSimilarFormatting();

    // A dashed guide line across the pages at this row of the view (the vertical ruler shows it while an edge of the text area is dragged); -1 for none.
    void setGuideRow(int row)
    {
        if (m_guideRow == row) return;
        m_guideRow = row;
        viewport()->update();
    }
    int guideRow() const { return m_guideRow; }

    // Lays out every page now (for the count).
    void paginateAll();
    // The pages the window is set to show, laid out and drawn once more.
    void refresh();

    // The pen and the eraser of Draw Table: with the pen, a drag outside a table draws one cell of that size, and a drag across a cell draws a line that divides it (across or down, by the
    // way the drag goes); with the eraser, a drag from one cell to the next joins them. Esc, or setting None, lets the tool go.
    enum class TableTool { None, Draw, Erase, PaintBorder };
    // The border painter's pen: dragging along the lines of a table with PaintBorder on puts this line on them (a line that is not visible takes the borders off).
    void setBorderPen(const flow::TableLine &line);
    const flow::TableLine &borderPen() const { return m_borderPen; }
    void setTableTool(TableTool tool);
    TableTool tableTool() const { return m_tableTool; }

Q_SIGNALS:
    void typedRunChanged();
    void tableToolChanged();
    // Document files dropped on the pages (the window opens them).
    void documentsDropped(const QStringList &paths);
    void zoomChanged(double zoom);
    void styleAreaWidthDragged(int width);   // the person dragged the strip's edge
    void styleNameActivated(int position);   // a double click (or Enter) on a name: the paragraph is selected, and its style's box is wanted
    void pagesChanged();                    // how many pages there are, or whether all are known
    void caretChanged();                    // the caret moved or the selection changed
    void contentChanged();                  // the text was edited
    void controlPictureWanted(int start);   // a picture control was clicked: where its start is
    void formChoiceWanted(int begin, const QPoint &globalPos);   // a form field that is a drop-down was clicked (or asked for with a key): where its begin mark is, and where the menu goes
    void controlChoiceWanted(int start, const QPoint &globalPos);   // a content control that holds a choice (a list, a date) was clicked: where its start is, and where to show the choices
    void selectionMade();                   // a click or a drag with the mouse ended: the selection (or the caret) is where it was left
    void contextMenuWanted(const QPoint &globalPos);
    // A barcode picture was double-clicked (and selected): the barcode dialog edits it.
    void editBarcodeWanted();
    void editObjectWanted(int position);   // a double click on an object of another app, or Enter with it selected (its position in the text)
    void editBarcodeFieldWanted(int begin);   // a double click on a barcode field
    void grammarStopped();                  // the document is past the limit of work grammar checking may do: it has stopped (said once)
    void headerFooterModeChanged();         // a header or footer is edited now, or none is any more
    void extendModeChanged();               // extend mode (F8) went on or off
    void noteModeChanged();                 // a footnote is edited now, or none is any more
    void selectObjectsModeChanged(bool on);   // Select Objects was turned on or off (by Esc, too)
    void notice(const QString &text);       // a sentence for the person about what a command could not do
    void mergeBusy(const QString &text, std::atomic<bool> *cancel);   // a merge of shapes takes long: a box with Cancel is shown (it sets `*cancel`)
    void mergeBusyEnded();
    void linkFollowed(const QString &address, const QString &shown);   // Ctrl+click on a link to an address outside the document, with the words it shows (the window asks if need be, then opens it)

protected:
    bool viewportEvent(QEvent *e) override;   // (the tip of a link: where it goes, and its screen tip)
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void scrollContentsBy(int dx, int dy) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;
    bool event(QEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    bool m_documentDrag = false;   // what is being dragged over is a document file, which the window opens
    bool m_readOnly = false;
    int m_searchBlocks = 0;
    void announceNumbersPicked();
    void growShapeWithWords();   // (the words typed in a shape that fits them changed its height: the shape is put right at once)
    void boxEditChanged();   // (the words of the box changed: a pick of numbers that went with the step is let go)
    int m_numberCaret = -1;   // where the caret was put when the numbers were picked (a move of it lets them go)
    bool m_pickDescribed = false;   // (the description above is the picked numbers')
    QString m_descriptionBeforePick;   // (the view's accessible description while the numbers are picked: it says so, and this is given back)
    bool m_formsOnly = false;
    bool m_partsOpen = false;
    bool m_partsShaded = true;   // (false under a protection in which the parts do nothing: tracked changes, forms)
    // The parts everyone may edit, read from the text again after it changes (the story's own signal marks them stale).
    struct PermCache {
        QPointer<QTextDocument> story;
        QMetaObject::Connection link;
        bool valid = false;
        write::PermRanges ranges;
    };
    mutable PermCache m_perm;
    const write::PermRanges &permRanges() const;
    bool rangesOpen() const { return m_formsOnly || hasOpenParts(); }   // (a document held read only that leaves some text open: the edits there are judged by place)
    struct FormTyped {
        int kind = -1, caret = -1, undo = 0, revision = 0;   // the key typed in the field last (0: a letter), where the caret was left, and the story's history and revision then
    } m_formTyped;
    QTextCursor m_formEntry;   // inside the begin mark of the text field typed in last, until it is finished
    quint64 m_formFloor = 0;   // the last step of the history when the protection for forms began: Undo and Redo go no further back than that
    void contextMenuEvent(QContextMenuEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void inputMethodEvent(QInputMethodEvent *e) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery q) const override;
    bool focusNextPrevChild(bool next) override;

private:
    void sayTablesAreWords(const Clip &clip);
    bool copyToClipboard(const QByteArray &cutToken = QByteArray());   // Copy; false when nothing was copied because the notes of the selection are too long (said). A cut's token is kept with the copy, so a paste can tell it from the same words copied again
    // A cut of whole paragraphs with changes tracked: where the paragraphs are (as tracked deletions), and the token its copy carries. A paste of that copy in the same place in the same document is a move.
    struct CutMove {
        QByteArray token;
        quint64 docId = 0;
        QTextCursor from, to;
        bool toEnd = false;          // the paragraphs are the last of the document (their last mark stays, and the one before the first was taken with them)
        quint64 pastedStep = 0;      // the step of the paste of this copy, once it was pasted (0: not yet)
    };
    CutMove m_cutMove;
    struct Rendered;
    struct Hit {
        int page = -1;
        QPointF point;       // on the page, in points
    };
    std::shared_ptr<Rendered> rendered(int index);
    void dropRendered(int fromPage);
    void relayout();
    void applyZoomMode();
    void setScrollRanges();
    Hit hitAt(const QPoint &viewportPos);
    int positionAt(const Hit &hit);
    bool caretLine(int position, int *page, QLineF *line);   // in points on the page
    // The text box of a frame on a drawn page that holds a position of the story (a frame's paragraphs have no lines in the page's text), its layout, and the position in its own text.
    struct FrameSpot;
    static bool onEdgeLine(const FrameSpot &spot, int dir);   // whether the place is on the first (dir < 0) or the last line of its frame's text
    bool frameSpotAt(Rendered &r, int position, FrameSpot *spot);
    int moveVertical(int position, int direction);
    // The same, for the header or footer that is being edited: where its boxes on the page being edited put a position, and which position a point is at.
    bool hfCaretLine(int position, int *page, QLineF *line);
    bool hfSpotAt(Rendered &r, int position, FrameSpot *spot);
    int hfPositionAt(const Hit &hit);
    int hfLineEdge(int position, bool end);
    int hfMoveVertical(int position, int direction);
    Area areaOf(const Hit &hit);
    // A footnote's story and its Id where a point on a page is in the box of one; false where it is not.
    bool noteAt(const Hit &hit, QTextDocument **story, int *id, int *number = nullptr);
    // The page whose foot has the note (the first that has a box of it), -1 where none is found.
    int pageShowingNote(const QTextDocument *story);
    bool enterNote(QTextDocument *story, int id, int page, int number = 0);
    // After the pages were laid out again: the page the note being edited is on.
    void settleNote();
    // Whether the caret is in the first (dir < 0) or the last (dir > 0) line of the note being edited (not of a part of it that goes on from or to another page).
    bool noteLineAtEdge(int dir);
    // The parts the note being edited is shown in on the pages, each a page and the position in the note's story where the part begins: a note that goes on from a page to the next is a
    // part for each page, and a note cited on two pages is shown in a copy for each citation (the parts of a copy begin again at the start of the note). They are the parts of the copy
    // that `hintPage` has, in order.
    struct NotePart {
        int page = 0, from = 0, number = 0;
    };
    // Every copy of the note being edited that the pages set (by the number each has, the parts of one copy on consecutive pages), in the order of the pages.
    QVector<QVector<NotePart>> copiesOfEditedNote();
    // The copy being edited: the one that `m_note.copy` names while it has a part on `hintPage`, else the nearest to that page; -1 where none.
    int editedCopyIndex(const QVector<QVector<NotePart>> &copies, int hintPage) const;
    QVector<NotePart> partsOfEditedNote(int hintPage);
    // The copy that has the box clicked (or the first that has a part on the page): which copy is edited, and its number.
    void chooseCopy(int page, int number);
    static int partIndexAt(const QVector<NotePart> &parts, int position);   // the part that has a place of the note: the last that begins at or before it
    // The page that shows a place in the note being edited (in the copy being edited), -1 where none does; and the note's page made that of the caret.
    int pageOfNotePosition(int position, int *number = nullptr, int *copy = nullptr);
    void syncNotePage();
    // The caret (and a selection that began in an endnote's words) held in them: a click put it there, or a key moved it inside the note. False where it is in none, or a key took it
    // there from the text (which skips the notes, as ever).
    bool holdInEndnote(int movedFrom);
    // A place in the second or a later copy of an endnote (a copy that is shown and not edited) is the same place in the first copy; any other place is itself.
    int placeInFirstCopy(int position) const;
    // Leaves the endnote whose words the caret is in, for the text just after its reference.
    void leaveEndnote(int id);
    // Entering a header or footer (or a note) leaves the note (or the header or footer) that was being edited, which puts the caret back in the text: the one place the two modes meet.
    void leaveSideModeFor(bool noteMode);
    // The caret back in the text, where it was before a header, footer, or note was entered (the start of the text where that place is not known).
    void restoreBodyCursor();
    // The story being edited beside the text (a header or footer, or a note), the page it is edited on, and the boxes of that story on a drawn page.
    const QTextDocument *sideStory() const { return m_hf.active ? m_hf.story : m_note.active ? m_note.story : nullptr; }
    int sidePage() const { return m_hf.active ? m_hf.page : m_note.page; }
    // The header (footer) clicked: the one being edited, or another that the click goes to.
    bool takeFurnitureAt(const Hit &hit, bool footer);
    int pageShowing(int section, bool footer, int slot);
    // After an undo or a redo that was in `story`: the view shows where it was done.
    void followHistory(QTextDocument *story, const QTextCursor &at);
    int lineEdge(int position, bool end);
    void caretMoved(bool keepWanted = false);
    int m_movedFrom = -1;   // where the caret (or the end of a drag) was before the key or the drag that moved it, for the way it went; -1 when it is not known (a click)
    void ensureCaretVisible();
    void documentChanged(int position, int removed, int added);
    void paginationStep();
    void startPagination();
    void blink();
    double scale() const { return m_zoom * 96.0 / 72.0; }
    QRectF contentRect(int page) const { return m_rects.value(page); }

    // A drag on the selected picture: which handle, and where the picture was and is (in the window), until the button is released.
    struct PictureDrag {
        bool active = false, moved = false;
        PictureHandle handle = PictureHandle::None;
        int position = -1;
        QPointF from;
        QRectF start, now;
        QPoint scrollAtStart;
        bool floating = false;
        PictureInfo info;
        int adjust = 0;     // the yellow handle being pulled
        bool snapTargets = false;   // the places the box may snap to are gathered (for the page of the drag), in `targets`
        SnapTargets targets;
        QVector<QLineF> lines;      // the alignment guides to show now, in the window
        bool altHeld = false;       // Alt was held at the last move (a release keeps that, so the object lands where the lines show)
        QPointF at;         // where the pointer is, for a yellow handle or the turning handle
    };
    int m_adjustHandleHit = 0;
    bool m_editPoints = false, m_editWrap = false;
    int m_pointHit = -1, m_editPointsAt = -1;   // (the position, in the header or footer, of the shape Edit Points was begun on)
    bool pointsActive() const;
    // What the selected shape is, its yellow handles, and its points, worked out once for a selection and a revision of the text and kept (the pages ask on every mouse move and every paint).
    struct ShapeCache {
        bool valid = false, editPoints = false, editWrap = false;
        int position = -1, revision = -1;
        const QTextDocument *story = nullptr;   // (the text or the header or footer the shape is in; only compared, and the cache is dropped when one is entered or left)
        PictureInfo info;
        QVector<ShapeHandle> handles;
        QVector<QPointF> points;
    };
    mutable ShapeCache m_shapeCache;
    const ShapeCache &shapeCache() const;
    QVector<QPointF> pointViewPositions();
    // The yellow handles of the selected shape in the window (the shape's own number of each and its place), and the turning handle above the shape.
    QVector<std::pair<int, QPointF>> adjustHandlePoints();
    bool rotateHandlePoint(QPointF *point);
    QPointF turnedAboutCenter(const QPointF &p, const QRectF &frame, double degrees) const;
    double selectedTurn();   // the turn of the selected object, in degrees (that of the one being sized while a drag runs)
    bool beginPictureDrag(QMouseEvent *e);
    bool beginSidePictureDrag(QMouseEvent *e);
    void updatePictureDrag(const QPoint &pos, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    void endPictureDrag(const QPoint &pos, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    bool inlinePictureRect(int position, const PictureInfo &info, QRectF *rect);
    // A picture set at a place on the page: its rectangle on the page (points) and the page, from the items the page was made with; and the position of the picture a point of a page
    // is in (the front-most), -1 for none.
    bool floatingPictureRect(int position, QRectF *onPage, int *page);
    // The same with the item the page was made with (its outline, turn, and flips).
    bool floatingPictureItem(int position, std::shared_ptr<Item> *item, int *page);
    int floatingPictureAt(const Hit &hit);
    // A drawing set at a place on the page, in the header or footer being edited (the page it is edited on): where it is drawn, and the one a point is on.
    bool sideFloatingRect(int position, QRectF *onPage);
    int sideFloatingAt(const Hit &hit);
    // A drag of the selected text: begun by a press inside the selection (`pending`, until the pointer has moved far enough), carried while the drag runs (`active`), and `done` once a
    // drop on this view has moved or copied the text.
    struct TextDrag {
        bool pending = false, active = false, done = false;
        QPoint start;
        QTextCursor selection;
    };
    void startTextDrag();
    // A drop of text on the view: this view's own selection moved or copied, or text from elsewhere put where it is dropped. False where the drop is not of text.
    bool dropText(QDropEvent *e);
    bool wantsTextDrop(const QMimeData *mime) const;
    TextDrag m_textDrag;
    bool m_textDragAllowed = true;
    bool m_linkNeedsCtrl = true, m_dragTextOption = true;
    bool m_selectWholeWord = kSelectWholeWordDefault, m_smartParagraph = kSmartParagraphDefault;
    bool m_selectObjectsMode = false;
    struct Marquee {
        bool active = false;
        QPoint from, to;   // in the window
    } m_marquee;
    void finishMarquee();
    QPair<int, int> grownSelection(int a, int b) const;
    int m_pressEnd = -1;   // the other end of the word a double click chose
    int m_pressAnchor = -1;   // where the press that began the drag was, for the selection the drag makes (the drag's own ends are moved to whole words)
    bool m_typingReplaces = true, m_insertKeyOvertype = false, m_overtype = false;
    bool m_extend = false;
    int m_extendLevel = 0;    // 0 none, then 1 the word, 2 the sentence, 3 the paragraph, 4 the story
    int m_extendOrigin = 0;   // where the mode began
    QPair<int, int> extendRange(int level) const;
    QVector<QTextCursor> m_more;   // the ranges besides the cursor's, each with a selection (cursors, so that an edit moves them)
    bool m_multiHold = false;      // a press with Ctrl is going on: the ranges are kept while the caret moves
    bool m_multiEditing = false;   // an edit to all the ranges is going on: the change of the text does not end them
    bool m_multiStashed = false;   // ... and it put the selection there was among them
    bool canHaveMoreRanges() const;
    void beginMoreRange();
    void endMoreRange();
    bool replaceRanges(const QString &text);   // typing or Delete with several ranges: false where there is one range
    Clip copyRanges();
    void showExtendLevel(int level);
    PictureDrag m_pictureDrag;
    // Dragging the border at the right of a table's column, or at the foot of a row: the position of a cell of the column, its width when the drag began, and where the pointer began.
    struct ColumnDrag {
        bool active = false;
        int position = 0, page = 0;
        bool pending = false;                     // pressed on a border, not pulled yet (it is a click until the pointer has moved a few pixels)
        QPoint startPx;                           // (where the press was, in the view)
        bool whole = false;                       // the resize handle at the table's corner: the whole table's width
        bool row = false;                         // the bottom border of a row, not the right one of a column
        double width = 0, startX = 0, nowX = 0;   // (points on the page; for a row, the height and the pointer's y)
        double startY = 0, nowY = 0;
        double left = 0, right = 0;
        double top = 0, bottom = 0;               // the table's top and bottom on the page, for the line that shows where the border would go
        QPointer<QTextDocument> story;            // the story the pull began in (a release finding another story open lets the pull go)
    };
    ColumnDrag m_columnDrag;
    TableTool m_tableTool = TableTool::None;
    flow::TableLine m_borderPen{flow::TableLine::Style::Single, 0.5, QColor()};
    struct ToolDrag {
        bool active = false;
        int page = -1, position = -1;       // where it began: the page, and the place in the text
        QPointF from, to;                   // on that page, in points
        std::vector<QPointF> path;          // the border painter: the points the pointer has been through
    };
    ToolDrag m_toolDrag;
    ShapeTextEdit *m_shapeEditor = nullptr;
    int m_shapeEditorAt = -1;
    QPointer<QTextDocument> m_shapeEditorIn;   // the story the shape being typed in is in: the text, or the header or footer being edited
    // A shape that fits its words: it is sized again as the words are typed (the words go in at each change of their height, all in one step of Undo, the `session`'s).
    bool m_shapeGrows = false, m_growingShape = false;
    quint64 m_shapeSession = 0;
    QSizeF m_shapeWordsSize;
    double m_shapeEditorTop = 0;
    QString m_shapeDraw;   // the shape the pointer is drawing (its preset), empty when it is not
    void finishShapeDraw(const QPoint &viewportPos, Qt::KeyboardModifiers modifiers);
    void finishTableTool(const QPoint &viewportPos);
    void finishBorderPaint(const ToolDrag &drag);
    // The border of a column or a row of a table on the page under the pointer (within a few pixels of a cell's right or bottom edge, one column or row wide), or false.
    bool columnBorderAt(const QPoint &viewportPos, ColumnDrag *found);
    // The resize handle at the lower right corner of the table the caret is in: its box on the page and where the table is (or false). The handle is drawn there, and pulling it sets the table's width.
    bool tableHandle(QRectF *box, int *page, int *cellPosition, QRectF *table, bool *floating = nullptr, flow::TableFragment::PlacedFrom *from = nullptr);
    // The move handle at the upper left corner of the same table: a click on it selects the table, and pulling it moves the table to before the paragraph where it is let go (a line shows where).
    bool moveHandle(QRectF *box, int *page, int *cellPosition, QRectF *table, bool *floating = nullptr, flow::TableFragment::PlacedFrom *from = nullptr);
    struct TableMove {
        bool active = false, moved = false;
        int position = 0, page = 0, target = -1;   // a place in the table, the page, and the place in the text the table would go before (-1: none)
        QPoint startPx;
        QPointF now;
        // A table with text around it is pulled to another place on its page (its offsets change) rather than to another paragraph: where it is drawn, the place it had, and how far it is pulled.
        bool floating = false;
        QRectF table, bound;   // (`bound`: the page, or for a table set from its paragraph the page down to the foot of the text area, which the table is kept within)
        flow::TableFragment::PlacedFrom from;
        flow::TableData::Place place;
        QPointF pull, startOnPage;   // (the pointer's place on the page at the press: the pull is the pointer's move on the page, so a zoom or a scroll during it does not change it)
    };
    // Where a point of the view is on a page, in points (the page need not be the one under it).
    QPointF pointOnPage(const QPoint &viewportPos, int page) const;
    TableMove m_tableMove;
    int tableMoveTarget(const Hit &hit);
public:
    // For the table the caret is in: its move handle's box, and its cells' boxes (each with its first place in the text), in the view's own pixels. False when the caret is in no table, or it is not on a page.
    bool moveHandleInView(QRect *box);
    bool cellBoxesInView(QVector<QPair<int, QRect>> *cells);
    // (for the tests) The cells' boxes (each with its first place in the story), in the view's own pixels, of the table of the header or footer being edited as a page shows it. False when that page shows none. Changes nothing.
    bool sideCellBoxesForTest(int page, QVector<QPair<int, QRect>> *cells);
private:
    bool groupSelected(const std::shared_ptr<const GroupLook> &look);
    bool tableHandleAt(const QPoint &viewportPos, ColumnDrag *found);
    int m_hoverCursorShape = -1;
    // The small triangle by a heading (Collapse and expand): the heading the pointer is on (its paragraph's place, -1 for none), the triangle's box on the viewport for a heading, and the heading under a point.
    int m_collapseHover = -1;
    QRect collapseMark(int headingPosition);
    int headingAt(const QPoint &viewportPos);
    void paintCollapseMarks(QPainter &p, const QRect &clip);
    bool pictureRectUncached(int position, QRectF *rect);
    struct RectKey {
        const void *doc = nullptr;   // the document (another one made as this one is is not it)
        int position = -1, revision = 0, hscroll = 0, vscroll = 0;
        double zoom = 0;
        quint64 layout = 0;
        int pages = 0;
        bool operator==(const RectKey &o) const { return doc == o.doc && position == o.position && revision == o.revision && hscroll == o.hscroll && vscroll == o.vscroll && zoom == o.zoom && layout == o.layout && pages == o.pages; }
    };
    struct RectCache {
        bool valid = false;
        RectKey key;
        QRectF rect;
    };
    RectCache m_rectCache;
    // The barcode fields of the text, found again only when an edit touched a field or put one in (any other edit moves the places of those after it).
    std::shared_ptr<QVector<mail::BarcodeField>> m_barcodeList;
    QVector<std::shared_ptr<void>> m_barcodeLayouts;                // the bars of each field, made when it is first drawn (a barcode::Layout)
    QHash<QString, std::shared_ptr<void>> m_barcodeLayoutByJson;   // ... and kept for the same settings
    const WriteDoc *m_barcodeDoc = nullptr;
    bool m_barcodeDirty = true;
    QMetaObject::Connection m_barcodeConnection;
    const QVector<mail::BarcodeField> &barcodeFieldList();
    std::shared_ptr<const void> barcodeBarsOf(int index);
    bool barcodeFieldsOnPage(int page, int *first, int *last);   // the fields that may be on a page, as a range of the list
    bool barcodeFieldBox(const mail::BarcodeField &field, int *page, QRectF *rect);   // in the page's points
    void paintBarcodeFields(QPainter &p, int page);
    void paintPickedNumbers(QPainter &p, int page);
    quint64 m_layoutSerial = 0;   // counted up each time the pages are made again
    void paintPictureHandles(QPainter &p);
    void paintReviewMarks(QPainter &p, Rendered &r);
    ReviewMarks m_reviewMarks;
    // What the marks of a page are made from, for the text as it was last looked at (the revision of the story): found for the stretch of the story a page shows, never for all of it.
    struct ReviewCache {
        struct Mark { int at; QString initials, text; QColor color; bool done; };
        struct PageMarks {
            int lo = 0, hi = 0;
            QVector<std::pair<int, int>> spans, formatSpans;
            QVector<Mark> comments, deletions;
            QVector<int> carets;   // where deleted words were left out
        };
        int revision = -1;
        const void *doc = nullptr;
        QHash<int, PageMarks> pages;   // by where the page's text begins in the story
    } m_reviewCache;
    const ReviewCache::PageMarks &reviewMarksOf(int storyFrom, int lo, int hi);
    int m_pictureDragPage = -1;
    bool m_cropMode = false;
    int m_cropPosition = -1;
    QImage m_cropWhole;   // the whole picture of the crop in hand (null where there are no pixels to show), drawn faded where the frame cuts it off
    QPointer<QTextDocument> m_cropStory;   // the story the picture is in: the text's, or that of the header or footer being edited
    bool cropOn() const { return m_cropMode && m_cropPosition >= 0 && !m_note.active && m_cropStory == commandStory() && selectedPictureForCommands() == m_cropPosition; }
    void keepPictureSelected(int picture, const QTextDocument *of);
    // The story of the picture that selectedPictureForCommands() is in, and where that picture is drawn, in the window's pixels.
    QTextDocument *commandStory() const { return m_hf.active ? m_hf.story : m_doc ? m_doc->story() : nullptr; }
    bool commandPictureRect(int position, QRectF *rect) { return m_hf.active ? sidePictureRect(position, rect) : pictureRect(position, rect); }
    struct CropDrag {
        bool active = false, moved = false, floating = false;
        int handle = -1;   // -1: the picture inside its frame
        int position = -1, page = -1;
        QPointF from;
        QPoint scrollAtStart;
        jp::CropView start, now;
    } m_cropDrag;
    bool beginCropDrag(QMouseEvent *e);
    void updateCropDrag(const QPoint &pos);
    void endCropDrag(const QPoint &pos);
    void paintCropHandles(QPainter &p, const QRectF &frame);
    SnapOptions m_snap;
    int m_snapGathers = 0, m_snapSteps = 0;
    // The targets of the page of a drag (its edges, margins, and the other objects on it, in points on the page), and the snap of a box in the window as the drag carries or sizes it.
    SnapTargets snapTargetsOnPage(int page, const QVector<int> &except, const QRectF &near);
    void snapDragBox(PictureDrag &d, QRectF *r, bool carried, bool left, bool right, bool top, bool bottom, Qt::KeyboardModifiers modifiers);
    void paintDrawingGrid(QPainter &p, int page);
    void paintSnapLines(QPainter &p);
    void paintGuides(QPainter &p);
    // The guide under a point of the window (the index in the list of its direction), -1 for none.
    int guideAt(const QPoint &at, bool *horizontal) const;
    int guidePageAt(const QPoint &at) const;
    // The guides this window shows (none while they are hidden).
    const office::wml::RulerGuideSet &shownGuides() const;
    bool m_showGuides = true;
    struct GuideDrag {
        bool active = false, horizontal = true, onRuler = false, byView = false;
        int index = -1;
        double value = 0;
    } m_guideDrag;
    // After a drag or a resize: every connector glued to the objects moved runs between its sites again (one step with the change).
    void rerouteGluedConnectors(const QVector<std::pair<int, QRectF>> &moved);
    int m_linkFrom = -1;          // the text box a Create Link waits for the next box of (its place in the text), or -1
    QVector<int> m_moreObjects;   // the objects added to the selection, and the revision of the text they were chosen in
    int m_moreObjectsRevision = -1;
    quint64 m_nudgeSession = 0;   // the step of the run of arrow key presses that is going on, and what it moved (the key, the objects, and the last step of the history after the last press)
    int m_nudgeKey = 0;
    QVector<int> m_nudgeObjects;
    const WriteDoc *m_nudgeDoc = nullptr;
    quint64 m_nudgeStep = 0;
    const WriteDoc *m_regroupDoc = nullptr;   // the document those numbers are of
    QVector<int> m_regroupIds;   // the numbers of the parts of the group Ungroup last took apart
    std::shared_ptr<const GroupLook> m_regroupLook;   // and what that group had besides its parts

    WriteDoc *m_doc = nullptr;
    int m_docEpoch = 0;   // counts the documents shown (a merge that finds it changed drops its result)
    std::atomic<bool> *m_mergeCancel = nullptr;
    struct MergeCheck {
        int epoch = -1, revision = -1;
        QVector<int> positions;
        bool ok = false;
    } m_mergeCheck;   // the last answer of canMergeSelectedShapes, kept while the document and the selection stay as they were
    QTextCursor m_cursor;
    std::unique_ptr<QTextCursor> m_pasteGroup;   // holds the document's edit block open while Paste All goes on
    double m_zoom = 1.0;
    ZoomMode m_mode = ZoomMode::Percent;
    int m_across = 1, m_down = 1;
    bool m_sideToSide = false, m_draft = false, m_web = false, m_showBodyInHeader = true;
    void applyStyleArea();
    StyleArea *m_styleArea = nullptr;
    int m_styleWidth = 0;
    bool m_styleSuppressed = false;
    qint64 m_styleLooked = 0;
    void fitWebWidth();
    bool m_marks = false;
    int m_alwaysMarks = 0;
    QVector<QPair<int, int>> m_findHighlights;
    QVector<ControlMark> m_controlMarks;
    int m_fieldShading = 0;
    QVector<ControlMark> m_fieldMarks;
    QVector<ControlMark> m_partMarks;
    QPointer<QTextDocument> m_fieldStory;
    int m_fieldRevision = -1, m_fieldCaret = -1;
    bool m_controlsDirty = true;
    QPointer<QTextDocument> m_controlStory;
    QMetaObject::Connection m_controlConnection;
    std::function<QVector<QPair<int, int>>(const QTextDocument *)> m_findSide;
    // What a paste was made from, kept so that the choices after it paste the same, whatever the clipboard holds by then: a copy of the clipboard's words, HTML, and picture, and the copy this
    // program made last (what pasting it again keeps), and the cells the clipboard holds as a table, parsed when they are asked for.
    struct CellsOfClip {
        bool parsed = false;
        std::optional<office::wml::ClipTable> cells;
    };
    // What was read of a clipboard or a drop (each form once, when a paste asks: the RTF read into a clip, the HTML made safe and held to its size, and the words).
    struct Fetched {
        bool rtfDone = false, htmlDone = false, textDone = false, htmlRefused = false;   // (a page the parser is not given: pasted as its text)
        QByteArray rtfBytes;
        std::optional<Clip> clip;
        QString html, text;
        QString rawHtml;   // the page as it came (made safe, within the size a table is read from): a table's column widths are in the tags the guarded page leaves out
        bool tableDone = false;
        int tableWidth = 0;          // the width (twentieths of a point) that table was made to fit
        std::optional<Clip> table;   // the page's tables as a table that keeps their look, when it has one
        QString tableLeftOut;        // what that left out, in words (or that the table was too large to be one)
        bool tableTooLarge = false;  // the page has a table, and is past the size a table is read from
    };
    struct PasteSource {
        std::shared_ptr<const QMimeData> mime;
        std::shared_ptr<Fetched> fetched;
        Clip clip;
        QString clipText;
        bool clipWhole = true;
        std::shared_ptr<CellsOfClip> cells;
        bool ours() const;
    };
    PasteSource clipboardSource() const;
    PasteSource source() const { return m_pasteAgain ? *m_pasteAgain : clipboardSource(); }
    const std::optional<office::wml::ClipTable> &cellsOf(const PasteSource &from) const;
    // The formatted text (RTF) another program put on the clipboard or in a drop, read once; none when there is none or it can't be read.
    const std::optional<Clip> &rtfOf(const PasteSource &from) const;
    const QString &htmlOf(const PasteSource &from) const;   // empty when there is none, it is over the size limit, or it is refused
    // The page's tables as a table with the look the page gave it (outside a table of the document), read once; none when the page has no table, or the caret is in a table.
    const std::optional<Clip> &tableClipOf(const PasteSource &from) const;
    // Whether a table can be made at the caret: in the text (not a header, a footer, a note, or a table of the document), where the words of a page's table stay words otherwise.
    bool tableMayBeMadeHere() const;
    // Whether a plain paste makes the page's table, and not its words and the rest, at a place (`placeAllows`: tableMayBeMadeHere() before the paste): where a table can be made, the paste is not set to give spreadsheet cells as words, and the source is a
    // spreadsheet or has no RTF of its own (formatted text from a word processor is read from its RTF first).
    bool tableRouteFor(const PasteSource &src, bool placeAllows) const;
    bool htmlRefusedOf(const PasteSource &from) const;
    const QString &textOf(const PasteSource &from) const;
    // What puts the source in, by the order: this program's own copy, spreadsheet cells as their words, RTF, HTML, the words; empty when there is nothing usable.
    std::function<void()> putOf(const PasteSource &from);
    std::function<void(QTextCursor &)> putAtOf(const PasteSource &from, bool tableHere, bool inTableHere);   // (the same, for the cursor it is given)
    bool pasteIsAMove(const PasteSource &src) const;
    bool pasteSource(const PasteSource &from);   // (the one path of a paste and a drop)
    PasteSource sourceOfDrop(const QMimeData *mime) const;
    bool canPasteFrom(const PasteSource &from, PasteKind kind) const;
    mutable std::shared_ptr<CellsOfClip> m_clipCells;   // the clipboard's cells, parsed: for as long as the clipboard is what it is
    mutable const QMimeData *m_clipCellsOf = nullptr;
    mutable std::shared_ptr<Fetched> m_clipFetched;
    mutable const QMimeData *m_clipFetchedOf = nullptr;
    std::optional<PasteSource> m_pasteAgain;            // while a choice pastes the last paste again: what that was made from
    struct LastPaste {
        int from = -1, selectionEnd = -1, to = -1;   // the place the paste began (and where the selection it replaced ended), and where it ended
        int revision = -1;
        QTextDocument *story = nullptr;
        bool lists = false, cells = false, inTable = false;   // it put list items beside a list, it made cells of the clipboard's table, it began in a table
        bool offersCells = false;                              // what it pasted may be cells, for the choices of cells to be offered
        bool styledTable = false;                              // what it pasted has a table that keeps its look: Keep Source Formatting and Match Destination Table Style are offered
        std::optional<PasteSource> source;
    } m_lastPaste;
    struct PasteChoice {
        std::optional<ListPaste> list;
        int table = -1;   // a TablePaste, or -1: none
        bool columns = false;   // the cells as new columns
        bool picture = false;   // the cells as one picture
    } m_choice;
    bool redoLastPaste(const std::function<void()> &again);
    void runPaste(bool smart, const std::function<void()> &put, int from);
    QVector<jp::PasteChoice> pasteOfferChoices();
    QString m_originId = newPasteDocumentId();   // what a copy made here says it came from
    PasteOffer *m_pasteOffer = nullptr;   // the button (shared: libs/shell/app/pasteoffer.h)
    void notePaste(int from, int selectionEnd, const PasteSource &from_, bool startedInTable, bool asCells = false, bool noTableHere = false);
    void updatePasteButton();
    write::AutoFix m_autoFix;
    QString m_typedRun;
    QTextDocument *m_typedStory = nullptr;
    int m_typedStart = 0, m_typedEnd = -1;
    QString typedText() const;
    bool m_typedOpen = false, m_repeatingTyping = false;
    int m_autoFixCaret = -1;
    QPointer<QTextDocument> m_autoFixStory;
    QToolButton *m_autoFixButton = nullptr;
    bool m_autoFixTold = false;   // the offer was said to a screen reader (once for each change)
    QString autoFixKeyText();
    void noteAutoFix();
    void updateAutoFixButton();
    void fillAutoFixMenu();
    bool m_gridlines = false;
    bool m_shadeFields = false;
    bool m_caretWithoutFocus = false;

    // Where each page is, in the content (pixels at the zoom), and how big the content is.
    QVector<QRectF> m_rects;
    QVector<double> m_rowTops;
    QSizeF m_content;
    int m_knownPages = 0;
    bool m_complete = false;

    QHash<int, std::shared_ptr<Rendered>> m_rendered;
    QList<int> m_recent;
    QTimer m_pagination, m_blink, m_autoscroll;
    int m_filterListener = 0;   // (blipeffects.h: the view draws again when a picture's filters are done)
    bool m_caretOn = true;
    ComposingText m_composing;   // what an input method is composing at the caret: drawn, and no part of the document yet
    // Where it is drawn (the start of a selection it will replace), how, and the part of the view it has. False when the caret is not shown.
    bool composingPlace(QRectF *caret, QRectF *bounds, ComposingText::Look *look);
    double m_wantedX = -1;          // the x that Up and Down keep (frame-local), -1 for none
    bool m_dragging = false;
    int m_guideRow = -1;
    int m_clicks = 0;
    QPoint m_lastPos;
    qint64 m_lastClickTime = 0;
    bool m_relayouting = false;
    QTextDocument *m_connected = nullptr;
    std::unique_ptr<SpellCheck> m_spell;
    bool m_spellOn = true;
    std::unique_ptr<GrammarCheck> m_grammar;
    bool m_grammarOn = true;
    int m_contextAt = -1;           // where the right click was, until the caret moves or the menu is gone
    int m_editEnd = -1;             // where the last edit left off (a word being typed ends the caret's way)
    // The caret is in the text or in the header or footer being edited: a cursor in the other is not the view's. The text's takes the view out of the header; another story's is refused.
    bool takeCursorOf(const QTextCursor &c);
    HeaderFooterEdit m_hf;
    NoteEdit m_note;
    bool m_notePinned = false;      // the note was just entered: its page is the one that was clicked, not the page of the start of its text
    QTextCursor m_bodyCursor;       // the text's cursor while a header or footer is edited
    std::unique_ptr<SpellCheck> m_hfSpell;
    QMetaObject::Connection m_hfEdit;
};

} // namespace jp::write
