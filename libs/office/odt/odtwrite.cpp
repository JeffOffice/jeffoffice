// .docx to OpenDocument text: the package, the styles, the numbering, and the page layouts.

#include "odt/odtwrite.h"

#include "core/syslocale.h"
#include "io/zip.h"
#include "odt/odtread.h"
#include "office/packageprops.h"
#include "wml/wml.h"
#include "text/numbersystems.h"
#include "text/opentype.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <limits>
#include <cmath>

namespace jp::office::odt {

namespace {

// The most columns of unequal widths kept for a section (real files hold up to six; the reader keeps 45).
constexpr int kMostColumns = 45;

// Whether a part holds a drop cap, or a paragraph set in a frame by its properties.
void scanFrames(const wml::XmlTree &t, bool *dropCap, bool *frame)
{
    for (int i = 0; i < t.count() && !(*dropCap && *frame); ++i)
        if (t.is(i, "framePr") && t.parent(i) >= 0 && t.is(t.parent(i), "pPr")) {
            const QString kind = t.attr(i, "dropCap");
            if (kind == QLatin1String("drop") || kind == QLatin1String("margin")) *dropCap = true;
            else if (kind.isEmpty() || kind == QLatin1String("none")) *frame = *frame || t.has(i, "w") || t.has(i, "h") || t.has(i, "x") || t.has(i, "y") || t.has(i, "xAlign") || t.has(i, "yAlign");
        }
}

const char kOdfNamespaces[] =
    " xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\""
    " xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\""
    " xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\""
    " xmlns:xlink=\"http://www.w3.org/1999/xlink\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\""
    " xmlns:number=\"urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\""
    " xmlns:chart=\"urn:oasis:names:tc:opendocument:xmlns:chart:1.0\" xmlns:dr3d=\"urn:oasis:names:tc:opendocument:xmlns:dr3d:1.0\""
    " xmlns:math=\"http://www.w3.org/1998/Math/MathML\" xmlns:form=\"urn:oasis:names:tc:opendocument:xmlns:form:1.0\""
    " xmlns:script=\"urn:oasis:names:tc:opendocument:xmlns:script:1.0\" xmlns:of=\"urn:oasis:names:tc:opendocument:xmlns:of:1.2\""
    " xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\" xmlns:jo=\"urn:jeffoffice:odf-extension\"";

const char kXml[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";

QByteArray num(qint64 v)
{
    return QByteArray::number(v);
}

} // namespace

QString StyleSink::make(const char *base, const char *family, const QByteArray &attrs, const QByteArray &inner)
{
    const QByteArray key = QByteArray(family) + '|' + attrs + '|' + inner;
    const auto it = byKey.constFind(key);
    if (it != byKey.constEnd()) return it.value();
    const QString b = prefix + QLatin1String(base);
    const QString name = b + QString::number(++counts[b]);
    xml += "<style:style style:name=\"" + name.toUtf8() + "\" style:family=\"" + family + "\"" + attrs + (inner.isEmpty() ? "/>" : ">" + inner + "</style:style>");
    byKey.insert(key, name);
    return name;
}

void Writer::left(const QString &what)
{
    if (!m_notes || m_leftKeys.contains(what)) return;
    m_leftKeys.insert(what);
    m_notes->push_back(what);
}

// What a content control of a kind this format has no control for loses (its words stay).
void Writer::leftOfControl(const T &t, int sdt)
{
    const int pr = t.child(sdt, "sdtPr");
    if (pr < 0) return;
    for (int c = t.firstChild(pr); c >= 0; c = t.next(c)) {
        const QByteArray name = t.localName(c);
        if (name == "repeatingSection" || name == "repeatingSectionItem") left(QCoreApplication::translate("odt", "repeating sections (the items stay as paragraphs, without the buttons that add and remove them)"));
        else if (name == "picture") left(QCoreApplication::translate("odt", "picture controls (the picture stays, but not the control)"));
        else if (name == "comboBox") left(QCoreApplication::translate("odt", "combo boxes (the chosen words stay, but not the list to choose from)"));
    }
}

wml::XmlTree *Writer::parse(const QString &partName)
{
    if (!m_pkg.hasPart(partName)) return nullptr;
    Part p;
    p.tree = std::make_unique<T>();
    p.name = partName;
    if (!p.tree->parse(m_pkg.part(partName), nullptr)) return nullptr;
    m_parts.push_back(std::move(p));
    return m_parts.back().tree.get();
}

QString Writer::partOf(const QString &rid, const QString &type) const
{
    const Relationship r = m_pkg.relationship(m_source, rid);
    if (r.id.isEmpty() || r.external) return QString();
    if (!type.isEmpty() && !r.type.endsWith(type)) return QString();
    return r.target;
}

bool Writer::loadParts(QString *error)
{
    m_main = m_pkg.mainPart();
    if (m_main.isEmpty() || !m_pkg.hasPart(m_main)) {
        if (error) *error = QCoreApplication::translate("odt", "The document has no main part.");
        return false;
    }
    m_parts.reserve(12);
    m_doc = parse(m_main);
    if (!m_doc) {
        if (error) *error = QCoreApplication::translate("odt", "The document's text can't be read.");
        return false;
    }
    auto related = [&](const char *type) {
        const auto rels = m_pkg.relationshipsOfType(m_main, QString::fromLatin1(type));
        return rels.isEmpty() ? QString() : rels.first().target;
    };
    if (const QString s = related("/odfSettings"); !s.isEmpty() && m_pkg.hasPart(s)) {
        T st;
        if (st.parse(m_pkg.part(s), nullptr))
            for (int c = st.firstChild(st.root()); c >= 0; c = st.next(c))
                if (st.localName(c) == "config-item" && !st.attrAny(c, "name").startsWith(QLatin1String("JeffOfficeBookFold"))) m_odfItems += "<config:config-item config:name=\"" + esc(st.attrAny(c, "name")) + "\" config:type=\"" + esc(st.attrAny(c, "type")) + "\">" + esc(st.text(c), false) + "</config:config-item>";
    }
    if (const QString s = related("/fontTable"); !s.isEmpty() && m_pkg.hasPart(s)) {
        T ft;
        if (ft.parse(m_pkg.part(s), nullptr))
            for (int c = ft.firstChild(ft.root()); c >= 0; c = ft.next(c))
                if (ft.is(c, "font")) {
                    const int fam = ft.child(c, "family"), pit = ft.child(c, "pitch");
                    m_fontKinds.insert(ft.attr(c, "name"), {fam >= 0 ? ft.val(fam) : QString(), pit >= 0 ? ft.val(pit) : QString()});
                }
    }
    if (const QString s = related("/styles"); !s.isEmpty()) m_styles = parse(s);
    if (const QString s = related("/numbering"); !s.isEmpty()) m_numbering = parse(s);
    if (const QString s = related("/settings"); !s.isEmpty()) m_settings = parse(s);
    if (const QString s = related("/footnotes"); !s.isEmpty()) m_footnotes = parse(s);
    if (const QString s = related("/endnotes"); !s.isEmpty()) m_endnotes = parse(s);
    if (const QString s = related("/comments"); !s.isEmpty()) m_comments = parse(s);
    return true;
}

// ---- styles

namespace {

struct Map {
    const char *docx, *odf;
};

const Map kNames[] = {
    {"Normal", "Standard"}, {"heading 1", "Heading 1"}, {"heading 2", "Heading 2"}, {"heading 3", "Heading 3"}, {"heading 4", "Heading 4"}, {"heading 5", "Heading 5"},
    {"heading 6", "Heading 6"}, {"heading 7", "Heading 7"}, {"heading 8", "Heading 8"}, {"heading 9", "Heading 9"}, {"Title", "Title"}, {"Subtitle", "Subtitle"},
    {"Body Text", "Text body"}, {"header", "Header"}, {"footer", "Footer"}, {"footnote text", "Footnote"}, {"endnote text", "Endnote"}, {"caption", "Caption"},
    {"footnote reference", "Footnote Symbol"}, {"endnote reference", "Endnote Symbol"}, {"Hyperlink", "Internet link"}, {"FollowedHyperlink", "Visited Internet Link"},
    {"toc 1", "Contents 1"}, {"toc 2", "Contents 2"}, {"toc 3", "Contents 3"}, {"toc 4", "Contents 4"}, {"toc 5", "Contents 5"}, {"toc 6", "Contents 6"},
    {"toc 7", "Contents 7"}, {"toc 8", "Contents 8"}, {"toc 9", "Contents 9"}, {"TOC Heading", "Contents Heading"}, {"Quote", "Quotations"}, {"Strong", "Strong Emphasis"},
};

} // namespace

QString Writer::odfStyleName(const DStyle &s) const
{
    QString display = s.name.isEmpty() ? s.id : s.name;
    for (const Map &m : kNames)
        if (display == QLatin1String(m.docx)) {
            display = QString::fromLatin1(m.odf);
            break;
        }
    return encodeStyleName(display);
}

void Writer::collectStyles()
{
    if (!m_styles) return;
    const T &t = *m_styles;
    QSet<QString> taken;
    for (int c = t.firstChild(t.root()); c >= 0; c = t.next(c)) {
        if (!t.is(c, "style")) continue;
        DStyle s;
        s.id = t.attr(c, "styleId");
        if (s.id.isEmpty()) continue;
        s.type = t.attr(c, "type");
        s.node = c;
        for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
            if (t.is(k, "name")) s.name = t.val(k);
            else if (t.is(k, "basedOn")) s.basedOn = t.val(k);
            else if (t.is(k, "next")) s.next = t.val(k);
        }
        if (s.name.isEmpty()) s.name = s.id;
        s.odfName = odfStyleName(s);
        // (A list style is not named as the lists of the text name their own, L1, L2...)
        static const QRegularExpression ownListName(QStringLiteral("^L\\d+$"));
        if (s.type == QLatin1String("numbering") && ownListName.match(s.odfName).hasMatch()) s.odfName += QStringLiteral("_list");
        // (Two styles of the same family that map to one name: the second is made different.)
        const QString key = s.type + QLatin1Char('|') + s.odfName;
        if (taken.contains(key)) s.odfName += QStringLiteral("_%1").arg(m_dstyles.size());
        taken.insert(s.type + QLatin1Char('|') + s.odfName);
        if (t.attr(c, "default") == QLatin1String("1") || t.attr(c, "default") == QLatin1String("true")) {
            if (s.type == QLatin1String("paragraph")) m_defaultParaStyle = s.id;
            else if (s.type == QLatin1String("character")) m_defaultCharStyle = s.id;
        }
        m_dstyles.insert(s.id, s);
        m_styleOrder << s.id;
    }
}

QString Writer::themeFont(const QString &theme) const
{
    // The typeface a theme names for a script (the theme part, found from the main part).
    static const QRegularExpression minor(QStringLiteral("<a:minorFont>\\s*<a:latin typeface=\"([^\"]*)\""));
    static const QRegularExpression major(QStringLiteral("<a:majorFont>\\s*<a:latin typeface=\"([^\"]*)\""));
    const auto rels = m_pkg.relationshipsOfType(m_main, QStringLiteral("/theme"));
    if (rels.isEmpty()) return QString();
    const QString xml = QString::fromUtf8(m_pkg.part(rels.first().target));
    const auto m = (theme.startsWith(QLatin1String("major")) ? major : minor).match(xml);
    return m.hasMatch() ? m.captured(1) : QString();
}

QString Writer::themeColor(const QString &name) const
{
    // The color a theme gives a scheme color's name (the theme part, found from the main part): RRGGBB, or nothing.
    static const QHash<QString, QString> slots = {{QStringLiteral("tx1"), QStringLiteral("dk1")}, {QStringLiteral("bg1"), QStringLiteral("lt1")}, {QStringLiteral("tx2"), QStringLiteral("dk2")},
                                                  {QStringLiteral("bg2"), QStringLiteral("lt2")}, {QStringLiteral("hlink"), QStringLiteral("hlink")}, {QStringLiteral("folHlink"), QStringLiteral("folHlink")}};
    const QString slot = slots.value(name, name);
    if (slot.size() > 10 || slot.isEmpty()) return QString();
    if (!m_themeRead) {
        m_themeRead = true;
        const auto rels = m_pkg.relationshipsOfType(m_main, QStringLiteral("/theme"));
        if (!rels.isEmpty()) m_themeXml = QString::fromUtf8(m_pkg.part(rels.first().target));
    }
    const QString &xml = m_themeXml;
    if (xml.isEmpty()) return QString();
    const QRegularExpression re(QStringLiteral("<a:%1>\\s*<a:(?:srgbClr val|sysClr val=\"[^\"]*\" lastClr)=\"([0-9A-Fa-f]{6})\"").arg(slot));
    const auto m = re.match(xml);
    return m.hasMatch() ? m.captured(1).toUpper() : QString();
}

QString Writer::fontNameOf(const QString &family, QString *generic)
{
    if (family.isEmpty()) return QString();
    if (generic && *generic == QLatin1String("system")) {
        // (A font for East Asian or complex script is a face of its own, of the "system" kind, as the other programs name it.)
        const QString face = family + QLatin1Char('1');
        m_systemFaces.insert(face, family);
        if (!m_fontFaces.contains(face)) m_fontFaces.insert(face, QString());
        return face;
    }
    if (!m_fontFaces.contains(family)) m_fontFaces.insert(family, QString());
    return family;
}

QString Writer::shadeColor(const T &t, int shd) const
{
    const QString fill = t.attr(shd, "fill");
    if (fill.isEmpty() || fill == QLatin1String("auto")) return QString();
    const QString val = t.attr(shd, "val");
    if (val == QLatin1String("nil")) return QString();
    const QString hex = hexColorOrEmpty(fill);
    return hex.isEmpty() ? QString() : QStringLiteral("#") + hex;
}

QString Writer::borderValue(const T &t, int side, int *space, QString *lineWidth) const
{
    const QString val = t.attr(side, "val");
    if (val.isEmpty()) return QString();
    if (val == QLatin1String("nil") || val == QLatin1String("none")) return QStringLiteral("none");
    const double pt = std::max(0.25, std::min(12.0, t.attr(side, "sz").toDouble() / 8.0));
    QString color = t.attr(side, "color");
    color = color.isEmpty() || color == QLatin1String("auto") ? QStringLiteral("#000000") : QStringLiteral("#") + (hexColorOrEmpty(color).isEmpty() ? QStringLiteral("000000") : hexColorOrEmpty(color));
    QString style = QStringLiteral("solid");
    if (val == QLatin1String("double")) style = QStringLiteral("double");
    else if (val == QLatin1String("dotted")) style = QStringLiteral("dotted");
    else if (val.startsWith(QLatin1String("dash")) || val == QLatin1String("dotDash") || val == QLatin1String("dotDotDash")) style = QStringLiteral("dashed");   // (the format has no dash-dot border line, ODF 1.3 part 3 section 20.183)
    if (space) *space = t.attr(side, "space").toInt();
    if (lineWidth && style == QLatin1String("double")) {
        const QString third = QString::number(pt / 3.0, 'f', 3) + QStringLiteral("pt");
        *lineWidth = third + QLatin1Char(' ') + third + QLatin1Char(' ') + third;
    }
    return QString::number(pt, 'f', 3) + QStringLiteral("pt ") + style + QLatin1Char(' ') + color;
}

QByteArray Writer::bordersAttrs(const T &t, int parent, bool paragraph)
{
    QByteArray x;
    static const char *const sides[][2] = {{"top", "top"}, {"left", "left"}, {"bottom", "bottom"}, {"right", "right"}};
    for (const auto &s : sides) {
        int side = t.child(parent, s[0]);
        if (side < 0 && std::strcmp(s[0], "left") == 0) side = t.child(parent, "start");
        if (side < 0 && std::strcmp(s[0], "right") == 0) side = t.child(parent, "end");
        if (side < 0) continue;
        int space = 0;
        QString lw;
        const QString v = borderValue(t, side, &space, &lw);
        if (v.isEmpty()) continue;
        if (paragraph) {
            // (Paragraph borders as the standard has them, ECMA-376 Part 1 section 17.3.1.24: the line styles the format has no word for become single lines, a theme color its plain color.)
            const QString val = t.attr(side, "val");
            if (val == QLatin1String("dotDash") || val == QLatin1String("dotDotDash") || val == QLatin1String("dashSmallGap"))
                left(QCoreApplication::translate("odt", "dash-dot and short-dash paragraph border lines (saved as dashed lines)"));
            else if (val != QLatin1String("single") && val != QLatin1String("double") && val != QLatin1String("dotted") && !val.startsWith(QLatin1String("dash")) && val != QLatin1String("nil") && val != QLatin1String("none"))
                left(QCoreApplication::translate("odt", "paragraph border lines other than single, double, dotted, and dashed (saved as single lines)"));
            if (!t.attr(side, "themeColor").isEmpty()) left(QCoreApplication::translate("odt", "theme colors of paragraph borders and shading (saved as the colors they show)"));
        }
        x += " fo:border-" + QByteArray(s[1]) + "=\"" + v.toUtf8() + "\"";
        if (!lw.isEmpty()) x += " style:border-line-width-" + QByteArray(s[1]) + "=\"" + lw.toUtf8() + "\"";
        if (paragraph && v != QLatin1String("none")) x += " fo:padding-" + QByteArray(s[1]) + "=\"" + QByteArray::number(std::max(0, std::min(space, 31))) + "pt\"";
    }
    if (paragraph && t.child(parent, "bar") >= 0) left(QCoreApplication::translate("odt", "the bar beside a paragraph (not saved)"));
    return x;
}

// The attributes of a string of them (` name="value"` each) with no name twice, as XML needs: the last one stated wins (a run's properties may repeat an element, as <w:i/> twice).
static QByteArray withoutRepeatedAttributes(const QByteArray &attrs)
{
    QList<std::pair<QByteArray, QByteArray>> list;
    qsizetype p = 0;
    bool repeated = false;
    while (p < attrs.size()) {
        const qsizetype eq = attrs.indexOf("=\"", p);
        const qsizetype close = eq < 0 ? -1 : attrs.indexOf('"', eq + 2);
        if (close < 0) return attrs;
        const QByteArray name = attrs.mid(p, eq - p).trimmed();
        const QByteArray whole = attrs.mid(eq, close + 1 - eq);
        bool found = false;
        for (auto &a : list)
            if (a.first == name) {
                a.second = whole;
                found = repeated = true;
            }
        if (!found) list.append({name, whole});
        p = close + 1;
    }
    if (!repeated) return attrs;
    QByteArray out;
    for (const auto &a : std::as_const(list)) out += " " + a.first + a.second;
    return out;
}

QByteArray Writer::textAttrs(const T &t, int rPr)
{
    QByteArray x;
    if (rPr < 0) return x;
    // The OpenType choices of the run, as the list of features CSS writes (at most twenty sets of a list are read).
    QStringList features;
    auto feature = [&](const char *tag, bool on) { features << QLatin1Char('"') + QLatin1String(tag) + QLatin1String(on ? "\" 1" : "\" 0"); };
    auto on = [&](int n) {
        const QString v = t.val(n);
        return v.isEmpty() || v == QLatin1String("1") || v == QLatin1String("true") || v == QLatin1String("on");
    };
    for (int c = t.firstChild(rPr); c >= 0; c = t.next(c)) {
        const QByteArray name = t.localName(c);
        if (name == "rFonts") {
            auto face = [&](const char *a, const char *theme) {
                QString f = t.attr(c, a);
                if (f.isEmpty() && t.has(c, theme)) f = themeFont(t.attr(c, theme));
                return f;
            };
            const QString ascii = face("ascii", "asciiTheme"), hAnsi = face("hAnsi", "hAnsiTheme"), east = face("eastAsia", "eastAsiaTheme"), cs = face("cs", "cstheme");
            const QString latin = !ascii.isEmpty() ? ascii : hAnsi;
            if (!latin.isEmpty()) x += " style:font-name=\"" + esc(fontNameOf(latin)) + "\"";
            if (!east.isEmpty()) x += " style:font-name-asian=\"" + esc(fontNameOf(east)) + "\"";
            if (!cs.isEmpty()) x += " style:font-name-complex=\"" + esc(fontNameOf(cs)) + "\"";
        } else if (name == "b") x += on(c) ? " fo:font-weight=\"bold\" style:font-weight-asian=\"bold\" style:font-weight-complex=\"bold\"" : " fo:font-weight=\"normal\" style:font-weight-asian=\"normal\" style:font-weight-complex=\"normal\"";
        else if (name == "i") x += on(c) ? " fo:font-style=\"italic\" style:font-style-asian=\"italic\" style:font-style-complex=\"italic\"" : " fo:font-style=\"normal\" style:font-style-asian=\"normal\" style:font-style-complex=\"normal\"";
        else if (name == "ligatures") {
            if (const int kinds = tp::ot::ligatureKindsOfName(t.attrAny(c, "val")); kinds >= 0) {
                feature("liga", kinds & tp::ot::kLigStandard);
                feature("clig", kinds & tp::ot::kLigContextual);
                feature("hlig", kinds & tp::ot::kLigHistorical);
                feature("dlig", kinds & tp::ot::kLigDiscretionary);
            }
        } else if (name == "numForm") {
            const QString v = t.attrAny(c, "val");
            if (v == QLatin1String("lining")) feature("lnum", true);
            else if (v == QLatin1String("oldStyle")) feature("onum", true);
        } else if (name == "numSpacing") {
            const QString v = t.attrAny(c, "val");
            if (v == QLatin1String("proportional")) feature("pnum", true);
            else if (v == QLatin1String("tabular")) feature("tnum", true);
        } else if (name == "stylisticSets") {
            int seen = 0;
            for (int s = t.firstChild(c); s >= 0 && seen < tp::ot::kMostStylisticSet; s = t.next(s), ++seen) {
                if (t.localName(s) != "styleSet") continue;
                const int id = t.attrAny(s, "id").toInt();
                const QString v = t.attrAny(s, "val");
                if (id >= 1 && id <= tp::ot::kMostStylisticSet && (v.isEmpty() || v == QLatin1String("1") || v == QLatin1String("true") || v == QLatin1String("on")))
                    feature(QByteArray("ss" + QByteArray::number(id).rightJustified(2, '0')).constData(), true);
            }
        } else if (name == "cntxtAlts") {
            const QString v = t.attrAny(c, "val");
            feature("calt", v.isEmpty() || v == QLatin1String("1") || v == QLatin1String("true") || v == QLatin1String("on"));
        } else if (name == "caps") x += on(c) ? " fo:text-transform=\"uppercase\"" : " fo:text-transform=\"none\"";
        else if (name == "smallCaps") x += on(c) ? " fo:font-variant=\"small-caps\"" : " fo:font-variant=\"normal\"";
        else if (name == "strike") x += on(c) ? " style:text-line-through-style=\"solid\" style:text-line-through-type=\"single\"" : " style:text-line-through-style=\"none\"";
        else if (name == "dstrike") x += on(c) ? " style:text-line-through-style=\"solid\" style:text-line-through-type=\"double\"" : "";
        else if (name == "vanish") x += on(c) ? " text:display=\"none\"" : "";
        else if (name == "shadow") x += on(c) ? " fo:text-shadow=\"1pt 1pt\"" : "";
        else if (name == "emboss") x += on(c) ? " style:font-relief=\"embossed\"" : "";
        else if (name == "imprint") x += on(c) ? " style:font-relief=\"engraved\"" : "";
        else if (name == "color") {
            const QString v = t.val(c);
            if (v == QLatin1String("auto")) x += " style:use-window-font-color=\"true\"";
            else if (!hexColorOrEmpty(v).isEmpty()) x += " fo:color=\"#" + hexColorOrEmpty(v).toUtf8() + "\"";
        } else if (name == "spacing") {
            bool ok = false;
            const qint64 tw = t.val(c).toLongLong(&ok);
            if (ok) x += " fo:letter-spacing=\"" + inchesFromTwips(double(tw)).toUtf8() + "\"";
        } else if (name == "w") {
            const int v = t.val(c).toInt();
            if (v >= 1 && v <= 600) x += " style:text-scale=\"" + num(v) + "%\"";
        } else if (name == "kern") {
            // (The format kerns or does not; the size it starts at is kept as ours.)
            const int v = t.val(c).toInt();
            if (v > 0 && v <= 3276) x += " style:letter-kerning=\"true\" jo:kern-size=\"" + num(v) + "\"";
        } else if (name == "sz") {
            const double v = t.val(c).toDouble();
            if (v >= 2 && v <= 3276) x += " fo:font-size=\"" + QByteArray::number(v / 2.0) + "pt\" style:font-size-asian=\"" + QByteArray::number(v / 2.0) + "pt\"";
        } else if (name == "szCs") {
            const double v = t.val(c).toDouble();
            if (v >= 2 && v <= 3276) x += " style:font-size-complex=\"" + QByteArray::number(v / 2.0) + "pt\"";
        } else if (name == "highlight") {
            static const QHash<QString, QString> colors = {{QStringLiteral("yellow"), QStringLiteral("FFFF00")}, {QStringLiteral("green"), QStringLiteral("00FF00")},
                                                           {QStringLiteral("cyan"), QStringLiteral("00FFFF")},   {QStringLiteral("magenta"), QStringLiteral("FF00FF")},
                                                           {QStringLiteral("blue"), QStringLiteral("0000FF")},   {QStringLiteral("red"), QStringLiteral("FF0000")},
                                                           {QStringLiteral("darkBlue"), QStringLiteral("000080")}, {QStringLiteral("darkCyan"), QStringLiteral("008080")},
                                                           {QStringLiteral("darkGreen"), QStringLiteral("008000")}, {QStringLiteral("darkMagenta"), QStringLiteral("800080")},
                                                           {QStringLiteral("darkRed"), QStringLiteral("800000")}, {QStringLiteral("darkYellow"), QStringLiteral("808000")},
                                                           {QStringLiteral("darkGray"), QStringLiteral("808080")}, {QStringLiteral("lightGray"), QStringLiteral("C0C0C0")},
                                                           {QStringLiteral("black"), QStringLiteral("000000")}, {QStringLiteral("white"), QStringLiteral("FFFFFF")}};
            const QString v = t.val(c);
            if (v == QLatin1String("none")) x += " fo:background-color=\"transparent\"";
            else if (colors.contains(v)) x += " fo:background-color=\"#" + colors.value(v).toLatin1() + "\"";
        } else if (name == "shd") {
            const QString c2 = shadeColor(t, c);
            if (!c2.isEmpty() && !x.contains("fo:background-color")) x += " fo:background-color=\"" + c2.toUtf8() + "\"";
        } else if (name == "u") {
            const QString v = t.val(c);
            if (v == QLatin1String("none")) x += " style:text-underline-style=\"none\"";
            else if (!v.isEmpty()) {
                QByteArray style = "solid", type = "single", width;
                if (v == QLatin1String("double")) type = "double";
                else if (v == QLatin1String("thick")) width = "bold";
                else if (v.startsWith(QLatin1String("dotted"))) style = "dotted";
                else if (v == QLatin1String("dash") || v == QLatin1String("dashedHeavy")) style = "dash";
                else if (v.startsWith(QLatin1String("dashLong"))) style = "long-dash";
                else if (v == QLatin1String("dotDash") || v == QLatin1String("dashDotHeavy")) style = "dot-dash";
                else if (v == QLatin1String("dotDotDash") || v == QLatin1String("dashDotDotHeavy")) style = "dot-dot-dash";
                else if (v.startsWith(QLatin1String("wav"))) style = "wave";
                if (v.endsWith(QLatin1String("Heavy"))) width = "bold";
                x += " style:text-underline-style=\"" + style + "\" style:text-underline-type=\"" + type + "\"" + (width.isEmpty() ? QByteArray() : " style:text-underline-width=\"" + width + "\"");
                const QString col = t.attr(c, "color");
                if (!hexColorOrEmpty(col).isEmpty()) x += " style:text-underline-color=\"#" + hexColorOrEmpty(col).toUtf8() + "\"";
                else x += " style:text-underline-color=\"font-color\"";
            }
        } else if (name == "vertAlign") {
            const QString v = t.val(c);
            if (v == QLatin1String("superscript")) x += " style:text-position=\"super 58%\"";
            else if (v == QLatin1String("subscript")) x += " style:text-position=\"sub 58%\"";
            else if (v == QLatin1String("baseline")) x += " style:text-position=\"0% 100%\"";
        } else if (name == "position") {
            const double v = t.val(c).toDouble();
            if (v != 0 && std::abs(v) < 1000) x += " style:text-position=\"" + QByteArray::number(v > 0 ? 33 : -33) + "% 100%\"";
        } else if (name == "lang") {
            auto split = [&](const QString &tag, const char *langAttr, const char *countryAttr) {
                if (tag.isEmpty()) return QByteArray();
                const QStringList parts = tag.split(QLatin1Char('-'));
                QByteArray r = " " + QByteArray(langAttr) + "=\"" + esc(parts.value(0)) + "\"";
                if (parts.size() > 1 && parts[1].size() == 2) r += " " + QByteArray(countryAttr) + "=\"" + esc(parts[1].toUpper()) + "\"";
                return r;
            };
            x += split(t.attr(c, "val"), "fo:language", "fo:country");
            x += split(t.attr(c, "eastAsia"), "style:language-asian", "style:country-asian");
            x += split(t.attr(c, "bidi"), "style:language-complex", "style:country-complex");
        }
    }
    if (!features.isEmpty()) x += " fo:font-feature-settings=\"" + features.join(QLatin1String(", ")).replace(QLatin1Char('"'), QLatin1String("&quot;")).toUtf8() + "\"";
    return withoutRepeatedAttributes(x);
}

QByteArray Writer::paragraphAttrs(const T &t, int pPr, bool inStyle, bool *breakBefore, QByteArray *tabs, int *outline, QByteArray *textAttrs)
{
    Q_UNUSED(inStyle);
    QByteArray x;
    if (pPr < 0) return x;
    auto on = [&](int n) {
        const QString v = t.val(n);
        return v.isEmpty() || v == QLatin1String("1") || v == QLatin1String("true") || v == QLatin1String("on");
    };
    for (int c = t.firstChild(pPr); c >= 0; c = t.next(c)) {
        const QByteArray name = t.localName(c);
        if (name == "jc") {
            const QString v = t.val(c);
            const char *a = v == QLatin1String("center") ? "center" : v == QLatin1String("both") || v == QLatin1String("distribute") ? "justify" : (v == QLatin1String("right") || v == QLatin1String("end")) ? "end" : "start";
            x += QByteArray(" fo:text-align=\"") + a + "\"";
        } else if (name == "spacing") {
            // (automatic spacing is the 14 points a paragraph from a web page has; it stands in for what the paragraph states, and a paragraph that says it is not automatic states its own)
            const auto automatic = [&](const char *attribute) {
                const QString v = t.attr(c, attribute);
                return v == QLatin1String("1") || v == QLatin1String("true") || v == QLatin1String("on");
            };
            if (automatic("beforeAutospacing")) x += " fo:margin-top=\"" + inchesFromTwips(280).toUtf8() + "\"";
            else if (t.has(c, "before")) x += " fo:margin-top=\"" + inchesFromTwips(t.attr(c, "before").toDouble()).toUtf8() + "\"";
            if (automatic("afterAutospacing")) x += " fo:margin-bottom=\"" + inchesFromTwips(280).toUtf8() + "\"";
            else if (t.has(c, "after")) x += " fo:margin-bottom=\"" + inchesFromTwips(t.attr(c, "after").toDouble()).toUtf8() + "\"";
            if (t.has(c, "line")) {
                const double line = t.attr(c, "line").toDouble();
                const QString rule = t.attr(c, "lineRule");
                if (line > 0) {
                    if (rule == QLatin1String("exact")) x += " fo:line-height=\"" + inchesFromTwips(line).toUtf8() + "\"";
                    else if (rule == QLatin1String("atLeast")) x += " style:line-height-at-least=\"" + inchesFromTwips(line).toUtf8() + "\"";
                    else x += " fo:line-height=\"" + QByteArray::number(line / 240.0 * 100.0, 'g', 7) + "%\"";   // (not rounded to a whole percent: 227 twentieths of a point is 94.58333%, which comes back as 227)
                }
            }
        } else if (name == "ind") {
            const QString left = t.has(c, "left") ? t.attr(c, "left") : t.attr(c, "start"), right = t.has(c, "right") ? t.attr(c, "right") : t.attr(c, "end");
            if (!left.isEmpty()) x += " fo:margin-left=\"" + inchesFromTwips(left.toDouble()).toUtf8() + "\"";
            if (!right.isEmpty()) x += " fo:margin-right=\"" + inchesFromTwips(right.toDouble()).toUtf8() + "\"";
            if (t.has(c, "hanging") && t.attr(c, "hanging").toDouble() != 0) x += " fo:text-indent=\"" + inchesFromTwips(-t.attr(c, "hanging").toDouble()).toUtf8() + "\"";
            else if (t.has(c, "firstLine")) x += " fo:text-indent=\"" + inchesFromTwips(t.attr(c, "firstLine").toDouble()).toUtf8() + "\"";
            else if (t.has(c, "hanging")) x += " fo:text-indent=\"0in\"";
        } else if (name == "contextualSpacing") x += on(c) ? " style:contextual-spacing=\"true\"" : " style:contextual-spacing=\"false\"";
        else if (name == "suppressAutoHyphens") {
            if (textAttrs) *textAttrs += on(c) ? " fo:hyphenate=\"false\"" : " fo:hyphenate=\"true\"";
        }
        else if (name == "suppressLineNumbers") x += on(c) ? " text:number-lines=\"false\"" : " text:number-lines=\"true\"";
        else if (name == "keepNext") x += on(c) ? " fo:keep-with-next=\"always\"" : " fo:keep-with-next=\"auto\"";
        else if (name == "keepLines") x += on(c) ? " fo:keep-together=\"always\"" : " fo:keep-together=\"auto\"";
        else if (name == "pageBreakBefore") {
            if (on(c) && breakBefore) *breakBefore = true;
            else if (on(c)) x += " fo:break-before=\"page\"";
        } else if (name == "widowControl") x += on(c) ? " fo:orphans=\"2\" fo:widows=\"2\"" : " fo:orphans=\"0\" fo:widows=\"0\"";
        else if (name == "bidi") x += on(c) ? " style:writing-mode=\"rl-tb\"" : "";
        else if (name == "shd") {
            QString col = shadeColor(t, c);
            const QString val = t.attr(c, "val");
            if (col.isEmpty() && val == QLatin1String("solid") && !hexColorOrEmpty(t.attr(c, "color")).isEmpty()) col = QStringLiteral("#") + hexColorOrEmpty(t.attr(c, "color"));   // (a solid fill is the color of the ink)
            if (!col.isEmpty()) x += " fo:background-color=\"" + col.toUtf8() + "\"";
            if (val.startsWith(QLatin1String("pct")) || val.startsWith(QLatin1String("horz")) || val.startsWith(QLatin1String("vert")) || val.startsWith(QLatin1String("diag")) || val.startsWith(QLatin1String("thin")) || val.startsWith(QLatin1String("reverse")))
                left(QCoreApplication::translate("odt", "shading patterns (saved as a plain fill)"));
            if (!t.attr(c, "themeFill").isEmpty()) left(QCoreApplication::translate("odt", "theme colors of paragraph borders and shading (saved as the colors they show)"));
        } else if (name == "pBdr") x += bordersAttrs(t, c, true);
        else if (name == "outlineLvl") {
            if (outline) *outline = t.val(c).toInt() + 1;
        } else if (name == "tabs" && tabs) {
            QByteArray tx, bars;
            int barCount = 0;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
                if (!t.is(k, "tab")) continue;
                const QString val = t.attr(k, "val");
                if (val == QLatin1String("clear") || !t.has(k, "pos")) continue;
                if (val == QLatin1String("bar")) {   // (no stop in ODF: a list of places of ours, as many as the program keeps)
                    if (++barCount <= 64) bars += (bars.isEmpty() ? "" : " ") + QByteArray::number(qint64(t.attr(k, "pos").toDouble()));
                    continue;
                }
                const char *type = val == QLatin1String("center") ? "center" : val == QLatin1String("right") || val == QLatin1String("end") ? "right" : val == QLatin1String("decimal") ? "char" : "left";
                tx += "<style:tab-stop style:position=\"" + inchesFromTwips(t.attr(k, "pos").toDouble()).toUtf8() + "\" style:type=\"" + type + "\"";
                if (std::strcmp(type, "char") == 0) tx += " style:char=\".\"";
                const QString lead = t.attr(k, "leader");
                if (lead == QLatin1String("dot")) tx += " style:leader-style=\"dotted\" style:leader-text=\".\"";
                else if (lead == QLatin1String("hyphen")) tx += " style:leader-style=\"solid\" style:leader-text=\"-\"";
                else if (lead == QLatin1String("underscore") || lead == QLatin1String("heavy")) tx += " style:leader-style=\"solid\" style:leader-text=\"_\"";
                tx += "/>";
            }
            if (!tx.isEmpty()) *tabs = "<style:tab-stops>" + tx + "</style:tab-stops>";
            if (!bars.isEmpty()) x += " jo:bar-tabs=\"" + bars + "\"";
        }
    }
    return x;
}

