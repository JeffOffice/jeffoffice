#pragma once
// Making and taking out the parts of a text that everyone may edit (range permissions, w:permStart and w:permEnd with the group everyone, ECMA-376 Part 1, section 17.13.7), before a
// protection is started: the marks go into the story as one step of the history, in the form core/permranges.cpp reads them.

#include <QString>

class QTextCursor;

namespace jp::write {

class WriteDoc;

// Makes the selection of `c` a part everyone may edit: a start mark before it and an end mark after it, with an Id that no other mark of the file has. Nothing is changed (and the reason, in plain
// words, is the answer) for no selection, a selection that is not in the body text (a header, a footer, a note, or a text box, which the reader does not open), one that holds a mark of a part or
// reaches into a part, one that goes from one table cell to another in a way a part for table columns cannot say, and one that holds text that stays closed; and not past kMostPermMarks marks in the text. An empty answer is done.
// A selection of whole cells of one table, in one or more adjacent columns and one or more rows, makes one part for those columns (w:colFirst and w:colLast on the start mark, from the start of the first
// cell's text to the end of the last one's): exactly the selected cells are open.
QString makeOpenPart(WriteDoc &doc, QTextCursor &c);

// Takes out the marks of the part everyone may edit that the caret (the start of the selection) is in, the inner one of parts inside parts; for a part for table columns, the caret is in one of its open cells. The answer is empty when done, else why not.
QString removeOpenPart(WriteDoc &doc, QTextCursor &c);

} // namespace jp::write
