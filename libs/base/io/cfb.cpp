#include "io/cfb.h"

#include <QFile>
#include <QHash>
#include <QStringList>
#include <QtEndian>
#include <algorithm>
#include <limits>
#include <functional>

namespace jp::cfb {

namespace {

constexpr quint32 FREESECT = 0xFFFFFFFF, ENDOFCHAIN = 0xFFFFFFFE, FATSECT = 0xFFFFFFFD, DIFSECT = 0xFFFFFFFC, NOSTREAM = 0xFFFFFFFF;
const QByteArray kSignature = QByteArray::fromHex("D0CF11E0A1B11AE1");

quint16 u16(const QByteArray &b, qsizetype o) { return o + 2 <= b.size() ? qFromLittleEndian<quint16>(b.constData() + o) : 0; }
quint32 u32(const QByteArray &b, qsizetype o) { return o + 4 <= b.size() ? qFromLittleEndian<quint32>(b.constData() + o) : 0; }
quint64 u64(const QByteArray &b, qsizetype o) { return o + 8 <= b.size() ? qFromLittleEndian<quint64>(b.constData() + o) : 0; }

void put16(QByteArray &b, qsizetype o, quint16 v) { qToLittleEndian(v, b.data() + o); }
void put32(QByteArray &b, qsizetype o, quint32 v) { qToLittleEndian(v, b.data() + o); }
void put64(QByteArray &b, qsizetype o, quint64 v) { qToLittleEndian(v, b.data() + o); }

// Directory order inside a storage: shorter names first, then by upper case.
bool nameLess(const QString &a, const QString &b)
{
    if (a.size() != b.size()) return a.size() < b.size();
    return a.toUpper() < b.toUpper();
}

} // namespace

// ---------------- File ----------------
int File::find(const QString &path) const
{
    if (entries.isEmpty()) return -1;
    int cur = 0;
    for (const QString &part : path.split('/', Qt::SkipEmptyParts)) {
        int next = -1;
        for (int c : entries[cur].children)
            if (entries[c].name.compare(part, Qt::CaseInsensitive) == 0) { next = c; break; }
        if (next < 0) return -1;
        cur = next;
    }
    return cur;
}

QByteArray File::stream(const QString &path) const
{
    const int i = find(path);
    return i >= 0 && entries[i].type == Entry::Stream ? entries[i].data : QByteArray();
}

bool File::setStream(const QString &path, const QByteArray &data)
{
    const int i = find(path);
    if (i < 0 || entries[i].type != Entry::Stream) return false;
    entries[i].data = data;
    return true;
}

QStringList File::streamPaths() const
{
    QStringList out;
    std::function<void(int, const QString &)> walk = [&](int i, const QString &prefix) {
        for (int c : entries[i].children) {
            const QString p = prefix.isEmpty() ? entries[c].name : prefix + '/' + entries[c].name;
            if (entries[c].type == Entry::Stream) out << p;
            else walk(c, p);
        }
    };
    if (!entries.isEmpty()) walk(0, QString());
    return out;
}

// ---------------- read ----------------
namespace {

thread_local qint64 g_chainWork = 0;   // see chainWorkForTest

// The allocation tables and directory of a compound file, read through a
// function that returns one sector: from bytes in memory, or from a file
// (so one stream can be read without the rest).
struct Reader {
    struct Raw { int type; QString name; quint32 left, right, child; QByteArray clsid; quint32 state; quint64 c, m; quint32 start; quint64 size; };
    std::function<QByteArray(quint32)> sector;
    qsizetype ss = 512, mss = 64;
    quint32 cutoff = 4096;
    QVector<quint32> fat, miniFat;
    QVector<Raw> raw;
    QVector<quint32> rootChain;   // the regular sectors holding the mini stream
    quint64 miniStreamSize = 0;
    quint32 sectors = 0;           // in the file, after the header
    // What all the streams read may add up to. In a sound file each sector
    // belongs to one stream, so the streams together are no bigger than the
    // file; a damaged one can point many streams at the same long chain.
    mutable qint64 budget = 0;

