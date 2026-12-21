#include "app/keptpartsrow.h"

#include <QCoreApplication>

#include <memory>

namespace jp {

QVector<InspectItem> keptPartsInspectRows(const std::function<QVector<office::KeptPartInfo>()> &parts)
{
    QVector<InspectItem> rows;
    if (!parts) return rows;
    auto list = std::make_shared<office::KeptPartsList>(office::listKeptParts(parts()));
    if (list->count == 0) return rows;
    InspectItem row;
    row.title = QCoreApplication::translate("jp::KeptPartsRow", "Parts kept that are not used");
    row.detail = QCoreApplication::translate("jp::KeptPartsRow", "Parts of the file that this program does not show or use, but keeps so that saving does not lose them, such as embedded objects, macro projects, and printer settings. They can hold information that no page shows. This list is for you to read: Inspect does not remove them.");
    row.count = [list] { return list->count; };
    row.removable = false;
    row.listing = [list] { return office::keptPartsText(*list); };
    rows.push_back(row);
    return rows;
}

} // namespace jp
