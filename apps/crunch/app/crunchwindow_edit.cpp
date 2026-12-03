// Editing in JeffCrunch's window: typing over a cell, in it (F2, a double click), or in the formula bar; Delete; Undo and Redo. What is typed is read and put in the cell by the
// EditSession (core/editsession.h), which holds the worker back for the moment the cell is put in; the worker works out what depends on it and tells the window in batches.

#include "app/crunchwindow.h"
#include "app/undohistory.h"
#include "core/invalidcells.h"
#include "app/sortdialog.h"
#include "grid/pagelayoutview.h"
#include "app/keymap.h"

#include "core/autocomplete.h"
#include "text/autocorrect.h"
#include "core/fixeddecimals.h"
#include "app/functionargumentsdialog.h"
#include "app/formulahelper.h"
#include "app/privacy.h"
#include "app/settings.h"
#include "app/i18n.h"

#include "app/sheettabs.h"
#include "core/sheetobjects.h"
#include "sheetedit/editsession.h"
#include "grid/gridview.h"
#include "sheet/cellref.h"

#include <algorithm>
#include <vector>
#include <QAction>
#include <QApplication>
#include <QFileInfo>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QAbstractSpinBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QUndoStack>
#include "app/plaintext.h"
#include "grid/text.h"

namespace jp {

QUndoStack *CrunchWindow::undoStack() const { return m_session ? m_session->undoStack() : nullptr; }

void CrunchWindow::createEditing()
{
    m_repeat->setDocument(++m_documentCounter);   // (what was repeatable in the workbook before is not for this one)
    m_session = std::make_unique<crunch::EditSession>(&m_loader, m_loaded, &m_values, nullptr);
    applyCustomListLines();
    applyFormulaLanguage();
    // (a formula typed with the name of another open workbook reads it: the files of the workbooks open in the other windows)
    m_session->setOpenBookFinder([this](const QString &name) {
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *w = qobject_cast<CrunchWindow *>(top))
                if (w != this && !w->filePath().isEmpty() && QFileInfo(w->filePath()).fileName().compare(name, Qt::CaseInsensitive) == 0) return w->filePath();
        return QString();
    });
    m_formatShown = FormatShown();   // (a workbook of its own: the buttons show its cell with the cursor)
    connect(m_session.get(), &crunch::EditSession::cellsChanged, this, &CrunchWindow::onCellsChanged);
    connect(m_session.get(), &crunch::EditSession::fontTextChanged, this, [this](const QStringList &parts) {
        // (the shapes and charts are made again from the parts, and the cells' rich text is drawn again)
        if (m_objects) m_objects->partsChanged(parts);
        m_view->sheet().invalidateTexts();
        m_view->viewport()->update();
    });
    m_openedTheme = m_loaded && m_loaded->book && m_loaded->book->hasTheme() ? m_loaded->book->theme() : jp::office::Theme();
    connect(m_session.get(), &crunch::EditSession::themeChanged, this, &CrunchWindow::onThemeChanged);
    connect(m_session.get(), &crunch::EditSession::stylesChanged, this, [this] {
        m_view->sheet().resetLooks();
        m_view->viewport()->update();
    });
    connect(m_session.get(), &crunch::EditSession::cellsMoved, this, &CrunchWindow::onCellsMoved);
    connect(m_session.get(), &crunch::EditSession::sizesChanged, this, &CrunchWindow::onSizesChanged);
    // the grid asks for the formatting inside a text, and draws a sheet's texts again when it changes
    m_view->sheet().setRichSource([this](quint32 row, quint32 col, jp::office::sheet::RichText *out) {
        if (!m_session || !m_session->mayHaveRich(m_sheet)) return false;
        const std::optional<jp::office::sheet::RichText> r = m_session->richOf(m_sheet, row, col);
        if (!r) return false;
        *out = *r;
        return true;
    });
    connect(m_session.get(), &crunch::EditSession::richTextChanged, this, [this](int sheet) {
        if (sheet != m_sheet) return;
        m_view->sheet().invalidateTexts();
        m_view->viewport()->update();
    });
    connect(m_session.get(), &crunch::EditSession::sparklinesChanged, this, [this](int sheet) {
        if (sheet != m_sheet) return;
        m_view->sheet().resetSparklines();
        m_view->viewport()->update();
        updateSparklineTab();
    });
    connect(m_session.get(), &crunch::EditSession::sheetsChanged, this, &CrunchWindow::onSheetsChanged);
    connect(m_session.get(), &crunch::EditSession::conditionalFormatsChanged, this, [this](int sheet) {
        if (sheet == m_sheet) m_view->conditionalFormatsChanged();
        updateCondActions();
    });
    connect(m_session.get(), &crunch::EditSession::tablesChanged, this, &CrunchWindow::onTablesChanged);
    // (the Quick Analysis button is for cells that hold data, on a sheet that lets the choices be made)
    connect(m_session.get(), &crunch::EditSession::protectionChanged, this, [this](int) { updateQuickAnalysis(); });
    connect(m_session.get(), &crunch::EditSession::cellsChanged, this, [this](int sheet, const std::vector<jp::grid::ValueStore::Item> &) {
        if (sheet == m_sheet) updateQuickAnalysis();
    });
    // (every step that changes the workbook sends the worker to work it out: the window is calculating from then until the worker says it is done, whichever command made the step; the
    // pivot table commands, among others, don't say so themselves, and the window was then taken for ready while the worker still had a pass to make)
    m_changesNoted = m_loader.changesMade();
    connect(m_session->undoStack(), &QUndoStack::indexChanged, this, [this] {
        updateFilterCount();
        const qint64 now = m_loader.changesMade();
        if (now == m_changesNoted) return;
        m_changesNoted = now;
        if (m_haveCalc && !m_loading) m_calculating = true;
    });
    connectObjects();
    connectPageSetup();
    connectAnchors();
    connectProtection();
    connect(m_session.get(), &crunch::EditSession::calcSettingsChanged, this, [this] { sendCalcSettings(); });
    sendCalcSettings();   // (how the file says it calculates)
    connect(m_session.get(), &crunch::EditSession::stepFailed, this, [this](const QString &what) {
        notice(tr("Undo"), what);
        updateEditActions();
    });
    connect(m_session.get(), &crunch::EditSession::fillFinished, this, &CrunchWindow::updateEditActions);   // (Undo and Redo are on again when the last slice is in)
    connect(m_session.get(), &crunch::EditSession::fillFinished, this, [this] { updatePasteOffer(); });   // (and the Paste Options button, if it was held back)
    QUndoStack *u = m_session->undoStack();
    connect(u, &QUndoStack::indexChanged, this, [this] { removeArrows(); });   // (the arrows are of the cells as they were)
    connect(u, &QUndoStack::canUndoChanged, this, &CrunchWindow::updateEditActions);
    connect(u, &QUndoStack::canRedoChanged, this, &CrunchWindow::updateEditActions);
    connect(u, &QUndoStack::indexChanged, this, &CrunchWindow::updateEditActions);   // (the oldest steps may be forgotten: Undo ends before them)
    connect(u, &QUndoStack::indexChanged, this, [this] { cancelCut(); });   // (any edit ends a cut)
    connect(u, &QUndoStack::indexChanged, this, [this] { updatePasteOffer(); });   // (and the Paste Options button of the paste before it)
    connect(u, &QUndoStack::indexChanged, this, [this] {   // (and puts an end to Insert's keys putting in what was copied; a note's box taken by the keys is given up)
        m_clipEdited = true;
        m_view->endNoteKeys(false);
        updateInsertClipAction();
    });
    connect(u, &QUndoStack::indexChanged, this, [this] { updateFormatState(false); });   // (the buttons show the format the cell has now)
    connect(u, &QUndoStack::indexChanged, this, [this] { updatePivotTab(); });   // (the fields pane shows the table as an Undo or Redo leaves it, and drops changes waiting for Update that were made on another version)
    connect(u, &QUndoStack::undoTextChanged, this, &CrunchWindow::updateEditActions);
    connect(u, &QUndoStack::redoTextChanged, this, &CrunchWindow::updateEditActions);
    connect(u, &QUndoStack::cleanChanged, this, [this](bool clean) {
        setWindowModified(!clean);
        updateEditActions();
    });
    setWindowModified(false);
    setLocale(QLocale());
    updateEditActions();
}

