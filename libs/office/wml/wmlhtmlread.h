#pragma once
// A web page read as a document: the words with headings, bold, italic, underline, strike-through, superscript and subscript, color, alignment, links, lists (real bulleted and
// numbered lists), pictures held in the page or in files beside it, and tables with joined columns. Nothing is fetched: a style sheet or script a page names is ignored, and no address of the
// network is opened. A page larger than
// kMostHtmlBytes is refused; tables nested deeper than kMaxTableDepth, and more than kMostHtmlBlocks paragraphs, are left out.

#include "wml/htmlguard.h"
#include "wml/wml.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace jp::office::wml {

constexpr int kMostHtmlBlocks = 200000;
constexpr int kMostHtmlImages = 500;       // pictures read from one page
constexpr int kMostHtmlLinks = 5000;       // links read from one page
constexpr qint64 kMostHtmlImageBytes = kMostGuardedPictureBytes;   // one picture, and (four times) all of them

// Whether the bytes begin like a web page (after a byte order mark and blanks: a doctype, or an html, head, or body tag).
bool looksLikeHtml(const QByteArray &bytes);
// The tables of a page, each as its rows of cell texts (a cell's text is its paragraphs, joined by a line break; a cell a neighbor spans over is empty), in the order they stand in the page.
// A table inside a table or a cell is not listed, and no more than kMostHtmlTables are: the rest are left out, with `tooMany` set. The same reader as readHtml (nothing is fetched), and the same limits
// on the page's size, depth, and cells; a page past one is refused with the reason in `error`, as is a page whose every table is larger than the cells a table may have.
constexpr int kMostHtmlTables = 64;
struct HtmlTable {
    QVector<QStringList> rows;
};
QVector<HtmlTable> readHtmlTables(const QByteArray &html, bool *tooMany = nullptr, QString *error = nullptr);
// Cells that a clipboard holds as a table (a spreadsheet's copy): the HTML when it is a table and nothing else, else the text when every line has tabs in it. Nothing when there are fewer than two cells,
// two lines of text, or when the HTML has anything but one table in it, or passes the limits of depth and cells above. The table is cut to kMostClipRows rows, kMostClipColumns columns, and kMostClipCellChars characters a cell (`truncated`),
// and no more than kMostClipChars characters of the text or kMostClipHtmlBytes of the HTML are looked at, so a hostile clipboard costs a bounded amount.
constexpr int kMostClipRows = 500, kMostClipColumns = 63, kMostClipCellChars = 4000;
constexpr int kMostClipChars = 1 << 20, kMostClipHtmlBytes = 2 << 20;
struct ClipTable {
    QVector<QStringList> rows;     // every row has as many cells as the widest
    bool truncated = false;
};
std::optional<ClipTable> clipTable(const QString &html, const QString &text);
// A look without a parse: whether the clipboard may hold cells (the HTML has a table in it, or the text has a tab and more than one line), for commands to be on or off by; clipTable says for sure.
bool mayBeClipTable(const QString &html, const QString &text);
// How many times clipTable has parsed a clipboard (the tests count what a command costs).
int clipTableParses();
// A page of the clipboard that has a table in it, as a small document: the page's words and lists, and each of its tables with the look the page gave it: each cell's bold, italic, underline,
// font, size, and color, its fill, its borders, its horizontal and vertical alignment, cells joined across and down, and the columns' widths where the page gives them (else the columns are
// even). The same guard as every page, and nothing is fetched. A table is cut to kMostClipRows rows, kMostClipColumns columns, kMostClipPageChars characters and kMostClipPageParagraphs paragraphs
// in all, and kMostClipLookCells cells in all, tables stand no more than kMaxTableDepth deep (`truncated`, and which of the three reasons); a picture in a cell is left out (`leftOutPictures`). False when the page has no table with two cells.
struct ClipPage {
    Document doc;
    bool truncated = false;        // anything was left out (one of the three reasons below)
    bool cutSize = false;          // a table had more rows, columns, or cells in all than the limits
    bool cutText = false;          // the words or paragraphs of the tables, all together, passed the limits below
    bool cutNesting = false;       // a table stood inside more tables than a document allows (kMaxTableDepth)
    bool leftOutPictures = false;
};
constexpr int kMostClipLookCells = 31500;       // cells of the page's tables together (a copy at the limits above is 500 rows of 63)
// The words and paragraphs inside all the page's tables, together (no single cell has a limit of its own: a page keeps its whole body in one cell). Real pages hold a few thousand characters
// and some hundreds of paragraphs (a copy at the cell limits has a paragraph in each cell); the page's size (kMostClipHtmlBytes) bounds the rest.
constexpr qint64 kMostClipPageChars = 1 << 20;
constexpr int kMostClipPageParagraphs = 100000;
// The tables are made no wider than `widthTwips` (the text width of the place they land in, in twentieths of a point): wider ones are scaled down, keeping the columns' proportions; columns the page gives no
// width are 1.5 inches each (less where the place is narrower), and a table in a cell fits that cell.
constexpr int kClipPageWidthTwips = 9360;
// When it is false, `why` says whether the page just has no table worth making (words), or has one that is past the limits of size (a page of more than kMostClipHtmlBytes, or past the guard's limits, or
// whose every table has more cells than kMostClipLookCells): the paste is words then, and says so.
enum class ClipRefusal { None, NoTable, TooLarge };
bool readClipPage(const QString &html, ClipPage *out, int widthTwips = kClipPageWidthTwips, ClipRefusal *why = nullptr);
// How many times readClipPage has parsed a clipboard (the tests count what a paste costs).
int clipLookParses();
// The page made into a new document (newDocument()'s styles and page); false, with the reason, when it is too large.
// A picture is read only from a data: address, or from a file under `baseDir` (the page's own folder; empty: no files) that a relative address names (never a file: address), and no
// address of the network is ever opened; a link is kept when it goes to http, https, or mailto.
bool readHtml(const QByteArray &html, Document *out, QString *error = nullptr, const QString &baseDir = QString());

} // namespace jp::office::wml
