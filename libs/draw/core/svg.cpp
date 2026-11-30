#include "core/svg.h"

#include "core/drawnwords.h"

#include <QHash>
#include <QBuffer>
#include <QCryptographicHash>
#include <QMutex>
#include <QImageReader>
#include <QPaintDevice>
#include <QPaintEngine>
#include <QPainter>
#include <QPainterPathStroker>
#include <QRegularExpression>
#include <QSet>
#include <QSvgRenderer>
#include <QTransform>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtMath>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <atomic>
#include <functional>
#include <list>
#include <utility>
#include <vector>

namespace jp::svg {

static thread_local qint64 g_walkSteps = 0;
qint64 walkStepsForTest() { return g_walkSteps; }

namespace {

const QString svgNs = QStringLiteral("http://www.w3.org/2000/svg");
const QString xlinkNs = QStringLiteral("http://www.w3.org/1999/xlink");
const QString xmlNs = QStringLiteral("http://www.w3.org/XML/1998/namespace");

struct Node {
    QString name;
    QHash<QString, QString> attrs;
    QVector<int> children;
    QString text;               // a <style> element's CSS
};

// Reads numbers the way SVG writes them: "1.5.5" is 1.5 then .5, "1-2" is 1
// then -2, and commas count as spaces.
class Scanner {
public:
    explicit Scanner(const QString &s) : m_s(s) {}
    bool atEnd() { skip(); return m_i >= m_s.size(); }
    QChar peek() { skip(); return m_i < m_s.size() ? m_s[m_i] : QChar(); }
    QChar take() { skip(); return m_i < m_s.size() ? m_s[m_i++] : QChar(); }
    bool number(double *out)
    {
        skip();
        const qsizetype n = m_s.size();
        qsizetype i = m_i;
        if (i < n && (m_s[i] == '+' || m_s[i] == '-')) ++i;
        bool digits = false;
        while (i < n && m_s[i] >= '0' && m_s[i] <= '9') { ++i; digits = true; }
        if (i < n && m_s[i] == '.')
            for (++i; i < n && m_s[i] >= '0' && m_s[i] <= '9'; ++i) digits = true;
        if (!digits) return false;
        if (i < n && (m_s[i] == 'e' || m_s[i] == 'E')) {
            qsizetype j = i + 1;
            if (j < n && (m_s[j] == '+' || m_s[j] == '-')) ++j;
            if (j < n && m_s[j] >= '0' && m_s[j] <= '9') {
                while (j < n && m_s[j] >= '0' && m_s[j] <= '9') ++j;
                i = j;
            }
        }
        *out = QStringView(m_s).mid(m_i, i - m_i).toDouble();
        m_i = i;
        return true;
    }
    // Arc flags are single digits that may run together: "a1 1 0 001 1".
    bool flag(bool *out)
    {
        skip();
        if (m_i < m_s.size() && (m_s[m_i] == '0' || m_s[m_i] == '1')) {
            *out = m_s[m_i++] == '1';
            return true;
        }
        return false;
    }

private:
    void skip() { while (m_i < m_s.size() && (m_s[m_i].isSpace() || m_s[m_i] == ',')) ++m_i; }
    const QString &m_s;
    qsizetype m_i = 0;
};

QVector<double> numbers(const QString &s)
{
    QVector<double> v;
    Scanner sc(s);
    double x;
    while (sc.number(&x)) v << x;
    return v;
}

// A length in user units; `ref` is what 100% means.
double length(const QString &in, double ref, double def = 0)
{
    const QString s = in.trimmed();
    static const QRegularExpression re(QStringLiteral("^([+-]?(?:\\d+\\.?\\d*|\\.\\d+)(?:[eE][+-]?\\d+)?)\\s*([a-zA-Z%]*)$"));
    const auto m = re.match(s);
    if (!m.hasMatch()) return def;
    const double v = m.captured(1).toDouble();
    const QString u = m.captured(2).toLower();
    if (u.isEmpty() || u == QLatin1String("px")) return v;
    if (u == QLatin1String("pt")) return v * 4.0 / 3.0;
    if (u == QLatin1String("pc")) return v * 16;
    if (u == QLatin1String("in")) return v * 96;
    if (u == QLatin1String("cm")) return v * 96 / 2.54;
    if (u == QLatin1String("mm")) return v * 96 / 25.4;
    if (u == QLatin1String("em")) return v * 16;
    if (u == QLatin1String("ex")) return v * 8;
    if (u == QLatin1String("%")) return v * ref / 100;
    return v;
}

QTransform transformOf(const QString &s)
{
    QTransform m;
    static const QRegularExpression re(QStringLiteral("(matrix|translate|scale|rotate|skewX|skewY)\\s*\\(([^)]*)\\)"));
    for (auto it = re.globalMatch(s); it.hasNext();) {
        const auto mt = it.next();
        const QVector<double> v = numbers(mt.captured(2));
        const QString f = mt.captured(1);
        QTransform t;
        if (v.isEmpty()) continue;
        if (f == QLatin1String("matrix") && v.size() >= 6) t = QTransform(v[0], v[1], v[2], v[3], v[4], v[5]);
        else if (f == QLatin1String("translate")) t.translate(v[0], v.value(1));
        else if (f == QLatin1String("scale")) t.scale(v[0], v.size() > 1 ? v[1] : v[0]);
        else if (f == QLatin1String("rotate")) {
            if (v.size() >= 3) t.translate(v[1], v[2]);
            t.rotate(v[0]);
            if (v.size() >= 3) t.translate(-v[1], -v[2]);
        } else if (f == QLatin1String("skewX")) t.shear(std::tan(qDegreesToRadians(v[0])), 0);
        else if (f == QLatin1String("skewY")) t.shear(0, std::tan(qDegreesToRadians(v[0])));
        // The first transform in the list is the outermost.
        m = t * m;
    }
    return m;
}

struct Style {
    QString fill = QStringLiteral("black"), stroke = QStringLiteral("none");
    double strokeWidth = 1, fillOpacity = 1, strokeOpacity = 1, opacity = 1;
    Qt::PenCapStyle cap = Qt::FlatCap;
    Qt::PenJoinStyle join = Qt::MiterJoin;
    bool evenOdd = false, hidden = false, clipEvenOdd = false;
    QColor color;
    QVector<double> dashes;
    double dashOffset = 0;
    QPainterPath clip;              // where clip paths leave the element showing, in the drawing's coordinates
    bool clipped = false;
};

// A part of the drawing QSvgRenderer draws whole (a shape, text, a picture):
// its element, counted in document order from the root, and what clips it.
struct Leaf {
    int node = 0;
    bool clipped = false;
    QPainterPath clip;
};

const QStringList &styleProperties()
{
    static const QStringList p = {QStringLiteral("fill"), QStringLiteral("stroke"), QStringLiteral("stroke-width"),
                                  QStringLiteral("fill-opacity"), QStringLiteral("stroke-opacity"), QStringLiteral("opacity"),
                                  QStringLiteral("stroke-linecap"), QStringLiteral("stroke-linejoin"), QStringLiteral("fill-rule"),
                                  QStringLiteral("visibility"), QStringLiteral("display"), QStringLiteral("color"),
                                  QStringLiteral("stroke-dasharray"), QStringLiteral("stroke-dashoffset"),
                                  QStringLiteral("clip-path"), QStringLiteral("clip-rule")};
    return p;
}

using Decls = QVector<QPair<QString, QString>>;

Decls declarations(const QString &css)
{
    Decls d;
    for (const QString &part : css.split(';')) {
        const qsizetype colon = part.indexOf(':');
        if (colon < 0) continue;
        QString value = part.mid(colon + 1).trimmed();
        value.remove(QLatin1String("!important")).squeeze();
        d << qMakePair(part.left(colon).trimmed().toLower(), value.trimmed());
    }
    return d;
}

struct Rule {
    QString element, id;
    QStringList classes;
    int specificity = 0;
    Decls decls;
};

QVector<Rule> styleSheet(QString css)
{
    static const QRegularExpression comments(QStringLiteral("/\\*.*?\\*/"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression block(QStringLiteral("([^{}]+)\\{([^}]*)\\}"));
    static const QRegularExpression simple(QStringLiteral("^([a-zA-Z][\\w-]*|\\*)?((?:[.#][\\w-]+)*)$"));
    static const QRegularExpression part(QStringLiteral("([.#])([\\w-]+)"));
    css.remove(comments);
    QVector<Rule> rules;
    for (auto it = block.globalMatch(css); it.hasNext();) {
        const auto b = it.next();
        const Decls decls = declarations(b.captured(2));
        for (QString sel : b.captured(1).split(',')) {
            // Only the last simple selector counts: "svg .a" is read as ".a".
            sel = sel.trimmed().split(QRegularExpression(QStringLiteral("[\\s>+~]+"))).last();
            const auto m = simple.match(sel);
            if (!m.hasMatch() || sel.isEmpty() || sel.startsWith('@')) continue;
            Rule r;
            r.element = m.captured(1) == QLatin1String("*") ? QString() : m.captured(1);
            for (auto pi = part.globalMatch(m.captured(2)); pi.hasNext();) {
                const auto p = pi.next();
                if (p.captured(1) == QLatin1String("#")) r.id = p.captured(2);
                else r.classes << p.captured(2);
            }
            r.specificity = (r.id.isEmpty() ? 0 : 100) + 10 * int(r.classes.size()) + (r.element.isEmpty() ? 0 : 1);
            r.decls = decls;
            rules << r;
        }
    }
    std::stable_sort(rules.begin(), rules.end(), [](const Rule &a, const Rule &b) { return a.specificity < b.specificity; });
    return rules;
}

QColor rgbFunction(const QString &v)
{
    static const QRegularExpression re(QStringLiteral("^rgba?\\(([^)]*)\\)$"));
    static const QRegularExpression sep(QStringLiteral("[\\s,/]+"));
    const auto m = re.match(v);
    if (!m.hasMatch()) return {};
    const QStringList parts = m.captured(1).split(sep, Qt::SkipEmptyParts);
    if (parts.size() < 3) return {};
    auto channel = [](const QString &p) {
        return std::clamp(p.endsWith('%') ? p.chopped(1).toDouble() * 2.55 : p.toDouble(), 0.0, 255.0);
    };
    QColor c(qRound(channel(parts[0])), qRound(channel(parts[1])), qRound(channel(parts[2])));
    if (parts.size() > 3) c.setAlphaF(float(std::clamp(parts[3].endsWith('%') ? parts[3].chopped(1).toDouble() / 100 : parts[3].toDouble(), 0.0, 1.0)));
    return c;
}

QColor plainColor(const QString &in, const QColor &current)
{
    const QString v = in.trimmed();
    if (v.compare(QLatin1String("currentColor"), Qt::CaseInsensitive) == 0) return current;
    if (v.startsWith(QLatin1String("rgb"), Qt::CaseInsensitive)) return rgbFunction(v.toLower());
    // CSS puts alpha last (#RRGGBBAA); Qt reads it first.
    if (v.startsWith('#') && (v.size() == 9 || v.size() == 5)) {
        const QString h = v.size() == 9 ? v.mid(1) : QString(v[1]) + v[1] + v[2] + v[2] + v[3] + v[3] + v[4] + v[4];
        QColor c = QColor::fromString(QStringView(QString('#' + h.left(6))));
        c.setAlpha(h.mid(6, 2).toInt(nullptr, 16));
        return c;
    }
    return QColor::fromString(QStringView(v));
}

} // namespace

void arcTo(QPainterPath &path, QPointF p0, double rx, double ry, double phiDeg, bool large, bool sweep, QPointF p1)
{
    if (rx == 0 || ry == 0) { path.lineTo(p1); return; }
    if (p0 == p1) return;
    rx = std::abs(rx); ry = std::abs(ry);
    const double phi = qDegreesToRadians(phiDeg), c = std::cos(phi), s = std::sin(phi);
    const double dx = (p0.x() - p1.x()) / 2, dy = (p0.y() - p1.y()) / 2;
    const double x1 = c * dx + s * dy, y1 = -s * dx + c * dy;
    double lam = (x1 * x1) / (rx * rx) + (y1 * y1) / (ry * ry);
    if (lam > 1) { rx *= std::sqrt(lam); ry *= std::sqrt(lam); }
    double num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    double den = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    double k = den == 0 ? 0 : std::sqrt(std::max(0.0, num / den));
    if (large == sweep) k = -k;
    const double cx1 = k * rx * y1 / ry, cy1 = -k * ry * x1 / rx;
    const double cx = c * cx1 - s * cy1 + (p0.x() + p1.x()) / 2, cy = s * cx1 + c * cy1 + (p0.y() + p1.y()) / 2;
    auto ang = [](double ux, double uy, double vx, double vy) { return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy); };
    const double t1 = ang(1, 0, (x1 - cx1) / rx, (y1 - cy1) / ry);
    double dt = ang((x1 - cx1) / rx, (y1 - cy1) / ry, (-x1 - cx1) / rx, (-y1 - cy1) / ry);
    if (!sweep && dt > 0) dt -= 2 * M_PI;
    if (sweep && dt < 0) dt += 2 * M_PI;
    const int segs = std::max(1, int(std::ceil(std::abs(dt) / (M_PI / 2))));
    const double d = dt / segs;
    const double alpha = 4.0 / 3.0 * std::tan(d / 4);
    double t = t1;
    for (int i = 0; i < segs; ++i) {
        const double c1 = std::cos(t), s1 = std::sin(t), c2 = std::cos(t + d), s2 = std::sin(t + d);
        auto pt = [&](double x, double y) { return QPointF(cx + c * rx * x - s * ry * y, cy + s * rx * x + c * ry * y); };
        path.cubicTo(pt(c1 - alpha * s1, s1 + alpha * c1), pt(c2 + alpha * s2, s2 - alpha * c2), i == segs - 1 ? p1 : pt(c2, s2));
        t += d;
    }
}

QPainterPath pathData(const QString &d)
{
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    Scanner sc(d);
    QPointF cur, start, ctrl;
    QChar cmd;
    bool lastCubic = false, lastQuad = false, drawn = false;
    // A subpath of zero length ("M12 16h0") draws a dot with round or square
    // ends, but QPainterPath drops a line to where it already is; such a line
    // gets a length too small to see.
    auto lineTo = [&](const QPointF &to) {
        if (to != cur) { path.lineTo(to); drawn = true; }
        else if (!drawn) { path.lineTo(to + QPointF(0.01, 0)); drawn = true; }
        cur = to;
    };
    while (!sc.atEnd()) {
        const QChar c = sc.peek();
        if (c.isLetter()) cmd = sc.take();
        else if (cmd.isNull()) break;
        const bool rel = cmd.isLower();
        const QPointF base = rel ? cur : QPointF();
        double v[6];
        auto read = [&](int k) {
            for (int i = 0; i < k; ++i)
                if (!sc.number(&v[i])) return false;
            return true;
        };
        bool cubic = false, quad = false;
        switch (cmd.toUpper().unicode()) {
        case 'M':
            if (!read(2)) return path;
            cur = base + QPointF(v[0], v[1]);
            path.moveTo(cur);
            start = cur;
            drawn = false;
            // Further pairs after a move are lines.
            cmd = rel ? QChar('l') : QChar('L');
            break;
        case 'L':
            if (!read(2)) return path;
            lineTo(base + QPointF(v[0], v[1]));
            break;
        case 'H':
            if (!read(1)) return path;
            lineTo(QPointF(rel ? cur.x() + v[0] : v[0], cur.y()));
            break;
        case 'V':
            if (!read(1)) return path;
            lineTo(QPointF(cur.x(), rel ? cur.y() + v[0] : v[0]));
            break;
        case 'C': {
            if (!read(6)) return path;
            const QPointF c1 = base + QPointF(v[0], v[1]);
            ctrl = base + QPointF(v[2], v[3]);
            cur = base + QPointF(v[4], v[5]);
            path.cubicTo(c1, ctrl, cur);
            cubic = true;
            drawn = true;
            break;
        }
        case 'S': {
            if (!read(4)) return path;
            const QPointF c1 = lastCubic ? 2 * cur - ctrl : cur;
            ctrl = base + QPointF(v[0], v[1]);
            cur = base + QPointF(v[2], v[3]);
            path.cubicTo(c1, ctrl, cur);
            cubic = true;
            drawn = true;
            break;
        }
        case 'Q':
            if (!read(4)) return path;
            ctrl = base + QPointF(v[0], v[1]);
            cur = base + QPointF(v[2], v[3]);
            path.quadTo(ctrl, cur);
            quad = true;
            drawn = true;
            break;
        case 'T':
            if (!read(2)) return path;
            ctrl = lastQuad ? 2 * cur - ctrl : cur;
            cur = base + QPointF(v[0], v[1]);
            path.quadTo(ctrl, cur);
            quad = true;
            drawn = true;
            break;
        case 'A': {
            bool large = false, sweep = false;
            if (!read(3) || !sc.flag(&large) || !sc.flag(&sweep) || !sc.number(&v[3]) || !sc.number(&v[4])) return path;
            const QPointF to = base + QPointF(v[3], v[4]);
            if (to == cur) break;
            arcTo(path, cur, v[0], v[1], v[2], large, sweep, to);
            cur = to;
            drawn = true;
            break;
        }
        case 'Z':
            if (!drawn) lineTo(start);
            path.closeSubpath();
            cur = start;
            // Numbers can't follow a close without a new command.
            cmd = QChar();
            break;
        default:
            return path;
        }
        lastCubic = cubic;
        lastQuad = quad;
    }
    return path;
}

// `leaves`, when given, is filled with the drawing's parts in the order they
// are drawn, each with the clipping that covers it, and nothing is drawn.
static Drawing readParts(const QByteArray &svg, const QColor &currentColor, std::vector<Leaf> *leaves, const ReadLimits *limits = nullptr)
{
    Drawing out;
    std::vector<Node> nodes;
    QVector<int> stack;
    QXmlStreamReader r(svg);
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const QString ns = r.namespaceUri().toString();
            if (!ns.isEmpty() && ns != svgNs) {
                r.skipCurrentElement();
                continue;
            }
            Node n;
            n.name = r.name().toString();
            for (const QXmlStreamAttribute &a : r.attributes()) {
                const QString ans = a.namespaceUri().toString();
                if (ans.isEmpty() || ans == xlinkNs) n.attrs.insert(a.name().toString(), a.value().toString());
            }
            nodes.push_back(n);
            const int idx = int(nodes.size()) - 1;
            if (!stack.isEmpty()) nodes[stack.last()].children << idx;
            stack << idx;
        } else if (r.isEndElement()) {
            if (!stack.isEmpty()) stack.removeLast();
        } else if (r.isCharacters() && !stack.isEmpty() && nodes[stack.last()].name == QLatin1String("style")) {
            nodes[stack.last()].text += r.text();
        }
    }
    if (nodes.empty() || nodes[0].name != QLatin1String("svg")) return out;

