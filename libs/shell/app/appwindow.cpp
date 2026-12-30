#include "app/appwindow.h"
#include <QPushButton>
#include <QLabel>
#include <QPainter>
#include <QHBoxLayout>
#include "app/filetasks.h"
#include "app/plaintext.h"
#include "app/trust.h"
#include "app/icons.h"
#include "app/theme.h"

#include "app/ribbon.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QKeyEvent>
#include <QWindowStateChangeEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QGuiApplication>
#include <QScreen>
#include <algorithm>
#include <QSet>
#include <QTimer>
#include <QMenu>
#include <QToolButton>
#include <QStatusBar>
#include <QDockWidget>
#include <QAccessible>

namespace jp {

QList<AppWindow *> AppWindow::windows()
{
    QList<AppWindow *> out;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (auto *a = qobject_cast<AppWindow *>(w)) out << a;
    return out;
}

bool AppWindow::hiddenWindowsReadyToQuit()
{
    for (AppWindow *w : windows())
        if (!w->isVisible() && !w->readyToQuit()) return false;
    return true;
}

namespace {
// The event that asks the program to quit: a window out of view is asked first, and the quit is given up when one of them says to stay.
class QuitGuard : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o != qApp || e->type() != QEvent::Quit || AppWindow::hiddenWindowsReadyToQuit()) return false;
        e->ignore();
        return true;
    }
};
}

void AppWindow::guardQuit()
{
    static QuitGuard *guard = nullptr;
    if (guard || !qApp) return;
    guard = new QuitGuard(qApp);
    qApp->installEventFilter(guard);
}

void AppWindow::openOptions(OptionsStart start)
{
    QAction *options = act(QStringLiteral("file.options"));
    if (!options || !options->isEnabled()) return;
    m_optionsStart = start;
    options->trigger();
    m_optionsStart = OptionsStart::Default;
}

AppWindow::OptionsStart AppWindow::takeOptionsStart()
{
    const OptionsStart start = m_optionsStart;
    m_optionsStart = OptionsStart::Default;
    return start;
}

void AppWindow::openOptionsPage(const QString &page)
{
    QAction *options = act(QStringLiteral("file.options"));
    if (!options || !options->isEnabled()) return;
    m_optionsPage = page;
    options->trigger();
    m_optionsPage.clear();
}

QString AppWindow::takeOptionsPage() { return std::exchange(m_optionsPage, QString()); }

void AppWindow::toggleFullScreen()
{
    m_fullScreenWanted = !m_fullScreenWanted;
    if (m_fullScreenWanted) {
        if (!isFullScreen()) m_wasMaximized = isMaximized();   // (kept to put it back as it was)
        showFullScreen();
    } else if (m_wasMaximized) {
        showMaximized();
    } else {
        showNormal();
    }
    if (QAction *a = act(QStringLiteral("view.fullScreen"))) a->setChecked(m_fullScreenWanted);
}

void AppWindow::changeEvent(QEvent *e)
{
    QMainWindow::changeEvent(e);
    if (e->type() != QEvent::WindowStateChange) return;
    // (The window system's own button or key can change it too.)
    if (isFullScreen() != m_fullScreenWanted) {
        if (isFullScreen()) m_wasMaximized = static_cast<QWindowStateChangeEvent *>(e)->oldState().testFlag(Qt::WindowMaximized);
        m_fullScreenWanted = isFullScreen();
    }
    if (QAction *a = act(QStringLiteral("view.fullScreen"))) a->setChecked(m_fullScreenWanted);
}

namespace {
// Sees the window's layout request before the layout does (a layout works out its sizes before the window's own event function runs), so the window never takes the size of panes stacked.
class PaneGatherer : public QObject {
public:
    explicit PaneGatherer(AppWindow *w) : m_window(w) {}
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_window && e->type() == QEvent::LayoutRequest) m_window->gatherSidePanes();
        return false;
    }

