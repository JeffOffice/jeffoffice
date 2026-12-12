#pragma once
// Design > Themes, Colors, and Fonts: the document's theme (the twelve colors, the heading and body fonts, and the effect styles of its theme part) changed as one step of the history. The runs and styles
// that take their color from a theme slot are recolored, so one change restyles the whole document (the body, the headers and footers, the notes, and the drawings); the text that follows the
// theme's fonts follows the new ones. Theme colors that a person set by hand to a plain color are left as they are.

#include "core/writedoc.h"
#include "office/themelib.h"

namespace jp::write {

// The theme part the document keeps, as it is (a theme with the part's own xml); an empty theme (no xml) where the document has none.
office::Theme documentTheme(const WriteDoc &doc);
// Whether the document has a theme part that can change (a file with none can't take one here).
bool canChangeTheme(const WriteDoc &doc);

// A theme color with a tint or shade (two hex digits each, as the file writes them), by the rule real files follow (ECMA-376 Part 1 sections 17.2.1 and 17.3.2.6; the details and the measurement are in themeops.cpp).
QColor tintedThemeColor(const QColor &base, const QString &tint, const QString &shade);
// The two hex digits a tint or shade keeping `percentKept` percent of the color is written with.
QString themeTintHex(int percentKept);
// tintedThemeColor for a picker's swatch (percents of white or black mixed in): the ColorScheme::shade of the font color's palette, so the swatch is the color saved and drawn.
QColor pickerThemeShade(const QColor &base, int lighten, int darken);
// The color a name of the theme (as w:themeColor writes it: "text1", "accent2", "hyperlink") has in the document's theme with a tint or shade (two hex digits each, as w:themeTint and
// w:themeShade write them, ECMA-376 Part 1 section 17.3.2.6); false where the document has no theme or the name is none of its colors.
bool themeColorOf(const WriteDoc &doc, const QString &name, const QString &tint, const QString &shade, QColor *out);

// Each one step that Undo takes back; false (nothing changed) where the document has no theme, or the theme already is so. `*couldNot` is set when the theme part has no place for the
// colors or fonts (so nothing was changed, and the person should be told).
bool applyThemeColors(WriteDoc &doc, const office::ThemeColors &colors, bool *couldNot = nullptr);
bool applyThemeFonts(WriteDoc &doc, const office::ThemeFonts &fonts, bool *couldNot = nullptr);
// The theme's effect styles (the looks shapes with a theme style take); shapes that name them are drawn again.
bool applyThemeEffects(WriteDoc &doc, const office::ThemeEffects &effects, bool *couldNot = nullptr);
// The whole theme: its colors, fonts, and the part's effect styles (a theme file's, or the one the document had when it was opened, for Reset).
bool applyTheme(WriteDoc &doc, const office::Theme &theme);

} // namespace jp::write
