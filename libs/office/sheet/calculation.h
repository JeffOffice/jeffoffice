#pragma once
// The calculation of a workbook: its formulas worked out from its constants (not from the results the file stored), kept up to date as cells are edited. Every formula cell
// is a node; the dependency graph (calc/graph.h) says which nodes read a cell, and an edit marks those nodes, and the nodes that read them, dirty. A recalculation works
// the dirty nodes out in the order they depend on each other, with an explicit stack: a formula that reads a cell not yet worked out waits for it, so a running balance of
// a hundred thousand rows deep needs no deeper a call stack than one row. A formula that is found to read itself, directly or round a circle, is circular, and its result is
// 0 (what a calculation gives it); a workbook that asks for iterative calculation is not worked out that way yet, and with keepApart the circles of any workbook are kept apart,
// since what a file stores for them is what the last calculation left. A recalculation reads the clock
// once, can be done in slices of a given work and stopped, and a formula that reads where its values say (INDIRECT, OFFSET, a name) tells the graph what it read each time it
// is worked out. Formulas that change by themselves (NOW, RAND, OFFSET, INDIRECT) are worked out in every recalculation.
//
// With `keepApart` (what the yardstick of docs/jeffcrunch.md uses) the formulas the engine cannot work out keep the result the file stored, and every formula that reads
// one, directly or through others, is marked tainted: its value is of the engine's working, but not of the file's whole.

#include "calc/eval.h"
#include "calc/graph.h"
#include "calc/lookupindex.h"
#include "calc/numfmt.h"
#include "calc/linemap.h"
#include "calc/refs.h"
#include "sheet/recalc.h"
#include "sheet/refshift.h"

#include <QHash>

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <array>
#include <set>
#include <tuple>
#include <unordered_set>
#include <vector>

class QThread;

namespace jp::office::sheet {

class ExternalBooks;

// What one recalculation may take, in steps (all its slices together), and what the formulas of a workbook may hold of texts and arrays, in bytes: past them the formulas still
// to be worked out, or whose values would not fit, have the error #VALUE! (kept apart, they keep what the file stored and are of the class L, past the bounds).
constexpr qint64 kMaxRecalcWork = 1000000000;
// A cell of an array that a formula builds takes the time of a few steps (the cells alive at once, at the peak of an evaluation, are counted this many steps each, besides the steps).
constexpr qint64 kArrayCellSteps = 5;
// An array formula's range larger than this is not made members of (no real one is).
constexpr qint64 kMaxArrayCellsMarked = 1000000;
// A formula that spills fills at most this many cells (more is the error #SPILL!). The engine builds arrays of up to kMaxArrayCells, but each cell a spill fills is a cell of the sheet
// (24 bytes, a place in its row, and a value the window keeps), and putting one in costs the cells after it in its block of rows: this is the number of member cells a file may ask for
// that it has no cell for (kMaxMembersAdded), so a result that no file could have saved is refused where it is made, whole, and never half filled.
constexpr qint64 kMaxSpillCells = 200000;
constexpr qint64 kMaxHeldBytes = qint64(512) << 20;

struct CalcOptions {
    bool keepApart = false;           // formulas the engine cannot work out keep the stored result (and mark what reads them): see the class
    bool workOutDataTables = false;   // the cells of a what-if (data) table are worked out from its formula and the values at its edges (else they keep what the file stored): see workOutDataTablesNow
    bool workOutTables = false;       // with keepApart: a formula that names the columns of a table is worked out (the yardstick keeps it apart, as it keeps what it cannot work out)
    bool goRoundCircles = false;      // a workbook that asks for iterative calculation (or is told to: setIteration) has its circles worked out by going round them, as a window does; else (as the yardstick does)
                                      // they are given 0, or, with keepApart, kept apart as the file has them
    bool workOutWhatHasNoResult = false;   // with keepApart: a formula the file stored no result for is worked out (the yardstick keeps it apart, for want of a result to compare with; a window has nothing else to show)
    bool keepStoredFirst = false;     // with keepApart: a formula of FORECAST.ETS and its companions keeps the result the file stored until a cell it reads changes (a window opening a file)
    bool workOutVolatile = false;     // with keepApart: a formula that changes by itself (NOW, TODAY, RAND) is worked out when the workbook is read, not kept as the file stored it (a window shows the answer of the moment)
    bool lazyGraph = true;            // load() tells the dependency graph what the formulas read when it is first needed (an edit, a recalculation that marks from it, a question), not while the workbook is read
    qint64 workLimit = 0;             // steps for one formula; 0: the engine's own
    qint64 recalcWorkLimit = 0;       // the most steps a recalculation takes in all its slices; 0: kMaxRecalcWork
    bool errorWhenRefused = false;    // with keepApart: a formula that is not worked out for want of steps or room, or that goes past its steps, has the error (#VALUE!) and is counted (refusedCount), not the file's value
    qint64 maxHeldBytes = 0;          // the most bytes the texts and arrays that formulas gave may take together; 0: kMaxHeldBytes
    qint64 maxGraphBytes = jp::calc::DependencyGraph::kDefaultBytes;   // what the graph may take; the formulas past it are not tracked and are worked out in every recalculation
    double now = 0;                   // 0: the clock is read at each recalculation; else the day number NOW and TODAY give
    qint64 workbookBytes = kMaxWorkbookBytes;
    // If set, called with the result the file stored for a formula and the one worked out; false marks the formula a mismatch, and every formula that reads one, directly or
    // through others, a cascade (isCascaded): the yardstick tells the formulas that are wrong of their own from those that follow a wrong one.
    std::function<bool(const jp::calc::Value &stored, const jp::calc::Value &ours)> verify;
    // The workbooks the formulas read through links (`[1]Sheet1!A1`; sheet/externalbooks.h). With it, a formula that reads one is worked out from the source file (a link that is live) or the values
    // the link's part stores, is worked out again when what it reads in this workbook changes, and keeps the result the file stored until then; without it, such a formula is kept apart.
    std::shared_ptr<ExternalBooks> externals;
};

class Calculation : public WorkbookSource {
public:
    bool formulaInfo(int sheet, quint32 row, quint32 col, QString *text) const override;
    bool externalRef(const QString &text, jp::calc::Value *out) const override;
    // Calls f with the place of each formula that reads a link (directly, or through a name), in no order.
    void forEachExternalFormula(const std::function<void(int sheet, quint32 row, quint32 col)> &f) const;
    // The links of a workbook that had none when it was opened (a formula typed to read another open workbook makes the first). Window thread, with the worker held back.
    void setExternals(std::shared_ptr<ExternalBooks> links) { m_options.externals = std::move(links); }
    // The value a formula (written as the file does, with no "=") has now in the cell, worked out on the calling thread over the results the calculation holds, with nothing changed: false when it
    // can't be worked out (a function the engine lacks, a link that gives nothing, an array).
    bool evaluateHere(int sheet, quint32 row, quint32 col, const QString &formula, jp::calc::Value *out) const;
    SpillAnswer spillRange(int sheet, quint32 row, quint32 col, jp::calc::CellArea *area) const override;
    explicit Calculation(const Workbook &book, const CalcOptions &options = CalcOptions());
    ~Calculation() override;

    // Reads every sheet and registers every formula: all of them are then to be worked out. False if a sheet could not be read whole (what was read stays).
    bool load();

    struct Progress {
        bool finished = false;      // nothing is left to work out
        bool cancelled = false;     // it was stopped, and what is left is still to be worked out
        qint64 evaluated = 0;       // formulas worked out in this call (one that waited for another and was worked out again is counted again)
        qint64 recalculated = 0;    // formulas that have their value in this call
        qint64 work = 0;            // steps taken
        qint64 circular = 0;        // formulas found circular
        qint64 deepest = 0;         // the most formulas waiting for others at once
        bool overBudget = false;    // the recalculation took the steps it may; the formulas it had not worked out keep the results they had (or, kept apart, what the file stored) and are worked out by the next recalculation
        qint64 refused = 0;         // formulas that were given that error for want of steps, or because the values held would pass the bound
        qint64 jobItems = 0;        // things done by the steps that go a chunk at a time (formulas of a group given back, marked, refused, put right after a stop) in this call: what a test counts
                                    // to see that a slice does a bounded amount of work, whatever the machine's speed
        qint64 circleWork = 0;      // steps taken to place what a formula waits for, and the formulas of the groups that wait for each other (counted: a test can see that a circle is not found
                                    // by going over the stack again and again)
    };
    // Works out what is to be worked out (and the formulas that change by themselves): all of it, or about `workBudget` steps of it, then stops with `finished` false and the
    // rest to be done by the next call. If `cancel` is set it stops at once, with `cancelled` true.
    // `timeBudgetMicros` ends a slice by the clock as well: it stops, after a formula that has been worked out (at least one in every call, so that a call always gets on), once
    // that many microseconds have passed (0 for no limit). The work of one formula is bounded (CalcOptions::workLimit), so a slice is that long and one formula more.
    Progress recalculate(qint64 workBudget = 0, const std::atomic<bool> *cancel = nullptr, qint64 timeBudgetMicros = 0);
    // For tests: called as a formula reads a block of cells (in the middle of working it out), so that one can act at a place that is certainly inside a formula.
    void setVisitHook(std::function<void()> hook) { m_visitHook = std::move(hook); }
    // A flag that stops the calculation wherever it is: a load that is registering formulas, a recalculation between formulas, and a formula that is being worked out (the
    // evaluator looks at it as it takes its steps). The flag is only read; it must stay where it is as long as the calculation is used.
    void setCancel(const std::atomic<bool> *cancel) { m_cancel = cancel; }
    // The rule of the worker (see MutationGuard in sheet/sheetmodel.h): while a worker serves (its thread is given here; 0 when none does), the cells and the shape of the sheets are changed only by
    // that thread, or by one that has the worker held back (the worker's Hold notes itself with the guard). Strict mode (MutationGuard::setStrict) ends the program when another thread does.
    // Makes the blocks that the formulas spill into, as the worker has them, the ones the other threads read (see sheet/spillindex.h). Called by the thread that recalculates at the end of each slice.
    // With staging on (the loader's worker: stageSpills), the copy is kept apart under a number that only grows (spillSeq), and the window's thread takes it with adoptSpills when the batch of values
    // sent after it comes: the blocks and the values that fill them are of one slice. With it off, the copy is the one the others read at once.
    void publishSpills()
    {
        if (!m_stageSpills) {
            for (Sheet &s : m_sheets)
                if (SpillPublisher *p = s.cells.spills()) p->publish();
            return;
        }
        const qint64 seq = m_spillSeq.load(std::memory_order_relaxed) + 1;
        bool any = false;
        for (Sheet &s : m_sheets)
            if (SpillPublisher *p = s.cells.spills(); p && p->changed()) {
                p->stage(seq);
                any = true;
            }
        if (any) m_spillSeq.store(seq, std::memory_order_release);
    }
    void stageSpills(bool on) { m_stageSpills = on; }
    qint64 spillSeq() const { return m_spillSeq.load(std::memory_order_acquire); }
    // The window's thread: the blocks of every slice up to `seq` are the ones it reads (the batch of values it takes carries the number the worker had when it was sent).
    void adoptSpills(qint64 seq)
    {
        for (Sheet &s : m_sheets)
            if (SpillPublisher *p = s.cells.spills()) p->adopt(seq);
    }
    // Cells of a loaded spill that its block no longer holds, which the worker may not let go of (the window reads the store beside it): they wait here, and a thread that has the worker held back lets go of
    // them (the loader does at each hold, and when it hands a batch to the window); the window was told they are empty when the worker found them.
    bool hasStrays() const { return m_strayCount.load(std::memory_order_acquire) > 0; }
    void releaseStrays();
    qint64 straysReleased() const { return m_straysReleased; }
    qint64 letGoDeferred() const { return m_letGoDeferred.load(std::memory_order_relaxed); }   // (cells of a spill that letGoOfSpill left in the store, told empty, for a thread that has the worker held to take; for tests)
    qint64 strayChecks() const { return m_strayChecks; }   // (what a test counts: the work of telling a waiting cell from one that is in the way)
    // Whether this calculation keeps the cells a formula spills into as blocks of an index (set from spillIndexDefault() when the workbook is loaded) and not as cells of the store.
    bool spillIndexOn() const { return m_spillIndex; }
    // Before load(): a worker thread will serve this calculation, so the index is on whatever spillIndexDefault() says (with it off the worker would change the store's cells while the window reads them).
    void setSpillIndexRequired(bool on) { m_spillIndexRequired = on; }
    void setWorkerThread(quintptr thread)
    {
        for (Sheet &s : m_sheets) s.cells.guardWith(&m_guard);
        m_guard.setWorker(thread);
    }
    MutationGuard &mutationGuard() { return m_guard; }
    // Called with each result a recalculation gives a cell: the value of a formula (and of each cell of an array it made), where the grid can show it. Not with the result of a formula
    // that is kept apart (the file's value is what is shown then). Called on the thread that recalculates.
    // Told each value as it is worked out (on the worker): the sheet and the ids of the cell's row and column (see CellStore::rowIdAt), which are the cell's wherever an edit of rows or columns has put it.
    using ResultSink = std::function<void(int sheet, quint32 rowId, quint32 colId, const jp::calc::Value &value)>;
    void setResultSink(ResultSink sink) { m_sink = std::move(sink); }
    // ---- results in flight. Every edit of cells, and every edit of whole rows or columns that is not rigid for some formula (one that asks something of the worker: see `questions` below), makes the
    // sheet's structural epoch one more; a value told carries the epoch the sheet had when it was worked out. A result worked out before a rigid edit is good after it, and is not discarded: its ids name the
    // same cells and nothing it read changed. A formula that the worker's questions mark to be worked out again is stamped with the epoch of the edit (while a value is in flight), and the window
    // lets go of a value for it that was worked out under an older epoch; that is the worker's to do, so the stamps are kept under a lock. A formula that an
    // edit of cells moved one by one is stamped with the epoch of the edit (by the ids of its cell, at the place it was and the place it is), and the window lets go of a value for it that was worked
    // out under an older epoch (it names the cell as the edit found it), and has the formula worked out again (`redirtyCell`). A value is told by ids, so a value in flight needs no stamp unless
    // such an edit is made while one is: **stamps are made only when some value has been told and not yet taken by the window** (`resultsInFlight`), which is not so for the edit of a sheet the
    // worker has caught up with. The ids of a sheet that was renumbered (compactLines) name other cells than before: a value worked out under an epoch before that is let go of whatever its cell.
    // Window thread only, and with the worker held back for the stamps' making.
    quint32 structEpoch(int sheet) const { return sheet >= 0 && sheet < int(m_state.size()) ? m_state[size_t(sheet)].epoch : 0; }
    struct Target {
        quint32 rowId = 0, colId = 0;
        bool valid = false;
    };
    bool staleResult(int sheet, quint32 rowId, quint32 colId, quint32 epoch, Target *redo = nullptr) const;
    // The formula whose cell has these ids is worked out again (called with the worker held back).
    void redirtyCell(int sheet, quint32 rowId, quint32 colId);
    // The stamps that every value told up to the given epochs (by sheet) is past are let go of (a last batch of a calculation says nothing older is on its way).
    void pruneStamps(const std::vector<quint32> &epochs);
    qint64 stampCount() const { return qint64(m_stampCount.load(std::memory_order_relaxed)); }
    // How many values have been told (by the worker) and how many the window has taken (it says so with `valuesTaken`, for every item of a batch, those it lets go of too).
    void valuesTaken(qint64 n) const { m_valuesTaken.fetch_add(n, std::memory_order_relaxed); }
    // For tests: the cells the window was looked at to be told of when blocks were let go of (what a test counts to see that the work is the block's, whatever the stored ranges are).
    qint64 goneCellsWalked() const { return m_goneWalked.load(std::memory_order_relaxed); }
    bool resultsInFlight() const { return m_valuesTold.load(std::memory_order_relaxed) != m_valuesTaken.load(std::memory_order_relaxed); }
    // Counted, for tests: the formulas worked out (one stopped in the middle, to be worked out again, is not counted), and the places of cells looked up for a formula or a value told (a scalar told by a node needs none: it names its cell by ids).
    qint64 evaluations() const { return m_evaluations.load(std::memory_order_relaxed); }
    qint64 placeLookups() const { return m_placeLookups.load(std::memory_order_relaxed); }

