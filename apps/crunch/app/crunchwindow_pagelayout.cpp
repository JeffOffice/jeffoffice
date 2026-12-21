// The Page Layout view: the sheet shown as the pages it prints on, one below the other, with their margins, rulers, and the header and footer in the margins. The cells stay editable (a click
// chooses a cell, typing and F2 and a double click edit it, in a strip over the cell on its page), and a click on a part of a header or footer opens a strip to type its words, with the
// Header and Footer tab of the ribbon to put in the page number, the date, a picture, and the rest. The window keeps the job of the sheet's pages to draw them; the sliced work that cuts
// them is the page lines' (crunchwindow_print.cpp).

#include "app/uistyle.h"
#include "app/crunchwindow.h"

#include "app/pagesetupdialog.h"
#include "app/settings.h"
#include "app/widgets.h"
#include "app/plaintext.h"
#include "app/ribbon.h"
#include "sheetedit/editsession.h"
#include "core/pagenumbers.h"
#include "core/printjob.h"
#include "grid/gridview.h"
#include "grid/pagelayoutview.h"
#include "sheet/headerfooter.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFileDialog>
#include <QFocusEvent>
#include <QLabel>
#include <QSlider>
#include <QSpinBox>
#include <QKeyEvent>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace jp {

using jp::office::sheet::HeaderFooter;
using jp::office::sheet::PageSetup;

namespace {

// The strip a part of a header or footer is typed in: Escape gives it up, Ctrl and Enter finish it, and so does going to something else (a window of another program, or a menu, does not).
class ZoneEditor : public QPlainTextEdit {
public:
    using QPlainTextEdit::QPlainTextEdit;
    std::function<void(bool)> done;

protected:
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Escape) {
            if (done) done(false);
            return;
        }
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && (e->modifiers() & Qt::ControlModifier)) {
            if (done) done(true);
            return;
        }
        QPlainTextEdit::keyPressEvent(e);
    }
    void focusOutEvent(QFocusEvent *e) override
    {
        QPlainTextEdit::focusOutEvent(e);
        if (e->reason() == Qt::ActiveWindowFocusReason || e->reason() == Qt::PopupFocusReason) return;
        if (done) done(true);
    }
};

// The pages of a job, for the view.
class JobPages : public grid::PageLayoutSource {
public:
    JobPages(std::shared_ptr<crunch::PrintJob> job, int sheet) : m_job(std::move(job)), m_sheet(sheet) {}
    int pageCount() const override { return m_job->pageCount(); }
    QSizeF pageSize(int page) const override { return m_job->pageSize(page); }
    QRectF headerBand(int page) const override
    {
        const QRectF s = side(page);
        return QRectF(s.left(), 0, s.width(), m_job->paperOf(page).top);
    }
    QRectF footerBand(int page) const override
    {
        const QRectF s = side(page);
        const jp::grid::PaperBox box = m_job->paperOf(page);
        return QRectF(s.left(), box.height - box.bottom, s.width(), box.bottom);
    }
    void paintPage(QPainter *painter, int page) override { m_job->paint(painter, page); }
    bool cellRect(int page, qint64 row, qint64 col, QRectF *rect) override { return m_job->cellRect(page, row, col, rect); }
    bool cellAt(int page, const QPointF &point, qint64 *row, qint64 *col) override { return m_job->cellAt(page, point, row, col); }
    bool rangeRect(int page, const grid::GridRange &r, QRectF *rect) override { return m_job->rangeRect(page, r.row1, r.col1, r.row2, r.col2, rect); }
    int pageOfCell(qint64 row, qint64 col) override { return m_job->pageOfCell(m_sheet, row, col); }
    bool picturesPending() const override { return m_job->picturesPending(); }
    bool lastPageMissedPictures() const override { return m_job->lastPaintMissedPictures(); }
    crunch::PrintJob *job() const { return m_job.get(); }

private:
    // Where the header and footer sit across the paper: between the margins, or (when they are not lined up with them) from a quarter inch in.
    QRectF side(int page) const
    {
        const jp::grid::PaperBox box = m_job->paperOf(page);
        const PageSetup *setup = m_job->setupOfPage(page);
        const bool aligned = !setup || setup->headerFooter.alignWithMargins;
        const double left = aligned ? box.left : std::min(box.left, 18.0), right = aligned ? box.right : std::min(box.right, 18.0);
        return QRectF(left, 0, std::max(1.0, box.width - left - right), 0);
    }
    std::shared_ptr<crunch::PrintJob> m_job;
    int m_sheet;
};

} // namespace

