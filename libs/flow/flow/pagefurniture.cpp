// What a page has besides its text: the header and the footer, and the room they take. (The paginator's functions for them are here, apart from
// its layout of the text.)

#include "flow/paginator.h"
#include "core/items.h"

#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocumentFragment>
#include <QTextDocument>
#include <algorithm>
#include <cmath>

namespace jp::flow {

namespace {

// A header or footer never leaves the text less than this much of the page's height.
constexpr double kLeastBody = 36;

} // namespace

// The height a header or footer story takes laid out at `width`: its lines from the top to the bottom of the last, and (a header's) the space after that.
double Paginator::storyHeight(const QTextDocument *story, double width, int number, bool withSpaceAfter, double rightRoom)
{
    const auto key = storyKey(story, width, rightRoom);
    const auto found = m_storyHeights.find(key);
    if (found != m_storyHeights.end()) return found->second;
    if (storyHasTables(story)) {
        // As tall as its text and its tables together, measured once, at the first page that uses it and laid out as for page 1 of a document of one page: the pages are made before
        // their count is known, and a story is measured for all of them as a story without tables is. (A table that the page's number or count makes wrap differently, as the
        // tenth page's two digits may, is then not as tall as the room kept for it: it is drawn as the page's own number has it.)
        const std::shared_ptr<const HeaderTables> laid = headerTablesOf(story, width, 1, rightRoom, withSpaceAfter, 1, 1);
        if (m_storyLines.size() > 4096) m_storyLines.clear();
        m_storyLines[key] = laid->lines;   // (what its paragraphs anchor is set from these)
        if (m_storyHeights.size() > 4096) m_storyHeights.clear();
        m_storyHeights.emplace(key, laid->height);
        return laid->height;
    }
    FrameSpec fs;
    fs.size = QSizeF(width, 100000);
    fs.insets = QMarginsF(0, 0, 0, 0);
    fs.columns = 1;
    fs.hyphenate = false;
    fs.tabsRunOff = true;
    fs.rightRoom = rightRoom;
    fs.ctx.doc = m_doc->fields;
    fs.ctx.pageNumber = number;
    fs.ctx.pageCount = std::max(number, int(m_starts.size()));
    StoryLayout layout;
    layout.build(story, {fs}, m_doc->env);
    // (The space after a last paragraph that is only line breaks is not kept below it: such a paragraph is made to take room by its lines. This rests on one practice document,
    // V084, whose header ends so and does not have the space after that paragraph in its height.)
    bool onlyBreaks = false;
    if (const QTextBlock last = story->lastBlock(); last.isValid()) {
        const QString text = last.text();
        onlyBreaks = !text.isEmpty() && std::all_of(text.cbegin(), text.cend(), [](QChar c) { return c == QChar::LineSeparator; });
    }
    double height = layout.usedHeight(0) + (withSpaceAfter && !onlyBreaks ? layout.trailingSpace() : 0.0);
    const QVector<StoryLayout::LineInfo> lines = layout.lineInfo(0);
    // The paragraphs set out of the text (a frame, as the page number's) are drawn where the paragraph after them begins and take no room there; but the story is as tall as
    // they are, one under another, from there: as the lowest of them reaches.
    {
        bool inFrame = false;
        double top = 0, reach = 0;
        for (const StoryLayout::LineInfo &l : lines) {
            if (!story->findBlock(l.docStart).blockFormat().boolProperty(tp::OutOfFlow)) {
                inFrame = false;
                continue;
            }
            if (!inFrame) {
                inFrame = true;
                top = l.rect.top();
                reach = 0;
            }
            reach += l.rect.height();
            height = std::max(height, top + reach);
        }
    }
    if (m_storyLines.size() > 4096) m_storyLines.clear();
    m_storyLines[key] = lines;
    // (A story is measured once, at the first page that uses it: a page number is no wider on the next.)
    if (m_storyHeights.size() > 4096) m_storyHeights.clear();
    m_storyHeights.emplace(key, height);
    return height;
}

namespace {

// What the fields of a story shown on a page that the document has pages of: the page's number, the document's page count, the section's, from the document's notes' source for
// the rest.
class PageFields : public FieldSource {
public:
    PageFields(const FieldSource *base, int pages, int sectionPages) : m_base(base), m_pages(pages), m_sectionPages(sectionPages) {}
    int firstPageNumber() const override { return m_base ? m_base->firstPageNumber() : 1; }
    QString pageNumberFormat() const override { return m_base ? m_base->pageNumberFormat() : QString(); }
    QString businessField(const QString &key) const override { return m_base ? m_base->businessField(key) : QString(); }
    QStringList mergeFields() const override { return m_base ? m_base->mergeFields() : QStringList(); }
    QString mergeValue(int record, const QString &field) const override { return m_base ? m_base->mergeValue(record, field) : QString(); }
    const QTextDocument *storyDoc(const QString &id) const override { return m_base ? m_base->storyDoc(id) : nullptr; }
    QList<const QTextDocument *> storyDocs() const override { return m_base ? m_base->storyDocs() : QList<const QTextDocument *>(); }
    int pageTotal() const override { return m_pages; }
    int sectionPageTotal() const override { return m_sectionPages; }
    int footnotesBefore() const override { return m_base ? m_base->footnotesBefore() : 0; }
    int endnotesBefore() const override { return m_base ? m_base->endnotesBefore() : 0; }
    QStringList carriedNotes() const override { return m_base ? m_base->carriedNotes() : QStringList(); }
    double noteSeparatorHeight() const override { return m_base ? m_base->noteSeparatorHeight() : 0; }
    double noteNoticeHeight() const override { return m_base ? m_base->noteNoticeHeight() : 0; }
    double noteContinuationHeight() const override { return m_base ? m_base->noteContinuationHeight() : 0; }
    const QTextDocument *noteNoticeStory() const override { return m_base ? m_base->noteNoticeStory() : nullptr; }
    const QTextDocument *noteContinuationStory() const override { return m_base ? m_base->noteContinuationStory() : nullptr; }
    double noteContinuationRuleAt() const override { return m_base ? m_base->noteContinuationRuleAt() : -1; }
    double noteContinuationRuleFrom() const override { return m_base ? m_base->noteContinuationRuleFrom() : 0; }
    bool noteContinuationRuleFull() const override { return m_base ? m_base->noteContinuationRuleFull() : true; }

private:
    const FieldSource *m_base;
    int m_pages, m_sectionPages;
};

// The most cells of the tables of headers and footers that are kept laid out, and the most layouts (a story that differs on each page is laid out for each: only the pages being
// drawn need theirs).
constexpr qint64 kMostHeaderTableCells = 2000;
constexpr size_t kMostHeaderTableLayouts = 64;
// The most fields of a page's header and footer that show a paragraph style's text that are given the page's (the rest show what the file had).
constexpr int kMostStyleRefs = 64;
// (The same for the tables of text boxes, which a document has 2000 cells of in all: all of them, and a header's own, are held.)
constexpr qint64 kMostBoxTableCells = 4000;
constexpr size_t kMostBoxTableLayouts = 256;

} // namespace

Paginator::StoryFacts Paginator::storyFacts(const QTextDocument *story)
{
    const auto key = std::make_pair(story, story->revision());
    if (const auto found = m_storyFacts.find(key); found != m_storyFacts.end()) return found->second;
    StoryFacts facts;
    if (!m_doc->tables.isEmpty())
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
            facts.tables |= b.blockFormat().intProperty(fp::Cell) != 0;
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QString code = it.fragment().charFormat().stringProperty(tp::Field);
                facts.page |= code == QLatin1String("page") || code.startsWith(QLatin1String("page:"));
                facts.pages |= code == QLatin1String("pages");
                facts.sectionPages |= code == QLatin1String("sectionpages");
            }
        }
    if (m_storyFacts.size() > 4096) m_storyFacts.clear();
    m_storyFacts.emplace(key, facts);
    return facts;
}

