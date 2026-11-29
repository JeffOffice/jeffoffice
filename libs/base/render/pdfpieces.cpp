#include "render/pdfpieces.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <zlib.h>


namespace jp {

namespace {

// A value of the file: kind 'n' (number), '/' (name), 'r' (reference), 'd' (dictionary), 'a' (array), or 'o' (anything else: a string, true, false, null).
struct Val {
    char kind = 0;
    double num = 0;
    int ref = 0;
    QByteArray name;
    QVector<QByteArray> keys;
    QVector<Val> vals;   // a dictionary's, by `keys`, or an array's
    qsizetype from = 0, to = 0;   // where it is written
    const Val *get(const char *key) const
    {
        for (int i = 0; i < keys.size(); ++i)
            if (keys[i] == key) return &vals[i];
        return nullptr;
    }
};

struct Obj {
    Val value;
    qsizetype from = 0, to = 0;
    qsizetype dataFrom = 0, dataTo = 0;   // a stream's data
    bool stream = false;
};

constexpr qint64 kMostValues = 4000000;
constexpr int kMostDepth = 40;
constexpr int kMostObjects = 2000000;

class Reader {
public:
    explicit Reader(const QByteArray &b) : s(b.constData()), n(b.size()) {}
    const char *s;
    qsizetype n;
    qsizetype i = 0;
    qint64 made = 0;

