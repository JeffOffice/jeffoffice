#include "app/ribbonbuilder.h"

#include "app/icons.h"
#include "app/plaintext.h"
#include "app/ribbon.h"

#include <QAction>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QRegularExpression>
#include <QToolButton>
#include <QAbstractButton>
#include <QComboBox>
#include <atomic>
#include <functional>
#include <memory>
#include <QAbstractSpinBox>

namespace jp {

static void nameUnnamedControls(QWidget *r);

namespace {

// Everything the file shows goes through the "Ribbon" translation context.
QString tr(const QString &s) { return QCoreApplication::translate("Ribbon", s.toUtf8().constData()); }

class Builder : public std::enable_shared_from_this<Builder> {
public:
    Builder(Ribbon *r, const RibbonParts &parts, QObject *owner)
        : m_r(r), m_p(parts), m_owner(owner)
    {
        // Menus hang off the window, as they did when the code built them.
        m_menuParent = qobject_cast<QWidget *>(owner);
        if (!m_menuParent) m_menuParent = r->window();
    }

    // Tabs added to a ribbon that already holds others: the names get `prefix` in front (the header shows the name without it), and the file's KeyTip, quick toolbar, and menu tabs stay the ribbon's own.
    void addOnlyWithPrefix(const QString &prefix)
    {
        m_addOnly = true;
        m_prefix = prefix;
    }

    void build(const QJsonObject &root)
    {
        allow(root, {"fileKeytip", "quickAccess", "templates", "tabs"}, QStringLiteral("the file"));
        if (!m_addOnly) m_r->setFileKeytip(keytipOf(root, "fileKeytip"));
        m_templates = root.value(QLatin1String("templates")).toObject();
        m_lazy = lazyRibbonTabs() && !m_addOnly;
        if (!m_addOnly) noteMenuCommands(root.value(QLatin1String("tabs")).toArray());
        if (m_lazy) collectDefinitions(root.value(QLatin1String("tabs")));
        if (!m_addOnly)
            for (const QJsonValue &v : root.value(QLatin1String("quickAccess")).toArray()) quickAccess(v);
        const QJsonArray tabs = root.value(QLatin1String("tabs")).toArray();
        if (tabs.isEmpty()) problem(QStringLiteral("the file has no tabs"));
        for (const QJsonValue &v : tabs) tab(v.toObject());
    }

    QStringList problems() const { return m_problems; }

    // Which tab each command that opens a menu from its button is on, read from the file so that it is known before a tab is made (Customize the ribbon brings the menu along with the command).
    void noteMenuCommands(const QJsonArray &tabs)
    {
        QHash<QString, QString> found;
        auto idOf = [](const QJsonValue &v) { return v.isString() ? v.toString() : v.toObject().value(QLatin1String("id")).toString(); };
        std::function<void(const QJsonArray &, const QString &)> items = [&](const QJsonArray &list, const QString &tab) {
            for (const QJsonValue &iv : list) {
                const QJsonObject o = iv.toObject();
                for (const char *key : {"large", "small", "icon", "button"})
                    if (o.contains(QLatin1String(key)) && o.contains(QLatin1String("menu")) && !found.contains(idOf(o.value(QLatin1String(key))))) found.insert(idOf(o.value(QLatin1String(key))), tab);
                if (o.contains(QLatin1String("row"))) items(o.value(QLatin1String("row")).toArray(), tab);
                if (o.contains(QLatin1String("grid")))
                    for (const QJsonValue &row : o.value(QLatin1String("grid")).toArray()) items(row.toArray(), tab);
            }
        };
        for (const QJsonValue &tv : tabs) {
            const QJsonObject t = tv.toObject();
            const QString name = t.value(QLatin1String("name")).toString();
            for (const QJsonValue &gv : t.value(QLatin1String("groups")).toArray()) {
                QJsonObject g = gv.toObject();
                if (g.contains(QLatin1String("use"))) g = m_templates.value(g.value(QLatin1String("use")).toString()).toObject();
                items(g.value(QLatin1String("items")).toArray(), name);
            }
        }
        m_r->setMenuCommandTabs(found);
    }

private:
    // A command the file defines inline can be used by its id in a tab made before the tab that defines it, so (with tabs made late) the definitions are found first.
    void collectDefinitions(const QJsonValue &v)
    {
        if (v.isArray()) {
            for (const QJsonValue &e : v.toArray()) collectDefinitions(e);
        } else if (v.isObject()) {
            const QJsonObject o = v.toObject();
            if (o.value(QLatin1String("id")).isString() && o.value(QLatin1String("text")).isString()) {
                const QString id = o.value(QLatin1String("id")).toString();
                if (!m_defined.contains(id)) m_defined.insert(id, o);
            }
            for (auto it = o.begin(); it != o.end(); ++it) collectDefinitions(it.value());
        }
    }

