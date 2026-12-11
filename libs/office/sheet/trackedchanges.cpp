#include "sheet/trackedchanges.h"

#include "sheet/xlsxsave.h"
#include "sheet/xmlscan.h"

#include <QCoreApplication>
#include <QHash>
#include <QSet>

#include <algorithm>
#include <atomic>

namespace jp::office::sheet {

namespace {

std::atomic<qint64> g_logBytes{0}, g_totalBytes{0}, g_odsBytes{0};
std::atomic<int> g_logs{0};

// The elements a revision log may hold directly under its root (ECMA-376 part 1, 18.11.1.16).
bool isRevisionRecord(QByteArrayView name)
{
    static constexpr QByteArrayView names[] = {"rcc", "rrc", "rm", "ris", "rfmt", "rcmt", "rdn", "rcv", "rsnm", "rqt", "raf", "rcft"};
    for (const QByteArrayView n : names)
        if (name == n) return true;
    return false;
}

// The records directly under the root `revisions`; a document with another root has none. The walk keeps a depth number and nothing else, so no nesting can make it deeper than it is long.
qint64 countRecords(const QByteArray &xml)
{
    xmlscan::Tag t;
    qsizetype pos = 0;
    qint64 depth = 0, records = 0;
    bool first = true;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (first) {
            first = false;
            if (t.closing || t.local != QByteArrayView("revisions")) return 0;
        }
        if (t.closing) {
            if (--depth <= 0) break;
            continue;
        }
        if (depth == 1 && isRevisionRecord(t.local)) ++records;
        if (!t.selfClosing) ++depth;
        else if (depth == 0) break;
    }
    return records;
}

} // namespace

void setTrackedLimitsForTest(qint64 logBytes, qint64 totalBytes, int logs, qint64 odsBytes)
{
    g_odsBytes = odsBytes;
    g_logBytes = logBytes;
    g_totalBytes = totalBytes;
    g_logs = logs;
}

qint64 trackedLogByteLimit() { return g_logBytes > 0 ? g_logBytes.load() : kMaxTrackedLogBytes; }

TrackedChangesInfo countXlsxRevisions(const jp::office::Package &package, const QString &mainPart)
{
    TrackedChangesInfo out;
    const qint64 logLimit = g_logBytes > 0 ? g_logBytes.load() : kMaxTrackedLogBytes;
    const qint64 totalLimit = g_totalBytes > 0 ? g_totalBytes.load() : kMaxTrackedTotalBytes;
    const int logsLimit = g_logs > 0 ? g_logs.load() : kMaxTrackedLogs;
    qint64 scanned = 0;
    for (const jp::office::Relationship &headers : package.relationshipsOfType(mainPart, QStringLiteral("/revisionHeaders"))) {
        if (headers.external || !package.hasPart(headers.target)) continue;
        int logs = 0;
        for (const jp::office::Relationship &log : package.relationshipsOfType(headers.target, QStringLiteral("/revisionLog"))) {
            // (a log that is not there is one Excel dropped from its history: the headers still name it)
            if (log.external || !package.hasPart(log.target)) continue;
            if (++logs > logsLimit) {
                out.leftOut = true;
                break;
            }
            const qint64 size = package.partSize(log.target);
            if (size < 0) continue;
            if (size > logLimit || scanned + size > totalLimit) {
                out.leftOut = true;
                continue;
            }
            scanned += size;
            out.records += countRecords(package.part(log.target));
        }
        break;   // (a package has at most one headers part)
    }
    return out;
}

QString trackedChangesNotKeptText() { return QCoreApplication::translate("Sheet", "tracked changes (who changed which cell, and when)"); }

// ---- the history of an .ods

namespace {

const QString kOfficeNs = QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:office:1.0");
const QString kTableNs = QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:table:1.0");
const QString kTextNs = QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:text:1.0");

// The namespaces that the root of an .ods written here declares (odssave.cpp's kNamespaces), with the prefixes it gives them.
const QHash<QString, QString> &knownPrefixes()
{
    static const QHash<QString, QString> map = {
        {kOfficeNs, QStringLiteral("office")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:style:1.0"), QStringLiteral("style")},
        {kTextNs, QStringLiteral("text")},
        {kTableNs, QStringLiteral("table")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:drawing:1.0"), QStringLiteral("draw")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0"), QStringLiteral("fo")},
        {QStringLiteral("http://www.w3.org/1999/xlink"), QStringLiteral("xlink")},
        {QStringLiteral("http://purl.org/dc/elements/1.1/"), QStringLiteral("dc")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:meta:1.0"), QStringLiteral("meta")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0"), QStringLiteral("number")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0"), QStringLiteral("svg")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:of:1.2"), QStringLiteral("of")},
        {QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:config:1.0"), QStringLiteral("config")},
        {QStringLiteral("urn:org:documentfoundation:names:experimental:calc:xmlns:calcext:1.0"), QStringLiteral("calcext")},
        {QStringLiteral("http://openoffice.org/2009/table"), QStringLiteral("tableooo")},
        {QStringLiteral("urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0"), QStringLiteral("loext")},
        {QStringLiteral("urn:jeffoffice:odf-extension"), QStringLiteral("jo")},
    };
    return map;
}

