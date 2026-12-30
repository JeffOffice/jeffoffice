#include "app/pagepaint.h"
#include "core/items.h"

#include "app/grammarcheck.h"
#include "app/writetags.h"
#include "core/spellcheck.h"
#include "core/tableops.h"

#include "flow/flowdocument.h"

#include <QCoreApplication>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>

namespace jp::write {

namespace {

qint64 s_bandsVisited = 0;

// The bands of a search that touch the places from..to of a story: the bands are in order and do not overlap, so they are found by their place and only those there are visited.
template <class F>
void forBandsIn(const QVector<QPair<int, int>> &bands, int from, int to, F each)
{
    auto it = std::lower_bound(bands.cbegin(), bands.cend(), from, [](const QPair<int, int> &w, int at) { return w.second <= at; });
    for (; it != bands.cend() && it->first <= to; ++it) {
        ++s_bandsVisited;
        each(*it);
    }
}

// The story that the page's text boxes show: the text of the document (a header, a footer, or a note is a story of its own).
QString bodyStoryId(const flow::MaterializedPage &page)
{
    for (const QString &id : page.boxes)
        if (const Item *item = page.doc->item(id))
            if (item->type() == ItemType::Text) return static_cast<const TextItem *>(item)->storyId;
    return QString();
}

std::function<void(const flow::MaterializedPage &, const PageDrawing &)> s_observer;
int s_anchorsExamined = 0;

// A red wave under [x1, x2] at the height y, as the text engine draws the waves under the words of its own text.
void paintWave(QPainter *p, double x1, double x2, double y)
{
    QPainterPath wave;
    wave.moveTo(x1, y);
    for (double x = x1; x < x2; x += 2) wave.lineTo(x + 1, y + ((int(x / 2) % 2) ? -1 : 1));
    p->setPen(QPen(QColor(220, 30, 30), 0.6));
    p->setBrush(Qt::NoBrush);
    p->drawPath(wave);
}

// The misspelled words in the cells of the page's tables: the rows are drawn apart from the page's text, so their words are underlined here, in the places the
// rows' own lines are.
void paintCellWaves(QPainter *p, const flow::MaterializedPage &page, const PageDrawing &d)
{
    for (const auto &fragment : page.tables) {
        p->save();
        p->setClipRect(fragment->rect());
        fragment->forTexts([&](const StoryLayout &text) {
            const int first = text.firstPosition(0), last = text.lastPosition(0);
            if (first < 0) return;
            QVector<QPair<int, int>> words;
            for (const auto &w : d.spelling->misspelledIn(first, last + 1))
                if (!(d.typingAt >= w.first && d.typingAt <= w.second)) words << w;
            if (words.isEmpty()) return;
            // Where the text's own coordinates are on the page: a caret in it is in both.
            QLineF onPage;
            int frame = 0;
            QRectF inText;
            if (!fragment->caretLine(first, &onPage) || !text.caretRect(first, &frame, &inText)) return;
            const QPointF origin = onPage.p1() - inText.topLeft();
            for (const StoryLayout::LineInfo &line : text.lineInfo(0))
                for (const auto &w : words) {
                    const int s = std::max(w.first, line.docPos), e = std::min(w.second, line.docEnd);
                    if (s >= e) continue;
                    double x1 = 1e18, x2 = -1e18;
                    for (const QRectF &r : text.rangeRects(0, s, e)) {
                        x1 = std::min(x1, r.left());
                        x2 = std::max(x2, r.right());
                    }
                    if (x2 > x1) paintWave(p, origin.x() + x1, origin.x() + x2, origin.y() + line.baseline + 2);
                }
        });
        p->restore();
    }
}

// The words a search found in the cells of the page's tables, in the places the rows' own lines are (the rows are drawn apart from the page's text).
void paintCellFound(QPainter *p, const flow::MaterializedPage &page, const PageDrawing &d)
{
    for (const auto &fragment : page.tables) {
        p->save();
        p->setClipRect(fragment->rect());
        fragment->forTexts([&](const StoryLayout &text) {
            const int first = text.firstPosition(0), last = text.lastPosition(0);
            if (first < 0) return;
            QVector<QPair<int, int>> words;
            forBandsIn(*d.found, first, last, [&](const QPair<int, int> &w) { words << w; });
            if (words.isEmpty()) return;
            QLineF onPage;
            int frame = 0;
            QRectF inText;
            if (!fragment->caretLine(first, &onPage) || !text.caretRect(first, &frame, &inText)) return;
            const QPointF origin = onPage.p1() - inText.topLeft();
            for (const StoryLayout::LineInfo &line : text.lineInfo(0))
                for (const auto &w : words) {
                    const int s = std::max(w.first, line.docPos), e = std::min(w.second, line.docEnd);
                    if (s >= e) continue;
                    double x1 = 1e18, x2 = -1e18;
                    for (const QRectF &r : text.rangeRects(0, s, e)) {
                        x1 = std::min(x1, r.left());
                        x2 = std::max(x2, r.right());
                    }
                    if (x2 > x1) p->fillRect(QRectF(origin.x() + x1, origin.y() + line.rect.top(), x2 - x1, line.rect.height()), QColor(255, 220, 0, 110));
                }
        });
        p->restore();
    }
}

// The fields of the text of the page shaded light gray (Options > Display > Field shading), as the content controls' boxes are.
void paintFieldShading(QPainter *p, flow::MaterializedPage &page, LayoutCache *layouts, const RenderOptions &opt, const QVector<ControlMark> &marks, const QColor &color)
{
    const QString bodyId = bodyStoryId(page);
    const Story *body = bodyId.isEmpty() ? nullptr : page.doc->story(bodyId);
    if (!body || !body->doc || !layouts) return;
    const int length = body->doc->characterCount();
    for (const QString &id : page.boxes) {
        const Item *item = page.doc->item(id);
        if (!item || item->type() != ItemType::Text) continue;
        const auto *box = static_cast<const TextItem *>(item);
        const LayoutCache::FrameLayout fl = layouts->textFrame(*page.doc, *box, page.number, opt);
        if (!fl.layout || fl.frame < 0) continue;
        p->save();
        for (const ControlMark &mark : marks) {
            if (mark.from >= page.storyFrom + length) break;
            const int from = std::max(0, mark.from - page.storyFrom), to = std::min(length, mark.to + 1 - page.storyFrom);
            if (to <= from) continue;
            for (const QRectF &r : fl.layout->rangeRects(fl.frame, from, to)) {
                const QRectF at = box->textTransform().mapRect(r);
                if (at.width() >= 1.5) p->fillRect(at, color);
            }
        }
        p->restore();
    }
}

// A small anchor in the margin beside the line of each object that is set at a place on the page and is anchored in the text of the page (the page's body story, as the
// positions of its text have it). Where the margin is too narrow the anchor stands just inside the page's edge.
void paintAnchorMarks(QPainter *p, flow::MaterializedPage &page, LayoutCache *layouts, const RenderOptions &opt)
{
    const QString bodyId = bodyStoryId(page);
    const Story *body = bodyId.isEmpty() ? nullptr : page.doc->story(bodyId);
    if (!body || !body->doc || !layouts) return;
    QVector<int> anchors;
    for (QTextBlock b = body->doc->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.charFormat().hasProperty(flow::fp::AnchorId)) continue;
            for (int i = 0; i < int(f.length()); ++i) anchors.push_back(f.position() + i);
        }
    s_anchorsExamined += int(anchors.size());
    if (anchors.isEmpty()) return;
    for (const QString &id : page.boxes) {
        const Item *item = page.doc->item(id);
        if (!item || item->type() != ItemType::Text) continue;
        const auto *box = static_cast<const TextItem *>(item);
        const LayoutCache::FrameLayout fl = layouts->textFrame(*page.doc, *box, page.number, opt);
        if (!fl.layout || fl.frame < 0) continue;
        for (const int at : anchors) {
            int frame = 0;
            QRectF inText;
            if (!fl.layout->caretRect(at, &frame, &inText) || frame != fl.frame) continue;
            const QRectF line = box->textTransform().mapRect(inText);
            const double x = std::max(1.0, page.bodyArea.left() - 11.0), y = line.top() + 1;
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(QPen(QColor(90, 120, 200), 0.9));
            p->setBrush(Qt::NoBrush);
            p->drawEllipse(QPointF(x + 4, y + 2), 1.6, 1.6);
            p->drawLine(QPointF(x + 4, y + 3.6), QPointF(x + 4, y + 10));
            p->drawLine(QPointF(x + 2, y + 5), QPointF(x + 6, y + 5));
            QPainterPath hook;
            hook.moveTo(x + 0.5, y + 7.5);
            hook.quadTo(x + 1.5, y + 11, x + 4, y + 10);
            hook.quadTo(x + 6.5, y + 11, x + 7.5, y + 7.5);
            p->drawPath(hook);
            p->restore();
        }
    }
}

// The boxes of the content controls (the text of the page): a light shade over each, and for the one the caret is in an outline with its title on a tab above.
void paintControlMarks(QPainter *p, flow::MaterializedPage &page, LayoutCache *layouts, const RenderOptions &opt, const PageDrawing &d)
{
    const QString bodyId = bodyStoryId(page);
    const Story *body = bodyId.isEmpty() ? nullptr : page.doc->story(bodyId);
    if (!body || !body->doc || !layouts) return;
    const int length = body->doc->characterCount();
    // The controls of this page's own range of the text (the list is in the order of their starts: a later one is past the page).
    QVector<const ControlMark *> here;
    for (const ControlMark &mark : *d.controls) {
        if (mark.from >= page.storyFrom + length) break;
        if (mark.to + 1 > page.storyFrom) here.push_back(&mark);
    }
    if (here.isEmpty()) return;
    for (const QString &id : page.boxes) {
        const Item *item = page.doc->item(id);
        if (!item || item->type() != ItemType::Text) continue;
        const auto *box = static_cast<const TextItem *>(item);
        const LayoutCache::FrameLayout fl = layouts->textFrame(*page.doc, *box, page.number, opt);
        if (!fl.layout || fl.frame < 0) continue;
        p->save();
        for (const ControlMark *markp : here) {
            const ControlMark &mark = *markp;
            const int from = std::max(0, mark.from - page.storyFrom), to = std::min(length, mark.to + 1 - page.storyFrom);
            if (to <= from) continue;
            const QVector<QRectF> rects = fl.layout->rangeRects(fl.frame, from, to);
            QRectF first, lastRect;
            for (const QRectF &r : rects) {
                const QRectF at = box->textTransform().mapRect(r).adjusted(-1, 0, 1, 0);
                if (at.width() < 1.5) continue;
                if (first.isNull()) first = at;
                lastRect = at;
                p->fillRect(at, QColor(0, 0, 0, mark.focus ? 10 : 22));
                if (mark.focus) {
                    p->setPen(QPen(QColor(0x2b, 0x6c, 0xb0), 0.8));
                    p->setBrush(Qt::NoBrush);
                    p->drawRect(at);
                }
            }
            if (mark.focus && mark.add && !lastRect.isNull()) {
                const QRectF button(lastRect.right() + 3, lastRect.top(), kAddButtonWidth, std::max(lastRect.height(), kAddButtonWidth));
                p->fillRect(button, QColor(0x2b, 0x6c, 0xb0));
                p->setPen(QPen(Qt::white, 1.2));
                p->drawLine(QPointF(button.center().x() - 3.5, button.center().y()), QPointF(button.center().x() + 3.5, button.center().y()));
                p->drawLine(QPointF(button.center().x(), button.center().y() - 3.5), QPointF(button.center().x(), button.center().y() + 3.5));
            }
            if (mark.focus && !first.isNull() && !mark.title.isEmpty()) {
                QFont f;
                f.setPointSizeF(7);
                p->setFont(f);
                const QFontMetricsF fm(f);
                const double w = std::min(120.0, fm.horizontalAdvance(mark.title) + 8), h = fm.height() + 2;
                const QRectF tab(first.left(), first.top() - h, w, h);
                p->fillRect(tab, QColor(0x2b, 0x6c, 0xb0));
                p->setPen(Qt::white);
                p->drawText(tab.adjusted(4, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft, fm.elidedText(mark.title, Qt::ElideRight, w - 8));
            }
        }
        p->restore();
    }
}

// While a header or footer is edited the text of the page is dimmed (the headers and footers are not), and the edge of the one being edited is a dashed line with its name.
void paintEditedEdge(QPainter *p, const flow::MaterializedPage &page, const PageDrawing &d)
{
    QPainterPath dim;
    dim.addRect(QRectF(QPointF(0, 0), page.size));
    auto keepClear = [&](const QRectF &r) {
        QPainterPath hole;
        hole.addRect(r);
        dim = dim.subtracted(hole);
    };
    for (const auto &fb : page.furniture)
        if (const Item *item = page.doc->item(fb.itemId)) keepClear(item->rect);
    for (const auto &fragment : page.furnitureTables) keepClear(fragment->rect());
    p->save();
    p->setRenderHint(QPainter::Antialiasing, false);
    p->fillPath(dim, QColor(255, 255, 255, 150));
    // (Without the document text, the text area is covered by the page's own color; the headers and footers stay.)
    if (d.hideBody && !d.editIsNote) {
        QPainterPath body;
        body.addRect(page.bodyArea);
        for (const auto &fb : page.furniture)
            if (const Item *item = page.doc->item(fb.itemId)) body = body.subtracted([&] { QPainterPath r; r.addRect(item->rect); return r; }());
        p->fillPath(body, d.pageColor.isValid() ? d.pageColor : QColor(Qt::white));
    }
    const double y = d.editFooter ? page.bodyArea.bottom() : page.bodyArea.top();
    p->setPen(QPen(QColor(90, 90, 90), 0.6, Qt::DashLine));
    p->drawLine(QPointF(0, y), QPointF(page.size.width(), y));
    // The name, on the dimmed side of the line.
    const QString name = d.editFooter ? QCoreApplication::translate("jp::write::PageView", "Footer") : QCoreApplication::translate("jp::write::PageView", "Header");
    QFont f;
    f.setPixelSize(9);
    p->setFont(f);
    const QRectF label(page.bodyArea.left(), d.editFooter ? y - 13.5 : y + 0.5, 15 + QFontMetricsF(f).horizontalAdvance(name), 13);
    p->fillRect(label, QColor(0xE8, 0xE8, 0xE8));
    p->setPen(QColor(0x40, 0x40, 0x40));
    p->drawText(label, Qt::AlignCenter, name);
    p->restore();
}

} // namespace

qint64 bandsVisitedForTest() { return s_bandsVisited; }

int anchorsExaminedByPagePaint() { return s_anchorsExamined; }

void setPaintObserver(const std::function<void(const flow::MaterializedPage &, const PageDrawing &)> &observer) { s_observer = observer; }

namespace {
// The objects that float, set aside for as long as this lives (the page's text was laid out round them and stays so), and put back in their places after.
struct FloatingSetAside {
    explicit FloatingSetAside(flow::MaterializedPage &page) : m_items(page.doc->pages[0]->items)
    {
        for (size_t i = 0; i < m_items.size(); ++i)
            if (m_items[i]->id.startsWith(QLatin1String("flow-object-"))) m_kept.push_back({i, m_items[i]});
        for (size_t k = m_kept.size(); k-- > 0;) m_items.erase(m_items.begin() + m_kept[k].first);
    }
    ~FloatingSetAside()
    {
        for (const auto &k : m_kept) m_items.insert(m_items.begin() + std::min(k.first, m_items.size()), k.second);
    }
    FloatingSetAside(const FloatingSetAside &) = delete;
    FloatingSetAside &operator=(const FloatingSetAside &) = delete;

private:
    ItemList &m_items;
    std::vector<std::pair<size_t, ItemPtr>> m_kept;
};
} // namespace

void paintPage(QPainter *p, flow::MaterializedPage &page, LayoutCache *layouts, const PageDrawing &d)
{
    if (s_observer) s_observer(page, d);
    std::unique_ptr<FloatingSetAside> aside;
    if (!d.drawings && page.doc && !page.doc->pages.empty()) aside = std::make_unique<FloatingSetAside>(page);
    PaintContext ctx;
    ctx.doc = page.doc.get();
    ctx.cache = layouts;
    ctx.pageNumber = page.number;
    ctx.pageCount = d.pageCount;
    ctx.opt.output = d.output;
    ctx.opt.textOutput = d.textOutput;
    ctx.opt.showSpecial = d.marks;
    ctx.opt.specialKinds = d.markKinds;
    ctx.opt.shadeFields = d.shadeFields && !d.output;
    ctx.opt.grayscale = d.grayscale;
    ctx.opt.maxImageDpi = d.maxImageDpi;
    ctx.opt.flattenTransparency = d.flattenTransparency;
    ctx.opt.exactImageDpi = true;
    ctx.opt.filtersLater = d.filtersLater;
    if (d.tagger) d.tagger->install(&ctx, page);
    const QString bodyId = bodyStoryId(page);
    const Story *body = bodyId.isEmpty() ? nullptr : page.doc->story(bodyId);
    // The selection, in the positions of the page's own story.
    if (d.selectionFrom >= 0 && d.selectionTo > d.selectionFrom && body && body->doc) {
        const int from = std::max(0, d.selectionFrom - page.storyFrom), to = std::min(body->doc->characterCount() - 1, d.selectionTo - page.storyFrom);
        if (to > from) {
            ctx.opt.editStory = bodyId;
            ctx.opt.selFrom = from;
            ctx.opt.selTo = to;
        }
    }
    if (!d.selectionMore.isEmpty() && body && body->doc) {
        for (const QPair<int, int> &more : d.selectionMore) {
            const int from = std::max(0, more.first - page.storyFrom), to = std::min(body->doc->characterCount() - 1, more.second - page.storyFrom);
            if (to > from) ctx.opt.selMore.push_back({from, to});
        }
        if (!ctx.opt.selMore.isEmpty()) ctx.opt.editStory = bodyId;
    }
    // The misspelled words, in the same positions.
    if (d.spelling && !d.output && body && body->doc) {
        const int length = body->doc->characterCount();
        QVector<QPair<int, int>> words;
        for (const auto &w : d.spelling->misspelledIn(page.storyFrom, page.storyFrom + length)) {
            if (d.typingAt >= w.first && d.typingAt <= w.second) continue;
            if (inTable(d.spelling->story()->findBlock(w.first))) continue;   // (the rows are not in the page's text: see paintCellWaves)
            words << qMakePair(std::max(0, w.first - page.storyFrom), std::min(length, w.second - page.storyFrom));
        }
        if (!words.isEmpty()) ctx.opt.misspelled.insert(bodyId, words);
    }
    // The grammar and style issues, in the same positions (those in a table's cells are left out: the rows are drawn apart from the page's text).
    if (d.grammar && !d.output && body && body->doc && d.spelling) {
        const int length = body->doc->characterCount();
        QVector<QPair<int, int>> issues;
        for (const auto &g : d.grammar->issuesIn(page.storyFrom, page.storyFrom + length)) {
            if (d.typingAt >= g.start && d.typingAt <= g.end) continue;
            if (inTable(d.spelling->story()->findBlock(g.start))) continue;
            issues << qMakePair(std::max(0, g.start - page.storyFrom), std::min(length, g.end - page.storyFrom));
        }
        if (!issues.isEmpty()) ctx.opt.grammar.insert(bodyId, issues);
    }
    // The words a search found, in the same positions.
    if (d.found && !d.output && body && body->doc) {
        const int length = body->doc->characterCount();
        QVector<QPair<int, int>> words;
        forBandsIn(*d.found, page.storyFrom, page.storyFrom + length - 1, [&](const QPair<int, int> &w) { words << qMakePair(std::max(0, w.first - page.storyFrom), std::min(length, w.second - page.storyFrom)); });
        if (!words.isEmpty()) ctx.opt.found.insert(bodyId, words);
    }
    // The header, footer, or note being edited: the selection and the misspelled words in the boxes that show it.
    if (d.editedStory) {
        auto inBoxes = [&](const QVector<flow::MaterializedPage::FurnitureBox> &boxes) {
            for (const auto &fb : boxes) {
                if (fb.source != d.editedStory) continue;
                const Item *item = page.doc->item(fb.itemId);
                if (!item || item->type() != ItemType::Text) continue;
                const QString id = static_cast<const TextItem *>(item)->storyId;
                const Story *shown = page.doc->story(id);
                if (!shown || !shown->doc) continue;
                const int length = shown->doc->characterCount();
                if (d.editSelFrom >= 0 && d.editSelTo > d.editSelFrom && ctx.opt.editStory.isEmpty()) {
                    const int from = std::max(0, d.editSelFrom - fb.from), to = std::min(length - 1, d.editSelTo - fb.from);
                    if (to > from) {
                        ctx.opt.editStory = id;
                        ctx.opt.selFrom = from;
                        ctx.opt.selTo = to;
                    }
                }
                if (d.editSpelling && !d.output) {
                    QVector<QPair<int, int>> words;
                    for (const auto &w : d.editSpelling->misspelledIn(fb.from, fb.from + length)) {
                        if (d.editTypingAt >= w.first && d.editTypingAt <= w.second) continue;
                        words << qMakePair(std::max(0, w.first - fb.from), std::min(length, w.second - fb.from));
                    }
                    if (!words.isEmpty()) ctx.opt.misspelled.insert(id, words);
                }
            }
        };
        inBoxes(page.furniture);
        inBoxes(page.noteBoxes);
    }
    // The words a search found in the headers, footers, and notes: in the boxes that show them.
    if (d.foundIn && !d.output) {
        auto inBoxes = [&](const QVector<flow::MaterializedPage::FurnitureBox> &boxes) {
            for (const auto &fb : boxes) {
                if (!fb.source) continue;
                const Item *item = page.doc->item(fb.itemId);
                if (!item || item->type() != ItemType::Text) continue;
                const QString id = static_cast<const TextItem *>(item)->storyId;
                const Story *shown = page.doc->story(id);
                if (!shown || !shown->doc) continue;
                const int length = shown->doc->characterCount();
                QVector<QPair<int, int>> words;
                for (const auto &w : d.foundIn(fb.source))
                    if (w.second > fb.from && w.first < fb.from + length) words << qMakePair(std::max(0, w.first - fb.from), std::min(length, w.second - fb.from));
                if (!words.isEmpty()) ctx.opt.found.insert(id, words);
            }
        };
        inBoxes(page.furniture);
        inBoxes(page.noteBoxes);
    }
    Renderer::paintPage(p, ctx, 0);
    if (d.controls && !d.output && !d.controls->isEmpty()) paintControlMarks(p, page, layouts, ctx.opt, d);
    if (d.fields && !d.output && !d.fields->isEmpty()) paintFieldShading(p, page, layouts, ctx.opt, *d.fields, QColor(0, 0, 0, 30));
    if (d.parts && !d.output && !d.parts->isEmpty()) paintFieldShading(p, page, layouts, ctx.opt, *d.parts, QColor(40, 170, 90, 45));
    if (!d.output && (d.markKinds & tp::special::Anchor) && d.marks && !d.editedStory) paintAnchorMarks(p, page, layouts, ctx.opt);
    flow::TablePaint tables;
    tables.output = d.textOutput;
    tables.inBoxes = d.drawings;
    tables.marks = d.marks;
    tables.markKinds = d.markKinds;
    tables.selFrom = d.selectionFrom;
    tables.selTo = d.selectionTo;
    tables.selMore = d.selectionMore;
    if (d.tagger) d.tagger->install(&tables);
    flow::paintTables(p, page, tables);
    if (d.gridlines && !d.output) {
        p->save();
        QPen pen(QColor(0x80, 0x80, 0x80, 0xA0), 0);
        pen.setStyle(Qt::DotLine);
        p->setPen(pen);
        p->setBrush(Qt::NoBrush);
        for (const auto &fragment : page.tables) fragment->forCellBoxes([&](const QRectF &box, int, int, int) { p->drawRect(box); });
        p->restore();
    }
    if (d.spelling && !d.output) paintCellWaves(p, page, d);
    if (d.found && !d.output) paintCellFound(p, page, d);
    if (d.editedStory && !d.output && !d.editIsNote) paintEditedEdge(p, page, d);
    if (d.draft && !d.output) {
        // (The margins above and below the text hold the header and footer only: Draft leaves them blank.)
        p->fillRect(QRectF(0, 0, page.size.width(), page.bodyArea.top()), Qt::white);
        p->fillRect(QRectF(0, page.bodyArea.bottom(), page.size.width(), page.size.height() - page.bodyArea.bottom()), Qt::white);
    }
}

} // namespace jp::write