    static bool space(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f' || c == 0; }
    static bool delim(char c) { return c && std::strchr("()<>[]{}/%", c); }
    void skip()
    {
        while (i < n) {
            if (space(s[i])) ++i;
            else if (s[i] == '%') {
                while (i < n && s[i] != '\n' && s[i] != '\r') ++i;
            } else break;
        }
    }
    bool word(const char *w)
    {
        const qsizetype len = qsizetype(std::strlen(w));
        return i + len <= n && std::memcmp(s + i, w, size_t(len)) == 0 && (i + len == n || space(s[i + len]) || delim(s[i + len]));
    }
    bool integer(int &out)
    {
        skip();
        qsizetype j = i;
        qint64 v = 0;
        while (j < n && s[j] >= '0' && s[j] <= '9' && j - i < 10) v = v * 10 + (s[j++] - '0');
        if (j == i || v > 2000000000) return false;
        if (j < n && !space(s[j]) && !delim(s[j])) return false;
        out = int(v);
        i = j;
        return true;
    }
    bool value(Val &v, int depth)
    {
        skip();
        if (i >= n || depth > kMostDepth || ++made > kMostValues) return false;
        v.from = i;
        const char c = s[i];
        if (c == '<' && i + 1 < n && s[i + 1] == '<') {
            i += 2;
            v.kind = 'd';
            for (;;) {
                skip();
                if (i + 1 < n && s[i] == '>' && s[i + 1] == '>') {
                    i += 2;
                    break;
                }
                if (i >= n || s[i] != '/') return false;
                ++i;
                const qsizetype at = i;
                while (i < n && !space(s[i]) && !delim(s[i])) ++i;
                const QByteArray key(s + at, i - at);
                Val item;
                if (!value(item, depth + 1)) return false;
                v.keys << key;
                v.vals << item;
            }
        } else if (c == '[') {
            ++i;
            v.kind = 'a';
            for (;;) {
                skip();
                if (i < n && s[i] == ']') {
                    ++i;
                    break;
                }
                Val item;
                if (!value(item, depth + 1)) return false;
                v.vals << item;
            }
        } else if (c == '/') {
            ++i;
            v.kind = '/';
            const qsizetype at = i;
            while (i < n && !space(s[i]) && !delim(s[i])) ++i;
            v.name = QByteArray(s + at, i - at);
        } else if (c == '(') {
            int level = 0;
            do {
                if (s[i] == '\\') ++i;
                else if (s[i] == '(') ++level;
                else if (s[i] == ')') --level;
                ++i;
            } while (i < n && level > 0);
            v.kind = 'o';
        } else if (c == '<') {
            while (i < n && s[i] != '>') ++i;
            ++i;
            v.kind = 'o';
        } else if ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.') {
            const qsizetype at = i;
            while (i < n && ((s[i] >= '0' && s[i] <= '9') || s[i] == '+' || s[i] == '-' || s[i] == '.')) ++i;
            v.kind = 'n';
            v.num = std::strtod(QByteArray(s + at, std::min<qsizetype>(i - at, 40)).constData(), nullptr);
            if (!std::isfinite(v.num)) v.num = 0;
            // (a reference: two whole numbers and R)
            bool whole = i - at <= 10;
            for (qsizetype k = at; k < i && whole; ++k) whole = s[k] >= '0' && s[k] <= '9';
            if (whole) {
                const qsizetype back = i;
                int gen = 0;
                if (integer(gen)) {
                    skip();
                    if (i < n && s[i] == 'R' && (i + 1 == n || space(s[i + 1]) || delim(s[i + 1]))) {
                        ++i;
                        v.kind = 'r';
                        v.ref = int(v.num);
                    } else i = back;
                } else i = back;
            }
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            while (i < n && !space(s[i]) && !delim(s[i])) ++i;
            v.kind = 'o';
        } else return false;
        v.to = i;
        return true;
    }
};

// Filters a content stream may have, decoded (to at most `cap` bytes; false for one not known, which a reader that does not know it draws nothing from either).
bool inflateTo(const QByteArray &in, QByteArray &out, qsizetype cap)
{
    z_stream z{};
    if (inflateInit(&z) != Z_OK) return false;
    z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    z.avail_in = uInt(std::min<qsizetype>(in.size(), 0x7fffffff));
    char buffer[65536];
    int rc = Z_OK;
    while (rc == Z_OK && out.size() < cap) {
        z.next_out = reinterpret_cast<Bytef *>(buffer);
        z.avail_out = sizeof buffer;
        rc = inflate(&z, Z_NO_FLUSH);
        out.append(buffer, qsizetype(sizeof buffer - z.avail_out));
        if (z.avail_in == 0 && z.avail_out != 0) break;
    }
    inflateEnd(&z);
    return true;
}

bool lzwTo(const QByteArray &in, QByteArray &out, qsizetype cap)
{
    static const int kTable = 4096;
    std::vector<int> prefix(kTable, -1), length(kTable, 1);
    std::vector<uchar> suffix(kTable, 0);
    for (int i = 0; i < 256; ++i) suffix[size_t(i)] = uchar(i);
    int next = 258, bits = 9, prev = -1;
    quint32 buffer = 0;
    int have = 0;
    auto first = [&](int code) {
        while (prefix[size_t(code)] >= 0) code = prefix[size_t(code)];
        return suffix[size_t(code)];
    };
    auto emit = [&](int code) {
        const int l = length[size_t(code)];
        const qsizetype at = out.size();
        out.resize(at + l);
        for (int k = l - 1, c = code; k >= 0 && c >= 0; --k, c = prefix[size_t(c)]) out[at + k] = char(suffix[size_t(c)]);
    };
    for (qsizetype i = 0; i < in.size() && out.size() < cap;) {
        while (have < bits && i < in.size()) {
            buffer = (buffer << 8) | uchar(in[i++]);
            have += 8;
        }
        if (have < bits) break;
        const int code = int((buffer >> (have - bits)) & ((1u << bits) - 1));
        have -= bits;
        if (code == 256) {
            next = 258, bits = 9, prev = -1;
            continue;
        }
        if (code == 257) break;
        if (code < next && (code < 256 || code >= 258)) {
            emit(code);
            if (prev >= 0 && next < kTable) {
                prefix[size_t(next)] = prev, suffix[size_t(next)] = first(code), length[size_t(next)] = length[size_t(prev)] + 1;
                ++next;
            }
        } else if (code == next && prev >= 0 && next < kTable) {
            prefix[size_t(next)] = prev, suffix[size_t(next)] = first(prev), length[size_t(next)] = length[size_t(prev)] + 1;
            ++next;
            emit(code);
        } else break;
        prev = code;
        if (next + 1 >= (1 << bits) && bits < 12) ++bits;
    }
    return true;
}

bool hexTo(const QByteArray &in, QByteArray &out, qsizetype cap)
{
    int half = -1;
    for (qsizetype i = 0; i < in.size() && out.size() < cap; ++i) {
        const char c = in[i];
        if (c == '>') break;
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) continue;
        if (half < 0) half = v;
        else out.append(char(half * 16 + v)), half = -1;
    }
    return true;
}

bool ascii85To(const QByteArray &in, QByteArray &out, qsizetype cap)
{
    quint32 group = 0;
    int count = 0;
    for (qsizetype i = 0; i < in.size() && out.size() < cap; ++i) {
        const uchar c = uchar(in[i]);
        if (c == '~') break;
        if (c == 'z' && count == 0) {
            out.append(4, '\0');
            continue;
        }
        if (c < '!' || c > 'u') continue;
        group = group * 85 + (c - '!');
        if (++count == 5) {
            for (int k = 3; k >= 0; --k) out.append(char((group >> (8 * k)) & 255));
            group = 0, count = 0;
        }
    }
    if (count > 1) {
        for (int k = count; k < 5; ++k) group = group * 85 + 84;
        for (int k = 3; k > 4 - count; --k) out.append(char((group >> (8 * k)) & 255));
    }
    return true;
}

bool runLengthTo(const QByteArray &in, QByteArray &out, qsizetype cap)
{
    for (qsizetype i = 0; i < in.size() && out.size() < cap;) {
        const int n = uchar(in[i++]);
        if (n == 128) break;
        if (n < 128) {
            out.append(in.mid(i, n + 1));
            i += n + 1;
        } else if (i < in.size()) out.append(257 - n, in[i++]);
    }
    return true;
}

// What a content stream holds that makes objects: its operators, and the forms it draws (`Do`) by name.
struct Content {
    double operators = 0;
    QHash<QByteArray, int> uses;
    bool tooBig = false;
};

Content scanContent(const QByteArray &data)
{
    Content c;
    const qsizetype n = data.size();
    QByteArray last;
    bool lastName = false;
    for (qsizetype i = 0; i < n;) {
        const char ch = data[i];
        if (Reader::space(ch)) {
            ++i;
        } else if (ch == '%') {
            while (i < n && data[i] != '\n' && data[i] != '\r') ++i;
        } else if (ch == '(') {
            int level = 0;
            do {
                if (data[i] == '\\') ++i;
                else if (data[i] == '(') ++level;
                else if (data[i] == ')') --level;
                ++i;
            } while (i < n && level > 0);
            lastName = false;
        } else if (ch == '<') {
            if (i + 1 < n && data[i + 1] == '<') i += 2;
            else {
                while (i < n && data[i] != '>') ++i;
                ++i;
            }
            lastName = false;
        } else if (ch == '>' || ch == ')' || ch == '[' || ch == ']' || ch == '{' || ch == '}') {
            ++i;
            lastName = false;
        } else if (ch == '/') {
            const qsizetype at = ++i;
            while (i < n && !Reader::space(data[i]) && !Reader::delim(data[i])) ++i;
            last = data.mid(at, i - at);
            lastName = true;
        } else {
            const qsizetype at = i;
            while (i < n && !Reader::space(data[i]) && !Reader::delim(data[i])) ++i;
            if (i == at) {
                ++i;
                continue;
            }
            const QByteArray token = data.mid(at, i - at);
            const char first = token[0];
            if ((first >= '0' && first <= '9') || first == '+' || first == '-' || first == '.') {
                lastName = false;
                continue;
            }
            c.operators += 1;
            if (token == "Do" && lastName) c.uses[last] += 1;
            lastName = false;
            if (token == "BI") {
                // (an inline picture: its data is not operators; it ends at an EI between spaces)
                qsizetype id = i;
                for (;;) {
                    id = data.indexOf("ID", id);
                    if (id < 0 || (Reader::space(data[id - 1 < 0 ? 0 : id - 1]) && (id + 2 >= n || Reader::space(data[id + 2])))) break;
                    id += 2;
                }
                if (id < 0) break;
                qsizetype ei = id + 3;
                for (;;) {
                    ei = data.indexOf("EI", ei);
                    if (ei < 0 || (Reader::space(data[ei - 1]) && (ei + 2 >= n || Reader::space(data[ei + 2])))) break;
                    ei += 2;
                }
                if (ei < 0) break;
                i = ei + 2;
            }
        }
    }
    return c;
}

constexpr qsizetype kMostContentBytes = qsizetype(64) << 20;

struct Page {
    qsizetype resFrom = 0, resTo = 0;   // the resources as written ("" when there are none)
    int contents = 0;                   // the stream object that is the content
    double box[4] = {0, 0, 1, 1};
};

class Pieces {
public:
    explicit Pieces(const QByteArray &bytes) : m_bytes(bytes) {}

