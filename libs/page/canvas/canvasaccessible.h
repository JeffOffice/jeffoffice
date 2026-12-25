#pragma once
// What screen readers see of the page. The page (the Canvas) lists each
// object on it as a child, named by its kind and its text or alt text
// ("Text box: Spring sale", "Picture: a red barn"), with where it is and how
// big. The selected object is the focus, so Tab from object to object is
// read out; while typing, the object's text, cursor and selection are there
// to read, as in any text box.

#include <QAccessibleWidget>
#include <QHash>
#include <QPointer>
#include <QTextDocument>
#include <QStringList>
#include <memory>

namespace jp {

class Canvas;
class Item;
class TableItem;

// Registers the page's accessibility (once; Canvas's constructor calls it).
void installCanvasAccessibility();

class PageObjectAccessible;

// One cell of a table on the page (a joined cell is one, at its first row and column). Made when a reader asks for it.
class TableCellAccessible : public QAccessibleInterface, public QAccessibleTableCellInterface, public QAccessibleTextInterface {
public:
    TableCellAccessible(Canvas *c, const QString &tableId, int row, int col) : m_canvas(c), m_id(tableId), m_row(row), m_col(col) {}
    int row() const { return m_row; }
    int col() const { return m_col; }
    bool isValid() const override;
    QObject *object() const override { return nullptr; }
    QWindow *window() const override;
    QAccessibleInterface *parent() const override;
    QAccessibleInterface *child(int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface *) const override { return -1; }
    QAccessibleInterface *childAt(int, int) const override { return nullptr; }
    QAccessibleInterface *focusChild() const override { return nullptr; }
    QString text(QAccessible::Text t) const override;
    void setText(QAccessible::Text, const QString &) override {}
    QRect rect() const override;
    QAccessible::Role role() const override { return QAccessible::Cell; }
    QAccessible::State state() const override;
    void *interface_cast(QAccessible::InterfaceType t) override;

    bool isSelected() const override { return editing(); }
    QList<QAccessibleInterface *> columnHeaderCells() const override { return {}; }
    QList<QAccessibleInterface *> rowHeaderCells() const override { return {}; }
    int columnIndex() const override { return m_col; }
    int rowIndex() const override { return m_row; }
    int columnExtent() const override;
    int rowExtent() const override;
    QAccessibleInterface *table() const override { return parent(); }

    void selection(int selectionIndex, int *startOffset, int *endOffset) const override;
    int selectionCount() const override;
    void addSelection(int startOffset, int endOffset) override { setSelection(0, startOffset, endOffset); }
    void removeSelection(int selectionIndex) override;
    void setSelection(int selectionIndex, int startOffset, int endOffset) override;
    int cursorPosition() const override;
    void setCursorPosition(int position) override;
    QString text(int startOffset, int endOffset) const override;
    int characterCount() const override;
    QRect characterRect(int offset) const override;
    int offsetAtPoint(const QPoint &point) const override;
    void scrollToSubstring(int startIndex, int endIndex) override;
    QString attributes(int offset, int *startOffset, int *endOffset) const override;

private:
    const TableItem *tableItem() const;       // null when the table or the cell is gone
    const QTextDocument *textDoc() const;     // what is being typed in it, or its story
    bool editing() const;                     // the text cursor is in this cell
    QPointer<Canvas> m_canvas;
    QString m_id;
    int m_row, m_col;
};

// One object on the page.
class PageObjectAccessible : public QAccessibleInterface, public QAccessibleTextInterface, public QAccessibleTableInterface {
public:
    PageObjectAccessible(Canvas *c, const QString &id) : m_canvas(c), m_id(id) {}
    ~PageObjectAccessible() override;
    QString id() const { return m_id; }
    // A table's cell (the first cell of a joined one), made when asked for and kept; null when this is no table, or one too large to give its cells (kMostTableCells), or
    // the row and column are not in it.
    QAccessibleInterface *cellObject(int row, int col) const;
    // The cell the text cursor is in, when this is the table being typed in.
    QAccessibleInterface *cellInEdit() const;
    // How many cell objects this table has made (for tests of cost: only the cells asked for).
    QList<QAccessible::Id> takeCells();
    int cellsMadeForTest() const { return int(m_cells.size()); }

