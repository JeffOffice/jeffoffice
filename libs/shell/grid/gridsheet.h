#pragma once
// The grid's model of one sheet: the geometry the file gives it (sizes of rows and columns, hidden ones, merged ranges, frozen panes, zoom), how each cell looks, the value each
// cell shows (from the calculation once there is one, else the result the file stored), and the text of each value in its format, kept in a cache so that a screen is drawn from
// text made once. It reads the sheet and the workbook's styles and shared strings where they are (nothing is copied), and changes nothing in them.

#include <vector>
#include "grid/condformat.h"
#include "grid/layout.h"
#include "grid/look.h"
#include "grid/text.h"
#include "grid/valuestore.h"
#include "sheet/calculation.h"
#include "sheet/refshift.h"
#include "sheet/sheetmodel.h"
#include "sheet/styles.h"
#include "sheet/tablestyle.h"

#include <memory>
#include <unordered_map>

namespace jp::grid {

using jp::office::sheet::Cell;
using jp::office::sheet::Sheet;
using jp::office::sheet::SharedStrings;
using jp::office::sheet::Styles;

// What a sheet's file says about its rows, columns, merged ranges, frozen panes, zoom, and scroll, as the grid has it, and the formats that rows and columns give the cells that are
// not there. It is made from the sheet and the styles alone, so a worker can make it ahead and the window take it in a moment (a sheet may name a million rows and a million merges).
struct GridGeometry {
    GridLayout layout;
    std::vector<jp::office::sheet::ColumnSpan> columnStyles;
    std::vector<jp::office::sheet::RowSpec> rowStyles;
};

// What the model reads. The sheet, styles, and strings must stay where they are while it does. With a calculation, a cell shows its value (a formula still to be worked out, the
// result the file stored); without, what the file stored.
struct GridData {
    const Styles *styles = nullptr;
    const SharedStrings *strings = nullptr;
    const Sheet *sheet = nullptr;
    const jp::office::sheet::Calculation *calc = nullptr;   // read directly (only where nothing else is changing it: a tool, a test)
    const ValueStore *values = nullptr;                      // what a calculation on another thread has worked out and told (the window's way): a formula not in it shows what the file stored
    int sheetIndex = 0;
    // The other sheets and the names of all, for the formulas of conditional formats that read cells of another sheet (none: they read only this one).
    std::vector<const Sheet *> sheets;
    QStringList sheetNames;
    jp::calc::DateSystem dateSystem = jp::calc::DateSystem::Date1900;
    std::shared_ptr<const GridGeometry> geometry;   // the sheet's geometry, made ahead by GridSheet::makeGeometry; none: setData makes it
};

class GridSheet {
public:
    // The most texts held at once; a screen shows a few thousand cells, and more asked for lets all the rest go.
    static constexpr size_t kMaxTexts = 30000;

    GridSheet();
    // Builds the geometry from the sheet and forgets the texts.
    void setData(const GridData &data);
    const GridData &data() const { return m_data; }
    // How text is measured (a fixed width of 7 for each character until one is given).
    void setMeter(const TextMeter *meter);
    // The columns a General number is fitted to when they are not the ones the cells are drawn in (a page: the screen's columns; none: the layout's own).
    void setFitColumns(const Axis *cols);

    GridLayout &layout() { return m_layout; }
    const GridLayout &layout() const { return m_layout; }
    const LookTable &looks() const { return m_looks; }
    // The styles changed where they stand (a font was renamed): the looks made from them are made again.
    void resetLooks() { m_looks.reset(); }

