// The Data tab's tools that change cells: Remove Duplicates and Text to Columns, and the button that opens a text file (the same as Open Text File on the File tab).
#include "app/crunchwindow.h"
#include "core/approvedfile.h"
#include <algorithm>

#include "app/datatoolsdialogs.h"
#include "app/dataformdialog.h"
#include "app/editlinksdialog.h"
#include "app/linkprogress.h"
#include "app/plaintext.h"
#include "app/removeduplicatesdialog.h"
#include "app/trust.h"
#include "sheet/cellref.h"
#include "sheet/datasource.h"
#include "sheet/externalbooks.h"

#include <QAction>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>

namespace jp {

using jp::office::sheet::CellRange;

void CrunchWindow::createDataToolsActions()
{
    mk("data.editLinks", tr("Edit Links…"), "link", QKeySequence(), [this] { editLinksCommand(); }, false, false);
    m_opsActions << QStringLiteral("data.editLinks");
    mk("data.fromText", tr("From Text/CSV"), "file-text", QKeySequence(), [this] { act("file.openText")->trigger(); });
    mk("data.importText", tr("Import Text Into Sheet…"), "file-text", QKeySequence(), [this] { importTextIntoSheet(); });
    m_opsActions << QStringLiteral("data.importText");
    createGetDataActions();
    mk("data.removeDuplicates", tr("Remove Duplicates"), "list-x", QKeySequence(), [this] { removeDuplicatesDialog(); });
    mk("data.textToColumns", tr("Text to Columns"), "table-columns-split", QKeySequence(), [this] { textToColumnsDialog(); });
    mk("data.form", tr("Form…"), "clipboard-list", QKeySequence(), [this] { dataFormCommand(); });
    for (const char *id : {"data.removeDuplicates", "data.textToColumns", "data.form"}) m_opsActions << QString::fromLatin1(id);
    updateEditActions();
}

// Data > Form: the list round the cell with the cursor (the table it is in, or the block of cells), one record at a time. Each record changed, added, or deleted is one step of Undo.
void CrunchWindow::dataFormCommand()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed() || !m_session || !m_loaded) return;
    const grid::Selection &sel = m_view->selection();
    const QString sheetName = m_loaded->book->info().sheets.value(m_sheet).name;
    DataFormDialog dialog(m_session.get(), m_sheet, quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol)), sheetName.isEmpty() ? tr("Form") : sheetName, this);
    if (!dialog.ready()) {
        notice(tr("Form"), dialog.problem());
        return;
    }
    qint64 before = m_loader.changesMade();
    connect(&dialog, &DataFormDialog::recordsChanged, this, [this, &before] {
        if (m_loader.changesMade() != before) m_calculating = true;
        before = m_loader.changesMade();
        setWindowModified(true);
    });
    if (m_dataFormAsker) m_dataFormAsker(&dialog);
    else dialog.exec();
}

// Data > Edit Links: the workbooks this one reads.
void CrunchWindow::editLinksCommand()
{
    if (!m_session || !m_loaded || !commitEdit()) return;
    EditLinksDialog dialog(m_session.get(), m_path.isEmpty() ? QString() : QFileInfo(m_path).absolutePath(), this);
    connect(&dialog, &EditLinksDialog::openRequested, this, [this](const QString &path) { openLinkSource(path); });
    connect(&dialog, &EditLinksDialog::linksBroken, this, [this] {
        m_protectionChanged = true; invalidateRecovery();
        setWindowModified(true);
        updateEditActions();
    });
    dialog.exec();
}

// What the person has chosen for the links of a file as it opens (the file's own word is a question). Options > Security decides for a file whose Startup prompt the person has not set here: "Never" leaves
// the stored values (as a file that says "never" does), and "Update them" updates without asking (a file that says "never" is still left, and a source on another computer is never read).
crunch::EditSession::UpdateLinks CrunchWindow::linksOpeningMode() const
{
    crunch::EditSession::UpdateLinks mode = m_session->openingChoice();
    if (!m_session->updateLinksChosen() && mode != crunch::EditSession::UpdateLinks::Never) {
        const jp::trust::Choice trusted = jp::trust::linkedFiles();
        if (trusted == jp::trust::Choice::Never) mode = crunch::EditSession::UpdateLinks::Never;
        else if (trusted == jp::trust::Choice::Yes) mode = crunch::EditSession::UpdateLinks::Always;
    }
    return mode;
}

