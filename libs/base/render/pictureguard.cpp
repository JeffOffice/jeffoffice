#include "render/pictureguard.h"
#include "render/svgscan.h"

#include <QBuffer>
#include <QFile>
#include <QImageReader>
#include <QtEndian>
#include <QStringList>

#include <algorithm>
#include <atomic>
#include <climits>
#include <cstring>
#include <typeinfo>

namespace jp {

static std::atomic<qint64> g_decodes{0}, g_refusals{0}, g_decodedBytes{0}, g_slowRefusals{0};

qint64 pictureDecodesForTest() { return g_decodes.load(); }
qint64 pictureRefusalsForTest() { return g_refusals.load(); }
qint64 pictureDecodedBytesForTest() { return g_decodedBytes.load(); }
qint64 pictureSlowRefusalsForTest() { return g_slowRefusals.load(); }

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


namespace {
// The bytes of a file read in blocks, one seek for each block: a segment skipped by its length costs nothing until the next byte is wanted. -1 past the end.
struct BlockReader {
    QIODevice *device;
    QByteArray block = QByteArray(1 << 16, Qt::Uninitialized);
    qint64 start = 0, length = 0;
    bool fill(qint64 at)
    {
        length = 0;
        if (at < 0 || !device->seek(at)) return false;
        const qint64 got = device->read(block.data(), block.size());
        if (got <= 0) return false;
        start = at;
        length = got;
        return true;
    }
    int at(qint64 pos)
    {
        if ((pos < start || pos >= start + length) && !fill(pos)) return -1;
        return uchar(block[pos - start]);
    }
    // The position of the next 0xFF at or after `pos`, or -1.
    qint64 nextFF(qint64 pos)
    {
        for (;;) {
            if ((pos < start || pos >= start + length) && !fill(pos)) return -1;
            const char *ff = static_cast<const char *>(memchr(block.constData() + (pos - start), 0xFF, size_t(start + length - pos)));
            if (ff) return start + (ff - block.constData());
            pos = start + length;
        }
    }
};
} // namespace

// Follows the decoder's own marker reader (libjpeg's read_markers and next_marker) and never counts fewer scans than it will decode: where the decoder skips, so does this; where the decoder gives up (a second
// start, a second frame header, a marker it does not know), the count stops, as its work does; and where this cannot follow, the answer is "too many" (kPictureScansTooMany), never 0.
int pictureScanCount(QIODevice *device)
{
    if (!device || device->isSequential() || !device->isOpen()) return 0;
    const qint64 home = device->pos();
    BlockReader in{device};
    int scans = 0;
    if (in.at(0) == 0xFF && in.at(1) == 0xD8) {
        qint64 at = 2, skipped = 0;
        int segments = 0, marker = -1;
        bool frame = false;
        for (;;) {
            if (marker < 0) {
                // The next marker: bytes that are not 0xFF are passed over, then the fill bytes (each 0xFF but the last), and an 0xFF 0x00 is data, not a marker.
                for (;;) {
                    const qint64 ff = in.nextFF(at);
                    if (ff < 0) break;
                    skipped += ff - at;
                    qint64 q = ff + 1;
                    while (in.at(q) == 0xFF) ++q;
                    skipped += q - ff - 1;
                    const int c = in.at(q);
                    at = q + 1;
                    if (c < 0) break;
                    if (c == 0) { skipped += 2; if (skipped > kMaxPictureSkippedBytes) { scans = kPictureScansTooMany; break; } continue; }
                    marker = c;
                    break;
                }
                if (marker < 0 || scans == kPictureScansTooMany) break;
                if (skipped > kMaxPictureSkippedBytes) { scans = kPictureScansTooMany; break; }
            }
            const int m = marker;
            marker = -1;
            if (m == 0xD9) break;
            if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) {          // no parameters
                if (++segments >= (1 << 22)) { scans = kPictureScansTooMany; break; }
                continue;
            }
            const bool start = m == 0xDA;
            const bool header = m == 0xC0 || m == 0xC1 || m == 0xC2 || m == 0xC3 || m == 0xC9 || m == 0xCA || m == 0xCB;
            const bool plain = m == 0xC4 || m == 0xCC || m == 0xDB || m == 0xDC || m == 0xDD || (m >= 0xE0 && m <= 0xEF) || m == 0xFE;
            if (!start && !header && !plain) break;               // a second start (0xD8), a frame kind it does not decode, a marker it does not know: it gives up
            if (header) {
                if (frame) break;                                 // a second frame header: it gives up
                frame = true;
            }
            if (start && !frame) break;                           // a scan before any frame header: it gives up
            if (++segments >= (1 << 22)) { scans = kPictureScansTooMany; break; }
            const int hi = in.at(at), lo = in.at(at + 1);
            if (hi < 0 || lo < 0) break;
            const int length = hi << 8 | lo;
            at += length < 2 ? 2 : length;                        // a length of 0 or 1 holds no body: the decoder goes on right after the length
            if (!start) continue;
            if (++scans >= kPictureScansTooMany) { scans = kPictureScansTooMany; break; }
            // The scan's own data, up to the next marker the decoder takes as one: not a stuffed byte, a restart, or one below 0xC0 (which it passes over when it resyncs at a restart).
            for (;;) {
                const qint64 ff = in.nextFF(at);
                if (ff < 0) { at = -1; break; }
                qint64 q = ff + 1;
                while (in.at(q) == 0xFF) ++q;
                const int c = in.at(q);
                if (c < 0) { at = -1; break; }
                at = q + 1;
                if (c >= 0xC0 && !(c >= 0xD0 && c <= 0xD7)) { marker = c; break; }
            }
            if (at < 0) break;
        }
    }
    device->seek(home);
    return scans;
}

