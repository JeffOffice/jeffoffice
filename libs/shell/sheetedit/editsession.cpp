#include "sheetedit/editsession.h"
#include "sheet/builtinstyles.h"
#include "sheet/externalbooks.h"
#include "sheet/linereplay.h"
#include "sheet/structref.h"

#include "sheet/xlsxbase.h"

#include "grid/text.h"
#include "sheet/cellref.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QThread>
#include <QRandomGenerator>
#include <QUndoCommand>

#include <algorithm>
#include <array>
#include <atomic>

namespace jp::crunch {

using namespace jp::office;
using namespace jp::office::sheet;
using jp::calc::Value;
using jp::grid::ValueStore;

namespace {

constexpr int kHoldWaitMs = 1000;   // how long an entry typed under a rule waits for the worker to be held, at most

bool sameMeaning(const Calculation::CellContent &a, const Calculation::CellContent &b)
{
    return a.exists == b.exists && a.isFormula == b.isFormula && a.formula == b.formula && a.value == b.value && a.style == b.style;
}

bool sameValue(const Value &a, const Value &b)
{
    if (a.isNumber() && b.isNumber()) return jp::calc::sameTo15Digits(a.number(), b.number());
    if ((a.isEmpty() && b.isNumber() && b.number() == 0) || (b.isEmpty() && a.isNumber() && a.number() == 0)) return true;
    return a == b;
}

SavedValue savedValue(const Value &v, qint32 sharedString)
{
    SavedValue s;
    switch (v.kind()) {
    case Value::Kind::Number:
        s.kind = SavedValue::Kind::Number;
        s.number = v.number();
        break;
    case Value::Kind::Text:
        s.kind = SavedValue::Kind::Text;
        s.text = v.text();
        s.sharedString = sharedString;
        break;
    case Value::Kind::Bool:
        s.kind = SavedValue::Kind::Bool;
        s.number = v.boolean() ? 1 : 0;
        break;
    case Value::Kind::Error:
        s.kind = SavedValue::Kind::Error;
        s.number = double(int(v.errorKind()));
        break;
    default: break;
    }
    return s;
}

} // namespace

// One step of the undo stack: cells put in the state they come to, and back.
qint64 contentBytes(const Calculation::CellContent &c)
{
    qint64 n = qint64(sizeof(c)) + qint64(c.formula.size()) * 2 + qint64(c.held.size()) * 2 + qint64(c.heldEpochs.size()) * qint64(sizeof(quint32));   // (the formula as it is held, in the id frame, is the same size again)
    if (c.value.isText()) n += qint64(c.value.text().size()) * 2;
    if (c.hasStored && c.stored.isText()) n += qint64(c.stored.text().size()) * 2;
    return n;
}

// About how many bytes a filter takes: its conditions and the texts in them.
qint64 filterBytes(const jp::office::sheet::AutoFilter &f)
{
    qint64 n = qint64(f.columns.size()) * 160 + f.sortState.size() * 2;
    for (const jp::office::sheet::FilterColumn &c : f.columns) {
        for (const QString &v : c.values) n += 32 + v.size() * 2;
        n += qint64(c.dates.size()) * 40 + qint64(c.conditions.size()) * 40;
    }
    return n;
}

// About how many bytes a table takes: its names, what its columns say, and its filter.
qint64 tableBytes(const jp::office::sheet::Table &t)
{
    qint64 n = qint64(sizeof(t)) + (t.part.size() + t.name.size() + t.styleName.size()) * 2 + t.fileSignature.size() + filterBytes(t.filter);
    for (const QString &c : t.columns) n += 24 + c.size() * 2;
    for (const jp::office::sheet::TableColumnInfo &c : t.info) n += qint64(sizeof(c)) + (c.totalsFunction.size() + c.totalsLabel.size() + c.totalsFormula.size() + c.calcFormula.size()) * 2;
    return n;
}

// A style made by New Cell Style: Undo takes it back out of the workbook, Redo puts it in again (the first Redo is a no-op: it was made before the step was pushed).
class StyleMade : public QUndoCommand {
public:
    StyleMade(EditSession *session, const QString &name, quint32 format) : QUndoCommand(name), m_session(session), m_name(name), m_format(format) {}
    void redo() override
    {
        if (m_first) {
            m_first = false;
            return;
        }
        if (!m_session->rememberNewStyle(m_name, m_format)) m_session->giveUpUndo(text(), true);
    }
    void undo() override
    {
        if (!m_session->forgetNewStyle(m_name)) m_session->giveUpUndo(text(), false);
    }

private:
    EditSession *m_session;
    QString m_name;
    quint32 m_format;
    bool m_first = true;
};

// A style taken out of the lists by Delete Cell Style: Undo shows it again, Redo hides it (the first Redo is a no-op: it was hidden before the step was pushed).
class StyleHidden : public QUndoCommand {
public:
    StyleHidden(EditSession *session, const QString &name) : QUndoCommand(name), m_session(session), m_name(name) {}
    void redo() override
    {
        if (m_first) {
            m_first = false;
            return;
        }
        if (!m_session->hideStyleNamed(m_name, true)) m_session->giveUpUndo(text(), true);
    }
    void undo() override
    {
        if (!m_session->hideStyleNamed(m_name, false)) m_session->giveUpUndo(text(), false);
    }

private:
    EditSession *m_session;
    QString m_name;
    bool m_first = true;
};

void EditSession::pushStyleHidden(const QString &name) { m_undo.push(new StyleHidden(this, name)); }

// (false: the workbook could not be reached, so the step is not as the stack says)
bool EditSession::hideStyleNamed(const QString &name, bool hidden)
{
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    if (!hold) return false;
    m_book->book->setStyleHidden(name, hidden);
    return true;
}

void EditSession::pushStyleMade(const QString &name, quint32 format) { m_undo.push(new StyleMade(this, name, format)); }

bool EditSession::forgetNewStyle(const QString &name)
{
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    if (!hold) return false;
    m_book->book->removeAddedStyle(name);
    return true;
}

bool EditSession::rememberNewStyle(const QString &name, quint32 format)
{
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    if (!hold) return false;
    jp::office::sheet::BuiltinStyle def;
    // (a built-in style is made with its usual look; its change of look is a step of its own)
    if (jp::office::sheet::builtinStyle(name, &def)) m_book->book->styleNamed(name);
    else m_book->book->addNamedStyle(name, format);
    return true;
}

class ChangeCells : public QUndoCommand {
public:
    ChangeCells(EditSession *session, Step step, const QString &text, const std::shared_ptr<qint64> &total) : QUndoCommand(text), m_session(session), m_step(std::move(step)), m_total(total)
    {
        recount();
    }
    ~ChangeCells() override { *m_total -= m_bytes; }
    void markDone() { m_skipRedo = true; }
    void redo() override
    {
        if (m_forgotten) return;
        if (m_skipRedo) {
            m_skipRedo = false;
            recount();
            return;
        }
        if (!m_session->apply(&m_step, true)) {
            m_session->giveUpUndo(text(), true);
            return;
        }
        recount();
    }
    void undo() override
    {
        if (m_forgotten) return;
        if (!m_session->apply(&m_step, false)) {
            m_session->giveUpUndo(text(), false);
            return;
        }
        recount();
    }
    bool forgotten() const { return m_forgotten; }
    Step *step() { return &m_step; }
    // Whether the step inserted or deleted rows, columns, or cells.
    bool moves() const { return !m_forgotten && m_step.structure != nullptr; }
    // Whether the step added, copied, renamed, deleted, or moved a sheet (what the saved file's parts name was changed).
    bool sheetStructure() const
    {
        if (m_forgotten) return false;
        for (const SheetEdit &e : m_step.sheets)
            if (e.structural()) return true;
        return false;
    }
    // Whether the step put an object over the cells (one that, taken away and the file saved, could not be put back).
    bool adds() const
    {
        if (m_forgotten) return false;
        for (const ObjectEdit &e : m_step.objects)
            if (e.adds()) return true;
        return false;
    }
    // Whether the step took away an object of the file that an Undo after a save could not put back into it. (Rows, columns, and cells deleted are not that: see forgetDeletesInFile.)
    bool deletes() const
    {
        if (!m_forgotten)
            for (const ObjectEdit &e : m_step.objects)
                if (e.deletes() && !e.after.revive && !e.before.madeHere) return true;   // (an object of the file taken away with nothing kept of it: an Undo of it could not give it back to the file)
        return false;
    }
    // Whether the step deleted rows, columns, or cells and took a kind of thing that is not put back into a saved file (see CutKind): the save forgets it.
    bool cutsMoreThanItGivesBack(unsigned restored) const
    {
        if (m_forgotten || !m_step.structure) return false;
        using K = jp::office::sheet::StructEdit::Kind;
        const K k = m_step.structure->edit.kind;
        if (k != K::DeleteRows && k != K::DeleteColumns && k != K::DeleteCellsUp && k != K::DeleteCellsLeft) return false;
        return (m_step.structure->cutKinds & ~restored) != 0;
    }
    // The bytes the step holds (what a move of cells keeps is known when it is done).
    void recount()
    {
        qint64 n = 0;
        for (const CellChange &c : m_step.cells) n += qint64(sizeof(c)) + contentBytes(c.before) + contentBytes(c.after) + qint64(c.formatCode.size()) * 2;
        n += qint64(m_step.styles.size()) * qint64(sizeof(StyleCell));
        n += qint64(m_step.numbers.size()) * qint64(sizeof(NumberCell));
        for (const TableRename &r : m_step.renames) n += qint64(sizeof(r)) + qint64(r.before.size() + r.after.size()) * 2;
        for (const TableEdit &e : m_step.tables) n += qint64(sizeof(e)) + tableBytes(e.before) + tableBytes(e.after);
        for (const PivotEdit &e : m_step.pivots) n += qint64(sizeof(e)) + (e.cacheAfter && e.cacheAfter != e.cacheBefore ? pivotCacheBytes(*e.cacheAfter) : 0);
        for (const FillEdit &f : m_step.fills) n += qint64(sizeof(f)) + qint64(f.formula.size() + f.oldFormula.size()) * 2 + qint64(f.oldRuns.size()) * qint64(sizeof(std::pair<quint32, quint32>));
        for (const MergeEdit &m : m_step.merges) n += qint64(sizeof(m)) + qint64(m.before.size() + m.after.size()) * qint64(sizeof(jp::office::sheet::CellRange));
        for (const FilterEdit &f : m_step.filters) n += qint64(sizeof(f)) + filterBytes(f.before) + filterBytes(f.after);
        for (const NameEdit &e : m_step.names) n += qint64(sizeof(e)) + e.rewrite.bytes() + qint64(e.before.name.size() + e.after.name.size() + e.textBefore.size() + e.textAfter.size() + e.taggedBefore.size() + e.taggedAfter.size()) * 2;
        n += qint64(m_step.calcs.size()) * qint64(sizeof(CalcEdit));
        for (const SheetEdit &e : m_step.sheets) {
            n += qint64(sizeof(e)) + e.rewrite.bytes() + qint64(e.orderBefore.size() + e.orderAfter.size()) * qint64(sizeof(int));
            for (const auto *rules : {&e.rulesBefore, &e.rulesAfter})
                for (const jp::office::sheet::Validation &v : *rules) n += qint64(sizeof(v)) + qint64(v.ranges.size()) * qint64(sizeof(jp::office::sheet::CellRange)) + qint64(v.error.size() + v.prompt.size() + v.formula1.size() + v.formula2.size()) * 2;
            for (const auto *groups : {&e.sparksBefore, &e.sparksAfter})
                for (const jp::office::sheet::SparklineGroup &g : *groups) {
                    n += qint64(sizeof(g)) + qint64(g.dateRange.size()) * 2 + g.otherAttributes.size() + qint64(g.sparklines.size()) * qint64(sizeof(jp::office::sheet::Sparkline));
                    for (const jp::office::sheet::Sparkline &sp : g.sparklines) n += qint64(sp.source.size()) * 2;
                }
        }
        for (const SizeEdit &e : m_step.sizes)
            n += qint64(sizeof(e)) + qint64(e.columnsBefore.size() + e.columnsAfter.size()) * qint64(sizeof(jp::office::sheet::ColumnSpan)) + qint64(e.rowsBefore.size() + e.rowsAfter.size()) * qint64(sizeof(jp::office::sheet::RowSpec));
        if (m_step.structure) n += m_step.structure->bytes();
        for (const ObjectEdit &e : m_step.objects) n += qint64(sizeof(e)) + approxBytes(e.before) + (e.after.chart == e.before.chart && e.after.revive == e.before.revive ? 0 : approxBytes(e.after));
        for (const RowSpecsEdit &e : m_step.rowSpecs) n += qint64(sizeof(e)) + qint64(e.before.size() + e.after.size()) * qint64(sizeof(jp::office::sheet::RowSpec));
        for (const auto &p : m_step.permutes) n += qint64(sizeof(*p)) + qint64(p->to.size()) * 4;
        for (const PageEdit &e : m_step.pages) n += qint64(sizeof(e)) + qint64(e.before.rowBreaks.size() + e.before.colBreaks.size() + e.after.rowBreaks.size() + e.after.colBreaks.size()) * 16 + qint64(e.before.printArea.size() + e.after.printArea.size()) * qint64(sizeof(jp::office::sheet::CellRange)) + qint64(e.before.headerFooter.oddHeader.size() + e.after.headerFooter.oddHeader.size()) * 2;
        *m_total += n - m_bytes;
        m_bytes = n;
    }
    // Lets go of what the step holds: it can't be undone (nor done again) any more.
    void forget()
    {
        for (const ObjectEdit &e : m_step.objects)
            if (e.deletes() && e.before.heldBytes > 0) m_session->objectForgotten(e.sheet, e.id);
        const bool lines = m_step.structure && !m_step.structure->record.lines.edit.runs.empty();
        m_step = Step();
        *m_total -= m_bytes;
        m_bytes = 0;
        m_forgotten = true;
        if (lines) m_session->schedulePurge();   // (what only the step could bring back is let go of when the window is idle)
    }

private:
    EditSession *m_session;
    Step m_step;
    std::shared_ptr<qint64> m_total;
    qint64 m_bytes = 0;
    bool m_forgotten = false;
    bool m_skipRedo = false;   // the step was done a slice at a time before it was put on the stack: its first redo does nothing
};

namespace {
// Every session has a name of its own on the clipboard: a random number made when the workbook's window is made (never 0), so that a copy made in another JeffCrunch running at the same time
// is never taken for one made here.
qint64 nextToken()
{
    qint64 token = 0;
    while (token == 0) token = qint64(QRandomGenerator::system()->generate64() >> 1);
    return token;
}
} // namespace

EditSession::EditSession(WorkbookLoader *loader, const std::shared_ptr<LoadedBook> &book, ValueStore *values, QObject *parent)
    : QObject(parent), m_loader(loader), m_book(book), m_values(values), m_locale(QLocale()), m_today(QDate::currentDate()), m_token(nextToken())
{
    m_undo.setUndoLimit(kUndoSteps);
    connect(&m_undo, &QUndoStack::cleanChanged, this, [this](bool clean) { cleanChanged(clean); });
    // (in the loader's in-thread mode, what an edit makes is worked out and told when the edit is over: the undo stack tells it so after every push, Undo, and Redo, and at the end of a macro, which is
    // after the step has been applied and the code that follows each hold has run, so that the values it tells are not overwritten by it)
    if (m_loader && m_loader->inThread()) connect(&m_undo, &QUndoStack::indexChanged, this, [this] { m_loader->settle(); });
    // (the dead cells of the steps that were forgotten are let go of a slice at a time, when the loop has nothing else to do)
    m_purgeTimer.setSingleShot(true);
    m_purgeTimer.setInterval(2);
    connect(&m_purgeTimer, &QTimer::timeout, this, [this] {
        if (purgeSome(kPurgeSliceCells)) m_purgeTimer.start();
    });
    m_previewTimer.setSingleShot(true);
    m_previewTimer.setInterval(50);
    connect(&m_previewTimer, &QTimer::timeout, this, [this] { endCondPreview(); });
    if (m_book && m_book->calc) {
        m_pages.open(*m_book->calc);
        std::vector<std::vector<jp::office::sheet::LinkSpec>> links;
        for (int i = 0; i < m_book->calc->sheetCount(); ++i) {
            const auto &read = m_book->calc->sheet(i).links;
            links.emplace_back(read.begin(), read.end());
        }
        auto notes = std::move(m_book->notes);
        notes.resize(links.size());
        m_anchors.open(std::move(notes), std::move(links));
        for (size_t i = 0; i < m_book->notesTruncated.size(); ++i)
            if (m_book->notesTruncated[i]) m_anchors.setTruncated(int(i), true);
        for (int i = 0; i < m_book->calc->sheetCount(); ++i) m_fileProtection.push_back(m_book->calc->sheet(i).protection);
        if (m_book->book) m_fileBookProtection = m_book->book->info().protection;
        if (m_book->book) m_fileCustomViews = m_book->book->info().customViews;
        if (m_book->book) m_fileProofingLanguage = m_book->book->info().proofingLanguage;
    }
    if (m_book && m_book->book) {
        const jp::office::sheet::WorkbookInfo &info = m_book->book->info();
        m_nameTable.load(info.definedNames);
        m_calcNow.mode = info.calcMode;
        m_calcNow.calcOnSave = info.calcOnSave;
        m_calcNow.precisionAsShown = info.precisionAsShown;
        m_calcNow.iterate = info.iterate;
        m_calcNow.count = info.iterateCount;
        m_calcNow.delta = info.iterateDelta;
        m_calcFile = m_calcNow;
    }
}

EditSession::~EditSession()
{
    // (the stack tells the session as its steps go when it is destroyed, after the members it would use: it is let go of first)
    m_undo.disconnect(this);
}

namespace {

// The steps a command of the undo stack is: itself, or, for a macro (several steps a person sees as one: a dialog that changes the font and the borders), those it groups.
template <class F>
void eachStep(const QUndoCommand *command, const F &f)
{
    if (const auto *step = dynamic_cast<const ChangeCells *>(command)) f(const_cast<ChangeCells *>(step));
    for (int k = 0; k < command->childCount(); ++k) eachStep(command->child(k), f);
}

// A command is forgotten when it holds steps and none of them is held.
bool commandForgotten(const QUndoCommand *command)
{
    bool any = false, held = false;
    eachStep(command, [&](ChangeCells *step) {
        any = true;
        held = held || !step->forgotten();
    });
    return any && !held;
}

} // namespace

int EditSession::firstHeldStep() const
{
    int i = 0;
    while (i < m_undo.count() && commandForgotten(m_undo.command(i))) ++i;
    return i;
}

void EditSession::forgetDeletesInFile()
{
    // (a delete of rows, columns, or cells is not forgotten: the saved file has lost what was in them, and an Undo of it, made against the saved file, writes it all again (see followEdit). What is
    // forgotten is what the file has no way to take back: a sheet added, copied, renamed, deleted, or moved (the parts of it that name a sheet were written with the names of the time), an object
    // of the file taken away with nothing kept of it, and a delete that took a kind of thing that is not in kRestoredCuts (CutKind). Undo goes back as far as the last of those saved, no further.
    // Every other step stays.)
    int last = -1;
    for (int i = m_undo.index() - 1; i >= 0 && last < 0; --i)
        eachStep(m_undo.command(i), [&](ChangeCells *step) {
            if (step->deletes() || step->sheetStructure() || step->cutsMoreThanItGivesBack(m_restoredCuts)) last = i;
        });
    m_forgotBySave = 0;
    for (int i = 0; i <= last; ++i) {
        if (!commandForgotten(m_undo.command(i))) ++m_forgotBySave;
        eachStep(m_undo.command(i), [](ChangeCells *step) { step->forget(); });
    }
}

void EditSession::eachStepData(const std::function<void(Step *)> &f)
{
    for (int i = 0; i < m_undo.count(); ++i)
        eachStep(m_undo.command(i), [&](ChangeCells *step) { f(step->step()); });
}

void EditSession::eachStructChange(const std::function<void(StructChange *)> &f)
{
    for (int i = 0; i < m_undo.count(); ++i)
        eachStep(m_undo.command(i), [&](ChangeCells *step) {
            if (StructChange *sc = step->step()->structure.get()) f(sc);
        });
}

void EditSession::forgetLineSteps(int sheet, bool rows)
{
    using K = jp::office::sheet::StructEdit::Kind;
    auto edits = [&](ChangeCells *step) {
        if (step->forgotten() || !step->step()->structure) return false;
        const jp::office::sheet::StructEdit &e = step->step()->structure->edit;
        if (e.sheet != sheet) return false;
        return rows ? (e.kind == K::InsertRows || e.kind == K::DeleteRows) : (e.kind == K::InsertColumns || e.kind == K::DeleteColumns);
    };
    // (Undo goes back over the steps in order, so a step that is given up gives up every one before it that is done, and Redo every one after it that is undone)
    int last = -1;
    for (int i = m_undo.index() - 1; i >= 0 && last < 0; --i)
        eachStep(m_undo.command(i), [&](ChangeCells *step) {
            if (edits(step)) last = i;
        });
    for (int i = 0; i <= last; ++i) eachStep(m_undo.command(i), [](ChangeCells *step) { step->forget(); });
    int first = -1;
    for (int i = m_undo.index(); i < m_undo.count() && first < 0; ++i)
        eachStep(m_undo.command(i), [&](ChangeCells *step) {
            if (edits(step)) first = i;
        });
    if (first >= 0)
        for (int i = first; i < m_undo.count(); ++i) eachStep(m_undo.command(i), [](ChangeCells *step) { step->forget(); });
}

void EditSession::forgetStepsDone()
{
    for (int i = 0; i < m_undo.index(); ++i) eachStep(m_undo.command(i), [](ChangeCells *step) { step->forget(); });
}

// A refused edit leaves nothing to redo: what it did is undone back to `index`, and what was undone is dropped from the stack (a command pushed over the undone ones clears them; it is obsolete, so it is not kept).
void EditSession::undoAndDiscard(int index)
{
    while (m_undo.index() > index) m_undo.undo();
    if (m_undo.index() >= m_undo.count()) return;
    auto *drop = new QUndoCommand;
    drop->setObsolete(true);
    m_undo.push(drop);
}

void EditSession::giveUpUndo(const QString &stepText, bool redoing)
{
    // (the workbook is not as the stack says: no step is undone or done again from here)
    for (int i = 0; i < m_undo.count(); ++i) eachStep(m_undo.command(i), [](ChangeCells *step) { step->forget(); });
    Q_EMIT stepFailed(redoing ? tr("\"%1\" could not be done again, so Undo and Redo are not available any more for what came before it.").arg(stepText)
                              : tr("\"%1\" could not be undone, so Undo and Redo are not available any more for what came before it.").arg(stepText));
}

bool EditSession::canUndo() const { return m_undo.canUndo() && m_undo.index() > firstHeldStep(); }

void EditSession::setUndoByteLimit(qint64 bytes)
{
    m_undoByteLimit = std::max<qint64>(0, bytes);
    trimUndo();
}

void EditSession::trimUndo()
{
    // the oldest steps first; the newest that is done is never forgotten, nor are those that were undone (they come after it, and are not the oldest)
    for (int i = firstHeldStep(); *m_undoBytes > m_undoByteLimit && i < m_undo.index() - 1; ++i)
        eachStep(m_undo.command(i), [](ChangeCells *step) { step->forget(); });
}

void EditSession::cleanChanged(bool clean)
{
    if (!clean) return;
    // the workbook is as the file has it: what the file lacks is nothing. What the engine had for a formula before the first change is kept: the results that follow an Undo are still to
    // come, and they are compared with it (not with the values the store has, which are the edit's); it is let go when the worker has caught up (calculationFinished), or on a save.
    m_touched.clear();
    m_formatKept.clear();
    m_results.clear();
    m_columnsResized.clear();
    m_rowsResized.clear();
    m_mergesChanged.clear();
    m_filtersChanged.clear();
    m_formatsChanged.clear();
    m_summaryOnDisk.clear();
    m_sheetsListed = false;
    m_statesChanged.clear();
    m_tabColorsChanged.clear();
    m_ignoredChanged.clear();
    m_scenariosChanged.clear();
    m_validationsChanged.clear();
    m_validationExtensionChanged.clear();
    m_sparklinesChanged.clear();
    m_sheetOps.clear();
    m_copies.clear();
}

void EditSession::calculationFinished()
{
    // everything the worker was to work out is told, and the workbook is as the file has it: no result is still to come that the engine's values before the edit would be needed for
    if (m_undo.isClean()) m_engineAtStart.clear();
}

bool EditSession::canEdit(QString *why) const
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (!m_book || !m_book->book || !m_book->calc || !m_loader->canHold()) return refuse(tr("The workbook is still being opened. It can be changed when it is open."));
    if (m_busy) return refuse(tr("The workbook is busy (it is being saved, or a password is being worked on). It can be changed when that is done."));
    if (m_slicing) return refuse(tr("A large change is still being made to the workbook. It can be changed again when that is done."));
    if (!m_book->problem.isEmpty() || !m_book->book->sharedStringsError().isEmpty() || !m_book->book->stylesError().isEmpty())
        return refuse(tr("Some of this workbook could not be read whole, so JeffCrunch does not change it. You can look at it, and save nothing."));
    return true;
}

