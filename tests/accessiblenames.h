// Screen reader basics, shared by the window tests of every app: finds the controls of a window or dialog that a screen reader would meet with no meaningful name.
// A control counts as named when the accessible interface Qt gives it (what the screen reader reads) has a name that is not empty, not only punctuation, and not an internal id or a file
// name. The name comes from the control's own text, a buddy label, or an explicit accessible name.
#pragma once

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAccessible>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QTabWidget>
#include <QScrollBar>
#include <QSet>
#include <QStackedWidget>
#include <QStringList>
#include <QTabBar>
#include <QTextEdit>
#include <QToolButton>
#include <QWidgetAction>

#include "app/plaintext.h"

namespace a11y {

// How many controls have been looked at (so that a check can say it was not looking at nothing).
inline int &examined()
{
    static int n = 0;
    return n;
}

inline QString stripped(QString s)
{
    s.remove(QLatin1Char('&'));
    return s.trimmed();
}

// Why `name` is not a name a person could use, or empty when it is one.
inline QString badName(const QString &raw)
{
    const QString name = stripped(raw);
    if (name.isEmpty()) return QStringLiteral("no name");
    bool letter = false;
    for (const QChar c : name)
        if (c.isLetterOrNumber()) letter = true;
    if (!letter) return QStringLiteral("only symbols");
    static const QRegularExpression id(QStringLiteral("^[a-z][A-Za-z0-9_]*(\\.[A-Za-z0-9_]+)+$|^[a-z]+[A-Z][A-Za-z0-9]*$|^[a-z]+_[a-z_0-9]+$|^[A-Za-z0-9_-]+\\.(txt|csv|pdf|png|jpe?g|gif|docx?|xlsx?|pptx?|odt|ods|odp|rtf|html?|xml|json|pub|ts|cpp|h|zip)$"));
    if (id.match(name).hasMatch()) return QStringLiteral("an internal id or file name: ") + name;
    return QString();
}

// What a screen reader is given for a command's text: Qt takes out each single "&" (the mark of a shortcut letter) and turns "&&" into "&".
inline QString spoken(const QString &text)
{
    QString out;
    for (int i = 0; i < text.size(); ++i) {
        if (text[i] == QLatin1Char('&')) {
            if (i + 1 < text.size() && text[i + 1] == QLatin1Char('&')) out += QLatin1Char('&'), ++i;
            continue;
        }
        out += text[i];
    }
    return out;
}

// Why a name or tooltip, as it is given to a screen reader (not trimmed), is spelled so that it reads badly, or empty when it reads well: two spaces in a row (a letter or sign that was
// taken out, such as the "&" of "Queries & Connections" read as a shortcut mark), a space at the start or end, a control or invisible character, an "&" that was meant to be taken out,
// or the same words twice ("Line Line").
inline QString badSpelling(const QString &raw)
{
    for (int i = 1; i < raw.size(); ++i)
        if (raw[i].isSpace() && raw[i - 1].isSpace() && raw[i] != QLatin1Char('\n') && raw[i - 1] != QLatin1Char('\n')) return QStringLiteral("two spaces in a row: \"%1\"").arg(raw);
    if (!raw.isEmpty() && (raw.front().isSpace() || raw.back().isSpace())) return QStringLiteral("a space at the start or end: \"%1\"").arg(raw);
    for (const QChar c : raw) {
        if (c == QLatin1Char('\n')) continue;   // (a line of a message, or of a tip)
        const QChar::Category k = c.category();
        if (k == QChar::Other_Control || k == QChar::Other_Format || k == QChar::Other_PrivateUse || k == QChar::Other_Surrogate || c == QChar(0xFFFC) || c == QChar(0xFFFD) || c == QChar(0x2028) || c == QChar(0x2029))
            return QStringLiteral("a control character (U+%1): \"%2\"").arg(int(c.unicode()), 4, 16, QLatin1Char('0')).arg(raw);
    }
    if (raw.contains(QLatin1String("&&"))) return QStringLiteral("a stray &: \"%1\"").arg(raw);
    const QStringList words = raw.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.size() >= 2 && words.size() % 2 == 0 && words.mid(0, words.size() / 2) == words.mid(words.size() / 2)) return QStringLiteral("the same words twice: \"%1\"").arg(raw);
    return QString();
}

