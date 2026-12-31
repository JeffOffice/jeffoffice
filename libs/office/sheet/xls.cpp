#include "sheet/xls.h"
#include "sheet/oldkept.h"
#include "sheet/xlssalvagework.h"

#include <atomic>
#include <unordered_set>

#include "sheet/cellref.h"
#include "sheet/notes.h"
#include "sheet/xlsbytes.h"
#include "sheet/xlslinkaddress.h"
#include "sheet/xlscodepage.h"
#include "sheet/xlsprint.h"
#include "sheet/xlschart.h"
#include "sheet/xlsdrawing.h"
#include "ole/embedobj.h"
#include "core/syslocale.h"
#include "office/cfbsalvage.h"
#include "office/chart_write.h"
#include "io/cfb.h"
#include "sheet/xlsfunctions.h"

#include <QCoreApplication>
#include <QHash>
#include <QMap>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>

namespace jp::office::sheet {

namespace {

// The records the readers look for.
enum : quint16 {
    kBof = 0x0809,
    kEof = 0x000A,
    kContinue = 0x003C,
    kCodepage = 0x0042,
    kDateMode = 0x0022,
    kCalcMode = 0x000D,
    kIteration = 0x0011,
    kIterations = 0x000C,   // the most rounds of going round a circular formula
    kDelta = 0x0010,        // and the change that stops it
    kSaveRecalc = 0x005F,   // whether the formulas are worked out before the workbook is saved
    kWsBool = 0x0081,
    kUncalced = 0x005E,
    kFilePass = 0x002F,
    kFont = 0x0031,
    kFont4 = 0x0231,       // the font, in BIFF3 and BIFF4
    kFormat = 0x041E,      // (BIFF4 writes it with the same number: a number for no index, and the format is the one in its place)
    kFormat3 = 0x001E,
    kXf = 0x00E0,
    kStyle = 0x0293,
    kProtect = 0x0012,
    kCodeName = 0x01BA,     // the name the workbook (in the globals) or the sheet has in a macro project
    kXf3 = 0x0243,
    kXf4 = 0x0443,
    kPalette = 0x0092,
    kBoundSheet = 0x0085,
    kSst = 0x00FC,
    kSupBook = 0x01AE,
    kExternCount = 0x0016,
    kExternSheet = 0x0017,
    kExternName = 0x0023,
    kName = 0x0018,
    kWindow1 = 0x003D,
    kMsoDrawingGroup = 0x00EB,
    kMsoDrawing = 0x00EC,
    kObj = 0x005D,
    kAutoFilterInfo = 0x009D,
    kNote = 0x001C,
    kTxo = 0x01B6,
    kSxView = 0x00B0,
    kDimensions = 0x0200,
    kNumber = 0x0203,
    kRk = 0x027E,
    kMulRk = 0x00BD,
    kLabelSst = 0x00FD,
    kLabel = 0x0204,
    kRString = 0x00D6,
    kBlank = 0x0201,
    kMulBlank = 0x00BE,
    kBoolErr = 0x0205,
    kFormula = 0x0006,
    kFormula3 = 0x0206,
    kFormula4 = 0x0406,
    kString = 0x0207,
    kShrFmla = 0x04BC,
    kArray = 0x0221,
    kTable = 0x0236,
    kRow = 0x0208,
    kColInfo = 0x007D,
    kDefColWidth = 0x0055,
    kStandardWidth = 0x0099,
    kDefaultRowHeight = 0x0225,
    kMergedCells = 0x00E5,
    kWindow2 = 0x023E,
    kPane = 0x0041,
    kScl = 0x00A0,
    kSelection = 0x001D,
};

bool isBof(quint16 id) { return id == 0x0809 || id == 0x0409 || id == 0x0209 || id == 0x0009; }

// The most nested substreams (charts inside a sheet) a sheet may hold: real files have one deep.
constexpr int kMaxSubstreamDepth = 64;

// Whether the drawing group's bytes have the container that stores pictures (kind 0xF001), looking into containers and past the other atoms.
bool holdsPictureStore(const QByteArray &data, qsizetype from, qsizetype to)
{
    Bytes b(data, from, to);
    qint64 steps = (to - from) / 8 + 1;
    while (b.left() >= 8 && steps-- > 0) {
        const quint16 verInst = b.u16(), type = b.u16();
        const quint32 len = b.u32();
        if (type == 0xF001 && (len > 0 || (verInst >> 4) > 0)) return true;   // (a store that has nothing and says so is only the frame some programs always write; one that counts pictures it lacks is told)
        if ((verInst & 0xF) == 0xF) continue;
        if (len > quint32(b.left())) break;
        b.skip(len);
    }
    return false;
}

std::atomic<qint64> g_noteChecks{0}, g_noteShapeChars{0};

// The most bytes a record of the format holds; what needs more goes on in the next record.
constexpr qsizetype kMaxRecordLength = 8224;

struct Rec {
    quint16 id = 0;
    qsizetype pos = 0;   // where the bytes of the record begin
    qsizetype len = 0;
};

// The records of a stream, one after another. A record cut short by the end of the stream is given with the bytes there are.
class Scanner {
public:
    Scanner(const QByteArray &d, qsizetype at) : m_d(d), m_o(at) {}
    bool next(Rec *r)
    {
        if (m_o < 0 || m_o + 4 > m_d.size()) return false;
        Bytes b(m_d, m_o, m_o + 4);
        r->id = b.u16();
        const qsizetype len = b.u16();
        r->pos = m_o + 4;
        r->len = std::min<qsizetype>(len, m_d.size() - r->pos);
        m_o = r->pos + r->len;
        return true;
    }
    // The id of the next record, or false at the end.
    bool peek(Rec *r) const
    {
        Scanner copy = *this;
        return copy.next(r);
    }
    qsizetype offset() const { return m_o; }

private:
    const QByteArray &m_d;
    qsizetype m_o;
};

// A record with the records that continue it joined, and where each piece ends.
struct Logical {
    QByteArray data;
    QVector<qsizetype> ends;
};

Logical joined(const QByteArray &d, Scanner &sc, const Rec &first, bool joinContinues)
{
    Logical lg;
    lg.data = d.mid(first.pos, first.len);
    lg.ends << lg.data.size();
    Rec c;
    while (joinContinues && sc.peek(&c) && c.id == kContinue) {
        sc.next(&c);
        lg.data += d.mid(c.pos, c.len);
        lg.ends << lg.data.size();
    }
    return lg;
}

// Characters of a string that may be continued in the next piece: the continuation of a string begins with a byte that says whether its characters take one byte
// or two.
class Chars {
public:
    explicit Chars(const Logical &lg, qsizetype at = 0) : m_lg(lg), m_o(at) { settleSegment(); }
    qsizetype at() const { return m_o; }
    void skip(qint64 n) { m_o = qsizetype(std::min<qint64>(qint64(m_o) + n, m_lg.data.size())); settleSegment(); }
    qsizetype left() const { return m_lg.data.size() - m_o; }
    const QByteArray &data() const { return m_lg.data; }
    bool ok() const { return m_ok; }

    quint8 u8()
    {
        if (m_o + 1 > m_lg.data.size()) return quint8(bad());
        const quint8 v = quint8(m_lg.data[m_o++]);
        settleSegment();
        return v;
    }
    quint16 u16() { const quint8 a = u8(); return quint16(a | (quint16(u8()) << 8)); }
    quint32 u32() { const quint32 a = u16(); return a | (quint32(u16()) << 16); }

