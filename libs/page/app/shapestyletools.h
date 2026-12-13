#pragma once
// The Shape Format tab's Shape Styles gallery, the same in every app that has shapes: six looks (subtle, moderate, intense, outline, gradient, and double line) in
// each of six colors of the document's color scheme. The looks are libs/draw's shapeStylePreset (fill, outline, and the shadow some carry); an app only says what
// "give the picked shapes this look" does in its own kind of document, as one step of Undo.

#include "app/widgets.h"
#include "core/style.h"

#include <QPixmap>
#include <functional>

namespace jp {

constexpr int kShapeStyleRows = 6;
constexpr int kShapeStyleSlots = 6;

// "Outline Only, Accent 2": the tip of the tile of this row (what kind of look it is) and color slot (as the scheme names the slot).
QString shapeStyleName(int row, int slot);
// How far (in red, green, and blue, as a distance) a color must be from the background to be seen on it; a tile whose colors all are nearer has an edge.
constexpr double kFaintColor = 90;
// A tile: the look drawn on a rounded rectangle in the colors of `scheme`, the shadow included; with the `background` it is shown on (when it is valid), a look too close to it has a thin neutral edge.
QPixmap shapeStylePixmap(int row, int slot, const ColorScheme &scheme, const QSize &tile, const QColor &background = QColor());
// All the tiles, row by row (made for the background the application's lists have); the id of one is "row.slot".
QVector<GalleryItem> shapeStyleItems(const ColorScheme &scheme, const QSize &tile = QSize(40, 28));
// Reads a tile's id; false for anything else.
bool shapeStyleFromId(const QString &id, int *row, int *slot);

// The gallery, titled and named "shapeStyles". `colors` gives the colors of the document being edited; `apply` is called with the row and slot of a tile chosen.
Gallery *makeShapeStyleGallery(const std::function<ColorScheme()> &colors, const std::function<void(int row, int slot)> &apply);

} // namespace jp
