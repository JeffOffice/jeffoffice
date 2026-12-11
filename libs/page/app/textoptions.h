#pragma once
// The Text Options command of JeffPub and JeffDeck: the one box (shell/app/bodyoptionsdialog.h, the same as JeffWrite's and JeffCrunch's) for how the words sit in the text box or shape
// being typed in or selected. What a text box or shape holds is read into and written from the shared options here, so that both programs set every one of these things the same way.

#include "office/bodyoptions.h"
#include "app/bodyoptionsdialog.h"

#include <QString>
#include <QVector>

#include <functional>

class QMenu;
class QWidget;

namespace jp {

class Editor;
class Item;

// The boxes the command works on: the one being typed in, else each selected text box and shape.
QVector<Item *> textOptionTargets(Editor *ed);

// What a text box or shape says now (`bestFit`: the program has Best Fit; without it a box that has one shows as shrinking).
office::TextBodyOptions textOptionsOf(const Item &it, bool bestFit = true);

// What works for these boxes: `bestFit` says whether the program has Best Fit at all.
TextOptionsAbilities textOptionsAbilitiesFor(Editor *ed, const QVector<Item *> &boxes, bool bestFit);

// Puts what `want` says differently from `was` into `it` (the box's other settings stay). Within a change already begun.
void applyTextOptions(Editor *ed, Item &it, const office::TextBodyOptions &was, const office::TextBodyOptions &want);

// The Text Fit quick menu for the targets (added to `menu`; null when there are none): each fit that works for at least one of them, set on those that can take it, one step of Undo.
QMenu *addTextFitMenu(QMenu *menu, Editor *ed, bool bestFit);
// The same through the ribbon and the commands: what the targets allow and show, and setting a fit on those that can take it ("Text Fit", one step). False when nothing changed.
TextFitChoices textFitChoicesFor(Editor *ed, const QVector<Item *> &boxes, bool bestFit);
bool setTextFitOf(Editor *ed, const QVector<Item *> &boxes, int fit, bool bestFit);

// Changes the options of one box through `edit` (what it says now, then the change), within a change already begun: what the pane's fields and the quick commands do for each box they work on.
void setTextOptionsOf(Editor *ed, Item &it, bool bestFit, const std::function<void(office::TextBodyOptions &)> &edit);
// Sets one fit on a box that can take it, within a change already begun.
void applyTextFit(Editor *ed, Item &it, int fit);

// The quick commands (the columns, direction, and margins menus) go through here, so that they set a box's words exactly as the box does: `edit` says what to change in the options of
// each of `boxes`, and it is one step of Undo called `label`.
void changeTextOptions(Editor *ed, const QVector<Item *> &boxes, const QString &label, const std::function<void(office::TextBodyOptions &)> &edit);

// Opens the box for the targets and applies the choices as one step of Undo ("Text Options"); false when nothing was changed or the box was canceled.
bool editTextOptions(QWidget *parent, Editor *ed, bool bestFit);

} // namespace jp
