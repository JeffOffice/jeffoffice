// Rows, columns, and cells inserted and deleted: the ribbon's Insert and Delete, the right-click menus of cells and of the headers, and Ctrl++ and Ctrl+-. Each asks the edit session for one
// step; the window makes its picture of the sheet again when the cells have moved.
#include "app/crunchwindow.h"
#include "app/plaintext.h"

#include "app/icons.h"

#include "core/appinfo.h"
#include "sheetedit/collation.h"
#include "sheet/cellref.h"

#include <QAction>
#include <QButtonGroup>
#include <QCollator>
#include <QDate>
#include <QSet>
#include <QTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QApplication>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPalette>
#include <QRadioButton>
#include <QVBoxLayout>

#include <algorithm>

namespace jp {

using jp::office::sheet::CellRange;
using jp::office::sheet::StructEdit;

void CrunchWindow::createCellsActions()
{
    mk("cells.insert", tr("Insert"), "square-plus", QKeySequence(Qt::CTRL | Qt::Key_Plus), [this] { insertCommand(); });
    mk("cells.delete", tr("Delete"), "square-minus", QKeySequence(Qt::CTRL | Qt::Key_Minus), [this] { deleteCommand(); });
    // (the plus sign is Shift and the equals key on many keyboards)
    act("cells.insert")->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Plus), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Plus), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Equal)});
    mk("cells.insert.cells", tr("Insert Cells…"), "", QKeySequence(), [this] { insertOrDeleteCells(true); });
    mkShared("cells.insert.rows", [this] { insertLines(true); });
    mkShared("cells.insert.columns", [this] { insertLines(false); });
    mk("cells.delete.cells", tr("Delete Cells…"), "", QKeySequence(), [this] { insertOrDeleteCells(false); });
    mkShared("cells.delete.rows", [this] { deleteLines(true); });
    mkShared("cells.delete.columns", [this] { deleteLines(false); });
    for (const char *id : {"cells.insert", "cells.insert.cells", "cells.insert.rows", "cells.insert.columns", "cells.delete", "cells.delete.cells", "cells.delete.rows", "cells.delete.columns"})
        m_opsActions << QString::fromLatin1(id);
    // sizes
    mk("cells.format", tr("Format"), "table-properties", QKeySequence(), [] {});
    mk("format.rowHeight", tr("Row Height…"), "", QKeySequence(), [this] { setSizeDialog(false); });
    mk("format.columnWidth", tr("Column Width…"), "", QKeySequence(), [this] { setSizeDialog(true); });
    mk("format.defaultWidth", tr("Default Width…"), "", QKeySequence(), [this] { defaultSizeDialog(true); });
    mk("format.defaultHeight", tr("Default Row Height…"), "", QKeySequence(), [this] { defaultSizeDialog(false); });
    mkShared("format.fitRow", [this] { fitSelection(false); });
    mkShared("format.fitColumn", [this] { fitSelection(true); });
    mkShared("format.hideRows", [this] { hideSelection(false, true); });
    mkShared("format.hideColumns", [this] { hideSelection(true, true); });
    mkShared("format.unhideRows", [this] { hideSelection(false, false); });
    mkShared("format.unhideColumns", [this] { hideSelection(true, false); });
    for (const char *id : {"cells.format", "format.rowHeight", "format.columnWidth", "format.defaultWidth", "format.defaultHeight", "format.fitRow", "format.fitColumn", "format.hideRows", "format.hideColumns", "format.unhideRows", "format.unhideColumns"})
        m_opsActions << QString::fromLatin1(id);
    connect(m_view, &grid::GridView::dropDownRequested, this, [this] { showChoices(); });
    connect(m_view, &grid::GridView::selectionChanged, this, [this] { updateDropDown(); });
    connect(m_view, &grid::GridView::resizeRequested, this, [this](bool column, qint64 index, int size) { resizeDragged(column, index, size); });
    connect(m_view, &grid::GridView::fitRequested, this, [this](bool column, qint64 index) { fitDragged(column, index); });
    updateEditActions();
}

CellRange CrunchWindow::selectedRange() const
{
    const grid::GridRange r = m_view->selection().range;
    CellRange out;
    out.valid = true;
    out.row1 = quint32(std::max<qint64>(0, r.row1));
    out.col1 = quint32(std::max<qint64>(0, r.col1));
    out.row2 = quint32(std::max<qint64>(0, r.row2));
    out.col2 = quint32(std::max<qint64>(0, r.col2));
    return out;
}

