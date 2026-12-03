// The Formulas tab, the parts about writing formulas and defined names: the help while a formula is typed (functions and names that fit, the arguments of the function being typed), the
// list of names, a name made for the cells selected or from the labels round them, and a name put in a formula.
#include "app/crunchwindow.h"
#include "app/plaintext.h"

#include "app/formulahelper.h"
#include "app/namesdialog.h"
#include "core/functioninfo.h"
#include "sheetedit/namesfromcells.h"
#include "sheet/refshift.h"

#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QLineEdit>
#include <QMenu>
#include <QVBoxLayout>

#include <algorithm>

namespace jp {

namespace {

// The cells selected as cells of the model.
jp::office::sheet::CellRange cellsOf(const grid::GridRange &r)
{
    jp::office::sheet::CellRange c;
    c.valid = true;
    c.row1 = quint32(std::max<qint64>(0, r.row1));
    c.col1 = quint32(std::max<qint64>(0, r.col1));
    c.row2 = quint32(std::max<qint64>(0, r.row2));
    c.col2 = quint32(std::max<qint64>(0, r.col2));
    return c;
}

// The cells as a name writes them: "Sheet1!$A$1:$B$2".
QString absoluteRef(const QString &sheetName, const jp::office::sheet::CellRange &r)
{
    using namespace jp::office::sheet;
    QString text = sheetNamePrefix(sheetName) + QLatin1Char('$') + columnName(r.col1) + QLatin1Char('$') + QString::number(r.row1 + 1);
    if (r.row1 != r.row2 || r.col1 != r.col2) text += QStringLiteral(":$") + columnName(r.col2) + QLatin1Char('$') + QString::number(r.row2 + 1);
    return text;
}

} // namespace

// ---- the help while typing

void CrunchWindow::createFormulaHelper()
{
    m_helper = new FormulaHelper(this);
    m_helper->attach(m_cellEditor);
    m_helper->attach(m_formulaBar);
    m_helper->setSources([this]() -> const crunch::CompletionIndex & { return completionIndex(); }, [this](const crunch::Completion &c) { return completionDetail(c); });
    connect(m_helper, &FormulaHelper::functionHelpRequested, this, [this](const QString &name) {
        const crunch::FunctionDoc *doc = crunch::docOf(name);
        if (doc) showHelp(crunch::helpTopicOf(*doc));
    });
    m_helper->setSeparator([this] { return crunch::argumentSeparator(m_session ? m_session->locale() : QLocale()); });
    m_helper->setLanguage([this] { return formulaLanguage(); });
}

// The index the lists are made from: made again when a name was made, changed, or taken away, or another sheet is open.
const crunch::CompletionIndex &CrunchWindow::completionIndex()
{
    if (!m_session) {
        static const crunch::CompletionIndex none;
        return none;
    }
    const qint64 generation = m_session->names().generation();
    const int undoIndex = m_session->undoStack()->index();
    if (generation != m_completionsGeneration || m_sheet != m_completionsSheet || undoIndex != m_completionsUndo) {
        QStringList tables;
        std::vector<std::pair<QString, QStringList>> columns;
        if (const jp::office::sheet::Workbook *book = m_session->workbook())
            for (const jp::office::sheet::Table &t : book->tables()) {
                tables << t.name;
                if (int(columns.size()) < crunch::CompletionIndex::kMaxTablesIndexed) columns.emplace_back(t.name, t.columns);
            }
        m_completions.build(m_session->names(), m_sheet, tables);
        m_completions.setTableColumns(columns);
        m_completionsGeneration = generation;
        m_completionsUndo = undoIndex;
        m_completionsSheet = m_sheet;
    }
    m_completions.setLanguage(formulaLanguage());
    {
        // (a reference with no table's name, as in [@Amount], is of the table the cell being written is in)
        const int t = selectedTable();
        m_completions.setCellTable(t >= 0 ? m_session->workbook()->tables()[t].name : QString());
    }
    return m_completions;
}

QString CrunchWindow::completionDetail(const crunch::Completion &c) const
{
    switch (c.kind) {
    case crunch::Completion::Kind::Function: {
        const crunch::FunctionDoc *doc = crunch::docOfTyped(c.text, formulaLanguage());
        return doc ? crunch::summaryOf(*doc) : QString();
    }
    case crunch::Completion::Kind::Name: return m_session ? m_session->nameTextOf(c.id) : QString();
    case crunch::Completion::Kind::Table: return tr("A table.");
    }
    return QString();
}

// ---- names

void CrunchWindow::createNameActions()
{
    mk("formulas.names", tr("Names…"), "variable", QKeySequence(Qt::CTRL | Qt::Key_F3), [this] { showNames(); }, false, false);
    mk("formulas.defineName", tr("New Name…"), "tag", QKeySequence(), [this] { defineNameCommand(); }, false, false);
    mk("formulas.nameFromCells", tr("Name From Cells…"), "tags", QKeySequence(), [this] { nameFromCellsCommand(); }, false, false);
    mk("formulas.applyNames", tr("Apply Names…"), "replace-all", QKeySequence(), [this] { applyNamesCommand(); }, false, false);
    mk("formulas.useName", tr("Insert Name"), "text-cursor-input", QKeySequence(), [this] {
        if (QMenu *menu = namesMenu()) {
            menu->exec(QCursor::pos());
            delete menu;
        }
    }, false, false);
    for (const char *id : {"formulas.names", "formulas.defineName", "formulas.nameFromCells", "formulas.applyNames", "formulas.useName"}) m_opsActions << QString::fromLatin1(id);
    updateEditActions();
}

void CrunchWindow::showNames()
{
    if (!m_session || !m_loaded || !commitEdit()) return;
    QString selection;
    const grid::Selection &sel = m_view->selection();
    if (sel.activeRow >= 0 && m_sheet >= 0 && m_sheet < m_loaded->book->info().sheets.size())
        selection = absoluteRef(m_loaded->book->info().sheets[m_sheet].name, cellsOf(sel.range));
    NamesDialog dialog(m_session.get(), m_sheet, selection, this);
    dialog.exec();
}

bool CrunchWindow::defineNameCommand()
{
    if (!m_session || !m_loaded || !editingAllowed() || !commitEdit()) return false;
    const grid::Selection &sel = m_view->selection();
    crunch::EditSession::NameDraft draft;
    if (sel.activeRow >= 0)
        draft.text = QLatin1Char('=') + absoluteRef(m_loaded->book->info().sheets[m_sheet].name, cellsOf(sel.range));
    if (m_nameAsker) {
        if (!m_nameAsker(&draft)) return false;
    } else {
        QStringList sheets;
        for (const jp::office::sheet::SheetEntry &e : m_loaded->book->info().sheets) sheets << (e.deleted || e.kind != jp::office::sheet::SheetKind::Worksheet ? QString() : e.name);
        NameEditDialog dialog(m_session.get(), -1, draft, sheets, this);
        if (dialog.exec() != QDialog::Accepted) return false;
        draft = dialog.draft();
    }
    const crunch::EditSession::Outcome o = m_session->defineName(draft);
    if (!o.ok) {
        notice(tr("New Name"), o.problem);
        return false;
    }
    return true;
}

bool CrunchWindow::nameFromCellsCommand()
{
    if (!m_session || !m_loaded || !editingAllowed() || !commitEdit()) return false;
    const grid::Selection &sel = m_view->selection();
    if (sel.isOneCell()) {
        notice(tr("Name From Cells"), tr("Select the labels and the cells they name first: for example a row of headings with the numbers under them."));
        return false;
    }
    int edges = sel.range.row2 > sel.range.row1 ? crunch::TopEdge : crunch::LeftEdge;
    if (m_edgesAsker) {
        if (!m_edgesAsker(&edges)) return false;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Name From Cells"));
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(new QLabel(tr("Where are the labels?")));
        QCheckBox *boxes[4];
        const struct {
            int edge;
            QString text;
        } kinds[] = {{crunch::TopEdge, tr("In the top row")}, {crunch::LeftEdge, tr("In the left column")}, {crunch::BottomEdge, tr("In the bottom row")}, {crunch::RightEdge, tr("In the right column")}};
        for (int i = 0; i < 4; ++i) {
            boxes[i] = new QCheckBox(kinds[i].text);
            boxes[i]->setChecked(edges & kinds[i].edge);
            layout->addWidget(boxes[i]);
        }
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return false;
        edges = 0;
        for (int i = 0; i < 4; ++i)
            if (boxes[i]->isChecked()) edges |= kinds[i].edge;
    }
    if (edges == 0) return false;
    int made = 0, skipped = 0;
    const crunch::EditSession::Outcome o = m_session->defineNamesFromLabels(m_sheet, cellsOf(sel.range), edges, &made, &skipped);
    if (!o.ok) {
        notice(tr("Name From Cells"), o.problem);
        return false;
    }
    if (made == 0) {
        notice(tr("Name From Cells"), tr("No name was made: the labels are empty, repeat each other, or are names the workbook has already."));
        return false;
    }
    if (skipped > 0) setStatus(tr("%n name(s) made. %1 left out: empty, repeated, or already there.", nullptr, made).arg(skipped));
    else setStatus(tr("%n name(s) made.", nullptr, made));
    return true;
}

// Apply Names: in the formulas of the selected cells (of the sheet, when one cell is selected), the references to exactly the cells of a chosen name are written as the name.
bool CrunchWindow::applyNamesCommand()
{
    if (!m_session || !m_loaded || !editingAllowed() || !commitEdit()) return false;
    const std::vector<jp::office::sheet::NameTarget> targets = m_session->nameTargets();
    if (targets.empty()) {
        if (!m_applyNamesAsker) {
            QDialog none(this);
            none.setWindowTitle(tr("Apply Names"));
            auto *layout = new QVBoxLayout(&none);
            auto *text = plainLabel(new QLabel(tr("There is no name for a block of cells yet. Make one with New Name first.")));
            text->setWordWrap(true);
            layout->addWidget(text);
            auto *buttons = new jp::ButtonBox(QDialogButtonBox::Close);
            layout->addWidget(buttons);
            connect(buttons, &QDialogButtonBox::rejected, &none, &QDialog::reject);
            none.exec();
        }
        return false;
    }
    QStringList all;
    for (const auto &t : targets) all << t.name;
    QStringList chosen;
    if (m_applyNamesAsker) {
        if (!m_applyNamesAsker(all, &chosen)) return false;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Apply Names"));
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(new QLabel(tr("Choose the names to put in place of the cells they stand for")));
        auto *list = new QListWidget;
        list->setSelectionMode(QAbstractItemView::ExtendedSelection);
        for (const QString &n : all) list->addItem(n);
        list->selectAll();
        layout->addWidget(list);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return false;
        for (QListWidgetItem *it : list->selectedItems()) chosen << it->text();
    }
    std::vector<jp::office::sheet::NameTarget> use;
    for (const auto &t : targets)
        if (chosen.contains(t.name, Qt::CaseInsensitive)) use.push_back(t);
    if (use.empty()) return false;
    const grid::Selection &sel = m_view->selection();
    jp::office::sheet::CellRange block = cellsOf(sel.range);
    const jp::office::sheet::Calculation *calc = m_session->calculation();
    std::vector<crunch::EditSession::CellSpot> spots;
    auto collect = [&](quint32 r1, quint32 c1, quint32 r2, quint32 c2) {
        calc->sheet(m_sheet).cells.forEachInRange(r1, c1, r2, c2, [&](quint32 row, quint32 col, const jp::office::sheet::Cell &c) {
            if (c.hasFormula()) spots.push_back({m_sheet, row, quint32(col)});
            return spots.size() <= 200000;
        });
    };
    if (sel.isOneCell()) collect(0, 0, jp::office::sheet::kMaxRows - 1, jp::office::sheet::kMaxColumns - 1);
    else collect(block.row1, block.col1, block.row2, block.col2);
    crunch::EditSession::ReplaceResult result;
    const crunch::EditSession::Outcome o = m_session->applyNamesInCells(spots, use, &result);
    if (!o.ok) {
        notice(tr("Apply Names"), o.problem);
        return false;
    }
    if (result.occurrences == 0) {
        setStatus(tr("No formula reads exactly the cells of those names."));
        return false;
    }
    setStatus(tr("%n reference(s) written as names.", nullptr, result.occurrences));
    return true;
}

// The names to choose from (those of the workbook, and of the sheet in view), most of them left to the list; the caller owns the menu.
QMenu *CrunchWindow::namesMenu()
{
    if (!m_session || !m_loaded) return nullptr;
    auto *menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("namesMenu"));
    // (the list is sorted once, and again only when a name changes or another sheet is in view)
    if (m_menuGeneration != m_session->names().generation() || m_menuSheet != m_sheet) {
        m_menuNames.clear();
        for (int id = 0; id < m_session->names().slots(); ++id) {
            if (!m_session->nameListed(id)) continue;
            const crunch::NameEntry &e = m_session->names().at(id);
            if (e.hidden || (e.scope >= 0 && e.scope != m_sheet)) continue;
            m_menuNames.push_back(id);
        }
        std::sort(m_menuNames.begin(), m_menuNames.end(), [this](int a, int b) { return m_session->names().at(a).name.compare(m_session->names().at(b).name, Qt::CaseInsensitive) < 0; });
        m_menuGeneration = m_session->names().generation();
        m_menuSheet = m_sheet;
        ++m_menuBuilds;
    }
    const std::vector<int> &ids = m_menuNames;
    constexpr size_t kShown = 40;
    for (size_t i = 0; i < ids.size() && i < kShown; ++i) {
        const QString name = m_session->names().at(ids[i]).name;
        QAction *a = menu->addAction(name);
        a->setToolTip(plainToolTip(m_session->nameTextOf(ids[i])));
        connect(a, &QAction::triggered, this, [this, name] { insertName(name); });
    }
    if (ids.empty()) menu->addAction(tr("There are no names yet."))->setEnabled(false);
    menu->addSeparator();
    connect(menu->addAction(tr("More…")), &QAction::triggered, this, [this] { showNames(); });
    return menu;
}

// A name in the formula being typed, at the cursor (or the formula begun with it).
bool CrunchWindow::insertName(const QString &name)
{
    if (!m_session || !m_loaded || name.isEmpty()) return false;
    return insertTextInFormula(name, false);
}

bool CrunchWindow::insertTextInFormula(const QString &text, bool asFunction)
{
    Q_UNUSED(asFunction);
    if (m_edit.active) {
        QLineEdit *line = m_formulaBar->hasFocus() ? m_formulaBar : m_cellEditor;
        const QString now = line->text();
        if (now.isEmpty()) {
            line->setText(QLatin1Char('=') + text);
            Q_EMIT line->textEdited(line->text());   // (the other line shows it too)
        } else if (now.startsWith(QLatin1Char('='))) {
            line->insert(text);
            Q_EMIT line->textEdited(line->text());   // (the other line shows it too)
        } else {
            return false;   // (text is being typed: not a formula)
        }
        line->setFocus(Qt::OtherFocusReason);
        return true;
    }
    if (!editingAllowed()) return false;
    beginEdit(QLatin1Char('=') + text, CellEditor::Mode::Editing, false);
    return m_edit.active;
}

} // namespace jp
