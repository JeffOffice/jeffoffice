// Copy, paste, and cut and paste: the cells of a range as the clipboard holds them, and the one step a paste is. See EditSession::paste.
#include "sheetedit/editcomments.h"
#include "sheetedit/editsession.h"
#include "sheetedit/formatfind.h"

#include "sheet/cellref.h"
#include "sheet/entry.h"
#include "sheet/links.h"
#include "sheet/links.h"
#include "sheet/refshift.h"
#include "sheet/validationfit.h"
#include "sheetedit/validationedit.h"

#include <QCoreApplication>
#include <QLocale>

#include <algorithm>
#include <functional>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <unordered_set>

namespace jp::crunch {

using namespace jp::office;
using namespace jp::office::sheet;
using jp::calc::Value;

namespace {

quint64 placeKey(quint32 row, quint32 col) { return (quint64(row) << 32) | col; }

bool sameMeaning(const Calculation::CellContent &a, const Calculation::CellContent &b)
{
    return a.exists == b.exists && a.isFormula == b.isFormula && a.formula == b.formula && a.value == b.value && a.style == b.style;
}

// The result of an operation made with a number on a number; an error for a division by nothing.
Value operate(EditSession::PasteOptions::Operation op, double destination, double given)
{
    using Op = EditSession::PasteOptions::Operation;
    switch (op) {
    case Op::Add: return Value::number(destination + given);
    case Op::Subtract: return Value::number(destination - given);
    case Op::Multiply: return Value::number(destination * given);
    case Op::Divide: return given == 0 ? Value::error(jp::calc::ErrorKind::Div0) : Value::number(destination / given);
    case Op::None: break;
    }
    return Value::number(destination);
}

const char *operatorOf(EditSession::PasteOptions::Operation op)
{
    using Op = EditSession::PasteOptions::Operation;
    switch (op) {
    case Op::Add: return "+";
    case Op::Subtract: return "-";
    case Op::Multiply: return "*";
    case Op::Divide: return "/";
    case Op::None: break;
    }
    return "+";
}

// The rules for what may be entered that cover the block, as places in it (the rows a hidden row leaves out split a place).
void clipRulesOf(const QVector<Validation> &validations, const CellRange &range, quint32 lastRow, quint32 lastCol, const std::function<bool(quint32)> &isHidden, const std::function<quint32(quint32)> &placeOf,
                 ClipData *out)
{
    ClipData &d = *out;
    {
        qint64 places = 0;
        for (const Validation &v : validations) {
            if (v.ranges.isEmpty() || !v.ranges.front().valid) continue;
            ClipRule cr;
            cr.rule = v;
            cr.rule.ranges.clear();
            cr.anchorRow = v.ranges.front().row1;
            cr.anchorCol = v.ranges.front().col1;
            for (const CellRange &r : v.ranges) {
                const quint32 r1 = std::max(r.row1, range.row1), r2 = std::min(r.row2, lastRow), c1 = std::max(r.col1, range.col1), c2 = std::min(r.col2, lastCol);
                if (!r.valid || r1 > r2 || c1 > c2) continue;
                quint32 row = r1;
                while (row <= r2) {
                    while (row <= r2 && isHidden(row)) ++row;
                    if (row > r2) break;
                    const quint32 first = row;
                    while (row + 1 <= r2 && !isHidden(row + 1)) ++row;   // (the run of rows that show)
                    CellRange p;
                    p.valid = true;
                    p.row1 = placeOf(first);
                    p.row2 = placeOf(row);
                    p.col1 = c1 - range.col1;
                    p.col2 = c2 - range.col1;
                    ++row;
                    if (++places > kMaxClipRulePlaces) {
                        d.rulesLeftOut = true;
                        break;
                    }
                    addJoinedRange(&cr.rule.ranges, p);   // (the places of rows that were hidden lie next to each other in the block)
                }
                if (d.rulesLeftOut) break;
            }
            if (cr.rule.ranges.isEmpty()) continue;
            if (d.rules.size() >= size_t(kMaxClipRules)) {
                d.rulesLeftOut = true;
                break;
            }
            d.rules.push_back(std::move(cr));
            if (d.rulesLeftOut) break;
        }
    }
}

} // namespace

ClipData EditSession::copyCells(int sheet, const CellRange &range, bool cut) const
{
    ClipData d;
    d.token = m_token;
    d.sheet = sheet;
    d.source = range;
    d.cut = cut;
    if (!m_book || !m_book->calc || !m_book->book || !range.valid || sheet < 0 || sheet >= m_book->calc->sheetCount()) return d;
    const Calculation *calc = m_book->calc.get();
    const std::shared_ptr<void> held = holdForReads();   // (the nodes of the cells are read: the stored result and the held formula that a paste puts back)
    const Sheet &s = calc->sheet(sheet);
    // (the rows and columns of the selection past the last the sheet has cells in hold nothing: a whole column is its used rows)
    const quint32 lastRow = std::min(range.row2, std::max(range.row1, s.extentRows > 0 ? s.extentRows - 1 : 0));
    const quint32 lastCol = std::min(range.col2, std::max(range.col1, s.extentCols > 0 ? s.extentCols - 1 : 0));
    const quint64 rows = quint64(lastRow) - range.row1 + 1, cols = quint64(lastCol) - range.col1 + 1;
    if (rows * cols > quint64(kMaxCellsPerEdit)) return d;
    d.rows = quint32(rows);
    d.cols = quint32(cols);
    // (the rows that are hidden are left out of the copy, as they are of the text of it: the rows that show go together)
    const std::vector<quint32> hidden = hiddenRowsIn(sheet, range.row1, lastRow, true);
    if (!hidden.empty() && hidden.size() < rows) {
        d.rows = quint32(rows - hidden.size());
        for (quint32 row = range.row1; row <= lastRow; ++row)
            if (!std::binary_search(hidden.begin(), hidden.end(), row)) d.rowOffsets.push_back(row - range.row1);
    }
    auto placeOf = [&](quint32 row) { return d.rowOffsets.empty() ? row - range.row1 : quint32(std::lower_bound(d.rowOffsets.begin(), d.rowOffsets.end(), row - range.row1) - d.rowOffsets.begin()); };
    auto isHidden = [&](quint32 row) { return !d.rowOffsets.empty() && std::binary_search(hidden.begin(), hidden.end(), row); };
    const QLocale usual(QLocale::English, QLocale::UnitedStates);
    const Styles &styles = m_book->book->styles();
    std::unordered_map<quint32, qint32> lookOf;   // the look of each format of a cell, by its place in this workbook's formats (once for each)
    auto lookFor = [&](quint32 xf) -> qint32 {
        const auto found = lookOf.find(xf);
        if (found != lookOf.end()) return found->second;
        qint32 at = -1;
        if (d.looks.size() < size_t(kMaxClipLooks)) {
            FormatChange look = fullFormatChange(styles, xf);
            look.namedStyle.reset();   // (the look is carried, not the style it follows: that one is this workbook's)
            look.numberFormat = styles.formatCode(xf, usual);   // (the date a workbook has by number as the code it means for a person in the United States, which any workbook reads the same)
            look.diagonalUp = styles.border(styles.format(xf).border).diagonalUp;
            look.diagonalDown = styles.border(styles.format(xf).border).diagonalDown;
            d.resolvedLooks.push_back(withColorsResolved(styles, look));
            d.looks.push_back(std::move(look));
            at = qint32(d.looks.size() - 1);
        } else {
            d.looksLeftOut = true;
        }
        return lookOf[xf] = at;
    };
    s.cells.forEachInRange(range.row1, range.col1, lastRow, lastCol, [&](quint32 row, quint32 col, const Cell &c) {
        if (isHidden(row)) return true;
        ClipCell cc;
        cc.dRow = placeOf(row);
        cc.dCol = col - range.col1;
        cc.content = calc->content(sheet, row, col);
        if (!cc.content.exists) return true;
        cc.shown = valueAt(sheet, row, col);
        if (!cc.content.editable && !cc.content.isFormula) cc.content.value = cc.shown;   // (a cell of an array holds the result)
        if (!cut && cc.content.arrayRange.valid) {
            // (the first cell of an array is copied as what it is worth, as the rest of the array is: its formula alone in one cell would be a formula of its own, not the array)
            cc.content.isFormula = false;
            cc.content.dynamic = false;
            cc.content.formula.clear();
            cc.content.hasStored = false;
            cc.content.value = cc.shown;
        }
        // a formula the format hides on a protected sheet is not given away by copying: what is copied is what it is worth
        if (cc.content.isFormula && formulaHidden(sheet, cc.content.style)) {
            cc.content.isFormula = false;
            cc.content.formula.clear();
            cc.content.value = cc.shown;
        }
        if (cc.content.style != 0) {
            cc.formatCode = styles.formatCode(cc.content.style, usual);
            cc.look = lookFor(cc.content.style);
        }
        cc.content.arrayRange = CellRange();
        d.cells.push_back(std::move(cc));
        return true;
    });
    if (!d.looks.empty()) d.themeKey = themeKeyOf(styles);
    for (const CellRange &m : s.merges)
        if (m.row1 >= range.row1 && m.row2 <= lastRow && m.col1 >= range.col1 && m.col2 <= lastCol && (d.rowOffsets.empty() || [&] { const auto at = std::lower_bound(hidden.begin(), hidden.end(), m.row1); return at == hidden.end() || *at > m.row2; }())) {
            CellRange r = m;
            r.row1 = placeOf(m.row1);
            r.row2 = r.row1 + (m.row2 - m.row1);
            r.col1 -= range.col1;
            r.col2 -= range.col1;
            d.merges.push_back(r);
        }
    // the conditional formats that cover the block, as places in it (a rule with settings of its own that a copy does not hold, or past the limits, is left out and the paste says so)
    {
        auto shows = [&](ColorSpec &c) {
            if (c.kind == ColorSpec::Kind::Theme || c.kind == ColorSpec::Kind::Indexed) c = ColorSpec::fromRgb(styles.resolve(c, 0));
        };
        qint64 places = 0;
        for (const CondRule &rule : s.conditionalFormats) {
            if (rule.ranges.isEmpty()) continue;
            ClipCond cc;
            cc.rule = rule;
            cc.rule.ranges.clear();
            bool opaque = false;
            for (const CellRange &r : rule.ranges) {
                const quint32 r1 = std::max(r.row1, range.row1), r2 = std::min(r.row2, lastRow), c1 = std::max(r.col1, range.col1), c2 = std::min(r.col2, lastCol);
                if (!r.valid || r1 > r2 || c1 > c2) continue;
                quint32 row = r1;
                while (row <= r2) {
                    while (row <= r2 && isHidden(row)) ++row;
                    if (row > r2) break;
                    const quint32 first = row;
                    while (row + 1 <= r2 && !isHidden(row + 1)) ++row;
                    CellRange p;
                    p.valid = true;
                    p.row1 = placeOf(first);
                    p.row2 = placeOf(row);
                    p.col1 = c1 - range.col1;
                    p.col2 = c2 - range.col1;
                    ++row;
                    if (++places > kMaxClipCondPlaces) {
                        opaque = true;
                        break;
                    }
                    addJoinedRange(&cc.rule.ranges, p);
                }
                if (opaque) break;
            }
            if (opaque) {
                d.condsLeftOut = true;
                break;
            }
            if (cc.rule.ranges.isEmpty()) continue;
            if (!rule.extId.isEmpty() || rule.values.size() > kMaxClipCondValues || rule.colors.size() > kMaxClipCondValues || rule.formula1.size() > kMaxClipCondFormula || rule.formula2.size() > kMaxClipCondFormula
                || d.conds.size() >= size_t(kMaxClipConds)) {
                d.condsLeftOut = true;
                continue;
            }
            cc.anchorRow = rule.ranges.front().row1;
            cc.anchorCol = rule.ranges.front().col1;
            cc.look = condLookOf(rule);
            cc.look.baseEntry = -1;
            shows(cc.look.fontColor);
            shows(cc.look.fill.fg);
            shows(cc.look.fill.bg);
            for (GradientStop &g : cc.look.fill.stops) shows(g.color);
            for (BorderSide *b : {&cc.look.border.left, &cc.look.border.right, &cc.look.border.top, &cc.look.border.bottom, &cc.look.border.diagonal}) shows(b->color);
            for (ColorSpec &k : cc.rule.colors) shows(k);
            for (ColorSpec *k : {&cc.rule.negativeColor, &cc.rule.borderColor, &cc.rule.negativeBorderColor, &cc.rule.axisColor}) shows(*k);
            cc.rule.dxf = -1;
            cc.rule.uid = 0;
            cc.rule.origPriority = cc.rule.replaces = 0;
            d.conds.push_back(std::move(cc));
        }
    }
    for (quint32 r = 0; r < d.rows; ++r)
        for (quint32 c = 0; c < d.cols; ++c) {
            const NoteInfo *n = m_anchors.noteAt(sheet, d.sourceRow(r), range.col1 + c);
            if (n && n->thread && !n->thread->empty() && !n->threadCut && d.threads.size() < size_t(jp::office::sheet::kMaxNotes)) {
                // (a thread of comments is copied whole, to be made again with ids of its own; one with more comments than are read is not copied: the copy would be a part of it)
                ClipThread t;
                t.dRow = r;
                t.dCol = c;
                t.shown = n->shown;
                for (const jp::office::sheet::ThreadComment &c0 : *n->thread) {
                    ClipThreadComment cc;
                    cc.author = c0.author;
                    cc.userId = c0.userId;
                    cc.providerId = c0.providerId;
                    cc.personId = c0.personId;
                    cc.time = c0.time;
                    cc.text = c0.text;
                    cc.done = c0.done;
                    for (size_t k = 0; k < n->thread->size() && !c0.parentId.isEmpty(); ++k)
                        if (n->thread->at(k).id == c0.parentId) {
                            cc.parent = qint32(k);
                            break;
                        }
                    t.comments.push_back(std::move(cc));
                }
                d.threads.push_back(std::move(t));
                continue;
            }
            if (!n || n->threaded || n->text.isEmpty()) continue;
            ClipNote cn;
            cn.dRow = r;
            cn.dCol = c;
            cn.text = n->text;
            cn.author = n->author;
            cn.shown = n->shown;
            d.notes.push_back(std::move(cn));
        }
    // the links on the cells, as places in the block (the rows a copy leaves out are not in it)
    for (const jp::office::sheet::LinkSpec &l : m_anchors.links(sheet)) {
        if (!l.range.valid || l.range.row2 < range.row1 || l.range.row1 > lastRow || l.range.col2 < range.col1 || l.range.col1 > lastCol || d.links.size() >= size_t(jp::office::sheet::kMaxLinks)) continue;
        const quint32 r1 = std::max(l.range.row1, range.row1), r2 = std::min(l.range.row2, lastRow);
        const quint32 top = placeOf(r1), after = r2 + 1 > lastRow ? d.rows : placeOf(r2 + 1);
        if (after <= top) continue;
        ClipLink cl;
        cl.place.valid = true;
        cl.place.row1 = top;
        cl.place.row2 = after - 1;
        cl.place.col1 = std::max(l.range.col1, range.col1) - range.col1;
        cl.place.col2 = std::min(l.range.col2, lastCol) - range.col1;
        cl.target = l.target;
        cl.location = l.location;
        cl.display = l.display;
        cl.tip = l.tip;
        d.links.push_back(std::move(cl));
    }
    // (the rules of cells past the last cell the sheet has, such as an empty column of drop-down lists, travel too: the block of the rules reaches over them, as far as a copy of cells may)
    quint32 ruleLastRow = lastRow, ruleLastCol = lastCol;
    for (const Validation &v : s.validations)
        for (const CellRange &r : v.ranges)
            if (r.valid && r.row1 <= range.row2 && r.row2 >= range.row1 && r.col1 <= range.col2 && r.col2 >= range.col1) {
                ruleLastRow = std::max(ruleLastRow, std::min(r.row2, range.row2));
                ruleLastCol = std::max(ruleLastCol, std::min(r.col2, range.col2));
            }
    if ((ruleLastRow > lastRow || ruleLastCol > lastCol) && (quint64(ruleLastRow) - range.row1 + 1) * (quint64(ruleLastCol) - range.col1 + 1) <= quint64(kMaxClipRuleCells)) {
        const std::vector<quint32> hiddenAll = hiddenRowsIn(sheet, range.row1, ruleLastRow, true);
        const quint64 allRows = quint64(ruleLastRow) - range.row1 + 1;
        const bool hides = !hiddenAll.empty() && hiddenAll.size() < allRows;
        auto isHiddenAll = [&](quint32 row) { return hides && std::binary_search(hiddenAll.begin(), hiddenAll.end(), row); };
        auto placeOfAll = [&](quint32 row) { return hides ? quint32(row - range.row1 - (std::lower_bound(hiddenAll.begin(), hiddenAll.end(), row) - hiddenAll.begin())) : row - range.row1; };
        d.ruleRows = quint32(allRows - (hides ? hiddenAll.size() : 0));
        d.ruleCols = ruleLastCol - range.col1 + 1;
        clipRulesOf(s.validations, range, ruleLastRow, ruleLastCol, isHiddenAll, placeOfAll, &d);
    } else {
        // (a rule that reaches past the cells over more than a copy holds, such as one over a whole column, is cut at the cells: the paste says so)
        if (ruleLastRow > lastRow || ruleLastCol > lastCol) d.rulesLeftOut = true;
        clipRulesOf(s.validations, range, lastRow, lastCol, isHidden, placeOf, &d);
    }
    for (quint32 c = 0; c < d.cols && c < 1000; ++c) {
        const std::vector<ColumnSpan> runs = calc->columnRuns(sheet, range.col1 + c, range.col1 + c);
        d.columnWidths.push_back(!runs.empty() && runs.front().customWidth && runs.front().width >= 0 ? runs.front().width : -1.0);
    }
    return d;
}

EditSession::PasteShape EditSession::pasteShapeOf(int sheet, const CellRange &target, quint32 blockRows, quint32 blockCols) const
{
    PasteShape shape;
    // (the rows a filter hides are passed over: the block goes into the rows that show, one after another)
    const std::vector<quint32> hiddenRows = hiddenRowsIn(sheet, target.row1, std::min<quint64>(kMaxRows - 1, quint64(target.row2) + qint64(blockRows) * 4 + 1000000));
    const quint32 targetRows = target.row2 - target.row1 + 1 - quint32(std::upper_bound(hiddenRows.begin(), hiddenRows.end(), target.row2) - hiddenRows.begin()), targetCols = target.col2 - target.col1 + 1;
    if (targetRows >= blockRows && targetCols >= blockCols && targetRows % blockRows == 0 && targetCols % blockCols == 0) {
        shape.tilesRows = targetRows / blockRows;
        shape.tilesCols = targetCols / blockCols;
    }
    shape.totalRows = quint64(blockRows) * shape.tilesRows;
    shape.totalCols = quint64(blockCols) * shape.tilesCols;
    // the sheet's row each row of the paste is at
    if (!hiddenRows.empty()) {
        quint64 row = target.row1;
        size_t skip = 0;
        while (shape.rowAt.size() < shape.totalRows && row < kMaxRows) {
            while (skip < hiddenRows.size() && hiddenRows[skip] < row) ++skip;
            if (skip < hiddenRows.size() && hiddenRows[skip] == row) {
                ++row;
                continue;
            }
            shape.rowAt.push_back(quint32(row++));
        }
        if (shape.rowAt.size() < shape.totalRows) {
            shape.problem = tr("That would go past the edge of the sheet. Select a cell nearer its start.");
            return shape;
        }
    }
    if (target.row1 + shape.totalRows > kMaxRows || target.col1 + shape.totalCols > kMaxColumns) {
        shape.problem = tr("That would go past the edge of the sheet. Select a cell nearer its start.");
        return shape;
    }
    if (shape.totalRows * shape.totalCols > quint64(kMaxCellsPerEdit)) shape.problem = tr("That is more cells than JeffCrunch pastes at once (%1). Paste into fewer.").arg(QLocale().toString(kMaxCellsPerEdit));
    return shape;
}

EditSession::Outcome EditSession::pasteChanges(int sheet, const CellRange &target, quint32 blockRows, quint32 blockCols, const PasteMaker &make, const std::vector<CellRange> &merges, bool withMerges,
                                               const QString &text)
{
    Outcome out;
    QString why;
    auto refuse = [&](const QString &problem) {
        out.ok = false;
        out.problem = problem;
        return out;
    };
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) return refuse(why);
    if (blockRows == 0 || blockCols == 0 || !target.valid) return out;
    const PasteShape shape = pasteShapeOf(sheet, target, blockRows, blockCols);
    if (!shape.problem.isEmpty()) return refuse(shape.problem);
    const quint32 tilesRows = shape.tilesRows, tilesCols = shape.tilesCols;
    const quint64 totalRows = shape.totalRows, totalCols = shape.totalCols;
    auto sheetRow = [&](quint64 place) { return shape.row(target, place); };
    const Calculation *calc = m_book->calc.get();
    Step step;
    std::shared_ptr<void> held = holdForReads();   // (the nodes of the cells pasted over are read for Undo; let go before the step is pushed)
    // (a pasted value is not held to the rules of validation, as in the programs people know: only what is typed is)
    for (quint32 tr_ = 0; tr_ < tilesRows; ++tr_)
        for (quint32 tc = 0; tc < tilesCols; ++tc)
            for (quint32 dr = 0; dr < blockRows; ++dr)
                for (quint32 dc = 0; dc < blockCols; ++dc) {
                    PasteSpot spot;
                    spot.row = sheetRow(quint64(tr_) * blockRows + dr);
                    spot.col = target.col1 + tc * blockCols + dc;
                    spot.dRow = dr;
                    spot.dCol = dc;
                    CellChange ch;
                    ch.sheet = sheet;
                    ch.row = spot.row;
                    ch.col = quint16(spot.col);
                    ch.before = calc->content(sheet, spot.row, spot.col);
                    ch.after = ch.before;
                    Outcome problem;
                    if (!make(spot, &ch, &problem)) return problem;
                    if (sameMeaning(ch.before, ch.after) && ch.formatCode.isEmpty() && !ch.look) continue;
                    if (!ch.before.editable) return refuse(tr("You can't change part of an array or a data table."));
                    if (isLocked(sheet, ch.before.exists ? ch.before.style : implicitStyle(sheet, spot.row, spot.col), spot.row, spot.col)) return refuse(lockedMessage());
                    if (m_book->book->tableHeaderAt(sheet, spot.row, spot.col, nullptr) >= 0)
                        return refuse(tr("The first row of a table holds the names of its columns, so cells can't be pasted over it. Paste below it, or change the names one by one."));
                    step.cells.push_back(std::move(ch));
                }
    held.reset();
    if (withMerges && qint64(merges.size()) * qint64(tilesRows) * qint64(tilesCols) > jp::office::sheet::kMaxMerges)
        return refuse(tr("That would make more merged cells than JeffCrunch makes at once. Paste into fewer cells."));
    if (withMerges && calc->mergeCountOf(sheet) == qint64(calc->mergesOf(sheet).size())) {
        MergeEdit m;
        m.sheet = sheet;
        m.before = calc->mergesOf(sheet);
        m.countBefore = calc->mergeCountOf(sheet);
        const quint32 row2 = sheetRow(totalRows - 1), col2 = target.col1 + quint32(totalCols) - 1;
        for (const CellRange &r : m.before)
            if (!(r.row2 < target.row1 || r.row1 > row2 || r.col2 < target.col1 || r.col1 > col2)) continue;   // (written over)
            else m.after.append(r);
        for (quint32 tr_ = 0; tr_ < tilesRows; ++tr_)
            for (quint32 tc = 0; tc < tilesCols; ++tc)
                for (const CellRange &r : merges) {
                    CellRange placed = r;
                    placed.row1 = sheetRow(quint64(tr_) * blockRows + r.row1);
                    placed.row2 = sheetRow(quint64(tr_) * blockRows + r.row2);
                    placed.col1 += target.col1 + tc * blockCols;
                    placed.col2 += target.col1 + tc * blockCols;
                    m.after.append(placed);
                }
        m.countAfter = m.after.size();
        if (!(m.after == m.before)) step.merges.push_back(m);
    }
    out.range.valid = true;
    out.range.row1 = target.row1;
    out.range.col1 = target.col1;
    out.range.row2 = sheetRow(totalRows - 1);
    out.range.col2 = target.col1 + quint32(totalCols) - 1;
    if (step.cells.empty() && step.merges.empty()) return out;
    if (!pushStep(std::move(step), text)) {
        out.ok = false;
        out.problem = m_growthRefusal;
    }
    return out;
}

