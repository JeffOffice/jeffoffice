// OpenDocument text to .docx: the body (paragraphs, lists, tables, sections, and what is in a line of text).

#include "odt/odtread.h"
#include "office/barcodemarker.h"
#include "office/bodyoptions.h"
#include "wml/oldlook.h"
#include "wml/wml.h"
#include "wml/wmlwrap.h"
#include "core/wrapoutline.h"
#include "office/chart.h"
#include "core/textdirection.h"
#include "office/chart_write.h"
#include "office/mathobject.h"
#include "mathml/mathml.h"
#include "sheet/odschart.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QRegularExpression>
#include <QFileInfo>
#include <algorithm>
#include <atomic>
#include <cmath>

namespace jp::office::odt {

namespace {
std::atomic<qint64> g_fillImagesLoaded{0};
}
qint64 Reader::fillImagesLoadedForTest() { return g_fillImagesLoaded.load(); }

namespace {

QByteArray num(qint64 v)
{
    return QByteArray::number(v);
}

// A solid fill of one color, as the drawing format keeps it, with the style's draw:opacity (a share such as "50%"; none or 100% is solid) as the color's alpha.
QByteArray solidFillWithOpacity(const QByteArray &hex, const QString &opacity)
{
    bool ok = false;
    const double share = opacity.trimmed().chopped(opacity.trimmed().endsWith(QLatin1Char('%')) ? 1 : 0).toDouble(&ok) / (opacity.contains(QLatin1Char('%')) ? 100.0 : 1.0);
    QByteArray alpha;
    if (ok && share >= 0 && share < 0.99999) alpha = "<a:alpha val=\"" + num(qint64(std::llround(share * 100000.0))) + "\"/>";
    return "<a:solidFill><a:srgbClr val=\"" + hex + (alpha.isEmpty() ? QByteArray("\"/>") : "\">" + alpha + "</a:srgbClr>") + "</a:solidFill>";
}

// The line of a shape from its style's stroke properties: the cap and the join (the standard's names), and the color's alpha from the stroke's opacity; `ends` (a dash, then line ends) follows the join.
QByteArray strokeLineXml(const QByteArray &hex, qint64 width, const QString &cap, const QString &join, const QString &opacity, const QByteArray &compound, const QByteArray &dash, const QByteArray &ends)
{
    QByteArray attrs = " w=\"" + num(width) + "\"";
    if (cap == QLatin1String("round")) attrs += " cap=\"rnd\"";
    else if (cap == QLatin1String("square")) attrs += " cap=\"sq\"";
    if (!compound.isEmpty()) attrs += " cmpd=\"" + compound + "\"";
    const QByteArray joinXml = join == QLatin1String("round") ? "<a:round/>" : join == QLatin1String("bevel") ? "<a:bevel/>" : join == QLatin1String("miter") ? "<a:miter lim=\"800000\"/>" : QByteArray();
    return "<a:ln" + attrs + ">" + solidFillWithOpacity(hex, opacity) + dash + joinXml + ends + "</a:ln>";
}

// Text fit to be a w:t: the characters XML has no place for are left out.
QString xmlSafe(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (const QChar c : s) {
        const ushort u = c.unicode();
        if (u < 0x20 && u != 0x9 && u != 0xA && u != 0xD) continue;
        if (u == 0xFFFE || u == 0xFFFF) continue;
        out += c;
    }
    return out;
}

bool isWhite(QChar c)
{
    return c == QLatin1Char(' ') || c == QLatin1Char('\t') || c == QLatin1Char('\n') || c == QLatin1Char('\r');
}

// Our attribute of a node: in the namespace of today, else in the older one that a file of an earlier version has (the older one is only read).
QString ourAttr(const Odf &o, int node, const char *name)
{
    const wml::XmlTree &t = o.tree();
    for (const char *uri : {"urn:jeffoffice:odf-extension", "urn:jeffoffice:names:extension:1.0"}) {
        const int ns = t.namespaceId(uri);
        if (ns < 0) continue;
        const QString v = t.attr(node, name, ns);
        if (!v.isEmpty()) return v;
    }
    return QString();
}

// A line's end, in EMU, bounded like the other places (no line is longer than 12000 points).
qint64 lineEndEmu(const Odf &o, int frame, const char *attr)
{
    return std::clamp<qint64>(lengthToEmu(o.at(frame, attr), nullptr), -qint64(12000) * 12700, qint64(12000) * 12700);
}

// What a shape's transform and mirror say: the turn (degrees with the clock), the mirroring, and where its box is set. The standard's transform is a list of functions that apply in the order written
// (a mirror is a negative scale, a turn is against the clock about the box's top left, and the translation moves the turned box); one that holds a function not read here is not read.
struct Turn {
    bool has = false;      // a transform that is read: it says where the box is
    double degrees = 0;
    bool flipH = false, flipV = false;
    qint64 x = 0, y = 0;   // the top left of the unturned box, in EMU
    bool lost = false;     // a stretch or a slant that is not kept (the shape is read unturned and unstretched)
};

Turn turnOf(const Odf &o, int frame, qint64 cx, qint64 cy)
{
    Turn r;
    const QString text = o.at(frame, "draw:transform").trimmed();
    if (text.isEmpty() || text.size() > 400) return r;
    static const QRegularExpression fn(QStringLiteral("\\s*([A-Za-z]+)\\s*\\(([^()]*)\\)\\s*,?"));
    // Section 19.228 says the turn is in degrees; the standard before it (and the programs that write 1.2 files, with a bare number) says radians. A value with a unit is as the unit says; a bare value is read as
    // radians unless it is larger than a full turn in radians (2 pi), which no radian turn is: then it is degrees (a degree turn of up to 6 degrees reads as radians, which no rule can tell apart).
    auto angle = [](QString v, double *radians) {
        v = v.trimmed();
        double unit = 1;
        bool bare = true;
        if (v.endsWith(QLatin1String("deg"))) {
            v.chop(3);
            unit = M_PI / 180.0;
            bare = false;
        } else if (v.endsWith(QLatin1String("grad"))) {
            v.chop(4);
            unit = M_PI / 200.0;
            bare = false;
        } else if (v.endsWith(QLatin1String("rad"))) {
            v.chop(3);
            bare = false;
        }
        bool ok = false;
        const double d = v.toDouble(&ok);
        if (bare && std::fabs(d) > 2.0 * M_PI + 1e-6) unit = M_PI / 180.0;
        *radians = d * unit;
        return ok && std::isfinite(d);
    };
    auto number = [](QString v, double *out) {
        v = v.trimmed();
        double unit = 1;
        if (v.endsWith(QLatin1String("deg"))) {
            v.chop(3);
            unit = M_PI / 180.0;
        } else if (v.endsWith(QLatin1String("rad"))) v.chop(3);
        bool ok = false;
        const double d = v.toDouble(&ok);
        *out = d * unit;
        return ok && std::isfinite(d);
    };
    const double hx = double(cx) / 2.0, hy = double(cy) / 2.0;
    double px = hx, py = hy, turn = 0;
    qsizetype at = 0;
    int count = 0;
    for (auto it = fn.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        if (m.capturedStart() != at || ++count > 8) return Turn();
        at = m.capturedEnd();
        const QStringList a = m.captured(2).split(QRegularExpression(QStringLiteral("[\\s,]+")), Qt::SkipEmptyParts);
        const QString name = m.captured(1);
        if (name == QLatin1String("scale") && (a.size() == 1 || a.size() == 2)) {
            double sx = 1, sy = 1;
            if (!number(a[0], &sx) || (a.size() == 2 && !number(a[1], &sy))) return Turn();
            if (a.size() == 1) sy = sx;
            px *= sx;
            py *= sy;
            r.flipH = r.flipH || sx < 0;
            r.flipV = r.flipV || sy < 0;
        } else if (name == QLatin1String("rotate") && a.size() == 1) {
            double ang = 0;
            if (!angle(a[0], &ang)) return Turn();
            turn -= ang;
            const double c = std::cos(ang), s = std::sin(ang);
            const double nx = px * c + py * s, ny = -px * s + py * c;
            px = nx;
            py = ny;
        } else if (name == QLatin1String("translate") && (a.size() == 1 || a.size() == 2)) {
            bool ox = false, oy = true;
            const qint64 tx = lengthToEmu(a[0], &ox), ty = a.size() == 2 ? lengthToEmu(a[1], &oy) : 0;
            if (!ox || !oy) return Turn();
            px += double(tx);
            py += double(ty);
        } else if (name == QLatin1String("matrix") && a.size() == 6) {
            // A matrix (the usual one: x' = a x + c y + e): a turn and a move are kept when it is no more than those; any stretch or slant is not kept, and its move is.
            double m[4];
            for (int i = 0; i < 4; ++i)
                if (!number(a[i], &m[i])) return Turn();
            bool ox = false, oy = false;
            const qint64 tx = lengthToEmu(a[4], &ox), ty = lengthToEmu(a[5], &oy);
            if (!ox || !oy) return Turn();
            const bool pure = std::fabs(m[0] - m[3]) < 1e-3 && std::fabs(m[1] + m[2]) < 1e-3 && std::fabs(std::hypot(m[0], m[1]) - 1.0) < 1e-2;
            if (pure) {
                turn += std::atan2(m[1], m[0]);
                const double nx = m[0] * px + m[2] * py, ny = m[1] * px + m[3] * py;
                px = nx;
                py = ny;
            } else r.lost = true;
            px += double(tx);
            py += double(ty);
        } else if ((name == QLatin1String("skewX") || name == QLatin1String("skewY")) && a.size() == 1) {
            double ang = 0;
            if (!angle(a[0], &ang)) return Turn();
            r.lost = true;   // (the angle itself is not used)
        } else return Turn();
    }
    if (at != text.size() || count == 0) return Turn();
    const qint64 most = qint64(12700) * 3000 * 40;
    r.has = true;
    r.x = std::clamp<qint64>(std::llround(px - hx), -most, most);
    r.y = std::clamp<qint64>(std::llround(py - hy), -most, most);
    r.degrees = std::fmod(std::fmod(turn * 180.0 / M_PI, 360.0) + 360.0, 360.0);
    return r;
}

// The turn and the mirror as the attributes of a drawing's transform (a:xfrm).
QByteArray xfrmTurnAttrs(const Turn &t)
{
    QByteArray x;
    if (t.flipH) x += " flipH=\"1\"";
    if (t.flipV) x += " flipV=\"1\"";
    if (t.degrees > 0.0001 && t.degrees < 359.9999) x += " rot=\"" + num(qint64(std::llround(t.degrees * 60000.0))) + "\"";
    return x;
}

// A picture's own mirror (the standard's style:mirror: horizontal, vertical, or both).
void mirrorOfPicture(const QString &value, Turn *t)
{
    const QStringList words = value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    t->flipH = t->flipH || words.contains(QLatin1String("horizontal"));
    t->flipV = t->flipV || words.contains(QLatin1String("vertical"));
}

} // namespace

// What a paragraph's content is made of while it is read.
struct Reader::ParaCtx {
    QByteArray runs;
    const Props *base = nullptr;   // the text properties the paragraph's style gives every run (in the cache of the styles)
    bool lastSpace = true;    // the last character was a space, or the line has none yet
    int depth = 0;
    bool inNote = false;
    QString insId;               // an insertion that is open, and where its runs begin
    qsizetype insAt = 0;
    int linkDepth = 0, insLinkDepth = 0;
    QString fmtId;               // a formatting change that is open (one at a time), and where its runs begin
    qsizetype fmtAt = 0;
    qint64 spaces = 0;
    // A field being made over several runs (the table of contents's entries): none here.
};

QByteArray Reader::RunFmt::key() const
{
    QStringList keys = direct.keys();
    keys.sort();
    QByteArray k = rStyle.toUtf8() + '|';
    for (const QString &s : keys) k += s.toUtf8() + '=' + direct.value(s).toUtf8() + ';';
    return k;
}

// ---- runs

void Reader::addRun(ParaCtx *pc, const QByteArray &content, const RunFmt &fmt)
{
    // (The look of a run is made once for each paragraph style and run format.)
    const QByteArray key = QByteArray::number(quintptr(pc->base)) + '#' + fmt.key();
    auto cached = m_rPrCache.constFind(key);
    if (cached == m_rPrCache.constEnd()) {
        Props merged = pc->base ? *pc->base : Props();
        for (auto it = fmt.direct.constBegin(); it != fmt.direct.constEnd(); ++it) merged.insert(it.key(), it.value());
        cached = m_rPrCache.insert(key, rPrXml(merged, fmt.rStyle));
    }
    const QByteArray &rpr = cached.value();
    pc->runs += "<w:r>";
    if (!rpr.isEmpty()) pc->runs += "<w:rPr>" + rpr + "</w:rPr>";
    pc->runs += content + "</w:r>";
}

void Reader::addText(ParaCtx *pc, const QString &text, const RunFmt &fmt)
{
    if (text.isEmpty()) return;
    // White space collapses: a run of it is one space, and a line does not begin with one.
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (isWhite(c)) {
            if (!pc->lastSpace) out += QLatin1Char(' ');
            pc->lastSpace = true;
        } else {
            out += c;
            pc->lastSpace = false;
        }
    }
    out = xmlSafe(out);
    if (out.isEmpty()) return;
    addRun(pc, "<w:t xml:space=\"preserve\">" + esc(out, false) + "</w:t>", fmt);
}

void Reader::addSpaces(ParaCtx *pc, const QString &raw, const RunFmt &fmt)
{
    bool ok = false;
    int n = raw.isEmpty() ? 1 : raw.toInt(&ok);
    if (!raw.isEmpty() && !ok) n = 1;
    n = std::max(1, std::min(n, 10000));
    // (Spaces a file asks for are bounded for a paragraph, and for the document.)
    if (pc->spaces + n > kMaxSpacesPerParagraph || m_spaces + n > kMaxSpacesPerDocument) {
        left(QCoreApplication::translate("odt", "more spaces than are kept"));
        return;
    }
    pc->spaces += n;
    m_spaces += n;
    addRun(pc, "<w:t xml:space=\"preserve\">" + QByteArray(n, ' ') + "</w:t>", fmt);
    pc->lastSpace = false;
}

void Reader::addField(ParaCtx *pc, const QString &instr, const QString &result, const RunFmt &fmt)
{
    QByteArray begin = "<w:fldChar w:fldCharType=\"begin\"/>";
    addRun(pc, begin, fmt);
    addRun(pc, "<w:instrText xml:space=\"preserve\"> " + esc(instr, false) + " </w:instrText>", fmt);
    addRun(pc, "<w:fldChar w:fldCharType=\"separate\"/>", fmt);
    const QString safe = xmlSafe(result);
    if (!safe.isEmpty()) addRun(pc, "<w:t xml:space=\"preserve\">" + esc(safe, false) + "</w:t>", fmt);
    addRun(pc, "<w:fldChar w:fldCharType=\"end\"/>", fmt);
    pc->lastSpace = false;
}

// ---- relationships of the parts that hold a link or a picture


namespace {
// The most addresses of linked pictures one document keeps.
constexpr int kMostLinkedImages = 5000;
// The most characters of a table's alt text (title or description) that is read (real ones are a sentence or two, under 500).
constexpr int kMostTableAltText = 10000;
}

QString Reader::imageRelationship(const Odf &o, int image, bool *linked)
{
    if (linked) *linked = false;
    QByteArray bytes;
    QString ext;
    QString key;
    const wml::XmlTree &t = o.tree();
    const QString href = o.at(image, "xlink:href");
    if (!href.isEmpty()) {
        if (href.contains(QLatin1Char(':')) || href.startsWith(QLatin1Char('/')) || href.contains(QLatin1String(".."))) {
            // A picture the file only links to: its address is kept as a link that leaves the file; it is not opened, read, or fetched.
            if (!linked) {
                left(QCoreApplication::translate("odt", "pictures that the file only links to"));
                return QString();
            }
            const QString address = href.trimmed();
            bool plain = !address.isEmpty() && address.size() <= 2048;
            for (const QChar c : address) plain = plain && c.unicode() >= 0x20 && c.unicode() != 0x7F;
            if (!plain) {
                left(QCoreApplication::translate("odt", "pictures that the file only links to"));
                return QString();
            }
            const QString linkKey = m_owner + QLatin1String("|link:") + address;
            // (the file address of a host, file://host/share, is the network location \\host\share it stands for; the address kept is that location)
            static const QRegularExpression network(QStringLiteral("^file://([^/\\\\:?#]+)/(.*)$"), QRegularExpression::CaseInsensitiveOption);
            const auto known = m_imageRel.constFind(linkKey);
            if (known != m_imageRel.constEnd()) {
                *linked = !known.value().isEmpty();
                return known.value();
            }
            if (m_linkedImages >= kMostLinkedImages) {
                if (m_linkedImages == kMostLinkedImages) left(QCoreApplication::translate("odt", "links to pictures past the %1 a document may have").arg(kMostLinkedImages));
                ++m_linkedImages;
                return QString();
            }
            ++m_linkedImages;
            QString target = address;
            if (const QRegularExpressionMatch net = network.match(address); net.hasMatch() && net.captured(1).compare(QLatin1String("localhost"), Qt::CaseInsensitive) != 0)
                target = QStringLiteral("\\\\") + net.captured(1) + QLatin1Char('\\') + QString(net.captured(2)).replace(QLatin1String("%20"), QLatin1String(" ")).replace(QLatin1Char('/'), QLatin1Char('\\'));
            const QString rid = m_out.addRelationship(m_owner, QString::fromLatin1(kRelBase) + QStringLiteral("image"), target, true);
            m_imageRel.insert(linkKey, rid);
            *linked = !rid.isEmpty();
            return rid;
        }
        key = QStringLiteral("/") + href;
        const auto done = m_imageRel.constFind(m_owner + QLatin1Char('|') + key);
        if (done != m_imageRel.constEnd()) return done.value();
        if (m_flat || !m_pkg.hasPart(key)) return QString();
        if (m_pkg.partSize(key) > (qint64(64) << 20)) return QString();
        bytes = m_pkg.part(key);
        ext = QFileInfo(href).suffix().toLower();
    } else {
        const int bin = o.child(image, "office:binary-data");
        if (bin < 0) return QString();
        const QString text = t.text(bin);
        if (text.size() > (qint64(96) << 20)) return QString();
        bytes = QByteArray::fromBase64(text.toLatin1());
        key = QStringLiteral("binary:%1").arg(qHash(bytes));
        const auto done = m_imageRel.constFind(m_owner + QLatin1Char('|') + key);
        if (done != m_imageRel.constEnd()) return done.value();
    }
    if (bytes.isEmpty()) return QString();
    const QString sniffed = sniffExtension(bytes);
    if (!sniffed.isEmpty()) ext = sniffed;
    if (!contentTypeOf(ext)) {
        left(QCoreApplication::translate("odt", "pictures of a kind that isn't read"));
        return QString();
    }
    if (m_imageCount >= kMaxMadeParts) return QString();
    if (ext == QLatin1String("jpg")) ext = QStringLiteral("jpeg");
    const QString name = QStringLiteral("/word/media/image%1.%2").arg(++m_imageCount).arg(ext);
    m_out.addDefault(ext, QString::fromLatin1(contentTypeOf(ext)));
    m_out.addPart(name, bytes, QString::fromLatin1(contentTypeOf(ext)));
    const QString rid = m_out.addRelationship(m_owner, QString::fromLatin1(kRelBase) + QStringLiteral("image"), name);
    m_imageRel.insert(m_owner + QLatin1Char('|') + key, rid);
    return rid;
}

