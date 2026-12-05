// What the tests of a worksheet edited in place share about the window's ribbon: while the visit is open the worksheet's tabs are the ribbon's tabs, and when it ends the window's own tabs are back as they were.
#pragma once

#include "app/pagesheetedit.h"
#include "app/ribbon.h"
#include "app/sheetvisitribbon.h"
#include "sheetedit/sheetcommands.h"

#include "pagesheethelpers.h"
#include "grid/gridview.h"
#include "sheet/cellref.h"

#include <QAction>
#include <QKeyEvent>
#include <QKeySequence>
#include <functional>
#include <QApplication>
#include <QMenu>
#include <QSet>
#include <QStringList>
#include <QTest>
#include <QToolButton>
#include <QWidget>

namespace sheetvisittabs {

// What shows of the ribbon, in words: the tabs that show (in order), the tab that is current, the collapsed state, and the tab count.
inline QString state(const jp::Ribbon *r)
{
    QStringList shown;
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabVisible(i) && r->tabContextGroup(i).isEmpty()) shown << r->tabName(i);   // (a tab for the page's selection comes and goes with the program's own)
    return QStringLiteral("shown=%1;current=%2;minimized=%3;count=%4").arg(shown.join(QLatin1Char(',')), r->current() ? r->current()->objectName() + QString::number(quintptr(r->current())) : QString(), r->isMinimized() ? QStringLiteral("1") : QStringLiteral("0")).arg(r->tabCount());
}

inline QString currentName(const jp::Ribbon *r)
{
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabPage(i) == r->current()) return r->tabName(i);
    return QString();
}

inline bool swapped(const jp::Ribbon *r)
{
    if (!r->tabsHeld()) return false;
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabVisible(i) != r->tabName(i).startsWith(QStringLiteral("sheetvisit:"))) return false;
    return true;
}

inline void collectActions(QWidget *root, QSet<QString> *ids)
{
    std::function<void(QMenu *)> menu = [&](QMenu *m) {
        for (QAction *a : m->actions()) {
            if (a->menu()) menu(a->menu());
            else if (!a->objectName().isEmpty()) ids->insert(a->objectName());
        }
    };
    for (QToolButton *b : root->findChildren<QToolButton *>()) {
        if (b->defaultAction() && !b->defaultAction()->objectName().isEmpty()) ids->insert(b->defaultAction()->objectName());
        if (b->menu()) menu(b->menu());
    }
}

// The button of a command in the shown tab (null when there is none).
inline QToolButton *buttonOf(jp::Ribbon *r, const QString &id)
{
    for (QToolButton *b : r->tab(QStringLiteral("sheetvisit:Home"))->findChildren<QToolButton *>())
        if (b->defaultAction() && b->defaultAction()->objectName() == id) return b;
    return nullptr;
}