EditSession::Outcome EditSession::paste(int sheet, const CellRange &target, const ClipData &clip, const PasteOptions &options)
{
    PasteOptions o = options;
    if (o.what == PasteOptions::What::MatchDestinationTheme) {
        o.what = PasteOptions::What::All;
        o.destinationTheme = true;
    }
    Outcome out;
    if (!clip.valid()) {
        out.ok = false;
        out.problem = tr("There is nothing to paste.");
        return out;
    }
    if (!m_book || !m_book->book || !m_book->calc) {
        out.ok = false;
        out.problem = tr("The workbook is still being opened. It can be changed when it is open.");
        return out;
    }
    const bool same = clip.token == m_token && clip.token != 0;
    using What = PasteOptions::What;
    using Op = PasteOptions::Operation;
    if (o.what == What::Validation) {
        // (only the rules for what may be entered: the cells keep what they hold)
        QString told;
        Outcome r = pasteRules(sheet, target, clip, o, o.transpose ? clip.rulesCols() : clip.rulesRows(), o.transpose ? clip.rulesRows() : clip.rulesCols(), &told);
        if (r.ok) r.problem = told;
        return r;
    }
    const bool rulesToo = o.operation == Op::None && (o.what == What::All || o.what == What::AllExceptBorders);
    const bool condsToo = o.operation == Op::None && (o.what == What::All || o.what == What::AllExceptBorders || o.what == What::Formats) && (!clip.conds.empty() || !condRules(sheet).isEmpty());
    std::unordered_map<quint64, const ClipCell *> at;
    for (const ClipCell &c : clip.cells) at.emplace(placeKey(c.dRow, c.dCol), &c);
    const bool hasShared = !m_book->book->sharedStringsPart().isEmpty();
    // The looks of the copied cells in this workbook's own terms (a paste from another workbook): colors that name the theme stay so when the two themes are the same or the paste is to follow this
    // one, and are what they showed otherwise.
    std::vector<std::shared_ptr<const FormatChange>> lookOf(clip.looks.size());
    QString lookTold;
    const bool looksWanted = !same && !clip.looks.empty() && (o.what == What::All || o.what == What::AllExceptBorders || o.what == What::Formats);
    if (looksWanted) {
        std::vector<char> used(clip.looks.size(), 0);
        qint64 usedCount = 0;
        for (const ClipCell &c : clip.cells)
            if (c.look >= 0 && size_t(c.look) < used.size() && !used[size_t(c.look)]) {
                used[size_t(c.look)] = 1;
                ++usedCount;
            }
        if (usedCount > 0 && !m_book->book->styles().formats.isEmpty() && m_book->book->formatRoomFor(usedCount)) {
            const bool keepAsTheyAre = themeKeyOf(m_book->book->styles()) == clip.themeKey || o.destinationTheme;
            for (size_t i = 0; i < used.size(); ++i)
                if (used[i]) lookOf[i] = std::make_shared<const FormatChange>(keepAsTheyAre || i >= clip.resolvedLooks.size() ? clip.looks[i] : clip.resolvedLooks[i]);
            if (clip.looksLeftOut) lookTold = tr("The copy held more looks (fonts, colors, and borders) than JeffCrunch keeps, so some cells were pasted without their look.");
        } else if (usedCount > 0) {
            lookTold = tr("This workbook has no room for more looks (fonts, colors, and borders), so the cells were pasted with the look the cells there had.");
        }
    }
    const quint32 blockRows = o.transpose ? clip.cols : clip.rows, blockCols = o.transpose ? clip.rows : clip.cols;
    PasteMaker make = [&](const PasteSpot &spot, CellChange *ch, Outcome *) {
        const quint32 sr = o.transpose ? spot.dCol : spot.dRow, sc = o.transpose ? spot.dRow : spot.dCol;   // the place in the copy
        const auto found = at.find(placeKey(sr, sc));
        const ClipCell *src = found == at.end() ? nullptr : found->second;
        const bool hasValue = src && src->content.exists && (src->content.isFormula || !src->content.value.isEmpty());
        if (o.skipBlanks && !hasValue) return true;
        const Calculation::CellContent &before = ch->before;
        Calculation::CellContent &after = ch->after;
        const qint64 dRow = qint64(spot.row) - qint64(clip.sourceRow(sr)), dCol = qint64(spot.col) - (qint64(clip.source.col1) + sc);
        auto setNumberFormatFrom = [&] {
            // (only the number format comes: the look the cell has stays)
            const QString code = src && !src->formatCode.isEmpty() ? src->formatCode : QStringLiteral("General");
            if (code != m_book->book->styles().formatCode(before.style, QLocale(QLocale::English, QLocale::UnitedStates))) ch->formatCode = code;
        };
        auto setStyleFrom = [&] {
            if (same && o.what == What::AllExceptBorders) {
                after.style = src ? src->content.style : 0;
                ch->keepBorders = true;
            } else if (same) {
                after.style = src ? src->content.style : 0;
            } else if (o.what == What::AllExceptBorders) {
                const std::shared_ptr<const FormatChange> look = src && src->look >= 0 && size_t(src->look) < lookOf.size() ? lookOf[size_t(src->look)] : nullptr;
                if (look) {
                    // (the look of the copy, with the borders the cells have)
                    after.style = 0;
                    ch->look = look;
                    ch->keepBorders = true;
                } else if (src && !src->formatCode.isEmpty() && src->formatCode != QLatin1String("General")) {
                    ch->formatCode = src->formatCode;
                }
            } else {
                after.style = 0;
                const std::shared_ptr<const FormatChange> look = src && src->look >= 0 && size_t(src->look) < lookOf.size() ? lookOf[size_t(src->look)] : nullptr;
                if (look) ch->look = look;
                else if (src && !src->formatCode.isEmpty() && src->formatCode != QLatin1String("General")) ch->formatCode = src->formatCode;
            }
        };
        auto clearContent = [&] {
            after.isFormula = false;
            after.dynamic = false;
            after.formula.clear();
            after.value = Value();
            after.sharedString = -1;
            after.hasStored = false;
        };
        if (o.what == What::ColumnWidths || o.what == What::Comments || o.what == What::Validation) return true;   // (no cell changes: the widths and the notes are made after)
        if (o.operation != Op::None && o.what != What::Formats) {
            // the copy's number is made with what is there
            const Value given = src ? (src->content.isFormula ? src->shown : src->content.value) : Value();
            if (!given.isNumber()) return true;
            if (before.isFormula) {
                after.formula = QLatin1Char('(') + before.formula + QLatin1Char(')') + QLatin1String(operatorOf(o.operation)) + jp::calc::numberToText(given.number());
                after.hasStored = false;
            } else if (before.value.isNumber() || before.value.isEmpty()) {
                after.value = operate(o.operation, before.value.isNumber() ? before.value.number() : 0, given.number());
                after.sharedString = -1;
                after.exists = true;
            }
            return true;
        }
        switch (o.what) {
        case What::ColumnWidths:
        case What::Comments:
        case What::Validation: break;
        case What::All:
        case What::AllExceptBorders:
        case What::Formulas:
        case What::FormulasAndNumberFormats:
        case What::Values:
        case What::ValuesAndNumberFormats:
            if (!hasValue) {
                clearContent();
            } else if (o.what == What::Values || o.what == What::ValuesAndNumberFormats) {
                after.isFormula = false;
                after.dynamic = false;
                after.formula.clear();
                after.value = src->content.isFormula ? src->shown : src->content.value;
                after.sharedString = -1;
                after.hasStored = false;
            } else {
                after.isFormula = src->content.isFormula;
                after.dynamic = src->content.isFormula && src->content.dynamic;
                after.formula = src->content.isFormula ? offsetFormula(src->content.formula, int(dRow), int(dCol)) : QString();
                // (a copy made in this workbook carries the formula as it is held, for put to take with the distance changed: only if the text was offset by the distance from the cell it was read from)
                if (same && src->content.isFormula) after.copyOf(src->content, sheet, spot.row, spot.col, dRow, dCol);
                after.value = src->content.isFormula ? Value() : src->content.value;
                after.sharedString = -1;
                after.hasStored = false;
            }
            if (o.what == What::All || o.what == What::AllExceptBorders) setStyleFrom();
            if (o.what == What::FormulasAndNumberFormats || o.what == What::ValuesAndNumberFormats) setNumberFormatFrom();
            break;
        case What::Formats: setStyleFrom(); break;
        }
        if (after.value.isText() && !after.isFormula) ch->textToShare = hasShared;
        after.exists = after.isFormula || !after.value.isEmpty() || after.style != 0 || !ch->formatCode.isEmpty() || ch->look;
        return true;
    };
    std::vector<CellRange> merges;
    for (CellRange m : clip.merges) {
        if (o.transpose) {
            std::swap(m.row1, m.col1);
            std::swap(m.row2, m.col2);
        }
        merges.push_back(m);
    }
    const bool widths = o.what == What::ColumnWidths && !o.transpose && !clip.columnWidths.empty();
    const bool threadsToo = !clip.threads.empty() && !o.transpose;
    const bool notes = o.what == What::Comments && (!clip.notes.empty() || threadsToo) && !o.transpose;
    if (!widths && !notes) {
        const bool withThreads = threadsToo && (o.what == What::All || o.what == What::AllExceptBorders);
        // (a paste of everything brings the links and the notes of the cells too, and the links the cells had are replaced)
        const bool linksToo = rulesToo && (!clip.links.empty() || !clip.notes.empty() || !m_anchors.links(sheet).empty());
        if (!withThreads && !linksToo && !condsToo && !(rulesToo && (!clip.rules.empty() || !validationsOf(sheet).isEmpty()))) {
            Outcome r = pasteChanges(sheet, target, blockRows, blockCols, make, merges, o.what == What::All || o.what == What::AllExceptBorders || o.what == What::Formats, tr("Pasting"));
            if (r.ok && !lookTold.isEmpty()) r.problem = r.problem.isEmpty() ? lookTold : r.problem + QLatin1Char(' ') + lookTold;
            return r;
        }
        // (everything is pasted, and the threads of comments and the rules for what may be entered with it: one step to undo)
        // (the lock that counts is the one the cells have before the paste: they take the style of the copied cells with it)
        std::unique_ptr<Outcome> lockBefore;
        if (rulesToo && m_book->calc->sheet(sheet).isProtected) {
            QString unused;
            lockBefore = std::make_unique<Outcome>(pasteRules(sheet, target, clip, o, o.transpose ? clip.rulesCols() : clip.rulesRows(), o.transpose ? clip.rulesRows() : clip.rulesCols(), &unused, nullptr, true));
        }
        const int start = m_undo.index();
        m_undo.beginMacro(tr("Pasting"));
        Outcome done = pasteChanges(sheet, target, blockRows, blockCols, make, merges, true, tr("Pasting"));
        if (done.ok && withThreads) done.problem = pasteThreads(sheet, target, clip, blockRows, blockCols);
        if (done.ok && linksToo) {
            QString told;
            pasteLinksAndNotes(sheet, target, clip, o, blockRows, blockCols, &told);
            if (!told.isEmpty()) done.problem = done.problem.isEmpty() ? told : done.problem + QLatin1Char(' ') + told;
        }
        if (done.ok && !lookTold.isEmpty()) done.problem = done.problem.isEmpty() ? lookTold : done.problem + QLatin1Char(' ') + lookTold;
        if (done.ok && rulesToo) {
            QString told;
            const Outcome r = pasteRules(sheet, target, clip, o, o.transpose ? clip.rulesCols() : clip.rulesRows(), o.transpose ? clip.rulesRows() : clip.rulesCols(), &told, lockBefore.get());
            if (!r.ok) told = (told.isEmpty() ? QString() : told + QLatin1Char(' ')) + tr("The cells were pasted, but not their rules for what may be entered. %1").arg(r.problem);
            if (!told.isEmpty()) done.problem = done.problem.isEmpty() ? told : done.problem + QLatin1Char(' ') + told;
        }
        if (done.ok && condsToo) {
            QString told;
            const Outcome r = pasteConds(sheet, target, clip, o, blockRows, blockCols, &told);
            if (!r.ok) told = (told.isEmpty() ? QString() : told + QLatin1Char(' ')) + tr("The cells were pasted, but not their conditional formats. %1").arg(r.problem);
            if (!told.isEmpty()) done.problem = done.problem.isEmpty() ? told : done.problem + QLatin1Char(' ') + told;
        }
        m_undo.endMacro();
        if (!done.ok) while (m_undo.index() > start) m_undo.undo();
        return done;
    }
    // the widths and the notes are steps of their own, and are one step to undo together
    Outcome result;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        result.ok = false;
        result.problem = why;
        return result;
    }
    const quint32 targetRows = target.row2 - target.row1 + 1, targetCols = target.col2 - target.col1 + 1;
    quint32 tilesRows = 1, tilesCols = 1;
    if (targetRows >= blockRows && targetCols >= blockCols && targetRows % blockRows == 0 && targetCols % blockCols == 0) {
        tilesRows = targetRows / blockRows;
        tilesCols = targetCols / blockCols;
    }
    const quint64 totalRows = quint64(blockRows) * tilesRows, totalCols = quint64(blockCols) * tilesCols;
    if (target.row1 + totalRows > kMaxRows || target.col1 + totalCols > kMaxColumns) {
        result.ok = false;
        result.problem = tr("That would go past the edge of the sheet. Select a cell nearer its start.");
        return result;
    }
    if (qint64(clip.notes.size()) * qint64(tilesRows) * qint64(tilesCols) > jp::office::sheet::kMaxNotes || totalCols > 1000) {
        result.ok = false;
        result.problem = tr("That is more than JeffCrunch pastes at once. Paste into fewer cells.");
        return result;
    }
    result.range = target;
    result.range.row2 = target.row1 + quint32(totalRows) - 1;
    result.range.col2 = target.col1 + quint32(totalCols) - 1;
    const int startIndex = m_undo.index();
    m_undo.beginMacro(tr("Pasting"));
    if (widths) {
        for (quint32 c = 0; c < totalCols && result.ok; ++c) {
            const double w = clip.columnWidths[c % blockCols < clip.columnWidths.size() ? c % blockCols : 0];
            if (w < 0) continue;
            SizeChange by;
            by.setSize = true;
            by.size = w;
            const Outcome r = resizeColumns(sheet, target.col1 + c, target.col1 + c, by, tr("Pasting"));
            if (!r.ok) result = r;
        }
    } else {
        for (quint32 tr_ = 0; tr_ < tilesRows && result.ok; ++tr_)
            for (quint32 tc = 0; tc < tilesCols && result.ok; ++tc)
                for (const ClipNote &n : clip.notes) {
                    const Outcome r = setNote(sheet, target.row1 + tr_ * blockRows + n.dRow, target.col1 + tc * blockCols + n.dCol, n.text, n.author, n.shown, tr("Pasting"));
                    if (!r.ok) {
                        result = r;
                        break;
                    }
                }
        if (result.ok && !clip.threads.empty()) result.problem = pasteThreads(sheet, target, clip, blockRows, blockCols);
    }
    m_undo.endMacro();
    if (!result.ok) {
        while (m_undo.index() > startIndex) m_undo.undo();   // (what was done is taken back)
        return result;
    }
    return result;
}