QByteArray Reader::pictureFillXml(const Props &graphicProps)
{
    auto g = [&](const char *k) { return graphicProps.value(QStringLiteral("gr:") + QLatin1String(k)); };
    // (Each named picture is worked out once, a failure too: a picture that is large or can't be read costs the same however many shapes name it.)
    const QString fillName = g("draw:fill-image-name");
    QString rid;
    const auto known = m_fillImageRel.constFind(fillName);
    if (known != m_fillImageRel.constEnd()) rid = known.value();
    else {
        const auto named = m_fillImages.constFind(fillName);
        if (named != m_fillImages.constEnd()) {
            ++g_fillImagesLoaded;
            rid = imageRelationship(*named->first, named->second);
        }
        m_fillImageRel.insert(fillName, rid);
    }
    if (rid.isEmpty()) {
        left(QCoreApplication::translate("odt", "pictures that fill shapes and can't be read (the shapes are kept without them)"));
        return QByteArray();
    }
    if (!g("draw:fill-image-width").isEmpty() || !g("draw:fill-image-height").isEmpty() || !g("draw:fill-image-ref-point").isEmpty() || !g("draw:fill-image-ref-point-x").isEmpty() || !g("draw:fill-image-ref-point-y").isEmpty())
        left(QCoreApplication::translate("odt", "the tile size and starting point of pictures that fill shapes (the picture is kept, tiled or stretched, without them)"));
    QByteArray alpha;
    bool ok = false;
    const QString opacity = g("draw:opacity").trimmed();
    const double share = opacity.chopped(opacity.endsWith(QLatin1Char('%')) ? 1 : 0).toDouble(&ok) / (opacity.contains(QLatin1Char('%')) ? 100.0 : 1.0);
    if (ok && share >= 0 && share < 0.99999) alpha = "<a:alphaModFix amt=\"" + num(qint64(std::llround(share * 100000.0))) + "\"/>";
    return "<a:blipFill rotWithShape=\"1\"><a:blip r:embed=\"" + rid.toUtf8() + "\">" + alpha + "</a:blip>" + (g("style:repeat") == QLatin1String("repeat") ? QByteArray("<a:tile/>") : QByteArray("<a:stretch><a:fillRect/></a:stretch>")) + "</a:blipFill>";
}

// ---- charts

namespace {
// The most chart parts one document makes.
constexpr int kMostCharts = 200;
// All the charts of one document together: the bytes of their documents and the points they hold.
constexpr qint64 kMostChartBytes = qint64(96) << 20, kMostChartPoints = 400000;
}

QString Reader::chartRelationship(const Odf &o, int object)
{
    if (m_flat) return QString();
    // (one object is one object however its name is written: "Object 1", "./Object 1/", and "object 1" are the same)
    QString path = o.at(object, "xlink:href").trimmed();
    if (path.startsWith(QLatin1String("./"))) path.remove(0, 2);
    while (path.endsWith(QLatin1Char('/'))) path.chop(1);
    const QString key = QStringLiteral("chart:") + path.toLower();
    const auto done = m_imageRel.constFind(m_owner + QLatin1Char('|') + key);
    if (done != m_imageRel.constEnd()) return done.value();   // (a failure is kept too, as an empty Id: it was told once)
    auto failed = [&](const QString &why) {
        m_imageRel.insert(m_owner + QLatin1Char('|') + key, QString());
        if (!why.isEmpty()) left(why);
        return QString();
    };
    if (path.isEmpty() || path.contains(QLatin1String("..")) || path.contains(QLatin1Char(':')) || path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('#')) || path.contains(QLatin1Char('\\')))
        return failed(QCoreApplication::translate("odt", "charts the file does not hold"));
    const QString part = QStringLiteral("/") + path + QStringLiteral("/content.xml");
    if (!m_pkg.hasPart(part)) return failed(QString());   // (an object with no content.xml is not a chart: an equation or another kind says so where it is read)
    if (isFormulaPart(part)) return failed(QString());   // (an equation is told where it is read, and is not read again here)
    if (m_pkg.partSize(part) > sheet::odschart::kMaxPartBytes) return failed(QCoreApplication::translate("odt", "charts larger than a chart may be"));
    // (all the charts of one document together are held to a budget of bytes and of points)
    if (m_chartBytes + m_pkg.partSize(part) > kMostChartBytes) return failed(QCoreApplication::translate("odt", "charts past the size all the charts of a document may come to"));
    ++mathObjectTestHooks().objectReads;
    const QByteArray content = m_pkg.part(part);
    m_chartBytes += content.size();
    // (an equation is an embedded object too: it has no chart in it)
    if (!content.contains("<chart:chart")) return failed(QString());
    if (m_chartCount >= kMostCharts) return failed(QCoreApplication::translate("odt", "charts past the %1 a document may have").arg(kMostCharts));
    sheet::ods::StyleStore store;
    QString why;
    if (!sheet::odschart::parseStyles(content, sheet::Limits(), &store, &why)) return failed(QCoreApplication::translate("odt", "charts that could not be read"));
    Chart chart;
    QStringList notes;
    if (!sheet::odschart::chartFromOdf(content, store, nullptr, &chart, &why, &notes)) return failed(QCoreApplication::translate("odt", "charts that could not be read"));
    qint64 points = 0;
    for (const ChartPlot &plot : chart.plots)
        for (const ChartSeries &series : plot.series) points += series.values.size() + series.xValues.size() + series.categories.size();
    if (m_chartPoints + points > kMostChartPoints) return failed(QCoreApplication::translate("odt", "charts past the number of points all the charts of a document may have"));
    m_chartPoints += points;
    for (const QString &n : std::as_const(notes)) left(n);
    const QByteArray bytes = writeChartPart(chart, false);   // (as the file has it: no look it did not give)
    if (bytes.isEmpty()) return failed(QString());
    const QString name = QStringLiteral("/word/charts/chart%1.xml").arg(++m_chartCount);
    m_out.addPart(name, bytes, QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
    const QString rid = m_out.addRelationship(m_owner, QString::fromLatin1(kRelBase) + QStringLiteral("chart"), name);
    m_imageRel.insert(m_owner + QLatin1Char('|') + key, rid);
    return rid;
}

// ---- drawings

QByteArray Reader::anchorXml(const Odf &o, int frame, const QString &styleName, qint64 cx, qint64 cy, const QByteArray &graphic, int docPrId)
{
    Q_UNUSED(styleName);
    const Props &gp = resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name"));
    auto g = [&](const char *k) { return gp.value(QStringLiteral("gr:") + QLatin1String(k)); };
    const QString name = o.at(frame, "draw:name");
    const QString desc = [&] {
        const int d = o.child(frame, "svg:desc");
        return d >= 0 ? o.tree().text(d) : QString();
    }();
    // A picture frame with the marker of a barcode of ours keeps its settings in the drawing's properties (office/barcodemarker.h).
    QByteArray marker;
    if (graphic.contains("<pic:pic>"))
        if (const BarcodeMarker found = barcodeOdfMarker(ourAttr(o, frame, "barcode"), ourAttr(o, frame, "barcode-sha256")); !found.isEmpty()) marker = barcodeMarkerXml(found.settings, found.pngHash);
    QByteArray docPr = "<wp:docPr id=\"" + num(docPrId) + "\" name=\"" + esc(name.isEmpty() ? QStringLiteral("Object %1").arg(docPrId) : name) + "\"" + (desc.isEmpty() ? QByteArray() : " descr=\"" + esc(desc) + "\"") +
                       (marker.isEmpty() ? QByteArray("/>") : ">" + marker + "</wp:docPr>");
    const Turn turned = turnOf(o, frame, cx, cy);
    QString anchorType = o.at(frame, "text:anchor-type");
    if (anchorType.isEmpty()) {
        // A member of a group is anchored as its group is (the outermost one says); a member of a group in the line that has a place of its own is set from the paragraph the group is in.
        QString groupAnchor;
        bool member = false;
        int guard = 0;
        for (int up = o.tree().parent(frame); up >= 0 && o.is(up, "draw:g") && guard++ < 64; up = o.tree().parent(up)) {
            member = true;
            if (groupAnchor.isEmpty()) groupAnchor = o.at(up, "text:anchor-type");
        }
        anchorType = groupAnchor;
        if (member && (anchorType.isEmpty() || anchorType == QLatin1String("as-char")) && (o.has(frame, "svg:x") || o.has(frame, "svg:y") || turned.has)) anchorType = QStringLiteral("paragraph");
    }
    // (Section 19.759: the element's attribute, else the graphic style's property, else the paragraph; a frame that says nothing is not set in the line.)
    if (anchorType.isEmpty()) anchorType = gp.value(QStringLiteral("gr:text:anchor-type"));
    if (anchorType.isEmpty()) anchorType = QStringLiteral("paragraph");
    if (turned.lost) left(QCoreApplication::translate("odt", "shapes that are slanted or stretched (kept without that)"));
    if (anchorType == QLatin1String("as-char")) {
        return "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"" + num(cx) + "\" cy=\"" + num(cy) + "\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/>" +
               docPr + "<wp:cNvGraphicFramePr/>" + graphic + "</wp:inline></w:drawing>";
    }
    // Where it is set: what its position is measured from, and the wrap.
    auto relH = [&](const QString &r) {
        if (r == QLatin1String("page")) return "page";
        if (r == QLatin1String("page-content") || r == QLatin1String("page-start-margin") || r == QLatin1String("page-end-margin")) return "margin";
        if (r == QLatin1String("char")) return "character";
        return "column";
    };
    auto relV = [&](const QString &r) {
        if (r == QLatin1String("page")) return "page";
        if (r == QLatin1String("page-content")) return "margin";
        if (r == QLatin1String("line") || r == QLatin1String("baseline") || r == QLatin1String("char")) return "line";
        return "paragraph";
    };
    QString hpos = g("style:horizontal-pos"), vpos = g("style:vertical-pos");
    QString hrel = g("style:horizontal-rel"), vrel = g("style:vertical-rel");
    if (anchorType == QLatin1String("page")) {
        if (hrel.isEmpty()) hrel = QStringLiteral("page");
        if (vrel.isEmpty()) vrel = QStringLiteral("page");
    }
    auto offset = [&](const char *attr) {
        bool ok = false;
        if (o.is(frame, "draw:line")) {
            // (a line is at the nearer of its two ends)
            const bool across = QLatin1String(attr) == QLatin1String("svg:x");
            return std::min(lineEndEmu(o, frame, across ? "svg:x1" : "svg:y1"), lineEndEmu(o, frame, across ? "svg:x2" : "svg:y2"));
        }
        // (a transform holds the place of a shape that is turned or mirrored)
        if (turned.has) return QLatin1String(attr) == QLatin1String("svg:x") ? turned.x : turned.y;
        const qint64 e = lengthToEmu(o.at(frame, attr), &ok);
        return ok ? e : 0;
    };
    QByteArray posH = "<wp:positionH relativeFrom=\"" + QByteArray(relH(hrel)) + "\">";
    if (hpos == QLatin1String("center")) posH += "<wp:align>center</wp:align>";
    else if (hpos == QLatin1String("right")) posH += "<wp:align>right</wp:align>";
    else if (hpos == QLatin1String("left") && !o.has(frame, "svg:x") && !turned.has) posH += "<wp:align>left</wp:align>";
    else if (hpos == QLatin1String("inside")) posH += "<wp:align>inside</wp:align>";
    else if (hpos == QLatin1String("outside")) posH += "<wp:align>outside</wp:align>";
    else posH += "<wp:posOffset>" + num(offset("svg:x")) + "</wp:posOffset>";
    posH += "</wp:positionH>";
    QByteArray posV = "<wp:positionV relativeFrom=\"" + QByteArray(relV(vrel)) + "\">";
    if (vpos == QLatin1String("middle")) posV += "<wp:align>center</wp:align>";
    else if (vpos == QLatin1String("bottom")) posV += "<wp:align>bottom</wp:align>";
    else if (vpos == QLatin1String("top") && !o.has(frame, "svg:y") && !turned.has) posV += "<wp:align>top</wp:align>";
    else posV += "<wp:posOffset>" + num(offset("svg:y")) + "</wp:posOffset>";
    posV += "</wp:positionV>";
    const QString wrap = g("style:wrap");
    QByteArray wrapXml;
    bool behind = g("style:run-through") == QLatin1String("background");
    if (wrap == QLatin1String("none")) wrapXml = "<wp:wrapTopAndBottom/>";
    else if (wrap == QLatin1String("left")) wrapXml = "<wp:wrapSquare wrapText=\"left\"/>";
    else if (wrap == QLatin1String("right")) wrapXml = "<wp:wrapSquare wrapText=\"right\"/>";
    else if (wrap == QLatin1String("parallel") || wrap == QLatin1String("dynamic")) wrapXml = "<wp:wrapSquare wrapText=\"bothSides\"/>";
    else if (wrap == QLatin1String("biggest")) wrapXml = "<wp:wrapSquare wrapText=\"largest\"/>";
    else wrapXml = "<wp:wrapNone/>";
    // A tight wrap's outline: the frame's contour polygon (its points in a view box over the frame), read as shares of the frame and bounded.
    if (g("style:wrap-contour") == QLatin1String("true") && wrapXml.startsWith("<wp:wrapSquare")) {
        if (const int poly = o.child(frame, "draw:contour-polygon"); poly >= 0) {
            const QStringList box = o.at(poly, "svg:viewBox").split(QRegularExpression(QStringLiteral("[\\s,]+")), Qt::SkipEmptyParts);
            const double minX = box.size() == 4 ? box[0].toDouble() : 0, minY = box.size() == 4 ? box[1].toDouble() : 0, w0 = box.size() == 4 ? box[2].toDouble() : 0, h0 = box.size() == 4 ? box[3].toDouble() : 0;
            QVector<QPointF> points;
            if (w0 > 0 && h0 > 0)
                for (const QString &pair : o.at(poly, "draw:points").split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                    const QStringList xy = pair.split(QLatin1Char(','));
                    if (xy.size() == 2 && points.size() < jp::kMostWrapPoints) points.push_back(QPointF((xy[0].toDouble() - minX) / w0, (xy[1].toDouble() - minY) / h0));
                }
            const QByteArray outline = jp::office::wml::wrapPolygonXml(jp::boundedWrapOutline(points));
            if (!outline.isEmpty()) {
                const QByteArray side = wrapXml.mid(wrapXml.indexOf("wrapText=\"") + 10);
                wrapXml = "<wp:wrapTight wrapText=\"" + side.left(side.indexOf('"')) + "\">" + outline + "</wp:wrapTight>";
            }
        }
    }
    auto margin = [&](const char *side) {
        bool ok = false;
        QString v = g((QStringLiteral("fo:margin-") + QLatin1String(side)).toLatin1().constData());
        if (v.isEmpty()) v = g("fo:margin");
        const qint64 e = lengthToEmu(v, &ok);
        return ok ? std::clamp<qint64>(e, 0, qint64(jp::kMostWrapDistance * 12700)) : 0;
    };
    int z = o.at(frame, "draw:z-index").toInt();
    if (!o.has(frame, "draw:z-index")) {
        // (A member of a group has none of its own, section 19.231: it is above what is below it in the group, and the group has the one order number.)
        const wml::XmlTree &tr = o.tree();
        const int up = tr.parent(frame);
        if (up >= 0 && o.is(up, "draw:g") && o.has(up, "draw:z-index")) {
            int index = 0;
            for (int c = tr.firstChild(up); c >= 0 && c != frame; c = tr.next(c))
                if (o.nameOf(c).startsWith(QLatin1String("draw:"))) ++index;
            z = o.at(up, "draw:z-index").toInt() + std::min(index, 1000);
        }
    }
    return "<w:drawing><wp:anchor distT=\"" + num(margin("top")) + "\" distB=\"" + num(margin("bottom")) + "\" distL=\"" + num(margin("left")) + "\" distR=\"" + num(margin("right")) +
           "\" simplePos=\"0\" relativeHeight=\"" + num(251658240 + std::max(0, std::min(z, 100000))) + "\" behindDoc=\"" + (behind ? "1" : "0") +
           "\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"><wp:simplePos x=\"0\" y=\"0\"/>" + posH + posV + "<wp:extent cx=\"" + num(cx) + "\" cy=\"" + num(cy) +
           "\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/>" + wrapXml + docPr + "<wp:cNvGraphicFramePr/>" + graphic + "</wp:anchor></w:drawing>";
}

// The preset of the drawing format that a drawn shape with no words is: the one named by `draw:type="ooxml-..."` (as other programs write it), the few of the other program's own names that
// have an equal, and a plain rectangle or ellipse; empty for any other.
static QString presetOfOdfShape(const Odf &o, int shape)
{
    if (o.is(shape, "draw:rect")) return QStringLiteral("rect");
    if (o.is(shape, "draw:ellipse")) return QStringLiteral("ellipse");
    if (o.is(shape, "draw:line")) return QStringLiteral("line");
    if (!o.is(shape, "draw:custom-shape")) return QString();
    const int g = o.child(shape, "draw:enhanced-geometry");
    if (g < 0) return QString();
    const QString type = o.at(g, "draw:type");
    static const QHash<QString, QString> own = {{QStringLiteral("rectangle"), QStringLiteral("rect")},
                                                {QStringLiteral("round-rectangle"), QStringLiteral("roundRect")},
                                                {QStringLiteral("ellipse"), QStringLiteral("ellipse")},
                                                {QStringLiteral("diamond"), QStringLiteral("diamond")},
                                                {QStringLiteral("isosceles-triangle"), QStringLiteral("triangle")},
                                                {QStringLiteral("right-triangle"), QStringLiteral("rtTriangle")},
                                                {QStringLiteral("parallelogram"), QStringLiteral("parallelogram")},
                                                {QStringLiteral("trapezoid"), QStringLiteral("trapezoid")},
                                                {QStringLiteral("hexagon"), QStringLiteral("hexagon")},
                                                {QStringLiteral("octagon"), QStringLiteral("octagon")},
                                                {QStringLiteral("cross"), QStringLiteral("plus")}};
    if (type.startsWith(QLatin1String("ooxml-"))) {
        const QString name = type.mid(6);
        static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9]{1,40}$"));
        return plain.match(name).hasMatch() ? name : QString();
    }
    return own.value(type);
}

