// Data > Get Data > From File, and Data > Refresh and Refresh All for the tables it makes: the choice is made in a window with a preview, the file is read on a thread of its own behind a box with Cancel,
// and the rows are put on the sheet as a table in one step of Undo. A refused or cancelled load changes nothing.
#include "app/crunchwindow.h"

#include "app/connectionspane.h"
#include "app/getdata.h"
#include "app/stepseditor.h"
#include "sheet/cellref.h"
#include "sheet/datasource.h"

#include "app/plaintext.h"
#include "app/trust.h"
#include "core/appinfo.h"
#include "core/sheetobjects.h"

#include <QAction>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QUndoStack>

#include <atomic>
#include <memory>

namespace jp {

using jp::office::sheet::CellRange;
using jp::office::sheet::DataConnection;

static QString getDataTrustKey(const QString &path)
{
    return jp::office::sheet::dataReadablePath(path);
}

bool CrunchWindow::getDataTrusted(const QString &path)
{
    return approvedFile(getDataTrustKey(path));
}

// Whether the file at `key` (a place as it will be opened) may be read without a question: this window has had a yes for it (or made it), or this person's own choice is "Update them" and the pair
// (this workbook, this file) was said yes to before (Options > Security keeps those). A workbook that was never saved has no path, so no pair: its yes lives in this window only.
bool CrunchWindow::approvedFile(const QString &key)
{
    if (key.isEmpty()) return false;
    if (m_getDataTrusted.contains(key)) return true;
    if (m_path.isEmpty() || jp::trust::linkedFiles() != jp::trust::Choice::Yes) return false;
    if (!jp::trust::readApproved(jp::office::sheet::dataReadablePath(m_path), key)) return false;
    m_getDataTrusted.insert(key);
    return true;
}

// A query or pivot table that came out of an opened workbook names a file of its own choosing: nothing is read until this person has seen the whole path and said yes. The yes is kept for this window only.
// `paths` are the places as they will be opened (links and ".." worked out); the box shows those, with anything that could fake the text shown as visible codes.
bool CrunchWindow::askToReadFiles(QWidget *parent, const QString &title, const QStringList &names, const QStringList &paths)
{
    const int shown = int(std::min<qsizetype>(paths.size(), 20));
    QString list;
    for (int i = 0; i < shown; ++i) list += (paths.size() == 1 ? QString() : getDataVisibleText(names[i]) + QStringLiteral(": ")) + getDataVisibleText(paths[i]) + QLatin1Char('\n');
    if (paths.size() > shown) list += tr("and %1 more").arg(paths.size() - shown) + QLatin1Char('\n');
    QString text;
    if (paths.size() == 1) text = tr("%1 in this workbook asks to read this file from this computer:").arg(getDataVisibleText(names.first()));
    else text = tr("Queries, pivot tables, and links in this workbook ask to read these files from this computer:");
    text += QStringLiteral("\n\n") + list + QStringLiteral("\n") + tr("Read the file only if you trust where this workbook came from. Anything in it will be put in this workbook.");
    if (paths.size() > 1) text += QLatin1Char(' ') + tr("Read the Files reads every file named here, including any that are only counted.");
    if (m_getDataTrustAsker) return m_getDataTrustAsker(paths, text);
    jp::MessageBox box(QMessageBox::Warning, appInfo().name, title, QMessageBox::NoButton, parent);
    box.setObjectName(QStringLiteral("trustBox"));
    box.setText(text);
    box.setTextFormat(Qt::PlainText);
    QPushButton *no = box.addButton(tr("Don't Read"), QMessageBox::RejectRole);
    QPushButton *yes = box.addButton(paths.size() == 1 ? tr("Read the File") : tr("Read the Files"), QMessageBox::AcceptRole);
    box.setDefaultButton(no);
    box.setEscapeButton(no);
    box.exec();
    return box.clickedButton() == yes;
}

// The pivot tables' own refresh may read a file only if it is one this window has approved: the gate holds while the returned guard lives, then the session is as it was.
std::shared_ptr<void> CrunchWindow::armPivotFileGate()
{
    if (!m_session) return nullptr;
    QPointer<CrunchWindow> self(this);
    m_session->setPivotFileGate([self](const QString &path) { return self && self->m_getDataTrusted.contains(path); });
    return std::shared_ptr<void>(nullptr, [self](void *) {
        if (self && self->m_session) self->m_session->setPivotFileGate(nullptr);
    });
}

// Before a Refresh: the files of other workbooks that the pivot tables `pivots` (every one when empty) would read, asked about together with the files of queries (`names`, `paths`) in ONE box.
// False when the person said not to read.
bool CrunchWindow::approveFiles(QWidget *parent, const QString &title, const std::vector<int> &pivots, bool withPivots, QStringList names, QStringList paths)
{
    if (withPivots && m_session)
        for (const auto &f : m_session->pivotExternalFiles(pivots)) {
            if (approvedFile(f.second) || paths.contains(f.second)) continue;
            names << f.first;
            paths << f.second;
        }
    if (paths.isEmpty()) return true;
    if (!askToReadFiles(parent, title, names, paths)) return false;
    const QString book = m_path.isEmpty() ? QString() : jp::office::sheet::dataReadablePath(m_path);
    for (const QString &p : paths) {
        if (p.isEmpty()) continue;
        m_getDataTrusted.insert(p);
        if (!book.isEmpty()) jp::trust::rememberRead(book, p);
    }
    return true;
}

void CrunchWindow::createGetDataActions()
{
    mk("data.fromFile", tr("From File…"), "database", QKeySequence(), [this] { getDataCommand(); });
    mk("data.refresh", tr("Refresh"), "refresh-cw", QKeySequence(), [this] { refreshDataCommand(false); });
    mk("data.refreshAll", tr("Refresh All"), "refresh-ccw", QKeySequence(), [this] { refreshDataCommand(true); });
    mk("data.connections", tr("Queries & Connections…"), "list", QKeySequence(), [this] { connectionsCommand(); }, false, false);
    mk("data.editQuery", tr("Edit Query…"), "list", QKeySequence(), [this] { editQueryCommand(selectedTable(), this); });
    for (const char *id : {"data.fromFile", "data.refresh", "data.refreshAll", "data.connections", "data.editQuery"}) m_opsActions << QString::fromLatin1(id);
}

void CrunchWindow::getDataCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed() || !m_session || !m_loaded) return;
    const grid::Selection &sel = m_view->selection();
    GetDataRequest req;
    req.place = jp::office::sheet::cellName(quint32(std::max<qint64>(0, sel.activeRow)), quint32(std::max<qint64>(0, sel.activeCol)));
    if (m_getDataAsker) {
        if (!m_getDataAsker(&req)) return;
    } else {
        QPointer<GetDataDialog> dialog = new GetDataDialog(req.place, this);
        const bool accepted = dialog->exec() == QDialog::Accepted;
        if (accepted && dialog) req = dialog->request();
        delete dialog;
        if (!accepted) return;
    }
    loadGetData(req);
}

