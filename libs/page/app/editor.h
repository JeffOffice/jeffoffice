#pragma once
// The controller between the document and the UI: selection, the current
// page or master page, text editing state, tools, and undo/redo. Every change
// to the document goes through beginChange()/endChange(), which records a
// before/after snapshot as one undo step.

#include "core/export.h"
#include "core/workthread.h"
#include "app/grammarcheck.h"
#include "core/document.h"
#include "core/items.h"
#include "core/pathops.h"
#include "core/style.h"
#include "render/renderer.h"

#include <QImage>
#include <QObject>
#include <QTextCursor>
#include <QTimer>

#include <atomic>
#include <memory>
#include <vector>
#include <functional>

class QKeyEvent;
class QLabel;
class QMimeData;
class QStatusBar;
class QThreadPool;
class QWidget;
#include "app/pastedefaults.h"
#include <QUndoStack>
#include <functional>
#include <map>
#include <optional>

namespace jp {

struct ViewOptions {
    bool boundaries = true;
    bool guides = true;
    bool fields = false;
    bool rulers = true;
    bool pageNav = true;
    bool scratch = true;
    bool baselines = false;
    bool special = false;
    bool snapGuides = true;
    bool snapObjects = true;
    bool snapRuler = false;
    bool spelling = true;
    bool grammar = true;   // "check grammar as you type": the suite's one choice, as the spelling's is
    bool gridlines = true;
    // A presentation's guides: one list for the whole document (Document::viewGuides), not each page's; no margin or column guides drawn.
    bool sharedGuides = false;
    // Snap to a grid of this spacing (points) from the page's top left, when nothing nearer to snap to.
    bool snapGrid = false;
    double gridSpacing = 6;
    // What the page is shown in (the window's choice of Color, Grayscale, or Black and White; not kept in the file, and not a change to it).
    ColorView colorView = ColorView::Color;
};

// The drag-and-drop format of Extra Content: the ids of the items, one a line.
constexpr const char *kExtraContentMime = "application/x-jeffpub-extra";

enum class PastedTableResult;
// The tool shape of Tool::Text that draws a text box whose words are turned a quarter from the start (Draw Vertical Text Box).
constexpr const char *kTurnedTextTool = "turned";

enum class Tool { Select, Text, Table, Picture, Shape, Line, Arrow, DoubleArrow, Freeform, TextArt, Link, FormatPainter, TablePen, TableEraser };

class JO_COMMON_EXPORT Editor : public QObject {
    Q_OBJECT
public:
    explicit Editor(QObject *parent = nullptr);
    ~Editor() override;

    Document *doc() const { return m_doc.get(); }
    LayoutCache &cache() { return m_cache; }
    // Each step holds two compressed snapshots of the whole publication, so the list keeps this many steps.
    static constexpr int kUndoSteps = 100;
    QUndoStack *undoStack() { return &m_undo; }
    // Which document a copy made here is from: the stamp on the clipboard, for a paste to tell its own document from another (app/pastedefaults.h).
    const QString &originId() const { return m_originId; }

    void setDocument(std::unique_ptr<Document> d, const QString &path = QString());
    QString filePath() const { return m_path; }
    void setFilePath(const QString &p);
    QString displayName() const;
    // What a document with no file of its own is called, in place of its
    // title (recovered work keeps its file's name until it's saved again).
    void setUntitledName(const QString &name) { m_untitledName = name; }
    // The name given to a publication that has no file (a copy, a recovered one), empty when there is none.
    QString untitledName() const { return m_untitledName; }
    // What a new, unsaved, untitled document is called in this app
    // ("Publication1" unless the app says otherwise); kept across documents.
    void setNewDocumentName(const QString &name) { m_newName = name; }
    bool isModified() const { return !m_undo.isClean() || m_cropOpen; }
    // A document opened read-only: no text is edited (the window disables the commands that change it, and the canvas refuses keys, text, and drops).
    void setReadOnly(bool on);
    bool readOnly() const { return m_readOnly; }
    // The window that holds this editor is being taken down: no change begins from now on (a pane's focus-out or a field's editingFinished that
    // fires while the window goes would save into a window that is half gone).
    void close() { m_closed = true; m_typingTimer.stop(); }
    bool closed() const { return m_closed; }
    // For the tests: how many times a change or a text edit was asked for (begun or refused), over all editors.
    static int changeEntries() { return s_entries; }
    static int spellBlocksChecked() { return s_spellBlocks; }   // paragraphs checked for spelling (an edit checks the ones it touched)
    static int snapshotCount() { return s_snapshots; }   // whole-presentation snapshots taken (a step's start and end): typing keeps this to two for a run of keys
    bool typing() const { return m_typing; }              // keys typed that are not yet closed as one undo step
    void markSaved() { m_undo.setClean(); }
    void markUnsaved() { m_undo.resetClean(); }   // a recovered copy: unsaved until saved

    // ---- view ----
    int currentPage() const { return m_page; }
    void setCurrentPage(int i, bool keepTextEdit = false);
    QString masterView() const { return m_master; }
    void setMasterView(const QString &id);
    bool twoPageSpread() const { return m_spread; }
    void setTwoPageSpread(bool on);
    ViewOptions view;
    void setView(const std::function<void(ViewOptions &)> &fn);
    int mergeRecord() const { return m_mergeRecord; }
    void setMergeRecord(int r);        // -1 = show field codes
    QVector<int> visiblePages() const; // pages shown on the canvas (1 or 2)

