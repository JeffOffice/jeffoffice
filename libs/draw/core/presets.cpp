#include "core/presets.h"

namespace jp {

void applyTableFormatCells(TableItem *t, const QString &format, const std::function<void(TableCell &, bool, bool)> &textStyler)
{
    if (!t) return;
    t->format = format;
    struct Fmt { int header; int band; int border; bool firstCol; bool boxOnly; };
    int n = format.section(' ', -1).toInt();
    static const QStringList named = {"None", "Basic 1", "Basic 2", "Basic 3", "Checkbook Register", "List 1", "List 2", "List 3", "Numbers 1", "Numbers 2"};
    if (named.contains(format)) n = 100 + named.indexOf(format);
    Fmt f{Accent1, Accent1, Accent1, false, false};
    const int slots[] = {Accent1, Accent2, Accent3, Accent4, Main};
    if (n >= 1 && n < 100) {
        const int k = (n - 1) % 5, variant = (n - 1) / 5;
        f = Fmt{slots[k], slots[k], variant == 2 ? -1 : slots[k], variant == 3, variant == 1};
    } else if (n == 100) {
        f = Fmt{-1, -1, -1, false, false};
    } else if (n > 100) {
        const int k = n - 100;
        f = Fmt{k % 2 ? Main : Accent1, k % 3 ? Accent5 : -1, k % 2 ? Main : Accent4, k == 4, k == 5 || k == 1};
    }
    for (int r = 0; r < t->rows; ++r)
        for (int c = 0; c < t->cols; ++c) {
            TableCell &cell = t->cell(r, c);
            const bool head = t->header && r == 0 && f.header >= 0;
            const bool firstCol = f.firstCol && c == 0 && r > 0;
            if (head) cell.fill = Fill::solid(ColorRef::scheme(f.header));
            else if (firstCol) cell.fill = Fill::solid(ColorRef::scheme(f.header, 60));
            else if (f.band >= 0 && t->banded && r % 2 == 0) cell.fill = Fill::solid(ColorRef::scheme(f.band, 82));
            else cell.fill = Fill::none();
            const Stroke s = f.border >= 0 ? Stroke::line(ColorRef::scheme(f.border, 0, 15), 0.75) : Stroke::none();
            cell.border = CellBorder();
            if (f.boxOnly) {
                if (r == 0) cell.border.top = s;
                if (r == t->rows - 1) cell.border.bottom = s;
                if (c == 0) cell.border.left = s;
                if (c == t->cols - 1) cell.border.right = s;
                if (r == 0 && t->header) cell.border.bottom = s;
            } else {
                cell.border.top = cell.border.bottom = cell.border.left = cell.border.right = s;
            }
            if (textStyler) textStyler(cell, head, firstCol);
        }
}

// Six rows of styles per scheme slot: subtle, moderate, intense, outline,
// gradient and light-with-accent-border.
void shapeStylePreset(int row, int slot, Fill *fill, Stroke *stroke, Effects *fx)
{
    const ColorRef base = ColorRef::scheme(slot);
    fx->shadow.on = false;
    switch (row) {
    case 0: *fill = Fill::solid(ColorRef::scheme(slot, 80)); *stroke = Stroke::line(base, 1); break;
    case 1: *fill = Fill::solid(base); *stroke = Stroke::line(ColorRef::scheme(slot, 0, 30), 1); break;
    case 2: *fill = Fill::solid(ColorRef::scheme(slot, 0, 20)); *stroke = Stroke::none(); fx->shadow.on = true; fx->shadow.blur = 4; fx->shadow.distance = 3; break;
    case 3: *fill = Fill::none(); *stroke = Stroke::line(base, 2.25); break;
    case 4: *fill = Fill::gradient(ColorRef::scheme(slot, 40), ColorRef::scheme(slot, 0, 25), 90); *stroke = Stroke::none(); break;
    default: *fill = Fill::solid(ColorRef::rgb(Qt::white)); *stroke = Stroke::line(base, 3); stroke->compound = Stroke::Double; break;
    }
}

ShapeStyleEdit shapeStyleEdit(int row, int slot, StyledItem kind)
{
    ShapeStyleEdit e;
    if (kind == StyledItem::Other) return e;
    Fill fill;
    Stroke stroke;
    Effects fx;
    shapeStylePreset(row, slot, &fill, &stroke, &fx);
    e.any = true;
    e.outline = true;
    // The look's main color: its outline's, else its fill's (the stronger end of a gradient).
    e.outlineColor = !stroke.isNone() ? stroke.color : fill.type == Fill::Gradient ? fill.color2 : fill.color;
    if (kind == StyledItem::Line) return e;
    e.fill = true;
    e.fillValue = fill;
    e.outlineShape = true;
    e.outlineNone = stroke.isNone();
    e.outlineWidth = stroke.width;
    e.compound = stroke.compound;
    if (fx.shadow.on) {
        e.shadow = true;
        e.shadowValue = fx.shadow;
    }
    return e;
}

void applyShapeStyleEdit(const ShapeStyleEdit &e, Fill *fill, Stroke *stroke, Effects *fx)
{
    if (!e.any) return;
    if (e.fill && fill) *fill = e.fillValue;
    if (e.outline && stroke) {
        if (e.outlineNone) stroke->color = ColorRef();
        else {
            stroke->color = e.outlineColor;
            if (stroke->hasGradient()) stroke->gradient = Fill();
            if (e.outlineShape) {
                stroke->width = e.outlineWidth;
                stroke->compound = e.compound;
            }
        }
    }
    if (e.shadow && fx) fx->shadow = e.shadowValue;
}

Fill backgroundPreset(const QString &id)
{
    if (id == QLatin1String("none")) return Fill();
    const QStringList p = id.split('.');
    if (p.value(0) == QLatin1String("solid")) return Fill::solid(ColorRef::scheme(p.value(1).toInt(), p.value(2).toInt()));
    if (p.value(0) == QLatin1String("grad")) {
        const int slot = p.value(1).toInt(), k = p.value(2).toInt();
        Fill f = Fill::gradient(ColorRef::scheme(slot, k == 2 ? 70 : 0), ColorRef::scheme(slot, k == 0 ? 85 : k == 1 ? 50 : 95), k == 1 ? 0 : 90);
        if (k == 2) f.gradType = Fill::Radial;
        return f;
    }
    return Fill();
}

} // namespace jp