namespace {

// An ODF path (svg:d) as the steps of a freeform's path, each number times `scale`: M, L, H, V, C, S, Q, T, and Z in both cases (relative ones from where the pen is), with the pairs of numbers
// that follow a command as repeats of it (after a move, lines). A number that is not a finite number, or an arc, gives up the whole path.
bool svgPathSteps(const QString &d, double scale, QByteArray *out)
{
    const QChar *p = d.constData(), *end = p + d.size();
    auto skip = [&] {
        while (p < end && (p->isSpace() || *p == QLatin1Char(',')) ) ++p;
    };
    auto number = [&](double *v) {
        skip();
        const QChar *q = p;
        if (q < end && (*q == QLatin1Char('+') || *q == QLatin1Char('-'))) ++q;
        int digits = 0;
        while (q < end && q->isDigit()) ++q, ++digits;
        if (q < end && *q == QLatin1Char('.')) {
            ++q;
            while (q < end && q->isDigit()) ++q, ++digits;
        }
        if (!digits) return false;
        if (q < end && (*q == QLatin1Char('e') || *q == QLatin1Char('E'))) {
            const QChar *r = q + 1;
            if (r < end && (*r == QLatin1Char('+') || *r == QLatin1Char('-'))) ++r;
            if (r < end && r->isDigit()) {
                while (r < end && r->isDigit()) ++r;
                q = r;
            }
        }
        bool ok = false;
        const double x = QString(p, int(q - p)).toDouble(&ok);
        if (!ok || !std::isfinite(x) || std::fabs(x) > 1e9) return false;
        *v = x;
        p = q;
        return true;
    };
    auto pt = [&](double x, double y) {
        return "<a:pt x=\"" + QByteArray::number(qint64(std::llround(x * scale))) + "\" y=\"" + QByteArray::number(qint64(std::llround(y * scale))) + "\"/>";
    };
    double x = 0, y = 0, sx = 0, sy = 0, cx2 = 0, cy2 = 0;   // the pen, the start of the piece, and the last control point
    QChar command, last;
    bool started = false;
    out->clear();
    for (;;) {
        skip();
        if (p >= end) break;
        if (p->isLetter()) {
            command = *p++;
            started = true;
        } else if (!started || command == QLatin1Char('Z') || command == QLatin1Char('z')) {
            return false;   // (numbers with no command to take them)
        } else if (command == QLatin1Char('M')) {
            command = QLatin1Char('L');
        } else if (command == QLatin1Char('m')) {
            command = QLatin1Char('l');
        }
        const bool rel = command.isLower();
        const char c = char(command.toUpper().toLatin1());
        double n[6];
        auto read = [&](int count) {
            for (int i = 0; i < count; ++i)
                if (!number(&n[i])) return false;
            return true;
        };
        const double ox = rel ? x : 0, oy = rel ? y : 0;
        bool curve = false;
        switch (c) {
        case 'M':
            if (!read(2)) return false;
            x = sx = ox + n[0];
            y = sy = oy + n[1];
            *out += "<a:moveTo>" + pt(x, y) + "</a:moveTo>";
            break;
        case 'L':
            if (!read(2)) return false;
            x = ox + n[0];
            y = oy + n[1];
            *out += "<a:lnTo>" + pt(x, y) + "</a:lnTo>";
            break;
        case 'H':
            if (!read(1)) return false;
            x = ox + n[0];
            *out += "<a:lnTo>" + pt(x, y) + "</a:lnTo>";
            break;
        case 'V':
            if (!read(1)) return false;
            y = oy + n[0];
            *out += "<a:lnTo>" + pt(x, y) + "</a:lnTo>";
            break;
        case 'C':
            if (!read(6)) return false;
            *out += "<a:cubicBezTo>" + pt(ox + n[0], oy + n[1]) + pt(ox + n[2], oy + n[3]) + pt(ox + n[4], oy + n[5]) + "</a:cubicBezTo>";
            cx2 = ox + n[2];
            cy2 = oy + n[3];
            x = ox + n[4];
            y = oy + n[5];
            curve = true;
            break;
        case 'S': {
            if (!read(4)) return false;
            // (the first control point is the last one turned about the pen, when the step before was a curve)
            const bool after = last == QLatin1Char('C') || last == QLatin1Char('S');
            const double c1x = after ? 2 * x - cx2 : x, c1y = after ? 2 * y - cy2 : y;
            *out += "<a:cubicBezTo>" + pt(c1x, c1y) + pt(ox + n[0], oy + n[1]) + pt(ox + n[2], oy + n[3]) + "</a:cubicBezTo>";
            cx2 = ox + n[0];
            cy2 = oy + n[1];
            x = ox + n[2];
            y = oy + n[3];
            curve = true;
            break;
        }
        case 'Q':
        case 'T': {
            double qx, qy;
            if (c == 'Q') {
                if (!read(4)) return false;
                qx = ox + n[0];
                qy = oy + n[1];
                n[0] = n[2];
                n[1] = n[3];
            } else {
                if (!read(2)) return false;
                const bool after = last == QLatin1Char('Q') || last == QLatin1Char('T');
                qx = after ? 2 * x - cx2 : x;
                qy = after ? 2 * y - cy2 : y;
            }
            const double ex = ox + n[0], ey = oy + n[1];
            // (a quadratic curve as the cubic with the same shape)
            *out += "<a:cubicBezTo>" + pt(x + 2.0 / 3 * (qx - x), y + 2.0 / 3 * (qy - y)) + pt(ex + 2.0 / 3 * (qx - ex), ey + 2.0 / 3 * (qy - ey)) + pt(ex, ey) + "</a:cubicBezTo>";
            cx2 = qx;
            cy2 = qy;
            x = ex;
            y = ey;
            break;
        }
        case 'Z':
            *out += "<a:close/>";
            x = sx;
            y = sy;
            break;
        default:
            return false;   // (an arc, or a letter that is no command)
        }
        (void)curve;
        last = QChar(c);
        if (out->size() > (1 << 24)) return false;
    }
    return true;
}

} // namespace

QByteArray Reader::formulaMarkup(const Odf &o, int frame)
{
    if (m_flat) return QByteArray();
    const int object = o.child(frame, "draw:object");
    if (object < 0) return QByteArray();
    QString path = o.at(object, "xlink:href").trimmed();
    if (path.startsWith(QLatin1String("./"))) path.remove(0, 2);
    while (path.endsWith(QLatin1Char('/'))) path.chop(1);
    if (path.isEmpty() || path.contains(QLatin1String("..")) || path.contains(QLatin1Char(':')) || path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('#')) || path.contains(QLatin1Char('\\')))
        return QByteArray();
    const QString part = QStringLiteral("/") + path + QStringLiteral("/content.xml");
    // (only a document that is a formula is looked at: a chart goes on its way, unread)
    if (!isFormulaPart(part)) return QByteArray();
    const qint64 size = m_pkg.partSize(part);
    auto tooMany = [&](qint64 bytes) { return m_formulaCount >= kMostMathObjects || m_formulaBytes + bytes > kMostMathObjectBytes; };
    // (the count and the bytes are looked at before the document is inflated, and what is found is kept for the frames that name it again)
    if (tooMany(size)) {
        left(QCoreApplication::translate("odt", "equations past the %1 a document may have, or the size they may come to together (kept as their pictures)").arg(kMostMathObjects));
        return QByteArray();
    }
    auto known = m_formulaOfPart.find(part);
    if (known == m_formulaOfPart.end()) {
        QByteArray markup;
        if (size > 0 && size <= mathml::kMostBytes) {
            ++mathObjectTestHooks().objectReads;
            markup = mathObjectToOmml(m_pkg.part(part));
        }
        known = m_formulaOfPart.insert(part, markup);
    }
    if (known.value().isEmpty()) return QByteArray();
    ++m_formulaCount;
    m_formulaBytes += size;
    return known.value();
}

bool Reader::isFormulaPart(const QString &part)
{
    const auto known = m_formulaPart.constFind(part);
    if (known != m_formulaPart.constEnd()) return known.value();
    const bool math = isMathObjectDocument(peekPart(m_pkg, part));
    m_formulaPart.insert(part, math);
    return math;
}