    QHash<QString, int> byId;
    QVector<Rule> rules;
    for (int i = 0; i < int(nodes.size()); ++i) {
        if (const QString id = nodes[i].attrs.value(QStringLiteral("id")); !id.isEmpty()) byId.insert(id, i);
        if (nodes[i].name == QLatin1String("style")) rules += styleSheet(nodes[i].text);
    }
    std::stable_sort(rules.begin(), rules.end(), [](const Rule &a, const Rule &b) { return a.specificity < b.specificity; });

    // The declarations that apply to a node, weakest first.
    auto declsOf = [&](const Node &n) {
        Decls d;
        for (const QString &p : styleProperties())
            if (n.attrs.contains(p)) d << qMakePair(p, n.attrs.value(p));
        const QStringList classes = n.attrs.value(QStringLiteral("class")).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        for (const Rule &rule : std::as_const(rules)) {
            if (!rule.element.isEmpty() && rule.element != n.name) continue;
            if (!rule.id.isEmpty() && rule.id != n.attrs.value(QStringLiteral("id"))) continue;
            bool all = true;
            for (const QString &c : rule.classes) all = all && classes.contains(c);
            if (all) d += rule.decls;
        }
        d += declarations(n.attrs.value(QStringLiteral("style")));
        return d;
    };

    // A gradient paints with its first color.
    QHash<QString, QColor> gradients;
    std::function<QColor(int, int)> gradientColor = [&](int idx, int depth) -> QColor {
        const Node &g = nodes[idx];
        for (int ch : g.children) {
            if (nodes[ch].name != QLatin1String("stop")) continue;
            QString color = QStringLiteral("black");
            double opacity = 1;
            const Decls d = [&] {
                Decls s;
                for (const QString &p : {QStringLiteral("stop-color"), QStringLiteral("stop-opacity")})
                    if (nodes[ch].attrs.contains(p)) s << qMakePair(p, nodes[ch].attrs.value(p));
                return s + declarations(nodes[ch].attrs.value(QStringLiteral("style")));
            }();
            for (const auto &[k, v] : d) {
                if (k == QLatin1String("stop-color")) color = v;
                else if (k == QLatin1String("stop-opacity")) opacity = v.endsWith('%') ? v.chopped(1).toDouble() / 100 : v.toDouble();
            }
            QColor c = plainColor(color, currentColor);
            if (c.isValid()) c.setAlphaF(float(c.alphaF() * std::clamp(opacity, 0.0, 1.0)));
            return c;
        }
        QString href = g.attrs.value(QStringLiteral("href"));
        if (href.startsWith('#') && depth < 8)
            if (const int t = byId.value(href.mid(1), -1); t >= 0) return gradientColor(t, depth + 1);
        return {};
    };
    for (auto it = byId.cbegin(); it != byId.cend(); ++it)
        if (nodes[it.value()].name.endsWith(QLatin1String("Gradient"))) gradients.insert(it.key(), gradientColor(it.value(), 0));

    const Node &root = nodes[0];
    const QVector<double> vb = numbers(root.attrs.value(QStringLiteral("viewBox")));
    const QString wAttr = root.attrs.value(QStringLiteral("width")), hAttr = root.attrs.value(QStringLiteral("height"));
    const bool hasBox = vb.size() == 4 && vb[2] > 0 && vb[3] > 0;
    double w = wAttr.endsWith('%') ? 0 : length(wAttr, 0), h = hAttr.endsWith('%') ? 0 : length(hAttr, 0);
    if (hasBox) {
        out.viewBox = QRectF(vb[0], vb[1], vb[2], vb[3]);
        if (w <= 0 && h <= 0) { w = vb[2]; h = vb[3]; }
        else if (w <= 0) w = h * vb[2] / vb[3];
        else if (h <= 0) h = w * vb[3] / vb[2];
    } else {
        if (w <= 0) w = 300;
        if (h <= 0) h = 150;
        out.viewBox = QRectF(0, 0, w, h);
    }
    out.size = QSizeF(w * 0.75, h * 0.75);
    const double vw = out.viewBox.width(), vh = out.viewBox.height(), diag = std::sqrt((vw * vw + vh * vh) / 2);

    auto colorOf = [&](const QString &paint, const QColor &current) -> QColor {
        const QString v = paint.trimmed();
        if (v.isEmpty() || v == QLatin1String("none") || v == QLatin1String("transparent")) return {};
        if (v.startsWith(QLatin1String("url("))) {
            const qsizetype close = v.indexOf(')');
            const QString id = v.mid(4, close - 4).trimmed().remove('"').remove('\'').mid(1);
            if (const QColor g = gradients.value(id); g.isValid()) return g;
            const QString fallback = v.mid(close + 1).trimmed();
            return fallback.isEmpty() ? QColor() : plainColor(fallback, current);
        }
        return plainColor(v, current);
    };

    // Each element's declarations and transform, worked out once: <use>
    // can draw the same element many times.
    std::vector<Decls> nodeDecls(nodes.size());
    std::vector<QTransform> nodeTransforms(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
        nodeDecls[i] = declsOf(nodes[i]);
        if (const QString t = nodes[i].attrs.value(QStringLiteral("transform")); !t.isEmpty()) nodeTransforms[i] = transformOf(t);
    }

    auto apply = [&](Style &st, int idx, bool *display) {
        for (const auto &[k, v] : nodeDecls[idx]) {
            if (v == QLatin1String("inherit")) continue;
            if (k == QLatin1String("fill")) st.fill = v;
            else if (k == QLatin1String("stroke")) st.stroke = v;
            else if (k == QLatin1String("stroke-width")) st.strokeWidth = std::max(0.0, length(v, diag, st.strokeWidth));
            else if (k == QLatin1String("fill-opacity") || k == QLatin1String("stroke-opacity") || k == QLatin1String("opacity")) {
                const double o = std::clamp(v.endsWith('%') ? v.chopped(1).toDouble() / 100 : v.toDouble(), 0.0, 1.0);
                if (k == QLatin1String("fill-opacity")) st.fillOpacity = o;
                else if (k == QLatin1String("stroke-opacity")) st.strokeOpacity = o;
                else st.opacity *= o;
            } else if (k == QLatin1String("stroke-linecap"))
                st.cap = v == QLatin1String("round") ? Qt::RoundCap : v == QLatin1String("square") ? Qt::SquareCap : Qt::FlatCap;
            else if (k == QLatin1String("stroke-linejoin"))
                st.join = v == QLatin1String("round") ? Qt::RoundJoin : v == QLatin1String("bevel") ? Qt::BevelJoin : Qt::MiterJoin;
            else if (k == QLatin1String("fill-rule")) st.evenOdd = v == QLatin1String("evenodd");
            else if (k == QLatin1String("visibility")) st.hidden = v != QLatin1String("visible");
            else if (k == QLatin1String("display")) *display = v != QLatin1String("none");
            else if (k == QLatin1String("color")) { if (const QColor c = plainColor(v, st.color); c.isValid()) st.color = c; }
            else if (k == QLatin1String("stroke-dasharray")) {
                st.dashes.clear();
                for (const QString &part : v.split(QRegularExpression(QStringLiteral("[\\s,]+")), Qt::SkipEmptyParts))
                    st.dashes << std::max(0.0, length(part, diag));
                // An odd list repeats to make dash-gap pairs; all zeros is solid.
                if (st.dashes.size() % 2) st.dashes += st.dashes;
                if (std::all_of(st.dashes.cbegin(), st.dashes.cend(), [](double x) { return x <= 0; })) st.dashes.clear();
            } else if (k == QLatin1String("stroke-dashoffset")) st.dashOffset = length(v, diag);
            else if (k == QLatin1String("clip-rule")) st.clipEvenOdd = v == QLatin1String("evenodd");
        }
    };