// What a table of Rich Text Format had that a cell cannot take, as one message ("" when it had nothing of the kind).
static QString richLeftOut(const RichTable &rich)
{
    QStringList items;
    if (rich.pictures) items << EditSession::tr("pictures and other objects");
    if (rich.nestedTables) items << EditSession::tr("tables inside cells");
    if (rich.fields) items << EditSession::tr("fields and links (the words they show were pasted)");
    if (rich.otherTables) items << EditSession::tr("tables after the first");
    if (rich.otherThings) items << EditSession::tr("notes, text boxes, and other things a cell cannot hold");
    QStringList told;
    if (!items.isEmpty()) {
        QString list = items.size() == 1 ? items[0] : items.size() == 2 ? items[0] + EditSession::tr(" and ") + items[1] : items.mid(0, items.size() - 1).join(EditSession::tr(", ")) + EditSession::tr(", and ") + items.last();
        told << EditSession::tr("The cells were pasted, but a cell cannot hold some of what was copied, so these were left out: %1.").arg(list);
    }
    if (rich.tooMuch) told << EditSession::tr("The copy held more text than JeffCrunch pastes, so some of it was left out.");
    if (rich.looksLeftOut) told << EditSession::tr("The copy held more looks (fonts, colors, and borders) than JeffCrunch keeps, so some cells were pasted without their look.");
    if (rich.cellsCut) told << EditSession::tr("A cell can hold up to %1 characters, so the text of a cell that was longer was cut.").arg(QLocale().toString(jp::office::sheet::kMaxCellChars));
    for (const QString &note : rich.limitNotes) told << note;   // (what was cut at the reader's limits: rows, columns, cells, paragraphs)
    return told.join(QLatin1Char(' '));
}

