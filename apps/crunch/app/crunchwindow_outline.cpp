// The outline of the rows and columns in the window: the margins with the brackets and buttons beside the rows and above the columns, the commands that group and ungroup the selected rows and
// columns, and what a click on a button does (hide or show a group's lines, or show the outline down to a level). The sheet is changed by the session, one step for each.

#include "app/crunchwindow.h"

#include "app/outlinegutter.h"
#include "app/uistyle.h"
#include "sheetedit/editsession.h"
#include "sheetedit/outline.h"
#include "grid/gridview.h"
#include "grid/pagelayoutview.h"

#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QUndoStack>

#include <algorithm>

namespace jp {

void CrunchWindow::createOutlineActions()
{
    mk("outline.groupRows", tr("Group Rows"), "list-tree", QKeySequence(), [this] { groupSelected(false, true); }, false, false);
    mk("outline.ungroupRows", tr("Ungroup Rows"), "list-x", QKeySequence(), [this] { groupSelected(false, false); }, false, false);
    mk("outline.groupColumns", tr("Group Columns"), "list-tree", QKeySequence(), [this] { groupSelected(true, true); }, false, false);
    mk("outline.ungroupColumns", tr("Ungroup Columns"), "list-x", QKeySequence(), [this] { groupSelected(true, false); }, false, false);
    mk("outline.showDetail", tr("Show Detail"), "list-tree", QKeySequence(), [this] { showHideDetail(true); }, false, false);
    mk("outline.hideDetail", tr("Hide Detail"), "list-x", QKeySequence(), [this] { showHideDetail(false); }, false, false);
    mk("outline.auto", tr("Auto Outline"), "list-tree", QKeySequence(), [this] { autoOutlineSheet(true); }, false, false);
    mk("outline.clear", tr("Clear Outline"), "list-x", QKeySequence(), [this] { autoOutlineSheet(false); }, false, false);
    mk("outline.settings", tr("Outline Settings…"), "list-tree", QKeySequence(), [this] { outlineSettings(); }, false, false);
    mk("view.outline", tr("Outline Symbols"), "list-tree", QKeySequence(), [this] { refreshOutline(true); }, true)->setChecked(true);
    for (const char *id : {"outline.groupRows", "outline.ungroupRows", "outline.groupColumns", "outline.ungroupColumns", "outline.showDetail", "outline.hideDetail", "outline.auto", "outline.clear", "outline.settings"}) m_opsActions << QString::fromLatin1(id);
}

// The widgets beside the rows and above the columns, with the grid in the middle of them.
QWidget *CrunchWindow::buildOutlineGutters(QWidget *parent)
{
    auto *host = new QWidget(parent);
    auto *layout = new QGridLayout(host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_rowGutter = new OutlineGutter(false, m_view, host);
    m_columnGutter = new OutlineGutter(true, m_view, host);
    m_view->setParent(host);
    layout->addWidget(m_columnGutter, 0, 1);
    layout->addWidget(m_rowGutter, 1, 0);
    layout->addWidget(m_view, 1, 1);
    layout->setRowStretch(1, 1);
    layout->setColumnStretch(1, 1);
    auto clicked = [this](bool columns) {
        return [this, columns](quint32 first, quint32 last, int level, bool collapsed, qint64 summary) {
            crunch::Outline::Group g;
            g.first = first;
            g.last = last;
            g.level = level;
            g.collapsed = collapsed;
            g.summary = summary;
            outlineGroupClicked(columns, g);
        };
    };
    connect(m_rowGutter, &OutlineGutter::groupClicked, this, clicked(false));
    connect(m_columnGutter, &OutlineGutter::groupClicked, this, clicked(true));
    connect(m_rowGutter, &OutlineGutter::levelClicked, this, [this](int level) { outlineLevelClicked(false, level); });
    connect(m_columnGutter, &OutlineGutter::levelClicked, this, [this](int level) { outlineLevelClicked(true, level); });
    connect(m_view, &grid::GridView::viewChanged, this, [this] {
        if (m_rowGutter) m_rowGutter->update();
        if (m_columnGutter) m_columnGutter->update();
    });
    return host;
}

// The outline of the sheet in view, worked out again (after the sheet is shown, or a step changed its rows or columns).
void CrunchWindow::refreshOutline(bool force)
{
    if (!m_rowGutter || !m_columnGutter) return;
    const bool show = m_session && m_loaded && m_haveCalc && m_sheet >= 0 && act("view.outline")->isChecked() && !(m_pageView && m_pageView->isVisible());
    if (!show) {
        m_outlineSeen = std::make_tuple(nullptr, -1, qint64(-1));
        m_rowGutter->setOutline(nullptr);
        m_columnGutter->setOutline(nullptr);
        return;
    }
    // (the outline is made again only for another sheet or workbook, or after a step that may have changed the lines; a merge, a format, or a width is not that)
    const std::tuple<const void *, int, qint64> now{m_session.get(), m_sheet, m_session->outlineRevision()};
    if (!force && now == m_outlineSeen) return;
    m_outlineSeen = now;
    m_rowGutter->setOutline(std::make_shared<const crunch::Outline>(m_session->outlineOf(m_sheet, false)));
    m_columnGutter->setOutline(std::make_shared<const crunch::Outline>(m_session->outlineOf(m_sheet, true)));
}

void CrunchWindow::outlineGroupClicked(bool columns, const crunch::Outline::Group &group)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const crunch::Outline outline = m_session->outlineOf(m_sheet, columns);
    const auto changes = group.collapsed ? outline.expand(group) : outline.collapse(group);
    const crunch::EditSession::Outcome o = m_session->changeOutline(m_sheet, columns, changes, group.collapsed ? tr("Show Detail") : tr("Hide Detail"));
    if (!o.ok) notice(tr("Outline"), o.problem);
}

void CrunchWindow::outlineLevelClicked(bool columns, int level)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const crunch::Outline outline = m_session->outlineOf(m_sheet, columns);
    const crunch::EditSession::Outcome o = m_session->changeOutline(m_sheet, columns, outline.showButton(level), tr("Show Level %1").arg(level));
    if (!o.ok) notice(tr("Outline"), o.problem);
}