    bool isValid() const override;
    QObject *object() const override { return nullptr; }
    QWindow *window() const override;
    QAccessibleInterface *parent() const override;
    QAccessibleInterface *child(int index) const override;
    int childCount() const override;
    int indexOfChild(const QAccessibleInterface *child) const override;
    QAccessibleInterface *childAt(int, int) const override { return nullptr; }
    QAccessibleInterface *focusChild() const override { return cellInEdit(); }
    QString text(QAccessible::Text t) const override;
    void setText(QAccessible::Text, const QString &) override {}
    QRect rect() const override;
    QAccessible::Role role() const override;
    QAccessible::State state() const override;
    void *interface_cast(QAccessible::InterfaceType t) override;

    // A table's rows and columns (only a table that gives its cells).
    QAccessibleInterface *caption() const override { return nullptr; }
    QAccessibleInterface *summary() const override { return nullptr; }
    QAccessibleInterface *cellAt(int row, int column) const override { return cellObject(row, column); }
    int selectedCellCount() const override { return cellInEdit() ? 1 : 0; }
    QList<QAccessibleInterface *> selectedCells() const override;
    QString columnDescription(int) const override { return QString(); }
    QString rowDescription(int) const override { return QString(); }
    int selectedColumnCount() const override { return 0; }
    int selectedRowCount() const override { return 0; }
    int columnCount() const override;
    int rowCount() const override;
    QList<int> selectedColumns() const override { return {}; }
    QList<int> selectedRows() const override { return {}; }
    bool isColumnSelected(int) const override { return false; }
    bool isRowSelected(int) const override { return false; }
    bool selectRow(int) override { return false; }
    bool selectColumn(int) override { return false; }
    bool unselectRow(int) override { return false; }
    bool unselectColumn(int) override { return false; }
    void modelChange(QAccessibleTableModelChangeEvent *) override {}

    // Its text: the text being typed in it, or its story.
    void selection(int selectionIndex, int *startOffset, int *endOffset) const override;
    int selectionCount() const override;
    void addSelection(int startOffset, int endOffset) override;
    void removeSelection(int selectionIndex) override;
    void setSelection(int selectionIndex, int startOffset, int endOffset) override;
    int cursorPosition() const override;
    void setCursorPosition(int position) override;
    QString text(int startOffset, int endOffset) const override;
    int characterCount() const override;
    QRect characterRect(int offset) const override;
    int offsetAtPoint(const QPoint &point) const override;
    void scrollToSubstring(int startIndex, int endIndex) override;
    QString attributes(int offset, int *startOffset, int *endOffset) const override;

private:
    Item *item() const;
    bool editing() const;          // the text cursor is in it
    const QTextDocument *textDoc() const;
    QString plainText() const;
    QString plainRange(int from, int to) const;   // characters from..to (to -1: the end)
    QString tableText(const TableItem &t) const;
    const TableItem *gridItem() const;           // the table, when it gives its cells
    mutable QHash<quint64, QAccessible::Id> m_cells;   // the cells made (a table too large for cells has none)
    QString shownText(int limit = -1) const;     // the text as the page shows it: each field's words in place of its mark (for the name)
    QPointer<Canvas> m_canvas;
    QString m_id;
};

// The page: its objects, then its own controls (rulers, scroll bars).
class CanvasAccessible : public QAccessibleWidget {
public:
    explicit CanvasAccessible(Canvas *c);
    ~CanvasAccessible() override;
    int childCount() const override;
    QAccessibleInterface *child(int index) const override;
    int indexOfChild(const QAccessibleInterface *child) const override;
    QAccessibleInterface *childAt(int x, int y) const override;
    QAccessibleInterface *focusChild() const override;
    QAccessible::Role role() const override { return QAccessible::Document; }
    // The interface for an object (made once, then kept for it).
    PageObjectAccessible *objectInterface(const QString &id) const;
    // How many objects' ids have been listed to answer for the page's children since the program began, on this thread: a count for tests of cost (the list is made again
    // only when the publication changes, not for each child asked for).
    static qint64 idsListedForTest();
    // The most cells of a table its value reads (real tables hold under 200); past it the value's last line says the rest is left out.
    static constexpr int kMostTableCells = 2000;
    // The most cell objects kept of tables that are gone (a reader may hold one; real slides lose a few tables, with a few cells asked for each).
    static constexpr int kMostRetiredCells = 20000;

private:
    Canvas *canvas() const;
    QStringList objectIds() const;
    mutable QHash<QString, QAccessible::Id> m_ids;
    // The objects' ids, made again only after the publication changes.
    mutable QStringList m_list;
    mutable QList<QAccessible::Id> m_retiredCells;
    mutable bool m_stale = true;
    mutable const void *m_listOf = nullptr;   // the list of objects it was made from, and its size then
    mutable qsizetype m_listSize = -1;
    std::unique_ptr<QObject> m_watch;
};

} // namespace jp
