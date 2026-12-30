#include "app/trust.h"
#include "app/commandsearch.h"
#include "core/invalidcells.h"
#include "app/objectpicker.h"
#include "app/sortdialog.h"
#include "grid/pagelayoutview.h"
#include "app/keymap.h"
#include "app/ribboncustom.h"
#include "app/crunchwindow.h"
#include "sheetedit/clipdata.h"
#include "app/saveoptions.h"
#include "app/help.h"
#include "core/startuptrace.h"

#include "core/fixeddecimals.h"
#include <QInputMethodEvent>
#include "app/functionargumentsdialog.h"
#include "app/pivotpane.h"
#include "app/slicerpane.h"
#include "app/plaintext.h"
#include "app/zoombox.h"

#include "core/printjob.h"
#include <QPrinter>

#include "app/crunchfilescreen.h"
#include "app/crunchinfo.h"
#include "app/editor.h"
#include "app/icons.h"
#include "app/keytips.h"
#include "app/optionsdialog.h"
#include "app/otherformats.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "app/privacy.h"
#include "app/settings.h"
#include "app/i18n.h"
#include "sheet/fnnames.h"
#include "app/sheettabs.h"
#include "app/telemetry.h"
#include "app/widgets.h"
#include "core/sheetobjects.h"
#include "core/appinfo.h"
#include "sheet/cellref.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QColorDialog>
#include <QPushButton>
#include <QSpinBox>
#include <array>
#include <QPlainTextEdit>
#include <QPointer>
#include <QAction>
#include <QDockWidget>
#include <QApplication>
#include <QTimer>
#include <QClipboard>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QDoubleValidator>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QRegularExpression>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QToolButton>
#include <QUndoStack>
#include <QThread>
#include <QVBoxLayout>

#include <cmath>

namespace jp {

namespace {
int s_untitledCount = 0;

// The status bar's sentence: a sentence longer than the room it has is cut with "..." at its end and is whole in the label's tooltip.
class StatusLabel : public QLabel {
public:
    using QLabel::QLabel;
    void refreshTip() { setToolTip(fontMetrics().horizontalAdvance(text()) > contentsRect().width() ? plainToolTip(text()) : QString()); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setPen(palette().color(QPalette::WindowText));
        const QRect r = contentsRect();
        p.drawText(r, int(alignment()) | Qt::TextSingleLine, fontMetrics().elidedText(text(), Qt::ElideRight, r.width()));
    }
    void resizeEvent(QResizeEvent *e) override
    {
        QLabel::resizeEvent(e);
        refreshTip();
    }
};
}

namespace {
QList<CrunchWindow *> &openWindows()
{
    static QList<CrunchWindow *> windows;
    return windows;
}
} // namespace

CrunchWindow *CrunchWindow::windowWith(const QString &path)
{
    const QString wanted = QFileInfo(path).canonicalFilePath();
    if (wanted.isEmpty()) return nullptr;
    for (CrunchWindow *w : openWindows())
        if (!w->m_path.isEmpty() && (w->m_loaded || w->m_loading) && QFileInfo(w->m_path).canonicalFilePath() == wanted) return w;
    return nullptr;
}

void CrunchWindow::shareErrorRules(quint32 rules)
{
    for (CrunchWindow *w : openWindows()) {
        if (w == this || w->m_errorRules == rules) continue;
        w->m_errorRules = rules;
        w->startPatternScan();
        w->refreshCellFlags();
    }
}

QList<CrunchWindow *> CrunchWindow::crunchWindows()
{
    QList<CrunchWindow *> out;
    for (CrunchWindow *w : openWindows())
        if (w->isVisible()) out << w;
    return out;
}

QList<CrunchWindow *> CrunchWindow::hiddenWindows()
{
    QList<CrunchWindow *> out;
    for (CrunchWindow *w : openWindows())
        if (w->m_hiddenOnPurpose && !w->isVisible()) out << w;
    return out;
}

CrunchWindow::CrunchWindow(QWidget *parent) : AppWindow(parent)
{
    openWindows().append(this);
    connect(&jp::trust::ApprovalNotifier::get(), &jp::trust::ApprovalNotifier::forgotten, this, [this] { m_getDataTrusted.clear(); });   // (Forget All in Options: this window asks again too)
    AppWindow::guardQuit();
    setObjectName(QStringLiteral("crunchWindow"));
    setAcceptDrops(true);
    // (every color button of the window's ribbon offers the colors of the workbook shown, however the file or its theme changes)
    ColorButton::setSchemeSource(this, [this] { return workbookColors(); });
    setWindowIcon(drawnIcon([](QPainter *p, const QRectF &r) {
        p->setPen(Qt::NoPen);
        p->setBrush(appInfo().accent);
        p->drawRoundedRect(r.adjusted(1, 1, -1, -1), r.width() * 0.24, r.width() * 0.24);
        QFont f;
        f.setPixelSize(int(r.height() * 0.42));
        f.setWeight(QFont::DemiBold);
        p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(r, Qt::AlignCenter, appInfo().badge);
    }));
    m_emptyStyles.fonts = {jp::office::sheet::FontSpec()};
    m_emptyStyles.fills = {jp::office::sheet::FillSpec()};
    m_emptyStyles.borders = {jp::office::sheet::BorderSpec()};
    m_emptyStyles.formats = {jp::office::sheet::CellFormat()};
    m_emptyStyles.cellXfs = {0};
    m_ribbon = new Ribbon(this);
    setMenuWidget(m_ribbon);
    buildCentral();
    m_printChoices = std::make_unique<crunch::PrintChoices>();
    m_autoTimer.setSingleShot(true);
    m_autoTimer.setInterval(0);
    connect(&m_autoTimer, &QTimer::timeout, this, &CrunchWindow::stepAutoHeights);
    m_breaksTimer.setSingleShot(true);
    m_breaksTimer.setInterval(150);
    connect(&m_breaksTimer, &QTimer::timeout, this, &CrunchWindow::updatePageBreaks);
    m_breaksStepTimer.setSingleShot(true);
    m_breaksStepTimer.setInterval(0);
    connect(&m_breaksStepTimer, &QTimer::timeout, this, &CrunchWindow::stepPageBreaks);
    createActions();
    startupMark("win: before ribbon");
    buildRibbon();
    startupMark("win: ribbon built");
    KeyMap::apply(this);   // (the keys the person chose in Options > Customize)
    RibbonCustom::apply(this);   // (and the tabs and groups the person shows, hides, and adds)
    buildStatusBar();
    describeForScreenReaders(m_view);
    describeForScreenReaders(statusBar());
    m_fileScreen = new CrunchFileScreen(this);
    m_fileScreen->hide();
    connect(m_fileScreen, &CrunchFileScreen::closeRequested, this, &CrunchWindow::hideFileScreen);
    new KeyTips(this, m_ribbon, [this] { showFileScreen(); });   // Alt, F
    connect(m_ribbon, &Ribbon::fileClicked, this, [this] { showFileScreen(); });
    connect(m_ribbon, &Ribbon::leaveRequested, this, [this] { m_view->setFocus(Qt::OtherFocusReason); });
    new CommandSearchBox(this, QStringLiteral(":/crunch/cmdsearch.json"));
    connect(m_view, &grid::GridView::selectionChanged, this, &CrunchWindow::updateBars);
    connect(m_view, &grid::GridView::endModeChanged, this, [this](bool on) {
        // (End mode shows in the status bar until an arrow or another key ends it)
        if (m_edit.active || m_calculating || m_loading) return;
        setStatus(on ? tr("End") : tr("Ready"));
    });
    connect(m_view, &grid::GridView::breakMoveRequested, this, &CrunchWindow::breakLineMoved);
    connect(m_view, &grid::GridView::printEdgeRequested, this, &CrunchWindow::printEdgeMoved);
    connect(m_view, &grid::GridView::zoomChanged, this, [this](double z) {
        // (the zoom of the cells is kept with the sheet: in the view of the cells it is the sheet's zoom, in the page breaks view the zoom of that view)
        if (m_viewKind != 2 && !m_showingSheet && m_session && m_sheet >= 0) m_session->setSheetView(m_sheet, m_viewKind, int(std::lround(z * 100)));
    });
    connect(m_view, &grid::GridView::selectionChanged, &m_ctl, &crunch::SheetController::endTabRunIfLeft);
    // editing: a key that types starts an entry in the cell, F2 and a double click edit what it holds, Delete clears
    connect(m_view, &grid::GridView::typingStarted, this, [this](const QString &text) {
        // (a new workbook that is not ready yet keeps what is typed, and the entry begins with it when it is)
        if (!m_session && m_blank && m_loading) {
            m_pendingTyping += text;
            setStatus(tr("The new workbook is getting ready. It can be changed in a moment."));
            return;
        }
        beginEdit(text, CellEditor::Mode::Typing, false);
    });
    connect(m_view, &grid::GridView::editRequested, this, [this] {
        if (m_edit.active || !editingAllowed()) return;
        const grid::Selection &sel = m_view->selection();
        beginEdit(m_session->editText(m_sheet, quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol))), CellEditor::Mode::Editing, false);
    });
    connect(m_view, &grid::GridView::clearRequested, this, &CrunchWindow::clearSelection);
    connect(m_view, &grid::GridView::viewChanged, this, &CrunchWindow::placeEditor);
    connect(m_view, &grid::GridView::viewChanged, this, &CrunchWindow::scheduleAutoHeights);
    m_view->setSplitBoxes(true);
    connect(m_view, &grid::GridView::splitChanged, this, [this] { syncPanes(); });
    connect(m_view, &grid::GridView::viewChanged, this, [this] {
        if (QAction *a = m_actions.value(QStringLiteral("view.split"))) a->setChecked(m_view->isSplit());   // (the command is checked while the view is split, whatever split it)
    });
    m_view->setClickGuard([this] {
        // (a click that cannot point ends the entry on the formula's own sheet, and does no more: the cell it is over belongs to the sheet that was shown)
        const bool away = m_edit.active && m_sheet != m_edit.sheet;
        m_clickEndedEdit = m_edit.active;   // (a click on a green triangle that ends an entry belongs to the entry: showErrorMenu reads this)
        return commitEdit(CellEditor::Way::Stay) && !away;
    });
    // (a double click on a value of a pivot table shows the rows behind it, on a new sheet; F2 still edits)
    m_view->setDoubleClickGuard([this] { return showPivotDetailAtCursor(true); });
    m_view->setPointGuard([this](qint64 row, qint64 col) { return pointAtPivotCell(row, col) || pointAtTableCell(row, col); });
    m_view->setPointer([this](const grid::GridView::PointSpan &span, bool first, Qt::KeyboardModifiers modifiers) { return pointAtCells(span, first, modifiers); });
    m_view->setPointAdjuster([this](int id, const grid::GridRange &block, bool final) { adjustReference(id, block, final); });
    for (QLineEdit *line : {static_cast<QLineEdit *>(m_cellEditor), m_formulaBar}) {
        connect(line, &QLineEdit::cursorPositionChanged, this, [this] { schedulePointViews(); });
        connect(line, &QLineEdit::textChanged, this, [this] { schedulePointViews(); });
    }
    connect(m_cellEditor, &CellEditor::finished, this, [this](CellEditor::Way way) { commitEdit(way); });
    connect(m_cellEditor, &CellEditor::cancelled, this, &CrunchWindow::cancelEdit);
    connect(m_cellEditor, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (m_syncingEditors) return;
        m_syncingEditors = true;
        m_formulaBar->setText(text);
        m_syncingEditors = false;
        adjustEditRuns(text);
        autoCompleteEntry(text);
        placeEditor();
    });
    connect(m_formulaBar, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (m_syncingEditors) return;
        if (!m_edit.active && m_linkBarId >= 0 && m_linkBarId == pickedObject()) {
            m_linkTyping = true;   // (a shape's link is being typed: no cell is edited)
            return;
        }
        if (!m_edit.active) {
            beginEdit(text, CellEditor::Mode::Editing, true);
            m_cellEditor->typedElsewhere(text);
            return;
        }
        adjustEditRuns(text);
        m_syncingEditors = true;
        m_cellEditor->setText(text);
        m_cellEditor->typedElsewhere(text);
        m_syncingEditors = false;
        placeEditor();
    });
    connect(m_view, &grid::GridView::statsChanged, this, [this](const QString &text) { m_stats->setText(text); });
    connect(m_view, &grid::GridView::noticeRaised, this, [this](const QString &text) { setStatus(text); });   // (a limit that stopped a conditional format: said in the status bar)
    connect(m_view, &grid::GridView::zoomChanged, this, [this](double z) {
        placeEditor();
        m_zoomLabel->setText(QStringLiteral("%1%").arg(std::lround(z * 100)));
        const QSignalBlocker block(m_zoomSlider);
        m_zoomSlider->setValue(int(std::lround(std::log(z) / std::log(1.05))));
    });
    connect(m_view, &grid::GridView::contextMenuRequested, this, [this](const QPoint &globalPos) { showContextMenu(globalPos); });
    connect(m_view, &grid::GridView::errorCornerClicked, this, [this](qint64 row, qint64 col) { showErrorMenu(quint32(row), quint32(col)); });
    createMiniToolbar();
    connect(&m_loader, &crunch::WorkbookLoader::firstScreen, this, &CrunchWindow::onFirstScreen);
    connect(&m_loader, &crunch::WorkbookLoader::progress, this, &CrunchWindow::onProgress);
    connect(&m_loader, &crunch::WorkbookLoader::finished, this, &CrunchWindow::onFinished);
    connect(&m_loader, &crunch::WorkbookLoader::calcBatch, this, &CrunchWindow::onCalcBatch);
    m_copyTimer.setSingleShot(true);
    connect(&m_copyTimer, &QTimer::timeout, this, &CrunchWindow::copyStep);
    connect(m_tabs, &crunch::SheetTabBar::contextRequested, this, [this](int, const QPoint &global) { showTabMenu(global); });
    connect(m_tabs, &crunch::SheetTabBar::renamed, this, [this](int tab, const QString &name) {
        if (tab >= 0 && tab < m_tabSheets.size()) renameSheetTo(m_tabSheets[tab], name);
    });
    connect(m_tabs, &crunch::SheetTabBar::tabDragged, this, [this](int from, int to) { onTabMoved(from, to); });
    connect(m_tabs, &QTabBar::currentChanged, this, [this](int tab) {
        if (m_switchingTabs || m_tabs->isDragging() || tab < 0 || tab >= m_tabSheets.size()) return;
        setActiveSheet(m_tabSheets[tab]);
    });
    showBlank();
    setupObjects();
    createRecovery();
    resize(1280, 800);
    updateTitle();
    updateBars();
}

