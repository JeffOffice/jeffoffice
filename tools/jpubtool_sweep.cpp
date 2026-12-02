// The sweep of JeffPub's file readers for crashes, hangs, and memory past a cap (docs/features/jeffpub.md, "every file reader is fuzzed and held to limits").
//   jpubtool sweep <reader|all> [count=2000] [seed=1] [seconds=10] [megabytes=6144] [repair]
// A reader is one of: png jpeg gif bmp svg metafile pdf icc block jpub tiff webp ico pub. Its seed files are made in code, small and valid; each case is the seed damaged deterministically (the
// same seed gives the same cases): bits flipped, a run set to 0 or 0xFF, the end cut off, a piece repeated, and four-byte length fields given extreme values (both byte orders).
// `count` is the most cases per reader. Each case runs in a child process with its address space held to `megabytes` and `seconds` of time, and the parent reports, by reader:
// cases, how many a reader refused or showed, crashes (a signal, or the memory cap reached), hangs, the largest peak memory of any case, and the slowest case by the CPU time of its child (the
// tool measures it, no test does) with how many took more than 2 CPU seconds. Exit 1 when there is a crash, a hang, or a slow case.
// A case that crashes is saved as crash-<reader>-<n>.bin, one that hangs as hang-<reader>-<n>.bin, and a slow one as slow-<reader>-<n>.bin, in the folder named by JP_SWEEP_KEEP, when it is set. Linux and macOS only.
// With `repair` as the last argument, a damaged PNG is made so that the decoder is reached: its header's fields given extreme values and its pixel data damaged inflated, then packed again
// with the zlib check and every chunk's checksum right (a PNG whose checksum is wrong is refused by the reader at the first chunk, and 94 of 100 damaged PNGs were); the other readers'
// formats have no checksum to repair (a package's are made by the packer).

#include "core/document.h"
#include "app/editor.h"
#include "core/items.h"
#include "io/jpubfile.h"
#include "io/importers.h"
#include "io/pubimport.h"
#include "io/zip.h"
#include "render/metafile.h"
#include "render/pdfpage.h"

#include <QBuffer>
#include <QColorSpace>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryFile>
#include <QTextStream>
#include <QtEndian>

#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <random>
#include <unordered_map>

#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace jp;

namespace {

constexpr qint64 kSlowMs = 2000;   // CPU time of one case's child past which it is a finding (a seed under 1 MB)

struct Rng {
    std::mt19937_64 gen;
    explicit Rng(quint64 seed) : gen(seed) {}
    qint64 below(qint64 n) { return n <= 0 ? 0 : qint64(gen() % quint64(n)); }
};

QImage seedPicture()
{
    QImage img(24, 16, QImage::Format_RGB32);
    img.fill(QColor(200, 30, 30));
    for (int x = 0; x < 12; ++x)
        for (int y = 0; y < 16; ++y) img.setPixel(x, y, qRgb(30, 30, 200));
    return img;
}

QByteArray pictureBytes(const char *format)
{
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    seedPicture().save(&buf, format);
    return out;
}

QByteArray jpegWithProfile(const QByteArray &profile)
{
    const QByteArray jpeg = pictureBytes("JPG");
    // The profile in APP2 segments of at most 65,519 bytes each (ICC_PROFILE, the segment's number and the count of them).
    const int chunk = 65519, count = std::max(1, int((profile.size() + chunk - 1) / chunk));
    QByteArray out = jpeg.left(2);
    for (int i = 0; i < count; ++i) {
        const QByteArray part = profile.mid(i * chunk, chunk);
        QByteArray seg("\xFF\xE2");
        const int length = 2 + 14 + int(part.size());
        seg.append(char(length >> 8)).append(char(length & 255));
        seg.append("ICC_PROFILE", 11).append('\0').append(char(i + 1)).append(char(count));
        out += seg + part;
    }
    return out + jpeg.mid(2);
}

QByteArray emfSeed()
{
    auto le = [](QByteArray &b, quint32 v) { for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 255)); };
    QByteArray b;
    le(b, 1); le(b, 88);                                   // EMR_HEADER, its size
    le(b, 0); le(b, 0); le(b, 99); le(b, 99);              // bounds
    le(b, 0); le(b, 0); le(b, 2000); le(b, 2000);          // frame, in 0.01 mm
    le(b, 0x464D4520); le(b, 0x10000); le(b, 108); le(b, 2); // signature, version, bytes, records
    le(b, 1); le(b, 0); le(b, 0);                          // handles, reserved, description
    le(b, 0); le(b, 0); le(b, 0);                          // palette
    le(b, 100); le(b, 100); le(b, 20); le(b, 20);          // device and millimeters
    b.resize(88);
    le(b, 14); le(b, 20); le(b, 0); le(b, 16); le(b, 20);  // EMR_EOF
    return b;
}

QByteArray pdfSeed()
{
    QByteArray pdf = "%PDF-1.4\n1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj\n2 0 obj << /Type /Pages /Kids [3 0 R] /Count 1 >> endobj\n"
                     "3 0 obj << /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Contents 4 0 R >> endobj\n"
                     "4 0 obj << /Length 22 >> stream\n0 0 1 rg 10 10 80 40 re f\nendstream endobj\n";
    QList<qsizetype> at;
    for (int n = 1; n <= 4; ++n) at << pdf.indexOf(QByteArray::number(n) + " 0 obj");
    const qsizetype xref = pdf.size();
    pdf += "xref\n0 5\n0000000000 65535 f \n";
    for (qsizetype a : at) pdf += QByteArray::number(a).rightJustified(10, '0') + " 00000 n \n";
    pdf += "trailer << /Size 5 /Root 1 0 R >>\nstartxref\n" + QByteArray::number(xref) + "\n%%EOF\n";
    return pdf;
}

