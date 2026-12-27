#pragma once
// What the files that write DrawingML share (drawingml_write.cpp writes the
// shapes, drawingml_write_text.cpp the text): lengths and colors as the
// standard writes them, and the links from a part to the pictures and
// addresses it names.

#include "office/drawingml_write.h"

#include "core/items.h"
#include "core/texteffects.h"

#include <QColor>
#include <QString>

namespace jp::office::dmlwrite {

// The extension of a picture's blip that holds the removal of its background (the original picture's part, and the mask with its strokes).
constexpr const char *kRemovalExtension = "{4A0C4E2B-6D55-4B1E-9C1A-3F6B7A0E5D21}";
// The picture filters (core/picturefx.h): the settings, and the original the finished picture of the blip was made from.
constexpr const char *kPictureFxExtension = "{7C1D5E90-2B3A-4F68-A1D4-5E8B9C0F3A62}";
// (its own namespace: the filters are new, and no released file has them under the removal's)
constexpr const char *kPictureFxNamespace = "http://jeffoffice.com/ns/picturefx/2026";
// The finished picture a file carries for other programs (beside the original and the mask) has the pixels it needs at this many to the inch where it is shown, no more.
constexpr double kRemovalFinishedDpi = 220;
constexpr const char *kRemovalNamespace = "http://jeffoffice.com/ns/removal/2026";

// A position or size in EMU: the position anywhere in the page's reach, the size
// (a frame's extent) not below nothing.
qint64 position(double points);
qint64 extent(double points);
// A number rounded to a whole one: 0 for what is not a number, and none beyond a quadrillion.
qint64 rounded(double value);
// An angle in degrees as 60,000ths of a degree, from 0 up to a full turn.
qint64 angle(double degrees);
// A share (1 is all) as 100,000ths of a percent.
qint64 percent(double fraction);

// The extension that marks an object as only decoration, to go inside its p:cNvPr (programs that don't know it leave it alone).
// The mark for a picture that only decorates, in an extension list; `more` (if any) writes other extensions in the same list, before it closes.
void writeDecorative(QXmlStreamWriter &w, const std::function<void()> &more = {});

// The text of an element or an attribute: what XML 1.0 cannot hold (control
// characters, lone surrogates, U+FFFE and U+FFFF) left out.
QString clean(const QString &text);

// The color a ColorRef stands for, with the scheme the context gives; invalid for none.
QColor resolve(const ColorRef &color, const DrawingWriteContext &ctx);
// <a:srgbClr val="RRGGBB"/>, with <a:alpha> inside it where the color is not whole:
// `transparency` is added to the color's own.
void writeColor(QXmlStreamWriter &w, const QColor &color, double transparency = 0);

// A run's a:effectLst: the list as the file had it when it still has it, else
// written from the effects themselves in the schema's order (an empty list for
// effects that say there are none).
void writeTextEffects(QXmlStreamWriter &w, const TextEffects &fx);

// The id of the relationship from the part being written to `target`, made
// the first time. An internal target is a part name. `type` is the last word
// of a relationship type of the standard ("image"), or a whole type URI.
QString relate(DrawingWriteContext &ctx, const QString &type, const QString &target, bool external = false);
// The relationship to a picture (the part is stored once for an image id);
// empty if the context has no package or the picture has no bytes.
QString relatePicture(DrawingWriteContext &ctx, const QString &imageId);
// The same for picture bytes with no image id (a picture bullet's): stored once however many paragraphs use them.
QString relatePictureBytes(DrawingWriteContext &ctx, const QByteArray &bytes);
// A picture bullet's a:buBlip element (the picture stored once); false, with nothing written, where there is no picture or it can't be stored.
bool writePictureBullet(QXmlStreamWriter &w, DrawingWriteContext &ctx, const QByteArray &picture);
// The relationship to a picture's SVG (stored once for an image id, beside the
// PNG relatePicture stores for it); empty when the picture is not an SVG, or
// the context has no package.
QString relateSvg(DrawingWriteContext &ctx, const QString &imageId);
// An extension of a picture's blip that another program wrote, with the parts it points at, written as it was read (false, and nothing written, when its parts can't be).
bool writeKeptBlipExtension(QXmlStreamWriter &w, DrawingWriteContext &ctx, const PictureItem::KeptBlipExtension &kept);
// The relationship to an address a hyperlink goes to.
QString relateAddress(DrawingWriteContext &ctx, const QString &address);
// What an a:hlinkClick for a link says: its relationship (empty for a jump inside the show) and its action. False when the link can't be written: a jump to a slide
// the presentation doesn't have, or a link with no address.
// Writes a click kept from a file (Item::keptClick, tp::KeptClick) as it was, with a relationship of its own for the address it names. Nothing for a writer with no slides.
// `sound`, when set, writes the click's sound inside it, before anything else it holds (a:snd comes first).
void writeKeptClick(QXmlStreamWriter &w, DrawingWriteContext &ctx, const QString &kept, const std::function<void()> &sound = {});
// The action a link element is written with: the one it had (see extrasOfClick) when it is a link to another presentation like the one `action` says, else `action`.
QString actionWithExtras(const QString &action, const QString &extras);
// The rest of a link element: the attributes its `extras` had besides the relationship id and the action, then what was inside it.
void writeLinkExtras(QXmlStreamWriter &w, const QString &extras, const std::function<void()> &sound = {});
// The relationship of the sound a click plays (Item::clickSoundMedia), its part stored once beside the pictures; empty when its bytes can't be had.
QString relateSound(DrawingWriteContext &ctx, const QString &mediaId);
bool linkClickParts(DrawingWriteContext &ctx, const QString &link, QString *rId, QString *action);
// The relationships of the movie or sound a picture plays: `link` for its
// a:videoFile or a:audioFile, and `copy` for the p14:media that says the file
// holds it (empty when the picture links to it outside). Both empty when it
// plays none, or its media can't be had.
// `captions` are the relationships of its caption tracks (the language, and the relationship id), the parts of which are written
// beside the movie.
struct MediaRelations {
    QString link, copy;
    QVector<QPair<QString, QString>> captions;
};
MediaRelations relateMedia(DrawingWriteContext &ctx, const PictureItem &p);

} // namespace jp::office::dmlwrite
