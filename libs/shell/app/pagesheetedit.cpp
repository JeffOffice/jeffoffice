#include "app/pagesheetedit.h"

#include "app/objects.h"
#include "app/sheettabs.h"
#include "ole/embedobj.h"
#include "sheet/xlsxsave.h"
#include "sheetedit/sheetpane.h"
#include "sheetedit/sheetpicture.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLayout>
#include <QLineEdit>
#include <QPainter>
#include <QPalette>
#include <QScrollBar>
#include <QTimer>
#include <QWidget>

#include <algorithm>
#include <cmath>

namespace jp {

// The line drawn just outside the frame while the visit lasts, so that the person can see which object is being worked in (it takes no mouse events and is drawn over nothing of the grid).
class PageSheetEdit::Outline : public QWidget {
public:
    explicit Outline(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setPen(QPen(palette().color(QPalette::Highlight), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(rect().adjusted(1, 1, -1, -1));
    }
};

namespace {

constexpr int kMinBarWidth = 280;

// The keys the grid and its lines use, which a window's own shortcuts must not take while the keyboard is in them (Undo and Redo are the session's; Delete clears cells, not the page's object).
bool grabsShortcut(const QKeyEvent *k)
{
    if (k->modifiers() & Qt::AltModifier) return false;
    if (k->matches(QKeySequence::Save) || k->matches(QKeySequence::Open) || k->matches(QKeySequence::New) || k->matches(QKeySequence::Close) || k->matches(QKeySequence::Quit)
        || k->matches(QKeySequence::Print) || k->matches(QKeySequence::HelpContents) || k->matches(QKeySequence::SaveAs))
        return false;
    if (k->key() >= Qt::Key_F1 && k->key() <= Qt::Key_F35) return k->key() == Qt::Key_F2 || k->key() == Qt::Key_F4;
    return true;
}

} // namespace

PageSheetEdit::PageSheetEdit(QObject *parent)
    : QObject(parent)
{
}

PageSheetEdit::~PageSheetEdit()
{
    if (m_open) {
        qApp->removeEventFilter(this);
        tearDown();
    }
}

bool PageSheetEdit::begin(QWidget *host, const QByteArray &workbook, qint64 widthEmu, qint64 heightEmu, const Frame &frame, QString *why)
{
    auto refuse = [&](const QString &words) {
        if (why) *why = words;
        return false;
    };
    m_workbookRefused = false;
    if (m_open || !host) return refuse(QCoreApplication::translate("jp::PageSheetEdit", "A worksheet is already being edited."));
    if (frame.rect.isEmpty() || !frame.rect.intersects(host->rect()) || frame.zoom <= 0 || widthEmu <= 0 || heightEmu <= 0)
        return refuse(QCoreApplication::translate("jp::PageSheetEdit", "This worksheet is out of sight, so it can't be edited here."));
    auto *pane = new crunch::SheetPane(host);
    pane->hide();
    QString problem;
    if (!pane->openBytes(workbook, true, &problem)) {
        delete pane;
        m_workbookRefused = true;
        return refuse(problem.isEmpty() ? QCoreApplication::translate("jp::PageSheetEdit", "This workbook can't be opened here.") : problem);
    }
    crunch::EditSession *session = pane->session();
    if (!session) {
        delete pane;
        m_workbookRefused = true;
        return refuse(QCoreApplication::translate("jp::PageSheetEdit", "This workbook can't be opened here."));
    }
    // (a sheet on a page never reads another file for a link, and takes no formula that fetches from the web)
    session->setNeverFollowLinks(true);
    session->setNoFetchFunctions(true);
    m_host = host;
    m_pane = pane;
    m_frame = frame;
    m_widthEmu = widthEmu;
    m_heightEmu = heightEmu;
    // (the line of the name box and the formula bar, and the row of tabs, are put by this, around the frame: they leave the pane's own layout)
    m_bar = pane->nameBox()->parentWidget();
    m_tabRow = pane->tabs()->parentWidget();
    pane->layout()->removeWidget(m_bar);
    pane->layout()->removeWidget(m_tabRow);
    m_bar->setParent(host);
    m_tabRow->setParent(host);
    for (QWidget *w : {m_bar.data(), m_tabRow.data()}) {
        w->setAutoFillBackground(true);
        w->setBackgroundRole(QPalette::Window);
    }
    grid::GridView *view = pane->view();
    view->setFrameShape(QFrame::NoFrame);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_outline = new Outline(host);
    connect(pane, &crunch::SheetPane::notice, this, [this](const QString &, const QString &words) { Q_EMIT said(words); });
    connect(pane, &crunch::SheetPane::calculationNote, this, [this](const QString &words) {
        if (!words.isEmpty()) Q_EMIT said(words);
    });
    connect(pane->controller(), &crunch::SheetController::tabsRefilled, this, [this] {
        if (m_open) place();
    });
    connect(pane->tabs(), &QTabBar::currentChanged, this, [this] {
        if (m_open) applyLook();   // (showing another sheet gives the grid that sheet's own zoom, panes, and headings back)
    });
    // (the page scrolls under the grid: it goes with it)
    if (auto *area = qobject_cast<QAbstractScrollArea *>(host->parentWidget())) {
        // (a scroll bar is moved in the middle of a zoom, when the page is not yet at its new size: the frame is looked for once the page has settled)
        connect(area->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] { scheduleRelocate(); });
        connect(area->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { scheduleRelocate(); });
    }
    m_open = true;
    applyLook();
    grid::GridView::ViewState top = view->viewState();   // (shown from the first cell, as the picture is)
    top.scrollX = top.scrollY = 0;
    view->setViewState(top);
    m_outline->show();
    pane->show();
    m_bar->show();
    place();
    qApp->installEventFilter(this);
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        if (m_open && now && m_host && !owns(now) && now->window() == m_host->window()) QTimer::singleShot(0, this, [this] { end(); });
    });
    view->setFocus(Qt::OtherFocusReason);
    return true;
}