// Whether the name a button is given keeps every sign (not a letter, a number, or a space) that its command's text has: "Show/Hide ¶" read as "Show/Hide " lost one. Empty when it does; else what was lost.
inline QString lostSign(const QToolButton *b, const QString &name)
{
    if (!b->defaultAction()) return QString();
    QString text = jp::withoutMnemonic(b->defaultAction()->text());
    text.remove(QLatin1String("...")).remove(QChar(0x2026));
    for (const QChar c : text)
        if (!c.isLetterOrNumber() && !c.isSpace() && !name.contains(c)) return QStringLiteral("the name \"%1\" lost the sign %2 of the command's text \"%3\"").arg(name, QString(c), text);
    return QString();
}

inline QString nameOf(QWidget *w)
{
    // (a combo box's interface answers with its current text whatever name it was given: the field's name is its description, which is what counts)
    if (qobject_cast<QComboBox *>(w)) return w->accessibleDescription();
    if (QAccessibleInterface *i = QAccessible::queryAccessibleInterface(w)) return i->text(QAccessible::Name);
    return QString();
}

// Whether a person could see the widget when its window is shown: not hidden itself, nor under a hidden parent, except the pages of a stack or tabs (a person can turn to those).
inline bool reachable(const QWidget *w, const QWidget *root)
{
    for (const QWidget *a = w; a && a != root; a = a->parentWidget()) {
        if (a->isHidden() && !qobject_cast<const QStackedWidget *>(a->parentWidget())) return false;
        if (a->windowType() != Qt::Widget && a != w && a != root) return false;   // (another window: audited on its own)
    }
    return true;
}

inline bool insideInternals(const QWidget *w, const QWidget *root)
{
    for (const QWidget *a = w; a && a != root; a = a->parentWidget()) {
        if (a != w && (qobject_cast<const QAbstractSpinBox *>(a) || qobject_cast<const QComboBox *>(a) || qobject_cast<const QAbstractItemView *>(a) || qobject_cast<const QAbstractSlider *>(a) || qobject_cast<const QTabBar *>(a))) return true;
        // (the pages of a tab widget are the program's own, under the toolkit's stack)
        if (a->objectName().startsWith(QLatin1String("qt_")) && a->objectName() != QLatin1String("qt_tabwidget_stackedwidget")) return true;
    }
    return false;
}

inline bool interactive(const QWidget *w)
{
    if (qobject_cast<const QScrollBar *>(w) || qobject_cast<const QTabWidget *>(w) || qobject_cast<const QScrollArea *>(w) || qobject_cast<const QStackedWidget *>(w)) return false;
    // (Qt's own parts of a dialog it supplies, such as the color picker's panels: not the program's to name)
    if (QByteArrayView(w->metaObject()->className()).startsWith("QtPrivate::")) return false;
    if (qobject_cast<const QAbstractButton *>(w) || qobject_cast<const QComboBox *>(w) || qobject_cast<const QAbstractSpinBox *>(w) || qobject_cast<const QAbstractSlider *>(w)
        || qobject_cast<const QAbstractItemView *>(w) || qobject_cast<const QLineEdit *>(w) || qobject_cast<const QTextEdit *>(w) || qobject_cast<const QPlainTextEdit *>(w))
        return true;
    if (auto *g = qobject_cast<const QGroupBox *>(w)) return g->isCheckable();
    // a control the program paints itself: it takes the keyboard
    return w->focusPolicy() != Qt::NoFocus && !qobject_cast<const QTabBar *>(w);
}