// Show Detail or Hide Detail: for the rows of the selection (or the columns, when whole columns are selected, or when no group is found among the rows). Hide Detail collapses the innermost
// open group that has a selected line or whose summary line is selected; Show Detail opens the outermost collapsed group whose summary line is selected. Each is one step.
void CrunchWindow::showHideDetail(bool show)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const grid::Selection &sel = m_view->selection();
    const bool columnsFirst = sel.whole == grid::Selection::Whole::Columns;
    for (int pass = 0; pass < 2; ++pass) {
        const bool columns = (pass == 0) == columnsFirst;
        const grid::GridRange r = sel.range;
        const quint32 first = quint32(std::max<qint64>(0, columns ? r.col1 : r.row1)), last = quint32(std::max<qint64>(0, columns ? r.col2 : r.row2));
        const crunch::Outline outline = m_session->outlineOf(m_sheet, columns);
        std::vector<crunch::Outline::Group> chosen;
        int level = show ? 99 : 0;
        for (const crunch::Outline::Group &g : outline.groups(first > 0 ? first - 1 : 0, last + 1)) {
            const bool onSummary = g.summary >= qint64(first) && g.summary <= qint64(last);
            const bool inside = g.first <= last && g.last >= first;
            if (show ? !(g.collapsed && onSummary) : (g.collapsed || !(onSummary || inside))) continue;
            if (show ? g.level < level : g.level > level) {
                level = g.level;
                chosen.clear();
            }
            if (g.level == level) chosen.push_back(g);
        }
        if (chosen.empty()) continue;
        std::vector<crunch::OutlineChange> changes;
        for (const crunch::Outline::Group &g : chosen) {
            const auto part = show ? outline.expand(g) : outline.collapse(g);
            changes.insert(changes.end(), part.begin(), part.end());
        }
        const crunch::EditSession::Outcome o = m_session->changeOutline(m_sheet, columns, changes, show ? tr("Show Detail") : tr("Hide Detail"));
        if (!o.ok) notice(tr("Outline"), o.problem);
        return;
    }
    notice(tr("Outline"), show ? tr("Select the row or column that sums up a collapsed group (the one with the plus button), and try again. Nothing was changed.")
                               : tr("Select a row or column that is in a group, or the one that sums it up, and try again. Nothing was changed."));
}