QByteArray Reader::objectRun(const Odf &o, int frame, qint64 cx, qint64 cy, int image)
{
    if (m_flat) return QByteArray();
    const wml::XmlTree &t = o.tree();
    int object = -1;
    for (int c = t.firstChild(frame); c >= 0 && object < 0; c = t.next(c))
        if (o.is(c, "draw:object") || o.is(c, "draw:object-ole")) object = c;
    if (object < 0) return QByteArray();
    const bool binary = o.is(object, "draw:object-ole");
    const QString href = o.at(object, "xlink:href");
    if (href.isEmpty()) return QByteArray();
    if (!m_objects) m_objects = std::make_unique<ole::OdfObjectReader>(ole::odfSourceOfPackage(m_pkg));
    ole::EmbeddedObject kept;
    // (the count and the bytes are looked at before any part is inflated, and a part many frames name is read once)
    const ole::OdfObjectReader::Result result = m_objects->read(href, binary, cx, cy, QByteArray(), m_objectBudget, &kept);
    if (result == ole::OdfObjectReader::Result::PastLimit) {
        if (!m_objectsPastLimit) left(QCoreApplication::translate("odt", "embedded objects past the %1 a document may have, or the size they may come to together (kept as their pictures)").arg(ole::limits().objects));
        m_objectsPastLimit = true;
        return QByteArray();
    }
    if (result != ole::OdfObjectReader::Result::Kept) return QByteArray();
    const QString key = m_owner + QLatin1Char('|') + (binary ? QStringLiteral("b|") : QStringLiteral("f|")) + ole::OdfObjectReader::pathOf(href).toLower();
    QString rid = m_objectRel.value(key);
    if (rid.isEmpty()) {
        if (m_objectCount >= kMaxMadeParts) return QByteArray();
        const QString name = QStringLiteral("/word/embeddings/oleObject%1.bin").arg(++m_objectCount);
        m_out.addDefault(QStringLiteral("bin"), QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject"));
        m_out.addPart(name, kept.partBytes, QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject"));
        rid = m_out.addRelationship(m_owner, QString::fromLatin1(kRelBase) + QStringLiteral("oleObject"), name);
        m_objectRel.insert(key, rid);
    }
    bool previewLinked = false;
    QString pictureRid = image >= 0 ? imageRelationship(o, image, &previewLinked) : QString();
    if (previewLinked) pictureRid.clear();
    const double w = double(cx) / 12700.0, h = double(cy) / 12700.0;
    const int id = nextDocPrId();
    QByteArray xml = "<w:object xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                     "xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:jo=\"urn:jeffoffice:names:extension:1.0\" w:dxaOrig=\"" + num(qint64(std::llround(w * 20))) + "\" w:dyaOrig=\"" +
                     num(qint64(std::llround(h * 20))) + "\"><v:shape id=\"_x0000_i" + num(1024 + id) + "\" type=\"#_x0000_t75\" style=\"width:" + QByteArray::number(w, 'f', 2) + "pt;height:" +
                     QByteArray::number(h, 'f', 2) + "pt\" stroked=\"f\" o:ole=\"\">";
    if (!pictureRid.isEmpty()) xml += "<v:imagedata r:id=\"" + esc(pictureRid) + "\" o:title=\"\"/>";
    // (an object of ours has its program ID; any other is marked with the form the file held it in and its media type, which a program ID is not for)
    xml += "</v:shape><o:OLEObject Type=\"Embed\"";
    if (!kept.progId.isEmpty()) xml += " ProgID=\"" + esc(kept.progId) + "\"";
    if (kept.odfForm != ole::OdfForm::None) xml += " jo:odf=\"" + esc(ole::odfFormName(kept.odfForm)) + "\" jo:mediaType=\"" + esc(kept.mediaType) + "\"";
    xml += " ShapeID=\"_x0000_i" + num(1024 + id) + "\" DrawAspect=\"Content\" ObjectID=\"_" + num(1000000000 + id) +
           "\" r:id=\"" + esc(rid) + "\"/></w:object>";
    return xml;
}

QByteArray Reader::drawing(const Odf &o, int frame, ParaCtx *pc, bool *ok)
{
    *ok = false;
    const wml::XmlTree &t = o.tree();
    // (A shape that is not a frame counts against what one document may hold.)
    if (!o.is(frame, "draw:frame") && ++m_shapesRead > kMaxMadeParts) {
        if (m_shapesRead == kMaxMadeParts + 1) left(QCoreApplication::translate("odt", "drawing shapes past the %1 a document may have").arg(kMaxMadeParts));
        return QByteArray();
    }
    bool wOk = false, hOk = false;
    qint64 cx = lengthToEmu(o.at(frame, "svg:width"), &wOk), cy = lengthToEmu(o.at(frame, "svg:height"), &hOk);
    if (!hOk) cy = lengthToEmu(o.at(frame, "fo:min-height"), &hOk);
    // (A text box says its height as its own minimum.)
    if (!hOk)
        for (int c = t.firstChild(frame); c >= 0 && !hOk; c = t.next(c))
            if (o.is(c, "draw:text-box")) cy = lengthToEmu(o.at(c, "fo:min-height"), &hOk);
    bool lineUp = false;   // a line that runs from its lower end to its upper end
    if (o.is(frame, "draw:line")) {
        // (a line is its two ends: its box is the one they span, and it is mirrored when it rises)
        const qint64 ex1 = lineEndEmu(o, frame, "svg:x1"), ey1 = lineEndEmu(o, frame, "svg:y1"), ex2 = lineEndEmu(o, frame, "svg:x2"), ey2 = lineEndEmu(o, frame, "svg:y2");
        cx = std::abs(ex2 - ex1);
        cy = std::abs(ey2 - ey1);
        wOk = hOk = true;
        lineUp = (ex2 - ex1 > 0 && ey2 - ey1 < 0) || (ex2 - ex1 < 0 && ey2 - ey1 > 0);
    }
    double rel = 0;
    if (!wOk && percentOf(o.at(frame, "style:rel-width"), &rel)) {
        cx = qint64(m_pageTextWidth * 635.0 * rel / 100.0);
        wOk = true;
    }
    // (A size is at least a point and at most the width of a poster.)
    cx = std::max<qint64>(12700, std::min<qint64>(cx, qint64(12700) * 3000));
    cy = std::max<qint64>(12700, std::min<qint64>(cy, qint64(12700) * 3000));
    int image = -1, box = -1;
    QString shapePrst;
    for (int c = t.firstChild(frame); c >= 0; c = t.next(c)) {
        if (o.is(c, "draw:image") && image < 0) image = c;
        else if (o.is(c, "draw:text-box") && box < 0) box = c;
        else if ((o.is(c, "draw:object") || o.is(c, "draw:object-ole")) && image < 0) {
            const int preview = o.child(c, "draw:image");
            if (preview >= 0) image = preview;
        }
    }
    if (box < 0 && o.is(frame, "draw:frame"))
        if (const QByteArray object = objectRun(o, frame, cx, cy, image); !object.isEmpty()) {
            *ok = true;
            return object;
        }
    if (image < 0 && box < 0 && !o.is(frame, "draw:frame") && !o.is(frame, "draw:path")) {
        // A shape that holds text is a text box of its own shape.
        for (int c = t.firstChild(frame); c >= 0; c = t.next(c))
            if (o.is(c, "text:p") || o.is(c, "text:h") || o.is(c, "text:list")) {
                box = frame;
                break;
            }
        if (box < 0) {
            shapePrst = presetOfOdfShape(o, frame);
            if (shapePrst.isEmpty()) {
                left(QCoreApplication::translate("odt", "drawing shapes"));
                return QByteArray();
            }
        }
    }
    const int id = nextDocPrId();
    if (box < 0 && shapePrst.isEmpty())
        for (int c = t.firstChild(frame); c >= 0; c = t.next(c))
            if (o.is(c, "draw:object")) {
                const QString rid = chartRelationship(o, c);
                if (rid.isEmpty()) break;
                const QByteArray graphic = "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" +
                                           rid.toUtf8() + "\"/></a:graphicData></a:graphic>";
                *ok = true;
                return anchorXml(o, frame, QString(), cx, cy, graphic, id);
            }
    if (!shapePrst.isEmpty()) {
        // A shape with no words: its preset, fill, and line, as a shape of the file format.
        const Props &sp = resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name"));
        auto sg = [&](const char *k) { return sp.value(QStringLiteral("gr:") + QLatin1String(k)); };
        QByteArray fill = "<a:noFill/>";
        if (sg("draw:fill") == QLatin1String("solid") && !colorHex(sg("draw:fill-color")).isEmpty()) fill = solidFillWithOpacity(colorHex(sg("draw:fill-color")).toLatin1(), sg("draw:opacity"));
        else if (sg("draw:fill") == QLatin1String("bitmap"))
            if (const QByteArray picture = pictureFillXml(sp); !picture.isEmpty()) fill = picture;
        QByteArray line = "<a:ln><a:noFill/></a:ln>";
        auto joAttr = [&](const char *name) { return ourAttr(o, frame, name); };
        static const QRegularExpression plainWord(QStringLiteral("^[A-Za-z0-9]{1,24}$"));
        auto word = [&](const QString &v) { return plainWord.match(v).hasMatch() ? v.toLatin1() : QByteArray(); };
        if (!sg("draw:stroke").isEmpty() && sg("draw:stroke") != QLatin1String("none")) {
            const QString c = colorHex(sg("svg:stroke-color"));
            bool okw = false;
            const qint64 w = lengthToEmu(sg("svg:stroke-width"), &okw);
            QByteArray ends;
            QByteArray dashXml;
            if (const QByteArray dash = word(joAttr("dash")); !dash.isEmpty()) dashXml = "<a:prstDash val=\"" + dash + "\"/>";
            // (The line ends are the standard's marker styles, by name; those of files we wrote before are in attributes of ours, which are still read.)
            auto endKind = [&](const char *marker, const char *own) {
                if (const QByteArray old = word(joAttr(own)); !old.isEmpty()) return old;
                const QString name = sg(marker).trimmed().toLower();
                if (name.isEmpty()) return QByteArray();
                if (name.contains(QLatin1String("stealth")) || name.contains(QLatin1String("concave"))) return QByteArray("stealth");
                if (name.contains(QLatin1String("diamond")) || name.contains(QLatin1String("square"))) return QByteArray("diamond");
                if (name.contains(QLatin1String("oval")) || name.contains(QLatin1String("circle"))) return QByteArray("oval");
                if (name.contains(QLatin1String("open")) || name.contains(QLatin1String("line arrow"))) return QByteArray("arrow");
                return QByteArray("triangle");
            };
            if (const QByteArray head = endKind("draw:marker-start", "head-end"); !head.isEmpty()) ends += "<a:headEnd type=\"" + head + "\"/>";
            if (const QByteArray tail = endKind("draw:marker-end", "tail-end"); !tail.isEmpty()) ends += "<a:tailEnd type=\"" + tail + "\"/>";
            line = strokeLineXml(c.isEmpty() ? QByteArray("000000") : c.toLatin1(), okw && w > 0 ? std::min<qint64>(w, 1270000) : 9525, sg("svg:stroke-linecap"), sg("draw:stroke-linejoin"), sg("svg:stroke-opacity"), word(joAttr("cmpd")), dashXml, ends);
        }
        // The turn, the flips, and the adjustments.
        QByteArray xfrmAttrs;
        Turn shapeTurn = turnOf(o, frame, cx, cy);
        if (!shapeTurn.has)
            if (const double turn = joAttr("rotation").toDouble(); turn > 0 && turn < 360) shapeTurn.degrees = turn;
        if (lineUp) shapeTurn.flipV = !shapeTurn.flipV;
        xfrmAttrs += xfrmTurnAttrs(shapeTurn);
        QByteArray adjust = "<a:avLst/>";
        if (const int geom = o.child(frame, "draw:enhanced-geometry"); geom >= 0) {
            if (o.at(geom, "draw:mirror-horizontal") == QLatin1String("true") && !xfrmAttrs.contains("flipH")) xfrmAttrs += " flipH=\"1\"";
            if (o.at(geom, "draw:mirror-vertical") == QLatin1String("true") && !xfrmAttrs.contains("flipV")) xfrmAttrs += " flipV=\"1\"";
            const QStringList values = o.at(geom, "draw:modifiers").simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (!values.isEmpty() && values.size() <= 16) {
                QByteArray gds;
                bool all = true;
                for (qsizetype i = 0; i < values.size(); ++i) {
                    bool okv = false;
                    const qint64 v = values[i].toLongLong(&okv);
                    all = all && okv;
                    if (okv) gds += "<a:gd name=\"" + (values.size() == 1 ? QByteArray("adj") : "adj" + QByteArray::number(i + 1)) + "\" fmla=\"val " + num(v) + "\"/>";
                }
                if (all) adjust = "<a:avLst>" + gds + "</a:avLst>";
            }
        }
        const QByteArray graphic = "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm" + xfrmAttrs + "><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" +
                                   num(cx) + "\" cy=\"" + num(cy) + "\"/></a:xfrm><a:prstGeom prst=\"" + shapePrst.toLatin1() + "\">" + adjust + "</a:prstGeom>" + fill + line +
                                   "</wps:spPr><wps:bodyPr rot=\"0\" vert=\"horz\" wrap=\"square\" anchor=\"ctr\"><a:noAutofit/></wps:bodyPr></wps:wsp></a:graphicData></a:graphic>";
        *ok = true;
        return anchorXml(o, frame, QString(), cx, cy, graphic, id);
    }
    if (image < 0 && box < 0 && o.is(frame, "draw:path")) {
        // A path (an icon): its own numbers become the freeform's path, with the fill and the line of its style.
        const QStringList view = o.at(frame, "svg:viewBox").split(QRegularExpression(QStringLiteral("[\\s,]+")), Qt::SkipEmptyParts);
        const double vw = view.size() == 4 ? view[2].toDouble() : 0, vh = view.size() == 4 ? view[3].toDouble() : 0;
        const QString d = o.at(frame, "svg:d");
        if (!(vw > 0 && vh > 0 && std::isfinite(vw) && std::isfinite(vh) && vw < 1e9 && vh < 1e9) || d.isEmpty() || d.size() > (1 << 22)) {
            left(QCoreApplication::translate("odt", "drawing shapes"));
            return QByteArray();
        }
        // (a small box keeps three decimals; the numbers stay under what the format holds)
        const double scale = std::max(1.0, std::min(1000.0, std::floor(1e9 / std::max(vw, vh))));
        QByteArray steps;
        if (!svgPathSteps(d, scale, &steps) || steps.isEmpty()) {
            left(QCoreApplication::translate("odt", "drawing shapes"));
            return QByteArray();
        }
        const Props &gp = resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name"));
        auto g = [&](const char *k) { return gp.value(QStringLiteral("gr:") + QLatin1String(k)); };
        QByteArray fill = "<a:noFill/>";
        if (g("draw:fill") == QLatin1String("solid") && !colorHex(g("draw:fill-color")).isEmpty()) fill = solidFillWithOpacity(colorHex(g("draw:fill-color")).toLatin1(), g("draw:opacity"));
        else if (g("draw:fill") == QLatin1String("bitmap"))
            if (const QByteArray picture = pictureFillXml(gp); !picture.isEmpty()) fill = picture;
        QByteArray line = "<a:ln><a:noFill/></a:ln>";
        if (!g("draw:stroke").isEmpty() && g("draw:stroke") != QLatin1String("none")) {
            bool wOk = false;
            const qint64 w = std::max<qint64>(1, lengthToEmu(g("svg:stroke-width"), &wOk));
            const QString hex = colorHex(g("svg:stroke-color"));
            line = "<a:ln w=\"" + num(wOk ? w : 12700) + "\"" + (g("svg:stroke-linecap") == QLatin1String("round") ? " cap=\"rnd\"" : "") + "><a:solidFill><a:srgbClr val=\"" + (hex.isEmpty() ? QByteArray("000000") : hex.toLatin1()) +
                   "\"/></a:solidFill>" + (g("draw:stroke-linejoin") == QLatin1String("round") ? "<a:round/>" : "") + "</a:ln>";
        }
        const qint64 pw = std::llround(vw * scale), ph = std::llround(vh * scale);
        const QByteArray graphic = "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" +
                                   num(cx) + "\" cy=\"" + num(cy) + "\"/></a:xfrm><a:custGeom><a:avLst/><a:gdLst/><a:ahLst/><a:cxnLst/><a:rect l=\"0\" t=\"0\" r=\"r\" b=\"b\"/><a:pathLst><a:path w=\"" + num(pw) +
                                   "\" h=\"" + num(ph) + "\">" + steps + "</a:path></a:pathLst></a:custGeom>" + fill + line +
                                   "</wps:spPr><wps:bodyPr rot=\"0\" vert=\"horz\" wrap=\"square\" anchor=\"ctr\" anchorCtr=\"0\"><a:noAutofit/></wps:bodyPr></wps:wsp></a:graphicData></a:graphic>";
        *ok = true;
        return anchorXml(o, frame, QString(), cx, cy, graphic, id);
    }
    if (image >= 0) {
        bool linkedImage = false;
        const QString rid = imageRelationship(o, image, &linkedImage);
        if (rid.isEmpty()) return QByteArray();
        // The picture's shape, border, and effects: as the writer kept them (in an attribute of ours: only the elements of a picture's look, none longer than a bounded size), else the border the
        // style gives.
        QByteArray look = "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>";
        {
            const Props &gp = resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name"));
            // (The attribute is in a namespace of ours the reader has no prefix for: it is known by its own name.)
            const QString kept = gp.value(QStringLiteral("gr:picture-look"));
            bool used = false;
            if (!kept.isEmpty() && kept.size() <= 32768) {
                static const QStringList allowed = {QStringLiteral("prstGeom"), QStringLiteral("ln"), QStringLiteral("effectLst"), QStringLiteral("scene3d"), QStringLiteral("sp3d")};
                wml::XmlTree lt;
                if (lt.parse("<x xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">" + kept.toUtf8() + "</x>", nullptr)) {
                    QByteArray out;
                    bool geometry = false, good = true;
                    int count = 0;
                    for (int k = lt.firstChild(lt.root()); k >= 0 && good; k = lt.next(k)) {
                        good = allowed.contains(QString::fromUtf8(lt.localName(k))) && ++count <= 5;
                        geometry = geometry || lt.localName(k) == "prstGeom";
                        out += lt.raw(k);
                    }
                    if (good && count > 0) {
                        look = (geometry ? QByteArray() : look) + out;
                        used = true;
                    }
                }
            }
            if (!used && gp.value(QStringLiteral("gr:draw:stroke")) == QLatin1String("solid")) {
                bool okw = false;
                const qint64 w = lengthToEmu(gp.value(QStringLiteral("gr:svg:stroke-width")), &okw);
                const QString c = colorHex(gp.value(QStringLiteral("gr:svg:stroke-color")));
                look += "<a:ln w=\"" + num(okw && w > 0 ? std::min<qint64>(w, 1270000) : 9525) + "\"><a:solidFill><a:srgbClr val=\"" + (c.isEmpty() ? QByteArray("000000") : c.toLatin1()) + "\"/></a:solidFill></a:ln>";
            }
        }
        Turn pictureTurn = turnOf(o, frame, cx, cy);
        mirrorOfPicture(resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name")).value(QStringLiteral("gr:style:mirror")), &pictureTurn);
        // The part cut off: fo:clip="rect(top, right, bottom, left)", lengths of the whole picture at the scale it is shown at, so the frame is the whole picture less the cuts.
        QByteArray srcRect;
        {
            static const QRegularExpression clipRect(QStringLiteral("^\\s*rect\\s*\\(\\s*([^,\\s)]+)[\\s,]+([^,\\s)]+)[\\s,]+([^,\\s)]+)[\\s,]+([^,\\s)]+)\\s*\\)\\s*$"));
            const QString clipText = resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name")).value(QStringLiteral("gr:fo:clip"));
            const QRegularExpressionMatch m = clipText.size() <= 200 ? clipRect.match(clipText) : QRegularExpressionMatch();
            if (m.hasMatch() && cx > 0 && cy > 0) {
                qint64 cut[4] = {0, 0, 0, 0};   // top, right, bottom, left
                for (int i = 0; i < 4; ++i) {
                    bool okLength = false;
                    const qint64 v = lengthToEmu(m.captured(i + 1), &okLength);
                    if (okLength) cut[i] = std::clamp<qint64>(v, -(qint64(1) << 40), qint64(1) << 40);
                }
                const double w0 = double(cx) + cut[1] + cut[3], h0 = double(cy) + cut[0] + cut[2];   // (a cut below nothing is room round the picture)
                auto thousandths = [](double v) { return qint64(std::llround(std::clamp(v, -1.0, 0.95) * 100000.0)); };
                if ((cut[0] || cut[1] || cut[2] || cut[3]) && w0 > 0 && h0 > 0)
                    srcRect = "<a:srcRect l=\"" + num(thousandths(cut[3] / w0)) + "\" t=\"" + num(thousandths(cut[0] / h0)) + "\" r=\"" + num(thousandths(cut[1] / w0)) + "\" b=\"" +
                              num(thousandths(cut[2] / h0)) + "\"/>";
            }
        }
        const QByteArray graphic = "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr><pic:cNvPr id=\"" + num(id) +
                                   "\" name=\"Picture " + num(id) + "\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:" + QByteArray(linkedImage ? "link" : "embed") + "=\"" + rid.toLatin1() +
                                   "\"/>" + srcRect + "<a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm" + xfrmTurnAttrs(pictureTurn) + "><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + num(cx) + "\" cy=\"" + num(cy) +
                                   "\"/></a:xfrm>" + look + "</pic:spPr></pic:pic></a:graphicData></a:graphic>";
        *ok = true;
        return anchorXml(o, frame, QString(), cx, cy, graphic, id);
    }
    if (box >= 0) {
        if (pc->depth >= kMaxNesting) return QByteArray();
        QVector<Block> blocks;
        convertBlocks(o, box, &blocks, pc->depth + 1);
        const QByteArray content = bodyBlocksXml(blocks, true);
        const Props &gp = resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name"));
        auto g = [&](const char *k) { return gp.value(QStringLiteral("gr:") + QLatin1String(k)); };
        // The padding (the room between the box and its text), the fill, and the line the style gives it.
        auto pad = [&](const char *side) {
            QString v = g((QStringLiteral("fo:padding-") + QLatin1String(side)).toLatin1().constData());
            if (v.isEmpty()) v = g("fo:padding");
            bool okp = false;
            const qint64 e = lengthToEmu(v, &okp);
            return okp ? std::max<qint64>(0, e) : qint64(0);
        };
        QByteArray fill = "<a:noFill/>";
        if (g("draw:fill") == QLatin1String("solid") && !colorHex(g("draw:fill-color")).isEmpty()) fill = solidFillWithOpacity(colorHex(g("draw:fill-color")).toLatin1(), g("draw:opacity"));
        else if (g("draw:fill") == QLatin1String("bitmap"))
            if (const QByteArray picture = pictureFillXml(gp); !picture.isEmpty()) fill = picture;
        QByteArray line = "<a:ln><a:noFill/></a:ln>";
        const QString border = g("fo:border");
        if (!border.isEmpty() && border != QLatin1String("none")) line = "<a:ln w=\"6350\"><a:solidFill><a:srgbClr val=\"000000\"/></a:solidFill></a:ln>";
        else if (!g("draw:stroke").isEmpty() && g("draw:stroke") != QLatin1String("none")) {
            const QString c = colorHex(g("svg:stroke-color"));
            bool okw = false;
            const qint64 w = lengthToEmu(g("svg:stroke-width"), &okw);
            line = strokeLineXml(c.isEmpty() ? QByteArray("000000") : c.toLatin1(), okw && w > 0 ? std::min<qint64>(w, 1270000) : 9525, g("svg:stroke-linecap"), g("draw:stroke-linejoin"), g("svg:stroke-opacity"), QByteArray(), QByteArray(), QByteArray());
        }
        // (the shape's style may say the direction in its paragraph properties, where other programs put it, when its graphic properties do not)
        const bool inGraphic = !g("style:writing-mode").isEmpty() || !g("loext:writing-mode").isEmpty();
        const QString modeKey = inGraphic ? QStringLiteral("gr:") : QStringLiteral("para:");
        const TextDirection boxDirection = textDirectionFromOdf(gp.value(modeKey + QStringLiteral("style:writing-mode")), gp.value(modeKey + QStringLiteral("loext:writing-mode")));
        // How the words sit: up and down, and what the box does with words that don't fit (shrinks them, grows, or neither), and the columns.
        const QString anchorOf = g("draw:textarea-vertical-align");
        QByteArray fitXml = "<a:noAutofit/>";
        if (g("style:shrink-to-fit") == QLatin1String("true")) fitXml = "<a:normAutofit/>";
        else if (g("draw:auto-grow-height") == QLatin1String("true")) fitXml = "<a:spAutoFit/>";
        QByteArray columnAttrs;
        const int columns = std::max(1, std::min(office::kMaxBodyColumns, gp.value(QStringLiteral("gr:columns:count")).toInt()));
        if (columns > 1) {
            bool okGap = false;
            const qint64 gap = lengthToEmu(gp.value(QStringLiteral("gr:columns:gap")), &okGap);
            columnAttrs = " numCol=\"" + num(columns) + "\" spcCol=\"" + num(okGap ? std::max<qint64>(0, gap) : 0) + "\"";
        }
        const QByteArray graphic = "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm" + xfrmTurnAttrs(turnOf(o, frame, cx, cy)) + "><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" +
                                   num(cx) + "\" cy=\"" + num(cy) + "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>" + fill + line +
                                   "</wps:spPr><wps:txbx><w:txbxContent>" + content + "</w:txbxContent></wps:txbx><wps:bodyPr rot=\"0\" vert=\"" + QByteArray(textDirectionVert(boxDirection)) + "\" wrap=\"" + (g("fo:wrap-option") == QLatin1String("no-wrap") ? "none" : "square") + "\" lIns=\"" + num(pad("left")) + "\" tIns=\"" + num(pad("top")) +
                                   "\" rIns=\"" + num(pad("right")) + "\" bIns=\"" + num(pad("bottom")) + "\" anchor=\"" + (anchorOf == QLatin1String("middle") ? "ctr" : anchorOf == QLatin1String("bottom") ? "b" : "t") + "\"" + columnAttrs +
                                   ">" + fitXml + "</wps:bodyPr></wps:wsp></a:graphicData></a:graphic>";
        *ok = true;
        return anchorXml(o, frame, QString(), cx, cy, graphic, id);
    }
    left(QCoreApplication::translate("odt", "objects such as formulas and charts"));
    return QByteArray();
}

// ---- what a line of text holds

void Reader::inlineContent(const Odf &o, int parent, ParaCtx *pc, const RunFmt &fmt, int depth)
{
    const wml::XmlTree &t = o.tree();
    if (depth > kMaxNesting * 3) return;
    int prev = -1;
    for (int c = t.firstChild(parent);; c = t.next(c)) {
        addText(pc, t.textAfter(parent, prev), fmt);
        if (c < 0 || !budget()) break;
        inlineElement(o, c, pc, fmt, depth);
        prev = c;
    }
}

namespace {

QString bookmarkNameOf(const QString &n)
{
    return n.left(255);
}

}

void Reader::inlineElement(const Odf &o, int n, ParaCtx *pc, const RunFmt &fmt, int depth)
{
    const wml::XmlTree &t = o.tree();
    if (o.is(n, "text:span")) {
        RunFmt f = fmt;
        const QString name = o.at(n, "text:style-name");
        if (!name.isEmpty()) {
            QString named;
            const Props &own = ownProps(QStringLiteral("text"), name, &named);
            for (auto it = own.constBegin(); it != own.constEnd(); ++it) f.direct.insert(it.key(), it.value());
            if (!named.isEmpty()) f.rStyle = styleId(QStringLiteral("text"), named);
        }
        // A symbol of ours (jo:sym: its code, jo:sym-font: its font) is that symbol, not the letter it was written as for other programs.
        if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0 && !t.attr(n, "sym", jo).isEmpty()) {
            bool ok = false;
            const uint code = t.attr(n, "sym", jo).toUInt(&ok, 16);
            if (ok && symbolCodeFits(code)) {
                const QString font = t.attr(n, "sym-font", jo);
                addRun(pc, "<w:sym" + (font.isEmpty() ? QByteArray() : " w:font=\"" + esc(font) + "\"") + " w:char=\"" + QByteArray::number(code, 16).toUpper().rightJustified(4, '0') + "\"/>", f);
                pc->lastSpace = false;
                return;
            }
        }
        // A column break of ours (kept where it stood, the format having one only as a property of a paragraph).
        if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0 && t.attr(n, "column-break", jo) == QLatin1String("true")) {
            addRun(pc, "<w:br w:type=\"column\"/>", f);
            pc->lastSpace = true;
            return;
        }
        // A check box of ours (jo:checkbox: checked or unchecked; the sign inside is what other programs show) is the older form's check box, not a sign.
        if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0 && (t.attr(n, "checkbox", jo) == QLatin1String("checked") || t.attr(n, "checkbox", jo) == QLatin1String("unchecked"))) {
            const bool on = t.attr(n, "checkbox", jo) == QLatin1String("checked");
            addRun(pc, QByteArray("<w:fldChar w:fldCharType=\"begin\"><w:ffData><w:enabled/><w:checkBox><w:sizeAuto/><w:default w:val=\"") + (on ? "1" : "0") + "\"/></w:checkBox></w:ffData></w:fldChar>", f);
            addRun(pc, "<w:instrText xml:space=\"preserve\"> FORMCHECKBOX </w:instrText>", f);
            addRun(pc, "<w:fldChar w:fldCharType=\"separate\"/>", f);
            addRun(pc, "<w:fldChar w:fldCharType=\"end\"/>", f);
            pc->lastSpace = false;
            return;
        }
        inlineContent(o, n, pc, f, depth + 1);
    } else if (o.is(n, "text:s")) addSpaces(pc, o.at(n, "text:c"), fmt);
    else if (o.is(n, "text:tab")) {
        addRun(pc, "<w:tab/>", fmt);
        pc->lastSpace = true;
    } else if (o.is(n, "text:line-break") && ourAttr(o, n, "column-break") == QLatin1String("true")) {
        // (A column break of ours is said as a line break, which is what other programs show.)
        addRun(pc, "<w:br w:type=\"column\"/>", fmt);
        pc->lastSpace = true;
    } else if (o.is(n, "text:line-break")) {
        // (A break that clears the wrapping of a drawing beside it says so in our attribute: left, right, or all.)
        QByteArray clear;
        if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0) {
            const QString how = t.attr(n, "clear", jo);
            if (how == QLatin1String("left") || how == QLatin1String("right") || how == QLatin1String("all") || how == QLatin1String("none")) clear = " w:clear=\"" + how.toLatin1() + "\"";
        }
        addRun(pc, "<w:br" + clear + "/>", fmt);
        pc->lastSpace = true;
    } else if (o.is(n, "text:soft-page-break")) {
    } else if (o.is(n, "text:a")) {
        RunFmt f = fmt;
        const QString name = o.at(n, "text:style-name");
        if (!name.isEmpty() && style(QStringLiteral("text"), name)) {
            QString named;
            const Props &own = ownProps(QStringLiteral("text"), name, &named);
            for (auto it = own.constBegin(); it != own.constEnd(); ++it) f.direct.insert(it.key(), it.value());
            if (!named.isEmpty()) f.rStyle = styleId(QStringLiteral("text"), named);
        }
        const QString href = o.at(n, "xlink:href");
        const QByteArray saved = pc->runs;
        pc->runs.clear();
        ++pc->linkDepth;
        inlineContent(o, n, pc, f, depth + 1);
        --pc->linkDepth;
        const QByteArray inner = pc->runs;
        pc->runs = saved;
        if (href.isEmpty() || inner.isEmpty()) pc->runs += inner;
        else if (href.startsWith(QLatin1Char('#'))) pc->runs += "<w:hyperlink w:anchor=\"" + esc(bookmarkNameOf(href.mid(1))) + "\" w:history=\"1\">" + inner + "</w:hyperlink>";
        else {
            const QString key = m_owner + QLatin1Char('|') + href;
            QString rid = m_linkRel.value(key);
            if (rid.isEmpty() && m_linkRel.size() < kMaxMadeParts * 5) {
                rid = m_out.addRelationship(m_owner, QString::fromLatin1(kRelBase) + QStringLiteral("hyperlink"), href, true);
                m_linkRel.insert(key, rid);
            }
            pc->runs += rid.isEmpty() ? inner : "<w:hyperlink r:id=\"" + rid.toLatin1() + "\" w:history=\"1\">" + inner + "</w:hyperlink>";
        }
    } else if (o.is(n, "text:bookmark") || o.is(n, "text:bookmark-start") || o.is(n, "text:bookmark-end") || o.is(n, "text:reference-mark") || o.is(n, "text:reference-mark-start") ||
               o.is(n, "text:reference-mark-end")) {
        const QString name = bookmarkNameOf(o.at(n, "text:name"));
        if (name.isEmpty()) return;
        // The pair of hidden bookmarks that the file keeps for what the Page Number gallery put in: a content control that names the gallery, as it was.
        if (name.startsWith(QLatin1String("_JOPageNumbers_"))) {
            static const QHash<QString, QByteArray> galleries = {{QStringLiteral("Top"), "Page Numbers (Top of Page)"}, {QStringLiteral("Bottom"), "Page Numbers (Bottom of Page)"},
                                                                 {QStringLiteral("Margins"), "Page Numbers (Margins)"}, {QStringLiteral("Position"), "Page Numbers (Current Position)"}};
            const auto g = galleries.constFind(name.section(QLatin1Char('_'), 2, 2));
            if (g == galleries.constEnd() || o.is(n, "text:bookmark")) return;
            if (o.is(n, "text:bookmark-end")) {
                if (m_galleryOpen.remove(name)) pc->runs += "</w:sdtContent></w:sdt>";
            } else if (!m_galleryOpen.contains(name) && m_galleryOpen.size() < 16) {
                // (Only a start that has its end among the same paragraph's contents: a control left open would break the paragraph.)
                bool closes = false;
                for (int sib = o.tree().next(n); sib >= 0 && !closes; sib = o.tree().next(sib)) closes = o.is(sib, "text:bookmark-end") && bookmarkNameOf(o.at(sib, "text:name")) == name;
                if (!closes) return;
                m_galleryOpen.insert(name);
                pc->runs += "<w:sdt><w:sdtPr><w:docPartObj><w:docPartGallery w:val=\"" + g.value() + "\"/><w:docPartUnique/></w:docPartObj></w:sdtPr><w:sdtContent>";
            }
            return;
        }
        auto idOf = [&](bool create) {
            const auto it = m_bookmarkIds.constFind(name);
            if (it != m_bookmarkIds.constEnd()) return it.value();
            if (!create) return -1;
            const int id = ++m_bookmarkId;
            m_bookmarkIds.insert(name, id);
            return id;
        };
        const bool point = o.is(n, "text:bookmark") || o.is(n, "text:reference-mark");
        const bool end = o.is(n, "text:bookmark-end") || o.is(n, "text:reference-mark-end");
        if (end) {
            const int id = idOf(false);
            if (id >= 0) pc->runs += "<w:bookmarkEnd w:id=\"" + num(id) + "\"/>";
        } else {
            if (m_bookmarkId >= kMaxMadeParts * 10) return;
            // (A name written twice is made one place: the first stands.)
            if (m_bookmarkIds.contains(name) && !m_bookmarkOpen.contains(name) && m_bookmarkDone.contains(name)) return;
            const int id = idOf(true);
            pc->runs += "<w:bookmarkStart w:id=\"" + num(id) + "\" w:name=\"" + esc(name) + "\"/>";
            m_bookmarkDone.insert(name);
            if (point) pc->runs += "<w:bookmarkEnd w:id=\"" + num(id) + "\"/>";
            else m_bookmarkOpen.insert(name);
        }
    } else if (o.is(n, "draw:frame")) {
        bool ok = false;
        if (m_tableFrames.contains({&o, n})) {
            // (a frame that held one table set at a place: the table is made before the paragraph)
        } else if (const QByteArray math = formulaMarkup(o, n); !math.isEmpty()) {
            pc->runs += math;
        } else {
            const QByteArray d = drawing(o, n, pc, &ok);
            if (!d.isEmpty()) addRun(pc, d, fmt);
        }
        pc->lastSpace = false;
    } else if (o.is(n, "draw:a")) {
        inlineContent(o, n, pc, fmt, depth + 1);
    } else if (o.is(n, "text:note")) {
        pc->runs += noteReference(o, n, pc, fmt);
        pc->lastSpace = false;
    } else if (o.is(n, "office:annotation")) {
        pc->runs += commentXml(o, n, pc);
    } else if (o.is(n, "office:annotation-end")) {
        const QString name = o.at(n, "office:name");
        const auto it = m_commentOpen.find(name);
        if (it != m_commentOpen.end()) {
            pc->runs += "<w:commentRangeEnd w:id=\"" + num(it.value()) + "\"/><w:r><w:commentReference w:id=\"" + num(it.value()) + "\"/></w:r>";
            m_commentOpen.erase(it);
        }
    } else if (o.is(n, "text:page-number")) {
        const QString sel = o.at(n, "text:select-page");
        if (sel.isEmpty() || sel == QLatin1String("current")) addField(pc, QStringLiteral("PAGE"), t.text(n), fmt);
        else addText(pc, t.text(n), fmt);
    } else if (o.is(n, "text:page-count")) addField(pc, QStringLiteral("NUMPAGES"), t.text(n), fmt);
    else if (o.is(n, "text:expression") && !o.at(n, "text:formula").isEmpty()) {
        // A formula: the cell names are written A1 (a file may write them [.A1:.B3] or <A1:B3>), and the field's own words are the result.
        QString formula = o.at(n, "text:formula");
        for (const char *prefix : {"of:=", "ooow:=", "oooc:=", "ooow:", "oooc:", "of:", "="})
            if (formula.startsWith(QLatin1String(prefix))) {
                formula = formula.mid(int(qstrlen(prefix)));
                break;
            }
        formula.remove(QLatin1String("[.")).remove(QLatin1String(":.")).remove(QLatin1Char('[')).remove(QLatin1Char(']')).remove(QLatin1Char('<')).remove(QLatin1Char('>'));
        formula = formula.trimmed();
        const QString picture = t.attrAny(n, "number-picture");
        if (formula.isEmpty()) addText(pc, t.text(n), fmt);
        else addField(pc, QStringLiteral("= ") + formula + (picture.isEmpty() ? QString() : QStringLiteral(" \\# \"") + picture + QLatin1Char('"')), t.text(n), fmt);
    }
    else if (o.is(n, "text:word-count")) addField(pc, QStringLiteral("NUMWORDS"), t.text(n), fmt);
    else if (o.is(n, "text:character-count")) addField(pc, QStringLiteral("NUMCHARS"), t.text(n), fmt);
    else if (o.is(n, "text:title")) addField(pc, QStringLiteral("TITLE"), t.text(n), fmt);
    else if (o.is(n, "text:subject")) addField(pc, QStringLiteral("SUBJECT"), t.text(n), fmt);
    else if (o.is(n, "text:author-name") || o.is(n, "text:initial-creator")) addField(pc, QStringLiteral("AUTHOR"), t.text(n), fmt);
    else if (o.is(n, "text:file-name")) addField(pc, QStringLiteral("FILENAME"), t.text(n), fmt);
    else if (o.is(n, "text:database-display") && !o.at(n, "text:column-name").isEmpty()) addField(pc, QStringLiteral("MERGEFIELD %1").arg(quoteFieldArgument(o.at(n, "text:column-name"))), t.text(n), fmt);
    else if (o.is(n, "text:bookmark-ref") || o.is(n, "text:reference-ref")) {
        const QString name = bookmarkNameOf(o.at(n, "text:ref-name"));
        const QString format = o.at(n, "text:reference-format");
        QString instr;
        if (format == QLatin1String("page")) instr = QStringLiteral("PAGEREF %1 \\h");
        else if (format == QLatin1String("direction")) instr = QStringLiteral("REF %1 \\p \\h");
        else if (format == QLatin1String("number") || format == QLatin1String("number-no-superior") || format == QLatin1String("number-all-superior")) instr = QStringLiteral("REF %1 \\n \\h");
        else instr = QStringLiteral("REF %1 \\h");
        if (name.isEmpty()) addText(pc, t.text(n), fmt);
        else addField(pc, instr.arg(quoteFieldArgument(name)), t.text(n), fmt);
    } else if (o.is(n, "text:sequence")) {
        const QString name = o.at(n, "text:name");
        const QString refName = o.at(n, "text:ref-name");
        int id = -1;
        if (!refName.isEmpty() && !m_bookmarkIds.contains(refName) && m_bookmarkId < kMaxMadeParts * 10) {
            id = ++m_bookmarkId;
            m_bookmarkIds.insert(refName, id);
            pc->runs += "<w:bookmarkStart w:id=\"" + num(id) + "\" w:name=\"" + esc(refName) + "\"/>";
        }
        if (name.isEmpty()) addText(pc, t.text(n), fmt);
        else addField(pc, QStringLiteral("SEQ %1 \\* ARABIC").arg(quoteFieldArgument(name)), t.text(n), fmt);
        if (id >= 0) pc->runs += "<w:bookmarkEnd w:id=\"" + num(id) + "\"/>";
    } else if (o.is(n, "text:ruby")) {
        const int base = o.child(n, "text:ruby-base");
        if (base >= 0) inlineContent(o, base, pc, fmt, depth + 1);
    } else if (o.is(n, "text:change-start")) {
        const auto it = m_changes.constFind(o.at(n, "text:change-id"));
        if (it != m_changes.constEnd() && it->insertion && pc->insId.isEmpty()) {
            pc->insId = o.at(n, "text:change-id");
            pc->insAt = pc->runs.size();
            pc->insLinkDepth = pc->linkDepth;
        }
        // (A formatting change inside another, or one that starts where another is open, is not kept: the runs have one record each.)
        if (it != m_changes.constEnd() && it->format) {
            m_formatStarted.insert(o.at(n, "text:change-id"));
            if (pc->fmtId.isEmpty() && m_formatChangesKept < kMostFormatChangesKept) {
                pc->fmtId = o.at(n, "text:change-id");
                pc->fmtAt = pc->runs.size();
                ++m_formatOpened;
            } else if (m_formatStartLeftOut < kMostSkippedChangeMarks) {
                ++m_formatStartLeftOut;
            }
        }
    } else if (o.is(n, "text:change-end")) {
        if (!pc->fmtId.isEmpty() && pc->fmtId == o.at(n, "text:change-id")) closeFormatChange(pc);
        if (!pc->insId.isEmpty() && pc->insId == o.at(n, "text:change-id")) {
            closeInsertion(pc);
            m_openInsertion.clear();
        }
    } else if (o.is(n, "text:change")) {
        const QByteArray d = deletionXml(o, o.at(n, "text:change-id"), pc);
        pc->runs += d;
    } else if (o.is(n, "text:ruby-text") || o.is(n, "text:toc-mark") || o.is(n, "text:toc-mark-start") || o.is(n, "text:toc-mark-end") || o.is(n, "text:alphabetical-index-mark") ||
               o.is(n, "text:alphabetical-index-mark-start") || o.is(n, "text:alphabetical-index-mark-end") || o.is(n, "text:user-index-mark") || o.is(n, "text:bibliography-mark") ||
               o.is(n, "text:hidden-paragraph") || o.is(n, "text:hidden-text") ||
               o.is(n, "svg:title") || o.is(n, "svg:desc") || o.is(n, "office:event-listeners") || o.is(n, "text:script") || o.is(n, "text:sequence-decls")) {
        // (A mark with no text of its own, a change's point, or what a person did not ask to be shown.)
    } else if (o.is(n, "draw:g")) {
        inlineContent(o, n, pc, fmt, depth + 1);
    } else if (o.is(n, "draw:enhanced-geometry") || o.is(n, "draw:glue-point") || o.is(n, "draw:equation") || o.is(n, "draw:handle") || o.is(n, "draw:param")) {
    } else if (o.nameOf(n).startsWith(QLatin1String("draw:")) || o.nameOf(n).startsWith(QLatin1String("dr3d:"))) {
        bool ok = false;
        const QByteArray d = o.nameOf(n).startsWith(QLatin1String("dr3d:")) ? QByteArray() : drawing(o, n, pc, &ok);
        if (!d.isEmpty()) {
            addRun(pc, d, fmt);
            pc->lastSpace = false;
        } else if (o.nameOf(n).startsWith(QLatin1String("dr3d:"))) left(QCoreApplication::translate("odt", "drawing shapes"));
    } else {
        // Anything else (a field with its text, a meta, a text input) holds text that is kept.
        inlineContent(o, n, pc, fmt, depth + 1);
    }
}