void CrunchWindow::createPageLayoutActions()
{
    QAction *layout = mk(QStringLiteral("view.pageLayout"), tr("Page Layout"), QStringLiteral("file-text"), QKeySequence(), [this] { setViewKind(2); }, true);
    if (QAction *normal = act(QStringLiteral("view.normal")); normal && normal->actionGroup()) normal->actionGroup()->addAction(layout);
    m_opsActions << QStringLiteral("view.pageLayout");
    mk(QStringLiteral("insert.headerFooter"), tr("Header and Footer"), QStringLiteral("layout-panel-top"), QKeySequence(), [this] { openHeaderToType(); });
    m_opsActions << QStringLiteral("insert.headerFooter");
    // the Header and Footer tab: what is put in the part being typed in, and the choices that are the whole header's
    struct Code {
        const char *id, *text, *icon, *code;
    };
    static const Code codes[] = {{"hf.pageNumber", QT_TR_NOOP("This Page's Number"), "hash", "&P"}, {"hf.pageCount", QT_TR_NOOP("Pages in All"), "files", "&N"},
                                 {"hf.date", QT_TR_NOOP("Date Printed"), "calendar", "&D"},  {"hf.time", QT_TR_NOOP("Time Printed"), "clock", "&T"},
                                 {"hf.filePath", QT_TR_NOOP("Folder"), "folder", "&Z"},   {"hf.fileName", QT_TR_NOOP("Workbook File"), "file-text", "&F"},
                                 {"hf.sheetName", QT_TR_NOOP("Sheet's Name"), "table-2", "&A"}};
    for (const Code &c : codes) {
        const QString code = QString::fromLatin1(c.code);
        mk(QString::fromLatin1(c.id), tr(c.text), QString::fromLatin1(c.icon), QKeySequence(), [this, code] { insertHeaderCode(code); });
    }
    // the gridlines and headings the sheet shows are shown on the pages too (and not printed)
    auto marks = [this] {
        if (!m_layoutPages || !m_pageView) return;
        static_cast<JobPages *>(m_layoutPages.get())->job()->setScreenMarks(act(QStringLiteral("view.gridlines"))->isChecked(), act(QStringLiteral("view.headings"))->isChecked());
        m_pageView->contentsChanged();
    };
    connect(act(QStringLiteral("view.gridlines")), &QAction::toggled, this, marks);
    connect(act(QStringLiteral("view.headings")), &QAction::toggled, this, marks);
    // the galleries of ready forms for the header and the footer: three parts each (left, middle, right), written as the sheet's header or footer
    struct Form {
        const char *key, *text, *left, *center, *right;
    };
    static const Form forms[] = {{"none", QT_TR_NOOP("(none)"), "", "", ""},
                                 {"page", QT_TR_NOOP("Page 1"), "", "Page &P", ""},
                                 {"pageOf", QT_TR_NOOP("Page 1 of ?"), "", "Page &P of &N", ""},
                                 {"sheet", QT_TR_NOOP("Sheet Name"), "", "&A", ""},
                                 {"file", QT_TR_NOOP("File Name"), "", "&F", ""},
                                 {"sheetPage", QT_TR_NOOP("Sheet Name, Page 1"), "&A", "", "Page &P"},
                                 {"filePageOf", QT_TR_NOOP("File Name, Page 1 of ?"), "&F", "", "Page &P of &N"},
                                 {"dateSheetPage", QT_TR_NOOP("Date, Sheet Name, Page 1"), "&D", "&A", "Page &P"}};
    for (const bool header : {true, false})
        for (const Form &f : forms) {
            const QString left = QString::fromLatin1(f.left), center = QString::fromLatin1(f.center), right = QString::fromLatin1(f.right);
            const QString id = QStringLiteral("hf.") + (header ? QStringLiteral("header.") : QStringLiteral("footer.")) + QString::fromLatin1(f.key);
            mk(id, tr(f.text), QString(), QKeySequence(), [this, header, left, center, right] { applyHeaderForm(header, jp::office::sheet::composeHeaderFooter(left, center, right)); });
            m_opsActions << id;
        }
    mk(QStringLiteral("hf.goHeader"), tr("Go to Header"), QStringLiteral("panel-top"), QKeySequence(), [this] { goToHeaderOrFooter(true); });
    mk(QStringLiteral("hf.goFooter"), tr("Go to Footer"), QStringLiteral("panel-bottom"), QKeySequence(), [this] { goToHeaderOrFooter(false); });
    m_opsActions << QStringLiteral("hf.goHeader") << QStringLiteral("hf.goFooter");
    mk(QStringLiteral("hf.pageNumberFormat"), tr("Format Page Numbers…"), QStringLiteral("list-ordered"), QKeySequence(), [this] { pageSetupDialog(0); });
    mk(QStringLiteral("hf.pageNumberRemove"), tr("Remove Page Numbers"), QStringLiteral("eraser"), QKeySequence(), [this] { removePageNumbers(); });
    m_opsActions << QStringLiteral("hf.pageNumberFormat") << QStringLiteral("hf.pageNumberRemove");
    mk(QStringLiteral("hf.picture"), tr("Add Picture"), QStringLiteral("image"), QKeySequence(), [this] { insertHeaderPicture(); });
    mk(QStringLiteral("hf.formatPicture"), tr("Format Picture…"), QStringLiteral("image"), QKeySequence(), [this] { formatHeaderPicture(); });
    auto flag = [this](const QString &id, const QString &text, const QString &undo, bool HeaderFooter::*member) {
        mk(id, text, QString(), QKeySequence(), [this, id, undo, member] {
            const bool on = act(id)->isChecked();
            changePage(undo, [member, on](PageSetup *s) { s->headerFooter.*member = on; });
        }, true);
        m_opsActions << id;
    };
    flag(QStringLiteral("hf.differentFirst"), tr("First Page on Its Own"), tr("Header and footer of the first page"), &HeaderFooter::differentFirst);
    flag(QStringLiteral("hf.differentOddEven"), tr("Odd and Even on Their Own"), tr("Header and footer of odd and even pages"), &HeaderFooter::differentOddEven);
    flag(QStringLiteral("hf.scaleWithDoc"), tr("Grow with the Cells"), tr("Header and footer size"), &HeaderFooter::scaleWithDoc);
    flag(QStringLiteral("hf.alignWithMargins"), tr("Line Up with Margins"), tr("Header and footer alignment"), &HeaderFooter::alignWithMargins);
}