    // The sectors from `start`, each at most once: a chain that runs back
    // into itself (a damaged file) ends where it would repeat.
    // (`most` caps the sectors followed: a stream is read only while the budget lasts, so a chain is not followed past what the budget can still take; and the sectors seen are
    // marked in a table kept for all the walks, with a stamp for each, so that a walk costs its own length and not the size of the table.)
    QVector<quint32> chain(quint32 start, const QVector<quint32> &table, quint32 limit, qint64 most = std::numeric_limits<qint64>::max()) const
    {
        QVector<quint32> c;
        const quint32 n = std::min<quint32>(limit, quint32(table.size()));
        if (quint32(marks.size()) < n) marks.resize(n, 0);
        const quint32 stamp = ++stampNow;
        for (quint32 cur = start; cur < n && marks[cur] != stamp && qint64(c.size()) < most; cur = table[cur]) {
            marks[cur] = stamp;
            c << cur;
            ++g_chainWork;
        }
        return c;
    }
    mutable QVector<quint32> marks;
    mutable quint32 stampNow = 0;
    QVector<quint32> chain(quint32 start) const { return chain(start, fat, sectors); }
    QByteArray readChain(quint32 start) const
    {
        QByteArray r;
        for (quint32 n : chain(start)) r += sector(n);
        return r;
    }
    // Takes `bytes` from the budget; false once it's spent.
    bool spend(qint64 bytes) const
    {
        if (bytes > budget) return false;
        budget -= bytes;
        return true;
    }

    bool open(const QByteArray &header, qsizetype sectorCount, QString *error)
    {
        auto fail = [&](const char *m) { if (error) *error = QString::fromLatin1(m); return false; };
        if (header.size() < 512 || !header.startsWith(kSignature)) return fail("not a compound file");
        const int shift = u16(header, 30);
        if (shift != 9 && shift != 12) return fail("unsupported sector size");
        ss = qsizetype(1) << shift;
        const int miniShift = u16(header, 32);
        if (miniShift < 1 || miniShift > shift) return fail("unsupported mini sector size");
        mss = qsizetype(1) << miniShift;
        const quint32 numFat = u32(header, 44), firstDir = u32(header, 48);
        cutoff = u32(header, 56);
        const quint32 firstMiniFat = u32(header, 60), firstDifat = u32(header, 68), numDifat = u32(header, 72);

        sectors = quint32(std::clamp<qsizetype>(sectorCount, 0, FREESECT - 1));
        // DIFAT: 109 entries in the header, the rest in a chain of DIFAT
        // sectors, each read once (a chain that points back is damaged).
        QVector<quint32> difat;
        for (int i = 0; i < 109; ++i) difat << u32(header, 76 + i * 4);
        QVector<bool> used(sectors, false);
        quint32 d = firstDifat;
        for (quint32 k = 0; k < numDifat && d < sectors && !used[d]; ++k) {
            used[d] = true;
            const QByteArray s = sector(d);
            for (qsizetype i = 0; i < ss / 4 - 1; ++i) difat << u32(s, i * 4);
            d = u32(s, ss - 4);
        }
        // The FAT's sectors, each once: listing one again would only repeat
        // its entries.
        used.fill(false);
        for (quint32 i = 0, n = 0; i < quint32(difat.size()) && n < numFat; ++i) {
            if (difat[i] >= sectors || used[difat[i]]) continue;
            used[difat[i]] = true;
            const QByteArray s = sector(difat[i]);
            for (qsizetype k = 0; k < ss / 4; ++k) fat << u32(s, k * 4);
            ++n;
        }
        const QByteArray dir = readChain(firstDir);
        if (dir.size() < 128) return fail("no directory");
        if (firstMiniFat != ENDOFCHAIN) {
            const QByteArray mf = readChain(firstMiniFat);
            for (qsizetype k = 0; k + 4 <= mf.size(); k += 4) miniFat << u32(mf, k);
        }
        rootChain = chain(u32(dir, 116));
        miniStreamSize = u64(dir, 120);
        for (qsizetype o = 0; o + 128 <= dir.size(); o += 128) {
            Raw r;
            const int nameLen = std::clamp(int(u16(dir, o + 64)), 0, 64);
            r.name = QString::fromUtf16(reinterpret_cast<const char16_t *>(dir.constData() + o), std::max(0, nameLen / 2 - 1));
            r.type = quint8(dir[o + 66]);
            r.left = u32(dir, o + 68);
            r.right = u32(dir, o + 72);
            r.child = u32(dir, o + 76);
            r.clsid = dir.mid(o + 80, 16);
            r.state = u32(dir, o + 96);
            r.c = u64(dir, o + 100);
            r.m = u64(dir, o + 108);
            r.start = u32(dir, o + 116);
            r.size = ss == 512 ? u32(dir, o + 120) : u64(dir, o + 120);
            raw << r;
        }
        if (raw.isEmpty() || raw[0].type != Entry::Root) return fail("no root entry");
        return true;
    }

