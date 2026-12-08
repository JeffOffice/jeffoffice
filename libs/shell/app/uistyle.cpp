#include "app/uistyle.h"

#include "app/icons.h"
#include "app/i18n.h"
#include "app/theme.h"
#include "app/plaintext.h"
#include "core/appinfo.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QGroupBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTextEdit>
#include <QBoxLayout>
#include <QDialog>
#include <QEvent>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProxyStyle>
#include <QPushButton>
#include <QStyleFactory>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

namespace jp {

QString upperCase(const QString &text)
{
    const QString language = currentUiLanguage();
    return (language.isEmpty() ? QLocale() : QLocale(language)).toUpper(text);
}

namespace {
// Runs `apply` now and again whenever the look changes (light, dark, contrast), so that a color kept in a palette follows the theme.
void followTheme(QWidget *w, const std::function<void()> &apply)
{
    apply();
    QObject::connect(UiTheme::instance(), &UiTheme::changed, w, apply);
}

void repolish(QWidget *w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

QFont headingFont(QFont f)
{
    f.setPixelSize(11);
    f.setWeight(QFont::Medium);
    return f;
}

QLabel *smallLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    l->setTextFormat(Qt::PlainText);
    QFont f = l->font();
    f.setPixelSize(11);
    l->setFont(f);
    followTheme(l, [l] {
        QPalette p = l->palette();
        p.setColor(QPalette::WindowText, uiMuted());
        l->setPalette(p);
    });
    l->setProperty("smallLabel", true);
    return l;
}
} // namespace

QLabel *sectionHeading(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(upperCase(text), parent);
    l->setTextFormat(Qt::PlainText);
    l->setFont(headingFont(l->font()));
    followTheme(l, [l] {
        QPalette p = l->palette();
        p.setColor(QPalette::WindowText, uiMuted());
        l->setPalette(p);
    });
    l->setProperty("sectionHeading", true);
    l->setAccessibleName(text);
    return l;
}

Section::Section(const QString &heading, QWidget *parent) : QGroupBox(upperCase(heading), parent), m_heading(heading)
{
    setProperty("section", true);
    setAccessibleName(heading);
    setFlat(true);
}

QSize Section::minimumSizeHint() const
{
    QSize hint = QGroupBox::minimumSizeHint();
    hint.setWidth(std::max(hint.width(), fontMetrics().horizontalAdvance(title()) + (isCheckable() ? 30 : 4)));
    return hint;
}

QSize Section::sizeHint() const
{
    QSize hint = QGroupBox::sizeHint();
    hint.setWidth(std::max(hint.width(), minimumSizeHint().width()));
    return hint;
}

void styleForm(QFormLayout *form)
{
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
}

QWidget *twoUp(const QString &labelA, QWidget *a, const QString &labelB, QWidget *b, QWidget *parent)
{
    auto *w = new QWidget(parent);
    auto *g = new QGridLayout(w);
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(12);
    g->setVerticalSpacing(3);
    g->setColumnStretch(0, 1);
    g->setColumnStretch(1, 1);
    QLabel *la = smallLabel(labelA, w), *lb = smallLabel(labelB, w);
    la->setBuddy(a);
    lb->setBuddy(b);
    g->addWidget(la, 0, 0);
    g->addWidget(lb, 0, 1);
    g->addWidget(a, 1, 0);
    g->addWidget(b, 1, 1);
    return w;
}

QWidget *labeled(const QString &label, QWidget *field, QWidget *parent)
{
    auto *w = new QWidget(parent);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(3);
    QLabel *l = smallLabel(label, w);
    l->setBuddy(field);
    v->addWidget(l);
    v->addWidget(field);
    return w;
}

QWidget *checkPair(QWidget *a, QWidget *b, QWidget *parent)
{
    auto *w = new QWidget(parent);
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(16);
    h->addWidget(a);
    h->addWidget(b);
    h->addStretch(1);
    return w;
}

QPushButton *linkButton(const QString &text, QWidget *parent)
{
    auto *b = new QPushButton(text, parent);
    b->setProperty("link", true);
    b->setFlat(true);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    followTheme(b, [b] {
        QPalette p = b->palette();
        p.setColor(QPalette::ButtonText, uiAccent());
        b->setPalette(p);
    });
    return b;
}

void softPanel(QFrame *f)
{
    f->setFrameShape(QFrame::NoFrame);
    f->setProperty("previewPanel", true);
    f->setAutoFillBackground(true);
    followTheme(f, [f] {
        QPalette p = f->palette();
        p.setColor(QPalette::Window, uiPanel());
        f->setPalette(p);
    });
}

QFrame *previewPanel(QWidget *parent)
{
    auto *f = new QFrame(parent);
    softPanel(f);
    return f;
}

QLabel *noteLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    QFont f = l->font();
    f.setPixelSize(12);
    l->setFont(f);
    followTheme(l, [l] {
        QPalette p = l->palette();
        p.setColor(QPalette::WindowText, uiMuted());
        l->setPalette(p);
    });
    l->setProperty("note", true);
    return l;
}

