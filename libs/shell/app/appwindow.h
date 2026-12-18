#pragma once
// What every JeffOffice app's main window offers the shared parts (Help,
// the updater): its commands by id, its ribbon, and the list of open windows.

#include "core/export.h"
#include <QMainWindow>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <functional>
#include <memory>

class QAction;
class QDockWidget;
class QMenu;

namespace jp {

class FileScreen;
class Ribbon;
class RibbonTab;

// A way the Keyboard page can list another command: a button that asks the person for one (a style, a symbol) and returns its id, empty when none was chosen.
struct KeyExtra {
    QString label;
    std::function<QString(QWidget *parent)> pick;
};

class JO_COMMON_EXPORT AppWindow : public QMainWindow {
    Q_OBJECT
public:
    using QMainWindow::QMainWindow;
    virtual QAction *act(const QString &id) const = 0;
    virtual QStringList actionIds() const = 0;   // sorted
    virtual Ribbon *ribbon() const = 0;
    // The commands an app makes only for a key, which the Keyboard page offers to add (none by default), and the making of one by its id (null for an id that is not one of them).
    virtual QList<KeyExtra> keyExtras() { return {}; }
    virtual QAction *makeKeyCommand(const QString &) { return nullptr; }
    // The title as the title bar shows it: Qt's placeholder for the modified mark ("[*]") is a star when the window has unsaved work and nothing when it has not.
    QString shownTitle() const;
    // Every app window that is open, in the order the system lists them.
    static QList<AppWindow *> windows();
    // Before the program quits (the quit command of the system, or the updater): each window that is not in view is asked whether the program may end (readyToQuit); false from any of them
    // cancels the quit. Windows in view are closed (and ask about their work) by the program's own closing of windows, or by the caller, as always.
    static bool hiddenWindowsReadyToQuit();
    // Makes the system's quit command (the event that asks the program to quit) go through hiddenWindowsReadyToQuit first. Once is enough; more calls do nothing.
    static void guardQuit();
    // A window that is out of view on purpose and has work that is not saved shows itself and asks about it here; false when the person said to stay. The rest say yes.
    virtual bool readyToQuit() { return true; }
    // The View > Window group's placing, for the windows an app lists (its own kind): side by side in columns across the screen, stacked with each a little down and right from the one
    // before, and two windows each filling half of the screen. Each window is placed on the screen it is on, in that screen's free area; one that is placed is shown normal (not maximized),
    // a minimized window stays minimized, and a full screen one is left alone. The windows keep their sizes; the stack wraps to the corner of the area when the next window would run off it.
    // Nothing is done where the window system places the windows itself: the commands are off there, with windowPlacementNote() as their tooltip.
    static void arrangeInColumns(const QList<AppWindow *> &wins);
    static void cascade(const QList<AppWindow *> &wins);
    static bool windowPlacementAllowed();
    static QString windowPlacementNote();   // empty when windows can be placed
    static void forceWindowPlacementForTest(int allowed);   // 1 allowed, 0 refused, -1 the system's own answer
    static void placeSideBySide(AppWindow *left, AppWindow *right);
    // The View > Window group's Switch Windows menu: a command for each open window of `kind` (an app's own window class, as T::staticMetaObject), named by its title, that brings the window forward.
    // The list is made each time the menu is shown.
    static QMenu *switchWindowsMenu(QWidget *owner, const QMetaObject &kind);

    // Opens Options (the command "file.options") at a page of Customize; the Options dialog asks for it with takeOptionsStart(). Nothing is done when the window has no such command.
    enum class OptionsStart { Default, Ribbon, QuickToolbar };
    void openOptions(OptionsStart start);
    OptionsStart takeOptionsStart();
    OptionsStart optionsStart() const { return m_optionsStart; }

    // Opens Options at a page: "Save", or "Customize/Keyboard" for a page inside another (the page's name as the source writes it); the Options dialog asks for it with takeOptionsPage(). Nothing is done when
    // the window has no "file.options" command.
    void openOptionsPage(const QString &page);
    QString takeOptionsPage();

    // The File screen the window has (null when it has none) and the showing of it at one of its pages, for the command search; an app with a File screen overrides both.
    // The names of the pages of Options that are the app's own (as shown, translated), for the command search.
    virtual QStringList optionsPageTitles() const { return {}; }
    virtual FileScreen *fileScreen() const { return nullptr; }
    virtual void showFileScreenPage(const QString &) {}