EditSession::Outcome EditSession::pasteText(int sheet, const CellRange &target, const QVector<QStringList> &table, const PasteOptions &o, const RichTable *rich)
{
    Outcome out;
    if (!m_book || !m_book->book || !m_book->calc || table.isEmpty()) {
        out.ok = !table.isEmpty() ? false : true;
        if (!out.ok) out.problem = tr("The workbook is still being opened. It can be changed when it is open.");
        return out;
    }
    if (o.what == PasteOptions::What::Formats || o.what == PasteOptions::What::ColumnWidths || o.what == PasteOptions::What::Comments || o.what == PasteOptions::What::Validation) return out;   // (text has no formats, widths, notes, or rules)
    quint32 width = 0;
    for (const QStringList &row : table) width = std::max<quint32>(width, quint32(row.size()));
    const quint32 blockRows = o.transpose ? width : quint32(table.size()), blockCols = o.transpose ? quint32(table.size()) : width;
    if (qint64(blockRows) * blockCols > kInThreadMaxCells && refuseGrowth(qint64(blockRows) * blockCols, 0)) {   // (in the in-thread mode: a block bigger than the workbook may be is refused before the step is built; what a smaller one adds is counted in pushStep)
        out.ok = false;
        out.problem = m_growthRefusal;
        return out;
    }
    using Op = PasteOptions::Operation;
    struct FileForm {
        bool &flag;
        bool was;
        FileForm(bool &f, bool on) : flag(f), was(f) { flag = on; }
        ~FileForm() { flag = was; }
    } fileForm(m_entryInFileForm, o.fileForm || m_entryInFileForm);
    // (the look and the merges of a table of Rich Text Format come with a paste of everything; not with values, formulas, number formats, or an operation)
    const bool looksWanted = rich && o.operation == Op::None && (o.what == PasteOptions::What::All || o.what == PasteOptions::What::AllExceptBorders) && !rich->looks.empty();
    const bool mergesWanted = rich && rich->fromTable && o.operation == Op::None && o.what == PasteOptions::What::All;
    PasteMaker make = [&](const PasteSpot &spot, CellChange *ch, Outcome *) {
        const quint32 sr = o.transpose ? spot.dCol : spot.dRow, sc = o.transpose ? spot.dRow : spot.dCol;
        const QString text = sr < quint32(table.size()) && sc < quint32(table[int(sr)].size()) ? table[int(sr)][int(sc)] : QString();
        const qint32 lookIndex = looksWanted && sr < quint32(rich->lookAt.size()) && sc < quint32(rich->lookAt[int(sr)].size()) ? rich->lookAt[int(sr)][int(sc)] : -1;
        if (o.skipBlanks && text.isEmpty()) return true;
        CellChange typed;
        bool none = false;
        Outcome problem;
        if (!typedChange(ch->sheet, spot.row, spot.col, text, &typed, &none, &problem)) {
            // (a text that begins like a formula and is none, or is not a number: it is text)
            typed = *ch;
            typed.after.exists = true;
            typed.after.isFormula = false;
            typed.after.dynamic = false;
            typed.after.formula.clear();
            typed.after.value = Value::text(text);
            typed.after.sharedString = -1;
            typed.textToShare = !m_book->book->sharedStringsPart().isEmpty();
        }
        if (o.operation != Op::None) {
            // (the number pasted is made with what is there)
            if (!typed.after.value.isNumber() || typed.after.isFormula) return true;
            const double given = typed.after.value.number();
            CellChange made = *ch;
            if (ch->before.isFormula) {
                made.after.formula = QLatin1Char('(') + ch->before.formula + QLatin1Char(')') + QLatin1String(operatorOf(o.operation)) + jp::calc::numberToText(given);
                made.after.hasStored = false;
            } else if (ch->before.value.isNumber() || ch->before.value.isEmpty()) {
                made.after.value = operate(o.operation, ch->before.value.isNumber() ? ch->before.value.number() : 0, given);
                made.after.sharedString = -1;
                made.after.exists = true;
            }
            *ch = made;
            return true;
        }
        *ch = typed;
        if (lookIndex >= 0 && size_t(lookIndex) < rich->looks.size()) {
            ch->look = rich->looks[size_t(lookIndex)];
            ch->after.exists = true;   // (a cell with no words still has its look)
            ch->keepBorders = o.what == PasteOptions::What::AllExceptBorders;
        }
        return true;
    };
    std::vector<CellRange> merges;
    if (mergesWanted) {
        merges = rich->merges;
        if (o.transpose)
            for (CellRange &m : merges) {
                std::swap(m.row1, m.col1);
                std::swap(m.row2, m.col2);
            }
    }
    Outcome done = pasteChanges(sheet, target, blockRows, blockCols, make, merges, mergesWanted, tr("Pasting"));
    if (done.ok && rich) done.problem = richLeftOut(*rich);
    return done;
}