void escapeInto(QByteArray *out, QStringView text, bool attribute)
{
    const QByteArray bytes = text.toUtf8();
    for (const char c : bytes) {
        switch (c) {
        case '&': *out += "&amp;"; break;
        case '<': *out += "&lt;"; break;
        case '>': *out += "&gt;"; break;
        case '"':
            if (attribute) *out += "&quot;";
            else *out += c;
            break;
        case '\t':
        case '\n':
        case '\r':
            if (attribute) *out += "&#" + QByteArray::number(int(c)) + ";";
            else *out += c;
            break;
        default: *out += c;
        }
    }
}

} // namespace

struct OdsHistoryTee::Data {
    QByteArray out;
    QByteArray pending;           // the start tag just written, until the next token says whether it ends here
    bool pendingOpen = false;
    int depth = 0;
    QVector<QByteArray> names;    // the names of the open elements
    QHash<QString, QString> foreign;   // the namespaces beyond the known ones, with the prefixes they were given
    QSet<int> tables;
    bool allTables = false;
    bool over = false;
    bool any = false;
    qint64 limit = 0;
    QString prefixOf(const QString &ns, QByteArray *declarations)
    {
        if (ns.isEmpty()) return QString();
        const auto known = knownPrefixes().constFind(ns);
        if (known != knownPrefixes().constEnd()) return known.value();
        auto it = foreign.constFind(ns);
        if (it == foreign.constEnd()) {
            if (foreign.size() >= kMaxKeptOdsForeignNamespaces) {
                over = true;
                return QStringLiteral("x");
            }
            it = foreign.insert(ns, QStringLiteral("x%1").arg(foreign.size() + 1));
        }
        QByteArray d = " xmlns:" + it.value().toUtf8() + "=\"";
        escapeInto(&d, ns, true);
        d += "\"";
        if (!declarations->contains(d)) *declarations += d;
        return it.value();
    }
    void flushOpen()
    {
        if (!pendingOpen) return;
        out += pending + ">";
        pending.clear();
        pendingOpen = false;
    }
    void check()
    {
        if (!over && out.size() > limit) over = true;
        if (over) {
            out.clear();
            out.squeeze();
        }
    }
};

OdsHistoryTee::OdsHistoryTee() : d(std::make_unique<Data>()) { d->limit = g_odsBytes > 0 ? g_odsBytes.load() : kMaxKeptOdsHistoryBytes; }
OdsHistoryTee::~OdsHistoryTee() = default;

void OdsHistoryTee::start(QStringView ns, QStringView name, const QXmlStreamAttributes &attributes)
{
    if (d->over) {
        ++d->depth;
        return;
    }
    d->any = true;
    d->flushOpen();
    QByteArray declarations;
    const QString nsText = ns.toString();
    const QString prefix = d->prefixOf(nsText, &declarations);
    QByteArray qname = (prefix.isEmpty() ? QByteArray() : prefix.toUtf8() + ":") + name.toUtf8();
    QByteArray tag = "<" + qname;
    const bool isTable = nsText == kTableNs;
    const QStringView elementName = name;
    for (const QXmlStreamAttribute &a : attributes) {
        const QString ans = a.namespaceUri().toString();
        const QStringView local = a.name();
        // (the names of styles are the file's own: the copy has styles of its own, and a record that names one of the file's would name nothing)
        if ((ans == kTableNs || ans == kTextNs) && local == QLatin1String("style-name")) continue;
        if (ans == kTableNs) {
            if (local == QLatin1String("table") || local == QLatin1String("start-table") || local == QLatin1String("end-table")) {
                bool good = false;
                const int n = a.value().toInt(&good);
                if (!good || n < 0) d->allTables = true;
                else if (d->tables.size() < kMaxKeptOdsTables) d->tables.insert(n);
                else d->allTables = true;
            } else if (isTable && local == QLatin1String("type") && a.value() == QLatin1String("table") && (elementName == QLatin1String("insertion") || elementName == QLatin1String("deletion"))) {
                d->allTables = true;   // (a table put in or taken out moves the numbers of the others)
            }
        }
        const QString ap = d->prefixOf(ans, &declarations);
        tag += " " + (ap.isEmpty() ? QByteArray() : ap.toUtf8() + ":") + local.toUtf8() + "=\"";
        escapeInto(&tag, a.value(), true);
        tag += "\"";
    }
    d->pending = tag + declarations;
    d->pendingOpen = true;
    d->names.append(qname);
    ++d->depth;
    d->check();
}