QByteArray svgSeed()
{
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100\" height=\"60\" viewBox=\"0 0 100 60\"><defs><linearGradient id=\"g\"><stop offset=\"0\" stop-color=\"#f00\"/>"
           "<stop offset=\"1\" stop-color=\"#00f\"/></linearGradient></defs><rect width=\"100\" height=\"60\" fill=\"url(#g)\"/><circle cx=\"50\" cy=\"30\" r=\"20\" fill=\"#fff\"/>"
           "<text x=\"5\" y=\"55\" font-size=\"8\">Seed</text></svg>";
}

QByteArray blockSeed()
{
    auto shape = std::make_shared<ShapeItem>();
    shape->rect = QRectF(10, 10, 80, 40);
    auto group = std::make_shared<GroupItem>();
    group->children.push_back(shape);
    group->syncRect();
    QJsonObject images;
    QByteArray png = pictureBytes("PNG");
    images[QStringLiteral("img1")] = QJsonObject{{QStringLiteral("format"), QStringLiteral("png")}, {QStringLiteral("data"), QString::fromLatin1(png.toBase64())}};
    return QJsonDocument(QJsonObject{{QStringLiteral("items"), QJsonArray{shape->toJson(), group->toJson()}}, {QStringLiteral("images"), images}, {QStringLiteral("stories"), QJsonObject()}})
        .toJson(QJsonDocument::Compact);
}

QByteArray jpubSeed()
{
    auto doc = Document::blank(QSizeF(612, 792));
    const QString id = doc->addImage(pictureBytes("PNG"), QStringLiteral("png"));
    auto pic = std::make_shared<PictureItem>();
    pic->rect = QRectF(50, 50, 120, 80);
    pic->imageId = id;
    doc->pages[0]->items.push_back(pic);
    return publicationBytes(*doc, QImage());
}

// A publication in the .pub form, made by the program's own writer (a picture and a text frame; no file from outside is used).
QByteArray pubSeed()
{
    auto doc = Document::blank(QSizeF(612, 792));
    const QString id = doc->addImage(pictureBytes("PNG"), QStringLiteral("png"));
    auto pic = std::make_shared<PictureItem>();
    pic->rect = QRectF(50, 50, 120, 80);
    pic->imageId = id;
    doc->pages[0]->items.push_back(pic);
    auto text = std::make_shared<TextItem>();
    text->rect = QRectF(200, 50, 200, 80);
    doc->pages[0]->items.push_back(text);
    QTemporaryFile file;
    QString error;
    if (!file.open()) return QByteArray();
    file.close();
    if (!exportPublisher(*doc, file.fileName(), &error)) return QByteArray();
    QFile in(file.fileName());
    return in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
}

// What a reader runs on one case's bytes. Returns true when the reader showed something, false when it refused.
bool readCase(const QString &reader, const QByteArray &bytes)
{
    if (reader == QLatin1String("png") || reader == QLatin1String("jpeg") || reader == QLatin1String("gif") || reader == QLatin1String("bmp") || reader == QLatin1String("svg") ||
        reader == QLatin1String("metafile") || reader == QLatin1String("pdf") || reader == QLatin1String("icc") || reader == QLatin1String("tiff") || reader == QLatin1String("webp") ||
        reader == QLatin1String("ico")) {
        QString format = reader == QLatin1String("icc") ? QStringLiteral("jpg") : reader == QLatin1String("tiff") ? QStringLiteral("tif") : reader;
        if (format == QLatin1String("metafile")) format = QStringLiteral("emf");
        if (reader == QLatin1String("icc")) {
            // The profile on its own, and in a picture.
            const QColorSpace space = QColorSpace::fromIccProfile(bytes);
            (void)space.isValid();
            const QByteArray inPicture = jpegWithProfile(bytes);
            auto doc = Document::blank(QSizeF(612, 792));
            const QString id = doc->addImage(inPicture, QStringLiteral("jpg"));
            return !id.isEmpty() && !doc->image(id).isNull();
        }
        auto doc = Document::blank(QSizeF(612, 792));
        const QString id = doc->addImage(bytes, format);
        return !id.isEmpty() && !doc->image(id).isNull();
    }
    if (reader == QLatin1String("block")) {
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        return !ed.insertItemsJson(bytes, QStringLiteral("Insert Building Block")).isEmpty();
    }
    if (reader == QLatin1String("jpub")) {
        QString error;
        return publicationFromBytes(bytes, &error) != nullptr;
    }
    if (reader == QLatin1String("pub")) {
        // (the reader takes a path)
        QTemporaryFile file;
        if (!file.open() || file.write(bytes) != bytes.size()) return false;
        file.close();
        QString error;
        return importPublisherFile(file.fileName(), &error) != nullptr;
    }
    return false;
}

QByteArray seedFor(const QString &reader, int variant)
{
    if (reader == QLatin1String("png")) return pictureBytes("PNG");
    if (reader == QLatin1String("jpeg")) return pictureBytes("JPG");
    if (reader == QLatin1String("gif")) return QByteArray::fromHex("47494638396101000100800000000000ffffff2c00000000010001000002024401003b");   // 1 by 1 (Qt reads GIF, it does not write it)
    if (reader == QLatin1String("bmp")) return pictureBytes("BMP");
    if (reader == QLatin1String("svg")) return svgSeed();
    if (reader == QLatin1String("metafile")) return emfSeed();
    if (reader == QLatin1String("pdf")) return pdfSeed();
    if (reader == QLatin1String("icc")) return variant % 2 ? QColorSpace(QColorSpace::DisplayP3).iccProfile() : QColorSpace(QColorSpace::SRgb).iccProfile();
    if (reader == QLatin1String("block")) return blockSeed();
    if (reader == QLatin1String("jpub")) return jpubSeed();
    if (reader == QLatin1String("tiff")) return pictureBytes("TIFF");
    if (reader == QLatin1String("webp")) return pictureBytes("WEBP");
    if (reader == QLatin1String("ico")) return pictureBytes("ICO");
    if (reader == QLatin1String("pub")) return pubSeed();
    return QByteArray();
}

