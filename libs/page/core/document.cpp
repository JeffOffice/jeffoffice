#include "core/document.h"
#include "render/svgscan.h"
#include "fields/fieldcode.h"
#include "office/connectionsites.h"
#include "office/embeddedfonts.h"
#include "core/remotepath.h"
#include <QSet>
#include "core/chartobject.h"

#include <algorithm>
#include <limits>
#include <cmath>

#include "core/svg.h"
#include "office/packageprops.h"
#include "render/metafile.h"
#include "render/pdfpage.h"
#include "text/storyio.h"
#include "text/textprops.h"

#include <QCoreApplication>
#include <QBuffer>
#include <QCache>
#include <QCryptographicHash>
#include <QMutex>
#include <QMutexLocker>
#include <QCryptographicHash>
#include <atomic>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImageReader>
#include <QJsonArray>
#include <QSvgRenderer>
#include <QPainter>
#include <QRegularExpression>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextCursor>
#include <QVarLengthArray>
#include <QXmlStreamReader>
#include <utility>
#include <vector>

namespace jp {

namespace {
bool hasGuideAt(const QVector<double> &list, double at)
{
    for (double g : list)
        if (std::abs(g - at) < 0.5) return true;
    return false;
}
} // namespace

double RulerGuides::freeSpot(const QVector<double> &list, double at, double step, double limit)
{
    if (step <= 0 || limit <= 0) return at;
    double x = at;
    for (int i = 0; i < int(limit / step) + 2 && hasGuideAt(list, x); ++i) {
        x += step;
        if (x > limit) x = std::fmod(x, step);
    }
    return x;
}

int RulerGuides::addSeries(QVector<double> *list, double start, double spacing, int count, double limit)
{
    int added = 0;
    for (int i = 0; i < count; ++i) {
        const double x = start + i * spacing;
        if (x < -0.01 || x > limit + 0.01) break;
        if (hasGuideAt(*list, x)) continue;
        *list << x;
        ++added;
    }
    return added;
}

// ---------- small JSON helpers ----------
static QJsonArray sizeJ(const QSizeF &s) { return {s.width(), s.height()}; }
static QSizeF sizeF(const QJsonValue &v, QSizeF d)
{
    const auto a = v.toArray();
    return a.size() == 2 ? QSizeF(a[0].toDouble(), a[1].toDouble()) : d;
}
static QJsonArray margJ(const QMarginsF &m) { return {m.left(), m.top(), m.right(), m.bottom()}; }
static QMarginsF margF(const QJsonValue &v, QMarginsF d)
{
    const auto a = v.toArray();
    if (a.size() != 4) return d;
    auto len = [](double v) { return std::isfinite(v) ? std::clamp(v, 0.0, 20000.0) : 0.0; };
    return QMarginsF(len(a[0].toDouble()), len(a[1].toDouble()), len(a[2].toDouble()), len(a[3].toDouble()));
}
static QJsonArray dblJ(const QVector<double> &v)
{
    QJsonArray a;
    for (double d : v) a.append(d);
    return a;
}
static QVector<double> dblF(const QJsonValue &v)
{
    QVector<double> out;
    for (const auto &x : v.toArray()) out << x.toDouble();
    return out;
}
static QJsonArray itemsJ(const ItemList &l)
{
    QJsonArray a;
    for (const auto &it : l) a.append(it->toJson());
    return a;
}
// What the equations read so far by the document being read hold (fromJson begins it again).
struct EquationBudget {
    int count = 0, leftOut = 0;
    qint64 bytes = 0;
};
static thread_local EquationBudget g_equations;

static ItemList itemsF(const QJsonValue &v)
{
    ItemList l;
    for (const auto &x : v.toArray())
        if (auto it = Item::fromJsonAny(x.toObject())) {
            if (it->type() == ItemType::Equation) {
                const qint64 size = static_cast<const EquationItem &>(*it).markup.size();
                if (g_equations.count >= Document::kMaxEquations || g_equations.bytes + size > Document::kMaxEquationMarkupBytes) {
                    ++g_equations.leftOut;
                    continue;
                }
                ++g_equations.count;
                g_equations.bytes += size;
            }
            l.push_back(it);
        }
    return l;
}

quint64 Story::nextSerial()
{
    static std::atomic<quint64> n{1};
    return n++;
}

// ---------- ImageData ----------
namespace {

enum class PictureKind { Metafile, Pdf, Svg, Raster };

PictureKind kindOf(const QString &format, const QByteArray &bytes)
{
    if (format == QLatin1String("wmf") || format == QLatin1String("emf") || Metafile::looksLikeMetafile(bytes)) return PictureKind::Metafile;
    if (format == QLatin1String("pdf")) return PictureKind::Pdf;
    if (format == QLatin1String("svg")) return PictureKind::Svg;
    return PictureKind::Raster;
}

// The size of the picture image() makes of each kind, which is what a picture's
// pixelSize is: known from the file's own size, without drawing it.
QSize metafileImageSize(const Metafile &m)
{
    QSizeF s = m.naturalSize();
    if (s.width() <= 0 || s.height() <= 0) s = QSizeF(400, 400);
    s.scale(1600, 1600, Qt::KeepAspectRatio);
    return s.toSize().expandedTo(QSize(1, 1));
}

QSize pdfImageSize(const QSizeF &pt)
{
    const double scale = std::min(300.0 / 72.0, 2400.0 / std::max(pt.width(), pt.height()));
    return QSize(std::max(1, qRound(pt.width() * scale)), std::max(1, qRound(pt.height() * scale)));
}

// An SVG is drawn 1,200 pixels on its long side at the least, as large as it
// asks to be, but no more than kMaxSvgRasterSide (a chart's frame can be a
// million points wide), with its shape kept.
QSize svgImageSize(QSize s)
{
    if (!s.isValid()) s = QSize(512, 512);
    s.scale(std::max(s.width(), 1200), std::max(s.height(), 1200), Qt::KeepAspectRatio);
    const int longSide = std::max(s.width(), s.height());
    if (longSide > kMaxSvgRasterSide) {
        const double k = double(kMaxSvgRasterSide) / longSide;
        s = QSize(std::max(1, qRound(s.width() * k)), std::max(1, qRound(s.height() * k)));
    }
    return s;
}

} // namespace

static thread_local qint64 g_imageDecodes = 0, g_imageBytesCompared = 0, g_svgLoads = 0, g_itemsWalked = 0;
static std::atomic<qint64> g_pictureFileBytes{0}, g_contentHashes{0};

qint64 Document::imageDecodesForTest() { return g_imageDecodes; }
qint64 Document::imageBytesComparedForTest() { return g_imageBytesCompared; }
qint64 Document::contentHashesForTest() { return g_contentHashes.load(); }
qint64 Document::svgLoadsForTest() { return g_svgLoads; }
qint64 Document::itemsWalkedForTest() { return g_itemsWalked; }

bool ImageData::tooSlowToDecode() const
{
    if (tooComplexToDraw()) return true;
    if (slowCheckedAt == bytes.constData() && slowCheckedSize == bytes.size()) return false;
    slowCheckedAt = bytes.constData();
    slowCheckedSize = bytes.size();
    if (kindOf(format, bytes) != PictureKind::Raster || !pictureHeaderOf(bytes).tooSlow()) return false;
    tooComplexAt = bytes.constData();
    tooComplexSize = bytes.size();
    return true;
}

namespace {
// The decodes of big pictures, kept by a hash of the bytes (the bytes are held too, and compared, so that another picture never gets a decode that is not its own), up to
// kMostSharedDecodeBytes in all, over every document (and thread: the lock). The decode used longest ago goes first.
struct SharedDecode {
    QByteArray bytes;
    QImage image;
};
QMutex &sharedDecodesLock()
{
    static QMutex lock;
    return lock;
}
QCache<QString, SharedDecode> &sharedDecodes()
{
    static QCache<QString, SharedDecode> cache(int(kMostSharedDecodeBytes / 1024));   // KB
    return cache;
}
QString sharedKeyOf(const ImageData &d, bool again = false)
{
    // Bytes that borrow a buffer can be written over at the same place and size: a decode is looked for under what they are now. Bytes the picture owns are known not to have changed while the key
    // holds the same buffer, and borrowed ones are compared with a copy (see ImageData::keyIsSure), so only bytes that changed are hashed again.
    if (again && !d.keyIsSure()) d.contentKeyAt = nullptr;
    return QString::fromLatin1(d.contentKey().toHex());
}
// Pictures that could not be decoded, by key, so that a repaint does not try them again (kept up to kMostFailedDecodesKept; the lock covers it with the decodes).
constexpr int kMostFailedDecodesKept = 256;
QSet<QString> &failedDecodes()
{
    static QSet<QString> failed;
    return failed;
}
// Keys of big decodes that a bigger newcomer let go: one of them wanted back is a sign that two pictures that cannot both be held are being drawn in turn (kept up to 256: more than any page shows).
QSet<QString> &letGoDecodes()
{
    static QSet<QString> gone;
    return gone;
}
QImage sharedDecodeFor(const QString &key, const QByteArray &bytes)
{
    QMutexLocker locked(&sharedDecodesLock());
    const SharedDecode *kept = sharedDecodes().object(key);
    return kept && (kept->bytes.constData() == bytes.constData() ? kept->bytes.size() == bytes.size() : kept->bytes == bytes) ? kept->image : QImage();
}
bool decodeFailedBefore(const QString &key)
{
    QMutexLocker locked(&sharedDecodesLock());
    return failedDecodes().contains(key);
}
void noteDecodeFailed(const QString &key)
{
    QMutexLocker locked(&sharedDecodesLock());
    if (failedDecodes().size() >= kMostFailedDecodesKept) failedDecodes().clear();
    failedDecodes().insert(key);
}
// Holds a decode. Room is made by this one, after it succeeded and its size is known: what a failed decode needed is never let go. A decode of more than half the budget that comes back after it was
// let go by another of the kind is not held (it would let that one go again: two such pictures on a page would be decoded at every draw): the first of them stays.
void holdSharedDecode(const QString &key, const QByteArray &bytes, const QImage &image)
{
    const qint64 cost = image.sizeInBytes();
    if (cost > kMostSharedDecodeBytes) return;
    QMutexLocker locked(&sharedDecodesLock());
    auto &cache = sharedDecodes();
    const bool big = cost > kMostSharedDecodeBytes / 2;
    const bool needsRoom = qint64(cache.totalCost()) * 1024 + cost > kMostSharedDecodeBytes;
    if (big && needsRoom && letGoDecodes().contains(key)) return;
    const QList<QString> before = big && needsRoom ? cache.keys() : QList<QString>();
    cache.insert(key, new SharedDecode{bytes, image}, int(cost / 1024) + 1);
    letGoDecodes().remove(key);
    if (!before.isEmpty()) {
        if (letGoDecodes().size() >= 256) letGoDecodes().clear();
        for (const QString &k : before)
            if (!cache.contains(k)) letGoDecodes().insert(k);
    }
}
void forgetSharedDecodes()
{
    QMutexLocker locked(&sharedDecodesLock());
    sharedDecodes().clear();
    failedDecodes().clear();
    letGoDecodes().clear();
}
} // namespace

void Document::clearSharedDecodesForTest() { forgetSharedDecodes(); }

qint64 Document::sharedDecodeBytesForTest()
{
    QMutexLocker locked(&sharedDecodesLock());
    return qint64(sharedDecodes().totalCost()) * 1024;
}

QByteArray ImageData::contentKey() const
{
    if (contentKeyAt != bytes.constData() || contentKeySize != bytes.size() || contentKeyOf.isEmpty()) {
        ++g_contentHashes;
        contentKeyOf = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
        contentKeyAt = bytes.constData();
        contentKeySize = bytes.size();
        // (Shares the buffer: a write to `bytes` after this copies it to another place, which shows in constData. A borrowed buffer is copied, to be compared with.)
        contentKeyBuffer = bytes.data_ptr().d ? bytes : QByteArray(bytes.constData(), bytes.size());
    }
    return contentKeyOf;
}

// True when the key made for these bytes cannot be out of date. The bytes own a counted buffer (data_ptr().d is null for bytes that borrow one), and the key keeps a second reference to that same
// buffer: the buffer is shared, so a write through `bytes` copies it first (the bytes then sit at another address), and while the key holds it, the place cannot be given to another picture. A
// borrowed buffer has neither guarantee: its owner can write over it at the same place and size, so it is compared with the copy the key was made from (much quicker than the hash made again).
bool ImageData::keyIsSure() const
{
    if (contentKeyOf.isEmpty() || contentKeyAt != bytes.constData() || contentKeySize != bytes.size()) return false;
    return bytes.data_ptr().d ? contentKeyBuffer.data_ptr().d == bytes.data_ptr().d : contentKeyBuffer == bytes;
}

void ImageData::replaceBytes(const QByteArray &other, const QString &otherFormat)
{
    bytes = other;
    format = otherFormat;
    cache = QImage();
    contentKeyOf.clear();
    contentKeyBuffer.clear();
    contentKeyAt = nullptr;
    contentKeySize = 0;
    // (These too know the bytes by their place, and the place of the old ones can now be given to the new ones, or to the next.)
    slowCheckedAt = tooComplexAt = nullptr;
    slowCheckedSize = tooComplexSize = 0;
    tooComplexSaid = false;
}

QImage ImageData::sharedDecode() const
{
    if (bytes.isEmpty() || (pixelSize.isValid() && qint64(pixelSize.width()) * pixelSize.height() <= kMostPixelsHeldByADocument)) return QImage();
    if (kindOf(format, bytes) != PictureKind::Raster) return QImage();
    return sharedDecodeFor(sharedKeyOf(*this), bytes);
}

QImage ImageData::image() const
{
    if (!cache.isNull()) return cache;
    ++g_imageDecodes;
    switch (kindOf(format, bytes)) {
    case PictureKind::Metafile: {
        Metafile m;
        if (m.load(bytes)) cache = m.toImage(1600);
        return cache;
    }
    case PictureKind::Pdf: {
        // A PDF page: PDFium's drawing of it, about 2,400 pixels on its long side (not made for one that takes more than a page may: its bytes stay, and it shows as a placeholder).
        if (tooComplexToDraw()) return QImage();
        const auto pdf = PdfDocument::shared(bytes);
        const QSizeF pt = pdf->pageSize(0);
        if (!pt.isEmpty()) {
            const QSize px = pdfImageSize(pt);
            if (pdf->drawingWork(0, px) > kMostPageWork) {
                tooComplexAt = bytes.constData();
                tooComplexSize = bytes.size();
                return QImage();
            }
            cache = pdf->render(0, px);
        }
        return cache;
    }
    case PictureKind::Svg: {
        if (tooComplexToDraw()) return QImage();
        const auto r = svg::openRenderer(bytes);
        if (!r) {
            tooComplexAt = bytes.constData();
            tooComplexSize = bytes.size();
            return QImage();
        }
        const QSize s = svgImageSize(r->defaultSize());
        bool refused = false;
        cache = svg::drawnImage(bytes, s, &refused);
        if (refused) {
            tooComplexAt = bytes.constData();
            tooComplexSize = bytes.size();
        }
        return cache;
    }
    case PictureKind::Raster: break;
    }
    // A picture that was decoded before, from these same bytes, is the same picture (a header's picture is in the document of each page that shows it: the one decode is shared, so that a PDF stores it once).
    const QString decodedKey = sharedKeyOf(*this, true);
    if (const QImage kept = sharedDecodeFor(decodedKey, bytes); !kept.isNull()) {
        if (qint64(kept.width()) * kept.height() <= kMostPixelsHeldByADocument) cache = kept;
        return kept;
    }
    QBuffer buf;
    buf.setData(bytes);
    QImageReader rd(&buf);
    rd.setAutoTransform(true);
    // An SVG that isn't called one is not drawn by the reader: it would draw it, whatever it asks for.
    const QByteArray detected = rd.format();
    if (detected == "svg" || detected == "svgz") return QImage();
    // (A picture that would take more work to decode than a picture may keeps its bytes and shows as a placeholder.)
    if (tooSlowToDecode()) return QImage();
    // (The header says what the decode would take, and a picture past the limits is not decoded.)
    // (A picture that failed to decode is not tried again, and a failure lets nothing go: room is made only by a decode that was made.)
    if (decodeFailedBefore(decodedKey)) return QImage();
    const QImage made = readPictureWithinLimits(rd);
    if (made.isNull()) {
        noteDecodeFailed(decodedKey);
        return made;
    }
    if (qint64(made.width()) * made.height() <= kMostPixelsHeldByADocument) cache = made;
    holdSharedDecode(decodedKey, bytes, made);
    return made;
}

void ImageData::makePreview()
{
    preview.clear();
    QImage img = image();
    if (img.isNull()) return;
    if (std::max(img.width(), img.height()) > 512) img = img.scaled(512, 512, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    // Photos as JPEG, anything that can be see-through as PNG.
    for (const char *fmt : {img.hasAlphaChannel() ? "png" : "jpg", "png"}) {
        QBuffer buf(&preview);
        buf.open(QIODevice::WriteOnly);
        if (img.save(&buf, fmt, 85)) {
            previewFormat = QLatin1String(fmt);
            return;
        }
        preview.clear();
    }
}

QByteArray readPictureBytes(const QString &path)
{
    // A pipe would block the open for good, and a device or a file the system
    // calls empty can go on without end: only a regular file is opened.
    const QFileInfo fi(path);
    if (!fi.isFile() || fi.size() <= 0 || fi.size() > kMaxPictureFile) return QByteArray();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    // The file as opened, and one byte more than it, to see that it didn't grow.
    const qint64 size = f.size();
    if (size <= 0 || size > kMaxPictureFile) return QByteArray();
    const QByteArray bytes = f.read(size + 1);
    g_pictureFileBytes += bytes.size();
    return bytes.size() == size ? bytes : QByteArray();
}

qint64 pictureFileBytesReadForTest() { return g_pictureFileBytes.load(); }

QString addPictureFile(Document &doc, const QString &path)
{
    const QByteArray bytes = readPictureBytes(path);
    if (bytes.isEmpty()) return QString();
    return doc.addImage(bytes, QFileInfo(path).suffix().toLower(), path);
}

static QByteArray hashOf(const QByteArray &bytes) { return QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex(); }

bool readPictureFile(const QString &path, int pdfPage, QByteArray *bytes, QString *format, QSize *pixels, QByteArray *fileHash, const QString &pdfPassword)
{
    if (bytes->isEmpty()) {
        *bytes = readPictureBytes(path);
        if (bytes->isEmpty()) return false;
    }
    if (fileHash) *fileHash = hashOf(*bytes);
    *format = QFileInfo(path).suffix().toLower();
    if (*format == "jpeg") *format = "jpg";
    if (*format == "tiff") *format = "tif";
    if (*format == "pdf" || PdfDocument::looksLikePdf(*bytes)) {
        // A PDF page is kept as a PDF of that page alone; its size in
        // points, given at 96 pixels an inch like other pictures.
        const PdfDocument pdf(*bytes, pdfPassword);
        if (!pdf.isValid() || pdfPage < 0 || pdfPage >= pdf.pageCount()) return false;
        *bytes = pdf.extractPage(pdfPage);
        *format = QStringLiteral("pdf");
        *pixels = (pdf.pageSize(pdfPage) * 96.0 / 72.0).toSize();
        return !bytes->isEmpty() && pixels->isValid();
    }
    if (*format == "wmf" || *format == "emf" || Metafile::looksLikeMetafile(*bytes)) {
        Metafile m;
        if (!m.load(*bytes)) return false;
        const QSizeF s = m.naturalSize();
        *pixels = QSize(int(s.width() / 0.75), int(s.height() / 0.75));
        return true;
    }
    // From the bytes read, not from the path opened again.
    QBuffer buffer(bytes);
    QImageReader r(&buffer, format->toLatin1());
    const PictureHeader header = pictureHeaderOf(r);
    *pixels = header.size;
    if (pictureRefused(header)) return false;
    return pixels->isValid() || *format == "svg";
}

// ---------- SVG pictures ----------
namespace {

// Whether what an attribute or a style sheet says (`text`) leaves the SVG: an
// @import, or a url( that is neither a part of the SVG itself nor a picture
// inline. The parts it points at are added to `to`.
bool urlsStayInside(QStringView text, QStringList *to)
{
    if (text.contains(QLatin1String("@import"), Qt::CaseInsensitive)) return false;
    for (qsizetype at = text.indexOf(QLatin1String("url("), 0, Qt::CaseInsensitive); at >= 0; at = text.indexOf(QLatin1String("url("), at + 4, Qt::CaseInsensitive)) {
        const qsizetype end = text.indexOf(QLatin1Char(')'), at + 4);
        if (end < 0 || to->size() >= kMaxSvgParts) return false;
        QStringView target = text.mid(at + 4, end - at - 4).trimmed();
        while (!target.isEmpty() && (target.front() == QLatin1Char('"') || target.front() == QLatin1Char('\''))) target = target.mid(1);
        while (!target.isEmpty() && (target.back() == QLatin1Char('"') || target.back() == QLatin1Char('\''))) target.chop(1);
        target = target.trimmed();
        if (target.startsWith(QLatin1Char('#'))) to->append(target.mid(1).toString());
        else if (!target.startsWith(QLatin1String("data:"), Qt::CaseInsensitive)) return false;
    }
    return true;
}

// A picture inline (a data: address) in an SVG's image: of a kind the image
// reader knows other than SVG itself (which would be read without these
// checks), and with its pixels, with those of the others in the SVG, within
// the limit. `weight` gets what drawing it costs, in parts.
bool inlinePictureIsSafe(QStringView address, qint64 *pixels, qint64 *weight)
{
    const qsizetype comma = address.indexOf(QLatin1Char(','));
    if (comma < 0) return false;
    const bool base64 = address.left(comma).contains(QLatin1String("base64"), Qt::CaseInsensitive);
    const QByteArray payload = address.mid(comma + 1).toLatin1();
    QByteArray data = base64 ? QByteArray::fromBase64(payload) : QByteArray::fromPercentEncoding(payload);
    QBuffer buffer(&data);
    QImageReader reader(&buffer);
    const QByteArray kind = reader.format();
    if (kind.isEmpty() || kind == "svg" || kind == "svgz") return false;
    const QSize size = reader.size();
    if (!size.isValid()) return false;
    const qint64 n = qint64(size.width()) * size.height();
    *pixels += n;
    if (n > kMaxPicturePixels || *pixels > kMaxPicturePixels || pictureRefused(pictureHeaderOf(reader))) return false;
    *weight += n / 4096;
    return true;
}

} // namespace

bool svgIsSafe(const QByteArray &svg)
{
    std::vector<qint64> cost;                   // what each part costs to draw by itself, then with all inside it and all it uses
    std::vector<std::vector<int>> inside;       // the parts inside each part, then those it uses
    std::vector<int> open;                      // the parts being read, outermost first
    QHash<QString, QVarLengthArray<int, 2>> named;
    std::vector<std::pair<int, QString>> uses;
    qint64 pictures = 0;
    int styleAt = -1;
    QXmlStreamReader xml(svg);
    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::StartElement) {
            if (cost.size() >= size_t(kMaxSvgParts) || open.size() >= size_t(kMaxSvgDepth) || uses.size() >= size_t(kMaxSvgParts)) return false;
            const QStringView name = xml.name();
            if (cost.empty() && name != QLatin1String("svg")) return false;
            if (name == QLatin1String("script") || name == QLatin1String("foreignObject")) return false;
            const int me = int(cost.size());
            cost.push_back(name == QLatin1String("stop") ? 0 : 1);
            inside.emplace_back();
            if (!open.empty()) inside[size_t(open.back())].push_back(me);
            QStringList to;
            for (const QXmlStreamAttribute &a : xml.attributes()) {
                const QStringView attribute = a.name(), value = a.value();
                if (attribute == QLatin1String("href")) {
                    // An anchor's link only goes somewhere when it is clicked: it uses nothing, and is read by nothing.
                    // Another one is to a part of the SVG, or to a picture inline; anything else is a file or an
                    // address to read.
                    if (name == QLatin1String("a")) continue;
                    const QStringView target = value.trimmed();
                    if (target.startsWith(QLatin1Char('#'))) to.append(target.mid(1).toString());
                    else if (!target.startsWith(QLatin1String("data:"), Qt::CaseInsensitive)) return false;
                    else if (name == QLatin1String("image") && !inlinePictureIsSafe(target, &pictures, &cost.back())) return false;
                    continue;
                }
                if (attribute == QLatin1String("id")) {
                    auto &same = named[value.toString()];
                    if (same.size() >= 8) return false;
                    same.append(me);
                }
                if (!urlsStayInside(value, &to)) return false;
            }
            for (const QString &target : std::as_const(to)) uses.emplace_back(me, target);
            if (name == QLatin1String("style")) styleAt = me;
            open.push_back(me);
        } else if (token == QXmlStreamReader::EndElement) {
            if (!open.empty()) open.pop_back();
        } else if (token == QXmlStreamReader::Characters && !open.empty() && open.back() == styleAt) {
            QStringList to;
            if (!urlsStayInside(xml.text(), &to)) return false;
            for (const QString &target : std::as_const(to)) uses.emplace_back(open.back(), target);
        }
    }
    if (xml.hasError() || cost.empty()) return false;
    for (const auto &use : uses) {
        const auto parts = named.constFind(use.second);
        if (parts == named.cend()) continue;
        for (int part : *parts) inside[size_t(use.first)].push_back(part);
    }
    // The cost of the whole, each part counted once per place it is drawn: the parts and what they use,
    // added up from the inside out (and a part that uses itself, however far round, is left out).
    enum { Unseen, Open, Done };
    std::vector<char> state(cost.size(), Unseen);
    std::vector<std::pair<int, size_t>> walk{{0, 0}};
    state[0] = Open;
    while (!walk.empty()) {
        const int part = walk.back().first;
        const size_t next = walk.back().second;
        if (next < inside[size_t(part)].size()) {
            ++walk.back().second;
            const int to = inside[size_t(part)][next];
            if (state[size_t(to)] == Open) return false;
            if (state[size_t(to)] == Unseen) {
                state[size_t(to)] = Open;
                walk.emplace_back(to, 0);
            } else {
                cost[size_t(part)] += cost[size_t(to)];
                if (cost[size_t(part)] > kMaxSvgParts) return false;
            }
        } else {
            state[size_t(part)] = Done;
            const qint64 total = cost[size_t(part)];
            walk.pop_back();
            if (total > kMaxSvgParts) return false;
            if (!walk.empty()) {
                cost[size_t(walk.back().first)] += total;
                if (cost[size_t(walk.back().first)] > kMaxSvgParts) return false;
            }
        }
    }
    return true;
}

