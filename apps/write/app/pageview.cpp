#include "app/pageview.h"
#include "app/shapetextedit.h"
#include <QAccessible>
#include "flow/borderpaint.h"
#include "core/items.h"

#include "app/icons.h"
#include "app/pasteoffer.h"
#include "app/pagepaint.h"
#include "core/commentops.h"
#include "core/editops.h"
#include "core/linkops.h"
#include "core/outlineops.h"
#include "app/plaintext.h"
#include "core/reviewops.h"
#include "core/tableops.h"
#include "core/writeprops.h"
#include "app/grammarcheck.h"
#include "core/spellcheck.h"
#include "render/renderer.h"
#include "core/blipeffects.h"
#include "text/textprops.h"

#include <QApplication>
#include <QClipboard>
#include <QHelpEvent>
#include <QImage>
#include <QToolTip>
#include <QPaintEvent>
#include <QPainter>
#include <QPolygonF>
#include <QMap>
#include <QScrollBar>
#include <QSet>
#include <QTimer>
#include <QTextBlock>
#include <QTextFragment>
#include <QTextDocument>
#include <algorithm>
#include <cmath>
#include <limits>

namespace jp::write {

namespace {
constexpr double kMargin = 24;      // around the pages, in pixels
constexpr double kGap = 14;         // between pages
constexpr int kKeptPages = 120;     // pages kept made (a window at 10% shows about 50)
constexpr double kPointToPixel = 96.0 / 72.0;
}

struct PageView::Rendered {
    std::unique_ptr<flow::MaterializedPage> page;   // null: the page has no lines
    LayoutCache layouts;
    QVector<TextItem *> boxes;
};

struct PageView::FrameSpot {
    const TextItem *box = nullptr;
    LayoutCache::FrameLayout fl;
    int inFrame = 0;     // the position in the box's own text
    int from = 0;        // where the frame's text begins in the story
};

// Whether the place is on the first (dir < 0) or the last (dir > 0) line of the frame's text.
bool PageView::onEdgeLine(const FrameSpot &spot, int dir)
{
    // (The frame's end is a place of its own, after the last character: the last line is the one that has that character.)
    const int edge = dir < 0 ? spot.fl.layout->firstPosition(0) : std::max(spot.fl.layout->firstPosition(0), spot.fl.layout->lastPosition(0) - 1);
    return spot.fl.layout->lineStart(spot.inFrame) == spot.fl.layout->lineStart(edge);
}

bool PageView::frameSpotAt(Rendered &r, int position, FrameSpot *spot)
{
    if (!r.page) return false;
    for (const auto &fb : r.page->frames) {
        if (position < fb.from || position >= fb.to) continue;
        for (const auto &it : r.page->doc->pages[0]->items) {
            if (it->id != fb.itemId || it->type() != ItemType::Text) continue;
            spot->box = static_cast<const TextItem *>(it.get());
            spot->fl = r.layouts.textFrame(*r.page->doc, *spot->box, r.page->number, RenderOptions());
            spot->from = fb.from;
            spot->inFrame = position - fb.from;
            return spot->fl.layout != nullptr;
        }
    }
    return false;
}

PageView::PageView(QWidget *parent) : QAbstractScrollArea(parent)
{
    setObjectName(QStringLiteral("pageView"));
    m_pasteOffer = new PasteOffer(viewport(), this, [this] { return pasteOfferChoices(); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { updatePasteButton(); });   // (the button moves with every scroll)
    setProperty("jpOwnFocus", true);   // the text cursor shows the focus: no focus ring around the pages
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled);
    viewport()->setCursor(Qt::IBeamCursor);
    viewport()->setMouseTracking(true);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    verticalScrollBar()->setSingleStep(48);
    horizontalScrollBar()->setSingleStep(48);
    setFrameShape(QFrame::NoFrame);
    m_pagination.setSingleShot(true);
    m_pagination.setInterval(0);
    connect(&m_pagination, &QTimer::timeout, this, &PageView::paginationStep);
    connect(QApplication::clipboard(), &QClipboard::dataChanged, this, [this] {   // (the cells parsed of the clipboard are of the one that was)
        m_clipCells.reset();
        m_clipCellsOf = nullptr;
        m_clipFetched.reset();
        m_clipFetchedOf = nullptr;
    });
    m_filterListener = addBlipFilterListener([this] { viewport()->update(); });
    m_blink.setInterval(QApplication::cursorFlashTime() > 0 ? QApplication::cursorFlashTime() / 2 : 530);
    connect(&m_blink, &QTimer::timeout, this, &PageView::blink);
    m_autoscroll.setInterval(40);
    connect(&m_autoscroll, &QTimer::timeout, this, [this] {
        if (!m_dragging) {
            m_autoscroll.stop();
            return;
        }
        const QPoint pos = viewport()->mapFromGlobal(QCursor::pos());
        int dy = 0;
        if (pos.y() < 0) dy = pos.y() / 3 - 4;
        else if (pos.y() > viewport()->height()) dy = (pos.y() - viewport()->height()) / 3 + 4;
        if (dy == 0) return;
        verticalScrollBar()->setValue(verticalScrollBar()->value() + dy);
        const Hit hit = hitAt(QPoint(std::clamp(pos.x(), 0, viewport()->width()), dy < 0 ? 0 : viewport()->height() - 1));
        const int at = positionAt(hit);
        if (at >= 0) {
            m_cursor.setPosition(at, QTextCursor::KeepAnchor);
            caretMoved();
        }
    });
}

PageView::~PageView()
{
    removeBlipFilterListener(m_filterListener);
    cancelMerge();
}

void PageView::setDocument(WriteDoc *doc)
{
    cancelGuideDrag();
    m_showGuides = true;   // (hiding them is for the document that was open; the next one shows its guides)
    m_more.clear();   // (the ranges are cursors of the story that goes)
    m_multiHold = m_multiStashed = false;
    setSelectObjectsMode(false);
    leaveExtendMode();
    ++m_docEpoch;
    m_formFloor = doc ? doc->lastStepSerial() : 0;   // (the history of a document that is given is the one Undo is held to, under protection for forms)
    m_formEntry = QTextCursor();
    if (m_note.active) {
        QObject::disconnect(m_hfEdit);
        m_note = NoteEdit();
        m_hfSpell.reset();
        m_bodyCursor = QTextCursor();
        Q_EMIT noteModeChanged();
    }
    if (m_hf.active) {
        QObject::disconnect(m_hfEdit);
        if (m_doc) {
            m_doc->pager().setEditedStory(nullptr);
            m_doc->setPictureStory(nullptr);
        }
        m_hf = HeaderFooterEdit();
        endShapePointsForStoryChange();
        m_hfSpell.reset();
        Q_EMIT headerFooterModeChanged();
    }
    if (m_connected) disconnect(m_connected, nullptr, this, nullptr);
    m_connected = nullptr;
    if (m_doc) disconnect(m_doc, nullptr, this, nullptr);
    if (m_doc) m_doc->discardPendingHeaderFooter();   // (the empty header or footer that was shown to be typed in is not kept)
    m_spell.reset();
    m_grammar.reset();
    m_editEnd = -1;
    m_rendered.clear();
    m_recent.clear();
    m_doc = doc;
    m_regroupDoc = nullptr;   // (a document that comes at the address of an old one has no group taken apart)
    m_regroupIds.clear();
    m_regroupLook.reset();
    if (m_doc) m_doc->setShowHiddenText((shownMarks() & tp::special::Hidden) != 0);
    m_rects.clear();
    m_rowTops.clear();
    m_knownPages = 0;
    m_complete = false;
    m_wantedX = -1;
    if (!doc) {
        m_cursor = QTextCursor();
        setScrollRanges();
        viewport()->update();
        if (m_styleArea) applyStyleArea();
        return;
    }
    m_cursor = QTextCursor(doc->story());
    m_connected = doc->story();
    m_spell = std::make_unique<SpellCheck>(doc->story());
    m_spell->setDefaultLanguage(doc->proofingLanguage());
    m_spell->setEnabled(m_spellOn);
    connect(m_spell.get(), &SpellCheck::changed, viewport(), qOverload<>(&QWidget::update));
    m_grammar = std::make_unique<GrammarCheck>(doc->story());
    m_grammar->setDefaultLanguage(doc->proofingLanguage());
    m_grammar->setEnabled(m_grammarOn);
    connect(m_grammar.get(), &GrammarCheck::changed, viewport(), qOverload<>(&QWidget::update));
    connect(m_grammar.get(), &GrammarCheck::budgetExhausted, this, &PageView::grammarStopped);
    connect(m_connected, &QTextDocument::contentsChange, this, &PageView::documentChanged);
    // (A change of another window's ends a drag here: its index is the old list's. The receiver is this view, so the disconnect above from the document that goes covers it.)
    connect(doc, &WriteDoc::rulerGuidesChanged, this, [this] {
        cancelGuideDrag();
        viewport()->update();
    });
    connect(doc, &WriteDoc::sectionsChanged, this, [this] {
        dropRendered(0);
        if (m_mode != ZoomMode::Percent) applyZoomMode();
        relayout();
        viewport()->update();
        // (The header being edited may be another now, or none: after the change is done.)
        if (m_hf.active) QTimer::singleShot(0, this, [this] { refreshHeaderFooter(false); });
    });
    connect(doc, &WriteDoc::headerFooterChanged, this, [this](QTextDocument *) {
        dropRendered(0);
        relayout();
        startPagination();
        viewport()->update();
        Q_EMIT contentChanged();
    });
    connect(doc, &WriteDoc::noteChanged, this, [this](QTextDocument *) {
        dropRendered(0);
        relayout();
        startPagination();
        viewport()->update();
        settleNote();
        Q_EMIT contentChanged();
    });
    doc->pager().paginate(0);
    if (m_styleArea || m_styleWidth > 0) applyStyleArea();
    if (m_mode != ZoomMode::Percent) applyZoomMode();
    relayout();
    verticalScrollBar()->setValue(0);
    startPagination();
    viewport()->update();
    Q_EMIT pagesChanged();
    Q_EMIT caretChanged();
}

bool PageView::takeCursorOf(const QTextCursor &c)
{
    QTextDocument *d = c.document();
    if (!m_doc || !d) return true;
    if (m_hf.active && d == m_hf.story) return true;
    if (m_note.active && d == m_note.story) return true;
    if (int id = 0; m_doc->footnoteIdOf(d, &id)) {
        // A cursor in a note's story is the view's if the note is on a page: the note is edited there.
        const int page = pageShowingNote(d);
        return page >= 0 && enterNote(d, id, page);
    }
    if (d != m_doc->story()) return false;
    if (m_hf.active) leaveHeaderFooter();
    if (m_note.active) leaveNote();
    return true;
}

void PageView::setCursor(const QTextCursor &c)
{
    if (!takeCursorOf(c)) return;
    m_cursor = c;
    caretMoved();
}

bool PageView::viewportEvent(QEvent *e)
{
    // (A click, or the wheel, with the Ctrl key down is no tap of the key.)
    if (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick || e->type() == QEvent::Wheel) m_pasteOffer->cancelTap();
    // (A pointer that left with no button held ends a press with Ctrl whose release never came.)
    if (e->type() == QEvent::Leave && m_multiHold && !(QGuiApplication::mouseButtons() & Qt::LeftButton)) endMoreRange();
    if (e->type() == QEvent::Leave && m_collapseHover >= 0) {
        m_collapseHover = -1;
        viewport()->update();
    }
    if (e->type() == QEvent::ToolTip && m_doc) {
        auto *help = static_cast<QHelpEvent *>(e);
        const Hit hit = hitAt(help->pos());
        const int at = hit.page >= 0 && !m_hf.active && !m_note.active ? positionAt(hit) : -1;
        const Hyperlink link = at >= 0 && m_cursor.document() == m_doc->story() ? hyperlinkAt(*m_doc, at) : Hyperlink();
        if (link.valid()) {
            QString tip = link.anchor.isEmpty() ? link.address : tr("Place in this document: %1").arg(link.anchor);
            if (!link.screenTip.isEmpty()) tip = link.screenTip + QLatin1Char('\n') + tip;
            if (link.anchor.isEmpty()) tip += QLatin1Char('\n') + tr("Ctrl+click to follow the link");
            QToolTip::showText(help->globalPos(), jp::plainToolTip(tip), viewport());
            return true;
        }
        QToolTip::hideText();
    }
    return QAbstractScrollArea::viewportEvent(e);
}

void PageView::showCursor(const QTextCursor &c)
{
    if (!m_doc || !takeCursorOf(c)) return;
    // A page is known once the one before it is laid out: lay out pages until the one with the position on it is.
    flow::Paginator &pg = m_doc->pager();
    while (!pg.complete()) {
        const int known = pg.pagesKnown();
        if (known > 0 && c.position() < pg.page(known - 1).start.pos) break;
        pg.paginate(known);
        if (pg.pagesKnown() == known) break;
    }
    relayout();
    m_cursor = c;
    QRect r;
    if (caretRect(&r) && (r.top() < 0 || r.bottom() > viewport()->height())) verticalScrollBar()->setValue(verticalScrollBar()->value() + r.center().y() - viewport()->height() / 2);
    if (m_sideToSide && caretRect(&r) && (r.left() < 0 || r.right() > viewport()->width())) horizontalScrollBar()->setValue(horizontalScrollBar()->value() + r.center().x() - viewport()->width() / 2);
    caretMoved();
}

// ---- pages

int PageView::pageCount() const { return m_knownPages; }
bool PageView::pagesComplete() const { return m_complete; }

int PageView::currentPage() const
{
    if (!m_doc) return 0;
    if (m_hf.active || m_note.active) return std::clamp(sidePage(), 0, std::max(0, m_knownPages - 1));
    return std::clamp(m_doc->pager().pageOfPosition(m_cursor.position()), 0, std::max(0, m_knownPages - 1));
}

int PageView::firstPageOnShow() const
{
    if (m_sideToSide || m_rects.isEmpty()) return 0;
    const double y = verticalScrollBar()->value();
    int lo = 0, hi = int(m_rects.size());
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (m_rects[mid].bottom() < y) lo = mid + 1;
        else hi = mid;
    }
    return std::max(0, std::min(lo, int(m_rects.size()) - 1) - 1);
}

int PageView::sectionOfPage(int index)
{
    if (!m_doc || m_hf.active || m_note.active) return cursorSection();
    flow::Paginator &pg = m_doc->pager();
    if (index < 0 || index >= pg.pagesKnown()) return cursorSection();
    return pg.page(index).start.section;
}

int PageView::topPage() const
{
    if (m_sideToSide) {
        const double x = horizontalScrollBar()->value() + viewport()->width() / 3.0;
        int best = 0;
        for (int i = 0; i < m_rects.size(); ++i) {
            if (m_rects[i].left() <= x) best = i;
            else break;
        }
        return best;
    }
    const double y = verticalScrollBar()->value() + viewport()->height() / 3.0;
    int best = 0;
    for (int i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].top() <= y) best = i;
        else break;
    }
    return best;
}

void PageView::goToPage(int index)
{
    if (!m_doc || m_rects.isEmpty()) return;
    index = std::clamp(index, 0, int(m_rects.size()) - 1);
    verticalScrollBar()->setValue(int(m_rects[index].top() - kMargin));
    if (m_sideToSide) horizontalScrollBar()->setValue(int(m_rects[index].left() - kMargin));
}

void PageView::setDraft(bool on)
{
    if (m_draft == on) return;
    setSelectObjectsMode(false);
    if (on) {
        leaveHeaderFooter();
        leaveNote();
    }
    m_draft = on;
    if (m_styleArea || m_styleWidth > 0) applyStyleArea();
    relayout();
    viewport()->update();
}

void PageView::setWebLayout(bool on)
{
    if (m_web == on || (on && !m_doc)) return;
    setSelectObjectsMode(false);
    if (on) {
        leaveHeaderFooter();
        leaveNote();
    }
    m_web = on;
    if (on) m_mode = ZoomMode::Percent;   // (the zoom stays as it is)
    if (m_doc) {
        if (on) fitWebWidth();
        else m_doc->setWebLayout(0);
        startPagination();
    }
    if (!on && m_mode != ZoomMode::Percent) applyZoomMode();
    if (m_styleArea || m_styleWidth > 0) applyStyleArea();
    relayout();
    viewport()->update();
}

// The text is as wide as the window: the pages' width is what the window holds beside the gap round them, as points.
void PageView::fitWebWidth()
{
    if (!m_doc || !m_web) return;
    const int bar = verticalScrollBar()->isVisible() ? 0 : verticalScrollBar()->sizeHint().width();   // (as if the bar were there: its showing must not change the width)
    m_doc->setWebLayout(std::max(120.0, (viewport()->width() - bar - 2 * kMargin) / scale()));
}

