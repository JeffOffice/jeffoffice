#pragma once
// What a drawing's text body says about how its words sit in the shape or text box (a:bodyPr): where they sit up and down, whether the shape shrinks them or grows to hold them, whether
// lines break at the sides, the room at the edges, and the columns. Read and changed once here for JeffCrunch and JeffWrite, so that one file's body reads the same in each; a value
// this program does not know, and every other part of the body, stays as the file had it.

#include <QByteArray>
#include <QDomElement>
#include <QMarginsF>

#include <functional>

namespace jp::office {

struct TextBodyOptions {
    // Best only means something to a program that has it (a text box's Best Fit): a file has no such value, and writing one gives the shrinking choice.
    enum class Fit { None, Shrink, Grow, Best };
    int anchor = 0;                                      // 0 top, 1 middle, 2 bottom
    Fit fit = Fit::None;
    bool wrap = true;
    QMarginsF insets = QMarginsF(7.2, 3.6, 7.2, 3.6);    // points: left, top, right, bottom
    int columns = 1;
    double columnSpacing = 0;                            // points
    // Not part of the body's element: what the Text Options box shows and returns for the programs that keep these elsewhere (a text box's direction: 0 across, 1 turned 90, 2 turned 270;
    // and a text box that centers the block of its words). The reading and writing here leave them alone.
    int direction = 0;
    bool centerBlock = false;
    // (the body's own parts: the direction and the centered block are not in it)
    bool operator==(const TextBodyOptions &o) const;
};

// The most columns a body has (the file format's own limit), and the most a margin or the space between columns is, in points.
constexpr int kMaxBodyColumns = 16;
constexpr double kMaxBodyLength = 1000;

// What the body element (a:bodyPr, or the drawing's own kind of it, matched by its local name) says; a missing value is the usual one.
TextBodyOptions readTextBodyOptions(const QDomElement &bodyPr);

// Makes the body say `want`: only the parts that differ from what it says now are written, so the rest of the body (a value this program doesn't know, a font scale, a warp) stays. `make`
// makes an element of the drawing's main namespace by its local name ("normAutofit") for the autofit choice. False when nothing changed.
bool applyTextBodyOptions(QDomElement &bodyPr, const TextBodyOptions &want, const std::function<QDomElement(const QString &)> &make);

// What the bytes of a body element say (the usual values when they can't be read).
TextBodyOptions readTextBodyOptionsFromXml(const QByteArray &element);

// The same for the bytes of a drawing's body element, from its start tag to its end tag (or the empty tag): the new bytes, or empty when the element can't be read or nothing changed.
// `autofitPrefix` is the prefix the drawing's main namespace has there ("a").
QByteArray applyTextBodyOptionsToXml(const QByteArray &element, const TextBodyOptions &want, const QByteArray &autofitPrefix = "a");

} // namespace jp::office