inline QString describe(const QString &app, const QString &where, const QWidget *w, const QWidget *root, const QString &why)
{
    const QPoint p = w->isWindow() ? QPoint() : w->mapTo(root, QPoint());
    // (what a person could tell it by: the nearest parent that has a name, and its text)
    QString near;
    for (const QWidget *a = w->parentWidget(); a && a != root && near.size() < 60; a = a->parentWidget()) near += QString::fromLatin1(a->metaObject()->className()) + QLatin1Char('<');
    QString text;
    if (auto *c = qobject_cast<const QComboBox *>(w)) text = c->currentText();
    else if (w->metaObject()->className() == QByteArrayView("QWidget")) text = QStringLiteral("%1x%2, %3 children, %4").arg(w->width()).arg(w->height()).arg(w->children().size()).arg(w->parentWidget() ? w->parentWidget()->objectName() : QString());
    if (w->metaObject()->className() == QByteArrayView("QWidget")) {
        QStringList props;
        for (const QByteArray &n : w->dynamicPropertyNames()) props << QString::fromLatin1(n);
        text += QStringLiteral(" props=%1 style=%2 tip=%3").arg(props.join(QLatin1Char(',')), w->styleSheet().left(40), w->toolTip());
    }
    return QStringLiteral("%1 / %2 / %3 / %4 / %5,%6 (%7) in %8 %9").arg(app, where, QString::fromLatin1(w->metaObject()->className()), w->objectName().isEmpty() ? QStringLiteral("-") : w->objectName()).arg(p.x()).arg(p.y()).arg(why, near, text);
}

// Why a box's name does not suit a screen reader although it is one: a number alone, such as a row's "1", says nothing of what the box is (a menu command may be one: 1.5), or it is too long to hear on every focus, or ends in a colon; "" when it suits.
inline QString badBoxName(const QString &raw)
{
    const QString name = stripped(raw);
    static const QRegularExpression digits(QStringLiteral("^[0-9 .,]+$"));
    if (digits.match(name).hasMatch()) return QStringLiteral("only a number: ") + name;
    if (name.size() > 60) return QStringLiteral("a name over 60 characters: ") + name;
    if (name.endsWith(QLatin1Char(':'))) return QStringLiteral("a name that ends in a colon: ") + name;
    return QString();
}

// The actions of a menu (and of its submenus) that a screen reader would read with no name; menus opened from the buttons of `root` are not walked here, see unnamedMenus.
inline void menuProblems(const QString &app, const QString &where, QMenu *menu, QStringList &out, QSet<const QMenu *> &seen, int depth = 0)
{
    if (!menu || depth > 8 || seen.contains(menu)) return;
    seen.insert(menu);
    for (QAction *a : menu->actions()) {
        if (a->isSeparator()) continue;
        if (auto *wa = qobject_cast<QWidgetAction *>(a); wa && wa->defaultWidget()) continue;
        QString why = badName(a->text());
        if (why.isEmpty()) why = badSpelling(spoken(a->text()));
        if (!why.isEmpty()) out << QStringLiteral("%1 / %2 / menu action / %3 / %4 (%5)").arg(app, where, menu->objectName().isEmpty() ? QStringLiteral("-") : menu->objectName(), a->objectName().isEmpty() ? QStringLiteral("-") : a->objectName(), why);
        if (a->menu()) menuProblems(app, where, a->menu(), out, seen, depth + 1);
    }
}

inline bool textNamed(const QWidget *w)
{
    const QByteArrayView c(w->metaObject()->className());
    return c == "QPushButton" || c == "QToolButton" || c == "QAbstractButton";
}

