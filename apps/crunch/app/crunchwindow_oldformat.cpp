// What the window does for a workbook that came from the older binary file format (.xls): it is saved under a new name, as .xlsx, and the file it came from is never written to.

#include "app/crunchwindow.h"

#include "app/oldformat.h"
#include "app/otherformats.h"
#include "sheetedit/loader.h"

#include <QFileDialog>
#include <QFileInfo>
#include "app/settings.h"

namespace jp {

bool CrunchWindow::savesAsANewFile() const
{
    return m_loaded && m_loaded->book && m_loaded->book->isConverted() && !m_loaded->book->package().isLazy();
}

bool CrunchWindow::isTheOriginal(const QString &path) const { return crunch::sameFile(path, m_originalPath); }

QString CrunchWindow::askForSavePath(const QString &caption, const QString &start, const QString &filter)
{
    QString picked;
    // (a name with no folder starts in the default folder of Options > Save)
    const QString chosen = m_savePicker ? m_savePicker(start, filter) : QFileDialog::getSaveFileName(this, caption, QFileInfo(start).isRelative() && !start.contains(QLatin1Char('/')) ? defaultFolder() + QLatin1Char('/') + start : start, filter, &picked);
    if (m_savePicker) picked = m_pickedFilter;
    // (a name chosen with the .csv kind of file and no ending is a .csv, whatever the dialog of the system does)
    return crunch::withPickedEnding(chosen, picked);
}

QString CrunchWindow::pathToSave()
{
    if (m_path.isEmpty() || !m_loaded || !m_loaded->book) return QString();
    if (!savesAsANewFile()) return m_path;
    // (the person is told first, in plain words, and then asked for the name: the file dialog starts with the old name and the ending .xlsx)
    notice(tr("Save"), crunch::saveAsExplanation(QFileInfo(m_path).fileName(), m_loaded->book->convertedKind(), m_loaded->book->skippedFeatures(), m_loaded->book->changedFeatures(), m_loaded->book->hasSurfaceCharts()), false);
    const QString start = crunch::suggestedSaveName(m_path);
    const QString filter = tr("Workbooks (*.xlsx)") + (savedAsKinds().contains(QStringLiteral("xlsm")) ? QStringLiteral(";;") + QCoreApplication::translate("jp::crunch::OtherFormats", "Macro-enabled workbooks (*.xlsm)") : QString()) + QStringLiteral(";;") + crunch::copyFilters() + QStringLiteral(";;") + crunch::csvFilter() + QStringLiteral(";;") + crunch::tabFilter();
    const QString chosen = askForSavePath(tr("Save Workbook As"), start, filter);
    if (chosen.isEmpty()) return QString();
    // (whatever was answered, it ends as a workbook of the new form does, and it is not the file the workbook was read from)
    // (a name ending in .csv is the values of the sheet in view, written as a .csv: see exportCsv)
    // (a name ending in .xls or .ods is a copy in that form: see exportCopy)
    const QString path = crunch::isCsvName(chosen) || crunch::isCopyName(chosen) ? chosen : crunch::withWorkbookEnding(chosen, savedAsKinds().contains(QStringLiteral("xlsm")));
    if (isTheOriginal(path) || isTheOriginal(chosen)) {
        notice(tr("Save"), crunch::originalNotWrittenNotice(QFileInfo(m_originalPath).fileName()));
        return QString();
    }
    return path;
}

} // namespace jp
