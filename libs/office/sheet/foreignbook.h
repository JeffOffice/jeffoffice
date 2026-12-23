#pragma once
// A workbook read from a file that is neither a package of XML parts nor the older binary form: an OpenDocument spreadsheet (.ods, and the flat .fods) or a text file of
// delimited values (.csv, .tsv, .txt). Such a file is read into the same model the other readers fill, and is saved as an .xlsx written from that model, as a workbook of the
// older binary form is (see xlsxbase.h). A reader of one kind gives Workbook its sheets, strings, and styles when the file is opened, and the cells of a sheet when asked.

#include "office/packageprops.h"
#include "sheet/odspivot.h"
#include "sheet/sheetreader.h"

#include <QStringList>

#include <functional>

namespace jp::office::sheet {

class ForeignBook {
public:
    virtual ~ForeignBook() = default;
    // Reads sheet `index` into `out` (cleared first). True if all of it was read; else `out` has what came before the problem and out->error says what it was.
    // `stopAfterRow` and `screenRows` are as in Workbook::readSheet; a reader that cannot stop early reads the whole sheet.
    virtual bool readSheet(int index, const Limits &limits, const std::function<bool(qint64)> &progress, qint64 stopAfterRow, qint64 screenRows, Sheet *out) const = 0;
    // What the file holds that is not read, in words ("charts", "pictures and other drawing objects", ...), for the person to be told.
    virtual QStringList skipped() const = 0;
    // What was changed to fit the model, in words with counts ("3 sheet names", "12 formulas"): known in full once the sheets are read.
    virtual QStringList changed() const { return QStringList(); }
    // The history of tracked changes the file holds, kept as it is (trackedchanges.h), or null.
    virtual std::shared_ptr<const KeptHistory> keptHistory() const { return nullptr; }
    // The addresses of the other workbooks the formulas read, by their numbers (the first is number 1): the links of the workbook, as the .xlsx form lists them.
    virtual QStringList externalTargets() const { return QStringList(); }
    // Whether sheet `index` may have drawing objects (a quick look; they are in Sheet::importedDrawing once the sheet is read, and written to the .xlsx a save makes).
    virtual bool mayHaveDrawings(int index) const
    {
        Q_UNUSED(index);
        return false;
    }
    // Whether sheet `index` may have notes (a quick look; they are in Sheet::importedNotes once the sheet is read, and written to the .xlsx a save makes).
    virtual bool mayHaveNotes(int index) const
    {
        Q_UNUSED(index);
        return false;
    }
    // The pivot tables the file holds, as it has them (an .ods file's table:data-pilot-table), and how many it has (counted to a bound, `least` set when the count stopped there).
    virtual std::vector<OdsPivotDef> pivotDefinitions() const { return {}; }
    virtual qint64 pivotTotal(bool *least) const
    {
        if (least) *least = false;
        return 0;
    }
    // The document properties the file holds (title, author, dates, custom properties...), as an .xlsx file would have them; empty for a kind of file that has none.
    virtual office::PackageProps properties() const { return {}; }
    // The name of the kind of file, as the person is told it (".ods", ".csv").
    virtual QString kind() const = 0;
};

} // namespace jp::office::sheet
