// Sort on the window: Sort A–Z and Z–A, Sort… and its dialog, and the work behind them. The keys are read from the cells a slice at a time on the window's thread, the order is
// worked out on a thread of its own from the keys alone (and can be given up with Esc), and the cells are put in order as one step on the window's thread.
#include "app/crunchwindow.h"
#include "core/invalidcells.h"
#include "app/sortdialog.h"
#include "grid/pagelayoutview.h"

#include "app/crunchinfo.h"
#include "sheet/cellref.h"

#include <QAction>
#include <QThread>

namespace jp {

using jp::office::sheet::CellRange;

namespace {
// The cells a sort does without a thread (it is quicker than the thread's start).
constexpr size_t kSmallSort = 2000;

// The icon the conditional formats give a cell, as "set:place" (places from 0, the lowest), or nothing.
QString iconKeyOf(const grid::GridSheet &sheet, quint32 row, quint32 col)
{
    const grid::CondCell c = sheet.conditional().at(row, col);
    if (c.icon < 0 || c.iconSet < 0) return QString();
    return jp::grid::iconSetOrDefault(sheet.conditional().iconSetName(c.iconSet)) + QLatin1Char(':') + QString::number(c.icon);
}
}

// What a sort or a dropdown asks about the icons of the cells: the conditional formats are worked out first (the sort reads the cells as they are shown).
std::function<QString(quint32, quint32)> CrunchWindow::iconSource()
{
    ++m_iconSourcesMade;
    m_view->sheet().conditional().settle();
    const grid::GridSheet *sheet = &m_view->sheet();
    return [sheet](quint32 row, quint32 col) { return iconKeyOf(*sheet, row, col); };
}

void CrunchWindow::createSortActions()
{
    mk("edit.sort", tr("Sort and Pick Rows"), "arrow-down-a-z", QKeySequence(), [this] { sortSelection(2); });
    mk("sort.ascending", tr("Sort A–Z"), "arrow-down-a-z", QKeySequence(), [this] { sortSelection(0); });
    mk("sort.descending", tr("Sort Z–A"), "arrow-up-z-a", QKeySequence(), [this] { sortSelection(1); });
    mk("sort.custom", tr("Sort…"), "list-ordered", QKeySequence(), [this] { sortSelection(2); });
    for (const char *id : {"edit.sort", "sort.ascending", "sort.descending", "sort.custom"}) m_opsActions << QString::fromLatin1(id);
    m_sortTimer.setInterval(0);
    connect(&m_sortTimer, &QTimer::timeout, this, [this] { stepSort(); });
    updateEditActions();
}

// The cells a sort on the selection is for: the selection, or with one cell the block around it; `key` is the column of the cell with the cursor in it. `expanded` says the block was taken in
// place of what was selected.
bool CrunchWindow::sortRangeOf(CellRange *range, int *key, bool *expanded, int *header)
{
    *expanded = false;
    if (header) *header = -1;
    const grid::Selection &sel = m_view->selection();
    const quint32 activeRow = quint32(std::max<qint64>(0, sel.activeRow)), activeCol = quint32(std::max<qint64>(0, sel.activeCol));
    CellRange picked = selectedRange();
    const bool oneCell = picked.row1 == picked.row2 && picked.col1 == picked.col2;
    // in a table the rows of data are what is sorted: never its row of names, nor its row of totals, nor what is round it
    if (const int ti = selectedTable(); ti >= 0) {
        const jp::office::sheet::Table &t = m_session->workbook()->tables()[ti];
        if (!t.hasData()) {
            notice(tr("Sort"), tr("There is nothing to sort here."));
            return false;
        }
        if (oneCell || sel.whole != grid::Selection::Whole::None) {
            picked.col1 = t.col1;
            picked.col2 = t.col2;
            picked.row1 = t.headerRows > 0 ? t.row1 : t.dataFirst();
            picked.row2 = quint32(t.dataLast());
            if (header) *header = t.headerRows > 0 ? 1 : 0;
            *expanded = true;
        } else {
            picked.row1 = std::max(picked.row1, t.dataFirst());
            picked.row2 = std::min<quint32>(picked.row2, quint32(t.dataLast()));
            if (picked.row1 > picked.row2) {
                notice(tr("Sort"), tr("Select cells in the table's rows of data to put them in order."));
                return false;
            }
            if (header) *header = 0;
        }
        *range = picked;
        *key = int(std::clamp<qint64>(qint64(activeCol) - picked.col1, 0, qint64(picked.col2) - picked.col1));
        return true;
    }
    bool regionTruncated = false;
    const CellRange region = crunch::currentRegion(*m_session, m_sheet, activeRow, activeCol, &regionTruncated);
    if (oneCell || sel.whole != grid::Selection::Whole::None) {
        if (sel.whole == grid::Selection::Whole::None) {
            if (regionTruncated) {
                notice(tr("Sort"), tr("The block of data around this cell is too big to find its edges quickly. Select the cells to put in order."));
                return false;
            }
            if (region.cellCount() <= 1) {
                notice(tr("Sort"), tr("There is nothing to sort here. Select a cell in the data, or select the cells to put in order."));
                return false;
            }
            picked = region;
            *expanded = true;
        } else {
            // whole rows or columns: the cells of them that are used
            const jp::office::sheet::Calculation *calc = m_session->calculation();
            const jp::office::sheet::Sheet &s = calc->sheet(m_sheet);
            if (s.extentRows == 0) {
                notice(tr("Sort"), tr("There is nothing to sort here."));
                return false;
            }
            picked.row2 = std::min(picked.row2, s.extentRows - 1);
            picked.col2 = std::min(picked.col2, s.extentCols - 1);
        }
    } else {
        // data next to a selection that is the whole of some columns of it would be left behind
        const bool beside = region.cellCount() > picked.cellCount() && region.row1 <= picked.row1 && region.row2 >= picked.row2 && region.col1 <= picked.col1 && region.col2 >= picked.col2
                            && (region.col1 < picked.col1 || region.col2 > picked.col2);
        if (beside) {
            const bool expand = m_expandAsker ? m_expandAsker()
                                              : confirm(tr("Sort"), tr("There is data next to the cells you selected. It would not be sorted with them, and the rows would no longer match. Sort the whole block of data instead?"));
            if (expand) {
                picked = region;
                *expanded = true;
            }
        }
    }
    *range = picked;
    *key = int(std::clamp<qint64>(qint64(activeCol) - picked.col1, 0, qint64(picked.col2) - picked.col1));
    return true;
}

void CrunchWindow::sortSelection(int mode)
{
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed() || m_sortPlan) return;
    // in a pivot table the items of a field are put in order, never the cells (the table is worked out from its fields again)
    if (m_session && m_loaded && m_haveCalc && !m_chartSheetShown) {
        const grid::Selection &at = m_view->selection();
        const quint32 atRow = quint32(std::max<qint64>(0, at.activeRow)), atCol = quint32(std::max<qint64>(0, at.activeCol));
        if (m_session->pivotAt(m_sheet, atRow, atCol) >= 0) {
            if (mode == 2) notice(tr("Sort"), tr("A pivot table is put in order by its fields. Click an item of the field, then choose Sort A–Z or Sort Z–A."));
            else pivotProblem(tr("Sort"), m_session->sortPivotAt(m_sheet, atRow, atCol, mode == 1));
            return;
        }
    }
    CellRange range;
    int key = 0;
    bool expanded = false;
    int header = -1;
    if (!sortRangeOf(&range, &key, &expanded, &header)) return;
    crunch::SortSpec spec;
    spec.hasHeader = header >= 0 ? header == 1 : m_session->looksLikeHeader(m_sheet, range);
    crunch::SortLevel level;
    level.key = key;
    level.descending = mode == 1;
    spec.levels.append(level);
    if (mode == 2) {
        // the sort the filter or the table keeps (from the file, or the last made inside it) is what the dialog starts with
        if (const crunch::EditSession::SavedSort saved = m_session->savedSort(m_sheet, selectedTable()); saved.valid && saved.range == range) spec = saved.spec;
        spec.natural = m_sortNatural;   // (the file's sort state has no place for it: the window remembers the last choice)
        if (m_sortAsker) {
            if (!m_sortAsker(range, &spec)) return;
        } else {
            const int sheet = m_sheet;
            SortDialog::Provider provider;
            provider.names = [this, range, sheet](bool header, bool leftToRight) {
                QStringList names;
                const quint32 count = leftToRight ? range.row2 - range.row1 + 1 : range.col2 - range.col1 + 1;
                for (quint32 i = 0; i < std::min<quint32>(count, 1000); ++i) {
                    const quint32 row = leftToRight ? range.row1 + i : range.row1, col = leftToRight ? range.col1 : range.col1 + i;
                    const QString head = header ? m_session->displayText(sheet, row, col).trimmed().left(40) : QString();
                    names << (!head.isEmpty() ? head : leftToRight ? tr("Row %1").arg(row + 1) : tr("Column %1").arg(jp::office::sheet::columnName(col)));
                }
                return names;
            };
            provider.colors = [this, range, sheet](int key, bool font, bool leftToRight) {
                SortDialog::Colors out;
                CellRange line = range;
                if (leftToRight) line.row1 = line.row2 = range.row1 + quint32(key);
                else line.col1 = line.col2 = range.col1 + quint32(key);
                const jp::office::sheet::Styles &st = m_loaded->book->styles();
                for (const jp::office::sheet::ColorSpec &c : m_session->colorsIn(sheet, line, font, &out.none)) out.colors.append({c, QColor::fromRgb(st.resolve(c, 0x000000))});
                return out;
            };
            provider.icons = [this, range, sheet](int key, bool leftToRight) {
                SortDialog::Icons out;
                if (sheet != m_sheet) return out;
                const std::function<QString(quint32, quint32)> iconAt = iconSource();
                CellRange line = range;
                if (leftToRight) line.row1 = line.row2 = range.row1 + quint32(key);
                else line.col1 = line.col2 = range.col1 + quint32(key);
                qint64 seen = 0;
                for (quint32 row = line.row1; row <= line.row2 && seen < 100000; ++row)
                    for (quint32 col = line.col1; col <= line.col2 && ++seen < 100000; ++col) {
                        const QString icon = iconAt(row, col);
                        if (icon.isEmpty()) out.none = true;
                        else if (!out.keys.contains(icon)) out.keys.append(icon);
                    }
                return out;
            };
            SortDialog dialog(provider, spec, this);
            if (dialog.exec() != QDialog::Accepted) return;
            spec = dialog.spec();
        }
    }
    sortRange(range, spec);
}

