#pragma once
// Writing the notes of a worksheet into the file it was read from: the comments part (the text and author of each note) and the drawing that has a shape for each (where it sits and
// whether it is shown all the time). A change names the cells it is to: a note put (new, or replacing the one there) or taken away. The notes the change does not name are left exactly as
// the file has them (their formatted text, their shapes, their sizes), and so are a thread's comments, which are not changed here.

#include "sheet/notes.h"
#include "sheet/threads.h"

#include <QByteArray>
#include <QString>

#include <vector>

namespace jp::office::sheet {

struct NoteOp {
    quint32 row = 0, col = 0;
    bool remove = false;      // the note on the cell is taken away (else it is put: made, or replaced)
    QString author, text;
    QByteArray runs;          // the note's formatted text (NoteInfo::runs), written instead of `text` while `text` is still `runsFor`
    QString runsFor;
    QByteArray shape;         // the note's shape as the file had it (NoteInfo::shape: its fill, line, size, and alignment), put back when the note has none in the drawing; empty for a note that had none
    QString date;             // the date an OpenDocument note has (written in the comment only for a file made to be saved on as an OpenDocument one)
    bool keepOdf = false;     // the file is made to be saved on as an OpenDocument one: a note with no box of its own is written with no anchor (not the usual one), so that it has none when read
    bool shown = false;       // shown all the time
    NoteBox box;              // where the box is (`set`: the shape is given this anchor; else a new shape has the usual one and an old shape keeps its own)
    ThreadPtr thread;         // for a note that stands for a thread of comments: the thread (its comments part is written beside the note, `author` and `text` being the older note's)
};

// The most operations one sheet's change may hold, and the most bytes of a note's text.
constexpr qint64 kMaxNoteOps = 100000;

// The comments part with the changes put in (sorted by row, then column; none twice). False, with a message, if the part is not XML this can change.
bool applyNoteOpsToComments(const QByteArray &xml, const std::vector<NoteOp> &ops, QByteArray *out, QString *why = nullptr);
// A comments part for a sheet that had none, with the notes that are put (the ones taken away are not in it).
QByteArray newCommentsPart(const std::vector<NoteOp> &ops);
// The notes' drawing with the changes put in: a shape made for a note that is put where there is none, the shape of one taken away dropped, and whether a note is shown set.
bool applyNoteOpsToDrawing(const QByteArray &vml, const std::vector<NoteOp> &ops, QByteArray *out, QString *why = nullptr);
// A drawing for a sheet that had none.
QByteArray newNotesDrawing(const std::vector<NoteOp> &ops);

} // namespace jp::office::sheet
