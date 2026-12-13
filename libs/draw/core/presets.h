#pragma once
// Built-in style presets shared by galleries and commands: table formats,
// shape styles and page backgrounds (picture styles are core/picturestyles.h).

#include "core/items.h"

#include <functional>

namespace jp {

// Applies fills and borders; textStyler (optional) formats each cell's text.
void applyTableFormatCells(TableItem *t, const QString &format, const std::function<void(TableCell &, bool header, bool firstColumn)> &textStyler);
void shapeStylePreset(int row, int slot, Fill *fill, Stroke *stroke, Effects *fx);
// What a Shape Styles look may change in an item, the one rule every app follows (Pub, Write, and Crunch ask here; none has its own). A shape or a text box takes the look's fill, its
// outline's color, weight, and compound, and the shadow when the look carries one; its dash, arrowheads, caps, joins, and the outline's transparency stay, and a look without a shadow
// leaves the shadow it has. A line or connector takes only the color of the look (never "no outline"), its weight and the rest stay. Anything else (a picture, chart, table) is not changed.
enum class StyledItem { Shape, Line, Other };
struct ShapeStyleEdit {
    bool any = false;                 // false: the item is left as it is
    bool fill = false;                // the look's fill replaces the item's
    Fill fillValue;
    bool outline = false;             // the outline takes `outlineColor` (an invisible one, for a shape whose look has no outline: `outlineNone`)
    bool outlineNone = false;
    ColorRef outlineColor;
    bool outlineShape = false;        // a shape also takes the look's weight and compound
    double outlineWidth = 0;
    Stroke::Compound compound = Stroke::Single;
    bool shadow = false;              // the look's shadow replaces the item's
    ShadowFx shadowValue;
};
ShapeStyleEdit shapeStyleEdit(int row, int slot, StyledItem kind);
// The edit made to an item's own fill, outline, and effects (a null one is left alone).
void applyShapeStyleEdit(const ShapeStyleEdit &edit, Fill *fill, Stroke *stroke, Effects *fx);
Fill backgroundPreset(const QString &id);

} // namespace jp