QByteArray Writer::defaultStyles()
{
    QByteArray x;
    // The document's defaults.
    QByteArray pAttrs, tAttrs, tabs;
    if (m_styles) {
        const T &t = *m_styles;
        const int dd = t.child(t.root(), "docDefaults");
        if (dd >= 0) {
            const int rd = t.child(dd, "rPrDefault"), pd = t.child(dd, "pPrDefault");
            if (rd >= 0) tAttrs = textAttrs(t, t.child(rd, "rPr"));
            if (pd >= 0) pAttrs = paragraphAttrs(t, t.child(pd, "pPr"), true, nullptr, &tabs, nullptr, &tAttrs);
        }
    }
    if (!tAttrs.contains("fo:font-size")) tAttrs += " fo:font-size=\"10pt\"";
    QByteArray tabDistance;
    if (m_settings) {
        const int dt = m_settings->child(m_settings->root(), "defaultTabStop");
        if (dt >= 0) tabDistance = " style:tab-stop-distance=\"" + inchesFromTwips(m_settings->val(dt).toDouble()).toUtf8() + "\"";
    }
    // Automatic hyphenation, and how many lines in a row may end in a hyphen.
    if (m_settings) {
        const int root = m_settings->root(), hy = m_settings->child(root, "autoHyphenation");
        const QString flag = hy >= 0 ? m_settings->val(hy) : QString();
        if (hy >= 0 && (flag.isEmpty() || flag == QLatin1String("1") || flag == QLatin1String("true") || flag == QLatin1String("on"))) {
            if (!tAttrs.contains("fo:hyphenate=")) tAttrs += " fo:hyphenate=\"true\"";
            const int limit = m_settings->child(root, "consecutiveHyphenLimit");
            if (limit >= 0 && m_settings->val(limit).toInt() > 0 && m_settings->val(limit).toInt() <= 1000) pAttrs += " fo:hyphenation-ladder-count=\"" + num(m_settings->val(limit).toInt()) + "\"";
        }
    }
    x += "<style:default-style style:family=\"paragraph\"><style:paragraph-properties" + pAttrs + tabDistance + "/><style:text-properties" + tAttrs + "/></style:default-style>";
    x += "<style:default-style style:family=\"table-row\"><style:table-row-properties fo:keep-together=\"auto\"/></style:default-style>";
    return x;
}