void Reader::closeInsertion(ParaCtx *pc)
{
    if (pc->insId.isEmpty()) return;
    const Change c = m_changes.value(pc->insId);
    if (pc->linkDepth == pc->insLinkDepth && pc->insAt <= pc->runs.size() && pc->runs.size() > pc->insAt) {
        QString date = c.date.left(19);
        if (!date.isEmpty()) date += QLatin1Char('Z');
        const QByteArray open = "<w:ins w:id=\"" + num(++m_revisionId) + "\" w:author=\"" + esc(c.author.isEmpty() ? QStringLiteral("Author") : c.author) + "\"" + (date.isEmpty() ? QByteArray() : " w:date=\"" + esc(date) + "\"") + ">";
        pc->runs.insert(pc->insAt, open);
        pc->runs += "</w:ins>";
    }
    pc->insId.clear();
}

// The earlier look of a formatting change: the properties of the automatic text style the extension names, on the paragraph's own automatic ones (the runs of the paragraph hold those as their own,
// so the earlier look is made as they are); empty where the file names none, or names a style it does not have.
QByteArray Reader::earlierLookXml(const QString &styleName, const ParaCtx *pc)
{
    if (styleName.isEmpty() || styleName.size() > kMaxStyleNameLength || !style(QStringLiteral("text"), styleName)) return QByteArray();
    Props merged = pc->base ? *pc->base : Props();
    QString named;
    const Props &own = ownProps(QStringLiteral("text"), styleName, &named);
    for (auto it = own.constBegin(); it != own.constEnd(); ++it) merged.insert(it.key(), it.value());
    return "<w:rPr>" + rPrXml(merged, named.isEmpty() ? QString() : styleId(QStringLiteral("text"), named)) + "</w:rPr>";
}

// The end of a region of a formatting change: each run since its start gets the record (w:rPrChange, last among the run's properties), with the same Id. Where the file names the earlier look
// the record holds it; where it does not, the record holds a copy of the run's own properties and says (jol:unknown) that the look was not kept. A region that covers anything but plain runs (a
// link, a picture, a mark of another change), or that would take the records past kMostFormatRecordBytes, is not kept; it stays counted for the note about what was left out.
void Reader::closeFormatChange(ParaCtx *pc)
{
    const Change c = m_changes.value(pc->fmtId);
    pc->fmtId.clear();
    if (pc->fmtAt < 0 || pc->fmtAt >= pc->runs.size()) return;
    const QByteArray seg = pc->runs.mid(pc->fmtAt);
    if (seg.contains("<w:drawing") || seg.contains("<w:pict") || seg.contains("<w:object")) return;
    QString date = c.date.left(19);
    if (!date.isEmpty()) date += QLatin1Char('Z');
    const QByteArray known = earlierLookXml(c.styleName, pc);
    const QByteArray start = "<w:rPrChange w:id=\"" + num(m_revisionId + 1) + "\" w:author=\"" + esc(c.author.isEmpty() ? QStringLiteral("Author") : c.author) + "\"" +
                             (date.isEmpty() ? QByteArray() : " w:date=\"" + esc(date) + "\"") + (known.isEmpty() ? QByteArray(" ") + wml::kOldLookUnknownAttribute + "=\"1\"" : QByteArray()) + ">";
    static const QByteArray kRun = "<w:r>", kRunEnd = "</w:r>", kProps = "<w:r><w:rPr>", kPropsEnd = "</w:rPr>", kEnd = "</w:rPrChange>";
    QByteArray out;
    out.reserve(seg.size() * 2);
    qint64 added = 0;
    for (qsizetype at = 0; at < seg.size();) {
        if (seg.mid(at, kRun.size()) != kRun) return;
        const qsizetype end = seg.indexOf(kRunEnd, at);
        if (end < 0) return;
        QByteArray run = seg.mid(at, end - at);
        QByteArray record;
        qsizetype close = -1;
        if (run.startsWith(kProps)) {
            close = run.indexOf(kPropsEnd);
            if (close < 0) return;
        }
        // (A run that names no properties is the earlier look's copy, empty.)
        record = start + (known.isEmpty() ? "<w:rPr>" + (close >= 0 ? run.mid(kProps.size(), close - kProps.size()) : QByteArray()) + "</w:rPr>" : known) + kEnd;
        added += record.size();
        if (m_formatRecordBytes + added > kMostFormatRecordBytes) return;
        if (close >= 0) run.insert(close, record);
        else run.insert(kRun.size(), "<w:rPr>" + record + "</w:rPr>");
        out += run + kRunEnd;
        at = end + kRunEnd.size();
    }
    m_formatRecordBytes += added;
    ++m_revisionId;
    ++m_formatChangesKept;
    pc->runs.truncate(pc->fmtAt);
    pc->runs += out;
}

QByteArray Reader::deletionXml(const Odf &o, const QString &id, ParaCtx *pc)
{
    const auto it = m_changes.constFind(id);
    if (it == m_changes.constEnd() || !it->deletion || pc->depth > kMaxNesting) return QByteArray();
    const wml::XmlTree &t = o.tree();
    const int del = o.child(it->node, "text:deletion");
    if (del < 0) return QByteArray();
    QByteArray runs;
    bool first = true;
    for (int c = t.firstChild(del); c >= 0; c = t.next(c)) {
        if (!o.is(c, "text:p") && !o.is(c, "text:h")) continue;
        ParaCtx inner;
        inner.depth = pc->depth + 1;
        inner.inNote = true;   // (a note or comment in deleted text is not kept)
        QString named, listStyle;
        inner.base = &ownProps(QStringLiteral("paragraph"), o.at(c, "text:style-name"), &named);
        if (!first) inner.runs += "<w:r><w:br/></w:r>";
        inlineContent(o, c, &inner, RunFmt(), 0);
        runs += inner.runs;
        first = false;
    }
    if (runs.isEmpty()) return QByteArray();
    // (The text of a deleted run is w:delText.)
    runs.replace("<w:t ", "<w:delText ").replace("<w:t>", "<w:delText>").replace("</w:t>", "</w:delText>");
    runs.replace("<w:instrText ", "<w:delInstrText ").replace("<w:instrText>", "<w:delInstrText>").replace("</w:instrText>", "</w:delInstrText>");
    QString date = it->date.left(19);
    if (!date.isEmpty()) date += QLatin1Char('Z');
    return "<w:del w:id=\"" + num(++m_revisionId) + "\" w:author=\"" + esc(it->author.isEmpty() ? QStringLiteral("Author") : it->author) + "\"" + (date.isEmpty() ? QByteArray() : " w:date=\"" + esc(date) + "\"") + ">" + runs + "</w:del>";
}

void Reader::collectChanges(const Odf &o)
{
    const wml::XmlTree &t = o.tree();
    for (int i = 0; i < t.count(); ++i) {
        if (!o.is(i, "text:changed-region")) continue;
        Change c;
        c.node = i;
        bool formatChange = false;
        for (int k = t.firstChild(i); k >= 0; k = t.next(k)) {
            c.insertion = c.insertion || o.is(k, "text:insertion");
            c.deletion = c.deletion || o.is(k, "text:deletion");
            formatChange = formatChange || o.is(k, "text:format-change");
            if (o.is(k, "text:format-change")) {
                c.format = true;
                c.styleName = o.at(k, "loext:style-name");
            }
            const int info = o.child(k, "office:change-info");
            if (info >= 0) {
                const int a = o.child(info, "dc:creator"), d = o.child(info, "dc:date");
                if (a >= 0) c.author = t.text(a);
                if (d >= 0) c.date = t.text(d);
            }
        }
        if (formatChange && m_formatChangeMarks < kMostSkippedChangeMarks) ++m_formatChangeMarks;
        // (An Id that two regions share names the first.)
        if (m_changes.size() < kMaxMadeParts * 5 && !m_changes.contains(o.at(i, "text:id"))) m_changes.insert(o.at(i, "text:id"), c);
    }
}

