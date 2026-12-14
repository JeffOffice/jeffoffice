// Rows, columns, and cells inserted and deleted in an open workbook: the model does the work (Calculation::applyEdit), and this keeps what the session holds by cell in step with it: the
// values in the window's store, the marks of what changed since the file was read, the tables, and the list of edits the file will be made from. See EditSession::insertRows.
#include "sheetedit/editsession.h"

#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QXmlStreamReader>

#include <algorithm>
#include <map>

namespace jp::crunch {

using namespace jp::office;
using namespace jp::office::sheet;
using jp::calc::Value;
using jp::grid::ValueStore;

StructChange::~StructChange()
{
    if (!drops || record.lines.edit.runs.empty()) return;
    Calculation::EditRecord kept;
    kept.edit = edit;
    kept.sheet = edit.sheet;
    kept.dormant = record.dormant;
    kept.lines = std::move(record.lines);
    std::lock_guard<std::mutex> guard(drops->lock);
    drops->records.push_back(std::move(kept));
}

void EditSession::letGoOfLines(Calculation *calc)
{
    std::vector<Calculation::EditRecord> list;
    {
        std::lock_guard<std::mutex> guard(m_lineDrops->lock);
        list.swap(m_lineDrops->records);
    }
    // (the newest first: the ids an insert took are given back when it is the last to have taken any)
    std::sort(list.begin(), list.end(), [](const Calculation::EditRecord &a, const Calculation::EditRecord &b) { return a.lines.edit.after > b.lines.edit.after; });
    // (the cells those steps could bring back are gone, and the ids they took may be given again: a mark on an id that nothing can name is let go of first; a record that holds no id has nothing to sweep)
    struct Released {
        int sheet;
        bool rows;
        std::vector<jp::calc::IdRun> runs;
    };
    std::vector<Released> released;
    for (Calculation::EditRecord &r : list) {
        const bool rows = r.edit.kind == StructEdit::Kind::InsertRows || r.edit.kind == StructEdit::Kind::DeleteRows;
        Released got{r.edit.sheet, rows, r.lines.edit.runs};
        got.runs.insert(got.runs.end(), r.lines.edit.pushed.begin(), r.lines.edit.pushed.end());
        got.runs.insert(got.runs.end(), r.lines.refill.runs.begin(), r.lines.refill.runs.end());
        // (the cells of a delete that kept them, and the nodes of their formulas, are let go of in slices when the window is idle, and the marks on them then)
        const bool later = r.dormant && r.lines.made;
        calc->forgetLinesLater(&r);
        if (!got.runs.empty() && !later) released.push_back(std::move(got));
    }
    for (const Released &g : released) sweepMarks(g.sheet, g.rows, g.runs);
    if (calc->purgePending()) schedulePurge();
}

void EditSession::schedulePurge()
{
    if (!m_purgeTimer.isActive()) m_purgeTimer.start();
}

// One slice of the purge, with the worker held back: the values the window holds for the formulas it let go of go too, and the marks on lines that are gone.
bool EditSession::purgeSliceHeld(Calculation *calc, qint64 budget, bool *dropped)
{
    Calculation::PurgeStep step;
    if (!calc->purgeSome(budget, &step)) return false;
    if (step.sheet >= 0 && !step.formulaCells.empty()) {
        m_values->erase(step.sheet, step.formulaCells);
        if (dropped) *dropped = true;
    }
    if (step.finished && step.sheet >= 0) sweepMarks(step.sheet, step.rows, step.runs);
    return calc->purgePending();
}

bool EditSession::purgeSome(qint64 budget)
{
    bool dropped = false, more = false;
    {
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (!hold) return false;
        letGoOfLines(hold->calculation());   // (the records of the steps that were forgotten since)
        more = purgeSliceHeld(hold->calculation(), budget, &dropped);
        if (dropped) hold->changed();   // (nodes were dropped: the worker goes on from where it was)
    }
    if (dropped) m_loader->settle();   // (in the in-thread mode what that made is worked out and told before this returns, as after any change; nothing with a worker)
    return more;
}

qint64 EditSession::purgeWaiting() const
{
    return m_book && m_book->calc ? m_book->calc->purgeWaiting() : 0;
}

void EditSession::setLineLimitsForTest(int sheet, const jp::calc::LineLimits &rows, const jp::calc::LineLimits &cols)
{
    if (std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold()) hold->calculation()->setLineLimitsForTest(sheet, rows, cols);
}

void EditSession::compactLinesFor(const StructEdit &edit)
{
    using K = StructEdit::Kind;
    const bool rows = edit.kind == K::InsertRows || edit.kind == K::DeleteRows;
    if (!rows && edit.kind != K::InsertColumns && edit.kind != K::DeleteColumns) return;
    {
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (!hold) return;
        letGoOfLines(hold->calculation());
        // (a session with no loop of its own to purge in slices: each edit of lines lets go of some of what waits, so that what forgotten steps held stays bounded)
        bool dropped = false;
        purgeSliceHeld(hold->calculation(), 4 * kPurgeSliceCells, &dropped);
        if (dropped) hold->changed();
        if (!hold->calculation()->linesNeedCompaction(edit)) return;
    }
    forgetLineSteps(edit.sheet, rows);
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    if (!hold) return;
    letGoOfLines(hold->calculation());
    // (the order is about to be numbered again: the dead cells that wait to be let go of go first)
    {
        bool dropped = false;
        while (purgeSliceHeld(hold->calculation(), qint64(1) << 40, &dropped)) {}
        if (dropped) hold->changed();
    }
    std::vector<jp::calc::LineMapCore::Renumber> table;
    if (!hold->calculation()->compactLines(edit.sheet, rows, &table) || table.empty()) return;
    m_fileOrderLost = true;   // (the ids are numbered by the places they are at: the text of a formula is the file's no more, as far as the ids can tell)
    // (what is held by the ids of the order's lines is renumbered with them: the window's values, and the marks)
    std::vector<ValueStore::Renumbering> renumbering;
    for (const jp::calc::LineMapCore::Renumber &r : table) renumbering.push_back({r.oldFirst, r.count, r.newFirst});
    m_values->renumber(edit.sheet, rows, renumbering);
    renumberMarks(edit.sheet, rows, table);
    hold->changed();   // (the formulas are worked out again, and told by the new ids)
}

qint64 StructChange::bytes() const
{
    qint64 n = qint64(sizeof(*this));
    // (the change to the order of the lines: a few runs, never a cell)
    for (const auto *runs : {&record.lines.edit.runs, &record.lines.edit.pushed, &record.lines.refill.runs, &record.lines.refill.pushed}) n += qint64(runs->size()) * qint64(sizeof(jp::calc::IdRun));
    for (const Calculation::EditRecord::GoneCell &g : record.gone) n += qint64(sizeof(g)) + contentBytes(g.content);
    for (const Calculation::EditRecord::FormulaWas &w : record.was) n += qint64(sizeof(w)) + qint64(w.text.size()) * 2;
    // (the formulas as they were held, in ids: the texts of a family are shared, but each entry is counted whole, as the record's other texts are)
    for (const Calculation::EditRecord::HeldText &h : record.goneHeld) n += qint64(sizeof(h)) + qint64(h.text.size()) * 2;
    for (const Calculation::EditRecord::HeldText &h : record.wasHeld) n += qint64(sizeof(h)) + qint64(h.text.size()) * 2;
    n += qint64(record.renumberEpochs.size()) * qint64(sizeof(quint32));
    n += qint64(record.ranges.size() + record.merges.size()) * qint64(sizeof(CellRange));
    n += qint64(record.columns.size()) * qint64(sizeof(ColumnSpan)) + qint64(record.rowSpecs.size()) * qint64(sizeof(RowSpec));
    n += qint64(record.autoFilter.columns.size()) * 64;
    // (the cells a delete left dead stay in the store, with the value the window holds for a formula in them, until the step is forgotten: 24 bytes of cell and as many of value)
    n += record.deadCells * Calculation::kUndoBytesPerDeadCell;
    for (const auto &name : record.names) n += qint64(name.first.size() + name.second.size()) * 2;
    n += qint64(record.rewritten.size()) * qint64(sizeof(Calculation::EditRecord::Place));
    n += qint64(touchedGone.size() + touchedAdded.size()) * 8 + qint64(tables.size()) * qint64(sizeof(TablePlace));
    for (const TablePlace &p : tables)
        if (p.whole) n += tableBytes(*p.whole);
    n += qint64(resultsGone.size() + engineGone.size() + fileGone.size() + keptGone.size()) * qint64(sizeof(std::pair<quint64, Value>));
    if (anchors) n += anchors->bytes();   // (the notes and links it moved or took away)
    return n;
}

bool EditSession::canMove(const StructEdit &edit, QString *why) const
{
    if (!canEdit(why) || !canEditSheet(edit.sheet, why)) return false;
    if (edit.kind == StructEdit::Kind::Move && !canEditSheet(edit.toSheet, why)) return false;
    {
        const std::shared_ptr<void> held = holdForReads();   // (it may tell the graph what was left for later: the worker's)
        if (!m_book->calc->canApply(edit, why)) return false;
    }
    // a pivot table is at the cells where the file says: an edit that moves the cells round it moves it whole (above or left of the edit, or below or right of it), and one that would cut through it,
    // take part of it away, or cover it is refused, with nothing done (the table is not changed in pieces)
    using K = StructEdit::Kind;
    {
        const PivotBook &pb = m_book->book->pivots();
        for (const int sheet : {edit.sheet, edit.kind == K::Move ? edit.toSheet : edit.sheet})
            for (int i : pb.tablesOn(sheet)) {
                if (m_movingPivot && edit.kind == K::Move) continue;   // (Move Pivot Table moves the cells, then draws the table where they went)
                if (pb.effectOf(edit, i) != PivotBook::EditEffect::Cuts) continue;
                if (why) *why = tr("That would cut through a pivot table, or push it off the sheet, and a pivot table can't be changed in pieces. Use rows or columns beside it, or move the pivot table first.");
                return false;
            }
    }
    return m_book->book->tablesAllow(edit, why);
}

EditSession::Outcome EditSession::structure(const StructEdit &edit, const QString &text)
{
    Outcome out;
    QString why;
    // (every check that can refuse the edit comes first: putting the order back to one run lets go of the Undo steps of the sheet's rows or columns, which a refusal must not cost)
    if (!canMove(edit, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    compactLinesFor(edit);
    // (an order that has as many runs or ids as it may, and could not be put back to one run: the edit is refused in words, with nothing done)
    {
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (hold) why = hold->calculation()->linesRefusal(edit);
        if (!why.isEmpty()) {
            out.ok = false;
            out.problem = why;
            return out;
        }
    }
    // a step that would hold more than Undo can is asked about first (what it deletes or writes over, and what it writes again, are kept to undo it)
    bool big = false;
    if (!m_pairing) {   // (the two parts of a move that makes room are asked about together, by their caller)
        // (the graph is asked how many formulas read what moves, with the worker held back: it works in the graph)
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        if (!hold) {
            out.ok = false;
            out.problem = tr("The workbook is busy. Try again in a moment.");
            return out;
        }
        // (the estimate is of what the step will hold, at the figures StructChange::bytes counts it at: in the id frame a delete of rows or columns holds its dead cells at 48 bytes, not copies at 320)
        big = hold->calculation()->estimateUndoBytes(edit, m_undoByteLimit + 1) > m_undoByteLimit;
    }
    if (big && !m_bigStepAllowed) {
        out.ok = false;
        out.confirm = true;
        out.problem = tr("This can't be undone, and neither can what you did before it. Do you want to go on?");
        return out;
    }
    if (!m_pairing) m_bigStepAllowed = false;
    Step step;
    step.structure = std::make_shared<StructChange>();
    step.structure->drops = m_lineDrops;
    step.structure->edit = edit;
    // the edit ranges of the sheet's protection move with the lines (a step of its own part, so that Undo brings back the ranges that were cut or taken out)
    if (edit.kind != StructEdit::Kind::Move && edit.kind != StructEdit::Kind::Offset && m_book && m_book->calc && edit.sheet >= 0 && edit.sheet < m_book->calc->sheetCount()
        && !m_book->calc->sheet(edit.sheet).protection.editRanges.isEmpty()) {
        ProtectEdit pe;
        pe.sheet = edit.sheet;
        pe.sheetBefore = m_book->calc->sheet(edit.sheet).protection;
        pe.sheetAfter = pe.sheetBefore;
        pe.sheetAfter.editRanges.clear();
        for (jp::office::sheet::EditRange r : pe.sheetBefore.editRanges) {
            r.sqref = jp::office::sheet::editRangeAfterEdit(r.sqref, edit.sheet, edit);
            if (!r.sqref.isEmpty()) pe.sheetAfter.editRanges.append(r);
        }
        if (!(pe.sheetAfter == pe.sheetBefore)) step.protections.push_back(std::move(pe));
    }
    pushNoGrowth(std::move(step), text);
    if (big) {
        // (it is done, and what it holds is let go of with the steps before it: it is not kept, and Undo does not go back over it)
        forgetStepsDone();
    }
    return out;
}

EditSession::Outcome EditSession::insertRows(int sheet, quint32 first, quint32 count)
{
    return insertAmongTable(sheet, true, first, count, StructEdit::insertRows(sheet, first, count), count == 1 ? tr("Inserting a row") : tr("Inserting rows"));
}

// The rows or columns put in, and what a table among whose cells they are puts in them (its formulas, the names of its columns): two steps of Undo, the insert and the fill. A fill the size limit would refuse
// refuses the whole insert, so a table is never left spanning cells that were not filled; one refused past that check (it cannot be) is told in `problem`, with `ok` still true.
EditSession::Outcome EditSession::insertAmongTable(int sheet, bool rows, quint32 first, quint32 count, const StructEdit &edit, const QString &text)
{
    qint64 cells = 0, formulas = 0;
    const bool fills = tableInsertFills(sheet, rows, first, count, &cells, &formulas);
    if (fills && refuseGrowth(cells, formulas)) {
        Outcome refused;
        refused.ok = false;
        refused.problem = m_growthRefusal;
        return refused;
    }
    Outcome out = structure(edit, text);
    if (out.ok && !out.confirm && !fillTableAfterInsert(sheet, rows, first, count)) out.problem = m_growthRefusal;
    return out;
}

EditSession::Outcome EditSession::deleteRows(int sheet, quint32 first, quint32 count)
{
    return structure(StructEdit::deleteRows(sheet, first, count), count == 1 ? tr("Deleting a row") : tr("Deleting rows"));
}

EditSession::Outcome EditSession::insertColumns(int sheet, quint32 first, quint32 count)
{
    return insertAmongTable(sheet, false, first, count, StructEdit::insertColumns(sheet, first, count), count == 1 ? tr("Inserting a column") : tr("Inserting columns"));
}

EditSession::Outcome EditSession::deleteColumns(int sheet, quint32 first, quint32 count)
{
    return structure(StructEdit::deleteColumns(sheet, first, count), count == 1 ? tr("Deleting a column") : tr("Deleting columns"));
}

EditSession::Outcome EditSession::insertCells(int sheet, const CellRange &block, bool shiftDown)
{
    return structure(shiftDown ? StructEdit::insertCellsDown(sheet, block) : StructEdit::insertCellsRight(sheet, block), tr("Inserting cells"));
}

EditSession::Outcome EditSession::deleteCells(int sheet, const CellRange &block, bool shiftUp)
{
    return structure(shiftUp ? StructEdit::deleteCellsUp(sheet, block) : StructEdit::deleteCellsLeft(sheet, block), tr("Deleting cells"));
}

namespace {

using K = StructEdit::Kind;

// Whole rows or whole columns: the edits that move no cell (the order of the sheet's rows or columns changes, and what is held by the ids of its rows and columns stays where it is).
bool wholeLines(const StructEdit &e) { return e.kind == K::InsertRows || e.kind == K::DeleteRows || e.kind == K::InsertColumns || e.kind == K::DeleteColumns; }

// Where the key of a cell is after the edit of cells (shifted one by one: they are given new ids as they go): false if it is gone.
bool movedKey(const Calculation &calc, const StructEdit &e, quint64 key, quint64 *now)
{
    int sheet = int(key >> 40);
    const CellStore &was = calc.sheet(sheet).cells;
    quint32 row = was.rowPlaceOf(quint32((key >> 16) & 0xFFFFFF)), col = was.colPlaceOf(quint32(key & 0xFFFF));
    if (row == CellStore::kNoLine || col == CellStore::kNoLine) {
        *now = key;   // (a cell in a row or column that is deleted is not moved by cells shifted)
        return true;
    }
    const RefFate fate = adjustCell(e, &sheet, &row, &col);
    if (fate == RefFate::Gone) return false;
    const CellStore &after = calc.sheet(sheet).cells;
    const quint32 rowId = after.rowIdAt(row), colId = after.colIdAt(col);
    if (rowId == CellStore::kNoLine || colId == CellStore::kNoLine) return false;
    *now = EditSession::keyOf(sheet, rowId, colId);
    return true;
}

bool mayMove(const StructEdit &e, quint64 key)
{
    const int sheet = int(key >> 40);
    return sheet == e.sheet || (e.kind == StructEdit::Kind::Move && sheet == e.toSheet);
}

// The marks of cells (a set) after the edit; the keys of those that are gone are given back.
void followSet(const Calculation &calc, KeySet *marks, const StructEdit &e, std::vector<quint64> *gone)
{
    std::vector<quint64> moved;
    for (const quint64 key : marks->keys()) {
        if (!mayMove(e, key)) continue;
        quint64 now = 0;
        if (!movedKey(calc, e, key, &now)) {
            if (gone) gone->push_back(key);
            marks->erase(key);
        } else if (now != key) {
            moved.push_back(now);
            marks->erase(key);
        }
    }
    for (const quint64 key : moved) marks->insert(key);
}

// And the results kept by cell.
void followMap(const Calculation &calc, ResultMap *results, const StructEdit &e, std::vector<std::pair<quint64, Value>> *gone)
{
    std::vector<std::pair<quint64, Value>> moved;
    for (auto it = results->begin(); it != results->end();) {
        if (!mayMove(e, it->first)) {
            ++it;
            continue;
        }
        quint64 now = 0;
        if (!movedKey(calc, e, it->first, &now)) {
            if (gone) gone->push_back(*it);
            it = results->erase(it);
        } else if (now != it->first) {
            moved.push_back({now, it->second});
            it = results->erase(it);
        } else {
            ++it;
        }
    }
    for (auto &entry : moved) results->set(entry.first, entry.second);
}

} // namespace

quint64 EditSession::markOf(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc || sheet < 0 || sheet >= m_book->calc->sheetCount()) return kNoKey;
    const CellStore &cells = m_book->calc->sheet(sheet).cells;
    const quint32 rowId = cells.rowIdAt(row), colId = cells.colIdAt(col);
    if (rowId == CellStore::kNoLine || colId == CellStore::kNoLine || rowId >= (quint32(1) << 24) || colId >= (quint32(1) << 16)) return kNoKey;
    return keyOf(sheet, rowId, colId);
}

bool EditSession::placeOfMark(quint64 key, int *sheet, quint32 *row, quint32 *col) const
{
    const int s = int(key >> 40);
    if (!m_book || !m_book->calc || s < 0 || s >= m_book->calc->sheetCount()) return false;
    const CellStore &cells = m_book->calc->sheet(s).cells;
    const quint32 r = cells.rowPlaceOf(quint32((key >> 16) & 0xFFFFFF)), c = cells.colPlaceOf(quint32(key & 0xFFFF));
    if (r == CellStore::kNoLine || c == CellStore::kNoLine) return false;
    *sheet = s;
    *row = r;
    *col = c;
    return true;
}

void EditSession::markTouched(int sheet, quint32 row, quint32 col)
{
    const quint64 key = markOf(sheet, row, col);
    if (key == kNoKey) return;
    m_touched.insert(key);
    m_formatKept.erase(key);   // (the cell is changed by more than its format: what the engine has for it is what is saved)
}

void EditSession::markFormatted(int sheet, quint32 row, quint32 col)
{
    const quint64 key = markOf(sheet, row, col);
    if (key == kNoKey) return;
    if (!m_touched.count(key) && m_formatKept.find(key) == m_formatKept.end()) {
        // (a formula the person has not touched keeps what the file holds for it; the format is written with that result, never with the error of a formula that was not worked out)
        Value file;
        const auto saved = m_fileResults.find(key);
        if (saved != m_fileResults.end()) m_formatKept.set(key, saved->second);
        else if (storedOf(sheet, quint32((key >> 16) & 0xFFFFFF), quint32(key & 0xFFFF), &file)) m_formatKept.set(key, file);
    }
    m_touched.insert(key);
}

void EditSession::sweepMarks(int sheet, bool rows, const std::vector<jp::calc::IdRun> &released)
{
    if (!m_book || !m_book->calc || sheet < 0 || sheet >= m_book->calc->sheetCount() || released.empty()) return;
    const CellStore &cells = m_book->calc->sheet(sheet).cells;
    // (only a mark on an id of a line the records let go of can have lost its line: the others are passed by with one look at the runs, and the id is asked about only then)
    auto gone = [&](quint64 key, bool useRow, bool useCol) {
        ++m_marksSwept;
        if (int(key >> 40) != sheet) return false;
        const bool byRow = rows ? useRow : false, byCol = !rows ? useCol : false;
        if (!byRow && !byCol) return false;
        const quint32 id = byRow ? quint32((key >> 16) & 0xFFFFFF) : quint32(key & 0xFFFF);
        bool inRuns = false;
        for (const jp::calc::IdRun &r : released) inRuns = inRuns || (id >= r.first && id - r.first < r.count);
        return inRuns && !(byRow ? cells.rowIdKnown(id) : cells.colIdKnown(id));
    };
    std::vector<quint64> dead;
    m_touched.forEach([&](quint64 key) {
        if (gone(key, true, true)) dead.push_back(key);
    });
    for (const quint64 key : dead) m_touched.erase(key);
    for (auto *map : {&m_results, &m_engineAtStart, &m_fileResults, &m_formatKept})
        for (auto it = map->begin(); it != map->end();) it = gone(it->first, true, true) ? map->erase(it) : std::next(it);
    for (auto it = m_columnsResized.begin(); it != m_columnsResized.end();) it = gone(*it, false, true) ? m_columnsResized.erase(it) : std::next(it);
    for (auto it = m_rowsResized.begin(); it != m_rowsResized.end();) it = gone(*it, true, false) ? m_rowsResized.erase(it) : std::next(it);
}

void EditSession::renumberMarks(int sheet, bool rows, const std::vector<jp::calc::LineMapCore::Renumber> &table)
{
    // (every key of the sheet has the id of its rows or columns made what the cells were given; a key whose line is not in the table is of a line that is gone)
    auto renumbered = [&](quint64 key, bool useRow, bool useCol, quint64 *now) {
        if (int(key >> 40) != sheet) {
            *now = key;
            return true;
        }
        quint32 row = quint32((key >> 16) & 0xFFFFFF), col = quint32(key & 0xFFFF);
        if (rows && useRow) {
            row = CellStore::renumberLine(table, row);
            if (row == CellStore::kNoLine) return false;
        } else if (!rows && useCol) {
            col = CellStore::renumberLine(table, col);
            if (col == CellStore::kNoLine) return false;
        }
        *now = keyOf(sheet, row, col);
        return true;
    };
    {
        KeySet kept;
        kept.reserve(m_touched.size());
        for (const quint64 key : m_touched.keys()) {
            quint64 now;
            if (renumbered(key, true, true, &now)) kept.insert(now);
        }
        m_touched.swap(kept);
    }
    for (auto *map : {&m_results, &m_engineAtStart, &m_fileResults, &m_formatKept}) {
        ResultMap kept;
        for (const auto entry : *map) {
            quint64 now;
            if (renumbered(entry.first, true, true, &now)) kept.set(now, entry.second);
        }
        map->swap(kept);
    }
    for (auto *set : {&m_columnsResized, &m_rowsResized}) {
        std::set<quint64> kept;
        for (const quint64 key : *set) {
            quint64 now;
            if (renumbered(key, set == &m_rowsResized, set == &m_columnsResized, &now)) kept.insert(now);
        }
        set->swap(kept);
    }
    // the ids that the steps' records hold: the cells they rewrote and deleted (`Place`, `GoneCell`, `ShiftedFormula`), for a step that is kept (an edit of the other axis, of cells, or of names) is
    // undone after this and follows its marks by them
    auto renumberId = [&](quint32 *id) {
        const quint32 now = CellStore::renumberLine(table, *id);
        *id = now;   // (kNoLine for a line that is gone: no cell is there to be found by it)
    };
    auto renumberPlaces = [&](std::vector<Calculation::EditRecord::Place> *places) {
        for (Calculation::EditRecord::Place &p : *places) {
            if (p.sheet != sheet) continue;
            renumberId(rows ? &p.rowId : &p.colId);
        }
    };
    eachStepData([&](Step *step) {
        for (SheetEdit &e : step->sheets) renumberPlaces(&e.rewrite.rewritten);
        for (NameEdit &e : step->names) renumberPlaces(&e.rewrite.rewritten);
    });
    // the steps' own keys (cells shifted by one step: what it deleted and marked, to put back if it is undone)
    eachStructChange([&](StructChange *sc) {
            renumberPlaces(&sc->record.rewritten);
            for (Calculation::EditRecord::GoneCell &g : sc->record.gone)
                if (g.sheet == sheet) renumberId(rows ? &g.rowId : &g.colId);
            if (sc->record.edit.sheet == sheet)
                for (Calculation::EditRecord::ShiftedFormula &m : sc->record.shifted) {
                    renumberId(rows ? &m.fromRowId : &m.fromColId);
                    renumberId(rows ? &m.toRowId : &m.toColId);
                }
            for (std::vector<quint64> *list : {&sc->touchedGone, &sc->touchedAdded}) {
                std::vector<quint64> kept;
                for (const quint64 key : *list) {
                    quint64 now;
                    if (renumbered(key, true, true, &now)) kept.push_back(now);
                }
                list->swap(kept);
            }
            for (std::vector<std::pair<quint64, Value>> *list : {&sc->resultsGone, &sc->engineGone, &sc->fileGone, &sc->keptGone}) {
                std::vector<std::pair<quint64, Value>> kept;
                for (auto &entry : *list) {
                    quint64 now;
                    if (renumbered(entry.first, true, true, &now)) kept.push_back({now, std::move(entry.second)});
                }
                list->swap(kept);
            }
        });
}

void EditSession::dropStale(std::vector<ValueStore::Item> *items)
{
    if (!m_book || !m_book->calc) return;
    Calculation &calc = *m_book->calc;
    struct Redo {
        int sheet;
        Calculation::Target at;
    };
    std::vector<Redo> redo;
    items->erase(std::remove_if(items->begin(), items->end(), [&](const ValueStore::Item &it) {
        Calculation::Target again;
        if (!calc.staleResult(it.sheet, it.row, it.col, it.epoch, &again)) return false;
        if (again.valid) redo.push_back({it.sheet, again});
        return true;
    }), items->end());
    if (redo.empty()) return;
    // the formulas that moved and whose value was let go of are worked out again (the worker is held for it: a rare thing, and only what was in flight)
    if (std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold()) {
        for (const Redo &r : redo) hold->calculation()->redirtyCell(r.sheet, r.at.rowId, r.at.colId);
        hold->changed();
    }
}

void EditSession::pruneStamps(const std::vector<quint32> &epochs)
{
    if (m_book && m_book->calc) m_book->calc->pruneStamps(epochs);
}

std::vector<ValueStore::Item> EditSession::placed(const std::vector<ValueStore::Item> &items) const
{
    std::vector<ValueStore::Item> out;
    if (!m_book || !m_book->calc) return out;
    out.reserve(items.size());
    const int sheets = m_book->calc->sheetCount();
    for (const ValueStore::Item &it : items) {
        if (it.sheet < 0 || it.sheet >= sheets) continue;
        const CellStore &cells = m_book->calc->sheet(it.sheet).cells;
        const quint32 row = cells.rowPlaceOf(it.row), col = cells.colPlaceOf(it.col);
        if (row == CellStore::kNoLine || col == CellStore::kNoLine) continue;
        ValueStore::Item p;
        p.sheet = it.sheet;
        p.row = row;
        p.col = col;
        out.push_back(std::move(p));
    }
    return out;
}

// What the file's own part of the sheet, and the parts it is related to, hold that a delete can cut or shift (the CutKind bits), read from the part's elements that follow its cells and from its
// relationships: a name the table does not know is CutOther.
unsigned EditSession::cutKindsOn(int sheet) const
{
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount()) return CutOther;
    const Sheet &s = m_book->calc->sheet(sheet);
    unsigned kinds = 0;
    // what the program holds of the sheet
    if (!s.ranges.isEmpty()) kinds |= CutArrays;
    if (!s.columns.isEmpty() || !s.placedRowSpecs().isEmpty()) kinds |= CutSizes;
    if (s.mergeCount > 0 || !s.merges.isEmpty()) kinds |= CutMerges;
    if (!s.conditionalFormats.isEmpty()) kinds |= CutCondFormats;
    if (!s.validations.isEmpty() || s.validationsInExtension) kinds |= CutValidation;
    if (!s.links.isEmpty()) kinds |= CutLinks;
    if (s.autoFilter.valid()) kinds |= CutFilter;
    if (!s.autoFilter.sortState.isEmpty()) kinds |= CutSort;
    if (!s.sparklineGroups.isEmpty()) kinds |= CutSparklines;
    if (s.sparklinesLossy || !s.notKept.isEmpty()) kinds |= CutOther;
    if (!s.page.rowBreaks.isEmpty() || !s.page.colBreaks.isEmpty()) kinds |= CutPageBreaks;
    if (!s.page.printArea.isEmpty() || s.page.titles.hasRows || s.page.titles.hasCols) kinds |= CutPrintSetup;
    if (!s.protection.editRanges.isEmpty()) kinds |= CutProtectedRanges;
    if (!s.scenarios.isEmpty()) kinds |= CutScenarios;
    if (!s.ignoredErrors.isEmpty()) kinds |= CutIgnoredErrors;
    if (!s.importedNotes.isEmpty()) kinds |= CutNotes;
    if (!s.importedCharts.isEmpty()) kinds |= CutObjects;
    bool cannot = false;
    const auto notes = notesOf(sheet, &cannot);
    if (cannot || (notes && !notes->empty())) kinds |= CutNotes;
    // what is in the workbook and may name this sheet's cells
    const Workbook &book = *m_book->book;
    for (const DefinedName &n : book.info().definedNames) {
        if (n.name.startsWith(QLatin1String("_xlnm.Print_"))) kinds |= CutPrintSetup;
        else if (n.name == QLatin1String("_xlnm._FilterDatabase")) kinds |= CutFilter;
        else if (n.name.startsWith(QLatin1String("_xlnm."))) kinds |= CutOther;
        else kinds |= CutNames;
    }
    const Package &package = book.package();
    for (const QString &name : package.partNames()) {
        if (name.startsWith(QLatin1String("xl/charts/")) || name.startsWith(QLatin1String("xl/chartsheets/"))) kinds |= CutObjects;
        else if (name.startsWith(QLatin1String("xl/pivotTables/")) || name.startsWith(QLatin1String("xl/pivotCache/"))) kinds |= CutPivots;
        else if (name.startsWith(QLatin1String("xl/slicers/")) || name.startsWith(QLatin1String("xl/slicerCaches/")) || name.startsWith(QLatin1String("xl/timelines/")) || name.startsWith(QLatin1String("xl/timelineCaches/"))) kinds |= CutSlicers;
        else if (name.startsWith(QLatin1String("xl/queryTables/")) || name.startsWith(QLatin1String("xl/model/")) || name == QLatin1String("xl/connections.xml")) kinds |= CutDataLinks;
    }
    // what the sheet's part and its relationships say
    const QString part = sheet < book.info().sheets.size() ? book.info().sheets[sheet].part : QString();
    if (part.isEmpty() || !package.hasPart(part)) return kinds;
    const qint64 size = package.partSize(part);
    auto cached = m_rawCuts.find(sheet);
    if (cached != m_rawCuts.end() && cached->second.first == size) return kinds | cached->second.second;
    unsigned raw = 0;
    for (const Relationship &r : package.relationships(part)) {
        const QString type = r.type.mid(r.type.lastIndexOf(QLatin1Char('/')) + 1);
        if (type == QLatin1String("drawing")) raw |= CutObjects;
        else if (type == QLatin1String("comments")) raw |= CutNotes;
        else if (type == QLatin1String("table")) raw |= CutTables;
        else if (type == QLatin1String("pivotTable")) raw |= CutPivots;
        else if (type == QLatin1String("ctrlProp")) raw |= CutControls;
        else if (type == QLatin1String("threadedComment")) raw |= CutThreads;
        else if (type == QLatin1String("slicer") || type == QLatin1String("timeline")) raw |= CutSlicers;
        else if (type == QLatin1String("queryTable")) raw |= CutDataLinks;
        else if (type == QLatin1String("hyperlink")) raw |= CutLinks;
        else if (type == QLatin1String("printerSettings") || type == QLatin1String("image")) continue;
        else if (type == QLatin1String("vmlDrawing")) {
            // (a drawing of notes only is notes; one with form controls has them; any other shape in it is not a thing the program knows)
            const QString vml = QString::fromUtf8(package.part(r.target)).toLower();
            const qsizetype shapes = vml.count(QLatin1String("<v:shape ")), notes = vml.count(QLatin1String("objecttype=\"note\""));
            const qsizetype typed = vml.count(QLatin1String("objecttype=\""));
            if (shapes == notes) raw |= CutNotes;
            else if (typed > notes) raw |= CutControls;
            else raw |= CutOther;
        } else {
            raw |= CutOther;
        }
    }
    // the elements after the cells (a part with no cells has them all)
    const QByteArray bytes = package.part(part);
    qsizetype from = bytes.lastIndexOf("</sheetData>");
    from = from >= 0 ? from + 12 : qMax<qsizetype>(0, bytes.indexOf("<sheetData/>") >= 0 ? bytes.indexOf("<sheetData/>") + 12 : 0);
    const QByteArray tail = bytes.mid(from, bytes.lastIndexOf("</worksheet>") >= from ? bytes.lastIndexOf("</worksheet>") - from : -1);
    QXmlStreamReader xml("<w>" + tail + "</w>");
    xml.setNamespaceProcessing(false);
    // (the kinds the part has, which the model may not hold whole; an element that names none of these, nor is one that is held by a relationship or is no cell's, is CutOther)
    static const QHash<QString, unsigned> named = {
        {QStringLiteral("protectedRanges"), CutProtectedRanges}, {QStringLiteral("sortState"), CutSort}, {QStringLiteral("controls"), CutControls}, {QStringLiteral("oleObjects"), CutControls},
        {QStringLiteral("rowBreaks"), CutPageBreaks}, {QStringLiteral("colBreaks"), CutPageBreaks}, {QStringLiteral("scenarios"), CutScenarios}, {QStringLiteral("ignoredErrors"), CutIgnoredErrors},
        {QStringLiteral("autoFilter"), CutFilter}, {QStringLiteral("mergeCells"), CutMerges}, {QStringLiteral("conditionalFormatting"), CutCondFormats}, {QStringLiteral("dataValidations"), CutValidation},
        {QStringLiteral("hyperlinks"), CutLinks}, {QStringLiteral("tableParts"), CutTables},
        // (nothing a delete cuts: the sheet's settings, and the parts the relationships name, which are looked at above)
        {QStringLiteral("sheetProtection"), 0}, {QStringLiteral("printOptions"), 0}, {QStringLiteral("pageMargins"), 0}, {QStringLiteral("pageSetup"), 0}, {QStringLiteral("headerFooter"), 0},
        {QStringLiteral("sheetCalcPr"), 0}, {QStringLiteral("picture"), 0}, {QStringLiteral("drawing"), 0}, {QStringLiteral("legacyDrawing"), 0}, {QStringLiteral("extLst"), 0}};
    int depth = 0;
    bool inExtensions = false;
    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType t = xml.readNext();
        if (t == QXmlStreamReader::EndElement) {
            if (depth == 2) inExtensions = false;
            --depth;
            continue;
        }
        if (t != QXmlStreamReader::StartElement) continue;
        ++depth;
        const QString name = xml.name().toString();
        if (depth == 2) {
            inExtensions = name == QLatin1String("extLst");
            const auto it = named.constFind(name);
            raw |= it == named.constEnd() ? unsigned(CutOther) : *it;
        } else if (depth == 4 && inExtensions) {
            raw |= name == QLatin1String("x14:sparklineGroups") ? unsigned(CutSparklines) : (name == QLatin1String("dataValidations") || name.endsWith(QLatin1String(":dataValidations"))) ? unsigned(CutValidation) : unsigned(CutOther);   // (an extension that is not the sparklines or the rules of validation)
        }
    }
    if (xml.hasError()) raw |= CutOther;
    m_rawCuts[sheet] = {size, raw};
    return kinds | raw;
}

