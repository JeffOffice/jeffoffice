// The editor every app puts over a shape that is typed in: its keys, its formats, bullets, copy and paste that keep the look, Undo, the input method, and the spelling
// marks. Each app's own test hosts it over a shape of its own (and runs the same helpers: shapetexttest.h).
#include "app/shapetextedit.h"
#include "text/textengine.h"
#include "core/fonts.h"
#include "../testrunner.h"
#include "shapetexttest.h"

#include <QInputMethodEvent>
#include <QShortcut>
#include <QSignalSpy>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include "wml/htmlguard.h"
#include <QWidget>
#include <QFontDatabase>
#include <QScopeGuard>
#include <QPaintDevice>
#include <QPaintEngine>

using namespace jp;

namespace {

std::unique_ptr<QTextDocument> story(const QString &text = QString())
{
    auto d = std::make_unique<QTextDocument>();
    d->setPlainText(text);
    return d;
}

// A box of two columns whose words fill the first and go on in the second, as the page sets it (the same layout routine, over the same room).
constexpr QRect kColumnFrame(20, 20, 300, 150);

ShapeTextLook columnLook(int columns = 2)
{
    ShapeTextLook look;
    look.insets = QMarginsF(8, 4, 8, 4);
    look.columns = columns;
    look.columnGap = 12;
    look.env = std::make_shared<const LayoutEnv>();
    return look;
}

QString columnWords()
{
    // (Words so long that one, and never two, fits a column's line: the lines break the same way in any typeface.)
    QString text;
    for (int i = 0; i < 6; ++i) text += QStringLiteral("abcdefghijklmn ");
    text += QLatin1Char('\n');
    for (int i = 0; i < 5; ++i) text += QStringLiteral("opqrstuvwxyzab ");
    return text;
}

// The words of the box, in a typeface and size of their own (as a page's words have, so that the page and the editor set the same ones).
std::unique_ptr<QTextDocument> columnStory(const QString &text = columnWords())
{
    std::unique_ptr<QTextDocument> d = story(text);
    QTextCharFormat f;
    f.setFontFamilies({QFontDatabase::systemFont(QFontDatabase::GeneralFont).family()});
    f.setFontPointSize(11);
    f.setFontHintingPreference(QFont::PreferNoHinting);   // (as the page sets them)
    QTextCursor c(d.get());
    c.select(QTextCursor::Document);
    c.mergeCharFormat(f);
    return d;
}

// The page's own lines for the words the editor holds: its layout over the box's room.
QVector<StoryLayout::LineInfo> pageLinesFor(const ShapeTextEdit &e, const ShapeTextLook &look, const QRect &frame)
{
    const double k = 96.0 / 72.0;
    const std::unique_ptr<QTextDocument> words = e.snapshot();
    FrameSpec spec;
    spec.size = QSizeF(frame.width() / k, frame.height() / k);
    spec.insets = QMarginsF(look.insets.left() / k, look.insets.top() / k, look.insets.right() / k, look.insets.bottom() / k);
    spec.columns = look.columns;
    spec.gap = look.columnGap;
    spec.hyphenate = false;
    StoryLayout page;
    page.build(words.get(), {spec}, *look.env);
    return page.lineInfo(0);
}

// A surface that draws nothing and counts the runs of letters it is asked to draw.
struct CountingEngine : QPaintEngine {
    int runs = 0;
    CountingEngine() : QPaintEngine(QPaintEngine::AllFeatures) {}
    bool begin(QPaintDevice *) override { return true; }
    bool end() override { return true; }
    void updateState(const QPaintEngineState &) override {}
    void drawPixmap(const QRectF &, const QPixmap &, const QRectF &) override {}
    void drawPath(const QPainterPath &) override {}
    void drawTextItem(const QPointF &, const QTextItem &) override { ++runs; }
    Type type() const override { return User; }
};

struct CountingSurface : QPaintDevice {
    CountingEngine engine;
    QPaintEngine *paintEngine() const override { return const_cast<CountingEngine *>(&engine); }
    int metric(PaintDeviceMetric m) const override
    {
        switch (m) {
        case PdmWidth: case PdmHeight: case PdmWidthMM: case PdmHeightMM: return 2000;
        case PdmDpiX: case PdmDpiY: case PdmPhysicalDpiX: case PdmPhysicalDpiY: return 96;
        case PdmDevicePixelRatio: return 1;
        case PdmDevicePixelRatioScaled: return int(QPaintDevice::devicePixelRatioFScale());
        case PdmDepth: return 32;
        default: return 0;
        }
    }
};

struct CountLayoutRequests : QObject {
    int n = 0;
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::LayoutRequest) ++n;
        return false;
    }
};

} // namespace

class ShellShapeTextTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void typingAndFormats()
    {
        QWidget host;
        host.resize(400, 300);
        ShapeTextEdit e(&host);
        e.begin(story(), QRect(20, 20, 200, 100), ShapeTextLook());
        jptest::typeAndFormat(&e);
        jptest::verifyEditor(&e);
        QVERIFY(e.changed());
    }

    // The editor over a shape's words sets them where the host's page prints them (the host's insets), with the app's style sheet on as in the app: the sheet's
    // border and padding for text boxes must not set the words further in.
    void theWordsSitAtTheInsetsWithTheAppsStyleSheetOn()
    {
        const QString before = qApp->styleSheet();
        const auto restore = qScopeGuard([&] { qApp->setStyleSheet(before); });
        qApp->setStyleSheet(QStringLiteral("QTextEdit { background: #ffffff; border: 1px solid #cfd3da; border-radius: 6px; padding: 4px 8px; }"));
        QWidget host;
        host.resize(400, 300);
        host.show();
        ShapeTextEdit e(&host);
        ShapeTextLook look;
        e.begin(story(QStringLiteral("Hello world")), QRect(20, 20, 200, 100), look);
        e.show();
        QCOMPARE(e.viewport()->pos(), QPoint(int(look.insets.left()), int(look.insets.top())));
        QCOMPARE(e.cursorRect(QTextCursor(e.document())).left(), 0);
    }

    // The editor's default font carries no style name (a font that has one ignores bold and slant); the regular runs carry it, so that they match the page, and pressing Bold or
    // Italic takes it off the words it is pressed for. The story handed back never names a style.
    void boldAndItalicWorkInAFaceThatIsAStyleOfAFamily()
    {
        struct Faces {
            QStringList names;
            void add(const QString &family, const QList<TestFace> &faces) { overrideFacesForTest(family, faces); names << family; }
            ~Faces() { for (const QString &n : names) overrideFacesForTest(n, {}); }
        } faces;
        faces.add(QStringLiteral("Testa"), {{QStringLiteral("Regular")}, {QStringLiteral("Display")}});                                       // (a) a split name
        faces.add(QStringLiteral("Testi"), {{QStringLiteral("Display")}, {QStringLiteral("Regular")}, {QStringLiteral("Bold"), 700}});   // (b) the "Regular" rule fires
        for (const QString &name : {QStringLiteral("Testa Display"), QStringLiteral("Testi")}) {
            QWidget host;
            host.resize(400, 300);
            host.show();
            ShapeTextEdit e(&host);
            ShapeTextLook look;
            auto env = std::make_shared<LayoutEnv>();
            env->fonts.body = name;
            look.env = env;
            e.begin(story(QStringLiteral("Hello world")), QRect(20, 20, 200, 100), look);
            QVERIFY2(e.document()->defaultFont().styleName().isEmpty(), qPrintable(name));
            const auto runFont = [&] { return e.story()->firstBlock().begin().fragment().charFormat().font().resolve(e.document()->defaultFont()); };
            QVERIFY2(!runFont().styleName().isEmpty(), qPrintable(name));   // (the page's face for the regular words)
            e.selectAll();
            e.setBold(true);
            QVERIFY2(runFont().styleName().isEmpty(), qPrintable(name));
            QVERIFY2(runFont().weight() >= QFont::Bold, qPrintable(name));
            e.setBold(false);
            e.setItalic(true);
            QVERIFY2(runFont().styleName().isEmpty(), qPrintable(name));
            QVERIFY(runFont().italic());
            // what is given back names no style: the words' own formats are as they were but for the bold and slant
            const std::unique_ptr<QTextDocument> out = e.take();
            for (QTextBlock b = out->begin(); b.isValid(); b = b.next())
                for (auto it = b.begin(); !it.atEnd(); ++it) QVERIFY2(!it.fragment().charFormat().hasProperty(QTextFormat::FontStyleName), qPrintable(name));
        }
    }
    // Turning Bold or Italic off puts the page's face back on the words at once (the page draws the face the family lists as a style, not the family's plain one).
    void boldAndItalicOffGiveTheNamedFaceBackAtOnce()
    {
        struct Faces {
            QStringList names;
            void add(const QString &family, const QList<TestFace> &faces) { overrideFacesForTest(family, faces); names << family; }
            ~Faces() { for (const QString &n : names) overrideFacesForTest(n, {}); }
        } faces;
        faces.add(QStringLiteral("Testa"), {{QStringLiteral("Regular")}, {QStringLiteral("Display")}, {QStringLiteral("Display Bold"), 700}, {QStringLiteral("Display Italic"), 400, true},
                                            {QStringLiteral("Display Bold Italic"), 700, true}});
        faces.add(QStringLiteral("Testp"), {{QStringLiteral("Regular")}, {QStringLiteral("Bold"), 700}});
        QWidget host;
        host.resize(400, 300);
        host.show();
        const auto open = [&](ShapeTextEdit &e, const QString &name) {
            ShapeTextLook look;
            auto env = std::make_shared<LayoutEnv>();
            env->fonts.body = name;
            look.env = env;
            e.begin(story(QStringLiteral("Hello world")), QRect(20, 20, 200, 100), look);
            return env;
        };
        const auto runFont = [](ShapeTextEdit &e) { return e.story()->firstBlock().begin().fragment().charFormat().font().resolve(e.document()->defaultFont()); };
        const auto sameAsPage = [&](ShapeTextEdit &e, const LayoutEnv &env) {
            const QFont page = resolveCharFormat(QTextCharFormat(), env).font();
            const QFont mine = runFont(e);
            return mine.family() == page.family() && mine.styleName() == page.styleName() && mine.weight() == page.weight() && mine.italic() == page.italic();
        };
        {   // Bold on, then off
            ShapeTextEdit e(&host);
            const auto env = open(e, QStringLiteral("Testa Display"));
            e.selectAll();
            e.setBold(true);
            QVERIFY(runFont(e).styleName().isEmpty());
            e.setBold(false);
            QCOMPARE(runFont(e).styleName(), QStringLiteral("Display"));
            QVERIFY(sameAsPage(e, *env));
            e.take();
        }
        {   // Italic on, then off
            ShapeTextEdit e(&host);
            const auto env = open(e, QStringLiteral("Testa Display"));
            e.selectAll();
            e.setItalic(true);
            QVERIFY(runFont(e).italic());
            e.setItalic(false);
            QCOMPARE(runFont(e).styleName(), QStringLiteral("Display"));
            QVERIFY(sameAsPage(e, *env));
            e.take();
        }
        {   // Both on, then one off at a time
            ShapeTextEdit e(&host);
            const auto env = open(e, QStringLiteral("Testa Display"));
            e.selectAll();
            e.setBold(true);
            e.setItalic(true);
            QVERIFY(runFont(e).styleName().isEmpty());
            e.setItalic(false);
            QCOMPARE(runFont(e).styleName(), QStringLiteral("Display Bold"));
            e.setItalic(true);
            e.setBold(false);
            QCOMPARE(runFont(e).styleName(), QStringLiteral("Display Italic"));
            e.setItalic(false);
            QCOMPARE(runFont(e).styleName(), QStringLiteral("Display"));
            QVERIFY(sameAsPage(e, *env));
            e.take();
        }
        {   // Undo of Bold on gives the face back
            ShapeTextEdit e(&host);
            const auto env = open(e, QStringLiteral("Testa Display"));
            e.selectAll();
            e.setBold(true);
            e.undo();
            QCOMPARE(runFont(e).styleName(), QStringLiteral("Display"));
            QVERIFY(sameAsPage(e, *env));
            e.setBold(true);
            e.setBold(false);
            e.undo();   // (the off is undone whole: the words are bold with no style, or regular with the page's, never a half-way face)
            QVERIFY2(runFont(e).weight() >= QFont::Bold ? runFont(e).styleName().isEmpty() : runFont(e).styleName() == QStringLiteral("Display"), qPrintable(QString::number(runFont(e).weight()) + runFont(e).styleName()));
            e.take();
        }
        {   // Words typed after Bold off are set as the page sets them
            ShapeTextEdit e(&host);
            const auto env = open(e, QStringLiteral("Testa Display"));
            QTextCursor end(e.story());
            end.movePosition(QTextCursor::End);
            e.setTextCursor(end);
            e.setBold(true);
            e.setBold(false);
            e.insertPlainText(QStringLiteral("!"));
            QTextCursor after(e.story());
            after.movePosition(QTextCursor::End);
            QCOMPARE(e.story()->characterAt(after.position() - 1), QLatin1Char('!'));
            const QTextCharFormat typed = after.charFormat();   // (the format of the letter before the cursor)
            const QFont page = resolveCharFormat(QTextCharFormat(), *env).font();
            const QFont mine = typed.font().resolve(e.document()->defaultFont());
            QCOMPARE(mine.styleName(), page.styleName());
            QCOMPARE(mine.family(), page.family());
            QCOMPARE(mine.weight(), page.weight());
            e.take();
        }
        {   // A plain family is left as it is
            ShapeTextEdit e(&host);
            open(e, QStringLiteral("Testp"));
            e.selectAll();
            QVERIFY(runFont(e).styleName().isEmpty());
            e.setBold(true);
            e.setBold(false);
            QVERIFY(runFont(e).styleName().isEmpty());
            QVERIFY(runFont(e).weight() == QFont::Normal);
            e.take();
        }
    }
    // A run that names a face that is a style of a family is given back under the name it had (never the family), after another run was edited.
    void aRunsFontNameIsGivenBackAsItWasAfterAnEditOfAnotherRun()
    {
        struct Faces {
            ~Faces() { overrideFacesForTest(QStringLiteral("Testa"), {}); }
        } faces;
        overrideFacesForTest(QStringLiteral("Testa"), {{QStringLiteral("Regular")}, {QStringLiteral("Display")}});
        auto d = story(QStringLiteral("named plain"));
        QTextCursor c(d.get());
        c.setPosition(5, QTextCursor::KeepAnchor);
        QTextCharFormat named;
        named.setFontFamilies({QStringLiteral("Testa Display")});
        c.mergeCharFormat(named);
        QWidget host;
        host.resize(400, 300);
        host.show();
        ShapeTextEdit e(&host);
        ShapeTextLook look;
        auto env = std::make_shared<LayoutEnv>();
        env->fonts.body = QStringLiteral("Testa Display");
        look.env = env;
        e.begin(std::move(d), QRect(20, 20, 200, 100), look);
        QTextCursor edit(e.story());
        edit.setPosition(e.story()->characterCount() - 1);
        edit.insertText(QStringLiteral("s"));   // (the words after the named run)
        const std::unique_ptr<QTextDocument> out = e.take();
        const QTextCharFormat first = out->firstBlock().begin().fragment().charFormat();
        QCOMPARE(first.fontFamilies().toStringList(), QStringList{QStringLiteral("Testa Display")});
        QVERIFY(!first.hasProperty(QTextFormat::FontStyleName));
        QVERIFY(out->toPlainText().endsWith(QLatin1Char('s')));
    }

    // A page the parser is not given (nested past the limit) is pasted into the box as its plain text, never parsed.
    void aPastedPageTheParserIsNotGivenIsPastedAsItsText()
    {
        QWidget host;
        host.resize(400, 300);
        ShapeTextEdit e(&host);
        e.begin(story(), QRect(20, 20, 200, 100), ShapeTextLook());
        e.selectAll();
        QString deep;
        for (int i = 0; i < office::wml::kMostHtmlParts + 1; ++i) deep += QStringLiteral("<br>");
        deep += QStringLiteral("page words");
        auto *mime = new QMimeData;
        mime->setHtml(deep);
        mime->setText(QStringLiteral("the plain text"));
        QGuiApplication::clipboard()->setMimeData(mime);
        e.paste();
        QCOMPARE(e.toPlainText(), QStringLiteral("the plain text"));
        e.selectAll();
        auto *fine = new QMimeData;
        fine->setHtml(QStringLiteral("<p>fine <b>page</b></p>"));
        QGuiApplication::clipboard()->setMimeData(fine);
        e.paste();
        QCOMPARE(e.toPlainText().trimmed(), QStringLiteral("fine page"));
    }
    void wordsTurnedAQuarterAreLaidOutOnTheBoxsHeightAndMouseHitsFollowThem()
    {
        QWidget host;
        host.resize(400, 400);
        const QString text = QStringLiteral("Hello big world");
        ShapeTextLook look;
        look.insets = QMarginsF();
        {
            ShapeTextEdit e(&host);
            e.begin(story(text), QRect(0, 0, 100, 200), look);
            QCOMPARE(e.story()->textWidth(), 100.0);
        }
        // Turned clockwise: the line runs down the box, and its start is at the top (the first line at the right edge).
        look.quarterTurns = 1;
        ShapeTextEdit e(&host);
        e.begin(story(text), QRect(0, 0, 100, 200), look);
        QCOMPARE(e.story()->textWidth(), 200.0);
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(98, 2));
        QCOMPARE(e.textCursor().position(), 0);
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(98, 198));
        QCOMPARE(e.textCursor().position(), int(text.size()));
        // A drag from the top down selects from the start; the words are not typed across.
        QTest::mousePress(e.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(98, 2));
        QTest::mouseMove(e.viewport(), QPoint(98, 198));
        QTest::mouseRelease(e.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(98, 198));
        QCOMPARE(e.textCursor().selectedText(), text);
        e.take();
    }

    void wordsTurnedTheOtherWayStartAtTheBottom()
    {
        QWidget host;
        host.resize(400, 400);
        const QString text = QStringLiteral("Hello big world");
        ShapeTextLook look;
        look.insets = QMarginsF();
        look.quarterTurns = 3;
        ShapeTextEdit e(&host);
        e.begin(story(text), QRect(0, 0, 100, 200), look);
        QCOMPARE(e.story()->textWidth(), 200.0);
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(2, 198));
        QCOMPARE(e.textCursor().position(), 0);
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
        QCOMPARE(e.textCursor().position(), int(text.size()));
        e.take();
    }

    void escapeLeavesAndKeeps()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("abc")), QRect(0, 0, 200, 100), ShapeTextLook());
        QSignalSpy done(&e, &ShapeTextEdit::finished);
        QTest::keyClick(&e, Qt::Key_Escape);
        QCOMPARE(done.size(), 1);
        QCOMPARE(done.first().first().toBool(), true);
        auto s = e.take();
        QVERIFY(s);
        QCOMPARE(s->toPlainText(), QStringLiteral("abc"));
    }

    void keysOnASelectedShape()
    {
        QString typed;
        QKeyEvent f2(QEvent::KeyPress, Qt::Key_F2, Qt::NoModifier);
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QKeyEvent ctrlEnter(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
        QKeyEvent letter(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
        QKeyEvent ctrlA(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier, QStringLiteral("\x01"));
        QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCOMPARE(keyOnSelectedShape(&f2, &typed), SelectedShapeKey::Begin);
        QCOMPARE(keyOnSelectedShape(&enter, &typed), SelectedShapeKey::Begin);
        QCOMPARE(keyOnSelectedShape(&ctrlEnter, &typed), SelectedShapeKey::None);
        QCOMPARE(keyOnSelectedShape(&letter, &typed), SelectedShapeKey::BeginTyped);
        QCOMPARE(typed, QStringLiteral("a"));
        QCOMPARE(keyOnSelectedShape(&ctrlA, &typed), SelectedShapeKey::None);
        QCOMPARE(keyOnSelectedShape(&esc, &typed), SelectedShapeKey::None);
    }

    void typedKeyStartsTheEdit()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("old")), QRect(0, 0, 200, 100), ShapeTextLook(), QStringLiteral("x"));
        QCOMPARE(e.toPlainText(), QStringLiteral("oldx"));
        ShapeTextEdit r(&host);
        r.begin(story(QStringLiteral("old")), QRect(0, 0, 200, 100), ShapeTextLook(), QStringLiteral("x"), true);
        QCOMPARE(r.toPlainText(), QStringLiteral("x"));
    }

    void fontSteps()
    {
        QCOMPARE(nextFontSize(11, 1), 12.0);
        QCOMPARE(nextFontSize(11, -1), 10.0);
        QCOMPARE(nextFontSize(12, 1), 14.0);
        QCOMPARE(nextFontSize(6, -1), 5.0);
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("abc")), QRect(0, 0, 200, 100), ShapeTextLook());
        e.selectAll();
        QTest::keyClick(&e, Qt::Key_BracketRight, Qt::ControlModifier);
        QCOMPARE(e.story()->firstBlock().begin().fragment().charFormat().fontPointSize(), 12.0);
        QTest::keyClick(&e, Qt::Key_BracketLeft, Qt::ControlModifier);
        QCOMPARE(e.story()->firstBlock().begin().fragment().charFormat().fontPointSize(), 11.0);
    }

    void alignmentKeys()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("abc")), QRect(0, 0, 200, 100), ShapeTextLook());
        const std::pair<Qt::Key, Qt::Alignment> keys[] = {{Qt::Key_E, Qt::AlignHCenter}, {Qt::Key_R, Qt::AlignRight}, {Qt::Key_J, Qt::AlignJustify}, {Qt::Key_L, Qt::AlignLeft}};
        for (const auto &k : keys) {
            QTest::keyClick(&e, k.first, Qt::ControlModifier);
            QCOMPARE(e.story()->firstBlock().blockFormat().alignment() & Qt::AlignHorizontal_Mask, k.second);
        }
    }

    void theKeysOfTheWordsBeatTheWindowsShortcuts()
    {
        QWidget host;
        host.show();
        int fired = 0;
        QList<QShortcut *> shortcuts;
        for (const QKeySequence &k : {QKeySequence(Qt::CTRL | Qt::Key_E), QKeySequence(Qt::CTRL | Qt::Key_L), QKeySequence(Qt::CTRL | Qt::Key_R), QKeySequence(Qt::CTRL | Qt::Key_J), QKeySequence(Qt::Key_Escape)}) {
            auto *sc = new QShortcut(k, &host);
            connect(sc, &QShortcut::activated, this, [&fired] { ++fired; });
            shortcuts << sc;
        }
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("abc")), QRect(0, 0, 200, 100), ShapeTextLook());
        QSignalSpy done(&e, &ShapeTextEdit::finished);
        QTest::keyClick(&e, Qt::Key_E, Qt::ControlModifier);
        QCOMPARE(e.story()->firstBlock().blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
        QTest::keyClick(&e, Qt::Key_R, Qt::ControlModifier);
        QTest::keyClick(&e, Qt::Key_L, Qt::ControlModifier);
        QTest::keyClick(&e, Qt::Key_J, Qt::ControlModifier);
        QTest::keyClick(&e, Qt::Key_Escape);
        QCOMPARE(fired, 0);
        QCOMPARE(done.size(), 1);
    }

    void bullets()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("one")), QRect(0, 0, 200, 100), ShapeTextLook());
        QVERIFY(!e.hasBullets());
        e.setBullets(true);
        QVERIFY(e.hasBullets());
        QVERIFY(e.story()->firstBlock().textList());
        QTest::keyClick(&e, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClick(&e, Qt::Key_Return);
        QTest::keyClicks(&e, QStringLiteral("two"));
        QCOMPARE(e.story()->blockCount(), 2);
        QVERIFY(e.story()->lastBlock().textList());
        e.setBullets(false);
        QVERIFY(!e.story()->lastBlock().textList());
    }

    void copyAndPasteKeepTheLook()
    {
        QWidget host;
        ShapeTextEdit a(&host), b(&host);
        a.begin(story(), QRect(0, 0, 200, 100), ShapeTextLook());
        jptest::typeAndFormat(&a);
        a.selectAll();
        a.copy();
        b.begin(story(), QRect(0, 0, 200, 100), ShapeTextLook());
        b.paste();
        jptest::verifyEditor(&b);
        // plain text, too
        QApplication::clipboard()->setText(QStringLiteral("plain"));
        b.selectAll();
        b.paste();
        QCOMPARE(b.toPlainText(), QStringLiteral("plain"));
    }

    void cutRemovesTheWords()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("abc def")), QRect(0, 0, 200, 100), ShapeTextLook());
        e.selectAll();
        e.cut();
        QCOMPARE(e.toPlainText(), QString());
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("abc def"));
    }

    void undoInTheEditor()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(), QRect(0, 0, 200, 100), ShapeTextLook());
        QTest::keyClicks(&e, QStringLiteral("typed"));
        jptest::pressStandard(&e, QKeySequence::Undo);
        QCOMPARE(e.toPlainText(), QString());
        jptest::pressStandard(&e, QKeySequence::Redo);
        QCOMPARE(e.toPlainText(), QStringLiteral("typed"));
    }

    void inputMethodCommit()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(story(), QRect(0, 0, 200, 100), ShapeTextLook());
        QInputMethodEvent ev;
        ev.setCommitString(QStringLiteral("日本"));
        QApplication::sendEvent(&e, &ev);
        QCOMPARE(e.toPlainText(), QStringLiteral("日本"));
    }

    void spellingMarks()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.setSpellCheck([](QTextDocument *d) {
            QVector<QPair<int, int>> out;
            const QString p = d->toPlainText();
            qsizetype from = 0;
            for (qsizetype at; (at = p.indexOf(QStringLiteral("teh"), from)) >= 0; from = at + 3) out << qMakePair(int(at), int(at) + 3);
            return out;
        });
        e.begin(story(QStringLiteral("teh cat")), QRect(0, 0, 200, 100), ShapeTextLook());
        QCOMPARE(e.spellMarks(), 1);
        QTest::keyClick(&e, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClicks(&e, QStringLiteral(" teh"));
        QCOMPARE(e.spellMarks(), 2);
    }

    void anchoringMovesTheWords()
    {
        QWidget host;
        ShapeTextLook look;
        ShapeTextEdit top(&host), mid(&host), bottom(&host);
        look.anchor = Qt::AlignTop;
        top.begin(story(QStringLiteral("abc")), QRect(0, 0, 200, 200), look);
        look.anchor = Qt::AlignVCenter;
        mid.begin(story(QStringLiteral("abc")), QRect(0, 0, 200, 200), look);
        look.anchor = Qt::AlignBottom;
        bottom.begin(story(QStringLiteral("abc")), QRect(0, 0, 200, 200), look);
        auto at = [](ShapeTextEdit &e) { return e.viewport()->mapTo(&e, e.cursorRect().topLeft()).y(); };
        const int t = at(top), m = at(mid), b = at(bottom);
        QVERIFY(t < m);
        QVERIFY(m < b);
    }

    void zoomShowsLargerAndTheStoryKeepsItsPoints()
    {
        QWidget host;
        auto d = story(QStringLiteral("abc"));
        QTextCursor c(d.get());
        c.select(QTextCursor::Document);
        QTextCharFormat f;
        f.setFontPointSize(10);
        c.mergeCharFormat(f);
        ShapeTextLook look;
        look.zoom = 2;
        ShapeTextEdit e(&host);
        e.begin(std::move(d), QRect(0, 0, 200, 100), look);
        QCOMPARE(e.story()->firstBlock().begin().fragment().charFormat().fontPointSize(), 20.0);
        QCOMPARE(e.fontSizePt(), 10.0);
        e.setFontSizePt(14);
        QCOMPARE(e.story()->firstBlock().begin().fragment().charFormat().fontPointSize() > 0, true);
        auto back = e.take();
        QCOMPARE(back->firstBlock().begin().fragment().charFormat().fontPointSize(), 10.0);
    }

    // Typing into an empty paragraph whose end mark says 24 points, at 200% and 133%: it reads back as 24 points, the paragraph's mark too, and a size the story had keeps its exact digits.
    void anEmptyParagraphAndEverySizeComeBackExactlyFromAZoom()
    {
        for (double zoom : {2.0, 1.33, 1.37, 0.7}) {
            QWidget host;
            auto d = story();
            QTextCursor c(d.get());
            QTextCharFormat f;
            f.setFontPointSize(24);
            c.setBlockCharFormat(f);
            ShapeTextLook look;
            look.zoom = zoom;
            ShapeTextEdit e(&host);
            e.begin(std::move(d), QRect(0, 0, 300, 200), look);
            QCOMPARE(e.fontSizePt(), 24.0);
            QTest::keyClicks(&e, QStringLiteral("x"));
            auto back = e.take();
            QCOMPARE(back->firstBlock().begin().fragment().charFormat().fontPointSize(), 24.0);
            QCOMPARE(back->firstBlock().charFormat().fontPointSize(), 24.0);
        }
        QWidget host;
        auto d = story(QStringLiteral("abc"));
        QTextCursor c(d.get());
        c.select(QTextCursor::Document);
        QTextCharFormat f;
        f.setFontPointSize(10.35);
        c.mergeCharFormat(f);
        ShapeTextLook look;
        look.zoom = 1.37;
        ShapeTextEdit e(&host);
        e.begin(std::move(d), QRect(0, 0, 300, 200), look);
        auto back = e.take();
        QCOMPARE(back->firstBlock().begin().fragment().charFormat().fontPointSize(), 10.35);
    }

    // The editor sets and draws the words in the box's columns, line for line as the page does: the same lines, in the same places. (This compares drawn positions of text.)
    void theEditorLaysOutTheBoxsColumnsAsThePageDoes()
    {
        QWidget host;
        host.resize(400, 300);
        const ShapeTextLook look = columnLook();
        ShapeTextEdit e(&host);
        e.begin(columnStory(), kColumnFrame, look);
        QCOMPARE(e.columnsInUse(), 2);
        const QVector<ShapeTextEdit::DrawnLine> mine = e.drawnLines();
        const QVector<StoryLayout::LineInfo> page = pageLinesFor(e, look, kColumnFrame);
        QVERIFY(page.size() > 6);
        QCOMPARE(mine.size(), page.size());
        const double k = 96.0 / 72.0;
        bool second = false;
        for (int i = 0; i < page.size(); ++i) {
            QCOMPARE(mine[i].docPos, page[i].docPos);
            QVERIFY2(std::abs(mine[i].origin.x() - page[i].rect.x() * k) < 1.0, qPrintable(QStringLiteral("line %1 across: %2 vs %3").arg(i).arg(mine[i].origin.x()).arg(page[i].rect.x() * k)));
            // (a line is on a whole pixel, as Qt puts it, and the page's baseline is not: a pixel and a half is the most they are apart)
            QVERIFY2(std::abs(mine[i].origin.y() - page[i].baseline * k) < 1.5, qPrintable(QStringLiteral("line %1 down: %2 vs %3").arg(i).arg(mine[i].origin.y()).arg(page[i].baseline * k)));
            second |= mine[i].column == 1;
        }
        QVERIFY(second);
        // A letter typed goes on in the same lines as the page's (the columns follow the words as they are typed).
        e.moveCursor(QTextCursor::End);
        QTest::keyClicks(&e, QStringLiteral(" Some more."));
        const QVector<ShapeTextEdit::DrawnLine> typed = e.drawnLines();
        const QVector<StoryLayout::LineInfo> pageTyped = pageLinesFor(e, look, kColumnFrame);
        QCOMPARE(typed.size(), pageTyped.size());
        for (int i = 0; i < pageTyped.size(); ++i) {
            QCOMPARE(typed[i].docPos, pageTyped[i].docPos);
            QVERIFY(std::abs(typed[i].origin.y() - pageTyped[i].baseline * k) < 1.5);
        }
        e.take();
    }

    // Many columns in a room that does not divide into them: each column's left edge is where the page has it (the columns are not whole pixels, and a pitch cut to one drifts by
    // nearly a pixel for each column across). (This compares drawn positions of text.)
    void theColumnsOfAWideBoxAreWhereThePageHasThem()
    {
        QWidget host;
        host.resize(1000, 200);
        const QRect frame(10, 10, 934, 60);   // (a room of 918 pixels: 8 columns of 100.75 and 7 gaps of 16)
        const ShapeTextLook look = columnLook(8);
        const double k = 96.0 / 72.0;
        const double pitch = (918 - look.columnGap * k * 7) / 8 + look.columnGap * k;
        ShapeTextEdit e(&host);
        // (Words are added until the page has lines in the eighth column.)
        for (int words = 8; words < 120; words += 4) {
            QString text;
            for (int i = 0; i < words; ++i) text += QStringLiteral("abcdefghij ");
            e.begin(columnStory(text), frame, look);
            const QVector<StoryLayout::LineInfo> page = pageLinesFor(e, look, frame);
            if (page.isEmpty() || page.last().rect.x() * k < pitch * 6.5) {
                e.take();
                continue;
            }
            QCOMPARE(e.columnsInUse(), 8);
            const QVector<ShapeTextEdit::DrawnLine> mine = e.drawnLines();
            QCOMPARE(mine.size(), page.size());
            int widest = 0;
            for (int i = 0; i < page.size(); ++i) {
                QCOMPARE(mine[i].docPos, page[i].docPos);
                QVERIFY2(std::abs(mine[i].origin.x() - page[i].rect.x() * k) <= 1.0, qPrintable(QStringLiteral("line %1 (column %2) across: %3 vs %4").arg(i).arg(mine[i].column).arg(mine[i].origin.x()).arg(page[i].rect.x() * k)));
                widest = std::max(widest, mine[i].column);
            }
            QCOMPARE(widest, 7);
            e.take();
            return;
        }
        QFAIL("the page never set words in the eighth column");
    }

    // A repaint draws each line of the words once, not the whole story once for each column.
    void aRepaintDrawsEachLineOnceNotOncePerColumn()
    {
        QWidget host;
        host.resize(1000, 200);
        const QRect frame(10, 10, 934, 60);
        const ShapeTextLook look = columnLook(8);
        ShapeTextEdit e(&host);
        QString text;
        for (int i = 0; i < 40; ++i) text += QStringLiteral("abcdefghij ");
        e.begin(columnStory(text), frame, look);
        QVERIFY(e.columnsInUse() > 4);
        const int lines = e.drawnLines().size();
        CountingSurface surface;
        e.viewport()->render(&surface);
        QVERIFY(surface.engine.runs > 0);
        QVERIFY2(surface.engine.runs <= lines * 2, qPrintable(QStringLiteral("%1 runs drawn for %2 lines").arg(surface.engine.runs).arg(lines)));
        e.take();
    }

    // A story too long to lay out in columns on every key is set across the whole width instead: in one column, and with every word kept.
    void aStoryPastTheLimitIsSetInOneColumnWithAllItsWords()
    {
        QWidget host;
        host.resize(1000, 400);
        const QRect frame(10, 10, 600, 300);
        const ShapeTextLook look = columnLook(3);
        QString text;
        while (text.size() < 30000) text += QStringLiteral("abc defgh ij klmnop qrs tuvwxyz ");
        ShapeTextEdit e(&host);
        e.begin(columnStory(text), frame, look);
        QCOMPARE(e.columnsInUse(), 1);
        QCOMPARE(e.snapshot()->toPlainText(), text);
        e.take();
        // (A short one, in the same box, is in its columns.)
        e.begin(columnStory(text.left(3000)), frame, look);
        QCOMPARE(e.columnsInUse(), 3);
        e.take();
    }

    // The editor keeps the count of columns and the space between them within the room, whatever its caller gives: no column of no width, and no words lost.
    void theColumnsAndTheirSpaceAreKeptWithinBounds()
    {
        QWidget host;
        host.resize(1000, 400);
        const QRect frame(10, 10, 300, 100);
        const QString text = columnWords();
        const double gaps[] = {1000.0, -5.0, 12.0, 12.0};
        const int counts[] = {2, 2, 0, 1000};
        for (int i = 0; i < 4; ++i) {
            ShapeTextLook look = columnLook(counts[i]);
            look.columnGap = gaps[i];
            ShapeTextEdit e(&host);
            e.begin(columnStory(text), frame, look);
            QVERIFY(e.columnsInUse() >= 1 && e.columnsInUse() <= 16);
            QCOMPARE(e.snapshot()->toPlainText(), text);
            const QVector<ShapeTextEdit::DrawnLine> lines = e.drawnLines();
            QVERIFY(!lines.isEmpty());
            for (const ShapeTextEdit::DrawnLine &d : lines) {
                QVERIFY(d.column >= 0 && d.column < 16);
                QVERIFY(std::isfinite(d.origin.x()) && std::isfinite(d.origin.y()));
                QVERIFY(d.origin.x() >= 0 && d.origin.x() < frame.width());
            }
            e.take();
        }
    }

    // Ordinary words (several to a line): the editor breaks its lines where the page does, in a box of one column and in one of two. Each column's room holds three and a half
    // words, so that no line is a near thing, and the insets are wide: the room is much narrower than the box.
    void ordinaryWordsBreakWhereThePageBreaks_data()
    {
        QTest::addColumn<int>("columns");
        QTest::newRow("one column") << 1;
        QTest::newRow("two columns") << 2;
    }

    void ordinaryWordsBreakWhereThePageBreaks()
    {
        QFETCH(int, columns);
        QString text;
        for (int i = 0; i < 24; ++i) text += QStringLiteral("Mark ");
        std::unique_ptr<QTextDocument> d = columnStory(text);
        const double word = QFontMetricsF(d->begin().begin().fragment().charFormat().font()).horizontalAdvance(QStringLiteral("Mark "));
        ShapeTextLook look = columnLook(columns);
        look.insets = QMarginsF(24, 4, 24, 4);
        const double k = 96.0 / 72.0;
        const int room = int(3.5 * word);
        const QRect frame(10, 10, room * columns + int(look.columnGap * k) * (columns - 1) + 48, columns == 1 ? 220 : 100);
        QWidget host;
        host.resize(frame.width() + 40, 300);
        ShapeTextEdit e(&host);
        e.begin(std::move(d), frame, look);
        e.show();
        QVector<int> mine, page;
        const QVector<ShapeTextEdit::DrawnLine> drawn = e.drawnLines();
        const QVector<StoryLayout::LineInfo> pageLines = pageLinesFor(e, look, frame);
        for (const ShapeTextEdit::DrawnLine &l : drawn) mine << l.docPos;
        for (const StoryLayout::LineInfo &l : pageLines) page << l.docPos;
        QVERIFY(page.size() >= 5);
        QCOMPARE(mine, page);
        QCOMPARE(page[1] - page[0], 15);   // (three words to a line)
        QCOMPARE(e.columnsInUse(), columns);
        for (int i = 0; columns > 1 && i < page.size() && i < drawn.size(); ++i) {   // (a box of one column is not drawn through the frame's axes)
            QVERIFY2(std::abs(drawn[i].origin.x() - pageLines[i].rect.x() * k) < 1.0, qPrintable(QStringLiteral("line %1 across: %2 vs %3").arg(i).arg(drawn[i].origin.x()).arg(pageLines[i].rect.x() * k)));
            QVERIFY2(std::abs(drawn[i].origin.y() - pageLines[i].baseline * k) < 1.5, qPrintable(QStringLiteral("line %1 down: %2 vs %3").arg(i).arg(drawn[i].origin.y()).arg(pageLines[i].baseline * k)));
        }
        e.take();
    }

    // A box of one column is laid out as before, whatever the columns say once they are one.
    void aBoxOfOneColumnIsNotSetInColumns()
    {
        QWidget host;
        ShapeTextEdit e(&host);
        e.begin(columnStory(), kColumnFrame, columnLook(1));
        QCOMPARE(e.columnsInUse(), 1);
        e.take();
    }

    // Down from the last line of the first column goes to the first line of the next; Up comes back; Home and End are of the line.
    void theCaretMovesFromOneColumnToTheNext()
    {
        QWidget host;
        host.resize(400, 300);
        ShapeTextEdit e(&host);
        e.begin(columnStory(), kColumnFrame, columnLook());
        e.show();
        const QVector<ShapeTextEdit::DrawnLine> lines = e.drawnLines();
        int lastOfFirst = -1, firstOfSecond = -1;
        for (int i = 0; i < lines.size(); ++i) {
            if (lines[i].column == 0) lastOfFirst = i;
            else if (firstOfSecond < 0) firstOfSecond = i;
        }
        QVERIFY(lastOfFirst > 0 && firstOfSecond == lastOfFirst + 1);
        QTextCursor c = e.textCursor();
        c.setPosition(lines[lastOfFirst].docPos + 2);
        e.setTextCursor(c);
        QTest::keyClick(&e, Qt::Key_Down);
        QVERIFY(e.textCursor().position() >= lines[firstOfSecond].docPos);
        QVERIFY(firstOfSecond + 1 >= lines.size() || e.textCursor().position() < lines[firstOfSecond + 1].docPos);
        QTest::keyClick(&e, Qt::Key_Home);
        QCOMPARE(e.textCursor().position(), lines[firstOfSecond].docPos);
        QTest::keyClick(&e, Qt::Key_End);
        QVERIFY(e.textCursor().position() > lines[firstOfSecond].docPos);
        QTest::keyClick(&e, Qt::Key_Home);
        QTest::keyClick(&e, Qt::Key_Up);
        QVERIFY(e.textCursor().position() >= lines[lastOfFirst].docPos && e.textCursor().position() < lines[firstOfSecond].docPos);
        e.take();
    }

    // A click in the second column puts the caret in the words drawn there, and a drag from the first column to the second selects across.
    void aClickInTheSecondColumnAndASelectionAcrossBothColumns()
    {
        QWidget host;
        host.resize(400, 300);
        ShapeTextEdit e(&host);
        const ShapeTextLook look = columnLook();
        e.begin(columnStory(), kColumnFrame, look);
        e.show();
        const QVector<ShapeTextEdit::DrawnLine> lines = e.drawnLines();
        int firstOfSecond = -1;
        for (int i = 0; i < lines.size() && firstOfSecond < 0; ++i)
            if (lines[i].column == 1) firstOfSecond = i;
        QVERIFY(firstOfSecond > 0);
        const QFontMetricsF fm(e.document()->defaultFont());
        // (a third of the way into the letter that the position is before)
        auto inside = [&](const ShapeTextEdit::DrawnLine &line) {
            return (line.origin + QPointF(fm.horizontalAdvance(e.toPlainText().at(line.docPos)) / 3, -fm.ascent() / 2)).toPoint();
        };
        const QPoint into = inside(lines[firstOfSecond + 1]);
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::NoModifier, into);
        QCOMPARE(e.textCursor().position(), lines[firstOfSecond + 1].docPos);
        // A drag from a word of the first column to one of the second.
        const QPoint from = inside(lines[1]);
        QTest::mousePress(e.viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(e.viewport(), into);
        QTest::mouseRelease(e.viewport(), Qt::LeftButton, Qt::NoModifier, into);
        QCOMPARE(e.textCursor().selectionStart(), lines[1].docPos);
        QCOMPARE(e.textCursor().selectionEnd(), lines[firstOfSecond + 1].docPos);
        // The selection is drawn in both columns: highlight color at the line of each.
        const QImage shot = e.viewport()->grab().toImage();
        const QColor mark = e.palette().color(QPalette::Highlight);
        auto marked = [&](const QPointF &origin) {
            for (int y = int(origin.y()) - 8; y < int(origin.y()); ++y)
                for (int x = int(origin.x()); x < int(origin.x()) + 20; ++x)
                    if (QColor(shot.pixel(x, y)).rgb() == mark.rgb()) return true;
            return false;
        };
        QVERIFY(marked(lines[2].origin));
        QVERIFY(marked(lines[firstOfSecond].origin));
        e.take();
    }

    // An editor at rest asks for no layout, over and over.
    void anEditorAtRestAsksForNoLayout()
    {
        QWidget host;
        host.resize(400, 300);
        ShapeTextEdit e(&host);
        e.begin(columnStory(), kColumnFrame, columnLook());
        e.show();
        QTest::keyClicks(&e, QStringLiteral("x"));
        CountLayoutRequests count;
        e.installEventFilter(&count);
        e.viewport()->installEventFilter(&count);
        QTest::qWait(200);
        QCOMPARE(count.n, 0);
        e.take();
    }

    void noWrapKeepsOneLine()
    {
        QWidget host;
        ShapeTextLook look;
        look.wrap = false;
        ShapeTextEdit e(&host);
        e.begin(story(QStringLiteral("a very long line that would wrap in a narrow frame")), QRect(0, 0, 60, 100), look);
        QCOMPARE(e.lineWrapMode(), QTextEdit::NoWrap);
        ShapeTextEdit w(&host);
        w.begin(story(QStringLiteral("x")), QRect(0, 0, 60, 100), ShapeTextLook());
        QVERIFY(w.lineWrapMode() != QTextEdit::NoWrap);   // (a box that wraps: at the room's width, which the editor is told)
    }
};

JP_TEST_CLASS(ShellShapeTextTests)
#include "tst_shell_shapetext.moc"