private:
    AppWindow *m_window;
};
}

bool AppWindow::event(QEvent *e)
{
    if (!m_paneGatherer) {
        m_paneGatherer = new PaneGatherer(this);   // (set before it becomes a child, which is itself an event for the window)
        m_paneGatherer->setParent(this);
        installEventFilter(m_paneGatherer);
    }
    return QMainWindow::event(e);
}

void AppWindow::gatherSidePanes()
{
    if (m_gatheringPanes) return;
    m_gatheringPanes = true;
    // Panes already there when the window first shows (a layout kept from an earlier run, or one a person stacked) are left as they are; only a pane opened after that joins a column.
    bool tabbed = false;
    const bool settling = !m_panesSettled;
    if (isVisible()) m_panesSettled = true;
    for (const Qt::DockWidgetArea area : {Qt::RightDockWidgetArea, Qt::LeftDockWidgetArea}) {
        QList<QDockWidget *> shown, fresh;
        const auto docks = findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly);
        for (QDockWidget *d : docks) {
            if (dockWidgetArea(d) != area || d->isFloating() || d->property("jpOwnColumn").toBool()) continue;
            if (!d->isVisibleTo(this)) {
                m_panesSeen->remove(d);
                continue;
            }
            (m_panesSeen->contains(d) ? shown : fresh) << d;
        }
        for (QDockWidget *d : fresh) {
            m_panesSeen->insert(d);
            if (!d->property("jpPaneWatched").toBool()) {
                d->setProperty("jpPaneWatched", true);
                connect(d, &QObject::destroyed, this, [seen = m_panesSeen, d] { seen->remove(d); });
            }
            if (settling || !tabifiedDockWidgets(d).isEmpty()) {
                shown << d;
                continue;
            }
            if (shown.isEmpty()) {
                shown << d;
                continue;
            }
            tabifyDockWidget(shown.first(), d);
            d->raise();
            tabbed = true;
        }
    }
    m_gatheringPanes = false;
    // (Stacked for a moment before this ran, a window can have been made taller than the screen, and a window system does not take that back by itself.)
    if (tabbed && isVisible()) QTimer::singleShot(0, this, &AppWindow::keepOnScreen);
}

void AppWindow::keepOnScreen()
{
    if (!isVisible() || isFullScreen() || !screen()) return;
    const QRect avail = screen()->availableGeometry();
    if (frameGeometry().height() <= avail.height()) return;
    if (isMaximized()) {
        setWindowState(windowState() & ~Qt::WindowMaximized);
        setWindowState(windowState() | Qt::WindowMaximized);
    } else {
        resize(width(), qMax(minimumSizeHint().height(), height() - (frameGeometry().height() - avail.height())));
    }
}

bool AppWindow::escapeLeavesFullScreen(QObject *target, QEvent *event, bool otherWantsIt)
{
    if (event->type() != QEvent::KeyPress || static_cast<QKeyEvent *>(event)->key() != Qt::Key_Escape || !isFullScreen() || otherWantsIt) return false;
    if (QApplication::activePopupWidget() || QApplication::activeModalWidget()) return false;
    auto *w = qobject_cast<QWidget *>(target);
    if (!w || w->window() != this) return false;
    // (Esc in a box that is being typed in, or a list that is open, is that box's.)
    for (const QWidget *p = w; p && p != this; p = p->parentWidget())
        if (qobject_cast<const Ribbon *>(p) || qobject_cast<const QLineEdit *>(p) || qobject_cast<const QTextEdit *>(p) || qobject_cast<const QPlainTextEdit *>(p) || qobject_cast<const QAbstractSpinBox *>(p)
            || qobject_cast<const QComboBox *>(p))
            return false;
    toggleFullScreen();
    return true;
}

