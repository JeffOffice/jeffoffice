#include "odt/odtcommon.h"

#include "core/syslocale.h"
#include "sheet/odsstyles.h"
#include "sheet/xmlscan.h"

#include <QRegularExpression>
#include <QTextBoundaryFinder>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace jp::office::odt {

const char *const kNsOffice = "urn:oasis:names:tc:opendocument:xmlns:office:1.0";
const char *const kNsStyle = "urn:oasis:names:tc:opendocument:xmlns:style:1.0";
const char *const kNsText = "urn:oasis:names:tc:opendocument:xmlns:text:1.0";
const char *const kNsTable = "urn:oasis:names:tc:opendocument:xmlns:table:1.0";
const char *const kNsDraw = "urn:oasis:names:tc:opendocument:xmlns:drawing:1.0";
const char *const kNsFo = "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0";
const char *const kNsSvg = "urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0";
const char *const kNsXlink = "http://www.w3.org/1999/xlink";
const char *const kNsDc = "http://purl.org/dc/elements/1.1/";
const char *const kNsMeta = "urn:oasis:names:tc:opendocument:xmlns:meta:1.0";
const char *const kNsNumber = "urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0";
const char *const kNsManifest = "urn:oasis:names:tc:opendocument:xmlns:manifest:1.0";
const char *const kNsLoext = "urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0";
const char *const kNsChart = "urn:oasis:names:tc:opendocument:xmlns:chart:1.0";
const char *const kNsOf = "urn:oasis:names:tc:opendocument:xmlns:of:1.2";
const char *const kNsConfig = "urn:oasis:names:tc:opendocument:xmlns:config:1.0";

namespace {
const struct {
    const char *prefix;
    const char *const *uri;
} kAll[] = {{"office", &kNsOffice}, {"style", &kNsStyle}, {"text", &kNsText},     {"table", &kNsTable},       {"draw", &kNsDraw},     {"fo", &kNsFo},
            {"svg", &kNsSvg},       {"xlink", &kNsXlink}, {"dc", &kNsDc},         {"meta", &kNsMeta},         {"number", &kNsNumber}, {"manifest", &kNsManifest},
            {"loext", &kNsLoext},   {"chart", &kNsChart}, {"of", &kNsOf},         {"config", &kNsConfig}};
constexpr int kAllCount = int(sizeof(kAll) / sizeof(kAll[0]));
}

Odf::Odf(const wml::XmlTree &tree) : m_tree(tree)
{
    for (int i = 0; i < kAllCount; ++i) {
        const int id = tree.namespaceId(*kAll[i].uri);
        m_ids[i] = id;
        if (id >= 0) m_prefixes.insert(id, kAll[i].prefix);
    }
}

int Odf::split(const char *qname, const char **local) const
{
    const char *colon = std::strchr(qname, ':');
    if (!colon) {
        *local = qname;
        return -1;
    }
    *local = colon + 1;
    const size_t len = size_t(colon - qname);
    for (int i = 0; i < kAllCount; ++i)
        if (std::strlen(kAll[i].prefix) == len && std::memcmp(kAll[i].prefix, qname, len) == 0) return m_ids[i];
    return -1;
}

bool Odf::is(int n, const char *qname) const
{
    const char *local = nullptr;
    const int ns = split(qname, &local);
    return ns >= 0 && m_tree.is(n, local, ns);
}

bool Odf::has(int n, const char *qname) const
{
    const char *local = nullptr;
    const int ns = split(qname, &local);
    return ns >= 0 && m_tree.has(n, local, ns);
}

QString Odf::at(int n, const char *qname) const
{
    const char *local = nullptr;
    const int ns = split(qname, &local);
    return ns >= 0 ? m_tree.attr(n, local, ns) : QString();
}

int Odf::child(int n, const char *qname) const
{
    const char *local = nullptr;
    const int ns = split(qname, &local);
    return ns >= 0 ? m_tree.child(n, local, ns) : -1;
}

QString Odf::canonical(int ns, const QByteArray &local) const
{
    const QByteArray p = m_prefixes.value(ns);
    if (p.isEmpty()) return QString::fromLatin1(local);
    return QString::fromLatin1(p) + QLatin1Char(':') + QString::fromLatin1(local);
}

QString Odf::nameOf(int n) const
{
    return canonical(m_tree.ns(n), m_tree.localName(n));
}

bool lengthToPoints(const QString &text, double *points)
{
    return sheet::ods::lengthPoints(text, points);
}