// Insert (the button, and Ctrl++): whole rows or columns selected are inserted as they are; cells ask which way the cells after them move.
void CrunchWindow::insertCommand()
{
    const grid::Selection::Whole whole = m_view->selection().whole;
    if (whole == grid::Selection::Whole::Rows) insertLines(true);
    else if (whole == grid::Selection::Whole::Columns) insertLines(false);
    else if (whole == grid::Selection::Whole::None && clipGoesInByKey()) insertClipCells();   // (cells are cut, or copied with nothing changed since: they are what is inserted; else blank cells)
    else insertOrDeleteCells(true);
}

void CrunchWindow::deleteCommand()
{
    const grid::Selection::Whole whole = m_view->selection().whole;
    if (whole == grid::Selection::Whole::Rows) deleteLines(true);
    else if (whole == grid::Selection::Whole::Columns) deleteLines(false);
    else insertOrDeleteCells(false);
}

crunch::EditSession::Outcome CrunchWindow::doStructural(const std::function<crunch::EditSession::Outcome()> &edit)
{
    // (an edit that moves cells is done by the window's own thread, and a large one takes a while: the window says it is working, and paints that before it begins)
    struct Busy {
        CrunchWindow *w;
        explicit Busy(CrunchWindow *window) : w(window)
        {
            QApplication::setOverrideCursor(Qt::WaitCursor);
            w->setStatus(tr("Working…"));
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
        ~Busy()
        {
            QApplication::restoreOverrideCursor();
            if (!w->m_calculating && !w->m_loading) w->setStatus(tr("Ready"));
        }
    };
    crunch::EditSession::Outcome o;
    {
        Busy busy(this);
        o = edit();
    }
    if (!o.ok && o.confirm) {
        // (too big for Undo to hold: the person is asked, and may go on)
        const bool goOn = m_bigStepAsker ? m_bigStepAsker(o.problem) : plainBox(this, QMessageBox::Question, appInfo().name, o.problem, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
        if (!goOn) {
            o.problem.clear();   // (nothing is done, and nothing is said: it was the person's answer; `confirm` still says why)
            return o;
        }
        m_session->allowNextBigStep();
        Busy busy(this);
        o = edit();
    }
    return o;
}

void CrunchWindow::insertLines(bool rows)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const qint64 before = m_loader.changesMade();
    const crunch::SheetCommands::Result o = m_ctl.commands()->perform(rows ? QStringLiteral("cells.insert.rows") : QStringLiteral("cells.insert.columns"));
    if (!o.outcome.ok) {
        if (!o.outcome.confirm) notice(o.title, o.outcome.problem);
        return;
    }
    if (!o.outcome.problem.isEmpty()) notice(tr("Insert"), o.outcome.problem);   // (made, with a sentence: the table's new cells were not filled)
    m_repeat->record(rows ? tr("Insert Rows") : tr("Insert Columns"), [this, rows] { insertLines(rows); });
    if (m_loader.changesMade() != before) m_calculating = true;
}

void CrunchWindow::deleteLines(bool rows)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const qint64 before = m_loader.changesMade();
    const crunch::SheetCommands::Result o = m_ctl.commands()->perform(rows ? QStringLiteral("cells.delete.rows") : QStringLiteral("cells.delete.columns"));
    if (!o.outcome.ok) {
        if (!o.outcome.confirm) notice(o.title, o.outcome.problem);
        return;
    }
    m_repeat->record(rows ? tr("Delete Rows") : tr("Delete Columns"), [this, rows] { deleteLines(rows); });
    if (m_loader.changesMade() != before) m_calculating = true;
}

void CrunchWindow::insertOrDeleteCells(bool inserting)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    ShiftRequest request;
    request.inserting = inserting;
    request.way = inserting ? ShiftRequest::Way::Down : ShiftRequest::Way::Up;
    if (!askShift(&request)) return;
    using Way = ShiftRequest::Way;
    if (request.way == Way::Rows) {
        inserting ? insertLines(true) : deleteLines(true);
        return;
    }
    if (request.way == Way::Columns) {
        inserting ? insertLines(false) : deleteLines(false);
        return;
    }
    const CellRange block = selectedRange();
    const qint64 before = m_loader.changesMade();
    crunch::EditSession::Outcome o;
    o = doStructural([&] { return inserting ? m_session->insertCells(m_sheet, block, request.way == Way::Down) : m_session->deleteCells(m_sheet, block, request.way == Way::Up); });
    if (!o.ok) {
        if (!o.confirm) notice(inserting ? tr("Insert") : tr("Delete"), o.problem);
        return;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
}

