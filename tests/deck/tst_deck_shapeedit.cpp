// Where a word of a shape is drawn on the page just before the words are typed in, while they are, and just after (JeffDeck types in a shape through the page's own drawing, so
// the words must not move).
#include "../isolatesettings.h"
#include "deckhelpers.h"
#include "../shapeeditpage.h"

#include "app/theme.h"
#include "../withdialog.h"
#include <QScrollArea>
#include <QScrollBar>

using namespace jp;

class DeckShapeEditTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        initDeckTestCase();
    }

    void theMarkedWordStaysWhereThePageDrawsItWhileTheWordsAreTypedIn_data()
    {
        QTest::addColumn<QString>("preset");
        QTest::addColumn<int>("anchor");
        QTest::addColumn<bool>("flipAcross");
        QTest::addColumn<bool>("flipDown");
        QTest::addColumn<double>("turn");
        QTest::addColumn<int>("direction");
        QTest::addColumn<int>("allowed");
        const QString rect = QStringLiteral("rect");
        QTest::newRow("plain top") << rect << 0 << false << false << 0.0 << 0 << 2;
        QTest::newRow("plain middle") << rect << 1 << false << false << 0.0 << 0 << 2;
        QTest::newRow("plain bottom") << rect << 2 << false << false << 0.0 << 0 << 2;
        QTest::newRow("flipped across, top") << rect << 0 << true << false << 0.0 << 0 << 2;
        QTest::newRow("flipped across, middle") << rect << 1 << true << false << 0.0 << 0 << 2;
        QTest::newRow("flipped down, top") << rect << 0 << false << true << 0.0 << 0 << 2;
        QTest::newRow("flipped down, middle") << rect << 1 << false << true << 0.0 << 0 << 2;
        QTest::newRow("flipped down, bottom") << rect << 2 << false << true << 0.0 << 0 << 2;
        QTest::newRow("shape turned 90, top") << rect << 0 << false << false << 90.0 << 0 << 2;
        QTest::newRow("shape turned 90, middle") << rect << 1 << false << false << 90.0 << 0 << 2;
        QTest::newRow("words turned 90, top") << rect << 0 << false << false << 0.0 << 1 << 2;
        QTest::newRow("words turned 90, middle") << rect << 1 << false << false << 0.0 << 1 << 2;
        QTest::newRow("words turned 270, bottom") << rect << 2 << false << false << 0.0 << 2 << 2;
        QTest::newRow("ellipse, middle") << QStringLiteral("ellipse") << 1 << false << false << 0.0 << 0 << 2;
        QTest::newRow("arrow flipped across, middle") << QStringLiteral("rightArrow") << 1 << true << false << 0.0 << 0 << 2;
    }
    void theMarkedWordStaysWhereThePageDrawsItWhileTheWordsAreTypedIn()
    {
        QFETCH(QString, preset);
        QFETCH(int, anchor);
        QFETCH(bool, flipAcross);
        QFETCH(bool, flipDown);
        QFETCH(double, turn);
        QFETCH(int, direction);
        QFETCH(int, allowed);
        shapeedit::Case c;
        c.preset = preset;
        c.anchor = anchor == 0 ? VAlign::Top : anchor == 1 ? VAlign::Middle : VAlign::Bottom;
        c.flipAcross = flipAcross;
        c.flipDown = flipDown;
        c.turn = turn;
        c.direction = direction;
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        w.editor()->setDocument(std::move(d));
        const shapeedit::Offsets o = shapeedit::measure(w, c);
        qInfo("OFFSET deck | %s | during %d px | after %d px | word at %d,%d", QTest::currentDataTag(), o.during, o.after, o.before.left(), o.before.top());
        QVERIFY2(o.during < 9999, "no red word was drawn");
        QVERIFY2(allowed < 0 || o.during <= allowed, qPrintable(QStringLiteral("the word moved %1 px when the words were typed in").arg(o.during)));
        QVERIFY2(o.after <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(o.after)));
    }

    // The Shapes gallery lists each category once (a shape the library registers late still goes under its own category), and every picture of a list is fully inside that list,
    // so that the title of the next category never covers one.
    void theShapesGalleryHasOneTitlePerCategoryAndNoPictureUnderATitle()
    {
        jp::applyUiTheme(1);   // (the app's own style sheet changes how a list lays its pictures out)
        struct Reset { ~Reset() { jp::applyUiTheme(0); } } reset;
        QVector<GalleryItem> items;
        QStringList categoryOrder;
        for (const auto &s : shapeLibrary()) {
            items << GalleryItem{s.id, s.name, shapeIcon(s.id), s.category};
            if (!categoryOrder.contains(s.category)) categoryOrder << s.category;
        }
        // (A popup higher than the screen is the case that squeezed the lists: more categories are added, as copies of the library's, until the lists are 1.5 times the screen's height.)
        QWidget parent;
        const int screenHeight = parent.screen()->availableGeometry().height();
        int rowsHeight = 0;
        for (int copy = 2; rowsHeight < screenHeight * 3 / 2; ++copy) {
            for (const auto &s : shapeLibrary()) items << GalleryItem{s.id, s.name, shapeIcon(s.id), s.category + QString::number(copy)};
            categoryOrder.clear();
            for (const GalleryItem &g : items)
                if (!categoryOrder.contains(g.group)) categoryOrder << g.group;
            rowsHeight = 0;
            for (const QString &c : categoryOrder) {
                int n = 0;
                for (const GalleryItem &g : items) n += g.group == c;
                rowsHeight += (n + 11) / 12 * 32 + 24;
            }
        }
        QFrame *pop = galleryPopup(items, QSize(24, 24), 12, {}, [](const QString &) {}, &parent, true);
        QVERIFY(pop);
        QVERIFY(QTest::qWaitForWindowExposed(pop));
        QStringList titles;
        for (const QLabel *l : pop->findChildren<QLabel *>()) titles << l->text();
        QCOMPARE(titles.size(), categoryOrder.size());
        QCOMPARE(QSet<QString>(titles.begin(), titles.end()).size(), titles.size());
        QMap<int, QString> byY;
        for (const QLabel *l : pop->findChildren<QLabel *>()) byY.insert(l->y(), l->text());
        QCOMPARE(byY.values(), categoryOrder);
        // No title and no list share any ground: a list squeezed under the title below it (a popup higher than the screen) hides pictures.
        QList<QRect> blocks;
        for (const QWidget *w : pop->findChildren<QWidget *>()) {
            if (!qobject_cast<const QLabel *>(w) && !qobject_cast<const QListWidget *>(w)) continue;
            const QRect r(w->mapTo(pop, QPoint(0, 0)), w->size());
            for (const QRect &other : blocks) QVERIFY2(!r.intersects(other), qPrintable(QStringLiteral("two parts of the gallery overlap: %1,%2 %3x%4 and %5,%6 %7x%8").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()).arg(other.x()).arg(other.y()).arg(other.width()).arg(other.height())));
            blocks << r;
        }
        QVERIFY(pop->height() <= pop->screen()->availableGeometry().height());
        // The sections' scroll area: no Tab stop of its own, the first list has the focus, no list is clipped at the right, and the bar is there exactly when the content is taller.
        auto *scroll = pop->findChild<QScrollArea *>();
        QVERIFY(scroll);
        QCOMPARE(scroll->focusPolicy(), Qt::NoFocus);
        QCOMPARE(pop->focusWidget(), pop->findChild<QListWidget *>());
        const bool tall = scroll->widget()->sizeHint().height() > scroll->viewport()->height();
        QTRY_COMPARE(scroll->verticalScrollBar()->isVisible(), tall);
        QVERIFY2(tall, "the test gallery is meant to be taller than the screen");
        int total = 0;
        const QList<QListWidget *> lists = pop->findChildren<QListWidget *>();
        QCOMPARE(lists.size(), categoryOrder.size());
        for (QListWidget *list : lists) {
            total += list->count();
            const QRect view = list->viewport()->rect();
            QVERIFY2(list->geometry().right() < scroll->viewport()->width(), "a list is clipped by the scroll area at the right");
            QVERIFY2(list->mapTo(pop, QPoint(list->width() - 1, 0)).x() < pop->width(), "a list is cut off at the side");
            for (int i = 0; i < list->count(); ++i) {
                const QRect r = list->visualItemRect(list->item(i));
                QVERIFY2(view.contains(r), qPrintable(QStringLiteral("item %1 of a list is at %2,%3 %4x%5 outside its viewport %6x%7").arg(i).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()).arg(view.width()).arg(view.height())));
            }
        }
        QCOMPARE(total, int(items.size()));
        delete pop;
    }

    // The Insert > Shapes gallery as the ribbon opens it with the normal library, and its checks; with JO_SHOT_DIR set it also takes the picture.
    void theRealShapesGalleryScreenshot()
    {
        jp::applyUiTheme(1);
        struct Reset { ~Reset() { jp::applyUiTheme(0); } } reset;
        DeckWindow w;
        w.resize(1600, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        GalleryButton *button = nullptr;
        for (GalleryButton *b : w.findChildren<GalleryButton *>())
            if (b->text() == QStringLiteral("Shapes")) button = b;
        QVERIFY(button);
        button->showMenu();
        QFrame *pop = nullptr;
        QTRY_VERIFY((pop = qobject_cast<QFrame *>(QApplication::activePopupWidget())) != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(pop));
        // Every category of the library is in the popup, the last one (Action Buttons) too, and when the content is taller than the room the bar is shown and the last row can be scrolled into view.
        QStringList titles;
        for (const QLabel *l : pop->findChildren<QLabel *>()) titles << l->text();
        QVERIFY2(titles.contains(QStringLiteral("Action Buttons")), qPrintable(titles.join(QLatin1Char(','))));
        auto *scroll = pop->findChild<QScrollArea *>();
        QVERIFY(scroll);
        const bool tall = scroll->widget()->height() > scroll->viewport()->height();
        QTRY_COMPARE(scroll->verticalScrollBar()->isVisible(), tall);   // (the area shows its bar a moment after it is laid out)
        QListWidget *last = pop->findChildren<QListWidget *>().last();
        scroll->ensureWidgetVisible(last->viewport(), 0, 0);
        QRect lastRow = last->visualItemRect(last->item(last->count() - 1));
        const QRect inArea(last->viewport()->mapTo(scroll->viewport(), lastRow.topLeft()), lastRow.size());
        QVERIFY2(scroll->viewport()->rect().contains(inArea), qPrintable(QStringLiteral("last row at %1,%2 of a viewport %3x%4 (content %5, bar %6)").arg(inArea.x()).arg(inArea.y()).arg(scroll->viewport()->width()).arg(scroll->viewport()->height()).arg(scroll->widget()->height()).arg(scroll->verticalScrollBar()->isVisible())));
        scroll->verticalScrollBar()->setValue(0);
        shotOf(pop, QStringLiteral("deck-shapes-gallery"));
        pop->close();
    }
};

JP_TEST_CLASS(DeckShapeEditTests)
#include "tst_deck_shapeedit.moc"