// The view of the pages is made with the window, hidden until the view is chosen.
void CrunchWindow::buildPageLayoutView(QWidget *parent, QVBoxLayout *into)
{
    m_pageView = new grid::PageLayoutView(parent);
    m_pageView->setObjectName(QStringLiteral("pageLayoutView"));
    m_pageView->setAccessibleName(tr("Pages"));
    m_pageView->setAccessibleDescription(tr("The sheet as the pages it prints on. Click a cell to choose it; click the top or bottom margin of a page to type its header or footer."));
    m_pageView->setMetric(jp::defaultUnit(QLocale()) != jp::Unit::Inch);
    m_pageView->hide();
    into->addWidget(m_pageView, 1);
    connect(m_pageView, &grid::PageLayoutView::cellPressed, this, [this](int, qint64 row, qint64 col, Qt::KeyboardModifiers mods) {
        if (!commitEdit(CellEditor::Way::Stay)) return;
        endZoneEdit(true);
        const grid::Selection &sel = m_view->selection();
        if (mods & Qt::ShiftModifier) {
            m_view->selectRange(std::min<qint64>(sel.activeRow, row), std::min<qint64>(sel.activeCol, col), std::max<qint64>(sel.activeRow, row), std::max<qint64>(sel.activeCol, col));
        } else {
            m_pressRow = row;
            m_pressCol = col;
            m_view->selectCell(row, col);
        }
    });
    connect(m_pageView, &grid::PageLayoutView::cellDragged, this, [this](int, qint64 row, qint64 col) {
        m_view->selectRange(std::min(m_pressRow, row), std::min(m_pressCol, col), std::max(m_pressRow, row), std::max(m_pressCol, col));
    });
    connect(m_pageView, &grid::PageLayoutView::cellReleased, this, [this] { Q_EMIT m_view->selectionSettled(); });
    connect(m_pageView, &grid::PageLayoutView::cellDoubleClicked, this, [this](int, qint64 row, qint64 col) {
        if (!commitEdit(CellEditor::Way::Stay)) return;
        m_view->selectCell(row, col);
        Q_EMIT m_view->editRequested();
    });
    connect(m_pageView, &grid::PageLayoutView::zoneClicked, this, &CrunchWindow::zoneClicked);
    // the keys are the cells': the grid, hidden behind, does what they say
    connect(m_pageView, &grid::PageLayoutView::keyPressed, this, [this](QKeyEvent *e) {
        QCoreApplication::sendEvent(m_view, e);
    });
    connect(m_pageView, &grid::PageLayoutView::viewChanged, this, [this] { placeEditor(); });
    connect(m_pageView, &grid::PageLayoutView::zoomChanged, this, [this](double z) {
        placeEditor();
        m_zoomLabel->setText(QStringLiteral("%1%").arg(std::lround(z * 100)));
        const QSignalBlocker block(m_zoomSlider);
        m_zoomSlider->setValue(int(std::lround(std::log(z) / std::log(1.05))));
        if (m_viewKind == 2 && m_session && m_sheet >= 0) m_session->setSheetView(m_sheet, 2, int(std::lround(z * 100)));
    });
    connect(m_view, &grid::GridView::selectionChanged, this, [this] { syncPageViewSelection(); });
}

double CrunchWindow::viewZoom() const { return m_viewKind == 2 && m_pageView ? m_pageView->zoom() : m_view->zoom(); }