    // ---- surface (page or master being edited) ----
    PageBase *surface() const;
    // The ruler guides being shown and edited: the page's or master's, or the document's own when the view says they are shared.
    RulerGuides &rulerGuides() const;
    ItemList &surfaceItems() const;
    QSizeF surfaceSize() const;
    int surfacePageNumber() const;     // for fields on master pages
    RenderOptions renderOptions() const;
    // The window's view of color: the slide, its thumbnails, and the sorter are drawn in it.
    void setColorView(ColorView v) { if (view.colorView == v) return; view.colorView = v; Q_EMIT viewChanged(); }
    // The mode for the Grayscale and Black and White views of the selected objects, as one step of Undo (the groups' own, not those of what they hold). False when nothing is
    // selected or nothing would change.
    bool setSelectedBwMode(BwMode mode, const QString &label);
    // Misspelled [start, end) ranges in a story (empty when checking is off).
    QVector<QPair<int, int>> misspelledIn(const QString &storyId) const;
    void invalidateSpelling() { m_spell.clear(); notifyLive(); }   // after the dictionary changes
    // Grammar and style issues in a story, as JeffWrite finds them (libs/shell/app/grammarcheck): a paragraph at a time, on a thread of its own, a moment after it stopped
    // changing, and kept by its text, so typing in one box checks that paragraph and no other. Empty when the setting is off, and for text whose language has no rules.
    // An issue not checked yet is on its way: viewChanged says when it comes.
    QVector<GrammarCheck::Issue> grammarIssuesIn(const QString &storyId) const;
    // The issue at a position of a story (an invalid one: none), and "Ignore All" for an issue in every story.
    GrammarCheck::Issue grammarIssueAt(const QString &storyId, int position) const;
    void ignoreGrammarAll(const GrammarCheck::Issue &issue, const QString &storyId);
    // The check of a story (made when asked for); the spelling dialog goes through it.
    GrammarCheck *grammarCheckOf(const QString &storyId) const;
    // Paragraphs sent to the checkers in all, whether any is waiting or under way, and how long a paragraph waits (for the tests).
    int grammarParagraphsChecked() const;
    bool grammarPending() const;
    int grammarCheckCount() const { return int(m_grammar.size()); }
    int grammarScans() const { return m_grammarScans; }   // how many times the issues of a story were gathered afresh (a repaint of what has not changed gathers none)
    void setGrammarDelayMs(int ms);

    // ---- selection ----
    const QStringList &selection() const { return m_sel; }
    void select(const QStringList &ids, bool add = false);
    void select(const QString &id) { select(QStringList{id}); }
    void clearSelection() { select(QStringList()); }
    void toggleSelect(const QString &id);
    QVector<Item *> selectedItems() const;
    Item *single() const;
    QString selectionKind() const;     // "", "text", "picture", "shape", "line", "table", "textart", "group", "multi"
    QRectF selectionBounds() const;

    // ---- text editing ----
    struct TextTarget {
        QString itemId, storyId;
        int row = -1, col = -1;        // table cell
        int half = 0;                  // 1: the second half of a cell divided by a diagonal
    };
    bool isEditingText() const { return !m_text.storyId.isEmpty(); }
    // Words that belong to no object on the page, edited in a view of their own (the speaker notes under the slide): the same text commands, caret, and undo steps as a text
    // box, with nothing selected on the page. beginStoryEdit puts the caret in the story (at `pos`, or the end); the view shows the story's own document and keeps the caret and
    // selection of `cursor()` the same as its own. Ends as any text edit does (endTextEdit, a page selection, another page, a master view).
    bool editingStoryOnly() const { return isEditingText() && m_text.itemId.isEmpty(); }
    void beginStoryEdit(const QString &storyId, int pos = -1);
    // Backspace, Delete, Enter, Tab in a list, and the letters: what a key does to the words being edited (false when the key is none of these, or no text is being edited).
    bool handleEditKey(const QKeyEvent *e);
    static void dropPicturesIn(QTextDocument *story, int from, int to);
    static constexpr int kMaxJoinedItems = 200;
    static void joinNeighborLists(QTextDocument *story, int from, int to);   // (list items that follow each other with nothing between them are one list)
    // In the notes under the slide, words replaced across paragraphs (Select All and type, a cut, a paste over them) leave one paragraph that has the look of the first, as in a
    // replacement of the whole text: the caret's selection, if it spans paragraphs, is made to end in a paragraph of the first one's look, just before the words go.
    void keepFirstParagraphLook(QTextCursor &c) const;   // objects set in the text, taken out of [from, to)
    // Overtype: each letter typed takes the place of the one after the caret, as far as the paragraph goes. The Insert key turns it on and off when Options > Use the Insert key
    // to control overtype mode is on (the one setting, edit/insertKey, which JeffWrite uses too); `handleInsertKey` is false when it is not that key, or the setting is off.
    bool overtype() const { return m_overtype; }
    void setOvertype(bool on);
    void commitText(const QString &t);   // letters typed or committed by an input method: put in, or over the ones after the caret in overtype mode
    bool handleInsertKey(const QKeyEvent *e);
    void syncOvertypeOption();   // the setting changed: off puts the mode back to Insert; the indicator is told either way
    // The words Read Aloud is saying, shown as a search match is (a tint behind them): not the selection, so what is typed is never put over them, and the text cursor stays where it was. The
    // range is of the story's characters; clearing takes it away.
    void setReadHighlight(const QString &storyId, int from, int to);
    void clearReadHighlight() { setReadHighlight(QString(), -1, -1); }
    bool hasReadHighlight() const { return !m_readStory.isEmpty(); }
    const TextTarget &textTarget() const { return m_text; }
    // ---- the numbers of a list (a click on a bullet or a number) ----
    // The bullets or numbers of one level of the list in the words being edited, picked out: Font, Size, Grow Font, Shrink Font, Font Color, the Font box, and Clear Formatting then change how
    // those bullets or numbers look (the font, size, and color the list says for them: every list of that level in the story, one step of Undo each) and not the words. A command or key
    // outside that short set lets go of them first (numbersLetGoBefore, releaseNumbers) and then does as it does at the caret.
    struct NumberPick {
        QString itemId, storyId;
        int level = 0;
    };
    bool numbersPicked() const;
    const NumberPick &numberPick() const { return m_numberPick; }
    // Begins editing `itemId` (if it is not being edited) and picks the numbers of the level of the list item that begins at `position` of its story; false where that is no list item.
    bool pickNumbers(const QString &itemId, int position, int row = -1, int col = -1, int half = 0);
    // The numbers of the list item the caret is in (no words selected): the keyboard's way to the same pick.
    bool pickNumbersAtCaret();
    void releaseNumbers();
    // What the picked numbers look like: the font, size, and color the list gives them, else the words' own.
    QTextCharFormat numbersLook() const;
    // The paragraphs of the picked level of the story (where each begins), in order.
    QVector<int> numberedParagraphs() const;
    // Called as each command is dispatched, with its id: lets go of the picked numbers unless the command is one of the short set above. True when a test hook took the command.
    bool numbersLetGoBefore(const QString &commandId);
    void setCommandHookForTest(std::function<bool(const QString &, bool)> hook) { m_commandHookForTest = std::move(hook); }
    // Said (to a screen reader and the status bar) when the numbers are picked.
    static QString numbersPickedNotice();
    QTextCursor &cursor() { return m_cursor; }
    QTextDocument *editDoc() const;
    void beginTextEdit(const QString &itemId, int pos = -1, int row = -1, int col = -1, int half = 0);
    void endTextEdit();
    void setCursor(const QTextCursor &c);
    void textEdited();                 // call after any cursor-based edit
    double desiredX = -1;              // for up/down movement