QByteArray Writer::stylesPart()
{
    QByteArray x;
    x += defaultStyles();
    bool standard = false;
    for (const QString &id : std::as_const(m_styleOrder)) {
        const DStyle &s = m_dstyles[id];
        const bool paragraph = s.type == QLatin1String("paragraph"), character = s.type == QLatin1String("character");
        if (!paragraph && !character) continue;
        if (character && id == m_defaultCharStyle) continue;
        const T &t = *m_styles;
        if (paragraph && s.odfName == QLatin1String("Standard")) standard = true;
        QString display = s.name;
        for (const Map &m : kNames)
            if (display == QLatin1String(m.docx)) display = QString::fromLatin1(m.odf);
        x += "<style:style style:name=\"" + esc(s.odfName) + "\" style:display-name=\"" + esc(display) + "\" style:family=\"" + (paragraph ? "paragraph" : "text") + "\"";
        if (!s.basedOn.isEmpty() && m_dstyles.contains(s.basedOn) && s.basedOn != m_defaultCharStyle) x += " style:parent-style-name=\"" + esc(m_dstyles[s.basedOn].odfName) + "\"";
        if (paragraph && !s.next.isEmpty() && m_dstyles.contains(s.next)) x += " style:next-style-name=\"" + esc(m_dstyles[s.next].odfName) + "\"";
        QByteArray pAttrs, tabs;
        int outline = 0;
        int pPr = t.child(s.node, "pPr"), rPr = t.child(s.node, "rPr");
        QByteArray hyphenation;
        if (paragraph) pAttrs = paragraphAttrs(t, pPr, true, nullptr, &tabs, &outline, &hyphenation);
        // A style whose paragraphs are numbered: the list style it names.
        QByteArray listAttr;
        if (paragraph && pPr >= 0) {
            const int np = t.child(pPr, "numPr");
            if (np >= 0) {
                const int idn = t.child(np, "numId");
                const int numId = idn >= 0 ? t.val(idn).toInt() : -1;
                if (numId > 0 && m_numDefs.contains(numId)) {
                    listAttr = " style:list-style-name=\"" + listNameFor(numId) + "\"";
                }
            }
        }
        if (paragraph && outline > 0 && outline <= 10) x += " style:default-outline-level=\"" + num(outline) + "\"";
        x += " style:class=\"" + QByteArray(paragraph ? (outline > 0 ? "text" : "text") : "text") + "\"";
        x += listAttr + ">";
        if (paragraph && (!pAttrs.isEmpty() || !tabs.isEmpty())) x += "<style:paragraph-properties" + pAttrs + (tabs.isEmpty() ? "/>" : ">" + tabs + "</style:paragraph-properties>");
        const QByteArray tAttrs = textAttrs(t, rPr) + hyphenation;
        if (!tAttrs.isEmpty()) x += "<style:text-properties" + tAttrs + "/>";
        x += "</style:style>";
    }
    // The list styles: each numbering style's definition, by the name the styles of paragraphs and the lists name it.
    {
        QList<int> ids = m_abstracts.keys();
        std::sort(ids.begin(), ids.end());
        int written = 0;
        for (int id : std::as_const(ids)) {
            const AbstractDef &def = m_abstracts[id];
            if (def.styleLink.isEmpty() || def.styled != def.styleLink || !m_dstyles.contains(def.styleLink) || m_dstyles[def.styleLink].type != QLatin1String("numbering")) continue;
            if (++written > wml::kMostListStyles) break;
            const DStyle &s = m_dstyles[def.styleLink];
            x += listLevelsXml("<text:list-style style:name=\"" + esc(s.odfName) + "\" style:display-name=\"" + esc(s.name) + "\">", def, nullptr);
        }
    }
    if (!standard) x = "<style:style style:name=\"Standard\" style:family=\"paragraph\" style:class=\"text\"/>" + x;
    // The styles a frame and a picture are given.
    x += "<style:style style:name=\"Graphics\" style:family=\"graphic\"><style:graphic-properties text:anchor-type=\"paragraph\" svg:x=\"0in\" svg:y=\"0in\" style:wrap=\"none\" "
         "style:vertical-pos=\"top\" style:vertical-rel=\"paragraph\" style:horizontal-pos=\"center\" style:horizontal-rel=\"paragraph\"/></style:style>";
    x += "<style:style style:name=\"Frame\" style:family=\"graphic\"><style:graphic-properties text:anchor-type=\"paragraph\" svg:x=\"0in\" svg:y=\"0in\" fo:margin-left=\"0.0791in\" "
         "fo:margin-right=\"0.0791in\" fo:margin-top=\"0.0791in\" fo:margin-bottom=\"0.0791in\" style:wrap=\"parallel\" style:number-wrapped-paragraphs=\"no-limit\" "
         "style:vertical-pos=\"top\" style:vertical-rel=\"paragraph-content\" style:horizontal-pos=\"center\" style:horizontal-rel=\"paragraph-content\"/></style:style>";
    // The marker styles of the line ends the document uses (in the order of their names: a file is the same bytes whatever the order of a hash).
    static const QMap<QByteArray, QByteArray> markers = {
        {"Open arrow", "svg:viewBox=\"0 0 20 30\" svg:d=\"M10 0l10 30h-3l-7-20-7 20h-3z\""},
        {"Diamond", "svg:viewBox=\"0 0 20 20\" svg:d=\"M10 0l10 10-10 10-10-10z\""},
        {"Oval", "svg:viewBox=\"0 0 20 20\" svg:d=\"M10 0c5.5 0 10 4.5 10 10s-4.5 10-10 10S0 15.5 0 10 4.5 0 10 0z\""},
        {"Stealth", "svg:viewBox=\"0 0 20 30\" svg:d=\"M10 0l10 30-10-8-10 8z\""},
        {"Triangle", "svg:viewBox=\"0 0 20 30\" svg:d=\"M10 0l10 30H0z\""}};
    QList<QByteArray> used = m_markersUsed.values();
    std::sort(used.begin(), used.end());
    for (const QByteArray &name : std::as_const(used)) x += "<draw:marker draw:name=\"" + name + "\" " + markers.value(name) + "/>";
    return x;
}