void PageView::setShowBodyWhileEditingHeader(bool on)
{
    if (m_showBodyInHeader == on) return;
    m_showBodyInHeader = on;
    viewport()->update();
}

void PageView::setSideToSide(bool on)
{
    if (m_sideToSide == on) return;
    m_sideToSide = on;
    relayout();
    if (on) verticalScrollBar()->setValue(0);
    else horizontalScrollBar()->setValue(0);
    if (m_doc) goToPage(currentPage());
    viewport()->update();
}

QRect PageView::pageRect(int index) const
{
    if (index < 0 || index >= m_rects.size()) return QRect();
    return m_rects[index].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value()).toAlignedRect();
}

std::shared_ptr<PageView::Rendered> PageView::rendered(int index)
{
    if (!m_doc || index < 0) return nullptr;
    const auto found = m_rendered.constFind(index);
    if (found != m_rendered.constEnd()) {
        m_recent.removeOne(index);
        m_recent.prepend(index);
        return found.value();
    }
    flow::Paginator &pg = m_doc->pager();
    pg.paginate(index);
    if (index >= pg.pagesKnown()) return nullptr;
    auto r = std::make_shared<Rendered>();
    r->page = pg.materialize(index);
    // (The page's text boxes, a column each, in order: a header, a footer, a note, and the numbers of the lines are text items too, and none of the text's columns.)
    if (r->page)
        for (const QString &id : r->page->boxes)
            if (Item *item = r->page->doc->item(id))
                if (item->type() == ItemType::Text) r->boxes.push_back(static_cast<TextItem *>(item));
    m_rendered.insert(index, r);
    m_recent.prepend(index);
    while (m_recent.size() > kKeptPages) m_rendered.remove(m_recent.takeLast());
    return r;
}

int PageView::shownTotal(int index) const
{
    const auto found = m_rendered.constFind(index);
    if (found == m_rendered.constEnd() || !found.value()->page || !found.value()->page->showsTotal) return -1;
    return found.value()->page->pageTotal;
}

void PageView::dropRendered(int fromPage)
{
    ++m_layoutSerial;
    for (auto it = m_rendered.begin(); it != m_rendered.end();) {
        if (it.key() >= fromPage) {
            m_recent.removeOne(it.key());
            it = m_rendered.erase(it);
        } else {
            ++it;
        }
    }
}

void PageView::relayout()
{
    if (m_web && !m_relayouting) fitWebWidth();   // (the text is as wide as the window, now)
    if (m_relayouting) return;
    ++m_layoutSerial;
    m_relayouting = true;
    if (!m_doc) {
        m_rects.clear();
        m_rowTops.clear();
        m_content = QSizeF();
        m_relayouting = false;
        return;
    }
    flow::Paginator &pg = m_doc->pager();
    const int known = pg.pagesKnown();
    m_complete = pg.complete();
    const double s = scale();
    const double gap = m_draft || m_web ? 0.0 : kGap;
    const int cols = m_sideToSide ? std::max(1, known) : std::max(1, m_across);
    // The sizes of the pages: while edits wait to be laid out, those of pages not made yet are as they were.
    QVector<QSizeF> sizes(known);
    const QVector<QRectF> before = m_rects;
    const bool settled = pg.settled();
    for (int i = 0; i < known; ++i) {
        if (settled || i < 1) sizes[i] = pg.page(i).size * s;
        else if (i < before.size() && !m_rects[i].isEmpty()) sizes[i] = before[i].size();
        else sizes[i] = sizes[i - 1];
    }
    // Web Layout: the last page ends a little below the text, not 24 inches down.
    if (m_web && settled && m_complete && known > 0 && !m_hf.active && !m_note.active) {
        int page = 0;
        QLineF end;
        if (caretLine(m_doc->story()->characterCount() - 1, &page, &end) && page == known - 1) sizes[page].setHeight(std::min(sizes[page].height(), (end.y2() + 24.0) * s));
    }
    const int rows = (known + cols - 1) / cols;
    QVector<double> rowW(rows, 0.0), rowH(rows, 0.0);
    for (int i = 0; i < known; ++i) {
        const int r = i / cols;
        rowW[r] += sizes[i].width() + (i % cols ? gap : 0);
        rowH[r] = std::max(rowH[r], sizes[i].height());
    }
    double widest = 0;
    for (double w : std::as_const(rowW)) widest = std::max(widest, w);
    const double area = std::max(widest, viewport()->width() - 2 * kMargin);
    m_rects.resize(known);
    m_rowTops.resize(rows);
    double y = kMargin;
    for (int r = 0; r < rows; ++r) {
        m_rowTops[r] = y;
        double x = kMargin + (area - rowW[r]) / 2;
        for (int c = 0; c < cols; ++c) {
            const int i = r * cols + c;
            if (i >= known) break;
            m_rects[i] = QRectF(QPointF(x, y), sizes[i]);
            x += sizes[i].width() + gap;
        }
        y += rowH[r] + gap;
    }
    m_content = QSizeF(area + 2 * kMargin, rows ? y - gap + kMargin : 2 * kMargin);
    const bool changed = known != m_knownPages;
    // (A page that shows the number of pages was made with the number there was: with another, it is made again. So is one that shows the pages bookmarks are on, as far as the pages were
    // laid out when it was made.)
    if (changed)
        for (auto it = m_rendered.begin(); it != m_rendered.end();) {
            if (it.value()->page && (it.value()->page->showsTotal || it.value()->page->showsRefs)) {
                m_recent.removeOne(it.key());
                it = m_rendered.erase(it);
            } else {
                ++it;
            }
        }
    m_knownPages = known;
    setScrollRanges();
    m_relayouting = false;
    if (changed) Q_EMIT pagesChanged();
}

void PageView::setScrollRanges()
{
    const int vw = viewport()->width(), vh = viewport()->height();
    verticalScrollBar()->setRange(0, std::max(0, int(std::ceil(m_content.height())) - vh));
    verticalScrollBar()->setPageStep(vh);
    horizontalScrollBar()->setRange(0, std::max(0, int(std::ceil(m_content.width())) - vw));
    horizontalScrollBar()->setPageStep(vw);
}

void PageView::applyZoomMode()
{
    if (!m_doc || m_mode == ZoomMode::Percent || m_web) return;   // (Web Layout sets the page as wide as the window at the zoom it has: a zoom that fits the page to the window would chase it)
    const QSizeF ps = m_doc->pager().page(std::clamp(topPage(), 0, std::max(0, m_doc->pager().pagesKnown() - 1))).size;
    if (ps.isEmpty()) return;
    const double vw = viewport()->width(), vh = viewport()->height();
    double z = m_zoom;
    const double w = ps.width() * kPointToPixel, h = ps.height() * kPointToPixel;
    if (m_mode == ZoomMode::PageWidth) {
        z = (vw - 2 * kMargin) / w;
    } else if (m_mode == ZoomMode::OnePage) {
        z = std::min((vw - 2 * kMargin) / w, (vh - 2 * kMargin) / h);
    } else {
        z = std::min((vw - 2 * kMargin - kGap * (m_across - 1)) / (m_across * w), (vh - 2 * kMargin - kGap * (m_down - 1)) / (m_down * h));
    }
    z = std::clamp(z, kLeastZoom, kMostZoom);
    if (std::abs(z - m_zoom) > 1e-6) {
        m_zoom = z;
        Q_EMIT zoomChanged(m_zoom);
    }
}

void PageView::setZoom(double zoom)
{
    zoom = std::clamp(zoom, kLeastZoom, kMostZoom);
    m_mode = ZoomMode::Percent;
    m_across = m_down = 1;
    if (std::abs(zoom - m_zoom) < 1e-9) return;
    setSelectObjectsMode(false);
    // The point in the middle of the window stays in the middle.
    const QPointF center(horizontalScrollBar()->value() + viewport()->width() / 2.0, verticalScrollBar()->value() + viewport()->height() / 2.0);
    int page = -1;
    QPointF fraction;
    for (int i = 0; i < m_rects.size(); ++i)
        if (m_rects[i].adjusted(0, -kGap, 0, kGap).contains(center)) {
            page = i;
            fraction = QPointF((center.x() - m_rects[i].left()) / m_rects[i].width(), (center.y() - m_rects[i].top()) / m_rects[i].height());
            break;
        }
    m_zoom = zoom;
    relayout();
    if (page >= 0 && page < m_rects.size()) {
        const QRectF r = m_rects[page];
        horizontalScrollBar()->setValue(int(r.left() + fraction.x() * r.width() - viewport()->width() / 2.0));
        verticalScrollBar()->setValue(int(r.top() + fraction.y() * r.height() - viewport()->height() / 2.0));
    }
    viewport()->update();
    Q_EMIT zoomChanged(m_zoom);
}

void PageView::setZoomMode(ZoomMode mode, int across, int down)
{
    setSelectObjectsMode(false);
    m_mode = mode;
    m_across = mode == ZoomMode::ManyPages ? std::clamp(across, 1, 8) : 1;
    m_down = mode == ZoomMode::ManyPages ? std::clamp(down, 1, 4) : 1;
    if (mode == ZoomMode::Percent) return;
    applyZoomMode();
    relayout();
    if (!m_rects.isEmpty()) {
        // Many pages across start at the top of the page the window was on.
        const int page = std::clamp(topPage(), 0, int(m_rects.size()) - 1);
        verticalScrollBar()->setValue(int(m_rects[page].top() - kMargin));
        horizontalScrollBar()->setValue(0);
    }
    viewport()->update();
    Q_EMIT zoomChanged(m_zoom);
}

void PageView::setFindHighlights(const QVector<QPair<int, int>> &ranges)
{
    QVector<QPair<int, int>> sorted = ranges;   // (the pages find the bands of a place by where they are)
    if (!std::is_sorted(sorted.cbegin(), sorted.cend())) std::sort(sorted.begin(), sorted.end());
    if (sorted == m_findHighlights) return;
    m_findHighlights = sorted;
    viewport()->update();
}

void PageView::setFindSideMatcher(const std::function<QVector<QPair<int, int>>(const QTextDocument *)> &matcher)
{
    m_findSide = matcher;
    viewport()->update();
}

void PageView::setShowMarks(bool on)
{
    m_marks = on;
    if (m_doc) m_doc->setShowHiddenText((shownMarks() & tp::special::Hidden) != 0);
    viewport()->update();
}

void PageView::setAlwaysMarks(int kinds)
{
    m_alwaysMarks = kinds & tp::special::All;
    if (m_doc) m_doc->setShowHiddenText((shownMarks() & tp::special::Hidden) != 0);
    viewport()->update();
}

void PageView::setShowGuides(bool on)
{
    if (m_showGuides == on) return;
    if (!on) cancelGuideDrag();
    m_showGuides = on;
    viewport()->update();
}

void PageView::setShowGridlines(bool on)
{
    m_gridlines = on;
    viewport()->update();
}

void PageView::setFieldShading(int mode)
{
    m_fieldShading = std::clamp(mode, 0, 2);
    m_fieldStory = nullptr;
    m_fieldMarks.clear();
    viewport()->update();
}

void PageView::setShadeFields(bool on)
{
    m_shadeFields = on;
    viewport()->update();
}

void PageView::setGrammarEnabled(bool on)
{
    m_grammarOn = on;
    if (m_grammar) m_grammar->setEnabled(on);
    viewport()->update();
}

void PageView::setSpellingEnabled(bool on)
{
    m_spellOn = on;
    if (m_spell) m_spell->setEnabled(on);
    viewport()->update();
}

void PageView::paginateAll()
{
    if (!m_doc) return;
    m_doc->pager().paginate(-1);
    relayout();
    viewport()->update();
}

void PageView::refresh()
{
    dropRendered(0);
    if (m_mode != ZoomMode::Percent) applyZoomMode();
    relayout();
    viewport()->update();
}

// ---- the background

void PageView::startPagination()
{
    if (m_doc && !m_pagination.isActive() && !m_doc->pager().complete()) m_pagination.start();
}

void PageView::paginationStep()
{
    if (!m_doc) return;
    flow::Paginator &pg = m_doc->pager();
    const bool done = pg.paginateFor(12);
    const int known = pg.pagesKnown();
    if (known != m_knownPages || done != m_complete || (done && !pg.settled())) {
        if (m_mode != ZoomMode::Percent && known != m_knownPages) applyZoomMode();
        relayout();
        viewport()->update();
    }
    if (!done) m_pagination.start();
}

void PageView::documentChanged(int position, int, int added)
{
    if (!m_doc) return;
    if (m_tableMove.active && m_tableMove.floating) m_tableMove = TableMove();   // (the table was changed while it was pulled, from another window or by a command: the pull is over)
    leaveExtendMode();   // (an edit was made to the selection, and the mode is over)
    if (!m_multiEditing) clearMoreRanges();   // (a change that is not made to every range leaves the others: they would be taken out by the next Delete, painted or not)
    m_editEnd = position + added;
    if (m_doc->collapseActive()) QTimer::singleShot(0, this, [this] { if (m_doc) refreshCollapsed(*m_doc); });   // (the paragraphs the collapsed headings hide follow the text)
    const int page = m_doc->pager().pageOfPosition(std::clamp(position, 0, std::max(0, m_doc->story()->characterCount() - 1)));
    dropRendered(std::max(0, page - 1));
    relayout();
    startPagination();
    viewport()->update();
    Q_EMIT contentChanged();
}

// ---- drawing