bool CrunchWindow::loadGetData(const GetDataRequest &req)
{
    const QString title = tr("Get Data");
    quint32 row = 0, col = 0;
    if (!jp::office::sheet::parseCellRef(req.place.trimmed().remove(QLatin1Char('$')), &row, &col)) {
        notice(title, tr("That is not a cell. Write it as B2."));
        return false;
    }
    if (req.conn.kind.isEmpty()) {
        notice(title, tr("That file is not JSON, XML, or a workbook."));
        return false;
    }
    GetDataFetch result;
    std::atomic<bool> cancel{false};
    QPointer<CrunchWindow> self(this);
    const auto hold = m_getDataHold;   // (the thread uses a copy: it must not reach into a window that may be closed meanwhile)
    const bool finished = runGetDataWork(this, tr("Reading the file…"), &cancel, [&] {
        if (hold) hold(cancel);
        result = fetchGetData(req.conn, 0, [&cancel] { return cancel.load(); });
    });
    if (!self) return false;
    if (!finished) {
        setStatus(tr("The read was stopped. Nothing was changed."));
        return false;
    }
    if (!result.ok) {
        notice(title, result.why + QLatin1Char(' ') + tr("Nothing was changed."));
        return false;
    }
    // (the file may have taken a while: the workbook is looked at again)
    if (!m_session || !editingAllowed()) return false;
    bool replace = false;
    CellRange where;
    where.valid = true;
    where.row1 = row;
    where.col1 = col;
    where.row2 = row + quint32(result.rows.rows.size());
    where.col2 = col + quint32(std::max<qsizetype>(1, result.rows.header.size())) - 1;
    if (where.row2 < row || where.col2 < col) return false;
    if (m_session->cellsHoldData(m_sheet, where)) {
        const int cells = int(std::min<qint64>(qint64(where.row2 - where.row1 + 1) * (where.col2 - where.col1 + 1), 2000000000));
        const bool yes = m_getDataReplaceAsker ? m_getDataReplaceAsker(cells)
                                               : plainQuestion(this, title, tr("The table would go over cells that hold something (%1 cells in all). Replace them?").arg(cells), QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes;
        if (!yes) return false;
        replace = true;
    }
    DataConnection conn = req.conn;
    conn.columns = m_session->dataTableNames(result.rows.header);
    conn.ranAt = QDateTime::currentSecsSinceEpoch();
    conn.rowCount = result.rows.rows.size();
    const auto outcome = m_session->placeDataTable(m_sheet, row, col, result.rows, result.kinds, conn.text(), replace, nullptr);
    if (!outcome.ok) {
        notice(title, outcome.problem + QLatin1Char(' ') + tr("Nothing was changed."));
        return false;
    }
    if (const QString made = getDataTrustKey(req.conn.path); !made.isEmpty()) m_getDataTrusted.insert(made);   // (made here: the person chose this file)
    if (!result.rows.notes.isEmpty()) setStatus(result.rows.notes.join(QLatin1Char(' ')));
    return true;
}

// Refresh: the table at the cursor, read again from its file. Refresh All: every table that came from a file, then the pivot tables. Refresh is one step of Undo; so are all the tables of one Refresh All.
void CrunchWindow::refreshDataCommand(bool all)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed() || !m_session || !m_loaded) return;
    const QString title = all ? tr("Refresh All") : tr("Refresh");
    QVector<int> tables;
    const auto &book = m_session->workbook()->tables();
    if (all) {
        for (int i = 0; i < book.size(); ++i)
            if (!book[i].dataSource.isEmpty()) tables << i;
    } else {
        const int t = selectedTable();
        if (t < 0 || book[t].dataSource.isEmpty()) {
            notice(title, tr("Click a cell in a table that was made by Get Data first."), false);
            return;
        }
        tables << t;
    }
    refreshQueries(tables, all, nullptr);
}

