#pragma once

#include <QVector>

class QTextDocument;

namespace jp::write {

class WriteDoc;

// The parts of a text that a document protected as read only (or for comments only) leaves open, from the range permissions in it (w:permStart and w:permEnd, ECMA-376 Part 1, section
// 17.13.7). Each mark is one character of the story that holds its raw XML, so a part is the characters between the start mark and the end mark: `from` is the place after the start mark and
// `to` the place of the end mark (the end mark itself is outside; a caret at `to` types inside the part, one after the end mark does not).
struct PermPart {
    int from = 0, to = 0;
};

struct PermRanges {
    // The parts that everyone may edit (w:edGrp "everyone", with no w:ed, and an Id and a partner that belong to no other mark).
    // A part that names table columns (w:colFirst and w:colLast) is these parts of its cells, one for each stretch of paragraphs of a cell that lies in the columns.
    QVector<PermPart> open;
    // Every other pair of marks (a named person or another group, table columns, an Id used twice, marks that cross, or a start with no end): text inside one stays locked, even inside an open part.
    QVector<PermPart> held;
    // More marks than kMostPermMarks: nothing is open.
    bool tooMany = false;
    // The place of every mark (start or end, of any part), in order: no change takes a mark with it.
    QVector<int> marks;
    // How many cells the parts for table columns looked at (against kMostPermStoryCells).
    int columnCells = 0;
};

// Most range permission marks read from one story. Real files have a handful (a form's blanks, a few hundred at most); past this nothing is left open, which is the locked side.
constexpr int kMostPermMarks = 4000;

// Most cells one part for table columns looks at (a table of 50 rows of 10 cells is 500), and all such parts of one story together (past either, the part stays locked).
constexpr int kMostPermPartCells = 5000;
constexpr int kMostPermStoryCells = 50000;

// `doc`, the document that owns the story, finds the cells of the tables for a part that names table columns (w:colFirst and w:colLast); without it such a part is locked.
PermRanges permRangesOf(QTextDocument *story, WriteDoc *doc = nullptr);

// Whether an edit that changes the range from..to (a caret when equal) lies wholly inside one open part and touches no held one.
bool permRangeOpen(const PermRanges &ranges, int from, int to);

// Whether a change of every paragraph that the range from..to touches (a paragraph's alignment, indents, list, style, or a table that holds it) is left to the parts: each paragraph, as far as its text goes
// (a mark at its start or end is no text), lies wholly inside one open part.
// Takes every range permission mark out of the part of the story from..to (what a paste or a drop brought in: a mark is made only by the Restrict Editing pane, never copied). Returns how many went.
int removePermMarks(QTextDocument *story, int from, int to);

bool permParagraphsOpen(const PermRanges &ranges, QTextDocument *story, int from, int to);

} // namespace jp::write
