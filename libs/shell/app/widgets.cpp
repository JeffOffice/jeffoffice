#include "app/widgets.h"
#include "app/keyboardnav.h"
#include "app/ribbon.h"

#include "app/icons.h"
#include "app/settings.h"
#include "core/fonts.h"

#include "core/fontfiles.h"
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QFontDatabase>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOptionSpinBox>
#include "core/syslocale.h"
#include <QTimer>
#include <QPainter>
#include <QStyleHints>
#include <QGuiApplication>
#include <QPushButton>
#include <QScreen>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include "app/plaintext.h"

namespace jp {

static std::function<QVector<QPair<QString, QColor>>()> &spotColorSource()
{
    static std::function<QVector<QPair<QString, QColor>>()> source;
    return source;
}
void setSpotColorSource(std::function<QVector<QPair<QString, QColor>>()> source) { spotColorSource() = std::move(source); }

static QList<QColor> &recentColors()
{
    static QList<QColor> r;
    return r;
}

// ---------------- ColorPopup ----------------
class Swatch : public QToolButton {
public:
    Swatch(const QColor &c, QWidget *parent) : QToolButton(parent), m_c(c)
    {
        setObjectName(QStringLiteral("swatch"));
        setFixedSize(18, 18);
        setAutoRaise(true);
        setFocusPolicy(Qt::StrongFocus);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const QRect r = rect().adjusted(2, 2, -2, -2);
        p.fillRect(r, m_c);
        p.setPen(underMouse() ? QColor(230, 120, 30) : QColor(0, 0, 0, 50));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        if (underMouse()) p.drawRect(rect().adjusted(0, 0, -1, -1));
    }

private:
    QColor m_c;
};

ColorPopup::ColorPopup(const ColorScheme &s, bool allowNone, const QString &noneLabel, QWidget *parent)
    : QFrame(parent, Qt::Popup), m_scheme(s)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setFrameShape(QFrame::StyledPanel);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(6, 6, 6, 6);
    v->setSpacing(4);
    if (allowNone) {
        auto *none = new QPushButton(icon("ban"), noneLabel, this);
        none->setFlat(true);
        connect(none, &QPushButton::clicked, this, [this] { Q_EMIT picked(ColorRef::none()); close(); });
        v->addWidget(none);
    }
    auto label = [&](const QString &t) {
        auto *l = plainLabel(new QLabel(t, this));
        QFont f = l->font();
        f.setBold(true);
        f.setPointSizeF(f.pointSizeF() * 0.9);
        l->setFont(f);
        v->addWidget(l);
    };
    label(tr("Scheme Colors"));
    auto *grid = new QGridLayout();
    grid->setSpacing(0);
    for (int slot = 0; slot < SlotCount; ++slot) {
        const ColorRef base = ColorRef::scheme(slot);
        grid->addWidget(swatch(base, base.resolve(s), base.displayName()), 0, slot);
        const int tints[] = {20, 40, 60, 80};
        for (int i = 0; i < 4; ++i) {
            const ColorRef t = ColorRef::scheme(slot, tints[i]);
            grid->addWidget(swatch(t, t.resolve(s), t.displayName()), i + 2, slot);
        }
        const ColorRef sh = ColorRef::scheme(slot, 0, 30);
        grid->addWidget(swatch(sh, sh.resolve(s), sh.displayName()), 6, slot);
    }
    grid->setRowMinimumHeight(1, 4);
    v->addLayout(grid);
    // Spot colors, each with its tints.
    const auto spots = spotColorSource() ? spotColorSource()() : QVector<QPair<QString, QColor>>{};
    if (!spots.isEmpty()) {
        label(tr("Spot Colors"));
        auto *sg = new QGridLayout();
        sg->setSpacing(0);
        for (int i = 0; i < spots.size(); ++i) {
            sg->addWidget(swatch(ColorRef::rgb(spots[i].second), spots[i].second, spots[i].first), 0, i);
            const int tints[] = {20, 40, 60, 80};
            for (int k = 0; k < 4; ++k) {
                const QColor t = mix(spots[i].second, Qt::white, tints[k] / 100.0);
                sg->addWidget(swatch(ColorRef::rgb(t), t, tr("%1, tint %2%").arg(spots[i].first).arg(100 - tints[k])), k + 1, i);
            }
        }
        auto *sw = new QHBoxLayout();
        sw->addLayout(sg);
        sw->addStretch(1);
        v->addLayout(sw);
    }
    label(tr("Standard Colors"));
    auto *std = new QHBoxLayout();
    std->setSpacing(0);
    const char *stdColors[] = {"#C00000", "#FF0000", "#FFC000", "#FFFF00", "#92D050", "#00B050", "#00B0F0", "#0070C0", "#002060", "#7030A0", "#000000", "#FFFFFF"};
    for (const char *c : stdColors) std->addWidget(swatch(ColorRef::rgb(QColor(c)), QColor(c), QString::fromLatin1(c)));
    std->addStretch(1);
    v->addLayout(std);
    if (!recentColors().isEmpty()) {
        label(tr("Recent Colors"));
        auto *rec = new QHBoxLayout();
        rec->setSpacing(0);
        for (const QColor &c : recentColors()) rec->addWidget(swatch(ColorRef::rgb(c), c, c.name().toUpper()));
        rec->addStretch(1);
        v->addLayout(rec);
    }
    auto *more = new QPushButton(icon("palette"), tr("More Colors…"), this);
    more->setFlat(true);
    connect(more, &QPushButton::clicked, this, [this] {
        // (the popup is hidden, not closed, while the dialog is open: opening a window closes a popup, and one that deletes itself on close was gone under this handler)
        setAttribute(Qt::WA_DeleteOnClose, false);
        hide();
        const QColor c = colorsDialog(parentWidget(), m_start);
        if (c.isValid()) {
            addRecent(c);
            Q_EMIT picked(ColorRef::rgb(c));
        }
        deleteLater();
    });
    v->addWidget(more);
    auto *drop = new QPushButton(icon("pipette"), tr("Eyedropper"), this);
    drop->setFlat(true);
    drop->setToolTip(tr("Pick a color from anywhere on the page"));
    connect(drop, &QPushButton::clicked, this, [this] {
        Q_EMIT eyedropper();
        close();
    });
    v->addWidget(drop);
}

QWidget *colorGridWidget(const ColorScheme &scheme, const std::function<void(const ColorRef &)> &picked, QWidget *parent)
{
    auto *w = new QWidget(parent);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(8, 4, 8, 4);
    v->setSpacing(2);
    auto label = [&](const QString &t) {
        auto *l = new QLabel(t, w);
        QFont f = l->font();
        f.setBold(true);
        f.setPointSizeF(f.pointSizeF() * 0.9);
        l->setFont(f);
        v->addWidget(l);
    };
    auto swatch = [&](const ColorRef &c) {
        auto *b = new Swatch(c.resolve(scheme), w);
        b->setToolTip(jp::plainToolTip(c.kind() == ColorRef::Scheme ? c.displayName() : c.resolve(scheme).name(QColor::HexRgb).toUpper()));
        b->setAccessibleName(b->toolTip());
        QObject::connect(b, &QToolButton::clicked, w, [c, picked] { picked(c); });
        return b;
    };
    label(QCoreApplication::translate("jp::ColorPopup", "Scheme Colors"));
    auto *grid = new QGridLayout();
    grid->setSpacing(0);
    for (int slot = 0; slot < SlotCount; ++slot) {
        grid->addWidget(swatch(ColorRef::scheme(slot)), 0, slot);
        const int tints[] = {20, 40, 60, 80};
        for (int i = 0; i < 4; ++i) grid->addWidget(swatch(ColorRef::scheme(slot, tints[i])), i + 2, slot);
        grid->addWidget(swatch(ColorRef::scheme(slot, 0, 30)), 6, slot);
    }
    grid->setRowMinimumHeight(1, 4);
    v->addLayout(grid);
    label(QCoreApplication::translate("jp::ColorPopup", "Standard Colors"));
    auto *row = new QHBoxLayout();
    row->setSpacing(0);
    const char *standard[] = {"#C00000", "#FF0000", "#FFC000", "#FFFF00", "#92D050", "#00B050", "#00B0F0", "#0070C0", "#002060", "#7030A0", "#000000", "#FFFFFF"};
    for (const char *c : standard) row->addWidget(swatch(ColorRef::rgb(QColor(c))));
    row->addStretch(1);
    v->addLayout(row);
    return w;
}