// Whether the files that pivot tables are made from may be read as the workbook opens. "Never" says no, and nothing is shown. Otherwise a file is read without a question only when this person's choice is
// "Update them" AND this workbook has been approved for that very file before; every other file is asked about, with its full path, in the box that Refresh uses. A yes is kept for this window and in
// Options > Security's remembered approvals; "no" for any of them reads none.
bool CrunchWindow::pivotFilesOnOpenAllowed(int)
{
    if (linksOpeningMode() == crunch::EditSession::UpdateLinks::Never) return false;
    QStringList names, paths;
    for (const auto &f : m_session->pivotExternalFiles({}, true)) {
        if (approvedFile(f.second) || paths.contains(f.second)) continue;
        names << f.first;
        paths << f.second;
    }
    return approveFiles(this, tr("Pivot Tables"), {}, false, names, paths);
}

// When a workbook that reads others has been opened and worked out: the choice the file has (Startup prompt in Edit Links) decides, and "never" leaves the stored values. The files on this computer that its
// links name are read only once this person has seen each full path and said yes, unless "Update them" is chosen and this workbook was approved for that very file before. A link to another computer is never read here.
void CrunchWindow::linksOnOpen()
{
    if (!m_session || !m_loaded || isReadOnly()) return;
    // (a link to a web address is never fetched, whatever is chosen: the person is told once, in the status bar)
    const std::vector<crunch::EditSession::ExternalSource> all = m_session->externalLinkSources(false);
    if (std::any_of(all.begin(), all.end(), [](const crunch::EditSession::ExternalSource &s) { return s.web; })) setStatus(EditLinksDialog::webLinksNote());
    // (a copy a crash left is unsaved work, not a file the person chose to open: its links ask about nothing and read nothing, whatever "update" says; Edit Links is the person's own way to update)
    if (m_linksFromRecovery) {
        if (!all.empty()) setStatus(tr("This is a recovered copy, so its links to other workbooks are not updated. Use Edit Links to update them."));
        return;
    }
    // (no file is touched before the person says yes: the box is made from the link parts of the workbook alone, since asking whether a file is there would reach a computer on a network)
    if (linksOpeningMode() == crunch::EditSession::UpdateLinks::Never) return;
    const std::vector<crunch::EditSession::ExternalSource> sources = m_session->externalLinkSources(false);
    jp::office::sheet::ExternalBooks *links = m_session->externals();
    if (sources.empty() || !links) return;
    std::vector<std::pair<int, QString>> local;   // (each link, and the place the person is shown for it)
    QStringList names, paths;
    for (const crunch::EditSession::ExternalSource &s : sources) {
        if (!s.local || s.network) continue;   // (one on another computer is left until it is asked for in Edit Links)
        const QString path = links->localPath(s.index);
        if (path.isEmpty()) continue;
        const QString key = jp::office::sheet::dataReadablePath(path);
        if (key.isEmpty()) continue;
        local.emplace_back(s.index, key);
        if (approvedFile(key) || paths.contains(key)) continue;
        names << tr("Link %1").arg(s.index);
        paths << key;
    }
    if (local.empty()) return;
    if (!approveFiles(this, tr("Links"), {}, false, names, paths)) {
        setStatus(tr("Links not updated."));
        return;
    }
    // the files on this computer are read on a thread of its own, behind a window with Cancel
    // (each is read from the very place that was shown: a file that is another by now is refused, and nothing of it is read)
    QString refusal;
    const auto hold = m_getDataHold;
    if (!runLinkReads(this, links, tr("Reading the workbooks the links point to..."), [&] {
            if (hold) {
                const std::atomic<bool> notCancelled{false};
                hold(notCancelled);
            }
            for (const auto &[index, key] : local) {
                QString why;
                if (!links->probeApproved(index, key, &why) && why == jp::approvedFileChangedMessage()) refusal = why;
            }
        })) {
        setStatus(tr("Links not updated."));
        return;
    }
    int updated = 0;
    const crunch::EditSession::Outcome o = m_session->updateAllExternalLinks(&updated);
    updateEditActions();
    setStatus(!refusal.isEmpty() ? refusal : o.ok ? tr("Links updated: %1 cells.").arg(updated) : o.problem.section(QLatin1Char('\n'), 0, 0));
}

