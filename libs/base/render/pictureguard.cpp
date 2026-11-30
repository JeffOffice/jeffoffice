#include "render/pictureguard.h"
#include "render/svgscan.h"

#include <QBuffer>
#include <QImageReader>
#include <QtEndian>

#include <algorithm>
#include <atomic>
#include <climits>
#include <typeinfo>

namespace jp {

static std::atomic<qint64> g_decodes{0}, g_refusals{0}, g_decodedBytes{0};

qint64 pictureDecodesForTest() { return g_decodes.load(); }
qint64 pictureRefusalsForTest() { return g_refusals.load(); }
qint64 pictureDecodedBytesForTest() { return g_decodedBytes.load(); }

bool PictureHeader::tooBig() const
{
    return size.isValid() && (qint64(size.width()) * size.height() > kMaxPicturePixels || peakBytes > kMaxPicturePeakBytes);
}

bool pictureRefused(const PictureHeader &header)
{
    if (!header.tooBig()) return false;
    ++g_refusals;
    return true;
}

// What a picture of this size takes at the format's bits a pixel.
static qint64 heldBytesOf(const QSize &size, QImage::Format format)
{
    int bits = format == QImage::Format_Invalid ? 32 : QImage::toPixelFormat(format).bitsPerPixel();
    if (bits <= 0) bits = 32;
    return (qint64(size.width()) * size.height() * bits + 7) / 8;
}

PictureHeader pictureHeaderOf(QImageReader &reader)
{
    PictureHeader h;
    h.size = svg::imageSizeOf(reader);
    if (!h.size.isValid()) return h;
    h.format = reader.imageFormat();
    const qint64 pixels = qint64(h.size.width()) * h.size.height();
    if (pixels > kMaxPicturePixels) {
        h.heldBytes = h.peakBytes = INT64_MAX;
        return h;
    }
    h.heldBytes = heldBytesOf(h.size, h.format);
    h.peakBytes = h.heldBytes + std::max(h.heldBytes, pixels * 4);
    if (reader.autoTransform() && reader.transformation() != QImageIOHandler::TransformationNone) h.peakBytes += h.heldBytes;
    return h;
}

PictureHeader pictureHeaderOf(const QByteArray &bytes, const char *format)
{
    QBuffer buf;
    buf.setData(bytes);
    QImageReader rd(&buf, format ? QByteArray(format) : QByteArray());
    rd.setAutoTransform(true);
    return pictureHeaderOf(rd);
}

QSize pictureHeaderSize(const QByteArray &bytes)
{
    QBuffer buf;
    buf.setData(bytes);
    QImageReader rd(&buf);
    rd.setAutoTransform(true);
    return svg::imageSizeOf(rd);
}

bool pictureHeaderTooBig(const QByteArray &bytes, const char *format) { return pictureRefused(pictureHeaderOf(bytes, format)); }

QImage readPictureWithinLimits(QImageReader &reader, const QSize &scaledTo)
{
    if (!svg::imageReaderMayRead(reader)) return QImage();
    const PictureHeader h = pictureHeaderOf(reader);
    if (pictureRefused(h)) return QImage();
    qint64 held = h.heldBytes;
    if (scaledTo.isValid() && h.size.isValid() && (h.size.width() > scaledTo.width() || h.size.height() > scaledTo.height())) {
        const QSize to = h.size.scaled(scaledTo, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
        reader.setScaledSize(to);
        held = heldBytesOf(to, h.format);
    }
    ++g_decodes;
    g_decodedBytes += held;
    const QImage image = reader.read();
    // A header that gives no size is judged by what came out.
    if (!h.size.isValid() && qint64(image.width()) * image.height() > kMaxPicturePixels) {
        ++g_refusals;
        return QImage();
    }
    return image;
}

QImage decodePictureWithinLimits(const QByteArray &bytes, const char *format, const QSize &scaledTo)
{
    QBuffer buf;
    buf.setData(bytes);
    QImageReader rd(&buf, format ? QByteArray(format) : QByteArray());
    return readPictureWithinLimits(rd, scaledTo);
}

PictureRefusal checkPictureBytes(const QByteArray &bytes)
{
    if (bytes.size() > kMaxPictureFile) {
        ++g_refusals;
        return PictureRefusal::TooManyBytes;
    }
    QBuffer buf;
    buf.setData(bytes);
    QImageReader rd(&buf);
    rd.setAutoTransform(true);
    const QByteArray kind = rd.format();
    if (kind == "svg" || kind == "svgz") return PictureRefusal::None;
    return pictureRefused(pictureHeaderOf(rd)) ? PictureRefusal::TooBig : PictureRefusal::None;
}

QImage pictureFromMimeWithinLimits(const QMimeData *mime)
{
    if (!mime || !mime->hasImage()) return QImage();
    if (typeid(*mime) != typeid(QMimeData)) {
        for (const char *form : {"image/png", "image/jpeg", "image/gif", "image/bmp"}) {
            const QString name = QLatin1String(form);
            if (!mime->hasFormat(name)) continue;
            const QByteArray bytes = mime->data(name);
            if (bytes.isEmpty()) continue;
            if (checkPictureBytes(bytes) != PictureRefusal::None) return QImage();
            return decodePictureWithinLimits(bytes);
        }
    }
    return qvariant_cast<QImage>(mime->imageData());
}

std::unique_ptr<QMimeData> mimeDataWithGuardedPicture(const QMimeData *mime)
{
    if (!mime || !mime->hasImage() || typeid(*mime) == typeid(QMimeData)) return nullptr;
    auto copy = std::make_unique<QMimeData>();
    for (const QString &format : mime->formats())
        if (!format.startsWith(QLatin1String("image/")) && format != QLatin1String("application/x-qt-image")) copy->setData(format, mime->data(format));
    const QImage image = pictureFromMimeWithinLimits(mime);
    if (!image.isNull()) copy->setImageData(image);
    return copy;
}

// A PNG's physical size chunk, a JPEG's density in its first segment, and a BMP's header say the resolution; every field is read after its bounds are checked.
bool pictureHeaderResolution(const QByteArray &bytes, int *dpm)
{
    *dpm = 0;
    const uchar *d = reinterpret_cast<const uchar *>(bytes.constData());
    const qsizetype n = bytes.size();
    if (n >= 8 && memcmp(d, "\x89PNG\r\n\x1a\n", 8) == 0) {
        qsizetype at = 8;
        for (int chunks = 0; chunks < 64 && at + 8 <= n; ++chunks) {
            const quint32 len = qFromBigEndian<quint32>(d + at);
            const uchar *type = d + at + 4;
            if (memcmp(type, "IDAT", 4) == 0 || memcmp(type, "IEND", 4) == 0) break;
            if (memcmp(type, "pHYs", 4) == 0 && len >= 9 && at + 8 + 9 <= n) {
                const quint32 ppu = qFromBigEndian<quint32>(d + at + 8);
                if (d[at + 16] == 1 && ppu <= quint32(INT_MAX)) *dpm = int(ppu);
                break;
            }
            if (len > quint32(n)) break;
            at += qsizetype(len) + 12;
        }
        return true;
    }
    if (n >= 4 && d[0] == 0xFF && d[1] == 0xD8) {
        qsizetype at = 2;
        for (int segments = 0; segments < 64 && at + 4 <= n; ++segments) {
            if (d[at] != 0xFF) break;
            const int marker = d[at + 1];
            if (marker == 0xFF) { ++at; continue; }
            if (marker == 0xDA || marker == 0xD9) break;
            const int len = qFromBigEndian<quint16>(d + at + 2);
            if (marker == 0xE0 && len >= 16 && at + 2 + 14 <= n && memcmp(d + at + 4, "JFIF\0", 5) == 0) {
                const int unit = d[at + 11], x = qFromBigEndian<quint16>(d + at + 12);
                if (unit == 1) *dpm = int(100. * x / 2.54);
                else if (unit == 2) *dpm = x * 100;
                return true;
            }
            at += 2 + len;
        }
        return true;
    }
    if (n >= 54 && d[0] == 'B' && d[1] == 'M') {
        if (qFromLittleEndian<quint32>(d + 14) >= 40) {
            const int x = qFromLittleEndian<qint32>(d + 38);
            if (x > 0) *dpm = x;
        }
        return true;
    }
    if (n >= 6 && (memcmp(d, "GIF87a", 6) == 0 || memcmp(d, "GIF89a", 6) == 0)) return true;
    return false;
}

} // namespace jp
