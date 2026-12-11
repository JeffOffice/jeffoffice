#pragma once
// What every app's test of the bar across the top of a document held for reading only checks the same way (through the app's own window): the bar, its sentence, its two buttons,
// and what each reason says.

#include "app/appwindow.h"
#include "app/icons.h"
#include "app/theme.h"

#include <QAccessible>
#include <cmath>
#include <QAction>
#include <QApplication>
#include <QGuiApplication>
#include <QStyleHints>
#include <QDir>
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

// What each reason must say, word for word (what happened, then what to do; a command it names is one the apps really have).
inline QString expectedSentence(jp::AppWindow::ReadOnlyWhy why)
{
    using Why = jp::AppWindow::ReadOnlyWhy;
    switch (why) {
    case Why::Chosen: return QStringLiteral("You opened this file with Open Read-Only. To make changes, use Save a Copy.");
    case Why::Outside: return QStringLiteral("This file came from the internet or another computer. If you trust it, choose Enable Editing.");
    case Why::Final: return QStringLiteral("The author marked this file as final. To make changes, go to File, Info, and choose Marked as Final.");
    case Why::ByChoice: return QStringLiteral("This file is set to always open read-only. To make changes, go to File, Info, and choose Always Opens Read-Only.");
    case Why::Protected: return QStringLiteral("This file is protected against changes. To make changes, go to Review, Restrict Editing, and choose Stop Protection.");
    case Why::SecondView: return QStringLiteral("This file is already open in another window. Make your changes there.");
    case Why::Unknown: break;
    }
    return QStringLiteral("This file can't be changed here. To make changes, use Save a Copy.");
}