QWidget *ColorPopup::swatch(const ColorRef &c, const QColor &shown, const QString &tip)
{
    auto *b = new Swatch(shown, this);
    b->setToolTip(jp::plainToolTip(tip));
    b->setAccessibleName(tip);
    connect(b, &QToolButton::clicked, this, [this, c] {
        if (c.kind() == ColorRef::Rgb) addRecent(c.rgbValue());
        Q_EMIT picked(c);
        close();
    });
    return b;
}

void ColorPopup::addRecent(const QColor &c)
{
    auto &r = recentColors();
    r.removeAll(c);
    r.prepend(c);
    while (r.size() > 10) r.removeLast();
}

void ColorPopup::showBelow(QWidget *anchor)
{
    adjustSize();
    // Below the anchor when the list fits there, else above it, and never past the edges of the screen it is on.
    const QRect screen = anchor->screen() ? anchor->screen()->availableGeometry() : QRect(0, 0, 1920, 1080);
    const QPoint below = anchor->mapToGlobal(QPoint(0, anchor->height()));
    const QPoint above = anchor->mapToGlobal(QPoint(0, -height()));
    QPoint at = below;
    if (below.y() + height() > screen.bottom() + 1 && above.y() >= screen.top()) at = above;
    at.setX(std::max(screen.left(), std::min(at.x(), screen.right() + 1 - width())));
    at.setY(std::max(screen.top(), std::min(at.y(), screen.bottom() + 1 - height())));
    move(at);
    show();
    // (The frame the platform gives the list is known only now: what still passes the screen's right or bottom edge is moved back.)
    const QRect shown = frameGeometry();
    const QPoint back(std::min(0, screen.right() - shown.right()), std::min(0, screen.bottom() - shown.bottom()));
    if (!back.isNull()) move(pos() + back);
    // The arrow keys move among the colors; the first has the focus.
    installArrowNavigation(this);
    if (auto *first = findChild<QToolButton *>(QStringLiteral("swatch"))) first->setFocus(Qt::PopupFocusReason);
}

// ---------------- ColorButton ----------------
ColorButton::ColorButton(const QString &iconName, const QString &text, bool allowNone, const QString &noneLabel, QWidget *parent)
    : QToolButton(parent), m_icon(iconName), m_allowNone(allowNone), m_noneLabel(noneLabel)
{
    // plain: reviewed: the control's own strings
    setToolTip(text);
    setAccessibleName(text);
    setAccessibleDescription(tr("Applies the color shown; Down arrow or F4 opens more colors."));
    setPopupMode(QToolButton::MenuButtonPopup);
    setAutoRaise(true);
    setFocusPolicy(Qt::TabFocus);   // the keyboard reaches it; a click leaves the focus in the text
    setIconSize(QSize(16, 16));
    setFixedHeight(std::max(24, fontMetrics().height() + 4));   // (taller for a larger font)
    auto *menu = new QMenu(this);
    setMenu(menu);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        QTimer::singleShot(0, menu, &QMenu::close);
        openPopup();
    });
    connect(this, &QToolButton::clicked, this, [this] { Q_EMIT colorPicked(m_current); });
    m_current = ColorRef::scheme(Accent1);
    refreshIcon();
}

void ColorButton::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_F4 || (e->key() == Qt::Key_Down && !(e->modifiers() & ~Qt::AltModifier))) {
        openPopup();
        return;
    }
    QToolButton::keyPressEvent(e);
}

namespace {

// The holder of a window's or pane's scheme source: a child of the widget it serves, so it goes with it.
class SchemeSourceHolder : public QObject {
public:
    SchemeSourceHolder(QWidget *root, std::function<ColorScheme()> source) : QObject(root), fn(std::move(source)) { setObjectName(name()); }
    static QString name() { return QStringLiteral("colorSchemeSource"); }
    static SchemeSourceHolder *of(const QWidget *w)
    {
        return static_cast<SchemeSourceHolder *>(w->findChild<QObject *>(name(), Qt::FindDirectChildrenOnly));
    }
    std::function<ColorScheme()> fn;
};

bool sameScheme(const ColorScheme &a, const ColorScheme &b)
{
    if (a.shade != b.shade) return false;
    for (int i = 0; i < SlotCount; ++i)
        if (a.c[i] != b.c[i]) return false;
    return true;
}

} // namespace

void ColorButton::setSchemeSource(QWidget *root, std::function<ColorScheme()> source)
{
    if (!root) return;
    delete SchemeSourceHolder::of(root);
    new SchemeSourceHolder(root, std::move(source));
}

bool ColorButton::sourceScheme(ColorScheme &out) const
{
    if (m_explicit) return false;
    for (const QWidget *w = parentWidget(); w; w = w->parentWidget()) {
        if (auto *h = SchemeSourceHolder::of(w)) {
            out = h->fn();
            return true;
        }
    }
    return false;
}

const ColorScheme &ColorButton::scheme() const
{
    ColorScheme s;
    if (sourceScheme(s)) m_scheme = s;
    return m_scheme;
}

void ColorButton::syncScheme()
{
    scheme();
    if (!sameScheme(m_scheme, m_iconScheme)) refreshIcon();
}

bool ColorButton::event(QEvent *e)
{
    if (e->type() == QEvent::ParentChange || e->type() == QEvent::Show) syncScheme();
    return QToolButton::event(e);
}

void ColorButton::refreshIcon()
{
    m_iconScheme = m_scheme;
    setIcon(colorBarIcon(m_icon, m_current.isNone() ? QColor(Qt::transparent) : m_current.resolve(m_scheme)));
}

void ColorButton::setWell(bool on)
{
    m_well = on;
    setAutoRaise(!on);
    setFocusPolicy(on ? Qt::StrongFocus : Qt::TabFocus);
    setCursor(on ? Qt::PointingHandCursor : Qt::ArrowCursor);
    setMinimumHeight(on ? 32 : 0);
    setMaximumHeight(on ? 32 : 24);
    setSizePolicy(on ? QSizePolicy::Expanding : QSizePolicy::Preferred, QSizePolicy::Fixed);
    updateGeometry();
    update();
}

QSize ColorButton::sizeHint() const
{
    if (!m_well) return QToolButton::sizeHint();
    return QSize(180, 32);
}