    // Clipping: `clipSink` makes the shapes walked collect their outlines
    // (a clip path's shapes, an element's bounding box) instead of drawing.
    std::vector<QPainterPath> *clipSink = nullptr;
    bool clipUnsupported = false;   // a clip path of text, which has no outline here
    int current = 0;                // the element being walked
    std::function<bool(int, const QTransform &, int, int, QPainterPath *)> clipRegion;
    // The clip path an element names, as a node, or -1.
    auto clipPathOf = [&](int idx) -> int {
        QString v;
        for (const auto &[k, val] : nodeDecls[idx])
            if (k == QLatin1String("clip-path")) v = val.trimmed();
        const qsizetype close = v.indexOf(')');
        if (!v.startsWith(QLatin1String("url(")) || close < 0) return -1;
        const QString id = v.mid(4, close - 4).trimmed().remove('"').remove('\'');
        return id.startsWith('#') ? byId.value(id.mid(1), -1) : -1;
    };
    // A read with limits ends at the first passed: `stop` ends the walk, with what was made so far kept.
    bool stop = false;
    qint64 points = 0;
    auto passed = [&] {
        stop = true;
        out.skipped = out.overLimit = true;
    };
    auto counted = [&](size_t from) {
        for (size_t i = from; i < size_t(out.elements.size()); ++i) points += out.elements[int(i)].path.elementCount();
        if (limits && limits->points > 0 && points > limits->points) passed();
    };
    // An element cut to a clip: its fill inside the clip, and its stroke
    // inside it as an area of the stroke's color (a shape's line can't be cut).
    auto clipElement = [&](const Element &e, const QPainterPath &clip) {
        const double margin = e.stroke.isValid() ? e.strokeWidth * 2 : 0;
        if (clip.contains(e.path.boundingRect().adjusted(-margin, -margin, margin, margin))) {
            out.elements << e;
            return;
        }
        if (e.fill.isValid()) {
            Element part = e;
            part.stroke = QColor();
            part.path = e.path.intersected(clip);
            if (!part.path.isEmpty()) out.elements << part;
        }
        if (e.stroke.isValid()) {
            QPainterPathStroker stroker;
            stroker.setWidth(e.strokeWidth);
            stroker.setCapStyle(e.cap);
            stroker.setJoinStyle(e.join);
            stroker.setMiterLimit(4);
            if (!e.dashes.isEmpty()) {
                QList<qreal> dashes;
                for (double x : e.dashes) dashes << x / e.strokeWidth;
                stroker.setDashPattern(dashes);
                stroker.setDashOffset(e.dashOffset / e.strokeWidth);
            }
            Element line;
            line.fill = e.stroke;
            line.path = stroker.createStroke(e.path).intersected(clip);
            if (!line.path.isEmpty()) out.elements << line;
        }
    };

    auto add = [&](const QPainterPath &local, const QTransform &t, const Style &st, bool fillable) {
        if (clipSink) {
            if (st.hidden || local.isEmpty()) return;
            QPainterPath outline = t.map(local);
            outline.setFillRule(st.clipEvenOdd ? Qt::OddEvenFill : Qt::WindingFill);
            clipSink->push_back(outline);
            return;
        }
        if (leaves) {
            leaves->push_back({current, st.clipped, st.clip});
            return;
        }
        if (st.hidden || local.isEmpty() || stop) return;
        // (The outline is counted before it is copied, so that a path used again and again stops where the points are too many, not after they are all made.)
        if (limits && limits->points > 0 && points + local.elementCount() > limits->points) {
            passed();
            return;
        }
        if (limits && limits->elements > 0 && out.elements.size() >= limits->elements) {
            passed();
            return;
        }
        const size_t before = size_t(out.elements.size());
        Element e;
        e.path = t.map(local);
        e.path.setFillRule(st.evenOdd ? Qt::OddEvenFill : Qt::WindingFill);
        if (fillable) e.fill = colorOf(st.fill, st.color);
        e.stroke = st.strokeWidth > 0 ? colorOf(st.stroke, st.color) : QColor();
        if (e.fill.isValid()) e.fill.setAlphaF(float(e.fill.alphaF() * st.fillOpacity * st.opacity));
        if (e.stroke.isValid()) e.stroke.setAlphaF(float(e.stroke.alphaF() * st.strokeOpacity * st.opacity));
        e.strokeWidth = st.strokeWidth * std::sqrt(std::abs(t.determinant()));
        e.cap = st.cap;
        e.join = st.join;
        const double scale = std::sqrt(std::abs(t.determinant()));
        for (double x : st.dashes) e.dashes << x * scale;
        e.dashOffset = st.dashOffset * scale;
        if (!e.fill.isValid() && !e.stroke.isValid()) return;
        if (st.clipped) clipElement(e, st.clip);
        else out.elements << e;
        counted(before);
    };

    auto attr = [](const Node &n, const char *name, double ref) { return length(n.attrs.value(QLatin1String(name)), ref); };

    // `use` is the <use> element drawing a symbol, whose size it sets.
    // <use> can repeat a group that repeats another, ten times at each of
    // nine levels making a billion parts; the work stops at a fixed count.
    int budget = 200000;
    std::function<void(int, QTransform, Style, int, const Node *)> walk = [&](int idx, QTransform ctm, Style st, int depth, const Node *use) {
        ++g_walkSteps;
        ++out.steps;
        if (depth > 32) {
            out.skipped = true;
            return;
        }
        if (stop || --budget < 0 || out.elements.size() >= 100000 || (limits && limits->steps > 0 && out.steps > limits->steps)) {
            passed();
            return;
        }
        const Node &n = nodes[idx];
        bool display = true;
        apply(st, idx, &display);
        if (!display) return;
        ctm = nodeTransforms[idx] * ctm;
        const QString &name = n.name;
        if (!clipSink)
            if (const int cp = clipPathOf(idx); cp >= 0) {
                // A <use> is clipped in the space its picture is placed in.
                const QTransform at = name == QLatin1String("use") ? QTransform::fromTranslate(attr(n, "x", vw), attr(n, "y", vh)) * ctm : ctm;
                QPainterPath region;
                if (clipRegion(cp, at, idx, 0, &region)) {
                    st.clip = st.clipped ? st.clip.intersected(region) : region;
                    st.clipped = true;
                }
            }
        current = idx;
        auto children = [&](const QTransform &t) {
            for (int ch : n.children) {
                if (stop) break;
                walk(ch, t, st, depth + 1, nullptr);
            }
        };
        if (name == QLatin1String("g") || name == QLatin1String("a") || (name == QLatin1String("svg") && idx == 0)) {
            children(ctm);
        } else if (name == QLatin1String("switch")) {
            // Taken whole when drawing, as it picks which of its parts shows.
            if (leaves && !clipSink) leaves->push_back({idx, st.clipped, st.clip});
            else if (!n.children.isEmpty()) walk(n.children.first(), ctm, st, depth + 1, nullptr);
        } else if (name == QLatin1String("svg") || (name == QLatin1String("symbol") && use)) {
            // A nested drawing (or a symbol drawn by <use>) maps its own box into place.
            const QVector<double> box = numbers(n.attrs.value(QStringLiteral("viewBox")));
            QTransform t;
            if (!use) t.translate(attr(n, "x", vw), attr(n, "y", vh));
            const Node &sized = use && use->attrs.contains(QStringLiteral("width")) ? *use : n;
            const double nw = attr(sized, "width", vw), nh = attr(sized, "height", vh);
            if (box.size() == 4 && box[2] > 0 && box[3] > 0 && nw > 0 && nh > 0) {
                const double s = std::min(nw / box[2], nh / box[3]);
                t.translate((nw - box[2] * s) / 2, (nh - box[3] * s) / 2);
                t.scale(s, s);
                t.translate(-box[0], -box[1]);
            }
            children(t * ctm);
        } else if (name == QLatin1String("use")) {
            if (leaves && !clipSink) {
                leaves->push_back({idx, st.clipped, st.clip});
                return;
            }
            const QString href = n.attrs.value(QStringLiteral("href"));
            const int target = href.startsWith('#') ? byId.value(href.mid(1), -1) : -1;
            if (target < 0 || target == idx) return;
            QTransform t;
            t.translate(attr(n, "x", vw), attr(n, "y", vh));
            walk(target, t * ctm, st, depth + 1, &n);
        } else if (name == QLatin1String("path")) {
            add(pathData(n.attrs.value(QStringLiteral("d"))), ctm, st, true);
        } else if (name == QLatin1String("rect")) {
            const double x = attr(n, "x", vw), y = attr(n, "y", vh), rw = attr(n, "width", vw), rh = attr(n, "height", vh);
            if (rw <= 0 || rh <= 0) return;
            const bool hasRx = n.attrs.contains(QStringLiteral("rx")), hasRy = n.attrs.contains(QStringLiteral("ry"));
            double rx = attr(n, "rx", vw), ry = attr(n, "ry", vh);
            if (hasRx && !hasRy) ry = rx;
            if (hasRy && !hasRx) rx = ry;
            rx = std::clamp(rx, 0.0, rw / 2);
            ry = std::clamp(ry, 0.0, rh / 2);
            QPainterPath p;
            if (rx > 0 && ry > 0) p.addRoundedRect(QRectF(x, y, rw, rh), rx, ry);
            else p.addRect(QRectF(x, y, rw, rh));
            add(p, ctm, st, true);
        } else if (name == QLatin1String("circle") || name == QLatin1String("ellipse")) {
            const bool circle = name == QLatin1String("circle");
            const double rx = circle ? attr(n, "r", diag) : attr(n, "rx", vw), ry = circle ? rx : attr(n, "ry", vh);
            if (rx <= 0 || ry <= 0) return;
            QPainterPath p;
            p.addEllipse(QPointF(attr(n, "cx", vw), attr(n, "cy", vh)), rx, ry);
            add(p, ctm, st, true);
        } else if (name == QLatin1String("line")) {
            const QPointF a(attr(n, "x1", vw), attr(n, "y1", vh)), b(attr(n, "x2", vw), attr(n, "y2", vh));
            QPainterPath p;
            p.moveTo(a);
            p.lineTo(a == b ? b + QPointF(0.01, 0) : b);   // a dot, as in pathData
            add(p, ctm, st, false);
        } else if (name == QLatin1String("polyline") || name == QLatin1String("polygon")) {
            const QVector<double> v = numbers(n.attrs.value(QStringLiteral("points")));
            if (v.size() < 4) return;
            QPainterPath p;
            p.moveTo(v[0], v[1]);
            for (int i = 2; i + 1 < v.size(); i += 2) p.lineTo(v[i], v[i + 1]);
            if (name == QLatin1String("polygon")) p.closeSubpath();
            add(p, ctm, st, true);
        } else if (name == QLatin1String("text") || name == QLatin1String("image") || name == QLatin1String("foreignObject")) {
            if (clipSink) clipUnsupported = true;
            else if (leaves) leaves->push_back({idx, st.clipped, st.clip});
            else out.skipped = true;
        }
        // defs, symbol outside <use>, gradients, clip paths, masks, patterns,
        // markers, style, title and metadata draw nothing.
    };

    // The area a clip path leaves showing for the element `ref`, whose own
    // coordinates are `ctm`. False when it can't be worked out (a clip path
    // of text, or of an element with no box); the element then shows whole.
    QHash<QString, QPair<bool, QPainterPath>> regions;
    auto outlines = [&](int node, const QTransform &t) {
        std::vector<QPainterPath> found;
        std::vector<QPainterPath> *saved = std::exchange(clipSink, &found);
        walk(node, t, Style(), 1, nullptr);
        clipSink = saved;
        return found;
    };
    clipRegion = [&](int cp, const QTransform &ctm, int ref, int depth, QPainterPath *region) -> bool {
        const Node &c = nodes[cp];
        if (c.name != QLatin1String("clipPath") || depth > 4) return false;
        const bool boxed = c.attrs.value(QStringLiteral("clipPathUnits")) == QLatin1String("objectBoundingBox");
        const QString key = QStringLiteral("%1|%2|%3,%4,%5,%6,%7,%8").arg(cp).arg(boxed ? ref : -1).arg(ctm.m11(), 0, 'g', 17).arg(ctm.m12(), 0, 'g', 17)
                                .arg(ctm.m21(), 0, 'g', 17).arg(ctm.m22(), 0, 'g', 17).arg(ctm.dx(), 0, 'g', 17).arg(ctm.dy(), 0, 'g', 17);
        auto remember = [&](bool ok, const QPainterPath &area) {
            regions.insert(key, qMakePair(ok, area));
            *region = area;
            return ok;
        };
        if (const auto hit = regions.constFind(key); hit != regions.cend()) {
            *region = hit->second;
            return hit->first;
        }
        QTransform t = nodeTransforms[cp] * ctm;
        if (boxed) {
            // The box is the element's own, in the units its shapes are written in.
            bool invertible = false;
            const QTransform inverse = nodeTransforms[ref].inverted(&invertible);
            if (!invertible) return remember(false, {});
            QRectF box;
            for (const QPainterPath &p : outlines(ref, inverse)) box = box.united(p.boundingRect());
            if (box.width() <= 0 || box.height() <= 0) return remember(false, {});
            t = QTransform(box.width(), 0, 0, box.height(), box.x(), box.y()) * t;
        }
        clipUnsupported = false;
        QPainterPath area;
        bool first = true;
        for (int ch : c.children)
            for (const QPainterPath &p : outlines(ch, t)) {
                area = first ? p : area.united(p);
                first = false;
            }
        if (clipUnsupported) return remember(false, {});
        if (const int outer = clipPathOf(cp); outer >= 0) {
            QPainterPath other;
            if (clipRegion(outer, ctm, ref, depth + 1, &other)) area = area.intersected(other);
        }
        return remember(true, area);
    };