CrunchWindow::~CrunchWindow()
{
    qApp->removeEventFilter(this);   // (the filter of the File screen: off before anything it reads goes)
    if (m_quick) {
        m_quick->close();   // (a look at a choice is ended while the session is whole: its rule comes off the sheet)
        m_quick->disconnect(this);
    }
    delete m_pasteOffer;   // (the button does not call back a window that is closing)
    if (m_compatCancel) m_compatCancel->store(true);   // (a check of what a copy would lose is stopped and waited for, before anything it uses goes)
    m_compatWorker.reset();
    cancelRecovery();   // (the thread that makes a copy is waited for: it calls back into the window)
    forgetFilePassword();   // (the password the workbook is protected with is wiped with the window)
    delete m_filterPopup.data();   // (while the window is whole: its going stops the listing, which the window's own timer and run are for)
    stopPasswordJob();   // (a password being worked on is given up with the window)
    if (m_tabs) m_tabs->cancelRename();   // (a name being typed is given up with the window, not given to a window that is going)
    if (m_view) m_view->setOverlay(nullptr);   // (the objects over the cells go before the grid does)
    if (m_view) m_view->disconnect(this);   // (closing a window that is going hides it, which sends the grid focus-out: a box being moved with the keys is let go of, and the window is no longer whole to be told)
    if (m_pageView) m_pageView->setSource(nullptr);
    openWindows().removeAll(this);
    if (m_pivotDock) m_pivotDock->disconnect(this);   // (the pane going is not told to a window that is going)
    if (m_pivotPane) m_pivotPane->disconnect(this);
    if (m_slicerDock) m_slicerDock->disconnect(this);
    if (m_slicerPane) m_slicerPane->disconnect(this);
    m_slicerPane = nullptr;   // (the session's steps going tell the window: it must not fill a pane from a session that is going)
    m_slicerDock = nullptr;
    if (m_commentsDock) m_commentsDock->disconnect(this);   // (and so is the Comments pane)
    if (m_commentsPane) m_commentsPane->disconnect(this);
    m_commentsPane = nullptr;
    m_commentsDock = nullptr;
    // (the session's undo stack tells the window as its steps go: it is let go of first, and the window is not told)
    if (m_session) {
        m_session->undoStack()->disconnect(this);
        m_session->disconnect(this);
        m_ctl.setSession(nullptr, nullptr, false);   // (the controller lets go of the old session and its loader's result)
        m_session.reset();
    }
    m_sortCancel = true;
    if (m_sortThread) m_sortThread->wait();   // (the order a thread is working out is given up)
    removeRepairFile(true);   // (before the read is let go: the file of a repair is not deleted while the worker may have it open)
    m_loader.cancel();
    if (m_saveThread) m_saveThread->wait();   // (a save that is going on is finished: it ends with the file whole)
}

QAction *CrunchWindow::mk(const QString &id, const QString &text, const QString &iconName, const QKeySequence &key, const std::function<void()> &fn, bool checkable, bool enabled)
{
    auto *a = new QAction(jp::menuText(text), this);
    a->setObjectName(id);
    if (!iconName.isEmpty()) a->setIcon(icon(iconName));
    if (!key.isEmpty()) {
        a->setShortcut(key);
        a->setShortcutContext(Qt::WindowShortcut);
        a->setToolTip(jp::plainToolTip(tr("%1 (%2)").arg(jp::withoutMnemonic(text), key.toString(QKeySequence::NativeText))));
        addAction(a);
    }
    a->setCheckable(checkable);
    a->setEnabled(enabled);
    // Each command counts by its id for the usage statistics (when they're on).
    connect(a, &QAction::triggered, this, [this, fn, id, text] {
        // (the crop frame: the crop commands, Undo, Redo, and zoom belong to cropping; any other command first ends it, which keeps the crop, and then runs as usual)
        if (m_picker && m_picker->cropId() >= 0 && !id.startsWith(QLatin1String("object.crop")) && !id.startsWith(QLatin1String("zoom.")) && id != QLatin1String("edit.undo") && id != QLatin1String("edit.redo"))
            m_picker->endCrop();
        if (m_commandHookForTest && m_commandHookForTest(id)) return;
        if (isReadOnly() && !commandAllowedReadOnly(id)) {
            refuseReadOnlyChange();
            return;
        }
        if (!worksOnSeveralRanges(id) && refuseSeveralRanges(jp::withoutMnemonic(text).remove(QStringLiteral("…")))) return;
        telemetry::count(id);
        // (a note's box taken by the keys is given up by any other command)
        if (m_view && m_view->inNoteKeys() && id != QLatin1String("notes.moveSize")) m_view->endNoteKeys(false);
        // (a box being drawn is put down by any other command: one tool at a time)
        if (m_objects && id != QLatin1String("insert.textBox.draw")) m_objects->layer()->armBox(false);
        if (fn) fn();
    });
    m_actions.insert(id, a);
    KeyMap::applyLater(this, a);
    return a;
}

QAction *CrunchWindow::mkShared(const char *id, const std::function<void()> &fn, bool enabled)
{
    const crunch::SheetCommands::Spec s = m_ctl.commands()->spec(QString::fromLatin1(id));
    return mk(s.id, s.text, s.icon, s.key, fn, s.checkable, enabled);
}

// The name and description the sheet has when its keys are the usual ones (a note's box taken by the keys gives it other words for a while).
void CrunchWindow::setSheetAccessibleText()
{
    m_view->setAccessibleName(tr("Sheet"));
    m_view->setAccessibleDescription(tr("The cells of the sheet. The arrow keys move the selection; Ctrl and an arrow go to the edge of the data."));
}

QAction *CrunchWindow::act(const QString &id) const { return m_actions.value(id); }

QStringList CrunchWindow::actionIds() const
{
    QStringList ids = m_actions.keys();
    ids.sort();
    return ids;
}

// ---- the parts of the window

