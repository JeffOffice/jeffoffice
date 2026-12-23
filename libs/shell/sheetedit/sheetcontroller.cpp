#include "sheetedit/sheetcontroller.h"

#include "sheetedit/sheetcommands.h"

#include "app/sheettabs.h"
#include "grid/look.h"
#include "grid/text.h"
#include "sheetedit/gotospecial.h"

#include <QCoreApplication>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPalette>
#include <QUndoStack>

#include <algorithm>
#include <cmath>

namespace jp::crunch {

namespace {
using jp::office::sheet::CellRange;

CellRange cellsOf(const grid::GridRange &g)
{
    CellRange r;
    r.valid = true;
    r.row1 = quint32(std::max<qint64>(0, g.row1));
    r.col1 = quint32(std::max<qint64>(0, g.col1));
    r.row2 = quint32(std::max<qint64>(0, g.row2));
    r.col2 = quint32(std::max<qint64>(0, g.col2));
    return r;
}
} // namespace

SheetController::SheetController(QObject *parent)
    : QObject(parent)
{
}

SheetCommands *SheetController::commands()
{
    if (!m_commands) m_commands = new SheetCommands(this);
    return m_commands;
}

// The rows of the sheet shown whose height follows what is in them are measured (autoheights.h): a few slices of counted work, as many as an edit may take; what is left waits for the next edit.
void SheetController::settleHeights()
{
    constexpr int kSlicesPerEdit = 8;
    if (!m_takeBatches || m_settling || !m_session || !m_loaded || !m_loaded->calc || !m_loaded->book || !m_p.view || m_sheet < 0 || m_autoHeights.applying()) return;
    const auto &sheets = m_loaded->book->info().sheets;
    if (m_sheet >= int(sheets.size()) || sheets[size_t(m_sheet)].kind != jp::office::sheet::SheetKind::Worksheet || !m_session->canEdit(nullptr)) return;
    m_settling = true;
    for (int slice = 0; slice < kSlicesPerEdit; ++slice)
        if (!m_autoHeights.step(m_session, m_loaded->calc.get(), m_p.view, m_sheet)) break;
    m_settling = false;
}

void SheetController::attach(const Parts &parts, grid::ValueStore *values)
{
    m_p = parts;
    m_values = values;
    // (a pane scrolled, or a sheet drawn from another top row, has rows in view that were not when the last edit ended: they are measured as the window's are)
    if (m_p.view) connect(m_p.view, &grid::GridView::viewChanged, this, [this] { settleHeights(); });
}

void SheetController::setSession(EditSession *session, WorkbookLoader *loader, bool takeBatches)
{
    if (m_session) disconnect(m_session, nullptr, this, nullptr);
    if (m_loader) disconnect(m_loader, nullptr, this, nullptr);
    m_session = session;
    m_loader = loader;
    m_loaded = loader ? loader->result() : nullptr;
    m_takeBatches = takeBatches;
    m_note.clear();
    m_tabOriginCol = m_tabRow = -1;   // (a run of Tabs is of the workbook that was open)
    if (!takeBatches) return;
    if (loader) connect(loader, &WorkbookLoader::calcBatch, this, &SheetController::onBatch);
    if (session) {
        connect(session, &EditSession::cellsChanged, this, [this](int sheet, const std::vector<jp::grid::ValueStore::Item> &cells) {
            m_autoHeights.noteChanged(sheet, cells);
            if (cellsChanged(sheet, m_sheet, cells)) refreshBar();
            Q_EMIT redrawn();
        });
        // (the rows are measured at the end of each edit, when the stack of Undo has taken the step: the step is whole then)
        connect(session->undoStack(), &QUndoStack::indexChanged, this, [this] { settleHeights(); });
        connect(session, &EditSession::sheetsChanged, this, [this] {
            // (a sheet inserted, deleted, hidden, or brought back by a step or by Undo: the tabs are made again, and a sheet shown that is gone gives way to the tab beside where it was)
            const int oldTab = m_tabSheets.indexOf(m_sheet);
            fillTabs();
            Q_EMIT redrawn();
            if (!m_loaded || !m_loaded->book || m_tabSheets.isEmpty()) return;
            const auto &sheets = m_loaded->book->info().sheets;
            const bool stillShown = m_sheet >= 0 && m_sheet < int(sheets.size()) && !sheets[m_sheet].deleted && sheets[m_sheet].state == jp::office::sheet::SheetState::Visible;
            if (stillShown) return;
            showSheet(m_tabSheets[std::max(0, std::min(oldTab, int(m_tabSheets.size()) - 1))]);
            fillTabs();
        });
        // (what a command of formats, sizes, hiding, merging, or moving cells changed is drawn: the looks are made again, and the geometry of the sheet shown is made again, keeping the view)
        connect(session, &EditSession::stylesChanged, this, [this] {
            if (!m_p.view) return;
            m_p.view->sheet().resetLooks();
            m_p.view->viewport()->update();
            Q_EMIT redrawn();
        });
        connect(session, &EditSession::sizesChanged, this, [this](int sheet) {
            m_autoHeights.noteWidths(sheet);
            if (m_loaded && sheet >= 0 && size_t(sheet) < m_loaded->geometry.size()) m_loaded->geometry[size_t(sheet)].reset();
            if (sheet == m_sheet) {   // (a width or height that changed: the sheet is shown again from its own sizes)
                showSheet(m_sheet, true);
                placeEditor();
            }
            Q_EMIT redrawn();
        });
        connect(session, &EditSession::cellsMoved, this, [this](const jp::office::sheet::StructEdit &edit) {
            if (!m_loaded) return;
            m_autoHeights.noteMoved(edit);
            for (const int sheet : {edit.sheet, edit.toSheet})
                if (sheet >= 0 && size_t(sheet) < m_loaded->geometry.size()) m_loaded->geometry[size_t(sheet)].reset();
            if (m_sheet == edit.sheet || (edit.kind == jp::office::sheet::StructEdit::Kind::Move && m_sheet == edit.toSheet)) showSheet(m_sheet, true);
            Q_EMIT redrawn();
        });
    }
}

void SheetController::wireHosted()
{
    if (m_connected || !m_p.view) return;
    m_connected = true;
    m_hosted = true;
    grid::GridView *v = m_p.view;
    connect(v, &grid::GridView::selectionChanged, this, [this] {
        endTabRunIfLeft();
        showName();
        if (!m_edit.active) refreshBar();
    });
    connect(v, &grid::GridView::typingStarted, this, [this](const QString &text) { beginEdit(text, CellEditor::Mode::Typing, false); });
    connect(v, &grid::GridView::editRequested, this, [this] {
        if (m_edit.active || !m_session || !mayEdit()) return;
        const grid::Selection &sel = m_p.view->selection();
        beginEdit(m_session->editText(m_sheet, quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol))), CellEditor::Mode::Editing, false);
    });
    connect(v, &grid::GridView::clearRequested, this, &SheetController::clearSelection);
    connect(v, &grid::GridView::viewChanged, this, [this] { placeEditor(); });
    connect(v, &grid::GridView::zoomChanged, this, [this] { placeEditor(); });
    connect(v, &grid::GridView::fillRequested, this, &SheetController::fillDragged);
    connect(v, &grid::GridView::moveRequested, this, &SheetController::moveDragged);
    // (a click on another cell ends the entry first, as it does in the window: one that cannot be put in keeps the click from moving the cursor)
    v->setClickGuard([this] { return commitEdit(CellEditor::Way::Stay); });
    v->installEventFilter(this);
    if (m_p.formulaBar) m_p.formulaBar->installEventFilter(this);
    if (m_p.editor) {
        m_p.editor->installEventFilter(this);
        connect(m_p.editor, &CellEditor::finished, this, [this](CellEditor::Way way) { commitEdit(way); });
        connect(m_p.editor, &CellEditor::cancelled, this, &SheetController::cancelEdit);
        connect(m_p.editor, &QLineEdit::textEdited, this, [this](const QString &text) {
            if (m_syncing) return;
            m_syncing = true;
            if (m_p.formulaBar) m_p.formulaBar->setText(text);
            m_syncing = false;
            placeEditor();
        });
    }
    if (m_p.formulaBar) {
        connect(m_p.formulaBar, &QLineEdit::textEdited, this, [this](const QString &text) {
            if (m_syncing) return;
            if (!m_edit.active) {
                beginEdit(text, CellEditor::Mode::Editing, true);
                if (m_p.editor) m_p.editor->typedElsewhere(text);
                return;
            }
            m_syncing = true;
            if (m_p.editor) {
                m_p.editor->setText(text);
                m_p.editor->typedElsewhere(text);
            }
            m_syncing = false;
            placeEditor();
        });
        connect(m_p.formulaBar, &QLineEdit::returnPressed, this, [this] { commitEdit(CellEditor::Way::Enter); });
    }
    if (m_p.nameBox) connect(m_p.nameBox, &QLineEdit::returnPressed, this, [this] {
        if (commitEdit()) goTo(m_p.nameBox->text().trimmed());
    });
    if (m_p.tabs) connect(m_p.tabs, &QTabBar::currentChanged, this, &SheetController::tabChanged);
}

