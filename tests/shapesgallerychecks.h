#pragma once
// For every app's test of the Shapes gallery on its ribbon (the popup is libs/shell/app/widgets.cpp's galleryPopup; JeffWrite, JeffDeck, and JeffPub each fill it with their own
// shapes): opened as the ribbon opens it, with the app's own look, and checked the same way in each app.
#include "app/theme.h"
#include "app/widgets.h"
#include "withdialog.h"

#include <QApplication>
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QPointer>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QtTest>

namespace shapesgallery {

// Opens the gallery of the window's "Shapes" button and checks it: one title for each category of the button's shapes, in their order (`mustHave` among them), every shape in a list,
// no list clipped at the side, and, when the content is taller than the room, the bar shown and the last row reachable. With JO_SHOT_DIR set it takes the picture `shotName`.
// The window is laid out at the given size; the look is the app's own (its style sheet changes how a list lays its pictures out) and is put back after.
inline void checkTheShapesGallery(QWidget *window, const QString &mustHave = QString(), const QString &shotName = QString())
{
    jp::applyUiTheme(1);
    struct Reset {
        ~Reset() { jp::applyUiTheme(0); }
    } reset;
    window->resize(1600, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    jp::GalleryButton *button = nullptr;
    for (jp::GalleryButton *b : window->findChildren<jp::GalleryButton *>())
        if (b->text() == QStringLiteral("Shapes")) button = b;
    QVERIFY(button);
    QStringList categories;
    const QVector<jp::GalleryItem> items = button->items();
    for (const jp::GalleryItem &g : items)
        if (!g.group.isEmpty() && !categories.contains(g.group)) categories << g.group;
    QVERIFY(!items.isEmpty());
    button->showMenu();
    QFrame *pop = nullptr;
    QTRY_VERIFY((pop = qobject_cast<QFrame *>(QApplication::activePopupWidget())) != nullptr);
    const QPointer<QFrame> keep = pop;
    const auto closePopup = qScopeGuard([&] {
        if (keep) keep->close();
    });
    QVERIFY(QTest::qWaitForWindowExposed(pop));
    // Every category of the shapes is in the popup once, in order.
    QMap<int, QString> byY;
    for (const QLabel *l : pop->findChildren<QLabel *>()) byY.insert(l->mapTo(pop, QPoint(0, 0)).y(), l->text());
    QCOMPARE(byY.values(), categories);
    if (!mustHave.isEmpty()) QVERIFY2(categories.contains(mustHave), qPrintable(categories.join(QLatin1Char(','))));
    // When the content is taller than the room, the bar is shown and the last row can be scrolled into view.
    auto *scroll = pop->findChild<QScrollArea *>();
    QVERIFY(scroll);
    const bool tall = scroll->widget()->height() > scroll->viewport()->height();
    QTRY_COMPARE(scroll->verticalScrollBar()->isVisible(), tall);   // (the area shows its bar a moment after it is laid out)
    const QList<QListWidget *> lists = pop->findChildren<QListWidget *>();
    QVERIFY(!lists.isEmpty());
    int total = 0;
    for (QListWidget *list : lists) {
        total += list->count();
        QVERIFY2(list->geometry().right() < scroll->viewport()->width(), "a list is clipped by the scroll area at the right");
        const QRect view = list->viewport()->rect();
        for (int i = 0; i < list->count(); ++i) {
            const QRect r = list->visualItemRect(list->item(i));
            QVERIFY2(view.contains(r), qPrintable(QStringLiteral("item %1 of a list is at %2,%3 %4x%5 outside its viewport %6x%7").arg(i).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()).arg(view.width()).arg(view.height())));
        }
    }
    QCOMPARE(total, int(items.size()));
    QListWidget *last = lists.last();
    scroll->ensureWidgetVisible(last->viewport(), 0, 0);
    const QRect lastRow = last->visualItemRect(last->item(last->count() - 1));
    const QRect inArea(last->viewport()->mapTo(scroll->viewport(), lastRow.topLeft()), lastRow.size());
    QVERIFY2(scroll->viewport()->rect().contains(inArea), qPrintable(QStringLiteral("last row at %1,%2 of a viewport %3x%4 (content %5, bar %6)").arg(inArea.x()).arg(inArea.y()).arg(scroll->viewport()->width()).arg(scroll->viewport()->height()).arg(scroll->widget()->height()).arg(scroll->verticalScrollBar()->isVisible())));
    scroll->verticalScrollBar()->setValue(0);
    if (!shotName.isEmpty()) shotOf(pop, shotName);
}

} // namespace shapesgallery