void CrunchWindow::buildCentral()
{
    auto *central = new QWidget(this);
    auto *v = new QVBoxLayout(central);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    // the name box and the formula bar
    m_formulaRow = new QWidget(central);
    auto *row = new QHBoxLayout(m_formulaRow);
    row->setContentsMargins(6, 4, 6, 4);
    row->setSpacing(6);
    m_nameBox = new QLineEdit(m_formulaRow);
    m_nameBox->setObjectName(QStringLiteral("nameBox"));
    m_nameBox->setFixedWidth(110);
    m_nameBox->setAccessibleName(tr("Name box"));
    m_nameBox->setAccessibleDescription(tr("The address of the selected cell. Type an address, such as C5 or A1:D10, and press Enter to go there."));
    auto *fx = new QToolButton(m_formulaRow);
    fx->setObjectName(QStringLiteral("formulaLabel"));
    fx->setText(QStringLiteral("fx"));
    fx->setAutoRaise(true);
    fx->setFocusPolicy(Qt::NoFocus);   // (the cursor stays in the formula being typed)
    fx->setToolTip(jp::plainToolTip(tr("Insert Function")));
    fx->setAccessibleName(tr("Insert Function"));
    QFont fxFont = fx->font();
    fxFont.setItalic(true);
    fxFont.setWeight(QFont::DemiBold);
    fx->setFont(fxFont);
    connect(fx, &QToolButton::clicked, this, [this] {
        if (QAction *a = act(QStringLiteral("formulas.insertFunction"))) a->trigger();
    });
    m_formulaBar = new QLineEdit(m_formulaRow);
    m_formulaBar->setObjectName(QStringLiteral("formulaBar"));
    m_formulaBar->setMaxLength(1 << 20);
    m_formulaBar->setAccessibleName(tr("Formula bar"));
    m_formulaBar->setAccessibleDescription(tr("What the selected cell holds: its formula, or its value. Type here to change it, and press Enter."));
    row->addWidget(m_nameBox);
    row->addWidget(fx);
    row->addWidget(m_formulaBar, 1);
    buildExpandedFormulaBar(row);
    v->addWidget(m_formulaRow);
    m_view = new grid::GridView(central);
    setSheetAccessibleText();
    m_view->setCellFacts([this](qint64 row, qint64 col) { return cellFacts(row, col); });
    m_view->setDragEditing(Settings::get().value(QStringLiteral("crunch/dragEditing"), true).toBool());
    m_errorRules = Settings::get().value(QStringLiteral("crunch/errorRules"), int(crunch::kDefaultErrorRules)).toUInt() & crunch::kAllErrorRules;
    v->addWidget(buildOutlineGutters(central), 1);
    buildPageLayoutView(central, v);
    m_cellEditor = new CellEditor(m_view->viewport());
    m_cellEditor->hide();
    m_cellEditor->setAccessibleName(tr("Cell editor"));
    m_cellEditor->setAccessibleDescription(tr("The cell being typed into. Enter and Tab finish the entry; Escape gives it up."));
    m_sheetTabRow = new QWidget(central);
    auto *tabLayout = new QHBoxLayout(m_sheetTabRow);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->setSpacing(0);
    m_tabs = new crunch::SheetTabBar(m_sheetTabRow);
    tabLayout->addWidget(m_tabs, 1);
    v->addWidget(m_sheetTabRow);
    setCentralWidget(central);
    connect(m_nameBox, &QLineEdit::returnPressed, this, &CrunchWindow::goToName);
    m_nameBox->installEventFilter(this);   // (one click selects the address, to type over)
    m_formulaBar->installEventFilter(this);
    m_cellEditor->installEventFilter(this);   // (the keys of pointing)
    m_view->installEventFilter(this);   // (Tab and Enter on the grid)
    m_ctl.attach({m_view, m_cellEditor, m_formulaBar, m_nameBox, m_tabs}, &m_values);
    // (the commands the hosted grid has too are worked out in libs/shell/sheetedit/sheetcommands.cpp; the window keeps what only a window does)
    m_ctl.commands()->setSheetSource([this] { return m_sheet; });
    m_ctl.commands()->setStructural([this](const std::function<crunch::EditSession::Outcome()> &edit) { return doStructural(edit); });
    m_ctl.commands()->setAsker([this](const QString &title, const QString &text) { return confirm(title, text); });
    m_ctl.setPlacer([this] { placeEditor(); });
    createFormulaHelper();
}

// The menu a right click on the numbers of the selection opens: which of them the status bar shows (the caller owns it).
QMenu *CrunchWindow::statsChoiceMenu()
{
    auto *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("statsChoiceMenu"));
    const std::pair<QString, int> choices[] = {{tr("Average"), grid::StatAverage}, {tr("Count"), grid::StatCount}, {tr("Numerical Count"), grid::StatNumericalCount},
                                               {tr("Minimum"), grid::StatMinimum}, {tr("Maximum"), grid::StatMaximum}, {tr("Sum"), grid::StatSum}};
    for (const auto &c : choices) {
        QAction *a = menu->addAction(c.first);
        a->setCheckable(true);
        a->setChecked(m_view->statChoices() & c.second);
        const int bit = c.second;
        connect(a, &QAction::triggered, this, [this, bit] {
            const int now = m_view->statChoices() ^ bit;
            if (!now) return;   // (one at least stays)
            m_view->setStatChoices(now);
            Settings::get().setValue(QStringLiteral("crunch/statusStats"), now);
        });
    }
    return menu;
}

void CrunchWindow::buildStatusBar()
{
    QStatusBar *sb = statusBar();
    m_status = plainLabel(new StatusLabel(tr("Ready"), this));
    m_status->setObjectName(QStringLiteral("statusText"));
    m_status->setMinimumWidth(220);
    sb->addWidget(m_status);
    m_filterCount = plainLabel(new QLabel(this));
    m_filterCount->setObjectName(QStringLiteral("filterCount"));
    m_filterCount->hide();
    sb->addWidget(m_filterCount);
    m_stats = plainLabel(new QLabel(this));
    m_stats->setObjectName(QStringLiteral("selectionStats"));
    sb->addPermanentWidget(m_stats);
    // a right click on the numbers of the selection chooses which are shown
    m_stats->setContextMenuPolicy(Qt::CustomContextMenu);
    {
        const int saved = Settings::get().value(QStringLiteral("crunch/statusStats"), grid::kDefaultStatChoices).toInt();
        m_view->setStatChoices(saved & 63 ? saved & 63 : grid::kDefaultStatChoices);
    }
    connect(m_stats, &QWidget::customContextMenuRequested, this, [this](const QPoint &at) {
        QMenu *menu = statsChoiceMenu();
        menu->exec(m_stats->mapToGlobal(at));
        delete menu;
    });
    auto button = [&](const char *id) {
        auto *b = new QToolButton();
        b->setDefaultAction(act(QString::fromLatin1(id)));
        b->setAutoRaise(true);
        b->setIconSize(QSize(16, 16));
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
        sb->addPermanentWidget(b);
        return b;
    };
    addViewButtons(sb);
    button("zoom.out");
    m_zoomSlider = new QSlider(Qt::Horizontal);
    m_zoomSlider->setObjectName(QStringLiteral("zoomSlider"));
    m_zoomSlider->setRange(-47, 28);   // 1.05^n: 10% .. 400%
    m_zoomSlider->setFixedWidth(140);
    m_zoomSlider->setAccessibleName(tr("Zoom"));
    m_zoomSlider->setAccessibleDescription(tr("Left and Right arrows zoom out and in."));
    connect(m_zoomSlider, &QSlider::valueChanged, this, [this](int v) { setViewZoom(v <= m_zoomSlider->minimum() ? 0.1 : v >= m_zoomSlider->maximum() ? 4.0 : std::pow(1.05, v)); });   // (the ends are exactly 10% and 400%)
    sb->addPermanentWidget(m_zoomSlider);
    button("zoom.in");
    m_zoomLabel = plainLabel(new jp::PercentLabel(QStringLiteral("100%"), act("zoom.dialog")));
    m_zoomLabel->setMinimumWidth(44);
    m_zoomLabel->setObjectName(QStringLiteral("zoomPercent"));
    sb->addPermanentWidget(m_zoomLabel);
}

void CrunchWindow::setStatus(const QString &text)
{
    m_status->setText(text);
    static_cast<StatusLabel *>(m_status)->refreshTip();
}

QString CrunchWindow::statusText() const { return m_status->text(); }

// ---- the commands

