// Where a word of a shape is drawn on the page just before the words are typed in, while they are, and just after (JeffDeck types in a shape through the page's own drawing, so
// the words must not move).
#include "../isolatesettings.h"
#include "deckhelpers.h"
#include "../shapeeditpage.h"

#include "app/theme.h"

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
};

JP_TEST_CLASS(DeckShapeEditTests)
#include "tst_deck_shapeedit.moc"
