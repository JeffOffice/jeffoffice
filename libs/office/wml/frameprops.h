#pragma once
// The settings of a frame, the old kind of box that paragraphs of a .docx can be in (the paragraph property w:framePr, section 17.3.1.11): its size, its place and what
// the place is measured from, its distance from the text, how the text goes round it, whether it is a drop cap, and whether it is locked to its anchor.
//
// Every attribute the format has is a typed field here. What the file says is kept besides: the element as read (`raw`) and each attribute as written (`written`), so that a
// frame nobody changed is written back byte for byte, and one that was changed keeps the attributes that were not (and the ones this program does not know).

#include <QByteArray>
#include <QHash>
#include <QString>
#include <optional>

namespace jp::office::wml {

// The most a size or a distance of a frame can be, in twentieths of a point (ten thousand points, what the layout allows): read values are brought within it.
constexpr double kMostFrameTwips = 200000.0;
// The most of an element that is looked at (the start of it, where the attributes are).
constexpr int kMostFrameElementBytes = 3000;
// The most a drop cap's lines can be (as the paragraphs' own drop caps allow).
constexpr int kMostFrameDropLines = 10;

struct FrameProps {
    enum class Rule { Unset, Auto, AtLeast, Exact, Other };
    enum class Anchor { Unset, Text, Margin, Page, Other };
    enum class XAlign { Unset, Left, Center, Right, Inside, Outside, Other };
    enum class YAlign { Unset, Inline, Top, Center, Bottom, Inside, Outside, Other };
    enum class Wrap { Unset, Auto, NotBeside, Around, Tight, Through, None, Other };
    enum class DropCap { Unset, None, Drop, Margin, Other };

    // twentieths of a point; empty when the attribute is missing or is not a number (the file's own text stays in `written`)
    std::optional<double> w, h, x, y, hSpace, vSpace;
    std::optional<int> lines;   // drop cap lines (w:lines)
    Rule hRule = Rule::Unset;
    Anchor hAnchor = Anchor::Unset, vAnchor = Anchor::Unset;
    XAlign xAlign = XAlign::Unset;
    YAlign yAlign = YAlign::Unset;
    Wrap wrap = Wrap::Unset;
    DropCap dropCap = DropCap::Unset;
    std::optional<bool> anchorLock;

    // What the file says: each attribute by its local name as written (the last of one that is repeated), and the element.
    QHash<QString, QString> written;
    QByteArray raw;

    // The frame an element says (its first `kMostFrameElementBytes`); an empty one for something that is not a w:framePr element (`isFrameElement`).
    static FrameProps read(const QByteArray &element);
    static bool isFrameElement(const QByteArray &element);
    // The frame that the attributes (by local name) make, as styles and paragraphs are put together.
    static FrameProps fromAttributes(const QHash<QString, QString> &attributes);
    // These settings over `base`: each attribute of this one that is written wins, the others are the base's.
    FrameProps over(const FrameProps &base) const;
    // What it comes to: equal for frames that are one when they are next to one another (the attributes as written, by name).
    QByteArray key() const;
    // The element: as read where the typed fields are as read, else the element with the changed attributes changed in it and the rest of it as it was.
    QByteArray xml() const;
    // True when the typed fields are those of the element it was read from.
    bool sameSettingsAs(const FrameProps &o) const;
    bool isDropCap() const { return dropCap != DropCap::Unset && dropCap != DropCap::None; }
};

} // namespace jp::office::wml
