#pragma once
// JeffCrunch's main window: the ribbon, the name box and formula bar, the grid, the sheet tabs, and the status bar, with the File screen over them. It opens a workbook on a
// worker (WorkbookLoader), shows the first rows at once, and when the whole workbook is read works its formulas out a few milliseconds at a time. A person types into cells (over the
// cell, in it with F2 or a double click, or in the formula bar), clears them with Delete, undoes and redoes, and saves the workbook as it was read with only what changed put in.

#include "app/appwindow.h"
#include "core/picturecrop.h"
#include "office/bodyoptions.h"
#include "app/compatdialog.h"
#include "app/getdata.h"
#include <atomic>
#include <memory>
#include "app/missingfonts.h"
#include "app/packandgo.h"
#include "app/readaloud.h"
#include "app/selectionpane.h"
#include "app/versionstore.h"
#include "app/recovery.h"
#include "app/filetasks.h"
#include "app/infopage.h"
#include "app/objectsdialog.h"
#include "app/pastedefaults.h"
#include "app/pasteoffer.h"
#include "io/pdfcrypt.h"

#include <tuple>
#include "app/anchordialogs.h"
#include "app/condrulesdialog.h"
#include "app/quickanalysis.h"
#include "app/threadspane.h"
#include "app/celleditor.h"
#include "app/filterpopup.h"
#include "app/finddialog.h"
#include "app/slicetuner.h"
#include "app/accessibilitypane.h"
#include "core/accesscheck.h"
#include "app/watchwindow.h"
#include "core/csvexport.h"
#include "app/formatdialog.h"
#include "app/widgets.h"
#include "office/theme.h"
#include "core/color.h"
#include "core/textdirection.h"
#include "core/texteffects.h"
#include "sheetedit/autoheights.h"
#include "sheetedit/auditing.h"
#include "app/chartdesign.h"
#include "sheetedit/editsession.h"
#include "sheetedit/sheetcommands.h"
#include "sheetedit/sheetcontroller.h"
#include "core/errorcheck.h"
#include "core/formulasteps.h"
#include "core/formulaspot.h"
#include "core/filterlist.h"
#include "core/findrun.h"
#include "core/functioninfo.h"
#include "sheetedit/gotospecial.h"
#include "sheetedit/loader.h"
#include "grid/gridview.h"
#include "grid/valuestore.h"
#include "sheet/chartmake.h"
#include "sheet/customviews.h"
#include "sheet/pagesetup.h"
#include "sheet/sheetreader.h"
#include "sheet/tablestyle.h"

#include "app/repeat.h"
#include <QElapsedTimer>
#include <QTimer>
#include <optional>
#include <QHash>
#include <QPixmap>
#include <QKeySequence>
#include <QLabel>
#include <QPointer>
#include <QSet>
#include <QInputMethodEvent>
#include <QTextCharFormat>
#include <QTimer>
#include <atomic>
#include <functional>
#include <map>
#include <QTemporaryFile>
#include <memory>
#include "core/style.h"
#include <optional>
#include <set>
#include <unordered_map>

class QComboBox;
class QDialog;
class QDockWidget;
class QPrinter;
class QSpinBox;
class QThread;
class QUndoStack;
class QLabel;
class QLineEdit;
class QMenu;
class QPlainTextEdit;
class QSlider;
class QVBoxLayout;
class QToolButton;
class QDomElement;

namespace jp {

class SlicerPane;
class CommentThreadsPane;
class OutlineGutter;
class TextArtItem;
class OnlinePicturesPane;
}
class QUrl;

namespace jp {

struct SelectDataRequest;
struct ObjectProperties;
namespace office { struct Chart; }
class CrunchFileScreen;
struct PageSetupRequest;
namespace grid {
struct ObjectBox;
struct SheetPrint;
class PageLayoutView;
class PageLayoutSource;
}
namespace office::sheet {
struct PageSetup;
enum class ControlKind : quint8;
}
class FormulaHelper;
class FunctionArgumentsDialog;
class DataFormDialog;
class ConnectionsPane;
class StepsEditor;
class HelpView;
class PivotFieldsPane;
struct ValueFieldSettings;
struct FieldSettings;
struct GroupChoice;
struct CalculatedFieldChoice;
struct CalculatedItemChoice;
struct SolveOrderChoice;
struct PivotOptionsChoice;
class HelpWindow;
class ObjectPicker;
class ShapeTextEdit;
class Ribbon;
struct RibbonParts;
namespace crunch {
class PrintJob;
struct PrintChoices;
struct PrintJobOptions;
struct PrintViewSizes;
class SheetObjects;
struct ObjectClip;
struct SheetCarry;
struct CarryBudget;
struct ControlOperation;
enum class ObjectAlign;
class SheetTabBar;
}

// For tests of Check Compatibility: how many checks' threads are running, and a function each calls first (given the flag that stops it).
std::atomic<int> &compatAliveForTest();
std::function<void(const std::atomic<bool> &)> &compatWorkerHookForTest();

class CrunchWindow : public AppWindow, private ChartDesignHost {
    Q_OBJECT
public:
    explicit CrunchWindow(QWidget *parent = nullptr);
    ~CrunchWindow() override;

    // The fonts the cells use, for the bar after a workbook opens that says some aren't on this computer. A workbook read from a text file (.csv, .tsv, .txt) names no fonts:
    // its cells are in the program's own font, so it has none to report.
    jp::MissingFontsHost missingFontsHost();

    QAction *act(const QString &id) const override;
    QStringList actionIds() const override;
    Ribbon *ribbon() const override { return m_ribbon; }
    grid::GridView *view() const { return m_view; }
    QString ribbonErrors() const { return m_ribbonErrors; }

    // ---- the File screen's Info page: properties, protection, and Inspect (crunchwindow_info.cpp)
    QWidget *buildInfoPage(QWidget *parent);
    // The workbook's properties as they are now (the ones a person edited and has not saved, else the file's).
    office::PackageProps properties() const;
    // Applies properties a person edited: they are written when the workbook is saved.
    void applyProperties(const office::PackageProps &props);
    // Mark as Final: the workbook is saved, then held for reading only; off, it can be edited again.
    void setMarkedFinal(bool on);
    bool markedAsFinal() const { return office::isMarkedFinal(properties().custom); }
    // The reason Mark as Final can't be done for this workbook ("" when it can): the file it is saved to must be a kind that keeps the mark.
    QString markFinalBlocked() const;
    // Whether the workbook is set to open for reading only each time (a property it keeps in its file); turning it off also lets this window edit.
    bool alwaysOpensReadOnly() const { return office::isAlwaysOpenReadOnly(properties().custom); }
    QString alwaysReadOnlyBlocked() const;
    void setAlwaysOpenReadOnly(bool on);
    // Check Compatibility for a .csv file: what the file would leave out of the workbook, said without saving (crunchwindow_info.cpp).
    QStringList csvPasswordNote() const;   // the line for a workbook with a password (none without one)
    QStringList csvFound() const;    // what a .csv file leaves out, without the file's own choices
    QStringList csvLosses() const;   // the same with them
    int removePersonalInformation();
    // Shows or hides the note on the status bar that says the workbook is marked as final and open for reading only.
    void updateFinalNote();
    // What Inspect Workbook looks for (and can take out); the box shows them.
    QVector<InspectItem> inspectItems();
    void inspectWorkbook();

    // ---- the file
    QString filePath() const { return m_path; }
    // The windows that show a workbook (or are reading one), in the order they were made.
    static QList<CrunchWindow *> crunchWindows();
    // The window View > View Side by Side has this one's scrolling follow (null when it is not on).
    CrunchWindow *sideBySidePartner() const { return m_sidePartner; }
    // The name the title shows: the file's, or "Book1" for a window with none.
    QString displayName() const;
    bool hasWorkbook() const { return bool(m_loaded); }
    // Opens a workbook: in this window if it holds none, else in a window of its own. The reading goes on in the background (loadFinished says when it is over); false, with the
    // reason shown, if the file can't be read at all.
    // `how`: as it is (the default), read-only, as a copy (a workbook with no file of its own; the file is never written), or in a window of its own even if this one holds nothing.
    bool openFile(const QString &path, OpenHow how = OpenHow::Normal);
    // Shows the file dialog and opens what is chosen the way `how` says.
    void browseAndOpen(OpenHow how = OpenHow::Normal);
    void setReadOnly(bool on) override;
    QString lastRepairFileForTest() const { return m_lastRepairFile; }
    bool isLoading() const { return m_loading; }
    // Makes the window hold a new, empty workbook (one sheet, "Sheet1", and a name like "Book1" until it is saved), read the way a file is: the calculation, the worker and the editing session
    // are the same. loadFinished says when it is ready. A window that is already showing a workbook is not changed (false).
    bool newBlank();
    // Whether the window holds a new workbook nobody has changed or saved (or is still getting it ready): a file opened in it takes its place.
    bool isUntouchedBlank() const;
    // For a window made only to hold the file it is asked to open: when that file can't be read, the window closes (after the message) instead of staying empty.
    void setClosesIfOpenFails(bool closes) { m_closeIfOpenFails = closes; }
    // The path a Save writes to: the file's own for a workbook of the XML form. For one read from the older binary form (.xls) it is a new name with the ending .xlsx: the person is told
    // in plain words that workbooks are saved as .xlsx and the file is not changed, and asked for the name (the file dialog, or the picker a test sets); the file it was read from is never
    // the answer. Empty if there is no workbook or the person cancels.
    QString pathToSave();
    // The name Save As starts with for a workbook that has no file: the first cell with usable text (the default name when there is none); the workbook's own name once it has one.
    QString suggestedName() const;
    // The loader that reads the workbook and works it out (a test holds its worker back to make what it checks independent of speed).
    crunch::WorkbookLoader &workbookLoader() { return m_loader; }
    bool isCalculating() const { return m_calculating; }
    // A copy or cut is still being turned to text (a large selection is done a few milliseconds at a time); the clipboard has it when this is false.
    bool isCopying() const { return m_copy != nullptr; }
    // ---- editing
    // The entry in progress (typed over a cell, or in it, or in the formula bar) is finished: the cell takes it (one step of Undo), and the selection goes the way the key says. False,
    // with the reason shown, and the entry still there, if the cell can't take it (a formula that is not one).
    bool isEditing() const { return m_edit.active; }
    CellEditor *cellEditor() const { return m_cellEditor; }
    crunch::EditSession *session() const { return m_session.get(); }
    // The controller of the sheet the window shows (for tests: which session it holds).
    const crunch::SheetController *controller() const { return &m_ctl; }
    // Replace Fonts (Home > Find & Select): the box that swaps one font the cells use for another on every sheet; one step of Undo.
    void replaceFonts();
    // What the notes and links ask through, and how an address is opened (a test gives its own: nothing is ever opened but by a click or a command).
    AnchorHooks &anchorHooks();
    // The expanded formula bar (Ctrl+Shift+U, or the arrow at the end of the bar): several lines for a long formula, kept for the next time the program starts. `remember` false is for the start.
    void setFormulaBarExpanded(bool expanded, bool remember = true);
    bool formulaBarExpanded() const;
    QPlainTextEdit *expandedFormulaBox() const { return m_formulaBox; }
    // The looks the entry being made gives its parts, as the formats the cell's line and the bar are given (for tests: what is shown, without counting on a font's widths); empty when the entry has none.
    QList<QInputMethodEvent::Attribute> entryLooks() const { return entryLookAttributes(0); }
    // Data > Import Text Into Sheet: asks for a text file, then brings it in at the selected cell as one step of Undo (importTextFile, which tests call with a path). False when nothing was brought in.
    bool importTextIntoSheet();
    bool importTextFile(const QString &path);
    // The fields the last importTextFile split out of the file (for tests: the work is the budget of one step, not the size of the file).
    qint64 lastTextImportFields() const { return m_lastImportFields; }
    // Whether opening a .csv, .tsv, or .txt file asks how it is read (the program turns it on; a window made for a test leaves it off, and the file is detected). Open Text File asks always.
    void setPromptForText(bool on) { m_promptForText = on; }
    // How a text file of values is read when the command line said (--separator, --encoding, --decimal): no question is asked for it.
    void setTextImport(std::shared_ptr<const jp::office::sheet::CsvImport> how) { m_textImport = std::move(how); }
    // The person's language: how numbers are typed and shown (the decimal mark, the grouping of digits, the order of a date). The window begins with the system's.
    void setLocale(const QLocale &locale);
    // The objects over the cells (null before the window is built).
    crunch::SheetObjects *objects() const { return m_objects.get(); }
    QUndoStack *undoStack() const;
    bool commitEdit(CellEditor::Way way = CellEditor::Way::Stay);
    void cancelEdit();

    // ---- Find and Replace, Go To (crunchwindow_find.cpp)
    // The dialog of Find and Replace (null until it is first shown), and whether a search is going on (it is made a few thousand cells at a time).
    FindDialog *findDialog() const { return m_findDialog; }
    bool isSearching() const { return bool(m_findRun) || bool(m_replacePlan) || m_applying == 2; }
    // Goes to what the text names: a cell, a range, a cell of another sheet, whole rows or columns, a defined name. False, with the reason shown, if it names nothing.
    bool goToReference(const QString &text);
    // Whether a command works with several ranges selected (see mk): the others refuse, and say so.
    static bool worksOnSeveralRanges(const QString &commandId);
    // Select by Kind: the first range of the cells found is selected and the rest are tinted (the next click takes the tint away). False, with the reason shown, if there are none.
    bool goToSpecial(const jp::crunch::SpecialOptions &options);
    // What Go To asks for (a reference) and Select by Kind (the kind of cells): dialogs unless these stand in for them (tests); false gives it up.
    // Asked at open when the workbook says to ask about its links: the number of sources that can be read and of cells that read them; true updates the links.
    // A hook that sees each command as it is dispatched (after the crop frame is let go) and runs nothing of it when it returns true: a test walks every command without a dialog or a save.
    void setCommandHookForTest(std::function<bool(const QString &)> hook) { m_commandHookForTest = std::move(hook); }
    void setGoToAsker(const std::function<bool(QString *)> &asker) { m_goToAsker = asker; }
    // What a conditional formatting rule is asked for (a test answers in place of the window): the kind of rule, the one or two values, and how the cells look (a place in the ready-made looks).
    struct CondAnswer {
        enum class Kind { Greater, Less, Between, Equal, Contains, Duplicate, Top, Bottom, TopPercent, BottomPercent, Above, Below, DateOccurring } kind = Kind::Greater;
        QString value1, value2;
        int preset = 0;
        bool custom = false;   // the person's own look (Custom Format): `customLook`
        jp::office::sheet::DifferentialFormat customLook;
    };
    // How many rules the last change of the selection looked at for the choices of Clear Rules.
    qint64 condRulesScanned() const { return m_condScanned; }
    void setCondAsker(const std::function<bool(CondAnswer *)> &asker) { m_condAsker = asker; }
    // The menu of one gallery of Conditional Formatting (0 data bars, 1 color scales, 2 icon sets): a choice the pointer rests on is shown on the selected cells without a trace (the session's
    // previewCondRule, as Quick Analysis shows one), and is taken back when the pointer leaves or the menu closes.
    QMenu *condGalleryMenu(int which, QWidget *owner) { return buildCondGalleryMenu(which, owner); }
    // New Rule and Edit Rule ask for the whole rule (a test answers in place of the window); `editing` is true for a rule that exists.
    // The look of a rule is asked for in the Format Cells box limited to what a rule carries (a test answers in place of it): the look it starts from, and the look made.
    void setCondLookAsker(const std::function<bool(const jp::office::sheet::DifferentialFormat &, jp::office::sheet::DifferentialFormat *)> &asker) { m_condLookAsker = asker; }
    void setCondSpecAsker(const std::function<bool(CondSpec *, bool editing)> &asker) { m_condSpecAsker = asker; }
    // Quick Analysis (crunchwindow_quick.cpp): the button and its box, for tests.
    QuickAnalysis *quickAnalysis() const { return m_quick; }
    QString quickLookNote() const { return m_quickLookNote; }   // (the line a look shows in place of what it can't, for tests)
    // Manage Rules asks for the list as it is to be (a test answers in place of the window): the rules as they are, and the editor that New Rule and Edit Rule use.
    using CondEditor = CondManageDialog::Editor;
    void setCondManageAsker(const std::function<bool(const QVector<CondManageDialog::Item> &, const CondEditor &, QVector<crunch::EditSession::CondManaged> *)> &asker) { m_manageAsker = asker; }
    // Asks for the name of a new cell style (a test answers in place of the window); false when it is given up.
    void setStyleNameAsker(const std::function<bool(QString *)> &asker) { m_styleNameAsker = asker; }
    void setSpecialAsker(const std::function<bool(jp::crunch::SpecialOptions *)> &asker) { m_specialAsker = asker; }

    // ---- Sort (crunchwindow_sort.cpp)
    // Sorts the cells of the range (or, with none valid, the selection, or the block around the cell with the cursor) in the order the spec says; Sort A–Z and Z–A, and Sort…, come
    // here. The work is done a slice at a time, the order on a thread of its own, and the step on the window's thread; sortFinished says when it is over.
    bool sortRange(const jp::office::sheet::CellRange &range, const jp::crunch::SortSpec &spec);
    bool isSorting() const { return bool(m_sortPlan) || m_applying == 1; }
    // A big sort or replace is put in a slice at a time; a test makes the slices all one size (the cells each does).
    void setFixedSlices(qint64 cells);
    bool isApplying() const { return m_applying != 0; }
    // What Sort… asks for: given the range and the spec it begins from, the spec the person chose (a dialog unless this stands in for it: tests); false gives it up.
    void setSortAsker(const std::function<bool(const jp::office::sheet::CellRange &range, jp::crunch::SortSpec *spec)> &asker) { m_sortAsker = asker; }
    // And what is asked when cells next to the selection hold data that would not be sorted with it: true sorts the whole block, false only what is selected (a message unless this stands in).
    void setExpandAsker(const std::function<bool()> &asker) { m_expandAsker = asker; }

    // ---- Pick a Function (crunchwindow_function.cpp)
    // Begins a formula with the function (or puts it at the cursor of the formula being typed): "=NAME()" with the cursor inside the brackets. False if there is no such function, or the
    // entry being made is not a formula.
    bool insertFunction(const QString &name);
    // What Pick a Function asks (the function's name): a dialog unless this stands in for it (tests); false gives it up.
    void setFunctionAsker(const std::function<bool(QString *)> &asker) { m_functionAsker = asker; }
    // The Function Arguments dialog that follows (or comes first, when the cursor is in a function's brackets): a stand-in for the person (tests) gets the dialog, fills it, and says whether OK was
    // pressed. When Pick a Function is stood in for and this is not, the formula is only begun with the function (see insertFunction).
    void setArgumentsAsker(const std::function<bool(FunctionArgumentsDialog *)> &asker) { m_argumentsAsker = asker; }