qint64 lengthToTwips(const QString &text, bool *ok)
{
    double pt = 0;
    const bool good = lengthToPoints(text, &pt);
    if (ok) *ok = good;
    return good ? qint64(std::llround(clampPoints(pt) * 20)) : 0;
}

qint64 lengthToEmu(const QString &text, bool *ok)
{
    double pt = 0;
    const bool good = lengthToPoints(text, &pt);
    if (ok) *ok = good;
    return good ? qint64(std::llround(clampPoints(pt) * 12700)) : 0;
}

QString colorHex(const QString &text)
{
    quint32 rgb = 0;
    if (!sheet::ods::colorOf(text, &rgb)) return QString();
    return QStringLiteral("%1").arg(rgb, 6, 16, QLatin1Char('0')).toUpper();
}

QString inchesFromTwips(double twips)
{
    return QString::number(std::max(-1e9, std::min(1e9, std::isfinite(twips) ? twips : 0.0)) / 1440.0, 'f', 4) + QStringLiteral("in");
}

bool percentOf(const QString &text, double *value)
{
    const QString t = text.trimmed();
    if (!t.endsWith(QLatin1Char('%'))) return false;
    bool ok = false;
    const double v = t.left(t.size() - 1).toDouble(&ok);
    if (!ok || !std::isfinite(v)) return false;
    *value = v;
    return true;
}

QString decodeStyleName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("_([0-9a-fA-F]{2,4})_"));
    QString out;
    qsizetype last = 0;
    for (auto it = re.globalMatch(name); it.hasNext();) {
        const auto m = it.next();
        bool ok = false;
        const uint c = m.captured(1).toUInt(&ok, 16);
        out += name.mid(last, m.capturedStart() - last);
        if (ok && c >= 0x20 && c < 0xD800) out += QChar(c);
        else out += m.captured(0);
        last = m.capturedEnd();
    }
    return out + name.mid(last);
}

QString encodeStyleName(const QString &display)
{
    QString out;
    for (const QChar c : display) {
        if (c.isLetterOrNumber() && c.unicode() < 128) out += c;
        else if (c == QLatin1Char('.') || c == QLatin1Char('-')) out += c;
        else out += QStringLiteral("_%1_").arg(uint(c.unicode()), 2, 16, QLatin1Char('0'));
    }
    if (out.isEmpty() || out[0].isDigit() || out[0] == QLatin1Char('-') || out[0] == QLatin1Char('.')) out.prepend(QLatin1Char('S'));
    return out;
}

int dropCapEnd(const QString &text, int count, bool word)
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    int at = 0;
    for (int n = 0; n < count && at < text.size(); ++n) {
        if (word) {
            const QChar c = text.at(at);
            const char32_t first = c.isHighSurrogate() && at + 1 < text.size() ? QChar::surrogateToUcs4(c, text.at(at + 1)) : c.unicode();
            if (!QChar::isLetterOrNumber(first)) return at;
        }
        const int next = finder.toNextBoundary();
        if (next < 0) return int(text.size());
        at = next;
    }
    return at;
}

int dropCapCharacters(const QString &letters)
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, letters);
    int count = 0;
    while (finder.toNextBoundary() >= 0) ++count;
    return count;
}

double clampPoints(double points)
{
    if (!std::isfinite(points)) return 0;
    return std::max(-kMaxLengthPoints, std::min(kMaxLengthPoints, points));
}

qint64 clampedInt(double v)
{
    if (!std::isfinite(v)) return 0;
    return qint64(std::max(-1e12, std::min(1e12, v)));
}

QString xmlSafeText(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const ushort u = text[i].unicode();
        if (u < 0x20 && u != 0x9 && u != 0xA && u != 0xD) continue;
        if (u == 0xFFFE || u == 0xFFFF) continue;
        if (QChar::isHighSurrogate(u)) {
            if (i + 1 < text.size() && QChar::isLowSurrogate(text[i + 1].unicode())) {
                out += text[i];
                out += text[++i];
            }
            continue;
        }
        if (QChar::isLowSurrogate(u)) continue;
        out += text[i];
    }
    return out;
}

QString hexColorOrEmpty(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("^[0-9A-Fa-f]{6}$"));
    return re.match(text).hasMatch() ? text.toUpper() : QString();
}

QString quoteFieldArgument(const QString &name)
{
    QString q = xmlSafeText(name);
    q.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    q.replace(QLatin1Char('"'), QLatin1String("\\\""));
    return QLatin1Char('"') + q + QLatin1Char('"');
}