    // ---- reporting ----
    void problem(const QString &what)
    {
        const QString line = m_where.isEmpty() ? what : QStringLiteral("%1 (in %2)").arg(what, m_where);
        if (!m_problems.contains(line)) m_problems << line;
    }

    // A misspelled key would silently do nothing, so unknown keys are problems.
    void allow(const QJsonObject &o, std::initializer_list<const char *> keys, const QString &what)
    {
        for (auto it = o.begin(); it != o.end(); ++it) {
            bool known = false;
            for (const char *k : keys) known = known || it.key() == QLatin1String(k);
            if (!known) problem(QStringLiteral("unknown key \"%1\" in %2").arg(it.key(), what));
        }
    }

    bool flag(const QJsonObject &o, const char *key)
    {
        const QJsonValue v = o.value(QLatin1String(key));
        if (v.isUndefined()) return false;
        if (!v.isBool()) problem(QStringLiteral("\"%1\" must be true or false").arg(QLatin1String(key)));
        return v.toBool();
    }

    QString str(const QJsonObject &o, const char *key)
    {
        const QJsonValue v = o.value(QLatin1String(key));
        if (v.isUndefined()) return QString();
        if (!v.isString()) problem(QStringLiteral("\"%1\" must be a string").arg(QLatin1String(key)));
        return v.toString();
    }

    QString keytipOf(const QJsonObject &o, const char *key = "keytip")
    {
        static const QRegularExpression valid(QStringLiteral("^[A-Z0-9]{1,2}$"));
        const QString k = str(o, key);
        if (!k.isEmpty() && !valid.match(k).hasMatch()) problem(QStringLiteral("KeyTip \"%1\" isn't one or two of A-Z and 0-9").arg(k));
        return k;
    }

    void tagged(QObject *w, const QJsonObject &o)
    {
        const QString k = keytipOf(o);
        if (w && !k.isEmpty()) setKeytip(w, k);
    }

    // ---- commands, menus, widgets ----
    QAction *command(const QJsonValue &v)
    {
        if (v.isString()) {
            const QString id = v.toString();
            if (QAction *a = m_inline.value(id)) return a;
            if (QAction *a = m_p.action ? m_p.action(id) : nullptr) return a;
            if (const auto d = m_defined.constFind(id); d != m_defined.constEnd()) return command(QJsonValue(*d));
            problem(QStringLiteral("unknown command \"%1\"").arg(id));
            return nullptr;
        }
        if (!v.isObject()) {
            problem(QStringLiteral("a command is an id or an {id, text, icon} object"));
            return nullptr;
        }
        const QJsonObject o = v.toObject();
        allow(o, {"id", "text", "icon"}, QStringLiteral("a command"));
        const QString id = str(o, "id"), text = str(o, "text"), iconName = str(o, "icon");
        if (id.isEmpty() || text.isEmpty()) {
            problem(QStringLiteral("a ribbon-only command needs an id and text"));
            return nullptr;
        }
        if (!iconName.isEmpty() && !QFile::exists(QStringLiteral(":/icons/%1.svg").arg(iconName)))
            problem(QStringLiteral("unknown icon \"%1\"").arg(iconName));
        if (QAction *a = m_inline.value(id)) {
            // A template repeats its definitions; any other disagreement is a typo.
            if (a->text() != jp::menuText(tr(text))) problem(QStringLiteral("command \"%1\" is defined twice with different text").arg(id));
            return a;
        }
        if (m_p.action && m_p.action(id)) {
            problem(QStringLiteral("command \"%1\" is already a command; refer to it by id").arg(id));
            return nullptr;
        }
        auto *a = new QAction(jp::menuText(tr(text)), m_owner);
        if (!iconName.isEmpty()) a->setIcon(icon(iconName));
        a->setObjectName(id);   // the command's id, as for every other command
        // (a ribbon-only command goes through the same first step as every other command, even one that does nothing but open a menu)
        const auto fn = m_p.triggers.value(id);
        const auto before = m_p.beforeCommand;
        if (fn || before)
            QObject::connect(a, &QAction::triggered, a, [fn, before, id] {
                if (before && before(id)) return;
                if (fn) fn();
            });
        m_inline.insert(id, a);
        return a;
    }