bool CrunchWindow::askShift(ShiftRequest *request)
{
    if (m_shiftAsker) return m_shiftAsker(request);
    using Way = ShiftRequest::Way;
    QDialog dialog(this);
    dialog.setWindowTitle(request->inserting ? tr("Insert") : tr("Delete"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *group = new QButtonGroup(&dialog);
    struct Choice {
        Way way;
        QString text;
    };
    const QList<Choice> choices = request->cellsOnly ? QList<Choice>{{Way::Right, tr("Shift cells right")}, {Way::Down, tr("Shift cells down")}}
                                  : request->inserting ? QList<Choice>{{Way::Right, tr("Shift cells right")}, {Way::Down, tr("Shift cells down")}, {Way::Rows, tr("Entire row")}, {Way::Columns, tr("Entire column")}}
                                                     : QList<Choice>{{Way::Left, tr("Shift cells left")}, {Way::Up, tr("Shift cells up")}, {Way::Rows, tr("Entire row")}, {Way::Columns, tr("Entire column")}};
    for (int i = 0; i < choices.size(); ++i) {
        auto *button = new QRadioButton(choices[i].text);
        button->setChecked(choices[i].way == request->way);
        group->addButton(button, i);
        layout->addWidget(button);
    }
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return false;
    request->way = choices[group->checkedId()].way;
    return true;
}

// Rows, columns, or cells were moved (by an edit, or by Undo or Redo): the picture of the sheet is made again from the cells, with the view as it was.
void CrunchWindow::onCellsMoved(const StructEdit &edit)
{
    if (!m_loaded) return;
    noteRowsMoved(edit);
    if (!m_watches.isEmpty()) {
        // (a watch is on its cell, wherever rows, columns, or cells move it; one whose cell is gone is let go of)
        for (int i = int(m_watches.size()) - 1; i >= 0; --i) {
            int sheet = m_watches[i].sheet;
            quint32 row = m_watches[i].row, col = m_watches[i].col;
            const jp::office::sheet::RefFate fate = jp::office::sheet::adjustCell(edit, &sheet, &row, &col);
            if (fate == jp::office::sheet::RefFate::Gone) {
                m_watches.removeAt(i);
            } else if (fate == jp::office::sheet::RefFate::Moved) {
                m_watches[i] = {sheet, row, col};
            }
        }
        refreshWatches();
    }
    for (const int sheet : {edit.sheet, edit.toSheet})
        if (sheet >= 0 && size_t(sheet) < m_loaded->geometry.size()) m_loaded->geometry[size_t(sheet)].reset();   // (the one made ahead is of the sheet as it was)
    if (m_sheet == edit.sheet && (edit.changesRows() || edit.changesColumns()) && m_haveCalc && m_view->followEdit(edit)) {
        // (whole rows or columns: the grid moved its sizes, selection, and scroll in place; what else a sheet shown has to show is made again)
        ++m_inPlaceUpdates;
        if (m_edit.active && m_edit.sheet == edit.sheet) {
            // (an entry open on a cell goes with the cell; one on a cell that is gone is let go of)
            int sheet = edit.sheet;
            quint32 row = m_edit.row, col = m_edit.col;
            if (jp::office::sheet::adjustCell(edit, &sheet, &row, &col) == jp::office::sheet::RefFate::Gone) {
                cancelEdit();
            } else {
                m_edit.row = row;
                m_edit.col = col;
            }
        }
        placeEditor();
        afterSheetShown(m_sheet, true);   // (which ends with the bars)
        return;
    } else if (m_sheet == edit.sheet || (edit.kind == StructEdit::Kind::Move && m_sheet == edit.toSheet)) {
        showSheet(m_sheet, true);
    }
    updateBars();
}

// ---- rules of validation

bool CrunchWindow::askAboutRule(const crunch::EditSession::Outcome &o)
{
    using Style = jp::office::sheet::Validation::Style;
    if (o.ruleStyle == int(Style::Stop)) {
        notice(o.ruleTitle, o.problem);
        return false;
    }
    if (m_ruleAsker) return m_ruleAsker(o.ruleTitle, o.problem, o.ruleStyle);
    jp::MessageBox box(o.ruleStyle == int(Style::Warning) ? QMessageBox::Warning : QMessageBox::Information, o.ruleTitle, o.problem,
                    o.ruleStyle == int(Style::Warning) ? QMessageBox::Yes | QMessageBox::No : QMessageBox::Ok | QMessageBox::Cancel, this);
    box.setTextFormat(Qt::PlainText);
    return box.exec() == (o.ruleStyle == int(Style::Warning) ? QMessageBox::Yes : QMessageBox::Ok);
}

// What a person who cannot see the sheet is told about a cell besides its words: it has a note, a link, or a list of choices.
QStringList CrunchWindow::cellFacts(qint64 row, qint64 col) const
{
    QStringList facts;
    if (!m_session || m_sheet < 0 || m_chartSheetShown || row < 0 || col < 0) return facts;
    const crunch::CellAnchors &a = m_session->anchors();
    if (a.noteAt(m_sheet, quint32(row), quint32(col))) facts << tr("Has a note");
    if (a.linkAt(m_sheet, quint32(row), quint32(col))) facts << tr("Has a link");
    if (m_haveCalc && m_loaded && m_loaded->calc && m_loaded->problem.isEmpty()) {
        const jp::office::sheet::Validation *rule = m_loaded->calc->validationAt(m_sheet, quint32(row), quint32(col));
        if (rule && rule->type == jp::office::sheet::Validation::Type::List) facts << tr("Has a list of choices");
    }
    return facts;
}

// The cell with the cursor has a list to choose from: the button is on it.
void CrunchWindow::updateDropDown()
{
    qint64 row = -1, col = -1;
    if (m_session && m_haveCalc && m_loaded && m_loaded->calc && m_loaded->problem.isEmpty()) {
        const grid::Selection &sel = m_view->selection();
        const jp::office::sheet::Validation *rule = m_loaded->calc->validationAt(m_sheet, quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol)));
        if (rule && rule->type == jp::office::sheet::Validation::Type::List && rule->dropDown) {
            row = sel.activeRow;
            col = sel.activeCol;
        }
    }
    m_view->setDropDownCell(row, col);
    updateInputMessage();
}