    // ---- the Formulas tab (crunchwindow_formulas.cpp, crunchwindow_names.cpp, crunchwindow_calc.cpp, crunchwindow_audit.cpp)
    // The help while a formula is typed (the list of functions and names that fit, and the arguments of the function being typed).
    FormulaHelper *formulaHelper() const { return m_helper; }
    // How many times the sheet's whole picture was made again (a test counts them: a small change does not make it again).
    int sheetShows() const { return m_sheetShows; }
    // How many edits of whole rows or columns the grid followed in place (the sheet was not shown again).
    int inPlaceUpdates() const { return m_inPlaceUpdates; }
    // Names: the list, a name made for the cells selected, names made from the labels around them, and a name put in the formula being typed (or begun). What the dialogs ask is
    // asked of these instead when a test sets them; false gives it up.
    void showNames();
    bool defineNameCommand();
    bool nameFromCellsCommand();
    bool applyNamesCommand();
    // Data > Edit Links: the workbooks this one reads, with Open Source, Check Status, and Break Link.
    void editLinksCommand();
    // What happens to the links when the file has been opened and worked out: updated, left, or asked (see EditSession::UpdateLinks).
    void linksOnOpen();
    crunch::EditSession::UpdateLinks linksOpeningMode() const;
    bool pivotFilesOnOpenAllowed(int tables);
    void openLinkSource(const QString &path) { openFile(path); }
    // Paste > Set Default Paste: what the Paste button and Ctrl+V put in (all, or values, formulas, and so on) when cells are on the clipboard; asked as the number of the choice.
    bool setDefaultPaste();
    static QVector<PasteDefaultRow> pasteDefaultRows();   // Set Default Paste, for the Options page and for Paste
    void setDefaultPasteAsker(const std::function<bool(int *)> &asker) { m_defaultPasteAsker = asker; }
    // Insert > Icons: the icons the picker gave, each put on the sheet as a picture.
    bool insertIcons();
    // Insert > Barcode: the shared dialog asks for the barcode, which goes on the sheet as a picture; with a barcode selected it edits that one (the new barcode takes its place, one step).
    bool insertBarcode();
    // A barcode made from a cell follows it: when cells change, each one whose cell holds other text than the barcode is put in its place as one made from the cell's text now (same place, size, and
    // order), as one step of Undo. Done once control returns to the event loop, so that it is a step after the one that changed the cell.
    void scheduleBarcodeSync(int afterMs = 0);
    void syncLinkedBarcodes();
    // For tests: how many barcodes the sync tried to make from a cell, and the longest turn it took, in milliseconds.
    qint64 barcodeTriesForTest() const { return m_barcodeTries; }
    qint64 longestBarcodeTurnForTest() const { return m_longestBarcodeTurn; }
    int mostBarcodeSwapsInATurnForTest() const { return m_mostBarcodeSwapsInATurn; }
    int barcodeTurnsForTest() const { return m_barcodeTurns; }
    qint64 barcodeFailuresToldForTest() const { return m_barcodeFailuresTold; }
    // Insert > Barcodes From Cells: a barcode for each filled cell of the range, with the cell's text as its data and the type and look of `look`, one under the next to the right of the range, as one step.
    // Cells whose text the code can't hold are named in `problems` and get none; more than `most` cells make none (`tooMany`).
    bool insertBarcodeColumn();
    struct BarcodeColumnResult {
        int made = 0;
        QStringList problems;
        bool tooMany = false;
        qint64 visited = 0;   // the cells looked at
    };
    BarcodeColumnResult insertBarcodesFromCells(const jp::office::sheet::CellRange &range, const QJsonObject &look, int most = 500);
    void setIconsPicker(const std::function<QStringList()> &picker) { m_iconsPicker = picker; }
    void setApplyNamesAsker(const std::function<bool(const QStringList &, QStringList *)> &asker) { m_applyNamesAsker = asker; }
    bool insertName(const QString &name);
    QMenu *namesMenu();
    // For tests: how many times the sorted list the menu shows was made (it is made again only when a name or the sheet in view changes).
    int namesMenuBuilds() const { return m_menuBuilds; }   // the names to choose from, as a menu (not shown); the caller owns it
    void setNameAsker(const std::function<bool(crunch::EditSession::NameDraft *)> &asker) { m_nameAsker = asker; }
    void setEdgesAsker(const std::function<bool(int *)> &asker) { m_edgesAsker = asker; }
    // How the workbook calculates: the mode (a change of it is one step of Undo), the circles, and the work that waits when it is done by hand.
    void setCalculationMode(jp::office::sheet::CalcMode mode);
    // F9: this workbook is worked out again, and so is every other workbook that is open (each in its own window).
    void calculateAllWorkbooks();
    // This workbook alone worked out again (the worker's: it is asked, and does).
    void calculateThisWorkbook();
    bool calculationDue() const { return m_calcDue; }
    // The formulas found in circles when the last calculation ended (0 when the workbook goes round them, or has none), and the list of them.
    qint64 circularCount() const { return m_circular; }
    bool showCircularReferences();
    void setIterationAsker(const std::function<bool(crunch::CalcSettings *)> &asker) { m_iterationAsker = asker; }
    // Checking formulas: arrows from the cells the formula in the cell with the cursor reads (one more step back each time), arrows from the cell to the formulas that read it (one more step
    // on each time), and the arrows taken away. They are taken away by any change to the workbook. False, with the reason in the status line, when there is nothing to draw.
    bool tracePrecedents();
    bool traceDependents();
    bool traceError(bool quiet = false, bool *cut = nullptr);
    bool stepError(bool forward);
    // How many times Next Error and Previous Error looked through the sheet for its errors (a test counts them: a press steps through the list kept).
    int errorListBuilds() const { return m_errorListBuilds; }
    void removeArrows();
    int arrowCount() const { return int(m_trace.size()); }
    // The circular references named once in a message each time they begin (not again while they stay).
    int circularNotices() const { return m_circularNotices; }

    // ---- the message of a rule of validation (crunchwindow_cells.cpp)
    // The note shown beside the cell with the cursor when a rule of validation for it has a message to show (its title and text); null while there is none.
    QWidget *inputMessage() const { return m_inputMessage && m_inputMessage->isVisible() ? m_inputMessage.data() : nullptr; }

    // ---- the filter (crunchwindow_filter.cpp)
    // Turns the filter on (over the block around the cell with the cursor, or the cells selected) or off; and sets the sheet's filter to `filter`, as one step (a large one is worked out a
    // slice at a time; filterFinished says when it is over). The drop-down of a button of the filter is a FilterPopup, kept in `filterPopup` while it is up.
    void toggleFilter();
    bool applyFilter(const jp::office::sheet::AutoFilter &filter, const QString &text, int table = -1);
    bool isFiltering() const { return bool(m_filterPlan); }
    FilterPopup *filterPopup() const { return m_filterPopup; }
    // ---- tables (crunchwindow_tables.cpp)
    // The gallery of looks as a widget (what the Table Looks menus hold), and a choice from it. For tests: the questions Insert > Table and Change Table Size ask are answered by these.
    QWidget *makeTableLooksPicker(QWidget *parent);
    void newTableStyle();
    void setTableStyleAsker(std::function<bool(QString *, QVector<jp::office::sheet::Workbook::TableStylePart> *)> asker) { m_tableStyleAsker = std::move(asker); }
    void tableGalleryChosen(const QString &style);
    bool showTotalsMenu(qint64 row, qint64 col);
    void setSparklineAsker(std::function<bool(QString *, QString *)> asker) { m_sparklineAsker = std::move(asker); }
    void setPageFieldAsker(std::function<QString(const QStringList &, bool *)> asker) { m_pageFieldAsker = std::move(asker); }
    void setChartTextAsker(std::function<bool(const QString &, QString *)> asker) { m_chartTextAsker = std::move(asker); }
    void setFormatAxisAsker(std::function<bool(bool, jp::office::ChartAxis *)> asker) { m_formatAxisAsker = std::move(asker); }
    void setMoveChartAsker(std::function<bool(const QStringList &, int *)> asker) { m_moveChartAsker = std::move(asker); }
    // test hook: the worksheets offered, then whether the chart goes to a new chart sheet (and its name) or to the worksheet at the place in the list
    void setMoveChartPlaceAsker(std::function<bool(const QStringList &, bool *, QString *, int *)> asker) { m_moveChartPlaceAsker = std::move(asker); }
    void setMoveChartShot(std::function<void(QDialog *)> shot) { m_moveChartShot = std::move(shot); }
    void moveChartDialog();
    void saveChartAsPicture();
    void saveChartTemplate();
    void applyChartTemplate();
    void setTemplatePicker(std::function<QString()> picker) { m_templatePicker = std::move(picker); }
    void setDateAxisAsker(std::function<bool(QString *)> asker) { m_dateAxisAsker = std::move(asker); }
    void setAxisValueAsker(std::function<bool(bool, double *)> asker) { m_axisValueAsker = std::move(asker); }
    void setTableMakeAsker(std::function<bool(QString *, bool *)> asker) { m_tableMakeAsker = std::move(asker); }
    void setTableSizeAsker(std::function<bool(jp::office::sheet::CellRange *)> asker) { m_tableSizeAsker = std::move(asker); }
    // test hook: the cells or table the new pivot table is made from, whether it goes on a sheet of its own, and where on a sheet (a cell, with the sheet's name before it if it is another)
    // The data entry form is opened (tests drive the dialog in place of exec()); true when it was shown.
    void setDataFormAsker(std::function<void(DataFormDialog *)> asker) { m_dataFormAsker = std::move(asker); }
    void setConnectionsAsker(std::function<void(ConnectionsPane *)> asker) { m_connectionsAsker = std::move(asker); }
    void setGetDataAsker(std::function<bool(GetDataRequest *)> asker) { m_getDataAsker = std::move(asker); }
    // test hook: the steps editor is shown (tests drive it in place of exec()); true for Close & Load, false for Cancel
    void setStepsEditorAsker(std::function<bool(StepsEditor *)> asker) { m_stepsEditorAsker = std::move(asker); }
    // test hook: runs on the worker thread before a file is read, with the flag Cancel sets (a test holds the worker there until it has pressed Cancel)
    void setGetDataHold(std::function<void(const std::atomic<bool> &)> hold) { m_getDataHold = std::move(hold); }
    void setGetDataReplaceAsker(std::function<bool(int cells)> asker) { m_getDataReplaceAsker = std::move(asker); }
    // test hook: the box that asks before a file named by a query from an opened workbook is read (the full paths and the words shown); true to read
    void setGetDataTrustAsker(std::function<bool(const QStringList &, const QString &)> asker) { m_getDataTrustAsker = std::move(asker); }
    void setRemoveDuplicatesAsker(std::function<bool(const QStringList &, QList<int> *)> asker) { m_removeDuplicatesAsker = std::move(asker); }
    void setPivotMoveAsker(std::function<bool(QString *)> asker) { m_pivotMoveAsker = std::move(asker); }
    void setPivotCreateAsker(std::function<bool(QString *, bool *, QString *)> asker) { m_pivotCreateAsker = std::move(asker); }
    // test hook: which of the recommended pivot tables is made (a place in the list given; false: none)
    void setPivotAdviceAsker(std::function<bool(const QVector<crunch::PivotAdvice> &, int *)> asker) { m_pivotAdviceAsker = std::move(asker); }
    SlicerPane *slicerPane() const { return m_slicerPane; }
    CommentThreadsPane *commentsPane() const { return m_commentsPane.data(); }
    int slicerFills() const { return m_slicerFills; }   // (for tests: how many times the pane was filled)
    void setPivotOptionsAsker(std::function<bool(bool *)> asker) { m_pivotOptionsAsker = std::move(asker); }   // test hook: whether a click writes GETPIVOTDATA
    // (test hook) the file a pivot table's data is in, asked after the cells of Create Pivot Table or Change Data Source: set `*file` to a path for data in another file, or leave it empty
    void setPivotFileAsker(std::function<bool(QString *)> asker) { m_pivotFileAsker = std::move(asker); }
    void setPivotSourceAsker(std::function<bool(QString *)> asker) { m_pivotSourceAsker = std::move(asker); }
    void setValueFieldAsker(std::function<bool(QString *, QString *)> asker) { m_valueFieldAsker = std::move(asker); }
    void setCalculatedFieldAsker(std::function<bool(jp::CalculatedFieldChoice *)> asker) { m_calculatedAsker = std::move(asker); }   // test hook: all of Calculated Field
    void setCalculatedItemAsker(std::function<bool(jp::CalculatedItemChoice *)> asker) { m_calculatedItemAsker = std::move(asker); }   // test hook: all of Calculated Item
    void setSolveOrderAsker(std::function<bool(jp::SolveOrderChoice *)> asker) { m_solveOrderAsker = std::move(asker); }   // test hook: all of Solve Order
    void setGroupAsker(std::function<bool(jp::GroupChoice *)> asker) { m_groupAsker = std::move(asker); }   // test hook: all of Group Field
    void setFieldSettingsAsker(std::function<bool(jp::FieldSettings *)> asker) { m_fieldSettingsAsker = std::move(asker); }   // test hook: all of Field Settings
    void setPivotOptionsChoiceAsker(std::function<bool(jp::PivotOptionsChoice *)> asker) { m_pivotOptionsChoiceAsker = std::move(asker); }   // test hook: all of Pivot Table Options
    void setValueSettingsAsker(std::function<bool(jp::ValueFieldSettings *)> asker) { m_valueSettingsAsker = std::move(asker); }   // test hook: all of Value Field Settings
    // The Pivot Table Fields pane (null until the Field List was shown).
    jp::PivotFieldsPane *pivotPane() const { return m_pivotPane; }
    int pivotAtCursor() const { return selectedPivot(); }
    void showFilterPopup(qint64 row, qint64 col);
    // What the filters that ask (Equals…, Between…, Largest or Smallest…, Your Own Condition…) ask the person: given the question, the column's name, whether it holds dates, and the condition it has (or null),
    // the condition chosen. A dialog unless this stands in for it (tests); false gives it up.
    void setFilterAsker(const std::function<bool(jp::FilterAsk, const QString &column, bool dates, const jp::office::sheet::FilterColumn *current, jp::office::sheet::FilterColumn *chosen)> &asker)
    {
        m_filterAsker = asker;
    }