    // `count` characters, in one byte or two each. Latin-1 for one byte unless a converter is given.
    QString chars(qint64 count, bool high, const std::function<QString(const char *, int)> &single = nullptr)
    {
        QString out;
        while (count > 0) {
            if (m_o >= m_lg.data.size()) {
                bad();
                return out;
            }
            qsizetype avail = m_segEnd - m_o;
            if (avail <= 0) {
                // the characters go on in the next piece, which begins with the byte that says how they are written
                if (m_seg + 1 >= m_lg.ends.size()) {
                    bad();
                    return out;
                }
                ++m_seg;
                m_segEnd = m_lg.ends[m_seg];
                const quint8 flags = quint8(m_lg.data[m_o]);
                m_o += 1;
                high = flags & 1;
                continue;
            }
            const qint64 per = high ? 2 : 1;
            qint64 n = std::min<qint64>(count, avail / per);
            if (n <= 0) {
                // (a half character at the end of a piece: damaged)
                bad();
                return out;
            }
            const char *p = m_lg.data.constData() + m_o;
            if (high) out += QString::fromUtf16(reinterpret_cast<const char16_t *>(p), int(n));   // (little endian machines only; the format is little endian)
            else out += single ? single(p, int(n)) : QString::fromLatin1(p, int(n));
            m_o += qsizetype(n * per);
            count -= n;
        }
        return out;
    }

private:
    int bad()
    {
        m_ok = false;
        return 0;
    }
    // Which piece the position is in.
    void settleSegment()
    {
        while (m_seg < m_lg.ends.size() && m_o > m_lg.ends[m_seg] && m_seg + 1 < m_lg.ends.size()) ++m_seg;
        m_segEnd = m_seg < m_lg.ends.size() ? m_lg.ends[m_seg] : m_lg.data.size();
    }
    const Logical &m_lg;
    qsizetype m_o;
    int m_seg = 0;
    qsizetype m_segEnd = 0;
    bool m_ok = true;
};

// What the format spells out in a few bits.
CellError cellErrorFromCode(int code)
{
    switch (code) {
    case 0x00: return CellError::Null;
    case 0x07: return CellError::Div0;
    case 0x0F: return CellError::Value;
    case 0x17: return CellError::Ref;
    case 0x1D: return CellError::Name;
    case 0x24: return CellError::Num;
    case 0x2A: return CellError::NA;
    case 0x2B: return CellError::GettingData;
    }
    return CellError::Unknown;
}

double rkValue(quint32 rk)
{
    double v;
    if (rk & 2) {
        v = double(qint32(rk) >> 2);
    } else {
        const quint64 bits = quint64(rk & 0xFFFFFFFC) << 32;
        std::memcpy(&v, &bits, 8);
    }
    return (rk & 1) ? v / 100.0 : v;
}

// The cell format that is the default look is the 16th in the file (the first 15 are the formats of styles); here it is the first, as in the XML form, so that a
// cell with no look of its own has style 0, and the first format of the file takes its place.
quint32 mapXf(quint32 xf, qsizetype count)
{
    if (count <= 15) return xf;
    if (xf == 15) return 0;
    if (xf == 0) return 15;
    return xf;
}

// The runs of formatting of a text as the file gives them (the character each begins at and the number of the font), put in order and made into the model's: in order of the
// character, a place named twice with the last font, none past the end of the text, the characters before the first run in the font of their cell, and a font the file lacks
// meaning the font of the cell. `fonts` are the fonts in the numbers the file uses; the fonts the runs name are put once each in `used` (`ids` says where). Empty if no run has a font
// of its own.
using RawRuns = QVector<QPair<quint32, quint32>>;
RichRuns settleRuns(RawRuns raw, qsizetype length, const QVector<FontSpec> &fonts, QVector<FontSpec> *used, QHash<quint32, quint32> *ids)
{
    std::stable_sort(raw.begin(), raw.end(), [](const QPair<quint32, quint32> &a, const QPair<quint32, quint32> &b) { return a.first < b.first; });
    RichRuns out;
    bool any = false;
    for (int i = 0; i < raw.size(); ++i) {
        if (qsizetype(raw[i].first) >= length) break;
        if (i + 1 < raw.size() && raw[i + 1].first == raw[i].first) continue;   // (named again: the last stands)
        RichRun run;
        run.start = raw[i].first;
        if (raw[i].second < quint32(fonts.size())) {
            auto it = ids->constFind(raw[i].second);
            if (it == ids->cend()) {
                used->append(fonts[int(raw[i].second)]);
                it = ids->insert(raw[i].second, quint32(used->size() - 1));
            }
            run.font = it.value();
            any = true;
        }
        if (out.isEmpty() && run.start > 0) out.append(RichRun());
        out.append(run);
    }
    return any ? out : RichRuns();
}

// Whether a record that continues another holds the start of a drawing's container (a shape or a drawing, with its header: the version 15 of a container, and the type), as a drawing
// that a sheet's file writes in the records that continue after an object does.
bool startsADrawing(const QByteArray &d, const Rec &r)
{
    return r.len >= 8 && (quint8(d[r.pos]) & 0x0F) == 0x0F && (quint8(d[r.pos + 2]) == 0x04 || quint8(d[r.pos + 2]) == 0x02) && quint8(d[r.pos + 3]) == 0xF0;
}

// The words of a TxO record (a box's text, a note's) and the formatting runs the records that continue it hold: the first records after it hold the characters (the first byte of each says one or
// two bytes to a character), and the last records the runs, as many bytes as the record says. `sc` is left after the records that continue it. At most `maxChars` characters are read (more are asked
// for: `tooLong`, and none are read; `decodeCap` is the most a record says that are read), at most `maxRuns` runs (the rest are counted in `runsCut`).
struct TxoText {
    bool read = false;                // the record's own fields were there
    quint16 flags = 0, turn = 0;
    quint32 count = 0;                // the characters the record says it holds
    QString words;
    bool wordsOk = false;             // every character the record says was there
    bool tooLong = false;
    RawRuns runs;                     // the character each run begins at and its font; the closing run is not among them
    bool runsCut = false;
    qint64 charsDecoded = 0;          // what was turned into text (the work done)
};
TxoText readTxo(const QByteArray &d, Scanner &sc, const Rec &r, qint64 maxChars, quint32 decodeCap, int maxRuns, const std::function<QString(const char *, int)> &single)
{
    TxoText t;
    Bytes b(d, r.pos, r.pos + r.len);
    t.flags = b.u16();
    t.turn = b.u16();
    b.skip(6);
    const quint32 count = b.u16();
    const quint32 runBytes = b.u16();
    if (b.bad()) return t;
    t.read = true;
    t.count = count;
    std::vector<QByteArray> pieces;
    Rec c;
    while (sc.peek(&c) && c.id == kContinue && !startsADrawing(d, c)) {
        sc.next(&c);
        if (c.len > 0) pieces.push_back(d.mid(c.pos, c.len));   // (a record with no bytes holds nothing, not even the byte for the width)
    }
    std::vector<QByteArray> runPieces;
    qint64 tail = 0;
    while (pieces.size() > 1 && tail < qint64(runBytes)) {
        tail += pieces.back().size();
        runPieces.push_back(pieces.back());
        pieces.pop_back();
    }
    if (pieces.empty() || count == 0) return t;
    if (qint64(count) > maxChars) {
        t.tooLong = true;
        return t;
    }
    Logical lg;
    for (const QByteArray &piece : pieces) {
        lg.data += piece;
        lg.ends << lg.data.size();
    }
    Chars ch(lg, 0);
    const quint8 flags = ch.u8();
    t.words = ch.chars(std::min<quint32>(count, decodeCap), flags & 1, single);
    t.charsDecoded = t.words.size();
    t.wordsOk = ch.ok();
    // the runs: eight bytes each (the character, the font, four bytes that say nothing), the last of them the end of the text
    QByteArray runData;
    for (auto it = runPieces.rbegin(); it != runPieces.rend(); ++it) runData += *it;
    const qint64 n = std::min<qint64>(qint64(runBytes) / 8, runData.size() / 8);
    for (qint64 i = 0; i < n; ++i) {
        const quint32 at = qFromLittleEndian<quint16>(runData.constData() + i * 8), font = qFromLittleEndian<quint16>(runData.constData() + i * 8 + 2);
        if (at >= count) break;   // (the closing run, or one past the text)
        if (t.runs.size() >= maxRuns) {
            t.runsCut = true;
            break;
        }
        t.runs.append({at, font});
    }
    return t;
}

struct RawXf {
    quint16 font = 0, format = 0;
    bool style = false;
    quint8 halign = 0, valign = 2;
    bool wrap = false, shrink = false;
    quint8 rotation = 0, indent = 0;
    quint8 left = 0, right = 0, top = 0, bottom = 0, diagonal = 0;
    quint16 colorLeft = 64, colorRight = 64, colorTop = 64, colorBottom = 64, colorDiagonal = 64;
    bool diagUp = false, diagDown = false;
    quint8 pattern = 0;
    quint16 fore = 64, back = 65;
    quint16 parent = 0xFFF;   // the style format it follows (0xFFF: none)
    bool locked = true;
};

struct RawStyle {
    quint16 xf = 0;
    qint32 builtin = -1;
    int level = 0;
    QString name;
};

ColorSpec indexedColor(int icv)
{
    ColorSpec c;
    if (icv == 0x7FFF) {
        c.kind = ColorSpec::Kind::Auto;
    } else {
        c.kind = ColorSpec::Kind::Indexed;
        c.index = icv;
    }
    return c;
}

struct RawName {
    QString text;
    int localSheet = -1;
    bool hidden = false;
    QByteArray rgce, extra;
};

const char *const kBuiltinNames[] = {"Consolidate_Area", "Auto_Open", "Auto_Close", "Extract", "Database", "Criteria", "Print_Area", "Print_Titles",
                                     "Recorder", "Data_Form", "Auto_Activate", "Auto_Deactivate", "Sheet_Title", "_FilterDatabase"};

} // namespace

std::vector<ExternalLinkInfo> XlsBook::links() const
{
    std::vector<ExternalLinkInfo> out;
    for (const XlsSupBook &b : m_cx.supbooks)
        if (b.kind == XlsSupBook::Kind::External) out.push_back({b.url, b.sheets});
    return out;
}

bool startsCompoundFile(const QByteArray &head) { return head.size() >= 8 && head.startsWith(QByteArray::fromHex("D0CF11E0A1B11AE1")); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the globals

class XlsGlobals {
public:
    XlsGlobals(const QByteArray &stream, const Limits &limits) : m_d(stream), m_lim(limits) {}

    std::shared_ptr<const XlsBook> run(bool hasMacros, WorkbookInfo *info, SharedStrings *shared, Styles *styles, QString *error)
    {
        auto fail = [&](const QString &why) -> std::shared_ptr<const XlsBook> {
            if (error) *error = why;
            return nullptr;
        };
        Scanner sc(m_d, 0);
        Rec r;
        if (!sc.next(&r)) return fail(QCoreApplication::translate("Sheet", "The file has no workbook in it."));
        bool single = false;   // BIFF3 and BIFF4 write a workbook of one sheet as one stream: its globals and its cells together
        if (!isBof(r.id)) return fail(QCoreApplication::translate("Sheet", "The file has no workbook in it."));
        if (r.id == 0x0009) return fail(QCoreApplication::translate("Sheet", "This workbook is in a file format older than this program reads."));
        if (r.id == 0x0209 || r.id == 0x0409) {
            Bytes b(m_d, r.pos, r.pos + r.len);
            b.skip(2);
            if (b.u16() != 0x0010) return fail(QCoreApplication::translate("Sheet", "The file has no workbook in it."));
            m_biff = 4;
            single = true;
        } else {
            Bytes b(m_d, r.pos, r.pos + r.len);
            const quint16 vers = b.u16();
            const quint16 type = b.u16();
            if (vers >= 0x0600) m_biff = 8;
            else if (vers >= 0x0500) m_biff = 5;
            else return fail(QCoreApplication::translate("Sheet", "This workbook is in a file format older than this program reads."));
            if (type != 0x0005) return fail(QCoreApplication::translate("Sheet", "The file has no workbook in it."));
        }
        m_cx.biff = m_biff;
        if (single) {
            SheetEntry e;
            e.name = QStringLiteral("Sheet1");
            e.sheetId = 1;
            e.relId = QStringLiteral("xls");
            m_sheets.append(e);
            XlsBook::Place p;
            p.offset = 0;
            p.type = 0x10;
            m_places.append(p);
            m_cx.sheetNames << e.name;
        }
        bool done = false;
        qint64 records = 0;
        int depth = 0;   // (the records of a chart, a sheet inside the sheet, are not the workbook's)
        while (!done && sc.next(&r)) {
            if (++records > 50000000) return fail(QCoreApplication::translate("Sheet", "The workbook has more records than any real file has."));
            if (isBof(r.id)) {
                if (++depth > kMaxSubstreamDepth) return fail(QCoreApplication::translate("Sheet", "A sheet is nested more deeply than any real file's."));
                continue;
            }
            if (depth > 0) {
                if (r.id == kEof) --depth;
                continue;
            }
            switch (r.id) {
            case kEof: done = true; break;
            case kFilePass: return fail(QCoreApplication::translate("Sheet", "This file is protected with a password, and it was not opened with one."));
            case kCodepage: {
                Bytes b(m_d, r.pos, r.pos + r.len);
                m_codepage = b.u16();
                break;
            }
            case kDateMode: {
                Bytes b(m_d, r.pos, r.pos + r.len);
                m_date1904 = b.u16() == 1;
                break;
            }
            case kCalcMode: {
                Bytes b(m_d, r.pos, r.pos + r.len);
                const quint16 m = b.u16();
                m_calcMode = m == 0 ? CalcMode::Manual : m == 0xFFFF ? CalcMode::AutoNoTable : CalcMode::Auto;
                break;
            }
            case kUncalced: m_uncalced = true; break;
            case kCodeName:
                if (m_biff >= 8 && m_codeName.isEmpty()) {
                    Bytes b(m_d, r.pos, r.pos + r.len);
                    const QString name = readString(b, 2);
                    if (!b.bad() && isCodeName(name)) m_codeName = name;
                }
                break;
            case kIterations: {
                Bytes b(m_d, r.pos, r.pos + r.len);
                m_iterateCount = std::clamp<int>(b.u16(), 1, 32767);
                break;
            }
            case kDelta:
                if (r.len >= 8) {
                    Bytes b(m_d, r.pos, r.pos + r.len);
                    const double v = b.f64();
                    if (v >= 0 && v < 1e300) m_iterateDelta = v;
                }
                break;
            case kSaveRecalc: {
                Bytes b(m_d, r.pos, r.pos + r.len);
                m_calcOnSave = b.u16() != 0;
                break;
            }
            case kIteration: {
                Bytes b(m_d, r.pos, r.pos + r.len);
                m_iterate = b.u16() == 1;
                break;
            }
            case kFont:
            case kFont4:
                if ((r.id == kFont4) == (m_biff >= 5)) break;
                if (!readFont(r)) return fail(QCoreApplication::translate("Sheet", "The workbook has more fonts than any real file has."));
                break;
            case kFormat:
            case kFormat3:
                if (r.id == kFormat3 && m_biff >= 5) break;
                if (!readFormat(r)) return fail(QCoreApplication::translate("Sheet", "The workbook has more number formats than any real file has."));
                break;
            case kXf:
            case kXf3:
            case kXf4:
                if ((r.id == kXf) != (m_biff >= 5)) break;
                if (!readXf(r)) return fail(QCoreApplication::translate("Sheet", "The workbook has more cell formats than any real file has."));
                break;
            case kPalette: readPalette(r); break;
            case kStyle:
                if (!readStyle(r)) return fail(QCoreApplication::translate("Sheet", "The workbook has more styles than any real file has."));
                break;
            case kBoundSheet:
                if (!readBoundSheet(r)) return fail(QCoreApplication::translate("Sheet", "The workbook has more sheets than any real file has."));
                break;
            case kSst: {
                const Logical lg = joined(m_d, sc, r, true);
                if (!readSst(lg)) return fail(QCoreApplication::translate("Sheet", "The workbook has more strings than any real file has."));
                break;
            }
            case kSupBook: {
                const Logical lg = joined(m_d, sc, r, true);
                readSupBook(lg);
                break;
            }
            case kExternSheet: {
                const Logical lg = joined(m_d, sc, r, true);
                readExternSheet(lg);
                break;
            }
            case kExternName: {
                const Logical lg = joined(m_d, sc, r, true);
                readExternName(lg);
                break;
            }
            case kName: {
                const Logical lg = joined(m_d, sc, r, true);
                if (!readName(lg)) return fail(QCoreApplication::translate("Sheet", "The workbook has more names than any real file has."));
                break;
            }
            case kWindow1: {
                if (m_haveWindow) break;
                m_haveWindow = true;
                Bytes b(m_d, r.pos, r.pos + r.len);
                b.skip(10);
                m_activeTab = b.u16();
                m_firstTab = b.u16();
                break;
            }
            case kMsoDrawingGroup:
                // (a group that stores no pictures is only the numbering of the shapes of notes)
                {
                    Logical group = joined(m_d, sc, r, true);   // (the store of pictures may lie in a record that continues it)
                    // (a group that fills a record to its largest size may go on in a record of its own kind, with the records that continue that one)
                    Rec more;
                    while (group.data.size() - (group.ends.size() > 1 ? group.ends[group.ends.size() - 2] : 0) == kMaxRecordLength && sc.peek(&more) && more.id == kMsoDrawingGroup) {
                        sc.next(&more);
                        const Logical rest = joined(m_d, sc, more, true);
                        const qsizetype before = group.data.size();
                        group.data += rest.data;
                        for (qsizetype end : rest.ends) group.ends << before + end;
                    }
                    m_groupDefaults = xlsDrawingDefaults(group.data);
                    if (holdsPictureStore(group.data, 0, group.data.size())) {
                        m_drawings = true;
                        m_store = XlsPictureStore(group.data);
                    }
                }
                break;
            default: break;
            }
        }
        if (m_sheets.isEmpty()) return fail(QCoreApplication::translate("Sheet", "The workbook has no sheets."));
        // each sheet's data: where it begins, and where it ends (so that no two share any)
        if (!placeSheets()) return fail(m_placeProblem);
        return finish(hasMacros, info, shared, styles);
    }

private:
    const QByteArray &m_d;
    const Limits &m_lim;
    int m_biff = 8;
    int m_codepage = 1252;
    bool m_date1904 = false;
    QString m_codeName;   // the workbook's name in a macro project
    bool m_uncalced = false;
    bool m_sheetCalcSeen = false, m_sheetIterSeen = false;
    bool m_sheetRoundsSeen[3] = {false, false, false};
    CalcMode m_calcMode = CalcMode::Auto;
    bool m_iterate = false;
    int m_iterateCount = 100;
    double m_iterateDelta = 0.001;
    bool m_calcOnSave = true;
    bool m_haveWindow = false;
    int m_activeTab = 0, m_firstTab = 0;
    bool m_drawings = false;
    XlsContext m_cx;
    QVector<FontSpec> m_fonts;
    QHash<int, QString> m_formats;
    qint64 m_formatChars = 0;
    int m_formatsSeen = 0;
    QVector<RawXf> m_xfs;
    QVector<RawStyle> m_styleRecs;
    QVector<quint32> m_palette;   // from place 8
    SharedStrings m_sst;
    QHash<qint32, RawRuns> m_sstRuns;   // the runs of formatting of the strings that have any, as the file gives them (settled once all the fonts are read)
    qint64 m_runCount = 0;
    QVector<SheetEntry> m_sheets;
    QVector<XlsBook::Place> m_places;
    QVector<RawName> m_rawNames;
    qint64 m_nameChars = 0;
    int m_externals = 0;
    QString m_placeProblem;
    bool m_charts = false, m_chartParts = false, m_chartSurface = false, m_pivots = false, m_comments = false;
    bool m_drawingsInSheets = false;
    // The drawn objects of the worksheets that are told apart (xlsdrawing.h): the pictures' shapes of each sheet (read at the open, with the store's pictures, so that what is over a limit or
    // cannot be read is told as the workbook opens), and how many objects of each other kind the whole workbook has.
    XlsPictureStore m_store;
    QVector<QVector<XlsPictureShape>> m_pictureShapes;   // by the sheet's place
    qint64 m_objectCounts[8] = {0, 0, 0, 0, 0, 0, 0, 0};   // by XlsObjectKind
    qint64 m_picturesPastLimit = 0, m_picturesWithLinks = 0, m_picturesKept = 0;
    QSet<quint32> m_oleKeys;   // the storages the pictures named so far (an object is made of a storage once)
    qint64 m_oleOther = 0;     // the objects of the kinds that are only told (links, controls, data in the controls stream)
    // The text boxes (xlsdrawing.h): by the sheet's place; each is counted against the limits before its shape is kept or its words are made into text.
    QVector<QVector<XlsTextBox>> m_textBoxes;
    QVector<qint64> m_boxChars;           // by the sheet's place: the characters its boxes hold
    QVector<int> m_objectSeq;             // by the sheet's place: the number the next drawn object (picture or text box) is given
    QByteArray m_groupDefaults;           // the drawing group's default properties
    qint64 m_boxesKept = 0, m_boxCharsKept = 0, m_boxShapeBytes = 0, m_boxRuns = 0, m_boxCharsDecoded = 0, m_boxParagraphs = 0, m_boxesInGroups = 0, m_boxesOlderForm = 0;
    qint64 m_boxesPastLimit = 0, m_boxesUnreadable = 0;
    // The records of the charts in the sheets, read in finish() when the names and the list of sheets are known.
    struct ChartSpan {
        int sheet = 0;
        qsizetype from = 0, to = 0;
        XlsAnchor anchor;
    };
    QVector<ChartSpan> m_chartSpans;

    QString text(const char *p, int n) const { return xlsBytesToText(m_codepage, p, n); }

    // The old form has 256 columns, so "MU1" or "ZR2" may be a name there; in the sheets of the new form (and so here) it is a cell. The program that opens such a workbook puts an
    // underscore in front of a name that reads as a cell (A1 or R1C1 style) so that no formula that uses the name is changed into one that uses the cell.
    static QString nameAsTheNewFormHasIt(const QString &name)
    {
        quint32 row, col;
        bool cell = parseCellRef(name, &row, &col) && !name.contains(QLatin1Char('$'));
        if (!cell && !name.isEmpty() && (name[0] == QLatin1Char('R') || name[0] == QLatin1Char('r'))) {
            // R, R1, RC, R1C1: a row, a column, or both, by number
            int i = 1;
            while (i < name.size() && name[i].isDigit()) ++i;
            if (i == name.size()) cell = true;
            else if (name[i] == QLatin1Char('C') || name[i] == QLatin1Char('c')) {
                ++i;
                while (i < name.size() && name[i].isDigit()) ++i;
                cell = i == name.size();
            }
        } else if (!cell && name.size() >= 1 && (name[0] == QLatin1Char('C') || name[0] == QLatin1Char('c'))) {
            int i = 1;
            while (i < name.size() && name[i].isDigit()) ++i;
            cell = i == name.size();
        }
        return cell ? QLatin1Char('_') + name : name;
    }

    // A string of BIFF8 (a count of one or two bytes, then a byte that says one byte or two for each character) or of BIFF5 (a count and the bytes).
    QString readString(Bytes &b, int countBytes)
    {
        const int n = countBytes == 1 ? b.u8() : b.u16();
        if (m_biff >= 8) {
            const quint8 flags = b.u8();
            const bool high = flags & 1;
            if (flags & 8) b.skip(2);    // runs of rich text
            if (flags & 4) b.skip(4);    // phonetic data
            const char *p = b.take(qint64(n) * (high ? 2 : 1));
            if (!p) return QString();
            QString s = high ? QString::fromUtf16(reinterpret_cast<const char16_t *>(p), n) : QString::fromLatin1(p, n);
            return s;
        }
        const char *p = b.take(n);
        return p ? text(p, n) : QString();
    }

    bool readFont(const Rec &r)
    {
        if (m_fonts.size() >= m_lim.fonts) return false;
        Bytes b(m_d, r.pos, r.pos + r.len);
        FontSpec f;
        if (m_biff < 5) {
            // BIFF3 and BIFF4: the height, the flags (bold, italic, underline, struck out), the color, and the name
            const quint16 h = b.u16();
            const quint16 flags = b.u16();
            const quint16 color = b.u16();
            const int n = b.u8();
            const char *p = b.take(n);
            f.name = p ? text(p, n).left(kMaxFontNameChars) : QString();
            f.size = h / 20.0;
            f.bold = flags & 0x01;
            f.italic = flags & 0x02;
            f.underline = (flags & 0x04) ? Underline::Single : Underline::None;
            f.strike = flags & 0x08;
            f.color = indexedColor(color);
            m_fonts.append(f);
            return true;
        }
        const quint16 height = b.u16();
        const quint16 grbit = b.u16();
        const quint16 icv = b.u16();
        const quint16 weight = b.u16();
        const quint16 escapement = b.u16();
        const quint8 underline = b.u8();
        b.skip(3);   // family, character set, reserved
        const int n = b.u8();
        if (b.bad()) {
            m_fonts.append(f);
            return true;
        }
        QString name;
        if (m_biff >= 8) {
            const quint8 flags = b.u8();
            const bool high = flags & 1;
            const char *p = b.take(qint64(n) * (high ? 2 : 1));
            if (p) name = high ? QString::fromUtf16(reinterpret_cast<const char16_t *>(p), n) : QString::fromLatin1(p, n);
        } else {
            const char *p = b.take(n);
            if (p) name = text(p, n);
        }
        f.name = name.left(kMaxFontNameChars);
        f.size = height / 20.0;
        f.bold = weight >= 700;
        f.italic = grbit & 0x02;
        f.strike = grbit & 0x08;
        f.underline = underline == 1 ? Underline::Single : underline == 2 ? Underline::Double : underline == 0x21 ? Underline::SingleAccounting
            : underline == 0x22 ? Underline::DoubleAccounting : Underline::None;
        f.vertAlign = escapement == 1 ? 1 : escapement == 2 ? 2 : 0;
        f.color = indexedColor(icv);
        m_fonts.append(f);
        return true;
    }

    bool readFormat(const Rec &r)
    {
        if (m_formats.size() >= m_lim.numFmts) return false;
        Bytes b(m_d, r.pos, r.pos + r.len);
        // (BIFF3 and BIFF4 give no number: the formats come in order, from 0)
        int id;
        if (m_biff < 5) {
            id = m_formatsSeen++;
            if (r.id == kFormat) b.skip(2);   // (BIFF4's record has two bytes more than BIFF3's, before the text)
        } else {
            id = b.u16();
        }
        QString code = readString(b, m_biff >= 8 ? 2 : 1);
        if (b.bad() && code.isEmpty()) return true;
        if (code.size() > 4096) code.truncate(4096);
        m_formatChars += code.size();
        if (m_formatChars > m_lim.numFmtChars) return false;
        m_formats.insert(id, code);
        return true;
    }

    bool readXf(const Rec &r)
    {
        if (m_xfs.size() >= m_lim.cellXfs) return false;
        Bytes b(m_d, r.pos, r.pos + r.len);
        RawXf x;
        if (m_biff < 5) {
            // BIFF3 and BIFF4 (12 bytes): a byte each for the font and the format, the type and protection, the alignment (its place of the vertical part is BIFF4's), the fill with
            // colors of five bits, and the borders. Colors 24 and 25 are the automatic ones.
            x.font = b.u8();
            x.format = b.u8();
            const quint16 type = b.u16();
            x.style = type & 4;
            x.locked = type & 1;
            x.parent = type >> 4;
            const quint8 align = b.u8();
            b.skip(1);
            const quint16 area = b.u16();
            const quint32 border = b.u32();
            auto color = [](int c) -> quint16 { return c >= 24 ? quint16(64 + (c - 24)) : quint16(c); };
            x.halign = align & 7;
            x.wrap = align & 8;
            static const quint8 vertical[] = {0, 1, 2, 3};
            x.valign = vertical[(align >> 4) & 3];
            x.pattern = area & 0x3F;
            x.fore = color((area >> 6) & 0x1F);
            x.back = color((area >> 11) & 0x1F);
            x.top = border & 7;
            x.colorTop = color((border >> 3) & 0x1F);
            x.left = (border >> 8) & 7;
            x.colorLeft = color((border >> 11) & 0x1F);
            x.bottom = (border >> 16) & 7;
            x.colorBottom = color((border >> 19) & 0x1F);
            x.right = (border >> 24) & 7;
            x.colorRight = color((border >> 27) & 0x1F);
            m_xfs.append(x);
            return true;
        }
        x.font = b.u16();
        x.format = b.u16();
        const quint16 type = b.u16();
        x.style = type & 4;
        x.locked = type & 1;
        x.parent = type >> 4;
        if (m_biff >= 8) {
            const quint8 align = b.u8();
            x.rotation = b.u8();
            const quint8 indent = b.u8();
            b.skip(1);   // which attributes differ from the style's
            const quint16 borders = b.u16();
            const quint16 colors = b.u16();
            const quint32 more = b.u32();
            const quint16 fill = b.u16();
            x.halign = align & 7;
            x.wrap = align & 8;
            x.valign = (align >> 4) & 7;
            x.indent = indent & 15;
            x.shrink = indent & 16;
            x.left = borders & 15;
            x.right = (borders >> 4) & 15;
            x.top = (borders >> 8) & 15;
            x.bottom = (borders >> 12) & 15;
            x.colorLeft = colors & 0x7F;
            x.colorRight = (colors >> 7) & 0x7F;
            x.diagDown = colors & 0x4000;
            x.diagUp = colors & 0x8000;
            x.colorTop = more & 0x7F;
            x.colorBottom = (more >> 7) & 0x7F;
            x.colorDiagonal = (more >> 14) & 0x7F;
            x.diagonal = (more >> 21) & 15;
            x.pattern = (more >> 26) & 0x3F;
            x.fore = fill & 0x7F;
            x.back = (fill >> 7) & 0x7F;
        } else {
            const quint8 align = b.u8();
            const quint8 orient = b.u8();
            const quint32 area = b.u32();
            const quint32 border = b.u32();
            x.halign = align & 7;
            x.wrap = align & 8;
            x.valign = (align >> 4) & 7;
            const int o = orient & 3;
            x.rotation = o == 1 ? 255 : o == 2 ? 90 : o == 3 ? 180 : 0;
            // (the colors are 7 bits, as in BIFF8; the bottom border is with the fill)
            x.fore = area & 0x7F;
            x.back = (area >> 7) & 0x7F;
            x.pattern = (area >> 16) & 0x3F;
            x.bottom = (area >> 22) & 7;
            x.colorBottom = (area >> 25) & 0x7F;
            x.top = border & 7;
            x.left = (border >> 3) & 7;
            x.right = (border >> 6) & 7;
            x.colorTop = (border >> 9) & 0x7F;
            x.colorLeft = (border >> 16) & 0x7F;
            x.colorRight = (border >> 23) & 0x7F;
        }
        m_xfs.append(x);
        return true;
    }

    bool readStyle(const Rec &r)
    {
        if (m_styleRecs.size() >= m_lim.cellXfs) return false;
        Bytes b(m_d, r.pos, r.pos + r.len);
        RawStyle st;
        const quint16 first = b.u16();
        st.xf = first & 0x0FFF;
        if (first & 0x8000) {
            st.builtin = b.u8();
            st.level = b.u8();
        } else {
            st.name = readString(b, m_biff >= 8 ? 2 : 1).left(kMaxFontNameChars);
        }
        if (!b.bad() || !st.name.isEmpty()) m_styleRecs.append(st);
        return true;
    }

    void readPalette(const Rec &r)
    {
        Bytes b(m_d, r.pos, r.pos + r.len);
        const int n = b.u16();
        m_palette.clear();
        for (int i = 0; i < n && i < 56 && b.left() >= 4; ++i) {
            const quint8 red = b.u8(), green = b.u8(), blue = b.u8();
            b.skip(1);
            m_palette.append((quint32(red) << 16) | (quint32(green) << 8) | blue);
        }
    }

    bool readBoundSheet(const Rec &r)
    {
        if (m_sheets.size() >= m_lim.sheets) return false;
        Bytes b(m_d, r.pos, r.pos + r.len);
        const quint32 offset = b.u32();
        SheetEntry e;
        int type;
        if (m_biff >= 8) {
            const quint8 state = b.u8();
            type = b.u8();
            e.state = state == 1 ? SheetState::Hidden : state == 2 ? SheetState::VeryHidden : SheetState::Visible;
            e.name = readString(b, 1);
        } else {
            const quint16 grbit = b.u16();
            type = grbit >> 8;
            const quint8 state = grbit & 0xFF;
            e.state = state == 1 ? SheetState::Hidden : state == 2 ? SheetState::VeryHidden : SheetState::Visible;
            e.name = readString(b, 1);
        }
        e.name = e.name.left(kMaxSheetNameChars);
        e.sheetId = int(m_sheets.size()) + 1;
        e.relId = QStringLiteral("xls");
        e.kind = type == 2 ? SheetKind::Chartsheet : type == 1 ? SheetKind::Macrosheet : type == 6 ? SheetKind::Macrosheet : SheetKind::Worksheet;
        if (type == 6) e.state = SheetState::VeryHidden;   // a module of macros is listed with the sheets and is not one
        m_sheets.append(e);
        XlsBook::Place p;
        p.offset = qsizetype(offset);
        p.type = type == 0 ? 0x10 : type == 1 ? 0x40 : type == 2 ? 0x20 : 0x06;
        m_places.append(p);
        m_cx.sheetNames << e.name;
        return true;
    }

    bool readSst(const Logical &lg)
    {
        Chars c(lg, 0);
        c.u32();   // the total of references
        const quint32 unique = c.u32();
        while (c.left() >= 3 && m_sst.strings.size() < qsizetype(unique)) {
            if (m_sst.strings.size() >= m_lim.sharedStrings) return false;
            const int n = c.u16();
            const quint8 flags = c.u8();
            const bool high = flags & 1;
            const int runs = (flags & 8) ? c.u16() : 0;
            const quint32 ext = (flags & 4) ? c.u32() : 0;
            QString s = c.chars(n, high);
            if (!c.ok()) {
                // (damaged: what came before stays)
                break;
            }
            // the runs of formatting: where each begins and its font (the strings are kept without them past the bound)
            if (runs > 0 && m_runCount + runs <= m_lim.richRuns && c.left() >= qsizetype(runs) * 4) {
                RawRuns list;
                list.reserve(runs);
                for (int k = 0; k < runs; ++k) {
                    const quint32 at = c.u16();
                    const quint32 font = c.u16();
                    list.append({at, font});
                }
                m_runCount += runs;
                m_sstRuns.insert(qint32(m_sst.strings.size()), list);
            } else {
                c.skip(qint64(runs) * 4);
            }
            c.skip(ext);
            m_sst.chars += s.size();
            if (m_sst.chars > m_lim.sharedStringChars) return false;
            m_sst.strings.append(s);
        }
        return true;
    }

    void readSupBook(const Logical &lg)
    {
        Chars b(lg, 0);
        XlsSupBook sb;
        if (m_biff < 8) return;
        const int sheets = b.u16();
        const int cch = b.u16();
        if (cch == 0x0401) {
            sb.kind = XlsSupBook::Kind::Internal;
        } else if (cch == 0x3A01) {
            sb.kind = XlsSupBook::Kind::AddIn;
        } else {
            sb.kind = XlsSupBook::Kind::External;
            // (the address and the names of the sheets are strings that may go on in the next record: the format puts the byte of flags at the start of the rest)
            const quint8 flags = b.u8();
            const QString address = b.chars(cch, flags & 1);
            // (a single space marks a book that is not used, a single NUL one of the same sheet: neither is another workbook, so neither is counted as one: section 2.4.271)
            if (cch == 1 && b.ok() && (address[0] == QLatin1Char(' ') || address[0].unicode() == 0)) sb.kind = address[0].unicode() == 0 ? XlsSupBook::Kind::Internal : XlsSupBook::Kind::Unused;
            else if (b.ok()) sb.url = xlsDecodeLinkAddress(address);
            for (int i = 0; i < sheets && b.ok(); ++i) {
                const int n = b.u16();
                const quint8 f = b.u8();
                const QString name = b.chars(n, f & 1);
                if (!b.ok()) break;
                sb.sheets << name;
            }
            if (sb.kind == XlsSupBook::Kind::External) sb.ordinal = ++m_externals;
        }
        m_cx.supbooks.append(sb);
    }

    void readExternSheet(const Logical &lg)
    {
        Bytes b(lg.data, 0, lg.data.size());
        if (m_biff >= 8) {
            const int n = b.u16();
            for (int i = 0; i < n && b.left() >= 6; ++i) {
                XlsXti x;
                x.supbook = b.u16();
                const quint16 first = b.u16(), last = b.u16();
                x.first = first == 0xFFFF ? -1 : first == 0xFFFE ? -2 : first;
                x.last = last == 0xFFFF ? -1 : last == 0xFFFE ? -2 : last;
                m_cx.xti.append(x);
            }
        } else {
            const int n = b.u8();
            const char *p = b.take(n);
            m_cx.externSheet5.append(p ? QByteArray(p, n) : QByteArray());
        }
    }

    void readExternName(const Logical &lg)
    {
        Bytes b(lg.data, 0, lg.data.size());
        b.skip(6);
        const QString name = readString(b, 1);
        if (m_biff < 8) {
            m_cx.externNames5 << name;
            return;
        }
        if (m_cx.supbooks.isEmpty()) return;
        m_cx.supbooks.last().names << name;
    }

    bool readName(const Logical &lg)
    {
        if (m_rawNames.size() >= m_lim.definedNames) return false;
        Bytes b(lg.data, 0, lg.data.size());
        const quint16 grbit = b.u16();
        b.skip(1);   // keyboard shortcut
        const int cch = b.u8();
        const int cce = b.u16();
        b.skip(2);   // the sheet of an external name
        const int itab = b.u16();
        b.skip(4);   // lengths of the menu text, description, help topic, and status text
        RawName n;
        QString name;
        if (m_biff >= 8) {
            const quint8 flags = b.u8();
            const bool high = flags & 1;
            const char *p = b.take(qint64(cch) * (high ? 2 : 1));
            if (p) name = high ? QString::fromUtf16(reinterpret_cast<const char16_t *>(p), cch) : QString::fromLatin1(p, cch);
        } else {
            const char *p = b.take(cch);
            if (p) name = text(p, cch);
        }
        if (grbit & 0x20) {
            const int code = name.isEmpty() ? -1 : name[0].unicode();
            name = QStringLiteral("_xlnm.") + (code >= 0 && code < int(sizeof(kBuiltinNames) / sizeof(kBuiltinNames[0])) ? QString::fromLatin1(kBuiltinNames[code]) : QStringLiteral("Name") + QString::number(code));
        }
        n.text = name;
        n.localSheet = itab > 0 ? itab - 1 : -1;
        n.hidden = grbit & 1;
        if (!b.bad() && cce >= 0 && b.left() >= cce) {
            n.rgce = lg.data.mid(b.at(), cce);
            n.extra = lg.data.mid(b.at() + cce);
        }
        m_nameChars += name.size() + 100;
        if (m_nameChars > m_lim.definedNameChars) return false;
        m_rawNames.append(n);
        return true;
    }

    // A chart's records are kept for finish(); past the limit the chart is not read.
    void addChartSpan(int sheet, qsizetype from, qsizetype to, const XlsAnchor &anchor)
    {
        if (m_chartSpans.size() >= kMaxXlsCharts || to < from) {
            m_charts = true;
            return;
        }
        m_chartSpans.append(ChartSpan{sheet, from, to, anchor});
    }

    // Where each sheet's data ends, and the features in it that are not read; no two sheets may share a record.
    bool placeSheets()
    {
        struct Span {
            qsizetype begin, end;
        };
        QVector<Span> spans;
        qint64 budget = qint64(m_d.size()) * 2 + (1 << 20);
        for (int i = 0; i < m_places.size(); ++i) {
            const XlsBook::Place &p = m_places[i];
            if (p.offset < 0 || p.offset + 4 > m_d.size()) {
                continue;
            }
            Scanner sc(m_d, p.offset);
            Rec r;
            if (!sc.next(&r) || !isBof(r.id)) continue;
            int depth = 0;
            bool nestedChart = false;
            bool ended = false;
            const qsizetype bodyStart = sc.offset();
            qsizetype last = sc.offset();
            // the drawing record before an object gives its place; the substream of a chart follows the record of the chart object
            XlsAnchor lastAnchor, chartAnchor;
            bool haveAnchor = false, pendingDrawing = false, afterNote = false, afterObject = false;
            XlsShape lastShape;
            QByteArray lastShapeBytes;   // the container of that shape (what a text box is read from), if it is small enough to keep
            bool lastShapeTooBig = false;
            int openBox = -1;            // the text box the words that follow are for
            qint64 dropDowns = 0;
            bool autoFilter = false;
            qsizetype chartFrom = -1;
            m_pictureShapes.resize(m_places.size());
            m_textBoxes.resize(m_places.size());
            m_boxChars.resize(m_places.size());
            m_objectSeq.resize(m_places.size());
            while (sc.next(&r)) {
                budget -= 4 + r.len;
                if (budget < 0) {
                    m_placeProblem = QCoreApplication::translate("Sheet", "The workbook's sheets share data, which no real file's do.");
                    return false;
                }
                last = sc.offset();
                if (isBof(r.id)) {
                    if (++depth > kMaxSubstreamDepth) {
                        m_placeProblem = QCoreApplication::translate("Sheet", "A sheet is nested more deeply than any real file's.");
                        return false;
                    }
                    Bytes b(m_d, r.pos + 2, r.pos + r.len);
                    const bool chartType = b.u16() == 0x0020;
                    if (chartType) nestedChart = true;
                    if (depth == 1 && chartType && m_biff >= 8) {
                        chartFrom = sc.offset();
                        chartAnchor = haveAnchor ? lastAnchor : XlsAnchor{0, 0, 8, 15, 0, 0, 0, 0, false};
                        haveAnchor = false;
                    }
                    continue;
                }
                if (r.id == kEof) {
                    if (depth == 0) {
                        ended = true;
                        if (p.type == 0x20 && m_biff >= 8) addChartSpan(i, bodyStart, r.pos - 4, XlsAnchor{0, 0, 0, 0, 0, 0, 0, 0, true});
                        break;
                    }
                    --depth;
                    if (depth == 0 && chartFrom >= 0) {
                        addChartSpan(i, chartFrom, r.pos - 4, chartAnchor);
                        chartFrom = -1;
                    }
                    continue;
                }
                // (a drawing record may be written as a record that continues, after an object: the next shape's, when it begins as a shape's does)
                // (after an object, and after the words of a box (the records that continue its text record), the next shape's drawing may be written as one more record that continues)
                const bool followsObject = afterObject;
                afterObject = r.id == kObj || r.id == kTxo || (afterObject && r.id == kContinue);
                const bool drawingContinuing = r.id == kContinue && followsObject && depth == 0 && m_biff >= 8 && startsADrawing(m_d, r);
                switch (drawingContinuing ? quint16(kMsoDrawing) : r.id) {
                case kMsoDrawing:
                    if (depth > 0) {
                        m_drawingsInSheets = true;
                        break;
                    }
                    if (afterNote) {
                        afterNote = false;
                        // (the text box of a note, which is not a drawing of its own: the record after the object, if it is one; a file without it goes on to the next drawing)
                        if (r.len >= 4 && quint8(m_d[r.pos + 2]) == 0x0D && quint8(m_d[r.pos + 3]) == 0xF0) break;
                    }
                    {
                        const Logical drawing = joined(m_d, sc, r, true);   // (an anchor may lie in a record that continues it)
                        const XlsShape shape = m_biff >= 8 ? readXlsShape(drawing.data) : XlsShape();
                        // (a record with no shape in it holds the words of the box before it, or nothing: it is not the drawing of an object)
                        if (m_biff >= 8 && !shape.found) break;
                        // (the root that every sheet's drawing begins with is no object either: a sheet may have it with nothing drawn after it)
                        if (m_biff >= 8 && (shape.flags & kXlsRootShape)) break;
                        if (pendingDrawing) m_drawingsInSheets = true;
                        pendingDrawing = true;
                        lastShape = shape;
                        lastShapeBytes.clear();
                        lastShapeTooBig = shape.found && shape.containerLength > kMaxXlsTextBoxShapeBytes;
                        if (shape.found && !lastShapeTooBig) lastShapeBytes = drawing.data.mid(shape.containerAt, shape.containerLength);
                        XlsAnchor a;
                        if (readXlsAnchor(drawing.data, 0, drawing.data.size(), &a)) {
                            lastAnchor = a;
                            haveAnchor = true;
                        }
                    }
                    break;
                case kObj: {
                    bool typed = false;
                    quint16 objectType = 0;
                    openBox = -1;
                    if (depth == 0 && m_biff >= 8) {
                        Bytes ob(m_d, r.pos, r.pos + r.len);
                        const quint16 ft = ob.u16();
                        ob.u16();
                        objectType = ob.u16();
                        typed = !ob.bad() && ft == 0x15;
                    }
                    const bool chartObject = typed && objectType == 5, noteObject = typed && objectType == 0x19;
                    afterNote = noteObject;
                    if (!chartObject && !noteObject) {
                        haveAnchor = false;
                        if (!typed) {
                            m_drawingsInSheets = true;   // (an object of the older forms, or one of a chart's own: only said to be there)
                            // (the older form's object record: a count of objects, then the kind of the first; a text box is told by name)
                            if (depth == 0 && m_biff < 8 && r.len >= 6 && qFromLittleEndian<quint16>(m_d.constData() + r.pos + 4) == 0x06) ++m_boxesOlderForm;
                        } else {
                            const XlsObjectKind kind = xlsObjectKind(objectType);
                            if (kind == XlsObjectKind::DropDown) {
                                ++dropDowns;
                            } else if (kind == XlsObjectKind::Picture) {
                                XlsPictureShape pic;
                                const int seq = m_objectSeq[i]++;
                                // (what the object record says of where the picture's data is: a storage of the file that holds an embedded object, or a link or control, which are only counted to be told)
                                quint32 oleKey = 0;
                                QString oleClass;
                                const XlsOleKind oleKind = xlsObjectOle(m_d, r.pos, r.len, &oleKey, &oleClass);
                                if (oleKind == XlsOleKind::Other) ++m_oleOther;
                                if (!pendingDrawing || !pictureOfShape(lastShape, &pic)) {
                                    ++m_objectCounts[int(XlsObjectKind::Picture)];
                                } else if (m_pictureShapes[i].size() + m_textBoxes[i].size() >= kMaxXlsPicturesPerSheet || m_picturesKept + m_boxesKept >= kMaxXlsPicturesPerBook) {
                                    ++m_picturesPastLimit;
                                } else {
                                    pic.seq = seq;
                                    // (the first picture that names a storage is the object's; at most as many as the object core holds)
                                    if (oleKind == XlsOleKind::Embedded && m_oleKeys.size() < jp::office::ole::limits().objects && !m_oleKeys.contains(oleKey)) {
                                        pic.ole = true;
                                        pic.oleKey = oleKey;
                                        pic.oleClass = oleClass;
                                        m_oleKeys.insert(oleKey);
                                    }
                                    m_pictureShapes[i].append(pic);
                                    ++m_picturesKept;
                                }
                            } else if (kind == XlsObjectKind::TextBox || kind == XlsObjectKind::Shape || kind == XlsObjectKind::Line) {
                                // (the words come in the records after the object; the shape is kept as it is, and read when the sheet is shown. A shape or a line is kept as a text box is: its
                                // words, if it has a text record, are the box's; what is left out is told under its own kind, a text box's under the text boxes)
                                const bool plain = kind == XlsObjectKind::TextBox;
                                const int seq = m_objectSeq[i]++;
                                if (pendingDrawing && lastShape.found && !lastShape.haveAnchor && lastShape.childAnchor) {
                                    ++(plain ? m_boxesInGroups : m_objectCounts[int(kind)]);   // (a box in a group has the group's coordinates and no place of its own that is read here)
                                } else if (!pendingDrawing || !lastShape.found || !lastShape.haveAnchor) {
                                    ++(plain ? m_boxesUnreadable : m_objectCounts[int(kind)]);
                                } else if (lastShapeTooBig || m_pictureShapes[i].size() + m_textBoxes[i].size() >= kMaxXlsTextBoxesPerSheet || m_picturesKept + m_boxesKept >= kMaxXlsTextBoxesPerBook
                                           || m_boxShapeBytes + lastShapeBytes.size() > kMaxXlsTextBoxShapeBytesPerBook) {
                                    ++(plain ? m_boxesPastLimit : m_objectCounts[int(kind)]);
                                } else {
                                    XlsTextBox box;
                                    box.kind = kind;
                                    box.anchor = lastShape.anchor;
                                    box.shape = plain ? xlsClosedShape(lastShapeBytes) : lastShapeBytes;
                                    box.seq = seq;
                                    m_boxShapeBytes += box.shape.size();
                                    ++m_boxesKept;
                                    m_textBoxes[i].append(box);
                                    openBox = int(m_textBoxes[i].size()) - 1;
                                }
                            } else {
                                ++m_objectCounts[int(kind)];
                            }
                        }
                    }
                    pendingDrawing = false;
                    break;
                }
                case kTxo:
                    if (depth == 0 && m_biff >= 8 && openBox >= 0) {
                        // (the number of characters is checked against what is left before any of them is made into text)
                        XlsTextBox &box = m_textBoxes[i][openBox];
                        const qint64 allowedChars = std::min(kMaxXlsTextCharsPerSheet - m_boxChars[i], kMaxXlsTextCharsPerBook - m_boxCharsKept);
                        const int allowedRuns = int(std::min<qint64>(kMaxXlsTextRunsPerBox, kMaxXlsTextRunsPerBook - m_boxRuns));
                        const qsizetype before = sc.offset();
                        const TxoText t = readTxo(m_d, sc, r, allowedChars, 65535, allowedRuns, [this](const char *p, int n) { return text(p, n); });
                        budget -= qint64(sc.offset() - before);
                        last = sc.offset();
                        // (the line ends make paragraphs, each its own element of the drawing: counted before the box's story is built, as the characters are before they are made into text)
                        const qint64 paragraphs = t.read && !t.tooLong ? xlsParagraphsOf(t.words) : 0;
                        const bool tooManyParagraphs = paragraphs > std::min(kMaxXlsTextParagraphsPerBox, kMaxXlsTextParagraphsPerBook - m_boxParagraphs);
                        if (!t.read || t.tooLong || tooManyParagraphs) {
                            // (the box and its words are left out together)
                            const bool plain = box.kind == XlsObjectKind::TextBox;
                            m_boxShapeBytes -= box.shape.size();
                            --m_boxesKept;
                            const XlsObjectKind kind = box.kind;
                            m_textBoxes[i].removeLast();
                            if (plain) ++(t.read ? m_boxesPastLimit : m_boxesUnreadable);
                            else ++m_objectCounts[int(kind)];
                        } else {
                            if (box.kind != XlsObjectKind::TextBox) {
                                // (a shape that has words has the end of them in its container, as a text box's has: made whole as that is)
                                m_boxShapeBytes -= box.shape.size();
                                box.shape = xlsClosedShape(box.shape);
                                m_boxShapeBytes += box.shape.size();
                            }
                            box.hasText = true;
                            box.words = t.words;
                            box.runs = t.runs;
                            box.flags = t.flags;
                            box.turn = t.turn;
                            box.cut = t.runsCut || (t.count > 0 && !t.wordsOk);
                            m_boxChars[i] += t.words.size();
                            m_boxCharsKept += t.words.size();
                            m_boxCharsDecoded += t.charsDecoded;
                            m_boxRuns += t.runs.size();
                            m_boxParagraphs += paragraphs;
                        }
                    }
                    openBox = -1;
                    break;
                case kAutoFilterInfo:
                    if (depth == 0) autoFilter = true;
                    break;
                case kNote:
                    if (m_biff < 8) m_comments = true;   // (the notes of the later form of the format are read)
                    break;
                case kSxView: m_pivots = true; break;
                case kUncalced: if (depth == 0) m_uncalced = true; break;   // (a sheet's own record, near its start)
                case kIterations:
                case kSaveRecalc:
                case kDelta:
                    if (depth == 0 && !m_sheetRoundsSeen[r.id == kIterations ? 0 : r.id == kDelta ? 1 : 2] && r.len >= 2) {
                        Bytes b(m_d, r.pos, r.pos + r.len);
                        m_sheetRoundsSeen[r.id == kIterations ? 0 : r.id == kDelta ? 1 : 2] = true;
                        if (r.id == kIterations) m_iterateCount = std::clamp<int>(b.u16(), 1, 32767);
                        else if (r.id == kSaveRecalc) m_calcOnSave = b.u16() != 0;
                        else if (r.len >= 8) {
                            const double v = b.f64();
                            if (v >= 0 && v < 1e300) m_iterateDelta = v;
                        }
                    }
                    break;
                case kCalcMode:
                case kIteration:
                    // (the settings of a workbook lie in its sheets' own records; the first sheet that has them gives them)
                    if (depth == 0 && r.len >= 2) {
                        Bytes b(m_d, r.pos, r.pos + r.len);
                        const quint16 v = b.u16();
                        if (r.id == kCalcMode && !m_sheetCalcSeen) {
                            m_sheetCalcSeen = true;
                            m_calcMode = v == 0 ? CalcMode::Manual : v == 0xFFFF ? CalcMode::AutoNoTable : CalcMode::Auto;
                        } else if (r.id == kIteration && !m_sheetIterSeen) {
                            m_sheetIterSeen = true;
                            m_iterate = v == 1;
                        }
                    }
                    break;
                default: break;
                }
            }
            if (pendingDrawing) m_drawingsInSheets = true;
            // (a drop-down on a sheet that has a filter is the filter's own button; any other is a control)
            if (dropDowns > 0 && !autoFilter) m_objectCounts[int(XlsObjectKind::FormControl)] += dropDowns;
            if ((nestedChart || p.type == 0x20) && m_biff < 8) m_charts = true;
            (void)ended;
            if (p.type != 0x06) spans.append({p.offset, last});
        }
        std::sort(spans.begin(), spans.end(), [](const Span &a, const Span &b) { return a.begin < b.begin; });
        for (int i = 1; i < spans.size(); ++i)
            if (spans[i].begin < spans[i - 1].end) {
                m_placeProblem = QCoreApplication::translate("Sheet", "Two sheets of the workbook share data, which no real file's do.");
                return false;
            }
        return true;
    }

    // Everything read becomes the workbook's model.
    std::shared_ptr<const XlsBook> finish(bool hasMacros, WorkbookInfo *info, SharedStrings *shared, Styles *styles)
    {
        // (the text of BIFF5 formulas is read long after this object is gone: what it needs is held by value)
        m_cx.bytesToText = [codepage = m_codepage](const char *p, int n) { return xlsBytesToText(codepage, p, n); };
        // the names, now that the sheets, books, and names they refer to are known
        for (RawName &n : m_rawNames) {
            n.text = nameAsTheNewFormHasIt(n.text);
            XlsNameInfo ni;
            ni.text = n.text;
            ni.localSheet = n.localSheet;
            m_cx.names.append(ni);
        }
        info->sheets = m_sheets;
        info->dateSystem = m_date1904 ? DateSystem::Date1904 : DateSystem::Date1900;
        info->codeName = m_codeName;
        info->calcMode = m_calcMode;
        info->calcUnfinished = m_uncalced;
        info->iterate = m_iterate;
        info->iterateCount = m_iterateCount;
        info->iterateDelta = m_iterateDelta;
        info->calcOnSave = m_calcOnSave;
        info->activeTab = m_activeTab < m_sheets.size() ? m_activeTab : 0;
        info->firstSheet = m_firstTab < m_sheets.size() ? m_firstTab : 0;
        info->definedNames.clear();
        qint64 refChars = 0;   // (what the names stand for, all together, is bounded as the XML form's are)
        for (const RawName &n : std::as_const(m_rawNames)) {
            DefinedName d;
            d.name = n.text;
            d.localSheet = n.localSheet < m_sheets.size() ? n.localSheet : -1;
            d.hidden = n.hidden;
            XlsFormulaOptions opts;
            opts.relative = true;
            opts.name = true;
            opts.sheet = d.localSheet;
            opts.maxChars = m_lim.formulaChars;
            opts.maxChars = std::min<qint64>(opts.maxChars, std::max<qint64>(0, m_lim.definedNameChars - refChars));
            const XlsFormulaResult res = n.rgce.isEmpty() ? XlsFormulaResult() : xlsFormulaText(m_cx, n.rgce, n.extra, opts);
            d.ref = n.rgce.isEmpty() ? QString() : res.ok() ? res.text : QStringLiteral("#REF!");
            refChars += d.ref.size();
            info->definedNames.append(d);
        }
        *shared = m_sst;
        buildStyles(styles);
        {   // the runs of formatting inside the strings, with the fonts they name (the numbers the file uses are the model's)
            QHash<quint32, quint32> ids;
            for (auto it = m_sstRuns.constBegin(); it != m_sstRuns.constEnd(); ++it) {
                const RichRuns runs = settleRuns(it.value(), shared->strings.value(it.key()).size(), styles->fonts, &shared->richFonts, &ids);
                if (!runs.isEmpty()) shared->rich.insert(it.key(), runs);
            }
        }

        auto book = std::shared_ptr<XlsBook>(new XlsBook());
        book->m_data = m_d;
        book->m_biff = m_biff;
        book->m_codepage = m_codepage;
        book->m_places = m_places;
        book->m_cx = m_cx;
        book->m_fonts = styles->fonts;
        book->m_sharedStringCount = m_sst.strings.size();
        book->m_xfCount = m_xfs.size();
        book->m_charts.resize(m_sheets.size());
        book->m_oleOther = m_oleOther;
        qint64 chartBytes = 0;
        for (const ChartSpan &span : std::as_const(m_chartSpans)) {
            if (span.sheet < 0 || span.sheet >= m_sheets.size()) continue;
            XlsChartRead cr = readXlsChart(m_d, span.from, span.to, m_cx, m_sheets[span.sheet].name);
            if (!cr.read) {
                m_charts = true;
                continue;
            }
            // (what the part will be is judged before it is made: a point costs about 40 bytes, and the total is bounded)
            qint64 points = 0;
            for (const office::ChartPlot &plot : cr.chart.plots)
                for (const office::ChartSeries &cs : plot.series) points += cs.values.size() + cs.categories.size() + cs.xValues.size() + 1;
            if (chartBytes + points * 40 > (qint64(64) << 20)) {
                m_charts = true;
                continue;
            }
            ImportedChart ic;
            if (m_date1904) cr.chart.dateSystem = DateSystem::Date1904;
            ic.part = office::writeChartPart(cr.chart, false);   // (as the file has it: no look it did not give)
            chartBytes += ic.part.size();
            if (cr.lost) m_chartParts = true;
            if (cr.surface) m_chartSurface = true;
            ic.col1 = span.anchor.col1;
            ic.row1 = span.anchor.row1;
            ic.col2 = span.anchor.col2;
            ic.row2 = span.anchor.row2;
            ic.dx1 = span.anchor.dx1;
            ic.dy1 = span.anchor.dy1;
            ic.dx2 = span.anchor.dx2;
            ic.dy2 = span.anchor.dy2;
            ic.absolute = span.anchor.absolute;
            book->m_charts[span.sheet].append(ic);
        }
        if (m_charts) book->m_skipped << QCoreApplication::translate("Sheet", "charts");
        if (m_chartParts) book->m_skipped << QCoreApplication::translate("Sheet", "parts of charts");
        book->m_surfaceCharts = m_chartSurface;   // (shown as another kind, so told on its own and not among what is left out)
        // the pictures: each store entry is decoded once however many shapes name it, and what cannot be read or is over a limit is counted
        qint64 unreadable = m_objectCounts[int(XlsObjectKind::Picture)], pastLimit = m_picturesPastLimit;
        book->m_pictures.resize(m_sheets.size());
        book->m_media.resize(m_sheets.size());
        for (int i = 0; i < m_pictureShapes.size() && i < m_sheets.size(); ++i) {
            QHash<int, int> mediaOf;   // the place in the store -> the place among the sheet's pictures
            for (const XlsPictureShape &shape : std::as_const(m_pictureShapes[i])) {
                if (shape.hasLink) ++m_picturesWithLinks;
                XlsPictureStore::Why why = XlsPictureStore::Why::Fine;
                const XlsPictureStore::Picture *picture = m_store.get(shape.store, &why);
                if (!picture) {
                    if (why == XlsPictureStore::Why::TooLarge || why == XlsPictureStore::Why::OverTotal) ++pastLimit;
                    else ++unreadable;
                    continue;
                }
                int media = mediaOf.value(shape.store, -1);
                if (media < 0) {
                    media = int(book->m_media[i].size());
                    book->m_media[i].append(*picture);
                    mediaOf.insert(shape.store, media);
                }
                book->m_pictures[i].append(XlsSheetPicture{shape, media});
            }
        }
        // the text boxes: each is made into an object once here, to know whether the drawing reader makes a box of it and what of it is not read (the sheet's own read makes it again, at its place)
        qint64 boxesPartly = 0, shapesPartly = 0, shapeXml = 0;
        book->m_textBoxes.resize(m_sheets.size());
        {
            XlsTextBoxContext &cx = book->m_boxContext;
            cx.fonts = styles->fonts;
            for (const FontSpec &f : std::as_const(cx.fonts)) cx.fontColors.append(styles->resolve(f.color, 0));
            for (int i = 0; i < 64; ++i) cx.palette.append(i < styles->indexed.size() ? styles->indexed[i] : Styles::defaultIndexed(i));
            cx.defaults = m_groupDefaults;
            for (int i = 0; i < m_textBoxes.size() && i < m_sheets.size(); ++i)
                for (const XlsTextBox &box : std::as_const(m_textBoxes[i])) {
                    quint8 loss = 0;
                    qint64 xmlBytes = 0;
                    const bool plain = box.kind == XlsObjectKind::TextBox;
                    // (a text box with no text record after its object is no box that was written: its words, if it had any, are missing; a shape or a line is made without one)
                    const bool readable = (box.hasText || !plain) && xlsTextBoxReadable(box, cx, &loss, &xmlBytes);
                    if (!readable) {
                        ++(plain ? m_boxesUnreadable : m_objectCounts[int(box.kind)]);
                        continue;
                    }
                    // (what the shape's element of the drawing comes to is bounded in all, not only by the bytes of its shape: a freeform's points are most of it)
                    // (a text box has its own limits, and is not counted here: it is read as it always was, whatever shapes come before it)
                    if (!plain) {
                        if (xmlBytes > kMaxXlsShapeXmlBytes || shapeXml + xmlBytes > kMaxXlsShapeXmlPerBook) {
                            ++m_objectCounts[int(box.kind)];
                            continue;
                        }
                        shapeXml += xmlBytes;
                    }
                    if (loss != 0 || box.cut) ++(plain ? boxesPartly : shapesPartly);
                    book->m_textBoxes[i].append(box);
                }
        }
        book->m_boxCharsDecoded = m_boxCharsDecoded;
        const auto counted = [](const QString &what, qint64 n) { return QCoreApplication::translate("Sheet", "%1; %2 in all").arg(what, jp::systemLocale().toString(n)); };
        if (m_boxesUnreadable > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "text boxes that could not be read"), m_boxesUnreadable);
        if (m_boxesInGroups > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "text boxes inside groups of objects (not shown)"), m_boxesInGroups);
        if (m_boxesOlderForm > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "text boxes in the older form of this file (not shown)"), m_boxesOlderForm);
        if (m_boxesPastLimit > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "text boxes past the limits on their number and size"), m_boxesPastLimit);
        if (boxesPartly > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "text boxes with settings that are not read"), boxesPartly);
        if (shapesPartly > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "shapes and lines with settings that are not read"), shapesPartly);
        if (unreadable > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "pictures that could not be read"), unreadable);
        if (pastLimit > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "pictures past the limits on their number and size"), pastLimit);
        if (m_picturesWithLinks > 0) book->m_skipped << counted(QCoreApplication::translate("Sheet", "links on pictures"), m_picturesWithLinks);
        const std::pair<XlsObjectKind, const char *> kinds[] = {{XlsObjectKind::Shape, QT_TRANSLATE_NOOP("Sheet", "shapes")},
                                                                {XlsObjectKind::Line, QT_TRANSLATE_NOOP("Sheet", "lines")}, {XlsObjectKind::Group, QT_TRANSLATE_NOOP("Sheet", "groups of objects")},
                                                                {XlsObjectKind::FormControl, QT_TRANSLATE_NOOP("Sheet", "form controls")}, {XlsObjectKind::Other, QT_TRANSLATE_NOOP("Sheet", "other drawn objects")}};
        bool sawObjects = m_picturesKept > 0 || unreadable > 0 || pastLimit > 0 || m_boxesKept > 0 || m_boxesUnreadable > 0 || m_boxesPastLimit > 0 || m_boxesInGroups > 0;
        for (const auto &k : kinds) {
            const qint64 n = m_objectCounts[int(k.first)];
            if (n <= 0) continue;
            sawObjects = true;
            book->m_skipped << counted(QCoreApplication::translate("Sheet", k.second), n);
        }
        // (a store that holds pictures no sheet's object used, or objects of the older forms that are only said to be there, are named as they always were)
        if (m_drawingsInSheets || (m_drawings && !sawObjects)) book->m_skipped << QCoreApplication::translate("Sheet", "pictures and other drawing objects");
        if (m_pivots) book->m_skipped << QCoreApplication::translate("Sheet", "pivot tables");
        if (m_comments) book->m_skipped << QCoreApplication::translate("Sheet", "comments");
        if (hasMacros) book->m_skipped << QCoreApplication::translate("Sheet", "macros");
        for (const SheetEntry &e : std::as_const(m_sheets))
            if (e.kind == SheetKind::Macrosheet && e.state != SheetState::VeryHidden) {
                book->m_skipped << QCoreApplication::translate("Sheet", "macro sheets");
                break;
            }
        return book;
    }

    void buildStyles(Styles *st)
    {
        *st = Styles();
        st->numFmts = m_formats;
        st->chars = m_formatChars;
        // (the font at place 4 is never in a file: the places above it are one higher than the fonts that were read)
        st->fonts = m_fonts;
        if (st->fonts.size() > 4) st->fonts.insert(4, st->fonts[3]);
        QHash<QByteArray, int> fillIds, borderIds;
        // (the two fills every file starts with: none, and the pattern of gray 125 that a program shows for none)
        st->fills.append(FillSpec());
        FillSpec gray125;
        gray125.pattern = PatternKind::Gray125;
        st->fills.append(gray125);
        st->borders.append(BorderSpec());
        const qsizetype count = m_xfs.size();
        st->cellXfs.fill(0, int(count));
        st->formats.fill(CellFormat(), int(count));
        for (int i = 0; i < count; ++i) {
            const RawXf &x = m_xfs[i];
            CellFormat f;
            f.numFmtId = x.format;
            f.font = x.font;
            // alignment: the vertical places are numbered from the top here, and from the bottom in the model
            static const VAlign vmap[] = {VAlign::Top, VAlign::Center, VAlign::Bottom, VAlign::Justify, VAlign::Distributed};
            f.vertical = x.valign < 5 ? vmap[x.valign] : VAlign::Bottom;
            f.horizontal = HAlign(std::min<int>(x.halign, 7));
            f.wrap = x.wrap;
            f.shrink = x.shrink;
            f.indent = x.indent;
            f.rotation = x.rotation;
            // fill
            FillSpec fill;
            fill.pattern = PatternKind(std::min<int>(x.pattern, int(PatternKind::Gray0625)));
            if (fill.pattern != PatternKind::None) {
                fill.fg = indexedColor(x.fore);
                fill.bg = indexedColor(x.back);
            }
            const QByteArray fkey = QByteArray::number(int(fill.pattern)) + ',' + QByteArray::number(x.fore) + ',' + QByteArray::number(x.back);
            if (fill.pattern == PatternKind::None) {
                f.fill = 0;
            } else {
                auto it = fillIds.constFind(fkey);
                if (it == fillIds.cend()) {
                    st->fills.append(fill);
                    it = fillIds.insert(fkey, int(st->fills.size() - 1));
                }
                f.fill = quint32(it.value());
            }
            // border
            BorderSpec bd;
            auto side = [&](BorderSide &s, quint8 style, quint16 color) {
                s.style = BorderStyle(std::min<int>(style, int(BorderStyle::SlantDashDot)));
                if (s.style != BorderStyle::None) s.color = indexedColor(color);
            };
            side(bd.left, x.left, x.colorLeft);
            side(bd.right, x.right, x.colorRight);
            side(bd.top, x.top, x.colorTop);
            side(bd.bottom, x.bottom, x.colorBottom);
            side(bd.diagonal, x.diagonal, x.colorDiagonal);
            bd.diagonalUp = x.diagUp;
            bd.diagonalDown = x.diagDown;
            const QByteArray bkey = QByteArray::number(x.left) + ',' + QByteArray::number(x.right) + ',' + QByteArray::number(x.top) + ',' + QByteArray::number(x.bottom) + ','
                + QByteArray::number(x.diagonal) + ',' + QByteArray::number(x.colorLeft) + ',' + QByteArray::number(x.colorRight) + ',' + QByteArray::number(x.colorTop) + ','
                + QByteArray::number(x.colorBottom) + ',' + QByteArray::number(x.colorDiagonal) + ',' + QByteArray::number(int(x.diagUp)) + QByteArray::number(int(x.diagDown));
            if (x.left == 0 && x.right == 0 && x.top == 0 && x.bottom == 0 && x.diagonal == 0) {
                f.border = 0;
            } else {
                auto it = borderIds.constFind(bkey);
                if (it == borderIds.cend()) {
                    st->borders.append(bd);
                    it = borderIds.insert(bkey, int(st->borders.size() - 1));
                }
                f.border = quint32(it.value());
            }
            f.locked = x.locked;
            f.isStyle = x.style;
            f.parent = x.parent < count ? mapXf(x.parent, count) : CellFormat::kNoParent;
            const quint32 at = mapXf(quint32(i), count);
            st->formats[int(at)] = f;
            st->cellXfs[int(at)] = f.numFmtId;
        }
        for (const RawStyle &rs : std::as_const(m_styleRecs)) {
            if (rs.xf >= count) continue;
            NamedStyle ns;
            ns.format = mapXf(rs.xf, count);
            ns.builtin = rs.builtin;
            ns.level = quint8(std::clamp(rs.level, 0, 6));
            if (rs.builtin >= 0) {
                static const char *const names[] = {"Normal", nullptr, nullptr, "Comma", "Currency", "Percent", "Comma [0]", "Currency [0]", "Hyperlink", "Followed Hyperlink"};
                if (rs.builtin == 1) ns.name = QStringLiteral("RowLevel_%1").arg(rs.level + 1);
                else if (rs.builtin == 2) ns.name = QStringLiteral("ColLevel_%1").arg(rs.level + 1);
                else if (rs.builtin < 10) ns.name = QString::fromLatin1(names[rs.builtin]);
                else ns.name = QStringLiteral("Style%1").arg(rs.builtin);
            } else {
                ns.name = rs.name;
            }
            st->namedStyles.append(ns);
        }
        if (!m_palette.isEmpty()) {
            st->indexed.clear();
            for (int i = 0; i < 64; ++i) st->indexed.append(i >= 8 && i - 8 < m_palette.size() ? m_palette[i - 8] : Styles::defaultIndexed(i));
        }
    }
};

