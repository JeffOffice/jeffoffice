#include "core/cellspicture.h"
#include "core/pictureops.h"
#include <QAbstractTextDocumentLayout>
#include <QPainter>
#include <QTextDocument>
#include <algorithm>
#include <cmath>

namespace jp::write {

namespace {

// A page's pictures and stylesheets are never fetched: nothing is read from a file or the network while the cells are drawn.
class NoFetchDocument : public QTextDocument
{
protected:
    QVariant loadResource(int, const QUrl &) override { return QVariant(); }
};

QString htmlOfCells(const office::wml::ClipTable &cells)
{
    QString html = QStringLiteral("<html><body><table border=\"1\" cellspacing=\"0\" cellpadding=\"4\" style=\"border-collapse:collapse\">");
    for (const QStringList &row : cells.rows) {
        html += QStringLiteral("<tr>");
        for (const QString &cell : row) html += QStringLiteral("<td>") + cell.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")) + QStringLiteral("</td>");
        html += QStringLiteral("</tr>");
    }
    return html + QStringLiteral("</table></body></html>");
}

} // namespace

QImage cellsPicture(const QString &html, const office::wml::ClipTable &cells, bool *shrunk)
{
    if (shrunk) *shrunk = false;
    if (cells.rows.isEmpty()) return QImage();
    NoFetchDocument doc;
    doc.setDocumentMargin(4);
    // (A copy cut at the limits of a paste has only some of its cells in `cells`: it is drawn from them, as the paste of it is made.)
    if (!html.isEmpty() && !cells.truncated) doc.setHtml(html);
    else doc.setHtml(htmlOfCells(cells));
    if (doc.isEmpty()) return QImage();
    doc.setTextWidth(kMostPictureSide);
    const double wide = std::ceil(doc.idealWidth());
    doc.setTextWidth(std::max(1.0, wide));
    const QSizeF size = doc.size();
    if (size.width() < 1 || size.height() < 1) return QImage();
    double scale = std::min({1.0, double(kMostPictureSide) / size.width(), double(kMostPictureSide) / size.height(), std::sqrt(double(kMostCellsPicturePixels) / (size.width() * size.height()))});
    QSize pixels(std::max(1, int(std::floor(size.width() * scale))), std::max(1, int(std::floor(size.height() * scale))));
    while (qint64(pixels.width()) * pixels.height() > kMostCellsPicturePixels) pixels = QSize(std::max(1, pixels.width() - 1), std::max(1, pixels.height() - 1));
    if (shrunk) *shrunk = scale < 1.0;
    QImage image(pixels, QImage::Format_ARGB32);
    if (image.isNull()) return QImage();
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.scale(scale, scale);
    doc.drawContents(&p);
    return image;
}

} // namespace jp::write