    QMenu *menu(const QJsonValue &spec, QWidget *parent)
    {
        if (spec.isUndefined()) return nullptr;
        if (spec.isString()) {
            const QString s = spec.toString();
            if (!s.startsWith(QLatin1Char('@'))) {
                problem(QStringLiteral("a menu is a list, or \"@name\" for one built in code (not \"%1\")").arg(s));
                return nullptr;
            }
            const QString name = s.mid(1);
            const auto it = m_p.menus.constFind(name);
            if (it == m_p.menus.constEnd()) {
                problem(QStringLiteral("unknown menu \"%1\"").arg(name));
                return nullptr;
            }
            QMenu *m = (*it)(parent);
            if (!m) problem(QStringLiteral("menu \"%1\" was not created").arg(name));
            return m;
        }
        if (!spec.isArray()) {
            problem(QStringLiteral("a menu is a list, or \"@name\" for one built in code"));
            return nullptr;
        }
        auto *m = new QMenu(parent);
        fill(m, spec.toArray());
        return m;
    }

    void fill(QMenu *m, const QJsonArray &entries)
    {
        for (const QJsonValue &e : entries) {
            if (e.isString() && e.toString() == QLatin1String("-")) {
                m->addSeparator();
            } else if (e.isString()) {
                if (QAction *a = command(e)) m->addAction(a);
            } else if (e.isObject() && e.toObject().contains(QLatin1String("section"))) {
                const QJsonObject o = e.toObject();
                allow(o, {"section"}, QStringLiteral("a menu section"));
                m->addSection(tr(str(o, "section")));
            } else if (e.isObject() && e.toObject().contains(QLatin1String("submenu"))) {
                const QJsonObject o = e.toObject();
                allow(o, {"submenu", "icon", "menu"}, QStringLiteral("a submenu"));
                const QString title = tr(str(o, "submenu")), iconName = str(o, "icon");
                if (!iconName.isEmpty() && !QFile::exists(QStringLiteral(":/icons/%1.svg").arg(iconName)))
                    problem(QStringLiteral("unknown icon \"%1\"").arg(iconName));
                const QJsonValue spec = o.value(QLatin1String("menu"));
                if (spec.isString()) {
                    // (a menu built in code, "@name": it is the submenu, with the title and icon given here)
                    if (QMenu *sub = menu(spec, m)) {
                        sub->setTitle(title);
                        if (!iconName.isEmpty()) sub->setIcon(icon(iconName));
                        m->addMenu(sub);
                    }
                } else {
                    QMenu *sub = iconName.isEmpty() ? m->addMenu(title) : m->addMenu(icon(iconName), title);
                    if (!spec.isArray()) problem(QStringLiteral("submenu \"%1\" needs a \"menu\" list, or \"@name\" for one built in code").arg(title));
                    else fill(sub, spec.toArray());
                }
            } else if (QAction *a = command(e)) {
                m->addAction(a);
            }
        }
    }

    QWidget *widget(const QString &name)
    {
        const auto it = m_p.widgets.constFind(name);
        if (it == m_p.widgets.constEnd()) {
            problem(QStringLiteral("unknown widget \"%1\"").arg(name));
            return nullptr;
        }
        QWidget *w = (*it)();
        if (!w) problem(QStringLiteral("widget \"%1\" was not created").arg(name));
        else w->setProperty("ribbonWidget", name);   // (what a read-only document does with it is decided by the name)
        return w;
    }

    // The menu of an item that has one, and whether it splits.
    QMenu *itemMenu(const QJsonObject &o, bool *split)
    {
        *split = flag(o, "split");
        QMenu *m = menu(o.value(QLatin1String("menu")), m_menuParent);
        if (*split && o.value(QLatin1String("menu")).isUndefined()) problem(QStringLiteral("\"split\" needs a \"menu\""));
        return m;
    }