    // The day number NOW and TODAY give from the next recalculation (0: the clock is read at each, as it is when the calculation is made without a time).
    void setNow(double serial) { m_options.now = serial; }
    // The tables changed (made, taken out, renamed, moved, resized, or a column renamed): the formulas that name a table's columns are worked out again. Call with the worker held back.
    void tablesChanged();
    // The tables were moved by an edit of whole rows or columns (the workbook has moved them, and the edit was made here just before): with the id frame, only the formulas that name a table whose ids
    // changed (its header row, its first and last row of data, its totals row, its first and last column, or how many columns it has) are made again, so a table that moves, or that has a row put in or
    // taken out inside it, makes none (docs/jeffcrunch-rowids.md, 4.14). Without it, as tablesChanged.
    void tablesMovedByEdit();
    // The rows hidden on a sheet changed: the formulas that call SUBTOTAL are worked out again (they leave out hidden rows). Call with the worker held back.
    void hiddenRowsAndSubtotals(int sheet);
    // Marks every formula to be worked out again (the next recalculation is a whole one).
    void invalidateAll();
    // What-if (data) tables, with CalcOptions::workOutDataTables: a table's cells are the value its formula comes to when the cell it names as its input holds the value at the edge of the table
    // (the row above for a row input, the column at the left for a column input; two inputs make a table of both). Each recalculation ends by working them out, unless the workbook is set to leave
    // them by hand (setDataTablesAutomatic false): then they are worked out when the whole workbook is (invalidateAll), or by workOutDataTablesNow.
    void setDataTablesAutomatic(bool on) { m_tablesAuto.store(on); }
    qint64 dataTableCount() const { return qint64(m_tableNodes.size()); }
    bool dataTablesAutomatic() const { return m_tablesAuto.load(); }
    // Counted, for tests and the yardstick: the tables worked out (each time one is), the tables left alone because they were too costly to work out (more than the work a recalculation may take, or than
    // their size allows), and those left alone because they read each other's cells in a circle.
    qint64 dataTablesWorked() const { return m_tablesWorked.load(std::memory_order_relaxed); }
    qint64 dataTablesTooCostly() const { return m_tablesTooCostly.load(std::memory_order_relaxed); }
    qint64 dataTablesInCircles() const { return m_tablesInCircles.load(std::memory_order_relaxed); }
    // Works out the data tables now, and what reads their cells; how many of their cells changed their value.
    qint64 workOutDataTablesNow();
    // The same for the formulas of one sheet, and only those: what they read that is out of date is worked out as they need it, and what is waiting on other sheets (formulas never worked out,
    // and what reads cells that were changed) stays waiting, until the next recalculation, which is a whole one.
    void invalidateSheet(int sheet);
    // Circular references. A formula that reads itself, directly or round a circle, has the result 0 and is circular (isCircular), unless the workbook is to be worked out by going round
    // circles: then each formula of a circle is worked out again and again, reading the latest values of the others (those they had before, at first), until no value changes by as much as
    // `delta` or `count` rounds are done. A change of these works every formula out again. Only with CalcOptions::goRoundCircles (the yardstick keeps the circles of a file apart: what the file
    // stored is what its own program's last round left).
    static constexpr int kMaxIterations = 32767;
    void setIteration(bool on, int count, double delta);
    bool iterating() const { return m_iterate; }
    // Precision as displayed: every number a formula gives is kept as its cell's number format shows it (rounded to the decimals, the percent, the fraction, the unit of a date or time;
    // see NumberFormat::shownValue). Turning it on or off works the formulas out again. A workbook that asks for it (its info) starts so.
    void setPrecisionAsShown(bool on);
    bool precisionAsShown() const { return m_precision; }
    int iterationCount() const { return m_iterCount; }
    double iterationDelta() const { return m_iterDelta; }
    // The formulas found circular (not worked out by going round): how many, and the first `cap` of them in the order of the sheets and cells (`out` may be null). Called with the worker held back.
    struct CircularCell {
        int sheet;
        quint32 row, col;
    };
    qint64 circularCells(std::vector<CircularCell> *out, qint64 cap) const;
    // For tests: the formulas looked at to answer circularCells (it looks at those that were found in circles, not at every formula), and the formulas a change of a name read again.
    qint64 circleWork() const { return m_circleWork; }
    qint64 nameRebuilds() const { return m_nameRebuilds; }
    qint64 insertedEndsWork() const { return m_insertedEndsWork; }
    // Works out the formulas typed or edited since the last recalculation, and what they need that is not worked out; what reads them is left as it is. For a workbook worked out by hand.
    Progress recalculateFresh(qint64 workBudget = 0, const std::atomic<bool> *cancel = nullptr, qint64 timeBudgetMicros = 0);
    // Formulas that have yet to be worked out.
    // How many times a circle was gone round again because what a round read before it was worked out was another value after it (for tests), and a lower limit than the usual for a test of what a run that reaches it does.
    qint64 staleReadCorrections() const { return m_staleTotal; }
    void setStaleCorrectionLimitForTest(qint64 limit) { m_staleLimit = limit; }
    bool isDirty() const { return m_notDone > 0 || m_running || m_invalidate.active; }
    // The formulas still to be worked out (while all of them are being marked, the ones not marked yet are counted, those that cannot be worked out among them).
    qint64 dirtyCount() const { return m_notDone + (m_invalidate.active ? qint64(m_nodes.size()) - qint64(m_invalidate.at) : 0); }

    // What the cells hold now: a formula's value is its last result, a constant what was put or read.
    jp::calc::Value cell(int sheet, quint32 row, quint32 col) const override;
    void visit(int sheet, quint32 row1, quint32 col1, quint32 row2, quint32 col2, const std::function<bool(quint32, quint32, const jp::calc::Value &)> &f) const override;
    // The index of the columns and rows that lookups search again and again (calc/lookupindex.h): the token of a sheet's cells and lines, and a walk over constants only.
    bool constantsToken(int sheet, jp::calc::LineToken *out) const override;
    bool wroteSince(int sheet, quint64 since, quint32 row1, quint32 col1, quint32 row2, quint32 col2) const override;
    qint64 visitConstants(int sheet, quint32 row1, quint32 col1, quint32 row2, quint32 col2, const std::function<bool(quint32, quint32, const jp::calc::Value &)> &f) const override;
    jp::calc::LookupCache *lookupCache() const override { return m_lookupIndexes ? &m_lookupCache : nullptr; }
    // What the indexes did (for the tests and the bench); `useLookupIndexes(false)` reads every lookup's range from the cells, as before the indexes.
    jp::calc::LookupStats lookupStats() const { return m_lookupCache.stats(); }
    // The formulas the graph has not been told about yet (see CalcOptions::lazyGraph); 0 once something has used the graph.
    bool refusedAt(int sheet, quint32 row, quint32 col) const;   // (errorWhenRefused) the cell at the place has a formula that has that error now, or one worked out from such (what it has is not its own result)
    qint64 refusedCount() const;   // (errorWhenRefused) the formulas that have the error for want of steps or room, and have not been worked out since
    qint64 workUsed() const { return m_workUsed; }   // the steps the last recalculation took
    qint64 graphPendingCount() const { return qint64(m_graphPending.size()); }
    // For tests: says that lines of the sheets were put in or taken out since the formulas were left, as the graph is told them.
    void pretendLinesMovedForTest()
    {
        if (m_pendingLines.empty()) m_pendingLines.assign(m_sheets.size(), {0, 0});
        for (auto &p : m_pendingLines) ++p.first;
    }
    void useLookupIndexes(bool on)
    {
        m_lookupIndexes = on;
        m_lookupCache.clear();
    }

    // Spills: the block the formula in the cell fills (valid for the formula's own cell only; a block of one cell for one that fills no more), whether the cell holds a formula that spills, and
    // whether a cell is filled by one (then `anchor` is that formula's cell). A formula typed in a cell is one that spills when it can give a block (it calls a function that does, writes an
    // array, a spill range A1#, or does arithmetic on a range), which this says.
    CellRange spillBlock(int sheet, quint32 row, quint32 col) const;
    bool isSpillAnchor(int sheet, quint32 row, quint32 col) const;
    bool isSpillMember(int sheet, quint32 row, quint32 col, CellRange *anchor = nullptr) const;
    // The places (by row and column ids: sheet, row id, column id) of the formulas whose spill had another size when it was worked out than the one it had before (a save writes their cells whole, with the range they have now).
    std::vector<std::array<quint32, 4>> resizedSpills() const;   // (sheet, row id, column id, and the number of the time it was noted)
    void forgetResizedSpills(const std::vector<std::array<quint32, 4>> &written);   // (those a save has written, but not one that was resized since)
    static bool formulaCanSpill(const QString &formula);
    // The formula of a cell that is not a dynamic array with the mark @ where the old rule of one value of a block applies (the same text when there is none): what the formula bar shows.
    static QString withImplicitMarks(const QString &formula);
    // What a cell shows: its value; a formula that has never been worked out shows the result the file stored for it (nothing if it stored none), and one that waits to be
    // worked out again the value it had.
    jp::calc::Value shown(int sheet, quint32 row, quint32 col) const;