bool CrunchWindow::sortRange(const CellRange &given, const crunch::SortSpec &asked)
{
    crunch::SortSpec spec = asked;
    if (!spec.iconAt)
        for (const crunch::SortLevel &level : spec.levels)
            if (level.by == crunch::SortLevel::By::Icon) {
                spec.iconAt = iconSource();
                break;
            }
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed() || m_sortPlan) return false;
    CellRange range = given;
    if (!range.valid) {
        int key = 0;
        bool expanded = false;
        if (!sortRangeOf(&range, &key, &expanded)) return false;
    }
    QString why;
    m_sortPlan = m_session->planSort(m_sheet, range, spec, &why);
    m_sortNaturalAsked = spec.natural;
    if (!m_sortPlan) {
        notice(tr("Sort"), why);
        Q_EMIT sortFinished(false);
        return false;
    }
    m_sortCancel = false;
    m_sortOrdering = false;
    m_sortOrderedOk = false;
    setStatus(tr("Sorting…"));
    // a small sort is done at once; a large one a slice at a time
    m_sortSmall = range.cellCount() <= qint64(kSmallSort);
    if (m_sortSmall) {
        m_session->prepareSort(*m_sortPlan, 0);
        const bool ordered = crunch::EditSession::orderSort(*m_sortPlan, &m_sortCancel);
        finishSort(ordered);
        return true;
    }
    m_sortTimer.start();
    return true;
}

