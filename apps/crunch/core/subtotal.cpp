#include "core/subtotal.h"

#include "calc/value.h"
#include "core/formulaspot.h"
#include "sheetedit/outline.h"
#include "sheet/cellref.h"
#include "sheet/pagesetup.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QUndoStack>

#include <algorithm>
#include <optional>

namespace jp::crunch {

using namespace jp::office::sheet;
using jp::calc::Value;

namespace {

constexpr int kMaxSubtotalRuns = 2000;

EditSession::Outcome refuse(const QString &why)
{
    EditSession::Outcome out;
    out.ok = false;
    out.problem = why;
    return out;
}

QString keyOf(const EditSession &s, int sheet, quint32 row, quint32 col)
{
    const Value v = s.valueAt(sheet, row, col);
    if (v.isEmpty()) return QString();
    if (v.isText()) return v.text().toCaseFolded();
    if (v.isNumber()) return jp::calc::numberToText(v.number());
    return s.editText(sheet, row, col).toCaseFolded();
}

QString labelOf(const EditSession &s, int sheet, quint32 row, quint32 col)
{
    const Value v = s.valueAt(sheet, row, col);
    if (v.isText()) return v.text();
    if (v.isNumber()) return jp::calc::numberToText(v.number());
    return s.editText(sheet, row, col);
}

// A row of the list that is a subtotal: text and SUBTOTAL formulas only, with a formula at least.
bool isSubtotalRow(const EditSession &s, int sheet, quint32 row, const CellRange &region)
{
    bool formula = false;
    for (quint32 col = region.col1; col <= region.col2; ++col) {
        const Value v = s.valueAt(sheet, row, col);
        const QString held = s.editText(sheet, row, col);
        if (held.startsWith(QLatin1String("=SUBTOTAL("), Qt::CaseInsensitive)) {
            formula = true;
            continue;
        }
        if (v.isEmpty() || (v.isText() && !held.startsWith(QLatin1Char('=')))) continue;
        return false;
    }
    return formula;
}

// Where a subtotal row has its totals: 1 below the rows it sums up, 2 above them, 0 when its formulas say neither.
int subtotalSide(const EditSession &s, int sheet, quint32 row, const CellRange &region)
{
    static const QRegularExpression sums(QStringLiteral("^=SUBTOTAL\\(\\s*\\d+\\s*[,;]\\s*\\$?[A-Za-z]{1,3}\\$?(\\d+):\\$?[A-Za-z]{1,3}\\$?(\\d+)\\s*\\)"), QRegularExpression::CaseInsensitiveOption);
    const quint32 own = row + 1;
    for (quint32 col = region.col1; col <= region.col2; ++col) {
        const QRegularExpressionMatch m = sums.match(s.editText(sheet, row, col));
        if (!m.hasMatch()) continue;
        const quint32 first = m.captured(1).toUInt(), last = m.captured(2).toUInt();
        if (last < own) return 1;
        if (first > own) return 2;
    }
    return 0;
}

// A step that changes nothing, and is not kept: pushed after a step was undone, it takes what could be redone off the stack.
class Forget : public QUndoCommand {
public:
    Forget() { setObsolete(true); }
};

} // namespace

const std::vector<SubtotalFunction> &subtotalFunctions()
{
    static const std::vector<SubtotalFunction> all = {
        {9, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Sum")},
        {3, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Count")},
        {1, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Average")},
        {4, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Max")},
        {5, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Min")},
        {6, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Product")},
        {2, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Count Numbers")},
        {7, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "StdDev")},
        {8, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "StdDevp")},
        {10, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Var")},
        {11, QT_TRANSLATE_NOOP("jp::crunch::Subtotal", "Varp")},
    };
    return all;
}

EditSession::Outcome removeSubtotals(EditSession &session, int sheet, CellRange region, int *removed, const std::function<void()> &beforeEnd, bool restoreDirection)
{
    if (removed) *removed = 0;
    if (!region.valid) return refuse(QCoreApplication::translate("jp::crunch::Subtotal", "Select a cell in the list first."));
    QString why;
    if (!session.canEdit(&why) || !session.canEditSheet(sheet, &why)) return refuse(why);
    std::vector<quint32> rows;
    for (quint32 row = region.row1 + 1; row <= region.row2; ++row)
        if (isSubtotalRow(session, sheet, row, region)) rows.push_back(row);
    if (rows.empty()) return EditSession::Outcome();
    QUndoStack *stack = session.undoStack();
    stack->beginMacro(QCoreApplication::translate("jp::crunch::Subtotal", "Remove All Subtotals"));
    EditSession::Outcome out;
    {
        // the page breaks right after the subtotal rows go with them
        PageSetup setup = session.pages().sheet(sheet);
        const auto before = setup.rowBreaks.size();
        setup.rowBreaks.erase(std::remove_if(setup.rowBreaks.begin(), setup.rowBreaks.end(),
                                             [&](const PageBreak &b) { return b.bySubtotal && b.before > 0 && (std::binary_search(rows.begin(), rows.end(), b.before - 1) || std::binary_search(rows.begin(), rows.end(), b.before)); }),
                              setup.rowBreaks.end());
        if (setup.rowBreaks.size() != before) out = session.setPageSetup(sheet, setup, QCoreApplication::translate("jp::crunch::Subtotal", "Remove All Subtotals"));
    }
    // (from the bottom up, a run of rows at a time, so that the rows still to go keep their places)
    for (size_t i = rows.size(); i > 0 && out.ok;) {
        size_t first = i - 1;
        while (first > 0 && rows[first - 1] + 1 == rows[first]) --first;
        out = session.deleteRows(sheet, rows[first], quint32(i - first));
        i = first;
    }
    if (out.ok) {
        // the rows left lose the level the subtotals gave them
        const quint32 last = region.row2 - quint32(rows.size());
        std::vector<OutlineChange> changes;
        const Outline outline = session.outlineOf(sheet, false);
        for (quint32 row = region.row1 + 1; row <= last; ++row)
            if (outline.levelOf(row) > 0) changes.push_back({row, 0, 0, 0});
        if (!changes.empty()) out = session.changeOutline(sheet, false, changes, QCoreApplication::translate("jp::crunch::Subtotal", "Remove All Subtotals"));
    }
    if (out.ok && restoreDirection) {
        const std::optional<bool> was = session.subtotalDirectionBefore(sheet);
        if (was) out = session.setOutlineDirection(sheet, *was, session.sheetFormat(sheet).summaryRight, QCoreApplication::translate("jp::crunch::Subtotal", "Remove All Subtotals"), true);
    }
    if (beforeEnd) beforeEnd();
    stack->endMacro();
    if (!out.ok) {
        stack->undo();
        return out;
    }
    if (removed) *removed = int(rows.size());
    return EditSession::Outcome();
}

bool hasOwnRowGroups(const EditSession &session, int sheet, CellRange region)
{
    if (!region.valid) return false;
    for (const Outline::Group &g : session.outlineOf(sheet, false).groups(0, 0xFFFFFFFFu))
        if (g.summary < 0 || !isSubtotalRow(session, sheet, quint32(g.summary), region)) return true;
    return false;
}

EditSession::Outcome applySubtotals(EditSession &session, int sheet, CellRange region, const SubtotalSpec &spec, int *groups, const std::function<void()> &beforeEnd)
{
    if (groups) *groups = 0;
    if (!region.valid || region.row2 <= region.row1) return refuse(QCoreApplication::translate("jp::crunch::Subtotal", "Select a cell in a list that has a header row and rows of data."));
    if (spec.column < region.col1 || spec.column > region.col2) return refuse(QCoreApplication::translate("jp::crunch::Subtotal", "Choose a column of the list to add subtotals at."));
    if (spec.columns.empty()) return refuse(QCoreApplication::translate("jp::crunch::Subtotal", "Choose at least one column to add subtotals to."));
    QString why;
    if (!session.canEdit(&why) || !session.canEditSheet(sheet, &why)) return refuse(why);
    bool known = false;
    for (const SubtotalFunction &f : subtotalFunctions()) known = known || f.code == spec.function;
    if (!known) return refuse(QCoreApplication::translate("jp::crunch::Subtotal", "Choose a function to use."));
    if (!spec.replace) {
        // (subtotals the list has already, with their totals on the other side, would be sums over each other's rows)
        int sides = 0;
        for (quint32 row = region.row1 + 1; row <= region.row2; ++row)
            if (isSubtotalRow(session, sheet, row, region)) sides |= subtotalSide(session, sheet, row, region);
        if (sides & (spec.summaryBelow ? 2 : 1))
            return refuse(spec.summaryBelow ? QCoreApplication::translate("jp::crunch::Subtotal", "These subtotals have their totals above the data. Turn on Replace current subtotals, or keep the same place for the totals.")
                                            : QCoreApplication::translate("jp::crunch::Subtotal", "These subtotals have their totals below the data. Turn on Replace current subtotals, or keep the same place for the totals."));
    }
    QUndoStack *stack = session.undoStack();
    const int stackBefore = stack->index();
    stack->beginMacro(QCoreApplication::translate("jp::crunch::Subtotal", "Subtotal"));
    EditSession::Outcome out;
    if (spec.replace) {
        int removed = 0;
        out = removeSubtotals(session, sheet, region, &removed, beforeEnd);
        region.row2 -= quint32(removed);
    }
    // the runs of equal entries
    struct Run {
        quint32 first, last;
    };
    std::vector<Run> runs;
    if (out.ok) {
        for (quint32 row = region.row1 + 1; row <= region.row2; ++row) {
            if (!runs.empty() && keyOf(session, sheet, row, spec.column) == keyOf(session, sheet, runs.back().last, spec.column)) runs.back().last = row;
            else runs.push_back({row, row});
            if (runs.size() > size_t(kMaxSubtotalRuns)) {
                out = refuse(QCoreApplication::translate("jp::crunch::Subtotal", "The list has too many runs of equal entries to total at once. Sort it so that fewer entries change, or total part of it."));
                break;
            }
        }
    }
    // the rows go in from the bottom up (the grand total first), so that the runs above keep their places
    const quint32 lastData = region.row2;
    const bool below = spec.summaryBelow;
    // (the outline says where its summary lines are before the groups are made)
    if (out.ok) {
        const SheetFormat now = session.sheetFormat(sheet);
        const std::optional<bool> was = session.subtotalDirectionBefore(sheet);
        out = session.setOutlineDirection(sheet, below, now.summaryRight, QCoreApplication::translate("jp::crunch::Subtotal", "Subtotal"), true);
        // (what Remove All puts back: the places before the first Subtotal that changed them)
        if (out.ok && (was || now.summaryBelow != below)) session.noteSubtotalDirection(sheet, was ? *was : now.summaryBelow, below);
    }
    if (out.ok && below) out = session.insertRows(sheet, lastData + 1, 1);
    for (size_t i = runs.size(); i > 0 && out.ok; --i) out = session.insertRows(sheet, below ? runs[i - 1].last + 1 : runs[i - 1].first, 1);
    if (out.ok && !below) out = session.insertRows(sheet, region.row1 + 1, 1);   // (the grand total, last, above the first run's total)
    const QChar separator = argumentSeparator(session.locale());
    auto formula = [&](quint32 col, quint32 first, quint32 last) {
        return QStringLiteral("=SUBTOTAL(%1%2%3%4:%5%6)").arg(spec.function).arg(separator, columnName(col)).arg(first + 1).arg(columnName(col)).arg(last + 1);
    };
    // (the rows are now where the runs were, each moved down by the subtotal rows above it, and by the grand total if that is above)
    // `at` is a run's subtotal row, `first` and `last` its rows of data
    auto place = [&](size_t i, quint32 *first, quint32 *last, quint32 *at) {
        const quint32 shift = below ? quint32(i) : quint32(i) + 1;
        *first = runs[i].first + shift + (below ? 0 : 1);
        *last = runs[i].last + shift + (below ? 0 : 1);
        *at = below ? *last + 1 : *first - 1;
    };
    for (size_t i = 0; i < runs.size() && out.ok; ++i) {
        quint32 first = 0, last = 0, at = 0;
        place(i, &first, &last, &at);
        const QString label = labelOf(session, sheet, first, spec.column);
        out = session.type(sheet, at, spec.column, QCoreApplication::translate("jp::crunch::Subtotal", "%1 Total").arg(label), false);
        for (size_t c = 0; c < spec.columns.size() && out.ok; ++c)
            if (spec.columns[c] != spec.column) out = session.type(sheet, at, spec.columns[c], formula(spec.columns[c], first, last), false);
    }
    if (out.ok) {
        // (the grand total's rows of data run past the subtotal rows, which SUBTOTAL leaves out, and never include the grand total's own row)
        const quint32 at = below ? lastData + quint32(runs.size()) + 1 : region.row1 + 1;
        const quint32 first = below ? region.row1 + 1 : at + 1, last = below ? at - 1 : lastData + quint32(runs.size()) + 1;
        out = session.type(sheet, at, spec.column, QCoreApplication::translate("jp::crunch::Subtotal", "Grand Total"), false);
        for (size_t c = 0; c < spec.columns.size() && out.ok; ++c)
            if (spec.columns[c] != spec.column) out = session.type(sheet, at, spec.columns[c], formula(spec.columns[c], first, last), false);
    }
    // each run is a group of the outline, its subtotal row the summary line
    for (size_t i = 0; i < runs.size() && out.ok; ++i) {
        quint32 first = 0, last = 0, at = 0;
        place(i, &first, &last, &at);
        const Outline outline = session.outlineOf(sheet, false);
        const auto changes = outline.group(first, last);
        if (!changes.empty()) out = session.changeOutline(sheet, false, changes, QCoreApplication::translate("jp::crunch::Subtotal", "Subtotal"));
    }
    QString stylesNote;
    if (out.ok && !runs.empty() && session.sheetFormat(sheet).applyStyles) {
        // (the sheet gives an outline's summary lines their level styles: the subtotal rows are those lines)
        CellRange area = region;
        area.row2 = lastData + quint32(runs.size()) + 1;
        const EditSession::Outcome styled = session.applyOutlineStyles(sheet, area, QCoreApplication::translate("jp::crunch::Subtotal", "Subtotal"), nullptr, true);
        stylesNote = styled.ok ? styled.note : styled.problem;   // (the subtotals stay whatever becomes of the styles)
    }
    if (out.ok && spec.pageBreaks && !runs.empty()) {
        PageSetup setup = session.pages().sheet(sheet);
        for (size_t i = 0; i < runs.size(); ++i) {
            if (!below && i == 0) continue;   // (above, the break comes before a run's subtotal row, and the first run follows the grand total)
            quint32 first = 0, last = 0, summary = 0;
            place(i, &first, &last, &summary);
            const quint32 at = below ? summary + 1 : summary;   // (the row after the run's subtotal row, or the subtotal row itself)
            bool have = false;
            for (const PageBreak &b : setup.rowBreaks) have = have || b.before == at;   // (a break that is there is the person's, and stays theirs)
            if (have || setup.rowBreaks.size() >= kMaxPageBreaks) continue;
            PageBreak b;
            b.before = at;
            b.max = 16383;
            b.bySubtotal = true;
            setup.rowBreaks.append(b);
        }
        std::sort(setup.rowBreaks.begin(), setup.rowBreaks.end(), [](const PageBreak &x, const PageBreak &y) { return x.before < y.before; });
        out = session.setPageSetup(sheet, setup, QCoreApplication::translate("jp::crunch::Subtotal", "Subtotal"));
    }
    if (beforeEnd) beforeEnd();
    stack->endMacro();
    if (!out.ok) {
        // (a subtotal that is refused leaves nothing to undo or redo)
        if (stack->index() > stackBefore) stack->undo();
        stack->push(new Forget);
        return out;
    }
    if (groups) *groups = int(runs.size());
    EditSession::Outcome done;
    done.note = stylesNote;
    return done;
}

} // namespace jp::crunch
