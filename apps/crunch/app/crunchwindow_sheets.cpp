// The sheets of a workbook in the window: the tabs (a click shows a sheet, Ctrl and Shift pick several, a drag moves one, a double click renames it, a right click opens a menu), and the
// commands that add, copy, rename, delete, move, hide, show, and color them. Each is a step of the edit session (see core/editsheets.cpp); this part asks the person what the step needs and
// keeps the tabs and the sheet shown in step with the sheets.
#include "core/syslocale.h"
#include "app/crunchwindow.h"
#include "app/plaintext.h"

#include "app/icons.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "app/sheettabs.h"
#include "core/sheetobjects.h"
#include "office/barcodemarker.h"
#include "sheet/drawingadd.h"
#include "sheet/drawingsave.h"
#include "sheet/refshift.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWidgetAction>

#include <algorithm>
#include <optional>

namespace jp {

using namespace jp::office::sheet;

namespace crunch {

// One object over the cells of a sheet, as a copy to another workbook takes it: the object as the clipboard holds it, where it is, and the marks a person gave it.
struct CarriedObject {
    ObjectClip clip;                  // a picture, shape, group, or connector (a chart has none: see `chart`)
    std::optional<jp::office::Chart> chart;   // a chart, with what it reads as the first workbook has it and what it showed
    QString name, description;
    DrawingAnchor anchor;
    int prints = -1, locked = -1, hidden = -1;
};

// The objects of a sheet to put in another workbook, in the order they are drawn (the first is at the back), and what could not come, in words.
struct SheetCarry {
    QString sheetName;                // the sheet's name in the first workbook (what a chart's references name)
    QStringList names;                // the names of the sheet that go with it (a chart that reads one reads its copy)
    std::vector<CarriedObject> objects;
    QStringList left;
};

// What a batch of sheets may take of objects: no more than one save of the other workbook writes (the limits of objects put in by hand, SheetObjects::Limits), counted over all the sheets.
struct CarryBudget {
    int objects = jp::office::sheet::kMaxAddedObjects;
    qint64 bytes = jp::office::sheet::kMaxAddedBytes;
    qint64 points = 400000;
};

} // namespace crunch

namespace {

// Whether a reference of a chart has more in it than cells: a name (or a function) of the first workbook.
bool readsAName(const QString &ref)
{
    std::vector<jp::calc::ReferenceAt> found;
    if (!jp::calc::findReferences(ref, jp::calc::ParseOptions(), &found, true)) return true;
    QString rest;
    int at = 0;
    for (const jp::calc::ReferenceAt &r : found) {
        if (r.isName) return true;
        rest += ref.mid(at, r.start - at);
        at = r.end;
    }
    rest += ref.mid(at);
    return rest.contains(QRegularExpression(QStringLiteral("[\\p{L}_\\\\]")));
}

} // namespace

QVector<int> CrunchWindow::selectedSheets() const
{
    QVector<int> out;
    for (const int tab : m_tabs->selectedTabs())
        if (tab >= 0 && tab < m_tabSheets.size()) out.append(m_tabSheets[tab]);
    if (out.isEmpty() && m_sheet >= 0) out.append(m_sheet);
    return out;
}

void CrunchWindow::createSheetActions()
{
    auto add = [this](const QString &id, const QString &text, const char *iconName, const QKeySequence &key, const std::function<void()> &fn) {
        mk(id, text, QString::fromLatin1(iconName), key, fn, false, true);
        m_opsActions << id;
    };
    mkShared("sheet.insert", [this] { insertSheetCommand(false); });
    m_opsActions << QStringLiteral("sheet.insert");
    mkShared("sheet.insertEnd", [this] { insertSheetCommand(true); });
    m_opsActions << QStringLiteral("sheet.insertEnd");
    add(QStringLiteral("sheet.delete"), tr("Delete Sheet"), "trash-2", QKeySequence(), [this] { deleteSheetsCommand(); });
    add(QStringLiteral("sheet.rename"), tr("Rename Sheet"), "pencil", QKeySequence(), [this] {
        if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
        if (!editingAllowed()) return;
        m_tabs->beginRename(m_tabs->currentIndex());
    });
    add(QStringLiteral("sheet.moveCopy"), tr("Move or Copy Sheet…"), "copy", QKeySequence(), [this] { moveCopyCommand(); });
    add(QStringLiteral("sheet.hide"), tr("Hide Sheet"), "eye-off", QKeySequence(), [this] { hideSheetsCommand(); });
    add(QStringLiteral("sheet.tabColor"), tr("Tab Color"), "palette", QKeySequence(), [] {});
    add(QStringLiteral("sheet.unhide"), tr("Unhide Sheet"), "eye", QKeySequence(), [] {});
    // the button that adds a sheet at the end of the tabs
    auto *plus = new QToolButton(m_sheetTabRow);
    plus->setObjectName(QStringLiteral("addSheet"));
    plus->setDefaultAction(act(QStringLiteral("sheet.insertEnd")));
    plus->setAutoRaise(true);
    plus->setToolButtonStyle(Qt::ToolButtonIconOnly);
    plus->setToolTip(tr("New sheet"));
    plus->setAccessibleName(tr("New sheet"));
    qobject_cast<QHBoxLayout *>(m_sheetTabRow->layout())->addWidget(plus);
}

// ---- the tabs follow the sheets

void CrunchWindow::refreshStripes()
{
    if (!m_loaded || !m_loaded->book) return;
    const Styles &styles = m_loaded->book->styles();
    for (int tab = 0; tab < m_tabSheets.size(); ++tab) {
        ColorSpec color;
        // (the calculation is the worker's until the read is told to be over: it is looked at only once m_haveCalc says so, as everywhere else)
        if (m_haveCalc && m_loaded->calc && m_tabSheets[tab] < m_loaded->calc->sheetCount()) color = m_loaded->calc->sheet(m_tabSheets[tab]).tabColor;
        else if (m_loaded->preview && m_tabSheets[tab] == m_sheet) color = m_loaded->preview->tabColor;
        m_tabs->setStripe(tab, color.isSet() ? QColor::fromRgb(styles.resolve(color, 0x808080)) : QColor());
    }
}

// The sheets changed (a step, Undo, or Redo): the tabs are made again, and the sheet shown is one that is still there and shown (else the one beside where it was).
void CrunchWindow::onSheetsChanged()
{
    if (!m_loaded || !m_loaded->book) return;
    const WorkbookInfo &info = m_loaded->book->info();
    auto shown = [&](int i) { return i >= 0 && i < info.sheets.size() && !info.sheets[i].deleted && info.sheets[i].state == SheetState::Visible; };
    const int oldTab = m_tabSheets.indexOf(m_sheet);
    const QVector<int> picked = selectedSheets();
    const int previous = m_sheet;
    int target = m_sheet;
    fillTabs();
    if (!shown(target)) {
        target = -1;
        if (!m_tabSheets.isEmpty()) target = m_tabSheets[std::max(0, std::min(oldTab, int(m_tabSheets.size()) - 1))];
    }
    if (target < 0) return;
    if (target != m_sheet) {
        // (the sheet that was shown is gone or hidden: another takes its place, and what was done in it is not kept for a sheet that is not there)
        if (shown(m_sheet)) rememberView();
        m_sheet = target;
        const int tab = m_tabSheets.indexOf(target);
        if (tab >= 0) {
            m_switchingTabs = true;
            m_tabs->setCurrentIndex(tab);
            m_switchingTabs = false;
        }
        showSheet(target, false);
    } else {
        showSheet(m_sheet, true);
    }
    // the tabs that were picked and are still tabs stay picked, while the sheet shown is the same (another sheet shown is picked alone)
    if (target == previous) {
        QSet<int> again;
        for (const int sheet : picked) {
            const int tab = m_tabSheets.indexOf(sheet);
            if (tab >= 0) again.insert(tab);
        }
        again.insert(m_tabSheets.indexOf(m_sheet));
        m_tabs->setSelectedTabs(again);
    }
    updateBars();
    placeEditor();
}

// A tab dragged to another place: the sheet goes before the one that is now after it (the tabs are made again from the order the session has).
void CrunchWindow::onTabMoved(int from, int to)
{
    if (m_switchingTabs || from < 0 || to < 0 || from >= m_tabSheets.size() || to >= m_tabSheets.size() || from == to) return;
    const int sheet = m_tabSheets[from];
    int before = -1;
    if (to < from) before = m_tabSheets[to];
    else if (to + 1 < m_tabSheets.size()) before = m_tabSheets[to + 1];
    // (the tabs are already in their new order: the list of the sheets they show is put in step, so the tab picked is the sheet moved)
    m_tabSheets.move(from, to);
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) {
        fillTabs();
        return;
    }
    if (!editingAllowed()) {
        fillTabs();
        return;
    }
    const crunch::EditSession::Outcome o = m_session->moveSheet(sheet, before);
    if (!o.ok) {
        notice(tr("Move Sheet"), o.problem);
        fillTabs();
    }
}

