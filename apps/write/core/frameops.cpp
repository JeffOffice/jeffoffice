#include "core/frameops.h"

#include "core/editops.h"
#include "core/items.h"
#include "core/writeprops.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QSet>
#include <QTextDocument>
#include <algorithm>
#include <cmath>

using namespace jp::office::wml;

namespace jp::write {

namespace {

std::atomic<qint64> s_runs{0};

// The properties of a frame that a style of the chain says, over those of the styles it is based on.
StyleFrame styleFrameOf(const StyleSheet &sheet, const QString &styleId)
{
    QVector<const Style *> chain;
    for (QString at = styleId; !at.isEmpty() && chain.size() < 32;) {
        const Style *st = sheet.find(at);
        if (!st || chain.contains(st)) break;
        chain.push_back(st);
        at = st->basedOn;
    }
    StyleFrame out;
    for (int i = int(chain.size()) - 1; i >= 0; --i) {
        const FrameProps here = ownFrameOf(chain[i]->pPr.extra);
        if (here.raw.isEmpty()) continue;
        out.props = out.present ? here.over(out.props) : here;
        out.present = true;
    }
    return out;
}

bool framable(const QTextBlock &b)
{
    const QTextBlockFormat bf = b.blockFormat();
    return !bf.hasProperty(prop::RawBlock) && bf.intProperty(flow::fp::Cell) == 0 && !bf.hasProperty(prop::EndnoteBlock);
}

bool sameObject(const flow::FloatingObject &a, const flow::FloatingObject &b)
{
    return a.frameWidth == b.frameWidth && a.frameHeight == b.frameHeight && a.frameExactHeight == b.frameExactHeight && a.frameShrinks == b.frameShrinks && a.hRel == b.hRel && a.vRel == b.vRel
           && a.dx == b.dx && a.dy == b.dy && a.hAlign == b.hAlign && a.vAlign == b.vAlign && a.gap == b.gap && a.wrap == b.wrap;
}

QString styleOfBlock(const WriteDoc &doc, const QTextBlockFormat &bf)
{
    return bf.stringProperty(tp::StyleName).isEmpty() ? doc.defaultParagraphStyle() : bf.stringProperty(tp::StyleName);
}

int frameIndex(const QVector<RawChild> &extra)
{
    for (int i = 0; i < extra.size(); ++i)
        if (extra[i].xml.contains("framePr") && FrameProps::isFrameElement(extra[i].xml)) return i;
    return -1;
}

bool changeFrames(WriteDoc &doc, QTextCursor &c, const std::function<void(QTextBlockFormat &)> &change)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return false;
    const QVector<QTextBlock> blocks = selectedBlocks(c);
    if (blocks.isEmpty()) return false;
    QVector<QTextBlockFormat> was;
    for (const QTextBlock &b : blocks) was.push_back(b.blockFormat());
    c.beginEditBlock();
    changeBlockFormat(doc, c, [&](QTextBlockFormat &bf) {
        if (bf.hasProperty(prop::RawBlock) || bf.intProperty(flow::fp::Cell) != 0) return;
        change(bf);
    });
    bool changed = false;
    for (int i = 0; i < blocks.size(); ++i)
        if (blocks[i].blockFormat() != was[i]) changed = true;
    if (changed) refreshFrameKeys(doc, blocks.first(), blocks.last());
    c.endEditBlock();
    return changed;
}

} // namespace

