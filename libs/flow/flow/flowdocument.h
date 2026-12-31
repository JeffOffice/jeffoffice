#pragma once
// A document that flows through pages made as its text fills them: the sections that say what the pages are like (their size,
// margins, and columns), and the one story that has all the text, as a text box's story in JeffPub is (libs/text's text properties).
// The Paginator (paginator.h) lays the story out in pages.

#include "core/itemsfwd.h"
#include "flow/tabledata.h"
#include "text/textengine.h"

#include <QColor>
#include <QMarginsF>
#include <QPolygonF>
#include <QChar>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QTextCharFormat>
#include <QTextFormat>
#include <QVector>
#include <memory>
#include <optional>

class QTextDocument;
namespace jp { class Document; }

namespace jp::flow {

// Paragraph properties that only a flowing document has. The page's flow also reads libs/text's keep with next (tp::KeepWithNext), keep
// lines together (tp::KeepTogether), and widow and orphan control (tp::WidowControl), and Qt's own page break policy: a paragraph that
// always starts a page has QTextFormat::PageBreak_AlwaysBefore, one that always ends a page PageBreak_AlwaysAfter.
namespace fp {
enum : int {
    // bool: the last paragraph of a section. The pages of the next section follow, from a page of their own.
    SectionBreakAfter = QTextFormat::UserProperty + 300,
    // int: the key of the record (FlowDocument::tables) of the table cell the paragraph is in; none (0) for a paragraph that is not in a table.
    Cell = QTextFormat::UserProperty + 302,
    // int, of a character: the object (FlowDocument::objects, counted from 1) that is set on the page where the character is.
    AnchorId = QTextFormat::UserProperty + 301,
    // int: the key of the frame (FlowDocument::frames, from 1) that the paragraph is a part of: it and the paragraphs next to it with the same key are a frame, set at a place of
    // its own on the page of the paragraph after them (the paragraphs also have tp::OutOfLayout, so that the text engine leaves them out of the text); none (0) for the rest.
    Frame = QTextFormat::UserProperty + 303,
    // double: the paragraph's first line is no higher on the page than this many points from the page's top (a word processor's field that sets text at a place); where it would be
    // higher, the text is moved down to the place, and what follows it with it.
    AdvanceTop = QTextFormat::UserProperty + 304,
    // bool: the paragraph has no line numbers, and its lines are not counted for the others' (w:suppressLineNumbers).
    SuppressLineNumbers = QTextFormat::UserProperty + 305,
};
} // namespace fp

// What a section's header or footer holds on its first page, its odd pages, and its even pages: a story each, or none. (A reader gives a section the
// stories of the section before for the slots it states none of: the file's rule.) The pages draw them at the section's header and footer distances,
// and the text area gives way to one that is taller than its margin leaves room for.
struct HeaderFooter {
    std::shared_ptr<QTextDocument> first, odd, even;
    // By slot: 0 the ordinary (odd) pages', 1 the first page's, 2 the even pages'.
    std::shared_ptr<QTextDocument> &slot(int index) { return index == 1 ? first : index == 2 ? even : odd; }
    const std::shared_ptr<QTextDocument> &slot(int index) const { return index == 1 ? first : index == 2 ? even : odd; }
};

// A picture, rule, box, or text box that is set at a place on the page its anchor (a character in a story, fp::AnchorId) is on, rather than in a line:
// where it goes is worked out when the page is made. The item has its size and look; the page gives it its place (and a picture its data).
struct FloatingObject {
    // What a position is measured from. The margin areas (the strip between the page's edge and the margin, on the side or at the top or foot) are for an object set
    // in the margin: Inside and Outside are the left and right strips across, and the top and foot ones down.
    enum class Rel { Margin, Page, Column, Paragraph, Line, Character, LeftMargin, RightMargin, TopMargin, BottomMargin, InsideMargin, OutsideMargin };
    // Inside and Outside are the side of the binding and the side away from it, by the page's number: ECMA-376 part 1, 17.18 (the values `inside` and `outside` of the horizontal
    // alignments and of the relative bases): the left and the right on a page that has an odd number, the right and the left on an even one, whether or not the margins are mirrored.
    enum class Align { None, Start, Center, End, Inside, Outside };
    // How the text goes round it: not at all (it is behind the text or over it), round a rectangle (Tight is Square until the contours are read), or only above and below.
    enum class Wrap { None, Square, Tight, TopBottom };
    // Where the text goes beside a Square or Tight wrap: on both sides, or only the left, only the right, or the larger of the two.
    enum class Side { Both, Left, Right, Largest };
    ItemPtr item;                           // a PictureItem, ShapeItem, LineItem, or TextItem
    int image = -1;                         // a picture's place in FlowDocument::images
    int fillImage = -1;                     // a picture that fills a box or a text box, stretched over it: its place in FlowDocument::images
    std::shared_ptr<QTextDocument> story;   // a text box's text
    QMarginsF insets{7.2, 3.6, 7.2, 3.6};   // of a text box
    int linkId = -1, linkSeq = 0;           // a text box in a chain of linked boxes: the chain's number (-1: none) and its place in it (0 holds the words, which go on in 1, 2, ...)
    Rel hRel = Rel::Column, vRel = Rel::Paragraph;
    Align hAlign = Align::None, vAlign = Align::None;
    double dx = 0, dy = 0;                  // from where it is measured (a line's ends are in the item's p1 and p2, from there too)
    bool behind = false;                    // behind the text
    int z = 0;                              // above (or under) the other objects of its place: the page draws them in this order
    Wrap wrap = Wrap::None;
    Side side = Side::Both;
    QMarginsF gap;                          // the room the text round it leaves
    bool overlap = true;                    // a table set at a place: it may be over another such table (false: the later of two that would overlap is moved down below the earlier)
    QPolygonF outline;                      // a Tight wrap's outline (core/wrapoutline.h): shares of its frame; empty for the frame itself
    int next = 0;                           // the one after it at the same anchor (counted from 1), or none
    // A frame: the paragraphs of the story that have its key (fp::Frame) are its text. `item` is a TextItem and `story` is not given: the paginator makes both from the paragraphs,
    // at the width `frameWidth` says (0: as wide as the column, or as the longest line of the text if the frame shrinks) and the height the text asks (`frameHeight` is the least of it, or all of it).
    int frame = 0;
    double frameWidth = 0, frameHeight = 0;
    bool frameExactHeight = false;
    // A frame with no width of its own is as wide as the column; one that shrinks (a drop cap) is as wide as its longest line.
    bool frameShrinks = false;
};

// The most text boxes a chain of linked boxes has (a file that says more has the rest as boxes of their own).
constexpr int kMostLinkedBoxes = 64;

// A picture's bytes, shared by every page that shows it (a page of the document holds a copy of the reference).
struct FlowImage {
    QByteArray bytes;
    QString format;
    bool graphic = false;   // an SVG graphic: drawn as vectors on the screen too, placed in its frame as its preserveAspectRatio says (the PNG beside it in the file is for other programs)
};

// What the id of an inline picture begins with, until a page changes it to the picture's id in the page's own document.
inline const QLatin1String kFlowImagePrefix("flow-img:");

// The character in a story that ends the page. A paragraph that holds one is still one block: the text engine ends the line with it (as it does
// with U+2028), and the paginator ends the page after that line, so the rest of the paragraph is the first lines of the next page (that it
// "continues" is only that its next line is its line 1, never stored). A paragraph that ends with one leaves the next paragraph at the top of the
// next page, with no empty line before it; one at the end of the last paragraph makes no page of its own.
constexpr QChar kPageBreak = QChar(0x000C);
// A column break (the text engine sends what follows it to the next column; in the last column of a page, that is the next page).
constexpr QChar kColumnBreak = QChar(0x000E);

// The most columns a page has (a section that asks for more has this many).
constexpr int kMostColumns = 32;

// The lines round a section's pages (a word processor's page borders).
struct PageBorders {
    struct Side {
        enum class Line { Single, Double, Dotted, Dashed, Raised, Sunken };   // Raised and Sunken: the 3-D kinds (two tones, light and dark on opposite sides)
        bool present = false;
        double width = 0.5;                  // points (of one line, for a double border)
        double space = 0;                    // from the edge the border is measured from (the page's, or the text's) to the line's outer edge
        QColor color{Qt::black};
        Line line = Line::Single;
        bool art = false;                    // a pattern of little pictures: drawn as a plain line
        bool shadow = false;                 // a bar of shadow along the side's outer edge (drawn on the right and the bottom only)
    };
    enum class Show { All, FirstPage, NotFirstPage };   // the pages of the section that have them
    Side top, left, bottom, right;
    bool fromPage = false;                   // measured from the page's edge; else from the text area's (with the header and the footer inside)
    Show show = Show::All;
    // The shadow of the sides that have one: its color, and how far it reaches across and down, in points (negative: to the left and up). The usual is a black bar, 3 points, down and across.
    QColor shadowColor{Qt::black};
    double shadowX = 3, shadowY = 3;
    bool any() const { return top.present || left.present || bottom.present || right.present; }
};

// Pages alike: a run of the document's pages from one section break to the next.
struct Section {
    enum class Orientation { Portrait, Landscape };