    // A copy of the cell, or none.
    std::optional<Cell> cellAt(quint32 row, quint32 col) const;
    // The value of a cell as it is shown.
    jp::calc::Value valueOf(quint32 row, quint32 col, const Cell &cell) const;
    // The value of a cell of this sheet or of another (as it is shown; empty for none), and a sheet by its place (null for none).
    jp::calc::Value valueIn(int sheet, quint32 row, quint32 col) const;
    const Sheet *sheetAt(int sheet) const;
    // ---- conditional formats (see condformat.h)
    bool hasConditionalFormats() const { return m_cond.any(); }
    const CondFormats &conditional() const { return m_cond; }
    CondFormats &conditional() { return m_cond; }
    // The sheet's rules are new or changed: what was worked out of them, and the looks made from it, are let go. (Use this, not conditional().reset().)
    void resetConditional() const;
    // The day the rules of dates and TODAY() read (a day number; the clock's by default).
    void setToday(double serial) const;
    // The look of a cell with the changes the rules of conditional formatting make to it (the cell's own, when there are none).
    const CellLook &lookOf(quint32 row, quint32 col, quint32 style) const;
    // ---- sparklines (sheet/sparkline.h): the one that is drawn in a cell, what it reads, and the lowest and highest values of its group
    bool hasSparklines() const { return m_data.sheet && !m_data.sheet->sparklineGroups.isEmpty(); }
    struct SparklineHit {
        const jp::office::sheet::SparklineGroup *group = nullptr;
        const jp::office::sheet::Sparkline *sparkline = nullptr;
        int groupIndex = -1;
    };
    static constexpr int kMaxSparklinePoints = 1000;
    static constexpr qint64 kMaxSparklineReadsPerPaint = 200000;   // cells read for sparklines in one paint; the rest are drawn from what was kept, or blank
    bool sparklineAt(quint32 row, quint32 col, SparklineHit *out) const;
    // A paint begins: the cells it may read for sparklines are counted from here.
    void beginSparklinePaint() const
    {
        m_sparkReadsLeft = kMaxSparklineReadsPerPaint;
        ++m_sparkPaint;
    }
    // The numbers a source ("Sheet1!$A$1:$E$1") reads, in order along its row or down its column; NaN for a cell with no number in it. At most kMaxSparklinePoints. A source is parsed once, and what
    // it reads is kept until a cell in the cells kept changes. Cells of hidden rows and columns of this sheet are left out unless `hidden`. Blank when the paint has read its share and none was kept.
    QVector<double> sparklineValues(const QString &source, bool hidden) const;
    // The lowest and highest of the numbers every sparkline of the group reads; false when there are none (or the paint had no room to read them all: the answer is then not kept).
    bool sparklineGroupRange(int groupIndex, double *lowest, double *highest) const;
    // The sheet's sparklines changed (or its values did): what was worked out of them is let go.
    void resetSparklines() const;
    // The cells read for sparklines since the program began (counted, for tests of cost).
    qint64 sparklineCellsRead() const { return m_sparkCellsRead; }
    // ---- table styles (sheet/tablestyle.h): the cells of a table are drawn as its style says, under what the cell formats itself (a fill, borders, a text color, or bold of the cell's own stay)
    struct TableSkin {
        jp::office::sheet::Table table;
        const jp::office::sheet::TableStyle *style = nullptr;   // held by whoever set it
    };
    static constexpr size_t kMaxTableSkins = 500;
    void setTableSkins(std::vector<TableSkin> skins);
    bool hasTableSkins() const { return !m_skins.empty(); }
    bool inTableSkin(quint32 row, quint32 col) const
    {
        for (const TableSkin &skin : m_skins)
            if (skin.style && row >= skin.table.row1 && row <= skin.table.row2 && col >= skin.table.col1 && col <= skin.table.col2) return true;
        return false;
    }
    // The format of a place: its cell's, else its row's when the row has one, else its column's; 0 for none.
    quint32 styleOf(quint32 row, quint32 col, const Cell *cell) const;
    quint32 styleOf(quint32 row, quint32 col, const std::optional<Cell> &cell) const { return styleOf(row, col, cell ? &*cell : nullptr); }
    // The width of a column in the grid's units at 100% (0 when hidden), and of a block of columns.
    double columnWidth(qint64 col) const;