bool EditSession::canEditSheet(int sheet, QString *why) const
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (!m_book || !m_book->book || sheet < 0 || sheet >= m_book->book->info().sheets.size() || m_book->book->info().sheets[sheet].deleted) return refuse(tr("There is no such sheet."));
    if (m_book->book->info().sheets[sheet].kind != SheetKind::Worksheet) return refuse(tr("This sheet has no cells to change."));
    return true;
}

bool EditSession::canEditCell(int sheet, quint32 row, quint32 col, QString *why, bool ofArray) const
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (!canEditSheet(sheet, why)) return false;
    if (row >= kMaxRows || col >= kMaxColumns) return refuse(tr("That cell is outside the sheet."));
    const Calculation::CellContent c = m_book->calc->content(sheet, row, col, false);
    if (!c.editable && !(ofArray && m_book->calc->arrayRangeAt(sheet, row, col).valid)) return refuse(tr("You can't change part of an array or a data table."));
    // (a cell that holds nothing has its row's or its column's format, and so its lock)
    if (isLocked(sheet, c.exists ? c.style : implicitStyle(sheet, row, col), row, col)) return refuse(lockedMessage());
    return true;
}

bool EditSession::isLocked(int sheet, quint32 style, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount()) return false;
    if (!m_book->calc->sheet(sheet).isProtected || !m_book->book->styles().format(style).locked) return false;
    return !inOpenEditRange(sheet, row, col);
}

bool EditSession::inOpenEditRange(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc || sheet < 0 || sheet >= m_book->calc->sheetCount()) return false;
    for (const jp::office::sheet::EditRange &r : m_book->calc->sheet(sheet).protection.editRanges)
        if ((!r.password.isSet() || m_openEditRanges.contains(editRangeKey(sheet, r))) && r.contains(row, col)) return true;
    return false;
}

QString EditSession::editRangeKey(int sheet, const jp::office::sheet::EditRange &range)
{
    return QString::number(sheet) + QLatin1Char('\x1f') + range.title;
}

QString EditSession::passwordRangeAt(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc || sheet < 0 || sheet >= m_book->calc->sheetCount() || !m_book->calc->sheet(sheet).isProtected) return QString();
    for (const jp::office::sheet::EditRange &r : m_book->calc->sheet(sheet).protection.editRanges)
        if (r.password.isSet() && !m_openEditRanges.contains(editRangeKey(sheet, r)) && r.contains(row, col)) return r.title;
    return QString();
}

bool EditSession::openEditRange(int sheet, const QString &title)
{
    if (!m_book || !m_book->calc || sheet < 0 || sheet >= m_book->calc->sheetCount()) return false;
    for (const jp::office::sheet::EditRange &r : m_book->calc->sheet(sheet).protection.editRanges)
        if (r.title == title) {
            m_openEditRanges.insert(editRangeKey(sheet, r));
            return true;
        }
    return false;
}

QString EditSession::lockedMessage() const
{
    return tr("This sheet is protected, and the cell is locked, so it can't be changed. To change it, choose Unprotect Sheet on the Review tab.");
}

QString EditSession::formatCodeOf(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc || !m_book->book) return QStringLiteral("General");
    const Calculation::CellContent c = m_book->calc->content(sheet, row, col, false);
    return m_book->book->styles().formatCode(c.style, m_locale);
}

EntryLocale EditSession::formulaLocale() const
{
    EntryLocale l(m_locale);
    if (m_formulaLanguage.isEmpty() || m_entryInFileForm) return l;
    l.language = m_formulaLanguage;
    l.definedName = [this](const QString &word) { return !definedNameCase(word).isEmpty(); };
    return l;
}

// A name the workbook defines (of any sheet), as it is written, for a word in any case; empty for a word that is none. The names are put in a lookup once for each change of them, not
// looked through for each word typed: a paste of many formulas into a workbook of many names would be slow.
QString EditSession::definedNameCase(const QString &word) const
{
    if (m_nameCasesOf != m_nameTable.generation()) {
        m_nameCases.clear();
        for (int i = 0; i < m_nameTable.slots(); ++i) {
            const NameEntry &e = m_nameTable.at(i);
            const QString key = e.name.toCaseFolded();
            if (e.alive && !m_nameCases.contains(key)) m_nameCases.insert(key, e.name);   // (the first of two with the same name stands, as it did)
        }
        m_nameCasesOf = m_nameTable.generation();
    }
    return m_nameCases.value(word.toCaseFolded());
}

EntryOptions EditSession::entryOptions(int, bool textFormat) const
{
    EntryOptions o;
    o.locale = m_entryInFileForm ? QLocale::c() : m_locale;
    if (!m_entryInFileForm) {
        o.formulaLanguage = m_formulaLanguage;
        if (!m_formulaLanguage.isEmpty()) o.definedName = formulaLocale().definedName;
    }
    o.dateSystem = m_book->book->info().dateSystem;
    o.today = m_today;
    o.textFormat = textFormat;
    o.definedNameCase = [this](const QString &word) { return definedNameCase(word); };
    return o;
}

namespace {

// The formula (as the file writes it) of the cell that fills the cell (sheet, row, col) by a spill; empty for a cell that is not filled by one.
QString spillingFormulaOf(const Calculation &calc, int sheet, quint32 row, quint32 col, quint32 *anchorStyle = nullptr)
{
    jp::office::sheet::CellRange anchor;
    if (!calc.isSpillMember(sheet, row, col, &anchor) || !anchor.valid) return {};
    const Calculation::CellContent head = calc.content(sheet, anchor.row1, anchor.col1, false);
    if (anchorStyle) *anchorStyle = head.style;
    return head.isFormula ? head.formula : QString();
}

} // namespace

// The formula of a cell as it is shown: the file's, with the mark @ where the old rule of one value of a block applies and the cell is not a dynamic array.
QString EditSession::shownFormula(const Calculation::CellContent &c) const
{
    if (c.dynamic || c.arrayRange.valid || c.dataTable) return c.formula;
    return Calculation::withImplicitMarks(c.formula);
}

QString EditSession::editText(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc) return {};
    const Calculation::CellContent c = m_book->calc->content(sheet, row, col, false);
    if (!c.exists) return {};
    if (c.spilled) {
        // (a cell a spill fills is edited as the formula that fills it, as the formula bar shows it; what is entered unchanged makes no change: see typedChange)
        quint32 anchorStyle = 0;
        const QString head = spillingFormulaOf(*m_book->calc, sheet, row, col, &anchorStyle);
        if (formulaHidden(sheet, anchorStyle) || formulaHidden(sheet, c.style)) return {};   // (the formula shown is the anchor's: its format, and the cell's own, may hide it)
        return head.isEmpty() ? QString() : QLatin1Char('=') + formulaToLocale(jp::grid::displayFormula(head), formulaLocale());
    }
    if (!c.isFormula && !c.dataTable) {
        // (a cell of an array that is not its first is edited as the array's formula, as the formula bar shows it)
        const CellRange whole = m_book->calc->arrayRangeAt(sheet, row, col);
        if (whole.valid && (whole.row1 != row || whole.col1 != col)) {
            const Calculation::CellContent head = m_book->calc->content(sheet, whole.row1, whole.col1, false);
            if (head.isFormula) {
                if (formulaHidden(sheet, head.style) || formulaHidden(sheet, c.style)) return {};
                return QLatin1Char('=') + formulaToLocale(jp::grid::displayFormula(shownFormula(head)), formulaLocale());
            }
        }
    }
    if (c.isFormula && formulaHidden(sheet, c.style)) return {};
    if (c.isFormula) return QLatin1Char('=') + formulaToLocale(jp::grid::displayFormula(shownFormula(c)), formulaLocale());
    const QString code = m_book->book->styles().formatCode(c.style, m_locale);
    return editTextOfValue(c.value, code, entryOptions(sheet, code == QLatin1String("@")));
}

QString EditSession::proofingLanguageOfStyle(quint32 style, bool *noProof) const
{
    if (noProof) *noProof = false;
    if (!m_book || !m_book->book) return {};
    const jp::office::sheet::CellFormat &f = m_book->book->styles().format(style);
    if (noProof) *noProof = f.noProof;
    // (a cell that states none follows the workbook's language)
    return f.language.isEmpty() && !f.noProof ? m_book->book->info().proofingLanguage : f.language;
}

QString EditSession::workbookProofingLanguage() const { return m_book && m_book->book ? m_book->book->info().proofingLanguage : QString(); }

void EditSession::setWorkbookProofingLanguageValue(const QString &tag)
{
    if (m_book && m_book->book) m_book->book->setProofingLanguage(tag);
}

// Whether the formula of a cell of that format is not shown: the sheet is protected and the cell's format hides its formula.
bool EditSession::formulaHidden(int sheet, quint32 style) const
{
    if (!m_book || !m_book->calc || !m_book->book || sheet < 0 || sheet >= m_book->calc->sheetCount() || !m_book->calc->sheet(sheet).isProtected) return false;
    return m_book->book->styles().format(style).formulaHidden;
}

