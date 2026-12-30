// OpenDocument text to .docx: the package, the styles, and what they say (see odt.h).

#include "odt/odtread.h"
#include "text/numbersystems.h"
#include "office/package.h"
#include "office/packageprops.h"
#include "wml/wml.h"

#include "io/zipindex.h"
#include "core/syslocale.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>
#include <algorithm>
#include <limits>
#include <cmath>

namespace jp::office::odt {

const char kXmlHeader[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
// The id of a comment's last paragraph that the extended comments name it by (eight hexadecimal digits below 80000000, as the other form wants).
QByteArray commentParaId(int id) { return QByteArray::number(0x1C000000 + id, 16).toUpper().rightJustified(8, '0'); }
const char kW15[] = "http://schemas.microsoft.com/office/word/2012/wordml";
const char kW14[] = "http://schemas.microsoft.com/office/word/2010/wordml";
const char kRelBase[] = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/";
const char kWml[] = "application/vnd.openxmlformats-officedocument.wordprocessingml.";

const char *docxNamespaces()
{
    return "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
           "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
           "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" "
           "xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
           "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:jol=\"https://www.jeffoffice.com/ns/old-look\" mc:Ignorable=\"jol\"";
}

bool looksLikeFlatOdt(const QByteArray &head)
{
    QByteArray h = head.left(16384);
    if (h.startsWith("\xEF\xBB\xBF")) h.remove(0, 3);
    const qsizetype root = h.indexOf("<office:document");
    if (root < 0 || h.indexOf("<office:document-content") == root || h.indexOf("<office:document-styles") == root) return false;
    return h.indexOf("opendocument.text", root) >= 0;
}

bool looksLikeOdt(const QByteArray &bytes)
{
    if (bytes.startsWith("PK\x03\x04")) {
        // The usual file: the mimetype is the first entry, stored, so that it is at a fixed place.
        if (bytes.size() > 38 && bytes.mid(30, 8) == "mimetype") {
            const quint16 method = quint8(bytes[8]) | (quint16(quint8(bytes[9])) << 8);
            const qsizetype nameLen = quint8(bytes[26]) | (qsizetype(quint8(bytes[27])) << 8), extraLen = quint8(bytes[28]) | (qsizetype(quint8(bytes[29])) << 8);
            if (method == 0) return bytes.mid(30 + nameLen + extraLen, 39).startsWith("application/vnd.oasis.opendocument.text");
        }
        // Another order or a compressed mimetype: the directory says what it is.
        QVector<jp::ZipEntry> entries;
        if (!jp::readZipDirectory(bytes, &entries)) return false;
        bool mimetype = false, content = false;
        for (const jp::ZipEntry &e : std::as_const(entries)) {
            if (e.name == QLatin1String("[Content_Types].xml")) return false;
            mimetype = mimetype || e.name == QLatin1String("mimetype");
            content = content || e.name == QLatin1String("content.xml");
        }
        if (!mimetype || !content) return false;
        Package p;
        if (!p.readLazyOpenDocument(bytes, nullptr, qint64(1) << 24)) return false;
        return p.part(QStringLiteral("/mimetype")).startsWith("application/vnd.oasis.opendocument.text");
    }
    return looksLikeFlatOdt(bytes);
}

void Reader::left(const QString &what)
{
    if (!m_notes || m_leftKeys.contains(what)) return;
    m_leftKeys.insert(what);
    m_notes->push_back(what);
}

void Reader::sayChangeMarksLeftOut()
{
    // Real files with tracked changes hold some hundreds of marks; the count stops at kMostSkippedChangeMarks, so the notes stay one line each.
    auto many = [](int n) { return n >= kMostSkippedChangeMarks ? QCoreApplication::translate("odt", "at least %1").arg(n) : QString::number(n); };
    // (The marks that were kept are not said.)
    // (What was left out: starts turned away, regions begun and not kept, and regions listed that no start was met for.)
    const int formatLeftOut = m_formatStartLeftOut + (m_formatOpened - m_formatChangesKept) + std::max(0, m_formatChangeMarks - int(m_formatStarted.size()));
    if (formatLeftOut > 0)
        left(QCoreApplication::translate("odt", "tracked changes to formatting (%1; the text keeps its new look, without the marks)").arg(many(formatLeftOut)));
    if (m_blockChangeMarks > 0)
        left(QCoreApplication::translate("odt", "tracked change marks between paragraphs (%1)").arg(many(m_blockChangeMarks)));
}

bool Reader::budget()
{
    if (m_cutShort) return false;
    if (++m_elements <= kMaxElements) return true;
    m_cutShort = true;
    left(QCoreApplication::translate("odt", "The document is longer than this program can open: the end of it was left out."));
    return false;
}

bool Reader::openParts(const QByteArray &file, QString *error)
{
    auto fail = [&](const QString &m) {
        if (error) *error = m;
        return false;
    };
    QString why;
    QByteArray head = file.left(64);
    if (!file.startsWith("PK")) {
        // The flat form: one XML document.
        m_flat = true;
        if (!m_content.parse(file, &why)) return fail(why);
        m_oc = std::make_unique<Odf>(m_content);
        if (!m_oc->is(m_content.root(), "office:document")) return fail(QCoreApplication::translate("odt", "This is not an OpenDocument file."));
        const QString mime = m_oc->at(m_content.root(), "office:mimetype");
        if (!mime.startsWith(QLatin1String("application/vnd.oasis.opendocument.text"))) return fail(QCoreApplication::translate("odt", "This OpenDocument file is not a text document."));
        // (the properties are read from the bytes, by the function the other forms use: past the bound they are left out)
        m_metaXml = flatMetaXml(file, &m_metaTooLarge, false);
        return true;
    }
    if (!m_pkg.readLazyOpenDocument(file, &why, qint64(1) << 30)) return fail(why);
    const QByteArray mime = m_pkg.part(QStringLiteral("/mimetype")).trimmed();
    if (!mime.isEmpty() && !mime.startsWith("application/vnd.oasis.opendocument.text")) {
        if (mime.startsWith("application/vnd.oasis.opendocument.")) return fail(QCoreApplication::translate("odt", "This OpenDocument file is not a text document."));
        return fail(QCoreApplication::translate("odt", "This is not an OpenDocument text file."));
    }
    if (!m_pkg.hasPart(QStringLiteral("/content.xml"))) return fail(QCoreApplication::translate("odt", "The file has no content.xml."));
    if (m_pkg.hasPart(QStringLiteral("/META-INF/manifest.xml"))) {
        // Encrypted parts are not readable.
        const QByteArray manifest = m_pkg.part(QStringLiteral("/META-INF/manifest.xml"));
        if (manifest.contains("encryption-data")) return fail(QCoreApplication::translate("odt", "This document is protected with a password. Open it in the program that made it and save a copy without the password."));
    }
    for (const char *name : {"/content.xml", "/styles.xml"})
        if (m_pkg.partSize(QString::fromLatin1(name)) > wml::kMaxTreeBytes) return fail(QCoreApplication::translate("odt", "A part of the file is too large to read."));
    m_contentXml = m_pkg.part(QStringLiteral("/content.xml"));
    if (!m_content.parse(m_contentXml, &why)) return fail(QCoreApplication::translate("odt", "content.xml can't be read: %1").arg(why));
    m_oc = std::make_unique<Odf>(m_content);
    if (!m_oc->is(m_content.root(), "office:document-content")) return fail(QCoreApplication::translate("odt", "content.xml is not an OpenDocument text."));
    if (m_pkg.hasPart(QStringLiteral("/styles.xml"))) {
        m_stylesXml = m_pkg.part(QStringLiteral("/styles.xml"));
        if (!m_styles.parse(m_stylesXml, &why)) return fail(QCoreApplication::translate("odt", "styles.xml can't be read: %1").arg(why));
        m_os = std::make_unique<Odf>(m_styles);
    }
    if (m_pkg.hasPart(QStringLiteral("/meta.xml"))) {
        // (a meta.xml past the bound is not read, and its properties are left out; the document still opens)
        if (m_pkg.partSize(QStringLiteral("/meta.xml")) <= kMaxMetaBytes) m_metaXml = m_pkg.part(QStringLiteral("/meta.xml"));
        else m_metaTooLarge = true;
    }
    return true;
}

// ---- styles

QByteArray Reader::layoutSettings() const
{
    // The items of the layout settings, but not what is of the person or the machine (the printer, the databases, the view).
    wml::XmlTree t;
    const wml::XmlTree *tree = nullptr;
    if (m_flat) tree = &m_content;
    else if (m_pkg.hasPart(QStringLiteral("/settings.xml"))) {
        if (m_pkg.partSize(QStringLiteral("/settings.xml")) > (qint64(8) << 20) || !t.parse(m_pkg.part(QStringLiteral("/settings.xml")), nullptr)) return QByteArray();
        tree = &t;
    } else return QByteArray();
    const Odf o(*tree);
    static const QRegularExpression skip(QStringLiteral("^(Print|Printer|Current|Rsid|Embed|Save|Load|Protect|FieldAutoUpdate|ChartAutoUpdate|UpdateFromTemplate|ApplyUserData|IsLabelDocument|EmptyDbFieldHidesPara|AllowPrintJobCancel|LinkUpdateMode|StylesNoDefault|ShowRedline|View|Zoom|Language|Country|BeginLine|EndLine)"));
    QByteArray out;
    int kept = 0;
    for (int i = 0; i < tree->count() && kept < 400; ++i) {
        if (!o.is(i, "config:config-item-set") || o.at(i, "config:name") != QLatin1String("ooo:configuration-settings")) continue;
        for (int c = tree->firstChild(i); c >= 0 && kept < 400; c = tree->next(c)) {
            if (!o.is(c, "config:config-item")) continue;
            const QString name = o.at(c, "config:name"), type = o.at(c, "config:type");
            // (the one string we keep: the ruler guides, one short line)
            const bool guides = name == QLatin1String("JeffOfficeRulerGuides") && type == QLatin1String("string") && tree->text(c).size() <= 20000;
            if (skip.match(name).hasMatch() || (!guides && type != QLatin1String("boolean") && type != QLatin1String("int") && type != QLatin1String("short") && type != QLatin1String("long"))) continue;
            out += "<config:config-item config:name=\"" + esc(name) + "\" config:type=\"" + esc(type) + "\">" + esc(tree->text(c), false) + "</config:config-item>";
            ++kept;
        }
        break;
    }
    return out;
}

void Reader::collectFonts(const Odf &o, int root)
{
    const int decls = o.child(root, "office:font-face-decls");
    if (decls < 0) return;
    const wml::XmlTree &t = o.tree();
    for (int c = t.firstChild(decls); c >= 0; c = t.next(c))
        if (o.is(c, "style:font-face")) {
            QString family = o.at(c, "svg:font-family");
            family.remove(QLatin1Char('\''));
            family.remove(QLatin1Char('"'));
            if (family.isEmpty()) family = o.at(c, "style:name");
            // (A list of families, "Batang, 바탕": the face is the first, the way a name is in a .docx.)
            if (family.contains(QLatin1Char(','))) family = family.section(QLatin1Char(','), 0, 0);
            if (family.contains(QLatin1Char(';'))) family = family.section(QLatin1Char(';'), 0, 0);
            m_fonts.insert(o.at(c, "style:name"), family.trimmed());
            const QString generic = o.at(c, "style:font-family-generic");
            if (!generic.isEmpty() && !m_fontKinds.contains(family.trimmed())) m_fontKinds.insert(family.trimmed(), {generic, o.at(c, "style:font-pitch")});
        }
}

void Reader::collectProps(const Odf &o, int node, const QString &kind, Props *into)
{
    const wml::XmlTree &t = o.tree();
    const int jo = t.namespaceId("urn:jeffoffice:odf-extension");
    for (const auto &a : t.attributes(node)) {
        // (the page breaks that are ours are kept apart by their namespace: an attribute of another namespace with the same name is not one)
        if (jo >= 0 && a.ns == jo && (a.local.startsWith("break-") || a.local.startsWith("gutter") || a.local.startsWith("paper-") || a.local == "border-from" || a.local == "kern-size")) into->insert(kind + QStringLiteral("jo:") + QString::fromLatin1(a.local), a.value);
        else into->insert(kind + o.canonical(a.ns, a.local), a.value);
    }
}

QByteArray Reader::tabStopsXml(const Odf &o, int tabs) const
{
    const wml::XmlTree &t = o.tree();
    QByteArray x;
    int count = 0;
    for (int c = t.firstChild(tabs); c >= 0 && count < 200; c = t.next(c)) {
        if (!o.is(c, "style:tab-stop")) continue;
        bool ok = false;
        const qint64 pos = lengthToTwips(o.at(c, "style:position"), &ok);
        if (!ok) continue;
        const QString type = o.at(c, "style:type");
        const char *val = type == QLatin1String("center") ? "center" : type == QLatin1String("right") ? "right" : type == QLatin1String("char") ? "decimal" : "left";
        const QString leader = o.at(c, "style:leader-style"), leaderText = o.at(c, "style:leader-text");
        const char *lead = nullptr;
        if (!leader.isEmpty() && leader != QLatin1String("none")) {
            if (leaderText == QLatin1String("_")) lead = "underscore";
            else if (leaderText == QLatin1String("-")) lead = "hyphen";
            else if (leaderText == QLatin1String(".") || leader == QLatin1String("dotted")) lead = "dot";
            else if (leader == QLatin1String("dash") || leader == QLatin1String("long-dash")) lead = "hyphen";
            else if (leader == QLatin1String("solid")) lead = "underscore";
            else lead = "dot";
        }
        x += QByteArray("<w:tab w:val=\"") + val + "\"" + (lead ? QByteArray(" w:leader=\"") + lead + "\"" : QByteArray()) + " w:pos=\"" + QByteArray::number(pos) + "\"/>";
        ++count;
    }
    return x.isEmpty() ? x : "<w:tabs>" + x + "</w:tabs>";
}

namespace {

// The most columns of unequal widths read (as many as the columns a section makes).
constexpr int kMostColumnSpecs = 45;

// The widths of columns of unequal widths: "relative width,start indent,end indent;" in twips for each, or nothing for a file with no widths. `bad` says a file that has widths that can't be used: more of them than are kept, a count that is not the columns', or a width that is no positive number.
QString columnSpec(const Odf &o, int node, int count, bool *bad)
{
    const wml::XmlTree &t = o.tree();
    QString spec;
    int n = 0;
    *bad = false;
    for (int c = t.firstChild(node); c >= 0; c = t.next(c)) {
        if (!o.is(c, "style:column")) continue;
        if (++n > kMostColumnSpecs) {
            *bad = true;
            return QString();
        }
        QString w = o.at(c, "style:rel-width").trimmed();
        if (w.endsWith(QLatin1Char('*'))) w.chop(1);
        bool ok = false;
        const double rel = w.toDouble(&ok);
        if (!ok || !(rel > 0) || rel > 1e9) {
            *bad = true;
            return QString();
        }
        bool okStart = false, okEnd = false;
        const qint64 start = lengthToTwips(o.at(c, "fo:start-indent"), &okStart), end = lengthToTwips(o.at(c, "fo:end-indent"), &okEnd);
        spec += QString::number(rel, 'g', 12) + QLatin1Char(',') + QString::number(okStart ? std::clamp<qint64>(start, 0, 31680) : 0) + QLatin1Char(',') + QString::number(okEnd ? std::clamp<qint64>(end, 0, 31680) : 0) + QLatin1Char(';');
    }
    if (n > 0 && n != count) *bad = true;
    return n == count && n > 1 ? spec : QString();
}

// The columns element of a section or page: equal ones, or (with their spec, and the width of the text) each one's width and the space after it. `unusable` says a spec that could not be used (the columns are equal then). The widths of the text's columns add up to the text, to the twip: what is left over by the rounding goes to the columns with the most of it, so that a save, a reopen, and a save again write the same widths.
QByteArray columnsXml(int cols, qint64 gap, bool sep, const QString &spec, qint64 textWidth, bool *unusable)
{
    QByteArray x = "<w:cols w:num=\"" + QByteArray::number(cols) + "\" w:space=\"" + QByteArray::number(gap) + "\"" + (sep ? " w:sep=\"1\"" : "");
    struct Col {
        double rel;
        qint64 start, end;
    };
    QVector<Col> list;
    for (const QString &one : spec.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QStringList f = one.split(QLatin1Char(','));
        if (f.size() == 3 && list.size() < kMostColumnSpecs) list.push_back({f[0].toDouble(), f[1].toLongLong(), f[2].toLongLong()});
    }
    double sum = 0;
    for (const Col &c : std::as_const(list)) sum += c.rel;
    if (list.size() != cols || !(sum > 0) || textWidth <= 0) {
        if (!spec.isEmpty() && unusable) *unusable = true;
        return x + "/>";
    }
    QVector<qint64> full(cols);
    QVector<double> fraction(cols);
    qint64 given = 0;
    for (int i = 0; i < cols; ++i) {
        const double exact = list[i].rel * double(textWidth) / sum;
        full[i] = qint64(std::floor(exact + 1e-9));
        fraction[i] = exact - double(full[i]);
        given += full[i];
    }
    for (qint64 left = textWidth - given; left > 0; --left) {
        int best = 0;
        for (int i = 1; i < cols; ++i)
            if (fraction[i] > fraction[best]) best = i;
        ++full[best];
        fraction[best] = -1;
    }
    x += " w:equalWidth=\"0\">";
    for (int i = 0; i < cols; ++i) {
        const qint64 width = std::clamp<qint64>(full[i] - list[i].start - list[i].end, 1, 31680);
        x += "<w:col w:w=\"" + QByteArray::number(width) + "\"";
        if (i < cols - 1) x += " w:space=\"" + QByteArray::number(list[i].end + list[i + 1].start) + "\"";
        x += "/>";
    }
    return x + "</w:cols>";
}

} // namespace

void Reader::collectStyle(const Odf &o, int node, bool automatic)
{
    const wml::XmlTree &t = o.tree();
    StyleDef d;
    d.family = o.at(node, "style:family");
    d.name = o.at(node, "style:name");
    if (d.name.isEmpty()) return;
    d.parent = o.at(node, "style:parent-style-name");
    d.display = o.at(node, "style:display-name");
    d.next = o.at(node, "style:next-style-name");
    d.listStyle = o.at(node, "style:list-style-name");
    d.noList = o.has(node, "style:list-style-name") && d.listStyle.isEmpty();
    d.masterPage = o.at(node, "style:master-page-name");
    d.outlineLevel = o.at(node, "style:default-outline-level").toInt();
    d.automatic = automatic;
    for (int c = t.firstChild(node); c >= 0; c = t.next(c)) {
        if (o.is(c, "style:paragraph-properties")) {
            collectProps(o, c, QStringLiteral("para:"), &d.props);
            const int tabs = o.child(c, "style:tab-stops");
            if (tabs >= 0) d.tabsXml = tabStopsXml(o, tabs);
            // The drop cap (kept as properties of the paragraph, "para:dropcap:" and the name of the attribute).
            if (const int cap = o.child(c, "style:drop-cap"); cap >= 0)
                for (const char *name : {"lines", "length", "distance", "style-name"}) d.props.insert(QStringLiteral("para:dropcap:") + QLatin1String(name), o.at(cap, (QByteArray("style:") + name).constData()));
        } else if (o.is(c, "style:text-properties")) collectProps(o, c, QStringLiteral("text:"), &d.props);
        else if (o.is(c, "style:table-cell-properties")) collectProps(o, c, QStringLiteral("cell:"), &d.props);
        else if (o.is(c, "style:table-properties")) collectProps(o, c, QStringLiteral("tbl:"), &d.props);
        else if (o.is(c, "style:table-column-properties")) collectProps(o, c, QStringLiteral("col:"), &d.props);
        else if (o.is(c, "style:table-row-properties")) collectProps(o, c, QStringLiteral("row:"), &d.props);
        else if (o.is(c, "style:graphic-properties")) {
            collectProps(o, c, QStringLiteral("gr:"), &d.props);
            // (A text frame's columns are a child of its graphic properties.)
            const int cols = o.child(c, "style:columns");
            if (cols >= 0) {
                d.props.insert(QStringLiteral("gr:columns:count"), o.at(cols, "fo:column-count"));
                d.props.insert(QStringLiteral("gr:columns:gap"), o.at(cols, "fo:column-gap"));
            }
        }
        else if (o.is(c, "style:section-properties")) {
            collectProps(o, c, QStringLiteral("sect:"), &d.props);
            const int cols = o.child(c, "style:columns");
            if (cols >= 0) {
                d.props.insert(QStringLiteral("sect:count"), o.at(cols, "fo:column-count"));
                d.props.insert(QStringLiteral("sect:gap"), o.at(cols, "fo:column-gap"));
                if (o.child(cols, "style:column-sep") >= 0) d.props.insert(QStringLiteral("sect:sep"), QStringLiteral("1"));
                bool bad = false;
                d.props.insert(QStringLiteral("sect:cols"), columnSpec(o, cols, o.at(cols, "fo:column-count").toInt(), &bad));
                if (bad) d.props.insert(QStringLiteral("sect:colsBad"), QStringLiteral("1"));
            }
        }
    }
    m_styleDefs.insert(d.family + QLatin1Char('\n') + d.name, d);
    if (!automatic) m_styleOrder.push_back(d.family + QLatin1Char('\n') + d.name);
}

void Reader::collectDefaults(const Odf &o, int node)
{
    const wml::XmlTree &t = o.tree();
    const QString family = o.at(node, "style:family");
    Props p = m_defaults.value(family);
    for (int c = t.firstChild(node); c >= 0; c = t.next(c)) {
        if (o.is(c, "style:paragraph-properties")) collectProps(o, c, QStringLiteral("para:"), &p);
        else if (o.is(c, "style:text-properties")) collectProps(o, c, QStringLiteral("text:"), &p);
    }
    m_defaults.insert(family, p);
}

void Reader::collectListStyle(const Odf &o, int node, bool named)
{
    const wml::XmlTree &t = o.tree();
    ListStyleDef def;
    def.name = o.at(node, "style:name");
    if (def.name.isEmpty()) return;
    if (named && !m_listStyles.contains(def.name) && m_namedLists.size() < wml::kMostListStyles) {
        def.named = true;
        def.display = o.at(node, "style:display-name");
        m_namedLists.push_back(def.name);
    } else if (named && m_listStyles.contains(def.name)) def.named = m_listStyles.value(def.name).named;
    for (int c = t.firstChild(node); c >= 0; c = t.next(c)) {
        const bool bullet = o.is(c, "text:list-level-style-bullet"), number = o.is(c, "text:list-level-style-number"), image = o.is(c, "text:list-level-style-image");
        if (!bullet && !number && !image) continue;
        const int level = o.at(c, "text:level").toInt();
        if (level < 1 || level > 10) continue;
        ListLevel &l = def.level[level - 1];
        l.defined = true;
        l.bullet = bullet || image;
        l.bulletChar = bullet ? o.at(c, "text:bullet-char") : QStringLiteral("•");
        l.numFmt = o.at(c, "style:num-format");
        if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0) l.exactFmt = t.attr(c, "num-fmt", jo);
        l.prefix = o.at(c, "style:num-prefix");
        l.suffix = o.at(c, "style:num-suffix");
        l.display = std::max(1, std::min(10, o.at(c, "text:display-levels").isEmpty() ? 1 : o.at(c, "text:display-levels").toInt()));
        l.start = o.at(c, "text:start-value").isEmpty() ? 1 : o.at(c, "text:start-value").toInt();
        l.textStyle = o.at(c, "text:style-name");
        if (const int tp = o.child(c, "style:text-properties"); tp >= 0) collectProps(o, tp, QStringLiteral("text:"), &l.numberProps);
        const int lp = o.child(c, "style:list-level-properties");
        if (lp >= 0) {
            const int al = o.child(lp, "style:list-level-label-alignment");
            if (al >= 0) {
                bool okL = false, okI = false;
                const qint64 ml = lengthToTwips(o.at(al, "fo:margin-left"), &okL), ti = lengthToTwips(o.at(al, "fo:text-indent"), &okI);
                l.left = okL ? ml : 0;
                l.hanging = okI ? -ti : 0;
                l.hasIndent = true;
            } else {
                bool okS = false, okM = false;
                const qint64 sb = lengthToTwips(o.at(lp, "text:space-before"), &okS), ml = lengthToTwips(o.at(lp, "text:min-label-width"), &okM);
                l.left = (okS ? sb : 0) + (okM ? ml : 0);
                l.hanging = okM ? ml : 0;
                l.hasIndent = okS || okM;
            }
        }
    }
    m_listStyles.insert(def.name, def);
}

void Reader::collectOutline(const Odf &o, int node)
{
    // The outline's levels are written as a list style of their own.
    const wml::XmlTree &t = o.tree();
    ListStyleDef def;
    def.name = QStringLiteral("Outline");
    for (int c = t.firstChild(node); c >= 0; c = t.next(c)) {
        if (!o.is(c, "text:outline-level-style")) continue;
        const int level = o.at(c, "text:level").toInt();
        if (level < 1 || level > 10) continue;
        ListLevel &l = def.level[level - 1];
        l.defined = true;
        l.numFmt = o.at(c, "style:num-format");
        if (const int jo = t.namespaceId("urn:jeffoffice:odf-extension"); jo >= 0) l.exactFmt = t.attr(c, "num-fmt", jo);
        l.prefix = o.at(c, "style:num-prefix");
        l.suffix = o.at(c, "style:num-suffix");
        l.display = std::max(1, std::min(10, o.at(c, "text:display-levels").isEmpty() ? 1 : o.at(c, "text:display-levels").toInt()));
        l.start = o.at(c, "text:start-value").isEmpty() ? 1 : o.at(c, "text:start-value").toInt();
        const int lp = o.child(c, "style:list-level-properties");
        if (lp >= 0) {
            const int al = o.child(lp, "style:list-level-label-alignment");
            if (al >= 0) {
                bool okL = false, okI = false;
                const qint64 ml = lengthToTwips(o.at(al, "fo:margin-left"), &okL), ti = lengthToTwips(o.at(al, "fo:text-indent"), &okI);
                l.left = okL ? ml : 0;
                l.hanging = okI ? -ti : 0;
                l.hasIndent = true;
            } else {
                bool okS = false, okM = false;
                const qint64 sb = lengthToTwips(o.at(lp, "text:space-before"), &okS), ml = lengthToTwips(o.at(lp, "text:min-label-width"), &okM);
                l.left = (okS ? sb : 0) + (okM ? ml : 0);
                l.hanging = okM ? ml : 0;
                l.hasIndent = okS || okM;
            }
        }
    }
    m_outline = def;
    m_hasOutline = true;
    m_listStyles.insert(def.name, def);
}

void Reader::collectPageLayout(const Odf &o, int node)
{
    const wml::XmlTree &t = o.tree();
    PageLayoutDef d;
    const QString name = o.at(node, "style:name");
    for (int c = t.firstChild(node); c >= 0; c = t.next(c)) {
        if (o.is(c, "style:page-layout-properties")) {
            collectProps(o, c, QStringLiteral("page:"), &d.props);
            const int cols = o.child(c, "style:columns");
            if (cols >= 0) {
                d.props.insert(QStringLiteral("page:count"), o.at(cols, "fo:column-count"));
                d.props.insert(QStringLiteral("page:gap"), o.at(cols, "fo:column-gap"));
                if (o.child(cols, "style:column-sep") >= 0) d.props.insert(QStringLiteral("page:sep"), QStringLiteral("1"));
                bool bad = false;
                d.props.insert(QStringLiteral("page:cols"), columnSpec(o, cols, o.at(cols, "fo:column-count").toInt(), &bad));
                if (bad) d.props.insert(QStringLiteral("page:colsBad"), QStringLiteral("1"));
            }
        } else if (o.is(c, "style:header-style") || o.is(c, "style:footer-style")) {
            const bool header = o.is(c, "style:header-style");
            const int hp = o.child(c, "style:header-footer-properties");
            if (hp >= 0) collectProps(o, hp, header ? QStringLiteral("hdr:") : QStringLiteral("ftr:"), &d.props);
        }
    }
    // Section 16.5: the usage belongs to the layout itself; files we wrote before put it on the properties, which stays read (above).
    if (!o.at(node, "style:page-usage").isEmpty()) d.props.insert(QStringLiteral("page:style:page-usage"), o.at(node, "style:page-usage"));
    m_layouts.insert(name, d);
}

void Reader::collectLineNumbers(const Odf &o, int node)
{
    if (o.at(node, "text:number-lines") == QLatin1String("false")) return;
    m_lineNumbers.on = true;
    m_lineNumbers.countBy = std::clamp(o.at(node, "text:increment").toInt(), 1, 1000);
    bool ok = false;
    const qint64 offset = lengthToTwips(o.at(node, "text:offset"), &ok);
    m_lineNumbers.distance = ok ? std::clamp<qint64>(offset, 0, 31680) : 0;
    m_lineNumbers.restartPage = o.at(node, "text:restart-on-page") == QLatin1String("true");
}

void Reader::collectMasterPage(const Odf &o, int node)
{
    const wml::XmlTree &t = o.tree();
    MasterPageDef m;
    m.name = o.at(node, "style:name");
    m.layout = o.at(node, "style:page-layout-name");
    m.next = o.at(node, "style:next-style-name");
    const int jo = t.namespaceId("urn:jeffoffice:odf-extension");
    for (int c = t.firstChild(node); c >= 0; c = t.next(c)) {
        // (an empty header or footer that ours wrote only to keep the standard's order is not a header of the document)
        const bool off = o.at(c, "style:display") == QLatin1String("false") || (jo >= 0 && t.attr(c, "order-only", jo) == QLatin1String("true"));
        if (o.is(c, "style:header")) m.header = off ? -1 : c;
        else if (o.is(c, "style:header-left")) m.headerLeft = off ? -1 : c;
        else if (o.is(c, "style:header-first")) m.headerFirst = off ? -1 : c;
        else if (o.is(c, "style:footer")) m.footer = off ? -1 : c;
        else if (o.is(c, "style:footer-left")) m.footerLeft = off ? -1 : c;
        else if (o.is(c, "style:footer-first")) m.footerFirst = off ? -1 : c;
    }
    m_masters.push_back(m);
}

void Reader::collectStyles(const Odf &o, int root, bool automaticOnly)
{
    const wml::XmlTree &t = o.tree();
    for (int part = t.firstChild(root); part >= 0; part = t.next(part)) {
        const bool common = o.is(part, "office:styles"), automatic = o.is(part, "office:automatic-styles"), master = o.is(part, "office:master-styles");
        if (automaticOnly && !automatic) continue;
        if (!common && !automatic && !master) continue;
        for (int c = t.firstChild(part); c >= 0; c = t.next(c)) {
            if (o.is(c, "style:style")) collectStyle(o, c, automatic);
            else if (o.is(c, "style:default-style")) collectDefaults(o, c);
            else if (o.is(c, "text:list-style")) collectListStyle(o, c, common);
            else if (o.is(c, "text:outline-style")) collectOutline(o, c);
            else if (o.is(c, "style:page-layout")) collectPageLayout(o, c);
            else if (o.is(c, "style:master-page")) collectMasterPage(o, c);
            else if (common && o.is(c, "text:linenumbering-configuration")) collectLineNumbers(o, c);
            else if (common && o.is(c, "draw:fill-image") && !o.at(c, "draw:name").isEmpty() && !m_fillImages.contains(o.at(c, "draw:name"))) {
                // (The first of a name is the one used. Real files hold a few; the picture count a document may have is the most, and the rest are left out.)
                if (m_fillImages.size() < kMaxMadeParts) m_fillImages.insert(o.at(c, "draw:name"), {&o, c});
                else if (!m_fillImagesPast) {
                    m_fillImagesPast = true;
                    left(QCoreApplication::translate("odt", "pictures that fill shapes past the %1 a document may have").arg(kMaxMadeParts));
                }
            }
        }
    }
}

const StyleDef *Reader::style(const QString &family, const QString &name) const
{
    const auto it = m_styleDefs.constFind(family + QLatin1Char('\n') + name);
    return it == m_styleDefs.constEnd() ? nullptr : &it.value();
}

const Props &Reader::ownProps(const QString &family, const QString &name, QString *named, QByteArray *tabs, QString *listStyle, QString *masterPage) const
{
    const QString key = family + QLatin1Char('\n') + name;
    auto it = m_ownCache.constFind(key);
    if (it == m_ownCache.constEnd()) {
        auto own = std::make_shared<Own>();
        // The automatic styles on the way up to the first named one, the nearest last.
        QVector<const StyleDef *> chain;
        QString current = name;
        for (int depth = 0; depth < kMaxStyleChain && !current.isEmpty(); ++depth) {
            const StyleDef *d = style(family, current);
            if (!d) break;
            if (!d->automatic) {
                own->named = current;
                break;
            }
            chain.push_back(d);
            current = d->parent;
        }
        for (int i = int(chain.size()) - 1; i >= 0; --i) {
            for (auto p = chain[i]->props.constBegin(); p != chain[i]->props.constEnd(); ++p) own->props.insert(p.key(), p.value());
            if (!chain[i]->tabsXml.isEmpty()) own->tabs = chain[i]->tabsXml;
            if (!chain[i]->listStyle.isEmpty()) own->listStyle = chain[i]->listStyle;
            if (chain[i]->noList) own->listStyle = QStringLiteral("\x01none");
            if (!chain[i]->masterPage.isEmpty()) own->masterPage = chain[i]->masterPage;
        }
        it = m_ownCache.insert(key, own);
    }
    const Own &own = *it.value();
    if (named) *named = own.named;
    if (tabs && !own.tabs.isEmpty()) *tabs = own.tabs;
    if (listStyle && !own.listStyle.isEmpty()) *listStyle = own.listStyle;
    if (masterPage && !own.masterPage.isEmpty()) *masterPage = own.masterPage;
    return own.props;
}

Props Reader::resolvedUncached(const QString &family, const QString &name, int depth) const
{
    Props out;
    if (depth >= kMaxStyleChain) return out;
    const StyleDef *d = style(family, name);
    if (!d) return m_defaults.value(family);
    out = d->parent.isEmpty() ? m_defaults.value(family) : resolvedUncached(family, d->parent, depth + 1);
    for (auto it = d->props.constBegin(); it != d->props.constEnd(); ++it) out.insert(it.key(), it.value());
    return out;
}

const Props &Reader::resolved(const QString &family, const QString &name) const
{
    const QString key = family + QLatin1Char('\n') + name;
    auto it = m_resolvedCache.constFind(key);
    if (it == m_resolvedCache.constEnd()) it = m_resolvedCache.insert(key, std::make_shared<Props>(resolvedUncached(family, name, 0)));
    return *it.value();
}

// ---- the ids and names of the styles in the .docx

namespace {

struct BuiltIn {
    const char *odf, *id, *name;
};

const BuiltIn kParagraphBuiltIns[] = {
    {"Standard", "Normal", "Normal"},
    {"Title", "Title", "Title"},
    {"Subtitle", "Subtitle", "Subtitle"},
    {"Text body", "BodyText", "Body Text"},
    {"Body Text", "BodyText", "Body Text"},
    {"List Paragraph", "ListParagraph", "List Paragraph"},
    {"Header", "Header", "header"},
    {"Footer", "Footer", "footer"},
    {"Footnote", "FootnoteText", "footnote text"},
    {"Endnote", "EndnoteText", "endnote text"},
    {"Caption", "Caption", "caption"},
    {"Contents Heading", "TOCHeading", "TOC Heading"},
    {"Index Heading", "IndexHeading", "index heading"},
    {"Contents 1", "TOC1", "toc 1"},
    {"Contents 2", "TOC2", "toc 2"},
    {"Contents 3", "TOC3", "toc 3"},
    {"Contents 4", "TOC4", "toc 4"},
    {"Contents 5", "TOC5", "toc 5"},
    {"Contents 6", "TOC6", "toc 6"},
    {"Contents 7", "TOC7", "toc 7"},
    {"Contents 8", "TOC8", "toc 8"},
    {"Contents 9", "TOC9", "toc 9"},
    {"Quotations", "Quote", "Quote"},
    {"Heading 1", "Heading1", "heading 1"},
    {"Heading 2", "Heading2", "heading 2"},
    {"Heading 3", "Heading3", "heading 3"},
    {"Heading 4", "Heading4", "heading 4"},
    {"Heading 5", "Heading5", "heading 5"},
    {"Heading 6", "Heading6", "heading 6"},
    {"Heading 7", "Heading7", "heading 7"},
    {"Heading 8", "Heading8", "heading 8"},
    {"Heading 9", "Heading9", "heading 9"},
};
const BuiltIn kCharacterBuiltIns[] = {
    {"Internet link", "Hyperlink", "Hyperlink"},
    {"Hyperlink", "Hyperlink", "Hyperlink"},
    {"Visited Internet Link", "FollowedHyperlink", "FollowedHyperlink"},
    {"Footnote Characters", "FootnoteReference", "footnote reference"},
    {"Footnote Symbol", "FootnoteReference", "footnote reference"},
    {"Endnote Characters", "EndnoteReference", "endnote reference"},
    {"Endnote Symbol", "EndnoteReference", "endnote reference"},
    {"Strong Emphasis", "Strong", "Strong"},
    {"Emphasis", "Emphasis", "Emphasis"},
};

const BuiltIn *builtInFor(const QString &family, const QString &display)
{
    if (family == QLatin1String("paragraph")) {
        for (const BuiltIn &b : kParagraphBuiltIns)
            if (display == QLatin1String(b.odf)) return &b;
    } else if (family == QLatin1String("text")) {
        for (const BuiltIn &b : kCharacterBuiltIns)
            if (display == QLatin1String(b.odf)) return &b;
    }
    return nullptr;
}

}

bool builtInStyleName(const QString &family, const QString &display, QString *name)
{
    const BuiltIn *b = builtInFor(family, display);
    if (b && name) *name = QString::fromLatin1(b->name);
    return b != nullptr;
}

QString Reader::displayOf(const QString &family, const QString &name) const
{
    const StyleDef *d = style(family, name);
    return d && !d->display.isEmpty() ? d->display : decodeStyleName(name);
}

QString Reader::styleId(const QString &family, const QString &name)
{
    const QString key = family + QLatin1Char('\n') + name;
    const auto it = m_idOfStyle.constFind(key);
    if (it != m_idOfStyle.constEnd()) return it.value();
    const QString display = displayOf(family, name);
    QString id;
    if (const BuiltIn *b = builtInFor(family, display)) id = QString::fromLatin1(b->id);
    else {
        for (const QChar c : display)
            if (c.isLetterOrNumber() && c.unicode() < 128) id += c;
        if (id.isEmpty() || id[0].isDigit()) id.prepend(QLatin1Char('S'));
    }
    const QString base = id;
    // (One id may be a built-in's for two ODF names: the first has it.)
    for (int n = 2; m_idsTaken.contains(id); ++n) id = base + QString::number(n);
    m_idsTaken.insert(id);
    m_idOfStyle.insert(key, id);
    return id;
}

QString Reader::fontFamily(const QString &name) const
{
    return m_fonts.value(name, name);
}

} // namespace jp::office::odt