    // ---- table cell block ----
    // Several cells of one table selected at once (dragging across cells,
    // Shift+click, Select Row and Select Column). The table is the selected
    // object and no text is being edited; cell and text commands apply to
    // every cell in the block.
    struct CellBlock {
        QString itemId;
        CellRange range;                      // grown to hold whole merged cells
        int anchorRow = -1, anchorCol = -1;   // the cell it grew from: Shift+click extends from here
    };
    CellBlock cellBlock() const;              // empty (range not valid) when there is none
    bool hasCellBlock() const { return cellBlock().range.valid(); }
    void selectCells(const QString &tableId, int fromRow, int fromCol, int toRow, int toCol);
    void clearCellBlock();
    void clearCellBlockText();                // Delete with a block: the cells' text goes, the table stays
    // The cells a cell command acts on: the block, or the cell (all of a
    // merged one) the text cursor is in; not valid when neither.
    CellRange targetCells() const;
    CellRange cellsToFormat(const TableItem *t) const;   // those, or every cell of t when only the table is selected
    // Rows or columns of a table that came or went (the table commands, Tab in the last cell): `rows` says which, `at` the first one that was
    // added or taken away, `count` how many (more than 0 added, less than 0 taken away; 0 for none). A caller that keeps a table's style
    // (JeffDeck) is told through tableEdited, inside the step that undoes.
    struct TableEdit {
        bool rows = true;
        int at = 0, count = 0;
    };
    std::function<void(TableItem *, const TableEdit &)> tableEdited;
    // The line the table pen (Draw Table) draws along the edge of a cell; unset, a thin black line. A window sets it to its pen.
    std::function<Stroke()> tablePen;

    // Called first by endTextEdit, which every save, page change, and insert makes: a worksheet being edited on the page ends its visit there, so that its bytes are in the document.
    std::function<void()> visitEnds;

    // ---- changes and undo ----
    void beginChange(const QString &label);
    // A change that is part of the crop in progress (a drag of its handles, or of the picture in its frame): it joins the crop's step.
    void beginCropChange(const QString &label);
    void endChange();
    void cancelChange();
    void change(const QString &label, const std::function<void()> &fn) { beginChange(label); fn(); endChange(); }
    // Called as a change ends while a master page is open on the canvas, after the change and before it is recorded for undo, with the
    // document as it stands and as it was when the change began; what it changes joins the same undo step (it says whether it changed
    // anything). Not called for a change that changed nothing.
    std::function<bool(Document &now, const Document &before)> masterEdited;
    // Told, in the step that deletes items (before they go), the ids of everything the step takes out, groups' children included.
    std::function<void(const QStringList &ids)> itemsDeleting;
    void notifyLive();                 // repaint during a drag without recording
    void flushTyping();
    void undo();
    void redo();

    // ---- tools ----
    Tool tool() const { return m_tool; }
    QString toolShape() const { return m_toolShape; }
    void setTool(Tool t, const QString &shape = QString());
    QString linkSource;                // text box waiting for Create Link
    QString cropItem;                  // picture in crop mode
    QString pointsItem;                // shape whose points are being edited
    QString wrapItem;                  // object whose wrap points are being edited
    QJsonObject painterItem;           // Copy Formatting: copied object formatting
    QTextCharFormat painterText;       // Copy Formatting: copied text formatting
    bool painterHasText = false;
    bool painterLocked = false;
    // Copy Formatting (Ctrl+Shift+C): the selected object's fill, outline and
    // effects, and the formatting of the text at the cursor or in the object.
    // Paste Formatting (Ctrl+Shift+V) gives them to the selected text, or to
    // the selected objects and all their text. Copy Formatting uses both.
    void copyFormatting();
    bool hasCopiedFormatting() const { return !painterItem.isEmpty() || painterHasText; }
    void pasteFormatting();
    void pasteFormattingTo(const QString &itemId);
    void setCropItem(const QString &id);
    // Crop mode as a presentation program has it: with this on, the whole crop (from choosing Crop until Enter, a click away, or a command)
    // is one step that undoes, and Esc (endCrop(false)) takes all of it back. Off, as in JeffPub, each drag of a handle is a step of its own.
    bool cropSessions = false;
    void endCrop(bool keep);