bool SheetController::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::KeyPress) return QObject::eventFilter(watched, event);
    auto *k = static_cast<QKeyEvent *>(event);
    const bool undo = k->matches(QKeySequence::Undo), redo = k->matches(QKeySequence::Redo);
    if (!undo && !redo) {
        // (Escape in the formula bar gives the entry up; Enter in it finishes it, which returnPressed does)
        if (watched == m_p.formulaBar && k->key() == Qt::Key_Escape && m_edit.active) {
            cancelEdit();
            return true;
        }
        return QObject::eventFilter(watched, event);
    }
    // (in a line being typed in, the line's own Undo takes the keys)
    if (m_edit.active) return QObject::eventFilter(watched, event);
    if (undo) this->undo();
    else this->redo();
    return true;
}

// ---- what a calculation tells

SheetController::Batch SheetController::applyBatch(const std::shared_ptr<CalcBatch> &batch, const std::shared_ptr<LoadedBook> &loaded, int shownSheet)
{
    Batch r;
    if (!loaded || !batch || !m_values) return r;
    // (the items name cells by the ids of their rows and columns, which edits of rows and columns leave as they are: what was in flight when one was made lands on the right cell; those for cells
    // that an edit moved one by one after they were worked out are let go of, and the formulas are worked out again)
    if (loaded->calc) loaded->calc->valuesTaken(qint64(batch->items.size()));   // (what was told and is not taken is in flight: Calculation::resultsInFlight)
    if (m_session) m_session->dropStale(&batch->items);
    if (m_session) m_session->dropRemovedSheets(&batch->items);   // (results for a sheet that Undo took away while it was being worked out)
    if (m_session) m_session->noteResults(batch->items);   // (before the store has them: it says what the engine had before)
    m_values->apply(batch->items);
    // (the grid and the objects want places, as the cells are now)
    r.shown = m_session ? m_session->placed(batch->items) : batch->items;
    r.active = m_p.view && m_p.view->valuesChanged(shownSheet, r.shown);
    if (batch->last && m_session) m_session->pruneStamps(batch->epochs);
    return r;
}