bool CrunchWindow::renameSheetTo(int sheet, const QString &name)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return false;
    if (!editingAllowed()) return false;
    const crunch::EditSession::Outcome o = m_session->renameSheet(sheet, name);
    if (!o.ok) {
        notice(tr("Rename Sheet"), o.problem);
        return false;
    }
    return true;
}

// ---- the commands

void CrunchWindow::insertSheetCommand(bool atEnd)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    const crunch::SheetCommands::Result o = m_ctl.commands()->perform(atEnd ? QStringLiteral("sheet.insertEnd") : QStringLiteral("sheet.insert"));
    if (!o.outcome.ok) {
        notice(o.title, o.outcome.problem);
        return;
    }
    setActiveSheet(o.made);
}

void CrunchWindow::deleteSheetsCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    const QVector<int> sheets = selectedSheets();
    const WorkbookInfo &info = m_loaded->book->info();
    bool anyCells = false;
    for (const int s : sheets) anyCells = anyCells || m_session->sheetHasCells(s);
    // (a workbook keeps at least one sheet that is shown)
    int shownLeft = 0;
    for (int i = 0; i < info.sheets.size(); ++i)
        if (!info.sheets[i].deleted && info.sheets[i].state == SheetState::Visible && !sheets.contains(i)) ++shownLeft;
    if (shownLeft == 0) {
        notice(tr("Delete Sheet"), tr("A workbook must have at least one sheet that is shown. Show another sheet, or add one, and then delete these."));
        return;
    }
    if (anyCells) {
        const QString text = sheets.size() == 1 ? tr("Delete the sheet \"%1\" and everything on it? Formulas that read it will show #REF!. You can undo this until the workbook is saved.").arg(info.sheets[sheets.first()].name)
                                                : tr("Delete the %1 selected sheets and everything on them? Formulas that read them will show #REF!. You can undo this until the workbook is saved.").arg(sheets.size());
        if (!confirm(tr("Delete Sheet"), text)) return;
    }
    QUndoStack *u = m_session->undoStack();
    if (sheets.size() > 1) u->beginMacro(tr("Delete Sheets"));
    for (const int s : sheets) {
        const crunch::EditSession::Outcome o = m_session->deleteSheet(s);
        if (!o.ok) {
            notice(tr("Delete Sheet"), o.problem);
            break;
        }
    }
    if (sheets.size() > 1) u->endMacro();
}

