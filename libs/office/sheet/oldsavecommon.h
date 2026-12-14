#pragma once
// What the two writers of copies (.xls and .ods) share: which sheets are written and under what names, a sheet's cells in the order they are written, a text cut to what a cell may
// hold, and the account of what the workbook has that the copy does not.

#include "sheet/oldsave.h"

#include <QMap>
#include <QSet>

#include <vector>

namespace jp::office::sheet::oldsave {

// A sheet that is written: its place in the workbook, the name it has in the copy (made valid and unique), and the name it has in formulas.
struct Written {
    int place = 0;
    QString name;
    QString formulaName;
    bool chart = false;   // a chart sheet (written only when the format has one: see sheetsToWrite)
};

// The sheets of the workbook that are written, in the order of the tabs: worksheets only (a dialog sheet and a macro sheet are not cells), and chart sheets when `chartSheets` (a format that has a
// sheet that is a chart keeps the tab and its name; its chart is not written), at most `limit`, with the
// names made valid (at most 31 characters, none of []:*?/\, none twice in capitals or small letters). What is left out or changed is told in `report`. A workbook with no sheet to
// write gets one empty sheet.
std::vector<Written> sheetsToWrite(const Workbook &book, int limit, int maxName, CopyReport *report, bool chartSheets = false);

// The cells of a sheet in the order of rows, then columns.
// The cells of the sheet in order of row, then column: at most `maxCells` of them are copied (the first in that order), and `notCopied` (if given) is how many were left out.
std::vector<PlacedCell> sortedCells(const Sheet &sheet, qint64 maxCells, qint64 *notCopied = nullptr);

// The text cut to `kMaxCopyTextChars` characters (not between the two halves of a pair); `cut` is set when it was.
QString cutText(const QString &text, bool *cut);

// The text of a cell as a string of the copy.
QString textOf(const Sheet &sheet, const SharedStrings &shared, const Cell &cell);

// What the sheets the copy is made of have that the copy has no place for. Each sheet is noted as it is read; `result` adds what the package holds.
class Features {
public:
    Features(const Workbook &book, CopyKind kind);
    // `sheetName`: the sheet's name in the copy. An .ods check gives it, so that what is found says on which sheets and how many; the .xls check names things only.
    void note(const Sheet &sheet, const QString &sheetName = QString());
    // Something the copy leaves out on a sheet, with how many (0: not counted).
    void foundOn(const QString &text, const QString &sheetName, qint64 count = 0);
    // The notes have dates (an .ods note has one) that an .xls copy has no place for.
    void noteDatesLost();
    QStringList result() const;

private:
    const Workbook &m_book;
    CopyKind m_kind;
    QSet<QString> m_found;
    struct Where {
        qint64 count = 0;
        QStringList sheets;      // the first few, in the order they were found
        qint64 moreSheets = 0;
    };
    QMap<QString, Where> m_where;   // by the text found: how many, and on which sheets
    void countOn(const QString &text, const QString &sheetName, qint64 count);
};

// A line of what a copy leaves out, with how many there are and the first sheets they are on ("tables; 2 in all, on Sales and Data"). With no count and no sheet it is the text.
QString withWhere(const QString &text, qint64 count, const QStringList &sheets, qint64 moreSheets);

// The commonest of the reasons (each with how many times it came up), as lines for a report.
QStringList topReasons(const QMap<QString, qint64> &reasons, int most = 6);

// The place in the copy's text of a message that names a sheet, in words: "Sheet1: 3 cells past row 65,536".
QString sheetNote(const QString &sheet, const QString &what);

} // namespace jp::office::sheet::oldsave