void SheetController::onBatch(const std::shared_ptr<CalcBatch> &batch)
{
    const Batch r = applyBatch(batch, m_loaded, m_sheet);
    if (r.active) refreshBar();
    if (batch && batch->last) tellCalculationNote();
}

bool SheetController::cellsChanged(int sheet, int shownSheet, const std::vector<jp::grid::ValueStore::Item> &cells, const std::function<void(int)> &setSheet)
{
    if (!m_p.view) return false;
    if (sheet == shownSheet && m_p.view->sheet().showFormulas() && !cells.empty()) {
        // (formulas typed while the formulas show widen their columns if they need: only the cells told of are measured)
        std::vector<std::pair<quint32, quint32>> places;
        for (size_t i = 0; i < cells.size() && i < 2000; ++i) places.emplace_back(cells[i].row, cells[i].col);
        m_p.view->formulaCellsChanged(places);
    }
    const bool bars = sheet == shownSheet && m_p.view->valuesChanged(sheet, cells);
    if (m_undoing && !cells.empty()) {
        // Undo and Redo show the cell they changed
        if (sheet != shownSheet) {
            if (setSheet) setSheet(sheet);
            else showSheet(sheet);
        }
        m_p.view->selectCell(cells.front().row, cells.front().col);
        m_p.view->ensureVisible(cells.front().row, cells.front().col);
    }
    return bars;
}

void SheetController::tellCalculationNote()
{
    const QString now = m_session ? m_session->calculationNote() : QString();
    if (now == m_note) return;
    m_note = now;
    Q_EMIT calculationNoteChanged(now);
}

// ---- showing

void SheetController::showSheet(int sheet, bool keepView)
{
    if (!m_loaded || !m_loaded->book || !m_p.view) return;
    const auto &sheets = m_loaded->book->info().sheets;
    if (sheet < 0 || sheet >= int(sheets.size())) return;
    grid::GridData d = sheetData(*m_loaded, sheet, m_values);
    m_sheet = sheet;
    m_p.view->setData(d, keepView);
    if (m_p.tabs) {
        const int tab = m_tabSheets.indexOf(sheet);
        if (tab >= 0 && m_p.tabs->currentIndex() != tab) {
            m_switchingTabs = true;
            m_p.tabs->setCurrentIndex(tab);
            m_p.tabs->selectOnly(tab);
            m_switchingTabs = false;
        }
    }
    showName();
    refreshBar();
    Q_EMIT sheetShown(sheet);
}

grid::GridData SheetController::sheetData(const LoadedBook &loaded, int sheet, grid::ValueStore *values, bool haveCalc)
{
    const auto &sheets = loaded.book->info().sheets;
    grid::GridData d;
    d.styles = &loaded.book->styles();
    d.strings = &loaded.book->sharedStrings();
    d.dateSystem = loaded.book->info().dateSystem;
    d.sheetIndex = sheet;
    if (haveCalc && loaded.calc) {
        d.sheet = &loaded.calc->sheet(sheet);
        // (the other sheets and the names of all: the rules of conditional formatting have formulas that read them)
        const int count = std::min<int>(loaded.calc->sheetCount(), int(sheets.size()));
        for (int i = 0; i < count; ++i) {
            d.sheets.push_back(&loaded.calc->sheet(i));
            d.sheetNames.append(sheets[i].name);
        }
        d.values = values;
        if (size_t(sheet) < loaded.geometry.size()) d.geometry = loaded.geometry[size_t(sheet)];
    }
    return d;
}

