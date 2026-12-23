// Find and Replace: the text a cell shows, and Replace as one step. See EditSession::replaceInCells; the search itself is FindRun.
#include "sheetedit/editsession.h"

#include "calc/numfmt.h"
#include "sheetedit/formatfind.h"
#include "grid/text.h"
#include "sheet/cellref.h"
#include "sheet/namerefs.h"

#include <set>

namespace jp::crunch {

using namespace jp::office::sheet;
using jp::calc::Value;

QString EditSession::shownText(int sheet, quint32 row, quint32 col, bool neutral) const
{
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount()) return {};
    const std::optional<Cell> c = m_book->calc->sheet(sheet).cells.find(row, col);
    if (!c) return {};
    const Value v = valueAt(sheet, row, col);
    switch (v.kind()) {
    case Value::Kind::Empty: return {};
    case Value::Kind::Text: return v.text();
    case Value::Kind::Bool: return v.boolean() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    case Value::Kind::Error: return jp::calc::errorKindText(v.errorKind());
    case Value::Kind::Array: return {};
    case Value::Kind::Number: break;
    }
    const jp::calc::NumberFormat &format = formatOfStyle(c->style);
    if (!m_symbolsReady) {
        m_symbols = jp::calc::NumberSymbols::of(m_locale);
        m_symbolsReady = true;
    }
    const jp::calc::NumberSymbols plain;
    const jp::calc::Formatted f = format.format(v.number(), m_book->book->info().dateSystem, 0, neutral ? &plain : &m_symbols);
    return f.failed ? jp::calc::numberToText(v.number()) : f.text;
}

QString EditSession::displayText(int sheet, quint32 row, quint32 col) const { return shownText(sheet, row, col, false); }

QString EditSession::firstUsableText(const std::function<bool(const QString &)> &usable) const
{
    if (!m_book || !m_book->calc || !m_book->book) return {};
    const WorkbookInfo &info = m_book->book->info();
    for (const int i : info.order) {
        if (i < 0 || i >= info.sheets.size() || info.sheets[i].deleted || info.sheets[i].state != SheetState::Visible) continue;
        if (info.sheets[i].kind != SheetKind::Worksheet || i >= m_book->calc->sheetCount()) return {};
        for (quint32 row = 0; row < kMostNameRows; ++row)
            for (quint32 col = 0; col < kMostNameColumns; ++col) {
                if (!m_book->calc->sheet(i).cells.find(row, col)) continue;
                const Value v = valueAt(i, row, col);
                if (v.kind() == Value::Kind::Empty || v.kind() == Value::Kind::Error || v.kind() == Value::Kind::Array) continue;
                const QString text = displayText(i, row, col);
                if (!text.trimmed().isEmpty() && usable(text)) return text;
            }
        return {};
    }
    return {};
}

QString EditSession::neutralText(int sheet, quint32 row, quint32 col) const { return shownText(sheet, row, col, true); }

QString EditSession::searchText(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount()) return {};
    const Sheet &s = m_book->calc->sheet(sheet);
    const std::optional<Cell> c = s.cells.find(row, col);
    if (!c) return {};
    if (c->hasFormula() && !(c->flags & (ArrayMember))) {
        const Calculation::CellContent content = m_book->calc->content(sheet, row, col, false);
        if (content.isFormula && formulaHidden(sheet, content.style)) return {};   // (a formula the format hides is not looked in)
        return content.isFormula ? QLatin1Char('=') + formulaToLocale(jp::grid::displayFormula(content.formula), formulaLocale()) : QString();
    }
    switch (c->type) {
    case CellType::Empty: return {};
    case CellType::SharedString: return m_book->book->sharedStrings().at(c->textIndex());
    case CellType::InlineString:
    case CellType::FormulaString: return s.texts.value(c->textIndex());
    default: break;
    }
    const Calculation::CellContent content = m_book->calc->content(sheet, row, col, false);
    const QString code = m_book->book->styles().formatCode(content.style, m_locale);
    return editTextOfValue(content.value, code, entryOptions(sheet, code == QLatin1String("@")));
}

struct EditSession::ReplacePlan {
    std::vector<CellSpot> cells;
    TextPattern pattern;
    QString with;
    std::unique_ptr<TextMatcher> matcher;
    QString stepText;                // what Undo calls the step (empty: Replacing)
    std::vector<NameTarget> names;   // Apply Names: the names to put in (no pattern then)
    size_t next = 0;
    Step step;
    int occurrences = 0;
    std::set<int> checked;
    QString problem;            // a cell cannot be changed: why (nothing is changed then)
    bool done = false;
    qint64 changesAtPlan = 0;
    int undoIndexAtPlan = 0;
    std::shared_ptr<SlicedPush> push;   // the step being put in a slice at a time
    size_t changed = 0;                  // the cells it changes
};