// ---- numbering

void Writer::collectNumbering()
{
    if (!m_numbering) return;
    const T &t = *m_numbering;
    for (int c = t.firstChild(t.root()); c >= 0; c = t.next(c)) {
        if (t.is(c, "abstractNum")) {
            AbstractDef def;
            for (int l = t.firstChild(c); l >= 0; l = t.next(l)) {
                if (!t.is(l, "lvl")) continue;
                const int ilvl = t.attr(l, "ilvl").toInt();
                if (ilvl < 0 || ilvl > 8) continue;
                LevelDef &ld = def.level[ilvl];
                ld.defined = true;
                for (int k = t.firstChild(l); k >= 0; k = t.next(k)) {
                    if (t.is(k, "start")) ld.start = t.val(k).toInt();
                    else if (t.is(k, "numFmt")) ld.fmt = t.val(k);
                    else if (t.is(k, "lvlText")) ld.text = t.val(k);
                    else if (t.is(k, "lvlJc")) ld.jc = t.val(k);
                    else if (t.is(k, "suff")) ld.suff = t.val(k);
                    else if (t.is(k, "rPr")) ld.rPr = k;
                    else if (t.is(k, "pPr")) {
                        const int ind = t.child(k, "ind");
                        if (ind >= 0) {
                            ld.left = clampedInt(t.has(ind, "left") ? t.attr(ind, "left").toDouble() : t.attr(ind, "start").toDouble());
                            ld.hanging = clampedInt(t.attr(ind, "hanging").toDouble());
                            if (t.has(ind, "firstLine") && ld.hanging == 0) ld.hanging = -clampedInt(t.attr(ind, "firstLine").toDouble());
                        }
                    }
                }
            }
            for (int l = t.firstChild(c); l >= 0; l = t.next(l)) {
                if (t.is(l, "styleLink")) def.styleLink = t.val(l);
                else if (t.is(l, "numStyleLink")) def.numStyleLink = t.val(l);
            }
            m_abstracts.insert(t.attr(c, "abstractNumId").toInt(), def);
        } else if (t.is(c, "num")) {
            NumDef nd;
            for (int i = 0; i < 9; ++i) nd.startOverride[i] = -1;
            const int an = t.child(c, "abstractNumId");
            nd.abstractId = an >= 0 ? t.val(an).toInt() : -1;
            for (int o = t.firstChild(c); o >= 0; o = t.next(o)) {
                if (!t.is(o, "lvlOverride")) continue;
                const int ilvl = t.attr(o, "ilvl").toInt();
                if (ilvl < 0 || ilvl > 8) continue;
                const int so = t.child(o, "startOverride");
                if (so >= 0) nd.startOverride[ilvl] = t.val(so).toInt();
            }
            m_numDefs.insert(t.attr(c, "numId").toInt(), nd);
        }
    }
    // A definition that names a numbering style (w:numStyleLink) has the levels of the definition that carries it (w:styleLink), through at most 16 of them; a ring, or a longer chain, is refused
    // (the definition keeps the levels it has). At most kMostListStyles styles are taken.
    QHash<QString, int> carrier;
    QList<int> ids = m_abstracts.keys();
    std::sort(ids.begin(), ids.end());
    for (int id : std::as_const(ids)) {
        const QString &link = m_abstracts[id].styleLink;
        if (!link.isEmpty() && carrier.size() < wml::kMostListStyles && !carrier.contains(link)) carrier.insert(link, id);
    }
    for (int id : std::as_const(ids)) {
        AbstractDef &def = m_abstracts[id];
        if (def.numStyleLink.isEmpty()) {
            if (carrier.value(def.styleLink, -1) == id) def.styled = def.styleLink;
            continue;
        }
        int at = id;
        bool refused = false;
        for (int hops = 0; !m_abstracts[at].numStyleLink.isEmpty(); ++hops) {
            const int next = carrier.value(m_abstracts[at].numStyleLink, -1);
            if (next < 0 || next == at) break;
            if (hops >= wml::kMostStyleLinks || next == id) {
                refused = true;
                break;
            }
            at = next;
        }
        if (refused || at == id) continue;
        const AbstractDef target = m_abstracts[at];
        for (int lv = 0; lv < 9; ++lv) def.level[lv] = target.level[lv];
        def.styled = target.styleLink;
    }
}

namespace {

QString bulletFor(const QString &text)
{
    if (text.isEmpty()) return QStringLiteral("•");
    const ushort u = text[0].unicode();
    switch (u) {
    case 0xF0B7: return QStringLiteral("•");
    case 0xF0A7: return QStringLiteral("▪");
    case 0xF0D8: return QStringLiteral("➢");
    case 0xF0FC: return QStringLiteral("✔");
    case 0xF076: return QStringLiteral("❖");
    case 0xF0A8: return QStringLiteral("◻");
    case 'o': return QStringLiteral("◦");
    default: break;
    }
    if (u >= 0xE000 && u <= 0xF8FF) return QStringLiteral("•");
    if (u < 0x20) return QStringLiteral("•");
    return text.left(1);
}

} // namespace

QByteArray Writer::listStyleXml(int numId)
{
    const NumDef nd = m_numDefs.value(numId);
    return listLevelsXml("<text:list-style style:name=\"L" + num(numId) + "\">", m_abstracts.value(nd.abstractId), nd.startOverride);
}

QByteArray Writer::listNameFor(int numId, bool *styled)
{
    if (styled) *styled = false;
    const NumDef nd = m_numDefs.value(numId);
    const AbstractDef def = m_abstracts.value(nd.abstractId);
    if (!def.styled.isEmpty() && m_dstyles.contains(def.styled) && m_dstyles[def.styled].type == QLatin1String("numbering")) {
        bool keeps = true;
        for (int lv = 0; lv < 9; ++lv)
            if (nd.startOverride[lv] >= 0 && nd.startOverride[lv] != std::max(0, def.level[lv].start)) keeps = false;
        if (keeps) {
            if (styled) *styled = true;
            return esc(m_dstyles[def.styled].odfName);
        }
    }
    m_numsUsed.insert(numId);
    return "L" + num(numId);
}