    // ---- saving
    // Saves the workbook where it was read from (the file is made whole in a place of its own, and then put where the old one is), or, with a path, there. The work is done on a thread of its own;
    // `saved` says when it is over. False if it did not begin (nothing to save, or the reason is shown).
    bool save();
    // For tests and tools: the bytes a save would write now, made at once on this thread from the same snapshot a save takes. Nothing is written, and the session is not told it was saved (Undo
    // keeps all its steps), so it can be called after every edit; false, with the reason, when a save could not be made.
    bool snapshotBytesForTest(QByteArray *bytes, QString *why);
    // `asCopy`: the workbook is written to the path (as a workbook, or the .csv, .xls, or .ods copy its ending says) and the window goes on with the original: its name and its unsaved
    // changes stay (see crunchwindow_savecopy.cpp). `copyExported` says when it is over.
    bool saveAs(const QString &path, bool asCopy = false);
    // Save a Copy: asks for a name as Save As does, then writes the copy.
    bool saveCopy();
    // Save as Template: asks for a name and puts a template (.xltx) made from the workbook in My Templates (File > New); the workbook is as it was. `copyExported` says when it is over.
    bool saveAsTemplate();
    // Writes the values of the sheet in view as a .csv file (see crunchwindow_csv.cpp); `csvExported` says when it is over. A path ending in .csv given to save() or saveAs() comes here.
    // `how` gives the choices (for tests and tools); without it they are those the ending of the name and the file the workbook came from say, and the person may change them in the question.
    bool exportCsv(const QString &path, const crunch::CsvWrite *how = nullptr);
    // Writes the workbook as a copy in the older binary form (.xls) or as an OpenDocument spreadsheet (.ods) (see crunchwindow_copy.cpp): the person is told what the file cannot hold, and the
    // workbook open here is not changed or marked saved. `copyExported` says when it is over. A path ending in .xls or .ods given to save() or saveAs() comes here.
    bool exportCopy(const QString &path);
    // Check Compatibility: works out what an .xls file would not hold, as a copy would, and says it; writes nothing.
    jp::CompatHost compatHost();
    void findCopyLosses(bool xls, const jp::CompatDone &done);
    QString cannotCheckNow() const;
    // For tests: how many checks of what a copy would lose were started, whether one is running (at most one is), and a function the check's thread calls first, given the flag that stops it.
    qint64 compatChecksStarted() const { return m_compatStarted; }   // why the workbook can't be checked just now (empty: it can)
    void checkCompatibility(int format = 0);   // File > Info: the shared box (libs/shell/app/compatdialog.h) for .xls, .ods, and .csv
    // Version History (File > Info): named copies of the workbook kept on this computer, one for each time it is asked for (see libs/shell/app/versionstore.h). Each needs a file the workbook was
    // saved as. `saveVersion` takes the workbook as it is now, in the background, and `versionKept` says when it is over; `restoreVersion` keeps what the workbook is now as a version first,
    // then puts the chosen one in the workbook's file and reads it again; `openVersionCopy` opens one in a window of its own, to look at beside this one.
    QVector<jp::write::DocVersion> versions() const;
    bool saveVersion(const QString &name);
    bool restoreVersion(const QString &file);
    bool openVersionCopy(const QString &file);
    void versionHistory();
    bool isModified() const { return m_session && m_session->isModified(); }
    bool isSaving() const { return m_saving; }
    // Automatic recovery: a workbook with changes that are not saved keeps a copy (in the file form the workbook is saved in) at the interval Options > Save sets; the copy goes when the work is
    // saved or the window is closed, and one a crash left is offered at the next start. The copy is made in the background; `recoveryWritten` says when it is on disk.
    void autoRecover();
    int autoRecoverInterval() const { return m_recoverTimer.interval(); }   // ms
    QString recoveryCopy() const { return m_recoveryCopy; }
    bool isRecovering() const { return m_recovering; }
    double lastRecoveryCopyMs() const { return m_recoveryCopyMs; }
    // Gives up the copy being made and waits for its thread (a window going, the program quitting: before the recovery folder is removed).
    void cancelRecovery();
    static void finishRecoveries();
    // For tests: called on the thread that makes the copy, after it has read the file and before it writes.
    // (it is given the workbook object the thread is about to write the file from)
    void setRecoveryHook(const std::function<void(const void *)> &hook) { m_recoveryHook = hook; }
    const void *liveBookForTest() const { return m_loaded ? m_loaded->book.get() : nullptr; }
    void offerRecovery(bool askIfNone = false);
    // Opens a recovered copy as unsaved work, in this window while it has no workbook of its own, else in a new one; false, with the reason, if it can't be read at all.
    CrunchWindow *openRecovered(const jp::recovery::Recovered &r, QString *error = nullptr);
    // What the person is asked when the window is closed with changes that are not saved: Save, Don't Save, or Cancel (a message box, unless this stands in for it: tests).
    enum class Answer { Save, Discard, Cancel };
    void setAsker(const std::function<Answer(const QString &title, const QString &text)> &asker) { m_asker = asker; }
    // What is asked when the file to be saved over was changed by another program since it was read: save a copy instead (Save As), write over it, or give the save up. The name is the
    // file's. A message box with the three, unless this stands in for it (tests).
    enum class ChangedAnswer { SaveCopy, Overwrite, Cancel };
    // The answer to the question before a save that would leave something out of the file: go on and save what the file can hold, save the workbook as .xlsx instead, or give it up.
    enum class LossAnswer { Continue, SaveXlsx, Cancel };
    // What Fill > Series asks for: the way the series goes, its kind, the unit of a date series, the step, and where to stop; a message dialog unless this stands in for it (tests).
    struct SeriesRequest {
        bool inRows = false;
        crunch::EditSession::FillOptions options;
    };
    void setSeriesAsker(const std::function<bool(SeriesRequest *)> &asker) { m_seriesAsker = asker; }
    // What Insert and Delete ask when cells are selected (not whole rows or columns): how the cells after the block move, or that the whole rows or columns go. A dialog unless this stands in
    // for it (tests); false gives it up.
    struct ShiftRequest {
        bool inserting = true;
        enum class Way { Right, Down, Left, Up, Rows, Columns } way = Way::Down;
        bool cellsOnly = false;   // only the two ways of cells (Insert Cut Cells: whole rows and columns are not a choice)
    };
    void setShiftAsker(const std::function<bool(ShiftRequest *)> &asker) { m_shiftAsker = asker; }
    // What Column Width and Row Height ask for: the size (the width a person is shown, in characters of the default font's widest digit; the height in points), with the one it has now. A dialog
    // unless this stands in for it (tests); false gives it up.
    struct SizeRequest {
        bool column = true;
        double value = 0;
        bool standard = false;   // the sheet's default (Default Width, Default Row Height), not the size of the selected columns or rows
    };
    void setSizeAsker(const std::function<bool(SizeRequest *)> &asker) { m_sizeAsker = asker; }
    // What Move or Copy asks: which sheets (their places), before which sheet (its place; -1: at the end), and whether to make copies. A dialog unless this stands in for it (tests); false
    // gives it up.
    struct MoveCopyRequest {
        QVector<int> sheets;
        int before = -1;
        bool copy = false;
        bool toNew = false;              // the sheets are for a new workbook (made for them)
        bool toOther = false;            // the sheets are for another workbook (set with `toBook`; stays set when that workbook is closed before the copy)
        QPointer<CrunchWindow> toBook;   // another open workbook to put the sheets in (null: this one; a workbook closed meanwhile is null too)
    };
    bool readyToQuit() override;
    void setOutlineReplaceAsker(const std::function<bool()> &asker) { m_outlineReplaceAsker = asker; }
    // Outline Settings: a test answers here (the places now, which the answer changes; false: cancelled).
    void setOutlineSettingsAsker(const std::function<bool(bool *summaryBelow, bool *summaryRight)> &asker) { m_outlineSettingsAsker = asker; }
    // The same box's other answers: whether the outline's summary lines take the level styles by themselves (the setting now, which the answer changes), and whether Apply Styles was pressed.
    void setOutlineStylesAsker(const std::function<void(bool *automaticStyles, bool *applyNow)> &asker) { m_outlineStylesAsker = asker; }
    // Merge Styles with styles of the same name that look different: whether to replace them (a test answers here; `count` is how many).
    void setStyleMergeAsker(const std::function<bool(int count)> &asker) { m_styleMergeAsker = asker; }
    void setWindowPicker(const std::function<int(const QStringList &)> &picker) { m_windowPicker = picker; }
    void copySheetsToWorkbook(const MoveCopyRequest &request);
    // Puts the sheets taken from this workbook into `target` as one step of Undo there (all or none; the first `blank` sheets of a new workbook are then taken out), and for a move takes them out of this
    // one as one step here. Tells what was left behind.
    // (`carried`: the objects over the cells of each sheet taken, in the same order, put in with it)
    bool putSheetsInto(CrunchWindow *target, const QVector<int> &sheets, std::vector<crunch::EditSession::SheetExport> taken, std::vector<std::shared_ptr<crunch::SheetCarry>> carried, bool move, int blank);
    bool takeSheetsToMove(const QVector<int> &sheets, bool move, CrunchWindow *target, std::vector<crunch::EditSession::SheetExport> *taken, std::vector<std::shared_ptr<crunch::SheetCarry>> *carried);
    // How many sheets have had their objects looked at for a copy to another workbook (what the box says is left behind is worked out once, not at each choice).
    int carriesMade() const { return m_carriesMade; }
    void setMoveCopyAsker(const std::function<bool(MoveCopyRequest *)> &asker) { m_moveCopyAsker = asker; }
    // The sheets the tabs have picked (their places in the workbook), the one with the cursor among them.
    QVector<int> selectedSheets() const;
    // Gives a sheet a new name (what the tab's name line does when it is finished): the formulas that name it follow. The reason is shown if the name is refused.
    bool renameSheetTo(int sheet, const QString &name);
    // What is asked when a value does not fit the rule of validation of its cell and the rule is a warning or only tells: the rule's title, its message, and its style (Validation::Style, 1
    // warning, 2 information); true goes on. A message box unless this stands in for it (tests). A rule that stops is only told (through the notifier).
    // For tests: what asks whether to go on with a step that Undo cannot hold (its text), standing in for the question.
    void setBigStepAsker(const std::function<bool(const QString &text)> &asker) { m_bigStepAsker = asker; }
    void setRuleAsker(const std::function<bool(const QString &title, const QString &text, int style)> &asker) { m_ruleAsker = asker; }
    // And Paste Special: how to paste. A dialog unless this stands in for it (tests); false gives it up.
    void setPasteAsker(const std::function<bool(crunch::EditSession::PasteOptions *)> &asker) { m_pasteOptionsAsker = asker; }
    void setChangedAsker(const std::function<ChangedAnswer(const QString &name)> &asker) { m_changedAsker = asker; }
    // The question before a save to a kind of file that cannot hold something in the workbook (`text` names what it will leave out). Tests answer it; without one a box asks.
    void setLossAsker(const std::function<LossAnswer(const QString &title, const QString &text)> &asker) { m_lossAsker = asker; }
    // What Format Cells asks: given the format of the cell with the cursor, what the person changed (a dialog unless this stands in for it: tests); false gives it up.
    void setFormatAsker(const std::function<bool(const FormatCellsDialog::Input &, FormatCellsDialog::Result *)> &asker) { m_formatAsker = asker; }
    // What is asked before a step that throws something away (merging cells that hold values): the title and the sentence; true goes on. A message box unless this stands in for it (tests).
    // How many bars of the cell menu have been made (one for the window, however many times the menu was opened: for the tests).
    int miniCellBarsBuilt() const { return m_miniCellsBuilt; }
    void setConfirmAsker(const std::function<bool(const QString &title, const QString &text)> &asker) { m_confirmAsker = asker; }
    // Copy Formatting: whether it is waiting for cells to paint, and whether it stays on after painting (a double click).
    // How many times the buttons of formatting were made to show a cell's format (they are not, for a cell that has the format they already show).
    int formatStateRuns() const { return m_formatStateRuns; }
    bool formatPainterActive() const { return m_painter.mode != PainterMode::Off; }
    bool formatPainterLocked() const { return m_painter.mode == PainterMode::Locked; }
    // The format the dialog starts from (the cell with the cursor), and the dialog's changes made.
    FormatCellsDialog::Input formatInput() const;
    FormatView viewOfFormat(const jp::office::sheet::CellFormat &format) const;
    void modifyCellStyleCommand();
    void mergeStylesCommand();
    bool applyFormatResult(const FormatCellsDialog::Result &result);
    // Where Save As writes: asked of a file dialog, unless this stands in for it (tests): the name it starts with, and the filter; an empty path gives it up.
    void setSavePicker(const std::function<QString(const QString &start, const QString &filter)> &picker) { m_savePicker = picker; }
    // The kind of file the stand-in for the file dialog says was picked (what the dialog gives as its selected filter).
    void setPickedFilter(const QString &filter) { m_pickedFilter = filter; }
    // What a short message to the person is shown with: a message box, unless this stands in for it (tests): the title and the sentence.
    void setNotifier(const std::function<void(const QString &title, const QString &text)> &notifier) { m_notifier = notifier; }
    // Review > Translate opens the web page of the translation service through this (the browser's own when none is set); a test sets its own.
    void setUrlOpener(const std::function<bool(const QUrl &)> &opener) { m_urlOpener = opener; }

    // ---- the sheets
    // The sheets shown as tabs, by their place in the workbook (hidden ones are not here), and the one in view.
    QVector<int> shownSheets() const { return m_tabSheets; }
    int activeSheet() const { return m_sheet; }
    void setActiveSheet(int sheetIndex);
    // The calculation, once the workbook is read whole: it is the worker's (which works the formulas out on its own thread, and tells the window what it has), so it is only to be
    // looked at when the calculation is not going (a test, after calculationFinished).
    const jp::office::sheet::Calculation *calculation() const { return m_haveCalc && m_loaded ? m_loaded->calc.get() : nullptr; }
    // What the calculation has worked out so far, as the grid reads it.
    const jp::grid::ValueStore &values() const { return m_values; }
    // The longest time (the thread's own, in microseconds) the window has spent in taking one batch of values from the calculation: what the calculation costs the window's thread.
    qint64 longestBatchMicros() const { return m_longestBatchMicros; }
    qint64 batchesTaken() const { return m_batches; }
    // The worker thread's own processor time since it began, as the last batch said (microseconds).
    qint64 workerCpuMicros() const { return m_workerCpuMicros; }
    // The most values one batch had (what taking a batch costs the window is in proportion to it, whatever the machine's speed).
    qint64 longestBatchItems() const { return m_longestBatchItems; }
    // For tests: slows the worker, or with a negative number holds it (see WorkbookLoader::setPace).
    void setWorkerPace(int micros) { m_loader.setPace(micros); }
    // For tests: slows the calculation only (see WorkbookLoader::setCalcPace).
    void setCalcPace(int micros) { m_loader.setCalcPace(micros); }
    const crunch::LoadedBook *loaded() const { return m_loaded.get(); }
    // The colors the pickers offer: the workbook's theme (and how its tints are made).
    ColorScheme themeColors() const { return workbookColors(); }
    // The workbook as read so far, held by whoever keeps it (a test, after the window is gone).
    std::shared_ptr<crunch::LoadedBook> loadedBook() const { return m_loaded; }

    // ---- how the sheets print (crunchwindow_page.cpp)
    // What the Page Setup dialog is given and gives back: a dialog unless this stands in for it (tests); false gives it up.
    // For tests: stands in for the file picker of the Picture button of the Header and Footer tab.
    void setPictureAsker(const std::function<QString()> &asker) { m_pictureAsker = asker; }
    void setPageSetupAsker(const std::function<bool(PageSetupRequest *)> &asker) { m_pageSetupAsker = asker; }
    // Opens Page Setup on a tab (0 Page, 1 Margins, 2 Header and Footer, 3 Sheet); the change is one step of Undo.
    void pageSetupDialog(int tab = 0);
    // The Page Number gallery: the designs a printed header or footer can show (text only), as the menu lists them; one put in as the left, center, or right part of the header or footer being
    // edited (the pages in general, the even pages, or the first page), or at the caret of the part being typed in; and Remove Page Numbers, which takes the codes of the page number and
    // count out of the sheet's headers and footers. Each is one step of Undo. False when the design could not be put in.
    QVector<GalleryItem> pageNumberItems() const;
    bool insertPageNumberDesign(const QString &id);
    // What asks what to do with the words a part already has when a design goes in it (tests stand in for the box): 1 replaces them, 2 keeps them and puts the number after them, 0 cancels.
    void setPageNumberAsker(const std::function<int()> &asker) { m_pageNumberAsker = asker; }
    int removePageNumbers();

    // ---- printing (crunchwindow_print.cpp)
    // A job for what the options say, of the workbook as it is now: the sheet in view is the active sheet, and the selection the grid's if the options name none. Null, with the reason in
    // `why`, when there is nothing to print or the workbook is not open whole.
    // The sizes this window gave columns and rows (read-only workbook), for a print job to cut and draw by.
    std::map<int, crunch::PrintViewSizes> printViewSizes() const;
    std::unique_ptr<crunch::PrintJob> makePrintJob(crunch::PrintJobOptions options, QString *why = nullptr);
    // Puts the job's pages (all, or those of the range text) in a PDF file; the work is done here, with the wait cursor. False, with the reason, if it could not be done.
    bool exportPdfTo(const QString &path, crunch::PrintJobOptions options, const QString &pageRange = QString(), QString *why = nullptr, bool *cancelled = nullptr,
                     const PdfProtection *protect = nullptr);
    // For tests: stands in for the progress bar of an export or a print (it is given the pages done and the total, and says false to cancel).
    void setProgressHook(const std::function<bool(int, int)> &hook) { m_progressHook = hook; }
    // File > Export: asks for a name and puts the sheet in view (or every sheet that is shown) in a PDF file. True when the file is made; false, with the reason shown, if it is not or the
    // person gives it up.
    // `protect`: a password to open the PDF with (PDF/A is then not made: that standard forbids one); the caller wipes it. `tags`: the PDF is tagged for screen readers.
    bool exportPdf(bool wholeWorkbook, bool archival = false, const PdfProtection &protect = PdfProtection(), bool tags = false);
    // Opens a PDF just saved in the system's viewer when "Open the PDF after saving" is on.
    void openPdfIfAsked(const QString &path);
    // Email: makes a message as a .eml file (asking where to put it) with the workbook, or the workbook as a PDF; the person opens it in an email program. Nothing is sent.
    enum class EmailWhat { Workbook, Pdf };
    // `protect`: a password for the PDF of the Pdf form (the workbook as a file keeps the password the workbook has)
    bool exportEmail(EmailWhat what, const PdfProtection &protect = PdfProtection());
    // Asks which of the two, then makes the message as exportEmail does.
    // `fromPage`: the password chosen on the Export page, offered in the box
    bool exportEmailAsk(const PdfProtection &fromPage = PdfProtection());
    // What the Make an Email box says about macros when the workbook goes as a file: that it keeps them and what the attachment is named; empty when it has none.
    QString emailMacrosNote() const;
    // Pack and Go (File > Export): the workbook saved in a ZIP or a folder with the fonts it uses and the files it links to, their links moved inside (libs/shell/app/packandgo.h). packAndGo asks where
    // and shows what was packed; packAndGoTo makes the package at `destination` (a test calls it).
    bool packAndGo(bool toFolder);
    PackReport packAndGoTo(const QString &destination, PackMode mode, const PackAsk &ask = PackAsk(), const PackLimits &limits = PackLimits());
    // Prints what the choices say, to the printer or into a PDF file the person names (what asks for the name is the Save As picker). True when it was done; false, with the reason shown.
    bool printWith(const crunch::PrintChoices &choices);
    // What the Print screen has chosen (kept while the window is, so the screen comes back as it was left).
    crunch::PrintChoices &printChoices() { return *m_printChoices; }
    // A margin or a column dragged (or moved by a key) on the Print screen's preview: the margins of a sheet, or the width in characters of one of its columns, as one step of Undo. False, with the
    // reason shown, when the step is refused (a protected sheet, say).
    bool changeMarginsFromPreview(int sheet, const jp::office::sheet::PageMargins &margins);
    bool changeColumnWidthFromPreview(int sheet, quint32 column, double chars);
    // The printer the Print screen's dialog sets up and the pages go to (made when first asked for).
    QPrinter &printer();
    // For tests: given the printer before the pages are sent (to give it a file, say).
    void setPrinterPreparer(const std::function<void(QPrinter &)> &preparer) { m_printerPreparer = preparer; }
    // The lines on the sheet in view where its pages begin follow the sheet as it is now (View > Page Breaks turns them off). They are worked out when the Print screen is shown or something
    // is printed, and kept up to date until the window is closed.
    std::function<bool(int, int)> progressFunction(const QString &title, const QString &text);
    void armPageBreaks();
    void updatePageBreaks();
    void chooseBackground();
    qint64 picturesOfOtherSheets() const;
    void dataFormCommand();
    // Get Data from a file (crunchwindow_getdata.cpp): the dialog, the load, and Refresh and Refresh All of the tables it made.
    void createGetDataActions();
    void getDataCommand();
    void refreshDataCommand(bool all);
    void refreshQueries(const QVector<int> &tables, bool all, QWidget *progressParent);
    void connectionsCommand();
    void editQueryCommand(int table, QWidget *parent);
    // Loads the source of `req` as a table (the work after the dialog); false when nothing was changed.
    bool loadGetData(const GetDataRequest &req);
    void showBackground();   // the picture behind the cells of the sheet in view, from its page setup
    // How the sheet in view is shown: 0 the cells as they are, 1 the sheet cut into the pages it prints on (the printed cells light and the rest shaded, the pages numbered, the lines
    // where they begin and the edges of the printed cells dragged), 2 the pages themselves. What the person chose for each sheet is kept with the workbook and saved.
    void setViewKind(int kind);
    int viewKind() const { return m_viewKind; }
    // Where the selection goes after Enter finishes an entry (Shift+Enter goes the other way); kept in the person's settings.
    using EnterMove = crunch::SheetController::EnterMove;
    EnterMove enterMove() const { return m_enterMove; }
    void setEnterMove(EnterMove move);
    // AutoComplete (Options > Editing): the rest of an entry above or below in the column is offered, selected, while a text is typed; on by default, kept in the person's settings.
    bool autoComplete() const { return m_autoComplete; }
    // Options > Proofing > Check spelling as you type: kept, and an open cell editor follows at once.
    void setSpellAsYouType(bool on);
    void setAutoComplete(bool on);
    // The fill handle and the drag of cells (Options > Editing); on by default, kept in the person's settings.
    void setDragEditing(bool on);
    // Options > Editing and Display and Privacy: whether a cell is edited in the cell (else in the formula bar), the color of the gridlines, the zoom a new workbook starts at, whether
    // personal information is taken out of the properties when the workbook is saved, and the standard width of the columns of the sheet in view (in the units a person is shown).
    bool editInCell() const { return m_editInCell; }
    void setEditInCell(bool on);
    bool editingInFormulaBar() const { return m_edit.active && m_point.line == m_formulaBar; }
    QColor gridlineColor() const { return m_view->gridlineColor(); }
    void setGridlineColor(const QColor &color);
    // Also in Display: whether the sheet tabs and the scroll bars are shown, and how notes are shown (0: a mark on the cell, and the note when the pointer rests on it; 1: the mark only; 2: neither).
    // They are kept for the person, not in the workbook.
    bool sheetTabsShown() const;
    QStringList cellFacts(qint64 row, qint64 col) const;
    void setSheetTabsShown(bool on);
    bool scrollBarsShown() const;
    void setScrollBarsShown(bool on);
    int noteDisplay() const;
    void setNoteDisplay(int how);
    bool noteHoverPending() const { return m_hoverTimer.isActive(); }
    int defaultZoom() const;
    void setDefaultZoom(int percent);
    bool removePersonalOnSave() const;
    void setRemovePersonalOnSave(bool on);
    void setStandardColumnWidth(double shown);
    // Whether cells that hold zero show it, on the sheet in view (Options > Display); kept with the sheet in the file.
    bool showZeros() const { return m_view->showZeros(); }
    void setShowZeros(bool on);
    // Review > Thesaurus: the first word of the text in the active cell is looked up in the word list, and the word chosen goes in its place. `thesaurusWordAt` is that word (empty for
    // none); `replaceWordInCell` puts `chosen` where `word` is in the cell's text (a capital first letter stays one).
    void thesaurus();
    // Review > Spelling (F7): the Spelling dialog over the text cells of the sheet, or of the cells selected when there is more than one.
    void spelling();
    // New texts for cells (what Spelling changes), one step of Undo named `stepText`. False, with the reason told, if one can't be put in.
    struct CellText {
        int sheet;
        quint32 row, col;
        QString text;
    };
    bool replaceCellTexts(const std::vector<CellText> &changes, const QString &stepText);
    // Shows the cell (the sheet is made the one in view; a single cell is selected, a selection of cells is kept).
    void showCell(int sheet, quint32 row, quint32 col);
    QString thesaurusWordAt(int sheet, quint32 row, quint32 col) const;
    bool replaceWordInCell(int sheet, quint32 row, quint32 col, const QString &word, const QString &chosen);
    // Automatic decimal places (Options > Editing): 0 is off; with 2, typing 1234 enters 12.34; kept in the person's settings.
    int fixedDecimals() const { return m_fixedDecimals; }
    void setFixedDecimals(int places);
    // The custom lists of Fill (Options > Custom Lists), one list to a line, its items between commas: kept in the settings and given to the edit session.
    // The menu that chooses which numbers of the selection the status bar shows; the caller owns it.
    QMenu *statsChoiceMenu();
    QStringList customListLines() const;
    void setCustomListLines(const QStringList &lines);
    void applyCustomListLines();
    QStringList customListLinesRead() const;   // the lines as the lists read from the settings are written (spaces trimmed)
    // For tests: a line where a page begins is dragged from a row (column) to another, as the mouse would ask.
    void moveBreakForTest(bool column, qint64 from, qint64 to) { breakLineMoved(column, from, to); }
    // For tests and the window: the view of the pages, and the strip of text being typed in a header or footer.
    grid::PageLayoutView *pageView() const { return m_pageView; }
    QPlainTextEdit *zoneEditor() const { return m_zoneEditor; }
    // The pages of the sheet in the Page Layout view have been laid out (a job is held for drawing them).
    bool pageLayoutReady() const { return bool(m_layoutPages); }
    crunch::PrintJob *layoutJobForTest() const { return m_layoutJob.get(); }
    // The lines are worked out in slices of counted work, a turn of the event loop each; an edit, or a workbook opened over this one, drops what was begun.
    void schedulePageBreaks();
    void cancelPageBreaks();
    void stepPageBreaks();
    // For tests: how the last lines were worked out, in how many slices and the most work (grid/axis.h) any one did.
    struct PageBreakWork {
        int slices = 0;
        qint64 most = 0;
    };
    PageBreakWork pageBreakWork() const { return m_breakStats; }
    bool pageBreaksUnderWay() const { return bool(m_breakJob); }
    // For tests: the window has work of its own still to do (the worker is not idle, the page lines, the scan for inconsistent formulas, or the row heights are under way or waiting for their timer).
    bool busyForTest() const
    {
        return (m_loaded && !m_loaded->calcIdle.load()) || m_breakJob || m_breaksTimer.isActive() || m_breaksStepTimer.isActive() || m_patternScan || (m_patternTimer && m_patternTimer->isActive()) || m_autoTimer.isActive();
    }
    // For tests: the ranges of ignored errors that formulaProblems has looked at, over all calls (each problem is asked of an index, which looks at a few).
    static qint64 ignoredRangesLookedAtForTest();
    void stepPageBreaksNow() { stepPageBreaks(); }
    static qint64 pageBreakSliceWork();
    // The lines for a sheet's pages: a row's line for each page that begins a band of rows, and a column's likewise (a break set by hand is marked, unless the sheet is fitted to pages).
    static void pageBreakLines(const jp::grid::SheetPrint &print, const jp::office::sheet::PageSetup &setup, std::vector<jp::grid::GridView::PageBreakLine> *rows,
                               std::vector<jp::grid::GridView::PageBreakLine> *cols);