    // Edits. Each marks what depends on the cell, and the values change at the next recalculation. False, with nothing changed, if the cell is off the sheet, is a cell of an array or a data
    // table (which is not changed alone), or the text is no formula. With Marking::Later the marking is left to the recalculation (the formulas that read the cell are looked for, a chunk
    // at a time, by its first slices): the edit itself then costs what moving the cell in its block of rows does, whatever number of formulas read it. A window that edits on its own thread
    // and calculates on another takes Later.
    enum class Marking { Now, Later };
    bool setValue(int sheet, quint32 row, quint32 col, const jp::calc::Value &value, Marking marking = Marking::Now, qint32 sharedString = -1, bool keepDate = false);   // an empty value empties the cell; keepDate: a number put in a date cell leaves it a date
    // `sharedString`: for a text, its place in the workbook's shared strings if it is there (the cell then refers to it, and no text is kept in the sheet).
    // `stored`, if given, is the result the cell has until the formula is worked out (for a formula the engine keeps apart, which it does not work out).
    // `dynamic`: the formula is worked out as an array, and what it gives that is a block fills the cells below and beside it (a spill: see calcspill.cpp). A cell whose formula spills may be given another
    // formula or value (its spilled cells are let go of); a cell the spill fills holds no value of its own, and one that is written over blocks the spill (the formula's cell then has #SPILL!).
    bool setFormula(int sheet, quint32 row, quint32 col, const QString &formula, Marking marking = Marking::Now, const jp::calc::Value *stored = nullptr, bool dynamic = false);   // as the file writes it, with no "=" in front
    bool clearCell(int sheet, quint32 row, quint32 col) { return setValue(sheet, row, col, jp::calc::Value()); }
    // The format of the cell (the place of a cell format): a cell that holds nothing and has the first format is taken away. No formula reads a cell's format, so nothing is marked.
    bool setStyle(int sheet, quint32 row, quint32 col, quint32 style);
    // What a cell holds, whole, so that an edit can be undone: see put(). A cell that is not there is `exists` false.
    struct CellContent {
        bool exists = false;
        bool editable = true;          // false for a cell of an array or a data table
        bool isFormula = false;
        QString formula;               // as the file writes it (for a shared formula, as it reads in this cell)
        jp::calc::Value value;         // a constant's value (empty for a formula)
        qint32 sharedString = -1;      // a text in the shared strings: its place
        quint32 style = 0;
        // A formula the engine keeps apart (a function it lacks): the result it shows, which is the one the file stored until something it reads changes. Put back with the formula, so
        // that an edit undone does not turn the result into #NAME?.
        bool hasStored = false;
        jp::calc::Value stored;
        // The first cell of an array formula: the cells it covers (valid), else not valid. A data table's first cell is marked with `dataTable`.
        CellRange arrayRange;
        bool dataTable = false;
        bool dynamic = false;          // a formula that spills (its block is worked out, not part of the content); a cell it fills is `spilled` and holds nothing of its own
        bool spilled = false;
        // A formula held in the id frame, as it is held (the text with the ids of the lines it reads, the dead ones too) and the renumber epochs of the sheets then: put back with the formula, so that an edit
        // undone gives the cell the lines it read, a dead end still a dead end that comes back with its line. If the ids were renumbered since (a rebase), the shown text is parsed anew.
        // It is given back only to the cell it was read from, and only if it reads as the text does.
        bool hasHeld = false;
        QString held;
        std::vector<quint32> heldEpochs;   // each sheet's renumber epoch when it was read
        qint32 heldDRow = 0, heldDCol = 0;
        quint8 heldCls = 0;
        qint32 heldSheet = -1;
        quint32 heldRow = 0, heldCol = 0;
        // Where the formula was read from, for a formula that is to be put in another cell of the same sheet as a copy of it (a fill, a sort, a paste): the ids of the cell's row and column, and the
        // workbook's structure stamp (`structStamp`) when it was read. `copied` is set by whoever wrote `formula` as the held text offset by the distance from `heldRow`, `heldCol` to the cell it is put
        // in (offsetFormula), and nothing else: then `put` may take the held text with the distance changed by the ids' (counted as `formulasRebased`) when every line the formula reads is the
        // same line either way, and reads and writes it as the text says when it is not.
        quint32 heldRowId = 0, heldColId = 0;
        quint64 heldStamp = 0;
        bool copied = false;
        // This content is a copy of `src`'s formula for another cell: its held text and where it was read from, `formula` being written by the caller for the new place.
        void copyHeldFrom(const CellContent &src)
        {
            hasHeld = src.hasHeld;
            held = src.held;
            heldEpochs = src.heldEpochs;
            heldDRow = src.heldDRow;
            heldDCol = src.heldDCol;
            heldCls = src.heldCls;
            heldSheet = src.heldSheet;
            heldRow = src.heldRow;
            heldCol = src.heldCol;
            heldRowId = src.heldRowId;
            heldColId = src.heldColId;
            heldStamp = src.heldStamp;
            copied = src.hasHeld;
        }
        // For a copy of `src`'s formula made by offsetting its text by (dRow, dCol) to the cell (row, col) of `sheet`: it may be rebased by put only if `src` was read from this sheet and from the place that
        // distance leads from; else it is a plain formula, put by its text.
        void copyOf(const CellContent &src, int sheet, quint32 row, quint32 col, qint64 dRow, qint64 dCol)
        {
            copied = false;
            if (src.hasHeld && src.heldSheet == sheet && qint64(row) - qint64(src.heldRow) == dRow && qint64(col) - qint64(src.heldCol) == dCol) copyHeldFrom(src);
        }
        bool operator==(const CellContent &o) const
        {
            return exists == o.exists && isFormula == o.isFormula && formula == o.formula && value == o.value && sharedString == o.sharedString && style == o.style && dynamic == o.dynamic;
        }
    };
    // `withNodes` false leaves out what is read of the formula's node (the result a kept formula stores, the formula held in ids): the window's thread asks it so for what it shows (the formula bar), since the nodes are the worker's
    // while it works and are read by no other thread; `stored`, `hasStored`, `hasHeld`, and the fields of the held formula are not given then.
    CellContent content(int sheet, quint32 row, quint32 col, bool withNodes = true) const;
    // The sheet's list of ranges is appended to by the worker (a formula's first spill) and read from the window's thread only for the range of a legacy array or data table cell, content's one read of it:
    // both go through this lock (rangeOfFormula), and so does the worker's every write of that list and of a formula's slot (a cell that is not one of those takes none: no cost to a paint). A test counts the takes of the window's reads (rangesLockTakes).
    qint64 rangesLockTakes() const { return m_rangesLockTakes.load(std::memory_order_relaxed); }
    qint64 contentNodeReads() const { return m_contentNodeReads.load(std::memory_order_relaxed); }   // (the times content looked at a node: what a test counts)
    // Changes whenever an edit could change what a text of a formula names (rows, columns, cells, sheets inserted, deleted, moved, renamed): what a copy made before is checked against.
    quint64 structStamp() const { return m_structStamp; }
    // For a save of a workbook whose formulas are held in ids, before the saver writes them from the order of the lines (round 7): which formulas have a text other than the file's. Whether a sheet's
    // rows and columns are in the file's order; whether a formula's text as a person reads it differs from the text of the ids
    // numbered as they were (a data table's formula is moved with its cell by the saver and is never one); and whether a formula of a sheet names one of the sheets (by a part of its text).
    bool linesAreTheFiles(int sheet) const { return sheet < 0 || sheet >= int(m_sheets.size()) || m_sheets[size_t(sheet)].cells.linesAreTheFiles(); }
    bool formulaTextDiffersFromTheFile(int sheet, const Cell &cell) const;
    bool formulasNameSheets(int sheet, const QStringList &names) const;
    // Puts the content in the cell (the cell taken away if it does not exist): its constant or formula, then its format. False if the cell cannot be changed, or the formula is no formula.
    bool put(int sheet, quint32 row, quint32 col, const CellContent &content, Marking marking = Marking::Now);
    // An array formula: the cell's content is a formula whose `arrayRange` starts at the cell; it is made the first cell of that block, whose other cells are the array's (they must not hold a formula or be
    // part of another array: take those apart first). False, with nothing changed, if the content is no such formula. The array the cell is part of (its range, not valid if none), and taking it apart.
    bool putArray(int sheet, quint32 row, quint32 col, const CellContent &content, Marking marking = Marking::Now);
    CellRange arrayRangeAt(int sheet, quint32 row, quint32 col) const;
    // The first array whose range meets the block, by the ranges (an array of more than kMaxArrayCellsMarked cells flags its first cell only), else not valid.
    CellRange arrayMeeting(int sheet, quint32 row1, quint32 col1, quint32 row2, quint32 col2) const;
    void dissolveArrayAt(int sheet, quint32 row, quint32 col);
    // ---- structure: rows, columns, and cells inserted and deleted (see sheet/refshift.h). The cells move, every formula of every sheet that reads cells that moved is written again with
    // its references following them (and the defined names too), a reference to deleted cells is #REF!, and what must be worked out again is marked. Not for a Move (a cut and paste,
    // which is done cell by cell).
    struct EditRecord {
        StructEdit edit;
        int sheet = -1;
        // cells deleted, as they were, at the places they were
        struct GoneCell {
            int sheet;
            quint32 row, col;
            CellContent content;
            quint32 kind = 0;   // the cell's own flags that make it an array formula or a data table (put back as one, not as a formula)
            qint32 range = -1;  // and the index of its range in the sheet's list
            quint32 rowId = 0, colId = 0;   // the ids of its row and column when it was taken (the window's values and marks are by them)
        };
        std::vector<GoneCell> gone;
        // (id frame) The formula of a cell as the workbook held it, in ids, with its distance from the cell its text was written for: a reference to a line that was deleted before is still a reference to
        // that line (it comes back when that deletion is undone), which the text a person reads, with the line next to it, can't say. Undo puts it back if no sheet's ids were renumbered since
        // (`renumberEpochs`, each sheet's renumber epoch when the edit was made). `goneHeld` and `wasHeld` are by the place in `gone` and in `was`, and empty with the switch off.
        struct HeldText {
            QString text;
            qint32 dRow = 0, dCol = 0;
            quint8 cls = 0;
            bool has = false;
        };
        std::vector<HeldText> goneHeld, wasHeld;
        std::vector<quint32> renumberEpochs;
        // formula cells whose text changed: where each was before the edit, and what it read
        struct FormulaWas {
            int sheet;
            quint32 row, col;
            QString text;
            bool hasStored;
            jp::calc::Value stored;
        };
        std::vector<FormulaWas> was;
        // the sheet's other structures, as they were: only those the edit changed (a copy is made when it does: `…Saved` says which), so that an edit that moves none of them holds none
        QVector<CellRange> ranges, merges;
        AutoFilter autoFilter;
        qint64 mergeCount = 0;
        QVector<ColumnSpan> columns;
        QVector<RowSpec> rowSpecs;
        bool rangesSaved = false, mergesSaved = false, filterSaved = false, columnsSaved = false, rowSpecsSaved = false;
        // (id frame) A delete of whole rows or columns that copied no cell: the cells stay where they are, dead, with their formulas and the nodes of those, which no one works out (Calculation::dormant);
        // Undo brings the lines back and has the worker work the formulas in them out again, and the step that is let go of has them purged in slices (forgetLinesLater).
        bool dormant = false;
        qint64 deadCells = 0;   // (dormant) the cells that were left dead: what the step holds in the store, counted in its bytes
        quint32 extentRows = 0, extentCols = 0, rowsSeen = 0, colsSeen = 0;
        // defined names whose text changed, with the text they had (by the key the source keeps them by)
        std::vector<std::pair<QString, QString>> names;
        qint64 cellsMoved = 0, formulasRewritten = 0;
        // the rules of validation of the sheets they changed in, as they were
        std::vector<std::pair<int, QVector<Validation>>> validations;
        // and the rules of conditional formatting of the sheets they changed in
        std::vector<std::pair<int, QVector<CondRule>>> conditionalFormats;
        // and the sparklines of the sheets they changed in
        std::vector<std::pair<int, QVector<SparklineGroup>>> sparklines;
        // and the scenarios of the sheets they changed in
        std::vector<std::pair<int, ScenarioList>> scenarios;
        // a Move: the merged ranges of the sheet it went to, as they were (the first sheet's are in `merges`)
        QVector<CellRange> toMerges;
        qint64 toMergeCount = 0;
        // where the formulas that were written again are now (after the edit), for what saving must write whole
        struct Place {
            int sheet;
            quint32 row, col;       // where the cell is (after the edit: Undo goes by places, which come back as they were)
            quint32 rowId, colId;   // and the ids of its row and column then (what a mark of the session is by; only for use at once, for a rebase of the ids renumbers them)
            bool dataTable;   // the first cell of a data table (the file's own formula is moved with it)
        };
        std::vector<Place> rewritten;
        // cells shifted or moved one by one (not whole rows or columns, which move nothing): the formulas among them, by the ids of the cell they were in and the cell they are in (the values the window
        // holds for them follow), and for a Move the places they went to on the sheet `toSheet`, for Undo
        struct ShiftedFormula {
            quint32 fromRowId, fromColId, toRowId, toColId;
        };
        std::vector<ShiftedFormula> shifted;
        std::vector<std::pair<quint32, quint32>> landed;
        // rows or columns inserted or deleted: what the edit did to the order of the sheet's rows or columns (Undo and Redo go by it, so the rows and columns come back with their cells)
        mutable CellStore::LineEdits lines;
        // a Move that carries whole arrays: the arrays it took apart (the place each had in the sheet's list of ranges, and the range), and the arrays it made where they went (and whether
        // the place in the list was added, not one a taken array left free)
        struct ArraySlot {
            int sheet;
            qint32 slot;
            CellRange range;
            bool added = false;
        };
        std::vector<ArraySlot> arraysTaken, arraysMade;
    };
    // Whether the edit can be made; if not, why, in a sentence for the person (it would cut through an array formula or a data table, push cells off the sheet, or the sheet is protected).
    bool canApply(const StructEdit &edit, QString *why) const;
    // What a cell that a delete of whole rows or columns left dead (in the id frame) counts for in its step's bytes: the cell and the value the window holds for a formula in it. The estimate of
    // `estimateUndoBytes` and `StructChange::bytes` use this one figure, so that what is asked about is what the step will hold.
    static constexpr qint64 kUndoBytesPerDeadCell = 48;
    // About how many bytes the record that undoes the edit would hold (the cells it deletes or writes over, whole, and the formulas it writes again), worked out without doing it: it
    // stops counting past `stopAt`, and says that much.
    qint64 estimateUndoBytes(const StructEdit &edit, qint64 stopAt) const;
    // Makes the edit and says what is needed to undo it. False, with nothing changed, if it can't be made. `moved` is the number of cells shifted and `rewritten` the formulas written again
    // (in the record).
    bool applyEdit(const StructEdit &edit, EditRecord *record);
    // ---- the order of a sheet's rows and columns (see CellStore): an edit of whole rows or columns takes ids, which a long session could use up. An edit that is done again after Undo, and Undo itself, take none.
    // Whether the order of the rows (columns) the edit is on is near what it may hold, so that it should be compacted (compactLines) first, with every record of an edit of it let go of (forgetLines).
    bool linesNeedCompaction(const StructEdit &edit) const;
    // The words for a person if the order of the rows (columns) the edit is on can't take it (it has as many runs or ids as it may, and putting it back to one run did not help); empty if it can.
    QString linesRefusal(const StructEdit &edit) const;
    // Puts the order of the sheet's rows (columns) back to one run, renumbering the cells and letting go of the dead ones. Every record of an edit of that order made before is stale after it: Undo of it
    // is refused, so the caller lets go of those first. False if it can't be done.
    // `table`, if given, is how the ids were renumbered: the nodes of the sheet's formulas are renumbered with the cells, and the formulas are worked out again (a value told before is let go of; the window renumbers the
    // values and marks it holds by the table).
    bool compactLines(int sheet, bool rows, std::vector<jp::calc::LineMapCore::Renumber> *table = nullptr);
    // The record's edit of rows or columns will never be undone or done again: the cells that only it could bring back are let go of. The record's lines are empty after.
    void forgetLines(EditRecord *record);
    // The same, but the cells of a delete that kept its formulas (EditRecord::dormant) and the nodes of those are let go of a few blocks at a time by purgeSome (the rest is done at once). The record's
    // lines are empty after. A new edit of those lines' sheet does not wait for it, except a compaction (which finishes it first).
    void forgetLinesLater(EditRecord *record);
    // What one slice of the purge did: the cells with formulas it let go of (by the ids of their rows and columns on `sheet`: the values a window holds for them are let go of too), and, when the
    // job is done, the lines it was for (their ids are given back, and the marks of the session on them are let go of).
    struct PurgeStep {
        int sheet = -1;
        std::vector<std::pair<quint32, quint32>> formulaCells;
        bool finished = false;
        bool rows = true;
        std::vector<jp::calc::IdRun> runs;
        qint64 work = 0;
    };
    // Lets go of what is waiting to be, for about `budget` cells (a block is not cut). False if nothing was waiting. Called with the worker held back.
    bool purgeSome(qint64 budget, PurgeStep *step);
    bool purgePending() const { return !m_purges.empty(); }
    // Finishes all that is waiting (or what is waiting for the sheet) at once.
    void finishPurges(int sheet = -1);
    // Cells of the dead lines that waiting purges will let go of (a count, for the tests; not the work).
    qint64 purgeWaiting() const;
    // The most runs and ids the order of a sheet's rows and columns may have (for a test of what happens at the caps; those of a sheet are jp::calc::LineLimits'). Only for a sheet whose order has no edit.
    void setLineLimitsForTest(int sheet, const jp::calc::LineLimits &rows, const jp::calc::LineLimits &cols);
    // Puts back what the edit changed (the record is the last applyEdit's).
    bool undoEdit(const EditRecord &record, EditRecord *done = nullptr);   // `done`, if given, is told what undoing moved and removed (as applyEdit's record is)

