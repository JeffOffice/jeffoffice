// Automatic row heights: a row whose height is not a person's follows what is in it. Text that wraps, a larger font, and an entry of several lines (Alt+Enter) make the row taller, and the
// row is as tall as it needs when they go. The rows are measured when they are in view (and the rows an edit changed, a few at a time), not the whole sheet at once; a row is measured
// again when what is in it changes, and all the rows in view when the width of a column does. A row a person gave a height, or hid, is left as it is. See EditSession::setAutoRowHeights.

#include "app/crunchwindow.h"

namespace jp {

void CrunchWindow::scheduleAutoHeights()
{
    if (!m_autoTimer.isActive() && m_haveCalc) m_autoTimer.start();
}

void CrunchWindow::noteRowsChanged(int sheet, const std::vector<jp::grid::ValueStore::Item> &cells)
{
    if (m_autoHeights.noteChanged(sheet, cells) && sheet == m_sheet) scheduleAutoHeights();
}

// Rows inserted or deleted: the rows waiting to be measured, and the rows measured, are the rows they were (by their place) before the edit; they follow their rows.
void CrunchWindow::noteRowsMoved(const jp::office::sheet::StructEdit &edit)
{
    m_autoHeights.noteMoved(edit);
}

void CrunchWindow::noteWidthsChanged(int sheet)
{
    if (m_autoHeights.noteWidths(sheet) && sheet == m_sheet) scheduleAutoHeights();
}

void CrunchWindow::stepAutoHeights()
{
    if (!m_session || !m_loaded || !m_loaded->calc || m_sheet < 0 || m_chartSheetShown || m_autoHeights.applying() || m_loading) return;
    if (m_loaded->book->info().sheets[m_sheet].kind != jp::office::sheet::SheetKind::Worksheet) return;
    if (m_autoHeights.step(m_session.get(), m_loaded->calc.get(), m_view, m_sheet)) scheduleAutoHeights();
}

} // namespace jp