void CrunchWindow::stepSort()
{
    if (!m_sortPlan || m_sortOrdering) return;
    if (!m_session) {
        cancelSort();
        return;
    }
    if (m_sortCancel) {
        finishSort(false);
        return;
    }
    m_sortTuner.begin();
    const qint64 budget = m_sortTuner.budget();
    const bool done = m_session->prepareSort(*m_sortPlan, budget);
    m_sortTuner.end(budget);
    if (!done) return;
    // the keys are read: the order is worked out on a thread of its own
    m_sortTimer.stop();
    m_sortOrdering = true;
    const auto plan = m_sortPlan;
    auto *thread = QThread::create([this, plan] { m_sortOrderedOk = crunch::EditSession::orderSort(*plan, &m_sortCancel); });
    m_sortThread = thread;
    connect(thread, &QThread::finished, this, [this, thread] {
        thread->deleteLater();
        finishSort(m_sortOrderedOk);
    });
    thread->start();
}

void CrunchWindow::cancelSort()
{
    m_sortCancel = true;
    if (m_sortThread) return;   // (the thread ends the sort when it sees the flag)
    if (m_sortPlan) finishSort(false);
}

void CrunchWindow::finishSort(bool ordered)
{
    m_sortTimer.stop();
    m_sortOrdering = false;
    const auto plan = std::move(m_sortPlan);
    m_sortPlan.reset();
    m_sortThread.clear();
    bool made = false;
    if (plan && m_session) {
        if (ordered && !m_sortCancel && !m_sortSmall) {
            // the step is made and put in a slice at a time
            const qint64 before = m_loader.changesMade();
            runApply(
                1, [this, plan](qint64 budget) { return m_session->applySort(*plan, budget); },
                [this, before](const crunch::EditSession::Outcome &o) {
                    bool done = false;
                    if (!o.ok) {
                        if (!o.problem.isEmpty()) notice(tr("Sort"), o.problem);
                    } else {
                        done = true;
                        if (m_loader.changesMade() != before) m_calculating = true;
                    }
                    if (!m_calculating && !m_loading) setStatus(tr("Ready"));
                    Q_EMIT sortFinished(done);
                });
            return;
        }
        if (ordered && !m_sortCancel) {
            const qint64 before = m_loader.changesMade();
            const crunch::EditSession::Outcome o = doStructural([&] { return m_session->applySort(*plan); });
            if (!o.ok) {
                if (!o.problem.isEmpty()) notice(tr("Sort"), o.problem);
            } else {
                made = true;
                if (m_loader.changesMade() != before) m_calculating = true;
            }
        } else if (m_sortCancel) {
            setStatus(tr("The sort was stopped."));
            Q_EMIT sortFinished(false);
            return;
        } else {
            notice(tr("Sort"), tr("The cells hold too much text to sort at once. Select fewer."));
        }
    }
    if (!m_calculating && !m_loading) setStatus(tr("Ready"));
    Q_EMIT sortFinished(made);
}

} // namespace jp