// ---- buttons ----
namespace {
// No icons on buttons.
class ButtonStyle : public QProxyStyle {
public:
    ButtonStyle() : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) {}
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *ret) const override
    {
        if (hint == SH_DialogButtonBox_ButtonsHaveIcons) return 0;
        return QProxyStyle::styleHint(hint, option, widget, ret);
    }
};

// Where a button sits among the ones at the right, in reading order: the helpers first, Cancel before the primary button, the primary last.
int rank(QDialogButtonBox::ButtonRole role)
{
    switch (role) {
    case QDialogButtonBox::HelpRole: return 0;
    case QDialogButtonBox::ResetRole: return 1;
    case QDialogButtonBox::ActionRole: return 2;
    case QDialogButtonBox::ApplyRole: return 3;
    case QDialogButtonBox::NoRole: return 5;
    case QDialogButtonBox::YesRole: return 6;
    case QDialogButtonBox::AcceptRole: return 7;
    case QDialogButtonBox::RejectRole: return 8;
    default: return 2;
    }
}

// The button Enter triggers, which is the one that gets the accent: the box's own default button (Qt makes the first accept button the default when the box is shown); none when
// there is none, so that the accent is never on a button Enter does not press.
QPushButton *chooseDefault(QDialogButtonBox *box)
{
    for (QAbstractButton *b : box->buttons())
        if (auto *pb = qobject_cast<QPushButton *>(b); pb && pb->isDefault()) return pb;
    return nullptr;
}

// Puts the buttons in the order of the style: a destructive choice alone at the left, then a stretch, then the rest in reading order with the primary last.
void arrange(QDialogButtonBox *box)
{
    if (box->property("jpArranging").toBool()) return;
    auto *lay = qobject_cast<QBoxLayout *>(box->layout());
    if (!lay || box->orientation() != Qt::Horizontal) return;
    box->setProperty("jpArranging", true);
    // a destructive choice never becomes the default by taking the focus (Enter would throw something away)
    for (QAbstractButton *b : box->buttons())
        if (auto *pb = qobject_cast<QPushButton *>(b); pb && box->buttonRole(b) == QDialogButtonBox::DestructiveRole) {
            pb->setAutoDefault(false);
            if (pb->isDefault()) pb->setDefault(false);
        }
    // who is the primary: the one Enter triggers
    QPushButton *primary = chooseDefault(box);
    for (QAbstractButton *b : box->buttons())
        if (b->property("primary").toBool() != (b == primary) && qobject_cast<QPushButton *>(b)) {
            b->setProperty("primary", b == primary);
            repolish(b);
        }
    // (the one that comes last: the primary, and before the default is known the first accept or yes button)
    QAbstractButton *last = primary;
    if (!last)
        for (QAbstractButton *b : box->buttons())
            if (box->buttonRole(b) == QDialogButtonBox::AcceptRole || box->buttonRole(b) == QDialogButtonBox::YesRole) { last = b; break; }
    QList<QAbstractButton *> left, right;
    for (QAbstractButton *b : box->buttons()) (box->buttonRole(b) == QDialogButtonBox::DestructiveRole && b != last ? left : right).append(b);
    std::stable_sort(right.begin(), right.end(), [&](QAbstractButton *x, QAbstractButton *y) {
        const int rx = x == last ? 100 : rank(box->buttonRole(x)), ry = y == last ? 100 : rank(box->buttonRole(y));
        return rx < ry;
    });
    QList<QWidget *> want;
    for (QAbstractButton *b : left) want << b;
    want << nullptr;
    for (QAbstractButton *b : right) want << b;
    QList<QWidget *> have;
    for (int i = 0; i < lay->count(); ++i) have << lay->itemAt(i)->widget();
    // (a layout that has spacers of its own, or none, is made again whole; one already in order is left alone)
    if (have != want) {
        while (QLayoutItem *item = lay->takeAt(0)) {
            delete item;   // (the layout item only; a button stays)
        }
        for (QAbstractButton *b : left) lay->addWidget(b);
        lay->addStretch(1);
        for (QAbstractButton *b : right) lay->addWidget(b);
    }
    // no icons on buttons (a Qt layout of the macOS kind takes them off; the others leave them)
    for (QAbstractButton *b : box->buttons())
        if (!b->icon().isNull()) b->setIcon(QIcon());
    // Tab follows the picture
    QList<QAbstractButton *> order = left + right;
    box->setFocusProxy(nullptr);   // (Qt's own layout gives the box the first button as its proxy, which a tab order set on the buttons would not follow)
    for (int i = 0; i + 1 < order.size(); ++i) QWidget::setTabOrder(order[i], order[i + 1]);
    box->setProperty("jpArranging", false);
}