    Style st;
    st.color = currentColor;
    walk(0, QTransform(), st, 0, nullptr);
    return out;
}

Drawing read(const QByteArray &svg, const QColor &currentColor, const ReadLimits *limits)
{
    return readParts(svg, currentColor, nullptr, limits);
}

// `svg` without the elements numbered in `drop` (counted as readParts counts
// them), and without foreign content; empty if it can't be read.
static QByteArray without(const QByteArray &svg, const std::vector<char> &drop)
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    QXmlStreamReader r(svg);
    int next = 0, open = 0;
    auto foreign = [&] {
        const QString ns = r.namespaceUri().toString();
        return !ns.isEmpty() && ns != svgNs;
    };
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            if (foreign()) {
                r.skipCurrentElement();
                continue;
            }
            const int idx = next++;
            if (idx < int(drop.size()) && drop[idx]) {
                // Left out with all it holds, which still count.
                for (int depth = 1; depth > 0 && !r.atEnd();) {
                    r.readNext();
                    if (r.isStartElement()) {
                        if (foreign()) { r.skipCurrentElement(); continue; }
                        ++next;
                        ++depth;
                    } else if (r.isEndElement()) {
                        --depth;
                    }
                }
                continue;
            }
            w.writeStartElement(r.qualifiedName().toString());
            ++open;
            for (const QXmlStreamNamespaceDeclaration &d : r.namespaceDeclarations()) {
                if (d.prefix().isEmpty()) w.writeDefaultNamespace(d.namespaceUri().toString());
                else w.writeNamespace(d.namespaceUri().toString(), d.prefix().toString());
            }
            for (const QXmlStreamAttribute &a : r.attributes()) {
                const QString ns = a.namespaceUri().toString();
                if (ns.isEmpty() || ns == xlinkNs || ns == xmlNs) w.writeAttribute(a.qualifiedName().toString(), a.value().toString());
            }
        } else if (r.isEndElement()) {
            w.writeEndElement();
            --open;
        } else if (r.isCharacters() && open > 0) {
            if (r.isCDATA()) w.writeCDATA(r.text().toString());
            else w.writeCharacters(r.text().toString());
        }
    }
    return r.hasError() ? QByteArray() : out;
}

namespace {

// What a drawing is drawn on when it goes to a PDF: it hands every stroke and fill to the painter it stands in for, with the text as outlines. (Qt's renderer
// says text as text, which a PDF then holds twice with paintText's, with the letters of a joining font lost, hidden text, and no bound: outlines are what
// the renderer drew before, and what paintText's words are meant to go with.)
class OutlineTextDevice : public QPaintDevice
{
public:
    explicit OutlineTextDevice(QPainter *to) : m_to(to), m_engine(to) {}
    QPaintEngine *paintEngine() const override { return &const_cast<OutlineTextDevice *>(this)->m_engine; }

protected:
    int metric(PaintDeviceMetric m) const override
    {
        const QPaintDevice *d = m_to->device();
        switch (m) {
        case PdmWidth: return d->width();
        case PdmHeight: return d->height();
        case PdmWidthMM: return d->widthMM();
        case PdmHeightMM: return d->heightMM();
        case PdmNumColors: return d->colorCount();
        case PdmDepth: return d->depth();
        case PdmDpiX: return d->logicalDpiX();
        case PdmDpiY: return d->logicalDpiY();
        case PdmPhysicalDpiX: return d->physicalDpiX();
        case PdmPhysicalDpiY: return d->physicalDpiY();
        default: return QPaintDevice::metric(m);
        }
    }

private:
    class Engine : public QPaintEngine
    {
    public:
        explicit Engine(QPainter *to) : QPaintEngine(AllFeatures), m_to(to) {}
        bool begin(QPaintDevice *) override
        {
            m_base = m_to->worldTransform();
            m_opacity = m_to->opacity();
            m_hasClip = m_to->hasClipping();
            if (m_hasClip) m_clip = m_to->clipPath();
            m_to->save();
            return true;
        }
        bool end() override
        {
            m_to->restore();
            return true;
        }
        Type type() const override { return User; }
        void updateState(const QPaintEngineState &s) override
        {
            const DirtyFlags f = s.state();
            if (f & DirtyPen) m_to->setPen(s.pen());
            if (f & DirtyBrush) m_to->setBrush(s.brush());
            if (f & DirtyBrushOrigin) m_to->setBrushOrigin(s.brushOrigin());
            if (f & DirtyFont) m_to->setFont(s.font());
            if (f & DirtyBackground) m_to->setBackground(s.backgroundBrush());
            if (f & DirtyBackgroundMode) m_to->setBackgroundMode(s.backgroundMode());
            if (f & DirtyCompositionMode) m_to->setCompositionMode(s.compositionMode());
            if (f & DirtyOpacity) m_to->setOpacity(m_opacity * s.opacity());
            if (f & DirtyHints) {
                for (QPainter::RenderHint h : {QPainter::Antialiasing, QPainter::TextAntialiasing, QPainter::SmoothPixmapTransform, QPainter::LosslessImageRendering, QPainter::VerticalSubpixelPositioning})
                    m_to->setRenderHint(h, s.renderHints().testFlag(h));
            }
            if (f & (DirtyClipPath | DirtyClipRegion | DirtyClipEnabled)) {
                // (a clip comes in device coordinates, which are the painter's own before its transform)
                m_to->setWorldTransform(m_base);
                const Qt::ClipOperation op = s.clipOperation();
                if (op == Qt::ReplaceClip || op == Qt::NoClip || !s.isClipEnabled()) {
                    if (m_hasClip) m_to->setClipPath(m_clip, Qt::ReplaceClip);
                    else m_to->setClipping(false);
                }
                if (s.isClipEnabled() && op != Qt::NoClip) {
                    if (f & DirtyClipPath) m_to->setClipPath(s.clipPath(), Qt::IntersectClip);
                    else m_to->setClipRegion(s.clipRegion(), Qt::IntersectClip);
                }
                m_transform = true;
            }
            if (f & DirtyTransform) {
                m_world = s.transform();
                m_transform = true;
            }
            if (m_transform) {
                m_to->setWorldTransform(m_world * m_base);
                m_transform = false;
            }
        }
        void drawPath(const QPainterPath &path) override { m_to->drawPath(path); }
        void drawPolygon(const QPointF *points, int count, PolygonDrawMode mode) override
        {
            switch (mode) {
            case OddEvenMode: m_to->drawPolygon(points, count, Qt::OddEvenFill); break;
            case WindingMode: m_to->drawPolygon(points, count, Qt::WindingFill); break;
            case ConvexMode: m_to->drawConvexPolygon(points, count); break;
            case PolylineMode: m_to->drawPolyline(points, count); break;
            }
        }
        void drawPixmap(const QRectF &r, const QPixmap &pm, const QRectF &sr) override { m_to->drawPixmap(r, pm, sr); }
        void drawImage(const QRectF &r, const QImage &im, const QRectF &sr, Qt::ImageConversionFlags flags) override { m_to->drawImage(r, im, sr, flags); }
        void drawTiledPixmap(const QRectF &r, const QPixmap &pm, const QPointF &at) override { m_to->drawTiledPixmap(r, pm, at); }

    private:
        QPainter *m_to;
        QTransform m_base, m_world;
        QPainterPath m_clip;
        qreal m_opacity = 1;
        bool m_hasClip = false, m_transform = false;
    };

    QPainter *m_to;
    Engine m_engine;
};

} // namespace

static void paintOn(QSvgRenderer &renderer, const QByteArray &svg, QPainter *p, const QRectF &bounds, int most);

// The pixels a drawing over `bounds` is made in, on the painter's device (a drawing is counted over at most kMaxDrawnSide on its long side, as it is drawn to a picture).
static QSize deviceSizeOf(const QPainter *p, const QRectF &bounds)
{
    constexpr double kMaxDrawnSide = 4096;
    const QRectF device = p->combinedTransform().mapRect(bounds);
    double w = device.width(), h = device.height();
    if (!std::isfinite(w) || !std::isfinite(h) || w <= 0 || h <= 0) return QSize(int(kMaxDrawnSide), int(kMaxDrawnSide));
    const double most = std::max(w, h);
    if (most > kMaxDrawnSide) {
        w *= kMaxDrawnSide / most;
        h *= kMaxDrawnSide / most;
    }
    return QSize(std::max(1, int(std::ceil(w))), std::max(1, int(std::ceil(h))));
}

bool paint(QSvgRenderer &renderer, const QByteArray &svg, QPainter *p, const QRectF &bounds, int maxRuns)
{
    if (!drawsWithin(svg, deviceSizeOf(p, bounds))) return false;
    if (!p->paintEngine() || p->paintEngine()->type() != QPaintEngine::Pdf) {
        paintOn(renderer, svg, p, bounds, maxRuns);
        return true;
    }
    OutlineTextDevice device(p);
    QPainter outline(&device);
    paintOn(renderer, svg, &outline, bounds, maxRuns);
    return true;
}

static void paintOn(QSvgRenderer &renderer, const QByteArray &svg, QPainter *p, const QRectF &bounds, int most)
{
    std::vector<Leaf> leaves;
    if (svg.size() <= (8 << 20) && svg.contains("clip-path")) readParts(svg, Qt::black, &leaves, nullptr);
    // The parts drawn in a row under the same clip make a run.
    struct Run {
        bool clipped;
        QPainterPath clip;
        size_t first, end;
    };
    std::vector<Run> runs;
    bool any = false;
    // Each run is another parse of the drawing: the bigger it is, the fewer
    // runs are cut, and the parts after the last of them show unclipped.
    size_t maxRuns = size_t(std::clamp<qsizetype>((8 << 20) / std::max<qsizetype>(svg.size(), 1), 8, 100));
    if (most > 0) maxRuns = std::min(maxRuns, size_t(most));
    for (size_t i = 0; i < leaves.size(); ++i) {
        const Leaf &l = leaves[i];
        if (!runs.empty() && runs.back().clipped == l.clipped && (!l.clipped || runs.back().clip == l.clip)) {
            runs.back().end = i + 1;
            continue;
        }
        const bool last = runs.size() + 1 == maxRuns;
        runs.push_back({l.clipped && !last, l.clip, i, last ? leaves.size() : i + 1});
        any = any || runs.back().clipped;
        if (last) break;
    }
    const QRectF box = renderer.viewBoxF();
    if (!any || box.isEmpty()) {
        renderer.render(p, bounds);
        return;
    }
    // QSvgRenderer maps the drawing's box onto the bounds, stretching it.
    QTransform toBounds;
    toBounds.translate(bounds.x(), bounds.y());
    toBounds.scale(bounds.width() / box.width(), bounds.height() / box.height());
    toBounds.translate(-box.x(), -box.y());
    // Each run's parts alone, the rest of the drawing left out (a drawing
    // clipped as a whole needs no other).
    std::vector<QByteArray> drawings;
    for (size_t r = 0; runs.size() > 1 && r < runs.size(); ++r) {
        std::vector<char> drop(size_t(leaves.back().node) + 1, 0);
        for (size_t i = 0; i < leaves.size(); ++i)
            if (i < runs[r].first || i >= runs[r].end) drop[size_t(leaves[i].node)] = 1;
        drawings.push_back(without(svg, drop));
        if (drawings.back().isEmpty()) {
            renderer.render(p, bounds);
            return;
        }
    }
    for (size_t i = 0; i < runs.size(); ++i) {
        QSvgRenderer part;
        if (runs.size() > 1 && !part.load(drawings[i])) continue;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (runs[i].clipped) p->setClipPath(toBounds.map(runs[i].clip), Qt::IntersectClip);
        (runs.size() > 1 ? part : renderer).render(p, bounds);
        p->restore();
    }
}