void CrunchWindow::applyFormulaLanguage()
{
    if (!m_session) return;
    const bool english = Settings::get().value(QStringLiteral("crunch/englishFunctionNames"), false).toBool();
    m_session->setFormulaLanguage(english ? QString() : currentUiLanguage());
}

void CrunchWindow::setLocale(const QLocale &locale)
{
    if (m_session) m_session->setLocale(locale);
    m_view->sheet().setNumberSymbols(jp::calc::NumberSymbols::of(locale));
    m_view->invalidateValues();
    m_formatShown = FormatShown();   // (the number format box shows the marks of the language)
    updateBars();
}

void CrunchWindow::updateEditActions()
{
    QUndoStack *u = undoStack();
    const bool open = m_session && !m_saving && !isReadOnly() && !m_argsDialog;
    const bool stepping = m_applying || (m_session && m_session->isSlicing());   // (Undo and Redo wait while a large change is being put in)
    if (m_pasteOffer) m_pasteOffer->refreshBusy();
    m_repeat->setRedoAvailable(u && u->canRedo());
    updateRepeatActions();
    act("edit.undo")->setEnabled(open && !stepping && m_session->canUndo());
    act("edit.redo")->setEnabled(open && !stepping && u->canRedo());
    act("edit.undo")->setToolTip(jp::plainToolTip(u && m_session->canUndo() ? (KeyMap::shownKey(act("edit.undo")).isEmpty() ? tr("Undo %1").arg(u->undoText()) : tr("Undo %1 (%2)").arg(u->undoText(), KeyMap::shownKey(act("edit.undo")))) : tr("Undo")));
    act("edit.redo")->setToolTip(jp::plainToolTip(u && u->canRedo() ? (KeyMap::shownKey(act("edit.redo")).isEmpty() ? tr("Redo %1").arg(u->redoText()) : tr("Redo %1 (%2)").arg(u->redoText(), KeyMap::shownKey(act("edit.redo")))) : tr("Redo")));
    // (a chart sheet has no cells to work on: none of the commands that do is on while one is in view, and they are back on a sheet of cells)
    const std::vector<const char *> &pivotOwned = pivotSelectionActions(), &pivotGuarded = pivotGuardedActions();
    for (const QString &id : m_opsActions) {
        QAction *a = act(id);
        if (!a) continue;
        const bool allowed = (open || (m_session && !m_saving && isReadOnly() && commandAllowedReadOnly(id))) && m_loaded && m_loaded->problem.isEmpty() && !m_chartSheetShown;   // (Find and Go To work in a workbook open for reading only; Replace and the rest do not)
        // (Commands another update turns on from what it knows are only turned off here: turning them on, and that update off again, at every edit made Qt 6.11 slow in proportion to the edits so far; Delete Background was one of them, 210 s for 10,000 row edits.)
        const bool owned = id == QLatin1String("pivot.reportPages") || id == QLatin1String("printarea.clear") || id == QLatin1String("page.deleteBackground") || std::any_of(pivotOwned.begin(), pivotOwned.end(), [&](const char *own) { return id == QLatin1String(own); }) || std::any_of(pivotGuarded.begin(), pivotGuarded.end(), [&](const char *own) { return id == QLatin1String(own); });
        if (!owned || !allowed) a->setEnabled(allowed);
    }
    for (const char *id : {"edit.copy", "edit.selectAll", "view.formulas", "view.gridlines", "view.headings", "view.freeze", "view.freezeRow", "view.freezeCol", "view.unfreeze", "view.split"})
        if (QAction *a = act(QString::fromLatin1(id))) a->setEnabled(!m_chartSheetShown);
    const bool canSave = m_session && !m_saving && m_loaded && m_loaded->problem.isEmpty();
    act("file.save")->setEnabled(canSave);
    act("file.saveAs")->setEnabled(canSave);
    act("file.saveCopy")->setEnabled(canSave);
    act("file.saveTemplate")->setEnabled(canSave);
    updatePivotFieldActions();
    updatePrintAreaAction();
    updateSparklineTab();
    updateFormatState(false);
    updateInsertClipAction();
    updateCondActions();   // (Clear Rules is off in a workbook open for reading only)
}

