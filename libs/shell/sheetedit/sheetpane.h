#pragma once
// A live, editable grid for a workbook session, in a widget any program can show: the cells with their formats, the line a cell is typed into, the formula bar, the name box, and the sheet tabs (not
// shown while there is one sheet). The bindings are SheetController's; this makes the widgets, shows what the controller must be told to, and passes on what a person must be told (the host decides
// where: `notice` carries a refusal, `calculationNote` the sentence about a calculation that did not work out every formula, empty when it did; the pane itself shows neither).
// Copy, Cut, and Paste are not wired here on purpose (the host owns the clipboard and its limits): Ctrl+C and Ctrl+V do nothing in the grid. The line a cell is typed into and the formula bar
// hold at most what a cell holds (kMaxCellChars), so a long paste into them cannot make the page wait.
#include "core/export.h"
#include "sheetedit/sheetcontroller.h"

#include <QWidget>

#include <memory>

class QLineEdit;

namespace jp::crunch {

class SheetTabBar;

class JO_COMMON_EXPORT SheetPane : public QWidget {
    Q_OBJECT
public:
    // A pane that holds its own workbook: openBytes reads one, makes the session, and shows it.
    explicit SheetPane(QWidget *parent = nullptr);
    // A pane for a session the host made: `loader` and `values` belong to the host and outlive the pane, and the host does not apply the loader's batches itself (the pane does).
    SheetPane(WorkbookLoader *loader, grid::ValueStore *values, QWidget *parent = nullptr);
    ~SheetPane() override;
    // Opens a workbook from its bytes. `inThread`: no worker (WorkbookLoader::setInThread): every edit is worked out before it returns, and a workbook past the small limits is refused, in words,
    // here. Otherwise the formulas are worked out on the loader's own thread and shown as they come, and the answer is `opened`. False, with the words in `why`, if the bytes are refused at once.
    bool openBytes(const QByteArray &bytes, bool inThread, QString *why = nullptr);
    // Whether the workbook is read and the session made (what `opened(true, ...)` says).
    bool isOpen() const { return m_controller.session() != nullptr; }
    WorkbookLoader *loader() const { return m_loader; }
    grid::ValueStore *values() const { return m_values; }
    // Shows the workbook the session was made from (its first sheet), and follows the session's changes. Null lets go of it.
    void setSession(EditSession *session);
    EditSession *session() const { return m_controller.session(); }
    SheetController *controller() { return &m_controller; }
    grid::GridView *view() const { return m_view; }
    CellEditor *editor() const { return m_editor; }
    QLineEdit *formulaBar() const { return m_formulaBar; }
    QLineEdit *nameBox() const { return m_nameBox; }
    SheetTabBar *tabs() const { return m_tabs; }
    bool tabsShown() const;
    // Whether the cells take the keyboard when a workbook is shown (setSession). Off by default: a page app gives the focus itself, and a workbook that finishes loading in the worker must not
    // take it from what the person is typing in.
    void setTakesFocusOnOpen(bool on) { m_takesFocus = on; }
    bool takesFocusOnOpen() const { return m_takesFocus; }

Q_SIGNALS:
    void opened(bool ok, const QString &why);
    void notice(const QString &title, const QString &words);
    void calculationNote(const QString &words);

private:
    void updateTabsRow();

    SheetPane(WorkbookLoader *loader, grid::ValueStore *values, QWidget *parent, bool own);

    WorkbookLoader *m_loader;
    grid::ValueStore *m_values;
    bool m_own = false;
    QString m_lastWhy;
    bool m_takesFocus = false;
    std::unique_ptr<EditSession> m_ownSession;
    SheetController m_controller;
    QLineEdit *m_nameBox = nullptr, *m_formulaBar = nullptr;
    grid::GridView *m_view = nullptr;
    CellEditor *m_editor = nullptr;
    QWidget *m_tabRow = nullptr;
    SheetTabBar *m_tabs = nullptr;
};

} // namespace jp::crunch