// The rule of validation for the cell with the cursor may have a message to show while the cell is the one that is selected (a title and a sentence): a small note beside the cell.
void CrunchWindow::updateInputMessage()
{
    const jp::office::sheet::Validation *rule = nullptr;
    const grid::Selection &sel = m_view->selection();
    if (m_session && m_haveCalc && m_loaded && m_loaded->calc && m_loaded->problem.isEmpty() && !m_chartSheetShown && m_view->selection().isOneCell()) {
        rule = m_loaded->calc->validationAt(m_sheet, quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol)));
        if (rule && !(rule->showInput && (!rule->promptTitle.isEmpty() || !rule->prompt.isEmpty()))) rule = nullptr;
    }
    const QRect cell = rule ? m_view->cellRect(sel.activeRow, sel.activeCol) : QRect();
    if (!rule || cell.isEmpty()) {
        if (m_inputMessage) m_inputMessage->hide();
        return;
    }
    if (!m_inputMessage) {
        auto *frame = new QFrame(m_view->viewport());
        frame->setObjectName(QStringLiteral("inputMessage"));
        frame->setFrameShape(QFrame::Box);
        frame->setAutoFillBackground(true);
        frame->setAttribute(Qt::WA_TransparentForMouseEvents);
        frame->setAccessibleName(tr("Message for this cell"));
        QPalette p = frame->palette();
        p.setColor(QPalette::Window, p.color(QPalette::ToolTipBase));
        p.setColor(QPalette::WindowText, p.color(QPalette::ToolTipText));
        frame->setPalette(p);
        auto *layout = new QVBoxLayout(frame);
        layout->setContentsMargins(6, 4, 6, 4);
        layout->setSpacing(2);
        auto *title = new QLabel;
        title->setObjectName(QStringLiteral("inputMessageTitle"));
        title->setTextFormat(Qt::PlainText);
        QFont f = title->font();
        f.setBold(true);
        title->setFont(f);
        auto *body = new QLabel;
        body->setObjectName(QStringLiteral("inputMessageText"));
        body->setTextFormat(Qt::PlainText);
        body->setWordWrap(true);
        layout->addWidget(title);
        layout->addWidget(body);
        frame->setMaximumWidth(280);
        m_inputMessage = frame;
        connect(m_view, &grid::GridView::viewChanged, this, [this] {
            if (m_inputMessage && m_inputMessage->isVisible()) updateInputMessage();
        });
    }
    auto *title = m_inputMessage->findChild<QLabel *>(QStringLiteral("inputMessageTitle"));
    auto *body = m_inputMessage->findChild<QLabel *>(QStringLiteral("inputMessageText"));
    title->setText(rule->promptTitle);
    title->setVisible(!rule->promptTitle.isEmpty());
    body->setText(rule->prompt);
    body->setVisible(!rule->prompt.isEmpty());
    m_inputMessage->adjustSize();
    // beside the cell: under it, at its left; moved up or left where it would pass the edge of the grid
    QPoint at(cell.left(), cell.bottom() + 2);
    const QSize room = m_view->viewport()->size();
    if (at.y() + m_inputMessage->height() > room.height()) at.setY(std::max(0, cell.top() - m_inputMessage->height() - 2));
    if (at.x() + m_inputMessage->width() > room.width()) at.setX(std::max(0, room.width() - m_inputMessage->width()));
    m_inputMessage->move(at);
    m_inputMessage->show();
    m_inputMessage->raise();
}