    QSizeF paper{612, 792};                  // the paper as it comes, upright (Letter)
    Orientation orientation = Orientation::Portrait;
    QMarginsF margins{72, 72, 72, 72};
    int columns = 1;
    double columnGap = 36;                   // between columns
    // Columns of unequal widths, when the file states them (one for each column, as many as `columns`, with the space after each: the last one's is not used); empty for equal columns.
    QVector<double> columnWidths, columnSpaces;
    bool columnLine = false;                 // a line between the columns (w:cols w:sep)
    HeaderFooter header, footer;
    double headerDistance = 36, footerDistance = 36;   // from the page's edge
    bool differentFirstPage = false;         // the first page uses the header and footer's first slot
    bool differentOddEven = false;           // odd and even pages use their own slots
    // The section begins on the page the one before ends on (a continuous section break) when the two have the same paper, turned the same way, whatever their
    // margins; any other begins a page of its own. (The top and bottom margins are the page's, of the page it begins at the top of. With other side margins or
    // other columns it begins below the text of the one before, as the page's text area is of the first's above and the second's below; the same sides and columns,
    // and it is the same text area.)
    bool continuous = false;
    // The section begins on the next odd (or even) page: when the page it would begin has the other number (as the page numbers go on, whatever the section restarts them at), a
    // blank page, one of the section before's, is left before it. (A continuous section has no page of its own to ask this of.)
    enum class Parity { Any, Odd, Even };
    Parity startParity = Parity::Any;
    // Where the text of a page stands between the top and bottom margins (w:vAlign): at the top, in the middle, with the free height spread between its paragraphs, or at the bottom. A page
    // that a break ends before it is full (not the section's last) stays at the top.
    enum class PageAlign { Top, Center, Justified, Bottom };
    PageAlign pageAlign = PageAlign::Top;
    // The printer tray each page of the section is printed from (w:paperSrc): the first page's and the other pages'. A printer-specific number whose standard meanings are in
    // libs/shell/app/papertray.h; none: not stated, and the printer picks.
    std::optional<int> firstPageTray, otherPageTray;
    bool sameSheetAs(const Section &o) const { return paper == o.paper && orientation == o.orientation; }
    bool sameColumnsAs(const Section &o) const { return columns == o.columns && columnGap == o.columnGap; }
    bool sameSidesAs(const Section &o) const { return margins.left() == o.margins.left() && margins.right() == o.margins.right(); }
    bool samePageAs(const Section &o) const { return sameSheetAs(o) && sameColumnsAs(o) && sameSidesAs(o); }
    PageBorders pageBorders;                 // the lines round its pages
    std::optional<int> firstPageNumber;      // the number the section's first page has (0 is a number; none: it goes on from the section before)
    QString pageNumberFormat;                // "", "roman", "ROMAN", "alpha", or "ALPHA" (the fields' own)
    // The section's page numbers carry the number of a chapter (w:chapStyle): the heading style of that level (1 to 9) whose paragraph's number is the page's chapter (the last of
    // them on the page, else the nearest before it), and what stands between it and the page's number ("-" when empty). 0: none.
    int chapterStyle = 0;
    QString chapterSeparator;
    // Line numbers in the margin (w:lnNumType): a number for every `countBy` lines of the section's text (0: none), counted from `start` (the first line's number), `distance` points
    // left of the column (0: the usual), in `format`; they begin again at each page, at each section's first line, or never (the count goes on from the last line counted before
    // the section, if any, and the section's start counts only where there is none).
    struct LineNumbers {
        int countBy = 0, start = 1;
        double distance = 0;
        enum class Restart { NewPage, NewSection, Continuous } restart = Restart::NewPage;
        QTextCharFormat format;
    } lineNumbers;