void SheetController::fillTabBar(SheetTabBar *tabs, const LoadedBook &loaded, int current, QVector<int> *tabSheets, const std::function<void(int, int)> &each)
{
    tabs->clearTabs();
    tabSheets->clear();
    const auto &sheets = loaded.book->info().sheets;
    for (const int i : loaded.book->info().order) {
        if (i < 0 || i >= sheets.size() || sheets[i].deleted || sheets[i].state != jp::office::sheet::SheetState::Visible) continue;   // (hidden and very hidden sheets are kept out)
        // (the name is shown as it is: a "&" in a tab's text makes the next letter a key, and a name that has one is shown without it, unless it is doubled)
        const int tab = tabs->addTab(QString(sheets[i].name).replace(QLatin1Char('&'), QStringLiteral("&&")));
        tabs->setTabData(tab, sheets[i].name);
        tabSheets->append(i);
        if (each) each(tab, i);
        if (i == current) tabs->setCurrentIndex(tab);
    }
    tabs->selectOnly(tabs->currentIndex());
}

void SheetController::fillTabs()
{
    if (!m_p.tabs || !m_loaded || !m_loaded->book) return;
    m_switchingTabs = true;
    fillTabBar(m_p.tabs, *m_loaded, m_sheet, &m_tabSheets);
    m_switchingTabs = false;
    Q_EMIT tabsRefilled();
}

void SheetController::tabChanged(int tab)
{
    if (m_switchingTabs || (m_p.tabs && m_p.tabs->isDragging()) || tab < 0 || tab >= m_tabSheets.size()) return;
    const int sheet = m_tabSheets[tab];
    if (sheet == m_sheet) return;
    if (!commitEdit()) {
        // (the entry could not be finished: the tab goes back to the sheet it is for)
        const int back = m_tabSheets.indexOf(m_sheet);
        if (back >= 0) {
            m_switchingTabs = true;
            m_p.tabs->setCurrentIndex(back);
            m_switchingTabs = false;
        }
        return;
    }
    showSheet(sheet);
}

void SheetController::showName()
{
    // (a name box a person is typing in keeps the text; a hosted one that has the focus only because it is first in the tab order shows the selection, whatever the host did with the focus)
    if (!m_p.nameBox || !m_p.view || (m_p.nameBox->hasFocus() && !(m_hosted && !m_p.nameBox->isModified()))) return;
    m_p.nameBox->setText(m_p.view->selectionName());
}

QString SheetController::refreshBar(int sheet)
{
    if (sheet < 0) sheet = m_sheet;
    if (!m_p.formulaBar || !m_p.view || m_edit.active) return m_formulaFull;   // (the formula bar holds what is being typed)
    // The formula bar takes about 20 milliseconds to be given 32,000 characters, whenever the cursor moves on to a cell that has them: it is given a part of a long text (with "…" after it) until
    // it is clicked into or tabbed to, and the whole of it then.
    constexpr int kShown = 2000;
    QLineEdit *bar = m_p.formulaBar;
    const quint32 row = quint32(std::max<qint64>(0, m_p.view->selection().activeRow)), col = quint32(std::max<qint64>(0, m_p.view->selection().activeCol));
    m_formulaFull = m_p.view->activeCellText();
    if (m_session && m_loaded) m_formulaFull = m_session->barText(sheet, row, col, m_formulaFull);
    const QString barText = m_formulaFull.size() <= kShown || bar->hasFocus() ? m_formulaFull : m_formulaFull.left(kShown) + QChar(0x2026);
    // (the same text with the cursor at its start and nothing selected, as an edit that moved the cell leaves it: the bar is not drawn again for it)
    if (bar->text() != barText || bar->cursorPosition() != 0 || bar->hasSelectedText()) {
        bar->setText(barText);
        bar->setCursorPosition(0);
    }
    // (the bar shows the formula of the cell that fills a cell a spill fills, greyed: it is not that cell's own)
    bool filled = false;
    if (m_session && m_loaded)
        if (const auto *calc = m_session->calculation()) filled = calc->isSpillMember(sheet, row, col);
    if (filled != m_barGreyed) {
        QPalette grey = bar->palette();
        grey.setColor(QPalette::Text, grey.color(QPalette::Disabled, QPalette::Text));
        bar->setPalette(filled ? grey : QPalette());
        m_barGreyed = filled;
    }
    Q_EMIT barsRefreshed();
    return m_formulaFull;
}

void SheetController::placeEditor()
{
    if (!m_edit.active || !m_p.editor || !m_p.view) return;
    if (m_placer) {
        m_placer();
        return;
    }
    const QRect r = m_p.view->cellRect(m_edit.row, m_edit.col);
    if (r.isEmpty() || m_edit.sheet != m_sheet) {
        m_p.editor->hide();
        return;
    }
    placeEditor(r, m_p.view->viewport()->rect(), m_p.view->zoom());
}

