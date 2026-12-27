// What the files that write DrawingML share (drawingml_write_util.h).

#include "office/drawingml_write_util.h"
#include "core/items.h"
#include "core/svg.h"
#include "office/hyperlink.h"
#include "office/package.h"

#include "office/drawingml_style.h"
#include "office/xml.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QImage>
#include <QPainter>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <algorithm>
#include <cmath>

namespace jp::office::dmlwrite {

namespace {

constexpr double kMaxPoint = 1e6;     // points: as far as the reading takes a position or a size

// The extension of a picture's file, and what the package calls its type.
struct MediaKind {
    const char *extension, *contentType;
};

MediaKind mediaKindOf(const QString &format)
{
    if (format == QLatin1String("png")) return {"png", "image/png"};
    if (format == QLatin1String("jpeg") || format == QLatin1String("jpg")) return {"jpeg", "image/jpeg"};
    if (format == QLatin1String("gif")) return {"gif", "image/gif"};
    if (format == QLatin1String("bmp")) return {"bmp", "image/bmp"};
    if (format == QLatin1String("tiff") || format == QLatin1String("tif")) return {"tiff", "image/tiff"};
    if (format == QLatin1String("emf")) return {"emf", "image/x-emf"};
    if (format == QLatin1String("wmf")) return {"wmf", "image/x-wmf"};
    return {nullptr, nullptr};
}

// A vector picture the presentation program has no use for, drawn as pixels. A drawing that takes more than a drawing may to draw (see svg::drawsWithin) is not drawn: its raster is the gray
// box that stands in its place on screen (the picture's own bytes are kept in the file beside it).
QByteArray rasterOf(const QByteArray &svg)
{
    const auto renderer = svg::openRenderer(svg);
    if (renderer && !renderer->isValid()) return QByteArray();
    QSizeF size = renderer ? QSizeF(renderer->defaultSize()) : QSizeF(svg::declaredSize(svg));
    if (size.isEmpty()) size = QSizeF(512, 512);
    const double scale = 2048.0 / std::max(size.width(), size.height());
    const QSize px(std::max(1, int(size.width() * scale)), std::max(1, int(size.height() * scale)));
    QImage image;
    if (renderer && svg::drawsWithin(svg, px)) {
        image = QImage(px, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        renderer->render(&painter);
        painter.end();
    } else {
        const double small = 256.0 / std::max(px.width(), px.height());
        image = QImage(QSize(std::max(1, int(px.width() * small)), std::max(1, int(px.height() * small))), QImage::Format_ARGB32);
        image.fill(QColor(236, 236, 236));
    }
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

} // namespace

qint64 position(double points)
{
    return pointsToEmu(std::isfinite(points) ? std::clamp(points, -kMaxPoint, kMaxPoint) : 0.0);
}

qint64 extent(double points)
{
    return std::max<qint64>(0, position(points));
}

qint64 rounded(double value)
{
    return std::isfinite(value) ? std::llround(std::clamp(value, -1e15, 1e15)) : 0;
}

qint64 angle(double degrees)
{
    if (!std::isfinite(degrees)) return 0;
    double d = std::fmod(degrees, 360.0);
    if (d < 0) d += 360;
    const qint64 v = rounded(d * 60000.0);
    return v >= 21600000 ? 0 : v;
}

qint64 percent(double fraction)
{
    return rounded(fraction * 100000.0);
}

void writeDecorative(QXmlStreamWriter &w, const std::function<void()> &more)
{
    w.writeStartElement(QStringLiteral("a:extLst"));
    w.writeStartElement(QStringLiteral("a:ext"));
    w.writeAttribute(QStringLiteral("uri"), QStringLiteral("{C183D7F6-B498-43B3-948B-1728B52AA6E4}"));
    w.writeStartElement(QStringLiteral("adec:decorative"));
    w.writeAttribute(QStringLiteral("xmlns:adec"), QStringLiteral("http://schemas.microsoft.com/office/drawing/2017/decorative"));
    w.writeAttribute(QStringLiteral("val"), QStringLiteral("1"));
    w.writeEndElement();
    w.writeEndElement();
    if (more) more();
    w.writeEndElement();
}

QString clean(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        const ushort u = c.unicode();
        if (c.isHighSurrogate() && i + 1 < text.size() && text[i + 1].isLowSurrogate()) {
            out += c;
            out += text[++i];
        } else if (u == '\t' || u == '\n' || u == '\r' || (u >= 0x20 && (u < 0xD800 || u > 0xDFFF) && u != 0xFFFE && u != 0xFFFF)) {
            out += c;
        }
    }
    return out;
}

QColor resolve(const ColorRef &color, const DrawingWriteContext &ctx)
{
    if (color.isNone()) return QColor();
    QColor c = color.resolve(ctx.colors);
    // A context with no scheme of its own: the program's first.
    if (!c.isValid() && color.kind() == ColorRef::Scheme) c = color.resolve(builtinColorSchemes().value(0));
    return c;
}

void writeColor(QXmlStreamWriter &w, const QColor &color, double transparency)
{
    w.writeStartElement(QStringLiteral("a:srgbClr"));
    w.writeAttribute(QStringLiteral("val"), color.name(QColor::HexRgb).mid(1).toUpper());
    const double whole = color.alphaF() * (1.0 - std::clamp(transparency, 0.0, 1.0));
    if (whole < 0.99995) {
        w.writeStartElement(QStringLiteral("a:alpha"));
        w.writeAttribute(QStringLiteral("val"), QString::number(std::clamp<qint64>(percent(whole), 0, 100000)));
        w.writeEndElement();
    }
    w.writeEndElement();
}

void writeTextEffects(QXmlStreamWriter &w, const TextEffects &fx)
{
    // As the file had it: its tokens, with the prefixes it wrote them in (the part declares them).
    if (!fx.xml.isEmpty()) {
        QXmlStreamReader check(fx.xml);
        check.setNamespaceProcessing(false);
        while (!check.atEnd()) check.readNext();
        if (!check.hasError()) {
            QXmlStreamReader in(fx.xml);
            in.setNamespaceProcessing(false);
            // (token by token: with no namespaces processed, the reader's own copy would drop the prefix)
            while (!in.atEnd()) {
                in.readNext();
                if (in.tokenType() == QXmlStreamReader::StartElement) {
                    w.writeStartElement(in.qualifiedName().toString());
                    for (const QXmlStreamAttribute &a : in.attributes()) w.writeAttribute(a.qualifiedName().toString(), a.value().toString());
                } else if (in.tokenType() == QXmlStreamReader::EndElement) {
                    w.writeEndElement();
                }
            }
            return;
        }
    }
    // Effects that say there are none: a list with nothing in it, so that a run takes off what its style gives.
    if (!fx.any()) {
        w.writeStartElement(QStringLiteral("a:effectLst"));
        w.writeEndElement();
        return;
    }
    auto shadow = [&](const char *tag, const TextShadow &s, bool outer) {
        w.writeStartElement(QLatin1String(tag));
        w.writeAttribute(QStringLiteral("blurRad"), QString::number(extent(s.blur)));
        w.writeAttribute(QStringLiteral("dist"), QString::number(extent(s.distance)));
        w.writeAttribute(QStringLiteral("dir"), QString::number(angle(s.angle)));
        if (s.sx != 1) w.writeAttribute(QStringLiteral("sx"), QString::number(percent(s.sx)));
        if (s.sy != 1) w.writeAttribute(QStringLiteral("sy"), QString::number(percent(s.sy)));
        if (s.kx != 0) w.writeAttribute(QStringLiteral("kx"), QString::number(angle(s.kx)));
        if (s.ky != 0) w.writeAttribute(QStringLiteral("ky"), QString::number(angle(s.ky)));
        if (outer) {
            w.writeAttribute(QStringLiteral("algn"), s.align);
            w.writeAttribute(QStringLiteral("rotWithShape"), QStringLiteral("0"));
        }
        writeColor(w, s.color);
        w.writeEndElement();
    };
    w.writeStartElement(QStringLiteral("a:effectLst"));
    if (fx.glow.on) {
        w.writeStartElement(QStringLiteral("a:glow"));
        w.writeAttribute(QStringLiteral("rad"), QString::number(extent(fx.glow.radius)));
        writeColor(w, fx.glow.color);
        w.writeEndElement();
    }
    if (fx.inner.on) shadow("a:innerShdw", fx.inner, false);
    if (fx.outer.on) shadow("a:outerShdw", fx.outer, true);
    if (fx.reflection.on) {
        const TextReflection &r = fx.reflection;
        w.writeStartElement(QStringLiteral("a:reflection"));
        w.writeAttribute(QStringLiteral("blurRad"), QString::number(extent(r.blur)));
        w.writeAttribute(QStringLiteral("stA"), QString::number(percent(r.startAlpha)));
        w.writeAttribute(QStringLiteral("stPos"), QString::number(percent(r.startPos)));
        w.writeAttribute(QStringLiteral("endA"), QString::number(percent(r.endAlpha)));
        w.writeAttribute(QStringLiteral("endPos"), QString::number(percent(r.endPos)));
        w.writeAttribute(QStringLiteral("dist"), QString::number(extent(r.distance)));
        w.writeAttribute(QStringLiteral("dir"), QString::number(angle(r.angle)));
        w.writeAttribute(QStringLiteral("fadeDir"), QString::number(angle(r.fadeAngle)));
        w.writeAttribute(QStringLiteral("sx"), QString::number(percent(r.sx)));
        w.writeAttribute(QStringLiteral("sy"), QString::number(percent(r.sy)));
        if (r.kx != 0) w.writeAttribute(QStringLiteral("kx"), QString::number(angle(r.kx)));
        if (r.ky != 0) w.writeAttribute(QStringLiteral("ky"), QString::number(angle(r.ky)));
        w.writeAttribute(QStringLiteral("algn"), r.align);
        w.writeAttribute(QStringLiteral("rotWithShape"), QStringLiteral("0"));
        w.writeEndElement();
    }
    if (fx.softEdge > 0) {
        w.writeStartElement(QStringLiteral("a:softEdge"));
        w.writeAttribute(QStringLiteral("rad"), QString::number(extent(fx.softEdge)));
        w.writeEndElement();
    }
    w.writeEndElement();
}

QString relate(DrawingWriteContext &ctx, const QString &type, const QString &target, bool external)
{
    if (!ctx.package || ctx.part.isEmpty() || target.isEmpty()) return QString();
    const QString key = type + (external ? QLatin1String(" external ") : QLatin1String(" internal ")) + target;
    const auto known = ctx.relations.constFind(key);
    if (known != ctx.relations.constEnd()) return *known;
    const QString uri = type.contains(QLatin1String("://")) ? type : QString(ns::R) + QLatin1Char('/') + type;
    const QString id = ctx.package->addRelationship(ctx.part, uri, target, external);
    ctx.relations.insert(key, id);
    return id;
}

// The part a picture's bytes are stored in (one for each key: the picture stays once however many times it is named), and the relationship to it.
static QString relateImage(DrawingWriteContext &ctx, const QString &key, QByteArray bytes, QString format)
{
    QString part = ctx.mediaParts->value(key);
    if (part.isEmpty()) {
        if (bytes.isEmpty()) return QString();
        // What the bytes are, whatever the format named, else the name.
        const QString sniffed = imageFormat(bytes);
        format = sniffed.isEmpty() ? format.toLower() : sniffed;
        if (format == QLatin1String("svg")) {
            bytes = ctx.rasterizer ? ctx.rasterizer(bytes) : rasterOf(bytes);
            format = QStringLiteral("png");
        }
        const MediaKind kind = mediaKindOf(format);
        if (!kind.extension || bytes.isEmpty()) return QString();
        int n = ctx.mediaParts->size() + 1;
        const QStringList taken = ctx.mediaParts->values();
        do {
            part = QStringLiteral("/ppt/media/image%1.%2").arg(n++).arg(QLatin1String(kind.extension));
        } while (taken.contains(part));
        ctx.package->addDefault(QLatin1String(kind.extension), QLatin1String(kind.contentType));
        ctx.package->addPart(part, bytes, QLatin1String(kind.contentType));
        ctx.mediaParts->insert(key, part);
    }
    return relate(ctx, QStringLiteral("image"), part);
}

QString relatePicture(DrawingWriteContext &ctx, const QString &imageId)
{
    if (!ctx.package || !ctx.mediaParts || !ctx.imageBytes || imageId.isEmpty()) return QString();
    if (const QString part = ctx.mediaParts->value(imageId); !part.isEmpty()) return relate(ctx, QStringLiteral("image"), part);
    QString format;
    const QByteArray bytes = ctx.imageBytes(imageId, &format);
    return relateImage(ctx, imageId, bytes, format);
}

QString relatePictureBytes(DrawingWriteContext &ctx, const QByteArray &bytes)
{
    if (!ctx.package || !ctx.mediaParts || bytes.isEmpty()) return QString();
    // (a bullet's picture has no image id: it is kept under its own key, the bytes' hash)
    return relateImage(ctx, QStringLiteral("bytes:") + QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex()), bytes, QString());
}

QString relateSvg(DrawingWriteContext &ctx, const QString &imageId)
{
    if (!ctx.package || !ctx.mediaParts || !ctx.imageBytes || imageId.isEmpty()) return QString();
    const QString key = QStringLiteral("svg:") + imageId;
    QString part = ctx.mediaParts->value(key);
    if (part.isEmpty()) {
        QString format;
        const QByteArray bytes = ctx.imageBytes(imageId, &format);
        // What the bytes are, whatever the format named, else the name.
        const QString sniffed = imageFormat(bytes);
        if (bytes.isEmpty() || (sniffed.isEmpty() ? format.toLower() : sniffed) != QLatin1String("svg")) return QString();
        int n = ctx.mediaParts->size() + 1;
        const QStringList taken = ctx.mediaParts->values();
        do {
            part = QStringLiteral("/ppt/media/image%1.svg").arg(n++);
        } while (taken.contains(part));
        ctx.package->addDefault(QStringLiteral("svg"), QStringLiteral("image/svg+xml"));
        ctx.package->addPart(part, bytes, QStringLiteral("image/svg+xml"));
        ctx.mediaParts->insert(key, part);
    }
    return relate(ctx, QStringLiteral("image"), part);
}

QString relateAddress(DrawingWriteContext &ctx, const QString &address)
{
    return relate(ctx, QStringLiteral("hyperlink"), address, true);
}

bool writeKeptBlipExtension(QXmlStreamWriter &w, DrawingWriteContext &ctx, const PictureItem::KeptBlipExtension &kept)
{
    if (!ctx.package || !ctx.mediaParts || ctx.part.isEmpty() || kept.xml.isEmpty()) return false;
    // The parts first: nothing is written for an extension whose parts can't be.
    QStringList ids;
    for (const PictureItem::KeptBlipExtension::Part &part : kept.parts) {
        const QString key = QStringLiteral("kept:") + QString::fromLatin1(QCryptographicHash::hash(part.bytes, QCryptographicHash::Sha1).toHex()) + QLatin1Char(' ') + part.contentType;
        QString name = ctx.mediaParts->value(key);
        if (name.isEmpty()) {
            if (part.bytes.isEmpty() || part.contentType.isEmpty() || part.relationType.isEmpty()) return false;
            QString extension = part.extension;
            extension.remove(QRegularExpression(QStringLiteral("[^A-Za-z0-9]")));
            if (extension.isEmpty()) extension = QStringLiteral("bin");
            int n = ctx.mediaParts->size() + 1;
            const QStringList taken = ctx.mediaParts->values();
            do {
                name = QStringLiteral("/ppt/media/image%1.%2").arg(n++).arg(extension);
            } while (taken.contains(name));
            // (an Override for this one part when its extension means another type for other parts: never a default others would be read by)
            // (a name the package can't hold, or one it would read as relationships, leaves the picture as if it had no kept part)
            if (extension.compare(QLatin1String("rels"), Qt::CaseInsensitive) == 0) return false;
            ctx.package->addPart(name, part.bytes, part.contentType);
            if (!ctx.package->hasPart(name)) return false;
            ctx.mediaParts->insert(key, name);
        }
        const QString id = relate(ctx, part.relationType, name);
        if (id.isEmpty()) return false;
        ids << id;
    }
    QString xml = kept.xml;
    for (int i = 0; i < ids.size(); ++i) xml.replace(QStringLiteral("\"@@rel%1@@\"").arg(i), QLatin1Char('"') + ids[i] + QLatin1Char('"'));
    const QString wrapped = QStringLiteral("<k xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">") + xml + QStringLiteral("</k>");
    {
        // (read through once first: nothing is written for text that is not well formed)
        QXmlStreamReader check(wrapped);
        while (!check.atEnd()) check.readNext();
        if (check.hasError()) return false;
    }
    QXmlStreamReader in(wrapped);
    in.readNext();
    in.readNext();
    in.readNext();   // (past the wrapper's start, on the extension)
    int depth = 0;
    while (!in.atEnd() && !in.hasError()) {
        if (in.isStartElement()) {
            // (by the names as the file wrote them: the writer's own namespace handling would rename the prefixes)
            w.writeStartElement(in.qualifiedName().toString());
            for (const QXmlStreamNamespaceDeclaration &d : in.namespaceDeclarations())
                w.writeAttribute(d.prefix().isEmpty() ? QStringLiteral("xmlns") : QStringLiteral("xmlns:") + d.prefix().toString(), d.namespaceUri().toString());
            for (const QXmlStreamAttribute &a : in.attributes()) w.writeAttribute(a.qualifiedName().toString(), a.value().toString());
            ++depth;
        } else if (in.isEndElement()) {
            if (--depth < 0) break;
            w.writeEndElement();
        } else if (in.isCharacters() && depth > 0) {
            w.writeCharacters(in.text().toString());
        }
        in.readNext();
    }
    return true;
}

void writeKeptClick(QXmlStreamWriter &w, DrawingWriteContext &ctx, const QString &kept, const std::function<void()> &sound)
{
    if (ctx.slideCount <= 0 || kept.isEmpty()) return;
    const QString target = kept.section(QChar(0x1F), 0, 0);
    QString xml = kept.section(QChar(0x1F), 1);
    const QString name = xml.startsWith(QLatin1String("<a:hlinkHover")) ? QStringLiteral("<a:hlinkHover") : QStringLiteral("<a:hlinkClick");
    if (!xml.startsWith(name)) return;
    if (!target.isEmpty())
        if (const QString rId = relateAddress(ctx, target); !rId.isEmpty()) xml.insert(name.size(), QStringLiteral(" r:id=\"%1\"").arg(rId));
    QXmlStreamReader in(QStringLiteral("<k xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">") + xml + QStringLiteral("</k>"));
    in.readNext();
    in.readNext();
    in.readNext();   // (past the wrapper's start)
    int depth = 0;
    bool soundDone = !sound;
    while (!in.atEnd() && !(in.isEndElement() && in.name() == QLatin1String("k"))) {
        if (in.hasError()) return;
        // (by the names as the file wrote them: the writer's own namespace handling would rename the prefixes)
        if (in.isStartElement()) {
            if (depth++ == 1 && !soundDone) sound(), soundDone = true;
            w.writeStartElement(in.qualifiedName().toString());
            for (const QXmlStreamAttribute &a : in.attributes()) w.writeAttribute(a.qualifiedName().toString(), a.value().toString());
        } else if (in.isEndElement()) {
            if (--depth == 0 && !soundDone) sound(), soundDone = true;
            w.writeEndElement();
        } else if (in.isCharacters()) {
            w.writeCharacters(in.text().toString());
        }
        in.readNext();
    }
}

QString actionWithExtras(const QString &action, const QString &extras)
{
    static const QLatin1String pres("ppaction://hlinkpres");
    if (extras.isEmpty() || !action.startsWith(pres)) return action;
    const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("\\saction=\"([^\"]*)\"")).match(extras);
    if (!m.hasMatch() || !m.captured(1).startsWith(pres)) return action;
    QString had = m.captured(1);
    had.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return had;
}

void writeLinkExtras(QXmlStreamWriter &w, const QString &extras, const std::function<void()> &sound)
{
    if (extras.isEmpty()) {
        if (sound) sound();
        return;
    }
    bool soundDone = !sound;
    QXmlStreamReader in(QStringLiteral("<k xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">") + extras + QStringLiteral("</k>"));
    in.readNext();
    in.readNext();
    in.readNext();   // (past the wrapper's start, on the element)
    int depth = 0;
    while (!in.atEnd()) {
        if (in.hasError()) return;
        if (in.isStartElement()) {
            if (depth++ == 0) {
                for (const QXmlStreamAttribute &a : in.attributes()) {
                    const QString name = a.qualifiedName().toString();
                    if (name != QLatin1String("action") && name != QLatin1String("r:id")) w.writeAttribute(name, a.value().toString());
                }
            } else {
                if (!soundDone) sound(), soundDone = true;
                w.writeStartElement(in.qualifiedName().toString());
                for (const QXmlStreamAttribute &a : in.attributes()) w.writeAttribute(a.qualifiedName().toString(), a.value().toString());
            }
        } else if (in.isEndElement()) {
            if (--depth <= 0) {
                if (!soundDone) sound();
                return;
            }
            w.writeEndElement();
        } else if (in.isCharacters() && depth > 0) {
            w.writeCharacters(in.text().toString());
        }
        in.readNext();
    }
}

bool linkClickParts(DrawingWriteContext &ctx, const QString &link, QString *rId, QString *action)
{
    action->clear();
    rId->clear();
    // A writer with no slides (a word processor's or a publication's) writes an address and nothing else, as it always has.
    if (ctx.slideCount <= 0) {
        *rId = relateAddress(ctx, link);
        return !rId->isEmpty();
    }
    const LinkTarget t = parseLink(link);
    static const QLatin1String jump("ppaction://hlinkshowjump?jump=");
    switch (t.kind) {
    case LinkKind::Next: *action = jump + QLatin1String("nextslide"); return true;
    case LinkKind::Previous: *action = jump + QLatin1String("previousslide"); return true;
    case LinkKind::First: *action = jump + QLatin1String("firstslide"); return true;
    case LinkKind::Last: *action = jump + QLatin1String("lastslide"); return true;
    case LinkKind::EndShow: *action = jump + QLatin1String("endshow"); return true;
    case LinkKind::LastViewed: *action = jump + QLatin1String("lastslideviewed"); return true;
    case LinkKind::CustomShow:
        *action = QStringLiteral("ppaction://customshowjump?id=%1").arg(t.slide) + (t.back ? QStringLiteral("&return=true") : QString());
        return true;
    case LinkKind::Deck:
        *rId = relateAddress(ctx, t.address);
        if (!rId->isEmpty()) *action = QStringLiteral("ppaction://hlinkpres?slideindex=1&slidetitle=");
        return !rId->isEmpty();
    case LinkKind::Slide:
        // A jump to a slide that is no longer there can't be written: it is counted, and the save says so.
        if (t.slide > ctx.slideCount) {
            if (ctx.droppedLinks) ++*ctx.droppedLinks;
            return false;
        }
        *rId = relate(ctx, QStringLiteral("slide"), QStringLiteral("/ppt/slides/slide%1.xml").arg(t.slide), false);
        *action = QStringLiteral("ppaction://hlinksldjump");
        return !rId->isEmpty();
    case LinkKind::File:
        *action = QStringLiteral("ppaction://hlinkfile");
        break;
    default:
        break;
    }
    *rId = relateAddress(ctx, link);
    if (rId->isEmpty()) action->clear();
    return !rId->isEmpty();
}

// The part a movie's or sound's bytes are stored in, once for each media id, beside the pictures, as the presentation program does; empty when there are no bytes.
static QString mediaPart(DrawingWriteContext &ctx, const QString &mediaId, bool video)
{
    if (mediaId.isEmpty() || !ctx.package || !ctx.mediaParts || !ctx.mediaBytes) return QString();
    const QString key = QStringLiteral("media:") + mediaId;
    QString part = ctx.mediaParts->value(key);
    if (part.isEmpty()) {
        QString contentType, extension;
        const QByteArray bytes = ctx.mediaBytes(mediaId, &contentType, &extension);
        static const QRegularExpression plain(QStringLiteral("^[a-z0-9]{1,8}$"));
        extension = extension.toLower();
        if (!plain.match(extension).hasMatch()) extension = QStringLiteral("bin");
        if (contentType.isEmpty()) contentType = video ? QStringLiteral("video/unknown") : QStringLiteral("audio/unknown");
        if (!bytes.isEmpty()) {
            const QStringList taken = ctx.mediaParts->values();
            int n = 1;
            do {
                part = QStringLiteral("/ppt/media/media%1.%2").arg(n++).arg(extension);
            } while (taken.contains(part));
            ctx.package->addPart(part, bytes, contentType);
            ctx.mediaParts->insert(key, part);
        }
    }
    return part;
}

QString relateSound(DrawingWriteContext &ctx, const QString &mediaId)
{
    const QString part = mediaPart(ctx, mediaId, false);
    return part.isEmpty() ? QString() : relate(ctx, QStringLiteral("audio"), part);
}

MediaRelations relateMedia(DrawingWriteContext &ctx, const PictureItem &p)
{
    MediaRelations r;
    const bool video = p.mediaKind == QLatin1String("video");
    if (!video && p.mediaKind != QLatin1String("audio")) return r;
    const QString type = video ? QStringLiteral("video") : QStringLiteral("audio");
    if (const QString part = mediaPart(ctx, p.mediaId, video); !part.isEmpty()) {
        r.link = relate(ctx, type, part);
        r.copy = relate(ctx, QStringLiteral("http://schemas.microsoft.com/office/2007/relationships/media"), part);
        // The caption tracks: each file a part of its own, related from the slide.
        for (const PictureItem::Caption &c : p.mediaCaptions) {
            const QString captionKey = QStringLiteral("media:") + c.mediaId;
            QString captionPart = ctx.mediaParts->value(captionKey);
            if (captionPart.isEmpty()) {
                QString contentType, extension;
                const QByteArray bytes = ctx.mediaBytes(c.mediaId, &contentType, &extension);
                static const QRegularExpression plainName(QStringLiteral("^[a-z0-9]{1,8}$"));
                extension = extension.toLower();
                if (!plainName.match(extension).hasMatch()) extension = QStringLiteral("bin");
                if (bytes.isEmpty()) continue;
                if (contentType.isEmpty()) contentType = QStringLiteral("application/octet-stream");
                const QStringList taken = ctx.mediaParts->values();
                int n = 1;
                do {
                    captionPart = QStringLiteral("/ppt/media/caption%1.%2").arg(n++).arg(extension);
                } while (taken.contains(captionPart));
                ctx.package->addPart(captionPart, bytes, contentType);
                ctx.mediaParts->insert(captionKey, captionPart);
            }
            r.captions.push_back({c.language, relate(ctx, QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/subTitle"), captionPart)});
        }
        return r;
    }
    if (!p.mediaLink.isEmpty()) r.link = relate(ctx, type, p.mediaLink, true);
    return r;
}

} // namespace jp::office::dmlwrite
