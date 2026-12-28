#pragma once
#include <functional>
// Frames that sit on a page. All geometry is in points (1/72 inch), in page
// coordinates. `rect` is the unrotated frame; rotation turns it about its center.

#include "core/bwmode.h"
#include "core/textdirection.h"
#include "core/imgeffect.h"
#include "core/itemsfwd.h"
#include "core/removebg.h"
#include "core/style.h"
#include "core/valign.h"

#include <QHash>
#include <QJsonObject>
#include <QMarginsF>
#include <QPainterPath>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <QTransform>
#include <memory>
#include <vector>

namespace jp {

class Item {
public:
    virtual ~Item() = default;
    virtual ItemType type() const = 0;
    virtual ItemPtr clone() const = 0;

    QString id = newId();
    // The number a file gave the object (a slide's shape id), 0 for one that
    // is new here or a copy: saving the file again gives it the same number,
    // so what refers to it (an animation) still does.
    int sourceId = 0;
    QString name;
    // What the box is for in a design (title, body, picture...): Change Template
    // moves your content into the new design's box with the same role.
    QString role;
    QString altText;
    // The name for screen readers that goes with the description (altText); and an object that is only decoration, which they pass over.
    QString altTitle;
    bool decorative = false;
    // Not drawn, printed, or picked on the page (Selection Pane's eye); the object stays, with its place and its name.
    bool hidden = false;
    // How the object is drawn and printed in the Grayscale and Black and White views (the file format's black-and-white mode of a shape).
    BwMode bwMode = BwMode::Auto;
    // Whether the object says its mode even when it is Automatic (a placeholder set to Automatic keeps it instead of taking its layout's mode again).
    bool bwModeSet = false;
    QString hyperlink;
    // What the pointer coming onto the object does in a show (a mouse-over action), as a link; nothing when empty.
    QString hoverLink;
    // What a click or mouse-over action that is a link here carried besides the link (a tooltip, a highlight, a sound, and for another presentation the slide asked for): the
    // element's XML without its relationship id, written back with the link. A mouse-over action that is no link here is kept whole, as keptClick is, in keptHover.
    QString clickExtras, hoverExtras, keptHover;
    // A click action of a file that is no link here (a program, a macro: never followed), kept as the file had it so that saving does not lose it: the address it
    // names, then the element's XML (see office::keptClickOf). Written back as it was.
    QString keptClick;
    // A sound a click on the object plays before its action: its id among the presentation's media (empty for none), and the name of its file as the file keeps it.
    QString clickSoundMedia, clickSoundName;
    // A click on the object stops the sounds that play (before it plays its own sound, when it has one).
    bool clickStopsSound = false;
    QRectF rect{72, 72, 144, 72};
    double rotation = 0;     // degrees clockwise
    bool flipH = false, flipV = false;
    bool locked = false;     // position and size locked
    // A corner dragged keeps the proportions (and Shift stretches it freely); false, the other way about. A picture and Text Art start with it on.
    bool lockAspect = false;
    Fill fill;
    Stroke stroke;
    Effects fx;
    // The effects a presentation file had on the object (its shadow, glow, reflection, and soft edges, with what the shared values above do not hold) kept as the file had them, to be
    // written back while the value is as read; a value the person changed is written from the value. Empty for an object made here, and for one whose effects were too large to keep.
    // keptEffects: the effect list that is left when the effects the values hold (below) are taken out of it (a blur, a preset shadow, a graph of effects...): not drawn, written back.
    QString keptEffects;
    // The shadow as the file had it (its own markup), and the shared shadow value (Effects::toJson of a shadow alone) it was read as: while fx.shadow is still that value, saving writes
    // the markup back as it was (its transparency, theme color, and every attribute).
    QString keptShadow;
    QJsonObject keptShadowValue;
    // The same for the other effects the shared value holds (glow, reflection, and soft edges, by the standard's name of each): {name: {"xml": the markup, "value": Effects::toJson of that
    // effect alone as it was read}}.
    QJsonObject keptHeld;
    // The most characters of kept effect markup an object may hold, all its kinds together (the presentation import keeps no more: real objects use a few hundred; a table's bound is its own).
    static constexpr qint64 kMaxKeptEffectsChars = 64 << 10;
    static constexpr qint64 kMaxKeptTableEffectsChars = 1 << 20;
    // The kinds of effect (KeptKind bits) the person took off with a "No ..." choice: what the file had of those kinds is not written back.
    enum KeptKind { KeptShadow = 1, KeptGlow = 2, KeptReflection = 4, KeptSoftEdge = 8 };
    int keptGone = 0;
    // Forgets what the file had (an object whose effects are no longer those of the file).
    void forgetKeptEffects() { keptEffects.clear(); keptShadow.clear(); keptShadowValue = QJsonObject(); keptHeld = QJsonObject(); keptGone = 0; }
    // Changes the effect values; the kinds the change turns off (a "No Shadow", "No Glow", "No Reflection", or "No Soft Edges") take what the file had of that kind with them.
    void changeEffects(const std::function<void(Effects &)> &change);
    // The kinds (KeptKind bits) a change turns off; the kept markup of the kinds given goes (what the file had of them is not written back); the kinds in which two sets of effects differ.
    static int kindsTurnedOff(const std::function<void(Effects &)> &change);
    void forgetKeptKinds(int kinds);
    static int kindsDiffering(const Effects &a, const Effects &b);
    // Takes up the kept effects of a native form (`o`): what is past `limit` characters in all, or names a part of the file, is not taken, and the effects come from their values.
    void keptEffectsFromJson(const QJsonObject &o, qint64 limit);
    // The format styles of the theme the look above comes from, where it does (a Quick Style, or the style a file's shape refers to).
    StyleRef styleRef;
    Wrap wrap;