    // ---- the widths of columns and the heights of rows (the sheet's own, which the file gives and a person changes). Called with the worker held back.
    // The runs of columns [first, last] has widths or hidden or formats for, cut to that range, in order; the rows in it that are not as the default, in order.
    std::vector<ColumnSpan> columnRuns(int sheet, quint32 first, quint32 last) const;
    std::vector<RowSpec> rowSpecsIn(int sheet, quint32 first, quint32 last) const;
    // All the rows' specs of a sheet, in order of row (shared, not copied), and putting a whole list back (it must be in order of row).
    QVector<RowSpec> rowSpecsOf(int sheet) const { return sheet >= 0 && sheet < int(m_sheets.size()) ? m_sheets[size_t(sheet)].placedRowSpecs() : QVector<RowSpec>(); }
    void setRowSpecsOf(int sheet, const QVector<RowSpec> &specs)
    {
        if (sheet < 0 || sheet >= int(m_sheets.size())) return;
        Sheet &S = m_sheets[size_t(sheet)];
        if (S.rowSpecsAreIds && !S.cells.rows().isIdentity()) {
            // (a whole list by places is held by the ids of the rows: those of deleted rows, which the list does not have, stay)
            QVector<RowSpec> now;
            for (const RowSpec &r : S.rowSpecs)
                if (S.cells.rowPlaceOf(r.row) == CellStore::kNoLine) now.append(r);
            for (RowSpec r : specs) {
                r.row = S.cells.rowIdAt(r.row);
                if (r.row != CellStore::kNoLine) now.append(r);
            }
            S.rowSpecs = now;
        } else {
            S.rowSpecs = specs;
        }
        hiddenRowsChanged(sheet);
    }
    // The merged ranges of a sheet (and how many it has, which may be more than are kept), and putting them back.
    QVector<CellRange> mergesOf(int sheet) const { return sheet >= 0 && sheet < int(m_sheets.size()) ? m_sheets[size_t(sheet)].merges : QVector<CellRange>(); }
    qint64 mergeCountOf(int sheet) const { return sheet >= 0 && sheet < int(m_sheets.size()) ? m_sheets[size_t(sheet)].mergeCount : 0; }
    void setMerges(int sheet, const QVector<CellRange> &merges, qint64 count)
    {
        if (sheet < 0 || sheet >= int(m_sheets.size())) return;
        m_sheets[size_t(sheet)].merges = merges;
        m_sheets[size_t(sheet)].mergeCount = count;
    }
    // The sheet's filter (not valid when it has none), and putting one in its place (a filter that is not valid takes it away).
    const AutoFilter &autoFilterOf(int sheet) const
    {
        static const AutoFilter none;
        return sheet >= 0 && sheet < int(m_sheets.size()) ? m_sheets[size_t(sheet)].autoFilter : none;
    }
    void setAutoFilter(int sheet, const AutoFilter &filter)
    {
        if (sheet >= 0 && sheet < int(m_sheets.size())) m_sheets[size_t(sheet)].autoFilter = filter;
    }
    // The sheet's protection (the worker does not read it: the window changes it).
    void setProtection(int sheet, const SheetProtection &protection)
    {
        if (sheet < 0 || sheet >= int(m_sheets.size())) return;
        m_sheets[size_t(sheet)].protection = protection;
        m_sheets[size_t(sheet)].isProtected = protection.enabled;
    }
    // The sheet's own default sizes (the default row height and column width its file gives), and putting them back.
    SheetFormat sheetFormatOf(int sheet) const { return sheet >= 0 && sheet < int(m_sheets.size()) ? m_sheets[size_t(sheet)].format : SheetFormat(); }
    void setSheetFormat(int sheet, const SheetFormat &format)
    {
        if (sheet >= 0 && sheet < int(m_sheets.size())) m_sheets[size_t(sheet)].format = format;
    }
    // How the sheet is shown (frozen panes, zoom, gridlines, and the like): the worker does not read it; the window's thread puts it in a sheet it made.
    void setSheetView(int sheet, const SheetView &view)
    {
        if (sheet >= 0 && sheet < int(m_sheets.size())) m_sheets[size_t(sheet)].view = view;
    }
    // Puts these in their place (what the range had is let go of first): for making a change and for undoing it.
    void setColumnRuns(int sheet, quint32 first, quint32 last, const std::vector<ColumnSpan> &runs);
    void setRowSpecs(int sheet, quint32 first, quint32 last, const std::vector<RowSpec> &specs);

    // ---- the rules of validation (see sheet/sheetmodel.h): the rule for a cell (the first that names it), whether an entry is allowed by it (`typed` is the text as typed; the rule's
    // formulas are worked out with the entry in the cell), and the choices a list offers.
    // (Window thread only: the index it finds the rule with is made when first asked and held without a lock; a debug build checks that one thread asks.)
    const Validation *validationAt(int sheet, quint32 row, quint32 col) const;
    bool entryAllowed(int sheet, quint32 row, quint32 col, const Validation &rule, const jp::calc::Value &entry, const QString &typed) const;
    QStringList listChoices(int sheet, quint32 row, quint32 col, const Validation &rule) const;
    // How many times an entry was worked out against a rule of validation (for tests: what is not typed is not held to a rule).
    // Many cells changed one after another (Undo of a step, a paste, a cut): what is waiting to be worked out is put right once, before the first, not at each.
    class BulkEdit {
    public:
        explicit BulkEdit(Calculation *c) : m_c(c)
        {
            m_c->abandonNow();
            ++m_c->m_bulk;
        }
        ~BulkEdit() { --m_c->m_bulk; }
        BulkEdit(const BulkEdit &) = delete;
        BulkEdit &operator=(const BulkEdit &) = delete;

    private:
        Calculation *m_c;
    };
    // For tests: how many entries of the lists of what waits were put right (it grows with the edits, not with the edits and what waits).
    qint64 abandonWork() const { return m_abandonWork; }
    qint64 ruleEvaluations() const { return m_ruleEvaluations; }
    // For tests: the texts and formulas of a sheet that are in use, and the programs worked out for them (what edits made and let go of must not grow what is held).
    qint64 formulaTextsInUse(int sheet) const;
    qint64 formulaEntriesInUse(int sheet) const;
    qint64 programsHeld(int sheet) const;
    qint64 threeDFormulasHeld() const { return qint64(m_threeD.size()); }   // (the formulas over a block of several sheets that are kept apart: it is those that there are)
    // And how many ranges were looked at to find the rules of cells (for tests: it does not grow with the number of rules).
    qint64 ruleLookupWork() const { return m_ruleLookupWork; }

    // A column of a table renamed: the defined names that name it follow. Gives the texts the names had (by the key the calculation keeps them by), for putting back with restoreNames.
    std::vector<std::pair<QString, QString>> renameColumnInNames(const QString &table, const QString &oldName, const QString &newName);
    void restoreNames(const std::vector<std::pair<QString, QString>> &names);
    // The defined names whose texts name a table (a table renamed, or made plain cells): each text that `rewrite` gives another text for is changed. Gives the texts the names had, as above.
    std::vector<std::pair<QString, QString>> rewriteNames(const std::function<QString(const QString &)> &rewrite);

    // ---- the sheets (a person adds, renames, deletes, and copies them: see apps/crunch/core/editsession.h). A sheet is never renumbered: one added is put after the others and keeps its
    // number, one deleted keeps its number and its cells (nothing reads them any more: every reference to it is #REF!), and Undo puts it all back. Called with the worker held back.
    // Appends a sheet, empty or a copy of the cells, formats, sizes, and rules of another (its formulas are registered and are to be worked out); its number. `name` is what formulas call it.
    int addSheet(const QString &name, int copyOf = -1);
    // Takes the last sheet away (Undo of adding one).
    void removeLastSheet();
    // What formulas call the sheet from now on: `oldName` stops naming it and `newName` begins to (either may be empty: a sheet deleted, a sheet brought back).
    void setSheetNames(int sheet, const QString &oldName, const QString &newName);
    // What a rename or a delete of a sheet did to the texts that name it, for putting back.
    struct SheetRewrite {
        struct Text {
            int sheet;
            qint32 slot;
            QString before;
        };
        std::vector<Text> texts;                                              // formula texts of the cells
        std::vector<EditRecord::Place> rewritten;                             // the cells whose formulas had one of them
        std::vector<std::pair<QString, QString>> names;                       // defined names, with the text they had
        std::vector<std::pair<int, QVector<Validation>>> validations;         // rules of validation, as they were, of the sheets that had a formula to change
        std::vector<std::pair<int, QVector<CondRule>>> conditionalFormats;    // and of conditional formatting
        std::vector<std::pair<int, QVector<SparklineGroup>>> sparklines;      // and the sparklines
        std::vector<std::pair<int, ScenarioList>> scenarios;                  // and the scenarios
        qint64 bytes() const;
    };
    // Every reference to the sheet `oldName` in every formula (the cells', the defined names', the rules'): changed to name `newName`, or, when it is empty (the sheet is deleted), #REF!. The
    // names formulas read the sheet by (setSheetNames) are to be made first for a rename. False, with nothing changed, if a formula reads a block of several sheets.
    bool rewriteSheetReferences(const QString &oldName, const QString &newName, SheetRewrite *record);
    // (the names of the sheet are put back first: the formulas read the sheet by name as they are written again)
    void undoSheetRewrite(const SheetRewrite &record);
    // Whether a formula (a cell's or a name's) reads a block of several sheets, which moving, adding, or deleting a sheet could change the meaning of.
    bool hasThreeDReferences() const;

    // ---- conditional formatting: the sheet's rules (by priority) put in place of what it has; the rules it had are given back (for Undo). Nothing is calculated again: the rules are read
    // when the cells are drawn.
    QVector<CondRule> replaceConditionalFormats(int sheet, const QVector<CondRule> &rules);
    // ---- the defined names (a name's key is its scope, a "|", and its name in capitals). `scope` is the place of the sheet a name belongs to, -1 for the workbook's.
    // What the name stands for (the text of its formula, as a file writes it), by exactly that scope; false if there is none.
    bool nameText(int scope, const QString &name, QString *text) const;
    // Gives the name that text (a name that is not there is made), or takes it away when the text is empty; what uses it is worked out again.
    void setNameText(int scope, const QString &name, const QString &text);
    // The name as it is held, for putting it back as it was (Undo of an edit of a name after a line it names was deleted: the text in places has no line to name): an opaque text, kept with the renumber
    // epochs, and put back by setNameTagged (a name that was not there is put back with `has` false). If a sheet's ids were renumbered since, the text in places is held anew.
    QString nameTagged(int scope, const QString &name, bool *has) const;
    void setNameTagged(int scope, const QString &name, bool has, const QString &tagged);
    // The name given another name: every formula (the cells', the rules', the other names') that uses it follows, and `record` says what they were, for undoRenameName. A change of capitals alone
    // changes nothing (formulas read a name in any case).
    void renameName(int scope, const QString &oldName, const QString &newName, SheetRewrite *record);
    // The rules of validation and of conditional formatting of a sheet, each use of one of `names` written with `prefix` in front (a sheet copy's rules reading names that stayed on the sheet it is a copy of).
    void qualifyNamesInRules(int sheet, const QStringList &names, const QString &prefix);
    void undoRenameName(int scope, const QString &oldName, const QString &newName, const SheetRewrite &record);
    qint64 nameCount() const { return qint64(m_names.size()); }
    // The color of a sheet's tab, and the default sizes (see SheetFormat), put back.
    void setTabColor(int sheet, const ColorSpec &color)
    {
        if (sheet >= 0 && sheet < int(m_sheets.size())) m_sheets[size_t(sheet)].tabColor = color;
    }

    // The rules of validation of a sheet, put in (an edit of them, taken back, or done again).
    void setValidations(int sheet, const QVector<Validation> &rules);   // (validate.cpp: the lookup of a cell's rule is made again from the new rules)

