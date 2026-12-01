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
int pictureScanCount(QIODevice *device, qint64 *scanBytes)
{
    if (scanBytes) *scanBytes = 0;
    if (!device || device->isSequential() || !device->isOpen()) return kPictureScansTooMany;
    const qint64 home = device->pos();
    BlockReader in{device};
    int scans = 0;
    qint64 skipped = 0, outside = 2;   // the bytes of the file that are not a scan's data: the start, each segment, and what is passed over between them
    if (in.at(0) == 0xFF && in.at(1) == 0xD8) {
        qint64 at = 2;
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
            if (m == 0xD9) { outside += 2; break; }
            if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) {          // no parameters
                outside += 2;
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
            outside += 2 + (length < 2 ? 2 : length);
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
    if (scanBytes && scans > 0 && scans < kPictureScansTooMany) *scanBytes = std::max<qint64>(0, device->size() - outside - skipped);
    return scans;
}

static qint64 jpegCoefficientBytesFrom(QIODevice *device);
// The bytes the decoder's coefficient arrays take when a JPEG holds more than one scan (it keeps every coefficient, two bytes each, until the last scan has refined them): measured, 5.5 a pixel for
// three full-size components, 2.7 for the common 2-by-2 sampling of the color, and 1.9 for gray. Read from the frame header's sampling factors; -1 when no frame header is found.
static qint64 jpegCoefficientBytes(QIODevice *device)
{
    const qint64 home = device->pos();
    const qint64 bytes = jpegCoefficientBytesFrom(device);
    device->seek(home);
    return bytes;
}

static qint64 jpegCoefficientBytesFrom(QIODevice *device)
{
    BlockReader in{device};
    if (in.at(0) != 0xFF || in.at(1) != 0xD8) return -1;
    qint64 at = 2;
    for (int segments = 0; segments < 256; ++segments) {
        if (in.at(at) != 0xFF) return -1;
        const int marker = in.at(at + 1);
        if (marker < 0 || marker == 0xDA || marker == 0xD9) return -1;
        if (marker == 0xFF) { ++at; continue; }
        if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD8)) { at += 2; continue; }
        const int length = in.at(at + 2) << 8 | in.at(at + 3);
        if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) {
            const int h = in.at(at + 5) << 8 | in.at(at + 6), w = in.at(at + 7) << 8 | in.at(at + 8), n = in.at(at + 9);
            if (n < 1 || n > 4 || w <= 0 || h <= 0) return -1;
            int hMax = 1, vMax = 1, hs[4], vs[4];
            for (int c = 0; c < n; ++c) {
                const int f = in.at(at + 11 + 3 * c);
                hs[c] = std::clamp(f >> 4, 1, 4);
                vs[c] = std::clamp(f & 15, 1, 4);
                hMax = std::max(hMax, hs[c]);
                vMax = std::max(vMax, vs[c]);
            }
            qint64 bytes = 0;
            for (int c = 0; c < n; ++c) {
                // (blocks of 8 by 8 across and down, each padded to a whole number of the component's blocks in a unit of the image)
                const qint64 across = ((qint64(w) * hs[c] + hMax - 1) / hMax + 7) / 8, down = ((qint64(h) * vs[c] + vMax - 1) / vMax + 7) / 8;
                bytes += (across + hs[c] - 1) / hs[c] * hs[c] * ((down + vs[c] - 1) / vs[c] * vs[c]) * 64 * 2;
            }
            return bytes;
        }
        at += 2 + std::max(length, 2);
    }
    return -1;
}

qint64 jpegDecodeWork(qint64 pixels, int scans, qint64 scanBytes)
{
    return std::max(pixels, kMinScanWork) * std::max(1, scans) + std::min<qint64>(scanBytes, 1LL << 40) * kPictureBytePasses;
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
    h.scanWork = h.work = pixels;
    if (kind == "jpeg" || kind == "jpg") {
        QFile file;
        QIODevice *dev = reader.device();
        if (!dev && !reader.fileName().isEmpty()) {
            file.setFileName(reader.fileName());
            if (file.open(QIODevice::ReadOnly)) dev = &file;
        }
        // (a source that can't be counted from is refused as too slow: no caller gives one, and the reader could not read it either)
        qint64 entropy = 0;
        const int scans = dev ? pictureScanCount(dev, &entropy) : kPictureScansTooMany;
        h.scanWork = std::max(pixels, kMinScanWork) * std::max(1, scans);
        h.work = jpegDecodeWork(pixels, scans, entropy);
        if (scans > 1) {
            // (more than one scan: the coefficient arrays beside the picture, which the second copy is not beside; the larger of the two is the peak)
            const qint64 coefficients = dev ? jpegCoefficientBytes(dev) : -1;
            h.peakBytes = std::max(h.peakBytes, h.heldBytes + (coefficients >= 0 ? coefficients : pixels * 8));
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
    // A small copy (a thumbnail) is read on the window's thread, so it takes far less work than a picture shown whole: 64 million pixel-passes, a 2-megapixel picture of 32 scans, 0.09 seconds.
    const bool small = scaledTo.isValid() && scaledTo.width() <= kSmallCopySide && scaledTo.height() <= kSmallCopySide;
    if (h.tooSlow() || (small && h.scanWork > kMaxSmallCopyWork)) {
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

// Whether a format name is one of the platform's bitmap forms as the toolkit lists it: its own name for a foreign clipboard format ("application/x-qt-windows-mime;value=..."), with the device-
// independent bitmap (DIB, CF_DIB), its version 5 form (DIBV5, CF_DIBV5), the plain bitmap (CF_BITMAP), or the number the platform gives them (Format8, Format17, Format2) in it, in any case.
static bool isPlatformBitmapForm(const QString &name)
{
    if (!name.contains(QLatin1String("windows-mime"), Qt::CaseInsensitive)) return false;
    for (const char *kind : {"dib", "bitmap", "format2\"", "format8\"", "format17\""})
        if (name.contains(QLatin1String(kind), Qt::CaseInsensitive)) return true;
    return false;
}

// The platform's bitmap as its header says it, when the toolkit offers the raw form (see isPlatformBitmapForm): its width, height, and bits a pixel are judged as a picture's header is, and one
// that holds a compressed picture inside is not taken. A header that states a size under the smallest real one (40 bytes) is refused unless it is the old core header (12 bytes, with 16-bit
// fields), which is judged by its own width, height, and bits. True when it is to be refused.
static bool platformBitmapRefused(const QByteArray &bytes)
{
    if (bytes.isEmpty()) return false;
    if (bytes.size() < 12) return true;
    const uchar *d = reinterpret_cast<const uchar *>(bytes.constData());
    const quint32 size = qFromLittleEndian<quint32>(d);
    qint64 w, h;
    int bits;
    quint32 compression = 0;
    if (size == 12) {
        w = qFromLittleEndian<quint16>(d + 4);
        h = qFromLittleEndian<quint16>(d + 6);
        bits = qFromLittleEndian<quint16>(d + 10);
    } else {
        if (size < 40 || bytes.size() < 20) return true;
        w = qFromLittleEndian<qint32>(d + 4);
        h = qFromLittleEndian<qint32>(d + 8);
        bits = qFromLittleEndian<quint16>(d + 14);
        compression = qFromLittleEndian<quint32>(d + 16);
    }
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
        if (!isPlatformBitmapForm(name)) continue;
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
