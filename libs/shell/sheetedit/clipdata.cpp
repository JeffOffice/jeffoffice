#include "sheetedit/clipdata.h"

#include "sheet/links.h"
#include "sheet/notes.h"

#include <QBuffer>
#include "core/syslocale.h"
#include <QCoreApplication>
#include <QDate>
#include <QDataStream>
#include <QRegularExpression>

#include <cmath>
#include <optional>

namespace jp::crunch {

using jp::office::sheet::Calculation;
using jp::office::sheet::CellRange;
using jp::calc::Value;

namespace {

constexpr quint32 kMagic = 0x4A434C50;   // "JCLP"
constexpr quint32 kVersion = 1;

void writeValue(QDataStream &s, const Value &v)
{
    s << qint32(v.kind());
    switch (v.kind()) {
    case Value::Kind::Number: s << v.number(); break;
    case Value::Kind::Bool: s << qint32(v.boolean() ? 1 : 0); break;
    case Value::Kind::Error: s << qint32(int(v.errorKind())); break;
    case Value::Kind::Text: s << v.text(); break;
    default: break;
    }
}

bool readValue(QDataStream &s, Value *out)
{
    qint32 kind = 0;
    s >> kind;
    switch (Value::Kind(kind)) {
    case Value::Kind::Number: {
        double n = 0;
        s >> n;
        *out = Value::number(n);
        break;
    }
    case Value::Kind::Bool: {
        qint32 b = 0;
        s >> b;
        *out = Value::boolean(b != 0);
        break;
    }
    case Value::Kind::Error: {
        qint32 e = 0;
        s >> e;
        *out = Value::error(jp::calc::ErrorKind(e));
        break;
    }
    case Value::Kind::Text: {
        QString t;
        s >> t;
        *out = Value::text(t);
        break;
    }
    default: *out = Value(); break;
    }
    return s.status() == QDataStream::Ok;
}


constexpr quint32 kLooksTag = 0x4C4F4F4B;   // "LOOK": what follows the rules when the copy holds looks (a row count of a block is never this large, so a reader can tell it from one)

using jp::office::sheet::BorderSide;
using jp::office::sheet::BorderStyle;
using jp::office::sheet::ColorSpec;
using jp::office::sheet::FillSpec;
using jp::office::sheet::FormatChange;
using jp::office::sheet::GradientStop;

template <class T, class Put> void putOptional(QDataStream &s, const std::optional<T> &o, Put put)
{
    s << quint8(o.has_value() ? 1 : 0);
    if (o) put(s, *o);
}

void putColor(QDataStream &s, const ColorSpec &c) { s << quint8(c.kind) << c.rgb << c.index << c.tint; }

void putFill(QDataStream &s, const FillSpec &f)
{
    s << quint8(f.pattern) << f.gradient << f.path << f.degree << f.left << f.right << f.top << f.bottom;
    putColor(s, f.fg);
    putColor(s, f.bg);
    s << quint32(f.stops.size());
    for (const GradientStop &g : f.stops) {
        s << g.position;
        putColor(s, g.color);
    }
}

void putSide(QDataStream &s, const BorderSide &b)
{
    s << quint8(b.style);
    putColor(s, b.color);
}

void putLook(QDataStream &s, const FormatChange &l)
{
    auto str = [](QDataStream &o, const QString &v) { o << v; };
    auto flag = [](QDataStream &o, bool v) { o << v; };
    auto byte = [](QDataStream &o, auto v) { o << quint8(v); };
    auto integer = [](QDataStream &o, int v) { o << qint32(v); };
    putOptional(s, l.fontName, str);
    putOptional(s, l.fontSize, [](QDataStream &o, double v) { o << v; });
    putOptional(s, l.bold, flag);
    putOptional(s, l.italic, flag);
    putOptional(s, l.strike, flag);
    putOptional(s, l.underline, byte);
    putOptional(s, l.vertAlign, byte);
    putOptional(s, l.fontColor, putColor);
    putOptional(s, l.fontFamily, integer);
    putOptional(s, l.fontScheme, str);
    putOptional(s, l.fill, putFill);
    putOptional(s, l.left, putSide);
    putOptional(s, l.right, putSide);
    putOptional(s, l.top, putSide);
    putOptional(s, l.bottom, putSide);
    putOptional(s, l.diagonal, putSide);
    putOptional(s, l.diagonalUp, flag);
    putOptional(s, l.diagonalDown, flag);
    putOptional(s, l.numberFormat, str);
    putOptional(s, l.horizontal, byte);
    putOptional(s, l.vertical, byte);
    putOptional(s, l.wrap, flag);
    putOptional(s, l.shrink, flag);
    putOptional(s, l.indent, integer);
    putOptional(s, l.rotation, integer);
    putOptional(s, l.readingOrder, integer);
    putOptional(s, l.locked, flag);
    putOptional(s, l.formulaHidden, flag);
    putOptional(s, l.language, str);
    putOptional(s, l.noProof, flag);
}

// What a look written by putLook has at least: the byte that says whether each of its fields is there.
constexpr qint64 kLeastLookBytes = 30;

bool getOptional(QDataStream &s, bool *has)
{
    quint8 b = 0;
    s >> b;
    *has = b == 1;
    return s.status() == QDataStream::Ok && b <= 1;
}

bool getText(QDataStream &s, QString *out)
{
    s >> *out;
    return s.status() == QDataStream::Ok && out->size() <= kMaxClipLookText;
}

bool getColor(QDataStream &s, ColorSpec *c)
{
    quint8 kind = 0;
    s >> kind >> c->rgb >> c->index >> c->tint;
    if (s.status() != QDataStream::Ok || kind > quint8(ColorSpec::Kind::Auto) || c->rgb > 0xFFFFFF || !(c->tint >= -1 && c->tint <= 1)) return false;
    if (c->index < 0 || c->index > 1000) return false;
    c->kind = ColorSpec::Kind(kind);
    return true;
}

bool getFill(QDataStream &s, FillSpec *f)
{
    quint8 pattern = 0;
    quint32 stops = 0;
    s >> pattern >> f->gradient >> f->path >> f->degree >> f->left >> f->right >> f->top >> f->bottom;
    if (s.status() != QDataStream::Ok || pattern > quint8(jp::office::sheet::PatternKind::Gray0625)) return false;
    f->pattern = jp::office::sheet::PatternKind(pattern);
    for (const double d : {f->degree, f->left, f->right, f->top, f->bottom})
        if (!std::isfinite(d)) return false;
    if (!getColor(s, &f->fg) || !getColor(s, &f->bg)) return false;
    s >> stops;
    if (s.status() != QDataStream::Ok || stops > quint32(jp::office::sheet::kMaxGradientStops) || qint64(stops) * 22 > s.device()->size() - s.device()->pos()) return false;
    for (quint32 i = 0; i < stops; ++i) {
        GradientStop g;
        s >> g.position;
        if (s.status() != QDataStream::Ok || !std::isfinite(g.position) || !getColor(s, &g.color)) return false;
        f->stops.push_back(g);
    }
    return true;
}

bool getSide(QDataStream &s, BorderSide *b)
{
    quint8 style = 0;
    s >> style;
    if (s.status() != QDataStream::Ok || style > quint8(BorderStyle::SlantDashDot)) return false;
    b->style = BorderStyle(style);
    return getColor(s, &b->color);
}

bool getLook(QDataStream &s, FormatChange *l)
{
    bool has = false;
    auto text = [&](std::optional<QString> *o) {
        if (!getOptional(s, &has)) return false;
        if (has) {
            QString v;
            if (!getText(s, &v)) return false;
            *o = v;
        }
        return true;
    };
    auto flag = [&](std::optional<bool> *o) {
        if (!getOptional(s, &has)) return false;
        if (has) {
            bool v = false;
            s >> v;
            if (s.status() != QDataStream::Ok) return false;
            *o = v;
        }
        return true;
    };
    // a number held in a byte, no more than `most`
    auto byte = [&](auto *o, quint8 most) {
        if (!getOptional(s, &has)) return false;
        if (has) {
            quint8 v = 0;
            s >> v;
            if (s.status() != QDataStream::Ok || v > most) return false;
            using T = typename std::remove_reference_t<decltype(*o)>::value_type;
            *o = T(v);
        }
        return true;
    };
    auto integer = [&](std::optional<qint32> *o, qint32 low, qint32 high) {
        if (!getOptional(s, &has)) return false;
        if (has) {
            qint32 v = 0;
            s >> v;
            if (s.status() != QDataStream::Ok || v < low || v > high) return false;
            *o = v;
        }
        return true;
    };
    auto integerOf = [&](std::optional<int> *o, int low, int high) {
        std::optional<qint32> v;
        if (!integer(&v, low, high)) return false;
        if (v) *o = int(*v);
        return true;
    };
    auto side = [&](std::optional<BorderSide> *o) {
        if (!getOptional(s, &has)) return false;
        if (has) {
            BorderSide b;
            if (!getSide(s, &b)) return false;
            *o = b;
        }
        return true;
    };
    if (!text(&l->fontName)) return false;
    if (!getOptional(s, &has)) return false;
    if (has) {
        double v = 0;
        s >> v;
        if (s.status() != QDataStream::Ok || !(v >= 1 && v <= 409.5)) return false;
        l->fontSize = v;
    }
    if (!flag(&l->bold) || !flag(&l->italic) || !flag(&l->strike)) return false;
    if (!byte(&l->underline, quint8(jp::office::sheet::Underline::DoubleAccounting)) || !byte(&l->vertAlign, 2)) return false;
    if (!getOptional(s, &has)) return false;
    if (has) {
        ColorSpec c;
        if (!getColor(s, &c)) return false;
        l->fontColor = c;
    }
    std::optional<qint32> family;
    if (!integer(&family, -1, 255)) return false;
    l->fontFamily = family;
    if (!text(&l->fontScheme)) return false;
    if (!getOptional(s, &has)) return false;
    if (has) {
        FillSpec f;
        if (!getFill(s, &f)) return false;
        l->fill = f;
    }
    if (!side(&l->left) || !side(&l->right) || !side(&l->top) || !side(&l->bottom) || !side(&l->diagonal)) return false;
    if (!flag(&l->diagonalUp) || !flag(&l->diagonalDown) || !text(&l->numberFormat)) return false;
    if (!byte(&l->horizontal, quint8(jp::office::sheet::HAlign::Distributed)) || !byte(&l->vertical, quint8(jp::office::sheet::VAlign::Distributed))) return false;
    if (!flag(&l->wrap) || !flag(&l->shrink) || !integerOf(&l->indent, 0, 255) || !integerOf(&l->rotation, 0, 255) || !integerOf(&l->readingOrder, 0, 2)) return false;
    return flag(&l->locked) && flag(&l->formulaHidden) && text(&l->language) && flag(&l->noProof);
}

constexpr quint32 kLinksTag = 0x4C494E4B;   // "LINK": the links of the cells of a copy, after its conditional formats
constexpr quint32 kCondsTag = 0x434F4E44;   // "COND": the conditional formats of a copy, after its looks

using jp::office::sheet::CondRule;
using jp::office::sheet::CondValue;
using jp::office::sheet::DifferentialFormat;

void putCond(QDataStream &s, const ClipCond &c)
{
    const CondRule &r = c.rule;
    s << quint8(r.type) << quint8(r.op) << r.stopIfTrue << r.formula1 << r.formula2 << r.text << r.timePeriod << qint32(r.rank) << r.percent << r.bottom << r.above << r.equalAverage << qint32(r.stdDev);
    s << quint32(r.values.size());
    for (const CondValue &v : r.values) s << quint8(v.type) << v.value << v.gte;
    s << quint32(r.colors.size());
    for (const ColorSpec &k : r.colors) putColor(s, k);
    s << r.iconSet << r.reverse << r.showValue << qint32(r.minLength) << qint32(r.maxLength) << r.gradient << r.border << r.negativeSameColor << quint8(r.axis) << r.rightToLeft;
    for (const ColorSpec *k : {&r.negativeColor, &r.borderColor, &r.negativeBorderColor, &r.axisColor}) putColor(s, *k);
    s << c.anchorRow << c.anchorCol << quint32(r.ranges.size());
    for (const CellRange &p : r.ranges) s << p.row1 << p.col1 << p.row2 << p.col2;
    const DifferentialFormat &d = c.look;
    auto flag = [](QDataStream &o, bool v) { o << v; };
    putOptional(s, d.bold, flag);
    putOptional(s, d.italic, flag);
    putOptional(s, d.strike, flag);
    putOptional(s, d.underline, [](QDataStream &o, jp::office::sheet::Underline v) { o << quint8(v); });
    putColor(s, d.fontColor);
    s << d.hasFill << d.hasBorder;
    if (d.hasFill) putFill(s, d.fill);
    if (d.hasBorder) {
        for (const BorderSide *b : {&d.border.left, &d.border.right, &d.border.top, &d.border.bottom, &d.border.diagonal}) putSide(s, *b);
        s << d.border.diagonalUp << d.border.diagonalDown;
    }
    putOptional(s, d.numberFormat, [](QDataStream &o, const QString &v) { o << v; });
}

// What a rule written by putCond has at least (its fixed fields, with empty texts and lists).
constexpr qint64 kLeastCondBytes = 120;

bool getCond(QDataStream &s, ClipCond *out)
{
    CondRule &r = out->rule;
    quint8 type = 0, op = 0, axis = 0;
    qint32 rank = 0, stdDev = 0, minLength = 0, maxLength = 0;
    quint32 values = 0, colors = 0, places = 0;
    s >> type >> op >> r.stopIfTrue >> r.formula1 >> r.formula2 >> r.text >> r.timePeriod >> rank >> r.percent >> r.bottom >> r.above >> r.equalAverage >> stdDev >> values;
    if (s.status() != QDataStream::Ok || type > quint8(CondRule::Type::AboveAverage) || op > quint8(CondRule::Operator::NotBetween) || r.formula1.size() > kMaxClipCondFormula
        || r.formula2.size() > kMaxClipCondFormula || r.text.size() > kMaxClipCondFormula || r.timePeriod.size() > kMaxClipLookText || values > quint32(kMaxClipCondValues) || rank < 0 || rank > 1000000
        || stdDev < 0 || stdDev > 1000)
        return false;
    r.type = CondRule::Type(type);
    r.op = CondRule::Operator(op);
    r.rank = rank;
    r.stdDev = stdDev;
    for (quint32 i = 0; i < values; ++i) {
        CondValue v;
        quint8 vt = 0;
        s >> vt >> v.value >> v.gte;
        if (s.status() != QDataStream::Ok || vt > quint8(CondValue::Type::AutoMax) || v.value.size() > kMaxClipCondFormula) return false;
        v.type = CondValue::Type(vt);
        r.values.push_back(v);
    }
    s >> colors;
    if (s.status() != QDataStream::Ok || colors > quint32(kMaxClipCondValues)) return false;
    for (quint32 i = 0; i < colors; ++i) {
        ColorSpec k;
        if (!getColor(s, &k)) return false;
        r.colors.push_back(k);
    }
    s >> r.iconSet >> r.reverse >> r.showValue >> minLength >> maxLength >> r.gradient >> r.border >> r.negativeSameColor >> axis >> r.rightToLeft;
    if (s.status() != QDataStream::Ok || r.iconSet.size() > kMaxClipLookText || minLength < 0 || minLength > 100 || maxLength < 0 || maxLength > 100 || axis > quint8(CondRule::Axis::None)) return false;
    r.minLength = minLength;
    r.maxLength = maxLength;
    r.axis = CondRule::Axis(axis);
    for (ColorSpec *k : {&r.negativeColor, &r.borderColor, &r.negativeBorderColor, &r.axisColor})
        if (!getColor(s, k)) return false;
    s >> out->anchorRow >> out->anchorCol >> places;
    if (s.status() != QDataStream::Ok || out->anchorRow >= jp::calc::kGridRows || out->anchorCol >= jp::calc::kGridCols || places == 0 || places > quint32(kMaxClipCondPlaces)
        || qint64(places) * 16 > s.device()->size() - s.device()->pos())
        return false;
    for (quint32 i = 0; i < places; ++i) {
        CellRange p;
        s >> p.row1 >> p.col1 >> p.row2 >> p.col2;
        p.valid = true;
        if (s.status() != QDataStream::Ok || p.row1 > p.row2 || p.col1 > p.col2 || p.row2 >= jp::calc::kGridRows || p.col2 >= jp::calc::kGridCols) return false;
        r.ranges.push_back(p);
    }
    DifferentialFormat &d = out->look;
    bool has = false;
    auto flag = [&](std::optional<bool> *o) {
        if (!getOptional(s, &has)) return false;
        if (has) {
            bool v = false;
            s >> v;
            if (s.status() != QDataStream::Ok) return false;
            *o = v;
        }
        return true;
    };
    if (!flag(&d.bold) || !flag(&d.italic) || !flag(&d.strike) || !getOptional(s, &has)) return false;
    if (has) {
        quint8 u = 0;
        s >> u;
        if (s.status() != QDataStream::Ok || u > quint8(jp::office::sheet::Underline::DoubleAccounting)) return false;
        d.underline = jp::office::sheet::Underline(u);
    }
    if (!getColor(s, &d.fontColor)) return false;
    s >> d.hasFill >> d.hasBorder;
    if (s.status() != QDataStream::Ok) return false;
    if (d.hasFill && !getFill(s, &d.fill)) return false;
    if (d.hasBorder) {
        for (BorderSide *b : {&d.border.left, &d.border.right, &d.border.top, &d.border.bottom, &d.border.diagonal})
            if (!getSide(s, b)) return false;
        s >> d.border.diagonalUp >> d.border.diagonalDown;
        if (s.status() != QDataStream::Ok) return false;
    }
    if (!getOptional(s, &has)) return false;
    if (has) {
        QString v;
        if (!getText(s, &v)) return false;
        d.numberFormat = v;
    }
    return true;
}

bool readLooks(QDataStream &s, const QByteArray &bytes, ClipData *out)
{
    ClipData &d = *out;
    quint32 looks = 0;
    s >> d.looksLeftOut >> d.themeKey >> looks;
    if (s.status() != QDataStream::Ok || d.themeKey.size() > 4 * kMaxClipLookText || looks > quint32(kMaxClipLooks) || qint64(looks) * (kLeastLookBytes + 1) > bytes.size() - s.device()->pos()) return false;
    for (quint32 i = 0; i < looks; ++i) {
        FormatChange look, resolved;
        bool hasResolved = false;
        if (!getLook(s, &look)) return false;
        s >> hasResolved;
        if (s.status() != QDataStream::Ok) return false;
        if (hasResolved) {
            if (!getLook(s, &resolved)) return false;
        } else {
            resolved = look;
        }
        d.looks.push_back(std::move(look));
        d.resolvedLooks.push_back(std::move(resolved));
    }
    if (qint64(d.cells.size()) * 4 > bytes.size() - s.device()->pos()) return false;
    for (ClipCell &c : d.cells) {
        qint32 at = -1;
        s >> at;
        if (s.status() != QDataStream::Ok || at < -1 || at >= qint32(looks)) return false;
        c.look = at;
    }
    return true;
}

bool sameLook(const FormatChange &a, const FormatChange &b)
{
    QByteArray x, y;
    QDataStream sx(&x, QIODevice::WriteOnly), sy(&y, QIODevice::WriteOnly);
    sx.setVersion(QDataStream::Qt_6_0);
    sy.setVersion(QDataStream::Qt_6_0);
    putLook(sx, a);
    putLook(sy, b);
    return x == y;
}

} // namespace

QByteArray ClipData::toBytes() const
{
    QByteArray bytes;
    QDataStream s(&bytes, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_6_0);
    s << kMagic << kVersion << token << serial << qint32(sheet) << source.row1 << source.col1 << source.row2 << source.col2 << rows << cols << cut << quint32(cells.size());
    for (const ClipCell &c : cells) {
        s << c.dRow << c.dCol << c.content.exists << c.content.isFormula << c.content.formula << c.content.style << c.formatCode << c.content.hasStored;
        writeValue(s, c.content.value);
        writeValue(s, c.shown);
        if (c.content.hasStored) writeValue(s, c.content.stored);
    }
    s << quint32(merges.size());
    for (const CellRange &m : merges) s << m.row1 << m.col1 << m.row2 << m.col2;
    // (after the merges, so that a reader that stops there reads the rest as it always did)
    s << quint32(notes.size());
    for (const ClipNote &n : notes) s << n.dRow << n.dCol << n.text << n.author << n.shown;
    s << quint32(columnWidths.size());
    for (const double w : columnWidths) s << w;
    // (after the widths, for the same reason)
    s << quint32(threads.size());
    for (const ClipThread &t : threads) {
        s << t.dRow << t.dCol << t.shown << quint32(t.comments.size());
        for (const ClipThreadComment &c : t.comments) s << c.author << c.userId << c.providerId << c.personId << c.time << c.text << c.done << c.parent;
    }
    // (after the threads, for the same reason)
    s << quint32(rowOffsets.size());
    for (const quint32 o : rowOffsets) s << o;
    // (after the offsets, for the same reason)
    s << quint32(rules.size()) << rulesLeftOut;
    for (const ClipRule &r : rules) {
        const jp::office::sheet::Validation &v = r.rule;
        s << quint8(v.type) << quint8(v.style) << quint8(v.compare) << v.allowBlank << v.dropDown << v.showError << v.showInput << v.errorTitle << v.error << v.promptTitle << v.prompt << v.formula1 << v.formula2
          << r.anchorRow << r.anchorCol << quint32(v.ranges.size());
        for (const CellRange &p : v.ranges) s << p.row1 << p.col1 << p.row2 << p.col2;
    }
    // (after the rules, and only when they reach past the cells: a copy whose rules lie in its cells is the bytes it always was)
    if (rulesRows() != rows || rulesCols() != cols) s << rulesRows() << rulesCols();
    // (after all of it, and only when a cell has a look: a copy of cells without looks is the bytes it always was)
    if (!looks.empty() || looksLeftOut) {
        s << kLooksTag << looksLeftOut << themeKey << quint32(looks.size());
        for (size_t i = 0; i < looks.size(); ++i) {
            putLook(s, looks[i]);
            const bool resolved = i < resolvedLooks.size() && !sameLook(looks[i], resolvedLooks[i]);
            s << resolved;
            if (resolved) putLook(s, resolvedLooks[i]);
        }
        for (const ClipCell &c : cells) s << qint32(c.look);
    }
    if (!conds.empty() || condsLeftOut) {
        s << kCondsTag << condsLeftOut << quint32(conds.size());
        for (const ClipCond &c : conds) putCond(s, c);
    }
    // (after the conditional formats, and only when the cells have links)
    if (!links.empty()) {
        s << kLinksTag << quint32(links.size());
        for (const ClipLink &l : links) s << l.place.row1 << l.place.col1 << l.place.row2 << l.place.col2 << l.target << l.location << l.display << l.tip;
    }
    return bytes;
}

bool ClipData::fromBytes(const QByteArray &bytes, ClipData *out)
{
    // (what the bytes say is not believed: the sizes are held to the grid and to the bytes there are, before anything is made from them)
    QDataStream s(bytes);
    s.setVersion(QDataStream::Qt_6_0);
    quint32 magic = 0, version = 0, count = 0;
    qint32 sheetIndex = 0;
    ClipData d;
    s >> magic >> version;
    if (magic != kMagic || version != kVersion) return false;
    s >> d.token >> d.serial >> sheetIndex >> d.source.row1 >> d.source.col1 >> d.source.row2 >> d.source.col2 >> d.rows >> d.cols >> d.cut >> count;
    d.sheet = sheetIndex;
    d.source.valid = true;
    if (s.status() != QDataStream::Ok || sheetIndex < 0) return false;
    if (d.rows == 0 || d.cols == 0 || d.rows > jp::calc::kGridRows || d.cols > jp::calc::kGridCols) return false;
    if (d.source.row1 > d.source.row2 || d.source.col1 > d.source.col2 || d.source.row2 >= jp::calc::kGridRows || d.source.col2 >= jp::calc::kGridCols) return false;
    // each cell takes at least this many bytes (its place, flags, an empty formula and format code, and two values), and there can be no more cells than the block has
    constexpr qint64 kLeastCellBytes = 28, kLeastMergeBytes = 16;
    const qint64 left = bytes.size() - s.device()->pos();
    if (qint64(count) > left / kLeastCellBytes || qint64(count) > qint64(d.rows) * qint64(d.cols)) return false;
    for (quint32 i = 0; i < count; ++i) {
        ClipCell c;
        s >> c.dRow >> c.dCol >> c.content.exists >> c.content.isFormula >> c.content.formula >> c.content.style >> c.formatCode >> c.content.hasStored;
        if (s.status() != QDataStream::Ok || c.dRow >= d.rows || c.dCol >= d.cols) return false;
        if (!readValue(s, &c.content.value) || !readValue(s, &c.shown)) return false;
        if (c.content.hasStored && !readValue(s, &c.content.stored)) return false;
        d.cells.push_back(std::move(c));
    }
    quint32 merges = 0;
    s >> merges;
    if (s.status() != QDataStream::Ok || qint64(merges) > (bytes.size() - s.device()->pos()) / kLeastMergeBytes) return false;
    for (quint32 i = 0; i < merges; ++i) {
        CellRange m;
        s >> m.row1 >> m.col1 >> m.row2 >> m.col2;
        m.valid = true;
        if (s.status() != QDataStream::Ok || m.row1 > m.row2 || m.col1 > m.col2 || m.row2 >= d.rows || m.col2 >= d.cols) return false;
        d.merges.push_back(m);
    }
    if (s.status() != QDataStream::Ok) return false;
    if (!s.atEnd()) {
        quint32 notes = 0, widths = 0;
        s >> notes;
        constexpr qint64 kLeastNoteBytes = 17;
        if (s.status() != QDataStream::Ok || qint64(notes) > (bytes.size() - s.device()->pos()) / kLeastNoteBytes || qint64(notes) > qint64(d.rows) * qint64(d.cols)) return false;
        for (quint32 i = 0; i < notes; ++i) {
            ClipNote n;
            s >> n.dRow >> n.dCol >> n.text >> n.author >> n.shown;
            if (s.status() != QDataStream::Ok || n.dRow >= d.rows || n.dCol >= d.cols) return false;
            d.notes.push_back(std::move(n));
        }
        s >> widths;
        if (s.status() != QDataStream::Ok || widths > d.cols || qint64(widths) * 8 > bytes.size() - s.device()->pos()) return false;
        for (quint32 i = 0; i < widths; ++i) {
            double w = 0;
            s >> w;
            d.columnWidths.push_back(w);
        }
        if (s.status() != QDataStream::Ok) return false;
    }
    if (!s.atEnd()) {
        quint32 threads = 0;
        s >> threads;
        constexpr qint64 kLeastThreadBytes = 13;
        if (s.status() != QDataStream::Ok || qint64(threads) > (bytes.size() - s.device()->pos()) / kLeastThreadBytes || qint64(threads) > qint64(d.rows) * qint64(d.cols)) return false;
        qint64 total = 0;
        for (quint32 i = 0; i < threads; ++i) {
            ClipThread t;
            quint32 count = 0;
            s >> t.dRow >> t.dCol >> t.shown >> count;
            if (s.status() != QDataStream::Ok || t.dRow >= d.rows || t.dCol >= d.cols || count > quint32(jp::office::sheet::kMaxThreadComments) || (total += count) > jp::office::sheet::kMaxNotes) return false;
            for (quint32 k = 0; k < count; ++k) {
                ClipThreadComment c;
                s >> c.author >> c.userId >> c.providerId >> c.personId >> c.time >> c.text >> c.done >> c.parent;
                if (s.status() != QDataStream::Ok || c.parent < -1 || c.parent >= qint32(count)) return false;
                t.comments.push_back(std::move(c));
            }
            d.threads.push_back(std::move(t));
        }
    }
    if (!s.atEnd()) {
        quint32 offsets = 0;
        s >> offsets;
        if (s.status() != QDataStream::Ok || (offsets != 0 && offsets != d.rows) || qint64(offsets) * 4 > bytes.size() - s.device()->pos()) return false;
        for (quint32 i = 0; i < offsets; ++i) {
            quint32 o = 0;
            s >> o;
            if (s.status() != QDataStream::Ok || qint64(d.source.row1) + o > d.source.row2) return false;
            d.rowOffsets.push_back(o);
        }
    }
    if (!s.atEnd()) {
        quint32 rules = 0;
        s >> rules >> d.rulesLeftOut;
        constexpr qint64 kLeastRuleBytes = 40;
        if (s.status() != QDataStream::Ok || rules > quint32(kMaxClipRules) || qint64(rules) > (bytes.size() - s.device()->pos()) / kLeastRuleBytes) return false;
        qint64 places = 0;
        for (quint32 i = 0; i < rules; ++i) {
            ClipRule r;
            jp::office::sheet::Validation &v = r.rule;
            quint8 type = 0, style = 0, compare = 0;
            quint32 count = 0;
            s >> type >> style >> compare >> v.allowBlank >> v.dropDown >> v.showError >> v.showInput >> v.errorTitle >> v.error >> v.promptTitle >> v.prompt >> v.formula1 >> v.formula2 >> r.anchorRow >> r.anchorCol >> count;
            if (s.status() != QDataStream::Ok || type > quint8(jp::office::sheet::Validation::Type::Custom) || style > quint8(jp::office::sheet::Validation::Style::Information)
                || compare > quint8(jp::office::sheet::Validation::Compare::LessEqual) || v.formula1.size() > kMaxClipRuleFormula || v.formula2.size() > kMaxClipRuleFormula
                || v.errorTitle.size() > jp::office::sheet::kMaxValidationTitle || v.promptTitle.size() > jp::office::sheet::kMaxValidationTitle || v.error.size() > jp::office::sheet::kMaxValidationMessage
                || v.prompt.size() > jp::office::sheet::kMaxValidationMessage || r.anchorRow >= jp::calc::kGridRows || r.anchorCol >= jp::calc::kGridCols || count == 0 || (places += count) > kMaxClipRulePlaces
                || qint64(count) * 16 > bytes.size() - s.device()->pos())
                return false;
            v.type = jp::office::sheet::Validation::Type(type);
            v.style = jp::office::sheet::Validation::Style(style);
            v.compare = jp::office::sheet::Validation::Compare(compare);
            for (quint32 k = 0; k < count; ++k) {
                CellRange p;
                s >> p.row1 >> p.col1 >> p.row2 >> p.col2;
                p.valid = true;
                if (s.status() != QDataStream::Ok || p.row1 > p.row2 || p.col1 > p.col2 || p.row2 >= jp::calc::kGridRows || p.col2 >= jp::calc::kGridCols) return false;
                v.ranges.push_back(p);
            }
            d.rules.push_back(std::move(r));
        }
        quint32 next = 0;
        bool more = !s.atEnd();
        if (more) {
            s >> next;
            if (s.status() != QDataStream::Ok) return false;
        }
        if (more && next != kLooksTag && next != kCondsTag && next != kLinksTag) {
            d.ruleRows = next;
            s >> d.ruleCols;
            if (s.status() != QDataStream::Ok || d.ruleRows < d.rows || d.ruleCols < d.cols || d.ruleRows > jp::calc::kGridRows || d.ruleCols > jp::calc::kGridCols
                || qint64(d.ruleRows) * qint64(d.ruleCols) > kMaxClipRuleCells)
                return false;
            more = !s.atEnd();
            if (more) {
                s >> next;
                if (s.status() != QDataStream::Ok || (next != kLooksTag && next != kCondsTag && next != kLinksTag)) return false;
            }
        }
        for (const ClipRule &r : d.rules)
            for (const CellRange &p : r.rule.ranges)
                if (p.row2 >= d.rulesRows() || p.col2 >= d.rulesCols()) return false;
        // (what follows is sections, each by its tag: the looks of the cells, then the conditional formats)
        bool seenLooks = false, seenConds = false, seenLinks = false;
        while (more) {
            if (next == kLooksTag && !seenLooks && !seenConds && !seenLinks) {
                seenLooks = true;
                if (!readLooks(s, bytes, &d)) return false;
            } else if (next == kCondsTag && !seenConds && !seenLinks) {
                seenConds = true;
                quint32 conds = 0;
                s >> d.condsLeftOut >> conds;
                if (s.status() != QDataStream::Ok || conds > quint32(kMaxClipConds) || qint64(conds) * kLeastCondBytes > bytes.size() - s.device()->pos()) return false;
                qint64 places = 0;
                for (quint32 i = 0; i < conds; ++i) {
                    ClipCond c;
                    if (!getCond(s, &c) || (places += c.rule.ranges.size()) > kMaxClipCondPlaces) return false;
                    for (const CellRange &p : c.rule.ranges)   // (a place is in the block, as a place of the rules for what may be entered is)
                        if (p.row2 >= d.rows || p.col2 >= d.cols) return false;
                    d.conds.push_back(std::move(c));
                }
            } else if (next == kLinksTag && !seenLinks) {
                seenLinks = true;
                quint32 links = 0;
                s >> links;
                constexpr qint64 kLeastLinkBytes = 32;
                if (s.status() != QDataStream::Ok || qint64(links) > jp::office::sheet::kMaxLinks || qint64(links) * kLeastLinkBytes > bytes.size() - s.device()->pos()) return false;
                for (quint32 i = 0; i < links; ++i) {
                    ClipLink l;
                    s >> l.place.row1 >> l.place.col1 >> l.place.row2 >> l.place.col2 >> l.target >> l.location >> l.display >> l.tip;
                    l.place.valid = true;
                    if (s.status() != QDataStream::Ok || l.place.row1 > l.place.row2 || l.place.col1 > l.place.col2 || l.place.row2 >= d.rows || l.place.col2 >= d.cols
                        || l.target.size() > jp::office::sheet::kMaxLinkTarget || l.location.size() > jp::office::sheet::kMaxLinkTarget || l.display.size() > jp::office::sheet::kMaxLinkText
                        || l.tip.size() > jp::office::sheet::kMaxLinkText || (l.target.isEmpty() && l.location.isEmpty()))
                        return false;
                    d.links.push_back(std::move(l));
                }
            } else {
                return false;
            }
            more = !s.atEnd();
            if (more) {
                s >> next;
                if (s.status() != QDataStream::Ok) return false;
            }
        }
    }
    *out = std::move(d);
    return true;
}

QVector<QStringList> parseTabSeparated(const QString &text)
{
    QVector<QStringList> rows;
    QStringList row;
    QString field;
    bool quoted = false, any = false;
    qint64 total = 0;   // the cells made so far: past the most there can be, the rest is not read
    const int n = int(text.size());
    for (int i = 0; i < n && total < kMaxClipCells; ++i) {
        const QChar c = text[i];
        if (quoted) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < n && text[i + 1] == QLatin1Char('"')) {
                    field += QLatin1Char('"');
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
            continue;
        }
        if (c == QLatin1Char('"') && field.isEmpty()) {
            quoted = true;
            any = true;
        } else if (c == QLatin1Char('\t')) {
            row << field;
            ++total;
            field.clear();
            any = true;
        } else if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
            if (c == QLatin1Char('\r') && i + 1 < n && text[i + 1] == QLatin1Char('\n')) ++i;
            row << field;
            ++total;
            rows.append(row);
            row.clear();
            field.clear();
            any = false;
        } else {
            field += c;
            any = true;
        }
    }
    // (a text that ends with a line break has no row after it)
    if (any || !field.isEmpty() || !row.isEmpty()) {
        row << field;
        rows.append(row);
    }
    return rows;
}