namespace {

bool sameRule(const Validation &x, const Validation &y)
{
    return x.type == y.type && x.style == y.style && x.compare == y.compare && x.allowBlank == y.allowBlank && x.dropDown == y.dropDown && x.showError == y.showError && x.showInput == y.showInput
           && x.errorTitle == y.errorTitle && x.error == y.error && x.promptTitle == y.promptTitle && x.prompt == y.prompt && x.formula1 == y.formula1 && x.formula2 == y.formula2 && x.ranges == y.ranges;
}

// Whether the two lists have the same rules (in the same order, or else the same rules in another order: a rule that a move has already put where it goes is put again at the end of the list).
bool sameRuleLists(const QVector<Validation> &a, const QVector<Validation> &b)
{
    if (a.size() != b.size()) return false;
    bool inOrder = true;
    for (int i = 0; i < a.size() && inOrder; ++i) inOrder = sameRule(a[i], b[i]);
    if (inOrder) return true;
    auto key = [](const Validation &v) {
        QString k = QString::number(int(v.type)) + QLatin1Char('|') + QString::number(int(v.style)) + QLatin1Char('|') + QString::number(int(v.compare)) + QLatin1Char('|') + QString::number(int(v.allowBlank) | int(v.dropDown) << 1 | int(v.showError) << 2 | int(v.showInput) << 3);
        for (const QString &t : {v.errorTitle, v.error, v.promptTitle, v.prompt, v.formula1, v.formula2}) k += QLatin1Char('\x1f') + t;
        for (const CellRange &r : v.ranges) k += QStringLiteral("\x1f%1,%2,%3,%4,%5").arg(r.valid).arg(r.row1).arg(r.col1).arg(r.row2).arg(r.col2);
        return k;
    };
    QStringList ka, kb;
    for (const Validation &v : a) ka << key(v);
    for (const Validation &v : b) kb << key(v);
    ka.sort();
    kb.sort();
    return ka == kb;
}

}   // namespace

// The part of `r` that lies outside `hole` (up to four blocks).
static void rangeLess(const CellRange &r, const CellRange &hole, QVector<CellRange> *out)
{
    if (!hole.valid || hole.row2 < r.row1 || hole.row1 > r.row2 || hole.col2 < r.col1 || hole.col1 > r.col2) {
        out->append(r);
        return;
    }
    auto piece = [&](quint32 r1, quint32 r2, quint32 c1, quint32 c2) {
        CellRange p = r;
        p.row1 = r1;
        p.row2 = r2;
        p.col1 = c1;
        p.col2 = c2;
        out->append(p);
    };
    if (hole.row1 > r.row1) piece(r.row1, hole.row1 - 1, r.col1, r.col2);
    if (hole.row2 < r.row2) piece(hole.row2 + 1, r.row2, r.col1, r.col2);
    const quint32 top = std::max(r.row1, hole.row1), bottom = std::min(r.row2, hole.row2);
    if (hole.col1 > r.col1) piece(top, bottom, r.col1, hole.col1 - 1);
    if (hole.col2 < r.col2) piece(top, bottom, hole.col2 + 1, r.col2);
}

// The cells a paste writes when it skips nothing, as ranges: the rows a filter hides are not among them (runs of rows that are next to each other are one range).
template <class Shape>
static QVector<CellRange> shownRuns(const Shape &shape, const CellRange &target)
{
    QVector<CellRange> runs;
    for (quint64 place = 0; place < shape.totalRows;) {
        quint64 last = place;
        while (last + 1 < shape.totalRows && shape.row(target, last + 1) == shape.row(target, last) + 1) ++last;
        CellRange w;
        w.valid = true;
        w.row1 = shape.row(target, place);
        w.row2 = shape.row(target, last);
        w.col1 = target.col1;
        w.col2 = target.col1 + quint32(shape.totalCols) - 1;
        runs.push_back(w);
        place = last + 1;
    }
    return runs;
}

// The blocks of the copy (in the block's own rows and columns) that a paste writes: all of it, or, when blanks are skipped, the runs of cells that hold something. True when some cell is skipped.
static bool keptBlocks(const ClipData &clip, const EditSession::PasteOptions &o, quint32 blockRows, quint32 blockCols, std::vector<CellRange> *keepOut)
{
    std::vector<CellRange> &keep = *keepOut;
    bool skipSome = false;
    std::vector<char> filled;
    const quint64 area = quint64(blockRows) * blockCols;
    if (o.skipBlanks && area <= quint64(kMaxCellsPerEdit)) {
        filled.assign(size_t(area), 0);
        quint64 count = 0;
        for (const ClipCell &c : clip.cells) {
            if (!c.content.exists || !(c.content.isFormula || !c.content.value.isEmpty())) continue;
            const quint32 r = o.transpose ? c.dCol : c.dRow, k = o.transpose ? c.dRow : c.dCol;
            if (r >= blockRows || k >= blockCols || filled[size_t(quint64(r) * blockCols + k)]) continue;
            filled[size_t(quint64(r) * blockCols + k)] = 1;
            ++count;
        }
        skipSome = count < area;
    }
    if (!skipSome) {
        CellRange all;
        all.valid = true;
        all.row2 = blockRows - 1;
        all.col2 = blockCols - 1;
        keep.push_back(all);
    } else {
        std::map<std::pair<quint32, quint32>, size_t> before;   // the blocks of the column before, by their rows
        for (quint32 col = 0; col < blockCols; ++col) {
            std::map<std::pair<quint32, quint32>, size_t> here;
            for (quint32 row = 0; row < blockRows; ++row) {
                if (!filled[size_t(quint64(row) * blockCols + col)]) continue;
                const quint32 first = row;
                while (row + 1 < blockRows && filled[size_t(quint64(row + 1) * blockCols + col)]) ++row;
                const auto key = std::make_pair(first, row);
                const auto next = before.find(key);
                if (next != before.end()) {
                    keep[next->second].col2 = col;
                    here[key] = next->second;
                } else {
                    CellRange r;
                    r.valid = true;
                    r.row1 = first;
                    r.row2 = row;
                    r.col1 = r.col2 = col;
                    here[key] = keep.size();
                    keep.push_back(r);
                }
            }
            before.swap(here);
        }
    }

    return skipSome;
}

// A block of the paste (in the block's own rows and columns, in the tile at `tr_` and `tc`) as ranges of the sheet, put at the end of `to`: the rows a filter hides cut it.
template <class Shape>
static void blockOnSheet(const Shape &shape, const CellRange &target, quint32 blockRows, quint32 blockCols, quint32 tr_, quint32 tc, quint32 r1, quint32 r2, quint32 c1, quint32 c2, QVector<CellRange> *to)
{
    quint64 place = quint64(tr_) * blockRows + r1;
    const quint64 end = quint64(tr_) * blockRows + r2;
    while (place <= end && place < shape.totalRows) {
        quint64 last = place;
        while (last < end && last + 1 < shape.totalRows && shape.row(target, last + 1) == shape.row(target, last) + 1) ++last;
        CellRange d;
        d.valid = true;
        d.row1 = shape.row(target, place);
        d.row2 = shape.row(target, last);
        d.col1 = target.col1 + tc * blockCols + c1;
        d.col2 = target.col1 + tc * blockCols + c2;
        addJoinedRange(to, d);
        place = last + 1;
    }
}

// Whether a link that says a place in a workbook can be followed in this one: the sheet it names is here (a name of the workbook it came from is not).
static bool placeIsHere(const QString &location, const WorkbookInfo &info)
{
    QString sheetName;
    if (location.startsWith(QLatin1Char('\''))) {
        QString name;
        int i = 1;
        for (; i < location.size(); ++i) {
            if (location[i] == QLatin1Char('\'')) {
                if (i + 1 < location.size() && location[i + 1] == QLatin1Char('\'')) {
                    name += QLatin1Char('\'');
                    ++i;
                    continue;
                }
                break;
            }
            name += location[i];
        }
        if (i + 1 >= location.size() || location[i + 1] != QLatin1Char('!')) return false;
        sheetName = name;
    } else {
        const qsizetype bang = location.indexOf(QLatin1Char('!'));
        if (bang <= 0) return false;   // (a name the other workbook defined)
        sheetName = location.left(bang);
    }
    for (const SheetEntry &e : info.sheets)
        if (!e.deleted && e.name.compare(sheetName, Qt::CaseInsensitive) == 0) return true;
    return false;
}

