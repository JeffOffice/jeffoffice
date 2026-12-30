#include "app/themedialogs.h"
#include "app/uistyle.h"

#include "app/plaintext.h"
#include "app/widgets.h"
#include "core/fontfiles.h"
#include "core/style.h"
#include "office/theme.h"
#include "office/drawingml_styleref.h"

#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <cmath>

namespace jp {

using office::Theme;
using office::ThemeColors;
using office::ThemeEffects;
using office::ThemeFonts;

namespace {

// Whether two sets are the same scheme: the ten colors of the text, backgrounds, and accents (the two hyperlink colors are the document's to keep readable, so they may differ).
bool sameScheme(const ThemeColors &a, const ThemeColors &b)
{
    for (int i = 0; i < Theme::Hyperlink; ++i)
        if (a.colors[i] != b.colors[i]) return false;
    return true;
}

bool hasName(const QStringList &names, const QString &name)
{
    for (const QString &n : names)
        if (n.compare(name, Qt::CaseInsensitive) == 0) return true;
    return false;
}

// The names of every set that is built in, in any app: the shared ones, JeffPub's, and the app's own.
QStringList builtinColorNames(const QStringList &reserved)
{
    QStringList out = reserved;
    for (const ThemeColors &c : office::builtinThemeColors()) out << c.name;
    for (const jp::ColorScheme &s : jp::builtinColorSchemes()) out << s.name;
    return out;
}

QStringList builtinFontNames(const QStringList &reserved)
{
    QStringList out = reserved;
    for (const ThemeFonts &f : office::builtinThemeFonts()) out << f.name;
    for (const jp::FontScheme &s : jp::builtinFontSchemes()) out << s.name;
    return out;
}

QStringList namesOf(const QVector<ThemeColors> &sets)
{
    QStringList out;
    for (const ThemeColors &c : sets) out << c.name;
    return out;
}

QStringList namesOfFonts(const QVector<ThemeFonts> &sets)
{
    QStringList out;
    for (const ThemeFonts &c : sets) out << c.name;
    return out;
}

} // namespace

ThemePreview::ThemePreview(QWidget *parent) : QWidget(parent)
{
    m_colors = office::builtinThemeColors().first();
    setObjectName(QStringLiteral("themePreview"));
}

void ThemePreview::setColors(const ThemeColors &colors)
{
    m_colors = colors;
    update();
}

void ThemePreview::setFonts(const QString &heading, const QString &body)
{
    m_heading = heading;
    m_body = body;
    update();
}

void ThemePreview::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRect r = rect().adjusted(1, 1, -1, -1);
    p.fillRect(r, m_colors.colors[Theme::Light1]);
    p.setPen(QColor(0, 0, 0, 60));
    p.drawRect(r);
    // The sample text: a heading in the first dark color, the body in the second, and a link.
    QFont h = m_heading.isEmpty() ? font() : QFont(m_heading), b = m_body.isEmpty() ? font() : QFont(m_body);
    h.setPointSizeF(15);
    h.setBold(true);
    b.setPointSizeF(10);
    const int swatch = std::max(8, (r.width() - 16 - 11 * 4) / 12);
    const int top = r.bottom() - swatch - 8;
    p.setFont(h);
    p.setPen(m_colors.colors[Theme::Dark1]);
    p.drawText(QRect(r.left() + 8, r.top() + 4, r.width() - 16, 24), Qt::AlignLeft | Qt::AlignVCenter, QCoreApplication::translate("jp::ThemeDialogs", "Heading"));
    p.setFont(b);
    p.setPen(m_colors.colors[Theme::Dark2]);
    p.drawText(QRect(r.left() + 8, r.top() + 28, r.width() - 16, 18), Qt::AlignLeft | Qt::AlignVCenter, QCoreApplication::translate("jp::ThemeDialogs", "Body text"));
    p.setPen(m_colors.colors[Theme::Hyperlink]);
    QFont link = b;
    link.setUnderline(true);
    p.setFont(link);
    p.drawText(QRect(r.left() + 80, r.top() + 28, r.width() - 88, 18), Qt::AlignLeft | Qt::AlignVCenter, QCoreApplication::translate("jp::ThemeDialogs", "A link"));
    for (int i = 0; i < Theme::ColorCount; ++i) {
        const QRect s(r.left() + 8 + i * (swatch + 4), top, swatch, swatch);
        p.setPen(QColor(0, 0, 0, 80));
        p.setBrush(m_colors.colors[i]);
        p.drawRect(s);
    }
}

