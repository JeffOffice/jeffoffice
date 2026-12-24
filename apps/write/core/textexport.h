#pragma once
// Save as plain text: the words of the document with no formatting, in the encoding the person chooses and with the line ends the system they are going to expects. Hidden text and the text a
// tracked deletion hides are left out, as are pictures and other objects; a line break inside a paragraph is a line end, as a paragraph end is.

#include "core/writedoc.h"

namespace jp::write {

enum class TextEncoding { Utf8, Utf8WithMark, Utf16, Latin1, Ascii, Utf16Be, CodePage };   // CodePage: one of textCodePages(), by number
enum class LineEnds { Unix, Windows, ClassicMac };   // LF, CR LF, and CR

// The document's text as the file would hold it. `lost`, if given, gets how many characters the encoding can't hold (each is written as a question mark).
// With `atLines`, a line end also comes where each laid-out line of a body paragraph ends (laidOutText); `pagesCut`, if given, says whether the document had more pages than were read.
QByteArray plainTextFile(WriteDoc &doc, TextEncoding encoding, LineEnds ends, int *lost = nullptr, int codePage = 1252, bool atLines = false, bool *pagesCut = nullptr);

// The text itself, before the encoding (paragraphs separated by line feeds).
QString visibleText(WriteDoc &doc);

// The same text with a line feed at the end of each line of the pages as laid out with hidden text, tracked markup, and field codes not shown. The lines are read from the pages' own
// layout, a page at a time (none is laid out again for a paragraph), and not past kMostLinePages pages (`pagesCut`): the rest of the paragraphs, and any paragraph whose lines the pages do
// not give whole (a table's cell, a text frame), have one line each. The spaces at a line's wrap are left out; a line that ends where the page draws a hyphen ends with a hyphen.
constexpr int kMostLinePages = 20000;   // (real documents run to a few thousand pages)
QString laidOutText(WriteDoc &doc, bool *pagesCut = nullptr);

// The kinds of text the document has that a plain text file does not hold (the file is the body's words; the paragraphs of a frame are among them): so that the person can be told.
struct LeftOutOfText {
    bool footnotes = false, headersAndFooters = false, textBoxes = false, comments = false;
    bool any() const { return footnotes || headersAndFooters || textBoxes || comments; }
};
LeftOutOfText leftOutOfText(WriteDoc &doc);

// The code pages a text file can be read and written in, as {number, label}: the Windows, DOS, ISO 8859, and Mac single-byte pages, and the East Asian double-byte ones.
struct TextCodePage {
    int number;
    const char *label;   // (marked for translation under "jp::write::TextFile")
};
const QVector<TextCodePage> &textCodePages();

// Whether a page can be written here (the single-byte ones always; a double-byte one where the system or Qt converts to it).
bool canWriteCodePage(int codePage);

// How a text file was found to be written: its encoding, its page (for CodePage), and its line ends.
struct TextForm {
    TextEncoding encoding = TextEncoding::Utf8;
    int codePage = 1252;
    LineEnds ends = LineEnds::Unix;
    bool lineBreaks = false;   // a line end at each laid-out line, not only at each paragraph end (Save as Plain Text; a file read does not say)
};

// The form of the bytes of a text file: a byte order mark says UTF-8 or UTF-16; else valid UTF-8 is UTF-8, and anything else is in `fallbackPage` (the Windows page of the person's
// language when none is given). The line ends are the first line's, LF if the file has just one line.
TextForm detectTextForm(const QByteArray &bytes, int fallbackPage = 0);

// The characters of the bytes in the form (the byte order mark dropped); every line end, CR LF or CR alone, is a line feed. Empty bytes are an empty string.
QString decodeTextFile(const QByteArray &bytes, const TextForm &form);

// Whether the bytes are plain text and not a package or other binary file: no NUL bytes (but UTF-16 with its mark, which has them), and none of the signatures of a ZIP, a compound file,
// a PDF, or an RTF file.
bool looksLikePlainText(const QByteArray &bytes);

} // namespace jp::write
