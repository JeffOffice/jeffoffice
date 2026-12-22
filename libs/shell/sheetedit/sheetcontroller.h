#pragma once
// The bindings between an editing session of a workbook (EditSession) and what shows it: the grid, the line a cell is typed into, the formula bar, the name box, and the sheet tabs. JeffCrunch's
// window and a SheetPane (a grid any program can put in a widget) both use it, so that typing, the formula bar, Undo and Redo, going to a name, and what a calculation tells are done once.
// The window calls it for: the batch put in the store (applyBatch), Undo and Redo (undoRedo), the data and tabs of a sheet (sheetData, fillTabBar), the fill by the handle (fillBlock), the move and copy
// by the border (moveBlock), Clear (clearBlock), and what a Go To selects (selectTarget). It keeps its own: what follows a batch (objects, status, saving), the key and signal wiring (wireHosted is the
// pane's; the window's has more in it), the name box and formula bar widgets (placed in its ribbon), the preview sheet, and the Go To that defines a name and says the Unhide hint.
// It makes no widget and asks no question: what a person must be told is a signal (`refused`, `calculationNote`), and what only a window does is a function the window gives it.
#include "core/export.h"
#include "app/celleditor.h"
#include "grid/gridview.h"
#include "grid/valuestore.h"
#include "sheetedit/autoheights.h"
#include "sheetedit/editsession.h"
#include "sheetedit/gotospecial.h"
#include "sheetedit/loader.h"

#include <QObject>
#include <QPointer>

#include <functional>
#include <memory>

class QLineEdit;

namespace jp::crunch {

class SheetTabBar;
class SheetCommands;

class JO_COMMON_EXPORT SheetController : public QObject {
    Q_OBJECT
public:
    // The widgets it works on (made by the window or the pane; it owns none). The tabs may be none.
    struct Parts {
        grid::GridView *view = nullptr;
        CellEditor *editor = nullptr;
        QLineEdit *formulaBar = nullptr, *nameBox = nullptr;
        SheetTabBar *tabs = nullptr;
    };
    // Where an entry is being typed (the window reads it everywhere it asks whether a cell is being edited).
    struct EditState {
        bool active = false;
        int sheet = 0;
        quint32 row = 0, col = 0;
        QString original;                      // what the formula bar showed before (Esc puts it back)
        jp::grid::GridView::ViewState view;    // where the sheet was scrolled, and the selection (Esc puts them back)
    };
    enum class EnterMove { Down, Right, Up, Left, Stay };

    explicit SheetController(QObject *parent = nullptr);
    // The widgets are given when they are made (a window makes them after it is made).
    void attach(const Parts &parts, grid::ValueStore *values);
    // The session (null: none) and the loader it reads from; `takeBatches`: the loader's calcBatch signal and the session's cellsChanged are applied here (a host with no window of its own to do it).
    void setSession(EditSession *session, WorkbookLoader *loader, bool takeBatches);
    // The keys and signals of the widgets are wired to the functions below (the pane does this; a window has its own wiring, with more in it).
    void wireHosted();
    // Where the line over the cell goes, when it is not the grid's own cells (the window's pages view).
    void setPlacer(const std::function<void()> &placer) { m_placer = placer; }
    EditSession *session() const { return m_session; }
    // Whether this controller applies the session's changes itself (a pane with no window of the app) and not a window that does.
    bool takesBatches() const { return m_takeBatches; }
    grid::GridView *view() const { return m_p.view; }
    // The workbook as it was read (the styles the session changes are in it).
    const std::shared_ptr<LoadedBook> &loaded() const { return m_loaded; }
    // A hosted pane measures the rows whose height follows what is in them at the end of each edit (called by the controller itself; a host that saves at once may call it first).
    void settleHeights();
    // The commands of a worksheet by id (sheetcommands.h): made when first asked for.
    SheetCommands *commands();

    EditState &edit() { return m_edit; }
    const EditState &edit() const { return m_edit; }
    bool isEditing() const { return m_edit.active; }
    bool &syncingEditors() { return m_syncing; }
    bool &finishing() { return m_finishing; }
    qint64 &tabOriginCol() { return m_tabOriginCol; }
    qint64 &tabRow() { return m_tabRow; }
    // A run of Tabs moved the cursor: the run goes on from the cell it is in now.
    void tabRunMoved();
    // The grid said its selection changed: the run of Tabs ends if the cursor is not where the run is. (The grid says it when it is given its data again too, a wider column for one, with the selection as it was.)
    void endTabRunIfLeft();
    EnterMove &enterMove() { return m_enterMove; }
    // Set by the window while it does an Undo or Redo: the cells that change are then shown (the cursor goes to the first).
    bool &undoing() { return m_undoing; }
    // The sheet the grid shows (from 0, in the workbook's order); -1 before one is shown.
    int sheet() const { return m_sheet; }
    // The sheets with tabs (shown ones, in order), as the tabs hold them.
    const QVector<int> &tabSheets() const { return m_tabSheets; }