    // ---- layout ----
    void quickAccess(const QJsonValue &v)
    {
        QJsonValue cmd = v;
        QString k;
        QJsonValue menuSpec;
        bool split = false;
        if (v.isObject()) {
            allow(v.toObject(), {"cmd", "keytip", "menu", "split"}, QStringLiteral("a quick access button"));
            cmd = v.toObject().value(QLatin1String("cmd"));
            k = keytipOf(v.toObject());
            menuSpec = v.toObject().value(QLatin1String("menu"));
            split = flag(v.toObject(), "split");
        }
        QAction *a = command(cmd);
        if (!a) return;
        if (split && menuSpec.isUndefined()) problem(QStringLiteral("\"split\" needs a \"menu\""));
        QToolButton *b = m_r->addQuickAccess(a, menu(menuSpec, m_menuParent), split);
        if (!k.isEmpty()) setKeytip(b, k);
    }

    void tab(const QJsonObject &o)
    {
        allow(o, {"name", "keytip", "context", "color", "groups"}, QStringLiteral("a tab"));
        const QString name = str(o, "name"), context = str(o, "context"), colorName = str(o, "color");
        if (name.isEmpty()) {
            problem(QStringLiteral("a tab needs a name"));
            return;
        }
        m_where = name;
        if (m_r->tab(m_prefix + name)) problem(QStringLiteral("two tabs are named \"%1\"").arg(name));
        QColor color;
        if (!context.isEmpty()) {
            color = m_p.colors.value(colorName);
            if (!color.isValid()) problem(QStringLiteral("unknown color \"%1\"").arg(colorName));
        }
        RibbonTab *t = m_r->addTab(m_prefix + name, context, color, tr(name), m_lazy && m_r->tabCount() > 0);   // (the first tab is the one showing at the start)
        m_r->setTabKeytip(t, keytipOf(o));
        const QJsonArray groups = o.value(QLatin1String("groups")).toArray();
        if (groups.isEmpty()) problem(QStringLiteral("a tab needs groups"));
        if (m_lazy && m_r->tabCount() > 1) {
            // (the others are made when first shown)
            t->setBuilder([self = shared_from_this(), name, groups](RibbonTab *page) { self->buildGroups(page, name, groups, true); });
            m_where.clear();
            return;
        }
        buildGroups(t, name, groups, false);
        m_where.clear();
    }

    void buildGroups(RibbonTab *t, const QString &name, const QJsonArray &groups, bool late)
    {
        const QString was = m_where;
        const qsizetype known = m_problems.size();
        m_where = name;
        for (const QJsonValue &g : groups) group(t, g.toObject());
        t->finish();
        m_where = was;
        if (!late) return;
        nameUnnamedControls(t);
        for (qsizetype i = known; i < m_problems.size(); ++i) qWarning("ribbon: %s", qPrintable(m_problems[i]));
    }

    void group(RibbonTab *t, QJsonObject o)
    {
        QString k;
        if (o.contains(QLatin1String("use"))) {
            allow(o, {"use", "keytip"}, QStringLiteral("a group that uses a template"));
            const QString use = str(o, "use");
            k = keytipOf(o);
            const QJsonObject tpl = m_templates.value(use).toObject();
            if (tpl.isEmpty()) {
                problem(QStringLiteral("unknown template \"%1\"").arg(use));
                return;
            }
            o = tpl;
            if (!k.isEmpty()) o.insert(QStringLiteral("keytip"), k);
        }
        allow(o, {"name", "keytip", "launcher", "launcherTip", "launcherKeytip", "items"}, QStringLiteral("a group"));
        const QString name = str(o, "name");
        if (name.isEmpty()) {
            problem(QStringLiteral("a group needs a name"));
            return;
        }
        const QString tabName = m_where.section(QLatin1String(" / "), 0, 0);
        m_where = tabName + QStringLiteral(" / ") + name;
        RibbonGroup *g = t->addGroup(tr(name));
        g->setId(name);
        tagged(g, o);
        for (const QJsonValue &it : o.value(QLatin1String("items")).toArray()) item(g, it.toObject());
        if (o.contains(QLatin1String("launcher"))) {
            const QString l = str(o, "launcher");
            const auto fn = m_p.launchers.value(l);
            if (!fn) {
                problem(QStringLiteral("unknown launcher \"%1\"").arg(l));
            } else {
                const QString tip = str(o, "launcherTip");
                g->setLauncher(fn, tip.isEmpty() ? QString() : tr(tip));
                const QString lk = keytipOf(o, "launcherKeytip");
                if (!lk.isEmpty()) setKeytip(g->launcher(), lk);
            }
        } else if (o.contains(QLatin1String("launcherTip")) || o.contains(QLatin1String("launcherKeytip"))) {
            problem(QStringLiteral("a launcher tip or KeyTip needs a \"launcher\""));
        }
        m_where = tabName;
    }