// ---------- small structs ----------
QJsonObject GridGuides::toJson() const
{
    return {{"cols", cols}, {"rows", rows}, {"colGap", colGap}, {"rowGap", rowGap}, {"center", centerGuide},
            {"baseline", baseline}, {"baselineOffset", baselineOffset}, {"hBaseline", hBaseline}, {"hBaselineOffset", hBaselineOffset}};
}
GridGuides GridGuides::fromJson(const QJsonObject &o)
{
    GridGuides g;
    g.cols = std::max(1, o["cols"].toInt(1));
    g.rows = std::max(1, o["rows"].toInt(1));
    g.colGap = o["colGap"].toDouble(14.4);
    g.rowGap = o["rowGap"].toDouble(14.4);
    g.centerGuide = o["center"].toBool();
    g.baseline = o["baseline"].toDouble(12);
    g.baselineOffset = o["baselineOffset"].toDouble();
    g.hBaseline = o["hBaseline"].toDouble(12);
    g.hBaselineOffset = o["hBaselineOffset"].toDouble();
    return g;
}

QJsonObject PageSetup::toJson() const
{
    QJsonObject o{{"size", sizeJ(size)}, {"margins", margJ(margins)}, {"sizeName", sizeName}, {"layout", int(layout)}, {"fold", int(fold)},
                  {"sheet", sizeJ(sheet)}, {"gridRows", gridRows}, {"gridCols", gridCols}, {"gapH", gapH}, {"gapV", gapV},
                  {"sideMargin", sideMargin}, {"topMargin", topMargin}};
    if (firstPageNumber != 1) o["firstPageNumber"] = firstPageNumber;
    if (!pageNumberFormat.isEmpty()) o["pageNumberFormat"] = pageNumberFormat;
    return o;
}
PageSetup PageSetup::fromJson(const QJsonObject &o, int firstMin, int firstMax)
{
    PageSetup s;
    s.size = sizeF(o["size"], s.size);
    // From 1 point to 20,000 (the other program allows 241 inches, 17,352).
    auto side = [](double v, double def) { return std::isfinite(v) ? std::clamp(v, 1.0, 20000.0) : def; };
    s.size = QSizeF(side(s.size.width(), 612), side(s.size.height(), 792));
    s.margins = margF(o["margins"], s.margins);
    s.sizeName = o["sizeName"].toString(s.sizeName);
    s.layout = Layout(std::clamp(o["layout"].toInt(), int(OnePerSheet), int(Labels)));
    s.fold = Fold(std::clamp(o["fold"].toInt(SideFoldHalf), int(SideFoldQuarter), int(TopFoldHalf)));
    s.sheet = sizeF(o["sheet"], s.size);
    s.gridRows = std::clamp(o["gridRows"].toInt(1), 1, 1000);
    s.gridCols = std::clamp(o["gridCols"].toInt(1), 1, 1000);
    auto gap = [](double v) { return std::isfinite(v) ? std::clamp(v, 0.0, 20000.0) : 0.0; };
    s.gapH = gap(o["gapH"].toDouble());
    s.gapV = gap(o["gapV"].toDouble());
    s.firstPageNumber = std::clamp(o["firstPageNumber"].toInt(1), firstMin, firstMax);
    s.pageNumberFormat = o["pageNumberFormat"].toString();
    s.sideMargin = o["sideMargin"].toDouble();
    s.topMargin = o["topMargin"].toDouble();
    return s;
}

QJsonObject TextStyle::toJson() const
{
    return {{"name", name}, {"charOnly", charOnly}, {"basedOn", basedOn}, {"next", next}, {"chr", formatToJson(chr)}, {"blk", formatToJson(blk)}};
}
TextStyle TextStyle::fromJson(const QJsonObject &o)
{
    TextStyle s;
    s.name = o["name"].toString();
    s.charOnly = o["charOnly"].toBool();
    s.basedOn = o["basedOn"].toString();
    s.next = o["next"].toString();
    formatFromJson(s.chr, o["chr"].toObject());
    formatFromJson(s.blk, o["blk"].toObject());
    return s;
}