namespace {

// What a text element takes from the elements around it.
struct TextLook {
    QTransform transform;
    QString family;
    double size = 16;
    bool bold = false, italic = false, hidden = false;
    double anchor = 0;
};

// A font-family list's first name, without quotes.
QString firstFamily(const QString &list)
{
    QString name = list.section(',', 0, 0).trimmed();
    name.remove('"').remove('\'');
    return name.trimmed();
}

// Whether a style sheet's rule is for an element of this name with these attributes.
bool ruleFits(const Rule &rule, const QString &name, const QHash<QString, QString> &attrs, const QStringList &classes)
{
    if (!rule.element.isEmpty() && rule.element != name) return false;
    if (!rule.id.isEmpty() && rule.id != attrs.value(QStringLiteral("id"))) return false;
    for (const QString &c : rule.classes)
        if (!classes.contains(c)) return false;
    return true;
}

// Whether a style sheet has a rule this reader can't tell the elements of that sets what shows of a text (its display, its visibility, its size): a
// selector of a kind it doesn't read (an attribute, a pseudo-class), or a rule in a media query.
bool unreadableRules(QString css)
{
    static const QRegularExpression comments(QStringLiteral("/\\*.*?\\*/"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression block(QStringLiteral("([^{}]+)\\{([^}]*)\\}"));
    static const QRegularExpression simple(QStringLiteral("^([a-zA-Z][\\w-]*|\\*)?((?:[.#][\\w-]+)*)$"));
    static const QRegularExpression showing(QStringLiteral("display|visibility|font-size|font:"));
    css.remove(comments);
    if (css.contains('@') && css.contains(showing)) return true;
    for (auto it = block.globalMatch(css); it.hasNext();) {
        const auto b = it.next();
        if (!b.captured(2).contains(showing)) continue;
        for (QString sel : b.captured(1).split(',')) {
            sel = sel.trimmed().split(QRegularExpression(QStringLiteral("[\\s>+~]+"))).last();
            if (sel.isEmpty() || !simple.match(sel).hasMatch()) return true;
        }
    }
    return false;
}

// The look an element's attributes, the style sheet's rules for it, and its style say, over the one it is in.
TextLook lookOf(const QString &name, const QHash<QString, QString> &attrs, TextLook look, const QVector<Rule> &rules)
{
    const bool parentHidden = look.hidden;
    Decls d;
    for (const QString &p : {QStringLiteral("font-family"), QStringLiteral("font-size"), QStringLiteral("font-weight"), QStringLiteral("font-style"),
                             QStringLiteral("text-anchor"), QStringLiteral("display"), QStringLiteral("visibility")})
        if (attrs.contains(p)) d << qMakePair(p, attrs.value(p));
    if (!rules.isEmpty()) {
        const QStringList classes = attrs.value(QStringLiteral("class")).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (const Rule &rule : rules)
            if (ruleFits(rule, name, attrs, classes)) d += rule.decls;
    }
    d += declarations(attrs.value(QStringLiteral("style")));
    for (const auto &[k, v] : d) {
        if (k == QLatin1String("font-family")) look.family = firstFamily(v);
        else if (k == QLatin1String("font-size")) {
            // (A size of nothing shows nothing.)
            if (const double size = length(v, look.size, -1); size == 0) look.hidden = true;
            else if (size > 0) look.size = size;
        } else if (k == QLatin1String("font-weight")) look.bold = v == QLatin1String("bold") || v == QLatin1String("bolder") || v.toInt() >= 600;
        else if (k == QLatin1String("font-style")) look.italic = v == QLatin1String("italic") || v == QLatin1String("oblique");
        else if (k == QLatin1String("text-anchor")) look.anchor = v == QLatin1String("middle") ? 0.5 : v == QLatin1String("end") ? 1 : 0;
        else if (k == QLatin1String("display")) look.hidden = look.hidden || v == QLatin1String("none");
        else if (k == QLatin1String("visibility")) look.hidden = look.hidden || v == QLatin1String("hidden") || v == QLatin1String("collapse");
    }
    // A text of the class "jo-words" is the words of a drawing that its letters are outlines of (the renderer is told not to draw it): it is said
    // though it isn't shown.
    if (attrs.value(QStringLiteral("class")).split(QLatin1Char(' ')).contains(QLatin1String("jo-words"))) look.hidden = parentHidden;
    if (attrs.contains(QStringLiteral("transform"))) look.transform = transformOf(attrs.value(QStringLiteral("transform"))) * look.transform;
    return look;
}

// The first number of a list ("10 20 30"): where a text, or a part of it, starts.
double firstNumber(const QString &list, double fallback = 0)
{
    const QVector<double> v = numbers(list);
    return v.isEmpty() ? fallback : v.first();
}

} // namespace

void paintText(const QByteArray &svg, QPainter *p, const QRectF &bounds, const QRectF &only)
{
    // The most texts, and letters in them, a drawing says: a file can hold none to make more of.
    constexpr int kMostTexts = 5000;
    constexpr qsizetype kMostLetters = 200000;
    if (svg.size() > (8 << 20) || !svg.contains("<text") || bounds.width() <= 0 || bounds.height() <= 0) return;
    // Elements whose contents are not drawn where they stand, or not as the text in them says (a switch shows one of its parts; a nested drawing
    // has a box of its own).
    static const QStringList notDrawn = {QStringLiteral("defs"), QStringLiteral("clipPath"), QStringLiteral("mask"), QStringLiteral("pattern"), QStringLiteral("marker"),
                                         QStringLiteral("symbol"), QStringLiteral("style"), QStringLiteral("title"), QStringLiteral("desc"), QStringLiteral("metadata"),
                                         QStringLiteral("foreignObject"), QStringLiteral("script"), QStringLiteral("filter"), QStringLiteral("switch"), QStringLiteral("svg")};
    // The style sheet's rules, and the ids that <use> elements name (what they name is drawn again, somewhere else, perhaps hidden here).
    QString css;
    QSet<QString> used;
    {
        QXmlStreamReader pre(svg);
        bool inStyle = false;
        while (!pre.atEnd()) {
            pre.readNext();
            if (pre.isStartElement()) {
                inStyle = pre.name() == QLatin1String("style");
                if (pre.name() == QLatin1String("use")) {
                    QString href = pre.attributes().value(QStringLiteral("href")).toString();
                    if (href.isEmpty()) href = pre.attributes().value(xlinkNs, QStringLiteral("href")).toString();
                    if (href.startsWith('#') && used.size() < 10000) used.insert(href.mid(1));
                }
            } else if (pre.isEndElement()) {
                inStyle = false;
            } else if (inStyle && (pre.isCharacters() || pre.isCDATA()) && css.size() < (1 << 20)) {
                css += pre.text();
            }
        }
    }
    // A style sheet that sets what shows in a way this can't read leaves it unsaid which text shows: none is said.
    if (unreadableRules(css)) return;
    const QVector<Rule> rules = styleSheet(css);
    struct Run {
        QString text;
        TextLook look;
        QPointF at;
    };
    QVector<Run> runs;
    qsizetype letters = 0;
    QTransform toBounds;
    QVector<TextLook> stack;   // the look of each element open
    bool root = true, inText = false;
    Run current;
    QXmlStreamReader r(svg);
    auto flush = [&] {
        const QString text = current.text.simplified();
        if (!text.isEmpty() && !current.look.hidden && runs.size() < kMostTexts && letters < kMostLetters) {
            current.text = text.left(kMaxDrawnWordChars);
            letters += current.text.size();
            runs << current;
        }
        current.text.clear();
    };
    while (!r.atEnd() && runs.size() < kMostTexts && letters < kMostLetters) {
        r.readNext();
        if (r.isStartElement()) {
            const QString ns = r.namespaceUri().toString(), name = r.name().toString();
            if ((!ns.isEmpty() && ns != svgNs) || (!root && notDrawn.contains(name))) {
                r.skipCurrentElement();
                continue;
            }
            QHash<QString, QString> attrs;
            for (const QXmlStreamAttribute &a : r.attributes()) {
                const QString ans = a.namespaceUri().toString();
                if (ans.isEmpty() || ans == xlinkNs) attrs.insert(a.name().toString(), a.value().toString());
                else if (ans == xmlNs) attrs.insert(QStringLiteral("xml:") + a.name().toString(), a.value().toString());
            }
            if (!root && !used.isEmpty() && used.contains(attrs.value(QStringLiteral("id")))) {
                r.skipCurrentElement();
                continue;
            }
            // Text along a path isn't where its text element says.
            if (inText && name == QLatin1String("textPath")) {
                current.text.clear();
                current.look.hidden = true;
            }
            if (root) {
                // The drawing's box goes onto the bounds, as the renderer stretches it.
                if (name != QLatin1String("svg")) return;
                const QVector<double> vb = numbers(attrs.value(QStringLiteral("viewBox")));
                QRectF box;
                if (vb.size() == 4 && vb[2] > 0 && vb[3] > 0) {
                    box = QRectF(vb[0], vb[1], vb[2], vb[3]);
                } else {
                    const QString wAttr = attrs.value(QStringLiteral("width")), hAttr = attrs.value(QStringLiteral("height"));
                    double w = wAttr.endsWith('%') ? 0 : length(wAttr, 0), h = hAttr.endsWith('%') ? 0 : length(hAttr, 0);
                    box = QRectF(0, 0, w > 0 ? w : 300, h > 0 ? h : 150);
                }
                toBounds.translate(bounds.x(), bounds.y());
                toBounds.scale(bounds.width() / box.width(), bounds.height() / box.height());
                toBounds.translate(-box.x(), -box.y());
                root = false;
                TextLook base;
                base.family = QStringLiteral("sans-serif");
                stack << lookOf(name, attrs, base, rules);
                // (The root's own transform is not drawn: a drawing's box is what is stretched.)
                stack.last().transform = QTransform();
                continue;
            }
            const TextLook parent = stack.isEmpty() ? TextLook() : stack.last();
            TextLook look = lookOf(name, attrs, parent, rules);
            if (name == QLatin1String("text") && !inText) {
                inText = true;
                current = Run{QString(), look, QPointF(firstNumber(attrs.value(QStringLiteral("x"))), firstNumber(attrs.value(QStringLiteral("y"))))};
            } else if (inText && name == QLatin1String("tspan") && (attrs.contains(QStringLiteral("x")) || attrs.contains(QStringLiteral("y")))) {
                // A part that starts somewhere of its own is a text of its own.
                flush();
                current.look = look;
                current.at = QPointF(firstNumber(attrs.value(QStringLiteral("x")), current.at.x()), firstNumber(attrs.value(QStringLiteral("y")), current.at.y()));
            }
            stack << look;
        } else if (r.isEndElement()) {
            if (!stack.isEmpty()) stack.removeLast();
            if (inText && r.name() == QLatin1String("text")) {
                flush();
                inText = false;
            }
        } else if (inText && (r.isCharacters() || r.isCDATA())) {
            // (Not what a part of the text that is hidden says, a tspan.)
            if (current.text.size() < kMaxDrawnWordChars * 4 && !(!stack.isEmpty() && stack.last().hidden)) current.text += r.text();
        }
    }
    if (inText) flush();
    for (const Run &run : std::as_const(runs)) {
        const QTransform whole = run.look.transform * toBounds;
        bool ok = false;
        const QTransform back = whole.inverted(&ok);
        if (!ok) continue;
        p->save();
        p->setTransform(whole, true);
        drawUnseenText(p, run.look.family, run.look.size, run.look.bold, run.look.italic, run.at, run.text, run.look.anchor, only.isNull() ? QRectF() : back.mapRect(only));
        p->restore();
    }
}

ItemPtr shapes(const Drawing &d, const QRectF &frame, bool merge, const QColor &current, const ColorRef &currentRef)
{
    if (!d.isValid() || d.elements.isEmpty() || frame.isEmpty()) return {};
    const double sx = frame.width() / d.viewBox.width(), sy = frame.height() / d.viewBox.height(), k = std::sqrt(sx * sy);
    if (!std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(k) || sx > 1e6 || sy > 1e6) return {};
    QTransform toFrame;
    toFrame.scale(sx, sy);
    toFrame.translate(-d.viewBox.x(), -d.viewBox.y());
    auto ref = [&](const QColor &c) {
        if (current.isValid() && !currentRef.isNone() && c.rgb() == current.rgb()) return currentRef;
        return ColorRef::rgb(QColor(c.rgb()));
    };
    QVector<std::shared_ptr<ShapeItem>> made;
    for (const Element &e : d.elements) {
        Fill fill = Fill::none();
        if (e.fill.isValid()) {
            fill = Fill::solid(ref(e.fill));
            fill.transparency = 1 - e.fill.alphaF();
        }
        Stroke stroke = Stroke::none();
        if (e.stroke.isValid()) {
            stroke = Stroke::line(ref(e.stroke), e.strokeWidth * k);
            stroke.transparency = 1 - e.stroke.alphaF();
            stroke.cap = e.cap;
            stroke.join = e.join;
            // The nearest of the dash styles a shape's line can have.
            if (e.dashes.size() >= 4) stroke.dash = Stroke::DashDot;
            else if (!e.dashes.isEmpty()) {
                const double r = e.dashes[0] / std::max(1e-6, e.strokeWidth);
                stroke.dash = r < 0.2 ? Stroke::RoundDot : r <= 1.5 ? Stroke::SquareDot : r <= 4.5 ? Stroke::DashLine : Stroke::LongDash;
            }
        }
        const QPainterPath path = toFrame.map(e.path);   // relative to the frame's corner
        if (merge && !made.isEmpty() && made.last()->fill == fill && made.last()->stroke == stroke) {
            made.last()->customPath.addPath(path);
            continue;
        }
        auto s = std::make_shared<ShapeItem>();
        s->shape = QStringLiteral("art");
        s->fill = fill;
        s->stroke = stroke;
        s->customPath = path;
        made << s;
    }
    if (made.size() == 1) {
        // One shape keeps the drawing's whole frame, margins and all.
        made[0]->rect = frame;
        return made[0];
    }
    auto group = std::make_shared<GroupItem>();
    for (const auto &s : std::as_const(made)) {
        // Each part gets a frame around its own outline (at least a point wide).
        QRectF b = s->customPath.boundingRect();
        if (b.width() < 1) b.adjust(-(1 - b.width()) / 2, 0, (1 - b.width()) / 2, 0);
        if (b.height() < 1) b.adjust(0, -(1 - b.height()) / 2, 0, (1 - b.height()) / 2);
        s->customPath.translate(-b.topLeft());
        s->rect = b.translated(frame.topLeft());
        group->children.push_back(s);
    }
    group->syncRect();
    return group;
}

ItemPtr pictureShapes(const QByteArray &bytes, const PictureItem &pic, bool *partial)
{
    Drawing d = read(bytes);
    if (partial) *partial = d.skipped;
    if (!d.isValid()) return {};
    // Flips mirror the drawing inside its own box.
    if (pic.flipH || pic.flipV) {
        const QRectF &vb = d.viewBox;
        const QTransform m(pic.flipH ? -1 : 1, 0, 0, pic.flipV ? -1 : 1, pic.flipH ? vb.left() + vb.right() : 0, pic.flipV ? vb.top() + vb.bottom() : 0);
        for (Element &e : d.elements) e.path = m.map(e.path);
    }
    ItemPtr it = shapes(d, pic.imgRect.translated(pic.rect.topLeft()), false);
    if (!it) return {};
    std::function<void(Item *)> fade = [&](Item *x) {
        if (auto *g = dynamic_cast<GroupItem *>(x)) {
            for (auto &c : g->children) fade(c.get());
        } else if (auto *s = dynamic_cast<ShapeItem *>(x)) {
            s->fill.transparency = 1 - (1 - s->fill.transparency) * (1 - pic.transparency);
            s->stroke.transparency = 1 - (1 - s->stroke.transparency) * (1 - pic.transparency);
        }
    };
    if (pic.transparency > 0) fade(it.get());
    if (pic.rotation != 0) it->rotateAround(pic.rotation, pic.rect.center());
    it->name = pic.name;
    it->altText = pic.altText;
    return it;
}


namespace {

// The root element's preserveAspectRatio, as align (0 to 2 across and down; -1 for none) and whether the drawing is cut ("slice") rather than whole ("meet").
struct Aspect {
    int x = 1, y = 1;
    bool slice = false;
    bool none = false;
};

Aspect aspectOf(const QByteArray &svg)
{
    Aspect a;
    QXmlStreamReader r(svg.left(8192));
    while (!r.atEnd()) {
        if (r.readNext() != QXmlStreamReader::StartElement) continue;
        const QStringList words = r.attributes().value(QLatin1String("preserveAspectRatio")).toString().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        for (const QString &w : words) {
            if (w == QLatin1String("defer")) continue;
            if (w == QLatin1String("none")) a.none = true;
            else if (w == QLatin1String("slice")) a.slice = true;
            else if (w.size() == 8 && w[0] == QLatin1Char('x') && w[4] == QLatin1Char('Y')) {
                const QString h = w.mid(1, 3), v = w.mid(5, 3);
                a.x = h == QLatin1String("Min") ? 0 : h == QLatin1String("Max") ? 2 : 1;
                a.y = v == QLatin1String("Min") ? 0 : v == QLatin1String("Max") ? 2 : 1;
            }
        }
        break;
    }
    return a;
}

} // namespace

QRectF fittedBox(const QByteArray &svg, const QRectF &box, const QRectF &bounds, bool *cut)
{
    if (cut) *cut = false;
    if (box.width() <= 0 || box.height() <= 0 || bounds.isEmpty()) return bounds;
    const Aspect a = aspectOf(svg);
    if (a.none) return bounds;
    const double sx = bounds.width() / box.width(), sy = bounds.height() / box.height(), k = a.slice ? std::max(sx, sy) : std::min(sx, sy);
    const QSizeF size(box.width() * k, box.height() * k);
    if (cut) *cut = a.slice && (size.width() > bounds.width() + 1e-9 || size.height() > bounds.height() + 1e-9);
    return QRectF(QPointF(bounds.x() + (bounds.width() - size.width()) * a.x / 2, bounds.y() + (bounds.height() - size.height()) * a.y / 2), size);
}

// ---------- what drawing takes ----------
namespace {

// An element of the drawing as the count reads it.
struct WorkNode {
    QString name;
    QHash<QString, QString> attrs;
    QVector<int> children;
    qint64 letters = 0;             // the characters of a text element
    int stops = 0;
};

// What drawing an SVG takes, counted without drawing it. QSvgRenderer cannot be stopped once it has begun, and it spends its time where the work is large and cannot be seen from
// its calls: a filter or a mask is made over a picture of the size of the part it is for (its own box and a tenth of it round, however little of that is in view: 80 to 170
// nanoseconds a pixel for a filter, 21 for a mask), and a shape costs for the pixels it covers in view. So each part is counted from its box in the raster (read from its
// geometry, its transforms, and the <use> that place it, with the style sheet's and the style attribute's say over what a filter or a mask is), not from its calls.
class WorkCount {
public:
    WorkCount(const QByteArray &svg, const QSize &size, qint64 stopAt) : m_size(size), m_stopAt(stopAt), m_raster(QPointF(), QSizeF(size)) { read(svg); }

    qint64 run()
    {
        if (m_nodes.empty() || m_nodes[0].name != QLatin1String("svg")) return 0;
        if (m_tooManyStops) return m_stopAt + 1;
        QRectF vb = viewBoxOf(m_nodes[0]);
        if (!(vb.width() > 0 && vb.height() > 0)) return 0;
        // (QSvgRenderer stretches the drawing's box over the bounds.)
        QTransform ctm;
        ctm.scale(m_size.width() / vb.width(), m_size.height() / vb.height());
        ctm.translate(-vb.x(), -vb.y());
        m_viewport = vb.size();
        walk(0, ctm, 0);
        if (m_steps > kSteps) m_work = double(m_stopAt) + 1;
        return m_work >= 9e18 ? qint64(9000000000000000000LL) : qint64(m_work);
    }

private:
    static constexpr qint64 kSteps = 2000000;
    // A filter or a mask over more pixels than this is not made at all (the renderer leaves it out and says so; it still makes one of 750 million, and takes 15 nanoseconds a pixel
    // for it: measured with parts of every size from 400 million up, 820 million was the smallest left out).
    static constexpr double kRegionLeftOut = 8.2e8;
    static constexpr int kProperties = 11;

    bool over() const { return m_work > double(m_stopAt) || m_steps > kSteps; }

    void read(const QByteArray &svg)
    {
        QVector<int> stack;
        QVector<Rule> rules;
        QString css;
        QXmlStreamReader r(svg);
        while (!r.atEnd()) {
            r.readNext();
            if (r.isStartElement()) {
                const QString ns = r.namespaceUri().toString();
                if (!ns.isEmpty() && ns != svgNs) {
                    r.skipCurrentElement();
                    continue;
                }
                if (m_nodes.size() >= 600000) break;
                WorkNode n;
                n.name = r.name().toString();
                for (const QXmlStreamAttribute &a : r.attributes()) {
                    const QString ans = a.namespaceUri().toString();
                    if (ans.isEmpty() || ans == xlinkNs) n.attrs.insert(a.name().toString(), a.value().toString());
                }
                m_nodes.push_back(n);
                const int idx = int(m_nodes.size()) - 1;
                if (!stack.isEmpty()) {
                    m_nodes[stack.last()].children << idx;
                    if (n.name == QLatin1String("stop") && ++m_nodes[stack.last()].stops > kMaxStops) m_tooManyStops = true;
                }
                stack << idx;
            } else if (r.isEndElement()) {
                if (!stack.isEmpty()) stack.removeLast();
            } else if (r.isCharacters() && !stack.isEmpty()) {
                if (m_nodes[stack.last()].name == QLatin1String("style")) css += r.text();
                else
                    for (int i = stack.size() - 1; i >= 0; --i)
                        if (m_nodes[stack[i]].name == QLatin1String("text")) {
                            m_nodes[stack[i]].letters += r.text().size();
                            break;
                        }
            }
        }
        if (m_nodes.empty()) return;
        m_rules = styleSheet(css);
        for (int i = 0; i < int(m_nodes.size()); ++i)
            if (const QString id = m_nodes[i].attrs.value(QStringLiteral("id")); !id.isEmpty() && !m_byId.contains(id)) m_byId.insert(id, i);
        m_props.resize(int(m_nodes.size()));
        m_propsDone.assign(m_nodes.size(), 0);
        m_boxes.resize(int(m_nodes.size()));
        m_boxState.assign(m_nodes.size(), 0);
        m_decoded.assign(m_nodes.size(), -1);
    }

    // A property of a node as it is set: by a rule of the style sheet (the stronger later), the style attribute, or the attribute.
    QString property(int idx, const QString &name)
    {
        if (!m_propsDone[idx]) {
            m_propsDone[idx] = 1;
            const WorkNode &n = m_nodes[idx];
            QHash<QString, QString> &p = m_props[idx];
            for (const char *k : {"filter", "mask", "opacity", "display", "fill", "stroke", "stroke-width", "fill-opacity", "stroke-opacity", "font-size", "visibility"})
                if (n.attrs.contains(QLatin1String(k))) p.insert(QLatin1String(k), n.attrs.value(QLatin1String(k)));
            if (!m_rules.isEmpty()) {
                const QStringList classes = n.attrs.value(QStringLiteral("class")).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
                for (const Rule &rule : std::as_const(m_rules)) {
                    if (!rule.element.isEmpty() && rule.element != n.name) continue;
                    if (!rule.id.isEmpty() && rule.id != n.attrs.value(QStringLiteral("id"))) continue;
                    bool all = true;
                    for (const QString &c : rule.classes) all = all && classes.contains(c);
                    if (all)
                        for (const auto &[k, v] : rule.decls) p.insert(k, v);
                }
            }
            if (n.attrs.contains(QStringLiteral("style")))
                for (const auto &[k, v] : declarations(n.attrs.value(QStringLiteral("style")))) p.insert(k, v);
        }
        return m_props[idx].value(name);
    }

    // The node a "url(#id)" or "#id" points to, or -1.
    int target(const QString &ref) const
    {
        const qsizetype at = ref.indexOf('#');
        if (at < 0) return -1;
        QString id = ref.mid(at + 1);
        const qsizetype end = id.indexOf(')');
        if (end >= 0) id = id.left(end);
        return m_byId.value(id.trimmed().remove('\'').remove('"'), -1);
    }

    double len(const WorkNode &n, const char *name, bool horizontal, double def = 0) const
    {
        const QString v = n.attrs.value(QLatin1String(name));
        if (v.isEmpty()) return def;
        const double r = length(v, horizontal ? m_viewport.width() : m_viewport.height(), def);
        return std::isfinite(r) ? std::clamp(r, -1e9, 1e9) : def;
    }

    QRectF viewBoxOf(const WorkNode &n) const
    {
        const QVector<double> v = numbers(n.attrs.value(QStringLiteral("viewBox")));
        if (v.size() == 4 && v[2] > 0 && v[3] > 0) return QRectF(v[0], v[1], v[2], v[3]);
        const double w = n.attrs.value(QStringLiteral("width")).endsWith('%') ? 0 : length(n.attrs.value(QStringLiteral("width")), 0, 0);
        const double h = n.attrs.value(QStringLiteral("height")).endsWith('%') ? 0 : length(n.attrs.value(QStringLiteral("height")), 0, 0);
        return QRectF(0, 0, w > 0 ? w : 300, h > 0 ? h : 150);
    }

    double strokeHalf(int idx)
    {
        const QString stroke = property(idx, QStringLiteral("stroke"));
        if (stroke.isEmpty() || stroke == QLatin1String("none")) return 0;
        const QString w = property(idx, QStringLiteral("stroke-width"));
        const double width = w.isEmpty() ? 1 : length(w, m_viewport.width(), 1);
        return std::isfinite(width) ? std::clamp(width, 0.0, 1e9) / 2 : 0;
    }

    // The box of a shape in its own coordinates (null for what has none), the line round it included.
    QRectF shapeBox(int idx)
    {
        const WorkNode &n = m_nodes[idx];
        const QString &name = n.name;
        QRectF box;
        if (name == QLatin1String("rect") || name == QLatin1String("image") || name == QLatin1String("foreignObject")) {
            box = QRectF(len(n, "x", true), len(n, "y", false), len(n, "width", true), len(n, "height", false));
        } else if (name == QLatin1String("circle")) {
            const double r = len(n, "r", true);
            box = QRectF(len(n, "cx", true) - r, len(n, "cy", false) - r, 2 * r, 2 * r);
        } else if (name == QLatin1String("ellipse")) {
            const double rx = len(n, "rx", true), ry = len(n, "ry", false);
            box = QRectF(len(n, "cx", true) - rx, len(n, "cy", false) - ry, 2 * rx, 2 * ry);
        } else if (name == QLatin1String("line")) {
            box = QRectF(QPointF(len(n, "x1", true), len(n, "y1", false)), QPointF(len(n, "x2", true), len(n, "y2", false))).normalized();
        } else if (name == QLatin1String("polyline") || name == QLatin1String("polygon")) {
            const QVector<double> v = numbers(n.attrs.value(QStringLiteral("points")));
            // (by the extremes: a united box leaves out a null one, and a box of points is null until it has two apart)
            double l = 1e300, t = 1e300, r = -1e300, b = -1e300;
            for (int i = 0; i + 1 < v.size(); i += 2) {
                const double x = std::clamp(v[i], -1e9, 1e9), y = std::clamp(v[i + 1], -1e9, 1e9);
                l = std::min(l, x), r = std::max(r, x), t = std::min(t, y), b = std::max(b, y);
            }
            if (l <= r && t <= b) box = QRectF(QPointF(l, t), QPointF(r, b));
        } else if (name == QLatin1String("path")) {
            const QString d = n.attrs.value(QStringLiteral("d"));
            if (!d.isEmpty()) box = pathData(d).controlPointRect();
        } else if (name == QLatin1String("text")) {
            const double size = std::clamp(length(property(idx, QStringLiteral("font-size")), 16, 16), 0.0, 1e6);
            box = QRectF(len(n, "x", true), len(n, "y", false) - size, double(n.letters) * size * 0.6, size * 1.3);
        } else return QRectF();
        if (!std::isfinite(box.x()) || !std::isfinite(box.y()) || !std::isfinite(box.width()) || !std::isfinite(box.height())) return QRectF();
        if (const double half = strokeHalf(idx); half > 0 && name != QLatin1String("text")) box.adjust(-half, -half, half, half);
        return box;
    }

    // The box of a node in its parent's coordinates: its own transform applied to its shape, or to its children's boxes.
    QRectF box(int idx, int depth = 0)
    {
        if (m_boxState[idx] == 2) return m_boxes[idx];
        if (m_boxState[idx] == 1 || depth > 64) return QRectF();
        m_boxState[idx] = 1;
        const WorkNode &n = m_nodes[idx];
        QRectF own = shapeBox(idx);
        if (own.isNull()) {
            if (n.name == QLatin1String("use")) {
                if (const int t = target(n.attrs.value(QStringLiteral("href"))); t >= 0 && t != idx) {
                    const QRectF inner = box(t, depth + 1);
                    if (!inner.isNull()) own = inner.translated(len(n, "x", true), len(n, "y", false));
                }
            } else if (n.name != QLatin1String("defs") && n.name != QLatin1String("clipPath") && n.name != QLatin1String("mask") && n.name != QLatin1String("pattern") &&
                       n.name != QLatin1String("symbol") && n.name != QLatin1String("marker") && n.name != QLatin1String("filter") && !n.name.endsWith(QLatin1String("Gradient"))) {
                for (int c : n.children) {
                    const QRectF b = box(c, depth + 1);
                    if (!b.isNull()) own = own.isNull() ? b : own.united(b);
                }
            }
        }
        if (!own.isNull())
            if (const QString t = n.attrs.value(QStringLiteral("transform")); !t.isEmpty()) own = transformOf(t).mapRect(own);
        m_boxes[idx] = own;
        m_boxState[idx] = 2;
        return own;
    }

    static double areaOf(const QRectF &r) { return r.width() > 0 && r.height() > 0 ? r.width() * r.height() : 0; }

    // Pixels of the region a filter or a mask is made over for a part: the part's box (in the raster, `ctm` the part's parent's) with the filter's or the mask's own margins.
    double regionPx(int what, const QRectF &part, const QTransform &ctm)
    {
        const WorkNode &w = m_nodes[what];
        const bool mask = w.name == QLatin1String("mask");
        const QString units = w.attrs.value(mask ? QStringLiteral("maskUnits") : QStringLiteral("filterUnits"));
        QRectF region;
        if (units == QLatin1String("userSpaceOnUse")) {
            region = QRectF(len(w, "x", true, -0.1 * m_viewport.width()), len(w, "y", false, -0.1 * m_viewport.height()), len(w, "width", true, 1.2 * m_viewport.width()),
                            len(w, "height", false, 1.2 * m_viewport.height()));
        } else {
            auto fraction = [&](const char *k, double def) {
                const QString v = w.attrs.value(QLatin1String(k));
                if (v.isEmpty()) return def;
                const double x = v.endsWith('%') ? v.chopped(1).toDouble() / 100 : v.toDouble();
                return std::isfinite(x) ? std::clamp(x, -1e6, 1e6) : def;
            };
            region = QRectF(part.x() + fraction("x", -0.1) * part.width(), part.y() + fraction("y", -0.1) * part.height(), fraction("width", 1.2) * part.width(), fraction("height", 1.2) * part.height());
        }
        const double px = areaOf(ctm.mapRect(region));
        return std::isfinite(px) && px <= kRegionLeftOut ? px : 0;
    }

    void charge(double units) { if (std::isfinite(units)) m_work += units; else m_work = 1e19; }

    // What the images in the drawing's own data hold: pixels, from the header, once for each.
    double imagePixels(int idx)
    {
        if (m_decoded[idx] >= 0) return 0;   // (made once: the renderer keeps what it decoded)
        const QString href = m_nodes[idx].attrs.value(QStringLiteral("href"));
        qint64 px = 0;
        const qsizetype comma = href.startsWith(QLatin1String("data:")) ? href.indexOf(',') : -1;
        if (comma > 0 && href.left(comma).contains(QLatin1String("base64"))) {
            QByteArray raw = QByteArray::fromBase64(href.mid(comma + 1).toLatin1());
            QBuffer buffer(&raw);
            QImageReader reader(&buffer);
            const QSize s = reader.size();
            if (s.isValid()) px = qint64(s.width()) * s.height();
        }
        m_decoded[idx] = px;
        return double(px);
    }

    const QPainterPath &pathOf(int idx)
    {
        auto it = m_paths.find(idx);
        if (it == m_paths.end()) it = m_paths.insert(idx, pathData(m_nodes[idx].attrs.value(QStringLiteral("d"))));
        return it.value();
    }

    // What a stroke takes. Measured: each stroked shape about 25 microseconds, and each part of it that is not along a pixel row or column (a line across a drawing took 2 milliseconds) by the pixels
    // of its box: 2 nanoseconds a pixel, 3 if it shows through (a circle's stroke 0.8 and 2). `area` is the pixels of the shape's own box.
    void chargeStroke(int idx, const QTransform &ctm, bool seeThrough, double area)
    {
        const double rate = seeThrough ? 3 : 2;
        const WorkNode &n = m_nodes[idx];
        charge(25000);
        auto part = [&](QPointF a, QPointF b, const QPointF *more = nullptr, int extra = 0) {
            QRectF r = QRectF(ctm.map(a), ctm.map(b)).normalized();
            for (int k = 0; k < extra; ++k) r = r.united(QRectF(ctm.map(more[k]), QSizeF(0, 0)));
            const QRectF cut = r.intersected(m_raster);
            charge((cut.isValid() ? areaOf(cut) : 0) * rate + 300);
        };
        if (n.name == QLatin1String("path")) {
            const QPainterPath &path = pathOf(idx);
            QPointF at;
            for (int i = 0; i < path.elementCount() && !over(); ++i) {
                const QPainterPath::Element e = path.elementAt(i);
                const QPointF pt(e.x, e.y);
                if (e.type == QPainterPath::MoveToElement) at = pt;
                else if (e.type == QPainterPath::LineToElement) {
                    part(at, pt);
                    at = pt;
                } else if (e.type == QPainterPath::CurveToElement && i + 2 < path.elementCount()) {
                    const QPointF more[2] = {QPointF(path.elementAt(i + 1).x, path.elementAt(i + 1).y), QPointF(path.elementAt(i + 2).x, path.elementAt(i + 2).y)};
                    part(at, pt, more, 2);
                    at = more[1];
                    i += 2;
                }
            }
        } else if (n.name == QLatin1String("polyline") || n.name == QLatin1String("polygon")) {
            const QVector<double> v = numbers(n.attrs.value(QStringLiteral("points")));
            for (int i = 2; i + 1 < v.size() && !over(); i += 2) part(QPointF(std::clamp(v[i - 2], -1e9, 1e9), std::clamp(v[i - 1], -1e9, 1e9)), QPointF(std::clamp(v[i], -1e9, 1e9), std::clamp(v[i + 1], -1e9, 1e9)));
        } else if (n.name == QLatin1String("line")) {
            part(QPointF(len(n, "x1", true), len(n, "y1", false)), QPointF(len(n, "x2", true), len(n, "y2", false)));
        } else if (n.name == QLatin1String("circle") || n.name == QLatin1String("ellipse")) {
            charge(area * rate);
        }
    }

    // What a long outline takes to fill or stroke beyond its box: the rows of the raster it crosses are each made of the outline's edges that cross them, put in order, so a shape whose
    // edges cross the drawing again and again takes the square of that. Measured: 120 to 360 nanoseconds for each unit of the (device rows its edges cross in all)^2 / (rows it spans)
    // (a zigzag of 200 to 400 points, filled or stroked; 50 of them, stroked, 14.6 seconds). Polylines and polygons only: a path counted this way refused two real backgrounds that draw in under half a second.
    void chargeEdges(int idx, const QTransform &ctm)
    {
        const WorkNode &n = m_nodes[idx];
        auto row = [&](QPointF p) { return std::clamp(ctm.map(p).y(), m_raster.top(), m_raster.bottom()); };
        double crossed = 0, low = 1e300, high = -1e300, last = 0;
        bool have = false;
        auto next = [&](QPointF p, bool joined) {
            const double y = row(p);
            if (have && joined) crossed += std::fabs(y - last);
            last = y;
            have = true;
            low = std::min(low, y);
            high = std::max(high, y);
        };
        const QVector<double> v = numbers(n.attrs.value(QStringLiteral("points")));
        for (int i = 0; i + 1 < v.size() && !over(); i += 2) next(QPointF(std::clamp(v[i], -1e9, 1e9), std::clamp(v[i + 1], -1e9, 1e9)), i > 0);
        if (!have) return;
        const double rows = std::max(1.0, high - low);
        // (only where more than a handful of its edges cross each row: an outline of any other kind takes what its box says)
        if (crossed > 8 * rows) charge(360 * crossed * crossed / rows);
    }

    void walkChildren(int idx, const QTransform &ctm, int depth)
    {
        for (int c : m_nodes[idx].children) {
            walk(c, ctm, depth + 1);
            if (over()) return;
        }
    }

    void walk(int idx, QTransform ctm, int depth)
    {
        if (over()) return;
        ++m_steps;
        if (depth > 40) return;
        const WorkNode &n = m_nodes[idx];
        const QString &name = n.name;
        if (name == QLatin1String("defs") || name == QLatin1String("clipPath") || name == QLatin1String("mask") || name == QLatin1String("pattern") || name == QLatin1String("symbol") ||
            name == QLatin1String("marker") || name == QLatin1String("filter") || name == QLatin1String("style") || name == QLatin1String("title") || name == QLatin1String("desc") ||
            name == QLatin1String("metadata") || name.endsWith(QLatin1String("Gradient")))
            return;
        if (property(idx, QStringLiteral("display")).trimmed() == QLatin1String("none")) return;
        const QTransform parent = ctm;
        if (const QString t = n.attrs.value(QStringLiteral("transform")); !t.isEmpty()) ctm = transformOf(t) * ctm;
        // A filter and a mask are made over the part's box, in its parent's coordinates (the box has its own transform in it).
        const QRectF mine = box(idx);
        if (const QString f = property(idx, QStringLiteral("filter")); !f.isEmpty() && f != QLatin1String("none")) {
            if (const int t = target(f); t >= 0 && m_nodes[t].name == QLatin1String("filter")) {
                const double px = regionPx(t, mine, parent);
                double rate = 0;
                for (int c : m_nodes[t].children) rate += m_nodes[c].name == QLatin1String("feGaussianBlur") ? 170 : 80;
                charge(px * std::max(rate, 80.0) + 2000);
            }
        }
        if (const QString m = property(idx, QStringLiteral("mask")); !m.isEmpty() && m != QLatin1String("none")) {
            if (const int t = target(m); t >= 0 && m_nodes[t].name == QLatin1String("mask")) {
                charge(regionPx(t, mine, parent) * 21 + 2000);
                if (depth < 16) walkChildren(t, ctm, depth + 4);
            }
        }
        if (over()) return;
        // A group that shows through is drawn into a picture of its own box first (measured: 1.8 nanoseconds a pixel and 20 microseconds a group).
        if (const QString o = property(idx, QStringLiteral("opacity")); !o.isEmpty() && o.toDouble() < 1 && shapeBox(idx).isNull()) {
            const QRectF device = parent.mapRect(mine);
            const bool finite = std::isfinite(device.x()) && std::isfinite(device.width()) && std::isfinite(device.y()) && std::isfinite(device.height());
            charge((finite ? areaOf(device.intersected(m_raster)) : areaOf(m_raster)) * 1.8 + 20000);
        }
        if (name == QLatin1String("use")) {
            if (const int t = target(n.attrs.value(QStringLiteral("href"))); t >= 0 && t != idx) {
                const QTransform at = QTransform::fromTranslate(len(n, "x", true), len(n, "y", false)) * ctm;
                charge(300);
                if (m_nodes[t].name == QLatin1String("symbol") || m_nodes[t].name == QLatin1String("svg")) walkChildren(t, at, depth + 1);
                else walk(t, at, depth + 1);
            }
            return;
        }
        if (name == QLatin1String("svg") && idx != 0) {
            // A nested picture: its own box is placed at x, y over width and height.
            const QRectF vb = viewBoxOf(n);
            const double w = len(n, "width", true, vb.width()), h = len(n, "height", false, vb.height());
            QTransform at = QTransform::fromTranslate(len(n, "x", true), len(n, "y", false));
            if (vb.width() > 0 && vb.height() > 0 && n.attrs.contains(QStringLiteral("viewBox"))) at.scale(std::clamp(w, -1e9, 1e9) / vb.width(), std::clamp(h, -1e9, 1e9) / vb.height()), at.translate(-vb.x(), -vb.y());
            walkChildren(idx, at * ctm, depth);
            return;
        }
        const QRectF shape = shapeBox(idx);
        if (!shape.isNull()) {
            const QRectF device = ctm.mapRect(shape);
            double seen = std::isfinite(device.x()) && std::isfinite(device.width()) && std::isfinite(device.y()) && std::isfinite(device.height()) ? areaOf(device.intersected(m_raster)) : areaOf(m_raster);
            double weight = 1;
            const QString fill = property(idx, QStringLiteral("fill"));
            const QString opacity = property(idx, QStringLiteral("opacity")), fillOpacity = property(idx, QStringLiteral("fill-opacity"));
            const bool seeThrough = (!opacity.isEmpty() && opacity.toDouble() < 1) || (!fillOpacity.isEmpty() && fillOpacity.toDouble() < 1);
            if (fill.startsWith(QLatin1String("url(")) || seeThrough) weight = 4;
            if (name == QLatin1String("text")) {
                // (measured: a letter takes about 24 microseconds and 25 nanoseconds for each pixel of its size squared, and a see-through one a seventh more)
                const double size = std::clamp(length(property(idx, QStringLiteral("font-size")), 16, 16), 0.0, 1e6);
                const double em = std::min(1e6, size * std::sqrt(std::fabs(ctm.determinant())));
                charge(double(n.letters) * (24000 + 25 * em * em) * (seeThrough ? 1.15 : 1) + 200);
            } else if (name == QLatin1String("image")) {
                charge(imagePixels(idx) * 0.7);
                weight = 6;
            }
            if (fill == QLatin1String("none") && name != QLatin1String("text") && name != QLatin1String("image")) weight = 0;   // (nothing painted inside)
            charge(seen * weight + 300);
            if (name == QLatin1String("path")) charge(double(n.attrs.value(QStringLiteral("d")).size()) * 25);
            else if (name == QLatin1String("polyline") || name == QLatin1String("polygon")) charge(double(n.attrs.value(QStringLiteral("points")).size()) * 25);
            if (name == QLatin1String("polyline") || name == QLatin1String("polygon")) {
                const QString stroke = property(idx, QStringLiteral("stroke"));
                if (weight > 0 || (!stroke.isEmpty() && stroke != QLatin1String("none"))) chargeEdges(idx, ctm);
            }
            if (name != QLatin1String("text") && name != QLatin1String("image")) {
                const QString stroke = property(idx, QStringLiteral("stroke"));
                if (!stroke.isEmpty() && stroke != QLatin1String("none")) {
                    const QString strokeOpacity = property(idx, QStringLiteral("stroke-opacity"));
                    chargeStroke(idx, ctm, seeThrough || (!strokeOpacity.isEmpty() && strokeOpacity.toDouble() < 1), seen);
                }
            }
            return;
        }
        walkChildren(idx, ctm, depth);
    }

    QSize m_size;
    qint64 m_stopAt;
    QRectF m_raster;
    QSizeF m_viewport = QSizeF(100, 100);
    std::vector<WorkNode> m_nodes;
    QVector<Rule> m_rules;
    QHash<QString, int> m_byId;
    QVector<QHash<QString, QString>> m_props;
    std::vector<char> m_propsDone;
    QVector<QRectF> m_boxes;
    std::vector<char> m_boxState;
    std::vector<qint64> m_decoded;
    QHash<int, QPainterPath> m_paths;
    double m_work = 0;
    qint64 m_steps = 0;
    bool m_tooManyStops = false;
    static constexpr int kMaxStops = 1000;
};

} // namespace

qint64 drawingWork(const QByteArray &svg, const QSize &size, qint64 stopAt)
{
    if (size.isEmpty()) return 0;
    return WorkCount(svg, size, stopAt).run();
}

namespace {

QMutex &drawnLock()
{
    static QMutex m;
    return m;
}

// What the counts came to, by the drawing's hash and size (the size to 64 pixels): a drawing asked about at every paint is counted once.
QHash<QByteArray, bool> &verdicts()
{
    static QHash<QByteArray, bool> v;
    return v;
}

struct Drawn {
    QByteArray key;
    QImage image;
};
std::list<Drawn> &drawnList()
{
    static std::list<Drawn> l;   // most recently asked for first
    return l;
}
std::atomic<qint64> g_drawnMade{0};

QByteArray keyOf(const QByteArray &svg, const QSize &size, int round)
{
    QByteArray key = QCryptographicHash::hash(svg, QCryptographicHash::Sha1);
    key += QByteArray::number((size.width() + round - 1) / round) + 'x' + QByteArray::number((size.height() + round - 1) / round);
    return key;
}

} // namespace

bool withinParseLimits(const QByteArray &svg, qint64 *steps)
{
    qint64 tags = 0;
    int stops = 0;
    const char *const data = svg.constData();
    const qsizetype n = svg.size();
    auto is = [&](qsizetype at, const char *name) {
        const qsizetype len = qsizetype(strlen(name));
        return at + len < n && memcmp(data + at, name, size_t(len)) == 0 && !isalnum(uchar(data[at + len])) && data[at + len] != '-';
    };
    for (qsizetype at = 0; at < n;) {
        const void *found = memchr(data + at, '<', size_t(n - at));
        if (!found) break;
        at = static_cast<const char *>(found) - data + 1;
        if (at >= n || !isalpha(uchar(data[at]))) continue;
        if (++tags > kMostParsedElements) break;
        if (is(at, "linearGradient") || is(at, "radialGradient")) stops = 0;
        else if (is(at, "stop") && ++stops > kMostGradientStops) break;
    }
    if (steps) *steps = tags;
    return tags <= kMostParsedElements && stops <= kMostGradientStops;
}

QSize declaredSize(const QByteArray &svg)
{
    QXmlStreamReader r(svg);
    while (!r.atEnd())
        if (r.readNext() == QXmlStreamReader::StartElement) break;
    if (r.hasError() || !r.isStartElement()) return QSize();
    const QXmlStreamAttributes a = r.attributes();
    const double w = length(a.value(QLatin1String("width")).toString(), 0), h = length(a.value(QLatin1String("height")).toString(), 0);
    if (w > 0 && h > 0 && a.value(QLatin1String("width")).indexOf(QLatin1Char('%')) < 0 && a.value(QLatin1String("height")).indexOf(QLatin1Char('%')) < 0) return QSizeF(w, h).toSize();
    const QVector<double> vb = numbers(a.value(QLatin1String("viewBox")).toString());
    if (vb.size() == 4 && vb[2] > 0 && vb[3] > 0) return QSizeF(vb[2], vb[3]).toSize();
    return QSize();
}

bool drawsWithin(const QByteArray &svg, const QSize &size)
{
    if (!withinParseLimits(svg)) return false;
    const QByteArray key = keyOf(svg, size, 64);
    {
        QMutexLocker lock(&drawnLock());
        const auto it = verdicts().constFind(key);
        if (it != verdicts().cend()) return it.value();
    }
    // (The size is rounded up to the 64 the verdict is kept for, so that a size and the next one a pixel larger agree.)
    const QSize counted((size.width() + 63) / 64 * 64, (size.height() + 63) / 64 * 64);
    const bool within = drawingWork(svg, counted, kMostDrawingWork) <= kMostDrawingWork;
    QMutexLocker lock(&drawnLock());
    if (verdicts().size() >= 1024) verdicts().clear();
    verdicts().insert(key, within);
    return within;
}

QImage drawnImage(const QByteArray &svg, const QSize &size, bool *refused)
{
    if (refused) *refused = false;
    if (size.isEmpty()) return QImage();
    const QByteArray key = keyOf(svg, size, 1);
    {
        QMutexLocker lock(&drawnLock());
        auto &list = drawnList();
        for (auto it = list.begin(); it != list.end(); ++it)
            if (it->key == key) {
                list.splice(list.begin(), list, it);
                return it->image;
            }
    }
    // (counted at the size itself, not rounded: a picture's own raster is the size it is drawn at; and before the renderer reads it)
    const qint64 work = withinParseLimits(svg) ? drawingWork(svg, size, kMostDrawingWork) : kMostDrawingWork + 1;
    if (work > kMostDrawingWork) {
        if (refused) *refused = true;
        return QImage();
    }
    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) return QImage();
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    if (img.isNull()) return QImage();
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        paintOn(renderer, svg, &p, QRectF(QPointF(), QSizeF(size)), 0);
    }
    ++g_drawnMade;
    if (work > kKeepDrawnWork) {
        QMutexLocker lock(&drawnLock());
        auto &list = drawnList();
        list.push_front({key, img});
        qint64 held = 0;
        for (const Drawn &d : list) held += d.image.sizeInBytes();
        while (list.size() > 1 && held > (qint64(96) << 20)) {
            held -= list.back().image.sizeInBytes();
            list.pop_back();
        }
    }
    return img;
}

