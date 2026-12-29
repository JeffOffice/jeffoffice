#pragma once
// Ribbon controls: scheme-aware color picker, galleries, font and size boxes,
// measurement spin boxes and the Insert Table grid.

#include "core/export.h"
#include "core/color.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QIcon>
#include <QToolButton>
#include <functional>

class QListWidget;
class QListWidgetItem;
class QGridLayout;

namespace jp {

// ---------- colors ----------
// The current publication's spot colors (name, color) for the color drop-downs.
void setSpotColorSource(std::function<QVector<QPair<QString, QColor>>()> source);

class JO_COMMON_EXPORT ColorPopup : public QFrame {
    Q_OBJECT
public:
    ColorPopup(const ColorScheme &s, bool allowNone, const QString &noneLabel, QWidget *parent = nullptr);
    void showBelow(QWidget *anchor);
    static void addRecent(const QColor &c);
    // The color More Colors… opens at (black when not set): what the command would change now.
    void setStartColor(const QColor &c) { m_start = c; }

Q_SIGNALS:
    void picked(const ColorRef &c);
    void morePicked();
    void eyedropper();   // the user wants to pick a color from the window

private:
    QWidget *swatch(const ColorRef &c, const QColor &shown, const QString &tip);
    ColorScheme m_scheme;
    QColor m_start = Qt::black;
};

// The color swatches of the color drop-down as a plain widget, for a menu that holds them (a ribbon's Shape Fill menu): the scheme's colors with
// their tints and shades, and the standard colors. `picked` is told the color chosen.
QWidget *colorGridWidget(const ColorScheme &scheme, const std::function<void(const ColorRef &)> &picked, QWidget *parent = nullptr);

class JO_COMMON_EXPORT ColorButton : public QToolButton {
    Q_OBJECT
public:
    ColorButton(const QString &iconName, const QString &text, bool allowNone, const QString &noneLabel, QWidget *parent = nullptr);
    // A button given a scheme here keeps it. One that is not takes the scheme of its window or pane (setSchemeSource on an ancestor), asked again whenever it is drawn or opened, so a new button
    // needs no call and a file's colors changing needs none either.
    void setScheme(const ColorScheme &s) { m_explicit = true; m_scheme = s; refreshIcon(); }
    static void setSchemeSource(QWidget *root, std::function<ColorScheme()> source);
    void setCurrent(const ColorRef &c) { m_current = c; m_mixed = false; refreshIcon(); }
    ColorRef current() const { return m_current; }
    const ColorScheme &scheme() const;
    // The things it colors don't agree: a well shows a blank swatch and no name until a color is picked or set.
    void setMixed(bool on) { m_mixed = on; update(); }
    bool isMixed() const { return m_mixed; }
    void setExtraActions(const QList<QAction *> &actions) { m_extra = actions; }
    // For a button that holds the last color chosen, not the color of what is selected: where More Colors… opens. Asked each time the drop-down opens; an invalid color (or no source)
    // leaves it at the button's own color.
    void setStartColorSource(std::function<QColor()> source) { m_startSource = std::move(source); }
    // Draw as a form field: a rounded box with a swatch, the color's name and
    // a chevron, the way dialogs show colors.
    void setWell(bool on);
    QSize sizeHint() const override;

Q_SIGNALS:
    void colorPicked(const ColorRef &c);

protected:
    void paintEvent(QPaintEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    bool event(QEvent *e) override;

private:
    void refreshIcon();
    void openPopup();
    bool sourceScheme(ColorScheme &out) const;
    void syncScheme();
    bool m_well = false;
    bool m_mixed = false;
    QString m_icon;
    bool m_allowNone;
    QString m_noneLabel;
    mutable ColorScheme m_scheme;
    ColorScheme m_iconScheme;   // the scheme the icon was made with
    bool m_explicit = false;
    ColorRef m_current;
    std::function<QColor()> m_startSource;
    QList<QAction *> m_extra;
};

// ---------- gallery ----------
struct GalleryItem {
    QString id;
    QString tip;
    QIcon icon;
    QString group;
};

// A color scheme's colors as one value: two schemes with the same colors give the same.
JO_COMMON_EXPORT QByteArray schemeKey(const ColorScheme &scheme);

class JO_COMMON_EXPORT Gallery : public QFrame {
    Q_OBJECT
public:
    Gallery(const QSize &itemSize, int visibleColumns, QWidget *parent = nullptr);
    void setItems(const QVector<GalleryItem> &items);
    void setItemsProvider(const std::function<QVector<GalleryItem>()> &fn) { m_provider = fn; }
    void setFooterActions(const QList<QAction *> &a) { m_footer = a; }
    void setCurrent(const QString &id);
    void reload();   // refill the inline row from the provider
    // What the provider gives changed: the row is filled again, with its place and its scroll kept. Out of sight that waits until the gallery shows, and while a tile is pressed until it is let go.
    void refresh();
    // What the provider's tiles are drawn with (the document's colors: schemeKey()). They are drawn again when it is no longer what they were drawn with: as the gallery comes into view, and
    // for the galleries in view when their window calls refreshChanged().
    void setDrawnWith(const std::function<QByteArray()> &fn) { m_drawnWith = fn; }
    static void refreshChanged(QWidget *window);
    void setTitle(const QString &title);   // its name for screen readers
    // The items it offers (the provider's, else those set) and the choosing of one as a click does (for the command search).
    QVector<GalleryItem> items() const { return m_provider ? m_provider() : m_items; }
    void activate(const QString &id) { Q_EMIT activated(id); }
    // The columns of the "Show all" grid, shown whole (no scroll bar, every row): the default (0) is as many as the number of items calls for, at least the columns shown.
    void setMoreColumns(int columns) { m_moreCols = columns; }

Q_SIGNALS:
    void activated(const QString &id);

protected:
    void showEvent(QShowEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void openMore();
    void scroll(int dir);
    bool changed() const;
    QVector<GalleryItem> m_items;
    std::function<QVector<GalleryItem>()> m_provider;
    std::function<QByteArray()> m_drawnWith;
    QByteArray m_lastDrawnWith;
    QList<QAction *> m_footer;
    QListWidget *m_list;
    QSize m_itemSize;
    int m_cols;
    int m_moreCols = 0;
    QString m_current;
    bool m_stale = false, m_pressed = false;
};

// A drop-down button that opens a grid of items (shapes, TextArt, page parts...).
class JO_COMMON_EXPORT GalleryButton : public QToolButton {
    Q_OBJECT
public:
    GalleryButton(const QIcon &icon, const QString &text, const QSize &itemSize, int columns, bool large, QWidget *parent = nullptr);
    void setItemsProvider(const std::function<QVector<GalleryItem>()> &fn) { m_provider = fn; }
    QVector<GalleryItem> items() const { return m_provider ? m_provider() : QVector<GalleryItem>(); }
    void setFooterActions(const QList<QAction *> &a) { m_footer = a; }
    void activate(const QString &id) { Q_EMIT activated(id); }

Q_SIGNALS:
    void activated(const QString &id);

protected:
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void paintEvent(QPaintEvent *e) override;
    bool event(QEvent *e) override;

private:
    void openGrid();
    bool m_large = false;
    std::function<QVector<GalleryItem>()> m_provider;
    QList<QAction *> m_footer;
    QSize m_itemSize;
    int m_cols;
};

QFrame *galleryPopup(const QVector<GalleryItem> &items, const QSize &itemSize, int columns, const QList<QAction *> &footer,
                     const std::function<void(const QString &)> &onPick, QWidget *parent, bool fitGrid = false);   // fitGrid: no scroll bar, every row shown

// ---------- text ----------
class JO_COMMON_EXPORT FontCombo : public QComboBox {
    Q_OBJECT
public:
    explicit FontCombo(QWidget *parent = nullptr);
    void setSchemeFonts(const QString &heading, const QString &body);
    void setCurrentFamily(const QString &family);

Q_SIGNALS:
    void familyChosen(const QString &family);   // "+Heading", "+Body" or a family name

private:
    void populate();
    void rememberFamily(const QString &family);
    QString m_heading, m_body;
    bool m_updating = false;
    bool m_refill = false;
};

class JO_COMMON_EXPORT SizeCombo : public QComboBox {
    Q_OBJECT
public:
    explicit SizeCombo(QWidget *parent = nullptr);
    void setSize(double pt);

Q_SIGNALS:
    void sizeChosen(double pt);

private:
    bool m_updating = false;
};

// Number box that shows up to three decimal places, dropping trailing
// zeros, and keeps six, so what's typed (8.125) isn't rounded.
class JO_COMMON_EXPORT DecimalSpin : public QDoubleSpinBox {
    Q_OBJECT
public:
    explicit DecimalSpin(QWidget *parent = nullptr);
    QString textFromValue(double v) const override;
};

// Spin box that shows and accepts measurements in the user's units.
class JO_COMMON_EXPORT MeasureSpin : public QDoubleSpinBox {
    Q_OBJECT
public:
    explicit MeasureSpin(QWidget *parent = nullptr);
    QString textFromValue(double v) const override;
    double valueFromText(const QString &text) const override;
    QValidator::State validate(QString &input, int &pos) const override;
    void setPoints(double pt);
    // Shows and takes points whatever unit the person works in ("12 pt"; a number typed alone is points, one with a unit mark of its own is that unit), in a box wide enough
    // for its widest value: for the spacing of paragraphs, which is set in points.
    void setPointsOnly(bool on);

private:
    bool m_pointsOnly = false;
};

// Hover grid for Insert > Table.
class JO_COMMON_EXPORT TableGrid : public QFrame {
    Q_OBJECT
public:
    explicit TableGrid(QWidget *parent = nullptr);
    QSize sizeHint() const override;

Q_SIGNALS:
    void picked(int rows, int cols);

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    int m_rows = 0, m_cols = 0;
};

// Eyedropper: a crosshair over `window` until a click picks the color under
// it (from a snapshot of the window) or Escape cancels.
void pickColorFromWindow(QWidget *window, std::function<void(const QColor &)> done);
// The same cross-hair, for where a click is (in the window's coordinates) and not for a color: the caller says what is there, from what it shows.
void pickPointFromWindow(QWidget *window, std::function<void(const QPoint &)> done);

// The Colors dialog: a Standard tab of swatches and a Custom tab that takes
// RGB, HSL or CMYK values (a CMYK color keeps its ink amounts) and a hex
// code, with transparency. Returns an invalid color when canceled.
QColor colorsDialog(QWidget *parent, const QColor &current, const QString &title = QStringLiteral("Colors"));

} // namespace jp
