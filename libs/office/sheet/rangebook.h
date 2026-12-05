#pragma once
// A small workbook made from a block of cells, as an object on a page holds one: the values as they show, each cell's format (font, fill, borders, number format, alignment), the widths of
// its columns, the heights of its rows, and its merged ranges. The package is a whole workbook (the blank one's styles, theme, and sheet, with the cells put in by the writer of sheet/xlsxsave.h), so
// a format typed or applied later has a place to go, and nothing is read from or written to a file. The block is no larger than a page's worksheet may be (kMostRangeCells).

#include "sheet/cellref.h"
#include "sheet/styles.h"

#include <QByteArray>
#include <QString>
#include <QVector>

#include <vector>

namespace jp::office::sheet {

// The most cells a block may have (what a worksheet on a page may come to, loader.h's kInThreadMaxCells, with room to spare for the cells a person types).
constexpr qint64 kMostRangeCells = 10000;

struct RangeCell {
    quint32 row = 0;                 // from 0, counted from the block's first row
    quint16 col = 0;
    enum class Kind : quint8 { Text, Number, Bool } kind = Kind::Text;
    QString text;
    double number = 0;               // a number; 1 or 0 for a bool
    // The format, with colors as the colors they show (RGB), so that a theme other than the blank workbook's changes none; none set: the default look.
    bool styled = false;
    FontSpec font;
    FillSpec fill;
    BorderSpec border;
    CellFormat format;               // alignment, wrap, indent (its places and number format id are not read)
    QString numberFormat;            // the code ("0.00%"), empty for General
};

struct RangeBook {
    std::vector<RangeCell> cells;    // none twice
    std::vector<double> columnWidths; // each column from the first, in characters; below 0 for the usual
    std::vector<double> rowHeights;   // each row from the first, in points; below 0 for the usual
    std::vector<CellRange> merges;   // from the block's first cell
};

// The workbook's package; empty, with `why` saying so, when the block is larger than kMostRangeCells or the package cannot be made.
QByteArray rangeBookBytes(const RangeBook &book, QString *why = nullptr);

} // namespace jp::office::sheet