void PageView::paintEvent(QPaintEvent *e)
{
    QPainter p(viewport());
    const bool dark = uiDark();
    p.fillRect(e->rect(), dark ? QColor(0x26, 0x26, 0x26) : QColor(0xE0, 0xE0, 0xE0));
    if (!m_doc) return;
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const double sx = horizontalScrollBar()->value(), sy = verticalScrollBar()->value();
    const QRectF visible(sx + e->rect().left(), sy + e->rect().top(), e->rect().width(), e->rect().height());
    const double s = scale();
    flow::Paginator &pg = m_doc->pager();
    const int cols = m_sideToSide ? std::max(1, m_knownPages) : std::max(1, m_across);
    // (The misspelled words of the pages are found within a few milliseconds; what is left waits for idle time.)
    SpellCheck::Pass spellingTime(*m_spell, 6);
    std::unique_ptr<SpellCheck::Pass> headerSpellingTime;
    if (m_hfSpell) headerSpellingTime = std::make_unique<SpellCheck::Pass>(*m_hfSpell, 6);
    // The first row that reaches into the window.
    int firstRow = int(std::upper_bound(m_rowTops.begin(), m_rowTops.end(), visible.top()) - m_rowTops.begin()) - 1;
    firstRow = std::max(0, firstRow);
    if (firstRow > 0) --firstRow;   // (a row above may be taller than its top says)
    bool recount = false;
    for (int i = firstRow * cols; i < m_rects.size(); ++i) {
        const QRectF r = m_rects[i];
        if (r.top() > visible.bottom()) break;
        if (!r.intersects(visible)) continue;
        const QRectF dev = r.translated(-sx, -sy);
        // The page's shadow and its paper.
        if (!m_draft && !m_web)
            for (int k = 4; k >= 1; --k) p.fillRect(dev.adjusted(k, k, k, k), QColor(0, 0, 0, dark ? 28 : 14));
        p.fillRect(dev, Qt::white);
        const auto page = rendered(i);
        if (!page) {
            recount = true;
            continue;
        }
        if (page->page) {
            p.save();
            p.setClipRect(dev);
            p.translate(dev.topLeft());
            p.scale(s, s);
            PageDrawing d;
            d.marks = shownMarks() != 0;
            d.markKinds = shownMarks();
            d.gridlines = m_gridlines;
            d.shadeFields = m_shadeFields;
            d.draft = m_draft || m_web;
            d.filtersLater = true;   // (the view draws again when a picture's filters are done)
            d.found = m_findHighlights.isEmpty() ? nullptr : &m_findHighlights;
            if (m_doc && !m_hf.active && !m_note.active) d.controls = &controlMarks();
            if (m_doc && m_fieldShading && !m_hf.active && !m_note.active) d.fields = &fieldMarks();
            if (m_doc && !m_readOnly && !m_partsOpen && m_partsShaded && !m_hf.active && !m_note.active) d.parts = &partMarks();
            d.foundIn = m_findSide;
            d.pageCount = std::max(1, m_knownPages);
            if (m_hf.active) {
                d.editedStory = m_hf.story;
                d.editFooter = m_hf.footer;
                d.hideBody = !m_showBodyInHeader;
                d.pageColor = m_doc ? m_doc->pageColor() : QColor();
                d.editSpelling = m_hfSpell.get();
                d.editTypingAt = !m_cursor.hasSelection() && m_cursor.position() == m_editEnd ? m_cursor.position() : -1;
                if (m_cursor.hasSelection()) {
                    d.editSelFrom = m_cursor.selectionStart();
                    d.editSelTo = m_cursor.selectionEnd();
                }
            } else if (m_note.active) {
                // (A note is edited where it stands: the text of the page is not dimmed, and its own misspelled words show.)
                d.spelling = m_spell.get();
                d.grammar = m_grammar.get();
                d.editedStory = m_note.story;
                d.editIsNote = true;
                d.editSpelling = m_hfSpell.get();
                d.editTypingAt = !m_cursor.hasSelection() && m_cursor.position() == m_editEnd ? m_cursor.position() : -1;
                if (m_cursor.hasSelection()) {
                    d.editSelFrom = m_cursor.selectionStart();
                    d.editSelTo = m_cursor.selectionEnd();
                }
            } else {
                d.spelling = m_spell.get();
                d.grammar = m_grammar.get();
                d.typingAt = !m_cursor.hasSelection() && m_cursor.position() == m_editEnd ? m_cursor.position() : -1;
                if (m_cursor.hasSelection()) {
                    d.selectionFrom = m_cursor.selectionStart();
                    d.selectionTo = m_cursor.selectionEnd();
                }
                for (const QTextCursor &c : std::as_const(m_more))
                    if (c.hasSelection()) d.selectionMore.push_back({c.selectionStart(), c.selectionEnd()});
            }
            paintPage(&p, *page->page, &page->layouts, d);
            paintPickedNumbers(p, i);
            if (m_reviewMarks.changeBars || m_reviewMarks.formatBars || m_reviewMarks.comments || m_reviewMarks.deletions || m_reviewMarks.carets) paintReviewMarks(p, *page);
            paintBarcodeFields(p, i);
            p.restore();
            if (!m_draft && !m_web) paintDrawingGrid(p, i);
        }
        if (m_web) continue;   // (no end of a page is shown)
        if (m_draft) {
            // The end of a page is a dotted line, named where the next page begins a section or the break was asked for.
            if (i + 1 < m_knownPages) {
                const auto &next = pg.page(i + 1).start;
                const QString name = next.firstOfSection ? tr("Section Break") : next.hard ? tr("Page Break") : QString();
                p.setPen(QPen(QColor(0x60, 0x60, 0x60, dark ? 200 : 160), 1, Qt::DotLine));
                const double y = dev.bottom() - 0.5;
                if (name.isEmpty()) {
                    p.drawLine(QPointF(dev.left(), y), QPointF(dev.right(), y));
                } else {
                    const QFontMetricsF fm(font());
                    const double w = fm.horizontalAdvance(name) + 16, mid = dev.center().x();
                    p.drawLine(QPointF(dev.left(), y), QPointF(dev.right(), y));
                    p.drawText(QRectF(mid - w / 2, y - fm.height() - 1, w, fm.height()), Qt::AlignCenter, name);
                }
            }
            continue;
        }
        p.setPen(QPen(QColor(0, 0, 0, dark ? 90 : 50), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(dev.adjusted(0.5, 0.5, -0.5, -0.5));
    }
    paintPictureHandles(p);
    paintGuides(p);
    paintSnapLines(p);
    if (m_columnDrag.active && m_columnDrag.page >= 0 && m_columnDrag.page < m_rects.size()) {
        // The line where the border would be.
        const QRectF &pr = m_rects[m_columnDrag.page];
        const double x = pr.left() + m_columnDrag.nowX * s - sx, y0 = pr.top() + m_columnDrag.top * s - sy, y1 = pr.top() + m_columnDrag.bottom * s - sy;
        const double y = pr.top() + m_columnDrag.nowY * s - sy;
        p.setRenderHint(QPainter::Antialiasing, false);
        QPen pen(QColor(0x2B, 0x57, 0xB5), 1, Qt::DashLine);
        p.setPen(pen);
        if (m_columnDrag.whole) {
            const double x2 = pr.left() + (m_columnDrag.right + m_columnDrag.nowX - m_columnDrag.startX) * s - sx;
            p.drawLine(QPointF(x2, y0), QPointF(x2, y1));
        } else if (m_columnDrag.row) p.drawLine(QPointF(pr.left() + m_columnDrag.left * s - sx, y), QPointF(pr.left() + m_columnDrag.right * s - sx, y));
        else p.drawLine(QPointF(x, y0), QPointF(x, y1));
    }
    {
        // The table's resize handle.
        QRectF box, table;
        int page = 0, position = 0;
        bool floating = false;
        if (tableHandle(&box, &page, &position, &table, &floating) && !floating && page < m_rects.size()) {
            const QRectF pr = m_rects[page].translated(-sx, -sy);
            QRectF b(pr.left() + box.left() * s, pr.top() + box.top() * s, std::max(6.0, box.width() * s), std::max(6.0, box.height() * s));
            if (m_columnDrag.active && m_columnDrag.whole) b.moveTo(pr.left() + (m_columnDrag.right + (m_columnDrag.nowX - m_columnDrag.startX)) * s, b.top());
            p.save();
            p.setRenderHint(QPainter::Antialiasing, false);
            p.setBrush(Qt::white);
            p.setPen(QPen(uiAccent(), 1));
            p.drawRect(b);
            p.restore();
        }
    }
    {
        // The table's move handle (a square with a cross of arrows), and while the table is pulled, a line before the paragraph it would go to.
        QRectF box, table;
        int page = 0, position = 0;
        if (moveHandle(&box, &page, &position, &table) && page < m_rects.size()) {
            const QRectF pr = m_rects[page].translated(-sx, -sy);
            const QRectF b(pr.left() + box.left() * s, pr.top() + box.top() * s, std::max(6.0, box.width() * s), std::max(6.0, box.height() * s));
            p.save();
            p.setRenderHint(QPainter::Antialiasing, false);
            p.setBrush(Qt::white);
            p.setPen(QPen(uiAccent(), 1));
            p.drawRect(b);
            const QPointF c = b.center();
            const double arm = b.width() / 2 - 1.5;
            p.drawLine(QPointF(c.x() - arm, c.y()), QPointF(c.x() + arm, c.y()));
            p.drawLine(QPointF(c.x(), c.y() - arm), QPointF(c.x(), c.y() + arm));
            p.restore();
        }
        if (m_tableMove.active && m_tableMove.moved && m_tableMove.floating && m_tableMove.page < m_rects.size()) {
            // (the table as it would be set: its outline where the pull has brought it)
            const QRectF pr = m_rects[m_tableMove.page].translated(-sx, -sy);
            const QRectF at = m_tableMove.table.translated(m_tableMove.pull);
            p.save();
            p.setPen(QPen(uiAccent(), 2, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(pr.left() + at.left() * s, pr.top() + at.top() * s, at.width() * s, at.height() * s));
            p.restore();
        }
        if (m_tableMove.active && m_tableMove.moved && !m_tableMove.floating && m_tableMove.target >= 0) {
            int tp = 0;
            QLineF line;
            if (caretLine(m_tableMove.target, &tp, &line) && tp < m_rects.size()) {
                const QRectF pr = m_rects[tp].translated(-sx, -sy);
                p.save();
                p.setPen(QPen(uiAccent(), 2));
                const double y = pr.top() + line.y1() * s;
                p.drawLine(QPointF(pr.left() + 36 * s, y), QPointF(pr.right() - 36 * s, y));
                p.restore();
            }
        }
    }
    if (m_guideRow >= 0) {
        p.save();
        p.setPen(QPen(uiAccent(), 1, Qt::DashLine));
        p.drawLine(0, m_guideRow, viewport()->width(), m_guideRow);
        p.restore();
    }
    if (m_marquee.active) {
        p.save();
        p.setPen(QPen(uiAccent(), 1, Qt::DashLine));
        p.drawRect(QRect(m_marquee.from, m_marquee.to).normalized());
        p.restore();
    }
    if (m_toolDrag.active && !m_shapeDraw.isEmpty() && m_toolDrag.page >= 0 && m_toolDrag.page < m_rects.size()) {
        // The shape being drawn: its box (or a line) as the drag would make it now.
        const double s = scale();
        const QRectF pr = m_rects[m_toolDrag.page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
        const auto ends = shapeDragEnds(m_shapeDraw, m_toolDrag.from, m_toolDrag.to, QApplication::keyboardModifiers() & Qt::ShiftModifier);
        const QPointF a(pr.left() + ends.first.x() * s, pr.top() + ends.first.y() * s), b(pr.left() + ends.second.x() * s, pr.top() + ends.second.y() * s);
        p.save();
        p.setPen(QPen(uiAccent(), 1, Qt::DashLine));
        if (m_shapeDraw == QLatin1String("line") || m_shapeDraw.endsWith(QLatin1String("Connector1")) || m_shapeDraw.startsWith(QLatin1String("bentConnector")) || m_shapeDraw.startsWith(QLatin1String("curvedConnector"))) p.drawLine(a, b);
        else p.drawRect(QRectF(a, b).normalized());
        p.restore();
    } else
    if (m_toolDrag.active && m_toolDrag.page >= 0 && m_toolDrag.page < m_rects.size()) {
        // What the pen or the eraser is drawing: a rectangle (a new table) or a line.
        const double s = scale();
        const QRectF pr = m_rects[m_toolDrag.page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
        const QPointF a(pr.left() + m_toolDrag.from.x() * s, pr.top() + m_toolDrag.from.y() * s), b(pr.left() + m_toolDrag.to.x() * s, pr.top() + m_toolDrag.to.y() * s);
        p.save();
        p.setPen(QPen(QColor(0x2B, 0x57, 0xB5), 1, Qt::DashLine));
        const QTextBlock under = m_doc && m_toolDrag.position >= 0 && m_toolDrag.position < m_doc->story()->characterCount() ? m_doc->story()->findBlock(m_toolDrag.position) : QTextBlock();
        if (m_tableTool == TableTool::PaintBorder) {
            // The way the pen has gone, in the pen's color (the automatic one is black), as wide as its line on the screen.
            QColor shown = m_borderPen.visible() && m_borderPen.color.isValid() ? m_borderPen.color : QColor(0, 0, 0);
            if (!m_borderPen.visible()) shown = QColor(0xC0, 0x39, 0x2B);
            p.setPen(QPen(shown, std::max(1.0, m_borderPen.width * s), m_borderPen.visible() ? Qt::SolidLine : Qt::DashLine));
            QPolygonF way;
            for (const QPointF &pt : m_toolDrag.path) way << QPointF(pr.left() + pt.x() * s, pr.top() + pt.y() * s);
            p.drawPolyline(way);
        } else
        if (m_tableTool == TableTool::Draw && under.isValid() && !inTable(under)) p.drawRect(QRectF(a, b).normalized());
        else p.drawLine(a, b);
        p.restore();
    }
    if (!m_hf.active && !m_note.active && !m_draft) paintCollapseMarks(p, e->rect());
    ComposingText::Look composing;
    if (QRectF at, bounds; m_composing.active() && composingPlace(&at, &bounds, &composing)) m_composing.paint(p, at, bounds, composing);
    // The caret.
    if (m_caretOn && !m_composing.active() && (hasFocus() || m_caretWithoutFocus) && !m_cursor.hasSelection()) {
        QRect r;
        if (caretRect(&r) && r.intersects(e->rect())) {
            p.setRenderHint(QPainter::Antialiasing, false);
            p.fillRect(QRect(r.x(), r.y(), std::max(1, int(std::lround(devicePixelRatioF() > 1 ? 1.5 : 1))), r.height()), QColor(0, 0, 0));
        }
    }
    if (recount || pg.pagesKnown() != m_knownPages) QTimer::singleShot(0, this, [this] {
        relayout();
        viewport()->update();
    });
}

// ---- collapse and expand headings

// The triangle by a heading sits in the margin, left of the paragraph's first line.
QRect PageView::collapseMark(int headingPosition)
{
    QRect r;
    if (!m_doc || !positionRect(headingPosition, &r)) return QRect();
    const int side = std::clamp(r.height() * 3 / 4, 10, 16);
    return QRect(r.left() - side - 8, r.top() + (r.height() - side) / 2, side, side);
}

int PageView::headingAt(const QPoint &viewportPos)
{
    if (!m_doc || m_hf.active || m_note.active || m_draft) return -1;
    const Hit hit = hitAt(viewportPos);
    if (hit.page < 0 || areaOf(hit) != Area::Body) return -1;
    const int at = positionAt(hit);
    if (at < 0 || m_cursor.document() != m_doc->story()) return -1;
    const int start = m_doc->story()->findBlock(at).position();
    if (headingLevelAt(*m_doc, start) < 0) return -1;
    QRect line;
    if (!positionRect(start, &line)) return -1;
    return viewportPos.y() >= line.top() && viewportPos.y() <= line.bottom() ? start : -1;
}

bool PageView::toggleHeadingCollapsed(int position)
{
    if (!m_doc || m_hf.active || m_note.active) return false;
    const int start = m_doc->story()->findBlock(position).position();
    const bool collapse = !headingCollapsed(*m_doc, start);
    if (!setHeadingCollapsed(*m_doc, start, collapse)) return false;
    // (A caret in what is hidden now goes to the heading.)
    if (collapse && hiddenByCollapse(*m_doc, m_cursor.position())) {
        m_cursor.setPosition(start);
        caretMoved();
    }
    viewport()->update();
    return true;
}

// A triangle for the heading the pointer is on (pointing down), and one for each heading that is collapsed (pointing right), among those on the screen.
void PageView::paintCollapseMarks(QPainter &p, const QRect &clip)
{
    if (!m_doc || (m_collapseHover < 0 && !m_doc->collapseActive())) return;
    QVector<int> shown;
    if (m_collapseHover >= 0) shown << m_collapseHover;
    if (m_doc->collapseActive()) {
        flow::Paginator &pg = m_doc->pager();
        const int known = pg.pagesKnown();
        if (known > 0) {
            const int first = std::clamp(topPage(), 0, known - 1);
            int stop = std::min(known - 1, first + 2);
            const int from = pg.page(first).start.pos;
            const int to = stop + 1 < known ? pg.page(stop + 1).start.pos : m_doc->story()->characterCount();
            int looked = 0;
            for (QTextBlock b = m_doc->story()->findBlock(from); b.isValid() && b.position() < to && looked < 20000; b = b.next(), ++looked)
                if (headingCollapsed(*m_doc, b.position()) && b.position() != m_collapseHover) shown << b.position();
        }
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    for (const int at : std::as_const(shown)) {
        const QRect box = collapseMark(at);
        if (box.isEmpty() || !box.adjusted(-2, -2, 2, 2).intersects(clip)) continue;
        const bool open = !headingCollapsed(*m_doc, at);
        const QPointF c = box.center();
        const double h = box.width() * 0.32;
        QPolygonF tri;
        if (open) tri << QPointF(c.x() - h, c.y() - h * 0.6) << QPointF(c.x() + h, c.y() - h * 0.6) << QPointF(c.x(), c.y() + h * 0.9);
        else tri << QPointF(c.x() - h * 0.6, c.y() - h) << QPointF(c.x() + h * 0.9, c.y()) << QPointF(c.x() - h * 0.6, c.y() + h);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x60, 0x60, 0x60));
        p.drawPolygon(tri);
    }
    p.restore();
}

// ---- marks for review

void PageView::setReviewMarks(const ReviewMarks &marks)
{
    if (marks == m_reviewMarks) return;
    m_reviewMarks = marks;
    m_reviewCache.revision = -1;
    viewport()->update();
}

// What the marks of the page that shows [lo, hi] of the story are made from: looked through for that stretch alone, and kept until the text changes.
const PageView::ReviewCache::PageMarks &PageView::reviewMarksOf(int storyFrom, int lo, int hi)
{
    const int revision = m_doc->story()->revision();
    if (m_reviewCache.revision != revision || m_reviewCache.doc != m_doc) {
        m_reviewCache = ReviewCache();
        m_reviewCache.revision = revision;
        m_reviewCache.doc = m_doc;
    }
    ReviewCache::PageMarks &pm = m_reviewCache.pages[storyFrom];
    if (pm.hi >= hi && pm.lo <= lo && pm.hi != 0) return pm;
    pm = ReviewCache::PageMarks();
    pm.lo = lo;
    pm.hi = hi;
    QVector<std::pair<int, int>> spans, formats;
    for (const Revision &r : revisionsIn(m_doc->story(), lo, hi, 4000)) {
        const bool formatting = r.isFormatting();
        (formatting ? formats : spans).push_back({r.from, std::max(r.to, r.from + 1)});
        if (m_reviewMarks.deletions && (r.kind == Revision::Deletion || r.kind == Revision::MovedFrom)) {
            const QString words = revisionText(m_doc->story(), r, 60);
            if (!words.isEmpty()) pm.deletions.push_back({r.from, QString(), words, tp::revisionColor(m_doc->reviewerIndex(r.author)), false});
        }
        if (m_reviewMarks.carets && (r.kind == Revision::Deletion || r.kind == Revision::MovedFrom)) pm.carets.push_back(r.from);
    }
    auto joined = [](QVector<std::pair<int, int>> in, QVector<std::pair<int, int>> *out) {
        std::sort(in.begin(), in.end());
        for (const auto &sp : std::as_const(in)) {
            if (!out->isEmpty() && sp.first <= out->last().second) out->last().second = std::max(out->last().second, sp.second);
            else out->push_back(sp);
        }
    };
    joined(spans, &pm.spans);
    joined(formats, &pm.formatSpans);
    if (m_reviewMarks.comments) {
        for (const Comment &c : commentsIn(*m_doc, lo, hi)) {
            const QString initials = c.initials.isEmpty() ? c.author.left(2) : c.initials;
            pm.comments.push_back({c.reference, initials, c.text, tp::revisionColor(m_doc->reviewerIndex(c.author)), c.done});
        }
    }
    return pm;
}

// Beside the lines of a page: a bar in the margin by each line a change touches, a balloon for each comment (and each deletion, where deletions are shown in balloons) at the right.
void PageView::paintReviewMarks(QPainter &p, Rendered &r)
{
    if (!m_doc || !r.page || r.boxes.isEmpty() || m_hf.active) return;
    const LayoutCache::FrameLayout fl = r.layouts.textFrame(*r.page->doc, *r.boxes.first(), r.page->number, RenderOptions());
    if (!fl.layout) return;
    const double pageWidth = r.page->size.width();
    // The lines of the page, and the stretch of the text they show.
    struct Line { const TextItem *box; QRectF rect; int a, b; };
    QVector<Line> lines;
    int lo = std::numeric_limits<int>::max(), hi = 0;
    for (int f = 0; f < r.boxes.size(); ++f)
        for (const auto &line : fl.layout->lineInfo(f)) {
            const int a = line.docPos + r.page->storyFrom, b = std::max(line.docEnd, line.docPos + 1) + r.page->storyFrom;
            lines.push_back({r.boxes[f], line.rect, a, b});
            lo = std::min(lo, a);
            hi = std::max(hi, b);
        }
    if (lines.isEmpty()) return;
    const ReviewCache::PageMarks &marks = reviewMarksOf(r.page->storyFrom, lo, hi);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    // The bars go where the person chose: left, right, or the page's outside (the right of an odd page and the left of an even one), in the color chosen.
    const tp::RevisionMarkup &look = tp::revisionMarkup();
    const int placing = look.bars;
    const bool rightBar = placing == tp::RevisionMarkup::BarsRight || (placing == tp::RevisionMarkup::BarsOutside && r.page->number % 2 == 1);
    const QColor barColor = look.barColor.isValid() ? look.barColor : QColor(0xC0, 0x39, 0x2B);
    double lastBottom = -1e9;
    for (int lineAt = 0; lineAt < lines.size(); ++lineAt) {
        const Line &line = lines[lineAt];
        const TextItem *box = line.box;
        const double marginRight = pageWidth - box->rect.right();
        // (The marks that end a paragraph, a comment's among them, are in no line: they belong to the line before them.)
        const int a = line.a, b = lineAt + 1 < lines.size() ? std::max(line.b, lines[lineAt + 1].a) : line.b;
        const double top = box->rect.top() + line.rect.top(), height = std::max(1.0, line.rect.height());
        // The first span that ends after the line begins.
        auto bar = [&](const QVector<std::pair<int, int>> &spans) {
            auto it = std::lower_bound(spans.begin(), spans.end(), a, [](const std::pair<int, int> &sp, int v) { return sp.second <= v; });
            if (it != spans.end() && it->first < b) p.fillRect(QRectF(rightBar ? box->rect.right() + 5.4 : box->rect.left() - 7, top, 1.6, height), barColor);
        };
        if (placing != tp::RevisionMarkup::BarsNone) {
            if (m_reviewMarks.changeBars) bar(marks.spans);
            if (m_reviewMarks.formatBars) bar(marks.formatSpans);
        }
        for (const int at : marks.carets) {
            if (at < a || at >= b) continue;
            int frame = 0;
            QRectF caret;
            if (!fl.layout->caretRect(at - r.page->storyFrom, &frame, &caret) || frame < 0 || frame >= r.boxes.size() || r.boxes[frame] != box) continue;
            const double x = box->rect.left() + caret.x(), y = top + height;
            QPainterPath mark;
            mark.moveTo(x - 2.5, y + 2.5);
            mark.lineTo(x, y - 0.5);
            mark.lineTo(x + 2.5, y + 2.5);
            p.setPen(QPen(tp::revisionColor(0), 0.9));
            p.setBrush(Qt::NoBrush);
            p.drawPath(mark);
        }
        if (marginRight >= 30) {
            auto balloon = [&](const ReviewCache::Mark &m, bool deletion) {
                if (m.at < a || m.at >= b) return;
                const double w = std::min(marginRight - 8, 120.0);
                QFont font = p.font();
                font.setPointSizeF(6.5);
                p.setFont(font);
                const QString shown = deletion ? QCoreApplication::translate("jp::write::PageView", "Deleted: %1").arg(m.text) : m.initials + QStringLiteral(": ") + m.text;
                const QRectF want(box->rect.right() + 6, std::max(top, lastBottom + 2), w, 0);
                const QRectF text = p.boundingRect(want.adjusted(3, 2, -3, 0).adjusted(0, 0, 0, 80), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, shown.left(120));
                const QRectF box2(want.left(), want.top(), w, std::min(78.0, text.height() + 5));
                QColor fill = m.color;
                fill.setAlpha(m.done ? 28 : 55);
                p.setPen(QPen(m.color, 0.7));
                p.setBrush(fill);
                p.drawRoundedRect(box2, 3, 3);
                p.setPen(m.done ? QColor(0x70, 0x70, 0x70) : QColor(0x20, 0x20, 0x20));
                p.drawText(box2.adjusted(3, 2, -3, -1), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, shown.left(120));
                lastBottom = box2.bottom();
            };
            for (const auto &c : marks.comments) balloon(c, false);
            for (const auto &d : marks.deletions) balloon(d, true);
        }
    }
    p.restore();
}

void PageView::resizeEvent(QResizeEvent *e)
{
    QAbstractScrollArea::resizeEvent(e);
    if (m_mode != ZoomMode::Percent) applyZoomMode();
    relayout();
}

void PageView::scrollContentsBy(int, int) { viewport()->update(); }

QImage PageView::pageImage(int index, int width, bool drawings)
{
    const auto page = rendered(index);
    if (!page || !page->page) return QImage();
    const QSizeF size = page->page->size;
    QImage img(QSize(width, std::max(1, int(std::lround(width * size.height() / size.width())))), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.scale(img.width() / size.width(), img.height() / size.height());
    PageDrawing d;
    d.pageCount = std::max(1, m_knownPages);
    d.output = true;
    d.drawings = drawings;
    paintPage(&p, *page->page, &page->layouts, d);
    // (A picture of the page is the page as the window shows it: the marks for review are on it.)
    if (m_reviewMarks.changeBars || m_reviewMarks.formatBars || m_reviewMarks.comments || m_reviewMarks.deletions || m_reviewMarks.carets) paintReviewMarks(p, *page);
    return img;
}

// ---- the caret and the mouse

bool PageView::caretLine(int position, int *pageOut, QLineF *line)
{
    if (!m_doc) return false;
    if (m_hf.active || m_note.active) return hfCaretLine(position, pageOut, line);
    flow::Paginator &pg = m_doc->pager();
    const int home = pg.pageOfPosition(std::clamp(position, 0, std::max(0, m_doc->story()->characterCount() - 1)));
    QVector<int> candidates;
    // (A row of a table that goes over page breaks is on every page that starts in it: the page that has the part with the position's line is the one to look on first.)
    const int direct = pg.pageOfTablePosition(std::clamp(position, 0, std::max(0, m_doc->story()->characterCount() - 1)));
    if (direct >= 0) candidates << direct;
    candidates << home << home - 1 << home + 1;
    for (int page : candidates) {
        if (page < 0) continue;
        const auto r = rendered(page);
        if (!r || !r->page) continue;
        // A position in a cell of a table is where the table's own layout of it puts it.
        for (const auto &fragment : r->page->tables) {
            QLineF cellLine;
            if (fragment->caretLine(position, &cellLine)) {
                *line = cellLine;
                *pageOut = page;
                return true;
            }
        }
        // A position in a frame's text is where the frame's box draws it.
        if (FrameSpot spot; frameSpotAt(*r, position, &spot)) {
            int frame = -1;
            QRectF rect;
            if (spot.fl.layout->caretRect(spot.inFrame, &frame, &rect)) {
                const double x = spot.box->rect.left() + rect.x();
                *line = QLineF(x, spot.box->rect.top() + rect.top(), x, spot.box->rect.top() + rect.bottom());
                *pageOut = page;
                return true;
            }
        }
        if (r->boxes.isEmpty()) continue;
        const int inPage = position - r->page->storyFrom;
        if (inPage < 0) continue;
        const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *r->boxes.first(), r->page->number, RenderOptions());
        if (!fl.layout) continue;
        int frame = -1;
        QRectF rect;
        if (!fl.layout->caretRect(inPage, &frame, &rect) || frame < 0 || frame >= r->boxes.size()) continue;
        const TextItem *box = r->boxes[frame];
        const double x = box->rect.left() + rect.x();
        *line = QLineF(x, box->rect.top() + rect.top(), x, box->rect.top() + rect.bottom());
        *pageOut = page;
        return true;
    }
    return false;
}

bool PageView::caretRect(QRect *rect) { return positionRect(m_cursor.position(), rect); }

bool PageView::positionRect(int position, QRect *rect)
{
    int page = 0;
    QLineF line;
    if (!caretLine(position, &page, &line) || page >= m_rects.size()) return false;
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    *rect = QRectF(pr.left() + line.x1() * s, pr.top() + line.y1() * s, 1, (line.y2() - line.y1()) * s).toAlignedRect();
    return true;
}

bool PageView::tableHandle(QRectF *box, int *page, int *cellPosition, QRectF *table, bool *floating, flow::TableFragment::PlacedFrom *from)
{
    if (!m_doc || m_hf.active || m_note.active || !inTable(m_cursor.block())) return false;
    QLineF line;
    int at = 0;
    if (!caretLine(m_cursor.position(), &at, &line)) return false;
    const auto rendered_ = rendered(at);
    if (!rendered_ || !rendered_->page) return false;
    const double side = 8.0 / std::max(0.1, scale());
    for (const auto &fragment : rendered_->page->tables) {
        if (fragment->cellRect(m_cursor.position()).isEmpty()) continue;
        if (fragment->floating && !write::tablePullable(*fragment, m_cursor.position())) continue;   // (a table the layout sets at a place that a pull cannot set has no handle)
        if (floating) *floating = fragment->floating;
        if (from) *from = fragment->placedFrom;
        const QRectF rect = fragment->rect();
        *box = QRectF(rect.right() + 1.0 / std::max(0.1, scale()), rect.bottom() + 1.0 / std::max(0.1, scale()), side, side);
        *page = at;
        *cellPosition = m_cursor.position();
        *table = rect;
        return true;
    }
    return false;
}

void PageView::finishBorderPaint(const ToolDrag &drag)
{
    const auto r = rendered(drag.page);
    if (!m_doc || editsBlockedAtSelection() || !r || !r->page || drag.path.empty()) return;
    if (m_hf.active && (toolsBlocked() || m_note.active)) return;
    const WriteDoc::StepName stepName(*m_doc, tr("Borders"));
    const double reach = 4.0 / std::max(0.1, scale());
    // The table under the start of the drag; of tables inside tables (which the page does not list: each is among the cells of the table it is in), the innermost (the smallest).
    std::vector<flow::PaintCell> cells;
    double smallest = 0;
    int depth = 0;
    bool found = false;
    // (while a header or footer is edited, the tables of its story on the page: the same table on every page that shows it)
    QVector<std::shared_ptr<flow::TableFragment>> inHeader;
    if (m_hf.active)
        for (int i = 0; i < r->page->furnitureTables.size(); ++i)
            if (r->page->furnitureTableSources.value(i) == m_hf.story) inHeader.push_back(r->page->furnitureTables[i]);
    for (const auto &fragment : m_hf.active ? inHeader : r->page->tables)
        fragment->forTables([&](const flow::TableFragment &table, int cellsDeep) {
            const QRectF rect = table.rect(), box = rect.adjusted(-reach, -reach, reach, reach);
            if (!box.contains(drag.path.front()) || (found && rect.width() * rect.height() >= smallest)) return;
            found = true;
            smallest = rect.width() * rect.height();
            depth = cellsDeep;
            cells.clear();
            for (const flow::TableFragment::CellBox &cb : table.cellBoxes()) cells.push_back({cb.box, cb.from, cb.continued, cb.continues});
        });
    QVector<write::BorderEdge> edges;
    if (found)
        for (const flow::PaintedSide &s : flow::sidesUnderPath(cells, drag.path, reach))
            edges.push_back({s.key, s.side == flow::CellSide::Top ? write::BorderSide::Top : s.side == flow::CellSide::Left ? write::BorderSide::Left : s.side == flow::CellSide::Bottom ? write::BorderSide::Bottom : write::BorderSide::Right});
    m_doc->tableNotice.clear();
    if (!edges.isEmpty() && write::paintBorderEdges(*m_doc, edges, m_borderPen, depth, m_hf.active ? m_hf.story : nullptr)) {
        refresh();
        caretMoved();
        Q_EMIT contentChanged();
    } else if (edges.isEmpty()) {
        Q_EMIT notice(QCoreApplication::translate("jp::write::PageView", "Drag along the lines of a table to draw or erase its borders."));
    }
}

bool PageView::moveHandle(QRectF *box, int *page, int *cellPosition, QRectF *table, bool *floating, flow::TableFragment::PlacedFrom *from)
{
    QRectF resize;
    if (editsBlockedAtSelection() || !tableHandle(&resize, page, cellPosition, table, floating, from)) return false;   // (a document held for reading, or protected, has none)
    const double side = 8.0 / std::max(0.1, scale());
    *box = QRectF(table->left() - side - 1.0 / std::max(0.1, scale()), table->top() - side - 1.0 / std::max(0.1, scale()), side, side);
    return true;
}

bool PageView::moveHandleInView(QRect *box)
{
    QRectF b, table;
    int page = 0, position = 0;
    if (!moveHandle(&b, &page, &position, &table) || page >= m_rects.size()) return false;
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    *box = QRectF(pr.left() + b.left() * s, pr.top() + b.top() * s, std::max(6.0, b.width() * s), std::max(6.0, b.height() * s)).toAlignedRect();
    return true;
}

bool PageView::cellBoxesInView(QVector<QPair<int, QRect>> *cells)
{
    QRectF b, table;
    int page = 0, position = 0;
    if (!moveHandle(&b, &page, &position, &table) || page >= m_rects.size()) return false;
    const auto r = rendered(page);
    if (!r || !r->page) return false;
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    for (const auto &fragment : r->page->tables) {
        if (fragment->floating || fragment->cellRect(position).isEmpty()) continue;
        for (const flow::TableFragment::CellBox &cb : fragment->cellBoxes())
            cells->push_back({cb.from, QRectF(pr.left() + cb.box.left() * s, pr.top() + cb.box.top() * s, cb.box.width() * s, cb.box.height() * s).toAlignedRect()});
        return true;
    }
    return false;
}

bool PageView::sideCellBoxesForTest(int page, QVector<QPair<int, QRect>> *cells)
{
    if (!m_hf.active || page < 0 || page >= m_rects.size()) return false;
    const auto r = rendered(page);
    if (!r || !r->page) return false;
    const double s = scale();
    const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    bool any = false;
    for (int i = 0; i < r->page->furnitureTables.size(); ++i) {
        if (r->page->furnitureTableSources.value(i) != m_hf.story) continue;
        for (const flow::TableFragment::CellBox &cb : r->page->furnitureTables[i]->cellBoxes())
            cells->push_back({cb.from, QRectF(pr.left() + cb.box.left() * s, pr.top() + cb.box.top() * s, cb.box.width() * s, cb.box.height() * s).toAlignedRect()});
        any = true;
    }
    return any;
}

bool PageView::tableHandleAt(const QPoint &vp, ColumnDrag *found)
{
    QRectF box, table;
    int page = 0, position = 0;
    bool floating = false;
    if (!tableHandle(&box, &page, &position, &table, &floating) || floating) return false;   // (a table with text around it has the move handle only)
    const Hit hit = hitAt(vp);
    if (hit.page != page || !box.adjusted(-2, -2, 2, 2).contains(hit.point)) return false;
    ColumnDrag d;
    d.whole = true;
    d.position = position;
    d.page = page;
    d.width = table.width();
    d.startX = d.nowX = hit.point.x();
    d.startY = d.nowY = hit.point.y();
    d.top = table.top();
    d.bottom = table.bottom();
    d.left = table.left();
    d.right = table.right();
    *found = d;
    return true;
}

bool PageView::columnBorderAt(const QPoint &vp, ColumnDrag *found)
{
    if (!m_doc || m_note.active) return false;
    const Hit hit = hitAt(vp);
    if (hit.page < 0) return false;
    const auto page = rendered(hit.page);
    if (!page || !page->page) return false;
    const double tolerance = 3.0 / std::max(0.1, scale());
    // While a header or footer is open for editing, its tables are the ones that have borders to pull (the text's are not edited then); each page that shows it has the same story's table.
    QVector<std::shared_ptr<flow::TableFragment>> inHeader;
    if (m_hf.active)
        for (int i = 0; i < page->page->furnitureTables.size(); ++i)
            if (page->page->furnitureTableSources.value(i) == m_hf.story) inHeader.push_back(page->page->furnitureTables[i]);
    const QVector<std::shared_ptr<flow::TableFragment>> &tables = m_hf.active ? inHeader : page->page->tables;
    for (const auto &fragment : tables) {
        if (fragment->floating) continue;
        const QRectF rect = fragment->rect();
        if (hit.point.y() < rect.top() || hit.point.y() > rect.bottom()) continue;
        if (hit.point.x() < rect.left() - tolerance || hit.point.x() > rect.right() + tolerance) continue;
        // (a cell that spans more than one column or row has no border to pull: which of its columns or rows the pull would be for is not clear)
        for (const flow::TableFragment::CellBox &cb : fragment->cellBoxes()) {
            const QRectF &box = cb.box;
            const bool column = cb.span == 1 && std::abs(hit.point.x() - box.right()) <= tolerance && hit.point.y() >= box.top() && hit.point.y() <= box.bottom();
            const bool row = !column && cb.rows == 1 && std::abs(hit.point.y() - box.bottom()) <= tolerance && hit.point.x() >= box.left() && hit.point.x() <= box.right();
            if (!column && !row) continue;
            ColumnDrag d;
            d.position = cb.from;
            d.page = hit.page;
            d.row = row;
            d.width = row ? box.height() : box.width();
            d.startX = d.nowX = hit.point.x();
            d.startY = d.nowY = hit.point.y();
            d.top = rect.top();
            d.bottom = rect.bottom();
            d.left = rect.left();
            d.right = rect.right();
            *found = d;
            return true;
        }
    }
    return false;
}

PageView::Hit PageView::hitAt(const QPoint &vp)
{
    Hit hit;
    if (m_rects.isEmpty()) return hit;
    const QPointF c(vp.x() + horizontalScrollBar()->value(), vp.y() + verticalScrollBar()->value());
    int best = 0;
    double bestDistance = 1e18;
    for (int i = 0; i < m_rects.size(); ++i) {
        const QRectF &r = m_rects[i];
        const double dx = c.x() < r.left() ? r.left() - c.x() : c.x() > r.right() ? c.x() - r.right() : 0;
        const double dy = c.y() < r.top() ? r.top() - c.y() : c.y() > r.bottom() ? c.y() - r.bottom() : 0;
        const double d = dx * dx + dy * dy * 4;
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
        if (d == 0) break;
    }
    hit.page = best;
    hit.point = QPointF((c.x() - m_rects[best].left()) / scale(), (c.y() - m_rects[best].top()) / scale());
    return hit;
}

QPointF PageView::pointOnPage(const QPoint &vp, int page) const
{
    if (page < 0 || page >= m_rects.size()) return QPointF();
    const QPointF c(vp.x() + horizontalScrollBar()->value(), vp.y() + verticalScrollBar()->value());
    return QPointF((c.x() - m_rects[page].left()) / scale(), (c.y() - m_rects[page].top()) / scale());
}

int PageView::positionAt(const Hit &hit)
{
    if (hit.page < 0) return -1;
    if (m_hf.active || m_note.active) return hfPositionAt(hit);
    const auto r = rendered(hit.page);
    const int last = std::max(0, m_doc->story()->characterCount() - 1);
    // A point in the rows of a table (beside them, too) is in the nearest of the cells.
    if (r && r->page)
        for (const auto &fragment : r->page->tables) {
            const QRectF fr = fragment->rect();
            if (hit.point.y() < fr.top() - 1 || hit.point.y() > fr.bottom() + 1) continue;
            const int at = fragment->positionAt(hit.point);
            if (at >= 0) return std::clamp(at, 0, last);
        }
    // A point in a frame's box is in the frame's text (its paragraphs have no lines in the page's).
    if (r && r->page)
        for (const auto &fb : r->page->frames) {
            for (const auto &it : r->page->doc->pages[0]->items) {
                if (it->id != fb.itemId || it->type() != ItemType::Text || !it->rect.contains(hit.point)) continue;
                const auto *box = static_cast<const TextItem *>(it.get());
                const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *box, r->page->number, RenderOptions());
                if (!fl.layout) continue;
                int at = fl.layout->hitTest(0, QPointF(hit.point.x() - box->rect.left(), hit.point.y() - box->rect.top()));
                if (at < 0) at = fl.layout->lastPosition(0);
                return std::clamp(fb.from + at, fb.from, std::min(last, fb.to - 1));
            }
        }
    if (!r || !r->page || r->boxes.isEmpty()) return std::clamp(m_doc->pager().page(hit.page).start.pos, 0, last);
    // The column the point is in (else the nearest).
    int column = 0;
    double bestGap = 1e18;
    for (int i = 0; i < r->boxes.size(); ++i) {
        const QRectF &b = r->boxes[i]->rect;
        const double gap = hit.point.x() < b.left() ? b.left() - hit.point.x() : hit.point.x() > b.right() ? hit.point.x() - b.right() : 0;
        if (gap < bestGap) {
            bestGap = gap;
            column = i;
        }
    }
    const TextItem *box = r->boxes[column];
    const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *r->boxes.first(), r->page->number, RenderOptions());
    if (!fl.layout) return -1;
    const QVector<QRectF> lines = fl.layout->lineRects(column);
    if (lines.isEmpty()) return std::clamp(r->page->storyFrom + std::max(0, fl.layout->firstPosition(column)), 0, last);
    // The line nearest the point, then the place in it.
    const double y = hit.point.y() - box->rect.top();
    int line = 0;
    double bestDistance = 1e18;
    for (int i = 0; i < lines.size(); ++i) {
        const double d = y < lines[i].top() ? lines[i].top() - y : y > lines[i].bottom() ? y - lines[i].bottom() : 0;
        if (d < bestDistance) {
            bestDistance = d;
            line = i;
        }
    }
    const QPointF local(hit.point.x() - box->rect.left(), lines[line].center().y());
    int pos = fl.layout->hitTest(column, local);
    if (pos < 0) pos = hit.point.x() < box->rect.left() ? fl.layout->lineStart(fl.layout->firstPosition(column)) : fl.layout->lastPosition(column);
    return std::clamp(pos + r->page->storyFrom, 0, last);
}

bool PageView::numbersPicked() const
{
    return m_doc && m_doc->numberSelection().numId > 0 && !write::numberedParagraphs(*m_doc).isEmpty();
}

bool PageView::boxNumbersPicked() const
{
    return m_shapeEditor && m_doc && m_doc->numberSelection().numId > 0 && m_doc->numberStory() == m_shapeEditor->document() && !write::numberedParagraphs(*m_doc).isEmpty();
}

void PageView::releaseNumbers()
{
    if (!m_doc || m_doc->numberSelection().numId <= 0) return;
    m_doc->clearNumberSelection();
    setAccessibleDescription(m_descriptionBeforePick);
    if (m_shapeEditor) {
        m_shapeEditor->setAccessibleDescription(QString());
        m_shapeEditor->viewport()->update();
    }
    m_pickDescribed = false;
    viewport()->update();
    Q_EMIT caretChanged();
    if (m_shapeEditor) Q_EMIT shapeTextLookChanged();
}

void PageView::announceNumbersPicked()
{
    const QString said = tr("The numbers of this list level are selected. Choose a font, size, style, or color to change them. Press Escape to go back to the text.");
    Q_EMIT notice(said);
    // A screen reader is told the same, and the view's description says it for as long as they are picked.
    if (m_doc->numberSelection().numId > 0 && accessibleDescription() != said) m_descriptionBeforePick = accessibleDescription();
    setAccessibleDescription(said);
    if (m_shapeEditor) m_shapeEditor->setAccessibleDescription(said);
    m_pickDescribed = true;
    QAccessibleAnnouncementEvent event(m_shapeEditor ? static_cast<QObject *>(m_shapeEditor) : static_cast<QObject *>(this), said);
    QAccessible::updateAccessibility(&event);
}

bool PageView::pickBoxNumbers(const QTextBlock &block)
{
    if (!m_doc || !m_shapeEditor || !block.isValid() || block.document() != m_shapeEditor->document()) return false;
    const QTextBlockFormat bf = block.blockFormat();
    if (!bf.hasProperty(write::prop::NumId) || !block.textList() || isLocked(block)) return false;
    QTextCursor at(block);   // (the caret goes to the start of the item: no text is selected)
    m_shapeEditor->setTextCursor(at);
    m_doc->selectNumbers(bf.intProperty(write::prop::NumId), std::clamp(bf.intProperty(write::prop::NumLevel), 0, 8), m_shapeEditor->document());
    m_shapeEditor->viewport()->update();
    announceNumbersPicked();
    Q_EMIT shapeTextLookChanged();
    return true;
}

void PageView::boxEditChanged()
{
    if (!m_shapeEditor || !m_doc || m_doc->numberSelection().numId <= 0 || m_doc->numberStory() != m_shapeEditor->document()) return;
    if (write::numberedParagraphs(*m_doc).isEmpty()) releaseNumbers();   // (the step that went took the list away)
    else m_shapeEditor->viewport()->update();
}

bool PageView::pickNumbers(int position)
{
    if (!m_doc || position < 0) return false;
    QTextDocument *story = m_cursor.document() ? m_cursor.document() : m_doc->story();   // (the text, or the header, footer, or note being edited)
    const QTextBlock b = story->findBlock(position);
    const QTextBlockFormat bf = b.blockFormat();
    if (!b.isValid() || !bf.hasProperty(write::prop::NumId) || !b.textList() || isLocked(b)) return false;
    m_cursor.setPosition(b.position());   // (the caret goes to the start of the item: no text is selected)
    m_numberCaret = m_cursor.position();
    m_doc->selectNumbers(bf.intProperty(write::prop::NumId), std::clamp(bf.intProperty(write::prop::NumLevel), 0, 8), story);
    caretMoved();
    announceNumbersPicked();
    return true;
}

static const QVector<flow::MaterializedPage::FurnitureBox> &boxesOf(const flow::MaterializedPage &page, bool note) { return note ? page.noteBoxes : page.furniture; }

QVector<QPair<int, QRectF>> PageView::pageMarkers(int page)
{
    // The number or bullet of each list item on a page: the position of the item's first character and the marker's rectangle in page coordinates (the story's columns, and the cells of its tables).
    QVector<QPair<int, QRectF>> out;
    const auto r = rendered(page);
    if (sideStory()) {
        // A header, a footer, or a note being edited: the numbers of that story where the page being edited sets it.
        if (!r || !r->page || page != sidePage()) return out;
        const auto &boxes = boxesOf(*r->page, m_note.active);
        const bool ofCopy = m_note.active && m_note.number != 0 && std::any_of(boxes.cbegin(), boxes.cend(), [&](const auto &fb) { return fb.source == sideStory() && fb.number == m_note.number; });
        for (const auto &fb : boxes) {
            if (fb.source != sideStory() || (ofCopy && fb.number != m_note.number)) continue;
            for (const auto &it : r->page->doc->pages[0]->items) {
                if (it->id != fb.itemId || it->type() != ItemType::Text) continue;
                const auto *box = static_cast<const TextItem *>(it.get());
                const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *box, r->page->number, RenderOptions());
                if (fl.layout)
                    for (const auto &m : fl.layout->markerRects(0)) out.push_back({m.first + fb.from, m.second.translated(box->rect.topLeft())});
            }
        }
        if (m_hf.active)
            for (int i = 0; i < r->page->furnitureTables.size(); ++i)
                if (r->page->furnitureTableSources.value(i) == sideStory()) r->page->furnitureTables[i]->forMarkers([&](int pos, const QRectF &rect) { out.push_back({pos, rect}); });
        return out;
    }
    if (!r || !r->page || r->boxes.isEmpty()) return out;
    const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *r->boxes.first(), r->page->number, RenderOptions());
    if (fl.layout)
        for (int column = 0; column < r->boxes.size(); ++column)
            for (const auto &m : fl.layout->markerRects(column)) out.push_back({m.first + r->page->storyFrom, m.second.translated(r->boxes[column]->rect.topLeft())});
    for (const auto &fragment : r->page->tables)
        fragment->forMarkers([&](int pos, const QRectF &rect) { out.push_back({pos, rect}); });
    return out;
}