// Watches a button box for everything that makes Qt lay its buttons out again (a button added, a style change, a layout request) and for the default button changing hands
// (focus moving among the buttons), and puts the order and the accent right again.
class BoxWatcher : public QObject {
public:
    explicit BoxWatcher(QDialogButtonBox *box) : QObject(box), m_box(box)
    {
        box->installEventFilter(this);
        watchButtons();
    }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_box) {
            switch (e->type()) {
            case QEvent::Show: arrange(m_box); later(); break;
            case QEvent::ChildAdded: case QEvent::ChildRemoved: case QEvent::StyleChange: case QEvent::LayoutRequest: case QEvent::EnabledChange: later(); break;
            default: break;
            }
        } else if (e->type() == QEvent::FocusIn || e->type() == QEvent::FocusOut) {
            later();
        }
        return false;
    }

private:
    void watchButtons()
    {
        for (QAbstractButton *b : m_box->buttons())
            if (!b->property("jpWatched").toBool()) {
                b->setProperty("jpWatched", true);
                b->installEventFilter(this);
            }
    }
    void later()
    {
        if (m_pending) return;
        m_pending = true;
        QMetaObject::invokeMethod(this, [this] {
            m_pending = false;
            watchButtons();
            arrange(m_box);
            // (Qt may lay the buttons out again after this, from a call it queued itself: once more a moment later, which puts the order right again)
            if (!m_again) {
                m_again = true;
                QTimer::singleShot(40, this, [this] {
                    m_again = false;
                    watchButtons();
                    arrange(m_box);
                });
            }
        }, Qt::QueuedConnection);
    }
    QDialogButtonBox *m_box;
    bool m_pending = false;
    bool m_again = false;
};
} // namespace

void arrangeButtons(QDialogButtonBox *box)
{
    if (!box->property("jpButtonStyle").toBool()) {
        box->setProperty("jpButtonStyle", true);
        // (one style for every box, owned by the application: a style owned by the box was deleted with the box's children, before a
        // button added later, and that button's focus-out on the way went through the freed style. Nov 16: JeffDeck's Go To dialog
        // crashed so in a test, and could on a system that clears focus late. ButtonStyle keeps no state of its own box.)
        static QPointer<ButtonStyle> shared;
        if (!shared) {
            shared = new ButtonStyle;
            shared->setParent(qApp);
        }
        box->setStyle(shared);
        new BoxWatcher(box);
    }
    arrange(box);
}

ButtonBox::ButtonBox(QWidget *parent) : QDialogButtonBox(parent) { arrangeButtons(this); }
ButtonBox::ButtonBox(StandardButtons buttons, QWidget *parent) : QDialogButtonBox(buttons, parent) { arrangeButtons(this); }
ButtonBox::ButtonBox(StandardButtons buttons, Qt::Orientation orientation, QWidget *parent) : QDialogButtonBox(buttons, orientation, parent) { arrangeButtons(this); }

QPushButton *ButtonBox::addDestructive(const QString &text)
{
    QPushButton *b = addButton(text, DestructiveRole);
    b->setAutoDefault(false);
    return b;
}

bool ButtonBox::event(QEvent *e) { return QDialogButtonBox::event(e); }

