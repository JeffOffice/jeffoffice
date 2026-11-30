#include "render/svgscan.h"

#include <QBuffer>
#include <QImageReader>
#include <QStringConverter>
#include <atomic>
#include <cctype>
#include <cstring>
#include <map>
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
        const bool left = z.avail_in > 0;
        inflateEnd(&z);
        if (rc != Z_STREAM_END || left) return false;   // (bytes after the first member are read too, by the renderer: a second member is refused)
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
    // (an encoding named in the XML declaration, which is read where it ends; one that is not closed in the first 4,096 bytes, or whose encoding is not a quoted name, is refused)
    qsizetype first = 0;
    while (first < out->size() && first < 4096 && (isspace(uchar((*out)[first])) || (*out)[first] == 0)) ++first;
    if (QByteArrayView(out->constData() + first, out->size() - first).left(5).compare("<?xml", Qt::CaseInsensitive) == 0) {
        const qsizetype end = QByteArrayView(out->constData(), std::min<qsizetype>(out->size(), 4096)).indexOf("?>", first);
        if (end < 0) return false;
        const QByteArray decl = out->mid(first, end - first).toLower();
        for (qsizetype e = decl.indexOf("encoding"); e >= 0; e = decl.indexOf("encoding", e + 1)) {
            qsizetype from = e + 8;
            const auto blank = [&](qsizetype i) { return i < decl.size() && (decl[i] == ' ' || decl[i] == '\t' || decl[i] == '\r' || decl[i] == '\n'); };
            while (blank(from)) ++from;
            if (from >= decl.size() || decl[from] != '=') return false;
            ++from;
            while (blank(from)) ++from;
            if (from >= decl.size() || (decl[from] != '"' && decl[from] != '\'')) return false;
            const qsizetype to = decl.indexOf(decl[from], from + 1);
            if (to < 0) return false;
            static const QList<QByteArray> fine = {"utf-8", "utf8", "us-ascii", "ascii", "iso-8859-1", "latin1", "latin-1", "iso_8859-1"};
            if (!fine.contains(decl.mid(from + 1, to - from - 1))) return false;
        }
    }
    return true;
}

} // namespace

