// JeffDeck's tests of what a screen reader gets of the slides: the slide view as a document whose children are the slide's objects in reading order, the names and words of each, the
// slide list's names, what is told when they change, and the limits. They ask the way a client does, through QAccessible, and record what is sent with an update handler.
#include "deckhelpers.h"
#include "canvas/canvasaccessible.h"

#include "core/masteredit.h"
#include "core/sections.h"

#include <QAccessible>

namespace {

struct Heard {
    QAccessible::Event type;
    QString name;
    const QObject *object = nullptr;
};
QVector<Heard> g_heard;

void record(QAccessibleEvent *event)
{
    Heard h{event->type(), QString(), event->type() == QAccessible::ObjectDestroyed ? nullptr : event->object()};
    if (event->type() != QAccessible::ObjectDestroyed)
        if (QAccessibleInterface *i = event->accessibleInterface()) h.name = i->text(QAccessible::Name);
    g_heard << h;
}

// A screen reader that is listening, for as long as it lives (and nothing of it after).
struct ScreenReader {
    bool wasActive = QAccessible::isActive();
    QAccessible::UpdateHandler old;
    ScreenReader()
    {
        g_heard.clear();
        QAccessible::setActive(true);
        old = QAccessible::installUpdateHandler(record);
    }
    ~ScreenReader()
    {
        QAccessible::installUpdateHandler(old);
        QAccessible::setActive(wasActive);
        g_heard.clear();
    }
    // The page's own reports of its name, in order: not the slide list's, a label's, or any other part's, which are told by their own timers.
    static QStringList pageNames(const QObject *page)
    {
        QStringList names;
        for (const Heard &h : std::as_const(g_heard))
            if (h.type == QAccessible::NameChanged && h.object == page) names << h.name;
        return names;
    }
    // Every name report as "class: name", for a failure message.
    static QString allNames()
    {
        QStringList all;
        for (const Heard &h : std::as_const(g_heard))
            if (h.type == QAccessible::NameChanged) all << QString::fromLatin1(h.object ? h.object->metaObject()->className() : "?") + QLatin1String(": ") + h.name;
        return all.join(QLatin1Char('|'));
    }
    static int count(QAccessible::Event type, const QString &name = QString())
    {
        int n = 0;
        for (const Heard &h : std::as_const(g_heard))
            if (h.type == type && (name.isEmpty() || h.name == name)) ++n;
        return n;
    }
};

}

class DeckSlideTextTests : public QObject {
    Q_OBJECT
    static QAccessibleInterface *pageOf(DeckWindow &w) { return QAccessible::queryAccessibleInterface(w.canvas()); }
    // The names of the page's objects (not its rulers and scroll bars), in the order a screen reader meets them.
    static QStringList namesOf(DeckWindow &w)
    {
        QAccessibleInterface *page = pageOf(w);
        QStringList out;
        const int n = int(w.editor()->surfaceItems().size());
        for (int i = 0; i < n && i < page->childCount(); ++i) out << page->child(i)->text(QAccessible::Name);
        return out;
    }
    // The slide's table (the first object named as one).
    static QAccessibleInterface *tableOf(DeckWindow &w)
    {
        QAccessibleInterface *page = pageOf(w);
        for (int i = 0; i < page->childCount(); ++i)
            if (page->child(i)->text(QAccessible::Name).startsWith(QLatin1String("Table,"))) return page->child(i);
        return nullptr;
    }
    // A reader holds a cell of a table: the cell, its id, and the table's id (a held cell is checked by asking the toolkit whether it is still the object for that id).
    struct HeldCell {
        QAccessibleInterface *cell = nullptr;
        QAccessible::Id id = 0;
        QString tableId;
    };
    static HeldCell holdACell(DeckWindow &w)
    {
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(20, 200, 300, 100), 2, 2, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        for (int i = 0; i < 4; ++i) QTextCursor(ed->doc()->storyDoc(tb->cells[i].storyId)).insertText(QString(QChar('a' + i)));
        ed->addItem(table);
        HeldCell h;
        h.tableId = tb->id;
        QAccessibleInterface *grid = tableOf(w);
        if (!grid || !grid->tableInterface()) return h;
        h.cell = grid->tableInterface()->cellAt(1, 1);
        h.id = h.cell ? QAccessible::uniqueId(h.cell) : 0;
        return h;
    }
    // What a reader may do with a held cell that is no longer anything: every question answers (nothing, invalid), and the object is still the toolkit's for its id.
    static void verifyGone(const HeldCell &h, bool tableGone = true)
    {
        QVERIFY(h.cell);
        QCOMPARE(QAccessible::accessibleInterface(h.id), h.cell);
        QVERIFY(!h.cell->isValid());
        QVERIFY(h.cell->state().invalid);
        QVERIFY(h.cell->text(QAccessible::Name).isEmpty());
        QVERIFY(h.cell->text(QAccessible::Value).isEmpty());
        QVERIFY(h.cell->rect().isNull());
        QVERIFY(!tableGone || !h.cell->parent());
        QVERIFY(!h.cell->textInterface());
        QVERIFY(!h.cell->tableCellInterface());
    }