namespace {

QString decodeEntities(QString s)
{
    s.replace(QStringLiteral("&nbsp;"), QStringLiteral(" ")).replace(QStringLiteral("&lt;"), QStringLiteral("<")).replace(QStringLiteral("&gt;"), QStringLiteral(">")).replace(QStringLiteral("&quot;"), QStringLiteral("\""))
        .replace(QStringLiteral("&apos;"), QStringLiteral("'")).replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    static const QRegularExpression numeric(QStringLiteral("&#(x?)([0-9a-fA-F]+);"));
    QString out;
    int at = 0;
    QRegularExpressionMatchIterator it = numeric.globalMatch(s);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        out += s.mid(at, m.capturedStart() - at);
        bool ok = false;
        const uint code = m.captured(2).toUInt(&ok, m.captured(1).isEmpty() ? 10 : 16);
        if (ok && code > 0 && code < 0x110000) out += QString::fromUcs4(reinterpret_cast<const char32_t *>(&code), 1);
        at = m.capturedEnd();
    }
    out += s.mid(at);
    out.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return out;
}

} // namespace

QVector<QStringList> parseHtmlTable(const QString &html)
{
    QVector<QStringList> rows;
    // the first table: its rows and their cells (a table inside a cell is read as text)
    static const QRegularExpression tableStart(QStringLiteral("<table\\b"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression rowRe(QStringLiteral("<tr\\b[^>]*>(.*?)</tr\\s*>"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression cellRe(QStringLiteral("<t([dh])\\b([^>]*)>(.*?)(?=</t[dh]\\s*>|<t[dh]\\b|</tr)"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression tag(QStringLiteral("<[^>]*>"));
    static const QRegularExpression breakRe(QStringLiteral("<br\\s*/?>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression span(QStringLiteral("colspan\\s*=\\s*[\"']?(\\d+)"), QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch start = tableStart.match(html);
    if (!start.hasMatch()) return rows;
    const int end = int(html.indexOf(QStringLiteral("</table"), start.capturedStart(), Qt::CaseInsensitive));
    const QString body = html.mid(start.capturedStart(), end < 0 ? -1 : end - start.capturedStart());
    QRegularExpressionMatchIterator rit = rowRe.globalMatch(body);
    qint64 total = 0;   // the cells made, those that a span of columns stands for among them: past the most there can be, the rest is not read
    while (rit.hasNext() && total < kMaxClipCells) {
        const QRegularExpressionMatch rm = rit.next();
        QStringList row;
        QRegularExpressionMatchIterator cit = cellRe.globalMatch(rm.captured(1));
        while (cit.hasNext() && total < kMaxClipCells) {
            const QRegularExpressionMatch cm = cit.next();
            QString text = cm.captured(3);
            text.replace(breakRe, QStringLiteral("\n"));
            text.remove(tag);
            text = decodeEntities(text);
            text.replace(QRegularExpression(QStringLiteral("[ \\t\\r\\n]+")), QStringLiteral(" "));
            text = text.trimmed();
            row << text;
            ++total;
            const QRegularExpressionMatch sp = span.match(cm.captured(2));
            if (sp.hasMatch()) {
                const qint64 pad = std::min<qint64>(std::min(sp.captured(1).toInt(), 256) - 1, kMaxClipCells - total);   // (counted before they are made)
                for (qint64 k = 0; k < pad; ++k) row << QString();
                total += std::max<qint64>(0, pad);
            }
        }
        if (!row.isEmpty()) rows.append(row);
    }
    return rows;
}

namespace {

// A field of a file that is brought into cells: the marks the person chose turned to a point (and a minus sign that came after the number put in front), so the cell reads it in the form a file has it.
// `number` says the result is a plain number. Only a field made of digits, those marks, and a sign is changed; anything else is as it was.
QString fileNumber(const QString &field, const jp::office::sheet::CsvImport &choices, bool *number)
{
    static const QRegularExpression plain(QStringLiteral("^[+-]?(\\d+(\\.\\d*)?|\\.\\d+)([eE][+-]?\\d+)?$"));
    QString t = field.trimmed();
    if (choices.trailingMinus && t.size() > 1 && t.endsWith(QLatin1Char('-')) && !t.startsWith(QLatin1Char('-')) && !t.startsWith(QLatin1Char('+'))) t = QLatin1Char('-') + t.left(t.size() - 1);
    const QLocale person = jp::workerLocale();   // (marks the person did not choose are the language's own)
    const QChar thousands = choices.thousandsMark.isNull() ? person.groupSeparator().front() : choices.thousandsMark;
    const QChar decimal = choices.decimalMark.isNull() ? person.decimalPoint().front() : choices.decimalMark;
    if (thousands != decimal) t.remove(thousands);
    if (decimal != QLatin1Char('.')) t.replace(decimal, QLatin1Char('.'));
    *number = plain.match(t).hasMatch();
    return *number ? t : field;
}

} // namespace

QVector<QStringList> splitDelimitedText(const QString &text, const jp::office::sheet::CsvImport &choices, const SplitLimits *limits, SplitReport *report)
{
    using jp::office::sheet::CsvColumn;
    const qint64 maxFields = limits ? std::min(limits->maxFields, kMaxClipCells) : kMaxClipCells;
    const bool fileRules = limits && limits->fileRules;
    const bool marks = fileRules && (!choices.decimalMark.isNull() || !choices.thousandsMark.isNull() || choices.trailingMinus);
    bool cut = false;
    qsizetype rowStart = 0;   // (where the row being read began)
    qsizetype stoppedAt = text.size();
    QVector<QStringList> rows;
    QStringList row;
    QString field;
    bool quoted = false, inQuote = false, wasSeparator = false, any = false;
    qint64 made = 0, line = 0;
    const QString seps = choices.separators.isEmpty() ? QStringLiteral("\t") : choices.separators;
    auto endField = [&] {
        row << field;
        field.clear();
        quoted = false;
    };
    auto endRow = [&] {
        endField();
        if (made >= maxFields) {
            // (the budget of fields is spent: this row and the rest are left out, and the report says where they begin)
            if (!cut) stoppedAt = rowStart;
            cut = true;
            row.clear();
            any = false;
            return;
        }
        if (line++ >= choices.firstRow) {
            QStringList out;
            for (qsizetype c = 0; c < row.size(); ++c) {
                const CsvColumn k = choices.columnAt(c);
                if (k.kind == CsvColumn::Kind::Skip) continue;
                QString f = row[c];
                if (fileRules && k.kind == CsvColumn::Kind::General && !f.isEmpty()) {
                    bool number = false;
                    const QString converted = fileNumber(f, choices, &number);
                    if (marks) f = converted;
                    // (a field that would be a formula, a command, or a function when typed stays the text it is, unless it is a plain number or the person asked for formulas)
                    const QChar first = f.front();
                    if (!number && (first == QLatin1Char('=') ? !choices.readFormulas : (first == QLatin1Char('+') || first == QLatin1Char('-') || first == QLatin1Char('@')))) f = QLatin1Char('\'') + f;
                }
                if (k.kind == CsvColumn::Kind::Text && !f.isEmpty()) f = QLatin1Char('\'') + f;
                else if (k.kind == CsvColumn::Kind::Date && !f.isEmpty()) {
                    const QString order = k.dateOrder.isEmpty() ? QStringLiteral("MDY") : k.dateOrder;
                    const QStringList parts = f.trimmed().split(QRegularExpression(QStringLiteral("[-/.\\s]+")));
                    if (parts.size() == 3) {
                        bool ok[3] = {false, false, false};
                        const int a = parts[0].toInt(&ok[0]), b = parts[1].toInt(&ok[1]), c3 = parts[2].toInt(&ok[2]);
                        if (ok[0] && ok[1] && ok[2]) {
                            int y = c3, m = a, d = b;
                            if (order == QLatin1String("DMY")) { d = a; m = b; y = c3; }
                            else if (order == QLatin1String("YMD")) { y = a; m = b; d = c3; }
                            if (y < 100) y += y < 30 ? 2000 : 1900;
                            const QDate date(y, m, d);
                            if (date.isValid()) f = date.toString(Qt::ISODate);
                        }
                    }
                }
                out << f;
            }
            made += out.size();
            rows << out;
        }
        row.clear();
        any = false;
    };
    if (choices.fixedWidth) {
        // columns of fixed width: each line is cut at the places chosen, and the pieces lose the spaces at their ends
        QVector<int> breaks = choices.breaks;
        std::sort(breaks.begin(), breaks.end());
        qsizetype pos = 0;
        while (pos < text.size() && !cut) {
            rowStart = pos;
            qsizetype end = pos;
            while (end < text.size() && text[end] != QLatin1Char('\r') && text[end] != QLatin1Char('\n')) ++end;
            const QString lineText = text.mid(pos, end - pos);
            pos = end;
            if (pos < text.size() && text[pos] == QLatin1Char('\r') && pos + 1 < text.size() && text[pos + 1] == QLatin1Char('\n')) ++pos;
            ++pos;
            qsizetype from = 0;
            for (qsizetype k = 0; k <= breaks.size(); ++k) {
                const qsizetype to = k < breaks.size() ? qsizetype(breaks[k]) : lineText.size();
                const QString piece = from < lineText.size() ? lineText.mid(from, std::max<qsizetype>(0, to - from)).trimmed() : QString();
                if (k < breaks.size()) row << piece;
                else field = piece;
                from = std::max(from, to);
            }
            any = true;
            endRow();
        }
        if (report) {
            report->fields = made;
            report->cut = cut;
            report->stoppedAt = cut ? stoppedAt : text.size();
        }
        return rows;
    }
    for (qsizetype i = 0; i < text.size() && !cut; ++i) {
        const QChar ch = text[i];
        if (inQuote) {
            if (ch == choices.quote) {
                if (i + 1 < text.size() && text[i + 1] == choices.quote) {
                    field += ch;
                    ++i;
                } else inQuote = false;
            } else field += ch;
            continue;
        }
        if (!choices.quote.isNull() && ch == choices.quote && field.isEmpty() && !quoted) {
            inQuote = quoted = any = true;
            wasSeparator = false;
            continue;
        }
        if (ch == QLatin1Char('\r') || ch == QLatin1Char('\n')) {
            if (ch == QLatin1Char('\r') && i + 1 < text.size() && text[i + 1] == QLatin1Char('\n')) ++i;
            endRow();
            rowStart = i + 1;
            wasSeparator = false;
            continue;
        }
        if (seps.contains(ch)) {
            if (!(choices.mergeSeparators && wasSeparator)) endField();
            wasSeparator = true;
            any = true;
            continue;
        }
        wasSeparator = false;
        any = true;
        field += ch;
    }
    if (!cut && (any || !field.isEmpty() || !row.isEmpty())) endRow();
    if (report) {
        report->fields = made;
        report->cut = cut;
        report->stoppedAt = cut ? stoppedAt : text.size();
    }
    return rows;
}

bool guessDelimitedText(const QString &text, jp::office::sheet::CsvImport *choices, bool strict)
{
    if (text.contains(QLatin1Char('\t'))) return false;
    // the first lines whole: a cut line would count wrong, and a line end inside quotes is no end of a line
    QString head = text.left(kGuessBytes);
    if (head.size() < text.size()) {
        bool inQuote = false;
        qsizetype cut = -1;
        for (qsizetype i = 0; i < head.size(); ++i) {
            const QChar ch = head[i];
            if (ch == QLatin1Char('"')) inQuote = !inQuote;
            else if (!inQuote && (ch == QLatin1Char('\n') || ch == QLatin1Char('\r'))) cut = i;
        }
        if (cut <= 0) return false;
        head.truncate(cut);
    }
    const int minFields = strict ? 3 : 2;
    // by a mark: the same count of fields on every row (a blank line is no row; a line end inside a quoted field is part of the field)
    for (const QChar mark : {QLatin1Char(';'), QLatin1Char('|'), QLatin1Char(',')}) {
        if (!head.contains(mark)) continue;
        jp::office::sheet::CsvImport c;
        c.separators = QString(mark);
        QVector<QStringList> table;
        for (const QStringList &row : splitDelimitedText(head, c)) {
            if (row.size() == 1 && row.first().trimmed().isEmpty()) continue;
            table << row;
            if (table.size() >= kGuessLines) break;
        }
        bool same = table.size() >= 2 && table.first().size() >= minFields;
        for (const QStringList &row : std::as_const(table))
            if (row.size() != table.first().size()) same = false;
        if (!same) continue;
        if (strict) {
            // no column that is empty on every row ("int x = 1;" lines, a list with a comma at the end of each line)
            for (qsizetype col = 0; col < table.first().size(); ++col) {
                bool any = false;
                for (const QStringList &row : std::as_const(table)) any = any || !row[col].trimmed().isEmpty();
                if (!any) same = false;
            }
            // numbers with their thousands marks (1,234 and 5,678) are not fields
            if (mark == QLatin1Char(',')) {
                static const QRegularExpression grouped(QStringLiteral("^\\s*-?\\d{1,3}(,\\d{3})+\\s*$"));
                bool all = true;
                for (const QStringList &row : std::as_const(table)) all = all && grouped.match(row.join(QLatin1Char(','))).hasMatch();
                if (all) same = false;
            }
            if (!same) continue;
        }
        choices->separators = c.separators;
        choices->mergeSeparators = false;
        choices->fixedWidth = false;
        choices->breaks.clear();
        if (mark == QLatin1Char(';')) {
            static const QRegularExpression commaNumber(QStringLiteral("^-?\\d+,\\d+$")), dotNumber(QStringLiteral("^-?\\d+\\.\\d+$"));
            bool comma = false, dot = false;
            for (const QStringList &row : std::as_const(table))
                for (const QString &f : row) {
                    comma = comma || commaNumber.match(f.trimmed()).hasMatch();
                    dot = dot || dotNumber.match(f.trimmed()).hasMatch();
                }
            if (comma && !dot) choices->decimalMark = QLatin1Char(',');
        }
        return true;
    }
    // columns of fixed width: gaps of spaces that every line has
    QStringList kept;
    for (const QString &l : head.split(QRegularExpression(QStringLiteral("\r\n|\r|\n"))))
        if (!l.trimmed().isEmpty() && kept.size() < kGuessLines) kept << l;
    if (kept.size() < 3) return false;
    qsizetype longest = 0;
    for (QString &l : kept) {
        while (l.endsWith(QLatin1Char(' '))) l.chop(1);
        longest = std::max(longest, l.size());
    }
    if (longest > 4096) return false;
    QVector<bool> blank(longest, true);
    for (const QString &l : std::as_const(kept))
        for (qsizetype p = 0; p < l.size(); ++p)
            if (l[p] != QLatin1Char(' ')) blank[p] = false;
    QVector<int> starts;
    int gaps = 0;
    bool inData = false;
    for (qsizetype p = 0; p < longest; ++p) {
        if (!blank[p] && !inData) {
            if (p > 0 && !starts.isEmpty()) ++gaps;
            starts << int(p);
        }
        inData = !blank[p];
    }
    if (gaps < 2 || starts.size() > 256) return false;
    // each column holds something on at least half the lines
    for (qsizetype k = 0; k < starts.size(); ++k) {
        const int from = starts[k], to = k + 1 < starts.size() ? starts[k + 1] : int(longest);
        int filled = 0;
        for (const QString &l : std::as_const(kept))
            if (!l.mid(from, to - from).trimmed().isEmpty()) ++filled;
        if (filled * 2 < kept.size()) return false;
    }
    choices->fixedWidth = true;
    choices->separators.clear();
    choices->breaks.clear();
    for (qsizetype k = 1; k < starts.size(); ++k) choices->breaks << starts[k];
    return true;
}

bool textImportFromOptions(const QString &separator, const QString &encoding, const QString &decimal, jp::office::sheet::CsvImport *out, QString *error)
{
    using jp::office::sheet::CsvEncoding;
    auto fail = [&](const QString &what) {
        if (error) *error = what;
        return false;
    };
    jp::office::sheet::CsvImport c;
    // (a null text is an option that was not given; an empty one was given, and is refused)
    if (!separator.isNull() && separator.isEmpty()) return fail(QCoreApplication::translate("jp::crunch::TextOptions", "The separator is empty. Use comma, semicolon, tab, space, bar, or one character."));
    if (!separator.isNull()) {
        const QString k = separator.toLower();
        if (k == QLatin1String("comma")) c.separators = QStringLiteral(",");
        else if (k == QLatin1String("semicolon")) c.separators = QStringLiteral(";");
        else if (k == QLatin1String("tab") || separator == QLatin1String("\\t")) c.separators = QStringLiteral("\t");
        else if (k == QLatin1String("space")) c.separators = QStringLiteral(" ");
        else if (k == QLatin1String("bar") || k == QLatin1String("pipe")) c.separators = QStringLiteral("|");
        else if (separator.size() == 1 && separator != QLatin1String("\"") && (separator.at(0).category() != QChar::Other_Control || separator.at(0).unicode() == 9) && separator.at(0).unicode() != 0x2028 && separator.at(0).unicode() != 0x2029) c.separators = separator;
        else return fail(QCoreApplication::translate("jp::crunch::TextOptions", "The separator \"%1\" is not comma, semicolon, tab, space, bar, or one character.").arg(separator));
    }
    if (!encoding.isNull()) {
        const QString k = encoding.toLower().remove(QLatin1Char('-')).remove(QLatin1Char('_')).remove(QLatin1Char(' '));
        c.encodingSet = true;
        auto legacy = [&](int page) {
            c.encoding = CsvEncoding::Legacy;
            c.codePage = page;
        };
        static const QRegularExpression windows(QStringLiteral("^(?:windows|cp|win)?(125[0-4]|932|936|949|950)$")), iso(QStringLiteral("^iso8859(\\d{1,2})$"));
        if (k == QLatin1String("utf8")) c.encoding = CsvEncoding::Utf8;
        else if (k == QLatin1String("utf8bom")) c.encoding = CsvEncoding::Utf8Bom;
        else if (k == QLatin1String("utf16") || k == QLatin1String("utf16le")) c.encoding = CsvEncoding::Utf16Le;
        else if (k == QLatin1String("utf16be")) c.encoding = CsvEncoding::Utf16Be;
        else if (k == QLatin1String("latin1")) legacy(28591);
        else if (k == QLatin1String("macroman")) legacy(10000);
        else if (const auto m = windows.match(k); m.hasMatch()) legacy(m.captured(1).toInt());
        else if (const auto m2 = iso.match(k); m2.hasMatch() && QList<int>{1, 2, 5, 7, 9, 15}.contains(m2.captured(1).toInt())) legacy(28590 + m2.captured(1).toInt());
        else return fail(QCoreApplication::translate("jp::crunch::TextOptions", "The encoding \"%1\" is not one JeffCrunch reads text in. Use utf-8, utf-8-bom, utf-16le, utf-16be, latin1, mac-roman, windows-1252 (or another page), or iso-8859-N.").arg(encoding));
    }
    if (!decimal.isNull()) {
        const QString k = decimal.toLower();
        if (k == QLatin1String(".") || k == QLatin1String("point")) c.decimalMark = QLatin1Char('.');
        else if (k == QLatin1String(",") || k == QLatin1String("comma")) c.decimalMark = QLatin1Char(',');
        else return fail(QCoreApplication::translate("jp::crunch::TextOptions", "The decimal mark \"%1\" is not a point or a comma.").arg(decimal));
    }
    if (!c.separators.isEmpty() && !c.decimalMark.isNull() && c.separators.contains(c.decimalMark))
        return fail(QCoreApplication::translate("jp::crunch::TextOptions", "The separator and the decimal mark are the same character. Choose different ones."));
    *out = c;
    return true;
}

} // namespace jp::crunch
