#pragma once
// A gallery of the ribbon whose tiles are drawn in the document's colors: its row of tiles follows a change of them (each app's test of its own galleries).
#include "app/ribbon.h"
#include "app/widgets.h"

#include <QImage>
#include <QListWidget>
#include <QtTest>
#include <functional>

namespace gallerytiles {

inline QVector<QImage> imagesOf(const QVector<QIcon> &icons)
{
    QVector<QImage> out;
    for (const QIcon &i : icons) out << i.pixmap(QSize(40, 28)).toImage();
    return out;
}

// The tiles as the row shows them, and as they are drawn now.
inline QVector<QImage> shown(jp::Gallery *g)
{
    QVector<QIcon> icons;
    auto *list = g->findChild<QListWidget *>();
    for (int i = 0; list && i < list->count(); ++i) icons << list->item(i)->icon();
    return imagesOf(icons);
}
inline QVector<QImage> fresh(jp::Gallery *g)
{
    QVector<QIcon> icons;
    for (const jp::GalleryItem &i : g->items()) icons << i.icon;
    return imagesOf(icons);
}

// What is wrong, or nothing. `change` gives the document other colors and `undo` takes that back; both leave the object selected whose tab the gallery is on.
inline QString follows(jp::Ribbon *ribbon, jp::Gallery *g, const std::function<void()> &change, const std::function<void()> &undo)
{
    if (!g) return QStringLiteral("no gallery");
    jp::RibbonTab *tab = nullptr;
    for (QWidget *p = g->parentWidget(); p && !tab; p = p->parentWidget()) tab = qobject_cast<jp::RibbonTab *>(p);
    if (!tab) return QStringLiteral("the gallery is on no tab");
    ribbon->showTab(tab);
    // (a group that does not fit is folded into a button, and how wide the groups are depends on the computer's fonts: the window is made as wide as the gallery needs)
    QWidget *const window = g->window();
    for (int width = window->width(); !g->isVisible() && width < 8000; width += 200) {
        window->resize(width, window->height());
        QCoreApplication::processEvents();
        tab->settle();
    }
    if (!QTest::qWaitFor([&] { return g->isVisible(); })) return QStringLiteral("the gallery does not come into view");
    const QVector<QImage> before = fresh(g);
    if (before.isEmpty() || !QTest::qWaitFor([&] { return shown(g) == before; })) return QStringLiteral("the row is not the tiles at the start");
    change();
    const QVector<QImage> after = fresh(g);
    if (after == before) return QStringLiteral("the tiles are not drawn in the colors that changed");
    if (!g->isVisible()) return QStringLiteral("the gallery left the view with the change");
    if (!QTest::qWaitFor([&] { return shown(g) == after; })) return QStringLiteral("in view, the row keeps the old colors");
    undo();
    if (!QTest::qWaitFor([&] { return shown(g) == before; })) return QStringLiteral("in view, the row keeps the colors that were undone");
    ribbon->showTab(ribbon->tab(QStringLiteral("Insert")));
    if (!QTest::qWaitFor([&] { return !g->isVisible(); })) return QStringLiteral("the gallery stays in view");
    change();
    ribbon->showTab(tab);
    if (!QTest::qWaitFor([&] { return g->isVisible() && shown(g) == after; })) return QStringLiteral("changed from another tab, the row keeps the old colors");
    return QString();
}

} // namespace gallerytiles