    static void addBox(DeckWindow &w, const QString &text)
    {
        Editor *ed = w.editor();
        ed->surfaceItems().push_back(ed->newTextBox(QRectF(10, 300, 200, 40), text));
        Q_EMIT ed->changed();
    }

private Q_SLOTS:
    // The slide is a document; its title is read first, then the other placeholders, then the other objects, however they are stacked.
    void theSlideIsReadTitleFirst()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"Budget", "Two"}, {{"First point"}, {"x"}});
        Editor *ed = w.editor();
        QAccessibleInterface *page = pageOf(w);
        QVERIFY(page);
        QCOMPARE(page->role(), QAccessible::Document);
        addBox(w, QStringLiteral("Loose words"));
        // Behind everything: the title is the last of the stack, and still the first read.
        ItemList &items = ed->surfaceItems();
        auto titleAt = std::find_if(items.begin(), items.end(), [](const ItemPtr &it) { return deck::placeholderType(*it) == QLatin1String("ctrTitle"); });
        QVERIFY(titleAt != items.end());
        std::rotate(titleAt, titleAt + 1, items.end());
        Q_EMIT ed->changed();
        const QStringList names = namesOf(w);
        QVERIFY2(names.size() >= 3, qPrintable(names.join('|')));
        QCOMPARE(names.first(), QStringLiteral("Title: Budget"));
        QCOMPARE(names.at(1), QStringLiteral("Subtitle: First point"));
        QCOMPARE(names.last(), QStringLiteral("Text box: Loose words"));
        // Its words, and the text interface of the one that holds some.
        QAccessibleInterface *title = page->child(0);
        QCOMPARE(title->text(QAccessible::Value), QStringLiteral("Budget"));
        QVERIFY(title->textInterface());
        QCOMPARE(title->textInterface()->characterCount(), 6);
        QCOMPARE(title->textInterface()->text(1, 4), QStringLiteral("udg"));
    }

    // A picture says its alternative text; a table its words, a row to a line and a cell after a tab.
    void picturesAndTablesAreRead()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        auto pic = std::make_shared<PictureItem>();
        pic->rect = QRectF(20, 20, 100, 80);
        pic->altText = QStringLiteral("A red barn");
        ed->surfaceItems().push_back(pic);
        ItemPtr table = ed->newTable(QRectF(20, 200, 300, 100), 2, 2, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        const QStringList words{"a", "b", "c", "d"};
        for (int i = 0; i < 4; ++i) QTextCursor(ed->doc()->storyDoc(tb->cells[i].storyId)).insertText(words[i]);
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        const QStringList names = namesOf(w);
        QVERIFY2(names.contains(QStringLiteral("Picture: A red barn")), qPrintable(names.join('|')));
        QVERIFY2(names.contains(QStringLiteral("Table, 2 rows by 2 columns")), qPrintable(names.join('|')));
        QAccessibleInterface *page = pageOf(w);
        for (int i = 0; i < int(names.size()); ++i)
            if (names[i].startsWith(QLatin1String("Table"))) QCOMPARE(page->child(i)->text(QAccessible::Value), QStringLiteral("a\tb\nc\td"));
    }

    // The page says its place and its slide's title, and a screen reader is told when they change: at a new slide, and at a new title.
    void thePageNamesTheSlide()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        ScreenReader reader;   // (with none listening, nothing is named)
        fillSlides(w, {"Budget", "Two"});
        Editor *ed = w.editor();
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 1 of 2: Budget"));
        g_heard.clear();
        ed->setCurrentPage(1);
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 2 of 2: Two"));
        QCOMPARE(ScreenReader::count(QAccessible::NameChanged, QStringLiteral("Slide 2 of 2: Two")), 1);
        // A title typed: one report for the run of keystrokes, not one each.
        g_heard.clear();
        for (const auto &it : ed->surfaceItems())
            if (deck::placeholderType(*it) == QLatin1String("title")) {
                QTextCursor c(ed->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId));
                c.movePosition(QTextCursor::End);
                for (const QChar ch : QStringLiteral(" more")) {
                    c.insertText(QString(ch));
                    Q_EMIT ed->changed();
                }
            }
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 2 of 2: Two more"));
        QVERIFY2(ScreenReader::pageNames(w.canvas()) == QStringList{QStringLiteral("Slide 2 of 2: Two more")}, qPrintable(ScreenReader::allNames()));
        // A slide the show skips says so.
        ed->doc()->pages[1]->hidden = true;
        Q_EMIT ed->changed();
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 2 of 2: Two more, hidden"));
        // One with no title.
        ed->setCurrentPage(0);
        for (const auto &it : ed->surfaceItems())
            if (deck::placeholderType(*it) == QLatin1String("ctrTitle")) ed->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId)->clear();
        ed->doc()->pages[0]->title.clear();
        Q_EMIT ed->changed();
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 1 of 2: no title"));
    }

    // Keys with the page told between them: each report is a new name, and the last is the whole title.
    void aTitleTypedSlowlyIsToldAsItGrows()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        ScreenReader reader;
        fillSlides(w, {"Budget", "Two"});
        Editor *ed = w.editor();
        ed->setCurrentPage(1);
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 2 of 2: Two"));
        g_heard.clear();
        for (const auto &it : ed->surfaceItems())
            if (deck::placeholderType(*it) == QLatin1String("title")) {
                QTextCursor c(ed->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId));
                c.movePosition(QTextCursor::End);
                for (const QChar ch : QStringLiteral("!?")) {
                    c.insertText(QString(ch));
                    Q_EMIT ed->changed();
                    QCoreApplication::processEvents();
                }
            }
        QTRY_VERIFY2(ScreenReader::pageNames(w.canvas()) == (QStringList{QStringLiteral("Slide 2 of 2: Two!"), QStringLiteral("Slide 2 of 2: Two!?")}), qPrintable(ScreenReader::allNames()));
    }

    // Each thumbnail says its number and its title, "no title" when it has none, and hidden when the show skips it; a new title is told for its row alone.
    void theSlideListNamesEachSlide()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        ScreenReader reader;   // (with none listening, nothing is named)
        fillSlides(w, {"Budget", "Plans", "Wrap up"});
        SlidesPane *pane = w.slidesPane();
        QAccessibleInterface *list = QAccessible::queryAccessibleInterface(pane);
        QVERIFY(list);
        QTRY_COMPARE(list->childCount(), 3);
        QTRY_COMPARE(list->child(0)->text(QAccessible::Name), QStringLiteral("Slide 1: Budget"));
        QCOMPARE(list->child(2)->text(QAccessible::Name), QStringLiteral("Slide 3: Wrap up"));
        QVERIFY(list->child(0)->state().selected);
        QVERIFY(!list->child(1)->state().selected);
        w.editor()->setCurrentPage(1);
        QTRY_VERIFY(list->child(1)->state().selected);
        QVERIFY(!list->child(0)->state().selected);
        g_heard.clear();
        w.editor()->doc()->pages[1]->hidden = true;
        w.editor()->doc()->pages[2]->title.clear();
        for (const auto &it : w.editor()->doc()->pages[2]->items)
            if (deck::placeholderType(*it) == QLatin1String("title")) w.editor()->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId)->clear();
        pane->refresh();
        QCOMPARE(list->child(1)->text(QAccessible::Name), QStringLiteral("Slide 2: Plans, hidden"));
        QCOMPARE(list->child(2)->text(QAccessible::Name), QStringLiteral("Slide 3: no title"));
        // (the list widget tells of a changed row itself too: each new name is heard at least once)
        QVERIFY(ScreenReader::count(QAccessible::NameChanged, QStringLiteral("Slide 2: Plans, hidden")) >= 1);
        QVERIFY(ScreenReader::count(QAccessible::NameChanged, QStringLiteral("Slide 3: no title")) >= 1);
        QVERIFY(ScreenReader::count(QAccessible::NameChanged) <= 4);   // the rows that changed, not the whole list
        QCOMPARE(ScreenReader::count(QAccessible::NameChanged, QStringLiteral("Slide 1: Budget")), 0);
        // A slide added: the list is told it is new.
        g_heard.clear();
        w.newSlide();
        QTRY_COMPARE(list->childCount(), 4);
        QTRY_VERIFY(ScreenReader::count(QAccessible::TableModelChanged) >= 1);
    }

    // Nothing a person could reach before is cut: a slide of thousands of objects lists them all, and a long text has all its words. A table too big to read whole says so at its end.
    void whatIsCutIsSaid()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"Big"});
        Editor *ed = w.editor();
        QAccessibleInterface *page = pageOf(w);
        const int before = page->childCount() - int(ed->surfaceItems().size());   // the page's own controls
        const int length = 150000;
        auto box = ed->newTextBox(QRectF(0, 0, 100, 100), QString());
        QTextCursor(ed->doc()->storyDoc(static_cast<TextItem *>(box.get())->storyId)).insertText(QString(length, QLatin1Char('w')));
        ed->surfaceItems().push_back(box);
        const int cells = jp::CanvasAccessible::kMostTableCells * 2;
        ItemPtr table = ed->newTable(QRectF(0, 0, 400, 400), 16, cells / 16, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        for (auto &cell : tb->cells) QTextCursor(ed->doc()->storyDoc(cell.storyId)).insertText(QStringLiteral("z"));
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        QAccessibleInterface *big = nullptr, *grid = nullptr;
        for (int i = 0; i < page->childCount(); ++i) {
            QAccessibleInterface *c = page->child(i);
            if (c->text(QAccessible::Name).startsWith(QLatin1String("Text box: www"))) big = c;
            if (c->text(QAccessible::Name).startsWith(QLatin1String("Table,"))) grid = c;
        }
        QVERIFY(big && grid);
        QVERIFY(big->text(QAccessible::Name).size() <= 120 + 10);
        QCOMPARE(big->text(QAccessible::Value).size(), length);   // (all of what it held before)
        QCOMPARE(big->textInterface()->characterCount(), length);
        const QString said = grid->text(QAccessible::Value);
        QCOMPARE(said.count(QLatin1Char('z')), jp::CanvasAccessible::kMostTableCells);
        QVERIFY2(said.endsWith(QStringLiteral("\nThe rest of this table is too large to read here.")), qPrintable(said.right(80)));
        // Thousands of objects: every one is listed, the title still first.
        const int many = 2500;
        for (int i = 0; i < many; ++i) ed->surfaceItems().push_back(ed->newTextBox(QRectF(0, 0, 10, 10), QStringLiteral("x")));
        Q_EMIT ed->changed();
        QCOMPARE(page->childCount(), int(ed->surfaceItems().size()) + before);
        QCOMPARE(page->child(0)->text(QAccessible::Name), QStringLiteral("Title: Big"));
        QVERIFY(page->child(int(ed->surfaceItems().size()) - 1));
    }

    // A table on the slide is a table of rows and columns whose cells are given one by one: each with its row, column, spans, and words. A cell is made when asked for.
    void aTableGivesItsCells()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(20, 200, 300, 100), 2, 3, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        const QStringList words{"a", "b", "c", "d", "e", "f"};
        for (int i = 0; i < 6; ++i) QTextCursor(ed->doc()->storyDoc(tb->cells[i].storyId)).insertText(words[i]);
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        QAccessibleInterface *grid = tableOf(w);
        QVERIFY(grid);
        QCOMPARE(grid->role(), QAccessible::Table);
        QAccessibleTableInterface *ti = grid->tableInterface();
        QVERIFY(ti);
        QCOMPARE(ti->rowCount(), 2);
        QCOMPARE(ti->columnCount(), 3);
        auto *obj = static_cast<jp::PageObjectAccessible *>(grid);
        QCOMPARE(obj->cellsMadeForTest(), 0);   // nothing made until a cell is asked for
        QAccessibleInterface *last = ti->cellAt(1, 2);
        QVERIFY(last);
        QCOMPARE(obj->cellsMadeForTest(), 1);
        QCOMPARE(last->role(), QAccessible::Cell);
        QCOMPARE(last->text(QAccessible::Name), QStringLiteral("f"));
        QCOMPARE(last->text(QAccessible::Value), QStringLiteral("f"));
        QVERIFY(last->tableCellInterface());
        QCOMPARE(last->tableCellInterface()->rowIndex(), 1);
        QCOMPARE(last->tableCellInterface()->columnIndex(), 2);
        QCOMPARE(last->tableCellInterface()->rowExtent(), 1);
        QCOMPARE(last->tableCellInterface()->columnExtent(), 1);
        QCOMPARE(last->parent(), grid);
        QCOMPARE(last->tableCellInterface()->table(), grid);
        QVERIFY(last->textInterface());
        QCOMPARE(grid->childCount(), 6);
        QCOMPARE(grid->child(1)->text(QAccessible::Name), QStringLiteral("b"));
        QCOMPARE(grid->child(5), last);
        QCOMPARE(grid->indexOfChild(last), 5);
        QVERIFY(!grid->child(6));
        QVERIFY(!ti->cellAt(2, 0));
        QCOMPARE(grid->text(QAccessible::Value), QStringLiteral("a\tb\tc\nd\te\tf"));
    }

    // A joined cell is one cell with its spans, the same cell for each place under it; the cells under it are not children.
    void aJoinedCellIsOneCell()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(20, 200, 300, 100), 3, 3, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        const QStringList words{"a", "b", "c", "d", "e", "f", "g", "h", "i"};
        for (int i = 0; i < 9; ++i) QTextCursor(ed->doc()->storyDoc(tb->cells[i].storyId)).insertText(words[i]);
        // a, b, d, and e are joined: two rows and two columns.
        tb->cells[0].colSpan = 2;
        tb->cells[0].rowSpan = 2;
        for (int i : {1, 3, 4}) tb->cells[i].covered = true;
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        QAccessibleInterface *grid = tableOf(w);
        QVERIFY(grid);
        QAccessibleTableInterface *ti = grid->tableInterface();
        QVERIFY(ti);
        QCOMPARE(ti->rowCount(), 3);
        QCOMPARE(ti->columnCount(), 3);
        QAccessibleInterface *joined = ti->cellAt(0, 0);
        QVERIFY(joined);
        for (const std::pair<int, int> at : {std::pair<int, int>{0, 1}, {1, 0}, {1, 1}}) QCOMPARE(ti->cellAt(at.first, at.second), joined);
        QCOMPARE(joined->text(QAccessible::Name), QStringLiteral("a"));
        QCOMPARE(joined->tableCellInterface()->columnExtent(), 2);
        QCOMPARE(joined->tableCellInterface()->rowExtent(), 2);
        QCOMPARE(joined->tableCellInterface()->rowIndex(), 0);
        QCOMPARE(joined->tableCellInterface()->columnIndex(), 0);
        QCOMPARE(ti->cellAt(1, 2)->tableCellInterface()->columnExtent(), 1);
        QCOMPARE(ti->cellAt(1, 2)->text(QAccessible::Name), QStringLiteral("f"));
        // Six children: the joined cell, c, f, g, h, and i.
        QCOMPARE(grid->childCount(), 6);
        QCOMPARE(grid->child(0), joined);
        QCOMPARE(grid->child(1)->text(QAccessible::Name), QStringLiteral("c"));
        QCOMPARE(grid->child(2)->text(QAccessible::Name), QStringLiteral("f"));
        QCOMPARE(grid->child(3)->text(QAccessible::Name), QStringLiteral("g"));
        QCOMPARE(grid->indexOfChild(joined), 0);
        QCOMPARE(grid->indexOfChild(ti->cellAt(2, 2)), 5);
        QVERIFY(!grid->child(6));
    }

    // A cell's place follows the table as it is turned: with the table turned a quarter, a cell that is wider than tall is taller than wide, and the cells together fill the table's own place.
    void aCellFollowsATurnedTable()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(100, 100, 300, 100), 2, 2, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        tb->rotation = 90;
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        QAccessibleInterface *grid = tableOf(w);
        QVERIFY(grid);
        QAccessibleTableInterface *ti = grid->tableInterface();
        QVERIFY(ti);
        QRect all;
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c) {
                const QRect cr = ti->cellAt(r, c)->rect();
                QVERIFY2(cr.height() > cr.width(), qPrintable(QStringLiteral("%1,%2: %3x%4").arg(r).arg(c).arg(cr.width()).arg(cr.height())));
                all = all.united(cr);
            }
        const QRect own = grid->rect();
        QVERIFY2(std::abs(all.left() - own.left()) <= 2 && std::abs(all.top() - own.top()) <= 2 && std::abs(all.right() - own.right()) <= 2 && std::abs(all.bottom() - own.bottom()) <= 2,
                 qPrintable(QStringLiteral("cells %1,%2 %3x%4 table %5,%6 %7x%8").arg(all.x()).arg(all.y()).arg(all.width()).arg(all.height()).arg(own.x()).arg(own.y()).arg(own.width()).arg(own.height())));
    }

    // A table with no cells to give (too large) is still typed in as it was: it is the editable text, with its text and cursor, and the focus.
    void aTableWithNoCellsIsTypedInAsBefore()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(0, 0, 400, 100), 1, jp::CanvasAccessible::kMostTableCells + 1, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        QTextCursor(ed->doc()->storyDoc(tb->cells[0].storyId)).insertText(QStringLiteral("hi"));
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        w.canvas()->setFocus();
        QTRY_VERIFY(w.canvas()->hasFocus());
        ScreenReader reader;
        ed->beginTextEdit(tb->id, 0, 0, 0);
        QAccessibleInterface *grid = tableOf(w);
        QVERIFY(grid);
        QCOMPARE(grid->role(), QAccessible::EditableText);
        QVERIFY(grid->state().editable);
        QVERIFY(grid->textInterface());
        QCOMPARE(grid->textInterface()->characterCount(), 2);
        QCOMPARE(pageOf(w)->focusChild(), grid);
        g_heard.clear();
        ed->insertText(QStringLiteral("x"));
        QTRY_VERIFY(ScreenReader::count(QAccessible::TextUpdated) >= 1);
        ed->endTextEdit();
    }

    // When typing ends, the cell is forgotten: coming into the same cell again is told as the focus again.
    void aCellEnteredAgainIsToldAgain()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(20, 200, 300, 100), 2, 2, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        for (int i = 0; i < 4; ++i) QTextCursor(ed->doc()->storyDoc(tb->cells[i].storyId)).insertText(QString(QChar('a' + i)));
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        w.canvas()->setFocus();
        QTRY_VERIFY(w.canvas()->hasFocus());
        ScreenReader reader;
        ed->beginTextEdit(tb->id, 0, 1, 1);
        QTRY_VERIFY(ScreenReader::count(QAccessible::Focus, QStringLiteral("d")) >= 1);
        ed->endTextEdit();
        // (The table stays selected, so nothing but the cursor says that the cell is entered again.)
        g_heard.clear();
        ed->beginTextEdit(tb->id, 0, 1, 1);
        QTRY_VERIFY(ScreenReader::count(QAccessible::Focus, QStringLiteral("d")) >= 1);
        ed->endTextEdit();
    }

    // A cell a reader still holds after its table is removed: it says it is invalid and answers, and is not freed under the reader.
    void aHeldCellOutlivesItsRemovedTable()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        const HeldCell h = holdACell(w);
        QVERIFY(h.cell);
        QCOMPARE(h.cell->text(QAccessible::Name), QStringLiteral("d"));
        ItemList &items = w.editor()->surfaceItems();
        items.erase(std::remove_if(items.begin(), items.end(), [&](const ItemPtr &it) { return it->id == h.tableId; }), items.end());
        Q_EMIT w.editor()->changed();
        pageOf(w)->childCount();   // (the page lists its objects again, and lets the table's go)
        verifyGone(h);
    }

    // The same after Undo takes the table's insertion back.
    void aHeldCellOutlivesUndoOfItsTable()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        const HeldCell h = holdACell(w);
        QVERIFY(h.cell);
        w.editor()->undo();
        QVERIFY(!w.editor()->doc()->item(h.tableId));
        pageOf(w)->childCount();
        verifyGone(h);
    }

    // After a change of slide the held cell is safe to ask (its table is on the other slide), and is the same cell when the slide comes back.
    void aHeldCellSurvivesASlideChange()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One", "Two"});
        w.editor()->setCurrentPage(0);
        const HeldCell h = holdACell(w);
        QVERIFY(h.cell);
        w.editor()->setCurrentPage(1);
        pageOf(w)->childCount();
        QCOMPARE(QAccessible::accessibleInterface(h.id), h.cell);
        h.cell->text(QAccessible::Name);
        h.cell->rect();
        h.cell->state();
        QVERIFY(h.cell->parent() == nullptr || h.cell->parent()->role() == QAccessible::Table);
        w.editor()->setCurrentPage(0);
        QCOMPARE(tableOf(w)->tableInterface()->cellAt(1, 1), h.cell);
        QCOMPARE(h.cell->text(QAccessible::Name), QStringLiteral("d"));
    }

    // After rows are taken away the held cell outside the table says it is invalid and the cells left still read; a cell's spans never reach past the table.
    void aHeldCellAfterTheTableShrinks()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        const HeldCell h = holdACell(w);
        QVERIFY(h.cell);
        auto *tb = static_cast<TableItem *>(w.editor()->doc()->item(h.tableId));
        QVERIFY(tb);
        tb->cells[0].colSpan = 99;   // (a file that says more than the table has)
        tb->cells[0].rowSpan = 99;
        QCOMPARE(tableOf(w)->tableInterface()->cellAt(0, 0)->tableCellInterface()->columnExtent(), 2);
        QCOMPARE(tableOf(w)->tableInterface()->cellAt(0, 0)->tableCellInterface()->rowExtent(), 2);
        tb->cells[0].colSpan = tb->cells[0].rowSpan = 1;
        tb->rows = 1;
        tb->rowH.resize(1);
        tb->cells.resize(2);
        Q_EMIT w.editor()->changed();
        verifyGone(h, false);
        QAccessibleTableInterface *ti = tableOf(w)->tableInterface();
        QVERIFY(ti);
        QCOMPARE(ti->rowCount(), 1);
        QVERIFY(!ti->cellAt(1, 1));
        QCOMPARE(ti->cellAt(0, 1)->text(QAccessible::Name), QStringLiteral("b"));
        QCOMPARE(tableOf(w)->childCount(), 2);
    }

    // The limit is kept: a table of the most cells gives its cells, one cell more gives none and says the same as before.
    void aTableOverTheLimitGivesNoCells()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        const int most = jp::CanvasAccessible::kMostTableCells;
        ed->surfaceItems().push_back(ed->newTable(QRectF(0, 0, 400, 400), 40, most / 40, QStringLiteral("None")));
        ed->surfaceItems().push_back(ed->newTable(QRectF(0, 0, 400, 400), 1, most + 1, QStringLiteral("None")));
        Q_EMIT ed->changed();
        QAccessibleInterface *page = pageOf(w);
        QAccessibleInterface *fits = nullptr, *over = nullptr;
        for (int i = 0; i < page->childCount(); ++i) {
            QAccessibleInterface *c = page->child(i);
            if (c->text(QAccessible::Name) == QStringLiteral("Table, 40 rows by %1 columns").arg(most / 40)) fits = c;
            if (c->text(QAccessible::Name) == QStringLiteral("Table, 1 rows by %1 columns").arg(most + 1)) over = c;
        }
        QVERIFY(fits && over);
        QVERIFY(fits->tableInterface());
        QCOMPARE(fits->childCount(), most);
        QVERIFY(!over->tableInterface());
        QCOMPARE(over->childCount(), 0);
        QVERIFY(over->text(QAccessible::Value).endsWith(QStringLiteral("The rest of this table is too large to read here.")));
    }

    // With the cursor in a cell, the cell is the focus, and a change to its words (or the cursor coming to another cell) is told for that cell.
    void theCellWithTheCursorIsTheFocus()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(20, 200, 300, 100), 2, 2, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        const QStringList words{"a", "b", "c", "d"};
        for (int i = 0; i < 4; ++i) QTextCursor(ed->doc()->storyDoc(tb->cells[i].storyId)).insertText(words[i]);
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        w.canvas()->setFocus();
        QTRY_VERIFY(w.canvas()->hasFocus());
        ScreenReader reader;
        ed->beginTextEdit(tb->id, 0, 1, 0);
        QAccessibleInterface *page = pageOf(w);
        QAccessibleInterface *focus = page->focusChild();
        QVERIFY(focus);
        QCOMPARE(focus->role(), QAccessible::Cell);
        QCOMPARE(focus->text(QAccessible::Name), QStringLiteral("c"));
        QVERIFY(focus->state().focused);
        QCOMPARE(focus->tableCellInterface()->rowIndex(), 1);
        QCOMPARE(focus->tableCellInterface()->columnIndex(), 0);
        QVERIFY(focus->textInterface());
        QCOMPARE(focus->textInterface()->characterCount(), 1);
        QCOMPARE(focus->parent()->role(), QAccessible::Table);   // (the table is not the one typed in)
        QTRY_VERIFY(ScreenReader::count(QAccessible::Focus, QStringLiteral("c")) >= 1);
        // Typing is told for the cell.
        g_heard.clear();
        ed->insertText(QStringLiteral("x"));
        QTRY_VERIFY(ScreenReader::count(QAccessible::TextUpdated) + ScreenReader::count(QAccessible::TextCaretMoved) >= 1);
        for (const Heard &h : std::as_const(g_heard))
            if (h.type == QAccessible::TextUpdated || h.type == QAccessible::TextCaretMoved) QCOMPARE(h.name, QStringLiteral("xc"));
        // The cursor coming to the next cell: that cell is told as the focus once.
        g_heard.clear();
        ed->beginTextEdit(tb->id, 0, 1, 1);
        QCOMPARE(page->focusChild()->text(QAccessible::Name), QStringLiteral("d"));
        QTRY_VERIFY(ScreenReader::count(QAccessible::Focus, QStringLiteral("d")) >= 1);
        ed->endTextEdit();
    }

    // A small table reads whole, with no line about what is left out.
    void aSmallTableIsReadWhole()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        ItemPtr table = ed->newTable(QRectF(0, 0, 400, 100), 2, 2, QStringLiteral("None"));
        auto *tb = static_cast<TableItem *>(table.get());
        for (auto &cell : tb->cells) QTextCursor(ed->doc()->storyDoc(cell.storyId)).insertText(QStringLiteral("q"));
        ed->surfaceItems().push_back(table);
        Q_EMIT ed->changed();
        QAccessibleInterface *page = pageOf(w);
        for (int i = 0; i < page->childCount(); ++i)
            if (page->child(i)->text(QAccessible::Name).startsWith(QLatin1String("Table,"))) QCOMPARE(page->child(i)->text(QAccessible::Value), QStringLiteral("q\tq\nq\tq"));
    }

    // With no screen reader there is no work: the page's name and the thumbnails' names are not worked out for each edit. One that starts later is given the right names.
    void nothingIsDoneWithoutAScreenReader()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"Budget", "Plans", "Wrap up"});
        Editor *ed = w.editor();
        SlidesPane *pane = w.slidesPane();
        const bool wasActive = QAccessible::isActive();
        QAccessible::setActive(false);
        QCoreApplication::processEvents();
        const int nameWork = w.canvas()->nameWorkForTest(), looks = pane->titleLooksForTest();
        TextItem *title = nullptr;
        for (const auto &it : ed->surfaceItems())
            if (!title && deck::placeholderType(*it) == QLatin1String("ctrTitle")) title = static_cast<TextItem *>(it.get());
        QVERIFY(title);
        QTextCursor c(ed->doc()->storyDoc(title->storyId));
        c.movePosition(QTextCursor::End);
        for (const QChar ch : QStringLiteral(" later")) {
            c.insertText(QString(ch));
            Q_EMIT ed->changed();
            pane->refresh();
            QCoreApplication::processEvents();
        }
        QCOMPARE(w.canvas()->nameWorkForTest(), nameWork);
        QCOMPARE(pane->titleLooksForTest(), looks);
        // A reader starts: the names are right at once.
        {
            ScreenReader reader;
            QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 1 of 3: Budget later"));
            QAccessibleInterface *list = QAccessible::queryAccessibleInterface(pane);
            QTRY_COMPARE(list->child(0)->text(QAccessible::Name), QStringLiteral("Slide 1: Budget later"));
            QCOMPARE(list->child(2)->text(QAccessible::Name), QStringLiteral("Slide 3: Wrap up"));
            // With it listening the work is bounded: a run of keystrokes in one title is one look in the list, however many slides there are, and one working out of the name.
            QTRY_VERIFY(w.canvas()->nameWorkForTest() > nameWork);
            const int work = w.canvas()->nameWorkForTest(), seen = pane->titleLooksForTest();
            for (const QChar ch : QStringLiteral(" more")) {
                c.insertText(QString(ch));
                Q_EMIT ed->changed();
                pane->refresh();
            }
            QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 1 of 3: Budget later more"));
            QCOMPARE(w.canvas()->nameWorkForTest(), work + 1);
            QCOMPARE(pane->titleLooksForTest(), seen + 5);   // (the changed slide, once for each rebuild; the others are kept)
            QCOMPARE(list->child(0)->text(QAccessible::Name), QStringLiteral("Slide 1: Budget later more"));
        }
        QAccessible::setActive(wasActive);
    }

    // The page names the slide master or layout being edited, not the slide it was opened from.
    void theMasterIsNamedWhileItIsEdited()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"Budget", "Two"});
        ScreenReader reader;
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 1 of 2: Budget"));
        w.editMasters();
        const MasterPage *m = w.editor()->doc()->master(w.editor()->masterView());
        QVERIFY(m);
        const QString expected = (deck::isSlideMaster(*m) ? QStringLiteral("Slide master: %1") : QStringLiteral("Layout: %1")).arg(m->name);
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), expected);
        w.closeMasters();
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 1 of 2: Budget"));
    }

    // A new slide is a new set of objects: a screen reader that keeps the old ones is told the page's children changed.
    void aSlideChangeTellsTheChildrenChanged()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"Budget", "Two"});
        pageOf(w)->childCount();
        ScreenReader reader;
        w.editor()->setCurrentPage(1);
        QTRY_VERIFY(ScreenReader::count(QAccessible::ObjectReorder) >= 1);
    }

    // A thumbnail's cell is the row it names even with section headings and a folded section.
    void theSlideListMapsRowsToCellsWithSections()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"Alpha", "Beta", "Gamma", "Delta"});
        deck::addSection(*w.editor()->doc(), 0, QStringLiteral("First"));
        deck::addSection(*w.editor()->doc(), 2, QStringLiteral("Second"));
        SlidesPane *pane = w.slidesPane();
        pane->refresh();
        pane->setCollapsed(0, true);
        QAccessibleInterface *list = QAccessible::queryAccessibleInterface(pane);
        QVERIFY(list);
        QCOMPARE(pane->count(), 6);
        QCOMPARE(list->childCount(), 6);
        for (int r = 0; r < pane->count(); ++r)
            QCOMPARE(list->child(r)->text(QAccessible::Name), pane->item(r)->data(Qt::AccessibleTextRole).toString().isEmpty() ? pane->item(r)->text() : pane->item(r)->data(Qt::AccessibleTextRole).toString());
        ScreenReader reader;
        w.editor()->doc()->pages[3]->hidden = true;
        pane->refresh();
        const int row = pane->rowOfSlide(3);
        QCOMPARE(list->child(row)->text(QAccessible::Name), QStringLiteral("Slide 4: Delta, hidden"));
        QVERIFY(ScreenReader::count(QAccessible::NameChanged, QStringLiteral("Slide 4: Delta, hidden")) >= 1);
    }

    // A shape deleted while a screen reader holds it: the question gets an empty answer, and the interface is gone once the page's list is made again. Indexes out of range have no child.
    void aDeletedShapeAndOutOfRangeIndexes()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One"});
        Editor *ed = w.editor();
        addBox(w, QStringLiteral("Soon gone"));
        QAccessibleInterface *page = pageOf(w);
        const int last = int(ed->surfaceItems().size()) - 1;
        QAccessibleInterface *box = page->child(last);
        QVERIFY(box);
        QCOMPARE(box->text(QAccessible::Name), QStringLiteral("Text box: Soon gone"));
        const QAccessible::Id id = QAccessible::uniqueId(box);
        ed->surfaceItems().pop_back();   // (no change signal yet: the list is still the old one)
        QAccessibleInterface *held = QAccessible::accessibleInterface(id);
        QVERIFY(held);
        QVERIFY(!held->isValid());
        QCOMPARE(held->text(QAccessible::Name), QString());
        QCOMPARE(held->text(QAccessible::Value), QString());
        QVERIFY(!held->textInterface() || held->textInterface()->characterCount() == 0);
        Q_EMIT ed->changed();
        const int n = page->childCount();
        QVERIFY(!QAccessible::accessibleInterface(id));
        QVERIFY(!page->child(-1));
        QVERIFY(!page->child(n));
        QVERIFY(!page->child(n + 100000));
        QCOMPARE(page->indexOfChild(nullptr), -1);
        QAccessibleInterface *title = page->child(0);
        QVERIFY(title && title->textInterface());
        QCOMPARE(title->textInterface()->text(-5, 3), QStringLiteral("One"));
        QCOMPARE(title->textInterface()->text(2, 1000), QStringLiteral("e"));
        QCOMPARE(title->textInterface()->text(1000, 2000), QString());
        QVERIFY(!title->child(0));
    }
};

JP_TEST_CLASS(DeckSlideTextTests)
#include "tst_deck_slidetext.moc"