QString CrunchWindow::closedBookForTyped(const QString &typedName, QString *why)
{
    // (a typed name can be as long as a person or a file makes it: the words show its start and its end, and never the whole of it)
    constexpr int kShownName = 60;   // (a file name is 255 at most; this is what fits a line of the message)
    QString shown = typedName.trimmed();
    for (QChar &c : shown)
        if (c.category() == QChar::Other_Control || c.category() == QChar::Other_Format || c.isSpace()) c = QLatin1Char(' ');
    if (shown.size() > kShownName) shown = shown.left(kShownName / 2 - 2) + QStringLiteral("...") + shown.right(kShownName / 2 - 1);
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return QString();
    };
    // (the kind of name is told from its text alone, before any file is looked at: a web address is never fetched, and a name on another computer, a device name, or a long-path prefix is never looked up or read)
    const QString baseDir = m_path.isEmpty() ? QString() : QFileInfo(m_path).absolutePath();
    const jp::office::sheet::TypedBookName name = jp::office::sheet::classifyTypedBookName(typedName, baseDir);
    using Kind = jp::office::sheet::TypedBookName::Kind;
    if (name.kind == Kind::Web) return refuse(tr("\"%1\" is a web address. Workbooks on the web are never read. Nothing was entered.").arg(shown));
    if (name.kind == Kind::OtherComputer) return refuse(tr("\"%1\" is on another computer, so a formula does not read it. Nothing was entered.").arg(shown));
    if (name.kind == Kind::NotRead) return refuse(tr("\"%1\" is a name this program does not read. Nothing was entered.").arg(shown));
    if (name.kind == Kind::Nothing) return refuse(tr("\"%1\" is not a file on this computer, so it is not read. Nothing was entered.").arg(shown));
    if (baseDir.isEmpty() && QDir::isRelativePath(name.path)) return refuse(tr("Save this workbook first, so that \"%1\" can be looked for beside it. Nothing was entered.").arg(shown));
    jp::office::sheet::ExternalBooks *links = m_session ? m_session->externals() : nullptr;
    if (!links) return refuse(tr("Nothing was entered."));
    // (the one look at the file before the person has said yes: to show them where it is)
    const QString key = links->lookUpFile(name.path);
    if (key.isEmpty()) return refuse(tr("\"%1\" can't be found, so it can't be read. Open it, or check its name and folder. Nothing was entered.").arg(shown));
    // (the person sees the whole path and says yes; a yes for this file was kept for this workbook, and is asked again for another file or place)
    if (!approvedFile(key) && !approveFiles(this, tr("Link to Another Workbook"), {}, false, {tr("Your formula")}, {key})) return refuse(tr("\"%1\" was not read, because you did not allow it. Nothing was entered.").arg(shown));
    bool ok = false;
    QString error;
    if (!runLinkReads(this, links, tr("Reading \"%1\"...").arg(shown), [&] { ok = links->prefetch(key, &error); })) return refuse(tr("Stopped. Nothing was entered."));
    if (!ok) return refuse(tr("\"%1\" could not be read (%2). Nothing was entered.").arg(shown, error));
    return key;
}