    // Whether objects of this kind start with their proportions kept.
    static bool lockAspectByDefault(ItemType t);
    // Maps frame-local coordinates (0,0)-(w,h) to page coordinates.
    QTransform transform() const;
    QPolygonF outline() const;           // rotated frame corners in page coords
    virtual QRectF bounds() const;       // axis-aligned page bounds
    virtual void moveBy(double dx, double dy);
    // Scale from one page-space box into another (used by group and multi-select resize).
    virtual void scaleInto(const QRectF &from, const QRectF &to);
    virtual void rotateAround(double deg, const QPointF &c);
    virtual bool hasText() const { return false; }

    virtual QJsonObject toJson() const;
    virtual void fromJson(const QJsonObject &o);
    static ItemPtr create(ItemType t);
    static ItemPtr fromJsonAny(const QJsonObject &o);

protected:
    void copyBase(const Item &o);
};

class TextItem : public Item {
public:
    enum Autofit { NoAutofit, BestFit, ShrinkOnOverflow, GrowBox };
    TextItem();
    ItemType type() const override { return ItemType::Text; }
    ItemPtr clone() const override;
    bool hasText() const override { return true; }

    // A box that is a shape with words in it (an ellipse with a caption, a callout): the shape's name in the shape library, its adjustment values, or edited points
    // (frame-local, which override the name). Empty for a plain box. The box is painted in this outline and its text is set in the outline's text area, inside the insets.
    QString shape;
    QVector<double> adj;
    QPainterPath customPath;
    // With edited points or a file's own outline: how far the outline's text area is inside the frame, on each side (a file's outline names its text area; points have none).
    QMarginsF textArea;
    void scaleInto(const QRectF &from, const QRectF &to) override;

