#include "core/frameops.h"

#include "core/editops.h"
#include "core/items.h"
#include "core/tableops.h"
#include "core/writeprops.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QCoreApplication>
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

bool framable(const QTextBlockFormat &bf)
{
    return !bf.hasProperty(prop::RawBlock) && bf.intProperty(flow::fp::Cell) == 0 && !bf.hasProperty(prop::EndnoteBlock);
}

} // namespace

bool sameFrameObject(const flow::FloatingObject &a, const flow::FloatingObject &b)
{
    return a.frameWidth == b.frameWidth && a.frameHeight == b.frameHeight && a.frameExactHeight == b.frameExactHeight && a.frameShrinks == b.frameShrinks && a.hRel == b.hRel && a.vRel == b.vRel
           && a.dx == b.dx && a.dy == b.dy && a.hAlign == b.hAlign && a.vAlign == b.vAlign && a.gap == b.gap && a.wrap == b.wrap;
}

namespace {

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
    // Only the paragraphs of the body are set: a header, a footer, a note, a text box, and a comment are other stories (the words of an endnote are in the body's, and are left as they are).
    if (c.document() != doc.story() || endnoteSpanAt(c.document(), c.anchor()).valid) return false;
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return false;
    const QVector<QTextBlock> blocks = selectedBlocks(c);
    if (blocks.isEmpty()) return false;
    // What the paragraphs would be, and whether the frames they come to could all be made, before anything is changed: at the most objects the document can have nothing is changed.
    QHash<int, QTextBlockFormat> coming;
    QVector<QTextBlockFormat> was;
    for (const QTextBlock &b : blocks) {
        QTextBlockFormat nf = b.blockFormat();
        was.push_back(nf);
        if (!framable(nf)) continue;
        change(nf);
        if (nf != b.blockFormat()) coming.insert(b.blockNumber(), nf);
    }
    if (coming.isEmpty() || !refreshFrameKeys(doc, blocks.first(), blocks.last(), &coming, true)) return false;
    c.beginEditBlock();
    changeBlockFormat(doc, c, [&](QTextBlockFormat &bf) {
        if (!framable(bf)) return;
        change(bf);
    });
    bool changed = false;
    for (int i = 0; i < blocks.size(); ++i)
        if (blocks[i].blockFormat() != was[i]) changed = true;
    if (changed) refreshFrameKeys(doc, blocks.first(), blocks.last());
    c.endEditBlock();
    if (changed) doc.keepObjectsForTheHistory();
    return changed;
}

} // namespace