void CrunchWindow::moveCopyCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!m_session || !isReadOnly()) {
        if (!editingAllowed()) return;   // (a workbook open for reading only can still be copied from)
    }
    MoveCopyRequest request;
    bool toOther = false;   // (the sheets are to go to another workbook: chosen, whether or not it is still open)
    request.sheets = selectedSheets();
    const WorkbookInfo &info = m_loaded->book->info();
    if (m_moveCopyAsker) {
        if (!m_moveCopyAsker(&request)) return;
        toOther = request.toOther || request.toNew || (!request.toBook.isNull() && request.toBook != this);
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Move or Copy Sheets"));
        auto *layout = new QVBoxLayout(&dialog);
        QStringList names;
        for (const int s : request.sheets) names << info.sheets[s].name;
        layout->addWidget(plainLabel(new QLabel(tr("Sheets chosen: %1").arg(names.join(QStringLiteral(", "))))));
        auto *label = new QLabel(tr("&Put the sheets in front of"));
        layout->addWidget(label);
        auto *list = new QListWidget;
        list->setObjectName(QStringLiteral("beforeSheet"));
        label->setBuddy(list);
        for (const int place : info.order)
            if (!request.sheets.contains(place)) {
                auto *item = new QListWidgetItem(info.sheets[place].name + (info.sheets[place].state == SheetState::Visible ? QString() : tr(" (hidden)")), list);
                item->setData(Qt::UserRole, place);
            }
        auto *end = new QListWidgetItem(tr("(after the last sheet)"), list);
        end->setData(Qt::UserRole, -1);
        list->setCurrentItem(end);
        layout->addWidget(list);
        auto *copy = new QCheckBox(tr("&Copy them, and leave the originals where they are"));
        copy->setObjectName(QStringLiteral("makeCopy"));
        layout->addWidget(copy);
        // (the other workbooks that are open: a copy can go to one of them)
        QVector<QPointer<CrunchWindow>> others;
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *w = qobject_cast<CrunchWindow *>(top))
                if (w != this && w->m_session && w->isVisible()) others.push_back(w);
        QComboBox *toBook = nullptr;
        QLabel *toNote = nullptr;
        {
            auto *toLabel = new QLabel(tr("&To workbook"));
            layout->addWidget(toLabel);
            toBook = new QComboBox;
            toBook->setObjectName(QStringLiteral("toBook"));
            toLabel->setBuddy(toBook);
            toBook->addItem(tr("(this workbook)"));
            for (const QPointer<CrunchWindow> &w : others) toBook->addItem(w->filePath().isEmpty() ? w->shownTitle() : QFileInfo(w->filePath()).fileName());
            toBook->addItem(tr("(new workbook)"));
            layout->addWidget(toBook);
            toNote = plainLabel(new QLabel);
            toNote->setObjectName(QStringLiteral("toBookNote"));
            toNote->setWordWrap(true);
            layout->addWidget(toNote);
            // (said before it happens: what the copy will not have, what becomes a link, and what a move does here)
            const auto exported = std::make_shared<std::vector<crunch::EditSession::SheetExport>>();
            auto explain = [&, toBook, toNote, exported] {
                const int at = toBook->currentIndex() - 1;
                const bool fresh = at == int(others.size());
                toNote->clear();
                list->setEnabled(at < 0);   // (the place among this workbook's sheets is for this workbook: a sheet put in another goes last)
                if (at < 0) {
                    // (a copy here: what it will not have is said before it is made, as the box says it for another workbook; Cancel leaves everything as it is)
                    if (!copy->isChecked()) return;
                    QStringList left;
                    syncPanes();
                    crunch::CarryBudget budget = carryBudget();
                    for (const int s : request.sheets) {
                        const std::shared_ptr<crunch::SheetCarry> carried = carryObjectsOf(s, &budget);
                        prepareCopyInside(s, carried.get());
                        for (const QString &what : std::as_const(carried->left))
                            if (!left.contains(what)) left << what;
                    }
                    if (!left.isEmpty()) toNote->setText(tr("The copy will not have the %1: those are not copied yet. Choose OK to copy without them, or Cancel.").arg(crunch::EditSession::spokenList(left)));
                    return;
                }
                QStringList said;
                if (!fresh && others[at].isNull()) {
                    toNote->setText(tr("That workbook has been closed."));
                    return;
                }
                // (what the sheets come to, and what is left behind, does not depend on the workbook they go to: taken once, when the box first needs it, and kept while it is open)
                if (exported->empty()) {
                    syncPanes();
                    crunch::CarryBudget budget = carryBudget();
                    for (const int s : request.sheets) {
                        const std::shared_ptr<crunch::SheetCarry> carried = carryObjectsOf(s, &budget);
                        exported->push_back(m_session->exportSheet(s, filePath(), carried ? carried->left : QStringList(), travelsWith(request.sheets, s)));
                    }
                }
                for (size_t i = 0; i < exported->size(); ++i) {
                    const int s = request.sheets[int(i)];
                    const crunch::EditSession::SheetExport &data = (*exported)[i];
                    const crunch::EditSession::Outcome o = fresh ? crunch::EditSession::checkImportNew(data, !copy->isChecked()) : others[at]->m_session->checkImport(data, !copy->isChecked());
                    const QString what = o.problem;
                    if (!what.isEmpty()) said << (request.sheets.size() > 1 ? info.sheets[s].name + QStringLiteral(": ") : QString()) + what;
                }
                if (!copy->isChecked()) said << tr("The sheets are taken out of this workbook. Formulas in other sheets that read them will show an error. Undo here brings them back.");
                toNote->setText(said.join(QLatin1Char('\n')));
            };
            connect(copy, &QCheckBox::toggled, &dialog, [explain](bool) { explain(); });
            connect(toBook, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, explain);
        }
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        request.before = list->currentItem() ? list->currentItem()->data(Qt::UserRole).toInt() : -1;
        request.copy = copy->isChecked();
        if (toBook && toBook->currentIndex() > 0) {
            toOther = true;
            if (toBook->currentIndex() - 1 == int(others.size())) request.toNew = true;
            else request.toBook = others[toBook->currentIndex() - 1];
        }
    }
    if (toOther) {
        copySheetsToWorkbook(request);
        return;
    }
    if (isReadOnly() && !editingAllowed()) return;
    // (a sheet is not put before itself or before one of those that go with it)
    if (request.sheets.contains(request.before)) request.before = -1;
    QUndoStack *u = m_session->undoStack();
    const QString text = request.copy ? tr("Copy Sheets") : tr("Move Sheets");
    if (request.sheets.size() > 1) u->beginMacro(text);
    int last = -1;
    // a copy takes the pictures, shapes, and charts with it, as a copy to another workbook does (the same count of what one save writes, over all the sheets); the sheet and its objects are one step of Undo
    crunch::CarryBudget budget = carryBudget();
    for (const int s : request.sheets) {
        int made = -1;
        std::shared_ptr<crunch::SheetCarry> carry;
        crunch::EditSession::SheetExport extras;
        if (request.copy) {
            syncPanes();
            carry = carryObjectsOf(s, &budget);
            extras = prepareCopyInside(s, carry.get());
        }
        if (request.copy) {
            QString why;
            if (!m_session->canChangeSheetList(true, &why)) {
                notice(tr("Copy Sheet"), why);
                break;
            }
            u->beginMacro(text);   // (the sheet and its objects: one step)
        }
        const crunch::EditSession::Outcome o = request.copy ? m_session->copySheet(s, request.before, QString(), &made, carry ? &carry->left : nullptr, carry ? &carry->names : nullptr) : m_session->moveSheet(s, request.before);
        if (!o.ok) {
            if (request.copy) u->endMacro();
            notice(request.copy ? tr("Copy Sheet") : tr("Move Sheet"), o.problem);
            break;
        }
        QString said = o.problem;
        if (carry && made >= 0) {
            if (extras.ok) {
                const QStringList notPut = m_session->putExtrasOfCopy(extras, made, m_loaded->book->info().sheets[made].name, true);
                if (!notPut.isEmpty()) {
                    // (each item says what it is, "the name Total (why)": the first few, then how many more; a hostile file can have thousands)
                    constexpr int kNamed = 5;
                    QStringList named = notPut.mid(0, kNamed);
                    QString list = crunch::EditSession::spokenList(named);
                    if (notPut.size() > kNamed) list = named.join(QStringLiteral(", ")) + QStringLiteral(", ") + tr("and %1 more").arg(notPut.size() - kNamed);
                    said += (said.isEmpty() ? QString() : QStringLiteral("\n")) + tr("The copy does not have %1.").arg(list);
                }
            }
            const QString lost = putCarriedObjects(*carry, made, m_loaded->book->info().sheets[made].name, QHash<QString, QString>(), true);
            if (!lost.isEmpty()) said += (said.isEmpty() ? QString() : QStringLiteral("\n")) + tr("The copy does not have the %1.").arg(lost);
        }
        if (request.copy) u->endMacro();
        if (!said.isEmpty()) notice(tr("Copy Sheet"), said, false);
        if (made >= 0) last = made;
    }
    if (request.sheets.size() > 1) u->endMacro();
    if (last >= 0) setActiveSheet(last);
}