    // ---- what a calculation tells
    struct Batch {
        std::vector<jp::grid::ValueStore::Item> shown;   // the results as cells now are (the places a session's edits moved them to)
        bool active = false;                              // some are on the sheet in view and were drawn again
    };
    // A batch put in the store, and what of it is on the screen drawn again (the steps the window and a host both take, in this order).
    Batch applyBatch(const std::shared_ptr<CalcBatch> &batch, const std::shared_ptr<LoadedBook> &loaded, int shownSheet);
    // The session told that cells changed: the grid side of it (the formulas that show widen their columns; the bars follow; Undo and Redo show the cell they changed). True if the bars were refreshed.
    bool cellsChanged(int sheet, int shownSheet, const std::vector<jp::grid::ValueStore::Item> &cells, const std::function<void(int)> &setSheet = nullptr);

    // Numbers just put in the cells (typed, pasted, or made by a number format) widen the columns that have the width they began with, to show them: the width goes in the last step of
    // the session, which is the one that made the numbers. Looks at the cells that are there only, and at most kMaxWidenLooked of them (real selections hold a few thousand).
    void widenForCells(int sheet, const jp::office::sheet::CellRange &cells);
    static constexpr qint64 kMaxWidenLooked = 100000;

    // ---- showing
    // What the grid is given for a sheet of a workbook that was read: the styles, strings, calculation, values, and geometry (the window and the pane both give it these). With no calculation (`haveCalc`
    // false, or none in the book) `sheet` is left null for the caller to fill.
    static grid::GridData sheetData(const LoadedBook &loaded, int sheet, grid::ValueStore *values, bool haveCalc = true);
    // The tabs of a bar made for the sheets that are shown (hidden and very hidden ones kept out), the sheet `current` marked; `tabSheets` gets the workbook's place of each tab, and `each(tab, sheet)`
    // is called for each tab made.
    static void fillTabBar(SheetTabBar *tabs, const LoadedBook &loaded, int current, QVector<int> *tabSheets, const std::function<void(int, int)> &each = nullptr);
    // The sheet shown in the grid, from the workbook the session was made from.
    void showSheet(int sheet, bool keepView = false);
    // The tabs for the sheets that are shown (hidden and very hidden ones are kept out), the sheet in view marked. The tabs row is hidden by the pane when there is one.
    void fillTabs();
    // The name box shows the selection's address (not while it is typed in).
    void showName();
    // The formula bar shows what the cell with the cursor holds (a part of a very long text); the whole text is returned. Not while an entry is typed.
    // `sheet`: the sheet in view, when the host keeps it itself (the window); -1: the one this controller shows.
    QString refreshBar(int sheet = -1);
    bool barGreyed() const { return m_barGreyed; }
    // The line over the cell being edited: where it is, and the font of the cell. `onPages`: zoom and viewport of another view of the cells (the window's pages view) are given.
    void placeEditor(const QRect &cell, const QRect &viewport, double zoom);
    void placeEditor();