int PageView::numberAt(const QPoint &viewPoint)
{
    if (!m_doc) return -1;
    const Hit hit = hitAt(viewPoint);
    if (hit.page < 0) return -1;
    for (const auto &m : pageMarkers(hit.page))
        if (m.second.adjusted(-1, 0, 1, 0).contains(hit.point)) return m.first;
    return -1;
}

bool PageView::numberRect(int position, QRect *rect)
{
    if (!m_doc) return false;
    for (int page = 0; page < m_rects.size() && page < m_knownPages; ++page)
        for (const auto &m : pageMarkers(page))
            if (m.first == position) {
                const double s = scale();
                const QRectF pr = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
                *rect = QRectF(pr.left() + m.second.left() * s, pr.top() + m.second.top() * s, m.second.width() * s, m.second.height() * s).toAlignedRect();
                return true;
            }
    return false;
}

void PageView::paintPickedNumbers(QPainter &p, int page)
{
    if (!numbersPicked()) return;
    const write::WriteDoc::NumberSelection pick = m_doc->numberSelection();
    QTextDocument *pickStory = m_doc->numberStory();
    if (pickStory != (sideStory() ? sideStory() : m_doc->story())) return;
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(palette().color(QPalette::Highlight));
    p.setOpacity(0.4);
    for (const auto &m : pageMarkers(page)) {
        const QTextBlockFormat bf = pickStory->findBlock(m.first).blockFormat();
        if (bf.hasProperty(write::prop::NumId) && bf.intProperty(write::prop::NumId) == pick.numId && std::clamp(bf.intProperty(write::prop::NumLevel), 0, 8) == pick.level) p.drawRect(m.second.adjusted(-1, 0, 1, 0));
    }
    p.restore();
}