bool themeNameTaken(const QStringList &names, const QString &name) { return hasName(names, name); }

void showThemeStoreNotices(QWidget *parent)
{
    for (const QString &notice : office::takeThemeStoreNotices()) jp::plainWarning(parent, QCoreApplication::translate("jp::ThemeDialogs", "Theme Sets"), notice);
}

QString newThemeSetName(const QStringList &taken)
{
    for (int i = 1; i < 10000; ++i) {
        const QString name = QCoreApplication::translate("jp::ThemeDialogs", "Custom %1").arg(i);
        if (!hasName(taken, name)) return name;
    }
    return QCoreApplication::translate("jp::ThemeDialogs", "Custom");
}

QIcon themeColorsIcon(const ThemeColors &set)
{
    const int size = 16;
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    static const int slots[6] = {Theme::Accent1, Theme::Accent2, Theme::Accent3, Theme::Dark2, Theme::Light2, Theme::Accent4};
    for (int i = 0; i < 6; ++i) {
        p.setPen(QPen(QColor(0, 0, 0, 70), 1));
        p.setBrush(set.colors[slots[i]]);
        p.drawRect(QRect((i % 3) * 5, 1 + (i / 3) * 7, 5, 6));
    }
    return QIcon(pix);
}

// ---------------- the Effects gallery ----------------
namespace {

constexpr int kSampleW = 72, kSampleH = 42;   // an Effects tile's sample, in pixels at a screen of ratio 1

// A soft edge drawn as a few rings, each a little larger and fainter: a blur without a filter.
void paintHalo(QPainter &p, const QRectF &box, double reach, const QPointF &move, const QColor &color, double strength)
{
    const int rings = std::clamp(int(std::ceil(reach)), 1, 6);
    p.setPen(Qt::NoPen);
    for (int i = rings; i >= 0; --i) {
        const double grow = reach * i / rings;
        QColor c = color;
        c.setAlphaF(std::clamp(strength / (rings + 1), 0.0, 1.0));
        p.setBrush(c);
        p.drawRoundedRect(box.translated(move).adjusted(-grow, -grow, grow, grow), 3 + grow, 3 + grow);
    }
}

} // namespace

QIcon themeEffectsIcon(const ThemeEffects &effects, bool current)
{
    constexpr qreal ratio = 2;
    // The sample's three looks, as a shape that names styles 1 to 3 of a plain theme with these effects takes them.
    const Theme base = office::defaultTheme();
    // (a list we did not read is drawn as the plain one)
    const office::Theme with = office::withThemeEffects(base, effects.unread ? office::builtinThemeEffects().first() : effects);
    const office::StyleResolver resolver(with.xml);
    const QColor body = base.colors[Theme::Accent1];
    QPixmap pix(int(kSampleW * ratio), int(kSampleH * ratio));
    pix.setDevicePixelRatio(ratio);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    const double tile = 14, gap = 9, top = 14, height = 18;
    const double scale = 0.9;   // pixels to the point
    const jp::ColorScheme scheme;
    for (int i = 0; i < 3; ++i) {
        StyleRef ref;
        ref.on = true;
        ref.effect.idx = i + 1;
        ref.effect.color.name = QStringLiteral("accent1");
        const Effects fx = resolver.look(ref).fx;
        const QRectF box(7 + i * (tile + gap), top, tile, height);
        if (fx.shadow.on && !fx.shadow.inner) {
            QColor c = fx.shadow.color.resolve(scheme);
            paintHalo(p, box, std::min(fx.shadow.blur * scale, 5.0), fx.shadow.offset() * scale, c, (1 - fx.shadow.transparency) * 1.3);
        }
        if (fx.glow.on) {
            QColor c = fx.glow.color.resolve(scheme);
            if (!c.isValid()) c = body;
            paintHalo(p, box, std::min(fx.glow.size * scale * 0.7, 6.0), QPointF(), c, (1 - fx.glow.transparency) * 1.6);
        }
        p.setPen(QPen(body.darker(130), 1));
        p.setBrush(body);
        p.drawRoundedRect(box, 3, 3);
    }
    if (current) {
        const QRectF mark(kSampleW - 13, 0, 13, 13);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x1D, 0x55, 0xC4));
        p.drawEllipse(mark);
        p.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF({QPointF(mark.left() + 3, mark.top() + 6.2), QPointF(mark.left() + 5.2, mark.top() + 8.4), QPointF(mark.left() + 9, mark.top() + 3.8)}));
    }
    return QIcon(pix);
}