    // ---- the File screen, Help
    void showFileScreen(const QString &page = QString());
    FileScreen *fileScreen() const override;
    void showFileScreenPage(const QString &page) override { showFileScreen(page); }
    QStringList optionsPageTitles() const override;
    void hideFileScreen();
    void showHelp(const QString &topic = QString());
    HelpView *helpView() const { return m_help; }
    QString statusText() const;
    // The words of the status line at the left (loading, calculating, ready) for a test to read.
    QLabel *statusLabel() const { return m_status; }
    QLineEdit *nameBox() const { return m_nameBox; }
    QLineEdit *formulaBar() const { return m_formulaBar; }
    crunch::SheetTabBar *sheetTabs() const { return m_tabs; }

Q_SIGNALS:
    // The workbook was saved (to the path), or could not be.
    void saved(const QString &path, bool ok);
    // The values of the sheet in view were written in a .csv file, or could not be.
    void csvExported(const QString &path, bool ok);
    // A copy of the workbook was written as an .xls or .ods file, or could not be.
    void copyExported(const QString &path, bool ok);
    void versionKept(bool ok);
    // An automatic recovery copy was written (ok), or could not be.
    void recoveryWritten(bool ok);
    // The first rows are on the screen.
    void firstScreenShown();
    // The workbook is read whole (or could not be opened).
    void loadFinished(bool ok);
    // Every formula has its value.
    void calculationFinished();
    // A sort is over: it was made (true), or it was refused, given up, or could not be made.
    void sortFinished(bool made);
    // A filter was put in (true), or was refused, given up, or could not be.
    void filterFinished(bool made);
    // The window was asked to open a file it has open (or another window was), and has been brought to the front.
    void broughtForward();

protected:
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    // The text Review > Translate sends: the selected words of the entry being typed, else the whole entry, else the text of the selected cells (row by row, a line for each row).
    QString textToTranslate() const;
    // Review > Read Aloud (the selected cells row by row, or from the cell to the end of the sheet), and the fonts the cells use that this computer lacks (the bar after a workbook opens).
    jp::ReadAloudHost readAloudHost();
    // Replace in Document of the missing-fonts dialog: how many cells changed, -1 when nothing was changed (the reason is told).
    int replaceMissingFont(const QString &from, const QString &to);
    QAction *mk(const QString &id, const QString &text, const QString &iconName, const QKeySequence &key, const std::function<void()> &fn, bool checkable = false, bool enabled = true);
    // A command the hosted grid has too: its text, icon, shortcut, and checkable state are those of the shared table (libs/shell/sheetedit/sheetcommands.h).
    QAction *mkShared(const char *id, const std::function<void()> &fn, bool enabled = true);
    void createActions();
    void buildRibbon();
    void ribbonParts(RibbonParts &parts);
    void buildCentral();
    void buildStatusBar();
    void updateTitle();
    void updateBars();
    void showBlank();
    void dropWorkbook();
    void removeRepairFile(bool stopRead);
    bool sheetHasTab(int sheetIndex) const;
    QString hiddenSheetText();
    static QString nextUntitledName();
    void showSheet(int sheetIndex, bool keepView);
    void afterSheetShown(int sheetIndex, bool inPlace);
    void rememberView();
    void fillTabs();
    void onFirstScreen();
    void onProgress(int sheet, qint64 cells);
    void onFinished(bool ok, const QString &message);
    void onCalcBatch(const std::shared_ptr<crunch::CalcBatch> &batch);
    bool stopCalculation();   // true if a save that was waiting for the calculation was cancelled
    // the commands on a block of cells (crunchwindow_ops.cpp)
    void createOpsActions();
    QStringList m_opsActions;   // the commands that work when a workbook is open and nothing is being saved
    void autoSum(const QString &function);
    void fillSelection(crunch::EditSession::FillDirection direction);
public:
    // The small button that offers how the cells were filled after the fill handle was dragged (visible while the offer stands), and Fill > Across Worksheets for the sheets given.
    QToolButton *fillOptionsButton() const { return m_fillOptions; }
    bool fillAcrossSheets(const std::vector<int> &targets, crunch::EditSession::FillWhat what);
private:
    // The fill the handle made last, which the button's choices do again another way.
    struct LastFill {
        bool valid = false;
        int sheet = 0, index = 0;   // the sheet, and the place in the undo stack once the fill was made
        jp::office::sheet::CellRange from;
        crunch::EditSession::FillDirection direction = crunch::EditSession::FillDirection::Down;
        quint32 count = 0;
        crunch::EditSession::FillKind kind = crunch::EditSession::FillKind::Auto;
        bool dates = false, single = false;
        jp::grid::GridRange extent;
    };
    LastFill m_lastFill;
    bool m_fillRedoing = false;
    void offerFillOptions();
    void hideFillOptions();
    void refill(const QString &id);
    void fillStackChanged();
    void justifySelection();
    void flashFillSelection();
    void fillAcrossDialog();
    // the outline of the rows and columns (crunchwindow_outline.cpp)
    void createOutlineActions();
    QWidget *buildOutlineGutters(QWidget *parent);
    void refreshOutline(bool force = false);
    std::tuple<const void *, int, qint64> m_outlineSeen{nullptr, -1, -1};
    void outlineGroupClicked(bool columns, const crunch::Outline::Group &group);
    void outlineLevelClicked(bool columns, int level);
    void groupSelected(bool columns, bool group);
    void autoOutlineSheet(bool make);
    void outlineSettings();
    void showHideDetail(bool show);
    void chooseFindFormat(bool fromCell);
    bool askReplaceOutline();
    void applySnapChoices(bool save, const QString &changed);
    OutlineGutter *m_rowGutter = nullptr, *m_columnGutter = nullptr;
public:
    OutlineGutter *rowGutter() const { return m_rowGutter; }
    OutlineGutter *columnGutter() const { return m_columnGutter; }
private:
    void fillHandleDoubleClicked(const grid::GridRange &source);
    void moveDragged(const grid::GridRange &source, const grid::GridRange &target, bool copy);
    void moveInsertDragged(const grid::GridRange &source, const grid::GridRange &target);
    // A block let go with Alt over another sheet's tab: moved there to the same cells (copied with Ctrl). False when the pointer is not over such a tab.
    bool dropOnSheetTab(const grid::GridRange &source, bool copy, const QPoint &globalPos);
    void fillDragged(const jp::grid::GridRange &source, const jp::grid::GridRange &extent, bool ctrl);
    void fillSeriesDialog();
    // inserting and deleting rows, columns, and cells (crunchwindow_cells.cpp)
    void createCellsActions();
    void insertCommand();
    void deleteCommand();
    void insertLines(bool rows);
    void deleteLines(bool rows);
    void insertOrDeleteCells(bool inserting);
    bool askShift(ShiftRequest *request);
    void onCellsMoved(const jp::office::sheet::StructEdit &edit);
    void showContextMenu(const QPoint &globalPos);
    jp::office::sheet::CellRange selectedRange() const;
    std::function<bool(ShiftRequest *)> m_shiftAsker;
    std::function<bool(SizeRequest *)> m_sizeAsker;
    std::function<bool(const QString &, const QString &, int)> m_ruleAsker;
    std::function<bool(const QString &)> m_bigStepAsker;
    std::function<bool(bool *, bool *)> m_outlineSettingsAsker;
    std::function<void(bool *, bool *)> m_outlineStylesAsker;
    std::function<bool()> m_outlineReplaceAsker;   // test hook: Auto Outline on a sheet that has an outline (true: replace it)
    // Does an edit that moves cells with the window saying it is working (the wait cursor, and the status), and, if the step is too big for Undo to hold, asks first.
    crunch::EditSession::Outcome doStructural(const std::function<crunch::EditSession::Outcome()> &edit);
    bool askAboutRule(const crunch::EditSession::Outcome &outcome);
    // the list a rule offers on the cell with the cursor (crunchwindow_cells.cpp)
    void updateDropDown();
    void updateInputMessage();
    QPointer<QWidget> m_inputMessage;
    void showChoices();
    void insertNow(bool time);
    crunch::CsvWrite csvWriteFor(const QString &path) const;
    // what Paste Special asks for: the options (a dialog unless this stands in for it: tests); false gives it up
    std::function<bool(crunch::EditSession::PasteOptions *)> m_pasteOptionsAsker;
    bool m_clipEdited = false;             // something was changed since the cells in m_clip were copied (Insert puts them in by its keys only before that)
    crunch::ClipData m_clip, m_pendingClip;   // the last copy or cut made here that the clipboard still holds, and the one being made
    jp::grid::GridRange m_pendingBorder{-1, -1, -1, -1};
    QString m_pendingHtml;
    bool m_settingClipboard = false;
    // the width of columns and the height of rows
    void onSizesChanged(int sheet);
    void resizeDragged(bool column, qint64 index, int size);
    void fitDragged(bool column, qint64 index);
    void setSizeDialog(bool column);
    void defaultSizeDialog(bool column);
    void fitSelection(bool column);
    void hideSelection(bool column, bool hide);
    void widenForEntry(int sheet, quint32 row, quint32 col);
    // the columns (rows) a command on sizes is for: those of the selection
    void selectedLines(bool column, quint32 *first, quint32 *last) const;
    // editing
    void createEditing();
    void beginEdit(const QString &initial, CellEditor::Mode mode, bool fromBar);
    void placeEditor();
    void finishEdit(CellEditor::Way way);
    void linkEntry(const QString &text);
    void onCellsChanged(int sheet, const std::vector<jp::grid::ValueStore::Item> &cells);
    void clearSelection();
    // Several ranges are selected (Ctrl with a click or a drag): a command that works on one range only says so, and does nothing. True when it did.
    bool refuseSeveralRanges(const QString &what);
    void undoRedo(bool redo);
    void updateEditActions();
    bool editingAllowed();
    // saving
    bool startSave(const QString &path);
    bool startCopy(const QString &path);
    // The sizes a read-only window gave columns and rows (see GridView::setViewSizes) put in the workbook as one step of Undo; the step's place before it was made (-1: there were none).
    int carryViewSizes(bool keep = false);
    QString m_copyAsKind;   // the kind a copy being made is saved as, when it is not the kind of the ending alone (a template made from a workbook with macros)
    void onWorkbookCopyMade(bool ok, const QString &message, const QString &path);
    void onSaved(bool ok, const QString &message, const QString &path, const QByteArray &bytes, const std::shared_ptr<crunch::EditSession::Snapshot> &snapshot);
    bool askAboutChanges();
    QString saveKind() const;
    // The kind a copy given a name of its own (an attachment, a packed file, a version) is written as: the kind of the workbook when that holds macros, which the copy keeps, an .xlsm for a
    // workbook of the older binary form that has a macro project, else an .xlsx.
    QString copyKind() const;
    QString copyTargetKind() const;
    // The endings the workbook may be saved as: those of its kind, and .xlsm for a workbook read from the older binary form that has a macro project (kept as it was, never run).
    QStringList savedAsKinds() const;
    // The name from the file dialog (or what stands in for it), with the ending the kind of file picked in it asks for.
    QString askForSavePath(const QString &caption, const QString &start, const QString &filter);
    // Whether `path` is the file this workbook was read from, if that was a file of another form (.xls, .ods, .csv, ...): that file is never written, for the whole session.
    bool isTheOriginal(const QString &path) const;
    // Whether the workbook has no file of its own form to be saved over yet: it was read from the older binary form, and no .xlsx has been written from it.
    bool savesAsANewFile() const;
    void setStatus(const QString &text);
    void goToName();
    // Find and Replace, Go To (crunchwindow_find.cpp)
    enum class SearchFor { Next, All, ReplaceAll };
    void createFindActions();
    void showFindDialog(bool replace);
    void startSearch(SearchFor what);
    void stepSearch();
    void finishSearch();
    void cancelSearch();
    void replaceCurrent();
    void goToFound(int sheet, quint32 row, quint32 col);
    void goToDialog();
    void goToSpecialDialog();
    jp::crunch::FindOptions searchOptions(bool forReplace) const;
    QPointer<FindDialog> m_findDialog;
    std::unique_ptr<jp::crunch::FindRun> m_findRun;
    QTimer m_findTimer;
    SearchFor m_searchFor = SearchFor::Next;
    qint64 m_searchChanges = 0;
    int m_searchSteps = 0;
    void stepReplace();
    void cancelReplace();
    void finishReplace(bool done);
    std::shared_ptr<jp::crunch::EditSession::ReplacePlan> m_replacePlan;
    QTimer m_replaceTimer;
    SliceTuner m_searchTuner, m_replaceTuner, m_listTuner, m_filterTuner, m_sortTuner, m_applyTuner;
    // a big change put in a slice at a time (crunchwindow_find.cpp): 1 a sort, 2 a replace
    void runApply(int what, const std::function<jp::crunch::EditSession::Outcome(qint64)> &step, const std::function<void(const jp::crunch::EditSession::Outcome &)> &done);
    void stepApply();
    int m_applying = 0;
    std::function<jp::crunch::EditSession::Outcome(qint64)> m_applyStep;
    std::function<void(const jp::crunch::EditSession::Outcome &)> m_applyDone;
    QTimer m_applyTimer;
    bool m_sortSmall = true;
    bool m_settingMarks = false;
    // Pick a Function (crunchwindow_function.cpp)
    void createNameActions();
    void createCalcActions();
    void createAuditActions();
    void createFormulaHelper();
    // The names in formulas are typed and shown in the display language, unless Options > Formulas says to use the English ones.
    QString formulaLanguage() const { return m_session ? m_session->formulaLanguage() : QString(); }
    void applyFormulaLanguage();
    const crunch::CompletionIndex &completionIndex();
    QString completionDetail(const crunch::Completion &c) const;
    bool insertTextInFormula(const QString &text, bool asFunction);
    bool insertSymbolInCell(const QString &ch, const QString &font = QString());
    // The command that inserts a symbol (in a font, or the cell's own when empty), made when it is first given a key or when the window starts for the symbols that have one.
    static QString symbolKeyId(const QString &ch, const QString &font);
    QAction *symbolKeyAction(const QString &ch, const QString &font);
    bool assignSymbolKey(const QString &ch, const QString &font, const QKeySequence &key, QString *problem);
    void followCalcBatch(const crunch::CalcBatch &batch);
    void updateCalcStatus();
    void sendCalcSettings();
    void setPrecisionAsShown(bool on);
    void announceCircles();
    void refreshCheckMarks();
    struct TraceArrow {
        int fromSheet = 0;
        jp::office::sheet::CellRange from;
        int toSheet = 0;
        quint32 toRow = 0, toCol = 0;
    };
    std::vector<TraceArrow> m_trace;
    struct TraceRoot {
        bool set = false;
        int sheet = 0;
        quint32 row = 0, col = 0;
    } m_traceRoot;
    std::vector<crunch::TraceCell> m_traceUp, m_traceDown;   // the formulas the next step back and the next step on begin from
    bool m_tracedUp = false, m_tracedDown = false, m_tracedError = false;   // (m_tracedError: the arrows are Trace Error's, which follow errors only)
    bool startTrace(bool up);
    std::vector<std::pair<qint64, qint64>> m_errorCells;   // the cells of the sheet in view that show an error, in order, for Next Error and Previous Error
    bool m_errorListValid = false, m_errorListTruncated = false;
    int m_errorListSheet = -1, m_errorListBuilds = 0;
    QLabel *m_calcNote = nullptr, *m_calcMode = nullptr;
    std::vector<int> m_menuNames;
    qint64 m_menuGeneration = -1;
    int m_menuSheet = -2, m_menuBuilds = 0;
    FormulaHelper *m_helper = nullptr;
    crunch::CompletionIndex m_completions;
    qint64 m_completionsGeneration = -1;
    int m_completionsUndo = -1;
    int m_sheetShows = 0;
    int m_inPlaceUpdates = 0;
    int m_completionsSheet = -2;
    std::function<bool(crunch::EditSession::NameDraft *)> m_nameAsker;
    std::function<bool(int *)> m_edgesAsker;
    std::function<bool(int *)> m_defaultPasteAsker;
    std::function<QStringList()> m_iconsPicker;
    std::function<bool(const QStringList &, QStringList *)> m_applyNamesAsker;   // the names to choose from, the names chosen
    std::function<bool(crunch::CalcSettings *)> m_iterationAsker;
    bool m_calcDue = false, m_manualNow = false;
    qint64 m_circular = 0;
    std::vector<jp::office::sheet::Calculation::CircularCell> m_circleCells;   // the first of them, in the order of the sheets and cells
    int m_circularNotices = 0;
    bool m_circularNoticed = false;
    bool m_overBudgetTold = false;
    void createFunctionActions();
    void insertFunctionCommand(const QString &preset = QString());   // (`preset`: the function a menu chose; else the dialog picks one)
    std::function<bool(QString *)> m_functionAsker;
    std::function<bool(FunctionArgumentsDialog *)> m_argumentsAsker;
    void functionArguments(const crunch::FunctionDoc &doc, const QStringList &arguments, int start, int end, const QString &writtenName = QString(), const QStringList &raw = QStringList());
    QPointer<FunctionArgumentsDialog> m_argsDialog;   // the Function Arguments dialog while it is open
    QString functionHelpTopic(const QString &name) const;
    // tables (crunchwindow_tables.cpp): how they are drawn, their header buttons, the commands that change them, and their ribbon tab
    void createTableActions();
    void tableRibbonParts(RibbonParts &parts);
    void updateTableLooks();                                   // the styles of the sheet's tables, given to the grid
    void tableHeaderButtons(std::vector<jp::grid::GridView::HeaderButton> *buttons);
    void onTablesChanged(int sheet);
    void updateTableTab();                                     // the Table tab shows for a cell in a table, and its controls show that table
    int selectedTable() const;                                 // the table the cursor is in, or -1
    void insertTableCommand();
    void tableDialog(int mode);
    void addTableMenu(QMenu *menu);   // the table's commands in the cell menu, when the cursor is in a table
    void addPivotMenu(QMenu *menu);   // the pivot table's commands in the cell menu, when the cursor is in a pivot table
    // sparklines (crunchwindow_sparklines.cpp): Insert > Sparklines, and the Sparkline tab that shows while the selection holds one
    void createSparklineActions();
    void sparklineRibbonParts(RibbonParts &parts);
    void updateSparklineTab();
    void insertSparklinesCommand(jp::office::sheet::SparklineGroup::Type type);
    void putSparklines(jp::office::sheet::SparklineGroup::Type type, const QVector<jp::office::sheet::Sparkline> &made);
    void editSparklineData(bool wholeGroup);
    void groupSparklines(bool together);
    void clearSparklines(bool wholeGroups);
    QStringList m_sparklineActions;                            // the commands of the Sparkline tab (on while the selection holds a sparkline)
    QVector<int> selectedSparklineGroups() const;              // the groups of the sparklines in the selected cells
    void changeSparklineGroups(const std::function<void(jp::office::sheet::SparklineGroup *)> &change, const QString &text);
    bool makeSparklines(const QString &data, const QString &where, QVector<jp::office::sheet::Sparkline> *out, QString *why) const;
    std::function<bool(QString *, QString *)> m_sparklineAsker;   // test hook: the data and the cells of sparklines being made or edited
    std::function<QString()> m_templatePicker;   // test hook: the template file Apply Template reads
    std::function<QString(const QStringList &, bool *)> m_pageFieldAsker;   // test hook: which of the filters (by name) Report Filter Pages is made for
    std::function<bool(const QString &, QString *)> m_chartTextAsker;   // test hook: a short text asked for a chart (the title says what)
    std::function<bool(bool, jp::office::ChartAxis *)> m_formatAxisAsker;   // test hook: the axis (across: true) as the format pane left it
    std::function<bool(const QStringList &, bool *, QString *, int *)> m_moveChartPlaceAsker;
    std::function<void(QDialog *)> m_moveChartShot;   // test hook: sees the Move Chart dialog before it is shown
    QString newChartSheetName() const;
    std::function<bool(const QStringList &, int *)> m_moveChartAsker;   // test hook: which of the sheets offered (by place in the list) the chart goes to
    std::function<bool(QString *)> m_dateAxisAsker;                // test hook: the cells of dates for a sparkline's date axis (empty: a general axis)
    std::function<bool(bool, double *)> m_axisValueAsker;          // test hook: the custom minimum (true) or maximum of a sparkline axis
    // pointing at cells while a formula is typed (crunchwindow_point.cpp): a click or a drag writes the cells' address (a header, whole rows or columns), the arrow keys move a pointer,
    // F4 changes which parts of the reference are fixed, another sheet can be pointed at, and the cells the formula names are outlined, each in the color it has in the text
    bool pointAtCells(const jp::grid::GridView::PointSpan &span, bool first, Qt::KeyboardModifiers modifiers);
    bool pointKey(QLineEdit *line, QKeyEvent *key);
    bool formulaTyped(const QLineEdit *line) const;
    void schedulePointViews();
    bool m_pointViewsPending = false;
    QSet<QLineEdit *> m_composing;   // the lines that have a text being composed with an input method
    void adjustReference(int id, const jp::grid::GridRange &block, bool final);
    QLineEdit *editLine() const;                               // the line the entry is being typed in (the cell's, or the formula bar)
    bool pointValid(const QLineEdit *line) const;              // the reference last written by pointing is still the last thing in the line
    void writePoint(QLineEdit *line, const QString &text, bool replace, bool append);
    void updatePointViews();                                   // the colors and outlines of the references, and the mode in the status bar
    void updatePointStatus();
    bool keepEditOnSheetChange(int target) const;              // a tab clicked while a reference can be written goes on pointing there
    void returnToEditSheet();
    void cycleFixedParts(QLineEdit *line);
    struct PointState {
        bool active = false;
        int start = 0, length = 0, caret = 0;   // the reference written last, the text the line had then, and where its cursor was
        QString text;
        int sheet = 0;
        qint64 anchorRow = 0, anchorCol = 0, headRow = 0, headCol = 0;   // the keyboard's pointer
        QPointer<QLineEdit> line;               // the line the entry is in now
        QPointer<QLineEdit> homeLine;           // and the one it was in on the formula's own sheet
    } m_point;
    bool m_coloring = false;
    QSet<QLineEdit *> m_coloredLines;
    bool pointAtPivotCell(qint64 row, qint64 col);   // a click on a value of a pivot table while a formula is typed writes GETPIVOTDATA (unless that is turned off)
    void insertPivotCommand();
    void insertRecommendedPivotCommand();
    bool pointAtTableCell(qint64 row, qint64 col);   // a click on a cell of a table while a formula is typed writes a reference by the table's names
    jp::office::sheet::TableStyleBook m_tableStyleBook;
    quint64 m_tableStylesSeen = 0;                       // the book's table style stamp when m_tableStyleBook was made
    const jp::office::sheet::Workbook *m_tableStylesBook = nullptr;
    QHash<QString, QPixmap> m_tableSwatches;             // the gallery's swatches, drawn once while the styles stay the same
    std::function<bool(QString *, QVector<jp::office::sheet::Workbook::TableStylePart> *)> m_tableStyleAsker;   // test hook: the name and the looks New Table Style asks for
    std::function<bool(QString *, bool *)> m_tableMakeAsker;    // test hook: the table's cells' header choice
    std::function<bool(QString *)> m_tableNameAsker;
    std::function<bool(jp::office::sheet::CellRange *)> m_tableSizeAsker;
    // pivot tables (crunchwindow_pivot.cpp): the Pivot Table tab, the fields pane, and the commands that refresh and change a table
    void createPivotActions();
    void pivotRibbonParts(RibbonParts &parts);
    void showSlicers(bool show);                               // the Slicers pane
    void fillSlicers();
    void slicerClicked(int slicer, int item, bool extend);
    void slicerCleared(int slicer);
    void slicerRunChosen(int slicer, const QVector<int> &places, bool extend);
    bool slicerFocusNext(bool backwards);
    void connectSlicers();                                       // the slicers drawn on the sheets: what they show, and what a click on one does
    void refreshSlicerLooks();                                   // they are drawn again when a pivot table changed   // a button of a slicer was clicked (in the pane or on the sheet; `item` is the item's place)
    void updatePrintAreaAction();
    static const std::vector<const char *> &pivotSelectionActions();
    static const std::vector<const char *> &pivotGuardedActions();
    void updatePivotFieldActions();                           // the commands that work on a pivot table's cell are on only with the cursor in one
    void updatePivotTab();                                     // the Pivot Table tab shows for a cell in a pivot table; the fields pane shows that table
    int selectedPivot() const;                                 // the pivot table the cursor is in, or -1
    void editPivot(const std::function<void(jp::office::sheet::PivotTable *)> &change, const QString &text, bool structureChanged);
    void showPivotFields(bool show);
    void askValueField(int dataIndex);
    void askFieldSettings(int field);
    bool showPivotDetailAtCursor(bool onlyForValues);
    bool insertPivotChart();
    void askGroupField(int field);
    void askCalculatedField();
    void askCalculatedItem();
    void askSolveOrder();
    void pivotProblem(const QString &title, const jp::crunch::EditSession::Outcome &o);
    PivotFieldsPane *m_pivotPane = nullptr;
    QDockWidget *m_pivotDock = nullptr;
    std::shared_ptr<const jp::office::sheet::PivotTable> m_pivotShown;   // the table the pane shows (held, so that what is compared is never another one at a freed one's address)
    int m_pivotShownIndex = -1;
    std::function<bool(QString *, bool *, QString *)> m_pivotCreateAsker;
    std::function<bool(const QVector<crunch::PivotAdvice> &, int *)> m_pivotAdviceAsker;
    std::function<bool(QString *)> m_pivotMoveAsker;
    std::function<bool(const QStringList &, QList<int> *)> m_removeDuplicatesAsker;
    std::function<void(DataFormDialog *)> m_dataFormAsker;
    std::function<bool(GetDataRequest *)> m_getDataAsker;
    std::function<void(ConnectionsPane *)> m_connectionsAsker;
    std::function<bool(StepsEditor *)> m_stepsEditorAsker;
    std::function<bool(int)> m_getDataReplaceAsker;
    std::function<bool(const QStringList &, const QString &)> m_getDataTrustAsker;
    QSet<QString> m_getDataTrusted;   // full paths of files this person made a query from, or said yes to, in this window (kept in memory only)
    bool getDataTrusted(const QString &path);
    bool approvedFile(const QString &key);
    std::shared_ptr<void> armPivotFileGate();
    bool approveFiles(QWidget *parent, const QString &title, const std::vector<int> &pivots, bool withPivots, QStringList names, QStringList paths);
    bool askToReadFiles(QWidget *parent, const QString &title, const QStringList &names, const QStringList &paths);
    // A formula typed with the name of a workbook that is not open (`[Budget.xlsx]Sheet1!A1`): the file beside this workbook, once the person has seen its whole path and said yes; the path, read ahead, or an empty text with the reason.
    QString closedBookForTyped(const QString &typedName, QString *why);
    std::function<void(const std::atomic<bool> &)> m_getDataHold;
    std::function<bool(bool *)> m_pivotOptionsAsker;
    std::function<bool(QString *)> m_pivotFileAsker;
    std::function<bool(QString *)> m_pivotSourceAsker;         // test hook: the cells the data is in
    std::function<bool(QString *, QString *)> m_valueFieldAsker;   // test hook: the name and function of a value
    std::function<bool(jp::ValueFieldSettings *)> m_valueSettingsAsker;
    std::function<bool(jp::FieldSettings *)> m_fieldSettingsAsker;
    std::function<bool(jp::GroupChoice *)> m_groupAsker;
    std::function<bool(jp::CalculatedFieldChoice *)> m_calculatedAsker;
    std::function<bool(jp::CalculatedItemChoice *)> m_calculatedItemAsker;
    std::function<bool(jp::SolveOrderChoice *)> m_solveOrderAsker;
    std::function<bool(jp::PivotOptionsChoice *)> m_pivotOptionsChoiceAsker;
    // the data tools: Remove Duplicates and Text to Columns (crunchwindow_datatools.cpp)
    void createDataToolsActions();
    void removeDuplicatesDialog();
    void textToColumnsDialog();
    // Workbook Statistics, Goal Seek, Subtotal, and Advanced Filter (crunchwindow_tabs2.cpp)
    void createTabs2Actions();
    void workbookStatisticsDialog();
    void goalSeekDialog();
    void scenarioManagerDialog();
    void subtotalDialog();
    void advancedFilterDialog();
    void clearAdvancedFilter();
    jp::office::sheet::CellRange m_advancedRows;   // the data rows of the list an Advanced Filter hid rows in (Clear in the Data tab shows them again)
    jp::office::sheet::CellRange listRegion(const QString &title);   // (the selection, or the list around the cell with the cursor; not valid, and told, if none)
    // Waits (with the window's events going, but not a person's keys) until the formulas are worked out; false if that took too long.
    bool settleCalculation(int milliseconds = 20000);
    void endEditStep(QUndoStack *stack);
    void errorCheckingDialog();
    void showWatchWindow();
    void evaluateFormulaDialog();
    void dataValidationDialog();
    void consolidateDialog();
    void showAccessibilityPane();
    void checkAccessibilityNow();
    QPointer<AccessibilityPane> m_accessPane;
    // Circles drawn by Circle Invalid Data, by sheet (cleared by Clear Validation Circles; looked at again as the sheet is worked out).
    std::map<int, std::vector<jp::office::sheet::CellRange>> m_invalidCircled;
    std::unique_ptr<crunch::InconsistentScan> m_patternScan;   // the rule of inconsistent formulas, being run a slice at a time
    QTimer *m_patternTimer = nullptr;
    std::vector<crunch::FormulaProblem> m_patternFound;        // what it found for m_patternSheet
    int m_patternSheet = -1;
    void refreshInvalidCircles();
    void refreshCellFlags(bool rescan = false);
    void startPatternScan();
    void refreshWatches();
    struct Watch {
        int sheet;
        quint32 row, col;
    };
    QList<Watch> m_watches;
    QList<int> m_watchRows;   // the watch (its place in m_watches) each row of the Watch Window shows
    QPointer<WatchWindow> m_watchWindow;
    // (ends a step made with beginMacro; see crunchwindow_tabs2.cpp)
public:
    // Goal Seek without the question: the cell with the formula, the value wanted, and the cell to change (names such as "B3"). The solution is one step of Undo; false (nothing changed) if none was found.
    bool goalSeekIn(const QString &setCell, const QString &valueWanted, const QString &changeCell);
    // The Scenario Manager: named sets of values for cells. `changing` is the cells as text ("B1:B3,D5", at most 32), `values` their values in order (a cell with none keeps what it holds).
    bool addScenario(const QString &name, const QString &changing, const QString &comment, const QStringList &values, bool locked = false);
    bool editScenario(int index, const QString &name, const QString &comment, const QStringList &values, int locked = -1);
    bool showScenario(int index);
    bool deleteScenario(int index);
    // A new sheet that sets the scenarios side by side, with what the result cells (as text) come to under each.
    bool scenarioSummary(const QString &resultCells);
    // Subtotal without the question: the list is the selection (or the block around the cell with the cursor); columns are places in the list, 0 is its first column. `function` is the number
    // SUBTOTAL is called with (9 is Sum). One step of Undo. removeSubtotalsIn is Remove All.
    bool subtotalIn(int changeColumn, int function, const std::vector<int> &columns, bool replace = true, bool pageBreaks = false, bool summaryBelow = true);
    bool removeSubtotalsIn();
    // Advanced Filter without the question: the list and the conditions as ranges ("A1:C20"), where to copy the rows to (a cell name; empty to hide the other rows in the list), and whether rows
    // that repeat an earlier one are left out. One step of Undo.
    bool advancedFilterIn(const QString &list, const QString &criteria, const QString &copyTo = QString(), bool unique = false);
    // The cells of the sheet in view that Error Checking would show: a formula with an error, and a number kept as text (what was ignored is left out).
    // `patterns`: with the rule that looks at the neighbors worked out now (a person asks); else with what the slices found for the sheet.
    std::vector<crunch::FormulaProblem> formulaProblems(bool patterns = true) const;
    // Which rules of Error Checking are on (Options > Formulas; a bit for each problem kind, jp::crunch::errorRuleBit): kept in the person's settings.
    quint32 errorRules() const { return m_errorRules; }
    bool keepsNaturalSort() const { return !m_naturalKept.empty(); }   // a sort kept by a filter or a table was made with numbers in text by value (the file cannot say so)
    void setErrorRules(quint32 rules);
    // The cell's formula made as the problem's fix says (one step of Undo), for the problem at the cell.
    void fixFormulaProblem(quint32 row, quint32 col);
    // The menu a click on the green triangle of a cell opens (named "errorMenu", opened beside the cell and deleted when closed): what is the matter, the fix when there is one, Ignore Error,
    // and Error Checking. The cell is selected first. Nothing opens for a cell with no problem.
    void showErrorMenu(quint32 row, quint32 col);
    bool m_clickEndedEdit = false;
    // Ignores the problem of that cell (kept in the file, one step of Undo).
    void ignoreFormulaProblem(quint32 row, quint32 col, int kind = -1);   // (`kind`: only the problem of that FormulaProblem::Kind; -1 for every problem of the cell)
    // The cells the Watch Window lists (kept while the workbook is open), and adding one; false if it is watched already or too many are.
    int watchCount() const { return int(m_watches.size()); }
    bool addWatch(int sheet, quint32 row, quint32 col);
    // The Watch Window itself (null until it is shown): the window is open for a test to look at.
    WatchWindow *watchWindow() const { return m_watchWindow; }
    // Evaluate Formula's step maker for the formula in the cell with the cursor (null if that cell holds no formula); for a test to go through the steps without the dialog.
    std::unique_ptr<crunch::FormulaSteps> formulaStepsOfCursorCell();
    // Data Validation without the question: `rule` (its cells are `where`) is what may be entered there, replacing the rules those cells had; no rule takes the cells' rules away.
    // One step of Undo.
    bool setValidationOn(const jp::office::sheet::CellRange &where, const std::optional<jp::office::sheet::Validation> &rule);
    // Consolidate without the question: ranges as references ("Sheet2!A1:C10"; one without a sheet is on the sheet in view), the function (the number SUBTOTAL is called with), where the
    // names are, whether the results link to their sources, and the cell the result starts at. One step of Undo.
    bool consolidateIn(const QStringList &references, int function, bool topLabels, bool leftLabels, bool links, const QString &destination);
    // forecast sheet (v1-forecast)
    // Data > Forecast Sheet: the question, then the sheet. forecastSheetIn makes it without the question: the ranges of the timeline and the values as references, the time the forecast ends at
    // (and where it starts, not a number for after the last point), the confidence (0 to 1), the season (1: found, 0: none, else its length), whether to add the statistics, whether a missing point
    // is interpolated (else zero), how repeated times are combined (1 average, 2 count, 3 counta, 4 max, 5 median, 6 min, 7 sum), and whether the chart has columns. One step of Undo; the sheet is
    // put before the one in view. False, with a message, if the data can't be forecast.
    void forecastSheetDialog();
    bool forecastSheetIn(const QString &timelineText, const QString &valuesText, double end, double start, double confidence, int seasonality, bool statistics, bool interpolate, int aggregation, bool columns);
    // The pairs of time and value of two ranges (a blank value is NaN), and whether the timeline is shown as dates; false, with the reason, if they can't be read.
    bool forecastSource(const QString &timelineText, const QString &valuesText, std::vector<std::pair<double, double>> *pairs, bool *dates, QString *problem, long long maxPoints = 0, bool *sampled = nullptr);
    // Circle Invalid Data: puts a red oval round each cell of the sheet in view with data its rule does not allow, and gives how many; Clear Validation Circles takes them away. What is circled
    // is looked at again as the sheet is worked out, so a cell that is put right loses its oval.
    int circleInvalidData();
    void clearValidationCircles();
    // The cells of the sheet in view that have a red oval, and a green triangle (a problem found by Error Checking, not ignored).
    std::vector<jp::office::sheet::CellRange> circledCells() const;
    // Check Accessibility: the problems found in the workbook (for a test); the window lists them and goes to the one that is clicked.
    std::vector<crunch::AccessIssue> accessibilityIssues();
    AccessibilityPane *accessibilityPane() const { return m_accessPane; }
    // The functions used last, newest first (the Recently Used menu of the Formulas tab).
    QStringList recentFunctions() const;
    // The facts Workbook Statistics lists, as name and number: sheets, cells with data, formulas, charts, and pivot tables.
    QVector<QPair<QString, QString>> statisticsRows() const;