// The largest picture inside an icon file's own PNG parts, from their headers. The icon formats declare the size of their entries (or none), and a PNG inside one is decoded at the size it
// holds: a 20,000-pixel square inside an icon that declares 256 is 400 million pixels. Nothing is decoded; a file past 64 MB is taken to hold more than a picture may.
static QSize embeddedPngSizeOf(QIODevice *device)
{
    if (!device || device->isSequential() || !device->isOpen()) return QSize();
    if (device->size() > 64LL * 1024 * 1024) return QSize(32768, 32768);
    const qint64 home = device->pos();
    device->seek(0);
    const QByteArray data = device->readAll();
    device->seek(home);
    static const QByteArray signature("\x89PNG\r\n\x1a\n", 8);
    QSize most;
    int seen = 0;
    for (qsizetype at = data.indexOf(signature); at >= 0 && at + 24 <= data.size() && seen < 4096; at = data.indexOf(signature, at + 8), ++seen) {
        const qint64 w = qFromBigEndian<quint32>(data.constData() + at + 16), h = qFromBigEndian<quint32>(data.constData() + at + 20);
        if (w <= 0 || h <= 0 || w > INT_MAX || h > INT_MAX) return QSize(32768, 32768);
        if (w * h > qint64(most.width()) * most.height()) most = QSize(int(w), int(h));
    }
    return most;
}

