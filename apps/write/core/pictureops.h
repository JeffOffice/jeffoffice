#pragma once
// Pictures in the text: Insert Picture (from a file's bytes, or an image from the clipboard), and what is done to a picture once it is there: its size, how the text goes round it
// (in line with the text, square, tight, above and below, behind or in front of the text), its place, and its alt text. A picture is a character of the story that holds the
// drawing element of its run as XML; every command writes that element again and gives the character the form the pages show, in one change of the character's format, so each is
// one step that undoes and the file saved says what the pages show. Only pictures that are one plain drawing (a picture in line, or one anchored) can be changed; any other
// (a picture of the older drawing format, a group) is kept as it is.

#include "core/blipeffect.h"
#include "core/chartimport.h"
#include "core/picturestyles.h"
#include "core/style.h"
#include "core/wrapoutline.h"
#include "core/writedoc.h"
#include "ole/embedobj.h"
#include "sheet/chartops.h"

#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QMarginsF>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QTransform>
#include <QStringList>
#include <QVector>
#include <QPolygonF>
#include <QTextCursor>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace jp {
enum class PictureKept;   // (app/picturetools.h)
}

namespace jp::write {

enum class PictureWrap { Inline, Square, Tight, TopAndBottom, BehindText, InFrontOfText };
// Where the text goes beside a square or tight wrap: on both sides of the picture, only to its left or its right, or on the larger side.
enum class PictureWrapSide { Both, Left, Right, Largest };
// Where a floating picture goes among the floating pictures of the story (their layers: the ones behind the text, then the ones in front of it): to the very front or back of its
// layer, or one step forward or backward, which past the end of the layer takes it behind (or in front of) the text.
enum class PictureOrder { BringToFront, SendToBack, BringForward, SendBackward };

// What a drawn object of the text is: a picture, a shape of the drawing format (a rectangle, an arrow, a star, and the rest), a text box, a line, a chart, or a diagram.
enum class DrawnKind { Picture, Shape, TextBox, Line, Chart, Diagram };

// The most bytes of a picture's file that are taken, the most pixels it may hold, and the longest side; and the least and most a picture is made, in points, on a side.
constexpr qint64 kMostPictureBytes = qint64(48) << 20;
constexpr qint64 kMostPicturePixels = 40000000;
constexpr int kMostPictureSide = 30000;
constexpr double kLeastPictureSize = 2, kMostPictureSize = 2000;
// How far a picture may be moved from where its place is measured, in points.
constexpr double kMostPictureOffset = 5000;
// The longest alt text kept.
constexpr int kMostAltTextLength = 2000;

enum class PictureResult {
    Ok,
    Unreadable,    // the bytes are no picture the program can read
    TooLarge,      // more bytes, pixels, or a longer side than the limits above
    External,      // an SVG that refers to anything outside itself
    Refused,       // not where a picture can go (a header, a footer, a note, a kept element), or the document holds the most pictures and objects it can show
};

// The most bytes of an SVG file, and the most the pictures of a document come to together.
constexpr qint64 kMostSvgBytes = qint64(4) << 20;

// The bytes of a picture file, read no further than a picture may be: only a regular file is read (a pipe, a device, and a directory are not), and one longer than kMostPictureBytes is
// TooLarge and read no further. Unreadable for a file that can't be read.
PictureResult readPictureFile(const QString &path, QByteArray *bytes);
// A size held to kLeastPictureSize and kMostPictureSize on both sides together, so that its ratio stays what it was.
void clampKeepingRatio(double *width, double *height);
// The drawing with the id of its wp:docPr changed.
QByteArray withDrawingId(const QByteArray &raw, int id);
// Alt text as it is kept: no character XML refuses, whole pairs of surrogates kept and lone ones dropped, at most kMostAltTextLength characters (a pair is not cut).
QString cleanAltText(const QString &text);

// What a picture of the text is.
struct PictureInfo {
    bool valid = false;        // the character is a picture
    bool editable = false;     // the program can change it (see above)
    bool floating = false;
    bool keptModel = false;    // the picture kept beside a 3-D model: the box (size, place, wrap, layer, words) is the model's too; its crop, colors, and file are not changed
    PictureWrap wrap = PictureWrap::Inline;
    PictureWrapSide wrapSide = PictureWrapSide::Both;
    double distTop = 0, distBottom = 0, distLeft = 0, distRight = 0;   // the room the wrapping text leaves, in points
    QPolygonF wrapOutline;          // the outline a tight wrap follows, as shares of the picture's frame (empty: the frame itself)
    double width = 0, height = 0;   // points
    double left = 0, top = 0;       // a picture set at a place: from where it is measured (points)
    bool placeIsOffset = false;     // `left` and `top` are offsets (else the picture is aligned, and they are 0)
    QString alt;
    bool decorative = false;   // marked as adding nothing a screen reader should read
    DrawnKind kind = DrawnKind::Picture;
    // A shape's own look (as it is drawn: a style's theme colors worked out): its preset's name, the fill and the line (the color, as RRGGBB, is empty when there is none), the
    // weight of the line in points, how it is dashed (the drawing format's name), and how far it is turned, in degrees.
    QString preset;
    QString fillColor, lineColor, lineDash;
    double lineWeight = 0, rotation = 0;
    bool arrowStart = false, arrowEnd = false;   // a line with a head at its start or at its end
    double lineTransparency = 0;                  // how see-through the outline's color is, 0 to 1
    Qt::PenCapStyle lineCap = Qt::FlatCap;
    Qt::PenJoinStyle lineJoin = Qt::MiterJoin;
    int lineCompound = 0;                         // the shared drawing model's Stroke::Compound: single, double, thick thin, thin thick, triple
    double fillTransparency = 0;                  // how see-through the solid fill is, 0 to 1
    bool flipH = false, flipV = false;   // mirrored across (left to right) or down (top to bottom)
    bool wordsUpright = false;           // the shape's body says upright: a flip never turns its words
    // The library preset whose text rectangle holds a shape's words, and its adjustments (empty for a shape with an outline of its own and for anything that is no shape).
    QString textRoomPreset;
    QVector<double> textRoomAdj;
    // A picture's cut edges as shares of the whole picture, its border, and its brightness and contrast (each from -1 to 1), and whether it is shown in gray.
    double cropLeft = 0, cropTop = 0, cropRight = 0, cropBottom = 0;
    bool grayscale = false, blackWhite = false;
    double brightness = 0, contrast = 0;
    QVector<BlipEffect> filters;   // the picture filters it has (core/picturefx.h; the file keeps the finished picture beside the settings), in order
    // The shape a picture is cut to (a preset name; "rect" for none), where a floating object is aligned ("left", "center", "right", "inside", "outside" across; "top", "center",
    // "bottom" down; empty when it is set by an offset), and a shape's gradient fill (the two end colors as RRGGBB, and the angle in degrees; empty colors for none).
    QString cropShape = QStringLiteral("rect");
    QString alignAcross, alignDown;
    bool alignedToPage = false;
    QString gradientFrom, gradientTo;
    double gradientAngle = 0;
    bool pictureFill = false;   // a shape filled with a picture
    QJsonObject barcode;        // a barcode of Insert > Barcode: the settings its marker holds (empty for any other picture)
    bool svg = false;           // a graphic: the picture is an SVG (kept with a PNG beside it for the programs that can't draw one)
};

// The layout Set as Default Layout keeps for the pictures put in afterward: the kind of wrap, the side the text goes on, and the room round the picture in points. It is the program's
// (one setting, not the document's); where none was kept, a picture goes in line, as it always did.
struct PictureWrapDefault {
    PictureWrap wrap = PictureWrap::Inline;
    PictureWrapSide side = PictureWrapSide::Both;
    double top = 0, bottom = 0, left = 0, right = 0;
    bool operator==(const PictureWrapDefault &o) const { return wrap == o.wrap && side == o.side && top == o.top && bottom == o.bottom && left == o.left && right == o.right; }
};
PictureWrapDefault pictureWrapDefault();
void setPictureWrapDefault(const PictureWrapDefault &layout);
// The wrap, side, and room of a picture, as a layout to keep.
PictureWrapDefault pictureWrapDefaultOf(const PictureInfo &info);

// The picture at a place of the story (the character just after `position`); `valid` is false for any other character.
PictureInfo pictureAt(const WriteDoc &doc, const QTextDocument *story, int position);
// The character format of the character just after `position`.
QTextCharFormat charFormatAt(const QTextDocument *story, int position);
// Whether the character just after `position` is a picture (a quick test for the pages).
bool isPictureAt(const QTextDocument *story, int position);
// Whether it is a drawn object of any kind (a picture, a shape, a text box, a line): one drawing of the drawing format, which pictureAt describes and the changes below make.
bool isDrawnObjectAt(const QTextDocument *story, int position);

// A picture from the bytes of a picture file (PNG, JPEG, GIF, BMP, and TIFF are kept as they are; any other form the program can read is kept as PNG) at the cursor, in place of a
// selection, as one step that undoes. It is made as large as the picture asks (96 pixels to the inch) but no wider than the column or taller than the page's text. `name` is the file's
// name (the picture's name in the file); `alt` its alt text.
PictureResult insertPicture(WriteDoc &doc, QTextCursor &c, const QByteArray &bytes, const QString &name = QString(), PictureWrap wrap = PictureWrap::Inline, const QString &alt = QString(), const PictureWrapDefault *layout = nullptr);
// An online picture (Insert > Online Pictures): in line at the cursor like a picture of a file, with `title` as its alt text and, when `credit` is not empty, a paragraph under it with the
// credit line, in small italic letters; one step that undoes. The caret is left after the credit, and the picture is at the place the cursor was.
PictureResult insertOnlinePicture(WriteDoc &doc, QTextCursor &c, const QByteArray &bytes, const QString &title, const QString &credit);
// The same for an image (from the clipboard), kept as PNG.
PictureResult insertPictureImage(WriteDoc &doc, QTextCursor &c, const QImage &image, PictureWrap wrap = PictureWrap::Inline, const PictureWrapDefault *layout = nullptr);
// The same in two steps, for one image put in at many places (Replace with the clipboard's picture): the image kept as PNG once, then put in at each place.
struct PreparedImage {
    std::shared_ptr<const void> data;
};
PictureResult prepareImage(const QImage &image, PreparedImage *out);
PictureResult insertPreparedImage(WriteDoc &doc, QTextCursor &c, const PreparedImage &image, PictureWrap wrap = PictureWrap::Inline, const PictureWrapDefault *layout = nullptr);

// Changes to the picture at `position` of the body text; each is one step, and false (nothing done) when the character is no picture that can be changed or the change would
// make no difference. Sizes are in points and held to the least and most above.
bool setPictureSize(WriteDoc &doc, int position, double width, double height);
// The size and the place (the picture's top left corner on the page) in one step; with no place, only the size; with no size (0), only the place. `raiseTop` (points, with no place given): a
// floating object set by an offset has its top edge that much higher (lower, if negative) as the size changes, kept on the page.
bool setPictureBox(WriteDoc &doc, int position, double width, double height, const std::optional<QPointF> &pageTopLeft, bool keepGlue = false, double raiseTop = 0);
// Where the top edge of a floating object of the body text is on its page, in points from the page's top (none when the object is not set at a place on a page).
std::optional<double> pictureTopOnPage(WriteDoc &doc, int position);
bool setPictureWrap(WriteDoc &doc, int position, PictureWrap wrap);
// Where the text goes beside a square or tight wrap (a picture in line, behind, or in front of the text has no side: false). One step; false when it makes no difference.
bool setPictureWrapSide(WriteDoc &doc, int position, PictureWrapSide side);
// The room the wrapping text leaves round the picture, each at most kMostWrapDistance points. One step; false when it makes no difference or a value is not usable.
using jp::kMostWrapDistance;
bool setPictureWrapDistances(WriteDoc &doc, int position, double top, double bottom, double left, double right);
// The outline a tight wrap follows (shares of the picture's frame; see core/wrapoutline.h for what is kept: at most kMostWrapPoints, none outside the reach). A square wrap becomes a
// tight one; an empty outline gives the frame back. One step; false when it makes no difference.
bool setPictureWrapOutline(WriteDoc &doc, int position, const QPolygonF &outline);
// The kinds of drawn object whose wrap has an outline to edit (Edit Wrap Points): a picture, a shape, and a text box.
inline bool hasWrapPoints(DrawnKind kind) { return kind == DrawnKind::Picture || kind == DrawnKind::Shape || kind == DrawnKind::TextBox; }
// The outline Edit Wrap Points starts from: the picture's own if it has one, else the frame's corners and the middles of its sides.
QPolygonF startingWrapOutline(const PictureInfo &info);
// The same where the picture's own outline is the frame: the outline of what it shows (core/wrapfit.h), so that Edit Wrap Points starts from what a Tight wrap follows.
QPolygonF startingWrapOutline(const WriteDoc &doc, int position, const PictureInfo &info);
// Moves the floating picture at `position` in the layers as `order` says, as one step that undoes (the pictures it passes are given heights to keep their order). False where it does
// not move (an inline picture, or one already there); `canOrderPicture` says whether it would.
bool setPictureOrder(WriteDoc &doc, int position, PictureOrder order);
bool canOrderPicture(WriteDoc &doc, int position, PictureOrder order);
bool setPictureAltText(WriteDoc &doc, int position, const QString &alt);
// ---- Position (the Position tab of Size and Position)

// Where a floating object is set, as its file words it. Across and down alike: what the place is measured from, then either a word (empty for none) or an offset in points.
// Across: `hFrom` is "margin", "page", "column", or "character" (another a file names, such as "leftMargin", is kept as it is); `hAlign` is "left", "center", "right", "inside", or "outside".
// Down: `vFrom` is "margin", "page", "paragraph", or "line"; `vAlign` is "top", "center", "bottom", "inside", or "outside". The three switches are the file's anchor flags.
struct PicturePosition {
    QString hFrom = QStringLiteral("column"), hAlign, vFrom = QStringLiteral("paragraph"), vAlign;
    double hOffset = 0, vOffset = 0;
    // An axis the file words in a way this struct cannot hold (an offset as a share of the page, say) is read as "as in the file": its other fields are only what could be told, and
    // setPicturePosition leaves it as the file has it while this stays true. Whoever picks a word or an offset for it sets it false.
    bool hAsInFile = false, vAsInFile = false;
    bool lockAnchor = false, allowOverlap = true, layoutInCell = true;
    // The object goes where its paragraph or line goes when the text moves (it is measured from one of them); one measured from the page or the margins stays on the page.
    bool movesWithText() const { return vFrom == QLatin1String("paragraph") || vFrom == QLatin1String("line"); }
};
// The position of the floating object at `position` of `story`; false for an object in line, or what is no object that can be changed.
bool picturePositionAt(const WriteDoc &doc, const QTextDocument *story, int position, PicturePosition *out);
// Sets all of it as one step. An axis left as it was is not written again (its file form stays). False when nothing changes, the object is in line, or it can't be changed.
bool setPicturePosition(WriteDoc &doc, int position, const PicturePosition &place);


// ---- Insert > Barcode

// A barcode (core/barcodeitem.h makes it from `settings`) at the cursor, in place of a selection, as a floating picture (square wrap, at the paragraph) of its own size, as one step
// that undoes. It is kept as an SVG with a PNG beside it, as other programs show a picture, and the marker with its settings (office/barcodemarker.h) is in the drawing's properties.
// Unreadable for settings that are no barcode the encoder draws.
PictureResult insertBarcode(WriteDoc &doc, QTextCursor &c, const QJsonObject &settings);
// The same in the line, as a character of the text (a merge makes one for each record's value, at the place the field was).
PictureResult insertBarcodeInline(WriteDoc &doc, QTextCursor &c, const QJsonObject &settings);
// The barcode at `position` made from other settings, in the same place and at the same width, as one step; false (nothing done) where the character is no barcode or the settings are none.
bool changeBarcode(WriteDoc &doc, int position, const QJsonObject &settings);

// ---- The Selection Pane's objects

// A floating drawn object of the body text (a picture, shape, text box, line, chart, or diagram that is set at a place), as the Selection Pane lists it.
struct FloatingObject {
    int position = 0;
    QString name;              // its own name (wp:docPr's name), empty when it has none
    bool hidden = false;       // wp:docPr's hidden: the object stays in the document and is not drawn
    bool behind = false;       // in the layer behind the text
    bool floating = true;      // set at a place (else in line with the text: it has no layer, and cannot be moved in the order)
};
// The drawn objects in order: the floating ones, the one in front first (the layer in front of the text from its highest to its lowest, then the layer behind it), and then those in line with the text.
QVector<FloatingObject> floatingObjects(WriteDoc &doc);
// Names the object (empty takes its name away) and hides or shows it, each one step; false where nothing changes. Hiding is saved as the file format's own mark, so other programs keep it.
bool setObjectName(WriteDoc &doc, int position, const QString &name);
bool setObjectHidden(WriteDoc &doc, int position, bool hidden);
// Hides or shows every floating object, as one step.
bool setAllObjectsHidden(WriteDoc &doc, bool hidden);
// Moves the floating object `by` places in the list floatingObjects gives (negative: toward the front), as one step however far it goes; a place past the front layer is behind the text. False for an object in line.
bool moveFloatingObject(WriteDoc &doc, int position, int by);
// For the tests: how many times the story was scanned for its drawings, how many drawings those scans read, and how many drawings were written again (all since the program began).
qint64 drawingScansForTest();
qint64 drawingsParsedForTest();
qint64 mergeShapesReadForTest();   // how many drawings a merge check looked into (since the program began)
qint64 drawingsWrittenForTest();
// Mark as Decorative: the picture is marked as adding nothing to the page's meaning, and its description is taken off; off, the mark goes.
bool setPictureDecorative(WriteDoc &doc, int position, bool decorative);
// Sets a picture at a place on the page, measured from its top left corner (points): it becomes one that is set at a place (square, if it was in line).
// (A connector that is glued lets go when moved or sized by hand, unless `keepGlue` says it moves with the shapes it is glued to.)
bool setPicturePlace(WriteDoc &doc, int position, double pageX, double pageY, bool keepGlue = false);
// Moves an inline picture to another place in the text (`to`, a position outside the picture): one step.
bool movePictureInText(WriteDoc &doc, int position, int to);

// ---- Picture adjustments

enum class PictureRecolor { None, Grayscale, BlackAndWhite };
// Cuts the picture's edges: each a share of the whole picture (0 up to just under 1; a negative one leaves room round the picture), the pair on a side kept under 0.98. The frame
// changes with the cut so that the picture keeps its scale, as the other edits do. One step; false when it makes no difference or the shares are not usable.
bool setPictureCrop(WriteDoc &doc, int position, double left, double top, double right, double bottom);
// How bright and how contrasting the picture is drawn, each from -1 to 1 (0 is as it is).
bool setPictureCorrections(WriteDoc &doc, int position, double brightness, double contrast);
bool setPictureRecolor(WriteDoc &doc, int position, PictureRecolor recolor);
// The picture filters (sharpen and soften, color temperature, the artistic effects; core/picturefx.h): the blip becomes the finished picture and an extension of ours keeps the settings and the
// original, so that they can be changed or taken off (Reset Picture does). `filters` are all the picture is to have (none takes them off); one step. False where nothing changes, the picture is a graphic, a
// barcode, or a linked picture, or the pictures of the document are as large together as one may be (doc.pictureNotice says so).
bool setPictureFilters(WriteDoc &doc, int position, const QVector<BlipEffect> &filters);
// The picture the filters of the one at `position` are worked from (its original, or the picture itself where it has none), and the key that names it for blipAdjusted; null for what has no filters to give.
QImage pictureOriginalAt(const WriteDoc &doc, int position, QString *key);
// The picture at `position` as its file has it, whole (the cut is not taken off of it), for what is drawn over a crop; null for what is no picture of pixels (a graphic, a linked picture).
QImage pictureWholeImageAt(const WriteDoc &doc, int position);
// Takes off the cut, the corrections, the recolor, the border, the shape it is cut to, and the effects: the picture as it came in, at the scale it has (so its frame grows by what the cut took off).
bool resetPicture(WriteDoc &doc, int position);
// Reset Picture & Size: the same, and the picture is the size it has in its file (96 pixels to the inch, held to the sizes a picture may be), the frame growing or shrinking at its corner.
bool resetPictureAndSize(WriteDoc &doc, int position);
// Picture Styles: the picture takes the look of style `style` of the shared gallery (core/picturestyles.h: the shape it is cut to, its border, and its effects), as one step. Its size, place,
// cut, and colors stay. False for no picture that can be changed, or a style that is none, or one the picture already has.
bool setPictureStyle(WriteDoc &doc, int position, int style);
// Picture Effects: `change` sets the picture's effects (a shadow, reflection, glow, soft edges, a bevel, and a turn in space, as the shared drawing engine has them) from what they are; one step.
// The effects the picture's file holds that the engine has no setting for stay. False when `change` makes no difference or the object is no picture.
bool setPictureEffects(WriteDoc &doc, int position, const std::function<void(Effects &)> &change);
// Another picture in the place of this one, with the same place, wrap, alt text, colors, border, shape, and effects; of the old one's proportions it keeps its size and cut, any other has no cut and the frame keeps its width and takes its proportions. The result is as insertPicture's.
PictureResult changePictureFile(WriteDoc &doc, int position, const QByteArray &bytes);
// ---- SVG graphics (the Graphics Format tab)

// The most shapes Convert to Shape makes from one graphic; a graphic with more is refused with a note.
constexpr int kMostGraphicShapes = 10000;
// How deep the groups of an SVG may nest for its colors to be changed (a deeper one is refused); Convert to Shape reads no deeper than the shared reader does, and says what it left out.
constexpr int kMostGraphicNesting = 32;
// Whether an SVG may be drawn as a graphic (as the vetting of graphics and the page's own look at an SVG's cost say); a file's SVG that is not is not drawn (its PNG is). Kept by bytes.
bool graphicDrawable(const QByteArray &svg);
// How many of the document's graphics take more to draw than a drawing may, at the size a page is printed (about 2,400 pixels on a graphic's long side): each prints as a gray box.
int graphicsTooComplexToDraw(const WriteDoc &doc);
// The SVG of the graphic at `position` (empty for any other object).
QByteArray graphicSvgAt(const WriteDoc &doc, int position);
// The graphic at `position` drawn small (240 pixels on its longer side, in the shape of its frame) on a clear ground, for the tiles of the Graphics Styles gallery; null for any other object.
QImage graphicSample(const WriteDoc &doc, int position);
// Another SVG in the place of the graphic at `position`: the frame (its size and place) stays, the new graphic is drawn in it, and a PNG made of it goes beside it for the programs that
// can't draw one. One step. Refused (with a note in doc.pictureNotice) for an SVG that reaches outside itself or is too large; Unreadable where it can't be drawn.
PictureResult changeGraphic(WriteDoc &doc, int position, const QByteArray &svg);
// The colors of a graphic: each part of the drawing's fills (and its lines) is `Keep`, one color, or none. The SVG is written again with them, and the PNG beside it is drawn again.
struct GraphicColors {
    enum Mode { Keep, Color, None };
    Mode fill = Keep, outline = Keep;
    QColor fillColor, outlineColor;
};
bool setGraphicColors(WriteDoc &doc, int position, const GraphicColors &colors);
// The SVG with the colors put in (empty where it can't be: too large, too deep, or not an SVG). A fill that was taken off, or a line that was not there, is kept in the file so that a later
// color is put back where it was.
QByteArray svgWithColors(const QByteArray &svg, const GraphicColors &colors);
enum class GraphicConvert { Done, NotGraphic, Nothing, TooMany, Outside, Refused };
struct GraphicConversion {
    GraphicConvert result = GraphicConvert::Refused;
    int shapes = 0;        // how many shapes the graphic became
    bool partial = false;  // the graphic held text or pictures, which are left out
};
// Convert to Shape: the graphic at `position` becomes a group of drawing shapes (one shape of the drawing format for each part of the drawing, with its fill and line; clip paths cut the
// shapes they cover), or one shape where the drawing is a single part, in the same frame (place, size, turn, and alt text stay). One step. Past kMostGraphicShapes it is refused.
GraphicConversion convertGraphicToShapes(WriteDoc &doc, int position);
// The places of the body text's pictures (a picture that is a picture of the file: not a shape, a text box, a chart, or a group), in the order of the text.
QVector<int> picturePositions(const WriteDoc &doc);
// Compress Pictures: each picture at `positions` is made no more detailed than `ppi` pixels to the inch of the size it is shown at, and kept only when that makes it smaller; with
// `deleteCropped`, the parts a picture is cut away from are taken out of the file's picture and the cut is gone, the frame and what shows staying as they were. All is one step that
// undoes. The picture's own file part is let go of at save when nothing else names it. Returns the bytes saved (0 when nothing was smaller; no step is made then).
qint64 compressPictures(WriteDoc &doc, double ppi, const QVector<int> &positions, bool deleteCropped);
// The same for every picture of the document, wherever it is (the body, headers, footers, notes, table cells, text boxes, groups, and fills: the places Inspect looks in; one step). The pictures
// in comments are kept as the file has them and are left as they are.
// `left`, when given, is how many pictures of the whole package (every part) were not made smaller: those in places Compress Pictures does not change, and those that would not be smaller.
qint64 compressAllPictures(WriteDoc &doc, double ppi, bool deleteCropped, int *left = nullptr);
// How many pictures in the document's comments (kept as the file has them, not read into the document) have what the row `kind` is about (an effect with its original, a crop): Inspect cannot
// change them, and says so.
int keptPicturesInComments(const WriteDoc &doc, jp::PictureKept kind);
// The pictures that fill a shape and hold an original (FilterOriginals) or cropped pixels (CroppedAreas): the page draws a fill whole, so the rows leave them as they are.
int keptPicturesInFills(WriteDoc &doc, jp::PictureKept kind);
// The same, walked from the package side: every picture reference of every part of the saved package (headers, notes, comments, drawings, bullets, and any other part with pictures) that holds
// an original under an effect or a crop and that nothing above visited or told. `older` is how many of them are in the older drawing markup (a v:imagedata with a crop), which is never changed;
// the return is the rest, whose place is not known. Both are 0 when nothing is left.
int keptPicturesElsewhere(WriteDoc &doc, jp::PictureKept kind, int *older = nullptr);

// What Inspect finds in the pictures of the whole document (the body, headers, footers, notes, table cells, text boxes, groups, and fills; the rows of libs/page/app/picturetools.h): the originals kept under picture filters, and the parts of pictures cropped out of sight. The count
// is of pictures; `notChanged` and `leftAsIs` (when given) are what the row tells it leaves: drawings, linked pictures, and ones too large to look through, and crops that another picture shows more of.
// The removal makes each picture keep only what shows, as a picture of its own, and the page looks the same (a cropped picture keeps its size and place, with the rest of its picture cleared); one
// step. RemovedBackgrounds is not a kind of this program (it has no Remove Background).
int keptPictureParts(WriteDoc &doc, jp::PictureKept kind, int *notChanged = nullptr, int *leftAsIs = nullptr);
int removeKeptPictureParts(WriteDoc &doc, jp::PictureKept kind);

// ---- Shapes and text boxes

// How a new shape looks: a fill (none when empty) and a line (none when its weight is 0), as RRGGBB, with the line's weight in points and its dash (the drawing format's name:
// solid, dash, sysDot, and the rest).
struct ShapeLook {
    QString fill = QStringLiteral("3B78B8"), line = QStringLiteral("27547F"), dash = QStringLiteral("solid");
    double weight = 1.5;
};
// The names of the shapes Insert offers (the drawing format's preset names), in the groups of the gallery.
struct ShapeGroup {
    QString name;
    QStringList presets;
};
const QVector<ShapeGroup> &shapeGallery();
// A shape of this kind (a preset name from shapeGallery) at the cursor, in place of a selection, set at the cursor with the text going round it (or as `wrap` says), as one step
// that undoes. `size` (points; empty for the usual) is held to the least and most a picture's is. Refused outside the body text. A line or an arrow is as wide as `size` and
// as high as it says (0 for a flat one).
PictureResult insertShape(WriteDoc &doc, QTextCursor &c, const QString &preset, const QSizeF &size = QSizeF(), const ShapeLook &look = ShapeLook(), PictureWrap wrap = PictureWrap::Square);
// A shape drawn by dragging from one point of the page to another (points): the two corners it is made between (a rectangle's, put in order), or, for a line, its two ends; with
// `keepProportions` (Shift) a shape is as wide as it is tall and a line goes along a multiple of 45 degrees. A drag of less than 4 points either way gives the shape's usual size from `from`.
std::pair<QPointF, QPointF> shapeDragEnds(const QString &preset, const QPointF &from, const QPointF &to, bool keepProportions);
// The shape put in at the cursor, set at the place shapeDragEnds gives (on the page of its paragraph), floating in front of the text unless `wrap` says another way, as one step that undoes.
PictureResult insertShapeAt(WriteDoc &doc, QTextCursor &c, const QString &preset, const QPointF &from, const QPointF &to, bool keepProportions = false, PictureWrap wrap = PictureWrap::InFrontOfText);
// For the tests: while on, setting a shape's place after insertShapeAt put it in fails, to see that the shape is taken out again.
void failShapePlaceForTests(bool on);

// An icon of the shared set (a name of jp::iconCatalog, such as "heart") at the cursor, in place of a selection: one shape, `size` points square (an inch at first) and drawn in the color
// scheme's main color, whose lines thicken and thin when its size is changed (setPictureSize, setPictureBox). It is a shape of the drawing format like any other (saved to `.docx` and `.odt`
// and read again), set at the cursor with the text going round it (or as `wrap` says), and one step that undoes. Unreadable for a name that is no icon; Refused as for a shape.
PictureResult insertIcon(WriteDoc &doc, QTextCursor &c, const QString &name, double size = 72, PictureWrap wrap = PictureWrap::Square);

// A text box design: how it looks and what it holds at first (paragraphs of a size, a style, and a color of their own).
struct TextBoxDesign {
    QString id;                 // a short name that does not change ("simple", "sidebar", "quote")
    QString name;               // as shown
    QSizeF size{216, 72};
    ShapeLook look;
    PictureWrap wrap = PictureWrap::Square;
    QMarginsF insets{7.2, 3.6, 7.2, 3.6};
    // The text: each paragraph's words, its size in points, whether it is italic or bold, its color, and how it is aligned (left, center, right).
    struct Paragraph {
        QString text;
        double size = 11;
        bool bold = false, italic = false;
        QString color;
        QString align = QStringLiteral("left");
    };
    QVector<Paragraph> paragraphs;
    // Where the text sits in the box: top, center, or bottom.
    QString anchor = QStringLiteral("t");
    bool vertical = false;      // the text runs top to bottom
};
const QVector<TextBoxDesign> &textBoxDesigns();
// A text box of the design at the cursor, one step that undoes (PictureResult as above); a design of the simple kind with `design.paragraphs` empty holds one empty paragraph.
PictureResult insertTextBox(WriteDoc &doc, QTextCursor &c, const TextBoxDesign &design);
// Linked text boxes (the words of the first box go on in each box that follows it): whether the box at `from` can be followed by the one at `to` (an empty box that is in no chain, and the
// first is the end of its chain), makes it so (one step), whether a box is in a chain and whether another follows it, and Break Link: the boxes after this one become boxes of their own, empty
// (one step; false if none follows).
bool canLinkTextBoxFrom(const WriteDoc &doc, int position);   // a text box that a box can follow: it is in no chain, or is the last of one
bool canLinkTextBoxes(const WriteDoc &doc, int from, int to);
PictureResult linkTextBoxes(WriteDoc &doc, int from, int to);
bool isLinkedTextBox(const WriteDoc &doc, int position);
bool hasLinkedTextBoxAfter(const WriteDoc &doc, int position);
bool unlinkTextBox(WriteDoc &doc, int position);
// Text boxes pasted or duplicated into the text (the drawings between the places `from` and `to`) are given chain numbers of their own, so that a pasted chain is a chain of its own and does not
// take the members of the one it was copied from, and a pasted member whose first box was not pasted with it is a box of its own. Part of the edit that pasted them.
void renumberPastedTextBoxChains(WriteDoc &doc, int from, int to);
// The words of a text box, a paragraph each, or none when what it holds is more than words (a table, a picture, a field, a list): then it can't be edited as words.
std::optional<QStringList> textBoxText(const WriteDoc &doc, int position, const QTextDocument *in = nullptr);
// Puts these paragraphs in the text box: each has the first paragraph's alignment and the first run's look. False when the box holds more than words, or the words are already so.
bool setTextBoxText(WriteDoc &doc, int position, const QStringList &paragraphs);
// The words of a text box or shape as a story to be typed in (with every look the words have: the runs' fonts, sizes, colors, and the paragraphs' alignments and lists), or none for an object
// that takes no words (a picture, a line, a group, text art). A shape with no text box yet has an empty story, its words centered as a shape's are. Written back with setTextBoxStory: one step
// that undoes (false when the words are as they were, or are past the limits).
// (`tooBig`, if given, says a box refused for holding more paragraphs than the editor takes; `refused`, a story that is not put in for want of room or for a reason the document gave: the person is told.)
// `whole`: every paragraph is in the story, the deleted ones too (for settling the box's tracked changes).
// `in`: the story the box's object is in, when it is not the text (a note, or another box's words).
// `notSearched`: the sum of what in the drawing the story leaves out, as NotSearched... below (a group's text, a box whose words go on in another, a table in the box).
enum TextBoxNotSearched { NotSearchedGroup = 1, NotSearchedLinked = 2, NotSearchedTable = 4 };
std::unique_ptr<QTextDocument> textBoxStory(WriteDoc &doc, int position, bool *tooBig = nullptr, bool whole = false, const QTextDocument *in = nullptr, int *notSearched = nullptr);
// `changed`, if given, says for each paragraph of the story whether its words were changed: the paragraphs that were not stay as the file wrote them (their bookmarks, revision marks, and content
// controls), when the box has as many paragraphs as the story.
// `in`: the story the box's object is in, when it is not the text (a header or a footer).
// `typing`: the words are being typed (or the edit ends), so a shape that fits its words grows away from where they are anchored (see fitTextBoxToWords).
bool setTextBoxStory(WriteDoc &doc, int position, QTextDocument *story, bool *refused = nullptr, const QVector<bool> *changed = nullptr, QTextDocument *in = nullptr, bool typing = false);
// How the object sets its words: where they sit up and down ("t", "ctr", or "b"), whether the lines break at its width, whether they shrink to fit, and the room kept round them, in points.
struct TextBoxLook {
    QString anchor = QStringLiteral("t");
    bool wrap = true, autofit = false;
    bool grows = false;   // "resize shape to fit text": the shape is as tall as its words (turned words: as wide)
    QMarginsF insets = QMarginsF(7.2, 3.6, 7.2, 3.6);
    int columns = 1;          // the words in columns, and the space between them in points
    double columnGap = 0;
};
TextBoxLook textBoxLook(const WriteDoc &doc, int position, const QTextDocument *in = nullptr);

// The yellow handles of a shape (a rounded rectangle's corner, an arrow's head, a star's points, a callout's tail): each is the number of the adjustment it sets and where it sits, in points
// from the frame's top left corner (before the turn). None for a shape with no adjustments, a shape that is flipped, a picture, or any other object.
struct ShapeHandle {
    int index = 0;
    QPointF at;
};
QVector<ShapeHandle> shapeAdjustHandles(const WriteDoc &doc, int position);
// Moves handle `index` to `at` (the frame's own points, before the turn; the handle stays inside what it may reach), written as the shape's adjustment values; one step. False where there is
// no such handle or it does not move.
bool setShapeAdjustment(WriteDoc &doc, int position, int index, const QPointF &at);

// Edit Points: the points of a shape's outline, in the frame's points from its top left corner (before the turn): the corners of a freeform, or the points a preset's outline is drawn through (a
// curve's point is where it ends). Empty for anything that is not a shape with one outline, a shape that is flipped, or one with more than 2,000 points.
QVector<QPointF> shapePoints(const WriteDoc &doc, int position);
// Why Edit Points is not offered for the shape at a place (a shape drawn in more than one part, a flipped one, or one with too many points), or empty when it is or the object is no shape. The
// caps: a drawing of more than 256 KB is never parsed for its points or handles, and a shape of more than 2,000 points is not offered Edit Points.
QString editPointsProblem(const WriteDoc &doc, int position);
// How many times a drawing was parsed for its handles or points; the tests count these.
quint64 shapeParseCount();
// Whether the shape's outline is already a freeform's (a file's custom geometry, or one Edit Points made).
bool isFreeformShape(const WriteDoc &doc, int position);
// Moves point `index` to `to` (its curve handles with it); a preset becomes a freeform with the first change. Delete takes a point away (a shape keeps at least three); Insert puts a point on the
// outline nearest `near`, within `tolerance` points of it, and `inserted` gets its number. Each is one step; false where nothing is done.
bool moveShapePoint(WriteDoc &doc, int position, int index, const QPointF &to);
bool deleteShapePoint(WriteDoc &doc, int position, int index);
bool insertShapePoint(WriteDoc &doc, int position, const QPointF &near, double tolerance, int *inserted = nullptr);

// The effects a shape or text box has: a shadow, a glow, a reflection, soft edges, and a bevel, each put in without taking away the others (and the shape's other 3-D settings stay); None takes off
// these five. One step each; false where nothing changes or the object is no shape. shapeEffectAt gives the first it finds.
enum class ShapeEffect { None, Shadow, Glow, Reflection, SoftEdges, Bevel };
ShapeEffect shapeEffectAt(const WriteDoc &doc, int position);
// Whether the shape has that effect (it may have several: setShapeEffect puts one in and leaves the others).
bool shapeHasEffect(const WriteDoc &doc, int position, ShapeEffect effect);
bool setShapeEffect(WriteDoc &doc, int position, ShapeEffect effect);
// Shape Effects (the shared menu): `change` sets the shape's or text box's effects (a shadow, reflection, glow, soft edges, a bevel, and a turn in space, as the shared drawing engine has them)
// from what they are, as setPictureEffects does for a picture; one step. The effects the file holds that the engine has no setting for stay. False when `change` makes no difference or the object is no shape.
bool setShapeEffects(WriteDoc &doc, int position, const std::function<void(Effects &)> &change);
// A look of the Shape Styles gallery (libs/draw's shapeStylePreset: row 0 to 5, color slot 0 to 5) for the shape: its fill, its line (a double one is a compound line), and the shadow the
// look carries; in a document with a theme its colors are colors of the theme (they follow it when it changes), else the colors they come to. The shape's other effects stay. False for what is not a shape, or a look it already has.
bool setShapeStyle(WriteDoc &doc, int position, int row, int slot);
// A color of the theme made lighter or darker as a look is written in a drawing (the color's lightness scaled by lumMod and moved by lumOff): the ColorScheme::shade of the gallery's colors, so a
// tile shows the color the shape is drawn in.
QColor shapeLookShade(const QColor &base, int lighten, int darken);
// The colors a look has in this document now: the document's scheme, in a document with a theme the colors of the theme as it is (a theme changed since the file was opened is in them) and with
// shapeLookShade.
ColorScheme shapeLookColors(const WriteDoc &doc);
// The look for each of the objects at these places, as one step; a picture, chart, or other object that is no shape is left as it is.
bool setShapeStyles(WriteDoc &doc, const QVector<int> &positions, int row, int slot);
// Distribute: the floating objects at these places (each with its rectangle on the page, in points) are spread so that the gaps between them across (or down) are the same, the first and last
// where they are; at least three; one step. False where there are fewer, or the gaps are the same already.
bool distributeObjects(WriteDoc &doc, const QVector<std::pair<int, QRectF>> &objects, bool horizontal);

// Changes to the look of the shape or text box at `position`, each one step; false when it is no such object or the change makes no difference. A fill or a line given as empty
// is none; `weight` is in points (held to 0.25 to 100), and `dash` the drawing format's name for how the line is dashed.
bool setShapeFill(WriteDoc &doc, int position, const QString &rgb);
bool setShapeLine(WriteDoc &doc, int position, const QString &rgb, double weight, const QString &dash);
// Arrowheads on a line, an arrow, or a connector: at its start, at its end, both, or neither (an end that already has a head keeps its kind). One step.
bool setShapeLineEnds(WriteDoc &doc, int position, bool atStart, bool atEnd);
// The outline of a shape (not a shape with no outline) with the transparency of its color (0 to 1; a gradient line is refused), its cap, its join, or its compound type (the shared drawing model's
// Stroke::Compound, 0 to 4) set; all else the line has stays. Each is one step.
bool setShapeLineTransparency(WriteDoc &doc, int position, double transparency);
bool setShapeLineCap(WriteDoc &doc, int position, Qt::PenCapStyle cap);
bool setShapeLineJoin(WriteDoc &doc, int position, Qt::PenJoinStyle join);
bool setShapeLineCompound(WriteDoc &doc, int position, int compound);
// How see-through a shape's solid fill is, from 0 (solid) to 1: the alpha of the fill's color. A shape with no fill, or a gradient or picture fill, is refused. One step.
bool setShapeFillTransparency(WriteDoc &doc, int position, double transparency);
// Fills the shape or text box with a picture (the bytes of a picture file, as insertPicture takes them), stretched over it; one step. Refused for any other object.
PictureResult setShapePictureFill(WriteDoc &doc, int position, const QByteArray &bytes);
// Turns the object to this many degrees clockwise (any number: it is held to 0 up to 360).
bool setShapeRotation(WriteDoc &doc, int position, double degrees);
// Mirrors the object (a picture, shape, text box, or group) left to right, or top to bottom: one step; the same again puts it back. False for a chart or where the object has no frame to flip.
bool flipObject(WriteDoc &doc, int position, bool horizontal);
// The number the file gives the drawn object at `position` (it stays with the object through edits, and a part keeps it when its group is taken apart; 0 for none), and where the objects
// with these numbers are now (-1 for one that is gone, and for all of them where two objects have the same number): Regroup puts back the parts of the group last taken apart.
int objectIdAt(const WriteDoc &doc, int position);
QVector<int> objectPositionsOfIds(WriteDoc &doc, const QVector<int> &ids);
// Fills the shape with a gradient from one color to the other (RRGGBB), along an angle in degrees (0 across, from left to right, 90 down); one step.
bool setShapeGradient(WriteDoc &doc, int position, const QString &from, const QString &to, double angle);
// Cuts the picture to a shape of the gallery (its preset name; "rect" takes the cut off); the picture's frame and size stay. One step.
bool setPictureCropShape(WriteDoc &doc, int position, const QString &preset);
// Aspect Ratio: the part of the picture that shows is cut, from its middle, to the shape width : height, and the frame shrinks with it so that the picture keeps its scale. One step;
// false when it makes no difference or nothing would be left.
bool setPictureCropAspect(WriteDoc &doc, int position, double width, double height);
// Fill (the frame stays and the picture covers all of it, cut evenly on the sides that reach past it) and Fit (the whole picture shows in the frame, with room round it, or the frame
// shrinks to its shape where the room would be more than the picture's own size). One step; false when it makes no difference or the picture's size can't be read.
bool setPictureCropFill(WriteDoc &doc, int position, bool fill);
// Where a floating object is lined up: across to the left, middle, or right, or down to the top, middle, or bottom, of the margins or the page (the other direction is kept). An object
// that is in line with the text becomes a floating one (in front of the text).
enum class ObjectAlign { Left, Center, Right, Top, Middle, Bottom };
bool alignObject(WriteDoc &doc, int position, ObjectAlign align, bool toPage);
// Another shape of the gallery in its place, its size and look kept.
bool setShapePreset(WriteDoc &doc, int position, const QString &preset);

// ---- Connectors

// A connector of this kind (straightConnector1, bentConnector3, or curvedConnector3) from the object at `from` to the one at `to`, each where `fromRect` and `toRect` say (points, on the
// page), glued: it runs between the nearest connection sites of the two (an ellipse has eight, any other shape four) and is saved with the file format's connection elements, so that
// other programs keep it joined too. One step that undoes; `position` gets its place in the text. Refused for a line, a chart, an object in line with the text, or the same object twice.
PictureResult connectObjects(WriteDoc &doc, int from, const QRectF &fromRect, int to, const QRectF &toRect, const QString &preset = QStringLiteral("straightConnector1"), int *position = nullptr);
// The objects at these places (each with its new rectangle, in points on the page) have moved or changed size: every connector glued to one of them runs again between the sites it was
// glued to. `rectOf` gives the rectangle of any other object (false when it has none). One step; how many connectors changed.
int rerouteConnectors(WriteDoc &doc, const QVector<std::pair<int, QRectF>> &moved, const std::function<bool(int, QRectF *)> &rectOf);
// Whether the object at `position` is a connector that is glued to something.
bool isConnectorGlued(const WriteDoc &doc, int position);

// ---- Text Art

// Words bent into a shape (a wave, an arch, a circle, and the rest), set in letters with a fill and an outline of their own, as a text box of the drawing format that names the warp.
// `styleId` is one of the styles of the shared Text Art gallery (the plain one when empty or unknown); `warp` is one of the shared text art transforms (its style's own when empty).
struct TextArtSpec {
    QString text;     // a line a paragraph
    QString styleId;
    QString warp;
    double size = 48; // points, of the letters before they are stretched to the box
};
// A Text Art at the cursor in place of a selection, set at the cursor with the text going round it (or as `wrap` says), one step that undoes.
PictureResult insertTextArt(WriteDoc &doc, QTextCursor &c, const TextArtSpec &spec = TextArtSpec(), PictureWrap wrap = PictureWrap::Square);
// The words and the warp of the text art at `position` (the style is not kept in a file); none for any other object.
std::optional<TextArtSpec> textArtAt(const WriteDoc &doc, int position);
// The style (its fill, outline, and font) of the text art at `position` is another of the gallery's, the words and the warp staying; and its warp is another of the shared transforms
// ("plain" for none), the look staying. One step each; false when the object is no text art, the name is unknown, or nothing would change.
bool setTextArtStyle(WriteDoc &doc, int position, const QString &styleId);
bool setTextArtWarp(WriteDoc &doc, int position, const QString &transform);

// ---- Groups

// A drawing canvas at the cursor: a frame (a group that holds one empty rectangle with a pale dashed line, set above and below the text) for shapes and pictures that belong together;
// select it and the shapes, and Group joins them into it. One step that undoes; refused outside the body text.
PictureResult insertDrawingCanvas(WriteDoc &doc, QTextCursor &c, const QSizeF &size = QSizeF(432, 216));
// Whether the drawn object at `position` is a group (a set of shapes, text boxes, lines, and pictures that move and size as one), and whether it could be a member of one: set at a
// place (not in line with the text), and a plain shape, text box, line, or picture (a chart, or a group, is not).
bool isGroupAt(const WriteDoc &doc, int position);
bool canGroupObject(const WriteDoc &doc, int position);
// Joins the objects at `positions` (two or more, each where `pageRects` says, in points on the page they are on: the view knows) into one group, set in front of the text at the
// corner of their common rectangle, as one step. The group takes the first object's place in the text; the others are taken out. False (nothing done) where one cannot be a member.
// `look` (from ungroupObject) gives the new group what the one taken apart had besides its parts: its wrap and distances, its name and alt text, and how it is anchored.
struct GroupLook;
bool groupObjects(WriteDoc &doc, const QVector<int> &positions, const QVector<QRectF> &pageRects, int *groupPosition = nullptr, const std::shared_ptr<const GroupLook> &look = nullptr);
// Takes the group at `position` apart: each member is an object of its own at the place it had on the page (the group's top left corner is `pageTopLeft`), as one step. A turned or
// flipped group, and one with a group inside it, is not taken apart. `positions` gets the members' places in the text.
// `look` gets what the group had besides its parts (see groupObjects).
bool ungroupObject(WriteDoc &doc, int position, const QPointF &pageTopLeft, QVector<int> *positions = nullptr, std::shared_ptr<const GroupLook> *look = nullptr);

// ---- Merge Shapes

// Whether the drawing at `position` is a shape or text box that Merge Shapes can use: set at a place (not in line with the text), in a paragraph that is not locked, and no picture, chart, group, line, or text art.
bool canMergeShape(const WriteDoc &doc, int position);
// Whether the drawings of these shapes, taken together, are small enough to be looked into for a merge (at most 64 shapes and 4 MB of drawing in all); only their sizes are read.
bool mergeSelectionWithinLimits(const WriteDoc &doc, const QVector<int> &positions);
// Whether the shape holds words (or a picture or field in its text box): the merged shape keeps the first shape's, and the other shapes' are lost.
bool shapeHoldsWords(const WriteDoc &doc, int position);
// The shapes at `positions` (two or more, the first selected first) become the outlines `pieces` (each in points on the page, as the shared Merge Shapes made it from the shapes as the page draws
// them): the first shape takes the first piece as its own outline (a freeform), keeping its look, words, wrap, anchor, and alt text, and is set where the piece is on the page; the other shapes
// are taken out; each piece after the first is a new shape with the first one's look and no words, next to it. One step. `firstTurn` is the first shape's transform on the page: a first shape
// with words keeps its turn and flips (the piece is put in its frame); otherwise the new shape is not turned. `made` gets the places of the shapes made. False (nothing done) where one
// shape cannot be used or the pieces cannot be drawn.
bool mergeShapeObjects(WriteDoc &doc, const QVector<int> &positions, const QVector<QPainterPath> &pieces, const QTransform &firstTurn, QVector<int> *made = nullptr);

// ---- Charts

// What a chart is made of and what Insert offers are the shared ones (sheet/chartops.h): the kinds, the data, and what a chart says of itself.
using office::sheet::ChartAxisKind;
using office::sheet::ChartData;
using office::sheet::ChartForm;
using office::sheet::ChartInfo;
using office::sheet::chartForms;
using office::sheet::kMostChartCategories;
using office::sheet::kMostChartSeries;
using office::sheet::sampleChartData;
ChartInfo chartAt(const WriteDoc &doc, int position);
// The workbook kept beside the chart at `position` (the part its c:externalData names); empty for a chart with none. And the chart's numbers changed when they are cells of that workbook (the cells
// and the values the chart stores, from the grid; one step that undoes; false when it can't be done or changes nothing).
QByteArray chartWorkbookAt(const WriteDoc &doc, int position);
// A chart as a copy carries it to another document: its part, the relationships of the part, and every part it keeps (its workbook, a drawing laid over it...) with theirs, named as the
// document it was copied from names them. `tooLarge`: the kept parts come to more than a copy carries (nothing of them is taken).
struct ChartCopy {
    struct Part {
        QString name, contentType;
        QByteArray data;
        QVector<office::Relationship> rels;
    };
    QByteArray xml;
    QString contentType;
    QVector<office::Relationship> rels;
    QVector<Part> parts;
    bool tooLarge = false;
    bool broken = false;    // something the chart draws with is a part that is not there (a picture a fill uses): it cannot be pasted whole
    bool isEmpty() const { return xml.isEmpty(); }
    qint64 bytes() const;   // the chart's XML and every part it keeps
};
// The chart the main part's relationship `id` names, as a copy carries it (empty for an Id that names no chart).
ChartCopy chartCopyOf(const WriteDoc &doc, const QString &id);
// Why these charts, all together, cannot go in the document (the workbooks it keeps, their bytes, the parts of one chart, a link that is gone), in words for the person; empty when they fit.
QString chartsRefusal(const WriteDoc &doc, const QVector<const ChartCopy *> &copies);
// Puts a copied chart in the document, with its kept parts under names of this document's own; the Id of the relationship made. Empty, with `problem` the reason, and nothing put in, when
// the parts do not fit the limits of the document (the workbooks it keeps, their bytes, and the parts of one chart).
QString putChartCopy(WriteDoc &doc, const ChartCopy &copy, QString *problem);
// The same for the package of an object of another program (a link of the main part of the type given, as the copy carried it): the Id of the relationship made, or empty with `problem` when the
// document is held to as many objects as it keeps.
// Why objects of these sizes (bytes), all together, cannot go in the document; empty when they fit.
QString objectsRefusal(const WriteDoc &doc, const QVector<qint64> &sizes);
QString putObjectCopy(WriteDoc &doc, const QByteArray &bytes, const QString &extension, const QString &contentType, const QString &relationshipType, QString *problem);
bool setChartWorkbookData(WriteDoc &doc, int position, const ChartData &data);
// The chart at `position` as its part names its cells (references and workbook kept) and the workbook behind it, for a chart whose cells the workbook's sheet can show (ChartInfo::dataInSheet), made here or not.
bool chartSheetSourceAt(const WriteDoc &doc, int position, office::Chart *chart, QByteArray *workbook, bool *ours = nullptr);
// The chart's workbook made as `book` and its stored values put by `putValues`, as one change of the document (the old parts stay for Undo).
bool setChartSheet(WriteDoc &doc, int position, const QByteArray &book, const std::function<bool(office::Chart &)> &putValues);
// A chart of the kind at the cursor (in line with the text), in place of a selection, one step that undoes; `size` (points; empty for the usual 360 by 216) is held to the least and most
// a picture's is. Unreadable for data that is empty, or has more than the most categories or series, or numbers that are not numbers.
PictureResult insertChart(WriteDoc &doc, QTextCursor &c, ChartForm form, const ChartData &data, const QSizeF &size = QSizeF());
// The same with the numbers the form begins with (a stock form's are its prices, in the series its order asks for).
inline PictureResult insertChart(WriteDoc &doc, QTextCursor &c, ChartForm form) { return insertChart(doc, c, form, sampleChartData(form)); }
// The chart `index` of a file listed by core/chartimport.h at the cursor, as insertChart's is, with the parts it keeps (its workbook, the parts beside it) as far as a document keeps them (at most the
// documents of the other programs' limits: core/chartobject.h); `told` gets what the person is to be told, `problem` why nothing was put in.
PictureResult insertChartFromFile(WriteDoc &doc, QTextCursor &c, const jp::ChartFile &file, int index, QStringList *told, QString *problem);
// Changes to the chart at `position`, one step each; false when it is no chart that can be changed (a chart the program does not write whole is refused, with a notice) or the change makes
// no difference. Its look is kept: its title, legend, colors, and page.
bool setChartForm(WriteDoc &doc, int position, ChartForm form);
bool setChartTitle(WriteDoc &doc, int position, bool shown, const QString &text);
// `legendPosition` is "r", "l", "t", or "b"; empty takes the legend off.
bool setChartLegend(WriteDoc &doc, int position, const QString &legendPosition);
bool setChartDataLabels(WriteDoc &doc, int position, bool shown);
bool setChartData(WriteDoc &doc, int position, const ChartData &data);
// The axes (false for a chart that has none, such as a pie, or when nothing changes): an axis shown or not, the gridlines (major and minor, as the axis has them), the words of an axis's title
// (empty takes it off), and the style (1 to 48).
bool setChartAxis(WriteDoc &doc, int position, ChartAxisKind axis, bool shown);
bool setChartGridlines(WriteDoc &doc, int position, ChartAxisKind axis, bool major, bool minor);
bool setChartAxisTitle(WriteDoc &doc, int position, ChartAxisKind axis, const QString &text);
bool setChartStyle(WriteDoc &doc, int position, int style);
// The chart at `position` as the shared chart editor reads it (false for no chart that can be read), the theme it is colored by, and a change of the model as one step that undoes: `edit` is given the
// chart; false when the chart can't be changed (one the program does not write whole is refused, with a notice) or the edit made no difference.
bool readChartAt(const WriteDoc &doc, int position, office::Chart *chart);
office::Theme chartThemeOf(const WriteDoc &doc);
bool changeChartAt(WriteDoc &doc, int position, const std::function<void(office::Chart *)> &edit);

// An object of another app (office::ole): put at the cursor in line with the text, in place of a selection, one step that undoes. Its package goes in /word/embeddings and its picture
// among the pictures; Refused when the object is not ours, the document holds as many objects as a file keeps (ole::limits()), or they come to the most bytes. `size` is in points (empty:
// the object's own).
PictureResult insertObject(WriteDoc &doc, QTextCursor &c, const office::ole::EmbeddedObject &object, const QSizeF &size = QSizeF());
// The object the character after `position` is, ours or another program's (kept as it is); nothing for any other character, or an object whose package is missing, outside the file, or
// over a cap.
std::optional<office::ole::EmbeddedObject> objectAt(const WriteDoc &doc, int position);
// Puts the object's new bytes and picture in the object at `position` (its size and place stay), one step that undoes: the new package and picture are put in, and the old ones go from
// the file when nothing else names them. False when there is no such object or it is refused as above.
bool setObjectAt(WriteDoc &doc, int position, const office::ole::EmbeddedObject &object);
// The positions, in the order of the text, of the objects whose package is the part named `origin` (an object's origin): more than one when a copy of an object has not been changed yet. Only
// the objects' own records are looked at, not their packages.
QVector<int> objectsOfPackage(const WriteDoc &doc, const QString &origin);

} // namespace jp::write
