#include "app/worksheetgrid.h"

#include <QAction>
#include <QCoreApplication>
#include <QMenu>
#include <QWidgetAction>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

namespace jp {

namespace {
constexpr int kCell = 20, kLeft = 2, kTop = 22;
}

WorksheetGrid::WorksheetGrid(QWidget *parent)
    : QFrame(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(description());
    setAccessibleDescription(QCoreApplication::translate("jp::WorksheetGrid", "Arrow keys choose columns and rows; Enter inserts the worksheet."));
}

QString WorksheetGrid::description() const
{
    if (!m_rows || !m_cols) return QCoreApplication::translate("jp::WorksheetGrid", "Worksheet size");
    const QString columns = QCoreApplication::translate("jp::WorksheetGrid", "%n column", nullptr, m_cols);
    const QString rows = QCoreApplication::translate("jp::WorksheetGrid", "%n row", nullptr, m_rows);
    return QCoreApplication::translate("jp::WorksheetGrid", "Worksheet size: %1 by %2").arg(columns, rows);
}

void WorksheetGrid::choose(int columns, int rows)
{
    if (columns == m_cols && rows == m_rows) return;
    m_cols = columns;
    m_rows = rows;
    setAccessibleName(description());
    update();
}

void WorksheetGrid::keyPressEvent(QKeyEvent *e)
{
    const int rows = std::max(1, m_rows), cols = std::max(1, m_cols);
    switch (e->key()) {
    case Qt::Key_Right: choose(std::min(kColumns, cols + (m_cols ? 1 : 0)), rows); break;
    case Qt::Key_Left: choose(std::max(1, cols - 1), rows); break;
    case Qt::Key_Down: choose(cols, std::min(kRows, rows + (m_rows ? 1 : 0))); break;
    case Qt::Key_Up: choose(cols, std::max(1, rows - 1)); break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        pick();
        return;
    default:
        QFrame::keyPressEvent(e);
        return;
    }
}

QSize WorksheetGrid::sizeHint() const { return QSize(kColumns * kCell + 4, kRows * kCell + 26); }

void WorksheetGrid::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setPen(palette().text().color());
    p.drawText(QRect(4, 0, width(), 20), Qt::AlignVCenter,
               m_rows ? QCoreApplication::translate("jp::WorksheetGrid", "%1 × %2 Worksheet").arg(m_cols).arg(m_rows) : QCoreApplication::translate("jp::WorksheetGrid", "Insert Worksheet"));
    for (int r = 0; r < kRows; ++r)
        for (int c = 0; c < kColumns; ++c) {
            const QRect cell(kLeft + c * kCell, kTop + r * kCell, 17, 17);
            const bool on = r < m_rows && c < m_cols;
            p.fillRect(cell, on ? QColor(255, 210, 160) : palette().base().color());
            p.setPen(on ? QColor(220, 120, 40) : QColor(150, 150, 150));
            p.drawRect(cell.adjusted(0, 0, -1, -1));
        }
}

void WorksheetGrid::mouseMoveEvent(QMouseEvent *e)
{
    choose(std::clamp(int((e->position().x() - kLeft) / kCell) + 1, 1, kColumns), std::clamp(int((e->position().y() - kTop) / kCell) + 1, 1, kRows));
}

void WorksheetGrid::mousePressEvent(QMouseEvent *e)
{
    // (a press chooses where it is, so a touch with no move before it still picks the cell it is on)
    if (e) mouseMoveEvent(e);
    pick();
}

void WorksheetGrid::pick()
{
    if (m_rows && m_cols) Q_EMIT picked(m_cols, m_rows);
    if (QWidget *w = window(); w && (w->windowFlags() & Qt::Popup)) w->close();
}

QMenu *makeWorksheetMenu(QWidget *owner, const QList<QAction *> &actions, std::function<void(int, int)> insert)
{
    auto *m = new QMenu(owner);
    auto *grid = new WorksheetGrid();
    auto *wa = new QWidgetAction(m);
    wa->setDefaultWidget(grid);
    m->addAction(wa);
    for (QAction *a : actions) m->addAction(a);
    QObject::connect(grid, &WorksheetGrid::picked, m, [m, insert](int columns, int rows) {
        m->close();
        insert(columns, rows);
    });
    return m;
}

} // namespace jp
