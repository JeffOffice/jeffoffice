#pragma once
// The Text Options box for the text of a shape or text box (JeffCrunch and JeffWrite; the body is read and written by office/bodyoptions.h): where the words sit up and down, what the shape
// does when the words don't fit (shrinking them, or leaving them; a file that has the shape grow to its words shows that as a third choice, kept as it is), whether lines break at its sides, the room at its edges, and the columns.

#include "office/bodyoptions.h"

class QWidget;

namespace jp {

// Asks for the options (the dialog's object name is "textOptionsDialog"). False when canceled; `options` is then as it was.
bool textOptionsDialog(QWidget *parent, office::TextBodyOptions *options);

} // namespace jp