    void item(RibbonGroup *g, const QJsonObject &o)
    {
        bool split = false;
        if (o.contains(QLatin1String("large"))) {
            allow(o, {"large", "menu", "split", "keytip"}, QStringLiteral("a large button"));
            QMenu *m = itemMenu(o, &split);
            if (QAction *a = command(o.value(QLatin1String("large")))) tagged(g->addLarge(a, m, split), o);
        } else if (o.contains(QLatin1String("small"))) {
            allow(o, {"small", "menu", "split", "iconOnly", "keytip"}, QStringLiteral("a small button"));
            QMenu *m = itemMenu(o, &split);
            const bool iconOnly = flag(o, "iconOnly");
            if (QAction *a = command(o.value(QLatin1String("small")))) tagged(g->addSmall(a, m, split, iconOnly), o);
        } else if (o.contains(QLatin1String("row"))) {
            allow(o, {"row"}, QStringLiteral("a row"));
            QList<QWidget *> widgets;
            for (const QJsonValue &v : o.value(QLatin1String("row")).toArray())
                if (QWidget *w = rowItem(v.toObject())) widgets << w;
            g->addRow(widgets);
        } else if (o.contains(QLatin1String("grid"))) {
            allow(o, {"grid"}, QStringLiteral("a grid"));
            QList<QList<QWidget *>> rows;
            for (const QJsonValue &r : o.value(QLatin1String("grid")).toArray()) {
                QList<QWidget *> cells;
                for (const QJsonValue &v : r.toArray())
                    if (QWidget *w = rowItem(v.toObject())) cells << w;
                rows << cells;
            }
            g->addGrid(rows);
        } else if (o.contains(QLatin1String("widget"))) {
            allow(o, {"widget", "keytip"}, QStringLiteral("a widget"));
            if (QWidget *w = widget(str(o, "widget"))) {
                g->addWidget(w);
                tagged(w, o);
            }
        } else if (o.contains(QLatin1String("separator"))) {
            allow(o, {"separator"}, QStringLiteral("a separator"));
            g->addSeparator();
        } else if (o.contains(QLatin1String("column"))) {
            allow(o, {"column"}, QStringLiteral("a column"));
            g->beginColumn();
        } else {
            problem(QStringLiteral("an item is large, small, row, grid, widget, separator or column"));
        }
    }

