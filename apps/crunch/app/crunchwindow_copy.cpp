// Saving a copy of the workbook as an .xls (the older binary form) or an .ods (OpenDocument) file. The copy is made from the same snapshot a save takes: the workbook is written as the
// .xlsx a save would write, on a thread of its own, that is read back as a workbook, and the copy is written from that (see sheet/oldsave.h). Before anything is put on disk the person is told
// what the file cannot hold or what was cut to fit, and may give it up or save an .xlsx instead. The workbook in the window is not changed, and is not marked saved: the copy is another file,
// as a .csv is, and the file the workbook was read from is never written.

#include "app/crunchwindow.h"

#include "app/compatdialog.h"
#include "core/workthread.h"
#include "app/lossywarning.h"
#include "app/oldformat.h"
#include "app/otherformats.h"
#include "app/telemetry.h"
#include "core/appinfo.h"
#include "core/syslocale.h"
#include "sheet/cellref.h"
#include "sheetedit/loader.h"
#include "core/sheetobjects.h"
#include "io/crypto.h"
#include "odt/odttemplate.h"
#include "office/odfcrypt.h"
#include "calc/functions.h"
#include "sheet/oldsave.h"
#include "sheet/tables.h"
#include "sheet/xlsxsave.h"

#include <algorithm>
#include <memory>

#include <QAction>
#include <QFileInfo>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QThread>