// Whether a cell can be changed now; if not, the person is told why (as a note in the status line while the workbook is still being opened, else in a message).
bool CrunchWindow::editingAllowed()
{
    QString why;
    if (isReadOnly()) {
        setStatus(tr("This workbook is open for reading only. Use Save a Copy to make a copy you can change."));
        return false;
    }
    if (!m_session) {
        setStatus(m_blank ? tr("The new workbook is getting ready. It can be changed in a moment.") : tr("The workbook is still being opened. It can be changed when it is open."));
        return false;
    }
    if (m_applying) {
        setStatus(tr("A large change is still being made. It can be changed again when that is done."));
        return false;
    }
    if (m_argsDialog) {
        setStatus(tr("Finish the Function Arguments dialog first."));
        return false;
    }
    if (!m_session->canEdit(&why)) {
        if (m_saving) setStatus(why);
        else notice(tr("Edit"), why);
        return false;
    }
    return true;
}

void CrunchWindow::beginEdit(const QString &initial, CellEditor::Mode mode, bool fromBar)
{
    if (m_edit.active) return;
    if (m_objects && m_objects->isChartSheet(m_sheet)) return;   // (a chart sheet has no cells to type in)
    if (!editingAllowed()) return;
    const grid::Selection &sel = m_view->selection();
    const int sheet = m_sheet;
    const quint32 row = quint32(std::max<qint64>(0, sel.activeRow)), col = quint32(std::max<qint64>(0, sel.activeCol));
    QString why;
    const bool forcedToBar = !fromBar && !m_editInCell;
    if (forcedToBar) fromBar = true;
    // (a cell of an array is opened to be looked at and entered again with Ctrl+Shift+Enter; Enter alone says part of an array can't be changed)
    const bool ofArray = mode == CellEditor::Mode::Editing && m_session->arrayAt(sheet, row, col).valid;
    if (!m_session->canEditCell(sheet, row, col, &why, ofArray)) {
        // a cell in a range that has a password is opened with it
        const QString title = m_session->passwordRangeAt(sheet, row, col);
        if (!title.isEmpty() && !m_passwordJob) {
            jp::office::sheet::PasswordHash hash;
            for (const jp::office::sheet::EditRange &r : m_session->protectionOf(sheet).editRanges)
                if (r.title == title) hash = r.password;
            askPassword(title, hash, [this, sheet, title, initial, mode, fromBar] {
                if (m_session && m_session->openEditRange(sheet, title)) beginEdit(initial, mode, fromBar);
            });
            return;
        }
        notice(tr("Edit"), why);
        return;
    }
    m_edit.active = true;
    updateQuickAnalysis();   // (no button while a cell is being edited)
    m_autoTyped = initial;
    m_autoColumn.clear();
    m_autoColumnKnown = false;
    m_point = PointState();
    m_point.line = fromBar ? static_cast<QLineEdit *>(m_formulaBar) : static_cast<QLineEdit *>(m_cellEditor);
    m_edit.sheet = sheet;
    m_edit.row = row;
    m_edit.col = col;
    m_edit.original = m_formulaFull;
    m_edit.view = m_view->viewState();
    m_editRich = jp::office::sheet::RichText();
    if (mode == CellEditor::Mode::Editing && !fromBar) {
        const std::optional<jp::office::sheet::RichText> runs = m_session->richOf(sheet, row, col);
        if (runs && runs->text == initial) m_editRich = *runs;
    }
    m_editRichFirst = m_editRich;
    m_view->ensureVisible(row, col);
    m_syncingEditors = true;
    m_cellEditor->setMode(mode);
    {
        // (the entry is checked in the language of the cell's format, and not at all when the format says so)
        const grid::GridSheet &gs = m_view->sheet();
        bool noProof = false;
        const QString language = m_session->proofingLanguageOfStyle(gs.styleOf(row, col, gs.cellAt(row, col)), &noProof);
        m_cellEditor->setProofing(language, noProof);
    }
    m_cellEditor->setText(initial);
    if (!fromBar || forcedToBar) m_formulaBar->setText(initial);
    m_syncingEditors = false;
    m_cellEditor->show();
    m_cellEditor->raise();
    placeEditor();
    if (forcedToBar) {
        // (editing in the formula bar only: the strip over the cell is not shown)
        m_cellEditor->hide();
        m_formulaBar->setFocus(Qt::OtherFocusReason);
        m_formulaBar->setCursorPosition(int(initial.size()));
    }
    if (!fromBar) {
        m_cellEditor->setFocus(Qt::OtherFocusReason);
        m_cellEditor->setCursorPosition(int(initial.size()));
        m_formulaBar->setCursorPosition(int(initial.size()));
        // (the first key typed over a cell starts an entry that may be finished too)
        if (mode == CellEditor::Mode::Typing && !initial.isEmpty()) {
            m_autoTyped.clear();
            autoCompleteEntry(initial);
        }
    }
    updatePointViews();
}