// Copies or moves the sheets to another open workbook, or to a new one: one step of Undo there, and for a move one here. All of them or none: every sheet is looked at before the first is put in.
void CrunchWindow::copySheetsToWorkbook(const MoveCopyRequest &request)
{
    const bool move = !request.copy;
    CrunchWindow *target = request.toBook.data();
    if (!request.toNew) {
        if (!target) {
            notice(move ? tr("Move Sheet") : tr("Copy Sheet"), tr("The other workbook was closed, so nothing was done."));
            return;
        }
        if (!target->m_session || !target->editingAllowed()) {
            notice(move ? tr("Move Sheet") : tr("Copy Sheet"), tr("The other workbook can't be changed now. It may be open for reading only, or still opening."));
            return;
        }
    }
    std::vector<crunch::EditSession::SheetExport> taken;
    std::vector<std::shared_ptr<crunch::SheetCarry>> carried;
    if (!takeSheetsToMove(request.sheets, move, target, &taken, &carried)) return;
    if (target) {
        putSheetsInto(target, request.sheets, std::move(taken), std::move(carried), move, 0);
        return;
    }
    // a new workbook: made, and shown only when the sheets are in; the sheets are taken again then (what is on them at that moment goes), and a refusal then leaves no window
    auto *fresh = new CrunchWindow();
    fresh->setAttribute(Qt::WA_DeleteOnClose);
    fresh->setNotifier(m_notifier);
    fresh->m_promptForText = m_promptForText;
    fresh->m_anchorHooks = m_anchorHooks;
    fresh->m_getDataTrustAsker = m_getDataTrustAsker;
    fresh->m_lossAsker = m_lossAsker;
    fresh->m_skipLinksOnOpen = true;
    QPointer<CrunchWindow> from(this);
    QPointer<CrunchWindow> into(fresh);
    auto once = std::make_shared<bool>(false);
    // (the sheets are found again by what they are: this workbook as it was, and the places the sheets had in it, none of them deleted since)
    std::weak_ptr<crunch::LoadedBook> thisBook = m_loaded;
    auto go = [from, into, once, thisBook, sheets = request.sheets, move]() {
        if (*once || !into || !into->m_session || !into->m_loaded || !into->m_haveCalc) return;
        *once = true;
        std::vector<crunch::EditSession::SheetExport> now;
        std::vector<std::shared_ptr<crunch::SheetCarry>> nowCarried;
        const int blank = into->m_loaded->book->info().order.size();
        if (!from) {
            into->deleteLater();
            return;
        }
        const QString title = move ? tr("Move Sheet") : tr("Copy Sheet");
        const QString done = move ? tr("nothing was moved") : tr("nothing was copied");
        bool same = from->m_session && from->m_loaded && thisBook.lock() == from->m_loaded;
        if (!same) {
            from->notice(title, tr("This workbook was closed or replaced while the new workbook was opening, so %1.").arg(done));
        } else {
            const WorkbookInfo &info = from->m_loaded->book->info();
            for (const int s : sheets)
                if (s < 0 || s >= info.sheets.size() || info.sheets[s].deleted) same = false;
            if (!same) from->notice(title, tr("A sheet was deleted while the new workbook was opening, so %1. Nothing in this workbook was changed.").arg(done));
        }
        if (same && from->takeSheetsToMove(sheets, move, nullptr, &now, &nowCarried) && from->putSheetsInto(into, sheets, std::move(now), std::move(nowCarried), move, blank)) into->show();
        else into->deleteLater();
    };
    connect(fresh, &CrunchWindow::calculationFinished, fresh, go);
    connect(fresh, &CrunchWindow::loadFinished, fresh, go);
    fresh->newBlank();
}