void OdsHistoryTee::text(QStringView text)
{
    if (d->over || d->depth <= 0 || text.isEmpty()) return;
    d->flushOpen();
    escapeInto(&d->out, text, false);
    d->check();
}

void OdsHistoryTee::end()
{
    if (d->depth > 0) --d->depth;
    if (d->over || d->names.isEmpty()) return;
    const QByteArray qname = d->names.takeLast();
    if (d->pendingOpen) {
        d->out += d->pending + "/>";
        d->pending.clear();
        d->pendingOpen = false;
    } else {
        d->out += "</" + qname + ">";
    }
    d->check();
}

std::shared_ptr<KeptHistory> OdsHistoryTee::finish()
{
    if (!d->any) return nullptr;
    auto h = std::make_shared<KeptHistory>();
    h->source = KeptHistory::Source::Ods;
    if (d->over) {
        h->tooBig = true;
        return h;
    }
    h->odsXml = d->out;
    h->allTables = d->allTables;
    QVector<int> tables(d->tables.cbegin(), d->tables.cend());
    std::sort(tables.begin(), tables.end());
    h->odsTables = tables;
    return h;
}

QStringList sheetNamesOf(const WorkbookInfo &info)
{
    QStringList names;
    if (!info.order.isEmpty()) {
        for (int place : info.order)
            if (place >= 0 && place < info.sheets.size() && !info.sheets[place].deleted) names << info.sheets[place].name;
    } else {
        for (const SheetEntry &s : info.sheets)
            if (!s.deleted) names << s.name;
    }
    return names;
}

// ---- keeping it through a copy

namespace {

QString droppedByEditsText()
{
    return QCoreApplication::translate("Sheet", "tracked changes (rows, columns, or sheets they point at were changed since the file was opened, so they would no longer match)");
}

QString tooBigText() { return QCoreApplication::translate("Sheet", "tracked changes (too many to keep)"); }

// Whether the edits made since the file was read moved what the records name.
bool historyIsStale(const KeptHistory &h, const SaveChanges &changes, const Workbook &made)
{
    // (a sheet put in front of the others, taken out, or renamed changes what the numbers mean; one put at the end does not)
    const QStringList &was = h.sheets, now = sheetNamesOf(made.info());
    if (now.size() < was.size() || now.mid(0, was.size()) != was) return true;
    const QSet<int> named(h.odsTables.cbegin(), h.odsTables.cend());
    auto touches = [&](int sheet) { return h.allTables || named.contains(sheet); };
    for (const StructEdit &e : changes.edits) {
        if (e.kind == StructEdit::Kind::Offset) continue;
        if (touches(e.sheet)) return true;
        if (e.kind == StructEdit::Kind::Move && touches(e.toSheet)) return true;
    }
    for (const CellPermute &p : changes.permutes)
        if (touches(p.sheet)) return true;
    return false;
}

} // namespace

QStringList carryHistoryToCopy(const Workbook &book, const SaveChanges &changes, Workbook *made, bool toXls, bool protectedCopy)
{
    const std::shared_ptr<const KeptHistory> h = book.keptHistory();
    if (!h || h->source == KeptHistory::Source::None) return {};
    const bool sameKind = (h->source == KeptHistory::Source::Xls) == toXls;
    if (!sameKind) return {trackedChangesNotKeptText()};
    if (h->tooBig) return {tooBigText()};
    if (toXls && protectedCopy) return {trackedChangesNotKeptText()};
    // (the log of an .xls is not read, so which sheets it names is not known)
    if (h->source == KeptHistory::Source::Xls) {
        auto all = std::make_shared<KeptHistory>(*h);
        all->allTables = true;
        if (historyIsStale(*all, changes, *made)) return {droppedByEditsText()};
    } else if (historyIsStale(*h, changes, *made)) {
        return {droppedByEditsText()};
    }
    made->setKeptHistory(h);
    return {};
}

} // namespace jp::office::sheet