QStringList BusinessInfo::keys()
{
    return {"name", "tagline", "person", "title", "address", "phone", "fax", "email", "web"};
}
QString BusinessInfo::label(const QString &k)
{
    struct Label {
        const char *key, *text;
    };
    static const Label labels[] = {{"name", QT_TRANSLATE_NOOP("Core", "Organization Name")},
                                   {"tagline", QT_TRANSLATE_NOOP("Core", "Tagline or Motto")},
                                   {"person", QT_TRANSLATE_NOOP("Core", "Individual Name")},
                                   {"title", QT_TRANSLATE_NOOP("Core", "Job Position or Title")},
                                   {"address", QT_TRANSLATE_NOOP("Core", "Address")},
                                   {"phone", QT_TRANSLATE_NOOP("Core", "Phone")},
                                   {"fax", QT_TRANSLATE_NOOP("Core", "Fax")},
                                   {"email", QT_TRANSLATE_NOOP("Core", "Email")},
                                   {"web", QT_TRANSLATE_NOOP("Core", "Website")}};
    for (const Label &l : labels)
        if (k == QLatin1String(l.key)) return QCoreApplication::translate("Core", l.text);
    return k;
}
QString BusinessInfo::field(const QString &k) const
{
    if (k == "name") return name;
    if (k == "tagline") return tagline;
    if (k == "person") return person;
    if (k == "title") return title;
    if (k == "address") return address;
    if (k == "phone") return phone;
    if (k == "fax") return fax;
    if (k == "email") return email;
    if (k == "web") return web;
    return {};
}
void BusinessInfo::setField(const QString &k, const QString &v)
{
    if (k == "name") name = v;
    else if (k == "tagline") tagline = v;
    else if (k == "person") person = v;
    else if (k == "title") title = v;
    else if (k == "address") address = v;
    else if (k == "phone") phone = v;
    else if (k == "fax") fax = v;
    else if (k == "email") email = v;
    else if (k == "web") web = v;
}
QJsonObject BusinessInfo::toJson() const
{
    QJsonObject o{{"setName", setName}};
    for (const auto &k : keys()) o[k] = field(k);
    if (!logoImageId.isEmpty()) o["logo"] = logoImageId;
    return o;
}
BusinessInfo BusinessInfo::fromJson(const QJsonObject &o)
{
    BusinessInfo b;
    b.setName = o["setName"].toString(b.setName);
    for (const auto &k : keys()) b.setField(k, o[k].toString());
    b.logoImageId = o["logo"].toString();
    return b;
}

QString MergeSource::value(int row, const QString &field) const
{
    const int c = fields.indexOf(field);
    if (row < 0 || row >= rows.size() || c < 0) return {};
    return rows[row].value(c);
}
QVector<int> MergeSource::includedRows() const
{
    QVector<int> out;
    for (int i = 0; i < rows.size(); ++i)
        if (i >= include.size() || include[i]) out << i;
    return out;
}
QJsonObject MergeSource::toJson() const
{
    QJsonArray rs, inc;
    for (const auto &r : rows) rs.append(QJsonArray::fromStringList(r));
    for (bool b : include) inc.append(b);
    QJsonObject o = {{"path", path}, {"fields", QJsonArray::fromStringList(fields)}, {"rows", rs}, {"include", inc}, {"pictureField", pictureField}};
    if (!keyColumn.isEmpty()) o["keyColumn"] = keyColumn;
    if (!pick.isDefault()) o["sheetPick"] = QJsonObject{{"sheet", pick.sheet}, {"range", pick.range}, {"name", pick.name}, {"headers", pick.firstRowHeaders}};
    if (place.size() == rows.size() && !place.isEmpty()) {
        QJsonArray ps;
        for (int p : place) ps.append(p);
        o["place"] = ps;
    }
    return o;
}
MergeSource MergeSource::fromJson(const QJsonObject &o)
{
    MergeSource m;
    m.path = o["path"].toString();
    for (const auto &f : o["fields"].toArray()) m.fields << f.toString();
    for (const auto &r : o["rows"].toArray()) {
        QStringList l;
        for (const auto &x : r.toArray()) l << x.toString();
        m.rows << l;
    }
    for (const auto &b : o["include"].toArray()) m.include << b.toBool();
    m.pictureField = o["pictureField"].toString();
    m.keyColumn = o["keyColumn"].toString();
    if (o.contains("sheetPick")) {
        const QJsonObject k = o["sheetPick"].toObject();
        m.pick.sheet = k["sheet"].toString().left(1000);
        m.pick.range = k["range"].toString().left(100);
        m.pick.name = k["name"].toString().left(1000);
        m.pick.firstRowHeaders = k["headers"].toBool(true);
    }
    // (a place is kept only where there is one for every row and each is a place a list can have)
    const QJsonArray ps = o["place"].toArray();
    if (ps.size() == m.rows.size()) {
        for (const auto &p : ps) {
            const double v = p.toDouble(-1);
            if (!(v >= 0 && v < 1e7) || v != std::floor(v)) { m.place.clear(); break; }
            m.place << int(v);
        }
    }
    return m;
}

QJsonObject DocProps::toJson() const
{
    QJsonObject o = {{"title", title}, {"subject", subject}, {"author", author}, {"manager", manager}, {"company", company},
                     {"category", category}, {"keywords", keywords}, {"comments", comments},
                     {"created", created.toString(Qt::ISODate)}, {"modified", modified.toString(Qt::ISODate)}};
    if (!lastModifiedBy.isEmpty()) o["lastModifiedBy"] = lastModifiedBy;
    if (printed.isValid()) o["printed"] = printed.toString(Qt::ISODate);
    if (!custom.isEmpty()) {
        QJsonArray list;
        for (const office::CustomProperty &c : custom)
            list.append(QJsonObject{{"name", c.name}, {"type", c.type}, {"value", c.value}, {"pid", c.pid}, {"fmtid", c.fmtid}, {"raw", QString::fromLatin1(c.raw.toBase64())}});
        o["custom"] = list;
    }
    return o;
}
DocProps DocProps::fromJson(const QJsonObject &o)
{
    DocProps p;
    p.title = o["title"].toString();
    p.subject = o["subject"].toString();
    p.author = o["author"].toString();
    p.manager = o["manager"].toString();
    p.company = o["company"].toString();
    p.category = o["category"].toString();
    p.keywords = o["keywords"].toString();
    p.comments = o["comments"].toString();
    p.created = QDateTime::fromString(o["created"].toString(), Qt::ISODate);
    p.modified = QDateTime::fromString(o["modified"].toString(), Qt::ISODate);
    p.lastModifiedBy = o["lastModifiedBy"].toString();
    p.printed = QDateTime::fromString(o["printed"].toString(), Qt::ISODate);
    // (a file could hold any number of them, or one of any size: the properties of a package file are capped, and so are these)
    constexpr int kMostCustom = 1000;
    constexpr int kLongestPart = 64 * 1024;
    for (const QJsonValue &v : o["custom"].toArray()) {
        if (p.custom.size() >= kMostCustom) break;
        const QJsonObject c = v.toObject();
        if (c["name"].toString().size() > kLongestPart || c["value"].toString().size() > kLongestPart || c["raw"].toString().size() > kLongestPart) continue;
        office::CustomProperty cp;
        cp.name = c["name"].toString();
        cp.type = c["type"].toString();
        cp.value = c["value"].toString();
        cp.pid = c["pid"].toInt();
        cp.fmtid = c["fmtid"].toString();
        cp.raw = QByteArray::fromBase64(c["raw"].toString().toLatin1());
        p.custom.push_back(cp);
    }
    return p;
}
office::PackageProps DocProps::toPackageProps() const
{
    office::PackageProps p;
    p.title = title;
    p.subject = subject;
    p.creator = author;
    p.keywords = keywords;
    p.comments = comments;
    p.lastModifiedBy = lastModifiedBy;
    p.category = category;
    p.company = company;
    p.manager = manager;
    p.created = created;
    p.modified = modified;
    p.printed = printed;
    p.custom = custom;
    p.truncated = truncated;
    return p;
}
void DocProps::setFromPackageProps(const office::PackageProps &p)
{
    title = p.title;
    subject = p.subject;
    author = p.creator;
    keywords = p.keywords;
    comments = p.comments;
    lastModifiedBy = p.lastModifiedBy;
    category = p.category;
    company = p.company;
    manager = p.manager;
    created = p.created;
    modified = p.modified;
    printed = p.printed;
    custom = p.custom;
    truncated = p.truncated;
}

// ---------- default styles ----------
static TextStyle mkStyle(const QString &name, double pt, bool bold, bool heading, double before = 0, double after = 6,
                         const QString &next = QString(), bool italic = false, int slot = -1)
{
    TextStyle s;
    s.name = name;
    s.basedOn = name == "Normal" ? QString() : QStringLiteral("Normal");
    s.next = next.isEmpty() ? name : next;
    s.chr.setFontPointSize(pt);
    if (bold) s.chr.setFontWeight(QFont::Bold);
    if (italic) s.chr.setFontItalic(true);
    s.chr.setProperty(tp::ThemeFont, heading ? QStringLiteral("major") : QStringLiteral("minor"));
    if (slot >= 0) s.chr.setProperty(tp::ColorRefP, ColorRef::scheme(slot).toString());
    s.blk.setTopMargin(before);
    s.blk.setBottomMargin(after);
    s.blk.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    s.blk.setProperty(tp::StyleName, name);
    return s;
}

QVector<TextStyle> defaultStyles()
{
    QVector<TextStyle> v;
    v << mkStyle("Normal", 11, false, false, 0, 6);
    v << mkStyle("Body Text", 11, false, false, 0, 8);
    v << mkStyle("Title", 36, true, true, 0, 6, "Normal", false, Accent1);
    v << mkStyle("Subtitle", 16, false, true, 0, 10, "Normal", false, Accent4);
    v << mkStyle("Heading 1", 22, true, true, 12, 6, "Normal", false, Accent1);
    v << mkStyle("Heading 2", 16, true, true, 10, 4, "Normal", false, Accent1);
    v << mkStyle("Heading 3", 13, true, true, 8, 3, "Normal");
    v << mkStyle("Heading 4", 12, true, true, 6, 2, "Normal", true);
    v << mkStyle("Quote", 14, false, true, 6, 6, "Normal", true, Accent2);
    v << mkStyle("Caption", 8.5, false, false, 2, 2, "Normal", true);
    v << mkStyle("List Bullet", 11, false, false, 0, 3);
    v << mkStyle("Address", 9, false, false, 0, 0);
    v << mkStyle("Organization Name", 14, true, true, 0, 2, "Normal", false, Accent1);
    v << mkStyle("Tagline", 10, false, false, 0, 2, "Normal", true);
    v << mkStyle("Phone Fax Email", 8, false, false, 0, 0);
    TextStyle emph;
    emph.name = "Emphasis";
    emph.charOnly = true;
    emph.chr.setFontItalic(true);
    v << emph;
    TextStyle strong;
    strong.name = "Strong";
    strong.charOnly = true;
    strong.chr.setFontWeight(QFont::Bold);
    v << strong;
    return v;
}

// ---------- Document ----------
Document::Document() { resetDefaults(); }
// (Fonts a file carried are added for the document while it exists: its going is what takes them away, whoever made it.)
Document::~Document() { office::EmbeddedFonts::release(this); }

void Document::resetDefaults()
{
    colors = builtinColorSchemes().front();
    fonts = builtinFontSchemes().front();
    styles = defaultStyles();
    biz = {BusinessInfo()};
    bizCurrent = 0;
    if (masters.isEmpty()) {
        auto m = std::make_shared<MasterPage>();
        m->id = "A";
        m->name = "Master Page A";
        masters << m;
    }
}

std::unique_ptr<Document> Document::blank(const QSizeF &size, const QString &sizeName, int pageCount)
{
    auto d = std::make_unique<Document>();
    d->setup.size = size;
    d->setup.sheet = size;
    d->setup.sizeName = sizeName;
    const double m = std::min(size.width(), size.height()) < 216 ? 9 : 36;
    d->setup.margins = QMarginsF(m, m, m, m);
    for (int i = 0; i < std::max(1, pageCount); ++i) d->addPage();
    return d;
}

MasterPage *Document::master(const QString &id) const
{
    for (const auto &m : masters)
        if (m->id == id) return m.get();
    return nullptr;
}

MasterPage *Document::masterFor(const Page &p) const { return p.masterId.isEmpty() ? nullptr : master(p.masterId); }

QVector<MasterPage *> Document::masterChain(const MasterPage *m) const
{
    QVector<MasterPage *> chain;
    for (MasterPage *at = m ? master(m->id) : nullptr; at && !chain.contains(at); at = at->baseId.isEmpty() ? nullptr : master(at->baseId))
        chain.prepend(at);
    return chain;
}

std::shared_ptr<Page> Document::addPage(int at, const QString &masterId)
{
    auto p = std::make_shared<Page>();
    p->masterId = masterId;
    if (at < 0 || at > pages.size()) pages << p;
    else pages.insert(at, p);
    return p;
}

int Document::pageIndexOf(const QString &pageId) const
{
    for (int i = 0; i < pages.size(); ++i)
        if (pages[i]->id == pageId) return i;
    return -1;
}

void Document::pageSizeChanged(const QSizeF &from)
{
    const QSizeF to = setup.size;
    if (from == to || from.width() <= 0 || from.height() <= 0) return;
    const double dw = to.width() - from.width(), dh = to.height() - from.height();
    const double kx = to.width() / from.width(), ky = to.height() / from.height();
    // Moves the objects of one page (or of a master's left or right page),
    // and sends those that no longer touch it to the scratch area.
    auto shift = [&](ItemList &items, bool twoPage) {
        ItemList kept;
        for (const ItemPtr &it : items) {
            const bool right = twoPage && it->bounds().center().x() >= from.width();
            it->moveBy(twoPage ? (right ? dw : 0) : dw / 2, dh / 2);
            const QRectF b = it->bounds().translated(right ? -to.width() : 0, 0);
            if (b.right() > 0 && b.left() < to.width() && b.bottom() > 0 && b.top() < to.height()) {
                kept.push_back(it);
            } else {
                if (right) it->moveBy(-to.width(), 0);
                scratch.push_back(it);
            }
        }
        items = kept;
    };
    auto guides = [&](PageBase &pb, bool twoPage) {
        for (double &x : pb.guides.v) x = twoPage && x >= from.width() ? to.width() + (x - from.width()) * kx : x * kx;
        for (double &y : pb.guides.h) y *= ky;
    };
    for (auto &pg : pages) {
        shift(pg->items, false);
        guides(*pg, false);
    }
    for (auto &mp : masters) {
        shift(mp->items, mp->twoPage);
        guides(*mp, mp->twoPage);
    }
    if (pageIndexOf(catalog.pageId) >= 0) catalog.rect.translate(dw / 2, dh / 2);
}

Story *Document::story(const QString &id) const
{
    auto it = stories.find(id);
    return it == stories.end() ? nullptr : it->get();
}

fields::Properties Document::fieldProperties() const
{
    fields::Properties p;
    p.author = props.author;
    p.title = props.title;
    p.subject = props.subject;
    p.keywords = props.keywords;
    p.comments = props.comments;
    p.lastSavedBy = props.lastModifiedBy;
    p.company = props.company;
    p.manager = props.manager;
    p.category = props.category;
    p.created = props.created;
    p.saved = props.modified;
    p.printed = props.printed;
    p.filePath = fieldFilePath;
    p.fileName = QFileInfo(fieldFilePath).fileName();
    return p;
}

QList<const QTextDocument *> Document::storyDocs() const
{
    QList<const QTextDocument *> out;
    for (auto it = stories.cbegin(); it != stories.cend(); ++it)
        if (it.value() && it.value()->doc) out << it.value()->doc.get();
    return out;
}

QTextDocument *Document::storyDoc(const QString &id) const
{
    Story *s = story(id);
    return s ? s->doc.get() : nullptr;
}

