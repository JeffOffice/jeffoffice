// JeffDeck's tests of what a screen reader gets of the slides: the slide view as a document whose children are the slide's objects in reading order, the names and words of each, the
// slide list's names, what is told when they change, and the limits. They ask the way a client does, through QAccessible, and record what is sent with an update handler.
#include "deckhelpers.h"
#include "canvas/canvasaccessible.h"

#include <QAccessible>

namespace {

struct Heard {
    QAccessible::Event type;
    QString name;
};
QVector<Heard> g_heard;

void record(QAccessibleEvent *event)
{
    Heard h{event->type(), QString()};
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
        fillSlides(w, {"Budget", "Two"});
        Editor *ed = w.editor();
        QTRY_COMPARE(pageOf(w)->text(QAccessible::Name), QStringLiteral("Slide 1 of 2: Budget"));
        ScreenReader reader;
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
        QCOMPARE(ScreenReader::count(QAccessible::NameChanged), 1);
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

    // Each thumbnail says its number and its title, "no title" when it has none, and hidden when the show skips it; a new title is told for its row alone.
    void theSlideListNamesEachSlide()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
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
        ScreenReader reader;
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

    // A slide with thousands of objects gives a screen reader a bounded list; a very long text gives a bounded value and name, and a big table a bounded value.
    void limitsHold()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"Big"});
        Editor *ed = w.editor();
        QAccessibleInterface *page = pageOf(w);
        const int before = page->childCount() - int(ed->surfaceItems().size());   // the page's own controls
        // One very long text, and a table of 4,096 cells (found by their names: the title and the other placeholders come first).
        const int length = jp::CanvasAccessible::kMostValueChars * 3;
        auto box = ed->newTextBox(QRectF(0, 0, 100, 100), QString());
        QTextCursor(ed->doc()->storyDoc(static_cast<TextItem *>(box.get())->storyId)).insertText(QString(length, QLatin1Char('w')));
        ed->surfaceItems().push_back(box);
        ItemPtr table = ed->newTable(QRectF(0, 0, 400, 400), 16, 256, QStringLiteral("None"));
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
        QCOMPARE(big->text(QAccessible::Value).size(), jp::CanvasAccessible::kMostValueChars);
        QVERIFY(big->text(QAccessible::Name).size() <= 120 + 10);
        QCOMPARE(big->textInterface()->characterCount(), length);   // (a screen reader that reads on gets the rest)
        QCOMPARE(grid->text(QAccessible::Value).count(QLatin1Char('z')), jp::CanvasAccessible::kMostTableCells);
        // Thousands of objects: a bounded list, the title still first.
        for (int i = 0; i < jp::CanvasAccessible::kMostObjects + 500; ++i) ed->surfaceItems().push_back(ed->newTextBox(QRectF(0, 0, 10, 10), QStringLiteral("x")));
        Q_EMIT ed->changed();
        QCOMPARE(page->childCount(), jp::CanvasAccessible::kMostObjects + before);
        QCOMPARE(page->child(0)->text(QAccessible::Name), QStringLiteral("Title: Big"));
    }
};

JP_TEST_CLASS(DeckSlideTextTests)
#include "tst_deck_slidetext.moc"