    QString storyId;
    QString nextId;              // next frame in the linked chain
    QMarginsF insets{2.88, 2.88, 2.88, 2.88};
    int columns = 1;
    double columnGap = 9;
    VAlign valign = VAlign::Top;
    Autofit autofit = NoAutofit;
    bool vertical = false;       // text direction rotated 90°
    bool upright = false;        // a flip mirrors the box (its outline, fill, and place) but not its words: they stay readable (see textTransform)
    bool uprightTurnsV = false;  // with upright: a flip top to bottom turns the words 180 degrees instead (left to right alone leaves them readable; both flips turn them 180)
    bool turnedBack = false;     // with `vertical`: rotated 270° (it reads upward) instead
    QString keptVert;            // the file's body value for the direction when it is not one this program writes (kept, and written back, until the direction changes)
    // Picking a direction: the words run that way, and a value the file had that this program does not know is let go.
    void setDirection(TextDirection direction)
    {
        vertical = direction != TextDirection::Horizontal;
        turnedBack = direction == TextDirection::Rotate270;
        keptVert.clear();
    }
    // The room the outline gives the words, in the box's own coordinates: the outline's text area (a shape's text rectangle, or the area a file's or edited outline names),
    // the whole frame for a plain box or an area that leaves no room.
    QRectF textRoom() const;
    QMarginsF textAreaMargins() const;   // how far the room is inside the frame on each side
    // Where the box's text is on the page: the box's own turn and place. A flip mirrors the box but not its words (upright): they stay readable and sit in the room the flip
    // puts the outline's text area in, so the flip is taken back about the middle of that room.
    // What is taken back of the flip about the middle of the words' room (false: nothing). With uprightTurnsV, seen after the box's own flip, a flip top to bottom
    // alone turns the words 180 degrees (a left-to-right mirror of them remains), a flip left to right alone leaves them readable, and both turn them 180 (nothing to take back).
    bool wordsTakeBack(double *sx, double *sy) const
    {
        if (!upright || (!flipH && !flipV)) return false;
        if (uprightTurnsV) {
            if (flipH == flipV) return false;
            *sx = -1;
            *sy = 1;
            return true;
        }
        *sx = flipH ? -1 : 1;
        *sy = flipV ? -1 : 1;
        return true;
    }
    QTransform textTransform() const
    {
        double sx = 1, sy = 1;
        if (!wordsTakeBack(&sx, &sy)) return transform();
        const QPointF c = textRoom().center();
        QTransform t = transform();
        t.translate(c.x(), c.y());
        t.scale(sx, sy);
        t.translate(-c.x(), -c.y());
        return t;
    }
    // A point of the box (its own coordinates) in the coordinates the text is laid out in (turned text is laid out on its side).
    QPointF layoutPoint(QPointF local) const
    {
        if (!vertical) return local;
        return turnedBack ? QPointF(rect.height() - local.y(), local.x()) : QPointF(local.y(), rect.width() - local.x());
    }
    // The other way: where a point of the laid-out text is in the box.
    QPointF boxPoint(QPointF laid) const
    {
        if (!vertical) return laid;
        return turnedBack ? QPointF(laid.y(), rect.height() - laid.x()) : QPointF(rect.width() - laid.y(), laid.x());
    }
    // The text isn't broken to the width of the frame: each paragraph is one line (broken only where it says), set against the frame as its
    // alignment says and running out of it where it is longer. A slide's text box whose file says "none" for wrapping.
    bool noWrap = false;
    // The block of text (its widest line and the bullets) is set in the middle of the frame, each line aligned within it as its paragraph says:
    // a slide's text box whose file anchors its text "centered".
    bool centerBlock = false;
    bool continuedOn = false, continuedFrom = false;
    // The words go on past this box (the last box of a chain of linked boxes that is too small for them): a mark is drawn on the screen, so that no words are cut off unseen. Not saved.
    bool overflowing = false;
    bool hyphenate = true;       // automatic hyphenation (on by default for text boxes, as in .pub files)
    // How far past the frame's right edge a word processor's right tab stop may take text: the room between the box and the page's edge where the box is the text area of a page
    // (the page's flow sets it); none (0), as a column or a text box has. Not saved.
    double rightRoom = 0;
    double hyphenZone = 18;      // points: break a word only if moving it whole would leave more empty
    double fitScale = 1.0;       // computed by autofit, saved so files open identically
    double fitLineCut = 0;       // and the percent taken off each paragraph's line spacing with it (a slide's)
    // Best Fit from a .pub: the text keeps the size the file stores (the
    // other program fitted it with its own fonts, and opening its files
    // gives that size again), shrinking only if a stand-in font no longer
    // fits, until Best Fit is chosen again.
    bool fitAsStored = false;
    // Shown on screen, in gray, while the text is empty and not being typed
    // in (a slide placeholder's "Click to add title"); never printed.
    QString prompt;

    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
};

// What a video's caption tracks are held to. Real caption files: a two-hour film's is about 150 KB, with about 2,000 cues of under 200
// characters each, in one to a dozen languages. The limits are well over ten times that: 4 MB a file, 32 tracks.
constexpr qint64 kMaxCaptionBytes = 4 << 20;
constexpr int kMaxMediaCaptions = 32;
constexpr int kMaxFileCaptions = 256;   // the tracks read from one file, all its videos together (a track costs a part's inflating)

class PictureItem : public Item {
public:
    enum Recolor { NoRecolor, Grayscale, Sepia, Washout, BlackWhite, ColorTint };
    PictureItem();
    ItemType type() const override { return ItemType::Picture; }
    ItemPtr clone() const override;