void CrunchWindow::setViewZoom(double zoom)
{
    if (m_viewKind == 2 && m_pageView) m_pageView->setZoom(zoom);
    else m_view->setZoom(zoom);
}

// A zoom typed as a percent: the slider moves in steps of its own, and the menu has only a few.
void CrunchWindow::showZoomDialog()
{
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("zoomDialog"));
    dlg.setWindowTitle(tr("Zoom"));
    auto *form = new QFormLayout(&dlg);
    auto *percent = new QSpinBox(&dlg);
    percent->setObjectName(QStringLiteral("percent"));
    percent->setRange(int(std::lround(grid::GridLayout::kMinZoom * 100)), int(std::lround(grid::GridLayout::kMaxZoom * 100)));
    percent->setSuffix(QStringLiteral("%"));
    const int now = int(std::lround(viewZoom() * 100));
    percent->setValue(now);
    form->addRow(tr("Percent:"), percent);
    percent->setAccessibleName(fieldName(tr("Percent:")));
    auto *buttons = new ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    percent->setFocus();
    percent->selectAll();
    if (dlg.exec() == QDialog::Accepted && percent->value() != now) setViewZoom(percent->value() / 100.0);
}

void CrunchWindow::syncPageViewSelection()
{
    if (m_viewKind != 2 || !m_pageView) return;
    const grid::Selection &sel = m_view->selection();
    m_pageView->setSelection(sel.range, sel.activeRow, sel.activeCol);
    if (sel.activeRow >= 0) m_pageView->ensureCellVisible(sel.activeRow, sel.activeCol);
    placeEditor();
}

// The pages are shown (or not): the view takes the grid's place, the strip for a cell is over the pages, and the keys the view gets go to the grid.
void CrunchWindow::showPageLayout(bool on)
{
    if (!m_pageView) return;
    if (on == m_pageView->isVisible()) return;
    endZoneEdit(true);
    m_view->setVisible(!on);
    m_pageView->setVisible(on);
    m_view->setFocusProxy(on ? m_pageView : nullptr);
    m_cellEditor->setParent(on ? m_pageView->viewport() : m_view->viewport());
    m_cellEditor->hide();
    if (m_ribbon) m_ribbon->setContextVisible(QStringLiteral("Header and Footer"), false);
    refreshOutline(true);   // (the margins of the outline are the grid's, not the pages')
    if (on) {
        syncPageViewSelection();
        m_pageView->setFocus(Qt::OtherFocusReason);
    } else {
        dropLayoutJob();
        m_view->setFocus(Qt::OtherFocusReason);
    }
    if (m_edit.active) placeEditor();
}

void CrunchWindow::dropLayoutJob()
{
    if (m_pageView) m_pageView->setSource(nullptr);
    m_layoutPages.reset();
    m_layoutJob.reset();
    m_layoutSheet = -1;
}

// The job that cut the sheet in view into pages is the view's to draw them from; the one before it is let go of once the view has the new.
void CrunchWindow::takeLayoutJob(std::unique_ptr<crunch::PrintJob> job)
{
    if (!m_pageView || !job) return;
    std::shared_ptr<crunch::PrintJob> shared(std::move(job));
    auto pages = std::make_shared<JobPages>(shared, m_sheet);
    shared->setAsyncPictures(true);
    shared->setScreenMarks(act(QStringLiteral("view.gridlines"))->isChecked(), act(QStringLiteral("view.headings"))->isChecked());
    shared->prefetchPictures();
    m_pageView->setSource(pages.get());
    m_layoutPages = pages;
    m_layoutJob = shared;
    m_layoutSheet = m_sheet;
    syncPageViewSelection();
    if (m_headerWanted) QTimer::singleShot(0, this, [this] { openHeaderToType(); });
}

// Insert > Header & Footer: the pages are shown (when they are not), and the middle of the first page's header is opened to type in.
void CrunchWindow::openHeaderToType()
{
    if (!m_session || !m_loaded || m_sheet < 0) return;
    if (m_viewKind != 2) setViewKind(2);
    if (m_viewKind != 2) return;
    if (!m_layoutPages) {
        m_headerWanted = true;   // (the pages are cut in the background: it is opened once they are)
        return;
    }
    m_headerWanted = false;
    m_pageView->verticalScrollBar()->setValue(0);
    zoneClicked(0, true, 1);
}

// ---- the header and footer, typed in place