QString EditSession::barText(int sheet, quint32 row, quint32 col, const QString &gridText) const
{
    if (m_book && m_book->calc && sheet >= 0 && sheet < m_book->calc->sheetCount()) {
        // (a cell a spill fills shows the formula that fills it; the bar greys it)
        quint32 anchorStyle = 0;
        const QString head = spillingFormulaOf(*m_book->calc, sheet, row, col, &anchorStyle);
        if (!head.isEmpty() && (formulaHidden(sheet, anchorStyle) || formulaHidden(sheet, m_book->calc->content(sheet, row, col, false).style))) return QString();
        if (!head.isEmpty()) return QLatin1Char('=') + formulaToLocale(jp::grid::displayFormula(head), formulaLocale());
    }
    if (m_book && m_book->calc && m_book->calc->sheetCount() > sheet && sheet >= 0 && m_book->calc->sheet(sheet).isProtected) {
        const Calculation::CellContent hidden = m_book->calc->content(sheet, row, col, false);
        if (hidden.isFormula && formulaHidden(sheet, hidden.style)) return QString();
    }
    // (a formula of an older file that would now give a block is shown with the mark @ of the old rule: it is kept as the file wrote it)
    if (m_book && m_book->calc && sheet >= 0 && sheet < m_book->calc->sheetCount() && gridText.startsWith(QLatin1Char('='))) {
        const Calculation::CellContent plain = m_book->calc->content(sheet, row, col, false);
        if (plain.isFormula) {
            const QString marked = shownFormula(plain);
            if (marked != plain.formula) return QLatin1Char('=') + formulaToLocale(jp::grid::displayFormula(marked), formulaLocale());
        }
    }
    // (a locale that writes the decimal point as a point has nothing to change: what the grid gives is what is typed)
    if (!m_book || !m_book->calc || m_locale.decimalPoint() != QLatin1String(",")) return gridText;
    const Calculation::CellContent c = m_book->calc->content(sheet, row, col, false);
    if (c.isFormula) {
        // "=formula" or "{=formula}" (an array's): the formula part in the locale's form
        const int at = gridText.indexOf(QLatin1Char('='));
        if (at < 0 || at > 1) return gridText;
        const bool braces = at == 1 && gridText.endsWith(QLatin1Char('}'));
        const QString formula = gridText.mid(at + 1, gridText.size() - at - 1 - (braces ? 1 : 0));
        return gridText.left(at + 1) + formulaToLocale(formula, formulaLocale()) + (braces ? QStringLiteral("}") : QString());
    }
    // a number the grid gave as it is stored (a date and a percent are given as their format shows them) is written with the locale's decimal mark
    if (c.value.isNumber() && gridText == jp::calc::numberToText(c.value.number())) return editTextOfValue(c.value, QStringLiteral("General"), entryOptions(sheet, false));
    return gridText;
}

std::shared_ptr<void> EditSession::holdForReads() const
{
    if (!m_loader || !m_loader->canHold() || m_loader->holdingHere()) return nullptr;
    return std::shared_ptr<void>(m_loader->hold());
}

bool EditSession::holdOrHere(std::shared_ptr<void> *held)
{
    if (!m_loader || !m_loader->canHold()) return false;
    if (m_loader->holdingHere()) return true;
    *held = std::shared_ptr<void>(m_loader->hold());
    return bool(*held);
}

jp::office::sheet::Calculation::CellContent EditSession::contentHeld(int sheet, quint32 row, quint32 col) const
{
    const std::shared_ptr<void> held = holdForReads();
    return m_book->calc->content(sheet, row, col);
}

void EditSession::setNeverFollowLinks(bool on)
{
    m_neverFollowLinks = on;
    if (m_book && m_book->externals) m_book->externals->setNeverRead(on);
}

namespace {
// The function of a fetching kind that a formula names, upper case ("" for none): the names are found outside the quotes of a text, with `_xlfn.` and the like before them allowed.
QString fetchingFunctionIn(const QString &formula)
{
    static const QStringList fetching = {QStringLiteral("WEBSERVICE"), QStringLiteral("STOCKHISTORY"), QStringLiteral("IMAGE"), QStringLiteral("RTD")};
    bool quoted = false;
    for (qsizetype i = 0; i < formula.size(); ++i) {
        const QChar ch = formula.at(i);
        if (ch == QLatin1Char('"')) {
            quoted = !quoted;
            continue;
        }
        if (quoted || !ch.isLetter()) continue;
        qsizetype end = i;
        while (end < formula.size() && (formula.at(end).isLetterOrNumber() || formula.at(end) == QLatin1Char('_') || formula.at(end) == QLatin1Char('.'))) ++end;
        const QString word = formula.mid(i, end - i).toUpper();
        qsizetype after = end;
        while (after < formula.size() && formula.at(after).isSpace()) ++after;
        if (after < formula.size() && formula.at(after) == QLatin1Char('(')) {
            const QString name = word.mid(word.lastIndexOf(QLatin1Char('.')) + 1);
            if (fetching.contains(name)) return name;
        }
        i = end - 1;
    }
    return QString();
}
} // namespace

bool EditSession::typedChange(int sheet, quint32 row, quint32 col, const QString &typed, CellChange *out, bool *none, Outcome *problem)
{
    const Calculation *calc = m_book->calc.get();
    Calculation::CellContent before;
    {
        const std::shared_ptr<void> held = holdForReads();   // (the worker's nodes are read: the stored result and the held formula, for Undo)
        before = calc->content(sheet, row, col);
    }
    // (a cell that holds nothing has its row's or its column's format, and a cell typed in takes it)
    const quint32 baseStyle = before.exists ? before.style : implicitStyle(sheet, row, col);
    const QString code = m_book->book->styles().formatCode(baseStyle, m_locale);
    const EntryResult r = readEntry(linkTypedReferences(typed), entryOptions(sheet, code == QLatin1String("@")));
    if (!r.ok || !m_linkRefusal.isEmpty()) {  // (a quoted name that is a workbook not read is a sheet's name to the reader: refused all the same)
        problem->ok = false;
        problem->problem = m_linkRefusal.isEmpty() ? r.problem : m_linkRefusal;
        problem->problemAt = m_linkRefusal.isEmpty() ? r.problemAt : -1;
        return false;
    }
    if (m_noFetch && r.entry.kind == Entry::Kind::Formula) {
        const QString fetching = fetchingFunctionIn(r.entry.text);
        if (!fetching.isEmpty()) {
            problem->ok = false;
            problem->problem = tr("This sheet can't get data from the web, so %1 can't be used in it.").arg(fetching);
            return false;
        }
    }
    if (before.spilled && r.entry.kind == Entry::Kind::Formula && r.entry.text == spillingFormulaOf(*calc, sheet, row, col)) {
        // (the formula that fills the cell, entered as it was shown: the cell stays as it is, filled, and no formula is put in it)
        CellChange same;
        same.sheet = sheet;
        same.row = row;
        same.col = quint16(col);
        same.before = same.after = before;
        *none = true;
        *out = std::move(same);
        return true;
    }
    if (before.isFormula && r.entry.kind == Entry::Kind::Formula && r.entry.text != before.formula && r.entry.text == toFileFormula(shownFormula(before))) {
        // (the formula as the bar showed it, with the mark @ of the old rule: the cell stays as it is, and the file's formula is not rewritten)
        CellChange same;
        same.sheet = sheet;
        same.row = row;
        same.col = quint16(col);
        same.before = same.after = before;
        *none = true;
        *out = std::move(same);
        return true;
    }
    CellChange ch;
    ch.sheet = sheet;
    ch.row = row;
    ch.col = quint16(col);
    ch.before = before;
    ch.after = before;
    ch.after.exists = true;
    ch.after.isFormula = false;
    ch.after.dynamic = false;
    ch.after.spilled = false;
    ch.after.formula.clear();
    ch.after.hasHeld = false;   // (what the cell held before is not what is typed)
    ch.after.value = Value();
    ch.after.sharedString = -1;
    ch.after.style = baseStyle;
    const Entry &e = r.entry;
    switch (e.kind) {
    case Entry::Kind::Empty: break;
    case Entry::Kind::Number:
        ch.after.value = Value::number(e.number);
        // a cell that shows General takes the format that shows the entry as typed (one that has a format of its own keeps it)
        if (!e.formatCode.isEmpty() && (code == QLatin1String("General") || code.isEmpty())) ch.formatCode = e.formatCode;
        break;
    case Entry::Kind::Text:
        ch.after.value = Value::text(e.text);
        ch.textToShare = !m_book->book->sharedStringsPart().isEmpty();
        if (e.text.contains(QLatin1Char('\n')) && !m_book->book->styles().format(baseStyle).wrap) ch.wrapToSet = true;
        break;
    case Entry::Kind::Bool: ch.after.value = Value::boolean(e.number != 0); break;
    case Entry::Kind::Error: ch.after.value = Value::error(e.error); break;
    case Entry::Kind::Formula:
        ch.after.isFormula = true;
        ch.after.formula = e.text;
        ch.after.dynamic = Calculation::formulaCanSpill(e.text);   // (a formula that can give a block fills the cells below and beside it)
        break;
    }
    if (ch.after.value.isEmpty() && !ch.after.isFormula && (ch.after.style == 0 || !before.exists)) ch.after.exists = false;
    *none = sameMeaning(ch.before, ch.after) && ch.formatCode.isEmpty() && !ch.wrapToSet;   // (nothing to change)
    // (the formula of an older file typed again as it is, without the mark @, is the new kind: one that fills the cells it gives)
    if (*none && before.isFormula && !before.dynamic && !before.arrayRange.valid && !before.dataTable && ch.after.dynamic) *none = false;
    *out = std::move(ch);
    return true;
}

quint32 EditSession::implicitStyle(int sheet, quint32 row, quint32 col) const
{
    const Calculation *calc = m_book->calc.get();
    for (const RowSpec &r : calc->rowSpecsIn(sheet, row, row))
        if (r.row == row && r.customFormat && r.style != 0) return r.style;
    for (const ColumnSpan &c : calc->columnRuns(sheet, col, col))
        if (c.first <= col && col <= c.last) return c.style;
    return 0;
}

EditSession::Outcome EditSession::checkRule(int sheet, quint32 row, quint32 col, const Value &value, bool isFormula, const QString &typed) const
{
    Outcome out;
    const Calculation *calc = m_book->calc.get();
    const jp::office::sheet::Validation *rule = calc->validationAt(sheet, row, col);
    // (an entry that is empty, or a formula, is not held to a rule, nor is any when the file asks for no alert)
    if (!rule || rule->type == jp::office::sheet::Validation::Type::Any || !rule->showError || isFormula || value.isEmpty()) return out;
    {
        // (the rule is worked out with the worker held back: it reads the cells through the calculation, which the worker is working in)
        std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
        // (an entry is never taken unchecked: if the worker is not to be held for the moment, wait for it a little)
        for (int waited = 0; !hold && waited < kHoldWaitMs; waited += 10) {
            WorkbookLoader::noteHoldWait();
            QThread::msleep(10);
            hold = m_loader->hold();
        }
        if (!hold) {
            out.ok = false;
            out.problem = tr("JeffCrunch could not check what you typed against the rule for this cell just now, so it was not entered. Try again in a moment.");
            return out;
        }
        if (hold->calculation()->entryAllowed(sheet, row, col, *rule, value, typed)) return out;
    }
    out.ok = false;
    out.rule = true;
    out.ruleStyle = int(rule->style);
    out.ruleTitle = rule->errorTitle.isEmpty() ? tr("Invalid Entry") : rule->errorTitle;
    if (!rule->error.isEmpty()) out.problem = rule->error;
    else if (rule->style == jp::office::sheet::Validation::Style::Stop) out.problem = tr("That isn't allowed in this cell. Enter a value that fits the rule for the cell.");
    else if (rule->style == jp::office::sheet::Validation::Style::Warning) out.problem = tr("That doesn't fit the rule for this cell. Do you want to keep it anyway?");
    else out.problem = tr("That doesn't fit the rule for this cell.");
    return out;
}

bool EditSession::mayHaveRich(int sheet) const
{
    if (!m_rich.empty()) return true;
    if (!m_book || !m_book->book || !m_book->calc || sheet < 0 || sheet >= m_book->calc->sheetCount()) return false;
    return !m_book->book->sharedStrings().rich.isEmpty() || !m_book->calc->sheet(sheet).richTexts.isEmpty();
}

EditSession::Outcome EditSession::type(int sheet, quint32 row, quint32 col, const QString &typed, bool checkRule_, const jp::office::sheet::RichText *rich)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditCell(sheet, row, col, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    // a cell of a table's header row names a column
    int column = -1;
    const int table = m_book->book->tableHeaderAt(sheet, row, col, &column);
    if (table >= 0) return typeInHeader(sheet, row, col, table, column, typed);
    CellChange ch;
    bool none = false;
    PlanScope plan(this);
    if (!typedChange(sheet, row, col, typed, &ch, &none, &out)) return out;
    if (none) return out;
    if (checkRule_) {
        const Outcome rule = checkRule(sheet, row, col, ch.after.value, ch.after.isFormula, typed.trimmed());
        if (!rule.ok) return rule;
    }
    // a formula typed with the short forms of a table's cells ([@Amount]) is kept the way the file writes them
    if (ch.after.isFormula && ch.after.formula.contains(QLatin1Char('['))) {
        int inTable = tableAt(sheet, row, col);
        if (inTable < 0) inTable = growthByTyping(sheet, row, col).table;   // (a cell that makes the table grow is in it)
        ch.after.formula = fileFormOfStructuredRefs(ch.after.formula, inTable >= 0 ? m_book->book->tables()[inTable].name : QString());
    }
    // (in the in-thread mode a formula typed in a table's column fills the column: the rows it makes are counted before anything is done)
    if (m_loader && m_loader->inThread() && ch.after.exists && ch.after.isFormula) {
        const int inTable = tableAt(sheet, row, col);
        if (inTable >= 0 && m_book->book->tables()[inTable].hasData()) {
            const Table &t = m_book->book->tables()[inTable];
            const qint64 rows = qint64(t.dataLast()) - qint64(t.dataFirst()) + 1;
            if (refuseGrowth(rows, rows)) {
                out.ok = false;
                out.problem = m_growthRefusal;
                return out;
            }
        }
    }
    const CellChange entry = ch;
    Step step;
    if (rich && !rich->isEmpty() && !ch.after.isFormula && ch.after.value.isText() && ch.after.value.text() == rich->text && rich->runs.size() <= 10000 && rich->fonts.size() <= 10000) {
        const quint64 key = markOf(sheet, row, col);
        if (key != kNoKey) {
            SheetEdit e;
            e.kind = SheetEdit::Kind::RichText;
            e.sheet = sheet;
            SheetEdit::RichChange change;
            change.key = key;
            change.before = richOf(sheet, row, col);
            change.after = *rich;
            e.richChanges.push_back(change);
            step.sheets.push_back(std::move(e));
        }
    }
    step.cells.push_back(std::move(ch));
    commitLinkPlan();
    if (!pushStep(std::move(step), tr("Typing in %1").arg(cellName(row, col)))) {
        // (the in-thread mode refuses a step that would make the workbook bigger than it may be: nothing was changed, and the person is told)
        out.ok = false;
        out.problem = m_growthRefusal;
        return out;
    }
    // what typing in a table's cell, or next to one, brings with it: the table grows; a formula typed in an empty column becomes the column's
    // (the entry is done and stays; a growth the size limit refuses is told in `problem`, with `ok` still true)
    if (!growTableAfterEntry(sheet, row, col, entry) || !calculatedColumnAfterEntry(sheet, row, col, entry)) out.problem = m_growthRefusal;
    return out;
}