QString AppWindow::shownTitle() const
{
    QString title = windowTitle();
#ifdef Q_OS_MACOS
    const QString mark;   // (the title bar there shows a dot in the close button, and no star)
#else
    const QString mark = isWindowModified() ? QStringLiteral("*") : QString();
#endif
    title.replace(QStringLiteral("[*]"), mark);
    return title;
}

QMenu *AppWindow::switchWindowsMenu(QWidget *owner, const QMetaObject &kind)
{
    auto *switchMenu = new QMenu(owner);
    QObject::connect(switchMenu, &QMenu::aboutToShow, switchMenu, [switchMenu, &kind] {
        switchMenu->clear();
        for (AppWindow *w : AppWindow::windows()) {
            if (!w->isVisible() || !kind.cast(w)) continue;
            QAction *a = switchMenu->addAction(w->shownTitle());
            QObject::connect(a, &QAction::triggered, w, [w] {
                w->raise();
                w->activateWindow();
            });
        }
    });
    return switchMenu;
}

namespace {
int g_placementForced = -1;   // (set only by tests: 0 the window system refuses a program's placing, 1 it allows it)

// The windows that can be placed, in groups by the screen each is on: a minimized window stays minimized and a full screen one is left as it is.
QList<QPair<QScreen *, QList<AppWindow *>>> placeable(const QList<AppWindow *> &wins)
{
    QList<QPair<QScreen *, QList<AppWindow *>>> out;
    for (AppWindow *w : wins) {
        if (w->isMinimized() || w->isFullScreen() || !w->screen()) continue;
        bool placed = false;
        for (auto &g : out)
            if (g.first == w->screen()) {
                g.second << w;
                placed = true;
            }
        if (!placed) out.append({w->screen(), {w}});
    }
    return out;
}
}

bool AppWindow::windowPlacementAllowed()
{
    if (g_placementForced >= 0) return g_placementForced == 1;
    // (A Wayland compositor puts the windows itself: a program's move and resize are ignored.)
    return !QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
}

void AppWindow::forceWindowPlacementForTest(int allowed) { g_placementForced = allowed; }

QString AppWindow::windowPlacementNote()
{
    return windowPlacementAllowed() ? QString() : QCoreApplication::translate("AppWindow", "This window system places the windows itself, so a program can't arrange them.");
}

void AppWindow::arrangeInColumns(const QList<AppWindow *> &wins)
{
    if (!windowPlacementAllowed()) return;
    // Each window goes on the screen it is on, in a column of that screen's free area (the taskbar and the menu bar left out).
    for (const auto &group : placeable(wins)) {
        const QRect area = group.first->availableGeometry();
        const int count = int(group.second.size()), each = area.width() / count;
        for (int i = 0; i < count; ++i) {
            group.second[i]->showNormal();
            group.second[i]->setGeometry(area.left() + i * each, area.top(), each, area.height());
        }
    }
}

void AppWindow::cascade(const QList<AppWindow *> &wins)
{
    if (!windowPlacementAllowed()) return;
    constexpr int kStep = 30, kInset = 40;
    for (const auto &group : placeable(wins)) {
        const QRect area = group.first->availableGeometry();
        int k = 0;
        for (AppWindow *w : group.second) {
            w->showNormal();
            const QSize size = w->frameGeometry().size();
            auto at = [&](int step) { return QPoint(area.left() + kInset + step * kStep, area.top() + kInset + step * kStep); };
            // A window that would run off the area starts the stack again from the corner; one bigger than the area is as far in as it fits.
            if (k > 0 && (at(k).x() + size.width() > area.right() + 1 || at(k).y() + size.height() > area.bottom() + 1)) k = 0;
            QPoint where = at(k);
            where.setX(std::max(area.left(), std::min(where.x(), area.right() + 1 - size.width())));
            where.setY(std::max(area.top(), std::min(where.y(), area.bottom() + 1 - size.height())));
            w->move(where);
            w->raise();
            ++k;
        }
    }
}