void damage(QByteArray &d, Rng &rng)
{
    if (d.isEmpty()) return;
    const int steps = 1 + int(rng.below(3));
    for (int step = 0; step < steps && !d.isEmpty(); ++step) {
        switch (rng.below(6)) {
        case 0: {   // bits flipped
            const int n = 1 + int(rng.below(8));
            for (int i = 0; i < n; ++i) d[qsizetype(rng.below(d.size()))] ^= char(1 << rng.below(8));
            break;
        }
        case 1: {   // a run set to 0 or 0xFF
            const qsizetype at = rng.below(d.size()), n = std::min<qsizetype>(1 + rng.below(32), d.size() - at);
            for (qsizetype i = 0; i < n; ++i) d[at + i] = rng.below(2) ? char(0xFF) : char(0);
            break;
        }
        case 2:     // the end cut off
            d.truncate(rng.below(d.size()));
            break;
        case 3: {   // a piece repeated
            const qsizetype at = rng.below(d.size()), n = std::min<qsizetype>(1 + rng.below(64), d.size() - at);
            d.insert(at, d.mid(at, n));
            break;
        }
        default: {  // a four-byte length field given an extreme value, in either byte order
            if (d.size() < 4) break;
            static const quint32 extremes[] = {0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x00FFFFFFu, 0x10000000u, 0x00010000u, 0x0000FFFFu, 0u, 1u};
            const quint32 v = extremes[rng.below(9)];
            const qsizetype at = rng.below(d.size() - 3);
            const bool big = rng.below(2);
            for (int i = 0; i < 4; ++i) d[at + i] = char((v >> (8 * (big ? 3 - i : i))) & 255);
            break;
        }
        }
    }
}

// The text of a block or the entries of a package damaged in their own way: a number given an extreme value.
void damageNumbers(QByteArray &d, Rng &rng)
{
    static const char *const extremes[] = {"4294967295", "2147483647", "-2147483648", "1e308", "-1", "99999999999", "0"};
    for (int tries = 0; tries < 8; ++tries) {
        const qsizetype at = rng.below(std::max<qsizetype>(1, d.size()));
        qsizetype start = at;
        while (start < d.size() && !(d[start] >= '0' && d[start] <= '9')) ++start;
        if (start >= d.size()) continue;
        qsizetype end = start;
        while (end < d.size() && ((d[end] >= '0' && d[end] <= '9') || d[end] == '.')) ++end;
        d.replace(start, end - start, extremes[rng.below(7)]);
        return;
    }
}

// The checksum of every PNG chunk that lies whole in the bytes made right again (the chunks are read as far as their lengths hold).
void repairPngChecksums(QByteArray &d)
{
    if (!d.startsWith(QByteArray("\x89PNG\r\n\x1a\n", 8))) return;
    qsizetype at = 8;
    while (at + 12 <= d.size()) {
        const quint32 length = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(d.constData()) + at);
        if (length > quint32(d.size()) || at + 12 + qsizetype(length) > d.size()) return;
        qToBigEndian<quint32>(crc32(d.mid(at + 4, 4 + qsizetype(length))), d.data() + at + 8 + qsizetype(length));
        at += 12 + qsizetype(length);
    }
}

// A PNG damaged where the decoder is, not where its checksums are: the header's fields given extreme values (sizes, depth, color type, interlace), the pixel data (inflated) damaged,
// then packed again as one chunk with the zlib check and every chunk's checksum right. For one in four the whole file is damaged as well, and its checksums made right.
QByteArray damagedPngWithChecksums(const QByteArray &seed, Rng &rng)
{
    struct Chunk { QByteArray type, data; };
    QVector<Chunk> chunks;
    qsizetype at = 8;
    while (at + 12 <= seed.size()) {
        const quint32 length = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(seed.constData()) + at);
        if (at + 12 + qsizetype(length) > seed.size()) break;
        chunks.push_back({seed.mid(at + 4, 4), seed.mid(at + 8, qsizetype(length))});
        at += 12 + qsizetype(length);
    }
    QByteArray pixels;
    QVector<Chunk> kept;
    for (const Chunk &c : chunks) {
        if (c.type == "IDAT") pixels += c.data;
        else kept.push_back(c);
    }
    QByteArray raw;
    {
        QByteArray prefixed(4, '\0');
        qToBigEndian<quint32>(1u << 20, prefixed.data());
        raw = qUncompress(prefixed + pixels);
    }
    for (Chunk &c : kept) {
        if (c.type != "IHDR" || c.data.size() != 13) continue;
        static const quint32 sizes[] = {0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x00FFFFFFu, 0x10000000u, 0x00010000u, 0x0000FFFFu, 0u, 1u, 16384u, 16385u, 20000u, 32768u, 100000u, 11585u, 11586u};
        for (int field = 0; field < 2; ++field)
            if (rng.below(3) == 0) qToBigEndian<quint32>(sizes[rng.below(16)], c.data.data() + 4 * field);
        if (rng.below(3) == 0) c.data[8] = char(std::array<int, 7>{0, 1, 2, 4, 8, 16, 33}[rng.below(7)]);
        if (rng.below(3) == 0) c.data[9] = char(std::array<int, 6>{0, 2, 3, 4, 6, 9}[rng.below(6)]);
        if (rng.below(4) == 0) c.data[12] = char(rng.below(3));
        if (rng.below(8) == 0) c.data[10] = char(rng.below(256));
    }
    if (rng.below(2)) damage(raw, rng);
    QByteArray packed = qCompress(raw, 6).mid(4);
    QByteArray out("\x89PNG\r\n\x1a\n", 8);
    auto put = [&](const QByteArray &type, const QByteArray &data) {
        QByteArray len(4, '\0');
        qToBigEndian<quint32>(quint32(data.size()), len.data());
        out += len + type + data + QByteArray(4, '\0');
    };
    for (const Chunk &c : kept) {
        if (c.type == "IEND") put("IDAT", packed);
        put(c.type, c.data);
    }
    if (rng.below(4) == 0) damage(out, rng);
    repairPngChecksums(out);
    return out;
}

