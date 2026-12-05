#pragma once
// While a worksheet on a page is edited in place (PageSheetEdit), the window's ribbon shows the worksheet's own tabs in place of its own: the commands of SheetCommands, grouped and named as JeffCrunch's
// Home tab groups them, made once here for every program that has a page view (JeffWrite, JeffDeck, JeffPub). The window's own tabs are held (Ribbon::holdTabsExcept: not shown, and nothing else about them
// changes), so a command of the page cannot be reached from the ribbon while the keyboard and the mouse are in the cells; when the visit ends, by any of its ends, they are shown again as they were and
// the worksheet's tabs and controls are gone.
#include "core/export.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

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
    // The ids of the commands that the tabs hold (every id of SheetCommands: tests compare).
    static QStringList placedIds();

    void begin();
    void end();

private:
    QPointer<Ribbon> m_ribbon;
    QPointer<PageSheetEdit> m_edit;
    QPointer<QWidget> m_holder;
    QStringList m_names;
    bool m_active = false;
};

} // namespace jp