std::shared_ptr<const Paginator::HeaderTables> Paginator::headerTablesOf(const QTextDocument *story, double width, int number, double rightRoom, bool withSpaceAfter, int pages, int sectionPages, bool ofABox)
{
    auto &cache = ofABox ? m_boxTables : m_headerTables;
    auto &order = ofABox ? m_boxTablesOrder : m_headerTablesOrder;
    qint64 &held = ofABox ? m_boxTableCells : m_headerTableCells;
    const qint64 mostCells = ofABox ? kMostBoxTableCells : kMostHeaderTableCells;
    const size_t mostLayouts = ofABox ? kMostBoxTableLayouts : kMostHeaderTableLayouts;
    const StoryFacts facts = storyFacts(story);
    const HeaderTablesKey key{story, int(std::lround(width * 100)), story->revision(), int(std::lround(rightRoom * 100)), withSpaceAfter, facts.page ? number : 0, facts.pages ? pages : 0, facts.sectionPages ? sectionPages : 0};
    if (const auto found = cache.find(key); found != cache.end()) {
        // (The one used last is the last to go.)
        if (const auto at = std::find(order.begin(), order.end(), key); at != order.end()) {
            order.erase(at);
            order.push_back(key);
        }
        return found->second;
    }
    ++m_headerTablesMade;
    auto out = std::make_shared<HeaderTables>();
    out->showsTotal = facts.pages || facts.sectionPages;
    // The story in a document of its own, with the tables the file has (the cells' records are shared) and what its fields show: the table machinery lays out the tables of a
    // story it is given the document of.
    out->fields = std::make_shared<PageFields>(m_doc->fields, pages, sectionPages);
    out->doc = std::make_shared<FlowDocument>();
    out->doc->adoptStory(cloneStory(story));
    out->doc->tables = m_doc->tables;
    out->doc->images = m_doc->images;
    out->doc->env = m_doc->env;
    out->doc->fields = out->fields.get();
    out->doc->fieldPageNumber = number;
    out->doc->fieldPageCount = pages;
    out->flow = std::make_shared<TableFlow>(out->doc.get());
    const QTextDocument *copy = out->doc->story();
    const TableIndex &index = out->flow->index();
    const int end = copy->characterCount();   // (the stretch after the last table ends past the last paragraph's mark: an empty last paragraph is a line of it)
    double y = 0;
    // The stretch of paragraphs [from, to) laid out at the width, one under another.
    auto stretch = [&](int from, int to, bool last) {
        if (to <= from) return;
        FrameSpec fs;
        fs.size = QSizeF(std::max(1.0, width), 100000);
        fs.insets = QMarginsF(0, 0, 0, 0);
        fs.columns = 1;
        fs.hyphenate = false;
        fs.tabsRunOff = true;
        fs.rightRoom = rightRoom;
        fs.ctx.doc = out->fields.get();
        fs.ctx.pageNumber = number;
        fs.ctx.pageCount = pages;
        StoryLayout::Span span;
        span.from = from;
        span.end = to;
        span.keepRules = false;
        StoryLayout layout;
        layout.build(copy, {fs}, out->doc->env, span);
        double height = layout.usedHeight(0);
        if (!last || withSpaceAfter) height += layout.trailingSpace();
        // The paragraphs set out of the text (a frame, as the page number's) take no room where they are; but the stretch is as tall as the lowest of them reaches.
        const QVector<StoryLayout::LineInfo> lines = layout.lineInfo(0);
        {
            bool inFrame = false;
            double top = 0, reach = 0;
            for (const StoryLayout::LineInfo &l : lines) {
                if (!copy->findBlock(l.docStart).blockFormat().boolProperty(tp::OutOfFlow)) {
                    inFrame = false;
                    continue;
                }
                if (!inFrame) {
                    inFrame = true;
                    top = l.rect.top();
                    reach = 0;
                }
                reach += l.rect.height();
                height = std::max(height, top + reach);
            }
        }
        for (StoryLayout::LineInfo l : lines) {
            l.rect.translate(0, y);
            out->lines << l;
        }
        out->parts.push_back(HeaderPart{y, height, from, to, nullptr});
        y += height;
    };
    int at = 0;
    const auto &spans = index.spans();
    for (size_t i = 0; i < spans.size(); ++i) {
        stretch(at, spans[i].from, false);
        if (const std::shared_ptr<TableLayout> table = out->flow->layout(int(i)); table && table->rowCount() > 0) {
            if (const std::shared_ptr<TableFragment> fragment = out->flow->fragment(table, 0, table->rowCount(), 1e9)) {
                out->parts.push_back(HeaderPart{y, fragment->height, spans[i].from, spans[i].to, fragment});
                out->cells += table->cellCount();
                // The lines of its cells, for the objects they anchor (from the table's place in the story's width).
                const QPointF at(table->leftEdgeIn(width), y);
                fragment->forLines([&](const StoryLayout::LineBrief &ln, const QRectF &rect) {
                    StoryLayout::LineInfo l;
                    l.rect = rect.translated(at);
                    l.below = ln.below;
                    l.docStart = ln.block;
                    l.docPos = ln.pos;
                    l.docEnd = ln.end;
                    l.above = ln.above;
                    out->lines << l;
                });
                y += fragment->height;
            }
        }
        at = spans[i].to;
    }
    stretch(at, end, true);
    out->height = y;
    // Kept, the one used longest ago given up when the layouts or their cells are many.
    cache.emplace(key, out);
    order.push_back(key);
    held += out->cells;
    while (order.size() > 1 && (held > mostCells || order.size() > mostLayouts)) {
        if (const auto old = cache.find(order.front()); old != cache.end()) {
            held -= old->second->cells;
            cache.erase(old);
        }
        order.pop_front();
    }
    return out;
}

