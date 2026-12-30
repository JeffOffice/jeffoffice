#pragma once
// What a workbook's styles part says about how cells look: the number formats (the custom codes by id, and the format each cell format shows its value with),
// the fonts, fills, and borders, the cell formats that join them with an alignment, the palette of indexed colors, and the colors of the workbook's theme (a
// color is often named, not given: "theme 4, a little lighter", "indexed 10"). Reading never looks at a cell: a cell's `style` is the place of its cell format.

#include <QHash>
#include <QLocale>
#include <QString>
#include <QVector>

#include <optional>

namespace jp::office::sheet {

// A color as the file names it. `rgb` is 0xRRGGBB (the alpha a file writes in front is dropped).
struct ColorSpec {
    enum class Kind : quint8 { None, Rgb, Theme, Indexed, Auto };
    Kind kind = Kind::None;
    quint32 rgb = 0;       // Rgb
    qint32 index = 0;      // Theme: 0 to 11 (light 1, dark 1, light 2, dark 2, the six accents, the two hyperlinks); Indexed: the palette's place
    double tint = 0;       // -1 (darker) to 1 (lighter), for a theme color
    bool isSet() const { return kind != Kind::None; }
    static ColorSpec fromRgb(quint32 rgb)
    {
        ColorSpec c;
        c.kind = Kind::Rgb;
        c.rgb = rgb & 0xFFFFFF;
        return c;
    }
    bool operator==(const ColorSpec &o) const
    {
        if (kind != o.kind) return false;
        switch (kind) {
        case Kind::Rgb: return rgb == o.rgb;
        case Kind::Theme: return index == o.index && tint == o.tint;
        case Kind::Indexed: return index == o.index;
        default: return true;
        }
    }
    bool operator!=(const ColorSpec &o) const { return !(*this == o); }
};

enum class Underline : quint8 { None, Single, Double, SingleAccounting, DoubleAccounting };

struct FontSpec {
    QString name;
    double size = 11;                // points
    bool bold = false, italic = false, strike = false;
    Underline underline = Underline::None;
    quint8 vertAlign = 0;            // 0 baseline, 1 superscript, 2 subscript
    ColorSpec color;
    // What the file says of the font besides: its family (the kind of face, -1 for none), character set (-1), and the scheme ("minor" and "major": the theme's own fonts), kept for writing it again.
    qint32 family = -1, charset = -1;
    QString scheme;
    bool operator==(const FontSpec &o) const
    {
        return name == o.name && size == o.size && bold == o.bold && italic == o.italic && strike == o.strike && underline == o.underline && vertAlign == o.vertAlign && color == o.color
               && family == o.family && charset == o.charset && scheme == o.scheme;
    }
    bool operator!=(const FontSpec &o) const { return !(*this == o); }
};

enum class PatternKind : quint8 {
    None, Solid, MediumGray, DarkGray, LightGray, DarkHorizontal, DarkVertical, DarkDown, DarkUp, DarkGrid, DarkTrellis,
    LightHorizontal, LightVertical, LightDown, LightUp, LightGrid, LightTrellis, Gray125, Gray0625
};

// One stop of a gradient fill: where it is along the gradient (0 to 1) and its color.
struct GradientStop {
    double position = 0;
    ColorSpec color;
    bool operator==(const GradientStop &o) const { return position == o.position && color == o.color; }
};

// The most stops a gradient is read with.
constexpr int kMaxGradientStops = 64;

struct FillSpec {
    PatternKind pattern = PatternKind::None;
    ColorSpec fg, bg;                // a solid fill shows fg; a pattern draws fg over bg
    bool gradient = false;           // a gradient fill: `stops` are its colors (when there are none, it is shown as a solid fill of fg)
    bool path = false;               // a gradient that runs outward from a rectangle (left, right, top, bottom: parts of the cell) rather than along a line at `degree`
    double degree = 0;               // the angle of a linear gradient, degrees clockwise from left to right
    double left = 0, right = 0, top = 0, bottom = 0;
    QVector<GradientStop> stops;
    bool operator==(const FillSpec &o) const
    {
        return pattern == o.pattern && fg == o.fg && bg == o.bg && gradient == o.gradient && path == o.path && degree == o.degree && left == o.left && right == o.right && top == o.top && bottom == o.bottom
               && stops == o.stops;
    }
    bool operator!=(const FillSpec &o) const { return !(*this == o); }
};

enum class BorderStyle : quint8 { None, Thin, Medium, Dashed, Dotted, Thick, Double, Hair, MediumDashed, DashDot, MediumDashDot, DashDotDot, MediumDashDotDot, SlantDashDot };

struct BorderSide {
    BorderStyle style = BorderStyle::None;
    ColorSpec color;
    bool operator==(const BorderSide &o) const { return style == o.style && (style == BorderStyle::None || color == o.color); }
    bool operator!=(const BorderSide &o) const { return !(*this == o); }
};

struct BorderSpec {
    BorderSide left, right, top, bottom, diagonal;
    bool diagonalUp = false, diagonalDown = false;
    bool operator==(const BorderSpec &o) const
    {
        return left == o.left && right == o.right && top == o.top && bottom == o.bottom && diagonal == o.diagonal && diagonalUp == o.diagonalUp && diagonalDown == o.diagonalDown;
    }
    bool operator!=(const BorderSpec &o) const { return !(*this == o); }
};

enum class HAlign : quint8 { General, Left, Center, Right, Fill, Justify, CenterContinuous, Distributed };
enum class VAlign : quint8 { Bottom, Center, Top, Justify, Distributed };

// A cell format (one `xf` of the cell formats): its number format, its font, fill, and border by place, and how the text sits in the cell.
// The most characters a font's name may have in a workbook the common spreadsheet program opens (it refuses a file with a longer one).
constexpr int kMaxFontNameFileChars = 31;

struct CellFormat {
    qint32 numFmtId = 0;
    quint32 font = 0, fill = 0, border = 0;
    HAlign horizontal = HAlign::General;
    VAlign vertical = VAlign::Bottom;
    bool wrap = false, shrink = false;
    quint8 indent = 0;
    quint8 rotation = 0;             // 0 to 90 turns the text up, 91 to 180 down (that many less 90), 255 sets it upright one letter under another
    bool locked = true;              // the cell is locked: on a protected sheet it can't be changed (every cell is, unless its format says it is not)
    bool formulaHidden = false;      // the cell's formula is not shown on a protected sheet
    quint8 readingOrder = 0;         // the direction of the text: 0 by what the text is, 1 left to right, 2 right to left
    bool quotePrefix = false;        // the cell holds a text that looks like something else (typed with a leading apostrophe)
    // The language the cell's text is checked in ("fr-FR", as the file wrote it; empty: the program's own, or the document's default where a file names one), and whether it is not checked at
    // all. A workbook of the OpenDocument form keeps them in the cell's style (fo:language and fo:country); one of the XML form keeps them in an extension of the format (see proofingext.h).
    // The old binary forms (.xls and .xlsb) have no place for either, so a copy in them leaves them out. Only a tag that names a language of the dictionaries is looked up (dict::match
    // reads "fr", "FR-fr", and "fr_FR" alike); the string itself is kept as it was written.
    QString language;
    bool noProof = false;
    quint32 xfId = 0;                // the named style the format follows (its place among the style formats, for a workbook of the XML form)
    // For a named style (a style format of the XML form): which parts of a cell's look it gives a cell it is applied to (kApply...); the file's `applyNumberFormat` and the others say it. Not part of what makes two formats equal.
    static constexpr quint8 kApplyNumberFormat = 1, kApplyFont = 2, kApplyFill = 4, kApplyBorder = 8, kApplyAlignment = 16, kApplyProtection = 32, kApplyAll = 63;
    quint8 applies = kApplyAll;
    // For a workbook of the old binary form, which keeps the formats of its named styles among the cell formats: the style format this one follows (its place in `formats`), and
    // whether this is the format of a named style (and not of cells).
    static constexpr quint32 kNoParent = 0xFFFFFFFF;
    quint32 parent = kNoParent;
    bool isStyle = false;
    bool operator==(const CellFormat &o) const
    {
        return numFmtId == o.numFmtId && font == o.font && fill == o.fill && border == o.border && horizontal == o.horizontal && vertical == o.vertical && wrap == o.wrap && shrink == o.shrink
               && indent == o.indent && rotation == o.rotation && locked == o.locked && formulaHidden == o.formulaHidden && readingOrder == o.readingOrder && quotePrefix == o.quotePrefix
               && xfId == o.xfId && parent == o.parent && isStyle == o.isStyle && language == o.language && noProof == o.noProof;
    }
    bool operator!=(const CellFormat &o) const { return !(*this == o); }
};

// A named cell style ("Normal", "Comma", "Heading 4"): the number of the built-in style it is (-1 for one a person named), the name, and the format that holds its look.
struct NamedStyle {
    QString name;
    qint32 builtin = -1;
    quint32 format = 0;
    quint8 level = 0;   // of an outline's row or column style (RowLevel_n, ColLevel_n): the level less one, `iLevel` in the file
};

// A named style of a workbook of the XML form: its name, the number of the built-in style it is (-1 for one a person named), and the place of its format among the style formats
// (`Styles::styleXfs`), which is what the cell formats that follow it name as their `xfId`.
struct CellStyleName {
    QString name;
    qint32 builtin = -1;
    quint32 xfId = 0;
    bool hidden = false;
    quint8 level = 0;   // of an outline's row or column style (RowLevel_n, ColLevel_n): the level less one, `iLevel` in the file
};

// What a formatting command changes in a cell format: each field that is set is put in, and the rest stays as the cell has it. The borders are changed side by side, so that a command
// for the outside of a block touches only the sides on its edge.
struct FormatChange {
    // the font
    std::optional<QString> fontName;
    std::optional<double> fontSize;
    std::optional<bool> bold, italic, strike;
    std::optional<Underline> underline;
    std::optional<quint8> vertAlign;
    std::optional<ColorSpec> fontColor;
    // the font's family (the kind of face) and scheme ("minor", "major", or empty), as a copy of a style of another workbook carries them
    std::optional<qint32> fontFamily;
    std::optional<QString> fontScheme;
    // the fill (the whole of it)
    std::optional<FillSpec> fill;
    // the borders, side by side
    std::optional<BorderSide> left, right, top, bottom, diagonal;
    std::optional<bool> diagonalUp, diagonalDown;
    // the number format, as a code
    std::optional<QString> numberFormat;
    // the alignment
    std::optional<HAlign> horizontal;
    std::optional<VAlign> vertical;
    std::optional<bool> wrap, shrink;
    std::optional<int> indent;
    std::optional<int> rotation;
    std::optional<int> readingOrder;
    // protection
    std::optional<bool> locked, formulaHidden;
    // the language of the text (a tag such as "fr-FR"; empty for the program's own) and "do not check spelling"
    std::optional<QString> language;
    std::optional<bool> noProof;
    // a named style (its place among `Styles::styleXfs`): the format takes the style's look and follows it
    std::optional<quint32> namedStyle;
    bool touchesFont() const { return fontName || fontSize || bold || italic || strike || underline || vertAlign || fontColor || fontFamily || fontScheme; }
    bool touchesBorder() const { return left || right || top || bottom || diagonal || diagonalUp || diagonalDown; }
};

// The colors of the theme in the order the styles name them by number: light 1, dark 1, light 2, dark 2, accent 1 to 6, hyperlink, followed hyperlink.
constexpr int kThemeColors = 12;
// A color (0xRRGGBB) with a tint, -1 (darker) to 1 (lighter): its lightness moved as a file's tint says (section 18.8.19 of the first part of the standard).
quint32 tintedRgb(quint32 rgb, double tint);

// A differential format (a `dxf`): what a rule of conditional formatting changes of a cell's look. Each part is set only if the format says it.
struct DifferentialFormat {
    std::optional<bool> bold, italic, strike;
    std::optional<Underline> underline;
    ColorSpec fontColor;
    bool hasFill = false;
    FillSpec fill;
    bool hasBorder = false;
    BorderSpec border;
    std::optional<QString> numberFormat;   // the code
    // The entry of the file's own `dxfs` this look was made from by a person's change of it (-1: none). Saving writes that entry again with only the parts the person changed put in, so that
    // what the model does not hold of it (a gradient, a font name or size, an alignment) stays as the file had it.
    qint32 baseEntry = -1;
    bool isEmpty() const { return !bold && !italic && !strike && !underline && !fontColor.isSet() && !hasFill && !hasBorder && !numberFormat; }
};

// Whether two differential formats look the same and are written the same: a plain fill (no pattern, or solid) is its one color wherever the format keeps it (the foreground or the background).
bool sameDifferentialLook(const DifferentialFormat &a, const DifferentialFormat &b);

enum class TablePart : quint8 {
    WholeTable, HeaderRow, TotalRow, FirstColumn, LastColumn, FirstRowStripe, SecondRowStripe, FirstColumnStripe, SecondColumnStripe,
    FirstHeaderCell, LastHeaderCell, FirstTotalCell, LastTotalCell, Count
};

// A table style the workbook defines (the file's `tableStyle`): the parts as the file names them, each the place of a differential format of the styles part.
struct CustomTableStyle {
    QString name;
    struct Part {
        TablePart part = TablePart::WholeTable;
        qint32 dxf = -1;
        int size = 1;
    };
    QVector<Part> parts;
};

struct Styles {
    QHash<int, QString> numFmts;    // the formats the file defines, by id
    QVector<qint32> cellXfs;        // the format id of each cell format, in order
    qint64 chars = 0;               // the characters of all the format codes
    QVector<FontSpec> fonts;
    QVector<FillSpec> fills;
    QVector<BorderSpec> borders;
    QVector<CellFormat> formats;    // each cell format whole, in order (as cellXfs)
    QVector<NamedStyle> namedStyles; // the named cell styles of a workbook of the older binary form (the XML form's are cellStyles)
    QVector<CellFormat> styleXfs;    // the formats of the named styles of the XML form (cellStyleXfs), in order
    QVector<CellStyleName> cellStyles; // and their names
    QVector<DifferentialFormat> dxfs;  // the differential formats conditional formatting uses, by place
    QVector<CustomTableStyle> tableStyles;   // the table styles the workbook defines (the built-in ones are not here: see tablestyle.h)
    QVector<quint32> indexed;       // the palette the file defines for indexed colors (0xRRGGBB); empty for the usual one
    quint32 theme[kThemeColors];    // the workbook's theme colors (0xRRGGBB), set when the workbook is opened; the usual ones until then
    QString majorFont, minorFont;   // the typefaces the workbook's theme gives headings and body text (its fonts that say "major" or "minor" mean these); empty when it has no theme