    // A stream's bytes: small ones live in the mini stream (read sector by
    // sector as needed), others in their own chain.
    QByteArray data(const Raw &r) const
    {
        if (r.size < cutoff) {
            QByteArray out;
            QHash<quint32, QByteArray> cache;
            for (quint32 m : chain(r.start, miniFat, quint32(miniFat.size()), budget / mss + 1)) {
                const quint64 at = quint64(m) * quint64(mss);
                if (at + quint64(mss) > miniStreamSize) break;
                const qsizetype k = qsizetype(at / quint64(ss));
                if (k >= rootChain.size()) break;
                if (!cache.contains(rootChain[k])) cache.insert(rootChain[k], sector(rootChain[k]));
                if (!spend(mss)) return {};
                out += cache.value(rootChain[k]).mid(qsizetype(at % quint64(ss)), mss);
            }
            return out.left(qsizetype(r.size));
        }
        QByteArray out;
        for (quint32 n : chain(r.start, fat, sectors, budget / ss + 1)) {
            if (quint64(out.size()) >= r.size) break;
            if (!spend(ss)) return {};
            out += sector(n);
        }
        return out.left(qsizetype(std::min<quint64>(r.size, quint64(out.size()))));
    }

    // The entries under a storage, in order. Each entry is visited once, so a
    // tree that points back into itself (a damaged file) can't recurse forever.
    QVector<quint32> children(quint32 storage, QVector<bool> &seen) const
    {
        QVector<quint32> acc;
        std::function<void(quint32, int)> walk = [&](quint32 n, int depth) {
            if (n == NOSTREAM || n >= quint32(raw.size()) || seen[n] || depth > 256) return;
            seen[n] = true;
            walk(raw[n].left, depth + 1);
            acc << n;
            walk(raw[n].right, depth + 1);
        };
        walk(raw[storage].child, 0);
        return acc;
    }
};

} // namespace

// Storages inside storages: a presentation or publication nests one or two
// deep; a damaged file can chain thousands.
constexpr int kMaxDepth = 32;

bool read(const QByteArray &bytes, File *out, QString *error)
{
    Reader rd;
    rd.budget = 2 * qint64(bytes.size()) + (1 << 20);
    const qsizetype ss0 = bytes.size() >= 32 ? qsizetype(1) << std::clamp(int(u16(bytes, 30)), 9, 12) : 512;
    rd.sector = [&bytes, ss0](quint32 n) { return bytes.mid((qsizetype(n) + 1) * ss0, ss0); };
    if (!rd.open(bytes.left(512), (bytes.size() - ss0 + ss0 - 1) / ss0, error)) return false;
    File f;
    QVector<int> map(rd.raw.size(), -1);
    QVector<bool> seen(rd.raw.size(), false);
    std::function<int(quint32, int)> add = [&](quint32 n, int depth) -> int {
        const Reader::Raw &r = rd.raw[n];
        Entry e;
        e.type = Entry::Type(r.type);
        e.name = r.name;
        e.clsid = r.clsid;
        e.stateBits = r.state;
        e.created = r.c;
        e.modified = r.m;
        if (r.type == Entry::Stream) e.data = rd.data(r);
        const int idx = int(f.entries.size());
        map[n] = idx;
        f.entries << e;
        if ((r.type == Entry::Storage || r.type == Entry::Root) && depth < kMaxDepth) {
            for (quint32 k : rd.children(n, seen)) {
                if (map[k] >= 0 || (rd.raw[k].type != Entry::Storage && rd.raw[k].type != Entry::Stream)) continue;
                const int ci = add(k, depth + 1);
                f.entries[idx].children << ci;
            }
        } else if ((r.type == Entry::Storage || r.type == Entry::Root) && !rd.children(n, seen).isEmpty()) {
            f.entries[idx].childrenCut = true;   // (what is below it is left out, and is told to be)
        }
        return idx;
    };
    add(0, 0);
    *out = f;
    return true;
}

namespace {

// The lookup of one stream, over whatever gives the file's bytes: `size` of the whole, `read` a sector (by the offset of its first byte) and the header.
template <class Read>
QByteArray streamFrom(const QByteArray &header, qint64 size, const Read &readAt, const QString &streamPath, QString *error)
{
    const qsizetype ss = header.size() >= 32 ? qsizetype(1) << std::clamp(int(u16(header, 30)), 9, 12) : 512;
    Reader rd;
    rd.sector = [&readAt, ss](quint32 n) { return readAt((qint64(n) + 1) * ss, ss); };
    if (!rd.open(header, (size - ss + ss - 1) / ss, error)) return {};
    rd.budget = 2 * size + (1 << 20);
    QVector<bool> seen(rd.raw.size(), false);
    quint32 cur = 0;
    for (const QString &part : streamPath.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        quint32 next = NOSTREAM;
        for (quint32 k : rd.children(cur, seen))
            if (rd.raw[k].name.compare(part, Qt::CaseInsensitive) == 0) { next = k; break; }
        if (next == NOSTREAM) {
            if (error) *error = QStringLiteral("no stream %1").arg(streamPath);
            return {};
        }
        cur = next;
    }
    if (rd.raw[cur].type != Entry::Stream) return {};
    return rd.data(rd.raw[cur]);
}

} // namespace

QByteArray readStream(const QString &filePath, const QString &streamPath, QString *error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return {};
    }
    const QByteArray header = file.read(512);
    return streamFrom(header, file.size(), [&file](qint64 at, qint64 n) { return file.seek(at) ? file.read(n) : QByteArray(); }, streamPath, error);
}

