#pragma once
// The pivot tables and pivot caches of a workbook as a person changes them. The tables are read when the workbook is opened (they are small); a cache, with its records, when it is first needed.
// A table or a cache is held in a shared pointer, so that a step of Undo holds what it was and what it is without a copy of the records; a part that was not changed is not written (the file's
// part is kept to the byte), one that was is made from the file's own with the changes.

#include "sheet/cellref.h"
#include "sheet/pivot.h"
#include "sheet/refshift.h"

#include <functional>
#include <map>
#include <mutex>
#include <memory>
#include <vector>

namespace jp::office { class Package; }

namespace jp::office::sheet {

class Workbook;

// The cells above a table's own where its filters are (empty when it has none, or has no room for them above).
CellRange pivotPageArea(const PivotTable &table, const CellRange &location);

// The cells a table or a defined name of a pivot table's data stands for: a table (without its row of totals), a name of one range of a sheet, or a name that is another name (followed up to 8 deep, so
// that a name that names itself ends). False for what is not found, a sheet that is deleted or is not a worksheet, or a name that is not one range.
// `nameText`, when given, says what a defined name of the workbook stands for NOW (the workbook's own list is as the file had it, and the names move with the rows and columns that are put in or taken
// out): it gives false for a name that is gone. A table is as the workbook holds it.
using PivotNameText = std::function<bool(const QString &name, int scope, QString *text)>;
bool pivotNameSource(const Workbook &book, const QString &name, int *sheet, CellRange *range, const PivotNameText &nameText = {}, int depth = 0);

struct PivotCacheEntry {
    QString definitionPart, recordsPart;           // the parts, as the package names them (no records part: the file does not keep the data)
    std::shared_ptr<const PivotCache> cache, fileCache;   // as it is now, and as the file has it; null until it is read
    bool tried = false;
    QString why;                                   // when it can't be used
    int sourceSheet = -1;                          // the sheet the source range is on (its place), -1 for a source that is a name or a table, or a sheet that is gone
    CellRange source, fileSource;                  // the range now, and as the file has it
    QString fileSheetName;                         // the sheet the file names as the source's
    QString sourceName;                            // a defined name or a table the source is
    bool unreadable = false;                       // too big, or nested too deep, to be worked with (the part is kept as it is)
    bool isNew = false;                            // made by a person in this session: its parts are not in the file
    QByteArray created;                            // for a new one: the definition the parts are made from
    bool external = false;                         // the data is in another workbook file (the cache's externalTarget; its sheet, ref, and name are in that file): it is not a range of this one, and is not moved when rows move
};

struct PivotTableEntry {
    int sheet = 0;                                 // the sheet the table is on
    QString part;                                  // the table's part
    int cache = -1;                                // its place in the caches
    std::shared_ptr<const PivotTable> table, fileTable;
    bool structureChanged = false;                 // the fields were moved: the formats the file has for the old layout are left out of the part
    QString why;                                   // when the table can't be read
    CellRange fallback;                            // where the cells are, read apart, for a table that can't be read whole
    bool loaded = false;                           // the part was read (it is when it is first asked for)
    bool isNew = false;                            // made by a person in this session
    QByteArray created;                            // for a new one: the definition the part is made from
    QString name;                                  // for a new one: what it is called
};

class PivotBook {
public:
    // The sheets' worksheet parts, by the places of the sheets (empty for a sheet that is not one).
    PivotBook(const Package *package, const QVector<QString> &sheetParts, const QStringList &sheetNames, jp::calc::DateSystem dates);

    int tableCount() const { return int(m_tables.size()); }
    // (a table is read when it is first asked for; where it is, and which cache it is made from, are known from the start)
    const PivotTableEntry &table(int i) const;
    int cacheCount() const { return int(m_caches.size()); }
    // The cache, read now if it was not (null, with `why`, when it can't be).
    const PivotCacheEntry &cache(int i) const;
    // What a formula that asks about a pivot table needs, taken together under a lock (the calculation runs on another thread): the table that covers the cell (its own cells, or the
    // filters above them), its cache, and the cells it shows worked out from them (kept for the next ask until the table or the cache is changed).
    struct View {
        std::shared_ptr<const PivotTable> table;
        std::shared_ptr<const PivotCache> cache;
        std::shared_ptr<const PivotGrid> grid;
        std::shared_ptr<const PivotLookup> lookup;   // for GETPIVOTDATA
        CellRange where;   // the table's cells
        int index = -1;
    };
    bool viewAt(int sheet, quint32 row, quint32 col, View *out) const;
    // The tables of a sheet, by their places.
    std::vector<int> tablesOn(int sheet) const;
    // The tables that are made from a cache.
    std::vector<int> tablesOfCache(int cache) const;
    // The cells the table covers (not valid when it can't be read: then it is taken to be the whole sheet by whoever asks).
    CellRange locationOf(int i) const;
    // The table was changed (and so was read), and the sheet it is on.
    // The file has the tables and caches as they are now (a save was made): what was written is what later changes are measured from, so that an Undo back to the file's old state is a change again.
    // Those made in this session are the file's own from then on (their parts are in it).
    void markSaved(const QStringList &sheetNames);
    bool tableChanged(int i) const { return m_tables[size_t(i)].table != m_tables[size_t(i)].fileTable; }
    int sheetOfTable(int i) const { return m_tables[size_t(i)].sheet; }

