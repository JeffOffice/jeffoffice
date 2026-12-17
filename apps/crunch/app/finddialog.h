#pragma once
// The Find and Replace dialog: what to look for (with the marks ? and * for any one character and any run, and ~ to mean one of them itself), what to put in its place, and where to look
// (this sheet or the workbook, by rows or by columns, in formulas, values, or notes, matching case, matching whole cells). It stays open beside the sheet. It does no searching itself:
// it says what was asked (the window searches, a few thousand cells at a time) and shows the cells a List All found, as a list to click.

#include "core/findrun.h"

#include <QDialog>

#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabBar;
class QTreeWidget;

namespace jp {

class FindDialog : public QDialog {
    Q_OBJECT
public:
    explicit FindDialog(QWidget *parent = nullptr);

    enum class Tab { Find, Replace };
    void setTab(Tab tab);
    // Puts the cursor in Find what, with what is there selected.
    void focusFind();
    Tab tab() const;
    QString findText() const;
    QString replacement() const;
    // What the controls say, as options for a search (`sheet` and `within` are the window's to fill).
    crunch::FindOptions options() const;
    // A sentence at the bottom ("3 cells found", "Replaced 4 places"), and the cells a List All found (the names of the sheets are by their place in the workbook).
    void setStatus(const QString &text);
    void showResults(const std::vector<crunch::FoundCell> &hits, const QStringList &sheetNames, bool truncated);
    void clearResults();
    // Work is going on (a search is being made): the buttons that start a search are off, and Cancel stands where Close was.
    void setBusy(bool busy);
    QTreeWidget *results() const { return m_results; }
    // The format to look for (Find by format): none to look at the text only. `description` is what the dialog says it is.
    void setFormat(const std::shared_ptr<const jp::office::sheet::FormatChange> &format, const QString &description);
    std::shared_ptr<const jp::office::sheet::FormatChange> format() const { return m_format; }

Q_SIGNALS:
    void findNextRequested();
    void findAllRequested();
    void replaceRequested();
    void replaceAllRequested();
    void cancelRequested();
    void formatRequested();            // "Format…": the window asks for a format with the Format Cells dialog
    void formatFromCellRequested();    // "Format From Cell": the format of the cell with the cursor
    void resultChosen(int sheet, quint32 row, quint32 col);

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void updateTab();
    QTabBar *m_tabs = nullptr;
    QLineEdit *m_find = nullptr, *m_replace = nullptr;
    QComboBox *m_within = nullptr, *m_search = nullptr, *m_lookIn = nullptr;
    QCheckBox *m_case = nullptr, *m_whole = nullptr;
    QLabel *m_status = nullptr, *m_replaceLabel = nullptr;
    QPushButton *m_formatButton = nullptr, *m_formatFromCell = nullptr, *m_formatClear = nullptr;
    QLabel *m_formatLabel = nullptr;
    std::shared_ptr<const jp::office::sheet::FormatChange> m_format;
    QPushButton *m_findAll = nullptr, *m_findNext = nullptr, *m_replaceOne = nullptr, *m_replaceAll = nullptr, *m_close = nullptr;
    QTreeWidget *m_results = nullptr;
    bool m_busy = false;
};

} // namespace jp