    // ---- entries
    // Whether a cell may be changed now; if not, the words (empty when it is only that nothing is to be done).
    bool mayEdit(QString *why = nullptr) const;
    // The entry is opened (the state, the texts, the line shown and focused). No check is made: begin does them.
    void openEntry(const QString &initial, CellEditor::Mode mode, bool fromBar, bool forcedToBar, int sheet, quint32 row, quint32 col, const QString &original);
    // A key that types, F2, or the bar: the cell with the cursor is checked and the entry opened (a refusal is said through `refused`). False if it was not opened.
    bool beginEdit(const QString &initial, CellEditor::Mode mode, bool fromBar);
    // The entry is put in its cell (or the block with Ctrl+Enter, or as an array). `askRule`: called when a rule of validation that only warns does not allow it (true goes on). A failure leaves the entry
    // as it is, with the cursor where the fault is, and says so through `refused`; false then.
    using AskRule = std::function<bool(const EditSession::Outcome &)>;
    struct Entered {
        EditSession::Outcome outcome;
        bool declined = false;   // a rule that warns did not allow it, and the person said not to go on (`outcome` has the rule's words)
        bool fill = false, asArray = false;
    };
    // `onShownSheet`: the entry's sheet is the one in view (the block selected is then the block filled, or made an array).
    Entered enterEntry(const QString &text, CellEditor::Way way, const jp::office::sheet::RichText *rich, bool onShownSheet, const AskRule &askRule);
    // The entry is finished (Enter, Tab, Esc, a click on another cell, a command): true if there is none left to finish (no entry, or put in). False: it was refused.
    bool commitEdit(CellEditor::Way way = CellEditor::Way::Stay);
    void cancelEdit();
    // The selection goes on from the cell as the key that ended the entry says (Enter's direction is the person's choice).
    void moveAfterEntry(CellEditor::Way way, quint32 row, quint32 col);
    // Undo and Redo of the session (nothing while an entry is typed); the cell that changes is shown.
    void undo();
    void redo();
    // The step is undone or redone (the cell that changes is shown); true if one was. `what` gets the step's name as the stack gave it, before it was taken. The window's checks of its own come before this.
    bool undoRedo(bool redo, QString *what = nullptr);
    // The name box: an address, a range, whole rows or columns, or the name of a range. A sheet that is not shown is switched to by `setSheet` (the pane's own is used when none is given).
    // True if it went there; false, with `refused`, if the text names nothing.
    // The grid selects what an address resolved to (whole rows, whole columns, or the range) on the sheet in view; the sheet is switched to before.
    void selectTarget(const GoToTarget &target);
    // The same for a list: every range is selected, and the first one's first cell has the cursor and is in view.
    void selectTargets(const QVector<GoToTarget> &targets);
    bool goTo(const QString &text, const std::function<void(int)> &setSheet = nullptr);
    // The fill handle was dragged, or the border of the selection was dropped: the session is asked. Each says its refusal through `refused`.
    struct Filled {
        EditSession::Outcome outcome;
        bool done = false;   // the session was asked (false: nothing to fill)
        jp::office::sheet::CellRange from;
        EditSession::FillDirection direction = EditSession::FillDirection::Down;
        quint32 count = 0;
        EditSession::FillOptions options;
    };
    // The session is asked to fill `extent` from `source` on the sheet in view (`sheet`); the selection is not changed.
    Filled fillBlock(int sheet, const jp::grid::GridRange &source, const jp::grid::GridRange &extent, bool ctrl);
    void fillDragged(const jp::grid::GridRange &source, const jp::grid::GridRange &extent, bool ctrl);
    // The block is moved to `target` (what points at it follows), or with `copy` a copy of it is pasted there, on `sheet`; the selection is not changed and nothing is said (`tooMany`: the copy could not be made).
    // `structural`: what runs a change of this kind for a window (a busy cursor); the move is given to it.
    using Structural = std::function<EditSession::Outcome(const std::function<EditSession::Outcome()> &)>;
    struct Moved {
        EditSession::Outcome outcome;
        bool done = false, tooMany = false;
        jp::office::sheet::CellRange to;
    };
    Moved moveBlock(int sheet, const jp::grid::GridRange &source, const jp::grid::GridRange &target, bool copy, const Structural &structural = nullptr);
    void moveDragged(const jp::grid::GridRange &source, const jp::grid::GridRange &target, bool copy);
    // The cells selected (every range, in one step) are cleared on `sheet`; nothing is said.
    EditSession::Outcome clearBlock(int sheet);
    void clearSelection();

    // The sentence about a calculation that did not work out every formula (empty when it did), as the session says it; sent after each change when it differs from the one told last.
    QString calculationNote() const { return m_note; }

Q_SIGNALS:
    // What a person must be told: a title for the kind of thing and the sentence. The host shows it where it likes.
    void refused(const QString &title, const QString &words);
    void calculationNoteChanged(const QString &words);
    void editingChanged(bool active);
    void sheetShown(int sheet);
    void barsRefreshed();
    void tabsRefilled();
    // The grid was made again from the workbook after a change of values, formats, sizes, moved cells, or sheets (a host that paints the grid itself needs nothing more; a test counts these).
    void redrawn();

public:
    // Whether the note about the calculation changed since it was told (and tells it).
    void tellCalculationNote();

private:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void onBatch(const std::shared_ptr<CalcBatch> &batch);
    void finishEntry(CellEditor::Way way);
    void tabChanged(int tab);

    Parts m_p;
    grid::ValueStore *m_values = nullptr;
    QPointer<EditSession> m_session;
    QPointer<WorkbookLoader> m_loader;
    std::shared_ptr<LoadedBook> m_loaded;
    EditState m_edit;
    bool m_syncing = false, m_finishing = false, m_undoing = false, m_barGreyed = false, m_takeBatches = false, m_connected = false, m_hosted = false;
    qint64 m_tabOriginCol = -1, m_tabRow = -1;
    grid::Selection m_tabAt;   // where the run is: what was selected after its last Tab, and on which sheet
    int m_tabSheet = -1;
    EnterMove m_enterMove = EnterMove::Down;
    int m_sheet = -1;
    QVector<int> m_tabSheets;
    QString m_formulaFull, m_note;
    CellEditor::Mode m_mode = CellEditor::Mode::Typing;
    std::function<void()> m_placer;
    bool m_switchingTabs = false;
    SheetCommands *m_commands = nullptr;
    AutoRowHeights m_autoHeights;
    bool m_settling = false;
};

} // namespace jp::crunch
