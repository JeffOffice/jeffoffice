#pragma once
// The settings of the frame a paragraph is in (w:framePr of a .docx): read as typed values (office/wml/frameprops.h) from the paragraph's own properties and its style's, the
// object the layout sets a frame as, and the commands that set or take away the frame of paragraphs (one step of Undo, and a tracked change of the paragraph's properties when
// Track Changes is on).

#include "core/writedoc.h"
#include "flow/flowdocument.h"
#include "wml/frameprops.h"

#include <QTextBlock>
#include <QTextCursor>
#include <atomic>

namespace jp::write {

// Whether two objects are the same frame (what the layout reads of them).
bool sameFrameObject(const flow::FloatingObject &a, const flow::FloatingObject &b);

// How many times a paragraph's properties were looked into for a frame since the program began (a paragraph that has no frame element does not reach the expression).
std::atomic<qint64> &frameExpressionRuns();

// The frame element among a paragraph's own properties kept as written (the first one: a second in the same paragraph is not looked at); an empty one where there is none.
office::wml::FrameProps ownFrameOf(const QVector<office::wml::RawChild> &extra);

// What each paragraph style gives (its own and those of the styles it is based on, the nearer over the others), made once for a style.
struct StyleFrame {
    office::wml::FrameProps props;
    bool present = false;   // (some style of the chain has a frame, whatever it says)
};
using StyleFrames = QHash<QString, StyleFrame>;

// The frame a paragraph is in: its style's with its own over it, attribute by attribute. A paragraph of a style that sets a frame is in one whether or not it says so. `key` is what
// the settings come to (paragraphs next to one another with the same are one frame); empty for a paragraph that is in none.
office::wml::FrameProps frameOfParagraph(const office::wml::StyleSheet &sheet, const QString &styleId, const QVector<office::wml::RawChild> &direct, QByteArray *key, StyleFrames *styles);

// The object a frame is, from its settings: where it is set, how wide and tall, the room round it, and how the text goes round it.
flow::FloatingObject frameObjectOf(const office::wml::FrameProps &frame);

// The frame a paragraph says itself (not its style's), and the one it is in (as the layout sees it); empty where there is none.
office::wml::FrameProps ownFrameOf(const QTextBlock &block);
office::wml::FrameProps frameOf(const WriteDoc &doc, const QTextBlock &block);

// Makes the frame keys of the paragraphs from `first` to `last` (and of the framed paragraphs that go on from them) again from the settings the paragraphs have now: next paragraphs
// with the same settings are one frame, and a paragraph that is in none has none. For the commands that change paragraph properties of the body (a rejected or accepted change too).
// With `virtualFormats` (by paragraph number) the settings are those of the formats a command is about to give, and with `onlyCheck` nothing is changed: whether every frame could be made is
// told (false where the document has the most objects it can, kMostFlowObjects).
bool refreshFrameKeys(WriteDoc &doc, QTextBlock first, QTextBlock last, const QHash<int, QTextBlockFormat> *virtualFormats = nullptr, bool onlyCheck = false);

// Sets the settings `changes` says (all of them by default) of the frame of each paragraph the cursor has to those of `frame`, in each paragraph's own element (so that what the
// paragraph's element says besides, its unknown attributes, their order and quotes, stays); a paragraph that has no frame element gets one: all of `frame` when all of it is set, else `forUnframed` (when given) with the changes over it, else nothing (never a frame element that says nothing). A paragraph of a drop cap is left as it is (the Drop Cap command sets it). Where a paragraph's style gives a frame, only
// what differs from the style's is written on the paragraph. One step of Undo, and a change of the paragraphs' properties when Track Changes is on. Paragraphs in a table, kept as XML,
// locked, or not in the body (a header, a footer, a note, a text box, a comment) are left as they are. The paragraphs next to them that are in a frame with the same settings become part of
// it, and a frame that some of its paragraphs were taken from is two. False where nothing changed (also where the document has the most objects it can); `report` (when given) says what
// was not kept (a start tag that is not whole is made again from the settings, and the attributes this program does not know are left out).
bool setFrame(WriteDoc &doc, QTextCursor &c, const office::wml::FrameProps &frame, office::wml::FrameFields changes = office::wml::FrameAllFields, QString *report = nullptr,
              const office::wml::FrameProps *forUnframed = nullptr);
// Takes the frame away from the paragraphs the cursor has (their own: one that their style gives stays, and false is told for a paragraph that only has that); the same step and tracking. False
// where nothing changed.
bool removeFrame(WriteDoc &doc, QTextCursor &c);


// The paragraphs of the selection that a frame can be set on: those of the body's text, not in a table, kept as XML, or in the endnotes' words. Empty in a header, a footer, a note, a text
// box, or a comment, and where the selection has none that can have one.
QVector<QTextBlock> frameableBlocks(const WriteDoc &doc, const QTextCursor &c);
// What a paragraph that is made a frame with Insert Frame says: the text goes round it, it is as wide as half of the text column (`columnPoints`, held to what a frame keeps), it is at the left
// of the margin, and it has a little room round it. (A frame with no width is as wide as the column, so text could not go beside it.)
office::wml::FrameProps defaultFrame(double columnPoints);
// The width of the text column where the selection is, in points.
double frameColumnPoints(WriteDoc &doc, const QTextCursor &c);
// What the paragraphs say of frames: whether any is in none, any is in one, and whether one is a drop cap (which ends the look).
struct FrameLook {
    bool anyFramed = false, anyUnframed = false, anyDropCap = false;
};
FrameLook lookAtFrames(const WriteDoc &doc, const QVector<QTextBlock> &blocks);
// Makes a frame of the paragraphs the cursor has that are in none, as defaultFrame says; the paragraphs that are in a frame (their own or their style's) and the drop caps are left as they
// are. The same step and tracking as setFrame. False where nothing changed.
bool insertFrame(WriteDoc &doc, QTextCursor &c);

} // namespace jp::write