void CrunchWindow::zoneClicked(int page, bool header, int zone)
{
    if (m_viewKind != 2 || !m_session || !m_layoutPages || !commitEdit(CellEditor::Way::Stay)) return;
    endZoneEdit(true);
    QString why;
    if (!m_session->canEdit(&why)) {
        notice(tr("Header and Footer"), why);
        return;
    }
    auto *pages = static_cast<JobPages *>(m_layoutPages.get());
    // (what the sheet says now, not what the pages were cut with: the pages follow a change a moment after it)
    const PageSetup now = m_session->pages().sheet(m_sheet);
    const HeaderFooter &hf = now.headerFooter;
    const bool first = hf.differentFirst && pages->job()->isFirstOfSheet(page);
    const bool even = !first && hf.differentOddEven && pages->job()->numberOf(page) % 2 == 0;
    const QString &text = header ? (first ? hf.firstHeader : even ? hf.evenHeader : hf.oddHeader) : (first ? hf.firstFooter : even ? hf.evenFooter : hf.oddFooter);
    QString parts[3];
    jp::office::sheet::splitHeaderFooter(text, &parts[0], &parts[1], &parts[2]);
    const QRect r = m_pageView->zoneRect(page, header, zone);
    if (r.isEmpty()) return;
    m_zone = ZoneEdit();
    m_zone.page = page;
    m_zone.header = header;
    m_zone.zone = zone;
    m_zone.form = first ? 2 : even ? 1 : 0;
    auto *editor = new ZoneEditor(m_pageView->viewport());
    editor->setObjectName(QStringLiteral("headerFooterZoneEditor"));
    editor->setAccessibleName(header ? tr("Header text") : tr("Footer text"));
    editor->setAccessibleDescription(tr("The words of this part of the header or footer. The buttons of the Header and Footer tab put in the page number, the date, and more. Ctrl and Enter finish; Escape gives up."));
    editor->setPlainText(parts[zone]);
    editor->setTabChangesFocus(true);
    editor->done = [this](bool keep) { endZoneEdit(keep); };
    // (at least a line or two high and wide enough to type in, within the view)
    const QRect vp = m_pageView->viewport()->rect();
    const int w = std::max(r.width(), 160), h = std::max(r.height(), 44);
    int x = std::min(r.left(), std::max(0, vp.width() - w)), y = header ? r.top() : std::max(0, r.bottom() - h + 1);
    editor->setGeometry(x, y, w, h);
    editor->show();
    editor->setFocus(Qt::OtherFocusReason);
    editor->moveCursor(QTextCursor::End);
    m_zoneEditor = editor;
    if (m_ribbon) {
        m_ribbon->setContextVisible(QStringLiteral("Header and Footer"), true);
            if (RibbonTab *tab = m_ribbon->tab(QStringLiteral("Header and Footer"))) m_ribbon->showTab(tab);
    }
    updateHeaderFooterActions();
}

// The strip is finished: what was typed becomes the header (or footer) as one step of Undo, or is given up.
void CrunchWindow::endZoneEdit(bool keep)
{
    if (!m_zoneEditor) return;
    QPlainTextEdit *editor = m_zoneEditor;
    m_zoneEditor = nullptr;
    const QString typed = editor->toPlainText();
    editor->hide();
    editor->deleteLater();
    if (m_ribbon) m_ribbon->setContextVisible(QStringLiteral("Header and Footer"), false);
    const ZoneEdit zone = m_zone;
    m_zone = ZoneEdit();
    if (!keep || !m_session) {
        if (m_viewKind == 2 && m_pageView) m_pageView->setFocus(Qt::OtherFocusReason);
        return;
    }
    const PageSetup now = m_session->pages().sheet(m_sheet);
    const HeaderFooter &hf = now.headerFooter;
    const QString current = zone.header ? (zone.form == 2 ? hf.firstHeader : zone.form == 1 ? hf.evenHeader : hf.oddHeader) : (zone.form == 2 ? hf.firstFooter : zone.form == 1 ? hf.evenFooter : hf.oddFooter);
    QString parts[3];
    jp::office::sheet::splitHeaderFooter(current, &parts[0], &parts[1], &parts[2]);
    parts[zone.zone] = typed;
    const QString made = jp::office::sheet::composeHeaderFooter(parts[0], parts[1], parts[2]).left(jp::office::sheet::kMaxHeaderFooterChars);
    const bool pictureNeeded = zone.hasPicture && jp::office::sheet::headerFooterHasPicture(made, zone.zone == 0 ? QLatin1Char('L') : zone.zone == 1 ? QLatin1Char('C') : QLatin1Char('R'));
    if (made != current || pictureNeeded) {
        QString place = QString(zone.zone == 0 ? QLatin1Char('L') : zone.zone == 1 ? QLatin1Char('C') : QLatin1Char('R')) + (zone.header ? QLatin1Char('H') : QLatin1Char('F')) + (zone.form == 2 ? QStringLiteral("FIRST") : zone.form == 1 ? QStringLiteral("EVEN") : QString());
        changePage(zone.header ? tr("Header") : tr("Footer"), [&](PageSetup *s) {
            QString *text = zone.header ? (zone.form == 2 ? &s->headerFooter.firstHeader : zone.form == 1 ? &s->headerFooter.evenHeader : &s->headerFooter.oddHeader)
                                        : (zone.form == 2 ? &s->headerFooter.firstFooter : zone.form == 1 ? &s->headerFooter.evenFooter : &s->headerFooter.oddFooter);
            *text = made;
            if (pictureNeeded) {
                for (qsizetype i = s->headerFooter.pictures.size(); i-- > 0;)
                    if (s->headerFooter.pictures[i].place.compare(place, Qt::CaseInsensitive) == 0) s->headerFooter.pictures.removeAt(i);
                if (s->headerFooter.pictures.size() < jp::office::sheet::kMaxHeaderPictures) {
                    jp::office::sheet::HeaderPicture p = zone.picture;
                    p.place = place;
                    s->headerFooter.pictures.append(p);
                }
            }
            jp::office::sheet::dropUnusedHeaderPictures(&s->headerFooter);
        });
    }
    if (m_viewKind == 2 && m_pageView) m_pageView->setFocus(Qt::OtherFocusReason);
}