void EditSession::pasteLinksAndNotes(int sheet, const CellRange &target, const ClipData &clip, const PasteOptions &o, quint32 blockRows, quint32 blockCols, QString *problem)
{
    auto say = [&](const QString &text) { *problem += (problem->isEmpty() ? QString() : QStringLiteral(" ")) + text; };
    if (blockRows == 0 || blockCols == 0 || !target.valid) return;
    if (o.transpose) {
        if (!clip.links.empty() || !clip.notes.empty()) say(tr("The cells were pasted, but not their links and notes, which are not turned around with them."));
        return;
    }
    const bool same = clip.token == m_token && clip.token != 0;
    const PasteShape shape = pasteShapeOf(sheet, target, blockRows, blockCols);
    if (!shape.problem.isEmpty()) return;   // (the cells were refused with the same words)
    // the cells of the copy that are written: all of them, or those that hold something when blanks are skipped
    std::unordered_set<quint64> filled;
    if (o.skipBlanks)
        for (const ClipCell &c : clip.cells)
            if (c.content.exists && (c.content.isFormula || !c.content.value.isEmpty())) filled.insert(placeKey(c.dRow, c.dCol));
    auto written = [&](quint32 dRow, quint32 dCol) { return !o.skipBlanks || filled.count(placeKey(dRow, dCol)) > 0; };
    const quint64 tiles = quint64(shape.tilesRows) * shape.tilesCols;
    // ---- the links
    if (!clip.links.empty() || !m_anchors.links(sheet).empty()) {
        const Outcome allowed = checkLink(sheet, target, [] {
            jp::office::sheet::LinkSpec l;
            l.target = QStringLiteral("a");
            return l;
        }());
        const QVector<CellRange> runs = shownRuns(shape, target);
        if (!allowed.ok) {
            if (!clip.links.empty()) say(tr("The cells were pasted, but not their links. %1").arg(allowed.problem));
        } else if (quint64(clip.links.size()) * tiles * (o.skipBlanks ? blockRows * blockCols : 1) > quint64(jp::office::sheet::kMaxLinks) * 4) {
            say(tr("There are too many cells and links to follow, so their links were not pasted."));
        } else {
            SideEdit edit;
            edit.sheet = sheet;
            // (the links wholly over the cells written are replaced: a cell that was pasted over keeps no link of the cell it had)
            for (const jp::office::sheet::LinkSpec &l : m_anchors.links(sheet)) {
                if (!l.range.valid) continue;
                for (const CellRange &w : runs)
                    if (l.range.row1 >= w.row1 && l.range.row2 <= w.row2 && l.range.col1 >= w.col1 && l.range.col2 <= w.col2) {
                        edit.linksRemoved.push_back(l);
                        break;
                    }
            }
            bool leftOut = false;
            auto put = [&](const jp::office::sheet::LinkSpec &spec, quint32 tr_, quint32 tc, quint32 r1, quint32 r2, quint32 c1, quint32 c2) {
                quint64 place = quint64(tr_) * blockRows + r1;
                const quint64 end = quint64(tr_) * blockRows + r2;
                while (place <= end && place < shape.totalRows) {
                    quint64 last = place;
                    while (last < end && last + 1 < shape.totalRows && shape.row(target, last + 1) == shape.row(target, last) + 1) ++last;
                    jp::office::sheet::LinkSpec made = spec;
                    made.range.valid = true;
                    made.range.row1 = shape.row(target, place);
                    made.range.row2 = shape.row(target, last);
                    made.range.col1 = target.col1 + tc * blockCols + c1;
                    made.range.col2 = target.col1 + tc * blockCols + c2;
                    edit.linksAdded.push_back(std::move(made));
                    place = last + 1;
                }
            };
            for (quint32 tc = 0; tc < shape.tilesCols; ++tc)
                for (quint32 tr_ = 0; tr_ < shape.tilesRows; ++tr_)
                    for (const ClipLink &cl : clip.links) {
                        jp::office::sheet::LinkSpec spec;
                        spec.target = cl.target;
                        spec.location = cl.location;
                        spec.display = cl.display;
                        spec.tip = cl.tip;
                        if (!same && spec.target.isEmpty() && !placeIsHere(spec.location, m_book->book->info())) {
                            leftOut = true;
                            continue;
                        }
                        CellRange at1 = target;
                        at1.row2 = at1.row1;
                        at1.col2 = at1.col1;
                        if (!checkLink(sheet, at1, spec).ok) {
                            leftOut = true;
                            continue;
                        }
                        if (!o.skipBlanks) {
                            put(spec, tr_, tc, cl.place.row1, cl.place.row2, cl.place.col1, cl.place.col2);
                            continue;
                        }
                        for (quint32 r = cl.place.row1; r <= cl.place.row2; ++r)
                            for (quint32 c = cl.place.col1; c <= cl.place.col2; ++c)
                                if (written(r, c)) put(spec, tr_, tc, r, r, c, c);
                    }
            if (qint64(m_anchors.links(sheet).size()) - qint64(edit.linksRemoved.size()) + qint64(edit.linksAdded.size()) > jp::office::sheet::kMaxLinks) {
                say(tr("A sheet can have up to %1 links, so the links of the cells were not pasted.").arg(jp::office::sheet::kMaxLinks));
            } else {
                if (leftOut) say(tr("Some links were not pasted, because they go to a place in another workbook or cannot be made here."));
                if (!edit.empty()) {
                    Step step;
                    step.sides.push_back(std::move(edit));
                    pushNoGrowth(std::move(step), tr("Pasting"));
                }
            }
        }
    }
    // ---- the notes
    if (!clip.notes.empty()) {
        if (qint64(clip.notes.size()) * qint64(tiles) > jp::office::sheet::kMaxNotes) {
            say(tr("That is more notes than JeffCrunch pastes at once, so the notes were not pasted."));
            return;
        }
        for (quint32 tr_ = 0; tr_ < shape.tilesRows; ++tr_)
            for (quint32 tc = 0; tc < shape.tilesCols; ++tc)
                for (const ClipNote &n : clip.notes) {
                    if (!written(n.dRow, n.dCol)) continue;
                    const Outcome r = setNote(sheet, shape.row(target, quint64(tr_) * blockRows + n.dRow), target.col1 + tc * blockCols + n.dCol, n.text, n.author, n.shown, tr("Pasting"));
                    if (!r.ok) {
                        say(tr("The cells were pasted, but not their notes. %1").arg(r.problem));
                        return;
                    }
                }
    }
}

EditSession::Outcome EditSession::pasteConds(int sheet, const CellRange &target, const ClipData &clip, const PasteOptions &o, quint32 blockRows, quint32 blockCols, QString *problem)
{
    Outcome out;
    auto say = [&](const QString &text) { *problem += (problem->isEmpty() ? QString() : QStringLiteral(" ")) + text; };
    if (blockRows == 0 || blockCols == 0 || !target.valid) return out;
    const bool same = clip.token == m_token && clip.token != 0;
    if (o.transpose) {
        if (!clip.conds.empty()) say(tr("The cells were pasted, but not their conditional formats, which are not turned around with them."));
        return out;
    }
    if (const QString no = condRulesRefusal(sheet); !no.isEmpty()) {
        if (!clip.conds.empty()) say(tr("The cells were pasted, but not their conditional formats. %1").arg(no));
        return out;
    }
    const PasteShape shape = pasteShapeOf(sheet, target, blockRows, blockCols);
    if (!shape.problem.isEmpty()) return out;   // (the cells were refused with the same words)
    const quint64 tiles = quint64(shape.tilesRows) * shape.tilesCols;
    // the cells of the block that are written: all of it, or without those a paste that skips blanks leaves as they are
    std::vector<CellRange> keep;
    const bool skipSome = keptBlocks(clip, o, blockRows, blockCols, &keep);
    // what a paste of rules can multiply is counted before any of it is made: the places of the rules times the tiles, and the characters of the formulas
    quint64 work = 0;
    qint64 chars = 0;
    for (const ClipCond &c : clip.conds) {
        work += quint64(c.rule.ranges.size()) * tiles * (skipSome ? keep.size() : 1);
        chars += c.rule.formula1.size() + c.rule.formula2.size() + c.rule.text.size();
    }
    if (work > kMostCondPasteWork || chars > kMostCondFormulaChars) {
        say(tr("There are too many cells and conditional formats to follow, so their conditional formats were not pasted."));
        return out;
    }
    ensureCondUids(sheet);
    QVector<CondRule> after;
    // the rules the cells had keep the cells outside the paste
    // (only the cells written: the rows a filter hides keep theirs, and so do the cells a paste that skips blanks leaves as they are)
    QVector<CellRange> area;
    if (!skipSome) {
        area = shownRuns(shape, target);
    } else {
        if (quint64(keep.size()) * tiles > kMostCondPasteWork) {
            say(tr("There are too many cells and conditional formats to follow, so their conditional formats were not pasted."));
            return out;
        }
        for (quint32 tc = 0; tc < shape.tilesCols; ++tc)
            for (quint32 tr_ = 0; tr_ < shape.tilesRows; ++tr_)
                for (const CellRange &k : keep) blockOnSheet(shape, target, blockRows, blockCols, tr_, tc, k.row1, k.row2, k.col1, k.col2, &area);
    }
    if (quint64(area.size()) * (quint64(condRules(sheet).size()) + 1) > kMostCondPasteWork) {   // (a list the filter has cut into very many runs, and very many rules)
        say(tr("There are too many cells and conditional formats to follow, so their conditional formats were not pasted."));
        return out;
    }
    qint64 pieces = 0;
    for (CondRule r : condRules(sheet)) {
        QVector<CellRange> kept = r.ranges;
        for (const CellRange &hole : area) {
            QVector<CellRange> next;
            for (const CellRange &x : std::as_const(kept)) rangeLess(x, hole, &next);
            kept = std::move(next);
            if (kept.isEmpty()) break;
        }
        if (kept.isEmpty()) continue;
        if (!(kept == r.ranges)) {
            // (a rule that lost cells is made again, in place of the one the file has)
            r.replaces = r.origPriority;
            r.uid = ++m_condUid;
            r.origPriority = 0;
            r.extId.clear();
        }
        const QVector<CellRange> was = r.ranges;
        r.ranges = kept;
        followFirstCell(&r, was);
        pieces += kept.size();
        after.push_back(std::move(r));
    }
    QVector<CondRule> added;
    bool unfollowed = false, tooMany = false;
    {
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (!hold) {
            if (!clip.conds.empty()) say(tr("The cells were pasted, but not their conditional formats, because the workbook was busy."));
            return out;
        }
        for (const ClipCond &c : clip.conds) {
            CondRule r = c.rule;
            r.ranges.clear();
            for (quint32 tc = 0; tc < shape.tilesCols; ++tc)
                for (quint32 tr_ = 0; tr_ < shape.tilesRows; ++tr_)
                    for (const CellRange &p : c.rule.ranges) {
                        if (!skipSome) {
                            blockOnSheet(shape, target, blockRows, blockCols, tr_, tc, p.row1, p.row2, p.col1, p.col2, &r.ranges);
                            continue;
                        }
                        for (const CellRange &k : keep) {   // (a cell that is skipped has no rule from the copy)
                            const quint32 r1 = std::max(p.row1, k.row1), r2 = std::min(p.row2, k.row2), c1 = std::max(p.col1, k.col1), c2 = std::min(p.col2, k.col2);
                            if (r1 <= r2 && c1 <= c2) blockOnSheet(shape, target, blockRows, blockCols, tr_, tc, r1, r2, c1, c2, &r.ranges);
                        }
                    }
            if (r.ranges.isEmpty()) continue;
            if (r.ranges.size() > jp::office::sheet::kMaxCondRanges || after.size() + added.size() >= jp::office::sheet::kMaxCondRules) {
                tooMany = true;
                continue;
            }
            // the formulas are written for the first cell of the first range: they move with it
            const qint64 dRow = qint64(r.ranges.front().row1) - qint64(c.anchorRow), dCol = qint64(r.ranges.front().col1) - qint64(c.anchorCol);
            bool canFollow = true;
            for (QString *f : {&r.formula1, &r.formula2}) {
                if (f->isEmpty()) continue;
                if (!same && f->contains(QLatin1Char('!'))) canFollow = false;
                else if (dRow != 0 || dCol != 0) {
                    const QString moved = offsetFormula(*f, int(dRow), int(dCol));
                    if (moved.contains(QLatin1String("#REF!")) && !f->contains(QLatin1String("#REF!"))) canFollow = false;
                    else *f = moved;
                }
            }
            if (!canFollow) {
                unfollowed = true;
                continue;
            }
            r.dxf = c.look.isEmpty() ? -1 : m_book->book->dxfFor(c.look);
            r.uid = ++m_condUid;
            pieces += r.ranges.size();
            added.push_back(std::move(r));
        }
    }
    if (pieces > jp::office::sheet::kMaxCondRanges * 200) {
        say(tr("There are too many cells and conditional formats to follow, so their conditional formats were not pasted."));
        return out;
    }
    // (the pasted rules go first, in the order they had, and the rest follow)
    QVector<CondRule> rules = added;
    rules += after;
    for (int i = 0; i < rules.size(); ++i) rules[i].priority = i + 1;
    if (unfollowed) say(tr("Some conditional formats were not pasted, because they read cells that could not be followed to the new place (on another sheet or in another workbook, or past the edge of the sheet)."));
    if (tooMany) say(tr("Some conditional formats were not pasted, because there would be more than a sheet holds."));
    if (clip.condsLeftOut) say(tr("The copy held more conditional formats than JeffCrunch keeps, or some with settings of their own, so some were left out."));
    const QVector<CondRule> now = condRules(sheet);
    bool same_ = now.size() == rules.size();
    for (int i = 0; same_ && i < now.size(); ++i) same_ = now[i].ranges == rules[i].ranges && now[i].uid == rules[i].uid && now[i].priority == rules[i].priority;
    if (same_) return out;
    const Outcome set = putCondRules(sheet, rules, tr("Pasting"));
    if (!set.ok) {
        out.ok = false;
        out.problem = set.problem;
    }
    return out;
}