int PageView::lineEdge(int position, bool end)
{
    if (m_hf.active || m_note.active) return hfLineEdge(position, end);
    int page = 0;
    QLineF line;
    if (!caretLine(position, &page, &line)) return position;
    const auto r = rendered(page);
    for (const auto &fragment : r->page->tables) {
        int edge = 0;
        if (fragment->lineEdge(position, end, &edge)) return edge;
    }
    if (FrameSpot spot; frameSpotAt(*r, position, &spot)) return spot.from + (end ? spot.fl.layout->lineEnd(spot.inFrame) : spot.fl.layout->lineStart(spot.inFrame));
    const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *r->boxes.first(), r->page->number, RenderOptions());
    if (!fl.layout) return position;
    const int inPage = position - r->page->storyFrom;
    return (end ? fl.layout->lineEnd(inPage) : fl.layout->lineStart(inPage)) + r->page->storyFrom;
}

int PageView::moveVertical(int position, int direction)
{
    if (m_hf.active || m_note.active) return hfMoveVertical(position, direction);
    int page = 0;
    QLineF line;
    if (!caretLine(position, &page, &line)) return position;
    const auto r = rendered(page);
    for (const auto &fragment : r->page->tables)
        if (fragment->contains(position)) {
            const int moved = fragment->moveVertical(position, direction, &m_wantedX);
            if (moved != position) return moved;
            break;
        }
    // In a frame's text: by the lines of the frame's box, and no further (the frame is no part of the page's lines).
    if (FrameSpot spot; frameSpotAt(*r, position, &spot)) {
        if (m_wantedX < 0) {
            int frame = 0;
            QRectF rect;
            if (spot.fl.layout->caretRect(spot.inFrame, &frame, &rect)) m_wantedX = rect.x();
        }
        return spot.from + spot.fl.layout->moveVertical(spot.inFrame, direction, m_wantedX);
    }
    const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *r->boxes.first(), r->page->number, RenderOptions());
    if (!fl.layout) return position;
    const int inPage = position - r->page->storyFrom;
    if (m_wantedX < 0) {
        int frame = 0;
        QRectF rect;
        if (fl.layout->caretRect(inPage, &frame, &rect)) m_wantedX = rect.x();
    }
    const int moved = fl.layout->moveVertical(inPage, direction, m_wantedX);
    if (moved != inPage) return moved + r->page->storyFrom;
    // At the first or last line of the page: on to the neighbor.
    const auto next = rendered(page + direction);
    if (!next || !next->page || next->boxes.isEmpty()) return position;
    const LayoutCache::FrameLayout nl = next->layouts.textFrame(*next->page->doc, *next->boxes.first(), next->page->number, RenderOptions());
    if (!nl.layout) return position;
    const int column = direction > 0 ? 0 : int(next->boxes.size()) - 1;
    const QVector<QRectF> lines = nl.layout->lineRects(column);
    if (lines.isEmpty()) return position;
    const QRectF target = direction > 0 ? lines.first() : lines.last();
    const int at = nl.layout->hitTest(column, QPointF(m_wantedX, target.center().y()));
    return at < 0 ? position : at + next->page->storyFrom;
}

