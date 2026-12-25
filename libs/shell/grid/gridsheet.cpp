#include "grid/gridsheet.h"

#include <QFont>
#include <QFontMetricsF>

#include "sheet/cellref.h"
#include "core/syslocale.h"

#include <QLocale>
#include <QTime>

#include <algorithm>
#include <atomic>
#include <cmath>

namespace jp::grid {

namespace {
std::atomic<qint64> g_viewCellsRebuilt{0};   // sizes put in layouts, and cached texts dropped
} // namespace

qint64 GridSheet::viewCellsRebuiltForTest() { return g_viewCellsRebuilt.load(std::memory_order_relaxed); }

namespace {
// The most characters of one cell's text that are measured for its height.
constexpr int kMaxMeasuredChars = 4000;
} // namespace

using jp::office::sheet::CellType;
using jp::office::sheet::ColumnSpan;
using jp::office::sheet::kMaxColumns;
using jp::office::sheet::RowSpec;
using jp::office::sheet::SheetView;

namespace {

// Seven for every character: what text is measured with until the view gives its fonts.
class PlainMeter : public TextMeter {
public:
    double width(const QString &text, const CellLook &) const override { return 7.0 * text.size(); }
};

const PlainMeter kPlainMeter;

} // namespace

GridSheet::GridSheet() : m_meter(&kPlainMeter) {}

void GridSheet::setMeter(const TextMeter *meter)
{
    m_meter = meter ? meter : &kPlainMeter;
    m_texts.clear();
}

void GridSheet::setFitColumns(const Axis *cols)
{
    if (cols) m_fitCols = *cols;
    else m_fitCols.reset();
    m_texts.clear();
}

int GridSheet::columnPixels(double chars, int maxDigitWidth)
{
    if (!(chars > 0) || maxDigitWidth <= 0) return 0;
    // as the format says: the width in characters includes the padding, and the pixels are what that comes to in the widest digit, cut
    return int(((256.0 * chars + int(128 / maxDigitWidth)) / 256.0) * maxDigitWidth);
}

int GridSheet::rowPixels(double points) { return points > 0 ? int(std::lround(points * 96.0 / 72.0)) : 0; }

double GridSheet::widthForPixels(int pixels, int maxDigitWidth)
{
    if (pixels <= 0 || maxDigitWidth <= 0) return 0;
    return std::floor(double(pixels) / maxDigitWidth * 256.0) / 256.0;
}

double GridSheet::pointsForPixels(int pixels) { return pixels > 0 ? std::round(pixels * 72.0 / 96.0 * 100.0) / 100.0 : 0; }

double GridSheet::shownWidth(double fileWidth, int maxDigitWidth)
{
    if (maxDigitWidth <= 0) return fileWidth;
    return std::max(0.0, std::round((fileWidth - 5.0 / maxDigitWidth) * 100.0) / 100.0);
}

double GridSheet::widthOfShown(double shown, int maxDigitWidth)
{
    if (maxDigitWidth <= 0) return shown;
    return std::floor((shown * maxDigitWidth + 5.0) / maxDigitWidth * 256.0) / 256.0;
}

namespace {

// How many digits wide (in the cell's font) a column is fitted for a wrapped text of one long line.
constexpr int kFitWrappedDigits = 50;

// The width in pixels a cell's text needs, in a column wide enough for any text.
// (A General number needs the width its text measures in the cell's font, as the font the machine does not choose, and the padding the column keeps free of it: the rule that fits it to a
// column, so the number shows whole in the width that is made, and the width is the same on every machine. Another format's number is counted in the digits of the cell's font.)
double neededPixels(const Shown &s, const CellLook &look, int maxDigitWidth, const TextMeter &meter)
{
    double need = s.width + 2 * kCellPadding + indentPixels(look);
    if (s.kind != Kind::Number) return need;
    if (!look.hasFormat) return meter.fitWidth(s.text, look) + generalFitPadding(s.text) + indentPixels(look);
    int digit = int(std::lround(meter.width(QStringLiteral("0"), look)));
    if (digit <= 0) digit = maxDigitWidth;
    if (digit > 0) need = std::max(need, 5.0 + double(s.text.size()) * digit);
    return need;
}

} // namespace

double GridSheet::fitWidthOfCell(quint32 row, quint32 col) const
{
    const std::optional<Cell> cell = cellAt(row, col);
    if (!cell) return 0;
    const CellLook &look = lookOf(row, col, cell->style);
    const Shown s = showValue(valueOf(row, col, *cell), look, m_data.dateSystem, 1e9, m_looks.maxDigitWidth(), *m_meter, &m_symbols);
    if (s.kind == Kind::Empty || s.width <= 0) return 0;
    return widthForPixels(int(std::ceil(neededPixels(s, look, m_looks.maxDigitWidth(), *m_meter))), m_looks.maxDigitWidth());
}

double GridSheet::fitWidth(quint32 col, qint64 limit) const
{
    const double widest = fitPixels(col, limit);
    return widest > 0 ? widthForPixels(int(std::ceil(widest)), m_looks.maxDigitWidth()) : 0;
}

double GridSheet::formulaPixels(quint32 row, quint32 col) const
{
    const std::optional<Cell> cell = cellAt(row, col);
    if (!cell || !cell->hasFormula() || !m_data.sheet || m_data.sheet->formulaText(*cell).isEmpty()) return 0;
    const CellLook &look = lookOf(row, col, cell->style);
    if (look.wrap) return 0;
    ++m_measured;
    const Shown s = showValue(jp::calc::Value::text(QLatin1Char('=') + displayFormula(m_data.sheet->formulaText(*cell))), look, m_data.dateSystem, 1e9, m_looks.maxDigitWidth(), *m_meter, &m_symbols);
    return s.kind != Kind::Empty && s.width > 0 ? neededPixels(s, look, m_looks.maxDigitWidth(), *m_meter) : 0;
}

// What one cell needs in pixels to show whole (0 for an empty, merged, or wrapped cell, which does not decide).
double GridSheet::cellFitPixels(quint32 cellRow, quint32 cellCol, const Cell &cell, bool formulasOnly) const
{
    if (cell.type == jp::office::sheet::CellType::Empty && !cell.hasFormula()) return 0;
    if (m_layout.merges.at(cellRow, cellCol) >= 0) return 0;   // (a merged cell does not decide)
    if (formulasOnly && !cell.hasFormula()) return 0;
    const CellLook &look = lookOf(cellRow, cellCol, cell.style);
    if (look.wrap && formulasOnly) return 0;
    ++m_measured;
    // (with the formulas shown, a formula is the text of it)
    const bool formula = m_showFormulas && cell.hasFormula() && !m_data.sheet->formulaText(cell).isEmpty();
    Shown s = showValue(formula ? jp::calc::Value::text(QLatin1Char('=') + displayFormula(m_data.sheet->formulaText(cell))) : valueOf(cellRow, cellCol, cell), look, m_data.dateSystem, 1e9,
                              m_looks.maxDigitWidth(), *m_meter, &m_symbols);
    if (!formula && !look.wrap && s.kind == Kind::Text) {
        // (a text with formatting inside it is as wide as its runs are: as the paint of it found, when it has, else worked out; a wrapped text is fitted by the cell's font)
        const auto seen = m_texts.find((quint64(cellRow) << 16) | cellCol);
        if (seen != m_texts.end() && seen->second.text == s.text) {
            s.runs = seen->second.runs;
            s.width = seen->second.width;
        } else {
            applyRuns(cellRow, cellCol, cell, s);
        }
    }
    if (look.wrap && s.kind == Kind::Text) {
        // A wrapped text breaks at its spaces, so no width shows it on one line without limit: it asks for its longest line (a line break starts another) up to kFitWrappedDigits
        // digits wide, and never less than its longest word, so that a word is not cut.
        double line = 0, word = 0;
        for (const QStringView part : QStringView(s.text).split(QLatin1Char('\n'))) {
            line = std::max(line, m_meter->width(part.toString(), look));
            for (const QStringView w : part.split(QLatin1Char(' '), Qt::SkipEmptyParts)) word = std::max(word, m_meter->width(w.toString(), look));
        }
        int digit = int(std::lround(m_meter->width(QStringLiteral("0"), look)));
        if (digit <= 0) digit = m_looks.maxDigitWidth();
        const double asked = std::max(std::min(line, double(kFitWrappedDigits) * digit), word);
        return asked > 0 ? asked + 2 * kCellPadding + indentPixels(look) : 0;
    }
    return s.kind != Kind::Empty && s.width > 0 ? neededPixels(s, look, m_looks.maxDigitWidth(), *m_meter) : 0;
}

double GridSheet::fitPixels(quint32 col, qint64 limit, bool formulasOnly) const
{
    if (!m_data.sheet) return 0;
    double widest = 0;
    qint64 seen = 0;
    m_data.sheet->cells.forEachInRange(0, col, jp::office::sheet::kMaxRows - 1, col, [&](quint32 cellRow, quint32 cellCol, const Cell &cell) {
        if (++seen > limit) return false;
        widest = std::max(widest, cellFitPixels(cellRow, cellCol, cell, formulasOnly));
        return true;
    });
    return widest;
}

// The columns first to last that hold something, each with what fitWidth would give it: one walk over the cells of the range, so the work is what the range holds (a whole sheet's
// columns cost the cells of the used part, not a search of each of the 16,384 columns).
std::vector<std::pair<quint32, double>> GridSheet::fitWidths(quint32 first, quint32 last, qint64 limit) const
{
    std::vector<std::pair<quint32, double>> out;
    if (!m_data.sheet || last < first) return out;
    last = std::min<quint32>(last, jp::office::sheet::kMaxColumns - 1);
    if (first > last) return out;
    std::vector<double> widest(last - first + 1, 0);
    std::vector<qint64> seen(widest.size(), 0);
    m_data.sheet->cells.forEachInRange(0, first, jp::office::sheet::kMaxRows - 1, last, [&](quint32 cellRow, quint32 cellCol, const Cell &cell) {
        const size_t at = cellCol - first;
        if (++seen[at] > limit) return true;
        widest[at] = std::max(widest[at], cellFitPixels(cellRow, cellCol, cell, false));
        return true;
    });
    for (size_t i = 0; i < widest.size(); ++i)
        if (widest[i] > 0) out.push_back({first + quint32(i), widthForPixels(int(std::ceil(widest[i])), m_looks.maxDigitWidth())});
    return out;
}

// The height a row needs for a wrapped text of two or more lines in the cell's font (one line keeps the font's own row height): the height the painter gives the lines (wrappedHeight), the cell's padding above and below them, and its gridline.
// One function for the fit (cellFitHeight) and for the height a row has of its own (autoHeight), so that the last line is not cut.
double GridSheet::wrappedBlockHeight(const CellLook &look, int lines) const { return m_meter->wrappedHeight(look, lines) + 3; }

// What one cell needs in pixels of height (0 for an empty or merged cell).
double GridSheet::cellFitHeight(quint32 cellRow, quint32 cellCol, const Cell &cell) const
{
    if (cell.type == jp::office::sheet::CellType::Empty && !cell.hasFormula()) return 0;
    if (m_layout.merges.at(cellRow, cellCol) >= 0) return 0;
    const CellLook &look = lookOf(cellRow, cellCol, cell.style);
    const jp::calc::Value v = valueOf(cellRow, cellCol, cell);
    // (a cell that does not wrap shows one line, whatever the value, unless it has none: no need to make the text of it)
    if (!look.wrap && !v.isArray()) return v.isEmpty() ? 0 : m_meter->lineHeight(look) + 3;
    const Shown s = showValue(v, look, m_data.dateSystem, columnWidth(cellCol), m_looks.maxDigitWidth(), *m_meter, &m_symbols);
    if (s.kind == Kind::Empty) return 0;
    int lines = 1;
    if (look.wrap) {
        // (the lines the painter breaks the text into, a word at a time: not the text's width over the room, which counts too few when a word does not fill the end of a line)
        const QString text = textOf(cellRow, cellCol, cell);
        const double room = std::max(1.0, textRoom(columnWidth(cellCol), look));
        lines = wrappedLines(text.left(kMaxMeasuredChars), look, room);
        if (text.size() > kMaxMeasuredChars) lines = int(std::ceil(double(lines) * text.size() / kMaxMeasuredChars));
        lines = std::min(lines, 409);   // (a row is at most 409 points high)
    }
    return lines == 1 ? m_meter->lineHeight(look) + 3 : wrappedBlockHeight(look, lines);
}

double GridSheet::fitHeight(quint32 row, qint64 limit) const
{
    if (!m_data.sheet) return 0;
    double tallest = 0;
    qint64 seen = 0;
    m_data.sheet->cells.forEachInRange(row, 0, row, jp::office::sheet::kMaxColumns - 1, [&](quint32 cellRow, quint32 cellCol, const Cell &cell) {
        if (++seen > limit) return false;
        tallest = std::max(tallest, cellFitHeight(cellRow, cellCol, cell));
        return true;
    });
    return tallest > 0 ? pointsForPixels(int(std::ceil(tallest))) : 0;
}

// The rows first to last that hold something, each with what fitHeight would give it, from one walk over the cells of the range (see fitWidths).
std::vector<std::pair<quint32, double>> GridSheet::fitHeights(quint32 first, quint32 last, qint64 limit) const
{
    std::vector<std::pair<quint32, double>> out;
    if (!m_data.sheet || last < first) return out;
    last = std::min<quint32>(last, jp::office::sheet::kMaxRows - 1);
    if (first > last) return out;
    double tallest = 0;
    qint64 seen = 0;
    qint64 current = -1;
    auto close = [&] {
        if (current >= 0 && tallest > 0) out.push_back({quint32(current), pointsForPixels(int(std::ceil(tallest)))});
    };
    m_data.sheet->cells.forEachInRange(first, 0, last, jp::office::sheet::kMaxColumns - 1, [&](quint32 cellRow, quint32 cellCol, const Cell &cell) {
        if (qint64(cellRow) != current) {
            close();
            current = cellRow;
            tallest = 0;
            seen = 0;
        }
        if (++seen > limit) return true;
        tallest = std::max(tallest, cellFitHeight(cellRow, cellCol, cell));
        return true;
    });
    close();
    return out;
}

// The lines a text takes in a room of that width when it wraps at the spaces (a word wider than the room breaks across lines), each paragraph (a line break in the text) on lines of its own.
int GridSheet::wrappedLines(const QString &text, const CellLook &look, double room) const
{
    const double space = std::max(0.0, m_meter->width(QStringLiteral(" "), look));
    int lines = 0;
    for (const QString &paragraph : text.split(QLatin1Char('\n'))) {
        int n = 1;
        double used = 0;
        for (const QStringView word : QStringView(paragraph).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            const double w = m_meter->width(word.toString(), look);
            if (used > 0 && used + space + w <= room) {
                used += space + w;
            } else {
                if (used > 0) ++n;
                // a word wider than the room takes more than one line
                const int across = std::max(1, int(std::ceil(w / room)));
                n += across - 1;
                used = across > 1 ? std::fmod(w, room) : w;
                if (across > 1 && used <= 0) used = room;
            }
        }
        lines += n;
    }
    return std::max(1, lines);
}

double GridSheet::autoHeight(quint32 row, qint64 limit, qint64 *work) const
{
    if (!m_data.sheet) return 0;
    const double standard = std::max(1.0, m_meter->lineHeight(m_looks.look(0)));
    const double scale = std::max(1, m_layout.rows.defaultSize()) / standard;
    double tallest = 0;
    qint64 seen = 0;
    m_data.sheet->cells.forEachInRange(row, 0, row, jp::office::sheet::kMaxColumns - 1, [&](quint32 cellRow, quint32 cellCol, const Cell &cell) {
        if (++seen > limit) return false;
        if (cell.type == jp::office::sheet::CellType::Empty && !cell.hasFormula()) return true;
        if (m_layout.merges.at(cellRow, cellCol) >= 0) return true;
        const CellLook &look = lookOf(cellRow, cellCol, cell.style);
        const Shown s = showValue(valueOf(cellRow, cellCol, cell), look, m_data.dateSystem, columnWidth(cellCol), m_looks.maxDigitWidth(), *m_meter, &m_symbols);
        if (work) *work += 20;
        if (s.kind == Kind::Empty) return true;
        int lines = 1;
        if (look.wrap) {
            const QString text = textOf(cellRow, cellCol, cell);
            if (work) *work += std::min<qsizetype>(text.size(), kMaxMeasuredChars) + 20;
            const double room = std::max(1.0, textRoom(columnWidth(cellCol), look));
            lines = wrappedLines(text.left(kMaxMeasuredChars), look, room);
            // (what is past the characters that are measured is counted by the share of the text it is)
            if (text.size() > kMaxMeasuredChars) lines = int(std::ceil(double(lines) * text.size() / kMaxMeasuredChars));
            lines = std::min(lines, 409);   // (a row is at most 409 points high)
        }
        // (one line is the font's own row height, the one that a row of that font has; lines past the first are what the painter spaces them by, so that none is cut)
        tallest = std::max(tallest, lines == 1 ? m_meter->lineHeight(look) * scale : wrappedBlockHeight(look, lines));
        return true;
    });
    return tallest > 0 ? std::min(409.5, pointsForPixels(int(std::ceil(tallest - 0.01)))) : 0;
}

void GridSheet::setData(const GridData &data)
{
    resetSparklines();
    m_data = data;
    m_rtl = data.sheet && data.sheet->view.rightToLeft;
    m_looks.setStyles(data.styles);
    g_viewCellsRebuilt.fetch_add(qint64(m_texts.size()), std::memory_order_relaxed);
    m_texts.clear();
    resetConditional();
    std::shared_ptr<const GridGeometry> g = data.geometry;
    if (!g) g = (data.sheet && data.styles) ? makeGeometry(*data.sheet, *data.styles) : std::make_shared<GridGeometry>();
    m_layout = g->layout;   // (a copy that shares the sizes and merges with the geometry's until one is changed)
    m_geometry = g;
}

namespace {

// The sizes and formats of the columns as the sheet's runs give them, for the columns of the layout and for the cell formats that columns give.
struct ColumnsOf {
    int defaultSize = 1;
    std::vector<Axis::Place> places;
    std::vector<ColumnSpan> styles;
};

ColumnsOf columnsOf(const Sheet &sheet, int mdw)
{
    ColumnsOf out;
    int defaultCol = 0;
    if (sheet.format.defaultColWidth > 0) defaultCol = GridSheet::columnPixels(sheet.format.defaultColWidth, mdw);
    if (defaultCol <= 0) defaultCol = (sheet.format.baseColWidth * mdw + 5 + 7) / 8 * 8;
    out.defaultSize = std::max(1, defaultCol);
    std::vector<ColumnSpan> runs(sheet.columns.begin(), sheet.columns.end());
    std::stable_sort(runs.begin(), runs.end(), [](const ColumnSpan &a, const ColumnSpan &b) { return a.first < b.first; });
    quint32 next = 0;
    for (const ColumnSpan &run : runs) {
        const quint32 first = std::max(run.first, next);
        if (first > run.last || first >= kMaxColumns) continue;
        const quint32 last = std::min(run.last, kMaxColumns - 1);
        next = last + 1;
        const int size = run.hidden ? 0 : run.width >= 0 ? GridSheet::columnPixels(run.width, mdw) : 0;
        if (run.hidden || run.width >= 0)
            for (quint32 c = first; c <= last; ++c) out.places.push_back({qint64(c), size});
        if (run.style != 0) {
            ColumnSpan kept = run;
            kept.first = first;
            kept.last = last;
            out.styles.push_back(kept);
        }
    }
    return out;
}

} // namespace

bool GridSheet::followEdit(const jp::office::sheet::StructEdit &edit)
{
    resetSparklines();
    using Kind = jp::office::sheet::StructEdit::Kind;
    const bool rows = edit.changesRows(), cols = edit.changesColumns();
    if ((!rows && !cols) || !m_data.sheet || !m_data.styles || !m_geometry || edit.sheet != m_data.sheetIndex || edit.count == 0) return false;
    Axis &axis = rows ? m_layout.rows : m_layout.cols;
    // (a sheet that ends at its last listed row has fewer rows than a sheet has: it is made again)
    if (axis.count() != qint64(rows ? jp::office::sheet::kMaxRows : kMaxColumns) || edit.first >= quint32(axis.count())) return false;
    const bool insert = edit.kind == Kind::InsertRows || edit.kind == Kind::InsertColumns;
    const Sheet &sheet = *m_data.sheet;
    const qint64 first = qint64(edit.first), count = qint64(edit.count);
    std::vector<Axis::Place> own;   // the sizes of the lines put in that are not the default (lines that come back with their sizes; columns put in inside a run of them)
    // (the formats of rows and columns are copied; the sizes of the first showing are not held beside the layout)
    auto geometry = std::make_shared<GridGeometry>();
    geometry->columnStyles = m_geometry->columnStyles;
    geometry->rowStyles = m_geometry->rowStyles;
    if (rows) {
        const int defaultRow = axis.defaultSize();
        const bool specs = !sheet.rowSpecs.isEmpty();
        if (insert && specs) {
            // (only the rows the specs name: one that was put in has none; one that comes back has its own)
            const bool ids = sheet.rowSpecsAreIds && !sheet.cells.rows().isIdentity();
            for (const RowSpec &spec : sheet.rowSpecs) {
                quint32 place = spec.row;
                if (ids) {
                    place = sheet.cells.rowPlaceOf(spec.row);
                    if (place == jp::office::sheet::CellStore::kNoLine) continue;
                }
                if (qint64(place) < first || qint64(place) >= first + count) continue;
                own.push_back({qint64(place), spec.hidden ? 0 : spec.height >= 0 ? rowPixels(spec.height) : defaultRow});
            }
            // (a row the file gives twice has its last)
            std::stable_sort(own.begin(), own.end(), [](const Axis::Place &a, const Axis::Place &b) { return a.index < b.index; });
            std::vector<Axis::Place> unique;
            for (const Axis::Place &p : own) {
                if (!unique.empty() && unique.back().index == p.index) unique.back() = p;
                else unique.push_back(p);
            }
            own = std::move(unique);
        }
        // (the formats rows give the cells that are not there: a list by place, made again from the specs when the sheet has any)
        geometry->rowStyles.clear();
        if (specs) {
            const QVector<RowSpec> placed = sheet.placedRowSpecs();
            std::vector<RowSpec> unique;
            for (const RowSpec &spec : placed) {
                if (!unique.empty() && unique.back().row == spec.row) unique.back() = spec;
                else unique.push_back(spec);
            }
            for (const RowSpec &spec : unique)
                if (spec.customFormat && spec.style != 0) geometry->rowStyles.push_back(spec);
        }
    } else {
        // (the runs of columns are by place and fewer than the columns of a sheet: the sizes of the columns put in, and the formats, are read from them)
        ColumnsOf columns = columnsOf(sheet, m_looks.maxDigitWidth());
        for (const Axis::Place &p : columns.places)
            if (p.index >= first && p.index < first + count) own.push_back(p);
        geometry->columnStyles = std::move(columns.styles);
    }
    if (insert) axis.insertPlaces(first, count, own);
    else axis.erasePlaces(first, count);
    m_geometry = std::move(geometry);
    // the merged ranges follow the cells (the sheet's list is the edit's; the index is made again from it)
    const MergeIndex oldMerges = m_layout.merges;
    if (m_layout.merges.count() > 0 || !sheet.merges.isEmpty()) m_layout.merges.assign(sheet.merges);
    // the texts held for the cells at and after the first line changed are of cells that are elsewhere now
    qint64 dropped = 0;
    for (auto it = m_texts.begin(); it != m_texts.end();) {
        const qint64 line = rows ? qint64(it->first >> 16) : qint64(it->first & 0xFFFF);
        // (a cell in a merged range, as it was or as it is, is shown in the range's width, which the edit may have changed)
        const quint32 r = quint32(it->first >> 16), c = quint32(it->first & 0xFFFF);
        if (line >= first || oldMerges.at(r, c) >= 0 || m_layout.merges.at(r, c) >= 0) {
            it = m_texts.erase(it);
            ++dropped;
        } else {
            ++it;
        }
    }
    g_viewCellsRebuilt.fetch_add(dropped, std::memory_order_relaxed);
    resetConditional();
    return true;
}
std::shared_ptr<GridGeometry> GridSheet::makeGeometry(const Sheet &sheet, const Styles &styles)
{
    auto geometry = std::make_shared<GridGeometry>();
    GridLayout &layout = geometry->layout;
    const int mdw = LookTable(&styles).maxDigitWidth();
    std::vector<Axis::Place> places;
    // ---- columns: the sheet's default, then each run (sorted; a run that overlaps one before it keeps what that one left)
    ColumnsOf columns = columnsOf(sheet, mdw);
    layout.cols.setCount(qint64(kMaxColumns));
    layout.cols.setDefaultSize(columns.defaultSize);
    geometry->columnStyles = std::move(columns.styles);
    g_viewCellsRebuilt.fetch_add(qint64(columns.places.size()), std::memory_order_relaxed);
    layout.cols.assign(std::move(columns.places));
    // ---- rows
    const int defaultRow = std::max(1, rowPixels(sheet.format.defaultRowHeight > 0 ? sheet.format.defaultRowHeight : 15));
    layout.rows.setCount(qint64(jp::office::sheet::kMaxRows));
    layout.rows.setDefaultSize(defaultRow);
    const QVector<RowSpec> placedSpecs = sheet.placedRowSpecs();   // (a sheet that holds the specs of its rows by id gives them by the places the rows are at)
    std::vector<RowSpec> specs(placedSpecs.begin(), placedSpecs.end());
    std::stable_sort(specs.begin(), specs.end(), [](const RowSpec &a, const RowSpec &b) { return a.row < b.row; });
    // (a row the file gives twice has its last)
    std::vector<RowSpec> unique;
    for (const RowSpec &s : specs) {
        if (!unique.empty() && unique.back().row == s.row) unique.back() = s;
        else unique.push_back(s);
    }
    auto sizeOf = [&](const RowSpec &s) { return s.hidden ? 0 : s.height >= 0 ? rowPixels(s.height) : defaultRow; };
    places.clear();
    if (sheet.format.zeroHeight && !unique.empty()) {
        // the rows the file does not list are hidden, and the sheet ends at its last listed row
        const qint64 last = qint64(unique.back().row);
        layout.rows.setCount(last + 1);
        size_t at = 0;
        for (qint64 r = 0; r <= last; ++r) {
            if (at < unique.size() && qint64(unique[at].row) == r) places.push_back({r, sizeOf(unique[at++])});
            else places.push_back({r, 0});
        }
    } else {
        for (const RowSpec &s : unique) places.push_back({qint64(s.row), sizeOf(s)});
    }
    g_viewCellsRebuilt.fetch_add(qint64(places.size()), std::memory_order_relaxed);
    layout.rows.assign(std::move(places));
    for (const RowSpec &s : unique)
        if (s.customFormat && s.style != 0) geometry->rowStyles.push_back(s);
    // ---- merged ranges, frozen panes, zoom, and where it was scrolled to
    layout.merges.assign(sheet.merges);
    const SheetView &v = sheet.view;
    layout.setZoom(v.zoom / 100.0);
    layout.setHeaders(v.showHeadings, 40, 20);
    if (v.frozen) {
        // (a frozen part may begin below the first row, or right of the first column: the view's top left is where it begins, and what is before it is out of sight)
        const qint64 skipRows = v.frozenRows > 0 ? qint64(v.topRow) : 0, skipCols = v.frozenCols > 0 ? qint64(v.leftCol) : 0;
        layout.setSkipped(skipRows, skipCols);
        layout.setFrozen(skipRows + qint64(v.frozenRows), skipCols + qint64(v.frozenCols));
        layout.setScroll(layout.cols.position(qint64(v.paneCol)) - layout.cols.position(layout.frozenCols()), layout.rows.position(qint64(v.paneRow)) - layout.rows.position(layout.frozenRows()));
    } else if (v.split && (v.splitX > 0 || v.splitY > 0)) {
        // (a split: the top and left parts begin at the view's top left, the others at the cells the pane names; the bars are in twentieths of a point, the grid's units are pixels)
        const bool byRow = v.splitY > 0, byCol = v.splitX > 0;
        const qint64 skipRows = byRow ? qint64(v.topRow) : 0, skipCols = byCol ? qint64(v.leftCol) : 0;
        layout.setSkipped(skipRows, skipCols);
        layout.setFrozen(byRow ? std::max(qint64(v.paneRow), skipRows) : 0, byCol ? std::max(qint64(v.paneCol), skipCols) : 0);
        layout.setSplit(byCol ? std::max<qint64>(1, qint64(std::lround(v.splitX / 15.0))) : 0, byRow ? std::max<qint64>(1, qint64(std::lround(v.splitY / 15.0))) : 0);
        layout.setScroll(byCol ? 0 : layout.cols.position(qint64(v.leftCol)), byRow ? 0 : layout.rows.position(qint64(v.topRow)));
    } else {
        layout.setScroll(layout.cols.position(qint64(v.leftCol)), layout.rows.position(qint64(v.topRow)));
    }
    // (what a search would build on the first look is built now, by whoever makes it, and goes with the copy)
    layout.rows.total();
    layout.cols.total();
    return geometry;
}

std::optional<Cell> GridSheet::cellAt(quint32 row, quint32 col) const { return m_data.sheet && col < kMaxColumns ? m_data.sheet->cells.find(row, col) : std::nullopt; }

jp::calc::Value GridSheet::valueOf(quint32 row, quint32 col, const Cell &cell) const
{
    if (!m_data.sheet) return jp::calc::Value();
    return valueOfCell(m_data.sheetIndex, row, col, *m_data.sheet, cell);
}

const Sheet *GridSheet::sheetAt(int sheet) const
{
    if (sheet == m_data.sheetIndex) return m_data.sheet;
    return sheet >= 0 && size_t(sheet) < m_data.sheets.size() ? m_data.sheets[size_t(sheet)] : nullptr;
}

jp::calc::Value GridSheet::valueIn(int sheet, quint32 row, quint32 col) const
{
    const Sheet *s = sheetAt(sheet);
    if (!s || col >= jp::office::sheet::kMaxColumns) return jp::calc::Value();
    const std::optional<Cell> cell = s->cells.find(row, col);
    return cell ? valueOfCell(sheet, row, col, *s, *cell) : jp::calc::Value();
}

void GridSheet::resetSparklines() const
{
    m_sparkIndex.clear();
    m_sparkBuilt = false;
    m_sparkSources.clear();
    m_sparkRanges.clear();
    m_sparkBox = false;
    ++m_sparkRev;
}

bool GridSheet::sparklineAt(quint32 row, quint32 col, SparklineHit *out) const
{
    if (!hasSparklines()) return false;
    if (!m_sparkBuilt) {
        m_sparkBuilt = true;
        const auto &groups = m_data.sheet->sparklineGroups;
        for (int g = 0; g < groups.size(); ++g)
            for (int i = 0; i < groups[g].sparklines.size(); ++i) m_sparkIndex[(quint64(groups[g].sparklines[i].row) << 20) | groups[g].sparklines[i].col] = {g, i};
    }
    const auto it = m_sparkIndex.find((quint64(row) << 20) | col);
    if (it == m_sparkIndex.end()) return false;
    const auto &groups = m_data.sheet->sparklineGroups;
    if (it->second.first >= groups.size() || it->second.second >= groups[it->second.first].sparklines.size()) return false;
    if (out) {
        out->groupIndex = it->second.first;
        out->group = &groups[it->second.first];
        out->sparkline = &out->group->sparklines[it->second.second];
    }
    return true;
}

QVector<double> GridSheet::sparklineValues(const QString &source, bool hidden) const
{
    if (m_sparkSources.size() > 20000) m_sparkSources.clear();
    SparkSource &e = m_sparkSources[hidden ? source + QChar(1) : source];
    if (!e.parsed) {
        e.parsed = true;
        // "Sheet1!$A$1:$E$1", "'My sheet'!A1:A9", or a range of this sheet
        QString ref = source.trimmed(), name;
        const qsizetype bang = ref.lastIndexOf(QLatin1Char('!'));
        e.sheet = m_data.sheetIndex;
        if (bang >= 0) {
            name = ref.left(bang);
            ref = ref.mid(bang + 1);
            if (name.size() >= 2 && name.startsWith(QLatin1Char('\'')) && name.endsWith(QLatin1Char('\''))) name = name.mid(1, name.size() - 2).replace(QLatin1String("''"), QLatin1String("'"));
            e.sheet = -1;
            for (int i = 0; i < m_data.sheetNames.size(); ++i)
                if (m_data.sheetNames[i].compare(name, Qt::CaseInsensitive) == 0) {
                    e.sheet = i;
                    break;
                }
        }
        ref.remove(QLatin1Char('$'));
        e.ok = e.sheet >= 0 && jp::office::sheet::parseRangeRef(ref, &e.range);
    }
    if (!e.ok) return {};
    const bool own = e.sheet == m_data.sheetIndex;
    if (e.cached && own && e.rev == m_sparkRev) return e.values;
    const qint64 cells = std::min<qint64>(e.range.cellCount(), kMaxSparklinePoints);
    if (m_sparkReadsLeft < cells) {
        m_sparkRefused = true;
        return e.cached ? e.values : QVector<double>();   // (what was kept, or nothing: the paint has read its share)
    }
    m_sparkReadsLeft -= cells;
    m_sparkCellsRead += cells;
    QVector<double> out;
    out.reserve(int(cells));
    // a row of cells, or a column of them; a block is read along its rows
    for (quint32 r = e.range.row1; r <= e.range.row2 && out.size() < kMaxSparklinePoints; ++r) {
        if (own && !hidden && m_layout.rows.isHidden(r)) continue;
        for (quint32 c = e.range.col1; c <= e.range.col2 && out.size() < kMaxSparklinePoints; ++c) {
            if (own && !hidden && m_layout.cols.isHidden(c)) continue;
            const jp::calc::Value v = valueIn(e.sheet, r, c);
            out.append(v.isNumber() ? v.number() : std::numeric_limits<double>::quiet_NaN());
        }
    }
    e.values = out;
    e.cached = true;
    e.rev = m_sparkRev;
    if (own) {
        if (!m_sparkBox) {
            m_sparkBoxRange = e.range;
            m_sparkBox = true;
        } else {
            m_sparkBoxRange.row1 = std::min(m_sparkBoxRange.row1, e.range.row1);
            m_sparkBoxRange.col1 = std::min(m_sparkBoxRange.col1, e.range.col1);
            m_sparkBoxRange.row2 = std::max(m_sparkBoxRange.row2, e.range.row2);
            m_sparkBoxRange.col2 = std::max(m_sparkBoxRange.col2, e.range.col2);
        }
    }
    return out;
}

bool GridSheet::sparklineGroupRange(int groupIndex, double *lowest, double *highest) const
{
    const auto cached = m_sparkRanges.find(groupIndex);
    if (cached != m_sparkRanges.end() && cached->second.rev == m_sparkRev && (cached->second.complete || cached->second.paint == m_sparkPaint)) {
        *lowest = cached->second.lowest;
        *highest = cached->second.highest;
        return cached->second.any;
    }
    double lo = std::numeric_limits<double>::infinity(), hi = -lo;
    bool complete = true;
    if (m_data.sheet && groupIndex >= 0 && groupIndex < m_data.sheet->sparklineGroups.size()) {
        const jp::office::sheet::SparklineGroup &g = m_data.sheet->sparklineGroups[groupIndex];
        m_sparkRefused = false;
        int read = 0;
        for (const jp::office::sheet::Sparkline &s : g.sparklines) {
            if (++read > 5000) {
                complete = false;
                break;
            }
            for (const double v : sparklineValues(s.source, g.hidden))
                if (std::isfinite(v)) {
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                }
            if (m_sparkReadsLeft <= 0) {
                complete = false;
                break;
            }
        }
        if (m_sparkRefused) complete = false;
    }
    m_sparkRanges[groupIndex] = {m_sparkRev, lo, hi, lo <= hi, complete, m_sparkPaint};
    *lowest = lo;
    *highest = hi;
    return lo <= hi;
}

void GridSheet::resetConditional() const
{
    m_cond.reset();
    m_looks.clearDerived();
}

void GridSheet::setToday(double serial) const
{
    m_cond.setToday(serial);
    m_looks.clearDerived();
}

void GridSheet::setTableSkins(std::vector<TableSkin> skins)
{
    if (skins.size() > kMaxTableSkins) skins.resize(kMaxTableSkins);
    m_skins = std::move(skins);
    m_texts.clear();
    m_looks.clearDerived();
}

const CellLook &GridSheet::lookOf(quint32 row, quint32 col, quint32 style) const
{
    if (!m_skins.empty()) {
        for (size_t i = 0; i < m_skins.size(); ++i) {
            const TableSkin &skin = m_skins[i];
            const jp::office::sheet::Table &t = skin.table;
            if (!skin.style || row < t.row1 || row > t.row2 || col < t.col1 || col > t.col2) continue;
            quint32 parts = 0;
            jp::office::sheet::DifferentialFormat d = jp::office::sheet::tableLookAt(*skin.style, t, row, col, &parts);
            if (d.isEmpty()) break;
            // (what the cell has of its own is kept: the style is under it)
            const CellLook &base = m_looks.look(style);
            int mask = 0;
            if (base.hasFill() && d.hasFill) {
                d.hasFill = false;
                mask |= 1;
            }
            if (base.hasBorder() && d.hasBorder) {
                d.hasBorder = false;
                mask |= 2;
            }
            if (base.textColor != 0xFF000000 && d.fontColor.isSet()) {
                d.fontColor = jp::office::sheet::ColorSpec();
                mask |= 4;
            }
            if (base.bold && d.bold) {
                d.bold.reset();
                mask |= 8;
            }
            if (d.isEmpty()) break;
            const int key = 0x40000000 | int((i & 0x3FF) << 17) | int((parts & 0x1FFF) << 4) | mask;
            return m_looks.derived(style, key, d);
        }
    }
    if (!m_cond.any()) return m_looks.look(style);
    const CondCell c = m_cond.at(row, col);
    if (c.format < 0) return m_looks.look(style);
    return m_looks.derived(style, c.format, m_cond.format(c.format));
}

jp::calc::Value GridSheet::valueOfCell(int sheetIndex, quint32 row, quint32 col, const Sheet &sheet, const Cell &cell) const
{
    using jp::calc::Value;
    if (m_data.values && (cell.hasFormula() || (cell.flags & jp::office::sheet::ArrayMember))) {
        Value v;
        if (m_data.values->find(sheetIndex, cell.rowId, cell.colId, &v)) return v;
    } else if (m_data.calc) {
        return m_data.calc->shown(sheetIndex, row, col);
    }
    switch (cell.type) {
    case CellType::Empty: return Value();
    case CellType::Number:
    case CellType::Date: return Value::number(cell.number);
    case CellType::SharedString: return Value::text(m_data.strings ? m_data.strings->at(cell.textIndex()) : QString());
    case CellType::InlineString:
    case CellType::FormulaString: return Value::text(sheet.texts.value(cell.textIndex()));
    case CellType::Bool: return Value::boolean(cell.number != 0);
    case CellType::Error: return Value::error(jp::calc::ErrorKind(std::max(0, std::min(int(jp::calc::ErrorKind::Unknown), int(cell.number)))));
    }
    return Value();
}

quint32 GridSheet::styleOf(quint32 row, quint32 col, const Cell *cell) const
{
    if (cell || !m_geometry) return cell ? cell->style : 0;
    const std::vector<RowSpec> &rowStyles = m_geometry->rowStyles;
    const std::vector<ColumnSpan> &columnStyles = m_geometry->columnStyles;
    const auto r = std::lower_bound(rowStyles.begin(), rowStyles.end(), row, [](const RowSpec &s, quint32 v) { return s.row < v; });
    if (r != rowStyles.end() && r->row == row) return r->style;
    auto c = std::upper_bound(columnStyles.begin(), columnStyles.end(), col, [](quint32 v, const ColumnSpan &s) { return v < s.first; });
    if (c != columnStyles.begin()) {
        --c;
        if (col <= c->last) return c->style;
    }
    return 0;
}

double GridSheet::columnWidth(qint64 col) const { return m_layout.cols.size(col); }

// The formatting inside a text: the runs of the cell's text (when it has them and it is what is shown), and the width of them, each in its own font. A run with no letters, and a run in the
// font of the run before it, is not a run of its own, and past kMaxShownRuns the letters take the cell's look (real texts have a handful of runs; a text is 1,024 letters at most), so a hostile text of
// millions of runs costs a bounded number of fonts, one for each font it names.
void GridSheet::applyRuns(quint32 row, quint32 col, const Cell &cell, Shown &s) const
{
    if (!m_rich || s.kind != Kind::Text || s.hashes || s.text.isEmpty()) return;
    jp::office::sheet::RichText rich;
    if (!m_rich(row, col, &rich) || rich.text != s.text || rich.runs.isEmpty()) return;
    const CellLook &look = lookOf(row, col, cell.style);
    const int size = int(s.text.size());
    // the runs that hold letters: [from, to) and the font, the neighbors in one font as one
    struct Piece {
        int from, to;
        quint32 font;
    };
    std::vector<Piece> pieces;
    bool capped = false;
    for (int i = 0; i < rich.runs.size(); ++i) {
        const int from = int(std::min<qsizetype>(rich.runs[i].start, size)), to = i + 1 < rich.runs.size() ? int(std::min<qsizetype>(rich.runs[i + 1].start, size)) : size;
        if (to <= from) continue;
        quint32 font = rich.runs[i].font;
        if (font != jp::office::sheet::RichRun::kCellFont && (font >= quint32(rich.fonts.size()) || !m_data.styles)) font = jp::office::sheet::RichRun::kCellFont;
        if (!pieces.empty() && pieces.back().font == font && pieces.back().to == from) {
            pieces.back().to = to;
            continue;
        }
        if (pieces.size() >= size_t(kMaxShownRuns)) {
            capped = true;
            break;
        }
        pieces.push_back({from, to, font});
    }
    if (pieces.empty()) return;
    if (capped && pieces.back().to < size) pieces.push_back({pieces.back().to, size, jp::office::sheet::RichRun::kCellFont});
    std::unordered_map<quint32, QFontMetricsF> metrics;   // (one for each font the runs name)
    double w = 0;
    for (const Piece &piece : pieces) {
        TextRun run;
        run.start = piece.from;
        const QString part = s.text.mid(piece.from, piece.to - piece.from);
        if (piece.font != jp::office::sheet::RichRun::kCellFont) {
            const jp::office::sheet::FontSpec &f = rich.fonts[int(piece.font)];
            run.own = true;
            run.family = f.name;
            run.pointSize = f.size;
            run.bold = f.bold;
            run.italic = f.italic;
            run.strike = f.strike;
            run.underline = f.underline;
            run.vertAlign = f.vertAlign;
            run.color = f.color.isSet() ? (0xFF000000u | m_data.styles->resolve(f.color, 0x000000)) : 0;
            auto it = metrics.find(piece.font);
            if (it == metrics.end()) {
                QFont qf(drawFamily(f.name));
                qf.setPixelSize(std::max(1, int(std::lround(f.size * 96.0 / 72.0 * (f.vertAlign ? 0.65 : 1.0)))));
                qf.setBold(f.bold);
                qf.setItalic(f.italic);
                it = metrics.emplace(piece.font, QFontMetricsF(qf)).first;
                ++m_runFontsMade;
            }
            w += it->second.horizontalAdvance(part);
        } else {
            w += m_meter->width(part, look);
        }
        s.runs.push_back(run);
    }
    s.width = w;
}

Shown GridSheet::shown(quint32 row, quint32 col, const Cell &cell) const
{
    const quint64 key = (quint64(row) << 16) | col;
    const auto found = m_texts.find(key);
    if (found != m_texts.end()) return found->second;
    ++m_textsMade;
    double width = columnWidth(col);
    double fit = m_fitCols ? double(m_fitCols->size(col)) : 0.0;
    const int m = m_layout.merges.at(row, col);
    if (m >= 0) {
        const jp::office::sheet::CellRange &r = m_layout.merges.range(m);
        width = 0;
        fit = 0;
        // (a merge of many columns is counted to the most the grid ever shows)
        for (quint32 c = r.col1; c <= r.col2 && c < r.col1 + 1024; ++c) {
            width += columnWidth(c);
            if (m_fitCols) fit += double(m_fitCols->size(c));
        }
    }
    Shown s;
    if (m_showFormulas && cell.hasFormula() && m_data.sheet && !m_data.sheet->formulaText(cell).isEmpty())
        s = showValue(jp::calc::Value::text(QLatin1Char('=') + displayFormula(m_data.sheet->formulaText(cell))), lookOf(row, col, cell.style), m_data.dateSystem, width, m_looks.maxDigitWidth(), *m_meter, &m_symbols, fit);
    else {
        jp::calc::Value v = valueOf(row, col, cell);
        if (m_errors != ErrorDisplay::Shown && v.isError()) v = m_errors == ErrorDisplay::Blank ? jp::calc::Value() : m_errors == ErrorDisplay::Dash ? jp::calc::Value::text(QStringLiteral("--")) : jp::calc::Value::error(jp::calc::ErrorKind::NA);
        s = showValue(v, lookOf(row, col, cell.style), m_data.dateSystem, width, m_looks.maxDigitWidth(), *m_meter, &m_symbols, fit);
    }
    // Where it sits in the grid's places: a text with the general alignment begins on the side its direction says (a number is at the right, true, false, and errors in the middle), and in
    // a sheet that reads right to left the places are mirrored for the screen, so left and right change.
    {
        const CellLook &look = lookOf(row, col, cell.style);
        HAlign align = look.horizontal;
        if (align == HAlign::General) {
            if (s.kind == Kind::Text) {
                bool rtl = m_rtl;
                if (look.readingOrder == 1) rtl = false;
                else if (look.readingOrder == 2) rtl = true;
                else
                    for (const QChar c : s.text) {
                        const QChar::Direction d = c.direction();
                        if (d == QChar::DirL) {
                            rtl = false;
                            break;
                        }
                        if (d == QChar::DirR || d == QChar::DirAL) {
                            rtl = true;
                            break;
                        }
                    }
                align = rtl ? HAlign::Right : HAlign::Left;
            } else {
                align = s.align;
            }
        }
        if (m_rtl) align = align == HAlign::Left ? HAlign::Right : align == HAlign::Right ? HAlign::Left : align;
        s.align = align;
    }
    applyRuns(row, col, cell, s);
    if (m_texts.size() >= kMaxTexts) m_texts.clear();
    m_texts.emplace(key, s);
    return s;
}

QString GridSheet::textOf(quint32 row, quint32 col, const Cell &cell) const
{
    using jp::calc::Value;
    const Value v = valueOf(row, col, cell);
    const CellLook &look = lookOf(row, col, cell.style);
    switch (v.kind()) {
    case Value::Kind::Text: {
        if (look.hasFormat) {
            const jp::calc::Formatted f = look.format.formatText(v.text());
            if (!f.failed) return f.text;
        }
        return v.text();
    }
    case Value::Kind::Number: {
        if (!m_showZeros && v.number() == 0) return QString();
        const jp::calc::Formatted f = look.format.format(v.number(), m_data.dateSystem, 0, &m_symbols);
        return f.failed ? jp::calc::numberToText(v.number()) : f.text;
    }
    case Value::Kind::Bool: return v.boolean() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    case Value::Kind::Error: return jp::calc::errorKindText(v.errorKind());
    default: return QString();
    }
}

QString GridSheet::storedTextOf(quint32 row, quint32 col, const Cell &cell) const
{
    using jp::calc::Value;
    const Value v = valueOf(row, col, cell);
    switch (v.kind()) {
    case Value::Kind::Text: return v.text();
    case Value::Kind::Number: {
        const double n = v.number();
        if (lookOf(row, col, cell.style).format.kind() == jp::calc::FormatKind::Date && std::isfinite(n) && n >= 0) {
            const double whole = std::floor(n);
            double fraction = n - whole;
            int y = 0, m = 0, d = 0;
            const bool isDate = n >= 1 && jp::calc::serialToDate(whole, m_data.dateSystem, &y, &m, &d);
            if (isDate || n < 1) {
                const qint64 seconds = qint64(std::llround(fraction * 86400.0));
                const QTime time = QTime::fromMSecsSinceStartOfDay(int(std::min<qint64>(seconds, 86399) * 1000));
                if (!isDate) return jp::fixedText(time, QStringLiteral("HH:mm:ss"));
                const QString day = QStringLiteral("%1-%2-%3").arg(y, 4, 10, QLatin1Char('0')).arg(m, 2, 10, QLatin1Char('0')).arg(d, 2, 10, QLatin1Char('0'));
                return seconds == 0 ? day : day + QLatin1Char('T') + jp::fixedText(time, QStringLiteral("HH:mm:ss"));
            }
        }
        return QString::number(n, 'g', QLocale::FloatingPointShortest);
    }
    case Value::Kind::Bool: return v.boolean() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    case Value::Kind::Error: return jp::calc::errorKindText(v.errorKind());
    default: return QString();
    }
}

void GridSheet::setShowZeros(bool on)
{
    if (m_showZeros == on) return;
    m_showZeros = on;
    invalidateLooks();
}

void GridSheet::setRightToLeft(bool on)
{
    if (m_rtl == on) return;
    m_rtl = on;
    invalidateLooks();
}

void GridSheet::invalidateLooks() const
{
    ++m_sparkRev;
    m_texts.clear();
    m_cond.resultsChanged();
}

void GridSheet::invalidateTexts() const
{
    ++m_sparkRev;
    m_texts.clear();
    m_cond.valuesChanged();
}

void GridSheet::setNumberSymbols(const jp::calc::NumberSymbols &symbols)
{
    if (symbols.decimal == m_symbols.decimal && symbols.group == m_symbols.group) return;
    m_symbols = symbols;
    m_texts.clear();
}

void GridSheet::setErrorDisplay(ErrorDisplay mode)
{
    if (mode == m_errors) return;
    m_errors = mode;
    m_texts.clear();
}

void GridSheet::setShowFormulas(bool on)
{
    if (on == m_showFormulas) return;
    m_showFormulas = on;
    m_texts.clear();
}

void GridSheet::usedExtent(quint32 *rows, quint32 *cols) const
{
    *rows = m_data.sheet ? m_data.sheet->extentRows : 0;
    *cols = m_data.sheet ? m_data.sheet->extentCols : 0;
    // (the places of the blocks that formulas fill are in no cell of the sheet's: the worker does not write them in the extent, the table is read)
    if (m_data.sheet) {
        quint32 spillRows = 0, spillCols = 0;
        m_data.sheet->cells.spillExtent(&spillRows, &spillCols);
        *rows = std::max(*rows, spillRows);
        *cols = std::max(*cols, spillCols);
    }
}

} // namespace jp::grid
