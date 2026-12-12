#pragma once
// The dialog that opens a text file of values: how its fields are separated and quoted (or cut at places, for columns of fixed width), the code page, the marks numbers are written with, the row to begin at, and how each column is read (as it is typed, as text,
// as a date in an order, or left out), with a preview of the first rows that follows every change. Where the request says so, each column's kind is first guessed from the first rows (see
// guessCsvColumns), shown in the box above the column, and left alone once the person has changed it. The preview reads at most the first megabyte of the file and shows 200 rows and 100
// columns, each field cut to 120 characters, so a huge file or a very long line opens it at once.

#include "sheet/csvimport.h"

#include <QByteArray>
#include <QDialog>
#include <QLocale>

#include <memory>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QTableWidget;

namespace jp {

struct TextImportRequest {
    QString path;
    QByteArray head;                              // the first bytes of the file (at most jp::office::sheet::kCsvPreviewBytes)
    qint64 size = 0;                              // the file's size
    QLocale locale;
    jp::office::sheet::CsvImport choices;         // in: what the file is found to be; out: what the person chose
    // Whether the kind of each column is proposed from the first rows (text, number, or date) for the person to change. Set only where the person sees the preview first.
    bool guessKinds = false;
    // Whether the decimal mark, thousands mark, and trailing minus are offered. Pasted text is entered as if typed, in the person's own marks, so it has none (the guess then reads what the paste makes).
    bool marks = true;
    // The title of the window, when it is not the one for opening a file as a workbook.
    QString title;
};

class TextImportDialog : public QDialog {
    Q_OBJECT
public:
    explicit TextImportDialog(const TextImportRequest &request, QWidget *parent = nullptr);
    // What the dialog says now.
    jp::office::sheet::CsvImport choices() const;
    // The preview's rows and columns now (for tests).
    int previewRows() const;
    int previewColumns() const;

private:
    void refresh();
    void fillKinds();
    void guessKinds(const jp::office::sheet::CsvImport &now);
    void fillRuler();
    void toggleBreak(int column);
    bool eventFilter(QObject *watched, QEvent *event) override;
    TextImportRequest m_request;
    QComboBox *m_encoding = nullptr, *m_quote = nullptr;
    QCheckBox *m_comma = nullptr, *m_semicolon = nullptr, *m_tab = nullptr, *m_space = nullptr, *m_pipe = nullptr, *m_merge = nullptr;
    QLineEdit *m_other = nullptr;
    QSpinBox *m_start = nullptr;
    QComboBox *m_decimal = nullptr, *m_thousands = nullptr;
    QCheckBox *m_minus = nullptr, *m_fixed = nullptr, *m_formulas = nullptr, *m_names = nullptr;
    QLineEdit *m_breaks = nullptr;
    QPlainTextEdit *m_ruler = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_note = nullptr;
    std::vector<QComboBox *> m_kinds;
    QVector<jp::office::sheet::CsvColumn> m_columns;   // what the person chose for each column so far (or what was guessed, for a column the person has not changed)
    QVector<bool> m_chosen;                            // the columns the person set (or the caller gave): a guess never replaces these
    QStringList m_unclearDates;                        // the columns kept as text because their dates fit more than one order
    bool m_columnsCut = false;
    bool m_filling = false;
};

} // namespace jp