void Document::applyDefaultFont(QTextDocument *d) const
{
    QFont f(fonts.body);
    f.setPointSizeF(11);
    d->setDefaultFont(f);
    d->setDocumentMargin(0);
    d->setUndoRedoEnabled(false);
}

QString Document::createStory(const QString &text)
{
    auto s = std::make_shared<Story>();
    s->id = newId("s");
    s->doc = std::make_unique<QTextDocument>();
    applyDefaultFont(s->doc.get());
    if (!text.isEmpty()) setStoryText(s->doc.get(), text);
    // New text uses the Normal style.
    if (const TextStyle *n = style("Normal")) {
        QTextCursor c(s->doc.get());
        c.select(QTextCursor::Document);
        c.mergeBlockFormat(n->blk);
        c.mergeCharFormat(n->chr);
        c.mergeBlockCharFormat(n->chr);
    }
    stories.insert(s->id, s);
    return s->id;
}

QString Document::copyStory(const QString &id)
{
    Story *src = story(id);
    auto s = std::make_shared<Story>();
    s->id = newId("s");
    s->doc = std::make_unique<QTextDocument>();
    applyDefaultFont(s->doc.get());
    if (src) storyFromJson(s->doc.get(), storyToJson(src->doc.get()));
    stories.insert(s->id, s);
    return s->id;
}

void Document::removeStory(const QString &id) { stories.remove(id); }

QSet<QString> Document::storiesInUse() const
{
    QSet<QString> used;
    QStringList queue;
    auto use = [&](const QString &id) {
        if (id.isEmpty() || used.contains(id)) return;
        used.insert(id);
        queue << id;
    };
    auto usedBy = [&](Item *it) {
        if (it->type() == ItemType::Text) use(static_cast<TextItem *>(it)->storyId);
        if (it->type() == ItemType::Shape) use(static_cast<ShapeItem *>(it)->storyId);
        if (it->type() == ItemType::Table)
            for (const auto &c : static_cast<TableItem *>(it)->cells) {
                use(c.storyId);
                use(c.storyId2);
            }
    };
    forEachItem([&](Item *it, int, const QString &) { usedBy(it); });
    for (const auto &p : pages) use(p->notesStoryId);
    walkItems(extra, [&](const ItemPtr &it) { usedBy(it.get()); });
    static const QRegularExpression storyKey(QStringLiteral("\"story2?\":\"([^\"]+)\""));
    while (!queue.isEmpty()) {
        const QTextDocument *sd = storyDoc(queue.takeFirst());
        if (!sd) continue;
        for (QTextBlock b = sd->begin(); b.isValid(); b = b.next())
            for (auto f = b.begin(); !f.atEnd(); ++f) {
                const QTextCharFormat cf = f.fragment().charFormat();
                const QString field = cf.stringProperty(tp::Field);
                if (field.startsWith(QLatin1String("footnote:")) || field.startsWith(QLatin1String("endnote:"))) use(field.section(QLatin1Char(':'), 1));
                const QString object = cf.stringProperty(tp::InlineObject);
                for (auto m = storyKey.globalMatch(object); m.hasNext();) use(m.next().captured(1));
            }
    }
    return used;
}

QString Document::findImage(const QByteArray &bytes) const
{
    // Something else put pictures in or took them out (a file was read): index them again.
    if (m_imagesIndexed != images.size()) rebuildImageIndex();
    // The same buffer as a stored picture's (one image part listed by many pictures): equal without a look.
    const auto buffer = m_imageBuffers.constFind(bytes.constData());
    if (buffer != m_imageBuffers.cend()) {
        const auto it = images.constFind(*buffer);
        if (it != images.cend() && !it->linked && it->bytes.constData() == bytes.constData() && it->bytes.size() == bytes.size()) return *buffer;
    }
    const size_t hash = qHash(bytes);
    for (auto at = m_imageHashes.constFind(hash); at != m_imageHashes.cend() && at.key() == hash; ++at) {
        const auto it = images.constFind(*at);
        if (it != images.cend() && !it->linked) {
            if (it->bytes.size() == bytes.size()) g_imageBytesCompared += bytes.size();
            if (it->bytes == bytes) return *at;
        }
    }
    return QString();
}

void Document::indexImage(const QString &id)
{
    const auto it = images.constFind(id);
    if (it == images.cend() || it->linked) return;
    m_imageHashes.insert(qHash(it->bytes), id);
    m_imageBuffers.insert(it->bytes.constData(), id);
}

void Document::rebuildImageIndex() const
{
    m_imageHashes.clear();
    m_imageBuffers.clear();
    for (auto it = images.cbegin(); it != images.cend(); ++it) {
        if (it->linked) continue;
        m_imageHashes.insert(qHash(it->bytes), it.key());
        m_imageBuffers.insert(it->bytes.constData(), it.key());
    }
    m_imagesIndexed = images.size();
}

void Document::noteDecoded(const QString &id) const
{
    const auto it = images.constFind(id);
    if (it == images.cend() || it->cache.isNull()) return;
    it->used = ++m_imageClock;
    m_decodedBytes += it->cache.sizeInBytes();
    if (m_decodedBytes > imageCacheBudget) trimImageCache(id);
}

void Document::trimImageCache(const QString &keep, qint64 room) const
{
    // Counted again, as pictures may have been decoded, or their decodes dropped, behind the count.
    struct Held {
        quint64 used;
        qint64 bytes;
        const ImageData *image;
    };
    std::vector<Held> held;
    qint64 total = 0;
    for (auto it = images.cbegin(); it != images.cend(); ++it) {
        if (it->cache.isNull()) continue;
        total += it->cache.sizeInBytes();
        if (it.key() != keep) held.push_back({it->used, it->cache.sizeInBytes(), &*it});
    }
    if (total + room > imageCacheBudget) {
        std::sort(held.begin(), held.end(), [](const Held &a, const Held &b) { return a.used < b.used; });
        const qint64 aim = std::max<qint64>(0, imageCacheBudget / 4 * 3 - room);
        for (const Held &h : held) {
            if (total <= aim) break;
            total -= h.bytes;
            h.image->cache = QImage();
        }
    }
    m_decodedBytes = total;
}

void Document::dropDecodesExcept(const QSet<QString> &keep) const
{
    for (auto it = images.cbegin(); it != images.cend(); ++it)
        if (!it->cache.isNull() && !keep.contains(it.key())) it->cache = QImage();
    trimImageCache(QString());   // (the count again)
}

QString Document::addImage(const QByteArray &bytes, const QString &format, const QString &sourcePath, const QImage &decoded)
{
    const QString same = findImage(bytes);
    if (!same.isEmpty()) return same;
    ImageData d;
    d.bytes = bytes;
    d.format = format.toLower();
    d.sourcePath = sourcePath;
    d.cache = decoded;
    // Its size is read, not its picture: a decode is made when it is drawn, and kept within the budget.
    QSize size;
    if (!decoded.isNull()) {
        size = decoded.size();
    } else {
        switch (kindOf(d.format, bytes)) {
        case PictureKind::Metafile: {
            if (bytes.size() > kMaxMetafileBytes) {
                ++imagesLeftOut;
                return QString();
            }
            Metafile m;
            size = m.load(bytes) ? metafileImageSize(m) : QSize(0, 0);
            break;
        }
        case PictureKind::Pdf: {
            const QSizeF pt = PdfDocument::shared(bytes)->pageSize(0);
            size = pt.isEmpty() ? QSize(0, 0) : pdfImageSize(pt);
            break;
        }
        case PictureKind::Svg: {
            const bool again = !m_refusedSvg.isEmpty() && m_refusedSvg.constData() == bytes.constData() && m_refusedSvg.size() == bytes.size();
            if (again || !svgIsSafe(bytes)) {
                m_refusedSvg = bytes;
                ++imagesLeftOut;
                return QString();
            }
            // (too much for the renderer to read: the picture is kept, with the shape its file declares, and a gray box stands in)
            const auto r = svg::openRenderer(bytes);
            if (r) ++g_svgLoads;
            size = svgImageSize(r ? r->defaultSize() : svg::declaredSize(bytes));
            break;
        }
        case PictureKind::Raster: {
            QBuffer buf;
            buf.setData(bytes);
            QImageReader rd(&buf);
            rd.setAutoTransform(true);
            const QByteArray detected = rd.format();
            const PictureHeader header = pictureHeaderOf(rd);
            size = header.size;
            if (detected == "svg" || detected == "svgz" || pictureRefused(header)) { ++imagesLeftOut; return QString(); }
            // A kind that gives no size before it is decoded: decoded once, to learn it.
            if (!size.isValid()) {
                d.cache = d.image();
                size = d.cache.size();
            }
            break;
        }
        }
    }
    if (qint64(size.width()) * size.height() > kMaxPicturePixels) {
        ++imagesLeftOut;
        return QString();
    }
    d.pixelSize = size;
    const QString id = newId("img");
    images.insert(id, d);
    indexImage(id);
    m_imagesIndexed = images.size();
    noteDecoded(id);
    return id;
}

QString Document::addMedia(const QByteArray &bytes, const QString &contentType, const QString &extension)
{
    for (auto it = media.cbegin(); it != media.cend(); ++it)
        if (it->bytes == bytes) return it.key();
    const QString id = newId("media");
    media.insert(id, MediaData{bytes, contentType, extension.toLower()});
    return id;
}

QString Document::addLinkedImage(const QByteArray &bytes, const QString &format, const QString &path, bool keepCopy, int pdfPage, const QImage &decoded,
                                 const QByteArray &fileHash)
{
    const QFileInfo fi(path);
    const QString file = QDir::cleanPath(fi.absoluteFilePath());
    const QByteArray hash = !fileHash.isEmpty() ? fileHash : format.compare(QLatin1String("pdf"), Qt::CaseInsensitive) ? hashOf(bytes) : QByteArray();
    for (auto it = images.cbegin(); it != images.cend(); ++it)
        if (it->linked && it->sourcePath == file && it->keepsCopy == keepCopy && it->linkPage == pdfPage && it->bytes == bytes && it->fileHash == hash &&
            it->fileSize == fi.size() && it->fileTime == fi.lastModified().toMSecsSinceEpoch())
            return it.key();
    ImageData d;
    d.bytes = bytes;
    d.format = format.toLower();
    d.sourcePath = file;
    d.linked = true;
    d.keepsCopy = keepCopy;
    d.linkPage = pdfPage;
    d.fileSize = fi.size();
    d.fileTime = fi.lastModified().toMSecsSinceEpoch();
    d.fileHash = hash;
    d.cache = decoded;
    d.pixelSize = d.image().size();
    d.makePreview();
    const QString id = newId("img");
    // A link isn't indexed (only embedded pictures are found by their bytes), but it is counted as one that is.
    const bool indexed = m_imagesIndexed == images.size();
    images.insert(id, d);
    if (indexed) m_imagesIndexed = images.size();
    noteDecoded(id);
    return id;
}

namespace {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
constexpr Qt::CaseSensitivity kPathCase = Qt::CaseInsensitive;
#else
constexpr Qt::CaseSensitivity kPathCase = Qt::CaseSensitive;
#endif

bool isSeparator(QChar c) { return c == QLatin1Char('/') || c == QLatin1Char('\\'); }

// Written as absolute by some system: /x, \x, \\server\x, C:\x, C:/x.
bool looksAbsolute(const QString &p)
{
    return (!p.isEmpty() && isSeparator(p[0])) || (p.size() >= 2 && p[0].isLetter() && p[1] == QLatin1Char(':'));
}

// \\?\ and \\.\ (or with slashes): the system's own names for devices and long paths.
bool isDevicePath(const QString &p) { return p.size() >= 4 && isSeparator(p[0]) && isSeparator(p[1]) && (p[2] == QLatin1Char('?') || p[2] == QLatin1Char('.')) && isSeparator(p[3]); }

// \\server\share or //server/share.
bool isNetworkPath(const QString &p) { return p.size() >= 2 && isSeparator(p[0]) && isSeparator(p[1]); }

// `path` (cleaned) below one of `roots` (cleaned); the root it is below, or nothing.
QString rootOf(const QStringList &roots, const QString &path)
{
    for (const QString &root : roots) {
        const QString prefix = root.endsWith(QLatin1Char('/')) ? root : root + QLatin1Char('/');
        if (path.size() > prefix.size() && path.startsWith(prefix, kPathCase)) return root;
    }
    return QString();
}

#ifdef Q_OS_WIN
constexpr bool kStreamsAreNames = true;
#else
constexpr bool kStreamsAreNames = false;
#endif

bool pathInside(const QStringList &roots, const QString &path, int hops)
{
    if (path.isEmpty() || isDevicePath(path) || !QDir::isAbsolutePath(path)) return false;
    // (a stream of a file or a device name is no file to read, where the system has them)
    if (isWindowsSpecialPath(path, kStreamsAreNames)) return false;
    const QString clean = QDir::cleanPath(path);
    const QString root = rootOf(roots, clean);
    if (root.isEmpty()) return false;
    if (isNetworkPath(path) && !isNetworkPath(roots.first())) return false;
    // Each name on the way, from the folder down. A symbolic link is read, not
    // followed: where it points must be inside too, and then so must what
    // comes after it. (Windows shortcuts count as links to Qt.)
    const QStringList parts = clean.mid(root.endsWith(QLatin1Char('/')) ? root.size() : root.size() + 1).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    QString at = root;
    for (int i = 0; i < parts.size(); ++i) {
        if (parts[i].endsWith(QLatin1String(".lnk"), Qt::CaseInsensitive)) return false;
        at = QDir::cleanPath(at + QLatin1Char('/') + parts[i]);
        const QFileInfo fi(at);
        if (!fi.isSymLink()) continue;
        if (hops >= 8) return false;
        QString target = fi.symLinkTarget();
        if (target.isEmpty()) return false;
        if (QDir::isRelativePath(target)) target = fi.absolutePath() + QLatin1Char('/') + target;
        const QString rest = parts.mid(i + 1).join(QLatin1Char('/'));
        return pathInside(roots, rest.isEmpty() ? target : QDir::cleanPath(target) + QLatin1Char('/') + rest, hops + 1);
    }
    return true;
}

// Whether `path` is in `folder` or below it.
bool pathInFolder(const QString &folder, const QString &path)
{
    if (folder.isEmpty() || isDevicePath(folder) || !QDir::isAbsolutePath(folder)) return false;
    // The folder as it is spelled, and as the system names it (a link in
    // the way, or a different case): a link pointing there is inside too.
    QStringList roots{QDir::cleanPath(folder)};
    const QString canonical = QFileInfo(folder).canonicalFilePath();
    if (!canonical.isEmpty() && canonical != roots.first()) roots << canonical;
    return pathInside(roots, path, 0);
}
} // namespace

bool Document::inFolder(const QString &path) const { return pathInFolder(folder, path); }

bool Document::mayFollow(const QString &path) const
{
    if (!fromFile || pathInFolder(folder, path)) return true;
    for (const QString &allowed : allowedFolders)
        if (pathInFolder(allowed, path)) return true;
    return false;
}

void Document::allowFolder(const QString &dir)
{
    if (dir.isEmpty() || isDevicePath(dir) || !QDir::isAbsolutePath(dir)) return;
    const QString clean = QDir::cleanPath(dir);
    if (!allowedFolders.contains(clean)) allowedFolders << clean;
}

LinkStatus Document::linkStatus(const QString &imageId) const
{
    const auto it = images.constFind(imageId);
    if (it == images.cend() || !it->linked) return LinkStatus::Embedded;
    if (!it->followed) return LinkStatus::NotUpdated;
    const QFileInfo fi(it->sourcePath);
    if (!fi.isFile()) return LinkStatus::Missing;
    if (it->changed) return LinkStatus::Modified;
    if (fi.size() != it->fileSize || fi.lastModified().toMSecsSinceEpoch() != it->fileTime) return LinkStatus::Modified;
    return LinkStatus::Linked;
}

