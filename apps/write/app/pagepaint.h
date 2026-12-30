#pragma once
// Drawing a page of the document: one page the paginator made, with the page layer's renderer. The page view, the print and PDF
// output, and the screenshots all draw through this.

#include "flow/paginator.h"
#include "render/renderer.h"

#include <functional>

class QPainter;
class QTextDocument;

namespace jp {
class GrammarCheck;
}

namespace jp::write {

// How many bands of a search the pages' painting has looked at (for tests of what a paint costs).
qint64 bandsVisitedForTest();


class SpellCheck;
class WriteTagger;

// A content control that is drawn with a box: the places of its first and last atoms, whether the caret is in it (its box is outlined and its title is on a tab above), and its title.
// How wide the button at the end of a repeating section is, in points (the page view finds a click on it by the same number).
constexpr double kAddButtonWidth = 14;

struct ControlMark {
    int from = 0, to = 0;
    bool focus = false;
    bool add = false;   // a repeating section: its end has a button that adds an item
    QString title;
};

struct PageDrawing {
    int selectionFrom = -1, selectionTo = -1;   // the selected text, as positions in the document
    QVector<QPair<int, int>> selectionMore;      // more selected stretches (several selections at once), likewise
    bool shadeFields = false;                    // fields shaded (screen only)
    bool marks = false;                          // paragraph marks, tabs, and spaces drawn
    int markKinds = tp::special::All;            // which of them (tp::special bits)
    bool drawings = true;                        // shapes, text boxes, and pictures that float are drawn (off: left out; the page's text is laid out as it was)
    bool output = false;                         // a printer or a PDF: no screen-only marks
    TextOutput textOutput = TextOutput::Picture;
    int pageCount = 1;
    bool grayscale = false;
    WriteTagger *tagger = nullptr;               // a tagged PDF: what the page draws is marked (app/writetags.h)
    bool flattenTransparency = false;            // a PDF/A file: see-through objects are drawn as opaque pictures of what they lie on
    double maxImageDpi = 0;                      // a PDF of minimum size: pictures are downsampled to this many pixels to the inch (0: as they are)
    bool filtersLater = false;                   // the window: a picture whose filters are not done is drawn as it is (or a flat patch, for those that hide it) and the window draws again when they are (print, PDF, and pictures of the page always wait)
    QTransform onSheet;                          // a printed envelope turned for the way it is fed: where the page's points go on the sheet (the identity for any other page)
    bool draft = false;                          // Draft view: the header and footer are left out (the page is not drawn with its edges)
    bool gridlines = false;                      // the edges of the cells of tables drawn as faint dotted lines, where the table has no line of its own (on the screen only)
    // The misspelled words get a red wave under them on the screen (never in a proof, a printer, or a PDF, which set `output`). `typingAt` is the caret
    // while a word is being typed: that word is left alone until the caret moves on.
    SpellCheck *spelling = nullptr;
    // Grammar and style issues get a blue dotted line, on the screen only (the text of the page: not yet its tables, headers, and footers).
    GrammarCheck *grammar = nullptr;
    int typingAt = -1;
    const QVector<QPair<int, int>> *found = nullptr;   // the words the Find pane found, as positions in the document (screen only)
    // The words it found in the story of a header, a footer, or a note (given the story as the page's boxes name it), as positions in that story (screen only).
    std::function<QVector<QPair<int, int>>(const QTextDocument *)> foundIn;
    // A header or footer is being edited: its story (the text of the page dims, and the boxes of the headers and footers do not), the selection in it, its misspelled words (its
    // own check, and the caret's place while a word is typed), and which of the two it is, for the label on its edge.
    const QTextDocument *editedStory = nullptr;
    int editSelFrom = -1, editSelTo = -1;
    SpellCheck *editSpelling = nullptr;
    int editTypingAt = -1;
    bool editFooter = false;
    bool hideBody = false;     // the header or footer is edited with "Show Document Text" off: the page's own text is covered, not dimmed
    QColor pageColor;          // (what covers it: the page's color, white where it has none)
    const QVector<ControlMark> *controls = nullptr;   // the content controls of the text that are drawn with a box (screen only)
    const QVector<ControlMark> *parts = nullptr;      // the parts of the text that everyone may edit, shaded green until a protection holds the rest (screen only)
    const QVector<ControlMark> *fields = nullptr;     // the fields of the text that are shaded gray: all of them, or the one the caret is in (screen only)
    bool editIsNote = false;   // the edited story is a footnote's (its box is among the page's notes; the text of the page is not dimmed)
};

// How many anchors the paints of pages have looked at so far (the page's own story holds the text of that page only; a test counts them).
int anchorsExaminedByPagePaint();

// Paints the page in its own coordinates (points from its top left corner) on the painter.
void paintPage(QPainter *p, flow::MaterializedPage &page, LayoutCache *layouts, const PageDrawing &drawing);

// A test's way to see which pages are drawn and how: called by paintPage with each page and its drawing (null to stop).
void setPaintObserver(const std::function<void(const flow::MaterializedPage &, const PageDrawing &)> &observer);

} // namespace jp::write
