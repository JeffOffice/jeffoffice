#include "render/svgscan.h"

#include <QBuffer>
#include <QImageReader>
#include <QStringConverter>
#include <atomic>
#include <cctype>
#include <cstring>
#include <optional>
#include <zlib.h>

namespace jp::svg {

namespace {

// The text the renderer will read, as UTF-8 bytes the scan can walk: a gzip's inflated (as the renderer inflates it, once), UTF-16 and UTF-32 decoded (by byte order mark, or by the
// NUL bytes they show in the first four), a UTF-8 mark dropped. False for what cannot be walked: one that is more than kMostScanBytes, or an XML declaration that names an encoding that
// is not UTF-8, ASCII, or Latin-1 (the same bytes for every "<" and name that is counted).
constexpr qsizetype kMostScanBytes = qsizetype(64) << 20;
bool textToScan(const QByteArray &in, QByteArray *out)
{
    if (in.size() > kMostScanBytes) return false;
    QByteArray bytes = in;
    if (bytes.size() >= 2 && uchar(bytes[0]) == 0x1f && uchar(bytes[1]) == 0x8b) {
        z_stream z{};
        if (inflateInit2(&z, 15 + 16) != Z_OK) return false;
        QByteArray inflated;
        z.next_in = reinterpret_cast<Bytef *>(bytes.data());
        z.avail_in = uInt(bytes.size());
        char chunk[65536];
        int rc = Z_OK;
        while (rc == Z_OK) {
            z.next_out = reinterpret_cast<Bytef *>(chunk);
            z.avail_out = sizeof chunk;
            rc = inflate(&z, Z_NO_FLUSH);
            inflated.append(chunk, qsizetype(sizeof chunk - z.avail_out));
            if (inflated.size() > kMostScanBytes) rc = Z_DATA_ERROR;
        }
        inflateEnd(&z);
        if (rc != Z_STREAM_END) return false;
        bytes = inflated;
    }
    const auto at = [&](int i) { return i < bytes.size() ? uchar(bytes[i]) : 0xffu; };
    std::optional<QStringConverter::Encoding> wide;
    qsizetype skip = 0;
    if (at(0) == 0xef && at(1) == 0xbb && at(2) == 0xbf) skip = 3;
    else if (at(0) == 0xff && at(1) == 0xfe && at(2) == 0 && at(3) == 0) { wide = QStringConverter::Utf32LE; skip = 4; }
    else if (at(0) == 0 && at(1) == 0 && at(2) == 0xfe && at(3) == 0xff) { wide = QStringConverter::Utf32BE; skip = 4; }
    else if (at(0) == 0xff && at(1) == 0xfe) { wide = QStringConverter::Utf16LE; skip = 2; }
    else if (at(0) == 0xfe && at(1) == 0xff) { wide = QStringConverter::Utf16BE; skip = 2; }
    else if (bytes.size() >= 4) {
        const bool n0 = at(0) == 0, n1 = at(1) == 0, n2 = at(2) == 0, n3 = at(3) == 0;
        if (n0 && n1 && n2 && !n3) wide = QStringConverter::Utf32BE;
        else if (!n0 && n1 && n2 && n3) wide = QStringConverter::Utf32LE;
        else if (n0 && !n1) wide = QStringConverter::Utf16BE;
        else if (!n0 && n1) wide = QStringConverter::Utf16LE;
    }
    if (wide) {
        QStringDecoder decoder(*wide);
        const QString text = decoder.decode(QByteArrayView(bytes).mid(skip));
        *out = text.toUtf8();
        return out->size() <= kMostScanBytes;
    }
    *out = skip ? bytes.mid(skip) : bytes;
    // (an encoding named in the XML declaration, in the first 200 bytes)
    const QByteArray head = out->left(200);
    if (head.startsWith("<?xml")) {
        const qsizetype e = head.indexOf("encoding");
        if (e >= 0) {
            const qsizetype q = head.indexOf('=', e);
            qsizetype from = q < 0 ? -1 : q + 1;
            while (from > 0 && from < head.size() && (head[from] == ' ' || head[from] == '\t')) ++from;
            if (from > 0 && from < head.size() && (head[from] == '"' || head[from] == '\'')) {
                const qsizetype to = head.indexOf(head[from], from + 1);
                const QByteArray name = to < 0 ? QByteArray("?") : head.mid(from + 1, to - from - 1).toLower();
                static const QList<QByteArray> fine = {"utf-8", "utf8", "us-ascii", "ascii", "iso-8859-1", "latin1", "latin-1", "iso_8859-1"};
                if (!fine.contains(name)) return false;
            }
        }
    }
    return true;
}

} // namespace

// One pass over the bytes, no look-back, nothing parsed as XML. It is made to be at least as strict as the reader, never to agree with it: a "<" that is not followed by "/", "!", or "?"
// is a part whatever comes next, a name is its local name (after a prefix and a colon) compared without case, and a quote does not hide a "<" (an attribute value that holds one is not
// well formed, and the reader refuses it; counting it here only counts more). Comments, CDATA sections, and processing instructions are skipped, as the reader skips them; one that is
// not closed ends the scan as refused. Entities are not expanded (a file that multiplies parts by entities is 1.7 seconds at the most, and is refused later by the drawing's own count).
bool withinParseLimits(const QByteArray &svg, qint64 *steps)
{
    qint64 tags = 0;
    if (steps) *steps = 0;
    QByteArray text;
    if (!textToScan(svg, &text)) return false;
    int stops = 0, stopsInFile = 0, linked = 0;
    qint64 styleBytes = 0;
    qsizetype styleFrom = -1;
    bool ok = true;
    const char *const data = text.constData();
    const qsizetype n = text.size();
    const auto find = [&](qsizetype from, const char *what) -> qsizetype {
        const qsizetype at = QByteArrayView(data + from, n - from).indexOf(QByteArrayView(what));
        return at < 0 ? -1 : from + at;
    };
    // Where the tag that has gone as far as `from` ends (its ">"), or the end of the bytes.
    const auto tagEnd = [&](qsizetype from) {
        const void *gt = memchr(data + from, '>', size_t(n - from));
        return gt ? qsizetype(static_cast<const char *>(gt) - data) : n;
    };
    // The local name of the tag whose name starts at `at`, lower case, and where the name ends.
    const auto localName = [&](qsizetype at, qsizetype *end) {
        qsizetype e = at;
        while (e < n && e - at < 80 && !isspace(uchar(data[e])) && data[e] != '/' && data[e] != '>') ++e;
        *end = e;
        qsizetype colon = -1;
        for (qsizetype i = at; i < e; ++i)
            if (data[i] == ':') colon = i;
        const qsizetype from = colon < 0 ? at : colon + 1;
        return QByteArray(data + from, int(e - from)).toLower();
    };
    for (qsizetype at = 0; at < n && ok;) {
        const void *found = memchr(data + at, '<', size_t(n - at));
        if (!found) break;
        const qsizetype lt = static_cast<const char *>(found) - data;
        at = lt + 1;
        if (at >= n) {
            ++tags;   // (a "<" at the very end is counted as a part)
            break;
        }
        const char c = data[at];
        if (c == '/') {
            qsizetype e;
            if (styleFrom >= 0 && localName(at + 1, &e) == "style") {
                styleBytes += lt - styleFrom;
                styleFrom = -1;
            }
            continue;
        }
        if (c == '!') {
            qsizetype end = -1;
            if (n - at >= 3 && memcmp(data + at, "!--", 3) == 0) end = find(at + 3, "-->");
            else if (n - at >= 8 && memcmp(data + at, "![CDATA[", 8) == 0) end = find(at + 8, "]]>");
            else continue;
            if (end < 0) ok = false;
            else at = end + 3;
            continue;
        }
        if (c == '?') {
            const qsizetype end = find(at + 1, "?>");
            if (end < 0) ok = false;
            else at = end + 2;
            continue;
        }
        if (++tags > kMostParsedElements) break;
        qsizetype nameEnd;
        const QByteArray name = localName(at, &nameEnd);
        if (name == "lineargradient" || name == "radialgradient") {
            stops = 0;
            // (a gradient that takes another's stops by a link: the link is looked for in the tag, as far as it goes)
            const qsizetype close = tagEnd(nameEnd);
            if (QByteArrayView(data + nameEnd, close - nameEnd).contains("href") && ++linked > kMostLinkedGradients) break;
        } else if (name == "stop") {
            if (++stops > kMostGradientStops || ++stopsInFile > kMostStopsInAFile) break;
        } else if (name == "style") {
            const qsizetype close = tagEnd(nameEnd);
            if (close < n && data[close - 1] != '/') styleFrom = close + 1;
        }
    }
    if (styleFrom >= 0) styleBytes += n - styleFrom;
    if (steps) *steps = tags;
    return ok && tags <= kMostParsedElements && stops <= kMostGradientStops && stopsInFile <= kMostStopsInAFile && linked <= kMostLinkedGradients && styleBytes <= kMostStyleBytes;
}

namespace {
std::atomic<qint64> g_readsRefused{0};
}

qint64 readsRefusedForTest() { return g_readsRefused.load(); }

bool pictureReadable(const QByteArray &bytes)
{
    QBuffer buffer;
    buffer.setData(bytes);
    QImageReader reader(&buffer);
    const QByteArray format = reader.format();
    if ((format != "svg" && format != "svgz") || withinParseLimits(bytes)) return true;
    ++g_readsRefused;
    return false;
}

bool imageReaderMayRead(QImageReader &reader)
{
    const QByteArray format = reader.format();
    if (format != "svg" && format != "svgz") return true;
    const QBuffer *buffer = qobject_cast<QBuffer *>(reader.device());
    if (buffer && withinParseLimits(buffer->data())) return true;
    ++g_readsRefused;
    return false;
}

QSize imageSizeOf(QImageReader &reader) { return imageReaderMayRead(reader) ? reader.size() : QSize(); }

QSize imageSizeOf(const QByteArray &bytes)
{
    QBuffer buffer;
    buffer.setData(bytes);
    QImageReader reader(&buffer);
    return imageSizeOf(reader);
}

} // namespace jp::svg
