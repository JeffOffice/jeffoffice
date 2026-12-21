#pragma once
// The row of Inspect that lists the parts of a file the program keeps without using (office/keptparts.h): how many there are, and under the row what each is, where it is in the file, and its
// size. It only lists: nothing is taken out. One row for all four programs; each gives what its document keeps.

#include "app/infopage.h"
#include "core/export.h"
#include "office/keptparts.h"

#include <QVector>

#include <functional>

namespace jp {

// The row, or no row (an empty vector) when `parts` finds none that count. `parts` is asked now, and again each time the row is counted, so that the row shows what is left after another row removed some.
JO_COMMON_EXPORT QVector<InspectItem> keptPartsInspectRows(const std::function<QVector<office::KeptPartInfo>()> &parts);

} // namespace jp