    // ---- Remove Background (core/removebg.h; app/editor_removebg.cpp) ----
    // The mode: a picture's background shown in a tint, strokes that keep or take away what they pass over, and one step of Undo for the whole of it (Esc takes it all back,
    // Keep Changes ends it keeping the removal). The work is done on a thread of its own: busy until the removal asked for is in the picture.
    enum class RemoveBgTool { None, Keep, Remove };
    QString removeBgItem;                                // picture in the mode
    RemoveBgTool removeBgTool = RemoveBgTool::Keep;
    // False, and why in `why` (plain words), when the picture cannot have its background removed (a movie, a chart, a drawing made of lines, an animated picture, or too many pixels).
    bool beginRemoveBackground(const QString &id, QString *why = nullptr);
    void endRemoveBackground(bool keep);
    void setRemoveBgTool(RemoveBgTool t) { removeBgTool = t; Q_EMIT viewChanged(); }
    // A stroke dragged on the picture (points as shares of the picture, 0 to 1): the removal is found again with it fixed.
    void addRemoveBackgroundMark(const BackgroundMark &mark);
    bool removeBackgroundBusy() const;
    // Ends the work when it has been asked for and waits for it (what a save or Keep Changes does first).
    void finishRemoveBackgroundWork();
    // The person gave up waiting (Cancel on the progress box): the work asked for last is dropped, the picture keeps the removal it had. A picture that has none yet is left
    // as it was, and the mode ends as Esc ends it.
    void cancelRemoveBackgroundWork();
    // Ends the mode, taking its changes back, when `ids` holds the picture in it, and drops the work still going on for it (what Change Picture and Reset Picture do first,
    // so that an answer coming late is never put on the picture that is there then).
    void cancelRemoveBackgroundFor(const QStringList &ids);
    // For the tests: called on the worker's own thread as a job begins, with its cancel flag, so that a test holds the work while it changes the picture.
    static inline std::function<void(const std::atomic<bool> &)> removeBgWorkerHook;
    // The pixels of the picture in the mode (what the progress box goes by).
    qint64 removeBgPixels = 0;
    void setPointsItem(const QString &id) { pointsItem = id; Q_EMIT viewChanged(); }
    void setWrapItem(const QString &id) { wrapItem = id; Q_EMIT viewChanged(); }

