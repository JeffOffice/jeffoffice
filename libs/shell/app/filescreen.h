#pragma once
// The File screen's frame, the same in every app: a sidebar with the app's
// badge and name, a back button, and the commands in groups, beside the page
// chosen. The app adds its sections, pages, and commands, and builds each
// page when it is shown.

#include "core/export.h"
#include <QHash>
#include <QWidget>
#include <functional>

class QAbstractButton;
class QButtonGroup;
class QFrame;
class QLabel;
class QStackedWidget;
class QVBoxLayout;

namespace jp {

// Makes the windows of the programs (AppWindow) tell a screen reader that the controls behind the File screen are not there while it is up. At the program's start, before any window is made
// (a window whose accessible interface Qt made earlier keeps that one); installUiPolish() does it.
JO_COMMON_EXPORT void installWindowAccessibility();

class JO_COMMON_EXPORT FileScreen : public QWidget {
    Q_OBJECT
public:
    explicit FileScreen(QWidget *parent = nullptr);

    // The button that leaves the screen: "Back to publication".
    void setBackButton(const QString &text, const QString &toolTip);
    // Builds the page `key` each time it is shown (null: no such page).
    void setPageBuilder(const std::function<QWidget *(const QString &key)> &builder) { m_builder = builder; }
    void addSection(const QString &title);
    // An entry that shows the page `key`; `icon` is a name for icon().
    void addPage(const QString &key, const QString &icon, const QString &label);
    // A page the app shows itself, with no entry in the sidebar.
    void addHiddenPage(const QString &key);
    // An entry that runs something instead of showing a page.
    void addCommand(const QString &key, const QString &icon, const QString &label, const std::function<void()> &run);
    QAbstractButton *backButton() const { return m_back; }   // the one that leaves the screen (tests)
    void showPage(const QString &key);
    // The page's entry lit and its place empty, the page itself not made: a screen that is up at the window's first paint (making a page takes a while); makeCurrentPage() makes it.
    void showPageFrame(const QString &key);
    void makeCurrentPage();
    QString currentPage() const;   // "info", "new", "print"...
    // What the sidebar lists, in order (a page, or a command that runs something), and the pressing of one as a click does.
    struct Entry {
        QString key, icon, label;
        bool page;
    };
    QList<Entry> entries() const { return m_entries; }
    bool activateEntry(const QString &key);

Q_SIGNALS:
    void closeRequested();

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    void announceTreeChange(int event);   // (a QAccessible::Event) for the window's other controls
    void insertEntry(QWidget *w);
    void rebuild(const QString &key);
    void restyle();   // the colors that follow the light or dark look
    QFrame *m_side = nullptr;
    QVBoxLayout *m_sideLayout = nullptr;
    QAbstractButton *m_back = nullptr;
    QLabel *m_version = nullptr;
    QHash<QString, QAbstractButton *> m_navItems;
    QList<Entry> m_entries;
    QButtonGroup *m_navGroup = nullptr;
    QStackedWidget *m_stack = nullptr;
    QHash<QString, int> m_index;
    std::function<QWidget *(const QString &)> m_builder;
    int m_next = 0;   // where the next entry goes in the sidebar
};

} // namespace jp