void ColorButton::paintEvent(QPaintEvent *e)
{
    syncScheme();
    if (!m_well) return QToolButton::paintEvent(e);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool dk = uiDark();
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool hot = underMouse() || isDown() || hasFocus();
    p.setPen(QPen(hot ? uiAccent() : (dk ? QColor(0x4A, 0x52, 0x5E) : QColor(0xC9, 0xCD, 0xD4)), 1));
    p.setBrush(dk ? QColor(0x2B, 0x30, 0x38) : QColor(Qt::white));
    p.drawRoundedRect(r, 6, 6);
    // Swatch.
    const QRectF sw(r.left() + 8, r.center().y() - 8, 26, 16);
    if (m_mixed) {
        p.setPen(QPen(dk ? QColor(0x80, 0x88, 0x94) : QColor(0xA0, 0xA6, 0xB0), 1, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(sw, 3, 3);
    } else if (m_current.isNone()) {
        p.setPen(QPen(dk ? QColor(0x80, 0x88, 0x94) : QColor(0xA0, 0xA6, 0xB0), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(sw, 3, 3);
        p.setPen(QPen(QColor(0xD0, 0x30, 0x30), 1.4));
        p.drawLine(sw.bottomLeft() + QPointF(2, -2), sw.topRight() + QPointF(-2, 2));
    } else {
        p.setPen(QPen(dk ? QColor(255, 255, 255, 60) : QColor(0, 0, 0, 50), 1));
        p.setBrush(m_current.resolve(m_scheme));
        p.drawRoundedRect(sw, 3, 3);
    }
    // Name.
    QString name;
    if (m_mixed) name = QString();
    else if (m_current.isNone()) name = m_noneLabel.isEmpty() ? tr("No Color") : m_noneLabel;
    else if (m_current.kind() == ColorRef::Scheme) name = slotName(m_current.slot());
    else name = m_current.resolve(m_scheme).name(QColor::HexRgb).toUpper();
    p.setPen(isEnabled() ? uiText() : QColor(0x9C, 0xA3, 0xAF));
    p.setFont(font());
    const QRectF nameRect(sw.right() + 8, r.top(), r.right() - 26 - sw.right() - 8, r.height());
    p.drawText(nameRect, Qt::AlignVCenter | Qt::AlignLeft, fontMetrics().elidedText(name, Qt::ElideRight, int(nameRect.width())));
    // Chevron.
    const QPointF c(r.right() - 14, r.center().y());
    p.setPen(QPen(uiText(), 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(QPolygonF({c + QPointF(-4, -2), c + QPointF(0, 2), c + QPointF(4, -2)}));
}

void ColorButton::openPopup()
{
    syncScheme();
    auto *pop = new ColorPopup(m_scheme, m_allowNone, m_noneLabel, this);
    const QColor fromSource = m_startSource ? m_startSource() : QColor();
    if (fromSource.isValid()) pop->setStartColor(fromSource);
    else if (!m_mixed && !m_current.isNone()) pop->setStartColor(m_current.resolve(m_scheme));
    if (!m_extra.isEmpty()) {
        for (QAction *a : m_extra) {
            auto *b = new QPushButton(a->icon(), a->text(), pop);
            b->setFlat(true);
            connect(b, &QPushButton::clicked, pop, [a, pop] { pop->close(); a->trigger(); });
            pop->layout()->addWidget(b);
        }
    }
    connect(pop, &ColorPopup::picked, this, [this](const ColorRef &c) {
        m_current = c;
        m_mixed = false;
        refreshIcon();
        Q_EMIT colorPicked(c);
    });
    connect(pop, &ColorPopup::eyedropper, this, [this] {
        pickColorFromWindow(window(), [this](const QColor &c) {
            ColorPopup::addRecent(c);
            m_current = ColorRef::rgb(c);
            m_mixed = false;
            refreshIcon();
            Q_EMIT colorPicked(m_current);
        });
    });
    pop->showBelow(this);
}

// ---------------- Eyedropper ----------------
namespace {

class EyedropperOverlay : public QWidget {
public:
    EyedropperOverlay(QWidget *window, std::function<void(const QColor &)> done, std::function<void(const QPoint &)> point = {})
        : QWidget(window), m_done(std::move(done)), m_point(std::move(point))
    {
        if (!m_point) m_shot = window->grab().toImage();
        setGeometry(window->rect());
        setMouseTracking(true);
        setCursor(Qt::CrossCursor);
        setFocusPolicy(Qt::StrongFocus);
        setObjectName(QStringLiteral("eyedropperOverlay"));
        setAccessibleName(QCoreApplication::translate("ScreenReader", "Color picker"));
        setAccessibleDescription(QCoreApplication::translate("ScreenReader", "Click the color you want, or press Escape to cancel."));
        show();
        raise();
        setFocus();
        grabKeyboard();
    }
    ~EyedropperOverlay() override { releaseKeyboard(); }

protected:
    QColor colorAt(const QPoint &p) const
    {
        const qreal dpr = m_shot.devicePixelRatio();
        const QPoint px(int(p.x() * dpr), int(p.y() * dpr));
        return m_shot.valid(px) ? m_shot.pixelColor(px) : QColor();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        m_pos = e->position().toPoint();
        update();
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_point) {
            // Only where was clicked is wanted (the caller looks it up in what it shows).
            auto point = m_point;
            const QPoint at = e->position().toPoint();
            deleteLater();
            if (e->button() == Qt::LeftButton) point(at);
            return;
        }
        const QColor c = colorAt(e->position().toPoint());
        auto done = m_done;
        deleteLater();
        if (e->button() == Qt::LeftButton && c.isValid()) done(c);
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Escape) deleteLater();
    }
    void paintEvent(QPaintEvent *) override
    {
        // A swatch beside the cursor with the color under it.
        if (m_point) return;
        const QColor c = colorAt(m_pos);
        if (!c.isValid()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRect box(m_pos + QPoint(16, 16), QSize(96, 34));
        p.setPen(QColor(0, 0, 0, 120));
        p.setBrush(palette().window());
        p.drawRoundedRect(box, 5, 5);
        p.setBrush(c);
        p.drawRect(QRect(box.topLeft() + QPoint(6, 6), QSize(22, 22)));
        p.setPen(palette().text().color());
        p.drawText(box.adjusted(34, 0, 0, 0), Qt::AlignVCenter, c.name().toUpper());
    }

private:
    QImage m_shot;
    QPoint m_pos;
    std::function<void(const QColor &)> m_done;
    std::function<void(const QPoint &)> m_point;
};

} // namespace

void pickPointFromWindow(QWidget *window, std::function<void(const QPoint &)> done)
{
    if (window) new EyedropperOverlay(window, {}, std::move(done));
}

void pickColorFromWindow(QWidget *window, std::function<void(const QColor &)> done)
{
    if (window) new EyedropperOverlay(window, std::move(done));
}

// ---------------- Gallery ----------------
namespace {
// Gallery items as rounded tiles: a soft border, a light lift on hover, and an
// accent ring around the current choice.
class TileDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const bool dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark || uiText().lightness() > 128;
        const QRectF r = QRectF(opt.rect).adjusted(2.5, 2.5, -2.5, -2.5);
        const bool sel = opt.state & QStyle::State_Selected, hover = opt.state & QStyle::State_MouseOver;
        QColor bg = dark ? QColor(0x2a, 0x2f, 0x37) : QColor(Qt::white);
        QColor border = dark ? QColor(0x3a, 0x40, 0x4a) : QColor(0xdf, 0xe2, 0xe8);
        if (hover) border = dark ? QColor(0x5a, 0x61, 0x6d) : QColor(0xb8, 0xbe, 0xc8);
        p->setPen(QPen(sel ? uiAccent() : border, sel ? 2 : 1));
        p->setBrush(bg);
        p->drawRoundedRect(r, 7, 7);
        const QIcon ic = idx.data(Qt::DecorationRole).value<QIcon>();
        const QRect ir = r.adjusted(4, 4, -4, -4).toRect();
        ic.paint(p, ir, Qt::AlignCenter, QIcon::Normal);
        p->restore();
    }
};
} // namespace

Gallery::Gallery(const QSize &itemSize, int visibleColumns, QWidget *parent) : QFrame(parent), m_itemSize(itemSize), m_cols(visibleColumns)
{
    setFrameShape(QFrame::NoFrame);
    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(4);
    m_list = new QListWidget(this);
    m_list->setViewMode(QListView::IconMode);
    m_list->setFlow(QListView::LeftToRight);
    m_list->setWrapping(true);
    m_list->setMovement(QListView::Static);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setIconSize(itemSize);
    m_list->setGridSize(itemSize + QSize(14, 14));
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setFocusPolicy(Qt::TabFocus);   // the keyboard reaches it; a click leaves the focus in the text
    m_list->setAccessibleName(tr("Gallery"));
    m_list->setAccessibleDescription(tr("Choose from the gallery: the arrow keys move in it, and Enter chooses."));
    m_list->setWhatsThis(tr("Choose from the gallery: the arrow keys move in it, and Enter chooses."));
    m_list->installEventFilter(this);
    m_list->viewport()->installEventFilter(this);
    m_list->setMouseTracking(true);
    m_list->setStyleSheet(QStringLiteral("QListWidget{background:transparent; border:none;}"));
    m_list->setItemDelegate(new TileDelegate(m_list));
    const int rowH = itemSize.height() + 14;
    m_list->setFixedSize((itemSize.width() + 14) * visibleColumns + 6, rowH * std::max(1, 66 / rowH) + 2);
    h->addWidget(m_list);
    auto *side = new QVBoxLayout();
    side->setSpacing(3);
    side->setContentsMargins(0, 1, 0, 1);
    auto mk = [&](const QString &ic, const QString &tip, std::function<void()> fn) {
        auto *b = new QToolButton(this);
        b->setIcon(icon(ic));
        b->setIconSize(QSize(12, 12));
        b->setAutoRaise(true);
        b->setFixedSize(20, std::max(18, (m_list->height() - 6) / 3));
        b->setToolTip(jp::plainToolTip(tip));
        b->setAccessibleName(tip);
        b->setFocusPolicy(Qt::TabFocus);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QStringLiteral("QToolButton{border:none; border-radius:6px; background:transparent;}"
                                        "QToolButton:hover{background:rgba(127,127,127,0.18);}"));
        connect(b, &QToolButton::clicked, this, fn);
        side->addWidget(b);
    };
    mk("chevron-up", tr("Previous row"), [this] { scroll(-1); });
    mk("chevron-down", tr("Next row"), [this] { scroll(1); });
    mk("layout-grid", tr("Show all"), [this] { openMore(); });
    h->addLayout(side);
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) { Q_EMIT activated(it->data(Qt::UserRole).toString()); });
}