    // ---- items ----
    QString addItem(const ItemPtr &it, bool selectIt = true);
    ItemPtr newTextBox(const QRectF &r, const QString &text = QString());
    ItemPtr newTable(const QRectF &r, int rows, int cols, const QString &format = QStringLiteral("Table Style 1"));
    void deleteSelection();
    void deleteItems(const QStringList &ids);
    void duplicateSelection();
    // Several copies of the selection at once, each a step further on from the one before: `offset` points over, a size that grows (or shrinks, when negative)
    // by `growPercent` of the previous copy, and, with `stepColor`, a solid fill that goes from the object's own color to `lastColor` at the last copy. One step of Undo;
    // the last copies are selected afterward. False, and nothing done, when nothing is selected or `copies` is not 1 to kMaxDuplicateCopies.
    struct DuplicateSteps {
        int copies = 1;
        QPointF offset{12, 12};
        double growPercent = 0;
        bool stepColor = false;
        QColor lastColor;
    };
    static constexpr int kMaxDuplicateCopies = 200;
    // A copy may be no bigger than 20 times the larger side of the page (and no smaller than a point), nor moved further than that; the copies stop before the first that would be, and at most
    // kMaxDuplicateObjects new objects are made. A number that is not finite is refused. `why` says what was refused.
    static constexpr int kMaxDuplicateObjects = 2000;
    bool duplicateSteps(const DuplicateSteps &steps, QString *why = nullptr);
    void moveSelectionBy(double dx, double dy, const QString &label = QStringLiteral("Move"));
    void forEachSelected(const QString &label, const std::function<void(Item *)> &fn);
    void groupSelection();
    // Regroup: the objects of the group last ungrouped, grouped again.
    bool canRegroup() const;   // true when Regroup would put every remembered group back
    void regroup();
    // Objects set in text (Wrap Text > In Line with Text). The selected object
    // goes into the text box under it, at the character nearest its top left;
    // an object in text that the text selection holds goes back onto the page
    // where it's drawn, wrapped as `mode`.
    bool canMoveIntoText() const;
    bool moveIntoText();
    bool selectionIsInlineObject() const;
    bool moveOutOfText(Wrap::Mode mode);
    void ungroupSelection();
    enum class Order { Forward, Backward, Front, Back };
    void arrange(Order o);
    enum class Align { Left, Center, Right, Top, Middle, Bottom };
    void align(Align a, bool toMargins);
    void distribute(bool horizontal, bool toMargins);
    // Equalize: every other selected object takes the width, the height, or both of the first one selected, keeping its own top left corner. False (and no change) for fewer than two.
    bool equalize(bool width, bool height);
    // Send to Master Page: the selected objects of a page go onto the master page the page uses (in front of the objects it has), and from a master page's
    // view they go onto the page being shown. Where they sit on the sheet stays the same. One step of Undo; the selection is let go. False, with the reason in
    // `why`, when nothing is selected, the page has no master page, or an object is part of a chain of linked text boxes or has an embedded object kept with its page.
    bool sendToMaster(QString *why = nullptr);
    bool sendToPage(QString *why = nullptr);
    // Merge Shapes: the selected shapes become one shape (union, combine, subtract, or intersect) or the pieces they cut one another into (fragment), made on the page
    // with the look of the shape selected first; the shapes it replaces go. At least two shapes, at most pathops::kMostShapes, none locked, in a group, or artwork. One
    // step of Undo; the new shapes are selected. False, with the reason in `why`, when it is refused or nothing is left. `*made` is the number of shapes it made.
    // The text of the shapes goes (a result has none): `*textRemoved` is the number of the shapes that had text, and mergeTextCount() is the same number for the selection, so that
    // a window can ask first. A connector attached to a shape that is merged is attached to the result when the site it was at is a site of the result (the middle of a side of its
    // frame) and is let go where it was otherwise. Work above pathops::kQuickWork is done on a worker thread while this waits in the event loop, with busyStarted() and
    // busyEnded() around it (a window shows a box that sets `*cancel`; the shapes stay as they were then); mergeStepHook, for tests, is called on the worker before each step.
    bool mergeShapes(pathops::Op op, QString *why = nullptr, int *made = nullptr, int *textRemoved = nullptr);
    int mergeTextCount() const;
    std::function<void(int step, std::atomic<bool> &cancel)> mergeStepHook;
    // Convert to Curve, Polygon, or Contour: each selected shape gets an outline of its own that Edit Points reshapes (the points of its curves, of straight lines, or of the
    // outline of its line, which then is its fill). Break Apart: a shape with several subpaths becomes one shape for each. One step of Undo. The same refusals as above. The text of a
    // shape stays with it (with the first of the pieces of a break apart), and a connector attached to a shape that is broken apart is treated as for a merge.
    enum class Convert { Curve, Polygon, Contour };
    bool convertOutline(Convert how, QString *why = nullptr);
    bool breakApart(QString *why = nullptr, int *made = nullptr);
    // Reroute Connectors: each connector that is attached to a selected object (or is selected itself) takes, at each end that is attached, the connection site of its object
    // that lies nearest the other end, so that the path is the shortest. One step of Undo. False, with the reason in `why`, when no connector is attached to the selection
    // or each is on its shortest path already. `*changed` is the number of connectors that moved.
    bool rerouteConnectors(QString *why = nullptr, int *changed = nullptr);
    // Sections: the page (not the first) starts a section whose page numbers begin again at `start` (0: they go on) and are in format 0 to 4 of Document::pageNumberFormats
    // (-1: the format goes on); a page that starts one already gets the new settings. Merge with Previous Section takes the section break off the page. One step of Undo
    // each. False, with the reason in `why`, for the first page, a page that does not exist, or (merging) a page that starts no section; and from a master page's view.
    bool startSection(int page, int start, int format, QString *why = nullptr);
    bool mergeSection(int page, QString *why = nullptr);
    // Glue points: a shape's own connection sites (after the ones its geometry has), put where `at` is on the page, which must be on the shape's frame; at most
    // kMostGluePoints. Removing one lets go of the connectors attached to it and moves the numbers of the shape's later sites in the connectors attached to them. One step of Undo
    // each. False, with the reason in `why`, when the point is outside the frame, the shape has the most, there is no such point, or the object is no shape.
    bool addGluePoint(const QString &shapeId, const QPointF &at, QString *why = nullptr);
    bool removeGluePoint(const QString &shapeId, int index, QString *why = nullptr);
    // The glue point of the shape within `reach` points of `at` on the page (its number, counted among the glue points), or -1.
    int gluePointAt(const QString &shapeId, const QPointF &at, double reach) const;
    void rotateSelection(double deg);
    void flipSelection(bool horizontal);
    void settleScratch(const QStringList &ids);   // move items between page and scratch area
    void arrangeThumbnails();                       // tidy the pictures on the scratch area into a tray
    // The user chose this recipient list (read from its file): it becomes the
    // publication's, and pictures in its folder and below may be read for the
    // rest of the session, which a publication opened from a file waits for.
    void selectRecipients(const MergeSource &list);
    // Pictures linked to their files (Graphics Manager). Each is one undo
    // step and says why in the status bar when it can't be done.
    // Reads the file again (every picture with this link follows). `askParent`: the window to ask the password of a PDF that has one from (none: it is not asked, and the
    // link stays as it was); the person asks for this, so it may ask.
    bool updateLink(const QString &pictureId, QWidget *askParent = nullptr);
    // Links the picture to another file. `pdfPassword`: the password of a PDF already asked for (else `askParent`, as above, asks).
    bool changeLink(const QString &pictureId, const QString &path, int pdfPage = 0, QWidget *askParent = nullptr, const QString &pdfPassword = QString());
    bool embedPicture(const QString &pictureId);    // a stored copy in place of the link
    void linkFrames(const QString &from, const QString &to);
    void breakLink(const QString &from);
    // `headerRowOnly`: only the first row takes the format's header look (and the table's header flag as it is); every other cell keeps its shading, lines, and text.
    void applyTableFormat(TableItem *t, const QString &format, bool headerRowOnly = false);
    void fitTableRows(TableItem *t);
    // A table's size typed in: the columns scale to a width and the rows to a
    // height, in proportion (0 or less leaves that size), as one change.
    void resizeTable(TableItem *t, double width, double height);
    // `typing`: the fit is for words being typed, so the box grows away from its text anchor; otherwise its top stays where it was put.
    void autoGrowText(TextItem *t, bool typing = false);
    // How a text box's or a shape's text fits it: 0 not at all, 1 shrinking on overflow, 2 the box growing with the text (-1: not for this item).
    // Setting it is for a change already begun. A text box's best fit (text sized up or down to fill it) is 3 where asked for with `bestFit`, and
    // shows as 1 where not; a shape has none, and takes no 3.
    static int textFitOf(const Item &it, bool bestFit = false);
    void setTextFit(Item &it, int how);
    void autoGrowShape(ShapeItem *s, bool typing = false);   // a shape that grows with its text (growsBox): its height is set to the text's