void CrunchWindow::placeEditor()
{
    if (!m_edit.active) return;
    const bool onPages = m_viewKind == 2 && m_pageView && m_pageView->isVisible();
    // (over the pages, the strip is over the cell on its page, and the zoom is the pages')
    const QRect r = onPages ? m_pageView->cellRect(m_edit.row, m_edit.col) : m_view->cellRect(m_edit.row, m_edit.col);
    if (r.isEmpty() || m_edit.sheet != m_sheet) {
        m_cellEditor->hide();
        return;
    }
    // the font of the cell, as the grid shows it
    const grid::GridSheet &gs = m_view->sheet();
    const std::optional<grid::Cell> cell = gs.cellAt(m_edit.row, m_edit.col);
    const grid::CellLook &look = gs.looks().look(gs.styleOf(m_edit.row, m_edit.col, cell));
    QFont f(look.family.isEmpty() ? m_view->font().family() : grid::drawFamily(look.family));
    f.setPixelSize(std::max(9, int(std::lround(look.pointSize * 96.0 / 72.0 * (onPages ? m_pageView->zoom() : m_view->zoom())))));
    f.setBold(look.bold);
    f.setItalic(look.italic);
    m_cellEditor->setFont(f);
    // as wide as the cell, and wider as the text grows, as far as the edge of the grid
    const QRect vp = onPages ? m_pageView->viewport()->rect() : m_view->viewport()->rect();
    const int want = QFontMetrics(f).horizontalAdvance(m_cellEditor->text()) + 16;
    const int width = std::max(r.width(), std::min(want, std::max(r.width(), vp.right() - r.left())));
    m_cellEditor->setGeometry(r.left(), r.top(), width, r.height());
    m_cellEditor->show();
}

void CrunchWindow::setSpellAsYouType(bool on)
{
    jp::setSpellAsYouType(on);   // (the suite's one choice; every open editor follows)
}

void CrunchWindow::setAutoComplete(bool on)
{
    m_autoComplete = on;
    Settings::get().setValue(QStringLiteral("crunch/autoComplete"), on);
}

void CrunchWindow::setShowZeros(bool on)
{
    if (m_view->showZeros() == on) return;
    m_view->setShowZeros(on);
    syncPanes();
    if (m_session && m_session->viewsChanged()) setWindowModified(true);
}

void CrunchWindow::setEditInCell(bool on)
{
    m_editInCell = on;
    Settings::get().setValue(QStringLiteral("crunch/editInCell"), on);
}

void CrunchWindow::setGridlineColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_view->setGridlineColor(color);
    Settings::get().setValue(QStringLiteral("crunch/gridColor"), color.name());
}

bool CrunchWindow::sheetTabsShown() const { return Settings::get().value(QStringLiteral("crunch/showSheetTabs"), true).toBool(); }

void CrunchWindow::setSheetTabsShown(bool on)
{
    Settings::get().setValue(QStringLiteral("crunch/showSheetTabs"), on);
    m_sheetTabRow->setVisible(!m_tabSheets.isEmpty() && on);
}

bool CrunchWindow::scrollBarsShown() const { return Settings::get().value(QStringLiteral("crunch/showScrollBars"), true).toBool(); }

void CrunchWindow::setScrollBarsShown(bool on)
{
    Settings::get().setValue(QStringLiteral("crunch/showScrollBars"), on);
    const Qt::ScrollBarPolicy policy = on ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff;
    m_view->setHorizontalScrollBarPolicy(policy);
    m_view->setVerticalScrollBarPolicy(policy);
}

int CrunchWindow::noteDisplay() const { return std::clamp(Settings::get().value(QStringLiteral("crunch/noteDisplay"), 0).toInt(), 0, 2); }

void CrunchWindow::setNoteDisplay(int how)
{
    how = std::clamp(how, 0, 2);
    Settings::get().setValue(QStringLiteral("crunch/noteDisplay"), how);
    m_view->setNoteMarks(how < 2);
    hideHoverTip();
}

int CrunchWindow::defaultZoom() const { return std::clamp(Settings::get().value(QStringLiteral("crunch/defaultZoom"), 100).toInt(), 10, 400); }

void CrunchWindow::setDefaultZoom(int percent) { Settings::get().setValue(QStringLiteral("crunch/defaultZoom"), std::clamp(percent, 10, 400)); }

bool CrunchWindow::removePersonalOnSave() const { return privacy::removeOnSave(); }

void CrunchWindow::setRemovePersonalOnSave(bool on) { privacy::setRemoveOnSave(on); }

void CrunchWindow::setStandardColumnWidth(double shown)
{
    if (!m_session || m_sheet < 0 || shown <= 0 || !editingAllowed()) return;
    const int mdw = m_view->sheet().looks().maxDigitWidth();
    const crunch::EditSession::Outcome o = m_session->setDefaultSizes(m_sheet, grid::GridSheet::widthOfShown(shown, mdw), std::nullopt, tr("Default Width"));
    if (!o.ok) notice(tr("Default Width"), o.problem);
}

