#pragma once
// Select Text with Similar Formatting: the stretches of the body text that look the way a sample does. Nothing here changes a document.
//
// "The same look" is: the same paragraph style, the same character style, and the same properties written on the run itself (what the run says that its styles do not give it). Two runs
// that look alike by different routes (one by a style, one by direct formatting) are not the same. The sample is the selection's first run of text (a caret: the letter before it, or after
// it at the start of a paragraph). A stretch never crosses the end of a paragraph; matching runs that touch are one stretch; a header, a footer, a note, or a text box is not looked at.

#include "core/writedoc.h"

#include <QPair>
#include <QTextCursor>
#include <QVector>

namespace jp::write {

// The most stretches kept (the several-range selection holds no more), and the most runs of text looked at in one search (real files have under a hundred thousand).
constexpr int kMostSelectedRanges = 2000;
constexpr int kMostSimilarRunsScanned = 2000000;

struct SimilarText {
    QVector<QPair<int, int>> ranges;   // [from, to) in the story, in order
    bool tooMany = false;              // stopped at kMostSelectedRanges
    bool tooLong = false;              // stopped at kMostSimilarRunsScanned
};

// The stretches of `doc`'s body text that look like the text at `sample` (empty when the sample is not in the body or holds no text).
SimilarText similarFormatting(const WriteDoc &doc, const QTextCursor &sample);

} // namespace jp::write
