#pragma once
// The right-click menu of a picture, shape, or text box, the same in every program that has them: Cut, Copy, Paste, the four ways to move it in the order of the objects, Size and
// Position, and Format (and, for a picture, Change Picture). Each program builds the menu it has and asks for the entries it lacks here; an entry the program has no window or pane for (a null action) is left out.

#include "core/export.h"

#include <QString>
#include <QStringList>

class QAction;
class QMenu;

namespace jp {

struct ObjectMenuActions {
    QAction *cut = nullptr, *copy = nullptr, *paste = nullptr;
    QAction *front = nullptr, *forward = nullptr, *backward = nullptr, *back = nullptr;
    // A picture's Change Picture: a submenu (titled `changeTitle`, the program's own words) of its two entries, From File and From Clipboard. Both null for what is no picture.
    QAction *changeFile = nullptr, *changeClipboard = nullptr;
    QString changeTitle;
    QAction *sizePosition = nullptr;   // opens the window or pane of the object's size and place
    QAction *format = nullptr;         // opens the window or pane of its look
};

// Whether `action` is in `menu` or in any menu under it.
JO_COMMON_EXPORT bool menuHasAction(const QMenu *menu, const QAction *action);
// Adds the Change Picture submenu to `menu` (at its end; an entry `menu` holds already is left where it is, and the submenu is made only when neither is there); the menu it made, or null.
JO_COMMON_EXPORT QMenu *addChangePictureMenu(QMenu *menu, const QString &title, QAction *fromFile, QAction *fromClipboard);
// Adds the entries of `actions` that `menu` does not hold yet (in the order above, after a separator), and returns the names of the entries it was given no action for (the entries this
// program leaves out): "cut", "copy", "paste", "front", "back", "sizePosition", and "format". A program with no "forward" and "backward" gives none, and is not told of them.
JO_COMMON_EXPORT QStringList completeObjectMenu(QMenu *menu, const ObjectMenuActions &actions);

} // namespace jp