void PageView::ensureCaretVisible()
{
    QRect r;
    if (!caretRect(&r)) return;
    const int margin = 36;
    if (r.top() < margin) verticalScrollBar()->setValue(verticalScrollBar()->value() + r.top() - margin);
    else if (r.bottom() > viewport()->height() - margin) verticalScrollBar()->setValue(verticalScrollBar()->value() + r.bottom() - viewport()->height() + margin);
    if (r.left() < margin) horizontalScrollBar()->setValue(horizontalScrollBar()->value() + r.left() - margin);
    else if (r.right() > viewport()->width() - margin) horizontalScrollBar()->setValue(horizontalScrollBar()->value() + r.right() - viewport()->width() + margin);
}

void PageView::caretMoved(bool keepWanted)
{
    if (!m_more.isEmpty() && !m_multiHold) m_more.clear();   // (a move of the caret, or any edit that ends in one, leaves the other ranges)
    if (m_editPoints && m_hf.active && selectedSidePicture() != m_editPointsAt) m_editPoints = false;   // (Edit Points on a shape of a header or footer ends when another selection is made)
    if (m_cropMode && !cropOn()) setCropMode(false);   // (the selection has left the picture: the crop is over, and does not come back with the next pick)
    if (m_doc && m_doc->numberSelection().numId > 0 && !(m_shapeEditor && m_doc->numberStory() == m_shapeEditor->document()) && (m_cursor.hasSelection() || m_cursor.position() != m_numberCaret || m_cursor.document() != m_doc->numberStory())) {
        m_doc->clearNumberSelection();
    }
    if (m_pickDescribed && m_doc && m_doc->numberSelection().numId <= 0) {   // (the pick went by a move, or by a step of the history that took the list away)
        setAccessibleDescription(m_descriptionBeforePick);
        if (m_shapeEditor) m_shapeEditor->setAccessibleDescription(QString());
        m_pickDescribed = false;
    }
    if (!m_formEntry.isNull()) finishFormEntry();
    // (The endnotes the pages set are not the person's: no caret or selection reaches them. A caret that has gone on past those at the end of a section is at the start of the next
    // section's text, one that has gone back at the end of the last section's, and a click in them is at the nearer place.)
    if (m_doc && m_doc->collapseActive() && !m_hf.active && !m_note.active && m_cursor.document() == m_doc->story()) expandAround(*m_doc, m_cursor.position());   // (a caret that goes into what a collapsed heading hides opens it)
    int direction = 0;
    const int movedFrom = m_movedFrom;
    if (m_movedFrom >= 0 && m_cursor.document()) direction = m_cursor.position() > m_movedFrom ? 1 : m_cursor.position() < m_movedFrom ? -1 : 0;
    m_movedFrom = -1;
    if (m_doc && m_cursor.document() && !holdInEndnote(movedFrom)) holdInBody(m_cursor, direction);
    syncNotePage();
    m_contextAt = -1;
    if (!keepWanted) m_wantedX = -1;
    m_caretOn = true;
    if (hasFocus()) m_blink.start();
    ensureCaretVisible();
    updatePasteButton();
    viewport()->update();
    Q_EMIT caretChanged();
}

bool PageView::holdInEndnote(int movedFrom)
{
    QTextDocument *d = m_cursor.document();
    if (!d || !m_doc || d != m_doc->story()) return false;
    // Where it began: a key or a drag went from a place (in a note or not), a click began where its anchor is. Only what begins in a note's words is held in them; a key that goes from
    // the text into the notes is not (it skips them, as ever).
    const EndnoteSpan s = endnoteSpanAt(d, movedFrom >= 0 ? movedFrom : m_cursor.anchor());
    if (!(s.valid && s.editable)) return false;
    const int began = movedFrom >= 0 ? movedFrom : m_cursor.anchor();
    if (began < s.blockFrom || began > s.textTo) return false;
    const int position = std::clamp(m_cursor.position(), s.textFrom, s.textTo), anchor = std::clamp(m_cursor.anchor(), s.textFrom, s.textTo);
    if (position != m_cursor.position() || anchor != m_cursor.anchor()) {
        m_cursor.setPosition(anchor);
        m_cursor.setPosition(position, QTextCursor::KeepAnchor);
    }
    return true;
}

int PageView::placeInFirstCopy(int position) const
{
    const QTextDocument *d = m_doc ? m_doc->story() : nullptr;
    if (!d) return position;
    const QTextBlock clicked = d->findBlock(position);
    if (!clicked.isValid() || !clicked.blockFormat().hasProperty(prop::EndnoteBlock) || clicked.blockFormat().intProperty(prop::EndnoteNote) >= 0) return position;
    int id = 0, from = 0, to = 0;
    if (!m_doc->endnoteIdOf(clicked, &id) || !m_doc->endnoteWords(id, &from, &to)) return position;
    const EndnoteSpan shown = endnoteSpanAt(d, position), first = endnoteSpanAt(d, from);
    if (!shown.valid || !first.valid) return position;
    return std::clamp(first.blockFrom + (position - shown.blockFrom), from, to);
}

void PageView::leaveEndnote(int id)
{
    if (!m_doc) return;
    const QVector<int> refs = m_doc->endnoteReferences(id);
    if (refs.isEmpty()) return;
    m_cursor.setPosition(std::min(refs.first() + 1, m_doc->story()->characterCount() - 1));
    m_movedFrom = -1;   // (it went from a place in the note: the text is not held by the note)
    caretMoved();
}

void PageView::blink()
{
    m_caretOn = !m_caretOn;
    QRect r;
    if (caretRect(&r)) viewport()->update(r.adjusted(-2, -2, 2, 2));
}

void PageView::focusInEvent(QFocusEvent *e)
{
    QAbstractScrollArea::focusInEvent(e);
    m_caretOn = true;
    m_blink.start();
    viewport()->update();
}

void PageView::focusOutEvent(QFocusEvent *e)
{
    QAbstractScrollArea::focusOutEvent(e);
    endMoreRange();   // (a press with Ctrl whose release was lost is over)
    m_pasteOffer->cancelTap();
    m_composing.clear();   // (the input method has committed or given up what it had)
    m_columnDrag.active = m_columnDrag.pending = false;   // (a pull that was going on is let go)
    m_tableMove = TableMove();
    m_toolDrag = ToolDrag();
    m_blink.stop();
    viewport()->update();
}

bool PageView::focusNextPrevChild(bool) { return false; }

// ---- headers and footers

PageView::Area PageView::areaOf(const Hit &hit)
{
    if (hit.page < 0) return Area::Body;
    const auto r = rendered(hit.page);
    if (!r || !r->page) return Area::Body;
    // (Only a point on the page itself is in a header's or a footer's area.)
    if (!QRectF(QPointF(0, 0), r->page->size).contains(hit.point)) return Area::Body;
    const QRectF body = r->page->bodyArea;
    if (hit.point.y() < body.top()) return Area::Header;
    if (hit.point.y() > body.bottom()) return Area::Footer;
    return Area::Body;
}

PageView::Area PageView::areaAt(const QPoint &viewportPos) { return areaOf(hitAt(viewportPos)); }

bool PageView::enterHeaderFooter(int page, bool footer, bool makeNow)
{
    if (!m_doc) return false;
    flow::Paginator &pg = m_doc->pager();
    pg.paginate(page);
    if (page < 0 || page >= pg.pagesKnown()) return false;
    const flow::Paginator::Page p = pg.page(page);
    if (p.start.blank) return false;   // (a page with nothing on it: no header or footer is shown on it, so there is nothing to edit)
    const int section = p.start.section;
    return enterHeaderFooterFor(section, footer, m_doc->headerSlotOf(section, page <= 0 || p.start.firstOfSection, p.number), page, makeNow);
}

bool PageView::enterHeaderFooterAtCaret(bool footer) { return enterHeaderFooter(currentPage(), footer, true); }

bool PageView::enterNeighborSection(int step)
{
    if (!m_doc || !m_hf.active) return false;
    const int target = m_hf.section + (step < 0 ? -1 : 1);
    if (target < 0 || target >= m_doc->sectionCount()) return false;
    flow::Paginator &pg = m_doc->pager();
    const int pages = pg.pageCount();
    for (int i = 0; i < pages; ++i) {
        const flow::Paginator::Page p = pg.page(i);
        if (!p.start.blank && p.start.section == target) return enterHeaderFooter(i, m_hf.footer, true);
    }
    return false;
}

bool PageView::enterOtherHeaderFooter(bool footer)
{
    if (!m_doc || !m_hf.active) return false;
    return enterHeaderFooter(m_hf.page, footer, true);
}

bool PageView::enterHeaderFooterFor(int section, bool footer, int slot, int page, bool makeNow)
{
    if (!m_doc) return false;
    const WriteDoc::StepName stepName(*m_doc, footer ? tr("Footer") : tr("Header"));   // (a header or a footer made by going into it)
    if (m_shapeEditor) endShapeTextEdit(true);
    leaveSideModeFor(false);
    if (m_hf.active && m_hf.section == section && m_hf.footer == footer && m_hf.slot == slot && m_doc->headerFooterStory(section, footer, slot) == m_hf.story) {
        m_hf.page = page;
        if (makeNow) m_doc->createHeaderFooter(section, footer, slot);
        viewport()->update();
        return true;
    }
    // (The empty one that was shown to be typed in goes when another is entered.)
    if (m_hf.active && m_doc->isPendingHeaderFooter(m_hf.story)) leaveHeaderFooter();
    if (!m_doc->createHeaderFooter(section, footer, slot, !makeNow)) return false;
    QTextDocument *story = m_doc->editableHeaderFooter(section, footer, slot);
    if (!story) return false;
    const bool was = m_hf.active;
    endShapePointsForStoryChange();
    if (!was) m_bodyCursor = m_cursor;
    else QObject::disconnect(m_hfEdit);
    m_hf = HeaderFooterEdit{true, section, slot, page, footer, story};
    m_columnDrag = ColumnDrag();   // (a pull begun in another story is let go)
    if (m_tableTool == TableTool::Draw || m_tableTool == TableTool::Erase) setTableTool(TableTool::None);   // (those two are for the text's tables only)
    m_doc->pager().setEditedStory(story);
    m_doc->setPictureStory(story);
    m_hfSpell = std::make_unique<SpellCheck>(story);
    m_hfSpell->setDefaultLanguage(m_doc->proofingLanguage());
    m_hfSpell->setEnabled(m_spellOn);
    connect(m_hfSpell.get(), &SpellCheck::changed, viewport(), qOverload<>(&QWidget::update));
    m_hfEdit = connect(story, &QTextDocument::contentsChange, this, [this](int position, int, int added) { m_editEnd = position + added; });
    m_cursor = QTextCursor(story);
    m_cursor.setPosition(0);
    m_wantedX = -1;
    m_movedFrom = -1;
    m_dragging = false;
    m_editEnd = -1;
    dropRendered(0);
    relayout();
    viewport()->update();
    Q_EMIT headerFooterModeChanged();
    caretMoved();
    return true;
}

void PageView::leaveSideModeFor(bool noteMode)
{
    if (noteMode) {
        if (m_hf.active) leaveHeaderFooter();
    } else if (m_note.active) {
        leaveNote();
    }
}

void PageView::restoreBodyCursor()
{
    if (m_doc && m_bodyCursor.document() == m_doc->story()) {
        m_cursor = m_bodyCursor;
    } else if (m_doc) {
        m_cursor = QTextCursor(m_doc->story());
        m_cursor.setPosition(0);
    }
    m_bodyCursor = QTextCursor();
}

void PageView::leaveHeaderFooter()
{
    if (!m_hf.active) return;
    if (m_shapeEditor) endShapeTextEdit(true);   // (its words go in the header or footer they were typed in)
    QObject::disconnect(m_hfEdit);
    if (m_doc) {
        m_doc->pager().setEditedStory(nullptr);
        m_doc->setPictureStory(nullptr);
    }
    m_hf = HeaderFooterEdit();
    m_columnDrag = ColumnDrag();
    endShapePointsForStoryChange();
    m_hfSpell.reset();
    m_dragging = false;
    m_editEnd = -1;
    restoreBodyCursor();
    if (m_doc) m_doc->discardPendingHeaderFooter();   // (an empty one that nothing was put in is not made)
    dropRendered(0);
    relayout();
    viewport()->update();
    Q_EMIT headerFooterModeChanged();
    caretMoved();
}

void PageView::refreshHeaderFooter(bool create)
{
    if (!m_hf.active || !m_doc) return;
    if (m_hf.section >= m_doc->sectionCount()) {
        leaveHeaderFooter();
        return;
    }
    flow::Paginator &pg = m_doc->pager();
    pg.paginate(m_hf.page);
    if (pg.pagesKnown() == 0) return;
    const int page = std::clamp(m_hf.page, 0, pg.pagesKnown() - 1);
    const flow::Paginator::Page p = pg.page(page);
    if (p.start.blank) {
        leaveHeaderFooter();
        return;
    }
    const int section = p.start.section, slot = m_doc->headerSlotOf(section, page <= 0 || p.start.firstOfSection, p.number);
    QTextDocument *now = m_doc->headerFooterStory(section, m_hf.footer, slot);
    if (now == m_hf.story && section == m_hf.section && slot == m_hf.slot) return;
    if ((!now && !create) || !enterHeaderFooterFor(section, m_hf.footer, slot, page)) leaveHeaderFooter();
}

int PageView::pageShowing(int section, bool footer, int slot)
{
    Q_UNUSED(footer);
    flow::Paginator &pg = m_doc->pager();
    const int known = pg.pagesKnown();
    if (known <= 0) return -1;
    const int from = std::clamp(topPage(), 0, known - 1);
    for (int step = 0; step < known && step < 4000; ++step) {
        const int i = (from + step) % known;
        const flow::Paginator::Page p = pg.page(i);
        if (!p.start.blank && p.start.section == section && m_doc->headerSlotOf(section, i <= 0 || p.start.firstOfSection, p.number) == slot) return i;
    }
    return -1;
}

bool PageView::takeFurnitureAt(const Hit &hit, bool footer)
{
    if (hit.page < 0) return false;
    flow::Paginator &pg = m_doc->pager();
    pg.paginate(hit.page);
    if (hit.page >= pg.pagesKnown()) return false;
    const flow::Paginator::Page p = pg.page(hit.page);
    if (p.start.blank) return false;
    const int section = p.start.section, slot = m_doc->headerSlotOf(section, hit.page <= 0 || p.start.firstOfSection, p.number);
    if (m_hf.active && m_hf.section == section && m_hf.footer == footer && m_hf.slot == slot) {
        if (m_hf.page != hit.page) {
            m_hf.page = hit.page;
            viewport()->update();
        }
        return true;
    }
    return enterHeaderFooterFor(section, footer, slot, hit.page);
}

