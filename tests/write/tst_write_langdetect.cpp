// Tests of detecting the language of a paragraph as it is typed in JeffWrite (apps/write/core/langwatch.*, libs/base/text/langdetect.*) and of the status bar that shows the language at the
// caret. Every document is built here; the words are checked by the dictionaries that come with the program.
#include "../isolatesettings.h"
#include "app/settings.h"
#include "app/theme.h"
#include "app/pageview.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "core/workthread.h"
#include "core/langwatch.h"
#include "core/proofops.h"
#include "core/writedoc.h"
#include "office/package.h"
#include "text/dictionaries.h"
#include "text/langdetect.h"
#include "text/textprops.h"

#include <QLocale>
#include <QSignalSpy>
#include <QStatusBar>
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

// The language of the character `offset` letters into the paragraph (empty: none of its own).
QString languageAtOffset(WriteDoc &doc, int paragraph, int offset)
{
    QTextBlock b = doc.story()->begin();
    for (int i = 0; i < paragraph && b.isValid(); ++i) b = b.next();
    if (!b.isValid()) return QString();
    QTextCursor c(doc.story());
    c.setPosition(b.position() + offset + 1);
    return c.charFormat().stringProperty(tp::Language);
}

// What a look finds with the dictionaries it asked for loaded (here, on this thread, as the window's own thread of the same work does).
jp::dict::Detection detectReady(jp::dict::LanguageDetector &detector, const QString &text, const QString &current)
{
    using jp::dict::LanguageDetector;
    jp::dict::Detection found = detector.detect(LanguageDetector::wordsOf(text), current);
    for (int round = 0; round < 3 && found.more; ++round) {
        for (const QString &code : found.wanted) jp::dict::preload(code);
        found = detector.detect(LanguageDetector::wordsOf(text), current);
    }
    return found;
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
    void init()
    {
        setDetectLanguageAsYouType(true);
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom));   // (the person's region is none that a language here has, so the document's decides: the same on every machine)
    }
    void cleanup() { QLocale::setDefault(QLocale::system()); }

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
        for (const Case &c : {Case{kFrench, QStringLiteral("fr-FR")}, Case{kSpanish, QStringLiteral("es-US")}, Case{kGerman, QStringLiteral("de-DE")}}) {
            const Detection found = detectReady(detector, c.text, QStringLiteral("en-US"));
            QCOMPARE(found.code, c.expected);
            QVERIFY(found.checks <= kMostDetectChecks);
            QVERIFY(found.loads <= kMostDetectLoads + 1);
        }
        // English: no other language's little words are there, so no dictionary is asked at all (no check is made, nothing is wanted)
        const Detection same = detector.detect(LanguageDetector::wordsOf(kEnglish), QStringLiteral("en-US"));
        QVERIFY(same.code.isEmpty());
        QCOMPARE(same.checks, 0);
        QVERIFY(same.wanted.isEmpty());
        // a regional spelling is not another language
        QVERIFY(detectReady(detector, QStringLiteral("The colour of the neighbour's favourite theatre centre was grey today"), QStringLiteral("en-US")).code.isEmpty());
        // and the other way round: American spellings in a document that is in British English stay British English
        QVERIFY(detectReady(detector, QStringLiteral("The color of the neighbor's favorite theater center was gray today"), QStringLiteral("en-GB")).code.isEmpty());
        // fewer than six different words are never guessed from
        QVERIFY(detectReady(detector, QStringLiteral("Bonjour tout le monde"), QStringLiteral("en-US")).code.isEmpty());
        // French text in a French document stays French; French text called English by the document is French
        QVERIFY(detectReady(detector, kFrench, QStringLiteral("fr-FR")).code.isEmpty());
    }

    // A look loads no dictionary: with none loaded, a French text names the ones it wants and the count of dictionaries held does not move; the ones asked for, loaded on another thread, give the answer.
    void aLookLoadsNothingAndNamesWhatItWants()
    {
        using namespace jp::dict;
        setRootOverride(root());   // (forgets every dictionary loaded: the same start in any order of tests)
        QCOMPARE(loadedCount(), 0);
        LanguageDetector detector;
        const Detection first = detector.detect(LanguageDetector::wordsOf(kFrench), QStringLiteral("en-US"));
        QVERIFY(first.more);
        QVERIFY(first.code.isEmpty());
        QVERIFY(first.wanted.contains(QStringLiteral("fr-FR")));
        QVERIFY(first.wanted.size() <= kMostDetectLoads + 1);   // (the document's own language and at most two others)
        QCOMPARE(first.checks, 0);
        QCOMPARE(loadedCount(), 0);
        jp::WorkThread loader([codes = first.wanted] {
            for (const QString &code : codes) preload(code);
        });
        loader.join();
        QVERIFY(isLoaded(QStringLiteral("fr-FR")));
        const Detection second = detector.detect(LanguageDetector::wordsOf(kFrench), QStringLiteral("en-US"));
        QVERIFY(!second.more);
        QCOMPARE(second.code, QStringLiteral("fr-FR"));
    }

    // The cheap first test: a paragraph with no other language's little words asks for no dictionary, whatever its words (names, places, code); one with them does.
    void aParagraphOfNamesAsksForNoDictionary()
    {
        using namespace jp::dict;
        const QString names = QStringLiteral("Anna Pierre Hans Maria Giovanni Sven Olga Ivan Carlos Hugo Marta Lena Nina Pablo Jean Luc Heinz Gerd Klaus Paris Berlin Madrid Roma");
        LanguageDetector detector;
        const Detection found = detector.detect(LanguageDetector::wordsOf(names), QStringLiteral("en-US"));
        QVERIFY(found.code.isEmpty());
        QVERIFY(!found.more);
        QVERIFY(found.wanted.isEmpty());
        QCOMPARE(found.checks, 0);
        QCOMPARE(LanguageDetector::littleWordsOf(QStringLiteral("fr"), LanguageDetector::wordsOf(names)), 0);
        QVERIFY(LanguageDetector::littleWordsOf(QStringLiteral("fr"), LanguageDetector::wordsOf(kFrench)) >= kLeastLittleWords);
        // typed in the window: nothing is asked for and nothing loaded
        spell(QStringLiteral("en-US"), QStringLiteral("hello"));   // (the document's own is held, as the spelling check holds it)
        const int held = loadedCount();
        Typing t;
        t.type(names);
        t.settle();
        QVERIFY(t.w.languageWatch()->looks() >= 1);
        QCOMPARE(t.w.languageWatch()->loadsAsked(), qint64(0));
        QCOMPARE(loadedCount(), held);
        QCOMPARE(t.w.languageWatch()->markedCount(), 0);
    }

    // A bare language is given the person's region when it has one, else the document's, else its usual one.
    void aBareLanguageTakesThePersonsRegion()
    {
        using jp::dict::LanguageDetector;
        QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Spain));
        QCOMPARE(LanguageDetector::dictionaryFor(QStringLiteral("es"), QStringLiteral("en-US")), QStringLiteral("es-ES"));
        QLocale::setDefault(QLocale(QLocale::Portuguese, QLocale::Portugal));
        QCOMPARE(LanguageDetector::dictionaryFor(QStringLiteral("pt"), QStringLiteral("en-US")), QStringLiteral("pt-PT"));
        QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Mexico));
        QCOMPARE(LanguageDetector::dictionaryFor(QStringLiteral("es"), QStringLiteral("en-US")), QStringLiteral("es-MX"));
        // no region of the person's that the language has: the document's
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom));
        QCOMPARE(LanguageDetector::dictionaryFor(QStringLiteral("es"), QStringLiteral("es-AR")), QStringLiteral("es-AR"));
        // neither: the usual one
        QCOMPARE(LanguageDetector::dictionaryFor(QStringLiteral("es"), QStringLiteral("en-GB")), QStringLiteral("es-MX"));
        // and Spanish typed by a person in Spain is marked as the Spanish of Spain
        QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Spain));
        jp::dict::LanguageDetector detector;
        QCOMPARE(detectReady(detector, kSpanish, QStringLiteral("en-US")).code, QStringLiteral("es-ES"));
    }

    // French typed after an English sentence is marked French when typing pauses, and only the French: the sentence before keeps the document's language. The text says it, the status bar
    // shows it and says how to take it back, the file keeps it as w:lang, and one Undo takes it back.
    void aFrenchSentenceIsMarkedAndShownInTheStatusBar()
    {
        Typing t;
        auto *status = t.w.findChild<QToolButton *>(QStringLiteral("languageStatus"));
        QVERIFY(status);
        t.type(QStringLiteral("Hello there. "));
        t.settle();
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        QCOMPARE(status->text(), jp::dict::languageName(QStringLiteral("en-US")));
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(languageAtOffset(*t.w.document(), 0, 20), QStringLiteral("fr-FR"), 10000);
        QTRY_COMPARE(status->text(), jp::dict::languageName(QStringLiteral("fr-FR")));
        QCOMPARE(t.w.languageWatch()->markedCount(), 1);
        // (the sentence before it is the document's: "there" has no language of its own)
        QCOMPARE(languageAtOffset(*t.w.document(), 0, 0), QString());
        QCOMPARE(languageAtOffset(*t.w.document(), 0, 8), QString());
        QCOMPARE(languageAtOffset(*t.w.document(), 0, 12), QString());
        QCOMPARE(languageAtOffset(*t.w.document(), 0, 13), QStringLiteral("fr-FR"));
        QCOMPARE(t.w.statusBar()->currentMessage(), QStringLiteral("This text is now checked as French. Undo takes it back."));
        const QByteArray xml = part(t.w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(xml.contains("<w:lang w:val=\"fr-FR\"/>"));
        QCOMPARE(xml.count("<w:lang"), 1);
        // one step takes it back, and what is typed after is not marked again
        QVERIFY(t.w.document()->undo());
        QCOMPARE(languageAtOffset(*t.w.document(), 0, 20), QString());
        const qint64 looks = t.w.languageWatch()->looks();
        t.type(QStringLiteral(" et puis nous allons dormir dans la chambre de ma soeur"));
        QTRY_VERIFY_WITH_TIMEOUT(t.w.languageWatch()->looks() > looks && !t.w.languageWatch()->pending(), 10000);
        QCOMPARE(languageAtOffset(*t.w.document(), 0, 20), QString());
        QCOMPARE(t.w.languageWatch()->markedCount(), 1);
    }

    // Undo's refusal holds for the paragraph for the rest of the session, however it grows or is split; the paragraph made after it is its own.
    void anUndoneMarkHoldsHoweverTheParagraphGrows()
    {
        Typing t;
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(t.w.languageWatch()->markedCount(), 1, 10000);
        QVERIFY(t.w.document()->undo());
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        // three more sentences (the paragraph's first words come again in them: a key made of the first words changed with them)
        t.type(QStringLiteral(" Bonjour tout le monde, nous allons manger. Ensuite nous allons dormir dans la chambre de ma soeur. Elle aime beaucoup la maison de nos parents."));
        t.settle();
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QString());
        QCOMPARE(t.w.languageWatch()->markedCount(), 1);
        // split in the middle: both halves keep the refusal
        QTextCursor mid(t.w.document()->story());
        mid.setPosition(20);
        t.w.view()->setCursor(mid);
        QTest::keyClick(t.w.view(), Qt::Key_Return);
        QTextCursor end(t.w.document()->story());
        end.movePosition(QTextCursor::End);
        t.w.view()->setCursor(end);
        t.type(QStringLiteral(" Nous mangeons ensemble ce soir avec toute la famille dans la maison de mes parents."));
        t.settle();
        QCOMPARE(ownLanguageOf(*t.w.document(), 1), QString());
        QCOMPARE(t.w.languageWatch()->markedCount(), 1);
        // a paragraph after it is not that paragraph: German typed there is marked
        QTest::keyClick(t.w.view(), Qt::Key_Return);
        t.type(kGerman);
        QTRY_COMPARE_WITH_TIMEOUT(t.w.languageWatch()->markedCount(), 2, 10000);
        QCOMPARE(ownLanguageOf(*t.w.document(), 2), QStringLiteral("de-DE"));
    }

    // A paragraph made by Enter in marked text does not take the program's guess with it, and English typed on after French in the same paragraph takes the mark off the English.
    void theNextParagraphAndTheEnglishAfterAreNotMarked()
    {
        Typing t;
        auto *status = t.w.findChild<QToolButton *>(QStringLiteral("languageStatus"));
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(t.w.languageWatch()->markedCount(), 1, 10000);
        QTest::keyClick(t.w.view(), Qt::Key_Return);
        QCOMPARE(proofingLanguageAt(*t.w.document(), t.w.view()->cursor()), QStringLiteral("en-US"));
        QTRY_COMPARE(status->text(), jp::dict::languageName(QStringLiteral("en-US")));   // (the new paragraph is in the document's language)
        t.type(kEnglish);
        t.settle();
        QCOMPARE(ownLanguageOf(*t.w.document(), 0), QStringLiteral("fr-FR"));
        QCOMPARE(ownLanguageOf(*t.w.document(), 1), QString());
        QCOMPARE(languageAtOffset(*t.w.document(), 1, 20), QString());
        QCOMPARE(t.w.languageWatch()->markedCount(), 1);
        // English typed on in the same paragraph after the French: the mark comes off it
        Typing u;
        u.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(u.w.languageWatch()->markedCount(), 1, 10000);
        u.type(QStringLiteral(" Now we are going to eat together tonight in the house of my parents."));
        QTRY_COMPARE_WITH_TIMEOUT(languageAtOffset(*u.w.document(), 0, int(kFrench.size()) + 20), QString(), 10000);
        QCOMPARE(languageAtOffset(*u.w.document(), 0, 10), QStringLiteral("fr-FR"));   // (the French stays marked)
        QVERIFY(!u.w.languageWatch()->pending());
    }

    // A language the person chose is never the program's to take back: French set by hand, English typed after it, stays as it is.
    void aLanguageSetByHandIsNotTakenBack()
    {
        Typing t;
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(t.w.languageWatch()->markedCount(), 1, 10000);
        // (the person chooses the same language over all of it: it is theirs now)
        QTextCursor all(t.w.document()->story());
        all.select(QTextCursor::Document);
        setProofingLanguage(*t.w.document(), all, QStringLiteral("fr-FR"));
        QTextCursor end(t.w.document()->story());
        end.movePosition(QTextCursor::End);
        t.w.view()->setCursor(end);
        t.type(QStringLiteral(" Now we are going to eat together tonight in the house of my parents."));
        t.settle();
        QCOMPARE(languageAtOffset(*t.w.document(), 0, int(kFrench.size()) + 20), QStringLiteral("fr-FR"));
    }

    // .rtf keeps no language: a save in it says so when text has one (marked by the program or the person), and says nothing when none has.
    void anRtfCopyIsToldItLeavesTheLanguageOut()
    {
        Typing t;
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(t.w.languageWatch()->markedCount(), 1, 10000);
        QString err;
        QStringList notes;
        QVERIFY(!t.w.document()->toRtf(&err, &notes).isEmpty());
        QVERIFY2(notes.join(QLatin1Char('\n')).contains(QStringLiteral("language")), qPrintable(notes.join(QLatin1Char('|'))));
        Typing plain;
        plain.type(kEnglish);
        plain.settle();
        QStringList none;
        QVERIFY(!plain.w.document()->toRtf(&err, &none).isEmpty());
        QVERIFY(!none.join(QLatin1Char('\n')).contains(QStringLiteral("language")));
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
        // a long paragraph is read at its end, no further than the limit, and a paragraph of many sentences is judged by its last ones
        QCOMPARE(t.w.languageWatch()->mostCharsRead(), LanguageWatch::kMostChars);
        QString many;
        const QStringList nouns = {QStringLiteral("chat"), QStringLiteral("chien"), QStringLiteral("jardin"), QStringLiteral("livre"), QStringLiteral("soleil"), QStringLiteral("village"), QStringLiteral("cheval"), QStringLiteral("fromage")};
        for (int i = 0; i < 30; ++i) many += QStringLiteral("Nous allons manger avec le %1 dans la maison. ").arg(nouns.at(i % nouns.size()));
        Typing sentences;
        QTextCursor in(sentences.w.document()->story());
        in.insertText(many.trimmed());
        QTRY_COMPARE_WITH_TIMEOUT(sentences.w.languageWatch()->markedCount(), 1, 10000);
        QCOMPARE(sentences.w.languageWatch()->mostSentencesJudged(), LanguageWatch::kMostSentences);
    }

    // The window before and after French is typed after an English sentence, when JO_SHOT_DIR names a folder.
    void thePicture()
    {
        if (qEnvironmentVariableIsEmpty("JO_SHOT_DIR")) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        Typing t;
        t.type(QStringLiteral("Hello there. "));
        t.settle();
        QTest::qWait(300);
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        t.w.grab().save(dir + QStringLiteral("/before.png"));
        t.type(kFrench);
        QTRY_COMPARE_WITH_TIMEOUT(t.w.languageWatch()->markedCount(), 1, 10000);
        QTest::qWait(500);
        t.w.grab().save(dir + QStringLiteral("/after.png"));
    }

    // A paragraph of more pieces than the limit says too much of its own to be looked at.
    void aParagraphOfManyPiecesIsNotLooked()
    {
        QByteArray runs;
        for (int i = 0; i < LanguageWatch::kMostPieces + 50; ++i)
            runs += run(i % 2 ? "Bonjour tout le monde, nous allons manger ensemble ce soir dans la maison de mes parents. " : "Nous mangeons ensemble ce soir avec toute la famille dans la maison de mes parents. ", i % 2 ? "<w:b/>" : "");
        Typing t(makeDocx(para(runs)));
        t.type(QStringLiteral("x"));
        t.settle();
        QCOMPARE(t.w.languageWatch()->markedCount(), 0);
        QVERIFY(t.w.languageWatch()->looks() >= 1);
        QCOMPARE(t.w.languageWatch()->mostChecks(), 0);
    }
};

QTEST_MAIN(LanguageDetectTests)
#include "tst_write_langdetect.moc"