// The frame keys of the paragraphs from `first` to `last` (and of those framed paragraphs that go on from them), made again from the settings the paragraphs have now: next paragraphs with the
// same settings are one frame (the key of the first is kept where its object is as the settings ask, else a new object is made), and a paragraph that is in none has none.
void refreshFrameKeys(WriteDoc &doc, QTextBlock first, QTextBlock last)
{
    auto framed = [](const QTextBlock &b) { return b.isValid() && b.blockFormat().intProperty(flow::fp::Frame) > 0 && b.blockFormat().boolProperty(tp::OutOfLayout); };
    while (framed(first.previous())) first = first.previous();
    while (framed(last.next())) last = last.next();
    flow::FlowDocument &flow = doc.flow();
    StyleFrames styles;
    struct Item { QTextBlock block; QByteArray key; FrameProps props; bool startsNew = false; };
    QVector<Item> items;
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        Item it{b, {}, {}, false};
        // (A frame ends at an element kept as XML between paragraphs, as a file's frames do when it is read.)
        it.startsNew = !items.isEmpty() && (!storedBytes(b.blockFormat(), prop::RawBefore).isEmpty() || !storedBytes(b.previous().blockFormat(), prop::RawAfter).isEmpty());
        if (framable(b)) it.props = frameOfParagraph(doc.styleSheet(), styleOfBlock(doc, b.blockFormat()), unpackRaw(storedBytes(b.blockFormat(), prop::RawPPr)), &it.key, &styles);
        items.push_back(it);
        if (b == last) break;
    }
    QSet<int> used;   // (the keys of the frames of this run: one that was one frame and is two keeps its key in one only, for a key is a frame)
    for (int i = 0; i < items.size();) {
        int e = i;
        while (e + 1 < items.size() && !items[i].key.isEmpty() && items[e + 1].key == items[i].key && !items[e + 1].startsNew) ++e;
        int key = 0;
        if (!items[i].key.isEmpty()) {
            const flow::FloatingObject want = frameObjectOf(items[i].props);
            const int has = items[i].block.blockFormat().intProperty(flow::fp::Frame);
            const bool kept = has > 0 && !used.contains(has) && has <= flow.frames.size() && items[i].block.blockFormat().boolProperty(tp::OutOfLayout) && flow.frames[has - 1] >= 1 && size_t(flow.frames[has - 1]) <= flow.objects.size()
                              && sameObject(flow.objects[size_t(flow.frames[has - 1]) - 1], want);
            if (kept) {
                key = has;
            } else if (int(flow.objects.size()) < kMostFrameObjects) {
                flow.objects.push_back(want);
                const int id = int(flow.objects.size());
                flow.objects[id - 1].frame = int(flow.frames.size()) + 1;
                flow.frames.push_back(id);
                key = int(flow.frames.size());
            }
        }
        if (key > 0) used.insert(key);
        for (int k = i; k <= e; ++k) {
            QTextBlockFormat bf = items[k].block.blockFormat();
            const QTextBlockFormat was = bf;
            if (key > 0) {
                bf.setProperty(flow::fp::Frame, key);
                bf.setProperty(tp::OutOfLayout, true);
            } else {
                bf.clearProperty(flow::fp::Frame);
                bf.clearProperty(tp::OutOfLayout);
            }
            if (bf != was) QTextCursor(items[k].block).setBlockFormat(bf);
        }
        i = e + 1;
    }
}

std::atomic<qint64> &frameExpressionRuns() { return s_runs; }

FrameProps ownFrameOf(const QVector<RawChild> &extra)
{
    for (const RawChild &ch : extra) {
        if (!ch.xml.contains("framePr")) continue;   // (the usual child has none: no need of the expression)
        ++s_runs;
        if (!FrameProps::isFrameElement(ch.xml)) continue;
        return FrameProps::read(ch.xml);
    }
    return FrameProps();
}

FrameProps frameOfParagraph(const StyleSheet &sheet, const QString &styleId, const QVector<RawChild> &direct, QByteArray *key, StyleFrames *styles)
{
    auto found = styles->find(styleId);
    if (found == styles->end()) found = styles->insert(styleId, styleFrameOf(sheet, styleId));
    const FrameProps mine = ownFrameOf(direct);
    if (!found->present && mine.raw.isEmpty()) {
        key->clear();
        return FrameProps();
    }
    FrameProps merged = found->present ? mine.over(found->props) : mine;
    *key = merged.key();
    return merged;
}