void PageView::followHistory(QTextDocument *story, const QTextCursor &at)
{
    if (story == m_doc->story()) {
        if (m_hf.active) leaveHeaderFooter();
        if (m_note.active) leaveNote();
        m_cursor = at;
    } else if ((m_hf.active && m_hf.story == story) || (m_note.active && m_note.story == story)) {
        m_cursor = at;
    } else if (int id = 0; m_doc->footnoteIdOf(story, &id)) {
        // (A note that is on no page, its reference gone, is left alone: the view stays where it is.)
        const int page = pageShowingNote(story);
        if (page >= 0 && enterNote(story, id, page)) m_cursor = at;
    } else {
        int section = 0, slot = 0;
        bool footer = false;
        if (m_doc->headerFooterSlotOf(story, &section, &footer, &slot)) {
            if (m_note.active) leaveNote();
            const int page = pageShowing(section, footer, slot);
            if (page >= 0 && enterHeaderFooterFor(section, footer, slot, page)) m_cursor = at;
        }
    }
    if (m_hf.active) refreshHeaderFooter(false);
    caretMoved();
}


// Where the boxes of the edited story on the page being edited put a position: the last box that begins at or before it (a story with tables is a box for each stretch of text).
bool PageView::hfSpotAt(Rendered &r, int position, FrameSpot *spot)
{
    if (!r.page) return false;
    const flow::MaterializedPage::FurnitureBox *best = nullptr;
    // (A page can set two copies of a note, and a part of one that goes on from the page before beside the start of another: the boxes of the copy being edited are the ones to look at.)
    const auto &boxes = boxesOf(*r.page, m_note.active);
    const bool ofCopy = m_note.active && m_note.number != 0 && std::any_of(boxes.cbegin(), boxes.cend(), [&](const auto &fb) { return fb.source == sideStory() && fb.number == m_note.number; });
    for (const auto &fb : boxes)
        if (fb.source == sideStory() && (!ofCopy || fb.number == m_note.number) && fb.from <= position && (!best || fb.from >= best->from)) best = &fb;
    if (!best) return false;
    for (const auto &it : r.page->doc->pages[0]->items) {
        if (it->id != best->itemId || it->type() != ItemType::Text) continue;
        spot->box = static_cast<const TextItem *>(it.get());
        spot->fl = r.layouts.textFrame(*r.page->doc, *spot->box, r.page->number, RenderOptions());
        spot->from = best->from;
        spot->inFrame = position - best->from;
        return spot->fl.layout != nullptr;
    }
    return false;
}

bool PageView::hfCaretLine(int position, int *pageOut, QLineF *line)
{
    const auto r = rendered(sidePage());
    if (!r || !r->page) return false;
    if (m_hf.active)
        for (int i = 0; i < r->page->furnitureTables.size(); ++i) {
            if (r->page->furnitureTableSources.value(i) != sideStory()) continue;
            QLineF cellLine;
            if (r->page->furnitureTables[i]->caretLine(position, &cellLine)) {
                *line = cellLine;
                *pageOut = sidePage();
                return true;
            }
        }
    FrameSpot spot;
    if (!hfSpotAt(*r, position, &spot)) return false;
    int frame = -1;
    QRectF rect;
    if (!spot.fl.layout->caretRect(spot.inFrame, &frame, &rect)) return false;
    const double x = spot.box->rect.left() + rect.x();
    *line = QLineF(x, spot.box->rect.top() + rect.top(), x, spot.box->rect.top() + rect.bottom());
    *pageOut = sidePage();
    return true;
}

int PageView::hfPositionAt(const Hit &hit)
{
    const auto r = rendered(hit.page);
    const int last = std::max(0, sideStory()->characterCount() - 1);
    if (!r || !r->page) return -1;
    if (m_hf.active)
        for (int i = 0; i < r->page->furnitureTables.size(); ++i) {
            if (r->page->furnitureTableSources.value(i) != sideStory()) continue;
            const QRectF fr = r->page->furnitureTables[i]->rect();
            if (hit.point.y() < fr.top() - 1 || hit.point.y() > fr.bottom() + 1) continue;
            const int at = r->page->furnitureTables[i]->positionAt(hit.point);
            if (at >= 0) return std::clamp(at, 0, last);
        }
    // The box of the edited story nearest the point (above or below it).
    const TextItem *nearest = nullptr;
    const flow::MaterializedPage::FurnitureBox *nearestBox = nullptr;
    double bestGap = 1e18;
    for (const auto &fb : boxesOf(*r->page, m_note.active)) {
        if (fb.source != sideStory()) continue;
        for (const auto &it : r->page->doc->pages[0]->items) {
            if (it->id != fb.itemId || it->type() != ItemType::Text) continue;
            const QRectF &b = it->rect;
            const double gap = hit.point.y() < b.top() ? b.top() - hit.point.y() : hit.point.y() > b.bottom() ? hit.point.y() - b.bottom() : 0;
            if (gap < bestGap) {
                bestGap = gap;
                nearest = static_cast<const TextItem *>(it.get());
                nearestBox = &fb;
            }
        }
    }
    if (!nearest) return -1;
    const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *nearest, r->page->number, RenderOptions());
    if (!fl.layout) return -1;
    const QVector<QRectF> lines = fl.layout->lineRects(0);
    if (lines.isEmpty()) return std::clamp(nearestBox->from + std::max(0, fl.layout->firstPosition(0)), 0, last);
    const double y = hit.point.y() - nearest->rect.top();
    int line = 0;
    double bestDistance = 1e18;
    for (int i = 0; i < lines.size(); ++i) {
        const double d = y < lines[i].top() ? lines[i].top() - y : y > lines[i].bottom() ? y - lines[i].bottom() : 0;
        if (d < bestDistance) {
            bestDistance = d;
            line = i;
        }
    }
    const QPointF local(hit.point.x() - nearest->rect.left(), lines[line].center().y());
    int pos = fl.layout->hitTest(0, local);
    if (pos < 0) pos = hit.point.x() < nearest->rect.left() ? fl.layout->lineStart(fl.layout->firstPosition(0)) : fl.layout->lastPosition(0);
    return std::clamp(pos + nearestBox->from, 0, last);
}

int PageView::hfLineEdge(int position, bool end)
{
    const auto r = rendered(sidePage());
    if (!r || !r->page) return position;
    if (m_hf.active)
        for (int i = 0; i < r->page->furnitureTables.size(); ++i) {
            if (r->page->furnitureTableSources.value(i) != sideStory()) continue;
            int edge = 0;
            if (r->page->furnitureTables[i]->lineEdge(position, end, &edge)) return edge;
        }
    FrameSpot spot;
    if (!hfSpotAt(*r, position, &spot)) return position;
    return spot.from + (end ? spot.fl.layout->lineEnd(spot.inFrame) : spot.fl.layout->lineStart(spot.inFrame));
}

int PageView::hfMoveVertical(int position, int direction)
{
    const auto r = rendered(sidePage());
    if (!r || !r->page) return position;
    if (m_hf.active)
        for (int i = 0; i < r->page->furnitureTables.size(); ++i) {
            if (r->page->furnitureTableSources.value(i) != sideStory() || !r->page->furnitureTables[i]->contains(position)) continue;
            const int moved = r->page->furnitureTables[i]->moveVertical(position, direction, &m_wantedX);
            if (moved != position) return moved;
            break;
        }
    FrameSpot spot;
    if (!hfSpotAt(*r, position, &spot)) return position;
    if (m_wantedX < 0) {
        int frame = 0;
        QRectF rect;
        if (spot.fl.layout->caretRect(spot.inFrame, &frame, &rect)) m_wantedX = rect.x();
    }
    // A note's line at the edge of a part that goes on goes on into the next part (the first line of it) or back to the last line of the part before.
    if (m_note.active) {
        if (onEdgeLine(spot, direction)) {
            const QVector<NotePart> parts = partsOfEditedNote(m_note.page);
            const int at = partIndexAt(parts, position);
            if (direction > 0 && at + 1 < parts.size()) return parts[at + 1].from;
            if (direction < 0 && at > 0) return std::max(0, parts[at].from - 1);
        }
    }
    return spot.from + spot.fl.layout->moveVertical(spot.inFrame, direction, m_wantedX);
}

// ---- footnotes

bool PageView::noteAt(const Hit &hit, QTextDocument **story, int *id, int *number)
{
    if (hit.page < 0) return false;
    const auto r = rendered(hit.page);
    if (!r || !r->page) return false;
    for (const auto &nb : r->page->noteBoxes) {
        const Item *item = r->page->doc->item(nb.itemId);
        if (!item || !item->rect.contains(hit.point)) continue;
        int noteId = 0;
        if (!m_doc->footnoteIdOf(nb.source, &noteId)) continue;
        if (story) *story = m_doc->editableFootnote(noteId);
        if (id) *id = noteId;
        if (number) *number = nb.number;
        return story ? *story != nullptr : true;
    }
    return false;
}

int PageView::pageShowingNote(const QTextDocument *story)
{
    int id = 0;
    if (!m_doc || !m_doc->footnoteIdOf(story, &id)) return -1;
    flow::Paginator &pg = m_doc->pager();
    const QVector<int> refs = m_doc->footnoteReferences(id);
    for (int k = 0; k < refs.size() && k < 8; ++k) {
        const int home = pg.pageOfPosition(std::clamp(refs[k], 0, std::max(0, m_doc->story()->characterCount() - 1)));
        for (int page = home; page <= home + 2; ++page) {
            const auto r = rendered(page);
            if (!r || !r->page) continue;
            for (const auto &nb : r->page->noteBoxes)
                if (nb.source == story) return page;
        }
    }
    return -1;
}

bool PageView::enterSideStory(QTextDocument *story, int *page)
{
    if (!m_doc || !story || m_web || m_draft) return false;   // (no header, footer, or note is shown to be edited in these views)
    int at = -1, id = 0, section = 0, slot = 0;
    bool footer = false, ok = false;
    if (m_doc->footnoteIdOf(story, &id)) {
        at = pageShowingNote(story);
        ok = at >= 0 && enterNote(story, id, at);
    } else if (m_doc->headerFooterSlotOf(story, &section, &footer, &slot)) {
        at = pageShowing(section, footer, slot);
        ok = at >= 0 && enterHeaderFooterFor(section, footer, slot, at);
    }
    if (ok && page) *page = at;
    return ok;
}

bool PageView::showsSideStory(QTextDocument *story)
{
    if (!m_doc || !story || m_web || m_draft) return false;
    int id = 0, section = 0, slot = 0;
    bool footer = false;
    if (m_doc->footnoteIdOf(story, &id)) return pageShowingNote(story) >= 0;
    if (m_doc->headerFooterSlotOf(story, &section, &footer, &slot)) return pageShowing(section, footer, slot) >= 0;
    return false;
}

bool PageView::enterNote(QTextDocument *story, int id, int page, int number)
{
    if (!m_doc || !story) return false;
    if (m_note.active && m_note.story == story) {
        m_note.page = page;
        chooseCopy(page, number);
        viewport()->update();
        return true;
    }
    leaveSideModeFor(true);
    const bool was = m_note.active;
    if (!was) m_bodyCursor = m_cursor;
    else QObject::disconnect(m_hfEdit);
    m_note = NoteEdit{true, id, page, story};
    chooseCopy(page, number);
    m_hfSpell = std::make_unique<SpellCheck>(story);
    m_hfSpell->setDefaultLanguage(m_doc->proofingLanguage());
    m_hfSpell->setEnabled(m_spellOn);
    connect(m_hfSpell.get(), &SpellCheck::changed, viewport(), qOverload<>(&QWidget::update));
    m_hfEdit = connect(story, &QTextDocument::contentsChange, this, [this](int position, int, int added) { m_editEnd = position + added; });
    m_cursor = QTextCursor(story);
    m_cursor.setPosition(noteTextStart(story));
    m_wantedX = -1;
    m_movedFrom = -1;
    m_dragging = false;
    m_editEnd = -1;
    viewport()->update();
    Q_EMIT noteModeChanged();
    m_notePinned = true;   // (the caret is at the start of the note's text, which is not on the page that was clicked, if the note goes on from page to page)
    caretMoved();
    m_notePinned = false;
    return true;
}

bool PageView::enterFootnote(int id)
{
    if (!m_doc) return false;
    QTextDocument *story = m_doc->editableFootnote(id);
    if (!story) return false;
    const int page = pageShowingNote(story);
    return page >= 0 && enterNote(story, id, page);
}

void PageView::leaveNote(bool atReference)
{
    if (!m_note.active) return;
    QObject::disconnect(m_hfEdit);
    const int id = m_note.id, page = m_note.page;
    m_note = NoteEdit();
    m_hfSpell.reset();
    m_dragging = false;
    m_editEnd = -1;
    restoreBodyCursor();
    if (atReference && m_doc) {
        // Just after the reference (the one on the page the note was edited on, else the first).
        const QVector<int> refs = m_doc->footnoteReferences(id);
        int at = refs.isEmpty() ? -1 : refs.first();
        for (const int ref : refs)
            if (m_doc->pager().pageOfPosition(ref) == page) {
                at = ref;
                break;
            }
        if (at >= 0) m_cursor.setPosition(std::min(at + 1, m_doc->story()->characterCount() - 1));
    }
    viewport()->update();
    Q_EMIT noteModeChanged();
    m_movedFrom = -1;   // (a place in the note is no place of the text's)
    caretMoved();
}

QVector<QVector<PageView::NotePart>> PageView::copiesOfEditedNote()
{
    QVector<NotePart> all;
    if (!m_note.active || !m_doc) return {};
    flow::Paginator &pg = m_doc->pager();
    const QVector<int> refs = m_doc->footnoteReferences(m_note.id);
    auto partsOn = [&](int page) {
        QVector<NotePart> found;
        const auto r = rendered(page);
        if (r && r->page)
            for (const auto &nb : r->page->noteBoxes)
                if (nb.source == m_note.story) found.push_back({page, nb.from, nb.number});
        return found;
    };
    // (Each citation: the page that has its note's first part is its own page or one of the next two; the rest of the note is on the pages that follow, one after another.)
    QSet<int> done;
    for (int k = 0; k < refs.size() && k < 8; ++k) {
        const int home = pg.pageOfPosition(std::clamp(refs[k], 0, std::max(0, m_doc->story()->characterCount() - 1)));
        int start = -1;
        for (int page = home; page <= home + 2 && start < 0; ++page)
            if (done.contains(page) || !partsOn(page).isEmpty()) start = page;
        if (start < 0) continue;
        for (int page = start; page < start + 64 && !done.contains(page); ++page) {
            const QVector<NotePart> found = partsOn(page);
            if (found.isEmpty()) break;
            done.insert(page);
            all += found;
        }
    }
    // The copies: the boxes of one number, in the order of the pages; one that begins no later in the note than the box before it, or that is not on the page after it, is another copy that has
    // the number (the numbers begin again on each page when the settings say so).
    QMap<int, QVector<NotePart>> byNumber;
    for (const NotePart &part : std::as_const(all)) byNumber[part.number].push_back(part);
    QVector<QVector<NotePart>> copies;
    for (auto it = byNumber.begin(); it != byNumber.end(); ++it) {
        QVector<NotePart> &parts = it.value();
        std::sort(parts.begin(), parts.end(), [](const NotePart &a, const NotePart &b) { return a.page != b.page ? a.page < b.page : a.from < b.from; });
        for (const NotePart &part : std::as_const(parts)) {
            if (copies.isEmpty() || copies.last().first().number != part.number || part.from <= copies.last().last().from || part.page - copies.last().last().page > 1) copies.push_back({});
            copies.last().push_back(part);
        }
    }
    std::sort(copies.begin(), copies.end(), [](const QVector<NotePart> &a, const QVector<NotePart> &b) { return a.first().page != b.first().page ? a.first().page < b.first().page : a.first().from < b.first().from; });
    return copies;
}