    // ---- clipboard ----
    void copy();
    // What Save as Picture saves: the selected objects as they look in output, at `scale` pixels to the point (a null image with nothing selected).
    // The picture is padded by how far the objects' shadows, glows, reflections, and lines reach, and is never more than kMostPictureSide pixels on a side or kMostPicturePixels in all: a
    // larger one is made at a smaller scale, and `*reduced` says so.
    static constexpr int kMostPictureSide = 8000;
    static constexpr qint64 kMostPicturePixels = 40'000'000;
    QImage selectionPicture(double scale, bool *reduced = nullptr);
    void cut();
    // With `keepSourceTheme`, objects and text copied in another presentation (whose theme the copy carries) have the colors and fonts that name that theme written out as they were there; else, and
    // within one presentation, they follow this one's theme.
    void paste(bool textOnly = false, bool keepSourceTheme = false);
    // What the clipboard holds of the theme of the other presentation it was copied in, when that differs from this one's (none: the choice between the two themes changes nothing).
    struct SourceTheme {
        ColorScheme colors;
        FontScheme fonts;
        QHash<QString, QPair<QString, QString>> styles;   // (a named text style's theme color and theme font, from its own and the styles it is based on)
    };
    std::optional<SourceTheme> otherThemeOn(const QMimeData *md) const;
    // The Paste Cells command: the spreadsheet cells the clipboard holds (an HTML table, or lines with tabs) are written over the selected table's cells, else made a table of their own (paste
    // does not: it pastes the clipboard as it is). False, with a status, when there are none. A look that parses nothing says whether the clipboard may hold some.
    bool pasteCells(const QMimeData *md);
    // A table of HTML on the clipboard (from JeffCrunch, a document, or another program's page) pasted as a table with the fonts, fills, borders, merged cells, and column widths it has: a table of
    // its own in the upper middle of the page, or, while a cell is being typed in (or, with `overSelected`, with a table selected), written over the cells from that cell on (what is past the edge of
    // the table is left out, and said). One step. NotATable: nothing was done, paste as before; TooBig: nothing was done, the clipboard is past a bound or too big for a table, and the status says so (as the words it is pasted as, or, for the Paste Cells `command`, that nothing was pasted).
    PastedTableResult pasteHtmlTable(const QMimeData *md, bool overSelected = false, bool command = false);
    static bool clipboardMayHaveCells(const QMimeData *md);
    // Objects as copying writes them (pictures and text with them), added to
    // the page being edited and selected: what pasting and building blocks
    // saved by Save as Building Block do. Returns their ids.
    QStringList insertItemsJson(const QByteArray &json, const QString &label, const SourceTheme *keep = nullptr);
    // For objects copied inside the open change (a copy dragged out, say): the kept parts of the charts among `originals` (as the surface keeps them) are kept for their copies in `clones` (the
    // list Document::cloneItems made), and the person is told when a chart can't keep its workbook.
    void keepChartsOfCopies(const ItemList &originals, const ItemList &clones);
    void saidWorkbooksLeft(int charts);
    // The sentence that says it (for a window that joins it to what it says of its own).
    static QString workbooksLeftText(int charts);
    // What a saved building block (or the objects on the clipboard) may hold, all of it counted: real ones hold a few objects and a few pictures, so these are far above that. A
    // block past any of them is refused whole, with a status saying so, and nothing is inserted (nothing is made, and the undo steps are as they were). Its STRUCTURE (everything
    // but the pictures' bytes: objects, groups, stories, their text) is bounded tightly: real blocks are kilobytes, and a whole publication's text is a few megabytes. Each picture
    // inside is held to the picture limits (checkPictureBytes: kMaxPictureFile bytes, and a header within kMaxPicturePixels and kMaxPicturePeakBytes), so a picture that can be
    // inserted can be copied and pasted; and the pictures of a block together to kMaxBlockPictureBytes: 1 GiB, four times the largest picture, and the 60 print photos of a catalog
    // (5,100 by 6,600 pixels, a JPEG of 8 to 17 MB each) come to 0.5 to 1 GB. Pasting such a block (or opening it from a file) peaks at about two and a half times its pictures' bytes, measured: 2.2 GB for 0.9 GiB
    // of pictures. The text (the clipboard's own copy, a third larger than the pictures: base64) is read once and not parsed whole: its structure is parsed without the pictures, and each
    // picture is decoded from the text where it lies. What stays beside the text is the pictures' bytes, which the publication keeps.
    static constexpr qint64 kMaxBlockStructureBytes = qint64(64) << 20;
    static constexpr qint64 kMaxBlockPictureBytes = qint64(1) << 30;
    // The whole text of a block: its structure, and its pictures as base64 (four characters for three bytes).
    static constexpr qint64 kMaxBlockBytes = kMaxBlockStructureBytes + (kMaxBlockPictureBytes + 2) / 3 * 4;
    static constexpr int kMaxBlockItems = 10000;       // objects, with those inside groups
    static constexpr int kMaxBlockDepth = 32;          // groups inside groups
    static constexpr int kMaxBlockPictures = 1000;
    static constexpr int kMaxBlockStories = 10000;
    // The bytes of a building block file: of a regular file of at most kMaxBlockBytes (all of a block, pictures too), its size checked before a byte is read. Empty when it is not one, or can't be read.
    static QByteArray readBlockFile(const QString &path);
    // For tests: the bytes readBlockFile has read from files, in all.
    static qint64 blockBytesReadForTest();
    // insertItemsJson on the file's blocks (see readBlockFile), with a status when it is refused.
    QStringList insertBlockFile(const QString &path, const QString &label);

    // Replaces the whole document with `made` as one step that undoes,
    // named `what` in the Undo list, and goes to its first page (Change
    // Template's last step).
    void replaceDocument(std::unique_ptr<Document> made, const QString &what);
    // Extra Content: puts the item on the page being edited, at `at` or near
    // its middle, as a text box or picture you can work with (returns its id,
    // or nothing when there is no such item); or discards it.
    QString placeExtra(const QString &id, const std::optional<QPointF> &at = std::nullopt);
    void discardExtra(const QString &id);

    // ---- pages ----
    int insertPages(int after, int count, bool duplicate, bool oneTextBox, const QString &masterId = QString());
    void deletePage(int index);
    void movePage(int from, int to);
    void renamePage(int index, const QString &title);
    void applyMaster(int index, const QString &masterId);
    QString addMaster(bool duplicateCurrent);
    void deleteMaster(const QString &id);