QByteArray Reader::commentXml(const Odf &o, int annotation, ParaCtx *pc)
{
    if (pc->inNote || m_commentCount >= kMaxMadeParts) return QByteArray();
    const wml::XmlTree &t = o.tree();
    const int id = m_commentCount++;
    QByteArray body;
    QString author, date, initials;
    for (int c = t.firstChild(annotation); c >= 0; c = t.next(c)) {
        if (o.is(c, "dc:creator")) author = t.text(c);
        else if (o.is(c, "dc:date")) date = t.text(c);
        else if (o.is(c, "meta:creator-initials")) initials = t.text(c);
    }
    // (the comment's place in the links is taken with its id, before its body is read: an annotation inside this one takes the next id and place)
    if (m_commentThreads && m_commentLinks.size() <= size_t(id)) m_commentLinks.resize(size_t(id) + 1);
    const QString oldOwner = m_owner;
    m_owner = QStringLiteral("/word/comments.xml");
    QVector<Block> blocks;
    const int bodyNode = annotation;
    // The paragraphs of the comment are the text:p and text:list children of the annotation.
    convertBlocks(o, bodyNode, &blocks, kMaxNesting - 4);
    m_owner = oldOwner;
    body = bodyBlocksXml(blocks, true);
    const QString name = o.at(annotation, "office:name");
    if (m_commentThreads) {
        // (a conversation's comments name each other by the id of their last paragraph: the paragraph is given one)
        m_commentLinks[size_t(id)] = odfthread::Link{name.left(odfthread::kMaxNameChars), o.at(annotation, "loext:parent-name"), odfthread::isResolved(o.at(annotation, "loext:resolved"))};
        qsizetype at = body.lastIndexOf("<w:p>");
        at = std::max(at, body.lastIndexOf("<w:p "));
        const QByteArray paraId = " xmlns:w14=\"" + QByteArray(kW14) + "\" w14:paraId=\"" + commentParaId(id) + "\"";
        if (at >= 0) body.insert(at + 4, paraId);
        else body += "<w:p" + paraId + "/>";   // (a comment with no words has a paragraph all the same: the replies and the mark name it)
    }
    if (date.size() >= 19) date = date.left(19) + QLatin1Char('Z');
    m_commentsBody += "<w:comment w:id=\"" + num(id) + "\" w:author=\"" + esc(author.isEmpty() ? QStringLiteral("Author") : author) + "\"" + (date.isEmpty() ? QByteArray() : " w:date=\"" + esc(date) + "\"") +
                      (initials.isEmpty() ? QByteArray() : " w:initials=\"" + esc(initials) + "\"") + ">" + body + "</w:comment>";
    if (!name.isEmpty() && m_annotationEnds.contains(name)) {
        m_commentOpen.insert(name, id);
        return "<w:commentRangeStart w:id=\"" + num(id) + "\"/>";
    }
    return "<w:commentRangeStart w:id=\"" + num(id) + "\"/><w:commentRangeEnd w:id=\"" + num(id) + "\"/><w:r><w:commentReference w:id=\"" + num(id) + "\"/></w:r>";
}

QByteArray Reader::noteReference(const Odf &o, int note, ParaCtx *pc, const RunFmt &fmt)
{
    Q_UNUSED(fmt);
    const wml::XmlTree &t = o.tree();
    if (pc->inNote) return QByteArray();
    const bool endnote = o.at(note, "text:note-class") == QLatin1String("endnote");
    int &count = endnote ? m_endnoteCount : m_footnoteCount;
    if (m_footnoteCount + m_endnoteCount >= kMaxMadeParts) return QByteArray();
    const int id = ++count;
    const int body = o.child(note, "text:note-body");
    QVector<Block> blocks;
    const QString oldOwner = m_owner;
    m_owner = endnote ? QStringLiteral("/word/endnotes.xml") : QStringLiteral("/word/footnotes.xml");
    if (body >= 0) {
        m_inNote = true;
        convertBlocks(o, body, &blocks, kMaxNesting - 4);
        m_inNote = false;
    }
    m_owner = oldOwner;
    const QByteArray ref = endnote ? "<w:r><w:rPr><w:rStyle w:val=\"EndnoteReference\"/></w:rPr><w:endnoteRef/></w:r>" : "<w:r><w:rPr><w:rStyle w:val=\"FootnoteReference\"/></w:rPr><w:footnoteRef/></w:r>";
    if (blocks.isEmpty() || !blocks.first().para) {
        Block b;
        b.para = true;
        blocks.prepend(b);
    }
    // (A note that begins with a drop cap has its number in the paragraph after the dropped letters.)
    Block &lead = blocks.size() > 1 && blocks.first().pPr.contains("w:dropCap=\"drop\"") ? blocks[1] : blocks.first();
    // (A citation with a label of its own shows that text, not a number: the reference says the mark follows, and the note begins with it.)
    const int citation = o.child(note, "text:note-citation");
    const QString label = citation >= 0 ? o.at(citation, "text:label").left(16) : QString();
    const QByteArray character = endnote ? "<w:rPr><w:rStyle w:val=\"EndnoteReference\"/></w:rPr>" : "<w:rPr><w:rStyle w:val=\"FootnoteReference\"/></w:rPr>";
    // (The blank after the number is made when the text does not begin with a tab of its own: a note whose number is followed by a tab has that tab, not a blank and a tab.)
    static const QRegularExpression startsWithTab(QStringLiteral("^<w:r>(?:<w:rPr>(?:(?!</w:rPr>).){0,2000}</w:rPr>)?<w:tab/>"));
    const bool tabFirst = startsWithTab.match(QString::fromLatin1(lead.content.left(2100))).hasMatch();
    lead.content = (label.isEmpty() ? ref : "<w:r>" + character + "<w:t xml:space=\"preserve\">" + esc(label, false) + "</w:t></w:r>") + (tabFirst ? QByteArray() : QByteArray("<w:r><w:t xml:space=\"preserve\"> </w:t></w:r>")) + lead.content;
    const QByteArray tag = endnote ? "w:endnote" : "w:footnote";
    (endnote ? m_endnotesBody : m_footnotesBody) += "<" + tag + " w:id=\"" + num(id) + "\">" + bodyBlocksXml(blocks, true) + "</" + tag + ">";
    Q_UNUSED(t);
    return QByteArray(endnote ? "<w:r><w:rPr><w:rStyle w:val=\"EndnoteReference\"/></w:rPr><w:endnoteReference w:id=\"" : "<w:r><w:rPr><w:rStyle w:val=\"FootnoteReference\"/></w:rPr><w:footnoteReference w:id=\"") + num(id) +
           (label.isEmpty() ? QByteArray("\"/></w:r>") : "\" w:customMarkFollows=\"1\"/><w:t xml:space=\"preserve\">" + esc(label, false) + "</w:t></w:r>");
}

// ---- blocks

QByteArray Reader::blockXml(const Block &b) const
{
    if (!b.para) return b.xml;
    QByteArray ppr = b.pPr;
    if (!b.sect.isEmpty()) ppr += b.sect;
    return "<w:p>" + (ppr.isEmpty() ? QByteArray() : "<w:pPr>" + ppr + "</w:pPr>") + b.content + "</w:p>";
}

QByteArray Reader::bodyBlocksXml(const QVector<Block> &blocks, bool lastMustBeParagraph) const
{
    QByteArray x;
    bool prevTable = false;
    for (const Block &b : blocks) {
        // (Two tables with no paragraph between them would be one table.)
        if (!b.para && prevTable && !b.joined) x += "<w:p/>";
        x += blockXml(b);
        prevTable = !b.para;
    }
    if (blocks.isEmpty() || (lastMustBeParagraph && prevTable)) x += "<w:p/>";
    return x;
}

void Reader::convertBlocks(const Odf &o, int parent, QVector<Block> *out, int depth, int listLevel, const QString &listStyle, int listNum)
{
    const wml::XmlTree &t = o.tree();
    if (depth > kMaxNesting) {
        left(QCoreApplication::translate("odt", "content nested too deeply"));
        return;
    }
    for (int c = t.firstChild(parent); c >= 0 && !m_cutShort; c = t.next(c)) convertBlock(o, c, out, depth, listLevel, listStyle, listNum);
}

void Reader::convertBlock(const Odf &o, int n, QVector<Block> *out, int depth, int listLevel, const QString &listStyle, int listNum)
{
    if (!o.is(n, "text:p") && !o.is(n, "text:h") && !budget()) return;
    if (o.is(n, "text:p") || o.is(n, "text:h")) convertParagraph(o, n, out, listLevel, listStyle, listNum, false, depth);
    else if (o.is(n, "text:list")) convertList(o, n, out, depth, listLevel, listStyle, listNum);
    else if (o.is(n, "table:table")) convertTable(o, n, out, depth);
    else if (o.is(n, "text:section")) convertSection(o, n, out, depth, listLevel, listStyle, listNum);
    else if (o.is(n, "text:table-of-content") || o.is(n, "text:illustration-index") || o.is(n, "text:alphabetical-index") || o.is(n, "text:table-index") || o.is(n, "text:object-index") ||
             o.is(n, "text:user-index") || o.is(n, "text:bibliography"))
        convertIndex(o, n, out, depth);
    else if (o.is(n, "draw:frame")) {
        // A picture or text box that stands where a paragraph would: it is set in a paragraph of its own.
        ParaCtx pc;
        pc.depth = depth;
        bool ok = false;
        const QByteArray d = drawing(o, n, &pc, &ok);
        if (!d.isEmpty()) {
            Block b;
            b.para = true;
            addRun(&pc, d, RunFmt());
            b.content = pc.runs;
            out->push_back(b);
        }
    } else if (o.is(n, "style:region-left") || o.is(n, "style:region-center") || o.is(n, "style:region-right")) {
        convertBlocks(o, n, out, depth, listLevel, listStyle, listNum);
    } else if (o.is(n, "text:soft-page-break") || o.is(n, "text:tracked-changes") || o.is(n, "text:variable-decls") || o.is(n, "text:sequence-decls") || o.is(n, "text:user-field-decls") ||
               o.is(n, "text:alphabetical-index-auto-mark-file") || o.is(n, "office:forms") || o.is(n, "text:dde-connection-decls") || o.is(n, "table:calculation-settings") || o.is(n, "text:number-lines-config") ||
               o.is(n, "svg:title") || o.is(n, "svg:desc")) {
    } else if (o.is(n, "text:change") || o.is(n, "text:change-start") || o.is(n, "text:change-end")) {
        // (A change mark between blocks is not kept; it is counted, to be said.)
        if (m_blockChangeMarks < kMostSkippedChangeMarks) ++m_blockChangeMarks;
    } else if (o.is(n, "office:annotation") || o.is(n, "office:annotation-end")) {
    } else if (o.is(n, "table:table-header-rows") || o.is(n, "table:table-rows") || o.is(n, "table:table-row-group") || o.is(n, "text:list-item") || o.is(n, "text:list-header")) {
        convertBlocks(o, n, out, depth, listLevel, listStyle, listNum);
    } else if (o.is(n, "draw:g") || o.is(n, "draw:custom-shape") || o.is(n, "draw:rect") || o.is(n, "draw:ellipse") || o.is(n, "draw:line") || o.is(n, "draw:path")) {
        ParaCtx pc;
        pc.depth = depth;
        pc.inNote = m_inNote;
        bool ok = false;
        // (A group is its members, each read as the drawing it is.)
        const QByteArray d = o.is(n, "draw:g") ? QByteArray() : drawing(o, n, &pc, &ok);
        if (o.is(n, "draw:g")) {
            inlineElement(o, n, &pc, RunFmt(), 0);
            if (pc.runs.isEmpty()) left(QCoreApplication::translate("odt", "drawing shapes"));
            else {
                Block b;
                b.para = true;
                b.content = pc.runs;
                out->push_back(b);
            }
        }
        if (!d.isEmpty()) {
            Block b;
            b.para = true;
            addRun(&pc, d, RunFmt());
            b.content = pc.runs;
            out->push_back(b);
        }
    } else if (o.is(n, "draw:enhanced-geometry") || o.is(n, "draw:glue-point") || o.is(n, "draw:equation") || o.is(n, "draw:handle")) {
    } else if (o.nameOf(n).startsWith(QLatin1String("draw:"))) {
        left(QCoreApplication::translate("odt", "drawing shapes"));
    }
}

void Reader::convertSection(const Odf &o, int n, QVector<Block> *out, int depth, int listLevel, const QString &listStyle, int listNum)
{
    const QString name = o.at(n, "text:style-name");
    const Props &sp = resolved(QStringLiteral("section"), name);
    const int count = sp.value(QStringLiteral("sect:count")).toInt();
    const bool main = depth == 0 && listLevel < 0 && m_sectionsOn;
    const SectionState outer = m_sect;
    const bool columns = main && count > 1;
    if (columns) {
        SectionState next = m_sect;
        next.columns = count;
        bool ok = false;
        const qint64 gap = lengthToTwips(sp.value(QStringLiteral("sect:gap")), &ok);
        next.columnGap = ok ? gap : 720;
        next.separator = sp.contains(QStringLiteral("sect:sep"));
        next.colSpec = sp.value(QStringLiteral("sect:cols"));
        next.colBad = sp.contains(QStringLiteral("sect:colsBad"));
        next.continuous = true;
        endSection(out, next);
    }
    convertBlocks(o, n, out, depth, listLevel, listStyle, listNum);
    if (columns) {
        SectionState back = outer;
        back.continuous = true;
        endSection(out, back);
    }
}

void Reader::convertList(const Odf &o, int n, QVector<Block> *out, int depth, int listLevel, const QString &listStyle, int listNum)
{
    const wml::XmlTree &t = o.tree();
    const int level = listLevel + 1;
    if (level >= 9 || depth > kMaxNesting) {
        // Deeper than a list goes: its text is kept at the last level.
        for (int item = t.firstChild(n); item >= 0; item = t.next(item)) convertBlocks(o, item, out, depth + 1, std::min(level, 8), listStyle, listNum);
        return;
    }
    QString style = o.at(n, "text:style-name");
    int num = listNum;
    if (level == 0 || (!style.isEmpty() && style != listStyle)) {
        if (style.isEmpty()) style = listStyle;
        const QString continues = o.at(n, "text:continue-list");
        const bool cont = o.at(n, "text:continue-numbering") == QLatin1String("true") || !continues.isEmpty();
        // (A list that names the list it goes on from goes on from that one, not from the last of its style.)
        const auto named = continues.isEmpty() ? m_listById.constEnd() : m_listById.constFind(continues);
        num = named != m_listById.constEnd() ? named.value() : numberOf(style, !cont);
        const int xmlNs = t.namespaceId("http://www.w3.org/XML/1998/namespace");
        const QString id = xmlNs >= 0 ? t.attr(n, "id", xmlNs) : QString();
        if (!id.isEmpty() && m_listById.size() < kMaxMadeParts) m_listById.insert(id, num);
    } else style = listStyle;
    if (num <= 0) {
        convertBlocks(o, n, out, depth + 1, std::max(listLevel, 0), listStyle, listNum);
        return;
    }
    for (int item = t.firstChild(n); item >= 0; item = t.next(item)) {
        const bool header = o.is(item, "text:list-header");
        if (!header && !o.is(item, "text:list-item")) continue;
        bool first = true;
        int itemNum = num;
        const QString start = o.at(item, "text:start-value");
        if (!header && !start.isEmpty() && m_nums.size() < kMaxMadeParts) {
            // An item that starts the count again: a number of its own that begins there.
            m_nums.push_back(NumUse{m_nums.value(num - 1).listStyle, m_nums.value(num - 1).abstractId, true, level, start.toInt()});
            itemNum = int(m_nums.size());
            m_lastNumOf.insert(m_nums.last().listStyle, itemNum);
            num = itemNum;
        }
        for (int c = t.firstChild(item); c >= 0; c = t.next(c)) {
            if (o.is(c, "text:p") || o.is(c, "text:h")) {
                convertParagraph(o, c, out, level, style, itemNum, first && !header, depth + 1);
                first = false;
            } else convertBlock(o, c, out, depth + 1, level, style, itemNum);
        }
    }
}

void Reader::endSection(QVector<Block> *out, const SectionState &next)
{
    // The section that has been made ends with the last paragraph before; the one that begins is `next`.
    if (out->isEmpty()) {
        m_sect = next;
        return;
    }
    Block &last = out->last();
    const QByteArray sect = "<w:sectPr>" + sectPrXml(m_sect) + "</w:sectPr>";
    if (last.para && last.sect.isEmpty()) last.sect = sect;
    else {
        Block b;
        b.para = true;
        b.sect = sect;
        out->push_back(b);
    }
    m_sect = next;
}

