#pragma once
// The Review tab's counting and proofing helpers that need no window: the word count.

#include "app/translate.h"
#include "core/writedoc.h"

#include <QTextCursor>

namespace jp::write {

struct WordStats {
    int words = 0;
    int charactersNoSpaces = 0;
    int charactersWithSpaces = 0;
    int paragraphs = 0;
    int lines = 0;   // the lines the layout made of the text (the selection's, or all the text's), not counting text boxes, tables' cells, headers, or notes
};
// The count of the text (or, with a selection, of what is selected). Hidden text and text a tracked change deleted are not counted, and a picture, a field's code, or a bookmark is no letter.
// `notes`: also the words of the footnotes and endnotes (without it the endnotes the pages set after the text are left out too). A paragraph is counted when it has any text.
// `boxes`: also the words of the text boxes and shapes of the text, of the notes when `notes` is on, and of the boxes inside boxes (of the whole document: a selection counts what is selected), the first
// kMostCountedBoxes of them in all. The boxes of headers and footers are not counted: the count has no choice for them.
constexpr int kMostCountedBoxes = 2000;
constexpr int kMostBoxDepth = 8;   // (boxes in boxes in boxes: no deeper than this are read)
WordStats countWords(WriteDoc &doc, const QTextCursor &selection, bool notes, bool boxes = false);
// The count of one story's text (or of the range [from, to) of it; to < 0 is the end).
WordStats countWordsIn(const QTextDocument *story, int from = 0, int to = -1, bool withEndnotes = true);


// ---- the language of text
// The tag ("en-GB") of the language the text at the caret (the start of the selection) is checked in: its own, else the document's, else US English.
QString proofingLanguageAt(WriteDoc &doc, const QTextCursor &c);
// Gives the selected text (the text typed next, with none) the language `tag`; an empty tag takes the language the run states away, so the document's holds. The file keeps it as w:lang. One step.
void setProofingLanguage(WriteDoc &doc, QTextCursor &c, const QString &tag);
// The same, as the program's own guess (the language as the text is typed): the text also carries a mark, never written to a file, that says the person did not choose it, so that a paragraph typed
// next is not given it and the program may take it back. A language chosen by hand (setProofingLanguage) takes the mark away. One step.
void setAutomaticLanguage(WriteDoc &doc, QTextCursor &c, const QString &tag);
// Whether the format's language is the program's own guess.
bool automaticLanguage(const QTextCharFormat &f);
// After Enter: the text typed next (the new paragraph's, when it is empty) is given no language the program guessed (a language the person chose goes on, as it always did). Part of Enter's step.
void forgetAutomaticLanguage(WriteDoc &doc, QTextCursor &c);
// Marks the selected text (the text typed next) "do not check spelling or grammar" (w:noProof), or takes the mark away. One step.
void setNoProof(WriteDoc &doc, QTextCursor &c, bool noProof);
// Whether all the selected text (the text typed next, with none) has the mark.
bool noProofAt(const QTextCursor &c);
// The format with its language set (the run's w:lang kept with its other attributes, and put where the schema has it).
QTextCharFormat withProofingLanguage(QTextCharFormat format, const QString &tag);


// ---- Translate (shared with the other programs: libs/shell/app/translate.h)
using jp::kMostTranslateLetters;
using jp::kMostTranslateAddress;
using jp::TranslateRequest;
using jp::translateRequest;
using jp::translateUrl;
using jp::cutAtLetters;

} // namespace jp::write