void EditSession::followEdit(const StructEdit &edit, StructChange *sc, bool forward)
{
    // cells moved one by one, across the rows or columns of the file's sheet, are written whole where they are now
    const Calculation &calc = *m_book->calc;
    const bool lines = wholeLines(edit);
    auto markShifted = [&](const StructEdit &e, const std::function<void(quint64)> &mark) {
        if (e.kind != K::InsertCellsDown && e.kind != K::DeleteCellsUp && e.kind != K::InsertCellsRight && e.kind != K::DeleteCellsLeft) return;
        const Sheet &s = calc.sheet(e.sheet);
        const bool vertical = e.kind == K::InsertCellsDown || e.kind == K::DeleteCellsUp;
        const quint32 r1 = e.row1, c1 = e.col1;
        const quint32 r2 = vertical ? kMaxRows - 1 : e.row2, c2 = vertical ? e.col2 : kMaxColumns - 1;
        s.cells.forEachInRange(r1, c1, r2, c2, [&](quint32, quint32, const Cell &c) {
            mark(keyOf(e.sheet, c.rowId, c.colId));
            return true;
        });
    };
    if (forward) {
        // (a step that is done again after it was undone against the saved file is still in the file: the file's own edits, which the Undo put the one that undoes it in, have both now, and an Undo of
        // it again is against the file as before)
        if (sc->undoneGen != m_saveGen) sc->savedGen = m_saveGen;
        sc->undoneGen = -1;
        sc->touchedGone.clear();
        sc->resultsGone.clear();
        sc->engineGone.clear();
        sc->fileGone.clear();
        sc->keptGone.clear();
        sc->touchedAdded.clear();
        // (whole rows and columns move no mark: they are by the ids of rows and columns, which an edit of them does not change; the marks of cells shifted or moved are followed)
        if (!lines) {
            m_marksFollowed += qint64(m_touched.size() + m_results.size() + m_engineAtStart.size() + m_fileResults.size());
            // (the marks of a Move stay where they are: they say what differs from the file at a place, and the file's cells do not move with the cells)
            if (edit.kind != K::Move) {
                followSet(calc, &m_touched, edit, &sc->touchedGone);
                followMap(calc, &m_results, edit, &sc->resultsGone);
                followMap(calc, &m_engineAtStart, edit, &sc->engineGone);
                followMap(calc, &m_fileResults, edit, &sc->fileGone);
                followMap(calc, &m_formatKept, edit, &sc->keptGone);
            }
        }
        auto mark = [&](quint64 key) {
            if (m_touched.insert(key)) sc->touchedAdded.push_back(key);
        };
        // the formulas that were written again are written whole when the file is made (what they read moved)
        m_touched.reserve(m_touched.size() + sc->record.rewritten.size());
        for (const Calculation::EditRecord::Place &p : sc->record.rewritten) {
            if (p.dataTable) continue;   // (the file's own formula is moved with its cell)
            mark(keyOf(p.sheet, p.rowId, p.colId));
        }
        markShifted(edit, mark);
        if (edit.kind == K::Move) {
            // the places of the block and of what it went over are written whole: those that held cells, and the cells now in the new place
            for (const Calculation::EditRecord::GoneCell &g : sc->record.gone) mark(keyOf(g.sheet, g.rowId, g.colId));
            const quint32 toRow2 = edit.toRow + (edit.row2 - edit.row1), toCol2 = edit.toCol + (edit.col2 - edit.col1);
            calc.sheet(edit.toSheet).cells.forEachInRange(edit.toRow, edit.toCol, toRow2, toCol2, [&](quint32, quint32, const Cell &c) {
                mark(keyOf(edit.toSheet, c.rowId, c.colId));
                return true;
            });
            m_mergesChanged.insert(edit.sheet);
            m_mergesChanged.insert(edit.toSheet);
        }
        m_edits.push_back(edit);
        // (the sparklines follow the cells: the sheets whose sparklines the edit changed are written again, those the program holds whole only)
        for (const auto &entry : sc->record.sparklines)
            if (entry.first >= 0 && entry.first < calc.sheetCount() && !calc.sheet(entry.first).sparklinesLossy) m_sparklinesChanged.insert(entry.first);
        for (const auto &entry : sc->record.scenarios) m_scenariosChanged.insert(entry.first);
        forgetNotes();
    } else if (sc->savedGen != m_saveGen) {
        // The file was saved since the edit was done, so it has the edit: the edit that undoes it is made against the saved file (it goes in the list for the file), and the cells that come back, and
        // those that were written over, are written whole. (The rows, columns, and cells a step deleted are put back into the file the same way: what the file lost with them is written again.)
        const StructEdit back = edit.inverse();
        sc->undoneGen = m_saveGen;
        if (!lines) {
            m_marksFollowed += qint64(m_touched.size() + m_results.size() + m_engineAtStart.size() + m_fileResults.size());
            if (edit.kind != K::Move) {
                followSet(calc, &m_touched, back, nullptr);
                followMap(calc, &m_results, back, nullptr);
                followMap(calc, &m_engineAtStart, back, nullptr);
                followMap(calc, &m_fileResults, back, nullptr);
                followMap(calc, &m_formatKept, back, nullptr);
            }
        }
        // (the places of the record are those of the edit done: the order is as it was then once the edit is undone, so the places and their cells are the same)
        auto mark = [&](quint64 key) {
            if (key != kNoKey) m_touched.insert(key);
        };
        for (const Calculation::EditRecord::GoneCell &g : sc->record.gone) mark(markOf(g.sheet, g.row, g.col));
        for (const Calculation::EditRecord::Place &p : sc->record.rewritten) {
            // (the formulas that were written again have the text they had: where they are now, after the edit is undone)
            if (lines) {
                if (p.rowId != CellStore::kNoLine && p.colId != CellStore::kNoLine) mark(keyOf(p.sheet, p.rowId, p.colId));
                continue;
            }
            int sheet = p.sheet;
            quint32 row = p.row, col = p.col;
            if (edit.kind == K::Move || adjustCell(back, &sheet, &row, &col) != RefFate::Gone) mark(markOf(sheet, row, col));
        }
        markShifted(back, [&](quint64 key) { mark(key); });
        if (edit.kind == K::DeleteRows || edit.kind == K::DeleteColumns || edit.kind == K::DeleteCellsUp || edit.kind == K::DeleteCellsLeft) {
            // What the saved file has of the cells the step deleted, it has as the delete left it: the rules of looks and of validation that named them were cut down or taken out, and are written from the
            // workbook, where Undo has put them back as they were.
            m_condTouched.insert(edit.sheet);
            m_validationsChanged.insert(edit.sheet);
            {
                const Sheet &held = calc.sheet(edit.sheet);
                bool inExtension = held.validationsInExtension;
                for (const jp::office::sheet::Validation &v : held.validations) inExtension = inExtension || jp::office::sheet::validationNeedsExtension(v);
                if (inExtension) m_validationExtensionChanged.insert(edit.sheet);
            }
            // (and the filter, with the criteria of the columns that were deleted, which the file's own filter lost: it is written from the workbook, where Undo has put it back as it was)
            // (and the sort the filter keeps: the saved file moved it with the cells and cannot move it back; the workbook never moved it, so what it has is what the sheet had)
            if (sc->record.filterSaved || !calc.autoFilterOf(edit.sheet).sortState.isEmpty()) m_filtersChanged.insert(edit.sheet);
        }
        if (edit.kind == K::DeleteRows || edit.kind == K::DeleteColumns) {
            // The formulas that read the rows or columns are in the file with the error their text was given (the saver follows the edits in the file's own text, which cannot give a reference back that was
            // lost): they are written whole, as the sheets are written when their edits cannot be followed.
            QStringList names;
            if (edit.sheet >= 0 && edit.sheet < m_book->book->info().sheets.size()) names << m_book->book->info().sheets[edit.sheet].name;
            for (int si = 0; si < calc.sheetCount(); ++si) {
                if (si != edit.sheet && !calc.formulasNameSheets(si, names)) continue;
                calc.sheet(si).cells.forEach([&](quint32, quint32, const Cell &c) {
                    if (c.hasFormula() && !(c.flags & (ArrayMember | DataTable))) mark(keyOf(si, c.rowId, c.colId));
                });
            }
            // The saved file has lost the rows or columns the step deleted, and with them the cells in them that nothing changed (so none is marked): what is in them now that Undo has given them
            // back is written whole, into the rows or columns the edit that undoes the step puts in.
            const bool rows = edit.kind == K::DeleteRows;
            const quint32 last = edit.first + edit.count - 1;
            calc.sheet(edit.sheet).cells.forEachInRange(rows ? edit.first : 0, rows ? 0 : edit.first, rows ? last : kMaxRows - 1, rows ? kMaxColumns - 1 : last, [&](quint32, quint32, const Cell &c) {
                mark(keyOf(edit.sheet, c.rowId, c.colId));
                return true;
            });
            // (and the heights, hiding, and looks of the rows, or the widths of the columns, that the file lost with them)
            const CellStore &store = calc.sheet(edit.sheet).cells;
            if (rows) {
                for (const jp::office::sheet::RowSpec &spec : calc.rowSpecsIn(edit.sheet, edit.first, last)) {
                    const quint32 id = store.rowIdAt(spec.row);
                    if (id != CellStore::kNoLine && id < (quint32(1) << 24)) m_rowsResized.insert(keyOf(edit.sheet, id, 0));
                }
            } else if (const quint32 id = store.colIdAt(edit.first); id != CellStore::kNoLine) {
                m_columnsResized.insert(keyOf(edit.sheet, 0, id));
            }
        }
        if (edit.kind == K::Move) {
            // the cells that went to the new place are not there any more
            const qint64 dRow = qint64(edit.toRow) - edit.row1, dCol = qint64(edit.toCol) - edit.col1;
            for (const Calculation::EditRecord::GoneCell &g : sc->record.gone)
                if (g.sheet == edit.sheet && g.row >= edit.row1 && g.row <= edit.row2 && g.col >= edit.col1 && g.col <= edit.col2) mark(markOf(edit.toSheet, quint32(qint64(g.row) + dRow), quint32(qint64(g.col) + dCol)));
            m_mergesChanged.insert(edit.sheet);
            m_mergesChanged.insert(edit.toSheet);
        } else {
            m_mergesChanged.insert(edit.sheet);
        }
        m_edits.push_back(back);
        // (the sparklines follow the cells: the sheets whose sparklines the edit changed are written again, those the program holds whole only)
        for (const auto &entry : sc->record.sparklines)
            if (entry.first >= 0 && entry.first < calc.sheetCount() && !calc.sheet(entry.first).sparklinesLossy) m_sparklinesChanged.insert(entry.first);
        for (const auto &entry : sc->record.scenarios) m_scenariosChanged.insert(entry.first);
        forgetNotes();
    } else {
        // (the state before the undo is the one after the edit was done: nothing was done to the cells since)
        for (const quint64 key : sc->touchedAdded) m_touched.erase(key);
        sc->touchedAdded.clear();
        const StructEdit back = edit.inverse();
        if (!lines && edit.kind != K::Move) {
            followSet(calc, &m_touched, back, nullptr);
            followMap(calc, &m_results, back, nullptr);
            followMap(calc, &m_engineAtStart, back, nullptr);
            followMap(calc, &m_fileResults, back, nullptr);
            followMap(calc, &m_formatKept, back, nullptr);
        }
        for (const quint64 key : sc->touchedGone) m_touched.insert(key);
        for (auto &entry : sc->resultsGone) m_results.set(entry.first, entry.second);
        for (auto &entry : sc->engineGone) m_engineAtStart.set(entry.first, entry.second);
        for (auto &entry : sc->fileGone) m_fileResults.set(entry.first, entry.second);
        for (auto &entry : sc->keptGone) m_formatKept.set(entry.first, entry.second);
        if (!m_edits.empty() && m_edits.back().kind == edit.kind && m_edits.back().sheet == edit.sheet) m_edits.pop_back();
        forgetNotes();
    }
}

