// Where a word of a shape is drawn on the page just before the words are typed in, while they are, and just after (JeffPub types in a shape through the page's own drawing, so
// the words must not move).
#include "../isolatesettings.h"
#include "../shapesgallerychecks.h"
#include "pubhelpers.h"
#include "../shapeeditpage.h"

#include "../applookguard.h"
#include "app/theme.h"
#include "app/formatpresets.h"

#include <memory>

using namespace jp;

namespace {
// The Shape Effects menu of the Shape Format tab (made again each time it opens).
QMenu *effectsMenu(MainWindow &w)
{
    for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
        if (b->defaultAction() && b->defaultAction()->objectName() == QLatin1String("ribbon.shapeEffects") && b->menu()) return b->menu();
    return nullptr;
}
QMenu *submenu(QMenu *m, const QString &title)
{
    for (QAction *a : m->actions())
        if (a->menu() && a->text() == title) return a->menu();
    return nullptr;
}
void addTwoShapes(Editor *ed)
{
    for (const char *json : {"{\"type\":\"shape\",\"id\":\"sa\",\"rect\":[72,72,120,80]}", "{\"type\":\"shape\",\"id\":\"sb\",\"rect\":[240,72,120,80]}"})
        ed->addItem(Item::fromJsonAny(QJsonDocument::fromJson(json).object()));
}
} // namespace

