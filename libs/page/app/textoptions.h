#pragma once
// The Text Options command of JeffPub and JeffDeck: the one box (shell/app/bodyoptionsdialog.h, the same as JeffWrite's and JeffCrunch's) for how the words sit in the text box or shape
// being typed in or selected. What a text box or shape holds is read into and written from the shared options here, so that both programs set every one of these things the same way.

#include "office/bodyoptions.h"
#include "app/bodyoptionsdialog.h"

#include <QString>
#include <QVector>

#include <functional>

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

// The quick commands (the columns, direction, and margins menus) go through here, so that they set a box's words exactly as the box does: `edit` says what to change in the options of
// each of `boxes`, and it is one step of Undo called `label`.
void changeTextOptions(Editor *ed, const QVector<Item *> &boxes, const QString &label, const std::function<void(office::TextBodyOptions &)> &edit);

// Opens the box for the targets and applies the choices as one step of Undo ("Text Options"); false when nothing was changed or the box was canceled.
bool editTextOptions(QWidget *parent, Editor *ed, bool bestFit);

} // namespace jp