EditSession::Outcome EditSession::typeInto(int sheet, qint64 row1, qint64 col1, qint64 row2, qint64 col2, quint32 activeRow, quint32 activeCol, const QString &typed, bool checkRule_)
{
    Outcome out;
    QString why;
    if (!canEdit(&why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    row1 = std::max<qint64>(0, row1);
    col1 = std::max<qint64>(0, col1);
    row2 = std::min<qint64>(row2, jp::calc::kGridRows - 1);
    col2 = std::min<qint64>(col2, jp::calc::kGridCols - 1);
    if (row2 < row1 || col2 < col1) return out;
    if ((row2 - row1 + 1) * (col2 - col1 + 1) > kMaxCellsPerEdit) {
        out.ok = false;
        out.problem = tr("That is more cells than JeffCrunch changes at once (%1). Select fewer cells.").arg(QLocale().toString(kMaxCellsPerEdit));
        return out;
    }
    if (row1 == row2 && col1 == col2) return type(sheet, quint32(row1), quint32(col1), typed, checkRule_);
    // the entry as the cell with the cursor takes it; a formula of it is moved to each of the others
    CellChange first;
    bool none = false;
    PlanScope plan(this);
    if (!typedChange(sheet, activeRow, activeCol, typed, &first, &none, &out)) return out;
    // the cells a merged area hides (all but its top left) are left as they are
    std::set<quint64> hidden;
    for (const CellRange &m : m_book->calc->mergesOf(sheet)) {
        if (qint64(m.row1) > row2 || qint64(m.row2) < row1 || qint64(m.col1) > col2 || qint64(m.col2) < col1) continue;
        for (qint64 r = std::max<qint64>(m.row1, row1); r <= std::min<qint64>(m.row2, row2); ++r)
            for (qint64 c = std::max<qint64>(m.col1, col1); c <= std::min<qint64>(m.col2, col2); ++c)
                if (r != qint64(m.row1) || c != qint64(m.col1)) hidden.insert((quint64(r) << 32) | quint64(c));
    }
    Step step;
    for (qint64 r = row1; r <= row2; ++r) {
        for (qint64 c = col1; c <= col2; ++c) {
            if (!hidden.empty() && hidden.count((quint64(r) << 32) | quint64(c))) continue;
            if (!canEditCell(sheet, quint32(r), quint32(c), &why)) {
                out.ok = false;
                out.problem = why;
                return out;
            }
            int headerColumn = -1;
            if (m_book->book->tableHeaderAt(sheet, quint32(r), quint32(c), &headerColumn) >= 0) {
                out.ok = false;
                out.problem = tr("The first row of a table holds the names of its columns, so the same entry can't be put in every cell there.");
                return out;
            }
            CellChange ch;
            if (!typedChange(sheet, quint32(r), quint32(c), typed, &ch, &none, &out)) return out;
            if (ch.after.isFormula) ch.after.formula = jp::office::sheet::shiftFormula(first.after.formula, int(r - qint64(activeRow)), int(c - qint64(activeCol)));
            if (checkRule_) {
                const Outcome rule = checkRule(sheet, quint32(r), quint32(c), ch.after.value, ch.after.isFormula, typed.trimmed());
                if (!rule.ok) return rule;
            }
            if (!none || ch.after.isFormula) step.cells.push_back(std::move(ch));
        }
    }
    if (step.cells.empty()) return out;
    commitLinkPlan();
    if (!pushStep(std::move(step), tr("Typing in %1").arg(rangeName(jp::office::sheet::CellRange{quint32(row1), quint32(col1), quint32(row2), quint32(col2), true})))) {
        out.ok = false;
        out.problem = m_growthRefusal;
    }
    return out;
}

QString EditSession::calculationNote() const
{
    return calculationComplete() ? QString() : tr("This workbook has formulas that take too much work to calculate here, so some cells show an error instead of a value.");
}

bool EditSession::refuseGrowth(qint64 cells, qint64 formulas)
{
    if (!m_loader || !m_loader->inThread() || !m_book || !m_book->calc || (cells <= 0 && formulas <= 0)) return false;
    qint64 have = 0;
    for (int i = 0; i < m_book->calc->sheetCount(); ++i) have += qint64(m_book->calc->sheet(i).cells.cellCount());
    if (have + cells <= kInThreadMaxCells && m_book->calc->formulaCount() + formulas <= kInThreadMaxFormulas) return false;
    m_growthRefusal = tr("This change would make the workbook bigger than it can be here (up to %1 cells and %2 formulas), so nothing was changed.").arg(QLocale().toString(kInThreadMaxCells), QLocale().toString(kInThreadMaxFormulas));
    return true;
}

// What a step adds to the workbook at the most: the cells and formulas it puts where there were none, a column filled, a sheet copied.
bool EditSession::refuseGrowthOf(const Step &step)
{
    qint64 cells = 0, formulas = 0;
    for (const CellChange &c : step.cells) {
        cells += (c.after.exists ? 1 : 0) - (c.before.exists ? 1 : 0);
        formulas += (c.after.exists && c.after.isFormula ? 1 : 0) - (c.before.exists && c.before.isFormula ? 1 : 0);
    }
    for (const FillEdit &f : step.fills) {
        qint64 rows = qint64(f.row2) - f.row1 + 1;
        for (const auto &run : f.oldRuns) rows -= qint64(run.second) - run.first + 1;
        cells += rows;
        formulas += rows;
    }
    if (!step.styles.empty() && m_loader && m_loader->inThread() && m_book && m_book->calc) {
        // a look given to a cell that is not there makes the cell (a saved sheet lists it): counted as far as the cap, so that a selection of a million cells is not walked to the end
        for (const StyleCell &c : step.styles) {
            if (c.after == 0 || c.sheet < 0 || c.sheet >= m_book->calc->sheetCount() || m_book->calc->sheet(c.sheet).cells.find(c.row, c.col)) continue;
            if (++cells > kInThreadMaxCells) break;
        }
    }
    for (const SheetEdit &e : step.sheets) {
        if (e.kind != SheetEdit::Kind::Copy || e.copyOf < 0 || e.copyOf >= m_book->calc->sheetCount()) continue;
        const jp::office::sheet::Sheet &from = m_book->calc->sheet(e.copyOf);
        cells += qint64(from.cells.cellCount());
        from.cells.forEachReal([&](quint32, quint32, const Cell &c) {
            if (c.hasFormula()) ++formulas;
        });
    }
    return refuseGrowth(cells, formulas);
}

bool EditSession::pushStep(Step step, const QString &text, bool alreadyDone)
{
    if (!alreadyDone && refuseGrowthOf(step)) return false;
    m_lastCalculated = false;
    auto *command = new ChangeCells(this, std::move(step), text, m_undoBytes);
    if (alreadyDone) command->markDone();
    m_undo.push(command);
    trimUndo();
    // (the steps the push dropped, and those the trim forgot, may have held rows or columns that only they could bring back)
    bool dropped;
    {
        std::lock_guard<std::mutex> guard(m_lineDrops->lock);
        dropped = !m_lineDrops->records.empty();
    }
    if (dropped)
        if (std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold()) letGoOfLines(hold->calculation());
    return true;
}

bool EditSession::pushGrowing(Outcome &out, Step step, const QString &text)
{
    if (pushStep(std::move(step), text)) return true;
    out.ok = false;
    out.problem = m_growthRefusal;
    return false;
}

void EditSession::pushNoGrowth(Step step, const QString &text)
{
    pushStep(std::move(step), text);   // (it cannot add a cell or a formula, so it is never refused)
}

bool EditSession::amendTopStep(std::vector<ObjectEdit> edits)
{
    if (m_undo.count() == 0 || m_undo.index() != m_undo.count()) return false;
    auto *command = const_cast<ChangeCells *>(dynamic_cast<const ChangeCells *>(m_undo.command(m_undo.count() - 1)));
    if (!command || command->forgotten() || command->step()->cells.empty()) return false;
    // (the changes are made now; the step holds them, so Undo and Redo do them with its cells)
    for (const ObjectEdit &e : edits)
        if (m_objectHook) m_objectHook(e, true);
    for (ObjectEdit &e : edits) command->step()->objects.push_back(std::move(e));
    command->recount();
    return true;
}

EditSession::Outcome EditSession::typeInHeader(int sheet, quint32 row, quint32 col, int table, int column, const QString &typed)
{
    Outcome out;
    const Table &t = m_book->book->tables()[table];
    bool tooLong = false;
    const QString name = uniqueColumnName(typed, t.columns, column, &tooLong);
    if (name.isEmpty()) {
        out.ok = false;
        out.problem = tooLong ? tr("A column's name can have up to 255 characters. Shorten it, and try again.")
                              : tr("The first row of a table holds the names of its columns, so a cell there needs a name. Type one.");
        return out;
    }
    const QString oldName = t.columns[column];
    const Calculation::CellContent before = contentHeld(sheet, row, col);
    if (name == oldName && before.value == Value::text(name)) return out;   // (nothing to change)
    std::vector<CellChange> changes;
    CellChange ch;
    ch.sheet = sheet;
    ch.row = row;
    ch.col = quint16(col);
    ch.before = before;
    ch.after = before;
    ch.after.exists = true;
    ch.after.isFormula = false;
    ch.after.formula.clear();
    ch.after.value = Value::text(name);
    ch.after.sharedString = -1;
    ch.textToShare = !m_book->book->sharedStringsPart().isEmpty();
    changes.push_back(std::move(ch));
    // the formulas that name the column follow
    if (name != oldName) {
        bool tooMany = false;
        {
            std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
            if (!hold) {
                out.ok = false;
                out.problem = tr("The workbook is busy. Try again in a moment.");
                return out;
            }
            const Calculation *calc = hold->calculation();
            calc->forEachFormulaText([&](int s, quint32 r, quint32 c, const QString &text) {
                if (tooMany || !text.contains(QLatin1Char('['))) return;
                const bool inside = s == t.sheet && r >= t.row1 + quint32(t.headerRows) && r <= t.row2 && c >= t.col1 && c <= t.col2;
                const QString renamed = renameColumnInFormula(text, t.name, oldName, name, inside);
                if (renamed == text) return;
                if (qint64(changes.size()) >= kMaxCellsPerEdit) {
                    tooMany = true;
                    return;
                }
                CellChange f;
                f.sheet = s;
                f.row = r;
                f.col = quint16(c);
                f.before = calc->content(s, r, c);
                f.after = f.before;
                f.after.formula = renamed;
                changes.push_back(std::move(f));
            });
        }
        if (tooMany) {
            out.ok = false;
            out.problem = tr("More formulas than JeffCrunch changes at once (%1) use this column's name.").arg(QLocale().toString(kMaxCellsPerEdit));
            return out;
        }
    }
    Step step;
    step.cells = std::move(changes);
    if (name != oldName) {
        step.renames.push_back({table, column, oldName, name});
        // the formulas other tables keep for their columns that name the column follow it (the table's own follow with the rename)
        const QVector<Table> &all = m_book->book->tables();
        for (int i = 0; i < all.size(); ++i) {
            if (i == table) continue;
            Table other = all[i];
            bool changed = false;
            for (TableColumnInfo &c : other.info) {
                const QString a = renameColumnInFormula(c.calcFormula, t.name, oldName, name, false), b = renameColumnInFormula(c.totalsFormula, t.name, oldName, name, false);
                changed = changed || a != c.calcFormula || b != c.totalsFormula;
                c.calcFormula = a;
                c.totalsFormula = b;
            }
            if (!changed) continue;
            TableEdit e;
            e.kind = TableEdit::Kind::Replace;
            e.index = i;
            e.before = all[i];
            e.after = other;
            step.tables.push_back(std::move(e));
        }
    }
    if (!pushStep(std::move(step), tr("Typing in %1").arg(cellName(row, col)))) {
        out.ok = false;
        out.problem = m_growthRefusal;
    }
    return out;
}

CellRange EditSession::arrayAt(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || !m_book->calc) return CellRange();
    return m_book->calc->arrayRangeAt(sheet, row, col);
}

EditSession::Outcome EditSession::typeArray(int sheet, qint64 row1, qint64 col1, qint64 row2, qint64 col2, const QString &typed)
{
    Outcome out;
    auto refuse = [&](const QString &text) {
        out.ok = false;
        out.problem = text;
        return out;
    };
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) return refuse(why);
    row1 = std::max<qint64>(0, row1);
    col1 = std::max<qint64>(0, col1);
    row2 = std::min<qint64>(row2, jp::calc::kGridRows - 1);
    col2 = std::min<qint64>(col2, jp::calc::kGridCols - 1);
    if (row2 < row1 || col2 < col1) return out;
    const Calculation *calc = m_book->calc.get();
    std::shared_ptr<void> held = holdForReads();   // (the arrays' ranges and the nodes of the cells are read for Undo; let go before the step is pushed)
    // (one cell of an array stands for the whole array)
    if (row1 == row2 && col1 == col2) {
        CellRange whole = calc->arrayRangeAt(sheet, quint32(row1), quint32(col1));
        if (!whole.valid) whole = calc->arrayMeeting(sheet, quint32(row1), quint32(col1), quint32(row1), quint32(col1));   // (a cell of a huge array is not flagged)
        if (whole.valid) {
            row1 = whole.row1;
            col1 = whole.col1;
            row2 = whole.row2;
            col2 = whole.col2;
        }
    }
    if ((row2 - row1 + 1) * (col2 - col1 + 1) > kMaxCellsPerEdit)
        return refuse(tr("That is more cells than JeffCrunch changes at once (%1). Select fewer cells.").arg(QLocale().toString(kMaxCellsPerEdit)));
    PlanScope plan(this);
    {
        // (an array that meets the block goes whole or not at all: by its range, as the cells of a huge one are not flagged)
        const CellRange met = calc->arrayMeeting(sheet, quint32(row1), quint32(col1), quint32(row2), quint32(col2));
        if (met.valid && (qint64(met.row1) < row1 || qint64(met.row2) > row2 || qint64(met.col1) < col1 || qint64(met.col2) > col2)) return refuse(tr("You can't change part of an array or a data table."));
    }
    const Calculation::CellContent first = calc->content(sheet, quint32(row1), quint32(col1));
    const quint32 baseStyle = first.exists ? first.style : implicitStyle(sheet, quint32(row1), quint32(col1));
    const QString code = m_book->book->styles().formatCode(baseStyle, m_locale);
    const EntryResult r = readEntry(linkTypedReferences(typed), entryOptions(sheet, code == QLatin1String("@")));
    if (!r.ok || !m_linkRefusal.isEmpty()) {
        out.ok = false;
        out.problem = m_linkRefusal.isEmpty() ? r.problem : m_linkRefusal;
        out.problemAt = m_linkRefusal.isEmpty() ? r.problemAt : -1;
        return out;
    }
    if (r.entry.kind != Entry::Kind::Formula) return refuse(tr("An array formula starts with an equal sign. Type a formula, and press Ctrl+Shift+Enter again."));
    for (const CellRange &m : calc->mergesOf(sheet))
        if (qint64(m.row1) <= row2 && qint64(m.row2) >= row1 && qint64(m.col1) <= col2 && qint64(m.col2) >= col1)
            return refuse(tr("An array formula can't be entered over merged cells. Unmerge them, or select other cells."));
    std::vector<CellChange> changes;
    for (qint64 row = row1; row <= row2; ++row) {
        for (qint64 col = col1; col <= col2; ++col) {
            const quint32 rr = quint32(row), cc = quint32(col);
            Calculation::CellContent before = calc->content(sheet, rr, cc);
            if (before.dataTable) return refuse(tr("A data table can't be changed this way."));
            if (before.spilled || before.dynamic) return refuse(tr("%1 is part of a block that a formula fills. Clear that formula first.").arg(cellName(rr, cc)));
            if (isLocked(sheet, before.exists ? before.style : implicitStyle(sheet, rr, cc), rr, cc)) return refuse(lockedMessage());
            if (tableAt(sheet, rr, cc) >= 0 || m_book->book->tableHeaderAt(sheet, rr, cc, nullptr) >= 0) return refuse(tr("An array formula can't be entered in a table. Select cells outside the table."));
            if (!before.editable) {
                const CellRange whole = calc->arrayRangeAt(sheet, rr, cc);
                if (!whole.valid || qint64(whole.row1) < row1 || qint64(whole.row2) > row2 || qint64(whole.col1) < col1 || qint64(whole.col2) > col2) return refuse(tr("You can't change part of an array or a data table."));
                if (!before.arrayRange.valid) {
                    before.isFormula = false;
                    before.formula.clear();
                    before.value = Value();
                    before.editable = true;
                }
            }
            CellChange ch;
            ch.sheet = sheet;
            ch.row = rr;
            ch.col = quint16(cc);
            ch.before = before;
            ch.after = before;
            ch.after.exists = true;
            ch.after.style = before.exists ? before.style : implicitStyle(sheet, rr, cc);
            ch.after.isFormula = false;
            ch.after.dynamic = false;
            ch.after.formula.clear();
            ch.after.hasHeld = false;
            ch.after.hasStored = false;
            ch.after.value = Value();
            ch.after.sharedString = -1;
            ch.after.arrayRange = CellRange();
            ch.array = true;
            if (row == row1 && col == col1) {
                ch.after.isFormula = true;
                ch.after.formula = r.entry.text;
                ch.after.arrayRange = CellRange{quint32(row1), quint32(col1), quint32(row2), quint32(col2), true};
            }
            changes.push_back(std::move(ch));
        }
    }
    // (the cells that hold a formula of an array go last, the new one's among them: Undo and Redo make the arrays from them when the others are put)
    // (and the new array's first cell is the very last: the cells of an array it covers are ordinary ones by then, and are all made its members)
    std::stable_sort(changes.begin(), changes.end(), [](const CellChange &a, const CellChange &b) {
        const auto rank = [](const CellChange &c) { return c.after.arrayRange.valid ? 2 : c.before.arrayRange.valid ? 1 : 0; };
        return rank(a) < rank(b);
    });
    held.reset();
    commitLinkPlan();
    Step step;
    step.cells = std::move(changes);
    if (!pushStep(std::move(step), tr("Array formula in %1").arg(rangeName(CellRange{quint32(row1), quint32(col1), quint32(row2), quint32(col2), true})))) {
        out.ok = false;
        out.problem = m_growthRefusal;
    }
    return out;
}