    // The same, without the questions (for the tests): the columns compared (their places in the selection) and whether the first row is a header.
    bool removeDuplicatesIn(const std::vector<int> &columns, bool hasHeader);
    bool textToColumnsIn(const crunch::EditSession::SplitSpec &spec, const QString &destination);
private:
    // the filter (crunchwindow_filter.cpp)
    void createFilterActions();
    void updateFilterButtons();
    void updateFilterCount();                                 // the status bar's "3 of 8 records found" while a filter is on
    void stepFilter();
    void finishFilter(bool done);
    void cancelFilter();
    void stepList();
    void listFinished();
    void askFilter(jp::FilterAsk what, quint32 column, int table = -1);
    jp::office::sheet::AutoFilter currentFilter() const;
    std::shared_ptr<jp::crunch::EditSession::FilterPlan> m_filterPlan;
    QString m_filterText;
    QTimer m_filterTimer, m_listTimer;
    QPointer<FilterPopup> m_filterPopup;
    const QObject *m_listPopup = nullptr;   // (the popup the listing belongs to, as a plain address: read while that popup is being destroyed, when it is no longer a FilterPopup)
    std::unique_ptr<jp::crunch::FilterListRun> m_listRun;
    qint64 m_listChanges = 0;
    int m_listSteps = 0;
    std::function<bool(jp::FilterAsk, const QString &, bool, const jp::office::sheet::FilterColumn *, jp::office::sheet::FilterColumn *)> m_filterAsker;
    // sorting (crunchwindow_sort.cpp)
    void createSortActions();
    void sortSelection(int mode);   // 0 A to Z, 1 Z to A, 2 the dialog
    std::function<QString(quint32, quint32)> iconSource();
public:
    // How many times the icons of the cells were asked for (they are worked out first): a filter that has no icon condition asks for none.
    int iconSourcesMade() const { return m_iconSourcesMade; }
private:
    int m_iconSourcesMade = 0;
    bool sortRangeOf(jp::office::sheet::CellRange *range, int *key, bool *expanded, int *header = nullptr);
    void stepSort();
    void finishSort(bool ordered);
    void cancelSort();
    std::shared_ptr<jp::crunch::EditSession::SortPlan> m_sortPlan;
    QTimer m_sortTimer;
    QPointer<QThread> m_sortThread;
    std::atomic<bool> m_sortCancel{false};
    bool m_sortOrderedOk = false;
    quint32 m_errorRules = jp::crunch::kDefaultErrorRules;
    bool m_sortNaturalAsked = false, m_sortNatural = false;   // the sort being made asks for numbers in text by value; the last sort made did; the last sort made did
    bool m_sortOrdering = false;
    std::set<std::pair<int, int>> m_naturalKept;   // the (sheet, table or -1) whose kept sort was made with numbers in text by value: the file's sort state cannot say so, so Reapply asks this
    void shareErrorRules(quint32 rules);   // the rules of Error Checking are the program's: every open window takes them
    std::function<bool(const jp::office::sheet::CellRange &, jp::crunch::SortSpec *)> m_sortAsker;
    std::function<bool()> m_expandAsker;
    std::function<bool(QString *)> m_goToAsker;
    std::function<bool(jp::crunch::SpecialOptions *)> m_specialAsker;
    std::function<bool(QString *)> m_styleNameAsker;
    std::function<bool(CondAnswer *)> m_condAsker;
    std::function<bool(CondSpec *, bool)> m_condSpecAsker;
    std::function<bool(const jp::office::sheet::DifferentialFormat &, jp::office::sheet::DifferentialFormat *)> m_condLookAsker;
    CondLookContext condLookContext() const;
    std::function<bool(const QVector<CondManageDialog::Item> &, const CondEditor &, QVector<crunch::EditSession::CondManaged> *)> m_manageAsker;
    void addCondRuleFromSpec(const CondSpec &spec);
    bool condRuleOf(const CondSpec &spec, jp::office::sheet::CondRule *rule, jp::office::sheet::DifferentialFormat *look, QString *why);
    void newCondRule();
    bool askCondSpec(CondSpec *spec, bool editing);
    void manageCondRules();
    QMenu *buildCondGalleryMenu(int which, QWidget *owner);
    void condGalleryLook(QAction *choice);
    void condGalleryLookEnd();
    QHash<QString, std::function<CondSpec()>> m_condGallery;   // the rule each choice of the galleries makes, by the choice's id
    void createCondActions();
    bool askCondRule(CondAnswer *answer);
    void makeCondRule(CondAnswer::Kind kind);
    jp::office::sheet::CellRange condClearArea(int what) const;
    void clearCondRules(int what);
    void updateCondActions();
    qint64 m_condScanned = 0;   // how many rules the last look for the choices of Clear Rules went through (a test reads it)
    void showNameInBox();
    // the clipboard (crunchwindow_clip.cpp)
    void createClipboardActions();
    void copySelection();
    void copyAsPicture(bool bitmap, bool printed = false);
    void cutSelection();
    void copyOrCut(bool cut);
    void copyStep();
    void publishClipboard(const QString &text);
    void pasteClipboard(const crunch::EditSession::PasteOptions &options);
    // The Paste Options button after a paste of copied cells (crunchwindow_pasteoffer.cpp)
    void createPasteOffer();
    void endPasteOffer();
    void updatePasteOffer();
    bool pasteIsLast() const;
    bool pasteOfferBusy() const;
    void notePaste(const jp::office::sheet::CellRange &range, const crunch::EditSession::PasteOptions &options);
    bool repasteWith(const crunch::EditSession::PasteOptions &options);
    QVector<PasteChoice> pasteOfferChoices();
    PasteOffer *m_pasteOffer = nullptr;
    // Quick Analysis (crunchwindow_quick.cpp)
    void createQuickActions();
    void updateQuickAnalysis();
    void quickAnalysisCommand();
    bool quickEligible(jp::office::sheet::CellRange *range = nullptr) const;
    QVector<QuickTab> quickTabs();
    void quickPreview(const QString &id);
    void quickPreviewEnd();
    void quickApply(const QString &id);
    bool quickCondSpec(const QString &id, CondSpec *spec, QString *why);
    QuickAnalysis *m_quick = nullptr;
    QString m_quickLookNote;
    QuickPreviewLayer *m_quickLayer = nullptr;
    bool m_quickCharts = false;
    jp::office::sheet::CellRange m_quickRange;   // the cells the box was opened for
    struct PasteNote {
        bool live = false;
        QUndoStack *stack = nullptr;
        int index = -1;
        const QUndoCommand *top = nullptr;
        int sheet = -1;
        jp::office::sheet::CellRange range;
        crunch::EditSession::PasteOptions options;
    } m_pasteNote;
    bool m_repasting = false;
    void pasteSpecial();
    void pasteTextImport();
    bool importPastedText(const QString &text, bool any);
    void dropText(const QString &text);
    bool overGrid(const QPoint &windowPoint) const;
    void pasteLink();
    void pasteAsHyperlinks();
    bool ownClipboardBlock(crunch::ClipData *clip, const QString &title);
    void onClipboardChanged();
    void forgetClip();
    void insertClipCells();
    void updateInsertClipAction();
    bool clipGoesInByKey() const;
    crunch::EditSession::PasteOptions defaultPasteOptions(const crunch::ClipData *clip) const;
    void cancelCut();
    void widenForCells(int sheet, const jp::office::sheet::CellRange &cells);
    QString htmlOfClip(const crunch::ClipData &clip) const;
    void freezeAtSelection();
    void syncPanes();
    // The objects over the cells of a sheet (made in this session or read) as a copy to another workbook takes them, with what of them can't come as words; `budget` is what is left of what a batch
    // may hold (the most one save writes of them), and is spent. And the putting in: the objects made on a sheet of this workbook as one step, answering what could not be put in.
    std::shared_ptr<crunch::SheetCarry> carryObjectsOf(int sheet, crunch::CarryBudget *budget);
    crunch::EditSession::SheetExport prepareCopyInside(int sheet, crunch::SheetCarry *carry);
    crunch::CarryBudget carryBudget() const;
    int m_carriesMade = 0;
    QString putCarriedObjects(const crunch::SheetCarry &carry, int sheet, const QString &name, const QHash<QString, QString> &mates, bool sameWorkbook = false);
    QStringList travelsWith(const QVector<int> &sheets, int sheet) const;
    void toggleSplit();
    // the sheets (crunchwindow_sheets.cpp): the tabs, and the commands that add, copy, rename, delete, move, hide, and color them
    void createSheetActions();
    void onSheetsChanged();
    void onTabMoved(int from, int to);
    void refreshStripes();
    void insertSheetCommand(bool atEnd);
    void deleteSheetsCommand();
    void moveCopyCommand();
    void hideSheetsCommand();
    void setTabColorCommand(const jp::office::sheet::ColorSpec &color);
    void showTabMenu(const QPoint &globalPos);
    QMenu *buildTabColorMenu(QWidget *owner);
    QMenu *buildUnhideMenu(QWidget *owner);
    std::function<bool(MoveCopyRequest *)> m_moveCopyAsker;
    QWidget *m_sheetTabRow = nullptr;
    // formatting (crunchwindow_format.cpp): the commands of the Home tab and the Format Cells dialog
    enum class PainterMode { Off, Once, Locked };
    void createFormatActions();
    void formatRibbonParts(RibbonParts &parts);
    // The buttons of formatting are made to show the format of the cell with the cursor. Unless `force`, nothing is done again for a cell that has the same cell format as the last one shown
    // (the cursor moving down a column of cells, or an entry that is kept: the buttons already show it).
    void updateFormatState(bool force = true);
    bool formatSelection(const jp::office::sheet::FormatChange &change, const QString &text);
    FormatView viewOfActiveCell() const;
    void toggleFont(int what);
    void setFontSize(double size);
    void growFont(int steps);
    void chooseFillColor(const ColorRef &c);
    void chooseFontColor(const ColorRef &c);
    void alignCommand(int kind);
    void indentCommand(int delta);
    void orientationCommand(const char *id);
    void sharedFormat(const char *id);
    void numberFormatCommand(int kind);
    void decimalsCommand(int delta);
    void borderCommand(int kind);
    void mergeCommand(crunch::EditSession::MergeKind kind);
    void clearCommand(int what);
    void newCellStyleCommand();
    void deleteCellStyleCommand();
    void applyCellStyle(const QString &name);
    void formatPainterCommand();
    void paintFormats();
    void cancelFormatPainter();
    void formatCellsDialog(int tab);
    bool confirm(const QString &title, const QString &text);
    ColorScheme workbookColors() const;
    jp::office::sheet::ColorSpec colorSpecOf(const ColorRef &c) const;
    QMenu *buildBordersMenu(QWidget *owner);
    QMenu *buildStylesMenu(QWidget *owner);
    QMenu *buildOrientationMenu(QWidget *owner);
    std::function<bool(const FormatCellsDialog::Input &, FormatCellsDialog::Result *)> m_formatAsker;
    std::function<bool(const QString &, const QString &)> m_confirmAsker;
    QList<QPointer<FontCombo>> m_fontCombos;
    QList<QPointer<SizeCombo>> m_sizeCombos;
    QPointer<ColorButton> m_fillButton, m_fontColorButton;
    QPointer<QComboBox> m_numberBox;
    QStringList m_formatActions;                // the commands that format cells (enabled when the workbook can be changed)
    jp::office::sheet::BorderStyle m_lineStyle = jp::office::sheet::BorderStyle::Thin;
    jp::office::sheet::ColorSpec m_lineColor;   // the color of the lines the border commands draw (none: automatic)
    int m_lastBorder = 0;                       // the border command the button of the Borders menu repeats
    struct Painter {
        PainterMode mode = PainterMode::Off;
        crunch::ClipData clip;
        QElapsedTimer started;
    } m_painter;
    struct FormatShown {                         // what the buttons of formatting show now: the workbook, the cell format of the cell with the cursor, and what else decides it
        const void *book = nullptr;
        quint32 xf = ~quint32(0);
        quint32 flags = 0;
        bool operator==(const FormatShown &o) const { return book == o.book && xf == o.xf && flags == o.flags; }
    } m_formatShown;
    int m_formatStateRuns = 0;
    int m_formatOpen = -1;                       // whether the commands of formatting were last made usable (1), or not (0); -1 before the first time
    bool m_formatting = false;                   // a formatting command is working (the state of the buttons is not read back into it)
    void notice(const QString &title, const QString &text, bool warning = true);
    QString helpContext() const;
    HelpWindow *showHelpOver(const QString &topic);