void AppWindow::placeSideBySide(AppWindow *left, AppWindow *right)
{
    const QRect area = left->screen()->availableGeometry();
    left->showNormal();
    right->showNormal();
    left->setGeometry(area.left(), area.top(), area.width() / 2, area.height());
    right->setGeometry(area.left() + area.width() / 2, area.top(), area.width() / 2, area.height());
}

bool AppWindow::commandAllowedReadOnly(const QString &id)
{
    // The commands that only look, find, copy, open, save elsewhere, or leave: each named, so a command that is added later is refused until it is put here. (Save and Save As are here
    // because each of them handles a document open for reading only itself: a new name, never the file's own.) The commands a person can reach in a read-only document and that
    // change it are not here: Replace, the slide show's set-up, its timings, its custom shows. (Crunch's Column Width, Row Height, and Fit, and freezing panes only change this window's own view of a read-only workbook.) (Pub's Info command only opens the Info page, which shows a read-only file's facts.)
    static const QSet<QString> allowed = [] {
        QSet<QString> ids;
        for (const char *id : {
                 "file.blank", "file.close", "file.exportHtml", "file.exportImages", "file.exportPdf", "file.exportPicture", "file.new", "file.open", "file.open.jpub", "file.open.pub",
                 "file.openDialog", "file.openText", "file.options", "file.properties", "file.print", "file.printNow", "file.save", "file.save.jpub", "file.save.pub", "file.saveAs", "file.saveAsPub",
                 "file.saveCopy", "file.saveTemplate",
                 "find.find", "find.goto", "find.gotoSpecial", "find.next",
                 "format.columnWidth", "format.rowHeight", "format.fitColumn", "format.fitRow", "view.freeze", "view.freezeRow", "view.freezeCol", "view.unfreeze",
                 "help.feedback", "help.shortcuts", "help.show", "help.whatsNew", "view.pageMovement.sideToSide", "view.pageMovement.vertical", "view.readMode", "view.draft", "view.webLayout", "view.split",
                 "show.fromCurrent", "show.fromStart", "show.presenterView",
                 "view.baselines", "view.boundaries", "view.collapseRibbon", "view.fullScreen", "view.fields", "view.fit", "view.formulaBar", "view.formulas", "view.graphics", "view.gridlines", "view.guides",
                 "view.headings", "view.marks", "view.master", "view.measurement", "view.normal", "view.notes", "view.outline", "view.pageBreakView", "view.pageBreaks", "view.pageLayout",
                 "view.navigationPane", "view.focus", "view.pageNav", "view.printLayout", "view.ruler", "view.rulers", "view.scratch", "view.single", "view.slideShow", "view.sorter", "view.spread",
                 "win.arrange", "win.cascade", "win.moveSplit", "win.hide", "win.new", "win.unhide",
                 "zoom.10", "zoom.100", "zoom.150", "zoom.200", "zoom.25", "zoom.300", "zoom.33", "zoom.400", "zoom.50", "zoom.66", "zoom.75", "zoom.dialog", "zoom.in", "zoom.multiplePages",
                 "zoom.onePage", "zoom.out", "zoom.page", "zoom.pageWidth", "zoom.selection", "zoom.width",
                 "comment.next", "comment.prev", "comment.show", "sheet.moveCopy",
                 "edit.copy", "edit.selectAll", "edit.selectSimilar", "edit.find", "edit.clearHighlighting", "edit.goTo", "edit.selectObjects",
                 "review.nextChange", "review.previousChange", "review.nextComment", "review.previousComment", "review.reviewingPane", "review.wordCount", "review.accessibility", "review.translate", "review.compare", "review.readAloud", "rev.readAloud"})
            ids.insert(QLatin1String(id));
        return ids;
    }();
    return allowed.contains(id);
}

