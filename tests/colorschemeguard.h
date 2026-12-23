// A guard for the color buttons of a window, dialog, or pane: every one of them must offer the colors of the open file (its Scheme Colors row), and a color picked from the row must be the color drawn.
// A new button that is not given the file's colors fails the walk, whatever its name.
#pragma once

#include "app/widgets.h"
#include "core/color.h"

#include <QtTest>

namespace colorschemeguard {

// Colors that are clearly not the usual ones (and not black or gray), so a button with an empty or usual scheme is seen.
inline jp::ColorScheme fileScheme()
{
    jp::ColorScheme s;
    s.name = QStringLiteral("Test file");
    const QRgb rgb[jp::SlotCount] = {0x301030, 0x11AA33, 0xCC2277, 0x2255DD, 0xDD9911, 0x7733AA, 0x0099CC, 0x996633};
    for (int i = 0; i < jp::SlotCount; ++i) s.c[i] = QColor::fromRgb(rgb[i]);
    return s;
}

inline bool sameColors(const jp::ColorScheme &a, const jp::ColorScheme &b, bool withShade)
{
    for (int i = 0; i < jp::SlotCount; ++i)
        if (a.c[i] != b.c[i]) return false;
    return !withShade || a.shade == b.shade;
}

inline QString nameOf(const jp::ColorButton *b)
{
    return b->objectName().isEmpty() ? b->accessibleName() : b->objectName();
}

// The names of the color buttons under `root` whose colors are not `want` (with the way a tint is made, unless `withShade` is false).
inline QStringList disagreeing(QWidget *root, const jp::ColorScheme &want, bool withShade = true)
{
    QStringList bad;
    for (const jp::ColorButton *b : root->findChildren<jp::ColorButton *>())
        if (!sameColors(b->scheme(), want, withShade)) bad << nameOf(b);
    return bad;
}

// Opens the button's drop-down, takes the swatch of `ref` in its Scheme Colors row, and clicks it, as the person does: the button then says colorPicked(ref). `drawn` is the color the swatch is
// drawn in. False when the drop-down did not open (a disabled button) or has no such swatch.
inline bool pickScheme(jp::ColorButton *button, const jp::ColorRef &ref, QColor *drawn)
{
    QTest::keyClick(button, Qt::Key_F4);
    auto *popup = button->findChild<jp::ColorPopup *>();
    if (!popup) return false;
    for (QToolButton *s : popup->findChildren<QToolButton *>(QStringLiteral("swatch"))) {
        if (s->accessibleName() != ref.displayName()) continue;
        const QImage shot = s->grab().toImage();
        *drawn = shot.pixelColor(shot.width() / 2, shot.height() / 2);
        s->click();
        return true;
    }
    return false;
}

} // namespace colorschemeguard

// Fails, naming the buttons, when a color button under `root` does not have the colors (root, colors[, withShade]).
#define VERIFY_COLOR_BUTTONS_OFFER(...) \
    do { \
        const QStringList bad_ = colorschemeguard::disagreeing(__VA_ARGS__); \
        QVERIFY2(bad_.isEmpty(), qPrintable(bad_.join(QLatin1String(", ")))); \
    } while (0)

// A color picked from the drop-down of `button` (a ColorRef of the scheme, with its tint) is drawn as `expected` (what the file's colors make of it), and not black.
#define VERIFY_PICK_DRAWN(button, ref, expected) \
    do { \
        QColor drawn_; \
        QVERIFY2(colorschemeguard::pickScheme(button, ref, &drawn_), "the drop-down of " #button " did not open or has no swatch for " #ref); \
        QCOMPARE(drawn_.rgb(), QColor(expected).rgb()); \
        QVERIFY(drawn_.rgb() != QColor(Qt::black).rgb()); \
    } while (0)
