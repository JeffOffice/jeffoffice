#pragma once
// What a presentation or publication keeps of its file without using it, for Inspect's list (office/keptparts.h): the macro project a macro-enabled presentation held, and the records other
// programs wrote into pictures (a picture's own record of a background it took off, say). The parts kept for pictures and shapes on notes pages are left out: JeffDeck's Speaker notes row counts them
// and its Remove All takes them out, so they are not listed twice. The picture rows (effects, removed backgrounds, cropped areas) count other things, not these records, so these stay here.
// Nothing is decoded: a part's size is read from the length of its text.

#include "core/document.h"
#include "office/keptparts.h"

namespace jp {

QVector<office::KeptPartInfo> keptPartsOf(const Document &doc);

} // namespace jp
