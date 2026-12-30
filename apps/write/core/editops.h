#pragma once
// Editing the story: typing, deleting, moving, formatting characters and paragraphs, lists, and styles. Each is a command on the story's
// text cursor that the story's undo stack takes as one step (a command made of several changes is one edit block). The window and the
// page view call these; they know nothing of pages.

#include "core/writedoc.h"
#include "core/pictureops.h"
#include "core/tableops.h"
#include "core/writeprops.h"
#include "text/textengine.h"

#include <QColor>
#include <QTextCursor>
#include <QTextDocumentFragment>
#include <functional>
#include <optional>

namespace jp::write {

// A paragraph that stands for an element kept as XML (a table): not edited.
bool isLocked(const QTextBlock &block);
// Where the text the person has ends: the end of the last paragraph that is not one of the endnotes the pages set after it. Nothing is typed, deleted, copied, found, or
// spelled past it: a caret and a selection are held to it, and what is wholly in the endnotes is none.
int editableEnd(const QTextDocument *story);
// Held too out of the endnotes set at the end of a section: a place in them is the end of the paragraph before them, or, for a caret that has gone on (`direction` above 0), the start
// of the paragraph after them, or, with none (0), the nearer of the two (a click).
void holdInBody(QTextCursor &c, int direction = -1);
// Whether any of [from, to] of the story is in the endnotes the pages set (at the end of a section, or after the text).
bool touchesEndnotes(const QTextDocument *story, int from, int to);
// `c` held to the text the person has (holdInBody); false when it is wholly in the endnotes, where nothing is to be done.
bool intoBody(QTextCursor &c);
// The character format of a paragraph's mark (what an empty paragraph is drawn with, and the paragraph mark's own formatting in the file). The engine
// can't undo a change to the first paragraph's, so that one is kept in the paragraph's format as well, and read from there.
QTextCharFormat markFormat(const QTextBlock &block);
void setMarkFormat(QTextBlock block, const QTextCharFormat &format);
// Text that is kept as XML and shows nothing (a bookmark, a field's code).
bool isInvisibleAtom(const QTextCharFormat &format);

// ---- the notes among the endnotes the pages set
// A note of the endnotes the pages set after the text (or at the end of a section), as a place in the story is in it: the words of a note are paragraphs marked as its own, and an edit
// that begins in them stays in them (a selection never goes past the end of the note it began in, into another note, the separator, or the text, and never takes the number
// that begins the note).
struct EndnoteSpan {
    bool valid = false;          // the place is in a note (not in the separator, and not in the text)
    bool editable = false;       // its words are edited in place (the first copy of a note: one cited again is shown and not edited)
    int serial = 0;              // which copy of the note it is (the same for all its paragraphs)
    int blockFrom = 0;           // where its first paragraph begins
    int textFrom = 0;            // where its words begin: after the number that begins it
    int textTo = 0;              // where the text of its last paragraph ends
};
EndnoteSpan endnoteSpanAt(const QTextDocument *story, int position);
// Whether the cursor (where its selection began) is in the words of an endnote that is edited in place.
bool inEndnoteWords(const QTextCursor &c);
// Holds edits to the words of the one note the cursor is in while it is alive: the paragraphs of that note are not "locked" for it (isLocked), as the paragraphs of the endnotes are for
// every other edit.
// (When the outermost of them ends, the copies that the pages show of an endnote that was edited are set again from its first copy.)
class NoteScopeGuard {
public:
    NoteScopeGuard(WriteDoc &doc, QTextCursor &c);   // (the cursor is kept where it was in the note, if the note is set again)
    explicit NoteScopeGuard(const QTextCursor &c);   // (for what only reads: nothing is set again when it ends)
    ~NoteScopeGuard();
    NoteScopeGuard(const NoteScopeGuard &) = delete;
    NoteScopeGuard &operator=(const NoteScopeGuard &) = delete;

private:
    void enter(const QTextCursor &c);
    WriteDoc *m_doc = nullptr;
    QTextCursor *m_cursor = nullptr;
    int m_before = 0;
    bool m_outermost = false;
};
// For commands that edit the story on their own (core/reviewops.cpp): what an edit does around its changes, done once the outermost of them ends, as part of the step it made (the lists numbered
// again, the notes settled). Make it before the command's own edit block.
class EditScope {
public:
    EditScope(WriteDoc &doc, QTextDocument *story);
    ~EditScope();
    EditScope(const EditScope &) = delete;
    EditScope &operator=(const EditScope &) = delete;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
// With Track Changes on, a range of the body taken as a change: its text and paragraph marks marked as deleted by the reviewer (what a selection and Delete do), or as inserted (what a paste does;
// `*to` is where the text ends, moved on by the pieces put round it). The text must be there already.
void trackRangeDeleted(WriteDoc &doc, QTextDocument *story, int from, int to);
void trackRangeInserted(WriteDoc &doc, QTextDocument *story, int from, int *to);

// While one is alive, the editing commands do not record their changes as tracked changes, whatever the document's setting is (for the commands that accept, reject, or undo changes
// with them).
class UntrackedEdit {
public:
    UntrackedEdit();
    ~UntrackedEdit();
    UntrackedEdit(const UntrackedEdit &) = delete;
    UntrackedEdit &operator=(const UntrackedEdit &) = delete;
};
// Whether an UntrackedEdit is alive (the program's own code is changing the document, and what it does is not a person's edit to record).
bool untrackedEditActive();
// While one is alive, an edit of this story (the words of a text box, taken out of the document to be changed) is recorded as a tracked change when Track Changes is on, as one of the text's is.
class TrackedStory {
public:
    explicit TrackedStory(const QTextDocument *story);
    ~TrackedStory();
    TrackedStory(const TrackedStory &) = delete;
    TrackedStory &operator=(const TrackedStory &) = delete;
private:
    const QTextDocument *m_before;
};
// Whether `story` is the one a TrackedStory is alive for.
bool isTrackedStory(const QTextDocument *story);
// The place before which the cursor is held when it is in a note: where the note's words begin (after its number), 0 where the cursor is in no note (footnotes and endnotes).
int noteStartOf(const QTextCursor &c);
// Insert > Endnote (Ctrl+Alt+D): a reference to a new endnote where the cursor is (the end of a selection), and the note, set with the others after the text or at the end of the
// section, which begins with its number and a blank; the later notes are numbered anew. `c` is put in the note's words, at their end, for the person to type the note in. False,
// with `c` where it was, where no note can be made (in a header, a footer, or a note, in a paragraph that stands for a kept element, or when the document has the most notes).
// With a `mark`, the note has that text for its mark and takes no number (as for a footnote).
bool insertEndnote(WriteDoc &doc, QTextCursor &c, const QString &mark = QString());

// References > Convert: the footnotes become endnotes, the endnotes become footnotes, or each kind becomes the other (Swap), as one step of the history. The words of a note go with it,
// and its styles and number mark are those of its new kind. `onlyFootnote` or `onlyEndnote` (a note's Id) limits it to that note's references. Returns how many references were converted.
enum class NoteConversion { FootnotesToEndnotes, EndnotesToFootnotes, Swap };
int convertNotes(WriteDoc &doc, NoteConversion mode, int onlyFootnote = 0, int onlyEndnote = 0);

// ---- typing and deleting
// How text typed at the cursor looks.
QTextCharFormat typingFormat(const QTextCursor &c);
void insertText(WriteDoc &doc, QTextCursor &c, const QString &text);
void insertParagraph(WriteDoc &doc, QTextCursor &c);
// The page break (Ctrl+Enter): the paragraph is cut here and the rest goes on the next page.
void insertPageBreak(WriteDoc &doc, QTextCursor &c);
// A section break: the next section starts as `type` says ("nextPage", "continuous", "oddPage", or "evenPage"), and is alike the one the cursor is in.
void insertSectionBreak(WriteDoc &doc, QTextCursor &c, const QString &type = QStringLiteral("nextPage"));
void deleteBack(WriteDoc &doc, QTextCursor &c, bool byWord);
void deleteForward(WriteDoc &doc, QTextCursor &c, bool byWord);
void removeSelection(WriteDoc &doc, QTextCursor &c);
// The tab key: a tab character, or a deeper (or shallower, with `back`) level in a list.
void insertTab(WriteDoc &doc, QTextCursor &c, bool back);

// Puts a field that shows the number of the page it is on (PAGE) where the cursor is, as one piece that is a single character of the story: the text typed beside it is
// not in it, a delete takes all of it, and the characters of the text it is put in are its look.
void insertPageNumber(WriteDoc &doc, QTextCursor &c);
// Puts a field that is one character (kFieldGroupTag: its runs, its result as `display`, and `key`, the code the pages answer it with, empty for the rest) at the caret, or in place of
// the selection. False where it can't be put (the caret is in the endnotes the pages set, or in an element kept as XML).
bool insertFieldAtom(WriteDoc &doc, QTextCursor &c, const office::wml::Inline &field);

// Puts a drawn object (a picture: the element of a run that is kept as XML) where the cursor is, in place of a selection, as one step that undoes. `made`, if given, gets the
// character format the object was given. False (nothing done) where it can't go: in a note (or, unless `allowSide`, a header or footer), in a paragraph that stands for a kept element, or when the
// document holds the most objects or pictures it can show.
bool insertDrawnAtom(WriteDoc &doc, QTextCursor &c, const office::wml::Inline &atom, QTextCharFormat *made = nullptr, bool allowSide = false);

// ---- notes
// Insert > Footnote (Ctrl+Alt+F): a reference to a new footnote where the cursor is (the end of a selection; nothing is replaced), and the note, which begins with its number and a
// blank, as one step of the history with the reference. Every later note's number follows from its place among the references. `c` is put in the new note's story, after its number
// and the blank, for the person to type the note in; null, with `c` where it was, where no note can be made (in a header, a footer, or a note, in the endnotes the pages set,
// in a paragraph that stands for a kept element, or when the document has the most notes).
// With a `mark`, the note has that text for its mark (w:customMarkFollows) and takes no number: the reference shows it, and the note begins with it.
QTextDocument *insertFootnote(WriteDoc &doc, QTextCursor &c, const QString &mark = QString());
// The place in a note's story where its text begins: just after its number mark (0 for a story that is not a note's).
int noteTextStart(const QTextDocument *story);

// ---- the clipboard
// The selection as text and as a fragment that keeps its formats (null fragment when nothing is selected).
QTextDocumentFragment selectionFragment(const QTextCursor &c);
// A fragment pasted where the cursor is, as a copy from this same document (what its kept pieces refer to is this document's).
void pasteFragment(WriteDoc &doc, QTextCursor &c, const QTextDocumentFragment &fragment);
void pasteText(WriteDoc &doc, QTextCursor &c, const QString &text);
// What a fragment says in plain text: with the pieces kept as XML left out, and a line break as a new line. With `shown`, a field is the text it shows there (the page's number, the
// count of pages, the date as it stands...), else it is left out.
QString plainTextOf(const QTextDocumentFragment &fragment, const FieldContext *shown = nullptr);

// A copy that can be pasted into another document: the fragment, and what the pieces kept as XML in it refer to in the document it came from (a
// picture's bytes, a hyperlink's address). Pasting it into another document carries pictures and hyperlinks over, with relationships of the
// new document's own; any other piece that refers to a part of the file (a chart, say) the new document would not have is not carried,
// and the text it had is pasted as text, so that nothing is saved that points at a part the file lacks.
struct Clip {
    struct Link {
        QString id, type, target;
        bool external = false;
        QByteArray data;            // the bytes of a part that is a picture, or the package of an object
        QString contentType;
        ChartCopy chart;            // a chart: its part, and the parts it keeps
        bool leftOut = false;       // the bytes of a chart or an object were let go of (the clipboard history holds only so much): a paste says so
    };
    QTextDocumentFragment fragment;
    quint64 source = 0;             // the document it was copied from
    QString sourcePart;             // the part of a header or a footer it was copied from (empty: the text); the Ids of its links are that part's
    std::shared_ptr<void> pin;      // holds the store of kept bytes its formats refer to, so a paste still finds them when every document it was copied from is closed
    quint64 generation = 0;         // the store of kept bytes its formats refer to (when the last document is closed, those are gone)
    QVector<Link> links;
    // The tables the copy holds whole, kept as tables (see core/tableops.h), with the table styles they use (bases first). A paragraph of the fragment in one has the key of its cell there.
    QVector<CopiedTable> tables;
    QVector<office::wml::Style> tableStyles;
    // The notes the copied text has a reference to, as clean copies (no marks of changes; the key is "f" or "e" and the note's Id): a cut may have taken the note out of the document
    // (a note the reviewer made, cut with its reference), and a paste with Track Changes on makes the notes again, as new inserted ones.
    QHash<QString, QVector<office::wml::Block>> notes;
    QVector<QTextCharFormat> cellMarks;   // the mark of each paragraph that is in a cell of those tables, in order
    QTextDocumentFragment fragmentForTables;   // the fragment with an empty paragraph made before it, or after it (a copy that begins or ends in a table), for the paste that makes the tables again; empty: the fragment is used
    bool bracketedBefore = false, bracketedAfter = false;   // the fragmentForTables has an empty paragraph before it, or after it
    int tablesAsWords = 0;          // tables the copy holds a part of, or too many of: their words only
    // Of those, the ones the selection held whole and could not keep as tables: a table with a tracked change, one in a selection that holds a part of a content control, or one past the most a copy keeps.
    enum class WholeAsWords { None, Changes, Control, Many };
    WholeAsWords wholeAsWords = WholeAsWords::None;
    bool notesTooLarge = false;     // the notes of the references in the selection hold more than kMostCopiedNoteChars characters: nothing is copied (the fragment is empty)
    bool isEmpty() const { return fragment.isEmpty(); }
};
// The most characters of note text a copy or cut keeps in all, over every note its references cite; a selection with more is not copied (and not cut), and says so.
constexpr int kMostCopiedNoteChars = 200000;
// `keepChangedTables`: a table with a tracked change of its own is kept as a table too (the caller settles the change), not made its words.
Clip copySelection(const WriteDoc &doc, const QTextCursor &c, bool keepChangedTables = false);
// The clip with one more, empty paragraph after its last, so that what ends the document pastes as whole paragraphs (the last paragraph's mark is not part of a selection).
void endClipWithAParagraph(Clip &clip);
// Moves the whole paragraphs [from, end) (from the start of one to the start of the one after the last; or to the end of the text, when they are the last) to before the paragraph that begins at `to`, as
// one tracked move (see core/trackedmove.h), with Track Changes on. All or nothing: false, with the text as it was, where it can't be recorded as a move. Where the first paragraph is now goes in `landedAt`.
// With `endsInBlank`, `end` is where the text's empty last paragraph begins, and that paragraph is the last of the moved ones (as the last paragraph with words is, when they end at the end of the text).
// With `toTheEnd`, the paragraphs go below the last paragraph of the text (`to` is where the text ends), and the last paragraph's mark stays the document's: the mark of the paragraph they are put after is the one that is made inserted.
bool moveParagraphsAsMove(WriteDoc &doc, int from, int end, int to, int *landedAt = nullptr, bool endsInBlank = false, bool toTheEnd = false);
// Several copies (each of a part of the text, in the order of the document) as one, with a paragraph between them: the tables they keep stay tables (up to kMostCopiedTables in all, the
// rest are words and say so), and the links and notes of all are kept. `firstFormats` are the looks of the first paragraph of each part (the paragraph the selection began in).
Clip joinClips(const QVector<Clip> &parts, const QVector<QTextBlockFormat> &firstFormats);
// False when the paste was refused whole (nothing from it goes in): `doc.pictureNotice` says why. A paste of one of the document's own copies, or of words alone, is never refused.
bool pasteClip(WriteDoc &doc, QTextCursor &c, const Clip &clip);
// The words that say why these copies (in the order they are pasted) cannot all go in the document, for the charts and objects they carry; empty when they can. All or nothing: the paste is made whole or not at all.
QString pasteRefusal(const WriteDoc &doc, const QVector<const Clip *> &clips);
// The bytes a copy keeps besides its words: the pictures, the packages of objects, and the parts of charts.
qint64 bytesKeptBy(const Clip &clip);
// The copy without the bytes of its charts and objects (each link says it was left out), for a history that holds only so much; what is pasted from it says so.
Clip withoutKeptBytes(const Clip &clip);

// ---- moving text
// Drag and drop of the selected text within the document: the text selected in `c` is moved to the place `to` (or, with `copy`, copied there) as one step of the history, and is
// the selection afterwards. False, with nothing done, when there is no selection, `to` is in the selection itself, or the place is one that takes no text (a paragraph kept as XML, the
// endnotes the pages set, a header or a note).
bool moveSelectedText(WriteDoc &doc, QTextCursor &c, int to, bool copy);

// ---- moving
// A move of the cursor that does not stop beside the invisible pieces of the file (a step is a letter and the bookmarks it carries).
void moveCursor(QTextCursor &c, QTextCursor::MoveOperation op, bool select, int n = 1);

// ---- characters
// Gives the characters selected (the text typed next, with none selected) the format that `change` makes of theirs.
void changeCharFormat(WriteDoc &doc, QTextCursor &c, const std::function<void(QTextCharFormat &)> &change);
bool allSelected(const QTextCursor &c, const std::function<bool(const QTextCharFormat &)> &test);
// The looks that are on or off. A toggle turns them on unless all the selection has them; Repeat sets the state a command made, whatever the selection has (setCharToggle), and asks
// whether all of it has the look (selectionHasLook).
enum class CharToggle { Bold, Italic, Underline, Strike, Subscript, Superscript, Border };
bool selectionHasLook(const QTextCursor &c, CharToggle which);
void setCharToggle(WriteDoc &doc, QTextCursor &c, CharToggle which, bool on);
void toggleCharLook(WriteDoc &doc, QTextCursor &c, CharToggle which);
void toggleBold(WriteDoc &doc, QTextCursor &c);
void toggleItalic(WriteDoc &doc, QTextCursor &c);
void toggleUnderline(WriteDoc &doc, QTextCursor &c);
void toggleStrike(WriteDoc &doc, QTextCursor &c);
void toggleSubscript(WriteDoc &doc, QTextCursor &c);
void toggleSuperscript(WriteDoc &doc, QTextCursor &c);
void setFontFamily(WriteDoc &doc, QTextCursor &c, const QString &family);   // "+Heading" and "+Body" follow the theme
// (Replacing one font with another everywhere: replaceFont in core/fontops.h.)
void setFontSize(WriteDoc &doc, QTextCursor &c, double points);
void changeFontSize(WriteDoc &doc, QTextCursor &c, int steps);               // Grow and Shrink: along the sizes of the size box
void setTextColor(WriteDoc &doc, QTextCursor &c, const QColor &color);       // invalid: automatic
// A color picked from the palette: one of the theme's (with a tint or shade) is kept as the file writes a theme color, w:themeColor with w:themeTint or w:themeShade (ECMA-376 Part 1
// section 17.3.2.6), so that a change of theme recolors it; any other color, or a document with no theme, gets the plain color the palette shows.
void setTextColorRef(WriteDoc &doc, QTextCursor &c, const ColorRef &color);
// The borders and shading of paragraphs (ECMA-376 Part 1 sections 17.3.1.24 and 17.3.1.31): the parts of the box that a command sets, as bits.
// (The bits are boxpart, in writeprops.h.)
// The box (borders and fill) of the paragraph the selection starts in, as the paragraph has it now.
tp::ParaBox paragraphBoxAt(const QTextCursor &c);
// Every paragraph of the selection (or the one the caret is in) takes the parts of `box` named in `parts`, and keeps the rest of its own box; one step of the history. The border or
// shading the file gave a paragraph is replaced where a part is set, so what is saved is what is shown.
void setParagraphBox(WriteDoc &doc, QTextCursor &c, const tp::ParaBox &box, int parts);
// The same on one paragraph's format: only the parts of `box` that differ from the paragraph's are set (the rest of a kept w:pBdr stays as written), and they become the paragraph's own (`inherited`: the box its style gives it, which a line taken off must be written over).
void setBoxOn(QTextBlockFormat &bf, const tp::ParaBox &box, int parts, const tp::ParaBox &inherited = tp::ParaBox());
// The box of each paragraph the selection touches.
QVector<tp::ParaBox> paragraphBoxesOf(const QTextCursor &c);
void setHighlight(WriteDoc &doc, QTextCursor &c, const QString &name);       // empty: none
void setCharShading(WriteDoc &doc, QTextCursor &c, const QColor &color);   // invalid: none; the shading of the letters (w:shd), not the highlight
void setCharBorder(WriteDoc &doc, QTextCursor &c, bool on);                  // a thin line round the letters (w:bdr)
void clearFormatting(WriteDoc &doc, QTextCursor &c);

// ---- paragraphs
// `locked`: the places content controls keep from being changed (lockedContentRanges, false), when the caller has them for many calls in a row; else they are worked out here.
void changeBlockFormat(WriteDoc &doc, QTextCursor &c, const std::function<void(QTextBlockFormat &)> &change, const QVector<std::pair<int, int>> *locked = nullptr);
void setAlignment(WriteDoc &doc, QTextCursor &c, Qt::Alignment alignment, const QVector<std::pair<int, int>> *locked = nullptr);
void changeIndent(WriteDoc &doc, QTextCursor &c, double points);             // by a step; in a list, the level
void setIndents(WriteDoc &doc, QTextCursor &c, double left, double right, double firstLine);
void setSpacing(WriteDoc &doc, QTextCursor &c, double before, double after);
// The spacing before or after a paragraph, in points, as a person sets it: it replaces the automatic spacing the paragraph had on that side (on the page, and in
// the file, which keeps no automatic spacing the person has set aside).
void setSpaceBefore(QTextBlockFormat &bf, double points);
void setSpaceAfter(QTextBlockFormat &bf, double points);
// Line spacing: a multiple of a line (1, 1.15, 2...), or exactly or at least that many points.
void setLineSpacing(WriteDoc &doc, QTextCursor &c, QTextBlockFormat::LineHeightTypes type, double value);

// ---- lists and styles
enum class ListKind { None, Bullets, Numbers };
ListKind listKindOf(const WriteDoc &doc, const QTextBlock &block);
// ---- the numbers of a list (picked out with WriteDoc::selectNumbers)
// The paragraphs of the list at the selected level, in order (none: the numbers picked out are no longer anywhere, and the pick is dropped).
QVector<QTextBlock> numberedParagraphs(WriteDoc &doc);
// How the numbers (or bullets) selected look now: the paragraph mark's look of the first item with what the level says of its number over it.
QTextCharFormat numbersLook(const WriteDoc &doc);
// Gives the numbers selected the look that `change` makes of theirs: the level's own run properties, for the whole list, as one step of the history.
void changeNumbersLook(WriteDoc &doc, const std::function<void(QTextCharFormat &)> &change, bool clear = false);   // clear: the level's own look is taken away (change is not used)
void toggleList(WriteDoc &doc, QTextCursor &c, bool numbered);
// The list that several selections are made one list in: its numbering and level, from the first of them (none until then).
struct ListJoin {
    int numId = 0;
    int level = 0;
};
// Sets the list the paragraphs selected have: with `on` true they all have it, false they have none of this kind; unset is a toggle. With `joined` (several selections made one
// list) a list it names is the one they join, at its level (an item of this kind already keeps its own), and the list they are in (or are put in) is told there.
void setList(WriteDoc &doc, QTextCursor &c, bool numbered, std::optional<bool> on, ListJoin *joined = nullptr);
// Puts a paragraph in the list of the numbering `numId` at `level` (the list before it that is the same, else a new one), or takes it out of its list, as the list commands do. The caller
// holds an EditScope, which numbers the items again. False where the document has no such numbering.
bool putBlockInList(WriteDoc &doc, QTextBlock block, int numId, int level);
void takeBlockOutOfList(WriteDoc &doc, QTextBlock block);
// ---- setting up lists: each is one step of the history, and writes into the document's numbering model (definitions, ids, restarts), which the file keeps
// The definition of the list the paragraph is in (a copy, all nine levels), or the plain bullets (or numbers) when it is in none.
office::wml::AbstractNum listDefinitionAt(const WriteDoc &doc, const QTextBlock &block, bool numbers);
// Takes the selected paragraphs out of their lists.
void clearList(WriteDoc &doc, QTextCursor &c);
// Makes each selected paragraph an item of a list whose level (its own, or the first) looks as `level` says: a bullet (numFmt "bullet") or a number format, its text ("%1." or "Step %1:"), font, size,
// color, alignment, and start. A list of the same look just above is gone on with; otherwise numbers begin at `level.start`. The indents and the other levels stay as they were.
void applyListLevel(WriteDoc &doc, QTextCursor &c, const office::wml::Level &level);
// Makes the selected paragraphs items of a list of this definition (nine levels: formats, texts that name the levels above, start, restart, alignment, indents, the text after, legal style, and a style
// linked to a level, which is then numbered by it). Each keeps its level.
void applyMultilevelList(WriteDoc &doc, QTextCursor &c, const office::wml::AbstractNum &definition);
// List styles: a definition kept by name (in the file a numbering style; in an .odt a list style), that paragraphs have and follow. saveListStyle makes the style from `def` (one step), and
// returns its id; empty, with `problem` told, when the name is empty, too long, or taken, or the file has too many list styles.
QString saveListStyle(WriteDoc &doc, const QString &name, const office::wml::AbstractNum &def, QString *problem = nullptr);
// Makes the selected paragraphs items of the style's list (each keeps its level; the numbers begin at the start unless the list of the style is just above).
// False, with nothing done, when it can't be (the selection is not in the text, or all of it is locked).
bool applyListStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId);
// Saves the style and gives it to the selection as one step of the history; with nothing to give it to, no style is made (empty, `problem` told).
QString saveAndApplyListStyle(WriteDoc &doc, QTextCursor &c, const QString &name, const office::wml::AbstractNum &definition, QString *problem = nullptr);
// Gives the style these levels, and the heading-style links of its levels: every paragraph that has it changes with it, in the text and in the headers, footers, and notes. False for no such style.
bool modifyListStyle(WriteDoc &doc, const QString &styleId, const office::wml::AbstractNum &def);
// Takes the style away (one step): its paragraphs keep their look, as a list of their own. False for no such style.
bool deleteListStyle(WriteDoc &doc, const QString &styleId);
// Puts the list items among the selected paragraphs on level 0 to 8.
void setListLevel(WriteDoc &doc, QTextCursor &c, int level);
// Set Numbering Value: the item the caret is in, and the items of its list after it, go on with the list above (`continuePrevious`, none when there is no list of the definition above: false), or
// begin a list of their own; with `value` the item has that number. False when nothing was done.
bool setNumberingValue(WriteDoc &doc, QTextCursor &c, bool continuePrevious, std::optional<int> value);
// ---- pasting list items: what becomes of the list paragraphs just pasted at [from, to) (the choices of the Paste Options button), as part of the paste's own step. Continue: the items of the kind of
// the list beside them are items of that list, at the depth they had, so the numbers go on through them; New: a list of its own that begins at 1; Merge: items of the list beside them, in its look
// (a level deeper keeps its depth). Nothing is done without a choice: a paste puts its list items in as they came. The list beside the paste is the paragraph before it, else the one after.
enum class ListPaste { Continue, New, Merge };
// How many paragraphs in [from, to) are list items that a paste put there (not the paragraph pasted into).
int pastedListItems(const WriteDoc &doc, int from, int to);
// Whether the paste has a list beside it that Continue and Merge go by, and the items are of its kind for Continue to mean anything.
bool listBesidePaste(const WriteDoc &doc, int from, int to);
void applyListPaste(WriteDoc &doc, QTextCursor &c, int from, int to, ListPaste how);
void applyParagraphStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId);
void applyCharacterStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId);
// Takes a character style off the characters that have it (their look goes back to the paragraph's).
void clearCharacterStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId);
// The style the first selected paragraph has (its id).
QString paragraphStyleAt(const WriteDoc &doc, const QTextCursor &c);
// The format with what `was` gave it (and it still has) taken for what `now` gives: the text keeps what it says itself, and follows a style that changed.
// While one of these is alive, a style that updates itself (w:autoRedefine) does not follow the formatting commands (for a command that formats many things at once: paint, clear).
class AutoRedefineOff {
public:
    AutoRedefineOff();
    ~AutoRedefineOff();
    AutoRedefineOff(const AutoRedefineOff &) = delete;
    AutoRedefineOff &operator=(const AutoRedefineOff &) = delete;
};
QTextCharFormat restyleCharFormat(const QTextCharFormat &f, const QTextCharFormat &was, const QTextCharFormat &now);

// The paragraphs that the selection touches (the one the cursor is in without one).
QVector<QTextBlock> selectedBlocks(const QTextCursor &c);

} // namespace jp::write