// Group or Ungroup: the rows (columns) of the selection get a level more (less).
void CrunchWindow::groupSelected(bool columns, bool group)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const grid::GridRange r = m_view->selection().range;
    const quint32 first = quint32(std::max<qint64>(0, columns ? r.col1 : r.row1)), last = quint32(std::max<qint64>(0, columns ? r.col2 : r.row2));
    const crunch::Outline outline = m_session->outlineOf(m_sheet, columns);
    const auto changes = group ? outline.group(first, last) : outline.ungroup(first, last);
    if (changes.empty()) {
        notice(tr("Outline"), group ? tr("These %1 are already in the deepest group of an outline, which has 7 levels.").arg(columns ? tr("columns") : tr("rows"))
                                    : tr("These %1 are not in a group.").arg(columns ? tr("columns") : tr("rows")));
        return;
    }
    const crunch::EditSession::Outcome o = m_session->changeOutline(m_sheet, columns, changes, group ? (columns ? tr("Group Columns") : tr("Group Rows")) : (columns ? tr("Ungroup Columns") : tr("Ungroup Rows")));
    if (!o.ok) notice(tr("Outline"), o.problem);
}

// Auto Outline (the groups the sheet's formulas call for) or Clear Outline (all of the sheet's groups taken away), for rows and columns together, as one step. An outline the sheet has is
// replaced only when the person says so; when no formula calls for a group nothing is changed.
void CrunchWindow::autoOutlineSheet(bool make)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    if (!make) {
        const int steps = m_session->undoStack()->count();
        const crunch::EditSession::Outcome o = m_session->clearOutline(m_sheet);
        if (!o.ok) notice(tr("Outline"), o.problem);
        else if (m_session->undoStack()->count() == steps) notice(tr("Outline"), tr("This sheet has no outline to clear."));
        else setStatus(tr("Outline cleared."));
        return;
    }
    crunch::EditSession::AutoOutlineReport report;
    crunch::EditSession::Outcome o = m_session->autoOutline(m_sheet, &report, false);
    if (!o.ok && o.confirm) {
        if (!askReplaceOutline()) return;   // (nothing is done, and nothing is said: it was the person's answer)
        o = m_session->autoOutline(m_sheet, &report, true);
    }
    if (!o.ok) {
        notice(tr("Outline"), o.problem);
        return;
    }
    if (!report.groupsFound) {
        notice(tr("Outline"), report.tooLong > 0 ? tr("The groups the formulas call for are longer than %1 rows, and were left out. Nothing was changed.").arg(QLocale().toString(crunch::EditSession::kMaxAutoOutlineLines))
                                                 : tr("No totals were found: no formula here adds up two or more rows or columns that lie wholly above, below, left of, or right of it. Nothing was changed."));
        return;
    }
    if (!report.changed) {
        notice(tr("Outline"), tr("The outline of this sheet is already the one its formulas call for. Nothing was changed."));
        return;
    }
    QString said = tr("Outline made from the formulas.");
    if (report.tooDeep) said += QLatin1Char(' ') + tr("Some groups were left out because an outline has at most %1 levels.").arg(crunch::kMaxOutlineLevel);
    if (report.tooLong > 0) said += QLatin1Char(' ') + tr("Groups of more than %1 rows were left out.").arg(QLocale().toString(crunch::EditSession::kMaxAutoOutlineLines));
    if (!o.note.isEmpty()) said += QLatin1Char(' ') + o.note;
    setStatus(said);
}

namespace {

// A step that changes nothing and is not kept: pushed after a step was undone, it takes what could be redone off the stack.
class ForgetStep : public QUndoCommand {
public:
    ForgetStep() { setObsolete(true); }
};

} // namespace