std::shared_ptr<const XlsBook> XlsBook::open(const QByteArray &stream, bool hasMacros, const Limits &limits, WorkbookInfo *info, SharedStrings *shared, Styles *styles,
                                             QString *error)
{
    XlsGlobals g(stream, limits);
    return g.run(hasMacros, info, shared, styles, error);
}

XlsBook::End XlsBook::endAt(qsizetype offset, qint64 *work, qsizetype *endOut) const
{
    Scanner sc(m_data, offset);
    Rec r;
    if (offset < 0 || !sc.next(&r) || !isBof(r.id) || r.pos + r.len > m_data.size()) return End::Missing;
    int depth = 1;
    while (sc.next(&r)) {
        if (*work <= 0) return End::Unchecked;
        --*work;
        if (r.pos + r.len > m_data.size()) return End::CutShort;
        if (isBof(r.id)) ++depth;
        else if (r.id == kEof && --depth == 0) {
            if (endOut) *endOut = r.pos + r.len;
            return End::Whole;
        }
    }
    return End::CutShort;
}

qsizetype XlsBook::wholeEnd(qint64 *work) const
{
    qsizetype best = 0;
    auto look = [&](qsizetype offset) {
        qsizetype end = 0;
        if (endAt(offset, work, &end) == End::Whole) best = std::max(best, end);
    };
    look(0);
    for (const Place &p : m_places)
        if (p.offset >= 0) look(p.offset);
    return best;
}

