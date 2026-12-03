#pragma once

#include <QHash>
#include <QImage>
#include <QPaintDevice>
#include <QPaintEngine>
#include <QPainter>
#include <QPoint>
#include <QString>
#include <functional>
#include <memory>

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

// The gray level (0 black to 255 white) an ink of gray level `gray` is drawn at in `view` under `mode`; -1 for an ink that is not drawn. Color view: the gray itself. In Black and White
// view: blackWhiteTone() on a white page with no fill of the object's own.
int viewGray(ColorView view, BwMode mode, InkKind ink, int gray);
// Black and White view: the tone (0 black, 255 white; -1 not drawn) of one point of an ink of gray level `gray`. `behind` is the tone already on the page at that point, and `own`
// the tone the object's own fill has there (-1 when it has none). The table, row by row (the fill and the picture follow the gray; a line or text follows what is behind it and is
// never lost against it):
//                    fill                    picture       line and text (`behind` contrast, or the mode's own tone)
//   Automatic, Gray  black below 128         black < 128   the tone opposite to behind
//   Light Gray       the same (middle of its range)         the same       the same as Automatic
//   Inverse Gray     black from 128          opposite      the same as Automatic
//   Gray w/ White    white                   as Automatic  black
//   Black w/ Gray    white (no gray to show; black text stays readable) as Automatic  black
//   Black w/ White   white                   as Automatic  black
//   Black            black                   black         black
//   White            white                   white         white
//   Do Not Show      not drawn
// A line or text whose mode names its own tone (not "opposite to behind") that would come out the tone of its object's own fill takes the opposite tone. A gradient fill is made
// one color first (its average), so a fill is one tone.
int blackWhiteTone(BwMode mode, InkKind ink, int gray, int behind, int own);
// Whether `mode` draws every kind of ink the same way in `view` (one pass over the object is enough).
bool bwModeIsUniform(ColorView view, BwMode mode);

// What an ink is drawn over, for Black and White view: `behind` the tones of the page so far (Format_Grayscale8, the device's pixels), `at` where the ink's image starts in it, and `own`
// the converted fill of the same object (the same size as the ink's image; null for none).
struct InkUnder {
    const QImage *behind = nullptr;
    QPoint at;
    const QImage *own = nullptr;
};

// An image of one kind of ink (premultiplied, as drawn in color) with its colors turned to what `view` and `mode` make of them; the shape of the ink is kept (in Black and White
// the edge's see-through is taken to whole or none). `patterned`: in Black and White, grays make dot patterns instead of being cut at the middle (the picture of a chart, where light
// series would be lost). Counts each call in convertedInkImages().
QImage convertInkImage(const QImage &in, ColorView view, BwMode mode, InkKind ink, const InkUnder *under = nullptr, bool patterned = false);
qint64 convertedInkImages();

// The colors of drawing made what `view`, `mode`, and `ink` say, point by point, so that what is drawn as vectors stays vectors.
QColor convertInkColor(const QColor &c, ColorView view, BwMode mode, InkKind ink);

// Pictures converted for one job, each once (kept by the picture's identity, the view, the mode, and the ink).
class InkImageCache {
public:
    QImage get(const QImage &in, ColorView view, BwMode mode, InkKind ink);
private:
    QHash<quint64, QImage> m_images;
    qint64 m_bytes = 0;
};

// A paint device that passes everything painted on it to `target` with every color (pen, brush, gradient stops, text, pictures) made what `view`, `mode`, and `ink` say: shapes stay
// shapes and text stays text.
class InkMapDevice : public QPaintDevice {
public:
    InkMapDevice(QPainter *target, ColorView view, BwMode mode, InkKind ink, InkImageCache *cache);
    ~InkMapDevice() override;
    QPaintEngine *paintEngine() const override;
protected:
    int metric(PaintDeviceMetric m) const override;
private:
    std::unique_ptr<QPaintEngine> m_engine;
    QPainter *m_target;
};

} // namespace jp
