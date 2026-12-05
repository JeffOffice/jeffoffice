#pragma once
// The picker of Insert > Worksheet in every app: a hover grid of columns by rows (as Insert > Table has), used with the mouse or with the arrow keys and Enter. It makes no more than
// kColumns by kRows, which is far inside what a worksheet on a page may hold; a person can type past it once the worksheet is in.

#include "core/export.h"

#include <QFrame>
#include <QList>

#include <functional>

class QAction;
class QMenu;
class QWidget;

namespace jp {

class JO_COMMON_EXPORT WorksheetGrid : public QFrame {
    Q_OBJECT
public:
    static constexpr int kColumns = 10;
    static constexpr int kRows = 8;
    explicit WorksheetGrid(QWidget *parent = nullptr);
    QSize sizeHint() const override;
    // The size now chosen (0 by 0 until the pointer or a key chooses one).
    int columns() const { return m_cols; }
    int rows() const { return m_rows; }
    // What the grid says of itself to a person who cannot see it ("Worksheet size: 3 columns by 2 rows", and "1 column by 1 row").
    QString description() const;

Q_SIGNALS:
    void picked(int columns, int rows);

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    void choose(int columns, int rows);
    void pick();
    int m_rows = 0, m_cols = 0;
};

// The menu of the Worksheet button of every app: the grid, and then the actions given (each app's own commands, such as the blank one and From Clipboard). A pick closes the menu and calls `insert`.
JO_COMMON_EXPORT QMenu *makeWorksheetMenu(QWidget *owner, const QList<QAction *> &actions, std::function<void(int columns, int rows)> insert);

} // namespace jp