namespace {


// The bytes of the stream that are records one after the other (each whole, with an id the format has): where the stream is damaged or runs into what is not records, it stops.
qsizetype recordBytes(const QByteArray &d, qint64 *walked)
{
    qsizetype at = 0;
    while (at + 4 <= d.size()) {
        const int id = quint8(d[at]) | quint8(d[at + 1]) << 8, len = quint8(d[at + 2]) | quint8(d[at + 3]) << 8;
        if (id == 0 || id >= 0x2000 || at + 4 + len > d.size()) break;
        at += 4 + len;
        ++*walked;
    }
    return at;
}

// Whether a workbook's stream ends well: its records are whole and each substream a begin record opens is closed by an end record, only zeros (the padding of a sector) follow the last
// end record, and that record closes the LAST sheet the workbook's own list names, the one that begins at the offset the list gives (a workbook with no list is one substream from the start).
// An end record that closes some other substream, or a stream that ends with another stream's records, does not make it whole. `prefix` is the bytes that are whole records from the start.
jp::office::CfbWish::End workbookEnd(QByteArrayView d)
{
    jp::office::CfbWish::End out;
    qsizetype at = 0, lastEnd = -1, lastStart = -1, listed = -1;
    int depth = 0, top = 0;
    bool started = false;
    while (at + 4 <= d.size()) {
        const int id = quint8(d[at]) | quint8(d[at + 1]) << 8, len = quint8(d[at + 2]) | quint8(d[at + 3]) << 8;
        if (id == 0 || id >= 0x2000 || at + 4 + len > d.size()) break;
        if (isBof(id)) {
            if (depth == 0) {
                lastStart = at;
                ++top;
            }
            ++depth;
            started = true;
        } else if (id == 0x0085 && depth == 1 && top == 1 && len >= 4) {
            listed = std::max<qsizetype>(listed, qsizetype(quint8(d[at + 4]) | quint8(d[at + 5]) << 8 | quint8(d[at + 6]) << 16 | quint32(quint8(d[at + 7])) << 24));
        } else if (id == kEof && depth > 0 && --depth == 0) {
            lastEnd = at + 4 + len;
        }
        at += 4 + len;
    }
    out.prefix = at;
    bool zeros = true;
    for (qsizetype i = at; i < d.size() && zeros; ++i) zeros = d[i] == 0;
    if (started && depth == 0 && lastEnd == at && zeros && lastStart == std::max<qsizetype>(listed, 0)) out.whole = at;
    return out;
}

// Where the first place that pieces of the file were joined by guess falls, as the workbook's own lists give it: in the sheet whose records begin at the closest place the workbook lists at or before
// it (-1 before the first sheet, in the front of the file that holds the cell formats, the fonts, and the text of the cells), and in that sheet at the row of the first cell record that is
// not wholly before it (`row`, -1 if none is). One walk down the records, once each (`*steps` counts them).
struct JoinPlace {
    int sheet = -1;
    qint64 row = -1;
};
JoinPlace wherePiecedFalls(const QByteArray &d, qint64 firstJoin, qint64 *steps)
{
    JoinPlace out;
    auto u16 = [&](qsizetype o) { return int(quint8(d[o]) | quint8(d[o + 1]) << 8); };
    // (the list of where the sheets start: the sheet records of the globals, the first substream)
    QVector<qsizetype> listed;
    qsizetype at = 0, listEnd = 0;
    int depth = 0;
    while (at + 4 <= d.size()) {
        const int id = u16(at), len = u16(at + 2);
        if (id == 0 || id >= 0x2000 || at + 4 + len > d.size()) break;
        ++*steps;
        if (isBof(id)) ++depth;
        else if (id == kEof && --depth <= 0) break;
        else if (id == 0x0085 && depth == 1 && len >= 4) listed << qsizetype(quint32(u16(at + 4)) | quint32(u16(at + 6)) << 16);
        at += 4 + len;
    }
    listEnd = at;
    for (int i = 0; i < listed.size(); ++i)
        if (listed[i] <= firstJoin && (out.sheet < 0 || listed[i] >= listed[out.sheet])) out.sheet = i;
    if (out.sheet < 0) return out;
    // the first cell record of that sheet that does not end before the join
    const qsizetype from = listed[out.sheet];
    at = from;
    depth = 0;
    qint64 before = -1;
    while (at + 4 <= d.size() && at >= listEnd) {
        const int id = u16(at), len = u16(at + 2);
        if (id == 0 || id >= 0x2000 || at + 4 + len > d.size()) break;
        ++*steps;
        if (isBof(id)) ++depth;
        else if (id == kEof && --depth <= 0) break;
        else if (depth == 1 && len >= 4 && (id == 0x0006 || id == 0x0201 || id == 0x0203 || id == 0x0204 || id == 0x0205 || id == 0x00FD || id == 0x027E || id == 0x00BD || id == 0x00BE)) {
            if (at + 4 + len > firstJoin) {
                // (the row of a record whose row field lies wholly before the join; one the join cuts into holds the bytes that were joined on, so the row is the last whole one before it)
                out.row = at + 6 <= firstJoin ? u16(at + 4) : before;
                break;
            }
            before = u16(at + 4);
        }
        at += 4 + len;
    }
    return out;
}

// What became of the sheets, in words: each sheet that is cut short (with how far its cells go) or is gone, and what was read whole.
QStringList sheetReport(const QByteArray &stream, const Limits &limits, XlsSalvageWork *counted, bool guessed, bool joined, const JoinPlace &place)
{
    QStringList out;
    WorkbookInfo info;
    SharedStrings shared;
    Styles styles;
    QString ignored;
    const std::shared_ptr<const XlsBook> book = XlsBook::open(stream, false, limits, &info, &shared, &styles, &ignored);
    if (!book) return out;
    qint64 work = 2 * qint64(stream.size()) + (1 << 20);
    const qint64 start = work;
    int damaged = 0, whole = 0, unchecked = 0, read = 0;
    // (what follows a place where pieces of the file were joined by a guess is shown, and the sheet and row where it begins are named; a join before the first sheet puts the whole workbook in doubt)
    if (joined) {
        if (place.sheet < 0 || place.sheet >= info.sheets.size())
            out << QCoreApplication::translate("jp::office::sheet::Xls", "This whole workbook was pieced together from a damaged file. It may be an older version or come from another part of the file. Compare it with a backup if you have one.");
        else if (place.row >= 0)
            out << QCoreApplication::translate("jp::office::sheet::Xls", "In sheet \"%1\", from row %2 on, and in any sheet that comes after it, this data was pieced together from a damaged file. It may be an older version or come from another part of the file. Compare it with a backup if you have one.").arg(info.sheets[place.sheet].name).arg(qulonglong(place.row) + 1);
        else
            out << QCoreApplication::translate("jp::office::sheet::Xls", "In sheet \"%1\", what comes after its last cell, and any sheet that comes after it, was pieced together from a damaged file. It may be an older version or come from another part of the file. Compare it with a backup if you have one.").arg(info.sheets[place.sheet].name);
    }
    for (int i = 0; i < info.sheets.size(); ++i) {
        const QString name = info.sheets[i].name;
        const XlsBook::End end = book->sheetEnd(i, &work);
        if (end == XlsBook::End::Whole) {
            ++whole;
        } else if (end == XlsBook::End::Unchecked) {
            ++unchecked;
        } else if (++damaged <= kSalvageSheetsReported) {
            if (end == XlsBook::End::Missing) {
                out << QCoreApplication::translate("jp::office::sheet::Xls", "Sheet \"%1\" is empty, because its data could not be found in the file.").arg(name);
                continue;
            }
            Sheet s;
            quint32 last = 0;
            bool any = false;
            ++read;
            book->readSheet(i, limits, nullptr, &s);   // (cut short: it says so, and keeps the cells before)
            s.cells.forEach([&](quint32 row, quint32, const Cell &c) {
                if (c.type != CellType::Empty) {
                    any = true;
                    last = std::max(last, row);
                }
            });
            out << (any ? QCoreApplication::translate("jp::office::sheet::Xls", "Sheet \"%1\" was cut short: its rows down to row %2 were recovered, and what came after them is lost.").arg(name).arg(qulonglong(last) + 1)
                        : QCoreApplication::translate("jp::office::sheet::Xls", "Sheet \"%1\" was cut short before any cell could be read.").arg(name));
        }
    }
    if (damaged > kSalvageSheetsReported) out << QCoreApplication::translate("jp::office::sheet::Xls", "More sheets were damaged or lost than are listed here.");
    if (unchecked > 0) out << QCoreApplication::translate("jp::office::sheet::Xls", "The sheets of this file were too many to check one by one, so some may be cut short.");
    // (no sheet is said to be whole, and the front of the file is not said to be recovered, in a file where anything was guessed: the sheets are then only as far as their records go)
    if (!guessed && whole > 0 && damaged > 0) out << QCoreApplication::translate("jp::office::sheet::Xls", "The other sheets were read whole.");
    if (!guessed && whole > 0 && damaged == 0 && unchecked == 0) out << QCoreApplication::translate("jp::office::sheet::Xls", "Every sheet was read whole.");
    qint64 globalsWork = 1 << 20;
    if (book->globalsEnd(&globalsWork) != XlsBook::End::Whole) out << QCoreApplication::translate("jp::office::sheet::Xls", "The front of the file, which holds the cell formats and fonts, was cut short, so some formatting may be missing.");
    else if (!guessed) out << QCoreApplication::translate("jp::office::sheet::Xls", "The cell formats, fonts, and sheet names were recovered.");
    if (counted) {
        counted->recordsWalked += start - work;
        counted->sheetsRead += read;
    }
    return out;
}

} // namespace

