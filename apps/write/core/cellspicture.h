#pragma once

#include "wml/wmlhtmlread.h"
#include <QImage>
#include <QString>

namespace jp::write {

// The most pixels a picture of copied cells has (a quarter of what the picture insert path (kMostPicturePixels) takes: a 500-row, 63-column copy at its cell limits is about 10 times what real
// copies are, which fit well inside this). A range that would be larger is drawn smaller, whole, so the picture is never cut and never larger than this or kMostPictureSide on a side.
constexpr qint64 kMostCellsPicturePixels = 16000000;

// The cells as a picture, drawn with the toolkit's own table layout: from the page's HTML when there is one that is whole (the look it gave each cell: fills, borders, fonts, and the words as they
// were shown), else from the cells' words with a thin line round each cell. Nothing outside the page is read. Null when there is nothing to draw; `shrunk` is set when the range was drawn smaller
// to stay inside the limit above.
QImage cellsPicture(const QString &html, const office::wml::ClipTable &cells, bool *shrunk = nullptr);

} // namespace jp::write