void SheetController::placeEditor(const QRect &r, const QRect &vp, double zoom)
{
    if (!m_edit.active || !m_p.editor || !m_p.view) return;
    // the font of the cell, as the grid shows it
    const grid::GridSheet &gs = m_p.view->sheet();
    const std::optional<grid::Cell> cell = gs.cellAt(m_edit.row, m_edit.col);
    const grid::CellLook &look = gs.looks().look(gs.styleOf(m_edit.row, m_edit.col, cell));
    QFont f(look.family.isEmpty() ? m_p.view->font().family() : grid::drawFamily(look.family));
    f.setPixelSize(std::max(9, int(std::lround(look.pointSize * 96.0 / 72.0 * zoom))));
    f.setBold(look.bold);
    f.setItalic(look.italic);
    m_p.editor->setFont(f);
    // as wide as the cell, and wider as the text grows, as far as the edge of the grid
    const int want = QFontMetrics(f).horizontalAdvance(m_p.editor->text()) + 16;
    const int width = std::max(r.width(), std::min(want, std::max(r.width(), vp.right() - r.left())));
    m_p.editor->setGeometry(r.left(), r.top(), width, r.height());
    m_p.editor->show();
}

// ---- entries

bool SheetController::mayEdit(QString *why) const
{
    if (!m_session) return false;
    return m_session->canEdit(why);
}

void SheetController::openEntry(const QString &initial, CellEditor::Mode mode, bool fromBar, bool forcedToBar, int sheet, quint32 row, quint32 col, const QString &original)
{
    m_edit.active = true;
    m_edit.sheet = sheet;
    m_edit.row = row;
    m_edit.col = col;
    m_edit.original = original;
    m_edit.view = m_p.view->viewState();
    m_p.view->ensureVisible(row, col);
    m_syncing = true;
    m_p.editor->beginEntry(mode);
    {
        // (the entry is checked in the language of the cell's format, and not at all when the format says so)
        const grid::GridSheet &gs = m_p.view->sheet();
        bool noProof = false;
        const QString language = m_session ? m_session->proofingLanguageOfStyle(gs.styleOf(row, col, gs.cellAt(row, col)), &noProof) : QString();
        m_p.editor->setProofing(language, noProof);
    }
    m_p.editor->setText(initial);
    if (m_p.formulaBar && (!fromBar || forcedToBar)) m_p.formulaBar->setText(initial);
    m_syncing = false;
    m_p.editor->show();
    m_p.editor->raise();
    placeEditor();
    if (forcedToBar && m_p.formulaBar) {
        // (editing in the formula bar only: the strip over the cell is not shown)
        m_p.editor->hide();
        m_p.formulaBar->setFocus(Qt::OtherFocusReason);
        m_p.formulaBar->setCursorPosition(int(initial.size()));
    }
    if (!fromBar) {
        m_p.editor->setFocus(Qt::OtherFocusReason);
        m_p.editor->setCursorPosition(int(initial.size()));
        if (m_p.formulaBar) m_p.formulaBar->setCursorPosition(int(initial.size()));
    }
}

bool SheetController::beginEdit(const QString &initial, CellEditor::Mode mode, bool fromBar)
{
    if (m_edit.active || !m_session || !m_p.view || !m_p.editor) return false;
    QString why;
    if (!m_session->canEdit(&why)) {
        Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Edit"), why);
        return false;
    }
    const grid::Selection &sel = m_p.view->selection();
    const quint32 row = quint32(std::max<qint64>(0, sel.activeRow)), col = quint32(std::max<qint64>(0, sel.activeCol));
    const bool ofArray = mode == CellEditor::Mode::Editing && m_session->arrayAt(m_sheet, row, col).valid;
    if (!m_session->canEditCell(m_sheet, row, col, &why, ofArray)) {
        Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Edit"), why);
        return false;
    }
    m_mode = mode;
    openEntry(initial, mode, fromBar, false, m_sheet, row, col, m_formulaFull);
    Q_EMIT editingChanged(true);
    return true;
}

SheetController::Entered SheetController::enterEntry(const QString &text, CellEditor::Way way, const jp::office::sheet::RichText *rich, bool onShownSheet, const AskRule &askRule)
{
    Entered e;
    // (Ctrl+Shift+Enter makes an array of what is typed even when it is the cell's own text: a formula in a cell that is not part of an array becomes one)
    e.asArray = way == CellEditor::Way::Array && CellEditor::isFormulaEntry(text);
    // Ctrl+Enter puts the entry in every selected cell
    const grid::GridRange block = m_p.view->selection().range;
    e.fill = way == CellEditor::Way::Fill && onShownSheet && !m_p.view->selection().isOneCell();
    auto enter = [&](bool checkRule) {
        const EditSession::PersonTyping person(m_session);   // (the person's own typing: it may ask about a workbook that is not open)
        if (e.asArray) {
            // (the selected block, or the cell alone when the selection is elsewhere)
            const bool here = onShownSheet && block.contains(m_edit.row, m_edit.col);
            return here ? m_session->typeArray(m_edit.sheet, block.row1, block.col1, block.row2, block.col2, text) : m_session->typeArray(m_edit.sheet, m_edit.row, m_edit.col, m_edit.row, m_edit.col, text);
        }
        return e.fill ? m_session->typeInto(m_edit.sheet, block.row1, block.col1, block.row2, block.col2, m_edit.row, m_edit.col, text, checkRule)
                      : m_session->type(m_edit.sheet, m_edit.row, m_edit.col, text, checkRule, rich);
    };
    e.outcome = enter(true);
    if (!e.outcome.ok && e.outcome.rule) {
        // the rule for the cell does not allow it: a rule that stops is told, the others ask whether to go on
        if (askRule && askRule(e.outcome)) e.outcome = enter(false);
        else e.declined = true;
    }
    return e;
}

