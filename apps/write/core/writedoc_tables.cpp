// Tables between the file and the story: the records of cells made from the blocks of a table (TableBuilder), and the blocks made again from the story's
// paragraphs and their cells' records (TableExporter, used by WriteDoc::exportBody).

#include "core/tablemodel.h"

#include "core/writedoc.h"

#include <QColor>
#include <QHash>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

using namespace jp::office::wml;

namespace jp::write {

namespace {

bool tagIs(const Block &b, const char *tag) { return b.tag == QLatin1String(tag); }

// Where a table that is set at a place says it goes (its w:tblpPr, found in the table's own bytes: the properties come first in them), as the flowing document has it; the
// distances are twentieths of a point in the file.
std::optional<flow::TableData::Place> floatingPlaceOf(const QByteArray &original, bool setAtPlace)
{
    using Place = flow::TableData::Place;
    static const QRegularExpression element(QStringLiteral("<(?:[\\w.-]+:)?tblpPr\\b([^>]*)>"));
    static const QRegularExpression attribute(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    QRegularExpressionMatch found = setAtPlace ? element.match(QString::fromUtf8(original.left(20000))) : QRegularExpressionMatch();
    QHash<QString, QString> at;
    if (!found.hasMatch()) {
        // A table whose every paragraph is in the same frame is set at that frame's place, as a table that says so is (its distances and anchors have the frame's names).
        static const QRegularExpression frame(QStringLiteral("<(?:[\\w.-]+:)?framePr\\b([^>]*)>"));
        static const QRegularExpression paragraph(QStringLiteral("<(?:[\\w.-]+:)?p[\\s>]"));
        if (original.size() > 4000000) return std::nullopt;
        const QString text = QString::fromUtf8(original);
        found = frame.match(text);
        if (!found.hasMatch()) return std::nullopt;
        int frames = 0, paragraphs = 0;
        for (auto f = frame.globalMatch(text); f.hasNext(); f.next()) ++frames;
        for (auto q = paragraph.globalMatch(text); q.hasNext(); q.next()) ++paragraphs;
        if (frames != paragraphs) return std::nullopt;
        // (Text that goes round the frame is not kept off it by a table: only a frame that nothing sits beside sets the table apart.)
        if (!found.captured(1).contains(QLatin1String("notBeside"))) return std::nullopt;
        auto it = attribute.globalMatch(found.captured(1));
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            const QString name = m.captured(1);
            at.insert(name == QLatin1String("hAnchor") ? QStringLiteral("horzAnchor") : name == QLatin1String("vAnchor") ? QStringLiteral("vertAnchor")
                      : name == QLatin1String("x") ? QStringLiteral("tblpX") : name == QLatin1String("y") ? QStringLiteral("tblpY")
                      : name == QLatin1String("xAlign") ? QStringLiteral("tblpXSpec") : name == QLatin1String("yAlign") ? QStringLiteral("tblpYSpec")
                      : name == QLatin1String("hSpace") ? QStringLiteral("leftFromText") : name == QLatin1String("vSpace") ? QStringLiteral("topFromText") : name, m.captured(2));
        }
        if (at.contains(QStringLiteral("leftFromText"))) at.insert(QStringLiteral("rightFromText"), at.value(QStringLiteral("leftFromText")));
        if (at.contains(QStringLiteral("topFromText"))) at.insert(QStringLiteral("bottomFromText"), at.value(QStringLiteral("topFromText")));
    } else {
        auto it = attribute.globalMatch(found.captured(1));
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            at.insert(m.captured(1), m.captured(2));
        }
    }
    auto points = [&](const char *name) {
        const double v = at.value(QString::fromLatin1(name)).toDouble() / 20.0;
        return std::isfinite(v) ? std::clamp(v, -10000.0, 10000.0) : 0.0;
    };
    auto from = [&](const QString &v, Place::From def) { return v == QLatin1String("margin") ? Place::From::Margin : v == QLatin1String("page") ? Place::From::Page : v == QLatin1String("text") ? Place::From::Text : def; };
    auto spec = [&](const QString &v) {
        return v == QLatin1String("center") ? Place::Spec::Center : v == QLatin1String("right") || v == QLatin1String("bottom") ? Place::Spec::End
               : v == QLatin1String("left") || v == QLatin1String("top") ? Place::Spec::Start : v == QLatin1String("inside") ? Place::Spec::Inside : v == QLatin1String("outside") ? Place::Spec::Outside : Place::Spec::None;
    };
    Place p;
    p.across = from(at.value(QStringLiteral("horzAnchor")), Place::From::Text);
    p.down = from(at.value(QStringLiteral("vertAnchor")), Place::From::Text);
    p.acrossSpec = spec(at.value(QStringLiteral("tblpXSpec")));
    p.downSpec = spec(at.value(QStringLiteral("tblpYSpec")));
    p.x = points("tblpX");
    p.y = points("tblpY");
    p.room = QMarginsF(std::max(0.0, points("leftFromText")), std::max(0.0, points("topFromText")), std::max(0.0, points("rightFromText")), std::max(0.0, points("bottomFromText")));
    // (tblOverlap never: the table may not be over another that is set at a place; the layout moves the later of two below the earlier.)
    static const QRegularExpression never(QStringLiteral("<(?:[\\w.-]+:)?tblOverlap\\b[^>]*\\bval\\s*=\\s*\"never\""));
    if (setAtPlace && found.hasMatch() && never.match(QString::fromUtf8(original.left(20000))).hasMatch()) p.overlap = false;
    return p;
}

QColor colorOfHex(const QString &hex)
{
    if (hex.size() != 6) return QColor();
    bool ok = false;
    const uint v = hex.toUInt(&ok, 16);
    return ok ? QColor((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF) : QColor();
}

// A border as the file states it: none when the file's says none (a line of no style), nothing when the file says nothing.
std::optional<flow::TableLine> lineOf(const TableBorder &b)
{
    if (!b.stated()) return std::nullopt;
    flow::TableLine line;
    if (b.val == QLatin1String("nil") || b.val == QLatin1String("none")) return line;
    line.width = std::max(0.25, std::min(12.0, b.size / 8.0));
    line.color = b.color == QLatin1String("auto") ? QColor() : colorOfHex(b.color);
    if (b.val == QLatin1String("triple"))
        line.style = flow::TableLine::Style::Triple;
    else if (b.val == QLatin1String("double") || b.val.startsWith(QLatin1String("thinThick")) || b.val.startsWith(QLatin1String("thickThin")))
        line.style = flow::TableLine::Style::Double;
    else if (b.val == QLatin1String("dotted"))
        line.style = flow::TableLine::Style::Dotted;
    else if (b.val.contains(QLatin1String("dash"), Qt::CaseInsensitive) || b.val.startsWith(QLatin1String("dot")))
        line.style = flow::TableLine::Style::Dashed;
    else
        line.style = flow::TableLine::Style::Single;
    return line;
}

// The shading a cell or table says: the color the cell is filled with (none for no shading).
std::optional<QColor> fillOf(const TableMark &m)
{
    if (m.shdVal.isEmpty() && m.shdFill.isEmpty()) return std::nullopt;
    const QColor back = m.shdFill.isEmpty() || m.shdFill == QLatin1String("auto") ? QColor() : colorOfHex(m.shdFill);
    const QColor front = m.shdColor.isEmpty() || m.shdColor == QLatin1String("auto") ? QColor(Qt::black) : colorOfHex(m.shdColor);
    const QString v = m.shdVal;
    if (v == QLatin1String("solid")) return front.isValid() ? front : QColor(Qt::black);
    if (v.startsWith(QLatin1String("pct")) && v.size() > 3) {
        const double share = v.mid(3).toDouble() / 100.0;
        const QColor under = back.isValid() ? back : QColor(Qt::white);
        auto mix = [&](int a, int b) { return int(std::lround(a * (1 - share) + b * share)); };
        return QColor(mix(under.red(), front.red()), mix(under.green(), front.green()), mix(under.blue(), front.blue()));
    }
    if (back.isValid()) return back;
    return QColor(0, 0, 0, 0);   // (no fill: said, so the table's is not shown through)
}

double points(const TableWidth &w) { return w.type == QLatin1String("dxa") || w.type.isEmpty() ? w.w / 20.0 : 0.0; }

} // namespace

TableBuilder::TableBuilder(flow::FlowDocument *flow, const StyleSheet *sheet, int compatMode, const QVector<Block> &body) : m_flow(flow), m_sheet(sheet), m_compat(compatMode)
{
    // The rows of each table, counted before the tables come.
    QVector<int> open, col;
    for (const Block &b : body) {
        if (!b.isRaw || b.role == Inline::Single) continue;
        if (tagIs(b, "tbl")) {
            if (b.role == Inline::Open) {
                open.push_back(int(m_rowCounts.size()));
                col.push_back(0);
                m_rowCounts.push_back(0);
                m_columns.push_back(Columns());
            } else if (!open.isEmpty()) {
                open.removeLast();
                col.removeLast();
            }
        } else if (tagIs(b, "tr") && b.role == Inline::Open && !open.isEmpty()) {
            ++m_rowCounts[open.last()];
            col.last() = b.table ? std::clamp(b.table->gridBefore, 0, kMaxTableColumns) : 0;
        } else if (tagIs(b, "tc") && b.role == Inline::Open && !open.isEmpty() && b.table) {
            Columns &c = m_columns[open.last()];
            const int span = std::clamp(b.table->span, 1, kMaxTableColumns);
            // (The cells of the first row: a column is one of them, bounded by the most a table may have.)
            if (m_rowCounts[open.last()] == 1)
                for (int k = 0; k < span && c.points.size() < kMaxTableColumns; ++k) {
                    const office::wml::TableWidth &w = b.table->cellWidth;
                    c.points << (w.type == QLatin1String("dxa") && w.w > 0 ? w.w / 20.0 / span : 0.0);
                    c.share << (w.type == QLatin1String("pct") && w.w > 0 ? w.w / 5000.0 / span : 0.0);
                }
            col.last() = std::min(col.last() + span, kMaxTableColumns);
            c.count = std::max(c.count, col.last());
        }
    }
}

bool TableBuilder::isStructural(const Block &blk) const
{
    if (!blk.isRaw) return false;
    if ((tagIs(blk, "tbl") || tagIs(blk, "tr") || tagIs(blk, "tc")) && blk.role != Inline::Single) return true;
    // (What a file keeps between a table's rows or a row's cells.)
    if (!m_levels.isEmpty() && m_levels.last().kind != Level::Cell && blk.display.isEmpty()) return true;
    return false;
}

const TableLayer *TableBuilder::layer() const
{
    for (int i = int(m_levels.size()) - 1; i >= 0; --i)
        if (m_levels[i].kind == Level::Cell) return m_levels[i].cellPart->layer.get();
    return nullptr;
}

void TableBuilder::addTail(const QVector<Block> &pieces)
{
    for (int i = int(m_levels.size()) - 1; i >= 0; --i)
        if (m_levels[i].kind == Level::Cell) {
            m_levels[i].cellPart->tail += pieces;
            return;
        }
}

namespace {

// The height of a hidden row, in points: none to speak of (the rows of a table are laid out with the heights they say, and a row of none would be as tall as its cells).
constexpr double kHiddenRowHeight = 0.05;

// The parts of a table's style that apply to the cell in row `row` of `rows` and column `col` of `columns`, from the one that gives way to the rest to the one that wins.
QStringList stylePartsFor(const TableStyleDef &def, int look, int row, int rows, int col, int columns, int rowBand, int colBand)
{
    QStringList out;
    const bool firstRow = look & 0x20, lastRow = look & 0x40, firstCol = look & 0x80, lastCol = look & 0x100, noHBand = look & 0x200, noVBand = look & 0x400;
    const bool isFirstRow = firstRow && row == 0, isLastRow = lastRow && row == rows - 1, isFirstCol = firstCol && col == 0, isLastCol = lastCol && col == columns - 1;
    // (The bands count from the rows and columns that the first and the last ones leave: a band of 2 is two rows.)
    if (!noVBand && !isFirstCol && !isLastCol) out << ((col - (firstCol ? 1 : 0)) / std::max(1, colBand) % 2 == 0 ? QStringLiteral("band1Vert") : QStringLiteral("band2Vert"));
    if (!noHBand && !isFirstRow && !isLastRow) out << ((row - (firstRow ? 1 : 0)) / std::max(1, rowBand) % 2 == 0 ? QStringLiteral("band1Horz") : QStringLiteral("band2Horz"));
    if (isLastCol) out << QStringLiteral("lastCol");
    if (isFirstCol) out << QStringLiteral("firstCol");
    if (isLastRow) out << QStringLiteral("lastRow");
    if (isFirstRow) out << QStringLiteral("firstRow");
    if (isFirstRow && isFirstCol) out << QStringLiteral("nwCell");
    if (isFirstRow && isLastCol) out << QStringLiteral("neCell");
    if (isLastRow && isFirstCol) out << QStringLiteral("swCell");
    if (isLastRow && isLastCol) out << QStringLiteral("seCell");
    QStringList present;
    for (const QString &p : std::as_const(out))
        if (def.parts.contains(p)) present << p;
    return present;
}

} // namespace

double TableBuilder::cellWidth() const
{
    for (int i = int(m_levels.size()) - 1; i >= 0; --i) {
        if (m_levels[i].kind != Level::Cell) continue;
        for (int t = i - 1; t >= 0; --t) {
            if (m_levels[t].kind != Level::Table) continue;
            const flow::TableData &table = *m_levels[t].table;
            const int first = m_levels[i].colFirst, last = std::min<int>(first + m_levels[i].colSpan, int(table.columns.size()));
            if (first >= last) return 0;
            double width = 0;
            for (int c = first; c < last; ++c) width += table.columns[c];
            return std::max(0.0, width - table.margins.left() - table.margins.right());
        }
        return 0;
    }
    return 0;
}

void TableBuilder::take(const Block &blk, QVector<Block> *pending)
{
    const bool open = blk.role == Inline::Open;
    if (tagIs(blk, "tbl") && blk.role != Inline::Single) {
        if (open) {
            Level l;
            l.kind = Level::Table;
            const TableMark &direct = *blk.table;
            // The table as its style makes it, and then as it says itself.
            l.styleId = direct.style.isEmpty() ? m_sheet->defaultId(QStringLiteral("table")) : direct.style;
            l.style = &m_sheet->tableStyle(l.styleId);
            TableMark m = l.style->base.tbl;
            overlayTableMark(&m, direct);
            l.look = direct.look;
            l.rowBand = l.style->rowBand.value_or(1);
            l.colBand = l.style->colBand.value_or(1);
            l.rowCount = m_tables < m_rowCounts.size() ? m_rowCounts[m_tables] : 0;
            ++m_tables;
            l.columns = int(direct.grid.size());
            l.table = std::make_shared<flow::TableData>();
            flow::TableData &t = *l.table;
            for (int w : direct.grid) t.columns << w / 20.0;
            // A table with no grid and no width in points for its cells is laid out by the rule for automatic layout: its columns share the width it has (its own, in points or in
            // percent of the text, else the text's, less its indent), each cell that says a percent taking that share of it. (The width is not measured from the cells' content.)
            const Columns &said = m_tables - 1 < m_columns.size() ? m_columns[m_tables - 1] : Columns();
            if (direct.grid.isEmpty() && said.count > 0 && std::none_of(said.points.cbegin(), said.points.cend(), [](double w) { return w > 0; })) {
                const double enclosing = cellWidth();
                const double room = std::max(1.0, (enclosing > 0 ? enclosing : m_textWidth) - std::max(0.0, points(m.indent)));
                const TableWidth says = direct.width.stated() ? direct.width : m.width;
                const double whole = says.type == QLatin1String("dxa") && says.w > 0 ? says.w / 20.0
                                     : says.type == QLatin1String("pct") && says.w > 0 ? std::min(says.w / 5000.0, 1.0) * (enclosing > 0 ? enclosing : m_textWidth) : room;
                double claimed = 0;
                int open = said.count;
                for (int i = 0; i < said.count; ++i)
                    if (i < said.share.size() && said.share[i] > 0) {
                        claimed += said.share[i] * whole;
                        --open;
                    }
                const double each = open > 0 ? (claimed < whole ? (whole - claimed) / open : whole / said.count) : 0;
                for (int i = 0; i < said.count; ++i) t.columns << (i < said.share.size() && said.share[i] > 0 ? said.share[i] * whole : each);
            }
            // Margins inside a cell, unless a cell says: the table's own, else its style's, else the usual (a little at the sides).
            t.margins = QMarginsF(m.marLeft ? points(*m.marLeft) : 5.4, m.marTop ? points(*m.marTop) : 0, m.marRight ? points(*m.marRight) : 5.4, m.marBottom ? points(*m.marBottom) : 0);
            t.top = lineOf(m.top).value_or(flow::TableLine());
            t.left = lineOf(m.left).value_or(flow::TableLine());
            t.bottom = lineOf(m.bottom).value_or(flow::TableLine());
            t.right = lineOf(m.right).value_or(flow::TableLine());
            t.insideH = lineOf(m.insideH).value_or(flow::TableLine());
            t.insideV = lineOf(m.insideV).value_or(flow::TableLine());
            t.fill = fillOf(m);
            t.spacing = points(m.spacing);
            t.spaced = m.spacing.stated() && m.spacing.type != QLatin1String("nil");
            const QString jc = m.jc;
            t.align = jc == QLatin1String("center") ? flow::TableData::Align::Center : jc == QLatin1String("right") || jc == QLatin1String("end") ? flow::TableData::Align::Right : flow::TableData::Align::Left;
            // (Before the 2013 program, the indent is to the first cell's text, and the table's edge is left of it by the cell's margin.)
            t.indent = points(m.indent);
            t.indentToText = m_compat < 15;
            t.place = floatingPlaceOf(direct.original.isEmpty() ? blk.raw : direct.original, direct.floating || m.floating);   // (a table made again by an edit has no original: its own start has the properties)
            l.tablePart = std::make_shared<TablePart>();
            l.tablePart->open = blk.raw;
            l.tablePart->mark = blk.table;
            l.tablePart->original = direct.original;
            l.tablePart->fingerprint = direct.fingerprint;
            l.tablePart->before = *pending;
            pending->clear();
            t.app = l.tablePart;
            m_levels.push_back(l);
        } else {
            // The table ends: what was kept after its last row goes with it, and a grid the file left out is what its first row's cells say.
            for (int i = int(m_levels.size()) - 1; i >= 0; --i)
                if (m_levels[i].kind == Level::Table) {
                    Level &l = m_levels[i];
                    l.tablePart->after = m_between;
                    // A table whose rows are all hidden shows nothing of itself: not its lines either.
                    if (l.rows > 0 && l.hiddenRows == l.rows) {
                        flow::TableData &t = *l.table;
                        t.top = t.left = t.bottom = t.right = t.insideH = t.insideV = flow::TableLine();
                        t.fill = std::nullopt;
                    }
                    if (l.table->columns.isEmpty()) l.table->columns = l.firstRow;
                    m_levels.resize(i);
                    break;
                }
            m_between.clear();
        }
        return;
    }
    if (tagIs(blk, "tr") && blk.role != Inline::Single) {
        if (open) {
            Level l;
            l.kind = Level::Row;
            const TableMark &m = *blk.table;
            l.row = std::make_shared<flow::RowData>();
            l.row->height = m.height / 20.0;
            l.row->exact = m.heightRule == QLatin1String("exact");
            const double declaredHeight = l.row->height;
            const bool declaredExact = l.row->exact;
            l.row->cantSplit = m.cantSplit;
            l.row->header = m.header;
            // A row that is hidden is not shown, and takes no room: no height, no lines, and nothing in its cells (the cells, below).
            l.hidden = m.hidden;
            if (m.hidden) {
                l.row->height = kHiddenRowHeight;
                l.row->exact = true;
            }
            l.row->before = m.gridBefore;
            l.row->after = m.gridAfter;
            l.col = m.gridBefore;
            l.rowPart = std::make_shared<RowPart>();
            l.rowPart->open = blk.raw;
            l.rowPart->height = declaredHeight;
            l.rowPart->exact = declaredExact;
            l.rowPart->hidden = m.hidden;
            l.rowPart->before = m_between;
            m_between.clear();
            l.row->app = l.rowPart;
            for (int i = int(m_levels.size()) - 1; i >= 0; --i)
                if (m_levels[i].kind == Level::Table) {
                    ++m_levels[i].rows;
                    if (l.hidden) ++m_levels[i].hiddenRows;
                    break;
                }
            m_levels.push_back(l);
        } else {
            for (int i = int(m_levels.size()) - 1; i >= 0; --i)
                if (m_levels[i].kind == Level::Row) {
                    m_levels[i].rowPart->after = m_between;
                    m_levels.resize(i);
                    break;
                }
            m_between.clear();
        }
        return;
    }
    if (tagIs(blk, "tc") && blk.role != Inline::Single) {
        if (open) {
            Level *table = nullptr, *row = nullptr;
            for (int i = int(m_levels.size()) - 1; i >= 0; --i) {
                if (m_levels[i].kind == Level::Row && !row) row = &m_levels[i];
                if (m_levels[i].kind == Level::Table) {
                    table = &m_levels[i];
                    break;
                }
            }
            Level cell;
            cell.kind = Level::Cell;
            cell.cellPart = std::make_shared<CellPart>();
            cell.cellPart->open = blk.raw;
            cell.cellPart->before = m_between;
            m_between.clear();
            flow::CellRecord rec;
            rec.parent = key();
            QVector<double> firstRow;
            if (table && row) {
                const TableMark &direct = *blk.table;
                rec.table = table->table;
                rec.row = row->row;
                const int rowIndex = table->rows - 1, col = row->col;
                row->col += std::max(1, direct.span);
                cell.colFirst = col;
                cell.colSpan = std::max(1, direct.span);
                // The parts of the table's style that apply to this cell, and the cell as they and it say.
                const QStringList parts = stylePartsFor(*table->style, table->look, rowIndex, table->rowCount, col, std::max(table->columns, row->col), table->rowBand, table->colBand);
                TableMark m = table->style->base.cell;
                for (const QString &p : parts) overlayTableMark(&m, table->style->parts[p].cell);
                overlayTableMark(&m, direct);
                const QString layerKey = table->styleId + QLatin1Char('|') + parts.join(QLatin1Char(','));
                auto layer = m_layers.value(layerKey);
                if (!layer) {
                    layer = std::make_shared<TableLayer>();
                    layer->key = layerKey;
                    if (table->style->base.pPr) layer->p.overlay(*table->style->base.pPr);
                    if (table->style->base.rPr) layer->r.overlay(*table->style->base.rPr);
                    for (const QString &p : parts) {
                        const TableStylePart &sp = table->style->parts[p];
                        if (sp.pPr) layer->p.overlay(*sp.pPr);
                        if (sp.rPr) layer->r.overlay(*sp.rPr);
                    }
                    m_layers.insert(layerKey, layer);
                }
                cell.cellPart->layer = layer;
                flow::CellData &c = rec.cell;
                c.span = std::max(1, direct.span);
                c.vmerge = direct.vMerge == QLatin1String("restart") ? flow::CellData::VMerge::Restart : direct.vMerge == QLatin1String("continue") ? flow::CellData::VMerge::Continue : flow::CellData::VMerge::None;
                if (m.cMarTop || m.cMarLeft || m.cMarBottom || m.cMarRight) {
                    const QMarginsF d = rec.table->margins;
                    c.margins = QMarginsF(m.cMarLeft ? points(*m.cMarLeft) : d.left(), m.cMarTop ? points(*m.cMarTop) : d.top(), m.cMarRight ? points(*m.cMarRight) : d.right(),
                                          m.cMarBottom ? points(*m.cMarBottom) : d.bottom());
                }
                c.top = lineOf(m.top);
                c.left = lineOf(m.left);
                c.bottom = lineOf(m.bottom);
                c.right = lineOf(m.right);
                c.fill = fillOf(m);
                c.valign = m.vAlign == QLatin1String("center") ? flow::CellAlign::Center : m.vAlign == QLatin1String("bottom") ? flow::CellAlign::Bottom : flow::CellAlign::Top;
                c.direction = m.textDirection == QLatin1String("tbRl") || m.textDirection == QLatin1String("tbRlV") ? flow::CellDirection::TopToBottom
                              : m.textDirection == QLatin1String("btLr") ? flow::CellDirection::BottomToTop : flow::CellDirection::Horizontal;
                c.noWrap = m.noWrap;
                c.fitText = m.fitText;
                c.app = cell.cellPart;
                if (row->hidden) {
                    cell.cellPart->shown = std::make_shared<flow::CellData>(c);
                    cell.cellPart->shown->app.reset();
                    c.top = c.left = c.bottom = c.right = flow::TableLine();
                    c.fill = QColor(Qt::transparent);
                    c.margins = QMarginsF(0, 0, 0, 0);
                }
                // The widths of the first row's cells, for a table whose grid the file left out.
                if (table->rows == 1) {
                    const double w = direct.cellWidth.type == QLatin1String("dxa") ? direct.cellWidth.w / 20.0 : 0;
                    for (int k = 0; k < c.span; ++k) firstRow << (w > 0 ? w / c.span : 0.0);
                }
            }
            if (table) table->firstRow += firstRow;
            const int key = m_flow->tables.add(rec);
            m_cells.push_back(key);
            m_levels.push_back(cell);
        } else {
            for (int i = int(m_levels.size()) - 1; i >= 0; --i)
                if (m_levels[i].kind == Level::Cell) {
                    m_levels.resize(i);
                    break;
                }
            if (!m_cells.isEmpty()) m_cells.removeLast();
            m_between.clear();
        }
        return;
    }
    // A kept piece between the parts of a table.
    m_between.push_back(blk);
}

// ---- the other way

namespace {

QVector<const flow::CellRecord *> chainOf(const flow::TableStore &store, int key)
{
    QVector<const flow::CellRecord *> up;
    for (const flow::CellRecord *r = store.get(key); r && up.size() < 64; r = store.get(r->parent)) up.push_back(r);
    std::reverse(up.begin(), up.end());
    return up;
}

Block structureBlock(const char *tag, Inline::Role role, const QByteArray &raw)
{
    Block b;
    b.isRaw = true;
    b.role = role;
    b.tag = QLatin1String(tag);
    b.raw = raw;
    return b;
}

} // namespace

void TableExporter::moveTo(int key, BlockSink &out)
{
    auto addAll = [&](const QVector<Block> &blocks) {
        for (const Block &b : blocks) out.add(Block(b));
    };
    const QVector<const flow::CellRecord *> now = key ? chainOf(m_flow->tables, key) : QVector<const flow::CellRecord *>();
    // The first level where the cell is another one.
    int same = 0;
    while (same < m_open.size() && same < now.size() && m_open[same] == now[same]) ++same;
    // Closes what is open from the deepest level up to that one.
    for (int i = int(m_open.size()) - 1; i >= same; --i) {
        const flow::CellRecord *c = m_open[i];
        const CellPart *cp = static_cast<const CellPart *>(c->cell.app.get());
        if (cp) addAll(cp->tail);
        out.add(structureBlock("tc", Inline::Close, "</w:tc>"));
        // The row ends if the cell that comes next at this level is in another row (or there is none); and the table with it, if that is in another table.
        const flow::CellRecord *next = i < now.size() ? now[i] : nullptr;
        const bool rowEnds = !next || next->row != c->row || i > same;
        const bool tableEnds = !next || next->table != c->table || i > same;
        if (rowEnds) {
            const RowPart *rp = static_cast<const RowPart *>(c->row->app.get());
            if (rp) addAll(rp->after);
            out.add(structureBlock("tr", Inline::Close, "</w:tr>"));
        }
        if (tableEnds) {
            const TablePart *tp = static_cast<const TablePart *>(c->table->app.get());
            if (tp) addAll(tp->after);
            out.add(structureBlock("tbl", Inline::Close, "</w:tbl>"));
            out.tableClosed(const_cast<TablePart *>(tp));
        }
    }
    // Opens what is new, from the level where it differs down to the paragraph's own cell.
    for (int i = same; i < now.size(); ++i) {
        const flow::CellRecord *c = now[i];
        const flow::CellRecord *was = i < m_open.size() ? m_open[i] : nullptr;
        // (Levels below the first that changed are all new; at the first, the table or the row may be the one that was already open.)
        const bool newTable = !was || was->table != c->table || i > same;
        const bool newRow = newTable || !was || was->row != c->row || i > same;
        if (newTable) {
            const TablePart *tp = static_cast<const TablePart *>(c->table->app.get());
            if (tp) addAll(tp->before);
            Block b = structureBlock("tbl", Inline::Open, tp ? tp->open : QByteArray("<w:tbl>"));
            if (tp && tp->mark) {
                auto mark = std::make_shared<TableMark>(*tp->mark);
                mark->original = tp->original;
                mark->fingerprint = tp->fingerprint;
                b.table = mark;
            }
            out.tableOpened(const_cast<TablePart *>(tp));
            out.add(std::move(b));
        }
        if (newRow) {
            const RowPart *rp = static_cast<const RowPart *>(c->row->app.get());
            if (rp) addAll(rp->before);
            out.add(structureBlock("tr", Inline::Open, rp ? rp->open : QByteArray("<w:tr>")));
        }
        const CellPart *cp = static_cast<const CellPart *>(c->cell.app.get());
        if (cp) addAll(cp->before);
        out.add(structureBlock("tc", Inline::Open, cp ? cp->open : QByteArray("<w:tc>")));
    }
    m_open = now;
}

// What a table written from the story comes to as the file writer would write it, when the document has just been opened: a table is written as it was
// read for as long as its blocks come to that again (nothing in it changed).
void WriteDoc::settleTables()
{
    if (m_flow->tables.isEmpty()) return;
    // The blocks are not kept: each goes into the fingerprint of every table it is in (a table in a cell is in the table around it as well).
    class Fingerprints : public BlockSink {
    public:
        void add(Block &&block) override {
            for (Active &a : m_active) a.hash.add(block);
        }
        void tableOpened(TablePart *part) override { m_active.push_back({part, BlocksFingerprint()}); }
        void tableClosed(TablePart *) override {
            if (m_active.empty()) return;
            Active a = std::move(m_active.back());
            m_active.pop_back();
            if (a.part) a.part->fingerprint = a.hash.finish();
        }

    private:
        struct Active {
            TablePart *part;
            BlocksFingerprint hash;
        };
        std::vector<Active> m_active;
    } sink;
    exportInto(sink);
}

const TableLayer *WriteDoc::tableLayerOf(int cellKey) const
{
    const flow::CellRecord *rec = m_flow->tables.get(cellKey);
    const CellPart *part = rec ? static_cast<const CellPart *>(rec->cell.app.get()) : nullptr;
    return part ? part->layer.get() : nullptr;
}

} // namespace jp::write