bool PageSheetEdit::changed() const
{
    return m_pane && m_pane->session() && m_pane->session()->isModified();
}

bool PageSheetEdit::owns(const QWidget *w) const
{
    if (!w) return false;
    for (const QWidget *p = w; p; p = p->parentWidget())
        if (p == m_pane || p == m_bar || p == m_tabRow) return true;
    return false;
}

QRect PageSheetEdit::gridRect() const
{
    if (!m_open || !m_pane) return QRect();
    const QWidget *v = m_pane->view()->viewport();
    return QRect(v->mapTo(m_host, QPoint(0, 0)), v->size());
}

QRect PageSheetEdit::barRect() const
{
    return m_open && m_bar && !m_bar->isHidden() ? m_bar->geometry() : QRect();
}

QRect PageSheetEdit::tabsRect() const
{
    return m_open && m_tabRow && !m_tabRow->isHidden() ? m_tabRow->geometry() : QRect();
}

void PageSheetEdit::applyLook()
{
    if (!m_pane) return;
    grid::GridView *view = m_pane->view();
    // (what the picture does not show: panes held in place, headings, a zoom of the file's own; the grid is at the zoom the picture is drawn at, in the page's zoom)
    view->unfreeze();
    view->setShowHeadings(false);
    const std::shared_ptr<crunch::LoadedBook> book = m_pane->loader()->result();
    m_fit = 1;
    if (book) {
        crunch::SheetPictureRequest request;
        const double scale = office::ole::kPictureScale;
        request.size = QSize(int(std::ceil(double(m_widthEmu) / office::ole::kEmuPerPoint * scale)), int(std::ceil(double(m_heightEmu) / office::ole::kEmuPerPoint * scale)));
        request.sheet = m_pane->controller()->sheet();
        const crunch::SheetPictureResult drawn = crunch::paintSheetPicture(*book, request);
        if (!drawn.image.isNull()) m_fit = drawn.zoom;
    }
    view->setZoom(m_frame.zoom * m_fit / office::ole::kPictureScale);
}

void PageSheetEdit::place()
{
    if (!m_open || !m_host || !m_pane) return;
    const QRect hostRect = m_host->rect();
    const QRect g = m_frame.rect;
    m_pane->setGeometry(g);
    if (m_outline) {
        m_outline->setGeometry(g.adjusted(-2, -2, 2, 2));
        m_outline->lower();
    }
    const bool tabs = m_pane->tabs()->count() > 1;
    const int barH = m_bar->sizeHint().height(), tabH = tabs ? m_tabRow->sizeHint().height() : 0;
    // (the row of tabs: under the frame, or over its bottom rows when the view ends there)
    if (tabs) {
        const int w = std::min(hostRect.width(), std::max(g.width(), 120));
        const int x = std::clamp(g.left(), hostRect.left(), std::max(hostRect.left(), hostRect.right() + 1 - w));
        const int y = g.bottom() + 1 + tabH <= hostRect.bottom() + 1 ? g.bottom() + 1 : std::max(hostRect.top(), std::min(g.bottom() + 1, hostRect.bottom() + 1) - tabH);
        m_tabRow->setGeometry(x, y, w, tabH);
    }
    m_tabRow->setVisible(tabs);
    // (the name box and formula bar: above the frame; else under it (under the tabs); else over its top rows)
    const int w = std::min(hostRect.width(), std::max(g.width(), kMinBarWidth));
    const int x = std::clamp(g.left(), hostRect.left(), std::max(hostRect.left(), hostRect.right() + 1 - w));
    int y;
    if (g.top() - barH >= hostRect.top()) y = g.top() - barH;
    else if (g.bottom() + 1 + tabH + barH <= hostRect.bottom() + 1) y = g.bottom() + 1 + tabH;
    else y = std::max(hostRect.top(), g.top());
    m_bar->setGeometry(x, y, w, barH);
    m_bar->raise();
    if (tabs) m_tabRow->raise();
}