double Paginator::headerObjectsBottom(const QTextDocument *story, const Section &sec, int number)
{
    if (m_doc->objects.isEmpty()) return 0;
    const QRectF content = sec.content();
    // (As the story's height is: once, where the story and the page's places are what they were.)
    const QString places = QStringLiteral("%1 %2 %3 %4 %5 %6").arg(content.left()).arg(content.width()).arg(sec.headerDistance).arg(sec.pageSize().width()).arg(sec.pageSize().height()).arg(sec.margins.top());
    const auto cacheKey = std::make_tuple(story, story->revision(), places);
    if (const auto found = m_headerBottoms.find(cacheKey); found != m_headerBottoms.end()) return found->second;
    ++m_headerReachesMade;
    storyHeight(story, content.width(), number, false, sec.margins.right());   // (laying the story out is what has its lines to hand)
    const auto lines = m_storyLines.find(storyKey(story, content.width(), sec.margins.right()));
    if (lines == m_storyLines.end()) return 0;
    QVector<AnchorLine> held;
    for (const StoryLayout::LineInfo &l : lines->second) held << AnchorLine{l.docStart, l.docPos, l.docEnd, l.rect.translated(content.left(), sec.headerDistance), content.left(), 0.0, false, l.docEnd, l.above};
    double bottom = 0;
    int seen = 0;
    for (const Anchor &a : anchorsIn(story, 0, story->characterCount(), held))
        for (int id = a.object; id > 0 && id <= m_doc->objects.size() && seen < kMostObjects; id = objectAt(a, id).next, ++seen) {
            const FloatingObject &o = objectAt(a, id);
            using W = FloatingObject::Wrap;
            if (!o.item || o.behind || (o.wrap != W::Square && o.wrap != W::Tight && o.wrap != W::TopBottom)) continue;
            const QRectF r = placeOf(o, a, sec, number);
            if (r.right() <= content.left() || r.left() >= content.right()) continue;   // (beside the text area: the text is not under it)
            bottom = std::max(bottom, r.bottom() + o.gap.bottom());
        }
    if (m_headerBottoms.size() > 4096) m_headerBottoms.clear();
    m_headerBottoms.emplace(cacheKey, bottom);
    return bottom;
}

Paginator::Furniture Paginator::furnitureOf(int index, const PageStart &st, int number)
{
    Section mirrored;
    const Section &sec = sectionOf(st, number, &mirrored);
    if (st.blank) {   // (a blank page that a section break leaves has no header or footer)
        Furniture f;
        f.body = sec.content();
        return f;
    }
    return furnitureFor(sec, index <= 0 || st.firstOfSection, number);
}