void CrunchWindow::createActions()
{
    mk("file.new", tr("New"), "file-plus", QKeySequence::New, [this] {
        auto *w = new CrunchWindow();
        w->setAttribute(Qt::WA_DeleteOnClose);
        w->setNotifier(m_notifier);
        w->m_promptForText = m_promptForText;
        w->m_anchorHooks = m_anchorHooks;
        w->newBlank();
        w->show();
    });
    mk("file.open", tr("Open"), "folder-open", QKeySequence::Open, [this] { act("file.openDialog")->trigger(); });
    mk("file.openDialog", tr("Open Workbook…"), "folder-open", QKeySequence(), [this] { browseAndOpen(); });
    mk("file.openText", tr("Open Text File…"), "file-text", QKeySequence(), [this] {
        const QString p = QFileDialog::getOpenFileName(this, tr("Open Text File"), openFolder(),
                                                       tr("Text files (*.csv *.tsv *.txt)") + QStringLiteral(";;") + tr("All Files (*)"));
        if (p.isEmpty()) return;
        Settings::get().setValue("dirs/open", QFileInfo(p).absolutePath());
        m_forceTextPrompt = true;
        openFile(p);
        m_forceTextPrompt = false;
    });
    mk("file.save", tr("Save"), "save", QKeySequence::Save, [this] { save(); }, false, false);
    mk("file.saveAs", tr("Save As…"), "save", QKeySequence::SaveAs, [this] {
        if (!m_loaded || !m_session || m_saving || !commitEdit()) return;
        // (a workbook read from the older binary form: the same question as Save, which tells the person it is saved as .xlsx)
        if (!m_path.isEmpty() && savesAsANewFile()) {
            const QString path = pathToSave();
            if (!path.isEmpty()) saveAs(path);
            return;
        }
        // (a workbook made from a template, with no file yet, is first offered a name as a workbook)
        const QString kind = saveKind();
        const QString shown = m_path.isEmpty() && kind == QLatin1String("xltx") ? QStringLiteral("xlsx") : m_path.isEmpty() && kind == QLatin1String("xltm") ? QStringLiteral("xlsm") : kind;
        // (a workbook open for reading only is never offered its own name: Save there is a way to make a copy, not to write over it)
        const QString start = isReadOnly() ? tr("%1 copy").arg(displayName()) + QLatin1Char('.') + shown : m_path.isEmpty() ? suggestedName() + QLatin1Char('.') + shown : m_path;
        const QString filter = crunch::workbookKindFilter(shown) + QStringLiteral(";;") + crunch::copyFilters() + QStringLiteral(";;") + crunch::csvFilter() + QStringLiteral(";;") + crunch::tabFilter();
        const QString p = askForSavePath(tr("Save Workbook As"), start, filter);
        if (!p.isEmpty()) saveAs(p);
    }, false, false);
    mk("file.saveCopy", tr("Save a Copy…"), "files", QKeySequence(), [this] { saveCopy(); }, false, false);
    mk("file.saveTemplate", tr("Save as Template…"), "layout-template", QKeySequence(), [this] { saveAsTemplate(); }, false, false);
    mk("file.close", tr("Close"), "circle-x", QKeySequence::Close, [this] { close(); });
    act("file.close")->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_F4), QKeySequence(Qt::CTRL | Qt::Key_W)});   // (Ctrl+W is Close in other programs on every desktop; the system's own key for it is only Ctrl+F4 on Windows)
    mkShared("edit.undo", [this] { undoRedo(false); }, false);
    mkShared("edit.redo", [this] { undoRedo(true); }, false);
    m_repeat = new jp::RepeatCommand(this);
    connect(m_repeat, &jp::RepeatCommand::changed, this, [this] { updateRepeatActions(); });
    mk("edit.repeat", tr("Repeat"), "repeat", QKeySequence(Qt::Key_F4), [this] { runRepeat(); }, false, false);
    // (Ctrl+Y: a key of its own for Repeat, which has no place on the ribbon or the keyboard page: while Redo has a step the key is Redo)
    m_repeatCtrlY = new QAction(tr("Repeat"), this);
    m_repeatCtrlY->setObjectName(QStringLiteral("edit.repeat.ctrlY"));
    m_repeatCtrlY->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Y));
    m_repeatCtrlY->setShortcutContext(Qt::WindowShortcut);
    m_repeatCtrlY->setEnabled(false);
    addAction(m_repeatCtrlY);
    connect(m_repeatCtrlY, &QAction::triggered, this, [this] { runRepeat(); });
    mk("file.options", tr("Options"), "settings", QKeySequence(), [this] {
        // The shared pages (General, Proofing), then Editing: where the selection goes after Enter.
        Editor stand;
        auto choice = std::make_shared<QPointer<QComboBox>>();
        auto lists = std::make_shared<QPointer<QPlainTextEdit>>();
        QVector<OptionsPage> pages;
        pages << saveOptionsPage({{QStringLiteral("xlsx"), tr("Workbook (*.xlsx)")}});
        // Formulas: how the open workbook works out its formulas (the Formulas tab's commands, in one place). The settings belong to the workbook, not to the person: they are saved with the workbook
        // and are not kept for others. What the person did not change is not written (the fields show the workbook's values as they are, and OK writes only the fields that were changed).
        struct CalcPage {
            std::array<QPointer<QWidget>, 5> fields;
            crunch::CalcSettings shown;   // what the fields held when the page was made
            int roundsShown = 0;
            QPointer<QCheckBox> englishNames;   // (this program's own, not the workbook's)
            std::array<QPointer<QCheckBox>, 7> errorRules;   // the rules of Error Checking, by the problem's kind (also this program's own)
        };
        auto calc = std::make_shared<CalcPage>();
        pages << OptionsPage{tr("Formulas"), [this, calc] {
            auto *page = new QWidget;
            auto *layout = new QFormLayout(page);
            const bool open = m_session && m_loaded;
            const crunch::CalcSettings now = open ? m_session->calcSettings() : crunch::CalcSettings();
            calc->shown = now;
            // (only where the display language has names of its own for functions)
            calc->englishNames.clear();
            if (!jp::office::sheet::formulaLanguageOf(currentUiLanguage()).isEmpty()) {
                auto *english = new QCheckBox(tr("Use English function names"), page);
                english->setObjectName(QStringLiteral("optionEnglishFunctionNames"));
                english->setToolTip(jp::plainToolTip(tr("Type and read formulas with English names such as SUM and IF, not the names of the display language. Workbooks are saved the same either way.")));
                english->setChecked(Settings::get().value(QStringLiteral("crunch/englishFunctionNames"), false).toBool());
                layout->addRow(english);
                calc->englishNames = english;
            }
            auto *about = new QLabel(open ? tr("These settings belong to this workbook. They are saved in its file and are not kept for other workbooks.") : tr("These settings belong to a workbook. Open one to change them."), page);
            about->setWordWrap(true);
            about->setTextFormat(Qt::PlainText);
            layout->addRow(about);
            auto *mode = new QComboBox(page);
            mode->setObjectName(QStringLiteral("optionCalcMode"));
            mode->setAccessibleName(tr("Calculation"));
            for (const auto &item : {std::pair<QString, jp::office::sheet::CalcMode>{tr("Automatic"), jp::office::sheet::CalcMode::Auto}, {tr("Automatic Except Data Tables"), jp::office::sheet::CalcMode::AutoNoTable}, {tr("Manual"), jp::office::sheet::CalcMode::Manual}})
                mode->addItem(item.first, int(item.second));
            mode->setCurrentIndex(mode->findData(int(now.mode)));
            layout->addRow(tr("Calculation"), mode);
            auto *beforeSave = new QCheckBox(tr("Work the formulas out before the workbook is saved (when calculating by hand)"), page);
            beforeSave->setObjectName(QStringLiteral("optionCalcBeforeSave"));
            beforeSave->setChecked(now.calcOnSave);
            layout->addRow(beforeSave);
            auto *iterate = new QCheckBox(tr("Work out a formula that reads itself by going round it"), page);
            iterate->setObjectName(QStringLiteral("optionIterate"));
            iterate->setChecked(now.iterate);
            layout->addRow(iterate);
            auto *rounds = new QSpinBox(page);
            rounds->setObjectName(QStringLiteral("optionIterations"));
            rounds->setAccessibleName(tr("Most rounds"));
            rounds->setRange(1, jp::office::sheet::Calculation::kMaxIterations);
            rounds->setValue(now.count);
            calc->roundsShown = rounds->value();
            layout->addRow(tr("Most rounds"), rounds);
            // (a number as small as 0.0000001 is a setting a workbook has: a field of a few decimals would show it as 0 and write that; this one shows the whole number, and takes it written as 1e-7)
            auto *change = new QLineEdit(page);
            change->setObjectName(QStringLiteral("optionIterationChange"));
            change->setAccessibleName(tr("Stop when no value changes by more than"));
            auto *check = new QDoubleValidator(0, 1e9, 17, change);
            check->setNotation(QDoubleValidator::ScientificNotation);
            change->setValidator(check);
            change->setText(QLocale().toString(now.delta, 'g', QLocale::FloatingPointShortest));
            layout->addRow(tr("Stop when no value changes by more than"), change);
            rounds->setEnabled(open && now.iterate);
            change->setEnabled(open && now.iterate);
            connect(iterate, &QCheckBox::toggled, rounds, &QWidget::setEnabled);
            connect(iterate, &QCheckBox::toggled, change, &QWidget::setEnabled);
            if (!open)
                for (QWidget *w : {static_cast<QWidget *>(mode), static_cast<QWidget *>(beforeSave), static_cast<QWidget *>(iterate)}) w->setEnabled(false);
            // the rules of Error Checking: which problems are marked and stepped through (kept in this program's settings, not in the workbook)
            layout->addRow(new QLabel(tr("Error Checking marks cells that have"), page));
            static const char *const ruleNames[] = {QT_TR_NOOP("A formula that gives an error"), QT_TR_NOOP("A number kept as text"), QT_TR_NOOP("A formula that is not like the ones beside it"),
                                                    QT_TR_NOOP("A date kept as text with a year of two digits"), QT_TR_NOOP("A formula in a cell that is not locked"),
                                                    QT_TR_NOOP("A formula that leaves out a number next to the cells it uses"), QT_TR_NOOP("A formula that uses an empty cell")};
            for (size_t i = 0; i < calc->errorRules.size(); ++i) {
                auto *rule = new QCheckBox(tr(ruleNames[i]), page);
                rule->setObjectName(QStringLiteral("optionErrorRule%1").arg(i));
                rule->setChecked(m_errorRules & (quint32(1) << i));
                layout->addRow(rule);
                calc->errorRules[i] = rule;
            }
            calc->fields = {mode, beforeSave, iterate, rounds, change};
            return static_cast<QWidget *>(page);
        }, [this, calc] {
            auto *mode = qobject_cast<QComboBox *>(calc->fields[0].data());
            auto *beforeSave = qobject_cast<QCheckBox *>(calc->fields[1].data());
            auto *iterate = qobject_cast<QCheckBox *>(calc->fields[2].data());
            auto *rounds = qobject_cast<QSpinBox *>(calc->fields[3].data());
            auto *change = qobject_cast<QLineEdit *>(calc->fields[4].data());
            if (calc->englishNames && calc->englishNames->isChecked() != Settings::get().value(QStringLiteral("crunch/englishFunctionNames"), false).toBool()) {
                Settings::get().setValue(QStringLiteral("crunch/englishFunctionNames"), calc->englishNames->isChecked());
                for (QWidget *top : QApplication::topLevelWidgets())
                    if (auto *w = qobject_cast<CrunchWindow *>(top)) {
                        w->applyFormulaLanguage();
                        w->updateBars();
                    }
            }
            quint32 rules = 0;
            for (size_t i = 0; i < calc->errorRules.size(); ++i)
                if (calc->errorRules[i] && calc->errorRules[i]->isChecked()) rules |= quint32(1) << i;
            setErrorRules(rules);
            if (!mode || !beforeSave || !iterate || !rounds || !change || !m_session || !m_loaded) return;
            // (only a field the person changed is written: a value the fields could not show as it is stays as the workbook has it)
            crunch::CalcSettings s = m_session->calcSettings();
            const crunch::CalcSettings &was = calc->shown;
            if (jp::office::sheet::CalcMode(mode->currentData().toInt()) != was.mode) s.mode = jp::office::sheet::CalcMode(mode->currentData().toInt());
            if (beforeSave->isChecked() != was.calcOnSave) s.calcOnSave = beforeSave->isChecked();
            if (iterate->isChecked() != was.iterate) s.iterate = iterate->isChecked();
            if (rounds->value() != calc->roundsShown) s.count = rounds->value();
            bool ok = false;
            const double typed = QLocale().toDouble(change->text(), &ok);
            if (ok && change->text() != QLocale().toString(was.delta, 'g', QLocale::FloatingPointShortest)) s.delta = typed;
            if (s == m_session->calcSettings()) return;   // (nothing changed: no step of Undo)
            const crunch::EditSession::Outcome o = m_session->setCalcSettings(s);
            if (!o.ok) notice(tr("Calculation"), o.problem);
            sendCalcSettings();
        }};
        pages << OptionsPage{tr("Editing"), [this, choice] {
            auto *page = new QWidget;
            auto *layout = new QFormLayout(page);
            auto *box = new QComboBox(page);
            box->setObjectName(QStringLiteral("optionEnterMove"));
            box->setAccessibleName(tr("After pressing Enter, move the selection"));
            for (const auto &item : {std::pair<QString, EnterMove>{tr("Down"), EnterMove::Down}, {tr("Right"), EnterMove::Right}, {tr("Up"), EnterMove::Up}, {tr("Left"), EnterMove::Left}, {tr("Don't move"), EnterMove::Stay}})
                box->addItem(item.first, int(item.second));
            box->setCurrentIndex(box->findData(int(m_enterMove)));
            layout->addRow(tr("After pressing Enter, move the selection"), box);
            *choice = box;
            auto *complete = new QCheckBox(tr("Offer to finish a text from the cells above and below (AutoComplete)"), page);
            complete->setObjectName(QStringLiteral("optionAutoComplete"));
            complete->setChecked(m_autoComplete);
            layout->addRow(complete);
            auto *drag = new QCheckBox(tr("Use the fill handle, and drag cells to move or copy them"), page);
            drag->setObjectName(QStringLiteral("optionDragEditing"));
            drag->setChecked(m_view->dragEditing());
            layout->addRow(drag);
            auto *inCell = new QCheckBox(tr("Allow editing directly in cells (else a cell is edited in the formula bar)"), page);
            inCell->setObjectName(QStringLiteral("optionEditInCell"));
            inCell->setChecked(m_editInCell);
            layout->addRow(inCell);
            auto *zeros = new QCheckBox(tr("Show a zero in cells that have a zero value (this sheet)"), page);
            zeros->setObjectName(QStringLiteral("optionShowZeros"));
            zeros->setChecked(m_view->showZeros());
            layout->addRow(zeros);
            auto *fixed = new QCheckBox(tr("Put a decimal point in whole numbers that are typed (automatic decimal places)"), page);
            fixed->setObjectName(QStringLiteral("optionFixedDecimals"));
            fixed->setChecked(m_fixedDecimals != 0);
            layout->addRow(fixed);
            auto *places = new QSpinBox(page);
            places->setObjectName(QStringLiteral("optionFixedPlaces"));
            places->setAccessibleName(tr("Places from the right for the decimal point"));
            places->setRange(-crunch::kMaxFixedDecimals, crunch::kMaxFixedDecimals);
            places->setValue(m_fixedDecimals != 0 ? m_fixedDecimals : 2);
            places->setEnabled(m_fixedDecimals != 0);
            connect(fixed, &QCheckBox::toggled, places, &QWidget::setEnabled);
            layout->addRow(tr("Places"), places);
            layout->addRow(new QLabel(tr("What Paste puts in, by where the cells were copied"), page));
            layout->addRow(new PasteDefaultsSection(pasteDefaultRows(), page));
            return static_cast<QWidget *>(page);
        }, [this, choice] {
            if (*choice) {
                setEnterMove(EnterMove((*choice)->currentData().toInt()));
                if (auto *complete = (*choice)->parentWidget() ? (*choice)->parentWidget()->findChild<QCheckBox *>(QStringLiteral("optionAutoComplete")) : nullptr) setAutoComplete(complete->isChecked());
                if (QWidget *page = (*choice)->parentWidget()) {
                    auto *fixed = page->findChild<QCheckBox *>(QStringLiteral("optionFixedDecimals"));
                    auto *places = page->findChild<QSpinBox *>(QStringLiteral("optionFixedPlaces"));
                    if (fixed && places) setFixedDecimals(fixed->isChecked() ? places->value() : 0);
                }
                if (auto *zeros = (*choice)->parentWidget() ? (*choice)->parentWidget()->findChild<QCheckBox *>(QStringLiteral("optionShowZeros")) : nullptr) setShowZeros(zeros->isChecked());
                if (auto *inCell = (*choice)->parentWidget() ? (*choice)->parentWidget()->findChild<QCheckBox *>(QStringLiteral("optionEditInCell")) : nullptr) setEditInCell(inCell->isChecked());
                if (auto *drag = (*choice)->parentWidget() ? (*choice)->parentWidget()->findChild<QCheckBox *>(QStringLiteral("optionDragEditing")) : nullptr) setDragEditing(drag->isChecked());
                if (auto *defaults = (*choice)->parentWidget() ? (*choice)->parentWidget()->findChild<PasteDefaultsSection *>() : nullptr) defaults->apply();
            }
        }};
        auto newBook = std::make_shared<std::array<QPointer<QWidget>, 3>>();
        pages << OptionsPage{tr("New Workbooks"), [newBook] {
            auto *page = new QWidget;
            auto *layout = new QFormLayout(page);
            crunch::BlankDefaults d;
            auto *font = new QFontComboBox(page);
            font->setObjectName(QStringLiteral("optionNewFont"));
            font->setAccessibleName(tr("Font of a new workbook"));
            font->setCurrentFont(QFont(Settings::get().value(QStringLiteral("crunch/newFont"), d.font).toString()));
            layout->addRow(tr("Font of a new workbook"), font);
            auto *size = new QDoubleSpinBox(page);
            size->setObjectName(QStringLiteral("optionNewFontSize"));
            size->setAccessibleName(tr("Font size of a new workbook"));
            size->setRange(1, 409);
            size->setDecimals(1);
            size->setValue(Settings::get().value(QStringLiteral("crunch/newFontSize"), d.size).toDouble());
            layout->addRow(tr("Font size"), size);
            auto *sheets = new QSpinBox(page);
            sheets->setObjectName(QStringLiteral("optionNewSheets"));
            sheets->setAccessibleName(tr("Number of sheets in a new workbook"));
            sheets->setRange(1, 255);
            sheets->setValue(Settings::get().value(QStringLiteral("crunch/newSheets"), d.sheets).toInt());
            layout->addRow(tr("Sheets in a new workbook"), sheets);
            (*newBook)[0] = font;
            (*newBook)[1] = size;
            (*newBook)[2] = sheets;
            return static_cast<QWidget *>(page);
        }, [newBook] {
            if (auto *font = qobject_cast<QFontComboBox *>((*newBook)[0].data())) Settings::get().setValue(QStringLiteral("crunch/newFont"), font->currentFont().family());
            if (auto *size = qobject_cast<QDoubleSpinBox *>((*newBook)[1].data())) Settings::get().setValue(QStringLiteral("crunch/newFontSize"), size->value());
            if (auto *sheets = qobject_cast<QSpinBox *>((*newBook)[2].data())) Settings::get().setValue(QStringLiteral("crunch/newSheets"), sheets->value());
        }};
        auto display = std::make_shared<std::array<QPointer<QWidget>, 6>>();
        pages << OptionsPage{tr("Display"), [this, display] {
            auto *page = new QWidget;
            auto *layout = new QFormLayout(page);
            auto *color = new QPushButton(page);
            color->setObjectName(QStringLiteral("optionGridColor"));
            color->setAccessibleName(tr("Gridline color"));
            auto paintColor = [color](const QColor &c) {
                color->setProperty("color", c);
                color->setText(c.name().toUpper());
                color->setStyleSheet(QStringLiteral("QPushButton { border-left: 18px solid %1; text-align: left; padding: 4px 8px; }").arg(c.name()));
            };
            paintColor(m_view->gridlineColor());
            connect(color, &QPushButton::clicked, color, [this, color, paintColor] {
                const QColor chosen = QColorDialog::getColor(color->property("color").value<QColor>(), this, tr("Gridline color"));
                if (chosen.isValid()) paintColor(chosen);
            });
            layout->addRow(tr("Gridline color"), color);
            auto *zoom = new QSpinBox(page);
            zoom->setObjectName(QStringLiteral("optionDefaultZoom"));
            zoom->setAccessibleName(tr("Zoom of a new workbook"));
            zoom->setRange(10, 400);
            zoom->setSuffix(QStringLiteral("%"));
            zoom->setValue(defaultZoom());
            layout->addRow(tr("Zoom of a new workbook"), zoom);
            auto *width = new QDoubleSpinBox(page);
            width->setObjectName(QStringLiteral("optionStandardWidth"));
            width->setAccessibleName(tr("Standard column width of this sheet"));
            width->setRange(0.1, 255);
            width->setDecimals(2);
            const int mdw = m_view->sheet().looks().maxDigitWidth();
            width->setValue(grid::GridSheet::shownWidth(m_view->sheet().layout().cols.defaultSize() / double(std::max(1, mdw)), mdw));
            width->setEnabled(m_session && m_sheet >= 0 && !m_chartSheetShown);
            layout->addRow(tr("Standard column width (this sheet)"), width);
            auto *tabs = new QCheckBox(tr("Show the sheet tabs"), page);
            tabs->setObjectName(QStringLiteral("optionSheetTabs"));
            tabs->setChecked(sheetTabsShown());
            layout->addRow(tabs);
            auto *bars = new QCheckBox(tr("Show the scroll bars"), page);
            bars->setObjectName(QStringLiteral("optionScrollBars"));
            bars->setChecked(scrollBarsShown());
            layout->addRow(bars);
            auto *notes = new QComboBox(page);
            notes->setObjectName(QStringLiteral("optionNoteDisplay"));
            notes->setAccessibleName(tr("Notes"));
            notes->addItem(tr("A mark on the cell, and the note when the pointer rests on it"), 0);
            notes->addItem(tr("A mark on the cell only"), 1);
            notes->addItem(tr("Nothing"), 2);
            notes->setCurrentIndex(notes->findData(noteDisplay()));
            layout->addRow(tr("Show a cell's note as"), notes);
            (*display)[0] = color;
            (*display)[1] = zoom;
            (*display)[2] = width;
            (*display)[3] = tabs;
            (*display)[4] = bars;
            (*display)[5] = notes;
            return static_cast<QWidget *>(page);
        }, [this, display] {
            if (auto *color = qobject_cast<QPushButton *>((*display)[0].data())) setGridlineColor(color->property("color").value<QColor>());
            if (auto *zoom = qobject_cast<QSpinBox *>((*display)[1].data())) setDefaultZoom(zoom->value());
            if (auto *tabs = qobject_cast<QCheckBox *>((*display)[3].data())) setSheetTabsShown(tabs->isChecked());
            if (auto *bars = qobject_cast<QCheckBox *>((*display)[4].data())) setScrollBarsShown(bars->isChecked());
            if (auto *notes = qobject_cast<QComboBox *>((*display)[5].data())) setNoteDisplay(notes->currentData().toInt());
            if (auto *width = qobject_cast<QDoubleSpinBox *>((*display)[2].data())) {
                const int mdw = m_view->sheet().looks().maxDigitWidth();
                const double now = grid::GridSheet::shownWidth(m_view->sheet().layout().cols.defaultSize() / double(std::max(1, mdw)), mdw);
                if (width->isEnabled() && std::abs(width->value() - now) > 0.005) setStandardColumnWidth(width->value());
            }
        }};
        auto privacy = std::make_shared<QPointer<QCheckBox>>();
        pages << OptionsPage{tr("Privacy"), [this, privacy] {
            auto *page = new QWidget;
            auto *layout = new QVBoxLayout(page);
            auto *remove = privacy::makeOption(page, QStringLiteral("optionRemovePersonal"));
            layout->addWidget(remove);
            auto *about = new QLabel(privacy::optionDetail(), page);
            about->setWordWrap(true);
            about->setTextFormat(Qt::PlainText);
            layout->addWidget(about);
            layout->addStretch(1);
            *privacy = remove;
            return static_cast<QWidget *>(page);
        }, [this, privacy] {
            if (*privacy) setRemovePersonalOnSave((*privacy)->isChecked());
        }};
        pages << OptionsPage{tr("Custom Lists"), [this, lists] {
            auto *page = new QWidget;
            auto *layout = new QVBoxLayout(page);
            auto *about = new QLabel(tr("A custom list is a row of words that Fill goes through, like the days of the week. Type one list on each line, with commas between the words. Type the first word in a cell and drag the fill handle to get the rest."), page);
            about->setWordWrap(true);
            about->setTextFormat(Qt::PlainText);
            layout->addWidget(about);
            auto *edit = new QPlainTextEdit(page);
            edit->setObjectName(QStringLiteral("optionCustomLists"));
            edit->setAccessibleName(tr("Custom lists, one on each line"));
            edit->setPlainText(customListLinesRead().join(QLatin1Char('\n')));
            layout->addWidget(edit);
            *lists = edit;
            return static_cast<QWidget *>(page);
        }, [this, lists] {
            if (*lists) setCustomListLines((*lists)->toPlainText().split(QLatin1Char('\n')));
        }};
        optionsDialog(this, &stand, pages);   // (the shared Proofing page shows the suite's choice, and sets it)
    });
    mkShared("edit.selectAll", [this] { m_view->selectAll(); });
    mk("edit.insertDate", tr("Today's Date"), "calendar", QKeySequence(Qt::CTRL | Qt::Key_Semicolon), [this] { insertNow(false); }, false, false);
    mk("edit.insertTime", tr("The Time Now"), "clock", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Semicolon), [this] { insertNow(true); }, false, false);
    act("edit.insertTime")->setShortcuts({QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Semicolon), QKeySequence(Qt::CTRL | Qt::Key_Colon)});
    m_opsActions << QStringLiteral("edit.insertDate") << QStringLiteral("edit.insertTime");
    m_enterMove = EnterMove(std::clamp(Settings::get().value(QStringLiteral("crunch/enterMove"), 0).toInt(), 0, 4));
    m_autoComplete = Settings::get().value(QStringLiteral("crunch/autoComplete"), true).toBool();
    m_editInCell = Settings::get().value(QStringLiteral("crunch/editInCell"), true).toBool();
    if (const QColor c(Settings::get().value(QStringLiteral("crunch/gridColor")).toString()); c.isValid()) m_view->setGridlineColor(c);
    setScrollBarsShown(scrollBarsShown());
    setNoteDisplay(noteDisplay());
    m_fixedDecimals = std::clamp(Settings::get().value(QStringLiteral("crunch/fixedDecimals"), 0).toInt(), -crunch::kMaxFixedDecimals, crunch::kMaxFixedDecimals);
    // ---- view
    // (gridlines and headings are the sheet's, kept in the file as its zeros are: a change to them is a change to save)
    const auto keepSheetView = [this] {
        syncPanes();
        if (m_session && m_session->viewsChanged()) setWindowModified(true);
    };
    mk("view.gridlines", tr("Gridlines"), "grid-3x3", QKeySequence(), [this, keepSheetView] { m_view->setShowGridlines(act("view.gridlines")->isChecked()); keepSheetView(); }, true)->setChecked(true);
    mk("view.headings", tr("Headings"), "table-properties", QKeySequence(), [this, keepSheetView] { m_view->setShowHeadings(act("view.headings")->isChecked()); keepSheetView(); }, true)->setChecked(true);
    mk("view.formulaBar", tr("Formula Bar"), "text-cursor-input", QKeySequence(), [this] { m_formulaRow->setVisible(act("view.formulaBar")->isChecked()); }, true)->setChecked(true);
    mk("view.expandFormulaBar", tr("Expand Formula Bar"), "chevrons-down", QKeySequence(QStringLiteral("Ctrl+Shift+U")), [this] { setFormulaBarExpanded(act("view.expandFormulaBar")->isChecked()); }, true);
    setFormulaBarExpanded(Settings::get().value(QStringLiteral("crunch/formulaBarExpanded"), false).toBool(), false);
    mk("view.pageBreaks", tr("Page Lines"), "separator-horizontal", QKeySequence(), [this] { updatePageBreaks(); }, true)->setChecked(true);
    mk("view.formulas", tr("Show Formulas"), "square-function", crunch::showFormulasKey(), [this] {
        m_view->setShowFormulas(act("view.formulas")->isChecked());
        m_view->invalidateValues();
    }, true);
    mk("zoom.in", tr("Zoom In"), "zoom-in", QKeySequence(), [this] { setViewZoom(std::round(viewZoom() * 10 + 1) / 10); });
    mk("zoom.out", tr("Zoom Out"), "zoom-out", QKeySequence(), [this] { setViewZoom(std::round(viewZoom() * 10 - 1) / 10); });
    for (int pct : {200, 150, 100, 75, 50, 25, 10}) {
        mk(QStringLiteral("zoom.%1").arg(pct), QStringLiteral("%1%").arg(pct), pct == 100 ? "zoom-in" : "", QKeySequence(), [this, pct] { setViewZoom(pct / 100.0); });
    }
    act("zoom.100")->setText(tr("100%"));
    mk("zoom.dialog", tr("Custom Zoom…"), "zoom-in", QKeySequence(), [this] { showZoomDialog(); });
    mk("zoom.selection", tr("Zoom to Selection"), "zoom-in", QKeySequence(), [this] {
        if (m_viewKind == 2) return;   // (the pages have their own zoom)
        const grid::Selection &sel = m_view->selection();
        m_view->zoomToRange(sel.range.row1, sel.range.col1, sel.range.row2, sel.range.col2);
    });
    mk("view.freeze", tr("Freeze Panes"), "snowflake", QKeySequence(), [this] { freezeAtSelection(); });
    mk("view.freezeRow", tr("Freeze Top Row"), "panel-top", QKeySequence(), [this] { m_view->freezeTopRow(); syncPanes(); });
    mk("view.freezeCol", tr("Freeze First Column"), "panel-left", QKeySequence(), [this] { m_view->freezeFirstColumn(); syncPanes(); });
    mk("view.unfreeze", tr("Unfreeze Panes"), "panels-top-left", QKeySequence(), [this] { m_view->unfreeze(); syncPanes(); });
    mk("view.split", tr("Split"), "grid-2x2", QKeySequence(), [this] { toggleSplit(); }, true);
    // ---- formulas
    mk("formulas.calculate", tr("Recalculate All"), "calculator", QKeySequence(Qt::Key_F9), [this] { calculateAllWorkbooks(); });
    // ---- help
    mk("help.show", tr("Help"), "circle-help", QKeySequence::HelpContents, [this] { showHelp(helpContext()); });
    mk("help.shortcuts", tr("Keyboard Shortcuts"), "keyboard", QKeySequence(), [this] { showHelp(QStringLiteral("keyboard")); });
    mk("help.whatsNew", tr("What's New"), "sparkles", QKeySequence(), [] { help::openUrl(help::whatsNewUrl()); });
    mk("help.feedback", tr("Feedback"), "smile", QKeySequence(), [] { help::openUrl(help::feedbackUrl()); });
    connect(m_ribbon, &Ribbon::helpClicked, this, [this] { act("help.show")->trigger(); });
    createOpsActions();
    createCellsActions();
    createClipboardActions();
    createFindActions();
    createSortActions();
    createDataToolsActions();
    createTabs2Actions();
    createFilterActions();
    createFunctionActions();
    createNameActions();
    createCalcActions();
    createAuditActions();
    createFormatActions();
    createCondActions();
    createQuickActions();
    createSheetActions();
    createPageActions();
    createThemeActions();
    createViewActions();
    createCustomViewActions();
    createWindowActions();
    createPageLayoutActions();
    createOutlineActions();
    connect(this, &CrunchWindow::sortFinished, this, [this](bool made) {
        if (!made) return;
        m_sortNatural = m_sortNaturalAsked;
        // (only a sort the filter or the table keeps matters to the file: a later plain sort of it takes the note away)
        const std::pair<int, int> key{m_sheet, selectedTable()};
        if (m_sortNatural && m_session && m_session->savedSort(m_sheet, key.second).valid) m_naturalKept.insert(key);
        else m_naturalKept.erase(key);
    });
    m_design = new ChartDesign(this, this);
    createChartActions();
    createInsertObjectActions();
    createControlActions();
    createObjectActions();
    createArrangeActions();
    createObjectFormatActions();
    createDrawBorderActions();
    createTableActions();
    createSparklineActions();
    createPivotActions();
    createNoteActions();
    createProtectActions();
}