namespace {
// Screen readers: what a person hears for a control is its accessible name. A field with no name of its own (no buddy, no text) is named by the label that stands for it in the dialog: the label
// of its row in a form, else the nearest unattached label to its left on the same line or just above it, else its tooltip. A button with no text takes its tooltip.
bool hasUsableName(QWidget *w)
{
    QAccessibleInterface *i = QAccessible::queryAccessibleInterface(w);
    const QString name = i ? i->text(QAccessible::Name) : QString();
    for (const QChar c : name)
        if (c.isLetterOrNumber()) return true;
    return false;
}

QString labelWords(const QLabel *label)
{
    QString t = label->text();
    t.remove(QLatin1Char('&'));
    t = t.trimmed();
    while (t.endsWith(QLatin1Char(':'))) t.chop(1);
    return t.trimmed();
}

bool labelHasColon(const QLabel *label) { return label->text().trimmed().endsWith(QLatin1Char(':')); }

bool takesName(const QWidget *w)
{
    if (qobject_cast<const QScrollBar *>(w)) return false;
    return qobject_cast<const QAbstractButton *>(w) || qobject_cast<const QComboBox *>(w) || qobject_cast<const QAbstractSpinBox *>(w) || qobject_cast<const QAbstractSlider *>(w) ||
           qobject_cast<const QAbstractItemView *>(w) || qobject_cast<const QLineEdit *>(w) || qobject_cast<const QTextEdit *>(w) || qobject_cast<const QPlainTextEdit *>(w);
}

// What the filter gave a box is remembered (kFilterName, kFilterDesc), so that a name or description set by the program is never replaced, and the filter's own is kept current.
constexpr const char *kFilterName = "jpFilterName";
constexpr const char *kFilterDesc = "jpFilterDesc";
constexpr const char *kNameDone = "jpNameDone";   // on a box: the dialog's name generation + 1 when it was last named while visible
constexpr const char *kNameGen = "jpNameGen";     // on a dialog: counts the label changes
constexpr const char *kLabelSeen = "jpLabelSeen";
constexpr int kMostNameWords = 6;      // a label without a colon that is longer is a sentence: real names run one to four words
constexpr int kMostNameLetters = 60;   // the longest real name is under 40

// A name is short: a label that ends in a colon, or at most kMostNameWords words; a sentence is the description.
bool fitsAsName(const QString &words, bool colon)
{
    if (words.isEmpty() || words.size() > kMostNameLetters) return false;
    return colon || words.split(QLatin1Char(' '), Qt::SkipEmptyParts).size() <= kMostNameWords;
}

struct Given {
    QString name, description;
};

QString stripped(QString t)
{
    t.remove(QLatin1Char('&'));
    return t.trimmed();
}

// Whether `w` is on a page of a stack that is not the one showing (its labels are not beside the boxes of the page that is).
bool onPageNotShown(const QWidget *w, const QWidget *dlg)
{
    for (const QWidget *a = w; a && a != dlg; a = a->parentWidget())
        if (auto *stack = qobject_cast<const QStackedWidget *>(a->parentWidget()); stack && stack->currentWidget() != a) return true;
    return false;
}

// Whether `w` sits in `layout` or in one nested in it (the depth is the dialog's own, a few).
bool layoutHolds(QLayout *layout, const QWidget *w, int depth = 0)
{
    for (int i = 0; layout && depth < 8 && i < layout->count(); ++i) {
        QLayoutItem *it = layout->itemAt(i);
        if (it->widget() && (it->widget() == w || it->widget()->isAncestorOf(w))) return true;
        if (it->layout() && layoutHolds(it->layout(), w, depth + 1)) return true;
    }
    return false;
}

// What the labels around `w` say it is, by the rules in the comment above.
Given namesFor(QWidget *w, QWidget *dlg, const QList<QLabel *> &labels, const QList<QFormLayout *> &forms, bool qtNamesIt)
{
    Given g;
    auto offer = [&](const QString &words, bool colon) {
        if (words.isEmpty() || !g.name.isEmpty()) return;
        if (fitsAsName(words, colon)) g.name = words;
        else if (g.description.isEmpty()) g.description = words;
    };
    const auto *abstractButton = qobject_cast<QAbstractButton *>(w);
    if (abstractButton && abstractButton->text().trimmed().endsWith(QLatin1Char(':'))) {   // (its own text, without the colon)
        QString t = abstractButton->text();
        t.remove(QLatin1Char('&'));
        t = t.trimmed();
        t.chop(1);
        g.name = t.trimmed();
        return g;
    }
    // (a button with no text of its own, a color swatch for one, is named by the label beside it like a box)
    const bool button = abstractButton && !stripped(abstractButton->text()).isEmpty();
    // (the title of a group the box is inside is not the name of a label that is that title)
    QStringList groupTitles;
    for (const QWidget *a = w->parentWidget(); a && a != dlg; a = a->parentWidget())
        if (auto *g2 = qobject_cast<const QGroupBox *>(a)) groupTitles << g2->title().remove(QLatin1Char('&')).trimmed();
    // a label that is attached to the box says what it is (Qt reads it too, with its colon, so the name is set without)
    if (!button)
        for (const QLabel *l : labels)
            if (l->buddy() == w && !l->isHidden()) offer(labelWords(l), labelHasColon(l));
    if (qtNamesIt && g.name.isEmpty() && !qobject_cast<QComboBox *>(w)) return g;   // (its own text or buddy names it)
    // the label of its row in a form (the field may sit in a row layout of its own)
    for (QFormLayout *form : forms) {
        for (int row = 0; row < form->rowCount() && g.name.isEmpty(); ++row) {
            QLayoutItem *item = form->itemAt(row, QFormLayout::FieldRole);
            QWidget *field = item ? item->widget() : nullptr;
            // (a row layout of the form holds the box: the row's label names it whether or not the page has been laid out yet, which the geometry search below needs)
            const bool inRow = (field && (field == w || field->isAncestorOf(w))) || (item && item->layout() && layoutHolds(item->layout(), w));
            if (inRow)
                if (auto *l = qobject_cast<QLabel *>(field ? form->labelForField(field) : form->labelForField(item->layout()))) offer(labelWords(l), labelHasColon(l));
        }
        if (!g.name.isEmpty()) break;
    }
    if (g.name.isEmpty() && !button) {
        // (a page shown a moment ago is laid out after its Show: the places the labels are read by must be where a person sees them)
        QList<QWidget *> chain;
        for (QWidget *a = w->parentWidget(); a; a = a->parentWidget()) {
            chain.prepend(a);
            if (a == dlg) break;
        }
        for (QWidget *a : std::as_const(chain))
            if (a->layout()) a->layout()->activate();
        const QRect r(w->mapTo(dlg, QPoint()), w->size());
        // (a box between a label and this box stands for the label)
        QList<QRect> others;
        for (QWidget *o : dlg->findChildren<QWidget *>())
            if (o != w && !o->isHidden() && !onPageNotShown(o, dlg) && takesName(o) && !o->isAncestorOf(w) && !w->isAncestorOf(o) && !o->objectName().startsWith(QLatin1String("qt_"))) others << QRect(o->mapTo(dlg, QPoint()), o->size());
        int best = 1 << 30;
        const QLabel *chosen = nullptr;
        for (const QLabel *l : labels) {
            if ((l->buddy() && l->buddy() != w && !l->buddy()->isHidden()) || onPageNotShown(l, dlg) || l->isHidden() || l->pixmap().isNull() == false) continue;   // (a label on a page not turned to is not beside anything)

            const QString words = labelWords(l);
            if (words.isEmpty() || groupTitles.contains(words)) continue;
            const QRect lr(l->mapTo(dlg, QPoint()), l->size());
            bool sameLine = lr.top() < r.bottom() && lr.bottom() > r.top() && lr.right() <= r.left() + 4;
            if (sameLine)
                for (const QRect &o : std::as_const(others))
                    if (o.top() < r.bottom() && o.bottom() > r.top() && o.left() >= lr.right() - 4 && o.right() <= r.left() + 4) sameLine = false;
            const bool above = lr.bottom() <= r.top() + 4 && r.top() - lr.bottom() < 40 && lr.left() < r.right() && lr.right() > r.left();
            const int d = sameLine ? r.left() - lr.right() : above ? 1000 + r.top() - lr.bottom() : -1;
            if (d >= 0 && d < best) {
                best = d;
                chosen = l;
            }
        }
        if (chosen) offer(labelWords(chosen), labelHasColon(chosen));
    }
    if (g.name.isEmpty()) {
        // a group box around the control names a lone list or field
        if (auto *gb = qobject_cast<QGroupBox *>(w->parentWidget()); gb && !gb->title().isEmpty()) {
            int boxes = 0;
            for (const QWidget *c : gb->findChildren<QWidget *>())
                if (takesName(c) && !c->objectName().startsWith(QLatin1String("qt_"))) ++boxes;
            if (boxes == 1) offer(gb->title().remove(QLatin1Char('&')).trimmed(), true);
        }
    }
    // an example in a box is what to type, not what the box is
    if (auto *line = qobject_cast<QLineEdit *>(w); line && g.description.isEmpty()) g.description = line->placeholderText();
    if (g.name.isEmpty() || g.description.isEmpty()) {
        const QString tip = w->toolTip();
        if (g.name.isEmpty() && fitsAsName(tip, false)) g.name = tip;
        else if (g.description.isEmpty() && tip != g.name) g.description = tip;
    }
    return g;
}

// Names one box (the dialog's labels are looked up by the caller once). A combo box is read by its current text whatever it is named, so the field's name goes to its description.
void giveNames(QWidget *w, QWidget *dlg, const QList<QLabel *> &labels, const QList<QFormLayout *> &forms)
{
    // (a box that is not on screen yet, on a page of tabs not turned to, has no place to read its labels by: it is named again when it is shown)
    if (w->isVisible()) w->setProperty(kNameDone, dlg->property(kNameGen).toInt() + 1);
    if (w->objectName().startsWith(QLatin1String("qt_"))) return;
    // (the line edit inside a spin box or an editable combo box is named by its owner)
    for (const QWidget *a = w->parentWidget(); a && a != dlg; a = a->parentWidget())
        if (qobject_cast<const QAbstractSpinBox *>(a) || qobject_cast<const QComboBox *>(a) || qobject_cast<const QAbstractItemView *>(a)) return;
    const bool combo = qobject_cast<QComboBox *>(w);
    const QString name = w->accessibleName(), desc = w->accessibleDescription();
    const bool nameFree = name.isEmpty() || name == w->property(kFilterName).toString();
    const bool descFree = desc.isEmpty() || desc == w->property(kFilterDesc).toString();
    auto setDesc = [&](const QString &text) {
        if (!descFree || text.isEmpty() || text == desc) return;
        w->setAccessibleDescription(text);
        w->setProperty(kFilterDesc, text);
    };
    if (!nameFree) {   // (named by the program)
        if (combo) setDesc(name);
        return;
    }
    const Given g = namesFor(w, dlg, labels, forms, name.isEmpty() && hasUsableName(w));
    if (!g.name.isEmpty() && g.name != name) {
        w->setAccessibleName(g.name);
        w->setProperty(kFilterName, g.name);
    }
    setDesc(combo && !g.name.isEmpty() ? g.name : g.description);
}

void nameFromLabels(QWidget *dlg)
{
    const QList<QLabel *> labels = dlg->findChildren<QLabel *>();
    const QList<QFormLayout *> forms = dlg->findChildren<QFormLayout *>();
    for (QLabel *l : labels) l->setProperty(kLabelSeen, l->text());
    for (QWidget *w : dlg->findChildren<QWidget *>())
        if (takesName(w) && !w->isHidden()) giveNames(w, dlg, labels, forms);
}

// The dialog that has had its boxes named, when `w` is in one.
QDialog *namedDialogOf(QWidget *w)
{
    auto *dlg = qobject_cast<QDialog *>(w->window());
    return dlg && dlg->property("jpControlsNamed").toBool() ? dlg : nullptr;
}

// A box shown after the dialog opened is named as it appears; a label whose text changed names its boxes again (once per change, not per paint).
void nameLateBox(QWidget *w)
{
    QDialog *dlg = namedDialogOf(w);
    if (!dlg || w->property(kNameDone).toInt() == dlg->property(kNameGen).toInt() + 1) return;
    giveNames(w, dlg, dlg->findChildren<QLabel *>(), dlg->findChildren<QFormLayout *>());
}

// A combo box of a pane or a bar (not a dialog) is read by its current text whatever name it was given, so the field's name goes to its description: the name the program gave it, else the
// label that is attached to it (once, when it is first shown).
void describeLooseCombo(QComboBox *combo)
{
    if (!combo->accessibleDescription().isEmpty() || combo->property("jpDescribed").toBool()) return;
    combo->setProperty("jpDescribed", true);
    QString words = stripped(combo->accessibleName());
    if (words.isEmpty() && combo->window())
        for (const QLabel *l : combo->window()->findChildren<QLabel *>())
            if (l->buddy() == combo) {
                words = labelWords(l);
                break;
            }
    if (!words.isEmpty()) combo->setAccessibleDescription(words);
}

void labelMayHaveChanged(QLabel *label)
{
    QDialog *dlg = namedDialogOf(label);
    if (!dlg) return;
    const QVariant seen = label->property(kLabelSeen);
    if (seen.isValid() && seen.toString() == label->text()) return;
    label->setProperty(kLabelSeen, label->text());
    if (!seen.isValid()) return;
    dlg->setProperty(kNameGen, dlg->property(kNameGen).toInt() + 1);
    const QList<QLabel *> labels = dlg->findChildren<QLabel *>();
    const QList<QFormLayout *> forms = dlg->findChildren<QFormLayout *>();
    for (QWidget *w : dlg->findChildren<QWidget *>())
        if (takesName(w) && w->isVisible() && w->property(kNameDone).toInt()) giveNames(w, dlg, labels, forms);
}
} // namespace

