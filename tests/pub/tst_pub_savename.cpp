// JeffPub: Save As on a publication that has never been saved under a name starts with the first words of its first text box (the plain default name when there are none); a named one keeps its name.
#include "pubhelpers.h"

#include "app/filedialogs.h"
#include "app/mainwindow.h"
#include "../restorerecent.h"

#include <QFileInfo>
#include <QTemporaryDir>

namespace {

// A text box with `text` (paragraphs on new lines), put at the end of the page's objects.
std::shared_ptr<jp::TextItem> boxWith(jp::Document &doc, const QString &text)
{
    auto t = std::make_shared<jp::TextItem>();
    t->rect = QRectF(50, 100, 300, 60);
    t->storyId = doc.createStory(text);
    return t;
}

// The name Save As starts with, the person cancelling.
QString startOf(jp::MainWindow &w)
{
    QString suggested;
    jp::setSavePathStandIn([&](const QString &, const QString &s, const QString &, QString *) {
        suggested = s;
        return QString();
    });
    const bool saved = w.saveAs();
    jp::setSavePathStandIn({});
    return saved ? QString() : QFileInfo(suggested).completeBaseName();
}

} // namespace

class PubSaveNameTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initPubTestCase(); }

    void theFirstTextBoxNamesTheFile_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");
        QTest::newRow("words") << QStringLiteral("Spring Newsletter 2027") << QStringLiteral("Spring Newsletter 2027");
        QTest::newRow("characters not allowed") << QStringLiteral("Q3: plan/draft? <v2>") << QStringLiteral("Q3 plan draft v2");
        QTest::newRow("only the first line") << QStringLiteral("Headline\nSecond line") << QStringLiteral("Headline");
        QTest::newRow("very long") << QString(QStringLiteral("word ")).repeated(60) << QString(QStringLiteral("word ")).repeated(16).trimmed();
        QTest::newRow("only spaces") << QStringLiteral("     ") << QString();
        QTest::newRow("a number") << QStringLiteral("42") << QStringLiteral("42");
        QTest::newRow("a date") << QStringLiteral("1/15/2024") << QStringLiteral("1 15 2024");
        QTest::newRow("an error value") << QStringLiteral("#DIV/0!") << QStringLiteral("#DIV 0!");
        QTest::newRow("a formula") << QStringLiteral("=1+2") << QStringLiteral("=1+2");
        QTest::newRow("a device name") << QStringLiteral("CON") << QString();
        QTest::newRow("right to left") << QString::fromUtf8("\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d") << QString::fromUtf8("\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d");
    }
    void theFirstTextBoxNamesTheFile()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        jptest::RecentGuard recentGuard;
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        w.editor()->doc()->pages[0]->items.push_back(boxWith(*w.editor()->doc(), text));
        QCOMPARE(startOf(w), expected.isEmpty() ? w.editor()->displayName() : expected);
        w.editor()->markSaved();
    }

    void aPublicationWithNoTextKeepsTheDefaultName()
    {
        jptest::RecentGuard recentGuard;
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        QCOMPARE(startOf(w), QStringLiteral("Publication1"));
        w.editor()->markSaved();
    }

    // First means the first page that has a usable box, then the box lowest in the stacking order (the order JeffDeck takes its first title in); empty boxes, boxes that give no name,
    // objects that are not text, and the master pages are passed over.
    void theFirstBoxInPageThenStackingOrderIsUsed()
    {
        jptest::RecentGuard recentGuard;
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792), QStringLiteral("Letter"), 3));
        jp::Document &doc = *w.editor()->doc();
        doc.masters[0]->items.push_back(boxWith(doc, QStringLiteral("On the master")));
        doc.pages[0]->items.push_back(std::make_shared<jp::PictureItem>());
        doc.pages[0]->items.push_back(boxWith(doc, QString()));
        doc.pages[0]->items.push_back(boxWith(doc, QStringLiteral("***")));
        doc.pages[1]->items.push_back(boxWith(doc, QStringLiteral("Page two, first")));
        doc.pages[1]->items.push_back(boxWith(doc, QStringLiteral("Page two, second")));
        doc.pages[2]->items.push_back(boxWith(doc, QStringLiteral("Page three")));
        // (a page with nothing usable is passed over for the next page)
        QCOMPARE(startOf(w), QStringLiteral("Page two, first"));
        doc.pages[0]->items.push_back(boxWith(doc, QStringLiteral("Page one, after the unusable")));
        QCOMPARE(startOf(w), QStringLiteral("Page one, after the unusable"));
        w.editor()->markSaved();
    }

    void aBoxInAGroupIsFoundAndAFarOneIsNot()
    {
        jptest::RecentGuard recentGuard;
        jp::MainWindow w;
        w.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        jp::Document &doc = *w.editor()->doc();
        auto group = std::make_shared<jp::GroupItem>();
        group->children.push_back(boxWith(doc, QStringLiteral("In a group")));
        doc.pages[0]->items.push_back(group);
        QCOMPARE(startOf(w), QStringLiteral("In a group"));
        doc.pages[0]->items.clear();
        for (int i = 0; i < 600; ++i) doc.pages[0]->items.push_back(std::make_shared<jp::PictureItem>());
        doc.pages[0]->items.push_back(boxWith(doc, QStringLiteral("Far away")));
        QCOMPARE(startOf(w), QStringLiteral("Publication1"));
        w.editor()->markSaved();
    }

    void aPublicationThatHasANameKeepsIt()
    {
        jptest::RecentGuard recentGuard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("kept.jpub"));
        {
            jp::MainWindow maker;
            maker.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
            QVERIFY(maker.saveTo(path));
        }
        jp::MainWindow w;
        QVERIFY(w.openFile(path));
        w.editor()->doc()->pages[0]->items.push_back(boxWith(*w.editor()->doc(), QStringLiteral("Another Name")));
        QCOMPARE(startOf(w), QStringLiteral("kept"));
        // ... and so does one that has a title of its own
        jp::MainWindow t;
        t.editor()->setDocument(jp::Document::blank(QSizeF(612, 792)));
        t.editor()->doc()->props.title = QStringLiteral("My Title");
        t.editor()->doc()->pages[0]->items.push_back(boxWith(*t.editor()->doc(), QStringLiteral("Another Name")));
        QCOMPARE(startOf(t), QStringLiteral("My Title"));
        t.editor()->markSaved();
    }
};

JP_TEST_CLASS(PubSaveNameTests)
#include "tst_pub_savename.moc"
