// Tests of detecting the language of a paragraph as it is typed in JeffWrite (apps/write/core/langwatch.*, libs/base/text/langdetect.*) and of the status bar that shows the language at the
// caret. Every document is built here; the words are checked by the dictionaries that come with the program.
#include "../isolatesettings.h"
#include "app/settings.h"
#include "app/pageview.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "core/langwatch.h"
#include "core/proofops.h"
#include "core/writedoc.h"
#include "office/package.h"
#include "text/dictionaries.h"
#include "text/langdetect.h"
#include "text/textprops.h"

#include <QSignalSpy>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QToolButton>

using namespace jp;
using namespace jp::write;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray makeDocx(const QByteArray &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

QByteArray part(const QByteArray &zip, const QString &name)
{
    office::Package p;
    p.read(zip);
    return p.part(name);
}

std::unique_ptr<WriteDoc> open(const QByteArray &zip)
{
    QString err;
    auto doc = WriteDoc::fromDocx(zip, &err);
    if (!doc) qWarning("open: %s", qPrintable(err));
    return doc;
}

QByteArray para(const QByteArray &runs = QByteArray()) { return "<w:p>" + runs + "</w:p>"; }
QByteArray run(const char *text, const char *props = "") { return QByteArray("<w:r><w:rPr>") + props + "</w:rPr><w:t xml:space=\"preserve\">" + text + "</w:t></w:r>"; }

const QString kFrench = QStringLiteral("Bonjour tout le monde, nous allons manger ensemble ce soir dans la maison de mes parents.");
const QString kSpanish = QStringLiteral("Buenos días a todos, vamos a comer juntos esta noche en la casa de mis padres.");
const QString kGerman = QStringLiteral("Guten Morgen, wir gehen heute Abend zusammen in das Restaurant und essen sehr gut.");
const QString kEnglish = QStringLiteral("Hello everyone, we are going to eat together tonight in the house of my parents.");

// The language the paragraph with this text holds in its first run, as the document's text says it (empty: none of its own).
QString ownLanguageOf(WriteDoc &doc, int paragraph)
{
    QTextBlock b = doc.story()->begin();
    for (int i = 0; i < paragraph && b.isValid(); ++i) b = b.next();
    return b.isValid() && !b.begin().atEnd() ? b.begin().fragment().charFormat().stringProperty(tp::Language) : QString();
}

// A window with the document, quick to look (a look after 20 ms of quiet), and the caret in its last paragraph.
struct Typing {
    WriteWindow w;
    explicit Typing(const QByteArray &docx = makeDocx(para()))
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(docx), QString());
        w.languageWatch()->setIdleMs(20);
        QTextCursor end(w.document()->story());
        end.movePosition(QTextCursor::End);
        w.view()->setCursor(end);
        w.view()->setFocus();
    }
    void type(const QString &text) { QTest::keyClicks(w.view(), text); }
    void settle()
    {
        // (the look waits for 20 ms of quiet: the look made after the last key is the one counted)
        const qint64 before = w.languageWatch()->looks();
        QTRY_VERIFY_WITH_TIMEOUT(w.languageWatch()->looks() > before || !w.languageWatch()->pending(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!w.languageWatch()->pending(), 5000);
    }
};

} // namespace

class LanguageDetectTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }
    void init() { setDetectLanguageAsYouType(true); }

    // The words that count: letters only, two or more, none beside a digit, the last 24 different ones.
    void theWordsThatCount()
    {
        using jp::dict::LanguageDetector;
        QCOMPARE(LanguageDetector::wordsOf(QStringLiteral("It's a well-known fact: x7 and 42 and b2b are not words, but Fact is.")),
                 (QStringList{QStringLiteral("It's"), QStringLiteral("well-known"), QStringLiteral("and"), QStringLiteral("are"), QStringLiteral("not"), QStringLiteral("words"), QStringLiteral("but"), QStringLiteral("Fact"), QStringLiteral("is")}));
        QString many;
        for (int i = 0; i < 500; ++i) many += QStringLiteral("word%1 ").arg(QString(QChar(QLatin1Char('a' + i % 26))).repeated(2 + i % 7)) + QString::number(i) + QLatin1Char(' ');
        QVERIFY(LanguageDetector::wordsOf(many).size() <= jp::dict::kMostDetectWords);
    }

    // The language is found from the dictionaries: French, Spanish, and German text in a document that is in US English; English text and a regional spelling are left where they are.
    void theDictionariesTellTheLanguage()
    {
        using namespace jp::dict;
        LanguageDetector detector;
        struct Case { QString text, expected; };
        for (const Case &c : {Case{kFrench, QStringLiteral("fr-FR")}, Case{kSpanish, QStringLiteral("es-MX")}, Case{kGerman, QStringLiteral("de-DE")}}) {
            // (a look loads at most two dictionaries not yet loaded, so the text is looked at until each has had its turn)
            Detection found;
            for (int look = 0; look < 8 && found.code.isEmpty(); ++look) found = detector.detect(LanguageDetector::wordsOf(c.text), QStringLiteral("en-US"));
            QCOMPARE(found.code, c.expected);
            QVERIFY(found.checks <= kMostDetectChecks);
            QVERIFY(found.loads <= kMostDetectLoads);
        }
        // English: the language it is in knows the words, so no other dictionary is asked (the checks are the words, once)
        const QStringList english = LanguageDetector::wordsOf(kEnglish);
        const Detection same = detector.detect(english, QStringLiteral("en-US"));
        QVERIFY(same.code.isEmpty());
        QCOMPARE(same.checks, int(english.size()) + 1);   // (and the made-up word that proves the dictionary strict)
        // a regional spelling is not another language
        const Detection british = detector.detect(LanguageDetector::wordsOf(QStringLiteral("The colour of the neighbour's favourite theatre centre was grey today")), QStringLiteral("en-US"));
        QVERIFY(british.code.isEmpty());
        // and the other way round: American spellings in a document that is in British English stay British English
        const Detection american = detector.detect(LanguageDetector::wordsOf(QStringLiteral("The color of the neighbor's favorite theater center was gray today")), QStringLiteral("en-GB"));
        QVERIFY(american.code.isEmpty());
        // fewer than six different words are never guessed from
        QVERIFY(detector.detect(LanguageDetector::wordsOf(QStringLiteral("Bonjour tout le monde")), QStringLiteral("en-US")).code.isEmpty());
        // French text in a French document stays French; French text called English by the document is French
        QVERIFY(detector.detect(LanguageDetector::wordsOf(kFrench), QStringLiteral("fr-FR")).code.isEmpty());
    }

    // A French paragraph typed in an English document is marked French when typing pauses: the text says it, the status bar shows it, the file keeps it as w:lang, and one Undo takes it back.
    void aFrenchParagraphIsMarkedAndShownInTheStatusBar()
    {
        Typing t;
        auto *status = t.w.findChild<QToolButton *>(QStringLiteral("languageStatus"));
        QVERIFY(status);
        t.type(QStringLiteral("Hello there. "));
        t.settle();
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        QCOMPARE(status->text(), jp::dict::languageName(QStringLiteral("en-US")));
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(ownLanguageOf(*t.w.document(), 0), QStringLiteral("fr-FR"), 10000);
        QTRY_COMPARE(status->text(), jp::dict::languageName(QStringLiteral("fr-FR")));
        QCOMPARE(t.w.languageWatch()->markedCount(), 1);
        QVERIFY(part(t.w.document()->toDocx(), QStringLiteral("/word/document.xml")).contains("<w:lang w:val=\"fr-FR\"/>"));
        // one step takes it back, and what is typed after is not marked again
        QVERIFY(t.w.document()->undo());
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        const qint64 looks = t.w.languageWatch()->looks();
        t.type(QStringLiteral(" et puis nous allons dormir dans la chambre de ma soeur"));
        QTRY_VERIFY_WITH_TIMEOUT(t.w.languageWatch()->looks() > looks && !t.w.languageWatch()->pending(), 10000);
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        QCOMPARE(t.w.languageWatch()->markedCount(), 1);
    }

    // What is in the document's own language, short, or a regional spelling is left alone, and so is a paragraph that already says its language, or is marked not to be checked.
    void textThatIsInPlaceIsLeftAlone()
    {
        Typing t;
        t.type(kEnglish + QLatin1Char(' '));
        t.type(QStringLiteral("The colour of the theatre was grey."));
        t.settle();
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        QCOMPARE(t.w.languageWatch()->markedCount(), 0);
        Typing shortText;
        shortText.type(QStringLiteral("Bonjour tout le monde"));
        shortText.settle();
        QCOMPARE(shortText.w.languageWatch()->markedCount(), 0);
        // a paragraph with a language of its own (German), one marked "do not check spelling", and, as the control, a plain one: French typed in each
        Typing own(makeDocx(para(run("Hallo", "<w:lang w:val=\"de-DE\"/>")) + para(run("Unchecked ", "<w:noProof/>")) + para(run("Plain "))));
        QTextCursor c(own.w.document()->story());
        c.setPosition(own.w.document()->story()->begin().position() + 5);
        own.w.view()->setCursor(c);
        own.type(QLatin1Char(' ') + kFrench);
        own.settle();
        for (int paragraph = 1; paragraph <= 2; ++paragraph) {
            QTextCursor d(own.w.document()->story());
            d.movePosition(QTextCursor::End);
            for (int i = paragraph; i < 2; ++i) d.movePosition(QTextCursor::PreviousBlock);
            d.movePosition(QTextCursor::EndOfBlock);
            own.w.view()->setCursor(d);
            own.type(kFrench);
            own.settle();
        }
        QVERIFY(own.w.document()->story()->toPlainText().count(QStringLiteral("Bonjour")) == 3);   // (it was all typed)
        QCOMPARE(ownLanguageOf(*own.w.document(), 0), QStringLiteral("de-DE"));
        QCOMPARE(ownLanguageOf(*own.w.document(), 1), QString());
        QCOMPARE(ownLanguageOf(*own.w.document(), 2), QStringLiteral("fr-FR"));
        QCOMPARE(own.w.languageWatch()->markedCount(), 1);
    }

    // The choice in Options turns it off, and a document that tracks changes is not marked (the mark would be one of its changes).
    void theChoiceAndTrackedChangesStopIt()
    {
        setDetectLanguageAsYouType(false);
        Typing t;
        t.type(kFrench);
        t.settle();
        QCOMPARE(t.w.languageWatch()->markedCount(), 0);
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        // (turned on, the same window marks the next paragraph: it was the choice that stopped it)
        setDetectLanguageAsYouType(true);
        QTest::keyClick(t.w.view(), Qt::Key_Return);
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(t.w.languageWatch()->markedCount(), 1, 10000);
        QCOMPARE(ownLanguageOf(*t.w.document(), 1), QStringLiteral("fr-FR"));
        // tracked changes
        Typing tracked;
        tracked.w.document()->setTrackChanges(true);
        tracked.type(kFrench);
        tracked.settle();
        QCOMPARE(tracked.w.languageWatch()->markedCount(), 0);
        QCOMPARE(ownLanguageOf(*tracked.w.document(), 0), QString());
        tracked.w.document()->setTrackChanges(false);
        QTest::keyClick(tracked.w.view(), Qt::Key_Return);
        tracked.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(tracked.w.languageWatch()->markedCount(), 1, 10000);
    }

    // The work a key costs is a count: sixty keys are sixty notes and one look, the look is bounded by the checks, and a long paragraph costs what a short one does.
    void aKeyCostsACountAndALookIsBounded()
    {
        QString filler;
        for (int i = 0; i < 4000; ++i) filler += QStringLiteral("the house is red and the car is blue ");
        Typing t(makeDocx(para(run(filler.toUtf8().constData()))));
        const qint64 noted = t.w.languageWatch()->changesNoted(), looks = t.w.languageWatch()->looks();
        t.type(QString(60, QLatin1Char('a')).replace(QStringLiteral("aa"), QStringLiteral("ab")));
        QCOMPARE(t.w.languageWatch()->changesNoted() - noted, 60);
        t.settle();
        QVERIFY(t.w.languageWatch()->looks() - looks <= 3);
        QVERIFY(t.w.languageWatch()->mostChecks() <= jp::dict::kMostDetectChecks);
        QVERIFY(t.w.languageWatch()->lastChecks() <= jp::dict::kMostDetectWords + 1);   // (the text is in English: its own dictionary is asked once for each word)
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        // the worst look: a paragraph of a language the document is not in, no dictionary loaded for it yet
        Typing french;
        french.type(kFrench);
        QTRY_VERIFY_WITH_TIMEOUT(french.w.languageWatch()->markedCount() == 1, 10000);
        QVERIFY(french.w.languageWatch()->mostChecks() <= jp::dict::kMostDetectChecks);
        QVERIFY(french.w.languageWatch()->mostChecks() > jp::dict::kMostDetectWords);   // (it did look at other languages)
    }
};

QTEST_MAIN(LanguageDetectTests)
#include "tst_write_langdetect.moc"