namespace {
// The program's own boxes do it by themselves; every other button box (a dialog written before the style, a Qt one) gets it when it is shown.
class ButtonBoxFilter : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Paint && o->isWidgetType()) {
            if (auto *label = qobject_cast<QLabel *>(o)) labelMayHaveChanged(label);
        } else if (e->type() == QEvent::Show && o->isWidgetType()) {
            // an icon-only button is named by its tooltip, in a dialog, a pane, or a bar of a window; so is any other box outside a dialog (a dialog's own boxes are named by their labels)
            if (auto *w = static_cast<QWidget *>(o); takesName(w) && !w->isWindow()) {
                if (w->accessibleName().isEmpty() && !w->toolTip().isEmpty() && fitsAsName(w->toolTip(), false) && (qobject_cast<QAbstractButton *>(w) || !qobject_cast<QDialog *>(w->window())) && !hasUsableName(w)) {
                    w->setAccessibleName(w->toolTip());
                    w->setProperty(kFilterName, w->toolTip());
                }
                nameLateBox(w);
                // a search box of a pane is named by the words it shows while empty
                if (auto *line = qobject_cast<QLineEdit *>(w); line && w->accessibleName().isEmpty() && !qobject_cast<QDialog *>(w->window()) && fitsAsName(line->placeholderText(), false) && !hasUsableName(w)) {
                    w->setAccessibleName(line->placeholderText());
                    w->setProperty(kFilterName, line->placeholderText());
                }
                if (auto *combo = qobject_cast<QComboBox *>(w); combo && !qobject_cast<QDialog *>(w->window())) describeLooseCombo(combo);
            }
            if (auto *label = qobject_cast<QLabel *>(o)) labelMayHaveChanged(label);
            if (auto *box = qobject_cast<QDialogButtonBox *>(o); box && !box->property("jpButtonStyle").toBool()) arrangeButtons(box);
            if (auto *dlg = qobject_cast<QDialog *>(o); dlg && !dlg->property("jpControlsNamed").toBool()) {
                dlg->setProperty("jpControlsNamed", true);
                nameFromLabels(dlg);
            }
            if (auto *dlg = qobject_cast<QDialog *>(o); dlg && !dlg->property("jpDialogStyled").toBool() && !qobject_cast<QMessageBox *>(dlg) &&
                                                      !QByteArrayView(dlg->metaObject()->className()).startsWith("Q")) {
                dlg->setProperty("jpDialogStyled", true);
                // one label column and rows 8 apart in every form of the dialog
                for (QFormLayout *f : dlg->findChildren<QFormLayout *>()) styleForm(f);
            }
        }
        return false;
    }
};
} // namespace