// Whether the file is a PDF that is opened only with a password.
static bool needsPdfPassword(const QString &path)
{
    const QByteArray file = readPictureBytes(path);
    return PdfDocument::looksLikePdf(file) && PdfDocument(file).needsPassword();
}

int Document::previewLinkCount() const
{
    int n = 0;
    for (auto it = images.cbegin(); it != images.cend(); ++it)
        if (it->linked && !it->followed && !it->keepsCopy) ++n;
    return n;
}

void Document::refreshLinks(bool readFiles)
{
    for (auto it = images.begin(); it != images.end(); ++it) {
        ImageData &d = it.value();
        if (!d.linked) continue;
        // A file the publication may not look at stays untouched, not even
        // asked after; what the publication stores stands in for it.
        if (readFiles) d.followed = d.followed || mayFollow(d.sourcePath);
        const LinkStatus status = linkStatus(it.key());
        // A stored copy that matches the file needs no reading of it.
        const bool stored = d.keepsCopy && !d.bytes.isEmpty();
        QByteArray bytes, hash;
        QString format;
        QSize px;
        const bool read = d.followed && status != LinkStatus::Missing && !(stored && status == LinkStatus::Linked) &&
                          readPictureFile(d.sourcePath, d.linkPage, &bytes, &format, &px, &hash);
        // A PDF with a password is never asked about here (opening a publication asks nothing): what the publication holds stands, marked Not updated, until Update Link.
        if (!read && d.followed && status != LinkStatus::Missing && !(stored && status == LinkStatus::Linked) && needsPdfPassword(d.sourcePath)) d.followed = false;
        if (read) {
            d.replaceBytes(bytes, format);
            // The file it was linked to when its contents are the same (one
            // saved again unchanged has a new date, and two others of one
            // size can share a date); with no hash kept, when size and date are.
            const bool same = d.fileHash.isEmpty() ? status == LinkStatus::Linked : hash == d.fileHash;
            const QFileInfo fi(d.sourcePath);
            if (same) {
                d.fileSize = fi.size();
                d.fileTime = fi.lastModified().toMSecsSinceEpoch();
                d.fileHash = hash;
            } else {
                // Not the file the sizes were taken from: a picture of another
                // shape must not be stretched into the old one's place.
                if (d.keepsCopy) {
                    d.fileSize = fi.size();
                    d.fileTime = fi.lastModified().toMSecsSinceEpoch();
                    d.fileHash = hash;
                } else {
                    d.changed = true;
                }
                const QSize now = d.image().size();
                if (d.pixelSize.isValid() && now != d.pixelSize)
                    forEachItem([&](Item *item, int, const QString &) {
                        auto *pic = dynamic_cast<PictureItem *>(item);
                        if (pic && pic->imageId == it.key()) pic->keepProportions(now);
                    });
                d.pixelSize = now;
            }
        } else if (!stored && !d.preview.isEmpty()) {
            // No file and no stored copy: the preview stands in.
            d.replaceBytes(d.preview, d.previewFormat);
        }
    }
}

QImage Document::image(const QString &id) const
{
    auto it = images.find(id);
    if (it == images.end()) return QImage();
    const bool decoded = !it->cache.isNull();
    // A big picture is held by the decodes all documents share, not by this one.
    if (!decoded) {
        if (const QImage shared = it->sharedDecode(); !shared.isNull()) {
            it->used = ++m_imageClock;
            return shared;
        }
    }
    if (!decoded && it->pixelSize.isValid()) {
        // Room is made before the decode, not after: a picture can come out at four bytes a pixel.
        qint64 need = qint64(it->pixelSize.width()) * it->pixelSize.height() * 4;
        if (kindOf(it->format, it->bytes) == PictureKind::Raster) need = std::max(need, pictureHeaderOf(it->bytes).heldBytes);
        if (m_decodedBytes + need > imageCacheBudget) trimImageCache(id, need);
    }
    const QImage img = it->image();
    if (decoded) it->used = ++m_imageClock;
    else noteDecoded(id);
    if (img.isNull() && it->tooComplexToDraw() && !it->tooComplexSaid) {
        it->tooComplexSaid = true;
        m_tooComplexNotice = true;
    }
    return img;
}

bool Document::pictureTooComplex(const QString &id) const
{
    const auto it = images.constFind(id);
    return it != images.cend() && it->tooComplexToDraw();
}

bool Document::pictureTooComplexToDraw(const QString &id) const
{
    const auto it = images.constFind(id);
    if (it == images.cend()) return false;
    if (it->format == QLatin1String("svg") || it->format == QLatin1String("pdf")) it->image();
    else if (it->tooSlowToDecode()) return true;
    return it->tooComplexToDraw();
}

int Document::tooComplexPictureCount() const
{
    int count = 0;
    auto look = [&](const ItemList &list) {
        walkItems(list, [&](const ItemPtr &item) {
            if (item->type() != ItemType::Picture) return;
            const auto *pic = static_cast<const PictureItem *>(item.get());
            if (!pic->imageId.isEmpty() && pictureTooComplexToDraw(pic->imageId)) ++count;
        });
    };
    for (const auto &page : pages) look(page->items);
    for (const auto &master : masters) look(master->items);
    return count;
}

bool Document::takeTooComplexNotice() const
{
    const bool said = m_tooComplexNotice;
    m_tooComplexNotice = false;
    return said;
}

QSize Document::imageSize(const QString &id) const
{
    auto it = images.find(id);
    if (it == images.end()) return {};
    if (!it->pixelSize.isValid()) return it->image().size();
    return it->pixelSize;
}

// Looks through every item, in the order the pages, masters, and scratch area hold them. `spot` gets
// where the item is, for the index.
Document::Loc Document::findScan(const QString &itemId, ItemSpot *spot) const
{
    ++m_scans;
    Loc out;
    std::function<bool(ItemList &, const ItemPtr &)> scan = [&](ItemList &l, const ItemPtr &parent) {
        for (int i = 0; i < int(l.size()); ++i) {
            if (l[i]->id == itemId) {
                out.item = l[i].get(); out.list = &l; out.index = i; out.parent = parent ? static_cast<GroupItem *>(parent.get()) : nullptr;
                if (spot) { spot->item = l[i]; spot->parent = parent; spot->index = i; }
                return true;
            }
            if (l[i]->type() == ItemType::Group && scan(static_cast<GroupItem *>(l[i].get())->children, l[i]))
                return true;
        }
        return false;
    };
    if (spot) *spot = ItemSpot();
    for (int p = 0; p < pages.size(); ++p)
        if (scan(pages[p]->items, nullptr)) {
            out.page = p;
            if (spot) { spot->page = p; spot->owner = pages[p]; }
            return out;
        }
    for (int m = 0; m < masters.size(); ++m)
        if (scan(masters[m]->items, nullptr)) {
            out.masterId = masters[m]->id;
            if (spot) { spot->master = m; spot->owner = masters[m]; }
            return out;
        }
    if (scan(const_cast<ItemList &>(scratch), nullptr)) {
        out.scratch = true;
        if (spot) spot->scratch = true;
        return out;
    }
    return Loc();
}

// Whether `spot` is still where `itemId` is: the item is alive and at its place in the list it was in, and
// that list is still one of the document's (a group's children are, if the group is still where it was).
bool Document::spotHolds(const QString &itemId, const ItemSpot &spot, Loc *out, int depth) const
{
    const ItemPtr item = spot.item.lock();
    if (!item || item->id != itemId) return false;
    ItemList *list = nullptr;
    GroupItem *group = nullptr;
    Loc up;   // where the group is: an item in one is where it is
    if (const ItemPtr gp = spot.parent.lock()) {
        if (depth > 256 || gp->type() != ItemType::Group) return false;
        const auto above = m_itemSpots.constFind(gp->id);
        if (above == m_itemSpots.constEnd() || above->item.lock() != gp || !spotHolds(gp->id, *above, &up, depth + 1)) return false;
        group = static_cast<GroupItem *>(gp.get());
        list = &group->children;
    } else if (spot.page >= 0) {
        if (spot.page >= pages.size()) return false;
        list = &pages[spot.page]->items;
        up.page = spot.page;
    } else if (spot.master >= 0) {
        if (spot.master >= masters.size()) return false;
        list = &masters[spot.master]->items;
        up.masterId = masters[spot.master]->id;
    } else if (spot.scratch) {
        list = const_cast<ItemList *>(&scratch);
        up.scratch = true;
    } else {
        return false;
    }
    if (spot.index < 0 || spot.index >= int(list->size()) || (*list)[spot.index] != item) return false;
    if (out) {
        out->item = item.get();
        out->list = list;
        out->index = spot.index;
        out->parent = group;
        out->page = up.page;
        out->masterId = up.masterId;
        out->scratch = up.scratch;
    }
    return true;
}

bool Document::respot(const QString &itemId, ItemSpot *spot, Loc *out, int depth) const
{
    const ItemPtr item = spot->item.lock();
    if (!item || item->id != itemId) return false;
    ItemList *list = nullptr;
    if (const ItemPtr gp = spot->parent.lock()) {
        if (depth > 256 || gp->type() != ItemType::Group) return false;
        const auto above = m_itemSpots.find(gp->id);
        Loc up;
        if (above == m_itemSpots.end() || above->item.lock() != gp) return false;
        if (!spotHolds(gp->id, *above, &up, depth + 1) && !respot(gp->id, &*above, &up, depth + 1)) return false;
        list = &static_cast<GroupItem *>(gp.get())->children;
    } else if (const auto owner = spot->owner.lock()) {
        // The page or master is where it was, or has moved among the others.
        if (spot->page >= 0) {
            int p = spot->page < pages.size() && pages[spot->page].get() == owner.get() ? spot->page : -1;
            for (int i = 0; p < 0 && i < pages.size(); ++i)
                if (pages[i].get() == owner.get()) p = i;
            if (p < 0) return false;
            spot->page = p;
            list = &pages[p]->items;
        } else if (spot->master >= 0) {
            int m = spot->master < masters.size() && masters[spot->master].get() == owner.get() ? spot->master : -1;
            for (int i = 0; m < 0 && i < masters.size(); ++i)
                if (masters[i].get() == owner.get()) m = i;
            if (m < 0) return false;
            spot->master = m;
            list = &masters[m]->items;
        } else {
            return false;
        }
    } else if (spot->scratch) {
        list = const_cast<ItemList *>(&scratch);
    } else {
        return false;
    }
    for (int i = 0; i < int(list->size()); ++i)
        if ((*list)[i] == item) {
            spot->index = i;
            return spotHolds(itemId, *spot, out, 0);
        }
    return false;
}

// Notes where every item is (of two with one id, the one looking through everything finds first).
void Document::indexItems() const
{
    ++m_indexings;
    m_itemSpots.clear();
    std::function<void(ItemList &, const ItemPtr &, const std::shared_ptr<PageBase> &, int, int, bool)> walk =
        [&](ItemList &l, const ItemPtr &parent, const std::shared_ptr<PageBase> &owner, int page, int master, bool inScratch) {
            for (int i = 0; i < int(l.size()); ++i) {
                ItemSpot spot;
                spot.item = l[i];
                spot.parent = parent;
                spot.owner = owner;
                spot.page = page;
                spot.master = master;
                spot.scratch = inScratch;
                spot.index = i;
                if (!m_itemSpots.contains(l[i]->id)) m_itemSpots.insert(l[i]->id, spot);
                if (l[i]->type() == ItemType::Group) walk(static_cast<GroupItem *>(l[i].get())->children, l[i], owner, page, master, inScratch);
            }
        };
    for (int p = 0; p < pages.size(); ++p) walk(pages[p]->items, nullptr, pages[p], p, -1, false);
    for (int m = 0; m < masters.size(); ++m) walk(masters[m]->items, nullptr, masters[m], -1, m, false);
    walk(const_cast<ItemList &>(scratch), nullptr, nullptr, -1, -1, true);
    m_spotsMade = m_itemSpots.size();
}

Document::Loc Document::find(const QString &itemId) const
{
    QMutexLocker lock(&m_spotsLock);
    Loc out;
    auto at = m_itemSpots.find(itemId);
    const bool seen = at != m_itemSpots.end();
    if (seen && (spotHolds(itemId, *at, &out, 0) || respot(itemId, &*at, &out, 0))) return out;
    ItemSpot spot;
    const Loc found = findScan(itemId, &spot);
    if (!found.item) return found;
    // Noted where it is, alone: unless there is no index yet, it has grown past twice what it was made for (with items gone), or the item is in
    // a group that isn't noted where it is.
    bool alone = !m_itemSpots.isEmpty() && m_itemSpots.size() <= 2 * m_spotsMade + 1024;
    if (alone)
        if (const ItemPtr gp = spot.parent.lock()) {
            const auto above = m_itemSpots.constFind(gp->id);
            alone = above != m_itemSpots.constEnd() && above->item.lock() == gp && spotHolds(gp->id, *above, nullptr, 0);
        }
    if (alone) m_itemSpots.insert(itemId, spot);
    else indexItems();
    return found;
}

ItemPtr Document::itemPtr(const QString &itemId) const
{
    Loc l = find(itemId);
    return l.list ? (*l.list)[l.index] : nullptr;
}

void Document::dropChainIndex() const
{
    QMutexLocker lock(&m_prevLock);
    m_prevBuilt = false;
    m_prevOf.clear();
    m_sectionsBuilt = false;
}

TextItem *Document::prevFrame(const QString &frameId) const
{
    for (int attempt = 0; attempt < 2; ++attempt) {
        QString prevId;
        {
            QMutexLocker lock(&m_prevLock);
            if (!m_prevBuilt) {
                m_prevOf.clear();
                forEachItem([&](Item *it, int, const QString &) {
                    if (it->type() == ItemType::Text && !static_cast<TextItem *>(it)->nextId.isEmpty()) m_prevOf.insert(static_cast<TextItem *>(it)->nextId, it->id);
                });
                m_prevBuilt = true;
            }
            prevId = m_prevOf.value(frameId);
        }
        if (prevId.isEmpty()) return nullptr;
        Item *it = item(prevId);
        if (it && it->type() == ItemType::Text && static_cast<TextItem *>(it)->nextId == frameId) return static_cast<TextItem *>(it);
        dropChainIndex();   // (the index was out of date: made again, once)
    }
    return nullptr;
}

QVector<TextItem *> Document::chainOf(const QString &frameId) const
{
    QVector<TextItem *> out;
    Item *it = item(frameId);
    if (!it || it->type() != ItemType::Text) return out;
    auto *head = static_cast<TextItem *>(it);
    QSet<QString> seen{head->id};
    while (TextItem *p = prevFrame(head->id)) {
        if (seen.contains(p->id)) break;
        seen.insert(p->id);
        head = p;
    }
    seen.clear();
    for (TextItem *f = head; f && !seen.contains(f->id);) {
        seen.insert(f->id);
        out << f;
        Item *n = f->nextId.isEmpty() ? nullptr : item(f->nextId);
        f = (n && n->type() == ItemType::Text) ? static_cast<TextItem *>(n) : nullptr;
    }
    return out;
}