    QWidget *rowItem(const QJsonObject &o)
    {
        QWidget *w = nullptr;
        bool split = false;
        if (o.contains(QLatin1String("icon")) || o.contains(QLatin1String("button"))) {
            const bool iconOnly = o.contains(QLatin1String("icon"));
            allow(o, {iconOnly ? "icon" : "button", "menu", "split", "keytip"}, QStringLiteral("a row button"));
            QMenu *m = itemMenu(o, &split);
            QAction *a = command(o.value(QLatin1String(iconOnly ? "icon" : "button")));
            if (!a) return nullptr;
            QToolButton *b = ribbonButton(a, false, nullptr);
            if (iconOnly) b->setToolButtonStyle(Qt::ToolButtonIconOnly);
            if (m) {
                b->setMenu(m);
                b->setPopupMode(split ? QToolButton::MenuButtonPopup : QToolButton::InstantPopup);
            }
            w = b;
        } else if (o.contains(QLatin1String("check"))) {
            allow(o, {"check", "keytip"}, QStringLiteral("a check box"));
            QAction *a = command(o.value(QLatin1String("check")));
            if (!a) return nullptr;
            w = ribbonCheck(a, nullptr);
        } else if (o.contains(QLatin1String("widget"))) {
            allow(o, {"widget", "keytip"}, QStringLiteral("a row widget"));
            w = widget(str(o, "widget"));
        } else if (o.contains(QLatin1String("dropdown"))) {
            allow(o, {"dropdown", "menu", "keytip"}, QStringLiteral("a dropdown"));
            const QJsonObject d = o.value(QLatin1String("dropdown")).toObject();
            allow(d, {"icon", "tip"}, QStringLiteral("a dropdown"));
            const QString iconName = str(d, "icon"), tip = str(d, "tip");
            if (!iconName.isEmpty() && !QFile::exists(QStringLiteral(":/icons/%1.svg").arg(iconName)))
                problem(QStringLiteral("unknown icon \"%1\"").arg(iconName));
            auto *b = new QToolButton();
            b->setIcon(icon(iconName));
            b->setAutoRaise(true);
            b->setPopupMode(QToolButton::InstantPopup);
            if (QMenu *m = menu(o.value(QLatin1String("menu")), b)) b->setMenu(m);
            else problem(QStringLiteral("a dropdown needs a menu"));
            if (tip.isEmpty()) problem(QStringLiteral("a dropdown needs a tip (its name for screen readers)"));
            b->setToolTip(tr(tip));
            b->setAccessibleName(tr(tip));
            w = b;
        } else if (o.contains(QLatin1String("label"))) {
            allow(o, {"label"}, QStringLiteral("a label"));
            const QString text = str(o, "label");
            return new QLabel(text.isEmpty() ? QString() : tr(text));   // plain text: no KeyTip (an empty one, a blank cell, is not looked up)
        } else {
            problem(QStringLiteral("a row item is icon, button, check, widget, dropdown or label"));
            return nullptr;
        }
        tagged(w, o);
        return w;
    }

