#pragma once
// The notes (the comments a person writes on a cell) that a worksheet's part has: by cell, the note's text, who wrote it, and whether the file shows it all the time. The notes of a
// file are read here; writing them is notesave.h. A note that belongs to a thread of comments is given its text from the thread and marked, so that it can be shown and kept but not
// changed. A damaged part gives what was read before the damage.

#include "sheet/notebox.h"
#include "sheet/sheetreader.h"
#include "sheet/threads.h"

#include <QString>

#include <map>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace jp::office { class Package; }

namespace jp::office::sheet {

// The most notes and characters read from one sheet, and the largest comments part looked at. (A sheet read for editing has at most kMaxModelNotes of them: what is past it is in the file, and
// stays as it is, but is not followed through edits to rows and columns, so a sheet that has more can't have its notes changed.)
constexpr qint64 kMaxNotes = 100000;
constexpr qint64 kMaxModelNotes = 20000;
constexpr qint64 kMaxNoteChars = qint64(8) << 20;
constexpr qint64 kMaxNotesPartBytes = qint64(64) << 20;
// The most of a note's drawing (the file's shapes for its notes) and of a thread part that is read.
constexpr qint64 kMaxNotesDrawingBytes = qint64(32) << 20;
// The most characters of notes, authors, and names of people read in a whole workbook, and of the names of people (and the most of them).
constexpr qint64 kMaxNoteCharsPerBook = qint64(32) << 20;
// The most bytes of the formatted text (the runs, with their fonts and colors) kept for the notes of a whole workbook (real files use a few kilobytes: a note with a font, a size, and a color is about 150 bytes). Past it the
// notes are kept as plain text.
constexpr qint64 kMaxNoteRunBytesPerBook = qint64(32) << 20;
// The most bytes of the notes' shapes kept for a whole workbook (a shape is about 700 bytes: real files with a thousand notes use under a megabyte), and of one shape. Past them a note is put back with a new shape.
constexpr qint64 kMaxNoteShapeBytesPerBook = qint64(32) << 20;
constexpr qint64 kMaxNoteShapeBytes = 64 << 10;
constexpr int kMaxPersons = 10000;
constexpr int kMaxPersonChars = 200;

// What reading the notes of a workbook's sheets one after another shares: a comments part that more than one sheet names is read once, the people of the threads are read once, and the
// characters read are counted for the whole workbook.
struct NoteInfo;
struct NoteReadContext;

struct NoteInfo {
    QString author;
    QString text;
    QString date;            // the date of a note of an OpenDocument file, as it has it (the other forms have none for a note)
    QByteArray runs;         // the note's formatted text as the file has it: what is inside its `text` element (runs with their fonts, sizes, and colors), with no prefix on the names; empty for a note with plain text
    QString runsFor;         // the words `runs` has (the note's `text` when it was read): `runs` is written only while the note still has these words
    QByteArray shape;        // the note's shape in the file's drawing, whole (its fill, line, picture, size, and alignment): a note taken away and put back (Undo of a delete) is given this shape, not a new one; empty for a note with none
    NoteBox box;             // where the box is, if the file says
    bool shown = false;      // the file shows the note all the time (not only when the pointer is on its cell)
    bool threaded = false;   // the text is that of a thread of comments (`thread` holds them)
    ThreadPtr thread;        // the thread's comments, for a note that is one
    bool threadCut = false;  // the file's thread had more comments than are read: it is shown and kept, and not changed
    bool threadEdited = false;   // the thread is not what the file has (the next save writes it whole)
    ThreadPtr fileThread;        // the thread as the file has it (null for none); `fileSaves` is the number of saves it was true at, so that a copy kept by Undo can tell it is out of date
    int fileSaves = 0;
    bool operator==(const NoteInfo &o) const { return author == o.author && text == o.text && shown == o.shown && threaded == o.threaded && threadCut == o.threadCut && sameThread(thread, o.thread) && box == o.box; }
};

struct NoteReadContext {
    std::map<QString, std::map<quint64, NoteInfo>> parts;   // by the comments part's name
    std::map<QString, QString> persons;
    std::map<QString, std::pair<QString, QString>> personIds;   // each person's user id and provider id
    qint64 threadComments = 0;                                  // how many comments of threads have been read
    struct ThreadPart {                                         // a thread part as it was read (by its name: a part that many sheets name is read once)
        std::map<quint64, ThreadList> threads;
        std::set<quint64> cut;
        bool truncated = false;
    };
    std::map<QString, ThreadPart> threadParts;
    bool personsRead = false;
    qint64 chars = 0;
    qint64 shapeBytes = 0;                                   // the bytes of the notes' shapes kept
    qint64 runBytes = 0;                                     // the bytes of formatted text kept
    bool exhausted = false;                                  // the budget of characters is spent: nothing more is read
};

// The key a note is kept by: `(row << 32) | col`.
inline quint64 noteKey(quint32 row, quint32 col) { return (quint64(row) << 32) | col; }

// The notes of the sheet (by its place in the workbook) as the file has them. Empty for a sheet with none, a sheet that was added, and a workbook that has no package of XML parts.
// `truncated`, if given, is told whether a limit stopped the read.
// With a `context`, what an earlier call read is not read again, and the budget of characters is the workbook's.
std::map<quint64, NoteInfo> readSheetNoteInfos(const Workbook &book, int sheet, bool *truncated = nullptr, qint64 most = kMaxNotes, NoteReadContext *context = nullptr);

// How many times a sheet's notes have been read from a file since the program began (a test counts them to see that a search does not read them again and again).
qint64 noteReads();
// How many thread parts have been parsed since the program began (a part that many sheets name is parsed once for a workbook).
qint64 threadPartReads();
// The comments of the conversation an OpenDocument note stands for (empty for a plain note): `chars` is charged for the words of those after the first.
ThreadList threadOfImportedNote(const ImportedNote &n, qint64 *chars = nullptr);
// The notes of a sheet read from an OpenDocument file, as the model has them (at most `most`; `truncated`, if given, is told whether that stopped it).
// With a `context`, the characters are counted for the workbook: the notes of a sheet that would take them past kMaxNoteCharsPerBook are all left out (and `truncated` is set).
std::map<quint64, NoteInfo> noteInfosOf(const Sheet &sheet, qint64 most = kMaxNotes, bool *truncated = nullptr, NoteReadContext *context = nullptr);
// What is said when the notes of a workbook are left out for their characters (a read says it by `truncated`, a save in its report).
QString noteBookLimitMessage();
// What is said when `count` notes of a workbook are left out for the characters of notes all its sheets have together.
QString noteBookLimitMessage(qint64 count);

// The sizes of a sheet's columns and rows in pixels as a box's anchor in the older binary form reckons them (that form gives a corner as a part of its cell: 1/1024 across, 1/256 down): a column is
// its characters of seven pixels each, a row its points at 96 to the inch; a hidden one is 0.
class NoteGrid {
public:
    explicit NoteGrid(const Sheet &sheet);
    int columnPixels(quint32 col) const;
    int rowPixels(quint32 row) const;
    // The pixels into a cell that a part of it comes to, and the part (as the anchor has it, `parts` being 1024 across and 256 down) that a number of pixels is.
    static int pixelsOf(quint32 part, int cellPixels, int parts) { return int((qint64(part) * cellPixels + parts / 2) / parts); }
    static quint32 partOf(int pixels, int cellPixels, int parts);

private:
    double m_defaultWidth, m_defaultHeight;
    std::vector<ColumnSpan> m_columns;   // by first column
    std::unordered_map<quint32, std::pair<double, bool>> m_rows;   // by row: height in points (-1 none), hidden
};

// Just the texts (what Find looks in).
std::map<quint64, QString> readSheetNotes(const Workbook &book, int sheet, bool *truncated = nullptr);

// The part of the package that holds the shapes of a sheet's notes (the sheet's drawing that has a shape of the kind a note has), or empty if the sheet has none. Of a sheet's
// drawings of this kind the one for the header and footer pictures is not it. `bytes`, if given, gets the part (not larger than kMaxNotesDrawingBytes, else empty is returned).
QString notesDrawingPart(const Package &package, const QString &sheetPart, QByteArray *bytes = nullptr);

// The notes' shapes in a drawing's bytes: by cell, whether the shape is shown all the time. Shapes that are not a note's are not in it. At most kMaxNotes.
std::map<quint64, bool> noteShapes(const QByteArray &vml);

// The shapes of a drawing (its `shape` elements that are not inside another), each from its start tag to its end, in order; at most `most`.
struct DrawingShape {
    qsizetype start = 0, end = 0;
};
std::vector<DrawingShape> drawingShapes(const QByteArray &vml, qint64 most = kMaxNotes * 4);
// What a shape's bytes say of a note: the cell (from 0) its `ClientData` of the kind Note names, and whether it is shown all the time. False for a shape that is not a note's.
bool shapeNote(const QByteArray &vml, const DrawingShape &shape, quint32 *row, quint32 *col, bool *shown);
// The box a shape's anchor gives (the eight numbers of its `Anchor`, made relative to the cell the shape names); `set` false if it has none that can be read.
NoteBox shapeBox(const QByteArray &vml, const DrawingShape &shape, quint32 row, quint32 col);
// The boxes of a drawing's notes, by cell (only those that have one).
std::map<quint64, NoteBox> noteBoxes(const QByteArray &vml);

} // namespace jp::office::sheet