void PageSheetEdit::setFrame(const Frame &frame)
{
    if (!m_open) return;
    m_frame = frame;
    applyLook();
    place();
}

void PageSheetEdit::scheduleRelocate()
{
    if (m_relocatePending) return;
    m_relocatePending = true;
    QTimer::singleShot(0, this, [this] {
        m_relocatePending = false;
        relocate();
    });
}

void PageSheetEdit::relocate()
{
    if (!m_open || !m_host) return;
    Frame f = m_frame;
    if (m_locator && !m_locator(&f)) {
        end();
        return;
    }
    if (f.rect.isEmpty() || !f.rect.intersects(m_host->rect())) {
        end();
        return;
    }
    setFrame(f);
}

PageSheetEdit::Result PageSheetEdit::make()
{
    Result r;
    if (!m_pane || !m_pane->session()) return r;
    crunch::SheetController *controller = m_pane->controller();
    crunch::EditSession *session = m_pane->session();
    // (an entry that is being typed is put in; one that is refused is let go of)
    if (controller->isEditing() && !controller->commitEdit()) controller->cancelEdit();
    if (!session->isModified()) return r;
    const std::shared_ptr<crunch::LoadedBook> book = m_pane->loader()->result();
    if (!book || !book->book) return r;
    auto fail = [&](const QString &words) {
        Result f;
        f.why = words.isEmpty() ? QCoreApplication::translate("jp::PageSheetEdit", "The changes to the worksheet could not be kept.") : words;
        return f;
    };
    crunch::EditSession::Snapshot snapshot;
    QString why;
    if (!session->takeSnapshot(&snapshot, &why)) return fail(why);
    QByteArray bytes;
    if (!office::sheet::saveXlsx(*book->book, snapshot.changes, &bytes, &why) || bytes.isEmpty() || !office::ole::packageWithinLimits(bytes)) return fail(why);
    // (the picture is the sheet the grid showed, drawn from the bytes that are kept, so that the page shows what the file will)
    QImage image;
    if (office::ole::pictureSizeIsSane(m_widthEmu, m_heightEmu)) {
        crunch::SheetPictureRequest request;
        const double scale = office::ole::kPictureScale;
        request.size = QSize(int(std::ceil(double(m_widthEmu) / office::ole::kEmuPerPoint * scale)), int(std::ceil(double(m_heightEmu) / office::ole::kEmuPerPoint * scale)));
        request.sheet = controller->sheet();
        image = crunch::paintSheetPicture(bytes, request).image;
    }
    if (image.isNull()) image = objects::sheetPicture(bytes, m_widthEmu, m_heightEmu, office::ole::kPictureScale);
    const QByteArray png = office::ole::pngOf(image);
    if (png.isEmpty()) return fail(QCoreApplication::translate("jp::PageSheetEdit", "The picture of the worksheet could not be made."));
    r.changed = true;
    r.bytes = bytes;
    r.png = png;
    return r;
}

void PageSheetEdit::tearDown()
{
    qApp->removeEventFilter(this);
    disconnect(qApp, &QApplication::focusChanged, this, nullptr);
    const bool hadFocus = m_pane && QApplication::focusWidget() && owns(QApplication::focusWidget());
    for (QWidget *w : {static_cast<QWidget *>(m_pane.data()), m_bar.data(), m_tabRow.data(), static_cast<QWidget *>(m_outline.data())}) {
        if (!w) continue;
        w->hide();
        w->deleteLater();
    }
    if (hadFocus && m_host && m_host->parentWidget()) m_host->parentWidget()->setFocus(Qt::OtherFocusReason);
    m_open = false;
}

void PageSheetEdit::end()
{
    if (!m_open || m_ending) return;
    m_ending = true;
    const Result result = make();
    tearDown();
    m_ending = false;
    Q_EMIT finished(result);
}

bool PageSheetEdit::eventFilter(QObject *watched, QEvent *event)
{
    if (!m_open || !m_host) return QObject::eventFilter(watched, event);
    auto *w = qobject_cast<QWidget *>(watched);
    switch (event->type()) {
    case QEvent::Resize:
        if (w == m_host) scheduleRelocate();
        break;
    case QEvent::ShortcutOverride: {
        auto *k = static_cast<QKeyEvent *>(event);
        if (w && owns(w) && grabsShortcut(k)) {
            event->accept();
            return true;
        }
        break;
    }
    case QEvent::KeyPress: {
        auto *k = static_cast<QKeyEvent *>(event);
        if (w && owns(w) && k->key() == Qt::Key_Escape && !(k->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier)) && !m_pane->controller()->isEditing()) {
            end();
            return true;
        }
        break;
    }
    case QEvent::MouseButtonPress:
        // (before the click is handled: what it does to the page comes after the visit's step)
        if (w && !owns(w) && w->window() == m_host->window()) end();
        break;
    default: break;
    }
    return QObject::eventFilter(watched, event);
}

} // namespace jp