    // The checks left out for cells of a sheet, put in (an edit, taken back, or done again).
    void setIgnoredErrors(int sheet, const QVector<IgnoredError> &list)
    {
        if (sheet >= 0 && sheet < int(m_sheets.size())) m_sheets[size_t(sheet)].ignoredErrors = list;
    }

    // The scenarios of a sheet, put in (an edit, taken back, or done again).
    void setScenarios(int sheet, const ScenarioList &list)
    {
        if (sheet >= 0 && sheet < int(m_sheets.size())) m_sheets[size_t(sheet)].scenarios = list;
    }

    // The sparklines of a sheet, put in (an edit of them, taken back, or done again).
    void setSparklines(int sheet, const QVector<SparklineGroup> &groups)
    {
        if (sheet >= 0 && sheet < int(m_sheets.size())) m_sheets[size_t(sheet)].sparklineGroups = groups;
    }

    // (applyEdit does a Move as well: the cells of a block put in another place, over what is there, and what refers to them follows; Undo gives back both places.)

    // Puts right, at once, what a stop of the recalculation left to be put right (an edit does this first; a caller that is about to read the formulas' state does too).
    void settle() { abandonNow(); }

    // About the formulas.
    qint64 formulaCount() const { return m_formulaCount; }
    // The things edits of rows, columns, and cells have looked at (the formulas the graph named and those told where they read, the cells moved, the formulas written again): a test
    // counts it to see that an edit costs what moves and what refers to it, not the sheet.
    qint64 editWork() const { return m_editWork; }
    // What the edits of rows, columns, and cells did, counted (never timed), so that a test can see what an edit costs: how many cells it moved and deleted, how many formulas it looked at
    // and wrote again, how many texts of formulas it made, how many formulas were made again in the graph, how much the graph worked, and how many names and rules it followed. Undo, which
    // is an edit too, counts as one. Take the difference of two readings (`since`) for one edit.
    struct EditStats {
        qint64 edits = 0;
        qint64 cellsMoved = 0, cellsGone = 0;
        qint64 formulasVisited = 0;      // the formulas the graph named as reading the cells that move, and those that read where they are told
        qint64 formulasRewritten = 0;    // those whose text was written again (one of a shared family counts)
        qint64 textsMade = 0;            // the texts that made (a shared family's once for each distinct way its references change)
        qint64 nodesRemade = 0;          // formulas dropped from the graph and made again in it
        qint64 graphWork = 0;            // the graph's own count of the entries it built, moved, and looked at, during the edits
        qint64 namesRewritten = 0, rulesRewritten = 0;   // defined names, and lists of validations and conditional formats, written again
        // With the id frame: the formulas made again (told the graph again) because a defined name's text changed, and because a table's ids changed (docs/jeffcrunch-rowids.md, 4.14). An edit of whole
        // rows or columns that touches no end of a name or a table makes none; counted by the formulas, never by the names or the tables.
        qint64 namesRegisteredAgain = 0, tablesRegisteredAgain = 0;
        // The formulas an edit of whole rows or columns, or of cells, had to write again through their places, which an edit that moves them and what they read
        // alike does not: they read a row or column that died, their text is in places (positionalFormulas), or the edit moves cells one by one. And the texts made by turning places into ids, and ids
        // into places (a text typed, a text shown), counted so that a test can see that an edit of rows makes none for the formulas it leaves.
        qint64 eagerFormulas = 0;
        qint64 textsToIds = 0, textsToPlaces = 0;
        // The window thread's time in the phases of an edit of rows or columns, in microseconds (for the bench's report; never asserted): setup, candidates, text rewrite, cells, graph (what is told it or asked
        // of the worker), the other structures, and the formulas written again.
        qint64 phaseMicros[7] = {0, 0, 0, 0, 0, 0, 0};
        EditStats since(const EditStats &o) const
        {
            EditStats d;
            d.edits = edits - o.edits;
            d.cellsMoved = cellsMoved - o.cellsMoved;
            d.cellsGone = cellsGone - o.cellsGone;
            d.formulasVisited = formulasVisited - o.formulasVisited;
            d.formulasRewritten = formulasRewritten - o.formulasRewritten;
            d.textsMade = textsMade - o.textsMade;
            d.nodesRemade = nodesRemade - o.nodesRemade;
            d.graphWork = graphWork - o.graphWork;
            d.namesRewritten = namesRewritten - o.namesRewritten;
            d.rulesRewritten = rulesRewritten - o.rulesRewritten;
            d.namesRegisteredAgain = namesRegisteredAgain - o.namesRegisteredAgain;
            d.tablesRegisteredAgain = tablesRegisteredAgain - o.tablesRegisteredAgain;
            d.eagerFormulas = eagerFormulas - o.eagerFormulas;
            d.textsToIds = textsToIds - o.textsToIds;
            d.textsToPlaces = textsToPlaces - o.textsToPlaces;
            for (int i = 0; i < 7; ++i) d.phaseMicros[i] = phaseMicros[i] - o.phaseMicros[i];
            return d;
        }
    };
    const EditStats &editStats() const { return m_editStats; }
    // Formulas put in a cell by a fill, paste, or sort that took the text of the cell they came from and its distance (no text was read or made); kept apart from editStats so that it adds nothing to the size of what the edits count.
    qint64 formulasRebased() const { return m_formulasRebased; }
    // For tests: whether an edit of whole rows or columns asks the worker (the formulas whose text only moved keep their nodes and are worked out only if the edit could change them), or every formula
    // that was written again is made again and worked out, as an edit of cells does (the oracle the other is compared with).
    static void setGraphShifts(bool on);
    // For tests: whether a word of the text is one that cannot be held in ids as it is (a name that could be read as a cell past XFD).
    static bool textHasWideLookingWord(const QString &text);
    // How a text is held: in ids (Plain, with the numbers of the grid; Wide, with ids past it) or in places (Positional). The key a text of the class Wide or Positional is shared by (the Plain ones are by their characters alone, in a map of their own), which no other class's text can have.
    enum class TextClass : quint8 { Plain, Wide, Positional };
    static QString internKey(const QString &text, TextClass cls);
    // Formulas whose text is in places and not in ids, though the workbook holds its formulas in ids: a reference through several sheets, a name that could be read as a cell past XFD (each is rewritten
    // by an edit as it was before ids). Counted over the formulas: for tests, and the bench.
    qint64 positionalFormulas() const;
    // Formulas the engine cannot work out and keeps apart (they keep the result the file stored); it walks the formulas, so it is for the times it is needed (a save).
    qint64 keptCount() const;
    qint64 untrackedCount() const
    {
        ensureGraph();
        return m_untracked;
    }      // formulas the graph was too full to hold
    qint64 textSlotBytes() const;   // what the strings in the slots that hold the formulas' texts take, the free slots' too (a free slot holds none)
    qint64 heldBytes() const { return m_heldBytes; }   // what the texts and arrays that formulas gave take (the bound: CalcOptions::maxHeldBytes)
    // ---- what the worker is asked after an edit of whole rows or columns (docs/jeffcrunch-rowids.md, 4.6), counted: the questions answered (an edit that is rigid for every formula asks none) and the
    // formulas they marked to be worked out again. Four sets are asked of: (1) the formulas that can notice an empty row or column put inside a block they read (`blankInsensitive` is an allowlist of
    // functions) and whose block holds the gap; (2) the formulas that can see where cells are and whose places changed (`observesPosition`; each keeps the places it last saw); (3) the formulas that read
    // the rows or columns that died or came back, from outside them (a block that ended in a line that died keeps its id: too wide is never too narrow); (4) the formulas kept apart or told where they
    // read, which are made again with the edit itself.
    qint64 questionsAnswered() const { return m_questionsAnswered.load(std::memory_order_relaxed); }
    qint64 formulasAsked() const { return m_formulasAsked.load(std::memory_order_relaxed); }
    qint64 questionsPending() const { return qint64(m_questions.size()); }
    qint64 observerCount() const { return qint64(m_seen.size()); }   // formulas that keep the places they saw
    qint64 ownOnlyCount() const { return m_ownOnly; }                // formulas that see only their own cell (none keeps a place)
    qint64 observersLooked() const { return m_observersLooked; }     // places of those looked at by edits of lines, counted
    qint64 registrations() const { return m_registrations; }   // times a formula has told the graph what it reads (counted, so that a test can see that one that reads the same is not told again)
    qint64 alwaysListed() const { return qint64(m_always.size()); }   // formulas on the list of those worked out in every recalculation
    const jp::calc::DependencyGraph &graph() const { return *liveGraph(); }
    // The formulas the graph named as readers of the blocks that changed, over the life of the calculation (counted, so that a test can see a block asked again and again: docs/jeffcrunch-rowids.md, round 9).
    qint64 readersFound() const { return m_readersFound; }
    // For tests: a cell read by more than `manyReaders` formulas (0: from the first cell) turns blocking on, and a block's question is for at most `mostEntries` entries (0: no limit); and the
    // work grouping the cells into blocks cost.
    void setBlockingForTest(size_t manyReaders, size_t mostEntries) { m_manyReaders = manyReaders; m_blockEntries = mostEntries; }
    qint64 groupingWork() const { return m_groupWork; }
    // The most blocks a recalculation held to ask the graph of only once (a count for the test of its bound).
    qint64 askedAreasPeak() const { return m_askedPeak; }
    // The formulas the graph says read the block of places (asked as a change of those cells is), added to `out`; for what holds places and not the ids the graph holds. With `stop`, the search
    // ends when the flag is set (see DependencyGraph::dependentsOfCell); false is returned then.
    bool readersOf(const jp::calc::CellArea &places, std::vector<quint32> *out, const std::atomic<bool> *stop = nullptr) const;
    // The number of the formula in the cell (the graph's name for it); 0xFFFFFFFF if the cell holds none.
    quint32 nodeAt(int sheet, quint32 row, quint32 col) const;
    // Whether the formula of the cell (found by ids) is worked out in every recalculation (NOW, TODAY, RAND, OFFSET, INDIRECT: its result changes with no cell changing).
    bool worksOutEachTime(int sheet, const Cell &cell) const;
    // Where the formula numbered `node` is (false if the number is none, or the formula is gone): for what the graph names.
    bool formulaPlace(quint32 node, int *sheet, quint32 *row, quint32 *col) const;
    bool isCircular(int sheet, quint32 row, quint32 col) const;
    bool isTainted(int sheet, quint32 row, quint32 col) const;
    // For a formula kept apart: why, as the yardstick's classes say (U a function it lacks, V changes by itself, E another workbook, T a table's columns, P not parsed, N no
    // result stored or no formula, D a data table, L past the bounds, I circular in a workbook that iterates, C circular, R a rate found by iteration); 0 for a formula that was worked out.
    char keptClass(int sheet, quint32 row, quint32 col) const;

    // Every formula cell, in the order of the sheets and cells: what the yardstick compares.
    struct FormulaCell {
        int sheet;
        quint32 row, col;
        const Cell *cell;
        jp::calc::Value stored, ours;
        char kept;
        bool tainted, circular, mismatch, cascaded;
        bool worked;                                  // it has its value (a recalculation that was stopped, or timed out, left others)
        bool changesByItself, readsWhereToldOrNames;
        const jp::calc::Program *program;             // null for a formula with no text, or that did not parse; held as long as the calculation is
    };
    void forEachFormula(const std::function<void(const FormulaCell &)> &f) const;
    // Every cell that holds a formula of its own (not a cell of an array or a data table), with the formula as the file writes it: for what must look at every formula (a column of a table
    // renamed). Called with the worker held back.
    void forEachFormulaText(const std::function<void(int sheet, quint32 row, quint32 col, const QString &formula)> &f) const;
    // The same for the first cell of each array formula (forEachFormulaText leaves them out).
    void forEachArrayFormulaText(const std::function<void(int sheet, quint32 row, quint32 col, const QString &formula)> &f) const;

private:
    // (applyEdit, or the edit that undoes `undoOf`: the rows and columns it brought are taken out again, and the ones it took out are brought back)
    bool applyEditImpl(const StructEdit &edit, EditRecord *record, const EditRecord *undoOf);
    // Whether the lines a delete of whole rows or columns takes out hold a formula whose text is in places, or an array or a data table (see applyEditImpl).
    bool deadLinesHoldSpecials(const StructEdit &edit, quint32 count) const;
    enum : quint8 { Dirty = 0, Queued = 1, Waiting = 2, Done = 3, Suspended = 4 };   // (Suspended: worked out, found to wait only for formulas on the way to it or in its own group)
    enum : quint16 { Kept = 1, NodeTainted = 2, Circular = 4, Always = 8, Untracked = 16, Told = 32, Array = 64, Dead = 128, Mismatch = 256, Cascade = 512, AlwaysListed = 1024, Retried = 2048, Worked = 4096, ThreeD = 8192, Iterating = 16384, PendingGraph = 32768 };
    enum : quint8 { KindEmpty = 0, KindNumber, KindText, KindBool, KindError, KindArray };
    struct Node {
        double number = 0;
        qint32 sheet = 0;
        qint32 formula = -1;
        quint32 rowId = 0;   // the ids of the row and the column of the formula's cell (CellStore): not its place, which an edit of rows or columns changes and a node does not follow
        qint32 text = -1;
        quint16 colId = 0;
        quint8 kind = KindEmpty;
        quint8 state = Dirty;
        char kept = 0;
        quint8 traits = 0;   // what the formula can notice of an edit of whole lines (Insensitive, Observes)
        quint16 flags = 0;
    };
    // Node::traits. The default, none, is a formula that can notice an empty line put inside a block it reads and does not see where cells are.
    enum : quint8 { Insensitive = 1, Observes = 2, OwnOnly = 4, IdTold = 8 };   // (OwnOnly: it sees only its own cell, ROW() and COLUMN() with nothing in the brackets: no places are kept for it, an edit of lines asks the formulas at or past it)
    struct Compiled {
        std::shared_ptr<const jp::calc::Program> program;
        QString error;
        bool tried = false;
        bool traitsKnown = false;
        bool usesNames = false, dynamic = false, reaches = false, changesByItself = false, iterative = false;
        bool insensitive = false, observesPosition = false;   // see ProgramTraits::blankInsensitive and observesPosition
        bool positionalNames = false;                         // see ProgramTraits::positionalNames
        std::vector<qint32> bound;
    };
    static constexpr qint32 kFreeFormula = -2;   // the text of a formula's place that is free to be used again
    struct SheetState {
        quint32 epoch = 0;                    // the structural epoch (see structEpoch)
        quint32 renumberEpoch = 0;            // the epoch of the last renumbering of its ids
        std::vector<quint32> nodeOf;          // by the formula's place in Sheet::formulas
        std::vector<Compiled> plain, array;   // by the formula's text
        // The texts and formulas that edits make are kept once and let go of when nothing has them: how many formulas have each text (made when an edit first needs it: textsCounted),
        // the texts the edits made by their characters, and the places of the texts and formulas that are free to be used again.
        std::vector<quint32> textRefs;
        bool textsCounted = false;
        QHash<QString, qint32> internOf;      // the texts of the class Plain, by their characters
        QHash<QString, qint32> internOther;   // the others, by internKey (so that a text of one class is not another's)
        std::vector<qint32> freeTexts, freeFormulas;
    };

