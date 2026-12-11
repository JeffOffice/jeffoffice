#include "io/jpubfile.h"
#include "office/package.h"
#include "office/embeddedfonts.h"
#include "core/items.h"

#include "app/recovery.h"
#include "core/comments.h"

#include "io/cfb.h"
#include "io/zip.h"
#include "office/officecrypt.h"
#include "render/metafile.h"
#include "render/pictureguard.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QDateTime>
#include <QHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QSaveFile>
#include <QtEndian>

namespace jp {

static const char *kMime = "application/x-jeffpub";

QByteArray publicationBytes(const Document &doc, const QImage &thumbnail, const QString &folder, bool embedLinks)
{
    ZipWriter z;
    z.add("mimetype", kMime);
    // A linked picture's path from the folder the file goes in is kept next
    // to its full path: it wins when the two are moved together.
    QJsonObject json = doc.toJson();
    QJsonArray imageList = json["images"].toArray();
    const QString base = folder.isEmpty() ? doc.folder : folder;
    for (int i = 0; i < imageList.size(); ++i) {
        QJsonObject io = imageList[i].toObject();
        const auto it = doc.images.constFind(io["id"].toString());
        if (it == doc.images.cend() || !it->linked) continue;
        if (!base.isEmpty() && !it->sourcePath.isEmpty()) {
            const QString relative = QDir(base).relativeFilePath(it->sourcePath);
            if (!QDir::isAbsolutePath(relative)) io["relative"] = relative;
        }
        if (embedLinks) io["copy"] = true;
        imageList[i] = io;
    }
    json["images"] = imageList;
    z.add("document.json", QJsonDocument(json).toJson(QJsonDocument::Compact));
    // The fonts a .pub stored (docs/jpub-format.md, "Stored fonts"): each record as the file had it, so that a later .pub save writes them back.
    {
        QJsonArray list;
        int n = 0;
        for (const office::EmbeddedFace &f : office::EmbeddedFonts::facesOf(&doc)) {
            if (f.part.isEmpty()) continue;
            QJsonObject o;
            o["typeface"] = f.typeface;
            o["slot"] = int(f.slot);
            if (f.hasFrame) {
                o["entryType"] = f.frame.entryType;
                o["before"] = QString::fromLatin1(f.frame.before.toBase64());
                o["head"] = QString::fromLatin1(f.frame.head.toBase64());
                o["after"] = QString::fromLatin1(f.frame.after.toBase64());
            }
            list << o;
            z.add("pubfonts/" + QByteArray::number(n++) + ".eot", f.part);
        }
        if (!list.isEmpty() || !doc.pubFontsNotKept.isEmpty() || doc.pubEmbedFonts || doc.pubEmbedSubset || doc.pubEmbedCommonFonts) {
            QJsonObject root;
            root["faces"] = list;
            root["notKept"] = QJsonArray::fromStringList(doc.pubFontsNotKept);
            if (doc.pubEmbedFonts) root["embedFonts"] = true;
            if (doc.pubEmbedSubset) root["embedSubset"] = true;
            if (doc.pubEmbedCommonFonts) root["embedCommonFonts"] = true;
            z.add("pubfonts.json", QJsonDocument(root).toJson(QJsonDocument::Compact));
        }
    }
    // Only pictures that are still used somewhere are written.
    QSet<QString> used;
    doc.forEachItem([&](Item *it, int, const QString &) {
        if (it->type() == ItemType::Picture) used.insert(static_cast<PictureItem *>(it)->imageId);
        if (!it->fill.imageId.isEmpty()) used.insert(it->fill.imageId);
    });
    walkItems(doc.extra, [&](const ItemPtr &it) {
        if (it->type() == ItemType::Picture) used.insert(static_cast<PictureItem *>(it.get())->imageId);
        if (!it->fill.imageId.isEmpty()) used.insert(it->fill.imageId);
    });
    for (const auto &p : doc.pages) used.insert(p->background.imageId);
    for (const auto &m : doc.masters) used.insert(m->background.imageId);
    for (const auto &b : doc.biz) used.insert(b.logoImageId);
    for (auto it = doc.images.cbegin(); it != doc.images.cend(); ++it) {
        if (!used.contains(it.key())) continue;
        if ((!it->linked || it->keepsCopy || embedLinks) && !it->bytes.isEmpty()) {
            z.add("images/" + it.key() + "." + it->format, it->bytes);
        } else if (it->linked) {
            // A link without a stored copy keeps only a small picture of it.
            ImageData made;
            if (it->preview.isEmpty()) {
                made = *it;
                made.makePreview();
            }
            const ImageData &p = it->preview.isEmpty() ? made : *it;
            if (!p.preview.isEmpty()) z.add("previews/" + it.key() + "." + p.previewFormat, p.preview);
        }
    }
    if (!thumbnail.isNull()) {
        QByteArray png;
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        thumbnail.save(&b, "PNG");
        z.add("thumbnail.png", png);
    }
    return z.finish();
}

bool saveRecoveryCopy(const Document &doc, const QString &copy, const QString &docPath, const QString &title, QString *error)
{
    auto save = [&](const QString &path, QString *err) {
        return savePublication(doc, path, QImage(), err, false, docPath.isEmpty() ? QString() : QFileInfo(docPath).absolutePath());
    };
    return recovery::write(save, copy, docPath, title, error);
}

bool savePublication(const Document &doc, const QString &path, const QImage &thumbnail, QString *error, bool embedLinks, const QString &folder, const QString &password)
{
    QSaveFile f(path);
    // Some sync and security tools refuse the temporary file; write in place then.
    f.setDirectWriteFallback(true);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    QByteArray bytes = publicationBytes(doc, thumbnail, folder.isEmpty() ? QFileInfo(path).absolutePath() : folder, embedLinks);
    if (!password.isEmpty()) bytes = office::encryptPackage(bytes, password);
    if (bytes.isEmpty()) {
        if (error) *error = QCoreApplication::translate("Import", "The file couldn't be protected with the password.");
        return false;
    }
    f.write(bytes);
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

// The stored fonts a .pub held, as a .jpub carries them: taken as a .pub's are (the same limits, a license that forbids embedding kept and never drawn with), so
// that a .pub save writes them back. What can't be taken is named in pubFontsNotKept, which the next .pub save says.
static void keepFontsOf(Document &doc, const QMap<QString, QByteArray> &entries)
{
    const QByteArray raw = entries.value(QStringLiteral("pubfonts.json"));
    if (raw.isEmpty()) return;
    const QJsonObject root = QJsonDocument::fromJson(raw).object();
    doc.pubEmbedFonts = root.value(QLatin1String("embedFonts")).toBool();
    doc.pubEmbedSubset = root.value(QLatin1String("embedSubset")).toBool();
    doc.pubEmbedCommonFonts = root.value(QLatin1String("embedCommonFonts")).toBool();
    for (const QJsonValue &v : root.value(QLatin1String("notKept")).toArray())
        if (doc.pubFontsNotKept.size() < 2 * kMaxEmbeddedFonts) doc.pubFontsNotKept << v.toString().left(255);
    office::EmbeddedFontLimits limits;
    limits.keepForbidden = true;
    office::EmbeddedFaceIntake intake(limits);
    const QJsonArray list = root.value(QLatin1String("faces")).toArray();
    QStringList names;
    for (int i = 0; i < list.size() && i < limits.tried; ++i) {
        const QJsonObject o = list[i].toObject();
        const QByteArray part = entries.value(QStringLiteral("pubfonts/%1.eot").arg(i));
        const QString name = o.value(QLatin1String("typeface")).toString().left(limits.nameChars);
        names << name;
        if (part.isEmpty()) continue;
        office::PartFrame frame;
        const bool framed = o.contains(QLatin1String("head"));
        if (framed) {
            frame.entryType = o.value(QLatin1String("entryType")).toInt();
            frame.before = QByteArray::fromBase64(o.value(QLatin1String("before")).toString().toLatin1());
            frame.head = QByteArray::fromBase64(o.value(QLatin1String("head")).toString().toLatin1());
            frame.after = QByteArray::fromBase64(o.value(QLatin1String("after")).toString().toLatin1());
        }
        intake.add(name, o.value(QLatin1String("slot")).toInt(-1), part, framed ? &frame : nullptr);
    }
    QVector<office::EmbeddedFace> faces = intake.take(nullptr);
    // (a face that was listed and is not here could not be taken: its name is kept to be said)
    QStringList taken;
    for (const office::EmbeddedFace &f : faces) taken << f.typeface;
    for (const QString &n : std::as_const(names)) {
        const int at = int(taken.indexOf(n));
        if (at >= 0) taken.removeAt(at);
        else if (doc.pubFontsNotKept.size() < 2 * kMaxEmbeddedFonts) doc.pubFontsNotKept << n;
    }
    if (list.size() > limits.tried && doc.pubFontsNotKept.size() < 2 * kMaxEmbeddedFonts) doc.pubFontsNotKept << QString();
    if (!faces.isEmpty()) doc.fontAliases = office::EmbeddedFonts::use(&doc, std::move(faces));
}

std::unique_ptr<Document> publicationFromBytes(const QByteArray &bytes, QString *error, const QString &folder, bool readLinks)
{
    QMap<QString, QByteArray> entries;
    if (!readZip(bytes, entries, error)) return nullptr;
    if (!entries.contains("document.json")) {
        if (error) *error = QCoreApplication::translate("Import", "The file has no publication content.");
        return nullptr;
    }
    QJsonParseError pe;
    const QJsonDocument jd = QJsonDocument::fromJson(entries["document.json"], &pe);
    if (jd.isNull()) {
        if (error) *error = QCoreApplication::translate("Import", "The publication content is damaged: %1").arg(pe.errorString());
        return nullptr;
    }
    auto doc = std::make_unique<Document>();
    doc->images.clear();
    doc->folder = folder;
    doc->fromJson(jd.object());
    // A stranger's file may hold more comments than anyone wrote: they are held to the limits (core/comments.h).
    comments::limitComments(*doc);
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        const bool preview = it.key().startsWith("previews/");
        if (!preview && !it.key().startsWith("images/")) continue;
        const QString file = it.key().mid(preview ? 9 : 7);
        const QString id = file.section('.', 0, 0);
        ImageData &d = doc->images[id];
        if (preview) {
            d.preview = it.value();
            d.previewFormat = file.section('.', 1);
            continue;
        }
        d.bytes = it.value();
        if (d.format.isEmpty()) d.format = file.section('.', 1);
        // A stranger's file may hold an SVG that draws from a file on this
        // computer, or one built to stall the drawing: it is held to what any
        // picture added is (Document::addImage), and shows as missing.
        if ((d.format.compare(QLatin1String("svg"), Qt::CaseInsensitive) == 0 || d.bytes.left(2048).contains("<svg")) && !svgIsSafe(d.bytes)) {
            d.bytes.clear();
            continue;
        }
        // (A picture's size is learned from its header, never from its pixels: those are decoded when it is drawn, within the cache's budget, and a header that declares
        // more than a picture may have leaves the picture out. Only a kind that gives no size in its header is decoded here, and not kept.)
        if (!d.pixelSize.isValid()) {
            if (pictureHeaderTooBig(d.bytes)) {
                d.bytes.clear();
                continue;
            }
            d.pixelSize = pictureHeaderSize(d.bytes);
            if (!d.pixelSize.isValid()) {
                d.pixelSize = d.image().size();
                d.cache = QImage();
            }
        }
    }
    // Only the files in the publication's own folder are read for the links
    // it names; the rest wait until the user asks for them.
    doc->fromFile = true;
    for (auto &image : doc->images)
        if (image.linked) image.followed = false;
    doc->refreshLinks(readLinks);
    keepFontsOf(*doc, entries);
    return doc;
}

std::unique_ptr<Document> loadPublication(const QString &path, QString *error, qint64 most)
{
    QByteArray bytes;
    if (!office::readWholeFile(path, &bytes, error, most)) return nullptr;
    return publicationFromBytes(bytes, error, QFileInfo(path).absolutePath());
}

// The preview picture a .pub file keeps in its summary information
// (property 17, a clipboard picture: a metafile, an enhanced metafile or a
// bitmap), drawn at most maxSide pixels across.
static QImage readThumbnail(const QString &path);

QImage pubPreviewFromSummary(const QByteArray &si, int maxSide)
{
    auto u32 = [&](qint64 o) -> quint32 { return o >= 0 && o + 4 <= si.size() ? qFromLittleEndian<quint32>(si.constData() + o) : 0; };
    if (si.size() < 48 || qFromLittleEndian<quint16>(si.constData()) != 0xFFFE) return {};
    const qint64 section = u32(44);
    const quint32 count = u32(section + 4);
    for (quint32 i = 0; i < count && i < 1000; ++i) {
        if (u32(section + 8 + qint64(i) * 8) != 17) continue;   // PIDSI_THUMBNAIL
        const qint64 at = section + qint64(u32(section + 12 + qint64(i) * 8));
        if (u32(at) != 0x47) return {};                          // VT_CF
        const qint64 size = u32(at + 4);
        if (size < 8 || at + 8 + size > si.size()) return {};
        const QByteArray cf = si.mid(at + 8, size);
        if (qint32(qFromLittleEndian<quint32>(cf.constData())) != -1) return {};   // a Windows clipboard format
        const quint32 format = qFromLittleEndian<quint32>(cf.constData() + 4);
        QByteArray data = cf.mid(8);
        QSizeF shape;
        if (format == 3 && data.size() > 8) {
            // CF_METAFILEPICT: mapping mode and the picture's size (a 16-bit
            // header), then the metafile, which has no size of its own.
            shape = QSizeF(qFromLittleEndian<qint16>(data.constData() + 2), qFromLittleEndian<qint16>(data.constData() + 4));
            data = data.mid(8);
        }
        if (format == 3 || format == 14) {
            Metafile m;
            if (!m.load(data)) return {};
            if (shape.width() <= 0 || shape.height() <= 0) return m.toImage(maxSide);
            const QSize px = shape.scaled(maxSide, maxSide, Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1));
            QImage img(px, QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::white);
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            m.play(&p, QRectF(QPointF(0, 0), px));
            return img;
        }
        if (format == 8 && data.size() > 40) {   // CF_DIB: a bitmap without its file header
            QByteArray bmp("BM");
            const quint32 header = qFromLittleEndian<quint32>(data.constData());
            const quint16 bits = qFromLittleEndian<quint16>(data.constData() + 14);
            const quint32 colors = qFromLittleEndian<quint32>(data.constData() + 32);
            const quint32 palette = (colors ? colors : bits <= 8 ? (1u << bits) : 0) * 4;
            QByteArray head(12, '\0');
            qToLittleEndian<quint32>(quint32(14 + data.size()), head.data());
            qToLittleEndian<quint32>(14 + header + palette, head.data() + 8);
            const QImage img = decodePictureWithinLimits(bmp + head + data, "BMP");
            return img.isNull() ? img : img.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        return {};
    }
    return {};
}

static QImage pubPreview(const QString &path, int maxSide)
{
    return pubPreviewFromSummary(cfb::readStream(path, QStringLiteral("\x05SummaryInformation")), maxSide);
}

QImage publicationThumbnail(const QString &path)
{
    // Kept for the session by file, date and size (lists of recent files
    // are redrawn often).
    static QHash<QString, QImage> cache;   // main thread only
    const QFileInfo fi(path);
    const QString key = path + QLatin1Char('|') + QString::number(fi.lastModified().toMSecsSinceEpoch()) + QLatin1Char('|') + QString::number(fi.size());
    if (const auto it = cache.constFind(key); it != cache.constEnd()) return *it;
    const QImage img = readThumbnail(path);
    if (cache.size() > 200) cache.clear();
    cache.insert(key, img);
    return img;
}

static QImage readThumbnail(const QString &path)
{
    // Just the thumbnail: a publication with large photos needn't be read
    // whole to show its picture in a list of files.
    QFile f(path);
    if (f.open(QIODevice::ReadOnly) && f.peek(8) == QByteArray::fromHex("D0CF11E0A1B11AE1")) {
        f.close();
        return pubPreview(path, 256);
    }
    // Read at the size it is shown (a list of files keeps up to 200 of these), and not at all when its header declares more than a picture may have.
    return decodePictureWithinLimits(readZipEntry(path, QStringLiteral("thumbnail.png")), "PNG", QSize(256, 256));
}

} // namespace jp