qint64 drawnImagesMadeForTest() { return g_drawnMade.load(); }

void clearDrawnImagesForTest()
{
    QMutexLocker lock(&drawnLock());
    drawnList().clear();
    verdicts().clear();
}

bool paintFitted(QSvgRenderer &renderer, const QByteArray &svg, QPainter *p, const QRectF &bounds, int maxRuns)
{
    bool cut = false;
    const QRectF at = fittedBox(svg, renderer.viewBoxF(), bounds, &cut);
    if (cut) {
        p->save();
        p->setClipRect(bounds, Qt::IntersectClip);
    }
    const bool drawn = paint(renderer, svg, p, at, maxRuns);
    if (cut) p->restore();
    return drawn;
}

bool startsLikeSvg(const QByteArray &bytes)
{
    if (bytes.startsWith("\x1f\x8b")) return false;
    const QByteArray head = bytes.left(65536);
    qsizetype i = 0;
    const qsizetype n = head.size();
    if (head.startsWith("\xEF\xBB\xBF")) i = 3;
    for (;;) {
        while (i < n && (head[i] == ' ' || head[i] == '\t' || head[i] == '\r' || head[i] == '\n')) ++i;
        if (head.mid(i, 5) == "<?xml") {
            const qsizetype end = head.indexOf("?>", i);
            if (end < 0) return false;
            i = end + 2;
        } else if (head.mid(i, 4) == "<!--") {
            const qsizetype end = head.indexOf("-->", i + 4);
            if (end < 0) return false;
            i = end + 3;
        } else {
            break;
        }
    }
    const QByteArray tag = head.mid(i, 5);
    if (tag.size() < 5 || !(tag.startsWith("<svg") || tag.startsWith("<SVG"))) return false;
    const char next = tag[4];
    return next == ' ' || next == '\t' || next == '\r' || next == '\n' || next == '>' || next == '/';
}