ThemeEffectsGallery::ThemeEffectsGallery(QWidget *parent) : QListWidget(parent)
{
    setObjectName(QStringLiteral("themeEffectsGallery"));
    setViewMode(QListView::IconMode);
    setMovement(QListView::Static);
    setResizeMode(QListView::Adjust);
    setWrapping(true);
    setIconSize(QSize(kSampleW, kSampleH));
    setGridSize(QSize(kSampleW + 20, kSampleH + 30));
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setWordWrap(true);
    setAccessibleName(QCoreApplication::translate("jp::ThemeDialogs", "Theme Effects"));
    connect(this, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        const int at = row(it);
        if (at >= 0 && at < m_sets.size()) Q_EMIT chosen(m_sets[at]);
    });
}

QSize ThemeEffectsGallery::sizeHint() const
{
    const int columns = 3;
    const int rows = std::max(1, (count() + columns - 1) / columns);
    return QSize(gridSize().width() * columns + 8, gridSize().height() * rows + 8);
}

void ThemeEffectsGallery::setSets(const QVector<ThemeEffects> &sets, const ThemeEffects &current)
{
    clear();
    m_sets = sets;
    m_current = -1;
    for (int i = 0; i < sets.size(); ++i)
        if (sets[i] == current) m_current = i;
    for (int i = 0; i < sets.size(); ++i) {
        const bool now = i == m_current;
        auto *it = new QListWidgetItem(themeEffectsIcon(sets[i], now), sets[i].name);
        it->setTextAlignment(Qt::AlignHCenter | Qt::AlignTop);
        it->setSizeHint(gridSize());
        it->setToolTip(plainToolTip(now ? QCoreApplication::translate("jp::ThemeDialogs", "%1 (current)").arg(sets[i].name) : sets[i].name));
        it->setData(Qt::AccessibleTextRole, sets[i].name);
        if (now) it->setData(Qt::AccessibleDescriptionRole, QCoreApplication::translate("jp::ThemeDialogs", "Current"));
        addItem(it);
    }
    setFixedSize(sizeHint());
    if (m_current >= 0) {
        setCurrentRow(m_current);
        item(m_current)->setSelected(true);
    } else if (count()) {
        setCurrentRow(0);
        item(0)->setSelected(false);
    }
}

void ThemeEffectsGallery::keyPressEvent(QKeyEvent *e)
{
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) && currentItem()) {
        const int at = currentRow();
        if (at >= 0 && at < m_sets.size()) Q_EMIT chosen(m_sets[at]);
        return;
    }
    QListWidget::keyPressEvent(e);
}

// ---------------- Create New Theme Colors ----------------
ThemeColorsDialog::ThemeColorsDialog(const ThemeColors &start, QWidget *parent) : QDialog(parent), m_colors(start)
{
    setObjectName(QStringLiteral("themeColorsDialog"));
    setWindowTitle(QCoreApplication::translate("jp::ThemeDialogs", "Create New Theme Colors"));
    auto *layout = new QVBoxLayout(this);
    auto *grid = new QGridLayout();
    for (int i = 0; i < Theme::ColorCount; ++i) {
        auto *label = plainLabel(new QLabel(office::themeSlotLabel(i), this));
        auto *b = new QPushButton(this);
        b->setObjectName(QStringLiteral("themeSlot%1").arg(i));
        b->setFixedSize(90, 26);
        b->setAccessibleName(office::themeSlotLabel(i));
        m_buttons[i] = b;
        paintButton(i);
        connect(b, &QPushButton::clicked, this, [this, i] {
            const QColor c = colorsDialog(this, m_colors.colors[i], office::themeSlotLabel(i));
            if (c.isValid()) setSlot(i, c);
        });
        grid->addWidget(label, i % 6, (i / 6) * 2);
        grid->addWidget(b, i % 6, (i / 6) * 2 + 1);
    }
    layout->addLayout(grid);
    m_preview = new ThemePreview(this);
    m_preview->setColors(m_colors);
    layout->addWidget(m_preview);
    auto *form = new QFormLayout();
    m_name = new QLineEdit(this);
    m_name->setMaxLength(office::kMaxThemeNameLength);
    QStringList taken = namesOf(office::customThemeColors());
    for (const ThemeColors &c : office::builtinThemeColors()) taken << c.name;
    m_name->setText(hasName(taken, start.name) || start.name.isEmpty() ? newThemeSetName(taken) : start.name);
    form->addRow(QCoreApplication::translate("jp::ThemeDialogs", "Name"), m_name);
    layout->addLayout(form);
    auto *box = new ButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(box);
}

