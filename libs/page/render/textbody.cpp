#include "render/textbody.h"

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