EditSession::Outcome EditSession::pasteRules(int sheet, const CellRange &target, const ClipData &clip, const PasteOptions &o, quint32 blockRows, quint32 blockCols, QString *problem, const Outcome *lockBefore, bool lockOnly)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    if (blockRows == 0 || blockCols == 0 || !target.valid) return out;
    const PasteShape shape = pasteShapeOf(sheet, target, blockRows, blockCols);
    if (!shape.problem.isEmpty()) {
        out.ok = false;
        out.problem = shape.problem;
        return out;
    }
    out.range = target;
    out.range.row1 = target.row1;
    out.range.col1 = target.col1;
    out.range.row2 = shape.row(target, shape.totalRows - 1);
    out.range.col2 = target.col1 + quint32(shape.totalCols) - 1;
    const bool same = clip.token == m_token && clip.token != 0;
    const QVector<Validation> &now = validationsOf(sheet);
    // (what a paste of rules can multiply is counted before any of it is done: the places of the rules times the tiles, the formulas' characters, and the cells that are taken off)
    const QString tooMany = tr("There are too many cells and rules for what may be entered to follow, so their rules were not pasted.");
    // the cells of the block that are written: all of it, or without those a paste that skips blanks leaves as they are
    std::vector<CellRange> keep;
    const bool skipSome = keptBlocks(clip, o, blockRows, blockCols, &keep);
    const quint64 tiles = quint64(shape.tilesRows) * shape.tilesCols;
    auto putBlock = [&](quint32 tr_, quint32 tc, quint32 r1, quint32 r2, quint32 c1, quint32 c2, QVector<CellRange> *to) { blockOnSheet(shape, target, blockRows, blockCols, tr_, tc, r1, r2, c1, c2, to); };
    // the cells the paste wrote, as ranges (the rows a filter hides are not among them)
    QVector<CellRange> written;
    if (!skipSome) {
        written = shownRuns(shape, target);
    } else {
        if (quint64(keep.size()) * tiles > kMostRulePasteWork) {
            *problem += tooMany;
            return out;
        }
        for (quint32 tc = 0; tc < shape.tilesCols; ++tc)
            for (quint32 tr_ = 0; tr_ < shape.tilesRows; ++tr_)
                for (const CellRange &k : keep) putBlock(tr_, tc, k.row1, k.row2, k.col1, k.col2, &written);
    }
    // the rules of the copy that can be followed here (one that reads another sheet of another workbook cannot), and what following them costs
    std::vector<const ClipRule *> follow;
    bool unfollowed = false;
    {
        quint64 work = quint64(written.size()) * (quint64(now.size()) + 1);
        qint64 chars = 0;
        for (const ClipRule &cr : clip.rules) {
            if (!same && (cr.rule.formula1.contains(QLatin1Char('!')) || cr.rule.formula2.contains(QLatin1Char('!')))) {
                unfollowed = true;
                continue;
            }
            follow.push_back(&cr);
            chars += cr.rule.formula1.size() + cr.rule.formula2.size();
            for (const CellRange &p : cr.rule.ranges) work += (quint64(p.row2 - p.row1) + 1) * tiles * (skipSome ? keep.size() : 1);
        }
        if (work > kMostRulePasteWork || chars > kMostRuleFormulaChars) {
            *problem += tooMany;
            return out;
        }
    }
    if (lockOnly) return rulesMayChangeOn(sheet, written);
    QVector<Validation> rules = withRulesOff(now, written);
    // each rule of the copy makes ONE rule: its places in every tile, joined where they are next to each other (what its formulas read is followed once, to its first cell)
    for (const ClipRule *cr : follow) {
        Validation v = cr->rule;
        v.ranges.clear();
        for (quint32 tc = 0; tc < shape.tilesCols; ++tc) {
            QVector<CellRange> strip;   // (the repeats down one column of tiles are joined first, then that column to the one before)
            for (quint32 tr_ = 0; tr_ < shape.tilesRows; ++tr_)
                for (const CellRange &p : cr->rule.ranges) {
                    // the place in the block that is pasted: turned when the paste is
                    const quint32 pr1 = o.transpose ? p.col1 : p.row1, pr2 = o.transpose ? p.col2 : p.row2, pc1 = o.transpose ? p.row1 : p.col1, pc2 = o.transpose ? p.row2 : p.col2;
                    if (!skipSome) putBlock(tr_, tc, pr1, pr2, pc1, pc2, &strip);
                    else
                        for (const CellRange &k : keep) {
                            const quint32 r1 = std::max(pr1, k.row1), r2 = std::min(pr2, k.row2), c1 = std::max(pc1, k.col1), c2 = std::min(pc2, k.col2);
                            if (r1 <= r2 && c1 <= c2) putBlock(tr_, tc, r1, r2, c1, c2, &strip);
                        }
                }
            for (const CellRange &r : std::as_const(strip)) addJoinedRange(&v.ranges, r);
        }
        if (v.ranges.isEmpty()) continue;
        // the formulas are written for the first cell of the first range: they move with it. What they read can be followed only on the sheet they are for.
        const qint64 dRow = qint64(v.ranges.front().row1) - qint64(cr->anchorRow), dCol = qint64(v.ranges.front().col1) - qint64(cr->anchorCol);
        bool canFollow = true;
        for (QString *f : {&v.formula1, &v.formula2}) {
            if (f->isEmpty()) continue;
            if (dRow == 0 && dCol == 0 && !o.transpose) continue;
            bool changed = false;
            const QString moved = offsetFormula(*f, dRow != 0 || dCol != 0 ? int(dRow) : 1, dRow != 0 || dCol != 0 ? int(dCol) : 1, &changed);   // (and whether it reads a cell by a relative reference)
            if (o.transpose && changed) canFollow = false;
            else if (dRow != 0 || dCol != 0) {
                if (moved.contains(QLatin1String("#REF!")) && !f->contains(QLatin1String("#REF!"))) canFollow = false;
                else *f = moved;
            }
        }
        if (!canFollow) {
            unfollowed = true;
            continue;
        }
        for (const Validation &piece : fittedRule(v)) rules.push_back(piece);   // (a file keeps only so many ranges of one rule)
    }
    if (unfollowed) *problem += tr("Some rules for what may be entered were not pasted, because they read other cells that could not be followed to the new place (on another sheet or in another workbook, turned around, or past the edge of the sheet).");
    if (clip.rulesLeftOut) *problem += (problem->isEmpty() ? QString() : QStringLiteral(" ")) + tr("Some rules for what may be entered were left out, because the copy held more of them, or covered more cells, than JeffCrunch pastes.");
    if (sameRuleLists(now, rules)) return out;
    // (a locked cell's rule is changed no more than its contents are)
    const Outcome unlocked = lockBefore ? *lockBefore : rulesMayChangeOn(sheet, written);
    if (!unlocked.ok) {
        out.ok = false;
        out.problem = unlocked.problem;
        return out;
    }
    const Outcome set = setValidations(sheet, rules, tr("Pasting"));
    if (!set.ok) {
        out.ok = false;
        out.problem = set.problem;
    }
    return out;
}

// The cells go, and the rules for what may be entered that cover them go with them (those the cells they land on had are gone, and those the cells left behind are no more), as one step of Undo. The
// rules that lie wholly over the cells are moved by the move itself; those that cover more are cut at the edge of the block, and the part over the block is put again where the block lands, as a paste
// puts it (so that a rule's formula, relative to its first cell, goes with it).
EditSession::Outcome EditSession::moveCells(int sheet, const CellRange &source, int toSheet, quint32 toRow, quint32 toCol)
{
    const StructEdit edit = StructEdit::move(sheet, source, toSheet, toRow, toCol);
    const int sheets = m_book && m_book->calc ? m_book->calc->sheetCount() : 0;
    if (!source.valid || sheet < 0 || sheet >= sheets || toSheet < 0 || toSheet >= sheets) return structure(edit, tr("Moving cells"));
    const quint64 rows = quint64(source.row2) - source.row1 + 1, cols = quint64(source.col2) - source.col1 + 1;
    if (rows * cols > quint64(kMaxCellsPerEdit) || quint64(toRow) + rows > kMaxRows || quint64(toCol) + cols > kMaxColumns) return structure(edit, tr("Moving cells"));
    ClipData rules;
    rules.token = m_token;
    rules.sheet = sheet;
    rules.source = source;
    rules.rows = quint32(rows);
    rules.cols = quint32(cols);
    clipRulesOf(validationsOf(sheet), source, source.row2, source.col2, [](quint32) { return false; }, [&](quint32 row) { return row - source.row1; }, &rules);
    CellRange dest;
    dest.valid = true;
    dest.row1 = toRow;
    dest.row2 = toRow + quint32(rows) - 1;
    dest.col1 = toCol;
    dest.col2 = toCol + quint32(cols) - 1;
    auto covers = [](const QVector<Validation> &list, const CellRange &r) {
        for (const Validation &v : list)
            for (const CellRange &x : v.ranges)
                if (x.valid && x.row1 <= r.row2 && x.row2 >= r.row1 && x.col1 <= r.col2 && x.col2 >= r.col1) return true;
        return false;
    };
    if (rules.rules.empty() && !covers(validationsOf(sheet), source) && !covers(validationsOf(toSheet), dest)) return structure(edit, tr("Moving cells"));
    const bool nested = m_pairing;   // (the move is the second part of one that makes room: its caller's step holds it, and takes it back if it fails)
    const int start = m_undo.index();
    if (!nested) m_undo.beginMacro(tr("Moving cells"));
    Outcome done = structure(edit, tr("Moving cells"));
    if (done.ok) {
        QString told;
        bool failed = false;
        const QVector<Validation> before = validationsOf(sheet);
        const QVector<Validation> cleared = withRuleOn(before, source, std::nullopt);
        if (!sameRuleLists(before, cleared)) {
            const Outcome r = setValidations(sheet, cleared, tr("Moving cells"));
            if (!r.ok) {
                failed = true;
                told = tr("The cells were pasted, but not their rules for what may be entered. %1").arg(r.problem);
            }
        }
        if (!failed) {
            QString problem;
            PasteOptions o;
            o.what = PasteOptions::What::Validation;
            const Outcome r = pasteRules(toSheet, dest, rules, o, rules.rows, rules.cols, &problem);
            told = problem;
            if (!r.ok) told = (told.isEmpty() ? QString() : told + QLatin1Char(' ')) + tr("The cells were pasted, but not their rules for what may be entered. %1").arg(r.problem);
        }
        done.problem = told;
    }
    if (!nested) {
        m_undo.endMacro();
        if (!done.ok) {
            // (what was done is taken back, and nothing is left to redo: see pairedWithRoom)
            if (m_undo.index() > start) m_undo.undo();
            auto *nothing = new QUndoCommand;
            nothing->setObsolete(true);
            m_undo.push(nothing);
        }
    }
    return done;
}

