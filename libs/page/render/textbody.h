#pragma once
// How the words inside a text box or a shape are set, in one place: the description both kinds of object are turned into (TextBody), the rule for fitting
// words to their box (FitRule), and the one function that sets words by that rule (buildFitted). Renderer::bodyOf makes a body from a text box or a shape.

#include "text/textengine.h"

#include <QTransform>

class QTextDocument;

namespace jp {

class Document;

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
    bool fromFile = false;       // the fit is the one a file stored (kept until the words are edited here), whatever rule draws it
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
    bool vertical = false, turnedBack = false;   // the words run turned a quarter (`size` is then the room on its side: its height is the lines' length)
    bool runsOver = false;       // all the words are shown, running out of a box that is too small (a slide's)
    FitRule fit;                 // what the drawing does about words that do not fit
    // The spec every kind of box starts from; a text box adds what is its own (guides, wrap, notices).
    FrameSpec spec() const;
};

class ShapeItem;
class TextItem;

// What a shape's body depends on besides the shape: the kind of page its words are set for.
struct BodyKind {
    bool wordText = false;       // a word processor's page: its line is drawn over the edge and takes no room from the words
    bool slideText = false;      // a slide: words run out of a shape that is too small, are not hyphenated, and shrink in the program's steps
    bool hyphenates = true;      // a shape's words are hyphenated at the end of a line (a slide's never are, whatever this says)
    bool shrinkDrawn = false;    // a shape's Shrink is drawn by the search a text box's is, on a page that is not a slide (a slide's is always drawn)
};

// Where the words of a shape sit in the shape and how they are turned: from the shape's own place to the place the words are laid out in (their origin at the text area's top left,
// turned a quarter about the middle of the area when the words run turned). The same for painting, for the caret, and for a click.
QTransform shapeTextMap(const ShapeItem &s);
// The same with what the document's policy takes back of the shape's flip (words kept readable, or turned 180 degrees): from the words to the shape's own coordinates, as the paint draws them.
QTransform shapeWordsMap(const Document &doc, const ShapeItem &s);

// The body of a shape's words (`origin` gets where its text area begins in the shape): the one function Renderer::bodyOf(doc, ShapeItem) and the text-box form of a shape call.
TextBody shapeBody(const ShapeItem &s, const BodyKind &kind, QPointF *origin = nullptr);

// Writes the body's own choices (columns, alignment, wrapping, hyphenation, and the fit) into a text box: a word processor keeps a shape that has words as a text box with
// the shape's outline, and this is the one place the box gets its words' setting from the shape, so both forms set the same lines.
void takeBody(TextItem &box, const TextBody &body);

// The text-box form of a shape with words: its outline and the text area of it, and the body shapeBody makes (`ownInsets`: the insets of the words alone, as the body says
// them, which the outline's text area is added to). A plain rectangle stays the plain box.
void shapeAsBox(TextItem &box, const ShapeItem &from, const BodyKind &kind, const QMarginsF &ownInsets);

// Whether words do not fit their frames: none is left over and each frame holds its lines. A line taller than the box (a banner's headline grown to
// fill its width) does not fit, though the layout still places it. The line spacing under the last line does not count.
bool framesOverflow(const StoryLayout &lay, const QVector<FrameSpec> &specs);

// Sets `text` in `specs` into `lay` by the rule; `env`'s scale and spacing are set as the fit leaves them. `scale` and `cut` (optional) get what the words are drawn at.
void buildFitted(StoryLayout &lay, const QTextDocument *text, const QVector<FrameSpec> &specs, LayoutEnv &env, const FitRule &rule, double *scale = nullptr, double *cut = nullptr);

}  // namespace jp