    PdfPieces run()
    {
        PdfPieces out;
        if (!scan()) {
            out.unreadable = true;
            return out;
        }
        const Obj *page = nullptr;
        for (const Obj &o : std::as_const(m_objs))
            if (o.value.kind == 'd') {
                const Val *type = o.value.get("Type");
                if (type && type->kind == '/' && type->name == "Page") {
                    page = &o;
                    break;
                }
            }
        if (!page) {
            out.unreadable = true;
            return out;
        }
        m_out = &out;
        out.nodes << PdfPieces::Node();
        m_pageResources = page->value.get("Resources");
        {
            QVector<int> streams;
            const Val *contents = page->value.get("Contents");
            if (const Val *c = resolve(contents); c && c->kind == 'a') {
                for (const Val &v : c->vals)
                    if (v.kind == 'r') streams << v.ref;
            } else if (contents && contents->kind == 'r') streams << contents->ref;
            out.nodes[0].objects = objectsOf(streams, m_pageResources, 0);
        }
        if (m_pageResources) {
            QSet<int> forms;
            collect(*m_pageResources, 0, forms);
        }
        out.tooMany = m_tooMany;
        if (out.nodes.size() > 1) out.synthetic = synthetic();
        return out;
    }

private:
    bool scan()
    {
        Reader r(m_bytes);
        for (int count = 0; count < kMostObjects; ++count) {
            r.skip();
            if (r.i >= r.n || r.word("xref") || r.word("trailer") || r.word("startxref")) break;
            const qsizetype from = r.i;
            int num = 0, gen = 0;
            if (!r.integer(num) || !r.integer(gen)) return !m_objs.isEmpty();
            r.skip();
            if (!r.word("obj")) return false;
            r.i += 3;
            Obj o;
            o.from = from;
            if (!r.value(o.value, 0)) return false;
            r.skip();
            if (r.word("stream")) {
                r.i += 6;
                if (r.i < r.n && r.s[r.i] == '\r') ++r.i;
                if (r.i < r.n && r.s[r.i] == '\n') ++r.i;
                const qsizetype start = r.i;
                const Val *length = o.value.kind == 'd' ? o.value.get("Length") : nullptr;
                qsizetype end = -1;
                if (length && length->kind == 'n' && length->num >= 0 && start + qsizetype(length->num) <= r.n) {
                    const qsizetype at = start + qsizetype(length->num);
                    r.i = at;
                    r.skip();
                    if (r.word("endstream")) end = r.i;
                }
                if (end < 0) {
                    const qsizetype at = m_bytes.indexOf("endstream", start);
                    if (at < 0) return false;
                    end = at;
                }
                o.dataFrom = start;
                o.dataTo = end;
                r.i = end + 9;
                o.stream = true;
                r.skip();
            }
            if (!r.word("endobj")) return false;
            r.i += 6;
            o.to = r.i;
            m_objs << o;
            m_index.insert(num, m_objs.size() - 1);
            m_most = std::max(m_most, num);
        }
        return !m_objs.isEmpty();
    }