// The sheets as they are now, each looked at against the workbook they go to (a new one when `target` is null) before anything is changed; false, with the person told, when one can't go.
bool CrunchWindow::takeSheetsToMove(const QVector<int> &sheets, bool move, CrunchWindow *target, std::vector<crunch::EditSession::SheetExport> *taken, std::vector<std::shared_ptr<crunch::SheetCarry>> *carried)
{
    const QString title = move ? tr("Move Sheet") : tr("Copy Sheet");
    if (move) {
        // (the sheets leave this workbook: it must be one that can lose them, and keep a sheet that is shown)
        QString why;
        if (!editingAllowed() || !m_session->canChangeSheetList(false, &why)) {
            if (!why.isEmpty()) notice(title, why);
            return false;
        }
        const WorkbookInfo &info = m_loaded->book->info();
        int shownLeft = 0;
        for (int i = 0; i < info.sheets.size(); ++i)
            if (!info.sheets[i].deleted && info.sheets[i].state == SheetState::Visible && !sheets.contains(i)) ++shownLeft;
        if (shownLeft == 0) {
            notice(tr("Move Sheet"), tr("A workbook must have at least one sheet that is shown. Show another sheet, or add one, and then move this one."));
            return false;
        }
    }
    syncPanes();   // (the panes of the sheet in view are what the window shows now)
    crunch::CarryBudget budget = carryBudget();
    for (const int s : sheets) {
        carried->push_back(carryObjectsOf(s, &budget));
        taken->push_back(m_session->exportSheet(s, filePath(), carried->back() ? carried->back()->left : QStringList(), travelsWith(sheets, s)));
        for (const crunch::EditSession::SheetExport::OwnName &n : taken->back().ownNames) carried->back()->names << n.name;
        const crunch::EditSession::Outcome o = target ? target->m_session->checkImport(taken->back(), move) : crunch::EditSession::checkImportNew(taken->back(), move);
        if (!o.ok || !taken->back().ok) {
            notice(title, sheets.size() > 1 ? m_loaded->book->info().sheets[s].name + QStringLiteral(": ") + o.problem : o.problem);
            return false;
        }
    }
    return true;
}

bool CrunchWindow::putSheetsInto(CrunchWindow *target, const QVector<int> &sheets, std::vector<crunch::EditSession::SheetExport> taken, std::vector<std::shared_ptr<crunch::SheetCarry>> carried, bool move, int blank)
{
    const QString title = move ? tr("Move Sheet") : tr("Copy Sheet");
    std::vector<const crunch::EditSession::SheetExport *> batch;
    for (const crunch::EditSession::SheetExport &t : taken) batch.push_back(&t);
    // the sheets a new workbook began with are taken out once the others are in
    const QVector<int> blanks = blank > 0 ? target->m_session->sheetOrder() : QVector<int>();
    QVector<int> made;
    // all of them or none; a move puts nothing in that the other workbook can't take whole (the sheets here are taken out only when all of them are in there)
    const crunch::EditSession::Outcome o = target->m_session->importSheets(batch, -1, QStringList(), &made, move, blanks, [&](size_t index, int sheet, const QString &name, const QHash<QString, QString> &mates) {
        return index < carried.size() && carried[index] ? target->putCarriedObjects(*carried[index], sheet, name, mates) : QString();
    });
    if (!o.ok) {
        notice(title, o.problem);
        return false;
    }
    QStringList said;
    if (!o.problem.isEmpty()) said << o.problem;
    if (!made.isEmpty()) target->setActiveSheet(made.last());
    if (move) {
        // the sheets leave this workbook: one step of Undo here
        QUndoStack *mine = m_session->undoStack();
        if (sheets.size() > 1) mine->beginMacro(tr("Move Sheets to Another Workbook"));
        for (const int s : sheets) {
            const crunch::EditSession::Outcome gone = m_session->deleteSheet(s);
            if (!gone.ok) {
                said << tr("The sheet was copied, but could not be taken out of this workbook: %1").arg(gone.problem);
                break;
            }
        }
        if (sheets.size() > 1) mine->endMacro();
    }
    if (!said.isEmpty()) notice(title, said.join(QLatin1Char('\n')), false);
    return true;
}

