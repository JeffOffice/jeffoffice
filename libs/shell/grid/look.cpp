#include "grid/look.h"

#include <algorithm>
#include <cmath>

namespace jp::grid {

using jp::office::sheet::ColorSpec;
using jp::office::sheet::Styles;

namespace {

QRgb opaque(quint32 rgb) { return 0xFF000000u | (rgb & 0xFFFFFF); }

LineLook lineOf(const Styles &s, const jp::office::sheet::BorderSide &side)
{
    LineLook l;
    l.style = side.style;
    l.color = opaque(s.resolve(side.color, 0x000000));
    return l;
}

} // namespace

double digitWidthFactor(const QString &family)
{
    const QString n = family.toLower();
    auto has = [&](const char *part) { return n.contains(QLatin1String(part)); };
    if (has("calibri") || has("carlito")) return 0.507;
    if (has("verdana")) return 0.636;
    if (has("tahoma")) return 0.546;
    if (has("courier") || has("mono")) return 0.6;
    if (has("consolas")) return 0.55;
    if (has("arial") || has("helvetica") || has("liberation sans") || has("arimo")) return 0.556;
    if (has("times") || has("liberation serif") || has("tinos")) return 0.5;
    return 0.55;
}

LookTable::LookTable(const Styles *styles) : m_styles(styles) {}

void LookTable::setStyles(const Styles *styles)
{
    m_styles = styles;
    m_looks.clear();
    m_derived.clear();
    m_fontIdOfFont.clear();
}

void LookTable::trim() const
{
    if (m_looks.size() > kMaxHeld || m_derived.size() > kMaxHeld) {
        m_looks.clear();
        m_derived.clear();
    }
}

quint32 LookTable::fontIdOfSignature(const CellLook &l) const
{
    const std::string signature = l.family.toStdString() + '|' + std::to_string(l.pointSize) + '|' + char('0' + l.bold) + char('0' + l.italic) + char('0' + l.strike) + char('0' + int(l.underline)) +
                                  char('0' + l.vertAlign);
    const auto it = m_fontIds.find(signature);
    if (it != m_fontIds.end()) return it->second;
    const quint32 id = quint32(m_fontIds.size());
    m_fontIds.emplace(signature, id);
    return id;
}

const CellLook &LookTable::derived(quint32 xf, int key, const jp::office::sheet::DifferentialFormat &d) const
{
    const quint64 id = (quint64(quint32(key)) << 32) | xf;
    const auto found = m_derived.find(id);
    if (found != m_derived.end()) return *found->second;
    CellLook l = look(xf);
    if (m_styles) {
        const Styles &s = *m_styles;
        if (d.bold) l.bold = *d.bold;
        if (d.italic) l.italic = *d.italic;
        if (d.strike) l.strike = *d.strike;
        if (d.underline) l.underline = *d.underline;
        if (d.fontColor.isSet()) l.textColor = opaque(s.resolve(d.fontColor, 0x000000));
        if (d.hasFill) {
            // a differential fill keeps its color in the background color (the foreground one, when it names one, is of a pattern)
            const jp::office::sheet::FillSpec &f = d.fill;
            if (f.pattern == PatternKind::None || f.pattern == PatternKind::Solid) {
                const jp::office::sheet::ColorSpec &c = f.bg.isSet() ? f.bg : f.fg;
                if (c.isSet()) {
                    l.pattern = PatternKind::Solid;
                    l.fg = opaque(s.resolve(c, 0xFFFFFF));
                    l.bg = l.fg;
                }
            } else {
                l.pattern = f.pattern;
                l.fg = opaque(s.resolve(f.fg, 0x000000));
                l.bg = opaque(s.resolve(f.bg, 0xFFFFFF));
            }
        }
        if (d.hasBorder) {
            auto side = [&](LineLook *to, const jp::office::sheet::BorderSide &from) {
                if (from.style != BorderStyle::None) *to = lineOf(s, from);
            };
            side(&l.left, d.border.left);
            side(&l.right, d.border.right);
            side(&l.top, d.border.top);
            side(&l.bottom, d.border.bottom);
        }
        if (d.numberFormat) {
            l.format = jp::calc::NumberFormat(*d.numberFormat);
            l.hasFormat = !l.format.isGeneral();
        }
        l.fontId = fontIdOfSignature(l);
    }
    return *m_derived.emplace(id, std::make_unique<CellLook>(std::move(l))).first->second;
}

int LookTable::maxDigitWidth() const
{
    if (!m_styles || m_styles->fonts.isEmpty()) return 7;
    const jp::office::sheet::FontSpec &f = m_styles->fonts[0];
    const double em = f.size * 96.0 / 72.0;
    // (a first font with no name is the one a workbook made without styles is given by its first format: it measures as the usual, as the workbook did before)
    if (f.name.isEmpty() && f.scheme.isEmpty()) return int(std::min(64L, std::max(3L, std::lround(em * 0.507))));
    return int(std::min(64L, std::max(3L, std::lround(em * digitWidthFactor(f.name)))));
}

const CellLook &LookTable::look(quint32 xf) const
{
    auto it = m_looks.find(xf);
    if (it == m_looks.end()) {
        ++m_made;
        it = m_looks.emplace(xf, std::make_unique<CellLook>(make(xf))).first;
    }
    return *it->second;
}

quint32 LookTable::fontIdOf(quint32 fontIndex, const CellLook &l) const
{
    // (a font is looked up by its place in the styles: its signature, which holds its name, is built once for each font and not for each look. A place past the fonts the file has is
    // the default font, as Styles::font says, and has the one place after them: the table is as long as the file's fonts are, whatever number a cell format names.)
    fontIndex = std::min<quint32>(fontIndex, m_styles ? quint32(m_styles->fonts.size()) : 0u);
    if (fontIndex < m_fontIdOfFont.size() && m_fontIdOfFont[fontIndex] >= 0) return quint32(m_fontIdOfFont[fontIndex]);
    ++m_signaturesMade;
    const std::string signature = l.family.toStdString() + '|' + std::to_string(l.pointSize) + '|' + char('0' + l.bold) + char('0' + l.italic) + char('0' + l.strike) +
                                  char('0' + int(l.underline)) + char('0' + l.vertAlign);
    quint32 id;
    const auto it = m_fontIds.find(signature);
    if (it != m_fontIds.end()) {
        id = it->second;
    } else {
        id = quint32(m_fontIds.size());
        m_fontIds.emplace(signature, id);
    }
    if (fontIndex >= m_fontIdOfFont.size()) m_fontIdOfFont.resize(size_t(fontIndex) + 1, -1);
    m_fontIdOfFont[fontIndex] = id;
    return id;
}

CellLook LookTable::make(quint32 xf) const
{
    CellLook l;
    if (!m_styles) return l;
    const Styles &s = *m_styles;
    const jp::office::sheet::CellFormat &f = s.format(xf);
    const jp::office::sheet::FontSpec &font = s.font(f.font);
    l.family = font.scheme.isEmpty() ? font.name : s.fontNameOf(font);   // (a font of the font scheme is set in the theme's heading or body font)
    l.pointSize = font.size;
    l.bold = font.bold;
    l.italic = font.italic;
    l.strike = font.strike;
    l.underline = font.underline;
    l.vertAlign = font.vertAlign;
    l.textColor = opaque(s.resolve(font.color, 0x000000));
    l.fontId = fontIdOf(f.font, l);
    const jp::office::sheet::FillSpec &fill = s.fill(f.fill);
    if (fill.pattern == PatternKind::Solid && !fill.fg.isSet()) {
        l.pattern = PatternKind::None;   // (a solid fill that names no color is not drawn)
    } else {
        l.pattern = fill.pattern;
        l.fg = opaque(s.resolve(fill.fg, 0x000000));
        l.bg = opaque(s.resolve(fill.bg, 0xFFFFFF));
        if (fill.gradient && fill.stops.size() >= 2) {
            auto g = std::make_shared<GradientLook>();
            g->path = fill.path;
            g->degree = fill.degree;
            g->left = fill.left;
            g->right = fill.right;
            g->top = fill.top;
            g->bottom = fill.bottom;
            for (const jp::office::sheet::GradientStop &stop : fill.stops) g->stops.push_back({stop.position, opaque(s.resolve(stop.color, 0x000000))});
            l.pattern = PatternKind::Solid;
            l.fg = g->stops.front().second;
            l.gradient = g;
        }
    }
    const jp::office::sheet::BorderSpec &b = s.border(f.border);
    l.left = lineOf(s, b.left);
    l.right = lineOf(s, b.right);
    l.top = lineOf(s, b.top);
    l.bottom = lineOf(s, b.bottom);
    l.diagonal = lineOf(s, b.diagonal);
    l.diagonalUp = b.diagonalUp;
    l.diagonalDown = b.diagonalDown;
    l.horizontal = f.horizontal;
    l.vertical = f.vertical;
    l.wrap = f.wrap;
    l.shrink = f.shrink;
    l.indent = f.indent;
    l.rotation = f.rotation;
    l.readingOrder = f.readingOrder;
    l.format = jp::calc::NumberFormat(s.formatCode(xf));
    l.hasFormat = !l.format.isGeneral();
    return l;
}

} // namespace jp::grid