    const Obj *object(int num) const
    {
        const auto it = m_index.constFind(num);
        return it == m_index.cend() ? nullptr : &m_objs[it.value()];
    }
    // The value a reference or a value itself is (a few steps of references at the most).
    const Val *resolve(const Val *v) const
    {
        for (int hop = 0; v && v->kind == 'r' && hop < 8; ++hop) {
            const Obj *o = object(v->ref);
            v = o ? &o->value : nullptr;
        }
        return v && v->kind != 'r' ? v : nullptr;
    }
    static bool numbers(const Val *v, double *out, int count)
    {
        if (!v || v->kind != 'a' || v->vals.size() < count) return false;
        for (int k = 0; k < count; ++k) {
            if (v->vals[k].kind != 'n') return false;
            out[k] = std::clamp(v->vals[k].num, -1e7, 1e7);
        }
        return true;
    }
    static bool isName(const Val *v, const char *name) { return v && v->kind == '/' && v->name == name; }

    // The stream object `num`, decoded.
    const Content &contentOf(int num)
    {
        const auto it = m_content.constFind(num);
        if (it != m_content.cend()) return it.value();
        Content c;
        const Obj *o = object(num);
        if (o && o->stream && o->value.kind == 'd') {
            QByteArray data = m_bytes.mid(o->dataFrom, o->dataTo - o->dataFrom);
            QVector<QByteArray> filters;
            const Val *f = resolve(o->value.get("Filter"));
            if (f && f->kind == '/') filters << f->name;
            else if (f && f->kind == 'a')
                for (const Val &v : f->vals) filters << (v.kind == '/' ? v.name : QByteArray("?"));
            bool known = true;
            for (const QByteArray &name : std::as_const(filters)) {
                QByteArray out;
                if (name == "FlateDecode" || name == "Fl") inflateTo(data, out, kMostContentBytes);
                else if (name == "LZWDecode" || name == "LZW") lzwTo(data, out, kMostContentBytes);
                else if (name == "ASCIIHexDecode" || name == "AHx") hexTo(data, out, kMostContentBytes);
                else if (name == "ASCII85Decode" || name == "A85") ascii85To(data, out, kMostContentBytes);
                else if (name == "RunLengthDecode" || name == "RL") runLengthTo(data, out, kMostContentBytes);
                else {
                    known = false;
                    break;
                }
                data = out;
            }
            if (known) {
                c = scanContent(data);
                c.tooBig = data.size() >= kMostContentBytes;
            }
        }
        return m_content.insert(num, c).value();
    }

