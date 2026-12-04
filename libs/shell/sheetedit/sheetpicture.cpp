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
    if (request.wholeSheetRange) {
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
    layout.setZoom(std::clamp(std::min(fit, 1.0), GridLayout::kMinZoom, GridLayout::kMaxZoom));   // (never larger than natural size)
    layout.setHeaders(request.headers, headerW, headerH);
    layout.setViewport(request.size);
    layout.setScroll(layout.cols.position(range.col1), layout.rows.position(range.row1));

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
    const QRect view(QPoint(0, 0), request.size);
    QRect shown = layout.rangeRect(range.row1, range.col1, range.row2, range.col2).intersected(view);
    // (a sheet that is smaller than the frame is drawn at its natural size from the top left, and the rest of the frame shows the sheet's own empty cells)
    if (request.headers || request.wholeSheetRange) shown = view;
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
    return out;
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