namespace {

// Whether what a style or a paint says (`text`) leaves the SVG: a url( that is not a part of it, or an import.
bool leavesFrom(const QString &text)
{
    if (text.contains(QLatin1String("@import"), Qt::CaseInsensitive)) return true;
    for (qsizetype at = text.indexOf(QLatin1String("url("), 0, Qt::CaseInsensitive); at >= 0; at = text.indexOf(QLatin1String("url("), at + 4, Qt::CaseInsensitive)) {
        const qsizetype end = text.indexOf(QLatin1Char(')'), at + 4);
        QString target = (end < 0 ? text.mid(at + 4) : text.mid(at + 4, end - at - 4)).trimmed();
        while (!target.isEmpty() && (target.front() == QLatin1Char('"') || target.front() == QLatin1Char('\''))) target.remove(0, 1);
        if (!target.trimmed().startsWith(QLatin1Char('#'))) return true;
    }
    return false;
}

} // namespace

bool reachesOutside(const QByteArray &svg)
{
    // (What the text says in its own words, before any reading: a definition of its own, a style sheet to fetch.)
    const QString text = QString::fromUtf8(svg);
    static const QRegularExpression raw(QStringLiteral("<!\\s*(DOCTYPE|ENTITY)|<\\?xml-stylesheet|@import"), QRegularExpression::CaseInsensitiveOption);
    if (raw.match(text).hasMatch()) return true;
    QXmlStreamReader r(svg);
    QString style;
    while (!r.atEnd()) {
        switch (r.readNext()) {
        case QXmlStreamReader::DTD:
        case QXmlStreamReader::EntityReference:
            return true;
        case QXmlStreamReader::StartElement: {
            const QString name = r.name().toString().toLower();
            // (A picture in it, carried as data or not, is not drawn: it would be read by a reader of pictures that has the limits of its own.)
            if (name == QLatin1String("image") || name == QLatin1String("foreignobject") || name == QLatin1String("script") || name == QLatin1String("feimage")) return true;
            for (const QXmlStreamAttribute &a : r.attributes()) {
                const QString local = a.name().toString().toLower(), value = a.value().toString().trimmed();
                if ((local == QLatin1String("href") || local == QLatin1String("src")) && !value.startsWith(QLatin1Char('#'))) return true;
                if (leavesFrom(value)) return true;
            }
            break;
        }
        case QXmlStreamReader::Characters:
            style += r.text();
            if (style.size() > (8 << 20)) return true;
            break;
        case QXmlStreamReader::EndElement:
            if (leavesFrom(style)) return true;
            style.clear();
            break;
        default: break;
        }
    }
    return false;
}

Vet vetGraphic(const QByteArray &svg)
{
    if (svg.size() > kMostGraphicBytes) return Vet::TooLarge;
    if (!startsLikeSvg(svg) && !(svg.contains("<svg") || svg.contains("<SVG"))) return Vet::Unreadable;
    if (svg.startsWith("\x1f\x8b")) return Vet::Unreadable;
    if (reachesOutside(svg)) return Vet::Outside;
    ReadLimits limits;
    limits.points = kMostDrawPoints;
    limits.elements = kMostDrawElements;
    limits.steps = kMostDrawSteps;
    const Drawing d = read(svg, Qt::black, &limits);
    return d.overLimit ? Vet::TooComplex : Vet::Ok;
}

} // namespace jp::svg