ItemPtr Document::cloneItem(const Item &src, QHash<QString, QString> *ids)
{
    ItemPtr c = src.clone();
    if (ids) ids->insert(src.id, c->id);
    std::function<void(Item *, const Item *)> fix = [&](Item *it, const Item *from) {
        switch (it->type()) {
        case ItemType::Text: {
            auto *t = static_cast<TextItem *>(it);
            t->storyId = copyStory(t->storyId);
            t->nextId.clear();
            break;
        }
        case ItemType::Shape: {
            auto *s = static_cast<ShapeItem *>(it);
            if (!s->storyId.isEmpty()) s->storyId = copyStory(s->storyId);
            break;
        }
        case ItemType::Table:
            for (auto &cell : static_cast<TableItem *>(it)->cells) {
                if (!cell.storyId.isEmpty()) cell.storyId = copyStory(cell.storyId);
                if (!cell.storyId2.isEmpty()) cell.storyId2 = copyStory(cell.storyId2);
            }
            break;
        case ItemType::Group: {
            auto &kids = static_cast<GroupItem *>(it)->children;
            const auto &was = static_cast<const GroupItem *>(from)->children;
            for (int i = 0; i < int(kids.size()); ++i) {
                kids[i]->id = newId();
                if (ids && i < int(was.size())) ids->insert(was[i]->id, kids[i]->id);
                fix(kids[i].get(), i < int(was.size()) ? was[i].get() : kids[i].get());
            }
            break;
        }
        case ItemType::Line:
            if (!ids) {
                auto *l = static_cast<LineItem *>(it);
                l->start = l->end = LineItem::Glue();
            }
            break;
        default: break;
        }
    };
    fix(c.get(), &src);
    return c;
}

ItemList Document::cloneItems(const ItemList &items)
{
    QHash<QString, QString> ids;
    ItemList out;
    for (const auto &it : items) out.push_back(cloneItem(*it, &ids));
    remapGlue(out, ids);
    return out;
}

void Document::forEachItem(const std::function<void(Item *, int, const QString &)> &fn) const
{
    for (int p = 0; p < pages.size(); ++p) walkItems(pages[p]->items, [&](const ItemPtr &it) { ++g_itemsWalked; fn(it.get(), p, QString()); });
    for (const auto &m : masters) walkItems(m->items, [&](const ItemPtr &it) { ++g_itemsWalked; fn(it.get(), -1, m->id); });
    walkItems(scratch, [&](const ItemPtr &it) { ++g_itemsWalked; fn(it.get(), -1, QString()); });
}

bool Document::routeConnectors()
{
    QVector<LineItem *> glued;
    forEachItem([&](Item *it, int, const QString &) {
        if (it->type() == ItemType::Line) {
            auto *l = static_cast<LineItem *>(it);
            if (!l->start.id.isEmpty() || !l->end.id.isEmpty()) glued << l;
        }
    });
    if (glued.isEmpty()) return false;
    QHash<QString, Item *> byId;
    forEachItem([&](Item *it, int, const QString &) { byId.insert(it->id, it); });
    bool any = false;
    for (LineItem *l : glued) {
        bool moved = false;
        auto follow = [&](LineItem::Glue &g, QPointF &pt, bool &vertical) {
            if (g.id.isEmpty()) return;
            const Item *o = byId.value(g.id);
            if (!o || o == l || o->type() == ItemType::Line || g.site < 0 || g.site >= connectionSiteCount(*o)) {
                g = LineItem::Glue();
                moved = true;
                return;
            }
            bool v = false;
            const QPointF at = connectionSite(*o, g.site, &v);
            if (at != pt || v != vertical) {
                pt = at;
                vertical = v;
                moved = true;
            }
        };
        follow(l->start, l->p1, l->startVertical);
        follow(l->end, l->p2, l->endVertical);
        if (moved) {
            l->syncRect();
            any = true;
        }
    }
    return any;
}

const QStringList &Document::pageNumberFormats()
{
    static const QStringList formats{QString(), QStringLiteral("alpha"), QStringLiteral("ALPHA"), QStringLiteral("roman"), QStringLiteral("ROMAN")};
    return formats;
}

int Document::sectionCount() const
{
    int n = 1;
    for (int i = 1; i < int(pages.size()); ++i) n += pages[i]->startsSection;
    return n;
}

void Document::buildSections() const
{
    m_numPage = {1};
    m_numAt = {0};
    m_fmtPage = {1};
    m_fmtAt = {-1};
    for (int i = 1; i < int(pages.size()); ++i) {
        const Page &p = *pages[i];
        if (!p.startsSection) continue;
        if (p.sectionStart > 0) {
            m_numPage << i + 1;
            m_numAt << p.sectionStart;
        }
        if (p.sectionFormat >= 0 && p.sectionFormat < pageNumberFormats().size()) {
            m_fmtPage << i + 1;
            m_fmtAt << p.sectionFormat;
        }
    }
    m_sectionsBuilt = true;
}

int Document::pageNumberShown(int page) const
{
    QMutexLocker lock(&m_prevLock);
    if (!m_sectionsBuilt) buildSections();
    page = std::max(page, 1);
    const int k = int(std::upper_bound(m_numPage.begin(), m_numPage.end(), page) - m_numPage.begin()) - 1;
    // (A presentation may start at any 32-bit number: the sum stays inside it, and a step from the lowest one.)
    return int(std::clamp<qint64>(qint64(k == 0 ? setup.firstPageNumber : m_numAt[k]) + page - m_numPage[k], std::numeric_limits<int>::min() + 1, std::numeric_limits<int>::max()));
}

QString Document::pageNumberFormatOf(int page) const
{
    QMutexLocker lock(&m_prevLock);
    if (!m_sectionsBuilt) buildSections();
    const int k = int(std::upper_bound(m_fmtPage.begin(), m_fmtPage.end(), std::max(page, 1)) - m_fmtPage.begin()) - 1;
    return k == 0 ? setup.pageNumberFormat : pageNumberFormats()[m_fmtAt[k]];
}

// What the styles come to, kept until `styles` is written to: the styles as they were (a write to Document::styles makes its own copy of them, so
// a pointer that has changed says they have), where each name is, and each style with what its bases set.
struct StyleSet {
    QVector<TextStyle> seen;
    QHash<QString, int> at;
    QVector<TextStyle> resolved;   // by place
};

namespace {
// The deepest a chain of styles goes (a style, its base, that one's base, and so on): a deeper chain is cut where a file is read.
constexpr int kMaxStyleDepth = 64;

// A style over the look of the style it is based on (none: over nothing).
TextStyle overlay(const TextStyle &s, const TextStyle *base)
{
    TextStyle out = s;
    out.chr = QTextCharFormat();
    out.blk = QTextBlockFormat();
    if (base) {
        out.chr = base->chr;
        out.blk = base->blk;
    }
    tp::setProperties(out.chr, s.chr);
    tp::setProperties(out.blk, s.blk);
    out.chr.clearProperty(tp::DirectProps);   // (what a style holds is never hand-set text's)
    out.blk.clearProperty(tp::DirectProps);
    out.chr.clearProperty(tp::CharStyle);
    out.blk.setProperty(tp::StyleName, out.name);
    return out;
}

// A style's look as it has always been told: from the style to its furthest base, stopping at a loop.
TextStyle chainResolve(const QVector<TextStyle> &styles, const QHash<QString, int> &at, int i)
{
    QVector<int> chain{i};
    QSet<int> in{i};
    while (chain.size() <= styles.size() && !styles[chain.last()].basedOn.isEmpty()) {
        const auto b = at.constFind(styles[chain.last()].basedOn);
        if (b == at.cend() || in.contains(b.value())) break;
        chain << b.value();
        in.insert(b.value());
    }
    TextStyle out;
    for (auto it = chain.crbegin(); it != chain.crend(); ++it) out = overlay(styles[*it], it == chain.crbegin() ? nullptr : &out);
    return out;
}

std::shared_ptr<StyleSet> buildStyleSet(const QVector<TextStyle> &styles)
{
    auto set = std::make_shared<StyleSet>();
    set->seen = styles;
    const int n = int(styles.size());
    set->at.reserve(n);
    for (int i = n - 1; i >= 0; --i) set->at.insert(styles[i].name, i);   // (the first of a name wins, as style() finds it)
    set->resolved.resize(n);
    auto baseOf = [&](int i) {
        if (styles[i].basedOn.isEmpty()) return -1;
        const auto b = set->at.constFind(styles[i].basedOn);
        return b == set->at.cend() ? -1 : b.value();
    };
    // Each style over its base's look, the bases first (a chain is walked once, from its far end).
    QVector<char> state(n, 0);   // 1 on the path being walked, 2 done
    QVector<int> path;
    for (int start = 0; start < n; ++start) {
        if (state[start]) continue;
        path.clear();
        int cur = start;
        while (cur >= 0 && !state[cur]) {
            state[cur] = 1;
            path.push_back(cur);
            cur = baseOf(cur);
        }
        if (cur >= 0 && state[cur] == 1) {
            for (int i : std::as_const(path)) set->resolved[i] = chainResolve(styles, set->at, i);   // (a loop: each as the loop is told for it)
        } else {
            for (int k = int(path.size()) - 1; k >= 0; --k) {
                const int b = baseOf(path[k]);
                set->resolved[path[k]] = overlay(styles[path[k]], b >= 0 ? &set->resolved[b] : nullptr);
            }
        }
        for (int i : std::as_const(path)) state[i] = 2;
    }
    return set;
}
} // namespace

const StyleSet &Document::styleSet() const
{
    if (!m_styleSet || m_styleSet->seen.constData() != styles.constData() || m_styleSet->seen.size() != styles.size()) m_styleSet = buildStyleSet(styles);
    return *m_styleSet;
}

const TextStyle *Document::style(const QString &name) const
{
    const StyleSet &set = styleSet();
    const auto it = set.at.constFind(name);
    return it == set.at.cend() ? nullptr : &styles[it.value()];
}

TextStyle Document::resolvedStyle(const QString &name) const
{
    const StyleSet &set = styleSet();
    const auto it = set.at.constFind(name);
    return it == set.at.cend() ? TextStyle() : set.resolved[it.value()];
}

bool Document::styleLoops(const QString &style, const QString &base) const
{
    const StyleSet &set = styleSet();
    QString at = base;
    for (int steps = 0; !at.isEmpty() && steps <= styles.size(); ++steps) {
        if (at == style) return true;
        const auto it = set.at.constFind(at);
        if (it == set.at.cend()) return false;
        at = styles[it.value()].basedOn;
    }
    return !at.isEmpty();   // (a loop that never comes back to `style` is a loop already)
}

void Document::repairStyleLinks()
{
    const int n = int(styles.size());
    if (n == 0) return;
    QHash<QString, int> at;
    at.reserve(n);
    for (int i = n - 1; i >= 0; --i) at.insert(styles[i].name, i);
    QVector<int> next(n, -1);
    for (int i = 0; i < n; ++i)
        if (!styles[i].basedOn.isEmpty())
            if (const auto b = at.constFind(styles[i].basedOn); b != at.cend()) next[i] = b.value();
    // Loops. Each style is told by following its bases until one comes round again, so a style's look before the repair is the look up to the
    // link that closes the loop for it; a loop is cut where most styles (itself, and those based on it) have the look they had.
    QVector<char> state(n, 0);
    QVector<int> entry(n, -1), pos(n, -1), path;
    QVector<QVector<int>> cycles;
    for (int start = 0; start < n; ++start) {
        if (state[start]) continue;
        path.clear();
        int cur = start;
        while (cur >= 0 && !state[cur]) {
            state[cur] = 1;
            pos[cur] = int(path.size());
            path.push_back(cur);
            cur = next[cur];
        }
        if (cur >= 0 && state[cur] == 1) {
            const QVector<int> cycle = path.mid(pos[cur]);
            for (int m : cycle) entry[m] = m;
            cycles.push_back(cycle);
        }
        for (int k = int(path.size()) - 1; k >= 0; --k)
            if (entry[path[k]] < 0) entry[path[k]] = next[path[k]] >= 0 ? entry[next[path[k]]] : -1;
        for (int i : std::as_const(path)) state[i] = 2;
    }
    if (!cycles.isEmpty()) {
        QVector<int> count(n, 0);
        for (int i = 0; i < n; ++i)
            if (entry[i] >= 0) ++count[entry[i]];
        for (const QVector<int> &cycle : std::as_const(cycles)) {
            int best = 0;
            for (int k = 1; k < cycle.size(); ++k)
                if (count[cycle[k]] > count[cycle[best]]) best = k;
            const int pred = cycle[(best + int(cycle.size()) - 1) % int(cycle.size())];
            styles[pred].basedOn.clear();
            next[pred] = -1;
        }
    }
    // Chains: no deeper than kMaxStyleDepth.
    QVector<int> depth(n, -1);
    int cut = 0;
    QString firstCut;
    for (int start = 0; start < n; ++start) {
        if (depth[start] >= 0) continue;
        path.clear();
        int cur = start;
        while (cur >= 0 && depth[cur] < 0) {
            path.push_back(cur);
            cur = next[cur];
        }
        int d = cur >= 0 ? depth[cur] + 1 : 0;
        for (int k = int(path.size()) - 1; k >= 0; --k) {
            const int i = path[k];
            if (d > kMaxStyleDepth) {
                if (!cut++) firstCut = styles[i].name;
                styles[i].basedOn.clear();
                next[i] = -1;
                d = 0;
            }
            depth[i] = d++;
        }
    }
    if (cut) qWarning("JeffPub: %d style links were cut because the chains of styles were deeper than %d levels (the first at \"%s\")", cut, kMaxStyleDepth, qPrintable(firstCut));
}

QSet<QString> Document::ordinaryStoryIds() const
{
    // The text of a text box on a page. The text of a master page, of Text Art, of a table, a chart, or a shape is not in the style Normal unless it says so.
    QSet<QString> ids;
    for (int p = 0; p < pages.size(); ++p)
        walkItems(pages[p]->items, [&](const ItemPtr &it) {
            if (it->type() == ItemType::Text) ids.insert(static_cast<const TextItem &>(*it).storyId);
        });
    return ids;
}

namespace {
struct PropChange {
    int key;
    QVariant was, now;
};
struct StyleChange {
    QString to;
    QVector<PropChange> chr, blk;
    bool any() const { return !chr.isEmpty() || !blk.isEmpty(); }
};

template<class F>
QVector<PropChange> propChanges(const F &was, const F &now, int skip)
{
    QVector<PropChange> out;
    const QMap<int, QVariant> a = was.properties(), b = now.properties();
    for (auto it = a.cbegin(); it != a.cend(); ++it)
        if (it.key() != skip && b.value(it.key()) != it.value()) out.append({it.key(), it.value(), b.value(it.key())});
    for (auto it = b.cbegin(); it != b.cend(); ++it)
        if (it.key() != skip && !a.contains(it.key())) out.append({it.key(), QVariant(), it.value()});
    return out;
}

// Gives `f` what changed in its style, except the properties it was given by hand (and `skip`, which another style it is in sets).
template<class F>
bool carry(F &f, const QVector<PropChange> &changes, const QSet<int> &skip = {})
{
    const QSet<int> direct = tp::directOf(f);
    bool did = false;
    for (const PropChange &c : changes) {
        if (direct.contains(c.key) || skip.contains(c.key)) continue;
        if (c.now.isValid()) {
            if (f.property(c.key) == c.now) continue;
            f.setProperty(c.key, c.now);
        } else if (f.hasProperty(c.key)) {
            f.clearProperty(c.key);
        } else {
            continue;
        }
        did = true;
    }
    return did;
}

// The keys at which a format and a style's look differ: what the text has of its own.
template<class F>
QSet<int> differing(const F &text, const F &style)
{
    QSet<int> out;
    const QMap<int, QVariant> a = text.properties(), b = style.properties();
    for (auto it = a.cbegin(); it != a.cend(); ++it)
        if (!tp::isBookkeeping(it.key()) && b.value(it.key()) != it.value()) out.insert(it.key());
    for (auto it = b.cbegin(); it != b.cend(); ++it)
        if (!tp::isBookkeeping(it.key()) && !a.contains(it.key())) out.insert(it.key());
    return out;
}
} // namespace

