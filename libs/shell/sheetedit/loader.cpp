#include "sheetedit/loader.h"
#include "app/shutdown.h"
#include "core/syslocale.h"
#include "sheet/externalbooks.h"
#include "sheet/foreignbook.h"
#include "sheet/drawing.h"
#include "sheet/xlsxbase.h"
#include "io/crypto.h"

#include "office/package.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMetaObject>
#include <QRegularExpression>
#include <QThread>

#include "core/threadtime.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <mutex>
#include <vector>

namespace jp::crunch {

using namespace jp::office;
using namespace jp::office::sheet;

namespace {
}

int firstSheetToShow(const WorkbookInfo &info)
{
    auto shown = [&](int i) { return i >= 0 && i < info.sheets.size() && info.sheets[i].state == SheetState::Visible && info.sheets[i].kind == SheetKind::Worksheet; };
    if (shown(info.activeTab)) return info.activeTab;
    for (int i = 0; i < info.sheets.size(); ++i)
        if (shown(i)) return i;
    for (int i = 0; i < info.sheets.size(); ++i)
        if (info.sheets[i].state == SheetState::Visible) return i;
    return info.sheets.isEmpty() ? -1 : 0;
}

namespace {

// Workers that were stopped and are still going: waited for when the program ends (a thread must not be destroyed while it runs). A worker that was never stopped (its window was never
// closed: a program that ends with a window open, as one that saves a picture of it and quits does) is told to stop first, or the program would wait for it for ever.
struct Janitor {
    struct Worker {
        std::shared_ptr<QThread> thread;
        std::function<void()> stop;
    };
    std::mutex mutex;
    std::vector<Worker> workers;
    void add(const std::shared_ptr<QThread> &t, std::function<void()> stop)
    {
        std::lock_guard<std::mutex> lock(mutex);
        workers.erase(std::remove_if(workers.begin(), workers.end(), [](const Worker &x) { return x.thread->isFinished(); }), workers.end());
        workers.push_back({t, std::move(stop)});
    }
    // Every worker is told to stop, and each is waited for until the time given is used; how many are still going is the answer.
    int stopAll(int budgetMs)
    {
        std::vector<Worker> all;
        {
            std::lock_guard<std::mutex> lock(mutex);
            all = workers;
        }
        for (const Worker &w : all)
            if (w.stop) w.stop();
        QElapsedTimer clock;
        clock.start();
        int left = 0;
        for (const Worker &w : all)
            if (!w.thread->wait(static_cast<unsigned long>(std::max<qint64>(0, budgetMs - clock.elapsed())))) ++left;
        return left;
    }
};

// (made with new and never deleted, and ended by a step of jp::shutdownServices: a static's destructor that waits for a thread is stuck for ever on Windows when the thread was ended
// first, app/shutdown.h)
Janitor &janitor()
{
    static Janitor *j = [] {
        auto *made = new Janitor;
        jp::addShutdownStep([made](int budgetMs) { return made->stopAll(budgetMs); });
        return made;
    }();
    return *j;
}

} // namespace

WorkbookLoader::WorkbookLoader(QObject *parent) : QObject(parent) {}

WorkbookLoader::~WorkbookLoader() { cancel(); }

bool WorkbookLoader::isRunning() const { return m_thread && m_thread->isRunning(); }

namespace {
std::atomic<int> g_workers{0};
std::atomic<int> g_waitPolls{0};
std::atomic<qint64> g_holdWaits{0};
std::mutex g_hookMutex;
std::function<void()> g_startHook;
}

int WorkbookLoader::workersRunning() { return g_workers.load(); }

void WorkbookLoader::noteHoldWait() { ++g_holdWaits; }

qint64 WorkbookLoader::holdWaitsForTest() { return g_holdWaits.load(); }

void WorkbookLoader::stopAll(State &state)
{
    state.cancel = true;
    state.stopCalc = true;
    state.halt = true;
    state.wake.notify_all();
}

void WorkbookLoader::cancel()
{
    if (m_state) stopAll(*m_state);
    if (m_state && m_state->inThread && m_result && m_result->calc) {   // (nothing else runs it: the sink that points here goes)
        m_result->calc->setResultSink(nullptr);
        m_result->calc->setCancel(nullptr);
    }
    m_thread.reset();   // (the janitor keeps it until it is over)
}

bool WorkbookLoader::cancelAndWait(int maxPolls)
{
    if (m_state) stopAll(*m_state);
    const std::shared_ptr<QThread> thread = std::move(m_thread);
    m_thread.reset();
    if (!thread) return true;
    for (int i = 0; i < maxPolls; ++i) {
        if (thread->wait(50)) return true;
        ++g_waitPolls;
    }
    return thread->isFinished();   // (a worker that is still going is left to the janitor)
}

void WorkbookLoader::setStartHookForTest(std::function<void()> hook)
{
    std::lock_guard<std::mutex> lock(g_hookMutex);
    g_startHook = std::move(hook);
    g_waitPolls = 0;
}

int WorkbookLoader::waitPollsForTest() { return g_waitPolls.load(); }

void WorkbookLoader::stopCalculation()
{
    if (!m_state || m_state->inThread) return;   // (in-thread: nothing runs between calls)
    m_state->stopCalc = true;
    m_state->updateHalt();
    m_state->wake.notify_all();
}

void WorkbookLoader::setPace(int micros)
{
    m_pace = micros;
    if (m_state) m_state->pace = micros;
}

void WorkbookLoader::setCalcPace(int micros)
{
    m_calcPace = micros;
    if (m_state) m_state->calcPace = micros;
}

void WorkbookLoader::startThread(std::function<void()> work, const std::shared_ptr<State> &state)
{
    m_thread = std::shared_ptr<QThread>(QThread::create([work] {
        ++g_workers;
        work();
        --g_workers;
    }));
    janitor().add(m_thread, [state] { stopAll(*state); });
    m_thread->start();
}

void WorkbookLoader::start(const QString &path, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv, const QString &password, const std::shared_ptr<const QByteArray> &held) { begin(path, csv, QByteArray(), password, held); }

void WorkbookLoader::startBlank(const BlankDefaults &defaults)
{
    if (m_inThread) {
        QString why;
        startBytes(blankWorkbookBytes(defaults), &why);
        return;
    }
    begin(QString(), nullptr, blankWorkbookBytes(defaults));
}

bool WorkbookLoader::setInThread(bool on)
{
    if (m_state) return m_inThread == on;   // (not switched in the middle of a session)
    m_inThread = on;
    if (on) m_manualAllowed = false;   // (a hosted sheet is always automatic: a file's setting to be worked out by hand is kept for the save and ignored for calculating)
    return true;
}

void WorkbookLoader::setSlicesForTest(qint64 steps, int maxSlices)
{
    m_sliceSteps = steps;
    m_maxSlices = maxSlices;
}

bool WorkbookLoader::startBytes(const QByteArray &bytes, QString *why)
{
    QString problem;
    if (m_inThread) {
        cancel();
        m_state = std::make_shared<State>();
        m_state->inThread = true;
        m_state->sliceSteps = m_sliceSteps;
        m_state->maxSlices = m_maxSlices;
        m_state->manualAllowed = m_manualAllowed;
        m_state->neverFollowLinks = m_neverFollowLinks;
        m_state->tablesAutomatic = m_tablesAutomatic;
        m_result = std::make_shared<LoadedBook>();
        m_result->neverFollowLinks = m_neverFollowLinks;
        const std::shared_ptr<LoadedBook> result = m_result;
        const std::shared_ptr<State> state = m_state;
        const auto cancelled = [state] { return state->cancel.load(); };
        auto refuse = [&](const QString &text) {
            if (why) *why = text;
            result->workerEnded = true;
            Q_EMIT finished(false, text);
            return false;
        };
        if (bytes.size() > kInThreadMaxBytes) return refuse(QCoreApplication::translate("jp::crunch::Loader", "This workbook is too large to edit here."));
        if (!loadFirstScreen(QString(), result.get(), cancelled, &problem, nullptr, bytes, QString(), true)) return refuse(problem);
        Q_EMIT firstScreen();
        if (!loadWhole(result.get(), cancelled, nullptr, &state->cancel, &state->pace, true, &problem, state->neverFollowLinks.load())) return refuse(problem);
        if (const int word = state->tablesAutomatic.load(); word >= 0 && result->calc) result->calc->setDataTablesAutomatic(word != 0);
        state->manual = state->manualAllowed.load() && result->book && result->book->info().calcMode == jp::office::sheet::CalcMode::Manual && !result->book->info().fullCalcOnLoad && !result->book->info().calcUnfinished;
        Calculation *calc = result->calc.get();
        calc->setWorkerThread(0);   // (no worker serves: nothing is checked but that a change is made with a Hold)
        calc->stageSpills(false);
        calc->setCancel(&state->halt);
        calc->setResultSink([this, calc](int sheet, quint32 rowId, quint32 colId, const jp::calc::Value &v) {
            jp::grid::ValueStore::Item it;
            it.sheet = sheet;
            it.row = rowId;
            it.col = colId;
            it.epoch = calc->structEpoch(sheet);
            it.value = v;
            m_hereItems.push_back(std::move(it));
        });
        state->serving = true;
        Q_EMIT finished(true, QString());
        // (the first pass works every formula out, and the window is told it is over, as the worker does it)
        settle();
        result->workerEnded = true;
        return true;
    }
    if (bytes.size() > kMaxOpenFileBytes) {
        if (why) *why = QCoreApplication::translate("jp::crunch::Loader", "This file is too large to open.");
        return false;
    }
    begin(QString(), nullptr, bytes);
    return true;
}

void WorkbookLoader::begin(const QString &path, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv, const QByteArray &blank, const QString &password, const std::shared_ptr<const QByteArray> &held)
{
    cancel();
    m_state = std::make_shared<State>();
    m_state->manualAllowed = m_manualAllowed;
    m_state->neverFollowLinks = m_neverFollowLinks;
    m_state->pace = m_pace;
    m_state->calcPace = m_calcPace;
    m_state->tablesAutomatic = m_tablesAutomatic;
    m_result = std::make_shared<LoadedBook>();
    m_result->path = path;
    const std::shared_ptr<LoadedBook> result = m_result;
    const std::shared_ptr<State> state = m_state;
    const QPointer<WorkbookLoader> self(this);
    // (the worker holds the password for the read of the file and no longer)
    const auto secret = std::make_shared<QString>(password);
    startThread([path, csv, blank, secret, held, result, state, self] { run(path, csv, blank, secret, held, result, state, self); }, state);
}

bool WorkbookLoader::recalculate()
{
    if (!m_result || !m_state || !m_result->calc || m_state->cancel.load() || !m_state->serving.load()) return false;
    m_state->stopCalc = false;
    m_state->updateHalt();
    m_state->redo = true;
    m_state->urgent = true;
    ++m_state->changes;
    m_state->wake.notify_all();
    if (m_state->inThread) settle();
    return true;
}

bool WorkbookLoader::recalculateSheet(int sheet)
{
    if (!m_result || !m_state || !m_result->calc || m_state->cancel.load() || !m_state->serving.load() || sheet < 0) return false;
    m_state->stopCalc = false;
    m_state->updateHalt();
    m_state->sheetCalc = sheet;
    m_state->urgent = true;
    ++m_state->changes;
    m_state->wake.notify_all();
    if (m_state->inThread) settle();
    return true;
}

void WorkbookLoader::setManual(bool manual)
{
    if (!m_state) return;
    if (m_state->inThread && manual) return;
    m_state->manual = manual;
    m_state->wake.notify_all();
    if (m_state->inThread && !manual) settle();   // (going back to automatic works out what waits)
}

void WorkbookLoader::setTablesAutomatic(bool automatic)
{
    m_tablesAutomatic = automatic ? 1 : 0;
    if (m_state) m_state->tablesAutomatic = m_tablesAutomatic;   // (the worker puts it in the calculation as soon as there is one)
    if (m_result && m_result->calc) m_result->calc->setDataTablesAutomatic(automatic);
}

qint64 WorkbookLoader::changesMade() const { return m_state ? m_state->changes.load() : 0; }

qint64 WorkbookLoader::holdsTaken() const { return m_state ? m_state->holdsMade.load() : 0; }

WorkbookLoader::Hold::Hold(std::shared_ptr<State> state, jp::office::sheet::Calculation *calc) : m_state(std::move(state)), m_calc(calc)
{
    ++m_state->holds;
    ++m_state->holdsMade;
    m_state->updateHalt();
    m_state->model.lock();
    m_calc->mutationGuard().enter();
    m_calc->releaseStrays();   // (the cells of a loaded spill that its block let go of: the worker may not take them from the store, and is held back now)
}

WorkbookLoader::Hold::~Hold()
{
    if (m_changed) {
        ++m_state->changes;
        m_state->urgent = true;
        // an edit made after a stop (Esc) is worked out: the stop was of the calculation that was going
        m_state->stopCalc = false;
    }
    --m_state->holds;
    m_state->updateHalt();
    m_calc->mutationGuard().leave();
    m_state->model.unlock();
    if (m_changed) {   // (a hold that changed nothing gives the worker nothing to wake for)
        ++m_state->holdWakes;
        m_state->wake.notify_all();
    }
}

bool WorkbookLoader::holdingHere() const { return m_result && m_result->calc && m_result->calc->mutationGuard().heldHere(); }

bool WorkbookLoader::canHold() const { return m_result && m_state && m_result->calc && !m_state->cancel.load() && m_state->serving.load(); }

void WorkbookLoader::refuseHolds(int count)
{
    if (m_state) m_state->refuse = count;
}

std::unique_ptr<WorkbookLoader::Hold> WorkbookLoader::hold()
{
    if (!m_result || !m_state || !m_result->calc || m_state->cancel.load() || !m_state->serving.load()) return nullptr;
    if (m_state->refuse.load() > 0) {
        --m_state->refuse;
        return nullptr;
    }
    if (m_result->calc->mutationGuard().heldHere()) {   // (a second hold on one thread would wait for the first for ever)
        m_result->calc->mutationGuard().reentered("WorkbookLoader::hold");
        return nullptr;
    }
    return std::unique_ptr<Hold>(new Hold(m_state, m_result->calc.get()));
}

// The SHA-256 of the file's bytes (empty if it can't be read).
QByteArray fileDigest(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return QByteArray();
    return h.result();
}

bool loadFirstScreen(const QString &path, LoadedBook *out, const std::function<bool()> &cancelled, QString *why, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv, const QByteArray &blank,
                     const QString &password, bool inThread, const std::shared_ptr<const QByteArray> &held)
{
    QElapsedTimer total;
    total.start();
    out->path = path;
    auto book = std::make_shared<Workbook>();
    // (the read can be stopped while a large document's styles and settings are read, and while its sheets are)
    Limits limits;
    limits.cancelled = cancelled;
    limits.richText = true;   // (the runs of formatting inside texts are kept: they are drawn, edited, and written back)
    limits.csv = csv;
    limits.password = password;
    if (inThread) {
        // (the bytes are another party's, and are read for a page: the small limits, which the reader counts as it goes)
        limits.fileBytes = kInThreadMaxBytes;
        limits.cellsPerSheet = 2 * kInThreadMaxCells;   // (a hard stop; the cells of all the sheets are counted, to kInThreadMaxCells, as the whole is read)
        limits.sheets = kInThreadMaxSheets;
    }
    if (!blank.isEmpty()) {
        office::Package package;
        if (!package.readLazy(blank, why, inThread ? kInThreadMaxInflated : Package::kLazyMaxInflated) || !book->open(package, why, limits)) return false;
    } else if (held ? !book->openBytes(*held, path, why, limits) : !book->openFile(path, why, limits)) {
        out->passwordNeed = book->passwordNeed();
        return false;   // (any kind: the package of XML parts, the older binary form, or another format)
    }
    {
        // a file whose sheets are all hidden would open with no tab to work in: its first sheet is shown
        const WorkbookInfo &info = book->info();
        int first = -1;
        bool anyShown = false;
        for (const int i : info.order) {
            if (i < 0 || i >= info.sheets.size() || info.sheets[i].deleted) continue;
            if (info.sheets[i].state == SheetState::Visible) anyShown = true;
            if (first < 0) first = i;
        }
        if (!anyShown && first >= 0) book->setSheetState(first, SheetState::Visible);
    }
    book->pivots();   // (the same for the pivot tables: only where they are is read here; GETPIVOTDATA asks the book from the worker)
    book->tables();   // (read now: the worker looks at the tables as it works formulas out, and the window changes them, neither of which may be the first to read them)
    // (the drawing objects of an OpenDocument spreadsheet, and the pictures of a workbook of the older binary form, are shown from a package made of them: the window's objects are read from one)
    if (book->isConverted()) {
        std::shared_ptr<const std::vector<std::vector<jp::office::sheet::HeldObject>>> held;
        book->setObjectPackage(jp::office::sheet::makeObjectPackage(*book, &held));
        book->setHeldObjects(held);   // (the objects the file held are the window's objects: a file written from it has them as such)
    }
    book->hasSurfaceCharts();   // (looked for now, on this thread: the window asks when the open is over)
    out->book = book;
    out->protectedFile = book->wasProtected();
    out->defaultPasswordOnly = book->openedWithDefaultPassword();
    out->diskDigest = book->fileDigest();   // (of the bytes the reader read, not of a second read of the file)
    out->notRead = book->skippedFeatures();
    const int shownSheet = firstSheetToShow(book->info());
    if (shownSheet < 0) {
        *why = QCoreApplication::translate("jp::crunch::Loader", "The workbook has no sheets.");
        return false;
    }
    // the rows the sheet's view shows (and its frozen rows), from where it begins: not the first rows of the sheet, which it may be scrolled far from
    auto preview = std::make_shared<Sheet>();
    book->readSheet(shownSheet, preview.get(), [&cancelled](qint64) { return !cancelled(); }, -1, kFirstScreenRows);
    out->preview = preview;
    out->previewSheet = shownSheet;
    out->previewGeometry = jp::grid::GridSheet::makeGeometry(*preview, book->styles());
    out->firstScreenMs = total.elapsed();
    return true;
}

bool loadWhole(LoadedBook *out, const std::function<bool()> &cancelled, const std::function<void(int, qint64)> &progress, const std::atomic<bool> *cancelFlag, const std::atomic<int> *pace, bool inThread,
               QString *refused, bool neverFollowLinks)
{
    QElapsedTimer total;
    total.start();
    CalcOptions options;
    options.keepApart = true;                  // what the engine cannot work out keeps the result the file stored
    options.keepStoredFirst = true;            // and FORECAST.ETS results of the file stay as stored until a cell they read changes
    options.workOutWhatHasNoResult = true;     // and a formula the file stored no result for is worked out (a program that wrote the file may not have)
    options.workOutVolatile = true;            // and NOW, TODAY, and RAND show the answer of the moment, not the one the file stored
    options.goRoundCircles = true;             // and a circle is gone round when the workbook is set to
    options.workOutTables = true;              // and the columns of tables are worked out (a formula that names them is no longer kept as the file has it)
    options.workOutDataTables = true;          // and so are the cells of what-if tables (the yardstick of the tools leaves them as the file has them)
    if (inThread) {
        options.recalcWorkLimit = kInThreadRecalcSteps;   // (a recalculation that takes this many steps gives the formulas it has not worked out the error: see kInThreadRecalcSteps)
        options.workLimit = kInThreadFormulaSteps;         // (and a formula that goes past its own bound has it)
        options.errorWhenRefused = true;
    }
    // (the links to other workbooks of an .xlsx file: its formulas that read them are kept as the file stored them until the person updates the links, and are worked out from the stored values or the source after)
    // (a workbook read from the older binary form or an OpenDocument file has its links listed the same way, in the numbers its formulas use, so a link a person adds comes after them)
    out->externals = jp::office::sheet::ExternalBooks::read(*out->book, out->path.isEmpty() ? QString() : QFileInfo(out->path).absolutePath(), out->path.isEmpty() ? QDateTime() : QFileInfo(out->path).lastModified());
    // (a workbook with no links has the list too: a formula typed with the name of an open workbook makes the first)
    if (!out->externals) out->externals = std::make_shared<jp::office::sheet::ExternalBooks>();
    if (out->neverFollowLinks || neverFollowLinks) out->externals->setNeverRead(true);   // (before the calculation is made: no file is asked about, none is read)
    options.externals = out->externals;
    auto calc = std::make_unique<Calculation>(*out->book, options);
    calc->setFilePath(out->path);
    calc->setSpillIndexRequired(!inThread);   // (a worker serves it: the window reads the cells beside it, so a spill is never made of store cells)
    calc->setDataTablesAutomatic(out->book->info().calcMode == jp::office::sheet::CalcMode::Auto);   // (a workbook set to leave tables by hand has them as the file stored them until asked)
    calc->setCancel(cancelFlag);
    QElapsedTimer sinceTold;
    sinceTold.start();
    // (in-thread: the cells of all the sheets are counted as they are read, and the read stops soon after the number is passed)
    int countedSheet = -1;
    qint64 cellsBefore = 0, cellsOfSheet = 0;
    bool tooMany = false;
    calc->setProgress([&](int sheet, qint64 cells) {
        if (cancelled()) return false;
        if (inThread) {
            if (sheet != countedSheet) {
                cellsBefore += cellsOfSheet;
                countedSheet = sheet;
            }
            cellsOfSheet = cells;
            if (cellsBefore + cells > kInThreadMaxCells) {
                tooMany = true;
                return false;
            }
        }
        out->cellsRead = cells;
        if (pace && pace->load() > 0) QThread::usleep(ulong(pace->load()));
        while (pace && pace->load() < 0 && !cancelled()) QThread::usleep(200);   // (held, for a test: until the pace is set to 0 or more, or the read is cancelled)
        if (progress && (cells == 0 || sinceTold.elapsed() > 100)) {
            sinceTold.restart();
            progress(sheet, cells);
        }
        return true;
    });
    const bool whole = calc->load();
    calc->setProgress(nullptr);
    calc->setCancel(nullptr);
    if (cancelled()) return false;
    if (inThread) {
        const auto refuse = [&](const QString &why) {
            if (refused) *refused = why;
            return false;
        };
        qint64 cellsAll = 0;
        for (int i = 0; i < calc->sheetCount(); ++i) cellsAll += qint64(calc->sheet(i).cells.cellCount());
        if (tooMany || cellsAll > kInThreadMaxCells) return refuse(QCoreApplication::translate("jp::crunch::Loader", "This workbook has more than %1 cells in all its sheets, which is too many to edit here.").arg(jp::workerLocale().toString(kInThreadMaxCells)));
        if (!whole) return refuse(QCoreApplication::translate("jp::crunch::Loader", "This workbook could not be read completely, so it can't be edited here."));
        if (calc->formulaCount() > kInThreadMaxFormulas) return refuse(QCoreApplication::translate("jp::crunch::Loader", "This workbook has more than %1 formulas in all its sheets, which is too many to edit here.").arg(jp::workerLocale().toString(kInThreadMaxFormulas)));
        // (a table declared over more rows than a sheet may hold cells is refused as the cells are: a formula typed in one of its columns would fill all of them)
        for (const jp::office::sheet::Table &t : out->book->tables())
            if (qint64(t.dataLast()) - qint64(t.row1) + 1 > kInThreadMaxCells) return refuse(QCoreApplication::translate("jp::crunch::Loader", "This workbook has a table with more than %1 rows, which is too many to edit here.").arg(jp::workerLocale().toString(kInThreadMaxCells)));
    }
    if (!whole) out->problem = QCoreApplication::translate("jp::crunch::Loader", "Some of the workbook could not be read whole: %1.").arg(calc->notWhole().join(QStringLiteral(", ")));
    // the grid's geometry of each sheet
    out->geometry.assign(size_t(out->book->info().sheets.size()), nullptr);
    out->notes.assign(size_t(out->book->info().sheets.size()), {});
    out->notesTruncated.assign(size_t(out->book->info().sheets.size()), false);
    jp::office::sheet::NoteReadContext notesContext;   // (a comments part that more sheets than one name is read once, and the characters are counted for the workbook)
    for (int i = 0; i < out->book->info().sheets.size(); ++i) {
        if (cancelled()) return false;
        if (out->book->info().sheets[i].kind != SheetKind::Chartsheet) out->geometry[size_t(i)] = jp::grid::GridSheet::makeGeometry(calc->sheet(i), out->book->styles());
        if (out->book->info().sheets[i].kind == SheetKind::Worksheet) {
            bool truncated = false;
            // (a workbook from an OpenDocument file has its notes in the sheets just read: they are taken from them, and the sheets are not read again)
            const jp::office::sheet::Sheet &model = calc->sheet(i);
            if (out->book->isConverted() && !model.partial) out->notes[size_t(i)] = jp::office::sheet::noteInfosOf(model, jp::office::sheet::kMaxModelNotes, &truncated, &notesContext);
            else out->notes[size_t(i)] = readSheetNoteInfos(*out->book, i, &truncated, jp::office::sheet::kMaxModelNotes, &notesContext);
            out->notesTruncated[size_t(i)] = truncated;
        }
    }
    out->calc = std::move(calc);
    out->loadMs = out->firstScreenMs + total.elapsed();
    return true;
}

QString fileKind(const QString &path)
{
    static const QStringList kinds = {QStringLiteral("xlsx"), QStringLiteral("xlsm"), QStringLiteral("xltx"), QStringLiteral("xltm"), QStringLiteral("xlam"), QStringLiteral("xls"), QStringLiteral("ods"), QStringLiteral("fods"), QStringLiteral("csv"), QStringLiteral("tsv"), QStringLiteral("txt")};
    const QString ending = QFileInfo(path).suffix().toLower();
    return kinds.contains(ending) ? ending : QStringLiteral("other");
}

// What is asked of a pass, and whether one is made now (the worker asks as it wakes; the in-thread mode asks as it settles). False when there is nothing to do.
bool WorkbookLoader::planPass(State &state, Calculation *calc, PassBook &book, bool *asked, bool *askedAll, bool *paused)
{
    *asked = *askedAll = false;
    if (state.redo.exchange(false)) {
        calc->invalidateAll();
        *asked = *askedAll = true;
    }
    if (const int sheet = state.sheetCalc.exchange(-1); sheet >= 0) {
        calc->invalidateSheet(sheet);
        *asked = true;
    }
    // (by hand: nothing is worked out but what was asked for; the window is told, once for each change, whether formulas wait)
    *paused = state.manual.load() && !*asked;
    if (*paused && !book.first && state.changes.load() == book.toldEpoch) return false;
    // (a change that left nothing dirty still gets a pass, an empty one, so that the window is told all of it is worked out; a pass that was under way when the change came told of an older one)
    const bool unTold = !state.manual.load() && state.changes.load() != book.toldEpoch;
    if (!*paused && !book.first && (state.stopCalc.load() || (!calc->isDirty() && !unTold))) return false;
    book.first = false;
    return true;
}

// What a pass that is over leaves to the batch that tells it: the epoch it worked out to, the circles, whether formulas wait, whether it took the steps it may.
void WorkbookLoader::endPass(State &state, Calculation *calc, PassBook &book, bool paused, bool asked, bool askedAll, bool stopped, qint64 epoch)
{
    book.toldEpoch = std::max(book.toldEpoch, epoch);
    if (book.circles > 0) book.everCircular = true;
    // (formulas wait when the workbook is worked out by hand and something was changed since all of it was last worked out; one sheet worked out leaves it so while anything else waits)
    if (paused || askedAll || !state.manual.load()) {
        if (!paused) book.lastCalcEpoch = epoch;
        else if (book.lastCalcEpoch < 0) book.lastCalcEpoch = epoch;
    }
    book.lastDue = state.manual.load() && state.changes.load() > book.lastCalcEpoch && !(asked && !askedAll && !calc->isDirty());
    book.lastCells.clear();
    book.lastCircular = book.everCircular && !stopped ? calc->circularCells(&book.lastCells, 10000) : 0;
    book.lastTook = book.passOver && !stopped;
    book.lastOver = (book.passOver || calc->refusedCount() > 0) && !stopped;   // (formulas with the error for want of steps keep saying so until they are worked out)
    book.passOver = false;
}

std::shared_ptr<CalcBatch> WorkbookLoader::makeBatch(Calculation *calc, PassBook &book, std::vector<jp::grid::ValueStore::Item> &items, bool last, bool stopped, qint64 epoch, qint64 total, qint64 dirty, std::vector<quint32> &&epochs)
{
    auto batch = std::make_shared<CalcBatch>();
    batch->items.swap(items);
    batch->percent = last && !stopped ? 100 : int(std::max<qint64>(0, 100 - 100 * dirty / total));
    batch->last = last;
    batch->stopped = stopped;
    batch->epoch = epoch;
    batch->workerCpuMicros = jp::threadCpuMicros();
    batch->epochs = std::move(epochs);
    batch->spillSeq = calc->spillSeq();
    batch->due = last && book.lastDue;
    batch->circular = last ? book.lastCircular : 0;
    batch->overBudget = last && book.lastOver;
    if (last) batch->circleCells = book.lastCells;
    return batch;
}

// (the blocks that were published before these values were sent become the ones the window reads, with the values that fill them; and the cells a block let go of, which the worker may not take from the
// store, are taken now, with the worker held back, as the window takes the batch)
void WorkbookLoader::deliverBatch(const std::shared_ptr<LoadedBook> &result, WorkbookLoader *self, const std::shared_ptr<CalcBatch> &batch)
{
    if (result->calc) {
        result->calc->adoptSpills(batch->spillSeq);
        if (result->calc->hasStrays() && !self->holdingHere()) auto hold = self->hold();
    }
    Q_EMIT self->calcBatch(batch);
}

// The worker, once the workbook is read whole: it works the formulas out for the window, a slice at a time, and tells it the values in batches; when there is nothing to work out it waits,
// and works out what the window changes (a hold let go with a change) and what F9 asks for, until it is cancelled.
void WorkbookLoader::serve(const std::shared_ptr<LoadedBook> &result, const std::shared_ptr<State> &state, const QPointer<WorkbookLoader> &self)
{
    Calculation *calc = result->calc.get();
    if (!calc) return;
    auto sendBatch = [&](const std::shared_ptr<CalcBatch> &batch) {
        if (state->cancel.load()) return;
        ++state->pending;
        QMetaObject::invokeMethod(QCoreApplication::instance(), [state, self, batch, result] {
            if (!state->cancel.load() && self) deliverBatch(result, self, batch);
            --state->pending;
        }, Qt::QueuedConnection);
    };
    calc->stageSpills(true);
    result->calcThread = quintptr(QThread::currentThreadId());
    std::vector<jp::grid::ValueStore::Item> items;
    calc->setCancel(&state->halt);
    calc->setResultSink([&items, calc](int sheet, quint32 rowId, quint32 colId, const jp::calc::Value &v) {
        jp::grid::ValueStore::Item it;
        it.sheet = sheet;
        it.row = rowId;
        it.col = colId;
        it.epoch = calc->structEpoch(sheet);   // (the cell is named by ids, which an edit of rows or columns does not change: a value in flight lands where the cell is; an edit that moves cells stamps them)
        it.value = v;
        items.push_back(std::move(it));
    });
    QElapsedTimer sinceSent;
    sinceSent.start();
    std::unique_lock<std::mutex> lock(state->model);
    PassBook &book = state->book;
    // (the values are sent without the model: sending can wait for the window to take what it has)
    auto flush = [&](bool last, bool stopped, qint64 epoch) {
        const qint64 total = std::max<qint64>(1, calc->formulaCount());
        const qint64 dirty = calc->dirtyCount();
        std::vector<quint32> epochs;   // (read with the model: the window changes the sheets and their epochs when it has it)
        for (int i = 0; i < calc->sheetCount(); ++i) epochs.push_back(calc->structEpoch(i));
        lock.unlock();
        sendBatch(makeBatch(calc, book, items, last, stopped, epoch, total, dirty, std::move(epochs)));
        sinceSent.restart();
        state->urgent = false;
        // (the window is given time to take what it has: a worker that is far ahead of it only makes more for it to hold)
        while (!last && state->pending.load() >= kMaxBatchesWaiting && !state->stopCalc.load() && !state->cancel.load() && state->holds.load() == 0) QThread::usleep(500);
    };
    for (;;) {
        // wait for something to work out (the wait ends at least every so often, in case a request came between looking and waiting)
        if (!book.first) {
            result->calcIdle = true;
            state->wake.wait_for(lock, std::chrono::milliseconds(50), [&] {
                return state->cancel.load() || state->redo.load() || state->sheetCalc.load() >= 0 || (state->manual.load() ? state->changes.load() != book.toldEpoch : !state->stopCalc.load() && calc->isDirty());
            });
        }
        if (state->cancel.load()) break;
        bool asked = false, askedAll = false, paused = false;
        if (!planPass(*state, calc, book, &asked, &askedAll, &paused)) continue;
        result->calcIdle = false;
        bool stopped = false;
        qint64 epoch = 0;
        if (paused) {
            // (by hand: a formula typed or edited is worked out at once, with what it needs that is not worked out; what reads it waits for the key)
            epoch = state->changes.load();
            for (;;) {
                const Calculation::Progress p = calc->recalculateFresh(0, nullptr, kSliceMicros);
                if (p.finished || state->cancel.load()) break;
                if (p.cancelled) calc->settle();
                lock.unlock();
                while (state->holds.load() > 0 && !state->cancel.load()) QThread::usleep(20);
                lock.lock();
            }
        } else for (;;) {
            const Calculation::Progress p = calc->recalculate(0, nullptr, kSliceMicros);
            book.circles += p.circular;
            if (p.overBudget) book.passOver = true;
            if (p.cancelled) {
                if (state->stopCalc.load() || state->cancel.load()) {
                    stopped = true;
                    break;
                }
                // a hold is wanted: what the stop left to put right is put right, the model is let go, and taken again when the window has done
                calc->settle();
                lock.unlock();
                while (state->holds.load() > 0 && !state->cancel.load()) QThread::usleep(20);
                lock.lock();
                continue;
            }
            if (state->redo.exchange(false)) {
                calc->invalidateAll();
                continue;
            }
            if (p.finished) {
                epoch = state->changes.load();
                break;
            }
            // between slices: what has been worked out is sent when there is enough of it (or the first of an edit is there), and the model is let go for a moment
            const bool send = items.size() >= size_t(kBatchValues) || sinceSent.elapsed() >= kBatchMillis || (state->urgent.load() && !items.empty());
            if (send) {
                flush(false, false, 0);
            } else {
                lock.unlock();
            }
            if (const int pace = std::max(state->pace.load(), state->calcPace.load()); pace > 0) QThread::usleep(pace);
            while (state->pace.load() < 0 && !state->cancel.load()) QThread::usleep(200);   // (held, for a test)
            while (state->holds.load() > 0 && !state->cancel.load()) QThread::usleep(20);
            lock.lock();
            if (state->stopCalc.load() || state->cancel.load()) {
                stopped = true;
                break;
            }
        }
        if (state->cancel.load()) break;
        endPass(*state, calc, book, paused, asked, askedAll, stopped, epoch);
        flush(true, stopped, epoch);
        result->calcIdle = true;
        while (state->holds.load() > 0 && !state->cancel.load()) QThread::usleep(20);
        lock.lock();
    }
    calc->setWorkerThread(0);
    calc->stageSpills(false);
    calc->setResultSink(nullptr);
    calc->setCancel(nullptr);
}

// The in-thread mode: works out what the changes since the last call made, and tells it before it returns (see setInThread). The same rules as the worker's loop (planPass, endPass, makeBatch,
// deliverBatch), with the slices counted in steps and no clock, and no waiting: nothing else is running.
bool WorkbookLoader::settle()
{
    if (!m_inThread || !m_state || !m_result || !m_result->calc || m_settling || m_state->cancel.load() || !m_state->serving.load() || holdingHere()) return false;
    m_settling = true;
    bool any = false;
    for (int passes = 0; passes < kInThreadMaxPasses && runPassHere(); ++passes) {
        any = true;
        if (m_state->book.lastTook) break;   // (a pass that took the steps it may is the end of this call: the batch said so, and what it left waits for the next change)
    }
    m_settling = false;
    return any;
}

bool WorkbookLoader::runPassHere()
{
    const std::shared_ptr<State> state = m_state;
    const std::shared_ptr<LoadedBook> result = m_result;
    Calculation *calc = result->calc.get();
    PassBook &book = state->book;
    bool asked = false, askedAll = false, paused = false;
    if (!planPass(*state, calc, book, &asked, &askedAll, &paused)) return false;
    bool stopped = false;
    qint64 epoch = 0;
    std::unique_lock<std::mutex> lock(state->model);
    int slices = 0;
    qint64 steps = 0;
    // (a pass that is still going after this many slices ends as one that took the steps it may: the formulas it has not worked out keep their results, and the batch says so)
    auto tooLong = [&] {
        if (slices < state->maxSlices) return false;
        book.passOver = true;
        calc->settle();
        return true;
    };
    if (paused) {
        // (by hand: a formula typed or edited is worked out at once, with what it needs that is not worked out; what reads it waits for the key)
        epoch = state->changes.load();
        for (;;) {
            const Calculation::Progress p = calc->recalculateFresh(state->sliceSteps, nullptr, 0);
            ++slices;
            steps += p.work;
            if (p.finished || state->cancel.load()) break;
            if (p.cancelled) calc->settle();
            if (tooLong()) break;
        }
    } else for (;;) {
        const Calculation::Progress p = calc->recalculate(state->sliceSteps, nullptr, 0);
        ++slices;
        steps += p.work;
        book.circles += p.circular;
        if (p.overBudget) book.passOver = true;
        if (p.cancelled) {
            // (only a cancel() from a handler of ours can stop it here: nothing else holds the model)
            stopped = true;
            calc->settle();
            break;
        }
        if (state->redo.exchange(false)) {
            calc->invalidateAll();
            if (tooLong()) break;
            continue;
        }
        if (p.finished) {
            epoch = state->changes.load();
            break;
        }
        if (tooLong()) {
            epoch = state->changes.load();
            break;
        }
    }
    state->lastSlices = slices;
    state->lastSteps = steps;
    if (state->cancel.load()) return false;
    endPass(*state, calc, book, paused, asked, askedAll, stopped, epoch);
    const qint64 total = std::max<qint64>(1, calc->formulaCount());
    const qint64 dirty = calc->dirtyCount();
    std::vector<quint32> epochs;
    for (int i = 0; i < calc->sheetCount(); ++i) epochs.push_back(calc->structEpoch(i));
    lock.unlock();
    state->urgent = false;
    deliverBatch(result, this, makeBatch(calc, book, m_hereItems, true, stopped, epoch, total, dirty, std::move(epochs)));
    return true;
}

void WorkbookLoader::run(const QString &path, const std::shared_ptr<const jp::office::sheet::CsvImport> &csv, const QByteArray &blank, const std::shared_ptr<QString> &password, const std::shared_ptr<const QByteArray> &held, std::shared_ptr<LoadedBook> result, std::shared_ptr<State> state, QPointer<WorkbookLoader> self)
{
    // A signal goes to the window only if the read has not been stopped (and the loader is still there), and is sent from the window's own thread.
    auto send = [state, self](const std::function<void()> &fn) {
        if (state->cancel.load()) return;
        QMetaObject::invokeMethod(QCoreApplication::instance(), [state, self, fn] {
            if (!state->cancel.load() && self) fn();
        }, Qt::QueuedConnection);
    };
    auto cancelled = [state] { return state->cancel.load(); };
    std::function<void()> startHook;
    {
        std::lock_guard<std::mutex> lock(g_hookMutex);
        startHook = g_startHook;
    }
    if (startHook) startHook();
    struct Done {
        std::shared_ptr<LoadedBook> book;
        ~Done() { book->workerEnded = true; }
    } done{result};
    QString why;
    const bool opened = loadFirstScreen(path, result.get(), cancelled, &why, csv, blank, *password, false, held);
    jp::crypto::wipe(*password);
    if (!opened) {
        send([self, why] { if (self) Q_EMIT self->finished(false, why); });
        return;
    }
    if (cancelled()) return;
    send([self] { if (self) Q_EMIT self->firstScreen(); });
    if (!loadWhole(result.get(), cancelled, [&](int sheet, qint64 cells) { send([self, sheet, cells] { if (self) Q_EMIT self->progress(sheet, cells); }); }, &state->cancel, &state->pace, false, nullptr, state->neverFollowLinks.load())) return;
    // (a workbook that is worked out by hand is shown with the results its file holds, unless the file asks for them to be worked out when it is opened)
    if (const int word = state->tablesAutomatic.load(); word >= 0 && result->calc) result->calc->setDataTablesAutomatic(word != 0);   // (said while the file was being read)
    state->manual = state->manualAllowed.load() && result->book && result->book->info().calcMode == jp::office::sheet::CalcMode::Manual && !result->book->info().fullCalcOnLoad && !result->book->info().calcUnfinished;
    if (result->calc) result->calc->setWorkerThread(quintptr(QThread::currentThreadId()));   // (from here on, a cell is changed by this thread or with it held back)
    state->serving = true;
    send([self] { if (self) Q_EMIT self->finished(true, QString()); });
    // and the formulas are worked out, here, as the window shows what it has; then the worker stays, to work out what the window changes
    serve(result, state, self);
}

} // namespace jp::crunch