QByteArray salvageXlsStream(const QByteArray &file, const Limits &limits, QStringList *notes, QString *error, XlsSalvageWork *counted)
{
    if (file.size() > limits.fileBytes) {
        if (error) *error = QCoreApplication::translate("jp::office::sheet::Xls", "The file is too large to repair.");
        return QByteArray();
    }
    auto reads = [&](const QByteArray &stream) {
        WorkbookInfo info;
        SharedStrings shared;
        Styles styles;
        QString ignored;
        return stream.size() > 8 && XlsBook::open(stream, false, limits, &info, &shared, &styles, &ignored) != nullptr;
    };
    // the workbook's stream, from the container as far as it reads, and else by the first record of a workbook (the start of a workbook's globals, in the form of 1997 or of 1993)
    static const char kBiff8[] = {0x09, 0x08, 0x10, 0x00, 0x00, 0x06, 0x05, 0x00};
    static const char kBiff5[] = {0x09, 0x08, 0x08, 0x00, 0x00, 0x05, 0x05, 0x00};
    jp::office::CfbWish wish;
    wish.name = QStringLiteral("Workbook");
    wish.nameMatches = [](const QString &n) { return n.compare(QLatin1String("Workbook"), Qt::CaseInsensitive) == 0 || n.compare(QLatin1String("Book"), Qt::CaseInsensitive) == 0; };
    wish.looksLike = [](QByteArrayView from, const QMap<QString, QByteArray> &) { return from.startsWith(QByteArrayView(kBiff8, 8)) || from.startsWith(QByteArrayView(kBiff5, 8)); };
    wish.anyOffset = true;
    wish.endsWell = [](QByteArrayView bytes, const QMap<QString, QByteArray> &) { return workbookEnd(bytes); };
    wish.validBytes = [&](QByteArrayView bytes, const QMap<QString, QByteArray> &) -> qint64 { return reads(QByteArray::fromRawData(bytes.constData(), bytes.size())) ? bytes.size() : 0; };
    jp::office::CfbSalvage found;
    QString why;
    if (jp::office::salvageCompoundFile(file, {wish}, &found, &why)) {
        QByteArray stream = found.streams.value(QStringLiteral("Workbook"));
        const QVector<qint64> joins = found.joins.value(QStringLiteral("Workbook"));
        const bool sound = found.how.value(QStringLiteral("Workbook")) == jp::office::CfbSalvage::How::Whole && found.notes.isEmpty() && !found.repaired;
        if (!sound) {
            // (what the container gave that is not records, in a stream that was put together from sectors that were not all the stream's: the records before it are kept)
            qint64 walked = 0;
            qsizetype good = recordBytes(stream, &walked);
            if (counted) {
                counted->recordsWalked += walked;
                counted->streamBytes = stream.size();
            }
            // (a damaged stretch in the middle of one sheet does not take the sheets after it: each is read at the place the globals give, and the stream is kept to the last that ends whole)
            WorkbookInfo info;
            SharedStrings shared;
            Styles styles;
            QString ignored;
            const std::shared_ptr<const XlsBook> whole = XlsBook::open(stream, false, limits, &info, &shared, &styles, &ignored);
            if (whole) {
                qint64 work = 2 * qint64(stream.size()) + (1 << 20);
                const qint64 allowed = work;
                good = std::max(good, whole->wholeEnd(&work));
                if (counted) counted->recordsWalked += allowed - work;
            }
            bool zeros = true;
            for (qsizetype i = good; i < stream.size() && zeros; ++i) zeros = stream[i] == 0;
            if (!zeros && good > 8) {
                const QByteArray head = stream.left(good);
                if (reads(head)) stream = head;
            }
        }
        if (notes) {
            if (sound) {
                *notes << QCoreApplication::translate("jp::office::sheet::Xls", "The file was sound. A sheet that is damaged keeps the cells before the damage.");
            } else {
                *notes << found.notes;
                // (what lies across or after a guessed join is shown as it is read, and the notes say where it begins: the first join that is inside what is kept)
                qint64 firstJoin = -1;
                for (qint64 j : joins)
                    if (j < stream.size() && (firstJoin < 0 || j < firstJoin)) firstJoin = j;
                JoinPlace place;
                qint64 joinSteps = 0;
                if (firstJoin >= 0) place = wherePiecedFalls(stream, firstJoin, &joinSteps);
                if (counted) counted->joinSteps += joinSteps + joins.size();
                const QStringList report = sheetReport(stream, limits, counted, !joins.isEmpty() || found.tablesGuessed || found.unverified || found.usedFree, firstJoin >= 0, place);
                if (report.isEmpty()) *notes << QCoreApplication::translate("jp::office::sheet::Xls", "A sheet that was cut short keeps the cells before the cut; whatever came after it is lost.");
                else *notes << report;
            }
        } else if (counted) {
            counted->joinSteps += joins.size();
        }
        return stream;
    }
    if (error) *error = QCoreApplication::translate("jp::office::sheet::Xls", "No workbook could be found in the file.");
    return QByteArray();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// a sheet

class XlsSheetReader {
public:
    XlsSheetReader(const XlsBook &book, int index, const Limits &limits, const std::function<bool(qint64)> &progress, Sheet *out)
        : m_book(book), m_cx(&book.m_cx), m_d(book.m_data), m_index(index), m_lim(limits), m_progress(progress), m_s(*out), m_b8(book.m_biff >= 8)
    {
    }

    void setStorages(const XlsOleStorages *storages) { m_storages = storages; }

    bool run(const XlsBook::Place &place)
    {
        bool ok = true;
        m_s.importedCharts = m_book.m_charts.value(m_index);
        if (place.offset < 0 || place.type == 0x20 || place.type == 0x06) {
            m_s.cells.finish();
            return true;
        }
        Scanner sc(m_d, place.offset);
        Rec r;
        if (!sc.next(&r) || !isBof(r.id)) {
            m_s.error = QCoreApplication::translate("Sheet", "The sheet's data is not where the workbook says it is.");
            m_s.cells.finish();
            return false;
        }
        m_format.defaultRowHeight = 12.75;
        int depth = 0;
        while (ok && sc.next(&r)) {
            if (depth > 0) {
                if (isBof(r.id)) {
                    if (++depth > kMaxSubstreamDepth) ok = fail(QCoreApplication::translate("Sheet", "The sheet is nested more deeply than any real file's."));
                } else if (r.id == kEof) {
                    --depth;
                }
                continue;
            }
            if (m_holding && r.id != kString && r.id != kShrFmla && r.id != kArray && r.id != kTable && r.id != kContinue) ok = flushHeld();
            if (!ok) break;
            if (isBof(r.id)) {
                depth = 1;
                continue;
            }
            if (r.id == kEof) break;
            ok = handle(sc, r);
        }
        if (ok && m_holding) ok = flushHeld();
        m_s.cells.finish();
        if (ok) ok = resolveExpressions();
        if (m_haveWidth) m_format.defaultColWidth = m_standardWidth;
        m_s.format = m_format;
        finishNotes();
        finishPictures();
        // (a split that is not frozen is not kept)
        if (m_view.frozen && m_pane.present && (m_pane.x > 0 || m_pane.y > 0)) {
            m_view.frozenCols = m_pane.x;
            m_view.frozenRows = m_pane.y;
            m_view.paneRow = m_pane.top;
            m_view.paneCol = m_pane.left;
        } else {
            m_view.frozen = false;
        }
        m_view.zoom = m_scl ? m_scl : m_wScale ? m_wScale : 100;
        if (m_haveSelection) {
            const Selection sel = m_selections.contains(m_pane.active) ? m_selections.value(m_pane.active) : m_selections.cbegin().value();
            m_view.activeRow = sel.row;
            m_view.activeCol = sel.col;
        }
        m_s.view = m_view;
        m_s.stats.heldBytes = m_held;
        return ok && m_s.error.isEmpty();
    }

private:
    struct SharedDef {
        CellRange range;
        qint32 text = -1;
        bool expand = false;
        XlsFormulaTree tree;   // (kept for the cells that cannot share the text: it is written for each, not read for each)
    };
    struct ArrayDef {
        CellRange range;
        qint32 text = -1;
        qint32 rangeIndex = -1;
    };
    struct TableDef {
        CellRange range;
        qint32 text = -1;
        qint32 rangeIndex = -1;
    };
    struct Pending {
        qint32 formula;
        quint32 row;
        quint32 col;
        quint32 expRow, expCol;
        bool table;
    };
    struct Selection {
        quint32 row = 0, col = 0;
    };
    struct PaneInfo {
        bool present = false;
        quint32 x = 0, y = 0, top = 0, left = 0;
        int active = 3;
    };

    const XlsBook &m_book;
    const XlsContext *m_cx;                  // the workbook's, or (BIFF5 keeps the list of external sheets and names in each sheet) the sheet's own
    std::unique_ptr<XlsContext> m_ownCx;
    const QByteArray &m_d;
    int m_index;
    const Limits &m_lim;
    const std::function<bool(qint64)> &m_progress;
    Sheet &m_s;
    bool m_b8;
    qint64 m_cells = 0;
    qint64 m_runs = 0;                       // runs of formatting in the texts of cells, kept
    QHash<quint32, quint32> m_runFontIds;    // the place in Sheet::richFonts of each font a run names, by the font's number in the file
    qint64 m_work = 0;
    qint64 m_held = 0;
    qint64 m_outside = 0;
    SheetFormat m_format;
    SheetView m_view;
    PaneInfo m_pane;
    QMap<int, Selection> m_selections;
    bool m_haveSelection = false;
    bool m_holding = false;
    Cell m_heldCell;
    quint32 m_heldRow = 0, m_heldCol = 0;   // (the place of the held cell)
    QHash<quint32, SharedDef> m_shared;
    QHash<quint32, ArrayDef> m_arrays;
    QHash<quint32, TableDef> m_tables;
    std::vector<Pending> m_pending;
    bool m_haveWidth = false;
    quint32 m_lastFormulaRow = 0, m_lastFormulaCol = 0;   // the cell of the formula record before the one being read: the cell a shared formula, array, or data table is the record of
    bool m_haveLastFormula = false;
    double m_standardWidth = 0;
    int m_wScale = 0, m_scl = 0;
    // The notes: each is an object (its place and its words are found as the records go by) that a note record, near the end of the sheet, names by its number.
    struct NoteShape {
        XlsAnchor anchor;
        bool hasAnchor = false;
        QString words;
        bool hasWords = false;
    };
    QHash<quint16, NoteShape> m_noteShapes;
    XlsAnchor m_shapeAnchor;
    bool m_haveShape = false;
    bool m_objIsNote = false;
    quint16 m_objId = 0;
    qint64 m_noteChars = 0, m_shapeChars = 0, m_notesDropped = 0;
    std::unordered_set<quint64> m_noteCells;                      // the cells that have a note
    struct NoteAnchor {
        size_t index;      // the note, in the sheet's list
        XlsAnchor anchor;
    };
    std::vector<NoteAnchor> m_noteAnchors;

    // A note record that is not made a note: counted (and said once, when the sheet is done).
    bool noteLeftOut()
    {
        ++m_notesDropped;
        return true;
    }

    // The boxes of the notes, in the sizes of the sheet's own columns and rows (the file gives a corner as a part of its cell), and what was left out said.
    void finishNotes()
    {
        const NoteGrid grid(m_s);
        for (const NoteAnchor &na : m_noteAnchors) {
            ImportedNote &note = m_s.importedNotes[qsizetype(na.index)];
            const XlsAnchor &a = na.anchor;
            NoteBox &box = note.box;
            box.row1 = int(a.row1) - int(note.row);
            box.col1 = int(a.col1) - int(note.col);
            box.y1 = NoteGrid::pixelsOf(a.dy1, grid.rowPixels(a.row1), 256);
            box.x1 = NoteGrid::pixelsOf(a.dx1, grid.columnPixels(a.col1), 1024);
            box.row2 = int(a.row2) - int(note.row);
            box.col2 = int(a.col2) - int(note.col);
            box.y2 = NoteGrid::pixelsOf(a.dy2, grid.rowPixels(a.row2), 256);
            box.x2 = NoteGrid::pixelsOf(a.dx2, grid.columnPixels(a.col2), 1024);
        }
        m_noteAnchors.clear();
        const int dropped = int(std::min<qint64>(m_notesDropped, 0x7fffffff));
        if (dropped > 0) m_s.notKept << QCoreApplication::translate("Sheet", "%n note(s) in the file could not be read, and were left out.", nullptr, dropped);
    }

    const XlsOleStorages *m_storages = nullptr;

    // The sheet's pictures as the drawing the XML form keeps, in the sizes of the sheet's own columns and rows.
    void finishPictures()
    {
        if (m_index < 0 || m_index >= m_book.m_pictures.size()) return;
        QVector<int> seqs;
        xlsPicturesToDrawing(m_s, m_book.m_pictures[m_index], m_book.m_media[m_index], &m_s.importedDrawing, &seqs, m_storages);
        if (m_index < m_book.m_textBoxes.size() && !m_book.m_textBoxes[m_index].isEmpty()) {
            // (what the open found readable is made again here, in its real place and with its words: if one is then not made, it is told with the sentences for those that cannot be read, never left out in silence)
            QVector<qint64> failed;
            xlsTextBoxesToDrawing(m_s, m_book.m_textBoxes[m_index], seqs, m_book.m_boxContext, &m_s.importedDrawing, &failed);
            const std::pair<XlsObjectKind, const char *> kinds[] = {{XlsObjectKind::TextBox, QT_TRANSLATE_NOOP("Sheet", "text boxes that could not be read")}, {XlsObjectKind::Shape, QT_TRANSLATE_NOOP("Sheet", "shapes")},
                                                                    {XlsObjectKind::Line, QT_TRANSLATE_NOOP("Sheet", "lines")}};
            for (const auto &k : kinds)
                if (failed.value(int(k.first)) > 0) m_s.notKept << QCoreApplication::translate("Sheet", "%1; %2 in all").arg(QCoreApplication::translate("Sheet", k.second), jp::systemLocale().toString(failed.value(int(k.first))));
        }
    }

    bool fail(const QString &why)
    {
        if (m_s.error.isEmpty()) m_s.error = why;
        return false;
    }

    // Work taken to read formulas (the bytes of tokens, the pieces made of them, the pieces written for a cell): counted, and bounded.
    bool charge(qint64 units)
    {
        m_work += units;
        m_s.stats.formulaWork = m_work;
        if (m_work > m_lim.formulaWork) return fail(QCoreApplication::translate("Sheet", "The formulas of the sheet are more work to read than any real file's."));
        return true;
    }

    QString text(const char *p, int n) const { return xlsBytesToText(m_book.m_codepage, p, n); }
    quint32 style(quint32 xf) const { return mapXf(xf, m_book.m_xfCount); }
    static quint32 key(quint32 row, quint32 col) { return (row << 16) | col; }

    bool addCell(quint32 row, quint32 col, Cell c, qint64 extraBytes = 0)
    {
        if (col >= 256) {
            ++m_outside;
            return true;
        }
        if (c.type == CellType::Empty && !c.hasFormula() && c.style == 0) return true;
        if (++m_cells > m_lim.cellsPerSheet) return fail(QCoreApplication::translate("Sheet", "The sheet has more cells than any real file has."));
        m_held += 32 + extraBytes;
        if (m_held > m_lim.sheetBytes) return fail(QCoreApplication::translate("Sheet", "The sheet is larger than any real file's."));
        m_s.cells.add(row, col, c);
        m_s.extentRows = std::max(m_s.extentRows, row + 1);
        m_s.extentCols = std::max(m_s.extentCols, col + 1);
        if (m_progress && m_cells % 4096 == 0 && !m_progress(m_cells)) return fail(QCoreApplication::translate("Sheet", "The read was stopped."));
        return true;
    }

    Cell makeCell(quint32 xf)
    {
        Cell c;
        c.style = style(xf);
        return c;
    }

    bool addText(quint32 row, quint32 col, Cell c, const QString &s, CellType type)
    {
        c.type = type;
        c.number = double(m_s.texts.size());
        m_s.texts.append(s);
        m_s.stats.longestString = std::max<qint64>(m_s.stats.longestString, s.size());
        return addCell(row, col, c, s.size() * 2 + 32);
    }

    bool flushHeld()
    {
        m_holding = false;
        return addCell(m_heldRow, m_heldCol, m_heldCell);
    }

    bool handle(Scanner &sc, const Rec &r)
    {
        Bytes b(m_d, r.pos, r.pos + r.len);
        switch (r.id) {
        case kMsoDrawing: {
            // (the record before an object has its shape: where it sits)
            XlsAnchor a;
            const Logical drawing = joined(m_d, sc, r, true);   // (the continuation records of the drawing are part of it)
            m_haveShape = m_b8 && readXlsAnchor(drawing.data, 0, drawing.data.size(), &a);
            if (m_haveShape) m_shapeAnchor = a;
            return true;
        }
        case kObj: {
            m_objIsNote = false;
            if (m_b8) {
                const quint16 ft = b.u16(), cb = b.u16(), ot = b.u16(), id = b.u16();
                (void)cb;
                if (!b.bad() && ft == 0x15 && ot == 0x19 && m_noteShapes.size() < kMaxNotes) {
                    m_objIsNote = true;
                    m_objId = id;
                    NoteShape &n = m_noteShapes[id];
                    n.anchor = m_shapeAnchor;
                    n.hasAnchor = m_haveShape;
                }
            }
            m_haveShape = false;
            return true;
        }
        case kTxo: {
            // the words of the object just before it (a note's): in the records that continue this one, the first holding the characters (and the byte that says one or two bytes each), and the
            // last the formatting runs (as many bytes as the record says; none if it says none)
            if (!m_b8 || !m_objIsNote) return true;
            const TxoText t = readTxo(m_d, sc, r, std::numeric_limits<qint64>::max(), 32767, 0, [this](const char *p, int n) { return text(p, n); });
            m_objIsNote = false;
            if (!t.read || (t.words.isEmpty() && !t.wordsOk)) return true;
            const QString &words = t.words;
            NoteShape &n = m_noteShapes[m_objId];
            // (what shapes hold that no note has named yet is bounded as the notes of a sheet are)
            if (m_shapeChars + words.size() - n.words.size() > kMaxNoteChars) return true;
            m_shapeChars += words.size() - n.words.size();
            qint64 seen = g_noteShapeChars.load();
            while (m_shapeChars > seen && !g_noteShapeChars.compare_exchange_weak(seen, m_shapeChars)) {}
            n.words = words;
            n.hasWords = t.wordsOk || !words.isEmpty();
            return true;
        }
        case kNote: {
            if (!m_b8) return true;
            const quint32 row = b.u16(), col = b.u16();
            const quint16 flags = b.u16(), id = b.u16();
            const int n = b.u16();
            const quint8 wide = b.u8();
            const char *p = b.take(qint64(n) * ((wide & 1) ? 2 : 1));
            if (b.bad() || !p) return noteLeftOut();
            // (past the format's last cell, or the program's)
            if (row >= quint32(std::min<int>(65536, kMaxRows)) || col >= quint32(std::min<int>(256, kMaxColumns))) return noteLeftOut();
            const auto at = m_noteShapes.constFind(id);
            if (at == m_noteShapes.cend() || !at->hasWords || at->words.isEmpty()) return noteLeftOut();
            g_noteChecks.fetch_add(1);
            if (m_noteCells.count(noteKey(row, col))) return noteLeftOut();   // (the first note of a cell is the one kept)
            if (qint64(m_s.importedNotes.size()) >= kMaxNotes || m_noteChars >= kMaxNoteChars) return noteLeftOut();
            m_noteCells.insert(noteKey(row, col));
            ImportedNote note;
            note.row = row;
            note.col = col;
            note.author = (wide & 1) ? QString::fromUtf16(reinterpret_cast<const char16_t *>(p), n) : text(p, n);
            if (note.author == QLatin1String(" ")) note.author.clear();   // (the one space a note with no author is written with)
            note.text = at->words;
            note.shown = flags & 2;
            if (at->hasAnchor) {
                // (the box in the units the XML form has is worked out when the sheet's columns and rows are known: see finishNotes)
                note.box.set = true;
                m_noteAnchors.push_back({size_t(m_s.importedNotes.size()), at->anchor});
            }
            m_noteChars += note.text.size() + note.author.size();
            m_s.importedNotes.append(note);
            return true;
        }
        case kDimensions: {
            if (m_b8) {
                const quint32 r1 = b.u32(), r2 = b.u32();
                const quint16 c1 = b.u16(), c2 = b.u16();
                if (!b.bad() && r2 > r1 && c2 > c1) {
                    m_s.dimension.row1 = r1;
                    m_s.dimension.row2 = r2 - 1;
                    m_s.dimension.col1 = c1;
                    m_s.dimension.col2 = c2 - 1;
                    m_s.dimension.valid = true;
                }
            } else {
                const quint16 r1 = b.u16(), r2 = b.u16(), c1 = b.u16(), c2 = b.u16();
                if (!b.bad() && r2 > r1 && c2 > c1) {
                    m_s.dimension.row1 = r1;
                    m_s.dimension.row2 = r2 - 1u;
                    m_s.dimension.col1 = c1;
                    m_s.dimension.col2 = c2 - 1u;
                    m_s.dimension.valid = true;
                }
            }
            return true;
        }
        case kNumber: {
            const quint16 row = b.u16(), col = b.u16(), xf = b.u16();
            const double v = b.f64();
            if (b.bad()) return true;
            Cell c = makeCell(xf);
            if (std::isfinite(v)) {
                c.type = CellType::Number;
                c.number = v;
            } else {   // (a number that is not one: kept as the error, as the readers of the XML forms keep it)
                c.type = CellType::Error;
                c.number = double(int(CellError::Num));
            }
            return addCell(row, col, c);
        }
        case kRk: {
            const quint16 row = b.u16(), col = b.u16(), xf = b.u16();
            const quint32 rk = b.u32();
            if (b.bad()) return true;
            Cell c = makeCell(xf);
            c.type = CellType::Number;
            c.number = rkValue(rk);
            return addCell(row, col, c);
        }
        case kMulRk: {
            const quint16 row = b.u16(), first = b.u16();
            const qint64 n = (qint64(r.len) - 6) / 6;
            for (qint64 i = 0; i < n; ++i) {
                const quint16 xf = b.u16();
                const quint32 rk = b.u32();
                Cell c = makeCell(xf);
                c.type = CellType::Number;
                c.number = rkValue(rk);
                if (!addCell(row, quint32(first) + quint32(i), c)) return false;
            }
            return true;
        }
        case kLabelSst: {
            const quint16 row = b.u16(), col = b.u16(), xf = b.u16();
            const quint32 index = b.u32();
            if (b.bad()) return true;
            Cell c = makeCell(xf);
            c.type = CellType::SharedString;
            c.number = double(index);
            return addCell(row, col, c);
        }
        case kLabel:
        case kRString: {
            const quint16 row = b.u16(), col = b.u16(), xf = b.u16();
            if (b.bad()) return true;
            QString s;
            if (m_b8 && r.id == kLabel) {
                const Logical lg = joined(m_d, sc, r, true);   // (a long text goes on in the records that follow, as a string table's does)
                Chars ch(lg, 6);
                const int n = ch.u16();
                const quint8 flags = ch.u8();
                s = ch.chars(n, flags & 1);
            } else {
                const int n = b.u16();
                const char *p = b.take(n);
                if (p) s = text(p, n);
                // BIFF5's text with runs of formatting: their number, then the character each begins at and its font, a byte each
                if (!m_b8 && r.id == kRString && p && !b.bad()) {
                    const int runs = b.u8();
                    RawRuns list;
                    for (int k = 0; k < runs && !b.bad() && m_runs + k < m_lim.richRuns; ++k) {
                        const quint32 at = b.u8();
                        const quint32 font = b.u8();
                        if (!b.bad()) list.append({at, font});
                    }
                    if (!list.isEmpty()) {
                        m_runs += list.size();
                        const RichRuns settled = settleRuns(list, s.size(), m_book.m_fonts, &m_s.richFonts, &m_runFontIds);
                        if (!settled.isEmpty()) m_s.richTexts.insert(qint32(m_s.texts.size()), settled);
                    }
                }
            }
            Cell c = makeCell(xf);
            return addText(row, col, c, s, CellType::InlineString);
        }
        case kBlank: {
            const quint16 row = b.u16(), col = b.u16(), xf = b.u16();
            if (b.bad()) return true;
            return addCell(row, col, makeCell(xf));
        }
        case kMulBlank: {
            const quint16 row = b.u16(), first = b.u16();
            const qint64 n = (qint64(r.len) - 6) / 2;
            for (qint64 i = 0; i < n; ++i) {
                const quint16 xf = b.u16();
                if (!addCell(row, quint32(first) + quint32(i), makeCell(xf))) return false;
            }
            return true;
        }
        case kBoolErr: {
            const quint16 row = b.u16(), col = b.u16(), xf = b.u16();
            const quint8 v = b.u8(), isError = b.u8();
            if (b.bad()) return true;
            Cell c = makeCell(xf);
            if (isError) {
                c.type = CellType::Error;
                c.number = double(int(cellErrorFromCode(v)));
            } else {
                c.type = CellType::Bool;
                c.number = v ? 1 : 0;
            }
            return addCell(row, col, c);
        }
        case kExternCount:
            if (!m_b8) {
                m_ownCx = std::make_unique<XlsContext>(m_book.m_cx);
                m_ownCx->externSheet5.clear();
                m_ownCx->externNames5.clear();
                m_cx = m_ownCx.get();
            }
            return true;
        case kExternSheet:
            if (!m_b8 && m_ownCx) {
                // (an entry may go on in the records that follow it, as the workbook's own list does)
                const Logical lg = joined(m_d, sc, r, true);
                Bytes jb(lg.data, 0, lg.data.size());
                const int n = jb.u8();
                const char *p = jb.take(n);
                m_ownCx->externSheet5.append(p ? QByteArray(p, n) : QByteArray());
            }
            return true;
        case kExternName:
            if (!m_b8 && m_ownCx) {
                const Logical lg = joined(m_d, sc, r, true);
                Bytes jb(lg.data, 0, lg.data.size());
                jb.skip(6);
                const int n = jb.u8();
                const char *p = jb.take(n);
                m_ownCx->externNames5.append(p ? text(p, n) : QString());
            }
            return true;
        case kFormula: return handleFormula(sc, r);
        case kFormula3:
        case kFormula4: return handleFormula(sc, r);
        case kString: {
            if (!m_holding) return true;
            const Logical lg = joined(m_d, sc, r, true);
            QString s;
            if (m_b8) {
                Chars ch(lg, 0);
                const int n = ch.u16();
                const quint8 flags = ch.u8();
                s = ch.chars(n, flags & 1);
            } else {
                Bytes sb(lg.data, 0, lg.data.size());
                const int n = sb.u16();
                const char *p = sb.take(n);
                if (p) s = text(p, n);
            }
            m_heldCell.type = CellType::FormulaString;
            m_heldCell.number = double(m_s.texts.size());
            m_s.texts.append(s);
            m_s.stats.longestString = std::max<qint64>(m_s.stats.longestString, s.size());
            m_held += s.size() * 2 + 32;
            ++m_s.storedResults;
            return flushHeld();
        }
        case kShrFmla: return handleShared(sc, r);
        case kArray: return handleArray(sc, r);
        case kTable: return handleTable(r);
        case kRow: {
            const quint16 row = b.u16();
            b.skip(4);
            const quint16 height = b.u16();
            b.skip(4);
            const quint16 grbit = b.u16();
            const quint16 xfField = b.u16();
            if (b.bad()) return true;
            RowSpec spec;
            spec.row = row;
            spec.height = std::min((height & 0x7FFF) / 20.0, 409.5);   // (the XML form allows no more, and its reader keeps no more)
            spec.hidden = grbit & 0x20;
            spec.customHeight = grbit & 0x40;
            spec.customFormat = grbit & 0x80;
            spec.style = spec.customFormat ? style(xfField & 0x0FFF) : 0;
            const bool defaultHeight = (height & 0x8000) || std::abs(spec.height - m_format.defaultRowHeight) < 0.01;
            if (spec.hidden || spec.customFormat || spec.customHeight || !defaultHeight) {
                if (m_s.rowSpecs.size() >= m_lim.rowSpecs) return fail(QCoreApplication::translate("Sheet", "The sheet has more rows with their own size than any real file has."));
                if (defaultHeight) spec.height = -1;
                m_s.rowSpecs.append(spec);
                ++m_s.stats.rowSpecs;
            }
            return true;
        }
        case kColInfo: {
            const quint16 first = b.u16(), last = b.u16(), width = b.u16(), xf = b.u16(), grbit = b.u16();
            if (b.bad()) return true;
            if (m_s.columns.size() >= m_lim.columnSpans) return fail(QCoreApplication::translate("Sheet", "The sheet has more column ranges than any real file has."));
            ColumnSpan c;
            c.first = first;
            c.last = std::min<quint32>(last, kMaxColumns - 1);
            c.width = width / 256.0;
            c.hidden = grbit & 1;
            c.customWidth = grbit & 2;
            c.style = xf ? style(xf) : 0;
            m_s.columns.append(c);
            ++m_s.stats.columnSpans;
            return true;
        }
        case kDefColWidth: {
            const quint16 w = b.u16();
            if (!b.bad()) m_format.baseColWidth = w;
            return true;
        }
        case kStandardWidth: {
            const quint16 w = b.u16();
            if (!b.bad() && w > 0) {
                m_standardWidth = w / 256.0;
                m_haveWidth = true;
            }
            return true;
        }
        case kDefaultRowHeight: {
            const quint16 grbit = b.u16(), height = b.u16();
            if (b.bad()) return true;
            if (height > 0) m_format.defaultRowHeight = (height & 0x7FFF) / 20.0;
            m_format.zeroHeight = grbit & 2;
            m_format.customHeight = grbit & 1;
            return true;
        }
        case kWsBool: {
            const quint16 v = b.u16();
            if (!b.bad()) {
                m_s.transitionEvaluation = v & 0x4000;
                m_s.transitionEntry = v & 0x8000;
                m_format.summaryBelow = v & 0x40;
                m_format.summaryRight = v & 0x80;
                m_format.applyStyles = v & 0x20;
            }
            readXlsPrintRecord(r.id, m_d, r.pos, r.len, m_b8, [this](const char *p, int n) { return text(p, n); }, &m_s.page);   // (and the page's fit to pages)
            return true;
        }
        case kCodeName: {
            if (!m_b8 || !m_s.codeName.isEmpty()) return true;
            const int n = b.u16();
            const bool high = b.u8() & 1;
            const char *p = b.take(qint64(n) * (high ? 2 : 1));
            if (!b.bad() && p) {
                const QString name = high ? QString::fromUtf16(reinterpret_cast<const char16_t *>(p), n) : QString::fromLatin1(p, n);
                if (isCodeName(name)) m_s.codeName = name;
            }
            return true;
        }
        case kProtect: {
            const quint16 on = b.u16();
            if (!b.bad() && on == 1) m_s.isProtected = true;
            return true;
        }
        case kMergedCells: {
            const int n = b.u16();
            for (int i = 0; i < n && b.left() >= 8; ++i) {
                const quint16 r1 = b.u16(), r2 = b.u16(), c1 = b.u16(), c2 = b.u16();
                if (m_s.mergeCount >= m_lim.merges) return fail(QCoreApplication::translate("Sheet", "The sheet has more merged ranges than any real file has."));
                ++m_s.mergeCount;
                CellRange range;
                range.row1 = std::min(r1, r2);
                range.row2 = std::max(r1, r2);
                range.col1 = std::min(c1, c2);
                range.col2 = std::max(c1, c2);
                range.valid = true;
                if (range.cellCount() >= 2) m_s.merges.append(range);   // (a range of one cell merges nothing; it is counted, as the XML form's reader counts it)
            }
            return true;
        }
        case kWindow2: {
            const quint16 grbit = b.u16();
            const quint16 top = b.u16(), left = b.u16();
            if (b.bad()) return true;
            m_view.showGridLines = grbit & 0x02;
            m_view.showHeadings = grbit & 0x04;
            m_view.frozen = grbit & 0x08;
            m_view.showZeros = grbit & 0x10;
            m_view.rightToLeft = grbit & 0x40;
            m_view.tabSelected = grbit & 0x200;
            m_view.topRow = top;
            m_view.leftCol = left;
            if (m_b8 && r.len >= 14) {
                b.skip(6);
                const quint16 scale = b.u16();
                if (!b.bad() && scale >= 10 && scale <= 400) m_wScale = scale;
            }
            return true;
        }
        case kPane: {
            const quint16 x = b.u16(), y = b.u16(), top = b.u16(), left = b.u16();
            const quint8 active = b.u8();
            if (b.bad()) return true;
            m_pane.present = true;
            m_pane.x = x;
            m_pane.y = y;
            m_pane.top = top;
            m_pane.left = left;
            m_pane.active = active;
            return true;
        }
        case kScl: {
            const quint16 num = b.u16(), denom = b.u16();
            if (b.bad() || denom == 0) return true;
            const qint64 z = qint64(num) * 100 / denom;
            if (z >= 10 && z <= 400) m_scl = int(z);
            return true;
        }
        case kSelection: {
            const quint8 pane = b.u8();
            const quint16 row = b.u16(), col = b.u16();
            if (b.bad()) return true;
            Selection sel;
            sel.row = row;
            sel.col = col;
            m_selections[pane] = sel;
            m_haveSelection = true;
            return true;
        }
        default:
            // (the printing records: the page setup, the header and footer, the margins, and the breaks)
            readXlsPrintRecord(r.id, m_d, r.pos, r.len, m_b8, [this](const char *p, int n) { return text(p, n); }, &m_s.page);
            return true;
        }
    }

    bool handleFormula(Scanner &sc, const Rec &r)
    {
        const Logical lg = joined(m_d, sc, r, true);
        Bytes b(lg.data, 0, lg.data.size());
        const quint16 row = b.u16(), col = b.u16(), xf = b.u16();
        const char *res = b.take(8);
        b.skip(m_book.m_biff < 5 ? 2 : 6);   // the flags (BIFF5 and BIFF8 then have the chain)
        const int cce = b.u16();
        if (b.bad() || !res) return true;
        Cell c = makeCell(xf);
        c.flags |= HasFormula;
        m_lastFormulaRow = row;
        m_lastFormulaCol = col;
        m_haveLastFormula = true;
        // the result
        bool wantString = false;
        quint8 rb[8];
        std::memcpy(rb, res, 8);
        if (rb[6] == 0xFF && rb[7] == 0xFF) {
            switch (rb[0]) {
            case 0: wantString = true; break;
            case 1:
                c.type = CellType::Bool;
                c.number = rb[2] ? 1 : 0;
                break;
            case 2:
                c.type = CellType::Error;
                c.number = double(int(cellErrorFromCode(rb[2])));
                break;
            case 3:
                c.type = CellType::FormulaString;
                c.number = double(m_s.texts.size());
                m_s.texts.append(QString());
                break;
            default: break;
            }
        } else {
            double v;
            std::memcpy(&v, rb, 8);
            c.type = CellType::Number;
            c.number = v;
        }
        ++m_s.formulaCells;
        if (c.type != CellType::Empty) ++m_s.storedResults;
        const QByteArray rgce = lg.data.mid(b.at(), cce);
        const QByteArray extra = b.at() + cce <= lg.data.size() ? lg.data.mid(b.at() + cce) : QByteArray();
        Formula f;
        if (rgce.size() == 5 && (quint8(rgce[0]) == 0x01 || quint8(rgce[0]) == 0x02)) {
            // one that other cells share, or part of an array or a data table: its text comes with the record that holds it
            Bytes eb(rgce);
            const bool table = quint8(rgce[0]) == 0x02;
            eb.skip(1);
            const quint32 er = eb.u16();
            const quint32 ec = eb.u16();
            m_s.formulas.append(f);
            c.formula = qint32(m_s.formulas.size() - 1);
            m_held += 48;
            m_pending.push_back({c.formula, row, col, er, ec, table});
        } else {
            XlsFormulaOptions opts;
            opts.baseRow = row;
            opts.baseCol = col;
            opts.sheet = m_index;
            opts.maxChars = m_lim.formulaChars;
            const XlsFormulaTree tree = xlsParseFormula(*m_cx, rgce, extra, opts);
            if (!charge(rgce.size() + 2 * tree.size())) return false;
            const XlsFormulaResult conv = tree.ok() ? tree.render(row, col) : XlsFormulaResult{QString(), false, tree.why().isEmpty() ? QCoreApplication::translate("Sheet", "A formula has a token this program does not read.") : tree.why()};
            if (!conv.ok()) {
                // (the result the file stored stays; the formula is not kept)
                c.flags = 0;
                ++m_s.stats.unreadFormulas;
                --m_s.formulaCells;
                if (c.type != CellType::Empty) --m_s.storedResults;
            } else {
                m_s.stats.longestFormula = std::max<qint64>(m_s.stats.longestFormula, conv.text.size());
                m_s.stats.expandedFormulaChars += conv.text.size();
                if (m_s.stats.expandedFormulaChars > m_lim.expandedFormulaChars) return fail(QCoreApplication::translate("Sheet", "The formulas, all together, are longer than any real file has."));
                m_s.formulaTexts.append(conv.text);
                f.text = qint32(m_s.formulaTexts.size() - 1);
                m_s.formulas.append(f);
                c.formula = qint32(m_s.formulas.size() - 1);
                m_held += conv.text.size() * 2 + 48;
            }
        }
        if (wantString) {
            m_heldCell = c;
            m_heldRow = row;
            m_heldCol = col;
            m_holding = true;
            return true;
        }
        return addCell(row, col, c);
    }

    CellRange readRefU(Bytes &b) const
    {
        CellRange rg;
        const quint16 r1 = b.u16(), r2 = b.u16();
        const quint8 c1 = b.u8(), c2 = b.u8();
        rg.row1 = std::min(r1, r2);
        rg.row2 = std::max(r1, r2);
        rg.col1 = std::min(c1, c2);
        rg.col2 = std::max(c1, c2);
        rg.valid = !b.bad();
        return rg;
    }

    // The cells that share a formula name the cell whose record it follows (not always the first of the range).
    void registerShared(const SharedDef &def)
    {
        if (m_haveLastFormula && def.range.contains(m_lastFormulaRow, m_lastFormulaCol)) m_shared.insert(key(m_lastFormulaRow, m_lastFormulaCol), def);
        if (!m_shared.contains(key(def.range.row1, def.range.col1))) m_shared.insert(key(def.range.row1, def.range.col1), def);
    }

    bool handleShared(Scanner &sc, const Rec &r)
    {
        const Logical lg = joined(m_d, sc, r, true);
        Bytes b(lg.data, 0, lg.data.size());
        SharedDef def;
        def.range = readRefU(b);
        b.skip(2);
        const int cce = b.u16();
        if (b.bad() || !def.range.valid || b.left() < cce) return true;
        if (m_shared.size() >= m_lim.sharedFormulas) return fail(QCoreApplication::translate("Sheet", "The sheet has more shared formulas than any real file has."));
        if (def.range.cellCount() > m_lim.sharedRangeCells) return fail(QCoreApplication::translate("Sheet", "A shared formula covers a range larger than any real file has."));
        const QByteArray rgce = lg.data.mid(b.at(), cce);
        const QByteArray extra = lg.data.mid(b.at() + cce);
        XlsFormulaOptions opts;
        opts.relative = true;
        opts.sheet = m_index;
        opts.maxChars = m_lim.formulaChars;
        // read once; written for the first cell of the range and the last (a relative reference that leaves the sheet there wraps differently from one that does not)
        const XlsFormulaTree tree = xlsParseFormula(*m_cx, rgce, extra, opts);
        if (!charge(rgce.size() + 3 * tree.size())) return false;
        const XlsFormulaResult first = tree.ok() ? tree.render(def.range.row1, def.range.col1) : XlsFormulaResult{QString(), false, QStringLiteral("x")};
        if (!first.ok()) {
            // none of its cells can have it
            registerShared(def);
            return true;
        }
        const XlsFormulaResult last = tree.render(def.range.row2, def.range.col2);
        def.expand = first.outside || !last.ok() || last.outside;
        if (def.expand) {
            def.tree = tree;
        } else {
            m_s.stats.longestFormula = std::max<qint64>(m_s.stats.longestFormula, first.text.size());
            m_s.formulaTexts.append(first.text);
            def.text = qint32(m_s.formulaTexts.size() - 1);
            m_held += first.text.size() * 2 + 48;
        }
        ++m_s.stats.sharedFormulas;
        m_s.stats.largestSharedRange = std::max(m_s.stats.largestSharedRange, def.range.cellCount());
        registerShared(def);
        return true;
    }

    bool handleArray(Scanner &sc, const Rec &r)
    {
        const Logical lg = joined(m_d, sc, r, true);
        Bytes b(lg.data, 0, lg.data.size());
        ArrayDef def;
        def.range = readRefU(b);
        b.skip(6);
        const int cce = b.u16();
        if (b.bad() || !def.range.valid || b.left() < cce) return true;
        const QByteArray rgce = lg.data.mid(b.at(), cce);
        const QByteArray extra = lg.data.mid(b.at() + cce);
        XlsFormulaOptions opts;
        opts.baseRow = def.range.row1;
        opts.baseCol = def.range.col1;
        opts.sheet = m_index;
        opts.maxChars = m_lim.formulaChars;
        const XlsFormulaTree tree = xlsParseFormula(*m_cx, rgce, extra, opts);
        if (!charge(rgce.size() + 2 * tree.size())) return false;
        const XlsFormulaResult conv = tree.ok() ? tree.render(def.range.row1, def.range.col1) : XlsFormulaResult{QString(), false, QStringLiteral("x")};
        if (conv.ok()) {
            m_s.stats.longestFormula = std::max<qint64>(m_s.stats.longestFormula, conv.text.size());
            m_s.stats.expandedFormulaChars += conv.text.size();
            m_s.formulaTexts.append(conv.text);
            def.text = qint32(m_s.formulaTexts.size() - 1);
            m_s.ranges.append(def.range);
            def.rangeIndex = qint32(m_s.ranges.size() - 1);
            m_held += conv.text.size() * 2 + 64;
        }
        if (m_haveLastFormula && def.range.contains(m_lastFormulaRow, m_lastFormulaCol)) m_arrays.insert(key(m_lastFormulaRow, m_lastFormulaCol), def);
        if (!m_arrays.contains(key(def.range.row1, def.range.col1))) m_arrays.insert(key(def.range.row1, def.range.col1), def);
        return true;
    }

    bool handleTable(const Rec &r)
    {
        Bytes b(m_d, r.pos, r.pos + r.len);
        TableDef def;
        def.range = readRefU(b);
        const quint16 grbit = b.u16();
        const quint16 r1 = b.u16(), c1 = b.u16(), r2 = b.u16(), c2 = b.u16();
        if (b.bad() || !def.range.valid) return true;
        // as the formula of a table is written: its row input cell, then its column input cell; a table of one input has the other empty
        const bool twoInputs = grbit & 0x08, rowInput = grbit & 0x04;
        QString text = QStringLiteral("TABLE(");
        if (twoInputs) text += cellName(r1, c1) + QLatin1Char(',') + cellName(r2, c2);
        else if (rowInput) text += cellName(r1, c1) + QLatin1Char(',');
        else text += QLatin1Char(',') + cellName(r1, c1);
        text += QLatin1Char(')');
        m_s.formulaTexts.append(text);
        def.text = qint32(m_s.formulaTexts.size() - 1);
        m_s.ranges.append(def.range);
        def.rangeIndex = qint32(m_s.ranges.size() - 1);
        m_held += 160;
        if (m_haveLastFormula && def.range.contains(m_lastFormulaRow, m_lastFormulaCol)) m_tables.insert(key(m_lastFormulaRow, m_lastFormulaCol), def);
        if (!m_tables.contains(key(def.range.row1, def.range.col1))) m_tables.insert(key(def.range.row1, def.range.col1), def);
        return true;
    }

    // The cells that held only a pointer to a shared formula, an array, or a data table get what they point to.
    bool resolveExpressions()
    {
        qint64 settled = 0;
        for (const Pending &p : m_pending) {
            // (the read can be stopped here as it can while the records are read)
            if (m_progress && ++settled % 4096 == 0 && !m_progress(m_cells + settled)) return fail(QCoreApplication::translate("Sheet", "The read was stopped."));
            Cell *c = m_s.cells.findMutable(p.row, p.col);
            if (!c || c->formula != p.formula) continue;
            auto plain = [&]() {
                c->flags &= quint8(~(HasFormula | SharedFormula | ArrayFormula | DataTable));
                c->formula = -1;
                --m_s.formulaCells;
                if (c->type != CellType::Empty) --m_s.storedResults;
            };
            Formula &f = m_s.formulas[p.formula];
            const quint32 k = key(p.expRow, p.expCol);
            if (p.table) {
                const auto it = m_tables.constFind(k);
                if (it != m_tables.cend() && p.row == p.expRow && p.col == p.expCol) {
                    c->flags |= DataTable;
                    f.text = it->text;
                    f.range = it->rangeIndex;
                    m_s.stats.expandedFormulaChars += m_s.formulaTexts[it->text].size();
                } else {
                    plain();
                }
                continue;
            }
            const auto sh = m_shared.constFind(k);
            if (sh != m_shared.cend() && sh->range.contains(p.row, p.col)) {
                if (!sh->expand && sh->text >= 0) {
                    c->flags |= SharedFormula;
                    f.text = sh->text;
                    f.dRow = qint32(qint64(p.row) - sh->range.row1);
                    f.dCol = qint32(qint64(p.col) - sh->range.col1);
                    m_s.stats.expandedFormulaChars += m_s.formulaTexts[sh->text].size();
                    if (m_s.stats.expandedFormulaChars > m_lim.expandedFormulaChars) return fail(QCoreApplication::translate("Sheet", "The formulas, all together, are longer than any real file has."));
                } else if (sh->expand) {
                    // (written for this cell from the tree the formula was read into once)
                    if (!charge(sh->tree.size())) return false;
                    const XlsFormulaResult conv = sh->tree.render(p.row, p.col);
                    if (conv.ok()) {
                        m_s.formulaTexts.append(conv.text);
                        f.text = qint32(m_s.formulaTexts.size() - 1);
                        m_held += conv.text.size() * 2 + 48;
                        m_s.stats.expandedFormulaChars += conv.text.size();
                        if (m_s.stats.expandedFormulaChars > m_lim.expandedFormulaChars) return fail(QCoreApplication::translate("Sheet", "The formulas, all together, are longer than any real file has."));
                        if (m_held > m_lim.sheetBytes) return fail(QCoreApplication::translate("Sheet", "The sheet is larger than any real file's."));
                    } else {
                        plain();
                        ++m_s.stats.unreadFormulas;
                    }
                } else {
                    plain();
                    ++m_s.stats.unreadFormulas;
                }
                continue;
            }
            const auto ar = m_arrays.constFind(k);
            if (ar != m_arrays.cend() && ar->range.contains(p.row, p.col)) {
                if (p.row == p.expRow && p.col == p.expCol && ar->text >= 0) {
                    c->flags |= ArrayFormula;
                    f.text = ar->text;
                    f.range = ar->rangeIndex;
                } else {
                    plain();
                    if (ar->text < 0 && p.row == p.expRow && p.col == p.expCol) ++m_s.stats.unreadFormulas;
                }
                continue;
            }
            plain();
            ++m_s.stats.unreadFormulas;
        }
        m_pending.clear();
        return true;
    }
};

QVector<XlsBook::EmbeddedRef> XlsBook::embeddedObjects() const
{
    QVector<EmbeddedRef> out;
    for (int sheet = 0; sheet < m_pictures.size(); ++sheet)
        for (const XlsSheetPicture &p : m_pictures[sheet])
            if (p.shape.ole && sheet < m_media.size() && p.media >= 0 && p.media < m_media[sheet].size()) out.append({p.shape.oleKey, p.shape.oleClass, m_media[sheet][p.media]});
    return out;
}

bool XlsBook::readSheet(int index, const Limits &limits, const std::function<bool(qint64)> &progress, Sheet *out, const XlsOleStorages *storages) const
{
    *out = Sheet();
    if (index < 0 || index >= m_places.size()) {
        out->error = QCoreApplication::translate("Sheet", "There is no such sheet.");
        return false;
    }
    XlsSheetReader reader(*this, index, limits, progress, out);
    reader.setStorages(storages);
    return reader.run(m_places[index]);
}

} // namespace jp::office::sheet

namespace jp::office::sheet {
qint64 xlsNoteChecksForTest() { return g_noteChecks.load(); }
qint64 xlsNoteShapeCharsForTest() { return g_noteShapeChars.load(); }
} // namespace jp::office::sheet
