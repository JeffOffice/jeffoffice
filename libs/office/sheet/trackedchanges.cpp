#include "sheet/trackedchanges.h"

#include "sheet/xmlscan.h"

#include <QCoreApplication>

#include <atomic>

namespace jp::office::sheet {

namespace {

std::atomic<qint64> g_logBytes{0}, g_totalBytes{0};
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

void setTrackedLimitsForTest(qint64 logBytes, qint64 totalBytes, int logs)
{
    g_logBytes = logBytes;
    g_totalBytes = totalBytes;
    g_logs = logs;
}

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

} // namespace jp::office::sheet