QByteArray damagedCase(const QString &reader, const QByteArray &seed, Rng &rng, bool repair)
{
    QByteArray d = seed;
    if (reader == QLatin1String("block")) {
        if (rng.below(2)) damageNumbers(d, rng);
        if (rng.below(2)) damage(d, rng);
        return d;
    }
    if (reader == QLatin1String("jpub")) {
        // The package's parts damaged, then packed again; the whole package damaged as well for one in four.
        QMap<QString, QByteArray> entries;
        if (readZip(seed, entries)) {
            const QStringList keys = entries.keys();
            const QString key = keys.at(int(rng.below(keys.size())));
            if (key != QLatin1String("mimetype")) {
                if (key.endsWith(QLatin1String("json")) && rng.below(2)) damageNumbers(entries[key], rng);
                else damage(entries[key], rng);
            }
            ZipWriter z;
            z.add(QStringLiteral("mimetype"), entries.take(QStringLiteral("mimetype")));
            for (auto it = entries.cbegin(); it != entries.cend(); ++it) z.add(it.key(), it.value());
            d = z.finish();
        }
        if (rng.below(4) == 0) damage(d, rng);
        return d;
    }
    if (repair && reader == QLatin1String("png")) return damagedPngWithChecksums(seed, rng);
    damage(d, rng);
    return d;
}

// ---------- directed cases for `probe`: small files made to take a reader long (what a blind sweep of damaged copies rarely finds) ----------

QByteArray pngOf(quint32 width, quint32 height, int depth, int colorType, int interlace)
{
    const int channels = colorType == 2 ? 3 : colorType == 4 ? 2 : colorType == 6 ? 4 : 1;
    const qint64 row = (qint64(width) * channels * depth + 7) / 8 + 1;
    qint64 rawSize = row * height;
    if (interlace) rawSize += qint64(height) * 7 + 7 * 64;   // (an upper bound: the passes' own filter bytes)
    QByteArray prefixed(4, '\0');
    qToBigEndian<quint32>(quint32(std::min<qint64>(rawSize, 0x7FFFFFFF)), prefixed.data());
    const QByteArray packed = qCompress(QByteArray(prefixed + QByteArray(int(rawSize), '\0')), 1).mid(4);
    QByteArray out("\x89PNG\r\n\x1a\n", 8);
    auto put = [&](const char *type, const QByteArray &data) {
        QByteArray len(4, '\0');
        qToBigEndian<quint32>(quint32(data.size()), len.data());
        QByteArray body = QByteArray(type, 4) + data;
        QByteArray crc(4, '\0');
        qToBigEndian<quint32>(crc32(body), crc.data());
        out += len + body + crc;
    };
    QByteArray header(13, '\0');
    qToBigEndian<quint32>(width, header.data());
    qToBigEndian<quint32>(height, header.data() + 4);
    header[8] = char(depth);
    header[9] = char(colorType);
    header[12] = char(interlace);
    put("IHDR", header);
    put("IDAT", packed);
    put("IEND", QByteArray());
    return out;
}

// A GIF of `frames` frames, each width by height of one color (LZW coded, as a real encoder does).
QByteArray gifOf(int width, int height, int frames)
{
    QByteArray out("GIF89a", 6);
    auto le16 = [&](int v) { out.append(char(v & 255)).append(char(v >> 8)); };
    le16(width); le16(height);
    out.append(char(0x80)).append('\0').append('\0');
    out.append("\x00\x00\x00\xff\xff\xff", 6);
    for (int f = 0; f < frames; ++f) {
        if (frames > 1) out.append("\x21\xf9\x04\x00\x0a\x00\x00\x00", 8);
        out.append('\x2c'); le16(0); le16(0); le16(width); le16(height); out.append('\0');
        out.append('\x02');
        // LZW, minimum code size 2 (codes of 3 to 12 bits), of width * height zeros.
        QByteArray data;
        quint32 bits = 0;
        int nbits = 0;
        auto emit = [&](int code, int size) {
            bits |= quint32(code) << nbits;
            nbits += size;
            while (nbits >= 8) { data.append(char(bits & 255)); bits >>= 8; nbits -= 8; }
        };
        const int clear = 4, end = 5;
        int next = 6, size = 3, current = -1;
        std::unordered_map<int, int> table;   // (prefix code, the byte 0) -> code
        emit(clear, size);
        for (qint64 left = qint64(width) * height; left > 0; --left) {
            if (current < 0) { current = 0; continue; }
            const auto found = table.find(current);
            if (found != table.end()) { current = found->second; continue; }
            emit(current, size);
            table[current] = next++;
            if (next > (1 << size) && size < 12) ++size;
            if (next >= 4095) { emit(clear, size); table.clear(); next = 6; size = 3; }
            current = 0;
        }
        if (current >= 0) emit(current, size);
        emit(end, size);
        if (nbits > 0) data.append(char(bits & 255));
        for (qsizetype at = 0; at < data.size(); at += 255) {
            const int n = int(std::min<qsizetype>(255, data.size() - at));
            out.append(char(n)).append(data.mid(at, n));
        }
        out.append('\0');
    }
    out.append('\x3b');
    return out;
}

QByteArray svgWith(const QByteArray &body, const QByteArray &attrs = "width=\"100\" height=\"60\" viewBox=\"0 0 100 60\"")
{
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" " + attrs + ">" + body + "</svg>";
}

QByteArray repeated(const QByteArray &piece, int times)
{
    QByteArray out;
    out.reserve(qsizetype(piece.size()) * times);
    for (int i = 0; i < times; ++i) out += piece;
    return out;
}

QByteArray pdfWithContent(const QByteArray &content, const QByteArray &mediaBox = "[0 0 200 100]")
{
    QByteArray pdf = "%PDF-1.4\n1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj\n2 0 obj << /Type /Pages /Kids [3 0 R] /Count 1 >> endobj\n"
                     "3 0 obj << /Type /Page /Parent 2 0 R /MediaBox " + mediaBox + " /Resources << /ExtGState << /G << /ca 0.5 >> >> >> /Contents 4 0 R >> endobj\n"
                     "4 0 obj << /Length " + QByteArray::number(content.size()) + " >> stream\n" + content + "\nendstream endobj\n";
    QList<qsizetype> at;
    for (int n = 1; n <= 4; ++n) at << pdf.indexOf(QByteArray::number(n) + " 0 obj");
    const qsizetype xref = pdf.size();
    pdf += "xref\n0 5\n0000000000 65535 f \n";
    for (qsizetype a : at) pdf += QByteArray::number(a).rightJustified(10, '0') + " 00000 n \n";
    pdf += "trailer << /Size 5 /Root 1 0 R >>\nstartxref\n" + QByteArray::number(xref) + "\n%%EOF\n";
    return pdf;
}

