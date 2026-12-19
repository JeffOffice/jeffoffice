// The Print and Export pages of JeffCrunch's File screen: what to print on the left, and the pages that will come out on the right, one at a time. Every choice makes the job again (the cut
// of the pages is quick), so the preview is always of what Print will send.

#include "app/crunchfilescreen.h"

#include "app/crunchwindow.h"
#include "app/pdfprotection.h"
#include "app/filescreenparts.h"
#include "app/icons.h"
#include "app/settings.h"
#include "app/printpage.h"
#include "app/printsides.h"
#include "app/printerpapers.h"
#include "app/previewhandles.h"
#include "core/printjob.h"
#include "sheet/cellref.h"
#include "sheet/pagesetup.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPrintDialog>
#include "app/filedialogs.h"
#include <QPrinter>
#include <QPrinterInfo>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <memory>
#include <cmath>
#include <memory>

namespace jp {

static std::weak_ptr<void> gPaintClosure;
std::weak_ptr<void> printPaintClosureForTest() { return gPaintClosure; }

namespace {

// What the page keeps while it is shown: the job (made again when a choice changes), the page in the preview, and the zoom of the preview (1 shows the whole page).
struct PrintState {
    std::shared_ptr<crunch::PrintJob> job;
    int page = 0;
    double zoom = 1;
    QString why;
    // the page the handles on the preview are for: its sheet, scale, and the columns they stand at
    int handlePage = -1;
    crunch::PrintJob::PreviewGuides guides;
    // The width a column's handle has been moved from, in the sheet's own units: the width the file gave, and the printer pixels it has been moved by since (so that a key pressed again and again
    // is whole steps of those units from that width, and the keys back are the same steps the other way: the column is as it was, not as the page and its pixels make of it each time).
    struct MovedWidth {
        int sheet = -1;
        qint64 column = -1;
        double base = 0, last = 0, pixels = 0;
    } movedWidth;
};

// The preview, which says when its box changed size so the page is drawn again to fit.
class PreviewScroll : public QScrollArea {
public:
    using QScrollArea::QScrollArea;
    std::function<void()> resized;

protected:
    void resizeEvent(QResizeEvent *e) override
    {
        QScrollArea::resizeEvent(e);
        if (resized) resized();
    }
};

} // namespace

QWidget *CrunchFileScreen::buildPrint()
{
    CrunchWindow *win = m_win;
    crunch::PrintChoices &choices = win->printChoices();
    auto *w = new QWidget();
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(40, 30, 40, 30);
    h->setSpacing(24);
    auto *left = new QVBoxLayout();
    left->addWidget(heading(tr("Print"), w));
    auto *printBtn = new QPushButton(tr("Print"), w);
    printBtn->setObjectName(QStringLiteral("printButton"));
    QSpinBox *copies = makeCopiesBox(w);
    copies->setValue(std::max(1, choices.copies));
    PrintColumn column(w);
    column.top(printBtn, copies);
    // the printer (a PDF file is one more), with the system's own dialog for what a printer needs
    auto *printer = new QComboBox(w);
    printer->setObjectName(QStringLiteral("printPrinter"));
    printer->setAccessibleName(tr("Printer"));
    for (const QString &name : printerNames()) printer->addItem(name, name);
    printer->addItem(tr("Save as PDF"), QString());
    printer->setItemData(printer->count() - 1, true, Qt::UserRole + 1);
    const int wanted = choices.toFile ? printer->count() - 1 : printer->findData(choices.printer.isEmpty() ? systemDefaultPrinterName() : choices.printer);
    printer->setCurrentIndex(wanted >= 0 ? wanted : printer->count() - 1);
    followPrinterChoice(printer);
    QPushButton *settings = makePrinterPropertiesButton(w);
    auto *printerRow = new QWidget(w);
    auto *printerLine = new QHBoxLayout(printerRow);
    printerLine->setContentsMargins(0, 0, 0, 0);
    printerLine->addWidget(printer, 1);
    printerLine->addWidget(settings);
    auto *what = new QComboBox(w);
    what->setObjectName(QStringLiteral("printWhat"));
    what->setAccessibleName(tr("What to print"));
    what->addItem(tr("This sheet"), int(crunch::PrintWhat::ActiveSheet));
    what->addItem(tr("The whole workbook"), int(crunch::PrintWhat::Workbook));
    what->addItem(tr("The selected cells"), int(crunch::PrintWhat::Selection));
    what->setCurrentIndex(std::max(0, what->findData(int(choices.job.what))));
        auto *range = new QLineEdit(choices.pageRange, w);
    range->setObjectName(QStringLiteral("printRange"));
    range->setAccessibleName(tr("Pages to print"));
    range->setPlaceholderText(tr("All, or such as 1-3, 5"));
    range->setToolTip(tr("Page numbers and ranges, separated by commas."));
        auto *sides = new QComboBox(w);
    sides->setObjectName(QStringLiteral("printSides"));
    sides->setAccessibleName(tr("Which pages to print"));
    sides->addItem(tr("All pages in the range"), int(crunch::PrintSides::All));
    sides->addItem(tr("Only odd pages"), int(crunch::PrintSides::Odd));
    sides->addItem(tr("Only even pages"), int(crunch::PrintSides::Even));
    sides->setCurrentIndex(std::max(0, sides->findData(int(choices.sides))));
    sides->setToolTip(tr("To print on both sides by hand, print the odd pages, turn the stack over, put it back in the printer, and then print the even pages."));
        auto *duplex = new QComboBox(w);
    duplex->setObjectName(QStringLiteral("printDuplex"));
    fillSidesBox(duplex, true, Settings::get().value(QStringLiteral("print/sides"), int(SidesChoice::OneSide)).toInt());
        auto *perSheet = new QComboBox(w);
    perSheet->setObjectName(QStringLiteral("printPerSheet"));
    perSheet->setAccessibleName(tr("Pages on each sheet of paper"));
    for (const int n : {1, 2, 4, 6, 9, 16}) perSheet->addItem(n == 1 ? tr("1 page on a sheet") : tr("%1 pages on a sheet").arg(n), n);
    perSheet->setCurrentIndex(std::max(0, perSheet->findData(choices.pagesPerSheet)));
    perSheet->setToolTip(tr("Print several pages, made smaller, on each sheet of paper. The preview shows the sheet of paper."));
        QCheckBox *collate = makeCollateBox(w, tr("Print each copy of all the pages in turn (1, 2, 3, 1, 2, 3), not each page's copies together (1, 1, 2, 2, 3, 3)."));
    collate->setChecked(choices.collate);
        QCheckBox *reverse = makeReverseBox(w);
    reverse->setChecked(choices.reverse);
        QComboBox *orientation = makeOrientationBox(w, tr("As each sheet says"));
    orientation->setCurrentIndex(choices.job.setOrientation ? std::max(0, orientation->findData(int(choices.job.orientation))) : 0);
        auto *paper = new QComboBox(w);
    paper->setObjectName(QStringLiteral("printPaper"));
    paper->setAccessibleName(tr("Paper size"));
    paper->addItem(tr("As each sheet says"), 0);
    for (const int id : jp::office::sheet::commonPaperSizes()) paper->addItem(jp::office::sheet::paperSizeName(id), id);
    paper->setCurrentIndex(choices.job.setPaper ? std::max(0, paper->findData(choices.job.paperSize)) : 0);
        auto *scaleToPaper = new QComboBox(w);
    scaleToPaper->setObjectName(QStringLiteral("printScaleToPaper"));
    scaleToPaper->setAccessibleName(tr("Scale to paper size"));
    scaleToPaper->addItem(tr("No scaling"), 0);
    for (const int id : jp::office::sheet::commonPaperSizes()) scaleToPaper->addItem(jp::office::sheet::paperSizeName(id), id);
    scaleToPaper->setCurrentIndex(std::max(0, scaleToPaper->findData(choices.job.scaleToPaper)));
    scaleToPaper->setToolTip(tr("Make each page smaller or larger to fit the paper you choose, keeping its shape. Use it to print for a paper size your printer does not have, such as A4 on letter paper."));
        auto *margins = new QComboBox(w);
    margins->setObjectName(QStringLiteral("printMargins"));
    margins->setAccessibleName(tr("Margins"));
    margins->addItem(tr("As each sheet says"), 0);
    margins->addItem(tr("Standard"), 1);
    margins->addItem(tr("Wide"), 2);
    margins->addItem(tr("Narrow"), 3);
    {
        const auto &m = choices.job.margins;
        int at = 0;
        if (choices.job.setMargins) at = m.left == 0.7 ? 1 : m.left == 1.0 ? 2 : 3;
        margins->setCurrentIndex(at);
    }
        auto *scaling = new QComboBox(w);
    scaling->setObjectName(QStringLiteral("printScaling"));
    scaling->setAccessibleName(tr("How big the cells print"));
    scaling->addItem(tr("As each sheet says"), int(crunch::PrintScaling::AsSheet));
    scaling->addItem(tr("Full size"), int(crunch::PrintScaling::NoScaling));
    scaling->addItem(tr("The whole sheet on one page"), int(crunch::PrintScaling::FitSheet));
    scaling->addItem(tr("All the columns on one page"), int(crunch::PrintScaling::FitColumns));
    scaling->addItem(tr("All the rows on one page"), int(crunch::PrintScaling::FitRows));
    scaling->setCurrentIndex(std::max(0, scaling->findData(int(choices.job.scaling))));
        auto *ignore = new QCheckBox(tr("Ignore the print area"), w);
    ignore->setObjectName(QStringLiteral("printIgnoreArea"));
    ignore->setChecked(choices.job.ignorePrintArea);
    ignore->setToolTip(tr("Print everything that has something in it, not just the print areas the sheets have."));
        QCheckBox *gray = makeGrayscaleBox(w);
    gray->setChecked(choices.job.grayscale);
        auto *setupButton = new QPushButton(tr("Page Setup…"), w);
    setupButton->setObjectName(QStringLiteral("printPageSetup"));
    setupButton->setToolTip(tr("Margins, headers and footers, print titles, and more for the sheet you are on."));
    // the groups of the Print page (docs/design/STYLE.md)
    column.group(PrintColumn::printerHeading());
    column.wide(printerRow);
    QCheckBox *openPdf = makeOpenPdfBox(w, QStringLiteral("printOpenPdf"));
    column.checks(openPdf);
    column.group(PrintColumn::pagesHeading());
    column.pair(tr("Print"), what, tr("Pages"), range);
    column.pair(tr("Which pages"), sides, tr("Sides"), duplex);
    column.checks(collate, reverse);
    column.group(PrintColumn::layoutHeading());
    column.pair(tr("Pages on a sheet"), perSheet, tr("Scale to paper"), scaleToPaper);
    column.group(PrintColumn::paperHeading(), tr("(as each sheet says unless changed)"));
    column.pair(tr("Turned"), orientation, tr("Paper"), paper);
    column.pair(tr("Margins"), margins, tr("Size"), scaling);
    column.checks(ignore, gray);
    column.link(setupButton);
    left->addLayout(column.layout());
    auto *notes = new QLabel(w);
    notes->setObjectName(QStringLiteral("printNotes"));
    notes->setWordWrap(true);
    notes->setTextFormat(Qt::PlainText);
    notes->setMinimumWidth(260);
    left->addWidget(notes);
    left->addStretch(1);
    h->addLayout(left, 1);

    auto *right = new QVBoxLayout();
    auto *scroll = new PreviewScroll(w);
    scroll->setObjectName(QStringLiteral("printPreviewScroll"));
    scroll->setWidgetResizable(false);
    scroll->setAlignment(Qt::AlignCenter);
    scroll->setMinimumSize(320, 320);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *preview = new QLabel();
    preview->setObjectName(QStringLiteral("printPreview"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setAccessibleName(tr("Preview of the printed page"));
    scroll->setWidget(preview);
    auto *handles = new PreviewHandles(preview);
    auto *nav = new QHBoxLayout();
    auto *previous = new QToolButton(w);
    previous->setObjectName(QStringLiteral("printPrevious"));
    previous->setIcon(icon(QStringLiteral("chevron-left")));
    previous->setToolTip(tr("Previous page"));
    previous->setAccessibleName(previous->toolTip());
    auto *next = new QToolButton(w);
    next->setObjectName(QStringLiteral("printNext"));
    next->setIcon(icon(QStringLiteral("chevron-right")));
    next->setToolTip(tr("Next page"));
    next->setAccessibleName(next->toolTip());
    auto *pageLabel = new QLabel(w);
    pageLabel->setObjectName(QStringLiteral("printPage"));
    auto *zoomOut = new QToolButton(w);
    zoomOut->setObjectName(QStringLiteral("printZoomOut"));
    zoomOut->setIcon(icon(QStringLiteral("zoom-out")));
    zoomOut->setToolTip(tr("Zoom out"));
    zoomOut->setAccessibleName(zoomOut->toolTip());
    auto *zoomIn = new QToolButton(w);
    zoomIn->setObjectName(QStringLiteral("printZoomIn"));
    zoomIn->setIcon(icon(QStringLiteral("zoom-in")));
    zoomIn->setToolTip(tr("Zoom in"));
    zoomIn->setAccessibleName(zoomIn->toolTip());
    auto *fit = new QToolButton(w);
    fit->setObjectName(QStringLiteral("printFitPage"));
    fit->setIcon(icon(QStringLiteral("maximize")));
    fit->setToolTip(tr("Show the whole page"));
    fit->setAccessibleName(fit->toolTip());
    nav->addWidget(zoomOut);
    nav->addWidget(zoomIn);
    nav->addWidget(fit);
    nav->addStretch(1);
    nav->addWidget(previous);
    nav->addWidget(pageLabel);
    nav->addWidget(next);
    nav->addStretch(1);
    right->addWidget(scroll, 1);
    right->addLayout(nav);
    h->addLayout(right, 2);

    auto state = std::make_shared<PrintState>();
    // what the page's controls say, as the choices of the job
    auto read = [=]() {
        crunch::PrintChoices c;
        c.job.what = crunch::PrintWhat(what->currentData().toInt());
        c.job.ignorePrintArea = ignore->isChecked();
        c.job.grayscale = gray->isChecked();
        if (orientation->currentData().toInt() >= 0) {
            c.job.setOrientation = true;
            c.job.orientation = jp::office::sheet::PageOrientation(orientation->currentData().toInt());
        }
        if (paper->currentData().toInt() > 0) {
            c.job.setPaper = true;
            c.job.paperSize = paper->currentData().toInt();
        }
        if (margins->currentData().toInt() > 0) {
            c.job.setMargins = true;
            c.job.margins = margins->currentData().toInt() == 1 ? jp::office::sheet::PageMargins{0.7, 0.7, 0.75, 0.75, 0.3, 0.3}
                            : margins->currentData().toInt() == 2 ? jp::office::sheet::PageMargins{1, 1, 1, 1, 0.5, 0.5}
                                                                  : jp::office::sheet::PageMargins{0.25, 0.25, 0.75, 0.75, 0.3, 0.3};
        }
        c.job.scaling = crunch::PrintScaling(scaling->currentData().toInt());
        c.job.scaleToPaper = scaleToPaper->currentData().toInt();
        c.pageRange = range->text();
        c.sides = crunch::PrintSides(sides->currentData().toInt());
        c.pagesPerSheet = perSheet->currentData().toInt();
        c.copies = copies->value();
        c.collate = collate->isChecked();
        c.reverse = reverse->isChecked();
        c.toFile = printer->currentData(Qt::UserRole + 1).toBool();
        c.printer = c.toFile ? QString() : printer->currentData().toString();
        c.duplexChoice = sidesWanted(duplex);
        c.duplex = c.toFile ? QPrinter::DuplexNone : sidesDuplex(duplex);
        c.byHand = !c.toFile && sidesByHand(duplex);
        return c;
    };
    // the pages of the job in their own order
    auto forwardPages = [=]() {
        QVector<int> pages;
        if (!state->job) return pages;
        const crunch::PrintSides side = crunch::PrintSides(sides->currentData().toInt());
        if (range->text().trimmed().isEmpty()) {
            for (int i = 0; i < state->job->pageCount(); ++i) pages << i;
            return crunch::pagesOfSide(pages, side);
        }
        return crunch::pagesOfSide(crunch::parsePageRange(range->text(), state->job->pageCount()), side);
    };
    // (the last page first, except where the pages are printed on both sides by hand, which sets the order itself)
    auto backwards = [=]() { return reverse->isChecked() && !sidesByHand(duplex); };
    auto pagesToPrint = [=]() { return inPrintOrder(forwardPages(), backwards()); };
    // The preview shows a sheet of paper (a group of pages) when several pages share one or the pages are scaled to another paper; else a page.
    auto sheetMode = [=]() { return perSheet->currentData().toInt() > 1 || scaleToPaper->currentData().toInt() > 0; };
    auto groupsToPrint = [=]() {
        QVector<QVector<int>> groups;
        const QVector<int> pages = forwardPages();
        const int per = std::max(1, perSheet->currentData().toInt());
        for (int i = 0; i < pages.size(); i += per) groups.push_back(pages.mid(i, per));
        // (a sheet keeps its pages, and it is the sheets that are put last first)
        if (backwards()) std::reverse(groups.begin(), groups.end());
        return groups;
    };
    // (pictures in the header are made on a worker: the page is drawn at once without them, and again when they are ready)
    auto paintSelf = std::make_shared<std::function<void()>>();
    gPaintClosure = paintSelf;
    auto paint = [=]() { (*paintSelf)(); };
    // (the closure holds itself weakly: held by itself it would never be freed)
    *paintSelf = [=, weakSelf = std::weak_ptr<std::function<void()>>(paintSelf)]() {
        const QVector<int> pages = pagesToPrint();
        if (!state->job || pages.isEmpty()) {
            handles->clear();
            state->handlePage = -1;
            preview->clear();
            preview->resize(scroll->viewport()->size());
            return;
        }
        const bool sheets = sheetMode();
        const QVector<QVector<int>> groups = sheets ? groupsToPrint() : QVector<QVector<int>>();
        state->page = std::clamp(state->page, 0, int(sheets ? groups.size() : pages.size()) - 1);
        const int index = sheets ? groups[state->page].first() : pages[state->page];
        const QSizeF paperSize = sheets ? state->job->sheetFor(groups[state->page], std::max(1, perSheet->currentData().toInt())) : state->job->pageSize(index);
        const qreal dpr = preview->devicePixelRatioF();
        const QSize room = scroll->viewport()->size() - QSize(24, 24);
        const double fitScale = std::min(double(std::max(80, room.width())) / paperSize.width(), double(std::max(80, room.height())) / paperSize.height());
        const double scale = fitScale * state->zoom;
        const int widthPx = std::max(1, int(std::lround(paperSize.width() * scale * dpr)));
        QImage img = sheets ? state->job->previewSheet(groups[state->page], std::max(1, perSheet->currentData().toInt()), widthPx) : state->job->preview(index, widthPx);
        img.setDevicePixelRatio(img.isNull() ? dpr : double(img.width()) / (paperSize.width() * scale));   // (fewer pixels than asked for, past the budget: the same size on the screen)
        const QSize box(int(std::ceil(paperSize.width() * scale)) + 16, int(std::ceil(paperSize.height() * scale)) + 18);
        preview->setPixmap(paperPixmap(img, box, dpr));
        preview->resize(box.expandedTo(scroll->viewport()->size()));
        // (the margins and the columns can be dragged on a page; on a sheet of several pages, or of pages scaled to other paper, they are not the page's)
        bool handled = false;
        if (!sheets && state->job->guidesOf(index, &state->guides)) {
            handled = true;
            state->handlePage = index;
            const QPoint origin((preview->width() - box.width()) / 2, (preview->height() - box.height()) / 2);
            const QSizeF shown(paperSize.width() * scale, paperSize.height() * scale);
            const QRectF page(QPointF(origin) + QPointF((box.width() - shown.width()) / 2.0, (box.height() - shown.height()) / 2.0 - 2), shown);
            std::vector<PreviewHandles::Spec> specs;
            const jp::office::sheet::PageSetup *setup = state->job->setupOfPage(index);
            const double room = 36;   // (the margins keep half an inch of the page between them)
            if (setup && !state->job->marginsChosen()) {
                const auto &m = setup->margins;
                const double w = paperSize.width(), h = paperSize.height();
                // (each is named for which margin it is and how much it is, in the program's units: that is what is said when it is moved, too)
                auto margin = [&](PreviewHandles::Kind kind, double at, double from, double to, double lowest, double highest, const QString &name, double inches) {
                    const QString words = name.arg(Settings::get().format(inches * 72, 2));
                    specs.push_back({kind, 0, at, from, to, lowest, highest, words, words});
                };
                margin(PreviewHandles::Kind::MarginLeft, m.left * 72, 0, h, 0, w - m.right * 72 - room, tr("Left margin, %1"), m.left);
                margin(PreviewHandles::Kind::MarginRight, w - m.right * 72, 0, h, m.left * 72 + room, w, tr("Right margin, %1"), m.right);
                margin(PreviewHandles::Kind::MarginTop, m.top * 72, 0, w, 0, h - m.bottom * 72 - room, tr("Top margin, %1"), m.top);
                margin(PreviewHandles::Kind::MarginBottom, h - m.bottom * 72, 0, w, m.top * 72 + room, h, tr("Bottom margin, %1"), m.bottom);
            }
            // (a column's handle is at its far edge: its right, or its left on a page that is mirrored, where dragging it away from the column makes the column wider)
            const bool mirrored = state->guides.rightToLeft;
            const int columnCount = int(state->guides.columns.size());
            int place = 0;
            for (const auto &edge : state->guides.columns) {
                const QString letter = jp::office::sheet::columnName(quint32(edge.col));
                specs.push_back({PreviewHandles::Kind::ColumnRight, edge.col, mirrored ? edge.left : edge.right, state->guides.cells.top(), state->guides.cells.bottom(), mirrored ? 0.0 : edge.left + 3,
                                 mirrored ? edge.right - 3 : paperSize.width(), tr("Width of column %1, %2 of %3").arg(letter).arg(++place).arg(columnCount),
                                 tr("Column %1 is %2 wide").arg(letter, Settings::get().format(edge.right - edge.left, 2))});
            }
            handles->place(page, paperSize, specs);
        }
        if (!handled) {
            handles->clear();
            state->handlePage = -1;
        }
        if (state->job->lastPaintMissedPictures()) QTimer::singleShot(60, preview, [weakSelf] {
            if (const auto again = weakSelf.lock()) (*again)();
        });
    };
    auto words = [=]() {
        const QVector<int> pages = pagesToPrint();
        const bool bad = !range->text().trimmed().isEmpty() && pages.isEmpty() && state->job;
        range->setStyleSheet(bad ? QStringLiteral("QLineEdit { border: 1px solid #c42b1c; }") : QString());
        QStringList lines;
        if (!state->job) {
            pageLabel->setText(tr("Nothing to print"));
            lines << state->why;
        } else if (bad) {
            pageLabel->setText(tr("Enter page numbers, such as 1-3, 5."));
        } else {
            if (sheetMode()) {
                const QVector<QVector<int>> groups = groupsToPrint();
                const int at = std::clamp(state->page, 0, int(groups.size()) - 1);
                pageLabel->setText(tr("Sheet %1 of %2").arg(at + 1).arg(groups.size()));
            } else {
                pageLabel->setText(tr("Page %1 of %2").arg(pages[state->page] + 1).arg(state->job->pageCount()));
            }
            lines << state->job->messages();
            const int sheet = state->job->sheetOf(sheetMode() ? groupsToPrint().value(std::clamp(state->page, 0, int(groupsToPrint().size()) - 1)).value(0) : pages[state->page]);
            if (const jp::grid::SheetPrint *p = state->job->printOf(sheet)) {
                if (p->scalePercent < 50) lines << tr("The cells are printed at %1% of full size, so the letters are small.").arg(p->scalePercent);
            }
        }
        notes->setText(lines.join(QLatin1Char('\n')));
        previous->setEnabled(state->job && state->page > 0);
        next->setEnabled(state->job && state->page + 1 < (sheetMode() ? groupsToPrint().size() : pages.size()));
        printBtn->setEnabled(state->job && !pages.isEmpty());
        collate->setEnabled(copies->value() > 1);
        zoomOut->setEnabled(state->job && state->zoom > 1.01);
    };
    // the job is made again when a choice changes: the pages, the numbers, and what is in the preview all follow
    auto rebuild = [=](bool keepPage = false) {
        const int at = state->page;
        crunch::PrintChoices c = read();
        QString why;
        state->job = win->makePrintJob(c.job, &why);
        if (state->job) {
            state->job->setAsyncPictures(true);
            state->job->prefetchPictures();
        }
        state->why = why;
        state->page = keepPage ? at : 0;
        words();
        paint();
        words();   // (a job tells of what it could not do while it is drawn: gray pages with no room for them, say)
    };
    // a margin or a column moved on the preview: one step of Undo, and the pages are made again from the sheet as it is now
    handles->moved = [=](PreviewHandles::Kind kind, qint64 column, double points) {
        if (!state->job || state->handlePage < 0) return;
        const jp::office::sheet::PageSetup *setup = state->job->setupOfPage(state->handlePage);
        const crunch::PrintJob::PreviewGuides guides = state->guides;
        const QSizeF paper = state->job->pageSize(state->handlePage);
        if (kind == PreviewHandles::Kind::ColumnRight) {
            for (const auto &edge : guides.columns) {
                if (edge.col != column) continue;
                // (how much wider the column is to be, in the page's points: the handle was at the column's far edge)
                const double wider = guides.rightToLeft ? edge.left - points : points - edge.right;
                double chars = 0;
                const double fileWidth = state->job->columnFileWidth(guides.sheet, column);
                if (fileWidth > 0) {
                    // (the width the file gives, moved by steps of the sheet's units: the same steps the other way give the same width back, to the digit)
                    auto &moved = state->movedWidth;
                    if (moved.sheet != guides.sheet || moved.column != column || std::abs(moved.last - fileWidth) > 1e-3) moved = {guides.sheet, column, fileWidth, fileWidth, 0};
                    moved.pixels += crunch::PrintJob::printerPixelsFor(guides.scalePercent, wider);
                    chars = std::abs(moved.pixels) < 1e-9 ? moved.base : state->job->fileWidthAtOffset(guides.sheet, moved.base, moved.pixels);
                    moved.last = chars;
                } else {
                    chars = state->job->fileWidthForPoints(guides.sheet, guides.scalePercent, guides.rightToLeft ? edge.right - points : points - edge.left);
                }
                if (chars > 0) win->changeColumnWidthFromPreview(guides.sheet, quint32(column), chars);
            }
        } else if (setup) {
            jp::office::sheet::PageMargins m = setup->margins;
            auto inches = [](double pts) { return std::max(0.0, std::round(pts / 72.0 * 100.0) / 100.0); };
            if (kind == PreviewHandles::Kind::MarginLeft) m.left = inches(points);
            else if (kind == PreviewHandles::Kind::MarginRight) m.right = inches(paper.width() - points);
            else if (kind == PreviewHandles::Kind::MarginTop) m.top = inches(points);
            else m.bottom = inches(paper.height() - points);
            win->changeMarginsFromPreview(guides.sheet, m);
        }
        rebuild(true);
    };
    auto choose = [=]() {
        win->printChoices() = read();
        rebuild();
    };
    for (QComboBox *box : {what, orientation, paper, margins, scaling, scaleToPaper}) connect(box, &QComboBox::currentIndexChanged, w, [=] { choose(); });
    connect(ignore, &QCheckBox::toggled, w, [=] { choose(); });
    connect(gray, &QCheckBox::toggled, w, [=] { choose(); });
    connect(reverse, &QCheckBox::toggled, w, [=] {
        win->printChoices() = read();
        state->page = 0;
        words();
        paint();
    });
    connect(range, &QLineEdit::textChanged, w, [=] {
        win->printChoices() = read();
        state->page = 0;
        words();
        paint();
    });
    connect(sides, &QComboBox::currentIndexChanged, w, [=] {
        win->printChoices() = read();
        state->page = 0;
        words();
        paint();
    });
    connect(copies, &QSpinBox::valueChanged, w, [=] {
        win->printChoices() = read();
        words();
    });
    connect(collate, &QCheckBox::toggled, w, [=] { win->printChoices() = read(); });
    connect(perSheet, &QComboBox::currentIndexChanged, w, [=] {
        win->printChoices() = read();
        state->page = 0;
        words();
        paint();
    });
    // (a printer that can't print on both sides, and a PDF file that has no sides, turn the choice off)
    auto fitSides = [=]() {
        const bool toFile = printer->currentData(Qt::UserRole + 1).toBool();
        updateSidesBox(duplex, toFile ? QString() : printer->currentData().toString(), toFile);
        updatePrinterPropertiesButton(settings, printer);
        openPdf->setVisible(toFile);
    };
    fitSides();
    connect(printer, &QComboBox::currentIndexChanged, w, [=] {
        fitSides();
        win->printChoices() = read();
    });
    connect(duplex, &QComboBox::currentIndexChanged, w, [=] {
        Settings::get().setValue(QStringLiteral("print/sides"), sidesWanted(duplex));
        reverse->setEnabled(!sidesByHand(duplex));
        win->printChoices() = read();
        state->page = 0;
        words();
        paint();
    });
    connect(previous, &QToolButton::clicked, w, [=] {
        --state->page;
        words();
        paint();
    });
    connect(next, &QToolButton::clicked, w, [=] {
        ++state->page;
        words();
        paint();
    });
    connect(zoomIn, &QToolButton::clicked, w, [=] {
        state->zoom = std::min(6.0, state->zoom * 1.25);
        words();
        paint();
    });
    connect(zoomOut, &QToolButton::clicked, w, [=] {
        state->zoom = std::max(1.0, state->zoom / 1.25);
        words();
        paint();
    });
    connect(fit, &QToolButton::clicked, w, [=] {
        state->zoom = 1;
        words();
        paint();
    });
    connect(settings, &QPushButton::clicked, this, [=] {
        PrinterControls controls;
        controls.printer = printer;
        controls.copies = copies;
        controls.collate = collate;
        controls.gray = gray;
        showPrinterProperties(this, win->printer(), controls);
    });
    connect(setupButton, &QPushButton::clicked, this, [=] {
        win->pageSetupDialog(0);
        rebuild();
    });
    connect(printBtn, &QPushButton::clicked, this, [=] {
        if (win->printWith(read())) Q_EMIT closeRequested();
    });
    rebuild();
    // the preview is drawn once the box has its size, and again when that changes
    auto *redraw = new QTimer(w);
    redraw->setSingleShot(true);
    redraw->setInterval(30);
    connect(redraw, &QTimer::timeout, w, paint);
    scroll->resized = [redraw] { redraw->start(); };
    QTimer::singleShot(0, w, paint);
    win->armPageBreaks();
    return w;
}

QWidget *CrunchFileScreen::buildExport()
{
    auto *w = new QWidget();
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(40, 30, 40, 30);
    v->addWidget(heading(tr("Export"), w));
    v->setSpacing(10);
    // A password for the next PDF, the one export only; PDF/A is not offered with it (that standard forbids a password).
    auto *protect = new PdfProtectionRow(w);
    v->addWidget(protect);
    // The choice for every PDF made here (the three PDF cards): kept for the next time.
    auto *tags = new QCheckBox(tr("Add document structure tags for accessibility to every PDF"), w);
    tags->setObjectName(QStringLiteral("exportPdfTags"));
    tags->setChecked(Settings::get().value(QStringLiteral("export/pdfTags"), true).toBool());
    tags->setToolTip(tr("Tags the cells of each sheet as a table, so that a screen reader reads the PDF row by row."));
    connect(tags, &QCheckBox::toggled, w, [](bool on) { Settings::get().setValue(QStringLiteral("export/pdfTags"), on); });
    v->addWidget(tags);
    // (the same choice as on the Print page: kept for the next time)
    v->addWidget(makeOpenPdfBox(w, QStringLiteral("exportOpenPdf")));
    auto *sheet = new ActionCard(QStringLiteral("file-output"), tr("Export this sheet to PDF"), tr("The pages of the sheet you are on, as a PDF that looks the same everywhere."), w);
    sheet->setObjectName(QStringLiteral("exportSheetPdf"));
    connect(sheet, &QAbstractButton::clicked, this, [this, protect, tags] {
        PdfProtection chosen = protect->protection();
        const bool done = m_win->exportPdf(false, false, chosen, tags->isChecked());
        chosen.wipe();
        // (the password is forgotten once the PDF is made; after a cancelled save or an error it stays for the next try)
        if (done) {
            protect->clear();
            Q_EMIT closeRequested();
        }
    });
    v->addWidget(sheet);
    auto *book = new ActionCard(QStringLiteral("file-output"), tr("Export the whole workbook to PDF"), tr("Every sheet that is shown, one after the other, in one PDF."), w);
    book->setObjectName(QStringLiteral("exportBookPdf"));
    connect(book, &QAbstractButton::clicked, this, [this, protect, tags] {
        PdfProtection chosen = protect->protection();
        const bool done = m_win->exportPdf(true, false, chosen, tags->isChecked());
        chosen.wipe();
        if (done) {
            protect->clear();
            Q_EMIT closeRequested();
        }
    });
    v->addWidget(book);
    auto *archive = new ActionCard(QStringLiteral("file-output"), tr("Export the whole workbook as PDF/A"), tr("A PDF in the form made for keeping for years, with every font inside the file."), w);
    archive->setObjectName(QStringLiteral("exportBookPdfA"));
    connect(archive, &QAbstractButton::clicked, this, [this, tags] {
        if (m_win->exportPdf(true, true, PdfProtection(), tags->isChecked())) Q_EMIT closeRequested();
    });
    v->addWidget(archive);
    protect->forbiddenBy({archive}, tr("PDF/A is turned off, because a PDF with a password can't be a PDF/A file."));
    auto *mail = new ActionCard(QStringLiteral("mail"), tr("Make an Email"), tr("A message file with the workbook, or a PDF of it, in it. Open it in your email program, add who it is for, and send it."), w);
    mail->setObjectName(QStringLiteral("exportEmail"));
    connect(mail, &QAbstractButton::clicked, this, [this, protect] {
        PdfProtection chosen = protect->protection();
        const bool done = m_win->exportEmailAsk(chosen);
        chosen.wipe();
        if (done) {
            protect->clear();
            Q_EMIT closeRequested();
        }
    });
    v->addWidget(mail);
    // Pack and Go: the file with its fonts and linked files (libs/shell/app/packandgo.h).
    addPackAndGoCards(v, w, [this](bool toFolder) {
        if (m_win->packAndGo(toFolder)) Q_EMIT closeRequested();
    });
    v->addStretch(1);
    return w;
}

} // namespace jp
