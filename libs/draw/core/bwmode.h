#pragma once

#include <QImage>
#include <QString>

namespace jp {

// How an object is drawn in the Grayscale and Black and White views, and when printing in them: the values of the standard's black-and-white mode of a shape.
enum class BwMode { Auto, Color, Gray, LightGray, InverseGray, GrayWhite, BlackGray, BlackWhite, Black, White, Hidden };
constexpr int kBwModeCount = int(BwMode::Hidden) + 1;

// What a page is drawn in: its colors (nothing is converted), grays, or pure black and white.
enum class ColorView { Color, Gray, BlackWhite };

// The kinds of ink an object is drawn with, each of which a mode treats on its own.
enum class InkKind { Fill, Line, Text, Picture };
constexpr int kInkCount = int(InkKind::Picture) + 1;
constexpr unsigned inkBit(InkKind k) { return 1u << unsigned(k); }
constexpr unsigned kAllInk = 15;

// The name the file format gives the mode ("auto", "gray", "ltGray"...). A name that is not one is automatic.
QString bwModeName(BwMode m);
BwMode bwModeFromName(const QString &name);

// The gray level (0 black to 255 white) an ink of gray level `gray` is drawn at in `view` under `mode`; -1 for an ink that is not drawn. Color view: the gray itself.
int viewGray(ColorView view, BwMode mode, InkKind ink, int gray);
// Whether `mode` draws every kind of ink the same way in `view` (one pass over the object is enough).
bool bwModeIsUniform(ColorView view, BwMode mode);

// An image of one kind of ink (premultiplied, as drawn in color) with its colors turned to what `view` and `mode` make of them; the shape of the ink is kept (in Black and White
// the edge's see-through is taken to whole or none). Counts each call in convertedInkImages().
QImage convertInkImage(const QImage &in, ColorView view, BwMode mode, InkKind ink);
qint64 convertedInkImages();

} // namespace jp