void CrunchWindow::removeDuplicatesDialog()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed() || !m_session) return;
    CellRange range = selectedRange();
    // one cell: the block of data around it
    if (range.row1 == range.row2 && range.col1 == range.col2) {
        bool truncated = false;
        const CellRange region = crunch::currentRegion(*m_session, m_sheet, range.row1, range.col1, &truncated);
        if (truncated || region.cellCount() <= 1) {
            notice(tr("Remove Duplicates"), tr("Select the cells to look in, or a cell in a block of data."));
            return;
        }
        range = region;
    }
    const bool looksLikeHeader = m_session->looksLikeHeader(m_sheet, range);
    QStringList headerNames, plainNames;
    for (quint32 col = range.col1; col <= range.col2; ++col) {
        const jp::calc::Value top = m_session->valueAt(m_sheet, range.row1, col);
        plainNames << tr("Column %1").arg(jp::office::sheet::columnName(col));
        headerNames << (top.isText() && !top.text().isEmpty() ? top.text() : plainNames.last());
    }
    QList<int> chosen;
    bool header = looksLikeHeader;
    if (m_removeDuplicatesAsker) {
        if (!m_removeDuplicatesAsker(looksLikeHeader ? headerNames : plainNames, &chosen)) return;
    } else {
        RemoveDuplicatesDialog dialog(headerNames, plainNames, looksLikeHeader, this);
        if (dialog.exec() != QDialog::Accepted) return;
        chosen = dialog.chosen();
        header = dialog.hasHeader();
    }
    if (chosen.isEmpty()) {
        notice(tr("Remove Duplicates"), tr("Check at least one column to compare."));
        return;
    }
    int removed = 0;
    const qint64 before = m_loader.changesMade();
    const crunch::EditSession::Outcome o = m_session->removeDuplicates(m_sheet, range, header, chosen, &removed);
    if (!o.ok) {
        notice(tr("Remove Duplicates"), o.problem);
        return;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
    const qint64 remaining = qint64(range.row2 - range.row1 + 1) - (header ? 1 : 0) - removed;
    notice(tr("Remove Duplicates"), removed == 0 ? tr("No row repeats an earlier one.") : tr("Repeated rows removed: %1. Unique rows left: %2.").arg(removed).arg(remaining), false);
}

bool CrunchWindow::removeDuplicatesIn(const std::vector<int> &columns, bool hasHeader)
{
    if (!m_session || !editingAllowed()) return false;
    const qint64 before = m_loader.changesMade();
    QList<int> chosen;
    for (const int c : columns) chosen << c;
    const crunch::EditSession::Outcome o = m_session->removeDuplicates(m_sheet, selectedRange(), hasHeader, chosen);
    if (!o.ok) return false;
    if (m_loader.changesMade() != before) m_calculating = true;
    return true;
}

void CrunchWindow::textToColumnsDialog()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed() || !m_session) return;
    const CellRange range = selectedRange();
    if (range.col1 != range.col2) {
        notice(tr("Text to Columns"), tr("Select the cells of one column to split."));
        return;
    }
    QStringList lines;
    for (quint32 row = range.row1; row <= range.row2 && lines.size() < 6; ++row) {
        const jp::calc::Value v = m_session->valueAt(m_sheet, row, range.col1);
        lines << (v.isText() ? v.text() : m_session->editText(m_sheet, row, range.col1));
    }
    TextToColumnsDialog dialog(lines, jp::office::sheet::cellName(range.row1, range.col1), this);
    if (dialog.exec() != QDialog::Accepted) return;
    textToColumnsIn(dialog.spec(), dialog.destination());
}

bool CrunchWindow::textToColumnsIn(const crunch::EditSession::SplitSpec &spec, const QString &destination)
{
    if (!m_session || !editingAllowed()) return false;
    const CellRange range = selectedRange();
    quint32 row = range.row1, col = range.col1;
    if (!destination.isEmpty() && !jp::office::sheet::parseCellRef(destination, &row, &col)) {
        notice(tr("Text to Columns"), tr("That is not a cell. Write the first cell for the pieces, such as B2."));
        return false;
    }
    const qint64 before = m_loader.changesMade();
    const crunch::EditSession::Outcome o = m_session->textToColumns(m_sheet, range, spec, row, col);
    if (!o.ok) {
        notice(tr("Text to Columns"), o.problem);
        return false;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
    return true;
}

} // namespace jp
