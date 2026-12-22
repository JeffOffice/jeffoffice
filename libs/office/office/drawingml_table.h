#pragma once

#include <functional>
// Tables in DrawingML (ECMA-376 part 1, 20.1.4): the p:graphicFrame that holds
// an a:tbl becomes a placed table (jp::TableItem) and back. Each cell is
// read whole: its text is a story, its fill, borders, margins, and anchor are
// the cell's own, and what the table's style (a:tableStyleId, defined in the
// presentation's tableStyles part) gives the cell is put into those, and into
// the text's formatting, so the table is drawn right without knowing styles.
// The style's id is kept in TableItem::format to name it again when written.

#include "core/style.h"
#include "office/drawingml.h"
#include "office/drawingml_write.h"

#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QDomElement>
#include <QXmlStreamWriter>
#include <optional>
#include <vector>

namespace jp::office {

// The most cells one table is read with, and what a table costs a budget of cells besides its own (measured: a table of one cell is as heavy as three); a program that writes tables keeps to them.
constexpr int kMostTableCells = 10000;
constexpr int kTableCellsCost = 2;

// What a table style gives each cell of a table: the fill and the text's bold, italic, and color (an invalid color or no value:
// the style says nothing), and the line on each edge. Rows and columns count from 0; `above(row, col)` is the line along the top of
// a cell (`above(rows, col)` along the bottom of the last row) and `leftOf(row, col)` along its left side.
struct TableStyleEffect {
    int rows = 0, cols = 0;
    std::vector<Fill> fill;
    std::vector<std::optional<bool>> bold, italic;
    std::vector<QColor> color;
    std::vector<Stroke> across, down;   // (rows + 1) * cols lines, and rows * (cols + 1)
    Stroke &above(int row, int col) { return across[size_t(row) * cols + col]; }
    Stroke &leftOf(int row, int col) { return down[size_t(row) * (cols + 1) + col]; }
    const Stroke &above(int row, int col) const { return across[size_t(row) * cols + col]; }
    const Stroke &leftOf(int row, int col) const { return down[size_t(row) * (cols + 1) + col]; }
};

// What the style with that id (one of tablestyles.h's) gives the cells of `table`, with the parts it has turned on (header row, total
// row, first and last column, banded rows and columns) and the colors of `theme`. False when the id is not one of those styles.
// A style the file defines is used as the file defines it (its a:tblStyle, as standalone XML, by upper-case id): what the file says is what a
// table in it is drawn with, and an option turned on or off changes it as the file's style does; only for an id the file doesn't define are
// this suite's own styles (tablestyles.h) used, and for one neither has, false.
using TableStyleDefs = QHash<QString, QByteArray>;
bool tableStyleEffect(const QString &styleId, const TableItem &table, const Theme &theme, TableStyleEffect *out, const TableStyleDefs *defs = nullptr);

// Whether the graphic frame (p:graphicFrame) holds a table: its
// a:graphicData names the table's URI and has an a:tbl in it.
bool isTableFrame(const QDomElement &graphicFrame);

// The table in a graphic frame; null if the frame holds none, or one that
// can't be a table here (no columns or rows, more cells than a table is
// kept to, or more than ctx.budget has cells left). `styles` is as for
// readTextBody: the list styles the cells' text inherits. The table styles
// are `tableStyles` (the root, a:tblStyleLst, of the presentation's
// tableStyles part) if given, else read from the part the package's main part
// links to; a style with no definition there is approximated by the usual
// one (kBuiltinStyles in drawingml_table.cpp).
ItemPtr readTable(const QDomElement &graphicFrame, const DrawingContext &ctx, const TextStyleStack &styles = {},
                  const QDomElement &tableStyles = QDomElement());

// The table as a p:graphicFrame, with the shape number ctx.nextShapeId (then
// counted up). The cells carry their own fills, borders, margins, and
// anchors; the style named in TableItem::format is named in a:tblPr. Nothing,
// and no shape number used, for a table with no rows or no columns.
void writeTable(QXmlStreamWriter &w, const TableItem &t, DrawingWriteContext &ctx);

// The table's effect list (a:effectLst, as writeTable writes it), for a writer that writes the rest of a table's properties itself; nothing when it has no effects.
void writeTableEffectList(QXmlStreamWriter &w, const TableItem &t, const DrawingWriteContext &ctx);

// Whether an object holds effects as its file had them (see Item::keptEffects).
bool hasKeptEffects(const Item &it);
// The effect list of an object that has such effects: `ownList` is the list of the shared values as writeEffectElements gives it (empty for none). Written as the file had each effect
// while its value is as read, the other effects of the file among them. False, and nothing written, when there is no effect to write.
bool writeKeptEffectList(QXmlStreamWriter &w, const Item &it, const QByteArray &ownList);
// Keeps what a presentation file's shape properties (`spPr`, the object's own) say of effects beside the shared values the reader took from them (it.fx): the markup of the shadow, glow,
// reflection, and soft edges, and the effects the values cannot hold, up to kMaxKeptObjectMarkup bytes for the object and the file's own bound for all (what is past them is left out,
// and the file's budget says so).
void keepEffectsOf(Item &it, const QDomElement &spPr, const DrawingContext &ctx);

// A table's shadow, whether it is the shared value (TableItem::fx.shadow) or one a file had that the value cannot hold (a preset one, a skewed one, two of them) and the table keeps as markup.
// Whether the table has a shadow of either kind.
bool tableHasShadow(const TableItem &t);
// Whether the table's shadow can be replaced or taken off without losing another effect: false when its effects are a graph that holds something besides shadows.
bool tableShadowCanChange(const TableItem &t);
// Whether the table's effects, as its file had them, are a graph (a set of linked effects, not a list): setting a glow, a reflection, or soft edges would replace it.
bool tableHasEffectGraph(const TableItem &t);
// Applies a change of effects to the table where it can be saved whole: a change of the shadow takes the shadow of the file off first (as Table Design's Shadow does) and is refused
// when the table's effects are a graph that holds more than shadows; a change of any other effect is refused when they are a graph. False when refused: the table is left as it was.
// The one way every command takes an effect off or changes effects of a shape, picture, or table: what the change turns off takes the file's kept markup of that kind with it.
bool changeEffectsOf(Item &it, const std::function<void(Effects &)> &change);
bool changeTableEffects(TableItem &t, const std::function<void(Effects &)> &change);
// Takes the table's shadow off, of either kind, and nothing else (a reflection or another effect beside it stays); for a table whose shadow can change.
void takeShadowOffTable(TableItem &t);

} // namespace jp::office
