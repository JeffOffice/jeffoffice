#include "sheet/xlschart.h"

#include "office/chart_write.h"
#include "office/theme.h"
#include "sheet/cellref.h"
#include "sheet/xlsbytes.h"

#include <QColor>
#include <QStringList>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <limits>

namespace jp::office::sheet {

namespace {

constexpr int kMaxBlockDepth = 64;
constexpr int kMaxGroups = 64;

struct RawSeries {
    QString name, nameRef, valueRef, categoryRef, sizeRef;
    QVector<double> values, sizes;
    bool bubble3d = false;
    QStringList categories;
    bool valuesLiteral = false, categoriesLiteral = false;
    int group = 0;
    bool showValue = false, showPercent = false, showCategory = false, showSeries = false;
    QColor fill, line;
    bool lineNone = false, lineSet = false, smooth = false;
    int marker = -1;
};

struct RawGroup {
    quint16 kind = 0;    // the record that says what is drawn (0x1017 bar, ...), 0 for none yet
    int parent = 0;
    bool varied = false;
    bool is3d = false, bubbles = false, dropLines = false, hiLowLines = false, upDownBars = false;
    int bubbleRatio = 100;                         // a bubble chart's size of the largest bubble, percent
    bool bubbleWidth = false, negBubbles = false;  // the size is the width (else the area), and negative bubbles are drawn
    int overlap = 0, gap = 150, grbit = 0, start = 0, donut = 0;
};

struct RawAxis {
    bool present = false, hasRange = false, hasScale = false;
    double lo = 0, hi = 0, major = 0, minor = 0;
    int flags = 0x1F;
    int majorTick = -1, minorTick = -1, labels = -1;
    bool majorGrid = false, minorGrid = false;
    bool between = true, reverse = false;
    QString title, titleRef;
    bool hasTitle = false;
};

QString shortString(Bytes &b)
{
    const int count = b.u8();
    const int flags = b.u8();
    if (b.bad()) return QString();
    const bool high = flags & 1;
    const qint64 bytes = qint64(count) * (high ? 2 : 1);
    if (bytes > b.left()) return QString();
    const char *p = b.take(bytes);
    if (!p) return QString();
    QString s = high ? QString::fromUtf16(reinterpret_cast<const char16_t *>(p), count) : QString::fromLatin1(p, count);
    return s.left(kChartMaxLabel);
}

QColor colorOf(quint32 rgb) { return QColor(int(rgb & 0xFF), int((rgb >> 8) & 0xFF), int((rgb >> 16) & 0xFF)); }

// The values or words of an array constant as a formula is written ("{1,2;3,4}"): at most kMaxXlsChartPoints.
QStringList arrayItems(const QString &text)
{
    QString inner = text.mid(1);
    if (inner.endsWith(QLatin1Char('}'))) inner.chop(1);
    QStringList out;
    QString cur;
    bool quoted = false;
    for (int i = 0; i < inner.size() && out.size() < kMaxXlsChartPoints; ++i) {
        const QChar ch = inner[i];
        if (ch == QLatin1Char('"')) {
            if (quoted && i + 1 < inner.size() && inner[i + 1] == QLatin1Char('"')) {
                cur += ch;
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (!quoted && (ch == QLatin1Char(',') || ch == QLatin1Char(';'))) {
            out << cur;
            cur.clear();
        } else {
            cur += ch;
        }
    }
    if (out.size() < kMaxXlsChartPoints && (!cur.isEmpty() || !out.isEmpty())) out << cur;
    return out;
}

ChartMarker::Symbol markerOf(int imk)
{
    switch (imk) {
    case 1: return ChartMarker::Square;
    case 2: return ChartMarker::Diamond;
    case 3: return ChartMarker::Triangle;
    case 4: return ChartMarker::X;
    case 5: return ChartMarker::Star;
    case 6: return ChartMarker::Dot;
    case 7: return ChartMarker::Dash;
    case 8: return ChartMarker::Circle;
    case 9: return ChartMarker::Plus;
    default: return ChartMarker::None;
    }
}

ChartAxis makeAxis(ChartAxis::Kind kind, qint64 id, qint64 cross, const QString &position, const RawAxis &raw)
{
    ChartAxis a;
    a.kind = kind;
    a.id = id;
    a.crossId = cross;
    a.position = position;
    if (raw.hasTitle) {
        a.title.present = true;
        a.title.text = raw.title;
        a.title.ref = raw.titleRef;
    }
    a.majorGridlines = raw.majorGrid;
    a.minorGridlines = raw.minorGrid;
    switch (raw.labels) {
    case 0: a.labelPosition = QStringLiteral("none"); break;
    case 1: a.labelPosition = QStringLiteral("low"); break;
    case 2: a.labelPosition = QStringLiteral("high"); break;
    default: break;
    }
    auto tick = [](int v, const QString &usual) {
        switch (v) {
        case 0: return QStringLiteral("none");
        case 1: return QStringLiteral("in");
        case 2: return QStringLiteral("out");
        case 3: return QStringLiteral("cross");
        default: return usual;
        }
    };
    a.majorTick = tick(raw.majorTick, a.majorTick);
    a.minorTick = tick(raw.minorTick, a.minorTick);
    if (raw.hasRange) {
        a.autoMin = raw.flags & 1;
        a.autoMax = raw.flags & 2;
        if (!a.autoMin && std::isfinite(raw.lo)) a.min = raw.lo; else a.autoMin = true;
        if (!a.autoMax && std::isfinite(raw.hi)) a.max = raw.hi; else a.autoMax = true;
        if (!(raw.flags & 4) && std::isfinite(raw.major) && raw.major > 0) a.majorUnit = raw.major;
        if (!(raw.flags & 8) && std::isfinite(raw.minor) && raw.minor > 0) a.minorUnit = raw.minor;
        if (raw.flags & 0x20) a.logBase = 10;
        if (raw.flags & 0x40) a.reversed = true;
        if (raw.flags & 0x80) a.crosses = QStringLiteral("max");
    }
    if (raw.reverse) a.reversed = true;
    return a;
}

} // namespace

bool readXlsAnchor(const QByteArray &data, qsizetype from, qsizetype to, XlsAnchor *out)
{
    // The atoms of the drawing format: a header of 8 bytes (version and instance, kind, length); a container's atoms follow its header at once, any other is skipped by its length.
    // A shape's own anchor is the client anchor (0xF010). One with only a child anchor (0xF00F: its corners in the coordinates of the group it is in, the group's own in its group atom
    // 0xF009) is placed by where those corners lie in the group's cells, taking the cells as of one size; a child anchor is the note's own rectangle, so the group's is never taken for it.
    Bytes b(data, from, to);
    bool found = false, childAfter = false, haveGroup = false;
    XlsAnchor client;
    qint32 group[4] = {0, 0, 0, 0}, child[4] = {0, 0, 0, 0};
    qint64 steps = (to - from) / 8 + 1;
    while (b.left() >= 8 && steps-- > 0) {
        const quint16 verInst = b.u16();
        const quint16 type = b.u16();
        const quint32 len = b.u32();
        if ((verInst & 0xF) == 0xF) continue;
        if (type == 0xF010 && len >= 18 && b.left() >= 18) {
            const quint16 flag = b.u16();
            XlsAnchor a;
            a.mode = flag == 2 || flag == 3 ? quint8(flag) : quint8(0);
            const quint32 col1 = b.u16();
            const qint16 dx1 = qint16(b.u16());
            const quint32 row1 = b.u16();
            const qint16 dy1 = qint16(b.u16());
            const quint32 col2 = b.u16();
            const qint16 dx2 = qint16(b.u16());
            const quint32 row2 = b.u16();
            const qint16 dy2 = qint16(b.u16());
            a.col1 = col1;
            a.row1 = row1;
            a.col2 = col2;
            a.row2 = row2;
            a.dx1 = quint32(std::clamp<int>(dx1, 0, 1023));   // (the offsets are signed in the format: a negative one is the edge of the cell)
            a.dy1 = quint32(std::clamp<int>(dy1, 0, 255));
            a.dx2 = quint32(std::clamp<int>(dx2, 0, 1023));
            a.dy2 = quint32(std::clamp<int>(dy2, 0, 255));
            client = a;
            found = true;
            childAfter = false;
            b.skip(len - 18);
            continue;
        }
        if (type == 0xF009 && len >= 16 && b.left() >= 16) {
            for (qint32 &v : group) v = qint32(b.u32());
            haveGroup = true;
            b.skip(len - 16);
            continue;
        }
        if (type == 0xF00F && len >= 16 && b.left() >= 16) {
            for (qint32 &v : child) v = qint32(b.u32());
            childAfter = true;
            b.skip(len - 16);
            continue;
        }
        if (len > quint32(b.left())) break;
        b.skip(len);
    }
    if (childAfter) {
        // (no client anchor after it: the child anchor is the shape's, and the group's anchor before it is not)
        const qint64 gw = qint64(group[2]) - group[0], gh = qint64(group[3]) - group[1];
        if (!found || !haveGroup || gw <= 0 || gh <= 0) return false;
        auto place = [](qint64 v, qint64 lo, qint64 size, quint32 c1, quint32 d1, quint32 c2, quint32 d2, double unit, quint32 *cell, quint32 *offset) {
            const double span = (double(c2) + d2 / unit) - (double(c1) + d1 / unit);
            const double at = std::clamp(double(v - lo) / double(size), 0.0, 1.0) * std::max(span, 0.0) + double(c1) + d1 / unit;
            *cell = quint32(at);
            *offset = quint32(std::min((at - std::floor(at)) * unit, unit - 1));
        };
        XlsAnchor a;
        place(child[0], group[0], gw, client.col1, client.dx1, client.col2, client.dx2, 1024.0, &a.col1, &a.dx1);
        place(child[2], group[0], gw, client.col1, client.dx1, client.col2, client.dx2, 1024.0, &a.col2, &a.dx2);
        place(child[1], group[1], gh, client.row1, client.dy1, client.row2, client.dy2, 256.0, &a.row1, &a.dy1);
        place(child[3], group[1], gh, client.row1, client.dy1, client.row2, client.dy2, 256.0, &a.row2, &a.dy2);
        *out = a;
        return true;
    }
    if (found) *out = client;
    return found;
}

XlsChartRead readXlsChart(const QByteArray &d, qsizetype from, qsizetype to, const XlsContext &cx, const QString &ownSheet)
{
    XlsChartRead res;
    QVector<RawSeries> series;
    QVector<RawGroup> groups;
    RawAxis axes[2][3];
    QVector<quint16> stack;
    int overflow = 0;
    quint16 prev = 0;
    int curSeries = -1, curGroup = -1, curAxis = -1, curParent = 0;
    bool parentOpen = false, inFormat = false, inText = false, textDefault = false, textHas = false, seriesTooMany = false;
    int textLink = -1, lastAi = -1;
    QString textString, textRef;
    bool legendShown = false;
    QString legendPosition = QStringLiteral("r");
    bool titleSet = false, titleAuto = false;
    QString titleText, titleRef;
    bool chartFrame = false;   // inside the frame of the chart area itself (not of its plot area or a text): its fill and border
    QColor frameFill;
    bool frameFillNone = false;
    ChartLine frameLine;

    auto reference = [&](const QString &text) {
        if (text.contains(QLatin1String("#REF"))) return QString();
        // (a single cell is stored as an area of one cell; a whole column or row, "A:A", is not one)
        const int colon = text.lastIndexOf(QLatin1Char(':'));
        if (colon > 0) {
            const QString cell = text.left(colon), second = text.mid(colon + 1);
            const int bang = cell.lastIndexOf(QLatin1Char('!'));
            QString first = bang >= 0 ? cell.mid(bang + 1) : cell;
            QString again = second;
            first.remove(QLatin1Char('$'));
            again.remove(QLatin1Char('$'));
            quint32 row, col;
            if (first == again && parseCellRef(first, &row, &col)) return cell.contains(QLatin1Char('!')) ? cell : xlsSheetPrefix(ownSheet) + QLatin1Char('!') + cell;
        }
        return text.contains(QLatin1Char('!')) ? text : xlsSheetPrefix(ownSheet) + QLatin1Char('!') + text;
    };
    auto finishText = [&]() {
        if (textDefault) return;
        const int p = parentOpen ? curParent : 0;
        switch (textLink) {
        case 1:
            titleSet = true;
            titleAuto = !textHas && textRef.isEmpty();
            titleText = textString;
            titleRef = textRef;
            break;
        case 2:
        case 3:
            if (textHas || !textRef.isEmpty()) {
                RawAxis &a = axes[p][textLink == 2 ? 1 : 0];
                a.hasTitle = true;
                a.title = textString;
                a.titleRef = textRef;
            }
            break;
        case 7:   // (the title of the z axis: the vertical one of a surface, whose link 2 is the series axis the model has no place for)
            if (textHas || !textRef.isEmpty()) {
                RawAxis &a = axes[p][2];
                a.hasTitle = true;
                a.title = textString;
                a.titleRef = textRef;
            }
            break;
        default: break;
        }
    };

    qsizetype pos = from;
    const qsizetype stop = std::min<qsizetype>(to, d.size());
    qint64 guard = qint64(stop - from) / 4 + 1;
    while (pos >= 0 && pos + 4 <= stop && guard-- > 0) {
        Bytes head(d, pos, pos + 4);
        const quint16 id = head.u16();
        const qsizetype len = head.u16();
        const qsizetype at = pos + 4;
        const qsizetype last = std::min<qsizetype>(at + len, stop);
        pos = at + len;
        Bytes b(d, at, last);
        if (id == 0x1033) {
            if (stack.size() < kMaxBlockDepth) stack.append(prev);
            else ++overflow;
            continue;
        }
        if (id == 0x1034) {
            if (overflow > 0) {
                --overflow;
            } else if (!stack.isEmpty()) {
                const quint16 kind = stack.takeLast();
                switch (kind) {
                case 0x1003: curSeries = -1; break;
                case 0x1006: inFormat = false; break;
                case 0x1025:
                    if (inText) finishText();
                    inText = false;
                    break;
                case 0x1041: parentOpen = false; break;
                case 0x101D: curAxis = -1; break;
                case 0x1014: curGroup = -1; break;
                case 0x1032: chartFrame = false; break;
                default: break;
                }
            }
            continue;
        }
        if (id == 0x003C || id == 0x0809 || id == 0x000A) continue;
        const quint16 before = prev;
        prev = id;
        switch (id) {
        case 0x1003: {   // Series
            curSeries = -1;
            if (series.size() >= kMaxXlsChartSeries) {
                seriesTooMany = true;
                break;
            }
            series.append(RawSeries());
            curSeries = int(series.size()) - 1;
            lastAi = -1;
            break;
        }
        case 0x1051: {   // the source of a text or of numbers: a literal or cells
            const int what = b.u8();
            const int kind = b.u8();
            b.u16();
            b.u16();
            const int cce = b.u16();
            if (b.bad() || cce > b.left()) break;
            lastAi = what;
            if (kind != 2 || cce == 0) break;
            const QByteArray rgce(b.take(cce), cce);
            const qsizetype extraLength = b.left();
            const QByteArray extra = extraLength > 0 ? QByteArray(b.take(extraLength), extraLength) : QByteArray();
            XlsFormulaOptions opts;
            opts.maxChars = 4000;
            const XlsFormulaResult text = xlsFormulaText(cx, rgce, extra, opts);
            if (!text.ok() || text.text.isEmpty()) break;
            if (inText) {
                // a title that reads its words from a cell
                if (what == 0 && !text.text.startsWith(QLatin1Char('{'))) textRef = reference(text.text);
                break;
            }
            if (curSeries < 0) break;
            RawSeries &s = series[curSeries];
            const bool literal = text.text.startsWith(QLatin1Char('{'));
            if (what == 0) {
                if (!literal) s.nameRef = reference(text.text);
            } else if (what == 1) {
                if (literal) {
                    s.valuesLiteral = true;
                    for (const QString &item : arrayItems(text.text)) {
                        bool ok = false;
                        const double v = item.trimmed().toDouble(&ok);
                        if (s.values.size() >= kMaxXlsChartPoints) {
                            res.lost = true;
                            break;
                        }
                        s.values << (ok ? v : std::numeric_limits<double>::quiet_NaN());
                    }
                } else {
                    s.valueRef = reference(text.text);
                }
            } else if (what == 3) {
                if (literal) {
                    for (const QString &item : arrayItems(text.text)) {
                        bool ok = false;
                        const double v = item.trimmed().toDouble(&ok);
                        if (s.sizes.size() >= kMaxXlsChartPoints) {
                            res.lost = true;
                            break;
                        }
                        s.sizes << (ok ? v : std::numeric_limits<double>::quiet_NaN());
                    }
                } else {
                    s.sizeRef = reference(text.text);
                }
            } else if (what == 2) {
                if (literal) {
                    s.categoriesLiteral = true;
                    s.categories = arrayItems(text.text);
                    if (s.categories.size() > kMaxXlsChartPoints) s.categories = s.categories.mid(0, kMaxXlsChartPoints);
                } else {
                    s.categoryRef = reference(text.text);
                }
            }
            break;
        }
        case 0x100D: {   // SeriesText: the words of a name or a title
            b.u16();
            const QString s = shortString(b);
            if (b.bad()) break;
            if (inText) {
                textString = s;
                textHas = true;
            } else if (curSeries >= 0 && lastAi == 0) {
                series[curSeries].name = s;
            }
            break;
        }
        case 0x1025:   // Text
            inText = true;
            textDefault = before == 0x1024;
            textLink = -1;
            textHas = false;
            textString.clear();
            textRef.clear();
            break;
        case 0x1027:   // ObjectLink: what a text is the title of
            if (inText) textLink = b.u16();
            break;
        case 0x1015: {   // Legend
            b.skip(16);
            const int type = b.u8();
            if (b.bad()) break;
            legendShown = true;
            legendPosition = type == 0 ? QStringLiteral("b") : type == 1 ? QStringLiteral("tr") : type == 2 ? QStringLiteral("t") : type == 4 ? QStringLiteral("l") : QStringLiteral("r");
            break;
        }
        case 0x1041: {   // AxisParent
            const int iax = b.u16();
            if (b.bad()) break;
            curParent = iax == 1 ? 1 : 0;
            parentOpen = true;
            break;
        }
        case 0x101D: {   // Axis
            const int type = b.u16();
            if (b.bad() || type > 2) break;
            curAxis = type;
            axes[curParent][type].present = true;
            break;
        }
        case 0x101F:   // ValueRange
            if (curAxis >= 0) {
                RawAxis &a = axes[curParent][curAxis];
                a.lo = b.f64();
                a.hi = b.f64();
                a.major = b.f64();
                a.minor = b.f64();
                b.f64();
                const int flags = b.u16();
                if (!b.bad()) {
                    a.flags = flags;
                    a.hasRange = true;
                }
            }
            break;
        case 0x1020:   // CatSerRange
            if (curAxis >= 0) {
                b.skip(6);
                const int flags = b.u16();
                if (!b.bad()) {
                    axes[curParent][curAxis].between = flags & 1;
                    axes[curParent][curAxis].reverse = flags & 4;
                }
            }
            break;
        case 0x101E:   // Tick
            if (curAxis >= 0) {
                const int major = b.u8(), minor = b.u8(), labels = b.u8();
                if (!b.bad()) {
                    axes[curParent][curAxis].majorTick = major;
                    axes[curParent][curAxis].minorTick = minor;
                    axes[curParent][curAxis].labels = labels;
                }
            }
            break;
        case 0x1021: {   // AxisLineFormat
            const int what = b.u16();
            if (curAxis >= 0 && !b.bad()) {
                if (what == 1) axes[curParent][curAxis].majorGrid = true;
                else if (what == 2) axes[curParent][curAxis].minorGrid = true;
            }
            break;
        }
        case 0x1014: {   // ChartFormat: a group of series drawn the same way
            b.skip(16);
            const int flags = b.u16();
            curGroup = -1;
            if (b.bad()) break;
            if (groups.size() >= kMaxGroups) {
                res.lost = true;
                break;
            }
            RawGroup g;
            g.parent = curParent;
            g.varied = flags & 1;
            groups.append(g);
            curGroup = int(groups.size()) - 1;
            break;
        }
        case 0x1017:   // Bar
        case 0x1018:   // Line
        case 0x1019:   // Pie
        case 0x101A:   // Area
        case 0x101B:   // Scatter
        case 0x103E:   // Radar
        case 0x103F:   // Surface
        case 0x1040:   // filled Radar
        case 0x1061:   // bar or pie of pie
            if (curGroup >= 0 && groups[curGroup].kind == 0) {
                RawGroup &g = groups[curGroup];
                g.kind = id;
                if (id == 0x1017) {
                    g.overlap = qint16(b.u16());
                    g.gap = b.u16();
                    g.grbit = b.u16();
                } else if (id == 0x1019) {
                    g.start = b.u16();
                    g.donut = b.u16();
                } else if (id == 0x101B) {
                    g.bubbleRatio = std::clamp<int>(b.u16(), 0, 300);
                    g.bubbleWidth = b.u16() == 2;
                    const int flags = b.u16();
                    g.bubbles = flags & 1;
                    g.negBubbles = flags & 2;
                } else {
                    g.grbit = b.u16();
                }
            }
            break;
        case 0x103A:   // Chart3d: the model has no depth
            if (curGroup >= 0) groups[curGroup].is3d = true;
            break;
        case 0x101C: {   // ChartLine: the lines a chart group draws between its series' points
            const int what = b.u16();
            if (curGroup >= 0 && !b.bad()) {
                if (what == 0) groups[curGroup].dropLines = true;
                else if (what == 1) groups[curGroup].hiLowLines = true;
            }
            break;
        }
        case 0x103C:   // Dropbar: the up-down bars of a line group
            if (curGroup >= 0) groups[curGroup].upDownBars = true;
            break;
        case 0x1045: {   // SerToCrt: the group a series is in
            const int g = b.u16();
            if (curSeries >= 0 && !b.bad()) series[curSeries].group = g;
            break;
        }
        case 0x1006: {   // DataFormat: the look of a series, or of a point of it
            const int point = b.u16();
            inFormat = curSeries >= 0 && !b.bad() && point == 0xFFFF;
            break;
        }
        case 0x1032:   // Frame: of the chart area when it stands in the chart itself, else of the plot area or of a text
            chartFrame = stack.isEmpty() || stack.last() == 0x1002;
            break;
        case 0x100A:   // AreaFormat
            if (chartFrame && !stack.isEmpty() && stack.last() == 0x1032) {
                const quint32 fore = b.u32();
                b.u32();
                const int fills = b.u16();
                const int flags = b.u16();
                if (!b.bad()) {
                    frameFillNone = fills == 0;
                    frameFill = (fills == 1) ? ((flags & 1) ? QColor(Qt::white) : colorOf(fore)) : QColor();
                }
            } else if (inFormat && curSeries >= 0) {
                const quint32 fore = b.u32();
                b.u32();
                const int fills = b.u16();
                const int flags = b.u16();
                if (!b.bad() && fills == 1 && !(flags & 1)) series[curSeries].fill = colorOf(fore);
            }
            break;
        case 0x1007:   // LineFormat
            if (chartFrame && !stack.isEmpty() && stack.last() == 0x1032) {
                const quint32 rgb = b.u32();
                const int style = b.u16();
                const int weight = qint16(b.u16());
                const int flags = b.u16();
                if (!b.bad()) {
                    frameLine.set = true;
                    frameLine.none = style == 5;
                    frameLine.color = (flags & 1) ? QColor(Qt::black) : colorOf(rgb);
                    frameLine.width = weight < 0 ? 0.25 : 0.75 * (std::min(weight, 2) + 1);   // (hairline, thin, medium, thick)
                }
            } else if (inFormat && curSeries >= 0) {
                const quint32 rgb = b.u32();
                const int style = b.u16();
                b.u16();
                const int flags = b.u16();
                if (!b.bad()) {
                    RawSeries &s = series[curSeries];
                    s.lineSet = true;
                    s.lineNone = style == 5;
                    if (!(flags & 1) && style != 5) s.line = colorOf(rgb);
                }
            }
            break;
        case 0x1009:   // MarkerFormat
            if (inFormat && curSeries >= 0) {
                b.skip(8);
                const int imk = b.u16();
                if (!b.bad()) series[curSeries].marker = imk;
            }
            break;
        case 0x100C:   // AttachedLabel: what the labels of a series show
            if (inFormat && curSeries >= 0) {
                const int flags = b.u16();
                if (!b.bad()) {
                    RawSeries &s = series[curSeries];
                    s.showValue = flags & 1;
                    s.showPercent = flags & 6;
                    s.showCategory = flags & 0x14;
                    s.showSeries = flags & 0x40;
                }
            }
            break;
        case 0x105D:   // SerFmt
            if (inFormat && curSeries >= 0) {
                const int flags = b.u16();
                if (!b.bad()) series[curSeries].smooth = flags & 1, series[curSeries].bubble3d = flags & 2;
            }
            break;
        default: break;
        }
    }

    // ---- the model
    Chart c = blankChart(defaultTheme());
    if (seriesTooMany) res.lost = true;
    bool any3d = false, anySurface = false;
    QVector<int> planOf(groups.size(), -1);
    for (int gi = 0; gi < groups.size(); ++gi) {
        const RawGroup &g = groups[gi];
        const bool known = g.kind == 0x1017 || g.kind == 0x1018 || g.kind == 0x1019 || g.kind == 0x101A || g.kind == 0x103E || g.kind == 0x1040 || g.kind == 0x101B || g.kind == 0x103F;
        if (!known) {
            res.lost = true;
            continue;
        }
        if (g.is3d) any3d = true;
        if (g.kind == 0x103F) anySurface = true;
        ChartPlot p;
        switch (g.kind) {
        case 0x1017:
            p.type = ChartType::Bar;
            p.horizontal = g.grbit & 1;
            p.grouping = (g.grbit & 4) ? ChartGrouping::PercentStacked : (g.grbit & 2) ? ChartGrouping::Stacked : ChartGrouping::Clustered;
            p.overlap = p.grouping == ChartGrouping::Clustered ? std::clamp(g.overlap, -100, 100) : 100;
            p.gapWidth = std::clamp(g.gap, 0, 500);
            break;
        case 0x1018:
        case 0x101A:
            p.type = g.kind == 0x1018 ? ChartType::Line : ChartType::Area;
            p.grouping = (g.grbit & 2) ? ChartGrouping::PercentStacked : (g.grbit & 1) ? ChartGrouping::Stacked : ChartGrouping::Standard;
            p.dropLines = g.dropLines;
            p.hiLowLines = g.hiLowLines;
            break;
        case 0x1019:
            p.type = g.donut > 0 ? ChartType::Doughnut : ChartType::Pie;
            p.grouping = ChartGrouping::Standard;
            p.firstSliceAngle = std::clamp(g.start, 0, 360);
            if (g.donut > 0) p.holeSize = std::clamp(g.donut, 10, 90);
            break;
        case 0x103E:
        case 0x1040:
            p.type = ChartType::Radar;
            p.grouping = ChartGrouping::Standard;
            p.filled = g.kind == 0x1040;
            break;
        case 0x103F:   // surface: the model has no surface, so it is the kind the XML reader makes of one (drawn as columns of its values), and what it looked like is named
            p.type = ChartType::Other;
            p.grouping = ChartGrouping::Standard;
            res.surface = true;
            break;
        default:
            p.type = ChartType::Scatter;
            p.grouping = ChartGrouping::Standard;
            p.bubbles = g.bubbles;
            if (g.bubbles) {
                p.bubbleScale = g.bubbleRatio;
                p.sizeAsWidth = g.bubbleWidth;
                p.showNegBubbles = g.negBubbles;
            }
            break;
        }
        p.varyColors = g.varied;
        planOf[gi] = int(c.plots.size());
        c.plots.append(p);
    }
    // a surface's vertical axis is the z axis: its title is the one linked as 7, and the one linked as 2 belongs to the series axis
    if (anySurface)
        for (int side = 0; side < 2; ++side) {
            axes[side][1].hasTitle = axes[side][2].hasTitle;
            axes[side][1].title = axes[side][2].title;
            axes[side][1].titleRef = axes[side][2].titleRef;
        }
    // the series, each in its group
    QVector<bool> markerSeen(c.plots.size(), false), markerOn(c.plots.size(), false), lineOn(c.plots.size(), false), smoothOn(c.plots.size(), false);
    QVector<int> unjoined(c.plots.size(), 0);   // the series of each plot that say they have no line
    for (const RawSeries &r : series) {
        const int gi = r.group;
        const int pi = gi >= 0 && gi < planOf.size() ? planOf[gi] : -1;   // (a series of a group that is not there, or past the limit, is left out)
        if (pi < 0) {
            res.lost = true;
            continue;
        }
        ChartPlot &p = c.plots[pi];
        ChartSeries s;
        s.name = r.name.left(kChartMaxLabel);
        s.nameRef = r.nameRef;
        s.valueRef = r.valueRef;
        s.values = r.values;
        if (p.bubbles) {
            s.sizes = r.sizes;
            s.sizeRef = r.sizeRef;
            s.bubble3D = r.bubble3d;
        }
        if (p.type == ChartType::Scatter) {
            s.xRef = r.categoryRef;
            for (const QString &t : r.categories) {
                bool ok = false;
                const double v = t.trimmed().toDouble(&ok);
                s.xValues << (ok ? v : std::numeric_limits<double>::quiet_NaN());
            }
        } else {
            s.categoryRef = r.categoryRef;
            for (const QString &t : r.categories) s.categories << t.left(kChartMaxLabel);
        }
        const bool lineLike = p.type == ChartType::Line || (p.type == ChartType::Scatter && !p.bubbles) || (p.type == ChartType::Radar && !p.filled);
        const QColor color = lineLike ? r.line : r.fill;
        if (color.isValid() && p.type != ChartType::Pie && p.type != ChartType::Doughnut) {
            s.color = color;
            s.colorFromFile = true;
        }
        s.smooth = r.smooth;
        if (r.marker >= 0) {
            s.marker.symbol = markerOf(r.marker);
            markerSeen[pi] = true;
            if (r.marker != 0) markerOn[pi] = true;
        }
        if (r.lineSet && !r.lineNone) lineOn[pi] = true;
        if (r.lineSet && r.lineNone) ++unjoined[pi];
        if (r.smooth) smoothOn[pi] = true;
        s.labels.value = r.showValue;
        s.labels.percent = r.showPercent;
        s.labels.category = r.showCategory;
        s.labels.series = r.showSeries;
        p.series.append(s);
    }
    // the up-down bars of the group each plot is (told of a stock chart below)
    QVector<bool> barsOf(c.plots.size(), false);
    for (int gi = 0; gi < groups.size(); ++gi)
        if (planOf[gi] >= 0 && planOf[gi] < barsOf.size()) barsOf[planOf[gi]] = groups[gi].upDownBars;
    for (int pi = 0; pi < c.plots.size(); ++pi) {
        ChartPlot &p = c.plots[pi];
        // a line group of three or four series that are not joined and have high-low lines is a stock chart (the old format has no record of its own for it)
        if (p.type == ChartType::Line && p.hiLowLines && unjoined[pi] == p.series.size() && (p.series.size() == 3 || p.series.size() == 4)) {
            p.stock = true;
            p.upDownBars = p.series.size() == 4 && barsOf[pi];
        }
        if (p.type == ChartType::Line) p.markers = !markerSeen[pi] || markerOn[pi];
        if (p.type == ChartType::Radar) p.markers = markerSeen[pi] && markerOn[pi];
        if (p.type == ChartType::Scatter) {
            p.lines = lineOn[pi] && !p.bubbles;
            p.smooth = smoothOn[pi];
        }
    }
    // plots with no series have nothing to draw
    {
        QVector<ChartPlot> kept;
        QVector<int> parentOf;
        for (int gi = 0; gi < groups.size(); ++gi)
            if (planOf[gi] >= 0 && !c.plots[planOf[gi]].series.isEmpty()) {
                kept.append(c.plots[planOf[gi]]);
                parentOf.append(groups[gi].parent);
            }
        c.plots = kept;
        // the axes: a pair for each side that has a plot that is drawn against axes
        bool sideUsed[2] = {false, false}, horizontal = false, scatterOnly[2] = {true, true};
        for (int i = 0; i < c.plots.size(); ++i) {
            const bool round = c.plots[i].type == ChartType::Pie || c.plots[i].type == ChartType::Doughnut;
            const int side = parentOf[i];
            if (round) continue;
            if (!sideUsed[side] && side == 0) horizontal = c.plots[i].horizontal;
            sideUsed[side] = true;
            if (c.plots[i].type != ChartType::Scatter) scatterOnly[side] = false;
            c.plots[i].axisIds[0] = side ? 1003 : 1001;
            c.plots[i].axisIds[1] = side ? 1004 : 1002;
        }
        for (int side = 0; side < 2; ++side) {
            if (!sideUsed[side]) continue;
            const qint64 catId = side ? 1003 : 1001, valId = side ? 1004 : 1002;
            ChartAxis cat = makeAxis(scatterOnly[side] ? ChartAxis::Value : ChartAxis::Category, catId, valId, horizontal ? QStringLiteral("l") : QStringLiteral("b"), axes[side][0]);
            ChartAxis val = makeAxis(ChartAxis::Value, valId, catId, horizontal ? QStringLiteral("b") : QStringLiteral("l"), axes[side][1]);
            val.between = axes[side][0].between;
            if (scatterOnly[side]) cat.between = false;
            if (side) {
                cat.deleted = true;
                cat.position = horizontal ? QStringLiteral("r") : QStringLiteral("t");
                val.position = horizontal ? QStringLiteral("t") : QStringLiteral("r");
                val.crosses = QStringLiteral("max");
            }
            c.axes << cat << val;
        }
    }
    // a stock group that fits no form (its volume against a second pair of axes is the only other plot a form has) is the line group it was drawn as
    {
        const bool fits = chartStockForm(c) != ChartStockForm::None;
        for (ChartPlot &p : c.plots) {
            if (!p.stock) continue;
            if (fits) p.markers = false;
            else p.stock = p.upDownBars = false;
        }
    }
    if (titleSet) {
        c.title.present = true;
        c.title.automatic = titleAuto;
        c.title.text = titleAuto ? QString() : titleText;
        c.title.ref = titleRef;
    }
    c.background = frameFill;
    c.backgroundNone = frameFillNone;
    c.border = frameLine;
    c.legend.shown = legendShown;
    c.legend.position = legendPosition;
    if (any3d) res.lost = true;
    res.chart = c;
    res.read = !c.plots.isEmpty();
    return res;
}

} // namespace jp::office::sheet