namespace jp {

namespace {

// What an old binary workbook holds that the copy does not have, told as everything a copy leaves out is: its embedded objects always (they are only named, never kept), and its macros when the copy
// has no place for them (an .ods copy) or the project is not one that is kept.
void addOldKeptLosses(const office::sheet::Workbook &book, office::sheet::CopyReport *report, bool xls)
{
    const auto kept = book.oldKept();
    const bool project = kept && kept->hasProject();
    if (!xls && project) report->notKept << QCoreApplication::translate("Sheet", "macros");
    if (!project && book.skippedFeatures().contains(office::sheet::macrosNotKeptText())) report->notKept << office::sheet::macrosNotKeptText();
    // (the objects of an old workbook that are carried are in the sheets of the copy's workbook, and an .xls copy names them as it names any other: only those that are not carried are told here)
    if (book.hasOldObjects() && !report->notKept.contains(QCoreApplication::translate("Sheet", "embedded objects"))) report->notKept << QCoreApplication::translate("Sheet", "embedded objects");
    // (a pivot table of an old workbook is not read, and the copy is made from what was read: the view and its cache are in neither the .xls nor the .ods copy, only the cells it showed)
    const QString pivotsText = QCoreApplication::translate("Sheet", "pivot tables");
    if (book.isBinary() && book.skippedFeatures().contains(pivotsText) && !report->notKept.contains(pivotsText)) report->notKept << pivotsText;
    // (the tables of an .ods file that were not held have no definition in a copy either: their cells are in it)
    if (const QString pivots = book.pivotsNotHeldNote(); !pivots.isEmpty()) report->notKept << pivots;
}

// The functions the workbook's formulas call that the copy's format cannot say (office::sheet::copyCannotSayFunction: the format's own writer is the judge, one test per format). Every place a
// workbook holds a formula is read: the cells, the defined names, the rules of conditional formats and of validation, the columns of tables, and the series of charts. The work is as long as
// the formulas are (a formula text a workbook shares among cells is read once), and the answer is as small as the list of functions however many formulas there are. A name inside a text in
// quotes or a sheet's name is not a call.
using NewerFunctions = QSet<QString>;

// The cells of one sheet whose formula calls a newer function: how many, and the first few by row and then column. The names are in NewerFunctions; the cells are counted from the walk of the
// sheet's cells that is made only for a sheet that has a formula text with such a call (one pass over the cells, with a set lookup for each formula cell), once for the check, on the checking thread.
struct NewerOnSheet {
    QString sheet;
    qint64 count = 0;
    std::vector<std::pair<quint32, quint32>> first;   // (row, column), at most kNewerFirstCells, smallest first
};
constexpr int kNewerFirstCells = 3;   // the cell addresses a line gives
constexpr int kNewerSheetsNamed = 3;  // the sheets a check gives a line of (a workbook rarely has a newer function on more); the others get one sentence
struct NewerFound {
    NewerFunctions names;
    std::vector<NewerOnSheet> sheets;
};

constexpr qint64 kMaxChartPartBytes = 64 * 1024 * 1024;   // a chart part that is larger is not read (real ones are a few kilobytes; a part this large is not a chart)

// Whether the formula calls a function the copy cannot say (each such name is added to `found`).
bool addCalledFunctions(NewerFunctions *found, const QString &formula, office::sheet::CopyKind kind)
{
    if (!formula.contains(QLatin1Char('('))) return false;
    bool any = false;
    for (const QString &name : office::sheet::calledFunctionNames(formula))
        if (found->contains(name) || office::sheet::copyCannotSayFunction(kind, name)) {
            found->insert(name);
            any = true;
        }
    return any;
}

NewerFound newerFunctionsIn(office::sheet::Workbook &book, office::sheet::CopyKind kind, const std::function<bool()> &stopped)
{
    NewerFound result;
    NewerFunctions &found = result.names;
    for (const office::sheet::DefinedName &name : book.info().definedNames) addCalledFunctions(&found, name.ref, kind);
    for (const office::sheet::Table &table : book.tables())
        for (const office::sheet::TableColumnInfo &column : table.info) {
            addCalledFunctions(&found, column.calcFormula, kind);
            addCalledFunctions(&found, column.totalsFormula, kind);
        }
    for (int i = 0; i < book.info().sheets.size() && !stopped(); ++i) {
        if (book.info().sheets[i].deleted) continue;
        office::sheet::Sheet sheet;
        if (!book.readSheet(i, &sheet)) continue;
        QSet<qint32> newerTexts;   // the places in the sheet's formula texts of those that call a newer function
        for (qint32 t = 0; t < sheet.formulaTexts.size(); ++t)
            if (addCalledFunctions(&found, sheet.formulaTexts[t], kind)) newerTexts.insert(t);
        if (!newerTexts.isEmpty()) {
            NewerOnSheet on;
            on.sheet = book.info().sheets[i].name;
            sheet.cells.forEach([&](quint32 row, quint32 col, const office::sheet::Cell &c) {
                if (!c.hasFormula() || c.formula < 0 || c.formula >= sheet.formulas.size() || !newerTexts.contains(sheet.formulas[c.formula].text) || stopped()) return;
                ++on.count;
                const std::pair<quint32, quint32> at{row, col};
                if (on.first.size() == size_t(kNewerFirstCells) && !(at < on.first.back())) return;
                on.first.insert(std::upper_bound(on.first.begin(), on.first.end(), at), at);
                if (on.first.size() > size_t(kNewerFirstCells)) on.first.pop_back();
            });
            if (on.count > 0) result.sheets.push_back(std::move(on));
        }
        for (const office::sheet::CondRule &rule : std::as_const(sheet.conditionalFormats)) {
            addCalledFunctions(&found, rule.formula1, kind);
            addCalledFunctions(&found, rule.formula2, kind);
        }
        for (const office::sheet::Validation &rule : std::as_const(sheet.validations)) {
            addCalledFunctions(&found, rule.formula1, kind);
            addCalledFunctions(&found, rule.formula2, kind);
        }
    }
    static const QRegularExpression series(QStringLiteral("<(?:\\w+:)?f>([^<]*)</(?:\\w+:)?f>"));
    const office::Package &package = book.package();
    for (const QString &part : package.partNames()) {
        if (stopped()) break;
        if (!part.contains(QLatin1String("/charts/chart"), Qt::CaseInsensitive) || package.partSize(part) > kMaxChartPartBytes) continue;
        const QString xml = QString::fromUtf8(package.part(part));
        for (auto it = series.globalMatch(xml); it.hasNext();) {
            QString text = it.next().captured(1);
            text.replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&apos;"), QLatin1String("'")).replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&amp;"), QLatin1String("&"));
            addCalledFunctions(&found, text, kind);
        }
    }
    return result;
}

// One line for each of the first sheets that has cells calling a newer function, and one sentence for the others.
QStringList newerCellLines(const NewerFound &found)
{
    QStringList lines;
    for (size_t i = 0; i < found.sheets.size() && i < size_t(kNewerSheetsNamed); ++i) {
        const NewerOnSheet &on = found.sheets[i];
        QStringList at;
        for (const auto &cell : on.first) at << office::sheet::cellName(cell.first, cell.second);
        lines << QCoreApplication::translate("jp::CrunchWindow", "Cells with a newer function on %1: %2 in all, the first at %3.").arg(on.sheet, jp::systemLocale().toString(on.count), at.join(QStringLiteral(", ")));
    }
    if (found.sheets.size() > size_t(kNewerSheetsNamed)) lines << QCoreApplication::translate("jp::CrunchWindow", "Cells on other sheets call newer functions too.");
    return lines;
}

QString newerFunctionsLine(const NewerFunctions &found)
{
    constexpr int kNamed = 8;   // the most names the line gives (the list above holds about 200 and a workbook rarely calls five)
    QStringList names = found.values();
    names.sort();
    const bool more = names.size() > kNamed;
    if (more) names = names.mid(0, kNamed);
    QString list = names.join(QStringLiteral(", "));
    if (more) list = QCoreApplication::translate("jp::CrunchWindow", "%1, and others").arg(list);
    return QCoreApplication::translate("jp::CrunchWindow", "Newer functions: %1. A program older than a function can't work it out, so it shows an error or the value the file keeps.").arg(list);
}

} // namespace

bool CrunchWindow::exportCopy(const QString &path)
{
    if (!m_session || !m_loaded || !m_loaded->book || m_saving) return false;
    if (!commitEdit()) return false;
    if (m_loading || !m_haveCalc) {
        m_closeAfterSave = false;
        notice(tr("Save"), tr("The workbook is still being read. Save it when the status bar says Ready."));
        return false;
    }
    // the file the workbook was read from, and the file it was last saved to, are not written by a copy
    if (isTheOriginal(path) || crunch::sameFile(path, m_path)) {
        m_closeAfterSave = false;
        notice(tr("Save"), crunch::originalNotWrittenNotice(QFileInfo(isTheOriginal(path) ? m_originalPath : m_path).fileName()));
        return false;
    }
    // the copy has what the formulas are worth: a calculation that is going is waited for
    if (m_calculating) {
        m_saveAfterCalculation = path;
        setStatus(tr("Saving when the calculation is done…"));
        return true;
    }
    syncPanes();
    auto snapshot = std::make_shared<crunch::EditSession::Snapshot>();
    QString why;
    if (!m_session->takeSnapshot(snapshot.get(), &why, crunch::copyKindOf(path) != QLatin1String("xls"), path)) {
        m_closeAfterSave = false;
        notice(tr("Save"), why);
        return false;
    }
    if (m_objects) m_objects->addToSave(&snapshot->changes);
    const bool xls = crunch::copyKindOf(path) == QLatin1String("xls"), ots = crunch::copyKindOf(path) == QLatin1String("ots");
    // (an .ods or .ots copy keeps the embedded objects of other kinds the file held; an .xls has no place for them)
    snapshot->changes.keepOdfObjects = !xls;
    snapshot->changes.keepOldStorages = xls;   // (the macro project of an old workbook goes into an .xls copy as it was)
    snapshot->changes.keepOdfNotes = true;   // (what an .xlsx cannot hold of a note goes through it: the .ods copy has the date and the box as the file had them, and the .xls copy says which dates it loses)
    m_saving = true;
    m_session->setBusy(true);
    updateEditActions();
    setStatus(tr("Saving %1…").arg(QFileInfo(path).fileName()));
    const std::shared_ptr<office::sheet::Workbook> book = m_loaded->book;
    const QPointer<CrunchWindow> self(this);
    // (an .xls, .ods, or .ots copy of a workbook that has a password is protected with it, enciphered on the thread that makes the copy; the copy of the password goes with the thread and is wiped)
    const auto secret = std::make_shared<QString>(hasUserPassword() ? m_filePassword : QString());
    QThread *thread = QThread::create([self, book, snapshot, path, xls, ots, secret] {
        QByteArray xlsx, copy;
        QString message;
        office::sheet::SaveReport report;
        office::sheet::CopyReport copyReport;
        NewerFunctions newer;
        bool ok = office::sheet::saveXlsx(*book, snapshot->changes, &xlsx, &message, &report);
        if (ok) {
            // (what is written is the workbook as a save would write it, read back: the edits are in it, and the writers read one kind of model)
            office::Package package;
            office::sheet::Workbook made;
            // (the project is read from the part only when the workbook is one the older form's own storages were kept from: a file that has such a part is not a place a project comes from)
            if (book->isBinary() && book->oldKept()) made.readOldStorages();
            ok = package.readLazy(xlsx, &message) && made.open(package, &message);
            made.setDefaultLookChanged(snapshot->changes.defaultLookChanged);
            // (the history of an .ods or an old .xls is written in a copy of the same kind while it still fits the sheets; any other copy says it does not have it)
            const QStringList historyLost = ok ? office::sheet::carryHistoryToCopy(*book, snapshot->changes, &made, xls, !secret->isEmpty()) : QStringList();
            if (ok) ok = xls ? office::sheet::saveXls(made, &copy, &copyReport, &message, nullptr, *secret) : office::sheet::saveOds(made, &copy, &copyReport, &message);
            if (ok) addOldKeptLosses(*book, &copyReport, xls);
            if (ok) copyReport.notKept << historyLost;
            if (ok && ots) copy = office::odt::odfAsTemplate(copy);
            if (ok && !xls && !secret->isEmpty()) {
                copy = office::encryptOdf(copy, *secret, office::kMaxOpenFileBytes);
                if (copy.isEmpty()) {
                    ok = false;
                    message = QCoreApplication::translate("jp::CrunchWindow", "The workbook could not be protected with the password.");
                }
            }
        }
        jp::crypto::wipe(*secret);
        QMetaObject::invokeMethod(qApp, [self, ok, message, path, copy, copyReport] {
            if (self) self->onCopyMade(ok, message, path, copy, copyReport.notKept, copyReport.trimmed);
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    m_saveThread = thread;
    thread->start();
    return true;
}

// What an .xls or an .ods copy would leave out of the workbook: the copy is made in memory as a save would make it (nothing is written), on another thread; `done` is called with the list.
void CrunchWindow::findCopyLosses(bool xls, const CompatDone &done)
{
    if (const QString why = cannotCheckNow(); !why.isEmpty()) {
        done(CompatAnswer::failed(why));
        return;
    }
    if (!commitEdit()) {
        done(CompatAnswer::failed(tr("The cell being edited could not be accepted, so the workbook could not be checked. Finish or cancel the edit, and try again.")));
        return;
    }
    syncPanes();
    auto snapshot = std::make_shared<crunch::EditSession::Snapshot>();
    QString why;
    if (!m_session->takeSnapshot(snapshot.get(), &why, !xls)) {   // (the pivot tables go into the copy an .ods holds them in; an .xls has no place for them)
        done(CompatAnswer::failed(why));
        return;
    }
    if (m_objects) m_objects->addToSave(&snapshot->changes);
    snapshot->changes.keepOdfObjects = !xls;
    snapshot->changes.keepOldStorages = xls;   // (the macro project of an old workbook goes into an .xls copy as it was)
    snapshot->changes.keepOdfNotes = true;
    setStatus(xls ? tr("Checking what an .xls file can hold…") : tr("Checking what an .ods file can hold…"));
    const std::shared_ptr<office::sheet::Workbook> book = m_loaded->book;
    const QPointer<CrunchWindow> self(this);
    // One check at a time, on the snapshot the save route takes: a new pick stops the one that is running (it looks at the flag as it goes) and waits for it, and the window's end does the same.
    if (m_compatCancel) m_compatCancel->store(true);
    m_compatWorker.reset();
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    m_compatCancel = cancel;
    ++m_compatStarted;
    const bool naturalSortUsed = !m_naturalKept.empty();
    const bool passwordSet = hasUserPassword();
    auto work = [self, book, snapshot, xls, done, cancel, naturalSortUsed, passwordSet] {
        const std::function<bool()> stopped = [cancel] { return cancel->load(); };
        struct Alive {
            Alive() { ++compatAliveForTest(); }
            ~Alive() { --compatAliveForTest(); }
        } alive;
        if (compatWorkerHookForTest()) compatWorkerHookForTest()(*cancel);
        QByteArray xlsx, copy;
        QString message;
        office::sheet::SaveReport report;
        office::sheet::CopyReport copyReport;
        NewerFound newer;
        bool ok = office::sheet::saveXlsx(*book, snapshot->changes, &xlsx, &message, &report, cancel.get());
        if (ok) {
            office::Package package;
            office::sheet::Workbook made;
            // (the project is read from the part only when the workbook is one the older form's own storages were kept from: a file that has such a part is not a place a project comes from)
            if (book->isBinary() && book->oldKept()) made.readOldStorages();
            ok = package.readLazy(xlsx, &message) && made.open(package, &message);
            made.setDefaultLookChanged(snapshot->changes.defaultLookChanged);
            const QStringList historyLost = ok ? office::sheet::carryHistoryToCopy(*book, snapshot->changes, &made, xls, passwordSet) : QStringList();
            if (ok) ok = xls ? office::sheet::saveXls(made, &copy, &copyReport, &message, stopped) : office::sheet::saveOds(made, &copy, &copyReport, &message, stopped);
            if (ok) addOldKeptLosses(*book, &copyReport, xls);
            if (ok) copyReport.notKept << historyLost;
            if (ok) newer = newerFunctionsIn(made, xls ? office::sheet::CopyKind::Xls : office::sheet::CopyKind::Ods, stopped);
        }
        QMetaObject::invokeMethod(qApp, [self, ok, message, copyReport, newer, done, cancel, naturalSortUsed] {
            if (!self || cancel->load()) return;   // (a check that was stopped has no answer to give)
            self->setStatus(tr("Ready"));
            if (!ok) return done(CompatAnswer::failed(message));
            QStringList lost = copyReport.notKept;
            if (!newer.names.isEmpty()) {
                // (a LET is said here with the rest, once: the writer's own line for it goes)
                if (newer.names.contains(QStringLiteral("LET"))) lost.removeAll(office::sheet::letLossText());
                lost << newerFunctionsLine(newer.names);
                lost << newerCellLines(newer);
            }
            if (naturalSortUsed) lost << tr("The sort choice \"Numbers in text count by value\": the cells stay in the order they were sorted into, but the file does not remember the choice, so the next Sort starts without it.");
            for (const QString &what : std::as_const(copyReport.trimmed)) lost << tr("Cut or changed to fit: %1").arg(what);
            CompatAnswer answer(lost);
            answer.more = copyReport.notKeptMore + copyReport.trimmedMore;
            done(answer);
        }, Qt::QueuedConnection);
    };
    m_compatWorker = std::shared_ptr<void>(new jp::WorkThread(work), [](void *p) { delete static_cast<jp::WorkThread *>(p); });
}

std::atomic<int> &compatAliveForTest()
{
    static std::atomic<int> alive{0};
    return alive;
}

std::function<void(const std::atomic<bool> &)> &compatWorkerHookForTest()
{
    static std::function<void(const std::atomic<bool> &)> hook;
    return hook;
}

// Why the workbook can't be checked just now, or empty when it can.
QString CrunchWindow::cannotCheckNow() const
{
    if (!m_session || !m_loaded || !m_loaded->book) return tr("There is no workbook to check.");
    if (m_saving) return tr("The workbook is being saved or copied right now. Check it when that is done.");
    if (m_loading || !m_haveCalc) return tr("The workbook is still being read. Check it when the status bar says Ready.");
    return QString();
}

// The kinds Check Compatibility offers: .xls and .ods (a copy made in memory), and .csv (the sheet in view).
jp::CompatHost CrunchWindow::compatHost()
{
    CompatHost host;
    host.markedFinal = [this] { return markedAsFinal(); };
    host.alwaysReadOnly = [this] { return alwaysOpensReadOnly(); };
    const QString what = tr("workbook");
    const QPointer<CrunchWindow> self(this);
    host.formats.push_back({tr("Older spreadsheet (.xls)"), QStringLiteral(".xls"), QStringLiteral(".xlsx"), what, [self](const CompatDone &done) {
        if (self) self->findCopyLosses(true, done);
    }});
    host.formats.push_back({tr("OpenDocument spreadsheet (.ods)"), QStringLiteral(".ods"), QStringLiteral(".xlsx"), what, [self](const CompatDone &done) {
        if (self) self->findCopyLosses(false, done);
    }});
    host.formats.push_back({tr("Text with commas (.csv)"), QStringLiteral(".csv"), QStringLiteral(".xlsx"), what, [self](const CompatDone &done) {
        if (!self) return;
        if (const QString why = self->cannotCheckNow(); !why.isEmpty()) return done(CompatAnswer::failed(why));
        done(self->csvFound());
    }});
    return host;
}

void CrunchWindow::checkCompatibility(int format)
{
    std::function<void(const QString &, const QString &, bool)> say;
    if (m_notifier) say = [this](const QString &title, const QString &text, bool warn) { notice(title, text, warn); };
    showCompatibility(this, compatHost(), format, say);
}

void CrunchWindow::onCopyMade(bool ok, const QString &message, const QString &path, const QByteArray &bytes, const QStringList &notKept, const QStringList &trimmed)
{
    m_saving = false;
    if (m_session) m_session->setBusy(false);
    updateEditActions();
    auto fail = [&](const QString &text) {
        m_closeAfterSave = false;
        notice(tr("Save"), tr("%1 couldn't save \"%2\".\n%3\nThe file that was there is as it was.").arg(appInfo().name, QFileInfo(path).fileName(), text));
        setStatus(tr("Ready"));
        Q_EMIT copyExported(path, false);
    };
    if (!ok) {
        fail(message);
        return;
    }
    // what the file cannot hold: the person may go on, save an .xlsx instead, or give it up
    const QString warning = crunch::copyWarning(crunch::copyKindOf(path), notKept, trimmed);
    if (!warning.isEmpty()) {
        // (the warning every app gives, libs/shell/app/lossywarning.h; a test stands in for the older question below, as before)
        LossAnswer answer = LossAnswer::Continue;
        if (m_lossAsker) {
            answer = askBeforeLosing(tr("Save"), warning, tr("Save Copy"), tr("Save as .xlsx…"));
        } else {
            QStringList lost = notKept;
            for (const QString &what : trimmed) lost << tr("Cut or changed to fit: %1").arg(what);
            const LossyChoice choice = askLossy(this, {path, tr("workbook"), QStringLiteral(".") + crunch::copyKindOf(path), QStringLiteral(".xlsx"), lost});
            answer = choice == LossyChoice::SaveAnyway ? LossAnswer::Continue : choice == LossyChoice::SaveOwnFormat ? LossAnswer::SaveXlsx : LossAnswer::Cancel;
        }
        if (answer != LossAnswer::Continue) {
            if (answer == LossAnswer::SaveXlsx) {
                const bool closing = m_closeAfterSave;
                setStatus(tr("Not saved as .%1.").arg(crunch::copyKindOf(path)));
                saveAs(lossyOwnFormatPath(path, QStringLiteral(".xlsx")));   // (beside the file, as the other apps do)
                m_closeAfterSave = closing && (m_saving || !m_saveAfterCalculation.isNull());
            } else {
                m_closeAfterSave = false;
                setStatus(tr("Ready"));
            }
            Q_EMIT copyExported(path, false);
            return;
        }
    }
    QString why;
    if (!office::sheet::writeFileAtomically(path, bytes, &why)) {
        fail(why);
        return;
    }
    telemetry::count(QStringLiteral("file.save.") + crunch::copyKindOf(path));
    setStatus(tr("Saved a copy as %1").arg(QFileInfo(path).fileName()));
    Q_EMIT copyExported(path, true);
    // (the window was being closed: a copy written from that question was the answer to it, and the window closes)
    if (m_closeAfterSave) {
        m_closeAfterSave = false;
        m_closing = true;
        close();
        m_closing = false;
    }
}

} // namespace jp