void ThemeColorsDialog::paintButton(int slot)
{
    m_buttons[slot]->setStyleSheet(QStringLiteral("background:%1; border:1px solid #888;").arg(m_colors.colors[slot].name()));
}

void ThemeColorsDialog::setSlot(int slot, const QColor &color)
{
    if (slot < 0 || slot >= Theme::ColorCount || !color.isValid()) return;
    m_colors.colors[slot] = color;
    paintButton(slot);
    m_preview->setColors(m_colors);
}

ThemeColors ThemeColorsDialog::result() const
{
    ThemeColors c = m_colors;
    c.name = m_name->text().trimmed();
    return c;
}

void ThemeColorsDialog::accept()
{
    const ThemeColors c = result();
    if (c.name.isEmpty()) {
        m_name->setFocus();
        return;
    }
    // (a built-in name is no name for a set of one's own: it would be hidden behind the built-in one)
    if (hasName(builtinColorNames(m_reserved), c.name)) {
        jp::plainWarning(this, windowTitle(), QCoreApplication::translate("jp::ThemeDialogs", "A built-in set has the name \"%1\". Choose another name.").arg(c.name));
        m_name->setFocus();
        m_name->selectAll();
        return;
    }
    if (hasName(namesOf(office::customThemeColors()), c.name) &&
        jp::plainQuestion(this, windowTitle(), QCoreApplication::translate("jp::ThemeDialogs", "You already have colors named \"%1\". Replace them?").arg(c.name), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        m_name->setFocus();
        m_name->selectAll();
        return;
    }
    const bool saved = office::saveCustomThemeColors(c);
    showThemeStoreNotices(this);
    if (!saved) {
        jp::plainWarning(this, windowTitle(), QCoreApplication::translate("jp::ThemeDialogs", "The colors could not be saved."));
        return;
    }
    QDialog::accept();
}

// ---------------- Create New Theme Fonts ----------------
ThemeFontsDialog::ThemeFontsDialog(const ThemeFonts &start, QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("themeFontsDialog"));
    setWindowTitle(QCoreApplication::translate("jp::ThemeDialogs", "Create New Theme Fonts"));
    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    m_heading = new QComboBox(this);
    m_body = new QComboBox(this);
    m_heading->setObjectName(QStringLiteral("themeHeadingFont"));
    m_body->setObjectName(QStringLiteral("themeBodyFont"));
    const QStringList families = visibleFontFamilies();
    for (QComboBox *box : {m_heading, m_body}) {
        // Editable, so a name is typed whole, spaces included (a read-only box takes a space as "open the list").
        box->setEditable(true);
        box->setInsertPolicy(QComboBox::NoInsert);
        box->addItems(families);
    }
    auto choose = [&](QComboBox *box, const QString &family) {
        int at = box->findText(family);
        if (at < 0 && !family.isEmpty()) {
            box->addItem(family);
            at = box->count() - 1;
        }
        box->setCurrentIndex(at);
    };
    choose(m_heading, start.heading);
    choose(m_body, start.body);
    m_name = new QLineEdit(this);
    m_name->setMaxLength(office::kMaxThemeNameLength);
    QStringList taken = namesOfFonts(office::customThemeFonts());
    for (const ThemeFonts &f : office::builtinThemeFonts()) taken << f.name;
    m_name->setText(hasName(taken, start.name) || start.name.isEmpty() ? newThemeSetName(taken) : start.name);
    form->addRow(QCoreApplication::translate("jp::ThemeDialogs", "Heading font"), m_heading);
    form->addRow(QCoreApplication::translate("jp::ThemeDialogs", "Body font"), m_body);
    form->addRow(QCoreApplication::translate("jp::ThemeDialogs", "Name"), m_name);
    layout->addLayout(form);
    m_preview = new ThemePreview(this);
    layout->addWidget(m_preview);
    connect(m_heading, &QComboBox::currentTextChanged, this, [this] { updatePreview(); });
    connect(m_body, &QComboBox::currentTextChanged, this, [this] { updatePreview(); });
    connect(m_heading, &QComboBox::editTextChanged, this, [this] { updatePreview(); });
    connect(m_body, &QComboBox::editTextChanged, this, [this] { updatePreview(); });
    updatePreview();
    auto *box = new ButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(box);
}