Paginator::Furniture Paginator::furnitureFor(const Section &sec, bool first, int number)
{
    Furniture f;
    f.body = sec.content();
    f.header = sec.headerFor(first, number);
    f.footer = sec.footerFor(first, number);
    if (!f.header && !f.footer) return f;
    const double width = sec.content().width();
    double top = sec.margins.top(), bottom = sec.margins.bottom();
    if (f.header) {
        f.headerHeight = storyHeight(f.header, width, number, true, sec.margins.right());
        top = std::max(top, sec.headerDistance + f.headerHeight);
        top = std::max(top, headerObjectsBottom(f.header, sec, number));
    }
    if (f.footer) {
        f.footerHeight = storyHeight(f.footer, width, number, false, sec.margins.right());
        bottom = std::max(bottom, sec.footerDistance + f.footerHeight);
    }
    const double pageHeight = sec.pageSize().height();
    if (pageHeight - top - bottom < kLeastBody) {
        // (More room than the page has: the text keeps what it can of its own margins.)
        top = std::min(top, std::max(sec.margins.top(), (pageHeight - kLeastBody) / 2));
        bottom = std::min(bottom, std::max(sec.margins.bottom(), pageHeight - top - kLeastBody));
    }
    f.body.setTop(top);
    f.body.setBottom(std::max(top + kLeastBody, pageHeight - bottom));   // (the least a text area is, as Section::content() has it)
    return f;
}

void Paginator::forgetStory(const QTextDocument *story)
{
    auto drop = [&](auto &cache) {
        for (auto it = cache.begin(); it != cache.end();) {
            if (std::get<0>(it->first) == story) it = cache.erase(it);
            else ++it;
        }
    };
    drop(m_storyHeights);
    drop(m_storyLines);
    drop(m_storyFrameAnchors);
    drop(m_headerBottoms);
    for (auto it = m_storyFacts.begin(); it != m_storyFacts.end();) {
        if (it->first.first == story) it = m_storyFacts.erase(it);
        else ++it;
    }
    auto dropTables = [&](auto &cache, auto &order, qint64 &held) {
        for (auto it = cache.begin(); it != cache.end();) {
            if (std::get<0>(it->first) == story) {
                held -= it->second->cells;
                it = cache.erase(it);
            } else {
                ++it;
            }
        }
        order.erase(std::remove_if(order.begin(), order.end(), [&](const HeaderTablesKey &k) { return std::get<0>(k) == story; }), order.end());
    };
    dropTables(m_headerTables, m_headerTablesOrder, m_headerTableCells);
    dropTables(m_boxTables, m_boxTablesOrder, m_boxTableCells);
}

std::vector<double> Paginator::furnitureExtents(const QTextDocument *story, int *firstSection)
{
    // The text area each section that uses the story has, for a first page, an even page, and an odd one.
    std::vector<double> now;
    *firstSection = -1;
    for (int i = 0; i < m_doc->sections.size(); ++i) {
        const Section &sec = m_doc->sections[i];
        bool uses = false;
        for (int slot = 0; slot < 3; ++slot) uses = uses || sec.header.slot(slot).get() == story || sec.footer.slot(slot).get() == story;
        if (!uses) continue;
        if (*firstSection < 0) *firstSection = i;
        for (const auto &page : {std::make_pair(true, 1), std::make_pair(false, 2), std::make_pair(false, 3)}) {
            const Furniture f = furnitureFor(sec, page.first, page.second);
            now.push_back(f.body.top());
            now.push_back(f.body.bottom());
        }
    }
    return now;
}

void Paginator::watchFurniture(const QTextDocument *story)
{
    int first = -1;
    m_furnitureBaseline[story] = furnitureExtents(story, &first);
}

void Paginator::releaseStory(const QTextDocument *story)
{
    forgetStory(story);
    m_furnitureBaseline.erase(story);
    if (m_editedStory == story) m_editedStory = nullptr;
}

void Paginator::furnitureChanged(const QTextDocument *story)
{
    forgetStory(story);
    int first = -1;
    const std::vector<double> now = furnitureExtents(story, &first);
    auto &was = m_furnitureBaseline[story];
    const bool same = !was.empty() && was == now;
    was = now;
    if (!same && first >= 0) invalidateFrom(first);
}