// Split cuts the view at the top left of the cell with the cursor (a second use takes the bars away); the bars are kept with the sheet like held panes.
void CrunchWindow::toggleSplit()
{
    if (m_view->isSplit()) {
        m_view->removeSplit();
    } else {
        const grid::Selection &s = m_view->selection();
        m_view->splitAt(s.activeRow, s.activeCol);
    }
    act("view.split")->setChecked(m_view->isSplit());
    syncPanes();
}

void CrunchWindow::freezeAtSelection()
{
    // the rows above the cell with the cursor that are in view, and the columns to its left that are (what was scrolled out of sight stays out of sight)
    const grid::Selection &s = m_view->selection();
    m_view->freezeAt(s.activeRow, s.activeCol);
    syncPanes();
}

// The panes the grid holds now are the sheet's for the file (not a step of Undo: it is how the window looks), with the cell the cursor is on.
void CrunchWindow::syncPanes()
{
    if (!m_session || m_sheet < 0) return;
    const grid::GridView::ViewState st = m_view->viewState();
    jp::office::sheet::SheetView v;
    v.frozenRows = quint32(std::max<qint64>(0, st.frozenRows - st.skipRows));
    v.frozenCols = quint32(std::max<qint64>(0, st.frozenCols - st.skipCols));
    v.frozen = v.frozenRows || v.frozenCols;
    if (st.splitW > 0 || st.splitH > 0) {
        // a split is kept in place of held rows and columns (the grid has the one or the other): the bars in twentieths of a point, and where the top left and lower right parts begin
        v.frozen = false;
        v.frozenRows = v.frozenCols = 0;
        v.split = true;
        v.splitX = quint32(std::clamp<qint64>(st.splitW * 15, 0, 1000000));
        v.splitY = quint32(std::clamp<qint64>(st.splitH * 15, 0, 1000000));
    }
    // where the view is now: the lines in view first (a direction that is not frozen is scrolled as it is), and for a frozen direction where the frozen part begins and where the part that scrolls does
    const grid::PaneView body = m_view->sheet().layout().pane(grid::Pane::Body);
    const quint32 firstRow = quint32(std::max<qint64>(0, m_view->firstRowInView())), firstCol = quint32(std::max<qint64>(0, m_view->firstColInView()));
    v.topRow = v.frozenRows ? quint32(st.skipRows) : firstRow;
    v.leftCol = v.frozenCols ? quint32(st.skipCols) : firstCol;
    v.paneRow = v.frozenRows ? quint32(std::max<qint64>(st.frozenRows, body.isEmpty() ? 0 : body.firstRow)) : firstRow;
    v.paneCol = v.frozenCols ? quint32(std::max<qint64>(st.frozenCols, body.isEmpty() ? 0 : body.firstCol)) : firstCol;
    if (v.split) {
        v.paneRow = st.splitH > 0 && !body.isEmpty() ? quint32(body.firstRow) : firstRow;
        v.paneCol = st.splitW > 0 && !body.isEmpty() ? quint32(body.firstCol) : firstCol;
    }
    const grid::Selection &sel = m_view->selection();
    v.activeRow = quint32(std::max<qint64>(0, sel.activeRow));
    v.activeCol = quint32(std::max<qint64>(0, sel.activeCol));
    v.rightToLeft = m_view->sheet().rightToLeft();
    v.showZeros = m_view->showZeros();
    // (a chart sheet hides both while it is shown: what the sheet has is kept)
    const jp::office::sheet::SheetView &was = m_session->pages().pane(m_sheet);
    v.showGridLines = m_chartSheetShown ? was.showGridLines : m_view->showGridlines();
    v.showHeadings = m_chartSheetShown ? was.showHeadings : m_view->showHeadings();
    m_session->setSheetPane(m_sheet, v);
}