namespace jp::office::odt {

namespace {

QByteArray num(qint64 v)
{
    return QByteArray::number(v);
}

} // namespace

// ---- pages

const MasterPageDef *Reader::masterNamed(const QString &name) const
{
    for (const MasterPageDef &m : m_masters)
        if (m.name == name) return &m;
    return nullptr;
}

QString Reader::headerPart(int node, bool header)
{
    // A part for each header or footer (an empty one for none, as a section whose first page has none needs one).
    const QString key = QString::number(node) + (header ? QLatin1Char('h') : QLatin1Char('f'));
    const auto it = m_headerParts.constFind(key);
    if (it != m_headerParts.constEnd()) return it.value();
    if (m_headerCount >= kMaxMadeParts) return QString();
    const QString name = QStringLiteral("/word/%1%2.xml").arg(header ? "header" : "footer").arg(++m_headerCount);
    const QString oldOwner = m_owner;
    m_owner = name;
    QVector<Block> blocks;
    if (node >= 0 && m_styleO) convertBlocks(*m_styleO, node, &blocks, 1);
    m_owner = oldOwner;
    const QByteArray tag = header ? "w:hdr" : "w:ftr";
    m_out.addPart(name, QByteArray(kXmlHeader) + "<" + tag + " " + docxNamespaces() + ">" + bodyBlocksXml(blocks, true) + "</" + tag + ">",
                  QString::fromLatin1(kWml) + (header ? QStringLiteral("header+xml") : QStringLiteral("footer+xml")));
    const QString rid = m_out.addRelationship(QStringLiteral("/word/document.xml"), QString::fromLatin1(kRelBase) + (header ? QStringLiteral("header") : QStringLiteral("footer")), name);
    m_headerParts.insert(key, rid);
    return rid;
}

// The background color of the pages of a layout, met in the order of the text. A document has one page color, that of the first page; the others are named when they are not the same.
void Reader::readPageColor(const QString &layoutName)
{
    static const QRegularExpression hexColor(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
    const QString background = m_layouts.value(layoutName).props.value(QStringLiteral("page:fo:background-color")).trimmed();
    const QString color = hexColor.match(background).hasMatch() ? background.mid(1).toUpper() : QString();
    if (!m_pageColorRead) {
        m_pageColorRead = true;
        m_pageColor = color;
        return;
    }
    auto seen = [](const QString &c) { return c.isEmpty() ? QStringLiteral("FFFFFF") : c; };   // (a page with no color is white)
    if (seen(color) != seen(m_pageColor)) m_pageColorsDiffer = true;
}

QByteArray Reader::sectPrXml(const SectionState &s)
{
    const MasterPageDef *m = masterNamed(s.master);
    if (!m && !m_masters.isEmpty()) m = &m_masters.first();
    MasterPageDef use;
    QString layoutName;
    bool titlePg = false;
    if (m) {
        use = *m;
        layoutName = m->layout;
        readPageColor(layoutName);
        const MasterPageDef *next = !m->next.isEmpty() && m->next != m->name ? masterNamed(m->next) : nullptr;
        if (next) {
            // A page set apart that the pages after it do not follow: it is the first page of the section, and the others follow the master it names.
            use = *next;
            readPageColor(next->layout);
            use.headerFirst = m->headerFirst >= 0 ? m->headerFirst : m->header;
            use.footerFirst = m->footerFirst >= 0 ? m->footerFirst : m->footer;
            titlePg = true;
        }
    }
    QByteArray x;
    const PageLayoutDef layout = m_layouts.value(layoutName);
    if (m) {
        auto ref = [&](const char *type, int node, bool header) {
            if (node < 0) return;
            const QString rid = headerPart(node, header);
            if (!rid.isEmpty()) x += QByteArray(header ? "<w:headerReference" : "<w:footerReference") + " w:type=\"" + type + "\" r:id=\"" + rid.toLatin1() + "\"/>";
        };
        ref("default", use.header, true);
        ref("even", use.headerLeft, true);
        ref("first", use.headerFirst, true);
        ref("default", use.footer, false);
        ref("even", use.footerLeft, false);
        ref("first", use.footerFirst, false);
        if (use.headerFirst >= 0 || use.footerFirst >= 0) titlePg = true;
        if (use.headerLeft >= 0 || use.footerLeft >= 0) m_evenOdd = true;
        // A first page that has a header but no footer (or the reverse) has the other empty.
        if (titlePg) {
            if (use.headerFirst < 0 && use.header >= 0) x += "<w:headerReference w:type=\"first\" r:id=\"" + headerPart(-1, true).toLatin1() + "\"/>";
            if (use.footerFirst < 0 && use.footer >= 0) x += "<w:footerReference w:type=\"first\" r:id=\"" + headerPart(-1, false).toLatin1() + "\"/>";
        }
    }
    if (s.continuous) x += "<w:type w:val=\"continuous\"/>";
    auto lp = [&](const char *k) { return layout.props.value(QStringLiteral("page:") + QLatin1String(k)); };
    auto len = [&](const QString &v, qint64 fallback) {
        bool ok = false;
        const qint64 tw = lengthToTwips(v, &ok);
        return ok ? tw : fallback;
    };
    qint64 w = len(lp("fo:page-width"), 12240), h = len(lp("fo:page-height"), 15840);
    auto margin = [&](const char *side, qint64 fallback) {
        QString v = lp((QStringLiteral("fo:margin-") + QLatin1String(side)).toLatin1().constData());
        if (v.isEmpty()) v = lp("fo:margin");
        return len(v, fallback);
    };
    qint64 top = margin("top", 1440), bottom = margin("bottom", 1440), left = margin("left", 1440), right = margin("right", 1440);
    qint64 sideMargins[4] = {top, left, bottom, right};
    const QByteArray pageBorders = pageBordersXml(layout.props, sideMargins, w, h);
    top = sideMargins[0];
    left = sideMargins[1];
    bottom = sideMargins[2];
    right = sideMargins[3];
    const bool hasHeader = use.header >= 0 || use.headerLeft >= 0 || use.headerFirst >= 0, hasFooter = use.footer >= 0 || use.footerLeft >= 0 || use.footerFirst >= 0;
    const qint64 headerDistance = top, footerDistance = bottom;
    // The gutter of ours (the binding's room, which the margins of the file hold, as the format has none): taken out of the margin it is at, and no more of it than that margin has.
    qint64 gutter = std::max<qint64>(0, len(layout.props.value(QStringLiteral("page:jo:gutter")), 0));
    const QString gutterSide = layout.props.value(QStringLiteral("page:jo:gutter-side"));
    const bool gutterTop = gutterSide == QLatin1String("top"), gutterRight = gutterSide == QLatin1String("right");
    if (gutter > 0) gutter = std::min(gutter, gutterTop ? top : gutterRight ? right : left);
    const bool mirrored = lp("style:page-usage") == QLatin1String("mirrored");
    // (With dynamic spacing the space between the header or footer and the text is inside its height, not added to it.)
    const bool dynHeader = layout.props.value(QStringLiteral("hdr:style:dynamic-spacing")) == QLatin1String("true"), dynFooter = layout.props.value(QStringLiteral("ftr:style:dynamic-spacing")) == QLatin1String("true");
    if (hasHeader) top += std::max<qint64>(0, len(layout.props.value(QStringLiteral("hdr:fo:min-height")), 0)) + (dynHeader ? 0 : std::max<qint64>(0, len(layout.props.value(QStringLiteral("hdr:fo:margin-bottom")), 0)));
    if (hasFooter) bottom += std::max<qint64>(0, len(layout.props.value(QStringLiteral("ftr:fo:min-height")), 0)) + (dynFooter ? 0 : std::max<qint64>(0, len(layout.props.value(QStringLiteral("ftr:fo:margin-top")), 0)));
    if (gutter > 0) {
        if (gutterTop) top -= gutter;
        else if (gutterRight) right -= gutter;
        else left -= gutter;
        if (gutterTop) m_gutterAtTop = true;
    }
    if (mirrored) m_mirrorMargins = true;
    w = std::max<qint64>(720, std::min<qint64>(w, 31680));
    h = std::max<qint64>(720, std::min<qint64>(h, 31680));
    x += "<w:pgSz w:w=\"" + num(w) + "\" w:h=\"" + num(h) + "\"" + (lp("style:print-orientation") == QLatin1String("landscape") ? " w:orient=\"landscape\"" : "") + "/>";
    x += "<w:pgMar w:top=\"" + num(top) + "\" w:right=\"" + num(right) + "\" w:bottom=\"" + num(bottom) + "\" w:left=\"" + num(left) + "\" w:header=\"" + num(headerDistance) + "\" w:footer=\"" +
         num(footerDistance) + "\" w:gutter=\"" + num(gutter) + "\"/>";
    {
        // The printer trays: the two numbers of ours, else the standard's tray name when it is a number (it is the other pages' tray; a name that is not a number is left out).
        auto tray = [&](const char *own, const char *standard) -> std::optional<qint64> {
            for (const QString &text : {lp(own), lp(standard)}) {
                bool ok = false;
                const qint64 v = text.trimmed().toLongLong(&ok);
                if (ok && v >= std::numeric_limits<int>::min() && v <= std::numeric_limits<int>::max()) return v;
            }
            return std::nullopt;
        };
        const std::optional<qint64> trayFirst = tray("jo:paper-first", "jo:paper-first"), trayOther = tray("jo:paper-other", "style:paper-tray-name");
        if (trayFirst || trayOther) x += "<w:paperSrc" + (trayFirst ? " w:first=\"" + num(*trayFirst) + "\"" : QByteArray()) + (trayOther ? " w:other=\"" + num(*trayOther) + "\"" : QByteArray()) + "/>";
    }
    x += pageBorders;
    if (m_lineNumbers.on)
        x += "<w:lnNumType w:countBy=\"" + num(m_lineNumbers.countBy) + "\" w:distance=\"" + num(m_lineNumbers.distance) + "\" w:restart=\"" + (m_lineNumbers.restartPage ? "newPage" : "continuous") + "\"/>";
    {
        const QString first = lp("style:first-page-number");
        const bool hasStart = !first.isEmpty() && first != QLatin1String("continue") && first.toInt() > 0 && !s.continuous;
        // (The page's own number format: "1" is decimal, and the formats of other scripts and systems are named by their first numbers.)
        const QString format = jp::numsys::formatOfOdf(lp("style:num-format"), lp("num-fmt"));
        const bool hasFormat = !format.isEmpty() && format != QLatin1String("decimal");
        if (hasStart || hasFormat) x += "<w:pgNumType" + (hasFormat ? " w:fmt=\"" + format.toUtf8() + "\"" : QByteArray()) + (hasStart ? " w:start=\"" + num(first.toInt()) + "\"" : QByteArray()) + "/>";
    }
    // The columns: a section's own, or the page's.
    int cols = s.columns;
    qint64 gap = s.columnGap;
    bool sep = s.separator;
    QString spec = s.colSpec;
    bool specBad = s.colBad;
    if (cols <= 1 && layout.props.contains(QStringLiteral("page:count"))) {
        cols = layout.props.value(QStringLiteral("page:count")).toInt();
        bool ok = false;
        const qint64 g = lengthToTwips(layout.props.value(QStringLiteral("page:gap")), &ok);
        gap = ok ? g : 720;
        sep = layout.props.contains(QStringLiteral("page:sep"));
        spec = layout.props.value(QStringLiteral("page:cols"));
        specBad = layout.props.contains(QStringLiteral("page:colsBad"));
    }
    if (cols > 45) this->left(QCoreApplication::translate("odt", "more than 45 columns in a section or page (opened as one column)"));
    if (cols > 1 && cols <= 45) {
        bool unusable = specBad;
        x += columnsXml(cols, gap, sep, spec, w - left - right - (gutter > 0 && !gutterTop ? gutter : 0), &unusable);
        if (unusable) this->left(QCoreApplication::translate("odt", "columns of different widths that can't be read (opened as equal ones)"));
    }
    if (titlePg) x += "<w:titlePg/>";
    if (gutter > 0 && gutterRight) x += "<w:rtlGutter/>";
    return x;
}

// ---- the whole

void Reader::convertBody(const Odf &o, int body)
{
    const wml::XmlTree &t = o.tree();
    int text = -1;
    for (int c = t.firstChild(body); c >= 0; c = t.next(c))
        if (o.is(c, "office:text")) text = c;
    // The comments that have an end in the text.
    for (int i = 0; i < t.count(); ++i)
        if (o.is(i, "office:annotation-end")) m_annotationEnds.insert(o.at(i, "office:name"));
        else if (o.is(i, "office:annotation") && (!o.at(i, "loext:parent-name").isEmpty() || odfthread::isResolved(o.at(i, "loext:resolved")))) m_commentThreads = true;
    collectChanges(o);
    m_sect = SectionState();
    {
        const MasterPageDef *first = masterNamed(QStringLiteral("Standard"));
        if (!first && !m_masters.isEmpty()) first = &m_masters.first();
        if (first) {
            m_sect.master = first->name;
            bool ok = false;
            const PageLayoutDef layout = m_layouts.value(first->layout);
            const qint64 w = lengthToTwips(layout.props.value(QStringLiteral("page:fo:page-width")), &ok);
            if (ok) {
                auto m = [&](const char *side) {
                    QString v = layout.props.value(QStringLiteral("page:fo:margin-") + QLatin1String(side));
                    if (v.isEmpty()) v = layout.props.value(QStringLiteral("page:fo:margin"));
                    return lengthToTwips(v);
                };
                m_pageTextWidth = double(std::max<qint64>(720, w - m("left") - m("right")));
            }
        }
    }
    QVector<Block> blocks;
    m_sectionsOn = true;
    if (text >= 0) convertBlocks(o, text, &blocks, 0);
    m_sectionsOn = false;
    m_body = bodyBlocksXml(blocks, false);
    m_finalSect = "<w:sectPr>" + sectPrXml(m_sect) + "</w:sectPr>";
    if (m_pageColorsDiffer) left(QCoreApplication::translate("odt", "page colors that differ from page to page (all of the pages have the first page's)"));
}

QDateTime odfDateTime(const QString &text)
{
    static const QRegularExpression form(QStringLiteral("^(\\d{4})-(\\d{2})-(\\d{2})(?:T(\\d{2}):(\\d{2})(?::(\\d{2})(?:\\.\\d{1,9})?)?)?(Z|[+-]\\d{2}:\\d{2})?$"));
    const QRegularExpressionMatch m = form.match(text.trimmed());
    if (!m.hasMatch()) return QDateTime();
    const QDate date(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    const QTime time = m.captured(4).isEmpty() ? QTime(0, 0, 0) : QTime(m.captured(4).toInt(), m.captured(5).toInt(), m.captured(6).toInt());   // (seconds left out are none)
    if (!date.isValid() || !time.isValid()) return QDateTime();
    int offset = 0;
    const QString zone = m.captured(7);
    if (zone.size() == 6) {
        const int hours = zone.mid(1, 2).toInt(), minutes = zone.mid(4, 2).toInt();
        if (hours > 14 || minutes > 59) return QDateTime();
        offset = (hours * 3600 + minutes * 60) * (zone.startsWith(QLatin1Char('-')) ? -1 : 1);
    }
    return QDateTime(date, time, QTimeZone::UTC).addSecs(-offset);   // (the time as written, less how far ahead of UTC it says it is)
}


bool Reader::read(const QByteArray &file, QString *error, QStringList *notes)
{
    m_notes = notes;
    if (!openParts(file, error)) return false;
    const int contentRoot = m_content.root();
    m_styleO = m_os ? m_os.get() : m_oc.get();
    if (m_os) {
        collectFonts(*m_os, m_styles.root());
        collectStyles(*m_os, m_styles.root(), false);
    }
    collectFonts(*m_oc, contentRoot);
    collectStyles(*m_oc, contentRoot, !m_flat);
    int body = m_oc->child(contentRoot, "office:body");
    if (body < 0 || m_oc->child(body, "office:text") < 0) {
        if (error) *error = QCoreApplication::translate("odt", "The file has no text in it.");
        return false;
    }
    m_owner = QStringLiteral("/word/document.xml");
    convertBody(*m_oc, body);
    sayChangeMarksLeftOut();

    const QString rel = QString::fromLatin1(kRelBase), wml = QString::fromLatin1(kWml);
    const QString mainName = QStringLiteral("/word/document.xml");
    m_out.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), mainName);
    // The parts the document reads from.
    m_out.addPart(QStringLiteral("/word/styles.xml"), stylesXml(), wml + QStringLiteral("styles+xml"));
    m_out.addRelationship(mainName, rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    if (!m_nums.isEmpty()) {
        m_out.addPart(QStringLiteral("/word/numbering.xml"), numberingXml(), wml + QStringLiteral("numbering+xml"));
        m_out.addRelationship(mainName, rel + QStringLiteral("numbering"), QStringLiteral("/word/numbering.xml"));
    }
    const QByteArray items = layoutSettings();
    {
        // How the file says its text is laid out, kept with the document so that saving it as an .odt says the same.
        if (!items.isEmpty()) {
            m_out.addPart(QStringLiteral("/word/odfSettings.xml"), QByteArray(kXmlHeader) + "<odf:settings xmlns:odf=\"http://jeffoffice.com/odf\" xmlns:config=\"urn:oasis:names:tc:opendocument:xmlns:config:1.0\">" + items + "</odf:settings>",
                          QStringLiteral("application/xml"));
            m_out.addRelationship(mainName, QStringLiteral("http://jeffoffice.com/relationships/odfSettings"), QStringLiteral("/word/odfSettings.xml"));
        }
    }
    if (!m_fontKinds.isEmpty()) {
        QByteArray f = QByteArray(kXmlHeader) + "<w:fonts " + docxNamespaces() + ">";
        for (auto it = m_fontKinds.constBegin(); it != m_fontKinds.constEnd(); ++it) {
            const QString g = it.value().first;
            const char *fam = g == QLatin1String("roman") ? "roman" : g == QLatin1String("swiss") ? "swiss" : g == QLatin1String("modern") ? "modern" : g == QLatin1String("script") ? "script" : g == QLatin1String("decorative") ? "decorative" : "auto";
            f += "<w:font w:name=\"" + esc(it.key()) + "\"><w:family w:val=\"" + fam + "\"/>" + (it.value().second == QLatin1String("fixed") ? "<w:pitch w:val=\"fixed\"/>" : it.value().second == QLatin1String("variable") ? "<w:pitch w:val=\"variable\"/>" : "") + "</w:font>";
        }
        f += "</w:fonts>";
        m_out.addPart(QStringLiteral("/word/fontTable.xml"), f, wml + QStringLiteral("fontTable+xml"));
        m_out.addRelationship(mainName, rel + QStringLiteral("fontTable"), QStringLiteral("/word/fontTable.xml"));
    }
    {
        QByteArray s = QByteArray(kXmlHeader) + "<w:settings " + docxNamespaces() + ">";
        if (!m_pageColor.isEmpty()) s += "<w:displayBackgroundShape/>";
        if (m_mirrorMargins) s += "<w:mirrorMargins/>";
        if (m_gutterAtTop) s += "<w:gutterAtTop/>";
        if (m_evenOdd) s += "<w:evenAndOddHeaders/>";
        // Book fold printing, kept as two items of ours in the settings.
        if (items.contains("config:name=\"JeffOfficeBookFold\" config:type=\"boolean\">true<")) {
            s += "<w:bookFoldPrinting/>";
            static const QRegularExpression sheets(QStringLiteral("JeffOfficeBookFoldSheets\" config:type=\"int\">(\\d+)<"));
            const QRegularExpressionMatch m = sheets.match(QString::fromLatin1(items));
            if (m.hasMatch() && m.captured(1).toInt() > 0) s += "<w:bookFoldPrintingSheets w:val=\"" + m.captured(1).toUtf8() + "\"/>";
        }
        // The drawing grid's unit, kept as an item of ours (twentieths of a point; the reading of the settings keeps it in range).
        {
            static const QRegularExpression grid(QStringLiteral("JeffOfficeGridSpacing\" config:type=\"int\">(\\d{1,9})<"));
            const QRegularExpressionMatch m = grid.match(QString::fromLatin1(items));
            if (m.hasMatch() && m.captured(1).toInt() > 0) {
                const QByteArray twips = QByteArray::number(m.captured(1).toInt());
                s += "<w:drawingGridHorizontalSpacing w:val=\"" + twips + "\"/><w:drawingGridVerticalSpacing w:val=\"" + twips + "\"/>";
            }
        }
        bool ok = false;
        const qint64 tab = lengthToTwips(m_defaults.value(QStringLiteral("paragraph")).value(QStringLiteral("para:style:tab-stop-distance")), &ok);
        s += "<w:defaultTabStop w:val=\"" + num(ok && tab > 0 ? tab : 720) + "\"/>";
        // Automatic hyphenation, and the lines in a row that may end in a hyphen: the default paragraph style's, or the standard style's.
        {
            const Props defaults = m_defaults.value(QStringLiteral("paragraph"));
            QString hyphenate = defaults.value(QStringLiteral("text:fo:hyphenate"));
            QString ladder = defaults.value(QStringLiteral("para:fo:hyphenation-ladder-count"));
            if (const StyleDef *standard = style(QStringLiteral("paragraph"), QStringLiteral("Standard"))) {
                if (standard->props.contains(QStringLiteral("text:fo:hyphenate"))) hyphenate = standard->props.value(QStringLiteral("text:fo:hyphenate"));
                if (standard->props.contains(QStringLiteral("para:fo:hyphenation-ladder-count"))) ladder = standard->props.value(QStringLiteral("para:fo:hyphenation-ladder-count"));
            }
            if (hyphenate == QLatin1String("true")) {
                s += "<w:autoHyphenation/>";
                const int limit = ladder.toInt();
                if (limit > 0 && limit <= 1000) s += "<w:consecutiveHyphenLimit w:val=\"" + num(limit) + "\"/>";
            }
        }
        // Footnotes set after the text (text:footnotes-position "text") are the settings' w:pos beneathText.
        static const QRegularExpression footnoteConfig(QStringLiteral("<text:notes-configuration\\b[^>]*text:note-class=\"footnote\"[^>]*>"));
        const QRegularExpressionMatch config = footnoteConfig.match(QString::fromUtf8(m_stylesXml.left(4 << 20)));
        if (config.hasMatch() && config.captured(0).contains(QLatin1String("text:footnotes-position=\"text\""))) s += "<w:footnotePr><w:pos w:val=\"beneathText\"/></w:footnotePr>";
        s += "</w:settings>";
        // The ruler guides, kept as an item of ours (the same limits as the settings' own element has).
        {
            static const QRegularExpression guides(QStringLiteral("JeffOfficeRulerGuides\" config:type=\"string\">([^<]*)<"));
            const QRegularExpressionMatch m = guides.match(QString::fromUtf8(items));
            if (m.hasMatch()) s = wml::settingsWithRulerGuides(s, wml::rulerGuidesFromText(m.captured(1)));
        }
        m_out.addPart(QStringLiteral("/word/settings.xml"), s, wml + QStringLiteral("settings+xml"));
        m_out.addRelationship(mainName, rel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
    }
    for (int pass = 0; pass < 2; ++pass) {
        const bool endnotes = pass == 1;
        const QByteArray &bodyXml = endnotes ? m_endnotesBody : m_footnotesBody;
        if (bodyXml.isEmpty()) continue;
        const QByteArray tag = endnotes ? "w:endnote" : "w:footnote";
        const QString name = endnotes ? QStringLiteral("/word/endnotes.xml") : QStringLiteral("/word/footnotes.xml");
        QByteArray x = QByteArray(kXmlHeader) + "<" + tag + "s " + docxNamespaces() + ">";
        x += "<" + tag + " w:type=\"separator\" w:id=\"-1\"><w:p><w:r><w:separator/></w:r></w:p></" + tag + ">";
        x += "<" + tag + " w:type=\"continuationSeparator\" w:id=\"0\"><w:p><w:r><w:continuationSeparator/></w:r></w:p></" + tag + ">";
        x += bodyXml + "</" + tag + "s>";
        m_out.addPart(name, x, wml + (endnotes ? QStringLiteral("endnotes+xml") : QStringLiteral("footnotes+xml")));
        m_out.addRelationship(mainName, rel + (endnotes ? QStringLiteral("endnotes") : QStringLiteral("footnotes")), name);
    }
    if (!m_commentsBody.isEmpty()) {
        m_out.addPart(QStringLiteral("/word/comments.xml"), QByteArray(kXmlHeader) + "<w:comments " + docxNamespaces() + ">" + m_commentsBody + "</w:comments>", wml + QStringLiteral("comments+xml"));
        m_out.addRelationship(mainName, rel + QStringLiteral("comments"), QStringLiteral("/word/comments.xml"));
        if (m_commentThreads) {
            // The replies and the resolved marks, as the extended comments of the other form say them (each names a comment by the id of its last paragraph).
            const std::vector<int> parents = odfthread::parentsOf(m_commentLinks);
            QByteArray x = QByteArray(kXmlHeader) + "<w15:commentsEx xmlns:w15=\"" + kW15 + "\">";
            for (size_t i = 0; i < m_commentLinks.size(); ++i)
                x += "<w15:commentEx w15:paraId=\"" + commentParaId(int(i)) + "\"" + (parents[i] >= 0 ? " w15:paraIdParent=\"" + commentParaId(parents[i]) + "\"" : QByteArray()) +
                     " w15:done=\"" + (m_commentLinks[i].resolved ? "1" : "0") + "\"/>";
            x += "</w15:commentsEx>";
            m_out.addPart(QStringLiteral("/word/commentsExtended.xml"), x, QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.commentsExtended+xml"));
            m_out.addRelationship(mainName, QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/commentsExtended"), QStringLiteral("/word/commentsExtended.xml"));
        }
    }
    m_out.addPart(mainName, QByteArray(kXmlHeader) + "<w:document " + docxNamespaces() + ">" + (m_pageColor.isEmpty() ? QByteArray() : "<w:background w:color=\"" + m_pageColor.toLatin1() + "\"/>") + "<w:body>" + m_body + m_finalSect + "</w:body></w:document>", wml + QStringLiteral("document.main+xml"));
    // The properties the file names.
    PackageProps props;
    int customLeftOut = 0;
    bool notAllRead = m_metaTooLarge;
    if (!m_metaXml.isEmpty()) props = readMetaXml(m_metaXml, &customLeftOut, &notAllRead);
    if (m_metaTooLarge) notAllRead = true;
    if (notAllRead) left(QCoreApplication::translate("jp::office::sheet::Ods", "document properties that could not be read (the file's list of them is too large or damaged, or a value in it is too long): left out"));
    if (customLeftOut > 0) left(QCoreApplication::translate("odt", "custom properties that can't be kept (too many, with no name or a name or value that is too long, or with a name this program keeps for itself): %1 left out").arg(customLeftOut));
    if (props.creator.isEmpty()) props.creator = props.lastModifiedBy;
    if (m_flat || !m_metaXml.isEmpty()) {
        m_out.addPart(QStringLiteral("/docProps/core.xml"), writeCoreProps(QByteArray(), props), QString::fromLatin1(kCorePartType));
        m_out.addRelationship(QStringLiteral("/"), QString::fromLatin1(kCoreRelationship), QStringLiteral("/docProps/core.xml"));
    }
    if (props.totalMinutes >= 0 || props.pages >= 0 || props.words >= 0 || props.characters >= 0 || props.paragraphs >= 0) {
        m_out.addPart(QStringLiteral("/docProps/app.xml"), writeAppProps(QByteArray(), props), QString::fromLatin1(kAppPartType));
        m_out.addRelationship(QStringLiteral("/"), QString::fromLatin1(kAppRelationship), QStringLiteral("/docProps/app.xml"));
    }
    if (!props.custom.isEmpty()) {
        m_out.addPart(QStringLiteral("/docProps/custom.xml"), writeCustomProps(QByteArray(), props), QString::fromLatin1(kCustomPartType));
        m_out.addRelationship(QStringLiteral("/"), QString::fromLatin1(kCustomRelationship), QStringLiteral("/docProps/custom.xml"));
    }
    m_docx = m_out.finish();
    return true;
}

QByteArray toDocxPackage(const QByteArray &file, QString *error, QStringList *notes)
{
    Reader r;
    if (!r.read(file, error, notes)) return QByteArray();
    return r.docx();
}

QByteArray docxWithoutOdfObjects(const QByteArray &docx, QStringList *notes)
{
    Package pkg;
    if (!pkg.readLazy(docx, nullptr)) return docx;
    bool any = false;
    for (const QString &n : pkg.partNames())
        if (n.startsWith(QLatin1String("/word/embeddings/"), Qt::CaseInsensitive)) any = true;
    if (!any) return docx;
    // (the stories that hold one are rewritten: the object is its picture alone)
    QHash<QString, QByteArray> changed;
    QHash<QString, QSet<QString>> goneIds;   // by the part that held them: the relationships of the objects taken out
    for (const QString &n : pkg.partNames()) {
        if (!n.startsWith(QLatin1String("/word/"), Qt::CaseInsensitive) || !n.endsWith(QLatin1String(".xml"), Qt::CaseInsensitive) || n.contains(QLatin1String("/_rels/"))) continue;
        if (pkg.partSize(n) > (qint64(256) << 20)) continue;
        const QByteArray xml = pkg.part(n);
        if (!xml.contains("jo:odf=\"")) continue;
        QByteArray out;
        qsizetype from = 0;
        bool edited = false;
        for (;;) {
            qsizetype at = xml.indexOf("<w:object", from);
            while (at >= 0 && at + 9 < xml.size() && xml[at + 9] != ' ' && xml[at + 9] != '>') at = xml.indexOf("<w:object", at + 9);
            const qsizetype end = at < 0 ? -1 : xml.indexOf("</w:object>", at);
            if (at < 0 || end < 0) break;
            const qsizetype stop = end + 11;
            const QByteArray block = xml.mid(at, stop - at);
            const qsizetype ole = block.indexOf("<o:OLEObject");
            const qsizetype oleEnd = ole < 0 ? -1 : block.indexOf('>', ole);
            const QByteArray oleTag = oleEnd < 0 ? QByteArray() : block.mid(ole, oleEnd - ole + 1);
            if (!oleTag.contains(" jo:odf=\"")) {
                out += xml.mid(from, stop - from);
                from = stop;
                continue;
            }
            out += xml.mid(from, at - from);
            const qsizetype shape = block.indexOf("<v:shape"), shapeEnd = shape < 0 ? -1 : block.indexOf("</v:shape>", shape);
            const qsizetype image = shape < 0 ? -1 : block.indexOf("<v:imagedata", shape);
            if (shape >= 0 && shapeEnd >= 0 && image >= 0 && image < shapeEnd) {
                QByteArray picture = block.mid(shape, shapeEnd + 10 - shape);
                picture.replace(" o:ole=\"\"", "");
                static const QRegularExpression sizes(QStringLiteral(" w:d[xy]aOrig=\"[^\"]*\""));
                QString head = QString::fromUtf8(block.left(block.indexOf('>') + 1));
                head.replace(QLatin1String("<w:object"), QLatin1String("<w:pict")).remove(sizes);
                out += head.toUtf8() + picture + "</w:pict>";
            }
            const qsizetype idAt = oleTag.indexOf(" r:id=\"");
            if (idAt >= 0) goneIds[n].insert(QString::fromUtf8(oleTag.mid(idAt + 7, oleTag.indexOf('"', idAt + 7) - idAt - 7)));
            edited = true;
            from = stop;
        }
        if (!edited) continue;
        out += xml.mid(from);
        changed.insert(n, out);
    }
    if (changed.isEmpty()) return docx;
    // (the relationships of those objects go, and the parts only they named)
    QHash<QString, QVector<Relationship>> kept;
    QSet<QString> candidates, targeted;
    QStringList sources{QStringLiteral("/")};
    sources << pkg.partNames();
    for (const QString &source : std::as_const(sources))
        for (const Relationship &r : pkg.relationships(source)) {
            if (goneIds.value(source).contains(r.id)) {
                if (!r.external) candidates.insert(r.target);
                continue;
            }
            kept[source].push_back(r);
            if (!r.external) targeted.insert(r.target);
        }
    PackageWriter w;
    for (const QString &n : pkg.partNames()) {
        if (candidates.contains(n) && !targeted.contains(n)) continue;
        w.addPart(n, changed.contains(n) ? changed.value(n) : pkg.part(n), pkg.contentType(n));
    }
    for (const QString &source : std::as_const(sources))
        for (const Relationship &r : kept.value(source)) w.addRelationshipWithId(source, r.id, r.type, r.target, r.external);
    if (notes) {
        const QString note = QCoreApplication::translate("odt", "embedded objects made in another kind of file (kept as pictures)");
        if (!notes->contains(note)) notes->append(note);
    }
    return w.finish();
}

} // namespace jp::office::odt