void SheetController::widenForCells(int sheet, const CellRange &cells)
{
    if (!m_session || !cells.valid) return;
    const auto &gs = m_p.view->sheet();
    const int mdw = std::max(1, gs.looks().maxDigitWidth());
    constexpr quint32 kColumns = 256;
    const quint32 lastCol = std::min<quint32>(cells.col2, cells.col1 + kColumns - 1);
    std::vector<double> need(lastCol - cells.col1 + 1, 0.0);
    qint64 seen = 0;
    // (one walk over the cells, not one for each column: a select-all of a big sheet costs what the sheet holds, up to the limit)
    gs.data().sheet->cells.forEachInRange(cells.row1, cells.col1, cells.row2, lastCol, [&](quint32 row, quint32 col, const jp::office::sheet::Cell &c) {
        if (++seen > kMaxWidenLooked) return false;
        if (c.hasFormula() || !gs.valueOf(row, col, c).isNumber()) return true;
        double &n = need[col - cells.col1];
        n = std::max(n, gs.fitWidthOfCell(row, col));
        return true;
    });
    for (quint32 col = cells.col1; col <= lastCol; ++col) {
        const double w = need[col - cells.col1];
        if (w > 0 && w * mdw > gs.columnWidth(col) + 0.5) m_session->widenColumnWithEntry(sheet, col, w);
    }
}

bool SheetController::commitEdit(CellEditor::Way way)
{
    if (!m_edit.active) return true;
    if (!m_session || !m_p.editor) return true;
    m_p.editor->correctAtEnd();
    const QString text = m_p.editor->text();
    if (m_p.editor->mode() == CellEditor::Mode::Editing && way != CellEditor::Way::Array && text == m_session->editText(m_edit.sheet, m_edit.row, m_edit.col)) {
        // (what F2 showed, put in again as it is, is not a change: nothing is put in, and there is nothing to undo)
        finishEntry(way);
        return true;
    }
    const Entered e = enterEntry(text, way, nullptr, m_edit.sheet == m_sheet, nullptr);
    if (!e.outcome.ok) {
        // the entry stays as it was typed, with the cursor where the fault is
        QLineEdit *w = m_p.formulaBar && m_p.formulaBar->hasFocus() ? m_p.formulaBar : static_cast<QLineEdit *>(m_p.editor);
        if (!e.outcome.problem.isEmpty())
            Q_EMIT refused(e.outcome.problemAt >= 0 ? QCoreApplication::translate("jp::CrunchWindow", "Formula") : QCoreApplication::translate("jp::CrunchWindow", "Edit"), e.outcome.problem);
        if (e.outcome.problemAt >= 0) w->setCursorPosition(std::min<int>(e.outcome.problemAt, int(text.size())));
        w->setFocus(Qt::OtherFocusReason);
        return false;
    }
    if (e.asArray && m_edit.sheet == m_sheet) {
        // (the array is what is selected, as the entry left it)
        const CellRange made = m_session->arrayAt(m_edit.sheet, m_edit.row, m_edit.col);
        if (made.valid) m_p.view->selectRange(made.row1, made.col1, made.row2, made.col2);
    }
    // (an entry that is made can still carry a sentence: a table that was not grown for it, for the size limit)
    if (!e.outcome.problem.isEmpty()) Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Edit"), e.outcome.problem);
    finishEntry(way);
    return true;
}

void SheetController::finishEntry(CellEditor::Way way)
{
    const quint32 row = m_edit.row, col = m_edit.col;
    m_p.editor->hide();
    m_edit.active = false;
    m_p.view->setFocus(Qt::OtherFocusReason);
    moveAfterEntry(way, row, col);
    refreshBar();
    tellCalculationNote();
    Q_EMIT editingChanged(false);
}

void SheetController::cancelEdit()
{
    if (!m_edit.active) return;
    m_p.editor->hide();
    m_edit.active = false;
    if (m_edit.view.valid && m_p.view->viewState().valid) m_p.view->setViewState(m_edit.view);   // (the sheet is scrolled as it was, and the cell with the cursor is where it was)
    m_p.view->setFocus(Qt::OtherFocusReason);
    refreshBar();
    Q_EMIT editingChanged(false);
}