void CrunchWindow::notice(const QString &title, const QString &text, bool warning)
{
    if (m_notifier) {
        m_notifier(title, text);
        return;
    }
    plainBox(this, warning ? QMessageBox::Warning : QMessageBox::Information, title, text);
}

// ---- keeping the bars in step with the selection

void CrunchWindow::updateBars()
{
    updateTableTab();
    updateSparklineTab();
    updatePivotTab();
    updateDropDown();
    showNameInBox();
    if (m_edit.active) return;   // (the formula bar holds what is being typed)
    if (m_linkBarId >= 0 && m_linkBarId == pickedObject()) return;   // (the bar shows the picked shape's link)
    // (what the cell holds, in the formula bar: a part of a long text until it is clicked into; greyed for a cell a spill fills)
    m_formulaFull = m_ctl.refreshBar(m_sheet);
    updateFormatState(false);
}

// The name box: the address of the selection, or the name of the object that is picked.
void CrunchWindow::showNameInBox()
{
    if (m_nameBox->hasFocus() || m_chartSheetShown) return;
    const int id = pickedObject();
    m_nameBox->setText(id >= 0 ? m_objects->nameOf(m_sheet, id) : m_view->selectionName());
}

void CrunchWindow::goToName()
{
    if (!commitEdit()) return;
    const QString text = m_nameBox->text().trimmed();
    const int id = m_session && m_objects ? pickedObject() : -1;
    // with an object picked, a cell address, a range, or a defined name is a place to go, as it is with cells selected (letting go of the object, so what is typed next goes to the
    // cells); other text is the object's new name
    if (id >= 0 && m_loaded && text != m_objects->nameOf(m_sheet, id) && crunch::resolveGoToList(*m_session, text, m_sheet).ok) {
        m_objects->layer()->select(-1);
    } else if (id >= 0) {
        if (!editingAllowed()) {
            m_nameBox->setText(m_objects->nameOf(m_sheet, id));
            return;
        }
        if (text.isEmpty() || text.size() > 255) {
            setStatus(tr("An object's name is one to 255 characters."));
            m_nameBox->setText(m_objects->nameOf(m_sheet, id));
            return;
        }
        if (text != m_objects->nameOf(m_sheet, id)) {
            crunch::ObjectEdit e;
            e.sheet = m_sheet;
            e.id = id;
            e.before = m_objects->stateOf(m_sheet, id);
            e.after = e.before;
            e.after.name = text;
            const crunch::EditSession::Outcome o = m_session->changeObjects({e}, tr("Rename Object"));
            if (!o.ok) setStatus(o.problem);
        }
        m_nameBox->setText(m_objects->nameOf(m_sheet, id));
        m_view->setFocus(Qt::OtherFocusReason);
        return;
    }
    bool done = false;
    QString listProblem;
    if (m_session && m_loaded) {
        // (an address, a cell of another sheet, whole columns or rows, the name of a range, or a list of those)
        const crunch::GoToList t = crunch::resolveGoToList(*m_session, text, m_sheet);
        if (t.several) listProblem = t.problem;
        if (t.ok) {
            if (t.sheet != m_sheet && !sheetHasTab(t.sheet)) {
                notice(tr("Go To"), hiddenSheetText());
                done = true;
            } else if (t.sheet != m_sheet) {
                setActiveSheet(t.sheet);
            }
            if (!done && t.sheet == m_sheet) {
                m_ctl.selectTargets(t.targets);
                done = true;
            }
        }
    } else {
        jp::office::sheet::CellRange range;
        if (jp::office::sheet::parseRangeRef(text, &range)) {
            m_view->selectRange(range.row1, range.col1, range.row2, range.col2);
            done = true;
        }
    }
    // a name that stands for nothing yet is made, for the cells selected (as typing a name in the Name box does where a name is wanted)
    if (!done && m_session && m_loaded && m_loaded->book && editingAllowed()) {
        crunch::EditSession::NameDraft draft;
        draft.name = text;
        const jp::office::sheet::CellRange picked = selectedRange();
        auto absolute = [](quint32 row, quint32 col) { return QStringLiteral("$%1$%2").arg(jp::office::sheet::columnName(col)).arg(row + 1); };
        QString sheetName = m_loaded->book->info().sheets[size_t(m_sheet)].name;
        quint32 asRow = 0, asCol = 0;
        static const QRegularExpression plainName(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
        if (!plainName.match(sheetName).hasMatch() || jp::office::sheet::parseCellRef(sheetName, &asRow, &asCol)) {
            sheetName.replace(QLatin1Char('\''), QStringLiteral("''"));
            sheetName = QLatin1Char('\'') + sheetName + QLatin1Char('\'');
        }
        draft.text = QStringLiteral("=%1!%2").arg(sheetName, absolute(picked.row1, picked.col1))
                     + (picked.row1 == picked.row2 && picked.col1 == picked.col2 ? QString() : QLatin1Char(':') + absolute(picked.row2, picked.col2));
        if (m_session->nameProblem(draft, -1).isEmpty()) {
            const crunch::EditSession::Outcome o = m_session->defineName(draft);
            if (o.ok) {
                setStatus(tr("The name %1 now stands for the cells selected.").arg(text));
                done = true;
            }
        }
    }
    if (!done) setStatus(listProblem.isEmpty() ? tr("\"%1\" is not an address JeffCrunch can go to.").arg(text) : listProblem);   // (of a list, which part was not found)
    m_nameBox->setText(m_view->selectionName());
    m_view->setFocus(Qt::OtherFocusReason);
}

// The next name for a new workbook: the numbers keep rising, and one is not used again when its window is closed.
QString CrunchWindow::nextUntitledName() { return tr("Book%1").arg(++s_untitledCount); }

void CrunchWindow::updateTitle()
{
    const QString name = m_path.isEmpty() ? m_untitled : QFileInfo(m_path).fileName();
    setWindowTitle(name.isEmpty() ? appInfo().name : QStringLiteral("%1[*]%3 - %2").arg(name, appInfo().name, isReadOnly() ? tr(" (Read-Only)") : QString()));
}

QString CrunchWindow::suggestedName() const
{
    if (!m_path.isEmpty() || m_untitled != m_defaultUntitled || !m_session) return displayName();
    QString name;
    m_session->firstUsableText([&](const QString &text) {
        name = fileNameFromText(text);
        return !name.isEmpty();
    });
    return name.isEmpty() ? displayName() : name;
}

QString CrunchWindow::displayName() const { return m_path.isEmpty() ? m_untitled : QFileInfo(m_path).completeBaseName(); }

// ---- the File screen

void CrunchWindow::showFileScreen(const QString &page)
{
    m_view->setFocus();
    m_fileScreen->setGeometry(rect());
    m_fileScreen->showPage(page.isEmpty() ? QStringLiteral("open") : page);
    m_fileScreen->show();
    m_fileScreen->raise();
    m_fileScreen->setFocus();
    qApp->installEventFilter(this);
}

FileScreen *CrunchWindow::fileScreen() const { return m_fileScreen; }

QStringList CrunchWindow::optionsPageTitles() const
{
    return {tr("Save"), tr("Editing"), tr("New Workbooks"), tr("Display"), tr("Privacy"), tr("Custom Lists")};
}

void CrunchWindow::hideFileScreen()
{
    if (!m_fileScreen->isVisible()) return;
    qApp->removeEventFilter(this);
    m_fileScreen->hide();
    m_view->setFocus();
}

void CrunchWindow::resizeEvent(QResizeEvent *e)
{
    AppWindow::resizeEvent(e);
    if (m_fileScreen) m_fileScreen->setGeometry(rect());
}

bool CrunchWindow::eventFilter(QObject *o, QEvent *e)
{
    if (m_drawBorder && m_view && drawBorderEvent(o, e)) return true;
    // A click that brings the cursor into the name box selects all of it once the click has placed the cursor, so a typed address replaces the old one (and is not run into it).
    if (o == m_nameBox && e->type() == QEvent::FocusIn && static_cast<QFocusEvent *>(e)->reason() == Qt::MouseFocusReason)
        QTimer::singleShot(0, m_nameBox, &QLineEdit::selectAll);
    if (o == m_calcMode && e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton && m_calcDue && m_session
        && m_session->calcSettings().mode == jp::office::sheet::CalcMode::Manual) {
        calculateAllWorkbooks();
        return true;
    }
    if (o == m_formulaBox && e->type() == QEvent::KeyPress) {
        QKeyEvent *k = static_cast<QKeyEvent *>(e);
        if (m_edit.active && pointKey(m_formulaBar, k)) return true;
        if (boxKey(k)) return true;
    }
    if (o == m_formulaBox && e->type() == QEvent::FocusIn) {
        if (m_edit.active) m_point.line = m_formulaBar;
        if (!m_edit.active && m_formulaBar->text() != m_formulaFull) m_formulaBar->setText(m_formulaFull);   // (the whole of a long text once it has the focus)
    }
    if ((o == m_cellEditor || o == m_formulaBar) && m_edit.active) {
        if (e->type() == QEvent::FocusIn) m_point.line = static_cast<QLineEdit *>(o);
        if (e->type() == QEvent::InputMethod && !m_coloring) {
            if (static_cast<QInputMethodEvent *>(e)->preeditString().isEmpty()) {
                m_composing.remove(static_cast<QLineEdit *>(o));
                schedulePointViews();   // (the line drops the colors of its text with each such event, and an input method may send an empty one after any key)
            } else {
                m_composing.insert(static_cast<QLineEdit *>(o));
            }
        }
        if (e->type() == QEvent::KeyPress && pointKey(static_cast<QLineEdit *>(o), static_cast<QKeyEvent *>(e))) return true;
    }
    // the formula bar has the whole of a long text once it has the focus
    if (o == m_formulaBar && e->type() == QEvent::FocusIn && !m_edit.active && m_formulaBar->text() != m_formulaFull) {
        m_formulaBar->setText(m_formulaFull);
        m_formulaBar->setCursorPosition(0);
    }
    // Enter and Escape in the formula bar finish or give up the entry in it (and take the focus back to the grid)
    if (o == m_formulaBar && e->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(e);
        if (!m_edit.active && m_linkBarId >= 0 && linkBarKey(k)) return true;
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            const bool asArray = (k->modifiers() & Qt::ControlModifier) && (k->modifiers() & Qt::ShiftModifier);
            if (m_edit.active) commitEdit(asArray ? CellEditor::Way::Array : (k->modifiers() & Qt::ShiftModifier) ? CellEditor::Way::ShiftEnter : CellEditor::Way::Enter);
            else m_view->setFocus(Qt::OtherFocusReason);
            return true;
        }
        if (k->key() == Qt::Key_Escape && !m_fileScreen->isVisible()) {
            if (m_edit.active) cancelEdit();
            else m_view->setFocus(Qt::OtherFocusReason);
            return true;
        }
    }
    // Tab and Enter on the grid itself (not typing): a run of Tabs counts as when typing, so Enter then goes down to the column the run began in
    if (o == m_view && e->type() == QEvent::KeyPress && !m_edit.active && m_view->selection().isOneCell()) {
        auto *k = static_cast<QKeyEvent *>(e);
        const bool shift = k->modifiers() & Qt::ShiftModifier;
        if (!(k->modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier))) {
            const qint64 row = m_view->selection().activeRow, col = m_view->selection().activeCol;
            const bool tab = k->key() == Qt::Key_Tab || k->key() == Qt::Key_Backtab;
            const bool enter = (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && !shift && m_tabOriginCol >= 0 && m_tabRow == row;
            if (tab) {
                if (m_tabOriginCol < 0 || m_tabRow != row) {
                    m_tabOriginCol = col;
                    m_tabRow = row;
                }
                m_finishing = true;
                m_view->moveAfterTab(k->key() == Qt::Key_Backtab || shift);
                m_ctl.tabRunMoved();
                m_finishing = false;
                updateBars();
                return true;
            }
            if (enter) {
                const qint64 origin = m_tabOriginCol;
                m_finishing = true;
                m_view->moveAfterEnter(false);
                if (m_view->selection().isOneCell()) m_view->selectCell(m_view->selection().activeRow, origin);
                m_tabOriginCol = m_tabRow = -1;
                m_finishing = false;
                updateBars();
                return true;
            }
        }
    }
    // Escape closes the File screen from anywhere in the window.
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape && m_fileScreen->isVisible()) {
        auto *w = qobject_cast<QWidget *>(o);
        if (w && w->window() == this) {
            hideFileScreen();
            return true;
        }
    }
    return AppWindow::eventFilter(o, e);
}