// Data > Queries & Connections: the list of queries, with Refresh for each and for all.
void CrunchWindow::connectionsCommand()
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!m_session || !m_loaded) return;
    ConnectionsPane pane(m_session.get(), editingAllowed(), this);
    connect(&pane, &ConnectionsPane::refreshRequested, this, [this, &pane](const QVector<int> &tables, bool all) {
        refreshQueries(tables, all, &pane);
        pane.reload();
    });
    connect(&pane, &ConnectionsPane::editRequested, this, [this, &pane](int table) {
        editQueryCommand(table, &pane);
        pane.reload();
    });
    connect(m_session->undoStack(), &QUndoStack::indexChanged, &pane, [&pane] { pane.reload(); });
    if (m_connectionsAsker) m_connectionsAsker(&pane);
    else pane.exec();
}

// Edit Query: the steps of a query in a window with the first rows of its file after each step. The file is read once, for the window's life, and only after the same ask as Refresh (approveFiles, and the
// same gate before the read); Close & Load reads it again through the new steps, and puts the table in as one step of Undo; Cancel, a failing step, or a refusal leaves the workbook as it was.
void CrunchWindow::editQueryCommand(int t, QWidget *parent)
{
    if (m_edit.active && !commitEdit(CellEditor::Way::Stay)) return;
    if (!editingAllowed() || !m_session || !m_loaded) return;
    const QString title = tr("Edit Query");
    const auto &book = m_session->workbook()->tables();
    if (t < 0 || t >= book.size() || book[t].dataSource.isEmpty()) {
        notice(title, tr("Click a cell in a table that was made by Get Data first."), false);
        return;
    }
    const jp::office::sheet::Table table = book[t];
    DataConnection conn;
    if (!DataConnection::parse(table.dataSource, &conn) || !conn.stepsProblem.isEmpty()) {
        notice(title, tr("%1: this query can't be read here, so its steps can't be edited.").arg(table.name));
        return;
    }
    QWidget *over = parent ? parent : this;
    QPointer<CrunchWindow> self(this);
    enum class Read { Done, Stopped, NotApproved };
    // Every read of the file in this window comes through here: the place is worked out again from the path just now (a link may have been put there since), that place is asked about when it is not approved, and
    // that very place is read.
    auto read = [&](const DataConnection &what, int rows, GetDataFetch *result) {
        const QString file = getDataTrustKey(conn.path);
        if (file.isEmpty()) {
            result->ok = false;
            result->why = tr("%1 has no file to read.").arg(table.name);
            return Read::Done;
        }
        if (!approvedFile(file) && (!approveFiles(over, title, {}, false, {table.name}, {file}) || !self)) return Read::NotApproved;
        if (!self || !m_getDataTrusted.contains(file)) return Read::NotApproved;
        DataConnection toRead = what;
        toRead.path = file;
        std::atomic<bool> cancel{false};
        const auto hold = m_getDataHold;
        const bool finished = runGetDataWork(over, tr("Reading %1…").arg(QFileInfo(conn.path).fileName()), &cancel, [&] {
            if (hold) hold(cancel);
            *result = fetchGetData(toRead, rows, [&cancel] { return cancel.load(); }, true);   // (opened once, and read only if it is still the place that was asked about)
        });
        return finished ? Read::Done : Read::Stopped;
    };
    DataConnection raw = conn;
    raw.steps.clear();
    GetDataFetch first;
    const Read read1 = read(raw, StepsEditor::kPreviewRows + 1, &first);
    if (!self) return;
    if (read1 != Read::Done) {
        setStatus(read1 == Read::NotApproved ? tr("Nothing was read.") : tr("The read was stopped. Nothing was changed."));
        return;
    }
    if (!first.ok) {
        notice(title, first.why + QLatin1Char(' ') + tr("Nothing was changed."));
        return;
    }
    const bool more = first.rows.rows.size() > StepsEditor::kPreviewRows;
    if (more) first.rows.rows.resize(StepsEditor::kPreviewRows);
    QPointer<StepsEditor> editor = new StepsEditor(conn, first.rows, more, over);
    const bool accepted = m_stepsEditorAsker ? m_stepsEditorAsker(editor) : editor->exec() == QDialog::Accepted;
    const bool changed = accepted && editor && editor->changed();
    const QVector<jp::office::sheet::DataStep> steps = editor ? editor->steps() : QVector<jp::office::sheet::DataStep>();
    delete editor.data();
    if (!self || !changed) return;
    if (!m_session || !editingAllowed() || t >= m_session->workbook()->tables().size() || m_session->workbook()->tables()[t].dataSource != table.dataSource) {
        notice(title, tr("The workbook changed while the steps were being edited. Nothing was changed."));
        return;
    }
    DataConnection edited = conn;
    edited.steps = steps;
    edited.stepsText.clear();
    GetDataFetch result;
    const Read read2 = read(edited, 0, &result);
    if (!self) return;
    if (read2 != Read::Done) {
        setStatus(read2 == Read::NotApproved ? tr("Nothing was read. Nothing was changed.") : tr("The read was stopped. Nothing was changed."));
        return;
    }
    if (!result.ok) {
        notice(title, result.why + QLatin1Char(' ') + tr("Nothing was changed."));
        return;
    }
    // (what reads the columns that change by their place: the session looks at names, formats, formulas, and the rest of the workbook; the charts, form controls, and linked shapes are looked at here)
    if (m_objects) {
        const auto used = m_session->usesOfChangedColumns(t, result.rows, result.kinds);
        QStringList others;
        for (int sheet = 0; sheet < m_session->workbook()->info().sheets.size() && !used.ranges.isEmpty(); ++sheet) {
            for (const auto &object : m_objects->describe(sheet)) {
                if (object.kind == jp::office::sheet::ObjectKind::Chart) {
                    bool reads = false;
                    for (const auto &block : m_objects->chartReads(sheet, object.id))
                        for (const auto &r : used.ranges)
                            if (block.sheet == used.sheet && !(block.range.row2 < r.row1 || block.range.row1 > r.row2 || block.range.col2 < r.col1 || block.range.col1 > r.col2)) reads = true;
                    if (reads) others << tr("the chart \"%1\"").arg(getDataVisibleText(object.name));
                } else {
                    const QString link = m_objects->textLinkOf(sheet, object.id);
                    if (!link.isEmpty() && m_session->readsChangedColumns(link, sheet, used)) others << tr("the shape \"%1\"").arg(getDataVisibleText(object.name));
                }
            }
            crunch::SheetControls *controls = m_objects->controls();
            controls->layerObjects(sheet);   // (the sheet's controls are listed)
            for (int id = crunch::kControlIdBase; controls->owns(sheet, id); ++id) {
                bool found = false;
                const jp::office::sheet::FormControl control = controls->controlOf(sheet, id, &found);
                if (found && !controls->isGone(sheet, id) && (m_session->readsChangedColumns(control.link, sheet, used) || m_session->readsChangedColumns(control.range, sheet, used)))
                    others << tr("the form control \"%1\"").arg(getDataVisibleText(control.name));
            }
        }
        if (!others.isEmpty()) {
            notice(title, tr("These read columns of this table by their place, and would read other data after the change: %1. Change them first, and try again.").arg((others + used.uses).join(QStringLiteral(", "))) + QLatin1Char(' ') + tr("Nothing was changed."));
            return;
        }
    }
    DataConnection ran = edited;
    ran.ranAt = QDateTime::currentSecsSinceEpoch();
    ran.rowCount = result.rows.rows.size();
    ran.columns = m_session->dataTableNames(result.rows.header);
    const auto outcome = m_session->reshapeDataTable(t, result.rows, result.kinds, conn.columns, ran.text());
    if (!outcome.ok) {
        notice(title, outcome.problem + QLatin1Char(' ') + tr("Nothing was changed."));
        return;
    }
    m_session->finishFills();
    setStatus(tr("The query was changed and its rows were read again.") + (result.rows.notes.isEmpty() ? QString() : QLatin1Char(' ') + result.rows.notes.join(QLatin1Char(' '))));
}

