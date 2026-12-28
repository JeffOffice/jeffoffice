#pragma once
// What the two saves that hold a presentation to what their reader takes (io/pptxexport.cpp, io/odpexport_hold.cpp) have in common: a copy to cut, the cut's
// effect on the shows and sections, and counts written as the person's computer writes numbers.

#include "core/document.h"

#include <QString>
#include <QStringList>
#include <memory>

namespace jp::deck {

// A count in a sentence of the save's list, written as the person's computer writes numbers (200,000 or 200.000).
QString countText(qint64 n);
// A copy of the presentation to cut (the fields that name a file are kept).
std::unique_ptr<Document> heldCopyOf(const Document &doc);
// What a cut that left slides off the end changed in the custom shows, the show's slide range, and the sections, for the save's list.
QStringList showsTold(const Document &whole, const Document &cut);

// Takes from the copy the links to slides past its last one (on objects, and on words in its text), as the .pptx save leaves them out; how many.
int dropLinksPastSlides(Document &cut);
// The line of the save's list for that many.
QString droppedLinksTold(int count);

// The presentation held to what the reader of an .odp or .otp takes (OdpLimits, io/odpimport.h): a copy with the slides, objects, table sides, cells, and letters, paragraphs, letters, and
// effects past those limits left out, and in `told` one line for each kind of them that there was (null when nothing is past a limit: the presentation is written as it is).
std::unique_ptr<Document> holdToOdpReader(const Document &doc, QStringList *told);

} // namespace jp::deck
