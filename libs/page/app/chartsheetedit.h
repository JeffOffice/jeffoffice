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
    bool open(const office::Chart &chart, const QByteArray &book, QString *why);
    crunch::SheetPane *pane() const { return m_pane; }
    // Whether anything was changed in the sheet since it was opened.
    bool changed() const;
    // After Done: the workbook's bytes, and the chart's stored values made as the cells hold them now; false (the words in `why`) when the chart can't read its cells.
    QByteArray workbook() const { return m_result; }
    bool putValues(office::Chart &chart, QString *why) const;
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

    crunch::SheetPane *m_pane = nullptr;
    QLabel *m_notice = nullptr;
    QStringList m_sheets;
    office::Chart m_chart;   // the chart as it was when the sheet was opened
    QByteArray m_result;
};

} // namespace jp
