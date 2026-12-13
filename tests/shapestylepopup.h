#pragma once
// The Shape Styles gallery's "Show all" grid, the same check in every app that has the gallery: six columns (a color each) and six full rows (a kind of look each), nothing cut off, no scroll bar, and
// every tile drawn. When `shotFile` is not empty the grid is also saved as a picture, for looking at.

#include "app/widgets.h"
#include "app/shapestyletools.h"

#include <QApplication>
#include <QImage>
#include <QListWidget>
#include <QScrollBar>
#include <QTest>
#include <QToolButton>

namespace shapestylepopup {

inline void checkShowAll(jp::Gallery *gallery, const QString &shotFile = QString())
{
    QToolButton *all = nullptr;
    for (QToolButton *b : gallery->findChildren<QToolButton *>())
        if (b->accessibleName() == QLatin1String("Show all")) all = b;
    QVERIFY(all);
    all->click();
    QWidget *popup = QApplication::activePopupWidget();
    QVERIFY(popup);
    auto *list = popup->findChild<QListWidget *>();
    QVERIFY(list);
    QCOMPARE(list->count(), jp::kShapeStyleRows * jp::kShapeStyleSlots);
    QVERIFY(!list->verticalScrollBar()->isVisible());
    const QImage grab = popup->grab().toImage();
    if (!shotFile.isEmpty()) grab.save(shotFile);
    const QRect first = list->visualItemRect(list->item(0));
    const int across = list->visualItemRect(list->item(1)).x() - first.x(), down = list->visualItemRect(list->item(jp::kShapeStyleSlots)).y() - first.y();
    QVERIFY(across >= first.width() && down >= first.height());
    for (int i = 0; i < list->count(); ++i) {
        const QRect r = list->visualItemRect(list->item(i));
        const QString what = QStringLiteral("tile %1 at %2,%3").arg(i).arg(r.x()).arg(r.y());
        QVERIFY2(list->viewport()->rect().contains(r), qPrintable(what));
        QVERIFY2(r.y() == first.y() + (i / jp::kShapeStyleSlots) * down && r.x() == first.x() + (i % jp::kShapeStyleSlots) * across, qPrintable(what));
        // The tile is drawn: its middle is not the grid's own background.
        const QPoint middle = list->viewport()->mapTo(popup, r.center());
        int drawn = 0;
        for (int dy = -8; dy <= 8; ++dy)
            for (int dx = -12; dx <= 12; ++dx) drawn += grab.pixel(middle.x() + dx, middle.y() + dy) != grab.pixel(first.x() + 1, first.y() + 1) ? 1 : 0;
        QVERIFY2(drawn > 20, qPrintable(what));
    }
    popup->close();
    QCoreApplication::processEvents();
}

} // namespace shapestylepopup