void SheetController::moveAfterEntry(CellEditor::Way way, quint32 row, quint32 col)
{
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
        case EnterMove::Down: m_p.view->moveAfterEnter(back); break;
        case EnterMove::Up: m_p.view->moveAfterEnter(!back); break;
        case EnterMove::Right: m_p.view->moveAfterTab(back); break;
        case EnterMove::Left: m_p.view->moveAfterTab(!back); break;
        case EnterMove::Stay: break;
        }
        break;
    }
    case Way::Tab: m_p.view->moveAfterTab(false); break;
    case Way::ShiftTab: m_p.view->moveAfterTab(true); break;
    case Way::Up: m_p.view->moveAfterArrow(-1, 0); break;
    case Way::Down: m_p.view->moveAfterArrow(1, 0); break;
    case Way::Left: m_p.view->moveAfterArrow(0, -1); break;
    case Way::Right: m_p.view->moveAfterArrow(0, 1); break;
    }
    if (backToOrigin && m_p.view->selection().isOneCell()) m_p.view->selectCell(m_p.view->selection().activeRow, origin);
    if (way != Way::Tab && way != Way::ShiftTab) m_tabOriginCol = m_tabRow = -1;
    else tabRunMoved();
    m_finishing = false;
}

void SheetController::tabRunMoved()
{
    m_tabAt = m_p.view->selection();
    m_tabRow = m_tabAt.activeRow;
    m_tabSheet = m_p.view->sheet().data().sheetIndex;
}

void SheetController::endTabRunIfLeft()
{
    if (m_finishing || m_tabOriginCol < 0) return;
    if (m_p.view->sheet().data().sheetIndex == m_tabSheet && m_p.view->selection() == m_tabAt && !m_p.view->hasSeveralRanges()) return;
    m_tabOriginCol = m_tabRow = -1;
}

bool SheetController::undoRedo(bool redo, QString *what)
{
    if (!m_session || m_edit.active || m_session->isSlicing()) return false;
    QUndoStack *u = m_session->undoStack();
    if (redo ? !u->canRedo() : !m_session->canUndo()) return false;
    if (what) *what = redo ? u->redoText() : u->undoText();
    m_undoing = true;
    if (redo) u->redo();
    else u->undo();
    m_undoing = false;
    tellCalculationNote();
    return true;
}

void SheetController::undo()
{
    undoRedo(false);
}

void SheetController::redo()
{
    undoRedo(true);
}

// Going to a place shows its first cell, the one that takes what is typed; to whole rows the first row, up or down only, and to whole columns the first column, sideways only.
static void showTarget(grid::GridView *view, const GoToTarget &t)
{
    if (t.wholeRows) view->ensureRowVisible(t.range.row1);
    else if (t.wholeColumns) view->ensureColumnVisible(t.range.col1);
    else view->ensureVisible(view->selection().activeRow, view->selection().activeCol);
}

void SheetController::selectTarget(const GoToTarget &t)
{
    if (!m_p.view) return;
    if (t.wholeRows) m_p.view->selectRows(t.range.row1, t.range.row2);
    else if (t.wholeColumns) m_p.view->selectColumns(t.range.col1, t.range.col2);
    else m_p.view->selectRange(t.range.row1, t.range.col1, t.range.row2, t.range.col2);
    // (selecting a range keeps its far corner in view, as a Shift+click does, and selecting whole rows or columns scrolls nothing, as a click on a heading does)
    showTarget(m_p.view, t);
}

void SheetController::selectTargets(const QVector<GoToTarget> &targets)
{
    if (!m_p.view || targets.isEmpty()) return;
    if (targets.size() == 1) return selectTarget(targets.first());
    // (the grid's cursor is in the last of the ranges it is given: the first one typed goes last. Whole rows and columns come with every cell of them)
    std::vector<grid::GridRange> ranges;
    for (qsizetype i = 1; i <= targets.size(); ++i) {
        const jp::office::sheet::CellRange &r = targets[i % targets.size()].range;
        ranges.push_back(grid::GridRange{qint64(r.row1), qint64(r.col1), qint64(r.row2), qint64(r.col2)});
    }
    m_p.view->selectRanges(ranges);
    showTarget(m_p.view, targets.first());
}

bool SheetController::goTo(const QString &text, const std::function<void(int)> &setSheet)
{
    if (!m_session || !m_p.view) return false;
    // (an address, a cell of another sheet, whole columns or rows, the name of a range, or a list of those)
    const GoToList t = resolveGoToList(*m_session, text, m_sheet);
    if (!t.ok) {
        Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Go To"), t.problem);
        showName();
        return false;
    }
    if (t.sheet != m_sheet) {
        if (!m_tabSheets.contains(t.sheet)) {
            Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Go To"), QCoreApplication::translate("SheetController", "That sheet is hidden."));
            return false;
        }
        if (setSheet) setSheet(t.sheet);
        else showSheet(t.sheet);
    }
    selectTargets(t.targets);
    m_p.view->setFocus(Qt::OtherFocusReason);
    showName();
    return true;
}

