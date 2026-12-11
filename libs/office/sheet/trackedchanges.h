#pragma once
// What a workbook says about tracked changes (the record of who changed which cell, and when), for what the program does with them so far: it counts them, and tells the person where a copy
// or a read leaves them out. An .xlsx keeps its revision parts as they are in every save (the parts are carried whole, as all that the program has no model of); an .ods or an old .xls does not
// yet, so those are told. Nothing here shows, applies, or records a change.
//
// .xlsx: the headers part (xl/revisions/revisionHeaders.xml) names a log part for each saved session; each record is a child of the log's root (a cell change, a row or column inserted or
// deleted, a move, a sheet inserted or renamed, a format, a note, a defined name, a custom view, a query table, an automatic format, a merge conflict). .ods: a record is a child of
// table:tracked-changes (a cell content change, an insertion, a deletion, a movement). The old .xls has a stream "Revision Log"; only that it is there is known.

#include "office/package.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QXmlStreamAttributes>
#include <QtGlobal>

#include <memory>

namespace jp::office::sheet {

class Workbook;
struct SaveChanges;
struct WorkbookInfo;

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
void setTrackedLimitsForTest(qint64 logBytes = 0, qint64 totalBytes = 0, int logs = 0, qint64 odsBytes = 0);

// The name of the stream of an old .xls that holds the change history of a shared workbook (MS-XLS 2.1.7.14).
constexpr char kXlsRevisionStream[] = "Revision Log";

// The words for tracked changes a copy or a read leaves out.
QString trackedChangesNotKeptText();

// ---- an .ods or an old .xls keeps its history through a copy of the same kind
//
// The history of a workbook read from an .ods or an old .xls is held as it came, to be written back as it was in a copy of the same kind (an .ods copy of an .ods, an .xls copy of an .xls);
// nothing in it is shown, applied, or changed. A copy of another kind does not have it, and says so (the two kinds are not converted into each other yet).
//   .ods: the element table:tracked-changes, written again with the prefixes our .ods writer declares (an element or an attribute in a namespace it does not know carries its own declaration), and
//         without the names of cell and text styles, which name styles of the file that the copy does not have. The tables the records name (counted from 0, as the file counts them) are noted.
//   .xls: the stream "Revision Log", as bytes.
struct KeptHistory {
    enum class Source { None, Ods, Xls } source = Source::None;
    QByteArray odsXml;                 // the element
    QByteArray xlsLog;                 // the stream
    QVector<int> odsTables;            // the tables the records name, sorted, none twice
    bool allTables = false;            // the records name tables in a way that is not followed (a table inserted or deleted, an address that is not a number, too many): any change of rows, columns, or sheets touches them
    bool tooBig = false;               // there is a history, but it is past a limit: it is not held
    QStringList sheets;                // the names of the sheets when the file was read, in the order of the tabs (the numbers the records use mean these sheets)
};

// The most the element of an .ods may come to once written (real files keep a few kilobytes to a few megabytes: a record is about 400 bytes, and a shared workbook keeps a month), and the most
// distinct namespaces the records may use beyond the ones our writer declares (real files use none).
constexpr qint64 kMaxKeptOdsHistoryBytes = 64 * 1024 * 1024;
constexpr int kMaxKeptOdsForeignNamespaces = 64;
constexpr int kMaxKeptOdsTables = 100000;
// The stream of an .xls is held up to the same bound as a part of the log of an .xlsx (kMaxTrackedLogBytes).

// The most bytes of one log that is read or held now (kMaxTrackedLogBytes, or what a test set).
qint64 trackedLogByteLimit();

// The names of a workbook's sheets in the order of its tabs (the sheets in the order the file has them when no order is set yet; a deleted sheet is not in it).
QStringList sheetNamesOf(const WorkbookInfo &info);

// For the reader of an .ods: records the tracked-changes element as the parser meets it (start, text, and end of each token inside it), and gives the history once it is closed.
class OdsHistoryTee {
public:
    OdsHistoryTee();
    ~OdsHistoryTee();
    OdsHistoryTee(const OdsHistoryTee &) = delete;
    OdsHistoryTee &operator=(const OdsHistoryTee &) = delete;
    void start(QStringView ns, QStringView name, const QXmlStreamAttributes &attributes);
    void text(QStringView text);
    void end();
    std::shared_ptr<KeptHistory> finish();
private:
    struct Data;
    std::unique_ptr<Data> d;
};

// For a copy made through the .xlsx that a save makes (the workbook `made` is that .xlsx read back): gives `made` the history to write when the copy is of the kind `book` was read from and the
// history still fits the sheets, and returns the words for the history the copy does not have otherwise (empty when it is kept, or when `book` has none). The history is kept while the rows, columns, and
// sheets it names stand where they were: a change of cells does not touch it, but rows, columns, or cells inserted, deleted, moved, or sorted on a sheet a record names, or a sheet that was added
// before, deleted, or renamed, does (the records point at places by number, and would show the wrong cells), and then the copy does not have it and says so.
// An .xls copy that is protected with a password does not have the history of a shared workbook (its stream is not enciphered with the rest, so it would be readable by anyone): `protectedCopy`.
QStringList carryHistoryToCopy(const Workbook &book, const SaveChanges &changes, Workbook *made, bool toXls, bool protectedCopy);

} // namespace jp::office::sheet