    // A file opened read-only: nothing in it can be changed here, and Save asks for a new name (which makes the window an ordinary one). The app's window overrides
    // setReadOnly to show it (the title, what it will not let be typed or dragged), and calls the base.
    bool isReadOnly() const { return m_readOnly; }
    virtual void setReadOnly(bool on);
    // Why a document is open for reading only, in the words of the bar across the top of the document (one sentence for each). An app says why just before it calls setReadOnly(true); the bar
    // is made, changed, or taken away by setReadOnly itself, so every app shows it the same way.
    enum class ReadOnlyWhy { Unknown, Chosen, Outside, Final, ByChoice, Protected, SecondView };
    void setReadOnlyWhy(ReadOnlyWhy why);
    ReadOnlyWhy readOnlyWhy() const { return m_readOnlyWhy; }
    static QString readOnlyWhyText(ReadOnlyWhy why);
    // The bold word before the sentence, and what a screen reader hears when the bar comes: this word, then the sentence.
    static QString readOnlyLeadText();
    // What the bar's Save a Copy button runs: the app's own Save a Copy command (an app whose command is not the action "file.saveCopy" overrides it). A test stands in for it.
    virtual void runSaveCopy();
    void setSaveCopyHookForTest(std::function<void()> hook) { m_saveCopyHook = std::move(hook); }
    // Whether a command (by its id) still works in a read-only document: the ones that only look, find, copy, or leave. Every other is refused.
    static bool commandAllowedReadOnly(const QString &id);
    // Whether a control of the ribbon that is not a command (named as the ribbon file names its widgets) may be used in a read-only document.
    static bool ribbonControlAllowedReadOnly(const QString &name);
    // A file held back for reading because it came from the internet or another computer (Options > Security): the bar across the top says so, with Enable Editing for this file only (until
    // the program closes). Enabling makes the window an ordinary one, and a save in place of that file takes the download mark off it (noteSaved, which each app's save calls).
    void showHeldBack(const QString &path);
    void noteSaved(const QString &path);
    // Says, in the status bar, why a change was refused.
    void refuseReadOnlyChange();
    // A counted block on every change while a search that reads a copy of the document is under way (its places are those of the text it was given). It is not the read-only state, which it never
    // touches: the window can be opened for reading, or put in Read Mode, or opened onto another document, and the block ends with the search.
    void beginSearchBlock() { ++m_searchBlocks; }
    void endSearchBlock() { if (m_searchBlocks > 0) --m_searchBlocks; }
    bool searchBlocked() const { return m_searchBlocks > 0; }
    // Says, in the status bar, why a change was refused while a search is under way.
    void refuseSearchBlockedChange();
    // True, after saying why, when a change is asked for in a read-only document or while a search is under way: for a control that changes the document without being a command (a box, a gallery,
    // a menu made in code).
    bool refuseIfReadOnly()
    {
        if (!m_readOnly && m_searchBlocks == 0) return false;
        if (m_readOnly) refuseReadOnlyChange();
        else refuseSearchBlockedChange();
        return true;
    }

    // Full Screen (View > Full Screen, the command "view.fullScreen"): the window fills the screen, and the same command puts it back. The command's check follows the window, which the
    // window system's own button or key can also change.
    void toggleFullScreen();
    // Whether the window is, or has been asked to be, full screen (a window system that is slow to say so, as a Mac is while it animates, does not make a second toggle repeat the first).
    bool fullScreenRequested() const { return m_fullScreenWanted; }
    // Esc leaves Full Screen where nothing else in the window wants the key (`otherWantsIt`: a selection to drop, text being typed, a tool to put down). Called from the window's event
    // filter with each event; true when it took the key.
    bool escapeLeavesFullScreen(QObject *target, QEvent *event, bool otherWantsIt);

    void gatherSidePanes();
    void keepOnScreen();

protected:
    void changeEvent(QEvent *e) override;
    // Side panes (dock widgets) share their column as tabs: a pane opened beside one already open becomes a tab with it and comes to the front, so the window never grows past the screen
    // and the pane just opened (Help, say) gets the column's whole height. Done at each layout change, so every app and every pane follows the same rule. A floating pane, a pane with the
    // property "jpOwnColumn" set, and the panes there when the window first shows are left alone.
    bool event(QEvent *e) override;
    // A ribbon tab made when first shown is turned off, as the others are, if the document is read-only (the windows call this from the ribbon's tabBuilt).
    void ribbonTabMade(RibbonTab *tab);
    // After the window brought the controls of tabs made late up to date (which can turn a control on that read-only turned off): turned off again.
    void keepRibbonReadOnly();
    // Whether the bar across the top shows for the state the window is in (a window may be held for reading for a reason that is not the document's, as Read Mode is).
    virtual bool readOnlyBarWanted() const { return true; }
    void updateReadOnlyBar();
    bool m_readOnly = false;
    ReadOnlyWhy m_readOnlyWhy = ReadOnlyWhy::Unknown;
    std::function<void()> m_saveCopyHook;
    int m_searchBlocks = 0;
    QString m_heldPath, m_enabledPath;
    OptionsStart m_optionsStart = OptionsStart::Default;
    QString m_optionsPage;
    bool m_fullScreenWanted = false, m_wasMaximized = false;
    QObject *m_paneGatherer = nullptr;
    bool m_gatheringPanes = false, m_panesSettled = false;
    std::shared_ptr<QSet<QDockWidget *>> m_panesSeen = std::make_shared<QSet<QDockWidget *>>();   // (shared with the lambdas that hear a pane die, which can outlive the window's members)
};

} // namespace jp