SheetController::Filled SheetController::fillBlock(int sheet, const grid::GridRange &source, const grid::GridRange &extent, bool ctrl)
{
    Filled f;
    using Dir = EditSession::FillDirection;
    qint64 count = 0;
    if (extent.row2 > source.row2) {
        f.direction = Dir::Down;
        count = extent.row2 - source.row2;
    } else if (extent.row1 < source.row1) {
        f.direction = Dir::Up;
        count = source.row1 - extent.row1;
    } else if (extent.col2 > source.col2) {
        f.direction = Dir::Right;
        count = extent.col2 - source.col2;
    } else if (extent.col1 < source.col1) {
        f.direction = Dir::Left;
        count = source.col1 - extent.col1;
    }
    if (count <= 0 || !m_session) return f;
    f.from = cellsOf(source);
    f.count = quint32(std::min<qint64>(count, 0x7FFFFFFF));
    if (ctrl) {
        const bool single = source.rows() == 1 && source.cols() == 1;
        const bool number = single && m_session->valueAt(sheet, f.from.row1, f.from.col1).isNumber();
        f.options.kind = number ? EditSession::FillKind::Linear : EditSession::FillKind::Copy;
    }
    f.done = true;
    f.outcome = m_session->fill(sheet, f.from, f.direction, f.count, f.options);
    return f;
}

void SheetController::fillDragged(const grid::GridRange &source, const grid::GridRange &extent, bool ctrl)
{
    if (!commitEdit()) return;
    QString why;
    if (!mayEdit(&why)) {
        if (!why.isEmpty()) Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Fill"), why);
        return;
    }
    const Filled f = fillBlock(m_sheet, source, extent, ctrl);
    if (!f.done) return;
    if (!f.outcome.ok) {
        Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Fill"), f.outcome.problem);
        return;
    }
    m_p.view->selectRange(extent.row1, extent.col1, extent.row2, extent.col2);
    tellCalculationNote();
}

SheetController::Moved SheetController::moveBlock(int sheet, const grid::GridRange &source, const grid::GridRange &target, bool copy, const Structural &structural)
{
    Moved m;
    m.to = cellsOf(target);
    if (!m_session) return m;
    const CellRange from = cellsOf(source);
    if (copy) {
        const ClipData clip = m_session->copyCells(sheet, from, false);
        if (!clip.valid()) {
            m.tooMany = true;
            return m;
        }
        m.outcome = m_session->paste(sheet, m.to, clip, EditSession::PasteOptions());
    } else {
        const auto move = [&] { return m_session->moveCells(sheet, from, sheet, m.to.row1, m.to.col1); };
        m.outcome = structural ? structural(move) : move();
    }
    m.done = true;
    return m;
}

void SheetController::moveDragged(const grid::GridRange &source, const grid::GridRange &target, bool copy)
{
    if (!commitEdit()) return;
    QString why;
    if (!mayEdit(&why)) {
        if (!why.isEmpty()) Q_EMIT refused(copy ? QCoreApplication::translate("jp::CrunchWindow", "Copy") : QCoreApplication::translate("jp::CrunchWindow", "Move"), why);
        return;
    }
    const Moved m = moveBlock(m_sheet, source, target, copy);
    if (m.tooMany) {
        Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Copy"), QCoreApplication::translate("jp::CrunchWindow", "There are too many cells to copy."));
        return;
    }
    if (!m.done) return;
    if (!m.outcome.ok) {
        if (!m.outcome.confirm) Q_EMIT refused(copy ? QCoreApplication::translate("jp::CrunchWindow", "Copy") : QCoreApplication::translate("jp::CrunchWindow", "Move"), m.outcome.problem);
        return;
    }
    if (!m.outcome.problem.isEmpty()) Q_EMIT refused(copy ? QCoreApplication::translate("jp::CrunchWindow", "Copy") : QCoreApplication::translate("jp::CrunchWindow", "Move"), m.outcome.problem);   // (done, but what could not go with the cells is told)
    m_p.view->selectRange(target.row1, target.col1, target.row2, target.col2);
    tellCalculationNote();
}

EditSession::Outcome SheetController::clearBlock(int sheet)
{
    const grid::Selection &sel = m_p.view->selection();
    if (m_p.view->hasSeveralRanges()) {
        // (every selected range is cleared, in one step)
        std::vector<CellRange> ranges;
        for (const grid::GridRange &r : m_p.view->allRanges()) ranges.push_back(cellsOf(r));
        return m_session->clearRanges(sheet, ranges);
    }
    return m_session->clear(sheet, sel.range.row1, sel.range.col1, sel.range.row2, sel.range.col2);
}

void SheetController::clearSelection()
{
    if (m_edit.active || !m_session || !m_p.view) return;
    QString why;
    if (!mayEdit(&why)) {
        if (!why.isEmpty()) Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Clear"), why);
        return;
    }
    const EditSession::Outcome o = clearBlock(m_sheet);
    if (!o.ok) Q_EMIT refused(QCoreApplication::translate("jp::CrunchWindow", "Clear"), o.problem);
    else tellCalculationNote();
}

} // namespace jp::crunch
