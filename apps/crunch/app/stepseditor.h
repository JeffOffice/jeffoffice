#pragma once
// Data > Queries & Connections > Edit: the steps of a query (libs/office/sheet/datasteps.h) in a window of their own, with the first rows of the file after the chosen step. The rows of the file are given to
// the window already read (the window never opens a file: the ask before a file is read, and the read, are the workbook window's, in crunchwindow_getdata.cpp); they are kept for the window's life, and a
// click only runs the steps again on them. Nothing in the workbook changes until the caller takes steps() after Close & Load.

#include "sheet/datasource.h"
#include "sheet/datasteps.h"

#include <QDialog>
#include <QString>
#include <QStringList>

#include <functional>

class QLabel;
class QListWidget;
class QMenu;
class QPushButton;
class QTableView;

namespace jp {

class StepsPreviewModel;

class StepsEditor : public QDialog {
    Q_OBJECT
public:
    // The most rows of the file the window works on (the caller reads no more than this).
    static constexpr int kPreviewRows = 1000;
    // `source` are the rows of the file as read, before any step; `fileName` is shown in the first line of the list; `moreRows` says the file has rows past those given.
    StepsEditor(const jp::office::sheet::DataConnection &conn, const jp::office::sheet::DataRows &source, bool moreRows, QWidget *parent = nullptr);
    ~StepsEditor() override;

    QVector<jp::office::sheet::DataStep> steps() const { return m_steps; }
    bool changed() const;
    QPushButton *loadButton() const { return m_load; }

    // The list: the first line is the source, then one line for each step (`step` counts from 0).
    int stepCount() const { return int(m_steps.size()); }
    int currentStep() const;                       // -1 for the source line
    void selectStep(int step);
    QString stepText(int step) const;              // as the list shows it (the problem under it, when it has one)
    QString stepTitle(int step) const;
    int failedStep() const { return m_failed; }    // -1 when every step runs
    bool addStep(const jp::office::sheet::DataStep &step);   // after the chosen line; false (with message()) when it would make the steps fail or there are too many
    bool removeStep(int step);
    bool moveStep(int step, int by);               // by -1 or +1; false (with message()) when the order would make a step fail
    bool editStepSettings(int step);              // the same window as Add Step, filled in; false (with message()) when cancelled, unchanged, or it would make a later step fail
    bool setStepLabel(int step, const QString &label);
    QString message() const;

    // The rows shown, after the chosen step (or the last one that ran).
    int shownStep() const { return m_shown; }
    int previewRows() const;
    int previewColumns() const;
    QString previewHeader(int column) const;
    QString previewCell(int row, int column) const;
    // Counted work, for tests: the times the steps were run, and the rows of the file the window holds.
    int stepRuns() const { return m_runs; }
    int sourceRows() const;

    // The commands the menu of a column offers (the texts), and doing one of them; the arguments are asked in a small window, or by the function set below (tests).
    QStringList columnMenuTexts(int column) const;
    bool doColumnCommand(int column, const QString &text);
    // Asks the arguments of a new step: `step` has its kind and the column set; `columns` are the names now. False: cancelled.
    void setStepAsker(std::function<bool(jp::office::sheet::DataStep *step, const QStringList &columns)> asker) { m_stepAsker = std::move(asker); }
    // Asked once when the window is closed with Cancel or Escape and the steps were changed; false keeps the window open (tests).
    void setDiscardAsker(std::function<bool()> asker) { m_discardAsker = std::move(asker); }
    void reject() override;
    void setLabelAsker(std::function<bool(QString *label)> asker) { m_labelAsker = std::move(asker); }

private:
    void rebuild(int select);
    void runAll();
    void showStep(int step);
    QMenu *makeColumnMenu(int column, QWidget *parent) const;
    QStringList columnsAt(int step) const;
    bool tryList(const QVector<jp::office::sheet::DataStep> &steps, int select, bool refuseNewFailure);
    void updateButtons();
    void askRename();
    void setNote(const QString &text);
    QString tooWideText() const;
    QStringList columnsBefore(int step) const;

    jp::office::sheet::DataConnection m_conn;
    jp::office::sheet::DataRows m_source;
    bool m_more;
    QVector<jp::office::sheet::DataStep> m_steps, m_original;
    int m_failed = -1, m_shown = -1, m_runs = 0;
    QString m_why, m_message;
    QListWidget *m_list = nullptr;
    QTableView *m_view = nullptr;
    StepsPreviewModel *m_model = nullptr;
    QLabel *m_head = nullptr, *m_note = nullptr;
    QPushButton *m_rename = nullptr, *m_edit = nullptr, *m_delete = nullptr, *m_up = nullptr, *m_down = nullptr, *m_add = nullptr, *m_load = nullptr;
    std::function<bool(jp::office::sheet::DataStep *, const QStringList &)> m_stepAsker;
    std::function<bool(QString *)> m_labelAsker;
    std::function<bool()> m_discardAsker;
    bool m_building = false, m_wide = false, m_noRows = false;
};

}   // namespace jp