namespace {

// Whether every command in a menu (and its submenus) may be used in a read-only document. A command made in code with no id is not known to be safe.
bool menuAllowedReadOnly(const QMenu *menu)
{
    if (menu->actions().isEmpty()) return false;   // (a menu that is filled when it opens is not known to be safe)
    for (const QAction *a : menu->actions()) {
        if (a->isSeparator()) continue;
        if (const QMenu *sub = a->menu()) {
            if (!menuAllowedReadOnly(sub)) return false;
        } else if (!AppWindow::commandAllowedReadOnly(a->objectName())) {
            return false;
        }
    }
    return true;
}

// Turns the controls of a tab that are not safe in a read-only document off (or back on).
void applyReadOnlyToTab(RibbonTab *tab, bool on)
{
    for (RibbonGroup *g : tab->groups())
        for (QWidget *c : g->controls()) {
            auto *button = qobject_cast<QToolButton *>(c);
            bool safe = true;
            if (button && button->menu()) safe = menuAllowedReadOnly(button->menu());
            else if (button && button->defaultAction()) safe = true;   // (a button for a command: the command is refused, or off, by its id)
            else safe = AppWindow::ribbonControlAllowedReadOnly(c->property("ribbonWidget").toString());
            if (safe) continue;
            if (on) {
                if (c->isEnabled()) {
                    c->setProperty("readOnlyOff", true);
                    c->setEnabled(false);
                }
            } else if (c->property("readOnlyOff").toBool()) {
                c->setProperty("readOnlyOff", false);
                c->setEnabled(true);
            }
        }
}

} // namespace

bool AppWindow::ribbonControlAllowedReadOnly(const QString &name)
{
    // The controls of the ribbon that are not commands and only change how the document is shown.
    static const QSet<QString> allowed = {QStringLiteral("zoomBox"), QStringLiteral("gridlinesCheck"), QStringLiteral("guidesCheck"), QStringLiteral("rulerCheck")};
    return allowed.contains(name);
}

void AppWindow::setReadOnly(bool on)
{
    m_readOnly = on;
    updateReadOnlyBar();
    // The ribbon's controls that are not commands (the font box, the size box, color buttons, galleries, number boxes) and its menus of commands made in code are turned off in a
    // document open for reading only, and on again after; what a command's own button does is decided by the command's id.
    Ribbon *r = ribbon();
    if (!r) return;
    for (int i = 0; i < r->tabCount(); ++i) {
        RibbonTab *tab = r->tabAt(i);
        if (tab && tab->isBuilt()) applyReadOnlyToTab(tab, on);   // (a tab made later is turned off when it is made, if the document is still read-only then)
    }
}

void AppWindow::keepRibbonReadOnly()
{
    Ribbon *r = ribbon();
    if (!m_readOnly || !r) return;
    for (int i = 0; i < r->tabCount(); ++i)
        if (RibbonTab *tab = r->tabAt(i); tab && tab->isBuilt()) applyReadOnlyToTab(tab, true);
}

void AppWindow::ribbonTabMade(RibbonTab *tab)
{
    if (m_readOnly && tab) applyReadOnlyToTab(tab, true);
}

void AppWindow::showHeldBack(const QString &path)
{
    m_heldPath = path;
    setReadOnlyWhy(ReadOnlyWhy::Outside);
}

QString AppWindow::readOnlyLeadText()
{
    return QCoreApplication::translate("AppWindow", "Read-Only");
}

