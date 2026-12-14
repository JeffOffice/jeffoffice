#include "app/objectmenu.h"

#include <QAction>
#include <QMenu>

namespace jp {

bool menuHasAction(const QMenu *menu, const QAction *action)
{
    if (!menu || !action) return false;
    for (const QAction *a : menu->actions()) {
        if (a == action) return true;
        if (a->menu() && menuHasAction(a->menu(), action)) return true;
    }
    return false;
}

QStringList completeObjectMenu(QMenu *menu, const ObjectMenuActions &actions)
{
    struct Entry {
        const char *name;
        QAction *action;
        bool optional;   // Bring Forward and Send Backward: a program that has no such step is not told it left them out
    };
    const Entry entries[] = {{"cut", actions.cut, false},     {"copy", actions.copy, false},         {"paste", actions.paste, false},
                             {"front", actions.front, false}, {"forward", actions.forward, true},    {"backward", actions.backward, true},
                             {"back", actions.back, false},   {"sizePosition", actions.sizePosition, false}, {"format", actions.format, false}};
    QStringList left;
    bool started = false;
    for (const Entry &e : entries) {
        if (!e.action) {
            if (!e.optional) left << QLatin1String(e.name);
            continue;
        }
        if (menuHasAction(menu, e.action)) continue;
        if (!started) {
            if (!menu->isEmpty()) menu->addSeparator();
            started = true;
        }
        menu->addAction(e.action);
    }
    return left;
}

} // namespace jp