    Ribbon *m_r;
    RibbonParts m_p;
    QObject *m_owner;
    QWidget *m_menuParent = nullptr;
    QJsonObject m_templates;
    bool m_lazy = false, m_addOnly = false;
    QString m_prefix;
    QHash<QString, QJsonObject> m_defined;   // the file's inline commands, by id (with tabs made late)
    QHash<QString, QAction *> m_inline;   // commands the file made, by id
    QStringList m_problems;
    QString m_where;                      // "Home / Font", for messages
};

} // namespace

// A control with no name of its own for screen readers (a spin box, an
// icon-only dropdown) takes its tooltip's, without the shortcut.
// Two controls of one tab that read the same ("Line" of the charts and "Line" of the sparklines, the two "Mark Entry" of References, the "Format Cells…" launchers of three groups, the
// two galleries' "Previous row") are given their group's name after their own, so that a screen reader user can tell them apart. (Groups that are folded to one button are named by their caption.)
static void tellSameNamesApart(QWidget *root)
{
    QList<RibbonTab *> tabs = root->findChildren<RibbonTab *>();
    if (auto *tab = qobject_cast<RibbonTab *>(root)) tabs.prepend(tab);
    for (RibbonTab *tab : std::as_const(tabs)) {
        QHash<QString, QList<QToolButton *>> byName;
        for (QToolButton *b : tab->findChildren<QToolButton *>()) {
            if (b->property("ribbonCollapsedGroup").toBool()) continue;
            const QString name = (b->accessibleName().isEmpty() ? ribbonShownText(b) : b->accessibleName()).simplified();
            if (!name.isEmpty()) byName[name] << b;
        }
        for (auto it = byName.constBegin(); it != byName.constEnd(); ++it) {
            if (it.value().size() < 2) continue;
            for (QToolButton *b : it.value()) {
                const RibbonGroup *g = nullptr;
                for (QWidget *a = b->parentWidget(); a && !g; a = a->parentWidget()) g = qobject_cast<RibbonGroup *>(a);
                if (!g || g->title().isEmpty()) continue;
                const QString suffix = QCoreApplication::translate("Ribbon", ", %1").arg(g->title());
                if (b->defaultAction()) setRibbonNameSuffix(b, suffix);
                else b->setAccessibleName(it.key() + suffix);
            }
        }
    }
}

static void nameUnnamedControls(QWidget *r)
{
    static const QRegularExpression shortcut(QStringLiteral("\\s*\\([^()]*\\)$"));
    for (QWidget *w : r->findChildren<QWidget *>()) {
        if (!w->accessibleName().isEmpty() || w->toolTip().isEmpty()) continue;
        auto *b = qobject_cast<QAbstractButton *>(w);
        if (b && !b->text().isEmpty()) continue;
        if (!b && !qobject_cast<QAbstractSpinBox *>(w) && !qobject_cast<QComboBox *>(w)) continue;
        w->setAccessibleName(withoutMnemonic(w->toolTip().remove(shortcut)));
    }
    tellSameNamesApart(r);
    describeForScreenReaders(r);
}

void describeForScreenReaders(QWidget *root)
{
    for (QWidget *w : root->findChildren<QWidget *>()) {
        // A box one types in hands the focus to its typing field, which is
        // what Windows' screen readers then name.
        if (auto *c = qobject_cast<QComboBox *>(w); c && c->lineEdit()) {
            if (c->lineEdit()->accessibleName().isEmpty()) c->lineEdit()->setAccessibleName(c->accessibleName());
            if (c->lineEdit()->whatsThis().isEmpty()) {
                const QString about = !c->whatsThis().isEmpty() ? c->whatsThis() : !c->accessibleDescription().isEmpty() ? c->accessibleDescription() : c->toolTip();
                // plain: reviewed: the ribbon's own strings
                c->lineEdit()->setWhatsThis(about);
                c->lineEdit()->setAccessibleDescription(about);
            }
        }
        // Qt gives Windows a control's description as its full description,
        // which not every screen reader reads; its help text (What's This)
        // carries the same, or the tooltip with its shortcut.
        if (!w->whatsThis().isEmpty()) continue;
        const QString about = !w->accessibleDescription().isEmpty() ? w->accessibleDescription() : w->toolTip();
        if (about.isEmpty()) continue;
        // A button showing a command copies the command's texts, again at
        // each change of it, so the command carries this one.
        if (auto *b = qobject_cast<QToolButton *>(w); b && b->defaultAction()) {
            // plain: reviewed: the ribbon's own strings
            if (b->defaultAction()->whatsThis().isEmpty()) b->defaultAction()->setWhatsThis(about);
        } else {
            // plain: reviewed: the ribbon's own strings
            w->setWhatsThis(about);
        }
    }
}

static std::atomic<int> g_lazyTabs{0};
void setLazyRibbonTabs(bool on) { g_lazyTabs = on ? 1 : 0; }
bool lazyRibbonTabs()
{
    if (qEnvironmentVariableIsSet("JP_EAGER_RIBBON")) return false;
    if (qEnvironmentVariableIsSet("JP_LAZY_RIBBON")) return true;
    return g_lazyTabs != 0;
}

bool buildRibbon(Ribbon *r, const QByteArray &json, const RibbonParts &parts, QObject *actionOwner, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (doc.isNull() || !doc.isObject()) {
        if (error) *error = QStringLiteral("ribbon file isn't valid JSON: %1 (at byte %2)").arg(pe.errorString()).arg(pe.offset);
        return false;
    }
    const auto b = std::make_shared<Builder>(r, parts, actionOwner);
    b->build(doc.object());
    nameUnnamedControls(r);
    if (b->problems().isEmpty()) return true;
    if (error) *error = b->problems().join(QLatin1Char('\n'));
    return false;
}

bool addRibbonTabs(Ribbon *r, const QByteArray &json, const RibbonParts &parts, QObject *actionOwner, const QString &namePrefix, QString *error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (doc.isNull() || !doc.isObject()) {
        if (error) *error = QStringLiteral("ribbon file isn't valid JSON: %1 (at byte %2)").arg(pe.errorString()).arg(pe.offset);
        return false;
    }
    const auto b = std::make_shared<Builder>(r, parts, actionOwner);
    b->addOnlyWithPrefix(namePrefix);
    b->build(doc.object());
    for (int i = 0; i < r->tabCount(); ++i)
        if (r->tabName(i).startsWith(namePrefix)) nameUnnamedControls(r->tabPage(i));
    if (b->problems().isEmpty()) return true;
    if (error) *error = b->problems().join(QLatin1Char('\n'));
    return false;
}

} // namespace jp