// (text from another program goes in only when it is dropped on the grid)
bool CrunchWindow::overGrid(const QPoint &windowPoint) const
{
    QWidget *v = m_view->viewport();
    return v->rect().contains(v->mapFrom(this, windowPoint));
}

void CrunchWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (!e->mimeData()->hasUrls()) {
        if (e->mimeData()->hasText() && !e->mimeData()->hasImage() && overGrid(e->position().toPoint())) e->acceptProposedAction();
        return;
    }
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile()) {
            e->acceptProposedAction();
            return;
        }
}

void CrunchWindow::dragMoveEvent(QDragMoveEvent *e)
{
    if (e->mimeData()->hasUrls()) {
        e->acceptProposedAction();
        return;
    }
    if (e->mimeData()->hasText() && overGrid(e->position().toPoint())) e->acceptProposedAction();
    else e->ignore();
}

void CrunchWindow::dropEvent(QDropEvent *e)
{
    if (!e->mimeData()->hasUrls() && e->mimeData()->hasText()) {
        if (!overGrid(e->position().toPoint())) {
            e->ignore();
            return;
        }
        const QString text = e->mimeData()->text();   // (read once; what is held for later is this, and only if it is not past the limit)
        if (text.size() > crunch::kMostPastedChars) {
            e->ignore();
            notice(tr("Paste"), tr("That text is too long to put in. Copy less of it, and try again."));
            return;
        }
        e->acceptProposedAction();
        // (the window that asks is opened after the drop has ended, so the program it came from is not held up)
        QTimer::singleShot(0, this, [this, text] { dropText(text); });
        return;
    }
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile()) openFile(u.toLocalFile());
}

