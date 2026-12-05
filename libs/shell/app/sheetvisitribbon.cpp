#include "app/sheetvisitribbon.h"

#include "app/icons.h"
#include "app/pagesheetedit.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "sheetedit/sheetcommands.h"

#include <QAction>
#include <QCoreApplication>
#include <QWidget>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScrollArea>
#include <QSet>
#include <QTimer>
#include <utility>
#include <QToolButton>

namespace jp {

namespace {

// The tab of the worksheet, as JeffCrunch's Home tab has its groups (the names and the KeyTips are its own, so a translation is there already).
constexpr const char *kTabs = R"JSON(
{"tabs":[{"name":"Home","keytip":"H","groups":[{"name":"Font","keytip":"ZF","items":[{"row":[{"icon":"fmt.growFont","keytip":"FG"},{"icon":"fmt.shrinkFont","keytip":"FK"}]},{"row":[{"icon":"fmt.bold","keytip":"1"},{"icon":"fmt.italic","keytip":"2"},{"icon":"fmt.underline","keytip":"3","split":true,"menu":["fmt.underline.single","fmt.underline.double"]},{"icon":"fmt.strike","keytip":"4"},{"icon":"fmt.borders","keytip":"B","split":true,"menu":["fmt.border.bottom","fmt.border.top","fmt.border.left","fmt.border.right","-","fmt.border.none","fmt.border.all","fmt.border.outside","fmt.border.thickOutside","-","fmt.border.bottomDouble","fmt.border.thickBottom","fmt.border.topBottom","fmt.border.topThickBottom","fmt.border.topDoubleBottom","-","fmt.border.insideH","fmt.border.insideV","fmt.border.inside"]}]}]},{"name":"Alignment","keytip":"ZA","items":[{"row":[{"icon":"fmt.alignTop","keytip":"AT"},{"icon":"fmt.alignMiddle","keytip":"AM"},{"icon":"fmt.alignBottom","keytip":"AB"},{"icon":{"id":"ribbon.orientation","text":"Orientation","icon":"rotate-ccw"},"keytip":"FQ","menu":["fmt.turn.none","fmt.turn.ccw","fmt.turn.cw","fmt.turn.vertical","fmt.turn.up","fmt.turn.down"]}]},{"row":[{"icon":"fmt.alignLeft","keytip":"AL"},{"icon":"fmt.alignCenter","keytip":"AC"},{"icon":"fmt.alignRight","keytip":"AR"},{"icon":"fmt.indentDec","keytip":"AO"},{"icon":"fmt.indentInc","keytip":"AN"}]},{"small":"fmt.wrap","keytip":"W"},{"small":"fmt.merge","keytip":"M","split":true,"menu":["fmt.merge.center","fmt.merge.across","fmt.merge.cells","fmt.merge.unmerge"]}]},{"name":"Number","keytip":"ZN","items":[{"row":[{"icon":"fmt.currency","keytip":"AA","split":true,"menu":["fmt.currency",{"section":"Accounting Number Format"},"fmt.accounting.usd","fmt.accounting.gbp","fmt.accounting.eur","fmt.accounting.jpy","fmt.accounting.cny","fmt.accounting.chf","-","fmt.numberGeneral"]},{"icon":"fmt.percent","keytip":"P"},{"icon":"fmt.comma","keytip":"K"},{"icon":"fmt.decimalInc","keytip":"0"},{"icon":"fmt.decimalDec","keytip":"9"}]}]},{"name":"Cells","keytip":"ZL","items":[{"large":{"id":"ribbon.insertCells","text":"Insert","icon":"plus"},"keytip":"I","menu":["cells.insert.rows","cells.insert.columns","sheet.insert","sheet.insertEnd"]},{"large":{"id":"ribbon.deleteCells","text":"Delete","icon":"trash-2"},"keytip":"D","menu":["cells.delete.rows","cells.delete.columns"]},{"large":{"id":"ribbon.formatCells","text":"Format","icon":"table-properties"},"keytip":"O","menu":["format.fitRow","format.fitColumn","-","format.hideRows","format.hideColumns","format.unhideRows","format.unhideColumns"]}]},{"name":"Editing","keytip":"ZE","items":[{"small":"edit.undo","keytip":"UN"},{"small":"edit.redo","keytip":"RE"},{"small":"edit.selectAll","keytip":"SA"},{"small":"edit.fill","keytip":"FI","split":true,"menu":["fill.down","fill.right","fill.up","fill.left"]},{"small":"edit.clear","keytip":"E","split":true,"menu":["edit.clear.all","edit.clear.formats","edit.clear.contents"]}]}]}]}
)JSON";

const QString kPrefix = QStringLiteral("sheetvisit:");

// Every id the file names, in the order it names them (menus too).
void collectIds(const QJsonValue &v, QStringList *out)
{
    if (v.isArray()) {
        for (const QJsonValue &e : v.toArray()) collectIds(e, out);
    } else if (v.isObject()) {
        for (const QJsonValue &e : v.toObject()) collectIds(e, out);
    } else if (v.isString()) {
        const QString s = v.toString();
        static const QSet<QString> prefixes = {QStringLiteral("cells."), QStringLiteral("format."), QStringLiteral("fill."), QStringLiteral("edit."), QStringLiteral("sheet."), QStringLiteral("fmt.")};
        for (const QString &p : prefixes)
            if (s.startsWith(p) && !s.contains(QLatin1Char(' '))) {
                *out << s;
                break;
            }
    }
}

// Every string under the keys that the builder translates, in the order met.
void collectTexts(const QJsonValue &v, QStringList *out)
{
    if (v.isArray()) {
        for (const QJsonValue &e : v.toArray()) collectTexts(e, out);
    } else if (v.isObject()) {
        const QJsonObject o = v.toObject();
        for (auto it = o.begin(); it != o.end(); ++it) {
            const QString key = it.key();
            if ((key == QLatin1String("name") || key == QLatin1String("text") || key == QLatin1String("section")) && it.value().isString()) *out << it.value().toString();
            else collectTexts(it.value(), out);
        }
    }
}

} // namespace

