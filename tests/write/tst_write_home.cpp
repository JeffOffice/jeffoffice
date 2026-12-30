// Tests of JeffWrite's Home and Review tab commands that work on text and settings (apps/write/core/homeops.*, proofops.*, and the window's actions).
// Each document is built here from a few lines of XML.

#include "../cmdsearchcheck.h"
#include "../clipboardpanechecks.h"
#include "core/trackpolicy.h"
#include "core/cellspicture.h"
#include "core/pictureops.h"
#include "core/syslocale.h"
#include "core/workthread.h"
#include "../isolatesettings.h"
#include "../languageboxcheck.h"
#include "app/spelling.h"
#include "app/widgets.h"
#include "app/pastedefaults.h"
#include "app/theme.h"
#include <QTabWidget>
#include <QTreeWidget>
#include "app/settings.h"
#include "core/fontfiles.h"
#include "app/writedialogs.h"
#include "app/papertray.h"
#include "app/writewindow.h"
#include "app/pageview.h"
#include "app/pageoutput.h"
#include "render/pdfpage.h"
#include "render/renderer.h"
#include "flow/paginator.h"
#include "text/dictionaries.h"
#include "text/textengine.h"
#include "../pdfmarkcheck.h"
#include <QBuffer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QListWidget>
#include <atomic>
#include <QSemaphore>
#include <QScopeGuard>
#include <QPdfWriter>
#include "app/ruler.h"
#include "app/reviewpane.h"
#include "app/writeoutlineview.h"
#include "app/writefindpane.h"
#include "core/appinfo.h"
#include "core/accessops.h"
#include "core/linkops.h"
#include "core/commentops.h"
#include "core/compareops.h"
#include "core/gotoops.h"
#include "core/outlineops.h"
#include "core/normaltemplate.h"
#include "app/normaltemplateui.h"
#include "office/packageprops.h"
#include "core/pagesetup.h"
#include "app/userdefaults.h"
#include "core/editops.h"
#include "core/pictureops.h"
#include "core/reviewops.h"
#include "core/tableops.h"
#include "wml/wml.h"
#include "core/fonts.h"
#include "core/findops.h"
#include "core/homeops.h"
#include "core/insertops.h"
#include "core/styleops.h"
#include "flow/flowdocument.h"
#include "core/proofops.h"
#include "core/writedoc.h"
#include "core/writeprops.h"
#include "office/package.h"
#include "text/textprops.h"

#include <QAction>
#include <QClipboard>
#include <QDropEvent>
#include "../composinghelpers.h"
#include <QInputMethodEvent>
#include <QMimeData>
#include <QTextList>
#include <QLockFile>
#include <QThread>
#include <thread>
#include <QElapsedTimer>
#include <QSignalSpy>
#include "wml/htmlguard.h"
#include <QLabel>
#include <QMenu>
#include <QLineEdit>
#include <QStatusBar>
#include <QUrlQuery>
#include <QMessageBox>
#include <QPushButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include <QListWidget>
#include <QBuffer>
#include <QImage>
#include <QApplication>
#include <QTemporaryDir>
#include "app/pagepaint.h"
#include <QFile>
#include <QCryptographicHash>
#include <QScrollBar>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

using namespace jp;
using namespace jp::write;

namespace {

QTextCharFormat charFormatAtEnd(WriteWindow &w)
{
    QTextCursor e(w.document()->story());
    e.setPosition(w.document()->story()->characterCount() - 1);
    e.movePosition(QTextCursor::PreviousCharacter, QTextCursor::KeepAnchor);
    return e.charFormat();
}

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray xml(const QByteArray &body) { return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n") + body; }

QByteArray makeDocx(const QByteArray &body, const QByteArray &settings = QByteArray(), const QByteArray &styles = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    if (!settings.isEmpty()) {
        w.addPart(QStringLiteral("/word/settings.xml"), xml(QByteArray("<w:settings ") + kNs + ">" + settings + "</w:settings>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
    }
    if (!styles.isEmpty()) {
        w.addPart(QStringLiteral("/word/styles.xml"), xml(QByteArray("<w:styles ") + kNs + ">" + styles + "</w:styles>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    }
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

QByteArray run(const char *text, const QByteArray &props = QByteArray())
{
    return QByteArray("<w:r>") + (props.isEmpty() ? QByteArray() : "<w:rPr>" + props + "</w:rPr>") + "<w:t xml:space=\"preserve\">" + text + "</w:t></w:r>";
}
QByteArray para(const QByteArray &content, const QByteArray &props = QByteArray()) { return "<w:p>" + (props.isEmpty() ? QByteArray() : "<w:pPr>" + props + "</w:pPr>") + content + "</w:p>"; }

QStringList texts(const WriteDoc &doc)
{
    QStringList out;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) out << b.text();
    return out;
}

QTextCursor selectBlocks(QTextDocument *d, int firstBlock, int lastBlock)
{
    QTextCursor c(d);
    c.setPosition(d->findBlockByNumber(firstBlock).position());
    QTextBlock last = d->findBlockByNumber(lastBlock);
    c.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    return c;
}

// A picture of a widget for the person looking at the round's work: saved only when JP_SHOT_DIR names a folder.
void shot(QWidget *w, const QString &name)
{
    const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
    if (!dir.isEmpty() && w) w->grab().save(dir + QLatin1Char('/') + name);
}

// Runs `open` (which opens a modal dialog named `objectName`), fills the dialog in, and accepts it (or rejects it).
// With JO_SHOT_DIR set, saves a picture of the widget there as `name`.png (for the screenshots of a change's dialogs); otherwise does nothing.
void shotOf(QWidget *widget, const QString &name)
{
    const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
    if (!dir.isEmpty() && widget) widget->grab().save(dir + QLatin1Char('/') + name + QStringLiteral(".png"));
}

void withDialog(const std::function<void()> &open, const QString &objectName, const std::function<void(QDialog *)> &fill, bool accept = true)
{
    QString opened;
    QTimer once, watchdog;
    once.setSingleShot(true);
    watchdog.setSingleShot(true);
    auto closeAll = [](bool ok) {
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *d = qobject_cast<QDialog *>(top); d && d->isVisible()) {
                if (ok) d->accept();
                else d->reject();
            }
    };
    QObject::connect(&once, &QTimer::timeout, [&] {
        auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (dlg) opened = dlg->objectName();
        if (dlg && opened == objectName) fill(dlg);
        closeAll(accept && opened == objectName);
    });
    QObject::connect(&watchdog, &QTimer::timeout, [&] { closeAll(false); });
    once.start(0);
    watchdog.start(10000);
    open();
    QCOMPARE(opened, objectName);
}

QByteArray pngBytes()
{
    QImage image(40, 20, QImage::Format_ARGB32);
    image.fill(Qt::blue);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

// A package of a document protected as `edit` says (with the password, when given).
QByteArray protectedDocx(const QString &edit, const QString &password)
{
    auto d = open(makeDocx(para(run("hello"))));
    d->setProtection(office::wml::makeDocumentProtection(edit, password));
    return d->toDocx();
}

int picturesIn(WriteDoc &doc)
{
    int n = 0;
    for (int i = 0; i < doc.story()->characterCount(); ++i) n += isPictureAt(doc.story(), i);
    return n;
}

} // namespace

// A counting mime object: the data of a format is read only through retrieveData, so the count says how often it was.
struct CountingMime : QMimeData {
    mutable int reads = 0;
protected:
    QVariant retrieveData(const QString &format, QMetaType type) const override
    {
        ++reads;
        return QMimeData::retrieveData(format, type);
    }
};


// Holds the search of `^odd` at its third paragraph until it is told to stop (a counted wait: no clock). Returns the flag that stops it once it holds.
struct HeldSearch {
    std::atomic<bool> held{false};
    std::atomic<int> asked{0};
    std::atomic<std::atomic<bool> *> flagAt{nullptr};
    std::shared_ptr<std::atomic<bool>> flag;
    void start(WriteFindPane *pane, const QString &pattern = QStringLiteral("^odd"))
    {
        pane->setScanHook([this](int done) {
            ++asked;
            if (done == 3) {
                held = true;
                for (int i = 0; i < 20000000; ++i) {
                    const std::atomic<bool> *f = flagAt.load();
                    if (f && f->load()) break;
                    QThread::yieldCurrentThread();
                }
            }
            return true;
        });
        pane->findBox()->setText(pattern);
        QTRY_VERIFY(pane->searchRunning());
        flag = pane->searchCancelFlag();
        flagAt = flag.get();
        QTRY_VERIFY(held.load());
    }
};


// Keeps what is on the application's clipboard, and puts it back when the test is done.
struct ClipboardKeeper {
    QMimeData *kept = new QMimeData;
    ClipboardKeeper()
    {
        if (const QMimeData *now = QApplication::clipboard()->mimeData())
            for (const QString &f : now->formats()) kept->setData(f, now->data(f));
    }
    ~ClipboardKeeper() { QApplication::clipboard()->setMimeData(kept); }
    static void put(const QString &text) { QApplication::clipboard()->setText(text); }
};

// Puts the clipboard back as it was when the test ends (the test's own copies are not left for the next one).
struct ClipboardRestore {
    QMimeData *held = new QMimeData;
    ClipboardRestore()
    {
        if (const QMimeData *now = QApplication::clipboard()->mimeData())
            for (const QString &format : now->formats()) held->setData(format, now->data(format));
    }
    ~ClipboardRestore() { QApplication::clipboard()->setMimeData(held); }
};


class HomeTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    void caseOfWritesEachCase()
    {
        QCOMPARE(caseOf(QStringLiteral("hELLO wORLD. tHIS is it"), CaseMode::Sentence), QStringLiteral("Hello world. This is it"));
        QCOMPARE(caseOf(QStringLiteral("Hello World"), CaseMode::Lower), QStringLiteral("hello world"));
        QCOMPARE(caseOf(QStringLiteral("Hello World"), CaseMode::Upper), QStringLiteral("HELLO WORLD"));
        QCOMPARE(caseOf(QStringLiteral("the cat's hat"), CaseMode::Capitalize), QStringLiteral("The Cat's Hat"));
        QCOMPARE(caseOf(QStringLiteral("Hello World"), CaseMode::Toggle), QStringLiteral("hELLO wORLD"));
        // The middle of a sentence or a word stays in the middle.
        QCOMPARE(caseOf(QStringLiteral("ello"), CaseMode::Sentence, false), QStringLiteral("ello"));
        QCOMPARE(caseOf(QStringLiteral("ello"), CaseMode::Capitalize, true, false), QStringLiteral("ello"));
        // A letter that would become two stays one.
        QCOMPARE(caseOf(QString::fromUtf8("stra\xC3\x9F" "e"), CaseMode::Upper), QString::fromUtf8("STRA\xC3\x9F" "E"));
    }

    void changeCaseKeepsTheLookAndIsOneStep()
    {
        auto doc = open(makeDocx(para(run("hello ", "<w:b/>") + run("wORLD", "<w:i/>"))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QCOMPARE(changeCase(*doc, c, CaseMode::Capitalize), 6);
        QCOMPARE(texts(*doc).first(), QStringLiteral("Hello World"));
        QCOMPARE(c.selectedText(), QStringLiteral("Hello World"));
        QTextCursor at(doc->story());
        at.setPosition(1);
        QVERIFY(at.charFormat().fontWeight() >= QFont::DemiBold);
        at.setPosition(9);
        QVERIFY(at.charFormat().fontItalic());
        doc->story()->undo();
        QCOMPARE(texts(*doc).first(), QStringLiteral("hello wORLD"));
    }

    void characterShadingAndBorderAreSetDrawnAndKept()
    {
        auto doc = open(makeDocx(para(run("one two three"))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(4);
        c.setPosition(7, QTextCursor::KeepAnchor);
        setCharShading(*doc, c, QColor(0xFF, 0xD9, 0x66));
        setCharBorder(*doc, c, true);
        QTextCursor at(doc->story());
        at.setPosition(6);
        QCOMPARE(at.charFormat().stringProperty(prop::CharShade), QStringLiteral("FFD966"));
        QVERIFY(at.charFormat().hasProperty(tp::HighlightRefP));   // (drawn as a color behind the letters)
        QVERIFY(at.charFormat().hasProperty(tp::RunBorder));
        at.setPosition(2);
        QVERIFY(!at.charFormat().hasProperty(prop::CharShade));
        QVERIFY(allSelected(c, [](const QTextCharFormat &f) { return f.hasProperty(tp::RunBorder); }));
        // The file says them as a run's border and shading, in the schema's order, and not as a highlight.
        const QByteArray body = part(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(body.contains("<w:bdr w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/><w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FFD966\"/>"), body.constData());
        QVERIFY(!body.contains("w:highlight"));
        // Opened again, both are there.
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QTextCursor r(again->story());
        r.setPosition(6);
        QCOMPARE(r.charFormat().stringProperty(prop::CharShade), QStringLiteral("FFD966"));
        QVERIFY(r.charFormat().hasProperty(tp::RunBorder));
        QVERIFY(r.charFormat().hasProperty(tp::HighlightRefP));
        // Taking them away leaves the run as plain text, and one step of Undo brings one back.
        c.setPosition(4);
        c.setPosition(7, QTextCursor::KeepAnchor);
        setCharShading(*doc, c, QColor());
        setCharBorder(*doc, c, false);
        const QByteArray gone = part(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(!gone.contains("w:shd"));
        QVERIFY(!gone.contains("w:bdr"));
        doc->story()->undo();
        QVERIFY(part(doc->toDocx(), QStringLiteral("/word/document.xml")).contains("w:bdr"));
    }

    void aFilesCharacterShadingAndBorderCanBeReplaced()
    {
        auto doc = open(makeDocx(para(run("shaded", "<w:bdr w:val=\"double\" w:sz=\"8\" w:space=\"1\" w:color=\"FF0000\"/><w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"00FF00\"/>"))));
        QVERIFY(doc);
        QTextCursor at(doc->story());
        at.setPosition(2);
        QCOMPARE(at.charFormat().stringProperty(prop::CharShade), QStringLiteral("00FF00"));
        QVERIFY(at.charFormat().hasProperty(tp::RunBorder));
        QVERIFY(part(doc->toDocx(), QStringLiteral("/word/document.xml")).contains("w:fill=\"00FF00\""));   // (kept as it was)
        QTextCursor c(doc->story());
        c.select(QTextCursor::Document);
        setCharShading(*doc, c, QColor(0, 0, 255));
        setCharBorder(*doc, c, false);
        const QByteArray body = part(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(body.contains("w:fill=\"0000FF\""));
        QVERIFY(!body.contains("00FF00"));
        QVERIFY(!body.contains("w:bdr"));
    }

    void changeCaseWithoutASelectionChangesTheWord()
    {
        auto doc = open(makeDocx(para(run("one two three"))));
        QTextCursor c(doc->story());
        c.setPosition(5);
        QCOMPARE(changeCase(*doc, c, CaseMode::Upper), 3);
        QCOMPARE(texts(*doc).first(), QStringLiteral("one TWO three"));
        QVERIFY(!c.hasSelection());
    }

    void changeCaseUnderTrackChangesIsATrackedReplacement()
    {
        auto doc = open(makeDocx(para(run("hello"))));
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QCOMPARE(changeCase(*doc, c, CaseMode::Upper), 5);
        const QByteArray out = part(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(out.contains("<w:del "));
        QVERIFY(out.contains("<w:ins "));
        QVERIFY(out.contains("HELLO"));
        QVERIFY(out.contains("hello"));
    }

    void shiftF3CyclesThroughTheCases()
    {
        QCOMPARE(nextCaseInCycle(QStringLiteral("hello there")), CaseMode::Capitalize);
        QCOMPARE(nextCaseInCycle(QStringLiteral("Hello There")), CaseMode::Upper);
        QCOMPARE(nextCaseInCycle(QStringLiteral("HELLO THERE")), CaseMode::Lower);
        QCOMPARE(nextCaseInCycle(QStringLiteral("Hello there")), CaseMode::Capitalize);
    }

    void sortOrdersParagraphsAndKeepsEachPlacesLook()
    {
        auto doc = open(makeDocx(para(run("pear")) + para(run("Apple", "<w:b/>")) + para(run("fig")) + para(run("tail"))));
        QTextCursor c = selectBlocks(doc->story(), 0, 2);
        SortOptions o;
        o.keys = {SortKey{}};
        QCOMPARE(sortParagraphs(*doc, c, o), 3);
        QCOMPARE(texts(*doc), (QStringList{"Apple", "fig", "pear", "tail"}));
        // The bold goes with its word.
        QTextCursor at(doc->story());
        at.setPosition(1);
        QVERIFY(at.charFormat().fontWeight() >= QFont::DemiBold);
        at.setPosition(doc->story()->findBlockByNumber(1).position() + 1);
        QVERIFY(at.charFormat().fontWeight() < QFont::DemiBold);
        doc->story()->undo();
        QCOMPARE(texts(*doc), (QStringList{"pear", "Apple", "fig", "tail"}));
    }

    void sortByNumberAndFieldAndHeader()
    {
        auto doc = open(makeDocx(para(run("name,qty")) + para(run("a,10")) + para(run("b,9")) + para(run("c,100"))));
        QTextCursor c = selectBlocks(doc->story(), 0, 3);
        SortOptions o;
        SortKey k;
        k.field = 2;
        k.type = SortKey::Number;
        o.keys = {k};
        o.separator = QLatin1Char(',');
        o.header = true;
        QCOMPARE(sortParagraphs(*doc, c, o), 3);
        QCOMPARE(texts(*doc), (QStringList{"name,qty", "b,9", "a,10", "c,100"}));
        o.keys[0].descending = true;
        QCOMPARE(sortParagraphs(*doc, c, o), 3);
        QCOMPARE(texts(*doc), (QStringList{"name,qty", "c,100", "a,10", "b,9"}));
    }

    void sortByDateAndSecondKey()
    {
        auto doc = open(makeDocx(para(run("x 3/1/2020")) + para(run("y 1/15/2020")) + para(run("z 1/15/2020"))));
        QTextCursor c = selectBlocks(doc->story(), 0, 2);
        SortOptions o;
        SortKey d;
        d.type = SortKey::Date;
        d.field = 2;
        SortKey t;
        t.descending = true;
        o.keys = {d, t};
        o.separator = QLatin1Char(' ');
        QCOMPARE(sortParagraphs(*doc, c, o), 3);
        QCOMPARE(texts(*doc), (QStringList{"z 1/15/2020", "y 1/15/2020", "x 3/1/2020"}));
    }

    void sortWorksWhileTrackingAndRefusesOneParagraph()
    {
        auto doc = open(makeDocx(para(run("b")) + para(run("a"))));
        QTextCursor c = selectBlocks(doc->story(), 0, 1);
        SortOptions o;
        o.keys = {SortKey{}};
        doc->setTrackChanges(true);
        QCOMPARE(sortParagraphs(*doc, c, o), 2);   // (a sort is not recorded as a tracked change: it is made as it is with Track Changes off)
        QCOMPARE(texts(*doc), (QStringList{"a", "b"}));
        doc->setTrackChanges(false);
        QTextCursor one = selectBlocks(doc->story(), 0, 0);
        QCOMPARE(sortParagraphs(*doc, one, o), 0);
        QCOMPARE(texts(*doc), (QStringList{"a", "b"}));
    }

    void wordCountCountsWordsCharactersAndParagraphs()
    {
        auto doc = open(makeDocx(para(run("Two words")) + para(run("")) + para(run("and ") + run("hidden", "<w:vanish/>") + run(" here"))));
        QTextCursor none(doc->story());
        const WordStats s = countWords(*doc, none, true);
        QCOMPARE(s.words, 4);
        QCOMPARE(s.paragraphs, 2);
        QCOMPARE(s.charactersNoSpaces, 8 + 3 + 4);
        QCOMPARE(s.charactersWithSpaces, 9 + 4 + 5);
        QTextCursor sel(doc->story());
        sel.setPosition(0);
        sel.setPosition(3, QTextCursor::KeepAnchor);
        const WordStats part = countWords(*doc, sel, true);
        QCOMPARE(part.words, 1);
        QCOMPARE(part.charactersNoSpaces, 3);
    }

    // The command and its box are called Word Count, as in the other apps.
    void wordCountIsCalledWordCountLikeTheOtherApps()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("Two words")))), QString());
        QCOMPARE(w.act(QStringLiteral("review.wordCount"))->text(), QStringLiteral("Word Count"));
        withDialog([&] { w.act(QStringLiteral("review.wordCount"))->trigger(); }, QStringLiteral("wordCountDialog"),
                   [&](QDialog *d) { QCOMPARE(d->windowTitle(), QStringLiteral("Word Count")); }, false);
    }

    void wordCountIncludesFootnotesOnlyWhenAsked()
    {
        QByteArray body = para(run("Body text") + "<w:r><w:footnoteReference w:id=\"2\"/></w:r>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QTextCursor none(doc->story());
        QCOMPARE(countWords(*doc, none, false).words, 2);
        QVERIFY(countWords(*doc, none, true).words >= 2);
    }

    void pasteMergedKeepsOnlyTheEmphasis()
    {
        auto doc = open(makeDocx(para(run("Say: ", "<w:i/>"))));
        QTextDocument src;
        QTextCursor sc(&src);
        QTextCharFormat plain, boldRed;
        boldRed.setFontWeight(QFont::Bold);
        boldRed.setForeground(Qt::red);
        boldRed.setFontPointSize(30);
        plain.setFontPointSize(30);
        sc.insertText("big ", plain);
        sc.insertText("bold", boldRed);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::End);
        pasteMerged(*doc, c, QTextDocumentFragment(&src));
        QCOMPARE(texts(*doc).first(), QStringLiteral("Say: big bold"));
        QTextCursor at(doc->story());
        at.setPosition(8);   // inside "big "
        QVERIFY(at.charFormat().fontWeight() < QFont::DemiBold);
        at.setPosition(11);   // inside "bold"
        QVERIFY(at.charFormat().fontWeight() >= QFont::DemiBold);
        QVERIFY(at.charFormat().fontPointSize() < 20);   // the size is the place's own
        QVERIFY(!at.charFormat().hasProperty(QTextFormat::ForegroundBrush) || at.charFormat().foreground().color() != QColor(Qt::red));
        doc->story()->undo();
        QCOMPARE(texts(*doc).first(), QStringLiteral("Say: "));
    }

    void theProofingLanguageIsSetReadAndWrittenAsWLang()
    {
        auto doc = open(makeDocx(para(run("colour ", "<w:i/>") + run("color", "<w:lang w:val=\"en-US\" w:eastAsia=\"ja-JP\"/>"))));
        QTextCursor c(doc->story());
        QCOMPARE(proofingLanguageAt(*doc, c), QStringLiteral("en-US"));
        c.setPosition(0);
        c.setPosition(6, QTextCursor::KeepAnchor);
        setProofingLanguage(*doc, c, QStringLiteral("en-GB"));
        QCOMPARE(proofingLanguageAt(*doc, c), QStringLiteral("en-GB"));
        // The second run keeps its other attributes and takes the new language.
        QTextCursor d(doc->story());
        d.setPosition(8);
        d.setPosition(11, QTextCursor::KeepAnchor);
        setProofingLanguage(*doc, d, QStringLiteral("fr-FR"));
        const QByteArray out = part(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("<w:i/><w:lang w:val=\"en-GB\"/>"), out.constData());
        QVERIFY2(out.contains("w:val=\"fr-FR\"") && out.contains("w:eastAsia=\"ja-JP\""), out.constData());
        // Back to the document's.
        setProofingLanguage(*doc, c, QString());
        QVERIFY(!part(doc->toDocx(), QStringLiteral("/word/document.xml")).contains("en-GB"));
        // The file reads again with the language.
        auto again = open(doc->toDocx());
        QTextCursor r(again->story());
        r.setPosition(9);
        QCOMPARE(proofingLanguageAt(*again, r), QStringLiteral("fr-FR"));
    }

    // Set Proofing Language lists every language a file can hold, by name, and marks those that are checked. Text marked as one with no dictionary (Hungarian) keeps the
    // tag in the file and in the status bar's name, is not checked against another language's words, and the box offers that language again.
    void theLanguageBoxListsEveryLanguageAndKeepsOneWithNoDictionary()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("Szia vilag")))), QString());
        QVERIFY(!jp::misspellings(w.document()->story()).isEmpty());   // (English does not know the words)
        w.view()->selectAll();
        withDialog([&] { w.act(QStringLiteral("review.language"))->trigger(); }, QStringLiteral("languageDialog"), [&](QDialog *d) {
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("languages"))->currentItem()->data(Qt::UserRole).toString(), QStringLiteral("en-US"));
            checkLanguageBox(d);
            chooseInLanguageBox(d, QStringLiteral("hu-HU"));
        });
        QTextCursor at(w.document()->story());
        at.setPosition(2);
        QCOMPARE(proofingLanguageAt(*w.document(), at), QStringLiteral("hu-HU"));
        QVERIFY(jp::misspellings(w.document()->story()).isEmpty());
        QTRY_COMPARE(w.findChild<QToolButton *>(QStringLiteral("languageStatus"))->text(), jp::dict::languageName(QStringLiteral("hu-HU")));
        const QByteArray xml = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(xml.contains("<w:lang w:val=\"hu-HU\"/>"), xml.constData());
        withDialog([&] { w.act(QStringLiteral("review.language"))->trigger(); }, QStringLiteral("languageDialog"), [&](QDialog *d) {
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("languages"))->currentItem()->data(Qt::UserRole).toString(), QStringLiteral("hu-HU"));
        }, false);
    }

    void doNotCheckSpellingIsAMarkOnTheText()
    {
        auto doc = open(makeDocx(para(run("xyzzy plugh"))));
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        QVERIFY(!noProofAt(c));
        setNoProof(*doc, c, true);
        QVERIFY(noProofAt(c));
        QVERIFY(part(doc->toDocx(), QStringLiteral("/word/document.xml")).contains("<w:noProof/>"));
        setNoProof(*doc, c, false);
        QVERIFY(!part(doc->toDocx(), QStringLiteral("/word/document.xml")).contains("noProof"));
    }

    void translateOpensOnlyAWebAddressWithTheTextInIt()
    {
        const QString url = translateUrl(QStringLiteral("https://translate.example.org/app"), QStringLiteral("fr"), QStringLiteral("Hello & goodbye"));
        QVERIFY2(url.startsWith(QLatin1String("https://translate.example.org/app?")), qPrintable(url));
        QVERIFY(url.contains(QLatin1String("target=fr")));
        QVERIFY(url.contains(QLatin1String("source=auto")));
        QVERIFY(url.contains(QLatin1String("Hello%20%26%20goodbye")) || url.contains(QLatin1String("Hello+%26+goodbye")));
        QVERIFY(translateUrl(QString(), QStringLiteral("de"), QStringLiteral("x")).startsWith(QLatin1String("https://libretranslate.com/")));
        QVERIFY(translateUrl(QStringLiteral("file:///etc/passwd"), QStringLiteral("de"), QStringLiteral("x")).isEmpty());
        QVERIFY(translateUrl(QStringLiteral("javascript:alert(1)"), QStringLiteral("de"), QStringLiteral("x")).isEmpty());
        // A long text is cut at the service's limit.
        const QString longUrl = translateUrl(QString(), QStringLiteral("de"), QString(9000, QLatin1Char('a')));
        QVERIFY(longUrl.count(QLatin1Char('a')) <= 5000 + 40);
        QVERIFY(longUrl.size() < 5300);
    }

    void protectionIsReadWrittenAndKeptAsTheFileHadIt()
    {
        namespace wml = jp::office::wml;
        const QByteArray body = para(run("x"));
        const QByteArray settings = "<w:zoom w:percent=\"100\"/><w:defaultTabStop w:val=\"720\"/>";
        auto doc = open(makeDocx(body, settings));
        QVERIFY(!doc->protection());
        doc->setProtection(wml::makeDocumentProtection(QStringLiteral("trackedChanges"), QStringLiteral("secret")));
        QVERIFY(doc->isModified());
        const QByteArray saved = part(doc->toDocx(), QStringLiteral("/word/settings.xml"));
        // In the schema's place: after the zoom, before the default tab stop.
        QVERIFY2(saved.indexOf("<w:zoom") < saved.indexOf("<w:documentProtection") && saved.indexOf("<w:documentProtection") < saved.indexOf("<w:defaultTabStop"), saved.constData());
        QVERIFY(saved.contains("w:edit=\"trackedChanges\"") && saved.contains("w:enforcement=\"1\"") && saved.contains("w:cryptAlgorithmSid=\"14\""));
        QVERIFY(!saved.contains("secret"));
        auto again = open(doc->toDocx());
        QVERIFY(again->protection());
        QCOMPARE(again->protection()->edit, QStringLiteral("trackedChanges"));
        QVERIFY(again->protection()->enforced && again->protection()->hasPassword());
        QVERIFY(wml::documentProtectionAccepts(*again->protection(), QStringLiteral("secret")));
        QVERIFY(!wml::documentProtectionAccepts(*again->protection(), QStringLiteral("Secret")));
        QVERIFY(!wml::documentProtectionAccepts(*again->protection(), QString()));
        // Saved again without a change: the element is as it was (its salt and hash stay).
        QCOMPARE(part(again->toDocx(), QStringLiteral("/word/settings.xml")).count("<w:documentProtection"), 1);
        again->setProtection(std::nullopt);
        QVERIFY(!part(again->toDocx(), QStringLiteral("/word/settings.xml")).contains("documentProtection"));
    }

    void aFileWithoutSettingsGetsAPartForTheProtection()
    {
        namespace wml = jp::office::wml;
        auto doc = open(makeDocx(para(run("x"))));
        doc->setProtection(wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        const QByteArray saved = part(doc->toDocx(), QStringLiteral("/word/settings.xml"));
        QVERIFY2(saved.contains("<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\"/>"), saved.constData());
        QVERIFY(wml::documentProtectionAccepts(*open(doc->toDocx())->protection(), QStringLiteral("anything")));
    }

    void aPasswordHashFromAnotherProgramIsCheckedByItsOwnAlgorithm()
    {
        namespace wml = jp::office::wml;
        // SHA-512, salt "salt", 2 rounds, for the password "pw": made here by the algorithm of the file format (the salt and the UTF-16 password hashed, then the hash and a counter).
        QByteArray utf16("p\0w\0", 4);
        QByteArray h = QCryptographicHash::hash(QByteArray("salt") + utf16, QCryptographicHash::Sha512);
        for (quint32 i = 0; i < 2; ++i) {
            QByteArray counter;
            for (int b = 0; b < 4; ++b) counter.append(char((i >> (8 * b)) & 0xFF));
            h = QCryptographicHash::hash(h + counter, QCryptographicHash::Sha512);
        }
        wml::DocumentProtection p;
        p.edit = QStringLiteral("readOnly");
        p.enforced = true;
        p.xml = "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\" w:algorithmName=\"SHA-512\" w:hashValue=\"" + h.toBase64() + "\" w:saltValue=\"" + QByteArray("salt").toBase64() +
                "\" w:spinCount=\"2\"/>";
        QVERIFY(wml::documentProtectionAccepts(p, QStringLiteral("pw")));
        QVERIFY(!wml::documentProtectionAccepts(p, QStringLiteral("px")));
        // An algorithm that is not known never matches (the protection can't be stopped from here).
        p.xml.replace("SHA-512", "MD5");
        QVERIFY(!wml::documentProtectionAccepts(p, QStringLiteral("pw")));
    }

    void aDocumentProtectedAsReadOnlyIsHeldReadOnlyUntilTheProtectionStops()
    {
        namespace wml = jp::office::wml;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        auto made = open(makeDocx(para(run("hello")), "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\"/>"));
        w.setDocument(std::move(made), QString());
        QVERIFY(w.isReadOnly());
        QVERIFY2(w.windowTitle().contains(QLatin1String("Protected")), qPrintable(w.windowTitle()));
        QTextCursor c(w.document()->story());
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(w.document()->story()->toPlainText() == QStringLiteral("hello"));
        QVERIFY(!w.document()->canUndo());   // (the command was refused)
        w.document()->setProtection(std::nullopt);
        QVERIFY(!w.isReadOnly());
        QVERIFY(!w.windowTitle().contains(QLatin1String("Protected")));
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(w.document()->canUndo());
    }

    void lockedTrackingKeepsTrackChangesOnAndTheChangesUnresolved()
    {
        namespace wml = jp::office::wml;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("hello")), "<w:documentProtection w:edit=\"trackedChanges\" w:enforcement=\"1\"/>")), QString());
        QVERIFY(!w.isReadOnly());
        QVERIFY(w.document()->trackChanges());
        QVERIFY(!w.act(QStringLiteral("review.trackChanges"))->isEnabled());
        QVERIFY(!w.act(QStringLiteral("review.acceptAll"))->isEnabled());
        w.document()->setProtection(std::nullopt);
        QVERIFY(w.act(QStringLiteral("review.trackChanges"))->isEnabled());
    }

    void aDocumentProtectedForCommentsStaysReadOnlyButTakesComments()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("hello")), "<w:documentProtection w:edit=\"comments\" w:enforcement=\"1\"/>")), QString());
        QVERIFY(w.isReadOnly());
        QTextCursor c(w.document()->story());
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(!w.document()->canUndo());
    }

    void diffTextTellsWordsApartAndRebuildsTheNewText()
    {
        CompareOptions o;
        const QString from = QStringLiteral("The quick brown fox jumps over the lazy dog."), to = QStringLiteral("The quick red fox leaps over the very lazy dog.");
        const QVector<TextEdit> edits = diffText(from, to, o);
        QVERIFY(edits.size() >= 2);
        // Applying the edits from the end gives the new text.
        QString rebuilt = from;
        for (int i = int(edits.size()) - 1; i >= 0; --i) rebuilt.replace(edits.at(i).deleteFrom, edits.at(i).deleteTo - edits.at(i).deleteFrom, edits.at(i).insertText);
        QCOMPARE(rebuilt, to);
        QVERIFY(diffText(from, from, o).isEmpty());
        o.ignoreCase = true;
        QVERIFY(diffText(QStringLiteral("Hello World"), QStringLiteral("hello world"), o).isEmpty());
    }

    void compareMakesTrackedChangesThatAcceptToTheRevisedAndRejectToTheOriginal()
    {
        const QByteArray one = para(run("Title")) + para(run("The quick brown fox.")) + para(run("Removed paragraph.")) + para(run("Same ending."));
        const QByteArray two = para(run("Title")) + para(run("The quick red fox.")) + para(run("New paragraph here.")) + para(run("Another new one.")) + para(run("Same ending.")) + para(run("Added last."));
        auto original = open(makeDocx(one)), revised = open(makeDocx(two));
        CompareOptions o;
        o.author = QStringLiteral("Reviewer");
        int changes = 0;
        auto result = compareDocuments(*original, *revised, o, &changes);
        QVERIFY(result);
        QVERIFY(changes >= 4);
        QVERIFY(revisionCount(result->story()) > 0);
        // The result is a document of tracked changes, signed with the author.
        const QByteArray out = part(result->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(out.contains("w:author=\"Reviewer\""));
        QVERIFY(out.contains("<w:ins ") && out.contains("<w:del "));
        // The original is as it was.
        QCOMPARE(texts(*original), (QStringList{"Title", "The quick brown fox.", "Removed paragraph.", "Same ending."}));
        auto reject = open(result->toDocx());
        rejectAll(*reject);
        QCOMPARE(texts(*reject), texts(*original));
        auto accept = open(result->toDocx());
        acceptAll(*accept);
        QCOMPARE(texts(*accept), texts(*revised));
    }

    void compareOfEqualDocumentsHasNoChangesAndOfALastParagraphDeletedLeavesNoEmptyOne()
    {
        auto a = open(makeDocx(para(run("One")) + para(run("Two")))), b = open(makeDocx(para(run("One")) + para(run("Two"))));
        int changes = -1;
        auto same = compareDocuments(*a, *b, CompareOptions(), &changes);
        QVERIFY(same);
        QCOMPARE(changes, 0);
        QCOMPARE(revisionCount(same->story()), 0);
        auto shorter = open(makeDocx(para(run("One"))));
        auto cut = compareDocuments(*a, *shorter, CompareOptions(), &changes);
        QVERIFY(cut);
        acceptAll(*cut);
        QCOMPARE(texts(*cut), (QStringList{"One"}));
    }

    void compareHandlesDocumentsWithManyParagraphsAndEmptyOnes()
    {
        QByteArray one, two;
        for (int i = 0; i < 300; ++i) {
            one += para(run(QByteArray("Paragraph number ") + QByteArray::number(i)));
            two += para(run(QByteArray("Paragraph number ") + QByteArray::number(i % 7 == 0 ? i + 1000 : i)));
        }
        auto a = open(makeDocx(one)), b = open(makeDocx(two));
        auto r = compareDocuments(*a, *b, CompareOptions(), nullptr);
        QVERIFY(r);
        auto accept = open(r->toDocx());
        acceptAll(*accept);
        QCOMPARE(texts(*accept), texts(*b));
        auto empty = open(makeDocx(para(QByteArray())));
        auto r2 = compareDocuments(*empty, *b, CompareOptions(), nullptr);
        QVERIFY(r2);
        acceptAll(*r2);
        QVERIFY(r2->story()->toPlainText().contains(QStringLiteral("Paragraph number 1000")));
    }

    void theCompareCommandOpensTheResultInAWindowOfItsOwn()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile f(dir.filePath(QStringLiteral("revised.docx")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(makeDocx(para(run("Alpha")) + para(run("Beta changed"))));
        f.close();
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("Alpha")) + para(run("Beta")))), QString());
        const int before = QApplication::topLevelWidgets().size();
        CompareOptions o;
        o.author = QStringLiteral("Me");
        QVERIFY(w.compareWith(dir.filePath(QStringLiteral("revised.docx")), o) > 0);
        WriteWindow *made = nullptr;
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *ww = qobject_cast<WriteWindow *>(top); ww && ww != &w) made = ww;
        QVERIFY(made);
        QVERIFY(QApplication::topLevelWidgets().size() > before);
        QVERIFY(revisionCount(made->document()->story()) > 0);
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("Alpha\nBeta"));   // (the original is as it was)
        QVERIFY(w.compareWith(dir.filePath(QStringLiteral("missing.docx")), o) < 0);
        made->document()->setModified(false);
        made->close();
    }

    void sortInATableSortsItsRows()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("x")))), QString());
        NewTable t;
        t.rows = 3;
        t.columns = 2;
        QTextCursor c(w.document()->story());
        c.setPosition(0);
        insertTable(*w.document(), c, t);
        w.view()->refresh();
        QStringList cells;
        for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
            if (inTable(b)) cells << b.text();
        QCOMPARE(cells.size(), 6);
        // Fill the cells: b 2 / a 1 / c 3.
        const QStringList words = {"b", "2", "a", "1", "c", "3"};
        int i = 0;
        for (QTextBlock b = w.document()->story()->begin(); b.isValid() && i < 6; b = b.next()) {
            if (!inTable(b)) continue;
            QTextCursor t2(w.document()->story());
            t2.setPosition(b.position());
            insertText(*w.document(), t2, words.at(i++));
        }
        QTextCursor in(w.document()->story());
        for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
            if (inTable(b)) {
                in.setPosition(b.position());
                break;
            }
        w.view()->setCursor(in);
        SortOptions o;
        o.keys = {SortKey{}};
        QCOMPARE(w.sortSelection(o), 1);
        QStringList after;
        for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
            if (inTable(b)) after << b.text();
        QCOMPARE(after, (QStringList{"a", "1", "b", "2", "c", "3"}));
    }

    void contrastIsWorkedOutAsTheGuidelinesDo()
    {
        QVERIFY(qAbs(contrastRatio(Qt::black, Qt::white) - 21.0) < 0.01);
        QVERIFY(qAbs(contrastRatio(Qt::white, Qt::white) - 1.0) < 0.001);
        QVERIFY(contrastRatio(QColor(0x77, 0x77, 0x77), Qt::white) > 4.4 && contrastRatio(QColor(0x77, 0x77, 0x77), Qt::white) < 4.6);
    }

    void theAccessibilityCheckFindsAPictureWithoutAltTextAndStopsFindingItOnceDescribed()
    {
        auto doc = open(makeDocx(para(run("Before after"))));
        QImage image(40, 20, QImage::Format_ARGB32);
        image.fill(Qt::blue);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, png, QStringLiteral("blue")), PictureResult::Ok);
        QVector<AccessIssue> issues = checkAccessibility(*doc);
        QCOMPARE(issues.size(), 1);
        QCOMPARE(int(issues.first().kind), int(AccessIssue::MissingAltText));
        QCOMPARE(issues.first().position, 7);
        QVERIFY(setPictureAltText(*doc, 7, QStringLiteral("A blue box")));
        QVERIFY(checkAccessibility(*doc).isEmpty());
        QVERIFY(setPictureWrap(*doc, 7, PictureWrap::Square));
        issues = checkAccessibility(*doc);
        QCOMPARE(issues.size(), 1);
        QCOMPARE(int(issues.first().kind), int(AccessIssue::FloatingPicture));
    }

    void theAccessibilityCheckFindsHeadingsOutOfOrderAndTextThatIsHardToRead()
    {
        const QByteArray styles = "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/></w:style>"
                                  "<w:style w:type=\"paragraph\" w:styleId=\"Heading3\"><w:name w:val=\"heading 3\"/></w:style></w:styles>";
        Q_UNUSED(styles);
        auto doc = open(makeDocx(para(run("One"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("Three"), "<w:pStyle w:val=\"Heading3\"/>") + para(run("pale yellow words", "<w:color w:val=\"FFFF99\"/>")) +
                                 para(run("dark words", "<w:color w:val=\"000000\"/>"))));
        const QVector<AccessIssue> issues = checkAccessibility(*doc);
        int order = 0, contrast = 0;
        for (const AccessIssue &i : issues) {
            order += i.kind == AccessIssue::HeadingOrder;
            contrast += i.kind == AccessIssue::LowContrast;
        }
        QCOMPARE(order, 1);
        QCOMPARE(contrast, 1);
    }

    void theAccessibilityCheckFindsATableWithoutAHeaderRowAndBlankCells()
    {
        auto doc = open(makeDocx(para(run("x"))));
        NewTable t;
        t.rows = 2;
        t.columns = 2;
        QTextCursor c(doc->story());
        c.setPosition(0);
        insertTable(*doc, c, t);
        QVector<AccessIssue> issues = checkAccessibility(*doc);
        int header = 0, blank = 0;
        for (const AccessIssue &i : issues) {
            header += i.kind == AccessIssue::TableWithoutHeader;
            blank += i.kind == AccessIssue::BlankTableCell;
        }
        QCOMPARE(header, 1);
        QCOMPARE(blank, 4);
    }

    void theAccessibilityCheckFindsMergedCellsOnceForATableAndLinksWithNoMeaningfulWords()
    {
        auto doc = open(makeDocx(para(run("Read click here now and the site"))));
        QString problem;
        QTextCursor sel(doc->story());
        sel.setPosition(5);
        sel.setPosition(15, QTextCursor::KeepAnchor);
        QVERIFY2(insertHyperlink(*doc, sel, QStringLiteral("https://example.com"), QString(), QString(), QString(), &problem), qPrintable(problem));
        QTextCursor sel2(doc->story());
        const int at = doc->story()->toPlainText().indexOf(QLatin1String("the site"));
        sel2.setPosition(at);
        sel2.setPosition(at + 8, QTextCursor::KeepAnchor);
        QVERIFY2(insertHyperlink(*doc, sel2, QStringLiteral("https://example.org/tides"), QString(), QString(), QString(), &problem), qPrintable(problem));
        QVector<AccessIssue> issues = checkAccessibility(*doc);
        int vague = 0;
        for (const AccessIssue &i : issues) vague += i.kind == AccessIssue::LinkText;
        QCOMPARE(vague, 1);
        QVERIFY(unhelpfulLinkText(QStringLiteral(" Click   HERE ")));
        QVERIFY(unhelpfulLinkText(QStringLiteral("https://example.com/a")));
        QVERIFY(unhelpfulLinkText(QString()));
        QVERIFY(!unhelpfulLinkText(QStringLiteral("the tide tables")));
        NewTable t;
        t.rows = 2;
        t.columns = 3;
        QTextCursor c(doc->story());
        c.setPosition(0);
        insertTable(*doc, c, t);
        for (const AccessIssue &i : checkAccessibility(*doc)) QVERIFY(i.kind != AccessIssue::MergedCells);
        // Two cells of the first row are made one.
        QTextCursor m(doc->story());
        m.setPosition(0);
        QTextBlock first = doc->story()->begin();
        m.setPosition(first.position());
        QTextBlock second = first.next();
        QVERIFY(second.isValid());
        m.setPosition(second.position(), QTextCursor::KeepAnchor);
        QVERIFY(canMergeCells(*doc, m));
        QVERIFY(mergeCells(*doc, m));
        int merged = 0;
        for (const AccessIssue &i : checkAccessibility(*doc)) merged += i.kind == AccessIssue::MergedCells;
        QCOMPARE(merged, 1);
    }

    // With JO_SHOT_DIR set to a folder, saves a picture of each dialog there (for looking at them); skipped otherwise.
    void picturesOfTheDialogs()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("pear tree")) + para(run("Apple pie")) + para(run("cherry")))), QString());
        w.view()->selectAll();
        auto shot = [&](const QString &command, const QString &name, const QString &file) {
            withDialog([&] { w.act(command)->trigger(); }, name, [&](QDialog *d) { d->grab().save(dir + QLatin1Char('/') + file); }, false);
        };
        shot(QStringLiteral("fmt.fontDialog"), QStringLiteral("fontDialog"), QStringLiteral("dialog-font.png"));
        shot(QStringLiteral("para.dialog"), QStringLiteral("paragraphDialog"), QStringLiteral("dialog-paragraph.png"));
        shot(QStringLiteral("para.sort"), QStringLiteral("sortDialog"), QStringLiteral("dialog-sort.png"));
        shot(QStringLiteral("review.wordCount"), QStringLiteral("wordCountDialog"), QStringLiteral("dialog-wordcount.png"));
        shot(QStringLiteral("review.restrictEditing"), QStringLiteral("restrictEditingDialog"), QStringLiteral("dialog-restrict.png"));
        shot(QStringLiteral("review.language"), QStringLiteral("languageDialog"), QStringLiteral("dialog-language.png"));
        shot(QStringLiteral("review.compare"), QStringLiteral("compareDialog"), QStringLiteral("dialog-compare.png"));
        QTextCursor cursor = w.view()->cursor();
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [&](QDialog *d) { d->grab().save(dir + QStringLiteral("/dialog-tabs.png")); });
        w.act(QStringLiteral("review.accessibility"))->trigger();
        w.grab().save(dir + QStringLiteral("/window-accessibility.png"));
    }

    // With JO_SHOT_DIR set: pictures of the Tabs box (with bar stops listed) and of a page with bar tab stops and scaled runs, for the person looking at the round's work; skipped otherwise.
    void picturesOfTheTabsBoxAndABarAndScaledLetters()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        const QByteArray bars = "<w:pPr><w:tabs><w:tab w:val=\"bar\" w:pos=\"2880\"/><w:tab w:val=\"bar\" w:pos=\"5760\"/></w:tabs></w:pPr>";
        w.setDocument(open(makeDocx(onePage("<w:p>" + bars + "<w:r><w:t>Name</w:t></w:r></w:p><w:p>" + bars + "<w:r><w:t xml:space=\"preserve\">Plain letters, then </w:t></w:r><w:r><w:rPr><w:w w:val=\"200\"/></w:rPr><w:t>wide</w:t></w:r>"
                                              "<w:r><w:t xml:space=\"preserve\"> and </w:t></w:r><w:r><w:rPr><w:w w:val=\"50\"/></w:rPr><w:t>narrow letters</w:t></w:r></w:p><w:p>" + bars + "<w:r><w:t>Third line</w:t></w:r></w:p>"), "<w:defaultTabStop w:val=\"360\"/>")), QString());
        QTextCursor cursor(w.document()->story());
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [&](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("tabType"))->setCurrentIndex(4);
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 2);
            shotOf(d, QStringLiteral("write-tabs-box-bars"));
        }, false);
        w.view()->pageImage(0, 1224).copy(0, 0, 1224, 400).save(qEnvironmentVariable("JO_SHOT_DIR") + QStringLiteral("/write-page-bars-and-scaled.png"));
    }

    // With JO_SHOT_DIR set: a picture of every dialog the commands of JW_GRAB_IDS (or a standard list) open, named after the command.
    void morePicturesOfTheDialogs()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("pear tree")) + para(run("Apple pie")) + para(run("cherry")))), QString());
        w.view()->selectAll();
        const QStringList ids = qEnvironmentVariable("JW_GRAB_IDS", QStringLiteral("edit.find,edit.replace,edit.goTo,insert.bookmark,insert.hyperlink,insert.field,insert.dateTime,layout.customMargins,layout.columns.more,layout.hyphenation.options,layout.lineNumbers.options,design.pageBorders,design.watermark.custom,refs.footnote,refs.crossReference,refs.insertCaption,refs.insertIndex,refs.markTocEntry,table.properties,table.sort,table.formula,mail.envelopes,mail.labels,insert.dropCap.options,zoom.dialog,fmt.charBorder,mail.wizard,insert.textFromFile")).split(QLatin1Char(','));
        for (const QString &id : ids) {
            QAction *a = w.act(id);
            if (!a || !a->isEnabled()) { qWarning("no enabled action %s", qPrintable(id)); continue; }
            bool grabbed = false;
            QTimer poll, watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&poll, &QTimer::timeout, [&] {
                QWidget *m = QApplication::activeModalWidget();
                if (!m) return;
                poll.stop();
                QTimer::singleShot(150, [&, m] {
                    m->grab().save(dir + QLatin1Char('/') + id + QStringLiteral(".png"));
                    grabbed = true;
                    if (auto *d = qobject_cast<QDialog *>(m)) d->reject(); else m->close();
                });
            });
            QObject::connect(&watchdog, &QTimer::timeout, [&] {
                if (QWidget *m = QApplication::activeModalWidget()) m->close();
            });
            poll.start(20);
            watchdog.start(8000);
            a->trigger();
            poll.stop();
            if (!grabbed) qWarning("no dialog for %s", qPrintable(id));
        }
    }

    void theFontBoxLeftAloneChangesNothing()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("plain words")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *) {});
        QVERIFY(!w.document()->canUndo());
    }

    void theFontBoxSetsCharacterSpacingPositionAndKerningAndTheFileKeepsThem()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("spaced out")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("spacingKind"))->setCurrentIndex(1);   // expanded
            d->findChild<QDoubleSpinBox *>(QStringLiteral("spacingBy"))->setValue(1.5);
            d->findChild<QComboBox *>(QStringLiteral("positionKind"))->setCurrentIndex(2);   // lowered
            d->findChild<QDoubleSpinBox *>(QStringLiteral("positionBy"))->setValue(3);
            d->findChild<QCheckBox *>(QStringLiteral("kerning"))->setChecked(true);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("kerningFrom"))->setValue(14);
        });
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("<w:spacing w:val=\"30\"/>") && out.contains("<w:position w:val=\"-6\"/>") && out.contains("<w:kern w:val=\"28\"/>"), out.constData());
        // The box reads them back, and leaving them alone changes nothing.
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("spacingKind"))->currentIndex(), 1);
            QCOMPARE(d->findChild<QDoubleSpinBox *>(QStringLiteral("spacingBy"))->value(), 1.5);
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("positionKind"))->currentIndex(), 2);
            QVERIFY(d->findChild<QCheckBox *>(QStringLiteral("kerning"))->isChecked());
        });
        QCOMPARE(part(w.document()->toDocx(), QStringLiteral("/word/document.xml")), out);   // (left alone: the file is as it was)
        // Normal again.
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            d->findChild<QComboBox *>(QStringLiteral("spacingKind"))->setCurrentIndex(0);
            d->findChild<QComboBox *>(QStringLiteral("positionKind"))->setCurrentIndex(0);
            d->findChild<QCheckBox *>(QStringLiteral("kerning"))->setChecked(false);
        });
        const QByteArray plain = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(!plain.contains("w:spacing w:val") && !plain.contains("w:position") && !plain.contains("w:kern"), plain.constData());
    }

    // The Advanced page of the Font box holds the OpenType choices: they are set for what is selected, written to the file, shown again, and left alone changing nothing.
    void theFontBoxAdvancedPageSetsOpenTypeChoicesAndTheFileKeepsThem()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("office 2026")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            auto *tabs = d->findChild<QTabWidget *>(QStringLiteral("fontTabs"));
            QVERIFY(tabs);
            QCOMPARE(tabs->tabText(1), QStringLiteral("Advanced"));
            tabs->setCurrentIndex(1);
            d->findChild<QComboBox *>(QStringLiteral("ligatures"))->setCurrentIndex(3);            // standard and contextual
            d->findChild<QComboBox *>(QStringLiteral("numberSpacing"))->setCurrentIndex(2);        // tabular
            d->findChild<QComboBox *>(QStringLiteral("numberForms"))->setCurrentIndex(2);          // old-style
            d->findChild<QComboBox *>(QStringLiteral("stylisticSet"))->setCurrentIndex(3);         // set 3
            d->findChild<QComboBox *>(QStringLiteral("contextualAlternates"))->setCurrentIndex(2); // off
            shotOf(d, QStringLiteral("write-font-advanced"));
        });
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("<w14:ligatures w14:val=\"standardContextual\"/>") && out.contains("<w14:numSpacing w14:val=\"tabular\"/>") && out.contains("<w14:numForm w14:val=\"oldStyle\"/>")
                     && out.contains("<w14:styleSet w14:id=\"3\" w14:val=\"1\"/>") && out.contains("<w14:cntxtAlts w14:val=\"0\"/>"), out.constData());
        // The box shows them again, and leaving them alone changes nothing.
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("ligatures"))->currentIndex(), 3);
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("numberSpacing"))->currentIndex(), 2);
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("numberForms"))->currentIndex(), 2);
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("stylisticSet"))->currentIndex(), 3);
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("contextualAlternates"))->currentIndex(), 2);
        });
        QCOMPARE(part(w.document()->toDocx(), QStringLiteral("/word/document.xml")), out);
        // Back to the font's own: nothing of them is left in the file.
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            for (const char *name : {"ligatures", "numberSpacing", "numberForms", "stylisticSet", "contextualAlternates"}) d->findChild<QComboBox *>(QString::fromLatin1(name))->setCurrentIndex(0);
        });
        QVERIFY(!part(w.document()->toDocx(), QStringLiteral("/word/document.xml")).contains("w14:"));
    }

    // Where the characters selected differ, a box of the Advanced page shows (mixed) and, left alone, leaves each as it was.
    void aMixedChoiceOnTheAdvancedPageIsLeftAlone()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        const QByteArray ns = " xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\"";
        w.setDocument(open(makeDocx("<w:p><w:r><w:rPr><w14:numForm" + ns + " w14:val=\"lining\"/></w:rPr><w:t>one </w:t></w:r><w:r><w:rPr><w14:numForm" + ns + " w14:val=\"oldStyle\"/></w:rPr><w:t>two</w:t></w:r></w:p>")), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            auto *forms = d->findChild<QComboBox *>(QStringLiteral("numberForms"));
            QCOMPARE(forms->currentText(), QStringLiteral("(mixed)"));
            d->findChild<QComboBox *>(QStringLiteral("numberSpacing"))->setCurrentIndex(1);   // (only this is set)
        });
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("w14:val=\"lining\"") && out.contains("w14:val=\"oldStyle\"") && out.contains("w14:val=\"proportional\""), out.constData());
    }

    void theTabsBoxSetsTabStopsWithTheirLeaders()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a\tb")))), QString());
        w.view()->selectAll();
        QTextCursor cursor = w.view()->cursor();
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [](QDialog *d) {
            auto *position = d->findChild<QDoubleSpinBox *>(QStringLiteral("tabPosition"));
            position->setValue(72.0);
            d->findChild<QComboBox *>(QStringLiteral("tabType"))->setCurrentIndex(1);
            d->findChild<QComboBox *>(QStringLiteral("tabLeader"))->setCurrentIndex(1);
            d->findChild<QPushButton *>(QStringLiteral("tabSet"))->click();
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 1);
        });
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("w:val=\"center\"") && out.contains("w:leader=\"dot\"") && out.contains("<w:tabs>"), out.constData());
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [](QDialog *d) {
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 1);
            d->findChild<QPushButton *>(QStringLiteral("tabClearAll"))->click();
        });
        QVERIFY(!part(w.document()->toDocx(), QStringLiteral("/word/document.xml")).contains("<w:tab w:val"));
    }

    // The first dark pixel of a page's first line, in points from its left edge, and the last (a page 612 points wide, drawn 816 pixels wide).
    static QPair<double, double> inkOf(PageView &view)
    {
        const QImage img = view.pageImage(0, 816);
        const double perPoint = 816 / 612.0;
        int first = -1, last = -1;
        for (int x = 0; x < img.width(); ++x)
            for (int y = int(72 * perPoint); y < int(92 * perPoint); ++y)
                if (qGray(img.pixel(x, y)) < 128) {
                    if (first < 0) first = x;
                    last = x;
                    break;
                }
        return {first < 0 ? -1.0 : first / perPoint, last < 0 ? -1.0 : last / perPoint};
    }

    static QByteArray onePage(const QByteArray &body)
    {
        return body + "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    }

    void theTabsBoxSetsTheDistanceOfTheDefaultTabStopsAndTheLayoutAndTheFileFollow()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        const QByteArray plain = "<w:p><w:r><w:t>HHHH</w:t></w:r></w:p>", tabbed = "<w:p><w:r><w:tab/><w:t>HHHH</w:t></w:r></w:p>";
        PageView ref;
        ref.resize(900, 700);
        auto base = open(makeDocx(onePage(plain), "<w:defaultTabStop w:val=\"720\"/>"));
        ref.setDocument(base.get());
        const double margin = inkOf(ref).first;
        QVERIFY(margin > 60 && margin < 90);
        w.setDocument(open(makeDocx(onePage(tabbed), "<w:defaultTabStop w:val=\"720\"/>")), QString());
        QVERIFY2(std::abs(inkOf(*w.view()).first - margin - 36) < 3, qPrintable(QString::number(inkOf(*w.view()).first - margin)));
        w.view()->selectAll();
        QTextCursor cursor = w.view()->cursor();
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [](QDialog *d) {
            auto *distance = d->findChild<QDoubleSpinBox *>(QStringLiteral("defaultTabStop"));
            QVERIFY(distance);
            QCOMPARE(distance->value(), 36.0);
            distance->setValue(18.0);
            shotOf(d, QStringLiteral("write-tabs-box"));
        });
        QCOMPARE(w.document()->defaultTabStop(), 360);
        QTRY_VERIFY2(std::abs(inkOf(*w.view()).first - margin - 18) < 3, qPrintable(QString::number(inkOf(*w.view()).first - margin)));
        QVERIFY2(part(w.document()->toDocx(), QStringLiteral("/word/settings.xml")).contains("<w:defaultTabStop w:val=\"360\"/>"), "settings.xml");
        QCOMPARE(open(w.document()->toDocx())->defaultTabStop(), 360);
        // One step of the history: undone, the stops are as they were.
        QTextCursor at(w.document()->story());
        w.document()->undo(&at);
        QCOMPARE(w.document()->defaultTabStop(), 720);
        // Left alone, the box changes nothing.
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [](QDialog *) {});
        QCOMPARE(w.document()->defaultTabStop(), 720);
    }

    // Scaled letters and a bar stop go to a PDF as the page shows them (the page is drawn the same way for the screen, PDF, and the printer).
    void scaledLettersAndBarStopsAreInThePdfAsOnThePage()
    {
        auto pdfInk = [](const QByteArray &body, int *barColumns = nullptr) {
            auto doc = open(makeDocx(onePage(body)));
            QBuffer buffer;
            buffer.open(QIODevice::WriteOnly);
            {
                QPdfWriter pdf(&buffer);
                if (!paintSheets(*doc, &pdf, {0}, 1)) return QPair<double, double>(-1, -1);
            }
            PdfDocument pages(buffer.data());
            if (!pages.isValid()) return QPair<double, double>(-1, -1);
            QImage img(816, 1056, QImage::Format_RGB32);
            img.fill(Qt::white);
            {
                QPainter on(&img);
                on.drawImage(0, 0, pages.render(0, QSize(816, 1056)));
            }
            const double perPoint = 816 / 612.0;
            int first = -1, last = -1;
            for (int x = 0; x < img.width(); ++x)
                for (int y = int(72 * perPoint); y < int(92 * perPoint); ++y)
                    if (qGray(img.pixel(x, y)) < 128) {
                        if (first < 0) first = x;
                        last = x;
                        break;
                    }
            if (barColumns) {
                *barColumns = 0;
                for (int x = int(136 * perPoint); x <= int(152 * perPoint); ++x) {
                    int run = 0, best = 0;
                    for (int y = int(72 * perPoint); y < int(120 * perPoint); ++y) {
                        run = qGray(img.pixel(x, y)) < 200 ? run + 1 : 0;
                        best = std::max(best, run);
                    }
                    *barColumns = std::max(*barColumns, best);
                }
            }
            return QPair<double, double>(first / perPoint, last / perPoint);
        };
        const QPair<double, double> plain = pdfInk("<w:p><w:r><w:t>HHHH</w:t></w:r></w:p>"), wide = pdfInk("<w:p><w:r><w:rPr><w:w w:val=\"200\"/></w:rPr><w:t>HHHH</w:t></w:r></w:p>");
        QVERIFY2(plain.first > 0 && wide.first > 0, qPrintable(QStringLiteral("%1 %2 %3 %4").arg(plain.first).arg(plain.second).arg(wide.first).arg(wide.second)));
        const double ratio = (wide.second - wide.first) / (plain.second - plain.first);
        QVERIFY2(ratio > 1.8 && ratio < 2.2, qPrintable(QString::number(ratio)));
        int bar = 0;
        pdfInk("<w:p><w:pPr><w:tabs><w:tab w:val=\"bar\" w:pos=\"1440\"/></w:tabs></w:pPr><w:r><w:t>ab</w:t></w:r></w:p>", &bar);
        QVERIFY2(bar >= 8, qPrintable(QString::number(bar)));
    }

    // A line of text stands on the baseline the layout gives it in the PDF and in the page picture alike: for each face and size, within 0.05 pt (the picture is drawn at 20 pixels to the point,
    // so that its own pixel grid is not what is measured; a viewer or a rasterizer that draws a PDF's letters on whole pixels is not ours to fix).
    void aLinesBaselineIsTheLayoutsInThePdfAndInThePagePicture()
    {
        const QStringList faces = {QStringLiteral("Times New Roman"), QStringLiteral("Arial")};
        const QList<int> sizes = {8, 11, 16, 24};
        QByteArray body;
        for (const QString &face : faces)
            for (int size : sizes)
                body += "<w:p><w:r><w:rPr><w:rFonts w:ascii=\"" + face.toUtf8() + "\" w:hAnsi=\"" + face.toUtf8() + "\"/><w:sz w:val=\"" + QByteArray::number(size * 2) + "\"/></w:rPr><w:t>HHHH</w:t></w:r></w:p>";
        auto doc = open(makeDocx(onePage(body)));
        // The layout's baselines, on the page (the text frame is at the margins).
        LayoutEnv env;
        env.wordLines = true;
        FrameSpec frame;
        frame.size = QSizeF(468, 648);
        frame.insets = QMarginsF(0, 0, 0, 0);
        StoryLayout layout;
        layout.build(doc->story(), {frame}, env);
        QVector<double> want;
        for (const auto &l : layout.lineInfo(0)) want << 72 + l.baseline;
        QCOMPARE(want.size(), faces.size() * sizes.size());
        // The PDF, as the program saves it: where each line's first letter stands.
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        {
            QPdfWriter pdf(&buffer);
            pdf.setResolution(1200);
            pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
            QVERIFY(paintSheets(*doc, &pdf, {0}, 1));
        }
        const QVector<QByteArray> contents = pdfcheck::pageContents(buffer.data());
        QCOMPARE(contents.size(), 1);
        const QString content = QString::fromLatin1(contents[0]);
        QVERIFY2(!content.contains(QLatin1String(" Do\n")) && !content.contains(QLatin1String("\nBI")), "text is drawn as letters, not as pictures");
        QVERIFY(buffer.data().count("/Type0") >= 2);
        static const QRegularExpression cm(QStringLiteral("([-\\d.]+) 0 0 ([-\\d.]+) ([-\\d.]+) ([-\\d.]+) cm"));
        static const QRegularExpression td(QStringLiteral("^([-\\d.]+) ([-\\d.]+) Td <"), QRegularExpression::MultilineOption);
        const auto page = cm.match(content);
        QVERIFY(page.hasMatch());
        const double toPoints = std::abs(page.captured(1).toDouble());
        QVector<double> inPdf;
        qsizetype at = 0;
        while (true) {
            const qsizetype bt = content.indexOf(QLatin1String("\nBT\n"), at);
            if (bt < 0) break;
            const qsizetype et = content.indexOf(QLatin1String("\nET"), bt);
            double scale = 1, top = 0;
            for (auto it = cm.globalMatch(content.left(bt)); it.hasNext();) {   // (the last transform before the text: its scale and its top)
                const auto m = it.next();
                if (m.capturedStart() > page.capturedStart()) {
                    scale = m.captured(1).toDouble();
                    top = m.captured(4).toDouble();
                }
            }
            const auto first = td.match(content.mid(bt, et - bt));
            QVERIFY(first.hasMatch());
            inPdf << (top - scale * first.captured(2).toDouble()) * toPoints;
            at = et;
        }
        QCOMPARE(inPdf.size(), want.size());
        for (int i = 0; i < want.size(); ++i) QVERIFY2(std::abs(inPdf[i] - want[i]) < 0.05, qPrintable(QStringLiteral("PDF line %1: %2, layout %3").arg(i).arg(inPdf[i]).arg(want[i])));
        // The page picture, as the scorer's tool draws it, 20 pixels to the point over the first 160 points: the bottom edge of each line of flat-footed letters.
        const int scale = 20, top = 72, rows = 160;
        const auto made = doc->pager().materialize(0);
        QVERIFY(made);
        QImage img(120 * scale, rows * scale, QImage::Format_Grayscale8);
        img.fill(255);
        {
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = made->doc.get();
            ctx.cache = &cache;
            ctx.pageNumber = made->number;
            ctx.pageCount = 1;
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::TextAntialiasing);
            p.scale(scale, scale);
            p.translate(-60, -top + 0.0);
            Renderer::paintPage(&p, ctx, 0);
        }
        QVector<double> inPicture;
        int y = 0;
        while (y < img.height()) {
            auto inked = [&](int row) {
                const uchar *line = img.constScanLine(row);
                int dark = 0;
                for (int x = 0; x < img.width(); ++x) dark += line[x] < 128;
                return dark > 3;
            };
            if (!inked(y)) { ++y; continue; }
            while (y < img.height() && inked(y)) ++y;
            inPicture << top + y / double(scale);
        }
        QCOMPARE(inPicture.size(), want.size());
        for (int i = 0; i < want.size(); ++i) QVERIFY2(std::abs(inPicture[i] - want[i]) < 0.05, qPrintable(QStringLiteral("picture line %1: %2, layout %3").arg(i).arg(inPicture[i]).arg(want[i])));
    }

    // The list of stops is in the unit of the position field (the person's measurement unit), not always points.
    void theTabsBoxListsItsStopsInThePersonsUnit()
    {
        const Unit was = Settings::get().unit();
        const auto restore = qScopeGuard([was] { Settings::get().setUnit(was); });
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("ab"), "<w:tabs><w:tab w:val=\"bar\" w:pos=\"2880\"/></w:tabs>"))), QString());
        QTextCursor cursor(w.document()->story());
        QString inches, points;
        Settings::get().setUnit(Unit::Inch);
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [&](QDialog *d) { inches = d->findChild<QListWidget *>(QStringLiteral("tabList"))->item(0)->text(); }, false);
        Settings::get().setUnit(Unit::Point);
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [&](QDialog *d) { points = d->findChild<QListWidget *>(QStringLiteral("tabList"))->item(0)->text(); }, false);
        QVERIFY2(inches.startsWith(QLatin1String("2\"")) && inches.contains(QLatin1String("bar")), qPrintable(inches));
        QVERIFY2(points.startsWith(QLatin1String("144")) && points != inches, qPrintable(points));
    }

    // The most bar stops a paragraph keeps is 64: setTabStopsOf drops the rest, and the Tabs box refuses a 65th and says so.
    void bar64StopsAreTheMostAndTheTabsBoxRefusesAnother()
    {
        QTextBlockFormat bf;
        QVector<TabStopEntry> many;
        for (int i = 0; i < 70; ++i) {
            TabStopEntry e;
            e.position = 10 + i * 5;
            e.bar = true;
            many.push_back(e);
        }
        setTabStopsOf(bf, many);
        QCOMPARE(int(tabStopsOf(bf).size()), 64);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("ab")))), QString());
        QTextCursor cursor(w.document()->story());
        many.resize(64);
        setTabStops(*w.document(), cursor, many);
        QCOMPARE(int(tabStopsOf(w.document()->story()->begin().blockFormat()).size()), 64);
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [](QDialog *d) {
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 64);
            QVERIFY(d->findChild<QLabel *>(QStringLiteral("tabNote"))->text().isEmpty());
            d->findChild<QDoubleSpinBox *>(QStringLiteral("tabPosition"))->setValue(500.0);
            auto *type = d->findChild<QComboBox *>(QStringLiteral("tabType"));
            type->setCurrentIndex(type->findText(QStringLiteral("Bar")));
            d->findChild<QPushButton *>(QStringLiteral("tabSet"))->click();
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 64);
            QVERIFY(!d->findChild<QLabel *>(QStringLiteral("tabNote"))->text().isEmpty());
        });
        QCOMPARE(int(tabStopsOf(w.document()->story()->begin().blockFormat()).size()), 64);
    }

    void theTabsBoxSetsBarStopsThatAreDrawnAsLinesAndKeptInTheFile()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(onePage("<w:p><w:r><w:t>ab</w:t></w:r></w:p><w:p><w:r><w:t>cd</w:t></w:r></w:p>"))), QString());
        // The longest run of dark pixels in a column, in the stretch of the first line at 144 points from the page's edge.
        auto barHeight = [&] {
            const QImage img = w.view()->pageImage(0, 816);
            const double perPoint = 816 / 612.0;
            int best = 0;
            for (int x = int(136 * perPoint); x <= int(152 * perPoint); ++x) {
                int run = 0;
                for (int y = int(72 * perPoint); y < int(120 * perPoint); ++y) {
                    run = qGray(img.pixel(x, y)) < 200 ? run + 1 : 0;
                    best = std::max(best, run);
                }
            }
            return best;
        };
        QVERIFY(barHeight() < 4);
        QTextCursor cursor(w.document()->story());
        cursor.setPosition(0);
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>(QStringLiteral("tabPosition"))->setValue(72.0);
            auto *type = d->findChild<QComboBox *>(QStringLiteral("tabType"));
            const int bar = type->findText(QStringLiteral("Bar"));
            QVERIFY(bar >= 0);
            type->setCurrentIndex(bar);
            d->findChild<QPushButton *>(QStringLiteral("tabSet"))->click();
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 1);
            QVERIFY(d->findChild<QListWidget *>(QStringLiteral("tabList"))->item(0)->text().contains(QLatin1String("bar")));
        });
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("<w:tab w:val=\"bar\" w:pos=\"1440\"/>"), out.constData());
        QCOMPARE(int(out.count("w:val=\"bar\"")), 1);   // (the first paragraph's alone)
        QTRY_VERIFY2(barHeight() >= 8, qPrintable(QString::number(barHeight())));
        const QVector<TabStopEntry> stops = tabStopsOf(open(w.document()->toDocx())->story()->begin().blockFormat());
        QCOMPARE(stops.size(), 1);
        QVERIFY(stops[0].bar);
        QCOMPARE(stops[0].position, 72.0);
        // The ruler shows the stops the text goes to, not the line.
        QVERIFY(w.ruler()->tabStops().isEmpty());
        // The stop is listed again and taken away by Clear.
        withDialog([&] { tabsDialog(&w, w.document(), &cursor); }, QStringLiteral("tabsDialog"), [](QDialog *d) {
            QCOMPARE(d->findChild<QListWidget *>(QStringLiteral("tabList"))->count(), 1);
            d->findChild<QPushButton *>(QStringLiteral("tabClearAll"))->click();
        });
        QVERIFY(!part(w.document()->toDocx(), QStringLiteral("/word/document.xml")).contains("w:val=\"bar\""));
        QTRY_VERIFY(barHeight() < 4);
    }

    void theFontBoxScalesCharactersAndTheLayoutAndTheFileFollow()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(onePage("<w:p><w:r><w:t>HHHH</w:t></w:r></w:p>"))), QString());
        const QPair<double, double> before = inkOf(*w.view());
        const double wideBefore = before.second - before.first;
        QVERIFY(wideBefore > 10);
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            auto *scaling = d->findChild<QSpinBox *>(QStringLiteral("scaling"));
            QVERIFY(scaling);
            QCOMPARE(scaling->value(), 100);
            QCOMPARE(scaling->maximum(), 600);
            QCOMPARE(scaling->minimum(), 1);
            scaling->setValue(200);
        });
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("<w:w w:val=\"200\"/>"), out.constData());
        QTRY_VERIFY(inkOf(*w.view()).second > 0);
        const QPair<double, double> after = inkOf(*w.view());
        const double ratio = (after.second - after.first) / wideBefore;
        QVERIFY2(ratio > 1.8 && ratio < 2.2, qPrintable(QString::number(ratio)));
        QCOMPARE(open(w.document()->toDocx())->story()->begin().begin().fragment().charFormat().fontStretch(), 200);
        // The box reads it back, and left alone changes nothing.
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) { QCOMPARE(d->findChild<QSpinBox *>(QStringLiteral("scaling"))->value(), 200); });
        QCOMPARE(part(w.document()->toDocx(), QStringLiteral("/word/document.xml")), out);
        // Back to 100: the element goes.
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) { d->findChild<QSpinBox *>(QStringLiteral("scaling"))->setValue(100); });
        QVERIFY(!part(w.document()->toDocx(), QStringLiteral("/word/document.xml")).contains("<w:w "));
    }

    void setAsDefaultGivesTheNormalStyleTheFontChosen()
    {
        QFile::remove(normalTemplatePath());
        setDefaultScopeStandIn([](const QString &) { return DefaultScope::ThisDocument; });
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("some words")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>(QStringLiteral("fontSize"))->setValue(15);
            d->findChild<QPushButton *>(QStringLiteral("setAsDefault"))->click();
        }, false);
        setDefaultScopeStandIn(nullptr);
        const QByteArray styles = part(w.document()->toDocx(), QStringLiteral("/word/styles.xml"));
        QVERIFY2(styles.contains("<w:sz w:val=\"30\"/>"), styles.constData());
        // (this document only: no template was made)
        QVERIFY(!QFile::exists(normalTemplatePath()));
    }

    // ---- Set as Default for all new documents: the Normal template
    void theNormalTemplateIsMadeOnFirstUseAndNewDocumentsStartFromIt()
    {
        QFile::remove(normalTemplatePath());
        QVERIFY(!QFile::exists(normalTemplatePath()));
        QCOMPARE(pageSetupOf(newBlankDocument()->sectionProps(0), false).left, 72.0);
        QVERIFY(changeNormalTemplate([](WriteDoc &d) {
            office::wml::SectionProps p = d.sectionProps(0);
            p.left = 720;   // (twentieths of a point: half an inch)
            d.setSectionProps(0, p);
        }));
        QVERIFY(QFile::exists(normalTemplatePath()));
        QCOMPARE(pageSetupOf(newBlankDocument()->sectionProps(0), false).left, 36.0);
        // A second change keeps the first.
        QVERIFY(changeNormalTemplate([](WriteDoc &d) {
            office::wml::SectionProps p = d.sectionProps(0);
            p.right = 1080;
            d.setSectionProps(0, p);
        }));
        const SectionSetup now = pageSetupOf(newBlankDocument()->sectionProps(0), false);
        QCOMPARE(now.left, 36.0);
        QCOMPARE(now.right, 54.0);
        QFile::remove(normalTemplatePath());
    }

    void aNewWindowStartsFromTheNormalTemplate()
    {
        QFile::remove(normalTemplatePath());
        QVERIFY(changeNormalTemplate([](WriteDoc &d) {
            office::wml::SectionProps p = d.sectionProps(0);
            p.top = 360;
            d.setSectionProps(0, p);
        }));
        WriteWindow w;
        QCOMPARE(pageSetupOf(w.document()->sectionProps(0), false).top, 18.0);
        QFile::remove(normalTemplatePath());
    }

    void fontSetAsDefaultForAllNewDocumentsWritesTheNormalTemplate()
    {
        QFile::remove(normalTemplatePath());
        QString asked;
        setDefaultScopeStandIn([&asked](const QString &what) {
            asked = what;
            return DefaultScope::AllNew;
        });
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("some words")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("fmt.fontDialog"))->trigger(); }, QStringLiteral("fontDialog"), [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>(QStringLiteral("fontSize"))->setValue(17);
            shotOf(d, QStringLiteral("write-font-dialog"));
            d->findChild<QPushButton *>(QStringLiteral("setAsDefault"))->click();
        }, false);
        setDefaultScopeStandIn(nullptr);
        QVERIFY(!asked.isEmpty());
        QVERIFY(QFile::exists(normalTemplatePath()));
        QVERIFY2(part(newBlankDocument()->toDocx(), QStringLiteral("/word/styles.xml")).contains("<w:sz w:val=\"34\"/>"), "the new document's Normal style is 17 pt");
        QFile::remove(normalTemplatePath());
    }

    void paragraphSetAsDefaultSetsTheNormalStyleSpacing()
    {
        QFile::remove(normalTemplatePath());
        setDefaultScopeStandIn([](const QString &) { return DefaultScope::AllNew; });
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a paragraph")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>(QStringLiteral("after"))->setValue(24);
            shotOf(d, QStringLiteral("write-paragraph-dialog"));
            d->findChild<QPushButton *>(QStringLiteral("setAsDefault"))->click();
        }, false);
        setDefaultScopeStandIn(nullptr);
        QVERIFY(QFile::exists(normalTemplatePath()));
        const QByteArray styles = part(newBlankDocument()->toDocx(), QStringLiteral("/word/styles.xml"));
        QVERIFY2(styles.contains("w:after=\"480\""), styles.constData());
        QFile::remove(normalTemplatePath());
    }

    void pageSetupSetAsDefaultForAllNewDocumentsWritesTheNormalTemplate()
    {
        QFile::remove(normalTemplatePath());
        setDefaultScopeStandIn([](const QString &) { return DefaultScope::AllNew; });
        auto doc = open(makeDocx(para(run("text"))));
        withDialog([&doc] { pageSetupDialog(nullptr, doc.get(), 0); }, QStringLiteral("pageSetupDialog"), [](QDialog *d) {
            d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->setValue(30);
            shotOf(d, QStringLiteral("write-page-setup-dialog"));
            d->findChild<QPushButton *>(QStringLiteral("setAsDefault"))->click();
        }, false);
        setDefaultScopeStandIn(nullptr);
        QVERIFY(QFile::exists(normalTemplatePath()));
        QCOMPARE(pageSetupOf(newBlankDocument()->sectionProps(0), false).left, 30.0);
        QCOMPARE(pageSetupOf(doc->sectionProps(0), false).left, 30.0);   // (and this document, as OK does)
        QFile::remove(normalTemplatePath());
    }

    // ---- the Normal template: what can go wrong with the file
    static void putTemplateFile(const QByteArray &bytes)
    {
        QFile f(normalTemplatePath());
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(bytes);
    }

    void aCorruptNormalTemplateFallsBackToTheProgramsOwnSettingsWithANote()
    {
        putTemplateFile("this is not a document");
        QCOMPARE(int(normalTemplateState()), int(NormalTemplateState::Unreadable));
        QString note;
        auto doc = newBlankDocument(&note);
        QVERIFY(doc);
        QVERIFY(note.contains(QStringLiteral("Normal template")));
        QCOMPARE(pageSetupOf(doc->sectionProps(0), false).left, 72.0);
        WriteWindow w;
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("Normal template")), qPrintable(w.statusBar()->currentMessage()));
        QFile::remove(normalTemplatePath());
    }

    void aNormalTemplateOverFiftyMegabytesIsNotUsed()
    {
        QFile::remove(normalTemplatePath());
        {
            QFile f(normalTemplatePath());
            QVERIFY(f.open(QIODevice::WriteOnly));
            QVERIFY(f.resize(kMaxNormalTemplateBytes + 1));
        }
        QCOMPARE(int(normalTemplateState()), int(NormalTemplateState::Unreadable));
        QString note;
        QVERIFY(newBlankDocument(&note));
        QVERIFY(!note.isEmpty());
        QFile::remove(normalTemplatePath());
    }

    void aNormalTemplateDeletedWhileTheProgramRunsFallsBackCleanly()
    {
        QFile::remove(normalTemplatePath());
        QVERIFY(changeNormalTemplate([](WriteDoc &d) {
            office::wml::SectionProps p = d.sectionProps(0);
            p.left = 720;
            d.setSectionProps(0, p);
        }));
        WriteWindow first;
        QCOMPARE(pageSetupOf(first.document()->sectionProps(0), false).left, 36.0);
        QVERIFY(QFile::remove(normalTemplatePath()));
        QString note;
        auto fresh = newBlankDocument(&note);
        QVERIFY(fresh && note.isEmpty());
        QCOMPARE(pageSetupOf(fresh->sectionProps(0), false).left, 72.0);
        WriteWindow second;
        QCOMPARE(pageSetupOf(second.document()->sectionProps(0), false).left, 72.0);
        QVERIFY(changeNormalTemplate([](WriteDoc &) {}));   // (made again)
        QVERIFY(QFile::exists(normalTemplatePath()));
        QFile::remove(normalTemplatePath());
    }

    void aReadOnlyNormalTemplateStartsDocumentsButIsNotChangedAndSaysWhy()
    {
        QFile::remove(normalTemplatePath());
        QVERIFY(changeNormalTemplate([](WriteDoc &d) {
            office::wml::SectionProps p = d.sectionProps(0);
            p.left = 720;
            d.setSectionProps(0, p);
        }));
        const QString folder = QFileInfo(normalTemplatePath()).absolutePath();
        const auto folderWas = QFile::permissions(folder);
        QFile::setPermissions(normalTemplatePath(), QFileDevice::ReadOwner);
        QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        struct Restore {
            QString folder;
            QFileDevice::Permissions was;
            ~Restore()
            {
                QFile::setPermissions(folder, was);
                QFile::setPermissions(normalTemplatePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
                QFile::remove(normalTemplatePath());
            }
        } restore{folder, folderWas};
        QCOMPARE(pageSetupOf(newBlankDocument()->sectionProps(0), false).left, 36.0);   // (it is still read)
        QString error;
        const bool changed = changeNormalTemplate([](WriteDoc &) {}, &error);
        if (changed) QSKIP("this account can write to a read-only folder");
        QVERIFY(!error.isEmpty());
        QString shown;
        setNormalTemplatePrompts(nullptr, [&shown](const QString &text) { shown = text; });
        QVERIFY(!setNormalTemplate(nullptr, [](WriteDoc &) {}));
        setNormalTemplatePrompts(nullptr, nullptr);
        QVERIFY2(shown.startsWith(QStringLiteral("couldn't save the default: ")), qPrintable(shown));
    }

    void aTemplateKeepsWhatItHoldsButStartsOverItsPropertiesCommentsAndChanges()
    {
        QFile::remove(normalTemplatePath());
        auto t = open(makeDocx(para(run("kept words")) + "<w:p><w:ins w:id=\"1\" w:author=\"A\" w:date=\"2026-01-01T00:00:00Z\"><w:r><w:t>tracked words</w:t></w:r></w:ins></w:p>"));
        QTextCursor c(t->story());
        c.setPosition(2);
        c.setPosition(4, QTextCursor::KeepAnchor);
        QVERIFY(addComment(*t, c, QStringLiteral("a note")) >= 0);
        office::PackageProps props;
        props.creator = QStringLiteral("Someone Else");
        props.title = QStringLiteral("Old title");
        props.created = QDateTime(QDate(2020, 1, 2), QTime(3, 4), Qt::UTC);
        t->setPackageProps(props);
        office::wml::SectionProps p = t->sectionProps(0);
        p.left = 720;
        t->setSectionProps(0, p);
        const QByteArray bytes = t->toDocx();
        QVERIFY(!bytes.isEmpty());
        // (the file does have them)
        auto raw = WriteDoc::fromDocx(bytes);
        QVERIFY(raw && !comments(*raw).isEmpty() && revisionCount(raw->story()) > 0 && raw->packageProps().creator == QStringLiteral("Someone Else"));
        putTemplateFile(bytes);
        auto fresh = newBlankDocument();
        QVERIFY(fresh);
        const QString text = fresh->story()->toPlainText();
        QVERIFY2(text.contains(QStringLiteral("kept words")) && text.contains(QStringLiteral("tracked words")), qPrintable(text));
        QCOMPARE(pageSetupOf(fresh->sectionProps(0), false).left, 36.0);
        QVERIFY(comments(*fresh).isEmpty());
        QCOMPARE(revisionCount(fresh->story()), 0);
        const office::PackageProps now = fresh->packageProps();
        QVERIFY(now.creator.isEmpty() && now.title.isEmpty() && !now.created.isValid());
        QVERIFY(!fresh->isModified());
        QFile::remove(normalTemplatePath());
    }

    // An unreadable template is not replaced unasked: the person is asked, and a No leaves it as it is.
    void anUnreadableNormalTemplateIsReplacedOnlyWhenThePersonSaysYes()
    {
        putTemplateFile("damaged");
        int asked = 0;
        setNormalTemplatePrompts([&asked] {
            ++asked;
            return false;
        }, nullptr);
        QVERIFY(!setNormalTemplate(nullptr, [](WriteDoc &) {}));
        QCOMPARE(asked, 1);
        QCOMPARE(int(normalTemplateState()), int(NormalTemplateState::Unreadable));
        setNormalTemplatePrompts([&asked] {
            ++asked;
            return true;
        }, nullptr);
        QVERIFY(setNormalTemplate(nullptr, [](WriteDoc &) {}));
        QCOMPARE(asked, 2);
        QCOMPARE(int(normalTemplateState()), int(NormalTemplateState::Usable));
        setNormalTemplatePrompts(nullptr, nullptr);
        QFile::remove(normalTemplatePath());
    }

    // Two windows changing the template at once do not lose an update: a change waits for the file's lock, and then starts from what the other left.
    void aChangeWaitsForTheLockAndKeepsTheOtherWindowsChange()
    {
        QFile::remove(normalTemplatePath());
        // The other window's change, made ready: a template with a top margin of its own.
        auto theirs = WriteDoc::blank();
        office::wml::SectionProps top = theirs->sectionProps(0);
        top.top = 360;
        theirs->setSectionProps(0, top);
        const QByteArray theirBytes = theirs->toDocx();
        QLockFile other(normalTemplatePath() + QStringLiteral(".lock"));
        QVERIFY(other.tryLock());
        jp::WorkThread finish([&other, theirBytes] {
            QThread::msleep(400);
            putTemplateFile(theirBytes);   // (the other window saves, then lets go of the lock)
            other.unlock();
        });
        QElapsedTimer waited;
        waited.start();
        const bool changed = changeNormalTemplate([](WriteDoc &d) {
            office::wml::SectionProps p = d.sectionProps(0);
            p.right = 1080;
            d.setSectionProps(0, p);
        });
        finish.join();
        QVERIFY(changed);
        QVERIFY2(waited.elapsed() >= 300, qPrintable(QString::number(waited.elapsed())));
        // (it read the file once the lock was let go: both changes are there)
        const SectionSetup now = pageSetupOf(newBlankDocument()->sectionProps(0), false);
        QCOMPARE(now.top, 18.0);
        QCOMPARE(now.right, 54.0);
        QFile::remove(normalTemplatePath());
    }

    // The workers of the three scenarios above (a template put and a lock let go from another thread) beside the main thread asking for the locale and changing it: the worker takes its
    // dates and numbers from the copy (jp::systemLocale), never from the system, and the file and the lock come out whole. The work is counted, not timed: 200 rounds, and in each round
    // both sides run at once (neither starts round n+1 before the other has finished round n), so every state the main thread's change passes through meets a worker read, 200 times; a
    // copy changed in two steps shows as one odd text in the first of them, and the copy is a pointer swap under one lock, so 200 meetings are far more than it can need. The
    // sides wait for each other on semaphores, not by spinning: on a machine with no free core a round costs one change of thread, never a spent time slice (Nov 26: the spinning
    // version took 144 s here with one core shared, and over the test program's five minutes on the Windows build machine). The lock file syncs the disk each time it is taken, so it is
    // taken in 4 of the rounds, never every one.
    void aWorkerBesideTheMainThreadsLocaleChangesKeepsTheTemplateAndTheLock()
    {
        QFile::remove(normalTemplatePath());
        auto blank = WriteDoc::blank();
        const QByteArray bytes = blank->toDocx();
        const QLocale english(QLocale::English, QLocale::UnitedStates), german(QLocale::German, QLocale::Germany);
        const QLocale before;
        QLocale::setDefault(english);
        jp::captureSystemLocale();
        const QString inEnglish = jp::systemLocale().toString(QDate(2026, 11, 20), QLocale::LongFormat) + jp::systemLocale().toString(1234567);
        QLocale::setDefault(german);
        jp::captureSystemLocale();
        const QString inGerman = jp::systemLocale().toString(QDate(2026, 11, 20), QLocale::LongFormat) + jp::systemLocale().toString(1234567);
        QVERIFY(inEnglish != inGerman);
        constexpr int kRounds = 200, kLockEvery = 50;
        QSemaphore workerDone, mainDone;   // (a round's end, told to the other side)
        std::atomic<int> workerRounds{0}, mainRounds{0}, odd{0}, locked{0};
        {
            jp::WorkThread worker([&] {
                for (int i = 0; i < kRounds; ++i) {
                    if (i % kLockEvery == 0) {
                        QLockFile lock(normalTemplatePath() + QStringLiteral(".lock"));
                        if (lock.tryLock(1000)) {
                            QFile f(normalTemplatePath());
                            if (f.open(QIODevice::WriteOnly)) f.write(bytes);
                            f.close();
                            lock.unlock();
                            ++locked;
                        }
                    }
                    const jp::SystemLocale person = jp::systemLocale();
                    const QString text = person.toString(QDate(2026, 11, 20), QLocale::LongFormat) + person.toString(1234567);
                    if (text != inEnglish && text != inGerman) ++odd;
                    ++workerRounds;
                    workerDone.release();
                    mainDone.acquire();
                }
                workerDone.release(kRounds + 1);   // (never leaves the other side waiting)
            });
            for (int i = 0; i < kRounds; ++i) {
                QLocale::setDefault(i % 2 ? german : english);
                jp::captureSystemLocale();
                jp::systemLocale();
                ++mainRounds;
                mainDone.release();
                workerDone.acquire();
            }
            mainDone.release(kRounds + 1);
        }
        QLocale::setDefault(before);
        jp::captureSystemLocale();
        QCOMPARE(workerRounds.load(), kRounds);
        QCOMPARE(mainRounds.load(), kRounds);
        QCOMPARE(odd.load(), 0);
        QVERIFY2(locked.load() >= 2, qPrintable(QString::number(locked.load())));
        QCOMPARE(normalTemplateState(), NormalTemplateState::Usable);
        QFile::remove(normalTemplatePath());
    }

    // Set as Default for all new documents carries Book fold too (and the mirrored margins it brings).
    void pageSetupSetAsDefaultCarriesBookFold()
    {
        QFile::remove(normalTemplatePath());
        setDefaultScopeStandIn([](const QString &) { return DefaultScope::AllNew; });
        auto doc = open(makeDocx(para(run("text"))));
        withDialog([&doc] { pageSetupDialog(nullptr, doc.get(), 0); }, QStringLiteral("pageSetupDialog"), [](QDialog *d) {
            auto *multiple = d->findChild<QComboBox *>(QStringLiteral("multiplePages"));
            multiple->setCurrentIndex(multiple->findData(true));
            d->findChild<QComboBox *>(QStringLiteral("sheetsPerBooklet"))->setCurrentIndex(d->findChild<QComboBox *>(QStringLiteral("sheetsPerBooklet"))->findData(8));
            d->findChild<QPushButton *>(QStringLiteral("setAsDefault"))->click();
        }, false);
        setDefaultScopeStandIn(nullptr);
        auto fresh = newBlankDocument();
        QVERIFY(fresh->bookFold());
        QCOMPARE(fresh->bookFoldSheets(), 8);
        QVERIFY(fresh->mirrorMargins());
        QFile::remove(normalTemplatePath());
    }

    // Page Setup's Paper source: the two boxes list the standard trays and the document's own choice, always (a tray this printer lacks is named so), a printer's missing trays are turned
    // off, a system that can't send a tray says so, and OK changes the section's trays in one step that undoes.
    void pageSetupPaperSourceListsTheStandardTraysAndTheDocumentsOwn()
    {
        setPrinterTraysStandIn([](const QString &) { return std::optional<QList<int>>(QList<int>{1, 2, 7}); });
        setTrayReachStandIn([] { return TrayReach::None; });
        const auto guard = qScopeGuard([] {
            setPrinterTraysStandIn(nullptr);
            setTrayReachStandIn(nullptr);
        });
        auto doc = open(makeDocx(para(run("text"))));
        {
            office::wml::SectionProps p = doc->sectionProps(0);
            office::wml::setPaperSource(&p, true, 3);
            office::wml::setPaperSource(&p, false, 7777);
            doc->setSectionProps(0, p);
        }
        const QByteArray original = doc->toDocx();
        // Untouched, OK changes nothing.
        withDialog([&doc] { QVERIFY(!pageSetupDialog(nullptr, doc.get(), 0)); }, QStringLiteral("pageSetupDialog"), [](QDialog *) {});
        QCOMPARE(doc->toDocx(), original);
        withDialog([&doc] { pageSetupDialog(nullptr, doc.get(), 0); }, QStringLiteral("pageSetupDialog"), [](QDialog *d) {
            auto *first = d->findChild<QComboBox *>(QStringLiteral("firstPageTray")), *other = d->findChild<QComboBox *>(QStringLiteral("otherPagesTray"));
            QVERIFY(first && other);
            QVERIFY(first->focusPolicy() & Qt::TabFocus);
            QVERIFY(other->focusPolicy() & Qt::TabFocus);
            QVERIFY(!first->accessibleName().isEmpty() && !other->accessibleName().isEmpty());
            QCOMPARE(first->itemText(0), QStringLiteral("Default tray"));
            QCOMPARE(first->count(), 1 + 13);
            QCOMPARE(first->currentData().toInt(), 3);
            QCOMPARE(first->currentText(), QStringLiteral("Middle tray (not on this printer)"));
            QCOMPARE(other->count(), 1 + 13 + 1);   // (the standard ones, and the document's own)
            QCOMPARE(other->currentText(), QStringLiteral("Tray 7777 (not on this printer)"));
            auto enabled = [](QComboBox *box, int code) { return box->model()->flags(box->model()->index(box->findData(code), 0)) & Qt::ItemIsEnabled; };
            QVERIFY(enabled(first, 1) && enabled(first, 2) && enabled(first, 7));
            QVERIFY(!enabled(first, 4) && !enabled(first, 15));
            QVERIFY(enabled(first, 3));   // (the document's own choice stays choosable)
            // the system can't send a tray: the box says so
            auto *hint = d->findChild<QLabel *>(QStringLiteral("trayHint"));
            QVERIFY(hint && !hint->text().isEmpty());
            first->setCurrentIndex(first->findData(1));
            other->setCurrentIndex(0);
        });
        QCOMPARE(doc->flow().section(0).firstPageTray, std::optional<int>(1));
        QVERIFY(!doc->flow().section(0).otherPageTray);
        doc->undo();   // (one step)
        QCOMPARE(doc->toDocx(), original);
        // A system that can choose a tray for each page says nothing, and a printer that can't list its trays turns nothing off.
        setTrayReachStandIn([] { return TrayReach::PerPage; });
        setPrinterTraysStandIn([](const QString &) { return std::optional<QList<int>>(); });
        withDialog([&doc] { pageSetupDialog(nullptr, doc.get(), 0); }, QStringLiteral("pageSetupDialog"), [](QDialog *d) {
            QVERIFY(!d->findChild<QLabel *>(QStringLiteral("trayHint")));
            auto *first = d->findChild<QComboBox *>(QStringLiteral("firstPageTray"));
            QCOMPARE(first->count(), 1 + 13);
            QCOMPARE(first->currentText(), QStringLiteral("Middle tray"));
            for (int i = 0; i < first->count(); ++i) QVERIFY(first->model()->flags(first->model()->index(i, 0)) & Qt::ItemIsEnabled);
        }, false);
    }

    // A picture of Page Setup's Paper tab with the Paper source boxes (JO_SHOT_DIR names the folder; nothing is made without it).
    void shotPageSetupPaperSource()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        initCore();
        applyUiTheme(1);
        setPrinterTraysStandIn([](const QString &) { return std::optional<QList<int>>(QList<int>{1, 2, 3, 4, 7}); });
        setTrayReachStandIn([] { return TrayReach::None; });
        const auto guard = qScopeGuard([] {
            setPrinterTraysStandIn(nullptr);
            setTrayReachStandIn(nullptr);
        });
        auto doc = open(makeDocx(para(run("text"))));
        office::wml::SectionProps p = doc->sectionProps(0);
        office::wml::setPaperSource(&p, true, 2);
        office::wml::setPaperSource(&p, false, 7777);
        doc->setSectionProps(0, p);
        QDir().mkpath(dir);
        withDialog([&doc] { pageSetupDialog(nullptr, doc.get(), 0); }, QStringLiteral("pageSetupDialog"), [&dir](QDialog *d) {
            d->findChild<QTabWidget *>()->setCurrentIndex(1);
            d->resize(d->sizeHint());
            QVERIFY(d->grab().save(dir + QStringLiteral("/write-page-setup-paper-source.png")));
        }, false);
    }

    // Save is the page every app shares: the default format, the recovery interval, and the default folder.
    void optionsSaveIsTheSharedPage()
    {
        WriteWindow w;
        bool all = false;
        QStringList kinds;
        QTimer::singleShot(0, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            auto *box = d->findChild<QComboBox *>(QStringLiteral("defaultFormat"));
            all = box && d->findChild<QSpinBox *>(QStringLiteral("autoRecoverMinutes")) && d->findChild<QLineEdit *>(QStringLiteral("defaultFolder"));
            if (all)
                for (int i = 0; i < box->count(); ++i) kinds << box->itemData(i).toString();
            if (auto *tabs = d->findChild<QTabWidget *>()) {
                for (int i = 0; i < tabs->count(); ++i)
                    if (tabs->tabText(i) == QLatin1String("Save")) tabs->setCurrentIndex(i);
            }
            shotOf(d, QStringLiteral("write-options-save"));
            d->reject();
        });
        w.act(QStringLiteral("file.options"))->trigger();
        QVERIFY(all);
        QCOMPARE(kinds, (QStringList{QStringLiteral("docx"), QStringLiteral("odt")}));
    }

    void pageSetupOffersBookFoldWithSheetsPerBooklet()
    {
        auto doc = open(makeDocx(para(run("text"))));
        QVERIFY(!doc->bookFold());
        withDialog([&doc] { pageSetupDialog(nullptr, doc.get(), 0); }, QStringLiteral("pageSetupDialog"), [](QDialog *d) {
            auto *multiple = d->findChild<QComboBox *>(QStringLiteral("multiplePages"));
            auto *sheets = d->findChild<QComboBox *>(QStringLiteral("sheetsPerBooklet"));
            QVERIFY(multiple && sheets);
            QVERIFY(!sheets->isEnabled());
            QCOMPARE(sheets->itemText(0), QStringLiteral("All"));
            QCOMPARE(sheets->count(), 11);   // All, then 4 to 40 in fours
            QCOMPARE(sheets->itemData(1).toInt(), 4);
            QCOMPARE(sheets->itemData(10).toInt(), 40);
            multiple->setCurrentIndex(multiple->findText(QStringLiteral("Book fold")));
            QVERIFY(sheets->isEnabled());
            sheets->setCurrentIndex(sheets->findData(8));
            shotOf(d, QStringLiteral("write-page-setup-book-fold"));
        });
        QVERIFY(doc->bookFold());
        QCOMPARE(doc->bookFoldSheets(), 8);
        // Back to normal.
        withDialog([&doc] { pageSetupDialog(nullptr, doc.get(), 0); }, QStringLiteral("pageSetupDialog"), [](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("sheetsPerBooklet"))->currentData().toInt(), 8);
            d->findChild<QComboBox *>(QStringLiteral("multiplePages"))->setCurrentIndex(0);
        });
        QVERIFY(!doc->bookFold());
    }

    void theParagraphBoxSetsLineAndPageBreakChoicesAndTheOutlineLevel()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a paragraph")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("keepWithNext"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("keepLinesTogether"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("pageBreakBefore"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("dontHyphenate"))->setChecked(true);
            d->findChild<QComboBox *>(QStringLiteral("outlineLevel"))->setCurrentIndex(2);   // level 2
        });
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        for (const char *tag : {"<w:keepNext/>", "<w:keepLines/>", "<w:pageBreakBefore/>", "<w:suppressAutoHyphens/>", "<w:outlineLvl w:val=\"1\"/>"}) QVERIFY2(out.contains(tag), tag);
        // Back off.
        withDialog([&w] { w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [](QDialog *d) {
            QVERIFY(d->findChild<QCheckBox *>(QStringLiteral("keepWithNext"))->isChecked());
            d->findChild<QCheckBox *>(QStringLiteral("keepWithNext"))->setChecked(false);
            d->findChild<QCheckBox *>(QStringLiteral("pageBreakBefore"))->setChecked(false);
            d->findChild<QComboBox *>(QStringLiteral("outlineLevel"))->setCurrentIndex(0);
        });
        const QByteArray back = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(!back.contains("<w:keepNext/>") && !back.contains("<w:pageBreakBefore/>") && !back.contains("outlineLvl"), back.constData());
        QVERIFY(back.contains("<w:keepLines/>"));
    }

    void theParagraphBoxSuppressesLineNumbersAndKeepsItInTheFile()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a paragraph")))), QString());
        w.view()->selectAll();
        withDialog([&w] { w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [](QDialog *d) {
            QVERIFY(!d->findChild<QCheckBox *>(QStringLiteral("suppressLineNumbers"))->isChecked());
            d->findChild<QCheckBox *>(QStringLiteral("suppressLineNumbers"))->setChecked(true);
        });
        QVERIFY(w.document()->story()->begin().blockFormat().boolProperty(flow::fp::SuppressLineNumbers));
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(out.contains("<w:suppressLineNumbers/>"), out.constData());
        auto again = open(w.document()->toDocx());
        QVERIFY(again->story()->begin().blockFormat().boolProperty(flow::fp::SuppressLineNumbers));
        // Back off: the paragraph says so itself (its style might say otherwise).
        withDialog([&w] { w.act(QStringLiteral("para.dialog"))->trigger(); }, QStringLiteral("paragraphDialog"), [](QDialog *d) {
            QVERIFY(d->findChild<QCheckBox *>(QStringLiteral("suppressLineNumbers"))->isChecked());
            d->findChild<QCheckBox *>(QStringLiteral("suppressLineNumbers"))->setChecked(false);
        });
        QVERIFY(!w.document()->story()->begin().blockFormat().boolProperty(flow::fp::SuppressLineNumbers));
        const QByteArray back = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY2(back.contains("<w:suppressLineNumbers w:val=\"0\"/>"), back.constData());
        QVERIFY(!open(w.document()->toDocx())->story()->begin().blockFormat().boolProperty(flow::fp::SuppressLineNumbers));
    }

    void hiddenTextShowsWhileTheFormattingMarksAreOnAndSavesTheSame()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        const QByteArray secret = QByteArray("secret words ").repeated(60);
        w.setDocument(open(makeDocx(para(run("shown ") + run(secret, "<w:vanish/>") + run("end")))), QString());
        const QByteArray before = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QCOMPARE(w.document()->pager().lines(0).size(), 1);
        w.act(QStringLiteral("view.marks"))->trigger();
        QVERIFY(w.view()->showMarks());
        QVERIFY2(w.document()->pager().lines(0).size() > 3, "hidden text is not shown with the marks on");
        QCOMPARE(part(w.document()->toDocx(), QStringLiteral("/word/document.xml")), before);
        w.act(QStringLiteral("view.marks"))->trigger();
        QVERIFY(!w.view()->showMarks());
        QCOMPARE(w.document()->pager().lines(0).size(), 1);
    }

    void theStylesListCanBeSortedByNameTypeBaseOrRecommendation()
    {
        auto doc = open(makeDocx(para(run("text"))));
        const auto names = [](const QVector<ListedStyle> &list) {
            QStringList out;
            for (const ListedStyle &e : list) out << e.name;
            return out;
        };
        const QVector<ListedStyle> alpha = listStyles(*doc, StyleFilter::Recommended, QString(), StyleSort::Alphabetical);
        QVERIFY(alpha.size() > 3);
        for (int i = 1; i < alpha.size(); ++i) QVERIFY2(QString::compare(alpha[i - 1].name, alpha[i].name, Qt::CaseInsensitive) <= 0, qPrintable(alpha[i].name));
        QVERIFY(names(alpha) != names(listStyles(*doc, StyleFilter::Recommended)));
        const QVector<ListedStyle> byType = listStyles(*doc, StyleFilter::All, QString(), StyleSort::ByType);
        bool sawCharacter = false;
        for (const ListedStyle &e : byType) {
            if (e.character) sawCharacter = true;
            else QVERIFY2(!sawCharacter, qPrintable(e.name));
        }
        QVERIFY(sawCharacter);
        const QVector<ListedStyle> byBase = listStyles(*doc, StyleFilter::All, QString(), StyleSort::BasedOn);
        for (int i = 1; i < byBase.size(); ++i) QVERIFY2(QString::compare(byBase[i - 1].basedOn, byBase[i].basedOn, Qt::CaseInsensitive) <= 0, qPrintable(byBase[i].name));
        QVERIFY(!byBase.last().basedOn.isEmpty());
        const QVector<ListedStyle> rec = listStyles(*doc, StyleFilter::All, QString(), StyleSort::AsRecommended);
        QCOMPARE(rec.first().id, doc->defaultParagraphStyle());
        QCOMPARE(names(listStyles(*doc, StyleFilter::All, QString(), StyleSort::Default)), names(listStyles(*doc, StyleFilter::All)));
    }

    void theFontBoxListsTheFontsChosenLastAboveAllFonts()
    {
        jp::Settings::get().setValue(QStringLiteral("fonts/recent"), QStringList());
        const QStringList families = jp::visibleFontFamilies();
        QVERIFY(families.size() >= 2);
        const QString first = families.at(0), second = families.at(1);
        auto texts = [](const jp::FontCombo &c) {
            QStringList out;
            for (int i = 0; i < c.count(); ++i) out << c.itemText(i);
            return out;
        };
        jp::FontCombo box;
        QVERIFY(!texts(box).contains(QStringLiteral("Recently Used")));
        box.lineEdit()->setText(first);
        QTest::keyClick(box.lineEdit(), Qt::Key_Return);
        box.lineEdit()->setText(second);
        QTest::keyClick(box.lineEdit(), Qt::Key_Return);
        box.lineEdit()->setText(QStringLiteral("+Heading"));
        QTest::keyClick(box.lineEdit(), Qt::Key_Return);
        jp::FontCombo later;
        later.showPopup();
        shot(later.view()->window(), QStringLiteral("font-list-recent.png"));
        later.hidePopup();
        for (const jp::FontCombo *c : {&box, &later}) {
            const QStringList t = texts(*c);
            const int at = int(t.indexOf(QStringLiteral("Recently Used")));
            QVERIFY(at > 0);
            QCOMPARE(t.at(at + 1), second);
            QCOMPARE(t.at(at + 2), first);
            QCOMPARE(t.at(at + 3), QStringLiteral("All Fonts"));
        }
        jp::Settings::get().setValue(QStringLiteral("fonts/recent"), QStringList());
    }

    void smartCutTakesOneSpaceWithTheWordsAndSmartPasteAddsOneWhereWordsWouldRunTogether()
    {
        auto doc = open(makeDocx(para(run("one two three, four"))));
        auto text = [&] { return doc->story()->toPlainText(); };
        auto select = [&](int from, int to) {
            QTextCursor c(doc->story());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            return c;
        };
        // Cut "two": the two spaces round it become one, and one Undo puts it all back.
        const quint64 serial = doc->nextStepSerial();
        QTextCursor c = select(4, 7);
        smartRemoveSelection(*doc, c);
        QCOMPARE(text(), QStringLiteral("one three, four"));
        QCOMPARE(c.position(), 4);
        QVERIFY(doc->undo());
        QCOMPARE(text(), QStringLiteral("one two three, four"));
        QVERIFY(doc->nextStepSerial() > serial);
        // Cut "three": a space before the comma goes.
        c = select(8, 13);
        smartRemoveSelection(*doc, c);
        QCOMPARE(text(), QStringLiteral("one two, four"));
        QVERIFY(doc->undo());
        // Part of a word is cut as it is.
        c = select(5, 7);
        smartRemoveSelection(*doc, c);
        QCOMPARE(text(), QStringLiteral("one t three, four"));
        QVERIFY(doc->undo());
        // Paste between words that touch: spaces are added; in the middle of a word, none.
        auto paste = [&](int at, const QString &words) {
            QTextCursor p(doc->story());
            p.setPosition(at);
            smartPaste(*doc, p, [&] { insertText(*doc, p, words); });
            return p.position();
        };
        auto bare = open(makeDocx(para(run("abcd"))));
        doc = std::move(bare);
        QCOMPARE(paste(2, QStringLiteral("xy")), 4);
        QCOMPARE(text(), QStringLiteral("abxycd"));
        QVERIFY(doc->undo());
        doc = open(makeDocx(para(run("ab, cd"))));
        QCOMPARE(paste(2, QStringLiteral("word")), 7);
        QCOMPARE(text(), QStringLiteral("ab word, cd"));
        QVERIFY(doc->undo());
        doc = open(makeDocx(para(run("end"))));
        QCOMPARE(paste(3, QStringLiteral("next")), 8);
        QCOMPARE(text(), QStringLiteral("end next"));
        QVERIFY(doc->undo());
        QCOMPARE(text(), QStringLiteral("end"));
        doc = open(makeDocx(para(run("go on"))));
        QCOMPARE(paste(2, QStringLiteral("it")), 5);
        QCOMPARE(text(), QStringLiteral("go it on"));
        // Words between spaces are pasted as they are, and a paste that touches the word after it gets a space after.
        doc = open(makeDocx(para(run("go  on"))));
        QCOMPARE(paste(3, QStringLiteral("it")), 5);
        QCOMPARE(text(), QStringLiteral("go it on"));
    }

    void cuttingAndPastingInTheWindowKeepsTheSpacesRightUnlessSmartCutAndPasteIsOff()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("one two three")))), QString());
        auto select = [&](int from, int to) {
            QTextCursor c(w.document()->story());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
        };
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), true);
        select(4, 7);
        w.view()->cut();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("one three"));
        QTextCursor end(w.document()->story());
        end.setPosition(3);
        w.view()->setCursor(end);
        w.view()->paste();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("one two three"));
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), false);
        select(4, 7);
        w.view()->cut();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("one  three"));
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), true);
    }

    void aPasteOffersOptionsUntilTheNextEditAndTheChoiceRedoesThePaste()
    {
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), true);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("plain ") + run("bold", "<w:b/>") + run(" end")))), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(6);
        c.setPosition(10, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.view()->copy();
        QVERIFY(!w.view()->pasteOptionsAvailable());
        c.movePosition(QTextCursor::End);
        w.view()->setCursor(c);
        w.view()->paste();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain bold end bold"));
        QVERIFY(w.view()->pasteOptionsAvailable());
        auto *button = w.view()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton"));
        QVERIFY(button);
        QTRY_VERIFY(button->isVisible());
        shot(&w, QStringLiteral("paste-options.png"));
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            d->findChild<QListWidget *>(QStringLiteral("goToKinds"))->setCurrentRow(8);   // Table
            shot(d, QStringLiteral("go-to.png"));
        }, false);
        auto lastIsBold = [&] { return charFormatAtEnd(w).fontWeight() >= QFont::DemiBold; };
        QVERIFY(lastIsBold());
        QVERIFY(w.view()->changeLastPaste(PageView::PasteKind::TextOnly));
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain bold end bold"));
        QVERIFY(!lastIsBold());
        QVERIFY(w.view()->pasteOptionsAvailable());
        QVERIFY(w.view()->changeLastPaste(PageView::PasteKind::Keep));
        QVERIFY(lastIsBold());
        // One Undo takes the paste back whatever it was changed to.
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain bold end"));
        // Typing, or moving the caret, ends the offer.
        w.view()->paste();
        QVERIFY(w.view()->pasteOptionsAvailable());
        w.view()->insertText(QStringLiteral("x"));
        QVERIFY(!w.view()->pasteOptionsAvailable());
        QVERIFY(!w.view()->changeLastPaste(PageView::PasteKind::TextOnly));
        QTRY_VERIFY(!button->isVisible());
    }

    // A window with two numbered lists (A1, A2 and B1, B2, with plain paragraphs between) and the two B items, with their paragraph marks, copied; the caret is in the empty paragraph after A2.
    void windowWithTwoLists(WriteWindow &w)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("A1")) + para(run("A2")) + para(QByteArray()) + para(run("gap")) + para(run("B1")) + para(run("B2")) + para(run("tail")))), QString());
        QTextDocument *s = w.document()->story();
        auto range = [&](int a, int b) {
            QTextCursor c(s);
            c.setPosition(s->findBlockByNumber(a).position());
            c.setPosition(s->findBlockByNumber(b).position(), QTextCursor::KeepAnchor);
            return c;
        };
        for (const auto &pair : {std::pair<int, int>(0, 1), std::pair<int, int>(4, 5)}) {
            QTextCursor c = range(pair.first, pair.second);
            c.setPosition(s->findBlockByNumber(pair.second).position() + 1, QTextCursor::KeepAnchor);
            toggleList(*w.document(), c, true);
        }
        w.view()->setCursor(range(4, 6));
        w.view()->copy();
        w.view()->setCursor(range(2, 2));
    }

    // The numbers the list items of the blocks `first` on show (the first number of the list, and the item's place in it).
    static QVector<int> listNumbers(WriteWindow &w, int first, int count)
    {
        QVector<int> out;
        const QTextDocument *s = w.document()->story();
        for (int i = first; i < first + count; ++i) {
            const QTextBlock b = s->findBlockByNumber(i);
            out << (b.textList() ? b.textList()->itemNumber(b) + b.textList()->format().start() : 0);
        }
        return out;
    }

    // A window with the list A1, A2, A3, a gap, and the list B1, B2; the two B items, with their paragraph marks, are copied; the caret is at the start of A2.
    void windowWithAListToPasteInto(WriteWindow &w)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("A1")) + para(run("A2")) + para(run("A3")) + para(QByteArray()) + para(run("B1")) + para(run("B2")) + para(run("tail")))), QString());
        QTextDocument *s = w.document()->story();
        auto range = [&](int a, int b) {
            QTextCursor c(s);
            c.setPosition(s->findBlockByNumber(a).position());
            c.setPosition(s->findBlockByNumber(b).position(), QTextCursor::KeepAnchor);
            return c;
        };
        for (const auto &pair : {std::pair<int, int>(0, 2), std::pair<int, int>(4, 5)}) {
            QTextCursor c = range(pair.first, pair.second);
            c.setPosition(s->findBlockByNumber(pair.second).position() + 1, QTextCursor::KeepAnchor);
            toggleList(*w.document(), c, true);
        }
        w.view()->setCursor(range(4, 6));
        w.view()->copy();
        w.view()->setCursor(range(1, 1));
    }

    void continuedListItemsJoinTheListSoTheNumbersFollowEveryLaterEdit()
    {
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), true);
        // Continue: the items go in the list beside them: one list, numbered 1 to 5 with no number twice, and a later edit renumbers.
        {
            WriteWindow w;
            windowWithAListToPasteInto(w);
            w.act(QStringLiteral("edit.pasteListContinue"))->trigger();
            QCOMPARE(w.document()->story()->toPlainText().left(15), QStringLiteral("A1\n\nB1\nB2\nA2\nA3"));   // (the paragraph pasted into stays, a list item of its own)
            QCOMPARE(listNumbers(w, 0, 6), (QVector<int>{1, 2, 3, 4, 5, 6}));
            const QTextDocument *s = w.document()->story();
            for (int i = 1; i < 6; ++i) QCOMPARE(s->findBlockByNumber(i).blockFormat().intProperty(prop::NumId), s->findBlockByNumber(0).blockFormat().intProperty(prop::NumId));
            QTextCursor gone(w.document()->story());
            gone.setPosition(s->findBlockByNumber(2).position());
            gone.setPosition(s->findBlockByNumber(3).position(), QTextCursor::KeepAnchor);
            removeSelection(*w.document(), gone);
            QCOMPARE(listNumbers(w, 0, 5), (QVector<int>{1, 2, 3, 4, 5}));
        }
        // New: a list of its own that begins at 1; the list it was put in goes on by itself.
        {
            WriteWindow w;
            windowWithAListToPasteInto(w);
            w.act(QStringLiteral("edit.pasteListNew"))->trigger();
            QCOMPARE(listNumbers(w, 0, 6), (QVector<int>{1, 1, 1, 2, 2, 3}));   // (A1; the paragraph pasted into and the B items, each list begun at 1; A2 and A3)
        }
        // Merge: the look of the list beside them, so the numbers go on too.
        {
            WriteWindow w;
            windowWithAListToPasteInto(w);
            w.act(QStringLiteral("edit.pasteListMerge"))->trigger();
            QCOMPARE(listNumbers(w, 0, 6), (QVector<int>{1, 2, 3, 4, 5, 6}));
        }
    }

    // Ctrl+V pastes as it always did: list items keep the list they came from, a tab in the text is a tab, and a table in HTML comes in with its links.
    void ordinaryPasteDoesNothingTheChoicesDo()
    {
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), true);
        {
            WriteWindow w;
            windowWithTwoLists(w);
            w.view()->paste();
            const QTextDocument *s = w.document()->story();
            QCOMPARE(s->toPlainText(), QStringLiteral("A1\nA2\n\nB1\nB2\n\ngap\nB1\nB2\ntail"));
            QCOMPARE(s->findBlockByNumber(3).blockFormat().intProperty(prop::NumId), s->findBlockByNumber(7).blockFormat().intProperty(prop::NumId));
            QVERIFY(s->findBlockByNumber(3).blockFormat().intProperty(prop::NumId) != s->findBlockByNumber(1).blockFormat().intProperty(prop::NumId));
            QVERIFY(w.view()->lastPasteHasListItems());
        }
        // Tab-indented words are words: no table, and no parse of the clipboard.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(QByteArray()))), QString());
            auto *mime = new QMimeData;
            mime->setText(QStringLiteral("a\tb\nc\td\n"));
            QApplication::clipboard()->setMimeData(mime);
            const int parses = office::wml::clipTableParses();
            w.view()->paste();
            QCOMPARE(cellTexts(w), QStringList());
            QVERIFY(w.document()->story()->toPlainText().startsWith(QStringLiteral("a\tb")));
            QCOMPARE(office::wml::clipTableParses(), parses);
            QVERIFY(w.view()->pasteOptionsAvailable());
            QVERIFY(!w.view()->lastPasteWasCells());
        }
        // HTML that is one formatted table with a link stays what the HTML says (no cells of plain words).
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(QByteArray()))), QString());
            auto *mime = new QMimeData;
            mime->setHtml(QStringLiteral("<html><body><table><tr><td><a href=\"https://example.com/x\">linked</a></td><td><b>strong</b></td></tr><tr><td>c</td><td>d</td></tr></table></body></html>"));
            QApplication::clipboard()->setMimeData(mime);
            w.view()->paste();
            QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("linked")));
            QVERIFY(savedBody(w).contains("<w:hyperlink"));   // (the link is kept as a link, and a table of its own)
            QCOMPARE(count(w, "<w:tbl>"), 1);
            QVERIFY(!w.view()->lastPasteWasCells());
        }
    }

    // The Paste Options button of the last paste, its menu open.
    static void openOptions(WriteWindow &w, QMenu **menu)
    {
        auto *button = w.view()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton"));
        QVERIFY(button);
        QTRY_VERIFY(button->isVisible());
        *menu = button->menu();
        (*menu)->popup(button->mapToGlobal(QPoint(0, button->height())));
        QTRY_VERIFY((*menu)->isVisible());
    }

    void pastedListItemsContinueStartOverOrJoinTheListBeside()
    {
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), true);
        struct Outcome { int start, numId, listIsBesides; QString text; };
        auto after = [](WriteWindow &w) {
            QTextDocument *s = w.document()->story();
            const QTextBlock b = s->findBlockByNumber(3);
            const int besideId = s->findBlockByNumber(1).blockFormat().intProperty(prop::NumId);
            return Outcome{b.textList() ? b.textList()->format().start() : -1, b.blockFormat().intProperty(prop::NumId) == besideId ? 1 : 0, b.textList() == s->findBlockByNumber(1).textList() ? 1 : 0, s->toPlainText()};
        };
        const QString plain = QStringLiteral("A1\nA2\n\nB1\nB2\n\ngap\nB1\nB2\ntail");
        // Continue and Merge: the pasted items are items of the list beside them; New: a list of its own that begins at 1.
        {
            WriteWindow w;
            windowWithTwoLists(w);
            const QString before = w.document()->story()->toPlainText();
            w.act(QStringLiteral("edit.pasteListContinue"))->trigger();
            const Outcome o = after(w);
            QCOMPARE(o.text, plain);
            QCOMPARE(o.numId, 1);
            QCOMPARE(o.listIsBesides, 1);
            QVERIFY(w.view()->lastPasteHasListItems());
            // One Undo takes it all back, and Redo does it again.
            QVERIFY(w.document()->undo());
            QCOMPARE(w.document()->story()->toPlainText(), before);
            QVERIFY(w.document()->redo());
            QCOMPARE(after(w).listIsBesides, 1);
            QCOMPARE(w.document()->story()->toPlainText(), plain);
        }
        {
            WriteWindow w;
            windowWithTwoLists(w);
            w.act(QStringLiteral("edit.pasteListNew"))->trigger();
            const Outcome o = after(w);
            QCOMPARE(o.text, plain);
            QCOMPARE(o.start, 1);
            QCOMPARE(o.listIsBesides, 0);
            QVERIFY(w.document()->undo());
        }
        {
            WriteWindow w;
            windowWithTwoLists(w);
            const QString before = w.document()->story()->toPlainText();
            w.act(QStringLiteral("edit.pasteListMerge"))->trigger();
            const Outcome o = after(w);
            QCOMPARE(o.text, plain);
            QCOMPARE(o.numId, 1);
            QCOMPARE(o.listIsBesides, 1);
            QVERIFY(w.document()->undo());
            QCOMPARE(w.document()->story()->toPlainText(), before);
            QVERIFY(w.document()->redo());
            QCOMPARE(after(w).listIsBesides, 1);
        }
        // The Paste Options button offers the three, and a choice redoes the paste as one step.
        {
            WriteWindow w;
            windowWithTwoLists(w);
            w.view()->paste();
            QMenu *menu = nullptr;
            openOptions(w, &menu);
            QVERIFY(menu->findChild<QAction *>(QStringLiteral("pasteList%1").arg(int(ListPaste::Merge))));
            QVERIFY(menu->findChild<QAction *>(QStringLiteral("pasteList%1").arg(int(ListPaste::Continue))));
            QVERIFY(menu->findChild<QAction *>(QStringLiteral("pasteList%1").arg(int(ListPaste::New))));
            menu->close();
            QVERIFY(w.view()->changeLastPasteList(ListPaste::Merge));
            QCOMPARE(after(w).listIsBesides, 1);
            QVERIFY(w.view()->changeLastPasteList(ListPaste::New));
            QCOMPARE(after(w).start, 1);
            QVERIFY(w.document()->undo());
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("A1\nA2\n\ngap\nB1\nB2\ntail"));
        }
    }

    // Options > Advanced sets what Paste does with list items beside a list and with spreadsheet cells (Set Default Paste for lists and tables).
    void setDefaultPasteForListsAndTablesIsChosenInOptionsAndPasteDoesIt()
    {
        struct Restore {
            ~Restore()
            {
                jp::Settings::get().remove(QStringLiteral("edit/pasteDefaultLists"));
                jp::Settings::get().remove(QStringLiteral("edit/pasteDefaultCells"));
            }
        } restore;
        auto choose = [](WriteWindow &w, const char *combo, int data) {
            QVector<OptionsPage> pages = w.optionsPages();
            QList<QWidget *> built;
            for (const OptionsPage &p : pages) built << p.build();
            bool found = false;
            for (QWidget *page : built)
                if (auto *b = page->findChild<QComboBox *>(QString::fromLatin1(combo))) {
                    const int at = b->findData(data);
                    found = at >= 0;
                    b->setCurrentIndex(at);
                }
            for (const OptionsPage &p : pages)
                if (p.apply) p.apply();
            qDeleteAll(built);
            return found;
        };
        auto listOutcome = [](WriteWindow &w) {
            QTextDocument *s = w.document()->story();
            const QTextBlock b = s->findBlockByNumber(3);
            return QPair<int, int>(b.textList() == s->findBlockByNumber(1).textList() ? 1 : 0, b.textList() ? b.textList()->format().start() : -1);
        };
        // Lists: as they come (nothing set), Continue, and New, by Ctrl+V's own action.
        {
            WriteWindow w;
            windowWithTwoLists(w);
            QVERIFY(choose(w, "pasteDefaultLists", -1));
            w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("A1\nA2\n\nB1\nB2\n\ngap\nB1\nB2\ntail"));
            QCOMPARE(listOutcome(w).first, 0);   // (as they came: the items are not those of the list beside them)
        }
        {
            WriteWindow w;
            windowWithTwoLists(w);
            QVERIFY(choose(w, "pasteDefaultLists", int(ListPaste::Continue)));
            w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(listOutcome(w).first, 1);
            QVERIFY(w.document()->undo());
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("A1\nA2\n\ngap\nB1\nB2\ntail"));
        }
        {
            WriteWindow w;
            windowWithTwoLists(w);
            QVERIFY(choose(w, "pasteDefaultLists", int(ListPaste::New)));
            w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(listOutcome(w), (QPair<int, int>(0, 1)));
        }
        // Cells: a table that keeps its look (nothing set), a table of the words (Table), and a choice that does not fit where the caret is (nest, with the caret outside a table) goes as the plain paste does.
        auto cellsWindow = [](WriteWindow &w) {
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(run("before")) + para(QByteArray()))), QString());
            putCells({QStringLiteral("a|b"), QStringLiteral("c|d")});
            QTextCursor c(w.document()->story());
            c.setPosition(w.document()->story()->findBlockByNumber(1).position());
            w.view()->setCursor(c);
        };
        {
            WriteWindow w;
            cellsWindow(w);
            w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
        }
        {
            WriteWindow w;
            cellsWindow(w);
            QVERIFY(choose(w, "pasteDefaultCells", int(TablePaste::NewTable)));
            w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
            QVERIFY(w.document()->undo());
            QCOMPARE(cellTexts(w), QStringList());
        }
        {
            WriteWindow w;
            cellsWindow(w);
            QVERIFY(choose(w, "pasteDefaultCells", int(TablePaste::Nest)));
            w.act(QStringLiteral("edit.paste"))->trigger();
            QCOMPARE(cellTexts(w).size(), 4);
            QVERIFY(w.document()->story()->toPlainText().contains(QLatin1String("a")));
        }
    }

    // Set Default Paste for lists (Continue List, New List, Merge List) run where the caret can be: in body text away from a list, in a list, in a table cell (plain and a list item), in a header, and in a note.
    // Each paste is one step of Undo, brings both copied items in once, and touches no other story; where the caret is not beside a list of the body (a header, a note, plain text), the choice is not used and the items
    // come as they are.
    void theListChoicesOfSetDefaultPasteWorkWhereTheCaretIs()
    {
        struct Restore {
            ~Restore()
            {
                jp::Settings::get().remove(QStringLiteral("edit/pasteDefaultLists"));
                QApplication::clipboard()->clear();
            }
        } restore;
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr>"
                                 "<w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        // Blocks: 0 cell, 1 A1, 2 A2 (a list), 3 blank, 4 gap, 5 B1, 6 B2 (a list), 7 tail. B1 and B2 are copied.
        const QStringList contexts{QStringLiteral("body"), QStringLiteral("list"), QStringLiteral("cell"), QStringLiteral("cellList"), QStringLiteral("header"), QStringLiteral("note")};
        for (const int choice : {int(ListPaste::Continue), int(ListPaste::New), int(ListPaste::Merge)})
            for (const QString &where : contexts) {
                const QByteArray what = (QString::number(choice) + where).toLatin1();
                jp::Settings::get().setValue(QStringLiteral("edit/pasteDefaultLists"), choice);
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.resize(900, 700);
                w.show();
                w.setDocument(open(makeDocx(table + para(run("A1")) + para(run("A2")) + para(QByteArray()) + para(run("gap")) + para(run("B1")) + para(run("B2")) + para(run("tail")))), QString());
                w.view()->paginateAll();
                QTextDocument *s = w.document()->story();
                auto block = [&](int n) { return s->findBlockByNumber(n); };
                auto range = [&](int a, int b) {
                    QTextCursor c(s);
                    c.setPosition(block(a).position());
                    c.setPosition(block(b).position() + block(b).length() - 1, QTextCursor::KeepAnchor);
                    return c;
                };
                for (const auto &pair : {std::pair<int, int>(1, 2), std::pair<int, int>(5, 6)}) {
                    QTextCursor c = range(pair.first, pair.second);
                    toggleList(*w.document(), c, true);
                }
                if (where == QLatin1String("cellList")) {
                    QTextCursor c = range(0, 0);
                    toggleList(*w.document(), c, true);
                }
                w.view()->setCursor(range(5, 6));
                w.view()->copy();
                const int caretBlock = where == QLatin1String("body") ? 4 : where == QLatin1String("list") ? 2 : where == QLatin1String("cell") || where == QLatin1String("cellList") ? 0 : 3;
                QTextCursor at(s);
                at.setPosition(block(caretBlock).position() + block(caretBlock).length() - 1);
                w.view()->setCursor(at);
                if (where == QLatin1String("header")) {
                    QVERIFY2(w.view()->enterHeaderFooter(0, false, true), what.constData());
                } else if (where == QLatin1String("note")) {
                    QTextCursor c(s);
                    c.setPosition(block(7).position() + 2);
                    QVERIFY2(insertFootnote(*w.document(), c), what.constData());
                    QVERIFY2(w.view()->enterFootnote(w.document()->citedFootnotes().last()), what.constData());
                }
                QTextDocument *target = w.view()->cursor().document();
                const QString before = target->toPlainText(), body = s->toPlainText();
                w.act(QStringLiteral("edit.paste"))->trigger();
                const QString after = target->toPlainText();
                QVERIFY2(after.count(QLatin1String("B1")) == before.count(QLatin1String("B1")) + 1 && after.count(QLatin1String("B2")) == before.count(QLatin1String("B2")) + 1, what.constData());
                QVERIFY2(after.count(QLatin1String("A1")) == before.count(QLatin1String("A1")) && after.count(QLatin1String("tail")) == before.count(QLatin1String("tail")), what.constData());
                if (target != s) QVERIFY2(s->toPlainText() == body, what.constData());
                if (where == QLatin1String("list") && choice != int(ListPaste::Merge)) {
                    // (the first pasted item is block 3, under A2: in A's list for Continue, in a list of its own for New)
                    const int a = block(1).blockFormat().intProperty(prop::NumId), pasted = block(3).blockFormat().intProperty(prop::NumId);
                    QVERIFY2((pasted == a) == (choice == int(ListPaste::Continue)), what.constData());
                }
                w.view()->undo();
                QVERIFY2(target->toPlainText() == before, what.constData());
            }
    }

    // The clipboard holds spreadsheet cells as an HTML table and as tab-separated lines.
    static void putCells(const QStringList &rows)
    {
        auto *mime = new QMimeData;
        QString html = QStringLiteral("<html><body><table>"), text;
        for (const QString &row : rows) {
            html += QStringLiteral("<tr>");
            for (const QString &cell : row.split(QLatin1Char('|'))) html += QStringLiteral("<td>") + cell + QStringLiteral("</td>");
            html += QStringLiteral("</tr>");
            text += QString(row).replace(QLatin1Char('|'), QLatin1Char('\t')) + QLatin1Char('\n');
        }
        mime->setHtml(html + QStringLiteral("</table></body></html>"));
        mime->setText(text);
        QApplication::clipboard()->setMimeData(mime);
    }

    static QStringList cellTexts(WriteWindow &w)
    {
        QStringList out;
        for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
            if (cellKeyOf(b)) out << b.text();
        return out;
    }

    // The second table begins before the first cell ends: it is in a cell.
    static bool tableIsNested(WriteWindow &w)
    {
        office::Package p;
        p.read(w.document()->toDocx());
        const QByteArray xml = p.part(QStringLiteral("/word/document.xml"));
        const qsizetype second = xml.indexOf("<w:tbl>", xml.indexOf("<w:tbl>") + 1);
        return second > 0 && second < xml.indexOf("</w:tc>");
    }

    static QByteArray bodyXml(const QByteArray &docx)
    {
        office::Package p;
        p.read(docx);
        return p.part(QStringLiteral("/word/document.xml"));
    }

    static int count(WriteWindow &w, const char *what) { return int(bodyXml(w.document()->toDocx()).count(what)); }

    // A window with one table of rows by columns, the caret in its first cell.
    static void tableWindow(WriteWindow &w, int rows = 2, int columns = 2)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("top")))), QString());
        QTextCursor at(w.document()->story());
        at.setPosition(0);
        NewTable t;
        t.rows = rows;
        t.columns = columns;
        QVERIFY(insertTable(*w.document(), at, t));
        w.view()->setCursor(at);
    }

    static void toFirstCell(WriteWindow &w)
    {
        QTextCursor first(w.document()->story());
        for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
            if (cellKeyOf(b)) {
                first.setPosition(b.position());
                break;
            }
        w.view()->setCursor(first);
    }

    void pastedSpreadsheetCellsMakeATableAndInATableTheChoicesApply()
    {
        // Outside a table: the Table choice makes one, in one step.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(run("before")) + para(QByteArray()))), QString());
            putCells({QStringLiteral("a|b"), QStringLiteral("c|d")});
            QTextCursor c(w.document()->story());
            c.setPosition(w.document()->story()->findBlockByNumber(1).position());
            w.view()->setCursor(c);
            w.act(QStringLiteral("edit.pasteTable"))->trigger();
            QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
            QCOMPARE(count(w, "<w:tr>"), 2);
            QVERIFY(w.view()->lastPasteWasCells());
            QVERIFY(w.view()->pasteOptionsAvailable());
            QVERIFY(w.document()->undo());
            QCOMPARE(cellTexts(w), QStringList());
            QVERIFY(w.document()->redo());
            QCOMPARE(count(w, "<w:tr>"), 2);
        }
        // One cell is text.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(QByteArray()))), QString());
            putCells({QStringLiteral("only")});
            w.view()->paste();
            QCOMPARE(cellTexts(w), QStringList());
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("only\n"));
            w.view()->pasteCellsAs(TablePaste::NewTable);
            QCOMPARE(cellTexts(w), QStringList());
        }
        // In a table.
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("a|b|c"), QStringLiteral("d|e|f")});
            // Nest Table: a table in the cell, with a paragraph after it.
            w.act(QStringLiteral("edit.pasteTableNest"))->trigger();
            QCOMPARE(count(w, "<w:tbl>"), 2);
            QVERIFY(tableIsNested(w));
            QCOMPARE(cellTexts(w).count(QStringLiteral("a")), 1);
            QVERIFY(w.view()->lastPasteWasCells() && w.view()->lastPasteStartedInTable());
            QVERIFY(w.document()->undo());
            QCOMPARE(count(w, "<w:tbl>"), 1);
            QVERIFY(w.document()->redo());
            QCOMPARE(count(w, "<w:tbl>"), 2);
            QVERIFY(w.document()->undo());
            toFirstCell(w);
            w.view()->paste();   // (Ctrl+V: the words, as ever)
            QVERIFY(w.view()->pasteOptionsAvailable());
            QCOMPARE(count(w, "<w:tbl>"), 1);
            // The same choices as the options button's, one at a time (the first from the plain paste of the same words).
            QVERIFY(w.view()->changeLastPasteCells(TablePaste::NewRows));
            QCOMPARE(count(w, "<w:tbl>"), 1);
            QCOMPARE(count(w, "<w:tr>"), 4);
            QCOMPARE(count(w, "<w:gridCol "), 2);
            QVERIFY(w.view()->changeLastPasteCells(TablePaste::Merge));
            QCOMPARE(count(w, "<w:tr>"), 4);
            QCOMPARE(count(w, "<w:gridCol "), 3);
            QVERIFY(w.view()->changeLastPasteCells(TablePaste::Overwrite));
            QCOMPARE(count(w, "<w:tr>"), 2);
            QCOMPARE(count(w, "<w:gridCol "), 2);
            // (Three columns on two: the third is left out.)
            QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("e")}));
            QVERIFY(!w.document()->tableNotice.isEmpty());
            QVERIFY(w.document()->undo());
            QCOMPARE(count(w, "<w:tr>"), 2);
            QVERIFY(cellTexts(w).first().isEmpty());
        }
        // The commands: only where they fit.
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("1|2"), QStringLiteral("3|4")});
            w.act(QStringLiteral("edit.pasteTableMerge"))->trigger();
            QCOMPARE(count(w, "<w:tr>"), 4);
            w.act(QStringLiteral("edit.pasteTable"))->trigger();   // (in a table: a table needs the caret out of one)
            QCOMPARE(count(w, "<w:tr>"), 4);
        }
    }

    void aPastedTableHasAtMostFiveHundredRowsAndHostileCellTextIsCutAndSaid()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(QByteArray()))), QString());
        QStringList rows;
        for (int r = 0; r < 520; ++r) rows << QString::number(r) + QStringLiteral("|") + QString(r == 0 ? 5000 : 3, QLatin1Char('w'));
        putCells(rows);
        w.view()->pasteCellsAs(TablePaste::NewTable);
        QCOMPARE(count(w, "<w:tr>"), 500);
        QCOMPARE(count(w, "<w:tc>"), 1000);
        QCOMPARE(cellTexts(w).at(1).size(), 4000);
        // What was cut is said.
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("left out")));
        QVERIFY(w.document()->tableNotice.contains(QStringLiteral("500")));
    }

    // A table nested again and again stops where a saved file still reads it as tables (kMaxTableDepth), and one whose columns would be slivers is refused; a refusal changes nothing.
    void nestingStopsAtTheDepthAFileReadsAndAtSliverColumns()
    {
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("a"), QStringLiteral("b")});
            for (int i = 0; i < 12; ++i) w.view()->pasteCellsAs(TablePaste::Nest);
            QCOMPARE(count(w, "<w:tbl>"), office::wml::kMaxTableDepth);
            QVERIFY(!w.document()->tableNotice.isEmpty());
            // It opens again with every table a table (none a stand-in).
            auto again = open(w.document()->toDocx());
            QCOMPARE(int(bodyXml(again->toDocx()).count("<w:tbl>")), office::wml::kMaxTableDepth);
        }
        {
            WriteWindow w;
            tableWindow(w);
            QStringList wide;
            for (int r = 0; r < 2; ++r) wide << QStringLiteral("x|").repeated(19) + QStringLiteral("x");
            putCells(wide);
            const QByteArray before = w.document()->toDocx();
            w.view()->pasteCellsAs(TablePaste::Nest);
            QCOMPARE(count(w, "<w:tbl>"), 1);
            QCOMPARE(w.document()->toDocx(), before);
            QVERIFY(!w.document()->tableNotice.isEmpty());
            QVERIFY(!w.view()->lastPasteWasCells());   // (a paste that did nothing is not one to offer choices for)
            putCells({QStringLiteral("a|b|c"), QStringLiteral("d|e|f")});
            w.view()->pasteCellsAs(TablePaste::Nest);
            QCOMPARE(count(w, "<w:tbl>"), 2);
        }
    }

    // Every limit is looked at before anything is changed: a choice that does not fit leaves the document as it was.
    // A page the parser is not given (it holds more parts than a page may) is pasted as its plain text, the person is told, and the page is never parsed; each way of pasting does the same.
    void aPastedPageTheParserIsNotGivenIsPastedAsItsText()
    {
        QString deep;
        for (int i = 0; i < office::wml::kMostHtmlParts + 1; ++i) deep += QStringLiteral("<br>");
        deep += QStringLiteral("page words");
        const auto paste = [&](const QString &html, const QString &text, const std::function<void(WriteWindow &)> &how, QStringList *notes) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(QByteArray()))), QString());
            auto *mime = new QMimeData;
            mime->setHtml(html);
            if (!text.isEmpty()) mime->setText(text);
            QApplication::clipboard()->setMimeData(mime);
            QSignalSpy spy(w.view(), &PageView::notice);
            how(w);
            for (const auto &args : spy) *notes << args.at(0).toString();
            return w.document()->story()->toPlainText();
        };
        const std::function<void(WriteWindow &)> plainPaste = [](WriteWindow &w) { w.view()->paste(); };
        for (const auto kind : {PageView::PasteKind::Keep, PageView::PasteKind::Merge, PageView::PasteKind::Html, PageView::PasteKind::TextOnly}) {
            QStringList notes;
            const QString got = paste(deep, QStringLiteral("the plain text"), [&](WriteWindow &w) { w.view()->pasteAs(kind); }, &notes);
            QVERIFY2(got.startsWith(QStringLiteral("the plain text")), qPrintable(got.left(60)));
            QVERIFY(notes.join(QLatin1Char(' ')).contains(QLatin1String("plain text was pasted")));
        }
        // (a page with no plain text of its own is pasted as its words)
        QStringList notes;
        QVERIFY(paste(deep, QString(), plainPaste, &notes).startsWith(QStringLiteral("page words")));
        QVERIFY(notes.join(QLatin1Char(' ')).contains(QLatin1String("plain text was pasted")));
        // (spreadsheet cells in the text of a refused page are still cells, and never "no cells": the page is not what makes a table)
        notes.clear();
        QVERIFY(paste(deep, QStringLiteral("a\tb\nc\td\n"), plainPaste, &notes).startsWith(QStringLiteral("a\tb")));
        // (a page that is fine is pasted as a page, with no note)
        notes.clear();
        QVERIFY(paste(QStringLiteral("<p>fine <b>page</b></p>"), QStringLiteral("fine page"), plainPaste, &notes).startsWith(QStringLiteral("fine page")));
        QVERIFY(notes.isEmpty());
    }

    void aPasteOfCellsThatDoesNotFitChangesNothing()
    {
        WriteWindow w;
        tableWindow(w, 300, 2);
        QStringList rows;
        for (int r = 0; r < 500; ++r) rows << QStringLiteral("x|").repeated(62) + QStringLiteral("x");
        putCells(rows);
        const QByteArray before = w.document()->toDocx();
        const int revision = w.document()->story()->revision();
        w.view()->pasteCellsAs(TablePaste::Merge);   // (300 + 500 rows of 63 cells are more than a table can hold)
        QCOMPARE(w.document()->toDocx(), before);
        QCOMPARE(count(w, "<w:gridCol "), 2);
        QCOMPARE(w.document()->story()->revision(), revision);
        QVERIFY(!w.document()->tableNotice.isEmpty());
        QVERIFY(!w.view()->lastPasteWasCells());
        // A selection that a table would replace stays when the cells are too many for a table.
        office::wml::ClipTable big;
        for (int r = 0; r < 501; ++r) big.rows.push_back(QStringList{QStringLiteral("a"), QStringLiteral("b")});
        WriteWindow v;
        v.setNotifier([](const QString &, const QString &) {});
        v.setDocument(open(makeDocx(para(run("keep this")))), QString());
        QTextCursor sel(v.document()->story());
        sel.select(QTextCursor::Document);
        QVERIFY(!pasteCells(*v.document(), sel, big, TablePaste::NewTable));
        QCOMPARE(v.document()->story()->toPlainText(), QStringLiteral("keep this"));
    }

    // Overwrite Cells puts a cell's words in place of all it held (several paragraphs, a table in it), and a cell that spans columns takes the first of the cells' words that are over it.
    void overwritingCellsReplacesWholeCellsAndMapsMergedColumns()
    {
        auto tc = [](const QByteArray &content, int span = 1) {
            return "<w:tc><w:tcPr><w:tcW w:w=\"" + QByteArray::number(2400 * span) + "\" w:type=\"dxa\"/>" + (span > 1 ? "<w:gridSpan w:val=\"" + QByteArray::number(span) + "\"/>" : QByteArray()) + "</w:tcPr>" + content + "</w:tc>";
        };
        auto tbl = [](int columns, const QByteArray &rows) {
            QByteArray grid;
            for (int i = 0; i < columns; ++i) grid += "<w:gridCol w:w=\"2400\"/>";
            return "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>" + grid + "</w:tblGrid>" + rows + "</w:tbl>";
        };
        auto tr = [](const QByteArray &cells) { return "<w:tr>" + cells + "</w:tr>"; };
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            const QByteArray inner = tbl(1, tr(tc(para(run("n1")))) + tr(tc(para(run("n2")))));
            w.setDocument(open(makeDocx(tbl(2, tr(tc(para(run("x")) + para(run("y")) + inner + para(run("z"))) + tc(para(run("old")))) + tr(tc(para(run("c"))) + tc(para(run("d"))))) + para(run("end")))), QString());
            toFirstCell(w);
            putCells({QStringLiteral("a|b"), QStringLiteral("e|f")});
            w.view()->pasteCellsAs(TablePaste::Overwrite);
            QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("e"), QStringLiteral("f")}));
            QCOMPARE(count(w, "<w:tbl>"), 1);
            const QByteArray xml = bodyXml(w.document()->toDocx());
            for (qsizetype at = xml.indexOf("</w:tc>"); at >= 0; at = xml.indexOf("</w:tc>", at + 1)) QCOMPARE(xml.mid(at - 6, 6), QByteArray("</w:p>"));
            QVERIFY(w.document()->undo());
            QCOMPARE(count(w, "<w:tbl>"), 2);
            QVERIFY(cellTexts(w).contains(QStringLiteral("n2")));
        }
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(tbl(3, tr(tc(para(run("p"))) + tc(para(run("q")), 2)) + tr(tc(para(run("r"))) + tc(para(run("s"))) + tc(para(run("t"))))) + para(run("end")))), QString());
            toFirstCell(w);
            putCells({QStringLiteral("a|b|c"), QStringLiteral("d|e|f")});
            w.view()->pasteCellsAs(TablePaste::Overwrite);
            QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("e"), QStringLiteral("f")}));
            QVERIFY(w.document()->tableNotice.contains(QStringLiteral("left out")));   // (the c over the second half of the spanning cell)
        }
    }

    // Commands are on or off by a look at the clipboard that parses nothing; the cells are parsed once for all that is done with them, and the menu is built when it opens.
    void theClipboardOfCellsIsParsedOnceAndTheMenuBuiltWhenOpened()
    {
        WriteWindow w;
        tableWindow(w);
        const int parses = office::wml::clipTableParses();
        putCells({QStringLiteral("a|b"), QStringLiteral("c|d")});
        QTRY_VERIFY(w.act(QStringLiteral("edit.pasteTableNest"))->isEnabled());
        QCOMPARE(office::wml::clipTableParses(), parses);
        w.act(QStringLiteral("edit.pasteTableNest"))->trigger();
        QCOMPARE(office::wml::clipTableParses(), parses + 1);
        for (int i = 0; i < 3; ++i) QVERIFY(w.view()->canPasteCellsAs(TablePaste::Overwrite));
        QVERIFY(w.view()->clipboardHasCells());
        QVERIFY(w.view()->changeLastPasteCells(TablePaste::NewRows));
        QVERIFY(w.view()->changeLastPasteCells(TablePaste::Merge));
        QCOMPARE(office::wml::clipTableParses(), parses + 1);
        auto *button = w.view()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton"));
        QVERIFY(button);
        QVERIFY(button->menu()->actions().isEmpty());   // (nothing was built for a menu nobody opened)
        QMenu *menu = nullptr;
        openOptions(w, &menu);
        QVERIFY(!menu->actions().isEmpty());
        menu->close();
    }

    // What a choice pastes is what was pasted, whatever the clipboard holds by then.
    void aChoiceAfterAPasteUsesTheClipboardOfThePaste()
    {
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("a|b"), QStringLiteral("c|d")});
            w.view()->pasteCellsAs(TablePaste::Nest);
            auto *other = new QMimeData;
            other->setText(QStringLiteral("something else"));
            QApplication::clipboard()->setMimeData(other);
            QVERIFY(w.view()->changeLastPasteCells(TablePaste::NewRows));
            QCOMPARE(count(w, "<w:tr>"), 4);
            QVERIFY(cellTexts(w).contains(QStringLiteral("d")));
            QVERIFY(!w.document()->story()->toPlainText().contains(QStringLiteral("something")));
        }
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(QByteArray()))), QString());
            auto *mime = new QMimeData;
            mime->setHtml(QStringLiteral("<p>some <b>bold</b> words</p>"));
            QApplication::clipboard()->setMimeData(mime);
            w.view()->paste();
            auto *other = new QMimeData;
            other->setText(QStringLiteral("something else"));
            QApplication::clipboard()->setMimeData(other);
            QVERIFY(w.view()->changeLastPaste(jp::write::PageView::PasteKind::TextOnly));
            QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("some bold words")));
            QVERIFY(!w.document()->story()->toPlainText().contains(QStringLiteral("something")));
        }
    }

    // Insert as New Columns: the cells go in columns of their own after the caret's cell, filled from its row down; one step.
    void cellsPasteAsNewColumnsOfTheTableTheCaretIsIn()
    {
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("a|b"), QStringLiteral("c|d")});
            QVERIFY(w.act(QStringLiteral("edit.pasteTableColumns")));
            w.act(QStringLiteral("edit.pasteTableColumns"))->trigger();
            QCOMPARE(count(w, "<w:gridCol "), 4);
            QCOMPARE(count(w, "<w:tr>"), 2);
            QCOMPARE(cellTexts(w), (QStringList{QString(), QStringLiteral("a"), QStringLiteral("b"), QString(), QString(), QStringLiteral("c"), QStringLiteral("d"), QString()}));
            QVERIFY(w.view()->pasteOptionsAvailable());
            QVERIFY(w.document()->undo());
            QCOMPARE(count(w, "<w:gridCol "), 2);
            QVERIFY(w.document()->redo());
            QCOMPARE(count(w, "<w:gridCol "), 4);
        }
        // More rows than the table has: the rest is left out, and the table says so.
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3")});
            w.view()->pasteCellsAsColumns();
            QCOMPARE(count(w, "<w:gridCol "), 3);
            QVERIFY(!cellTexts(w).contains(QStringLiteral("3")));
            QVERIFY(!w.document()->tableNotice.isEmpty());
        }
        // Not outside a table, and not where the columns would pass the limit of a table (nothing is done).
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(run("plain")))), QString());
            putCells({QStringLiteral("a|b")});
            QVERIFY(!w.view()->canPasteCellsAsColumns());
        }
        // The limits are Merge Table's: 256 columns in all (255 and one more is the last), and nothing is done, and the table says why, past them.
        {
            WriteWindow w;
            tableWindow(w, 1, 63);
            QTextCursor grow = w.view()->cursor();
            for (int i = 0; i < 192; ++i) insertTableColumn(*w.document(), grow, true);
            QCOMPARE(count(w, "<w:gridCol "), 255);
            toFirstCell(w);
            putCells({QStringLiteral("a|b")});
            QVERIFY(!w.view()->canPasteCellsAsColumns());
            const QString before = w.document()->story()->toPlainText();
            w.document()->tableNotice = QStringLiteral("stale");
            QSignalSpy notices(w.view(), &PageView::notice);
            w.view()->pasteCellsAsColumns();
            QCOMPARE(count(w, "<w:gridCol "), 255);
            QCOMPARE(w.document()->story()->toPlainText(), before);
            QVERIFY(!w.view()->pasteOptionsAvailable());
            QCOMPARE(notices.count(), 1);
            QCOMPARE(notices.first().first().toString(), QStringLiteral("A table can have at most 256 columns."));
            putCells({QStringLiteral("a"), QStringLiteral("b")});
            QVERIFY(w.view()->canPasteCellsAsColumns());
            w.view()->pasteCellsAsColumns();
            QCOMPARE(count(w, "<w:gridCol "), 256);
        }
        // From the Paste Options button after Ctrl+V: the change is one step, so one Undo takes it all back to before the paste.
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("a|b"), QStringLiteral("c|d")});
            toFirstCell(w);
            w.view()->paste();
            QVERIFY(w.view()->pasteOptionsAvailable());
            QMenu *menu = nullptr;
            openOptions(w, &menu);
            QVERIFY(menu->findChild<QAction *>(QStringLiteral("pasteColumns0")));
            menu->close();
            QVERIFY(w.view()->changeLastPasteColumns());
            QCOMPARE(count(w, "<w:gridCol "), 4);
            QVERIFY(w.document()->undo());
            QCOMPARE(count(w, "<w:gridCol "), 2);
            QVERIFY(cellTexts(w).first().isEmpty());
            QVERIFY(w.document()->undo());   // (what came before the paste: the table the window began with)
            QCOMPARE(count(w, "<w:tbl>"), 0);
        }
    }

    static QList<int> cellsPerRow(WriteWindow &w)
    {
        QList<int> out;
        const QByteArray xml = bodyXml(w.document()->toDocx());
        qsizetype at = 0;
        while ((at = xml.indexOf("<w:tr>", at)) >= 0) {
            const qsizetype end = xml.indexOf("</w:tr>", at);
            out << int(xml.mid(at, end - at).count("<w:tc>"));
            at = end;
        }
        return out;
    }

    static void toCell(WriteWindow &w, int n)
    {
        QTextCursor c(w.document()->story());
        int i = 0;
        for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
            if (cellKeyOf(b) && i++ == n) {
                c.setPosition(b.position());
                break;
            }
        w.view()->setCursor(c);
    }

    // New columns: every limit is looked at before anything goes in; joined cells and the last row are not in the way; one step; the notice is the refusal's own.
    void newColumnsAreAllOrNothingAndTheirRefusalsSayWhy()
    {
        // A tall table at the cells limit: nothing changes, the cells stay, and the notice is about the cells.
        {
            WriteWindow w;
            tableWindow(w, 500, 63);   // (31,500 cells: 63 more columns would be 63,000)
            toCell(w, 0);
            QStringList wide;
            for (int i = 0; i < 63; ++i) wide << QString::number(i);
            putCells({wide.join(QLatin1Char('|'))});
            const QString before = w.document()->story()->toPlainText();
            w.document()->tableNotice = QStringLiteral("stale");
            QVERIFY(!w.view()->canPasteCellsAsColumns());
            QSignalSpy notices(w.view(), &PageView::notice);
            w.view()->pasteCellsAsColumns();
            QCOMPARE(w.document()->story()->toPlainText(), before);
            QCOMPARE(count(w, "<w:gridCol "), 63);
            QCOMPARE(notices.count(), 1);
            QCOMPARE(notices.first().first().toString(), QStringLiteral("A table can have at most 50,000 cells."));
        }
        // A joined cell across the place the columns go, in a row the cells fill: refused, and said; in a row they do not reach, it is no matter.
        {
            WriteWindow w;
            tableWindow(w, 2, 3);
            QTextCursor join(w.document()->story());
            int i = 0;
            for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
                if (cellKeyOf(b)) {
                    if (i == 3) join.setPosition(b.position());
                    if (i == 4) join.setPosition(b.position(), QTextCursor::KeepAnchor);
                    ++i;
                }
            QVERIFY(mergeCells(*w.document(), join));
            toCell(w, 0);
            putCells({QStringLiteral("a"), QStringLiteral("b")});
            const QString before = w.document()->story()->toPlainText();
            QVERIFY(!w.view()->canPasteCellsAsColumns());
            QSignalSpy notices(w.view(), &PageView::notice);
            w.view()->pasteCellsAsColumns();
            QCOMPARE(w.document()->story()->toPlainText(), before);
            QCOMPARE(count(w, "<w:gridCol "), 3);
            QCOMPARE(notices.count(), 1);
            QVERIFY(notices.first().first().toString().contains(QStringLiteral("joined cells")));
            putCells({QStringLiteral("a|b")});   // (one row: the joined row is not filled)
            QVERIFY(w.view()->canPasteCellsAsColumns());
            w.view()->pasteCellsAsColumns();
            QCOMPARE(count(w, "<w:gridCol "), 5);
        }
        // The caret in the last row: no row is added, and the words go where the caret is.
        {
            WriteWindow w;
            tableWindow(w, 2, 2);
            toCell(w, 2);
            putCells({QStringLiteral("x|y")});
            w.view()->pasteCellsAsColumns();
            QCOMPARE(count(w, "<w:tr>"), 2);
            QCOMPARE(cellsPerRow(w), (QList<int>{4, 4}));
            QCOMPARE(cellTexts(w), (QStringList{QString(), QString(), QString(), QString(), QString(), QStringLiteral("x"), QStringLiteral("y"), QString()}));
        }
        // With the caret below the first row: the rows above get empty cells, every row has as many cells as the grid, and Undo and Redo go all the way.
        {
            WriteWindow w;
            tableWindow(w, 3, 2);
            toCell(w, 2);
            putCells({QStringLiteral("p|q"), QStringLiteral("r|s")});
            w.view()->pasteCellsAsColumns();
            QCOMPARE(count(w, "<w:gridCol "), 4);
            QCOMPARE(cellsPerRow(w), (QList<int>{4, 4, 4}));
            QVERIFY(cellTexts(w).contains(QStringLiteral("s")));
            QVERIFY(w.document()->undo());
            QCOMPARE(cellsPerRow(w), (QList<int>{2, 2, 2}));
            QVERIFY(w.document()->redo());
            QCOMPARE(cellsPerRow(w), (QList<int>{4, 4, 4}));
            QVERIFY(cellTexts(w).contains(QStringLiteral("s")));
        }
        // Outside a table the refusal is the caret's.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(run("plain")))), QString());
            putCells({QStringLiteral("a|b")});
            w.document()->tableNotice = QStringLiteral("stale");
            QSignalSpy notices(w.view(), &PageView::notice);
            w.view()->pasteCellsAsColumns();
            QCOMPARE(w.document()->tableNotice, QStringLiteral("To paste cells as new columns, click in a table that has room for them."));
        }
    }

    // Track Changes on: what a paste as new columns records today. The columns are not tracked (no marks on the cells); the words in them are one insertion each. The status bar says so.
    void newColumnsWithTrackedChangesRecordTheColumnsAndTheWords()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("top")), "<w:trackRevisions/>")), QString());
        QTextCursor at(w.document()->story());
        at.setPosition(0);
        NewTable t;
        t.rows = 1;
        t.columns = 1;
        w.document()->setTrackChanges(false);   // (the table is not an inserted row: a paste over the cells of one is turned down)
        QVERIFY(insertTable(*w.document(), at, t));
        w.document()->setTrackChanges(true);
        w.view()->setCursor(at);
        const QByteArray plain = bodyXml(w.document()->toDocx());
        putCells({QStringLiteral("a|b")});
        w.view()->pasteCellsAsColumns();
        const QByteArray xml = bodyXml(w.document()->toDocx());
        QCOMPARE(count(w, "<w:gridCol "), 4);   // (the three columns, and the one the grid's record keeps)
        QCOMPARE(xml.count("<w:del "), 0);
        QCOMPARE(xml.count("<w:cellIns"), plain.count("<w:cellIns") + 2);   // (each new column is a cell put in)
        QCOMPARE(xml.count("<w:ins "), plain.count("<w:ins ") + 2);   // (the table made with Track Changes on has its inserted row; the two words are one insertion each)
        QCOMPARE(w.statusBar()->currentMessage(), untrackedNoticeText());
    }

    // Set Default Paste: what Paste does is the form set for where the content came from: this document, another document, or another program. The Options > Advanced page chooses them.
    void pasteTakesTheFormSetForWhereTheContentCameFrom()
    {
        using Kind = PageView::PasteKind;
        jp::Settings &st = jp::Settings::get();
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), false);
        auto setKinds = [&](Kind same, Kind other, Kind program) {
            st.setValue(QStringLiteral("edit/pasteDefaultSame"), int(same));
            st.setValue(QStringLiteral("edit/pasteDefaultOther"), int(other));
            st.setValue(QStringLiteral("edit/pasteDefaultProgram"), int(program));
        };
        auto open1 = [](WriteWindow &w, const QByteArray &body) {
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
        };
        auto lastBold = [](WriteWindow &w) {
            QTextCursor at(w.document()->story());
            at.movePosition(QTextCursor::End);
            at.movePosition(QTextCursor::Left);
            return at.charFormat().fontWeight() >= QFont::DemiBold;
        };
        auto copyBold = [](WriteWindow &w) {
            QTextCursor c(w.document()->story());
            c.setPosition(6);
            c.setPosition(10, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            w.view()->copy();
        };
        auto pasteAtEnd = [](WriteWindow &w) {
            QTextCursor c(w.document()->story());
            c.movePosition(QTextCursor::End);
            w.view()->setCursor(c);
            w.act(QStringLiteral("edit.paste"))->trigger();
        };
        const QByteArray body = para(run("plain ") + run("bold", "<w:b/>") + run(" end"));
        // within the same document
        {
            setKinds(Kind::TextOnly, Kind::Keep, Kind::Keep);
            WriteWindow w;
            open1(w, body);
            copyBold(w);
            pasteAtEnd(w);
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain bold endbold"));
            QVERIFY(!lastBold(w));
            setKinds(Kind::Keep, Kind::TextOnly, Kind::TextOnly);
            WriteWindow w2;
            open1(w2, body);
            copyBold(w2);
            pasteAtEnd(w2);
            QVERIFY(lastBold(w2));
        }
        // between two documents of the program: the second window's paste of the first window's copy
        {
            setKinds(Kind::Keep, Kind::TextOnly, Kind::Keep);
            WriteWindow a, b;
            open1(a, body);
            open1(b, para(run("tail ")));
            copyBold(a);
            pasteAtEnd(b);
            QCOMPARE(b.document()->story()->toPlainText(), QStringLiteral("tail bold"));
            QVERIFY(!lastBold(b));
            setKinds(Kind::TextOnly, Kind::Keep, Kind::TextOnly);
            WriteWindow c;
            open1(c, para(run("tail ")));
            pasteAtEnd(c);   // (a's copy is still on the clipboard)
            QVERIFY(lastBold(c));
        }
        // from another program: the clipboard has no stamp of the program
        {
            WriteWindow w;
            open1(w, para(run("tail ")));
            auto *mime = new QMimeData;
            mime->setHtml(QStringLiteral("<p>some <b>bold</b></p>"));
            QApplication::clipboard()->setMimeData(mime);
            setKinds(Kind::Keep, Kind::Keep, Kind::TextOnly);
            pasteAtEnd(w);
            QVERIFY(!lastBold(w));
            auto *mime2 = new QMimeData;
            mime2->setHtml(QStringLiteral("<p>some <b>bold</b></p>"));
            QApplication::clipboard()->setMimeData(mime2);
            setKinds(Kind::TextOnly, Kind::TextOnly, Kind::Keep);
            WriteWindow w2;
            open1(w2, para(run("tail ")));
            pasteAtEnd(w2);
            QVERIFY(lastBold(w2));
        }
        // the Options page: a box for each way, holding what is kept, and OK keeps what is chosen
        {
            setKinds(Kind::Merge, Kind::TextOnly, Kind::Keep);
            const auto rows = PageView::pasteDefaultRows();
            PasteDefaultsSection section(rows);
            auto *same = section.findChild<QComboBox *>(QStringLiteral("pasteDefault0"));
            auto *program = section.findChild<QComboBox *>(QStringLiteral("pasteDefault2"));
            QVERIFY(same && program);
            QCOMPARE(same->currentData().toInt(), int(Kind::Merge));
            program->setCurrentIndex(program->findData(int(Kind::TextOnly)));
            section.apply();
            QCOMPARE(st.value(QStringLiteral("edit/pasteDefaultProgram")).toInt(), int(Kind::TextOnly));
        }
        setKinds(Kind::Keep, Kind::Keep, Kind::Keep);
    }

    // After the menu closes by Esc or a choice the keyboard is on the page and the Undo shortcut takes the paste back; and someone who never opens Options gets what Paste always did.
    void afterThePasteOptionsMenuClosesTheKeyboardIsOnThePage()
    {
        Settings &st = Settings::get();
        for (const char *k : {"edit/pasteDefaultSame", "edit/pasteDefaultOther", "edit/pasteDefaultProgram"}) st.remove(QString::fromLatin1(k));
        {
            const auto rows = PageView::pasteDefaultRows();
            PasteDefaultsSection untouched(rows);
            untouched.apply();
            for (const PasteDefaultRow &row : rows) {
                QVERIFY(!st.value(row.key).isValid());
                QCOMPARE(PasteDefaultsSection::value(row), int(PageView::PasteKind::Keep));
            }
        }
        for (const Qt::Key closeBy : {Qt::Key_Escape, Qt::Key_Return}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            QVERIFY(QTest::qWaitForWindowActive(&w));
            w.setDocument(open(makeDocx(para(run("plain ")))), QString());
            auto *mime = new QMimeData;
            mime->setHtml(QStringLiteral("<p>some <b>bold</b> words</p>"));
            QApplication::clipboard()->setMimeData(mime);
            QTextCursor c(w.document()->story());
            c.movePosition(QTextCursor::End);
            w.view()->setCursor(c);
            w.view()->setFocus();
            w.act(QStringLiteral("edit.paste"))->trigger();
            QVERIFY(w.view()->pasteOptionsAvailable());
            QTRY_VERIFY(w.act(QStringLiteral("edit.undo"))->isEnabled());
            const QString pasted = w.document()->story()->toPlainText();
            QTest::keyEvent(QTest::Press, w.view(), Qt::Key(PageView::pasteOptionsKey()));
            QTest::keyEvent(QTest::Release, w.view(), Qt::Key(PageView::pasteOptionsKey()));
            QTRY_VERIFY(QApplication::activePopupWidget());
            if (closeBy == Qt::Key_Return) QTest::keyClick(QApplication::activePopupWidget(), Qt::Key_Down);
            QTest::keyClick(QApplication::activePopupWidget(), closeBy);
            QTRY_VERIFY(!QApplication::activePopupWidget());
            QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(w.view()));
            const QKeySequence undo(QKeySequence::Undo);
            QTest::keyClick(QApplication::focusWidget(), undo[0].key(), undo[0].keyboardModifiers());
            QVERIFY2(w.document()->story()->toPlainText() != pasted, "the Undo shortcut did not take the paste back");
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain "));
        }
    }

    // The keyboard: Ctrl tapped after a paste opens the options, the arrows and Enter choose, Esc ends the offer. Each way a tap is spoilt is checked against a tap that works in the same state.
    void thePasteOptionsOpenWithACtrlTapAndEndWithEsc()
    {
        auto pasteBold = [](WriteWindow &w) {
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(run("plain ")))), QString());
            auto *mime = new QMimeData;
            mime->setHtml(QStringLiteral("<p>some <b>bold</b> words</p>"));
            QApplication::clipboard()->setMimeData(mime);
            QTextCursor c(w.document()->story());
            c.movePosition(QTextCursor::End);
            w.view()->setCursor(c);
            w.view()->paste();
            w.view()->setFocus();
        };
        auto key = [](QWidget *to, QEvent::Type type, int k, Qt::KeyboardModifiers m = Qt::NoModifier) {
            QKeyEvent e(type, k, m);
            QApplication::sendEvent(to, &e);
        };
        auto closePopup = [] {
            if (QWidget *p = QApplication::activePopupWidget()) p->close();
            QTRY_VERIFY(!QApplication::activePopupWidget());
        };
        const int ctrl = PageView::pasteOptionsKey();
        {
            WriteWindow w;
            pasteBold(w);
            QVERIFY(w.view()->pasteOptionsAvailable());
            QSignalSpy notices(w.view(), &PageView::notice);
            auto tap = [&](const std::function<void()> &between) {
                const int before = notices.count();
                key(w.view(), QEvent::KeyPress, ctrl);
                if (between) between();
                key(w.view(), QEvent::KeyRelease, ctrl);
                return notices.count() - before;
            };
            // A plain tap opens it (and announces it); each spoilt tap, in the same state, does not.
            QCOMPARE(tap(nullptr), 1);
            QTRY_VERIFY(QApplication::activePopupWidget());
            closePopup();
            QCOMPARE(tap([&] { key(w.view(), QEvent::KeyPress, Qt::Key_Shift); key(w.view(), QEvent::KeyRelease, Qt::Key_Shift); }), 0);
            QCOMPARE(tap([&] { QKeyEvent e(QEvent::ShortcutOverride, Qt::Key_V, Qt::ControlModifier); QApplication::sendEvent(w.view(), &e); }), 0);   // (Ctrl+V, Ctrl+C, and so on: an action takes the key)
            QCOMPARE(tap([&] { QWheelEvent e(QPointF(5, 5), QPointF(5, 5), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false); QApplication::sendEvent(w.view()->viewport(), &e); }), 0);
            QCOMPARE(tap([&] { QMouseEvent e(QEvent::MouseButtonPress, QPointF(5, 5), QPointF(5, 5), Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier); QApplication::sendEvent(w.view()->viewport(), &e); }), 0);
        }
        {
            WriteWindow w;
            pasteBold(w);
            QSignalSpy notices(w.view(), &PageView::notice);
            key(w.view(), QEvent::KeyPress, ctrl);
            QFocusEvent out(QEvent::FocusOut, Qt::OtherFocusReason);
            QApplication::sendEvent(w.view(), &out);
            key(w.view(), QEvent::KeyRelease, ctrl);
            QCOMPARE(notices.count(), 0);
            key(w.view(), QEvent::KeyPress, ctrl);
            key(w.view(), QEvent::KeyRelease, ctrl);
            QCOMPARE(notices.count(), 1);   // (the same state: a plain tap works)
            closePopup();
        }
        {
            WriteWindow w;
            pasteBold(w);
            QSignalSpy notices(w.view(), &PageView::notice);
            key(w.view(), QEvent::KeyPress, ctrl);
            QInputMethodEvent im(QStringLiteral("x"), {});
            QApplication::sendEvent(w.view(), &im);
            key(w.view(), QEvent::KeyRelease, ctrl);
            QCOMPARE(notices.count(), 0);
        }
        {
            // Down three times and Enter choose Keep Text Only, as one step.
            WriteWindow w;
            pasteBold(w);
            key(w.view(), QEvent::KeyPress, ctrl);
            key(w.view(), QEvent::KeyRelease, ctrl);
            QTRY_VERIFY(QApplication::activePopupWidget());
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            QVERIFY(menu);
            for (int i = 0; i < 3; ++i) QTest::keyClick(menu, Qt::Key_Down);
            QTest::keyClick(menu, Qt::Key_Return);
            QTRY_VERIFY(!QApplication::activePopupWidget());
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain some bold words"));
            QVERIFY(charFormatAtEnd(w).fontWeight() < QFont::DemiBold);
            QVERIFY(w.document()->undo());   // one Undo: before the paste
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain "));
        }
        // The key that opens them is one function, which tests can force: on a Mac it is the key named Control (Qt calls it Meta), and the name follows.
        {
            WriteWindow w;
            pasteBold(w);
            PageView::setPasteOptionsKeyForTest(Qt::Key_Meta);
            QSignalSpy notices(w.view(), &PageView::notice);
            key(w.view(), QEvent::KeyPress, Qt::Key_Control);
            key(w.view(), QEvent::KeyRelease, Qt::Key_Control);
            QCOMPARE(notices.count(), 0);
            key(w.view(), QEvent::KeyPress, Qt::Key_Meta);
            key(w.view(), QEvent::KeyRelease, Qt::Key_Meta);
            QCOMPARE(notices.count(), 1);
            QCOMPARE(PageView::pasteOptionsKeyName(), QStringLiteral("Control"));
            closePopup();
            PageView::setPasteOptionsKeyForTest(0);
            QCOMPARE(PageView::pasteOptionsKey(), ctrl);
        }
        // Esc ends the offer (and takes nothing back); the tap before it opened them, the tap after it does not.
        {
            WriteWindow w;
            pasteBold(w);
            const QString text = w.document()->story()->toPlainText();
            QSignalSpy notices(w.view(), &PageView::notice);
            key(w.view(), QEvent::KeyPress, ctrl);
            key(w.view(), QEvent::KeyRelease, ctrl);
            QCOMPARE(notices.count(), 1);
            closePopup();
            key(w.view(), QEvent::KeyPress, Qt::Key_Escape);
            QVERIFY(!w.view()->pasteOptionsAvailable());
            auto *button = w.view()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton"));
            QVERIFY(button && !button->isVisible());
            QCOMPARE(w.document()->story()->toPlainText(), text);
            key(w.view(), QEvent::KeyPress, ctrl);
            key(w.view(), QEvent::KeyRelease, ctrl);
            QCOMPARE(notices.count(), 1);
            QVERIFY(!w.view()->changeLastPaste(PageView::PasteKind::TextOnly));
        }
        // Esc with the table pen in hand ends the offer and puts the pen down, both.
        {
            WriteWindow w;
            pasteBold(w);
            w.view()->setTableTool(PageView::TableTool::Draw);
            key(w.view(), QEvent::KeyPress, Qt::Key_Escape);
            QVERIFY(!w.view()->pasteOptionsAvailable());
            QVERIFY(w.view()->tableTool() == PageView::TableTool::None);
        }
        // The button has a name and a description for a screen reader, and the description names the key.
        {
            WriteWindow w;
            pasteBold(w);
            auto *button = w.view()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton"));
            QVERIFY(button);
            QVERIFY(!button->accessibleName().isEmpty());
            QVERIFY(button->accessibleDescription().contains(PageView::pasteOptionsKeyName()));
        }
    }

    // A document that became read-only after the paste, or one changed after it, has no offer left: nothing is replaced.
    void aChoiceActsOnlyOnTheJustPastedRange()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("plain ")) + para(run("tail")))), QString());
        auto *mime = new QMimeData;
        mime->setHtml(QStringLiteral("<p>some <b>bold</b> words</p>"));
        QApplication::clipboard()->setMimeData(mime);
        QTextCursor c(w.document()->story());
        c.setPosition(6);
        w.view()->setCursor(c);
        w.view()->paste();
        QVERIFY(w.view()->pasteOptionsAvailable());
        const int end = w.view()->cursor().position();
        w.view()->setReadOnly(true);
        QVERIFY(!w.view()->pasteOptionsAvailable());
        const QString text = w.document()->story()->toPlainText();
        QVERIFY(!w.view()->changeLastPaste(PageView::PasteKind::TextOnly));
        QCOMPARE(w.document()->story()->toPlainText(), text);
        w.view()->setReadOnly(false);
        QVERIFY(w.view()->pasteOptionsAvailable());
        // An edit elsewhere, and the offer is gone, though the caret comes back to the paste's end.
        QTextCursor elsewhere(w.document()->story());
        elsewhere.movePosition(QTextCursor::End);
        elsewhere.insertText(QStringLiteral("!"));
        QTextCursor back(w.document()->story());
        back.setPosition(end);
        w.view()->setCursor(back);
        QVERIFY(!w.view()->pasteOptionsAvailable());
        QVERIFY(!w.view()->changeLastPaste(PageView::PasteKind::TextOnly));
        QVERIFY(w.document()->story()->toPlainText().endsWith(QStringLiteral("tail!")));
    }

    // Track Changes on: the change of mind leaves one insertion of the words, no deletion.
    void aChoiceWithTrackedChangesIsOneInsertion()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("plain ")), "<w:trackRevisions/>")), QString());
        QVERIFY(w.document()->trackChanges());
        auto *mime = new QMimeData;
        mime->setHtml(QStringLiteral("<p>some <b>bold</b> words</p>"));
        QApplication::clipboard()->setMimeData(mime);
        QTextCursor c(w.document()->story());
        c.movePosition(QTextCursor::End);
        w.view()->setCursor(c);
        w.view()->paste();
        QVERIFY(w.view()->changeLastPaste(PageView::PasteKind::TextOnly));
        QCOMPARE(w.document()->story()->toPlainText().remove(QChar(0xFFFC)), QStringLiteral("plain some bold words"));   // (the marks of the insertion are not words)
        const QByteArray xml = bodyXml(w.document()->toDocx());
        QCOMPARE(xml.count("<w:del "), 0);
        QCOMPARE(xml.count("<w:ins "), 1);
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText().remove(QChar(0xFFFC)), QStringLiteral("plain "));
        QCOMPARE(bodyXml(w.document()->toDocx()).count("<w:ins "), 0);
    }

    static QMimeData *rtfMime()
    {
        auto *mime = new QMimeData;
        mime->setData(QStringLiteral("text/rtf"), QByteArray("{\\rtf1\\ansi{\\fonttbl{\\f0 Arial;}}\\f0 plain \\b strong\\b0  words\\par}"));
        mime->setText(QStringLiteral("TEXTCOPY"));
        mime->setHtml(QStringLiteral("<p>HTMLCOPY</p>"));
        return mime;
    }

    static bool boldAt(WriteWindow &w, const QString &word)
    {
        const QTextDocument *s = w.document()->story();
        const int at = s->toPlainText().indexOf(word);
        QTextCursor c(const_cast<QTextDocument *>(s));
        c.setPosition(at + 1);
        return c.charFormat().fontWeight() >= QFont::DemiBold;
    }

    static void emptyWindow(WriteWindow &w)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(QByteArray()))), QString());
    }

    void formattedTextFromAnotherProgramPastesAsRtfThenHtmlThenText()
    {
        {   // RTF first, over the HTML and the text that come with it; its looks stay.
            WriteWindow w;
            emptyWindow(w);
            QApplication::clipboard()->setMimeData(rtfMime());
            w.view()->paste();
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain strong words"));
            QVERIFY(boldAt(w, QStringLiteral("strong")));
            QVERIFY(!boldAt(w, QStringLiteral("plain")));
            QVERIFY(w.view()->pasteOptionsAvailable());
            // The choices apply to it: keep text only, then merge formatting (which keeps the bold).
            QVERIFY(w.view()->changeLastPaste(jp::write::PageView::PasteKind::TextOnly));
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("TEXTCOPY"));
            QVERIFY(w.view()->changeLastPaste(jp::write::PageView::PasteKind::Merge));
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain strong words"));
            QVERIFY(w.view()->canPaste(jp::write::PageView::PasteKind::Rtf));
        }
        {   // one step of Undo
            WriteWindow w;
            emptyWindow(w);
            QApplication::clipboard()->setMimeData(rtfMime());
            w.view()->paste();
            QVERIFY(w.document()->undo());
            QCOMPARE(w.document()->story()->toPlainText(), QString());
            QVERIFY(!w.document()->canUndo());
        }
        {   // Without RTF: the HTML, then the text.
            WriteWindow w;
            emptyWindow(w);
            auto *mime = new QMimeData;
            mime->setText(QStringLiteral("TEXTCOPY"));
            mime->setHtml(QStringLiteral("<p>HTMLCOPY</p>"));
            QApplication::clipboard()->setMimeData(mime);
            QVERIFY(!w.view()->canPaste(jp::write::PageView::PasteKind::Rtf));
            w.view()->paste();
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("HTMLCOPY"));
        }
        {   // RTF that is not RTF is not read.
            WriteWindow w;
            emptyWindow(w);
            auto *mime = new QMimeData;
            mime->setData(QStringLiteral("text/rtf"), QByteArray("not rich text"));
            mime->setText(QStringLiteral("TEXTCOPY"));
            QApplication::clipboard()->setMimeData(mime);
            w.view()->paste();
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("TEXTCOPY"));
        }
    }

    void rtfIsReadFromEveryNameTheSystemsGiveItAndFromLinesEndedWithReturnAndLineFeed()
    {
        const QByteArray rtf("{\\rtf1\\ansi\r\n{\\fonttbl{\\f0 Arial;}}\r\n\\f0 plain \\b strong\\b0  words\\par}\r\n");
        for (const QString &name : {QStringLiteral("text/rtf"), QStringLiteral("application/rtf"), QStringLiteral("application/x-qt-windows-mime;value=\"Rich Text Format\"")}) {
            WriteWindow w;
            emptyWindow(w);
            auto *mime = new QMimeData;
            mime->setData(name, rtf);
            mime->setText(QStringLiteral("TEXTCOPY"));
            QApplication::clipboard()->setMimeData(mime);
            w.view()->paste();
            QVERIFY2(w.document()->story()->toPlainText() == QStringLiteral("plain strong words"), qPrintable(name));
            QVERIFY(boldAt(w, QStringLiteral("strong")));
        }
    }

    // A table with an RTF of its own beside it is formatted text of a word processor: the RTF is read first, as it always was. A spreadsheet (a format of its own, or its page's marks) is read from the page's table.
    void aTableWithRtfBesideItIsReadFromTheRtfUnlessItIsFromASpreadsheet()
    {
        const QString page = QStringLiteral("<html><body><table><tr><td>a</td><td>b</td></tr><tr><td>c</td><td>d</td></tr></table></body></html>");
        {
            WriteWindow w;
            emptyWindow(w);
            auto *mime = rtfMime();
            mime->setHtml(page);
            mime->setText(QStringLiteral("a\tb\nc\td\n"));
            QApplication::clipboard()->setMimeData(mime);
            pasteInWindow(w);
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("plain strong words"));
            QVERIFY(boldAt(w, QStringLiteral("strong")));
            QVERIFY(cellTexts(w).isEmpty());
        }
        for (const QString &how : {QStringLiteral("format"), QStringLiteral("mark")}) {
            WriteWindow w;
            emptyWindow(w);
            auto *mime = rtfMime();
            mime->setHtml(how == QLatin1String("mark") ? QString(page).replace(QStringLiteral("<td>a</td>"), QStringLiteral("<td sdval=\"1\">a</td>")) : page);
            mime->setText(QStringLiteral("a\tb\nc\td\n"));
            if (how == QLatin1String("format")) mime->setData(QStringLiteral("application/x-jeffcrunch-cells"), QByteArray("x"));
            QApplication::clipboard()->setMimeData(mime);
            pasteInWindow(w);
            QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
            QVERIFY2(!w.document()->story()->toPlainText().contains(QStringLiteral("strong")), qPrintable(how));
        }
    }

    // The box of Set Default Paste for spreadsheet cells keeps what it meant: As words (-1) gives words, a value that was never set is the table with its look, and Table is Match Destination.
    void theStoredChoiceForSpreadsheetCellsKeepsItsMeaning()
    {
        struct Restore { ~Restore() { jp::Settings::get().remove(QStringLiteral("edit/pasteDefaultCells")); } } restore;
        auto pasteWith = [&](const QVariant &stored) {
            if (stored.isValid()) jp::Settings::get().setValue(QStringLiteral("edit/pasteDefaultCells"), stored);
            else jp::Settings::get().remove(QStringLiteral("edit/pasteDefaultCells"));
            WriteWindow w;
            emptyWindow(w);
            if (!putCopy("crunch-copy", "styled-range")) return QStringList{QStringLiteral("no copy")};
            w.act(QStringLiteral("edit.paste"))->trigger();
            return QStringList{QString::number(cellTexts(w).size()), savedBody(w).contains("w:fill=\"13773A\"") ? QStringLiteral("look") : QStringLiteral("no look"), w.document()->story()->toPlainText().contains(QStringLiteral("Item\tQ1")) ? QStringLiteral("words") : QStringLiteral("no words")};
        };
        QCOMPARE(pasteWith(QVariant()), (QStringList{QStringLiteral("9"), QStringLiteral("look"), QStringLiteral("no words")}));        // never set
        QCOMPARE(pasteWith(99), (QStringList{QStringLiteral("9"), QStringLiteral("look"), QStringLiteral("no words")}));                // With their look
        QCOMPARE(pasteWith(-1), (QStringList{QStringLiteral("0"), QStringLiteral("no look"), QStringLiteral("words")}));   // As words, as it always was
        QCOMPARE(pasteWith(int(TablePaste::NewTable)), (QStringList{QStringLiteral("9"), QStringLiteral("no look"), QStringLiteral("no words")}));   // Table: the document's own style
    }

    // A table past the size a table is read from comes in as words, and the notice says so.
    void aTableTooLargeToPasteAsATableIsWordsAndSaysSo()
    {
        WriteWindow w;
        emptyWindow(w);
        QString html = QStringLiteral("<html><body><table>");
        const QString big(100000, QLatin1Char('w'));
        for (int i = 0; i < 22; ++i) html += QStringLiteral("<tr><td>") + big + QStringLiteral("</td><td>x</td></tr>");
        html += QStringLiteral("</table></body></html>");
        QVERIFY(html.size() > office::wml::kMostClipHtmlBytes);
        auto *mime = new QMimeData;
        mime->setHtml(html);
        mime->setText(QStringLiteral("a\tb\nc\td\n"));
        QApplication::clipboard()->setMimeData(mime);
        QStringList notices;
        QObject::connect(w.view(), &jp::write::PageView::notice, &w, [&](const QString &t) { notices << t; });
        pasteInWindow(w);
        QVERIFY(cellTexts(w).isEmpty());
        QVERIFY(!w.document()->story()->toPlainText().trimmed().isEmpty());
        QVERIFY(notices.join(QLatin1Char(' ')).contains(QStringLiteral("larger than JeffWrite pastes as a table")));
    }

    void htmlFromABrowserPastesFormattedAndKeepTextOnlyGivesTheWords()
    {
        WriteWindow w;
        emptyWindow(w);
        auto *mime = new QMimeData;
        mime->setHtml(QStringLiteral("<p>some <b>bold</b> words</p>"));
        mime->setText(QStringLiteral("PLAINCOPY"));
        QApplication::clipboard()->setMimeData(mime);
        w.view()->paste();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("some bold words"));
        QVERIFY(boldAt(w, QStringLiteral("bold")));
        QVERIFY(w.view()->changeLastPaste(jp::write::PageView::PasteKind::TextOnly));
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("PLAINCOPY"));
        QApplication::clipboard()->setMimeData([] { auto *m = new QMimeData; m->setHtml(QStringLiteral("<p>one <i>step</i></p>")); return m; }());
        WriteWindow one;
        emptyWindow(one);
        one.view()->paste();
        QVERIFY(one.document()->undo());
        QCOMPARE(one.document()->story()->toPlainText(), QString());
        QVERIFY(!one.document()->canUndo());
    }

    void pastedHtmlNeverReadsAFileOffTheDiskAndIsHeldToItsSize()
    {
        QTemporaryDir dir;
        QImage image(4, 4, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString png = dir.filePath(QStringLiteral("secret.png"));
        QVERIFY(image.save(png));
        const QString html = QStringLiteral("<p>x<img src=\"%1\">y<img src='file:///etc/hostname'>z<span style=\"background:url(%1)\">w</span><img src=\"https://example.com/a.png\"></p>").arg(QUrl::fromLocalFile(png).toString());
        const QString safe = jp::write::safeClipHtml(html);
        QVERIFY(!safe.contains(QStringLiteral("file:")));
        QVERIFY(safe.contains(QStringLiteral("https://example.com/a.png")));
        QVERIFY(jp::write::safeClipHtml(QStringLiteral("<img src=\"data:image/png;base64,AAAA\">")).contains(QStringLiteral("data:image")));
        // (an allowed address in another attribute, or a second src, does not let a file through)
        for (const QString &tricky : {QStringLiteral("<img data-src=\"https://example.com/a.png\" src=\"file:///etc/hostname\">"),
                                      QStringLiteral("<img src=\"https://example.com/a.png\" src=\"file:///etc/hostname\">"),
                                      QStringLiteral("<img xsrc=\"https://example.com/a.png\" src='file:///etc/hostname'>"),
                                      QStringLiteral("<table data-background=\"https://example.com/a.png\" background=\"file:///etc/hostname\"><tr><td>x</td></tr></table>")})
            QVERIFY2(!jp::write::safeClipHtml(tricky).contains(QStringLiteral("file:")), qPrintable(tricky));
        WriteWindow w;
        emptyWindow(w);
        auto *mime = new QMimeData;
        mime->setHtml(html);
        QApplication::clipboard()->setMimeData(mime);
        w.view()->paste();
        int images = 0;
        for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QString name = it.fragment().charFormat().toImageFormat().name();
                if (it.fragment().charFormat().isImageFormat() && name.startsWith(QStringLiteral("file:"))) ++images;
            }
        QCOMPARE(images, 0);
        // over the limit: the words are used, the HTML is not parsed
        WriteWindow big;
        emptyWindow(big);
        auto *large = new QMimeData;
        large->setHtml(QStringLiteral("<p>HTMLCOPY") + QString(int(jp::write::kMostPastedHtml), QLatin1Char(' ')) + QStringLiteral("</p>"));
        large->setText(QStringLiteral("TEXTCOPY"));
        QApplication::clipboard()->setMimeData(large);
        big.view()->paste();
        QCOMPARE(big.document()->story()->toPlainText(), QStringLiteral("TEXTCOPY"));
    }

    void askingWhetherAPasteIsPossibleReadsNothing()
    {
        WriteWindow w;
        emptyWindow(w);
        auto *mime = new CountingMime;
        mime->setData(QStringLiteral("text/rtf"), QByteArray("{\\rtf1 abc}"));
        mime->setText(QStringLiteral("TEXTCOPY"));
        mime->setHtml(QStringLiteral("<p>HTMLCOPY</p>"));
        QApplication::clipboard()->setMimeData(mime);
        mime->reads = 0;
        using Kind = jp::write::PageView::PasteKind;
        for (Kind k : {Kind::Keep, Kind::Merge, Kind::TextOnly, Kind::Html, Kind::Rtf, Kind::Picture}) w.view()->canPaste(k);
        QCOMPARE(mime->reads, 0);
        w.view()->paste();
        QVERIFY(mime->reads > 0);
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("abc"));
    }

    void rtfOnTheClipboardIsReadOnlyUpToSixteenMegabytes()
    {
        auto big = [](qint64 bytes) {
            const QByteArray head("{\\rtf1\\ansi big text{\\*\\pad "), tail("}}");
            const QByteArray rtf = head + QByteArray(int(bytes - head.size() - tail.size()), 'a') + tail;
            auto *mime = new QMimeData;
            mime->setData(QStringLiteral("text/rtf"), rtf);
            mime->setText(QStringLiteral("TEXTCOPY"));
            return mime;
        };
        {
            WriteWindow w;
            emptyWindow(w);
            QApplication::clipboard()->setMimeData(big(jp::write::kMostPastedRtf));
            w.view()->paste();
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("big text"));
        }
        {
            WriteWindow w;
            emptyWindow(w);
            QApplication::clipboard()->setMimeData(big(jp::write::kMostPastedRtf + 1));
            w.view()->paste();
            QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("TEXTCOPY"));
        }
    }

    // The Paste Options of a list and of cells, open, as pictures for the docs (only with JW_SHOT_DIR: a folder).
    // ---- cells copied in a spreadsheet are a table in the document, with the look the copy gave them
    // The copy of tests/data/crunch-copy (made by JeffCrunch's test of the same range) or of tests/data/other-suite-copy, as the clipboard holds it: the HTML and the words.
    static bool putCopy(const char *folder, const char *name)
    {
        auto read = [&](const char *ext) {
            QFile f(QStringLiteral(JW_SOURCE_DIR "/tests/data/") + QLatin1String(folder) + QLatin1Char('/') + QLatin1String(name) + QLatin1String(ext));
            return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
        };
        const QString html = read(".html"), text = read(".txt").replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        if (html.isEmpty() || text.isEmpty()) return false;
        auto *mime = new QMimeData;
        mime->setHtml(html);
        mime->setText(text);
        QApplication::clipboard()->setMimeData(mime);
        return true;
    }

    static QStringList optionsOf(WriteWindow &w)
    {
        QMenu *menu = nullptr;
        openOptions(w, &menu);
        QStringList names;
        for (QAction *a : menu->actions())
            if (!a->isSeparator()) names << a->text();
        menu->close();
        return names;
    }

    static void chooseInOptions(WriteWindow &w, const QString &name)
    {
        QMenu *menu = nullptr;
        openOptions(w, &menu);
        for (QAction *a : menu->actions())
            if (a->text() == name) {
                a->trigger();
                menu->close();
                return;
            }
        menu->close();
        QFAIL(qPrintable(QStringLiteral("no choice named ") + name));
    }

    static QByteArray savedBody(WriteWindow &w) { return bodyXml(w.document()->toDocx()); }

    // The window's own Ctrl+V on an empty paragraph.
    static void pasteInWindow(WriteWindow &w)
    {
        w.act(QStringLiteral("edit.paste"))->trigger();
    }

    void aPlainPasteOfCellsCopiedInJeffCrunchIsATableWithTheLookOfTheCells()
    {
        WriteWindow w;
        emptyWindow(w);
        QVERIFY(putCopy("crunch-copy", "styled-range"));
        pasteInWindow(w);
        QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("Item"), QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Rent"), QStringLiteral("$1,234.50"), QStringLiteral("$99.00"), QStringLiteral("Food"), QStringLiteral("$5.00"), QStringLiteral("$7.00")}));
        const QByteArray xml = savedBody(w);
        QCOMPARE(int(xml.count("<w:tbl>")), 1);
        QCOMPARE(int(xml.count("<w:tr>")), 3);
        QCOMPARE(int(xml.count("w:fill=\"13773A\"")), 3);       // the heading's three cells
        QCOMPARE(int(xml.count("w:fill=\"E2F0E6\"")), 1);       // B3
        QVERIFY(xml.count("<w:b/>") >= 3);
        QVERIFY(xml.contains("<w:sz w:val=\"28\"/>"));
        QVERIFY(xml.contains("<w:color w:val=\"FFFFFF\"/>"));
        QVERIFY(xml.contains("<w:color w:val=\"C00000\"/>"));
        QVERIFY(xml.contains("Georgia"));
        QVERIFY(xml.contains("<w:i/>"));
        QVERIFY(xml.contains("<w:u w:val=\"single\"/>"));
        QVERIFY(xml.count("<w:jc w:val=\"center\"/>") >= 4);
        QVERIFY(xml.contains("<w:tcBorders>") && xml.contains("<w:bottom "));
        // one step of Undo, and Redo puts it back
        QVERIFY(w.document()->undo());
        QCOMPARE(cellTexts(w), QStringList());
        QVERIFY(!w.document()->canUndo());
        QVERIFY(w.document()->redo());
        QCOMPARE(cellTexts(w).size(), 9);
        QVERIFY(savedBody(w).contains("w:fill=\"13773A\""));
    }

    void thePasteOptionsOfAStyledTableAreKeepSourceFormattingMatchDestinationAndKeepTextOnly()
    {
        WriteWindow w;
        emptyWindow(w);
        QVERIFY(putCopy("crunch-copy", "styled-range"));
        pasteInWindow(w);
        QVERIFY(w.view()->pasteOptionsAvailable());
        QCOMPARE(optionsOf(w), (QStringList{QStringLiteral("Keep Source Formatting"), QStringLiteral("Match Destination Table Style"), QStringLiteral("Merge Formatting"), QStringLiteral("Keep Text Only"), QStringLiteral("Picture of the Cells")}));
        // Match Destination Table Style: the cells' words in the table the document's own style gives
        chooseInOptions(w, QStringLiteral("Match Destination Table Style"));
        QCOMPARE(cellTexts(w).size(), 9);
        QVERIFY(!savedBody(w).contains("w:fill=\"13773A\""));
        QVERIFY(!savedBody(w).contains("<w:sz w:val=\"28\"/>"));
        QCOMPARE(optionsOf(w), (QStringList{QStringLiteral("Keep Source Formatting"), QStringLiteral("Match Destination Table Style"), QStringLiteral("Merge Formatting"), QStringLiteral("Keep Text Only"), QStringLiteral("Picture of the Cells")}));
        // Keep Text Only: the words, tab separated, as ever
        chooseInOptions(w, QStringLiteral("Keep Text Only"));
        QCOMPARE(cellTexts(w), QStringList());
        QVERIFY(w.document()->story()->toPlainText().startsWith(QStringLiteral("Item\tQ1\tQ2")));
        // and back to the look the copy had
        chooseInOptions(w, QStringLiteral("Keep Source Formatting"));
        QCOMPARE(cellTexts(w).size(), 9);
        QVERIFY(savedBody(w).contains("w:fill=\"13773A\""));
        // each choice was one step in the end: Undo goes back to the empty document
        QVERIFY(w.document()->undo());
        QCOMPARE(cellTexts(w), QStringList());
        QVERIFY(w.document()->story()->toPlainText().trimmed().isEmpty());
    }

    // Cells as a spreadsheet copies them, built here: a heading with a fill, a border, a font, and bold white words, and a number as it was shown.
    static QString styledCellsHtml(int rows = 2, int columns = 2, const QString &word = QStringLiteral("$1,234.50"))
    {
        QString html = QStringLiteral("<html><body><table style=\"border-collapse:collapse\">");
        for (int r = 0; r < rows; ++r) {
            html += QStringLiteral("<tr>");
            for (int c = 0; c < columns; ++c) {
                if (r == 0)
                    html += QStringLiteral("<td style=\"background:#13773A;color:#FFFFFF;font-weight:bold;font-family:Georgia;border:1px solid #C00000\">") + QStringLiteral("H%1").arg(c) + QStringLiteral("</td>");
                else
                    html += QStringLiteral("<td style=\"border:1px solid #000000;text-align:right\">") + word + QStringLiteral("</td>");
            }
            html += QStringLiteral("</tr>");
        }
        return html + QStringLiteral("</table></body></html>");
    }

    static void putStyledCells(int rows = 2, int columns = 2, const QString &word = QStringLiteral("$1,234.50"), const QImage &beside = QImage())
    {
        auto *mime = new QMimeData;
        mime->setHtml(styledCellsHtml(rows, columns, word));
        QString text;
        for (int r = 0; r < rows; ++r) {
            QStringList row;
            for (int c = 0; c < columns; ++c) row << (r == 0 ? QStringLiteral("H%1").arg(c) : word);
            text += row.join(QLatin1Char('\t')) + QLatin1Char('\n');
        }
        mime->setText(text);
        if (!beside.isNull()) mime->setImageData(beside);
        QApplication::clipboard()->setMimeData(mime);
    }

    void keepSourceFormattingKeepsTheFillsBordersFontsAndNumberTextOfTheSourceCells()
    {
        ClipboardRestore restore;
        WriteWindow w;
        emptyWindow(w);
        putStyledCells();
        pasteInWindow(w);
        QVERIFY(w.view()->pasteOptionsAvailable());
        auto looksKept = [&] {
            const QByteArray xml = savedBody(w);
            return cellTexts(w) == QStringList{QStringLiteral("H0"), QStringLiteral("H1"), QStringLiteral("$1,234.50"), QStringLiteral("$1,234.50")} && xml.count("w:fill=\"13773A\"") == 2 && xml.contains("<w:tcBorders>") && xml.contains("C00000") &&
                   xml.contains("Georgia") && xml.contains("<w:b/>") && xml.contains("<w:color w:val=\"FFFFFF\"/>");
        };
        QVERIFY(looksKept());
        // Match Destination Table Style gives the look up; Keep Source Formatting brings it back, in one step each.
        chooseInOptions(w, QStringLiteral("Match Destination Table Style"));
        QVERIFY(!looksKept());
        QVERIFY(!savedBody(w).contains("w:fill=\"13773A\""));
        chooseInOptions(w, QStringLiteral("Keep Source Formatting"));
        QVERIFY(looksKept());
        QVERIFY(w.document()->undo());
        QVERIFY(!w.document()->canUndo());
        QCOMPARE(cellTexts(w), QStringList());
    }

    void thePictureOfTheCellsIsOnePictureInOneStepOfUndoAndTrackedWhenChangesAre()
    {
        ClipboardRestore restore;
        auto pictures = [](WriteWindow &w) { return int(savedBody(w).count("<w:drawing ")); };
        {
            WriteWindow w;
            emptyWindow(w);
            putStyledCells();
            QTRY_VERIFY(w.act(QStringLiteral("edit.pasteTablePicture"))->isEnabled());
            QCOMPARE(w.act(QStringLiteral("edit.pasteTablePicture"))->text(), QStringLiteral("Picture of the Cells"));
            w.act(QStringLiteral("edit.pasteTablePicture"))->trigger();
            QCOMPARE(pictures(w), 1);
            QCOMPARE(cellTexts(w), QStringList());
            QVERIFY(!savedBody(w).contains("<w:ins "));
            QVERIFY(w.document()->undo());
            QCOMPARE(pictures(w), 0);
            QVERIFY(!w.document()->canUndo());
            QVERIFY(w.document()->redo());
            QCOMPARE(pictures(w), 1);
            // The Paste Options button offers it after a paste of the cells, and the choice is one step too.
            QVERIFY(w.document()->undo());
            pasteInWindow(w);
            QVERIFY(optionsOf(w).contains(QStringLiteral("Picture of the Cells")));
            chooseInOptions(w, QStringLiteral("Picture of the Cells"));
            QCOMPARE(pictures(w), 1);
            QCOMPARE(cellTexts(w), QStringList());
            QVERIFY(w.document()->undo());
            QCOMPARE(pictures(w), 0);
            QVERIFY(!w.document()->canUndo());
        }
        {   // with Track Changes on, the picture is an insertion, as a pasted picture is
            WriteWindow w;
            emptyWindow(w);
            w.document()->setTrackChanges(true);
            putStyledCells();
            w.act(QStringLiteral("edit.pasteTablePicture"))->trigger();
            QCOMPARE(pictures(w), 1);
            QVERIFY(savedBody(w).contains("<w:ins "));
        }
        {   // the picture the copy carries beside the cells is the one that goes in
            WriteWindow w;
            emptyWindow(w);
            QImage beside(7, 5, QImage::Format_ARGB32);
            beside.fill(Qt::red);
            putStyledCells(2, 2, QStringLiteral("1"), beside);
            w.act(QStringLiteral("edit.pasteTablePicture"))->trigger();
            QCOMPARE(pictures(w), 1);
            QVERIFY(savedBody(w).contains("<wp:extent cx=\"66675\" cy=\"47625\"/>"));
        }
    }

    void thePictureOfTheCellsIsNotOfferedForPlainText()
    {
        ClipboardRestore restore;
        WriteWindow w;
        emptyWindow(w);
        auto *mime = new QMimeData;
        mime->setText(QStringLiteral("just some words\nand a second line"));
        QApplication::clipboard()->setMimeData(mime);
        QTRY_VERIFY(!w.act(QStringLiteral("edit.pasteTablePicture"))->isEnabled());
        QVERIFY(!w.view()->canPasteCellsAsPicture());
        w.act(QStringLiteral("edit.pasteTablePicture"))->trigger();
        QCOMPARE(int(savedBody(w).count("<w:drawing ")), 0);
        pasteInWindow(w);
        QVERIFY(!optionsOf(w).contains(QStringLiteral("Picture of the Cells")));
        // with cells it is there
        putStyledCells();
        QTRY_VERIFY(w.act(QStringLiteral("edit.pasteTablePicture"))->isEnabled());
        QVERIFY(w.view()->canPasteCellsAsPicture());
    }

    void aVeryLargeRangeMakesAPictureNoLargerThanTheLimit()
    {
        ClipboardRestore restore;
        const QString word = QStringLiteral("wwwwwwwwwwww");
        const int rows = office::wml::kMostClipRows, columns = office::wml::kMostClipColumns;
        WriteWindow w;
        emptyWindow(w);
        QStringList lines;
        for (int r = 0; r < rows; ++r) lines << QStringList(columns, word).join(QLatin1Char('|'));
        putCells(lines);
        const QMimeData *mime = QApplication::clipboard()->mimeData();
        const auto cells = office::wml::clipTable(mime->html(), mime->text());
        QVERIFY(cells.has_value());
        bool shrunk = false;
        const QImage image = jp::write::cellsPicture(mime->html(), *cells, &shrunk);
        QVERIFY(!image.isNull());
        QVERIFY(qint64(image.width()) * image.height() <= jp::write::kMostCellsPicturePixels);
        QVERIFY(image.width() <= jp::write::kMostPictureSide && image.height() <= jp::write::kMostPictureSide);
        QVERIFY(shrunk);   // (the range is more than the limit at its natural size: it is drawn smaller, whole)
        // through the window: one picture goes in
        QTRY_VERIFY(w.act(QStringLiteral("edit.pasteTablePicture"))->isEnabled());
        QStringList notices;
        QObject::connect(w.view(), &jp::write::PageView::notice, &w, [&](const QString &t) { notices << t; });
        w.act(QStringLiteral("edit.pasteTablePicture"))->trigger();
        QVERIFY2(savedBody(w).count("<w:drawing ") == 1, qPrintable(notices.join(QLatin1Char('|'))));
        QVERIFY(w.document()->undo());
        QVERIFY(!w.document()->canUndo());
    }

    void aPlainPasteOfCellsOfTheOtherSuiteKeepsJoinedCellsFontsAndColumnWidths()
    {
        WriteWindow w;
        emptyWindow(w);
        QVERIFY(putCopy("other-suite-copy", "small-sheet"));
        pasteInWindow(w);
        QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("Quarterly totals"), QStringLiteral("Item"), QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Rent"), QStringLiteral("$1,234.50"), QStringLiteral("$99.00")}));
        const QByteArray xml = savedBody(w);
        QVERIFY(xml.contains("<w:gridSpan w:val=\"3\"/>"));
        QVERIFY(xml.contains("<w:gridCol w:w=\"1941\"/>"));   // 115 pixels, in twentieths of a point, and the cell's two margins
        QCOMPARE(int(xml.count("<w:gridCol w:w=\"1371\"/>")), 2);   // 77 pixels
        QVERIFY(xml.contains("Georgia"));
        QVERIFY(xml.contains("w:fill=\"E2F0E6\""));
        QVERIFY(xml.contains("<w:vAlign w:val=\"center\"/>"));
        QVERIFY(xml.count("<w:i/>") >= 2);
        QVERIFY(xml.contains("<w:jc w:val=\"right\"/>"));
        QVERIFY(w.document()->undo());
        QCOMPARE(cellTexts(w), QStringList());
    }

    void aPageWithWordsAndATableIsPastedAsWordsAndATableAndTheTableKeepsItsLook()
    {
        WriteWindow w;
        emptyWindow(w);
        auto *mime = new QMimeData;
        mime->setHtml(QStringLiteral("<html><body><p>Results of <b>June</b></p><table border=\"1\"><tr><th>Name</th><td bgcolor=\"#FFFF00\" colspan=\"2\">joined</td></tr><tr><td>a</td><td>b</td><td>c</td></tr></table><p>That is all.</p></body></html>"));
        mime->setText(QStringLiteral("Results of June\nName\tjoined\na\tb\tc\nThat is all."));
        QApplication::clipboard()->setMimeData(mime);
        pasteInWindow(w);
        QCOMPARE(cellTexts(w), (QStringList{QStringLiteral("Name"), QStringLiteral("joined"), QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
        const QString text = w.document()->story()->toPlainText();
        QVERIFY(text.startsWith(QStringLiteral("Results of June")));
        QVERIFY(text.contains(QStringLiteral("That is all.")));
        QVERIFY(boldAt(w, QStringLiteral("June")));
        const QByteArray xml = savedBody(w);
        QVERIFY(xml.contains("w:fill=\"FFFF00\""));
        QVERIFY(xml.contains("<w:gridSpan w:val=\"2\"/>"));
        QVERIFY(w.document()->undo());
        QCOMPARE(cellTexts(w), QStringList());
        QVERIFY(!w.document()->canUndo());
    }

    void inATableThePlainPasteOfStyledCellsIsStillTheWordsAndTheChoicesApply()
    {
        WriteWindow w;
        tableWindow(w);
        QVERIFY(putCopy("crunch-copy", "styled-range"));
        const int parses = office::wml::clipLookParses();
        pasteInWindow(w);
        QCOMPARE(office::wml::clipLookParses(), parses);
        QCOMPARE(count(w, "<w:tbl>"), 1);
        QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("Item\tQ1")));
        QVERIFY(!savedBody(w).contains("w:fill=\"13773A\""));
        QVERIFY(!w.view()->lastPasteWasCells());
    }

    // The Paste Special list: the table that keeps its look is Keep Source Formatting, and the words' table Match Destination Table Style.
    void pasteSpecialListsTheStyledTableByTheWordsOfThePasteOptions()
    {
        WriteWindow w;
        emptyWindow(w);
        QVERIFY(putCopy("crunch-copy", "styled-range"));
        QStringList names;
        int found = 0;
        auto *timer = new QTimer(&w);
        timer->setInterval(20);
        QObject::connect(timer, &QTimer::timeout, &w, [&] {
            auto *dlg = w.findChild<QDialog *>(QStringLiteral("pasteSpecialDialog"));
            if (!dlg) return;
            auto *list = dlg->findChild<QListWidget *>(QStringLiteral("pasteChoices"));
            for (int i = 0; i < list->count(); ++i) names << list->item(i)->text();
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->text() == QStringLiteral("Keep Source Formatting")) found = i;
            list->setCurrentRow(found);
            dlg->accept();
        });
        timer->start();
        w.act(QStringLiteral("edit.pasteSpecial"))->trigger();
        timer->stop();
        QVERIFY(names.contains(QStringLiteral("Keep Source Formatting")));
        QVERIFY(names.contains(QStringLiteral("Match Destination Table Style")));
        QVERIFY(!names.contains(QStringLiteral("Formatted text")));
        QCOMPARE(cellTexts(w).size(), 9);
        QVERIFY(savedBody(w).contains("w:fill=\"13773A\""));
    }

    void theTableAndItsLookStayWhenTheDocumentIsSavedAsDocxOrOdtAndOpenedAgain()
    {
        WriteWindow w;
        emptyWindow(w);
        QVERIFY(putCopy("other-suite-copy", "small-sheet"));
        pasteInWindow(w);
        QCOMPARE(cellTexts(w).size(), 7);
        auto check = [&](const QByteArray &xml, const char *what) {
            QVERIFY2(xml.contains("w:fill=\"E2F0E6\""), what);
            QVERIFY2(xml.contains("Georgia"), what);
            QVERIFY2(xml.contains("<w:gridSpan w:val=\"3\"/>"), what);
            QVERIFY2(xml.contains("<w:i/>"), what);
            QVERIFY2(xml.contains("<w:bottom "), what);
            QVERIFY2(xml.contains("<w:vAlign w:val=\"center\"/>"), what);
        };
        const QByteArray docx = w.document()->toDocx();
        QString error;
        auto again = WriteDoc::fromDocx(docx, &error);
        QVERIFY2(again, qPrintable(error));
        check(bodyXml(again->toDocx()), "docx");
        QStringList notes;
        const QByteArray odt = w.document()->toOdt(&error, &notes);
        QVERIFY2(!odt.isEmpty(), qPrintable(error));
        auto fromOdt = WriteDoc::fromOdt(odt, &error);
        QVERIFY2(fromOdt, qPrintable(error));
        check(bodyXml(fromOdt->toDocx()), "odt");
    }

    // Nothing a pasted page names is fetched: a picture, a link, a style sheet, and a background that name this machine's own port are never connected to (and a counted probe shows the check can see one).
    void nothingAPastedTableNamesIsFetchedAndScriptsAreIgnored()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const QString base = QStringLiteral("http://127.0.0.1:") + QString::number(server.serverPort());
        WriteWindow w;
        emptyWindow(w);
        auto *mime = new QMimeData;
        mime->setHtml(QStringLiteral("<html><head><link rel=\"stylesheet\" href=\"%1/s.css\"><script src=\"%1/x.js\">alert(1)</script></head><body onload=\"alert(2)\"><table background=\"%1/b.png\">"
                                     "<tr><td style=\"background:url(%1/c.png)\" onclick=\"alert(3)\"><img src=\"%1/p.png\">pic<a href=\"%1/l\">link</a></td><td>b</td></tr></table></body></html>").arg(base));
        mime->setText(QStringLiteral("pic link\tb\n"));
        QApplication::clipboard()->setMimeData(mime);
        QStringList told;
        w.setNotifier([&](const QString &, const QString &text) { told << text; });
        QStringList notices;
        QObject::connect(w.view(), &jp::write::PageView::notice, &w, [&](const QString &t) { notices << t; });
        pasteInWindow(w);
        QCOMPARE(cellTexts(w).size(), 2);
        QVERIFY(cellTexts(w).first().contains(QStringLiteral("link")));
        QVERIFY(!w.document()->story()->toPlainText().contains(QStringLiteral("alert")));
        QTest::qWait(200);
        QVERIFY(!server.hasPendingConnections());
        // (a picture in a cell is left out, and the paste says so)
        QVERIFY(notices.join(QLatin1Char(' ')).contains(QStringLiteral("Pictures in the pasted cells were left out.")));
        // the probe: a real connection is seen
        QTcpSocket probe;
        probe.connectToHost(QHostAddress::LocalHost, server.serverPort());
        QVERIFY(server.waitForNewConnection(2000));
    }

    // A hostile clipboard (more cells than a table may have, a style on every cell, tables nested deeper than a page could hold) is cut at its limits through the window's paste: counted work, one parse, one step.
    void aHostileHtmlTableIsCutAtItsLimitsThroughThePaste()
    {
        WriteWindow w;
        emptyWindow(w);
        QString html = QStringLiteral("<html><body><table>");
        for (int r = 0; r < office::wml::kMostClipRows + 30; ++r) {
            html += QStringLiteral("<tr>");
            for (int c = 0; c < 8; ++c) html += QStringLiteral("<td style=\"background:#aabbcc;font-weight:bold;border:1px solid #000000\">x</td>");
            html += QStringLiteral("</tr>");
        }
        html += QStringLiteral("</table></body></html>");
        auto *mime = new QMimeData;
        mime->setHtml(html);
        mime->setText(QStringLiteral("x\tx\nx\tx\n"));
        QApplication::clipboard()->setMimeData(mime);
        QStringList notices;
        QObject::connect(w.view(), &jp::write::PageView::notice, &w, [&](const QString &t) { notices << t; });
        const int parses = office::wml::clipLookParses();
        pasteInWindow(w);
        QCOMPARE(office::wml::clipLookParses(), parses + 1);
        QCOMPARE(cellTexts(w).size(), office::wml::kMostClipRows * 8);
        QVERIFY(notices.join(QLatin1Char(' ')).contains(QStringLiteral("Some of the pasted cells were left out")));
        QVERIFY(w.document()->undo());
        QCOMPARE(cellTexts(w), QStringList());
        QVERIFY(!w.document()->canUndo());
        // tables inside tables, a hundred deep, and a table of one cell: bounded, and the page's words are not lost
        QString deep;
        for (int i = 0; i < 100; ++i) deep += QStringLiteral("<table><tr><td>d</td><td>");
        deep += QStringLiteral("core");
        for (int i = 0; i < 100; ++i) deep += QStringLiteral("</td></tr></table>");
        auto *m2 = new QMimeData;
        m2->setHtml(deep);
        m2->setText(QStringLiteral("d\tcore\n"));
        QApplication::clipboard()->setMimeData(m2);
        pasteInWindow(w);
        QVERIFY(count(w, "<w:tbl>") >= 1 && count(w, "<w:tbl>") <= office::wml::kMaxTableDepth);
        QVERIFY(w.document()->undo());
        QCOMPARE(cellTexts(w), QStringList());
    }

    // The widths (twentieths of a point) of the columns of the first table the document saves.
    static QVector<int> gridOf(WriteWindow &w)
    {
        QVector<int> out;
        const QByteArray xml = savedBody(w);
        const qsizetype end = xml.indexOf("</w:tblGrid>");
        for (qsizetype at = xml.indexOf("<w:gridCol w:w=\""); at >= 0 && at < end; at = xml.indexOf("<w:gridCol w:w=\"", at + 1)) out << xml.mid(at + 16, xml.indexOf('"', at + 16) - at - 16).toInt();
        return out;
    }

    static QString columnsPage(const QStringList &widths)
    {
        QString h = QStringLiteral("<html><body><table>");
        for (const QString &w : widths) h += QStringLiteral("<colgroup width=\"") + w + QStringLiteral("\"></colgroup>");
        h += QStringLiteral("<tr>");
        for (int i = 0; i < widths.size(); ++i) h += QStringLiteral("<td>c") + QString::number(i) + QStringLiteral("</td>");
        return h + QStringLiteral("</tr><tr><td>a</td><td>b</td><td>c</td></tr></table></body></html>");
    }

    // A pasted table fits the text width of the place it lands in (A4 and Letter, wide margins, a column of a two-column page), keeps the proportions of its columns, and a narrow copy keeps its natural width.
    void aPastedTableFitsTheTextWidthOfWhereItLands()
    {
        struct Place { const char *name; QByteArray sect; int width; };
        const QByteArray tail = "<w:cols w:space=\"720\"/></w:sectPr>";
        const QVector<Place> places = {
            {"letter", "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>" + tail, 9360},
            {"a4 1.25 inch margins", "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:pgMar w:top=\"1440\" w:right=\"1800\" w:bottom=\"1440\" w:left=\"1800\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>" + tail, 8306},
            {"letter 2.25 inch margins", "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"3240\" w:bottom=\"1440\" w:left=\"3240\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>" + tail, 5760},
            {"two columns", "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/><w:cols w:num=\"2\" w:space=\"720\"/></w:sectPr>", 4320},
        };
        for (const Place &place : places) {
            const QByteArray what = place.name;
            // wider than the place, three columns of 3:1:1 (a page's own widths)
            {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocx(para(QByteArray()) + place.sect)), QString());
                auto *mime = new QMimeData;
                mime->setHtml(columnsPage({QStringLiteral("900"), QStringLiteral("300"), QStringLiteral("300")}));
                mime->setText(QStringLiteral("c0\tc1\tc2\na\tb\tc\n"));
                QApplication::clipboard()->setMimeData(mime);
                pasteInWindow(w);
                const QVector<int> grid = gridOf(w);
                QCOMPARE(grid.size(), 3);
                const int sum = grid[0] + grid[1] + grid[2];
                QVERIFY2(sum <= place.width && sum >= place.width - 3, what + " " + QByteArray::number(sum));
                // (the columns keep their proportions: 900 and 300 pixels of words, and each cell's two margins of 216)
                QVERIFY2(std::abs(qint64(grid[0]) * 4716 - qint64(grid[1]) * 13716) <= 13716 * 3 && std::abs(grid[1] - grid[2]) <= 1, what);
            }
            // a narrow copy with no widths of its own stays at its natural width
            {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocx(para(QByteArray()) + place.sect)), QString());
                auto *mime = new QMimeData;
                mime->setHtml(QStringLiteral("<table><tr><td>a</td><td>b</td></tr><tr><td>c</td><td>d</td></tr></table>"));
                mime->setText(QStringLiteral("a\tb\nc\td\n"));
                QApplication::clipboard()->setMimeData(mime);
                pasteInWindow(w);
                const QVector<int> grid = gridOf(w);
                QCOMPARE(grid.size(), 2);
                QVERIFY2(grid[0] + grid[1] <= place.width && grid[0] + grid[1] == 2 * std::min(2160, place.width / 2), what);
            }
        }
    }

    // Where a table can't be made (a header, a footer, a footnote) the cells arrive as the words: a row to a paragraph, tabs between the cells, no look that hides them.
    void aStyledTablePastedInAHeaderFooterOrNoteIsRowsOfTabWords()
    {
        for (const QByteArray where : {QByteArray("header"), QByteArray("footer"), QByteArray("note")}) {
            WriteWindow w;
            emptyWindow(w);
            QVERIFY(putCopy("crunch-copy", "styled-range"));
            if (where == "header") {
                QVERIFY(w.view()->enterHeaderFooter(0, false, true));
            } else if (where == "footer") {
                QVERIFY(w.view()->enterHeaderFooter(0, true, true));
            } else {
                QTextCursor c(w.document()->story());
                c.setPosition(0);
                QVERIFY(insertFootnote(*w.document(), c));
                QVERIFY(w.view()->enterFootnote(w.document()->citedFootnotes().last()));
            }
            QTextDocument *target = w.view()->cursor().document();
            QVERIFY2(target != w.document()->story(), where.constData());
            pasteInWindow(w);
            const QString text = target->toPlainText();
            QVERIFY2(text.contains(QStringLiteral("Item\tQ1\tQ2\nRent\t$1,234.50\t$99.00\nFood\t$5.00\t$7.00")), (where + ": " + text.toUtf8()).constData());
            QVERIFY2(cellTexts(w).isEmpty() && count(w, "<w:tbl>") == 0, where.constData());
            // (no white words without a fill: the first row's look is not carried to words)
            for (QTextBlock b = target->begin(); b.isValid(); b = b.next())
                for (auto it = b.begin(); !it.atEnd(); ++it) QVERIFY2(it.fragment().charFormat().foreground().color() != QColor(Qt::white), where.constData());
            QVERIFY2(!w.view()->pasteOptionsAvailable() || !optionsOf(w).contains(QStringLiteral("Match Destination Table Style")), where.constData());
        }
    }

    // The picture of the styled range of tests/data/crunch-copy pasted in a window, with its Paste Options (JW_SHOT_DIR names the folder).
    void pictureOfThePastedStyledRange()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR names no folder");
        jp::applyUiTheme(1);
        {
            WriteWindow w;
            emptyWindow(w);
            w.resize(1000, 520);
            QVERIFY(putCopy("crunch-copy", "styled-range"));
            pasteInWindow(w);
            QCOMPARE(cellTexts(w).size(), 9);
            QTest::qWait(300);
            QDir().mkpath(dir);
            QVERIFY(w.grab().save(dir + QStringLiteral("/write-pasted-range.png")));
            QMenu *menu = nullptr;
            openOptions(w, &menu);
            QVERIFY(menu->grab().save(dir + QStringLiteral("/write-pasted-range-options.png")));
            menu->close();
        }
        jp::applyUiTheme(0);
    }

    // The picture of a wide table pasted in a page with wide margins, and in a column of a two-column page (JW_SHOT_DIR names the folder).
    void pictureOfAPastedTableFittedToItsPlace()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR names no folder");
        jp::applyUiTheme(1);
        struct Restore { ~Restore() { jp::applyUiTheme(0); } } restore;
        const QByteArray pgTemplate = "<w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"%1\" w:bottom=\"1440\" w:left=\"%1\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>";
        auto pg = [&](int side) { return QByteArray(pgTemplate).replace("%1", QByteArray::number(side)); };
        const QVector<QPair<QString, QByteArray>> cases = {{QStringLiteral("write-pasted-wide-margins.png"), "<w:sectPr>" + pg(3240) + "<w:cols w:space=\"720\"/></w:sectPr>"},
                                                           {QStringLiteral("write-pasted-two-columns.png"), "<w:sectPr>" + pg(1440) + "<w:cols w:num=\"2\" w:space=\"720\"/></w:sectPr>"}};
        for (const auto &one : cases) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(QByteArray()) + one.second)), QString());
            w.resize(1000, 620);
            auto *mime = new QMimeData;
            mime->setHtml(columnsPage({QStringLiteral("900"), QStringLiteral("300"), QStringLiteral("300")}));
            mime->setText(QStringLiteral("c0\tc1\tc2\na\tb\tc\n"));
            QApplication::clipboard()->setMimeData(mime);
            pasteInWindow(w);
            QTest::qWait(300);
            QDir().mkpath(dir);
            QVERIFY(w.grab().save(dir + QLatin1Char('/') + one.first));
        }
    }

    void picturesOfThePasteOptions()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR names no folder");
        jp::applyUiTheme(1);
        jp::Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), true);
        auto grabMenu = [&](WriteWindow &w, const QString &name) {
            QMenu *menu = nullptr;
            openOptions(w, &menu);
            QVERIFY(menu->grab().save(dir + QLatin1Char('/') + name));
            menu->close();
        };
        {
            WriteWindow w;
            windowWithTwoLists(w);
            w.view()->paste();
            grabMenu(w, QStringLiteral("paste-options-list.png"));
        }
        {
            WriteWindow w;
            tableWindow(w);
            putCells({QStringLiteral("a|b|c"), QStringLiteral("d|e|f")});
            w.view()->paste();
            grabMenu(w, QStringLiteral("paste-options-table.png"));
        }
    }

    // A nested table is written with a paragraph after it in its cell (a cell ends with one), and reads again.
    void aNestedTableSavesWithAParagraphAfterItAndOpensAgain()
    {
        WriteWindow w;
        tableWindow(w);
        putCells({QStringLiteral("a|b"), QStringLiteral("c|d")});
        w.view()->pasteCellsAs(TablePaste::Nest);
        auto check = [](const QByteArray &xml) {
            QCOMPARE(int(xml.count("<w:tbl>")), 2);
            int ends = 0;
            for (qsizetype at = xml.indexOf("</w:tbl>"); at >= 0; at = xml.indexOf("</w:tbl>", at + 1)) {
                QVERIFY(xml.mid(at + 8, 5) == "<w:p>" || xml.mid(at + 8, 5) == "<w:p ");
                ++ends;
            }
            QCOMPARE(ends, 2);
            for (qsizetype at = xml.indexOf("</w:tc>"); at >= 0; at = xml.indexOf("</w:tc>", at + 1)) QCOMPARE(xml.mid(at - 6, 6), QByteArray("</w:p>"));
        };
        check(bodyXml(w.document()->toDocx()));
        auto again = open(w.document()->toDocx());
        check(bodyXml(again->toDocx()));
    }

    void findCountsTheMatchesAndHighlightsThemOnThePages()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("The cat and the hat. Then THE end.")) + para(run("Gather the others, the tide, and the line.")))), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        QCOMPARE(pane->matchCount(), 0);
        QTest::keyClicks(pane->findBox(), QStringLiteral("the"));
        // Typing counts: "the" is in "The", "the", "Then", "THE", "Gather", "the", "others", "the", and "the".
        QTRY_COMPARE(pane->matchCount(), 9);
        QVERIFY2(pane->status().contains(QStringLiteral("9")), qPrintable(pane->status()));
        QCOMPARE(w.view()->findHighlights().size(), 9);
        pane->matchCase()->setChecked(true);
        QTRY_COMPARE(pane->matchCount(), 6);
        pane->wholeWords()->setChecked(true);
        QTRY_COMPARE(pane->matchCount(), 4);
        QCOMPARE(w.view()->findHighlights().size(), 4);
        QVERIFY(pane->findNext());
        QVERIFY2(pane->status().contains(QStringLiteral("1 of 4")), qPrintable(pane->status()));
        QVERIFY(pane->findNext());
        QVERIFY2(pane->status().contains(QStringLiteral("2 of 4")), qPrintable(pane->status()));
        // The highlights are drawn: more yellow on the pages than without them.
        auto yellow = [&] {
            const QImage img = w.view()->viewport()->grab().toImage();
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    if (c.red() > 200 && c.green() > 200 && c.blue() < 170) ++n;
                }
            return n;
        };
        const int with = yellow();
        shot(&w, QStringLiteral("find-highlights.png"));
        pane->findBox()->clear();
        QTRY_COMPARE(pane->matchCount(), 0);
        QVERIFY(w.view()->findHighlights().isEmpty());
        QVERIFY2(with > yellow() + 100, qPrintable(QString::number(with)));
        // Editing the text keeps the count right.
        pane->matchCase()->setChecked(false);
        pane->wholeWords()->setChecked(false);
        QTest::keyClicks(pane->findBox(), QStringLiteral("cat"));
        QTRY_COMPARE(pane->matchCount(), 1);
        w.view()->insertText(QStringLiteral("cat "));
        QTRY_COMPARE(pane->matchCount(), 2);
    }

    // The yellow bands are only what the window paints: no layout again for them, nothing in the saved file, no undo step, and none on a printed or exported page.
    void findHighlightsArePaintedOnlyAndCostNoLayout()
    {
        auto yellow = [](const QImage &img) {
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    if (c.red() > 200 && c.green() > 200 && c.blue() < 170) ++n;
                }
            return n;
        };
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("The needle and the thread, a needle again.")) + para(run("Nothing here.")) + para(run("One more needle.")))), QString());
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        const QByteArray before = w.document()->toDocx();
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        const int none = yellow(w.view()->viewport()->grab().toImage());
        QTest::keyClicks(pane->findBox(), QStringLiteral("needle"));
        QTRY_COMPARE(pane->matchCount(), 3);
        QCOMPARE(w.view()->findHighlights().size(), 3);
        QTRY_VERIFY(yellow(w.view()->viewport()->grab().toImage()) > none + 100);
        // Painting again, scrolling, and zooming lay the pages out no more: the copies of the pages' text are made once.
        const qint64 copied = w.document()->pager().charsCopiedForTest();
        for (int i = 0; i < 5; ++i) w.view()->viewport()->grab();
        w.view()->verticalScrollBar()->setValue(w.view()->verticalScrollBar()->value() + 5);
        w.view()->viewport()->grab();
        QCOMPARE(w.document()->pager().charsCopiedForTest(), copied);
        // The file, the undo list, and the modified mark are as they were.
        QCOMPARE(w.document()->toDocx(), before);
        QVERIFY(!w.document()->canUndo());
        QVERIFY(!w.isModified());
        // A picture of the page (as a printer or a PDF gets it) has no band.
        const int printed = yellow(w.view()->pageImage(0, 700));
        pane->findBox()->clear();
        QTRY_COMPARE(pane->matchCount(), 0);
        QCOMPARE(yellow(w.view()->pageImage(0, 700)), printed);
    }

    // The bands stay in Draft and Read Mode and at another zoom, and stay when the Find pane closes until they are cleared.
    void findHighlightsFollowTheViewAndEndWithThePane()
    {
        // (the band's own color, closely: where text is drawn with colored fringes, as in the CI runners' image, a few hundred edge pixels of dark letters pass for "yellowish", and they move with the scrolling)
        auto yellow = [](QWidget *view) {
            const QImage img = view->grab().toImage();
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    if (qAbs(c.red() - 255) <= 4 && qAbs(c.green() - 240) <= 4 && qAbs(c.blue() - 145) <= 8) ++n;
                }
            return n;
        };
        QByteArray body;
        for (int i = 0; i < 90; ++i) body += para(run(i % 9 == 0 ? "A line with a needle in it." : "A plain line of text."));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        // (the count without bands is taken when the picture stops changing: text drawn with colored fringes counts a few of its edge pixels, and the page was still being filled in when this was read once on the CI runners)
        int none = -1;
        QTRY_VERIFY([&] { const int n = yellow(w.view()->viewport()); const bool same = n == none; none = n; return same; }());
        pane->findBox()->setText(QStringLiteral("needle"));
        QTRY_COMPARE(pane->matchCount(), 10);
        QTRY_VERIFY(yellow(w.view()->viewport()) > none + 100);
        shot(&w, QStringLiteral("find-all-print-layout.png"));
        // Scrolled down, the bands of the lines on show are there.
        w.view()->verticalScrollBar()->setValue(w.view()->verticalScrollBar()->maximum() / 2);
        QTRY_VERIFY(yellow(w.view()->viewport()) > none + 100);
        shot(&w, QStringLiteral("find-all-scrolled.png"));
        w.view()->setZoom(1.6);
        QTRY_VERIFY(yellow(w.view()->viewport()) > none + 100);
        shot(&w, QStringLiteral("find-all-zoomed.png"));
        w.view()->setZoom(1.0);
        w.act(QStringLiteral("view.draft"))->trigger();
        QVERIFY(w.view()->draft());
        QTRY_VERIFY(yellow(w.view()->viewport()) > none / 2 + 100);
        shot(&w, QStringLiteral("find-all-draft.png"));
        w.act(QStringLiteral("view.printLayout"))->trigger();
        w.act(QStringLiteral("view.readMode"))->trigger();
        // (Read Mode closes the pane: the bands stay for reading.)
        QVERIFY(!pane->isVisible());
        QVERIFY(pane->keepsHighlights());
        QCOMPARE(w.view()->findHighlights().size(), 10);
        QTRY_VERIFY(yellow(w.view()->viewport()) > none + 100);
        shot(&w, QStringLiteral("find-all-read.png"));
        w.act(QStringLiteral("view.readMode"))->trigger();
        QTRY_VERIFY(pane->isVisible());
        QTRY_COMPARE(pane->matchCount(), 10);
        QVERIFY(!pane->keepsHighlights());
        // Closing the pane keeps the bands, and Clear Find Highlights takes them away; the document is as it was.
        pane->hide();
        QVERIFY(pane->keepsHighlights());
        QCOMPARE(w.view()->findHighlights().size(), 10);
        QVERIFY(w.act(QStringLiteral("edit.clearHighlighting"))->isEnabled());
        QTRY_VERIFY(yellow(w.view()->viewport()) > none + 100);
        w.act(QStringLiteral("edit.clearHighlighting"))->trigger();
        QVERIFY(w.view()->findHighlights().isEmpty());
        QVERIFY(!pane->keepsHighlights());
        QVERIFY(!w.act(QStringLiteral("edit.clearHighlighting"))->isEnabled());
        QTRY_VERIFY(yellow(w.view()->viewport()) <= none + 20);
    }

    // The kept bands end at the first edit, and reopening the pane shows the box's own bands again.
    void keptFindHighlightsEndWithAnEditOrAReopenedPane()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(docWithSideNeedles(true)), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        QVERIFY(!w.act(QStringLiteral("edit.clearHighlighting"))->isEnabled());
        pane->findBox()->setText(QStringLiteral("needle"));
        QTRY_COMPARE(pane->matchCount(), 1);
        // (A story is kept only when a page drew it while the pane was open: the draw the queue has not yet made is made now, before the pane closes.)
        w.view()->viewport()->repaint();
        pane->hide();
        QVERIFY(pane->keepsHighlights());
        // (The header and footer still ask the pane for their bands.)
        QVERIFY(!pane->matchesInSideStory(w.document()->headerFooterStory(0, false, 0)).isEmpty());
        w.view()->insertText(QStringLiteral("x"));
        QTRY_VERIFY(!pane->keepsHighlights());
        QVERIFY(w.view()->findHighlights().isEmpty());
        QVERIFY(pane->matchesInSideStory(w.document()->headerFooterStory(0, false, 0)).isEmpty());
        QVERIFY(!w.act(QStringLiteral("edit.clearHighlighting"))->isEnabled());
        // Closed with nothing found: nothing is kept.
        pane->show();
        pane->findBox()->setText(QStringLiteral("zzzz"));
        QTRY_COMPARE(pane->matchCount(), 0);
        pane->hide();
        QVERIFY(!pane->keepsHighlights());
        // Reopened, the pane shows the bands of its box again.
        pane->findBox()->setText(QStringLiteral("needle"));
        pane->show();
        QTRY_VERIFY(pane->matchCount() >= 1);
        QVERIFY(!pane->keepsHighlights());
        QVERIFY(!w.view()->findHighlights().isEmpty());
    }

    // A one-letter search of a huge text counts to a limit and says so; the bands are as many as are counted.
    void findHighlightsAreBoundedAndTheCountSaysSo()
    {
        QByteArray body;
        for (int i = 0; i < 25; ++i) body += para(run(QByteArray(1000, 'e')));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTest::keyClicks(pane->findBox(), QStringLiteral("e"));
        QTRY_COMPARE(pane->matchCount(), int(WriteFindPane::kMostMatches));
        QCOMPARE(w.view()->findHighlights().size(), int(WriteFindPane::kMostMatches));
        QVERIFY2(pane->status().contains(QStringLiteral("or more")), qPrintable(pane->status()));
        QVERIFY2(pane->status().contains(QString::number(WriteFindPane::kMostMatches)), qPrintable(pane->status()));
    }

    QByteArray keptNeedleDoc()
    {
        QByteArray b;
        for (int i = 0; i < 30; ++i) b += para(run(i % 5 == 0 ? "a needle here" : "plain line"));
        return makeDocx(b);
    }
    void keepBands(WriteWindow &w, const QByteArray &docx, bool protect = false)
    {
        auto doc = open(docx);
        if (protect) doc->setProtection(jp::office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(std::move(doc), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        w.findPane()->findBox()->setText(QStringLiteral("needle"));
        QTRY_VERIFY(w.findPane()->matchCount() >= 1);
        w.findPane()->hide();
        QVERIFY(w.findPane()->keepsHighlights());
    }

    // Another document in the window (open in an empty window, Compare, revert, and recover all come to the one setDocument, the only place the window takes a document) ends the kept bands: none sit on the new document's words.
    void keptFindHighlightsEndWhenTheDocumentIsReplaced()
    {
        WriteWindow w;
        keepBands(w, keptNeedleDoc());
        QVERIFY(!w.view()->findHighlights().isEmpty());
        QVERIFY(w.act(QStringLiteral("edit.clearHighlighting"))->isEnabled());
        w.setDocument(open(keptNeedleDoc()), QString());
        QVERIFY(w.view()->findHighlights().isEmpty());
        QVERIFY(!w.findPane()->keepsHighlights());
        QVERIFY(!w.act(QStringLiteral("edit.clearHighlighting"))->isEnabled());
        QCOMPARE(w.findPane()->matchCount(), 0);
        // An edit in the new document is its own: nothing comes back, and nothing is read from the old one.
        w.view()->insertText(QStringLiteral("needle "));
        QCOMPARE(w.view()->findHighlights().size(), 0);
        QVERIFY(!w.findPane()->keepsHighlights());
    }

    // Clear Find Highlights works in a read-only window and in a protected document (it changes nothing in the document).
    void clearFindHighlightsWorksWhereTheDocumentCannotBeEdited()
    {
        for (int how = 0; how < 2; ++how) {
            WriteWindow w;
            keepBands(w, keptNeedleDoc(), how == 1);
            if (how == 0) w.setReadOnly(true);
            QVERIFY(w.act(QStringLiteral("edit.clearHighlighting"))->isEnabled());
            w.act(QStringLiteral("edit.clearHighlighting"))->trigger();
            QVERIFY(w.view()->findHighlights().isEmpty());
            QVERIFY(!w.findPane()->keepsHighlights());
        }
    }

    // While the bands are only kept, a note nobody searched before (it is on a page that was not drawn while the pane was open) gets none, and no search is made for it.
    void keptFindHighlightsMakeNoNewSearch()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        w.setDocument(open(docWithSideNeedles(true, 120)), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 2);
        pane->findBox()->setText(QStringLiteral("needle"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->hide();
        QVERIFY(pane->keepsHighlights());
        const int scans = pane->scansMade();
        const QTextDocument *note = w.document()->editableFootnote(2);
        QVERIFY(note);
        QVERIFY(pane->matchesInSideStory(note).isEmpty());
        QCOMPARE(pane->scansMade(), scans);
        // Open, the same story is searched.
        pane->show();
        QTRY_VERIFY(!pane->matchesInSideStory(note).isEmpty());
    }

    void paintingVisitsOnlyTheBandsOfThePlacesItPaints()
    {
        QByteArray body;
        for (int i = 0; i < 400; ++i) body += para(run("e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e e"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        pane->findBox()->setText(QStringLiteral("e"));
        QTRY_VERIFY(pane->matchCount() >= 10000);
        pane->hide();
        const int bands = w.view()->findHighlights().size();
        QVERIFY(bands >= 10000);
        w.view()->verticalScrollBar()->setValue(w.view()->verticalScrollBar()->maximum());   // (the last pages: the bands of the pages above are not visited)
        QCoreApplication::processEvents();
        w.view()->viewport()->grab();
        const qint64 before = write::bandsVisitedForTest();
        w.view()->viewport()->grab();
        const qint64 visited = write::bandsVisitedForTest() - before;
        QVERIFY2(visited > 0, "no band was painted");
        QVERIFY2(visited < bands / 2, qPrintable(QString::number(visited) + " of " + QString::number(bands)));
    }

    void wildcardsAndSpecialCodesMakeAPatternAndTheReplacementCanUseTheGroups()
    {
        auto all = [](const QString &pattern, const QString &text, bool matchCase = false) {
            const FindPattern p = wildcardPattern(pattern, matchCase);
            QStringList out;
            if (!p.error.isEmpty()) return QStringList{QStringLiteral("!") + p.error};
            auto it = p.regex.globalMatch(text);
            while (it.hasNext()) out << it.next().captured(0);
            return out;
        };
        QCOMPARE(all(QStringLiteral("c?t"), QStringLiteral("cat cot cut cart")), (QStringList{"cat", "cot", "cut"}));
        QCOMPARE(all(QStringLiteral("c*t"), QStringLiteral("cat cart")), (QStringList{"cat", "cart"}));
        QCOMPARE(all(QStringLiteral("<the>"), QStringLiteral("the other then the")), (QStringList{"the", "the"}));
        QCOMPARE(all(QStringLiteral("<the"), QStringLiteral("the other then")), (QStringList{"the", "the"}));
        QCOMPARE(all(QStringLiteral("[bc]at"), QStringLiteral("bat cat rat")), (QStringList{"bat", "cat"}));
        QCOMPARE(all(QStringLiteral("[!bc]at"), QStringLiteral("bat cat rat")), (QStringList{"rat"}));
        QCOMPARE(all(QStringLiteral("[a-c]{2}"), QStringLiteral("abxcc")), (QStringList{"ab", "cc"}));
        QCOMPARE(all(QStringLiteral("lo@l"), QStringLiteral("lol lool lxl")), (QStringList{"lol", "lool"}));
        QCOMPARE(all(QStringLiteral("^#^#"), QStringLiteral("a12b3")), (QStringList{"12"}));
        QCOMPARE(all(QStringLiteral("a^tb"), QStringLiteral("a\tb a b")), (QStringList{"a\tb"}));
        QCOMPARE(all(QStringLiteral("a^pb"), QStringLiteral("a\nb")), (QStringList{"a\nb"}));
        QCOMPARE(all(QStringLiteral("\\?"), QStringLiteral("what? why")), (QStringList{"?"}));
        QCOMPARE(all(QStringLiteral("a.b"), QStringLiteral("a.b axb")), (QStringList{"a.b"}));
        QCOMPARE(all(QStringLiteral("CAT"), QStringLiteral("cat CAT"), true), (QStringList{"CAT"}));
        QCOMPARE(all(QStringLiteral("CAT"), QStringLiteral("cat CAT"), false), (QStringList{"cat", "CAT"}));
        QVERIFY(all(QStringLiteral("[abc"), QStringLiteral("x")).first().startsWith(QLatin1Char('!')));
        QVERIFY(all(QStringLiteral("(ab"), QStringLiteral("x")).first().startsWith(QLatin1Char('!')));
        QVERIFY(all(QStringLiteral("a{2"), QStringLiteral("x")).first().startsWith(QLatin1Char('!')));
        // Groups in the replacement, and the whole match.
        const FindPattern names = wildcardPattern(QStringLiteral("(<[A-Za-z]@>), (<[A-Za-z]@>)"), false);
        QVERIFY2(names.error.isEmpty(), qPrintable(names.error));
        const QString text = QStringLiteral("Smith, John");
        const QRegularExpressionMatch m = names.regex.match(text);
        QVERIFY(m.hasMatch());
        QCOMPARE(expandReplacement(QStringLiteral("\\2 \\1"), m), QStringLiteral("John Smith"));
        QCOMPARE(expandReplacement(QStringLiteral("[^&]"), m), QStringLiteral("[Smith, John]"));
        QCOMPARE(expandReplacement(QStringLiteral("a^tb\\\\"), m), QStringLiteral("a\tb\\"));
        QCOMPARE(expandReplacement(QStringLiteral("\\5"), m), QString());
        QVERIFY(!wildcardPattern(QString(), false).error.isEmpty());
    }

    void regularExpressionsFindByTheCommonSyntaxPerParagraphUnlessThePatternHasANewline()
    {
        auto all = [](const QString &pattern, const QString &text, bool matchCase = false) {
            const FindPattern p = regexPattern(pattern, matchCase);
            if (!p.error.isEmpty()) return QStringList{QStringLiteral("!") + p.error};
            QStringList out;
            for (const RegexHit &h : scanRegex(text, p, 0, 100).hits) out << text.mid(h.first, h.second - h.first);
            return out;
        };
        QCOMPARE(all(QStringLiteral("c[aeiou]t"), QStringLiteral("cat cot cxt")), (QStringList{"cat", "cot"}));
        QCOMPARE(all(QStringLiteral("c[^aeiou]t"), QStringLiteral("cat cot cxt")), (QStringList{"cxt"}));
        QCOMPARE(all(QStringLiteral("\\d{2,3}"), QStringLiteral("1 22 3333 456")), (QStringList{"22", "333", "456"}));
        QCOMPARE(all(QStringLiteral("(?:cat|dog)s?"), QStringLiteral("cats dog bird")), (QStringList{"cats", "dog"}));
        QCOMPARE(all(QStringLiteral("<.+?>"), QStringLiteral("<a><b>")), (QStringList{"<a>", "<b>"}));
        QCOMPARE(all(QStringLiteral("<.+>"), QStringLiteral("<a><b>")), (QStringList{"<a><b>"}));
        QCOMPARE(all(QStringLiteral("\\bthe\\b"), QStringLiteral("the other then the")), (QStringList{"the", "the"}));
        // Letters outside ASCII are letters, and the case option follows Match case.
        QCOMPARE(all(QStringLiteral("\\w+"), QStringLiteral("café naïve")), (QStringList{"café", "naïve"}));
        QCOMPARE(all(QStringLiteral("é"), QStringLiteral("É é"), false), (QStringList{"É", "é"}));
        QCOMPARE(all(QStringLiteral("é"), QStringLiteral("É é"), true), (QStringList{"é"}));
        QCOMPARE(all(QStringLiteral("CAT"), QStringLiteral("cat CAT"), true), (QStringList{"CAT"}));
        QCOMPARE(all(QStringLiteral("CAT"), QStringLiteral("cat CAT"), false), (QStringList{"cat", "CAT"}));
        // Anchors are those of a paragraph; a pattern runs over a paragraph mark only when it names one.
        QCOMPARE(all(QStringLiteral("^\\w+"), QStringLiteral("one two\nthree four")), (QStringList{"one", "three"}));
        QCOMPARE(all(QStringLiteral("\\w+$"), QStringLiteral("one two\nthree four")), (QStringList{"two", "four"}));
        QCOMPARE(all(QStringLiteral("two\\s+three"), QStringLiteral("one two\nthree four")), QStringList());
        QCOMPARE(all(QStringLiteral("two\\nthree"), QStringLiteral("one two\nthree four")), (QStringList{"two\nthree"}));
        QCOMPARE(all(QStringLiteral("^three"), QStringLiteral("one two\nthree four")), (QStringList{"three"}));
        QVERIFY(regexPattern(QStringLiteral("a\\nb"), false).acrossParagraphs);
        QVERIFY(!regexPattern(QStringLiteral("a\\\\nb"), false).acrossParagraphs);
        QVERIFY(!regexPattern(QStringLiteral("ab"), false).acrossParagraphs);
        // Groups are kept with each match.
        const FindPattern names = regexPattern(QStringLiteral("(\\w+), (\\w+)"), false);
        const RegexScan s = scanRegex(QStringLiteral("Smith, John"), names, 0, 10);
        QCOMPARE(s.hits.size(), 1);
        QCOMPARE(s.hits[0].groups, (QStringList{"Smith, John", "Smith", "John"}));
        QCOMPARE(expandRegexReplacement(QStringLiteral("\\2 \\1"), s.hits[0].groups), QStringLiteral("John Smith"));
        QCOMPARE(expandRegexReplacement(QStringLiteral("$2 $1 [$0] $$5 \\\\ \\t."), s.hits[0].groups), QStringLiteral("John Smith [Smith, John] $5 \\ \t."));
        QCOMPARE(expandRegexReplacement(QStringLiteral("$7\\9x"), s.hits[0].groups), QStringLiteral("x"));
        // A bad pattern says where; nothing is thrown.
        for (const char *bad : {"(ab", "[abc", "a{2,1}", "*a", "(?<n"}) {
            const FindPattern p = regexPattern(QString::fromLatin1(bad), false);
            QVERIFY2(!p.error.isEmpty() && p.error.contains(QStringLiteral("character")), bad);
            QVERIFY(scanRegex(QStringLiteral("abc"), p, 0, 10).hits.isEmpty());
        }
        QVERIFY(regexPattern(QStringLiteral("a)"), false).error.contains(QStringLiteral("character 2")));
        QVERIFY(!regexPattern(QString(), false).error.isEmpty());
        QVERIFY(!regexPattern(QString(kMostPatternLength + 1, QLatin1Char('a')), false).error.isEmpty());
        QVERIFY(regexPattern(QString(kMostPatternLength, QLatin1Char('a')), false).error.isEmpty());
        QVERIFY(!regexPattern(QStringLiteral("(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)"), false).error.isEmpty());
        QVERIFY(regexPattern(QStringLiteral("(a)(b)(c)(d)(e)(f)(g)(h)(?:i)(?:j)"), false).error.isEmpty());
    }

    void regularExpressionsAreRefusedOnlyWhenTheyReachOutsideThePatternAndTheScanCountsItsWork()
    {
        // Constructs that reach outside the pattern are refused before any text is searched.
        for (const char *bad : {"(?R)", "(a)(?1)", "(?&n)", "(?(1)a|b)", "(*LIMIT_MATCH=9999999)a", "(?C)a", "\\g<1>", "(a)\\K"}) {
            const FindPattern p = regexPattern(QString::fromLatin1(bad), false);
            QVERIFY2(!p.error.isEmpty(), bad);
            QVERIFY2(!p.regex.isValid() || p.regex.pattern().isEmpty(), bad);
        }
        // Everything else is allowed, including a repeated group with a repeat in it: the engine's limit of work ends one that runs too long.
        for (const char *good : {"(a+){1,5}", "(?:ab)+", "(a|b)+", "(?>a+)+b", "(a++)+", "([^,]+,){3}", "\\bx+\\b", "(\\d+\\.)+\\d+", "(\\w+,\\s)*\\w+", "^(?:[A-Za-z]+\\s)+$", "(a+)+b", "(a*)*"}) QVERIFY2(regexPattern(QString::fromLatin1(good), false).error.isEmpty(), good);
        // The scan: from, most, and where it reached.
        const QString text = QStringLiteral("a1\na2\na3\na4\na5");
        const FindPattern p = regexPattern(QStringLiteral("a\\d"), false);
        RegexScan s = scanRegex(text, p, 0, 100);
        QCOMPARE(s.hits.size(), 5);
        QVERIFY(s.done && !s.cancelled);
        QCOMPARE(s.paragraphs, 5);
        s = scanRegex(text, p, 0, 2);
        QCOMPARE(s.hits.size(), 2);
        QVERIFY(!s.done);
        s = scanRegex(text, p, 4, 100);
        QCOMPARE(s.hits.size(), 3);   // (a2 starts at 3: from 4 is inside it, so the first found is a3)
        QCOMPARE(s.hits[0].first, 6);
        QCOMPARE(scanRegex(text, p, 100, 100).hits.size(), 0);
        // The three that the refusal used to turn away work.
        auto count = [](const char *pattern, const QString &text) { return scanRegex(text, regexPattern(QString::fromLatin1(pattern), false), 0, 100).hits.size(); };
        QCOMPARE(count("(\\d+\\.)+\\d+", QStringLiteral("version 1.2.3 and 10.20")), 2);
        QCOMPARE(count("(\\w+,\\s)*\\w+", QStringLiteral("red, green, blue")), 1);
        QCOMPARE(count("^(?:[A-Za-z]+\\s)+$", QStringLiteral("one two \nthree four ")), 2);
        QCOMPARE(count("^(?:[A-Za-z]+\\s)+$", QStringLiteral("one two x\nthree four ")), 1);
        // The scan asks after each paragraph whether to go on, and stops at once when told not to: exactly three paragraphs are searched.
        QString many;
        for (int i = 0; i < 1000; ++i) many += QStringLiteral("a1\n");
        int asked = 0;
        s = scanRegex(many, p, 0, 5000, [&](int done) {
            ++asked;
            return done < 3;
        });
        QVERIFY(s.cancelled && !s.done);
        QCOMPARE(s.paragraphs, 3);
        QCOMPARE(asked, 3);
        QCOMPARE(s.hits.size(), 3);
    }

    void aLongParagraphIsSearchedInWindowsThatNeverShowTheEngineMoreThanAWindowAndFindEachMatchOnce()
    {
        // 70,000 characters in one paragraph, with a marker at every place that matters for the windows (each window starts one overlap before the first place it finds matches in).
        QString text(70000, QLatin1Char('b'));
        QList<int> at{0, 100, kRegexWindow - 10, 69990};
        for (int b = kRegexOwned; b < 69000; b += kRegexOwned) at << b - 25 << b - 1 << b + 13 << b + 25;
        std::sort(at.begin(), at.end());
        at.erase(std::unique(at.begin(), at.end()), at.end());
        QList<int> kept;
        for (const int p : at)
            if (kept.isEmpty() || p >= kept.last() + 12) kept << p;
        for (const int p : kept) text.replace(p, 10, QStringLiteral("QQQQQQQQQQ"));
        const FindPattern p = regexPattern(QStringLiteral("Q+"), false);
        const RegexScan s = scanRegex(text, p, 0, 1000);
        QCOMPARE(s.hits.size(), int(kept.size()));
        for (int i = 0; i < kept.size(); ++i) {
            QCOMPARE(s.hits[i].first, kept[i]);
            QCOMPARE(s.hits[i].second, kept[i] + 10);
        }
        QVERIFY(s.done && s.widest <= kRegexWindow && s.widest > 0);
        QVERIFY(s.calls >= 3);
        // A match that reaches past the end of a place's own part of a window, or past the end of the window, is found whole, once.
        for (const int start : {kRegexOwned - 500, kRegexWindow - 500}) {
            QString run(70000, QLatin1Char('b'));
            run.replace(start, 1400, QString(1400, QLatin1Char('Q')));
            const RegexScan r = scanRegex(run, p, 0, 1000);
            QCOMPARE(r.hits.size(), 1);
            QCOMPARE(r.hits[0].first, start);
            QCOMPARE(r.hits[0].second, start + 1400);
        }
        // From a place in the middle: the same matches at or after it.
        QCOMPARE(scanRegex(text, p, kept[2] + 2, 1000).hits.first().first, kept[2] + 2);
        // ^ and $ are those of the paragraph, never of a window; so are the edges of words.
        const QString one(50000, QLatin1Char('b'));
        auto count = [&](const char *pattern, const QString &t) { return scanRegex(t, regexPattern(QString::fromLatin1(pattern), false), 0, 100).hits.size(); };
        QCOMPARE(count("^b", one), 1);
        QCOMPARE(count("b$", one), 1);
        QCOMPARE(count("\\bb", one), 1);
        QCOMPARE(count("b\\b", one), 1);
        QCOMPARE(count("^b", one + QLatin1Char('\n') + one), 2);
        QCOMPARE(count("(?:^b|\\n)", one + QLatin1Char('\n') + one), 3);   // (across paragraphs: ^ is still the start of a line only)
        // The 200,000-character text of the review is only ever given a window, even for a pattern that names a paragraph mark.
        const QString huge(200000, QLatin1Char('a'));
        const RegexScan h = scanRegex(huge, regexPattern(QStringLiteral("Q\\d{0,8}z"), false), 0, 10);
        QVERIFY(h.done && h.hits.isEmpty() && h.widest <= kRegexWindow);
    }

    void aMatchThatReachesTheEndOfAWindowIsFoundWholeOnceOrTheSearchStopsAndNeverAWrongHit()
    {
        auto scan = [](const char *pattern, const QString &text) { return scanRegex(text, regexPattern(QString::fromLatin1(pattern), false), 0, 100000); };
        // A run longer than a window is one match, and `$` is the end of the paragraph and not of a window.
        const QString a(50000, QLatin1Char('a'));
        for (const char *pattern : {"a+", "a+$", "\\ba+\\b", "a+(?:b|$)"}) {
            const RegexScan r = scan(pattern, a);
            QVERIFY2(r.done && !r.limited && !r.tooLong, pattern);
            QCOMPARE(r.hits.size(), 1);
            QCOMPARE(r.hits[0].first, 0);
            QCOMPARE(r.hits[0].second, 50000);
            QVERIFY2(r.calls <= 8, pattern);   // (the call is made again with twice the text, a few times: not once for every window)
        }
        const QString edge = QString(30000, QLatin1Char('a')) + QLatin1Char('b') + QString(19999, QLatin1Char('a'));
        const RegexScan e = scan("a+$", edge);
        QVERIFY(e.done);
        QCOMPARE(e.hits.size(), 1);
        QCOMPARE(e.hits[0].first, 30001);
        QCOMPARE(e.hits[0].second, 50000);
        // A match that goes past the most the engine is shown at once stops the search, with the places it had found before it.
        const QString huge = QStringLiteral("a bb a ") + QString(kRegexContextMost + 5000, QLatin1Char('a'));
        const RegexScan t = scan("a+", huge);
        QVERIFY(t.tooLong && !t.done && !t.limited && !t.cancelled);
        QCOMPARE(t.hits.size(), 2);   // ("a" at the start, and the one after "bb")
        QVERIFY(t.widest <= kRegexContextMost && t.calls <= 12);
        QVERIFY(scan("a+", QString(kRegexContextMost, QLatin1Char('a'))).done);   // (a match as long as that is still found: it ends at the end of the text)
        // The reply of the review: 22 patterns on 50,000 characters, each the same as an engine that is given the whole text, or the search is stopped.
        QString text;
        quint32 seed = 12345;
        auto next = [&](int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % unsigned(n)); };
        static const char *const pieces[] = {"a", "aa", "b", "ab", "abc", " ", "xz", "z", "\\x", "ba ", "aaab", "c", "x"};
        while (text.size() < 50000) {
            const int k = next(100);
            if (k == 0) text += QString(2500 + next(9000), QLatin1Char('a'));
            else if (k == 1) text += QString(900 + next(4000), QLatin1Char('b'));
            else text += QString::fromLatin1(pieces[next(int(std::size(pieces)))]);
        }
        text.truncate(50000);
        text.replace(QLatin1Char('\\'), QLatin1Char(' '));
        const char *patterns[] = {"a+", "a+$", "\\ba+\\b", "b{4,}", "xz?z", "a{200,}", "(ab)+", "\\w+", "[ab]+c", "a{50}b|a{60}", "(a|b)+$", "^a+", "a*?$", "\\b", "$", "(a+)b?\\1", ".+?x", "a.*z|a", "(?:ab|a)+c?", "\\Ba{9}", "a+(?:b|$)", "\\w+\\s+\\w+"};
        QCOMPARE(int(std::size(patterns)), 22);
        int compared = 0;
        for (const char *pattern : patterns) {
            const FindPattern p = regexPattern(QString::fromLatin1(pattern), false);
            QVERIFY2(p.error.isEmpty(), pattern);
            const RegexScan r = scanRegex(text, p, 0, 1000000);
            if (r.limited || r.tooLong) continue;   // (stopped, said so: no wrong hit)
            QVERIFY2(r.done, pattern);
            // (the engine given the whole text, with a limit of work that its patterns do not reach)
            QRegularExpression whole(p.regex.pattern().replace(QStringLiteral("LIMIT_MATCH=10000)"), QStringLiteral("LIMIT_MATCH=1000000000)")), p.regex.patternOptions());
            QList<QPair<int, int>> want, got;
            for (int at = 0; at <= text.size();) {
                const QRegularExpressionMatch m = whole.matchView(text, at);
                QVERIFY2(m.isValid(), pattern);
                if (!m.hasMatch()) break;
                want << qMakePair(int(m.capturedStart()), int(m.capturedEnd()));
                at = int(m.capturedEnd()) + (m.capturedEnd() > m.capturedStart() ? 0 : 1);
            }
            for (const RegexHit &h : r.hits) got << qMakePair(h.first, h.second);
            QVERIFY2(got == want, pattern);
            ++compared;
        }
        QVERIFY2(compared >= 18, qPrintable(QString::number(compared)));
    }

    void everyLookAheadAndLookBehindIsRefusedAtItsPlaceAndWhatOnlyLooksLikeOneIsNot()
    {
        const struct { const char *pattern; int at; } bad[] = {{"(?=.*z)a", 1}, {"(a*)(?:a|b)*?(?=\\1z)", 14}, {"x(?!a)", 2}, {"(?<=a)b", 1}, {"b(?<!a)", 2}, {"(?:x|(?=a))", 6}, {"[a](?=b)", 4}, {"\\((?=b)", 3}};
        for (const auto &b : bad) {
            const FindPattern p = regexPattern(QString::fromLatin1(b.pattern), false);
            QVERIFY2(p.error.contains(QStringLiteral("look-ahead or look-behind patterns, at character %1.").arg(b.at)), qPrintable(QString::fromLatin1(b.pattern) + QStringLiteral(": ") + p.error));
            QVERIFY2(!p.regex.isValid() || p.regex.pattern().isEmpty(), b.pattern);
            QVERIFY2(scanRegex(QStringLiteral("abcabc"), p, 0, 10).hits.isEmpty(), b.pattern);
        }
        // A set, an escape, a quoted run, a comment, a named group, and a group that is only a group are no look; and a group read again with \1 stays.
        for (const char *good : {"[(?=]x", "\\(\\?=a", "\\Q(?=a)\\Ea", "(?#(?=a)b", "(?<n>a)b", "(?:a)(?<m>b)", "(?i:a)", "(\\w+) \\1", "(?>a+)b", "a(?#)b"})
            QVERIFY2(regexPattern(QString::fromLatin1(good), false).error.isEmpty(), good);
        auto found = [](const char *pattern, const QString &text) { return scanRegex(text, regexPattern(QString::fromLatin1(pattern), false), 0, 100).hits.size(); };
        QCOMPARE(found("(\\w+) \\1", QStringLiteral("the the cat sat sat")), 2);
        QCOMPARE(found("[(?=]x", QStringLiteral("(x ?x =x")), 3);
    }

    void everyCallOfTheEngineIsStoppedByTheLimitWeSetAndOrdinaryPatternsNeverReachIt()
    {
        // `(a|aa)+c` takes about two million steps on 30 a's: far under the engine's own default (ten million), far over ours, so this fails when our limit is not set.
        const QString text = QString(30, QLatin1Char('a')) + QStringLiteral("bc");
        const FindPattern slow = regexPattern(QStringLiteral("(a|aa)+c"), false);
        QVERIFY(slow.error.isEmpty());
        const RegexScan s = scanRegex(text, slow, 0, 10);
        QVERIFY(s.limited && !s.done && s.hits.isEmpty());
        QCOMPARE(s.calls, 1);   // (the scan stops at the call that was stopped)
        // The limit is the engine's own count, so it holds for a call given a whole window: the nested repeats of the patterns that were slow, each ended on its first call.
        const QString ab = QString(kRegexWindow / 2, QLatin1Char('a')) + QString(kRegexWindow / 2, QLatin1Char('b'));
        for (const char *pattern : {"(a+)+c", "(a|aa)+$", "(a*)*\\1c", "((a|b)*)*\\1c", "(\\w+\\s?)*$", "(.*a){12}\\1x", "(a?){30}a{30}c"}) {
            const RegexScan r = scanRegex(ab, regexPattern(QString::fromLatin1(pattern), false), 0, 10);
            QVERIFY2(r.limited || r.done, pattern);
            QVERIFY2(r.calls <= 4, pattern);   // (a few calls: the first that is shown the whole text, and the one at its end)
        }
        // A pattern cannot raise the limit: one that starts with a setting is refused.
        QVERIFY(!regexPattern(QStringLiteral("(*LIMIT_MATCH=900000000)(a|aa)+c"), false).error.isEmpty());
        // Thirty ordinary patterns, on 10,000 characters of prose and on one repeated letter: none stops, and each finishes the text.
        QString prose;
        for (int i = 0; prose.size() < 10000; ++i) prose += QStringLiteral("The quick brown fox, %1 jumps over the lazy dog on 2024-03-%2. It's fine, said Bob Bob; Hello world.  ").arg(i * 7).arg(10 + i % 20);
        prose.truncate(10000);
        const QString letters(3000, QLatin1Char('a'));   // (one word of 3,000 letters: a call that may be given more text cannot skip a text that lacks the pattern's last letter, so a word of 4,000 or more can end `(a|b)+c` on the limit)
        const char *ordinary[] = {"\\bthe\\b", "\\d+", "\\d{4}-\\d{2}-\\d{2}", "\\b(\\w+)\\s+\\1\\b", "fox|dog|lazy", "[aeiou]+", "^The", "world\\.$", "\\w+@\\w+", "\\bQ\\w*", "[A-Z][a-z]+", "(?:quick|brown)\\s+\\w+",
                                  "\\s{2,}", "\\b\\w{5}\\b", "(\\w+) (\\w+)", "\\.\\s", "[^ ]+ing\\b", "\\b[Bb]ob\\b", "\\bfi\\w*", "(\\d+)-(\\d+)-(\\d+)", "(\\w+)\\s\\1", "a.*z", "fox.*dog", "\\bt\\w*\\b.*\\bd\\w*\\b",
                                  "x+", "\\w*e\\b", "[0-9]+(?:,[0-9]{3})*", "\\bthe\\s+\\w+\\s+\\w+\\b", "a+b", "(a|b)+c"};
        QCOMPARE(int(std::size(ordinary)), 30);
        for (const char *pattern : ordinary)
            for (const QString &t : {prose, letters}) {
                const RegexScan r = scanRegex(t, regexPattern(QString::fromLatin1(pattern), false), 0, 100000);
                QVERIFY2(!r.limited && r.done, pattern);
            }
    }

    void oneCallOfTheEngineTriesAtMostTheOwnedPlacesAndWhatItIsShownAndAMatchTriedAgainIsOnePlace()
    {
        // 200,000 characters on which `(?:a|b){200}y` has to be tried at every place: no call may try more than the places it owns and the characters it is shown after them.
        QString text;
        while (text.size() < 200000) text += QStringLiteral("ab");
        const RegexScan r = scanRegex(text, regexPattern(QStringLiteral("(?:a|b){200}y"), false), 0, 10);
        QVERIFY(r.done && !r.limited && r.hits.isEmpty());
        QVERIFY(r.startsMost > 0 && r.startsMost <= 2500);   // (the number is the budget measured, not the constants: a change of them must change this on purpose)
        QVERIFY(r.calls >= 200000 / kRegexOwned);
        QVERIFY(r.starts <= 200000 + r.calls * (kRegexAhead + 1));
        // A match that reaches the end of what the engine was shown is tried again at its own place only, with more text each time: growing the text to 200,000 characters does not multiply the places.
        const RegexScan a = scanRegex(QString(kRegexContextMost, QLatin1Char('a')), regexPattern(QStringLiteral("a+"), false), 0, 10);
        QVERIFY(a.done && a.hits.size() == 1 && a.hits[0].second == kRegexContextMost);
        QVERIFY(a.widest > kRegexWindow);   // (the text did grow)
        QVERIFY(a.startsMost <= 2500);
        QVERIFY(a.starts <= 2500 + a.calls);
        // The same on several matches, each of them reaching past what the first call is shown.
        QString runs;
        for (int i = 0; i < 30; ++i) runs += QString(600, QLatin1Char('a')) + QLatin1Char('b');
        const RegexScan b = scanRegex(runs, regexPattern(QStringLiteral("a+"), false), 0, 100);
        QVERIFY(b.done && b.hits.size() == 30);
        QVERIFY(b.startsMost <= 2500);
        QVERIFY(b.starts <= 30 * 2500 + b.calls);   // (each match: one call that finds it, and places of its own for the second)
    }

    void aRepeatCountOver200IsRefusedAtItsPlaceAndNothingElseIs()
    {
        const struct { const char *pattern; int at; } bad[] = {{"a{201}", 2}, {"x{5,3000}", 2}, {"ab{300,}", 3}, {"(?i)(?:k|K|a){3000}y", 14}, {"(a|b){4500}z", 6}, {"[a]\\{9}c{999}", 9}, {"\\Q{9}\\Ea{201}", 9}, {"a{0,201}", 2}, {"a{,999}", 2}, {"(?#{999})a{250}", 11}, {"a{5, 300}", 2}, {"a{ 300 }", 2}, {"a{ 5,300}", 2}, {"a{ , 300}", 2}, {"a{5 ,300 }", 2}, {"a{ 201,}", 2}};
        for (const auto &b : bad) {
            const FindPattern p = regexPattern(QString::fromLatin1(b.pattern), false);
            QVERIFY2(p.error.contains(QStringLiteral("A repeat count over 200 at character %1 ").arg(b.at)), qPrintable(QString::fromLatin1(b.pattern) + QStringLiteral(": ") + p.error));
            QVERIFY2(scanRegex(QStringLiteral("abcabc"), p, 0, 10).hits.isEmpty(), b.pattern);
        }
        for (const char *good : {"a{200}", "a{0,200}", "a{200,}", "a{2}", "a{,5}", "a{1,2", "a{x}", "[{999}]", "\\{999\\}", "\\Q{999}\\E", "(?#{999})", "\\x{263}", "\\p{Lu}{3}", "a{999", "a{abc}", "a{ , }", "a{ }", "a{ 1 2 }", "a{ 5, 200 }", "a{ 999 x}"})
            QVERIFY2(regexPattern(QString::fromLatin1(good), false).error.isEmpty(), good);
        QCOMPARE(scanRegex(QString(300, QLatin1Char('a')), regexPattern(QStringLiteral("a{200}"), false), 0, 10).hits.size(), 1);
    }

    void aLongRunThatEndsEveryRetryStopsOnTheBudgetOfTextHandedToTheEngine()
    {
        const QString run = QString(190000, QLatin1Char('a')) + QLatin1Char('x');
        for (const char *pattern : {"[ab]+c", "a+$"}) {
            const RegexScan r = scanRegex(run, regexPattern(QString::fromLatin1(pattern), false), 0, 10);
            QVERIFY2(r.limited && !r.done && r.hits.isEmpty(), pattern);
            QVERIFY2(r.rerun > kRegexRerunBudget && r.rerun <= kRegexRerunBudget + kRegexContextMost, pattern);
        }
        // Ordinary long paragraphs never come near it.
        QString prose;
        for (int i = 0; prose.size() < 150000; ++i) prose += QStringLiteral("The quick brown fox, %1 jumps over the lazy dog on 2024-03-%2. ").arg(i * 7).arg(10 + i % 20);
        for (const char *pattern : {"\\w+", "[a-z]+ing\\b", "\\d+-\\d+", "(\\w+) \\1", "a+$", "[a-z]+\\s"}) {
            const RegexScan r = scanRegex(prose, regexPattern(QString::fromLatin1(pattern), false), 0, 1000000);
            QVERIFY2(!r.limited, pattern);
            QVERIFY2(r.rerun < kRegexRerunBudget / 100, pattern);
        }
    }

    void extendedModeIsRefusedInEveryFormAndTheOtherFlagsAreNot()
    {
        for (const char *bad : {"(?x)a b", "(?xx)a b", "(?ix)a b", "(?x:a b)", "a(?s-i)b(?xi:c)", "(?x)a # [\n(?=b)b", "(?^x)a"})
            QVERIFY2(regexPattern(QString::fromLatin1(bad), false).error.contains(QStringLiteral("extended")), bad);
        QVERIFY(regexPattern(QStringLiteral("(?x)a"), false).error.contains(QStringLiteral("at character 1.")));
        for (const char *good : {"(?i)a", "(?s)a", "(?i:a)", "(?-x)a", "(?i-x:a)", "(?<xx>a)", "(?P<x>a)", "[(?x)]", "\\(?x\\)", "\\Q(?x)\\E", "(?:x)"})
            QVERIFY2(regexPattern(QString::fromLatin1(good), false).error.isEmpty(), good);
    }

    void theScanAsksBetweenWindowsWhetherToGoOnAndStopsAtOnce()
    {
        const QString text(100000, QLatin1Char('b'));
        for (const char *pattern : {"z", "z\\nz"}) {   // (one paragraph; and a pattern across paragraphs, which is searched as one text)
            const FindPattern p = regexPattern(QString::fromLatin1(pattern), false);
            int asked = 0;
            RegexScan s = scanRegex(text, p, 0, 10, [&](int units) {
                ++asked;
                return units < 3;
            });
            QVERIFY2(s.cancelled && !s.done, pattern);
            QCOMPARE(asked, 3);
            QCOMPARE(s.calls, 3);   // (a miss over the whole text is not one call)
        }
        const RegexScan all = scanRegex(text, regexPattern(QStringLiteral("z"), false), 0, 10);
        QVERIFY(all.done);
        QVERIFY(all.calls >= 100000 / kRegexOwned - 1 && all.calls <= 100000 / kRegexOwned + 1);   // (one call for every kRegexOwned places)
    }

    void aMatchOfNoCharactersIsFoundOnceAndTheSearchGoesOneCharacterOn()
    {
        auto at = [](const char *pattern, const QString &text) {
            QList<int> out;
            for (const RegexHit &h : scanRegex(text, regexPattern(QString::fromLatin1(pattern), false), 0, 100).hits) out << h.first * 100 + h.second;
            return out;
        };
        QCOMPARE(at("x*", QStringLiteral("abc")), (QList<int>{0, 101, 202, 303}));
        QCOMPARE(at("^", QStringLiteral("ab\ncd")), (QList<int>{0, 303}));
        QCOMPARE(at("$", QStringLiteral("ab\ncd")), (QList<int>{202, 505}));
        QCOMPARE(at("\\b", QStringLiteral("ab cd")), (QList<int>{0, 202, 303, 505}));
        QCOMPARE(at("a*", QStringLiteral("baac")), (QList<int>{0, 103, 303, 404}));
        const RegexScan s = scanRegex(QStringLiteral("abc"), regexPattern(QStringLiteral("^"), false), 0, 100);
        QVERIFY(s.done);
    }

    void theEnginesLimitOfWorkIsAnErrorAndNotNoMatch()
    {
        const QString text = QString(40, QLatin1Char('a')) + QLatin1Char('b');
        const RegexScan s = scanRegex(text, regexPattern(QStringLiteral("(a|aa)+c|b"), false), 0, 10);
        QVERIFY(s.limited && !s.done && !s.cancelled);
        const RegexScan t = scanRegex(text, regexPattern(QStringLiteral("^(a+)+$"), false), 0, 10);
        QVERIFY(t.limited);
        // A pattern the engine finishes is not one that hit the limit, with a match or without.
        const RegexScan ok = scanRegex(text, regexPattern(QStringLiteral("b"), false), 0, 10);
        QVERIFY(!ok.limited && ok.done && ok.hits.size() == 1);
        QVERIFY(!scanRegex(text, regexPattern(QStringLiteral("z"), false), 0, 10).limited);
    }

    void advancedFindReadsSoundsFormsAndLettersWithPunctuationBetween()
    {
        QCOMPARE(soundexOf(QStringLiteral("Smith")), QStringLiteral("S530"));
        QCOMPARE(soundexOf(QStringLiteral("smyth")), QStringLiteral("S530"));
        QCOMPARE(soundexOf(QStringLiteral("Robert")), QStringLiteral("R163"));
        QCOMPARE(soundexOf(QStringLiteral("Rupert")), QStringLiteral("R163"));
        QCOMPARE(soundexOf(QStringLiteral("Tymczak")), QStringLiteral("T522"));
        QCOMPARE(soundexOf(QStringLiteral("Pfister")), QStringLiteral("P236"));
        QCOMPARE(soundexOf(QStringLiteral("123")), QString());
        QCOMPARE(wordStem(QStringLiteral("Running")), wordStem(QStringLiteral("runs")));
        QCOMPARE(wordStem(QStringLiteral("ran")), wordStem(QStringLiteral("run")));
        QCOMPARE(wordStem(QStringLiteral("making")), wordStem(QStringLiteral("made")));
        QCOMPARE(wordStem(QStringLiteral("tries")), wordStem(QStringLiteral("try")));
        QCOMPARE(wordStem(QStringLiteral("buses")), wordStem(QStringLiteral("bus")));
        QCOMPARE(wordStem(QStringLiteral("walked")), wordStem(QStringLiteral("walking")));
        QVERIFY(wordStem(QStringLiteral("string")) != wordStem(QStringLiteral("str")));
        QVERIFY(wordStem(QStringLiteral("cat")) != wordStem(QStringLiteral("cart")));
        auto all = [](const QString &text, AdvancedFind o) {
            QStringList out;
            for (int at = 0;;) {
                const QPair<int, int> m = advancedMatch(text, at, o);
                if (m.first < 0) break;
                out << text.mid(m.first, m.second - m.first);
                at = std::max(m.second, at + 1);
            }
            return out;
        };
        AdvancedFind o;
        o.query = QStringLiteral("Smith");
        o.soundsLike = true;
        QCOMPARE(all(QStringLiteral("Mr. Smyth met Smith and Schmidt, not Jones."), o), (QStringList{"Smyth", "Smith", "Schmidt"}));   // (Schmidt has the same code, S530)
        o = AdvancedFind();
        o.query = QStringLiteral("run");
        o.wordForms = true;
        QCOMPARE(all(QStringLiteral("He runs, ran, and was running; a rung and a runner."), o), (QStringList{"runs", "ran", "running", "runner"}));   // ("rung" is another word)
        o.query = QStringLiteral("big dog");
        QCOMPARE(all(QStringLiteral("Two bigger dogs; one big dog; a big, dog."), o), (QStringList{"bigger dogs", "big dog"}));
        o = AdvancedFind();
        o.query = QStringLiteral("e-mail");
        o.ignorePunctuation = true;
        QCOMPARE(all(QStringLiteral("email, e-mail, e.mail, e mail"), o), (QStringList{"email", "e-mail", "e.mail"}));
        o.ignorePunctuation = false;
        o.ignoreSpaces = true;
        o.query = QStringLiteral("e mail");
        QCOMPARE(all(QStringLiteral("email, e-mail, e   mail, e\tmail"), o), (QStringList{"email", "e   mail", "e\tmail"}));
        o.wholeWords = true;
        o.query = QStringLiteral("ab");
        QCOMPARE(all(QStringLiteral("a b, cab, a  b"), o), (QStringList{"a b", "a  b"}));
        o = AdvancedFind();
        o.query = QStringLiteral("AB");
        o.ignoreSpaces = true;
        o.matchCase = true;
        QCOMPARE(all(QStringLiteral("a b A B ab AB"), o), (QStringList{"A B", "AB"}));
        // A search that has nothing to look for finds nothing.
        o = AdvancedFind();
        o.ignorePunctuation = true;
        o.query = QStringLiteral("-.");
        QVERIFY(advancedMatch(QStringLiteral("a-b"), 0, o).first < 0);
        // Format filters.
        FormatFilter f;
        QVERIFY(!f.any());
        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        QTextCharFormat plain;
        f.bold = 1;
        QVERIFY(f.any() && f.matchesChar(bold) && !f.matchesChar(plain));
        f.bold = 0;
        QVERIFY(!f.matchesChar(bold) && f.matchesChar(plain));
        f = FormatFilter();
        f.font = QStringLiteral("arial");
        QTextCharFormat arial;
        arial.setFontFamilies({QStringLiteral("Arial")});
        QVERIFY(f.matchesChar(arial) && !f.matchesChar(plain));
        f = FormatFilter();
        f.underline = 1;
        f.highlighted = 1;
        QTextCharFormat both;
        both.setFontUnderline(true);
        both.setProperty(tp::HighlightRefP, QStringLiteral("rgb:FFFF00"));
        QVERIFY(f.matchesChar(both));
        both.setFontUnderline(false);
        QVERIFY(!f.matchesChar(both));
        f = FormatFilter();
        f.style = QStringLiteral("Heading1");
        QVERIFY(f.matchesStyle(QStringLiteral("Heading1")) && !f.matchesStyle(QString()));
        // By alignment and by language.
        f = FormatFilter();
        f.align = 1;
        QTextBlockFormat centered, left;
        centered.setAlignment(Qt::AlignHCenter);
        QVERIFY(f.any() && f.matchesParagraph(centered) && !f.matchesParagraph(left));
        f.align = 0;
        QVERIFY(f.matchesParagraph(left) && !f.matchesParagraph(centered));
        f = FormatFilter();
        f.language = QStringLiteral("fr-FR");
        QTextCharFormat french;
        french.setProperty(tp::Language, QStringLiteral("fr_FR"));
        QVERIFY(f.any() && f.matchesChar(french) && !f.matchesChar(plain) && f.matchesChar(plain, QStringLiteral("fr-FR")));
        // By indent, spacing, and tab stops.
        f = FormatFilter();
        QTextBlockFormat indented;
        indented.setLeftMargin(36);
        indented.setTextIndent(-18);
        indented.setBottomMargin(12);
        indented.setLineHeight(200, QTextBlockFormat::ProportionalHeight);
        f.left = 36;
        QVERIFY(f.any() && f.matchesParagraph(indented) && !f.matchesParagraph(left));
        f.left = 36.02;   // (within half a twentieth of a point)
        QVERIFY(f.matchesParagraph(indented));
        f.left = 36.04;
        QVERIFY(!f.matchesParagraph(indented));
        f = FormatFilter();
        f.first = 2;
        f.firstBy = 18;
        QVERIFY(f.matchesParagraph(indented));
        f.first = 1;
        QVERIFY(!f.matchesParagraph(indented));
        f = FormatFilter();
        f.lineKind = 2;
        QVERIFY(f.matchesParagraph(indented) && !f.matchesParagraph(left));
        f.lineKind = 5;
        f.lineAmount = 2;
        QVERIFY(f.matchesParagraph(indented));
        f.lineAmount = 2.5;
        QVERIFY(!f.matchesParagraph(indented));
        f = FormatFilter();
        f.left = 36;
        f.after = 12;
        QVERIFY(f.matchesParagraph(indented));
        f.after = 6;
        QVERIFY(!f.matchesParagraph(indented));
        QTextBlockFormat tabbed;
        TabStopEntry stop;
        stop.position = 144;
        stop.type = QTextOption::CenterTab;
        stop.leader = QLatin1Char('.');
        setTabStopsOf(tabbed, {stop});
        f = FormatFilter();
        f.tabAt = 144;
        f.tabKind = 1;
        f.tabLeader = 1;
        QVERIFY(f.any() && f.matchesParagraph(tabbed) && !f.matchesParagraph(left));
        f.tabKind = 2;
        QVERIFY(!f.matchesParagraph(tabbed));
        // Out-of-range values come back within what the windows take; an unset one stays unset.
        f = FormatFilter();
        f.left = 1e9;
        f.after = -5;
        f.tabAt = 99999;
        f.lineKind = 5;
        f.lineAmount = 100;
        f.clampParagraphChoices();
        QCOMPARE(f.left, FormatFilter::kMostLength);
        QCOMPARE(f.after, -1.0);
        QCOMPARE(f.tabAt, 1584.0);
        QCOMPARE(f.lineAmount, 20.0);
    }

    void theFindPaneFindsByAlignmentAndByLanguage()
    {
        const QByteArray styles = "<w:style w:type=\"paragraph\" w:styleId=\"Mid\"><w:name w:val=\"Mid\"/><w:pPr><w:jc w:val=\"center\"/></w:pPr></w:style>"
                                  "<w:style w:type=\"paragraph\" w:styleId=\"FrenchStyle\"><w:name w:val=\"French Style\"/><w:rPr><w:lang w:val=\"fr-FR\"/></w:rPr></w:style>";
        const QByteArray body = para(run("Left words"))
                                + para(run("Styled words"), "<w:pStyle w:val=\"Mid\"/>")
                                + para(run("Direct words"), "<w:jc w:val=\"center\"/>")
                                + para(run("Right words"), "<w:jc w:val=\"right\"/>")
                                + para(run("Justified words"), "<w:jc w:val=\"both\"/>")
                                + para(run("Bonjour ", "<w:lang w:val=\"fr-FR\"/>") + run("hello words"))
                                + para(run("Styled French"), "<w:pStyle w:val=\"FrenchStyle\"/>");
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body, QByteArray(), styles)), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        QLabel *label = pane->findChild<QLabel *>(QStringLiteral("findFormatLabel"));
        // Alignment alone: each paragraph with it is a match, from its style or by hand.
        write::FormatFilter f;
        f.align = 1;
        pane->setFormatFilter(f);
        QTRY_COMPARE(pane->matchCount(), 2);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Styled words"));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Direct words"));
        QVERIFY(label->isVisible() && label->text().contains(w.act(QStringLiteral("fmt.alignCenter"))->text()));
        f.align = 2;
        pane->setFormatFilter(f);
        QTRY_COMPARE(pane->matchCount(), 1);
        f.align = 3;
        pane->setFormatFilter(f);
        QTRY_COMPARE(pane->matchCount(), 1);
        // With words, the match must lie in such a paragraph.
        f.align = 1;
        pane->setFormatFilter(f);
        pane->findBox()->setText(QStringLiteral("words"));
        QTRY_COMPARE(pane->matchCount(), 2);
        // Replace All is limited by it.
        pane->replaceBox()->setText(QStringLiteral("text"));
        pane->replaceAll();
        QVERIFY(w.document()->story()->toPlainText().startsWith(QStringLiteral("Left words\nStyled text\nDirect text\nRight words\n")));
        // The language, alone: each stretch in it, by hand or from a style.
        pane->findBox()->clear();
        f = write::FormatFilter();
        f.language = QStringLiteral("fr-FR");
        pane->setFormatFilter(f);
        QTRY_COMPARE(pane->matchCount(), 2);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Bonjour "));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Styled French"));
        QVERIFY(label->text().contains(jp::dict::languageName(QStringLiteral("fr-FR"))));
        // With words.
        pane->findBox()->setText(QStringLiteral("French"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->findBox()->setText(QStringLiteral("words"));
        QTRY_COMPARE(pane->matchCount(), 0);
        f.language = QStringLiteral("en-US");
        pane->setFormatFilter(f);
        QTRY_COMPARE(pane->matchCount(), 4);
        // Replace All, in the language only.
        f.language = QStringLiteral("fr-FR");
        pane->setFormatFilter(f);
        pane->findBox()->setText(QStringLiteral("Bonjour"));
        pane->replaceBox()->setText(QStringLiteral("Salut"));
        pane->replaceAll();
        QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("Salut hello words")));
        // Cleared.
        pane->setFormatFilter(write::FormatFilter());
        QVERIFY(!label->isVisible());
    }

    void theFindPaneFindsByIndentSpacingAndTabStops()
    {
        const QByteArray styles = "<w:style w:type=\"paragraph\" w:styleId=\"Deep\"><w:name w:val=\"Deep\"/><w:pPr><w:tabs><w:tab w:val=\"right\" w:pos=\"3600\" w:leader=\"dot\"/></w:tabs>"
                                  "<w:spacing w:after=\"240\" w:line=\"480\" w:lineRule=\"auto\"/><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:style>";
        const QByteArray body = para(run("Plain words"))
                                + para(run("Styled words"), "<w:pStyle w:val=\"Deep\"/>")
                                + para(run("Direct words"), "<w:tabs><w:tab w:val=\"right\" w:pos=\"3600\" w:leader=\"dot\"/></w:tabs><w:spacing w:after=\"240\" w:line=\"480\" w:lineRule=\"auto\"/><w:ind w:left=\"720\" w:hanging=\"360\"/>")
                                + para(run("Near words"), "<w:spacing w:before=\"240\"/><w:ind w:left=\"720\" w:right=\"360\" w:firstLine=\"360\"/>")
                                + para(run("Off words"), "<w:spacing w:after=\"240\" w:line=\"480\" w:lineRule=\"auto\"/><w:ind w:left=\"740\" w:hanging=\"360\"/>")
                                + para(run("Center words"), "<w:tabs><w:tab w:val=\"center\" w:pos=\"2880\" w:leader=\"dot\"/></w:tabs>")
                                + para(run("Left words"), "<w:tabs><w:tab w:val=\"left\" w:pos=\"2880\"/></w:tabs><w:spacing w:line=\"280\" w:lineRule=\"exact\"/>")
                                + para(run("Decimal words"), "<w:tabs><w:tab w:val=\"center\" w:pos=\"1440\"/><w:tab w:val=\"decimal\" w:pos=\"3600\"/></w:tabs>");
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body, QByteArray(), styles)), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        QLabel *label = pane->findChild<QLabel *>(QStringLiteral("findFormatLabel"));
        const auto expect = [&](const write::FormatFilter &f, int n) {
            pane->setFormatFilter(f);
            QTRY_COMPARE(pane->matchCount(), n);
        };
        write::FormatFilter f;
        // Each value alone (the left indent is the style's, the direct, and the first-line paragraph's).
        f.left = 36;
        expect(f, 3);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Styled words"));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Direct words"));
        QVERIFY(label->isVisible() && label->text().contains(QCoreApplication::translate("jp::write::Dialogs", "Indentation, left")));
        f = write::FormatFilter();
        f.right = 18;
        expect(f, 1);
        f = write::FormatFilter();
        f.first = 2;
        f.firstBy = 18;
        expect(f, 3);   // (hanging: styled, direct, and the one-point-off)
        f.first = 1;
        expect(f, 1);
        f.first = 0;
        expect(f, 4);   // (no special indent: plain and the three tab ones)
        f = write::FormatFilter();
        f.before = 12;
        expect(f, 1);
        f = write::FormatFilter();
        f.after = 12;
        expect(f, 3);
        f = write::FormatFilter();
        f.lineKind = 2;
        expect(f, 3);
        f.lineKind = 5;
        f.lineAmount = 2;
        expect(f, 3);
        f.lineKind = 4;
        f.lineAmount = 14;
        expect(f, 1);
        f.lineKind = 3;
        expect(f, 0);
        // Two together; one that differs by a single value is not a match.
        f = write::FormatFilter();
        f.left = 36;
        f.first = 2;
        f.firstBy = 18;
        expect(f, 2);
        f.after = 12;
        expect(f, 2);
        f.after = 6;
        expect(f, 0);
        f = write::FormatFilter();
        f.left = 37;
        f.lineKind = 2;
        expect(f, 1);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Off words"));
        // With words, and Replace All limited by it.
        f = write::FormatFilter();
        f.left = 36;
        f.first = 2;
        f.firstBy = 18;
        pane->setFormatFilter(f);
        pane->findBox()->setText(QStringLiteral("words"));
        QTRY_COMPARE(pane->matchCount(), 2);
        pane->replaceBox()->setText(QStringLiteral("text"));
        pane->replaceAll();
        QVERIFY(w.document()->story()->toPlainText().startsWith(QStringLiteral("Plain words\nStyled text\nDirect text\nNear words\nOff words\n")));
        // Tab stops: a position, a kind, and a leader, alone and together.
        pane->findBox()->clear();
        f = write::FormatFilter();
        f.tabAt = 144;
        expect(f, 2);
        f = write::FormatFilter();
        f.tabKind = 1;
        expect(f, 2);
        f.tabAt = 144;
        expect(f, 1);
        f = write::FormatFilter();
        f.tabLeader = 1;
        expect(f, 3);
        QVERIFY(label->text().contains(QCoreApplication::translate("jp::write::Dialogs", "Dots")));
        f.tabKind = 2;
        f.tabAt = 180;
        expect(f, 2);   // (the style's and the direct: right, dots, 180 points)
        f.tabAt = 144;
        expect(f, 0);   // (one value off)
        f = write::FormatFilter();
        f.tabKind = 3;
        expect(f, 1);
        f.tabKind = 4;
        expect(f, 0);
        f = write::FormatFilter();
        f.tabAt = 144;
        f.tabKind = 0;
        pane->setFormatFilter(f);
        pane->findBox()->setText(QStringLiteral("words"));
        QTRY_COMPARE(pane->matchCount(), 1);
        // The Format menu's windows set the same values, within what they take; No Formatting clears them.
        pane->findBox()->clear();
        QMenu *menu = pane->formatButton()->menu();
        const auto entry = [&](const QString &text) {
            for (QAction *a : menu->actions())
                if (a->text() == text) return a;
            return static_cast<QAction *>(nullptr);
        };
        QVERIFY(entry(QStringLiteral("Paragraph...")) && entry(QStringLiteral("Tabs...")));
        withDialog([&] { entry(QStringLiteral("Paragraph..."))->trigger(); }, QStringLiteral("findParagraphDialog"), [](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("useLeft"))->setChecked(true);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("left"))->setValue(36);
            d->findChild<QCheckBox *>(QStringLiteral("useSpecial"))->setChecked(true);
            d->findChild<QComboBox *>(QStringLiteral("special"))->setCurrentIndex(2);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("by"))->setValue(18);
        });
        QCOMPARE(pane->formatFilter().left, 36.0);
        QCOMPARE(pane->formatFilter().first, 2);
        withDialog([&] { entry(QStringLiteral("Tabs..."))->trigger(); }, QStringLiteral("findTabsDialog"), [](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("usePosition"))->setChecked(true);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("tabPosition"))->setValue(180);
        });
        QCOMPARE(pane->formatFilter().tabAt, 180.0);
        QCOMPARE(pane->formatFilter().tabKind, 0);   // (kept from before: the window shows what is set)
        f = write::FormatFilter();
        f.left = 1e9;
        f.tabAt = 1e9;
        pane->setFormatFilter(f);
        QCOMPARE(pane->formatFilter().left, write::FormatFilter::kMostLength);
        QCOMPARE(pane->formatFilter().tabAt, 1584.0);
        entry(QStringLiteral("No Formatting"))->trigger();
        QVERIFY(!pane->formatFilter().any() && !label->isVisible());
        QTRY_COMPARE(pane->matchCount(), 0);
    }

    void theFindPaneSearchesBySoundByWordFormsAndByLettersWithPunctuationBetween()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("Mr. Smyth met Smith, who is running; he runs, ran, and e-mail came by email.")))), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane && pane->soundsLike() && pane->wordForms() && pane->ignorePunctuation() && pane->ignoreSpaces() && pane->specialButton() && pane->formatButton());
        pane->findBox()->setText(QStringLiteral("Smith"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->soundsLike()->setChecked(true);
        QTRY_COMPARE(pane->matchCount(), 2);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Smyth"));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Smith"));
        QVERIFY(!pane->wordForms()->isEnabled());   // (one reading at a time)
        pane->soundsLike()->setChecked(false);
        pane->findBox()->setText(QStringLiteral("run"));
        QTRY_COMPARE(pane->matchCount(), 2);   // (the letters alone: "running" and "runs")
        pane->wordForms()->setChecked(true);
        QTRY_COMPARE(pane->matchCount(), 3);   // (and "ran")
        pane->findBox()->setText(QStringLiteral("ran"));
        QTRY_COMPARE(pane->matchCount(), 3);
        pane->wordForms()->setChecked(false);
        pane->findBox()->setText(QStringLiteral("email"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->ignorePunctuation()->setChecked(true);
        QTRY_COMPARE(pane->matchCount(), 2);
        pane->findBox()->setText(QStringLiteral("e-mail"));
        QTRY_COMPARE(pane->matchCount(), 2);
        // Replace All reads the same way and is one step.
        pane->replaceBox()->setText(QStringLiteral("message"));
        const quint64 serial = w.document()->nextStepSerial();
        pane->replaceAll();
        QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("and message came by message.")));
        QCOMPARE(w.document()->nextStepSerial(), serial + 1);
    }

    void theSpecialCodesWorkWithoutWildcardsAndTheMenuTypesThem()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("a? b*")) + para("<w:r><w:t>c</w:t><w:tab/><w:t>d 12</w:t></w:r>") + para(run("end")))), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("^p"));
        QTRY_COMPARE(pane->matchCount(), 2);
        pane->findBox()->setText(QStringLiteral("^t"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->findBox()->setText(QStringLiteral("^#^#"));
        QTRY_COMPARE(pane->matchCount(), 1);
        // The other characters are themselves: "?" is a question mark here, not any letter.
        pane->findBox()->setText(QStringLiteral("a?^p"));
        QTRY_COMPARE(pane->matchCount(), 0);
        pane->findBox()->setText(QStringLiteral("b*^p"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->findBox()->clear();
        QAction *digit = nullptr;
        for (QAction *a : pane->specialButton()->menu()->actions())
            if (a->data().toString() == QStringLiteral("^#")) digit = a;
        QVERIFY(digit);
        digit->trigger();
        QCOMPARE(pane->findBox()->text(), QStringLiteral("^#"));
        QTRY_COMPARE(pane->matchCount(), 2);
    }

    void theFindPaneFindsByFormatWithOrWithoutText()
    {
        const QByteArray body = para(run("Plain words ") + run("bold words", "<w:b/>") + run(" and plain end")) + para(run("A second bold line", "<w:b/>"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        write::FormatFilter bold;
        bold.bold = 1;
        pane->setFormatFilter(bold);
        // Only the look: each stretch of bold text is a match.
        QTRY_COMPARE(pane->matchCount(), 2);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("bold words"));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("A second bold line"));
        // A word, and the look.
        pane->findBox()->setText(QStringLiteral("words"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->findBox()->setText(QStringLiteral("plain"));
        QTRY_COMPARE(pane->matchCount(), 0);
        bold.bold = 0;
        pane->setFormatFilter(bold);
        QTRY_COMPARE(pane->matchCount(), 2);
        QVERIFY(pane->findChild<QLabel *>(QStringLiteral("findFormatLabel"))->isVisible());
        // Replace All changes the words that have the look and no others.
        bold.bold = 1;
        pane->setFormatFilter(bold);
        pane->findBox()->setText(QStringLiteral("words"));
        pane->replaceBox()->setText(QStringLiteral("text"));
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("Plain words bold text and plain end\nA second bold line"));
        pane->setFormatFilter(write::FormatFilter());
        QVERIFY(!pane->findChild<QLabel *>(QStringLiteral("findFormatLabel"))->isVisible());
    }

    void findHighlightsAlsoShowInTableCellsAndHeaders()
    {
        auto yellow = [](QWidget *view) {
            const QImage img = view->grab().toImage();
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    if (c.red() > 200 && c.green() > 200 && c.blue() < 170) ++n;
                }
            return n;
        };
        const QByteArray cell = "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>needle in a cell</w:t></w:r></w:p></w:tc>";
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"4000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>" + cell + cell + "</w:tr></w:tbl>";
        const QByteArray sect = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdHead\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
        office::PackageWriter pw;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        pw.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + para(run("body text")) + table + para(run("end")) + sect + "</w:body></w:document>"),
                   QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        pw.addPart(QStringLiteral("/word/header1.xml"), xml(QByteArray("<w:hdr ") + kNs + "><w:p><w:r><w:t>needle in the header</w:t></w:r></w:p></w:hdr>"),
                   QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
        pw.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        pw.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdHead"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        w.setDocument(open(pw.finish()), QString());
        w.act(QStringLiteral("edit.find"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        QTest::qWait(50);
        const int none = yellow(w.view()->viewport());
        pane->findBox()->setText(QStringLiteral("needle"));
        QTRY_COMPARE(pane->matchCount(), 2);   // (the two cells: the header is counted by the pages as they draw it)
        QTRY_VERIFY(yellow(w.view()->viewport()) > none + 300);
        shot(&w, QStringLiteral("find-cells-header.png"));
        // The cells alone, then the header alone: each adds its own band.
        const int both = yellow(w.view()->viewport());
        QVERIFY(!pane->matchesInSideStory(w.document()->headerFooterStory(0, false, 0)).isEmpty());
        pane->findBox()->setText(QStringLiteral("cell"));
        QTRY_COMPARE(pane->matchCount(), 2);
        QTRY_VERIFY(yellow(w.view()->viewport()) < both);
        QTRY_VERIFY(yellow(w.view()->viewport()) > none + 200);
        QVERIFY(pane->matchesInSideStory(w.document()->headerFooterStory(0, false, 0)).isEmpty());
    }

    // (With filler paragraphs the note's mark is on the last paragraph, a page or more below the first.)
    static QByteArray bodyParagraphs(bool bodyNeedle, int filler)
    {
        const QByteArray ref = "<w:r><w:footnoteReference w:id=\"2\"/></w:r>";
        const QByteArray first = run(bodyNeedle ? "body needle text" : "body text");
        if (filler == 0) return para(first + ref) + para(run("end"));
        QByteArray out = para(first);
        for (int i = 0; i < filler; ++i) out += para(run("filler line"));
        return out + para(run("last") + ref);
    }

    // A document with a header, a footer, and a note that each hold "needle", and a body that does not (Find Next, Replace, and Replace All must reach them).
    QByteArray docWithSideNeedles(bool bodyNeedle = false, int fillerParagraphs = 0)
    {
        const QByteArray sect = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdHead\"/><w:footerReference w:type=\"default\" r:id=\"rIdFoot\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
        office::PackageWriter pw;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QString wml = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
        pw.addPart(QStringLiteral("/word/document.xml"),
                   xml(QByteArray("<w:document ") + kNs + "><w:body>" + bodyParagraphs(bodyNeedle, fillerParagraphs) + sect + "</w:body></w:document>"),
                   wml + QStringLiteral("document.main+xml"));
        pw.addPart(QStringLiteral("/word/header1.xml"), xml(QByteArray("<w:hdr ") + kNs + "><w:p><w:r><w:t>needle in the header</w:t></w:r></w:p></w:hdr>"), wml + QStringLiteral("header+xml"));
        pw.addPart(QStringLiteral("/word/footer1.xml"), xml(QByteArray("<w:ftr ") + kNs + "><w:p><w:r><w:t>the footer needle</w:t></w:r></w:p></w:ftr>"), wml + QStringLiteral("footer+xml"));
        pw.addPart(QStringLiteral("/word/footnotes.xml"),
                   xml(QByteArray("<w:footnotes ") + kNs + "><w:footnote w:id=\"2\"><w:p><w:r><w:footnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> a note needle</w:t></w:r></w:p></w:footnote></w:footnotes>"),
                   wml + QStringLiteral("footnotes+xml"));
        pw.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        pw.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdHead"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
        pw.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdFoot"), rel + QStringLiteral("footer"), QStringLiteral("/word/footer1.xml"));
        pw.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
        return pw.finish();
    }

    void findNextAndReplaceReachHeadersFootersAndNotes()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        w.setDocument(open(docWithSideNeedles()), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        pane->findBox()->setText(QStringLiteral("needle"));
        pane->replaceBox()->setText(QStringLiteral("pin"));
        QTRY_VERIFY(pane->matchCount() == 0);
        // The body has none: the search goes on into the header, then the footer, then the note, then (nothing in the text) round to the header again.
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("needle"));
        QVERIFY(w.view()->editedSideStory() != nullptr);
        QCOMPARE(w.view()->editedSideStory(), w.document()->headerFooterStory(0, false, 0));
        QVERIFY2(pane->status().contains(QStringLiteral("header of page 1")), qPrintable(pane->status()));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->editedSideStory(), w.document()->headerFooterStory(0, true, 0));
        QVERIFY2(pane->status().contains(QStringLiteral("footer of page 1")), qPrintable(pane->status()));
        QVERIFY(pane->findNext());
        int id = 0;
        QVERIFY(w.view()->editedSideStory() && w.document()->footnoteIdOf(w.view()->editedSideStory(), &id));
        QVERIFY2(pane->status().contains(QStringLiteral("note on page 1")), qPrintable(pane->status()));
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("needle"));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->editedSideStory(), w.document()->headerFooterStory(0, false, 0));
        // Replace swaps the match in the header and goes on to the footer.
        pane->replaceOne();
        QCOMPARE(w.document()->headerFooterStory(0, false, 0)->toPlainText(), QStringLiteral("pin in the header"));
        QCOMPARE(w.view()->editedSideStory(), w.document()->headerFooterStory(0, true, 0));
        shot(&w, QStringLiteral("find-reaches-footer.png"));
        // Replace All swaps the other two, and one Undo brings back every change.
        pane->replaceAll();
        QVERIFY2(pane->status().contains(QStringLiteral("2")), qPrintable(pane->status()));
        QCOMPARE(w.document()->headerFooterStory(0, true, 0)->toPlainText(), QStringLiteral("the footer pin"));
        QVERIFY(w.document()->editableFootnote(2)->toPlainText().contains(QStringLiteral("a note pin")));
        QVERIFY(!pane->findNext());
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->headerFooterStory(0, true, 0)->toPlainText(), QStringLiteral("the footer needle"));
        QVERIFY(w.document()->editableFootnote(2)->toPlainText().contains(QStringLiteral("a note needle")));
        QCOMPARE(w.document()->headerFooterStory(0, false, 0)->toPlainText(), QStringLiteral("pin in the header"));
    }

    void replaceAllInTextAndHeaderIsOneUndoStep()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        w.setDocument(open(docWithSideNeedles(true)), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        pane->findBox()->setText(QStringLiteral("needle"));
        pane->replaceBox()->setText(QStringLiteral("pin"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->replaceAll();
        QVERIFY2(pane->status().contains(QStringLiteral("4")), qPrintable(pane->status()));
        QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("body pin text")));
        QCOMPARE(w.document()->headerFooterStory(0, false, 0)->toPlainText(), QStringLiteral("pin in the header"));
        QVERIFY(w.document()->undo());
        QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("body needle text")));
        QCOMPARE(w.document()->headerFooterStory(0, false, 0)->toPlainText(), QStringLiteral("needle in the header"));
        QCOMPARE(w.document()->headerFooterStory(0, true, 0)->toPlainText(), QStringLiteral("the footer needle"));
    }

    // Three headings of two levels, each with a paragraph or two under it.
    static QByteArray headingsDoc()
    {
        auto heading = [](const char *text, int level) { return para(run(text), "<w:outlineLvl w:val=\"" + QByteArray::number(level) + "\"/>"); };
        return makeDocx(heading("Alpha", 0) + para(run("under alpha one")) + para(run("under alpha two")) + heading("Alpha child", 1) + para(run("under the child")) + heading("Beta", 0) +
                        para(run("under beta")));
    }

    void collapsingAHeadingHidesItsParagraphsOnTheScreenOnly()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(headingsDoc()), QString());
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        const QString text = w.document()->story()->toPlainText();
        const int beta = int(text.indexOf(QStringLiteral("Beta"))), child = int(text.indexOf(QStringLiteral("Alpha child")));
        QRect before, after, line;
        QVERIFY(w.view()->positionRect(beta, &before));
        const QByteArray saved = w.document()->toDocx();
        QVERIFY(w.view()->toggleHeadingCollapsed(0));
        QVERIFY(headingCollapsed(*w.document(), 0));
        QVERIFY(hiddenByCollapse(*w.document(), text.indexOf(QStringLiteral("under alpha two"))));
        QVERIFY(hiddenByCollapse(*w.document(), child));   // (the lower heading goes with what is under the higher one)
        QVERIFY(!hiddenByCollapse(*w.document(), beta));
        QTRY_VERIFY(w.view()->positionRect(beta, &after) && after.top() < before.top() - 60);
        QVERIFY(w.view()->positionRect(0, &line));
        QCOMPARE(w.document()->story()->toPlainText(), text);   // (the text is as it was)
        // The paper and the file are of every paragraph: the file is the same, and the pages are laid out as they were while one is made.
        QCOMPARE(w.document()->toDocx(), saved);
        w.document()->suspendCollapse(true);
        QTRY_VERIFY(w.view()->positionRect(beta, &after) && after.top() == before.top());
        w.document()->suspendCollapse(false);
        QTRY_VERIFY(w.view()->positionRect(beta, &after) && after.top() < before.top() - 60);
        shot(&w, QStringLiteral("collapse-heading.png"));
        // Opening it brings them back; a paragraph that is no heading does not collapse.
        QVERIFY(w.view()->toggleHeadingCollapsed(0));
        QVERIFY(!headingCollapsed(*w.document(), 0));
        QTRY_VERIFY(w.view()->positionRect(beta, &after) && after.top() == before.top());
        QVERIFY(!setHeadingCollapsed(*w.document(), text.indexOf(QStringLiteral("under beta")), true));
        // A lower heading collapses alone, up to the next of its level or above.
        QVERIFY(w.view()->toggleHeadingCollapsed(child));
        QVERIFY(hiddenByCollapse(*w.document(), text.indexOf(QStringLiteral("under the child"))));
        QVERIFY(!hiddenByCollapse(*w.document(), text.indexOf(QStringLiteral("under alpha two"))));
        QVERIFY(!hiddenByCollapse(*w.document(), beta));
        // Moving the caret into what is hidden opens it.
        QTextCursor in(w.document()->story());
        in.setPosition(text.indexOf(QStringLiteral("under the child")) + 3);
        w.view()->setCursor(in);
        QVERIFY(!hiddenByCollapse(*w.document(), in.position()));
        QVERIFY(!w.document()->collapseActive());
    }

    void theTriangleByAHeadingShowsOnHoverAndCollapsesOnAClick()
    {
        auto grey = [](QWidget *view) {
            const QImage img = view->grab().toImage();
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width() / 3; ++x) {
                    const QColor c = img.pixelColor(x, y);
                    if (c.red() == 0x60 && c.green() == 0x60 && c.blue() == 0x60) ++n;
                }
            return n;
        };
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(headingsDoc()), QString());
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        QWidget *vp = w.view()->viewport();
        QRect line;
        QVERIFY(w.view()->positionRect(0, &line));
        QTest::qWait(30);
        const int none = grey(vp);
        const QPoint onHeading(line.left() + 10, line.center().y());
        QTest::mouseMove(vp, onHeading);
        QTRY_VERIFY(grey(vp) > none + 10);   // (a triangle by the heading the pointer is on)
        shot(&w, QStringLiteral("collapse-triangle.png"));
        const QPoint triangle(line.left() - 14, line.center().y());
        QTest::mouseMove(vp, triangle);
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, triangle);
        QVERIFY(headingCollapsed(*w.document(), 0));
        // (A collapsed heading keeps its triangle, pointing right, with the pointer elsewhere.)
        QTest::mouseMove(vp, QPoint(vp->width() - 5, vp->height() - 5));
        QTRY_VERIFY(grey(vp) > none + 10);
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, triangle);
        QVERIFY(!headingCollapsed(*w.document(), 0));
    }

    void webLayoutSetsTheTextAsWideAsTheWindowAndGivesTheNormalPagesBack()
    {
        QByteArray body;
        for (int i = 0; i < 90; ++i) body += para(run("A paragraph of plain words that is long enough to run onto a second line when the window gets narrow, and then some more words after it."));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        QTRY_VERIFY(w.view()->pageCount() >= 2);
        // (all pages laid out first: pages are set a few at a time, so a count read before that can be short of the whole)
        w.view()->paginateAll();
        const int printPages = w.view()->pageCount();
        const double printWidth = w.document()->flow().section(0).paper.width();
        const QByteArray saved = w.document()->toDocx();
        QRect last;
        const int lastAt = w.document()->story()->characterCount() - 2;
        w.act(QStringLiteral("view.webLayout"))->trigger();
        QVERIFY(w.view()->webLayout());
        QVERIFY(w.act(QStringLiteral("view.webLayout"))->isChecked());
        QVERIFY(!w.act(QStringLiteral("view.printLayout"))->isChecked());
        // One page's width of the window, no page breaks to speak of, and the window's width: a narrower window sets more lines.
        const double webWidth = w.document()->flow().section(0).paper.width();
        QVERIFY2(webWidth > 300 && webWidth != printWidth, qPrintable(QString::number(webWidth)));
        QTRY_VERIFY(w.view()->pageCount() < printPages);
        QTRY_VERIFY(w.view()->positionRect(0, &last));
        const QSize wide = w.view()->viewport()->size();
        QRect wideLast;
        w.view()->showCursor([&] { QTextCursor c(w.document()->story()); c.setPosition(lastAt); return c; }());
        QTRY_VERIFY(w.view()->positionRect(lastAt, &wideLast));
        const int wideHeight = int(w.view()->verticalScrollBar()->maximum()) + wide.height();
        w.resize(560, 800);
        QTRY_VERIFY(w.document()->flow().section(0).paper.width() < webWidth - 200);
        QTRY_VERIFY(int(w.view()->verticalScrollBar()->maximum()) + w.view()->viewport()->height() > wideHeight + 200);
        shot(&w, QStringLiteral("web-layout.png"));
        // The file is as it was, and fields' page numbers are of the pages the file has.
        QCOMPARE(w.document()->toDocx(), saved);
        {
            const write::WriteDoc::PrintLayout print(*w.document());
            QCOMPARE(w.document()->flow().section(0).paper.width(), printWidth);
        }
        QTRY_VERIFY(w.document()->flow().section(0).paper.width() < webWidth - 200);
        // The page view comes back as the file has it.
        w.act(QStringLiteral("view.printLayout"))->trigger();
        QVERIFY(!w.view()->webLayout());
        QCOMPARE(w.document()->flow().section(0).paper.width(), printWidth);
        QTRY_COMPARE(w.view()->pageCount(), printPages);
        QVERIFY(w.act(QStringLiteral("view.printLayout"))->isChecked());
        QVERIFY(!w.act(QStringLiteral("view.webLayout"))->isChecked());
        QCOMPARE(w.document()->toDocx(), saved);
    }

    void theSpecialCodesFindSectionBreaksFieldsAndNoteMarks()
    {
        const QString wml = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray body =
            para(run("Alpha ") + "<w:r><w:footnoteReference w:id=\"2\"/></w:r><w:fldSimple w:instr=\" PAGE \"><w:r><w:t>7</w:t></w:r></w:fldSimple>") +
            "<w:p><w:pPr><w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr></w:pPr><w:r><w:t>ends the section</w:t></w:r></w:p>" +
            para(run("Beta ") + "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> DATE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>today</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>" +
                 "<w:r><w:endnoteReference w:id=\"2\"/></w:r> end of it");
        office::PackageWriter pw;
        pw.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr></w:body></w:document>"), wml + QStringLiteral("document.main+xml"));
        pw.addPart(QStringLiteral("/word/footnotes.xml"), xml(QByteArray("<w:footnotes ") + kNs + "><w:footnote w:id=\"2\"><w:p><w:r><w:footnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> a footnote</w:t></w:r></w:p></w:footnote></w:footnotes>"), wml + QStringLiteral("footnotes+xml"));
        pw.addPart(QStringLiteral("/word/endnotes.xml"), xml(QByteArray("<w:endnotes ") + kNs + "><w:endnote w:id=\"2\"><w:p><w:r><w:endnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> an endnote</w:t></w:r></w:p></w:endnote></w:endnotes>"), wml + QStringLiteral("endnotes+xml"));
        pw.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        pw.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
        pw.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("endnotes"), QStringLiteral("/word/endnotes.xml"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(pw.finish()), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        auto count = [&](const QString &q) {
            pane->findBox()->setText(q);
            QTest::qWait(60);
            pane->findBox()->setText(q);
            return pane->matchCount();
        };
        QTRY_COMPARE(count(QStringLiteral("^b")), 1);   // (the one section break)
        QTRY_COMPARE(count(QStringLiteral("^f")), 1);
        QTRY_COMPARE(count(QStringLiteral("^e")), 1);
        QTRY_COMPARE(count(QStringLiteral("^d")), 2);   // (the simple field and the one made of marks)
        QTRY_COMPARE(count(QStringLiteral("Alpha ^f")), 1);
        // The words that show are as they were: text across a field's start is found as it was (without ^d), and the marks are not text.
        QTRY_COMPARE(count(QStringLiteral("Beta today")), 1);
        QTRY_COMPARE(count(QStringLiteral("ends the section^bBeta")), 1);
        QTRY_COMPARE(count(QStringLiteral("^p")), 1);   // (the paragraph mark between the others: the section break is not one)
        // The Special menu has them.
        QStringList names;
        for (QAction *a : pane->specialButton()->menu()->actions()) names << a->text();
        for (const char *n : {"Section Break", "Field", "Footnote Mark", "Endnote Mark"}) QVERIFY2(names.contains(QString::fromLatin1(n)), n);
        // Find Next goes to each, and Replace leaves them be (a mark that is replaced would lose what it stands for).
        pane->findBox()->setText(QStringLiteral("^b"));
        QVERIFY(pane->findNext());
        const QString before = w.document()->story()->toPlainText();
        pane->replaceBox()->setText(QStringLiteral("X"));
        pane->replaceAll();
        QVERIFY2(pane->status().contains(QStringLiteral("no replacements")), qPrintable(pane->status()));
        QCOMPARE(w.document()->story()->toPlainText(), before);
        QTRY_COMPARE(count(QStringLiteral("^b")), 1);
        pane->findBox()->setText(QStringLiteral("^d"));
        QVERIFY(pane->findNext());
        pane->replaceOne();
        QVERIFY2(pane->status().contains(QStringLiteral("not replaced")), qPrintable(pane->status()));
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // With wildcards on, the codes work the same.
        auto *wild = pane->findChild<QCheckBox *>(QStringLiteral("useWildcards"));
        wild->setChecked(true);
        QTRY_COMPARE(count(QStringLiteral("^b")), 1);
        QTRY_COMPARE(count(QStringLiteral("^f")), 1);
    }

    void webLayoutAfterAFitZoomKeepsTheZoomAndStaysStable()
    {
        QByteArray body;
        for (int i = 0; i < 30; ++i) body += para(run("A paragraph of plain words."));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        QTRY_VERIFY(w.view()->pageCount() >= 1);
        // A zoom that fits a page to the window, then Web Layout: the zoom is the one there was, and the width settles.
        w.act(QStringLiteral("zoom.onePage"))->trigger();
        const double zoom = w.view()->zoom();
        w.act(QStringLiteral("view.webLayout"))->trigger();
        QTest::qWait(100);
        QCOMPARE(w.view()->zoom(), zoom);
        const double width = w.document()->flow().section(0).paper.width();
        QTest::qWait(100);
        QCOMPARE(w.document()->flow().section(0).paper.width(), width);
        QVERIFY(width > 120);
        w.act(QStringLiteral("zoom.pageWidth"))->trigger();   // (asking for a fit while it is on changes nothing)
        QTest::qWait(100);
        QCOMPARE(w.view()->zoom(), zoom);
        QCOMPARE(w.document()->flow().section(0).paper.width(), width);
    }

    void theFindPaneCanSearchWithWildcardsAndReplaceWithGroups()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("Smith, John and Jones, Mary went home.")) + para(run("Lee, Ann stayed.")))), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        auto *wild = pane->findChild<QCheckBox *>(QStringLiteral("useWildcards"));
        QVERIFY(wild);
        wild->setChecked(true);
        pane->findBox()->setText(QStringLiteral("(<[A-Z]@>), (<[A-Z]@>)"));
        QTRY_COMPARE(pane->matchCount(), 3);
        shot(&w, QStringLiteral("find-wildcards.png"));
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Smith, John"));
        pane->replaceBox()->setText(QStringLiteral("\\2 \\1"));
        pane->replaceOne();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("John Smith and Jones, Mary went home.\nLee, Ann stayed."));
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Jones, Mary"));
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("John Smith and Mary Jones went home.\nAnn Lee stayed."));
        QVERIFY2(pane->status().contains(QStringLiteral("2")), qPrintable(pane->status()));
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("John Smith and Jones, Mary went home.\nLee, Ann stayed."));
        // A pattern that is not one says so and finds nothing.
        pane->findBox()->setText(QStringLiteral("[abc"));
        QTRY_VERIFY(pane->status().contains(QStringLiteral("]")));
        QCOMPARE(pane->matchCount(), 0);
        QVERIFY(!pane->findNext());
        // Off, the same text is plain words.
        wild->setChecked(false);
        pane->findBox()->setText(QStringLiteral("Jones, M"));
        QTRY_COMPARE(pane->matchCount(), 1);
    }

    void aCaretCInReplaceWithIsTheClipboardsText()
    {
        QCOMPARE(expandClipboardOnly(QStringLiteral("a ^c b ^t ^^c"), nullptr), QStringLiteral("a ^c b ^t ^^c"));
        const QString clip = QStringLiteral("CLIP");
        QCOMPARE(expandClipboardOnly(QStringLiteral("a ^c b ^t ^^c"), &clip), QStringLiteral("a CLIP b ^t ^^c"));
        QVERIFY(hasClipboardCode(QStringLiteral("x^cy")));
        QVERIFY(!hasClipboardCode(QStringLiteral("x^^cy")));
        QVERIFY(!hasClipboardCode(QStringLiteral("^")));
        QCOMPARE(expandRegexReplacement(QStringLiteral("^c$1"), QStringList{QStringLiteral("0"), QStringLiteral("g")}, &clip), QStringLiteral("CLIPg"));
    }

    void replaceWithTheClipboardPutsItsTextAtEveryMatchAsOneStep()
    {
        const ClipboardKeeper keeper;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("cat dog cat")) + para(run("Smith, John")))), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        const QString before = w.document()->story()->toPlainText();
        QVERIFY(pane->replaceSpecialButton());
        QCOMPARE(pane->replaceSpecialButton()->menu()->actions().first()->text(), QStringLiteral("Clipboard Contents"));
        pane->replaceSpecialButton()->menu()->actions().first()->trigger();
        QCOMPARE(pane->replaceBox()->text(), QStringLiteral("^c"));
        // Without wildcards, mixed with other text.
        ClipboardKeeper::put(QStringLiteral("X\\1"));
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("[^c] ^^c ^&"));
        QTRY_COMPARE(pane->matchCount(), 2);
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("[X\\1] ^^c ^& dog [X\\1] ^^c ^&\nSmith, John"));
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // With wildcards: groups and the found text work beside it.
        auto *wild = pane->findChild<QCheckBox *>(QStringLiteral("useWildcards"));
        wild->setChecked(true);
        ClipboardKeeper::put(QStringLiteral("see"));
        pane->findBox()->setText(QStringLiteral("(<[A-Z]@>), (<[A-Z]@>)"));
        pane->replaceBox()->setText(QStringLiteral("^c (^&) \\2 \\1"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("cat dog cat\nsee (Smith, John) John Smith"));
    }

    // Replace with just ^c puts in what Paste would: formatted words keep their look, a picture is a picture.
    static void putFormattedClipboard()
    {
        auto *mime = new QMimeData;
        mime->setText(QStringLiteral("BOLD"));
        mime->setHtml(QStringLiteral("<b style=\"font-size:20pt\">BOLD</b>"));
        QApplication::clipboard()->setMimeData(mime);
    }

    static WriteFindPane *openReplacePane(WriteWindow &w, const QByteArray &body)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("^c"));
        return pane;
    }

    void replaceWithTheClipboardsFormattedWordsKeepsTheirLook()
    {
        const ClipboardKeeper keeper;
        WriteWindow w;
        WriteFindPane *pane = openReplacePane(w, para(run("cat dog cat")));
        putFormattedClipboard();
        QTRY_COMPARE(pane->matchCount(), 2);
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("BOLD dog BOLD"));
        QTextCursor at(w.document()->story());
        at.setPosition(1);
        QVERIFY(at.charFormat().fontWeight() >= QFont::DemiBold);
        QVERIFY(at.charFormat().fontPointSize() >= 20);
        at.setPosition(6);   // (the word between is as it was)
        QVERIFY(at.charFormat().fontWeight() < QFont::DemiBold);
        // One match at a time, too.
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("cat dog cat"));
        QTRY_COMPARE(pane->matchCount(), 2);
        QTextCursor start(w.document()->story());
        w.view()->setCursor(start);
        QVERIFY(pane->findNext());
        pane->replaceOne();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("BOLD dog cat"));
        at.setPosition(1);
        QVERIFY(at.charFormat().fontWeight() >= QFont::DemiBold);
        QVERIFY(w.view()->cursor().selectedText() == QStringLiteral("cat"));
    }

    void replaceWithAPictureOnTheClipboardPutsInThePicture()
    {
        const ClipboardKeeper keeper;
        WriteWindow w;
        WriteFindPane *pane = openReplacePane(w, para(run("cat dog cat")));
        auto *mime = new QMimeData;
        QImage image(12, 10, QImage::Format_ARGB32);
        image.fill(Qt::red);
        mime->setImageData(image);
        QApplication::clipboard()->setMimeData(mime);
        QTRY_COMPARE(pane->matchCount(), 2);
        pane->replaceAll();
        QTextDocument *story = w.document()->story();
        int pictures = 0;
        for (int i = 0; i < story->characterCount() - 1; ++i) pictures += isPictureAt(story, i);
        QCOMPARE(pictures, 2);
        QVERIFY2(!story->toPlainText().contains(QStringLiteral("cat")), qPrintable(story->toPlainText()));
        QVERIFY(w.document()->undo());
        QCOMPARE(story->toPlainText(), QStringLiteral("cat dog cat"));
    }

    void replaceAllWithTheClipboardsLookIsOneStepAndTracksChanges()
    {
        const ClipboardKeeper keeper;
        WriteWindow w;
        WriteFindPane *pane = openReplacePane(w, para(run("cat dog cat")) + para(run("a cat")));
        putFormattedClipboard();
        QTRY_COMPARE(pane->matchCount(), 3);
        w.document()->setTrackChanges(true);
        pane->replaceAll();
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(out.contains("<w:del "));
        QVERIFY(out.contains("<w:ins "));
        QVERIFY(out.contains("BOLD"));
        QVERIFY2(out.contains("w:val=\"40\""), "the clipboard's 20 point size was not kept");
        QVERIFY(w.document()->undo());   // (all three are one step)
        const QByteArray back = part(w.document()->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(!back.contains("BOLD"));
        QVERIFY(!back.contains("<w:ins "));
    }

    void replaceWithPlainWordsOnTheClipboardIsAsItWas()
    {
        const ClipboardKeeper keeper;
        WriteWindow w;
        WriteFindPane *pane = openReplacePane(w, para(run("cat", "<w:b/>") + run(" dog")));
        ClipboardKeeper::put(QStringLiteral("hen"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("hen dog"));
        QTextCursor at(w.document()->story());
        at.setPosition(1);
        QVERIFY(at.charFormat().fontWeight() >= QFont::DemiBold);   // (the look of the match, as before)
        // Mixed with other words, the formatted clipboard's words take the look of the match.
        putFormattedClipboard();
        pane->findBox()->setText(QStringLiteral("hen"));
        pane->replaceBox()->setText(QStringLiteral("[^c]"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("[BOLD] dog"));
        at.setPosition(3);
        QVERIFY(at.charFormat().fontPointSize() < 20);
    }

    void replaceWithAnEmptyClipboardIsRefusedAndChangesNothing()
    {
        const ClipboardKeeper keeper;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("cat dog cat")))), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QApplication::clipboard()->clear();
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("^c"));
        QTRY_COMPARE(pane->matchCount(), 2);
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("cat dog cat"));
        QVERIFY2(pane->status().contains(QStringLiteral("clipboard")), qPrintable(pane->status()));
        QVERIFY(pane->findNext());
        pane->replaceOne();
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("cat dog cat"));
        QVERIFY2(pane->status().contains(QStringLiteral("clipboard")), qPrintable(pane->status()));
    }

    void replaceAllWithAHugeClipboardTimesManyMatchesStopsWithANotice()
    {
        const ClipboardKeeper keeper;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        const int most = WriteFindPane::kMostClipboardReplaced;
        const int matches = 60;
        const int length = most / matches + 1;   // (the total is just over the limit)
        QByteArray body;
        for (int i = 0; i < matches; ++i) body += para(run("cat"));
        w.setDocument(open(makeDocx(body)), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        ClipboardKeeper::put(QString(length, QLatin1Char('z')));
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("^c"));
        QTRY_COMPARE(pane->matchCount(), matches);
        const QString before = w.document()->story()->toPlainText();
        pane->replaceAll();
        QVERIFY2(pane->status().contains(QStringLiteral("too long")), qPrintable(pane->status()));
        QCOMPARE(w.document()->story()->toPlainText(), before);
    }

    void theFindPaneCanSearchByRegularExpressionAndReplaceWithGroups()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("Smith, John and Jones, Mary went home.")) + para(run("Lee, Ann stayed.")) + para(run("shown cat ") + run("hidden cat ", "<w:vanish/>") + run("end")))), QString());
        w.act(QStringLiteral("edit.replace"))->trigger();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        QCheckBox *regex = pane->useRegex();
        QVERIFY(regex);
        QCOMPARE(regex->text(), QStringLiteral("Use regular expressions"));
        pane->useWildcards()->setChecked(true);
        regex->setChecked(true);
        QVERIFY(!pane->useWildcards()->isChecked());   // (a box is read one way: wildcards or expressions)
        QVERIFY(!pane->wholeWords()->isEnabled() && !pane->soundsLike()->isEnabled());
        pane->findBox()->setText(QStringLiteral("(\\b[A-Z]\\w+), (\\w+)"));
        QTRY_COMPARE(pane->matchCount(), 3);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Smith, John"));
        pane->replaceBox()->setText(QStringLiteral("$2 $1"));
        pane->replaceOne();
        QVERIFY(w.document()->story()->toPlainText().startsWith(QStringLiteral("John Smith and Jones, Mary went home.\nLee")));
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("Jones, Mary"));
        pane->replaceBox()->setText(QStringLiteral("\\2 \\1"));
        pane->replaceAll();
        QCOMPARE(w.document()->story()->toPlainText().section(QLatin1Char('\n'), 0, 1), QStringLiteral("John Smith and Mary Jones went home.\nAnn Lee stayed."));
        QVERIFY2(pane->status().contains(QStringLiteral("2")), qPrintable(pane->status()));
        QVERIFY(w.document()->undo());   // (Replace All is one step)
        QCOMPARE(w.document()->story()->toPlainText().section(QLatin1Char('\n'), 0, 1), QStringLiteral("John Smith and Jones, Mary went home.\nLee, Ann stayed."));
        // Anchors are a paragraph's; a pattern crosses a paragraph mark only when it says \n.
        pane->findBox()->setText(QStringLiteral("^\\w+"));
        QTRY_COMPARE(pane->matchCount(), 3);
        pane->findBox()->setText(QStringLiteral("home\\.\\s+Lee"));
        QTRY_COMPARE(pane->matchCount(), 0);
        pane->findBox()->setText(QStringLiteral("home\\.\\nLee"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->replaceBox()->setText(QStringLiteral("home. Lee"));
        pane->replaceAll();
        QVERIFY2(w.document()->story()->toPlainText().contains(QStringLiteral("went home. Lee, Ann stayed.")), qPrintable(w.document()->story()->toPlainText()));
        QVERIFY(w.document()->undo());
        // Hidden text is not found, and Match case is the case of the pattern.
        pane->findBox()->setText(QStringLiteral("c[a]t"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->findBox()->setText(QStringLiteral("LEE"));
        QTRY_COMPARE(pane->matchCount(), 1);
        pane->matchCase()->setChecked(true);
        QTRY_COMPARE(pane->matchCount(), 0);
        pane->matchCase()->setChecked(false);
        // A pattern that is not one says where, and finds nothing.
        pane->findBox()->setText(QStringLiteral("a(b"));
        QTRY_VERIFY(pane->status().contains(QStringLiteral("character")));
        QCOMPARE(pane->matchCount(), 0);
        QVERIFY(!pane->findNext());
        // One that reaches outside the pattern is refused, and says why; a repeated group with a repeat in it is not (the engine's limit of work ends one that runs too long).
        pane->findBox()->setText(QStringLiteral("a\\Kb"));
        QTRY_VERIFY(!pane->status().isEmpty() && pane->status() != QStringLiteral("No matches"));
        QCOMPARE(pane->matchCount(), 0);
        pane->findBox()->setText(QStringLiteral("(a+)+b"));
        QTRY_COMPARE(pane->status(), QStringLiteral("No matches"));
        // Off, the same text is plain words.
        regex->setChecked(false);
        pane->findBox()->setText(QStringLiteral("Lee, A"));
        QTRY_COMPARE(pane->matchCount(), 1);
    }

    // A story that is not short is searched on a thread of its own, and what asked is answered when the search is done (no loop of events is run inside Find Next).
    static QByteArray evenOddBody(int paragraphs)
    {
        QByteArray body;
        for (int i = 0; i < paragraphs; ++i) body += para(run(i % 2 ? "odd line" : "even line"));
        return body;
    }

    void aRegularExpressionSearchOfALargeStoryRunsOffTheWindowThreadAndStopsWhenCancelled()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        QVERIFY(!pane->searchRunning());
        // The search asks after each paragraph whether to go on: the answer no stops it after exactly that many, and nothing is found or replaced.
        std::atomic<int> asked{0};
        pane->setScanHook([&](int) {
            ++asked;
            return asked.load() < 5;
        });
        pane->findBox()->setText(QStringLiteral("^odd"));
        QTRY_COMPARE(pane->matchCount(), 0);
        QTRY_VERIFY2(pane->status().contains(QStringLiteral("cancel"), Qt::CaseInsensitive), qPrintable(pane->status()));
        QCOMPARE(asked.load(), 5);
        // Find Next that is cancelled says so, and not that nothing was found (S2).
        asked = 0;
        QVERIFY(!pane->findNext());
        QTRY_VERIFY2(pane->status().contains(QStringLiteral("cancel"), Qt::CaseInsensitive), qPrintable(pane->status()));
        QVERIFY(!pane->status().contains(QStringLiteral("not found")));
        QCOMPARE(asked.load(), 5);
        const QString before = w.document()->story()->toPlainText();
        asked = 0;
        pane->replaceBox()->setText(QStringLiteral("x"));
        pane->replaceAll();
        QTRY_VERIFY2(pane->status().contains(QStringLiteral("cancel"), Qt::CaseInsensitive) && !pane->searchRunning(), qPrintable(pane->status()));
        QCOMPARE(asked.load(), 5);
        QCOMPARE(w.document()->story()->toPlainText(), before);
        pane->setScanHook({});
        pane->replaceAll();
        QTRY_VERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("even line\nx line")));
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), before);
    }

    void regularExpressionsOfNoCharactersWorkInTheFindPaneAsOneStepWithTrackedChanges()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        auto doc = open(makeDocx(para(run("one two")) + para(run("three"))));
        w.setDocument(std::move(doc), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        const QString before = w.document()->story()->toPlainText();
        auto text = [&] { return w.document()->story()->toPlainText().remove(QChar(0xFFFC)); };   // (the marks of a tracked change are no text)
        pane->findBox()->setText(QStringLiteral("^"));
        QTRY_COMPARE(pane->matchCount(), 2);
        QVERIFY2(!pane->status().contains(QStringLiteral("not found")), qPrintable(pane->status()));
        pane->replaceBox()->setText(QStringLiteral("> "));
        pane->replaceAll();
        QCOMPARE(text(), QStringLiteral("> one two\n> three"));
        QVERIFY(w.document()->undo());   // (one step)
        QCOMPARE(text(), before);
        pane->findBox()->setText(QStringLiteral("$"));
        pane->replaceBox()->setText(QStringLiteral("."));
        pane->replaceAll();
        QCOMPARE(text(), QStringLiteral("one two.\nthree."));
        QVERIFY(w.document()->undo());
        pane->findBox()->setText(QStringLiteral("x*"));
        QTRY_COMPARE(pane->matchCount(), 14);
        pane->replaceBox()->setText(QStringLiteral("-"));
        pane->replaceAll();
        QCOMPARE(text(), QStringLiteral("-o-n-e- -t-w-o-\n-t-h-r-e-e-"));
        QVERIFY(w.document()->undo());
        // Find Next puts the caret at the place, and the next press goes on to the next place (never the same place twice).
        pane->findBox()->setText(QStringLiteral("^"));
        QCOMPARE(w.view()->cursor().position(), 0);
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().position(), 0);
        QVERIFY(!w.view()->cursor().hasSelection());
        QVERIFY(pane->findNext());
        QCOMPARE(w.view()->cursor().position(), 8);
        // Replace puts the words in at the place and goes on to the next one.
        pane->replaceBox()->setText(QStringLiteral("> "));
        pane->replaceOne();
        QVERIFY2(text().startsWith(QStringLiteral("one two\n> three")), qPrintable(text()));
        QVERIFY(w.document()->undo());
        QCOMPARE(text(), before);
        // With Track Changes on the words go in all the same (the review tests read the marks that are kept).
        w.document()->setTrackChanges(true);
        pane->findBox()->setText(QStringLiteral("^"));
        pane->replaceAll();
        QCOMPARE(text(), QStringLiteral("> one two\n> three"));
    }

    void replaceAndReplaceAllAreRefusedInAReadOnlyDocumentInEveryMode()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("one two one")))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        const QString before = w.document()->story()->toPlainText();
        w.setReadOnly(true);
        pane->replaceBox()->setText(QStringLiteral("X"));
        for (int mode = 0; mode < 3; ++mode) {
            pane->useWildcards()->setChecked(mode == 1);
            pane->useRegex()->setChecked(mode == 2);
            pane->findBox()->setText(mode == 2 ? QStringLiteral("o(n)e") : QStringLiteral("one"));
            QVERIFY(pane->findNext());
            pane->replaceOne();
            pane->replaceAll();
            QCOMPARE(w.document()->story()->toPlainText(), before);
        }
    }

    void typingIsBlockedWhileASearchRunsAndTextChangedAnyWayThrowsTheResultAway()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        const QString before = w.document()->story()->toPlainText();
        // (a) From its first moment the view takes no typing, and takes it again when the search is done.
        pane->replaceBox()->setText(QStringLiteral("ZZ"));
        bool blocked = false;
        pane->setSearchStartedHook([&] {
            blocked = w.view()->searchBlocked() && !w.view()->readOnly() && pane->searchRunning();
            QTest::keyClicks(w.view(), QStringLiteral("typed"));
        });
        pane->findBox()->setText(QStringLiteral("^odd"));
        pane->replaceAll();
        QVERIFY(blocked);
        QTRY_VERIFY(!pane->searchRunning());
        QVERIFY(!w.view()->readOnly() && !w.view()->searchBlocked() && !w.searchBlocked());
        QVERIFY2(!w.document()->story()->toPlainText().contains(QStringLiteral("typed")), "typing was blocked");
        QTRY_VERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("ZZ line")));
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // (b) A change of the text by any other way (the hook edits the document itself) means the result is thrown away, and nothing is replaced.
        bool edited = false;
        pane->setSearchStartedHook([&] {
            if (std::exchange(edited, true)) return;
            QTextCursor c(w.document()->story());
            c.insertText(QStringLiteral("YYYYYYYYYY"));
        });
        pane->findBox()->setText(QStringLiteral("^even"));
        pane->replaceAll();
        QTRY_VERIFY(!pane->searchRunning());
        pane->setSearchStartedHook({});
        // The pane says that nothing was replaced, and the count of matches that follows the change of the text does not take its place.
        const QString said = QStringLiteral("The document changed during the search, so nothing was replaced.");
        QCOMPARE(pane->status(), said);
        const int refreshes = pane->refreshesRun();
        pane->setFormatFilter(write::FormatFilter());   // (a count asked for again without an act of the person)
        QTRY_VERIFY(pane->refreshesRun() > refreshes);
        QCOMPARE(pane->status(), said);
        QVERIFY2(!w.document()->story()->toPlainText().contains(QStringLiteral("ZZ")), qPrintable(w.document()->story()->toPlainText().left(80)));
        QVERIFY(w.document()->story()->toPlainText().startsWith(QStringLiteral("YYYYYYYYYYeven line\nodd line")));
    }

    // What an input method is composing is drawn at the caret, and is no part of the text until it is committed (#87).
    void composingTextIsDrawnOnThePage()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx("<w:p><w:r><w:t>ab</w:t></w:r></w:p>")), QString());
        PageView *view = w.view();
        QTextCursor c(w.document()->story());
        c.movePosition(QTextCursor::End);
        view->setCursor(c);
        auto text = [&] { return w.document()->story()->toPlainText(); };
        jp::testing::composingIsDrawnUntilItIsCommitted(view, text);
        // Over a selection it is drawn from where that begins, and the selected words are there until it is committed.
        c.setPosition(0);
        const int left = [&] { view->setCursor(c); return jp::testing::inputCaret(view).left(); }();
        c.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
        view->setCursor(c);
        jp::testing::compose(view, QStringLiteral("m"), 0);
        QVERIFY(std::abs(jp::testing::inputCaret(view).left() - left) <= 2);
        QCOMPARE(text(), QStringLiteral("abnn"));
        jp::testing::compose(view, QString());
        QCOMPARE(text(), QStringLiteral("abnn"));
        // Where nothing can be typed nothing is drawn.
        c.movePosition(QTextCursor::End);
        view->setCursor(c);
        view->setReadOnly(true);
        const QRect caret = jp::testing::inputCaret(view);
        jp::testing::compose(view, QStringLiteral("mmmm"));
        QCOMPARE(jp::testing::inputCaret(view), caret);
        view->setReadOnly(false);
        // Objects are picked, not typed at: what was being composed is not left drawn.
        jp::testing::compose(view, QStringLiteral("mmmm"));
        QVERIFY(jp::testing::inputCaret(view).left() > caret.left() + 10);
        view->setSelectObjectsMode(true);
        jp::testing::compose(view, QStringLiteral("mmmmm"));
        view->setSelectObjectsMode(false);
        QCOMPARE(jp::testing::inputCaret(view), caret);
        // Committed over a selection, it is one step to undo.
        c.movePosition(QTextCursor::Start, QTextCursor::KeepAnchor);
        view->setCursor(c);
        jp::testing::compose(view, QStringLiteral("m"));
        QInputMethodEvent commit;
        commit.setCommitString(QStringLiteral("xy"));
        QCoreApplication::sendEvent(view, &commit);
        QTRY_COMPARE(text(), QStringLiteral("xy"));
        w.act(QStringLiteral("edit.undo"))->trigger();
        QTRY_COMPARE(text(), QStringLiteral("abnn"));
    }

    void aSearchStopsEveryChangeUntilItEndsByTheWindowsCommandsAndTheViewsEntriesAndNeverTouchesTheReadOnlyState()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        const QString before = w.document()->story()->toPlainText();
        QApplication::clipboard()->setText(QStringLiteral("PASTED"));
        // What each try does when it is allowed; the same tries are made with no search under way, and each changes the text (so that the blocked tries below are real tries).
        auto tries = [&] {
            w.view()->setFocus();
            QTest::keyClicks(w.view(), QStringLiteral("typed"));
            w.view()->paste();
            w.act(QStringLiteral("edit.paste"))->trigger();
            w.act(QStringLiteral("edit.pasteText"))->trigger();
            QTest::keySequence(w.view(), QKeySequence::Paste);
            w.act(QStringLiteral("insert.pageBreak"))->trigger();
            w.view()->insertText(QStringLiteral("direct"));
            auto *mime = new QMimeData;
            mime->setText(QStringLiteral("dropped"));
            QRect caret;
            w.view()->caretRect(&caret);
            QDragEnterEvent enter(caret.center(), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(w.view()->viewport(), &enter);
            QDropEvent drop(QPointF(caret.center()), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
            drop.setAccepted(false);
            QApplication::sendEvent(w.view()->viewport(), &drop);
            delete mime;
            QInputMethodEvent ime;
            ime.setCommitString(QStringLiteral("IME"));
            QApplication::sendEvent(w.view(), &ime);
        };
        QString during;
        bool readOnlyDuring = true, ran = false;
        pane->setSearchStartedHook([&] {
            tries();
            during = w.document()->story()->toPlainText();
            readOnlyDuring = w.view()->readOnly() || w.isReadOnly();
            ran = true;
        });
        pane->findBox()->setText(QStringLiteral("^odd"));
        QTRY_VERIFY(ran);
        QTRY_VERIFY(!pane->searchRunning());
        pane->setSearchStartedHook({});
        QCOMPARE(during, before);   // (nothing got in while the search ran)
        QVERIFY(!readOnlyDuring);   // (and the document was not made read-only for it)
        QVERIFY(!w.view()->readOnly() && !w.isReadOnly() && !w.view()->searchBlocked() && !w.searchBlocked());
        // The same tries, with the search done, all change the text.
        const QString afterWords = w.document()->story()->toPlainText();
        tries();
        const QString now = w.document()->story()->toPlainText();
        for (const char *word : {"typed", "PASTED", "direct", "dropped", "IME"}) QVERIFY2(now.contains(QString::fromLatin1(word)), word);
        QVERIFY(now.size() > afterWords.size() + 30);
    }

    void theOutlineAndTheReviewingPaneDoNotEditWhileASearchRunsAndAnEditThatGetsInAnywayThrowsTheResultAway()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("Alpha"), "<w:outlineLvl w:val=\"0\"/>") + evenOddBody(3000))), QString());
        write::WriteDoc *doc = w.document();
        QTextCursor on(doc->story());
        on.setPosition(write::outlineRows(*doc).at(1).position);
        on.setPosition(on.position() + 4, QTextCursor::KeepAnchor);
        QVERIFY(write::addComment(*doc, on, QStringLiteral("A question")) >= 0);
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *review = w.reviewPane();
        QVERIFY(review);
        QTRY_COMPARE(review->commentList()->topLevelItemCount(), 1);
        review->commentList()->topLevelItem(0)->setSelected(true);
        w.setOutlineMode(true);
        const int row = write::outlineRows(*doc).at(0).position;
        QVERIFY(write::outlineRows(*doc).at(0).editable);
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        const QString before = doc->story()->toPlainText();
        const int comments = int(write::comments(*doc).size());
        // (a) While a search runs, the rows of the outline and the reply field of the reviewing pane change nothing.
        QString during;
        int commentsDuring = -1;
        bool posted = true, ran = false;
        pane->setSearchStartedHook([&] {
            w.outlineView()->textTyped(row, QStringLiteral("OUTLINED"));
            w.outlineView()->newParagraphWanted();
            review->replyField()->setText(QStringLiteral("An answer"));
            posted = review->postReply();
            during = doc->story()->toPlainText();
            commentsDuring = int(write::comments(*doc).size());
            ran = true;
        });
        pane->findBox()->setText(QStringLiteral("^odd"));
        QTRY_VERIFY(ran);
        QTRY_VERIFY(!pane->searchRunning());
        pane->setSearchStartedHook({});
        QVERIFY(!posted);
        QCOMPARE(during, before);
        QCOMPARE(commentsDuring, comments);
        // The same tries with the search done change the text and the comments (so the blocked tries were real tries).
        w.outlineView()->textTyped(row, QStringLiteral("OUTLINED"));
        QVERIFY(review->postReply());
        QVERIFY(doc->story()->toPlainText().contains(QStringLiteral("OUTLINED")));
        QCOMPARE(int(write::comments(*doc).size()), comments + 1);
        // (b) An edit that gets in by some way that is not blocked (here the text itself, as the first search of the window does) ends the search with nothing replaced and the text as the edit left it.
        const QString edited = doc->story()->toPlainText();
        bool done = false;
        pane->setSearchStartedHook([&] {
            if (std::exchange(done, true)) return;
            QTextCursor c(doc->story());
            c.setPosition(c.document()->characterCount() - 1);
            c.insertText(QStringLiteral("TAILEDIT"));
        });
        pane->replaceBox()->setText(QStringLiteral("ZZ"));
        pane->findBox()->setText(QStringLiteral("^even"));
        pane->replaceAll();
        QTRY_VERIFY(!pane->searchRunning());
        pane->setSearchStartedHook({});
        QCOMPARE(pane->status(), QStringLiteral("The document changed during the search, so nothing was replaced."));
        QCOMPARE(doc->story()->toPlainText(), edited + QStringLiteral("TAILEDIT"));
    }

    void aDocumentOpenedOrReadModeSwitchedDuringASearchEndsItFirstAndTheReadOnlyStateIsWhatTheOpenerMadeIt()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        auto settle = [] { for (int i = 0; i < 20; ++i) QCoreApplication::processEvents(); };
        // (1) The window is made editable during a search: it is editable when the search is over (it was made read-only again by the end of the search before).
        w.setReadOnly(true);
        {
            HeldSearch h;
            h.start(pane);
            w.setReadOnly(false);
            QVERIFY(!pane->searchRunning());
            QVERIFY(h.flag->load());
            settle();
            QVERIFY(!w.view()->readOnly() && !w.isReadOnly() && !w.searchBlocked() && !w.view()->searchBlocked());
        }
        // (2) Read Mode switched on, and off, during a search.
        {
            HeldSearch h;
            h.start(pane, QStringLiteral("^odd.*"));
            w.setReadMode(true);
            QVERIFY(!pane->searchRunning());
            settle();
            QVERIFY(w.view()->readOnly());
            QVERIFY(!w.searchBlocked() && !w.view()->searchBlocked());
        }
        w.setReadMode(false);
        QVERIFY(!w.view()->readOnly());
        // (3) A document opened for reading during a search stays read-only when the search would have ended.
        {
            HeldSearch h;
            h.start(pane, QStringLiteral("^odd\\b"));
            w.setDocument(open(makeDocx(evenOddBody(5))), QString());
            QVERIFY(!pane->searchRunning());
            w.setReadOnly(true);
            settle();
            QVERIFY(w.view()->readOnly() && w.isReadOnly());
            QVERIFY(!w.searchBlocked() && !w.view()->searchBlocked());
            w.setReadOnly(false);
            QTest::keyClicks(w.view(), QStringLiteral("typed"));
            QVERIFY(w.document()->story()->toPlainText().contains(QStringLiteral("typed")));
        }
    }

    void everyFindPaneIsLiveOnlyWhileItLivesAndTheProgramsEndIsOneStepForAllOfThem()
    {
        const int before = WriteFindPane::livePaneCount();
        for (int i = 0; i < 3; ++i) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.showFindPane();
            QCOMPARE(WriteFindPane::livePaneCount(), before + 1);
        }
        QCOMPARE(WriteFindPane::livePaneCount(), before);
        QCOMPARE(WriteFindPane::shutdownStepsAdded(), 1);   // (one step for every pane there has been in this program, added by the first)
        // That step stops the search of every pane that is alive.
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        HeldSearch h;
        h.start(pane);
        WriteFindPane::cancelAllSearches();
        QVERIFY(!pane->searchRunning());
        QVERIFY(h.flag->load());
        QCOMPARE(h.asked.load(), 3);
    }

    void aMatchTooLongToBeShownWholeStopsTheCountAndReplaceAllWithAMessageAndChangesNothing()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("one two")) + para(run(QByteArray(write::kRegexContextMost + 5000, 'a').constData())))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        const QString before = w.document()->story()->toPlainText();
        const QString said = QStringLiteral("A match longer than %1 characters").arg(QLocale().toString(write::kRegexContextMost));
        pane->findBox()->setText(QStringLiteral("a+"));
        QTRY_VERIFY2(pane->status().contains(said), qPrintable(pane->status()));
        QCOMPARE(pane->matchCount(), 0);
        pane->replaceBox()->setText(QStringLiteral("X"));
        pane->replaceAll();
        QTRY_VERIFY2(pane->status().contains(said) && !pane->searchRunning(), qPrintable(pane->status()));
        QVERIFY(pane->status().contains(QStringLiteral("Nothing was changed.")));
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // A pattern whose matches are short, in the same text, is searched as ever.
        pane->findBox()->setText(QStringLiteral("t[wh]o"));
        QTRY_COMPARE(pane->matchCount(), 1);
    }

    void closingTheWindowWhileASearchRunsStopsItAtTheNextCheckAndEndsItsThread()
    {
        auto *w = new WriteWindow;
        w->setNotifier([](const QString &, const QString &) {});
        w->resize(900, 700);
        w->show();
        w->setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w->showFindPane();
        WriteFindPane *pane = w->findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        // The search holds at its third paragraph until it is told to stop (a counted wait: no clock), and counts every check it is asked.
        std::atomic<bool> held{false};
        std::atomic<int> asked{0};
        std::atomic<std::atomic<bool> *> flagAt{nullptr};
        pane->setScanHook([&](int done) {
            ++asked;
            if (done == 3) {
                held = true;
                for (int i = 0; i < 20000000; ++i) {
                    const std::atomic<bool> *f = flagAt.load();
                    if (f && f->load()) break;
                    QThread::yieldCurrentThread();
                }
            }
            return true;
        });
        pane->findBox()->setText(QStringLiteral("^odd"));
        QTRY_VERIFY(pane->searchRunning());
        const std::shared_ptr<std::atomic<bool>> flag = pane->searchCancelFlag();
        QVERIFY(flag);
        flagAt = flag.get();
        QTRY_VERIFY(held.load());
        delete w;   // (its destructor stops the search and waits for the thread: nothing the thread reads is gone before it ends)
        QVERIFY(flag->load());
        QCOMPARE(asked.load(), 3);   // (the thread stopped at the first check after the close: it was not left to run to the end of the text)
    }

    void aCancelledSearchKeepsItsMessageWhenTheCountIsMadeAgainWithoutAnActOfThePerson()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        std::atomic<bool> held{false};
        std::atomic<int> asked{0};
        std::atomic<std::atomic<bool> *> flagAt{nullptr};
        pane->setScanHook([&](int done) {
            ++asked;
            if (done == 3) {
                held = true;
                for (int i = 0; i < 20000000; ++i) {
                    const std::atomic<bool> *f = flagAt.load();
                    if (f && f->load()) break;
                    QThread::yieldCurrentThread();
                }
            }
            return true;
        });
        pane->findBox()->setText(QStringLiteral("^odd"));
        QTRY_VERIFY(pane->searchRunning());
        const std::shared_ptr<std::atomic<bool>> flag = pane->searchCancelFlag();
        flagAt = flag.get();
        QTRY_VERIFY(held.load());
        // While it runs the count is asked for again (a change that is not of the words: no act of the person), and then the person presses Cancel.
        const int refreshes = pane->refreshesRun();
        pane->setFormatFilter(write::FormatFilter());
        flag->store(true);
        QTRY_VERIFY2(!pane->searchRunning() && pane->status().contains(QStringLiteral("cancel"), Qt::CaseInsensitive), qPrintable(pane->status()));
        QTRY_VERIFY(pane->refreshesRun() > refreshes);   // (the count that was waiting has come)
        QVERIFY2(pane->status().contains(QStringLiteral("cancel"), Qt::CaseInsensitive), qPrintable(pane->status()));
        QVERIFY(!pane->searchRunning());
        QCOMPARE(asked.load(), 3);   // (and it did not search again)
        // The next thing the person does ends the notice.
        pane->setScanHook({});
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        QVERIFY2(pane->status().contains(QStringLiteral("1500")), qPrintable(pane->status()));
    }

    void aChangeThatLeavesTheWordsAsTheSearchReadThemDoesNotThrowItsResultAway()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^even"));
        QTRY_COMPARE(pane->matchCount(), 1500);
        const QString before = w.document()->story()->toPlainText();
        // A field that puts its own result in again while the search runs: the document's revision moves, its words do not.
        int revisions = 0;
        bool edited = false;
        pane->setSearchStartedHook([&] {
            if (std::exchange(edited, true)) return;
            const int was = w.document()->story()->revision();
            QTextCursor c(w.document()->story());
            c.setPosition(0);
            c.setPosition(4, QTextCursor::KeepAnchor);
            c.insertText(c.selectedText());
            revisions = w.document()->story()->revision() - was;
        });
        pane->findBox()->setText(QStringLiteral("^odd"));
        pane->replaceBox()->setText(QStringLiteral("ZZ"));
        pane->replaceAll();
        QTRY_VERIFY(!pane->searchRunning());
        pane->setSearchStartedHook({});
        QVERIFY(revisions > 0);
        QTRY_VERIFY2(w.document()->story()->toPlainText().contains(QStringLiteral("ZZ line")), qPrintable(pane->status()));
        QVERIFY2(!pane->status().contains(QStringLiteral("changed during")), qPrintable(pane->status()));
        QCOMPARE(w.document()->story()->toPlainText().count(QStringLiteral("ZZ line")), 1500);
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), before);
    }

    void aPatternThatNeedsTooMuchWorkIsAnErrorThatStopsEverythingAndChangesNothing()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run(QString(40, QLatin1Char('a')).append(QLatin1Char('b')).toLatin1())) + evenOddBody(3000))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->useRegex()->setChecked(true);
        const QString before = w.document()->story()->toPlainText();
        pane->findBox()->setText(QStringLiteral("(a|aa)+c|b"));
        QTRY_VERIFY2(pane->status().contains(QStringLiteral("too much work")), qPrintable(pane->status()));
        QCOMPARE(pane->matchCount(), 0);
        QVERIFY(!pane->findNext());
        QTRY_VERIFY2(pane->status().contains(QStringLiteral("too much work")), qPrintable(pane->status()));
        pane->replaceBox()->setText(QStringLiteral("x"));
        pane->replaceAll();
        QTRY_VERIFY(!pane->searchRunning());
        QVERIFY2(pane->status().contains(QStringLiteral("too much work")), qPrintable(pane->status()));
        QCOMPARE(w.document()->story()->toPlainText(), before);
        // Harmless patterns that the old refusal turned away work; a hopeless one gives the message quickly.
        pane->findBox()->setText(QStringLiteral("(\\w+\\s)+line"));
        QTRY_VERIFY(pane->matchCount() > 0);
        pane->findBox()->setText(QStringLiteral("^(a+)+$"));
        QTRY_VERIFY2(pane->status().contains(QStringLiteral("too much work")), qPrintable(pane->status()));
    }

    // A picture of the Home ribbon (with JW_SHOT_DIR set), for looking at the Bold button's weight. It sets the light look for the picture and puts the look it found back.
    void grabTheHomeRibbon()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        const int theme = jp::Settings::get().value(QStringLiteral("ui/theme"), 0).toInt();
        const QString sheet = qApp->styleSheet();
        const QPalette palette = qApp->palette();
        jp::applyUiTheme(1);
        QDir().mkpath(dir);
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            w.setDocument(open(makeDocx(para(run("Some words to pick out of the line.")))), QString());
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QVERIFY(w.grab().save(dir + QStringLiteral("/write-ribbon.png")));
        }
        if (sheet.isEmpty()) {   // (no look had been set: none is)
            qApp->setStyleSheet(QString());
            QGuiApplication::setPalette(palette);
        } else {
            jp::applyUiTheme(theme);
        }
        QCOMPARE(qApp->styleSheet(), sheet);   // (the program's look is as it was: a later window test is not drawn in this one's)
    }

    // A picture of the Find pane with regular expressions on (with JW_SHOT_DIR set); it sets the light look for the picture and puts the look it found back.
    void grabTheRegexFindPane()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        const int theme = jp::Settings::get().value(QStringLiteral("ui/theme"), 0).toInt();
        const QString sheet = qApp->styleSheet();
        const QPalette palette = qApp->palette();
        jp::applyUiTheme(1);
        QDir().mkpath(dir);
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            w.setDocument(open(makeDocx(para(run("Smith, John and Jones, Mary went home.")) + para(run("Lee, Ann stayed.")))), QString());
            w.act(QStringLiteral("edit.replace"))->trigger();
            WriteFindPane *pane = w.findPane();
            QVERIFY(pane);
            pane->useRegex()->setChecked(true);
            pane->findBox()->setText(QStringLiteral("(\\b[A-Z]\\w+), (\\w+)"));
            pane->replaceBox()->setText(QStringLiteral("$2 $1"));
            QTRY_COMPARE(pane->matchCount(), 3);
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QVERIFY(w.grab().save(dir + QStringLiteral("/write-find-regex.png")));
            pane->findBox()->setText(QStringLiteral("a\\Kb"));
            QTRY_VERIFY(pane->status().contains(QStringLiteral("does not search")));
            QVERIFY(w.grab().save(dir + QStringLiteral("/write-find-regex-refused.png")));
            pane->findBox()->setText(QStringLiteral("a(b"));
            QTRY_VERIFY(pane->status().contains(QStringLiteral("character")));
            QVERIFY(w.grab().save(dir + QStringLiteral("/write-find-regex-error.png")));
        }
        if (sheet.isEmpty()) {
            qApp->setStyleSheet(QString());
            QGuiApplication::setPalette(palette);
        } else {
            jp::applyUiTheme(theme);
        }
        QCOMPARE(qApp->styleSheet(), sheet);
    }

    // The option "Show Mini Toolbar on selection" turned off takes a bar that is showing away at once.
    void theMiniToolbarGoesWhenTheOptionIsTurnedOff()
    {
        const bool was = jp::miniToolbarOnSelection();
        const auto restore = qScopeGuard([was] { jp::setMiniToolbarOnSelection(was); });
        jp::setMiniToolbarOnSelection(true);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("Some words to pick out of the line.")))), QString());
        auto *mini = w.view()->findChild<QFrame *>(QStringLiteral("miniToolbar"));
        QVERIFY(mini);
        QTextCursor c(w.document()->story());
        c.setPosition(5);
        c.setPosition(10, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        Q_EMIT w.view()->selectionMade();
        QTRY_VERIFY(mini->isVisible());
        jp::setMiniToolbarOnSelection(false);
        QVERIFY(!mini->isVisible());
    }

    void theMiniToolbarFloatsAboveWordsSelectedWithTheMouseAndGoesWhenTheSelectionDoes()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("Some words to pick out of the line.")))), QString());
        auto *mini = w.view()->findChild<QFrame *>(QStringLiteral("miniToolbar"));
        QVERIFY(mini);
        QVERIFY(!mini->isVisible());
        QTextCursor c(w.document()->story());
        c.setPosition(5);
        c.setPosition(10, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        // (A selection made with the keys brings none: only one made with the mouse.)
        QVERIFY(!mini->isVisible());
        Q_EMIT w.view()->selectionMade();
        QTRY_VERIFY(mini->isVisible());
        QRect first;
        QVERIFY(w.view()->positionRect(5, &first));
        QVERIFY2(mini->geometry().bottom() <= first.top() + 2, qPrintable(QStringLiteral("mini %1,%2 selection top %3").arg(mini->x()).arg(mini->y()).arg(first.top())));
        QVERIFY(w.view()->viewport()->rect().contains(mini->geometry()));
        shot(&w, QStringLiteral("mini-toolbar.png"));
        // Its buttons are the window's own commands: Bold takes the words bold, in one step.
        QToolButton *bold = nullptr;
        for (QToolButton *b : mini->findChildren<QToolButton *>())
            if (b->defaultAction() == w.act(QStringLiteral("fmt.bold"))) bold = b;
        QVERIFY(bold);
        QVERIFY(mini->findChildren<QToolButton *>().size() >= 6);
        bold->click();
        QTextCursor probe(w.document()->story());
        probe.setPosition(6);
        probe.setPosition(7, QTextCursor::KeepAnchor);
        QVERIFY(probe.charFormat().fontWeight() >= QFont::DemiBold);
        QVERIFY(mini->isVisible());   // (it stays for the next choice)
        // Collapsing the selection, or typing, takes it away.
        c.setPosition(2);
        w.view()->setCursor(c);
        QTRY_VERIFY(!mini->isVisible());
        c.setPosition(5);
        c.setPosition(10, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        Q_EMIT w.view()->selectionMade();
        QTRY_VERIFY(mini->isVisible());
        w.view()->insertText(QStringLiteral("x"));
        QTRY_VERIFY(!mini->isVisible());
    }

    void theMiniToolbarHasTheFontBoxAndTheFontColorButton()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para(run("Some words to pick from here")))), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(5);
        c.setPosition(10, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        Q_EMIT w.view()->selectionMade();
        auto *mini = w.view()->findChild<QFrame *>(QStringLiteral("miniToolbar"));
        QVERIFY(mini);
        QTRY_VERIFY(mini->isVisible());
        auto *font = mini->findChild<FontCombo *>();
        auto *color = mini->findChild<ColorButton *>();
        QVERIFY(font && color);
        shot(&w, QStringLiteral("mini-toolbar.png"));
        // The font box follows the selection and sets the font of it.
        Q_EMIT font->familyChosen(QStringLiteral("Courier New"));
        QTextCursor in(w.document()->story());
        in.setPosition(7);
        in.setPosition(8, QTextCursor::KeepAnchor);
        QCOMPARE(in.charFormat().fontFamilies().toStringList().value(0), QStringLiteral("Courier New"));
        Q_EMIT color->colorPicked(ColorRef::rgb(QColor(0x12, 0x34, 0x56)));
        QCOMPARE(in.charFormat().foreground().color(), QColor(0x12, 0x34, 0x56));
        QVERIFY(mini->isVisible());
    }

    void manageStylesChangesWhichStylesAreRecommendedHiddenAndInWhatOrderInOneStep()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a paragraph")))), QString());
        QVERIFY(w.act(QStringLiteral("style.manage")));
        auto recommended = [&] {
            QStringList ids;
            for (const ListedStyle &e : listStyles(*w.document(), StyleFilter::Recommended)) ids << e.id;
            return ids;
        };
        QVERIFY(recommended().contains(QStringLiteral("Heading1")));
        QVERIFY(recommended().contains(QStringLiteral("Heading2")));
        withDialog([&w] { w.act(QStringLiteral("style.manage"))->trigger(); }, QStringLiteral("manageStylesDialog"), [](QDialog *d) {
            auto *list = d->findChild<QListWidget *>(QStringLiteral("manageStylesList"));
            QVERIFY(list);
            auto pick = [&](const QString &id) {
                for (int i = 0; i < list->count(); ++i)
                    if (list->item(i)->data(Qt::UserRole).toString() == id) {
                        list->setCurrentRow(i);
                        return true;
                    }
                return false;
            };
            auto *gallery = d->findChild<QCheckBox *>(QStringLiteral("manageInGallery"));
            auto *hidden = d->findChild<QCheckBox *>(QStringLiteral("manageHidden"));
            auto *priority = d->findChild<QSpinBox *>(QStringLiteral("managePriority"));
            QVERIFY(gallery && hidden && priority);
            QVERIFY(pick(QStringLiteral("Heading1")));
            shot(d, QStringLiteral("manage-styles.png"));
            QVERIFY(gallery->isChecked());
            QVERIFY(!hidden->isChecked());
            gallery->setChecked(false);
            priority->setValue(99);
            QVERIFY(pick(QStringLiteral("Heading2")));
            hidden->setChecked(true);
            priority->setValue(50);
            QVERIFY(pick(QStringLiteral("Heading1")));   // (what was chosen for it is kept while the box is open)
            QVERIFY(!gallery->isChecked());
            QCOMPARE(priority->value(), 99);
        });
        QVERIFY(!recommended().contains(QStringLiteral("Heading1")));
        QVERIFY(!recommended().contains(QStringLiteral("Heading2")));
        const std::optional<office::wml::Style> h1 = styleOfDocument(*w.document(), QStringLiteral("Heading1"));
        QVERIFY(h1 && !h1->qFormat && h1->uiPriority.value_or(0) == 99);
        const QByteArray out = part(w.document()->toDocx(), QStringLiteral("/word/styles.xml"));
        QVERIFY2(out.contains("<w:uiPriority w:val=\"50\"/>") && out.contains("<w:hidden/>"), out.constData());
        QVERIFY(styleOfDocument(*w.document(), QStringLiteral("Heading2"))->hidden);
        // One step takes both back.
        QVERIFY(w.document()->undo());
        QVERIFY(recommended().contains(QStringLiteral("Heading1")));
        QVERIFY(recommended().contains(QStringLiteral("Heading2")));
        // Nothing changed, nothing done.
        const quint64 serial = w.document()->nextStepSerial();
        withDialog([&w] { w.act(QStringLiteral("style.manage"))->trigger(); }, QStringLiteral("manageStylesDialog"), [](QDialog *) {});
        QCOMPARE(w.document()->nextStepSerial(), serial);
    }

    void deletingAStyleOfYourOwnPutsItsTextBackToNormalInOneStepThatUndoes()
    {
        auto doc = open(makeDocx(para(run("one")) + para(run("two"))));
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        toggleBold(*doc, c);
        QString problem;
        office::wml::Style loud = styleFromSelection(*doc, c, QStringLiteral("Loud"));
        loud.basedOn = QStringLiteral("Normal");
        const QString id = createStyle(*doc, c, loud, &problem, true);
        QVERIFY2(!id.isEmpty(), qPrintable(problem));
        // A child style, based on the one to delete.
        office::wml::Style kid = styleFromSelection(*doc, c, QStringLiteral("Louder"));
        kid.basedOn = id;
        const QString kidId = createStyle(*doc, c, kid, &problem, false);
        QVERIFY2(!kidId.isEmpty(), qPrintable(problem));
        QCOMPARE(doc->story()->begin().blockFormat().stringProperty(tp::StyleName), id);
        QVERIFY(doc->story()->begin().begin().fragment().charFormat().fontWeight() >= QFont::DemiBold);
        // Built-in styles and styles the document lacks stay.
        QVERIFY(!deleteStyle(*doc, QStringLiteral("Heading1"), &problem));
        QVERIFY(!problem.isEmpty());
        QVERIFY(!deleteStyle(*doc, QStringLiteral("NoSuchStyle")));
        const quint64 serial = doc->nextStepSerial();
        QVERIFY(deleteStyle(*doc, id, &problem));
        QCOMPARE(doc->nextStepSerial(), serial + 1);
        QVERIFY(!doc->styleSheet().find(id));
        QVERIFY(doc->styleSheet().find(kidId));
        QCOMPARE(doc->styleSheet().find(kidId)->basedOn, QStringLiteral("Normal"));
        QVERIFY(doc->story()->begin().blockFormat().stringProperty(tp::StyleName).isEmpty());
        QVERIFY(doc->story()->begin().begin().fragment().charFormat().fontWeight() < QFont::DemiBold);
        for (const ListedStyle &e : listStyles(*doc, StyleFilter::All)) QVERIFY(e.id != id);
        const QByteArray saved = doc->toDocx();
        QVERIFY(!part(saved, QStringLiteral("/word/styles.xml")).contains("w:styleId=\"Loud\""));
        QVERIFY(!part(saved, QStringLiteral("/word/document.xml")).contains("Loud"));
        QVERIFY(doc->undo());
        QVERIFY(doc->styleSheet().find(id));
        QCOMPARE(doc->story()->begin().blockFormat().stringProperty(tp::StyleName), id);
        QVERIFY(doc->story()->begin().begin().fragment().charFormat().fontWeight() >= QFont::DemiBold);
        QCOMPARE(doc->styleSheet().find(kidId)->basedOn, id);
        QVERIFY(doc->redo());
        QVERIFY(!doc->styleSheet().find(id));
    }

    void aLockedStyleIsWrittenAndFormattingCanBeLimitedToTheStylesThatAreNotLocked()
    {
        auto doc = open(makeDocx(para(run("some words"))));
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QString problem;
        office::wml::Style loud = styleFromSelection(*doc, c, QStringLiteral("Loud"));
        loud.basedOn = QStringLiteral("Normal");
        const QString loudId = createStyle(*doc, c, loud, &problem, false);
        QVERIFY2(!loudId.isEmpty(), qPrintable(problem));
        QVERIFY(!styleLocked(*doc, loudId));
        QVERIFY(setStyleLocked(*doc, loudId, true));
        QVERIFY(styleLocked(*doc, loudId));
        QVERIFY2(part(doc->toDocx(), QStringLiteral("/word/styles.xml")).contains("<w:locked/>"), "the lock is written");
        // (Not limited yet: anything goes.)
        QVERIFY(!doc->formattingLimited());
        toggleBold(*doc, c);
        QVERIFY(!doc->takeFormattingRefused());
        QVERIFY(doc->undo());
        // Limited: no formatting by hand, no locked style, and the styles that are not locked still work.
        doc->setProtection(office::wml::protectionWithFormatting(std::nullopt, true));
        QVERIFY(doc->formattingLimited());
        const QString text = doc->story()->toPlainText();
        toggleBold(*doc, c);
        QVERIFY(doc->takeFormattingRefused());
        QVERIFY(doc->story()->begin().begin().fragment().charFormat().fontWeight() < QFont::DemiBold);
        setAlignment(*doc, c, Qt::AlignHCenter);
        QVERIFY(doc->takeFormattingRefused());
        applyParagraphStyle(*doc, c, loudId);
        QVERIFY(doc->takeFormattingRefused());
        QVERIFY(doc->story()->begin().blockFormat().stringProperty(tp::StyleName) != loudId);
        applyParagraphStyle(*doc, c, QStringLiteral("Heading1"));
        QVERIFY(!doc->takeFormattingRefused());
        QCOMPARE(doc->story()->begin().blockFormat().stringProperty(tp::StyleName), QStringLiteral("Heading1"));
        QCOMPARE(doc->story()->toPlainText(), text);
        // The settings part says so, and a file that says so is limited when it is opened.
        const QByteArray bytes = doc->toDocx();
        const QByteArray settings = part(bytes, QStringLiteral("/word/settings.xml"));
        QVERIFY2(settings.contains("<w:documentProtection") && settings.contains("w:formatting=\"1\"") && settings.contains("w:enforcement=\"1\""), settings.constData());
        auto again = open(bytes);
        QVERIFY(again->formattingLimited());
        QVERIFY(styleLocked(*again, loudId));
        // Limited off: the element goes (it said nothing else).
        QVERIFY(!office::wml::protectionWithFormatting(again->protection(), false).formatting);
        again->setProtection(std::nullopt);
        QVERIFY(!again->formattingLimited());
        QVERIFY(!part(again->toDocx(), QStringLiteral("/word/settings.xml")).contains("documentProtection"));
        // A protection that is there keeps what else it says.
        const office::wml::DocumentProtection edit = office::wml::makeDocumentProtection(QStringLiteral("trackedChanges"), QString());
        const office::wml::DocumentProtection both = office::wml::protectionWithFormatting(edit, true);
        QVERIFY(both.formatting && both.enforced && both.edit == QLatin1String("trackedChanges") && both.xml.contains("w:edit=\"trackedChanges\""));
        QVERIFY(!office::wml::protectionWithFormatting(both, false).xml.contains("formatting"));
    }

    void exportStylesWritesATemplateThatImportStylesCanTakeThemFrom()
    {
        auto doc = open(makeDocx(para(run("some words"))));
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        toggleBold(*doc, c);
        QString problem;
        office::wml::Style loud = styleFromSelection(*doc, c, QStringLiteral("Loud"));
        loud.basedOn = QStringLiteral("Normal");
        const QString loudId = createStyle(*doc, c, loud, &problem, false);
        QVERIFY2(!loudId.isEmpty(), qPrintable(problem));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("styles.dotx"));
        QVERIFY2(exportStyles(*doc, {loudId}, path, &problem), qPrintable(problem));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        QVERIFY(bytes.size() > 500);
        office::Package pack;
        QVERIFY(pack.read(bytes));
        QVERIFY2(pack.contentType(QStringLiteral("/word/document.xml")).contains(QLatin1String("template.main+xml")), "a template");
        auto back = open(bytes);
        QVERIFY(back);
        const office::wml::Style *got = back->styleSheet().find(loudId);
        QVERIFY(got);
        QCOMPARE(got->name, QStringLiteral("Loud"));
        // Nothing to write to is a problem said, and no file.
        QVERIFY(!exportStyles(*doc, {loudId}, dir.filePath(QStringLiteral("no/such/folder/x.dotx")), &problem));
        QVERIFY(!problem.isEmpty());
        // The dialog's own button: styles to check, then a file (here the dialog is only looked at).
        auto target = open(makeDocx(para(run("target"))));
        QCOMPARE(importStyles(*target, *back, {loudId}, false, &problem), 1);
    }

    void manageStylesLocksAStyleAndLimitsFormattingFromTheDialog()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a paragraph")))), QString());
        QVERIFY(!w.document()->formattingLimited());
        withDialog([&w] { w.act(QStringLiteral("style.manage"))->trigger(); }, QStringLiteral("manageStylesDialog"), [](QDialog *d) {
            auto *list = d->findChild<QListWidget *>(QStringLiteral("manageStylesList"));
            QVERIFY(list);
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toString() == QLatin1String("Heading2")) list->setCurrentRow(i);
            auto *locked = d->findChild<QCheckBox *>(QStringLiteral("manageLocked"));
            auto *limit = d->findChild<QCheckBox *>(QStringLiteral("manageLimitFormatting"));
            QVERIFY(locked && limit && d->findChild<QPushButton *>(QStringLiteral("manageExport")));
            QVERIFY(!locked->isChecked() && !limit->isChecked());
            locked->setChecked(true);
            limit->setChecked(true);
            shot(d, QStringLiteral("manage-styles-restrict.png"));
        });
        QVERIFY(styleLocked(*w.document(), QStringLiteral("Heading2")));
        QVERIFY(w.document()->formattingLimited());
        // The Bold command is refused, and the window says why.
        QVERIFY(w.act(QStringLiteral("fmt.bold")));
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("limited")));
        // Turned off again from the dialog: the protection goes, the lock stays.
        withDialog([&w] { w.act(QStringLiteral("style.manage"))->trigger(); }, QStringLiteral("manageStylesDialog"), [](QDialog *d) {
            auto *limit = d->findChild<QCheckBox *>(QStringLiteral("manageLimitFormatting"));
            QVERIFY(limit && limit->isChecked());
            limit->setChecked(false);
        });
        QVERIFY(!w.document()->formattingLimited());
        QVERIFY(!w.document()->protection().has_value());
        QVERIFY(styleLocked(*w.document(), QStringLiteral("Heading2")));
    }

    void importingStylesFromAnotherDocumentCopiesThemWithTheirBaseInOneStep()
    {
        auto from = open(makeDocx(para(run("source text"))));
        QTextCursor c(from->story());
        c.setPosition(0);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        toggleBold(*from, c);
        QString problem;
        office::wml::Style loud = styleFromSelection(*from, c, QStringLiteral("Loud"));
        loud.basedOn = QStringLiteral("Normal");
        const QString loudId = createStyle(*from, c, loud, &problem, true);
        QVERIFY2(!loudId.isEmpty(), qPrintable(problem));
        office::wml::Style kin = styleFromSelection(*from, c, QStringLiteral("Kin"));
        kin.basedOn = loudId;
        const QString kinId = createStyle(*from, c, kin, &problem, false);
        QVERIFY2(!kinId.isEmpty(), qPrintable(problem));
        auto to = open(makeDocx(para(run("target text")) + para(run("more"))));
        QVERIFY(!to->styleSheet().find(loudId) && !to->styleSheet().find(kinId));
        const quint64 serial = to->nextStepSerial();
        // One style asked for brings the style it is based on.
        QCOMPARE(importStyles(*to, *from, {kinId}, false, &problem), 2);
        QCOMPARE(to->nextStepSerial(), serial + 1);
        QVERIFY(to->styleSheet().find(loudId) && to->styleSheet().find(kinId));
        QCOMPARE(to->styleSheet().find(kinId)->basedOn, loudId);
        QCOMPARE(to->styleSheet().find(loudId)->rPr.bold, std::optional<bool>(true));
        QVERIFY(to->undo());
        QVERIFY(!to->styleSheet().find(loudId) && !to->styleSheet().find(kinId));
        QVERIFY(to->redo());
        // Styles the document has already are left alone unless asked to replace them; a replaced style restyles its text.
        QCOMPARE(importStyles(*to, *from, {kinId, loudId}, false, &problem), 0);
        office::wml::Style italicLoud = *from->styleSheet().find(loudId);
        italicLoud.rPr.bold = false;
        italicLoud.rPr.italic = true;
        QTextCursor none;
        QVERIFY(modifyStyle(*from, none, loudId, italicLoud, &problem));
        QCOMPARE(importStyles(*to, *from, {loudId}, true, &problem), 1);
        QCOMPARE(to->styleSheet().find(loudId)->rPr.italic, std::optional<bool>(true));
        // A style that is not in the other document, or is a table's, is no style to import.
        QCOMPARE(importStyles(*to, *from, {QStringLiteral("NoSuchStyle"), QStringLiteral("TableGrid")}, true, &problem), 0);
    }

    void theVerticalRulerShowsTheMarginsOfThePagesAndComesAndGoesWithTheCommand()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        w.setDocument(open(makeDocx(para(run("one")) + para(run("two")))), QString());
        QVERIFY(w.act(QStringLiteral("view.verticalRuler")));
        auto *ruler = w.findChild<write::VerticalRuler *>(QStringLiteral("verticalRuler"));
        QVERIFY(ruler);
        QVERIFY(!w.act(QStringLiteral("view.verticalRuler"))->isChecked());
        QVERIFY(!ruler->isVisible());
        w.act(QStringLiteral("view.verticalRuler"))->trigger();
        QTRY_VERIFY(ruler->isVisible());
        QVERIFY(ruler->mapToGlobal(QPoint(ruler->width(), 0)).x() <= w.view()->mapToGlobal(QPoint(0, 0)).x() + 2);   // (left of the pages)
        double top = 0, bottom = 0;
        QTRY_VERIFY(ruler->textAreaOf(0, &top, &bottom));
        const QRect page = w.view()->pageRect(0);
        const double scale = w.view()->zoom() * 96.0 / 72.0;
        const double pageTop = ruler->mapFromGlobal(w.view()->viewport()->mapToGlobal(QPoint(0, page.top()))).y();
        QVERIFY2(std::abs((top - pageTop) - 72 * scale) < 2, qPrintable(QString::number(top - pageTop)));   // (the page's top margin: an inch)
        QVERIFY(bottom > top + 100);
        // The text area is white and the margins are gray, in the ruler's own picture.
        const QImage img = ruler->grab().toImage();
        const int mid = int((top + bottom) / 2), inMargin = int(pageTop + 20 * scale);
        QVERIFY(mid < img.height() && inMargin >= 0 && inMargin < img.height());
        QVERIFY(img.pixelColor(img.width() / 2, mid).lightness() > img.pixelColor(img.width() / 2, inMargin).lightness());
        shot(&w, QStringLiteral("vertical-ruler.png"));
        // The tree of the outline view has no pages: the ruler goes, and comes back with the pages.
        w.act(QStringLiteral("view.outline"))->trigger();
        QTRY_VERIFY(!ruler->isVisible());
        w.act(QStringLiteral("view.printLayout"))->trigger();
        QTRY_VERIFY(ruler->isVisible());
        w.act(QStringLiteral("view.verticalRuler"))->trigger();
        QTRY_VERIFY(!ruler->isVisible());
    }

    void manageStylesCanDeleteAStyleOfYourOwnAndImportStylesFromAnotherDocument()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a paragraph")))), QString());
        QString problem;
        QTextCursor c(w.document()->story());
        c.setPosition(0);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        office::wml::Style mine = styleFromSelection(*w.document(), c, QStringLiteral("Mine"));
        mine.basedOn = QStringLiteral("Normal");
        const QString mineId = createStyle(*w.document(), c, mine, &problem, false);
        QVERIFY2(!mineId.isEmpty(), qPrintable(problem));
        withDialog([&w] { w.act(QStringLiteral("style.manage"))->trigger(); }, QStringLiteral("manageStylesDialog"), [&](QDialog *d) {
            auto *list = d->findChild<QListWidget *>(QStringLiteral("manageStylesList"));
            auto *del = d->findChild<QPushButton *>(QStringLiteral("manageDelete"));
            auto *imp = d->findChild<QPushButton *>(QStringLiteral("manageImport"));
            QVERIFY(list && del && imp);
            auto pick = [&](const QString &id) {
                for (int i = 0; i < list->count(); ++i)
                    if (list->item(i)->data(Qt::UserRole).toString() == id) {
                        list->setCurrentRow(i);
                        return true;
                    }
                return false;
            };
            QVERIFY(pick(QStringLiteral("Heading1")));
            QVERIFY(!del->isEnabled());   // (a style that comes with the program stays)
            QVERIFY(pick(mineId));
            QVERIFY(del->isEnabled());
            shot(d, QStringLiteral("manage-styles-delete.png"));
            del->click();
            QVERIFY(!pick(mineId));
        });
        QVERIFY(!w.document()->styleSheet().find(mineId));
        QVERIFY(w.document()->undo());
        QVERIFY(w.document()->styleSheet().find(mineId));
        // Import: a document with two styles of its own; check one, and it comes (and the style it is based on).
        auto from = open(makeDocx(para(run("other"))));
        QTextCursor fc(from->story());
        fc.setPosition(0);
        fc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        office::wml::Style base = styleFromSelection(*from, fc, QStringLiteral("Base Look"));
        base.basedOn = QStringLiteral("Normal");
        const QString baseId = createStyle(*from, fc, base, &problem, false);
        office::wml::Style top = styleFromSelection(*from, fc, QStringLiteral("Top Look"));
        top.basedOn = baseId;
        const QString topId = createStyle(*from, fc, top, &problem, false);
        QVERIFY(!baseId.isEmpty() && !topId.isEmpty());
        bool imported = false;
        withDialog([&] { imported = importStylesDialog(&w, w.document(), *from); }, QStringLiteral("importStylesDialog"), [&](QDialog *d) {
            auto *list = d->findChild<QListWidget *>(QStringLiteral("importStylesList"));
            QVERIFY(list);
            QCOMPARE(list->count(), 2);
            shot(d, QStringLiteral("import-styles.png"));
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toString() == topId) list->item(i)->setCheckState(Qt::Checked);
        });
        QVERIFY(imported);
        QVERIFY(w.document()->styleSheet().find(topId) && w.document()->styleSheet().find(baseId));
    }

    // ---- the review's fixes
    void saveAsOfAProtectedDocumentDoesNotLiftTheProtection()
    {
        QTemporaryDir dir;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(protectedDocx(QStringLiteral("readOnly"), QStringLiteral("pw"))), QString());
        QVERIFY(w.isReadOnly());
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("copy.docx")); });
        QVERIFY(w.saveAs());
        QVERIFY2(w.isReadOnly(), "Save As lifted the protection");
        QVERIFY(w.document()->protection() && w.document()->protection()->enforced);
    }

    void restrictEditingAndLockTrackingCanBeRunInAProtectedWindowToStopTheProtection()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(protectedDocx(QStringLiteral("readOnly"), QStringLiteral("pw"))), QString());
        QVERIFY(w.isReadOnly());
        // Lock Tracking opens its box too (and a wrong password stops nothing).
        withDialog([&w] { w.act(QStringLiteral("review.lockTracking"))->trigger(); }, QStringLiteral("restrictEditingDialog"), [](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("protectPassword"))->setText(QStringLiteral("wrong"));
        });
        QVERIFY(w.isReadOnly());
        withDialog([&w] { w.act(QStringLiteral("review.restrictEditing"))->trigger(); }, QStringLiteral("restrictEditingDialog"), [](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("protectPassword"))->setText(QStringLiteral("pw"));
        });
        QVERIFY(!w.isReadOnly());
        QVERIFY(!w.document()->protection());
    }

    void theOdtNoteListsProtectionAndNoProofingButNotKerning()
    {
        auto doc = open(makeDocx(para(run("kerned", "<w:kern w:val=\"28\"/>") + run(" skipped", "<w:noProof/>")), "<w:zoom w:percent=\"100\"/>"));
        doc->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        QStringList notes;
        QString err;
        QVERIFY(!doc->toOdt(&err, &notes).isEmpty());
        const QString all = notes.join(QLatin1Char('\n'));
        QVERIFY2(all.contains(QLatin1String("protection")) && all.contains(QLatin1String("spelling")), qPrintable(all));
        QVERIFY2(!all.contains(QLatin1String("kerning")), qPrintable(all));   // (kerning is saved in the file now)
    }

    // The pair of documents for the Compare tests below: a picture between two words that change, and a heading and a list item that are new.
    std::unique_ptr<WriteDoc> compareResult(bool protectOriginal, bool changeTheWords = true)
    {
        auto original = open(makeDocx(para(run("Alpha")) + para(run("one two")) + para(run("Omega"))));
        QTextCursor at(original->story());
        at.setPosition(original->story()->findBlockByNumber(1).position() + 4);
        if (insertPicture(*original, at, pngBytes(), QStringLiteral("p")) != PictureResult::Ok) return nullptr;   // "one <pic>two"
        if (protectOriginal) original->setProtection(office::wml::makeDocumentProtection(QStringLiteral("trackedChanges"), QString()));
        auto revised = open(makeDocx(para(run("Alpha")) + para(run("New heading")) + para(run("New item")) + para(run(changeTheWords ? "three" : "one two")) + para(run("Omega"))));
        QTextCursor h(revised->story());
        h.setPosition(revised->story()->findBlockByNumber(1).position());
        applyParagraphStyle(*revised, h, QStringLiteral("Heading1"));
        QTextCursor l(revised->story());
        l.setPosition(revised->story()->findBlockByNumber(2).position());
        toggleList(*revised, l, false);
        return compareDocuments(*original, *revised, CompareOptions(), nullptr);
    }

    void theCompareResultDoesNotInheritTheOriginalsProtection()
    {
        auto result = compareResult(true);
        QVERIFY(result);
        QVERIFY2(!result->protection(), "the Compare window inherited the protection");
    }

    void compareNeverDeletesAnUnchangedPictureBetweenChangedWords()
    {
        auto result = compareResult(false);
        QVERIFY(result);
        auto accepted = open(result->toDocx());
        acceptAll(*accepted);
        QCOMPARE(picturesIn(*accepted), 1);   // (not swallowed by the deleted words around it)
        auto rejected = open(result->toDocx());
        rejectAll(*rejected);
        QCOMPARE(picturesIn(*rejected), 1);
    }

    void aParagraphCompareInsertsKeepsItsStyle()
    {
        auto result = compareResult(false, false);
        QVERIFY(result);
        auto accepted = open(result->toDocx());
        acceptAll(*accepted);
        bool found = false, heading = false;
        for (QTextBlock b = accepted->story()->begin(); b.isValid(); b = b.next())
            if (b.text() == QLatin1String("New heading")) {
                found = true;
                heading = b.blockFormat().stringProperty(tp::StyleName) == QLatin1String("Heading1");
            }
        QVERIFY(found);
        QVERIFY2(heading, "the inserted heading lost its style");
    }

    void aListItemCompareInsertsStaysAListItem()
    {
        auto result = compareResult(false, false);
        QVERIFY(result);
        auto accepted = open(result->toDocx());
        acceptAll(*accepted);
        bool found = false, item = false;
        for (QTextBlock b = accepted->story()->begin(); b.isValid(); b = b.next())
            if (b.text() == QLatin1String("New item")) {
                found = true;
                item = listKindOf(*accepted, b) == ListKind::Bullets;
            }
        QVERIFY(found);
        QVERIFY2(item, "the inserted list item lost its list");
    }

    void aLargeCompareWithOneInsertedParagraphStaysOneChange()
    {
        QByteArray one, two;
        for (int i = 0; i < 7000; ++i) {
            const QByteArray text = QByteArray("Line number ") + QByteArray::number(i) + " of the long document";
            one += para(run(text.constData()));
            if (i == 3) two += para(run("A paragraph that was added near the top"));
            two += para(run(text.constData()));
        }
        auto a = open(makeDocx(one)), b = open(makeDocx(two));
        int changes = 0;
        auto r = compareDocuments(*a, *b, CompareOptions(), &changes);
        QVERIFY(r);
        QVERIFY2(changes <= 2, qPrintable(QString::number(changes)));
        auto accepted = open(r->toDocx());
        acceptAll(*accepted);
        QCOMPARE(texts(*accepted), texts(*b));
    }

    void sortRefusesTooManyParagraphsWithAMessage()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QByteArray body;
        for (int i = 0; i < 5200; ++i) body += para(run(QByteArray::number(5200 - i).constData()));
        w.setDocument(open(makeDocx(body)), QString());
        w.view()->selectAll();
        SortOptions o;
        o.keys = {SortKey{}};
        QCOMPARE(w.sortSelection(o), 0);
        QVERIFY2(w.statusBar()->currentMessage().contains(QLatin1String("too many")), qPrintable(w.statusBar()->currentMessage()));
        QCOMPARE(w.document()->story()->findBlockByNumber(0).text(), QStringLiteral("5200"));
    }

    void translateRefusesPlainHttpExceptForThisComputerAndKeepsTheAddressShort()
    {
        QVERIFY(translateUrl(QStringLiteral("http://translate.example.org/"), QStringLiteral("fr"), QStringLiteral("x")).isEmpty());
        QVERIFY(!translateUrl(QStringLiteral("http://localhost:5000/"), QStringLiteral("fr"), QStringLiteral("x")).isEmpty());
        QVERIFY(!translateUrl(QStringLiteral("http://127.0.0.1:5000/"), QStringLiteral("fr"), QStringLiteral("x")).isEmpty());
        // Letters that take nine characters each once written into the address are cut to keep it under 8 KB.
        const QString url = translateUrl(QString(), QStringLiteral("ja"), QString(5000, QChar(0x3042)));
        QVERIFY(!url.isEmpty() && url.size() < 8200);
        // A pair of surrogates is never cut in two.
        QString emoji = QStringLiteral("a");
        for (int i = 0; i < 2600; ++i) emoji += QString::fromUcs4(U"\U0001F600");
        const QString cutUrl = translateUrl(QString(), QStringLiteral("fr"), emoji);
        QUrlQuery q{QUrl(cutUrl)};
        const QString sent = q.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded);
        QVERIFY(!sent.isEmpty());
        for (int i = 0; i < sent.size(); ++i) {
            if (sent.at(i).isHighSurrogate()) {
                QVERIFY2(i + 1 < sent.size() && sent.at(i + 1).isLowSurrogate(), "a pair was cut");
                ++i;   // (its second half)
            } else {
                QVERIFY2(!sent.at(i).isLowSurrogate(), "a pair was cut");
            }
        }
    }

    void protectionIsWrittenTheWayOtherProgramsReadItInTheDocumentsOwnPrefix()
    {
        namespace wml = jp::office::wml;
        const QByteArray settings = "<x:zoom x:percent=\"100\"/>";
        QByteArray body = "<?xml version=\"1.0\"?><x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><x:body><x:p><x:r><x:t>a</x:t></x:r></x:p></x:body></x:document>";
        Q_UNUSED(body);
        const QByteArray out = wml::settingsWithDocumentProtection("<?xml version=\"1.0\"?><x:settings xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">" + settings + "</x:settings>",
                                                                   wml::makeDocumentProtection(QStringLiteral("readOnly"), QStringLiteral("pw")));
        QVERIFY2(out.contains("<x:documentProtection x:edit=\"readOnly\""), out.constData());
        QVERIFY(!out.contains("<w:") && !out.contains(" w:"));
        for (const char *a : {"cryptProviderType=\"rsaAES\"", "cryptAlgorithmClass=\"hash\"", "cryptAlgorithmType=\"typeAny\"", "cryptAlgorithmSid=\"14\"", "cryptSpinCount=\"100000\"", ":hash=\"", ":salt=\""})
            QVERIFY2(out.contains(a), a);
        // Read back (by either form), it accepts the password.
        const auto read = wml::settingsDocumentProtection(out);
        QVERIFY(read && read->hasPassword() && wml::documentProtectionAccepts(*read, QStringLiteral("pw")) && !wml::documentProtectionAccepts(*read, QStringLiteral("px")));
    }

    void theHashOfAFixedSaltAndPasswordIsTheKnownAnswer()
    {
        namespace wml = jp::office::wml;
        QByteArray salt;
        for (int i = 0; i < 16; ++i) salt.append(char(i));
        // Worked out apart from this code (SHA-512 of the salt and the UTF-16 password, then 10,000 rounds of the hash and a four-byte counter).
        QCOMPARE(wml::protectionHash(salt, QStringLiteral("secret"), 10000).toBase64(),
                 QByteArray("AC+1sAKQzIdc0mQ+PRuDVuw+IuWZnDJeVt5/o//z13rTpptv+u/9lComOtJwhRUVIqRGjBMjO7vSsz9kqvxzqg=="));
        const wml::DocumentProtection p = wml::makeDocumentProtection(QStringLiteral("readOnly"), QStringLiteral("secret"), salt);
        QVERIFY(p.xml.contains("w:salt=\"AAECAwQFBgcICQoLDA0ODw==\""));
        QCOMPARE(wml::checkDocumentPassword(p, QStringLiteral("secret")), wml::PasswordCheck::Right);
        QCOMPARE(wml::checkDocumentPassword(p, QStringLiteral("nope")), wml::PasswordCheck::Wrong);
    }

    void aHashThatIsLegacyOrAsksForTooManyRoundsIsSaidToBeUnsupportedAndIsNeverRun()
    {
        namespace wml = jp::office::wml;
        wml::DocumentProtection p;
        p.edit = QStringLiteral("readOnly");
        p.enforced = true;
        p.xml = "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\" w:cryptAlgorithmSid=\"1\" w:cryptSpinCount=\"50000\" w:hash=\"AAAA\" w:salt=\"AAAA\"/>";   // (MD2)
        QCOMPARE(wml::checkDocumentPassword(p, QStringLiteral("x")), wml::PasswordCheck::Unsupported);
        p.xml = "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\" w:algorithmName=\"SHA-512\" w:hashValue=\"AAAA\" w:saltValue=\"AAAA\" w:spinCount=\"2000000000\"/>";
        QElapsedTimer timer;
        timer.start();
        QCOMPARE(wml::checkDocumentPassword(p, QStringLiteral("x")), wml::PasswordCheck::Unsupported);
        QVERIFY(timer.elapsed() < 1000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")));
        // A check that is canceled stops.
        std::atomic<bool> cancel{true};
        p.xml = "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\" w:algorithmName=\"SHA-512\" w:hashValue=\"AAAA\" w:saltValue=\"AAAA\" w:spinCount=\"900000\"/>";
        QCOMPARE(wml::checkDocumentPassword(p, QStringLiteral("x"), &cancel), wml::PasswordCheck::Canceled);
    }

    void aProtectedWindowSaysPlainlyWhenItCannotCheckThePassword()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QByteArray docx = protectedDocx(QStringLiteral("readOnly"), QStringLiteral("pw"));
        auto d = open(docx);
        office::wml::DocumentProtection md2;
        md2.edit = QStringLiteral("readOnly");
        md2.enforced = true;
        md2.xml = "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\" w:cryptAlgorithmSid=\"1\" w:cryptSpinCount=\"10\" w:hash=\"AAAA\" w:salt=\"AAAA\"/>";
        d->setProtection(md2);
        w.setDocument(std::move(d), QString());
        QVERIFY(w.isReadOnly());
        withDialog([&w] { w.act(QStringLiteral("review.restrictEditing"))->trigger(); }, QStringLiteral("restrictEditingDialog"), [](QDialog *dlg) {
            dlg->findChild<QLineEdit *>(QStringLiteral("protectPassword"))->setText(QStringLiteral("anything"));
        });
        QVERIFY(w.isReadOnly());
        QVERIFY2(w.statusBar()->currentMessage().contains(QLatin1String("can't check")), qPrintable(w.statusBar()->currentMessage()));
        QVERIFY(!w.statusBar()->currentMessage().contains(QLatin1String("not the password")));
    }

    void translateIsRefusedForPlainHttpAndOpensThroughTheBrowserHookWithTheCutTextTold()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("x")))), QString());
        QList<QUrl> opened;
        bool answer = true;
        w.setUrlOpener([&](const QUrl &u) {
            opened << u;
            return answer;
        });
        QVERIFY(!w.openTranslation(QStringLiteral("hello"), QStringLiteral("fr"), QStringLiteral("http://elsewhere.example/")));
        QVERIFY(opened.isEmpty());
        QVERIFY(w.openTranslation(QStringLiteral("hello"), QStringLiteral("fr"), QStringLiteral("https://translate.example/")));
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.first().scheme(), QStringLiteral("https"));
        QVERIFY(opened.first().query().contains(QLatin1String("target=fr")));
        // Longer than the limit: opened, and the cut told.
        QVERIFY(w.openTranslation(QString(6000, QLatin1Char('b')), QStringLiteral("fr"), QString()));
        QVERIFY2(w.statusBar()->currentMessage().contains(QLatin1String("5000")) || w.statusBar()->currentMessage().contains(QLatin1String("5,000")), qPrintable(w.statusBar()->currentMessage()));
        // A browser that does not open is said so.
        answer = false;
        QVERIFY(!w.openTranslation(QStringLiteral("hello"), QStringLiteral("fr"), QString()));
        QVERIFY2(w.statusBar()->currentMessage().contains(QLatin1String("could not be opened")), qPrintable(w.statusBar()->currentMessage()));
        QCOMPARE(cutAtLetters(QStringLiteral("ab"), 5), QStringLiteral("ab"));
    }

    void aCompareThatIsCanceledMakesNothing()
    {
        auto a = open(makeDocx(para(run("one")) + para(run("two")))), b = open(makeDocx(para(run("one")) + para(run("three"))));
        QString err = QStringLiteral("x");
        auto r = compareDocuments(*a, *b, CompareOptions(), nullptr, &err, [](int, int) { return false; });
        QVERIFY(!r);
        QVERIFY(err.isEmpty());
    }

    void aHorizontalLineIsAParagraphWithABorderUnderItAndTheCaretGoesBelow()
    {
        auto doc = open(makeDocx(para(run("above"))));
        QTextCursor c(doc->story());
        c.setPosition(2);
        QVERIFY(insertHorizontalLine(*doc, c));
        QCOMPARE(texts(*doc), (QStringList{"above", "", ""}));
        QCOMPARE(doc->story()->findBlock(c.position()).blockNumber(), 2);
        const QByteArray out = part(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QCOMPARE(out.count("<w:pBdr>"), 1);
        QVERIFY2(out.contains("<w:bottom w:val=\"single\""), out.constData());
        auto again = open(doc->toDocx());
        QVERIFY(again->story()->findBlockByNumber(1).blockFormat().hasProperty(tp::Borders));
        QVERIFY(!again->story()->findBlockByNumber(2).blockFormat().hasProperty(tp::Borders));
        doc->story()->undo();
        QCOMPARE(texts(*doc), (QStringList{"above"}));
    }

    void revealFormattingTellsWhatIsSetAtTheCaret()
    {
        auto doc = open(makeDocx(para(run("bold words", "<w:b/><w:sz w:val=\"28\"/><w:color w:val=\"FF0000\"/>"), "<w:jc w:val=\"center\"/><w:ind w:left=\"720\"/>")));
        QTextCursor c(doc->story());
        c.setPosition(3);
        QMap<QString, QString> facts;
        for (const auto &f : describeFormatting(*doc, c)) facts.insert(f.first, f.second);
        QCOMPARE(facts.value(QStringLiteral("Look")), QStringLiteral("bold"));
        QCOMPARE(facts.value(QStringLiteral("Size")), QStringLiteral("14 pt"));
        QCOMPARE(facts.value(QStringLiteral("Color")), QStringLiteral("#FF0000"));
        QCOMPARE(facts.value(QStringLiteral("Alignment")), QStringLiteral("Centered"));
        QVERIFY(facts.value(QStringLiteral("Indents (left, right, first line)")).startsWith(QLatin1String("36 pt")));
        QVERIFY(!facts.value(QStringLiteral("Paragraph style")).isEmpty());
    }

    void goToFindsEndnotesCommentsFieldsTablesGraphicsAndEquations()
    {
        const QByteArray cell = "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>c</w:t></w:r></w:p></w:tc>";
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"4000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>" + cell + cell + "</w:tr><w:tr>" + cell + cell + "</w:tr></w:tbl>";
        QByteArray body = "<w:p><w:r><w:t>first words here</w:t></w:r></w:p>";
        body += table + "<w:p><w:r><w:t>between</w:t></w:r></w:p>" + table;
        body += "<w:p><w:r><w:t>a field </w:t></w:r><w:fldSimple w:instr=\" DATE \"><w:r><w:t>today</w:t></w:r></w:fldSimple></w:p>";
        body += "<w:p><m:oMath xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:r><m:t>x+1</m:t></m:r></m:oMath><w:r><w:t> and last</w:t></w:r></w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        // Made by the program's own commands, from the end back so that earlier places keep theirs.
        const int lastWords = doc->story()->toPlainText().indexOf(QStringLiteral("last"));
        QTextCursor at(doc->story());
        at.setPosition(lastWords);
        QVERIFY(insertPictureImage(*doc, at, QImage(8, 8, QImage::Format_RGB32)) == PictureResult::Ok);
        at.setPosition(3);
        at.setPosition(8, QTextCursor::KeepAnchor);
        QVERIFY(addComment(*doc, at, QStringLiteral("look")) >= 0);
        at = QTextCursor(doc->story());
        at.setPosition(10);
        QVERIFY(insertEndnote(*doc, at));
        QString problem;
        for (GoToKind kind : {GoToKind::Endnote, GoToKind::Comment, GoToKind::Graphic, GoToKind::Equation, GoToKind::Field}) {
            QCOMPARE(goToItems(*doc, kind).size(), 1);
            const int one = goToPosition(*doc, kind, QStringLiteral("1"), 0, &problem);
            QVERIFY2(one >= 0, qPrintable(problem));
            QCOMPARE(goToPosition(*doc, kind, QStringLiteral("2"), 0), -1);
            QCOMPARE(goToPosition(*doc, kind, QStringLiteral("+1"), 0), one);
            QCOMPARE(goToPosition(*doc, kind, QStringLiteral("0"), 0, &problem), -1);
            QVERIFY(!problem.isEmpty());
        }
        const QVector<GoToItem> tables = goToItems(*doc, GoToKind::Table);
        QCOMPARE(tables.size(), 2);
        QVERIFY(tables[0].position < tables[1].position);
        QCOMPARE(goToPosition(*doc, GoToKind::Table, QStringLiteral("2"), 0), tables[1].position);
        QCOMPARE(goToPosition(*doc, GoToKind::Table, QStringLiteral("+1"), tables[0].position + 1), tables[1].position);
        QCOMPARE(goToPosition(*doc, GoToKind::Table, QStringLiteral("3"), 0), -1);
        QVERIFY(goToPosition(*doc, GoToKind::Graphic, QStringLiteral("1"), 0) > goToPosition(*doc, GoToKind::Equation, QStringLiteral("1"), 0));
        QVERIFY(goToPosition(*doc, GoToKind::Comment, QStringLiteral("1"), 0) < goToPosition(*doc, GoToKind::Endnote, QStringLiteral("1"), 0));
    }
    // The window has the command search box, in the ribbon's top row, and its extra words name only what the app has.
    void theCommandSearchBoxIsInTheWindow()
    {
        Q_INIT_RESOURCE(write);   // (JeffWrite's ribbon and the command search's words)
        WriteWindow w;
        w.resize(1000, 700);
        w.show();
        const QString problem = jptest::commandSearchProblem(w, QStringLiteral(":/write/cmdsearch.json"), QStringLiteral("page size"), QStringLiteral("Size"));
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
        jptest::saveCommandSearchPicture(w, QStringLiteral("jeffwrite"), QStringLiteral("page size"));
    }

    // In a read-only document the controls that change it are turned off, the menus' items too: the search lists them grey, and Enter runs nothing.
    void aReadOnlyDocumentsTurnedOffMenuItemsAreNotRunFromTheSearch()
    {
        Q_INIT_RESOURCE(write);
        WriteWindow w;
        w.resize(1000, 700);
        w.show();
        w.setReadOnly(true);
        auto *box = w.findChild<jp::CommandSearchBox *>();
        QVERIFY(box);
        const QList<jp::cmdsearch::Entry> all = jp::cmdsearch::collect(&w, jp::cmdsearch::Words());
        const jp::cmdsearch::Entry *target = nullptr;
        for (const auto &e : all)   // a menu item that is on itself, in a menu whose button was turned off
            if (e.kind == jp::cmdsearch::Kind::Command && e.action && e.action->isEnabled() && e.button && !e.button->isEnabled() && !e.opensMenu && !e.name.isEmpty() && !e.action->objectName().isEmpty()) {
                target = &e;
                break;
            }
        QVERIFY2(target, "no menu item under a turned-off button");
        QSignalSpy ran(target->action, &QAction::triggered);
        QVERIFY(!jp::cmdsearch::available(*target, &w));
        box->setText(target->name);
        const int row = [&] {
            for (int i = 0; i < box->list()->count(); ++i)
                if (box->list()->item(i)->data(Qt::UserRole).toInt() >= 0 && box->shownResults().value(box->list()->item(i)->data(Qt::UserRole).toInt()).id == target->id) return i;
            return -1;
        }();
        QVERIFY(row >= 0);
        QVERIFY(!(box->list()->item(row)->flags() & Qt::ItemIsEnabled));
        for (int i = 0; i < 12; ++i) QTest::keyClick(box, Qt::Key_Down);
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(ran.count(), 0);
    }

    // The search's time with every gallery item of the ribbon: the index (every tab, menu, and gallery) made when the box gets the cursor, and a keystroke's search over it.
    void theSearchKeepsUpWithEveryGalleryItemOfTheRibbon()
    {
        Q_INIT_RESOURCE(write);
        WriteWindow w;
        w.resize(1000, 700);
        w.show();
        QElapsedTimer clock;
        clock.start();
        const QList<jp::cmdsearch::Entry> all = jp::cmdsearch::collect(&w, jp::cmdsearch::Words());
        const qint64 indexMs = clock.elapsed();
        int gallery = 0;
        for (const auto &e : all) {
            QVERIFY(e.indexed);
            if (e.kind == jp::cmdsearch::Kind::Gallery) ++gallery;
        }
        const QStringList queries = {QStringLiteral("h"), QStringLiteral("he"), QStringLiteral("hea"), QStringLiteral("head"), QStringLiteral("headi"), QStringLiteral("heading"),
                                     QStringLiteral("page siz"), QStringLiteral("paragrph"), QStringLiteral("line spacing"), QStringLiteral("table style")};
        clock.restart();
        for (int round = 0; round < 20; ++round)
            for (const QString &q : queries) jp::cmdsearch::find(all, q);
        const double perKeystroke = double(clock.nsecsElapsed()) / 1e6 / (20.0 * queries.size());
        qInfo("search timing: %d entries (%d gallery items), index %lld ms, %.3f ms per keystroke", int(all.size()), gallery, indexMs, perKeystroke);
    }

    // The Clipboard pane: the Clipboard group's launcher opens it, the key tip is the suite's, a copy of words is kept as formatted text, and a click on the item runs the window's own Paste once.
    void theClipboardPaneIsWiredIn()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("Two words")))), QString());
        jp::clipcheck::paneWiring(&w, [&] {
            w.act(QStringLiteral("edit.selectAll"))->trigger();
            QTRY_VERIFY(w.act(QStringLiteral("edit.copy"))->isEnabled());
            w.act(QStringLiteral("edit.copy"))->trigger();
        }, jp::ClipboardHistory::Kind::FormattedText);
    }

    static void copyAllOf(WriteWindow &w)
    {
        w.act(QStringLiteral("edit.selectAll"))->trigger();
        QTRY_VERIFY(w.act(QStringLiteral("edit.copy"))->isEnabled());
        w.act(QStringLiteral("edit.copy"))->trigger();
    }

    // A table copied, then other words: putting the older item back from the pane pastes the table as it did when it was the newest copy.
    void anOlderClipboardItemPastesAsTheCopyDid()
    {
        jp::clipcheck::Rig rig;
        WriteWindow src;   // (open while the others are pasted: what a copy refers to goes with the last document)
        tableWindow(src, 2, 3);
        copyAllOf(src);
        QTRY_COMPARE(rig.h->items().size(), 1);
        QByteArray newest;
        {
            WriteWindow d;
            d.setNotifier([](const QString &, const QString &) {});
            d.show();
            d.setDocument(open(makeDocx(para(run("x")))), QString());
            d.act(QStringLiteral("edit.paste"))->trigger();
            QVERIFY(count(d, "<w:tbl>") >= 1);
            newest = bodyXml(d.document()->toDocx());
        }
        WriteWindow other;
        other.setNotifier([](const QString &, const QString &) {});
        other.show();
        other.setDocument(open(makeDocx(para(run("Some other words")))), QString());
        copyAllOf(other);
        QTRY_COMPARE(rig.h->items().size(), 2);
        WriteWindow d;
        d.setNotifier([](const QString &, const QString &) {});
        d.show();
        d.setDocument(open(makeDocx(para(run("x")))), QString());
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&d);
        QVERIFY(pane);
        pane->pasteItem(rig.h->items().last().id);
        QCOMPARE(bodyXml(d.document()->toDocx()), newest);
    }

    // A paste from the pane is refused in a document protected from editing, as an ordinary paste is.
    void thePaneCannotPasteIntoAProtectedDocument()
    {
        jp::clipcheck::Rig rig;
        {
            WriteWindow src;
            src.setNotifier([](const QString &, const QString &) {});
            src.show();
            src.setDocument(open(makeDocx(para(run("Words to move")))), QString());
            copyAllOf(src);
            QTRY_COMPARE(rig.h->items().size(), 1);
        }
        WriteWindow d;
        d.setNotifier([](const QString &, const QString &) {});
        d.show();
        d.setDocument(open(makeDocx(para(run("hello")))), QString());
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&d);
        QVERIFY(pane);
        d.setDocument(open(protectedDocx(QStringLiteral("readOnly"), QStringLiteral("pw"))), QString());
        QVERIFY(d.isReadOnly());
        const QString before = d.document()->story()->toPlainText();
        pane->pasteItem(rig.h->items().first().id);
        QCOMPARE(d.document()->story()->toPlainText(), before);
    }

    // Paste All is one step of Undo.
    void pasteAllFromThePaneIsOneStepOfUndo()
    {
        jp::clipcheck::Rig rig;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("start")))), QString());
        for (const char *words : {"alpha", "beta", "gamma"}) {
            auto *md = new QMimeData;
            md->setText(QLatin1String(words));
            QApplication::clipboard()->setMimeData(md);
        }
        QTRY_COMPARE(rig.h->items().size(), 3);
        QTextCursor end(w.document()->story());
        end.movePosition(QTextCursor::End);
        w.view()->setCursor(end);
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&w);
        QVERIFY(pane);
        const QString before = w.document()->story()->toPlainText();
        pane->pasteAll();
        const QString after = w.document()->story()->toPlainText();
        QVERIFY(after.contains(QStringLiteral("alpha")) && after.contains(QStringLiteral("beta")) && after.contains(QStringLiteral("gamma")));
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), before);
    }
    // Paste All into a document that refuses every item adds no step of Undo and does not mark it as changed; with the second of three refused it is one whole step that Undo takes out.
    void pasteAllThatPastesNothingLeavesNoStep()
    {
        jp::clipcheck::Rig rig;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("start")))), QString());
        for (const char *words : {"alpha", "beta", "gamma"}) {
            auto *md = new QMimeData;
            md->setText(QLatin1String(words));
            QApplication::clipboard()->setMimeData(md);
        }
        QTRY_COMPARE(rig.h->items().size(), 3);
        QTextCursor end(w.document()->story());
        end.movePosition(QTextCursor::End);
        w.view()->setCursor(end);
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&w);
        QVERIFY(pane);
        const QString before = w.document()->story()->toPlainText();
        const quint64 lastStep = w.document()->lastStepSerial();
        const bool modified = w.document()->isModified();
        w.setReadOnly(true);
        pane->pasteAll();
        w.setReadOnly(false);
        QCOMPARE(w.document()->story()->toPlainText(), before);
        QCOMPARE(w.document()->lastStepSerial(), lastStep);
        QCOMPARE(w.document()->isModified(), modified);
        {
            jp::clipcheck::RefuseTheSecond refuse(&w, QStringLiteral("edit.paste"));
            pane->pasteAll();
            QCOMPARE(refuse.pastes, 3);
        }
        const QString after = w.document()->story()->toPlainText();
        QVERIFY(after.contains(QStringLiteral("alpha")) && !after.contains(QStringLiteral("beta")) && after.contains(QStringLiteral("gamma")));
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->story()->toPlainText(), before);
        QCOMPARE(w.document()->lastStepSerial(), lastStep);
    }
    // A copy keeps its formatting in the history after the document it came from has been closed, while the program stays open in another window.
    void anItemPastesWithItsFormattingAfterItsDocumentIsClosed()
    {
        jp::clipcheck::Rig rig;
        WriteWindow keep;
        keep.setNotifier([](const QString &, const QString &) {});
        keep.show();
        keep.setDocument(open(makeDocx(para(run("target")))), QString());
        {
            WriteWindow from;
            from.setNotifier([](const QString &, const QString &) {});
            from.show();
            from.setDocument(open(makeDocx(para(run("loud words", "<w:b/>")))), QString());
            from.view()->selectAll();
            from.view()->copy();
            QTRY_COMPARE(rig.h->items().size(), 1);
        }
        QTextCursor end(keep.document()->story());
        end.movePosition(QTextCursor::End);
        keep.view()->setCursor(end);
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&keep);
        QVERIFY(pane);
        pane->pasteItem(rig.h->items().first().id);
        QTextCursor at(keep.document()->story());
        const int where = keep.document()->story()->toPlainText().indexOf(QStringLiteral("loud"));
        QVERIFY(where >= 0);
        at.setPosition(where + 1);
        QCOMPARE(at.charFormat().fontWeight() >= QFont::DemiBold, true);
    }
};

QTEST_MAIN(HomeTests)
#include "tst_write_home.moc"