// The names of the other sheets that go with `sheet` (a formula that reads one of them reads its copy).
QStringList CrunchWindow::travelsWith(const QVector<int> &sheets, int sheet) const
{
    QStringList out;
    const WorkbookInfo &info = m_loaded->book->info();
    for (const int s : sheets)
        if (s != sheet && s >= 0 && s < info.sheets.size()) out << info.sheets[s].name;
    return out;
}

crunch::CarryBudget CrunchWindow::carryBudget() const
{
    crunch::CarryBudget budget;
    if (m_objects) {
        budget.objects = m_objects->limits().maxAdded;
        budget.bytes = m_objects->limits().maxBytes;
        budget.points = m_objects->limits().maxPoints;
    }
    return budget;
}

// The pictures, shapes, text boxes, groups, and lines of the sheet, each as the clipboard holds it, with where it is and its marks. What can't come is named as the notes of a copy name it: a diagram
// or another kind of object, one that uses something that is no picture of the workbook (a link), one too large, and what is past the most a save of the other workbook writes. A shape that
// shows a cell's text and a barcode that reads a cell come with what they show and no link: the cell they read is named by this workbook's sheet, which the other has not.
std::shared_ptr<crunch::SheetCarry> CrunchWindow::carryObjectsOf(int sheet, crunch::CarryBudget *budget)
{
    using Kind = jp::office::sheet::ObjectKind;
    auto out = std::make_shared<crunch::SheetCarry>();
    ++m_carriesMade;
    auto add = [&out](const QString &what) {
        if (!out->left.contains(what)) out->left << what;
    };
    if (m_loaded && m_loaded->book && sheet >= 0 && sheet < m_loaded->book->info().sheets.size()) out->sheetName = m_loaded->book->info().sheets[sheet].name;
    if (!m_objects) return out;
    // (objects of the drawing that are not listed: one that can't be drawn, or more anchors than are read)
    const crunch::DrawingCounts counts = m_objects->counts(sheet);
    if (counts.leftOut > 0 || counts.truncated) add(tr("other objects over the cells"));
    for (const crunch::SheetObjects::ObjectInfo &o : m_objects->describe(sheet)) {
        switch (o.kind) {
        case Kind::Chart: {
            crunch::CarriedObject item;
            QString why;
            if (budget->objects <= 0 || !m_objects->canEditChart(sheet, o.id, &why)) {
                add(tr("charts that JeffCrunch can't copy yet"));
                continue;
            }
            jp::office::Chart chart = m_objects->chartNow(sheet, o.id);
            const qint64 points = m_objects->pointsOf(sheet, chart);
            if (points > budget->points) {
                add(tr("charts that JeffCrunch can't copy yet"));
                continue;
            }
            budget->objects -= 1;
            budget->points -= points;
            chart.clearPartLinks();
            // (a chart that follows a pivot table names the first workbook's file and a table that is not there: it comes as a plain chart of the numbers it showed)
            chart.pivotName.clear();
            chart.pivotFmtId = 0;
            chart.pivotSourceExt.clear();
            chart.pivotFmts.clear();
            chart.pivotButtons = jp::office::Chart::PivotButtons();
            chart.pivotTable = -1;
            chart.externalAutoUpdate = false;
            item.chart = std::move(chart);
            item.name = o.name;
            item.description = o.description;
            item.anchor = m_objects->anchorOf(sheet, o.id);
            const crunch::ObjectState state = m_objects->stateOf(sheet, o.id);
            item.prints = state.prints;
            item.locked = state.locked;
            item.hidden = state.hidden;
            out->objects.push_back(std::move(item));
            continue;
        }
        case Kind::Diagram: add(tr("diagrams")); continue;
        case Kind::Other: add(tr("other objects over the cells")); continue;
        default: break;
        }
        const QString what = o.kind == Kind::Picture ? tr("pictures") : tr("shapes, text boxes, and lines");
        crunch::CarriedObject item;
        if (budget->objects <= 0 || !m_objects->copyElement(sheet, o.id, &item.clip, nullptr)) {
            add(what);
            continue;
        }
        qint64 bytes = 0;
        for (const crunch::ClipMedia &m : std::as_const(item.clip.media)) bytes += m.bytes.size();
        if (bytes > budget->bytes) {
            add(what);
            continue;
        }
        budget->objects -= 1;
        budget->bytes -= bytes;
        if (QString::fromUtf8(item.clip.elementXml).contains(QRegularExpression(QStringLiteral("textlink=[\"'][^\"']")))) {
            item.clip.elementXml = withFirstObjectTextLink(item.clip.elementXml, QString(), QString(), false);
            add(tr("links from shapes to cells"));
        }
        {
            jp::office::BarcodeMarker marker = jp::office::readBarcodeMarkerXml(item.clip.elementXml, item.clip.namespaces);
            if (!marker.isEmpty() && marker.settings.contains(QStringLiteral("cell"))) {
                marker.settings.remove(QStringLiteral("cell"));
                item.clip.elementXml = withFirstObjectBarcodeMarker(item.clip.elementXml, jp::office::barcodeMarkerExtXml(marker.settings, marker.pngHash, marker.svgHash));
                add(tr("links from barcodes to cells"));
            }
        }
        const crunch::ObjectState state = m_objects->stateOf(sheet, o.id);
        item.anchor = m_objects->anchorOf(sheet, o.id);
        item.prints = state.prints;
        item.locked = state.locked;
        item.hidden = state.hidden;
        out->objects.push_back(std::move(item));
    }
    return out;
}