// A ready form from a gallery is the whole header (or footer) of the version being typed in (the pages in general, the even pages, or the first page; the pages in general when none is).
void CrunchWindow::applyHeaderForm(bool header, const QString &text)
{
    if (!m_session || !m_loaded || m_sheet < 0 || m_sheet >= m_session->pages().sheetCount()) return;
    const int form = m_zoneEditor ? m_zone.form : 0;
    endZoneEdit(false);   // (the words typed are replaced by the form: they are not a step of their own)
    changePage(header ? tr("Header") : tr("Footer"), [&](PageSetup *s) {
        QString *target = header ? (form == 2 ? &s->headerFooter.firstHeader : form == 1 ? &s->headerFooter.evenHeader : &s->headerFooter.oddHeader)
                                 : (form == 2 ? &s->headerFooter.firstFooter : form == 1 ? &s->headerFooter.evenFooter : &s->headerFooter.oddFooter);
        *target = text;
        jp::office::sheet::dropUnusedHeaderPictures(&s->headerFooter);
    });
}

// ---- the Page Number gallery

QVector<GalleryItem> CrunchWindow::pageNumberItems() const
{
    return pageNumberGalleryItems(ColorRef::scheme(Accent1).resolve(workbookColors()), crunch::offersPageNumberDesign);
}

// A design of the top or the bottom is the left, center, or right part of the header or footer of the version being typed in (the pages in general when none is), the other parts that held only
// page numbers emptied; one of the caret's place is put in the part being typed in.
bool CrunchWindow::insertPageNumberDesign(const QString &id)
{
    const std::optional<PageNumberDesign> design = pageNumberDesignById(id);
    if (!design || !crunch::offersPageNumberDesign(*design)) return false;
    if (design->area == PageNumberArea::Cursor) {
        if (!m_zoneEditor) {
            setStatus(tr("Click the top or bottom margin of a page in the Page Layout view first, then choose what to put in."));
            return false;
        }
        insertHeaderCode(crunch::pageNumberCode(*design));
        return true;
    }
    if (!m_session || !m_loaded || m_sheet < 0 || m_sheet >= m_session->pages().sheetCount()) return false;
    QString why;
    if (!m_session->canEdit(&why)) {
        notice(tr("Header and Footer"), why);
        return false;
    }
    const bool header = design->area == PageNumberArea::Top;
    const int form = m_zoneEditor ? m_zone.form : 0;
    const HeaderFooter &hf = m_session->pages().sheet(m_sheet).headerFooter;
    const QString now = header ? (form == 2 ? hf.firstHeader : form == 1 ? hf.evenHeader : hf.oddHeader) : (form == 2 ? hf.firstFooter : form == 1 ? hf.evenFooter : hf.oddFooter);
    // Words already in that part: replaced by the number, or kept with the number after them.
    bool keep = false;
    if (crunch::partHoldsOtherText(now, *design)) {
        int answer = 0;
        if (m_pageNumberAsker) {
            answer = m_pageNumberAsker();
        } else {
            jp::MessageBox box(QMessageBox::Question, tr("Page Number"), tr("That part of the header or footer already has text. Replace it with the page number, or keep it and add the number?"), QMessageBox::NoButton, this);
            box.setTextFormat(Qt::PlainText);
            QPushButton *replace = box.addButton(tr("Replace"), QMessageBox::AcceptRole);
            QPushButton *keepIt = box.addButton(tr("Keep and Add"), QMessageBox::AcceptRole);
            box.addButton(QMessageBox::Cancel);
            box.exec();
            answer = box.clickedButton() == replace ? 1 : box.clickedButton() == keepIt ? 2 : 0;
        }
        if (answer == 0) return false;
        keep = answer == 2;
    }
    QString refused;
    const QString made = crunch::withPageNumberDesign(now, *design, keep, &refused);
    if (!refused.isEmpty()) {
        setStatus(refused);
        return false;
    }
    applyHeaderForm(header, made);
    return true;
}