// The family a typed name stands for: an installed family of that name in any case, else the name as typed.
static QString familyTyped(const QComboBox *box)
{
    const QString typed = box->currentText().trimmed();
    for (int i = 0; i < box->count(); ++i)
        if (box->itemText(i).compare(typed, Qt::CaseInsensitive) == 0) return box->itemText(i);
    return typed;
}

void ThemeFontsDialog::updatePreview() { m_preview->setFonts(familyTyped(m_heading), familyTyped(m_body)); }

ThemeFonts ThemeFontsDialog::result() const { return {m_name->text().trimmed(), familyTyped(m_heading), familyTyped(m_body)}; }

void ThemeFontsDialog::accept()
{
    const ThemeFonts f = result();
    if (f.name.isEmpty() || f.heading.isEmpty() || f.body.isEmpty()) {
        m_name->setFocus();
        return;
    }
    if (hasName(builtinFontNames(m_reserved), f.name)) {
        jp::plainWarning(this, windowTitle(), QCoreApplication::translate("jp::ThemeDialogs", "A built-in set has the name \"%1\". Choose another name.").arg(f.name));
        m_name->setFocus();
        m_name->selectAll();
        return;
    }
    if (hasName(namesOfFonts(office::customThemeFonts()), f.name) &&
        jp::plainQuestion(this, windowTitle(), QCoreApplication::translate("jp::ThemeDialogs", "You already have fonts named \"%1\". Replace them?").arg(f.name), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        m_name->setFocus();
        m_name->selectAll();
        return;
    }
    const bool saved = office::saveCustomThemeFonts(f);
    showThemeStoreNotices(this);
    if (!saved) {
        jp::plainWarning(this, windowTitle(), QCoreApplication::translate("jp::ThemeDialogs", "The fonts could not be saved."));
        return;
    }
    QDialog::accept();
}

// ---------------- the menus ----------------
void addThemeColorsEntries(QMenu *menu, const QVector<ThemeColors> &builtins, const ThemeColors &current, const ThemeMenuHooks &hooks)
{
    auto *group = new QActionGroup(menu);
    auto add = [&](const ThemeColors &set) {
        QAction *a = menu->addAction(themeColorsIcon(set), set.name);
        a->setCheckable(true);
        a->setChecked(sameScheme(set, current));
        group->addAction(a);
        QObject::connect(a, &QAction::triggered, menu, [hooks, set] { hooks.chooseColors(set); });
    };
    const QVector<ThemeColors> custom = office::customThemeColors();
    if (!custom.isEmpty()) {
        menu->addSection(QCoreApplication::translate("jp::ThemeDialogs", "Custom"));
        for (const ThemeColors &set : custom) add(set);
    }
    menu->addSection(QCoreApplication::translate("jp::ThemeDialogs", "Built-In"));
    for (const ThemeColors &set : builtins) add(set);
    menu->addSeparator();
    QAction *create = menu->addAction(QCoreApplication::translate("jp::ThemeDialogs", "Create New Theme Colors…"));
    create->setObjectName(QStringLiteral("createThemeColors"));
    QObject::connect(create, &QAction::triggered, menu, [hooks, current] {
        ThemeColorsDialog dlg(current, hooks.dialogParent ? hooks.dialogParent : QApplication::activeWindow());
        dlg.setReservedNames(hooks.reservedNames);
        if (dlg.exec() == QDialog::Accepted) hooks.chooseColors(dlg.result());
    });
    if (!custom.isEmpty()) {
        QMenu *remove = menu->addMenu(QCoreApplication::translate("jp::ThemeDialogs", "Delete Custom Colors"));
        for (const ThemeColors &set : custom) {
            const QString name = set.name;
            QObject::connect(remove->addAction(themeColorsIcon(set), name), &QAction::triggered, menu, [name] { office::removeCustomThemeColors(name); });
        }
    }
    if (hooks.reset) {
        QAction *reset = menu->addAction(QCoreApplication::translate("jp::ThemeDialogs", "Reset to the Template's Theme"));
        reset->setObjectName(QStringLiteral("resetThemeColors"));
        QObject::connect(reset, &QAction::triggered, menu, [hooks] { hooks.reset(); });
    }
}

void addThemeFontsEntries(QMenu *menu, const QVector<ThemeFonts> &builtins, const ThemeFonts &current, const ThemeMenuHooks &hooks)
{
    auto *group = new QActionGroup(menu);
    auto add = [&](const ThemeFonts &set) {
        QAction *a = menu->addAction(QCoreApplication::translate("jp::ThemeDialogs", "%1  (%2 / %3)").arg(set.name, set.heading, set.body));
        a->setCheckable(true);
        a->setChecked(set == current);
        group->addAction(a);
        QObject::connect(a, &QAction::triggered, menu, [hooks, set] { hooks.chooseFonts(set); });
    };
    const QVector<ThemeFonts> custom = office::customThemeFonts();
    if (!custom.isEmpty()) {
        menu->addSection(QCoreApplication::translate("jp::ThemeDialogs", "Custom"));
        for (const ThemeFonts &set : custom) add(set);
    }
    menu->addSection(QCoreApplication::translate("jp::ThemeDialogs", "Built-In"));
    for (const ThemeFonts &set : builtins) add(set);
    menu->addSeparator();
    QAction *create = menu->addAction(QCoreApplication::translate("jp::ThemeDialogs", "Create New Theme Fonts…"));
    create->setObjectName(QStringLiteral("createThemeFonts"));
    QObject::connect(create, &QAction::triggered, menu, [hooks, current] {
        ThemeFontsDialog dlg(current, hooks.dialogParent ? hooks.dialogParent : QApplication::activeWindow());
        dlg.setReservedNames(hooks.reservedNames);
        if (dlg.exec() == QDialog::Accepted) hooks.chooseFonts(dlg.result());
    });
    if (!custom.isEmpty()) {
        QMenu *remove = menu->addMenu(QCoreApplication::translate("jp::ThemeDialogs", "Delete Custom Fonts"));
        for (const ThemeFonts &set : custom) {
            const QString name = set.name;
            QObject::connect(remove->addAction(name), &QAction::triggered, menu, [name] { office::removeCustomThemeFonts(name); });
        }
    }
    if (hooks.reset) {
        QAction *reset = menu->addAction(QCoreApplication::translate("jp::ThemeDialogs", "Reset to the Template's Theme"));
        reset->setObjectName(QStringLiteral("resetThemeFonts"));
        QObject::connect(reset, &QAction::triggered, menu, [hooks] { hooks.reset(); });
    }
}

void addThemeEffectsEntries(QMenu *menu, const QVector<ThemeEffects> &builtins, const ThemeEffects &current, const ThemeEffects &own, const ThemeMenuHooks &hooks)
{
    QVector<ThemeEffects> sets;
    // The file's own looks, when no built-in set has them.
    bool ownIsBuiltin = own.list.isEmpty() && !own.unread;
    for (const ThemeEffects &b : builtins) ownIsBuiltin = ownIsBuiltin || (!own.unread && b == own);
    if (!ownIsBuiltin) {
        ThemeEffects first = own;
        first.name = QCoreApplication::translate("jp::ThemeDialogs", "This File's Own");
        sets << first;
    }
    sets << builtins;
    auto *gallery = new ThemeEffectsGallery(menu);
    gallery->setSets(sets, current);
    auto *holder = new QWidgetAction(menu);
    holder->setObjectName(QStringLiteral("themeEffectsGalleryAction"));
    holder->setDefaultWidget(gallery);
    menu->addAction(holder);
    QObject::connect(gallery, &ThemeEffectsGallery::chosen, menu, [menu, hooks](const ThemeEffects &effects) {
        menu->close();
        if (hooks.chooseEffects) hooks.chooseEffects(effects);
    });
    if (hooks.reset) {
        menu->addSeparator();
        QAction *reset = menu->addAction(QCoreApplication::translate("jp::ThemeDialogs", "Reset to the Template's Theme"));
        reset->setObjectName(QStringLiteral("resetThemeEffects"));
        QObject::connect(reset, &QAction::triggered, menu, [hooks] { hooks.reset(); });
    }
}

} // namespace jp