void Gallery::setItems(const QVector<GalleryItem> &items)
{
    m_items = items;
    m_list->clear();
    for (const auto &g : items) {
        auto *it = new QListWidgetItem(g.icon, QString());
        it->setToolTip(jp::plainToolTip(g.tip));
        it->setData(Qt::AccessibleTextRole, g.tip);
        it->setData(Qt::UserRole, g.id);
        it->setSizeHint(m_itemSize + QSize(14, 14));
        m_list->addItem(it);
        if (g.id == m_current) it->setSelected(true);
    }
}

void Gallery::setTitle(const QString &title)
{
    setAccessibleName(title);
    m_list->setAccessibleName(title);
}

bool Gallery::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_list && e->type() == QEvent::KeyPress) {
        const int k = static_cast<QKeyEvent *>(e)->key();
        if ((k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Space) && m_list->currentItem()) {
            Q_EMIT activated(m_list->currentItem()->data(Qt::UserRole).toString());
            return true;
        }
    }
    if (o == m_list->viewport() && (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick)) m_pressed = true;
    if (o == m_list->viewport() && e->type() == QEvent::MouseButtonRelease) {
        // (the click is told while the list handles the release, which comes after this: its tiles are made again once that is over)
        QMetaObject::invokeMethod(this, [this] {
            m_pressed = false;
            if (m_stale) refresh();
        }, Qt::QueuedConnection);
    }
    return QFrame::eventFilter(o, e);
}

void Gallery::reload()
{
    m_stale = false;
    if (m_drawnWith) m_lastDrawnWith = m_drawnWith();
    if (m_provider) setItems(m_provider());
}

QByteArray schemeKey(const ColorScheme &scheme)
{
    QByteArray key;
    for (const QColor &c : scheme.c) key += QByteArray::number(c.rgba(), 16) + ' ';
    return key;
}

bool Gallery::changed() const { return m_drawnWith && !m_items.isEmpty() && m_drawnWith() != m_lastDrawnWith; }

void Gallery::refreshChanged(QWidget *window)
{
    if (!window) return;
    for (Gallery *g : window->findChildren<Gallery *>())
        if (g->isVisible() && g->changed()) g->refresh();
}

void Gallery::refresh()
{
    m_stale = true;
    if (m_pressed || !isVisible()) return;
    const QString at = m_list->currentItem() ? m_list->currentItem()->data(Qt::UserRole).toString() : QString();
    const int scrolled = m_list->verticalScrollBar()->value();
    reload();
    for (int i = 0; i < m_list->count() && !at.isEmpty(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toString() == at) {
            m_list->setCurrentRow(i, QItemSelectionModel::NoUpdate);
            break;
        }
    m_list->doItemsLayout();   // (the room to scroll in is known once the tiles are laid out)
    m_list->verticalScrollBar()->setValue(scrolled);
}

void Gallery::showEvent(QShowEvent *e)
{
    QFrame::showEvent(e);
    if (m_stale || changed()) refresh();
    else if (m_items.isEmpty()) reload();
}

void Gallery::setCurrent(const QString &id)
{
    m_current = id;
    for (int i = 0; i < m_list->count(); ++i) m_list->item(i)->setSelected(m_list->item(i)->data(Qt::UserRole).toString() == id);
}

void Gallery::scroll(int dir)
{
    m_list->verticalScrollBar()->setValue(m_list->verticalScrollBar()->value() + dir * (m_itemSize.height() + 14));
}

void Gallery::openMore()
{
    const QVector<GalleryItem> items = m_provider ? m_provider() : m_items;
    galleryPopup(items, m_itemSize, m_moreCols > 0 ? m_moreCols : std::max(m_cols, std::min(8, int(std::ceil(std::sqrt(double(items.size())))) + 2)), m_footer,
                 [this](const QString &id) { Q_EMIT activated(id); }, this, m_moreCols > 0);
}

namespace {
// A gallery list that shows no picture as the current one (no focus outline) until the mouse or a key moves into it: the list has a current item from the start, for the keys to move from,
// but it is not drawn until then.
class QuietUntilUsed : public QStyledItemDelegate {
public:
    explicit QuietUntilUsed(QListWidget *list) : QStyledItemDelegate(list), m_list(list)
    {
        list->installEventFilter(this);
        list->viewport()->installEventFilter(this);
        list->setMouseTracking(true);
    }
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (!m_used && (e->type() == QEvent::KeyPress || e->type() == QEvent::MouseMove || e->type() == QEvent::MouseButtonPress)) {
            m_used = true;
            m_list->viewport()->update();
        }
        return false;
    }
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (!m_used) option->state &= ~(QStyle::State_HasFocus | QStyle::State_MouseOver);
    }

private:
    QListWidget *m_list;
    bool m_used = false;
};

// Enter, Return or Space on a gallery list picks its current tile.
class PickOnEnter : public QObject {
public:
    PickOnEnter(QListWidget *list, std::function<void(const QString &)> pick) : QObject(list), m_list(list), m_pick(std::move(pick)) { list->installEventFilter(this); }
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() != QEvent::KeyPress) return false;
        const int k = static_cast<QKeyEvent *>(e)->key();
        if ((k != Qt::Key_Return && k != Qt::Key_Enter && k != Qt::Key_Space) || !m_list->currentItem()) return false;
        m_pick(m_list->currentItem()->data(Qt::UserRole).toString());
        return true;
    }

private:
    QListWidget *m_list;
    std::function<void(const QString &)> m_pick;
};
} // namespace