int CrunchWindow::removePageNumbers()
{
    if (!m_session || !m_loaded || m_sheet < 0 || m_sheet >= m_session->pages().sheetCount()) return 0;
    QString why;
    if (!m_session->canEdit(&why)) {
        notice(tr("Header and Footer"), why);
        return 0;
    }
    endZoneEdit(false);
    int changed = 0;
    changePage(tr("Remove Page Numbers"), [&](PageSetup *s) {
        for (QString *text : {&s->headerFooter.oddHeader, &s->headerFooter.evenHeader, &s->headerFooter.firstHeader, &s->headerFooter.oddFooter, &s->headerFooter.evenFooter, &s->headerFooter.firstFooter})
            if (crunch::hasPageNumbers(*text)) {
                *text = crunch::withoutPageNumbers(*text);
                ++changed;
            }
        jp::office::sheet::dropUnusedHeaderPictures(&s->headerFooter);
    });
    if (changed == 0) setStatus(tr("The headers and footers of this sheet have no page numbers to remove."));
    return changed;
}

// Go to Header and Go to Footer: the middle of that part of the page being typed in (the first page when none is) is opened.
void CrunchWindow::goToHeaderOrFooter(bool header)
{
    if (!m_session || !m_loaded || m_viewKind != 2 || !m_layoutPages) return;
    const int page = m_zoneEditor && m_zone.page >= 0 ? m_zone.page : 0;
    zoneClicked(page, header, 1);
}

void CrunchWindow::insertHeaderCode(const QString &code)
{
    if (!m_zoneEditor) {
        setStatus(tr("Click the top or bottom margin of a page in the Page Layout view first, then choose what to put in."));
        return;
    }
    m_zoneEditor->insertPlainText(code);
    m_zoneEditor->setFocus(Qt::OtherFocusReason);
}

// A picture from a file goes in the part being typed in: it is kept with the strip and put in the sheet's setup with the text.
void CrunchWindow::insertHeaderPicture()
{
    if (!m_zoneEditor) {
        setStatus(tr("Click the top or bottom margin of a page in the Page Layout view first, then choose what to put in."));
        return;
    }
    QPlainTextEdit *editor = m_zoneEditor;
    const QString path = m_pictureAsker ? m_pictureAsker() : QFileDialog::getOpenFileName(this, tr("Choose a Picture"), picturesFolder(), tr("Pictures (*.png *.jpg *.jpeg *.gif *.bmp)"));
    if (m_zoneEditor != editor) return;   // (the strip was finished while the picture was being picked)
    editor->setFocus(Qt::OtherFocusReason);
    if (path.isEmpty()) return;
    if (!m_pictureAsker) rememberPicturesFolder(path);
    jp::office::sheet::HeaderPicture picture;
    QString why;
    if (!loadHeaderPicture(path, &picture, &why, headerPictureRoom(m_session->pages().sheet(m_sheet).margins, m_zone.header))) {
        notice(tr("Picture"), why);
        return;
    }
    {
        // (the pictures of the whole workbook are held to what a file is read back with)
        const PageSetup &own = m_session->pages().sheet(m_sheet);
        qint64 total = qint64(picture.image.size()) + picturesOfOtherSheets() + qint64(own.background.image.size());
        for (const jp::office::sheet::HeaderPicture &p : own.headerFooter.pictures) total += p.image.size();
        if (total > jp::office::sheet::kMaxHeaderPictureBytesInBook) {
            notice(tr("Picture"), tr("This picture would make the pictures of the workbook (backgrounds, headers, and footers) larger than a file can keep, %1 MB. Delete a picture you don't need first.").arg(jp::office::sheet::kMaxHeaderPictureBytesInBook >> 20));
            return;
        }
    }
    m_zone.picture = picture;
    m_zone.hasPicture = true;
    const QChar part = m_zone.zone == 0 ? QLatin1Char('L') : m_zone.zone == 1 ? QLatin1Char('C') : QLatin1Char('R');
    if (!jp::office::sheet::headerFooterHasPicture(jp::office::sheet::composeHeaderFooter(part == QLatin1Char('L') ? editor->toPlainText() : QString(), part == QLatin1Char('C') ? editor->toPlainText() : QString(),
                                                                                         part == QLatin1Char('R') ? editor->toPlainText() : QString()),
                                                   part))
        editor->insertPlainText(QStringLiteral("&G"));
}

