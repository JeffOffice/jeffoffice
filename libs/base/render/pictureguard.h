#pragma once
// What a raster picture may take, judged from its header before any pixel is made. Every place that decodes a picture a file or a person supplies goes through readPictureWithinLimits (or
// decodePictureWithinLimits, which wraps it), so one rule holds everywhere and one counter shows what was refused.

#include <QByteArray>
#include <QImage>
#include <QMimeData>
#include <QSize>

#include <memory>

class QImageReader;
class QIODevice;

namespace jp {

// The most a picture file can be, in bytes; a larger file isn't read.
constexpr qint64 kMaxPictureFile = 256LL * 1024 * 1024;
// The most pixels a picture may have: 256 million (2.5 times the largest real picture found: a book cover at 300 dpi has 101 million). Pixels alone don't say what a decode takes: a
// 16-bit picture takes twice a 32-bit one, a one-bit picture one thirty-second, and Qt's readers make a second copy for some formats; so the bytes are judged too.
constexpr qint64 kMaxPicturePixels = 256LL * 1024 * 1024;
// The most memory one decode may take at its peak: 1 GiB, the budget of a document's decoded pictures (kImageCacheBudget), so a decode made after the cache has made room for it fits.
// A 600 dpi page photo (5,100 by 6,600, 32 bits a pixel) takes 269 MB at its peak, a book cover at 300 dpi (101 million pixels) 808 MB, and the most pixels at 4 bytes 2 GB (refused).
constexpr qint64 kMaxPicturePeakBytes = 1024LL * 1024 * 1024;

// The most decode work a picture may be, in pixel-passes: a JPEG decode takes about a quarter of a nanosecond for each pixel-pass, and about 25 nanoseconds for each byte of its scans (the entropy
// decoder reads every one), so the work is its pixels times its scans (a real one has about 10; a file that repeated one scan 500 times made a 100-million-pixel picture take 25
// seconds to decode where one scan takes 0.05) plus kPictureBytePasses for each byte of the scans' data (a color profile or a thumbnail in the file is not counted). The limit is set so that no file under it takes more than about 3 seconds of one processor
// to decode (measured over 50 made files: the worst accepted, a 100-megapixel picture of 10 scans and 42 MB, took 2.5 seconds); a real picture holds far less: a 100-megapixel photo of 10 scans and 40 MB is 5,000 million. Every other kind the readers
// decode is one pass whatever it holds (a PNG's interlaced passes together cover the pixels once; its text and profile chunks are held by the PNG reader's own limits).
constexpr qint64 kMaxPictureWork = 6000LL * 1000 * 1000;
constexpr qint64 kPictureBytePasses = 100;

// A copy no larger than kSmallCopySide pixels on a side (a thumbnail in a list, read on the window's thread) is decoded only when the work is at most kMaxSmallCopyWork: 64 million pixel-passes,
// what a 2-megapixel picture of 32 scans takes (measured: 0.09 seconds). The file's bytes are not counted for a small copy (a 49-megapixel picture of one scan, read as a thumbnail, takes 0.53
// seconds, once: a smaller bound would refuse the thumbnails of real photos), but its work is still held to kMaxPictureWork.
constexpr int kSmallCopySide = 256;
constexpr qint64 kMaxSmallCopyWork = 64LL * 1000 * 1000;

// The scan count that stands for "more scans than the counter can follow or bound": a picture that gets it is too slow, whatever its size. And the most bytes of garbage and fill the counter passes over between a
// JPEG's segments (a real file has none to speak of); more, and it answers the same.
constexpr int kPictureScansTooMany = 1 << 20;
constexpr qint64 kMaxPictureSkippedBytes = 1LL << 22;
// What one scan costs however small the picture: its tables are built and its markers read, about the work of this many pixels. A picture of fewer pixels counts as this many for each scan, so a file of
// millions of scans of a tiny picture is not cheap.
constexpr qint64 kMinScanWork = 1 << 16;

// What a picture's header says it will take when decoded.
struct PictureHeader {
    QSize size;                                          // as the reader will give it, with its turn applied; invalid when the header says none
    QImage::Format format = QImage::Format_Invalid;      // what the reader decodes to; invalid when it can't say
    qint64 heldBytes = 0;                                // the decoded picture: pixels at the format's bits (4 bytes a pixel when the format is not known)
    qint64 peakBytes = 0;                                // the most memory a decode takes: the decoded picture, and a second copy (the larger of itself and the 4-byte-a-pixel copy that drawing
                                                         // makes), and a third when the picture is turned; INT64_MAX when it declares more than kMaxPicturePixels
    qint64 scanWork = 0;                                 // pixels times passes (a progressive JPEG's scans, counted from the file); 0 when the size is not known
    qint64 work = 0;                                     // scanWork, and for a JPEG kPictureBytePasses for each byte of its scans' data; 0 when the size is not known
    bool tooSlow() const { return work > kMaxPictureWork; }   // decoding would take more than a picture may: it is kept, and drawn as a gray box (it is not tooBig)
    bool tooBig() const;                                 // a size that is known, and past the pixel limit or the peak limit
};

// Whether the header is refused: tooBig(), and a refusal counted (for tests) when it is.
bool pictureRefused(const PictureHeader &header);
// The scans a JPEG will decode (0 for anything else), counted by following the decoder's own marker reading: nothing is decoded, and the file is read once, in blocks. Never fewer than the decoder does;
// kPictureScansTooMany where it can't be followed or bounded, and for a device that can't be read back and forth (a sequential one, or one not open), whose scans can't be counted. The device is left where it was.
// (Past kMaxPictureSkippedBytes of bytes between segments the count gives up: a legitimate file of 78 scans that has more than that between its segments is refused, which fails closed.)
// `scanBytes`, when given, gets the bytes of the file that are scans' data (the file's size less its segments: a color profile or a thumbnail is not entropy the decoder reads).
int pictureScanCount(QIODevice *device, qint64 *scanBytes = nullptr);
// The work of decoding a JPEG of `pixels` pixels that holds `scans` scans with `scanBytes` bytes of scan data, in pixel-passes (what PictureHeader::work holds), for the readers that have the three but no reader.
qint64 jpegDecodeWork(qint64 pixels, int scans, qint64 scanBytes);
// The header's account of the picture the reader holds (nothing is decoded).
PictureHeader pictureHeaderOf(QImageReader &reader);
// The same for bytes (autoTransform on, the way pictures are added to a publication); `format` names the kind when the bytes may not say it.
PictureHeader pictureHeaderOf(const QByteArray &bytes, const char *format = nullptr);
// The pixels a raster picture's header declares (with its turn applied): invalid when the header gives no size. Only the header is read, never a pixel.
QSize pictureHeaderSize(const QByteArray &bytes);
// Whether the header declares more than the limits allow, judged before any pixel is allocated (a refusal is counted).
bool pictureHeaderTooBig(const QByteArray &bytes, const char *format = nullptr);

// Decodes what the reader holds, unless its header says the decode would pass the limits (a null image then, and nothing allocated). `scaledTo`, when valid, has the reader scale while it reads
// (JPEG does it as it decodes, at a fraction of the memory; the other formats scale once decoded): the picture comes out no larger than that, aspect kept. A header that says nothing about the size
// is decoded, and refused when what came out is past the pixel limit.
QImage readPictureWithinLimits(QImageReader &reader, const QSize &scaledTo = QSize());
// A raster picture's bytes decoded as QImage::fromData would (no turn applied), within the limits. `scaledTo` as above.
QImage decodePictureWithinLimits(const QByteArray &bytes, const char *format = nullptr, const QSize &scaledTo = QSize());

// Whether picture bytes that came from a file or a person may be added to a publication: no more than kMaxPictureFile of them, and, of a raster picture (not a drawing, which is drawn within
// its own bounds), a header that is within the limits. Nothing is decoded.
enum class PictureRefusal { None, TooManyBytes, TooBig };
PictureRefusal checkPictureBytes(const QByteArray &bytes);

// A picture's resolution as its header holds it, in dots per meter, without decoding a pixel: PNG, JPEG, and BMP say it in a few bytes. False when the format keeps it elsewhere (the
// caller reads it from the decoded picture then). `dpm` is 0 when the header says none.
bool pictureHeaderResolution(const QByteArray &bytes, int *dpm);

// The picture on the clipboard (or in a drag). One that is another program's (the platform's form of the data) is read as the bytes it offers, in every picture kind it names (png, jpeg, gif, and bmp
// first, then the others), and judged as bytes of a file are (checkPictureBytes) before it is decoded; the toolkit alone would decode it before this code ran, so its own picture form is not asked
// for when any such kind is named. When none is (the platform's bitmap form, which Windows and macOS give for a screenshot), the bitmap's own header is judged when the toolkit shows it, the toolkit's
// picture is taken, and it is refused when it is past the pixel and memory limits. A picture of our own (the data holds a decoded picture already) is taken as it is. Null for no picture, and for
// one that is refused.
QImage pictureFromMimeWithinLimits(const QMimeData *mime);
// A copy of another program's data for a text box that would decode its picture itself (QTextEdit::insertFromMimeData does): every form but the picture's own, and the picture judged and
// decoded as pictureFromMimeWithinLimits does it (none when refused). Null for data of our own and for data with no picture: the data itself is then used.
std::unique_ptr<QMimeData> mimeDataWithGuardedPicture(const QMimeData *mime);

// For tests, counted over all threads: decodes the guard let through, pictures it refused, and the bytes it let through (heldBytes of each decode).
qint64 pictureDecodesForTest();
qint64 pictureRefusalsForTest();
qint64 pictureDecodedBytesForTest();
// Pictures kept undecoded because their decode work passed kMaxPictureWork (counted over all threads).
qint64 pictureSlowRefusalsForTest();

} // namespace jp