QByteArray Writer::listLevelsXml(const QByteArray &head, const AbstractDef &def, const int *startOverride)
{
    QByteArray x = head;
    for (int lv = 0; lv < 9; ++lv) {
        LevelDef l = def.level[lv];
        if (!l.defined) {
            l.defined = true;
            l.fmt = QStringLiteral("bullet");
            l.text = QStringLiteral("•");
            l.left = 720 * (lv + 1);
            l.hanging = 360;
        }
        const QByteArray indent = "<style:list-level-properties text:list-level-position-and-space-mode=\"label-alignment\"><style:list-level-label-alignment text:label-followed-by=\"" +
                                  QByteArray(l.suff == QLatin1String("space") ? "space" : l.suff == QLatin1String("nothing") ? "nothing" : "listtab") + "\" text:list-tab-stop-position=\"" +
                                  inchesFromTwips(double(l.left)).toUtf8() + "\" fo:text-indent=\"" + inchesFromTwips(double(-l.hanging)).toUtf8() + "\" fo:margin-left=\"" +
                                  inchesFromTwips(double(l.left)).toUtf8() + "\"/></style:list-level-properties>";
        // (The look of the numbers or bullets of the level: its text properties.)
        QByteArray look;
        if (l.rPr >= 0 && m_numbering)
            if (const QByteArray attrs = textAttrs(*m_numbering, l.rPr); !attrs.isEmpty()) look = "<style:text-properties" + attrs + "/>";
        if (l.fmt == QLatin1String("bullet")) {
            x += "<text:list-level-style-bullet text:level=\"" + num(lv + 1) + "\" text:bullet-char=\"" + esc(bulletFor(l.text)) + "\">" + indent + look + "</text:list-level-style-bullet>";
            continue;
        }
        // The label: the text round the %n marks, and how many levels it shows.
        QString prefix, suffix;
        int shown = 0;
        {
            static const QRegularExpression re(QStringLiteral("%([1-9])"));
            const QString text = l.text;
            qsizetype firstAt = -1, lastEnd = 0;
            int lowest = lv + 1;
            for (auto it = re.globalMatch(text); it.hasNext();) {
                const auto m = it.next();
                if (firstAt < 0) firstAt = m.capturedStart();
                lastEnd = m.capturedEnd();
                lowest = std::min(lowest, m.captured(1).toInt());
                ++shown;
            }
            if (firstAt >= 0) {
                prefix = text.left(firstAt);
                suffix = text.mid(lastEnd);
                shown = std::max(1, lv + 1 - lowest + 1);
            } else {
                prefix = text;
                shown = 1;
            }
        }
        static const QHash<QString, QByteArray> fmts = {{QStringLiteral("decimal"), "1"},      {QStringLiteral("lowerLetter"), "a"}, {QStringLiteral("upperLetter"), "A"},
                                                         {QStringLiteral("lowerRoman"), "i"},   {QStringLiteral("upperRoman"), "I"},  {QStringLiteral("decimalZero"), "01"},
                                                         {QStringLiteral("none"), ""}};
        // (A format of another script or system is spelled as its first numbers; one with no spelling here is written as digits.)
        QByteArray fmt = fmts.value(l.fmt);
        if (fmt.isNull()) {
            const QString odf = jp::numsys::odfFormatOf(l.fmt);
            fmt = odf.isEmpty() ? QByteArray("1") : esc(odf);
        }
        // (Other programs read the sample; this one reads the exact name, which tells the formats of one sample apart.)
        const QByteArray exactName = fmts.contains(l.fmt) || !jp::numsys::knows(l.fmt) ? QByteArray() : " jo:num-fmt=\"" + esc(l.fmt) + "\"";
        int start = l.start;
        if (startOverride && startOverride[lv] >= 0) start = startOverride[lv];
        x += "<text:list-level-style-number text:level=\"" + num(lv + 1) + "\" style:num-format=\"" + fmt + "\"" + exactName + (prefix.isEmpty() ? QByteArray() : " style:num-prefix=\"" + esc(prefix) + "\"") +
             (suffix.isEmpty() ? QByteArray() : " style:num-suffix=\"" + esc(suffix) + "\"") + " text:display-levels=\"" + num(std::min(shown, lv + 1)) + "\" text:start-value=\"" + num(std::max(0, start)) + "\">" +
             indent + look + "</text:list-level-style-number>";
    }
    return x + "</text:list-style>";
}

// ---- the sections

SectionInfo Writer::sectionOf(const T &t, int sectPr)
{
    SectionInfo s;
    s.sectPr = sectPr;
    if (sectPr < 0) return s;
    auto tw = [&](int n, const char *a, qint64 fallback) {
        const QString v = t.attr(n, a);
        bool ok = false;
        const double d = v.toDouble(&ok);
        return ok ? clampedInt(std::round(d)) : fallback;
    };
    qint64 gutter = 0;
    bool rightToLeft = false;
    for (int c = t.firstChild(sectPr); c >= 0; c = t.next(c)) {
        const QByteArray name = t.localName(c);
        if (name == "bidi" || name == "rtlGutter") rightToLeft = rightToLeft || !(t.val(c) == QLatin1String("0") || t.val(c) == QLatin1String("false"));
        if (name == "pgSz") {
            s.pageW = std::max<qint64>(720, tw(c, "w", s.pageW));
            s.pageH = std::max<qint64>(720, tw(c, "h", s.pageH));
            s.landscape = t.attr(c, "orient") == QLatin1String("landscape");
        } else if (name == "pgMar") {
            s.top = tw(c, "top", s.top);
            s.bottom = tw(c, "bottom", s.bottom);
            s.left = tw(c, "left", s.left);
            gutter = std::max<qint64>(0, tw(c, "gutter", 0));
            s.right = tw(c, "right", s.right);
            s.header = tw(c, "header", s.header);
            s.footer = tw(c, "footer", s.footer);
        } else if (name == "type") s.continuous = t.val(c) == QLatin1String("continuous");
        else if (name == "titlePg") s.titlePg = t.val(c).isEmpty() || t.val(c) == QLatin1String("1") || t.val(c) == QLatin1String("true");
        else if (name == "cols") {
            s.columns = std::max(1, t.has(c, "num") ? t.attr(c, "num").toInt() : 1);
            s.columnGap = tw(c, "space", 720);
            s.separator = t.attr(c, "sep") == QLatin1String("1") || t.attr(c, "sep") == QLatin1String("true");
            if (t.attr(c, "equalWidth") == QLatin1String("0") || t.attr(c, "equalWidth") == QLatin1String("false")) {
                // (Each column's width, and the space after it; a list that is not as long as the count is no list.)
                for (int k = t.firstChild(c); k >= 0 && s.colWidth.size() <= kMostColumns; k = t.next(k))
                    if (t.is(k, "col")) {
                        s.colWidth.push_back(std::clamp<qint64>(tw(k, "w", 0), 0, 31680));
                        s.colSpace.push_back(std::clamp<qint64>(tw(k, "space", 0), 0, 31680));
                    }
                if (s.colWidth.size() > 1 && !t.has(c, "num")) s.columns = int(s.colWidth.size());
                if (s.colWidth.size() != s.columns || s.columns > kMostColumns || std::count(s.colWidth.cbegin(), s.colWidth.cend(), 0) > 0) {
                    s.colWidth.clear();
                    s.colSpace.clear();
                    left(QCoreApplication::translate("odt", "columns of different widths (saved as equal ones)"));
                }
            }
            if (s.columns > kMostColumns) {
                s.columns = kMostColumns;
                left(QCoreApplication::translate("odt", "more than 45 columns in a section or page (saved as 45)"));
            }
        } else if (name == "paperSrc") {
            for (const char *which : {"first", "other"}) {
                bool ok = false;
                const qint64 v = t.attr(c, which).trimmed().toLongLong(&ok);
                if (ok && v >= std::numeric_limits<int>::min() && v <= std::numeric_limits<int>::max()) (which[0] == 'f' ? s.trayFirst : s.trayOther) = int(v);
            }
        } else if (name == "pgBorders") {
            s.pageBorderFromPage = t.attr(c, "offsetFrom") == QLatin1String("page");
            static const QStringList kPlain = {QStringLiteral("single"), QStringLiteral("thick"), QStringLiteral("double"), QStringLiteral("dotted"), QStringLiteral("dashed"), QStringLiteral("threeDEmboss"),
                                               QStringLiteral("threeDEngrave"), QStringLiteral("outset"), QStringLiteral("inset"), QStringLiteral("nil"), QStringLiteral("none")};
            static const char *const kSides[] = {"top", "left", "bottom", "right"};
            bool unshadowed = false;
            for (int side = 0; side < 4; ++side) {
                const int b = t.child(c, kSides[side]);
                if (b < 0) continue;
                int space = 0;
                QString lw;
                QString v = borderValue(t, b, &space, &lw);
                if (v.isEmpty() || v == QLatin1String("none")) continue;
                const QString val = t.attr(b, "val");
                if (!kPlain.contains(val)) left(QCoreApplication::translate("odt", "page borders made of pictures or of other kinds of lines (saved as plain lines)"));
                // (The 3-D kinds are the format's own line styles: raised or sunken, the way the words go.)
                if (val == QLatin1String("threeDEmboss")) v.replace(QLatin1String(" solid "), QLatin1String(" ridge "));
                else if (val == QLatin1String("threeDEngrave")) v.replace(QLatin1String(" solid "), QLatin1String(" groove "));
                else if (val == QLatin1String("outset") || val == QLatin1String("inset")) v.replace(QLatin1String(" solid "), QLatin1Char(' ') + val + QLatin1Char(' '));
                const QString shadow = t.attr(b, "shadow");
                const bool shadowed = shadow == QLatin1String("1") || shadow == QLatin1String("true") || shadow == QLatin1String("on");
                if (shadowed) s.pageBorderShadow = true;
                else unshadowed = true;
                SectionInfo::PageSide &out = s.pageBorder[side];
                out.value = v;
                out.lineWidth = lw;
                out.widthTwips = std::lround(std::max(0.25, std::min(12.0, t.attr(b, "sz").toDouble() / 8.0)) * 20);
                out.spaceTwips = std::clamp(space, 0, 31) * 20;
            }
            // (The format has one shadow for the whole page's borders: where the file has it on some sides only, it comes back on all of them.)
            if (s.pageBorderShadow && unshadowed) left(QCoreApplication::translate("odt", "a shadow on some sides of the page borders only (saved on all of them)"));
            // The color and offsets of a shadow that is not the usual one, kept by a mark of ours (color, then across and down, in points).
            const QStringList mark = t.attrAny(c, "shadow").split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (s.pageBorderShadow && mark.size() == 3) {
                static const QRegularExpression color(QStringLiteral("^[0-9A-Fa-f]{6}$"));
                bool okX = false, okY = false;
                const double dx = mark[1].toDouble(&okX), dy = mark[2].toDouble(&okY);
                if (color.match(mark[0]).hasMatch() && okX && okY && std::abs(dx) <= 24 && std::abs(dy) <= 24)
                    s.pageShadow = QStringLiteral("#") + mark[0].toLower() + QLatin1Char(' ') + inchesFromTwips(dx * 20) + QLatin1Char(' ') + inchesFromTwips(dy * 20);
            }
        } else if (name == "lnNumType") {
            s.lineNumbers = true;
            s.lnCountBy = std::clamp(t.attr(c, "countBy").toInt(), 1, 1000);
            s.lnDistance = std::clamp<qint64>(t.attr(c, "distance").toLongLong(), 0, 31680);
            s.lnRestart = t.attr(c, "restart") == QLatin1String("continuous") || t.attr(c, "restart") == QLatin1String("newSection") ? t.attr(c, "restart") : QStringLiteral("newPage");   // (the usual: each page)
            s.lnStart = t.has(c, "start") ? t.attr(c, "start").toInt() : 1;
        } else if (name == "pgNumType") {
            if (t.has(c, "start")) s.pageStart = t.attr(c, "start").toInt();
            s.pageFormat = t.attr(c, "fmt");
        } else if (name == "headerReference" || name == "footerReference") {
            const QString type = t.attr(c, "type");
            const int slot = type == QLatin1String("even") ? 1 : type == QLatin1String("first") ? 2 : 0;
            (name == "headerReference" ? s.headerRef : s.footerRef)[slot] = t.attr(c, "id", wml::NsR);
        }
    }
    // The binding's room is added to the margin it is at, the format having no gutter: the top margin for a gutter at the top, the right one for a section read from the right (or when the document puts the
    // gutter there), else the left; on mirrored pages the margin that is inside is the left one. The gutter itself is kept apart in an attribute of ours, so that it comes back as a gutter.
    const bool mirrored = m_settings && m_settings->child(m_settings->root(), "mirrorMargins") >= 0;
    const bool atTop = m_settings && m_settings->child(m_settings->root(), "gutterAtTop") >= 0;
    s.mirrored = mirrored;
    if (gutter > 0) {
        s.gutter = gutter;
        s.gutterSide = atTop ? 2 : (rightToLeft && !mirrored) ? 1 : 0;
        (s.gutterSide == 2 ? s.top : s.gutterSide == 1 ? s.right : s.left) += gutter;
    }
    return s;
}

// The columns of a section or page: their count and gap, the line between them, and the width of each when they are not equal (the standard's relative width, which holds the indents too: half the space on each side).
QByteArray Writer::columnsXml(const SectionInfo &s) const
{
    if (s.columns <= 1) return QByteArray();
    QByteArray x = "<style:columns fo:column-count=\"" + num(s.columns) + "\" fo:column-gap=\"" + inchesFromTwips(double(s.columnGap)).toUtf8() + "\">";
    if (s.separator) x += "<style:column-sep style:width=\"0.0069in\" style:color=\"#000000\" style:height=\"100%\" style:style=\"solid\"/>";
    const int n = int(s.colWidth.size());
    if (n == s.columns)
        for (int i = 0; i < n; ++i) {
            const qint64 start = i > 0 ? s.colSpace[i - 1] - s.colSpace[i - 1] / 2 : 0, end = i < n - 1 ? s.colSpace[i] / 2 : 0;
            x += "<style:column style:rel-width=\"" + num(s.colWidth[i] + start + end) + "*\" fo:start-indent=\"" + inchesFromTwips(double(start)).toUtf8() + "\" fo:end-indent=\"" + inchesFromTwips(double(end)).toUtf8() + "\"/>";
        }
    return x + "</style:columns>";
}

// The line numbers of the first section that has them (the format has one setting for the document), and what that leaves out.
QByteArray Writer::lineNumberingXml() const
{
    const SectionInfo *first = nullptr;
    bool some = false, all = true;
    for (const SectionInfo &s : m_sections) {
        if (!s.lineNumbers) all = false;
        else {
            some = true;
            if (!first) first = &s;
        }
    }
    if (!some) return QByteArray();
    return "<text:linenumbering-configuration text:number-lines=\"true\" text:count-empty-lines=\"true\" text:count-in-text-boxes=\"false\" text:restart-on-page=\"" + QByteArray(first->lnRestart == QLatin1String("newPage") ? "true" : "false") +
           "\" text:increment=\"" + num(first->lnCountBy) + "\" text:offset=\"" + inchesFromTwips(double(first->lnDistance)).toUtf8() + "\" text:number-position=\"left\"/>";
}

