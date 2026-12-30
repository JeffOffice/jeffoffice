#pragma once
// The dialog boxes that are JeffWrite's own: Font, Paragraph, and Zoom.

#include <QList>
#include <QSizeF>
#include <QString>
#include <QVector>

class QTextCursor;
class QWidget;

namespace jp::write {

class PageView;
class WriteDoc;
struct Source;
struct FormatFilter;

// The four boxes below are for the selection of `cursor`; given the view, for every range selected in it (PageView::forEachRange): a value the ranges do not share is shown as
// blank, or partly checked, and what is chosen goes to each range, as one step.
// The font, style, size, color, underline (its style and color), and effects of the characters the cursor selects (of the text typed next, with none
// selected). What the person changed is given to the characters as one step that undoes; what they left alone stays as it was in each of them.
void fontDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view = nullptr);
// Tabs: the tab stops the paragraphs selected share (position, alignment, and leader; Set, Clear, and Clear All), given to them all when OK is clicked after a change.
void tabsDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view = nullptr);
// Alignment, indents, spacing, and line spacing of the paragraphs the cursor selects (those it changes, and only those the person changed).
void paragraphDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view = nullptr);
// Find > Format > Paragraph and Tabs: each shows the paragraph (or tab stop) choices of `filter` and, when OK is clicked, puts the new ones in it (clamped to what the boxes take) and returns true.
bool findParagraphDialog(QWidget *parent, FormatFilter *filter);
bool findTabsDialog(QWidget *parent, FormatFilter *filter);
// Borders and Shading of paragraphs: which sides have a line, its style, width, color, and distance from the text, and the fill; false when canceled. One step of the history.
bool paragraphBordersDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, PageView *view = nullptr);
// The Page Setup dialog for the section `section`: margins and gutter, orientation, paper size, and layout (how the section starts, a different first page, different odd and even
// pages, and the header and footer distances), applied to the section or to the whole document when it is accepted, as one step that undoes. Only what the person changed is applied.
// With a cursor the choice "This point forward" is offered too (a continuous section break goes in at the cursor). Returns whether anything was applied.
bool pageSetupDialog(QWidget *parent, WriteDoc *doc, int section, QTextCursor *cursor = nullptr);
// The sizes of the standard paper list (the Size menu's and the Page Setup list's), upright in points: the printer's own sizes are those that are none of these.
QList<QSizeF> standardPaperSizes();
// More Columns: the number of columns (up to 32), equal widths or each column's own width and space, a line between, and presets (One, Two, Three, Left, Right); applied to the
// section or the whole document as one step that undoes. Returns whether anything was changed.
bool columnsDialog(QWidget *parent, WriteDoc *doc, int section);
// Line Numbers: on or off, start at, count by, distance from the text, and when the numbers begin again; for the section or the whole document.
bool lineNumbersDialog(QWidget *parent, WriteDoc *doc, int section);
// Insert Alignment Tab: where the text after the tab goes (left, center, or right), what it is measured from (the margins or the indents), and the leader before it; taken from and put
// back in the arguments ("left"|"center"|"right", "margin"|"indent", and "none"|"dot"|"hyphen"|"underscore"|"middleDot"). False if canceled.
bool alignmentTabDialog(QWidget *parent, QString *alignment, QString *relativeTo, QString *leader);
// Layout > Hyphenation > Hyphenation Options: the zone (in points) and the most lines in a row that may end in a hyphen (0: no limit), taken from and put back in the arguments. False if canceled.
bool hyphenationDialog(QWidget *parent, double *zone, int *limit);
// Page Borders: which sides, the line (style, width, color), its distance, where it is measured from, and the pages that have it; for the section or the whole document.
bool pageBordersDialog(QWidget *parent, WriteDoc *doc, int section);
// Page Number Format: the look of the number, the chapter number before it, and where the numbering starts; for the section or the whole document. Returns whether anything was changed.
bool pageNumberFormatDialog(QWidget *parent, WriteDoc *doc, int section);
// Design > Watermark > Custom Watermark: the words, font, size, color, and layout; puts the watermark in the headers (Cancel, or no words, changes nothing).
bool watermarkDialog(QWidget *parent, WriteDoc *doc);
// Insert > Drop Cap > Drop Cap Options: none or dropped, a font, the lines it drops, and the letters; set on the paragraph the cursor is in.
bool dropCapDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor);
// Date and Time: a list of ways to write today's date and the time, put in as the text of the moment or as a field that updates (F9, and when the document is opened). Returns whether the
// text was changed.
bool dateTimeDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Hyperlink: the address (a web or email address) or the bookmark a link goes to, the words it shows, and a screen tip; for a link the caret is in it edits, and Remove Link takes it off.
// OK stays open, saying why, until the link can be made. Returns whether the text was changed.
bool linkDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Create New Style from Formatting (`modifyId` empty: it begins with the look of the selection, and the style made is given to the selection) and Modify Style (the style `modifyId`):
// name, kind, what it is based on, the style that follows it, font, paragraph look, whether it is in the gallery, and whether it updates itself. OK makes or changes the style as one
// step that undoes; a name or a base that is refused keeps the dialog open and says why. Returns whether a style was made or changed.
// Manage Styles: which styles are recommended (in the gallery), which are hidden, and their order in the lists, for every style the document has; applied as one step on OK.
void manageStylesDialog(QWidget *parent, WriteDoc *doc);
// Export Styles (from Manage Styles): the styles to check and the template file to write them to. False if canceled or it failed.
bool exportStylesDialog(QWidget *parent, WriteDoc *doc);
// Import Styles: the styles of another document in a list to check, copied into this one as one step. False when none was imported (the person cancelled, or checked none).
bool importStylesDialog(QWidget *parent, WriteDoc *doc, const WriteDoc &other);
bool styleDialog(QWidget *parent, WriteDoc *doc, QTextCursor *cursor, const QString &modifyId = QString());
// Go To: a page, section, line, bookmark, footnote, or heading by number or name; the caret is put there. Returns whether it went anywhere.
bool goToDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Bookmark: add the name typed at the selection, delete one, go to one, sort the list by name or by place, and show the hidden ones. Returns whether the text was changed or the caret moved.
bool bookmarkDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Cross-reference: a heading, bookmark, footnote, endnote, numbered item, or caption, shown as its text, number, page, or "above" or "below", inserted at the caret (as a link or not).
bool crossReferenceDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Field: a field of the list and its code to be edited; OK puts it at the caret with the result worked out.
bool fieldDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Asks for the new code of a field (its code now is shown); the new code, empty if canceled.
QString editFieldDialog(QWidget *parent, const QString &code);
// Table of Contents: the levels, whether page numbers show and line up at the right, the leader, and whether lines are links; OK puts the table at the caret.
bool tableOfContentsDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Update Table of Contents: page numbers only, or the entire table. Returns 0 for neither (canceled), 1 for page numbers only, and 2 for the entire table.
int updateTableDialog(QWidget *parent);
// Mark Table of Contents Entry: the entry's text, its level, and the table it is for; puts a table entry field at the caret.
bool tocEntryDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Insert Caption: the label, the text, above or below, with the chapter number or without the label; puts the caption next to the selection.
bool captionDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Table of Figures: the caption label and the form of the table; puts it at the caret.
bool tableOfFiguresDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Mark Index Entry: the main entry and subentry, the page (current, a range from a bookmark, or a cross-reference), and the look of the number; Mark or Mark All.
bool markIndexEntryDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Index: columns, tab leader, headings, and indented or run-in; puts an index at the caret.
bool indexDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Mark Citation (for a table of authorities): the long and the short citation and the category.
bool markCitationDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// Table of Authorities: the category (or all), passim, headings, and the tab leader.
bool tableOfAuthoritiesDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// One source (its type, authors, and the values its type asks for), made or changed in `source`; `others` are the tags that are taken. Returns false if canceled.
bool sourceDialog(QWidget *parent, Source *source, const QVector<Source> &others);
// The Source Manager: the master list the documents share beside this document's own list, with copy, delete, edit, and new. Returns whether the document's list changed.
bool manageSourcesDialog(QWidget *parent, WriteDoc *doc);
// Insert Citation: pick a source (or make one), the pages, and what to leave out; puts a citation at the caret.
bool insertCitationDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// The style citations and the bibliography are shown in. Returns whether it changed.
bool citationStyleDialog(QWidget *parent, WriteDoc *doc);
// Footnote and Endnote options: how each kind of note is numbered (format, start, and when the numbers begin again) and where the endnotes are set. What is chosen is set in the document
// (WriteDoc::setNoteSettings); `endnotesChanged` says whether the endnotes' were, which the document has to be read again for. Returns false if canceled or nothing changed.
// With `insertion`, the box also offers a note to insert at the caret (a footnote or an endnote, with a mark typed in it or picked from the symbols, or numbered where there is none):
// `insertion->insert` is set when Insert was chosen, after the settings were made.
struct NoteInsertion {
    bool insert = false;
    bool endnote = false;
    QString mark;
};
bool notesOptionsDialog(QWidget *parent, WriteDoc *doc, bool *endnotesChanged, NoteInsertion *insertion = nullptr);
// References > Convert: all footnotes to endnotes, all endnotes to footnotes, each to the other, or just the note the caret is in. True where notes were converted.
bool convertNotesDialog(QWidget *parent, WriteDoc *doc, PageView *view);
// References > Separators: the line between the text and the notes, the line above a note that goes on, and the words below it, for the footnotes and the endnotes. `endnotesChanged` is
// set where an endnote's was changed (the window then reads the document again from what it would save).
bool noteSeparatorsDialog(QWidget *parent, WriteDoc *doc, bool *endnotesChanged);
// The alt text of a picture: a description for people who can't see it. Returns false if canceled; `alt` is what to keep.
bool altTextDialog(QWidget *parent, QString *alt);
// The zoom: a percent, the width of the page, the whole page, or several pages across.
void zoomDialog(QWidget *parent, PageView *view);

} // namespace jp::write