QStringList SheetVisitRibbon::translatedTexts()
{
    QStringList texts;
    collectTexts(QJsonDocument::fromJson(QByteArray(kTabs)).object().value(QLatin1String("tabs")), &texts);
    texts.removeDuplicates();
    return texts;
}

QStringList SheetVisitRibbon::placedIds()
{
    QStringList ids;
    collectIds(QJsonDocument::fromJson(QByteArray(kTabs)).object().value(QLatin1String("tabs")), &ids);
    ids.removeDuplicates();
    return ids;
}

SheetVisitRibbon::SheetVisitRibbon(Ribbon *ribbon, PageSheetEdit *edit)
    : QObject(edit)
    , m_ribbon(ribbon)
    , m_edit(edit)
{
}

SheetVisitRibbon::~SheetVisitRibbon()
{
    if (m_active) end();
}

bool SheetVisitRibbon::owns(const QWidget *w) const
{
    if (!m_active || !m_ribbon) return false;
    for (const QString &name : m_names) {
        RibbonTab *page = m_ribbon->tab(name);
        if (!page) continue;
        for (const QWidget *p = w; p; p = p->parentWidget()) {
            if (p == page) return true;
            if (page->parentWidget() && page->parentWidget()->parentWidget() == p) return true;   // (the scroll area that holds the page)
        }
    }
    for (int i = 0; i < m_ribbon->tabCount(); ++i)
        if (m_names.contains(m_ribbon->tabName(i)) && m_ribbon->tabButton(i) == w) return true;
    return false;
}

bool SheetVisitRibbon::guards(const QWidget *w) const
{
    for (const QWidget *p = w; p; p = p->parentWidget())
        if (const auto *b = qobject_cast<const QToolButton *>(p); b && b->defaultAction())
            for (const Guarded &g : m_guarded)
                if (g.action == b->defaultAction()) return true;
    return false;
}

