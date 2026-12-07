#pragma once
// Edit Data on a chart that reads cells of a workbook kept with it: the workbook's sheet in a panel (the grid, formula bar, name box, and tabs of sheetedit/sheetpane.h), where a number the chart
// reads may be a formula. The panel works on a copy of the workbook, calculates on the calling thread (the in-thread mode, with its small limits), never follows a link to another file, and never
// runs a function that fetches. Done makes the new bytes of the workbook (with the formulas, their results, and the mark that asks for a full calculation when it is opened) and puts what the cells hold
// now in the chart; the caller keeps both as one step. Cancel and Esc change nothing. While the panel is open the page is not changed: the chart follows the cells on Done (as the grid of numbers did on OK).
// Rows and columns added or taken away in the panel move the cells the chart reads, and its references follow them (as a chart of JeffCrunch's does); a sheet added, taken away, renamed, or moved,
// or a row or column the chart reads taken away altogether, is refused on Done, in words, so a chart never reads the wrong cells.

#include "core/export.h"
#include "office/chart.h"

#include <QByteArray>
#include <QDialog>
#include <QHash>
#include <QString>
#include <QStringList>

class QLabel;

namespace jp::crunch {
class SheetPane;
}

namespace jp {

class JO_COMMON_EXPORT ChartSheetEdit : public QDialog {
    Q_OBJECT
public:
    explicit ChartSheetEdit(QWidget *parent = nullptr);
    ~ChartSheetEdit() override;

    // Opens `book` (the .xlsx bytes) for the chart; false, with the reason in words, when the workbook is refused (past the limits of the in-thread mode, unreadable, or without the sheet the chart reads).
    // `ours`: the chart was made here (its cells are the block layout of chartReadsBlock): Done takes in a series or a point that the cells just past the block make (chartGrowToCells), puts the mark
    // of a workbook made here in the workbook, and says before it is accepted that the cells no longer are the block.
    bool open(const office::Chart &chart, const QByteArray &book, QString *why, bool ours = false);
    crunch::SheetPane *pane() const { return m_pane; }
    // Whether anything was changed in the sheet since it was opened.
    bool changed() const;
    // After Done: the workbook's bytes, and the chart's stored values made as the cells hold them now; false (the words in `why`) when the chart can't read its cells.
    QByteArray workbook() const { return m_result; }
    // `labelsCut`, when given, is the labels the cells give that the chart keeps shorter or on one line (office/sheet/chartdata.h applyChartCells).
    bool putValues(office::Chart &chart, QString *why, QStringList *labelsCut = nullptr) const;
    bool newlyCut(const QStringList &now) const;
    // The cells the chart reads, as the sheet marks them (one color for each series' name and numbers, one for the words under the points): the ranges, as the sheet's own text writes them.
    QStringList readRanges() const;
    // The sentence on show under the grid (a refusal from the sheet, or the note of a calculation that did not work out every formula).
    QString notice() const;

    void accept() override;
    void done(int result) override;

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void say(const QString &words);
    // Empty when the cells the chart reads are where they were, else the sentence.
    QString structureProblem() const;
    void showMarks();
    void widenColumns();

    crunch::SheetPane *m_pane = nullptr;
    QLabel *m_notice = nullptr, *m_reads = nullptr;
    QStringList m_sheets;
    office::Chart m_chart;   // the chart as it was when the sheet was opened
    QByteArray m_result;
    bool m_ours = false, m_marked = false;
    QHash<QString, int> m_cutBefore;   // the labels (and how many of each) the cells already gave that the chart keeps shorter, as the sheet was opened: only a label that is not one of them is told
    int m_cutAsked = -1;      // the step of the sheet's Undo at which more cut labels were said (a second Done with no other change accepts them)
    int m_leaveAsked = -1;   // the step of the sheet's Undo at which the leaving of the block was said (a second Done with no other change accepts it)
    int m_sheetOf = -1;      // the sheet the chart reads
};

} // namespace jp
