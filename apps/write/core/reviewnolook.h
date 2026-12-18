// Tracked formatting changes whose earlier look the file did not keep (an .odt "formatting changed" region with no look named): Reject leaves the look as it is, takes the mark away, and the window
// tells the person, so the count of those it left is kept here until the window asks for it.

#pragma once

namespace jp::write {

class WriteDoc;

// Adds to the count of formatting changes that Reject settled without an earlier look to give back.
void noteRejectedWithoutEarlierLook(WriteDoc &doc, int count);
// The count since it was last taken, and sets it to none.
int takeRejectedWithoutEarlierLook(WriteDoc &doc);

} // namespace jp::write
