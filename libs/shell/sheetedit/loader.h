#pragma once
// Opening a workbook without holding the window up: a worker reads the package and the workbook's own parts (the sheets' names, the styles, the shared strings), then the first
// rows of the sheet that was open, which the window shows at once (the first screen); then it reads every sheet whole and puts the formulas in the calculation, and goes on to work
// them out, on the same thread, telling the window each batch of values as it has them (the window puts them in its ValueStore, a few thousand at a time). Nothing of the calculation
// is done on the window's thread, so no formula of any size holds the window up. The window shows the first rows while the rest is read, and stops the worker when it is closed or
// asked for another file. The worker stays when the formulas are worked out: it waits, and works out what the window changes (see WorkbookLoader::hold).

#include "core/export.h"
#include "grid/gridsheet.h"
#include "grid/valuestore.h"
#include "sheet/blankbook.h"
#include "sheet/calculation.h"
#include "sheet/notes.h"
#include "sheet/sheetreader.h"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <atomic>
#include <vector>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>

class QThread;

namespace jp::crunch {

// What the reading has made so far. The worker fills it in order: the workbook, the first rows, and last the calculation; it is not touched by the worker once `finished` is told.
struct LoadedBook {
    QString path;
    // When the file was not opened for want of a password: it needs one, or the one given is not it (the window asks, and reads the file again).
    jp::office::sheet::PasswordNeed passwordNeed = jp::office::sheet::PasswordNeed::None;
    bool neverFollowLinks = false;   // links to other workbooks are never followed, from the read on (WorkbookLoader::setNeverFollowLinks)
    bool protectedFile = false;   // the file was protected with a password (the default one included): the window saves it protected again
    bool defaultPasswordOnly = false;   // ... with only the password every program knows: there is no password of a person's to show or remove
    QByteArray diskDigest;              // the digest of a protected file's bytes as they were read, to tell whether another program changed it
    std::shared_ptr<jp::office::sheet::Workbook> book;
    std::shared_ptr<jp::office::sheet::Sheet> preview;     // the first rows of one sheet
    int previewSheet = -1;                                  // which (from 0, in the workbook's order)
    std::unique_ptr<jp::office::sheet::Calculation> calc;   // every sheet, whole, with its formulas
    std::shared_ptr<jp::office::sheet::ExternalBooks> externals;   // the workbooks its formulas read through links (null when it has none): the calculation reads them, the window says when
    // What the grid makes of each sheet's file (sizes, merged ranges, frozen panes), made here, on the worker, so that showing a sheet takes the window a moment: of the first rows
    // (made with them), and of every sheet by its place in the workbook (made with the whole read).
    std::shared_ptr<const jp::grid::GridGeometry> previewGeometry;
    std::vector<std::shared_ptr<const jp::grid::GridGeometry>> geometry;
    // The notes of every sheet as the file has them (by cell), read with the sheets; the editing session takes them (an empty list for a workbook that is not from an .xlsx file).
    std::vector<std::map<quint64, jp::office::sheet::NoteInfo>> notes;
    std::vector<bool> notesTruncated;   // a sheet that has more notes than are read (jp::office::sheet::kMaxModelNotes): its notes are shown, not changed
    QString problem;                                        // what could not be read whole, in words ("" when all of it was)
    QStringList notRead;                                    // what a workbook of the older binary form has that is not read (charts, pictures, ...), in words
    qint64 firstScreenMs = 0, loadMs = 0;                   // how long each took
    std::atomic<qint64> cellsRead{0};                       // cells of the sheets read so far (set by the worker as it reads, and read by anyone)
    std::atomic<bool> workerEnded{false};                   // the worker has gone: it will touch nothing of this again
    std::atomic<quintptr> calcThread{0};                    // the thread that worked the formulas out (QThread::currentThreadId), 0 if none has: a test checks it is not the window's
    std::atomic<bool> calcIdle{false};                      // the worker has nothing to work out and waits (it stays, to work out what the window changes); false while it works
};

// What the calculation has worked out since the last batch: the values (which the window puts in its store), how far it has come, and whether it is the last.
struct CalcBatch {
    std::vector<jp::grid::ValueStore::Item> items;
    int percent = 0;               // of the formulas, worked out
    bool last = false;             // the calculation is over (finished, or stopped)
    bool stopped = false;          // ... because it was stopped
    qint64 spillSeq = 0;           // the blocks the calculation had published when the batch was sent (Calculation::spillSeq): the window reads them from the batch on, with the values that fill them
    qint64 epoch = 0;              // for a last batch: how many changes the window had made when the calculation finished (WorkbookLoader::changesMade): all of them are worked out
    qint64 workerCpuMicros = 0;    // the worker thread's processor time since it began
    bool due = false;              // (a last batch) the workbook is set to be worked out by hand and has formulas waiting for it
    bool overBudget = false;       // (a last batch) the calculation took the steps it may and left formulas, which keep their results until the next one
    qint64 circular = 0;           // (a last batch) the formulas in circles, which a person is to be told of (0 when the workbook goes round them, or has none)
    std::vector<jp::office::sheet::Calculation::CircularCell> circleCells;   // and the first of them, in the order of the sheets and cells
    std::vector<quint32> epochs;   // the structural epoch of each sheet when the batch was sent (Calculation::structEpoch): no value older than these is still on its way (each item has its own)
};

// A slice of the calculation (on the worker): the clock ends it after a formula once this many microseconds have passed, and the worker tells the window what it has worked out (a batch
// every so many values or milliseconds, and whenever it stops), looks at the stop flag between slices and, inside a formula, as it takes its steps.
constexpr qint64 kSliceMicros = 5000;
constexpr int kBatchValues = 2048;       // the most values a batch holds (the window puts them in its store, and makes their texts again, in a millisecond or two)
constexpr int kBatchMillis = 30;         // and the longest a value waits to be told
constexpr int kMaxBatchesWaiting = 3;    // the worker waits for the window to take what it has been sent when this many have not been

// The in-thread mode (WorkbookLoader::setInThread): for a small workbook that a host edits in place, where nothing may be worked out beside the edit. All of it is counted, with no clock.
// A workbook above these is refused when it is opened, in words; it is never opened the other way instead.
constexpr qint64 kInThreadMaxCells = 20000;            // the cells of all its sheets together (counted as they are read, so a workbook that is far above is stopped soon after the number)
constexpr qint64 kInThreadMaxFormulas = 5000;         // the formulas of all its sheets together
constexpr qint64 kInThreadMaxBytes = qint64(4) << 20;       // the bytes of the package it is given
constexpr qint64 kInThreadMaxInflated = qint64(32) << 20;   // and what all its parts may come to once inflated (a package that inflates to more is refused as it is read)
constexpr int kInThreadMaxSheets = 32;
// The work of one pass in this mode, all counted in steps (Evaluator::charge), none by a clock. A workbook inside the limits above is worked out whole unless its formulas need more than the steps below
// in all: then every formula not worked out has the error (#VALUE!) and not the file's value, the batch says overBudget in this pass and in every later one that leaves any (see refusedCount), and
// the next change that touches such a formula, or Recalculate, works it out again.
//   kInThreadFormulaSteps: the most one formula may take (the engine's own limit is 50,000,000): a formula past it has the error, in the step it goes past, so none holds the calling thread.
//   kInThreadRecalcSteps: the most the formulas of one recalculation take together; the check is made before each formula starts, so a pass takes at most kInThreadRecalcSteps + kInThreadFormulaSteps
//   steps (50,500,000: at the 15 to 30 nanoseconds a step takes, about 1.5 seconds at the very worst; the 5,000 formulas the workbook may have take 100,000 steps each on average). A call runs one
//   pass, or more only when a batch handler changes something itself, and ends at the first that took the steps it may.
//   kInThreadSliceSteps: a pass is made in slices of this many steps (a slice ends after the formula that passes it), so it takes at most kInThreadRecalcSteps / kInThreadSliceSteps + 1 slices (501), and
//   kInThreadMaxSlices (above that, with room for the passes that start again) ends a pass that is somehow still going as one that took the steps it may.
constexpr qint64 kInThreadSliceSteps = 100000;
constexpr int kInThreadMaxSlices = 700;
constexpr qint64 kInThreadFormulaSteps = 500000;
constexpr qint64 kInThreadRecalcSteps = 50000000;
constexpr int kInThreadMaxPasses = 8;

// The sheet to show first: the one the file says was open if it is a worksheet that is shown, else the first that is; -1 for none.
int firstSheetToShow(const jp::office::sheet::WorkbookInfo &info);
// The rows read for the first screen: from the row the sheet's view begins at (and its frozen rows), this many (the most any screen shows, at the smallest zoom, and a good many more).
constexpr qint64 kFirstScreenRows = 1000;

// The two steps of a read, as the worker does them (and a tool does them one after the other). `cancelled` is asked every few thousand cells: true stops it.
// The first: opens the package and the workbook's own parts, and reads the first kFirstScreenRows rows of the sheet to show first. False, with a message, if the file can't be opened.
// `blank`, if not empty, is the package of a workbook made in memory (see blankWorkbookBytes) and is read in place of the file at `path`.
// `held`, if given, is the whole file at `path`, already read: those bytes are read and the file is not read again.
// The SHA-256 of the file's bytes (empty if it can't be read): how a protected file is told to be as this program last read or wrote it.
QByteArray fileDigest(const QString &path);

// `inThread` (the in-thread mode of WorkbookLoader: the small limits of kInThreadMax...) is for the package in `blank` only.
bool loadFirstScreen(const QString &path, LoadedBook *out, const std::function<bool()> &cancelled, QString *why, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv = nullptr, const QByteArray &blank = QByteArray(),
                     const QString &password = QString(), bool inThread = false, const std::shared_ptr<const QByteArray> &held = nullptr);
// The second: reads every sheet whole and registers the formulas in the calculation (out->calc). `progress` is told the sheet being read and the cells read of it. False if
// stopped; what could not be read whole is in out->problem. `cancelFlag`, if given, is looked at as the formulas are registered too; `pace`, if given and above 0, is the microseconds
// to wait at each step of the read (see WorkbookLoader::setPace).
// With `inThread`, the workbook is refused (false, the reason in words in `*refused`) when it has more cells or formulas than kInThreadMax..., or could not be read whole.
bool loadWhole(LoadedBook *out, const std::function<bool()> &cancelled, const std::function<void(int sheet, qint64 cells)> &progress, const std::atomic<bool> *cancelFlag = nullptr,
               const std::atomic<int> *pace = nullptr, bool inThread = false, QString *refused = nullptr, bool neverFollowLinks = false);

// (The package of a new, empty workbook, BlankDefaults and blankWorkbookBytes, is in sheet/blankbook.h: a chart made in a document is given one too.)
using jp::office::sheet::BlankDefaults;
using jp::office::sheet::blankWorkbookBytes;

// What a file's suffix is called in the usage statistics: one of the formats JeffCrunch opens, else "other" (never the suffix as it is: it is whatever the file is called).
QString fileKind(const QString &path);

class JO_COMMON_EXPORT WorkbookLoader : public QObject {
    Q_OBJECT
    struct State;
public:
    explicit WorkbookLoader(QObject *parent = nullptr);
    ~WorkbookLoader() override;
    // Begins reading `path` (the one being read, if any, is stopped first).
    // `csv`, if given, is what a person chose for a text file of values (how it is split into fields and columns); the file is detected without it.
    // `password` opens a file that is protected with one; the worker uses it once and wipes it.
    // `held`, if given, is the whole file, which the window already read to decide how it opens: the worker reads those bytes and does not read the file again.
    void start(const QString &path, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv = nullptr, const QString &password = QString(), const std::shared_ptr<const QByteArray> &held = nullptr);
    // Stops the read and the calculation; the signals of one that was stopped are not sent. It does not wait for the worker (which sees it within a few thousand cells, or in the
    // step of a formula it is taking); a worker that is still going when the program ends is waited for then.
    void cancel();
    // The same, and then waits for the worker to end (at most `maxPolls` waits of 50 ms; true if it ended): for what must not go while the worker may still have a file open
    // (Windows will not delete a file that is open, and the read of a file is opened for a moment on the worker).
    bool cancelAndWait(int maxPolls = 100);
    // For tests: a function the worker calls when it starts, before it opens the file (it can hold the worker there), and how many times cancelAndWait has waited since a test set it.
    static void setStartHookForTest(std::function<void()> hook);
    static int waitPollsForTest();
    // Begins reading a new, empty workbook (blankWorkbookBytes) the way a file is read: the same signals, the same calculation and worker; its path is empty.
    void startBlank(const BlankDefaults &defaults = BlankDefaults());
    // Begins reading a workbook from its bytes (a package of the XML form: an embedded workbook is bytes inside another file, never a path), with the limits a file has (the most bytes the apps open,
    // the most a package may inflate to, every limit of the reader), the same signals, calculation, and worker. False, with the reason in words, when the bytes are refused at once; otherwise the
    // refusal comes as `finished(false, ...)`, as a file's does. In the in-thread mode (setInThread) the limits are the small ones above and everything is done before this returns: the signals
    // are sent from here, in order, and `finished` is the refusal if there is one.
    bool startBytes(const QByteArray &bytes, QString *why = nullptr);
    // The in-thread mode: set before a workbook is opened (false, and nothing changed, once one has been; opening another workbook keeps the mode). There is no worker: opening, and every change made
    // through a Hold, a recalculate, or an Undo or Redo of the session, work out what it makes, in counted slices, on the calling thread, and tell the values (calcBatch, the last of a pass) before
    // the call returns: settle() does it, and the session calls it at the end of each edit (and at the end of each macro of its undo stack: inside beginMacro ... endMacro the values are final at endMacro; call
    // settle() to force them sooner). A workbook past the limits above is refused, and a workbook of this mode is never worked out by hand (see setManual). stopCalculation does nothing here (nothing runs between calls).
    bool setInThread(bool on);
    bool inThread() const { return m_inThread; }
    // Before a workbook is opened (in the in-thread mode): the links to other workbooks are never followed, not even by the first calculation; no file is asked about or read for one.
    void setNeverFollowLinks(bool on) { m_neverFollowLinks = on; }
    // In the in-thread mode: works out what the changes since the last call made, and tells it (up to kInThreadMaxPasses passes, for a batch handler that changes something itself). Does nothing for a loader
    // with a worker, when called inside a Hold, or inside itself; true if a pass was made.
    bool settle();
    // For tests: the steps of a slice and the most slices of a pass in the in-thread mode (before the workbook is opened), and the slices the last pass took.
    void setSlicesForTest(qint64 steps, int maxSlices);
    int lastPassSlicesForTest() const { return m_state ? m_state->lastSlices : 0; }
    qint64 lastPassStepsForTest() const { return m_state ? m_state->lastSteps : 0; }   // (the steps the formulas of the last pass took: what kInThreadRecalcSteps and kInThreadFormulaSteps bound)
    // In the in-thread mode: whether every formula is worked out as of the last pass (false while any has the error for want of steps: the last batch said overBudget). Always true with a worker, which says it in its batches.
    bool calculationComplete() const { return !m_state || !m_state->inThread || !m_state->book.lastOver; }
    // For tests: the waits of 10 milliseconds that the session makes when a hold is refused for the moment (sheetedit), counted since the program began; the in-thread mode makes none.
    static void noteHoldWait();
    static qint64 holdWaitsForTest();
    bool isRunning() const;
    // Stops the calculation only (what it has worked out is told; the rest keeps what the file stored); calculationStopped is then the last batch's `stopped`.
    void stopCalculation();
    // Works every formula out again, on the worker; false if there is nothing to work out (no workbook read whole).
    bool recalculate();
    // Works out the formulas of one sheet (and whatever else was waiting: what they read may be among it); for a workbook that is worked out by hand.
    bool recalculateSheet(int sheet);
    // Whether the workbook is worked out by hand (refused, with no change, in the in-thread mode): the worker does nothing at an edit, and works out only what recalculate and recalculateSheet ask for. The last batch of each change says
    // that formulas are waiting (CalcBatch::due). Going back to automatic works out what waits.
    void setManual(bool manual);
    // Whether the what-if (data) tables are worked out with the formulas (true), or only when the whole workbook is (false: a workbook set to leave tables by hand, or by hand altogether).
    void setTablesAutomatic(bool automatic);
    // Before start(): whether a workbook that its file sets to be worked out by hand is (true, the default); the tools that compare every formula with the file's result say false.
    // (in the in-thread mode a workbook is never worked out by hand: its file's setting is ignored for calculating and kept for the save, and this does nothing)
    void setManualAllowed(bool allowed) { m_manualAllowed = allowed && !m_inThread; }

