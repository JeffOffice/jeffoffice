#pragma once
// For every app's test of File > Options (libs/page/app/optionsdialog.cpp, the one dialog the four apps share): what its pages look like, checked the same way in each app.
#include <QComboBox>
#include <QDialog>
#include <QTabWidget>
#include <QtTest>
#include <algorithm>

namespace optionschecks {

// The General page comes first and its settings fill the dialog: they reach at least seven tenths of the page's height, not a short list over an empty page.
inline void checkTheGeneralPageFillsTheDialog(QDialog *d)
{
    auto *tabs = d->findChild<QTabWidget *>();
    QVERIFY(tabs);
    QWidget *page = tabs->widget(0);
    QCOMPARE(tabs->tabText(0), QStringLiteral("General"));
    QTRY_VERIFY(page->isVisible() && page->height() > 100);
    int bottom = 0;
    for (QWidget *c : page->findChildren<QWidget *>())
        if (c->isVisible() && !c->parentWidget()->inherits("QComboBoxPrivateContainer")) bottom = std::max(bottom, c->mapTo(page, QPoint(0, c->height())).y());
    QVERIFY2(bottom * 10 >= page->height() * 7, qPrintable(QStringLiteral("the settings end at %1 of %2").arg(bottom).arg(page->height())));
}

} // namespace optionschecks