EditSession::Outcome EditSession::clear(int sheet, qint64 row1, qint64 col1, qint64 row2, qint64 col2)
{
    return clearRanges(sheet, {CellRange{quint32(std::max<qint64>(0, row1)), quint32(std::max<qint64>(0, col1)), quint32(std::max<qint64>(0, row2)), quint32(std::max<qint64>(0, col2)), true}});
}

EditSession::Outcome EditSession::clearRanges(int sheet, const std::vector<CellRange> &ranges)
{
    Outcome out;
    QString why;
    if (!canEdit(&why) || !canEditSheet(sheet, &why)) {
        out.ok = false;
        out.problem = why;
        return out;
    }
    const Calculation *calc = m_book->calc.get();
    const Sheet &s = calc->sheet(sheet);
    std::vector<CellChange> changes;
    bool tooMany = false, array = false, locked = false, header = false;
    std::set<quint64> done;   // (a cell in two of the ranges is cleared once)
    std::shared_ptr<void> held = holdForReads();   // (the nodes of the cells are read for Undo; let go before the step is pushed)
    for (const CellRange &range : ranges) {
    const qint64 row1 = range.row1, col1 = range.col1, row2 = range.row2, col2 = range.col2;
    s.cells.forEachInRange(quint32(row1), quint32(col1), quint32(row2), quint32(col2), [&](quint32 cellRow, quint32 cellCol, const Cell &c) {
        if (!done.insert((quint64(cellRow) << 32) | cellCol).second) return true;
        Calculation::CellContent before = calc->content(sheet, cellRow, cellCol);
        bool inArray = false;
        if (!before.editable) {
            // (an array goes whole: when every cell of it is in the range, they are all cleared; part of one is not)
            const CellRange whole = calc->arrayRangeAt(sheet, cellRow, cellCol);
            if (!whole.valid || qint64(whole.row1) < row1 || qint64(whole.row2) > row2 || qint64(whole.col1) < col1 || qint64(whole.col2) > col2) {
                array = true;
                return false;
            }
            inArray = true;
            if (!before.arrayRange.valid) {
                // (a cell that is not the array's first holds only what the array gives it)
                before.isFormula = false;
                before.formula.clear();
                before.value = Value();
                before.editable = true;
            }
        }
        if (!inArray && !before.isFormula && before.value.isEmpty()) return true;   // (only a format: it stays)
        if (m_book->book->tableHeaderAt(sheet, cellRow, cellCol, nullptr) >= 0) {
            header = true;
            return false;
        }
        if (isLocked(sheet, before.style, cellRow, cellCol)) {
            locked = true;
            return false;
        }
        if (qint64(changes.size()) >= kMaxCellsPerEdit) {
            tooMany = true;
            return false;
        }
        CellChange ch;
        ch.sheet = sheet;
        ch.row = cellRow;
        ch.col = cellCol;
        ch.before = before;
        ch.after = before;
        ch.after.isFormula = false;
        ch.after.formula.clear();
        ch.after.value = Value();
        ch.after.sharedString = -1;
        ch.after.arrayRange = CellRange();
        ch.array = inArray;
        if (ch.after.style == 0) ch.after.exists = false;
        changes.push_back(std::move(ch));
        return true;
    });
    if (array || locked || header || tooMany) break;
    }
    held.reset();
    // (the cell that holds an array's formula goes last: Undo makes the array again from it, when the others are put back)
    std::stable_partition(changes.begin(), changes.end(), [](const CellChange &c) { return !c.before.arrayRange.valid; });
    if (array) {
        out.ok = false;
        out.problem = tr("You can't change part of an array or a data table.");
        return out;
    }
    if (locked) {
        out.ok = false;
        out.problem = lockedMessage();
        return out;
    }
    if (header) {
        out.ok = false;
        out.problem = tr("The first row of a table holds the names of its columns, so it can't be cleared. Select the cells below it, or type another name.");
        return out;
    }
    if (tooMany) {
        out.ok = false;
        out.problem = tr("That is more cells than JeffCrunch clears at once (%1). Select fewer cells.").arg(QLocale().toString(kMaxCellsPerEdit));
        return out;
    }
    if (changes.empty()) return out;
    const QString what = changes.size() == 1 ? tr("Clearing %1").arg(cellName(changes[0].row, changes[0].col))
                                             : QCoreApplication::translate("jp::crunch::EditSession", "Clearing %n cell(s)", nullptr, int(changes.size()));
    Step step;
    step.cells = std::move(changes);
    if (!pushStep(std::move(step), what)) {
        out.ok = false;
        out.problem = m_growthRefusal;
    }
    return out;
}

bool EditSession::apply(Step *step, bool forward)
{
    for (const ObjectEdit &o : step->objects)
        if (m_objectHook) m_objectHook(o, forward);
    for (const PageEdit &e : step->pages) {
        m_pages.set(e.sheet, forward ? e.after : e.before);
        Q_EMIT pageSetupChanged(e.sheet);
    }
    for (const SideEdit &e : step->sides) {
        m_anchors.apply(e, forward);
        forgetNotes();
        Q_EMIT anchorsChanged(e.sheet);
    }
    for (const ProtectEdit &e : step->protections) {
        if (e.sheet < 0) m_book->book->setWorkbookProtection(forward ? e.bookAfter : e.bookBefore);
        else m_book->calc->setProtection(e.sheet, forward ? e.sheetAfter : e.sheetBefore);
        Q_EMIT protectionChanged(e.sheet);
    }
    // (a step of objects, of page setups, or of notes and links alone changes no cell: the worker is not held for it)
    if ((!step->objects.empty() || !step->pages.empty() || !step->sides.empty() || !step->protections.empty()) && step->cells.empty() && step->renames.empty() && step->sizes.empty() && step->merges.empty() && !step->structure) return true;
    if (step->structure) {
        ++m_outlineRevision;   // (rows or columns put in or taken out move the lines)
        return applyStructure(step, forward);
    }
    QElapsedTimer waited;
    waited.start();
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    m_lastHoldWait = waited.nsecsElapsed() / 1000;
    m_longestHoldWait = std::max(m_longestHoldWait, m_lastHoldWait);
    if (!hold) return false;
    Calculation *calc = hold->calculation();
    Workbook &book = *m_book->book;
    if (m_holdHook) m_holdHook(calc, false);
    std::set<int> tableSheets;
    applyTableEdits(step, forward, calc, book, &tableSheets);
    applyPivotEdits(step, forward, book);
    std::map<int, std::vector<ValueStore::Item>> cells;
    std::vector<ValueStore::Item> formulas;
    // the cells a formula was filled into (or taken out of, by Undo), one row at a time; the values of the formulas come from the worker
    auto putFills = [&] {
        if (step->fills.empty()) return;
        Calculation::BulkEdit bulk(calc);
        for (const FillEdit &f : step->fills) {
            auto oldHolds = [&](quint32 row) {
                const auto run = std::upper_bound(f.oldRuns.begin(), f.oldRuns.end(), row, [](quint32 r, const std::pair<quint32, quint32> &x) { return r < x.first; });
                return run != f.oldRuns.begin() && row <= std::prev(run)->second;
            };
            for (quint32 row = f.row1; row <= f.row2; ++row) {
                ValueStore::Item it;
                it.sheet = f.sheet;
                it.row = row;
                it.col = f.col;
                if (forward) {
                    calc->setFormula(f.sheet, row, f.col, shiftFormula(f.formula, int(qint64(row) - qint64(f.base)), 0), Calculation::Marking::Later);
                    formulas.push_back(it);
                } else if (oldHolds(row)) {
                    calc->setFormula(f.sheet, row, f.col, shiftFormula(f.oldFormula, int(qint64(row) - qint64(f.oldBase)), 0), Calculation::Marking::Later);
                    formulas.push_back(it);
                } else {
                    const quint32 style = calc->content(f.sheet, row, f.col, false).style;
                    calc->setValue(f.sheet, row, f.col, Value(), Calculation::Marking::Later);
                    calc->setStyle(f.sheet, row, f.col, style);
                }
                markTouched(f.sheet, row, f.col);
                cells[f.sheet].push_back(it);
                if (row == f.row2) break;
            }
        }
        };
    if (!forward) putFills();   // (Undo takes the fills out first: the cells that were there come back after)
    {
        Calculation::BulkEdit bulk(calc);   // (what waits to be worked out is put right once, not at each of the cells)
        std::optional<ShownRounder> shown;   // (precision as displayed: a number put in is kept as its cell shows it)
        if (forward && m_calcNow.precisionAsShown) shown.emplace(book.styles(), book.info().dateSystem);
        for (const CellChange &ch : step->cells)
            if (ch.array) calc->dissolveArrayAt(ch.sheet, ch.row, ch.col);   // (an array is put in or taken out whole: its cells are ordinary ones while they are put)
        for (CellChange &ch : step->cells) {
            if (forward) {
                if (ch.textToShare) {
                    ch.after.sharedString = book.addSharedString(ch.after.value.text());
                    ch.textToShare = false;
                }
                if (ch.look) {
                    ch.after.style = book.formatWith(ch.after.style, *ch.look);
                    ch.look.reset();
                }
                if (!ch.formatCode.isEmpty()) {
                    ch.after.style = book.formatWithNumberFormat(ch.after.style, book.numberFormatId(ch.formatCode));
                    ch.formatCode.clear();
                }
                if (ch.keepBorders) {
                    const jp::office::sheet::Styles &st = book.styles();
                    const jp::office::sheet::BorderSpec &kept = st.border(st.format(ch.before.exists ? ch.before.style : 0).border);
                    jp::office::sheet::FormatChange borders;
                    borders.left = kept.left;
                    borders.right = kept.right;
                    borders.top = kept.top;
                    borders.bottom = kept.bottom;
                    borders.diagonal = kept.diagonal;
                    borders.diagonalUp = kept.diagonalUp;
                    borders.diagonalDown = kept.diagonalDown;
                    ch.after.style = book.formatWith(ch.after.style, borders);
                    ch.keepBorders = false;
                }
                if (ch.wrapToSet) {
                    jp::office::sheet::FormatChange wrap;
                    wrap.wrap = true;
                    ch.after.style = book.formatWith(ch.after.style, wrap);
                    ch.wrapToSet = false;
                }
                if (shown && !ch.styleOnly && ch.after.exists && !ch.after.isFormula && ch.after.value.isNumber()) ch.after.value = Value::number(shown->round(ch.after.style, ch.after.value.number()));
            }
            const Calculation::CellContent &c = forward ? ch.after : ch.before;
            if (ch.styleOnly) {
                // only the cell's format changes: its value, its formula, and the array it may be part of are not touched
                calc->setStyle(ch.sheet, ch.row, ch.col, c.style);
                markFormatted(ch.sheet, ch.row, ch.col);
                ValueStore::Item styled;
                styled.sheet = ch.sheet;
                styled.row = ch.row;
                styled.col = ch.col;
                cells[ch.sheet].push_back(styled);
                continue;
            }
            if (ch.array && c.isFormula && c.arrayRange.valid) calc->putArray(ch.sheet, ch.row, ch.col, c, Calculation::Marking::Later);
            else calc->put(ch.sheet, ch.row, ch.col, c, Calculation::Marking::Later);
            markTouched(ch.sheet, ch.row, ch.col);
            ValueStore::Item it;
            it.sheet = ch.sheet;
            it.row = ch.row;
            it.col = ch.col;
            cells[ch.sheet].push_back(it);
            if (c.isFormula) {
                // (a formula the engine keeps apart has the result it had, which the worker does not tell: the cell shows it at once)
                if (c.hasStored) it.value = c.stored;
                formulas.push_back(it);
            }
        }
    }
    if (forward) putFills();
    if (!step->numbers.empty()) {
        // the numbers rounded to what their cells show (nothing else of the cell changes)
        Calculation::BulkEdit bulk(calc);
        for (const NumberCell &n : step->numbers) {
            calc->setValue(n.sheet, n.row, n.col, Value::number(forward ? n.after : n.before), Calculation::Marking::Later, -1, true);   // (a date stays a date)
            markTouched(n.sheet, n.row, n.col);
            ValueStore::Item it;
            it.sheet = n.sheet;
            it.row = n.row;
            it.col = n.col;
            cells[n.sheet].push_back(it);
        }
    }
    {
        // the cells whose format alone changed: told one by one, or, when there are very many, as the whole sheet being drawn again
        const bool many = step->styles.size() > 20000;
        std::set<int> sheetsStyled;
        for (const StyleCell &sc : step->styles) {
            calc->setStyle(sc.sheet, sc.row, sc.col, forward ? sc.after : sc.before);
            markFormatted(sc.sheet, sc.row, sc.col);
            sheetsStyled.insert(sc.sheet);
            if (many) continue;
            ValueStore::Item styled;
            styled.sheet = sc.sheet;
            styled.row = sc.row;
            styled.col = sc.col;
            cells[sc.sheet].push_back(styled);
        }
        if (many)
            for (const int sheet : sheetsStyled) m_sheetsRestyled.insert(sheet);
    }
    for (TableRename &r : step->renames) {
        book.setTableColumnName(r.table, r.column, forward ? r.after : r.before);
        // the defined names that name the column follow, and the file's other parts that do are told at a save
        const QString table = r.table >= 0 && r.table < book.tables().size() ? book.tables()[r.table].name : QString();
        const jp::office::sheet::ColumnRename was{table, r.before, r.after, ++m_opSeq}, back{table, r.after, r.before, ++m_opSeq};
        if (forward) {
            r.names = calc->renameColumnInNames(table, r.before, r.after);
            m_renames.push_back(was);
        } else {
            calc->restoreNames(r.names);
            if (!m_renames.empty() && m_renames.back() == was) m_renames.pop_back();
            else m_renames.push_back(back);
        }
    }
    if (!applyNameEdits(step, forward, calc)) return false;
    if (!tableSheets.empty()) calc->tablesChanged();
    // (the rows a filter or a person hid or showed: the subtotals leave out the rows that are hidden)
    {
        // (only a row that was hidden or shown matters, not one that was made taller)
        auto hiddenOf = [](const auto &specs) {
            std::set<quint32> rows;
            for (const RowSpec &r : specs)
                if (r.hidden) rows.insert(r.row);
            return rows;
        };
        std::set<int> hiddenSheets;
        for (const RowSpecsEdit &e : step->rowSpecs)
            if (hiddenOf(e.before) != hiddenOf(e.after)) hiddenSheets.insert(e.sheet);
        for (const SizeEdit &e : step->sizes)
            if (!e.columns && hiddenOf(e.rowsBefore) != hiddenOf(e.rowsAfter)) hiddenSheets.insert(e.sheet);
        for (const int hs : hiddenSheets) calc->hiddenRowsAndSubtotals(hs);
    }   // (the formulas that name a table's columns are worked out again, now that the cells and the tables are as they are to be)
    applyCalcEdits(step, forward, calc);
    applySizes(step, forward, calc);
    for (const MergeEdit &m : step->merges) {
        calc->setMerges(m.sheet, forward ? m.after : m.before, forward ? m.countAfter : m.countBefore);
        m_mergesChanged.insert(m.sheet);
    }
    for (const FormatEdit &f : step->formats) {
        SheetFormat now = forward ? f.after : f.before;
        if (f.before.summaryBelow != f.after.summaryBelow || f.before.summaryRight != f.after.summaryRight || f.before.applyStyles != f.after.applyStyles) {
            // (what the file has: the places the sheet had before the first step since it was read or saved, done or undone; the save writes them again only if they are not those)
            const SheetFormat &left = forward ? f.before : f.after;
            m_summaryOnDisk.emplace(f.sheet, std::make_tuple(left.summaryBelow, left.summaryRight, left.applyStyles));
            now.summaryEdited = true;
            ++m_outlineRevision;
        }
        calc->setSheetFormat(f.sheet, now);
        m_formatsChanged.insert(f.sheet);
    }
    for (const FilterEdit &f : step->filters) {
        calc->setAutoFilter(f.sheet, forward ? f.after : f.before);
        m_filtersChanged.insert(f.sheet);
    }
    for (const RowSpecsEdit &e : step->rowSpecs) {
        calc->setRowSpecsOf(e.sheet, forward ? e.after : e.before);
        auto at = m_filterRows.find(e.sheet);
        if (at == m_filterRows.end()) m_filterRows[e.sheet] = {e.first, e.last};
        else {
            at->second.first = std::min(at->second.first, e.first);
            at->second.second = std::max(at->second.second, e.last);
        }
    }
    for (const auto &p : step->permutes) applyPermute(*p, forward);
    if (!applySheetEdits(step, forward, calc, book)) return false;
    if (!step->tables.empty() && !step->sheets.empty()) calc->tablesChanged();   // (the tables of a sheet copied are looked up where the sheets are now)
    if (m_holdHook) m_holdHook(calc, true);
    // (a change of formats alone leaves nothing for the worker to work out)
    bool valuesChanged = !step->renames.empty() || !step->tables.empty() || !step->pivots.empty() || !step->fills.empty() || !step->names.empty() || !step->calcs.empty();
    for (const CellChange &ch : step->cells) valuesChanged = valuesChanged || !ch.styleOnly;
    for (const SheetEdit &e : step->sheets) valuesChanged = valuesChanged || e.kind == SheetEdit::Kind::Insert || e.kind == SheetEdit::Kind::Copy || e.kind == SheetEdit::Kind::Delete || e.kind == SheetEdit::Kind::Rename;
    if (valuesChanged) hold->changed();
    hold.reset();   // (the worker has the model again, and works out what these changes make)
    m_tracking = true;
    // a formula put in a cell has no value until the worker gives it one: it shows nothing, not the value of what was there
    if (!formulas.empty()) {
        // (the store has values by the ids of rows and columns: these are at places)
        std::vector<ValueStore::Item> byIds;
        byIds.reserve(formulas.size());
        for (ValueStore::Item &it : formulas) {
            const CellStore &cells = m_book->calc->sheet(it.sheet).cells;
            const quint32 rowId = cells.rowIdAt(it.row), colId = cells.colIdAt(it.col);
            if (rowId == CellStore::kNoLine || colId == CellStore::kNoLine) continue;
            it.row = rowId;
            it.col = colId;
            byIds.push_back(std::move(it));
        }
        m_values->apply(byIds);
    }
    for (auto &entry : cells) Q_EMIT cellsChanged(entry.first, entry.second);
    if (!step->sizes.empty() || !step->filters.empty() || !step->rowSpecs.empty()) ++m_outlineRevision;   // (the lines' sizes, hiding, or outline may be other than they were)
    for (const SizeEdit &e : step->sizes) Q_EMIT sizesChanged(e.sheet);
    for (const int sheet : m_sheetsRestyled) Q_EMIT sizesChanged(sheet);
    m_sheetsRestyled.clear();
    for (const MergeEdit &m : step->merges) Q_EMIT sizesChanged(m.sheet);
    for (const FormatEdit &f : step->formats) Q_EMIT sizesChanged(f.sheet);
    for (const FilterEdit &f : step->filters) Q_EMIT sizesChanged(f.sheet);
    for (const RowSpecsEdit &e : step->rowSpecs) Q_EMIT sizesChanged(e.sheet);
    for (const int s : tableSheets) Q_EMIT tablesChanged(s);
    for (const SheetEdit &e : step->sheets)
        if (e.kind == SheetEdit::Kind::Sparklines) Q_EMIT sparklinesChanged(e.sheet);
    if (!step->sheets.empty()) Q_EMIT sheetsChanged();
    if (!step->calcs.empty()) Q_EMIT calcSettingsChanged();
    return true;
}

