#pragma once
// OpenDocument text (.odt, and the flat XML form .fodt), turned into the package of a .docx and back, so that the word processor's one document model reads and writes both.
//
// Read: toDocxPackage() makes the parts of a .docx from the package (content.xml, styles.xml with its master pages, and meta.xml): paragraphs, headings, spans, the paragraph and
// text properties of automatic and named styles (a style's parent is the style it is based on), lists and their numbering, tables (merged cells, column widths, borders,
// backgrounds, nested tables), sections and columns, page layouts, headers and footers (first, left, and right), footnotes and endnotes, fields (page number, page count, title,
// author, file name, cross-references, sequences, bookmarks, and the table of contents), pictures and text boxes, tabs, line and page breaks, links, and comments. Changes a person
// tracked are kept as the text stands now. A soft page break is ignored.
// Write: fromDocxPackage() makes the package of an .odt from a .docx package: mimetype first and stored, META-INF/manifest.xml, content.xml, styles.xml, meta.xml, and Pictures/.
//
// What a file may hold is limited as the other readers' are: the package's size and part count (office/package.h), what one part may hold and how deep it nests (wml/xmltree.h), a style's
// chain of parents, a repeat count of a column, row, or cell, and the number of the tables', lists', and pictures' parts one document may make.

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace jp::office::odt {

// Whether the bytes are an OpenDocument text document: the ZIP form whose mimetype names a text document or its template, or the flat XML form.
bool looksLikeOdt(const QByteArray &bytes);
// Whether the bytes begin the flat XML form of an OpenDocument text document.
bool looksLikeFlatOdt(const QByteArray &head);

// The .docx package that an OpenDocument text is; empty, with the reason, if the file is not one that can be read. `notes` get what was left out.
QByteArray toDocxPackage(const QByteArray &file, QString *error = nullptr, QStringList *notes = nullptr);
// The .odt package that a .docx package is; empty, with the reason, if it can't be made. `notes` get what the format has no place for.
QByteArray fromDocxPackage(const QByteArray &docx, QString *error = nullptr, QStringList *notes = nullptr);

// The .docx package for a file of the .docx kind: the embedded objects an OpenDocument file held that are not of ours are written as their pictures alone (no object, no part for it, no
// relationship); every other object is as it was. The package given is returned as it is when it has none. Not for a file saved back as an OpenDocument text, which keeps them.
// `notes` get what was written as a picture.
QByteArray docxWithoutOdfObjects(const QByteArray &docx, QStringList *notes = nullptr);

// The most parts of one kind (lists, tables' styles, pictures, notes) a document makes, so a file cannot multiply them.
constexpr int kMaxMadeParts = 20000;
// The most frames each holding a table that are read as tables set at a place (real files use under 100), counting each frame tried; the others stay frames.
constexpr int kMostFloatingTables = 2000;
// The most tables set at a place, one right after another, that the writer looks through once for the paragraph their frames go to (real files use under 10); a longer run stays in the text.
constexpr int kMostFrameRun = 100000;
// The deepest nesting of tables and lists, and of styles' parents.
constexpr int kMaxNesting = 60;
constexpr int kMaxStyleChain = 32;
// The most columns a table has, and the most rows and cells one repeat count makes.
constexpr int kMaxColumns = 1000;
constexpr int kMaxRepeat = 1000;
constexpr qint64 kMaxTableCells = 200000;
// The most elements of the text (paragraphs, headings, list items, table cells, spans, and the like) one document is read to, counted as they are read: what is past it is left out,
// and the reader says so. A file of a few kilobytes can ask for millions of them; as many as the old-format reader makes (600,000) cost about a second and 250 MB.
// The tracked-change marks that are read and not kept, counted for the note about them (real files hold some hundreds).
constexpr int kMostSkippedChangeMarks = 100000;
// The most tracked formatting changes kept from one file (real files hold some hundreds), and the longest name of an earlier look's style that is looked up (real names are under 30 characters).
constexpr int kMostFormatChangesKept = 20000;
constexpr int kMaxStyleNameLength = 255;
// The most bytes of earlier-look records made for all the formatting changes of one file (each run of a region holds one; real files hold well under a megabyte).
constexpr qint64 kMostFormatRecordBytes = 16 * 1024 * 1024;
constexpr qint64 kMaxElements = 600000;

} // namespace jp::office::odt