flow::FloatingObject frameObjectOf(const FrameProps &f)
{
    using FO = flow::FloatingObject;
    using P = FrameProps;
    auto points = [](const std::optional<double> &v) { return v ? std::clamp(*v / 20.0, -10000.0, 10000.0) : 0.0; };
    FO o;
    o.item = std::make_shared<TextItem>();
    o.frameWidth = std::max(0.0, points(f.w));
    // (A height that is given is at least that, unless the frame says its height is the text's, or exactly that.)
    o.frameHeight = f.hRule == P::Rule::Auto ? 0.0 : std::max(0.0, points(f.h));
    o.frameExactHeight = f.hRule == P::Rule::Exact;
    o.hRel = f.hAnchor == P::Anchor::Margin ? FO::Rel::Margin : f.hAnchor == P::Anchor::Page ? FO::Rel::Page : FO::Rel::Column;
    o.vRel = f.vAnchor == P::Anchor::Margin ? FO::Rel::Margin : f.vAnchor == P::Anchor::Page ? FO::Rel::Page : FO::Rel::Paragraph;
    o.dx = points(f.x);
    o.dy = points(f.y);
    // (Across, inside and outside are the side of the binding and the side away from it, by the page's number; down, inside is the top and outside the foot.)
    o.hAlign = f.xAlign == P::XAlign::Center ? FO::Align::Center : f.xAlign == P::XAlign::Right ? FO::Align::End : f.xAlign == P::XAlign::Left ? FO::Align::Start
               : f.xAlign == P::XAlign::Outside ? FO::Align::Outside : f.xAlign == P::XAlign::Inside ? FO::Align::Inside : FO::Align::None;
    o.vAlign = f.yAlign == P::YAlign::Center ? FO::Align::Center : f.yAlign == P::YAlign::Bottom || f.yAlign == P::YAlign::Outside ? FO::Align::End
               : f.yAlign == P::YAlign::Top || f.yAlign == P::YAlign::Inside ? FO::Align::Start : FO::Align::None;
    const double hSpace = std::max(0.0, points(f.hSpace)), vSpace = std::max(0.0, points(f.vSpace));
    o.gap = QMarginsF(hSpace, vSpace, hSpace, vSpace);
    o.wrap = f.wrap == P::Wrap::None ? FO::Wrap::None : f.wrap == P::Wrap::NotBeside ? FO::Wrap::TopBottom : FO::Wrap::Square;
    // A drop cap is a frame at the start of its paragraph, which the text goes round.
    if (f.isDropCap()) {
        o.hRel = FO::Rel::Column;
        o.vRel = FO::Rel::Paragraph;
        o.dx = o.dy = 0;
        o.hAlign = FO::Align::Start;
        o.vAlign = FO::Align::None;
        o.wrap = FO::Wrap::Square;
        o.frameShrinks = true;
    }
    return o;
}

FrameProps ownFrameOf(const QTextBlock &block)
{
    if (!block.isValid() || !block.blockFormat().hasProperty(prop::RawPPr)) return FrameProps();
    return ownFrameOf(unpackRaw(storedBytes(block.blockFormat(), prop::RawPPr)));
}

FrameProps frameOf(const WriteDoc &doc, const QTextBlock &block)
{
    if (!block.isValid() || !framable(block)) return FrameProps();
    QByteArray key;
    StyleFrames styles;
    const QTextBlockFormat bf = block.blockFormat();
    return frameOfParagraph(doc.styleSheet(), styleOfBlock(doc, bf), unpackRaw(storedBytes(bf, prop::RawPPr)), &key, &styles);
}

bool setFrame(WriteDoc &doc, QTextCursor &c, const FrameProps &frame)
{
    const QByteArray element = frame.xml();
    return changeFrames(doc, c, [&](QTextBlockFormat &bf) {
        QVector<RawChild> extra = bf.hasProperty(prop::RawPPr) ? unpackRaw(storedBytes(bf, prop::RawPPr)) : QVector<RawChild>();
        const int at = frameIndex(extra);
        if (at >= 0) {
            extra[at].xml = element;
        } else {
            RawChild child;
            child.rank = paraChildRank("framePr");
            child.xml = element;
            int where = 0;
            while (where < extra.size() && extra[where].rank <= child.rank) ++where;
            extra.insert(where, child);
        }
        setStored(bf, prop::RawPPr, packRaw(extra));
    });
}

bool removeFrame(WriteDoc &doc, QTextCursor &c)
{
    return changeFrames(doc, c, [](QTextBlockFormat &bf) {
        if (!bf.hasProperty(prop::RawPPr)) return;
        QVector<RawChild> extra = unpackRaw(storedBytes(bf, prop::RawPPr));
        const int at = frameIndex(extra);
        if (at < 0) return;
        extra.removeAt(at);
        if (extra.isEmpty()) bf.clearProperty(prop::RawPPr);
        else setStored(bf, prop::RawPPr, packRaw(extra));
    });
}

} // namespace jp::write
