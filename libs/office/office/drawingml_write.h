#pragma once
// Writing DrawingML (the counterpart of drawingml.h): placed objects become
// shape tree elements and stories become text bodies, as the presentation
// program writes them, so it opens the file without repairs and shows the
// same thing. Elements are written with the "p:", "a:", and "r:" prefixes; the
// part being written declares those namespaces on its root element.

#include "core/color.h"
#include "core/itemsfwd.h"
#include "core/fill.h"
#include "core/stylefwd.h"
#include "office/drawingml_color.h"
#include "office/theme.h"

#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QXmlStreamWriter>
#include <functional>
#include <memory>

namespace jp::office { class PackageWriter; }

class QTextDocument;

namespace jp::office { class StyleResolver; }

namespace jp::office {

// What writing a drawing needs from around it.
struct DrawingWriteContext {
    PackageWriter *package = nullptr;
    QString part;                     // the part being written: pictures and links get its relationships
    Theme theme;
    // Which theme color "bg1", "tx1", and the rest stand for in the part: the color map of the master it follows (a dark one reads them the other
    // way); a style reference's colors are read through it.
    ColorMap colorMap;
    // A picture's file bytes and format ("png", "jpeg", "emf"...) by image id.
    std::function<QByteArray(const QString &imageId, QString *format)> imageBytes;
    std::function<const QTextDocument *(const QString &storyId)> storyDoc;
    // The words a field of the shared engine ("fld:TITLE") shows now: they are the cached text of a field with a type of ours (see engineFieldType).
    std::function<QString(const QString &code)> fieldText;
    // A movie's or sound's bytes, content type, and file extension by media
    // id (PictureItem::mediaId). Unset, a picture that plays one the file
    // held is written as the picture alone.
    std::function<QByteArray(const QString &mediaId, QString *contentType, QString *extension)> mediaBytes;
    // The next shape id in the part (p:cNvPr id): unique within the part.
    int nextShapeId = 2;
    // The next field in the part: its id is made from the part, the field's code, and this number, so a part saved again with no change is the same bytes.
    int nextFieldId = 1;
    // The kerning (in points) every style of the package already gives its text: a run that has exactly it says nothing, so it is the same file whether it was read from one or not. 0: none.
    double inheritedKern = 0;
    // How many slides the presentation has: a link to a slide is written as one only when this is set and the slide is among them.
    int slideCount = 0;
    // Counts the links to a slide the presentation no longer has, which are not written (the caller says so when it has saved).
    int *droppedLinks = nullptr;
    // Set when a bullet or number was written at the file's size limit (a quarter to four times its text's), so the caller can say so.
    bool *labelClamped = nullptr;
    // Set when a click's sound had no bytes and was left out, so the caller can say so.
    bool *clickSoundLost = nullptr;
    // Pictures already written into the package, by image id, so each is
    // stored once (the part name, "/ppt/media/image3.png"); movies and sounds
    // by "media:" and their media id.
    QHash<QString, QString> *mediaParts = nullptr;
    // What the scheme colors of a fill, line, or text stand for.
    ColorScheme colors;
    // Set while the text of a placeholder is written: the layout and master
    // may give a paragraph a bullet, spacing, and a marker of their own, so
    // each paragraph says what it has (a:buNone when it has no list).
    bool placeholderText = false;
    // Set while a slide's text is written (not a layout's or a master's): a paragraph with nothing in it says no bullet of its own, nor that it
    // has none, so that it takes the layout's, as a new slide's does in the presentation program.
    bool emptyParagraphsInherit = false;
    // Set only while a notes page's text is written: an empty paragraph between two lists says where the first ends (see writeBullet).
    bool notesText = false;
    // The shape ids written in the part, so none is given twice. A shape that
    // came from a file keeps its number (Item::sourceId) when it is free;
    // `reservedIds` are those the part's items will ask for, which a new
    // shape's number leaves alone.
    QSet<int> usedIds, reservedIds;
    // The id each item (Item::id) was written with, for the connectors that
    // are attached to it.
    QHash<QString, int> shapeIds;
    // How many connection points the standard gives the shape of each item
    // written, for the ones that have them: where a connector joins.
    QHash<QString, int> connectionSites;
    // The relationships made from the part so far, by type and target, so
    // that a picture or an address used twice has one.
    QHash<QString, QString> relations;
    // Raw XML for an item that the caller writes itself: a complete element with its namespaces declared (a chart's graphic frame), written in the item's place wherever it is, in a
    // group too. Empty (or unset) for an item the writer writes.
    std::function<QString(const Item &)> rawFrame;
    // What the theme being written says its styles are, made when the first shape with a style reference asks (see writeLook).
    std::shared_ptr<StyleResolver> styles;
    // The settings of the barcode being written as a picture: its identity gets the marker that keeps it a barcode (office/barcodemarker.h).
    QJsonObject barcode;
    QString barcodePngHash, barcodeSvgHash;   // the fingerprints of the pictures written with it
    // Draws a picture of SVG bytes as PNG (the barcode's own, whose bytes the marker holds the fingerprint of); unset, the usual raster is made.
    std::function<QByteArray(const QByteArray &svg)> rasterizer;
};

// Gives each object of a shape tree its number before any is written, in the
// order they will be (a group's own, then those inside it), so that a
// connector can be attached to a shape that comes after it. What can't be
// written (a table with no cells, a picture that has no bytes) gets none.
void assignShapeIds(const ItemList &items, DrawingWriteContext &ctx);
// The number an object is written with (p:cNvPr id): the one assignShapeIds
// gave it, else the one its file gave it if free, else the next free one.
int shapeNumber(DrawingWriteContext &ctx, const Item &item);
// One placed object: p:sp (shapes and text boxes), p:pic, p:cxnSp, or
// p:grpSp, with its transform, geometry (a:prstGeom for presets, a:custGeom
// for freeforms), fill, line, effects, hyperlink, text body, and, for an item
// whose role is "ph:<type>[:<idx>]", its p:nvPr/p:ph; a picture that plays a
// movie or sound has it in p:nvPr. Nothing for an item it
// can't write (a table with no cells, text art, a group with nothing in it, a
// picture with no bytes): it says so in `skipped`. A table is written as a
// p:graphicFrame with its cells' own fills, lines, and text; no table style.
void writeShape(QXmlStreamWriter &w, const Item &item, DrawingWriteContext &ctx, QStringList *skipped = nullptr);
// A story as a:p paragraphs with their a:pPr and runs with their a:rPr
// (inside a p:txBody or a:txBody the caller starts, after its a:bodyPr).
void writeParagraphs(QXmlStreamWriter &w, const QTextDocument *doc, DrawingWriteContext &ctx);
// What a reader of what writeParagraphs writes has left to take (the paragraphs, runs, and letters of its budget: office/drawingml.h). takeWrittenText takes from it what writeParagraphs
// writes for `doc` (one empty paragraph for none), as the reader does, in the same order; false at the first thing the reader would leave out (what was taken before it stays taken).
// `hasText` is set when the text has a letter or a field in a run, which makes the body a story of its own for the reader.
struct WrittenTextLeft {
    qint64 paragraphs = 0, runs = 0, letters = 0;
};
bool takeWrittenText(const QTextDocument *doc, WrittenTextLeft &left, bool *hasText = nullptr);
void writeFill(QXmlStreamWriter &w, const Fill &fill, DrawingWriteContext &ctx);
void writeLine(QXmlStreamWriter &w, const Stroke &stroke, DrawingWriteContext &ctx);
// The preset geometry name for a shape id of the shape library, the
// counterpart of shapeForPreset; "" when the shape has none (written as a
// freeform).
QString presetForShape(const QString &shapeId);

// The name of the text warp (a:prstTxWarp's prst) a text art transform is written as ("textPlain" for the plain one, or one that has no warp of the standard's), and the transform
// a warp's name stands for ("plain" for textPlain; empty for a name that is none of the standard's).
QString textWarpPreset(const QString &transform);
QString textArtTransformOfWarp(const QString &prst);

// The effects of an object as the elements of a shape's properties that hold them: the effect list (shadow, glow, reflection, and soft edges), the scene (the turn in
// space), and the solid (the bevel), each empty when there is nothing to write. The scheme gives the colors the effects name; a color is written as its RGB.
struct EffectElements {
    QByteArray list, scene, solid;
};
EffectElements writeEffectElements(const Effects &fx, const ColorScheme &colors);

} // namespace jp::office