int Document::changeStyles(const QVector<TextStyle> &next, const QHash<QString, QString> &renamed)
{
    const std::shared_ptr<StyleSet> was = (styleSet(), m_styleSet);
    styles = next;
    // (The links and the next styles in `next` name styles as they were called before: a style renamed is named again.)
    for (TextStyle &s : styles) {
        if (const auto r = renamed.constFind(s.basedOn); r != renamed.cend()) s.basedOn = r.value();
        if (const auto r = renamed.constFind(s.next); r != renamed.cend()) s.next = r.value();
    }
    repairStyleLinks();
    const StyleSet &now = styleSet();
    QHash<QString, StyleChange> changes;   // by the style's old name
    for (auto it = was->at.cbegin(); it != was->at.cend(); ++it) {
        const QString to = renamed.value(it.key(), it.key());
        const auto n = now.at.constFind(to);
        if (n == now.at.cend()) continue;
        StyleChange c;
        c.to = to;
        const TextStyle &before = was->resolved[it.value()], &after = now.resolved[n.value()];
        c.chr = propChanges(before.chr, after.chr, tp::CharStyle);
        c.blk = propChanges(before.blk, after.blk, tp::StyleName);
        if (c.any() || to != it.key()) changes.insert(it.key(), c);
    }
    int n = 0;
    if (changes.isEmpty() || stories.isEmpty()) return n;
    const QSet<QString> ordinary = ordinaryStoryIds();
    for (auto st = stories.cbegin(); st != stories.cend(); ++st) {
        QTextDocument *d = (*st)->doc.get();
        if (!d) continue;
        const bool plain = ordinary.contains(st.key());
        QTextCursor edit(d);
        edit.beginEditBlock();
        for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
            const QString name = b.blockFormat().stringProperty(tp::StyleName);
            // A paragraph that names no style is in Normal, in the text of a page.
            const auto own = name.isEmpty() && !plain ? changes.cend() : changes.constFind(name.isEmpty() ? QStringLiteral("Normal") : name);
            QTextCursor c(b);
            if (own != changes.cend()) {
                QTextBlockFormat bf = b.blockFormat();
                bool did = carry(bf, own->blk);
                if (!name.isEmpty() && own->to != name) {
                    bf.setProperty(tp::StyleName, own->to);
                    did = true;
                }
                if (did) {
                    c.setBlockFormat(bf);
                    ++n;
                }
                QTextCharFormat cf = b.charFormat();
                if (carry(cf, own->chr)) c.setBlockCharFormat(cf);
            }
            struct Run {
                int at, len;
                QTextCharFormat f;
            };
            QVector<Run> runs;
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                QTextCharFormat f = fr.charFormat();
                bool did = false;
                const QString cs = f.stringProperty(tp::CharStyle);
                const auto k = cs.isEmpty() ? changes.cend() : changes.constFind(cs);
                QSet<int> own2;   // (what a character style sets, the paragraph's style does not change)
                if (!cs.isEmpty()) {
                    const auto m = now.at.constFind(k != changes.cend() ? k->to : cs);
                    if (m != now.at.cend()) own2 = tp::keysOf(now.resolved[m.value()].chr);
                }
                if (own != changes.cend()) did = carry(f, own->chr, own2);
                if (k != changes.cend()) {
                    did = carry(f, k->chr) || did;
                    if (k->to != cs) {
                        f.setProperty(tp::CharStyle, k->to);
                        did = true;
                    }
                }
                if (did) runs.append({fr.position(), fr.length(), f});
            }
            for (const Run &r : runs) {
                c.setPosition(r.at);
                c.setPosition(r.at + r.len, QTextCursor::KeepAnchor);
                c.setCharFormat(r.f);
                ++n;
            }
        }
        edit.endEditBlock();
    }
    return n;
}

TextStyle Document::onlyWhatDiffers(TextStyle s) const
{
    s.chr.clearProperty(tp::DirectProps);
    s.blk.clearProperty(tp::DirectProps);
    const TextStyle base = resolvedStyle(s.basedOn);
    if (base.name.isEmpty()) return s;
    const QMap<int, QVariant> chr = s.chr.properties(), blk = s.blk.properties();
    for (auto it = chr.cbegin(); it != chr.cend(); ++it)
        if (base.chr.property(it.key()) == it.value()) s.chr.clearProperty(it.key());
    for (auto it = blk.cbegin(); it != blk.cend(); ++it)
        if (it.key() != tp::StyleName && base.blk.property(it.key()) == it.value()) s.blk.clearProperty(it.key());
    return s;
}

void Document::flatStylesToInherited()
{
    // A style made before styles followed their bases holds all its settings: the ones its base gives the same are the base's now.
    QVector<TextStyle> out = styles;
    for (TextStyle &s : out) s = onlyWhatDiffers(s);
    styles = out;
}

namespace {
// What the paragraphs and runs of a story from `from` to `to` have of their own (their properties that differ from what their style gives) is marked as set by
// hand. `merge`: a paragraph or run that already says what is its own keeps that and adds these.
void inferIn(const StyleSet &set, QTextDocument *d, int from, int to, bool plain, bool merge)
{
    QTextCursor edit(d);
    edit.beginEditBlock();
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        QString name = b.blockFormat().stringProperty(tp::StyleName);
        if (name.isEmpty() && plain) name = QStringLiteral("Normal");
        const auto at = set.at.constFind(name);
        // (A style this publication does not have gives nothing: all the text's own look is then its own.)
        static const TextStyle none;
        const TextStyle &look = at == set.at.cend() ? none : set.resolved[at.value()];
        if (at == set.at.cend() && name.isEmpty()) continue;
        QTextCursor c(b);
        QTextBlockFormat bf = b.blockFormat();
        if (merge || !bf.hasProperty(tp::DirectProps)) {
            QSet<int> keys = differing(bf, look.blk);
            if (merge) keys.unite(tp::directOf(bf));
            tp::setDirectOf(bf, keys);
            if (bf.stringProperty(tp::DirectProps) != b.blockFormat().stringProperty(tp::DirectProps)) c.setBlockFormat(bf);
        }
        QTextCharFormat bcf = b.charFormat();
        if (merge || !bcf.hasProperty(tp::DirectProps)) {
            QSet<int> keys = differing(bcf, look.chr);
            if (merge) keys.unite(tp::directOf(bcf));
            tp::setDirectOf(bcf, keys);
            if (bcf.stringProperty(tp::DirectProps) != b.charFormat().stringProperty(tp::DirectProps)) c.setBlockCharFormat(bcf);
        }
        struct Run {
            int at, len;
            QTextCharFormat f;
        };
        QVector<Run> runs;
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            QTextCharFormat f = fr.charFormat();
            if (!merge && f.hasProperty(tp::DirectProps)) continue;
            QTextCharFormat given = look.chr;
            if (const QString cs = f.stringProperty(tp::CharStyle); !cs.isEmpty())
                if (const auto m = set.at.constFind(cs); m != set.at.cend()) tp::setProperties(given, set.resolved[m.value()].chr);
            QSet<int> keys = differing(f, given);
            if (merge) keys.unite(tp::directOf(f));
            const QString was = f.stringProperty(tp::DirectProps);
            tp::setDirectOf(f, keys);
            if (f.stringProperty(tp::DirectProps) != was) runs.append({fr.position(), fr.length(), f});
        }
        for (const Run &r : runs) {
            c.setPosition(r.at);
            c.setPosition(r.at + r.len, QTextCursor::KeepAnchor);
            c.setCharFormat(r.f);
        }
    }
    edit.endEditBlock();
}
} // namespace

void Document::inferDirectFormatting()
{
    // Text made before the editor told which of its properties were set by hand: those that differ from what its style gives are, the rest follow the style.
    const StyleSet &set = styleSet();
    const QSet<QString> ordinary = ordinaryStoryIds();
    for (auto st = stories.cbegin(); st != stories.cend(); ++st)
        if (QTextDocument *d = (*st)->doc.get()) inferIn(set, d, 0, d->characterCount(), ordinary.contains(st.key()), false);
}

void Document::adoptText(QTextDocument *d, int from, int to)
{
    // Text that came from another publication (or another place): what it has that differs from the style it names here keeps its look, as its own.
    bool plain = false;
    const QSet<QString> ordinary = ordinaryStoryIds();
    for (auto st = stories.cbegin(); st != stories.cend(); ++st)
        if ((*st)->doc.get() == d) plain = ordinary.contains(st.key());
    inferIn(styleSet(), d, from, to, plain, true);
}

void Document::deleteStyle(const QString &name)
{
    const int at = int(std::find_if(styles.cbegin(), styles.cend(), [&](const TextStyle &s) { return s.name == name; }) - styles.cbegin());
    if (at >= styles.size()) return;
    const std::shared_ptr<StyleSet> held = (styleSet(), m_styleSet);   // (kept: writing to `styles` below makes the set made again)
    const StyleSet &set = *held;
    const TextStyle gone = resolvedStyle(name);
    // The text in the style keeps its look, as what it was given by hand, and is in no style (a new style of the name takes nothing).
    for (auto st = stories.cbegin(); st != stories.cend(); ++st) {
        QTextDocument *d = (*st)->doc.get();
        if (!d) continue;
        QTextCursor edit(d);
        edit.beginEditBlock();
        for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
            QTextCursor c(b);
            const bool inStyle = b.blockFormat().stringProperty(tp::StyleName) == name;
            if (inStyle) {
                QTextBlockFormat bf = b.blockFormat();
                const QMap<int, QVariant> props = gone.blk.properties();
                for (auto it = props.cbegin(); it != props.cend(); ++it)
                    if (!tp::isBookkeeping(it.key()) && !bf.hasProperty(it.key())) bf.setProperty(it.key(), it.value());
                tp::addDirect(bf, gone.blk);
                bf.clearProperty(tp::StyleName);
                c.setBlockFormat(bf);
            }
            auto freeze = [&](QTextCharFormat &f, const TextStyle &look) {
                const QMap<int, QVariant> props = look.chr.properties();
                for (auto it = props.cbegin(); it != props.cend(); ++it)
                    if (!tp::isBookkeeping(it.key()) && !f.hasProperty(it.key())) f.setProperty(it.key(), it.value());
                tp::addDirect(f, look.chr);
            };
            if (inStyle) {
                QTextCharFormat bcf = b.charFormat();
                freeze(bcf, gone);
                c.setBlockCharFormat(bcf);
            }
            struct Run {
                int at, len;
                QTextCharFormat f;
            };
            QVector<Run> runs;
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                QTextCharFormat f = fr.charFormat();
                bool did = false;
                if (inStyle) {
                    freeze(f, gone);
                    did = true;
                }
                if (f.stringProperty(tp::CharStyle) == name) {
                    freeze(f, gone);
                    f.clearProperty(tp::CharStyle);
                    did = true;
                }
                if (did) runs.append({fr.position(), fr.length(), f});
            }
            for (const Run &r : runs) {
                c.setPosition(r.at);
                c.setPosition(r.at + r.len, QTextCursor::KeepAnchor);
                c.setCharFormat(r.f);
            }
        }
        edit.endEditBlock();
    }
    const QString base = styles[at].basedOn == name || styleLoops(name, styles[at].basedOn) ? QString() : styles[at].basedOn;
    QVector<TextStyle> next = styles;
    QVector<TextStyle> probe = styles;
    probe.removeAt(at);
    for (TextStyle &p : probe)
        if (p.basedOn == name) p.basedOn = base;
    const std::shared_ptr<StyleSet> probeSet = buildStyleSet(probe);
    for (TextStyle &child : next) {
        if (child.basedOn != name || child.name == name) continue;
        const TextStyle was = set.resolved[set.at.value(child.name)];
        const auto pn = probeSet->at.constFind(child.name);
        const TextStyle now = pn == probeSet->at.cend() ? TextStyle() : probeSet->resolved[pn.value()];
        child.basedOn = base;
        // What the child took from the deleted style, and the base does not give, is the child's own now.
        for (const PropChange &c : propChanges(now.chr, was.chr, tp::CharStyle)) c.now.isValid() ? child.chr.setProperty(c.key, c.now) : child.chr.clearProperty(c.key);
        for (const PropChange &c : propChanges(now.blk, was.blk, tp::StyleName)) c.now.isValid() ? child.blk.setProperty(c.key, c.now) : child.blk.clearProperty(c.key);
    }
    next.removeAt(at);
    for (TextStyle &s : next)
        if (s.next == name) s.next = s.name;
    styles = next;
    repairStyleLinks();
}

static QJsonObject pageBaseJ(const PageBase &p, const QSet<QString> *chartIds = nullptr)
{
    QJsonObject o{{"id", p.id}, {"items", itemsJ(p.items)}};
    if (p.background.type != Fill::NoFill) o["background"] = p.background.toJson();
    if (p.bgBwMode != BwMode::White) o["bgBw"] = bwModeName(p.bgBwMode);
    if (!p.guides.h.isEmpty()) o["guidesH"] = dblJ(p.guides.h);
    if (!p.guides.v.isEmpty()) o["guidesV"] = dblJ(p.guides.v);
    if (!p.showMasterItems) o["masterItems"] = false;
    if (!p.props.isEmpty()) o["props"] = chartIds ? propsKeptForSave(p.props, *chartIds) : p.props;
    return o;
}
static void pageBaseF(PageBase &p, const QJsonObject &o)
{
    p.id = o["id"].toString(p.id);
    p.items = itemsF(o["items"]);
    p.background = Fill::fromJson(o["background"].toObject());
    p.bgBwMode = o.contains("bgBw") ? bwModeFromName(o["bgBw"].toString()) : BwMode::White;
    p.guides.h = dblF(o["guidesH"]);
    p.guides.v = dblF(o["guidesV"]);
    p.showMasterItems = o["masterItems"].toBool(true);
    p.props = o["props"].toObject();
}

QRectF CatalogArea::cell(int k) const
{
    const int c = std::max(1, cols), r = std::max(1, rows);
    const QSizeF sz(rect.width() / c, rect.height() / r);
    return QRectF(rect.left() + (k % c) * sz.width(), rect.top() + (k / c) * sz.height(), sz.width(), sz.height());
}

bool CatalogArea::inTemplate(const QRectF &bounds) const
{
    return isActive() && cell(0).contains(bounds.center());
}

QJsonObject CatalogArea::toJson() const
{
    return {{"page", pageId}, {"x", rect.x()}, {"y", rect.y()}, {"w", rect.width()}, {"h", rect.height()}, {"rows", rows}, {"cols", cols}};
}

CatalogArea CatalogArea::fromJson(const QJsonObject &o)
{
    CatalogArea a;
    a.pageId = o["page"].toString();
    auto sane = [](double v) { return std::isfinite(v) ? std::clamp(v, -1e6, 1e6) : 0.0; };
    a.rect = QRectF(sane(o["x"].toDouble()), sane(o["y"].toDouble()), sane(o["w"].toDouble()), sane(o["h"].toDouble()));
    a.rows = std::clamp(o["rows"].toInt(2), 1, 50);
    a.cols = std::clamp(o["cols"].toInt(1), 1, 50);
    return a;
}