void CrunchWindow::setDragEditing(bool on)
{
    m_view->setDragEditing(on);
    Settings::get().setValue(QStringLiteral("crunch/dragEditing"), on);
}

void CrunchWindow::setFixedDecimals(int places)
{
    m_fixedDecimals = std::clamp(places, -crunch::kMaxFixedDecimals, crunch::kMaxFixedDecimals);
    Settings::get().setValue(QStringLiteral("crunch/fixedDecimals"), m_fixedDecimals);
}

// After a key typed in the cell: when one text in the column starts with what is typed, the rest of it is put in and selected (the next key replaces it, Backspace takes it away, Enter keeps it).
void CrunchWindow::autoCompleteEntry(const QString &text)
{
    const bool grew = text.size() > m_autoTyped.size();
    m_autoTyped = text;
    if (!m_autoComplete || !m_edit.active || !grew || m_cellEditor->cursorPosition() != text.size() || m_edit.sheet != m_sheet) return;
    if (!m_autoColumnKnown) {
        m_autoColumn = crunch::columnTextsAround(*m_session, m_edit.sheet, m_edit.row, m_edit.col);
        m_autoColumnKnown = true;
    }
    const QString whole = crunch::autoCompleted(m_autoColumn, text);
    if (whole.isEmpty()) return;
    // (the entry's own capitals are shown, and what was typed stays before the selected rest)
    const QString shown = whole;
    m_syncingEditors = true;
    m_cellEditor->setText(shown);
    m_cellEditor->setSelection(int(shown.size()), -int(shown.size() - text.size()));
    m_formulaBar->setText(shown);
    m_syncingEditors = false;
}

void CrunchWindow::setEnterMove(EnterMove move)
{
    m_enterMove = move;
    Settings::get().setValue(QStringLiteral("crunch/enterMove"), int(move));
}

QStringList CrunchWindow::customListLines() const
{
    return Settings::get().value(QStringLiteral("crunch/customLists")).toStringList();
}

// The lists of lines of text as the session has them: items between commas, trimmed, with the limits of what one may hold; `kept` gets the lines as they are then written.
static QList<QStringList> parseCustomLists(const QStringList &lines, QStringList *kept)
{
    QList<QStringList> lists;
    for (const QString &line : lines) {
        QStringList items;
        for (const QString &item : line.split(QLatin1Char(','))) {
            const QString t = item.trimmed();
            if (!t.isEmpty() && t.size() <= crunch::EditSession::kMaxCustomItemChars && items.size() < crunch::EditSession::kMaxCustomListItems) items << t;
        }
        if (items.size() < 2 || lists.size() >= crunch::EditSession::kMaxCustomLists) continue;   // (a list of one item makes no series)
        if (kept) *kept << items.join(QStringLiteral(", "));
        lists << items;
    }
    return lists;
}

QStringList CrunchWindow::customListLinesRead() const
{
    QStringList lines;
    parseCustomLists(customListLines(), &lines);
    return lines;
}

// What was typed in Options: the lists are kept in the settings (only when they differ from what is there) and given to the session.
void CrunchWindow::setCustomListLines(const QStringList &lines)
{
    QStringList kept, was;
    const QList<QStringList> lists = parseCustomLists(lines, &kept);
    parseCustomLists(customListLines(), &was);   // (the lists as they stand are compared as they are read: only a change of the lists is written)
    if (kept != was) Settings::get().setValue(QStringLiteral("crunch/customLists"), kept);
    if (m_session) m_session->setCustomLists(lists);
}

// The lists the settings hold, given to a session as they are (nothing is written: a workbook opening does not change the person's settings).
void CrunchWindow::applyCustomListLines()
{
    if (m_session) m_session->setCustomLists(parseCustomLists(customListLines(), nullptr));
}