bool EditSession::applyStructure(Step *step, bool forward)
{
    StructChange &sc = *step->structure;
    if (forward == sc.done) return true;
    QElapsedTimer waited;
    waited.start();
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    m_lastHoldWait = waited.nsecsElapsed() / 1000;
    m_longestHoldWait = std::max(m_longestHoldWait, m_lastHoldWait);
    if (!hold) return false;
    Calculation *calc = hold->calculation();
    Workbook &book = *m_book->book;
    if (m_holdHook) m_holdHook(calc, false);
    bool ok;
    Calculation::EditRecord undone;   // what undoing did to the cells (the record of the edit it made)
    if (forward) {
        // (an edit done again after Undo brings back the rows or columns it made, not new ones)
        Calculation::EditRecord previous = std::move(sc.record);
        sc.record = Calculation::EditRecord();
        sc.record.lines = std::move(previous.lines);
        sc.record.edit = previous.edit;
        sc.record.sheet = previous.sheet;
        ok = calc->applyEdit(sc.edit, &sc.record);
        if (ok) {
            sc.tables = book.moveTables(sc.edit);
            sc.pivotSources = book.pivots().moveSources(sc.edit);
            sc.pivotTables = book.pivots().moveTables(sc.edit);
        }
    } else {
        ok = calc->undoEdit(sc.record, &undone);
        if (ok) {
            book.putTablesBack(sc.tables);
            book.pivots().putSourcesBack(sc.pivotSources);
            book.pivots().putTablesBack(sc.pivotTables);
        }
    }
    if (!ok) return false;
    if (!sc.tables.empty()) calc->tablesMovedByEdit();   // (the formulas that name a table whose ids changed read it where it is now)
    sc.done = forward;
    const StructEdit now = forward ? sc.edit : sc.edit.inverse();   // what was done to the cells
    followEdit(sc.edit, &sc, forward);
    {
        // the print area, the titles, and the breaks follow the cells (and come back with them)
        QStringList names;
        for (const jp::office::sheet::SheetEntry &se : book.info().sheets) names << se.name;
        if (forward) m_pages.followEdit(sc.edit, names, &sc);
        else m_pages.undoEdit(&sc);
        if (forward) {
            sc.anchors = m_anchors.followEdit(sc.edit, names);
        } else {
            m_anchors.undoEdit(sc.anchors, sc.edit);
            sc.anchors.reset();
        }
        std::set<int> sheets = {sc.edit.sheet};
        if (sc.edit.kind == StructEdit::Kind::Move) sheets.insert(sc.edit.toSheet);
        for (const int s : sheets) {
            Q_EMIT pageSetupChanged(s);
            Q_EMIT anchorsChanged(s);
        }
    }
    // the values the window holds follow the cells: those of cells that are gone are let go of, and, for cells shifted one by one, those of formulas that moved (with their cells) go with them. Whole
    // rows and columns move no value: they are held by the ids of the cell's row and column.
    {
        const Calculation::EditRecord &done = forward ? sc.record : undone;
        std::map<int, std::vector<std::pair<quint32, quint32>>> gone;
        for (const Calculation::EditRecord::GoneCell &g : done.gone) gone[g.sheet].emplace_back(g.rowId, g.colId);
        for (const auto &entry : gone) m_values->erase(entry.first, entry.second);
        if (now.kind != StructEdit::Kind::Move && !done.shifted.empty()) {
            std::vector<ValueStore::Move> moves;
            moves.reserve(done.shifted.size());
            for (const Calculation::EditRecord::ShiftedFormula &m : done.shifted) moves.push_back({m.fromRowId, m.fromColId, m.toRowId, m.toColId});
            m_values->relocate(now.sheet, moves);
        }
    }
    hold->changed();
    if (m_holdHook) m_holdHook(calc, true);
    hold.reset();
    m_tracking = true;
    Q_EMIT cellsMoved(now);
    if (forward) sc.cutKinds = cutKindsOn(sc.edit.sheet) | (m_cutHook ? m_cutHook(sc.edit) : 0u);
    if (!sc.tables.empty()) Q_EMIT tablesChanged(sc.edit.sheet);
    return true;
}

} // namespace jp::crunch