// Every reason has a sentence of its own, none is a counted message, and the bar's name for a screen reader is that sentence.
inline void checkSentencesAreOwn()
{
    using Why = jp::AppWindow::ReadOnlyWhy;
    QSet<QString> seen;
    for (Why why : {Why::Unknown, Why::Chosen, Why::Outside, Why::Final, Why::ByChoice, Why::Protected, Why::SecondView}) {
        const QString text = jp::AppWindow::readOnlyWhyText(why);
        QCOMPARE(text, expectedSentence(why));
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
    QCOMPARE(sentenceOf(w), expectedSentence(why));
    QCOMPARE(bar->accessibleName(), jp::AppWindow::readOnlyLeadText() + QStringLiteral(". ") + jp::AppWindow::readOnlyWhyText(why));
    // (a long sentence is cut with an ellipsis in a narrow window, its whole text is the tooltip, and it never sets how narrow the window can go)
    auto *sentence = bar->findChild<QLabel *>(QStringLiteral("readOnlyText"));
    QVERIFY(sentence);
    QCOMPARE(sentence->toolTip(), expectedSentence(why));
    // (the bar can be much narrower than its whole sentence needs, whatever the fonts here)
    QVERIFY2(bar->sizeHint().width() - bar->minimumSizeHint().width() >= 300, qPrintable(QStringLiteral("%1 and %2").arg(bar->sizeHint().width()).arg(bar->minimumSizeHint().width())));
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

// Where the bar's parts are in the window's present width: the sentence label's own width against the width its text needs, and the room between the sentence and the first button
// (negative: they collide).
struct BarFit {
    int barWidth = 0, labelWidth = 0, textNeeds = 0, gapToButtons = 0;
    bool whole() const { return labelWidth >= textNeeds && gapToButtons >= 0; }
};

inline BarFit barFit(jp::AppWindow *w)
{
    BarFit fit;
    QWidget *bar = barOf(w);
    auto *text = bar ? bar->findChild<QLabel *>(QStringLiteral("readOnlyText")) : nullptr;
    if (!text) return fit;
    fit.barWidth = bar->width();
    fit.labelWidth = text->width();
    fit.textNeeds = text->fontMetrics().horizontalAdvance(text->text());
    int firstButton = bar->width();
    for (const char *name : {"enableEditing", "readOnlySaveCopy"})
        if (auto *b = bar->findChild<QPushButton *>(QLatin1String(name)); b && !b->isHidden()) firstButton = std::min(firstButton, b->geometry().left());
    fit.gapToButtons = firstButton - text->geometry().left() - fit.textNeeds;
    return fit;
}

// A picture of the window's present look, in the light theme and then the dark one (the file name is `name`, then -light or -dark); the light theme is put back.
inline void shoot(jp::AppWindow *w, const QString &shots, const QString &name)
{
    QDir().mkpath(shots);
    struct Light {
        ~Light() { jp::applyUiTheme(1); }
    } light;
    for (int theme : {1, 2}) {
        jp::applyUiTheme(theme);
        QTest::qWait(50);
        w->grab().save(shots + QLatin1Char('/') + name + (theme == 1 ? QStringLiteral("-light.png") : QStringLiteral("-dark.png")));
    }
}

// Pictures for looking at: the reason the window has now, then the longest sentence (`longest`) at 1,100 pixels wide and at the narrowest the window goes, each in both themes. What the narrow
// window came to is printed (qInfo). The window's size and reason are put back.
inline void shootAll(jp::AppWindow *w, const QString &shots, const QString &prefix, jp::AppWindow::ReadOnlyWhy longest)
{
    const jp::AppWindow::ReadOnlyWhy was = w->readOnlyWhy();
    const QSize size = w->size();
    shoot(w, shots, prefix + QStringLiteral("-readonly"));
    w->setReadOnlyWhy(longest);
    QTest::qWait(50);
    shoot(w, shots, prefix + QStringLiteral("-longest-1100"));
    qInfo("%s longest at %d: %s", qPrintable(prefix), w->width(), barFit(w).whole() ? "whole" : "CUT OR COLLIDING");
    w->resize(1, size.height());
    QTest::qWait(100);
    shoot(w, shots, prefix + QStringLiteral("-longest-narrowest"));
    const BarFit fit = barFit(w);
    qInfo("%s narrowest window %d wide: bar %d, label %d, text needs %d, gap %d", qPrintable(prefix), w->width(), fit.barWidth, fit.labelWidth, fit.textNeeds, fit.gapToButtons);
    // (what the window's narrowest is with no bar at all: the bar must not be what sets it)
    w->setReadOnly(false);
    QTest::qWait(100);
    w->resize(1, size.height());
    QTest::qWait(100);
    qInfo("%s narrowest window with no bar: %d wide", qPrintable(prefix), w->width());
    w->setReadOnly(true);
    w->resize(size);
    w->setReadOnlyWhy(was);
}

// Taking the read-only state off takes the bar away.
inline void checkBarGone(jp::AppWindow *w) { QTRY_VERIFY(!barOf(w)); }

// Contrast ratio of two colors (the way the accessibility guidelines count it).
inline double contrastOf(const QColor &a, const QColor &b)
{
    auto lum = [](const QColor &c) {
        auto lin = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    const double x = lum(a), y = lum(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

// Switching the theme in a test must not leave the program's style sheet and palette changed for the tests that run after it in the same process (a window's ribbon is measured with the style
// there is): what was there is put back.
struct ThemeKeeper {
    QString sheet = qApp->styleSheet();
    QPalette palette = qApp->palette();
    bool dark = jp::uiDark(), contrast = jp::uiHighContrast();
    ~ThemeKeeper()
    {
        qunsetenv("JP_HIGH_CONTRAST");
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Unknown);
        qApp->setStyleSheet(sheet);
        qApp->setPalette(palette);
        jp::setUiDark(dark);
        jp::setUiHighContrast(contrast);
        jp::updateNumberBoxInsets();
        Q_EMIT jp::UiTheme::instance()->changed();
    }
};

// The bar stands out from the window around it, in the light theme, the dark theme, and high contrast: its background is the tint (not the window's own color), the text on it reads at
// 4.5 to 1 or better (counted from the colors the bar's own labels use), the edge line shows against it, the lead word is bold, and the Information sign is drawn in the theme's text color
// (a picture drawn for the other theme is invisible).
inline void checkBarLook(jp::AppWindow *w)
{
    ThemeKeeper keeper;
    for (int mode = 0; mode < 3; ++mode) {   // light, dark, high contrast
        if (mode == 2) qputenv("JP_HIGH_CONTRAST", "1");
        jp::applyUiTheme(mode == 1 ? 2 : 1);
        QWidget *bar = barOf(w);
        QVERIFY(bar);
        QVERIFY(jp::uiHighContrast() == (mode == 2));
        auto *lead = bar->findChild<QLabel *>(QStringLiteral("readOnlyLead"));
        auto *text = bar->findChild<QLabel *>(QStringLiteral("readOnlyText"));
        auto *icon = bar->findChild<QLabel *>(QStringLiteral("readOnlyIcon"));
        QVERIFY(lead && text && icon);
        QCOMPARE(lead->text(), jp::AppWindow::readOnlyLeadText());
        QVERIFY(lead->font().bold());
        QVERIFY(!text->font().bold());
        QVERIFY(lead->geometry().right() < text->geometry().left());
        const QColor tint = jp::uiNoticeTint(), edge = mode == 2 ? jp::uiText() : jp::uiNotice();
        QVERIFY2(contrastOf(jp::uiText(), tint) >= 4.5, qPrintable(QStringLiteral("text on tint, mode %1: %2").arg(mode).arg(contrastOf(jp::uiText(), tint))));
        QVERIFY2(contrastOf(edge, tint) >= 3.0, qPrintable(QStringLiteral("edge on tint, mode %1: %2").arg(mode).arg(contrastOf(edge, tint))));
        QTRY_VERIFY(bar->styleSheet().contains(tint.name()));
        QVERIFY(bar->styleSheet().contains(jp::uiText().name()));
        if (mode != 2) QVERIFY(tint != w->palette().color(QPalette::Window));
        // (what is drawn: the bar's background in the middle of its left side, and a sign with pixels that differ from it)
        const QImage shot = bar->grab().toImage();
        QCOMPARE(QColor(shot.pixel(3, shot.height() / 2)).name(), tint.name());
        const QImage sign = icon->pixmap().toImage();
        bool seen = false;
        for (int y = 0; y < sign.height() && !seen; ++y)
            for (int x = 0; x < sign.width() && !seen; ++x)
                if (QColor::fromRgba(sign.pixel(x, y)).alpha() > 128 && contrastOf(QColor::fromRgba(sign.pixel(x, y)), tint) >= 3.0) seen = true;
        QVERIFY2(seen, qPrintable(QStringLiteral("the Information sign does not show on the tint, mode %1").arg(mode)));
    }
}

// The sentence is sent to a screen reader once when the bar comes (as an alert, with the bar's name), and again only when the sentence changes: not when the window is painted, resized, shown
// again, or its theme changes. The bar's sentence label is read as text.
class AlertCount {
public:
    AlertCount() { s_self = this; s_old = QAccessible::installUpdateHandler(&AlertCount::handle); }
    ~AlertCount()
    {
        QAccessible::installUpdateHandler(s_old);
        s_self = nullptr;
    }
    int alerts = 0;

private:
    static void handle(QAccessibleEvent *e)
    {
        if (s_self && e->type() == QAccessible::Alert && e->object() && e->object()->objectName() == QLatin1String("readOnlyBar")) ++s_self->alerts;
        if (s_old) s_old(e);
    }
    static inline AlertCount *s_self = nullptr;
    static inline QAccessible::UpdateHandler s_old = nullptr;
};

inline void checkAnnouncedOnce(jp::AppWindow *w, jp::AppWindow::ReadOnlyWhy why)
{
    QWidget *bar = barOf(w);
    QVERIFY(bar);
    QCOMPARE(bar->objectName(), QStringLiteral("readOnlyBar"));
    auto *text = bar->findChild<QLabel *>(QStringLiteral("readOnlyText"));
    QVERIFY(text);
    QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(text);
    QVERIFY(iface);
    QCOMPARE(iface->role(), QAccessible::StaticText);
    QCOMPARE(iface->text(QAccessible::Name), jp::AppWindow::readOnlyWhyText(why));
    // Many repaints and a changed theme: no more alerts.
    ThemeKeeper keeper;
    AlertCount count;
    for (int i = 0; i < 3; ++i) {
        w->hide();
        w->show();
        w->resize(w->width() + 10, w->height());
        bar->update();
        w->grab();
    }
    jp::applyUiTheme(2);
    jp::applyUiTheme(1);
    w->setReadOnlyWhy(why);   // (the same reason again: nothing new to say)
    QCOMPARE(count.alerts, 0);
    // A new sentence is announced once.
    const auto other = why == jp::AppWindow::ReadOnlyWhy::Final ? jp::AppWindow::ReadOnlyWhy::Chosen : jp::AppWindow::ReadOnlyWhy::Final;
    w->setReadOnlyWhy(other);
    QCOMPARE(count.alerts, 1);
    QCOMPARE(barOf(w)->accessibleName(), jp::AppWindow::readOnlyLeadText() + QStringLiteral(". ") + jp::AppWindow::readOnlyWhyText(other));
    w->setReadOnlyWhy(why);
}

} // namespace readonlybar
