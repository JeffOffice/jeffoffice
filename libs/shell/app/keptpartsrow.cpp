#include "app/keptpartsrow.h"

#include <QCoreApplication>

#include <memory>

namespace jp {

QVector<InspectItem> keptPartsInspectRows(const std::function<QVector<office::KeptPartInfo>()> &parts)
{
    QVector<InspectItem> rows;
    if (!parts) return rows;
    // The row asks again each time the box looks again (another row's Remove All may have taken parts out). The box asks the count, then the text: the text uses the list the count just made, so
    // a look is one call of `parts`; a text asked for on its own makes its own.
    struct State {
        std::function<QVector<office::KeptPartInfo>()> parts;
        office::KeptPartsList list;
        bool counted = false;
        const office::KeptPartsList &count() { list = office::listKeptParts(parts()); counted = true; return list; }
    };
    auto state = std::make_shared<State>();
    state->parts = parts;
    if (state->count().count == 0) return rows;
    state->counted = false;
    InspectItem row;
    row.title = QCoreApplication::translate("jp::KeptPartsRow", "Parts kept that are not used");
    row.detail = QCoreApplication::translate("jp::KeptPartsRow", "Parts of the file that this program does not show or use, but keeps so that saving does not lose them, such as embedded objects, macro projects, and printer settings. They can hold information that no page shows. This list is for you to read: Inspect does not remove them.");
    row.count = [state] { return state->count().count; };
    row.removable = false;
    row.listing = [state] {
        if (!state->counted) state->count();
        state->counted = false;
        return office::keptPartsText(state->list);
    };
    rows.push_back(row);
    return rows;
}

} // namespace jp