QByteArray emfWithRecords(const QByteArray &record, int times)
{
    QByteArray seed = emfSeed();
    // (the header, then `times` records, then the end record: the header's counts are left as the seed has them, the reader walks the records)
    const QByteArray header = seed.left(88), end = seed.mid(88);
    return header + repeated(record, times) + end;
}

struct Probe {
    QString name, reader;
    std::function<QByteArray()> make;
};

// A file as UTF-16 (little endian, with a byte order mark unless `mark` is false), and as a gzip made of stored blocks (what a reader inflates, checked by its CRC).
QByteArray utf16Of(const QByteArray &text, bool mark)
{
    QByteArray out = mark ? QByteArray("\xff\xfe", 2) : QByteArray();
    out.reserve(text.size() * 2 + 2);
    for (char c : text) {
        out.append(c);
        out.append('\0');
    }
    return out;
}

QByteArray gzipOf(const QByteArray &text)
{
    QByteArray out("\x1f\x8b\x08\x00\x00\x00\x00\x00\x00\xff", 10);
    quint32 crc = 0xffffffffu;
    for (uchar c : text) {
        crc ^= c;
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    crc = ~crc;
    for (qsizetype at = 0; at < text.size() || at == 0; at += 65535) {
        const quint16 len = quint16(std::min<qsizetype>(65535, text.size() - at));
        out.append(at + len >= text.size() ? '\1' : '\0');
        out.append(char(len & 255)).append(char(len >> 8)).append(char(~len & 255)).append(char((~len >> 8) & 255));
        out.append(text.constData() + at, len);
        if (text.isEmpty()) break;
    }
    for (int i = 0; i < 4; ++i) out.append(char((crc >> (8 * i)) & 255));
    for (int i = 0; i < 4; ++i) out.append(char((quint32(text.size()) >> (8 * i)) & 255));
    return out;
}

// A gradient of `stops` stops that has an id and, past the first, takes the one before it by a link.
QByteArray chainedGradients(int gradients, int stopsIn)
{
    QByteArray out;
    for (int i = 0; i < gradients; ++i)
        out += "<linearGradient id=\"g" + QByteArray::number(i) + "\"" + (i ? " xlink:href=\"#g" + QByteArray::number(i - 1) + "\"" : QByteArray()) + ">" + repeated("<stop offset=\".5\" stop-color=\"#f00\"/>", stopsIn) + "</linearGradient>";
    return out;
}

QList<Probe> probes()
{
    QList<Probe> p;
    auto add = [&](const char *name, const char *reader, std::function<QByteArray()> make) { p.push_back({QString::fromLatin1(name), QString::fromLatin1(reader), std::move(make)}); };
    auto le = [](QByteArray &b, quint32 v) { for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 255)); };
    add("png gray 16000 x 16000", "png", [] { return pngOf(16000, 16000, 8, 0, 0); });
    add("png gray 16384 x 16384, 1 bit", "png", [] { return pngOf(16384, 16384, 1, 0, 0); });
    add("png rgb 10000 x 10000", "png", [] { return pngOf(10000, 10000, 8, 2, 0); });
    add("png gray 11585 x 11585, interlaced", "png", [] { return pngOf(11585, 11585, 8, 0, 1); });
    add("png rgb 8000 x 8000", "png", [] { return pngOf(8000, 8000, 8, 2, 0); });
    add("png rgba16 8000 x 8000", "png", [] { return pngOf(8000, 8000, 16, 6, 0); });
    add("png rgb 8000 x 8000, interlaced", "png", [] { return pngOf(8000, 8000, 8, 2, 1); });
    add("gif 16000 x 16000", "gif", [] { return gifOf(16000, 16000, 1); });
    add("gif 11585 x 11585", "gif", [] { return gifOf(11585, 11585, 1); });
    add("gif 2000 frames of 100 x 100", "gif", [] { return gifOf(100, 100, 2000); });
    add("gif 30000 frames of 1 x 1", "gif", [] { return gifOf(1, 1, 30000); });
    add("jpeg gray 16000 x 16000", "jpeg", [] { QImage img(16000, 16000, QImage::Format_Grayscale8); img.fill(7); QByteArray b; QBuffer buf(&b); buf.open(QIODevice::WriteOnly); img.save(&buf, "JPG", 1); return b; });
    add("jpeg rgb 10000 x 10000", "jpeg", [] { QImage img(10000, 10000, QImage::Format_RGB888); img.fill(QColor(9, 80, 200)); QByteArray b; QBuffer buf(&b); buf.open(QIODevice::WriteOnly); img.save(&buf, "JPG", 1); return b; });
    add("bmp 16000 x 16000, 8 bits", "bmp", [] { QImage img(16000, 16000, QImage::Format_Grayscale8); img.fill(3); QByteArray b; QBuffer buf(&b); buf.open(QIODevice::WriteOnly); img.save(&buf, "BMP"); return b; });
    add("svg 3,000 clipped rectangles", "svg", [] { return svgWith("<defs><clipPath id=\"c\"><rect width=\"100\" height=\"60\"/></clipPath></defs>" + repeated("<rect clip-path=\"url(#c)\" width=\"100\" height=\"60\" fill=\"#00f\" fill-opacity=\".5\"/>", 3000)); });
    add("svg 12,000 full rectangles with some see-through", "svg", [] { return svgWith(repeated("<rect width=\"100\" height=\"60\" fill=\"#00f\" fill-opacity=\".5\"/>", 12000)); });
    add("svg 90,000 full rectangles", "svg", [] { return svgWith(repeated("<rect width=\"100\" height=\"60\" fill=\"#00f\" fill-opacity=\".5\"/>", 90000)); });
    add("svg 3,000 full circles with a gradient", "svg", [] { return svgWith("<defs><radialGradient id=\"g\"><stop offset=\"0\" stop-color=\"#f00\"/><stop offset=\"1\" stop-color=\"#00f\"/></radialGradient></defs>" + repeated("<circle cx=\"50\" cy=\"30\" r=\"5000\" fill=\"url(#g)\" opacity=\".5\"/>", 3000)); });
    add("svg a dash of 0.00001", "svg", [] { return svgWith("<path d=\"M0 0 L100 60\" stroke=\"#000\" stroke-width=\"3\" stroke-dasharray=\"0.00001\"/>"); });
    add("svg 100 dashes of 0.0001", "svg", [] { return svgWith(repeated("<path d=\"M0 0 L100 60\" stroke=\"#000\" stroke-dasharray=\"0.0001\"/>", 100)); });
    add("svg a path of 150,000 pieces, stroked and filled", "svg", [] { return svgWith("<path d=\"M0 0 " + repeated("l1 1 l-1 0 ", 75000) + "\" stroke=\"#000\" fill=\"#f00\" stroke-width=\"0.5\"/>"); });
    add("svg a gradient of 90,000 stops", "svg", [] { return svgWith("<defs><linearGradient id=\"g\">" + repeated("<stop offset=\"0.5\" stop-color=\"#f00\"/>", 90000) + "</linearGradient></defs><rect width=\"100\" height=\"60\" fill=\"url(#g)\"/>"); });
    // Shapes made to walk round the scan that refuses the cases above (the review of Nov 30): another encoding, odd names, prefixes, links between gradients, a style sheet.
    add("svg a gradient of 90,000 stops, UTF-16 with a mark", "svg", [] { return utf16Of(svgWith("<defs><linearGradient id=\"g\">" + repeated("<stop offset=\"0.5\" stop-color=\"#f00\"/>", 90000) + "</linearGradient></defs><rect width=\"100\" height=\"60\" fill=\"url(#g)\"/>"), true); });
    add("svg a gradient of 90,000 stops, UTF-16 with no mark", "svg", [] { return utf16Of("<?xml version=\"1.0\" encoding=\"UTF-16LE\"?>" + svgWith("<defs><linearGradient id=\"g\">" + repeated("<stop offset=\"0.5\" stop-color=\"#f00\"/>", 90000) + "</linearGradient></defs>"), false); });
    add("svg a gradient of 90,000 stops, gzipped", "svg", [] { return gzipOf(svgWith("<defs><linearGradient id=\"g\">" + repeated("<stop offset=\"0.5\" stop-color=\"#f00\"/>", 90000) + "</linearGradient></defs>")); });
    add("svg 90,000 stops named with an underscore", "svg", [] { return svgWith("<defs><linearGradient id=\"g\">" + repeated("<_stop offset=\"0.5\" stop-color=\"#f00\"/>", 90000) + "</linearGradient></defs>"); });
    add("svg a gradient of 29,000 prefixed stops", "svg", [] { return "<s:svg xmlns:s=\"http://www.w3.org/2000/svg\" width=\"100\" height=\"60\"><s:defs><s:linearGradient id=\"g\">" + repeated("<s:stop offset=\".5\" stop-color=\"#f00\"/>", 29000) + "</s:linearGradient></s:defs></s:svg>"; });
    add("svg 5 gradients of 1,000 stops, linked in a chain", "svg", [] { return svgWith("<defs>" + chainedGradients(5, 1000) + "</defs><rect width=\"100\" height=\"60\" fill=\"url(#g4)\"/>"); });
    add("svg 400 linked gradients over 1,000 stops", "svg", [] { QByteArray out = chainedGradients(1, 1000); for (int i = 0; i < 400; ++i) out += "<linearGradient id=\"h" + QByteArray::number(i) + "\" xlink:href=\"#" + (i ? "h" + QByteArray::number(i - 1) : QByteArray("g0")) + "\"/>"; return svgWith("<defs>" + out + "</defs><rect width=\"100\" height=\"60\" fill=\"url(#h399)\"/>"); });
    add("svg 20 gradients of 50 stops, linked in a chain", "svg", [] { return svgWith("<defs>" + chainedGradients(20, 50) + "</defs><rect width=\"100\" height=\"60\" fill=\"url(#g19)\"/>"); });
    add("svg 25,000 gradients of 1 stop, linked in a chain", "svg", [] { return svgWith("<defs>" + chainedGradients(25000, 1) + "</defs><rect width=\"100\" height=\"60\" fill=\"url(#g24999)\"/>"); });
    add("svg a style sheet of 150,000 rules", "svg", [] { QByteArray css; for (int i = 0; i < 150000; ++i) css += ".c" + QByteArray::number(i) + "{fill:red}\n"; return svgWith("<style>" + css + "</style><rect class=\"c1\" width=\"100\" height=\"60\"/>"); });
    add("svg a style sheet just under the limit", "svg", [] { QByteArray css; for (int i = 0; css.size() < 125000; ++i) css += ".c" + QByteArray::number(i) + "{fill:red}\n"; return svgWith("<style>" + css + "</style><rect class=\"c1\" width=\"100\" height=\"60\"/>"); });
    add("svg 29,000 parts with a style of their own", "svg", [] { return svgWith(repeated("<rect width=\"1\" height=\"1\" style=\"fill:red;stroke:blue;stroke-width:2;opacity:.9\"/>", 29000)); });
    add("svg 14,500 parts with a style of their own", "svg", [] { return svgWith(repeated("<rect width=\"1\" height=\"1\" style=\"fill:red;stroke:blue;stroke-width:2;opacity:.9\"/>", 14500)); });
    add("svg 29,000 parts of 1 pixel", "svg", [] { return svgWith(repeated("<rect width=\"1\" height=\"1\" fill=\"#00f\"/>", 29000)); });
    add("svg 2,000 style sheets of 20 rules", "svg", [] { QByteArray css; for (int i = 0; i < 20; ++i) css += ".c" + QByteArray::number(i) + "{fill:red}\n"; return svgWith(repeated("<style>" + css + "</style>", 2000) + "<rect class=\"c1\" width=\"100\" height=\"60\"/>"); });
    add("svg 29,000 stops, in 29 gradients", "svg", [] { QByteArray out; for (int i = 0; i < 29; ++i) out += "<linearGradient id=\"g" + QByteArray::number(i) + "\">" + repeated("<stop offset=\".5\" stop-color=\"#f00\"/>", 999) + "</linearGradient>"; return svgWith("<defs>" + out + "</defs>"); });
    add("svg 90,000 parts hidden in a comment and a CDATA section", "svg", [] { return svgWith("<!--" + repeated("<rect width=\"100\" height=\"60\"/>", 90000) + "--><style><![CDATA[" + repeated("<rect/>", 90000) + "]]></style>"); });
    add("svg a gzip of two members, the second of 90,000 stops", "svg", [] { return gzipOf(svgWith("<rect width=\"100\" height=\"60\"/>")) + gzipOf(svgWith("<defs><linearGradient id=\"g\">" + repeated("<stop offset=\"0.5\" stop-color=\"#f00\"/>", 90000) + "</linearGradient></defs><rect width=\"100\" height=\"60\" fill=\"url(#g)\"/>")); });
    add("svg a doctype entity that opens a comment, then 90,000 stops", "svg", [] { return "<!DOCTYPE svg [<!ENTITY x \"<!--\">]>" + svgWith("<defs><linearGradient id=\"g\">" + repeated("<stop offset=\"0.5\"/>", 90000) + "</linearGradient></defs><rect width=\"100\" height=\"60\" fill=\"url(#g)\"/>"); });
    add("svg a style sheet of 150,000 rules after a slash and a bracket in a quoted value", "svg", [] { QByteArray css; for (int i = 0; i < 150000; ++i) css += ".c" + QByteArray::number(i) + "{fill:red}\n"; return svgWith("<style a=\"/>\">" + css + "</style><rect class=\"c1\" width=\"100\" height=\"60\"/>"); });
    add("svg a stop in an entity, used 60,000 times", "svg", [] { return "<!DOCTYPE svg [<!ENTITY s \"<stop offset='.5'/>\">]>" + svgWith("<defs><linearGradient id=\"g\">" + repeated("&s;", 60000) + "</linearGradient></defs><rect width=\"100\" height=\"60\" fill=\"url(#g)\"/>"); });
    add("svg a pattern of 0.001", "svg", [] { return svgWith("<defs><pattern id=\"p\" width=\"0.001\" height=\"0.001\" patternUnits=\"userSpaceOnUse\"><rect width=\"0.0005\" height=\"0.0005\"/></pattern></defs><rect width=\"100\" height=\"60\" fill=\"url(#p)\"/>"); });
    add("svg 300 blurs", "svg", [] { return svgWith("<defs><filter id=\"f\"><feGaussianBlur stdDeviation=\"500\"/></filter></defs>" + repeated("<rect width=\"100\" height=\"60\" filter=\"url(#f)\"/>", 300)); });
    for (const char *std : {"2", "20", "500"})
        add(qstrdup(qPrintable(QStringLiteral("svg 40 blurs of %1").arg(QLatin1String(std)))), "svg", [std] { return svgWith("<defs><filter id=\"f\"><feGaussianBlur stdDeviation=\"" + QByteArray(std) + "\"/></filter></defs>" + repeated("<rect width=\"100\" height=\"60\" filter=\"url(#f)\"/>", 40)); });
    add("svg a stroke of 1e9 with a round join", "svg", [] { return svgWith("<path d=\"M0 0 " + repeated("L100 60 L0 60 ", 20000) + "\" stroke=\"#000\" stroke-width=\"1000000\" stroke-linejoin=\"round\" fill=\"none\"/>"); });
    add("svg 5,000 lines of text", "svg", [] { return svgWith(repeated("<text x=\"0\" y=\"30\" font-size=\"2000\">Seed text that is long enough to take a moment to lay out</text>", 5000)); });
    add("svg 20,000 uses of a group of 4", "svg", [] { return svgWith("<defs><g id=\"a\"><rect width=\"100\" height=\"60\"/><rect width=\"100\" height=\"60\"/><rect width=\"100\" height=\"60\"/></g></defs>" + repeated("<use xlink:href=\"#a\" opacity=\".5\"/>", 20000)); });
    add("metafile 40,000 full rectangles", "metafile", [le] { QByteArray r; le(r, 43); le(r, 24); le(r, 0); le(r, 0); le(r, 99); le(r, 99); return emfWithRecords(r, 40000); });
    add("pdf 20,000 full page fills", "pdf", [] { return pdfWithContent(repeated("0 0 1 rg 0 0 200 100 re f\n", 20000)); });
    add("pdf 40,000 full page fills, see-through", "pdf", [] { return pdfWithContent("/G gs\n" + repeated("0 0 1 rg 0 0 200 100 re f\n", 40000)); });
    add("pdf 3,000 full page fills, see-through", "pdf", [] { return pdfWithContent("/G gs\n" + repeated("0 0 1 rg 0 0 200 100 re f\n", 3000)); });
    add("pdf a path of 100,000 pieces", "pdf", [] { return pdfWithContent("0 0 m\n" + repeated("1 1 l 0 1 l\n", 50000) + "S\n"); });
    add("pdf a dash of 0.00001", "pdf", [] { return pdfWithContent("[0.00001] 0 d 5 w 0 0 m 200 100 l S\n"); });
    add("pdf a page 14,400 points square", "pdf", [] { return pdfWithContent(repeated("0 0 1 rg 0 0 14400 14400 re f\n", 2000), "[0 0 14400 14400]"); });
    add("pdf 20,000 clipped fills", "pdf", [] { return pdfWithContent(repeated("q 0 0 200 100 re W n 0 0 1 rg 0 0 200 100 re f Q\n", 20000)); });
    return p;
}

} // namespace