QString Writer::masterFor(const SectionInfo &s)
{
    // A master page for each distinct page: its size, margins, columns, and what its headers and footers are.
    QString key = QStringLiteral("%1,%2,%3,%4,%5,%6,%7,%8,%9,%10,%11,%12|").arg(s.pageW).arg(s.pageH).arg(s.top).arg(s.bottom).arg(s.left).arg(s.right).arg(s.header).arg(s.footer).arg(s.landscape).arg(s.columns).arg(s.columnGap).arg(s.separator);
    for (int i = 0; i < s.colWidth.size(); ++i) key += QStringLiteral("c%1,%2;").arg(s.colWidth[i]).arg(s.colSpace.value(i));
    key += QStringLiteral("g%1,%2,%3|").arg(s.gutter).arg(s.gutterSide).arg(s.mirrored);
    for (int i = 0; i < 3; ++i) key += s.headerRef[i] + QLatin1Char('/') + s.footerRef[i] + QLatin1Char(';');
    key += s.titlePg ? QLatin1Char('T') : QLatin1Char('-');
    key += QStringLiteral("t%1,%2|").arg(s.trayFirst ? QString::number(*s.trayFirst) : QString(), s.trayOther ? QString::number(*s.trayOther) : QString());
    key += QString::number(s.pageStart) + s.pageFormat;
    for (const SectionInfo::PageSide &b : s.pageBorder) key += b.value + QLatin1Char('/') + b.lineWidth + QLatin1Char('/') + QString::number(b.widthTwips) + QLatin1Char('/') + QString::number(b.spaceTwips) + QLatin1Char(';');
    key += QStringLiteral("b%1%2").arg(s.pageBorderFromPage).arg(s.pageBorderShadow) + s.pageShadow;
    const auto it = m_masterByKey.constFind(key);
    if (it != m_masterByKey.constEnd()) return it.value();
    const QString name = QStringLiteral("MP%1").arg(m_masters.size() + 1);
    SectionInfo copy = s;
    copy.master = name;
    m_masters.push_back(copy);
    m_masterByKey.insert(key, name);
    return name;
}

// The page's number format as a page layout spells it (digits for one that has no spelling).
static QByteArray pageNumFormat(const QString &format)
{
    const QString odf = jp::numsys::odfFormatOf(format);
    const QByteArray sample = odf.isEmpty() ? QByteArray("1") : esc(odf);
    // (With the exact name beside the sample, which tells apart the formats that share one.)
    return sample + (format.isEmpty() || !jp::numsys::knows(format) || format == QLatin1String("decimal") ? QByteArray() : "\" jo:num-fmt=\"" + esc(format));
}

QByteArray Writer::masterPages()
{
    QByteArray layouts, masters;
    int n = 0;
    for (const SectionInfo &s : std::as_const(m_masters)) {
        ++n;
        const bool hasHeader = !s.headerRef[0].isEmpty() || !s.headerRef[1].isEmpty() || !s.headerRef[2].isEmpty();
        const bool hasFooter = !s.footerRef[0].isEmpty() || !s.footerRef[1].isEmpty() || !s.footerRef[2].isEmpty();
        // The page's top margin is the header's distance from the edge, and the header sits in what the text's margin has beyond it.
        const qint64 top = hasHeader ? std::min(s.header, s.top) : s.top, bottom = hasFooter ? std::min(s.footer, s.bottom) : s.bottom;
        const qint64 headerHeight = hasHeader ? std::max<qint64>(0, s.top - top) : 0, footerHeight = hasFooter ? std::max<qint64>(0, s.bottom - bottom) : 0;
        // The page's borders: in the format the margin is out to the border and the padding in from it, where the file measures the distance from the page's edge or from the text (the margin held
        // by the file is the sum of the three, and a mark of ours says which of the two the distance was).
        qint64 pm[4] = {top, s.left, bottom, s.right};
        QByteArray borderAttrs;
        {
            static const char *const kSides[] = {"top", "left", "bottom", "right"};
            bool any = false;
            for (int side = 0; side < 4; ++side) {
                const SectionInfo::PageSide &b = s.pageBorder[side];
                if (b.value.isEmpty()) continue;
                any = true;
                const qint64 edge = pm[side], room = std::max<qint64>(0, edge - b.widthTwips);
                const qint64 space = std::min(b.spaceTwips, room);
                const qint64 margin = s.pageBorderFromPage ? space : room - space, padding = room - margin;
                pm[side] = margin;
                const QByteArray name = kSides[side];
                borderAttrs += " fo:border-" + name + "=\"" + b.value.toUtf8() + "\"" + (b.lineWidth.isEmpty() ? QByteArray() : " style:border-line-width-" + name + "=\"" + b.lineWidth.toUtf8() + "\"") +
                               " fo:padding-" + name + "=\"" + inchesFromTwips(double(padding)).toUtf8() + "\"";
            }
            if (any) borderAttrs += QByteArray(" jo:border-from=\"") + (s.pageBorderFromPage ? "page" : "text") + "\"" + (s.pageBorderShadow ? " style:shadow=\"" + (s.pageShadow.isEmpty() ? QByteArray("#000000 0.0417in 0.0417in") : s.pageShadow.toUtf8()) + "\"" : QByteArray());
        }
        layouts += "<style:page-layout style:name=\"pm" + num(n) + "\"" + (s.mirrored ? " style:page-usage=\"mirrored\"" : "") + "><style:page-layout-properties fo:page-width=\"" + inchesFromTwips(double(s.pageW)).toUtf8() + "\" fo:page-height=\"" +
                   inchesFromTwips(double(s.pageH)).toUtf8() + "\" style:num-format=\"" + pageNumFormat(s.pageFormat) + "\" style:print-orientation=\"" + (s.landscape ? "landscape" : "portrait") + "\" fo:margin-top=\"" +
                   inchesFromTwips(double(pm[0])).toUtf8() + "\" fo:margin-bottom=\"" + inchesFromTwips(double(pm[2])).toUtf8() + "\" fo:margin-left=\"" + inchesFromTwips(double(pm[1])).toUtf8() +
                   "\" fo:margin-right=\"" + inchesFromTwips(double(pm[3])).toUtf8() + "\"" +
                   (s.gutter > 0 ? " jo:gutter=\"" + inchesFromTwips(double(s.gutter)).toUtf8() + "\" jo:gutter-side=\"" + (s.gutterSide == 2 ? "top" : s.gutterSide == 1 ? "right" : "left") + "\"" : "") + (s.pageStart > 0 ? " style:first-page-number=\"" + num(s.pageStart) + "\"" : QByteArray()) +
                   // (the standard's one tray name is the other pages' tray; the two numbers are ours, so that both come back)
                   (s.trayOther ? " style:paper-tray-name=\"" + num(*s.trayOther) + "\"" : QByteArray()) + (s.trayFirst ? " jo:paper-first=\"" + num(*s.trayFirst) + "\"" : QByteArray()) +
                   (s.trayOther ? " jo:paper-other=\"" + num(*s.trayOther) + "\"" : QByteArray()) + borderAttrs +
                   (m_pageColor.isEmpty() ? QByteArray() : " fo:background-color=\"#" + m_pageColor.toLatin1() + "\"") + " style:writing-mode=\"lr-tb\" style:footnote-max-height=\"0in\">";
        layouts += columnsXml(s);
        layouts += "</style:page-layout-properties>";
        layouts += "<style:header-style><style:header-footer-properties fo:min-height=\"" + inchesFromTwips(double(headerHeight)).toUtf8() + "\" fo:margin-left=\"0in\" fo:margin-right=\"0in\" fo:margin-bottom=\"0in\"/></style:header-style>";
        layouts += "<style:footer-style><style:header-footer-properties fo:min-height=\"" + inchesFromTwips(double(footerHeight)).toUtf8() + "\" fo:margin-left=\"0in\" fo:margin-right=\"0in\" fo:margin-top=\"0in\"/></style:footer-style>";
        layouts += "</style:page-layout>";
        masters += "<style:master-page style:name=\"" + s.master.toUtf8() + "\" style:page-layout-name=\"pm" + num(n) + "\">";
        auto part = [&](const char *tag, const QString &rid, bool header) {
            if (rid.isEmpty()) return;
            masters += "<style:" + QByteArray(tag) + ">" + headerBody(rid, header, 1) + "</style:" + tag + ">";
        };
        // (the standard puts a left page's header after the header of the other pages, and a footer after neither: when only the left one is set, the other is there and empty, marked jo:order-only so that the reader drops it)
        if (m_evenOdd && s.headerRef[0].isEmpty() && !s.headerRef[1].isEmpty()) masters += "<style:header jo:order-only=\"true\"/>";
        part("header", s.headerRef[0], true);
        if (m_evenOdd) part("header-left", s.headerRef[1].isEmpty() ? s.headerRef[0] : s.headerRef[1], true);
        if (s.titlePg) part("header-first", s.headerRef[2], true);
        if (m_evenOdd && s.footerRef[0].isEmpty() && !s.footerRef[1].isEmpty()) masters += "<style:footer jo:order-only=\"true\"/>";
        part("footer", s.footerRef[0], false);
        if (m_evenOdd) part("footer-left", s.footerRef[1].isEmpty() ? s.footerRef[0] : s.footerRef[1], false);
        if (s.titlePg) part("footer-first", s.footerRef[2], false);
        masters += "</style:master-page>";
    }
    if (m_masters.isEmpty()) {
        layouts = "<style:page-layout style:name=\"pm1\"><style:page-layout-properties fo:page-width=\"8.5in\" fo:page-height=\"11in\" style:print-orientation=\"portrait\" fo:margin-top=\"1in\" "
                  "fo:margin-bottom=\"1in\" fo:margin-left=\"1in\" fo:margin-right=\"1in\"" + (m_pageColor.isEmpty() ? QByteArray() : " fo:background-color=\"#" + m_pageColor.toLatin1() + "\"") + "/></style:page-layout>";
        masters = "<style:master-page style:name=\"MP1\" style:page-layout-name=\"pm1\"/>";
    }
    m_layouts = layouts;
    return masters;
}

QByteArray Writer::headerBody(const QString &rid, bool header, int depth)
{
    Q_UNUSED(header);
    const QString key = rid;
    const auto it = m_headerCache.constFind(key);
    if (it != m_headerCache.constEnd()) return it.value();
    const QString saved = m_source;
    m_source = m_main;
    const QString part = partOf(rid);
    m_source = saved;
    QByteArray out;
    if (!part.isEmpty()) {
        T *tree = parse(part);
        if (tree) {
            const QString oldSource = m_source;
            StyleSink *oldSink = m_sink;
            m_source = part;
            m_sink = &m_stylesSink;
            emitBlocks(*tree, tree->root(), &out, depth, false);
            m_source = oldSource;
            m_sink = oldSink;
        }
    }
    if (out.isEmpty()) out = "<text:p text:style-name=\"Standard\"/>";
    m_headerCache.insert(key, out);
    return out;
}

// ---- the whole

QByteArray Writer::metaXml()
{
    QByteArray x = QByteArray(kXml) + "<office:document-meta" + kOdfNamespaces + " office:version=\"1.2\"><office:meta><meta:generator>JeffOffice</meta:generator>";
    const auto rels = m_pkg.relationshipsOfType(QStringLiteral("/"), QStringLiteral("/metadata/core-properties"));
    if (!rels.isEmpty() && m_pkg.hasPart(rels.first().target)) {
        T core;
        if (core.parse(m_pkg.part(rels.first().target), nullptr)) {
            QByteArray title, subject, creator, description, keywords, created, modified, last;
            for (int c = core.firstChild(core.root()); c >= 0; c = core.next(c)) {
                const QByteArray name = core.localName(c);
                const QByteArray v = esc(core.text(c), false);
                if (name == "title") title = v;
                else if (name == "subject") subject = v;
                else if (name == "creator") creator = v;
                else if (name == "description") description = v;
                else if (name == "keywords") keywords = v;
                else if (name == "created") created = v;
                else if (name == "modified") modified = v;
                else if (name == "lastModifiedBy") last = v;
            }
            if (!title.isEmpty()) x += "<dc:title>" + title + "</dc:title>";
            if (!description.isEmpty()) x += "<dc:description>" + description + "</dc:description>";
            if (!subject.isEmpty()) x += "<dc:subject>" + subject + "</dc:subject>";
            if (!keywords.isEmpty()) x += "<meta:keyword>" + keywords + "</meta:keyword>";
            if (!creator.isEmpty()) x += "<meta:initial-creator>" + creator + "</meta:initial-creator>";
            if (!created.isEmpty()) x += "<meta:creation-date>" + created.chopped(created.endsWith('Z') ? 1 : 0) + "</meta:creation-date>";
            if (!last.isEmpty() || !creator.isEmpty()) x += "<dc:creator>" + (last.isEmpty() ? creator : last) + "</dc:creator>";
            if (!modified.isEmpty()) x += "<dc:date>" + modified.chopped(modified.endsWith('Z') ? 1 : 0) + "</dc:date>";
        }
    }
    // The properties of the person's own: a name, a kind of value the format has (text, number, true or false, date), and the value. What the format has no place for (a kind of value it lacks, such as a list; a name or value longer than is read back; a number or date that is not one; more than are kept) is counted and named.
    {
        const auto custom = m_pkg.relationshipsOfType(QStringLiteral("/"), QStringLiteral("/custom-properties"));
        if (!custom.isEmpty() && m_pkg.hasPart(custom.first().target)) {
            const QByteArray bytes = m_pkg.part(custom.first().target);
            const PackageProps read = readPackageProps({}, {}, bytes);
            int written = 0, leftOut = 0;
            for (const CustomProperty &c : read.custom) {
                const char *kind = nullptr;
                QString value = c.value;
                // (The marks of ours that the document is final and that it opens for reading only are not kept: the program says so itself.)
                if (c.name == QLatin1String(kMarkAsFinalName) || c.name == QLatin1String(kAlwaysOpenReadOnlyName)) continue;
                bool ok = false;
                if (!c.raw.isEmpty() || c.name.isEmpty() || c.name.size() > kLongestPropertyName || c.value.size() > kLongestPropertyValue) kind = nullptr;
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
                    ++leftOut;
                    continue;
                }
                ++written;
                x += "<meta:user-defined meta:name=\"" + esc(c.name) + "\" meta:value-type=\"" + kind + "\">" + esc(value, false) + "</meta:user-defined>";
            }
            // (a part too long to read through: the count of the rest is of its properties, not an exact one)
            if (read.truncated) leftOut += std::max<int>(1, int(bytes.count("<property ")) - int(read.custom.size()));
            if (leftOut > 0)
                left(QCoreApplication::translate("odt", "custom properties that can't be kept (a kind of value this format has no place for, such as a list, or more than %1): %2 left out").arg(kMostCustomProperties).arg(leftOut));
        }
    }
    return x + "</office:meta></office:document-meta>";
}

