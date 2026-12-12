// Bringing a text file of values INTO the sheet in view, at the selected cell (Data > Import Text Into Sheet), as against opening it as a workbook of its own (crunchwindow_text.cpp). The file is read as plain
// delimited text and nothing else; a field is entered as text unless it is a plain number, and a formula only if the person ticked Read formulas for a file that did not come from outside. What does not fit
// (a step holds at most kMaxCellsPerEdit cells, the sheet ends at its last row and column, and no more than kMostImportBytes of the file are read) is left out, and the person is told how much.

#include "app/crunchwindow.h"

#include "app/textimportdialog.h"
#include "app/trust.h"
#include "core/syslocale.h"
#include "core/appinfo.h"
#include "app/settings.h"
#include "sheet/cellref.h"
#include "sheet/csv.h"
#include "sheet/sheetreader.h"
#include "sheetedit/clipdata.h"

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>

namespace jp {

using jp::office::sheet::CellRange;

bool CrunchWindow::importTextIntoSheet()
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !m_session || !editingAllowed()) return false;
    const QString path = QFileDialog::getOpenFileName(this, tr("Import a Text File"), openFolder(), tr("Text files (*.csv *.tsv *.txt)") + QStringLiteral(";;") + tr("All Files (*)"));
    if (path.isEmpty()) return false;
    Settings::get().setValue("dirs/open", QFileInfo(path).absolutePath());
    return importTextFile(path);
}

bool CrunchWindow::importTextFile(const QString &path)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !m_session || !editingAllowed()) return false;
    const QString title = tr("Import Text");
    const QString name = QFileInfo(path).fileName();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        notice(title, tr("%1 can't read \"%2\".\nThe file can't be opened.").arg(appInfo().name, name));
        return false;
    }
    const qint64 size = f.size();
    const QByteArray bytes = f.read(crunch::kMostImportBytes);   // (never more than that is read: one read, and the rest is told)
    f.close();
    // The file is read as delimited text or not at all: a workbook, a package, a web page, or anything else that a name ending .csv would hide is not run as anything.
    if (!jp::office::sheet::readsAsDelimitedText(bytes, path) || !trust::isPlainText(bytes, path)) {
        notice(title, tr("\"%1\" is not a text file of values, so it can't be brought into this sheet. To see what it holds, use Open.").arg(name));
        return false;
    }
    // A file from the internet or another computer never has its formulas read here: its fields stay text.
    const bool outside = trust::holdApplies(path, OpenHow::Normal);
    TextImportRequest req;
    req.path = path;
    req.locale = jp::workerLocale();
    req.guessKinds = true;   // (the person sees the preview before the file goes in)
    req.title = tr("Import a Text File Into This Sheet");
    req.size = size;
    req.head = bytes.left(jp::office::sheet::kCsvPreviewBytes);
    if (m_anchorHooks.textImportAsker) {
        if (!m_anchorHooks.textImportAsker(&req)) return false;
    } else {
        TextImportDialog dialog(req, this);
        if (dialog.exec() != QDialog::Accepted) return false;
        req.choices = dialog.choices();
    }
    const bool formulasHeld = outside && req.choices.readFormulas;
    if (outside) req.choices.readFormulas = false;
    bool bytesCut = false;
    const QString text = jp::office::sheet::decodeDelimitedText(bytes, path, req.choices, jp::office::sheet::EntryLocale(jp::workerLocale()), crunch::kMostImportBytes, &bytesCut);
    bytesCut = bytesCut || size > bytes.size();
    if (text.isEmpty()) {
        notice(title, tr("\"%1\" has no text to bring in.").arg(name));
        return false;
    }
    crunch::SplitLimits limits;
    limits.maxFields = crunch::kMaxCellsPerEdit;
    limits.fileRules = true;
    crunch::SplitReport report;
    QVector<QStringList> table = crunch::splitDelimitedText(text, req.choices, &limits, &report);
    m_lastImportFields = report.fields;
    if (table.isEmpty()) {
        notice(title, tr("\"%1\" has no rows to bring in.").arg(name));
        return false;
    }
    // What the sheet and one step hold: the columns that fit before the sheet's last, then the rows that fit by the sheet's last row and by the cells a step holds.
    const CellRange at = selectedRange();
    const quint32 row = at.row1, col = at.col1;
    qsizetype widest = 0;
    for (const QStringList &r : std::as_const(table)) widest = std::max(widest, r.size());
    const qsizetype fitCols = std::min<qsizetype>(widest, jp::office::sheet::kMaxColumns - col);
    const qint64 fitRows = std::min<qint64>({qint64(table.size()), qint64(jp::office::sheet::kMaxRows) - row, fitCols > 0 ? crunch::kMaxCellsPerEdit / fitCols : 0});
    const qint64 columnsLeft = widest - fitCols, rowsLeft = table.size() - fitRows;
    if (fitRows <= 0 || fitCols <= 0) {
        notice(title, tr("That would go past the edge of the sheet. Select a cell nearer its start."));
        return false;
    }
    if (columnsLeft > 0)
        for (QStringList &r : table)
            if (r.size() > fitCols) r.erase(r.begin() + fitCols, r.end());
    table.resize(fitRows);
    qint64 linesLeft = rowsLeft;
    if (report.cut) {
        // (the lines of the file the split did not reach: counted by their ends, one pass)
        const QStringView rest = QStringView(text).mid(report.stoppedAt);
        qint64 ends = rest.count(QLatin1Char('\n'));
        if (ends == 0) ends = rest.count(QLatin1Char('\r'));
        linesLeft += ends + (!rest.isEmpty() && !rest.endsWith(QLatin1Char('\n')) && !rest.endsWith(QLatin1Char('\r')) ? 1 : 0);
    }
    crunch::EditSession::PasteOptions options;
    options.fileForm = !req.choices.decimalMark.isNull() || !req.choices.thousandsMark.isNull() || req.choices.trailingMinus;
    const CellRange target{row, col, row, col, true};
    const qint64 before = m_loader.changesMade();
    const crunch::EditSession::Outcome o = doStructural([&] { return m_session->pasteText(m_sheet, target, table, options); });
    if (!o.ok) {
        if (!o.confirm && !o.problem.isEmpty()) notice(title, o.problem);
        return false;
    }
    if (m_loader.changesMade() != before) m_calculating = true;
    if (o.range.valid) {
        widenForCells(m_sheet, o.range);
        m_view->selectRange(o.range.row1, o.range.col1, o.range.row2, o.range.col2);
    }
    QStringList told;
    if (linesLeft > 0) told << tr("Lines left out: %1.").arg(jp::workerLocale().toString(linesLeft));
    if (columnsLeft > 0) told << tr("Columns left out: %1.").arg(jp::workerLocale().toString(columnsLeft));
    if (bytesCut) told << tr("The file is larger than %1 megabytes, so the text after that was not read.").arg(jp::workerLocale().toString(crunch::kMostImportBytes >> 20));
    if (!told.isEmpty()) told << tr("To see all of the file, open it as a workbook of its own with Open Text File.");
    if (formulasHeld) told << tr("The file came from outside, so a field that begins with = was kept as text.");
    if (!told.isEmpty()) notice(title, tr("\"%1\" was brought into the sheet.").arg(name) + QLatin1Char(' ') + told.join(QLatin1Char(' ')));
    return true;
}

} // namespace jp
