#pragma once
// The Frame window: the settings of the frame of the paragraphs the cursor has (core/frameops.h), and Remove Frame.

#include <QString>

class QTextCursor;
class QWidget;

namespace jp::write {

class WriteDoc;

// Frame: how the text goes round the frame, its size, and its place across and down; what the paragraphs do not agree on shows blank and is left alone unless the person changes it. OK
// with nothing changed makes no step; what is changed is one step of Undo. Where no paragraph is in a frame yet, a change makes a frame of all that the window shows. `report` (when given)
// says what the person has to be told after the window closes. False when cancelled, when nothing changed, and where the cursor has no paragraph a frame can be set on.
bool frameDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, QString *report = nullptr);

} // namespace jp::write