    Compiled &compiled(int sheet, qint32 text, bool array);
    // A formula put in a cell as it is held (installFormula), and the copy of a held formula to another cell of its sheet with only its distance changed (rebaseCopy: false, with nothing changed,
    // when the content is not a fresh copy or some line the formula reads is not the same line as the text would give).
    bool installFormula(int sheet, quint32 row, quint32 col, Cell c, const Formula &f, Marking marking, const jp::calc::Value *stored, bool dynamic = false);
    bool rebaseCopy(int sheet, quint32 row, quint32 col, const CellContent &c, Marking marking);
    // Texts and formulas, shared and let go of (see SheetState): the place of a text (a new one, or the one an edit made before with the same characters; it counts one more formula
    // for it), a formula's place made with a text it keeps a hold of, a text that one formula less has, and a formula that is not any cell's now.
    void countTexts(int sheet);
    // How a text is held: in ids (Plain, with the numbers of the grid; Wide, with ids past it) or in places (Positional).
    struct Held {
        QString text;
        TextClass cls = TextClass::Plain;
    };
    // The text a person typed (places) as it is held: turned into ids when the workbook holds ids and the text can be. `program`, if the caller has parsed the text, is looked at for what makes it stay in places.
    Held heldText(int sheet, const QString &typed, const jp::calc::Program *program = nullptr);
    // The class of a text the workbook has read from a file (its numbers are those of the grid, which are ids too).
    TextClass classOfLoaded(const QString &text) const;
    qint32 internText(int sheet, const QString &text, TextClass cls = TextClass::Plain);
    TextClass textClass(const Sheet &s, qint32 text) const;
    // Whether the formula's references are ids (the sheet is of a workbook that holds them so, and the text is not one that stays in places).
    static bool inIds(const Sheet &s, qint32 text) { return s.frame && !s.positionalTexts.contains(text); }
    jp::calc::ParseLimits limitsOf(const Sheet &s, qint32 text) const { return s.wideTexts.contains(text) ? jp::calc::ParseLimits::ids() : jp::calc::ParseLimits::grid(); }
    void forgetTextFacts(int sheet, qint32 text);
    void releaseText(int sheet, qint32 text);
    qint32 allocFormula(int sheet, const Formula &f);
    void releaseFormula(int sheet, qint32 formula);
    // The text of the formula of this cell is now `text` for the cell itself (in place: the formula keeps its place, and a shared formula's cell is its own text from now).
    // (the text is as a person writes it, in places; the workbook turns it into what it holds)
    void retext(int sheet, Cell *cell, const QString &text);
    void classify(quint32 id, const Cell &cell, const Formula &f);
    // The formulas held in ids that have an inserted line at an end of a reference, by the line (the sheet, rows or columns, and its id): no interval of the graph holds an inserted line's id (a reader of
    // one is told as the original line next to it), and what such a formula reads changes when the line is deleted, even if the line is empty (a single cell is #REF!, a range may have nothing left).
    static quint64 insertedKey(int sheet, bool rows, quint32 id) { return (quint64(quint32(sheet)) << 40) | (rows ? (quint64(1) << 39) : 0) | id; }
    void forgetInsertedEnds(quint32 node);
    void noteInsertedEnds(quint32 node, const std::vector<quint64> &keys);
    std::unordered_map<quint64, std::unordered_set<quint32>> m_readersOfInserted;
    qint64 m_insertedEndsWork = 0;   // the entries looked at or changed in those lists (counted, so that a test can see that dropping 160,000 readers of one line is not quadratic)
    std::unordered_map<quint32, std::vector<quint64>> m_insertedEndsOf;
    // Whether a defined name's text (as a person writes it, in places) can be held in ids: every reference in it names its sheet and is absolute (a relative reference means a place relative to the cell
    // that uses the name, which ids can't say), no reference runs through several sheets, no word is a cell past XFD, and no range is written back to front. The others are held in places, and an edit of
    // whole lines writes them again as it did before ids. A name's text typed in places, as the workbook holds it (`inIds` says which), and the held one as a person reads it.
    bool nameCanBeHeldInIds(const QString &text) const;
    QString heldNameText(int scope, const QString &typed, bool *inIds) const;
    QString namePlaces(const QString &key, const QString &held) const;
    // For a record: the text a name has, with a mark in front if it is held in ids; restored by restoreTaggedName.
    QString taggedName(const QString &key) const;
    QString renumberEpochsText() const;
    void restoreTaggedName(const QString &key, const QString &tagged);
    // Formulas that use a name or a table and nothing that reads where they are (no INDIRECT, no OFFSET, no range operator): what they read is the names' and the tables' ids, which an edit of whole lines
    // does not change, so such an edit does not tell the graph about them again (they are not on the list of those it looks at)
    std::unordered_set<quint32> m_idToldNodes;
    // The ids a table stands for, as the order of its sheet's rows and columns says: the formulas that name it are told the graph again when these change.
    struct TableIds {
        int sheet = -1;
        quint32 header = 0, first = 0, last = 0, bottom = 0, left = 0, right = 0;
        int columns = 0, headerRows = 0, totalsRows = 0;
        bool operator==(const TableIds &o) const { return sheet == o.sheet && header == o.header && first == o.first && last == o.last && bottom == o.bottom && left == o.left && right == o.right && columns == o.columns && headerRows == o.headerRows && totalsRows == o.totalsRows; }
        bool operator!=(const TableIds &o) const { return !(*this == o); }
    };
    TableIds idsOfTable(const Table &table) const;
    void snapshotTableIds();
    bool heldOf(int sheet, const Cell &c, QString *held, qint32 *dRow, qint32 *dCol, quint8 *cls) const;
    void restoreHeldFormula(int sheet, quint32 row, quint32 col, const QString &held, qint32 dRow, qint32 dCol, quint8 cls);
    bool recordIdsAreCurrent(const EditRecord &rec) const { return !rec.renumberEpochs.empty() && rec.renumberEpochs == renumberEpochs(); }
    std::vector<quint32> renumberEpochs() const;
    bool renumberEpochsAre(const std::vector<quint32> &epochs) const;   // (without making the vector)
    void tablesChangedFor(const QSet<QString> &changed);
    QHash<QString, TableIds> m_tableIdsBefore;   // by the table's name in lower case, made just before an edit of whole lines
    std::unordered_set<quint32> m_positionalNodes;   // (with the id frame) the formulas whose text is held in places: an edit of whole lines writes them again as it did before ids
    void registerSheet(int sheet);
    void frameSheet(int sheet);
    // The ids of one sheet's rows (columns) were renumbered by `table` (a rebase): the texts in ids that name them are written again with the new ids, and a family of formulas that shared a text keeps it where
    // its members are as far from each other in the new ids as they were (a run of the order), and is split where they are not. `onlySheet`: only the texts of that sheet (a copy made of a sheet).
    // `before` is the order as it was before the renumbering: a reference to a line that was deleted is the line next to where it was in it (docs/jeffcrunch-rowids.md, 4.4), and gone if nothing is.
    void renumberTexts(int target, bool rows, const std::vector<jp::calc::LineMapCore::Renumber> &table, const jp::calc::LineMapCore &before, int onlySheet = -1);
    void setSlotText(int sheet, qint32 slot, const QString &text);
    void readdNode(quint32 id);
    quint32 addNode(int sheet, quint32 row, quint32 col, const Cell &cell, qint32 formulaIndex);   // (the place of the cell)
    // The node of a formula whose cell is known by its ids (its own, when it is made again where it is).
    quint32 addNodeById(int sheet, quint32 rowId, quint32 colId, const Cell &cell, qint32 formulaIndex);
    // Where a node's cell is now (a node is of a live cell: its row and column are in the order), and the cell.
    quint32 rowOf(const Node &n) const { return m_sheets[size_t(n.sheet)].cells.rowPlaceOf(n.rowId); }
    quint32 colOf(const Node &n) const { return m_sheets[size_t(n.sheet)].cells.colPlaceOf(n.colId); }
    std::optional<Cell> cellOf(const Node &n) const { return m_sheets[size_t(n.sheet)].cells.findById(n.rowId, n.colId); }
    bool dormant(const Node &n) const { return dormant(n.sheet, n.rowId, n.colId); }   // (its cell is in a line that is deleted, and the step that did it can still be undone: nothing is made of it)
    Cell *cellOfMutable(const Node &n) { return m_sheets[size_t(n.sheet)].cells.findMutableById(n.rowId, n.colId); }
    static quint64 stampKey(int sheet, quint32 rowId, quint32 colId) { return (quint64(quint32(sheet)) << 40) | (quint64(rowId) << 16) | colId; }
    void tellValue(const Node &n, const jp::calc::Value &v, bool fill) const;   // (counts the values it tells: m_valuesTold)
    void stampCell(int sheet, quint32 rowId, quint32 colId) { stampCell(sheet, rowId, colId, Target()); }   // (only while a value is in flight)
    void stampCell(int sheet, quint32 rowId, quint32 colId, const Target &redo);   // (a formula an edit wrote again or moved: see staleResult)
    void redirty(quint32 id);
    // The text of an array formula's or a data table's first cell changed in place (its range's cells point to its formula); false if the cell is none.
    bool rewriteArrayText(int sheet, quint32 row, quint32 col, const QString &text);
    // An array formula's cells made ordinary ones (the range at `slot` of the sheet's list is no longer valid), to be cleared or written over; made an array again at a place: the formula cell
    // there becomes its first cell over `range`, in the place `slot` of the list if it is free (else a new one, whose number is given back), with the others its members.
    void dissolveArray(int sheet, qint32 slot);
    qint32 makeArray(int sheet, quint32 row, quint32 col, const CellRange &range, qint32 slot, bool *added);
    void markArrayMembers(int sheet, quint32 row, quint32 col);
    // Spills (calcspill.cpp). The block a formula that spills asks for is checked and made its own after each working out (applySpill gives the value to keep: the block, or #SPILL!); the cells it filled
    // and no longer fills are let go of; what read them or reads them now is worked out again. `letGoOfSpill` lets go of all of a formula's cells (its formula is going), `isSpillMember` says a cell is
    // filled by a spill.
    jp::calc::Value applySpill(Node &n, quint32 id, const jp::calc::Value &v);
    void letGoOfSpill(int sheet, qint32 formula);
    // The blocks table of a sheet (the spill index, when it is on): made again from the sheet's ranges, one block for each that is a spill's; a block put; the window told its cells are gone.
    void rebuildSpillTable(int sheet);
    bool registerSpill(int sheet, qint32 formula, const CellRange &range);
    bool spillRegisterable(int sheet, qint32 formula, const CellRange &range) const;
    void putSpillBlock(int sheet, const SpillRect &r);
    void dropSpillBlock(int sheet, qint32 formula);
    void tellGoneBlock(int sheet, qint32 formula, const CellRange &was, const CellRange &keep, quint32 row0, quint32 col0) const;
    void tellGone(int sheet, quint32 rowId, quint32 colId) const;
    void nameTextsChanged();
    void renameNamesInRules(int sheet, const QString &oldName, const QString &newName, const std::function<bool(const QString &)> &applies, SheetRewrite *record);
    void adjustValidations(const StructEdit &edit, const QStringList &sheetNames, EditRecord *record);
    void adjustConditionalFormats(const StructEdit &edit, const QStringList &sheetNames, EditRecord *record);
    void adjustSparklines(const StructEdit &edit, const QStringList &sheetNames, EditRecord *record);
    void adjustScenarios(const StructEdit &edit, EditRecord *record);
    // A cell that is deleted or written over, as it is, for Undo to put back (an array formula or a data table is put back as one: see putBackKinds).
    EditRecord::GoneCell goneCell(int sheet, quint32 row, quint32 col, const Cell &c) const;
    void pushGone(EditRecord *rec, int sheet, quint32 row, quint32 col, const Cell &c) const;   // (a cell that is deleted or written over, in the record; and with the id frame the formula as it is held)
    EditRecord::GoneCell placeGone(int sheet, quint32 row, quint32 col) const;   // (a place, with no content: for the values of the cells there to be let go of)
    void putBackKinds(const EditRecord &record);
    jp::calc::Value ruleFormula(const Validation &rule, const QString &text, int sheet, quint32 row, quint32 col, const jp::calc::CellSource &source, bool asArray) const;
    bool canMoveCells(const StructEdit &edit, QString *why) const;
    bool applyMove(const StructEdit &edit, EditRecord *record);
    bool undoMove(const EditRecord &record, EditRecord *done);
    void registerNode(quint32 id, const std::vector<jp::calc::CellArea> *told);
    void registerInGraph(quint32 id, const std::vector<jp::calc::CellArea> *told, quint64 toldHash);
    // The graph as the calculation uses it: a workbook that was just opened has told it nothing yet (CalcOptions::lazyGraph), and tells it all at the first need (a recalculation that marks from the
    // graph, an edit, a question about it).
    jp::calc::DependencyGraph *liveGraph() const
    {
        ensureGraph();
        return m_graph.get();
    }
    void ensureGraph() const
    {
        if (!m_graphPending.empty()) const_cast<Calculation *>(this)->buildGraph();
    }
    void buildGraph();
    jp::calc::Value nodeValue(const Node &n, quint32 id) const;
    void storeResult(Node &n, quint32 id, const jp::calc::Value &v, bool publish = true);
    void keepStored(Node &n, char cls);
    bool formulaValue(int sheet, quint32 row, quint32 col, const Cell &c, jp::calc::Value *out) const;
    jp::calc::CellArea areaOf(const Node &n) const;
    // The graph holds the ids of rows and columns (calc/idframe.h): a block of places as the ids it is told as (`reading`) or asked as, a sheet at a time; the block a change in a formula's cell
    // is asked as; and every formula told to the graph again (a sheet's lines were renumbered).
    void idAreasOn(const jp::calc::CellArea &places, bool reading, std::vector<jp::calc::CellArea> *out) const;
    jp::calc::CellArea idAreaOnSheet(int sheet, const jp::calc::CellArea &places, bool reading) const;
    // The blocks a formula held in ids reads, as the ids the graph is told them (from the ids at the ends of its references, deleted ones too: see calc/idframe.h, idSpanOfEnds); added to `out`.
    // `insertedEnds`, if given, gets the keys (insertedKey) of the inserted lines at the ends of its references.
    void idAreasOfFormula(const jp::calc::Program &program, const std::vector<qint32> &bound, int sheet, qint32 dRow, qint32 dCol, std::vector<jp::calc::CellArea> *out, std::vector<quint64> *insertedEnds = nullptr) const;
    jp::calc::CellArea idAreaOfNode(const Node &n) const;
    bool rebuildGraph();   // (true if some formula is to be worked out again for it)
    std::vector<jp::calc::CellArea> m_idAreas;
    void markDependents(std::vector<jp::calc::CellArea> *changed);
    void markDependentsOfIds(std::vector<jp::calc::CellArea> *changed);   // (the same, for blocks that are ids already)
    bool drainBeforeRenumbering(int sheet);
    void queueDependents(const jp::calc::CellArea &area);
    void giveName(quint32 id, std::vector<jp::calc::CellArea> *changed);
    void reviveStored(quint32 id, std::vector<jp::calc::CellArea> *changed);
    static bool keepsStoredFirst(const jp::calc::Program &p);
    void markDirty(quint32 id, std::vector<jp::calc::CellArea> *changed);
    bool circleKeptForRetry(Node &n) const;
    void beginRecalculation();
    // The parts of a recalculation that are done in slices of the time they are given: each does some of its work, and says whether it is all done. `timeUp` is asked every
    // few thousand things done. Each does at least one chunk, so that a call always gets on.
    // `spent` is the work of the slice so far, which each adds what it does to (a slice given a work budget is ended by it, as by the clock).
    bool stepInvalidate(const std::function<bool()> &timeUp, qint64 *spent);
    bool stepBegin(const std::function<bool()> &timeUp, qint64 *spent);
    bool stepGroup(Progress &pr, const std::function<bool()> &timeUp, qint64 *spent);
    bool stepRefuse(Progress &pr, const std::function<bool()> &timeUp, qint64 *spent);
    bool stepAbandon(const std::function<bool()> &timeUp, qint64 *spent);
    // Stops a recalculation that is going: what it had begun is to be worked out again. It takes what is to be put right (the stack, the formulas waiting in a group, those not yet
    // started) in its hands and puts it right a chunk at a time in the calls that follow (stepAbandon), so that a stop costs nothing in the call that is stopped; abandonNow() does all of
    // it at once, for an edit.
    void abandon();
    void abandonNow();
    int m_bulk = 0;   // (more than 0: many edits are being made one after another, and what is waiting was put right before the first)
    qint64 m_abandonWork = 0;
    void dropNode(quint32 id);
    void useExtent(int sheet, quint32 row, quint32 col);
    jp::calc::Value runFormula(quint32 id, qint64 *work);
    static constexpr quint32 kNone = 0xFFFFFFFFu;