// Every unnamed interactive control under `root` (the root's own windows apart), and every unnamed command in the menus its buttons open.
inline QStringList unnamedIn(const QString &app, const QString &where, QWidget *root)
{
    QStringList out;
    QSet<const QMenu *> seen;
    QSet<QString> shown;
    // (the boxes of one page of a stack are seen together; the pages are turned to one at a time)
    auto pageOf = [root](const QWidget *w) {
        for (const QWidget *a = w; a && a != root; a = a->parentWidget())
            if (qobject_cast<const QStackedWidget *>(a->parentWidget())) return a;
        return static_cast<const QWidget *>(root);
    };
    // (a person turns to each tab and page: the boxes on one are named as it is shown)
    for (QStackedWidget *stack : root->findChildren<QStackedWidget *>()) {
        if (!stack->isVisibleTo(root) || stack->count() < 2) continue;
        const int was = stack->currentIndex();
        for (int i = 0; i < stack->count(); ++i)
            if (i != was) stack->setCurrentIndex(i);
        stack->setCurrentIndex(was);
    }
    QList<QWidget *> all = root->findChildren<QWidget *>();
    all.prepend(root);
    for (QWidget *w : std::as_const(all)) {
        if (w != root && (!reachable(w, root) || insideInternals(w, root))) continue;
        if (auto *tabs = qobject_cast<QTabBar *>(w)) {
            for (int i = 0; i < tabs->count(); ++i)
                if (const QString why = badName(tabs->tabText(i)); !why.isEmpty() && tabs->isTabVisible(i)) out << describe(app, where, w, root, QStringLiteral("tab %1: %2").arg(i).arg(why));
            continue;
        }
        if (auto *b = qobject_cast<QToolButton *>(w)) menuProblems(app, where, b->menu(), out, seen);
        if (auto *m = qobject_cast<QMenu *>(w); m && w != root) menuProblems(app, where, m, out, seen);
        if (!interactive(w) || w->isWindow()) continue;
        if (auto *line = qobject_cast<QLineEdit *>(w); line && line->isHidden()) continue;
        ++examined();
        const QString name = nameOf(w);
        if (const QString why = badName(name); !why.isEmpty()) out << describe(app, where, w, root, why);
        else if (const QString spelled = badSpelling(name); !spelled.isEmpty()) out << describe(app, where, w, root, spelled);
        else if (auto *tb = qobject_cast<QToolButton *>(w); tb && !lostSign(tb, name).isEmpty()) out << describe(app, where, w, root, lostSign(tb, name));
        else if (qobject_cast<QAbstractButton *>(w) && !Qt::mightBeRichText(w->toolTip()) && !badSpelling(QString(w->toolTip())).isEmpty()) out << describe(app, where, w, root, QStringLiteral("tooltip: ") + badSpelling(QString(w->toolTip())));
        else if (const QString long_ = badBoxName(name); !long_.isEmpty() && (qobject_cast<QAbstractButton *>(w) ? long_.contains(QLatin1String("colon")) : (qobject_cast<QComboBox *>(w) || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QLineEdit *>(w) || qobject_cast<QTextEdit *>(w) || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QAbstractItemView *>(w) || qobject_cast<QAbstractSlider *>(w)))) out << describe(app, where, w, root, long_);
        // two boxes of one dialog or page that a person can see together and that read the same (a check box or a radio button is named by its own text, so two may agree)
        // (a plain push or tool button is named by its own text, which a dialog repeats on purpose: Add, Remove, Reset to base; a button of a class of the program's own, such as a gallery's, has a name given in code and is held to it)
        else if (!qobject_cast<QCheckBox *>(w) && !qobject_cast<QRadioButton *>(w) && !(qobject_cast<QAbstractButton *>(w) && textNamed(w)) && w->isVisibleTo(pageOf(w))) {
            // (a slider and the number box beside it are one setting and read the same on purpose, as in every fill, line, and stop editor; two sliders, or two number boxes, may not)
            const QString key = QString::number(quintptr(pageOf(w))) + (qobject_cast<QAbstractSlider *>(w) ? QLatin1String("|slider|") : QLatin1String("|")) + stripped(name);
            if (shown.contains(key)) out << QStringLiteral("%1 / %2 / SameName / %3 / %4,%5 (two boxes read \"%3\") near %6").arg(app, where, stripped(name).remove(QLatin1Char('|')).remove(QLatin1String(" / ")))
                                               .arg(w->mapTo(root, QPoint()).x()).arg(w->mapTo(root, QPoint()).y()).arg(QString::fromLatin1(w->metaObject()->className()));
            shown.insert(key);
        }
    }
    return out;
}

} // namespace a11y