bool CrunchWindow::commitEdit(CellEditor::Way way)
{
    if (m_shapeEditor) endShapeTextEdit(true);   // (the words typed in a shape are in it before the workbook is saved or anything else is done)
    if (!m_edit.active) return true;
    returnToEditSheet();   // (an entry made while pointing at another sheet is put in its own cell, and the selection goes on from there)
    // (a number typed over a cell gets its decimal point where Options says; what was edited in the cell, or in the formula bar, is entered as it is)
    const QString text = m_cellEditor->mode() == CellEditor::Mode::Typing && !m_formulaBar->hasFocus() ? crunch::withFixedDecimals(m_cellEditor->text(), m_fixedDecimals, QLocale().decimalPoint()) : m_cellEditor->text();
    // What F2 showed, put in again as it is (Enter, or a click on another cell), is not a change: nothing is put in, there is nothing to undo, and the cell keeps what it had (a formula
    // with a function this program lacks keeps the result the file stored, and is not written again as this program reads it back)
    const bool richNow = m_editRich.text == text && !m_editRich.isEmpty();
    const bool sameRuns = m_editRich.text == m_editRichFirst.text && m_editRich.runs == m_editRichFirst.runs && m_editRich.fonts == m_editRichFirst.fonts;
    // (Ctrl+Shift+Enter makes an array of what is typed even when it is the cell's own text: a formula in a cell that is not part of an array becomes one)
    const bool asArray = way == CellEditor::Way::Array && CellEditor::isFormulaEntry(text);
    if (!asArray && m_cellEditor->mode() == CellEditor::Mode::Editing && text == m_session->editText(m_edit.sheet, m_edit.row, m_edit.col)) {
        // (the text is as it was: only the formatting inside it may be new)
        if (!sameRuns || (!richNow && !m_editRichFirst.isEmpty())) {
            const crunch::EditSession::Outcome o = m_session->setRichText(m_edit.sheet, m_edit.row, m_edit.col, richNow ? m_editRich : jp::office::sheet::RichText(), tr("Format Text"));
            if (!o.ok) {
                notice(tr("Format Text"), o.problem);
                return false;
            }
        }
        finishEdit(way);
        return true;
    }
    const qint64 before = m_loader.changesMade();
    const int stackBefore = m_session->undoStack()->index();
    // Ctrl+Enter puts the entry in every selected cell
    const grid::GridRange block = m_view->selection().range;
    if ((way == CellEditor::Way::Fill || way == CellEditor::Way::Array) && m_edit.sheet == m_sheet && refuseSeveralRanges(way == CellEditor::Way::Fill ? tr("Fill") : tr("Array Formula"))) return false;
    const bool fill = way == CellEditor::Way::Fill && m_edit.sheet == m_sheet && !m_view->selection().isOneCell();
    auto enter = [&](bool checkRule) {
        if (asArray) {
            // (the selected block, or the cell alone when the selection is elsewhere)
            const bool here = m_edit.sheet == m_sheet && block.contains(m_edit.row, m_edit.col);
            return here ? m_session->typeArray(m_edit.sheet, block.row1, block.col1, block.row2, block.col2, text) : m_session->typeArray(m_edit.sheet, m_edit.row, m_edit.col, m_edit.row, m_edit.col, text);
        }
        return fill ? m_session->typeInto(m_edit.sheet, block.row1, block.col1, block.row2, block.col2, m_edit.row, m_edit.col, text, checkRule)
                    : m_session->type(m_edit.sheet, m_edit.row, m_edit.col, text, checkRule, richNow ? &m_editRich : nullptr);
    };
    crunch::EditSession::Outcome o = enter(true);
    if (!o.ok && o.rule) {
        // the rule for the cell does not allow it: a rule that stops is told, the others ask whether to go on
        if (askAboutRule(o)) {
            o = enter(false);
        } else {
            QLineEdit *w = m_formulaBar->hasFocus() ? static_cast<QLineEdit *>(m_formulaBar) : static_cast<QLineEdit *>(m_cellEditor);
            w->setFocus(Qt::OtherFocusReason);
            return false;
        }
    }
    if (!o.ok) {
        // the entry stays as it was typed, with the cursor where the fault is
        QLineEdit *w = m_formulaBar->hasFocus() ? static_cast<QLineEdit *>(m_formulaBar) : static_cast<QLineEdit *>(m_cellEditor);
        notice(o.problemAt >= 0 ? tr("Formula") : tr("Edit"), o.problem);
        if (o.problemAt >= 0) w->setCursorPosition(std::min<int>(o.problemAt, int(text.size())));
        w->setFocus(Qt::OtherFocusReason);
        return false;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
    if (m_session->undoStack()->index() > stackBefore) widenForEntry(m_edit.sheet, m_edit.row, m_edit.col);   // (an entry that made no step has none to widen in)
    if (!fill && !asArray) linkEntry(text);
    if (asArray && m_edit.sheet == m_sheet) {
        // (the array is what is selected, as the entry left it)
        const jp::office::sheet::CellRange made = m_session->arrayAt(m_edit.sheet, m_edit.row, m_edit.col);
        if (made.valid) m_view->selectRange(made.row1, made.col1, made.row2, made.col2);
    }
    finishEdit(way);
    return true;
}

// An entry that is a web or email address on its own becomes a link in its cell (when Options > Proofing turns web addresses into links as they are typed); never a formula.
void CrunchWindow::linkEntry(const QString &text)
{
    if (!Settings::get().value(QStringLiteral("proof/autolink"), true).toBool() || CellEditor::isFormulaEntry(text)) return;
    const std::optional<jp::autotext::Fix> address = jp::autotext::linkWord(text);
    if (!address || address->from != 0 || address->to != int(text.size())) return;
    jp::office::sheet::LinkSpec link;
    link.range = jp::office::sheet::CellRange{m_edit.row, m_edit.col, m_edit.row, m_edit.col, true};
    link.target = address->with;
    link.display = text;
    if (m_session->anchors().linkAt(m_edit.sheet, m_edit.row, m_edit.col) || !m_session->checkLink(m_edit.sheet, link.range, link).ok) return;
    m_session->setLink(m_edit.sheet, link.range, link, tr("Put In a Link"));
}

void CrunchWindow::finishEdit(CellEditor::Way way)
{
    if (m_helper) m_helper->close();
    m_cellEditor->hide();
    const quint32 row = m_edit.row, col = m_edit.col;
    m_edit.active = false;
    m_linkBarId = -1;   // (the bar is the cell's again: it showed a picked shape's link, which a cell entry is not)
    m_linkTyping = false;
    m_editRich = m_editRichFirst = jp::office::sheet::RichText();
    updatePointViews();   // (the outlines go, and the colors of the text in both lines)
    if (!m_calculating && !m_loading) setStatus(tr("Ready"));
    m_view->setFocus(Qt::OtherFocusReason);
    using Way = CellEditor::Way;
    // Tab after Tab goes on along the row, and Enter then goes down to the column the Tabs began in
    if (way == Way::Tab || way == Way::ShiftTab) {
        if (m_tabOriginCol < 0 || m_tabRow != qint64(row)) {
            m_tabOriginCol = col;
            m_tabRow = row;
        }
    }
    const bool backToOrigin = way == Way::Enter && m_enterMove == EnterMove::Down && m_tabOriginCol >= 0 && m_tabRow == qint64(row);
    const qint64 origin = m_tabOriginCol;
    m_finishing = true;
    switch (way) {
    case Way::Stay:
    case Way::Array:
    case Way::Fill: break;
    case Way::Enter:
    case Way::ShiftEnter: {
        // (Shift goes the other way)
        const bool back = way == Way::ShiftEnter;
        switch (m_enterMove) {
        case EnterMove::Down: m_view->moveAfterEnter(back); break;
        case EnterMove::Up: m_view->moveAfterEnter(!back); break;
        case EnterMove::Right: m_view->moveAfterTab(back); break;
        case EnterMove::Left: m_view->moveAfterTab(!back); break;
        case EnterMove::Stay: break;
        }
        break;
    }
    case Way::Tab: m_view->moveAfterTab(false); break;
    case Way::ShiftTab: m_view->moveAfterTab(true); break;
    case Way::Up: m_view->moveAfterArrow(-1, 0); break;
    case Way::Down: m_view->moveAfterArrow(1, 0); break;
    case Way::Left: m_view->moveAfterArrow(0, -1); break;
    case Way::Right: m_view->moveAfterArrow(0, 1); break;
    }
    if (backToOrigin && m_view->selection().isOneCell()) m_view->selectCell(m_view->selection().activeRow, origin);
    if (way != Way::Tab && way != Way::ShiftTab) m_tabOriginCol = m_tabRow = -1;
    else m_tabRow = m_view->selection().activeRow;
    m_finishing = false;
    updateBars();
    updateQuickAnalysis();
}

void CrunchWindow::cancelEdit()
{
    if (!m_edit.active) return;
    returnToEditSheet();   // (Esc puts everything back, the sheet that was shown too)
    if (m_helper) m_helper->close();
    m_cellEditor->hide();
    m_edit.active = false;
    m_linkBarId = -1;   // (the bar is the cell's again: it showed a picked shape's link, which a cell entry is not)
    m_linkTyping = false;
    m_editRich = m_editRichFirst = jp::office::sheet::RichText();
    updatePointViews();
    if (m_edit.view.valid && m_view->viewState().valid) m_view->setViewState(m_edit.view);   // (the sheet is scrolled as it was, and the cell with the cursor is where it was)
    if (!m_calculating && !m_loading) setStatus(tr("Ready"));
    m_view->setFocus(Qt::OtherFocusReason);
    updateBars();
    updateQuickAnalysis();
}

void CrunchWindow::onCellsChanged(int sheet, const std::vector<jp::grid::ValueStore::Item> &cells)
{
    if (m_objects) m_objects->cellsChanged(cells);
    if (!m_undoing) scheduleBarcodeSync();
    noteRowsChanged(sheet, cells);
    if (sheet == m_sheet && m_view->sheet().showFormulas() && !cells.empty()) {
        // (formulas typed while the formulas show widen their columns if they need: only the cells told of are measured)
        std::vector<std::pair<quint32, quint32>> places;
        for (size_t i = 0; i < cells.size() && i < 2000; ++i) places.emplace_back(cells[i].row, cells[i].col);
        m_view->formulaCellsChanged(places);
    }
    m_errorListValid = false;
    if (sheet == m_sheet && m_view->valuesChanged(sheet, cells)) updateBars();
    if (m_undoing && !cells.empty()) {
        // Undo and Redo show the cell they changed
        if (sheet != m_sheet) setActiveSheet(sheet);
        m_view->selectCell(cells.front().row, cells.front().col);
        m_view->ensureVisible(cells.front().row, cells.front().col);
    }
}

void CrunchWindow::clearSelection()
{
    if (m_edit.active || !editingAllowed()) return;
    const grid::Selection &sel = m_view->selection();
    const qint64 before = m_loader.changesMade();
    crunch::EditSession::Outcome o;
    if (m_view->hasSeveralRanges()) {
        // (every selected range is cleared, in one step)
        std::vector<jp::office::sheet::CellRange> ranges;
        for (const grid::GridRange &r : m_view->allRanges()) ranges.push_back(jp::office::sheet::CellRange{quint32(std::max<qint64>(0, r.row1)), quint32(std::max<qint64>(0, r.col1)), quint32(std::max<qint64>(0, r.row2)), quint32(std::max<qint64>(0, r.col2)), true});
        o = m_session->clearRanges(m_sheet, ranges);
    } else {
        o = m_session->clear(m_sheet, sel.range.row1, sel.range.col1, sel.range.row2, sel.range.col2);
    }
    if (!o.ok) notice(tr("Clear"), o.problem);
    else if (m_loader.changesMade() != before) m_calculating = true;
}

// Undo and Redo: a step that would take a password's protection off (the undoing of putting it on, the redoing of taking it off) asks for the password first, so that undoing is no way
// round a password.
void CrunchWindow::undoRedo(bool redo)
{
    QUndoStack *u = undoStack();
    if (!u || m_edit.active || m_saving || m_passwordJob || m_argsDialog) return;
    if (m_applying || m_session->isSlicing()) {
        setStatus(tr("A large change is still being made. It can be changed again when that is done."));
        return;
    }
    if (redo ? !u->canRedo() : !m_session->canUndo()) return;
    jp::office::sheet::PasswordHash guard;
    QString what;
    if (m_session->stepDropsPassword(redo, &guard, &what)) {
        askPassword(what, guard, [this, redo] { undoRedoNow(redo); });
        return;
    }
    undoRedoNow(redo);
}

// Repeat: the last command done again on the cells selected now (F4; Ctrl+Y while there is nothing to redo). While a formula is being typed F4 is the key that changes the fixed parts of a reference.
void CrunchWindow::runRepeat()
{
    if (m_edit.active) {
        if (auto *line = qobject_cast<QLineEdit *>(QApplication::focusWidget()); line && formulaTyped(line)) cycleFixedParts(line);
        return;
    }
    if (m_saving || m_applying || m_argsDialog) return;
    // (F4 is the grid's: a box of text of the window that has the focus, the Name box or the find box, keeps its key)
    if (QWidget *w = QApplication::focusWidget(); w && w != m_view && !m_view->isAncestorOf(w) && (qobject_cast<QLineEdit *>(w) || qobject_cast<QTextEdit *>(w) || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QAbstractSpinBox *>(w))) return;
    m_repeat->run();
}

void CrunchWindow::updateRepeatActions()
{
    const bool open = m_session && !m_saving && !isReadOnly() && !m_argsDialog && !m_applying;
    act("edit.repeat")->setEnabled(open && m_repeat->available());
    m_repeatCtrlY->setEnabled(open && m_repeat->ctrlYEnabled());
    act("edit.repeat")->setToolTip(jp::plainToolTip(m_repeat->tip()));
}

// The steps the history list on Undo or Redo shows, newest (nearest) first, and doing the first `count` of them.
QMenu *CrunchWindow::buildHistoryMenu(QWidget *owner, bool redo)
{
    return new jp::UndoHistoryMenu(redo, [this, redo] {
        QStringList names;
        QUndoStack *u = undoStack();
        if (!u || !m_session) return names;
        if (redo) {
            for (int i = u->index(); i < u->count() && names.size() < jp::UndoHistoryMenu::kMaxShown; ++i) names << u->text(i);
        } else {
            for (int i = u->index() - 1; i >= m_session->firstUndoableIndex() && names.size() < jp::UndoHistoryMenu::kMaxShown; --i) names << u->text(i);
        }
        return names;
    }, [this, redo](int count) { stepThroughHistory(redo, count); }, owner);
}

void CrunchWindow::stepThroughHistory(bool redo, int count)
{
    int done = 0;
    for (int i = 0; i < count; ++i) {
        QUndoStack *u = undoStack();
        const int before = u ? u->index() : 0;
        undoRedo(redo);
        if (!u || u->index() == before) break;   // (a step that was refused, or that waits for a password, or that is still being made in slices, ends the run)
        ++done;
    }
    // (a run that stopped says how far it got)
    if (done < count) setStatus(redo ? tr("Redid %1 of %n action(s)", nullptr, count).arg(done) : tr("Undid %1 of %n action(s)", nullptr, count).arg(done));
}

void CrunchWindow::undoRedoNow(bool redo)
{
    QUndoStack *u = undoStack();
    if (!u || m_edit.active || m_saving || m_applying || m_argsDialog || m_session->isSlicing()) return;
    if (redo ? !u->canRedo() : !m_session->canUndo()) return;
    const qint64 before = m_loader.changesMade();
    const QString what = redo ? u->redoText() : u->undoText();
    m_undoing = true;
    if (redo) u->redo();
    else u->undo();
    m_undoing = false;
    if (m_loader.changesMade() != before) m_calculating = true;
    setStatus(redo ? tr("Redone: %1").arg(what) : tr("Undone: %1").arg(what));
}

} // namespace jp