    QString imageId;            // empty = picture placeholder
    QRectF imgRect;             // where the full picture sits, frame-local (crop = outside the frame)
    QString maskShape = QStringLiteral("rect");
    double brightness = 0;      // -100..100
    double contrast = 0;        // -100..100
    Recolor recolor = NoRecolor;
    ColorRef recolorColor;
    bool hasTransparentColor = false;
    QColor transparentColor;
    double transparency = 0;
    // A presentation's picture (Document::slidePictures) is changed as the presentation program changes it: the brightness and contrast above
    // as a:lum has them, black and white from this share of the range, a transparent color turned clear, and then the effects below, which
    // have no setting of their own (see core/blipeffects.h). In order, what the picture's colors go through.
    double blackWhiteLevel = 0.5;
    QVector<BlipEffect> blipEffects;
    // The background taken off the picture (core/removebg.h): a mask beside the picture, which stays as it was, drawn wherever the picture is.
    // Empty (nothing removed) when the picture has none, or has one that is not for a picture of its size.
    BackgroundRemoval removal;
    // An extension of the picture's blip that another program wrote and that points at parts of its own (its own record of a background it took off, for
    // one): kept as it was read and written back untouched, while the picture is not changed in a way it would no longer fit. `xml` is the element with
    // each relationship id turned into a mark (@@rel0@@, @@rel1@@), `parts` the parts those ids named.
    struct KeptBlipExtension {
        struct Part { QByteArray bytes; QString contentType, relationType, extension; };
        QString xml;
        QVector<Part> parts;
    };
    QVector<KeptBlipExtension> keptBlip;
    // The artistic effects another program gave the picture, read from the extensions kept above (core/imgeffect.h): what they are and how they are set. The blip holds the picture finished with them.
    QVector<ImgEffect> imgEffects() const;
    // Every change of the picture's colors, in the order they are drawn: the settings, then blipEffects.
    QVector<BlipEffect> colorEffects() const;
    // How far the picture's colors are moved in saturation, from -100 (gray) to 100 (as strong as they go), as the first hue, saturation, and lightness change of blipEffects says (0 with
    // none); set, it changes that one's saturation only, and takes the change out when nothing is left in it, or puts one in at the end when there was none.
    double saturationMove() const;
    void setSaturationMove(double percent);
    // The picture filters of blipEffects (core/picturefx.h), each held once: how far the picture is sharpened (-100, soft, to 100) or warmed (-100, cool, to 100), and which artistic effect it has
    // (an ArtisticStyle, or -1 for none) and how strong. A setting of none takes the filter out; none of them touch the picture's bytes.
    double sharpenMove() const;
    void setSharpenMove(double percent);
    double temperatureMove() const;
    void setTemperatureMove(double percent);
    int artisticStyle() const;
    void setArtistic(int style, double strength = 0.5);
    // Takes the changes a blip lists, in the order it lists them. The settings hold those that come first, if they come in the order the
    // settings are drawn (a clear color, the brightness and contrast, gray or black and white) and each only once; blipEffects holds the rest,
    // so that what is drawn and what is written follows the file whatever its order.
    void takeEffects(const QVector<BlipEffect> &listed);
    QString caption;            // caption style id when inserted from Caption gallery
    // A movie or sound the picture plays, as a slide's video does (the
    // picture shows until it plays): "video" or "audio", and the media's id in
    // the document's store (Document::media), or its address when the file
    // links to it outside. Kept to be written back.
    QString mediaKind, mediaId, mediaLink;
    // How much is cut off the start of the file and off its end (p14:trim's st and end, in milliseconds; the movie or sound plays what is
    // left), and how long its volume rises and falls at the ends.
    int mediaTrimStart = 0, mediaTrimEnd = 0, mediaFadeIn = 0, mediaFadeOut = 0;
    // The caption tracks of a video: each a language (a tag such as "en" or "pt-BR") and the id of its file in the document's media store. A
    // video holds one track for a language. A track's file is kept as it came, WebVTT or another format, and is shown only when it is WebVTT.
    struct Caption {
        QString language, mediaId;
        bool operator==(const Caption &o) const { return language == o.language && mediaId == o.mediaId; }
    };
    QVector<Caption> mediaCaptions;
    // A chart the picture is the drawing of: the chart part (c:chartSpace) it was made from, kept so that the chart can be changed and saved as a chart, and the size (points) the
    // picture was drawn at, so that a frame sized anew has it drawn again. Empty for a picture that is no chart.
    QByteArray chartXml;
    QSizeF chartSize;
    // What the chart was read with when a file gave it (the slide's theme: its twelve colors and two fonts, and the color map of its master); empty for a chart made here, which is read with
    // the document's colors. See core/chartobject.h.
    QJsonObject chartLook;

