// Opening a workbook in JeffCrunch's window: the first rows at once, the sheets, and the calculation done in slices.

#include "app/crunchwindow.h"
#include "core/invalidcells.h"
#include "app/sortdialog.h"
#include "grid/pagelayoutview.h"
#include "app/functionargumentsdialog.h"

#include "io/crypto.h"
#include "sheet/csv.h"
#include "sheet/csvimport.h"
#include "sheet/sheetreader.h"
#include "sheet/sheetcrypt.h"

#include "app/crunchfilescreen.h"
#include "app/oldformat.h"
#include "app/otherformats.h"
#include "office/package.h"
#include "office/repair.h"
#include "sheet/xls.h"
#include "app/settings.h"
#include "app/sheettabs.h"
#include "app/telemetry.h"
#include "app/trust.h"
#include "core/sheetobjects.h"
#include "core/appinfo.h"
#include "core/threadtime.h"

#include <QPointer>
#include <QTimer>
#include <QApplication>
#include <QAbstractButton>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QTemporaryFile>
#include <QThread>
#include <QFileInfo>
#include <QStatusBar>
#include <QStandardPaths>
#include <QInputDialog>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>

#include <algorithm>
#include <utility>

namespace jp {

using jp::office::sheet::SheetKind;
using jp::office::sheet::SheetState;

void CrunchWindow::showBlank()
{
    grid::GridData d;
    d.styles = &m_emptyStyles;
    d.strings = &m_emptyStrings;
    d.sheet = &m_emptySheet;
    m_view->setData(d);
    // (a blank grid has cells: what a chart sheet had turned off is back)
    m_chartSheetShown = false;
    if (m_formulaBar) m_formulaBar->setReadOnly(false);
    if (m_nameBox) m_nameBox->setEnabled(true);
    if (!m_actions.isEmpty()) updateEditActions();
}

// The repaired copy's file goes. While a read of it is still going the worker may have it open for a moment, and a file that is open cannot be deleted on Windows (a computer that is
// slow or busy makes that moment long enough to be met): the read is stopped and waited for (a counted number of waits), then the file is deleted again a counted number of times.
void CrunchWindow::removeRepairFile(bool stopRead)
{
    if (!m_repairTemp) return;
    if (stopRead) m_loader.cancelAndWait();
    const QString name = m_repairTemp->fileName();
    m_repairTemp.reset();
    for (int tries = 0; tries < 50 && QFileInfo::exists(name); ++tries) {
        if (QFile::remove(name)) break;
        QThread::msleep(20);
    }
}

// The window holds no workbook: the grid is empty and nothing of the one before is left.
void CrunchWindow::dropWorkbook()
{
    if (m_repeat) m_repeat->setDocument(++m_documentCounter);
    forgetFilePassword();
    cancelPageBreaks();
    dropLayoutJob();
    m_loader.cancel();
    // (what was waiting for the old workbook is not done to the next: a save that waited for its calculation, a close that waited for that save, what was typed before it was ready)
    invalidateRecovery();
    m_recoveredFrom.clear();
    m_saveAfterCalculation.clear();
    m_copyAfterCalculation = false;
    m_closeAfterSave = false;
    m_pendingTyping.clear();
    m_findRun.reset();
    m_replacePlan.reset();
    m_sortPlan.reset();
    m_values.clear();
    m_path.clear();
    m_originalPath.clear();
    m_blank = false;
    if (m_argsDialog) m_argsDialog->reject();   // (its call has nowhere to go once the workbook is gone)
    removeArrows();   // (the arrows and the watches are the old workbook's cells)
    m_watches.clear();
    m_watchRows.clear();
    m_ctl.setSession(nullptr, nullptr, false);   // (the controller lets go of the old session and its loader's result)
    m_session.reset();
    m_loaded.reset();
    m_haveFirstScreen = m_haveCalc = false;
    m_calculating = false;
    m_views.clear();
    m_sheet = -1;
    m_view->endNoteKeys(false);   // (a note's box taken by the keys belongs to the workbook that was open)
    if (m_objects) m_objects->open(nullptr);   // (nothing opened: no object is left over the blank grid)
    m_view->setCellsEnabled(true);
    showBlank();
    fillTabs();
    setWindowModified(false);
}

bool CrunchWindow::newBlank()
{
    if (m_loaded || m_loading) return false;
    if (m_untitled.isEmpty()) m_untitled = nextUntitledName();
    m_blank = true;
    m_loading = true;
    m_haveFirstScreen = m_haveCalc = false;
    m_calculating = false;
    m_values.clear();
    m_longestBatchMicros = m_batches = m_longestBatchItems = 0;
    m_loadProblem.clear();
    // (the author of a new workbook is the user name of Options; the person's edits to it are kept until the next save)
    m_editedProps.reset();
    if (!Settings::get().userName().isEmpty()) {
        office::PackageProps p;
        p.creator = Settings::get().userName();
        m_editedProps = p;
    }
    crunch::BlankDefaults defaults;
    defaults.font = Settings::get().value(QStringLiteral("crunch/newFont"), defaults.font).toString();
    defaults.size = Settings::get().value(QStringLiteral("crunch/newFontSize"), defaults.size).toDouble();
    defaults.sheets = Settings::get().value(QStringLiteral("crunch/newSheets"), defaults.sheets).toInt();
    defaults.paperSize = jp::usesLetterPaper(QLocale()) ? 1 : 9;   // Letter where Letter is used, else A4
    defaults.zoom = Settings::get().value(QStringLiteral("crunch/defaultZoom"), defaults.zoom).toInt();
    m_loader.startBlank(defaults);
    setStatus(tr("Ready"));
    updateTitle();
    return true;
}

bool CrunchWindow::isUntouchedBlank() const
{
    if (!m_blank || !m_path.isEmpty() || m_saving || m_edit.active || m_applying || m_findRun || m_replacePlan || m_sortPlan) return false;
    return !m_session || (!m_session->isModified() && !m_session->viewsChanged());
}

void CrunchWindow::browseAndOpen(OpenHow how)
{
    const QString p = QFileDialog::getOpenFileName(this, openHowText(how), openFolder(),
                                                   crunch::openFilter() + QStringLiteral(";;") + tr("All Files (*)"));
    if (p.isEmpty()) return;
    Settings::get().setValue("dirs/open", QFileInfo(p).absolutePath());
    openFile(p, how);
}

void CrunchWindow::setReadOnly(bool on)
{
    if (!on && isReadOnly()) carryViewSizes();   // (Enable Editing: the sizes the person gave are the workbook's now)
    AppWindow::setReadOnly(on);
    if (on) hideFillOptions();   // (Fill Options takes a fill back: a window open for reading only has no such button)
    if (!m_actions.isEmpty()) {
        updateEditActions();
        updateFinalNote();
    }
    updateTitle();
}

bool CrunchWindow::openFile(const QString &path, OpenHow how)
{
    const QFileInfo info(path);
    const QString name = info.fileName();
    if (!info.exists() || !info.isFile()) {
        notice(tr("Open"), tr("%1 can't open \"%2\".\nThe file isn't there.").arg(appInfo().name, name));
        return false;
    }
    // A template is the start of a new workbook, never a file to change: it opens as a copy that has no file of its own, so Save asks for a name.
    how = openHowForTemplate(path, how);
    // A file that is open in a window is not opened again: that window is brought to the front
    if (CrunchWindow *have = how == OpenHow::Copy || m_reopening || m_secondView ? nullptr : windowWith(path)) {
        have->setWindowState(have->windowState() & ~Qt::WindowMinimized);
        have->show();
        have->raise();
        have->activateWindow();
        Q_EMIT have->broughtForward();
        hideFileScreen();
        return true;
    }
    // A new workbook nobody has changed gives way to the file (and comes back if the file can't be read).
    const bool replacing = (isUntouchedBlank() || m_reopening) && how != OpenHow::NewWindow;
    // A window that shows a workbook, or is reading one, stays; the new one opens in a window of its own.
    if (how == OpenHow::NewWindow || ((m_loaded || m_loading) && !replacing)) {
        auto *w = new CrunchWindow();
        w->setAttribute(Qt::WA_DeleteOnClose);
        w->m_closeIfOpenFails = true;
        w->setNotifier(m_notifier);
        w->m_promptForText = m_promptForText;
        w->m_textImport = m_textImport;   // (for this file only)
        w->m_forceTextPrompt = m_forceTextPrompt;
        w->m_anchorHooks = m_anchorHooks;
        m_forceTextPrompt = false;
        w->show();
        const bool opened = w->openFile(path, how == OpenHow::NewWindow ? OpenHow::Normal : how);
        w->m_textImport.reset();
        if (opened) {
            hideFileScreen();   // (the Open page is done with, as when the file opens in this window)
            return true;
        }
        w->close();   // (it was made for this file: a window with nothing in it is not left)
        return false;
    }
    // a text file of values: how it is read is asked first (the window that opens it asks)
    std::shared_ptr<const jp::office::sheet::CsvImport> csv;
    if (m_textImport && jp::office::sheet::isDelimitedName(path) && !m_forceTextPrompt) {
        csv = m_textImport;   // (the command line gave how it is read)
    } else if ((m_promptForText && jp::office::sheet::isDelimitedName(path)) || m_forceTextPrompt) {
        m_forceTextPrompt = false;
        if (!askTextImport(path, &csv)) return false;
    }
    // A file from the internet or another computer opens for reading first (Options > Security), unless this program's reader of delimited text is the one that reads it: the file is read once here for that, the reader
    // decides on those bytes, and the worker reads those same bytes. A person who ticked Read formulas for the file asked for its formulas to act, so it is held then.
    bool heldBack = false;
    std::shared_ptr<const QByteArray> read;
    bool asText = false;
    if (jp::office::sheet::isDelimitedName(path) && trust::holdApplies(path, how)) {
        QByteArray bytes;
        if (office::readWholeFile(path, &bytes, nullptr)) {
            asText = jp::office::sheet::readsAsDelimitedText(bytes, path) && !(csv && csv->readFormulas);
            read = std::make_shared<const QByteArray>(std::move(bytes));
        }
    }
    how = trust::openHowFor(path, how, &heldBack, asText ? read.get() : nullptr);
    // Open and Repair: what can be read of a damaged package is made into a package (kept in a file of its own for the reader), and what was left out is said when it is open.
    QString loadPath = path;
    if (how == OpenHow::Repair) {
        QByteArray bytes;
        QString why;
        office::RepairReport report;
        QByteArray fixed;
        const bool binary = QFileInfo(path).suffix().compare(QLatin1String("xls"), Qt::CaseInsensitive) == 0;
        QStringList notes;
        if (office::readWholeFile(path, &bytes, &why)) {
            if (binary) fixed = office::sheet::salvageXlsStream(bytes, office::sheet::Limits(), &notes, &why);
            else fixed = office::repairPackage(bytes, &why, &report);
        }
        // (the file is removed when this object goes, on every path)
        auto temp = std::make_unique<QTemporaryFile>(QDir::temp().filePath(binary ? QStringLiteral("jeffcrunch-repair-XXXXXX.xls") : QStringLiteral("jeffcrunch-repair-XXXXXX.xlsx")));
        if (fixed.isEmpty() || !temp->open() || temp->write(fixed) != fixed.size()) {
            if (!fixed.isEmpty()) why = temp->errorString();
            notice(tr("Open and Repair"), tr("%1 can't repair \"%2\".\n%3").arg(appInfo().name, name, why));
            return false;
        }
        temp->close();
        loadPath = temp->fileName();
        removeRepairFile(true);   // (another repair began: the one before goes, and is not being read)
        m_repairTemp = std::move(temp);
        m_lastRepairFile = loadPath;
        m_repairFile = loadPath;
        m_repairName = name;
        m_repairNote = binary ? notes.join(QLatin1Char('\n')) : office::repairSummary(report);
    }
    if (replacing) dropWorkbook();
    setReadOnlyWhy(m_secondView ? ReadOnlyWhy::SecondView : ReadOnlyWhy::Chosen);
    setReadOnly(how == OpenHow::ReadOnly);
    if (heldBack) showHeldBack(path);
    m_openHow = how;
    m_personalInfoRemoved = false;
    m_editedProps.reset();
    m_openAsCopy = how == OpenHow::Copy;
    m_path = loadPath;
    m_loading = true;
    m_haveFirstScreen = m_haveCalc = false;
    m_calculating = false;
    m_values.clear();
    m_longestBatchMicros = m_batches = m_longestBatchItems = 0;
    m_loadProblem.clear();
    // (a file that is protected with a password is refused by the read, which says so: the window asks for the password then, and reads again)
    m_loader.start(loadPath, csv, QString(), read);
    setStatus(tr("Opening %1…").arg(name));
    updateTitle();
    hideFileScreen();
    if (keepInRecent(path)) Settings::get().addRecentFile(path);
    telemetry::count(QStringLiteral("file.open.") + crunch::fileKind(path));
    return true;
}

bool CrunchWindow::askFilePasswordAgain(bool wrong)
{
    FilePasswordRequest req;
    req.file = QFileInfo(m_path).fileName();
    req.wrong = wrong;
    if (m_anchorHooks.filePasswordAsker) {
        if (!m_anchorHooks.filePasswordAsker(&req)) return false;
    } else {
        QInputDialog dialog(this);
        dialog.setWindowTitle(tr("Password"));
        dialog.setLabelText(wrong ? tr("The password is not correct.\n\nThis file is protected with a password. Password:") : tr("This file is protected with a password. Password:"));
        dialog.setTextEchoMode(QLineEdit::Password);
        dialog.setOkButtonText(tr("Open"));
        dialog.setCancelButtonText(tr("Cancel"));
        if (dialog.exec() != QDialog::Accepted) return false;
        req.password = dialog.textValue();
        dialog.setTextValue(QString());
    }
    jp::crypto::wipe(m_pendingPassword);
    m_pendingPassword = req.password;
    jp::crypto::wipe(req.password);
    m_loading = true;
    setStatus(tr("Checking the password…"));
    m_loader.start(m_path, nullptr, m_pendingPassword);
    return true;
}

void CrunchWindow::forgetFilePassword()
{
    jp::crypto::wipe(m_filePassword);
    jp::crypto::wipe(m_pendingPassword);
    m_fileProtected = m_diskProtected = m_protectionChanged = false;
    m_versions.reset();
    m_diskDigest.clear();
}

void CrunchWindow::onFirstScreen()
{
    cancelPageBreaks();
    dropLayoutJob();
    m_loaded = m_loader.result();
    invalidateRecovery();   // (a copy begun for a workbook that was here before is not this one's)
    if (!m_loaded || !m_loaded->book || !m_loaded->preview) return;
    m_haveFirstScreen = true;
    openObjects();
    m_views.clear();
    m_sheet = m_loaded->previewSheet;
    fillTabs();
    showSheet(m_sheet, false);
    // (the keys go to the grid: a window that opens with the focus on its File button, the first in the tab order, would take a person's typing as presses of it)
    if (!m_fileScreen->isVisible() && (!focusWidget() || qobject_cast<QAbstractButton *>(focusWidget()))) m_view->setFocus(Qt::OtherFocusReason);
    if (!m_blank) setStatus(tr("Loading the rest of %1…").arg(QFileInfo(m_path).fileName()));
    updateTitle();
    updateBars();
    Q_EMIT firstScreenShown();
}

void CrunchWindow::onProgress(int sheet, qint64 cells)
{
    if (m_blank || !m_loaded || !m_loaded->book || sheet < 0 || sheet >= m_loaded->book->info().sheets.size()) return;
    setStatus(tr("Reading %1 (%2 cells)…").arg(m_loaded->book->info().sheets[sheet].name, QLocale().toString(cells)));
}

void CrunchWindow::onFinished(bool ok, const QString &message)
{
    m_loading = false;
    cancelPageBreaks();
    dropLayoutJob();
    bool quietly = false;
    if (!ok) {
        // a file that needs a password: the person is asked (and asked again if it is not the one); one who cancels leaves nothing open and is told nothing
        const auto result = m_loader.result();
        if (result && result->passwordNeed != jp::office::sheet::PasswordNeed::None) {
            if (askFilePasswordAgain(result->passwordNeed == jp::office::sheet::PasswordNeed::Wrong)) return;
            quietly = true;
        }
        const QString name = m_repairName.isEmpty() ? QFileInfo(m_path).fileName() : m_repairName;
        m_openAsCopy = false;
        m_recoveredCopy.reset();
        removeRepairFile(true);
        m_repairFile.clear();
        m_repairName.clear();
        m_repairNote.clear();
        dropWorkbook();
        // (a window made for the file goes; any other has a new workbook: no window is left that cannot be changed)
        const bool goes = m_closeIfOpenFails;
        if (!goes) newBlank();
        else setStatus(tr("Ready"));
        updateTitle();
        if (!quietly) notice(tr("Open"), tr("%1 can't open \"%2\".\n%3").arg(appInfo().name, name, message));
        Q_EMIT loadFinished(false);
        if (goes) close();
        return;
    }
    m_loaded = m_loader.result();
    invalidateRecovery();
    // (a file that was protected is saved protected again, with the password that opened it, which is kept only while the workbook is open)
    jp::crypto::wipe(m_filePassword);
    m_fileProtected = m_diskProtected = m_loaded->protectedFile;
    m_filePassword = m_fileProtected && !m_loaded->defaultPasswordOnly ? m_pendingPassword : QString();
    m_versions.reset(hasUserPassword() ? m_filePassword : QString());
    m_diskDigest = m_loaded->diskDigest;
    jp::crypto::wipe(m_pendingPassword);
    m_protectionChanged = false;
    m_haveCalc = true;
    m_refreshOnOpenPending = true;
    m_linksOnOpenPending = !m_skipLinksOnOpen;
    m_skipLinksOnOpen = false;
    m_linksFromRecovery = m_recoveredCopy.has_value();
    // (a workbook read from a file of another form: that file is the one never written, whatever the workbook is saved as)
    m_originalPath = m_loaded->book->isConverted() ? m_path : QString();
    // (opened as a copy: the workbook has no file of its own, so Save asks where; a workbook read from another form never writes its file, and has no need of this)
    // (a template read from the older binary form is the same: the file it came from stays the original, which a save is never let to write over)
    if (std::exchange(m_openAsCopy, false) && (!m_loaded->book->isConverted() || isTemplateFileName(m_path))) {
        m_untitled = tr("Copy of %1").arg(QFileInfo(m_path).completeBaseName());
        m_path.clear();
        updateTitle();
    }
    // (a repaired workbook is not the file it was repaired from, and its package was only kept for the reader: Save asks for a name)
    QString repairNote, repairedName;
    if (!m_repairFile.isEmpty()) {
        removeRepairFile(false);   // (the read has ended)
        m_repairFile.clear();
        repairedName = std::exchange(m_repairName, QString());
        repairNote = std::exchange(m_repairNote, QString());
        m_untitled = tr("Repaired %1").arg(QFileInfo(repairedName).completeBaseName());
        m_path.clear();
        m_originalPath.clear();
        updateTitle();
    }
    // A workbook marked as final opens for reading only (the Info page lets it be edited again).
    m_readOnlyByChoice = false;
    if (m_openHow == OpenHow::Normal && !m_blank && repairedName.isEmpty() && !m_path.isEmpty() && m_loaded->book && office::isMarkedFinal(office::readPackageProps(m_loaded->book->package()).custom)) {
        setReadOnlyWhy(ReadOnlyWhy::Final);
        setReadOnly(true);
    }
    // A workbook set to always open for reading only does (the Info page lets it be edited).
    else if (m_openHow == OpenHow::Normal && !m_blank && repairedName.isEmpty() && !m_path.isEmpty() && m_loaded->book && office::isAlwaysOpenReadOnly(office::readPackageProps(m_loaded->book->package()).custom)) {
        setReadOnlyWhy(ReadOnlyWhy::ByChoice);
        setReadOnly(true);
        m_readOnlyByChoice = true;
        setStatus(tr("This workbook is open for reading only, as you chose. Open File > Info and choose Always Opens Read-Only to edit it."));
    }
    createEditing();
    // (opened from a copy a crash left: it is unsaved work, which has no file, and keeps a copy of its own before the old one goes)
    if (m_recoveredCopy) {
        m_untitled = m_recoveredCopy->title;
        m_recoveredFrom = m_recoveredCopy->source;
        m_path.clear();
        m_originalPath.clear();
        m_protectionChanged = true;   // (what the file does not have: the window is marked, closing asks, and the next recovery copy is made)
        setWindowModified(true);
        updateTitle();
        QPointer<CrunchWindow> self(this);
        QTimer::singleShot(0, this, [self] { if (self) self->autoRecover(); });
        // (a copy of a workbook of the older binary form that has macros is the kind that holds them: the person is told once, here, where the copy is opened; nothing is asked on the recovery timer)
        const QString sourceEnding = QFileInfo(m_recoveredFrom).suffix().toLower();
        if (!sourceEnding.isEmpty() && crunch::workbookKindHoldsMacros(saveKind()) && !crunch::workbookKindHoldsMacros(sourceEnding))
            notice(tr("Recover Unsaved Work"), tr("This workbook was a .%1 file with macros in it. Its copy is a workbook with macros (.xlsm), because a copy in the .%1 form can't hold the macros here. The original .%1 file hasn't been changed.").arg(sourceEnding));
    }
    if (m_objects && m_loaded->calc) m_objects->setCells(m_loaded->calc.get(), &m_values);
    for (int i = 0; i < m_tabs->count(); ++i) m_tabs->setTabEnabled(i, true);
    // the stripes the sheets ask for, now that every sheet is read
    refreshStripes();
    // the sheet read whole takes the place of its first rows (what the person did with the view stays)
    showSheet(m_sheet, true);
    m_loaded->preview.reset();
    m_loadProblem = m_loaded->problem;
    // (the worker goes on to work the formulas out, and tells what it has as it has it: onCalcBatch)
    m_calculating = true;
    setStatus(m_blank ? tr("Ready") : tr("Calculating…"));
    if (!m_loadProblem.isEmpty()) notice(tr("Open"), m_loadProblem, true);
    // (what had to be changed is known once every sheet is read: sheet names the .xlsx form does not allow, and formulas that could not be converted)
    const QStringList changed = m_loaded->book->changedFeatures();
    const bool surface = m_loaded->book->hasSurfaceCharts();
    if (!m_loaded->notRead.isEmpty() || !changed.isEmpty() || surface) notice(tr("Open"), crunch::notReadNotice(m_loaded->notRead, changed, m_loaded->book->isBinary(), surface));
    if (!repairNote.isEmpty()) notice(tr("Open and Repair"), tr("\"%1\" was opened as a repaired copy. Save it under a name of its own.\n\n%2").arg(repairedName, repairNote), false);
    Q_EMIT loadFinished(true);
    // (what was typed while the new workbook was getting ready)
    if (!m_pendingTyping.isEmpty() && m_session) {
        const QString typed = std::exchange(m_pendingTyping, QString());
        beginEdit(typed, CellEditor::Mode::Typing, false);
    }
}

// ---- the sheets

void CrunchWindow::fillTabs()
{
    m_switchingTabs = true;
    m_tabs->clearTabs();
    m_tabSheets.clear();
    if (m_loaded && m_loaded->book) {
        crunch::SheetController::fillTabBar(m_tabs, *m_loaded, m_sheet, &m_tabSheets, [this](int tab, int sheet) { m_tabs->setTabEnabled(tab, m_haveCalc || sheet == m_sheet); });
        refreshStripes();
    }
    m_sheetTabRow->setVisible(!m_tabSheets.isEmpty() && sheetTabsShown());
    m_switchingTabs = false;
}

void CrunchWindow::showSheet(int sheetIndex, bool keepView)
{
    ++m_sheetShows;
    if (!keepView && m_view) m_view->endNoteKeys(false);   // (another sheet is shown: a note's box taken by the keys is let go of, whatever notes the sheets have)
    if (!m_loaded || !m_loaded->book) return;
    if (!keepView) m_copy.reset();   // (a copy being made is of the sheet that was shown)
    if (m_layoutSheet != sheetIndex) dropLayoutJob();   // (the pages held are another sheet's)
    grid::GridData d = crunch::SheetController::sheetData(*m_loaded, sheetIndex, &m_values, m_haveCalc);   // (the worker puts the calculation there while it reads: not looked at before the read is over)
    if (!d.sheet) {
        if (m_loaded->preview && sheetIndex == m_loaded->previewSheet) {
            d.sheet = m_loaded->preview.get();
            d.geometry = m_loaded->previewGeometry;
        } else {
            d.sheet = &m_emptySheet;
        }
    }
    m_showingSheet = true;
    m_view->setData(d, keepView);
    if (!keepView && m_views.contains(sheetIndex)) m_view->setViewState(m_views.value(sheetIndex));
    m_showingSheet = false;
    afterSheetShown(sheetIndex, false);
}

// What the window shows beside the grid for the sheet in view. `inPlace`: the grid kept its settings and was moved by an edit of rows or columns, not given the sheet again (the formulas
// it shows and the colors of the buttons are as they were).
void CrunchWindow::afterSheetShown(int sheetIndex, bool inPlace)
{
    const jp::office::sheet::Sheet *shown = m_view->sheet().data().sheet;
    // (which way the sheet reads is what the person left it at, not the file's alone)
    if (m_session && sheetIndex >= 0 && sheetIndex < m_session->pages().sheetCount()) m_view->setRightToLeft(m_session->pages().pane(sheetIndex).rightToLeft);
    if (m_session && sheetIndex >= 0 && sheetIndex < m_session->pages().sheetCount()) {
        // (and so are its zeros, gridlines, and headings)
        const jp::office::sheet::SheetView &pane = m_session->pages().pane(sheetIndex);
        m_view->setShowZeros(pane.showZeros);
        // (set only when they differ: each draws the whole grid again, and an edit in place draws only what it changed)
        if (m_view->showGridlines() != pane.showGridLines) m_view->setShowGridlines(pane.showGridLines);
        if (m_view->showHeadings() != pane.showHeadings) m_view->setShowHeadings(pane.showHeadings);
    }
    if (QAction *rtl = act("view.rightToLeft")) rtl->setChecked(m_view->sheet().rightToLeft());
    updateCondActions();
    if (!inPlace) {
        m_view->setShowFormulas(act("view.formulas")->isChecked());
        // (the colors the buttons of the ribbon offer are the workbook's theme)
        if (m_fillButton) m_fillButton->setScheme(workbookColors());
        if (m_fontColorButton) m_fontColorButton->setScheme(workbookColors());
    }
    prepareObjects(sheetIndex);
    refreshOutline();
    act("view.gridlines")->setChecked(m_view->showGridlines());
    act("view.headings")->setChecked(m_view->showHeadings());
    updateFilterButtons();
    showViewKind(shown ? (m_session ? m_session->pages().viewKind(sheetIndex) : int(shown->view.kind)) : 0);
    updatePageActions();
    refreshAnchors();
    scheduleAutoHeights();
    updateBars();
    if (!inPlace) m_view->announceSheetShown();   // (the sheet's name and the cell with the cursor, for a screen reader)
}

void CrunchWindow::rememberView()
{
    if (m_sheet >= 0) m_views.insert(m_sheet, m_view->viewState());
    syncPanes();   // (a sheet that is left keeps the scroll and the cursor it had)
}

// Whether the sheet is one with a tab: there, not deleted, and not hidden (a hidden or very hidden sheet is shown only by Unhide Sheet). The sheet in view is always one of these.
bool CrunchWindow::sheetHasTab(int sheetIndex) const
{
    if (!m_loaded || !m_loaded->book) return false;
    const auto &sheets = m_loaded->book->info().sheets;
    return sheetIndex >= 0 && sheetIndex < sheets.size() && !sheets[sheetIndex].deleted && sheets[sheetIndex].state == SheetState::Visible;
}

QString CrunchWindow::hiddenSheetText()
{
    return tr("That sheet is hidden. Use Unhide Sheet to show it first.");
}

void CrunchWindow::setActiveSheet(int sheetIndex)
{
    if (!m_loaded || !m_loaded->book || sheetIndex == m_sheet || sheetIndex < 0 || sheetIndex >= m_loaded->book->info().sheets.size()) return;
    if (m_shapeEditor) endShapeTextEdit(true);   // (the words typed in a shape go in it, on the sheet it is on, before another is shown)
    if (!sheetHasTab(sheetIndex)) {
        if (!m_loaded->book->info().sheets[sheetIndex].deleted) setStatus(hiddenSheetText());
        return;
    }
    if (!m_haveCalc && sheetIndex != m_loaded->previewSheet) return;   // (the other sheets are not read yet)
    if (jp::ReadAloudBar *reading = jp::readAloudBarOf(this)) reading->documentChanged();   // (the cells being read are on the sheet that is left)
    hideFillOptions();
    const bool keepEdit = keepEditOnSheetChange(sheetIndex);
    if (!keepEdit && !commitEdit()) {
        // (the entry could not be finished: the tab goes back to the sheet it is for)
        const int back = m_tabSheets.indexOf(m_sheet);
        if (back >= 0 && m_tabs->currentIndex() != back) {
            m_switchingTabs = true;
            m_tabs->setCurrentIndex(back);
            m_switchingTabs = false;
        }
        return;
    }
    rememberView();
    const bool boxWasArmed = m_objects && m_objects->layer()->boxArmed();   // (the Draw Text Box tool is for the sheet it was picked on)
    if (boxWasArmed) m_objects->layer()->armBox(false);
    m_sheet = sheetIndex;
    const int tab = m_tabSheets.indexOf(sheetIndex);
    if (tab >= 0 && m_tabs->currentIndex() != tab) {
        m_switchingTabs = true;
        m_tabs->setCurrentIndex(tab);
        m_switchingTabs = false;
    }
    showSheet(sheetIndex, false);
    refreshCheckMarks();
    if (keepEdit && m_edit.active) {
        // (the entry goes on: its cell's line is over its own sheet only, the formula bar is where it is typed while another sheet is shown)
        if (m_sheet != m_edit.sheet) {
            if (m_point.line == m_cellEditor) m_point.homeLine = m_cellEditor;
            m_point.line = m_formulaBar;
        } else if (m_point.homeLine) {
            m_point.line = m_point.homeLine;
            m_point.homeLine.clear();
        }
        placeEditor();
        editLine()->setFocus(Qt::OtherFocusReason);
        updatePointViews();
        return;
    }
    if (boxWasArmed && m_objects && m_objects->isChartSheet(sheetIndex)) setStatus(tr("A text box can't go on a chart sheet, which holds only its chart."));
    else if (!m_calculating && !m_loading) setStatus(tr("Ready"));
}

// ---- the calculation, on the worker

// Esc: the worker stops (what it has worked out is told, and is shown; the rest keeps the result the file stored).
bool CrunchWindow::stopCalculation()
{
    m_loader.stopCalculation();
    // a save that was waiting for the calculation is not made later, when something else finishes one: it is given up, and the person is told
    const bool saveWaiting = !m_saveAfterCalculation.isNull();
    m_saveAfterCalculation.clear();
    m_copyAfterCalculation = false;
    if (m_calculating || saveWaiting) {
        m_calculating = false;
        setStatus(saveWaiting ? tr("The calculation was stopped, so the save was cancelled. Save again when you want to.") : tr("Ready"));
    }
    // (a close that was waiting for that save asks again)
    if (saveWaiting && m_closeAfterSave) {
        m_closeAfterSave = false;
        close();
    }
    return saveWaiting;
}

// A batch of what the calculation has worked out: put in the store, and what of it is on the screen is drawn again.
void CrunchWindow::onCalcBatch(const std::shared_ptr<crunch::CalcBatch> &batch)
{
    if (!m_loaded || !batch) return;
    const qint64 cpu0 = jp::threadCpuMicros();
    m_longestBatchItems = std::max<qint64>(m_longestBatchItems, qint64(batch->items.size()));
    // (the controller puts it in the store, lets go of the cells an edit moved, and draws the grid again; the objects want places, as the cells are now)
    const crunch::SheetController::Batch applied = m_ctl.applyBatch(batch, m_loaded, m_sheet);
    const std::vector<jp::grid::ValueStore::Item> &shown = applied.shown;
    if (m_objects) m_objects->cellsChanged(shown);
    if (!m_undoing) scheduleBarcodeSync();
    m_workerCpuMicros = batch->workerCpuMicros;
    m_errorListValid = false;
    const bool active = applied.active;
    if (m_viewKind == 2 && m_pageView && m_layoutPages) m_pageView->contentsChanged();   // (the pages show the values the calculation gave)
    if (active) updateBars();
    ++m_batches;
    if (batch->last) {
        followCalcBatch(*batch);
        if (batch->overBudget && !m_overBudgetTold) {
            // (said once: the formulas left keep the results they had, and are worked out with the next change)
            m_overBudgetTold = true;
            notice(tr("Calculation"), tr("This workbook has more to work out than one calculation does. The formulas that were left keep the values they had, and are worked out the next time you change something."));
        }
        // (a pass that worked out every change so far has seen the changes a recalculation made: a later step that changes none of the worker's input must not take them for its own, which left the window "calculating" for good)
        if (!batch->stopped && batch->epoch >= m_loader.changesMade()) m_changesNoted = m_loader.changesMade();
        // (a calculation that was stopped has been said to be: only one that finished says so now; and one that has not worked out all the changes made since is not over)
        if (!batch->stopped && m_calculating && batch->epoch >= m_loader.changesMade()) {
            m_calculating = false;
            if (m_session) m_session->calculationFinished();
            if (!m_saving) setStatus(tr("Ready"));
            updateBars();
            if (m_linkActionsStale) updateNoteActions();   // (Open Link was not worked out while the worker was at work)
            m_longestBatchMicros = std::max(m_longestBatchMicros, jp::threadCpuMicros() - cpu0);
            Q_EMIT calculationFinished();
            if (m_linksOnOpenPending && m_session) {
                // (the links to other workbooks: asked about, updated, or left as the file says; after the first screen is drawn)
                m_linksOnOpenPending = false;
                QPointer<CrunchWindow> self(this);
                QTimer::singleShot(0, this, [self] {
                    if (self && self->m_session) self->linksOnOpen();
                });
            }
            if (m_refreshOnOpenPending && m_session) {
                // (a table whose data says to be read again when the file opens is: one step, which the person can undo; it waits for the first screen to be drawn)
                m_refreshOnOpenPending = false;
                QPointer<CrunchWindow> self(this);
                QTimer::singleShot(0, this, [self] {
                    if (!self || !self->m_session) return;
                    // (a table made from another file is read only when the person allows the files to be: a workbook that arrives must not choose which files of this computer are read)
                    const int files = self->isReadOnly() ? 0 : self->m_session->externalPivotsOnOpen();
                    const bool allowed = files > 0 && self->pivotFilesOnOpenAllowed(files);
                    if (!self || !self->m_session) return;
                    const auto gate = self->armPivotFileGate();
                    if (allowed)
                        for (const auto &file : self->m_session->pivotExternalFiles({}, true)) self->m_getDataTrusted.insert(file.second);   // (the person said yes to these files just now)
                    const auto refreshed = self->m_session->refreshPivotsOnOpen(allowed);
                    if (!refreshed.problem.isEmpty()) self->setStatus(refreshed.problem.section(QLatin1Char('\n'), 0, 0));
                });
            }
            if (!m_saveAfterCalculation.isNull()) {
                const QString path = m_saveAfterCalculation;
                m_saveAfterCalculation.clear();
                const bool copy = std::exchange(m_copyAfterCalculation, false);
                if (m_trialMacros > 0) {
                    m_saveAfterTrial = path;
                    m_copyAfterTrial = copy;
                } else {
                    const bool started = copy ? startCopy(path) : startSave(path);
                    // (a save that failed gives up the close that waited for it; one that found nothing to save lets the close go on, as nothing is lost)
                    if (!started) m_closeAfterSave = false;
                    else if (m_closeAfterSave && !m_saving && m_saveAfterCalculation.isNull() && m_saveAfterTrial.isNull()) {
                        m_closeAfterSave = false;
                        if (m_session && !m_session->isModified() && !m_protectionChanged) QTimer::singleShot(0, this, [this] { close(); });
                    }
                }
            }
            return;
        }
    } else if (m_calculating) {
        setStatus(tr("Calculating… %1%").arg(batch->percent));
    }
    m_longestBatchMicros = std::max(m_longestBatchMicros, jp::threadCpuMicros() - cpu0);
}

} // namespace jp