// Outline Settings: whether the lines that sum up a group are below its rows and right of its columns, or above and left. The outline's groups stay where they are, and one step of Undo.
void CrunchWindow::outlineSettings()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return;
    const jp::office::sheet::SheetFormat now = m_session->sheetFormat(m_sheet);
    bool below = now.summaryBelow, right = now.summaryRight, styles = now.applyStyles, applyNow = false;
    if (m_outlineSettingsAsker) {
        if (!m_outlineSettingsAsker(&below, &right)) return;
        if (m_outlineStylesAsker) m_outlineStylesAsker(&styles, &applyNow);
    } else {
        QDialog dialog(this);
        dialog.setObjectName(QStringLiteral("outlineSettingsDialog"));
        dialog.setWindowTitle(tr("Outline Settings"));
        auto *layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(20, 20, 20, 20);
        layout->setSpacing(8);
        auto *rows = new QCheckBox(tr("Summary rows below detail"), &dialog);
        rows->setObjectName(QStringLiteral("outlineSummaryBelow"));
        rows->setChecked(below);
        auto *columns = new QCheckBox(tr("Summary columns to the right of detail"), &dialog);
        columns->setObjectName(QStringLiteral("outlineSummaryRight"));
        columns->setChecked(right);
        layout->addWidget(rows);
        layout->addWidget(columns);
        auto *automatic = new QCheckBox(tr("Automatic styles"), &dialog);
        automatic->setObjectName(QStringLiteral("outlineAutomaticStyles"));
        automatic->setChecked(styles);
        automatic->setToolTip(tr("Summary rows and columns get a style for their level when an outline is made."));
        layout->addWidget(automatic);
        auto *apply = new QPushButton(tr("Apply Styles"), &dialog);
        apply->setObjectName(QStringLiteral("outlineApplyStyles"));
        apply->setAutoDefault(false);
        layout->addWidget(apply, 0, Qt::AlignLeft);
        layout->addSpacing(8);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(apply, &QPushButton::clicked, &dialog, [&dialog, &applyNow] {
            applyNow = true;
            dialog.accept();
        });
        if (dialog.exec() != QDialog::Accepted) return;
        below = rows->isChecked();
        right = columns->isChecked();
        styles = automatic->isChecked();
    }
    const bool changed = below != now.summaryBelow || right != now.summaryRight || styles != now.applyStyles;
    if (!changed && !applyNow) return;
    // (the setting and the styling of one click are one step of Undo)
    QUndoStack *undo = m_session->undoStack();
    const int start = undo->index();
    const bool oneStep = applyNow && changed;   // (styling alone is a step of its own)
    if (oneStep) undo->beginMacro(tr("Apply Styles"));
    crunch::EditSession::Outcome o;
    if (changed) o = m_session->setOutlineDirection(m_sheet, below, right, tr("Outline Settings"), false, styles);
    int styled = 0;
    if (o.ok && applyNow) o = m_session->applyOutlineStyles(m_sheet, selectedRange(), tr("Apply Styles"), &styled);
    if (oneStep) undo->endMacro();
    if (!o.ok) {
        if (oneStep && undo->index() > start) {   // (a refused click leaves nothing done, and nothing to redo)
            undo->undo();
            undo->push(new ForgetStep);
        }
        notice(tr("Outline"), o.problem);
        return;
    }
    if (!applyNow) return;
    if (styled == 0) notice(tr("Outline"), tr("There are no grouped rows or columns here. Group some, and try again."));
    else updateFormatState();
}

bool CrunchWindow::askReplaceOutline()
{
    if (m_outlineReplaceAsker) return m_outlineReplaceAsker();
    jp::MessageBox box(QMessageBox::Question, tr("Auto Outline"), tr("This sheet has an outline. Replace it with one made from the formulas?"), QMessageBox::NoButton, this);
    box.setTextFormat(Qt::PlainText);
    QPushButton *replace = box.addButton(tr("Replace"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == replace;
}

} // namespace jp