QFrame *galleryPopup(const QVector<GalleryItem> &items, const QSize &itemSize, int columns, const QList<QAction *> &footer,
                     const std::function<void(const QString &)> &onPick, QWidget *parent, bool fitGrid)
{
    Q_UNUSED(fitGrid);   // (every list is as tall as its rows, bar or no bar)
    auto *pop = new QFrame(parent, Qt::Popup);
    pop->setAttribute(Qt::WA_DeleteOnClose);
    pop->setFrameShape(QFrame::StyledPanel);
    auto *outer = new QVBoxLayout(pop);
    outer->setContentsMargins(4, 4, 4, 4);
    outer->setSpacing(2);
    // The sections go in a scrolling area, so that a gallery higher than the screen scrolls and its lists are never squeezed under the title below them.
    auto *scroll = new QScrollArea(pop);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setFocusPolicy(Qt::NoFocus);   // (the lists take the keys; the area is no Tab stop)
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    auto *body = new QWidget;
    body->setAutoFillBackground(false);
    scroll->setWidget(body);
    outer->addWidget(scroll);
    auto *v = new QVBoxLayout(body);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);
    QString group = QStringLiteral("\x01");
    QListWidget *list = nullptr;
    int totalRows = 0;
    auto newList = [&]() {
        list = new QListWidget(pop);
        list->setViewMode(QListView::IconMode);
        list->setMovement(QListView::Static);
        list->setResizeMode(QListView::Adjust);
        list->setIconSize(itemSize);
        list->setGridSize(itemSize + QSize(8, 8));
        list->setFrameShape(QFrame::NoFrame);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);   // (the list is as tall as its rows; a bar made while it is laid out would take a column)
        list->setFixedWidth((itemSize.width() + 8) * columns + 6);
        QObject::connect(list, &QListWidget::itemClicked, pop, [pop, onPick](QListWidgetItem *it) {
            const QString id = it->data(Qt::UserRole).toString();
            pop->close();
            onPick(id);
        });
        list->setItemDelegate(new QuietUntilUsed(list));
        new PickOnEnter(list, [pop, onPick](const QString &id) {
            pop->close();
            onPick(id);
        });
        v->addWidget(list);
    };
    // A category is one section, however the caller ordered its items: sections come in the order their first item appears, and the items keep their order within one.
    QStringList sectionOrder;
    for (const auto &g : items)
        if (!sectionOrder.contains(g.group)) sectionOrder << g.group;
    QVector<GalleryItem> grouped;
    grouped.reserve(items.size());
    for (const QString &name : sectionOrder)
        for (const auto &g : items)
            if (g.group == name) grouped << g;
    QHash<QListWidget *, int> counts;
    for (const auto &g : grouped) {
        if (g.group != group) {
            group = g.group;
            if (!group.isEmpty()) {
                auto *l = new QLabel(group, pop);
                QFont f = l->font();
                f.setBold(true);
                l->setFont(f);
                l->setStyleSheet(QStringLiteral("padding:3px 2px;"));
                v->addWidget(l);
            }
            newList();
        }
        if (!list) newList();
        auto *it = new QListWidgetItem(g.icon, QString());
        it->setToolTip(jp::plainToolTip(g.tip));
        it->setData(Qt::AccessibleTextRole, g.tip);
        it->setData(Qt::UserRole, g.id);
        list->addItem(it);
        ++counts[list];
    }
    for (auto it = counts.begin(); it != counts.end(); ++it) {
        // (The height a list needs is read from its own layout: the bottom of its last picture, as the style and theme in use lay them out.)
        QListWidget *l = it.key();
        l->resize(l->minimumWidth(), 100);
        l->doItemsLayout();
        const int bottom = l->count() ? l->visualItemRect(l->item(l->count() - 1)).bottom() + 1 : 0;
        l->setFixedHeight(bottom + 2 * l->frameWidth() + 4);
        const int rows = (bottom + l->gridSize().height() - 1) / l->gridSize().height();
        totalRows += rows;
    }
    int footerHeight = 0;
    for (QAction *a : footer) {
        auto *b = new QPushButton(a->icon(), a->text(), pop);
        b->setFlat(true);
        b->setStyleSheet(QStringLiteral("text-align:left; padding:4px 6px;"));
        QObject::connect(b, &QPushButton::clicked, pop, [a, pop] { pop->close(); a->trigger(); });
        outer->addWidget(b);
        footerHeight += b->sizeHint().height() + outer->spacing();
    }
    const QRect screen = parent->screen() ? parent->screen()->availableGeometry() : QRect(0, 0, 1920, 1080);
    // The sections are as high as they need, up to what the screen leaves; a taller gallery scrolls.
    // (A title's style sheet adds padding to its size: the widgets are polished before the layout is asked, or the area comes out short and the last section is cut.)
    for (QWidget *c : body->findChildren<QWidget *>()) c->ensurePolished();
    v->invalidate();
    const QSize need = v->totalSizeHint();
    const int room = std::max(100, screen.height() - 60 - footerHeight - outer->contentsMargins().top() - outer->contentsMargins().bottom());
    int barWidth = 0;
    if (need.height() > room) {
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        barWidth = std::max(scroll->verticalScrollBar()->sizeHint().width(), scroll->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, scroll));
    }
    scroll->setFixedSize(need.width() + barWidth, std::min(need.height(), room));
    pop->adjustSize();
    QPoint p = parent->mapToGlobal(QPoint(0, parent->height()));
    if (p.x() + pop->width() > screen.right()) p.setX(screen.right() - pop->width());
    if (p.y() + pop->height() > screen.bottom()) p.setY(std::max(screen.top(), screen.bottom() - pop->height()));
    pop->move(p);
    pop->show();
    if (auto *first = pop->findChild<QListWidget *>()) {
        first->setFocus(Qt::PopupFocusReason);
        // (No picture is the current one until the mouse or a key moves into the list: nothing is drawn as chosen; an arrow key then starts from the first.)
    }
    Q_UNUSED(totalRows);
    return pop;
}

QSize GalleryButton::sizeHint() const { return m_large ? largeRibbonButtonHint(this) : QToolButton::sizeHint(); }
QSize GalleryButton::minimumSizeHint() const { return m_large ? largeRibbonButtonHint(this) : QToolButton::minimumSizeHint(); }
void GalleryButton::paintEvent(QPaintEvent *e)
{
    if (m_large) paintLargeRibbonButton(this);
    else QToolButton::paintEvent(e);
}
bool GalleryButton::event(QEvent *e)
{
    if (m_large && (e->type() == QEvent::HoverEnter || e->type() == QEvent::HoverLeave)) update();
    return QToolButton::event(e);
}

GalleryButton::GalleryButton(const QIcon &ic, const QString &text, const QSize &itemSize, int columns, bool large, QWidget *parent)
    : QToolButton(parent), m_itemSize(itemSize), m_cols(columns)
{
    setIcon(ic);
    setText(text);
    setAccessibleName(text);
    setAccessibleDescription(tr("Opens a gallery to choose from: the arrow keys move in it, and Enter chooses."));
    // plain: reviewed: the control's own strings
    setWhatsThis(accessibleDescription());
    setAutoRaise(true);
    setFocusPolicy(Qt::TabFocus);   // the keyboard reaches it; a click leaves the focus in the text
    setPopupMode(QToolButton::InstantPopup);
    m_large = large;
    if (large) {
        setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        setIconSize(QSize(30, 30));
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    } else {
        setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        setIconSize(QSize(16, 16));
        setFixedHeight(24);
    }
    auto *menu = new QMenu(this);
    setMenu(menu);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        QTimer::singleShot(0, menu, &QMenu::close);
        QTimer::singleShot(0, this, &GalleryButton::openGrid);
    });
}

void GalleryButton::openGrid()
{
    if (!m_provider) return;
    galleryPopup(m_provider(), m_itemSize, m_cols, m_footer, [this](const QString &id) { Q_EMIT activated(id); }, this);
}

// ---------------- FontCombo ----------------
// Each font's name is drawn in that font, scaled so every name has the same
// capital height (fonts vary wildly at a fixed point size) and centered on
// that cap height rather than on the font's own ascent and descent, which
// some fonts set far too large. Symbol fonts, and fonts that can't draw
// their own name, show the name in the interface font with a sample of
// their glyphs beside it.
namespace {
struct FontPreview {
    bool useUi = true;     // draw the name in the interface font
    bool symbol = false;   // also show a glyph sample
    qreal pixel = 0;       // pixel size giving the target cap height
};

FontPreview fontPreview(const QString &fam, qreal targetCap)
{
    static QHash<QString, FontPreview> cache;
    const QString key = fam + QLatin1Char('|') + QString::number(targetCap, 'f', 2);
    auto it = cache.constFind(key);
    if (it != cache.constEnd()) return *it;
    FontPreview pv;
    if (!fam.isEmpty()) {
        const auto ws = QFontDatabase::writingSystems(fam);
        pv.symbol = ws.contains(QFontDatabase::Symbol);
        const bool latin = ws.contains(QFontDatabase::Latin);
        QFont f(fam);
        f.setPixelSize(100);
        const QFontMetricsF fm(f);
        bool drawsName = QFontInfo(f).family().compare(fam, Qt::CaseInsensitive) == 0 || QFontInfo(f).exactMatch();
        for (const QChar c : fam)
            if (!c.isSpace() && !fm.inFont(c)) { drawsName = false; break; }
        const qreal cap = fm.inFont(QLatin1Char('H')) ? fm.tightBoundingRect(QStringLiteral("H")).height() : 0;
        if (!pv.symbol && latin && drawsName && cap > 20 && cap < 200) {
            pv.useUi = false;
            pv.pixel = qBound(targetCap * 1.1, 100.0 * targetCap / cap, targetCap * 2.4);
        }
    }
    cache.insert(key, pv);
    return pv;
}
} // namespace

class FontDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    static qreal targetCap(const QFont &ui) { return QFontMetricsF(ui).capHeight() * 1.35; }
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        QStyleOptionViewItem o = opt;
        initStyleOption(&o, idx);
        const QString fam = idx.data(Qt::UserRole + 1).toString();
        const bool header = idx.data(Qt::UserRole + 2).toBool();
        p->save();
        p->setClipRect(o.rect);
        p->setRenderHint(QPainter::Antialiasing);
        p->setRenderHint(QPainter::TextAntialiasing);
        if (header) {
            QFont f = o.font;
            f.setBold(true);
            f.setPointSizeF(f.pointSizeF() * 0.9);
            p->setFont(f);
            QColor c = o.palette.text().color();
            c.setAlphaF(0.6);
            p->setPen(c);
            p->drawText(o.rect.adjusted(10, 4, 0, 0), Qt::AlignVCenter, idx.data().toString().toUpper());
            p->restore();
            return;
        }
        const bool sel = o.state & (QStyle::State_Selected | QStyle::State_MouseOver);
        if (sel) {
            p->setPen(Qt::NoPen);
            p->setBrush(o.palette.highlight());
            p->drawRoundedRect(QRectF(o.rect).adjusted(3, 1, -3, -1), 6, 6);
        }
        const QColor ink = sel ? o.palette.highlightedText().color() : o.palette.text().color();
        const qreal cap = targetCap(o.font);
        const FontPreview pv = fontPreview(fam, cap);
        const QRectF r = QRectF(o.rect).adjusted(10, 0, -6, 0);
        const QString name = idx.data().toString();
        if (pv.useUi) {
            QFont ui = o.font;
            ui.setPointSizeF(o.font.pointSizeF() * 1.1);
            const QFontMetricsF um(ui);
            qreal nameRight = r.right();
            if (pv.symbol && !fam.isEmpty()) {
                // A sample of what the font draws, right-aligned and muted.
                QFont sf(fam);
                sf.setPixelSize(qRound(cap * 1.6));
                const QString sample = QStringLiteral("AaBbCc");
                const qreal sw = QFontMetricsF(sf).horizontalAdvance(sample);
                const qreal sampleW = qMin(sw, r.width() * 0.4);
                QColor mc = ink;
                mc.setAlphaF(sel ? 0.85 : 0.55);
                p->setFont(sf);
                p->setPen(mc);
                p->drawText(QRectF(r.right() - sampleW, r.top(), sampleW, r.height()), Qt::AlignVCenter | Qt::AlignRight, sample);
                nameRight = r.right() - sampleW - 8;
            }
            p->setFont(ui);
            p->setPen(ink);
            const qreal base = r.center().y() + um.capHeight() / 2;
            p->drawText(QPointF(r.left(), base), um.elidedText(name, Qt::ElideRight, nameRight - r.left()));
        } else {
            QFont f(fam);
            f.setPixelSize(qMax(1, qRound(pv.pixel)));
            f.setHintingPreference(QFont::PreferNoHinting);
            const QFontMetricsF fm(f);
            p->setFont(f);
            p->setPen(ink);
            const qreal base = r.center().y() + cap / 2;
            p->drawText(QPointF(r.left(), base), fm.elidedText(name, Qt::ElideRight, r.width()));
        }
        p->restore();
    }
    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override
    {
        const bool header = i.data(Qt::UserRole + 2).toBool();
        const int h = qRound(targetCap(o.font) * 2.9);
        return QSize(QStyledItemDelegate::sizeHint(o, i).width(), header ? h : h);
    }
};

namespace {
// Before Enter reaches the box: letters typed that are a whole font name (in any case) stay that font, though the box has completed them to a longer one (Arial to Arial Black).
class WholeNameOnEnter : public QObject {
public:
    WholeNameOnEnter(QComboBox *box, QLineEdit *edit) : QObject(edit), m_box(box), m_edit(edit) {}
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() != QEvent::KeyPress) return false;
        const int k = static_cast<QKeyEvent *>(e)->key();
        if (k != Qt::Key_Return && k != Qt::Key_Enter) return false;
        const bool completed = m_edit->hasSelectedText() && m_edit->selectionEnd() == m_edit->text().size();
        const QString typed = completed ? m_edit->text().left(m_edit->selectionStart()) : m_edit->text();
        if (typed.trimmed().isEmpty()) return false;
        QAbstractItemModel *m = m_box->model();
        for (int i = 0; i < m->rowCount(); ++i) {
            const QString fam = m->index(i, 0).data(Qt::UserRole).toString();
            if (fam.isEmpty() || fam.startsWith(QLatin1Char('+')) || fam.compare(typed.trimmed(), Qt::CaseInsensitive) != 0) continue;
            m_edit->setText(fam);
            break;
        }
        return false;
    }

private:
    QComboBox *m_box;
    QLineEdit *m_edit;
};
} // namespace

FontCombo::FontCombo(QWidget *parent) : QComboBox(parent)
{
    setAccessibleName(tr("Font"));
    setAccessibleDescription(tr("Type or choose the font of the selected text."));
    // plain: reviewed: the control's own strings
    setWhatsThis(accessibleDescription());
    setEditable(true);
    setInsertPolicy(QComboBox::NoInsert);
    setMinimumWidth(150);
    setMaximumWidth(170);
    setMaxVisibleItems(18);
    setItemDelegate(new FontDelegate(this));
    lineEdit()->installEventFilter(new WholeNameOnEnter(this, lineEdit()));
    populate();
    // The list is made again when fonts are added (the bundled ones come after the window is built): once, however many are added.
    connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, this, [this] {
        if (m_refill) return;
        m_refill = true;
        QTimer::singleShot(0, this, [this] {
            m_refill = false;
            const QString keep = currentText();
            populate();
            setEditText(keep);
        });
    });
    auto choose = [this](int i) {
        if (m_updating || i < 0) return;
        const QString fam = itemData(i, Qt::UserRole).toString();
        if (!fam.isEmpty()) {
            rememberFamily(fam);
            Q_EMIT familyChosen(fam);
        }
    };
    connect(this, QOverload<int>::of(&QComboBox::activated), this, choose);
    connect(lineEdit(), &QLineEdit::returnPressed, this, [this] {
        const QString t = currentText().trimmed();
        if (!t.isEmpty() && !m_updating) {
            rememberFamily(t);
            Q_EMIT familyChosen(t);
        }
    });
}

// The fonts chosen last (the most recent first), kept between runs and listed above all the fonts; the scheme fonts are not among them.
void FontCombo::rememberFamily(const QString &family)
{
    if (family.startsWith(QLatin1Char('+')) || !visibleFontFamilies().contains(family)) return;
    QStringList recent = Settings::get().value(QStringLiteral("fonts/recent")).toStringList();
    recent.removeAll(family);
    recent.prepend(family);
    while (recent.size() > 5) recent.removeLast();
    Settings::get().setValue(QStringLiteral("fonts/recent"), recent);
    const QString keep = currentText();
    populate();
    setEditText(keep);
}

void FontCombo::populate()
{
    m_updating = true;
    clear();
    // The items are made apart and given to the model at once (one change for the combo to follow, not three per font).
    QList<QStandardItem *> items;
    auto add = [&](const QString &text, const QString &value, const QString &fam, bool header = false) {
        auto *item = new QStandardItem(text);
        item->setData(value, Qt::UserRole);
        item->setData(fam, Qt::UserRole + 1);
        item->setData(header, Qt::UserRole + 2);
        if (header) item->setData(0, Qt::UserRole - 1);   // disabled
        items << item;
    };
    add(tr("Scheme Fonts"), QString(), QString(), true);
    add(m_heading.isEmpty() ? QStringLiteral("+Headings") : m_heading + QStringLiteral(" (Headings)"), QStringLiteral("+Heading"), m_heading);
    add(m_body.isEmpty() ? QStringLiteral("+Body") : m_body + QStringLiteral(" (Body)"), QStringLiteral("+Body"), m_body);
    const QStringList recent = Settings::get().value(QStringLiteral("fonts/recent")).toStringList();
    if (!recent.isEmpty()) {
        add(tr("Recently Used"), QString(), QString(), true);
        for (const QString &f : recent) add(f, f, f);
    }
    add(tr("All Fonts"), QString(), QString(), true);
    // (Which families are listed is asked of the font database once for each state of it: it is slow, and the same for every list.)
    static QHash<QString, bool> listed;
    static int listedGeneration = -1;
    if (listedGeneration != fontGeneration()) {
        listed.clear();
        listedGeneration = fontGeneration();
    }
    QStringList fams = visibleFontFamilies();
    fams.removeDuplicates();
    for (const QString &f : fams) {
        auto at = listed.find(f);
        if (at == listed.end()) {
            // Old bitmap and vector fonts (Modern, Roman, Script, Small Fonts...)
            // can't be scaled for print, so they aren't listed.
            const bool shown = !(QFontDatabase::isPrivateFamily(f) || f.startsWith('.')) && QFontDatabase::isSmoothlyScalable(f);
            at = listed.insert(f, shown);
        }
        if (at.value()) add(f, f, f);
    }
    if (auto *m = qobject_cast<QStandardItemModel *>(model())) {
        m->invisibleRootItem()->appendRows(items);
    } else {
        for (QStandardItem *item : items) {
            addItem(item->text());
            for (const int role : {int(Qt::UserRole), int(Qt::UserRole) + 1, int(Qt::UserRole) + 2, int(Qt::UserRole) - 1})
                if (item->data(role).isValid()) setItemData(count() - 1, item->data(role), role);
            delete item;
        }
    }
    m_updating = false;
}