    Styles();

    // The id of the number format of a cell format (0, General, for one the file doesn't have).
    qint32 numFmtId(quint32 xf) const { return xf < quint32(cellXfs.size()) ? cellXfs[int(xf)] : 0; }
    // Its code: the file's own for an id it defines, else the built-in one of that id (calc/numfmt.h), else "General". The built-in dates 14 and 22 are the system's short date: they
    // are in the order of the locale given (the person's, when none is).
    QString formatCode(quint32 xf, const QLocale &locale) const;
    // As a file keeps it, the same for every person: the short date is "m/d/yyyy" (calc::builtinFormatCode), which a file that is opened shows in the order of the person's own short date.
    QString fileFormatCode(quint32 xf) const;
    // With the person's own short date, from jp::systemLocale() (any thread).
    QString formatCode(quint32 xf) const;

    // What is there for a cell format, a font, a fill, or a border by its place: the first of each (the default look) for a place the file doesn't have.
    const CellFormat &format(quint32 xf) const;
    const FontSpec &font(quint32 index) const;
    const FillSpec &fill(quint32 index) const;
    const BorderSpec &border(quint32 index) const;
    // The typeface a font is set in: the theme's heading or body font for one that belongs to the font scheme (its scheme says which); else its own name; else the first font's (the workbook's usual); else empty.
    QString fontNameOf(const FontSpec &font) const;

    // The color as 0xRRGGBB: a theme color with its tint, an indexed color through the palette, an RGB as it is. `automatic` is what the "automatic" color (and
    // an index that stands for the system's) is, and what a color that is not set is: the caller's own (text is dark, a border dark, a fill none).
    quint32 resolve(const ColorSpec &color, quint32 automatic) const;
    // The usual palette's color of an indexed place (0 to 63); 0 for any other.
    static quint32 defaultIndexed(int index);
};

} // namespace jp::office::sheet
