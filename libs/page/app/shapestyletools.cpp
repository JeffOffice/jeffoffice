#include "app/shapestyletools.h"

#include "core/presets.h"

#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>

namespace jp {

QString shapeStyleName(int row, int slot)
{
    // (what each row of looks shows: a pale fill with a thin outline, a solid fill with a darker thin outline, a solid fill with a shadow and no outline, an outline alone, a fill that
    // goes from light to dark, and a white fill with a thick double outline)
    static const char *const kinds[kShapeStyleRows] = {QT_TRANSLATE_NOOP("jp::ShapeStyles", "Light Fill"), QT_TRANSLATE_NOOP("jp::ShapeStyles", "Solid Fill"),
                                                      QT_TRANSLATE_NOOP("jp::ShapeStyles", "Solid Fill With Shadow"), QT_TRANSLATE_NOOP("jp::ShapeStyles", "Outline Only"),
                                                      QT_TRANSLATE_NOOP("jp::ShapeStyles", "Gradient Fill"), QT_TRANSLATE_NOOP("jp::ShapeStyles", "Double Outline")};
    if (row < 0 || row >= kShapeStyleRows) return QString();
    return QCoreApplication::translate("jp::ShapeStyles", "%1, %2").arg(QCoreApplication::translate("jp::ShapeStyles", kinds[row]), slotName(slot));
}

bool shapeStyleFromId(const QString &id, int *row, int *slot)
{
    bool okRow = false, okSlot = false;
    const int r = id.section('.', 0, 0).toInt(&okRow), s = id.section('.', 1).toInt(&okSlot);
    if (!okRow || !okSlot || r < 0 || r >= kShapeStyleRows || s < 0 || s >= kShapeStyleSlots) return false;
    *row = r;
    *slot = s;
    return true;
}

QPixmap shapeStylePixmap(int row, int slot, const ColorScheme &scheme, const QSize &tile)
{
    QPixmap pm(tile);
    pm.fill(Qt::transparent);
    Fill f;
    Stroke s;
    Effects fx;
    shapeStylePreset(row, slot, &f, &s, &fx);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF b = QRectF(QPointF(0, 0), QSizeF(tile)).adjusted(4, 4, -5, -5);
    QPainterPath path;
    path.addRoundedRect(b, 3, 3);
    if (fx.shadow.on) {
        QColor c = fx.shadow.color.resolve(scheme);
        c.setAlphaF(1.0 - fx.shadow.transparency);
        p.fillPath(path.translated(2, 2), c);
    }
    p.fillPath(path, f.brush(b, scheme));
    if (!s.isNone()) p.strokePath(path, s.pen(scheme));
    return pm;
}

QVector<GalleryItem> shapeStyleItems(const ColorScheme &scheme, const QSize &tile)
{
    QVector<GalleryItem> v;
    for (int row = 0; row < kShapeStyleRows; ++row)
        for (int slot = 0; slot < kShapeStyleSlots; ++slot)
            v << GalleryItem{QStringLiteral("%1.%2").arg(row).arg(slot), shapeStyleName(row, slot), QIcon(shapeStylePixmap(row, slot, scheme, tile)), QString()};
    return v;
}

Gallery *makeShapeStyleGallery(const std::function<ColorScheme()> &colors, const std::function<void(int, int)> &apply)
{
    auto *gal = new Gallery(QSize(40, 28), 6);
    gal->setMoreColumns(kShapeStyleSlots);   // (Show all: a row for each kind of look, a column for each color)
    gal->setTitle(QCoreApplication::translate("jp::ShapeStyles", "Shape Styles"));
    gal->setObjectName(QStringLiteral("shapeStyles"));
    gal->setItemsProvider([colors] { return shapeStyleItems(colors()); });
    QObject::connect(gal, &Gallery::activated, gal, [apply](const QString &id) {
        int row = 0, slot = 0;
        if (shapeStyleFromId(id, &row, &slot)) apply(row, slot);
    });
    return gal;
}

} // namespace jp