    // ---- text formatting (editor_text.cpp) ----
    QTextCharFormat currentCharFormat() const;
    QTextBlockFormat currentBlockFormat() const;
    void mergeCharFormat(const QTextCharFormat &f, const QString &label);
    void mergeBlockFormat(const QTextBlockFormat &f, const QString &label);
    void setCharProperty(int prop, const QVariant &v, const QString &label);
    void clearCharProperty(int prop, const QString &label);
    // Changes the format of each run of the selection by itself: `change` gets a run's format and sets what the run should have.
    void editCharFormats(const std::function<void(QTextCharFormat &)> &change, const QString &label);
    // A shadow on a slide's words: whether a format has one (an outer shadow in its effect list; else the older Shadow property when it has
    // no list), and giving every run of the selection the program's own shadow or taking it off, each run keeping the rest of its effects.
    static bool hasTextShadow(const QTextCharFormat &cf);
    void setTextShadow(bool on, const QString &label);
    void toggleBold();
    void toggleItalic();
    // kind: tp::UnderlineKind flags (double, words only, thick, long dashes).
    void toggleUnderline(QTextCharFormat::UnderlineStyle style = QTextCharFormat::SingleUnderline, int kind = 0);
    void toggleStrike();
    void toggleScript(bool super);
    void setFontFamily(const QString &f);
    void setFontSize(double pt);
    void growFont(int dir);
    void clearFormatting();
    void setTextColor(const ColorRef &c);
    // Text Highlight Color: the color goes on the selected text (or all the text of the selected objects), none takes it off. With no text selected, the highlighter
    // is armed instead: text selected with the pointer is marked until Esc (stopHighlighter()).
    void setTextHighlight(const ColorRef &c);
    void chooseHighlight(const ColorRef &c);
    void armHighlighter(const ColorRef &c);
    void stopHighlighter();
    bool highlighterArmed() const { return m_highlighterOn; }
    ColorRef lastHighlight() const { return m_lastHighlight; }
    void highlightSelectedText();   // the armed highlighter has text selected: mark it
    void changeCase(int mode);       // 0 sentence, 1 lower, 2 upper, 3 capitalize, 4 toggle
    void setAlignment(Qt::Alignment a);
    // Reading direction; a paragraph aligned to its start moves to the new start.
    void setDirection(Qt::LayoutDirection d);
    void setLineSpacing(int type, double value);
    void setParagraphSpacing(double before, double after);
    void changeIndent(int dir);
    // Where an app has its own way to change the level of a list item (JeffDeck's placeholders take the layout's bullets), Tab and Shift+Tab at the start of an item call this with 1 or -1.
    std::function<void(int)> changeListLevelHook;
    // Where an app styles words for a place of its own (JeffDeck's notes master: a level's text style, not the words of a story), a character format that would be put on the selection is offered
    // to this first: true means the app took it and the Editor changes nothing.
    std::function<bool(const QTextCharFormat &, const QString &label)> charFormatHook;
    // Called as a letter is about to be typed into an empty paragraph with the caret in it, so the app can give the typed words the look its place has (the notes master's level).
    std::function<void(QTextCursor &)> emptyParagraphTypingHook;
    // Where an app keeps the bullets of a place of its own (JeffDeck's notes master: the bullet of a level), setList and setListFormat offer the list they would make to this first (a null
    // pointer: no list); true means the app took it and the Editor changes nothing.
    std::function<bool(const QTextListFormat *look)> listHook;
    // Whether the paragraph with the caret has levels though it has no list (a slide's placeholder in a presentation with no bullets): Tab and Shift+Tab then call the hook above too.
    std::function<bool()> hasLevelsHook;
    // kind 0 none, 1 bullets, 2 numbers; indent: from the bullet to the text
    // (Indent list by), or below 0 for at least the usual 18 points.
    void setList(int kind, int format = 0, const QString &bullet = QString(), int start = 1, double indent = -1);
    // A list of the look `look` says (a bullet with its character, font, size, and color; or a numbering style with its punctuation and start) on the selected paragraphs; each keeps its level
    // (a paragraph in no list is on the first). A list just above of the same look is gone on with. One step of Undo.
    void setListFormat(const QTextListFormat &look, double indent = -1);
    // The same with a look for each level: `levels[i]` is the look of level i (the last serves the deeper ones), so a paragraph takes the look of its own level.
    void setMultilevelList(const QVector<QTextListFormat> &levels, double indent = -1);
    // Puts the list items among the selected paragraphs on level 0 to 8 (one step of Undo).
    void setListLevel(int level);
    void applyStyle(const QString &name);
    void setDropCap(int lines, int chars = 1, const QString &font = QString());
    void insertText(const QString &t);
    // Typing: smart quotes, and AutoCorrect when a word ends (both as set
    // in Options > Proofing).
    void typeText(const QString &t);
    void autoCorrectWord();   // the word just before the cursor
    void autoFormatWord();    // dashes, fractions and ordinals just before the cursor
    void autoLinkWord();      // a web or email address just before the cursor becomes a link
    void editTextAs(const QString &label, const std::function<void(QTextCursor &)> &fn);   // one undo step of its own
    void editText(const std::function<void(QTextCursor &)> &fn);   // keystroke-level edit, grouped as Typing
    void retargetText(const QString &itemId);                       // caret moved into another linked box
    void insertField(const QString &code);
    // The merge fields at the editing caret: the ones in the selection, or else the one just before or after it. mergeFieldFormat gives the format they show their value in (empty: as the
    // list holds it; `mixed` is set when they do not agree); setMergeFieldFormat sets it, as one step of Undo (false when no merge field is there or the format is not one of text/mergeformat.h).
    bool mergeFieldAtCaret() const;
    QString mergeFieldFormat(bool *mixed = nullptr) const;
    bool setMergeFieldFormat(const QString &format);
    void insertTextBlock(const QString &text, const QString &label);
    QString currentStyleName() const;
    QVector<QTextCursor> formatTargets() const;   // cursor(s) a formatting command applies to

Q_SIGNALS:
    void removeBackgroundProgress(int percent);          // 0 to 100, while the work runs; 100 when the picture has its removal
    void busyStarted(const QString &text, std::atomic<bool> *cancel);
    void busyEnded();
    // Undo or redo is about to run (a step still being made by a control, which undo would wait for, may end first).
    void historyAboutToChange();
    void documentReplaced();
    void changed();
    void selectionChanged();
    void pageChanged();
    void viewChanged();
    void grammarStopped();   // the publication is past the limit of work grammar checking may do: it has stopped (said once for a document)
    void textCursorChanged();
    void overtypeChanged();
    void toolChanged();
    void highlighterChanged();
    void status(const QString &message);
    void modifiedChanged(bool);
    void numbersPickChanged(bool picked);

private:
    bool m_highlighterOn = false;
    ColorRef m_lastHighlight = ColorRef::rgb(QColor(Qt::yellow));
    bool moveSelectionToSurface(PageBase &from, PageBase &to, bool toMaster, const std::function<double(const Item &)> &dx, QString *why);
    GroupItem *buildGroup(const QStringList &ids);
    bool regroupPossible(QString *why) const;
    TextItem *textBoxUnder(const Item &obj) const;
    void applyCopiedFormatting(Item *it);
    friend class SnapshotCommand;
    QByteArray snapshot() const;
    void restore(const QByteArray &snap, const QStringList &sel, int page, const QString &master);
    void removeFromChains(const QStringList &ids);
    QStringList topLevelSelection() const;