// A sort done (forward) or taken back: what the file's notes and links on the cells are to follow is kept in order, with how many edits to rows and columns had been made.
void EditSession::applyPermute(jp::office::sheet::CellPermute &p, bool forward)
{
    forgetNotes();
    m_anchors.permute(p, forward);
    Q_EMIT anchorsChanged(p.sheet);
    if (forward) {
        p.after = m_edits.size();
        m_permutes.push_back(p);
        return;
    }
    const auto &last = m_permutes.empty() ? p : m_permutes.back();
    if (!m_permutes.empty() && last.sheet == p.sheet && last.columns == p.columns && last.first == p.first && last.to == p.to && last.after == m_edits.size()) {
        m_permutes.pop_back();
        return;
    }
    // (after a save, or with the edits made since not in the same order: the way back is a sort of its own)
    jp::office::sheet::CellPermute back = p;
    for (size_t i = 0; i < p.to.size(); ++i)
        if (p.to[i] >= p.first && p.to[i] - p.first < back.to.size()) back.to[p.to[i] - p.first] = p.first + quint32(i);
    back.after = m_edits.size();
    m_permutes.push_back(back);
}

bool EditSession::stepDropsPassword(bool redo, jp::office::sheet::PasswordHash *hash, QString *what) const
{
    const int at = redo ? m_undo.index() : m_undo.index() - 1;
    if (at < 0 || at >= m_undo.count()) return false;
    bool found = false;
    eachStep(m_undo.command(at), [&](ChangeCells *cmd) {
        const Step &step = *cmd->step();
        for (const ProtectEdit &e : step.protections) {
            // the password the step leaves is the one it drops, if it is not the same as the one it puts
            const jp::office::sheet::PasswordHash &from = e.sheet < 0 ? (redo ? e.bookBefore.password : e.bookAfter.password) : (redo ? e.sheetBefore.password : e.sheetAfter.password);
            const jp::office::sheet::PasswordHash &to = e.sheet < 0 ? (redo ? e.bookAfter.password : e.bookBefore.password) : (redo ? e.sheetAfter.password : e.sheetBefore.password);
            if (found || !from.isSet() || from == to) continue;
            found = true;
            *hash = from;
            *what = e.sheet < 0 ? tr("the workbook") : m_book->book->info().sheets.value(e.sheet).name;
        }
    });
    return found;
}

void EditSession::forgetNotes()
{
    for (auto &entry : m_notes) entry.second.notes.reset();
}

bool EditSession::widenLastStep(int index, int sheet, quint32 col, double width)
{
    auto *cmd = const_cast<ChangeCells *>(dynamic_cast<const ChangeCells *>(m_undo.command(index)));
    if (!cmd || cmd->forgotten() || cmd->step()->structure || (cmd->step()->cells.empty() && cmd->step()->styles.empty()) || col >= kMaxColumns) return false;
    bool inColumn = false;
    for (const CellChange &c : cmd->step()->cells) inColumn = inColumn || (c.sheet == sheet && c.col == col);
    for (const StyleCell &c : cmd->step()->styles) inColumn = inColumn || (c.sheet == sheet && c.col == col);   // (a number format is a step of styles)
    if (!inColumn) return false;
    SizeEdit e;
    e.sheet = sheet;
    e.columns = true;
    e.first = e.last = col;
    e.columnsBefore = m_book->calc->columnRuns(sheet, col, col);
    ColumnSpan c = e.columnsBefore.empty() ? ColumnSpan() : e.columnsBefore.front();
    if (!e.columnsBefore.empty() && (c.customWidth || c.hidden || (c.width >= 0 && c.width >= width))) return false;   // (a width a person set stays, and a column wide enough is left)
    c.first = c.last = col;
    c.width = width;
    c.customWidth = false;
    e.columnsAfter.push_back(c);
    std::unique_ptr<WorkbookLoader::Hold> hold = m_loader->hold();
    if (!hold) return false;
    hold->calculation()->setColumnRuns(sheet, col, col, e.columnsAfter);
    hold.reset();
    markColumnResized(sheet, col);
    cmd->step()->sizes.push_back(e);
    cmd->recount();
    Q_EMIT sizesChanged(sheet);
    return true;
}

void EditSession::applySizes(Step *step, bool forward, Calculation *calc)
{
    for (const SizeEdit &e : step->sizes) {
        if (e.columns) {
            calc->setColumnRuns(e.sheet, e.first, e.last, forward ? e.columnsAfter : e.columnsBefore);
            for (quint32 c = e.first; c <= e.last; ++c) markColumnResized(e.sheet, c);
            for (const auto *list : {&e.columnsBefore, &e.columnsAfter})
                for (const ColumnSpan &c : *list)
                    if (c.outline != 0 || c.collapsed) m_formatsChanged.insert(e.sheet);   // (the file says how deep the outline goes: see the save)
        } else {
            calc->setRowSpecs(e.sheet, e.first, e.last, forward ? e.rowsAfter : e.rowsBefore);
            for (quint32 r = e.first; r <= e.last; ++r) markRowResized(e.sheet, r);
            for (const auto *list : {&e.rowsBefore, &e.rowsAfter})
                for (const RowSpec &r : *list)
                    if (r.outline != 0 || r.collapsed) m_formatsChanged.insert(e.sheet);
        }
    }
}

void EditSession::markColumnResized(int sheet, quint32 col)
{
    const quint32 id = m_book->calc->sheet(sheet).cells.colIdAt(col);
    if (id != CellStore::kNoLine) m_columnsResized.insert(keyOf(sheet, 0, id));
}

void EditSession::markRowResized(int sheet, quint32 row)
{
    const quint32 id = m_book->calc->sheet(sheet).cells.rowIdAt(row);
    if (id != CellStore::kNoLine && id < (quint32(1) << 24)) m_rowsResized.insert(keyOf(sheet, id, 0));
}

qint64 EditSession::changedCells() const
{
    qint64 n = 0;
    m_touched.forEach([&](quint64 key) {
        int sheet;
        quint32 row, col;
        n += placeOfMark(key, &sheet, &row, &col) ? 1 : 0;
    });
    return n;
}

qint64 EditSession::changedResults() const
{
    qint64 n = 0;
    for (const auto &entry : m_results) {
        int sheet;
        quint32 row, col;
        n += placeOfMark(entry.first, &sheet, &row, &col) ? 1 : 0;
    }
    return n;
}

bool EditSession::storedOf(int sheet, quint32 rowId, quint32 colId, Value *out) const
{
    const Sheet &s = m_book->calc->sheet(sheet);
    const std::optional<Cell> c = s.cells.findById(rowId, colId);
    if (!c || !c->hasFormula() || (c->flags & (SpillMember | ArrayMember | DataTable))) return false;
    switch (c->type) {
    case CellType::Empty: return false;
    case CellType::Number:
    case CellType::Date: *out = Value::number(c->number); return true;
    case CellType::SharedString: *out = Value::text(m_book->book->sharedStrings().at(c->textIndex())); return true;
    case CellType::InlineString:
    case CellType::FormulaString: *out = Value::text(s.texts.value(c->textIndex())); return true;
    case CellType::Bool: *out = Value::boolean(c->number != 0); return true;
    case CellType::Error: *out = Value::error(jp::calc::ErrorKind(std::max(0, std::min(int(jp::calc::ErrorKind::Unknown), int(c->number))))); return true;
    }
    return false;
}

bool EditSession::storedEquals(int sheet, quint32 rowId, quint32 colId, const Value &value) const
{
    const Sheet &s = m_book->calc->sheet(sheet);
    const std::optional<Cell> c = s.cells.findById(rowId, colId);
    if (!c) return false;
    switch (c->type) {
    case CellType::Empty: return value.isEmpty();
    case CellType::Number:
    case CellType::Date: return sameValue(Value::number(c->number), value);
    case CellType::SharedString: return value.isText() && value.text() == m_book->book->sharedStrings().at(c->textIndex());
    case CellType::InlineString:
    case CellType::FormulaString: return value.isText() && value.text() == s.texts.value(c->textIndex());
    case CellType::Bool: return value.isBool() && value.boolean() == (c->number != 0);
    case CellType::Error: return value.isError() && int(value.errorKind()) == int(c->number);
    }
    return false;
}

void EditSession::noteResults(const std::vector<ValueStore::Item> &items)
{
    if (!m_book || !m_book->calc) return;
    for (const ValueStore::Item &it : items) {
        const quint64 key = keyOf(it.sheet, it.row, it.col);
        if (m_touched.count(key)) continue;
        const Sheet &s = m_book->calc->sheet(it.sheet);
        const std::optional<Cell> c = s.cells.findById(it.row, it.col);
        // (before any edit only a formula that is worked out each time is followed: the answer of the moment, which a save writes in place of the one the file stored)
        if (!m_tracking && !(c && m_book->calc->worksOutEachTime(it.sheet, *c))) continue;
        if (it.value.isEmpty() && (!c || !(c->hasFormula() || (c->flags & (ArrayMember | Tainted))))) {
            // (a cell a formula that spills filled and no longer fills: it holds nothing now, and the file's cell for it is taken out)
            Value was;
            if (m_values->find(it.sheet, it.row, it.col, &was) && !was.isEmpty() && (!c || c->type == CellType::Empty)) m_touched.insert(key);
            continue;
        }
        if (!c || !(c->hasFormula() || (c->flags & (ArrayMember | Tainted)))) continue;   // (a cell of a data table is a plain cell, marked: the table's values are results too)
        // What the engine had for the cell before this (the store is told after): a result that is the same is not a change, and the file's own value stays (the engine's differences from the
        // program that wrote the file are not made into changes by a formula being worked out again). A result that comes back to the value the engine had before the first change is the file's again.
        Value before;
        const bool hadBefore = m_values->find(it.sheet, it.row, it.col, &before);
        const auto base = m_engineAtStart.find(key);
        if (base != m_engineAtStart.end()) {
            if (sameValue(base->second, it.value)) {
                m_results.erase(key);
                continue;
            }
        } else if (hadBefore && sameValue(before, it.value)) {
            continue;
        } else if (hadBefore) {
            m_engineAtStart.set(key, before);
        }
        const auto file = m_fileResults.find(key);
        const bool same = file != m_fileResults.end() ? sameValue(file->second, it.value) : storedEquals(it.sheet, it.row, it.col, it.value);
        if (same) {
            m_results.erase(key);
        } else if (c->flags & SpillMember) {
            m_touched.insert(key);   // (a cell a formula that spills filled is written whole, as a value: the file may have no cell for it)
        } else {
            m_results.set(key, it.value);
        }
    }
}

