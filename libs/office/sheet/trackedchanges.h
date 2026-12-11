#pragma once
// What a workbook says about tracked changes (the record of who changed which cell, and when), for what the program does with them so far: it counts them, and tells the person where a copy
// or a read leaves them out. An .xlsx keeps its revision parts as they are in every save (the parts are carried whole, as all that the program has no model of); an .ods or an old .xls does not
// yet, so those are told. Nothing here shows, applies, or records a change.
//
// .xlsx: the headers part (xl/revisions/revisionHeaders.xml) names a log part for each saved session; each record is a child of the log's root (a cell change, a row or column inserted or
// deleted, a move, a sheet inserted or renamed, a format, a note, a defined name, a custom view, a query table, an automatic format, a merge conflict). .ods: a record is a child of
// table:tracked-changes (a cell content change, an insertion, a deletion, a movement). The old .xls has a stream "Revision Log"; only that it is there is known.

#include "office/package.h"

#include <QString>
#include <QtGlobal>

namespace jp::office::sheet {

struct TrackedChangesInfo {
    qint64 records = 0;      // the records counted
    bool leftOut = false;    // there may be more than that: a limit stopped the count, or the file's kind (an old .xls) is not counted
    bool any() const { return records > 0 || leftOut; }
    bool operator==(const TrackedChangesInfo &o) const { return records == o.records && leftOut == o.leftOut; }
};

// What a real file has is a few kilobytes of log for each session (a shared workbook keeps 30 days by default), and tens of sessions; these are at least ten times the most that is known.
constexpr qint64 kMaxTrackedLogBytes = 32 * 1024 * 1024;      // one log part, once inflated: a larger one is not read (it counts as records not counted)
constexpr qint64 kMaxTrackedTotalBytes = 128 * 1024 * 1024;   // all the logs of the workbook together
constexpr int kMaxTrackedLogs = 10000;                        // the log parts a headers part may name

// Counts the records in the logs that the workbook's revision headers part names (none when there is no such part). Each log is scanned once, in a flat walk: nesting is never followed.
TrackedChangesInfo countXlsxRevisions(const jp::office::Package &package, const QString &mainPart);

// For tests: lower the limits above (0 keeps the usual one) and put them back with no arguments.
void setTrackedLimitsForTest(qint64 logBytes = 0, qint64 totalBytes = 0, int logs = 0);

// The name of the stream of an old .xls that holds the change history of a shared workbook (MS-XLS 2.1.7.14).
constexpr char kXlsRevisionStream[] = "Revision Log";

// The words for tracked changes a copy or a read leaves out.
QString trackedChangesNotKeptText();

} // namespace jp::office::sheet
