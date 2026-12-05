#include "sheetedit/sheetpicture.h"

#include <QCoreApplication>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace jp::crunch {

namespace {

SheetPictureResult refused(const QString &why)
{
    SheetPictureResult out;
    out.refusal = why;
    return out;
}

} // namespace

SheetPictureResult paintSheetPicture(const LoadedBook &book, const SheetPictureRequest &request)
{
    using namespace jp::grid;
    if (request.size.width() < 1 || request.size.height() < 1 || request.ratio < 1 || request.ratio > 8
        || std::ceil(request.size.width() * request.ratio) > kSheetPictureMaxSide || std::ceil(request.size.height() * request.ratio) > kSheetPictureMaxSide)
        return refused(QCoreApplication::translate("jp::SheetPicture", "This picture's size can't be drawn."));
    if (!book.book || !book.calc) return refused(QCoreApplication::translate("jp::SheetPicture", "This is not a workbook that can be read."));
    const int sheet = request.sheet >= 0 ? request.sheet : firstSheetToShow(book.book->info());
    if (sheet < 0 || sheet >= int(book.book->info().sheets.size()) || size_t(sheet) >= book.geometry.size() || !book.geometry[size_t(sheet)])
        return refused(QCoreApplication::translate("jp::SheetPicture", "The workbook has no worksheet to show."));

    GridData data;
    data.styles = &book.book->styles();
    data.strings = &book.book->sharedStrings();
    data.dateSystem = book.book->info().dateSystem;
    data.sheetIndex = sheet;
    data.sheet = &book.calc->sheet(sheet);
    data.calc = book.calc.get();
    data.geometry = book.geometry[size_t(sheet)];
    GridSheet grid;
    grid.setData(data);
    grid.setShowZeros(data.sheet->view.showZeros);
    GridLayout &layout = grid.layout();

    GridRange range = request.range;
    const jp::office::sheet::CellRange &named = book.book->info().visibleArea;
    const bool fromFile = request.visibleArea && named.valid;
    if (fromFile) {
        // (the cells the workbook names, and no others: cells kept out of sight stay out of the picture)
        range.row1 = range.col1 = 0;
        range.row2 = named.row2;
        range.col2 = named.col2;
    } else if (request.wholeSheetRange) {
        range.row1 = range.col1 = 0;
        quint32 rows = 0, cols = 0;
        grid.usedExtent(&rows, &cols);
        range.row2 = std::max<qint64>(rows, 1) - 1;
        range.col2 = std::max<qint64>(cols, 1) - 1;
    }
    range.row1 = std::clamp<qint64>(range.row1, 0, layout.rows.count() - 1);
    range.col1 = std::clamp<qint64>(range.col1, 0, layout.cols.count() - 1);
    range.row2 = std::clamp<qint64>(range.row2, range.row1, layout.rows.count() - 1);
    range.col2 = std::clamp<qint64>(range.col2, range.col1, layout.cols.count() - 1);

    const int headerW = request.headers ? 40 : 0, headerH = request.headers ? 20 : 0;
    const double unitsW = double(layout.cols.position(range.col2 + 1) - layout.cols.position(range.col1));
    const double unitsH = double(layout.rows.position(range.row2 + 1) - layout.rows.position(range.row1));
    const double roomW = std::max(1, request.size.width() - headerW), roomH = std::max(1, request.size.height() - headerH);
    const double fit = std::min(roomW / std::max(unitsW, 1.0), roomH / std::max(unitsH, 1.0));
    layout.setFrozen(0, 0);
    layout.setSplit(0, 0);
    // (never larger than natural size, but for cells the workbook names: they fill the frame, stretched when the frame's shape is not the range's, at the zoom that fits their width, as the grid of a visit has)
    const bool stretch = fromFile && !request.headers;
    layout.setZoom(std::clamp(stretch ? roomW / std::max(unitsW, 1.0) : fromFile ? fit : std::min(fit, 1.0), GridLayout::kMinZoom, GridLayout::kMaxZoom));
    layout.setHeaders(request.headers, headerW, headerH);
    layout.setViewport(request.size);
    layout.setScroll(layout.cols.position(range.col1), layout.rows.position(range.row1));
    QSize rangeSize = request.size;
    if (stretch) {
        // (the viewport is exactly the range's cells, so no cell of the next row or column is in it; the painter's transform stretches them to the picture)
        const QRect natural = layout.rangeRect(range.row1, range.col1, range.row2, range.col2);
        rangeSize = QSize(std::max(1, natural.width()), std::max(1, natural.height()));
        layout.setViewport(rangeSize);
        layout.setScroll(layout.cols.position(range.col1), layout.rows.position(range.row1));
    }

    SheetPictureResult out;
    out.image = QImage((QSizeF(request.size) * request.ratio).toSize(), QImage::Format_ARGB32_Premultiplied);
    if (out.image.isNull()) return refused(QCoreApplication::translate("jp::SheetPicture", "This picture's size can't be drawn."));
    out.image.setDevicePixelRatio(request.ratio);
    out.image.fill(Qt::white);

    PaintOptions options;
    options.gridlines = data.sheet->view.showGridLines;
    options.headers = request.headers;
    options.backdrop = Qt::white;
    GridPainter painter(&grid);
    QPainter p(&out.image);
    p.setRenderHint(QPainter::TextAntialiasing);
    const QRect view(QPoint(0, 0), rangeSize);
    if (stretch) p.scale(double(request.size.width()) / rangeSize.width(), double(request.size.height()) / rangeSize.height());
    QRect shown = layout.rangeRect(range.row1, range.col1, range.row2, range.col2).intersected(view);
    // (a sheet that is smaller than the frame is drawn at its natural size from the top left, and the rest of the frame shows the sheet's own empty cells)
    if (request.headers || request.wholeSheetRange || fromFile) shown = view;
    p.setClipRect(shown);
    painter.paint(&p, shown, options);
    p.end();
    out.stats = painter.stats();
    out.zoom = layout.zoom();
    // (what shows: the rows and columns the picture has room for, from the range's first)
    out.drawn = range;
    const PaneView body = layout.pane(Pane::Body);
    if (!body.isEmpty()) {
        out.drawn.row2 = std::min(range.row2, body.lastRow);
        out.drawn.col2 = std::min(range.col2, body.lastCol);
    }
    if (request.visibleArea) {
        out.visibleFromFile = fromFile;
        out.visible = range;
        if (!fromFile && !body.isEmpty()) {
            // (the cells that fit whole in the picture: the last row and column are taken off when they are cut)
            const double zoom = layout.zoom();
            qint64 lastRow = body.lastRow, lastCol = body.lastCol;
            const double toRow = double(layout.rows.position(lastRow + 1) - layout.rows.position(range.row1)) * zoom;
            const double toCol = double(layout.cols.position(lastCol + 1) - layout.cols.position(range.col1)) * zoom;
            if (toRow > roomH + 0.5 && lastRow > range.row1) --lastRow;
            if (toCol > roomW + 0.5 && lastCol > range.col1) --lastCol;
            out.visible.row2 = std::max(lastRow, range.row1);
            out.visible.col2 = std::max(lastCol, range.col1);
        }
        out.visible.row2 = std::min<qint64>(out.visible.row2, jp::office::sheet::kMostVisibleRows - 1);
        out.visible.col2 = std::min<qint64>(out.visible.col2, jp::office::sheet::kMostVisibleColumns - 1);
    }
    return out;
}