// What a copy inside the workbook takes besides the objects over the cells: the notes, the sheet's own names, and the sparklines come as they do to another workbook (the cells are the copy's own: not
// taken). `carry->left` becomes everything the copy will not have, and `carry->names` the names of the sheet that stay the first sheet's (a chart that reads one keeps reading that).
crunch::EditSession::SheetExport CrunchWindow::prepareCopyInside(int sheet, crunch::SheetCarry *carry)
{
    crunch::EditSession::SheetExport extras = m_session->exportSheet(sheet, filePath(), carry->left, QStringList(), true);
    if (extras.ok) {
        carry->left = extras.notCopied;
    } else {
        for (const QString &what : {tr("notes"), tr("sparklines"), tr("names that belong to the sheet alone (a print area, say)")})
            if (!carry->left.contains(what)) carry->left << what;
    }
    // (one pass over the names: the sheet's own are tested first, and the carried ones are looked up in a set)
    QSet<QString> carried;
    for (const crunch::EditSession::SheetExport::OwnName &o : extras.ownNames) carried.insert(o.name.toCaseFolded());
    const crunch::NameTable &table = m_session->names();
    for (int id = 0; id < table.slots(); ++id) {
        const crunch::NameEntry &entry = table.at(id);
        if (entry.alive && entry.scope == sheet && (!extras.ok || !carried.contains(entry.name.toCaseFolded()))) carry->names << entry.name;
    }
    return extras;
}

// Puts the objects on the sheet (new, in this workbook), as one step of Undo (`sameWorkbook`: the objects come from a sheet of this workbook, whose other sheets are still there to be read); answers what could not be put in (empty: all of it).
QString CrunchWindow::putCarriedObjects(const crunch::SheetCarry &carry, int sheet, const QString &name, const QHash<QString, QString> &mates, bool sameWorkbook)
{
    if (carry.objects.empty()) return QString();
    if (!m_objects || !m_session) return tr("pictures and shapes (this workbook can't hold them now)");
    std::vector<crunch::ObjectEdit> edits;
    std::vector<int> made;
    int refused = 0;
    QString why;
    for (const crunch::CarriedObject &item : carry.objects) {
        QString problem;
        int id = -1;
        if (item.chart) {
            // what a chart reads on the sheet itself, or on a sheet that comes with it, is read on the copy; what it reads on any other sheet of the first workbook is not read here at all: the chart keeps the
            // numbers and words it showed, as a chart put in another workbook does (a link to the first workbook's file is for cells, and a chart has none)
            jp::office::Chart chart = *item.chart;
            auto follow = [&](QString *ref) {
                if (ref->isEmpty()) return;
                if (sameWorkbook) {
                    // the same workbook: what is read on the copied sheet is read on the copy; the other sheets and the workbook's names are still the same ones. A name of the sheet alone that came
                    // with the copy is the copy's now; one that could not come (`carry.names`) stays the first sheet's, and a chart that reads it keeps reading that
                    for (const QString &n : carry.names) {
                        const QRegularExpression own(QStringLiteral("^=?(?:(?:'%1'|%1)!)?%2$").arg(QRegularExpression::escape(QString(carry.sheetName).replace(QLatin1Char('\''), QStringLiteral("''"))), QRegularExpression::escape(n)),
                                                     QRegularExpression::CaseInsensitiveOption);
                        if (own.match(*ref).hasMatch()) return;
                    }
                    *ref = renameSheetInFormula(*ref, carry.sheetName, name);
                    return;
                }
                // a name goes only if it is one of this sheet's that go with it (as the names do for formulas: the others are the first workbook's, and here may be none or mean something else)
                for (const QString &n : carry.names) {
                    const QRegularExpression own(QStringLiteral("^=?(?:(?:'%1'|%1)!)?%2$").arg(QRegularExpression::escape(QString(carry.sheetName).replace(QLatin1Char('\''), QStringLiteral("''"))), QRegularExpression::escape(n)),
                                                 QRegularExpression::CaseInsensitiveOption);
                    if (own.match(*ref).hasMatch()) {
                        *ref = renameSheetInFormula(*ref, carry.sheetName, name, nullptr, true);
                        return;
                    }
                }
                if (readsAName(*ref)) {
                    ref->clear();
                    return;
                }
                SheetLinkFacts facts;
                const QString text = linkSheetsInFormula(*ref, carry.sheetName, name, 1, &facts, jp::calc::ParseLimits(), &mates);
                *ref = facts.readsOthers || facts.threeD || facts.readsLinks || facts.unreadable ? QString() : text;
            };
            for (jp::office::ChartPlot &p : chart.plots)
                for (jp::office::ChartSeries &s : p.series)
                    for (QString *ref : {&s.nameRef, &s.categoryRef, &s.valueRef, &s.xRef, &s.sizeRef}) follow(ref);
            follow(&chart.title.ref);
            for (jp::office::ChartAxis &a : chart.axes) follow(&a.title.ref);
            id = m_objects->makeChart(sheet, chart, item.anchor, &problem);
        } else {
            id = m_objects->makeElement(sheet, item.clip, item.anchor, &problem);
        }
        if (id < 0) {
            ++refused;
            if (why.isEmpty()) why = problem;
            continue;
        }
        made.push_back(id);
        crunch::ObjectEdit e;
        e.sheet = sheet;
        e.id = id;
        e.before = m_objects->stateOf(sheet, id);
        e.after = e.before;
        e.after.deleted = false;
        if (item.locked >= 0) e.before.locked = e.after.locked = item.locked;
        if (item.hidden >= 0) e.after.hidden = item.hidden;
        if (item.prints >= 0) e.after.prints = item.prints;
        if (!item.chart) {
            // (Redo makes it again when it makes the sheet again)
            qint64 held = item.clip.elementXml.size() + item.clip.namespaces.size();
            for (const crunch::ClipMedia &m : item.clip.media) held += m.bytes.size();
            e.after.remake = std::make_shared<const crunch::ObjectClip>(item.clip);
            e.after.remakeBytes = held;
        }
        if (item.chart) {
            if (!item.name.isEmpty()) e.after.name = item.name;
            e.after.describes = true;
            e.after.description = item.description;
        }
        edits.push_back(std::move(e));
    }
    if (!edits.empty()) {
        const crunch::EditSession::Outcome o = m_session->changeObjects(std::move(edits), sameWorkbook ? tr("Copy Sheet") : tr("Copy Sheet to Another Workbook"));
        if (!o.ok) {
            for (const int id : made) m_objects->discardMade(sheet, id);
            return tr("pictures and shapes (%1)").arg(o.problem);
        }
    }
    return refused > 0 ? tr("pictures and shapes that this workbook can't hold (%1)").arg(why) : QString();
}