namespace jp {

bool CrunchWindow::worksOnSeveralRanges(const QString &id)
{
    // (the commands that do not read or change the selected cells, or that do so on every range: the rest work on one range, so each says so and does nothing when several are selected. A command
    // that is new is on neither list, and so refuses: it is put here when it is known to be right with several ranges)
    static const char *const prefixes[] = {"file.", "help.", "view.", "win.", "zoom.", "sheetopt.", "protect.", "hf.", "chartdesign.", "object.", "sheet.", "margins.", "orient.", "size.", "page.", "pagesetup.",
                                           "titles.", "insert.control.", "insert.shape.", "insert.equation"};
    static const char *const exact[] = {"edit.undo", "edit.redo", "edit.selectAll", "edit.find", "edit.clear.contents", "find.find", "find.replace", "find.next", "find.goto", "find.replaceFonts",
                                        "printarea.clear", "format.defaultHeight", "format.defaultWidth", "comments.next", "comments.prev", "notes.next", "notes.prev", "notes.showAll",
                                        "insert.headerFooter", "insert.icons", "insert.object.chart", "insert.object.page", "insert.onlinePicture", "insert.picture", "insert.symbol", "insert.textBox",
                                        "insert.textBox.draw", "outline.auto", "outline.clear", "outline.settings", "review.accessibility", "review.statistics", "review.thesaurus",
                                        "formulas.calcAuto", "formulas.calcBeforeSave", "formulas.calcManual", "formulas.calcNoTables", "formulas.calculate", "formulas.calculateEverything",
                                        "formulas.calculateSheet", "formulas.circular", "formulas.errorChecking", "formulas.evaluate", "formulas.insertFunction", "formulas.iteration", "formulas.names",
                                        "formulas.nextError", "formulas.options", "formulas.precision", "formulas.previousError", "formulas.rebuildAndCalculate", "formulas.removeArrows",
                                        "formulas.traceDependents", "formulas.traceError", "formulas.tracePrecedents", "formulas.useName"};
    for (const char *p : prefixes)
        if (id.startsWith(QLatin1String(p))) return true;
    for (const char *e : exact)
        if (id == QLatin1String(e)) return true;
    return false;
}

bool CrunchWindow::refuseSeveralRanges(const QString &what)
{
    if (!m_view || !m_view->hasSeveralRanges()) return false;
    notice(what, tr("That can't be done on several ranges at once. Select one range, and try again."));
    return true;
}

} // namespace jp
