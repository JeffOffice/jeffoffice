// Printing from JeffCrunch's window: the jobs the Print screen, Export to PDF, and the page commands ask for (core/printjob.h). What the person chooses on the Print screen and in the Page
// Setup dialog is in their own files.

#include "app/settings.h"
#include "app/printerpapers.h"
#include "app/crunchwindow.h"
#include "app/grayboxes.h"
#include "app/pdfproperties.h"
#include "app/printpage.h"
#include "app/printsides.h"

#include <QSet>

#include "core/appinfo.h"
#include "core/printjob.h"
#include "core/sheetobjects.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QPrinter>
#include <QProgressDialog>
#include <QStandardPaths>

namespace jp {

std::map<int, crunch::PrintViewSizes> CrunchWindow::printViewSizes() const
{
    std::map<int, crunch::PrintViewSizes> out;
    for (const auto &v : m_view->viewSizes()) out[v.first] = crunch::PrintViewSizes{v.second.cols, v.second.rows};
    return out;
}

std::unique_ptr<crunch::PrintJob> CrunchWindow::makePrintJob(crunch::PrintJobOptions options, QString *why)
{
    if (!m_loaded || !m_loaded->book || !m_haveCalc || !m_loaded->calc) {
        if (why) *why = tr("The workbook is still being opened. It can be printed when it is open.");
        return nullptr;
    }
    options.activeSheet = m_sheet;
    if (options.what == crunch::PrintWhat::ActiveSheet) options.sheets = selectedSheets();
    // (what the workbook says of itself goes into a PDF: with its personal information removed, or Remove personal information on, no author and no name of the file)
    options.pdfInfo = pdfDocumentInfo(properties(), displayName(), m_personalInfoRemoved);
    options.hasPdfInfo = true;
    options.fileName = m_path.isEmpty() ? displayName() : QFileInfo(m_path).fileName();
    options.folder = m_path.isEmpty() ? QString() : QFileInfo(m_path).absolutePath();
    if (options.what == crunch::PrintWhat::Selection && !options.selection.valid) {
        if (m_view->hasSeveralRanges()) {
            // (the selection is one range: of several, nothing is printed)
            if (why) *why = tr("That can't be done on several ranges at once. Select one range, and try again.");
            return nullptr;
        }
        options.selection = selectedRange();
    }
    auto source = std::make_unique<crunch::BookPrintSource>(m_loaded.get(), &m_values, m_session ? &m_session->pages() : nullptr, m_objects.get(), m_session ? &m_session->anchors() : nullptr);
    source->setViewSizes(printViewSizes());
    auto job = std::make_unique<crunch::PrintJob>(std::move(source), options);
    if (!job->build(why)) return nullptr;
    return job;
}

// How many pictures on the sheets of these pages are too complex to draw (each prints as a gray box).
static int grayBoxesOn(crunch::SheetObjects *objects, const crunch::PrintJob &job, const QVector<int> &pages)
{
    QSet<int> sheets;
    for (const int page : pages) sheets.insert(job.sheetOf(page));
    int count = 0;
    if (objects)
        for (const int sheet : std::as_const(sheets)) count += objects->tooComplexPrintPictures(sheet);
    return count;
}

std::function<bool(int, int)> CrunchWindow::progressFunction(const QString &title, const QString &text)
{
    if (m_progressHook) return m_progressHook;
    // (a bar with Cancel, shown only when the job takes a while; the events are let through so that Cancel can be pressed)
    auto dialog = std::make_shared<QProgressDialog>(text, tr("Cancel"), 0, 100, this);
    dialog->setWindowTitle(title);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->setMinimumDuration(700);
    dialog->setAutoClose(false);
    dialog->setAutoReset(false);
    return [dialog](int done, int total) {
        dialog->setMaximum(std::max(1, total));
        dialog->setValue(done);
        QCoreApplication::processEvents(QEventLoop::ExcludeSocketNotifiers);
        return !dialog->wasCanceled();
    };
}

bool CrunchWindow::exportPdfTo(const QString &path, crunch::PrintJobOptions options, const QString &pageRange, QString *why, bool *cancelled, const PdfProtection *protect)
{
    if (cancelled) *cancelled = false;
    if (m_calculating) {
        if (why) *why = tr("The formulas are still being worked out. Export when the status bar says Ready.");
        return false;
    }
    const std::unique_ptr<crunch::PrintJob> job = makePrintJob(options, why);
    if (!job) return false;
    QVector<int> pages;
    if (pageRange.trimmed().isEmpty()) {
        for (int i = 0; i < job->pageCount(); ++i) pages << i;
    } else {
        pages = crunch::parsePageRange(pageRange, job->pageCount());
        if (pages.isEmpty()) {
            if (why) *why = tr("Those page numbers are not pages of this job. The job has %1 pages.").arg(job->pageCount());
            return false;
        }
    }
    if (!jp::askGrayBoxes(this, grayBoxesOn(m_objects.get(), *job, pages), jp::GrayBoxJob::Export)) {
        if (cancelled) *cancelled = true;
        return false;
    }
    const bool ok = job->exportPdf(path, pages, why, progressFunction(tr("Export to PDF"), tr("Making the pages...")), 1, protect);
    if (!ok && cancelled) *cancelled = job->wasCancelled();
    return ok;
}

QPrinter &CrunchWindow::printer()
{
    if (!m_printer) {
        const PrinterQuery gate;   // (making a printer asks the system's printer)
        m_printer = std::make_unique<QPrinter>(QPrinter::HighResolution);
    }
    return *m_printer;
}

bool CrunchWindow::exportPdf(bool wholeWorkbook, bool archival, const PdfProtection &protect, bool tags)
{
    if (!m_loaded || !m_haveCalc) {
        notice(tr("Export to PDF"), tr("The workbook is still being opened. It can be exported when it is open."));
        return false;
    }
    crunch::PrintJobOptions options = m_printChoices->job;
    options.what = wholeWorkbook ? crunch::PrintWhat::Workbook : crunch::PrintWhat::ActiveSheet;
    options.activeSheet = m_sheet;
    options.archival = archival && !protect.isSet();
    options.pdfTags = tags;
    const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
    const QString start = QDir(dir).filePath(displayName() + QStringLiteral(".pdf"));
    QString path = askForSavePath(tr("Export to PDF"), start, tr("PDF (*.pdf)"));
    if (path.isEmpty()) return false;
    if (QFileInfo(path).suffix().compare(QLatin1String("pdf"), Qt::CaseInsensitive) != 0) path += QStringLiteral(".pdf");
    QString why;
    bool cancelled = false;
    if (!exportPdfTo(path, options, QString(), &why, &cancelled, &protect)) {
        if (cancelled) {
            setStatus(tr("Export was cancelled"));
            return false;
        }
        notice(tr("Export to PDF"), tr("%1 couldn't export \"%2\".\n%3").arg(appInfo().name, QFileInfo(path).fileName(), why));
        return false;
    }
    setStatus(tr("Exported %1").arg(QFileInfo(path).fileName()));
    openPdfIfAsked(path);
    armPageBreaks();
    return true;
}

// "Open the PDF after saving": when the system won't open the file, the status bar says so (the file is saved all the same).
void CrunchWindow::openPdfIfAsked(const QString &path)
{
    if (!openPdfAfterSaving()) return;
    if (!openSavedPdf(path)) setStatus(tr("%1 is saved, but your computer would not open it.").arg(QFileInfo(path).fileName()));
}

bool CrunchWindow::printWith(const crunch::PrintChoices &c)
{
    QString why;
    // (Save as PDF is tagged for screen readers as an export is, when the Export page's choice, on unless turned off, says so)
    crunch::PrintJobOptions jobOptions = c.job;
    if (c.toFile) jobOptions.pdfTags = Settings::get().value(QStringLiteral("export/pdfTags"), true).toBool();
    if (m_calculating) {
        notice(tr("Print"), tr("The formulas are still being worked out. Print when the status bar says Ready."));
        return false;
    }
    std::unique_ptr<crunch::PrintJob> job = makePrintJob(jobOptions, &why);
    if (!job) {
        notice(tr("Print"), why);
        return false;
    }
    QVector<int> pages;
    if (c.pageRange.trimmed().isEmpty()) {
        for (int i = 0; i < job->pageCount(); ++i) pages << i;
    } else {
        pages = crunch::parsePageRange(c.pageRange, job->pageCount());
    }
    pages = crunch::pagesOfSide(pages, c.sides);
    if (pages.isEmpty()) {
        notice(tr("Print"), tr("Those page numbers are not pages of this job. The job has %1 pages.").arg(job->pageCount()));
        return false;
    }
    if (!jp::askGrayBoxes(this, grayBoxesOn(m_objects.get(), *job, pages), c.toFile ? jp::GrayBoxJob::Export : jp::GrayBoxJob::Print)) return false;
    bool ok = false;
    if (c.toFile) {
        const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
        QString path = askForSavePath(tr("Save as PDF"), QDir(dir).filePath(displayName() + QStringLiteral(".pdf")), tr("PDF (*.pdf)"));
        if (path.isEmpty()) return false;
        if (QFileInfo(path).suffix().compare(QLatin1String("pdf"), Qt::CaseInsensitive) != 0) path += QStringLiteral(".pdf");
        // (the pages are cut into sheets first, and it is the sheets that are put last first)
        const QVector<QVector<int>> fileSheets = sheetSequence(crunch::sheetGroups(pages, c.pagesPerSheet), QVector<int>(), c.reverse, false, 1, true);
        ok = job->exportPdf(path, pages, &why, progressFunction(tr("Save as PDF"), tr("Making the pages...")), c.pagesPerSheet, nullptr, &fileSheets);
        if (!ok && job->wasCancelled()) {
            setStatus(tr("Saving the PDF was cancelled"));
            return false;
        }
        if (!ok) notice(tr("Save as PDF"), tr("%1 couldn't save \"%2\".\n%3").arg(appInfo().name, QFileInfo(path).fileName(), why));
        else {
            setStatus(tr("Saved %1").arg(QFileInfo(path).fileName()));
            openPdfIfAsked(path);
        }
    } else {
        // Both sides by hand: the physical sheets are shared out, the first, third, ... then the others last first (a front with no back gets a blank sheet).
        QVector<QVector<QVector<int>>> runs;
        if (c.byHand) {
            const HandRuns<QVector<int>> shared = crunch::handSheetRuns(pages, c.pagesPerSheet);
            runs.push_back(shared.first);
            if (!shared.second.isEmpty()) runs.push_back(shared.second);
        }
        for (int k = 0; k < std::max<int>(1, runs.size()); ++k) {
            if (k > 0 && !askToTurnStack(this)) return false;
            QPrinter &p = printer();
            waitForPrinterLookup();   // (before the job's first call to the system)
            p.setDocName(displayName());
            if (!m_printerPreparer && !c.printer.isEmpty() && !printerExists(c.printer)) {
                notice(tr("Print"), tr("The printer \"%1\" is not there any more. Choose another printer.").arg(c.printer));
                return false;
            }
            useNamedPrinter(p, c.printer);
            setPrinterDuplex(&p, c.duplex);
            p.setCopyCount(std::max(1, c.copies));
            p.setCollateCopies(c.collate);
            {
                const PrinterQuery gate;
                p.setColorMode(c.job.grayscale ? QPrinter::GrayScale : QPrinter::Color);
            }
            if (m_printerPreparer) m_printerPreparer(p);
            // a printer that can't make copies is sent the pages again, in the order the copies are to come out
            const bool again = !printerMakesCopies(p);
            // (the pages are cut into sheets first, and it is the sheets that are put last first; with both sides of the paper, a front stays with its back, and each copy
            // that is sent again begins on a new sheet)
            QVector<QVector<int>> sequence;
            if (!c.byHand) sequence = sheetSequence(crunch::sheetGroups(pages, c.pagesPerSheet), QVector<int>(), c.reverse, c.duplex != QPrinter::DuplexNone, again ? c.copies : 1, c.collate);
            ok = job->printTo(&p, pages, &why, progressFunction(tr("Printing"), tr("Sending the pages...")), c.byHand ? (again ? c.copies : 1) : 1, c.collate, c.pagesPerSheet,
                              c.byHand ? &runs[k] : &sequence);
            if (!ok && job->wasCancelled()) {
                setStatus(tr("Printing was cancelled"));
                return false;
            }
            if (!ok) {
                notice(tr("Print"), tr("%1 couldn't send \"%2\" to the printer.\n%3").arg(appInfo().name, displayName(), why));
                break;
            }
            setStatus(tr("Sent %1 to the printer").arg(displayName()));
        }
        // (printing on both sides by hand with the pages chosen: the person is told what to do with the stack before the other pages are printed)
        if (ok && c.sides == crunch::PrintSides::Odd)
            notice(tr("Print"), tr("The odd pages were sent to the printer. When they are printed, turn the stack over, put it back in the paper tray, and print again with \"Even pages only\"."));
    }
    if (ok) armPageBreaks();
    return ok;
}

void CrunchWindow::armPageBreaks()
{
    m_breaksArmed = true;
    schedulePageBreaks();
}

void CrunchWindow::schedulePageBreaks()
{
    cancelPageBreaks();
    m_breaksTimer.start();
}

void CrunchWindow::cancelPageBreaks()
{
    m_breaksStepTimer.stop();
    m_breakJob.reset();
}

// Where the pages of the sheet in view begin, as lines over its cells.
void CrunchWindow::pageBreakLines(const jp::grid::SheetPrint &print, const jp::office::sheet::PageSetup &setup, std::vector<grid::GridView::PageBreakLine> *rows,
                                  std::vector<grid::GridView::PageBreakLine> *cols)
{
    // (the breaks set by hand, looked up in a set: a sheet of thousands of pages and of breaks is not searched once for each page)
    QSet<qint64> rowBreaks, colBreaks;
    if (setup.breaksAreHeld(true))
        for (const jp::office::sheet::PageBreak &b : setup.rowBreaks)
            if (b.manual) rowBreaks.insert(qint64(b.before));
    if (setup.breaksAreHeld(false))
        for (const jp::office::sheet::PageBreak &b : setup.colBreaks)
            if (b.manual) colBreaks.insert(qint64(b.before));
    for (const jp::grid::PageCut &page : print.pages) {
        if (page.area < 0 || size_t(page.area) >= print.areas.size()) continue;
        const jp::office::sheet::CellRange &area = print.areas[size_t(page.area)];
        if (page.rowBand > 0 && page.colBand == 0) rows->push_back({page.row1, qint64(area.col1), qint64(area.col2), rowBreaks.contains(page.row1)});
        if (page.colBand > 0 && page.rowBand == 0) cols->push_back({page.col1, qint64(area.row1), qint64(area.row2), colBreaks.contains(page.col1)});
    }
}

// The most work one slice of the page breaks does (see grid/axis.h: a place, a row, a band, a page each); a slice of this is a few milliseconds at most.
static constexpr qint64 kPageBreakSliceWork = 4096;

qint64 CrunchWindow::pageBreakSliceWork() { return kPageBreakSliceWork; }

void CrunchWindow::updatePageBreaks()
{
    m_breaksTimer.stop();   // (a call made now takes the place of one waiting on the timer: that one would begin the job again, and its counts, midway or after the first job had finished)
    cancelPageBreaks();
    if (!m_view) return;
    if (!m_breaksArmed || !(act(QStringLiteral("view.pageBreaks"))->isChecked() || m_viewKind != 0) || !m_loaded || !m_haveCalc || m_chartSheetShown) {
        if (m_view->hasPageBreaks()) m_view->setPageBreaks({}, {});
        if (m_view->breakView()) m_view->setBreakPages({}, {}, false, false);
        if (m_viewKind == 2 && !m_breaksArmed) dropLayoutJob();
        return;
    }
    crunch::PrintJobOptions options;
    options.what = crunch::PrintWhat::ActiveSheet;
    options.activeSheet = m_sheet;
    options.fileName = m_path.isEmpty() ? displayName() : QFileInfo(m_path).fileName();
    options.folder = m_path.isEmpty() ? QString() : QFileInfo(m_path).absolutePath();
    auto source = std::make_unique<crunch::BookPrintSource>(m_loaded.get(), &m_values, m_session ? &m_session->pages() : nullptr, m_objects.get());
    source->setViewSizes(printViewSizes());
    auto job = std::make_unique<crunch::PrintJob>(std::move(source), options);
    if (!job->beginBuild()) {
        if (m_view->hasPageBreaks()) m_view->setPageBreaks({}, {});
        if (m_view->breakView()) m_view->setBreakPages({}, {}, false, false);
        if (m_viewKind == 2) dropLayoutJob();   // (nothing on the sheet to print: no pages)
        return;
    }
    m_breakJob = std::move(job);
    m_breakBook = m_loaded.get();
    m_breakSheet = m_sheet;
    m_breakStats = PageBreakWork();
    stepPageBreaks();
}

void CrunchWindow::stepPageBreaks()
{
    if (!m_breakJob) return;
    // (the workbook or the sheet in view is not the one the job began on: its lines would be another sheet's)
    if (!m_view || !m_loaded || m_loaded.get() != m_breakBook || !m_haveCalc || m_sheet != m_breakSheet) {
        cancelPageBreaks();
        return;
    }
    jp::grid::Work work(kPageBreakSliceWork);
    const crunch::PrintJob::BuildState state = m_breakJob->buildStep(work);
    ++m_breakStats.slices;
    m_breakStats.most = std::max(m_breakStats.most, work.used);
    if (state == crunch::PrintJob::BuildState::Working) {
        m_breaksStepTimer.start();
        return;
    }
    std::unique_ptr<crunch::PrintJob> job = std::move(m_breakJob);
    std::vector<grid::GridView::PageBreakLine> rows, cols;
    if (state == crunch::PrintJob::BuildState::Done) {
        const jp::grid::SheetPrint *print = job->printOf(m_sheet);
        const jp::office::sheet::PageSetup *setup = job->setupOf(m_sheet);
        if (print && setup) pageBreakLines(*print, *setup, &rows, &cols);
        if (m_view->breakView() && print && setup) sendBreakPages(*job, *setup);
    }
    m_view->setPageBreaks(std::move(rows), std::move(cols));
    if (state == crunch::PrintJob::BuildState::Done && m_viewKind == 2 && job) takeLayoutJob(std::move(job));
}

} // namespace jp
