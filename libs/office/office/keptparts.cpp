#include "office/keptparts.h"

#include "core/syslocale.h"

#include <QCoreApplication>
#include <QStringList>

#include <algorithm>

namespace jp::office {

namespace {

bool hasAny(const QString &where, std::initializer_list<const char *> words)
{
    for (const char *w : words)
        if (where.contains(QLatin1String(w))) return true;
    return false;
}

// A name shown on screen: no control characters, and no longer than kMostKeptPartNameLength.
QString shownName(const QString &name)
{
    QString out;
    out.reserve(std::min<qsizetype>(name.size(), kMostKeptPartNameLength + 1));
    for (const QChar c : name) {
        if (out.size() >= kMostKeptPartNameLength) {
            out += QChar(0x2026);
            break;
        }
        out += c.isNonCharacter() || c.category() == QChar::Other_Control ? QLatin1Char(' ') : c;
    }
    return out;
}

} // namespace

QString keptPartKind(const QString &name, const QString &contentType)
{
    const QString n = name.toLower(), t = contentType.toLower();
    // (parts that Inspect lists in a row of its own)
    if (n.startsWith(QLatin1String("/customxml/")) || n.startsWith(QLatin1String("customxml/")) || n.startsWith(QLatin1String("/xl/externallinks/"))) return QString();
    // Parts that hold things a person may not know are there.
    if (hasAny(n, {"vbaproject", "/vbadata"}) || hasAny(t, {"vbaproject", "vbadata"}) || n.startsWith(QLatin1String("basic/")) || n.startsWith(QLatin1String("scripts/"))) return QCoreApplication::translate("jp::office::KeptParts", "Macro project");
    if (n.contains(QLatin1String("/activex/")) || t.contains(QLatin1String("activex"))) return QCoreApplication::translate("jp::office::KeptParts", "ActiveX control");
    if (n.contains(QLatin1String("/embeddings/")) || hasAny(t, {"oleobject", "ms-office.oleobject", "officedocument.package"}) || n.startsWith(QLatin1String("object ")) || n.startsWith(QLatin1String("/object "))) return QCoreApplication::translate("jp::office::KeptParts", "Embedded object");
    if (n.contains(QLatin1String("printersettings"))) return QCoreApplication::translate("jp::office::KeptParts", "Printer settings");
    if (n.contains(QLatin1String("customui")) || t.contains(QLatin1String("customui"))) return QCoreApplication::translate("jp::office::KeptParts", "Custom ribbon or toolbar");
    if (n.endsWith(QLatin1String("/people.xml")) || hasAny(t, {"people+xml", "ms-excel.person"})) return QCoreApplication::translate("jp::office::KeptParts", "List of the people who worked on the file");
    if (n.contains(QLatin1String("thumbnail"))) return QCoreApplication::translate("jp::office::KeptParts", "Preview picture of the file");
    if (n.contains(QLatin1String("webextension")) || t.contains(QLatin1String("webextension"))) return QCoreApplication::translate("jp::office::KeptParts", "Add-in information");
    if (n.contains(QLatin1String("_xmlsignatures/")) || t.contains(QLatin1String("digital-signature"))) return QCoreApplication::translate("jp::office::KeptParts", "Digital signature");
    if (hasAny(n, {"/revisions/", "revisionheaders", "revisionlog", "usernames.xml"}) || hasAny(t, {"revisionheaders", "revisionlog", "usernames"})) return QCoreApplication::translate("jp::office::KeptParts", "Revision history");
    if (hasAny(n, {"/connections.xml", "/querytables/"}) || hasAny(t, {"connections+xml", "querytable"})) return QCoreApplication::translate("jp::office::KeptParts", "Data connection");
    if (hasAny(n, {"/slicers/", "/timelines/"}) || hasAny(t, {"slicer", "timeline"})) return QCoreApplication::translate("jp::office::KeptParts", "Slicer or timeline");
    if (hasAny(n, {"/glossary/"})) return QCoreApplication::translate("jp::office::KeptParts", "Building blocks");
    // Parts the apps use and show: what a document is made of.
    if (t.startsWith(QLatin1String("image/")) || t.startsWith(QLatin1String("audio/")) || t.startsWith(QLatin1String("video/"))) return QString();
    if (hasAny(t, {".main+xml", "worksheet+xml", "chartsheet", "styles+xml", "numbering+xml", "settings+xml", "websettings", "fonttable", "theme+xml", "header+xml", "footer+xml", "footnotes+xml",
                   "endnotes+xml", "comments", "sharedstrings", "calcchain", "drawing+xml", "drawingml.chart", "chartstyle", "chartcolorstyle", "table+xml", "pivottable", "pivotcache",
                   "diagram", "slide+xml", "slidelayout", "slidemaster", "notesslide", "notesmaster", "handoutmaster", "presprops", "viewprops", "controlproperties", "tablestyles", "commentauthors",
                   "core-properties", "extended-properties", "custom-properties", "vmldrawing", "relationships+xml", "obfuscatedfont", "sheetmetadata", "macroenabled.main"}))
        return QString();
    // (a package of the open document kind: the content, styles, and settings, its list of files, and its pictures)
    if (n == QLatin1String("content.xml") || n == QLatin1String("styles.xml") || n == QLatin1String("meta.xml") || n == QLatin1String("settings.xml") || n == QLatin1String("mimetype")
        || n.startsWith(QLatin1String("meta-inf/")) || n.startsWith(QLatin1String("pictures/")) || n.startsWith(QLatin1String("configurations2/")))
        return QString();
    return QCoreApplication::translate("jp::office::KeptParts", "Other part");
}

KeptPartsList listKeptParts(const QVector<KeptPartInfo> &parts, int mostRows)
{
    KeptPartsList out;
    for (const KeptPartInfo &p : parts) {
        const QString kind = p.kind.isEmpty() ? keptPartKind(p.name, p.contentType) : p.kind;
        if (kind.isEmpty()) continue;
        ++out.count;
        if (p.size > 0) out.bytes += p.size;
        if (out.rows.size() < mostRows) out.rows.push_back({kind, shownName(p.name), std::max<qint64>(p.size, 0)});
        else ++out.more;
    }
    return out;
}

QString keptPartsText(const KeptPartsList &list)
{
    if (list.count == 0) return QString();
    const auto locale = jp::systemLocale();
    QStringList lines;
    lines << QCoreApplication::translate("jp::office::KeptParts", "Size in all: %1.").arg(locale.formattedDataSize(list.bytes));
    for (const KeptPartRow &r : list.rows)
        lines << QCoreApplication::translate("jp::office::KeptParts", "%1: %2, %3").arg(r.kind, r.name, locale.formattedDataSize(r.size));
    if (list.more > 0) lines << QCoreApplication::translate("jp::office::KeptParts", "And %1 more.").arg(locale.toString(list.more));
    return lines.join(QLatin1Char('\n'));
}

} // namespace jp::office