    // What the cell shows. The width it is shown in is its column's, or its merged range's. Cached by the cell's place.
    Shown shown(quint32 row, quint32 col, const Cell &cell) const;
    // Where the grid asks for the formatting inside a cell's text (false for none): a text that has runs is shown in them. The runs are of the text the cell holds.
    using RichSource = std::function<bool(quint32 row, quint32 col, jp::office::sheet::RichText *out)>;
    void setRichSource(RichSource source)
    {
        m_rich = std::move(source);
        invalidateTexts();
    }
    // The text of a cell for a copy: what it holds as its format shows it, not cut to its cell (a number is never "#", a text keeps its line breaks and all its letters).
    QString textOf(quint32 row, quint32 col, const Cell &cell) const;
    // The text of a cell for a file of values, as it is stored: a number with all the digits it needs (the shortest that reads back the same), a date or time as ISO text (2026-03-04,
    // 14:05:00, or both with a T between), a truth as TRUE or FALSE, an error as its name, and a text as it is. A formula is its result.
    QString storedTextOf(quint32 row, quint32 col, const Cell &cell) const;
    // Forgets the texts (values or formats changed), or the text of one cell.
    void invalidateTexts() const;
    // How a cell that holds an error is shown (a printed page can show it as it is, blank, as "--", or as #N/A).
    enum class ErrorDisplay { Shown, Blank, Dash, NA };
    void setErrorDisplay(ErrorDisplay mode);
    // Forgets the texts and what the rules of conditional formatting made of the cells, but not the figures they keep of all their cells (those are let go by `invalidateText` of a cell
    // that is among theirs): for values that changed, one by one, that a rule's formula may read.
    void invalidateLooks() const;
    void invalidateText(quint32 row, quint32 col) const
    {
        m_texts.erase((quint64(row) << 16) | col);
        m_cond.valueChanged(row, col);
        if (m_sparkBox && m_sparkBoxRange.contains(row, col)) ++m_sparkRev;
    }
    // Shows the formula of a cell that has one in place of its value ("=SUM(A1:A3)", as text).
    // The sheet reads right to left: column A is at the right, and what a cell's alignment says of the left and right is the screen's. (The `align` a cell shows is in the grid's own places,
    // the way the layout puts the columns: a sheet that reads right to left has them mirrored for the screen, so a text aligned to its left has `align` right.)
    bool rightToLeft() const { return m_rtl; }
    // Whether a cell whose number is zero shows it (off: the cell shows nothing, whatever its format).
    bool showZeros() const { return m_showZeros; }
    void setShowZeros(bool on);
    // Turns the sheet's reading direction round (the sheet's cells are drawn again).
    void setRightToLeft(bool on);
    // The marks the person's language puts in numbers (the decimal mark, the grouping of digits): what a number cell shows and a copy gives. Plain ("." and ",") until set.
    void setNumberSymbols(const jp::calc::NumberSymbols &symbols);
    const jp::calc::NumberSymbols &numberSymbols() const { return m_symbols; }
    void setShowFormulas(bool on);
    bool showFormulas() const { return m_showFormulas; }
    // Texts made (not found in the cache) so far, and held now.
    qint64 textsMade() const { return m_textsMade; }
    // The fonts made to measure the runs of texts so far (counted, for tests).
    qint64 runFontsMade() const { return m_runFontsMade; }
    size_t textsHeld() const { return m_texts.size(); }

    // The rows and columns the cells reach (the most of a cell with a value, a formula, or a format of its own), for Ctrl+End.
    void usedExtent(quint32 *rows, quint32 *cols) const;

    // The sheet has rows or columns with a format of their own (which the cells that are not there have).
    bool hasImplicitStyles() const { return m_geometry && (!m_geometry->columnStyles.empty() || !m_geometry->rowStyles.empty()); }

    // The geometry a sheet's file gives (the sheet's own view: its zoom, frozen panes, and where it was scrolled to); the work setData does when it is not given one.
    static std::shared_ptr<GridGeometry> makeGeometry(const Sheet &sheet, const Styles &styles);
    // What showing a sheet again rebuilds, counted (for tests and tools): the sizes of rows and columns that makeGeometry has put in a layout, and the texts of cells that setData has let go of.
    static qint64 viewCellsRebuiltForTest();

    // Rows or columns were put in or taken out of the sheet (its cells, merges, and sizes already are): the layout follows in place, the sizes of the places moved and the sizes of the lines
    // that came back read from the sheet, the merges, the formats of rows and columns, and the texts held made again where they changed, and none of the sheet's sizes made again from the
    // first. False, with nothing changed, if the edit is not one of whole rows or columns of this sheet or the layout is not the usual one (a sheet that ends at its last listed row):
    // setData is then needed.
    bool followEdit(const jp::office::sheet::StructEdit &edit);

    // The column (row) a sheet's width (height) in characters (points) is, in the grid's units; the conversions the file's numbers go through.
    static int columnPixels(double chars, int maxDigitWidth);
    static int rowPixels(double points);
    // And the other way: the width a file gives a column of this many pixels (so that columnPixels gives them back), the height in points of a row, and the width a person is shown and
    // types (the number of digits that fit: the file's width less the padding).
    static double widthForPixels(int pixels, int maxDigitWidth);
    static double pointsForPixels(int pixels);
    static double shownWidth(double fileWidth, int maxDigitWidth);
    static double widthOfShown(double shown, int maxDigitWidth);