    // View > Window: a second window on the workbook's file, the windows set in columns or in a stack, two windows side by side whose scrolling goes together, and the list to switch
    // by (crunchwindow_windows.cpp)
    void createWindowActions();
    void hideThisWindow();
    void unhideAWindow();
    static QList<CrunchWindow *> hiddenWindows();
    void windowRibbonParts(RibbonParts &parts);
    void setSideBySide(bool on);
    void setSynchronousScrolling(bool on);
    // the views of a sheet: the cells, the page breaks, the pages (crunchwindow_views.cpp)
    void createViewActions();
    // ---- custom views (crunchwindow_customviews.cpp)
    void createCustomViewActions();
    jp::office::sheet::CustomView lookOfWorkbook(bool hidden, bool *tooMany = nullptr);
    bool captureCustomView(const QString &name, jp::office::sheet::CustomView *view, QString *problem);
    void customViews();
public:
    bool showCustomViewAt(int index);
    void applyCustomViewLook(const jp::office::sheet::CustomView &view);
private:
    void addViewButtons(QStatusBar *bar);
    void showViewKind(int kind);
    void breakLineMoved(bool column, qint64 from, qint64 to);
    void printEdgeMoved(int area, int side, qint64 to);
    void sendBreakPages(const crunch::PrintJob &job, const jp::office::sheet::PageSetup &setup);
    int m_viewKind = 0;
    bool m_showingSheet = false;   // a sheet is being given to the grid (its zoom is not the person's change)

    // the Page Layout view: the pages one below the other, with the header and footer in the margins to be typed in (crunchwindow_pagelayout.cpp)
    void createPageLayoutActions();
    void buildPageLayoutView(QWidget *parent, QVBoxLayout *into);
    void showPageLayout(bool on);
    void takeLayoutJob(std::unique_ptr<crunch::PrintJob> job);
    void dropLayoutJob();
    void syncPageViewSelection();
    void openHeaderToType();
    bool m_headerWanted = false;
    void endZoneEdit(bool keep);
    void insertHeaderCode(const QString &code);
    void insertHeaderPicture();
    void formatHeaderPicture();
    void updateHeaderFooterActions();
    double viewZoom() const;
    void setViewZoom(double zoom);
    void showZoomDialog();
    grid::PageLayoutView *m_pageView = nullptr;
    std::shared_ptr<crunch::PrintJob> m_layoutJob;
    std::shared_ptr<grid::PageLayoutSource> m_layoutPages;
    int m_layoutSheet = -1;
    QPlainTextEdit *m_zoneEditor = nullptr;
    struct ZoneEdit {
        int page = -1;
        bool header = true;
        int zone = 0;
        int form = 0;   // 0 the pages in general, 1 the even pages, 2 the first page
        bool keep = false;
        jp::office::sheet::HeaderPicture picture;
        bool hasPicture = false;
    } m_zone;
    qint64 m_pressRow = 0, m_pressCol = 0;

    // the page commands and the Page Layout tab (crunchwindow_page.cpp)
    void formatAxisDialog(bool horizontal);
    void createPageActions();
    // Page Layout > Themes, Colors, and Fonts (crunchwindow_themes.cpp)
    void createThemeActions();
    void themeRibbonParts(RibbonParts &parts);
    bool changeTheme(const QString &step, const std::function<jp::office::Theme(const jp::office::Theme &, bool *)> &make);
    bool applyThemeFile(const QString &path);
public:
    bool saveThemeFile(const QString &path);
private:
    bool resetTheme();
    bool themeDiffers() const;
    void onThemeChanged();
    jp::office::Theme m_openedTheme;   // the workbook's theme as it was opened (what Reset gives back)
    void pageRibbonParts(RibbonParts &parts);
    void connectPageSetup();
    void updatePageActions();
    // Changes how the sheet in view prints: one step of Undo named `text`; what is wrong is told.
    void changePage(const QString &text, const std::function<void(jp::office::sheet::PageSetup *)> &change);
    std::function<bool(PageSetupRequest *)> m_pageSetupAsker;
    std::function<int()> m_pageNumberAsker;
    std::function<QString()> m_pictureAsker;
    std::function<void(QPrinter &)> m_printerPreparer;
    std::function<bool(int, int)> m_progressHook;
    std::unique_ptr<crunch::PrintChoices> m_printChoices;
    std::unique_ptr<QPrinter> m_printer;
    bool m_breaksArmed = false;
    QTimer m_breaksTimer, m_breaksStepTimer;
    std::unique_ptr<crunch::PrintJob> m_breakJob;
    const crunch::LoadedBook *m_breakBook = nullptr;
    int m_breakSheet = -1;
    PageBreakWork m_breakStats;
    QStringList m_pageActions;
    bool m_updatingPage = false;
    QComboBox *m_fitWidthBox = nullptr, *m_fitHeightBox = nullptr;
    QSpinBox *m_scaleBox = nullptr;

    // the charts, pictures, and shapes over the cells (crunchwindow_drawings.cpp)
    void setupObjects();
    void openObjects();
    void prepareObjects(int sheet);
    void connectObjects();
    bool deleteObject(int id, const QString &noticeTitle = QString());
    int removeListedHiddenObjects();   // (Inspect's Remove All: the hidden objects the Selection Pane lists, taken away as one step; how many)
    std::unique_ptr<crunch::SheetObjects> m_objects;
    // The Locked mark each member of a group made in this window had before it was grouped (and, for a member that is a group, its members' marks), by sheet and the group's id: Ungroup gives them
    // back. The file cannot say it (a group has one mark), so a group of a file that was opened has none and its parts take the group's.
    struct GroupPart {
        bool locked = false;
        std::vector<GroupPart> parts;
    };
    std::map<std::pair<int, int>, std::vector<GroupPart>> m_groupParts;
    std::function<bool(jp::objects::Source, bool, jp::objects::SourceChoice *)> m_objectAsker;
    jp::EmbeddedEdit *m_objectEdit = nullptr;
    struct EmbedEditing {
        int sheet = 0;
        int id = 0;
    };
    QHash<int, EmbedEditing> m_objectEdits;   // an edit's number, and which object it is
    ObjectPicker *m_picker = nullptr;
    std::function<bool(const QString &)> m_commandHookForTest;
    // The formatting inside the text of the entry being made, and as it was when the entry began (the entry's text is `m_editRich.text`).
    jp::office::sheet::RichText m_editRich, m_editRichFirst;
    void adjustEditRuns(const QString &now);
    // The parts of the entry that have a look of their own (m_editRich), as the formats a line takes (relative to its cursor at `caret`), and as the box of the expanded bar takes them (crunchwindow_format.cpp).
    QList<QInputMethodEvent::Attribute> entryLookAttributes(int caret) const;
    QTextCharFormat entryLookOf(const jp::office::sheet::FontSpec &spec, const QFont &lineFont) const;
    void showEntryLooksInBox();
    bool applyRunFormat(const jp::office::sheet::FormatChange &change, QLineEdit *into = nullptr);
    quint64 m_objectsToken = 0;
    bool m_chartSheetShown = false;   // the sheet in view is a chart sheet: no command that works on cells is on