void FontCombo::setSchemeFonts(const QString &heading, const QString &body)
{
    if (heading == m_heading && body == m_body) return;
    m_heading = heading;
    m_body = body;
    const QString keep = currentText();
    populate();
    setEditText(keep);
}

void FontCombo::setCurrentFamily(const QString &family)
{
    m_updating = true;
    if (!lineEdit()->hasFocus()) setEditText(family);
    m_updating = false;
}

// ---------------- SizeCombo ----------------
SizeCombo::SizeCombo(QWidget *parent) : QComboBox(parent)
{
    setAccessibleName(tr("Font Size"));
    setAccessibleDescription(tr("Type or choose the size, in points, of the selected text."));
    // plain: reviewed: the control's own strings
    setWhatsThis(accessibleDescription());
    setEditable(true);
    setInsertPolicy(QComboBox::NoInsert);
    setFixedWidth(70);
    for (int s : {6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72, 96, 120, 144, 200, 288}) addItem(QString::number(s));
    auto emitSize = [this] {
        if (m_updating) return;
        bool ok = false;
        const double v = currentText().trimmed().toDouble(&ok);
        if (ok && v > 0 && v <= 1638) Q_EMIT sizeChosen(v);
    };
    connect(this, QOverload<int>::of(&QComboBox::activated), this, emitSize);
    connect(lineEdit(), &QLineEdit::returnPressed, this, emitSize);
}

void SizeCombo::setSize(double pt)
{
    m_updating = true;
    if (!lineEdit()->hasFocus()) setEditText(pt > 0 ? QString::number(std::round(pt * 1000) / 1000) : QString());   // up to three decimals
    m_updating = false;
}

// ---------------- DecimalSpin ----------------
DecimalSpin::DecimalSpin(QWidget *parent) : QDoubleSpinBox(parent) { setDecimals(6); }

QString DecimalSpin::textFromValue(double v) const
{
    QLocale l = locale();
    l.setNumberOptions(QLocale::OmitGroupSeparator);
    QString n = l.toString(v, 'f', 3);
    if (n.contains(l.decimalPoint())) {
        while (n.endsWith('0')) n.chop(1);
        if (n.endsWith(l.decimalPoint())) n.chop(l.decimalPoint().size());
    }
    return n;
}

// ---------------- MeasureSpin ----------------
// Values are points, kept to six places so measurements typed to three
// decimals in any unit come back exactly.
MeasureSpin::MeasureSpin(QWidget *parent) : QDoubleSpinBox(parent)
{
    setRange(0, 72 * 240);
    setDecimals(6);
    setSingleStep(9);
    setKeyboardTracking(false);
    setFixedWidth(86);
    setAccelerated(true);
}

QString MeasureSpin::textFromValue(double v) const
{
    if (!m_pointsOnly) return Settings::get().format(v, 3);
    QString n = QString::number(v, 'f', 2);
    if (n.contains(QLatin1Char('.'))) {
        while (n.endsWith(QLatin1Char('0'))) n.chop(1);
        if (n.endsWith(QLatin1Char('.'))) n.chop(1);
    }
    return n.replace(QLatin1Char('.'), jp::systemLocale().decimalPoint) + QStringLiteral(" pt");
}

// (In points-only mode a number with no unit mark is points: the mark is put on for the reading.)
static QString withPointMark(const QString &text, bool pointsOnly)
{
    const QString t = text.trimmed();
    return pointsOnly && !t.isEmpty() && (t.back().isDigit() || t.endsWith(jp::systemLocale().decimalPoint) || t.back() == QLatin1Char('.')) ? t + QStringLiteral(" pt") : text;
}

double MeasureSpin::valueFromText(const QString &text) const
{
    double pt = 0;
    return Settings::get().parse(withPointMark(text, m_pointsOnly), &pt) ? pt : value();
}

QValidator::State MeasureSpin::validate(QString &input, int &) const
{
    double pt;
    if (Settings::get().parse(withPointMark(input, m_pointsOnly), &pt)) return QValidator::Acceptable;
    return QValidator::Intermediate;
}

void MeasureSpin::setPointsOnly(bool on)
{
    m_pointsOnly = on;
    if (!on) return;
    setRange(0, 1584);   // (22 inches: the most a paragraph's space is set to, as the file formats keep it)
    setSingleStep(6);
    ensurePolished();
    // Room for a wide value ("888.88 pt") by the box's own font and style, not a number of pixels. It is a least width, so a row of the ribbon that sizes its boxes to what they
    // show makes it wider, never narrower.
    QStyleOptionSpinBox opt;
    opt.initFrom(this);
    opt.rect = QRect(0, 0, 400, 24);
    opt.frame = hasFrame();
    opt.buttonSymbols = buttonSymbols();
    opt.subControls = QStyle::SC_All;
    const int around = 400 - style()->subControlRect(QStyle::CC_SpinBox, &opt, QStyle::SC_SpinBoxEditField, this).width();
    setMaximumWidth(QWIDGETSIZE_MAX);
    setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("888.88 pt")) + around + 8);
}

void MeasureSpin::setPoints(double pt)
{
    if (hasFocus()) return;
    const QSignalBlocker b(this);
    setValue(pt);
}

// ---------------- TableGrid ----------------
TableGrid::TableGrid(QWidget *parent) : QFrame(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Table size"));
    setAccessibleDescription(tr("Arrow keys choose rows and columns; Enter inserts the table."));
}

void TableGrid::keyPressEvent(QKeyEvent *e)
{
    const int rows = std::max(1, m_rows), cols = std::max(1, m_cols);
    switch (e->key()) {
    case Qt::Key_Right: m_cols = std::min(10, cols + (m_cols ? 1 : 0)); m_rows = rows; break;
    case Qt::Key_Left: m_cols = std::max(1, cols - 1); m_rows = rows; break;
    case Qt::Key_Down: m_rows = std::min(8, rows + (m_rows ? 1 : 0)); m_cols = cols; break;
    case Qt::Key_Up: m_rows = std::max(1, rows - 1); m_cols = cols; break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        mousePressEvent(nullptr);
        return;
    default:
        QFrame::keyPressEvent(e);
        return;
    }
    setAccessibleName(tr("Table size: %1 by %2").arg(m_rows).arg(m_cols));
    update();
}

QSize TableGrid::sizeHint() const { return QSize(10 * 20 + 4, 8 * 20 + 26); }

void TableGrid::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setPen(palette().text().color());
    p.drawText(QRect(4, 0, width(), 20), Qt::AlignVCenter,
               m_rows ? tr("%1 × %2 Table").arg(m_cols).arg(m_rows) : tr("Insert Table"));
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 10; ++c) {
            const QRect cell(2 + c * 20, 22 + r * 20, 17, 17);
            const bool on = r < m_rows && c < m_cols;
            p.fillRect(cell, on ? QColor(255, 210, 160) : palette().base().color());
            p.setPen(on ? QColor(220, 120, 40) : QColor(150, 150, 150));
            p.drawRect(cell.adjusted(0, 0, -1, -1));
        }
}

void TableGrid::mouseMoveEvent(QMouseEvent *e)
{
    m_cols = std::clamp(int((e->position().x() - 2) / 20) + 1, 1, 10);
    m_rows = std::clamp(int((e->position().y() - 22) / 20) + 1, 1, 8);
    update();
}

void TableGrid::mousePressEvent(QMouseEvent *)
{
    if (m_rows && m_cols) Q_EMIT picked(m_rows, m_cols);
    if (QWidget *w = window(); w && (w->windowFlags() & Qt::Popup)) w->close();
}