// The frame keys of the paragraphs from `first` to `last` (and of those framed paragraphs that go on from them), made again from the settings the paragraphs have now (or, for the
// paragraphs of `virtualFormats`, those formats, which a command is about to give): next paragraphs with the same settings are one frame unless an element kept as XML is between them (as
// when a file is read), the key of the first is kept where its object is as the settings ask, else a key is made. With `onlyCheck` nothing is changed: whether every frame could have its
// key is what is told (the document has no more than kMostFlowObjects objects).
bool refreshFrameKeys(WriteDoc &doc, QTextBlock first, QTextBlock last, const QHash<int, QTextBlockFormat> *virtualFormats, bool onlyCheck)
{
    auto formatOf = [&](const QTextBlock &b) {
        if (virtualFormats) {
            const auto it = virtualFormats->constFind(b.blockNumber());
            if (it != virtualFormats->constEnd()) return *it;
        }
        return b.blockFormat();
    };
    auto framed = [&](const QTextBlock &b) { return b.isValid() && formatOf(b).intProperty(flow::fp::Frame) > 0 && formatOf(b).boolProperty(tp::OutOfLayout); };
    while (framed(first.previous())) first = first.previous();
    while (framed(last.next())) last = last.next();
    flow::FlowDocument &flow = doc.flow();
    StyleFrames styles;
    struct Item { QTextBlock block; QTextBlockFormat format; QByteArray key; FrameProps props; bool startsNew = false; };
    QVector<Item> items;
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        Item it{b, formatOf(b), {}, {}, false};
        // (A frame ends at an element kept as XML between paragraphs, as a file's frames do when it is read.)
        it.startsNew = !items.isEmpty() && (!storedBytes(it.format, prop::RawBefore).isEmpty() || !storedBytes(formatOf(b.previous()), prop::RawAfter).isEmpty());
        if (framable(it.format)) it.props = frameOfParagraph(doc.styleSheet(), styleOfBlock(doc, it.format), unpackRaw(storedBytes(it.format, prop::RawPPr)), &it.key, &styles);
        items.push_back(it);
        if (b == last) break;
    }
    QSet<int> used;   // (the keys of the frames of this run: one that was one frame and is two keeps its key in one only, for a key is a frame)
    QSet<int> taken;  // (with the keys that the paragraphs outside the run have: not for another frame)
    bool scanned = false, complete = true;
    int pending = 0;
    for (int i = 0; i < items.size();) {
        int e = i;
        while (e + 1 < items.size() && !items[i].key.isEmpty() && items[e + 1].key == items[i].key && !items[e + 1].startsNew) ++e;
        int key = 0;
        if (!items[i].key.isEmpty()) {
            const flow::FloatingObject want = frameObjectOf(items[i].props);
            const int has = items[i].format.intProperty(flow::fp::Frame);
            const bool kept = has > 0 && !used.contains(has) && has <= flow.frames.size() && items[i].format.boolProperty(tp::OutOfLayout) && flow.frames[has - 1] >= 1 && size_t(flow.frames[has - 1]) <= flow.objects.size()
                              && sameFrameObject(flow.objects[size_t(flow.frames[has - 1]) - 1], want);
            if (kept) {
                key = has;
            } else {
                if (!scanned) {
                    scanned = true;
                    taken = used;
                    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
                        if (b.blockNumber() < first.blockNumber() || b.blockNumber() > last.blockNumber()) taken.insert(b.blockFormat().intProperty(flow::fp::Frame));
                }
                const int made = doc.frameKeyFor(want, taken, !onlyCheck, &pending);
                if (made == 0) complete = false;
                else if (made > 0) key = made;
            }
        }
        if (key > 0) {
            used.insert(key);
            if (scanned) taken.insert(key);
        }
        if (!onlyCheck) {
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
                if (bf != was) {
                    doc.touchFrameKey(was.intProperty(flow::fp::Frame));
                    doc.touchFrameKey(key);
                    QTextCursor(items[k].block).setBlockFormat(bf);
                }
            }
        }
        i = e + 1;
    }
    return complete;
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
    if (!block.isValid() || !framable(block.blockFormat())) return FrameProps();
    QByteArray key;
    StyleFrames styles;
    const QTextBlockFormat bf = block.blockFormat();
    return frameOfParagraph(doc.styleSheet(), styleOfBlock(doc, bf), unpackRaw(storedBytes(bf, prop::RawPPr)), &key, &styles);
}

namespace {

// Puts `element` in a paragraph's kept properties: in place of the frame element that is there (at >= 0), or where a new one goes.
void putFrameElement(QTextBlockFormat &bf, QVector<RawChild> &extra, int at, const QByteArray &element)
{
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
}

} // namespace

