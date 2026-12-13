#include "render/textbody.h"

#include "core/document.h"
#include "core/items.h"
#include "render/shapes.h"

#include <QTextDocument>
#include <algorithm>
#include <iterator>

namespace jp {

FrameSpec TextBody::spec() const
{
    FrameSpec s;
    s.size = size;
    s.insets = insets;
    s.columns = std::max(1, columns);
    s.gap = gap;
    s.valign = valign;
    s.hyphenate = hyphenate;
    s.hyphenZone = hyphenZone;
    s.runsOver = runsOver;
    s.noWrap = noWrap;
    s.centerBlock = centerBlock;
    return s;
}

TextBody shapeBody(const ShapeItem &s, const BodyKind &kind, QPointF *origin)
{
    const QRectF r(QPointF(0, 0), s.rect.size());
    const QRectF tr = s.customPath.isEmpty() ? shapeTextRect(s.shape, r.size(), s.adj) : r;
    TextBody b;
    b.size = s.vertical ? QSizeF(tr.height(), tr.width()) : tr.size();
    b.vertical = s.vertical;
    b.turnedBack = s.turnedBack;
    b.insets = s.insets;
    // A turned shape's file-given text rectangle is where the file put it, in the shape's own sides; the insets beside it turn with the words.
    if (s.vertical && !s.textArea.isNull()) {
        const QMarginsF a = s.textArea;
        const QMarginsF own(std::max(0.0, s.insets.left() - a.left()), std::max(0.0, s.insets.top() - a.top()), std::max(0.0, s.insets.right() - a.right()),
                            std::max(0.0, s.insets.bottom() - a.bottom()));
        const QMarginsF turned = s.turnedBack ? QMarginsF(a.bottom(), a.left(), a.top(), a.right()) : QMarginsF(a.top(), a.right(), a.bottom(), a.left());
        b.insets = QMarginsF(own.left() + turned.left(), own.top() + turned.top(), own.right() + turned.right(), own.bottom() + turned.bottom());
    }
    if (const double d = s.stroke.textShift(); d > 0 && !kind.wordText) b.insets += QMarginsF(d, d, d, d);
    b.valign = s.valign;
    b.noWrap = s.noWrap;
    b.centerBlock = s.centerBlock;
    b.columns = std::max(1, s.columns);
    if (s.columns > 1) b.gap = s.columnGap;
    // A slide's shape shows all its text, running out of the shape that is too small for it, as a slide's text box does, and it isn't hyphenated.
    b.runsOver = kind.slideText;
    b.hyphenate = kind.hyphenates && !kind.slideText;
    if (origin) *origin = tr.topLeft();
    // A shape that says its text shrinks to fit has it at the scale the file gives (and the spacing taken off), as a text box's does; unless the file's own fit is kept,
    // it is fitted in the program's steps. Elsewhere it is drawn only where `shrinkDrawn` says, by the search a text box's words are fitted by; otherwise the setting is kept
    // and the words are set at their size.
    if (s.shrinks && (kind.slideText || kind.shrinkDrawn)) {
        b.fit.kind = kind.slideText ? (s.fitAsStored ? FitRule::AsStored : FitRule::Steps) : FitRule::Search;
        // (Best Fit may draw the words larger: up to 8 times, as a text box's does, until it is picked again after a file's own fit.)
        if (!kind.slideText && s.bestFit && !s.fitAsStored) b.fit.upTo = 8.0;
        b.fit.scale = std::clamp(s.fitScale, 0.01, 1.0);
        b.fit.cut = std::clamp(s.fitLineCut, 0.0, 99.0);
        b.fit.fromFile = s.fitAsStored;
    }
    return b;
}

QTransform shapeTextMap(const ShapeItem &s)
{
    const QRectF r(QPointF(0, 0), s.rect.size());
    const QRectF tr = s.customPath.isEmpty() ? shapeTextRect(s.shape, r.size(), s.adj) : r;
    QTransform t;
    t.translate(tr.left(), tr.top());
    if (s.vertical) {
        if (s.turnedBack) {
            t.translate(0, tr.height());
            t.rotate(-90);
        } else {
            t.translate(tr.width(), 0);
            t.rotate(90);
        }
    }
    return t;
}

QTransform shapeWordsMap(const Document &doc, const ShapeItem &s)
{
    const Document::TextPolicy policy = doc.shapeFlipPolicy();
    const bool turns = policy.shapeFlipVTurns && !s.wordsUpright;   // (a body that says upright keeps its words readable under every flip, as a word page does)
    QTransform t = shapeTextMap(s);
    if (policy.shapeUpright && (turns ? s.flipH != s.flipV : (s.flipH || s.flipV))) {
        const QRectF whole(QPointF(0, 0), s.rect.size());
        const QRectF room = s.customPath.isEmpty() ? shapeTextRect(s.shape, whole.size(), s.adj) : whole;
        QTransform back;
        back.translate(room.center().x(), room.center().y());
        back.scale(turns || s.flipH ? -1 : 1, !turns && s.flipV ? -1 : 1);
        back.translate(-room.center().x(), -room.center().y());
        t = t * back;
    }
    return t;
}

void takeBody(TextItem &box, const TextBody &body)
{
    box.vertical = body.vertical;
    box.turnedBack = body.turnedBack;
    box.columns = body.columns;
    if (body.columns > 1) box.columnGap = body.gap;
    box.valign = body.valign;
    box.noWrap = body.noWrap;
    box.centerBlock = body.centerBlock;
    box.hyphenate = body.hyphenate;
    box.hyphenZone = body.hyphenZone;
    if (body.fit.kind != FitRule::None) {
        box.autofit = TextItem::ShrinkOnOverflow;
        box.fitScale = body.fit.scale;
        box.fitLineCut = body.fit.cut;
        box.fitAsStored = body.fit.fromFile;
    }
}

void shapeAsBox(TextItem &box, const ShapeItem &from, const BodyKind &kind, const QMarginsF &ownInsets)
{
    // (A plain rectangle stays the plain box.)
    if (from.shape != QLatin1String("rect") || !from.customPath.isEmpty()) {
        box.shape = from.shape;
        box.adj = from.adj;
        box.customPath = from.customPath;
    }
    // (A file's own outline names its text area: the shared reader added it to the insets it read, which are the body's own beside it.)
    box.textArea = QMarginsF(std::max(0.0, from.insets.left() - ownInsets.left()), std::max(0.0, from.insets.top() - ownInsets.top()), std::max(0.0, from.insets.right() - ownInsets.right()),
                             std::max(0.0, from.insets.bottom() - ownInsets.bottom()));
    // (A preset's edited outline that names no area of its own keeps the preset's text rectangle.)
    if (!box.customPath.isEmpty() && box.textArea.isNull() && shapeDef(from.shape)) {
        const QRectF tr = shapeTextRect(from.shape, from.rect.size(), from.adj);
        box.textArea = QMarginsF(tr.left(), tr.top(), from.rect.width() - tr.right(), from.rect.height() - tr.bottom());
    }
    takeBody(box, shapeBody(from, kind));
}

bool framesOverflow(const StoryLayout &lay, const QVector<FrameSpec> &specs)
{
    if (lay.textLeftOver()) return true;
    for (int f = 0; f < specs.size(); ++f) {
        const auto lines = lay.lineInfo(f);
        if (lines.isEmpty()) continue;
        double top = lines.first().rect.top(), bottom = lines.first().rect.bottom() - lines.first().below;
        for (const auto &li : lines) {
            top = std::min(top, li.rect.top());
            bottom = std::max(bottom, li.rect.bottom() - li.below);
        }
        if (bottom - top > specs[f].size.height() - specs[f].insets.top() - specs[f].insets.bottom() + 0.5) return true;
    }
    return false;
}

// A slide's text shrinks in the steps the presentation program takes (so that a saved file opens the same elsewhere): the lines 10 and then 20
// percent closer, then the size down by 7.5 percent of itself at a time to a quarter. The first step that fits is built into `lay`.
static void fitInSteps(StoryLayout &lay, const QTextDocument *text, const QVector<FrameSpec> &specs, LayoutEnv &env, double *scale, double *cut)
{
    struct Step { double scale, cut; };
    static const Step steps[] = {{1, 0}, {1, 10}, {1, 20}, {0.925, 20}, {0.85, 20}, {0.775, 20}, {0.7, 20}, {0.625, 20}, {0.55, 20}, {0.475, 20}, {0.4, 20}, {0.325, 20}, {0.25, 20}};
    auto build = [&](const Step &s) {
        env.fontScale = s.scale;
        env.lineCut = s.cut;
        lay.build(text, specs, env);
    };
    int lo = 0, hi = int(std::size(steps)) - 1;
    build(steps[0]);
    if (framesOverflow(lay, specs)) {
        while (lo < hi) {
            const int mid = (lo + hi) / 2;
            build(steps[mid]);
            if (framesOverflow(lay, specs)) lo = mid + 1; else hi = mid;
        }
        build(steps[lo]);
    }
    *scale = steps[lo].scale;
    *cut = steps[lo].cut;
}

void buildFitted(StoryLayout &lay, const QTextDocument *text, const QVector<FrameSpec> &specs, LayoutEnv &env, const FitRule &rule, double *scaleOut, double *cutOut)
{
    double scale = 1.0, cut = 0;
    switch (rule.kind) {
    case FitRule::None:
        lay.build(text, specs, env);
        break;
    case FitRule::AsStored:
        scale = rule.scale;
        cut = rule.cut;
        env.fontScale = scale;
        env.lineCut = cut;
        lay.build(text, specs, env);
        break;
    case FitRule::Steps:
        fitInSteps(lay, text, specs, env, &scale, &cut);
        break;
    case FitRule::Search: {
        // Binary search the largest font scale that fits.
        double lo = 0.05, hi = rule.upTo;
        env.fontScale = hi;
        lay.build(text, specs, env);
        if (framesOverflow(lay, specs)) {
            for (int it = 0; it < 14; ++it) {
                const double mid = (lo + hi) / 2;
                env.fontScale = mid;
                lay.build(text, specs, env);
                if (framesOverflow(lay, specs)) hi = mid; else lo = mid;
            }
            scale = lo;
            env.fontScale = lo;
            lay.build(text, specs, env);
        } else {
            scale = hi;
        }
        break;
    }
    }
    if (scaleOut) *scaleOut = scale;
    if (cutOut) *cutOut = cut;
}

}  // namespace jp
