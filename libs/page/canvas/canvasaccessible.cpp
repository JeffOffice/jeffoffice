#include "canvas/canvasaccessible.h"

#include "app/equationedit.h"
#include "app/settings.h"
#include "canvas/canvas.h"
#include "core/items.h"
#include "render/shapes.h"
#include "text/textengine.h"
#include "text/textprops.h"

#include <QAbstractScrollArea>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QTextCursor>
#include <QTextDocument>
#include <QWindow>

namespace jp {

namespace {

// The story an object shows, if any (a table: its first cell's).
QString storyOf(const Item *it)
{
    switch (it->type()) {
    case ItemType::Text: return static_cast<const TextItem *>(it)->storyId;
    case ItemType::Shape: return static_cast<const ShapeItem *>(it)->storyId;
    default: return QString();
    }
}

// How much of a story the name reads before it cuts the name short (the name is 120 characters at most, after white space is squeezed).
constexpr int kNameScan = 1000;
// The most characters of one table cell the table's value holds (real cells hold under 200).
constexpr int kMostCellChars = 2000;

// Characters `from` up to `to` (-1: the end) of a document, read without making all of its text.
QString rangeOf(const QTextDocument *d, int from, int to)
{
    if (!d) return QString();
    const int n = std::max(0, d->characterCount() - 1);
    from = std::clamp(from, 0, n);
    to = to < 0 ? n : std::clamp(to, from, n);
    QTextCursor c(const_cast<QTextDocument *>(d));
    c.setPosition(from);
    c.setPosition(to, QTextCursor::KeepAnchor);
    return c.selection().toPlainText();
}

QString shortText(const QString &s)
{
    const QString t = s.simplified();
    return t.size() > 120 ? t.left(117) + QStringLiteral("...") : t;
}

QAccessibleInterface *factory(const QString &className, QObject *object)
{
    if (className == QLatin1String("jp::Canvas") && object && object->isWidgetType()) return new CanvasAccessible(static_cast<Canvas *>(object));
    return nullptr;
}

} // namespace

void installCanvasAccessibility()
{
    static bool done = false;
    if (done) return;
    done = true;
    QAccessible::installFactory(factory);
}

// ---------------- one object ----------------
Item *PageObjectAccessible::item() const { return m_canvas ? m_canvas->editor()->doc()->item(m_id) : nullptr; }

bool PageObjectAccessible::isValid() const { return item() != nullptr; }

// (A table with cells is not the one typed in: the cell is, and it has its own interface.)
bool PageObjectAccessible::editing() const
{
    if (!m_canvas || !m_canvas->editor()->isEditingText() || m_canvas->editor()->textTarget().itemId != m_id) return false;
    const Item *it = item();
    if (!it) return false;
    if (it->type() != ItemType::Table) return true;
    // A table is typed in through its cell; with no cell to name (or too large to give cells) it is the one typed in, as it was.
    const Editor::TextTarget &tt = m_canvas->editor()->textTarget();
    return !(gridItem() && tt.row >= 0 && tt.col >= 0 && tt.row < static_cast<const TableItem *>(it)->rows && tt.col < static_cast<const TableItem *>(it)->cols);
}

PageObjectAccessible::~PageObjectAccessible()
{
    for (QAccessible::Id id : std::as_const(m_cells)) QAccessible::deleteAccessibleInterface(id);
}

// The cells' ids, given up: a reader may still hold a cell of a table that has gone, so the page keeps them (they say they are invalid) rather than freeing them with the table.
QList<QAccessible::Id> PageObjectAccessible::takeCells()
{
    const QList<QAccessible::Id> ids = m_cells.values();
    m_cells.clear();
    return ids;
}

// ---------------- a table's cells ----------------
// The table, when it gives its cells: one of at most kMostTableCells (a larger one is read whole through its value, as before).
const TableItem *PageObjectAccessible::gridItem() const
{
    const Item *it = item();
    if (!it || it->type() != ItemType::Table) return nullptr;
    const auto *t = static_cast<const TableItem *>(it);
    if (t->rows <= 0 || t->cols <= 0 || qint64(t->rows) * t->cols > CanvasAccessible::kMostTableCells || t->cells.size() != t->rows * t->cols) return nullptr;
    return t;
}

QAccessibleInterface *PageObjectAccessible::cellObject(int row, int col) const
{
    const TableItem *t = gridItem();
    if (!t || row < 0 || col < 0 || row >= t->rows || col >= t->cols) return nullptr;
    // A joined cell is the cell at its first row and column.
    for (int r = row; r >= 0; --r)
        for (int c = col; c >= 0; --c) {
            const TableCell &k = t->cell(r, c);
            if (!k.covered && r + k.rowSpan > row && c + k.colSpan > col) {
                row = r;
                col = c;
                r = -1;
                break;
            }
        }
    // (A table that changed shape keeps its cells: one now outside it says it is invalid, one still in it reads what is there. At most about 16,000 places are ever asked for, as a table
    // of at most kMostTableCells cells has at most that many row and column pairs over its shapes.)
    const quint64 key = (quint64(row) << 32) | quint32(col);
    auto it = m_cells.constFind(key);
    if (it != m_cells.constEnd())
        if (QAccessibleInterface *iface = QAccessible::accessibleInterface(*it)) return iface;
    auto *iface = new TableCellAccessible(m_canvas, m_id, row, col);
    m_cells.insert(key, QAccessible::registerAccessibleInterface(iface));
    return iface;
}

QAccessibleInterface *PageObjectAccessible::cellInEdit() const
{
    if (!m_canvas || !gridItem() || !m_canvas->editor()->isEditingText()) return nullptr;
    const Editor::TextTarget &tt = m_canvas->editor()->textTarget();
    return tt.itemId == m_id ? cellObject(tt.row, tt.col) : nullptr;
}

QList<QAccessibleInterface *> PageObjectAccessible::selectedCells() const
{
    QList<QAccessibleInterface *> out;
    if (QAccessibleInterface *c = cellInEdit()) out << c;
    return out;
}

int PageObjectAccessible::rowCount() const { const TableItem *t = gridItem(); return t ? t->rows : 0; }
int PageObjectAccessible::columnCount() const { const TableItem *t = gridItem(); return t ? t->cols : 0; }

// The children of a table are its cells that are not under a joined one, row by row.
int PageObjectAccessible::childCount() const
{
    const TableItem *t = gridItem();
    if (!t) return 0;
    int n = 0;
    for (const TableCell &k : t->cells) n += k.covered ? 0 : 1;
    return n;
}

QAccessibleInterface *PageObjectAccessible::child(int index) const
{
    const TableItem *t = gridItem();
    if (!t || index < 0) return nullptr;
    for (int r = 0; r < t->rows; ++r)
        for (int c = 0; c < t->cols; ++c)
            if (!t->cell(r, c).covered && index-- == 0) return cellObject(r, c);
    return nullptr;
}

int PageObjectAccessible::indexOfChild(const QAccessibleInterface *child) const
{
    const auto *cell = dynamic_cast<const TableCellAccessible *>(child);
    const TableItem *t = gridItem();
    if (!cell || !t || cellObject(cell->row(), cell->col()) != child) return -1;
    int n = 0;
    for (int r = 0; r < t->rows; ++r)
        for (int c = 0; c < t->cols; ++c) {
            if (t->cell(r, c).covered) continue;
            if (r == cell->row() && c == cell->col()) return n;
            ++n;
        }
    return -1;
}

QWindow *PageObjectAccessible::window() const { return m_canvas ? m_canvas->window()->windowHandle() : nullptr; }

QAccessibleInterface *PageObjectAccessible::parent() const { return m_canvas ? QAccessible::queryAccessibleInterface(m_canvas.data()) : nullptr; }

QString PageObjectAccessible::text(QAccessible::Text t) const
{
    const Item *it = item();
    if (!it) return QString();
    const Document *d = m_canvas->editor()->doc();
    if (t == QAccessible::Name) {
        const QString alt = it->altText.simplified();
        switch (it->type()) {
        case ItemType::Text: {
            const QString s = shortText(shownText(kNameScan));
            const QString kind = m_canvas->accessibleKind(*it);
            if (!kind.isEmpty()) return s.isEmpty() ? QCoreApplication::translate("Canvas", "%1, empty").arg(kind) : QCoreApplication::translate("Canvas", "%1: %2").arg(kind, s);
            return s.isEmpty() ? QCoreApplication::translate("Canvas", "Empty text box") : QCoreApplication::translate("Canvas", "Text box: %1").arg(s);
        }
        case ItemType::Picture:
            if (it->decorative) return QCoreApplication::translate("Canvas", "Picture, decorative");
            return alt.isEmpty() ? QCoreApplication::translate("Canvas", "Picture, no alt text") : QCoreApplication::translate("Canvas", "Picture: %1").arg(alt);
        case ItemType::Shape: {
            const ShapeDef *def = shapeDef(static_cast<const ShapeItem *>(it)->shape);
            const QString placeKind = m_canvas->accessibleKind(*it);
            const QString kind = !placeKind.isEmpty() ? placeKind : def && !def->name.isEmpty() ? def->name : QCoreApplication::translate("Canvas", "Shape");   // the library's names are translated
            const QString s = shortText(shownText(kNameScan));
            if (!alt.isEmpty()) return QCoreApplication::translate("Canvas", "%1: %2").arg(kind, alt);
            return s.isEmpty() ? kind : QCoreApplication::translate("Canvas", "%1: %2").arg(kind, s);
        }
        case ItemType::Line: return alt.isEmpty() ? QCoreApplication::translate("Canvas", "Line") : QCoreApplication::translate("Canvas", "Line: %1").arg(alt);
        case ItemType::Table: {
            const auto *tb = static_cast<const TableItem *>(it);
            return QCoreApplication::translate("Canvas", "Table, %1 rows by %2 columns").arg(tb->rows).arg(tb->cols);
        }
        case ItemType::Equation: {
            const QString line = equationReadableText(*static_cast<const EquationItem *>(it));
            return line.isEmpty() ? QCoreApplication::translate("Canvas", "Equation") : QCoreApplication::translate("Canvas", "Equation: %1").arg(shortText(line));
        }
        case ItemType::TextArt: return QCoreApplication::translate("Canvas", "Text art: %1").arg(shortText(static_cast<const TextArtItem *>(it)->text));
        case ItemType::Group: {
            // (Counted first: a cast inside the call makes lupdate loop forever.)
            const int n = int(static_cast<const GroupItem *>(it)->children.size());
            return QCoreApplication::translate("Canvas", "Group of %n object(s)", nullptr, n);
        }
        }
        return QString();
    }
    if (t == QAccessible::Description) {
        // Where it is and how big, in the units chosen in Options.
        const Settings &st = Settings::get();
        const QRectF b = it->bounds();
        QString s = QCoreApplication::translate("Canvas", "%1 from the left and %2 from the top, %3 wide and %4 tall.")
                        .arg(st.format(b.left()), st.format(b.top()), st.format(b.width()), st.format(b.height()));
        if (it->rotation != 0) s += QLatin1Char(' ') + QCoreApplication::translate("Canvas", "Turned %1 degrees.").arg(qRound(it->rotation));
        Q_UNUSED(d);
        return s;
    }
    if (t == QAccessible::Value) {
        if (it->type() == ItemType::Table && !editing()) return tableText(*static_cast<const TableItem *>(it));
        return storyOf(it).isEmpty() && !editing() ? QString() : plainText();
    }
    if (t == QAccessible::Help)
        return editing() ? QCoreApplication::translate("Canvas", "Typing in it. Escape stops typing and keeps it selected.") : QCoreApplication::translate("Canvas", "Selected. The arrow keys move it, Enter types in it, and Delete removes it.");
    return QString();
}

QRect PageObjectAccessible::rect() const
{
    const Item *it = item();
    return it && m_canvas ? m_canvas->screenRect(it->bounds()) : QRect();
}

QAccessible::Role PageObjectAccessible::role() const
{
    const Item *it = item();
    if (!it) return QAccessible::NoRole;
    switch (it->type()) {
    case ItemType::Text: return QAccessible::EditableText;
    case ItemType::Table: return editing() ? QAccessible::EditableText : QAccessible::Table;
    case ItemType::Group: return QAccessible::Grouping;
    case ItemType::Shape: return editing() ? QAccessible::EditableText : QAccessible::Graphic;
    default: return QAccessible::Graphic;
    }
}

QAccessible::State PageObjectAccessible::state() const
{
    QAccessible::State s;
    const Item *it = item();
    if (!it || !m_canvas) {
        s.invalid = true;
        return s;
    }
    s.focusable = true;
    s.selectable = true;
    const Editor *ed = m_canvas->editor();
    s.selected = ed->selection().contains(m_id) || editing();
    s.focused = m_canvas->hasFocus() && (editing() || (ed->selection().size() == 1 && ed->selection().first() == m_id));
    if (role() == QAccessible::EditableText) {
        s.editable = true;
        s.multiLine = true;
    }
    s.movable = s.sizeable = true;
    return s;
}

void *PageObjectAccessible::interface_cast(QAccessible::InterfaceType t)
{
    const Item *it = item();
    if (t == QAccessible::TextInterface && it && (editing() || !storyOf(it).isEmpty())) return static_cast<QAccessibleTextInterface *>(this);
    if (t == QAccessible::TableInterface && gridItem()) return static_cast<QAccessibleTableInterface *>(this);
    return nullptr;
}

// The document whose words the object has: what is being typed in it, or its story.
const QTextDocument *PageObjectAccessible::textDoc() const
{
    if (!m_canvas) return nullptr;
    Editor *ed = m_canvas->editor();
    if (editing()) return ed->editDoc();
    const Item *it = item();
    const QString sid = it ? storyOf(it) : QString();
    return sid.isEmpty() ? nullptr : ed->doc()->storyDoc(sid);
}

QString PageObjectAccessible::plainText() const { return plainRange(0, -1); }

// Characters `from` up to `to` (-1: the end), read from the document without making all of its text.
QString PageObjectAccessible::plainRange(int from, int to) const
{
    return rangeOf(textDoc(), from, to);
}

// A table's words: a row a line, a cell after a tab, at most kMostTableCells cells and kMostCellChars characters of each; when that leaves words out, the last line says so.
QString PageObjectAccessible::tableText(const TableItem &t) const
{
    const Document *doc = m_canvas->editor()->doc();
    QString out;
    int cells = 0;
    bool cut = false;
    for (int r = 0; r < t.rows && !cut; ++r) {
        if (r) out += QLatin1Char('\n');
        for (int c = 0; c < t.cols; ++c, ++cells) {
            if (cells >= CanvasAccessible::kMostTableCells) {
                cut = true;
                break;
            }
            if (c) out += QLatin1Char('\t');
            const TableCell &cell = t.cell(r, c);
            const QTextDocument *sd = cell.covered || cell.storyId.isEmpty() ? nullptr : doc->storyDoc(cell.storyId);
            if (!sd) continue;
            const int n = std::max(0, sd->characterCount() - 1);
            if (n > kMostCellChars) cut = true;
            QTextCursor cur(const_cast<QTextDocument *>(sd));
            cur.setPosition(std::min(kMostCellChars, n), QTextCursor::KeepAnchor);
            out += cur.selection().toPlainText();
        }
    }
    if (cut) out += QLatin1Char('\n') + QCoreApplication::translate("Canvas", "The rest of this table is too large to read here.");
    return out;
}

// A field (business information, a page number, a date) is one mark in the story, U+FFFC, which most screen readers skip: the name says the words the
// page draws in its place. (The text a screen reader reads while typing keeps the marks, one character for each position of the cursor.)
QString PageObjectAccessible::shownText(int limit) const
{
    if (!m_canvas) return QString();
    Editor *ed = m_canvas->editor();
    const Item *it = item();
    const QString sid = it ? storyOf(it) : QString();
    const Document *doc = ed->doc();
    const QTextDocument *d = editing() ? ed->editDoc() : (sid.isEmpty() ? nullptr : doc->storyDoc(sid));
    if (!d) return QString();
    FieldContext ctx;
    ctx.doc = doc;
    const auto loc = doc->find(m_id);
    ctx.pageNumber = loc.page >= 0 ? loc.page + 1 : 1;
    ctx.pageCount = int(doc->pages.size());
    ctx.mergeRecord = ed->mergeRecord();
    QString out;
    for (QTextBlock b = d->begin(); b.isValid() && (limit < 0 || out.size() < limit); b = b.next()) {
        if (b != d->begin()) out += QLatin1Char('\n');
        for (auto f = b.begin(); !f.atEnd(); ++f) {
            const QTextFragment part = f.fragment();
            const QString code = part.charFormat().stringProperty(tp::Field);
            if (code.isEmpty()) {
                out += limit >= 0 ? part.text().left(limit) : part.text();
                continue;
            }
            if (limit >= 0 && out.size() >= limit) break;
            const QString words = ctx.resolve(code);
            for (const QChar c : part.text()) out += c == QChar::ObjectReplacementCharacter ? words : QString(c);
        }
    }
    return out;
}

void PageObjectAccessible::selection(int selectionIndex, int *startOffset, int *endOffset) const
{
    *startOffset = *endOffset = 0;
    if (selectionIndex != 0 || !editing()) return;
    const QTextCursor &c = m_canvas->editor()->cursor();
    *startOffset = c.selectionStart();
    *endOffset = c.selectionEnd();
}

int PageObjectAccessible::selectionCount() const { return editing() && m_canvas->editor()->cursor().hasSelection() ? 1 : 0; }

void PageObjectAccessible::addSelection(int startOffset, int endOffset) { setSelection(0, startOffset, endOffset); }

void PageObjectAccessible::removeSelection(int)
{
    if (!editing()) return;
    QTextCursor c = m_canvas->editor()->cursor();
    c.clearSelection();
    m_canvas->editor()->setCursor(c);
}

void PageObjectAccessible::setSelection(int, int startOffset, int endOffset)
{
    if (!editing()) return;
    const int n = characterCount();
    QTextCursor c = m_canvas->editor()->cursor();
    c.setPosition(std::clamp(startOffset, 0, n));
    c.setPosition(std::clamp(endOffset, 0, n), QTextCursor::KeepAnchor);
    m_canvas->editor()->setCursor(c);
}

int PageObjectAccessible::cursorPosition() const { return editing() ? m_canvas->editor()->cursor().position() : 0; }

void PageObjectAccessible::setCursorPosition(int position)
{
    if (!editing()) return;
    QTextCursor c = m_canvas->editor()->cursor();
    c.setPosition(std::clamp(position, 0, characterCount()));
    m_canvas->editor()->setCursor(c);
}

QString PageObjectAccessible::text(int startOffset, int endOffset) const
{
    return plainRange(startOffset, endOffset);
}

int PageObjectAccessible::characterCount() const
{
    const QTextDocument *d = textDoc();
    return d ? std::max(0, d->characterCount() - 1) : 0;
}

QRect PageObjectAccessible::characterRect(int offset) const
{
    if (editing()) return m_canvas->caretScreenRect(offset);
    return rect();
}

int PageObjectAccessible::offsetAtPoint(const QPoint &point) const
{
    if (!m_canvas || !item()) return -1;
    const QPointF view = m_canvas->viewport()->mapFromGlobal(point);
    return m_canvas->textPosAt(m_id, m_canvas->toPage(view));
}

void PageObjectAccessible::scrollToSubstring(int, int)
{
    if (const Item *it = item()) m_canvas->ensureVisible(it->bounds());
}

QString PageObjectAccessible::attributes(int offset, int *startOffset, int *endOffset) const
{
    Q_UNUSED(offset);
    *startOffset = 0;
    *endOffset = characterCount();
    return QString();
}

// ---------------- one cell of a table ----------------
const TableItem *TableCellAccessible::tableItem() const
{
    if (!m_canvas) return nullptr;
    const Item *it = m_canvas->editor()->doc()->item(m_id);
    if (!it || it->type() != ItemType::Table) return nullptr;
    const auto *t = static_cast<const TableItem *>(it);
    if (qint64(t->rows) * t->cols > CanvasAccessible::kMostTableCells || t->cells.size() != t->rows * t->cols) return nullptr;
    if (m_row < 0 || m_col < 0 || m_row >= t->rows || m_col >= t->cols || t->cell(m_row, m_col).covered) return nullptr;
    return t;
}

bool TableCellAccessible::isValid() const { return tableItem() != nullptr; }

bool TableCellAccessible::editing() const
{
    if (!m_canvas || !m_canvas->editor()->isEditingText()) return false;
    const Editor::TextTarget &tt = m_canvas->editor()->textTarget();
    return tt.itemId == m_id && tt.row == m_row && tt.col == m_col && tableItem();
}

QWindow *TableCellAccessible::window() const { return m_canvas ? m_canvas->window()->windowHandle() : nullptr; }

QAccessibleInterface *TableCellAccessible::parent() const
{
    auto *page = m_canvas ? static_cast<CanvasAccessible *>(QAccessible::queryAccessibleInterface(m_canvas.data())) : nullptr;
    return page ? page->objectInterface(m_id) : nullptr;
}

const QTextDocument *TableCellAccessible::textDoc() const
{
    const TableItem *t = tableItem();
    if (!t) return nullptr;
    if (editing()) return m_canvas->editor()->editDoc();
    const QString sid = t->cell(m_row, m_col).storyId;
    return sid.isEmpty() ? nullptr : m_canvas->editor()->doc()->storyDoc(sid);
}

QString TableCellAccessible::text(QAccessible::Text t) const
{
    if (!tableItem()) return QString();
    if (t == QAccessible::Name) {
        const QString s = shortText(rangeOf(textDoc(), 0, kNameScan));
        return s.isEmpty() ? QCoreApplication::translate("Canvas", "Empty cell") : s;
    }
    if (t == QAccessible::Value) return rangeOf(textDoc(), 0, kMostCellChars);
    return QString();
}

QRect TableCellAccessible::rect() const
{
    const TableItem *t = tableItem();
    // (the cell as the table is turned: the box around it)
    return t ? m_canvas->screenRect(t->transform().map(QPolygonF(t->cellRect(m_row, m_col))).boundingRect()) : QRect();
}

QAccessible::State TableCellAccessible::state() const
{
    QAccessible::State s;
    if (!tableItem()) {
        s.invalid = true;
        return s;
    }
    s.focusable = s.selectable = true;
    if (editing()) {
        s.selected = s.editable = s.multiLine = true;
        s.focused = m_canvas->hasFocus();
    }
    return s;
}

void *TableCellAccessible::interface_cast(QAccessible::InterfaceType t)
{
    if (!tableItem()) return nullptr;
    if (t == QAccessible::TableCellInterface) return static_cast<QAccessibleTableCellInterface *>(this);
    if (t == QAccessible::TextInterface && textDoc()) return static_cast<QAccessibleTextInterface *>(this);
    return nullptr;
}

int TableCellAccessible::columnExtent() const { const TableItem *t = tableItem(); return t ? std::clamp(t->cell(m_row, m_col).colSpan, 1, t->cols - m_col) : 1; }
int TableCellAccessible::rowExtent() const { const TableItem *t = tableItem(); return t ? std::clamp(t->cell(m_row, m_col).rowSpan, 1, t->rows - m_row) : 1; }

void TableCellAccessible::selection(int selectionIndex, int *startOffset, int *endOffset) const
{
    *startOffset = *endOffset = 0;
    if (selectionIndex != 0 || !editing()) return;
    const QTextCursor &c = m_canvas->editor()->cursor();
    *startOffset = c.selectionStart();
    *endOffset = c.selectionEnd();
}

int TableCellAccessible::selectionCount() const { return editing() && m_canvas->editor()->cursor().hasSelection() ? 1 : 0; }

void TableCellAccessible::removeSelection(int)
{
    if (!editing()) return;
    QTextCursor c = m_canvas->editor()->cursor();
    c.clearSelection();
    m_canvas->editor()->setCursor(c);
}

void TableCellAccessible::setSelection(int, int startOffset, int endOffset)
{
    if (!editing()) return;
    const int n = characterCount();
    QTextCursor c = m_canvas->editor()->cursor();
    c.setPosition(std::clamp(startOffset, 0, n));
    c.setPosition(std::clamp(endOffset, 0, n), QTextCursor::KeepAnchor);
    m_canvas->editor()->setCursor(c);
}

int TableCellAccessible::cursorPosition() const { return editing() ? m_canvas->editor()->cursor().position() : 0; }

void TableCellAccessible::setCursorPosition(int position)
{
    if (!editing()) return;
    QTextCursor c = m_canvas->editor()->cursor();
    c.setPosition(std::clamp(position, 0, characterCount()));
    m_canvas->editor()->setCursor(c);
}

QString TableCellAccessible::text(int startOffset, int endOffset) const { return rangeOf(textDoc(), startOffset, endOffset); }

int TableCellAccessible::characterCount() const
{
    const QTextDocument *d = textDoc();
    return d ? std::max(0, d->characterCount() - 1) : 0;
}

QRect TableCellAccessible::characterRect(int offset) const { return editing() ? m_canvas->caretScreenRect(offset) : rect(); }

int TableCellAccessible::offsetAtPoint(const QPoint &point) const
{
    if (!m_canvas || !tableItem()) return -1;
    return m_canvas->textPosAt(m_id, m_canvas->toPage(m_canvas->viewport()->mapFromGlobal(point)), m_row, m_col);
}

void TableCellAccessible::scrollToSubstring(int, int)
{
    if (const TableItem *t = tableItem()) m_canvas->ensureVisible(t->bounds());
}

QString TableCellAccessible::attributes(int, int *startOffset, int *endOffset) const
{
    *startOffset = 0;
    *endOffset = characterCount();
    return QString();
}

// ---------------- the page ----------------
CanvasAccessible::CanvasAccessible(Canvas *c) : QAccessibleWidget(c, QAccessible::Client), m_watch(new QObject)
{
    Editor *ed = c->editor();
    for (auto changed : {&Editor::changed, &Editor::pageChanged, &Editor::viewChanged, &Editor::documentReplaced})
        QObject::connect(ed, changed, m_watch.get(), [this] { m_stale = true; });
    // A new slide or page is a new set of objects: a reader that keeps the old children is told to ask again.
    for (auto replaced : {&Editor::pageChanged, &Editor::documentReplaced})
        QObject::connect(ed, replaced, m_watch.get(), [this] {
            if (!QAccessible::isActive() || !widget()) return;
            QAccessibleEvent ev(widget(), QAccessible::ObjectReorder);
            QAccessible::updateAccessibility(&ev);
        });
}

CanvasAccessible::~CanvasAccessible()
{
    for (QAccessible::Id id : std::as_const(m_retiredCells)) QAccessible::deleteAccessibleInterface(id);
    for (QAccessible::Id id : std::as_const(m_ids)) QAccessible::deleteAccessibleInterface(id);
}

Canvas *CanvasAccessible::canvas() const { return static_cast<Canvas *>(widget()); }

static thread_local qint64 g_idsListed = 0;
qint64 CanvasAccessible::idsListedForTest() { return g_idsListed; }

QStringList CanvasAccessible::objectIds() const
{
    // A screen reader asks for the children one at a time: the list is made
    // when the publication has changed (or the page's objects were added to
    // without a signal), not for each child.
    const ItemList &items = canvas()->editor()->surfaceItems();
    if (!m_stale && m_listOf == &items && m_listSize == qsizetype(items.size())) return m_list;
    m_list.clear();
    g_idsListed += qint64(items.size());
    for (const ItemPtr &it : items)
        if (!it->hidden) m_list << it->id;   // (a screen reader passes over a hidden object)
    canvas()->accessibleReadingOrder(m_list);
    // Objects gone from the document let their interfaces go.
    const QSet<QString> onPage(m_list.cbegin(), m_list.cend());
    for (auto it = m_ids.begin(); it != m_ids.end();) {
        if (!onPage.contains(it.key()) && !canvas()->editor()->doc()->item(it.key())) {
            if (auto *gone = static_cast<PageObjectAccessible *>(QAccessible::accessibleInterface(it.value()))) m_retiredCells += gone->takeCells();
            QAccessible::deleteAccessibleInterface(it.value());
            it = m_ids.erase(it);
        } else ++it;
    }
    // A reader may still hold a cell of a table that is gone: they are kept, invalid, up to a limit (the oldest then go).
    while (m_retiredCells.size() > kMostRetiredCells) QAccessible::deleteAccessibleInterface(m_retiredCells.takeFirst());
    m_stale = false;
    m_listOf = &items;
    m_listSize = qsizetype(items.size());
    return m_list;
}

PageObjectAccessible *CanvasAccessible::objectInterface(const QString &id) const
{
    if (id.isEmpty() || !canvas()->editor()->doc()->item(id)) return nullptr;
    auto it = m_ids.constFind(id);
    if (it != m_ids.constEnd())
        if (auto *iface = static_cast<PageObjectAccessible *>(QAccessible::accessibleInterface(*it))) return iface;
    auto *iface = new PageObjectAccessible(canvas(), id);
    m_ids.insert(id, QAccessible::registerAccessibleInterface(iface));
    return iface;
}

int CanvasAccessible::childCount() const { return int(objectIds().size()) + QAccessibleWidget::childCount(); }

QAccessibleInterface *CanvasAccessible::child(int index) const
{
    const QStringList ids = objectIds();
    if (index < 0) return nullptr;
    if (index < ids.size()) return objectInterface(ids[index]);
    return QAccessibleWidget::child(index - int(ids.size()));
}

int CanvasAccessible::indexOfChild(const QAccessibleInterface *child) const
{
    if (!child) return -1;
    const QStringList ids = objectIds();
    for (int i = 0; i < ids.size(); ++i)
        if (m_ids.value(ids[i]) && QAccessible::accessibleInterface(m_ids.value(ids[i])) == child) return i;
    const int w = QAccessibleWidget::indexOfChild(child);
    return w < 0 ? -1 : int(ids.size()) + w;
}

QAccessibleInterface *CanvasAccessible::childAt(int x, int y) const
{
    Canvas *c = canvas();
    const QPoint view = c->viewport()->mapFromGlobal(QPoint(x, y));
    if (c->viewport()->rect().contains(view)) {
        const QString id = c->itemAt(c->toPage(view));
        if (!id.isEmpty()) return objectInterface(id);
    }
    return QAccessibleWidget::childAt(x, y);
}

QAccessibleInterface *CanvasAccessible::focusChild() const
{
    Canvas *c = canvas();
    if (!c->hasFocus()) return nullptr;
    const Editor *ed = c->editor();
    if (ed->isEditingText()) {
        PageObjectAccessible *obj = objectInterface(ed->textTarget().itemId);
        QAccessibleInterface *cell = obj ? obj->cellInEdit() : nullptr;   // in a table: the cell
        return cell ? cell : obj;
    }
    if (ed->selection().size() == 1) return objectInterface(ed->selection().first());
    return nullptr;
}

} // namespace jp