bool setFrame(WriteDoc &doc, QTextCursor &c, const FrameProps &frame, FrameFields changes, QString *report, const FrameProps *forUnframed)
{
    StyleFrames styles;
    bool dropped = false;
    const bool done = changeFrames(doc, c, [&](QTextBlockFormat &bf) {
        QVector<RawChild> extra = bf.hasProperty(prop::RawPPr) ? unpackRaw(storedBytes(bf, prop::RawPPr)) : QVector<RawChild>();
        const int at = frameIndex(extra);
        const FrameProps own = at >= 0 ? FrameProps::read(extra[at].xml) : FrameProps();
        const QString styleId = styleOfBlock(doc, bf);
        auto found = styles.find(styleId);
        if (found == styles.end()) found = styles.insert(styleId, styleFrameOf(doc.styleSheet(), styleId));
        if (own.isDropCap() || (found->present && found->props.isDropCap())) return;   // (a drop cap is set with the Drop Cap command)
        QByteArray element;
        if (own.raw.isEmpty() && !found->present) {
            // A paragraph in no frame gets a whole one: the base frame (when given) with the changes over it, else what was given when all of it is set; never an element that says nothing.
            const FrameProps target = forUnframed ? forUnframed->withFields(frame, changes) : changes == FrameAllFields ? frame : FrameProps().withFields(frame, changes);
            if (target.isBlank()) return;
            element = target.xml();
        } else {
            const FrameProps target = own.withFields(frame, changes, found->present ? &found->props : nullptr);
            if (own.raw.isEmpty() && target.isBlank()) return;   // (nothing the style does not say already)
            bool lost = false;
            element = target.xml(&lost);
            dropped = dropped || lost;
        }
        putFrameElement(bf, extra, at, element);
    });
    if (dropped && report) *report = QCoreApplication::translate("frame", "This frame had settings that this program does not understand, so they were removed from the paragraph. To bring them back, choose Undo.");
    return done;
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

QVector<QTextBlock> frameableBlocks(const WriteDoc &doc, const QTextCursor &cursor)
{
    QVector<QTextBlock> out;
    if (cursor.isNull() || cursor.document() != doc.story() || endnoteSpanAt(cursor.document(), cursor.anchor()).valid) return out;
    QTextCursor c(cursor);
    const NoteScopeGuard scopeGuard(c);
    if (!intoBody(c)) return out;
    const QVector<QTextBlock> blocks = selectedBlocks(c);
    for (const QTextBlock &b : blocks)
        if (framable(b.blockFormat())) out.push_back(b);
    return out;
}

FrameProps defaultFrame(double columnPoints)
{
    FrameProps f;
    f.wrap = FrameProps::Wrap::Around;
    f.w = std::clamp(std::round(columnPoints / 2.0 * 20.0), 20.0, office::wml::kMostFrameTwips);   // (half the column, in twentieths)
    f.hAnchor = FrameProps::Anchor::Margin;
    f.vAnchor = FrameProps::Anchor::Text;
    f.xAlign = FrameProps::XAlign::Left;
    f.y = 0;
    f.hSpace = f.vSpace = 180;   // (nine points, in twentieths)
    return f;
}

double frameColumnPoints(WriteDoc &doc, const QTextCursor &c)
{
    return textWidthAt(doc, c.selectionStart());
}

FrameLook lookAtFrames(const WriteDoc &doc, const QVector<QTextBlock> &blocks)
{
    FrameLook out;
    StyleFrames styles;
    for (const QTextBlock &b : blocks) {
        const QTextBlockFormat bf = b.blockFormat();
        QByteArray key;
        const FrameProps f = frameOfParagraph(doc.styleSheet(), styleOfBlock(doc, bf), unpackRaw(storedBytes(bf, prop::RawPPr)), &key, &styles);
        if (f.isDropCap()) {
            out.anyDropCap = true;
            break;   // (the answer is no whatever follows)
        }
        (f.raw.isEmpty() ? out.anyUnframed : out.anyFramed) = true;
    }
    return out;
}

bool insertFrame(WriteDoc &doc, QTextCursor &c)
{
    const FrameProps frame = defaultFrame(frameColumnPoints(doc, c));
    StyleFrames styles;
    return changeFrames(doc, c, [&](QTextBlockFormat &bf) {
        QVector<RawChild> extra = bf.hasProperty(prop::RawPPr) ? unpackRaw(storedBytes(bf, prop::RawPPr)) : QVector<RawChild>();
        const QString styleId = styleOfBlock(doc, bf);
        auto found = styles.find(styleId);
        if (found == styles.end()) found = styles.insert(styleId, styleFrameOf(doc.styleSheet(), styleId));
        if (found->present || frameIndex(extra) >= 0) return;   // (a paragraph that is in a frame is left as it is)
        putFrameElement(bf, extra, -1, frame.xml());
    });
}

} // namespace jp::write
