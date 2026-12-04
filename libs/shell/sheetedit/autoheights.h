#pragma once
// Automatic row heights, for every host of a worksheet: a row whose height is not a person's follows what is in it (text that wraps, a larger font, an entry of several lines). The rows are
// measured when they are in view, and the rows an edit changed, a slice of counted work at a time; a row is measured again when what is in it changes, and all the rows in view when the
// width of a column does. A row a person gave a height, or hid, is left as it is. JeffCrunch's window takes a slice when its timer is due; a hosted pane takes slices at the end of an edit
// (`SheetController::settleHeights`). See EditSession::setAutoRowHeights.
#include "core/export.h"
#include "grid/valuestore.h"
#include "sheet/refshift.h"

#include <QtGlobal>

#include <map>
#include <set>
#include <unordered_map>
#include <vector>

namespace jp::grid {
class GridView;
}
namespace jp::office::sheet {
class Calculation;
}

namespace jp::crunch {

class EditSession;

class JO_COMMON_EXPORT AutoRowHeights {
public:
    // The rows these cells are in are to be measured (false: nothing was noted, because a slice is putting heights in, or there were no cells).
    bool noteChanged(int sheet, const std::vector<jp::grid::ValueStore::Item> &cells);
    // Rows inserted or deleted: the rows waiting to be measured, and the rows measured, follow their rows.
    void noteMoved(const jp::office::sheet::StructEdit &edit);
    // The width of a column changed (or a size): every row in view is measured again (false while a slice is putting heights in).
    bool noteWidths(int sheet);
    // One slice of the measuring of `sheet` (the caller has made sure the sheet is a worksheet that is shown and a session that can be changed): true when rows are left to measure.
    bool step(EditSession *session, const jp::office::sheet::Calculation *calc, jp::grid::GridView *view, int sheet);
    bool applying() const { return m_applying; }
    // How many slices the measuring has taken, and the most rows measured in one (for tests: a slice is charged by the work it does, so a row of very long text takes one alone).
    int slices() const { return m_slices; }
    int mostRowsInASlice() const { return m_mostRows; }

private:
    std::map<int, std::set<quint32>> m_dirty;                       // by sheet: the rows an edit changed, not measured yet
    std::map<int, std::unordered_map<quint32, int>> m_seen;         // by sheet: the rows measured, and the generation of the widths they were
    std::map<int, int> m_gen;                                       // by sheet: how many times the widths changed
    int m_slices = 0, m_mostRows = 0;
    bool m_applying = false;
};

} // namespace jp::crunch
