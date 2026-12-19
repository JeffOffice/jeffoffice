// Where a word of a shape is drawn on the page just before the words are typed in, while they are, and just after (JeffPub types in a shape through the page's own drawing, so
// the words must not move).
#include "../isolatesettings.h"
#include "../shapesgallerychecks.h"
#include "pubhelpers.h"
#include "../shapeeditpage.h"

#include "../applookguard.h"
#include "app/theme.h"

#include <memory>

using namespace jp;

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