int jpubSweep(const QStringList &args)
{
    QTextStream out(stdout);
#ifndef Q_OS_UNIX
    out << "the sweep runs on Linux and macOS only\n";
    return 2;
#else
    const QStringList all = {QStringLiteral("png"), QStringLiteral("jpeg"), QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("svg"), QStringLiteral("metafile"),
                             QStringLiteral("pdf"), QStringLiteral("icc"), QStringLiteral("block"), QStringLiteral("jpub"), QStringLiteral("tiff"), QStringLiteral("webp"), QStringLiteral("ico"), QStringLiteral("pub")};
    const QString which = args.value(2);
    const int count = args.size() > 3 ? std::max(1, args[3].toInt()) : 2000;
    const quint64 seed = args.size() > 4 ? args[4].toULongLong() : 1;
    const int seconds = args.size() > 5 ? std::max(1, args[5].toInt()) : 10;
    const qint64 megabytes = args.size() > 6 ? std::max(256, args[6].toInt()) : 6144;
    const bool repair = args.value(7) == QLatin1String("repair");
    bool bad = false;
    if (which == QLatin1String("probe")) {
        // The directed cases, each in its own child as the sweep's are, with the CPU time and peak memory of each.
        const QString only = args.value(3);
        const int limit = args.size() > 4 ? std::max(1, args[4].toInt()) : 120;
        for (const Probe &probe : probes()) {
            if (!only.isEmpty() && only != QLatin1String("all") && probe.reader != only) continue;
            const QByteArray bytes = probe.make();
            out.flush();
            const pid_t child = fork();
            if (child == 0) {
                if (!freopen("/dev/null", "w", stderr)) _exit(4);
                struct rlimit cap{rlim_t(6144) << 20, rlim_t(6144) << 20};
                setrlimit(RLIMIT_AS, &cap);
                alarm(unsigned(limit));
                _exit(readCase(probe.reader, bytes) ? 0 : 3);
            }
            int status = 0;
            struct rusage usage{};
            if (child < 0 || wait4(child, &status, 0, &usage) != child) return 2;
            const qint64 cpuMs = qint64(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
            const QString how = WIFEXITED(status) ? (WEXITSTATUS(status) == 0 ? QStringLiteral("shown") : WEXITSTATUS(status) == 3 ? QStringLiteral("refused") : QStringLiteral("exit %1").arg(WEXITSTATUS(status)))
                                                  : (WTERMSIG(status) == SIGALRM ? QStringLiteral("HUNG") : QStringLiteral("signal %1").arg(WTERMSIG(status)));
            out << probe.name << " (" << bytes.size() / 1024 << " KB): " << how << ", " << QString::number(cpuMs / 1000.0, 'f', 2) << " CPU s, peak " << (usage.ru_maxrss >> 10) << " MB\n";
            bad = bad || cpuMs > kSlowMs || how == QLatin1String("HUNG") || how.startsWith(QLatin1String("signal"));
        }
        return bad ? 1 : 0;
    }
    const QStringList readers = which == QLatin1String("all") ? all : QStringList{which};
    const QString keep = qEnvironmentVariable("JP_SWEEP_KEEP");
    for (const QString &reader : readers) {
        if (!all.contains(reader)) {
            out << "unknown reader " << reader << "\n";
            return 2;
        }
        Rng rng(seed);
        int shown = 0, refused = 0, crashed = 0, hung = 0, slow = 0, slowestCase = 0;
        qint64 peakKb = 0, slowestMs = 0;
        for (int n = 0; n < count; ++n) {
            const QByteArray seedBytes = seedFor(reader, n);
            const QByteArray bytes = n == 0 ? seedBytes : damagedCase(reader, seedBytes, rng, repair);
            out.flush();
            const pid_t child = fork();
            if (child == 0) {
                if (qEnvironmentVariableIsEmpty("JP_SWEEP_VERBOSE") && !freopen("/dev/null", "w", stderr)) _exit(4);   // (the libraries' own complaints about damaged files)
                struct rlimit cap{rlim_t(megabytes) << 20, rlim_t(megabytes) << 20};
                setrlimit(RLIMIT_AS, &cap);
                alarm(unsigned(seconds));
                _exit(readCase(reader, bytes) ? 0 : 3);
            }
            int status = 0;
            struct rusage usage{};
            if (child < 0 || wait4(child, &status, 0, &usage) != child) {
                out << reader << ": could not run a case\n";
                return 2;
            }
            peakKb = std::max<qint64>(peakKb, usage.ru_maxrss);   // (kilobytes on Linux)
            const qint64 cpuMs = qint64(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
            if (cpuMs > slowestMs) { slowestMs = cpuMs; slowestCase = n; }
            if (cpuMs > kSlowMs) {
                ++slow;
                if (!keep.isEmpty()) {
                    QFile f(keep + QStringLiteral("/slow-%1-%2.bin").arg(reader).arg(n));
                    if (f.open(QIODevice::WriteOnly)) f.write(bytes);
                }
            }
            if (WIFEXITED(status) && WEXITSTATUS(status) == 0) ++shown;
            else if (WIFEXITED(status) && WEXITSTATUS(status) == 3) ++refused;
            else {
                const bool hang = WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM;
                (hang ? hung : crashed)++;
                if (!keep.isEmpty()) {
                    QFile f(keep + QStringLiteral("/%1-%2-%3.bin").arg(hang ? QStringLiteral("hang") : QStringLiteral("crash"), reader).arg(n));
                    if (f.open(QIODevice::WriteOnly)) f.write(bytes);
                }
            }
        }
        out << reader << ": " << count << " cases, " << shown << " shown, " << refused << " refused, " << crashed << " crashed, " << hung << " hung, " << slow << " slow, peak " << (peakKb >> 10) << " MB, slowest " << QString::number(slowestMs / 1000.0, 'f', 2) << " CPU s (case " << slowestCase << ")\n";
        bad = bad || crashed || hung || slow;
    }
    return bad ? 1 : 0;
#endif
}
