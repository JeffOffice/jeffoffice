#pragma once
// Side panes in one dock column of an app window (the same rule for every app): they share the column, so the window stays on the screen and Help has room to read.
#include <QAction>
#include <QDockWidget>
#include <QGuiApplication>
#include <QMainWindow>
#include <QScreen>
#include <QStringList>
#include <QTest>

namespace dockpanechecks {

inline QDockWidget *dockNamed(QMainWindow &w, const char *name) { return w.findChild<QDockWidget *>(QString::fromLatin1(name)); }

// The window is maximized, `panes` (action names) are opened one after the other, then Help: the window stays inside the screen's available area (and keeps its maximized state), and
// Help is at least half as tall as the central area.
template <class Window, class ActFn>
void openPanesThenHelp(Window &w, const QStringList &panes, ActFn act)
{
    w.showMaximized();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const QRect avail = w.screen()->availableGeometry();
    QTRY_VERIFY(w.isMaximized());
    QStringList all = panes;
    all << QStringLiteral("help.show");
    for (const QString &name : all) {
        QAction *a = act(name);
        QVERIFY2(a, qPrintable(name));
        if (a->isCheckable() && a->isChecked()) a->setChecked(false);
        a->trigger();
        QCoreApplication::processEvents();
        QTRY_VERIFY2(avail.contains(w.frameGeometry()), qPrintable(QStringLiteral("after %1: %2,%3 %4x%5").arg(name).arg(w.frameGeometry().x()).arg(w.frameGeometry().y()).arg(w.frameGeometry().width()).arg(w.frameGeometry().height())));
        QVERIFY(w.isMaximized());
    }
    QDockWidget *help = dockNamed(w, "helpDock");
    QVERIFY(help);
    QTRY_VERIFY(help->isVisible());
    QTRY_VERIFY2(help->height() * 2 >= w.centralWidget()->height(), qPrintable(QStringLiteral("help %1 of %2").arg(help->height()).arg(w.centralWidget()->height())));
}

} // namespace dockpanechecks