void Paginator::addPageBorders(Document *d, const Section &sec, bool firstOfSection, const Furniture &f)
{
    const PageBorders &b = sec.pageBorders;
    if (!b.any() || (b.show == PageBorders::Show::FirstPage && !firstOfSection) || (b.show == PageBorders::Show::NotFirstPage && firstOfSection)) return;
    const double width = sec.pageSize().width(), height = sec.pageSize().height();
    // The edges the borders are measured from: the page's, or the text area's with the header and the footer inside it.
    double top = 0, left = 0, bottom = height, right = width;
    if (!b.fromPage) {
        top = f.header ? std::min(sec.margins.top(), sec.headerDistance) : sec.margins.top();
        bottom = height - (f.footer ? std::min(sec.margins.bottom(), sec.footerDistance) : sec.margins.bottom());
        left = sec.margins.left();
        right = width - sec.margins.right();
    }
    // Where each side's line is centered: its outer edge is `space` out from the edge it is measured from (in from the page's), the line's own width inside that.
    // (A double border is two lines and the gap of a line's width between them.)
    auto total = [](const PageBorders::Side &s) { return s.line == PageBorders::Side::Line::Double ? 3 * s.width : s.width; };
    auto at = [&](const PageBorders::Side &s, double edge, int outward) {
        const double c = edge + outward * (s.space + total(s) / 2);
        return c;
    };
    double up = at(b.top, top, b.fromPage ? 1 : -1), down = at(b.bottom, bottom, b.fromPage ? -1 : 1);
    double l = at(b.left, left, b.fromPage ? 1 : -1), r = at(b.right, right, b.fromPage ? -1 : 1);
    // A shadow is a bar along the outer edge of the sides it is on: at the bottom and the right when it reaches down and across (the usual), at the top and the left when it reaches up and back.
    // The bar is as wide as the reach, or the line if that is wider. The paper's edge may cut a bar, but a bar that shows is kept: a line that is nearer the edge than the least a bar shows
    // (a border measured from the page's edge, at a distance of nothing or next to it) is moved in by what is missing, so that the shadow is not lost off the page.
    constexpr double kLeastShadowShown = 1.5;
    auto barOf = [&](const PageBorders::Side &s, double reach) { return std::max(std::abs(reach), total(s)); };
    auto holdsShadow = [&](const PageBorders::Side &s, double reach) { return s.present && s.shadow && s.width > 0 && reach != 0; };
    const bool shadowDown = holdsShadow(b.bottom, b.shadowY) && b.shadowY > 0, shadowUp = holdsShadow(b.top, b.shadowY) && b.shadowY < 0;
    const bool shadowRight = holdsShadow(b.right, b.shadowX) && b.shadowX > 0, shadowLeft = holdsShadow(b.left, b.shadowX) && b.shadowX < 0;
    auto inward = [&](bool on, const PageBorders::Side &s, double reach, double *pos, double edgeDistance, int direction) {
        if (!on) return;
        const double room = edgeDistance - total(s) / 2;   // from the line's center to the paper's edge, less half the line: what is left outside the line
        const double need = std::min(barOf(s, reach), kLeastShadowShown);
        if (room < need) *pos += direction * (need - room);
    };
    inward(shadowDown, b.bottom, b.shadowY, &down, height - down, -1);
    inward(shadowUp, b.top, b.shadowY, &up, up, 1);
    inward(shadowRight, b.right, b.shadowX, &r, width - r, -1);
    inward(shadowLeft, b.left, b.shadowX, &l, l, 1);
    auto stroked = [&](const PageBorders::Side &s, QPointF p1, QPointF p2, const QString &name, const QColor &color, double thickness) {
        auto item = std::make_shared<LineItem>();
        item->id = QStringLiteral("flow-page-border-%1-%2").arg(d->pages[0]->id, name);
        item->p1 = p1;
        item->p2 = p2;
        item->stroke = Stroke::line(ColorRef::fromString(color.name()), thickness);
        if (s.line == PageBorders::Side::Line::Double) item->stroke.compound = Stroke::Double;
        else if (s.line == PageBorders::Side::Line::Dotted) item->stroke.dash = Stroke::RoundDot;
        else if (s.line == PageBorders::Side::Line::Dashed) item->stroke.dash = Stroke::DashLine;
        item->wrap.mode = Wrap::None;
        item->syncRect();
        d->pages[0]->items.push_back(item);
    };
    // (The horizontal lines reach out to the vertical ones' outer edges, so the corners meet.)
    const double reachL = l - (b.left.present ? total(b.left) / 2 : 0), reachR = r + (b.right.present ? total(b.right) / 2 : 0);
    // (The shadow is under the lines. It reaches a bar's width past the corner, and is cut where the paper ends.)
    auto shadow = [&](const PageBorders::Side &s, double reach, const char *name, int outwardX, int outwardY) {
        const double bar = barOf(s, reach), half = total(s) / 2;
        const double room = outwardY > 0 ? height - (down + half) : outwardY < 0 ? up - half : outwardX > 0 ? width - (r + half) : l - half;
        const double thickness = std::min(bar, std::max(room, 0.0));
        if (thickness <= 0) return;
        PageBorders::Side plain = s;
        plain.line = PageBorders::Side::Line::Single;
        const double shift = reach > 0 ? bar : -bar;   // (the bar starts a bar's width along from the corner)
        if (outwardY != 0) {
            const double c = (outwardY > 0 ? down + half : up - half) + outwardY * thickness / 2;
            stroked(plain, QPointF(reachL + shift, c), QPointF(reachR + shift, c), QLatin1String(name), b.shadowColor, thickness);
        } else {
            const double c = (outwardX > 0 ? r + half : l - half) + outwardX * thickness / 2;
            stroked(plain, QPointF(c, up + shift), QPointF(c, down + shift), QLatin1String(name), b.shadowColor, thickness);
        }
    };
    if (shadowDown) shadow(b.bottom, b.shadowY, "bottom-shadow", 0, 1);
    if (shadowUp) shadow(b.top, b.shadowY, "top-shadow", 0, -1);
    if (shadowRight) shadow(b.right, b.shadowX, "right-shadow", 1, 0);
    if (shadowLeft) shadow(b.left, b.shadowX, "left-shadow", -1, 0);
    // A side's line: one stroke, or for the 3-D kinds two, each half as wide, the outer one light on the top and left sides and dark on the bottom and right ones, the inner one the other way
    // (a sunken border has them the other way round).
    auto line = [&](const PageBorders::Side &s, QPointF p1, QPointF p2, const char *name, int outwardX, int outwardY) {
        if (!s.present || s.width <= 0) return;
        const QString id = QLatin1String(name);
        if (s.line != PageBorders::Side::Line::Raised && s.line != PageBorders::Side::Line::Sunken) {
            stroked(s, p1, p2, id, s.color, total(s));
            return;
        }
        const double half = total(s) / 2;
        const QColor light = QColor::fromRgbF(s.color.redF() + (1 - s.color.redF()) * 0.6, s.color.greenF() + (1 - s.color.greenF()) * 0.6, s.color.blueF() + (1 - s.color.blueF()) * 0.6),
                     dark = QColor::fromRgbF(s.color.redF() * 0.5, s.color.greenF() * 0.5, s.color.blueF() * 0.5);
        const bool lit = outwardX < 0 || outwardY < 0;   // the top and left sides
        const bool raised = s.line == PageBorders::Side::Line::Raised;
        const QPointF out(outwardX * half / 2, outwardY * half / 2);
        stroked(s, p1 + out, p2 + out, id + QStringLiteral("-outer"), lit == raised ? light : dark, half);
        stroked(s, p1 - out, p2 - out, id + QStringLiteral("-inner"), lit == raised ? dark : light, half);
    };
    line(b.top, QPointF(reachL, up), QPointF(reachR, up), "top", 0, -1);
    line(b.bottom, QPointF(reachL, down), QPointF(reachR, down), "bottom", 0, 1);
    line(b.left, QPointF(l, up), QPointF(l, down), "left", -1, 0);
    line(b.right, QPointF(r, up), QPointF(r, down), "right", 1, 0);
}