QJsonObject Document::toJson() const
{
    QJsonObject o;
    o["format"] = "jeffpub";
    o["version"] = 1;
    o["styleModel"] = 2;   // (2: styles hold what they set over their bases, and text tells what was set by hand)
    o["setup"] = setup.toJson();
    QJsonArray ms, ps, ss, st, bz, imgs;
    // (what a chart keeps beside it is saved while the chart is in the document: the entry of a deleted chart waits in the undo history, which is made of these)
    QSet<QString> chartIds;
    bool keptCharts = false;
    for (const auto &m : masters) keptCharts = keptCharts || m->props.contains(QStringLiteral("charts"));
    for (const auto &p : pages) keptCharts = keptCharts || p->props.contains(QStringLiteral("charts"));
    if (keptCharts) chartIds = chartIdsIn(*this);
    for (const auto &m : masters) {
        QJsonObject mo = pageBaseJ(*m, keptCharts ? &chartIds : nullptr);
        mo["name"] = m->name;
        mo["abbr"] = m->abbr;
        mo["twoPage"] = m->twoPage;
        mo["grid"] = m->grid.toJson();
        if (!m->baseId.isEmpty()) mo["base"] = m->baseId;
        ms.append(mo);
    }
    for (const auto &p : pages) {
        QJsonObject po = pageBaseJ(*p, keptCharts ? &chartIds : nullptr);
        po["master"] = p->masterId;
        if (!p->title.isEmpty()) po["title"] = p->title;
        if (!p->notesStoryId.isEmpty()) po["notes"] = p->notesStoryId;
        if (p->hidden) po["hidden"] = true;
        if (p->startsSection) {
            po["section"] = true;
            if (p->sectionStart > 0) po["sectionStart"] = p->sectionStart;
            if (p->sectionFormat >= 0) po["sectionFormat"] = p->sectionFormat;
        }
        ps.append(po);
    }
    for (auto it = stories.cbegin(); it != stories.cend(); ++it) {
        QJsonObject so = storyToJson((*it)->doc.get());
        so["id"] = it.key();
        ss.append(so);
    }
    for (const auto &s : styles) st.append(s.toJson());
    for (const auto &b : biz) bz.append(b.toJson());
    for (auto it = images.cbegin(); it != images.cend(); ++it) {
        QJsonObject io{{"id", it.key()}, {"format", it->format}, {"w", it->pixelSize.width()}, {"h", it->pixelSize.height()},
                       {"source", it->sourcePath}, {"linked", it->linked}};
        if (it->linked) {
            io["copy"] = it->keepsCopy;
            if (it->linkPage) io["page"] = it->linkPage;
            io["fileSize"] = double(it->fileSize);
            io["fileTime"] = double(it->fileTime);
            if (!it->fileHash.isEmpty()) io["fileHash"] = QString::fromLatin1(it->fileHash);
        }
        imgs.append(io);
    }
    o["masters"] = ms;
    o["pages"] = ps;
    o["scratch"] = itemsJ(scratch);
    if (!extra.empty()) o["extra"] = itemsJ(extra);
    o["stories"] = ss;
    o["styles"] = st;
    o["business"] = bz;
    o["businessCurrent"] = bizCurrent;
    o["images"] = imgs;
    QJsonArray cs;
    for (int i = 0; i < SlotCount; ++i) cs.append(colorToString(colors.c[i]));
    o["colorScheme"] = QJsonObject{{"name", colors.name}, {"colors", cs}};
    o["fontScheme"] = QJsonObject{{"name", fonts.name}, {"heading", fonts.heading}, {"body", fonts.body}};
    o["merge"] = merge.toJson();
    if (catalog.isActive()) o["catalog"] = catalog.toJson();
    o["props"] = props.toJson();
    o["template"] = templateId;
    o["templateOptions"] = templateOptions;
    o["facing"] = facingPages;
    if (std::abs(defaultTabStop - 36) > 1e-9) o["defaultTab"] = defaultTabStop;
    if (!rulerZero.isNull()) o["rulerZero"] = QJsonArray{rulerZero.x(), rulerZero.y()};
    if (!appData.isEmpty()) o["appData"] = appData;
    if (!viewGuides.h.isEmpty()) o["viewGuidesH"] = dblJ(viewGuides.h);
    if (!viewGuides.v.isEmpty()) o["viewGuidesV"] = dblJ(viewGuides.v);
    if (!pubFonts.isEmpty()) o["pubFonts"] = QJsonArray::fromStringList(pubFonts);
    QJsonArray spots;
    for (int i = 0; i < print.spotColors.size(); ++i)
        spots.append(QJsonObject{{"name", print.spotName(i)}, {"color", colorToString(print.spotColors[i])}});
    o["print"] = QJsonObject{{"model", int(print.model)}, {"spots", spots}, {"embedFonts", print.embedFonts},
                            {"overprint", QJsonObject{{"text", print.overprint.text}, {"textBelow", print.overprint.textBelow},
                                                      {"lines", print.overprint.lines}, {"fills", print.overprint.fills},
                                                      {"threshold", print.overprint.threshold}}}};
    return o;
}

Document::Snapshot Document::snapshot() const
{
    Snapshot s;
    s.json = toJson();
    // (Pictures of its own: the decodes the window keeps and trims as it draws are not copied, and no node is shared with the window's maps.)
    for (auto it = images.cbegin(); it != images.cend(); ++it) {
        ImageData own = it.value();
        own.cache = QImage();
        own.used = 0;
        s.images.insert(it.key(), own);
    }
    for (auto it = media.cbegin(); it != media.cend(); ++it) s.media.insert(it.key(), it.value());
    s.fontAliases = fontAliases;
    s.folder = folder;
    s.imagesLeftOut = imagesLeftOut;
    s.imageCacheBudget = imageCacheBudget;
    s.slideText = slideText;
    s.wordText = wordText;
    s.slidePictures = slidePictures;
    s.textPolicy = textPolicy;
    return s;
}

std::unique_ptr<Document> Document::fromSnapshot(const Snapshot &s)
{
    auto d = std::make_unique<Document>();
    d->images = s.images;
    d->media = s.media;
    d->fontAliases = s.fontAliases;
    d->folder = s.folder;
    d->imagesLeftOut = s.imagesLeftOut;
    d->imageCacheBudget = s.imageCacheBudget;
    d->slideText = s.slideText;
    d->wordText = s.wordText;
    d->slidePictures = s.slidePictures;
    d->textPolicy = s.textPolicy;
    d->fromJson(s.json);
    return d;
}

// Whether an object, or one inside it, needs a story the publication doesn't have.
static bool namesMissingStory(const Document &d, const Item &it)
{
    auto missing = [&](const QString &storyId, bool needed) { return (needed || !storyId.isEmpty()) && !d.stories.contains(storyId); };
    switch (it.type()) {
    case ItemType::Text: return missing(static_cast<const TextItem &>(it).storyId, true);
    case ItemType::Shape: return missing(static_cast<const ShapeItem &>(it).storyId, false);
    case ItemType::Table:
        for (const TableCell &c : static_cast<const TableItem &>(it).cells)
            if (missing(c.storyId, false) || missing(c.storyId2, false)) return true;
        return false;
    case ItemType::Group:
        for (const ItemPtr &c : static_cast<const GroupItem &>(it).children)
            if (namesMissingStory(d, *c)) return true;
        return false;
    default: return false;
    }
}

void Document::fromJson(const QJsonObject &o)
{
    g_equations = EquationBudget();
    dropChainIndex();
    // (A presentation's numbers go as far as its file format's attribute does.)
    setup = slideText ? PageSetup::fromJson(o["setup"].toObject(), PageSetup::kFirstSlideMin, PageSetup::kFirstSlideMax) : PageSetup::fromJson(o["setup"].toObject());
    masters.clear();
    pages.clear();
    stories.clear();
    for (const auto &v : o["masters"].toArray()) {
        const auto mo = v.toObject();
        auto m = std::make_shared<MasterPage>();
        pageBaseF(*m, mo);
        m->name = mo["name"].toString();
        m->abbr = mo["abbr"].toString("A");
        m->twoPage = mo["twoPage"].toBool();
        m->grid = GridGuides::fromJson(mo["grid"].toObject());
        m->baseId = mo["base"].toString();
        masters << m;
    }
    for (const auto &v : o["pages"].toArray()) {
        const auto po = v.toObject();
        auto p = std::make_shared<Page>();
        pageBaseF(*p, po);
        p->masterId = po["master"].toString();
        p->title = po["title"].toString();
        p->notesStoryId = po["notes"].toString();
        p->hidden = po["hidden"].toBool();
        // (the first page has no section of its own; a number is held to what Format Page Numbers allows, a format to the five there are)
        p->startsSection = po["section"].toBool() && !pages.isEmpty();
        if (p->startsSection) {
            p->sectionStart = std::clamp(po["sectionStart"].toInt(0), 0, 1000);
            p->sectionFormat = std::clamp(po["sectionFormat"].toInt(-1), -1, int(pageNumberFormats().size()) - 1);
        }
        pages << p;
    }
    scratch = itemsF(o["scratch"]);
    extra = itemsF(o["extra"]);
    // Ids in a file are not always unique: the first item with one keeps it, and each later one gets its own,
    // so an item is found, deleted, and linked by its own id. (Links to the id stay with the first.)
    {
        QSet<QString> seen;
        auto own = [&](const ItemPtr &it) {
            if (seen.contains(it->id)) it->id = newId();
            seen.insert(it->id);
        };
        for (const auto &p : pages) walkItems(p->items, own);
        for (const auto &m : masters) walkItems(m->items, own);
        walkItems(scratch, own);
    }
    const auto cso = o["colorScheme"].toObject();
    colors.name = cso["name"].toString();
    const auto cs = cso["colors"].toArray();
    for (int i = 0; i < SlotCount && i < cs.size(); ++i) colors.c[i] = colorFromString(cs[i].toString());
    const auto fso = o["fontScheme"].toObject();
    fonts = {fso["name"].toString(), fso["heading"].toString(), fso["body"].toString()};
    for (const auto &v : o["stories"].toArray()) {
        const auto so = v.toObject();
        auto s = std::make_shared<Story>();
        s->id = so["id"].toString();
        s->doc = std::make_unique<QTextDocument>();
        applyDefaultFont(s->doc.get());
        storyFromJson(s->doc.get(), so);
        stories.insert(s->id, s);
    }
    // Extra content that names a story the file doesn't have (a damaged file) is dropped.
    extra.erase(std::remove_if(extra.begin(), extra.end(), [&](const ItemPtr &it) { return namesMissingStory(*this, *it); }), extra.end());
    styles.clear();
    for (const auto &v : o["styles"].toArray()) styles << TextStyle::fromJson(v.toObject());
    repairStyleLinks();
    if (styles.isEmpty()) styles = defaultStyles();
    biz.clear();
    for (const auto &v : o["business"].toArray()) biz << BusinessInfo::fromJson(v.toObject());
    if (biz.isEmpty()) biz << BusinessInfo();
    bizCurrent = std::clamp(o["businessCurrent"].toInt(), 0, int(biz.size()) - 1);
    // Image metadata; bytes are attached by the file loader.
    for (const auto &v : o["images"].toArray()) {
        const auto io = v.toObject();
        ImageData &d = images[io["id"].toString()];
        d.format = io["format"].toString();
        d.pixelSize = QSize(io["w"].toInt(), io["h"].toInt());
        d.sourcePath = io["source"].toString();
        d.linked = io["linked"].toBool();
        d.keepsCopy = io["copy"].toBool(true);
        d.linkPage = io["page"].toInt();
        d.fileSize = qint64(io["fileSize"].toDouble());
        d.fileTime = qint64(io["fileTime"].toDouble());
        d.fileHash = io["fileHash"].toString().toLatin1();
        // Where the file is from the publication wins over where it was.
        // (A relative path that is written as absolute is ignored, and one
        // that leads out of the folder is not looked at.)
        const QString relative = io["relative"].toString();
        if (d.linked && !relative.isEmpty() && !folder.isEmpty() && !looksAbsolute(relative)) {
            const QString found = QDir::cleanPath(QDir(folder).absoluteFilePath(relative));
            if (inFolder(found) && QFileInfo(found).isFile()) d.sourcePath = found;
            else if (!QDir::isAbsolutePath(d.sourcePath)) d.sourcePath = found;   // the full path says nothing
        }
    }
    merge = MergeSource::fromJson(o["merge"].toObject());
    catalog = CatalogArea::fromJson(o["catalog"].toObject());
    props = DocProps::fromJson(o["props"].toObject());
    templateId = o["template"].toString();
    templateOptions = o["templateOptions"].toObject();
    facingPages = o["facing"].toBool();
    defaultTabStop = std::clamp(o["defaultTab"].toDouble(36), 1.0, 1584.0);
    appData = o["appData"].toObject();
    viewGuides.h = dblF(o["viewGuidesH"]);
    viewGuides.v = dblF(o["viewGuidesV"]);
    const QJsonArray rz = o["rulerZero"].toArray();
    rulerZero = rz.size() == 2 ? QPointF(rz[0].toDouble(), rz[1].toDouble()) : QPointF();
    pubFonts.clear();
    for (const auto &f : o["pubFonts"].toArray()) pubFonts << f.toString();
    const auto pr = o["print"].toObject();
    print.model = PrintInfo::ColorModel(pr["model"].toInt());
    print.spotColors.clear();
    print.spotNames.clear();
    for (const auto &c : pr["spots"].toArray()) {
        if (c.isString()) {   // older files: the color alone
            print.spotColors << QColor(c.toString());
            print.spotNames << QString();
        } else {
            print.spotColors << colorFromString(c.toObject()["color"].toString());
            print.spotNames << c.toObject()["name"].toString();
        }
    }
    print.embedFonts = pr["embedFonts"].toBool(true);
    {
        const QJsonObject op = pr["overprint"].toObject();
        const OverprintSettings def;
        print.overprint.text = op["text"].toBool(def.text);
        print.overprint.textBelow = std::clamp(op["textBelow"].toDouble(def.textBelow), 0.0, 1638.0);
        print.overprint.lines = op["lines"].toBool(def.lines);
        print.overprint.fills = op["fills"].toBool(def.fills);
        print.overprint.threshold = std::clamp(op["threshold"].toInt(def.threshold), 1, 100);
    }
    // A file with no masters keeps its colors, fonts, styles, and business info; it just gets the first master.
    if (masters.isEmpty()) {
        auto m = std::make_shared<MasterPage>();
        m->id = "A";
        m->name = "Master Page A";
        masters << m;
    }
    // A publication always has a page.
    if (pages.isEmpty()) addPage();
    // A connector from an older save names a side of what it is attached to: it is the site on that side of the object, once the objects are all here.
    {
        QHash<QString, Item *> byId;
        QVector<LineItem *> sided;
        forEachItem([&](Item *it, int, const QString &) {
            byId.insert(it->id, it);
            if (it->type() != ItemType::Line) return;
            auto *l = static_cast<LineItem *>(it);
            if (l->start.sideNumber || l->end.sideNumber) sided << l;
        });
        for (LineItem *l : sided)
            for (LineItem::Glue *g : {&l->start, &l->end}) {
                if (!g->sideNumber) continue;
                if (const Item *o = byId.value(g->id)) g->site = connectionSiteOnSide(*o, g->site);
                g->sideNumber = false;
            }
    }
    // Only so many charts, of so many bytes, stay charts; the rest are the pictures they are drawn as.
    chartsKeptAsPictures = limitChartsRead(*this);
    chartWorkbooksNotKept = limitKeptWorkbooks(*this);
    equationsLeftOut = g_equations.leftOut;
    // A file made before styles followed their bases (and before the text told what was set by hand): its styles hold only what they set over a base, and
    // its text takes what it has that differs from its style as its own. This is the one place that is guessed; saved again, it is known.
    if (o["styleModel"].toInt() < 2) {
        flatStylesToInherited();
        inferDirectFormatting();
    }
}

} // namespace jp