// Format Picture: the size of the picture of the part being typed in (the one just added, or the one the sheet has there), its proportions kept unless the person lets go of them. A
// side is no more than kMostSide points, and the height is no more than the margin has room for, so that the picture does not cover cells.
void CrunchWindow::formatHeaderPicture()
{
    constexpr double kMostSide = 1440;   // (20 inches; the pictures put in by Add Picture are at most 2)
    if (!m_zoneEditor) {
        notice(tr("Picture"), tr("Click the top or bottom margin of a page in the Page Layout view first, then choose what to put in."));
        return;
    }
    QString why;
    if (!m_session || !m_session->canEdit(&why)) {
        notice(tr("Picture"), why);
        return;
    }
    const QChar part = m_zone.zone == 0 ? QLatin1Char('L') : m_zone.zone == 1 ? QLatin1Char('C') : QLatin1Char('R');
    const QString place = QString(part) + (m_zone.header ? QLatin1Char('H') : QLatin1Char('F')) + (m_zone.form == 2 ? QStringLiteral("FIRST") : m_zone.form == 1 ? QStringLiteral("EVEN") : QString());
    const PageSetup own = m_session->pages().sheet(m_sheet);
    const jp::office::sheet::HeaderPicture *have = nullptr;
    if (m_zone.hasPicture) have = &m_zone.picture;
    else
        for (const jp::office::sheet::HeaderPicture &p : own.headerFooter.pictures)
            if (p.place.compare(place, Qt::CaseInsensitive) == 0) have = &p;
    if (!have || have->width <= 0 || have->height <= 0) {
        notice(tr("Picture"), tr("This part of the header or footer has no picture. Add Picture puts one in."));
        return;
    }
    const double room = std::max(12.0, headerPictureRoom(own.margins, m_zone.header));
    const double ratio = have->width / have->height;
    QPlainTextEdit *const editor = m_zoneEditor;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("headerPictureDialog"));
    dialog.setWindowTitle(tr("Format Picture"));
    auto *form = new QFormLayout(&dialog);
    auto *width = new QDoubleSpinBox(&dialog), *height = new QDoubleSpinBox(&dialog);
    width->setObjectName(QStringLiteral("headerPictureWidth"));
    height->setObjectName(QStringLiteral("headerPictureHeight"));
    for (QDoubleSpinBox *box : {width, height}) {
        box->setSuffix(tr(" points"));
        box->setDecimals(1);
    }
    width->setRange(1, kMostSide);
    height->setRange(1, room);
    width->setValue(std::min(have->width, kMostSide));
    height->setValue(std::min(have->height, room));
    const double startWidth = width->value(), startHeight = height->value();
    auto *keep = new QCheckBox(tr("Keep the proportions"), &dialog);
    keep->setObjectName(QStringLiteral("headerPictureKeep"));
    keep->setChecked(true);
    form->addRow(tr("Width"), width);
    form->addRow(tr("Height"), height);
    form->addRow(keep);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    // (one side moves the other, held to what each may be: the side that would go past its most stops the pair)
    connect(width, &QDoubleSpinBox::valueChanged, &dialog, [=](double w) {
        if (!keep->isChecked() || w / ratio > room) return;
        const QSignalBlocker block(height);
        height->setValue(w / ratio);
    });
    connect(height, &QDoubleSpinBox::valueChanged, &dialog, [=](double h) {
        if (!keep->isChecked() || h * ratio > kMostSide) return;
        const QSignalBlocker block(width);
        width->setValue(h * ratio);
    });
    if (dialog.exec() != QDialog::Accepted) return;
    const double w = width->value(), h = height->value();
    if (std::abs(w - startWidth) < 0.05 && std::abs(h - startHeight) < 0.05) return;   // (what the dialog showed, left alone, is no step)
    // (The strip may have been finished while the dialog was up: the picture it had is then the sheet's, at its place.)
    if (m_zoneEditor == editor && m_zone.hasPicture) {
        m_zone.picture.width = w;   // (kept with the strip, and put in the sheet's setup with the text)
        m_zone.picture.height = h;
    } else {
        changePage(tr("Picture"), [&](PageSetup *s) {
            for (jp::office::sheet::HeaderPicture &p : s->headerFooter.pictures)
                if (p.place.compare(place, Qt::CaseInsensitive) == 0) {
                    p.width = w;
                    p.height = h;
                }
        });
    }
    if (m_zoneEditor == editor) editor->setFocus(Qt::OtherFocusReason);
}

// The choices of the Header and Footer tab show the sheet's setup.
void CrunchWindow::updateHeaderFooterActions()
{
    const bool ready = m_session && m_loaded && m_sheet >= 0 && m_sheet < m_session->pages().sheetCount();
    const HeaderFooter hf = ready ? m_session->pages().sheet(m_sheet).headerFooter : HeaderFooter();
    auto set = [this](const char *id, bool on) {
        if (QAction *a = act(QString::fromLatin1(id))) {
            const QSignalBlocker block(a);
            a->setChecked(on);
        }
    };
    set("hf.differentFirst", hf.differentFirst);
    set("hf.differentOddEven", hf.differentOddEven);
    set("hf.scaleWithDoc", hf.scaleWithDoc);
    set("hf.alignWithMargins", hf.alignWithMargins);
}

} // namespace jp