    // The header and footer story a page uses, or none: the first page's of the section when the section asks for one and it is the section's
    // first page, else the even pages' when it asks for those and the page's number is even, else the odd pages' (the ordinary one).
    const QTextDocument *headerFor(bool firstOfSection, int pageNumber) const;
    const QTextDocument *footerFor(bool firstOfSection, int pageNumber) const;
    // Which slot (0 ordinary, 1 first page, 2 even pages) a page of the section uses, by the same rule.
    int slotFor(bool firstOfSection, int pageNumber) const;

    int columnCount() const;                 // `columns`, from 1 to kMostColumns
    QSizeF pageSize() const;                 // as the paper is turned
    QRectF content() const;                  // the text area, in page coordinates
    double columnWidth() const;              // the first column's
    QRectF columnRect(int column) const;     // a column of the text area, in page coordinates
};

class FlowDocument {
public:
    FlowDocument();
    ~FlowDocument();
    FlowDocument(const FlowDocument &) = delete;
    FlowDocument &operator=(const FlowDocument &) = delete;

    // The text of the whole document, a paragraph for each paragraph. Edit it as any story (the Paginator is told).
    QTextDocument *story() const { return m_story.get(); }
    // Takes a story in place of the one it has (for a private copy of a header's or footer's story, which has tables to be laid out; no paginator watches it).
    void adoptStory(std::unique_ptr<QTextDocument> story) { m_story = std::move(story); }