// The choices of the list on the active cell, in a menu under it; the one chosen is entered.
void CrunchWindow::showChoices()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed() || !m_loaded || !m_loaded->calc) return;
    const grid::Selection &sel = m_view->selection();
    const quint32 row = quint32(std::max<qint64>(0, sel.activeRow)), col = quint32(std::max<qint64>(0, sel.activeCol));
    const jp::office::sheet::Validation *rule = m_loaded->calc->validationAt(m_sheet, row, col);
    const bool ownList = rule && rule->type == jp::office::sheet::Validation::Type::List;
    QStringList choices;
    {
        // (the list is read through the calculation, with the worker held back)
        std::unique_ptr<crunch::WorkbookLoader::Hold> hold = m_loader.hold();
        if (!hold) return;
        if (ownList) {
            choices = hold->calculation()->listChoices(m_sheet, row, col, *rule);
        } else {
            // no list of its own: the words already in the column, in the run of cells above and below this one (each once)
            const jp::office::sheet::Calculation *calc = hold->calculation();
            QSet<QString> seen;
            for (const int step : {-1, 1}) {
                qint64 r = qint64(row) + step;
                for (int looked = 0; looked < 100000 && r >= 0 && r < jp::calc::kGridRows; ++looked, r += step) {
                    const jp::office::sheet::Calculation::CellContent c = calc->content(m_sheet, quint32(r), col, false);
                    if (!c.exists || c.value.isEmpty()) break;
                    if (c.value.isText() && !seen.contains(c.value.text())) {
                        seen.insert(c.value.text());
                        choices << c.value.text();
                    }
                }
            }
            const QCollator collator = jp::crunch::sortCollator();     // (the order Sort puts them in, not the person's language's)
            std::sort(choices.begin(), choices.end(), collator);
        }
    }
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setObjectName(QStringLiteral("listMenu"));
    menu->setStyleSheet(QStringLiteral("QMenu { menu-scrollable: 1; }"));
    for (const QString &choice : choices) {
        QAction *a = menu->addAction(choice);
        connect(a, &QAction::triggered, this, [this, row, col, choice] {
            const qint64 before = m_loader.changesMade();
            crunch::EditSession::Outcome o = m_session->type(m_sheet, row, col, choice);
            if (!o.ok && o.rule && askAboutRule(o)) o = m_session->type(m_sheet, row, col, choice, false);
            if ((!o.ok && !o.rule) || (o.ok && !o.problem.isEmpty())) notice(tr("Edit"), o.problem);
            if (m_loader.changesMade() != before) m_calculating = true;
        });
    }
    if (choices.isEmpty()) menu->addAction(tr("(nothing to choose from)"))->setEnabled(false);
    QRect cell = m_view->dropDownCellRect();
    if (cell.isEmpty()) cell = m_view->cellRect(row, col);
    menu->popup(m_view->viewport()->mapToGlobal(QPoint(cell.left(), cell.bottom() + 1)));
}

// Ctrl+; and Ctrl+Shift+;: today's date, or the time now, in the cell with the cursor, or in the entry being typed.
void CrunchWindow::insertNow(bool time)
{
    if (!m_session || !m_loaded) return;
    const QLocale locale;
    const QString text = time ? locale.toString(QTime::currentTime(), QStringLiteral("H:mm")) : locale.toString(QDate::currentDate(), QLocale::ShortFormat);
    if (m_edit.active) {
        m_cellEditor->insert(text);
        return;
    }
    if (!editingAllowed()) return;
    const grid::Selection &sel = m_view->selection();
    const quint32 row = quint32(std::max<qint64>(0, sel.activeRow)), col = quint32(std::max<qint64>(0, sel.activeCol));
    const qint64 before = m_loader.changesMade();
    crunch::EditSession::Outcome o = m_session->type(m_sheet, row, col, text);
    if (!o.ok && o.rule && askAboutRule(o)) o = m_session->type(m_sheet, row, col, text, false);
    if ((!o.ok && !o.rule) || (o.ok && !o.problem.isEmpty())) notice(tr("Edit"), o.problem);
    if (m_loader.changesMade() != before) m_calculating = true;
}

// ---- the width of columns and the height of rows

void CrunchWindow::selectedLines(bool column, quint32 *first, quint32 *last) const
{
    const grid::GridRange r = m_view->selection().range;
    *first = quint32(std::max<qint64>(0, column ? r.col1 : r.row1));
    *last = quint32(std::max<qint64>(0, column ? r.col2 : r.row2));
}

void CrunchWindow::onSizesChanged(int sheet)
{
    if (!m_loaded) return;
    if (sheet == m_sheet) refreshOutline();
    if (sheet >= 0 && size_t(sheet) < m_loaded->geometry.size()) m_loaded->geometry[size_t(sheet)].reset();
    noteWidthsChanged(sheet);
    if (sheet == m_sheet) {
        showSheet(m_sheet, true);
        placeEditor();
    }
}