    Progress recalculateSlice(qint64 workBudget, const std::atomic<bool> *cancel, qint64 timeBudgetMicros);
    CalcOptions m_options;
    // Lines of cells that are dead with their formulas kept (EditRecord::dormant) and not let go of yet: the nodes of those cells are asked about by `dormant`, which says no at once when there are none.
    qint64 m_dormantLines = 0;
    struct PurgeJob {
        int sheet = -1;
        bool rows = true;
        std::vector<jp::calc::IdRun> runs;
        CellStore::PurgeCursor cursor;
        CellStore::LineEdits lines;
        bool keepDead = false;
        qint64 cells = 0;
    };
    std::deque<PurgeJob> m_purges;
    bool dormant(int sheet, quint32 rowId, quint32 colId) const
    {
        if (m_dormantLines == 0) return false;
        const CellStore &cells = m_sheets[size_t(sheet)].cells;
        return cells.rowPlaceOf(rowId) == CellStore::kNoLine || cells.colPlaceOf(colId) == CellStore::kNoLine;
    }
    qint64 m_items = 0;                       // everything the chunked steps have done (Progress::jobItems is the part of it in one call)
    std::function<void()> m_visitHook;
    mutable jp::calc::LookupCache m_lookupCache;
    bool m_lookupIndexes = true;
    const std::atomic<bool> *m_cancel = nullptr;
    MutationGuard m_guard;
    bool m_spillIndex = false;   // (see spillIndexOn)
    bool m_spillIndexRequired = false;   // (see setSpillIndexRequired)
    ResultSink m_sink;
    struct RuleIndex;
    mutable std::vector<std::shared_ptr<RuleIndex>> m_ruleIndex;   // by sheet: where the rules of validation are (made when first asked, and again after the rules change); the window's thread only
    mutable QThread *m_ruleThread = nullptr;                       // the thread that asked (a debug build checks that it is the only one)
    void forgetRuleIndex() { m_ruleIndex.clear(); m_ruleThread = nullptr; }
    mutable qint64 m_ruleEvaluations = 0, m_ruleLookupWork = 0;
    std::unique_ptr<jp::calc::DependencyGraph> m_graph;
    bool m_deferGraph = false;                 // while load() registers the formulas: the graph is told when it is first needed
    std::vector<quint32> m_graphPending;       // the formulas not yet told (flagged PendingGraph), in the order they were registered
    std::vector<std::pair<quint64, quint64>> m_pendingLines;   // the versions of each sheet's rows and columns when the formulas were left, so that an edit of lines that came first is known
    jp::calc::Evaluator m_evaluator;
    jp::calc::EvalContext m_ctx;
    std::vector<Node> m_nodes;
    std::vector<SheetState> m_state;
    struct Stamp {
        quint32 epoch;
        Target redo;   // the cell whose formula is worked out again when a value for this one is let go of
    };
    std::unordered_map<quint64, Stamp> m_stamps;   // by sheet, row id, column id: the epoch of the edit that moved the formula there or away, or that the worker's questions marked it for
    mutable std::mutex m_stampLock;                // (the window reads the stamps as it takes results, and the worker makes them as it answers questions)
    mutable std::atomic<size_t> m_stampCount{0};
    mutable std::atomic<qint64> m_valuesTold{0};
    bool m_stageSpills = false;                // (see publishSpills)
    std::atomic<qint64> m_spillSeq{0};
    int m_deferPublish = 0;                    // (while the table is made again under a hold: one publication at the end, not one for each block)
    struct Stray {
        int sheet;
        quint32 rowId, colId;
        qint32 formula;
        quint8 kind = 0;   // 0: a member its block let go of, 1: a plain cell the loaded spill takes as its own, 2: a plain cell of an old file that its blocked spill lets go of
        Cell was;          // (of the last two: the cell as it was found, which is let be if it is not that when the thread that takes it comes to it)
        bool formulaGoing = false;   // (its formula is let go of: the number may be given to another, which does not hold the cell)
    };
    struct StrayPlace {
        int sheet;
        quint32 rowId, colId;
        bool operator==(const StrayPlace &o) const { return sheet == o.sheet && rowId == o.rowId && colId == o.colId; }
    };
    struct StrayPlaceHash {
        size_t operator()(const StrayPlace &p) const { return std::hash<quint64>()((quint64(p.rowId) << 32) | p.colId) ^ (size_t(p.sheet) * 0x9e3779b97f4a7c15ull); }
    };
    std::unordered_set<StrayPlace, StrayPlaceHash> m_strayPlaces;   // (the places of m_strays, so that asking if a cell waits to be taken is one look)
    std::map<std::array<quint32, 3>, quint32> m_resizedSpills;   // (the worker adds, with the number of the time it did; read and let go of with the worker held)
    quint32 m_resizeSeq = 0;
    std::set<std::pair<int, qint32>> m_loadedSpills;   // (the spills a file stored with a range, until the first edit after the load or the first time one is worked out: plain constants that are exactly what it fills beyond that range are its own, the file's state and no later one)
    std::unordered_map<StrayPlace, qint32, StrayPlaceHash> m_adoptedPlaces;   // (the places a loaded spill took as its own that wait to be made members, with its formula: worked out again before they are, it finds them its own)
    std::vector<Stray> m_strays;               // (the worker adds, a thread with the worker held back takes)
    std::atomic<qint64> m_strayCount{0};
    qint64 m_straysReleased = 0;
    std::atomic<qint64> m_letGoDeferred{0};
    qint64 m_strayChecks = 0;                  // (the places of the list looked at to say if a cell of another's block waits to be taken: one for each such cell)
    mutable std::atomic<qint64> m_goneWalked{0};
    mutable std::atomic<qint64> m_contentNodeReads{0};
    mutable std::mutex m_rangesLock;               // (see rangesLockTakes)
    CellRange rangeOfFormula(const Sheet &s, qint32 formula) const;   // (the range a formula has in the sheet's list, read under m_rangesLock when a worker serves: not valid when it has none)
    mutable std::atomic<qint64> m_rangesLockTakes{0};
    mutable std::atomic<qint64> m_valuesTaken{0};
    std::atomic<qint64> m_evaluations{0};
    mutable std::atomic<qint64> m_placeLookups{0};
    std::vector<quint32> m_freeNodes;
    qint64 m_editWork = 0;
    EditStats m_editStats;
    // The places a formula that can see where cells are saw when it was told the graph what it reads (its own cell, and the first and last cell of each block it names): after an edit of whole
    // lines the places are looked at again, and a formula for which one differs is worked out again. The size of the formulas that have the trait, not of the sheet.
    struct SeenPlace {
        qint32 sheet;
        quint32 rowId, colId;   // the ids of the cell,
        quint32 row, col;       // and its place then
    };
    struct Seen {
        std::vector<SeenPlace> at;
        bool always = false;   // more blocks than are kept: it is worked out again after every edit of lines
    };
    std::unordered_map<quint32, Seen> m_seen;
    std::unordered_set<quint32> m_externalNodes;   // the formulas that read a link (when the options have the links)
    bool m_hasUnknown = false;   // some formula is kept apart for a function the engine lacks (it may read the text of a formula): a formula written again by an edit of lines queues what reads it
    qint64 m_seenPlaces = 0;   // all the places kept (the sizes of the lists in m_seen)
    void recordSeen(quint32 id, const std::vector<jp::calc::CellArea> &blocks);
    bool seenDiffers(const Seen &s) const;
    // With `sheet`, only an edit of its lines from the place `first` on (rows or columns) is looked at: a formula all of whose places are before it cannot have moved.
    bool anObserverSawAnotherPlace(int sheet = -1, bool rows = true, quint32 first = 0, bool *own = nullptr) const;
    void noteSeenPlace(int sheet, quint32 row, quint32 col);
    qint64 m_ownOnly = 0;
    void setSeenAlways(Seen &s, bool on);
    mutable std::vector<quint32> m_seenMaxRow, m_seenMaxCol;   // by sheet: past the largest place any formula kept (an upper bound: it is not lowered)
    mutable qint64 m_observersLooked = 0;
    qint64 m_seenAlways = 0;                                    // formulas worked out after every edit of lines (more blocks than are kept, or a cell that moved alone)
    // What an edit of whole rows or columns asks of the worker (the sets of `questionsAnswered`), in ids: they stay true whatever edit comes next. The worker answers it a chunk at a time.
    struct Question {
        int sheet = 0;
        bool rows = true;
        quint32 epoch = 0;                              // the sheet's epoch the edit made, for the stamps
        quint32 gapBefore = 0xFFFFFFFFu, gapAfter = 0xFFFFFFFFu, gapLo = 0, gapHi = 0;
        bool gapWide = false;   // the gap lies where a reference with a dead end or an end put in can have it inside: the blocks that meet the ids gapLo..gapHi are asked   // set 1: the original lines either side of lines put in (or of inserted lines that died); none for no gap that a block can hold
        std::vector<jp::calc::IdRun> deadBlank;         // set 3, lines pushed off the end of the sheet that held no cell: the formulas that can notice an empty line, of which a block holds them
        std::vector<jp::calc::IdRun> dead;              // set 3: original lines that died or came back, as runs of ids
        bool deadPair = false;                          // set 3: inserted lines that held cells died or came back, between the original lines of the gap
        std::vector<quint32> nodes;                     // set 3: formulas that have an inserted line that died (deleted) or came back (Undo of a delete) at an end of a reference: no block holds those ids
        bool observers = false;                         // set 2
        std::vector<jp::calc::IdRun> revive;            // set 4: the lines that came back with their formulas (Undo of a delete that kept them): the formulas in them are worked out again
        bool ownOnly = false;                           // set 2, for the formulas that see only their own cell: those of the sheet at or past `ownFirst` (a row or a column)
        quint32 ownFirst = 0;
    };
    std::deque<Question> m_questions;
    std::atomic<qint64> m_questionsAnswered{0}, m_formulasAsked{0};
    bool questionHasAnAnswer(const Question &q) const;
    bool buildAsked(const Question &q, std::vector<quint32> *out, const std::atomic<bool> *stop) const;
    void markAsked(quint32 node, const Question &q, std::vector<jp::calc::CellArea> *changed);
    void stampAsked(const Node &n, quint32 epoch);
    std::vector<quint32> m_special;   // formulas that are told where they read (names, INDIRECT, ...) or kept apart: an edit that moves cells looks at these as well as at what the graph names (may hold gone and repeated ones)
    void specialNodes(std::vector<quint32> *out);
    QVector<QString> m_texts;
    std::vector<qint32> m_freeTexts;
    QHash<quint32, jp::calc::Value> m_arrays;
    std::unordered_set<quint32> m_subtotalNodes;     // the formulas that call SUBTOTAL (a place may be stale)
    std::unordered_set<quint32> m_tableNodes;        // the first cells of the data tables, when they are worked out (a place may be stale: a pass looks at each)
    bool m_tablesStale = false, m_tablesForce = false;
    std::atomic<bool> m_tablesAuto{true};
    qint64 m_tableCellsChanged = 0;
    std::atomic<qint64> m_tablesWorked{0}, m_tablesTooCostly{0}, m_tablesInCircles{0};
    // What a table was worked out from, so that it is worked out again only when that changed: each place it read (a cell, or an area) and a hash of what was there, and the structure of the
    // formulas it depends on (which changes only when a formula is made, changed, or taken away: m_structGen counts those).
    struct TableRead {
        int sheet = 0;
        quint32 row1 = 0, col1 = 0, row2 = 0, col2 = 0;
        quint64 hash = 0;
    };
    struct TableCache {
        quint64 structGen = 0;
        bool prepared = false;
        enum class Left { No, Size, Cost, Circle, Unsafe } left = Left::No;   // why it is not worked out, if it is not
        int sheet = 0;
        jp::office::sheet::CellRange range;
        quint32 inRow = 0, inRowCol = 0, inCol = 0, inColCol = 0;
        bool hasRow = false, hasCol = false;
        QString key;                                    // the table's text and place: a change of it is a change of the table
        std::unordered_set<quint32> closure, forward, watched;   // the formulas that depend on the inputs; those that depend on the table's own cells; the formulas the table is made of
        std::vector<quint32> order;                     // the closure, each after those it reads
        std::unordered_map<quint32, std::vector<quint32>> precedents;
        std::vector<jp::calc::CellArea> edges;          // the cells of the edges (the values put in the inputs) and of the formulas
        std::vector<TableRead> reads;
        bool worked = false;                            // it was worked out, from the reads
        std::vector<quint32> dependsOn;                 // the tables whose cells it reads
    };
    class WhatIf;
    quint64 m_structGen = 1;                            // one more each time a formula is made or taken away
    std::unordered_map<quint32, TableCache> m_tableCache;
    quint32 nodeOfCell(int sheet, quint32 row, quint32 col) const;   // the formula node of a cell (kNone for a cell with no formula)
    bool dataTablePass();
    void updateTableCounts();
    enum class TableOutcome { Worked, Left, Stopped };
    bool prepareTable(quint32 id, TableCache &t);
    bool tableCurrent(const TableCache &t) const;
    quint64 tableReadHash(const TableCache &t, const TableRead &r) const;
    TableOutcome workOutTable(quint32 id, TableCache &t, std::vector<jp::calc::CellArea> *changed);
    void markTableMembers(quint32 id);                  // the cells of a table that is worked out are those of an array: they read its value
    static constexpr qint64 kMaxTableCells = 200000;
    std::unordered_set<quint32> m_structuredNodes;   // the formulas that name a table's columns (a place may be stale: tablesChanged looks at each)
    jp::calc::NameTraitsCache m_nameTraits;   // what each defined name calls (by its scope and name)
    std::unordered_map<quint32, std::pair<qint32, qint32>> m_threeDSpan;   // the sheets a 3-D formula's blocks span, first to last
    std::unordered_set<quint32> m_threeD;     // formulas that read a block of several sheets (a node on it has ThreeD); one leaves it when its formula goes or reads no more than one sheet
    std::vector<quint32> m_always;            // formulas worked out in every recalculation, each once (a node on it has AlwaysListed); those that are not, or are gone, are left out at the next
    void listAlways(quint32 id);
    std::vector<quint32> m_dirty;             // formulas to start from, and where in it the recalculation is
    size_t m_dirtyCursor = 0;
    struct Frame {
        quint32 node;
        quint32 parent;   // the formula that waits for it (kNone for one the recalculation started from)
    };
    std::vector<Frame> m_stack;
    // The groups of formulas that wait for each other (strongly connected components, found as the work goes: Tarjan's way, with the stack of the work as its depth-first
    // search): a formula that waits is given a number when it first does, and a formula worked out that waits only for those on the way to it, or in its own group, is left
    // suspended on the stack of the group until the group is complete. m_index and m_low are 0 for a formula not on that stack.
    std::vector<quint32> m_index, m_low;
    std::vector<quint64> m_toldHash;   // by node: a number that says what it touched the last time it was worked out, as the graph was told (0: not told)
    std::vector<jp::calc::CellArea> m_toldSet;
    std::vector<quint32> m_comp;
    quint32 m_counter = 0;
    // Closing a group of formulas that wait for each other, and waking the formulas suspended behind one that is worked out, are jobs of their own (a circle may be a million formulas):
    // closeGroup() and leaveGroup() begin one, and stepGroup() does it, a chunk at a time.
    void closeGroup(quint32 root, quint32 parent, Progress &pr);
    void leaveGroup(quint32 node, quint32 parent);
    struct GroupJob {
        enum Phase : quint8 { None, Collect, Sort, Apply, Iterate } phase = None;
        bool closing = false;      // closeGroup, or leaveGroup
        quint32 root = 0, parent = 0;
        bool fresh = false;        // some formula of the group has not had its second try
        std::vector<quint32> open;
        int sortPass = 0;          // for Sort: the passes of the radix sort done (each is two parts: the places counted, and put where they go, each a block at a time)
        int sortStage = 0;
        size_t sortAt = 0;
        std::vector<size_t> sortCount;
        std::vector<quint32> sortTmp;
        size_t cursor = 0;         // for Apply: those before it are still to be done (it goes from the last to the first)
        int stage = 0;             // for Iterate: 0 the formulas are made ready, 1 they are worked out round and round, 2 their values are given
        quint32 round = 0;         // the rounds done
        size_t at = 0;             // and the formula the round is at
        double change = 0;         // the most any value changed by in the round
        std::vector<jp::calc::Value> start;   // the values the rounds began from, and whether each was the file's result
        std::vector<char> fromFile;
    } m_job;
    struct AbandonJob {
        bool active = false;
        std::vector<quint32> open;              // formulas of a group that were not yet given back to the stack: those before openEnd
        size_t openEnd = 0, openAt = 0;
        std::vector<Frame> stack;
        size_t stackAt = 0;
        std::vector<quint32> comp;
        size_t compAt = 0;
        std::vector<quint32> dirty;             // those that were to be started, from dirtyAt
        size_t dirtyAt = 0;
    } m_abandon;
    struct RefuseJob {
        bool active = false;
        size_t stackAt = 0, compAt = 0, dirtyAt = 0;
    } m_refuse;
    // How the cells that changed are asked of the graph: one at a time, until a cell is found that very many formulas read; from then on the single cells at the end of the list are made into
    // blocks of cells, a few hundred cells a step, so that the formulas that read a whole column are found once for a block and not again for each cell. `ready` holds the blocks made.
    struct Blocking {
        bool many = false;
        qint64 cap = 1024;   // the most cells of a block (made smaller when a block's readers were too many for one question)
        qint64 work = 0;     // what grouping cost since it was last charged
        std::vector<jp::calc::CellArea> ready;
    };
    static jp::calc::CellArea takeChanged(std::vector<jp::calc::CellArea> *changed, Blocking *b);
    static void splitBlock(std::vector<jp::calc::CellArea> *changed, const jp::calc::CellArea &a, Blocking *b);
    struct BeginJob {
        bool active = false;
        size_t alwaysAt = 0, listed = 0;
        bool dependents = false;
        Blocking blocking;
        std::vector<jp::calc::CellArea> changed;
        std::set<jp::calc::CellArea> askedAreas;   // the blocks the graph was asked the readers of, whole: a change in rows put in at one place is the same block for each (asked once)
        std::vector<quint32> found;
        size_t foundAt = 0;
        jp::calc::CellArea queried;   // the block `found` is the readers of
        // The question at the front of m_questions, turned into the formulas it names (built), the ones of them marked so far, and the formulas that keep places they saw, looked at so far.
        bool built = false;
        std::vector<quint32> asked;
        size_t askedAt = 0;
        std::vector<quint32> observers;
        size_t observersAt = 0;
        size_t ownAt = 0;   // the node the look for formulas that see only their own cell has got to
    } m_begin;
    qint64 m_readersFound = 0, m_askedPeak = 0, m_groupWork = 0;
    size_t m_manyReaders = 4096, m_blockEntries = 262144;
    int m_onlySheet = -1;   // a recalculation of one sheet is going (invalidateSheet): the formulas of the others are left, and noted here for the next
    std::vector<quint32> m_deferredRoots;
    std::vector<jp::calc::CellArea> m_deferredAreas;
    jp::calc::CellArea m_sheetArea;   // the whole of the sheet a recalculation of one sheet worked out, which the formulas of other sheets that read it wait for (the sheet's own formulas are not marked again)
    int m_sheetAreaOwner = -1, m_sheetAreaPending = -1;
    void releaseDeferred(bool discardSheetArea = false);
    // Formulas typed or edited and not yet worked out, which a workbook worked out by hand works out at once (recalculateFresh); and those in circles, found as they are marked.
    std::unordered_set<quint32> m_fresh;
    bool m_onlyFresh = false;
    mutable std::unordered_set<quint32> m_circle;
    mutable qint64 m_circleWork = 0;
    const Node &circleNode(quint32 id) const;
    qint64 m_nameRebuilds = 0;
    // The formulas whose text mentions one of the names (or a name that mentions them) are read again; what else uses names is left.
    void nameTextsChangedFor(const QStringList &names);
    struct InvalidateJob {
        bool active = false;
        size_t at = 0;
        int sheet = -1;   // only the formulas of this sheet; -1 for all
    } m_invalidate;
    void markCircular(quint32 id, Progress &pr);
    bool finishNode(Node &n, quint32 id, const jp::calc::Value &v);   // true if the value was not held for want of room
    void giveError(Node &n, quint32 id);
    void refuseNode(quint32 id, Progress &pr);
    void refuseTheRest(Progress &pr);
    qint64 heldBy(const Node &n, quint32 id) const;
    void freeTextSlot(qint32 slot);
    static qint64 heldByValue(const jp::calc::Value &v);
    jp::calc::Value fitToRange(const Node &n, const jp::calc::Value &v) const;
    qint64 m_registrations = 0;
    std::set<quint32> m_refusedIds;   // (errorWhenRefused) the formulas that have that error
    std::set<quint32> m_refusedReaders;   // (errorWhenRefused) the formulas worked out from one of those, or from another of these: their error, if any, is not their own
    std::vector<quint32> m_deferred;   // the formulas left for want of steps, which keep the results they have until the next recalculation works them out
    qint64 m_workUsed = 0, m_workLimit = kMaxRecalcWork;   // the steps this recalculation has taken in all its slices, and the most it may
    qint64 m_heldBytes = 0, m_heldLimit = kMaxHeldBytes;
    bool m_running = false;
    double m_now = 0;
    qint64 m_notDone = 0, m_formulaCount = 0, m_untracked = 0;
    bool m_precision = false;
    mutable std::unordered_map<quint32, jp::calc::NumberFormat> m_shownFormats;   // by the cell format, while precision as displayed is on (worked on the thread that works the formulas out)
    mutable qsizetype m_shownFormatCount = -1;
    jp::calc::Value shownResult(const Node &n, jp::calc::Value v) const;   // (by value: it is the result handed on, not copied, when the setting is off)
    bool m_iterate = false;
    int m_iterCount = 100;
    double m_iterDelta = 0.001;
    // while a formula is being worked out
    mutable bool m_evaluating = false;
    mutable bool m_iterating = false;
    // The formulas outside a circle that a round of it read before they were worked out, with what it read (an array's cell: the whole array): when one is worked out later and is not what was read, what read it
    // is worked out again (staleReadSettled), a limited number of times in a recalculation.
    mutable std::unordered_map<quint32, jp::calc::Value> m_staleReads;
    qint64 m_staleCorrections = 0, m_staleTotal = 0, m_staleLimit = 10000;
    bool m_staleOverflow = false;   // the limit was reached in this recalculation: when it ends, every formula is marked to be worked out again (a few times at most)
    int m_overflowRuns = 0;
    void staleReadSettled(quint32 id);   // a round of a circle is being worked out: a formula outside it that is not worked out yet is read as it is (what it last gave, else what the file stored), not as empty
    mutable std::vector<quint32> m_pending;   // formulas it read that were not worked out yet
    mutable bool m_readTaint = false, m_readCascade = false, m_readRefused = false;   // (the last: the formula being worked out read one that has the error for want of steps, or one that read such)
    std::vector<jp::calc::CellArea> m_touched, m_areas;
    qint64 m_formulasRebased = 0;
    quint64 m_structStamp = 1;   // (last, so that the members the edits and the worker read keep the places they had)
};

} // namespace jp::office::sheet