QString AppWindow::readOnlyWhyText(ReadOnlyWhy why)
{
    // (each sentence says what happened, then what to do; the commands it names are the ones each app really has)
    switch (why) {
    case ReadOnlyWhy::Chosen: return QCoreApplication::translate("AppWindow", "You opened this file with Open Read-Only. To make changes, use Save a Copy.");
    case ReadOnlyWhy::Outside: return QCoreApplication::translate("AppWindow", "This file came from the internet or another computer. If you trust it, choose Enable Editing.");
    case ReadOnlyWhy::Final: return QCoreApplication::translate("AppWindow", "The author marked this file as final. To make changes, go to File, Info, and choose Marked as Final.");
    case ReadOnlyWhy::ByChoice: return QCoreApplication::translate("AppWindow", "This file is set to always open read-only. To make changes, go to File, Info, and choose Always Opens Read-Only.");
    case ReadOnlyWhy::Protected: return QCoreApplication::translate("AppWindow", "This file is protected against changes. To make changes, go to Review, Restrict Editing, and choose Stop Protection.");
    case ReadOnlyWhy::SecondView: return QCoreApplication::translate("AppWindow", "This file is already open in another window. Make your changes there.");
    case ReadOnlyWhy::Unknown: break;
    }
    return QCoreApplication::translate("AppWindow", "This file can't be changed here. To make changes, use Save a Copy.");
}

void AppWindow::runSaveCopy()
{
    if (QAction *a = act(QStringLiteral("file.saveCopy")); a && a->isEnabled()) a->trigger();
}

void AppWindow::setReadOnlyWhy(ReadOnlyWhy why)
{
    m_readOnlyWhy = why;
    if (m_readOnly) updateReadOnlyBar();
}

namespace {
// The bar's sentence: all of it when the window is wide enough, and cut with an ellipsis (the whole sentence is its tooltip) when it is not, so a long sentence never sets the window's narrowest
// width. text() is always the whole sentence.
class BarSentence : public QLabel {
public:
    using QLabel::QLabel;
    QSize minimumSizeHint() const override { return {120, QLabel::minimumSizeHint().height()}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setPen(palette().color(QPalette::WindowText));
        p.setFont(font());
        p.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(text(), Qt::ElideRight, width()));
    }
};
} // namespace

// The look of the bar: a wash of the notice color, a thin line of it above and below, the text in the program's text color, and the Information sign drawn for the theme there is now.
// (Made again whenever the theme changes, as the sign is a picture.)
static void styleReadOnlyBar(QWidget *bar)
{
    bar->setAttribute(Qt::WA_StyledBackground, true);
    const QString edge = (uiHighContrast() ? uiText() : uiNotice()).name();
    bar->setStyleSheet(QStringLiteral("QWidget#readOnlyBar, QWidget#heldBackBar { background: %1; border-top: 1px solid %2; border-bottom: 1px solid %2; } QLabel { color: %3; }")
                           .arg(uiNoticeTint().name(), edge, uiText().name()));
    if (auto *icon = bar->findChild<QLabel *>(QStringLiteral("readOnlyIcon"))) icon->setPixmap(jp::icon(QStringLiteral("info")).pixmap(16, 16));
    if (auto *text = bar->findChild<QLabel *>(QStringLiteral("readOnlyText"))) {   // (drawn by the label itself, from its palette)
        QPalette pal = text->palette();
        pal.setColor(QPalette::WindowText, uiText());
        text->setPalette(pal);
    }
}

