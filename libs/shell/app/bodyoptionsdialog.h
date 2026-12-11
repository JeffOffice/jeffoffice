#pragma once
// The Text Options box for the text of a shape or text box, the same in all four programs: where the words sit up and down, which way they run, what the shape does when the words don't fit
// (leave them, shrink them, make the shape fit them, or Best Fit), whether lines break at its sides, the room at its edges, and the columns. Each program says which of the choices work for
// the thing picked; one that doesn't is shown off, with the reason under it, as a command that can't be used is. (The body is read and written by office/bodyoptions.h.)

#include "core/export.h"
#include "office/bodyoptions.h"

class QWidget;

namespace jp {

// Why a choice is off. Each reason has its words here, so that the four programs say it alike.
enum class TextOptionsWhy {
    None,              // the choice works
    NoShapeResize,     // this program keeps a shape's size as it was set: it does not make a shape fit its words
    ShapeNoShrink,     // shrinking is done for text boxes here, not for shapes
    BestFitBoxesOnly,  // Best Fit is a text box's, in JeffPub only
    ShapeRunsAcross,   // the words of a shape that is not a text box always run across it
    NoBlockCenter,     // this program does not center the block of words as a whole
};

struct TextOptionsAbilities {
    TextOptionsWhy shrink = TextOptionsWhy::None;
    TextOptionsWhy grow = TextOptionsWhy::None;
    TextOptionsWhy best = TextOptionsWhy::BestFitBoxesOnly;
    TextOptionsWhy direction = TextOptionsWhy::None;
    TextOptionsWhy centerBlock = TextOptionsWhy::NoBlockCenter;
    int maxColumns = office::kMaxBodyColumns;
};

// Asks for the options (the dialog's object name is "textOptionsDialog"). False when canceled; `options` is then as it was. A choice that is off but is what the options say now (what
// the file says) stays shown as that, marked so, and can be left but not come back to.
JO_COMMON_EXPORT bool textOptionsDialog(QWidget *parent, office::TextBodyOptions *options, const TextOptionsAbilities &abilities = {});

// The words of a reason (empty for None).
JO_COMMON_EXPORT QString textOptionsWhyText(TextOptionsWhy why);

} // namespace jp