// A border dragged: the whole selection of columns (rows) if the border is the end of one of them, else the one column (row).
void CrunchWindow::resizeDragged(bool column, qint64 index, int size)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    // (a workbook open for reading only: the size is this window's own, and the workbook is not touched)
    const bool viewOnly = isReadOnly() && m_loaded;
    if (m_edit.active || (!viewOnly && !editingAllowed())) return;
    if (viewOnly && size <= 0) {
        editingAllowed();   // (hiding has no view-only way back: the reason is said)
        return;
    }
    const grid::Selection &sel = m_view->selection();
    quint32 first = quint32(index), last = quint32(index);
    const bool whole = column ? (sel.whole == grid::Selection::Whole::Columns || sel.whole == grid::Selection::Whole::All) : (sel.whole == grid::Selection::Whole::Rows || sel.whole == grid::Selection::Whole::All);
    if (whole && index >= (column ? sel.range.col1 : sel.range.row1) && index <= (column ? sel.range.col2 : sel.range.row2)) selectedLines(column, &first, &last);
    if (viewOnly) {
        m_view->setViewSizes(column, first, last, size);
        return;
    }
    crunch::EditSession::SizeChange by;
    if (size <= 0) {
        by.setHidden = true;
        by.hidden = true;
    } else {
        by.setSize = true;
        by.size = column ? grid::GridSheet::widthForPixels(size, m_view->sheet().looks().maxDigitWidth()) : grid::GridSheet::pointsForPixels(size);
    }
    const crunch::EditSession::Outcome o = column ? m_session->resizeColumns(m_sheet, first, last, by, size <= 0 ? tr("Hiding columns") : tr("Changing column width"))
                                                   : m_session->resizeRows(m_sheet, first, last, by, size <= 0 ? tr("Hiding rows") : tr("Changing row height"));
    if (!o.ok) notice(column ? tr("Column Width") : tr("Row Height"), o.problem);
}

void CrunchWindow::setSizeDialog(bool column)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    const bool viewOnly = isReadOnly() && m_loaded;
    if (m_edit.active || (!viewOnly && !editingAllowed())) return;
    quint32 first = 0, last = 0;
    selectedLines(column, &first, &last);
    const int mdw = m_view->sheet().looks().maxDigitWidth();
    SizeRequest request;
    request.column = column;
    if (column) request.value = grid::GridSheet::shownWidth(m_view->sheet().columnWidth(first) / double(std::max(1, mdw)), mdw);
    else request.value = grid::GridSheet::pointsForPixels(m_view->sheet().layout().rows.size(first));
    if (m_sizeAsker) {
        if (!m_sizeAsker(&request)) return;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(column ? tr("Column Width") : tr("Row Height"));
        auto *form = new QFormLayout;
        auto *layout = new QVBoxLayout(&dialog);
        layout->addLayout(form);
        auto *value = new QDoubleSpinBox;
        value->setRange(0, column ? 255 : 409.5);
        value->setDecimals(2);
        value->setValue(request.value);
        form->addRow(column ? tr("Column width") : tr("Row height"), value);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        request.value = value->value();
    }
    if (viewOnly) {
        if (request.value <= 0) {
            editingAllowed();   // (hiding has no view-only way back: the reason is said)
            return;
        }
        m_view->setViewSizes(column, first, last, column ? grid::GridSheet::columnPixels(grid::GridSheet::widthOfShown(request.value, mdw), mdw) : grid::GridSheet::rowPixels(request.value));
        return;
    }
    crunch::EditSession::SizeChange by;
    if (request.value <= 0) {
        by.setHidden = true;
        by.hidden = true;
    } else {
        by.setSize = true;
        by.size = column ? grid::GridSheet::widthOfShown(request.value, mdw) : request.value;
        by.setHidden = true;   // (a size asked for shows what was hidden)
        by.hidden = false;
    }
    const crunch::EditSession::Outcome o = column ? m_session->resizeColumns(m_sheet, first, last, by, request.value <= 0 ? tr("Hiding columns") : tr("Changing column width"))
                                                   : m_session->resizeRows(m_sheet, first, last, by, request.value <= 0 ? tr("Hiding rows") : tr("Changing row height"));
    if (!o.ok) notice(column ? tr("Column Width") : tr("Row Height"), o.problem);
}