    // The sections in order (always at least one). A paragraph with fp::SectionBreakAfter ends a section: the one after it is in the
    // next, and the paragraphs after the last such break are in the last section (a break past the last section ends it again).
    QVector<Section> sections;
    const Section &section(int index) const;

    // The cells of the tables in the story (a table is paragraphs that have a cell's key; see tabledata.h).
    TableStore tables;
    // The objects set at places (FloatingObject), and the pictures they and the text hold (an inline picture is a tp::InlineObject whose picture is
    // "flow-img:" and a place in `images`, which a page changes to the picture's Id in the page's own document).
    QVector<FloatingObject> objects;
    QVector<FlowImage> images;
    // The frames of the story (fp::Frame): the object (from 1) that each is, by its key from 1.
    QVector<int> frames;
    // Colors, fonts, and the default tab stop the text is laid out with.
    LayoutEnv env;
    // What fields read (page numbers, notes); none by default.
    const FieldSource *fields = nullptr;
    // What a header's or footer's field that shows a paragraph style's text (STYLEREF) is on a page: the source answers from the story (none: the field shows the result the file had).
    const FieldSource *styleRefs = nullptr;
    // The notes' numbers begin again at 1 in each section (a word processor's option), where they go on through the document otherwise.
    bool restartNotesInSections = false;
    // The page number and the count of pages that the fields in the cells of tables show (a header's or footer's tables are laid out for the page they are on).
    int fieldPageNumber = 1, fieldPageCount = 1;
    // Automatic hyphenation (off, as a word processor's is).
    bool hyphenate = false;
    double hyphenZone = 18;
    int hyphenLimit = 0;   // the most lines in a row that may end in a hyphen (0: no limit)
    bool hyphenateCaps = false;   // words in capitals are hyphenated too (not by default: a slide's or a page's words in capitals stay whole)
    // The color the pages are filled with (a word processor's page color); none (invalid) by default.
    QColor pageColor;
    // The paragraph mark after a page break character that ends a paragraph goes to the page after the break, where it makes an empty line before the next
    // paragraph (a word processor's option, which its recent files always have); otherwise it stays with the break, and the next paragraph is the top of the page.
    bool markFollowsBreak = false;
    // The paragraph that begins with a page break has its space before again at the top of the page after the break (off where the file says to suppress it, as the 2003 program's does).
    bool spaceBeforeAfterBreak = true;
    // Facing pages (a word processor's mirrored margins): a section's left and right margins are its inside and outside, so a page that has an even number has the right margin on its
    // left and the left on its right.
    bool mirrorMargins = false;
    // Widow and orphan control, for paragraphs that ask for it (tp::WidowControl): the fewest lines of a paragraph to leave at the foot
    // of a page, and to take to the top of the next. (The text engine keeps two: more than that is asked for here.)
    int widowLines = 2, orphanLines = 2;
    // How many lines of a paragraph that goes on from the page before are laid out again with the page, to set the page as the whole
    // text sets it (tab stops, right-to-left text). Where a paragraph has more lines before the page, the page lays out the rest of it as a
    // paragraph of its own, and a paragraph of many pages costs each page no more than any other.
    int exactLines = 100;

private:
    std::unique_ptr<QTextDocument> m_story;
};

// Makes the story say what an edit changed (QTextDocument::contentsChange): Qt's documents do so only with a layout, and this one lays out nothing. For a story that is edited
// but not laid out by Qt (the body's is made so; so is a header's or a footer's that a person edits).
void watchEdits(QTextDocument *story);

// A copy of a story for a page. (Qt's own copy leaves the first paragraph, when it is empty, without its formatting: its line height, and the size of
// its mark, so it is as tall as the document's default font makes it.)
std::unique_ptr<QTextDocument> cloneStory(const QTextDocument *story);

// Gives a page document the word processor's layout settings that this document's pages have (its colors, fonts, tab stops, and the line rules): the pages are made with it, and so
// is the measure of a box's words, which must come out as the page lays them.
void applyWordEnv(Document &d, const FlowDocument &f);

// The height (turned words: the width) that the words of the text box or shape that the object `head` (counted from 1) of the document holds need, as the page sets them, in points;
// -1 when it holds none, is one of a chain of linked boxes, or has a table in it (those are not fitted).
double boxWordsNeed(const FlowDocument &f, int head);

} // namespace jp::flow