    // ---- the charts: making and changing them (crunchwindow_charts.cpp)
public:
    // The header and footer on the Page Layout view: a part of a page opened to type in; a ready form from the galleries (the whole header or footer, as the three parts' codes); Go to Header and Go to Footer.
    void zoneClicked(int page, bool header, int zone);
    void applyHeaderForm(bool header, const QString &text);
    void goToHeaderOrFooter(bool header);
    // What New Chart asks (a dialog unless this stands in for it: tests): the kind, and how to read the cells (-1 as their shape says, 2 the other way); false gives it up.
    struct InsertChartChoice {
        jp::office::sheet::ChartKind kind = jp::office::sheet::ChartKind::Column;
        int inRows = -1;
    };
    void setInsertChartAsker(const std::function<bool(InsertChartChoice *)> &asker) { m_insertChartAsker = asker; }
    // Recommended Charts: given the kinds the cells suit (best first), gives the choice; false gives it up.
    void setRecommendedChartsAsker(const std::function<bool(const QVector<jp::office::sheet::ChartKind> &, InsertChartChoice *)> &asker) { m_recommendedAsker = asker; }
    // Chart Data: given the chart and what a dialog needs, gives the chart as it should be; false gives it up.
    void setSelectDataAsker(const std::function<bool(const SelectDataRequest &, jp::office::Chart *)> &asker) { m_selectDataAsker = asker; }
    // Chart Kind: given each series' name and what it is drawn as, gives what each is to be drawn as.
    void setChangeTypeAsker(const std::function<bool(const QStringList &, const QVector<jp::office::sheet::SeriesKind> &, QVector<jp::office::sheet::SeriesKind> *)> &asker) { m_changeTypeAsker = asker; }
    // Properties of an object: its size and what it does when cells change.
    void setPropertiesAsker(const std::function<bool(const ObjectProperties &, ObjectProperties *)> &asker) { m_propertiesAsker = asker; }
    // The commands of charts, for tests and the menus: a chart of the kind from the cells selected; the picked object moved to an anchor; the model of the picked chart changed.
    bool insertChart(jp::office::sheet::ChartKind kind, int inRows = -1);
    // Insert > Picture, Shapes, and Text Box: a picture from a file (the picker stands in for the file dialog: tests), a shape by its preset's name, a text box; each is put on the sheet at the
    // cell the cursor is in, picked, as one step.
    void setPicturePicker(const std::function<QString()> &picker) { m_picturePicker = picker; }
    bool insertPictureFile(const QString &path);
    bool insertPictureData(QByteArray bytes, const QString &name, int rasterSide = 0, double sheetSide = 0, const QString &alt = QString());
    bool pictureClip(QByteArray bytes, const QString &name, int rasterSide, double sheetSide, const QString &alt, crunch::ObjectClip *made);
    // Insert > Online Pictures: the pane (null until it was first asked for); a picture downloaded to `path` put on the sheet with its title as alt text and, when `credit` is not empty, a
    // credit line under it, as one step.
    OnlinePicturesPane *onlinePictures() const { return m_online; }
    void showOnlinePictures();
    bool insertOnlinePicture(const QString &path, const QString &title, const QString &credit);
    bool insertShape(const QString &preset);
    bool insertTextBox();
    // Insert > Draw Text Box: the next drag on the sheet draws the box (the sheet's pointer is a cross, Esc and any other command put it down); drawTextBox puts it in, as one step of Undo.
    void armTextBoxDraw();
    bool drawTextBox(const QRectF &box);
    // The way the words of the picked text box run (false when the picked object is none), and Shape Format > Text Direction: patches only the body's vert, as one step of Undo (false, and no step, when
    // the object is no text box or already runs so).
    bool pickedTextBoxDirection(jp::TextDirection *direction);
    bool setTextBoxDirection(jp::TextDirection direction);
    // Shape Format > Text Options: how the words of the picked shape or text box sit in it (up and down, fit, wrap, margins, columns). pickedTextOptions says them (false when the picked object is no shape that
    // holds words); setTextOptions patches only the body properties that differ, as one step of Undo (false, and no step, when none do); editTextOptions asks with the shared box.
    bool pickedTextOptions(jp::office::TextBodyOptions *options);
    bool setTextOptions(const jp::office::TextBodyOptions &options);
    void editTextOptions();
    // Insert > Form Controls: a control of the kind at the cell with the cursor (one step of Undo). Format Control: the cell, range, and limits of a control of the layer (the ids of controls start
    // at crunch::kControlIdBase); a click's result is carried out as one step (a cell typed, or the controls' own states).
    bool insertFormControl(jp::office::sheet::ControlKind kind);
    Q_INVOKABLE bool setControlProperties(int id, const QString &link, const QString &range, int min, int max, int inc, int page, bool checked);
    Q_INVOKABLE void formatControlDialog(int id);
    void carryOutControl(const crunch::ControlOperation &op);
    // Insert > Text Art: the words "Your Text Here" in a style of the shared gallery, bent into the style's warp, as a shape of the drawing; the picked one's words (the box that asks stands in
    // for the dialog: tests), style, and warp are changed, each as one step.
    bool insertTextArt(const QString &styleId);
    bool pickedIsTextArt();
    bool editTextArtText();
    bool setTextArtStyle(const QString &styleId);
    bool setTextArtWarp(const QString &transform);
    bool setShapeTextEffects(const std::function<void(jp::TextEffects &)> &change);   // Shape Format > Text Effects (the shared menu): every letter of the picked shape's words, one step
    void setTextArtAsker(const std::function<bool(jp::TextArtItem *)> &asker) { m_textArtAsker = asker; }
    // Insert > Equation: an equation typed in a line (the model and the editor the other programs have) goes on the sheet as an object, one step of Undo; the picked equation is changed to
    // another line (also one step).
    bool insertEquation(const QString &linear);
    bool editEquation(int id, const QString &linear);
    // The same for an equation that is markup already (typed in any format, as the dialog makes it).
    bool insertEquationMarkup(const QByteArray &markup);
    bool editEquationMarkup(int id, const QByteArray &markup);
    // Format of the picked picture, shape, or text box (each is one step: the object is made again with the change). The words in a shape: the box that asks stands in for the dialog (tests).
    struct ShapeTextChoices {
        QString text;
        int horizontal = 0, vertical = 0;   // 0 left, top; 1 center, middle; 2 right, bottom
        bool bold = false, wrap = true;
        int sizePoints = 11;
        QString colorHex;   // 6 hex digits, empty for the shape's own
        bool operator==(const ShapeTextChoices &o) const
        {
            return text == o.text && horizontal == o.horizontal && vertical == o.vertical && bold == o.bold && wrap == o.wrap && sizePoints == o.sizePoints && colorHex == o.colorHex;
        }
    };
    // The most that finding which words of a shape are still the same may cost for one edit in the box, over all its lines: pairs of words, and letters (and how many pairs were compared, for a test).
    static constexpr qint64 kShapeTextWordPairs = 4000000, kShapeTextLetters = 16000000;
    static qint64 shapeTextPairsForTest();
    jp::ShapeTextEdit *shapeEditor() const { return m_shapeEditor; }
    bool editingShapeText() const { return m_shapeEditor != nullptr; }
    void setShapeTextAsker(const std::function<bool(ShapeTextChoices *)> &asker) { m_shapeTextAsker = asker; }
    bool setObjectFill(const QColor &color, bool none);
    bool setObjectFill(const ColorRef &c);      // (a picked color: a color of the theme stays one)
    bool setObjectOutline(const ColorRef &c);
    QString objectColorText(const ColorRef &c) const;
    bool applyShapeStyle(int row, int slot);   // Shape Format > Shape Styles: a look of the shared gallery (fill, outline, and shadow), one step
    void enableShapeStyles(bool on);
    bool setObjectOutline(const QColor &color, bool none);
    bool setObjectOutlineStyle(double weightPoints, const QString &dash);
    bool rotateObject(int quarterTurns, bool flipH, bool flipV);
    bool cropObject(int width, int height);
    // Crop With Handles: the handles show on the picked picture (ObjectPicker::setCrop), and each drag of one is a step (applyCropDrag).
    bool startCropDrag();
    bool applyCropDrag(int id, const jp::CropShares &shares, const QRectF &frame);
    bool fillOrFitObject(bool fill);
    bool cropObjectToShape(const QString &shapeId);
    // Picture Format > Picture Styles, Picture Effects, Change Picture, and Reset Picture on the picked picture; each is one step of Undo (the picture is made again with its place, name, and order).
    // A style is a number of the shared gallery (core/picturestyles.h); `change` sets the effects from what they are; Reset Picture also takes the crop off, and with `andSize` the picture is
    // the size its file has (a pixel is a unit). Change Picture keeps the size and the crop of a picture of the same proportions and the look of any.
    bool applyPictureStyle(int style);
    bool setPictureEffects(const std::function<void(jp::Effects &)> &change);
    bool setShapeEffects(const std::function<void(jp::Effects &)> &change);   // Shape Format > Shape Effects (the shared menu): the picked shape's or text box's effects, one step
    bool resetPicture(bool andSize);
    bool changePictureFromFile(const QString &path);
    bool changePictureFromClipboard();
    bool changePictureTo(const QByteArray &bytes, const QString &name);
    // Compress Pictures with the choices made (no box): the pictures of the sheet, or the picked ones, made smaller for `ppi` pixels to the inch, as one step of Undo; the bytes saved.
    qint64 compressPictures(double ppi, bool all, bool deleteCropped, QString *problems = nullptr);
    // (`problems`, when given, is set to the words that say how many pictures were left out for a reason, and why.)
    bool setObjectText(const ShapeTextChoices &choices);
    void insertChartDialog();
    void recommendedChartsDialog();
    // The dialogs, made but not shown, for whoever shows them (the window runs them; a tool takes pictures of them). Null if there is nothing for them to work on.
    QDialog *makeInsertChartDialog();
    QDialog *makeRecommendedChartsDialog();   // null when the cells suit no chart
    QDialog *makeSelectDataDialog();
    QDialog *makeChangeTypeDialog();
    bool moveObject(int id, const jp::office::sheet::DrawingAnchor &anchor);
    bool changePickedChart(const QString &text, const std::function<void(jp::office::Chart *)> &change);
    void selectDataDialog();
    // A picture of a chart of the kind from the cells selected (a part of them), at a size in pixels; null if there is nothing to chart.
    QImage chartPreviewImage(jp::office::sheet::ChartKind kind, int inRows, const QSize &pixels);
    void changeChartTypeDialog();
    void propertiesDialog();
    // The picked object, or -1.
    int pickedObject() const;
    // The objects picked together (Shift or Ctrl and a click, or a box drawn with Select Objects on), or the one picked: back to front. And Group, Ungroup, and Align for them (each one step of
    // Undo; false, with nothing changed, when the objects can't). `how` is a crunch::ObjectAlign.
    std::vector<int> pickedObjects() const;
    void pickObjects(const std::vector<int> &ids);
    void setSelectObjectsMode(bool on);
    bool groupObjects();
    bool ungroupObjects();
    bool alignObjects(crunch::ObjectAlign how);
    jp::ObjectPicker *objectPicker() const { return m_picker; }
    // The chart buttons beside the picked chart (the elements, the looks), and what the context menu of an object has; for tests.
    QToolButton *chartElementsButton() const { return m_chartButtons ? m_chartButtons->elements() : nullptr; }
    QToolButton *chartLooksButton() const { return m_chartButtons ? m_chartButtons->looks() : nullptr; }
    QToolButton *chartFiltersButton() const { return m_chartButtons ? m_chartButtons->filters() : nullptr; }
    // Chart Filters: the series of the picked chart (those drawn, then those filtered out), and whether each is drawn. A filtered series is left out of the drawing; the file keeps it as a series like the others (so it shows again
    // when the file is opened); the last one drawn can't be filtered out.
    struct ChartFilterEntry {
        QString name;
        bool shown = true;
    };
    QVector<ChartFilterEntry> chartFilterEntries() const;
    bool setChartSeriesShown(int entry, bool shown);
    QMenu *buildObjectMenu(int id, QWidget *owner);
    QMenu *buildChartElementsMenu(QWidget *owner);
    QMenu *buildChartLooksMenu(QWidget *owner);
    QMenu *buildChartFiltersMenu(QWidget *owner);
    // Cut, Copy, and Paste of the picked object (a chart), within this workbook and between workbooks.
    bool copyObject(bool cut);
    bool pasteObject();
    // Puts the picked object in front of or behind the others (+1 forward, -1 backward, 2 to the front, -2 to the back).
    bool reorderObject(int how);

    // Objects of other apps (Insert > Object, Paste Special, the list in File > Info): an embedded object is kept as its package with its picture (core/sheetembeds.h), shown at its place on the
    // sheet, and written as an embedded object of the file. The program that edits one is the window's own EmbeddedEdit (tests give it an opener of their own); the box that asks where an
    // object comes from is the shared one unless this stands in for it (tests).
    jp::EmbeddedEdit *objectEditor();
    void setObjectSourceAsker(const std::function<bool(jp::objects::Source, bool, jp::objects::SourceChoice *)> &asker) { m_objectAsker = asker; }
    bool insertObjectFrom(jp::objects::Source source, const QString &path, const QString &detail);
    bool insertObjectFromCopy();
    void insertObjectFromAsk(jp::objects::Source source);
    // Opens the object in the app that made it (false, with the reason in the status bar, for an object of another program or when that app is not there).
    bool editObject(int sheet, int id);
    void showObjects();
    void createObjectActions();   // crunchwindow_embeds.cpp
    void objectSaved(int editId, const QByteArray &part, const QByteArray &png, bool stale);
    // Puts an object on the sheet at the cursor (or at the place the anchor gives), as one step of Undo.
    int placeObject(const jp::office::ole::EmbeddedObject &object, const QString &step, const jp::office::sheet::DrawingAnchor *at = nullptr);
    bool copyEmbed(int id, bool cut);
    bool pasteEmbed();

private:
    void createChartActions();
    void createInsertObjectActions();
    void createControlActions();
    void connectControls();
    void createArrangeActions();
    void updateArrangeActions();
    void createDrawBorderActions();
    void startDrawBorder(int mode);
    void endDrawBorder();
    bool drawBorderEvent(QObject *o, QEvent *e);
    int m_drawBorder = 0;   // the border being drawn: 1 the outside, 2 all the lines, 3 erasing; 0 none
    qint64 m_drawFromRow = -1, m_drawFromCol = -1;
    void insertPicture();
    bool placeObjectClip(const crunch::ObjectClip &clip, const QString &stepText, const jp::office::sheet::DrawingAnchor *at = nullptr, int order = -1, const crunch::ObjectState *keep = nullptr);
    // `forId`: the object to change, when it is not the one that is picked (the words typed in a shape are put in it whatever is picked by then).
    // `withClip` (if set) is called with the copy of the object before `edit` is: it may change the copy's pictures (Change Picture puts the new one in).
    bool restyleObject(const QString &stepText, const std::function<bool(QDomElement &, jp::grid::ObjectBox *)> &edit, bool pictureOnly = false, int forId = -1,
                       const std::function<void(crunch::ObjectClip &)> &withClip = {});
    void editObjectText();
    // The words of the picked shape or text box are typed in place, in the shared editor over the shape (F2 or Enter, a double click, or a character typed with the shape picked): Esc, or a click
    // elsewhere, puts them in the shape, one step that undoes, with every look they were given. `typed` goes after the words.
    bool beginShapeTextEdit(int id, const QString &typed = QString());
    void endShapeTextEdit(bool keep = true);
    void focusText();
    // The look of the words being typed in a shape, on the ribbon's buttons and boxes.
    void reflectShapeEditor();
    void growShapeWithWords(bool force = false);   // (the words typed in a shape that fits them changed its height: the shape on the sheet is sized to them at once, and goes into Undo with the words when the edit ends; `force` measures them though their height is the same)
    void compressPicturesDialog();
    void insertEquationDialog();
    void equationDialog(const QString &pick);   // Insert or Edit Equation, with what a button of the Equation tab puts in the line
    void createEquationTabActions();
    void showSelectionPane();
    void setObjectsHidden(const std::vector<int> &ids, bool hidden);
    QPointer<SelectionPane> m_selectionPane;
    void createObjectFormatActions();
    void createTextArtActions();
    void textArtRibbonParts(RibbonParts &parts);
    void objectFormatRibbonParts(RibbonParts &parts);
    std::function<bool(ShapeTextChoices *)> m_shapeTextAsker;
    jp::ShapeTextEdit *m_shapeEditor = nullptr;
    int m_shapeEditorId = -1;
    bool m_shapeGrows = false, m_growingShape = false;
    QSizeF m_shapeWordsSize;
    bool m_shapeTextRefused = false;   // the last start of an edit was refused with a notice (the key that asked is taken, not passed on to the cells)
    std::function<bool(jp::TextArtItem *)> m_textArtAsker;
    void chartRibbonParts(RibbonParts &parts);
    void functionRibbonParts(RibbonParts &parts);
    void fillFunctionMenu(QMenu *menu, const QList<crunch::FunctionCategory> &kinds);
    void rememberFunction(const QString &name);   // (the function menus of the Formulas tab: crunchwindow_function.cpp)
    SelectDataRequest selectDataRequest(int id);
    void updateChartState();
    void placeChartButtons();
    bool chartPlanFor(jp::office::sheet::ChartKind kind, int inRows, jp::office::sheet::ChartPlan *plan, bool forPreview = false);
    jp::office::sheet::DrawingAnchor newObjectAnchor(double width, double height);
    void objectContextMenu(int id, const QPoint &global);
    QPointer<QMenu> m_objectMenu;   // the right-click menu of an object, while it is up
    std::function<bool(InsertChartChoice *)> m_insertChartAsker;
    std::function<bool(const QVector<jp::office::sheet::ChartKind> &, InsertChartChoice *)> m_recommendedAsker;
    std::function<QString()> m_picturePicker;
    std::function<bool(const SelectDataRequest &, jp::office::Chart *)> m_selectDataAsker;
    std::function<bool(const QStringList &, const QVector<jp::office::sheet::SeriesKind> &, QVector<jp::office::sheet::SeriesKind> *)> m_changeTypeAsker;
    std::function<bool(const ObjectProperties &, ObjectProperties *)> m_propertiesAsker;
    QString m_workbookId;   // which workbook this is, among all that are open in any program: random for each one opened (what a copy says it came from)
    jp::office::sheet::CellRange m_previewBlock;   // the block of cells the pictures of the New Chart dialog are drawn from, found once for all of them
    // (the chart editor that every app shares: app/chartdesign.h; these are what it asks of this window)
    QWidget *chartParent() override;
    bool chartNow(jp::office::Chart *out) override;
    QString chartId() override;
    jp::office::Theme chartTheme() override;
    bool changeChart(const QString &label, const std::function<void(jp::office::Chart *)> &edit) override;
    void chartNotice(const QString &title, const QString &text, bool warning) override;
    bool askChartText(const QString &caption, const QString &prompt, QString *text, bool lines = false) override;
    bool chartHasCells() const override { return true; }
    bool chartKeepsDataTable() const override { return !isOpenDocumentPath(m_path); }
    QString chartCellRef(const QString &typed, bool oneCell, const QString &caption) override;
    void chartReadCells(jp::office::Chart *chart) override;
    ChartDesign *m_design = nullptr;
    ChartButtons *m_chartButtons = nullptr;
    QTimer m_chartButtonsTimer;
    QStringList m_chartActions;