// The bar across the top of the document (below the ribbon, above the formula bar or ruler): what the document is held for, in a sentence, and Save a Copy. It is a dock with no title, as the
// missing fonts bar is, so it sits in the same place in every app. It takes no focus, and a screen reader is told when it comes or its sentence changes.
void AppWindow::updateReadOnlyBar()
{
    QDockWidget *dock = findChild<QDockWidget *>(QStringLiteral("readOnlyDock"), Qt::FindDirectChildrenOnly);
    if (!m_readOnly || !readOnlyBarWanted()) {
        if (dock) {
            dock->setObjectName(QStringLiteral("readOnlyDockGone"));   // (this may run from the bar's own button: it goes when that returns)
            if (QWidget *bar = dock->widget()) bar->setObjectName(QStringLiteral("readOnlyBarGone"));
            dock->hide();
            dock->deleteLater();
        }
        return;
    }
    const bool outside = m_readOnlyWhy == ReadOnlyWhy::Outside;
    const QString sentence = readOnlyWhyText(m_readOnlyWhy);
    if (!dock) {
        dock = new QDockWidget(this);
        dock->setObjectName(QStringLiteral("readOnlyDock"));
        dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
        dock->setTitleBarWidget(new QWidget(dock));
        auto *bar = new QWidget(dock);
        auto *row = new QHBoxLayout(bar);
        row->setContentsMargins(8, 2, 8, 2);
        auto *icon = new QLabel(bar);
        icon->setObjectName(QStringLiteral("readOnlyIcon"));
        row->addWidget(icon);
        auto *lead = new QLabel(readOnlyLeadText(), bar);
        lead->setObjectName(QStringLiteral("readOnlyLead"));
        lead->setTextFormat(Qt::PlainText);
        QFont bold = lead->font();
        bold.setBold(true);
        lead->setFont(bold);
        row->addWidget(lead);
        auto *text = new BarSentence(bar);
        text->setObjectName(QStringLiteral("readOnlyText"));
        text->setTextFormat(Qt::PlainText);
        row->addWidget(text, 1);
        auto *enable = new QPushButton(QCoreApplication::translate("AppWindow", "Enable Editing"), bar);
        enable->setObjectName(QStringLiteral("enableEditing"));
        enable->setFocusPolicy(Qt::NoFocus);
        row->addWidget(enable);
        QObject::connect(enable, &QPushButton::clicked, this, [this] {
            trust::allowEditing(m_heldPath);
            m_enabledPath = m_heldPath;
            setReadOnly(false);   // (the bar goes with the read-only state)
        });
        auto *copy = new QPushButton(QCoreApplication::translate("AppWindow", "Save a Copy"), bar);
        copy->setObjectName(QStringLiteral("readOnlySaveCopy"));
        copy->setFocusPolicy(Qt::NoFocus);
        row->addWidget(copy);
        QObject::connect(copy, &QPushButton::clicked, this, [this] {
            if (m_saveCopyHook) m_saveCopyHook();
            else runSaveCopy();
        });
        dock->setWidget(bar);
        addDockWidget(Qt::TopDockWidgetArea, dock);
        bar->setObjectName(QStringLiteral("readOnlyBar"));
        styleReadOnlyBar(bar);
        QObject::connect(UiTheme::instance(), &UiTheme::changed, bar, [bar] { styleReadOnlyBar(bar); });
    }
    QWidget *bar = dock->widget();
    auto *text = bar->findChild<QLabel *>(QStringLiteral("readOnlyText"));
    const bool changed = text->text() != sentence;
    text->setText(sentence);
    text->setToolTip(jp::plainToolTip(sentence));
    bar->setObjectName(outside ? QStringLiteral("heldBackBar") : QStringLiteral("readOnlyBar"));
    bar->findChild<QPushButton *>(QStringLiteral("enableEditing"))->setVisible(outside);
    dock->show();
    if (changed) {
        bar->setAccessibleName(readOnlyLeadText() + QStringLiteral(". ") + sentence);
        QAccessibleEvent alert(bar, QAccessible::Alert);
        QAccessible::updateAccessibility(&alert);
    }
}

void AppWindow::noteSaved(const QString &path)
{
    if (m_enabledPath.isEmpty() || !sameFile(path, m_enabledPath)) return;
    trust::clearOutsideMark(path);
    m_enabledPath.clear();
}

void AppWindow::refuseReadOnlyChange()
{
    statusBar()->showMessage(QCoreApplication::translate("AppWindow", "This file is open for reading only. Use Save a Copy, or Save As, to make a copy you can change."), 6000);
}

void AppWindow::refuseSearchBlockedChange()
{
    statusBar()->showMessage(QCoreApplication::translate("AppWindow", "A search is under way, so nothing can be changed yet. Wait for it to end, or cancel it."), 6000);
}

} // namespace jp