bool EditSession::takeSnapshot(Snapshot *out, QString *why, bool pivotParts, const QString &savePath)
{
    endCondPreview();   // (a rule shown for a look at a choice of Quick Analysis is not part of what is saved)
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (!m_book || !m_book->book || !m_book->calc) return refuse(tr("There is no workbook to save."));
    if (m_slicing) return refuse(tr("A large change is still being made to the workbook. Save when that is done."));
    if (!m_book->problem.isEmpty() || !m_book->book->sharedStringsError().isEmpty() || !m_book->book->stylesError().isEmpty())
        return refuse(tr("Some of this workbook could not be read whole, so JeffCrunch does not save it."));
    // (a workbook read from the older binary form has no package yet: the first save makes one)
    if (!m_book->book->package().isLazy() && !m_book->book->isConverted()) return refuse(tr("This workbook was not opened from a file JeffCrunch can save over."));
    // (the snapshot is of one moment: the worker, which writes results, flags, and the cells of spills while it works, is held back until the whole of it is read)
    std::unique_ptr<WorkbookLoader::Hold> held;
    if (m_loader->canHold() && !m_loader->holdingHere()) held = m_loader->hold();
    const Calculation *calc = m_book->calc.get();
    Workbook &book = *m_book->book;
    *out = Snapshot();
    book.beginDxfSave();   // (the places in the file that an earlier try gave are given again)
    SaveChanges &changes = out->changes;
    const bool hasShared = !book.sharedStringsPart().isEmpty();
    const bool hasStyles = !book.stylesPart().isEmpty() || book.stylesMissing();
    bool resultMissing = false;
    // the cells marked as changed are named by the ids of their rows and columns; the file wants places, in order (a cell in a row or column that is deleted is not in the file as it is saved)
    struct Marked {
        quint64 place;   // sheet, row, column, as keyOf says it for places
        quint64 key;
    };
    std::vector<Marked> touchedInOrder;
    touchedInOrder.reserve(m_touched.size());
    m_touched.forEach([&](quint64 key) {
        int sheet;
        quint32 row, col;
        if (placeOfMark(key, &sheet, &row, &col)) touchedInOrder.push_back({keyOf(sheet, row, col), key});
    });
    bool bySaver = false;   // (the saver writes the formulas that the edits changed: see below)
    // The formulas are held in ids, and an edit of whole rows or columns writes none of them again: the text of a formula that read what moved is made when the file is written, from the file's own
    // text and the edits (the saver replays them on the order of the file's rows and columns: docs/jeffcrunch-rowids.md, round 7), so none is among the cells that changed, and a formula that
    // reads nothing that moved keeps its bytes (shared, its volatile mark, its result). (An Undo made after a save is of rows that were put in or taken out: it is a delete or an insert in the list, and
    // the window's lines it kills are those the replay deletes.) A map that cannot take an edit (it is full: the window makes its order again then) cannot be
    // replayed, and the formulas of the sheets whose rows or columns were edited, and of those that name them, are written whole, from the window.
    QStringList fileNames;
    for (const jp::office::sheet::SheetEntry &se : book.info().sheets) fileNames << (se.isNew ? QString() : se.fileName);
    jp::office::sheet::LineReplay replay(m_edits, fileNames);
    if (replay.ok()) {
        changes.rewriteFormulas = true;
        bySaver = replay.movesAnything();
    } else {
        QSet<int> moved;
        for (const StructEdit &ed : m_edits)
            if (ed.changesRows() || ed.changesColumns()) moved.insert(ed.sheet);
        QStringList movedNames;
        for (const int sheet : moved)
            if (sheet >= 0 && sheet < book.info().sheets.size()) movedNames << book.info().sheets[sheet].name;
        if (!moved.isEmpty()) {
            for (int sheet = 0; sheet < calc->sheetCount(); ++sheet) {
                if (!moved.contains(sheet) && !calc->formulasNameSheets(sheet, movedNames)) continue;
                calc->sheet(sheet).cells.forEach([&](quint32 row, quint32 col, const Cell &c) {
                    if (!c.hasFormula() || (c.flags & (ArrayMember | DataTable))) return;
                    const quint64 key = keyOf(sheet, c.rowId, c.colId);
                    if (!m_touched.count(key)) touchedInOrder.push_back({keyOf(sheet, row, col), key});
                });
            }
        }
    }
    // The file's own cell of a formula that spills keeps the range the file had for its block: a formula that was worked out with another block (it grew, shrank, or changed its shape) is written whole with the block it has now.
    {
        std::vector<Marked> anchors;
        std::set<quint64> have;
        for (const Marked &m : touchedInOrder) have.insert(m.key);
        // (a spill that was cut down leaves no member among the cells, and one that grew has its own cells written as values: the formulas that were worked out with another size are written whole)
        out->resizedSpills = calc->resizedSpills();
        for (const std::array<quint32, 4> &r : out->resizedSpills) {
            const int sheet = int(r[0]);
            if (sheet < 0 || sheet >= calc->sheetCount()) continue;
            const CellStore &cells = calc->sheet(sheet).cells;
            const quint32 row = cells.rowPlaceOf(r[1]), col = cells.colPlaceOf(r[2]);
            if (row == CellStore::kNoLine || col == CellStore::kNoLine) continue;
            const quint64 key = markOf(sheet, row, col);
            if (key == kNoKey || !have.insert(key).second) continue;
            anchors.push_back({keyOf(sheet, row, col), key});
        }
        touchedInOrder.insert(touchedInOrder.end(), anchors.begin(), anchors.end());
    }
    bool anyTouched = !touchedInOrder.empty();   // (the formulas written whole because what they read moved are changes, and those the saver gives another text are: see the end)
    std::sort(touchedInOrder.begin(), touchedInOrder.end(), [](const Marked &a, const Marked &b) { return a.place < b.place; });
    // (a sheet that was added is made whole from the model, and one that was deleted is not in the file: the marks of their cells are not what is put in)
    const WorkbookInfo &listed = book.info();
    auto written = [&](int sheet) { return sheet >= 0 && sheet < listed.sheets.size() && !listed.sheets[sheet].deleted && !listed.sheets[sheet].isNew; };
    auto addCell = [&](int sheet, quint32 row, quint32 col) {
        const quint64 key = markOf(sheet, row, col);
        const Calculation::CellContent c = contentHeld(sheet, row, col);
        SavedCell cell;
        cell.row = row;
        cell.col = quint16(col);
        if (c.exists) {
            cell.style = c.style;
            cell.isFormula = c.isFormula;
            cell.dynamic = c.isFormula && c.dynamic;
            if (c.spilled) {
                // (a cell a formula that spills filled: it holds the value that formula gave it, and no formula)
                Value v;
                if (key != kNoKey && m_values->find(sheet, quint32((key >> 16) & 0xFFFFFF), quint32(key & 0xFFFF), &v)) cell.value = savedValue(v, -1);
            } else if (c.isFormula) {
                cell.formula = c.formula;
                if (c.arrayRange.valid) cell.arrayRef = c.arrayRange.cellCount() > 1 ? rangeName(c.arrayRange) : cellName(c.arrayRange.row1, c.arrayRange.col1);
                Value v;
                // (a formula the engine keeps apart has the result it had, which the worker does not tell)
                bool known = (key != kNoKey && m_values->find(sheet, quint32((key >> 16) & 0xFFFFFF), quint32(key & 0xFFFF), &v)) || (c.hasStored && ((v = c.stored), true));
                // The one rule for a formula's result: the engine's, whenever it worked the cell out. A formula the engine left unworked for want of steps (it has the error) is written with its reference error
                // when it now reads a cell that was deleted, else with the result the file holds when the person changed nothing of it but its format. (What it reads may have changed: the file's result is then the old one.)
                if (calc->refusedAt(sheet, row, col)) {
                    const auto kept = key != kNoKey ? m_formatKept.find(key) : m_formatKept.end();
                    if (c.formula.contains(QLatin1String("#REF!"))) {
                        v = Value::error(jp::calc::ErrorKind::Ref);
                        known = true;
                    } else if (kept != m_formatKept.end()) {
                        v = kept->second;
                        known = true;
                    }
                }
                if (known) {
                    cell.value = savedValue(v, -1);
                    out->touchedFormulas.push_back(key);
                    out->touchedResults[key] = v;
                } else {
                    cell.hasResult = false;
                    resultMissing = true;
                }
            } else {
                cell.value = savedValue(c.value, hasShared ? c.sharedString : -1);
                if (c.value.isText() && key != kNoKey) {
                    const auto rich = m_rich.find(key);
                    if (rich != m_rich.end() && rich->second.text == c.value.text()) {
                        cell.value.sharedString = -1;   // (written in the cell, with its runs)
                        cell.value.richRuns = rich->second.runs;
                        cell.value.richFonts = rich->second.fonts;
                    }
                }
            }
        }
        changes.sheets[sheet].cells.push_back(cell);
    };
    for (const Marked &m : touchedInOrder) {
        const int sheet = int(m.place >> 40);
        if (!written(sheet)) continue;
        addCell(sheet, quint32((m.place >> 16) & 0xFFFFFF), quint32(m.place & 0xFFFF));
    }
    // the sheets a person added: every cell, and what the sheet has besides
    bool newSheets = false;
    if (m_sheetsListed) {
        changes.sheetsChanged = true;
        changes.sheetOps = m_sheetOps;
        for (int sheet = 0; sheet < listed.sheets.size(); ++sheet) {
            if (listed.sheets[sheet].deleted || !listed.sheets[sheet].isNew) continue;
            book.planSheetPart(sheet);
            newSheets = true;
            const Sheet &model = calc->sheet(sheet);
            changes.sheets[sheet];   // (made, though the sheet is empty)
            model.cells.forEach([&](quint32 cellRow, quint32 cellCol, const Cell &c) { addCell(sheet, cellRow, cellCol); });
            SheetChanges &sc = changes.sheets[sheet];
            sc.skeleton = newSheetSkeleton(model, [&book](qint32 place) { return book.dxfForFile(place); });   // (the looks of its rules have the places the file gives them)
            sc.isProtected = model.isProtected;
            if (const CopyPoint *copy = copyPointOf(sheet)) {
                // a copy: its file begins as the file of the sheet it was copied from (the first sheet of the chain of copies that has a part), moved by the edits to rows and columns made to
                // the cells it came from before the copy, each as an edit to the copy
                struct Span {
                    int sheet;
                    size_t from, to;
                };
                std::vector<Span> spans;
                int source = copy->source;
                size_t to = copy->edits;
                for (;;) {
                    const CopyPoint *earlier = copyPointOf(source);
                    spans.push_back({source, earlier ? earlier->edits : 0, to});
                    if (!earlier) break;
                    to = earlier->edits;
                    source = earlier->source;
                }
                if (source >= 0 && source < listed.sheets.size() && !listed.sheets[source].isNew && !listed.sheets[source].part.isEmpty()) {
                    sc.copyFromPart = listed.sheets[source].part;
                    for (auto span = spans.rbegin(); span != spans.rend(); ++span)
                        for (size_t i = span->from; i < span->to && i < m_edits.size(); ++i) {
                            StructEdit edit = m_edits[i];
                            if (edit.kind == StructEdit::Kind::Offset) continue;
                            bool touches = false;
                            if (edit.sheet == span->sheet) {
                                edit.sheet = sheet;
                                touches = true;
                            }
                            if (edit.kind == StructEdit::Kind::Move && edit.toSheet == span->sheet) {
                                edit.toSheet = sheet;
                                touches = true;
                            }
                            if (touches) sc.copyEdits.push_back(edit);
                        }
                }
            }
            sc.replaceColumns = true;
            for (const ColumnSpan &c : calc->columnRuns(sheet, 0, kMaxColumns - 1)) sc.columns.push_back(c);
            if (calc->mergeCountOf(sheet) == qint64(calc->mergesOf(sheet).size())) {
                sc.replaceMerges = true;
                for (const CellRange &m : calc->mergesOf(sheet)) sc.merges.push_back(m);
            }
            for (const RowSpec &spec : calc->rowSpecsIn(sheet, 0, kMaxRows - 1)) {
                RowProps p;
                p.row = spec.row;
                p.height = spec.height;
                p.hidden = spec.hidden;
                p.customHeight = spec.customHeight;
                p.styleKnown = true;
                p.customFormat = spec.customFormat;
                p.style = spec.style;
                p.outlineKnown = true;
                p.outline = spec.outline;
                p.collapsed = spec.collapsed;
                sc.rows.push_back(p);
            }
        }
        for (const int sheet : m_ignoredChanged) {
            // (a sheet made here has them put in as well: its skeleton has none)
            if (sheet < 0 || sheet >= listed.sheets.size() || listed.sheets[sheet].deleted) continue;
            SheetChanges &sc = changes.sheets[sheet];
            sc.replaceIgnoredErrors = true;
            sc.ignoredErrors = calc->sheet(sheet).ignoredErrors;
        }
        for (const int sheet : m_scenariosChanged) {
            // (a sheet made here has them put in as well: its skeleton has none)
            if (sheet < 0 || sheet >= listed.sheets.size() || listed.sheets[sheet].deleted) continue;
            SheetChanges &sc = changes.sheets[sheet];
            sc.replaceScenarios = true;
            sc.scenarios = calc->sheet(sheet).scenarios;
        }
        for (const int sheet : m_sparklinesChanged) {
            if (!written(sheet)) continue;
            SheetChanges &sc = changes.sheets[sheet];
            sc.replaceSparklines = true;
            sc.sparklines = calc->sheet(sheet).sparklineGroups;
        }
        for (const int sheet : m_tabColorsChanged) {
            if (!written(sheet)) continue;
            SheetChanges &sc = changes.sheets[sheet];
            sc.replaceTabColor = true;
            sc.tabColor = calc->sheet(sheet).tabColor;
        }
        // the sheet that is open has its tab selected, and a sheet that is hidden, or was the one that was open and is not now, does not (the workbook says which tab is open: where the
        // file said, or the first that is shown if that sheet is hidden or gone)
        {
            const int wasAt = listed.activeTab >= 0 && listed.activeTab < listed.fileOrder.size() ? listed.fileOrder[listed.activeTab] : -1;
            const int nowTab = book.activeTabNow();
            const int nowAt = nowTab >= 0 && nowTab < listed.order.size() ? listed.order[nowTab] : -1;
            for (int sheet = 0; sheet < listed.sheets.size(); ++sheet) {
                const SheetEntry &entry = listed.sheets[sheet];
                if (entry.deleted) continue;
                int want = -1;
                if (sheet == nowAt && nowAt != wasAt) want = 1;
                else if ((entry.state != SheetState::Visible && m_statesChanged.count(sheet)) || (sheet == wasAt && sheet != nowAt)) want = 0;
                if (want < 0 || (entry.isNew && want == 0)) continue;
                changes.sheets[sheet].tabSelected = want;
            }
        }
    }
    // the rules of validation of the sheets a step changed (an edit of rules, or an Undo of a delete that took cells out of the rules' ranges, after a save)
    for (const int sheet : m_validationsChanged) {
        if (!written(sheet)) continue;
        SheetChanges &sc = changes.sheets[sheet];
        sc.replaceValidations = true;
        sc.validations = calc->sheet(sheet).validations;
        sc.replaceValidationExtension = m_validationExtensionChanged.count(sheet) > 0;
        // (a rule that reads another sheet and sits in the file's main list is left out of the main list when it is made again, so the extension entry takes it: no rule is lost by a change to another)
        for (const jp::office::sheet::Validation &v : sc.validations)
            if (!v.inExtension && jp::office::sheet::validationNeedsExtension(v)) sc.replaceValidationExtension = true;
    }
    // the runs of columns of the sheets whose columns were sized or inserted or deleted, as the sheet has them now; and the sizes of the rows a step changed
    {
        std::set<int> sheets;
        for (const quint64 key : m_columnsResized) sheets.insert(int(key >> 40));
        for (const StructEdit &e : m_edits)
            if (e.kind == StructEdit::Kind::InsertColumns || e.kind == StructEdit::Kind::DeleteColumns) sheets.insert(e.sheet);
        for (const int sheet : sheets) {
            if (!written(sheet)) continue;
            SheetChanges &sc = changes.sheets[sheet];
            sc.replaceColumns = true;
            quint32 next = 0;   // (where the last run ended; a run that overlaps one before it keeps what that one left)
            for (jp::office::sheet::ColumnSpan c : calc->columnRuns(sheet, 0, kMaxColumns - 1)) {
                c.first = std::max(c.first, next);
                if (c.first > c.last) continue;
                next = c.last + 1;
                sc.columns.push_back(c);
            }
        }
    }
    for (const int sheet : m_formatsChanged) {
        if (!written(sheet)) continue;
        SheetChanges &sc = changes.sheets[sheet];
        sc.replaceFormat = true;
        sc.format = calc->sheetFormatOf(sheet);
        const auto onDisk = m_summaryOnDisk.find(sheet);
        sc.format.summaryEdited = onDisk != m_summaryOnDisk.end() && onDisk->second != std::make_tuple(sc.format.summaryBelow, sc.format.summaryRight, sc.format.applyStyles);
        // (how deep the outline of the rows and of the columns goes: the buttons in the margins show that many levels)
        sc.formatOutline = true;
        sc.format.outlineLevelRow = 0;
        sc.format.outlineLevelCol = 0;
        for (const RowSpec &spec : calc->rowSpecsIn(sheet, 0, kMaxRows - 1)) sc.format.outlineLevelRow = std::max(sc.format.outlineLevelRow, spec.outline);
        for (const ColumnSpan &c : calc->columnRuns(sheet, 0, kMaxColumns - 1)) sc.format.outlineLevelCol = std::max(sc.format.outlineLevelCol, c.outline);
    }
    for (const int sheet : m_mergesChanged) {
        if (!written(sheet)) continue;
        // (only when all the sheet's merged ranges are held: past the limit the file's are left as they are)
        if (calc->mergeCountOf(sheet) != qint64(calc->mergesOf(sheet).size())) continue;
        SheetChanges &sc = changes.sheets[sheet];
        sc.replaceMerges = true;
        for (const jp::office::sheet::CellRange &m : calc->mergesOf(sheet)) sc.merges.push_back(m);
    }
    for (const int sheet : m_filtersChanged) {
        // (a sheet made here has its filter put in as well: its skeleton has none)
        if (sheet < 0 || sheet >= listed.sheets.size() || listed.sheets[sheet].deleted) continue;
        SheetChanges &sc = changes.sheets[sheet];
        sc.replaceAutoFilter = true;
        sc.autoFilter = calc->autoFilterOf(sheet);
        // (a sheet's filter over cells of a table is never written: other programs do not open a file that has both)
        if (sc.autoFilter.ref.valid)
            for (const jp::office::sheet::Table &t : book.tables())
                if (t.sheet == sheet && t.row1 <= sc.autoFilter.ref.row2 && t.row2 >= sc.autoFilter.ref.row1 && t.col1 <= sc.autoFilter.ref.col2 && t.col2 >= sc.autoFilter.ref.col1) {
                    sc.autoFilter = jp::office::sheet::AutoFilter();
                    break;
                }
        sc.filterMode = sc.autoFilter.active() ? 1 : 0;
        // the colors a filter asks for are differential formats of the file: one the workbook has, or one added
        for (jp::office::sheet::FilterColumn &c : sc.autoFilter.columns)
            if (c.kind == jp::office::sheet::FilterColumn::Kind::Color) {
                const jp::office::sheet::ColorSpec color = colorOfCondition(c);
                if (c.dxf < 0 || !color.isSet() || c.color.isSet()) {
                    const qint32 dxf = color.isSet() ? book.dxfForColor(color, c.fontColor) : -1;
                    if (dxf >= 0) c.dxf = dxf;
                }
            }
    }
    // the rows a filter showed and hid: those in its range, as they are (the file's other rows in the range are shown)
    for (const auto &[sheet, range] : m_filterRows) {
        if (!written(sheet)) continue;
        SheetChanges &sc = changes.sheets[sheet];
        sc.showRows = true;
        sc.showFirst = range.first;
        sc.showLast = range.second;
        for (const RowSpec &spec : calc->rowSpecsIn(sheet, range.first, range.second)) {
            if (m_rowsResized.count(keyOf(sheet, calc->sheet(sheet).cells.rowIdAt(spec.row), 0))) continue;   // (the loop below writes it)
            RowProps p;
            p.row = spec.row;
            p.height = spec.height;
            p.hidden = spec.hidden;
            p.customHeight = spec.customHeight;
            p.styleKnown = true;
            p.customFormat = spec.customFormat;
            p.style = spec.style;
            p.outlineKnown = true;
            p.outline = spec.outline;
            p.collapsed = spec.collapsed;
            sc.rows.push_back(p);
        }
    }
    std::vector<std::pair<quint32, quint32>> rowsInOrder;   // (the rows marked as resized, by the places they are at now: sheet, row)
    for (const quint64 key : m_rowsResized) {
        const int sheet = int(key >> 40);
        if (!written(sheet)) continue;
        const quint32 row = calc->sheet(sheet).cells.rowPlaceOf(quint32((key >> 16) & 0xFFFFFF));
        if (row == CellStore::kNoLine) continue;
        rowsInOrder.push_back({quint32(sheet), row});
    }
    std::sort(rowsInOrder.begin(), rowsInOrder.end());
    for (const auto &at : rowsInOrder) {
        const int sheet = int(at.first);
        const quint32 row = at.second;
        const std::vector<jp::office::sheet::RowSpec> specs = calc->rowSpecsIn(sheet, row, row);
        RowProps p;
        p.row = row;
        p.styleKnown = true;
        if (specs.empty()) {
            // (a row that is back to the sheet's own height, shown: the file that has it taller, or hidden, from an earlier save is told so)
            p.height = calc->sheet(sheet).format.defaultRowHeight;
        } else {
            p.height = specs.front().height;
            p.hidden = specs.front().hidden;
            p.customHeight = specs.front().customHeight;
            p.customFormat = specs.front().customFormat;
            p.style = specs.front().style;
            p.outline = specs.front().outline;
            p.collapsed = specs.front().collapsed;
        }
        p.outlineKnown = true;
        changes.sheets[sheet].rows.push_back(p);
    }
    qint64 liveResults = 0;   // (the results of cells in rows or columns that are deleted are not the file's to keep)
    for (const auto &[key, v] : m_results) {
        if (m_touched.count(key)) continue;
        int sheet;
        quint32 row, col;
        if (!placeOfMark(key, &sheet, &row, &col)) continue;
        ++liveResults;
        if (!written(sheet)) continue;
        SavedResult r;
        r.row = row;
        r.col = quint16(col);
        r.value = savedValue(v, -1);
        changes.sheets[sheet].results.push_back(r);
        out->results[key] = v;
    }
    // (the results are kept in the order of the ids of cells: the file has them in order of place)
    for (auto &entry : changes.sheets)
        std::sort(entry.second.results.begin(), entry.second.results.end(), [](const SavedResult &a, const SavedResult &b) { return a.row != b.row ? a.row < b.row : a.col < b.col; });
    if (hasShared) {
        changes.newSharedStrings = book.addedSharedStrings();
        changes.sharedStringsBefore = book.sharedStringsInFile();
    }
    changes.replacedParts = book.changedTableParts();
    changes.externalTargets = externalSourceParts();
    changes.newExternalLinks = newExternalLinksForSave();
    changes.externalValues = externalCachedValues();
    // (a slicer's choice is its table's: when a click or an Undo left the table showing other items than the file's slicer part says, the part is written with the choice)
    for (auto &[part, bytes] : jp::office::sheet::slicerPartPatches(book)) changes.replacedParts[part] = std::move(bytes);
    // (the pivot parts are made by the thread that writes the file: a cache with many records takes long to write; an .xls copy does not take them, an .ods copy reads them back from the workbook it makes)
    if (pivotParts) {
        const QString fromFolder = !m_book->path.isEmpty() ? QFileInfo(m_book->path).absolutePath() : QString();
        const QString toFolder = !savePath.isEmpty() ? QFileInfo(savePath).absolutePath() : QString();
        for (auto &[part, make] : book.changedPivotPartProducers(fromFolder, toFolder)) changes.producedParts[part] = std::move(make);
        // (the selection a sheet's view keeps for a table that changed is left out of the sheets that have one)
        const jp::office::sheet::PivotBook &pb = book.pivots();
        for (int t = 0; t < pb.tableCount(); ++t) {
            if (pb.tableChanged(t)) changes.sheets[pb.sheetOfTable(t)].dropPivotSelection = true;
        }
        // the tables made here: their parts, made by the thread that writes the file
        QStringList sheetNames;
        for (const jp::office::sheet::SheetEntry &se : book.info().sheets) sheetNames << (se.deleted ? QString() : se.name);
        for (const jp::office::sheet::PivotBook::AddedParts &a : pb.addedParts(sheetNames, fromFolder, toFolder)) {
            SaveChanges::AddedPivot added;
            added.sheet = a.sheet;
            added.tablePart = a.tablePart;
            added.definitionPart = a.definitionPart;
            added.recordsPart = a.recordsPart;
            added.newCache = a.newCache;
            added.externalTarget = a.externalTarget;
            added.table = pb.tableProducer(a.table);
            if (a.newCache) {
                added.definition = pb.definitionProducer(a.cache, sheetNames);
                added.records = pb.recordsProducer(a.cache);
            }
            changes.addedPivots.push_back(std::move(added));
        }
    }
    for (const Workbook::TableAdd &a : book.addedTables()) changes.addedTables.push_back({a.sheet, a.part, a.xml});
    for (const Workbook::TableGone &g : book.removedTables()) changes.removedTables.push_back({g.sheet, g.part});
    changes.tableRewrites = m_tableRewrites;
    {
        QStringList names;
        for (const jp::office::sheet::SheetEntry &se : book.info().sheets) names << (se.deleted ? QString() : se.name);
        m_pages.addToSave(&changes, names, book.info().order);
    for (const int s : m_condTouched) {
        if (s < 0 || s >= int(names.size()) || names[s].isEmpty() || !m_book->calc) continue;
        if (book.info().sheets[s].isNew) {
            condForSave(s, nullptr, true);   // (a sheet made here is written from its rules whole: they are not put in again)
            continue;
        }
        condForSave(s, &changes.sheets[s]);
    }
        m_anchors.addToSave(&changes);
        // the protection of the sheets, and of the workbook, where it differs from the file's
        for (int sheet = 0; sheet < listed.sheets.size(); ++sheet) {
            if (listed.sheets[sheet].deleted || listed.sheets[sheet].kind != SheetKind::Worksheet || sheet >= calc->sheetCount()) continue;
            const jp::office::sheet::SheetProtection &now = calc->sheet(sheet).protection;
            const bool inFile = sheet < int(m_fileProtection.size()) && !listed.sheets[sheet].isNew;
            if (inFile ? now != m_fileProtection[size_t(sheet)] : (listed.sheets[sheet].isNew && now.enabled)) {
                SheetChanges &sc = changes.sheets[sheet];
                sc.setProtection = true;
                sc.protection = now;
            }
        }
        if (book.info().protection != m_fileBookProtection) {
            changes.setWorkbookProtection = true;
            changes.workbookProtection = book.info().protection;
        }
        if (book.info().proofingLanguage != m_fileProofingLanguage) {
            changes.setProofingLanguage = true;
            changes.proofingLanguage = book.info().proofingLanguage;
        }
        if (book.info().customViews != m_fileCustomViews) {
            changes.setCustomViews = true;
            changes.customViews = book.info().customViews;
            // (a view the file had that is gone: the entries of the sheets that name it go too)
            for (const jp::office::sheet::CustomView &was : m_fileCustomViews) {
                bool kept = false;
                for (const jp::office::sheet::CustomView &now : book.info().customViews) kept = kept || now.guid.compare(was.guid, Qt::CaseInsensitive) == 0;
                if (!kept && !was.guid.isEmpty()) changes.dropViewGuids << was.guid;
            }
        }
    }
    changes.edits = m_edits;
    changes.permutes = m_permutes;
    changes.renames = m_renames;
    changes.nameRenames = m_nameRenames;
    nameChangesForSave(&changes.nameChanges);
    if (m_updateLinks >= 0 && m_updateLinks != int(m_book->book->info().updateLinks)) changes.updateLinks = m_updateLinks;
    if (m_calcNow != m_calcFile) {
        changes.calcChanged = true;
        changes.calcMode = m_calcNow.mode;
        changes.calcOnSave = m_calcNow.calcOnSave;
        changes.precisionAsShown = m_calcNow.precisionAsShown;
        changes.iterate = m_calcNow.iterate;
        changes.iterateCount = m_calcNow.count;
        changes.iterateDelta = m_calcNow.delta;
    }
    out->strings = int(changes.newSharedStrings.size());
    // (the theme part, when its colors or fonts were changed here, whatever else the workbook has)
    {
        QString themeName;
        if (const QByteArray theme = book.themePartNow(&themeName); !theme.isEmpty()) changes.replacedParts[themeName] = theme;
    }
    if (hasStyles) {
        for (const Workbook::AddedNumberFormat &f : book.addedNumberFormats()) changes.newNumberFormats.append({f.id, f.code});
        for (const Workbook::AddedCellFormat &f : book.addedCellFormats()) changes.newCellFormats.append({f.base, f.format.numFmtId, true, f.format});
        changes.cellFormatsBefore = book.cellFormatsInFile();
        changes.newFonts = book.addedFonts();
        changes.renamedFonts = book.renamedFonts();
        changes.fontTextRenames = book.fontTextRenames();
        if (!changes.fontTextRenames.isEmpty() && m_book && m_book->calc)
            for (int i = 0; i < m_book->calc->sheetCount(); ++i)
                if (!m_book->calc->sheet(i).richFonts.isEmpty()) changes.richTextSheets.insert(i);
        changes.fontsBefore = book.fontsInFile();
        changes.newFills = book.addedFills();
        changes.fillsBefore = book.fillsInFile();
        changes.newBorders = book.addedBorders();
        changes.bordersBefore = book.bordersInFile();
        for (const Workbook::AddedStyle &s : book.addedStyles()) changes.newStyles.append({s.format, s.name});
        changes.styleXfsBefore = book.styleXfsInFile();
        changes.styleVisibility = book.styleVisibility();
        for (const Workbook::ChangedStyle &c : book.changedStyles()) changes.changedStyles.append({c.xfId, c.format});
        changes.defaultFont = book.changedDefaultFont();
        changes.defaultFormat = book.changedDefaultFormat();
        changes.defaultLookChanged = book.defaultLookChanged();
        changes.newTableStyles = book.addedTableStyles();
        // The looks made here are written where something uses them, at the places the file gives them, and not otherwise: the model keeps its own numbers (Undo holds them), and everything
        // that is written from the model is written with the file's places. What was written from the file's own bytes already has them.
        for (auto &[sheet, sc] : changes.sheets) {
            for (CondRule &r : sc.condNew) r.dxf = book.dxfForFile(r.dxf);
            if (sc.replaceAutoFilter) sc.autoFilter = book.fileFilter(sc.autoFilter);
        }
        for (jp::office::sheet::CustomTableStyle &style : changes.newTableStyles)
            for (jp::office::sheet::CustomTableStyle::Part &part : style.parts) part.dxf = book.dxfForFile(part.dxf);
        changes.newDxfs = book.dxfsToWrite();
        for (DifferentialFormat &d : changes.newDxfs) {
            if (d.baseEntry >= 0 && book.dxfIsInFile(d.baseEntry)) {
                const qint32 base = d.baseEntry;
                d.baseEntry = book.fileDxf(base);
                changes.dxfBases[d.baseEntry] = book.styles().dxfs[base];
            } else {
                d.baseEntry = -1;
            }
        }
    }
    out->numberFormats = int(changes.newNumberFormats.size());
    out->cellFormats = int(changes.newCellFormats.size());
    out->fonts = int(changes.newFonts.size());
    out->fills = int(changes.newFills.size());
    out->borders = int(changes.newBorders.size());
    out->styles = int(changes.newStyles.size());
    out->dxfs = int(changes.newDxfs.size());
    out->tableStyles = int(changes.newTableStyles.size());
    // The other program is asked to work every formula out again when this program could not: a formula it keeps apart that may read what changed, a result it did not get to, or a
    // formula it gave no result. So it is when results are worked out and still on their way to the session: what is saved then is what the formulas were worth before.
    const bool needsCalc = calc->isDirty() || calc->resultsInFlight() || resultMissing || calc->keptCount() > 0;
    if (!anyTouched && bySaver && needsCalc && liveResults == 0 && !newSheets) {
        // (a formula the saver gives another text is a change, as a formula written whole is: the formulas whose text is not the file's are those that read what moved. The text of the file is that of the ids
        // as they were numbered unless the file was saved with rows or columns edited since, and then a formula of the sheets that moved, or that name them, may be one)
        QSet<int> moved;
        QStringList movedNames;
        for (const StructEdit &ed : m_edits)
            if ((ed.changesRows() || ed.changesColumns()) && !moved.contains(ed.sheet)) {
                moved.insert(ed.sheet);
                if (ed.sheet >= 0 && ed.sheet < book.info().sheets.size()) movedNames << book.info().sheets[ed.sheet].name;
            }
        for (int sheet = 0; sheet < calc->sheetCount() && !anyTouched; ++sheet) {
            if (!moved.contains(sheet) && !calc->formulasNameSheets(sheet, movedNames)) continue;
            calc->sheet(sheet).cells.forEach([&](quint32, quint32, const Cell &c) {
                if (anyTouched || !c.hasFormula() || (c.flags & (ArrayMember | DataTable))) return;
                if (m_fileOrderLost || calc->formulaTextDiffersFromTheFile(sheet, c)) anyTouched = true;
            });
        }
    }
    changes.fullCalcOnLoad = (anyTouched || liveResults > 0 || newSheets) && needsCalc;
    changes.dropExternalLinks = m_dropExternalLinks;
    changes.dropCustomXml = m_dropCustomXml;
    return true;
}

