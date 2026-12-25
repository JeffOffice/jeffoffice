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

// One object on the page.
class PageObjectAccessible : public QAccessibleInterface, public QAccessibleTextInterface {
public:
    PageObjectAccessible(Canvas *c, const QString &id) : m_canvas(c), m_id(id) {}
    QString id() const { return m_id; }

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
    QAccessible::Role role() const override;
    QAccessible::State state() const override;
    void *interface_cast(QAccessible::InterfaceType t) override;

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
    // The most objects of a page a screen reader is given (real pages have under 200); the rest are left out.
    static constexpr int kMostObjects = 2000;
    // The most characters of an object's text a screen reader is given as its value (real text boxes hold under 5,000), of a table's cells 2,000 cells, and of its name, 120.
    static constexpr int kMostValueChars = 50000;
    static constexpr int kMostTableCells = 2000;

private:
    Canvas *canvas() const;
    QStringList objectIds() const;
    mutable QHash<QString, QAccessible::Id> m_ids;
    // The objects' ids, made again only after the publication changes.
    mutable QStringList m_list;
    mutable bool m_stale = true;
    mutable const void *m_listOf = nullptr;   // the list of objects it was made from, and its size then
    mutable qsizetype m_listSize = -1;
    std::unique_ptr<QObject> m_watch;
};

} // namespace jp