    void fitImage(const QSize &px, bool fill);  // fill: crop to cover, else fit inside
    void keepProportions(const QSize &px);      // the picture's height follows its width, around the same center
    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
    void scaleInto(const QRectF &from, const QRectF &to) override;
};

// The most glue points a shape holds (what a file may say is held to it).
constexpr int kMostGluePoints = 16;

class ShapeItem : public Item {
public:
    ShapeItem();
    ItemType type() const override { return ItemType::Shape; }
    ItemPtr clone() const override;
    bool hasText() const override { return !storyId.isEmpty(); }

    QString shape = QStringLiteral("rect");
    QVector<double> adj;        // adjustment handle values (0..1)
    QPainterPath customPath;    // edited points, frame-local; overrides shape when not empty
    // Glue points of the shape's own: connection sites a connector can be attached to, after the sites its geometry has. Each is a place in the frame as a share of its width
    // and height (0 to 1 on each axis), so that it keeps its place when the shape is sized. At most kMostGluePoints.
    QVector<QPointF> gluePoints;
    QString storyId;            // text inside the shape
    QMarginsF insets{7.2, 3.6, 7.2, 3.6};
    // The part of `insets` that is a file's own text rectangle (an outline that names an area of its own), as margins of the shape. It stays where the file put it when the
    // words are turned: the rest of the insets turn with them.
    QMarginsF textArea;
    VAlign valign = VAlign::Middle;
    bool noWrap = false;        // the text isn't broken to the shape's width (see TextItem::noWrap)
    bool centerBlock = false;   // the block of text is centered in the shape (see TextItem::centerBlock)
    // The text shrinks to fit the shape (a slide's, as a text box's does: TextItem::ShrinkOnOverflow), drawn at fitScale of its size with fitLineCut
    // percent taken off its line spacing, as the presentation program stored them.
    bool wordsUpright = false;  // the body says upright="1": a flip never turns the words (a flip top to bottom turns them 180 degrees in a slide or workbook otherwise)
    bool shrinks = false;
    bool fitAsStored = false;   // the fit is the one the file stored, kept until the text is edited here (see TextItem::fitAsStored)
    double fitScale = 1.0, fitLineCut = 0;
    bool bestFit = false;       // with `shrinks`: Best Fit, the text drawn as large as fits, up to 8 times its size (a text box's Best Fit: only JeffPub offers it, and its files keep it)
    bool growsBox = false;      // the shape grows and shrinks in height to hold its text (a:spAutoFit)
    // Which way the words run in the shape's text area (see TextItem::vertical): across, or turned a quarter either way.
    bool vertical = false, turnedBack = false;
    QString keptVert;           // the file's body value for the direction when it is not one this program writes (kept, and written back, until the direction changes)
    void setDirection(TextDirection direction)
    {
        vertical = direction != TextDirection::Horizontal;
        turnedBack = direction == TextDirection::Rotate270;
        keptVert.clear();
    }
    // The text in columns (one when it is not), and the space between them in points.
    int columns = 1;
    double columnGap = 0;

    // Artwork (shape "art": an icon, or an SVG picture turned into shapes)
    // scales like a picture: its line weight grows and shrinks with it, and
    // corner handles keep its proportions.
    bool isArt() const { return shape == QLatin1String("art"); }
    // Fits the edited points (and artwork's line weight) to the frame after
    // its size changed from `before`.
    void resized(const QSizeF &before);
    void scaleInto(const QRectF &from, const QRectF &to) override;
    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
};

class LineItem : public Item {
public:
    LineItem();
    ItemType type() const override { return ItemType::Line; }
    ItemPtr clone() const override;
    QPointF p1{72, 72}, p2{216, 72};