    // The object each name of the resources' XObject dictionary stands for.
    QHash<QByteArray, int> xobjects(const Val *resources) const
    {
        QHash<QByteArray, int> map;
        const Val *res = resolve(resources);
        const Val *x = res && res->kind == 'd' ? resolve(res->get("XObject")) : nullptr;
        if (x && x->kind == 'd')
            for (int k = 0; k < x->keys.size(); ++k)
                if (x->vals[k].kind == 'r') map.insert(x->keys[k], x->vals[k].ref);
        return map;
    }

    // The objects a reader makes of what the stream objects `streams` draw (with `resources` for the names they use), counting each form as often as it is drawn, `level` forms deep.
    double objectsOf(const QVector<int> &streams, const Val *resources, int level)
    {
        if (level >= kFormLevels) return 0;
        const QHash<QByteArray, int> names = xobjects(resources);
        double total = 0;
        for (int stream : streams) {
            const Content &c = contentOf(stream);
            total += c.tooBig ? kMostFormObjects : c.operators;
            for (auto it = c.uses.cbegin(); it != c.uses.cend(); ++it) {
                const int form = names.value(it.key(), 0);
                const Obj *o = form ? object(form) : nullptr;
                if (!o || !o->stream || o->value.kind != 'd' || !isName(o->value.get("Subtype"), "Form")) continue;
                total += double(it.value()) * (1 + formObjects(form, level + 1));
            }
            if (total >= kMostFormObjects) return kMostFormObjects;
        }
        return std::min(total, kMostFormObjects);
    }

    double formObjects(int form, int level)
    {
        if (level >= kFormLevels) return 0;
        const qint64 key = (qint64(form) << 8) | level;
        if (const auto it = m_forms.constFind(key); it != m_forms.cend()) return it.value();
        const Obj *o = object(form);
        const Val *resources = o->value.get("Resources");
        const double objects = objectsOf({form}, resources ? resources : m_pageResources, level);
        m_forms.insert(key, objects);
        return objects;
    }