bool Paginator::substituteStyleRefs(QTextDocument *story, int from, int to) const
{
    if (!m_doc->styleRefs || from < 0) return false;
    int made = 0;
    bool changed = false;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        // (Found first and replaced last to first, as the places move.)
        struct Place { int at, length; QString code; QTextCharFormat format; };
        QVector<Place> places;
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QString code = it.fragment().charFormat().stringProperty(tp::Field);
            if (code.startsWith(QLatin1String("styleref:"))) places.push_back({it.fragment().position(), it.fragment().length(), code, it.fragment().charFormat()});
        }
        for (int i = int(places.size()) - 1; i >= 0 && made < kMostStyleRefs; --i, ++made) {
            const Place &p = places[i];
            const QString rest = p.code.mid(9);
            const QString switches = rest.section(QChar(0x1f), 0, 0), name = rest.section(QChar(0x1f), 1, 1);
            const QString text = m_doc->styleRefs->styleRefText(name, switches, from, to);
            if (text.isEmpty()) continue;   // (it shows what the file had)
            QTextCursor c(story);
            c.setPosition(p.at);
            c.setPosition(p.at + p.length, QTextCursor::KeepAnchor);
            QTextCharFormat plain = p.format;
            plain.clearProperty(tp::Field);
            c.insertText(text, plain);
            changed = true;
        }
    }
    return changed;
}

