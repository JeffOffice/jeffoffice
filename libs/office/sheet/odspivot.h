#pragma once
// The pivot tables of an OpenDocument spreadsheet (table:data-pilot-table) and the model's (pivot.h, pivotbook.h). A table of the document is read when it is made from a range of cells
// of the same workbook and has nothing this program's pivot tables lack (grouping, a filter on the data, the top or bottom items, values shown as differences from an item, data from
// outside the workbook). It becomes a pivot cache made from the cells of its source (a document stores no records) and a pivot table of the model, which is worked with and saved as
// the tables an .xlsx file holds are. Every other table is told, and the cells it shows stay as the ordinary cells the document has.

#include "sheet/sheetmodel.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include <vector>

namespace jp::office::sheet {

class Workbook;

// What a document may have of pivot tables that is kept, at the most (real workbooks have a few tables of a dozen fields): each a bound on work a file can multiply.
constexpr qint64 kMaxOdsPivotsRead = 1000;              // the tables looked at (a count past it is told)
constexpr qint64 kMaxOdsPivotsHeld = 200;               // the tables kept
constexpr qint64 kMaxOdsPivotBytes = qint64(4) << 20;   // one table's element
constexpr qint64 kMaxOdsPivotFields = 1000;             // the fields of one table
constexpr qint64 kMaxOdsPivotMembers = 100000;          // the members named in one table
constexpr qint64 kMaxOdsPivotSourceCells = qint64(20) << 20;   // the cells of the sources of all the tables kept together (one table's is bound by kPivotMaxCreateCells)
constexpr qsizetype kMaxOdsPivotName = 255;

struct OdsPivotField {
    QString source;         // source-field-name
    QString orientation;    // row, column, data, page, hidden
    QString function;       // of a data field
    QString displayName;    // (an extension some programs write) the name a data field is shown by
    bool dataLayout = false;   // the field that stands for the values
    QString selectedPage;
    bool hasSelectedPage = false;
    bool subtotalsGiven = false;
    QStringList subtotals;
    QStringList hiddenMembers, collapsedMembers;
    QString sortMode, sortOrder, sortDataField;
    bool addEmptyLines = false;
    QString reference;      // the field-reference type
    QString referenceField, referenceMember, referenceMemberType;
};

struct OdsPivotDef {
    QString name;
    QString targetSheet, sourceSheet;
    CellRange target, source;
    bool grandRows = true, grandColumns = true;   // a total row (at the bottom), a total column (at the right)
    std::vector<OdsPivotField> fields;
    QStringList whyNot;     // the reasons this table can't be kept (words for the person)
};

// The tables the document's content has (at the most kMaxOdsPivotsRead), found by their element; `head` and `tail` are the start and end tag of the document's root, which declare the
// spaces the table's attributes are in. `sheetNames`: the names sheets were given when they were made valid, by the name the document had.
std::vector<OdsPivotDef> readOdsPivotDefs(const QByteArray &content, const QByteArray &head, const QByteArray &tail, const QHash<QString, QString> &sheetNames);

struct OdsPivotReport {
    qint64 total = 0, held = 0;
    bool totalIsLeast = false;   // the count of the tables the document has stopped at its bound
    QStringList reasons;    // why the others are not kept, once each
};
// Puts the tables that can be kept in the workbook's pivot book (the cache from the cells of the source, made once for the tables over the same cells, the table with its fields). `maxSourceCells`: the cells of the caches made, all together. `total` is the tables the document has.
OdsPivotReport addOdsPivots(const Workbook &book, const std::vector<OdsPivotDef> &defs, qint64 total, qint64 maxSourceCells = kMaxOdsPivotSourceCells);
// The line the notice of what is not kept gets for the tables that were not (empty when all are).
QString odsPivotNotice(const OdsPivotReport &report);

// ---- writing
struct OdsPivotsOut {
    QString xml;            // the table:data-pilot-tables element (empty if none)
    int written = 0;
    int notWritten = 0;
    bool namesLost = false; // a data field has a name of its own, which the standard has no place for
};
// The pivot tables of the workbook on the sheets written (`written`: the sheet's place in the workbook, and the name it is written with), as the document holds them.
OdsPivotsOut odsPivotsOf(const Workbook &book, const std::vector<std::pair<int, QString>> &written, bool makeXml);
// The words a copy says of the tables it can't hold (empty if all can be).
QStringList odsPivotCopyNotes(const OdsPivotsOut &out);

} // namespace jp::office::sheet