std::shared_ptr<EditSession::ReplacePlan> EditSession::planReplace(const std::vector<CellSpot> &cells, const TextPattern &pattern, const QString &with, QString *why)
{
    auto refuse = [&](const QString &problem) {
        if (why) *why = problem;
        return std::shared_ptr<ReplacePlan>();
    };
    QString reason;
    if (!canEdit(&reason)) return refuse(reason);
    auto plan = std::make_shared<ReplacePlan>();
    plan->matcher = std::make_unique<TextMatcher>(pattern);
    if (!plan->matcher->valid()) return refuse(tr("Type the text to look for."));
    if (qint64(cells.size()) > kMaxCellsPerEdit)
        return refuse(tr("That is more cells than JeffCrunch changes at once (%1). Narrow the search, and replace again.").arg(QLocale().toString(kMaxCellsPerEdit)));
    plan->cells = cells;
    plan->pattern = pattern;
    plan->with = with;
    plan->changesAtPlan = m_loader->changesMade();
    plan->undoIndexAtPlan = m_undo.index();
    return plan;
}

bool EditSession::prepareReplace(ReplacePlan &plan, qint64 budget)
{
    if (plan.done) return true;
    const Calculation *calc = m_book->calc.get();
    qint64 spent = 0;
    for (; plan.next < plan.cells.size(); ++plan.next) {
        if (budget > 0 && spent >= budget) return false;
        ++spent;
        const CellSpot &spot = plan.cells[plan.next];
        QString why;
        if (plan.checked.insert(spot.sheet).second && !canEditSheet(spot.sheet, &why)) {
            plan.problem = why;
            break;
        }
        const QString where = cellName(spot.row, spot.col);
        const std::optional<Cell> cell = calc->sheet(spot.sheet).cells.find(spot.row, spot.col);
        if (!cell) continue;
        // (the text a cell is typed as: a text constant is what it holds, anything else as the formula bar shows it)
        const bool plainText = !cell->hasFormula() && (cell->type == CellType::SharedString || cell->type == CellType::InlineString || cell->type == CellType::FormulaString);
        if (plan.matcher == nullptr && !cell->hasFormula()) continue;
        const QString text = plainText ? searchText(spot.sheet, spot.row, spot.col) : editText(spot.sheet, spot.row, spot.col);
        int n = 0;
        QString now;
        if (plan.matcher) {
            now = plan.matcher->replaced(text, plan.with, &n);
        } else {
            const QString sheetName = spot.sheet < m_book->book->info().sheets.size() ? m_book->book->info().sheets[spot.sheet].name : QString();
            now = applyNamesInFormula(text, sheetName, plan.names, &n);
        }
        if (n == 0) continue;
        // (a text constant stays a text where the new text begins with a mark that would make it a formula or an apostrophe-led text when typed)
        if (plainText && (now.startsWith(QLatin1Char('=')) || now.startsWith(QLatin1Char('\''))) ) now.prepend(QLatin1Char('\''));
        const Calculation::CellContent before = calc->content(spot.sheet, spot.row, spot.col, false);
        if (!before.exists) continue;
        if (!before.editable) {
            plan.problem = tr("%1 is part of an array or a data table, so it can't be changed one cell at a time. Nothing was replaced.").arg(where);
            break;
        }
        if (isLocked(spot.sheet, before.style, spot.row, spot.col)) {
            plan.problem = tr("%1 is locked, and its sheet is protected, so it can't be changed. Nothing was replaced.").arg(where);
            break;
        }
        if (m_book->book->tableHeaderAt(spot.sheet, spot.row, spot.col, nullptr) >= 0) {
            plan.problem = tr("%1 is in the first row of a table, which holds the names of its columns. Nothing was replaced.").arg(where);
            break;
        }
        CellChange ch;
        bool none = false;
        Outcome problem;
        if (!typedChange(spot.sheet, spot.row, spot.col, now, &ch, &none, &problem)) {
            plan.problem = tr("Replacing in %1 would leave \"%2\", which is not something a cell can hold: %3 Nothing was replaced.").arg(where, now.left(60), problem.problem);
            break;
        }
        plan.occurrences += n;
        if (none) continue;
        plan.step.cells.push_back(std::move(ch));
    }
    plan.done = true;
    return true;
}