QByteArray readStream(const QByteArray &bytes, const QString &streamPath, QString *error)
{
    return streamFrom(bytes.left(512), bytes.size(), [&bytes](qint64 at, qint64 n) { return at >= 0 && at <= bytes.size() ? bytes.mid(at, n) : QByteArray(); }, streamPath, error);
}

namespace {

// The names of the entries directly under the root, over whatever gives the file's bytes (only the tables and the directory are read, no stream).
template <class Read>
QStringList rootNamesFrom(const QByteArray &header, qint64 size, const Read &readAt)
{
    const qsizetype ss = header.size() >= 32 ? qsizetype(1) << std::clamp(int(u16(header, 30)), 9, 12) : 512;
    Reader rd;
    rd.sector = [&readAt, ss](quint32 n) { return readAt((qint64(n) + 1) * ss, ss); };
    if (!rd.open(header, (size - ss + ss - 1) / ss, nullptr)) return {};
    rd.budget = 2 * size + (1 << 20);
    QVector<bool> seen(rd.raw.size(), false);
    QStringList names;
    for (quint32 k : rd.children(0, seen)) names << rd.raw[k].name;
    return names;
}

} // namespace

QStringList rootNames(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QByteArray header = file.read(512);
    return rootNamesFrom(header, file.size(), [&file](qint64 at, qint64 n) { return file.seek(at) ? file.read(n) : QByteArray(); });
}