QByteArray Writer::settingsXml() const
{
    // How the text is laid out: the settings a program that reads .docx files writes with the document (the spacing of paragraphs in tables, tabs, the look of an empty line's mark, line height), which is what these documents were made for; the settings of a file that says none are older ones.
    static const struct {
        const char *name, *type, *value;
    } kFlags[] = {{"AddExternalLeading", "boolean", "true"},
                  {"AddFrameOffsets", "boolean", "true"},
                  {"AddParaLineSpacingToTableCells", "boolean", "true"},
                  {"AddParaSpacingToTableCells", "boolean", "true"},
                  {"AddParaTableSpacing", "boolean", "false"},
                  {"AddParaTableSpacingAtStart", "boolean", "true"},
                  {"AddVerticalFrameOffsets", "boolean", "true"},
                  {"AlignTabStopPosition", "boolean", "true"},
                  {"ApplyParagraphMarkFormatToEmptyLineAtEndOfParagraph", "boolean", "true"},
                  {"ApplyParagraphMarkFormatToNumbering", "boolean", "true"},
                  {"ApplyTextAttrToEmptyLineAtEndOfParagraph", "boolean", "false"},
                  {"AutoFirstLineIndentDisregardLineSpace", "boolean", "true"},
                  {"BackgroundParaOverDrawings", "boolean", "true"},
                  {"CharacterCompressionType", "short", "0"},
                  {"ClipAsCharacterAnchoredWriterFlyFrames", "boolean", "false"},
                  {"ClippedPictures", "boolean", "true"},
                  {"CollapseEmptyCellPara", "boolean", "true"},
                  {"ConsiderTextWrapOnObjPos", "boolean", "true"},
                  {"ContinuousEndnotes", "boolean", "true"},
                  {"DisableOffPagePositioning", "boolean", "true"},
                  {"DoNotBreakWrappedTables", "boolean", "true"},
                  {"DoNotCaptureDrawObjsOnPage", "boolean", "true"},
                  {"DoNotJustifyLinesWithManualBreak", "boolean", "false"},
                  {"DoNotMirrorRtlDrawObjs", "boolean", "true"},
                  {"DoNotResetParaAttrsForNumFont", "boolean", "false"},
                  {"DropCapPunctuation", "boolean", "true"},
                  {"FootnoteInColumnToPageEnd", "boolean", "true"},
                  {"FrameAutowidthWithMorePara", "boolean", "true"},
                  {"GutterAtTop", "boolean", "false"},
                  {"HeaderSpacingBelowLastPara", "boolean", "true"},
                  {"HyphenateURLs", "boolean", "false"},
                  {"IgnoreFirstLineIndentInNumbering", "boolean", "false"},
                  {"IgnoreHiddenCharsForLineCalculation", "boolean", "true"},
                  {"IgnoreTabsAndBlanksForLineCalculation", "boolean", "true"},
                  {"ImagePreferredDPI", "int", "0"},
                  {"InvertBorderSpacing", "boolean", "true"},
                  {"IsKernAsianPunctuation", "boolean", "false"},
                  {"JustifyLinesWithShrinking", "boolean", "false"},
                  {"MathBaselineAlignment", "boolean", "true"},
                  {"MinRowHeightInclBorder", "boolean", "true"},
                  {"MsWordCompGridMetrics", "boolean", "true"},
                  {"MsWordCompMinLineHeightByFly", "boolean", "true"},
                  {"MsWordCompTrailingBlanks", "boolean", "true"},
                  {"NoClippingWithWrapPolygon", "boolean", "true"},
                  {"NoGapAfterNoteNumber", "boolean", "true"},
                  {"NoNumberingShowFollowBy", "boolean", "true"},
                  {"OutlineLevelYieldsNumbering", "boolean", "false"},
                  {"PaintHellOverHeaderFooter", "boolean", "true"},
                  {"PropLineSpacingShrinksFirstLine", "boolean", "true"},
                  {"SmallCapsPercentage66", "boolean", "false"},
                  {"SubtractFlysAnchoredAtFlys", "boolean", "false"},
                  {"SurroundTextWrapSmall", "boolean", "true"},
                  {"TabAtLeftIndentForParagraphsInList", "boolean", "true"},
                  {"TabOverMargin", "boolean", "true"},
                  {"TabOverSpacing", "boolean", "true"},
                  {"TabOverflow", "boolean", "true"},
                  {"TableRowKeep", "boolean", "true"},
                  {"TabsRelativeToIndent", "boolean", "false"},
                  {"TreatSingleColumnBreakAsPageBreak", "boolean", "true"},
                  {"UnbreakableNumberings", "boolean", "true"},
                  {"UnxForceZeroExtLeading", "boolean", "false"},
                  {"UseFormerLineSpacing", "boolean", "false"},
                  {"UseFormerObjectPositioning", "boolean", "false"},
                  {"UseFormerTextWrapping", "boolean", "false"},
                  {"UseOldNumbering", "boolean", "false"},
                  {"UseOldPrinterMetrics", "boolean", "false"},
                  {"UseVariableWidthNBSP", "boolean", "false"}};
    QByteArray x = QByteArray(kXml) + "<office:document-settings" + kOdfNamespaces + " xmlns:config=\"urn:oasis:names:tc:opendocument:xmlns:config:1.0\" xmlns:ooo=\"http://openoffice.org/2004/office\" office:version=\"1.2\"><office:settings>"
                                       "<config:config-item-set config:name=\"ooo:configuration-settings\">";
    // Book fold printing has no setting of its own in the standard: it is kept as two items of ours, which a reader that does not know them leaves alone.
    QByteArray bookFold;
    if (m_settings && m_settings->child(m_settings->root(), "bookFoldPrinting") >= 0) {
        bookFold = "<config:config-item config:name=\"JeffOfficeBookFold\" config:type=\"boolean\">true</config:config-item>";
        if (const int sheets = m_settings->child(m_settings->root(), "bookFoldPrintingSheets"); sheets >= 0 && m_settings->val(sheets).toInt() > 0)
            bookFold += "<config:config-item config:name=\"JeffOfficeBookFoldSheets\" config:type=\"int\">" + QByteArray::number(m_settings->val(sheets).toInt()) + "</config:config-item>";
    }
    if (!m_odfItems.isEmpty()) return x + m_odfItems + bookFold + "</config:config-item-set></office:settings></office:document-settings>";
    x += bookFold;
    for (const auto &f : kFlags) x += QByteArray("<config:config-item config:name=\"") + f.name + "\" config:type=\"" + f.type + "\">" + f.value + "</config:config-item>";
    return x + "</config:config-item-set></office:settings></office:document-settings>";
}

QByteArray Writer::fontFacesXml() const
{
    QByteArray faces;
    for (auto it = m_fontFaces.constBegin(); it != m_fontFaces.constEnd(); ++it) {
        if (m_systemFaces.contains(it.key())) {
            const QString family = m_systemFaces.value(it.key());
            faces += "<style:font-face style:name=\"" + esc(it.key()) + "\" svg:font-family=\"" + esc(family.contains(QLatin1Char(' ')) ? QStringLiteral("'") + family + QStringLiteral("'") : family) +
                     "\" style:font-family-generic=\"system\" style:font-pitch=\"variable\"/>";
            continue;
        }
        const QString n = it.key().toLower();
        QString kind = m_fontKinds.value(it.key()).first;
        const QString pitchIn = m_fontKinds.value(it.key()).second;
        if (kind.isEmpty() || kind == QLatin1String("auto")) {
            // (A font the table says nothing of: by its name.)
            static const char *const mono[] = {"courier", "mono", "consolas", "lucida console", "typewriter"};
            static const char *const serif[] = {"times", "serif", "georgia", "cambria", "garamond", "palatino", "bookman", "century", "minion", "baskerville", "caslon", "didot", "book antiqua"};
            kind = QStringLiteral("swiss");
            for (const char *m : mono)
                if (n.contains(QLatin1String(m))) kind = QStringLiteral("modern");
            if (kind == QLatin1String("swiss") && !n.contains(QLatin1String("sans")))
                for (const char *m : serif)
                    if (n.contains(QLatin1String(m))) kind = QStringLiteral("roman");
        }
        const bool fixed = pitchIn == QLatin1String("fixed") || (pitchIn.isEmpty() && kind == QLatin1String("modern"));
        static const QSet<QString> kinds = {QStringLiteral("roman"), QStringLiteral("swiss"), QStringLiteral("modern"), QStringLiteral("script"), QStringLiteral("decorative")};
        const QByteArray generic = kinds.contains(kind) ? " style:font-family-generic=\"" + kind.toLatin1() + "\" style:font-pitch=\"" + (fixed ? "fixed" : "variable") + "\"" : QByteArray();
        faces += "<style:font-face style:name=\"" + esc(it.key()) + "\" svg:font-family=\"" + esc(it.key().contains(QLatin1Char(' ')) ? QStringLiteral("'") + it.key() + QStringLiteral("'") : it.key()) + "\"" + generic + "/>";
    }
    return faces;
}

QByteArray Writer::contentXml()
{
    const QByteArray faces = fontFacesXml();
    QByteArray lists;
    {
        // (In the order of the numbers: a file is the same bytes whatever the order of a hash.)
        QList<int> ids = m_numsUsed.values();
        std::sort(ids.begin(), ids.end());
        for (int numId : std::as_const(ids)) lists += listStyleXml(numId);
    }
    QByteArray decls;
    if (!m_sequences.isEmpty()) {
        decls = "<text:sequence-decls>";
        QStringList names = m_sequences.values();
        names.sort();
        for (const QString &s : std::as_const(names)) decls += "<text:sequence-decl text:display-outline-level=\"0\" text:name=\"" + esc(s) + "\"/>";
        decls += "</text:sequence-decls>";
    }
    return QByteArray(kXml) + "<office:document-content" + kOdfNamespaces + " office:version=\"1.2\"><office:scripts/><office:font-face-decls>" + faces + "</office:font-face-decls><office:automatic-styles>" +
           m_content.xml + lists + "</office:automatic-styles><office:body><office:text>" + (m_changeRegions.isEmpty() ? QByteArray() : "<text:tracked-changes>" + m_changeRegions + "</text:tracked-changes>") + decls + m_bodyXml + "</office:text></office:body></office:document-content>";
}