// ---- pictures

const char *contentTypeOf(const QString &ext)
{
    if (ext == QLatin1String("png")) return "image/png";
    if (ext == QLatin1String("jpeg") || ext == QLatin1String("jpg")) return "image/jpeg";
    if (ext == QLatin1String("gif")) return "image/gif";
    if (ext == QLatin1String("bmp")) return "image/bmp";
    if (ext == QLatin1String("tif") || ext == QLatin1String("tiff")) return "image/tiff";
    if (ext == QLatin1String("svg")) return "image/svg+xml";
    if (ext == QLatin1String("emf")) return "image/x-emf";
    if (ext == QLatin1String("wmf")) return "image/x-wmf";
    if (ext == QLatin1String("pct") || ext == QLatin1String("pict")) return "image/x-pict";
    return nullptr;
}

QString sniffExtension(const QByteArray &b)
{
    if (b.startsWith("\x89PNG")) return QStringLiteral("png");
    if (b.startsWith("\xFF\xD8\xFF")) return QStringLiteral("jpeg");
    if (b.startsWith("GIF8")) return QStringLiteral("gif");
    if (b.startsWith("BM")) return QStringLiteral("bmp");
    if (b.startsWith("II*\0") || b.startsWith("MM\0*")) return QStringLiteral("tiff");
    if (b.startsWith("\xD7\xCD\xC6\x9A")) return QStringLiteral("wmf");
    if (b.size() > 44 && b.mid(40, 4) == " EMF") return QStringLiteral("emf");
    if (b.left(512).contains("<svg")) return QStringLiteral("svg");
    return QString();
}

QByteArray esc(const QString &text, bool attribute)
{
    return wml::escapeXml(xmlSafeText(text), attribute);
}

CustomProperty userDefinedProperty(const Odf &o, int node)
{
    CustomProperty p;
    const QString name = o.at(node, "meta:name");
    // (a name that is only characters XML has no place for is no name: it would be written as an empty one)
    // (the marks that a document is final and that it always opens for reading only are the program's own: a file from elsewhere does not set them)
    if (xmlSafeText(name).isEmpty() || name.size() > kLongestPropertyName || name == QLatin1String(kMarkAsFinalName) || name == QLatin1String(kAlwaysOpenReadOnlyName)) return p;
    QString value = o.tree().text(node);
    if (value.size() > kLongestPropertyValue) return p;
    const QString kind = o.at(node, "meta:value-type");
    p.name = name;
    p.type = QStringLiteral("lpwstr");
    p.value = value;
    if (kind == QLatin1String("float")) {
        bool ok = false;
        const double d = value.trimmed().toDouble(&ok);
        if (ok && std::isfinite(d)) {
            bool whole = false;
            const int n = value.trimmed().toInt(&whole);
            p.type = whole ? QStringLiteral("i4") : QStringLiteral("r8");
            p.value = whole ? QString::number(n) : value.trimmed();
        }
    } else if (kind == QLatin1String("boolean")) {
        const QString v = value.trimmed();
        if (v == QLatin1String("true") || v == QLatin1String("false")) {
            p.type = QStringLiteral("bool");
            p.value = v;
        }
    } else if (kind == QLatin1String("date")) {
        const QDateTime dt = odfDateTime(value);
        if (dt.isValid()) {
            p.type = QStringLiteral("filetime");
            p.value = jp::fixedText(dt, QStringLiteral("yyyy-MM-ddTHH:mm:ssZ"));
        }
    }
    return p;
}