// Lets what was asked to be deleted go (a visit's grid and the commands of its session).
inline void settle()
{
    for (int i = 0; i < 3; ++i) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

// ---- the checks each program runs with its own way of starting a visit

using Begin = std::function<jp::PageSheetEdit *()>;

// While the visit is open: only the worksheet's tabs show, the first is current, every command of the session is on them (and nothing else), no group or menu is empty, and every button is named.
inline void checkSwap(jp::Ribbon *r, jp::PageSheetEdit *visit)
{
    QVERIFY(visit && visit->isOpen());
    QVERIFY(swapped(r));
    QCOMPARE(currentName(r), QStringLiteral("sheetvisit:Home"));
    for (int i = 0; i < r->tabCount(); ++i)
        if (!r->tabName(i).startsWith(QStringLiteral("sheetvisit:"))) QVERIFY2(!r->tabPage(i)->isVisible(), qPrintable(r->tabName(i)));
    jp::RibbonTab *page = r->tab(QStringLiteral("sheetvisit:Home"));
    QVERIFY(page);
    const QStringList ids = visit->pane()->controller()->commands()->ids();
    QCOMPARE(ids.size(), 81);
    QSet<QString> placed;
    collectActions(page, &placed);
    for (const QString &id : QSet<QString>(placed)) {
        if (id.startsWith(QStringLiteral("ribbon."))) placed.remove(id);   // (the buttons that only open a menu)
    }
    QCOMPARE(placed, QSet<QString>(ids.begin(), ids.end()));
    const QStringList inFile = jp::SheetVisitRibbon::placedIds();
    QCOMPARE(QSet<QString>(inFile.begin(), inFile.end()), QSet<QString>(ids.begin(), ids.end()));
    QCOMPARE(page->groups().size(), 5);
    for (jp::RibbonGroup *g : page->groups()) QVERIFY2(!g->controls().isEmpty(), qPrintable(g->title()));
    for (QToolButton *b : page->findChildren<QToolButton *>())
        QVERIFY2(!b->accessibleName().isEmpty() || !b->text().isEmpty() || (b->defaultAction() && !b->defaultAction()->text().isEmpty()) || b->menu(), qPrintable(b->objectName()));
}

// A command of the tab, used with the mouse, works on the cells and leaves the visit open with the keyboard back in the grid (Clear, then Undo: the workbook of the tests keeps no formats).
inline void checkCommandsWork(jp::Ribbon *r, jp::PageSheetEdit *visit)
{
    QVERIFY(visit->isOpen());
    jp::crunch::SheetPane *pane = visit->pane();
    pagesheet::selectCell(pane, QStringLiteral("A1"));
    const QString was = pagesheet::shown(pane, QStringLiteral("A1"));
    QVERIFY(!was.isEmpty());
    QToolButton *clear = buttonOf(r, QStringLiteral("edit.clear"));
    QVERIFY2(clear, "the Clear button");
    QVERIFY(clear->isEnabled());
    QTest::mouseClick(clear, Qt::LeftButton);
    QVERIFY(visit->isOpen());   // (a click on the worksheet's own tab is a click in the visit)
    QCOMPARE(pagesheet::shown(pane, QStringLiteral("A1")), QString());
    QTRY_VERIFY(pane->view()->hasFocus());
    QToolButton *undo = buttonOf(r, QStringLiteral("edit.undo"));
    QVERIFY(undo);
    QTest::mouseClick(undo, Qt::LeftButton);
    QVERIFY(visit->isOpen());
    QCOMPARE(pagesheet::shown(pane, QStringLiteral("A1")), was);
}

// The keys of the window never reach the page behind the grid: a function key is the grid's, the file keys end the visit first, and Help, Alt, and F6 are the window's.
inline void checkKeys(jp::PageSheetEdit *visit)
{
    QWidget *view = visit->pane()->view();
    auto overridden = [&](int key, Qt::KeyboardModifiers mods) {
        QKeyEvent e(QEvent::ShortcutOverride, key, mods);
        e.ignore();
        QCoreApplication::sendEvent(view, &e);
        return e.isAccepted();
    };
    for (const int key : {Qt::Key_F2, Qt::Key_F3, Qt::Key_F5, Qt::Key_F7, Qt::Key_F9, Qt::Key_F11, Qt::Key_F12}) QVERIFY2(overridden(key, Qt::NoModifier), qPrintable(QString::number(key, 16)));
    QVERIFY(overridden(Qt::Key_B, Qt::ControlModifier));
    QVERIFY(overridden(Qt::Key_Delete, Qt::NoModifier));
    for (const int key : {Qt::Key_F1, Qt::Key_F6, Qt::Key_F10}) QVERIFY2(!overridden(key, Qt::NoModifier), qPrintable(QString::number(key, 16)));
    QVERIFY(!overridden(Qt::Key_F, Qt::AltModifier));
    QVERIFY(visit->isOpen());
    const QKeyCombination save = QKeySequence(QKeySequence::Save)[0];
    QVERIFY(!overridden(save.key(), save.keyboardModifiers()));   // (the window saves, and the visit has ended first)
    QVERIFY(!visit->isOpen());
}

// Every way a visit ends gives the window's tabs back exactly: the tabs that show, the one that is current, the collapsed state, and the count.
inline void checkEveryEndGivesTheTabsBack(jp::Ribbon *r, const Begin &begin, const std::function<void()> &clickOutside)
{
    r->showTab(r->tabPage(1));
    begin()->endNow();   // (the program settles what it shows for the page's own selection)
    r->showTab(r->tabPage(1));
    for (const bool minimized : {false, true}) {
        r->setMinimized(minimized);
        const QString before = state(r);
        const int ways = 4;
        for (int way = 0; way < ways; ++way) {
            jp::PageSheetEdit *visit = begin();
            QVERIFY2(visit && visit->isOpen(), qPrintable(QString::number(way)));
            QVERIFY(swapped(r));
            QCOMPARE(r->isMinimized(), minimized);
            if (way == 0) QTest::keyClick(visit->pane()->view(), Qt::Key_Escape);
            else if (way == 1) clickOutside();
            else if (way == 2) visit->end();
            else visit->endNow();
            QTRY_VERIFY2(!visit->isOpen(), qPrintable(QString::number(way)));
            QVERIFY2(!r->tabsHeld(), qPrintable(QString::number(way)));
            QCOMPARE(state(r), before);
            for (int i = 0; i < r->tabCount(); ++i) QVERIFY(!r->tabName(i).startsWith(QStringLiteral("sheetvisit:")));
        }
    }
    r->setMinimized(false);
}

// The context tabs the program shows during a visit wait behind the worksheet's tabs and show when it ends (a program says what it wants, and the ribbon keeps it).
inline void checkWhatTheProgramAsksForWaits(jp::Ribbon *r, const Begin &begin)
{
    QString group;
    for (int i = 0; i < r->tabCount() && group.isEmpty(); ++i)
        if (!r->tabContextGroup(i).isEmpty() && !r->tabVisible(i)) group = r->tabContextGroup(i);
    QVERIFY(!group.isEmpty());
    jp::PageSheetEdit *visit = begin();
    QVERIFY(visit && visit->isOpen());
    r->setContextVisible(group, true, true);
    QVERIFY(swapped(r));
    QCOMPARE(currentName(r), QStringLiteral("sheetvisit:Home"));
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabContextGroup(i) == group) QVERIFY(!r->tabVisible(i));
    visit->endNow();
    QVERIFY(!r->tabsHeld());
    QVERIFY(!currentName(r).startsWith(QStringLiteral("sheetvisit:")));
    r->setContextVisible(group, false);
}

// Nothing is left by many visits: after one (which makes what is made once), fifty more leave the same number of objects in the window and the same number of actions.
inline void checkNothingLeaks(QWidget *window, jp::Ribbon *r, const Begin &begin)
{
    auto count = [&] {
        settle();
        return window->findChildren<QObject *>().size() * 1000 + window->findChildren<QAction *>().size();
    };
    // (what a program makes on its first visits and keeps: visits are made until two in a row leave the same count)
    int before = -1;
    for (int warm = 0; warm < 12; ++warm) {
        jp::PageSheetEdit *first = begin();
        QVERIFY(first);
        first->endNow();
        const int now = count();
        if (now == before) break;
        before = now;
    }
    for (int i = 0; i < 50; ++i) {
        jp::PageSheetEdit *visit = begin();
        QVERIFY(visit && visit->isOpen());
        QVERIFY(swapped(r));
        visit->endNow();
    }
    QVERIFY2(count() <= before, qPrintable(QStringLiteral("%1 after, %2 before").arg(count()).arg(before)));   // (something the program frees late may make it fewer, never more)
}

} // namespace sheetvisittabs