// Cut, Copy, and Paste of the window act on the page (its object, its text), and a worksheet in a visit has none of its own: the buttons are off, with the reason in their tip, until the visit ends. What the
// program asks of them meanwhile is kept and given back.
void SheetVisitRibbon::guardClipboard()
{
    QWidget *window = m_ribbon->window();
    const QString reason = QCoreApplication::translate("jp::SheetVisitRibbon", "Not available while the worksheet is open. Press Esc to go back to the page.");
    for (const char *id : {"edit.cut", "edit.copy", "edit.paste"})
        for (QAction *a : window->findChildren<QAction *>(QString::fromLatin1(id))) {
            Guarded g;
            g.action = a;
            g.wanted = a->isEnabled();
            g.tip = a->toolTip();
            m_guarded << g;
            a->setToolTip(reason);   // plain: reviewed: this file's own sentence
            a->setEnabled(false);
            connect(a, &QAction::changed, this, [this, a] {
                if (m_forcing) return;
                for (Guarded &g : m_guarded)
                    if (g.action == a) {
                        g.wanted = a->isEnabled();
                        if (g.wanted) {
                            m_forcing = true;
                            a->setEnabled(false);
                            m_forcing = false;
                        }
                    }
            });
        }
}

void SheetVisitRibbon::unguardClipboard()
{
    const QList<Guarded> guarded = std::exchange(m_guarded, {});
    m_forcing = true;
    for (const Guarded &g : guarded) {
        if (!g.action) continue;
        disconnect(g.action, &QAction::changed, this, nullptr);
        g.action->setToolTip(g.tip);   // plain: reviewed: what the program had put there
        g.action->setEnabled(g.wanted);
    }
    m_forcing = false;
}

void SheetVisitRibbon::begin()
{
    if (m_active || !m_ribbon || !m_edit || !m_edit->pane() || !m_edit->pane()->controller()) return;
    crunch::SheetCommands *commands = m_edit->pane()->controller()->commands();
    // (what holds the commands made only for the ribbon, and the menus: all go when the visit does)
    m_holder = new QWidget(m_ribbon);
    m_holder->hide();
    QSet<QString> prepared;
    RibbonParts parts;
    parts.action = [this, commands, prepared](const QString &id) mutable -> QAction * {
        QAction *a = commands->action(id);
        if (!a || prepared.contains(id)) return a;
        prepared.insert(id);
        // (the keys are the grid's own while the keyboard is in it; the window's shortcuts must never meet these)
        a->setShortcutContext(Qt::WidgetShortcut);
        if (id == QLatin1String("fmt.borders") && a->icon().isNull()) a->setIcon(icon(QStringLiteral("grid-2x2")));
        // (the keyboard goes back to the cells after a command, as it was before the button was used)
        connect(a, &QAction::triggered, this, [this] {
            QTimer::singleShot(0, this, [this] {
                if (m_active && m_edit && m_edit->pane()) m_edit->pane()->view()->setFocus(Qt::OtherFocusReason);
            });
        });
        return a;
    };
    QString error;
    const bool ok = addRibbonTabs(m_ribbon, QByteArray(kTabs), parts, m_holder, kPrefix, &error);
    if (!ok) qWarning("worksheet tabs: %s", qPrintable(error));
    m_names.clear();
    const QJsonArray tabs = QJsonDocument::fromJson(QByteArray(kTabs)).object().value(QLatin1String("tabs")).toArray();
    for (const QJsonValue &t : tabs) m_names << kPrefix + t.toObject().value(QLatin1String("name")).toString();
    m_active = true;
    for (const QString &name : std::as_const(m_names))
        if (RibbonTab *page = m_ribbon->tab(name)) page->setFoldedMinimum(true);
    m_ribbon->holdTabsExcept(m_names);
    guardClipboard();
}

void SheetVisitRibbon::end()
{
    if (!m_active) return;
    m_active = false;
    unguardClipboard();
    if (m_ribbon) {
        m_ribbon->releaseHeldTabs();
        for (const QString &name : std::as_const(m_names)) m_ribbon->removeTab(name);
    }
    m_names.clear();
    delete m_holder.data();
}

} // namespace jp
