#pragma once
// The Text Options box for the text of a shape or text box, the same in all four programs: where the words sit up and down, which way they run, what the shape does when the words don't fit
// (leave them, shrink them, make the shape fit them, or Best Fit), whether lines break at its sides, the room at its edges, and the columns. Each program says which of the choices work for
// the thing picked; one that doesn't is shown off, with the reason under it, as a command that can't be used is. (The body is read and written by office/bodyoptions.h.)

#include "core/export.h"
#include "office/bodyoptions.h"

#include <functional>

class QMenu;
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
    // Lengths in the unit the program measures in (its Options setting); false for a program that works in points (JeffCrunch's objects), which shows them in points.
    bool inUnits = true;
};

// The choices of the box, one bit each: which ones differ among the boxes picked (`mixed`), and which ones the person set (`touched`).
enum TextOptionField : unsigned {
    FieldAnchor = 1, FieldCenterBlock = 2, FieldDirection = 4, FieldFit = 8, FieldWrap = 16, FieldMarginLeft = 32, FieldMarginTop = 64, FieldMarginRight = 128, FieldMarginBottom = 256,
    FieldColumns = 512, FieldColumnSpacing = 1024,
};
using TextOptionFields = unsigned;

// Asks for the options (the dialog's object name is "textOptionsDialog"). False when canceled; `options` is then as it was. A choice that is off but is what the options say now (what
// the file says) stays shown as that, marked so, and can be left but not come back to. A choice in `mixed` is shown blank: the boxes picked do not agree on it, and it is left alone
// (`options` keeps what it had for it) unless the person sets it; `touched` gets the choices the person set, whatever they were set to.
JO_COMMON_EXPORT bool textOptionsDialog(QWidget *parent, office::TextBodyOptions *options, const TextOptionsAbilities &abilities = {}, TextOptionFields mixed = 0, TextOptionFields *touched = nullptr);

// The Text Fit quick menu, the same everywhere it is offered (the right-click menus and JeffPub's ribbon): a submenu named "text.fit" of the fit choices that work for at least one thing picked
// (0 leave the text as it is, 1 shrink it, 2 make the shape fit it, 3 Best Fit), one click each, the actions "text.fit0" to "text.fit3"; `current` is the choice every one picked has
// (-1 where they differ) and is shown checked. `pick` is called with the choice. Returns the submenu.
struct TextFitChoices {
    bool can[4] = {true, false, false, false};
    int current = -1;
};
JO_COMMON_EXPORT QMenu *addTextFitMenu(QMenu *menu, const TextFitChoices &choices, const std::function<void(int)> &pick);
// The words of one choice of that menu and of the box's fit list ("Leave the text as it is", and so on).
JO_COMMON_EXPORT QString textFitChoiceName(int choice);

// The words of a reason (empty for None).
JO_COMMON_EXPORT QString textOptionsWhyText(TextOptionsWhy why);

} // namespace jp
