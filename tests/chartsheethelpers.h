#pragma once
// For the window tests of Edit Data on a chart that has a workbook: the panel (libs/page/app/chartsheetedit.h) is answered through the same session a person's typing reaches (cells by row and column
// as the table of the old grid had them: row 0 and column 0 are the first row and column of the sheet).
#include "app/chartsheetedit.h"
#include "sheetedit/sheetpane.h"
#include "office/package.h"
#include <QApplication>
#include <QDialog>
#include <QTimer>
#include <QString>
#include <QtTest>

namespace jp::testing {

inline const char *kChartSheetDialog = "chartSheetDialog";

class SheetCells {
public:
    explicit SheetCells(QDialog *d) : m_dialog(qobject_cast<jp::ChartSheetEdit *>(d)) {}
    jp::ChartSheetEdit *dialog() const { return m_dialog; }
    jp::crunch::EditSession *session() const { return m_dialog && m_dialog->pane() ? m_dialog->pane()->session() : nullptr; }
    struct Cell {
        const SheetCells *cells;
        int row, col;
        const Cell *operator->() const { return this; }
        void setText(const QString &text) const
        {
            QVERIFY2(cells->session(), "no session");
            const auto out = cells->session()->type(0, quint32(row), quint32(col), text);
            QVERIFY2(out.ok, qPrintable(out.problem));
        }
    };
    Cell item(int row, int col) const { return Cell{this, row, col}; }

private:
    jp::ChartSheetEdit *m_dialog;
};

// The XML of a part of a workbook's package (empty for none).
inline QByteArray bookPart(const QByteArray &book, const QString &part = QStringLiteral("/xl/worksheets/sheet1.xml"))
{
    jp::office::Package package;
    return package.readLazy(book) ? package.part(part) : QByteArray();
}

// While a command that must not open a dialog runs: any modal widget that shows is closed and counted.
class NoModal {
public:
    NoModal()
    {
        m_poll.setInterval(20);
        QObject::connect(&m_poll, &QTimer::timeout, [this] {
            if (QWidget *m = QApplication::activeModalWidget()) {
                ++m_seen;
                m->close();
            }
        });
        m_poll.start();
    }
    int seen() const { return m_seen; }

private:
    QTimer m_poll;
    int m_seen = 0;
};

} // namespace jp::testing
