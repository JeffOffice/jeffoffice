#pragma once
// While a worksheet on a page is edited in place (PageSheetEdit), the window's ribbon shows the worksheet's own tabs in place of its own: the commands of SheetCommands, grouped and named as JeffCrunch's
// Home tab groups them, made once here for every program that has a page view (JeffWrite, JeffDeck, JeffPub). The window's own tabs are held (Ribbon::holdTabsExcept: not shown, and nothing else about them
// changes), so a command of the page cannot be reached from the ribbon while the keyboard and the mouse are in the cells; when the visit ends, by any of its ends, they are shown again as they were and
// the worksheet's tabs and controls are gone.
#include "core/export.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

class QAction;
class QWidget;

namespace jp {

class PageSheetEdit;
class Ribbon;

class JO_COMMON_EXPORT SheetVisitRibbon : public QObject {
    Q_OBJECT
public:
    // `edit` is the visit (its parent): the ribbon is swapped when it begins and given back when it finishes or is deleted.
    SheetVisitRibbon(Ribbon *ribbon, PageSheetEdit *edit);
    ~SheetVisitRibbon() override;

    bool isActive() const { return m_active; }
    // The names (in the ribbon) of the worksheet's tabs while they are shown.
    QStringList tabNames() const { return m_names; }
    // Whether a widget is a part of the worksheet's tabs (its buttons, groups, pages, and tab buttons): a click on it is a click in the visit.
    bool owns(const QWidget *w) const;
    // Whether a widget is a button of the window that the visit has turned off (Cut, Copy, and Paste of the window act on the page, and the worksheet has none of its own): a click on it does not end the visit.
    bool guards(const QWidget *w) const;
    // The ids of the commands that the tabs hold (every id of SheetCommands: tests compare).
    static QStringList placedIds();
    // Every text the tabs' file asks the ribbon's own translations for (its tabs, groups, menu sections, and inline commands): each is a source that JeffCrunch's file has, so no text is new (tests compare).
    static QStringList translatedTexts();

    void begin();
    void end();

private:
    struct Guarded {
        QPointer<QAction> action;
        bool wanted = false;   // (what the program last asked of it)
        QString tip;
    };
    void guardClipboard();
    void unguardClipboard();
    QPointer<Ribbon> m_ribbon;
    QPointer<PageSheetEdit> m_edit;
    QPointer<QWidget> m_holder;
    QStringList m_names;
    bool m_active = false, m_forcing = false;
    QList<Guarded> m_guarded;
};

} // namespace jp