bool Writer::run(const QByteArray &docx, QByteArray *out, QString *error, QStringList *notes)
{
    m_notes = notes;
    m_stylesSink.prefix = QStringLiteral("H");
    QString why;
    if (!m_pkg.read(docx, &why)) {
        if (error) *error = why;
        return false;
    }
    if (!loadParts(error)) return false;
    m_source = m_main;
    collectStyles();
    collectNumbering();
    if (m_settings) m_evenOdd = m_settings->child(m_settings->root(), "evenAndOddHeaders") >= 0;
    collectSections();
    // What a line numbering setting for the whole document cannot say: where the count starts, a restart in each section (written as one count, the format having a restart for each page or none), and settings that are not the same in every numbered section (the first one's are written).
    {
        const SectionInfo *first = nullptr;
        int numbered = 0, sections = 0;
        bool start = false, differ = false;
        for (const SectionInfo &sec : std::as_const(m_sections)) {
            ++sections;
            if (!sec.lineNumbers) continue;
            ++numbered;
            start = start || (sec.lnStart != 0 && sec.lnStart != 1);
            if (!first) first = &sec;
            else differ = differ || sec.lnCountBy != first->lnCountBy || sec.lnDistance != first->lnDistance || sec.lnRestart != first->lnRestart;
        }
        if (start) left(QCoreApplication::translate("odt", "the number that line numbers start at (they start at 1)"));
        if (first && first->lnRestart == QLatin1String("newSection") && numbered > 1) left(QCoreApplication::translate("odt", "line numbers that start again in each section (saved as one count through the whole document)"));
        if (differ) left(QCoreApplication::translate("odt", "line numbers that differ from one section to the next (saved with the settings of the first numbered section)"));
        if (first && numbered < sections) left(QCoreApplication::translate("odt", "line numbers in some sections only (saved for the whole document)"));
    }
    // Tracked changes that an .odt has no place for stay as they stand now.
    {
        static const QSet<QByteArray> unkept = {"tblPrChange", "tcPrChange", "trPrChange", "tblGridChange", "sectPrChange", "cellIns", "cellDel", "cellMerge", "tblPrExChange", "numberingChange"};
        bool tableChange = false, rowMark = false, move = false;
        for (int i = 0; i < m_doc->count(); ++i) {
            const QByteArray local = m_doc->localName(i);
            if (local.size() > 6 && (local.endsWith("Change") || local.startsWith("cell")) && unkept.contains(local)) tableChange = true;
            // (A whole row put in or taken out is an ins or del in the row's properties; a move is written as a deletion and an insertion.)
            else if ((m_doc->is(i, "ins") || m_doc->is(i, "del")) && m_doc->parent(i) >= 0 && m_doc->is(m_doc->parent(i), "trPr")) rowMark = true;
            else if (m_doc->is(i, "moveFrom") || m_doc->is(i, "moveTo")) move = true;   // (not a drawing path's moveTo)
        }
        if (tableChange) left(QCoreApplication::translate("odt", "tracked changes to tables, joined and split cells, columns, and page setup (saved as they stand now)"));
        if (rowMark) left(QCoreApplication::translate("odt", "tracked table rows that were added or deleted (saved as they stand now)"));
        if (move) left(QCoreApplication::translate("odt", "tracked moves of text (saved as a deletion and an insertion)"));
    }
    // The page's color is the page layout's. The hyphenation zone and the choice not to hyphenate words in capitals have no place in an .odt.
    if (const int bg = m_doc->child(m_doc->root(), "background"); bg >= 0) {
        static const QRegularExpression hex(QStringLiteral("^[0-9A-Fa-f]{6}$"));
        // (A color of the theme is the color the theme gives, unless it is a tint or a shade of it: the plain color the file also holds is then the page's.)
        const QString themed = m_doc->attr(bg, "themeColor");
        QString color;
        const bool shaded = m_doc->has(bg, "themeTint") || m_doc->has(bg, "themeShade");
        if (!themed.isEmpty() && !shaded) {
            static const QHash<QString, QString> names = {{QStringLiteral("dark1"), QStringLiteral("dk1")},   {QStringLiteral("light1"), QStringLiteral("lt1")},    {QStringLiteral("dark2"), QStringLiteral("dk2")},
                                                          {QStringLiteral("light2"), QStringLiteral("lt2")},  {QStringLiteral("text1"), QStringLiteral("dk1")},     {QStringLiteral("background1"), QStringLiteral("lt1")},
                                                          {QStringLiteral("text2"), QStringLiteral("dk2")},   {QStringLiteral("background2"), QStringLiteral("lt2")}, {QStringLiteral("hyperlink"), QStringLiteral("hlink")},
                                                          {QStringLiteral("followedHyperlink"), QStringLiteral("folHlink")}};
            color = themeColor(names.value(themed, themed));
        }
        if (color.isEmpty() && hex.match(m_doc->attr(bg, "color")).hasMatch()) color = m_doc->attr(bg, "color");
        if (!color.isEmpty()) m_pageColor = color.toLower();
        // What is not a color (a picture, a pattern, a gradient) is not written; nor is a color that is automatic, or a theme's that is not found.
        if (m_pageColor.isEmpty() || m_doc->firstChild(bg) >= 0) left(QCoreApplication::translate("odt", "the page background, when it is a picture, a pattern, an automatic color, or a theme color that can't be found (only a plain color is saved)"));
    }
    if (m_settings && (m_settings->child(m_settings->root(), "hyphenationZone") >= 0 || m_settings->child(m_settings->root(), "doNotHyphenateCaps") >= 0))
        left(QCoreApplication::translate("odt", "the hyphenation zone and the choice not to hyphenate words in capitals (not saved)"));
    // The kind of mail merge and where its list is have no place in an .odt (the merge fields themselves are kept).
    if (m_settings && m_settings->child(m_settings->root(), "mailMerge") >= 0)
        left(QCoreApplication::translate("odt", "the mail merge settings (what the document is merged as, and where its list of recipients is; the merge fields stay)"));
    // Document protection and "do not check spelling" have no place in an .odt.
    if (m_settings && m_settings->child(m_settings->root(), "documentProtection") >= 0)
        left(QCoreApplication::translate("odt", "document protection (restricted editing and its password)"));
    // Drop caps and paragraphs set in a frame by their properties have no place yet: the text stays, as paragraphs of the page. Every part that is saved is looked through: the body (text boxes are in it), the notes, the comments, and the headers and footers the sections use.
    {
        bool dropCap = false, frame = false;
        for (const T *tree : {m_doc, m_footnotes, m_endnotes, m_comments})
            if (tree) scanFrames(*tree, &dropCap, &frame);
        QSet<QString> seen;
        for (const SectionInfo &sec : std::as_const(m_sections))
            for (int i = 0; i < 3; ++i)
                for (const QString &rid : {sec.headerRef[i], sec.footerRef[i]}) {
                    const QString name = rid.isEmpty() ? QString() : partOf(rid);   // (the section's references are the main part's)
                    if (name.isEmpty() || seen.contains(name) || !m_pkg.hasPart(name)) continue;
                    seen.insert(name);
                    T tree;
                    if (tree.parse(m_pkg.part(name), nullptr)) scanFrames(tree, &dropCap, &frame);
                }
        if (dropCap) left(QCoreApplication::translate("odt", "drop caps (the first letters are saved as a paragraph of their own)"));
        if (frame) left(QCoreApplication::translate("odt", "text frames set by paragraph properties (the text is saved as ordinary paragraphs)"));
    }
    // Replies to comments and the marks of resolved ones: each comment is a note of its own, with no thread and no mark.
    if (m_comments) {
        const auto extended = m_pkg.relationshipsOfType(m_main, QStringLiteral("/commentsExtended"));
        if (!extended.isEmpty() && m_pkg.hasPart(extended.first().target)) {
            QSet<QString> held;
            for (int i = 0; i < m_comments->count(); ++i)
                if (m_comments->is(i, "p") && !m_comments->attrAny(i, "paraId").isEmpty()) held.insert(m_comments->attrAny(i, "paraId"));
            T ext;
            if (ext.parse(m_pkg.part(extended.first().target), nullptr)) {
                bool replies = false, resolved = false;
                for (int c = ext.firstChild(ext.root()); c >= 0; c = ext.next(c)) {
                    if (ext.localName(c) != "commentEx" || !held.contains(ext.attrAny(c, "paraId"))) continue;
                    const QString done = ext.attrAny(c, "done");
                    replies = replies || !ext.attrAny(c, "paraIdParent").isEmpty();
                    resolved = resolved || done == QLatin1String("1") || done == QLatin1String("true");
                }
                if (replies) left(QCoreApplication::translate("odt", "replies to comments (saved as comments of their own, not as a thread)"));
                if (resolved) left(QCoreApplication::translate("odt", "which comments are resolved (saved as comments that are not)"));
            }
        }
    }
    for (int i = 0; i < m_doc->count(); ++i) {
        const QByteArray local = m_doc->localName(i);
        if (local == "noProof") left(QCoreApplication::translate("odt", "\"do not check spelling\" marks"));
    }
    // The body (which makes the automatic styles, the list styles used, and the master pages' headers).
    m_sectionIndex = 0;
    emitBlocks(*m_doc, m_doc->child(m_doc->root(), "body"), &m_bodyXml, 0, true);
    if (!m_pendingBookmarks.isEmpty()) {
        // (Marks that wait for a paragraph to come: the last one ends where the last paragraph does, so that no mark is left without its mate.)
        const qsizetype at = std::max(m_bodyXml.lastIndexOf("</text:p>"), m_bodyXml.lastIndexOf("</text:h>"));
        if (at >= 0) m_bodyXml.insert(at, m_pendingBookmarks);
        m_pendingBookmarks.clear();
    }
    if (m_inToc) {
        m_bodyXml += "</text:index-body></text:table-of-content>";
        m_inToc = false;
    }
    while (m_sectionWrapperOpen) {
        m_bodyXml += "</text:section>";
        m_sectionWrapperOpen = false;
    }
    const QByteArray masters = masterPages();
    // Pictures and the parts.
    jp::ZipWriter zip;
    zip.add(QStringLiteral("mimetype"), QByteArray("application/vnd.oasis.opendocument.text"), false);
    QByteArray styles = stylesPart();   // (after the body: it names the list styles it uses)
    if (m_settings)
        if (const int notes = m_settings->child(m_settings->root(), "footnotePr"); notes >= 0)
            if (const int position = m_settings->child(notes, "pos"); position >= 0 && m_settings->val(position) == QLatin1String("beneathText"))
                styles += "<text:notes-configuration text:note-class=\"footnote\" text:footnotes-position=\"text\"/>";   // (the notes set after the text, not at the foot of the page)
    styles += lineNumberingXml();
    const QByteArray faces = fontFacesXml();
    zip.add(QStringLiteral("content.xml"), contentXml(), true);
    QByteArray stylesXml = QByteArray(kXml) + "<office:document-styles" + kOdfNamespaces + " office:version=\"1.2\"><office:font-face-decls>" + faces + "</office:font-face-decls><office:styles>" + styles +
                           "</office:styles><office:automatic-styles>" + m_layouts + m_stylesSink.xml + "</office:automatic-styles><office:master-styles>" + masters + "</office:master-styles></office:document-styles>";
    zip.add(QStringLiteral("styles.xml"), stylesXml, true);
    zip.add(QStringLiteral("meta.xml"), metaXml(), true);
    zip.add(QStringLiteral("settings.xml"), settingsXml(), true);
    QByteArray manifest = QByteArray(kXml) + "<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
                                             "<manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.2\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>"
                                             "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>"
                                             "<manifest:file-entry manifest:full-path=\"styles.xml\" manifest:media-type=\"text/xml\"/>"
                                             "<manifest:file-entry manifest:full-path=\"meta.xml\" manifest:media-type=\"text/xml\"/>"
                                             "<manifest:file-entry manifest:full-path=\"settings.xml\" manifest:media-type=\"text/xml\"/>";
    for (const auto &p : std::as_const(m_pictures)) {
        const QString ext = QFileInfo(p.first).suffix().toLower();
        const char *type = ext == "png" ? "image/png" : ext == "jpeg" || ext == "jpg" ? "image/jpeg" : ext == "gif" ? "image/gif" : ext == "bmp" ? "image/bmp" : ext == "tif" || ext == "tiff" ? "image/tiff" : ext == "svg" ? "image/svg+xml" : ext == "emf" ? "image/x-emf" : ext == "wmf" ? "image/x-wmf" : "application/octet-stream";
        manifest += "<manifest:file-entry manifest:full-path=\"" + esc(p.first) + "\" manifest:media-type=\"" + type + "\"/>";
        zip.add(p.first, p.second, false);
    }
    for (const auto &c : std::as_const(m_chartObjects)) {
        manifest += "<manifest:file-entry manifest:full-path=\"" + esc(c.first) + "/\" manifest:media-type=\"application/vnd.oasis.opendocument.chart\"/>"
                    "<manifest:file-entry manifest:full-path=\"" + esc(c.first) + "/content.xml\" manifest:media-type=\"text/xml\"/>";
        zip.add(c.first + QStringLiteral("/content.xml"), c.second, true);
    }
    for (const Formula &f : std::as_const(m_formulas)) {
        manifest += "<manifest:file-entry manifest:full-path=\"" + esc(f.dir) + "/\" manifest:media-type=\"application/vnd.oasis.opendocument.formula\"/>"
                    "<manifest:file-entry manifest:full-path=\"" + esc(f.dir) + "/content.xml\" manifest:media-type=\"text/xml\"/>"
                    "<manifest:file-entry manifest:full-path=\"ObjectReplacements/" + esc(f.dir) + ".png\" manifest:media-type=\"image/png\"/>";
        zip.add(f.dir + QStringLiteral("/content.xml"), f.content, true);
        zip.add(QStringLiteral("ObjectReplacements/") + f.dir + QStringLiteral(".png"), f.picture, false);
    }
    for (const ole::OdfOutPart &p : std::as_const(m_objectParts)) {
        manifest += "<manifest:file-entry manifest:full-path=\"" + esc(p.path) + "\" manifest:media-type=\"" + esc(p.mediaType) + "\"/>";
        if (!p.path.endsWith(QLatin1Char('/'))) zip.add(p.path, p.bytes, p.compress);
    }
    manifest += "</manifest:manifest>";
    zip.add(QStringLiteral("META-INF/manifest.xml"), manifest, true);
    *out = zip.finish();
    return true;
}

QByteArray fromDocxPackage(const QByteArray &docx, QString *error, QStringList *notes)
{
    Writer w;
    QByteArray out;
    if (!w.run(docx, &out, error, notes)) return QByteArray();
    return out;
}

} // namespace jp::office::odt
