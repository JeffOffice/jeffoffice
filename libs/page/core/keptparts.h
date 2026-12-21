#pragma once
// What a presentation or publication keeps of its file without using it, for Inspect's list (office/keptparts.h): the macro project a macro-enabled presentation held, the parts kept for
// pictures and shapes on notes pages that are carried through a save and not shown, and the records other programs wrote into pictures (a picture's own record of a background it took off, say).
// Nothing is decoded: a part's size is read from the length of its text.

#include "core/document.h"
#include "office/keptparts.h"

namespace jp {

QVector<office::KeptPartInfo> keptPartsOf(const Document &doc);

} // namespace jp