    int newNode(int contents, const Val *resources, const double box[4])
    {
        if (m_out->nodes.size() > kMostPieces) {
            m_tooMany = true;
            return -1;
        }
        PdfPieces::Node node;
        node.objects = objectsOf({contents}, resources ? resources : m_pageResources, 0);
        m_out->nodes << node;
        Page p;
        p.contents = contents;
        if (resources) p.resFrom = resources->from, p.resTo = resources->to;
        std::copy(box, box + 4, p.box);
        m_pages << p;
        return int(m_out->nodes.size()) - 1;
    }

    // What the resources name (and what the forms among them name, to any depth) is added to the node `into`.
    void collect(const Val &given, int into, QSet<int> &forms, int depth = 0)
    {
        const Val *res = resolve(&given);
        if (!res || res->kind != 'd' || depth > 32) return;
        auto addUnique = [](QVector<int> &list, int v) {
            if (v >= 0 && !list.contains(v)) list << v;
        };
        if (const Val *patterns = resolve(res->get("Pattern")); patterns && patterns->kind == 'd')
            for (const Val &p : patterns->vals)
                if (p.kind == 'r') {
                    const int t = tile(p.ref);   // (made first: it adds nodes, and the list is found again after)
                    addUnique(m_out->nodes[into].tiles, t);
                }
        if (const Val *fonts = resolve(res->get("Font")); fonts && fonts->kind == 'd')
            for (const Val &f : fonts->vals)
                if (f.kind == 'r') {
                    const int t = font(f.ref);
                    addUnique(m_out->nodes[into].fonts, t);
                }
        if (const Val *xobjects = resolve(res->get("XObject")); xobjects && xobjects->kind == 'd')
            for (const Val &x : xobjects->vals) {
                if (x.kind != 'r' || forms.contains(x.ref)) continue;
                const Obj *o = object(x.ref);
                if (!o || o->value.kind != 'd' || !isName(o->value.get("Subtype"), "Form")) continue;
                forms.insert(x.ref);
                if (const Val *inner = o->value.get("Resources")) collect(*inner, into, forms, depth + 1);
            }
    }

    // The index of the tiling pattern object `num` (made when first reached), or -1.
    int tile(int num)
    {
        if (const auto it = m_tiles.constFind(num); it != m_tiles.cend()) return it.value();
        const Obj *o = object(num);
        if (!o || !o->stream || o->value.kind != 'd') return -1;
        const Val *type = o->value.get("PatternType");
        if (!type || type->kind != 'n' || int(type->num) != 1) return -1;
        PdfPieces::Tile t;
        double box[4] = {0, 0, 0, 0};
        numbers(o->value.get("BBox"), box, 4);
        t.box[0] = std::min(box[0], box[2]), t.box[1] = std::min(box[1], box[3]), t.box[2] = std::max(box[0], box[2]), t.box[3] = std::max(box[1], box[3]);
        // (a step of nothing is taken as the cell's own size)
        const Val *xs = o->value.get("XStep"), *ys = o->value.get("YStep");
        t.xStep = xs && xs->kind == 'n' && xs->num != 0 ? std::fabs(xs->num) : t.box[2] - t.box[0];
        t.yStep = ys && ys->kind == 'n' && ys->num != 0 ? std::fabs(ys->num) : t.box[3] - t.box[1];
        numbers(o->value.get("Matrix"), t.matrix, 6);
        const Val *resources = o->value.get("Resources");
        t.node = newNode(num, resources, t.box);
        if (t.node < 0) return -1;
        m_tiles.insert(num, int(m_out->tiles.size()));
        m_out->tiles << t;
        if (resources) {
            QSet<int> forms;
            collect(*resources, t.node, forms);
        }
        return m_tiles.value(num);
    }