EditSession::Outcome EditSession::applyReplace(ReplacePlan &plan, ReplaceResult *result, qint64 budget)
{
    Outcome out;
    if (result) *result = ReplaceResult();
    auto refuse = [&](const QString &problem) {
        out.ok = false;
        out.problem = problem;
        return out;
    };
    if (result) {
        result->occurrences = plan.occurrences;
        result->cells = int(plan.push ? plan.changed : plan.step.cells.size());
    }
    if (!plan.push) {
        QString why;
        if (!canEdit(&why)) return refuse(why);
        if (!plan.done) return refuse(tr("The replace could not be finished. Try it again."));
        if (!plan.problem.isEmpty()) return refuse(plan.problem);
        if (m_loader->changesMade() != plan.changesAtPlan || m_undo.index() != plan.undoIndexAtPlan) return refuse(tr("The cells were changed while the replace was being worked out, so it was not made. Replace again."));
    }
    if (!plan.push) {
        plan.changed = plan.step.cells.size();
        if (plan.step.cells.empty()) return out;
        // (a replace can add formulas: the text of a cell made a formula; one that would pass a cap is refused whole, on either path)
        if (budget <= 0) {
            const bool pushed = pushGrowing(out, std::move(plan.step), plan.stepText.isEmpty() ? tr("Replacing") : plan.stepText);
            plan.step = Step();
            if (!pushed && result) result->cells = 0;
            return out;
        }
        if (refuseGrowthOf(plan.step)) {
            plan.step = Step();
            plan.changed = 0;
            if (result) result->cells = 0;
            return refuse(m_growthRefusal);
        }
        plan.push = beginSlicedPush(std::move(plan.step), plan.stepText.isEmpty() ? tr("Replacing") : plan.stepText);
        plan.step = Step();
    }
    if (!continueSlicedPush(*plan.push, budget)) {
        out.pending = true;
        return out;
    }
    return out;
}

std::vector<NameTarget> EditSession::nameTargets() const
{
    std::vector<NameTarget> out;
    for (int id = 0; id < m_nameTable.slots(); ++id) {
        if (!nameListed(id)) continue;
        const NameEntry &e = m_nameTable.at(id);
        if (e.scope >= 0) continue;   // (a name of one sheet is not read on the others)
        QString text = nameTextOf(id).trimmed();
        if (text.startsWith(QLatin1Char('='))) text.remove(0, 1);
        const int bang = int(text.lastIndexOf(QLatin1Char('!')));
        if (bang <= 0) continue;
        QString sheet = text.left(bang);
        if (sheet.startsWith(QLatin1Char('\'')) && sheet.endsWith(QLatin1Char('\'')) && sheet.size() > 1) sheet = sheet.mid(1, sheet.size() - 2).replace(QStringLiteral("''"), QStringLiteral("'"));
        NameTarget t;
        t.name = e.name;
        t.sheet = sheet;
        if (!parseRangeRef(text.mid(bang + 1), &t.cells)) continue;
        out.push_back(t);
        if (out.size() >= 5000) break;
    }
    return out;
}

EditSession::Outcome EditSession::applyNamesInCells(const std::vector<CellSpot> &cells, const std::vector<NameTarget> &names, ReplaceResult *result)
{
    Outcome out;
    if (result) *result = ReplaceResult();
    auto refuse = [&](const QString &problem) {
        out.ok = false;
        out.problem = problem;
        return out;
    };
    QString why;
    if (!canEdit(&why)) return refuse(why);
    if (qint64(cells.size()) > kMaxCellsPerEdit)
        return refuse(tr("That is more cells than JeffCrunch changes at once (%1). Select fewer cells, and try again.").arg(QLocale().toString(kMaxCellsPerEdit)));
    auto plan = std::make_shared<ReplacePlan>();
    plan->cells = cells;
    plan->names = names;
    plan->stepText = tr("Apply Names");
    plan->changesAtPlan = m_loader->changesMade();
    plan->undoIndexAtPlan = m_undo.index();
    prepareReplace(*plan, 0);
    return applyReplace(*plan, result);
}

EditSession::Outcome EditSession::replaceInCells(const std::vector<CellSpot> &cells, const TextPattern &pattern, const QString &with, ReplaceResult *result)
{
    Outcome out;
    if (result) *result = ReplaceResult();
    QString why;
    const std::shared_ptr<ReplacePlan> plan = planReplace(cells, pattern, with, &why);
    if (!plan) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    prepareReplace(*plan, 0);
    return applyReplace(*plan, result);
}

} // namespace jp::crunch

namespace jp::crunch {

bool EditSession::cellFormatMatches(int sheet, quint32 row, quint32 col, const FormatChange &want) const
{
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount()) return false;
    return formatMatches(m_book->book->styles(), m_book->calc->content(sheet, row, col, false).style, want);
}

} // namespace jp::crunch