void CrunchWindow::hideSheetsCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    const QVector<int> sheets = selectedSheets();
    // (a workbook keeps at least one sheet that is shown: if these are all of them, nothing is hidden)
    const WorkbookInfo &info = m_loaded->book->info();
    int shownLeft = 0;
    for (int i = 0; i < info.sheets.size(); ++i)
        if (!info.sheets[i].deleted && info.sheets[i].state == SheetState::Visible && !sheets.contains(i)) ++shownLeft;
    if (shownLeft == 0) {
        notice(tr("Hide Sheet"), tr("A workbook must have at least one sheet that is shown."));
        return;
    }
    QUndoStack *u = m_session->undoStack();
    if (sheets.size() > 1) u->beginMacro(tr("Hide Sheets"));
    for (const int s : sheets) {
        const crunch::EditSession::Outcome o = m_session->setSheetHidden(s, true);
        if (!o.ok) {
            notice(tr("Hide Sheet"), o.problem);
            break;
        }
    }
    if (sheets.size() > 1) u->endMacro();
}

void CrunchWindow::setTabColorCommand(const ColorSpec &color)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed()) return;
    const QVector<int> sheets = selectedSheets();
    QUndoStack *u = m_session->undoStack();
    if (sheets.size() > 1) u->beginMacro(tr("Tab Color"));
    for (const int s : sheets) {
        const crunch::EditSession::Outcome o = m_session->setTabColor(s, color);
        if (!o.ok) {
            notice(tr("Tab Color"), o.problem);
            break;
        }
    }
    if (sheets.size() > 1) u->endMacro();
}

QMenu *CrunchWindow::buildTabColorMenu(QWidget *owner)
{
    auto *menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("tabColorMenu"));
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        auto *grid = new QWidgetAction(menu);
        grid->setDefaultWidget(colorGridWidget(workbookColors(), [this, menu](const ColorRef &c) {
            menu->close();
            setTabColorCommand(colorSpecOf(c));
        }, menu));
        menu->addAction(grid);
        menu->addSeparator();
        menu->addAction(icon(QStringLiteral("circle-slash")), tr("No Color"), this, [this] { setTabColorCommand(ColorSpec()); });
    });
    return menu;
}

QMenu *CrunchWindow::buildUnhideMenu(QWidget *owner)
{
    auto *menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("unhideMenu"));
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        int n = 0;
        if (m_loaded && m_loaded->book) {
            const WorkbookInfo &info = m_loaded->book->info();
            for (const int place : info.order) {
                if (info.sheets[place].deleted || info.sheets[place].state == SheetState::Visible) continue;
                ++n;
                const QString name = info.sheets[place].name;
                menu->addAction(name, this, [this, place] {
                    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
                    if (!editingAllowed()) return;
                    const crunch::EditSession::Outcome o = m_session->setSheetHidden(place, false);
                    if (!o.ok) notice(tr("Unhide Sheet"), o.problem);
                });
            }
        }
        if (n == 0) menu->addAction(tr("No hidden sheets"))->setEnabled(false);
    });
    return menu;
}

// The menu of a tab (a right click): the commands for the sheets picked.
void CrunchWindow::showTabMenu(const QPoint &globalPos)
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setObjectName(QStringLiteral("sheetMenu"));
    menu->addAction(act(QStringLiteral("sheet.insert")));
    menu->addAction(act(QStringLiteral("sheet.delete")));
    menu->addAction(act(QStringLiteral("sheet.rename")));
    menu->addAction(act(QStringLiteral("sheet.moveCopy")));
    menu->addSeparator();
    QMenu *color = buildTabColorMenu(menu);
    color->setTitle(tr("Tab Color"));
    color->setIcon(icon(QStringLiteral("palette")));
    menu->addMenu(color);
    menu->addSeparator();
    menu->addAction(act(QStringLiteral("sheet.hide")));
    QMenu *unhide = buildUnhideMenu(menu);
    unhide->setTitle(tr("Unhide Sheet"));
    unhide->setIcon(icon(QStringLiteral("eye")));
    menu->addMenu(unhide);
    menu->addSeparator();
    menu->addAction(act(QStringLiteral("protect.sheet")));
    menu->popup(globalPos);
}

} // namespace jp