    // Connectors: the line can take an elbow or curved route between its
    // ends, and each end can be attached to a connection site of another
    // object (0 top, 1 left, 2 bottom, 3 right), which it then follows.
    enum Route { Straight, Elbow, Curved };
    Route route = Straight;
    double bend = 0.5;           // where the middle of the route sits between the ends
    struct Glue {
        QString id;              // the object the end is attached to, or empty
        int site = -1;           // which of the object's connection sites, in the order office/connectionsites.h gives them
        bool sideNumber = false; // (not saved) set when read from an older save, where the number is a side (0 top, 1 left, 2 bottom, 3 right) of the object
        bool operator==(const Glue &o) const { return id == o.id && site == o.site; }
    };
    Glue start, end;
    // What a file says each end is attached to (the shape's number in the file, and the site's), until all of its shapes are read (office::joinConnectors); not saved.
    struct FileEnd {
        qint64 shape = -1, site = -1;
    };
    FileEnd fileStart, fileEnd;
    bool startVertical = false;  // the route leaves p1 (arrives at p2) vertically
    bool endVertical = false;
    // The route's points: [p1, p2] when straight, the corners of an elbow,
    // or one curve's [p1, control, control, p2].
    QVector<QPointF> routePoints() const;
    QPainterPath path() const;

    QRectF bounds() const override;
    void moveBy(double dx, double dy) override;
    void scaleInto(const QRectF &from, const QRectF &to) override;
    void rotateAround(double deg, const QPointF &c) override;
    void syncRect();
    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
};

struct CellBorder {
    Stroke top, bottom, left, right;
};

struct TableCell {
    QString storyId;
    // A cell divided by a diagonal is two halves, each with its own text, as in Publisher. The first half is
    // the lower left of a "down" diagonal and the upper left of an "up" one, and keeps storyId; the second is
    // the upper right or the lower right, and has storyId2 (empty when it has no text yet).
    QString storyId2;
    Fill fill;
    int rowSpan = 1, colSpan = 1;
    bool covered = false;       // hidden under a merged cell
    int diagonal = 0;           // 0 none, 1 down (\), 2 up (/)
    Stroke diagonalLine;        // drawn along the diagonal; none draws nothing, as in a .pub cell with no diagonal border
    VAlign valign = VAlign::Top;
    bool vertical = false;      // text direction rotated 90°
    bool hyphenate = true;      // automatic hyphenation
    double hyphenZone = 18;     // points: break a word only if moving it whole would leave more empty
    QMarginsF margins{2.88, 2.88, 2.88, 2.88};
    CellBorder border;
    QString keptCell3D;         // the cell's bevel (a:cell3D) as a presentation file had it: not drawn, kept and written back (see office::readTable)

    bool divided() const { return diagonal != 0 && !covered; }
    QString halfStory(int half) const { return half ? storyId2 : storyId; }
    // A half's triangle, and the half a point is in, for a cell of this size.
    QPolygonF halfShape(int half, const QSizeF &size) const;
    int halfAt(const QPointF &pt, const QSizeF &size) const;
};

// A rectangle of table cells: rows r0..r1 and columns c0..c1, both inclusive.
struct CellRange {
    int r0 = -1, c0 = -1, r1 = -1, c1 = -1;
    bool valid() const { return r0 >= 0 && c0 >= 0 && r1 >= r0 && c1 >= c0; }
    bool contains(int r, int c) const { return valid() && r >= r0 && r <= r1 && c >= c0 && c <= c1; }
    bool operator==(const CellRange &o) const { return r0 == o.r0 && c0 == o.c0 && r1 == o.r1 && c1 == o.c1; }
};

// The most rows, and the most columns, a table has: more is a damaged file (twice the other program's largest table).
constexpr int kMaxTableRowsOrColumns = 256;

class TableItem : public Item {
public:
    TableItem();
    ItemType type() const override { return ItemType::Table; }
    ItemPtr clone() const override;
    bool hasText() const override { return true; }

