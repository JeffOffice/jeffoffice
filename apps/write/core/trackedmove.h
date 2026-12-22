#pragma once
// A person's move of whole paragraphs (a cut and a paste in the same document, or a drag) recorded as a tracked move, not as a deletion and an insertion: the paragraphs taken out are
// w:moveFrom, the ones put in are w:moveTo, and the two halves of each paragraph share a name (the marks of the ranges that w:moveFromRangeStart and w:moveToRangeStart start). Compare makes the same pairs, a name for each paragraph; a person's move of several paragraphs is one name.

#include "core/writedoc.h"

#include <QSet>
#include <QString>

namespace jp::write {

// The most paragraphs recorded as one move; a move of more is recorded as a deletion and an insertion. (A real move is a few paragraphs, or a section of a few hundred.)
constexpr int kMostMovedParagraphs = 2000;

// The names of the move ranges the text already holds.
QSet<QString> moveNamesIn(const WriteDoc &doc);

// A new name for a move, "move" and the number the document counts changes by next, but not one of `used` (the names that ranges of the document hold, and the ones given since); it is added to `used`.
QString newMoveName(WriteDoc &doc, QSet<QString> &used);

// Makes the tracked deletion (or insertion) that the reviewer just made of the whole of the paragraph at `blockPos` into one half of the move `name`: its marks become w:moveFrom (w:moveTo), the paragraph's mark
// too, and the two marks of the range of the move are put round its text. `markPos` is the start of the paragraph whose mark was made deleted (inserted) with the text: the paragraph's own, or the one before it.
// A move of several paragraphs has one range on each side: `rangeStart` puts the start of the range in this paragraph (before its text; the Id it gets is given back in `rangeId`), `rangeEnd` puts the end of the
// range, with the Id that `rangeId` holds, after its text. The paragraph of a range of its own has both.
void makeMove(WriteDoc &out, int blockPos, int markPos, const QString &name, bool from, bool rangeStart = true, bool rangeEnd = true, QString *rangeId = nullptr);

// Whether [from, to) of the body is whole paragraphs (it begins where one does and ends where the one after the last does), none of them in a table, locked, or ending a section, and at most
// kMostMovedParagraphs of them. With `toEnd`, [from, to) may also end where the text of the document does (the last paragraph without its mark, which can't be taken out: the mark before the first goes instead).
bool wholeParagraphs(const WriteDoc &doc, int from, int to, bool toEnd = false);

// The paragraphs of [deletedFrom, deletedTo), which the reviewer has just deleted as tracked changes, and the ones of [insertedFrom, insertedTo), which the reviewer has just put in as tracked changes, are one
// move: each deleted paragraph and the inserted one in the same place of the order are the two halves of the one named move, which has one range on each side, from the first paragraph to the last. All or nothing: false, with nothing changed, unless both are whole paragraphs
// in the same number (at most kMostMovedParagraphs), do not touch, and each paragraph is wholly the reviewer's deletion (insertion), its mark too. The caller has the edit open as one step of the history.
// With `deletedToEnd`, the deleted paragraphs may be the last of the document: the cut also deleted the mark of the paragraph before them, and the last one's half of the move takes that mark.
// With `insertedToEnd`, the inserted paragraphs may be the last of the document, put in after its last paragraph: that paragraph's mark was made inserted with them, and the last one's half of the move takes that mark.
bool recordParagraphMove(WriteDoc &doc, int deletedFrom, int deletedTo, int insertedFrom, int insertedTo, bool deletedToEnd = false, bool insertedToEnd = false);

} // namespace jp::write