// Default Width and Default Row Height: the size the sheet's columns (rows) have that have none of their own, asked for in the units a person is shown (see setSizeDialog).
void CrunchWindow::defaultSizeDialog(bool column)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const int mdw = m_view->sheet().looks().maxDigitWidth();
    SizeRequest request;
    request.column = column;
    request.standard = true;
    if (column) request.value = grid::GridSheet::shownWidth(m_view->sheet().layout().cols.defaultSize() / double(std::max(1, mdw)), mdw);
    else request.value = grid::GridSheet::pointsForPixels(m_view->sheet().layout().rows.defaultSize());
    if (m_sizeAsker) {
        if (!m_sizeAsker(&request)) return;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(column ? tr("Default Width") : tr("Default Row Height"));
        auto *form = new QFormLayout;
        auto *layout = new QVBoxLayout(&dialog);
        layout->addLayout(form);
        auto *value = new QDoubleSpinBox;
        value->setRange(0.1, column ? 255 : 409.5);
        value->setDecimals(2);
        value->setValue(request.value);
        form->addRow(column ? tr("Standard column width") : tr("Standard row height"), value);
        auto *note = new QLabel(column ? tr("Columns that have no width of their own take this width.") : tr("Rows that have no height of their own take this height."));
        note->setWordWrap(true);
        layout->addWidget(note);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        request.value = value->value();
    }
    if (request.value <= 0) {
        notice(column ? tr("Default Width") : tr("Default Row Height"), tr("A default size must be more than nothing."));
        return;
    }
    const crunch::EditSession::Outcome o = column ? m_session->setDefaultSizes(m_sheet, grid::GridSheet::widthOfShown(request.value, mdw), std::nullopt, tr("Default Width"))
                                                   : m_session->setDefaultSizes(m_sheet, std::nullopt, request.value, tr("Default Row Height"));
    if (!o.ok) notice(column ? tr("Default Width") : tr("Default Row Height"), o.problem);
}

// The sizes this read-only window gave columns and rows are made the workbook's own, as one step of Undo (the workbook is then changed, and says so); the window's own sizes are let go, the
// workbook holds the same now (unless `keep`: a step made to be taken back). Returns the place of the Undo list before the step, or -1 when there was nothing to carry.
int CrunchWindow::carryViewSizes(bool keep)
{
    if (!m_session || m_view->viewSizes().empty()) return -1;
    const std::map<int, grid::GridView::ViewSizes> sizes = m_view->viewSizes();
    QUndoStack *stack = m_session->undoStack();
    const int before = stack->index();
    const int mdw = m_view->sheet().looks().maxDigitWidth();
    bool anyColumn = false;
    for (const auto &s : sizes) anyColumn = anyColumn || !s.second.cols.empty();
    stack->beginMacro(anyColumn ? tr("Changing column width") : tr("Changing row height"));
    for (const auto &s : sizes) {
        for (const bool column : {true, false}) {
            const std::map<qint64, int> &lines = column ? s.second.cols : s.second.rows;
            for (auto it = lines.begin(); it != lines.end();) {
                // (a run of lines side by side with the same size is one change)
                auto end = std::next(it);
                while (end != lines.end() && end->second == it->second && end->first == std::prev(end)->first + 1) ++end;
                crunch::EditSession::SizeChange by;
                by.setSize = true;
                by.size = column ? grid::GridSheet::widthForPixels(it->second, mdw) : grid::GridSheet::pointsForPixels(it->second);
                if (column) m_session->resizeColumns(s.first, quint32(it->first), quint32(std::prev(end)->first), by, tr("Changing column width"));
                else m_session->resizeRows(s.first, quint32(it->first), quint32(std::prev(end)->first), by, tr("Changing row height"));
                it = end;
            }
        }
    }
    stack->endMacro();
    if (!keep) m_view->clearViewSizes();
    return before;
}

// Fit: the columns (rows) of the selection each get the size that holds what is in them (one that holds nothing keeps its size).
void CrunchWindow::fitSelection(bool column)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (isReadOnly() && m_loaded) {
        // (this window's own sizes: what each column (row) of the selection needs, as the Fit command measures it; one that holds nothing keeps its size)
        quint32 first = 0, last = 0;
        selectedLines(column, &first, &last);
        const grid::GridSheet &gs = m_view->sheet();
        const int mdw = gs.looks().maxDigitWidth();
        for (const auto &[i, size] : column ? gs.fitWidths(first, last) : gs.fitHeights(first, last)) {
            const int px = column ? grid::GridSheet::columnPixels(size, mdw) : grid::GridSheet::rowPixels(size);
            if (px != (column ? gs.layout().cols.size(i) : gs.layout().rows.size(i))) m_view->setViewSizes(column, i, i, px);
        }
        return;
    }
    if (m_edit.active || !editingAllowed()) return;
    const crunch::SheetCommands::Result o = m_ctl.commands()->perform(column ? QStringLiteral("format.fitColumn") : QStringLiteral("format.fitRow"));
    if (o.done && !o.outcome.ok) notice(o.title, o.outcome.problem);
}