    grid::GridView *m_view = nullptr;
    Ribbon *m_ribbon = nullptr;
    CrunchFileScreen *m_fileScreen = nullptr;
    HelpView *m_help = nullptr;
    QDockWidget *m_helpDock = nullptr;
    QDockWidget *m_onlineDock = nullptr;
    OnlinePicturesPane *m_online = nullptr;
    QLineEdit *m_nameBox = nullptr, *m_formulaBar = nullptr;
    QWidget *m_formulaRow = nullptr;
    // The expanded formula bar (crunchwindow_formulabar.cpp): a box of several lines in the place of the one-line bar, which stays as the model (hidden), the two kept the same.
    QPlainTextEdit *m_formulaBox = nullptr;
    QToolButton *m_expandButton = nullptr;
    bool m_syncingBox = false, m_boxLooked = false;
    void buildExpandedFormulaBar(QHBoxLayout *row);
    bool boxKey(QKeyEvent *key);
    crunch::SheetTabBar *m_tabs = nullptr;
    bool m_undoForgotBySave = false;   // the last save forgot steps of a delete (Undo is grey for that, and says so)
    QLabel *m_status = nullptr, *m_stats = nullptr, *m_zoomLabel = nullptr, *m_filterCount = nullptr;
    QSlider *m_zoomSlider = nullptr;
    QHash<QString, QAction *> m_actions;
    QString m_ribbonErrors;
    QString m_path;
    QTimer m_recoverTimer;
    QString m_recoveryCopy;      // this window's automatic recovery copy, if written
    QString m_recoveredFrom;     // a recovered workbook's original file, for the sidecar of its next copy
    quint64 m_serial = 0;
    bool m_recoveryNoted = false, m_recovering = false, m_recoveryFailNoted = false;
    quint64 m_recoveryGeneration = 0;                       // raised when a copy being made stops being the workbook's (a save, a close, a new workbook, a password)
    std::array<qint64, 4> m_recoveryStamp{-1, -1, -1, -1};  // what the workbook was when the last copy was begun (changes sent, undo index and count, protection)
    double m_recoveryCopyMs = 0;                            // what the last copy of the workbook object took on the window's thread, in milliseconds (for tests)
    QString m_recoveryJobCopy;                              // the file the copy being made is written to
    QPointer<QThread> m_recoveryThread;
    std::shared_ptr<std::atomic<bool>> m_recoveryCancel;
    std::function<void(const void *)> m_recoveryHook;
    std::optional<jp::recovery::Recovered> m_recoveredCopy;   // the copy this window was opened from, discarded once its own copy is written
    void dropRecoveryCopy();
    void recoveryFinished(bool ok, const QString &copy, quint64 generation, const QString &error);
    void invalidateRecovery();
    void createRecovery();
    SlicerPane *m_slicerPane = nullptr;
    QDockWidget *m_slicerDock = nullptr;
    QPointer<CommentThreadsPane> m_commentsPane;   // (the pane and its dock are children of the window: they go with it, and a signal that arrives as it goes finds them gone)
    QPointer<QDockWidget> m_commentsDock;
    const void *m_commentsSession = nullptr;   // what the cards were made from: the session, the sheet, and the notes' generation
    int m_commentsSheet = -3;
    quint64 m_commentsGeneration = 0;
    bool m_slicerFilling = false;
    quintptr m_slicersStamp = 0;   // the pivot tables as the pane last showed the slicers of
    int m_slicerFills = 0;
    quintptr m_slicerLooksStamp = 0;   // the pivot tables as the slicers on the sheet were last drawn from
    QString m_saveFileName;   // the file name of the save being made (a pivot chart's name in the file has it)
    QString m_untitled;       // the name of a workbook that has no file yet ("Book1")
    bool m_blank = false;     // the workbook is a new one (made by newBlank) that has not been saved
    bool m_closeIfOpenFails = false;   // the window was made only to hold one file: if the file can't be read, the window goes
    QString m_pendingTyping;           // what was typed before a new workbook was ready: the entry begins with it when it is
    QString m_originalPath;   // the file a converted workbook was read from, kept after the first save moves m_path to the .xlsx
    // the workbook, as it is read
    crunch::WorkbookLoader m_loader;
    std::shared_ptr<crunch::LoadedBook> m_loaded;
    bool m_barcodeSyncPending = false, m_barcodeQueueBuilt = false, m_barcodeRescan = false, m_barcodeLimited = false;
    std::vector<std::pair<int, int>> m_barcodeQueue;   // the linked barcodes still to be made again (sheet, id)
    qint64 m_barcodeTries = 0, m_longestBarcodeTurn = 0, m_barcodeFailuresTold = 0;
    int m_mostBarcodeSwapsInATurn = 0, m_barcodeTurns = 0;   // (tests: the work of a turn is bounded by count, not only by the clock)
    // shape linked to a cell (v1-shapelink)
public:
    // With a shape or text box picked, the formula bar shows its link (=Sheet1!$B$2, or nothing) and takes =A1, =Sheet2!B3, a name, or nothing (removes the link); as one step of Undo.
    bool linkPickedShape(const QString &entry);
    QString shapeLinkBarText() const { return m_linkBarId >= 0 ? m_formulaFull : QString(); }
private:
    void showObjectLink();
    bool linkBarKey(QKeyEvent *key);
    int m_linkBarId = -1;       // the shape whose link the formula bar shows (-1: the bar shows the cell)
    bool m_linkTyping = false;  // an entry is being typed in the bar for that shape
    QHash<quint64, QString> m_barcodeFailed;           // by barcode: the text of its cell that it could not be made from
    bool m_linkActionsStale = false;   // Open Link was worked out without reading the cell (the worker could not be held): worked out again when a calculation ends
    bool m_loading = false, m_calculating = false, m_haveFirstScreen = false, m_haveCalc = false;
    std::shared_ptr<void> m_compatWorker;                         // the worker of the check Check Compatibility is running (one at a time; letting go of it waits for it)
    std::shared_ptr<std::atomic<bool>> m_compatCancel;            // its flag to stop
    qint64 m_compatStarted = 0;
    qint64 m_changesNoted = 0;             // the changes the worker has been sent that the window has taken note of (WorkbookLoader::changesMade)
    bool m_linksFromRecovery = false;      // opened from a copy a crash left: its links are never asked about or read at open
    bool m_skipLinksOnOpen = false;        // a workbook this program made for sheets from another (its links are the ones it made itself: the first look at them asks nothing)
    bool m_linksOnOpenPending = false;     // the links of a file that was just opened are looked at once its calculation is done
    bool m_refreshOnOpenPending = false;   // pivot tables that say so are read again once the calculation of a file that was just opened is done
    QString m_defaultUntitled;                   // the name newBlank gave a workbook with no file ("Book1"): a workbook still under it has no name of its own yet
    int m_sheet = -1;                            // the sheet in the grid, by its place in the workbook
    QVector<int> m_tabSheets;                    // the workbook's place of each tab
    QHash<int, grid::GridView::ViewState> m_views;   // what was done in each sheet, kept when another is shown
    bool m_switchingTabs = false;
    // what an empty window shows
    jp::office::sheet::Sheet m_emptySheet;
    jp::office::sheet::Styles m_emptyStyles;
    jp::office::sheet::SharedStrings m_emptyStrings;
    // a copy of a large selection, made a few milliseconds at a time
    std::unique_ptr<grid::TextWalk> m_copy;
    QTimer m_copyTimer;
    // the values the calculation (on the worker) has told
    jp::grid::ValueStore m_values;
    qint64 m_longestBatchMicros = 0, m_batches = 0, m_longestBatchItems = 0, m_workerCpuMicros = 0;
    std::function<void(const QString &, const QString &)> m_notifier;
    std::function<bool(const QUrl &)> m_urlOpener;
    QString m_loadProblem;
    // editing
    std::unique_ptr<crunch::EditSession> m_session;
    CellEditor *m_cellEditor = nullptr;
    // mini toolbar (v1-cellmini)
    void createMiniToolbar();
    QFrame *makeMiniBar(bool inCells, QWidget *parent);
    void addMiniToolbarTo(QMenu *menu);
    void updateMiniToolbar(bool show);
    void refreshMiniBar(QFrame *bar);
    QMenu *newCellMenu();
    QPointer<QFrame> m_miniText;
    QPointer<QFrame> m_miniCells;   // the bar of the cell menu: made once, and lent to each menu
    QPointer<QMenu> m_cellMenu;
    int m_miniCellsBuilt = 0;
    // The bindings between the session and the grid, the entry line, the formula bar, and the name box are the controller's (libs/shell/sheetedit/sheetcontroller.h), the same a hosted grid uses; these name what it holds.
    crunch::SheetController m_ctl;
    crunch::SheetController::EditState &m_edit = m_ctl.edit();
    bool &m_syncingEditors = m_ctl.syncingEditors(), &m_undoing = m_ctl.undoing(), &m_finishing = m_ctl.finishing();
    EnterMove &m_enterMove = m_ctl.enterMove();
    bool m_autoComplete = true;
    bool m_editInCell = true;
    int m_fixedDecimals = 0;
    QString m_autoTyped;           // what was typed in the entry so far, without the rest AutoComplete offered
    QStringList m_autoColumn;      // the texts next to the cell in its column (made when the first is wanted)
    bool m_autoColumnKnown = false;
    void autoCompleteEntry(const QString &text);
    QPointer<QToolButton> m_fillOptions;
    qint64 &m_tabOriginCol = m_ctl.tabOriginCol(), &m_tabRow = m_ctl.tabRow();   // where a run of Tabs began (Enter then goes back to that column)
    // saving
    bool m_saving = false, m_closeAfterSave = false, m_closing = false;
    bool m_hiddenOnPurpose = false;   // Hide Window took it off the screen (and Unhide Window will put it back)
    std::function<bool(int)> m_styleMergeAsker;
    std::function<int(const QStringList &)> m_windowPicker;   // Unhide Window with several hidden: which one (a test answers here)
    bool m_secondView = false;   // (View > New Window: this window opens the file another window has, for reading)
    QPointer<CrunchWindow> m_sidePartner;
    QMetaObject::Connection m_sideScroll[4];
    bool m_syncScroll = true;
    bool m_reopening = false;   // (going back to a version: the workbook's file is read again in this window)
    QPointer<QThread> m_saveThread;
    QString m_saveAfterCalculation;
    int m_trialMacros = 0;                 // Goal Seek or Scenario Summary has an undo step open and puts trial values in the cells
    QString m_saveAfterTrial;              // a save that was asked for meanwhile waits for it to end
    bool m_copyAfterTrial = false;
    void resumeSaveAfterTrial();
    // (the repaired package is kept in a file that goes with this object, whatever ends the open: the read, a failed read, another open, or the window)
    std::unique_ptr<QTemporaryFile> m_repairTemp;
    QString m_lastRepairFile;   // the name of the last one, for a test
    QString m_repairFile, m_repairName, m_repairNote;   // a file being opened with Open and Repair: the repaired package kept in a file for the reader, the original's name, and what was left out
    bool m_openAsCopy = false;             // the file being read is opened as a copy: when it is read, the workbook has no file of its own
    bool m_copyAfterCalculation = false;   // what waits for the calculation is a copy, not a save
    QPointer<QObject> m_csvRun;   // a .csv being written
    void onCopyMade(bool ok, const QString &message, const QString &path, const QByteArray &bytes, const QStringList &notKept, const QStringList &trimmed);
    std::function<Answer(const QString &, const QString &)> m_asker;
    std::function<ChangedAnswer(const QString &)> m_changedAsker;
    std::function<LossAnswer(const QString &, const QString &)> m_lossAsker;
    LossAnswer askBeforeLosing(const QString &title, const QString &text, const QString &goLabel = QString(), const QString &otherLabel = QString(), bool defaultIsOther = true);
    std::function<bool(SeriesRequest *)> m_seriesAsker;
    std::function<QString(const QString &, const QString &)> m_savePicker;
    QString m_pickedFilter;
    // Whether the file at the window's path is not what was read (or last written): another program changed it.
    bool fileChangedOnDisk() const;
    // The window that has the file open (or is reading it), if any.
    static CrunchWindow *windowWith(const QString &path);
    // ---- notes and links (crunchwindow_notes.cpp)
    void createNoteActions();
    void connectAnchors();
    void refreshAnchors();
    void updateNoteActions();
    void editNote();
    void deleteSelectedNotes();
    void toggleNoteShown();
    void showAllNotes();
    void goToNote(bool next);
    void noteBoxDragged(qint64 row, qint64 col, const QRect &box);
    void moveSizeNote();
    void resetNoteSize();
    void noteKeysChanged(grid::GridView::NoteKeys what);
    void setSheetAccessibleText();
    // ---- comments: threads (crunchwindow_comments.cpp)
    void createCommentActions();
    void updateCommentActions();
    bool askCommentText(const QString &title, const QString &where, QString *text, const QString &initial = QString());
    void editCommentAt(quint32 row, quint32 col, int index);
    void newComment();
    void replyToThread();
    void replyToThreadAt(quint32 row, quint32 col);
    void toggleThreadResolved();
    void setThreadResolvedAt(quint32 row, quint32 col, bool resolved);
    void deleteSelectedThreads();
    void deleteThreadsAt(const std::vector<std::pair<quint32, quint32>> &cells);
    void goToComment(bool next);
    void convertNotesToComments();
    void convertCommentsToNotes();
    void showCommentsPane(bool show);
    void fillComments();
    static QString threadTipText(const jp::office::sheet::NoteInfo &note);
    void hoverCell(qint64 row, qint64 col);
    void hideHoverTip();
    void showHoverTip();
    QString hoverTipText(bool *isNote) const;
    void insertLink();
    void removeSelectedLinks(bool withLook = false);
    void followSelectedLink();
    void followLinkAt(quint32 row, quint32 col);
    bool formulaLinkAt(quint32 row, quint32 col, jp::office::sheet::LinkSpec *out, bool *unread = nullptr);   // a cell whose formula is HYPERLINK with the address typed in
    void goToPlace(const QString &place);
    void cellClicked(qint64 row, qint64 col, Qt::KeyboardModifiers modifiers);
    bool openAddress(const QUrl &url);
    // ---- opening a text file of values (crunchwindow_text.cpp)
    bool askTextImport(const QString &path, std::shared_ptr<const jp::office::sheet::CsvImport> *chosen);
    // A file that needs a password (or was given a wrong one): asks for it, and reads the file again with it (false: the person cancelled, and the open ends).
    bool askFilePasswordAgain(bool wrong);
    // "Protect with Password": the password the workbook is saved with (asked twice), or none (removed). It is kept in memory while the workbook is open, and wiped when it is closed.
    void protectWithPassword();
    void forgetFilePassword();
    bool m_promptForText = false, m_forceTextPrompt = false;
    qint64 m_lastImportFields = 0;
    std::shared_ptr<const jp::office::sheet::CsvImport> m_textImport;
    // ---- automatic row heights (crunchwindow_autoheight.cpp)
    void scheduleAutoHeights();
    void stepAutoHeights();
public:
    // How many slices the measuring of the rows has taken, and the most rows measured in one (for tests: a slice is charged by the work it does, so a row of very long text takes one alone).
    int autoHeightSlices() const { return m_autoHeights.slices(); }
    int mostRowsMeasuredInASlice() const { return m_autoHeights.mostRowsInASlice(); }
private:
    void noteRowsChanged(int sheet, const std::vector<jp::grid::ValueStore::Item> &cells);
    void noteWidthsChanged(int sheet);
    void noteRowsMoved(const jp::office::sheet::StructEdit &edit);
    jp::crunch::AutoRowHeights m_autoHeights;                           // (the work is shared with a hosted pane: libs/shell/sheetedit/autoheights.h)
    QTimer m_autoTimer;
    // ---- protection (crunchwindow_protect.cpp)
    void createProtectActions();
    void connectProtection();
    void updateProtectActions();
    void protectSheet();
    void protectWorkbook();
    void allowEditRanges();
    QLabel *m_finalNote = nullptr;                       // (on the status bar while the workbook is marked as final and read-only)
    bool m_readOnlyByChoice = false;                     // (this window is read-only only because the workbook is set to always open that way)
    bool m_personalInfoRemoved = false;                  // (Inspect took the personal information out: saving does not put the name of the person back)
    std::optional<office::PackageProps> m_editedProps;   // properties a person edited, written at the next save
    OpenHow m_openHow = OpenHow::Normal;                 // how the file being read was asked for
    QString m_filePassword, m_pendingPassword;
    write::VersionKey m_versions;   // what the versions kept for the file are protected with (they follow a new password when the file is saved)
    bool m_fileProtected = false;      // the workbook is written protected with a password (m_filePassword; empty: the password every program knows)
    bool m_diskProtected = false;      // the file on disk is protected: what it holds is not what the package's bytes are
    QByteArray m_diskDigest;           // the digest of the protected file's bytes as this program last read or wrote them
    std::shared_ptr<QByteArray> m_savedDigest;   // what the save that is going writes (the thread fills it)
    bool m_protectionChanged = false;
    bool hasUserPassword() const { return m_fileProtected && !m_filePassword.isEmpty(); }   // (a file protected only with the password every program knows has none of a person's)  // a password was set or removed since the last save: that is a change to save
    void guardSelection();
    void askPassword(const QString &what, const jp::office::sheet::PasswordHash &hash, const std::function<void()> &onRight);
    void hashPassword(const QString &typed, const std::function<void(const jp::office::sheet::PasswordHash &)> &done);
    struct PasswordJob;
    void runPasswordJob(const QString &text, const std::function<int(const std::atomic<bool> *)> &work, const std::function<void(int)> &done);
    void stopPasswordJob();
    std::shared_ptr<PasswordJob> m_passwordJob;
    void undoRedoNow(bool redo);
    void runRepeat();
    void updateRepeatActions();
    QMenu *buildHistoryMenu(QWidget *owner, bool redo);
    void stepThroughHistory(bool redo, int count);
    jp::RepeatCommand *m_repeat = nullptr;
    quint64 m_documentCounter = 0;   // (the token Repeat knows the workbook by: a new one for each session made or closed)
    QAction *m_repeatCtrlY = nullptr;
    grid::Selection m_lastSelectable;
    bool m_revertingSelection = false;
    AnchorHooks m_anchorHooks;
    QTimer m_hoverTimer;
    QPointer<QWidget> m_notePopup;
    bool m_hoverTipShown = false;
    QString m_formulaFull;    // what the cell with the cursor holds, whole (the formula bar shows a part of a long text until it has the focus)
};

} // namespace jp