PictureHeader pictureHeaderOf(QImageReader &reader)
{
    PictureHeader h;
    h.size = svg::imageSizeOf(reader);
    const QByteArray kind = reader.format();
    if (kind == "ico" || kind == "icns") {
        QFile file;
        QIODevice *dev = reader.device();
        if (!dev && !reader.fileName().isEmpty()) {
            file.setFileName(reader.fileName());
            if (file.open(QIODevice::ReadOnly)) dev = &file;
        }
        const QSize inside = embeddedPngSizeOf(dev);
        if (inside.isValid() && (!h.size.isValid() || qint64(inside.width()) * inside.height() > qint64(h.size.width()) * h.size.height())) h.size = inside;
    }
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
    h.work = pixels;
    if (kind == "jpeg" || kind == "jpg") {
        if (QIODevice *dev = reader.device()) {
            h.work = std::max(pixels, kMinScanWork) * std::max(1, pictureScanCount(dev));
        } else if (QFile file(reader.fileName()); file.open(QIODevice::ReadOnly)) {
            h.work = std::max(pixels, kMinScanWork) * std::max(1, pictureScanCount(&file));
        }
    }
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
    // A small copy (a thumbnail) is read on the window's thread, so it takes far less work than a picture shown whole: 64 million pixel-passes, a 2-megapixel picture of 32 scans, about 30 ms.
    const bool small = scaledTo.isValid() && scaledTo.width() <= kSmallCopySide && scaledTo.height() <= kSmallCopySide;
    if (h.tooSlow() || (small && h.work > kMaxSmallCopyWork)) {
        ++g_slowRefusals;
        return QImage();
    }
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

// The platform's bitmap as its header says it, when the toolkit offers the raw form (a name with the platform's bitmap format in it): its width, height, and bits a pixel are judged as a picture's
// header is, and one that holds a compressed picture inside is not taken. True when it is to be refused.
static bool platformBitmapRefused(const QByteArray &bytes)
{
    if (bytes.size() < 20) return false;
    const uchar *d = reinterpret_cast<const uchar *>(bytes.constData());
    const quint32 size = qFromLittleEndian<quint32>(d);
    if (size == 12 || size < 40) return false;   // (the old core header has 16-bit fields; its largest picture is 65,535 pixels a side)
    const qint64 w = qFromLittleEndian<qint32>(d + 4), h = qFromLittleEndian<qint32>(d + 8);
    const int bits = qFromLittleEndian<quint16>(d + 14);
    const quint32 compression = qFromLittleEndian<quint32>(d + 16);
    const qint64 pixels = qAbs(w) * qAbs(h);
    const qint64 held = (pixels * qMax(bits, 1) + 7) / 8 + (pixels > 0 ? pixels * 4 : 0);
    return compression == 4 || compression == 5 || pixels > kMaxPicturePixels || held > kMaxPicturePeakBytes;
}

QImage pictureFromMimeWithinLimits(const QMimeData *mime)
{
    if (!mime || !mime->hasImage()) return QImage();
    if (typeid(*mime) == typeid(QMimeData)) return qvariant_cast<QImage>(mime->imageData());
    // Another program's data: every picture form it names as bytes is judged as a file's are before anything decodes it, and when it names any, the toolkit's own form (which it makes by decoding
    // one of them) is never asked for.
    QStringList forms = {QStringLiteral("image/png"), QStringLiteral("image/jpeg"), QStringLiteral("image/gif"), QStringLiteral("image/bmp")};
    bool offered = false;
    const QStringList names = mime->formats();
    for (const QString &name : names)
        if (name.startsWith(QLatin1String("image/"))) {
            offered = true;
            if (!forms.contains(name)) forms << name;
        }
    if (offered) {
        for (const QString &name : std::as_const(forms)) {
            if (!mime->hasFormat(name)) continue;
            const QByteArray bytes = mime->data(name);
            if (bytes.isEmpty()) continue;
            if (checkPictureBytes(bytes) != PictureRefusal::None) return QImage();
            const QImage image = decodePictureWithinLimits(bytes);
            if (!image.isNull()) return image;
        }
        return QImage();
    }
    // Only the toolkit's own form (what Windows and macOS give for a screenshot or a picture copied from most programs: the platform's bitmap). Its raw form is judged first when the toolkit
    // names it; then the toolkit decodes, and what comes out is held to the same limits.
    for (const QString &name : names) {
        if (!name.contains(QLatin1String("windows-mime"), Qt::CaseInsensitive) || !name.contains(QLatin1String("DIB"))) continue;
        if (platformBitmapRefused(mime->data(name))) {
            ++g_refusals;
            return QImage();
        }
    }
    const QImage image = qvariant_cast<QImage>(mime->imageData());
    if (image.isNull()) return QImage();
    if (qint64(image.width()) * image.height() > kMaxPicturePixels || heldBytesOf(image.size(), image.format()) * 2 > kMaxPicturePeakBytes) {
        ++g_refusals;
        return QImage();
    }
    return image;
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