void CrunchWindow::fitDragged(bool column, qint64 index)
{
    // a border at the end of a column (row) of the selection fits all of the selection's; any other fits that one
    const grid::Selection &sel = m_view->selection();
    const bool whole = column ? (sel.whole == grid::Selection::Whole::Columns || sel.whole == grid::Selection::Whole::All) : (sel.whole == grid::Selection::Whole::Rows || sel.whole == grid::Selection::Whole::All);
    if (!(whole && index >= (column ? sel.range.col1 : sel.range.row1) && index <= (column ? sel.range.col2 : sel.range.row2))) {
        if (column) m_view->selectColumns(index, index);
        else m_view->selectRows(index, index);
    }
    fitSelection(column);
}

void CrunchWindow::hideSelection(bool column, bool hide)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const crunch::SheetCommands::Result o = m_ctl.commands()->perform(column ? (hide ? QStringLiteral("format.hideColumns") : QStringLiteral("format.unhideColumns")) : (hide ? QStringLiteral("format.hideRows") : QStringLiteral("format.unhideRows")));
    if (!o.outcome.ok) notice(o.title, o.outcome.problem);
}

// A number just typed in a column that has the width it began with widens the column to show it.
void CrunchWindow::widenForEntry(int sheet, quint32 row, quint32 col)
{
    CellRange one;
    one.valid = true;
    one.row1 = one.row2 = row;
    one.col1 = one.col2 = col;
    widenForCells(sheet, one);
}

void CrunchWindow::showContextMenu(const QPoint &globalPos)
{
    QMenu *menu = newCellMenu();
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setObjectName(QStringLiteral("cellMenu"));
    addMiniToolbarTo(menu);
    auto add = [&](const char *id) {
        if (QAction *a = act(QString::fromLatin1(id))) menu->addAction(a);
    };
    for (const char *id : {"edit.cut", "edit.copy", "edit.paste", "paste.special"}) add(id);
    if (act(QStringLiteral("edit.insertClip"))->isEnabled() && m_view->selection().whole == grid::Selection::Whole::None) add("edit.insertClip");
    menu->addSeparator();
    grid::Selection::Whole whole = m_view->selection().whole;
    const bool allSelected = whole == grid::Selection::Whole::All;
    // (with the whole sheet selected, a right click on a header gives the menu of that header's rows or columns: they are all selected)
    if (whole == grid::Selection::Whole::All) {
        const int over = m_view->headerAtGlobal(globalPos);
        if (over == 1) whole = grid::Selection::Whole::Columns;
        else if (over == 2) whole = grid::Selection::Whole::Rows;
    }
    if (whole == grid::Selection::Whole::Rows) {
        if (!allSelected) {
            add("cells.insert.rows");
            add("cells.delete.rows");
        }
        add("edit.clear.contents");
        menu->addSeparator();
        add("format.rowHeight");
        add("format.fitRow");
        add("format.hideRows");
        add("format.unhideRows");
        menu->addSeparator();
        add("format.cells");
    } else if (whole == grid::Selection::Whole::Columns) {
        if (!allSelected) {
            add("cells.insert.columns");
            add("cells.delete.columns");
        }
        add("edit.clear.contents");
        menu->addSeparator();
        add("format.columnWidth");
        add("format.fitColumn");
        add("format.hideColumns");
        add("format.unhideColumns");
        menu->addSeparator();
        add("format.cells");
    } else {
        add("cells.insert.cells");
        add("cells.delete.cells");
        add("edit.clear.contents");
        menu->addSeparator();
        add("filter.toggle");
        QMenu *sort = menu->addMenu(icon(QStringLiteral("arrow-up-down")), tr("Sort"));
        for (const char *id : {"sort.ascending", "sort.descending", "sort.custom"})
            if (QAction *a = act(QString::fromLatin1(id))) sort->addAction(a);
        addTableMenu(menu);
        addPivotMenu(menu);
        menu->addSeparator();
        // the note and the link on the cell with the cursor
        updateNoteActions();
        add("notes.edit");
        if (act("notes.delete")->isEnabled()) add("notes.delete");
        if (act("notes.showHide")->isEnabled()) add("notes.showHide");
        if (act("notes.moveSize")->isEnabled()) add("notes.moveSize");
        if (act("notes.resetSize")->isEnabled()) add("notes.resetSize");
        add("insert.link");
        if (act("link.open")->isEnabled()) add("link.open");
        if (act("link.remove")->isEnabled()) add("link.remove");
        if (act("link.removeAll")->isEnabled()) add("link.removeAll");
        menu->addSeparator();
        add("format.cells");
    }
    menu->addSeparator();
    add("edit.selectAll");
    menu->popup(globalPos);
}

} // namespace jp