void installButtonBoxStyle()
{
    static bool done = false;
    if (done || !qApp) return;
    done = true;
    qApp->installEventFilter(new ButtonBoxFilter(qApp));
}

// ---- message boxes ----
QPixmap boxSign(QMessageBox::Icon kind, int size, qreal pixelRatio)
{
    QPixmap pm(QSize(size, size) * pixelRatio);
    pm.setDevicePixelRatio(pixelRatio);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const double s = size;
    p.scale(s / 32.0, s / 32.0);   // drawn on a 32 by 32 grid
    const bool red = kind == QMessageBox::Warning || kind == QMessageBox::Critical;
    // (blue for Information and Question whatever the app's own color is: the sign says what kind of box it is)
    const QColor blue = uiHighContrast() ? uiAccent() : uiDark() ? QColor(0x7F, 0xB2, 0xFF) : QColor(0x1A, 0x5F, 0xD6);
    const QColor color = red ? uiDanger() : blue;
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    if (kind == QMessageBox::Warning) {
        QPainterPath tri;
        tri.moveTo(16, 3);
        tri.lineTo(30, 28);
        tri.lineTo(2, 28);
        tri.closeSubpath();
        p.setPen(QPen(color, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(tri);
    } else {
        p.drawEllipse(QRectF(2, 2, 28, 28));
    }
    const QColor mark = uiHighContrast() ? QGuiApplication::palette().color(QPalette::Window) : uiDark() ? QColor(0x10, 0x14, 0x18) : QColor(Qt::white);   // (3:1 or better on the sign)
    QPen pen(mark, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setBrush(Qt::NoBrush);
    p.setPen(pen);
    switch (kind) {
    case QMessageBox::Warning:
        p.drawLine(QPointF(16, 11), QPointF(16, 19.5));
        p.setPen(Qt::NoPen);
        p.setBrush(mark);
        p.drawEllipse(QPointF(16, 23.5), 1.7, 1.7);
        break;
    case QMessageBox::Critical:
        p.drawLine(QPointF(11, 11), QPointF(21, 21));
        p.drawLine(QPointF(21, 11), QPointF(11, 21));
        break;
    case QMessageBox::Information:
        p.drawLine(QPointF(16, 14.5), QPointF(16, 23));
        p.setPen(Qt::NoPen);
        p.setBrush(mark);
        p.drawEllipse(QPointF(16, 9.5), 1.8, 1.8);
        break;
    default: {   // Question (and a box with no kind)
        QPainterPath q;
        q.moveTo(11.5, 12.5);
        q.arcTo(QRectF(11.5, 8.5, 9, 8), 180, -230);
        q.lineTo(16, 19);
        p.drawPath(q);
        p.setPen(Qt::NoPen);
        p.setBrush(mark);
        p.drawEllipse(QPointF(16, 23), 1.8, 1.8);
        break;
    }
    }
    return pm;
}

void MessageBox::splitText(const QString &text, QString *lead, QString *rest)
{
    // The first sentence: up to a full stop, question mark, or exclamation mark that is outside quotes, is followed by a space and then not by a lower-case letter (a file name such
    // as "plan. xlsx" or "e.g. this" does not end one), or up to a line break.
    qsizetype cut = -1;
    bool quoted = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('"')) quoted = !quoted;
        else if (c == QChar(0x201C)) quoted = true;
        else if (c == QChar(0x201D)) quoted = false;
        if (quoted) continue;
        if (c == QLatin1Char('\n')) { cut = i; break; }
        if ((c == QLatin1Char('.') || c == QLatin1Char('?') || c == QLatin1Char('!')) && i + 1 < text.size() && text.at(i + 1).isSpace()) {
            qsizetype j = i + 1;
            while (j < text.size() && text.at(j).isSpace()) ++j;
            if (j < text.size() && text.at(j).isLower()) continue;
            cut = i + 1;
            break;
        }
    }
    if (cut < 0) {
        *lead = text.trimmed();
        rest->clear();
        return;
    }
    *lead = text.left(cut).trimmed();
    *rest = text.mid(cut).trimmed();
}

MessageBox::MessageBox(QWidget *parent) : QMessageBox(parent) {}
MessageBox::MessageBox(Icon icon, const QString &title, const QString &text, StandardButtons buttons, QWidget *parent) : QMessageBox(icon, title, text, buttons, parent) {}

void MessageBox::showEvent(QShowEvent *e)
{
    restyle();
    QMessageBox::showEvent(e);
}

void MessageBox::restyle()
{
    if (m_styled) return;
    m_styled = true;
    auto *grid = qobject_cast<QGridLayout *>(layout());
    auto *textLabel = findChild<QLabel *>(QStringLiteral("qt_msgbox_label"));
    auto *iconLabel = findChild<QLabel *>(QStringLiteral("qt_msgboxex_icon_label"));
    auto *infoLabel = findChild<QLabel *>(QStringLiteral("qt_msgbox_informativelabel"));
    if (grid && textLabel) {
        int row = 0, col = 0, rowSpan = 1, colSpan = 1;
        grid->getItemPosition(grid->indexOf(textLabel), &row, &col, &rowSpan, &colSpan);
        QString lead, rest;
        const QString info = informativeText().trimmed();
        if (info.isEmpty()) splitText(text(), &lead, &rest);   // (a caller that gives two parts is taken at its word)
        else { lead = text().trimmed(); rest = info; }
        grid->setContentsMargins(20, 20, 20, 16);
        grid->setHorizontalSpacing(6);
        grid->setVerticalSpacing(16);
        auto *box = new QWidget(this);
        auto *v = new QVBoxLayout(box);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(6);
        auto *head = plainLabel(new QLabel(lead, box));
        if (textFormat() != Qt::PlainText) head->setTextFormat(textFormat());
        head->setWordWrap(true);
        QFont hf = head->font();
        hf.setPixelSize(15);
        hf.setWeight(QFont::DemiBold);
        head->setFont(hf);
        head->setMinimumWidth(340);
        head->setMaximumWidth(460);
        head->setTextInteractionFlags(Qt::TextSelectableByMouse);
        v->addWidget(head);
        if (!rest.isEmpty()) {
            auto *detail = plainLabel(new QLabel(rest, box));
            detail->setTextFormat(head->textFormat());
            detail->setWordWrap(true);
            QFont df = detail->font();
            df.setPixelSize(13);
            detail->setFont(df);
            QPalette dp = detail->palette();
            dp.setColor(QPalette::WindowText, uiMuted());
            detail->setPalette(dp);
            detail->setMaximumWidth(460);
            detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
            v->addWidget(detail);
        }
        v->addStretch(1);
        textLabel->hide();
        if (infoLabel) infoLabel->hide();
        grid->addWidget(box, row, col, rowSpan, colSpan);
        box->show();
    }
    if (iconLabel && grid) {
        int row = 0, col = 0, rowSpan = 1, colSpan = 1;
        grid->getItemPosition(grid->indexOf(iconLabel), &row, &col, &rowSpan, &colSpan);
        auto *sign = new QLabel(this);
        sign->setObjectName(QStringLiteral("jpBoxSign"));
        sign->setPixmap(boxSign(icon(), 32, devicePixelRatioF()));
        sign->setFixedSize(32, 32);
        sign->setAccessibleName(QString());
        iconLabel->hide();
        grid->addWidget(sign, row, col, rowSpan, colSpan, Qt::AlignTop | Qt::AlignHCenter);
        sign->show();
    }
    if (buttons().isEmpty()) addButton(QMessageBox::Ok);   // (the one Qt adds itself when it is shown: styled with the others)
    if (auto *bb = findChild<QDialogButtonBox *>()) {
        arrangeButtons(bb);
    }
}

QString saveChangesText(const QString &name) { return QCoreApplication::translate("SaveChanges", "Save changes to \"%1\"?").arg(name); }
QString saveChangesDetail() { return QCoreApplication::translate("SaveChanges", "If you don't save, your changes since the last save are lost."); }

MessageBox *saveChangesBox(QWidget *parent, const QString &name)
{
    auto *box = new MessageBox(QMessageBox::Warning, appInfo().name, saveChangesText(name), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, parent);
    box->setTextFormat(Qt::PlainText);
    box->setInformativeText(saveChangesDetail());
    box->button(QMessageBox::Discard)->setText(QCoreApplication::translate("SaveChanges", "Don't Save"));
    box->setDefaultButton(QMessageBox::Save);
    return box;
}

QMessageBox::StandardButton askSaveChanges(QWidget *parent, const QString &name)
{
    std::unique_ptr<MessageBox> box(saveChangesBox(parent, name));
    box->exec();
    const auto answer = QMessageBox::StandardButton(box->standardButton(box->clickedButton()));
    return answer == QMessageBox::NoButton ? QMessageBox::Cancel : answer;
}

} // namespace jp