    int rows = 0, cols = 0;
    QVector<double> colW, rowH;
    QVector<TableCell> cells;   // row-major
    QString format;             // table format name
    bool growToFit = true;
    bool lockSize = false;
    bool header = true;         // format the first row as a header
    bool banded = true;         // alternate row shading
    // The other options of a presentation's table style (header and banded above are its Header Row and Banded Rows): Total Row, First
    // Column, Last Column, and Banded Columns. Saved only when on.
    bool totalRow = false, firstCol = false, lastCol = false, bandedCols = false;

    TableCell &cell(int r, int c) { return cells[r * cols + c]; }
    const TableCell &cell(int r, int c) const { return cells[r * cols + c]; }
    QRectF cellRect(int r, int c) const;   // frame-local, spans included
    // The cell (the first of a merged cell) under a frame-local point; a
    // point outside the table is taken to the nearest cell. A table with no
    // rows or columns has none: 0, 0.
    void cellAt(const QPointF &local, int *row, int *col) const;
    // The rectangle of cells between two cells, grown until it holds every
    // merged cell it touches whole.
    CellRange cellsBetween(int r0, int c0, int r1, int c1) const;
    void syncRect();                       // rect size = sum of columns and rows
    void scaleInto(const QRectF &from, const QRectF &to) override;
    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
};

class TextArtItem : public Item {
public:
    TextArtItem();
    ItemType type() const override { return ItemType::TextArt; }
    ItemPtr clone() const override;

    QString text;               // starts as "Your Text Here" in the program's language (set in the constructor)
    QString font = QStringLiteral("Archivo Black");
    bool bold = false, italic = false;
    double size = 36;           // nominal size (TextArt stretches to the frame)
    bool evenHeight = false;
    bool vertical = false;
    double spacing = 1.0;       // 0.8 very tight .. 1.5 very loose
    int align = 1;              // 0 left, 1 center, 2 right, 3 word justify, 4 letter justify, 5 stretch
    QString transform_ = QStringLiteral("plain");
    double transformAdj = 0.5;
    QString styleId;            // gallery style it came from

    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
};

// An equation: the math markup of an m:oMath (ECMA-376 part 1, chapter 22), drawn in two dimensions as outlines in the item's fill, stretched to the frame. `linear` is the line it was
// typed as (what Insert > Equation edits), empty for markup that no line makes (an equation a file brought); the markup is what is kept. The layout is libs/office/wml/wmlmathpath.h.
class EquationItem : public Item {
public:
    EquationItem();
    ItemType type() const override { return ItemType::Equation; }
    ItemPtr clone() const override;

    QString linear;
    QByteArray markup;
    bool linearForm = false;    // shown as the line it is typed in (UnicodeMath), not built up (Professional); the markup is the same either way
    double size = 24;           // the height of the letters, in points, before the frame is sized

    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
};

class GroupItem : public Item {
public:
    GroupItem();
    ItemType type() const override { return ItemType::Group; }
    ItemPtr clone() const override;
    ItemList children;
    QJsonObject barcode;        // the settings of a barcode made by Insert > Barcode, for editing it

    QRectF bounds() const override;
    void moveBy(double dx, double dy) override;
    void scaleInto(const QRectF &from, const QRectF &to) override;
    void rotateAround(double deg, const QPointF &c) override;
    void syncRect() { rect = bounds(); }
    QJsonObject toJson() const override;
    void fromJson(const QJsonObject &o) override;
};

// Walk an item tree depth-first.
template <typename F>
void walkItems(const ItemList &list, F &&fn)
{
    for (const auto &it : list) {
        fn(it);
        if (it->type() == ItemType::Group) walkItems(static_cast<GroupItem *>(it.get())->children, fn);
    }
}

QRectF unionBounds(const ItemList &items);
// Where an object is drawn: its frame, and for a callout the pointer or line that goes out of it. In the frame's own coordinates, and in page coordinates (turned and flipped with it).
QRectF localReach(const Item &it);
QRectF pageReach(const Item &it);
// Whether a point of the page is on the object's frame, or on the part of its drawing outside the frame.
bool reachesPoint(const Item &it, const QPointF &page);

// The sides' count: what an object that has no sites of its own has (office/connectionsites.h counts and places the others).
constexpr int kConnectionSites = 4;
// After copying objects (old id -> new id in `ids`): connectors among the
// copies attach to the copies; ends attached to anything else come loose.
void remapGlue(const ItemList &items, const QHash<QString, QString> &ids);

} // namespace jp