    std::unique_ptr<Document> m_doc;
    LayoutCache m_cache;
    // Spelling results per story, recomputed only when the story's text changes.
    // The misspelled words of a story, kept for each paragraph with a signature of what was checked (its words, and the languages and no-check marks on them), so that an edit
    // checks only the paragraphs it touched.
    struct SpellBlock { quint64 sig = 0; QVector<QPair<int, int>> rel; };   // (ranges from the paragraph's start)
    struct SpellEntry { quint64 serial = 0; int revision = -1; int dict = -1; QVector<QPair<int, int>> ranges; QVector<SpellBlock> blocks; };
    mutable QHash<QString, SpellEntry> m_spell;
    int m_filterListener = 0;   // (blipeffects.h: draws again when a picture's filters are done)
    // The grammar checks, one for each story, on one thread and one budget (the pool is declared first, so it is destroyed last).
    mutable std::unique_ptr<QThreadPool> m_grammarPool;
    mutable std::shared_ptr<GrammarCheck::Shared> m_grammarShared;
    mutable std::map<QString, std::unique_ptr<GrammarCheck>> m_grammar;
    int m_grammarDelayMs = 400;
    struct GrammarEntry { quint64 serial = 0; int revision = -1, version = -1; QVector<GrammarCheck::Issue> issues; };
    mutable QHash<QString, GrammarEntry> m_grammarCache;   // by story: gathered again only when the story or its check has changed
    mutable int m_grammarScans = 0;
    bool m_grammarStopSaid = false;
    void resetGrammar();
    QStringList visibleStories() const;   // the stories of the objects on the surface (and the one being typed in)
    QUndoStack m_undo;
    QString m_originId = newPasteDocumentId();   // what a copy made here says it came from (app/pastedefaults.h)
    struct RemoveBgJob {
        std::atomic<bool> cancel{false};
        std::atomic<int> told{-1};
        QImage picture;
        QString imageId;                   // the picture the job started on, and the number of the job: the answer is taken only for both as they still are
        quint64 seq = 0;
        QVector<BackgroundMark> marks;
        BackgroundRemoval result;
        bool done = false;                 // set on the window's thread, when the result has come
        std::unique_ptr<WorkThread> thread;
    };
    quint64 m_rbSeq = 0;                                  // the number of the last job asked for; dropping the work moves it on
    std::vector<std::shared_ptr<RemoveBgJob>> m_rbJobs;   // the work asked for, the last of them the one that counts
    bool m_rbOpen = false;                                // a Remove Background session holds a change open
    int m_rbPage = 0;
    QStringList m_rbSel;
    QVector<BackgroundMark> m_rbMarks;                    // the strokes of the session (kept in the picture's removal when a result is taken)
    void startRemoveBackground(const QVector<BackgroundMark> &marks);
    void takeRemoveBackgroundResult(const std::shared_ptr<RemoveBgJob> &job);
    bool m_cropOpen = false;   // a crop session holds a change open (cropSessions)
    int m_cropPage = 0;        // the slide and the selection it began with, which its step is filed under
    QStringList m_cropSel;
    void finishChange(int page, const QStringList &selection);
    void leaveCrop() { if (m_cropOpen) endCrop(true); }
    QString m_path;
    QString m_untitledName;
    QString m_newName;
    int m_page = 0;
    QString m_master;
    bool m_spread = false;
    int m_mergeRecord = -1;
    QStringList m_sel;
    TextTarget m_text;
    NumberPick m_numberPick;
    bool m_changingNumbers = false;   // (a change the picked numbers are the target of: beginChange does not let them go for it)
    std::function<bool(const QString &, bool)> m_commandHookForTest;
    bool changeNumbers(const QTextCharFormat &f, const QString &label);
    bool changeNumberProps(const std::function<void(QTextListFormat &)> &change, const QString &label);
    QString m_readStory;
    int m_readFrom = -1, m_readTo = -1;
    QTextCursor m_cursor;
    CellBlock m_block;
    Tool m_tool = Tool::Select;
    struct RegroupSet {
        QStringList ids;   // the objects of one group the last Ungroup took apart
        ItemPtr group;     // that group without its objects: what it kept (name, description, link, the number its animations aim at)
    };
    QVector<RegroupSet> m_regroup;   // every group the last Ungroup took apart
    QString m_toolShape;

    bool m_readOnly = false;
    bool m_closed = false;
    static inline int s_entries = 0;
    static inline int s_snapshots = 0;
    static inline int s_spellBlocks = 0;
    int m_changeDepth = 0;
    QByteArray m_before;
    QStringList m_selBefore;
    int m_pageBefore = 0;
    QString m_masterBefore;
    QString m_label;
    bool m_typing = false;
    bool m_overtype = false;
    QTimer m_typingTimer;
};

// The status bar's mode indicator ("Insert" or "Overtype"), shown while the Insert key is let to turn overtype on.
QLabel *makeOvertypeIndicator(Editor *ed, QStatusBar *bar);

// The language that AutoCorrect and smart quotes follow in the text boxes: the one the program shows its words in.
QString typingLanguage();

} // namespace jp