QColor colorsDialog(QWidget *parent, const QColor &current, const QString &title)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    auto *v = new QVBoxLayout(&dlg);
    auto *tabs = new QTabWidget(&dlg);
    v->addWidget(tabs);
    QColor chosen = current.isValid() ? current : QColor(Qt::black);
    bool syncing = false;

    // Standard: grays, then twelve hues from light to dark.
    auto *stdPage = new QWidget();
    auto *grid = new QGridLayout(stdPage);
    grid->setSpacing(2);
    QVector<QToolButton *> stdButtons;
    auto addSwatch = [&](const QColor &c, int row, int col) {
        auto *b = new QToolButton(stdPage);
        b->setFixedSize(22, 22);
        b->setAutoRaise(true);
        b->setCheckable(true);
        b->setToolTip(jp::plainToolTip(c.name().toUpper()));
        b->setStyleSheet(QStringLiteral("QToolButton{background:%1;border:1px solid #888;} QToolButton:checked{border:2px solid palette(highlight);}").arg(c.name()));
        b->setProperty("jpColor", c);
        grid->addWidget(b, row, col);
        stdButtons << b;
    };
    for (int i = 0; i < 12; ++i) addSwatch(QColor::fromHsvF(0, 0, 1.0 - i / 11.0), 0, i);
    for (int h = 0; h < 12; ++h)
        for (int l = 0; l < 7; ++l) addSwatch(QColor::fromHslF(h / 12.0f, 0.85f, 0.88f - l * 0.11f), l + 1, h);
    grid->setRowStretch(8, 1);
    tabs->addTab(stdPage, QCoreApplication::translate("Widgets", "Standard"));

    // Custom.
    auto *custom = new QWidget();
    auto *cf = new QFormLayout(custom);
    auto *model = new QComboBox(custom);
    model->addItems({QStringLiteral("RGB"), QStringLiteral("HSL"), QStringLiteral("CMYK")});
    cf->addRow(QCoreApplication::translate("Widgets", "Color model"), model);
    auto *stack = new QStackedWidget(custom);
    auto spinRow = [](QFormLayout *f, const QString &label, int max) {
        auto *s = new QSpinBox();
        s->setRange(0, max);
        f->addRow(label, s);
        return s;
    };
    auto *rgbPage = new QWidget();
    auto *rf = new QFormLayout(rgbPage);
    rf->setContentsMargins(0, 0, 0, 0);
    QSpinBox *red = spinRow(rf, QCoreApplication::translate("Widgets", "Red:"), 255), *green = spinRow(rf, QCoreApplication::translate("Widgets", "Green:"), 255), *blue = spinRow(rf, QCoreApplication::translate("Widgets", "Blue:"), 255);
    auto *hslPage = new QWidget();
    auto *hf = new QFormLayout(hslPage);
    hf->setContentsMargins(0, 0, 0, 0);
    QSpinBox *hue = spinRow(hf, QCoreApplication::translate("Widgets", "Hue:"), 359), *sat = spinRow(hf, QCoreApplication::translate("Widgets", "Saturation:"), 255), *lum = spinRow(hf, QCoreApplication::translate("Widgets", "Luminance:"), 255);
    auto *cmykPage = new QWidget();
    auto *kf = new QFormLayout(cmykPage);
    kf->setContentsMargins(0, 0, 0, 0);
    auto inkRow = [&](const QString &label) {
        auto *s = new DecimalSpin();
        s->setRange(0, 100);
        s->setDecimals(1);
        s->setSuffix(QStringLiteral("%"));
        kf->addRow(label, s);
        return s;
    };
    DecimalSpin *cyan = inkRow(QCoreApplication::translate("Widgets", "Cyan:")), *magenta = inkRow(QCoreApplication::translate("Widgets", "Magenta:")), *yellow = inkRow(QCoreApplication::translate("Widgets", "Yellow:")),
                *black = inkRow(QCoreApplication::translate("Widgets", "Black:"));
    stack->addWidget(rgbPage);
    stack->addWidget(hslPage);
    stack->addWidget(cmykPage);
    cf->addRow(stack);
    auto *hex = new QLineEdit(custom);
    hex->setMaxLength(7);
    cf->addRow(QCoreApplication::translate("Widgets", "Hex"), hex);
    tabs->addTab(custom, QCoreApplication::translate("Widgets", "Custom"));

    // Transparency, and the new color beside the current one.
    auto *bottom = new QHBoxLayout();
    bottom->addWidget(new QLabel(QCoreApplication::translate("Widgets", "Transparency")));
    auto *clear = new QSpinBox(&dlg);
    clear->setRange(0, 100);
    clear->setSuffix(QStringLiteral("%"));
    bottom->addWidget(clear);
    bottom->addStretch(1);
    auto *preview = plainLabel(new QLabel(&dlg));
    preview->setFixedSize(96, 48);
    bottom->addWidget(preview);
    v->addLayout(bottom);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    v->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    const QColor was = chosen;
    auto refresh = [&](QObject *from) {
        syncing = true;
        const QColor rgb = chosen.toRgb();
        if (from != red && from != green && from != blue) {
            red->setValue(rgb.red());
            green->setValue(rgb.green());
            blue->setValue(rgb.blue());
        }
        if (from != hue && from != sat && from != lum) {
            const QColor h = chosen.toHsl();
            hue->setValue(std::max(0, h.hslHue()));
            sat->setValue(h.hslSaturation());
            lum->setValue(h.lightness());
        }
        if (from != cyan && from != magenta && from != yellow && from != black) {
            const QColor k = chosen.toCmyk();
            cyan->setValue(k.cyanF() * 100);
            magenta->setValue(k.magentaF() * 100);
            yellow->setValue(k.yellowF() * 100);
            black->setValue(k.blackF() * 100);
        }
        if (from != hex) hex->setText(rgb.name().toUpper());
        if (from != clear) clear->setValue(int(std::lround((255 - chosen.alpha()) * 100 / 255.0)));
        for (QToolButton *b : stdButtons) b->setChecked(b->property("jpColor").value<QColor>().rgb() == rgb.rgb() && chosen.spec() != QColor::Cmyk);
        QPixmap pm(preview->size());
        pm.fill(Qt::white);
        {
            QPainter p(&pm);
            for (int y = 0; y < pm.height(); y += 8)
                for (int x = (y / 8) % 2 * 8; x < pm.width(); x += 16) p.fillRect(x, y, 8, 8, QColor(220, 220, 220));
            p.fillRect(QRect(0, 0, pm.width(), pm.height() / 2), chosen);
            p.fillRect(QRect(0, pm.height() / 2, pm.width(), pm.height() - pm.height() / 2), was);
            p.setPen(Qt::gray);
            p.drawRect(pm.rect().adjusted(0, 0, -1, -1));
        }
        preview->setPixmap(pm);
        preview->setToolTip(QCoreApplication::translate("Widgets", "New (top) and current (bottom)"));
        syncing = false;
    };
    auto alpha = [&] { return 255 - int(std::lround(clear->value() * 255 / 100.0)); };
    for (QSpinBox *s : {red, green, blue})
        QObject::connect(s, &QSpinBox::valueChanged, &dlg, [&, s] {
            if (syncing) return;
            chosen = QColor(red->value(), green->value(), blue->value(), alpha());
            refresh(s);
        });
    for (QSpinBox *s : {hue, sat, lum})
        QObject::connect(s, &QSpinBox::valueChanged, &dlg, [&, s] {
            if (syncing) return;
            chosen = QColor::fromHsl(hue->value(), sat->value(), lum->value(), alpha());
            refresh(s);
        });
    for (DecimalSpin *s : {cyan, magenta, yellow, black})
        QObject::connect(s, &QDoubleSpinBox::valueChanged, &dlg, [&, s] {
            if (syncing) return;
            chosen = QColor::fromCmykF(float(cyan->value() / 100), float(magenta->value() / 100), float(yellow->value() / 100),
                                       float(black->value() / 100), alpha() / 255.0f);
            refresh(s);
        });
    QObject::connect(hex, &QLineEdit::textEdited, &dlg, [&] {
        QString t = hex->text().trimmed();
        if (!t.startsWith(QLatin1Char('#'))) t.prepend(QLatin1Char('#'));
        const QColor c(t);
        if (t.size() != 7 || !c.isValid()) return;
        chosen = c;
        chosen.setAlpha(alpha());
        refresh(hex);
    });
    QObject::connect(clear, &QSpinBox::valueChanged, &dlg, [&] {
        if (syncing) return;
        chosen.setAlpha(alpha());
        refresh(clear);
    });
    for (QToolButton *b : stdButtons)
        QObject::connect(b, &QToolButton::clicked, &dlg, [&, b] {
            chosen = b->property("jpColor").value<QColor>();
            chosen.setAlpha(alpha());
            refresh(b);
        });
    QObject::connect(model, &QComboBox::currentIndexChanged, stack, &QStackedWidget::setCurrentIndex);
    if (chosen.spec() == QColor::Cmyk) {
        model->setCurrentIndex(2);
        tabs->setCurrentIndex(1);
    }
    refresh(nullptr);
    if (dlg.exec() != QDialog::Accepted) return QColor();
    return chosen;
}

} // namespace jp