class PubShapeEditTests : public QObject {
    Q_OBJECT
private:
    std::unique_ptr<jptest::AppLookGuard> m_look;

private Q_SLOTS:
    void initTestCase()
    {
        m_look = std::make_unique<jptest::AppLookGuard>();
        jp::applyUiTheme(0);   // (the app always has its style sheet)
    }
    void cleanupTestCase() { m_look.reset(); }   // (the tests after this class see the look they had)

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
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
        const shapeedit::Offsets o = shapeedit::measure(w, c);
        qInfo("OFFSET pub | %s | during %d px | after %d px | word at %d,%d", QTest::currentDataTag(), o.during, o.after, o.before.left(), o.before.top());
        QVERIFY2(o.during < 9999, "no red word was drawn");
        QVERIFY2(allowed < 0 || o.during <= allowed, qPrintable(QStringLiteral("the word moved %1 px when the words were typed in").arg(o.during)));
        QVERIFY2(o.after <= 2, qPrintable(QStringLiteral("the word moved %1 px when the words were put back").arg(o.after)));
    }

    // The Shape Effects menu of the Shape Format tab is the shared one: Shadow, Reflection, Glow, Soft Edges, Bevel, and 3-D Rotation, each with its presets.
    void theShapeEffectsMenuIsOnTheShapeFormatTabWithTheSharedPresets()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.ribbon()->buildAllTabs();
        QMenu *menu = effectsMenu(w);
        QVERIFY(menu);
        Q_EMIT menu->aboutToShow();
        QStringList titles;
        for (QAction *a : menu->actions())
            if (a->menu()) titles << a->text();
        QCOMPARE(titles, (QStringList{QStringLiteral("Shadow"), QStringLiteral("Reflection"), QStringLiteral("Glow"), QStringLiteral("Soft Edges"), QStringLiteral("Bevel"),
                                      QStringLiteral("3-D Rotation")}));
        QMenu *shadow = submenu(menu, QStringLiteral("Shadow"));
        QVERIFY(shadow);
        QStringList names;
        for (QAction *a : shadow->actions())
            if (!a->isSeparator()) names << a->text();
        QCOMPARE(names.size(), 1 + formatpresets::shadowCount());
        QCOMPARE(names.at(1), formatpresets::shadowName(0));
        QCOMPARE(submenu(menu, QStringLiteral("Bevel"))->actions().size(), 2 + formatpresets::bevelCount());
    }

    // A choice changes every selected shape as one step of Undo; Undo puts them back.
    void aShapeEffectIsOneStepOnEveryShapeSelected()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        addTwoShapes(ed);
        ed->select(QStringList{QStringLiteral("sa"), QStringLiteral("sb")});
        QMenu *menu = effectsMenu(w);
        QVERIFY(menu);
        Q_EMIT menu->aboutToShow();
        QAction *glow = nullptr;
        for (QAction *a : submenu(menu, QStringLiteral("Glow"))->actions())
            if (a->text() == formatpresets::glowName(2)) glow = a;
        QVERIFY(glow && glow->isEnabled());
        const int before = ed->undoStack()->index();
        glow->trigger();
        QCOMPARE(ed->undoStack()->index(), before + 1);
        QVERIFY(ed->doc()->item(QStringLiteral("sa"))->fx.glow.on && ed->doc()->item(QStringLiteral("sb"))->fx.glow.on);
        ed->undoStack()->undo();
        QVERIFY(!ed->doc()->item(QStringLiteral("sa"))->fx.glow.on && !ed->doc()->item(QStringLiteral("sb"))->fx.glow.on);
    }

    // Every effect of the menu comes back after Save and Open.
    void aShapeEffectIsKeptWhenThePublicationIsSavedAndOpened()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("effects.jpub"));
        {
            MainWindow w;
            w.resize(1200, 800);
            w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            Editor *ed = w.editor();
            addTwoShapes(ed);
            ed->select(QStringLiteral("sa"));
            QMenu *menu = effectsMenu(w);
            QVERIFY(menu);
            Q_EMIT menu->aboutToShow();
            for (const char *title : {"Shadow", "Reflection", "Glow", "Soft Edges", "Bevel", "3-D Rotation"}) {
                QMenu *sub = submenu(menu, QLatin1String(title));
                QVERIFY(sub);
                sub->actions().constLast()->trigger();   // (the last preset of each)
            }
            const Item *it = ed->doc()->item(QStringLiteral("sa"));
            QVERIFY(it->fx.shadow.on && it->fx.reflection.on && it->fx.glow.on && it->fx.softEdge > 0 && it->fx.bevel.type != 0 && (it->fx.rot3d.x || it->fx.rot3d.y));
            QVERIFY(w.saveTo(path));
        }
        MainWindow again;
        QVERIFY(again.openFile(path));
        const Item *it = again.editor()->doc()->item(QStringLiteral("sa"));
        QVERIFY(it);
        QVERIFY(it->fx.shadow.on && it->fx.reflection.on && it->fx.glow.on && it->fx.softEdge > 0 && it->fx.bevel.type != 0 && (it->fx.rot3d.x || it->fx.rot3d.y));
        QVERIFY(!again.editor()->doc()->item(QStringLiteral("sb"))->fx.glow.on);
    }

    // With nothing selected, or only a picture or a table, the menu is off (and Shape Effects of the tab with it).
    void theShapeEffectsMenuIsOffWithoutAShapeSelected()
    {
        MainWindow w;
        w.resize(1200, 800);
        w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        addTwoShapes(ed);
        ed->addItem(Item::fromJsonAny(QJsonDocument::fromJson("{\"type\":\"picture\",\"id\":\"pc\",\"rect\":[300,300,80,80]}").object()));
        w.ribbon()->buildAllTabs();
        QAction *button = w.findChild<QAction *>(QStringLiteral("ribbon.shapeEffects"));
        QVERIFY(button);
        ed->select(QStringLiteral("sa"));
        QTRY_VERIFY(button->isEnabled());
        ed->select(QStringList{});
        QTRY_VERIFY(!button->isEnabled());
        ed->select(QStringLiteral("pc"));
        QTRY_VERIFY(!button->isEnabled());
        QMenu *menu = effectsMenu(w);
        QVERIFY(menu);
        Q_EMIT menu->aboutToShow();
        for (QAction *a : menu->actions()) QVERIFY(!a->isEnabled());
    }

    // The Insert > Shapes gallery as the ribbon opens it: one title for each category, every shape in a list, and the last row reachable when it scrolls (the checks JeffDeck and
    // JeffWrite make of theirs).
    void theShapesGalleryShowsEveryCategoryAndScrolls()
    {
        MainWindow w;
        shapesgallery::checkTheShapesGallery(&w);
    }
};

JP_TEST_CLASS(PubShapeEditTests)
#include "tst_pub_shapeedit.moc"