void Paginator::addFurniture(Document *d, const Furniture &f, const Section &sec, int section, int number, MaterializedPage *page, int from, int to)
{
    // A page number that carries a chapter's: the number of the last paragraph of the chapters' style on the page (else the nearest before it, or the first after), and the separator.
    d->flowPagePrefix.clear();
    if (sec.chapterStyle > 0 && m_doc->styleRefs && from >= 0) {
        const QString chapter = m_doc->styleRefs->styleRefText(QStringLiteral("Heading %1").arg(sec.chapterStyle), QStringLiteral("nl"), from, to);
        if (!chapter.isEmpty()) d->flowPagePrefix = chapter + (sec.chapterSeparator.isEmpty() ? QStringLiteral("-") : sec.chapterSeparator);
    }
    // The counts the page's NUMPAGES and SECTIONPAGES fields show.
    d->flowPageTotal = std::max(1, int(m_starts.size()));
    int inSection = 0;
    for (const PageStart &s : m_starts) inSection += s.section == section;
    d->flowSectionPageTotal = std::max(1, inSection);
    const QRectF content = sec.content();
    QVector<Anchor> anchors;
    auto place = [&](const QTextDocument *story, double top, double height, const char *name) {
        if (!story) return;
        // The objects the story's paragraphs anchor are where its lines put them (held: the lines, from the story's top and left, put at the place the story is drawn).
        auto anchorObjects = [&](const QVector<StoryLayout::LineInfo> &lines) {
            QVector<AnchorLine> held;
            for (const StoryLayout::LineInfo &l : lines) held << AnchorLine{l.docStart, l.docPos, l.docEnd, l.rect.translated(content.left(), top), content.left(), 0.0, false, l.docEnd, l.above};
            anchors << anchorsIn(story, 0, story->characterCount(), held);
        };
        // A story with tables is drawn in its stretches of text and its tables, each at the place the layout gave it.
        if (page && storyHasTables(story)) {
            const auto laid = headerTablesOf(story, content.width(), number, sec.margins.right(), std::string(name) == "header", d->flowPageTotal, d->flowSectionPageTotal);
            page->showsTotal = page->showsTotal || laid->showsTotal;
            int stretches = 0;
            for (const HeaderPart &part : laid->parts) {
                if (part.table) {
                    auto fragment = std::make_shared<TableFragment>(*part.table);
                    fragment->origin = QPointF(content.left() + fragment->layout->leftEdgeIn(content.width()), top + part.y);
                    page->furnitureTables.push_back(fragment);
                    page->furnitureTableSources.push_back(story);
                    continue;
                }
                // (The text of the stretch, as it is in the story: its paragraphs without the separator that ends the last.)
                auto text = std::make_unique<QTextDocument>();
                text->setDocumentMargin(story->documentMargin());
                text->setDefaultFont(story->defaultFont());
                text->setDefaultTextOption(story->defaultTextOption());
                {
                    QTextCursor src(const_cast<QTextDocument *>(story));
                    src.setPosition(part.from);
                    src.setPosition(std::max(part.from, part.to - 1), QTextCursor::KeepAnchor);
                    QTextCursor(text.get()).insertFragment(QTextDocumentFragment(src));
                }
                if (story != m_editedStory) substituteStyleRefs(text.get(), from, to);
                QTextCursor(text->begin()).setBlockFormat(story->findBlock(part.from).blockFormat());
                auto s = std::make_shared<Story>();
                s->id = QStringLiteral("flow-%1-%2-%3").arg(QLatin1String(name)).arg(d->pages[0]->id).arg(stretches);
                s->doc = std::move(text);
                resolveImages(s->doc.get(), d);
                d->stories.insert(s->id, s);
                auto t = std::make_shared<TextItem>();
                t->id = QStringLiteral("flow-%1-box-%2-%3").arg(QLatin1String(name)).arg(d->pages[0]->id).arg(stretches++);
                t->rect = QRectF(content.left(), top + part.y, content.width(), part.height + 0.005);
                t->insets = QMarginsF(0, 0, 0, 0);
                t->columns = 1;
                t->hyphenate = false;
                t->rightRoom = sec.margins.right();
                t->storyId = s->id;
                t->wrap.mode = Wrap::None;
                d->pages[0]->items.push_back(t);
                page->furniture.push_back({t->id, std::string(name) == "footer", story, part.from});
            }
            if (!m_doc->images.isEmpty()) resolveCellImages(page, d);
            if (!m_doc->objects.isEmpty()) anchorObjects(laid->lines);
            anchors << storyFrameAnchors(story, content.left(), content.width(), top);
            return;
        }
        auto s = std::make_shared<Story>();
        s->id = QStringLiteral("flow-%1-%2").arg(QLatin1String(name)).arg(d->pages[0]->id);
        s->doc = cloneStory(story);
        // A title that the page puts in a field may be longer than the one the file had, and take more lines than the room kept: the box is as tall as the text then (over the
        // text's top, or up from the footer's foot), not a clip of it; the page's lines do not wait for it.
        double shown = height;
        if (story != m_editedStory && substituteStyleRefs(s->doc.get(), from, to)) {
            FrameSpec fs;
            fs.size = QSizeF(std::max(1.0, content.width()), 100000);
            fs.insets = QMarginsF(0, 0, 0, 0);
            fs.columns = 1;
            fs.hyphenate = false;
            fs.tabsRunOff = true;
            fs.rightRoom = sec.margins.right();
            fs.ctx.doc = m_doc->fields;
            fs.ctx.pageNumber = number;
            fs.ctx.pageCount = std::max(number, int(m_starts.size()));
            StoryLayout measure;
            measure.build(s->doc.get(), {fs}, m_doc->env);
            shown = std::max(height, measure.usedHeight(0) + (std::string(name) == "header" ? measure.trailingSpace() : 0.0));
        }
        if (std::string(name) == "footer") top -= shown - height;
        height = shown;
        resolveImages(s->doc.get(), d);
        if (!m_doc->objects.isEmpty()) {
            // The objects set in the header or footer are where its lines put them.
            storyHeight(story, content.width(), number, false, sec.margins.right());
            const auto lines = m_storyLines.find(storyKey(story, content.width(), sec.margins.right()));
            if (lines != m_storyLines.end()) anchorObjects(lines->second);
        }
        // The frames of the story (a letterhead's logo or a page number set at a place on the page) are text boxes where they say.
        anchors << storyFrameAnchors(story, content.left(), content.width(), top);
        d->stories.insert(s->id, s);
        auto t = std::make_shared<TextItem>();
        t->id = QStringLiteral("flow-%1-box-%2").arg(QLatin1String(name)).arg(d->pages[0]->id);
        t->rect = QRectF(content.left(), top, content.width(), height + 0.005);
        t->insets = QMarginsF(0, 0, 0, 0);
        t->columns = 1;
        t->hyphenate = false;
        t->rightRoom = sec.margins.right();   // (the room the header's lines were measured with)
        t->storyId = s->id;
        t->wrap.mode = Wrap::None;
        d->pages[0]->items.push_back(t);
        if (page) page->furniture.push_back({t->id, std::string(name) == "footer", story, 0});
    };
    place(f.header, sec.headerDistance, f.headerHeight, "header");
    place(f.footer, sec.pageSize().height() - sec.footerDistance - f.footerHeight, f.footerHeight, "footer");
    if (!anchors.isEmpty()) addObjects(d, anchors, sec, number, {}, {}, nullptr, 0, page);   // (the page is given for the tables of the text boxes: their rows are drawn with the furniture's)
}