QByteArray userDefinedXml(const QVector<CustomProperty> &custom, int *leftOut)
{
    QByteArray x;
    int written = 0, out = 0;
    for (const CustomProperty &c : custom) {
        const char *kind = nullptr;
        QString value = c.value;
        // (The marks of ours that the document is final and that it opens for reading only are not kept: the program says so itself.)
        if (c.name == QLatin1String(kMarkAsFinalName) || c.name == QLatin1String(kAlwaysOpenReadOnlyName)) continue;
        bool ok = false;
        if (!c.raw.isEmpty() || xmlSafeText(c.name).isEmpty() || c.name.size() > kLongestPropertyName || c.value.size() > kLongestPropertyValue) kind = nullptr;
        else if (c.type == QLatin1String("lpwstr")) kind = "string";
        else if (c.type == QLatin1String("i4") || c.type == QLatin1String("r8")) {
            const double d = c.value.trimmed().toDouble(&ok);
            if (ok && std::isfinite(d)) kind = "float", value = c.value.trimmed();
        } else if (c.type == QLatin1String("bool")) {
            // (the schema's true and false, or its 1 and 0: the format's own spelling is the first pair)
            const QString v = c.value.trimmed().toLower();
            if (v == QLatin1String("true") || v == QLatin1String("1")) kind = "boolean", value = QStringLiteral("true");
            else if (v == QLatin1String("false") || v == QLatin1String("0")) kind = "boolean", value = QStringLiteral("false");
        } else if (c.type == QLatin1String("filetime")) {
            const QDateTime when = odfDateTime(c.value);
            if (when.isValid()) kind = "date", value = jp::fixedText(when, QStringLiteral("yyyy-MM-ddTHH:mm:ss"));
        }
        if (!kind || written >= kMostCustomProperties) {
            ++out;
            continue;
        }
        ++written;
        // (a tab or line break in an attribute is read back as a space unless it is written as a character reference)
        QByteArray name = esc(c.name);
        name.replace('\t', "&#9;").replace('\n', "&#10;").replace('\r', "&#13;");
        x += "<meta:user-defined meta:name=\"" + name + "\" meta:value-type=\"" + kind + "\">" + esc(value, false) + "</meta:user-defined>";
    }
    if (leftOut) *leftOut = out;
    return x;
}

QByteArray metaElementsXml(const PackageProps &p)
{
    QByteArray x;
    auto text = [&](const char *tag, const QString &v) {
        if (!v.isEmpty()) x += "<" + QByteArray(tag) + ">" + esc(v, false) + "</" + tag + ">";
    };
    auto when = [&](const char *tag, const QDateTime &d) {
        if (d.isValid()) text(tag, jp::fixedText(d.toUTC(), QStringLiteral("yyyy-MM-ddTHH:mm:ss")));
    };
    text("dc:title", p.title);
    text("dc:description", p.comments);
    text("dc:subject", p.subject);
    text("meta:keyword", p.keywords);
    text("meta:initial-creator", p.creator);
    when("meta:creation-date", p.created);
    text("dc:creator", p.lastModifiedBy);
    when("dc:date", p.modified);
    when("meta:print-date", p.printed);
    text("meta:editing-cycles", p.revision);
    if (p.totalMinutes >= 0) text("meta:editing-duration", QStringLiteral("PT%1H%2M%3S").arg(p.totalMinutes / 60).arg(p.totalMinutes % 60).arg(std::clamp(p.editingSeconds, 0, 59)));
    if (p.pages >= 0 || p.words >= 0 || p.characters >= 0 || p.paragraphs >= 0) {
        x += "<meta:document-statistic";
        auto count = [&](const char *name, int v) {
            if (v >= 0) x += " meta:" + QByteArray(name) + "=\"" + QByteArray::number(v) + "\"";
        };
        count("page-count", p.pages);
        count("word-count", p.words);
        count("character-count", p.characters);
        count("paragraph-count", p.paragraphs);
        x += "/>";
    }
    return x;
}