    // ---- changing the cells, on the window's thread
    // The calculation and the cells are the worker's while it works the formulas out. The window reads cells and Calculation::content directly beside it, which is tolerated because the worker
    // makes no cell for a spill (a calculation that a worker serves always has the spill index on, whatever JO_SPILL_INDEX says: see Calculation::setSpillIndexRequired): new window code takes hold() before it reads spill
    // results or node content where correctness matters. A change to them is always made with the worker held back (strict mode enforces it): it leaves the formula it is on (the evaluator looks at a flag as it takes its steps, so that is
    // a few microseconds, or the one search for the readers of a cell, which is a millisecond or so for a cell that two hundred thousand formulas read) and waits until the hold is
    // let go. The hold is for the change only; the work it makes (finding what reads the cells, working it out) is the worker's, and its results come back in batches like any.
    class Hold {
    public:
        ~Hold();
        Hold(const Hold &) = delete;
        Hold &operator=(const Hold &) = delete;
        // The calculation, for the window to change cells in.
        jp::office::sheet::Calculation *calculation() const { return m_calc; }
        // Cells were changed: the worker works out what that makes when the hold is let go, and sends the first of it at once.
        void changed() { m_changed = true; }

    private:
        friend class WorkbookLoader;
        Hold(std::shared_ptr<State> state, jp::office::sheet::Calculation *calc);
        std::shared_ptr<State> m_state;
        jp::office::sheet::Calculation *m_calc;
        bool m_changed = false;
    };
    // Holds the worker back and gives the calculation; null if the workbook is not open whole yet (or the worker is gone).
    std::unique_ptr<Hold> hold();
    // Whether hold() would give one.
    bool canHold() const;
    // Whether this thread has the worker held (a second hold on the same thread would wait for the first for ever).
    bool holdingHere() const;
    // For tests: the next `count` calls of hold() give null, as when the worker is not serving for a moment (a large count: for as long as the test wants).
    void refuseHolds(int count);
    // How many holds have been taken (for tests: a read that needs the worker held back says so by taking one).
    qint64 holdsTaken() const;
    // How many holds let go woke the worker (those that made a change; for tests).
    qint64 holdWakes() const { return m_state ? m_state->holdWakes.load() : 0; }
    // How many changes have been made (holds let go with a change, and requests to work everything out again): a last batch whose epoch is this many has all of them worked out.
    qint64 changesMade() const;
    // For tests: how long the worker waits (in microseconds) at each step of its work (every 4,096 cells read, and between slices of the calculation), so that a test can do what it does
    // while the worker is at work. 0 is no wait. A negative number holds the worker where it waits until the pace is set to 0 or more (or the read is cancelled): what a test does
    // in the middle of a read then cannot be late, however busy the machine is.
    void setPace(int micros);
    // For tests: the same wait between slices of the calculation only (the read is not slowed): a test that needs the calculation still going does not wait on a slow read.
    void setCalcPace(int micros);
    // Workers that have not ended (all loaders'): a window that is closed leaves its worker to stop by itself.
    static int workersRunning();
    // The result so far; the calculation is in it once `finished` has been sent.
    std::shared_ptr<LoadedBook> result() const { return m_result; }

Q_SIGNALS:
    // The workbook is open and the first rows of a sheet are read.
    void firstScreen();
    // The sheet being read, and the cells of it so far.
    void progress(int sheet, qint64 cells);
    // The read is over: `ok` false, with a message, when the file could not be opened (nothing is shown then) or no sheet could be read; true when the workbook is open (what
    // could not be read whole is in LoadedBook::problem). The calculation begins on the worker at once.
    void finished(bool ok, const QString &message);
    // What the calculation has worked out (the last batch says so).
    void calcBatch(const std::shared_ptr<jp::crunch::CalcBatch> &batch);

private:
    // What the passes of the calculation remember of each other, for the batch that ends each (the worker's loop and the in-thread pass both keep it, and share the rules that use it).
    struct PassBook {
        bool everCircular = false, lastDue = false;
        qint64 lastCircular = 0;
        bool lastOver = false, passOver = false;   // (a pass took the steps it may, or formulas still have the error for want of them: said in the last batch of every pass that leaves any)
        bool lastTook = false;                      // (the last pass itself took the steps it may)
        std::vector<jp::office::sheet::Calculation::CircularCell> lastCells;
        bool first = true;   // (the first pass is made even when nothing is to be worked out, so that the window is told it is over)
        qint64 toldEpoch = -1, lastCalcEpoch = -1, circles = 0;   // (by hand: the changes the window has been told of; and the formulas found in circles since the pass began)
    };
    struct State {
        std::atomic<bool> cancel{false};      // everything stops
        std::atomic<bool> stopCalc{false};    // the calculation stops (set too when everything does)
        std::atomic<bool> redo{false};        // work every formula out again at the next slice
        std::atomic<int> pending{0};          // batches sent and not yet taken
        std::atomic<int> pace{0};
        std::atomic<int> calcPace{0};
        std::atomic<bool> serving{false};     // the workbook is read whole and the worker is ready to work formulas out for the window
        std::mutex model;                     // the worker has it while it works formulas out (a slice at a time); the window has it while it changes cells
        std::condition_variable wake;         // the worker waits on it (with `model`) for something to work out
        std::atomic<int> holds{0};            // the window wants the model: the worker lets go of it at once and keeps off it
        std::atomic<bool> halt{false};        // the calculation's flag to stop: set while it is stopped (stopCalc) or a hold is wanted (holds)
        std::atomic<qint64> changes{0};       // changes made (see changesMade)
        std::atomic<qint64> holdWakes{0};     // holds let go with a change, which woke the worker (see holdWakes)
        std::atomic<qint64> holdsMade{0};     // holds taken (see holdsTaken)
        std::atomic<int> refuse{0};           // holds to refuse (see refuseHolds)
        std::atomic<bool> manual{false};      // the workbook is worked out by hand
        std::atomic<bool> manualAllowed{true};
        std::atomic<bool> neverFollowLinks{false};
        std::atomic<int> sheetCalc{-1};       // a sheet whose formulas are to be worked out (by hand)
        std::atomic<bool> urgent{false};      // a change was made: the first values it makes go to the window as soon as they are there
        std::atomic<int> tablesAutomatic{-1}; // the window's word on whether what-if tables are worked out with the formulas (1 yes, 0 no), or -1: it has said nothing, and the file's setting stands
        bool inThread = false;                // no worker: see setInThread
        qint64 sliceSteps = kInThreadSliceSteps;   // (the in-thread pass: the steps of a slice, and the slices it may take; set for the read, a test changes them)
        int maxSlices = kInThreadMaxSlices;
        qint64 lastSteps = 0;
        int lastSlices = 0;                   // the slices the last in-thread pass took
        PassBook book;                        // what the passes remember of each other (both ways of working share it)
        void updateHalt() { halt.store(stopCalc.load() || holds.load() > 0 || cancel.load()); }
    };
    static void run(const QString &path, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv, const QByteArray &blank, const std::shared_ptr<QString> &password, const std::shared_ptr<const QByteArray> &held, std::shared_ptr<LoadedBook> result, std::shared_ptr<State> state, QPointer<WorkbookLoader> self);
    static void serve(const std::shared_ptr<LoadedBook> &result, const std::shared_ptr<State> &state, const QPointer<WorkbookLoader> &self);
    // The rules of a pass, which the worker and the in-thread mode share: what is asked for and whether a pass is made now; what is remembered when it has been made; the batch that tells it; and the
    // hand-over of a batch to the window (the blocks spilled before it become the ones the window reads; the cells a block let go of are taken with the worker held back).
    static bool planPass(State &state, jp::office::sheet::Calculation *calc, PassBook &book, bool *asked, bool *askedAll, bool *paused);
    static void endPass(State &state, jp::office::sheet::Calculation *calc, PassBook &book, bool paused, bool asked, bool askedAll, bool stopped, qint64 epoch);
    static std::shared_ptr<CalcBatch> makeBatch(jp::office::sheet::Calculation *calc, PassBook &book, std::vector<jp::grid::ValueStore::Item> &items, bool last, bool stopped, qint64 epoch, qint64 total, qint64 dirty,
                                                std::vector<quint32> &&epochs);
    static void deliverBatch(const std::shared_ptr<LoadedBook> &result, WorkbookLoader *self, const std::shared_ptr<CalcBatch> &batch);
    bool runPassHere();   // (the in-thread mode: one pass)
    void begin(const QString &path, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv, const QByteArray &blank, const QString &password = QString(), const std::shared_ptr<const QByteArray> &held = nullptr);
    void startThread(std::function<void()> work, const std::shared_ptr<State> &state);
    // Everything the worker does stops (and it is woken to see so).
    static void stopAll(State &state);
    std::shared_ptr<QThread> m_thread;
    std::shared_ptr<LoadedBook> m_result;
    std::shared_ptr<State> m_state;
    int m_pace = 0;
    int m_calcPace = 0;
    bool m_manualAllowed = true;
    bool m_neverFollowLinks = false;
    bool m_inThread = false;
    qint64 m_sliceSteps = kInThreadSliceSteps;
    int m_maxSlices = kInThreadMaxSlices;
    bool m_settling = false;
    std::vector<jp::grid::ValueStore::Item> m_hereItems;   // (the values a pass in the in-thread mode has made: the result sink fills them)
    int m_tablesAutomatic = -1;           // (the same, kept for the next read)
};

} // namespace jp::crunch
