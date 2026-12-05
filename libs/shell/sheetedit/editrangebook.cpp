// The block of cells a copy took, as a small workbook of its own (sheet/rangebook.h): the values as they show with each cell's look, the widths of its columns, the heights of its rows, and its
// merged ranges. It is what a range is when it is put on a page as a worksheet object, so that the object shows what the range showed.
#include "sheetedit/editsession.h"

#include "sheet/rangebook.h"

#include <algorithm>

namespace jp::crunch {

using namespace jp::office::sheet;

namespace {

// A color as the color it shows, so that a workbook with another theme shows the same one.
ColorSpec shownColor(const Styles &styles, const ColorSpec &color, quint32 automatic)
{
    if (!color.isSet()) return color;
    return ColorSpec::fromRgb(styles.resolve(color, automatic));
}

} // namespace

RangeBook EditSession::rangeBookOf(const ClipData &clip) const
{
    RangeBook out;
    if (!m_book || !m_book->calc || !m_book->book || !clip.valid() || qint64(clip.rows) * qint64(clip.cols) > kMostRangeCells) return out;
    const Styles &styles = m_book->book->styles();
    const QLocale usual(QLocale::English, QLocale::UnitedStates);
    for (const ClipCell &cell : clip.cells) {
        const jp::calc::Value &value = cell.content.isFormula ? cell.shown : cell.content.value;
        RangeCell c;
        c.row = cell.dRow;
        c.col = quint16(cell.dCol);
        if (value.isNumber()) {
            c.kind = RangeCell::Kind::Number;
            c.number = value.number();
        } else if (value.isBool()) {
            c.kind = RangeCell::Kind::Bool;
            c.number = value.boolean() ? 1 : 0;
        } else if (value.isText()) {
            c.text = value.text();
        } else if (value.isError()) {
            c.text = jp::calc::errorKindText(value.errorKind());
        } else if (cell.content.style == 0) {
            continue;
        }
        if (cell.content.style != 0) {
            const CellFormat &format = styles.format(cell.content.style);
            c.styled = true;
            c.format = format;
            c.font = styles.font(format.font);
            c.font.color = shownColor(styles, c.font.color, 0x000000);
            c.font.name = styles.fontNameOf(c.font);
            c.font.scheme.clear();
            c.fill = styles.fill(format.fill);
            c.fill.fg = shownColor(styles, c.fill.fg, 0xFFFFFF);
            c.fill.bg = shownColor(styles, c.fill.bg, 0xFFFFFF);
            for (GradientStop &stop : c.fill.stops) stop.color = shownColor(styles, stop.color, 0xFFFFFF);
            c.border = styles.border(format.border);
            for (BorderSide *side : {&c.border.left, &c.border.right, &c.border.top, &c.border.bottom, &c.border.diagonal}) side->color = shownColor(styles, side->color, 0x000000);
            c.numberFormat = cell.formatCode.isEmpty() ? styles.formatCode(cell.content.style, usual) : cell.formatCode;
        }
        out.cells.push_back(std::move(c));
    }
    out.merges = clip.merges;
    out.columnWidths.assign(clip.columnWidths.begin(), clip.columnWidths.end());
    // (the heights of the rows the copy holds, each as the sheet has it: a row that shows its usual height has none of its own)
    out.rowHeights.assign(clip.rows, -1.0);
    const std::vector<RowSpec> specs = m_book->calc->rowSpecsIn(clip.sheet, clip.source.row1, clip.sourceRow(clip.rows - 1));
    for (quint32 r = 0; r < clip.rows; ++r) {
        const quint32 sourceRow = clip.sourceRow(r);
        for (const RowSpec &spec : specs)
            if (spec.row == sourceRow && spec.customHeight && spec.height >= 0) out.rowHeights[r] = spec.height;
    }
    return out;
}

} // namespace jp::crunch