PackageProps readMetaXml(const QByteArray &metaXml, int *customLeftOut, bool *notAllRead)
{
    PackageProps p;
    wml::XmlTree t;
    if (customLeftOut) *customLeftOut = 0;
    if (notAllRead) *notAllRead = false;
    if (!t.parse(metaXml, nullptr)) {
        if (notAllRead) *notAllRead = true;
        return p;
    }
    const Odf o(t);
    const int meta = o.child(t.root(), "office:meta");
    if (meta < 0) return p;
    auto count = [&](int c, const char *name) {
        bool ok = false;
        const int n = o.at(c, name).trimmed().toInt(&ok);
        return ok && n >= 0 ? n : -1;
    };
    QSet<QString> names;
    // (a standard field longer than a custom value may be is not kept)
    auto field = [&](int c) {
        const QString v = t.text(c);
        if (v.size() <= kLongestPropertyValue) return v;
        if (notAllRead) *notAllRead = true;
        return QString();
    };
    for (int c = t.firstChild(meta); c >= 0; c = t.next(c)) {
        if (o.is(c, "meta:user-defined")) {
            const CustomProperty cp = p.custom.size() < kMostCustomProperties ? userDefinedProperty(o, c) : CustomProperty();
            // (a name used twice keeps its first value: the part a copy is written with does too)
            if (!cp.name.isEmpty() && !names.contains(cp.name)) {
                names.insert(cp.name);
                p.custom.push_back(cp);
            } else if (customLeftOut) ++*customLeftOut;
        } else if (o.is(c, "dc:title")) p.title = field(c);
        else if (o.is(c, "dc:description")) p.comments = field(c);
        else if (o.is(c, "dc:subject")) p.subject = field(c);
        else if (o.is(c, "meta:keyword")) {
            const QString word = field(c);
            if (word.isEmpty()) continue;
            if (p.keywords.size() + word.size() + 2 <= kLongestPropertyValue) p.keywords += (p.keywords.isEmpty() ? QString() : QStringLiteral(", ")) + word;
            else if (notAllRead) *notAllRead = true;
        } else if (o.is(c, "meta:initial-creator")) p.creator = field(c);
        else if (o.is(c, "dc:creator")) p.lastModifiedBy = field(c);
        else if (o.is(c, "meta:creation-date")) p.created = odfDateTime(t.text(c));
        else if (o.is(c, "dc:date")) p.modified = odfDateTime(t.text(c));
        else if (o.is(c, "meta:print-date")) p.printed = odfDateTime(t.text(c));
        else if (o.is(c, "meta:editing-cycles")) p.revision = field(c);
        else if (o.is(c, "meta:editing-duration")) {
            // (days, hours, minutes, and seconds, as xsd:duration has them; a part of a second is not kept)
            static const QRegularExpression span(QStringLiteral("^P(?:(\\d{1,6})D)?(?:T(?:(\\d{1,9})H)?(?:(\\d{1,9})M)?(?:(\\d{1,9})(?:\\.\\d+)?S)?)?$"));
            const QRegularExpressionMatch m = span.match(t.text(c).trimmed());
            if (m.hasMatch() && !(m.captured(1).isEmpty() && m.captured(2).isEmpty() && m.captured(3).isEmpty() && m.captured(4).isEmpty())) {
                const qint64 seconds = m.captured(1).toLongLong() * 86400 + m.captured(2).toLongLong() * 3600 + m.captured(3).toLongLong() * 60 + m.captured(4).toLongLong();
                p.totalMinutes = seconds / 60;
                p.editingSeconds = int(seconds % 60);
            }
        } else if (o.is(c, "meta:document-statistic")) {
            p.pages = count(c, "meta:page-count");
            p.words = count(c, "meta:word-count");
            p.characters = count(c, "meta:character-count");
            p.paragraphs = count(c, "meta:paragraph-count");
        }
    }
    return p;
}

QByteArray flatMetaXml(const QByteArray &file, bool *tooLarge, bool stopAtBody)
{
    namespace xs = jp::office::sheet::xmlscan;
    *tooLarge = false;
    xs::Tag root;
    if (!xs::nextTag(file, 0, &root) || root.closing || root.selfClosing) return QByteArray();
    if (root.end - root.start > kMaxRootTagBytes) {
        *tooLarge = true;
        return QByteArray();
    }
    const QByteArrayView prefix = xs::prefixOf(root.name);
    xs::Tag tag;
    qsizetype from = root.end, start = -1;
    int depth = 0;
    while (xs::nextTag(file, from, &tag)) {
        from = tag.end;
        if (start >= 0 && tag.end - start > kMaxMetaBytes) {
            *tooLarge = true;
            return QByteArray();
        }
        if (tag.closing) {
            if (depth == 0) return QByteArray();
            if (--depth == 0 && start >= 0)
                return file.mid(root.start, root.end - root.start) + file.mid(start, tag.end - start) + "</" + QByteArray(root.name.constData(), root.name.size()) + ">";
            continue;
        }
        const bool own = depth == 0 && xs::prefixOf(tag.name) == prefix;
        if (stopAtBody && own && tag.local == QByteArrayView("body")) return QByteArray();
        if (own && tag.local == QByteArrayView("meta") && start < 0) {
            if (tag.selfClosing) return QByteArray();
            start = tag.start;
        }
        if (!tag.selfClosing) ++depth;
    }
    *tooLarge = start >= 0;
    return QByteArray();
}

} // namespace jp::office::odt

namespace jp::office::odt {
bool symbolCodeFits(uint code)
{
    if (code >= 0xFFFE) return false;
    if (code >= 0xD800 && code <= 0xDFFF) return false;
    if (code >= 0xFDD0 && code <= 0xFDEF) return false;
    const uint low = code >= 0xF000 && code <= 0xF0FF ? code - 0xF000 : code;
    return low > 0x1F;
}
}