    int font(int num)
    {
        if (const auto it = m_fonts.constFind(num); it != m_fonts.cend()) return it.value();
        const Obj *o = object(num);
        if (!o || o->value.kind != 'd' || !isName(o->value.get("Subtype"), "Type3")) return -1;
        PdfPieces::Font f;
        numbers(o->value.get("FontMatrix"), f.matrix, 6);
        const int index = int(m_out->fonts.size());
        m_fonts.insert(num, index);
        m_out->fonts << f;
        const Val *resources = o->value.get("Resources");
        if (!resources) resources = m_pageResources;
        const Val *procs = resolve(o->value.get("CharProcs"));
        if (procs && procs->kind == 'd') {
            // (a glyph's own box is not what limits it: it is drawn wherever it draws)
            const double box[4] = {-1e5, -1e5, 1e5, 1e5};
            for (const Val &p : procs->vals) {
                if (p.kind != 'r') continue;
                const Obj *g = object(p.ref);
                if (!g || !g->stream) continue;
                const int node = newNode(p.ref, resources, box);
                if (node < 0) break;
                m_out->fonts[index].glyphs << node;
                if (resources) {
                    QSet<int> forms;
                    collect(*resources, node, forms);
                }
            }
        }
        return index;
    }

    QByteArray synthetic() const
    {
        QByteArray out = "%PDF-1.7\n";
        QHash<int, qsizetype> at;
        for (auto it = m_index.cbegin(); it != m_index.cend(); ++it) {
            at.insert(it.key(), out.size());
            out += m_bytes.mid(m_objs[it.value()].from, m_objs[it.value()].to - m_objs[it.value()].from) + "\n";
        }
        QVector<qsizetype> extra;   // the offsets of the objects made here, from m_most + 1
        const int pagesNum = m_most + 1, catalogNum = m_most + 2, firstPage = m_most + 3;
        auto add = [&](const QByteArray &body) {
            extra << out.size();
            out += QByteArray::number(m_most + 1 + int(extra.size()) - 1) + " 0 obj\n" + body + "\nendobj\n";
        };
        QByteArray kids;
        for (int k = 0; k < m_pages.size(); ++k) kids += QByteArray::number(firstPage + k) + " 0 R ";
        add("<</Type/Pages/Count " + QByteArray::number(m_pages.size()) + "/Kids[" + kids + "]>>");
        add("<</Type/Catalog/Pages " + QByteArray::number(pagesNum) + " 0 R>>");
        for (const Page &p : m_pages) {
            const QByteArray resources = p.resTo > p.resFrom ? m_bytes.mid(p.resFrom, p.resTo - p.resFrom) : QByteArray("<<>>");
            add("<</Type/Page/Parent " + QByteArray::number(pagesNum) + " 0 R/MediaBox[" + QByteArray::number(p.box[0], 'f', 4) + " " + QByteArray::number(p.box[1], 'f', 4) + " " +
                QByteArray::number(p.box[2], 'f', 4) + " " + QByteArray::number(p.box[3], 'f', 4) + "]/Resources " + resources + "/Contents " + QByteArray::number(p.contents) + " 0 R>>");
        }
        const int size = firstPage + int(m_pages.size());
        const qsizetype xref = out.size();
        out += "xref\n0 " + QByteArray::number(size) + "\n0000000000 65535 f \n";
        for (int num = 1; num < size; ++num) {
            const qsizetype where = num > m_most ? extra.value(num - m_most - 1) : at.value(num, -1);
            out += where < 0 ? QByteArray("0000000000 65535 f \n") : QByteArray::number(where).rightJustified(10, '0') + " 00000 n \n";
        }
        return out + "trailer\n<</Size " + QByteArray::number(size) + "/Root " + QByteArray::number(catalogNum) + " 0 R>>\nstartxref\n" + QByteArray::number(xref) + "\n%%EOF\n";
    }

    const QByteArray &m_bytes;
    QVector<Obj> m_objs;
    QHash<int, int> m_index;
    int m_most = 0;
    PdfPieces *m_out = nullptr;
    const Val *m_pageResources = nullptr;
    QVector<Page> m_pages;    // the pages of the nodes from 1
    QHash<int, int> m_tiles, m_fonts;
    QHash<int, Content> m_content;
    QHash<qint64, double> m_forms;
    bool m_tooMany = false;
};

} // namespace

PdfPieces readPdfPieces(const QByteArray &onePagePdf)
{
    if (onePagePdf.isEmpty()) {
        PdfPieces none;
        none.unreadable = true;
        return none;
    }
    return Pieces(onePagePdf).run();
}

} // namespace jp
