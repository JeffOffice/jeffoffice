#pragma once
// A true picture of a worksheet: the cells of a range painted by the grid's own painter (the one the window and the printed page use) into an image of a given size, with the sheet's fonts, fills,
// borders, number formats, merged ranges, column widths, and row heights, and the values as they are worked out. For the stand-in a page shows in place of a worksheet that is not being edited.
// The workbook is opened in the in-thread mode (the small limits of loader.h), so a workbook the caps refuse is not drawn: the answer says why, and the caller shows its plain stand-in. The
// work is that of the cells that fit the picture: the range is drawn at the zoom that fits it (never above natural size, never below the grid's smallest; a sheet smaller than the picture is drawn at natural size and the rest of the picture shows the sheet's own empty cells), and the painter looks at no cell outside the picture.

#include "core/export.h"
#include "grid/painter.h"
#include "grid/selection.h"
#include "sheetedit/loader.h"

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

namespace jp::crunch {

struct SheetPictureRequest {
    QSize size;                     // the picture's size in device-independent pixels (the image has this many times `ratio` pixels each way)
    double ratio = 1;               // the device pixel ratio of the image
    bool wholeSheetRange = true;    // the range is the cells the sheet uses; else `range`
    jp::grid::GridRange range;      // (counted from 0)
    bool headers = false;           // the row numbers and column letters
    int sheet = -1;                 // the sheet's place in the workbook; -1 for the one the file says is shown
    // The cells the workbook says its frame shows (oleSize) are drawn, whole, filling the picture (at more or less than natural size), grown to take in the cells in use; a workbook that says none, or an
    // entry that is damaged, outside the grid, or larger than a frame's cells, is drawn as it always was.
    bool visibleArea = false;
};

struct SheetPictureResult {
    QImage image;                   // null when the workbook was refused or the request cannot be drawn
    QString refusal;                // the sentence for a refusal, else empty
    jp::grid::PaintStats stats;     // what the painter did
    jp::grid::GridRange drawn;      // the range the picture shows (the part that fits, when the range is larger than the zoom allows)
    double zoom = 1;                // the grid's zoom it was drawn at (1 is natural size): a grid that edits the same sheet in place is shown at this zoom, so that nothing moves
    jp::grid::GridRange visible;    // (with visibleArea) the cells the picture shows from A1: the workbook's, grown to the cells in use; else the cells that fit whole at the zoom the picture was drawn at
    bool visibleFromFile = false;   // (with visibleArea) the workbook said which cells
};

// The size, in pixels at natural size, of the cells a workbook's oleSize names on its shown sheet; an invalid size for a workbook that names none or cannot be read. A frame for it is this many pixels
// divided by the pixels to a point a page draws pictures at.
JO_COMMON_EXPORT QSize visibleAreaPixels(const QByteArray &bytes);
// From a workbook's bytes (a package of the XML form).
JO_COMMON_EXPORT SheetPictureResult paintSheetPicture(const QByteArray &bytes, const SheetPictureRequest &request);
// From a workbook already open with its calculation (a LoadedBook whose `finished` was told).
JO_COMMON_EXPORT SheetPictureResult paintSheetPicture(const LoadedBook &book, const SheetPictureRequest &request);

// The most pixels a side of a picture may have (a request above it is refused, so a hostile size cannot make a huge image).
constexpr int kSheetPictureMaxSide = 8192;

} // namespace jp::crunch