QSize visibleAreaPixels(const QByteArray &bytes)
{
    using namespace jp::grid;
    WorkbookLoader loader;
    if (!loader.setInThread(true)) return QSize();
    bool finished = false, ok = false;
    QObject::connect(&loader, &WorkbookLoader::finished, &loader, [&](bool good, const QString &) {
        finished = true;
        ok = good;
    });
    QString why;
    if (!loader.startBytes(bytes, &why) || !finished || !ok) return QSize();
    const std::shared_ptr<LoadedBook> book = loader.result();
    if (!book || !book->book || !book->calc) return QSize();
    const jp::office::sheet::CellRange &named = book->book->info().visibleArea;
    const int sheet = firstSheetToShow(book->book->info());
    if (!named.valid || sheet < 0 || sheet >= int(book->book->info().sheets.size()) || size_t(sheet) >= book->geometry.size() || !book->geometry[size_t(sheet)]) return QSize();
    GridData data;
    data.styles = &book->book->styles();
    data.strings = &book->book->sharedStrings();
    data.dateSystem = book->book->info().dateSystem;
    data.sheetIndex = sheet;
    data.sheet = &book->calc->sheet(sheet);
    data.calc = book->calc.get();
    data.geometry = book->geometry[size_t(sheet)];
    GridSheet grid;
    grid.setData(data);
    const GridLayout &layout = grid.layout();
    if (named.row2 >= layout.rows.count() || named.col2 >= layout.cols.count()) return QSize();
    return QSize(int(layout.cols.position(named.col2 + 1) - layout.cols.position(0)), int(layout.rows.position(named.row2 + 1) - layout.rows.position(0)));
}

SheetPictureResult paintSheetPicture(const QByteArray &bytes, const SheetPictureRequest &request)
{
    WorkbookLoader loader;
    if (!loader.setInThread(true)) return refused(QCoreApplication::translate("jp::SheetPicture", "This is not a workbook that can be read."));
    bool finished = false, ok = false;
    QString message;
    QObject::connect(&loader, &WorkbookLoader::finished, &loader, [&](bool good, const QString &why) {
        finished = true;
        ok = good;
        message = why;
    });
    QString why;
    if (!loader.startBytes(bytes, &why)) return refused(why.isEmpty() ? QCoreApplication::translate("jp::SheetPicture", "This is not a workbook that can be read.") : why);
    if (!finished || !ok) return refused(message.isEmpty() ? QCoreApplication::translate("jp::SheetPicture", "This is not a workbook that can be read.") : message);
    const std::shared_ptr<LoadedBook> book = loader.result();
    if (!book) return refused(QCoreApplication::translate("jp::SheetPicture", "This is not a workbook that can be read."));
    return paintSheetPicture(*book, request);
}

} // namespace jp::crunch