    // What a column needs to show what is in it (the width the file would give it, with its padding), and what a row needs (points): the widest text of the cells in the column that
    // are not merged, and the tallest line or lines of the cells in the row. Zero when the column (row) holds nothing, the column's (row's) own size then standing. Texts that wrap do
    // not widen a column. For a few thousand cells: the walk stops at `limit` cells.
    double fitWidth(quint32 col, qint64 limit = 200000) const;
    // The same in pixels at 100% (what the column needs to show its widest cell whole; 0 for none): what Show Formulas widens the columns to.
    double fitPixels(quint32 col, qint64 limit = 200000, bool formulasOnly = false) const;
    // The pixels the text of one formula needs while the formulas show (0 for a cell that has none).
    double formulaPixels(quint32 row, quint32 col) const;
    // The cells measured by fitWidth and fitPixels so far (counted, for tests).
    qint64 cellsMeasured() const { return m_measured; }
    double fitHeight(quint32 row, qint64 limit = 20000) const;
    // The columns (rows) first to last that hold something, each with the size fitWidth (fitHeight) gives it, in order: one walk over the cells in the range, so the work is the cells
    // of the used part and not a search of every column (row) of the sheet. Each column (row) looks at most `limit` of its cells.
    std::vector<std::pair<quint32, double>> fitWidths(quint32 first, quint32 last, qint64 limit = 200000) const;
    std::vector<std::pair<quint32, double>> fitHeights(quint32 first, quint32 last, qint64 limit = 20000) const;
    // The height (in points) that the text of the row needs when its height is the program's to choose: as many lines as each cell shows (a wrapped cell as many as its width needs, a
    // cell of several lines that wraps one for each), each as tall as a line of the cell's font, where a line of the sheet's standard font is the sheet's standard row height. 0 if the
    // row holds nothing. Looks at most `limit` cells.
    // `work`, if given, is added the work done: 20 for each cell shown (its value made into the text it shows) and a unit for each character measured to wrap it.
    double autoHeight(quint32 row, qint64 limit = 2000, qint64 *work = nullptr) const;
    double wrappedBlockHeight(const CellLook &look, int lines) const;
    int wrappedLines(const QString &text, const CellLook &look, double room) const;
    // The width that shows one cell's text whole (a number typed in it), 0 for a cell that holds nothing.
    double fitWidthOfCell(quint32 row, quint32 col) const;

private:
    double cellFitPixels(quint32 row, quint32 col, const Cell &cell, bool formulasOnly) const;
    void applyRuns(quint32 row, quint32 col, const Cell &cell, Shown &s) const;
    double cellFitHeight(quint32 row, quint32 col, const Cell &cell) const;
    GridData m_data;
    GridLayout m_layout;
    LookTable m_looks;
    const TextMeter *m_meter = nullptr;
    std::optional<Axis> m_fitCols;
    mutable std::unordered_map<quint64, Shown> m_texts;
    RichSource m_rich;
    mutable qint64 m_textsMade = 0;
    mutable qint64 m_runFontsMade = 0;
    bool m_showFormulas = false;
    mutable qint64 m_measured = 0;
    ErrorDisplay m_errors = ErrorDisplay::Shown;
    jp::calc::NumberSymbols m_symbols;
    bool m_rtl = false;
    bool m_showZeros = true;
    mutable CondFormats m_cond{this};
    std::vector<TableSkin> m_skins;
    mutable std::unordered_map<quint64, std::pair<int, int>> m_sparkIndex;   // by cell: the group and the place in it
    mutable bool m_sparkBuilt = false;
    struct SparkSource {
        bool parsed = false, ok = false, cached = false;
        int sheet = -1;
        jp::office::sheet::CellRange range;
        QVector<double> values;
        quint64 rev = 0;
    };
    struct SparkRange {
        quint64 rev = 0;
        double lowest = 0, highest = 0;
        bool any = false, complete = true;
        quint64 paint = 0;
    };
    mutable std::unordered_map<QString, SparkSource> m_sparkSources;
    mutable std::unordered_map<int, SparkRange> m_sparkRanges;
    mutable quint64 m_sparkPaint = 1;
    mutable quint64 m_sparkRev = 1;               // changes when a cell that a kept source reads (or any value) changes
    mutable bool m_sparkBox = false;              // the cells that kept sources of this sheet read lie inside this block
    mutable jp::office::sheet::CellRange m_sparkBoxRange;
    mutable qint64 m_sparkCellsRead = 0;
    mutable qint64 m_sparkReadsLeft = kMaxSparklineReadsPerPaint;
    mutable bool m_sparkRefused = false;          // a read was refused for want of room since the group's range began
    jp::calc::Value valueOfCell(int sheetIndex, quint32 row, quint32 col, const Sheet &sheet, const Cell &cell) const;
    std::shared_ptr<const GridGeometry> m_geometry;   // what the sheet's file gave (the layout above begins as a copy of its layout, which shares its places and merges), and the cell formats of the rows and columns, held where they were made
};

} // namespace jp::grid