void Paginator::addNotes(Document *d, const QVector<StoryLayout::NotePlace> &places, const QVector<StoryLayout::Rule> &rules, int firstFrame, const QStringList &ids,
                         const QVector<QRectF> &cols, const QRectF &body, bool notesGoOn, MaterializedPage *page)
{
    if (!m_doc->fields) return;
    auto at = [&](int frame) { return frame - firstFrame; };
    int made = 0;
    for (const StoryLayout::NotePlace &pl : places) {
        const int column = at(pl.frame);
        if (column < 0 || column >= cols.size() || !ids.contains(pl.storyId) || made >= 2000) continue;
        const QTextDocument *source = m_doc->fields->storyDoc(pl.storyId);
        if (!source) continue;
        // The note's text from where this part of it starts, with its number where the text begins.
        // (Of a note of many thousand characters, the part that its box can show, and a good deal more; a page would otherwise copy all of it.)
        const int total = source->characterCount() - 1;
        const int wanted = std::clamp(int(pl.rect.height() * pl.rect.width() / 8) + 2000, 4000, 4000000);
        const bool whole = pl.from <= 0 && total <= wanted;
        std::unique_ptr<QTextDocument> text;
        if (whole) {
            text = cloneStory(source);
        } else {
            const int from = std::clamp(pl.from, 0, std::max(0, total));
            text = std::make_unique<QTextDocument>();
            text->setDocumentMargin(source->documentMargin());
            text->setDefaultFont(source->defaultFont());
            text->setDefaultTextOption(source->defaultTextOption());
            {
                QTextCursor src(const_cast<QTextDocument *>(source));
                src.setPosition(from);
                src.setPosition(std::min(total, from + wanted), QTextCursor::KeepAnchor);
                QTextCursor(text.get()).insertFragment(QTextDocumentFragment(src));
            }
            QTextBlockFormat bf = source->findBlock(from).blockFormat();
            if (from > source->findBlock(from).position() || pl.from > 0) bf.setTextIndent(0);
            QTextCursor(text->begin()).setBlockFormat(bf);
        }
        QVector<std::pair<int, int>> marks;
        for (QTextBlock b = text->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().stringProperty(tp::Field) == QLatin1String("notemark")) marks.push_back({it.fragment().position(), it.fragment().length()});
        for (const auto &m : marks) {
            QTextCursor c(text.get());
            c.setPosition(m.first);
            c.setPosition(m.first + m.second, QTextCursor::KeepAnchor);
            QTextCharFormat cf;
            cf.setProperty(tp::Field, QLatin1String("raw:") + (pl.number > 0 ? (m_doc->fields ? m_doc->fields->noteMarkText(false, pl.number) : QString::number(pl.number)) : QString()));
            c.mergeCharFormat(cf);
        }
        auto s = std::make_shared<Story>();
        s->id = QStringLiteral("flow-note-%1-%2").arg(d->pages[0]->id).arg(made);
        s->doc = std::move(text);
        resolveImages(s->doc.get(), d);
        d->stories.insert(s->id, s);
        const QRectF col = cols[column];
        auto t = std::make_shared<TextItem>();
        t->id = QStringLiteral("flow-note-box-%1-%2").arg(d->pages[0]->id).arg(made);
        t->rect = QRectF(col.left() + pl.rect.left(), body.top() + col.top() + pl.rect.top(), pl.rect.width(), pl.rect.height() + 0.005);
        t->insets = QMarginsF(0, 0, 0, 0);
        t->columns = 1;
        t->hyphenate = m_doc->hyphenate;
        t->hyphenZone = m_doc->hyphenZone;
        t->storyId = s->id;
        t->wrap.mode = Wrap::None;
        d->pages[0]->items.push_back(t);
        if (page) page->noteBoxes.push_back({t->id, false, source, std::clamp(pl.from, 0, std::max(0, total)), pl.number});
        ++made;
    }
    // Over the part of a note that goes on from the page before: the file's own separator for it, in the room the layout left for it above the part; under the last note of a
    // page whose notes go on: the file's continuation notice.
    {
        auto setStory = [&](const QTextDocument *source, const QRectF &rect, const char *name) {
            if (!source || rect.height() <= 0 || rect.width() <= 0 || made >= 2000) return;
            auto s = std::make_shared<Story>();
            s->id = QStringLiteral("flow-note-%1-%2-%3").arg(QLatin1String(name)).arg(d->pages[0]->id).arg(made);
            s->doc = cloneStory(source);
            resolveImages(s->doc.get(), d);
            d->stories.insert(s->id, s);
            auto t = std::make_shared<TextItem>();
            t->id = QStringLiteral("flow-note-%1-box-%2-%3").arg(QLatin1String(name)).arg(d->pages[0]->id).arg(made);
            t->rect = rect;
            t->insets = QMarginsF(0, 0, 0, 0);
            t->columns = 1;
            t->hyphenate = false;
            t->storyId = s->id;
            t->wrap.mode = Wrap::None;
            d->pages[0]->items.push_back(t);
            ++made;
        };
        // (The room the layout kept for each is a quarter of the page's text area at most: what is set is as tall, and the text that does not fit it is not shown.)
        const double limit = body.height() / 4;
        const double above = std::min(m_doc->fields->noteContinuationHeight(), limit), below = std::min(m_doc->fields->noteNoticeHeight(), limit);
        QVector<int> doneColumns;
        const StoryLayout::NotePlace *last = nullptr;
        for (const StoryLayout::NotePlace &pl : places) {
            const int column = at(pl.frame);
            if (column < 0 || column >= cols.size() || !ids.contains(pl.storyId)) continue;
            if (!last || column > at(last->frame) || (column == at(last->frame) && pl.rect.bottom() > last->rect.bottom())) last = &pl;
            if ((pl.refPos < 0 || pl.from > 0) && !doneColumns.contains(column)) {
                doneColumns << column;
                const QRectF col = cols[column];
                setStory(m_doc->fields->noteContinuationStory(), QRectF(col.left(), body.top() + col.top() + pl.rect.top() - above, col.width(), above), "continued");
            }
        }
        if (notesGoOn && last) {
            const QRectF col = cols[at(last->frame)];
            setStory(m_doc->fields->noteNoticeStory(), QRectF(col.left(), body.top() + col.top() + last->rect.bottom(), col.width(), below), "notice");
        }
    }
    // The rule above the notes of each column.
    int ruled = 0;
    for (const StoryLayout::Rule &r : rules) {
        const int column = at(r.frame);
        if (column < 0 || column >= cols.size() || made == 0 || ruled >= cols.size()) continue;
        const QRectF col = cols[column];
        auto line = std::make_shared<LineItem>();
        line->id = QStringLiteral("flow-note-rule-%1-%2").arg(d->pages[0]->id).arg(ruled++);
        line->p1 = QPointF(col.left() + r.line.x1(), body.top() + col.top() + r.line.y1());
        line->p2 = QPointF(col.left() + r.line.x2(), body.top() + col.top() + r.line.y2());
        line->stroke.width = 0.5;
        line->stroke.color = ColorRef::fromString(QStringLiteral("#000000"));
        line->wrap.mode = Wrap::None;
        line->syncRect();
        d->pages[0]->items.push_back(line);
    }
}

} // namespace jp::flow
