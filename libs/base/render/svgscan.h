#pragma once

#include <QByteArray>
#include <QSize>

class QImageReader;

namespace jp::svg {

// The most an SVG may have, to be read by the toolkit's renderer at all (the renderer is also what the image reader reads an SVG by). The largest of 11,786 real drawings has
// 6,798 parts, 32 stops in a gradient, 187 stops in all, 243 gradients that take another's stops by a link, and 3,555 bytes of style sheets. What the renderer does with more
// takes time that grows faster than the file (32 seconds for a gradient of 90,000 stops, 2 for 90,000 rectangles, 4 for a style sheet of 20,000 rules) and cannot be stopped,
// so what is over is refused from a scan of the bytes.
constexpr int kMostParsedElements = 30000;
constexpr int kMostGradientStops = 1000;
constexpr int kMostStopsInAFile = 1000;
constexpr int kMostLinkedGradients = 1000;
constexpr qint64 kMostStyleBytes = 131072;
constexpr int kMostEntityDeclarations = 200;

// Whether the bytes of `svg` are within those limits, from one scan of them (UTF-16, UTF-32, and gzip are decoded first; an encoding the scan cannot walk is refused) that stops at the
// first limit passed and parses none of it as XML. `*steps` (when given) gets the parts looked at.
bool withinParseLimits(const QByteArray &svg, qint64 *steps = nullptr);
// False for bytes that are an SVG (as the image reader knows one) and over the limits; true for any other picture.
bool pictureReadable(const QByteArray &bytes);
// The same for a reader on a QBuffer (any other device holding an SVG is refused).
bool imageReaderMayRead(QImageReader &reader);
// The reader's size, or a null size for an SVG over the limits: use these in place of QImageReader::size wherever a person's picture may be an SVG.
QSize imageSizeOf(QImageReader &reader);
QSize imageSizeOf(const QByteArray &bytes);
// How many times a picture reader was refused an SVG over the limits (for the tests, which count what was refused, not how long anything took).
qint64 readsRefusedForTest();

} // namespace jp::svg