// One pass over the bytes, no look-back, nothing parsed as XML. It is made to be at least as strict as the reader, never to agree with it: a "<" that is not followed by "/", "!", or "?"
// is a part whatever comes next, and a name is its local name (after a prefix and a colon) compared without case. The end of a tag is its ">" outside quotes (single or double, as the
// reader reads an attribute value; a quote that is not closed is refused), and a "<" inside the tag, quoted or not, is counted as a part. Comments, CDATA sections, and processing
// instructions are skipped, as the reader skips them; one that is not closed ends the scan as refused. A DOCTYPE is read as its own state: its quoted literals hide nothing (no comment,
// CDATA section, or instruction opens in one), every "<" in a literal (or a character reference that makes one: the reader expands it when the entity is declared) counts as a part and
// every name "stop" in it as a stop, and one that is not closed, or a subset with more than kMostEntityDeclarations entities, is refused. An entity whose text holds markup is counted at
// each reference in the text of the drawing, as the parts and stops it holds (one of a stop, referenced 60,000 times, took 9 seconds); any other entity is not expanded.
bool withinParseLimits(const QByteArray &svg, qint64 *steps)
{
    qint64 tags = 0;
    if (steps) *steps = 0;
    QByteArray text;
    if (!textToScan(svg, &text)) return false;
    qint64 stops = 0, stopsInFile = 0;
    int linked = 0, entities = 0, styleDepth = 0;
    std::map<QByteArray, std::pair<qint64, qint64>> markup;   // (entities with markup in them: name -> parts, stops)
    qint64 styleBytes = 0;
    qsizetype styleFrom = -1;
    bool ok = true;
    const char *const data = text.constData();
    const qsizetype n = text.size();
    const auto find = [&](qsizetype from, const char *what) -> qsizetype {
        const qsizetype at = QByteArrayView(data + from, n - from).indexOf(QByteArrayView(what));
        return at < 0 ? -1 : from + at;
    };
    // Where the tag that has gone as far as `from` ends: its ">" outside quotes, or -1 for no end or a quote that is not closed. A "<" on the way is a part.
    const auto tagEnd = [&](qsizetype from) -> qsizetype {
        char quote = 0;
        for (qsizetype i = from; i < n; ++i) {
            const char c = data[i];
            if (c == '<') ++tags;
            if (quote) {
                if (c == quote) quote = 0;
            } else if (c == '"' || c == '\'') {
                quote = c;
            } else if (c == '>') {
                return i;
            }
        }
        return -1;
    };
    // Whether the instruction that starts at `at` (after "<?") is one that names a style sheet to read from a file: the reader reads it.
    const auto isStylesheet = [&](qsizetype at) { return n - at >= 14 && QByteArrayView(data + at, 14).compare("xml-stylesheet", Qt::CaseInsensitive) == 0; };
    // Whether every "href" in the tag from `from` to `to` names data carried in the drawing itself ("data:"): the reader takes any other as a file to read.
    const auto hrefsAreData = [&](qsizetype from, qsizetype to) {
        const QByteArrayView tag(data + from, to - from);
        for (qsizetype h = tag.indexOf("href"); h >= 0; h = tag.indexOf("href", h + 4)) {
            qsizetype k = h + 4;
            while (k < tag.size() && isspace(uchar(tag[k]))) ++k;
            if (k >= tag.size() || tag[k] != '=') continue;
            ++k;
            while (k < tag.size() && isspace(uchar(tag[k]))) ++k;
            if (k >= tag.size() || (tag[k] != '"' && tag[k] != '\'') || tag.size() - k - 1 < 5 || tag.sliced(k + 1, 5).compare("data:", Qt::CaseInsensitive) != 0) return false;
        }
        return true;
    };
    // The local name of the tag whose name starts at `at`, lower case (empty when it is longer than any name that is looked for), and where the name ends.
    const auto localName = [&](qsizetype at, qsizetype *end) {
        qsizetype e = at, colon = -1;
        while (e < n && !isspace(uchar(data[e])) && data[e] != '/' && data[e] != '>') {
            if (data[e] == ':') colon = e;
            ++e;
        }
        *end = e;
        const qsizetype from = colon < 0 ? at : colon + 1;
        return e - from > 16 ? QByteArray() : QByteArray(data + from, int(e - from)).toLower();
    };
    // What the text of a DOCTYPE literal [from, to) can become where it is used: every "<" (or "&#60;" and its forms) a part, every name "stop" a stop, a "style" a style sheet that runs on,
    // and a reference to an entity with markup in it the parts and stops of that. Returns the parts and stops it holds.
    const auto literal = [&](qsizetype from, qsizetype to) {
        constexpr qint64 most = qint64(1) << 40;
        std::pair<qint64, qint64> held{0, 0};
        const auto add = [&](qint64 parts, qint64 stopsHeld) {
            held.first = std::min(most, held.first + parts);
            held.second = std::min(most, held.second + stopsHeld);
            tags = std::min(most, tags + parts);
            stops = std::min(most, stops + stopsHeld);
            stopsInFile = std::min(most, stopsInFile + stopsHeld);
        };
        for (qsizetype i = from; i < to; ++i) {
            qsizetype name = i + 1;
            if (data[i] == '&' && i + 1 < to && data[i + 1] != '#') {
                const void *semi = memchr(data + i + 1, ';', size_t(std::min<qsizetype>(to - i - 1, 80)));
                if (semi) {
                    const auto known = markup.find(QByteArray(data + i + 1, int(static_cast<const char *>(semi) - data - i - 1)));
                    if (known != markup.end()) add(known->second.first, known->second.second);
                }
                continue;
            }
            if (data[i] == '&' && i + 1 < to && data[i + 1] == '#') {
                qsizetype k = i + 2;
                const bool hex = k < to && (data[k] == 'x' || data[k] == 'X');
                if (hex) ++k;
                qint64 value = 0;
                bool done = false;
                for (; k < to && k - i < 16; ++k) {
                    const int d = isdigit(uchar(data[k])) ? data[k] - '0' : hex && isxdigit(uchar(data[k])) ? (tolower(uchar(data[k])) - 'a' + 10) : -1;
                    if (d < 0) { done = data[k] == ';'; break; }
                    value = value * (hex ? 16 : 10) + d;
                }
                if (done && value != 60) continue;   // (anything that is not clearly another character is counted as a "<")
                name = done ? k + 1 : i + 1;
            } else if (data[i] != '<') {
                continue;
            }
            add(1, 0);
            if (name < to && data[name] != '/' && data[name] != '!' && data[name] != '?') {
                qsizetype e;
                const QByteArray local = localName(name, &e);
                if (local == "stop") {
                    add(0, 1);
                } else if (local == "style" && styleDepth == 0) {
                    styleDepth = 1;
                    styleFrom = to;
                }
            }
        }
        return held;
    };
    // A DOCTYPE that starts at `from` (just after "<!DOCTYPE"): where it ends, or -1 for one that is not closed.
    const auto doctypeEnd = [&](qsizetype from) -> qsizetype {
        bool subset = false;
        QByteArray pending;   // (the name of the entity whose text is next)
        for (qsizetype i = from; i < n; ++i) {
            const char c = data[i];
            if (c == '"' || c == '\'') {
                const void *close = memchr(data + i + 1, c, size_t(n - i - 1));
                if (!close) return -1;
                const qsizetype to = static_cast<const char *>(close) - data;
                const auto held = literal(i + 1, to);
                if (!pending.isEmpty() && (held.first || held.second) && int(markup.size()) <= kMostEntityDeclarations) markup[pending] = held;
                pending.clear();
                i = to;
            } else if (!subset) {
                if (c == '[') subset = true;
                else if (c == '>') return i;
            } else if (c == ']') {
                subset = false;
            } else if (c == '<') {
                if (n - i >= 4 && memcmp(data + i, "<!--", 4) == 0) {
                    const qsizetype end = find(i + 4, "-->");
                    if (end < 0) return -1;
                    i = end + 2;
                } else if (n - i >= 2 && memcmp(data + i, "<?", 2) == 0) {
                    if (isStylesheet(i + 2)) return -1;
                    const qsizetype end = find(i + 2, "?>");
                    if (end < 0) return -1;
                    i = end + 1;
                } else if (n - i >= 8 && memcmp(data + i, "<!ENTITY", 8) == 0) {
                    ++entities;
                    qsizetype k = i + 8;
                    while (k < n && isspace(uchar(data[k]))) ++k;
                    qsizetype e = k;
                    while (e < n && !isspace(uchar(data[e])) && data[e] != '>' && data[e] != '"' && data[e] != '\'') ++e;
                    pending = data[k] == '%' ? QByteArray() : QByteArray(data + k, int(e - k));
                }
            } else if (c == '>') {
                pending.clear();
            }
            if (tags > kMostParsedElements || entities > kMostEntityDeclarations || stops > kMostGradientStops || stopsInFile > kMostStopsInAFile) return n;
        }
        return -1;
    };
    for (qsizetype at = 0; at < n && ok;) {
        const void *found = memchr(data + at, '<', size_t(n - at));
        const qsizetype lt = found ? static_cast<const char *>(found) - data : n;
        // (the text before the tag: a reference to an entity with markup in it is that markup)
        for (qsizetype amp = markup.empty() ? n : at; amp < lt; ++amp) {
            const void *and_ = memchr(data + amp, '&', size_t(lt - amp));
            if (!and_) break;
            amp = static_cast<const char *>(and_) - data;
            const void *semi = memchr(data + amp + 1, ';', size_t(std::min<qsizetype>(lt - amp - 1, 80)));
            if (!semi) continue;
            const auto known = markup.find(QByteArray(data + amp + 1, int(static_cast<const char *>(semi) - data - amp - 1)));
            if (known == markup.end()) continue;
            tags = std::min<qint64>(qint64(1) << 40, tags + known->second.first);
            stops = std::min<qint64>(qint64(1) << 40, stops + known->second.second);
            stopsInFile = std::min<qint64>(qint64(1) << 40, stopsInFile + known->second.second);
        }
        if (!found || tags > kMostParsedElements || stops > kMostGradientStops || stopsInFile > kMostStopsInAFile) break;
        at = lt + 1;
        if (at >= n) {
            ++tags;   // (a "<" at the very end is counted as a part)
            break;
        }
        const char c = data[at];
        if (c == '/') {
            qsizetype e;
            if (styleDepth > 0 && localName(at + 1, &e) == "style" && --styleDepth == 0) {
                styleBytes += lt - styleFrom;
                styleFrom = -1;
            }
            continue;
        }
        if (c == '!') {
            qsizetype end = -1;
            if (n - at >= 3 && memcmp(data + at, "!--", 3) == 0) end = find(at + 3, "-->");
            else if (n - at >= 8 && memcmp(data + at, "![CDATA[", 8) == 0) end = find(at + 8, "]]>");
            else if (n - at >= 8 && QByteArrayView(data + at, 8).compare("!DOCTYPE", Qt::CaseInsensitive) == 0) {
                end = doctypeEnd(at + 8);
                if (end < 0) ok = false;
                else at = end + 1;
                if (tags > kMostParsedElements || entities > kMostEntityDeclarations || stops > kMostGradientStops || stopsInFile > kMostStopsInAFile) break;
                continue;
            } else continue;
            if (end < 0) ok = false;
            else at = end + 3;
            continue;
        }
        if (c == '?') {
            if (isStylesheet(at + 1)) {
                ok = false;
                break;
            }
            const qsizetype end = find(at + 1, "?>");
            if (end < 0) ok = false;
            else at = end + 2;
            continue;
        }
        if (++tags > kMostParsedElements) break;
        qsizetype nameEnd;
        const QByteArray name = localName(at, &nameEnd);
        const qsizetype close = tagEnd(at);
        if (close < 0) {
            ok = false;
            break;
        }
        if (name == "lineargradient" || name == "radialgradient") {
            stops = 0;
            // (a gradient that takes another's stops by a link: the link is looked for in the tag, as far as it goes)
            if (QByteArrayView(data + nameEnd, close - nameEnd).contains("href") && ++linked > kMostLinkedGradients) break;
        } else if ((name == "image" || name == "feimage") && !hrefsAreData(nameEnd, close)) {
            ok = false;
            break;
        } else if (name == "stop") {
            if (++stops > kMostGradientStops || ++stopsInFile > kMostStopsInAFile) break;
        } else if (name == "style" && data[close - 1] != '/') {
            if (styleDepth++ == 0) styleFrom = close + 1;
        }
        at = close + 1;
        if (tags > kMostParsedElements) break;
    }
    if (styleDepth > 0) styleBytes += n - styleFrom;
    if (steps) *steps = tags;
    return ok && tags <= kMostParsedElements && stops <= kMostGradientStops && stopsInFile <= kMostStopsInAFile && linked <= kMostLinkedGradients && entities <= kMostEntityDeclarations &&
           styleBytes <= kMostStyleBytes;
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