int PageView::editedCopyIndex(const QVector<QVector<NotePart>> &copies, int hintPage) const
{
    if (copies.isEmpty()) return -1;
    if (m_note.copy >= 0 && m_note.copy < copies.size())
        for (const NotePart &part : copies[m_note.copy])
            if (part.page == hintPage) return m_note.copy;
    int best = 0, bestDistance = std::numeric_limits<int>::max();
    for (int i = 0; i < copies.size(); ++i) {
        int distance = std::numeric_limits<int>::max();
        for (const NotePart &part : copies[i]) distance = std::min(distance, std::abs(part.page - hintPage));
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return best;
}

QVector<PageView::NotePart> PageView::partsOfEditedNote(int hintPage)
{
    const QVector<QVector<NotePart>> copies = copiesOfEditedNote();
    const int index = editedCopyIndex(copies, hintPage);
    return index < 0 ? QVector<NotePart>() : copies[index];
}

void PageView::chooseCopy(int page, int number)
{
    const QVector<QVector<NotePart>> copies = copiesOfEditedNote();
    for (int i = 0; i < copies.size(); ++i)
        for (const NotePart &part : copies[i])
            if (part.page == page && (number == 0 || part.number == number)) {
                m_note.copy = i;
                m_note.number = part.number;
                return;
            }
}

int PageView::partIndexAt(const QVector<NotePart> &parts, int position)
{
    int at = 0;
    for (int i = 0; i < parts.size(); ++i)
        if (parts[i].from <= position) at = i;
    return at;
}

int PageView::pageOfNotePosition(int position, int *number, int *copy)
{
    const QVector<QVector<NotePart>> copies = copiesOfEditedNote();
    const int index = editedCopyIndex(copies, m_note.page);
    if (index < 0) return -1;
    const NotePart &part = copies[index][partIndexAt(copies[index], position)];
    if (number) *number = part.number;
    if (copy) *copy = index;
    return part.page;
}

void PageView::syncNotePage()
{
    if (!m_note.active || m_notePinned || m_cursor.document() != m_note.story) return;
    int number = 0, copy = 0;
    const int page = pageOfNotePosition(m_cursor.position(), &number, &copy);
    if (page < 0) return;
    m_note.page = page;
    m_note.number = number;
    m_note.copy = copy;
}

void PageView::settleNote()
{
    if (!m_note.active || !m_doc) return;
    int number = 0, copy = 0;
    const int page = pageOfNotePosition(m_cursor.document() == m_note.story ? m_cursor.position() : 0, &number, &copy);
    if (page < 0) {
        leaveNote();
    } else {
        m_note.page = page;
        m_note.number = number;
        m_note.copy = copy;
    }
}

bool PageView::noteLineAtEdge(int dir)
{
    if (!m_note.active) return false;
    const auto r = rendered(m_note.page);
    FrameSpot spot;
    if (!r || !r->page || !hfSpotAt(*r, m_cursor.position(), &spot)) return true;
    if (!onEdgeLine(spot, dir)) return false;
    // (The first line of a part that goes on from the page before, or the last of one that goes on to the next page, is not the note's edge.)
    const QVector<NotePart> parts = partsOfEditedNote(m_note.page);
    const int at = partIndexAt(parts, m_cursor.position());
    return dir < 0 ? at <= 0 : at + 1 >= parts.size();
}

bool PageView::floatingPictureRect(int position, QRectF *onPage, int *pageOut)
{
    std::shared_ptr<Item> item;
    if (!floatingPictureItem(position, &item, pageOut)) return false;
    *onPage = item->rect;
    return true;
}

bool PageView::floatingPictureItem(int position, std::shared_ptr<Item> *item, int *pageOut)
{
    if (!m_doc || m_hf.active || m_note.active) return false;
    const QTextCharFormat cf = charFormatAt(m_doc->story(), position);
    const int id = cf.intProperty(flow::fp::AnchorId);
    if (id <= 0) return false;
    flow::Paginator &pg = m_doc->pager();
    const int page = pg.pageOfPosition(std::clamp(position, 0, std::max(0, m_doc->story()->characterCount() - 1)));
    for (int candidate : {page, page - 1, page + 1}) {
        if (candidate < 0) continue;
        const auto r = rendered(candidate);
        if (!r || !r->page) continue;
        const QString prefix = QStringLiteral("flow-object-%1-%2-").arg(r->page->doc->pages[0]->id).arg(id);
        for (const auto &it : r->page->doc->pages[0]->items)
            if (it->id.startsWith(prefix)) {
                *item = it;
                *pageOut = candidate;
                return true;
            }
    }
    return false;
}

// ---- the drawing grid and the alignment guides

namespace {
constexpr int kMostSnapObjects = 256;   // (the other objects of one page that are looked at, the nearest to the dragged object's start)
constexpr double kSnapPixels = 6;        // how near, in the window, an edge must come to be taken
}

void PageView::setObjectSnap(const SnapOptions &options)
{
    if (m_snap == options) return;
    m_snap = options;
    m_snap.spacing = std::clamp(std::isfinite(m_snap.spacing) ? m_snap.spacing : kDefaultSnapSpacing, kLeastSnapSpacing, kMostSnapSpacing);
    viewport()->update();
}

SnapTargets PageView::snapTargetsOnPage(int page, const QVector<int> &except, const QRectF &near)
{
    ++m_snapGathers;
    SnapTargets t;
    const auto r = rendered(page);
    if (!r || !r->page || !m_doc) return t;
    if (!m_draft && !m_web) {
        t.xs << shownGuides().v;
        t.ys << shownGuides().h;
    }
    if (!m_snap.snapObjects) return t;
    addPageTargets(t, r->page->size, r->page->doc->setup.margins);
    QStringList skip;
    for (const int position : except) {
        const int id = charFormatAt(commandStory(), position).intProperty(flow::fp::AnchorId);
        if (id > 0) skip << QStringLiteral("flow-object-%1-%2-").arg(r->page->doc->pages[0]->id).arg(id);
    }
    std::vector<std::pair<double, QRectF>> found;
    for (const auto &it : r->page->doc->pages[0]->items) {
        if (!it->id.startsWith(QLatin1String("flow-object-")) || it->hidden) continue;
        bool excluded = false;
        for (const QString &prefix : skip) excluded = excluded || it->id.startsWith(prefix);
        if (excluded) continue;
        const QRectF box = it->bounds();
        const double gapX = std::max({0.0, box.left() - near.right(), near.left() - box.right()}), gapY = std::max({0.0, box.top() - near.bottom(), near.top() - box.bottom()});
        found.emplace_back(gapX * gapX + gapY * gapY, box);
    }
    if (found.size() > size_t(kMostSnapObjects)) {
        std::nth_element(found.begin(), found.begin() + kMostSnapObjects, found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        found.resize(kMostSnapObjects);
    }
    for (const auto &f : found) addBoxTargets(t, f.second);
    return t;
}

// `r` is the box in the window that the drag works out; it is moved (carried) or its moving sides are taken to the grid and the guides. The lines to show are kept in the drag.
void PageView::snapDragBox(PictureDrag &d, QRectF *r, bool carried, bool left, bool right, bool top, bool bottom, Qt::KeyboardModifiers modifiers)
{
    d.lines.clear();
    if ((!m_snap.snapping() && shownGuides().h.isEmpty() && shownGuides().v.isEmpty()) || (modifiers & Qt::AltModifier) || !d.floating || m_pictureDragPage < 0 || m_pictureDragPage >= m_rects.size()) return;
    if (!carried && d.info.rotation != 0) return;   // (the sides of a turned object are not the box's)
    const double s = scale();
    const QRectF pr = m_rects[m_pictureDragPage].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
    if (!d.snapTargets) {
        d.snapTargets = true;
        QVector<int> except = selectedObjects();
        except << d.position;
        d.targets = snapTargetsOnPage(m_pictureDragPage, except, QRectF((d.start.left() - pr.left()) / s, (d.start.top() - pr.top()) / s, d.start.width() / s, d.start.height() / s));
    }
    ++m_snapSteps;
    QRectF onPage((r->left() - pr.left()) / s, (r->top() - pr.top()) / s, r->width() / s, r->height() / s);
    QPointF center = onPage.center();
    QRectF bounds = onPage;
    if (d.info.rotation != 0) {
        QTransform turn;
        turn.translate(center.x(), center.y());
        turn.rotate(d.info.rotation);
        turn.translate(-center.x(), -center.y());
        bounds = turn.mapRect(onPage);
    }
    const SnapTargets *targets = m_snap.snapObjects || !d.targets.xs.isEmpty() || !d.targets.ys.isEmpty() ? &d.targets : nullptr;
    const double within = kSnapPixels / s, grid = m_snap.snapGrid ? m_snap.spacing : 0;
    const SnapResult out = carried ? snapMovedBox(bounds, targets, grid, within) : snapSizedBox(bounds, left, right, top, bottom, targets, grid, within, kLeastPictureSize);
    if (carried) {
        onPage.translate(out.box.topLeft() - bounds.topLeft());
    } else {
        onPage = out.box;
    }
    *r = QRectF(pr.left() + onPage.left() * s, pr.top() + onPage.top() * s, onPage.width() * s, onPage.height() * s);
    const QRectF page = m_rects[m_pictureDragPage].translated(-d.scrollAtStart.x(), -d.scrollAtStart.y());
    if (out.lineX) d.lines << QLineF(page.left() + *out.lineX * s, page.top(), page.left() + *out.lineX * s, page.bottom());
    if (out.lineY) d.lines << QLineF(page.left(), page.top() + *out.lineY * s, page.right(), page.top() + *out.lineY * s);
}

// The grid's dots over a page (the painter is at the page's corner, in points): every dot at the spacing, or at a multiple of it where that would crowd.
void PageView::paintDrawingGrid(QPainter &p, int page)
{
    if (!m_snap.showGrid || page < 0 || page >= m_rects.size()) return;
    const QSizeF size = m_rects[page].size() / scale();
    double step = std::max(kLeastSnapSpacing, m_snap.spacing);
    while (step * scale() < 7) step *= 2;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.resetTransform();   // (dots one pixel wide, wherever they are)
    p.setPen(QColor(0x80, 0x84, 0x8C, 150));
    const QRectF dev = m_rects[page].translated(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    const QRectF area = viewport()->rect();
    for (double y = step; y < size.height(); y += step) {
        const double vy = dev.top() + y * scale();
        if (vy < area.top() - 1 || vy > area.bottom() + 1) continue;
        for (double x = step; x < size.width(); x += step) {
            const double vx = dev.left() + x * scale();
            if (vx >= area.left() - 1 && vx <= area.right() + 1) p.drawPoint(QPointF(std::round(vx), std::round(vy)));
        }
    }
    p.restore();
}

void PageView::paintSnapLines(QPainter &p)
{
    if (!m_pictureDrag.active || m_pictureDrag.lines.isEmpty()) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(QPen(QColor(230, 40, 60), 1));
    for (const QLineF &l : m_pictureDrag.lines) p.drawLine(l);
    p.restore();
}

bool PageView::sideFloatingRect(int position, QRectF *onPage)
{
    if (!m_doc || !m_hf.active || !isDrawnObjectAt(m_hf.story, position)) return false;
    const int id = charFormatAt(m_hf.story, position).intProperty(flow::fp::AnchorId);
    const auto r = rendered(sidePage());
    if (id <= 0 || !r || !r->page) return false;
    const QString prefix = QStringLiteral("flow-object-%1-%2-").arg(r->page->doc->pages[0]->id).arg(id);
    for (const auto &it : r->page->doc->pages[0]->items)
        if (it->id.startsWith(prefix)) {
            *onPage = it->rect;
            return true;
        }
    return false;
}

int PageView::sideFloatingAt(const Hit &hit)
{
    if (!m_doc || !m_hf.active || hit.page != sidePage()) return -1;
    const auto r = rendered(hit.page);
    if (!r || !r->page) return -1;
    const QString head = QStringLiteral("flow-object-%1-").arg(r->page->doc->pages[0]->id);
    const auto &items = r->page->doc->pages[0]->items;
    for (auto it = items.crbegin(); it != items.crend(); ++it) {
        const auto &item = *it;
        if (!item->id.startsWith(head) || !reachesPoint(*item, hit.point)) continue;
        const int id = item->id.mid(head.size()).section(QLatin1Char('-'), 0, 0).toInt();
        // The anchor of the object: the drawn character of the story that names it.
        for (QTextBlock b = m_hf.story->begin(); b.isValid(); b = b.next())
            for (QTextBlock::iterator fi = b.begin(); !fi.atEnd(); ++fi) {
                const QTextFragment fr = fi.fragment();
                if (fr.charFormat().intProperty(flow::fp::AnchorId) != id) continue;
                const QString text = fr.text();
                for (int k = 0; k < text.size(); ++k)
                    if (text[k] == QChar::ObjectReplacementCharacter && isDrawnObjectAt(m_hf.story, fr.position() + k)) return fr.position() + k;
            }
    }
    return -1;
}

int PageView::floatingPictureAt(const Hit &hit)
{
    if (!m_doc || hit.page < 0 || m_hf.active || m_note.active) return -1;
    const auto r = rendered(hit.page);
    if (!r || !r->page) return -1;
    // (The objects of any kind that can be selected: a picture, or a shape, text box, or line the program draws.)
    QVector<int> ids, pictureIds;
    const auto &items = r->page->doc->pages[0]->items;
    for (auto it = items.crbegin(); it != items.crend(); ++it) {
        const auto &item = *it;
        if (!item->id.startsWith(QLatin1String("flow-object-")) || !reachesPoint(*item, hit.point)) continue;
        const QStringList parts = item->id.split(QLatin1Char('-'));
        if (parts.size() >= 3) {
            ids << parts[parts.size() - 2].toInt();
            if (item->type() == ItemType::Picture) pictureIds << ids.last();
        }
    }
    if (ids.isEmpty()) return -1;
    // The anchor of the object: a character of the text of the page (or the pages round it) that names it.
    flow::Paginator &pg = m_doc->pager();
    const int from = pg.pagesKnown() > hit.page ? pg.page(std::max(0, hit.page - 1)).start.pos : 0;
    const int to = pg.pagesKnown() > hit.page + 1 ? pg.page(hit.page + 1).start.pos + 1 : m_doc->story()->characterCount();
    const QTextDocument *story = m_doc->story();
    for (int id : ids)
        for (QTextBlock b = story->findBlock(from); b.isValid() && b.position() <= to; b = b.next())
            for (QTextBlock::iterator fi = b.begin(); !fi.atEnd(); ++fi) {
                const QTextFragment fr = fi.fragment();
                int object = fr.charFormat().intProperty(flow::fp::AnchorId);
                for (int step = 0; object > 0 && object <= m_doc->flow().objects.size() && step < 4; ++step) {
                    if (object == id) {
                        const QString text = fr.text();
                        for (int k = 0; k < text.size(); ++k)
                            if (text[k] == QChar::ObjectReplacementCharacter && (pictureIds.contains(id) || isDrawnObjectAt(story, fr.position() + k))) return fr.position() + k;
                    }
                    object = m_doc->flow().objects[object - 1].next;
                }
            }
    return -1;
}

int PageView::cursorSection()
{
    if (!m_doc) return 0;
    if (m_hf.active) return m_hf.section;
    if (m_note.active) {
        flow::Paginator &pg = m_doc->pager();
        pg.paginate(m_note.page);
        return pg.pagesKnown() > 0 ? pg.page(std::clamp(m_note.page, 0, pg.pagesKnown() - 1)).start.section : 0;
    }
    return m_doc->sectionAt(m_cursor.position());
}

// ---- (status bar) the caret's line and column: one separate block, for the status bar
// The caret's line (counted from the top of the page, from 1) and column (from 1) in the text of the page; in a cell of a table, the line is counted from the top of the cell. A
// selected drawing or picture has the place of the character it stands for. False where the caret is not in the page's own text lines or a cell: in a header or footer, a note, or a
// text box, or on a page that is not laid out.
bool PageView::caretLineColumn(int *line, int *column)
{
    if (!m_doc || m_hf.active || m_note.active) return false;
    const int picture = selectedPicture();
    const int position = picture >= 0 ? picture : m_cursor.position();
    int page = 0;
    QLineF at;
    if (!caretLine(position, &page, &at)) return false;
    const auto r = rendered(page);
    if (!r || !r->page || r->boxes.isEmpty()) return false;
    // (A column is one character you can see: a letter outside the basic plane takes two places in the text, and is one here.)
    auto columnOf = [this, position](int lineStart) {
        const QTextBlock block = m_doc->story()->findBlock(lineStart);
        const QString lead = block.text().mid(std::max(0, lineStart - block.position()), std::max(0, position - lineStart));
        int characters = 0;
        for (const QChar ch : lead)
            if (!ch.isLowSurrogate()) ++characters;
        return characters + 1;
    };
    for (const auto &fragment : r->page->tables) {
        int number = 0, start = 0;
        if (fragment->lineInCell(position, &number, &start)) {
            *line = number;
            *column = columnOf(start);
            return true;
        }
    }
    if (FrameSpot spot; frameSpotAt(*r, position, &spot)) return false;
    const LayoutCache::FrameLayout fl = r->layouts.textFrame(*r->page->doc, *r->boxes.first(), r->page->number, RenderOptions());
    if (!fl.layout) return false;
    // (The line is the one the caret is drawn on: a position at the end of a line that wraps is also the start of the next.)
    const double middle = (at.y1() + at.y2()) / 2;
    int number = 0;
    for (int f = 0; f < r->boxes.size(); ++f) {
        const double top = r->boxes[f]->rect.top();
        for (const auto &l : fl.layout->lineInfo(f)) {
            ++number;
            const int a = l.docPos + r->page->storyFrom;
            if (middle >= top + l.rect.top() && middle <= top + l.rect.bottom() && position >= a && position <= std::max(l.docEnd, l.docPos) + r->page->storyFrom) {
                *line = number;
                *column = columnOf(a);
                return true;
            }
        }
    }
    return false;
}

} // namespace jp::write