    // ---- changes (the window's thread). The same call puts a state back for Undo.
    void setTable(int i, std::shared_ptr<const PivotTable> table, bool structureChanged);
    void setCache(int i, std::shared_ptr<const PivotCache> cache, const CellRange &source, int sourceSheet, const QString &sourceName);
    // Rows and columns inserted or deleted: the sources that are ranges follow. Returns what each was, for putSourcesBack.
    struct SourcePlace {
        int cache;
        CellRange was;
    };
    std::vector<SourcePlace> moveSources(const StructEdit &edit);
    void putSourcesBack(const std::vector<SourcePlace> &places);
    // The cells a table takes: its own, and the filters above them.
    CellRange areaOf(int i) const;
    // What an edit of the cells does to a table: nothing, moves it whole (`dRow` and `dCol` say how far: a table beside or below the cells that move goes with them), or cuts through it, takes
    // part of it away, or would push it off the sheet (a table is not changed in pieces: such an edit is refused). A table that can't be read, or an .ods table that covers cells besides its own, can only be left where it is.
    enum class EditEffect : quint8 { None, Moves, Cuts };
    EditEffect effectOf(const StructEdit &edit, int table, qint64 *dRow = nullptr, qint64 *dCol = nullptr) const;
    // The tables that the edit moves are put at their new cells (one change of the table each, so that a table that stays is still the file's own to the byte); what each was, for putTablesBack.
    struct TablePlaceWas {
        int table;
        std::shared_ptr<const PivotTable> was;
        bool structureChanged;
    };
    std::vector<TablePlaceWas> moveTables(const StructEdit &edit);
    void putTablesBack(const std::vector<TablePlaceWas> &places);

    // The same parts, to be made later by the thread that writes the file: what is needed is taken now (the files' own small parts, the table and cache as they are), and the work, which for
    // a cache with many records is long, is done by the caller of each function.
    std::map<QString, std::function<QByteArray()>> changedPartProducers(const QStringList &sheetNames, const QString &fromFolder = QString(), const QString &toFolder = QString()) const;
    // ---- a table made by a person (Undo takes the last one away again, in the order they were made)
    // The cache for a new table, and the table; both in the book at the end. The parts they will be written as get names no part of the file has.
    int addCache(std::shared_ptr<const PivotCache> cache, const CellRange &source, int sourceSheet, const QString &sourceName, const QByteArray &created, const QString &sourceSheetName);
    int addTable(int sheet, std::shared_ptr<const PivotTable> table, int cache, const QByteArray &created);
    void removeLastTable();
    void removeLastCache();
    // What a save must add to the file for the tables that are new: for each, its sheet, the names of its parts (the cache's are the same for tables that share one), and whether the cache is new.
    struct AddedParts {
        int table = -1, cache = -1, sheet = -1;
        QString tablePart, definitionPart, recordsPart;
        bool newCache = false;
        QString externalTarget;   // (a new cache) the file its data is in, written as a relationship of the definition (rId2) the source's r:id names; empty for a range of this workbook
    };
    // (`sheetNames`: the sheets' names now, empty for one that is deleted: a table on a deleted sheet is not written)
    std::vector<AddedParts> addedParts(const QStringList &sheetNames, const QString &fromFolder = QString(), const QString &toFolder = QString()) const;
    // The bytes of the parts of a new table and its cache, made when called (the table's takes the id the file's list of caches gives its cache).
    std::function<QByteArray(int cacheId)> tableProducer(int table) const;
    std::function<QByteArray()> definitionProducer(int cache, const QStringList &sheetNames) const;
    std::function<QByteArray()> recordsProducer(int cache) const;

private:
    void load(int i) const;
    void loadTable(int i) const;
    const Package *m_package;
    QStringList m_names;
    jp::calc::DateSystem m_dates;
    mutable std::vector<PivotTableEntry> m_tables;
    mutable std::vector<PivotCacheEntry> m_caches;
    mutable std::recursive_mutex m_lock;
    struct GridMemo {
        std::shared_ptr<const PivotTable> table;
        std::shared_ptr<const PivotCache> cache;
        std::shared_ptr<const PivotGrid> grid;
        std::shared_ptr<const PivotLookup> lookup;   // null: the table can't be worked out
    };
    mutable std::vector<GridMemo> m_grids;
};

} // namespace jp::office::sheet