bool Reader::splitDropCap(const Props &pp, const QString &namedStyle, const QByteArray &pStyle, QByteArray *runs, QByteArray *capPPr, QByteArray *capRuns)
{
    const QString linesText = pp.value(QStringLiteral("para:dropcap:lines"));
    if (linesText.isEmpty()) return false;
    bool ok = false;
    const int lines = linesText.trimmed().toInt(&ok);
    if (!ok || lines < 1) return false;   // (none, zero, negative, or not a number: an ordinary paragraph)
    // The first run, when it is plain text: the letters are taken from it.
    constexpr int kFirstRunLook = 6100;   // (bytes: the opening of a run, whose look is at most 2000 characters, whatever its text)
    // (the run's opening is matched within the bound of a run's look; its text is taken up to the run's end, so a long first run has a drop cap as a short one does)
    static const QRegularExpression firstRun(QStringLiteral("^<w:r>(?:<w:rPr>(?:(?!</w:rPr>).){0,2000}</w:rPr>)?<w:t(?: xml:space=\"preserve\")?>"), QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = firstRun.match(QString::fromUtf8(runs->left(kFirstRunLook)));
    if (!m.hasMatch()) return false;
    const qsizetype openLength = QString(m.captured(0)).toUtf8().size();
    const qsizetype textEnd = runs->indexOf("</w:t></w:r>", openLength);
    if (textEnd < 0 || runs->indexOf('<', openLength) != textEnd) return false;
    QString text = QString::fromUtf8(runs->mid(openLength, textEnd - openLength));
    text.replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&amp;"), QLatin1String("&"));
    const QString lengthText = pp.value(QStringLiteral("para:dropcap:length")).trimmed();
    int want = 1;   // (the format's own default is one letter)
    bool word = false;
    if (lengthText == QLatin1String("word")) {
        word = true;
        want = kMostDropCapLetters;
    } else if (!lengthText.isEmpty()) {
        want = lengthText.toInt(&ok);
        if (!ok || want < 1) return false;
    }
    // (the length counts characters as a person sees them: a letter keeps its accents, a pair outside the basic plane is one)
    const int n = dropCapEnd(text, std::min(want, kMostDropCapLetters), word);
    if (n >= text.size() || n < 1) return false;   // (no letters, or a length that takes all the text and leaves nothing to drop beside)
    for (int i = 0; i < n; ++i)
        if (text.at(i).isSpace() || text.at(i).category() == QChar::Other_Control) return false;
    const QString letters = text.left(n);
    // The rest of the first run stays in the paragraph, with the look of the run.
    const int whole = int(textEnd + 12);
    const QByteArray run = runs->left(openLength);
    const int open = std::max<int>(run.lastIndexOf("<w:t>"), run.lastIndexOf("<w:t xml:space"));
    const QByteArray head = run.left(open);
    const QByteArray rest = head + "<w:t xml:space=\"preserve\">" + esc(text.mid(n), false) + "</w:t></w:r>";
    // The look of the letters: the text style the property names (a missing one is none), at the size the lines make.
    // (the size of the first run when it has one; else the paragraph's, through the named style it is based on)
    double size = 11;
    {
        double pt = 0;
        static const QRegularExpression runSize(QStringLiteral("<w:sz w:val=\"(\\d{1,5})\"/>"));
        const auto sz = runSize.match(QString::fromLatin1(run));
        if (sz.hasMatch() && sz.captured(1).toInt() > 0) size = sz.captured(1).toInt() / 2.0;
        else {
            const QString own = pp.value(QStringLiteral("text:fo:font-size"));
            const QString inherited = !own.isEmpty() || namedStyle.isEmpty() ? QString() : resolved(QStringLiteral("paragraph"), namedStyle).value(QStringLiteral("text:fo:font-size"));
            if (lengthToPoints(own.isEmpty() ? inherited : own, &pt) && pt > 0 && pt < 1000) size = pt;
        }
    }
    const int half = std::clamp(int(std::lround(lines * size * 1.745 * 2)), 2, 4000);
    Props look;
    const QString styleName = pp.value(QStringLiteral("para:dropcap:style-name"));
    if (!styleName.isEmpty() && style(QStringLiteral("text"), styleName)) {
        QString named;
        look = ownProps(QStringLiteral("text"), styleName, &named);
    }
    look.insert(QStringLiteral("text:fo:font-size"), QString::number(half / 2.0) + QLatin1String("pt"));
    const QByteArray rPr = rPrXml(look, QString());
    QByteArray frame = "<w:framePr w:dropCap=\"drop\" w:lines=\"" + num(std::min(lines, kMostDropCapLines)) + "\"";
    bool lengthOk = false;
    const qint64 distance = lengthToTwips(pp.value(QStringLiteral("para:dropcap:distance")), &lengthOk);
    if (lengthOk && distance > 0) frame += " w:hSpace=\"" + num(std::min<qint64>(distance, 31680)) + "\"";
    frame += " w:wrap=\"around\" w:vAnchor=\"text\" w:hAnchor=\"text\"/>";
    *capPPr = pStyle + "<w:keepNext/>" + frame + "<w:spacing w:before=\"0\" w:after=\"0\" w:line=\"" + num(std::lround(std::min(lines, kMostDropCapLines) * size * 1.52 * 20)) + "\" w:lineRule=\"exact\"/><w:textAlignment w:val=\"baseline\"/>";
    *capRuns = "<w:r><w:rPr>" + rPr + "</w:rPr><w:t xml:space=\"preserve\">" + esc(letters, false) + "</w:t></w:r>";
    runs->replace(0, whole, rest);
    return true;
}

void Reader::convertParagraph(const Odf &o, int n, QVector<Block> *out, int listLevel, const QString &listStyle, int listNum, bool numbered, int depth)
{
    if (!budget()) return;
    const QString styleName = o.at(n, "text:style-name");
    QString named, listFromStyle, master;
    QByteArray tabs;
    const Props &pp = ownProps(QStringLiteral("paragraph"), styleName, &named, &tabs, &listFromStyle, &master);
    if (named.isEmpty() && !styleName.isEmpty()) {
        // (A style that has no named parent: the ones the paragraph's own parent chain gave it are the whole.)
        const StyleDef *d = style(QStringLiteral("paragraph"), styleName);
        if (d && !d->automatic) named = styleName;
    }
    // The master page of the paragraph's style starts a new page on it.
    if (master.isEmpty() && !named.isEmpty()) {
        const StyleDef *d = style(QStringLiteral("paragraph"), named);
        if (d) master = d->masterPage;
    }
    const bool main = depth == 0 && listLevel < 0 && m_sectionsOn;
    // (The tables of its frames are before the paragraph: the section that a new page style begins is after them, but the page style of the first section is theirs too.)
    const bool firstMaster = main && !master.isEmpty() && out->isEmpty() && !m_sectionStarted;
    if (firstMaster) m_sect.master = master;
    if (depth == 0 && m_sectionsOn) floatingTablesOf(o, n, out, depth);
    if (main && !master.isEmpty() && !firstMaster) {
        SectionState next = m_sect;
        next.master = master;
        next.continuous = false;
        endSection(out, next);
    }
    if (main) m_sectionStarted = true;
    const bool heading = o.is(n, "text:h");
    int outline = 0;
    if (heading) {
        outline = std::max(1, std::min(9, o.at(n, "text:outline-level").isEmpty() ? 1 : o.at(n, "text:outline-level").toInt()));
        const StyleDef *d = named.isEmpty() ? nullptr : style(QStringLiteral("paragraph"), named);
        if (d && d->outlineLevel > 0) outline = 0;   // (its style says it)
    }
    // (the letters of a drop cap on a heading are not a heading)
    bool outlined = heading;
    if (!outlined && !named.isEmpty()) {
        const StyleDef *d = style(QStringLiteral("paragraph"), named);
        outlined = d && d->outlineLevel > 0;
    }
    QByteArray pStyle;
    if (!named.isEmpty()) pStyle = "<w:pStyle w:val=\"" + esc(styleId(QStringLiteral("paragraph"), named)) + "\"/>";
    QByteArray numPr;
    if (numbered && listLevel >= 0 && listNum > 0) numPr = "<w:numPr><w:ilvl w:val=\"" + num(std::min(listLevel, 8)) + "\"/><w:numId w:val=\"" + num(listNum) + "\"/></w:numPr>";
    else if (listLevel >= 0 && !numbered && listNum > 0) numPr = "<w:numPr><w:ilvl w:val=\"" + num(std::min(listLevel, 8)) + "\"/><w:numId w:val=\"0\"/></w:numPr>";
    if (numPr.isEmpty() && listLevel < 0 && listFromStyle == QLatin1String("\x01none")) numPr = "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"0\"/></w:numPr>";
    if (numPr.isEmpty() && heading && m_hasOutline && listFromStyle.isEmpty()) {
        // A heading of an outline whose level is numbered is numbered.
        const int lv = std::max(1, std::min(9, o.at(n, "text:outline-level").isEmpty() ? 1 : o.at(n, "text:outline-level").toInt()));
        const StyleDef *d = named.isEmpty() ? nullptr : style(QStringLiteral("paragraph"), named);
        if (m_outline.level[lv - 1].defined && !m_outline.level[lv - 1].numFmt.isEmpty() && !(d && !d->listStyle.isEmpty())) {
            const int numId = numberOf(QStringLiteral("Outline"), false);
            if (numId > 0) numPr = "<w:numPr><w:ilvl w:val=\"" + num(lv - 1) + "\"/><w:numId w:val=\"" + num(numId) + "\"/></w:numPr>";
        }
    }
    // (Made once for each style and each set of the other things it is made from, as a run's look is: three million paragraphs of a few styles are not worked out one by one.)
    QByteArray ppr;
    {
        constexpr int kMostParagraphLooks = 50000;
        const QByteArray key = QByteArray::number(quintptr(&pp)) + '|' + tabs + '|' + pStyle + '|' + numPr + '|' + QByteArray::number(outline) + (m_pendingPageBreak ? "|b" : "|n");
        const auto cached = m_pPrCache.constFind(key);
        if (cached != m_pPrCache.constEnd()) ppr = cached.value();
        else {
            ppr = pPrXml(pp, tabs, pStyle, numPr, outline, m_pendingPageBreak);
            if (m_pPrCache.size() < kMostParagraphLooks) m_pPrCache.insert(key, ppr);
        }
    }
    // Page breaks that were runs of a paragraph of ours (break-start, break-end), and the one a paragraph took from the paragraph before it (break-carried), are put back where they were.
    // (only ours: the attributes of our own namespace; one that joins its paragraph to the one before is not a heading, a list item, or one with a bookmark or a tracked change, which keep what they are)
    const QString breakStart = pp.value(QStringLiteral("para:jo:break-start")), breakEnd = pp.value(QStringLiteral("para:jo:break-end")), breakCarried = pp.value(QStringLiteral("para:jo:break-carried"));
    m_pendingPageBreak = pp.value(QStringLiteral("para:fo:break-after")) == QLatin1String("page");
    QByteArray markProps;
    {
        // The look of the paragraph mark, when the file keeps it (loext:marker-style-name).
        const QString marker = o.at(n, "loext:marker-style-name");
        if (marker.isEmpty()) {
            // (Made once for each paragraph style, as a run's look is: a copy of the style's properties and the markup made from them for each of three million paragraphs takes most of the time of reading them.)
            const QByteArray key = "mark#" + QByteArray::number(quintptr(&pp));
            auto cached = m_rPrCache.constFind(key);
            if (cached == m_rPrCache.constEnd()) cached = m_rPrCache.insert(key, rPrXml(pp, QString()));
            markProps = cached.value();
        } else {
            Props markBase = pp;
            QString markNamed;
            const Props &own = ownProps(QStringLiteral("text"), marker, &markNamed);
            for (auto it = own.constBegin(); it != own.constEnd(); ++it) markBase.insert(it.key(), it.value());
            markProps = rPrXml(markBase, QString());
        }
    }
    if (!markProps.isEmpty()) ppr += "<w:rPr>" + markProps + "</w:rPr>";
    ParaCtx pc;
    pc.base = &pp;
    pc.depth = depth;
    pc.inNote = m_inNote;
    RunFmt fmt;
    const bool insertionRunsIn = !m_openInsertion.isEmpty();
    if (!m_openInsertion.isEmpty()) {
        pc.insId = m_openInsertion;
        pc.insAt = 0;
        pc.insLinkDepth = 0;
    }
    inlineContent(o, n, &pc, fmt, 0);
    if (!pc.insId.isEmpty()) {
        // An insertion that runs on past this paragraph.
        const QString id = pc.insId;
        closeInsertion(&pc);
        m_openInsertion = id;
    }
    static const QByteArray kPageBreakRun = "<w:r><w:br w:type=\"page\"/></w:r>";
    const bool plain = !heading && listLevel < 0 && numPr.isEmpty() && !insertionRunsIn && m_openInsertion.isEmpty() && !pc.runs.contains("<w:bookmark") && !pc.runs.contains("w:ins")
                       && !pc.runs.contains("w:del") && !pc.runs.contains("w:move");
    // (what the paragraph before ended with is in that paragraph, whatever this one is; a paragraph that was only a break is put back before this one whatever it is, which changes nothing else)
    const bool carriedBreak = m_trailingBreakMade && breakCarried == QLatin1String("true");
    const bool aloneBreak = breakCarried == QLatin1String("alone");
    const bool startsRun = breakStart == QLatin1String("run") || (breakStart == QLatin1String("join") && plain && !out->isEmpty() && out->last().para);
    const bool endsRun = breakEnd == QLatin1String("run");
    m_trailingBreakMade = endsRun;
    if (startsRun || carriedBreak || aloneBreak) ppr.replace("<w:pageBreakBefore/>", "");
    if (aloneBreak) {
        // (the paragraph before this one was only a page break: the file has it as the break this one begins with)
        const int count = std::max(1, std::min(pp.value(QStringLiteral("para:jo:break-alone")).toInt(), 16));
        for (int i = 0; i < count; ++i) {
            Block alone;
            alone.para = true;
            alone.content = kPageBreakRun;
            out->push_back(alone);
        }
    }
    if (breakStart == QLatin1String("join") && startsRun) {
        // (what follows a page break in a paragraph of the document that made this file)
        out->last().content += kPageBreakRun + pc.runs + (endsRun ? kPageBreakRun : QByteArray());
        return;
    }
    // A drop cap: the letters are the paragraph before, set as a frame, as a file of ours holds one.
    if (!startsRun && !carriedBreak && !aloneBreak && !endsRun && listLevel < 0 && numPr.isEmpty()) {
        QByteArray capPPr, capRuns;
        if (splitDropCap(pp, named, outlined ? QByteArray() : pStyle, &pc.runs, &capPPr, &capRuns)) {
            // (a break before the paragraph is the break before its first part, the letters)
            if (ppr.contains("<w:pageBreakBefore/>")) {
                ppr.replace("<w:pageBreakBefore/>", "");
                capPPr.replace("<w:keepNext/>", "<w:keepNext/><w:pageBreakBefore/>");
            }
            Block cap;
            cap.para = true;
            cap.pPr = capPPr;
            cap.content = capRuns;
            out->push_back(cap);
        }
    }
    Block b;
    b.para = true;
    b.pPr = ppr;
    b.content = (startsRun ? kPageBreakRun : QByteArray()) + pc.runs + (endsRun ? kPageBreakRun : QByteArray());
    out->push_back(b);
}

// ---- the table of contents and the other indexes

void Reader::convertIndex(const Odf &o, int n, QVector<Block> *out, int depth)
{
    const wml::XmlTree &t = o.tree();
    const bool toc = o.is(n, "text:table-of-content");
    QByteArray instr;
    if (toc) {
        const int src = o.child(n, "text:table-of-content-source");
        int levels = 3;
        if (src >= 0 && !o.at(src, "text:outline-level").isEmpty()) levels = std::max(1, std::min(9, o.at(src, "text:outline-level").toInt()));
        instr = " TOC \\o \"1-" + num(levels) + "\" \\h \\z \\u ";
    } else if (o.is(n, "text:illustration-index") || o.is(n, "text:table-index")) {
        const int src = o.child(n, o.is(n, "text:illustration-index") ? "text:illustration-index-source" : "text:table-index-source");
        QString cat = src >= 0 ? o.at(src, "text:caption-sequence-name") : QString();
        if (cat.isEmpty()) cat = o.is(n, "text:illustration-index") ? QStringLiteral("Illustration") : QStringLiteral("Table");
        instr = " TOC \\h \\z \\c " + esc(quoteFieldArgument(cat), false) + " ";
    }
    const int body = o.child(n, "text:index-body");
    if (body < 0) return;
    QVector<Block> blocks;
    // The title is paragraphs of its own, before the field.
    QVector<Block> entries;
    for (int c = t.firstChild(body); c >= 0; c = t.next(c)) {
        if (o.is(c, "text:index-title")) convertBlocks(o, c, out, depth + 1);
        else convertBlock(o, c, &entries, depth + 1, -1, QString(), 0);
    }
    if (!instr.isEmpty() && !entries.isEmpty() && entries.first().para && entries.last().para) {
        entries.first().content = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\">" + instr + "</w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" +
                                  entries.first().content;
        entries.last().content += "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
    }
    for (const Block &b : std::as_const(entries)) out->push_back(b);
}

// ---- tables

namespace {

struct Cell {
    QByteArray xml;
};

}

// What a frame of ours says of a table set at a place, when it is one (it carries the mark our writer puts on such a frame, and no other frame is read as a table, whatever it holds): the frame
// holds one table and nothing else, is anchored to its paragraph, has text going round it, and has no border, padding, or fill of its own (they would be lost). The place is returned as the
// .docx file holds it (w:tblpPr, and w:tblOverlap for a table that may not be over another), and `*table` is the table's node; empty when the frame is not one. Each value is bounded as the
// .docx reader bounds it (10000 points; distances at least 0). A value that our writer does not write leaves the frame a frame.
QByteArray Reader::placeOfTableFrame(const Odf &o, int frame, int *table)
{
    const wml::XmlTree &t = o.tree();
    int box = -1;
    for (int c = t.firstChild(frame); c >= 0; c = t.next(c)) {
        if (!o.is(c, "draw:text-box") || box >= 0) return QByteArray();
        box = c;
    }
    const int inner = box >= 0 ? t.firstChild(box) : -1;
    if (inner < 0 || !o.is(inner, "table:table") || t.next(inner) >= 0) return QByteArray();
    if (o.has(frame, "draw:transform")) return QByteArray();
    const Props &gp = resolved(QStringLiteral("graphic"), o.at(frame, "draw:style-name"));
    auto g = [&](const char *k) { return gp.value(QStringLiteral("gr:") + QLatin1String(k)); };
    if (o.at(frame, "text:anchor-type") != QLatin1String("paragraph")) return QByteArray();
    if (g("style:wrap") != QLatin1String("parallel")) return QByteArray();
    auto nothing = [&](const char *k) {
        const QString v = g(k).trimmed();
        if (v.isEmpty() || v == QLatin1String("none")) return true;
        bool ok = false;
        return lengthToTwips(v, &ok) == 0 && ok;
    };
    for (const char *k : {"fo:border", "fo:border-top", "fo:border-left", "fo:border-bottom", "fo:border-right", "fo:padding", "fo:padding-top", "fo:padding-left", "fo:padding-bottom", "fo:padding-right"})
        if (!nothing(k)) return QByteArray();
    const QString fill = g("draw:fill");
    if (!fill.isEmpty() && fill != QLatin1String("none")) return QByteArray();
    constexpr qint64 kMost = 200000;   // twips: 10000 points
    auto length = [&](const QString &v, qint64 low) {
        bool ok = false;
        const qint64 e = lengthToTwips(v, &ok);
        return ok ? std::clamp<qint64>(e, low, kMost) : 0;
    };
    auto distance = [&](const char *side) {
        QString v = g((QStringLiteral("fo:margin-") + QLatin1String(side)).toLatin1().constData());
        if (v.isEmpty()) v = g("fo:margin");
        return length(v, 0);
    };
    const QString hRel = g("style:horizontal-rel"), vRel = g("style:vertical-rel"), hPos = g("style:horizontal-pos"), vPos = g("style:vertical-pos");
    auto from = [](const QString &rel) { return rel == QLatin1String("page") ? QStringLiteral("page") : rel == QLatin1String("page-content") ? QStringLiteral("margin") : rel == QLatin1String("paragraph") ? QStringLiteral("text") : QString(); };
    const QString hFrom = from(hRel), vFrom = from(vRel);
    if (hFrom.isEmpty() || vFrom.isEmpty()) return QByteArray();
    const QString downSpec = ourAttr(o, frame, "down-spec");
    QByteArray at = "<w:tblpPr w:leftFromText=\"" + num(distance("left")) + "\" w:rightFromText=\"" + num(distance("right")) + "\" w:topFromText=\"" + num(distance("top")) + "\" w:bottomFromText=\"" +
                    num(distance("bottom")) + "\" w:vertAnchor=\"" + vFrom.toLatin1() + "\" w:horzAnchor=\"" + hFrom.toLatin1() + "\"";
    if (hPos == QLatin1String("center")) at += " w:tblpXSpec=\"center\"";
    else if (hPos == QLatin1String("right")) at += " w:tblpXSpec=\"right\"";
    else if (hPos == QLatin1String("inside")) at += " w:tblpXSpec=\"inside\"";
    else if (hPos == QLatin1String("outside")) at += " w:tblpXSpec=\"outside\"";
    else if (hPos == QLatin1String("left") && !o.has(frame, "svg:x")) at += " w:tblpXSpec=\"left\"";
    else if (hPos == QLatin1String("from-left") || hPos == QLatin1String("left")) at += " w:tblpX=\"" + num(length(o.at(frame, "svg:x"), -kMost)) + "\"";
    else return QByteArray();
    if (vPos == QLatin1String("middle")) at += " w:tblpYSpec=\"center\"";
    else if (vPos == QLatin1String("bottom")) at += downSpec == QLatin1String("outside") ? " w:tblpYSpec=\"outside\"" : " w:tblpYSpec=\"bottom\"";
    else if (vPos == QLatin1String("top") && !o.has(frame, "svg:y")) at += downSpec == QLatin1String("inside") ? " w:tblpYSpec=\"inside\"" : " w:tblpYSpec=\"top\"";
    else if (vPos == QLatin1String("from-top") || vPos == QLatin1String("top")) at += " w:tblpY=\"" + num(length(o.at(frame, "svg:y"), -kMost)) + "\"";
    else return QByteArray();
    at += "/>";
    // (The overlap our writer says on the frame as the standard's newer version does; the style's own, as the version before had it, is read too.)
    QString overlap = g("draw:allow-overlap");
    if (const int lo = t.namespaceId("urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0"); overlap.isEmpty() && lo >= 0) overlap = t.attr(frame, "allow-overlap", lo);
    if (overlap == QLatin1String("false")) at += "<w:tblOverlap w:val=\"never\"/>";
    *table = inner;
    return at;
}

// The tables that the paragraph's frames are (a frame of ours that holds one table set at a place, see placeOfTableFrame): each is made as a table before the paragraph, in the order of the frames, and
// its frame is then not read as a drawing. A table that reads as nothing (no rows) leaves its frame as it is. Every frame of ours that is tried counts toward the limit, the table made or not.
void Reader::floatingTablesOf(const Odf &o, int paragraph, QVector<Block> *out, int depth)
{
    const wml::XmlTree &t = o.tree();
    for (int c = t.firstChild(paragraph); c >= 0; c = t.next(c)) {
        if (!o.is(c, "draw:frame") || ourAttr(o, c, "table-place") != QLatin1String("1")) continue;
        if (m_floatingTables >= kMostFloatingTables) {
            if (!m_floatingTablesSaid) left(QCoreApplication::translate("odt", "tables in frames past the %1 a document may have (kept as frames)").arg(kMostFloatingTables));
            m_floatingTablesSaid = true;
            break;
        }
        ++m_floatingTables;
        int table = -1;
        const QByteArray place = placeOfTableFrame(o, c, &table);
        if (place.isEmpty()) continue;
        const qsizetype before = out->size();
        m_tablePlaceXml = place;
        bool widthOk = false;
        const qint64 frameWidth = lengthToTwips(o.at(c, "svg:width"), &widthOk);
        m_tableFrameWidth = widthOk ? std::clamp<qint64>(frameWidth, 0, 1000000) : 0;
        convertTable(o, table, out, depth);
        m_tablePlaceXml.clear();
        m_tableFrameWidth = 0;
        if (out->size() == before) continue;
        m_tableFrames.insert({&o, c});
    }
}

void Reader::convertTable(const Odf &o, int n, QVector<Block> *out, int depth)
{
    const wml::XmlTree &t = o.tree();
    if (depth >= kMaxNesting) {
        left(QCoreApplication::translate("odt", "tables nested too deeply"));
        return;
    }
    const QByteArray tablePlace = std::exchange(m_tablePlaceXml, QByteArray());   // (this table's: the tables inside it are read as in the text)
    const qint64 frameWidth = std::exchange(m_tableFrameWidth, 0);                 // (the width of the frame round it, which a share of the width is a share of)
    const QString styleName = o.at(n, "table:style-name");
    const Props &tp = resolved(QStringLiteral("table"), styleName);
    auto tg = [&](const char *k) { return tp.value(QStringLiteral("tbl:") + QLatin1String(k)); };
    // The master page of the table's style begins a page.
    {
        const StyleDef *d = style(QStringLiteral("table"), styleName);
        const bool main = depth == 0 && m_sectionsOn;
        if (d && main && !d->masterPage.isEmpty()) {
            SectionState next = m_sect;
            next.master = d->masterPage;
            next.continuous = false;
            if (out->isEmpty() && !m_sectionStarted) m_sect.master = d->masterPage;
            else endSection(out, next);
        }
        if (main) m_sectionStarted = true;
        // (a break the paragraph before ended with, which that paragraph's reading has already made)
        const bool carried = m_trailingBreakMade && !tg("jo:break-carried").isEmpty();
        m_trailingBreakMade = false;
        if (tg("fo:break-before") == QLatin1String("page") && !carried) m_pendingPageBreak = true;
    }
    // The columns: their widths, from the grid's column styles.
    QVector<qint64> widths;
    QVector<int> headerRows;
    struct RowRef {
        int node;
        bool header;
    };
    QVector<RowRef> rows;
    std::vector<int> stack;
    // Walks the table's children in order (the columns and rows may be in groups).
    struct Frame {
        int parent, next;
        bool header;
    };
    QVector<Frame> frames{{n, t.firstChild(n), false}};
    qint64 relTotal = 0;
    QVector<double> rels;
    while (!frames.isEmpty()) {
        Frame &f = frames.back();
        if (f.next < 0) {
            frames.pop_back();
            continue;
        }
        const int c = f.next;
        f.next = t.next(c);
        const bool header = f.header;
        if (o.is(c, "table:table-column")) {
            const Props &cp = resolved(QStringLiteral("table-column"), o.at(c, "table:style-name"));
            bool ok = false;
            qint64 w = lengthToTwips(cp.value(QStringLiteral("col:style:column-width")), &ok);
            double rel = 0;
            const QString rs = cp.value(QStringLiteral("col:style:rel-column-width"));
            if (rs.endsWith(QLatin1Char('*'))) rel = rs.left(rs.size() - 1).toDouble();
            int rep = std::max(1, std::min(o.at(c, "table:number-columns-repeated").isEmpty() ? 1 : o.at(c, "table:number-columns-repeated").toInt(), kMaxColumns));
            for (int i = 0; i < rep && widths.size() < kMaxColumns; ++i) {
                widths.push_back(ok ? w : -1);
                rels.push_back(rel);
            }
        } else if (o.is(c, "table:table-columns") || o.is(c, "table:table-header-columns") || o.is(c, "table:table-column-group")) {
            if (frames.size() < kMaxNesting) frames.push_back(Frame{c, t.firstChild(c), false});
        } else if (o.is(c, "table:table-row")) {
            rows.push_back(RowRef{c, header});
        } else if (o.is(c, "table:table-header-rows") || o.is(c, "table:table-rows") || o.is(c, "table:table-row-group")) {
            if (frames.size() < kMaxNesting) frames.push_back(Frame{c, t.firstChild(c), header || o.is(c, "table:table-header-rows")});
        }
    }
    Q_UNUSED(relTotal);
    Q_UNUSED(headerRows);
    Q_UNUSED(stack);
    // The width of the table, and the columns that gave none.
    bool wOk = false;
    qint64 tableWidth = lengthToTwips(tg("style:width"), &wOk);
    double relWidth = 0;
    if (!wOk && percentOf(tg("style:rel-width"), &relWidth)) {
        tableWidth = qint64((frameWidth > 0 ? double(frameWidth) : m_pageTextWidth) * relWidth / 100.0);
        wOk = true;
    }
    qint64 known = 0;
    int unknown = 0;
    double relSum = 0;
    for (int i = 0; i < widths.size(); ++i) {
        if (widths[i] >= 0) known += widths[i];
        else {
            ++unknown;
            relSum += rels[i];
        }
    }
    if (unknown > 0) {
        const qint64 total = wOk ? tableWidth : frameWidth > 0 ? frameWidth : qint64(m_pageTextWidth);
        const qint64 rest = std::max<qint64>(total - known, 720 * unknown);
        for (int i = 0; i < widths.size(); ++i)
            if (widths[i] < 0) widths[i] = relSum > 0 ? qint64(rest * rels[i] / relSum) : rest / unknown;
    }
    // A table whose rows have more cells than it has columns has more columns.
    int gridCols = int(widths.size());
    // ---- the rows
    QByteArray rowsXml;
    QVector<int> vmRemaining, vmSpan;
    qint64 cellsMade = 0;
    int rowCount = 0;
    struct RowOut {
        QByteArray xml;
    };
    // (The grid grows as a row has more cells; the rows are made first and the grid written after.)
    QVector<QByteArray> rowXmls;
    for (const RowRef &rr : std::as_const(rows)) {
        const int rowRepeat = std::max(1, std::min(o.at(rr.node, "table:number-rows-repeated").isEmpty() ? 1 : o.at(rr.node, "table:number-rows-repeated").toInt(), kMaxRepeat));
        const Props &rp = resolved(QStringLiteral("table-row"), o.at(rr.node, "table:style-name"));
        QByteArray trPr;
        {
            bool ok = false;
            qint64 h = lengthToTwips(rp.value(QStringLiteral("row:style:row-height")), &ok);
            if (!ok) h = lengthToTwips(rp.value(QStringLiteral("row:style:min-row-height")), &ok);
            if (ok && h > 0) trPr += "<w:trHeight w:val=\"" + num(h) + "\" w:hRule=\"atLeast\"/>";
            if (rp.value(QStringLiteral("row:fo:keep-together")) == QLatin1String("always")) trPr = "<w:cantSplit/>" + trPr;
            if (rr.header) trPr += "<w:tblHeader/>";
        }
        QByteArray cells;
        int col = 0, pendingCover = 0, padBefore = 0, padAfter = 0, padCovered = 0;
        qsizetype padAfterAt = -1;
        const int padNs = t.namespaceId("urn:jeffoffice:odf-extension");
        // The cells of the row, with the repeats made.
        for (int c = t.firstChild(rr.node); c >= 0; c = t.next(c)) {
            const bool covered = o.is(c, "table:covered-table-cell");
            if (!covered && !o.is(c, "table:table-cell")) continue;
            if (!budget()) break;
            int rep = std::max(1, std::min(o.at(c, "table:number-columns-repeated").isEmpty() ? 1 : o.at(c, "table:number-columns-repeated").toInt(), kMaxColumns));
            const bool hasContent = t.firstChild(c) >= 0;
            // A place the row has no cell for (marked by the file's writer; only a cell with nothing in it is one): it is a place in the grid, not a cell.
            if (!covered && padNs >= 0 && t.attr(c, "pad", padNs) == QLatin1String("true") && t.text(c).trimmed().isEmpty() && o.child(c, "table:table") < 0 && o.child(c, "draw:frame") < 0) {
                // (a place that spans columns is as many places of the grid, and the covered cells that follow it are those places and not more)
                const int span = std::max(1, std::min(o.at(c, "table:number-columns-spanned").isEmpty() ? 1 : o.at(c, "table:number-columns-spanned").toInt(), kMaxColumns));
                for (int r = 0; r < rep && col < kMaxColumns && ++cellsMade <= kMaxTableCells; ++r) {
                    for (int k = 0; k < span && col < kMaxColumns; ++k, ++col) {
                        if (cells.isEmpty()) ++padBefore;
                        else ++padAfter;
                    }
                }
                padCovered = span - 1;
                padAfterAt = cells.size();
                continue;
            }
            if (!hasContent && rep > 1 && t.next(c) < 0 && col >= gridCols) break;   // (empty cells that run to the end of the row)
            QByteArray cellXml;
            bool built = false;
            int curSpan = 1, curRowSpan = 1;
            for (int r = 0; r < rep; ++r) {
                if (col >= kMaxColumns || ++cellsMade > kMaxTableCells) break;
                if (col >= vmRemaining.size()) {
                    vmRemaining.resize(col + 1);
                    vmSpan.resize(col + 1);
                }
                auto widthOf = [&](int from, int span) {
                    qint64 w = 0;
                    for (int k = from; k < from + span; ++k) w += k < widths.size() ? widths[k] : 1440;
                    return w;
                };
                if (padCovered > 0 && covered) {
                    --padCovered;
                    continue;
                }
                if (pendingCover > 0 && covered) {
                    --pendingCover;
                    ++col;
                    continue;
                }
                if (vmRemaining[col] > 0 && covered) {
                    const int span = std::max(1, vmSpan[col]);
                    --vmRemaining[col];
                    cells += "<w:tc><w:tcPr><w:tcW w:w=\"" + num(widthOf(col, span)) + "\" w:type=\"dxa\"/>" + (span > 1 ? "<w:gridSpan w:val=\"" + num(span) + "\"/>" : QByteArray()) + "<w:vMerge/></w:tcPr><w:p/></w:tc>";
                    pendingCover = span - 1;
                    ++col;
                    continue;
                }
                if (covered) {
                    ++col;
                    continue;
                }
                if (!built) {
                    // The cell: its content once, and the properties.
                    int span = std::max(1, std::min(o.at(c, "table:number-columns-spanned").isEmpty() ? 1 : o.at(c, "table:number-columns-spanned").toInt(), kMaxColumns));
                    const int rowSpan = std::max(1, std::min(o.at(c, "table:number-rows-spanned").isEmpty() ? 1 : o.at(c, "table:number-rows-spanned").toInt(), 100000));
                    const Props &cp = resolved(QStringLiteral("table-cell"), o.at(c, "table:style-name"));
                    QVector<Block> blocks;
                    convertBlocks(o, c, &blocks, depth + 1);
                    QByteArray tcPr;
                    // (The width is set after, when the column of the cell is known: a placeholder.)
                    tcPr += "<w:tcW w:w=\"@W@\" w:type=\"dxa\"/>";
                    if (span > 1) tcPr += "<w:gridSpan w:val=\"" + num(span) + "\"/>";
                    if (rowSpan > 1) tcPr += "<w:vMerge w:val=\"restart\"/>";
                    tcPr += bordersXml(cp, QStringLiteral("cell:"), "tcBorders", true);
                    {
                        const QByteArray shd = shadingXml(cp.value(QStringLiteral("cell:fo:background-color")));
                        tcPr += shd;
                    }
                    {
                        auto pad = [&](const char *side) {
                            QString v = cp.value(QStringLiteral("cell:fo:padding-") + QLatin1String(side));
                            if (v.isEmpty()) v = cp.value(QStringLiteral("cell:fo:padding"));
                            bool ok = false;
                            const qint64 tw = lengthToTwips(v, &ok);
                            return ok ? tw : -1;
                        };
                        QByteArray mar;
                        const qint64 top = pad("top"), left = pad("left"), bottom = pad("bottom"), right = pad("right");
                        if (top >= 0) mar += "<w:top w:w=\"" + num(top) + "\" w:type=\"dxa\"/>";
                        if (left >= 0) mar += "<w:left w:w=\"" + num(left) + "\" w:type=\"dxa\"/>";
                        if (bottom >= 0) mar += "<w:bottom w:w=\"" + num(bottom) + "\" w:type=\"dxa\"/>";
                        if (right >= 0) mar += "<w:right w:w=\"" + num(right) + "\" w:type=\"dxa\"/>";
                        if (!mar.isEmpty()) tcPr += "<w:tcMar>" + mar + "</w:tcMar>";
                    }
                    const QString va = cp.value(QStringLiteral("cell:style:vertical-align"));
                    if (va == QLatin1String("middle")) tcPr += "<w:vAlign w:val=\"center\"/>";
                    else if (va == QLatin1String("bottom")) tcPr += "<w:vAlign w:val=\"bottom\"/>";
                    cellXml = "<w:tc><w:tcPr>" + tcPr + "</w:tcPr>" + bodyBlocksXml(blocks, true) + "</w:tc>";
                    built = true;
                    curSpan = span;
                    curRowSpan = rowSpan;
                }
                const int span = curSpan;
                QByteArray xml = cellXml;
                xml.replace("@W@", num(widthOf(col, span)));
                if ((m_repeatedBytes += xml.size()) > kMaxRepeatedBytes) {
                    left(QCoreApplication::translate("odt", "a table with more repeated cells than are kept"));
                    break;
                }
                cells += xml;
                if (curRowSpan > 1) {
                    vmRemaining[col] = curRowSpan - 1;
                    vmSpan[col] = span;
                }
                pendingCover = span - 1;
                ++col;
            }
        }
        gridCols = std::max(gridCols, col);
        // The row has cells to the end of the grid.
        const int hadCols = col;
        if (padAfterAt != cells.size()) padAfter = 0;   // (a place with a cell after it is not the row's end)
        if (padBefore > 0 && !cells.isEmpty()) trPr += "<w:gridBefore w:val=\"" + num(padBefore) + "\"/>";
        if (padAfter > 0 && !cells.isEmpty()) trPr += "<w:gridAfter w:val=\"" + num(padAfter) + "\"/>";
        QByteArray row = "<w:tr>";
        if (!trPr.isEmpty()) row += "<w:trPr>" + trPr + "</w:trPr>";
        row += cells;
        if (hadCols < gridCols) {
            qint64 w = 0;
            for (int k = hadCols; k < gridCols; ++k) w += k < widths.size() ? widths[k] : 1440;
            row += "<w:tc><w:tcPr><w:tcW w:w=\"" + num(w) + "\" w:type=\"dxa\"/>" + (gridCols - hadCols > 1 ? "<w:gridSpan w:val=\"" + num(gridCols - hadCols) + "\"/>" : QByteArray()) + "</w:tcPr><w:p/></w:tc>";
        }
        row += "</w:tr>";
        if (cells.isEmpty() && hadCols == 0) row = "<w:tr><w:tc><w:p/></w:tc></w:tr>";
        else if (cells.isEmpty()) {   // (a row of nothing but covered cells that no merged cell above covers: a row of one empty cell, so the table keeps its rows)
            qint64 w = 0;
            for (int k = 0; k < gridCols; ++k) w += k < widths.size() ? widths[k] : 1440;
            row = "<w:tr>" + (trPr.isEmpty() ? QByteArray() : "<w:trPr>" + trPr + "</w:trPr>") + "<w:tc><w:tcPr><w:tcW w:w=\"" + num(w) + "\" w:type=\"dxa\"/>" + (gridCols > 1 ? "<w:gridSpan w:val=\"" + num(gridCols) + "\"/>" : QByteArray()) + "</w:tcPr><w:p/></w:tc></w:tr>";
        }
        const qint64 cellsInRow = std::max<qint64>(1, col);
        for (int r = 0; r < rowRepeat && rowCount < 200000; ++r, ++rowCount) {
            if (r > 0 && (cellsMade += cellsInRow) > kMaxTableCells) break;
            if ((m_repeatedBytes += row.size()) > kMaxRepeatedBytes) {
                left(QCoreApplication::translate("odt", "a table with more repeated rows than are kept"));
                break;
            }
            rowXmls.push_back(row);
        }
        // (The remaining counts of the merged cells go down with each repeat of the row: they were set for one.)
    }
    if (rowXmls.isEmpty()) return;
    while (widths.size() < gridCols) widths.push_back(1440);
    QByteArray grid = "<w:tblGrid>";
    qint64 sum = 0;
    for (qint64 w : std::as_const(widths)) {
        grid += "<w:gridCol w:w=\"" + num(w) + "\"/>";
        sum += w;
    }
    grid += "</w:tblGrid>";
    QByteArray tblPr = tablePlace;
    tblPr += "<w:tblW w:w=\"" + num(wOk ? tableWidth : sum) + "\" w:type=\"dxa\"/>";
    const QString align = tg("table:align");
    bool mOk = false;
    const qint64 ml = lengthToTwips(tg("fo:margin-left"), &mOk);
    if (align == QLatin1String("center")) tblPr += "<w:jc w:val=\"center\"/>";
    else if (align == QLatin1String("right")) tblPr += "<w:jc w:val=\"right\"/>";
    else if (mOk && ml != 0) tblPr += "<w:tblInd w:w=\"" + num(ml) + "\" w:type=\"dxa\"/>";
    tblPr += "<w:tblLayout w:type=\"fixed\"/>";
    tblPr += "<w:tblCellMar><w:left w:w=\"108\" w:type=\"dxa\"/><w:right w:w=\"108\" w:type=\"dxa\"/></w:tblCellMar>";
    // The table's alt text: its title and description (table:title and table:desc, which the format has), as a .docx writes them (a caption and a description). Both are held to a length a person writes.
    for (const char *const kind : {"title", "desc"}) {
        const int e = o.child(n, kind[0] == 't' ? "table:title" : "table:desc");
        const QString text = e >= 0 ? t.text(e).left(kMostTableAltText).trimmed() : QString();
        if (!text.isEmpty()) tblPr += QByteArray(kind[0] == 't' ? "<w:tblCaption w:val=\"" : "<w:tblDescription w:val=\"") + esc(text) + "\"/>";
    }
    // (The mark of ours for a table that adds nothing a screen reader should read: the format has none.)
    if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0 && t.attr(n, "decorative", jo) == QLatin1String("true"))
        tblPr += QByteArray("<jwr:decorative xmlns:jwr=\"") + wml::kTableDecorativeNamespace + "\"/>";
    Block b;
    b.xml = "<w:tbl><w:tblPr>" + tblPr + "</w:tblPr>" + grid;
    for (const QByteArray &r : std::as_const(rowXmls)) b.xml += r;
    b.xml += "</w:tbl>";
    if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0) b.joined = t.attr(n, "adjacent", jo) == QLatin1String("true");
    out->push_back(b);
    if (tg("fo:break-after") == QLatin1String("page")) m_pendingPageBreak = true;
}

} // namespace jp::office::odt