void EditSession::saved(const Snapshot &snapshot, const Package &package)
{
    Workbook::SavedCounts counts;
    counts.strings = snapshot.strings;
    counts.numberFormats = snapshot.numberFormats;
    counts.cellFormats = snapshot.cellFormats;
    counts.fonts = snapshot.fonts;
    counts.fills = snapshot.fills;
    counts.borders = snapshot.borders;
    counts.styles = snapshot.styles;
    counts.dxfs = snapshot.dxfs;
    counts.tableStyles = snapshot.tableStyles;
    m_book->book->savedTo(package, counts);
    for (const auto &[key, v] : snapshot.results) m_fileResults.set(key, v);
    for (const auto &[key, v] : snapshot.touchedResults) m_fileResults.set(key, v);
    if (!snapshot.resizedSpills.empty() && m_book->calc) {
        // (the formulas of spills that the file now has the block of are not written whole again, unless they were resized since)
        std::unique_ptr<WorkbookLoader::Hold> held;
        if (m_loader->canHold() && !m_loader->holdingHere()) held = m_loader->hold();
        m_book->calc->forgetResizedSpills(snapshot.resizedSpills);
    }
    m_touched.clear();
    m_formatKept.clear();
    m_columnsResized.clear();
    m_rowsResized.clear();
    m_mergesChanged.clear();
    m_filtersChanged.clear();
    m_formatsChanged.clear();
    m_summaryOnDisk.clear();
    m_sheetsListed = false;
    m_statesChanged.clear();
    m_tabColorsChanged.clear();
    m_ignoredChanged.clear();
    m_scenariosChanged.clear();
    m_validationsChanged.clear();
    m_validationExtensionChanged.clear();
    m_sparklinesChanged.clear();
    m_sheetOps.clear();
    m_copies.clear();
    m_engineAtStart.clear();
    for (const StructEdit &ed : m_edits) m_fileOrderLost = m_fileOrderLost || ed.changesRows() || ed.changesColumns();
    m_edits.clear();
    m_permutes.clear();
    m_filterRows.clear();
    forgetNotes();
    m_renames.clear();
    m_tableRewrites.clear();
    m_nameRenames.clear();
    m_calcFile = m_calcNow;
    // (the links the file just written has no parts for: a formula that read one must not come back by Undo)
    // (what the save took out is what the snapshot said, not the flag now: an Undo of Break Link while the file was being written brought the formulas back to a file without the links)
    if (snapshot.changes.dropExternalLinks) forgetStepsDone();
    m_dropExternalLinks = false;
    m_externalUpdated.clear();
    m_linkOpenValues.clear();
    m_savedLinks.insert(m_newLinks.begin(), m_newLinks.end());
    m_newLinks.clear();
    m_dropCustomXml = false;
    m_nameTable.rebase([this](const NameEntry &e) {
        QString text;
        m_book->calc->nameText(e.scope, e.name, &text);
        return text;
    });
    ++m_saveGen;
    m_pages.saved();
    condSaved();
    m_condWhole.clear();
    m_anchors.saved();
    m_fileProtection.clear();
    for (int i = 0; i < m_book->calc->sheetCount(); ++i) m_fileProtection.push_back(m_book->calc->sheet(i).protection);
    m_fileBookProtection = m_book->book->info().protection;
    m_fileCustomViews = m_book->book->info().customViews;
    m_fileProofingLanguage = m_book->book->info().proofingLanguage;
    for (const auto &[sheet, rel] : snapshot.headerDrawings) m_pages.setHeaderDrawing(sheet, rel);
    for (const auto &[sheet, rel] : snapshot.backgroundRels) m_pages.setBackgroundRel(sheet, rel);
    forgetDeletesInFile();
    // what differs from the file is what differs from the file just written
    for (auto it = m_results.begin(); it != m_results.end();) {
        const auto file = m_fileResults.find(it->first);
        if (file != m_fileResults.end() && sameValue(file->second, it->second)) it = m_results.erase(it);
        else ++it;
    }
    m_undo.setClean();
}

} // namespace jp::crunch