// Esc stops the calculation (what is not worked out keeps the result the file stored); with the File screen over the window it closes the screen instead.
void CrunchWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape && m_painter.mode != PainterMode::Off && !m_edit.active) {
        cancelFormatPainter();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && (m_sortPlan || m_findRun || m_filterPlan || m_replacePlan) && !m_edit.active) {
        if (m_sortPlan) cancelSort();
        if (m_filterPlan) cancelFilter();
        if (m_findRun || m_replacePlan) cancelSearch();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_calculating && !m_fileScreen->isVisible()) {
        if (!stopCalculation()) setStatus(tr("Calculation stopped"));   // (a save that was waiting says it was cancelled)
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_F6 && (e->modifiers() == Qt::NoModifier || e->modifiers() == Qt::ShiftModifier) && slicerFocusNext(e->modifiers() == Qt::ShiftModifier)) {
        e->accept();
        return;
    }
    AppWindow::keyPressEvent(e);
}

void CrunchWindow::closeEvent(QCloseEvent *e)
{
    // (the Function Arguments dialog is given up first, and the window stays: it is closed again from the place it is in)
    if (m_argsDialog) {
        m_argsDialog->reject();
        e->ignore();
        return;
    }
    if (m_trialMacros > 0) {
        setStatus(tr("Close the window when Goal Seek or the Scenario Summary is done."));
        e->ignore();
        return;
    }
    // an entry that is being made is finished (or the window stays, with the reason shown), and changes that are not saved are asked about
    if (!commitEdit() || !askAboutChanges()) {
        e->ignore();
        return;
    }
    stopCalculation();
    m_loader.cancel();
    cancelRecovery();
    invalidateRecovery();   // (closed: the work was saved, or given up on purpose)
    if (m_recoveredCopy) recovery::discard(*std::exchange(m_recoveredCopy, std::nullopt));
    // (the last window in view going while others are hidden: they come back, so that the program does not end with workbooks still open that nothing on the screen can reach)
    bool otherInView = false;
    for (CrunchWindow *w : crunchWindows())
        if (w != this) otherInView = true;
    if (!otherInView)
        for (CrunchWindow *w : hiddenWindows()) {
            w->m_hiddenOnPurpose = false;
            w->show();
        }
    e->accept();
}

} // namespace jp
