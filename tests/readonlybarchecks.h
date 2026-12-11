#pragma once
// What every app's test of the bar across the top of a document held for reading only checks the same way (through the app's own window): the bar, its sentence, its two buttons,
// and what each reason says.

#include "app/appwindow.h"

#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QPointer>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QSet>
#include <QtTest>

namespace readonlybar {

// The bar of the window (null when there is none; one that is going away is not counted).
inline QWidget *barOf(jp::AppWindow *w)
{
    for (const char *name : {"readOnlyBar", "heldBackBar"})
        if (auto *bar = w->findChild<QWidget *>(QLatin1String(name))) return bar;
    return nullptr;
}

inline QString sentenceOf(jp::AppWindow *w)
{
    QWidget *bar = barOf(w);
    auto *text = bar ? bar->findChild<QLabel *>(QStringLiteral("readOnlyText")) : nullptr;
    return text ? text->text() : QString();
}

// Every reason has a sentence of its own, none is a counted message, and the bar's name for a screen reader is that sentence.
inline void checkSentencesAreOwn()
{
    using Why = jp::AppWindow::ReadOnlyWhy;
    QSet<QString> seen;
    for (Why why : {Why::Unknown, Why::Chosen, Why::Outside, Why::Final, Why::ByChoice, Why::Protected, Why::SecondView}) {
        const QString text = jp::AppWindow::readOnlyWhyText(why);
        QVERIFY(!text.isEmpty());
        QVERIFY2(!text.contains(QLatin1String("%n")) && !text.contains(QLatin1String("%1")), qPrintable(text));
        QVERIFY2(!seen.contains(text), qPrintable(text));
        seen.insert(text);
    }
}

// The window is held for `why` now: the bar is there, says the sentence for that reason, is named by it, takes no focus, and Save a Copy runs the window's Save a Copy command (counted here
// in place of its dialog). `heldBack` says whether Enable Editing is on it.
inline void checkBarSays(jp::AppWindow *w, jp::AppWindow::ReadOnlyWhy why, bool heldBack)
{
    QWidget *bar = barOf(w);
    QVERIFY2(bar, "no bar across the top of a document open for reading only");
    QVERIFY(!bar->isHidden());
    QCOMPARE(sentenceOf(w), jp::AppWindow::readOnlyWhyText(why));
    QCOMPARE(bar->accessibleName(), jp::AppWindow::readOnlyWhyText(why));
    auto *copy = bar->findChild<QPushButton *>(QStringLiteral("readOnlySaveCopy"));
    QVERIFY(copy);
    QCOMPARE(copy->text(), QCoreApplication::translate("AppWindow", "Save a Copy"));
    QCOMPARE(copy->focusPolicy(), Qt::NoFocus);
    auto *enable = bar->findChild<QPushButton *>(QStringLiteral("enableEditing"));
    QVERIFY(enable);
    QCOMPARE(!enable->isHidden(), heldBack);
    QCOMPARE(bar->objectName(), heldBack ? QStringLiteral("heldBackBar") : QStringLiteral("readOnlyBar"));
    // (the bar is across the top: above the document, so its place is above the central widget)
    QVERIFY(w->centralWidget());
    QVERIFY(w->dockWidgetArea(qobject_cast<QDockWidget *>(bar->parentWidget())) == Qt::TopDockWidgetArea);
    QPointer<QWidget> focus = QApplication::focusWidget();
    int ran = 0;
    w->setSaveCopyHookForTest([&ran] { ++ran; });
    copy->click();
    w->setSaveCopyHookForTest({});
    QCOMPARE(ran, 1);
    QCOMPARE(QApplication::focusWidget(), focus.data());
}

// Taking the read-only state off takes the bar away.
inline void checkBarGone(jp::AppWindow *w) { QTRY_VERIFY(!barOf(w)); }

} // namespace readonlybar