EditSession::Outcome EditSession::moveCellsInserting(int sheet, const CellRange &source, quint32 toRow, quint32 toCol, bool shiftDown)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    if (!source.valid || sheet < 0) return refuse(tr("There is nothing to move."));
    const quint32 rows = source.row2 - source.row1 + 1, cols = source.col2 - source.col1 + 1;
    if (qint64(toRow) + rows > jp::office::sheet::kMaxRows || qint64(toCol) + cols > jp::office::sheet::kMaxColumns) return refuse(tr("That would put cells outside the sheet."));
    CellRange target = source;
    target.row1 = toRow;
    target.row2 = toRow + rows - 1;
    target.col1 = toCol;
    target.col2 = toCol + cols - 1;
    // where the block is once room is made: cells below (or right of) the place, in the columns (rows) of the block, move by its size
    CellRange from = source;
    if (shiftDown) {
        const bool sameColumns = source.col1 == target.col1 && source.col2 == target.col2;
        if (sameColumns && source.row2 >= target.row1) {
            if (source.row1 < target.row1) return refuse(tr("Cells can't be inserted into themselves. Drag them somewhere else."));
            from.row1 += rows;
            from.row2 += rows;
        } else if (!sameColumns && source.col1 <= target.col2 && source.col2 >= target.col1 && source.row2 >= target.row1) {
            return refuse(tr("Cells can't be inserted into themselves. Drag them somewhere else."));
        }
    } else {
        const bool sameRows = source.row1 == target.row1 && source.row2 == target.row2;
        if (sameRows && source.col2 >= target.col1) {
            if (source.col1 < target.col1) return refuse(tr("Cells can't be inserted into themselves. Drag them somewhere else."));
            from.col1 += cols;
            from.col2 += cols;
        } else if (!sameRows && source.row1 <= target.row2 && source.row2 >= target.row1 && source.col2 >= target.col1) {
            return refuse(tr("Cells can't be inserted into themselves. Drag them somewhere else."));
        }
    }
    QString why;
    // (the part that makes room is asked about first, as the sheet stands: a refusal leaves nothing done. The move is asked about when its turn comes, as the sheet stands after the room is made,
    // since cells that are to shift away are not in its way; if it is refused then, the room is taken back)
    const StructEdit insert = shiftDown ? StructEdit::insertCellsDown(sheet, target) : StructEdit::insertCellsRight(sheet, target);
    if (!canMove(insert, &why)) return refuse(why);
    const StructEdit moveEdit = StructEdit::move(sheet, source, sheet, toRow, toCol);
    return pairedWithRoom(insert, &moveEdit, [&] { return moveCells(sheet, from, sheet, toRow, toCol); }, tr("Moving cells"));
}

EditSession::Outcome EditSession::insertCellsPasting(int sheet, quint32 row, quint32 col, const ClipData &clip, bool shiftDown, const PasteOptions &options)
{
    Outcome out;
    auto refuse = [&](const QString &why) {
        out.ok = false;
        out.problem = why;
        return out;
    };
    if (!clip.valid() || sheet < 0) return refuse(tr("There is nothing to paste."));
    if (qint64(row) + clip.rows > jp::office::sheet::kMaxRows || qint64(col) + clip.cols > jp::office::sheet::kMaxColumns) return refuse(tr("That would put cells outside the sheet."));
    // The room is as tall as what the paste will write: a paste passes over the rows a filter hides (the rows that show take the block one after another), so the room holds those rows too, and
    // ends at the row of the block's last cell. (Rows hidden by hand are not passed over by a paste, so they count as any row, as in a plain Insert.)
    const std::vector<quint32> hiddenRows = hiddenRowsIn(sheet, row, std::min<quint64>(kMaxRows - 1, quint64(row) + clip.rows - 1 + qint64(clip.rows) * 4 + 1000000));
    quint64 lastRow = row;
    {
        quint32 written = 0;
        size_t skip = 0;
        for (quint64 r = row; r < kMaxRows; ++r) {
            while (skip < hiddenRows.size() && hiddenRows[skip] < r) ++skip;
            if (skip < hiddenRows.size() && hiddenRows[skip] == r) continue;
            lastRow = r;
            if (++written == clip.rows) break;
        }
        if (written < clip.rows) return refuse(tr("That would go past the edge of the sheet. Select a cell nearer its start."));
    }
    CellRange target;
    target.valid = true;
    target.row1 = row;
    target.col1 = col;
    target.row2 = quint32(lastRow);
    target.col2 = col + clip.cols - 1;
    QString why;
    const StructEdit insert = shiftDown ? StructEdit::insertCellsDown(sheet, target) : StructEdit::insertCellsRight(sheet, target);
    if (!canMove(insert, &why)) return refuse(why);
    Outcome pasted;
    out = pairedWithRoom(insert, nullptr, [&] {
        pasted = paste(sheet, target, clip, options);
        return pasted;
    }, tr("Inserting cells"));
    if (out.ok) {
        out.range = pasted.range;
        out.problem = pasted.problem;   // (done, but something was left out: said as a paste says it)
    }
    return out;
}

// Room made for something that goes in it, and that put in: one step. The question about what Undo can hold is asked once for what the room holds (and `alsoHeld`, if the second part holds
// something as well), before either is done, and the history is let go of after both. If the second part is refused, the room is taken back and nothing is left to redo.
EditSession::Outcome EditSession::pairedWithRoom(const StructEdit &room, const StructEdit *alsoHeld, const std::function<Outcome()> &second, const QString &macroText)
{
    Outcome out;
    bool big = false;
    {
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (!hold) {
            out.ok = false;
            out.problem = tr("The workbook is busy. Try again in a moment.");
            return out;
        }
        const qint64 limit = m_undoByteLimit;
        big = hold->calculation()->estimateUndoBytes(room, limit + 1) + (alsoHeld ? hold->calculation()->estimateUndoBytes(*alsoHeld, limit + 1) : 0) > limit;
    }
    if (big && !m_bigStepAllowed) {
        out.ok = false;
        out.confirm = true;
        out.problem = tr("This can't be undone, and neither can what you did before it. Do you want to go on?");
        return out;
    }
    m_bigStepAllowed = false;
    const int start = m_undo.index();
    m_pairing = true;
    m_undo.beginMacro(macroText);
    Outcome done = structure(room, tr("Inserting cells"));
    if (done.ok && m_betweenStepsHook) m_betweenStepsHook();
    if (done.ok) done = second();
    m_undo.endMacro();
    m_pairing = false;
    if (!done.ok) {
        // (what was done is taken back; then an obsolete command with nothing in it is pushed, which drops the undone macro from the stack and is not kept itself, so there is nothing to redo)
        if (m_undo.index() > start) m_undo.undo();
        auto *nothing = new QUndoCommand;
        nothing->setObsolete(true);
        m_undo.push(nothing);
        out.ok = false;
        out.problem = done.problem;
        return out;
    }
    // (what both parts hold is let go of with the steps before, as for one step that is too big)
    if (big) forgetStepsDone();
    out.problem = done.problem;   // (what the second part had to tell)
    return out;
}

// The threads of comments of a clip put on the target, tiled as the cells are: each is made again as a thread of its own (new ids for its comments, the people as they were). A cell that has a
// thread with more comments than are read keeps it, and a sheet whose notes can't be changed gets none; nothing here refuses the paste.
QString EditSession::pasteThreads(int sheet, const CellRange &target, const ClipData &clip, quint32 blockRows, quint32 blockCols)
{
    if (clip.threads.empty() || blockRows == 0 || blockCols == 0 || !canEditNotes(sheet)) return QString();
    const jp::office::sheet::Sheet &model = m_book->calc->sheet(sheet);
    if (model.isProtected && model.protection.objects) return QString();
    const quint32 targetRows = target.row2 - target.row1 + 1, targetCols = target.col2 - target.col1 + 1;
    quint32 tilesRows = 1, tilesCols = 1;
    if (targetRows >= blockRows && targetCols >= blockCols && targetRows % blockRows == 0 && targetCols % blockCols == 0) {
        tilesRows = targetRows / blockRows;
        tilesCols = targetCols / blockCols;
    }
    std::vector<SideEdit::Note> changes;
    qint64 count = qint64(m_anchors.notes(sheet).size());
    qint64 total = threadCommentsIn(m_anchors);
    bool stopped = false;
    for (quint32 tr_ = 0; tr_ < tilesRows; ++tr_)
        for (quint32 tc = 0; tc < tilesCols; ++tc)
            for (const ClipThread &t : clip.threads) {
                const quint32 row = target.row1 + tr_ * blockRows + t.dRow, col = target.col1 + tc * blockCols + t.dCol;
                if (row >= kMaxRows || col >= kMaxColumns || t.comments.empty()) continue;
                const NoteInfo *was = m_anchors.noteAt(sheet, row, col);
                if (was && was->threadCut) continue;
                if (!was && ++count > jp::office::sheet::kMaxNotes) {
                    stopped = true;
                    goto finish;
                }
                if (total + qint64(t.comments.size()) > bookCommentCap()) {
                    stopped = true;
                    goto finish;
                }
                total += qint64(t.comments.size());
                jp::office::sheet::ThreadList list;
                for (const ClipThreadComment &c : t.comments) {
                    jp::office::sheet::ThreadComment k;
                    k.id = jp::office::sheet::newThreadId();
                    k.parentId = c.parent >= 0 && size_t(c.parent) < list.size() ? list[size_t(c.parent)].id : QString();
                    k.personId = c.personId;
                    k.author = c.author;
                    k.userId = c.userId;
                    k.providerId = c.providerId;
                    k.time = c.time;
                    k.text = c.text;
                    k.done = c.done;
                    list.push_back(std::move(k));
                }
                NoteInfo now;
                now.shown = t.shown;
                now.threaded = true;
                now.threadEdited = true;
                now.text = jp::office::sheet::threadWords(list);
                now.thread = std::make_shared<const jp::office::sheet::ThreadList>(std::move(list));
                SideEdit::Note n;
                n.row = row;
                n.col = col;
                if (was) n.before = *was;
                n.after = std::move(now);
                changes.push_back(std::move(n));
            }
finish:
    pushNoteChanges(sheet, std::move(changes), tr("Pasting"));
    return stopped ? tr("%1 The threads that are left were not pasted.").arg(bookCapText()) : QString();
}

} // namespace jp::crunch