// Reads the tables again (each through the steps of its query, on a thread of its own), and puts the rows in, with the time and the row count in the table's source text, in the same step of Undo. A table
// whose file can't be read, or whose step fails, is said and left as it was.
void CrunchWindow::refreshQueries(const QVector<int> &wanted, bool all, QWidget *progressParent)
{
    if (!editingAllowed() || !m_session || !m_loaded) return;
    QVector<int> tables = wanted;
    const QString title = all ? tr("Refresh All") : tr("Refresh");
    const auto &book = m_session->workbook()->tables();
    {
        QStringList names, paths;
        QVector<int> unasked;
        for (int t : tables) {
            const auto &table = book[t];
            DataConnection conn;
            if (!DataConnection::parse(table.dataSource, &conn) || conn.path.isEmpty() || getDataTrusted(conn.path)) continue;
            const QString key = getDataTrustKey(conn.path);
            if (key.isEmpty()) continue;   // (no file to ask about: it is left alone below, with the others that were not approved)
            unasked << t;
            if (paths.contains(key)) continue;
            names << table.name;
            paths << key;
        }
        if (!approveFiles(progressParent ? progressParent : this, title, {}, all, names, paths)) {
            for (int t : unasked) tables.removeAll(t);
            if (tables.isEmpty() && !all) {
                setStatus(tr("Nothing was read."));
                return;
            }
        }
    }
    QStringList problems;
    int done = 0;
    bool grouped = false;
    QStringList notes;
    QPointer<CrunchWindow> self(this);
    for (int t : tables) {
        if (!self || !m_session || t >= m_session->workbook()->tables().size()) break;
        const jp::office::sheet::Table table = m_session->workbook()->tables()[t];
        DataConnection conn;
        if (!DataConnection::parse(table.dataSource, &conn)) {
            problems << tr("%1: the link to the file can't be read, so nothing was changed.").arg(table.name);
            continue;
        }
        // (asked about again here, for the very place about to be opened, and that place is what is read)
        const QString file = getDataTrustKey(conn.path);
        if (!m_getDataTrusted.contains(file)) {
            problems << tr("%1: the file was not read, because it was not approved.").arg(table.name);
            continue;
        }
        DataConnection toRead = conn;
        toRead.path = file;
        GetDataFetch result;
        std::atomic<bool> cancel{false};
        const auto hold = m_getDataHold;   // (the thread uses a copy: it must not reach into a window that may be closed meanwhile)
        const bool finished = runGetDataWork(progressParent ? progressParent : this, tr("Reading %1…").arg(QFileInfo(conn.path).fileName()), &cancel, [&] {
            if (hold) hold(cancel);
            result = fetchGetData(toRead, 0, [&cancel] { return cancel.load(); }, true);
        });
        if (!self) return;
        if (!finished) {
            problems << (tables.size() == 1 ? tr("The read was stopped. Nothing was changed.") : tr("The read was stopped. The tables after %1 were not read.").arg(table.name));
            break;
        }
        if (!result.ok) {
            problems << tr("%1: %2 Nothing was changed.").arg(table.name, result.why);
            continue;
        }
        const auto check = m_session->refreshDataTable(t, result.rows, result.kinds, conn.columns, true);
        if (!check.ok) {
            problems << tr("%1: %2").arg(table.name, check.problem);
            continue;
        }
        // (all the tables of one Refresh All are one step of Undo: it is begun when the first one is to be put in)
        if (all && !grouped) {
            m_session->undoStack()->beginMacro(tr("Refresh All"));
            grouped = true;
        }
        DataConnection ran = conn;
        ran.ranAt = QDateTime::currentSecsSinceEpoch();
        ran.rowCount = result.rows.rows.size();
        const auto outcome = m_session->refreshDataTable(t, result.rows, result.kinds, conn.columns, false, ran.text());
        if (!outcome.ok) {
            problems << tr("%1: %2").arg(table.name, outcome.problem);
            continue;
        }
        ++done;
        notes << result.rows.notes;
        m_session->finishFills();
    }
    if (all && self && m_session && m_session->workbook()->pivots().tableCount() > 0) {
        const auto gate = armPivotFileGate();
        pivotProblem(tr("Refresh All"), m_session->refreshAllPivots());
    }
    if (grouped && self && m_session) m_session->undoStack()->endMacro();
    if (!problems.isEmpty()) notice(title, problems.join(QLatin1Char('\n')));
    else if (self) setStatus((done > 0 ? tr("The data was read again from its files.") : tr("Nothing needed to be read again.")) + (notes.isEmpty() ? QString() : QLatin1Char(' ') + notes.join(QLatin1Char(' '))));
}

}   // namespace jp
