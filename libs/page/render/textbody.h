#pragma once
// How the words inside a text box or a shape are set, in one place: the description both kinds of object are turned into (TextBody), the rule for fitting
// words to their box (FitRule), and the one function that sets words by that rule (buildFitted). Renderer::bodyOf makes a body from a text box or a shape.

#include "text/textengine.h"

class QTextDocument;

namespace jp {

// What is done when the words do not fit the box.
struct FitRule {
    enum Kind {
        None,       // set at the size given
        AsStored,   // set at `scale` with `cut` percent off the lines' spacing: what a file stored, kept until the words are edited here
        Steps,      // a slide's: the program's steps (lines 10, then 20 percent closer, then the size down by 7.5 percent at a time), the first that fits
        Search      // the largest scale up to `upTo` that fits (Best Fit may enlarge: up to 8)
    };
    Kind kind = None;
    double scale = 1.0, cut = 0;
    double upTo = 1.0;
};

struct TextBody {
    QSizeF size;                 // the room the words are laid out in (turned words on their side)
    QMarginsF insets;            // with the text area of the outline and the line's share taken in
    int columns = 1;
    double gap = 9;
    VAlign valign = VAlign::Top;
    bool noWrap = false, centerBlock = false;
    bool hyphenate = true;
    double hyphenZone = 18;
    bool runsOver = false;       // all the words are shown, running out of a box that is too small (a slide's)
    FitRule fit;                 // what the drawing does about words that do not fit
    // The spec every kind of box starts from; a text box adds what is its own (guides, wrap, notices).
    FrameSpec spec() const;
};

// Whether words do not fit their frames: none is left over and each frame holds its lines. A line taller than the box (a banner's headline grown to
// fill its width) does not fit, though the layout still places it. The line spacing under the last line does not count.
bool framesOverflow(const StoryLayout &lay, const QVector<FrameSpec> &specs);

// Sets `text` in `specs` into `lay` by the rule; `env`'s scale and spacing are set as the fit leaves them. `scale` and `cut` (optional) get what the words are drawn at.
void buildFitted(StoryLayout &lay, const QTextDocument *text, const QVector<FrameSpec> &specs, LayoutEnv &env, const FitRule &rule, double *scale = nullptr, double *cut = nullptr);

}  // namespace jp