// ---------------- write ----------------
QByteArray write(const File &f)
{
    const qsizetype ss = 512, mss = 64;
    const quint32 cutoff = 4096;
    const int n = int(f.entries.size());

    // Small streams go in the mini stream, large ones in regular sectors.
    QByteArray mini;
    QVector<quint32> miniFat;
    QVector<quint32> start(n, ENDOFCHAIN);
    QVector<int> large;
    for (int i = 0; i < n; ++i) {
        const Entry &e = f.entries[i];
        if (e.type != Entry::Stream || e.data.isEmpty()) continue;
        if (quint32(e.data.size()) >= cutoff) { large << i; continue; }
        const quint32 first = quint32(mini.size() / mss);
        const quint32 count = quint32((e.data.size() + mss - 1) / mss);
        start[i] = first;
        for (quint32 k = 0; k < count; ++k) miniFat << (k + 1 < count ? first + k + 1 : ENDOFCHAIN);
        QByteArray d = e.data;
        d.append(QByteArray(count * mss - d.size(), '\0'));
        mini += d;
    }

    const quint32 nDir = quint32((qsizetype(n) * 128 + ss - 1) / ss);
    const quint32 nMiniFat = quint32((qsizetype(miniFat.size()) * 4 + ss - 1) / ss);
    const quint32 nMini = quint32((mini.size() + ss - 1) / ss);
    quint32 nLarge = 0;
    for (int i : large) nLarge += quint32((f.entries[i].data.size() + ss - 1) / ss);
    const quint32 dataSectors = nDir + nMiniFat + nMini + nLarge;
    quint32 nFat = 1, nDifat = 0;
    for (;;) {
        nDifat = nFat > 109 ? (nFat - 109 + 126) / 127 : 0;
        if (quint64(nFat) * (ss / 4) >= quint64(dataSectors) + nFat + nDifat) break;
        ++nFat;
    }

    QVector<quint32> fat(nFat * (ss / 4), FREESECT);
    quint32 next = 0;
    auto alloc = [&](quint32 count) {
        const quint32 first = next;
        for (quint32 k = 0; k < count; ++k) fat[first + k] = k + 1 < count ? first + k + 1 : ENDOFCHAIN;
        next += count;
        return count ? first : ENDOFCHAIN;
    };
    const quint32 dirStart = alloc(nDir);
    const quint32 miniFatStart = alloc(nMiniFat);
    const quint32 miniStart = alloc(nMini);
    for (int i : large) start[i] = alloc(quint32((f.entries[i].data.size() + ss - 1) / ss));
    const quint32 fatStart = next;
    for (quint32 k = 0; k < nFat; ++k) fat[next++] = FATSECT;
    const quint32 difatStart = nDifat ? next : ENDOFCHAIN;
    for (quint32 k = 0; k < nDifat; ++k) fat[next++] = DIFSECT;

    // Each storage's children form a red-black tree: balanced by median split,
    // with the bottom level red when the tree isn't perfect, so every path has
    // the same number of black nodes.
    QVector<quint32> left(n, NOSTREAM), right(n, NOSTREAM), child(n, NOSTREAM);
    QVector<quint8> color(n, 1);   // 1 black, 0 red
    for (int s = 0; s < n; ++s) {
        QVector<int> kids = f.entries[s].children;
        if (kids.isEmpty()) continue;
        std::sort(kids.begin(), kids.end(), [&](int a, int b) { return nameLess(f.entries[a].name, f.entries[b].name); });
        int h = 0;
        while ((1 << h) - 1 < kids.size()) ++h;
        const bool perfect = (1 << h) - 1 == kids.size();
        std::function<int(int, int, int)> build = [&](int lo, int hi, int depth) -> int {
            if (lo > hi) return -1;
            const int mid = (lo + hi) / 2;
            const int node = kids[mid];
            const int l = build(lo, mid - 1, depth + 1), r = build(mid + 1, hi, depth + 1);
            left[node] = l < 0 ? NOSTREAM : quint32(l);
            right[node] = r < 0 ? NOSTREAM : quint32(r);
            color[node] = (!perfect && depth == h - 1) ? 0 : 1;
            return node;
        };
        child[s] = quint32(build(0, int(kids.size()) - 1, 0));
    }

    QByteArray out((qsizetype(next) + 1) * ss, '\0');
    // Header.
    out.replace(0, 8, kSignature);
    put16(out, 24, 0x003E);
    put16(out, 26, 0x0003);
    put16(out, 28, 0xFFFE);
    put16(out, 30, 9);
    put16(out, 32, 6);
    put32(out, 44, nFat);
    put32(out, 48, dirStart);
    put32(out, 56, cutoff);
    put32(out, 60, nMiniFat ? miniFatStart : ENDOFCHAIN);
    put32(out, 64, nMiniFat);
    put32(out, 68, difatStart);
    put32(out, 72, nDifat);
    for (int i = 0; i < 109; ++i) put32(out, 76 + i * 4, quint32(i) < nFat ? fatStart + quint32(i) : FREESECT);
    auto sectorOffset = [&](quint32 s) { return (qsizetype(s) + 1) * ss; };

    // Directory.
    QByteArray dir(qsizetype(nDir) * ss, '\0');
    for (qsizetype o = 0; o < dir.size(); o += 128) {
        put32(dir, o + 68, NOSTREAM);
        put32(dir, o + 72, NOSTREAM);
        put32(dir, o + 76, NOSTREAM);
    }
    for (int i = 0; i < n; ++i) {
        const Entry &e = f.entries[i];
        const qsizetype o = qsizetype(i) * 128;
        const QString name = e.name.left(31);
        for (int k = 0; k < name.size(); ++k) put16(dir, o + k * 2, name[k].unicode());
        put16(dir, o + 64, quint16((name.size() + 1) * 2));
        dir[o + 66] = char(e.type);
        dir[o + 67] = char(color[i]);
        put32(dir, o + 68, left[i]);
        put32(dir, o + 72, right[i]);
        put32(dir, o + 76, child[i]);
        if (e.clsid.size() == 16) dir.replace(o + 80, 16, e.clsid);
        put32(dir, o + 96, e.stateBits);
        put64(dir, o + 100, e.type == Entry::Root ? 0 : e.created);
        put64(dir, o + 108, e.modified);
        if (e.type == Entry::Root) {
            put32(dir, o + 116, nMini ? miniStart : ENDOFCHAIN);
            put64(dir, o + 120, quint64(mini.size()));
        } else if (e.type == Entry::Stream) {
            put32(dir, o + 116, start[i]);
            put64(dir, o + 120, quint64(e.data.size()));
        } else {
            put32(dir, o + 116, 0);
            put64(dir, o + 120, 0);
        }
    }
    out.replace(sectorOffset(dirStart), dir.size(), dir);
    // Mini FAT and mini stream.
    if (nMiniFat) {
        QByteArray mf(qsizetype(nMiniFat) * ss, '\xFF');
        for (int k = 0; k < miniFat.size(); ++k) put32(mf, k * 4, miniFat[k]);
        out.replace(sectorOffset(miniFatStart), mf.size(), mf);
    }
    if (nMini) out.replace(sectorOffset(miniStart), mini.size(), mini);
    // Large streams.
    for (int i : large) out.replace(sectorOffset(start[i]), f.entries[i].data.size(), f.entries[i].data);
    // FAT.
    for (quint32 k = 0; k < quint32(fat.size()); ++k) put32(out, sectorOffset(fatStart) + qsizetype(k) * 4, fat[k]);
    // DIFAT sectors for FAT sectors beyond the header's 109.
    for (quint32 k = 0; k < nDifat; ++k) {
        const qsizetype o = sectorOffset(difatStart + k);
        for (int j = 0; j < 127; ++j) {
            const quint32 idx = 109 + k * 127 + quint32(j);
            put32(out, o + j * 4, idx < nFat ? fatStart + idx : FREESECT);
        }
        put32(out, o + 508, k + 1 < nDifat ? difatStart + k + 1 : ENDOFCHAIN);
    }
    return out;
}

qint64 chainWorkForTest() { return g_chainWork; }

} // namespace jp::cfb
