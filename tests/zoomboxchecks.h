#pragma once
// For the test programs of every app: a percent typed into the zoom box that a click on the status bar's percent opens, and what the view's zoom is after it.
#include "localepin.h"
#include "withdialog.h"

#include <QLabel>
#include <QSpinBox>

// Clicks the percent in the status bar, types `typed` into the box, and ends it with `finish` (Enter or Escape). `least` and `most` are what the box must allow.
inline void typeIntoZoomBox(QLabel *shown, const QString &typed, Qt::Key finish, int least, int most)
{
    withDialog([&] { QTest::mouseClick(shown, Qt::LeftButton); }, QStringLiteral("zoomDialog"), [&](QDialog *dlg) {
        auto *percent = dlg->findChild<QSpinBox *>(QStringLiteral("percent"));
        QVERIFY(percent);
        QCOMPARE(percent->minimum(), least);
        QCOMPARE(percent->maximum(), most);
        QVERIFY(!percent->accessibleName().isEmpty());
        percent->selectAll();
        QTest::keyClicks(percent, typed);
        QTest::keyClick(percent, finish);
    });
}

// The same in every app: 81 sets 81%, "90%" sets 90%, letters change nothing, a decimal point or comma (the locale's) rounds to a whole percent, and Escape leaves the zoom as it was. A number below the least is not taken (the zoom stays), and one above
// the most loses its last digit, which the box refuses (401 with a most of 400 is 40), so that what is left is taken when it is in range: that is how JeffCrunch's box has always acted. `zoom` reads the view's zoom in the app's own way.
#define CHECK_TYPED_ZOOM(shown, zoom, least, most)                                                    \
    do {                                                                                              \
        typeIntoZoomBox(shown, QStringLiteral("81"), Qt::Key_Return, least, most);                    \
        QCOMPARE(zoom, 0.81);                                                                         \
        QCOMPARE(shown->text(), QStringLiteral("81%"));                                               \
        typeIntoZoomBox(shown, QStringLiteral("90%"), Qt::Key_Return, least, most);                   \
        QCOMPARE(zoom, 0.9);                                                                          \
        typeIntoZoomBox(shown, QStringLiteral("abc"), Qt::Key_Return, least, most);                   \
        QCOMPARE(zoom, 0.9);                                                                          \
        typeIntoZoomBox(shown, QStringLiteral("50"), Qt::Key_Escape, least, most);                    \
        QCOMPARE(zoom, 0.9);                                                                          \
        typeIntoZoomBox(shown, QStringLiteral("75.5"), Qt::Key_Return, least, most);                  \
        QCOMPARE(zoom, 0.76);                                                                         \
        {                                                                                             \
            const PinnedLocale german(QLocale(QLocale::German, QLocale::Germany));                    \
            typeIntoZoomBox(shown, QStringLiteral("62,4"), Qt::Key_Return, least, most);              \
            QCOMPARE(zoom, 0.62);                                                                     \
        }                                                                                             \
        typeIntoZoomBox(shown, QStringLiteral("90"), Qt::Key_Return, least, most);                    \
        QCOMPARE(zoom, 0.9);                                                                          \
        typeIntoZoomBox(shown, QString::number(least - 1), Qt::Key_Return, least, most);              \
        QCOMPARE(zoom, 0.9);                                                                          \
        {                                                                                             \
            const int kept = QString::number(most + 1).chopped(1).toInt();                            \
            typeIntoZoomBox(shown, QString::number(most + 1), Qt::Key_Return, least, most);           \
            QCOMPARE(zoom, kept >= least ? kept / 100.0 : 0.9);                                       \
        }                                                                                             \
    } while (false)
