#include "sheet/rangebook.h"

#include "office/package.h"
#include "sheet/blankbook.h"
#include "sheet/sheetreader.h"
#include "sheet/xlsxsave.h"

#include <QCoreApplication>
#include <QHash>

#include <algorithm>

namespace jp::office::sheet {

namespace {

constexpr int kFirstCustomFormat = 164;

// The place of `item` in `list`, adding it (to `added` too) when it is not there.
template <typename T>
quint32 placeIn(QVector<T> &list, QVector<T> &added, const T &item)
{
    const int at = int(list.indexOf(item));
    if (at >= 0) return quint32(at);
    list.push_back(item);
    added.push_back(item);
    return quint32(list.size() - 1);
}

} // namespace

QByteArray rangeBookBytes(const RangeBook &book, QString *why)
{
    auto fail = [&](const QString &words) {
        if (why) *why = words;
        return QByteArray();
    };
    if (qint64(book.cells.size()) > kMostRangeCells) return fail(QCoreApplication::translate("jp::office::sheet::RangeBook", "That is more cells than a worksheet on a page holds."));
    Package package;
    if (!package.readLazy(blankWorkbookBytes())) return fail(QCoreApplication::translate("jp::office::sheet::RangeBook", "The worksheet could not be made."));
    Workbook blank;
    Limits limits;
    if (!blank.open(package, nullptr, limits)) return fail(QCoreApplication::translate("jp::office::sheet::RangeBook", "The worksheet could not be made."));
    SaveChanges changes;
    changes.activeTab = blank.info().activeTab;
    changes.sharedStringsBefore = blank.sharedStringsInFile();
    changes.cellFormatsBefore = blank.cellFormatsInFile();
    changes.fontsBefore = blank.fontsInFile();
    changes.fillsBefore = blank.fillsInFile();
    changes.bordersBefore = blank.bordersInFile();
    QVector<FontSpec> fonts = blank.styles().fonts;
    QVector<FillSpec> fills = blank.styles().fills;
    QVector<BorderSpec> borders = blank.styles().borders;
    QVector<CellFormat> formats = blank.styles().formats;
    QHash<QString, int> numberIds;
    {
        // (what the frame shows: from A1 over every column and row the range has, as the sizes and the cells say)
        quint32 columns = quint32(book.columnWidths.size()), rows = quint32(book.rowHeights.size());
        for (const RangeCell &c : book.cells) {
            columns = std::max<quint32>(columns, quint32(c.col) + 1);
            rows = std::max<quint32>(rows, c.row + 1);
        }
        changes.oleSizeRef = visibleAreaRef(columns, rows);
    }
    SheetChanges &sheet = changes.sheets[0];
    std::vector<const RangeCell *> order;
    order.reserve(book.cells.size());
    for (const RangeCell &c : book.cells) order.push_back(&c);
    std::sort(order.begin(), order.end(), [](const RangeCell *a, const RangeCell *b) { return a->row != b->row ? a->row < b->row : a->col < b->col; });
    for (const RangeCell *c : order) {
        SavedCell out;
        out.row = c->row;
        out.col = c->col;
        out.value.kind = c->kind == RangeCell::Kind::Number ? SavedValue::Kind::Number : c->kind == RangeCell::Kind::Bool ? SavedValue::Kind::Bool : SavedValue::Kind::Text;
        out.value.number = c->number;
        out.value.text = c->text;
        if (c->styled) {
            CellFormat f = c->format;
            f.xfId = 0;
            f.font = placeIn(fonts, changes.newFonts, c->font);
            f.fill = placeIn(fills, changes.newFills, c->fill);
            f.border = placeIn(borders, changes.newBorders, c->border);
            f.numFmtId = 0;
            if (!c->numberFormat.isEmpty() && c->numberFormat != QLatin1String("General")) {
                auto found = numberIds.constFind(c->numberFormat);
                if (found == numberIds.cend()) {
                    const int id = kFirstCustomFormat + int(numberIds.size());
                    changes.newNumberFormats.push_back({id, c->numberFormat});
                    found = numberIds.insert(c->numberFormat, id);
                }
                f.numFmtId = found.value();
            }
            const int at = int(formats.indexOf(f));
            if (at >= 0) {
                out.style = quint32(at);
            } else {
                SaveChanges::CellFormatAdded added;
                added.base = 0;
                added.numFmtId = f.numFmtId;
                added.full = true;
                added.format = f;
                changes.newCellFormats.push_back(added);
                formats.push_back(f);
                out.style = quint32(formats.size() - 1);
            }
        }
        sheet.cells.push_back(out);
    }
    // the widths of the columns and the heights of the rows that are not the usual
    for (int i = 0; i < int(book.columnWidths.size()); ++i) {
        if (book.columnWidths[i] < 0) continue;
        ColumnSpan span;
        span.first = span.last = quint32(i);
        span.width = book.columnWidths[i];
        span.customWidth = true;
        sheet.columns.push_back(span);
    }
    sheet.replaceColumns = !sheet.columns.empty();
    for (int i = 0; i < int(book.rowHeights.size()); ++i) {
        if (book.rowHeights[i] < 0) continue;
        RowProps row;
        row.row = quint32(i);
        row.height = book.rowHeights[i];
        row.customHeight = true;
        sheet.rows.push_back(row);
    }
    if (!book.merges.empty()) {
        sheet.replaceMerges = true;
        sheet.merges = book.merges;
    }
    QByteArray saved;
    QString problem;
    if (!saveXlsx(blank, changes, &saved, &problem) || saved.isEmpty()) return fail(problem.isEmpty() ? QCoreApplication::translate("jp::office::sheet::RangeBook", "The worksheet could not be made.") : problem);
    return saved;
}

} // namespace jp::office::sheet
