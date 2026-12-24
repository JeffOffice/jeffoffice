// A click on a bullet or number in a slide's text picks the bullets or numbers of that level (JeffDeck): the look commands change them alone, every other command and key lets go first,
// and what was changed is kept through Save and Open in both formats.
#include "../cmdsearchcheck.h"
#include "../isolatesettings.h"
#include "deckhelpers.h"
#include "io/odpexport.h"
#include "io/presentationfile.h"

#include "app/icons.h"
#include "app/listdialogs.h"
#include "app/listmenus.h"
#include "app/theme.h"
#include "text/textengine.h"
#include "text/textprops.h"

#include <QBuffer>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QKeyEvent>
#include <QMenu>
#include <QSignalSpy>
#include <QToolButton>
#include <QWidgetAction>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextList>

using namespace jp;

namespace {

// A slide whose body has bulleted and numbered lists with plain lines between them, some nested (the one fill the notes' tests use).
std::unique_ptr<Document> slideWithLists()
{
    auto d = deck::newPresentation();
    deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
    QTextDocument *story = deckhelp::bodyOfSlide(*d, 0);
    deckhelp::fillMixedListNote(story);
    // (The words say their size: a file that keeps a bullet's size as a share of the words' needs it.)
    QTextCursor all(story);
    all.select(QTextCursor::Document);
    QTextCharFormat sized;
    sized.setFontPointSize(20);
    all.mergeCharFormat(sized);
    return d;
}

TextItem *bodyOf(Editor *ed)
{
    for (const ItemPtr &it : ed->doc()->pages[0]->items)
        if (it->type() == ItemType::Text && deckhelp::bodyOfSlide(*ed->doc(), 0) == ed->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId)) return static_cast<TextItem *>(it.get());
    return nullptr;
}

QTextBlock blockWith(QTextDocument *story, const QString &text)
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        if (b.text() == text) return b;
    return QTextBlock();
}

// A real click on the bullet or number of the paragraph that starts with `text`.
void clickMarkerOf(DeckWindow &w, const QString &text)
{
    Editor *ed = w.editor();
    TextItem *body = bodyOf(ed);
    QTextDocument *story = ed->doc()->storyDoc(body->storyId);
    const int start = blockWith(story, text).position();
    QRectF box;
    for (const auto &m : w.canvas()->numberBoxes(body->id))
        if (m.first == start) box = m.second;
    QVERIFY2(!box.isNull(), "the paragraph has no marker to click");
    QTest::qWait(QApplication::doubleClickInterval() + 50);
    QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, w.canvas()->pageToView(box.center()).toPoint());
}

void open(DeckWindow &w)
{
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    w.editor()->setDocument(slideWithLists());
    QApplication::processEvents();
}

QTextListFormat listOf(QTextDocument *story, const QString &text) { return blockWith(story, text).textList()->format(); }

QString shotDir()
{
    const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
    if (!dir.isEmpty()) QDir().mkpath(dir);
    return dir;
}

QByteArray dotPng(const QColor &color, int side = 8)
{
    QImage dot(side, side, QImage::Format_ARGB32);
    dot.fill(color);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    dot.save(&buffer, "PNG");
    return png;
}

// Define New Bullet, from the menu under the Bullets button (the ribbon's own), answered as a person does: Picture..., the file, then OK or Cancel. What the Picture button said
// once the file was chosen goes to `buttonSaid`. False when the menu has no such entry.
bool defineBulletFromFile(DeckWindow &w, const QString &file, QString *buttonSaid, bool accept = true)
{
    QAction *define = nullptr;
    QToolButton *split = nullptr;
    for (QToolButton *b : w.findChildren<QToolButton *>())
        if (b->defaultAction() && b->defaultAction()->objectName() == QLatin1String("para.bullets") && b->menu()) split = b;
    if (!split) return false;
    Q_EMIT split->menu()->aboutToShow();
    for (QAction *a : split->menu()->actions())
        if (a->text() == QCoreApplication::translate("jp::ListMenus", "Define New Bullet…")) define = a;
    if (!define) return false;
    // 0: the box is not yet answered; 1: Picture... is clicked; 2: the file box is answered.
    int step = 0, beats = 0;
    QTimer poll;
    poll.setInterval(20);
    QObject::connect(&poll, &QTimer::timeout, [&] {
        QWidget *top = QApplication::activeModalWidget();
        if (auto *chooser = qobject_cast<QFileDialog *>(top)) {
            if (auto *typed = chooser->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"))) typed->setText(file);
            step = 2;
            QMetaObject::invokeMethod(chooser, "accept");
        } else if (auto *box = qobject_cast<QDialog *>(top); box && box->objectName() == QLatin1String("defineBulletDialog")) {
            auto *picture = box->findChild<QPushButton *>(QStringLiteral("bulletPicture"));
            if (!picture || !picture->isVisibleTo(box)) {   // (the box offers no Picture)
                box->reject();
            } else if (step == 0) {
                step = 1;
                QMetaObject::invokeMethod(picture, "click", Qt::QueuedConnection);   // (it opens the file box, which the next beats answer: a timer does not fire while its own beat is open)
            } else if (step == 2 || ++beats > 250) {
                if (buttonSaid) *buttonSaid = picture->text();
                if (accept) box->accept();
                else box->reject();
            }
        }
    });
    poll.start();
    define->trigger();
    poll.stop();
    return step == 2;
}

// Catches the box's message about a refused bullet picture, so that none is left open on the screen.
struct BulletNotices {
    QStringList told;
    BulletNotices() { setBulletPictureNoticeStandIn([this](const QString &, const QString &words) { told << words; }); }
    ~BulletNotices() { setBulletPictureNoticeStandIn({}); }
};

QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size()) return QString();
    return path;
}

// Whether every paragraph of the story has `png` for its bullet.
bool allPictureBullets(QTextDocument *story, const QByteArray &png)
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        if (!b.textList() || b.textList()->format().property(tp::BulletPicture).toByteArray() != png) return false;
    return true;
}

bool anyPictureBullet(QTextDocument *story)
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        if (b.textList() && !b.textList()->format().property(tp::BulletPicture).toByteArray().isEmpty()) return true;
    return false;
}

} // namespace

class DeckNumClickTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    void aClickOnABulletPicksTheBulletsOfThatLevelAndTheLookCommandsChangeThemAlone()
    {
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        QTextDocument *story = ed->doc()->storyDoc(bodyOf(ed)->storyId);
        const QString wordsBefore = story->toPlainText();
        const double wordSize = blockWith(story, QStringLiteral("first point")).begin().fragment().charFormat().fontPointSize();
        clickMarkerOf(w, QStringLiteral("first point"));
        QVERIFY(ed->numbersPicked());
        QCOMPARE(ed->numberPick().level, 0);
        // (every bullet and number of the first level of the box)
        QCOMPARE(ed->numberedParagraphs().size(), 8);
        QVERIFY(!w.canvas()->accessibleDescription().isEmpty());
        QCOMPARE(w.canvas()->accessibleDescription(), Editor::numbersPickedNotice());

        auto steps = [&] { return ed->undoStack()->count(); };
        int before = steps();
        ed->setFontSize(30);
        QCOMPARE(steps(), before + 1);
        QVERIFY(ed->numbersPicked());
        QCOMPARE(listOf(story, QStringLiteral("first point")).property(tp::BulletSize).toDouble(), 30.0);
        QCOMPARE(listOf(story, QStringLiteral("beta")).property(tp::BulletSize).toDouble(), 30.0);
        QVERIFY(!listOf(story, QStringLiteral("a nested point")).hasProperty(tp::BulletSize));   // (the next level is another)
        QCOMPARE(ed->currentCharFormat().fontPointSize(), 30.0);   // (the Size box shows the numbers')
        ed->setFontFamily(QStringLiteral("Cousine"));
        QCOMPARE(steps(), before + 2);
        QCOMPARE(listOf(story, QStringLiteral("second point")).stringProperty(tp::BulletFont), QStringLiteral("Cousine"));
        QCOMPARE(ed->currentCharFormat().fontFamilies().toStringList().value(0), QStringLiteral("Cousine"));   // (and the Font box)
        ed->setTextColor(ColorRef::rgb(QColor(200, 0, 0)));
        QCOMPARE(steps(), before + 3);
        QVERIFY(!listOf(story, QStringLiteral("alpha")).stringProperty(tp::BulletColor).isEmpty());
        ed->growFont(1);
        QCOMPARE(steps(), before + 4);
        QVERIFY(listOf(story, QStringLiteral("alpha")).property(tp::BulletSize).toDouble() > 30.0);
        // The words are as they were.
        QCOMPARE(story->toPlainText(), wordsBefore);
        QCOMPARE(blockWith(story, QStringLiteral("first point")).begin().fragment().charFormat().fontPointSize(), wordSize);
        QVERIFY(ed->numbersPicked());
        // Clear Formatting takes the numbers' own look away and leaves the words.
        ed->clearFormatting();
        QCOMPARE(steps(), before + 5);
        QVERIFY(!listOf(story, QStringLiteral("first point")).hasProperty(tp::BulletSize));
        QVERIFY(!listOf(story, QStringLiteral("first point")).hasProperty(tp::BulletFont));
        QVERIFY(!listOf(story, QStringLiteral("first point")).hasProperty(tp::BulletColor));
        QCOMPARE(story->toPlainText(), wordsBefore);
        // Undo goes back one step and lets the numbers go.
        ed->undo();
        QVERIFY(!ed->numbersPicked());
        QVERIFY(listOf(deckhelp::bodyOfSlide(*ed->doc(), 0), QStringLiteral("first point")).hasProperty(tp::BulletSize));
        ed->redo();
        QVERIFY(!listOf(deckhelp::bodyOfSlide(*ed->doc(), 0), QStringLiteral("first point")).hasProperty(tp::BulletSize));
    }

    void escapeAClickElsewhereAndAnyKeyLetGoOfTheNumbers()
    {
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        QWidget *canvas = w.canvas();
        clickMarkerOf(w, QStringLiteral("alpha"));
        QVERIFY(ed->numbersPicked());
        QTest::keyClick(canvas, Qt::Key_Escape);
        QVERIFY(!ed->numbersPicked());
        QVERIFY(ed->isEditingText());
        // An arrow key lets go and moves the caret as it always does.
        clickMarkerOf(w, QStringLiteral("alpha"));
        QVERIFY(ed->numbersPicked());
        const int at = ed->cursor().position();
        QTest::keyClick(canvas, Qt::Key_Right);
        QVERIFY(!ed->numbersPicked());
        QCOMPARE(ed->cursor().position(), at + 1);
        // A letter lets go and is typed.
        clickMarkerOf(w, QStringLiteral("alpha"));
        QVERIFY(ed->numbersPicked());
        QTest::keyClick(canvas, Qt::Key_Q, Qt::NoModifier);
        QVERIFY(!ed->numbersPicked());
        QVERIFY(blockWith(ed->doc()->storyDoc(bodyOf(ed)->storyId), QStringLiteral("qalpha")).isValid());
        // A click in the words lets go too.
        clickMarkerOf(w, QStringLiteral("beta"));
        QVERIFY(ed->numbersPicked());
        const QRectF line = w.canvas()->numberBoxes(bodyOf(ed)->id).first().second;
        QTest::qWait(QApplication::doubleClickInterval() + 50);
        QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, w.canvas()->pageToView(QPointF(line.right() + 60, line.center().y())).toPoint());
        QVERIFY(!ed->numbersPicked());
    }

    void theKeyboardPicksTheNumbersOfTheItemTheCaretIsIn()
    {
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        QTextDocument *story = ed->doc()->storyDoc(bodyOf(ed)->storyId);
        ed->beginTextEdit(bodyOf(ed)->id, blockWith(story, QStringLiteral("beta")).position() + 2);
        QVERIFY(!ed->numbersPicked());
        QAction *pick = w.act(QStringLiteral("list.selectNumbers"));
        QVERIFY(pick);
        QCOMPARE(pick->shortcut(), QKeySequence(Qt::ALT | Qt::SHIFT | Qt::Key_N));
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_N, Qt::AltModifier | Qt::ShiftModifier);   // (the real key)
        QTRY_VERIFY(ed->numbersPicked());
        QCOMPARE(ed->numberPick().level, 0);
        ed->releaseNumbers();
        // In a line that is no list item there is nothing to pick.
        ed->beginTextEdit(bodyOf(ed)->id, blockWith(story, QStringLiteral("Between the lists")).position() + 2);
        // (the key says why it did nothing)
        QSignalSpy said(ed, &Editor::status);
        QTest::keyClick(w.canvas(), Qt::Key_N, Qt::AltModifier | Qt::ShiftModifier);
        QTRY_VERIFY(!said.isEmpty());
        QVERIFY(said.last().first().toString().contains(QStringLiteral("Select Numbers")));
        QVERIFY(!ed->numbersPicked());
    }

    void everyCommandOutsideTheShortSetLetsGoFirstAndThoseInsideDoNot()
    {
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        static const QSet<QString> inside = {QStringLiteral("fmt.grow"),  QStringLiteral("fmt.shrink"), QStringLiteral("fmt.clear"), QStringLiteral("fmt.fontDialog"),
                                             QStringLiteral("edit.copy"), QStringLiteral("edit.undo"),  QStringLiteral("edit.redo"),  QStringLiteral("list.selectNumbers")};
        int outsideSeen = 0, insideSeen = 0;
        QStringList wrong;
        QString current;
        bool called = false, pickedAtCall = false;
        ed->setCommandHookForTest([&](const QString &id, bool picked) {
            if (id != current) return false;
            called = true;
            pickedAtCall = picked;
            return true;   // (the command itself does not run: this is the dispatch only)
        });
        // (every command: those the window makes, and those only the ribbon has, such as the buttons that open a menu)
        QMap<QString, QAction *> commands;
        for (const QString &id : w.actionIds())
            if (QAction *a = w.act(id)) commands.insert(id, a);
        int ribbonOnly = 0;
        for (QAction *a : w.findChildren<QAction *>())
            if (a->objectName().contains(QLatin1Char('.')) && !commands.contains(a->objectName())) {
                commands.insert(a->objectName(), a);
                ++ribbonOnly;
            }
        QVERIFY(ribbonOnly > 0);
        for (auto it = commands.cbegin(); it != commands.cend(); ++it) {
            const QString id = it.key();
            QAction *a = it.value();
            // (the click itself is proved by the other tests: here the numbers are picked at once, for the many commands)
            ed->pickNumbers(bodyOf(ed)->id, deckhelp::bodyOfSlide(*ed->doc(), 0)->findBlockByNumber(1).position());
            if (!ed->numbersPicked()) { wrong << id + " (no pick)"; continue; }
            current = id;
            called = false;
            a->setEnabled(true);
            a->trigger();
            if (!called) { wrong << id + " (not dispatched)"; continue; }
            if (inside.contains(id)) {
                ++insideSeen;
                if (!pickedAtCall) wrong << id + " let go";
            } else {
                ++outsideSeen;
                if (pickedAtCall) wrong << id + " kept them";
            }
            ed->releaseNumbers();
        }
        ed->setCommandHookForTest(nullptr);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1String(", "))));
        QVERIFY(outsideSeen > 100);
        QVERIFY(insideSeen >= 7);
    }

    void theLookIsKeptThroughSaveAndOpenInBothFormats()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const QString &ending : {QStringLiteral(".pptx"), QStringLiteral(".odp")}) {
            DeckWindow w;
            open(w);
            Editor *ed = w.editor();
            clickMarkerOf(w, QStringLiteral("first point"));
            ed->setFontSize(30);
            ed->setFontFamily(QStringLiteral("Verdana"));
            ed->setTextColor(ColorRef::rgb(QColor(200, 0, 0)));
            ed->releaseNumbers();
            ed->endTextEdit();
            const QString path = dir.filePath(QStringLiteral("numbers") + ending);
            QVERIFY2(w.saveTo(path), qPrintable(ending));
            QString error;
            const auto back = deck::importAnyPresentationFile(path, &error);
            QVERIFY2(back, qPrintable(error));
            QTextDocument *story = deckhelp::bodyOfSlide(*back, 0);
            QVERIFY(story);
            const QTextListFormat bullets = listOf(story, QStringLiteral("first point")), numbers = listOf(story, QStringLiteral("alpha"));
            for (const QTextListFormat &lf : {bullets, numbers}) {
                QCOMPARE(lf.stringProperty(tp::BulletFont), QStringLiteral("Verdana"));
                // (An .odp keeps the size as a share of the words', for numbers as for bullets.)
                QVERIFY2(qAbs(lf.property(tp::BulletSize).toDouble() - 30.0) < 1.0, qPrintable(QString::number(lf.property(tp::BulletSize).toDouble())));
                QCOMPARE(ColorRef::fromString(lf.stringProperty(tp::BulletColor)).rgbValue(), QColor(200, 0, 0));
            }
        }
    }

    void anOdpSaysWhenANumberIsTooLargeForItsShare()
    {
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        QStringList said;
        QVERIFY(!deck::exportOdp(*ed->doc(), false, nullptr, &said).isEmpty());
        QVERIFY(said.filter(QStringLiteral("four times")).isEmpty());
        clickMarkerOf(w, QStringLiteral("first point"));
        ed->setFontSize(100);   // (words of 20 points: five times)
        ed->releaseNumbers();
        said.clear();
        QVERIFY(!deck::exportOdp(*ed->doc(), false, nullptr, &said).isEmpty());
        QCOMPARE(said.filter(QStringLiteral("four times")).size(), 1);
    }

    // A .pptx keeps a number's size only from a quarter to four times its words': Save As says so, as it does for an .odp.
    void aPptxSaveAsSaysWhenANumberIsTooLargeForItsShare()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const bool tooLarge : {false, true}) {
            DeckWindow w;
            open(w);
            Editor *ed = w.editor();
            clickMarkerOf(w, QStringLiteral("first point"));
            ed->setFontSize(tooLarge ? 100 : 30);   // (words of 20 points: five times, or one and a half)
            ed->releaseNumbers();
            ed->endTextEdit();
            QStringList told;
            w.setNotifier([&](const QString &, const QString &text) { told << text; });
            const QString path = dir.filePath(QStringLiteral("saved-%1.pptx").arg(int(tooLarge)));
            w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            w.act(QStringLiteral("file.saveAs"))->trigger();
            QTRY_VERIFY(QFileInfo::exists(path));
            QCOMPARE(told.filter(QStringLiteral("four times")).size(), tooLarge ? 1 : 0);
        }
    }

    // Every route that changes a list or a paragraph lets go of the picked numbers: the menus under Bullets, Numbering, and Multilevel List, the Styles, and each Editor call they and the commands make.
    // Select Numbers is in the Numbering menu, so the command search finds it by its name and by words a person would type.
    void selectNumbersIsFoundByTheCommandSearch()
    {
        DeckWindow w;
        w.resize(1000, 700);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        for (const QString &query : {QStringLiteral("select numbers"), QStringLiteral("number size")}) {
            const QString problem = jptest::commandSearchProblem(w, QStringLiteral(":/deck/cmdsearch.json"), query, QStringLiteral("Select Numbers"));
            QVERIFY2(problem.isEmpty(), qPrintable(problem));
        }
    }

    void everyListMenuEntryAndStyleRouteLetsGoOfTheNumbers()
    {
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        QStringList wrong;
        int routes = 0;
        auto fresh = [&] {
            ed->setDocument(slideWithLists());
            ed->pickNumbers(bodyOf(ed)->id, blockWith(ed->doc()->storyDoc(bodyOf(ed)->storyId), QStringLiteral("first point")).position());
            return !ed->numberPick().storyId.isEmpty();
        };
        auto check = [&](const QString &what, const std::function<void()> &go) {
            if (!fresh()) { wrong << what + " (no pick)"; return; }
            go();
            ++routes;
            if (!ed->numberPick().storyId.isEmpty()) wrong << what + " kept them";
        };
        // The menus: every cell and every entry that does not open a box.
        std::function<void(QMenu *, const QString &)> walk = [&](QMenu *m, const QString &path) {
            for (QToolButton *b : m->findChildren<QToolButton *>())
                check(path + "/cell " + b->text(), [&] { b->click(); });
            for (QAction *a : m->actions()) {
                if (a->isSeparator() || a->text().isEmpty() || a->text().contains(QChar(0x2026)) || qobject_cast<QWidgetAction *>(a)) continue;
                if (a->menu()) walk(a->menu(), path + "/" + a->text());
                else check(path + "/" + a->text(), [&] { a->trigger(); });
            }
        };
        QMenu *bullets = bulletsMenu(&w, ed);
        Q_EMIT bullets->aboutToShow();
        walk(bullets, QStringLiteral("Bullets"));
        QMenu *numbering = numberingMenu(&w, ed);
        walk(numbering, QStringLiteral("Numbering"));
        QMenu *multilevel = multilevelMenu(&w, ed);
        walk(multilevel, QStringLiteral("Multilevel"));
        // The styles of the document (the Styles gallery of Pub and the Deck's styles call this), and the paragraph calls the commands make.
        QStringList styleNames;
        for (const auto &s : ed->doc()->styles) styleNames << s.name;
        for (const QString &name : std::as_const(styleNames)) check(QStringLiteral("style ") + name, [&] { ed->applyStyle(name); });
        check(QStringLiteral("setList"), [&] { ed->setList(0); });
        check(QStringLiteral("setListLevel"), [&] { ed->setListLevel(1); });
        check(QStringLiteral("setAlignment"), [&] { ed->setAlignment(Qt::AlignRight); });
        check(QStringLiteral("changeIndent"), [&] { ed->changeIndent(1); });
        check(QStringLiteral("setLineSpacing"), [&] { ed->setLineSpacing(1, 1.5); });
        check(QStringLiteral("setParagraphSpacing"), [&] { ed->setParagraphSpacing(6, 6); });
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1String(", "))));
        QVERIFY2(routes > 40, qPrintable(QString::number(routes)));
        // (and what is meant for the numbers still reaches them)
        QVERIFY(fresh());
        ed->setFontSize(30);
        QVERIFY(!ed->numberPick().storyId.isEmpty());
    }

    // A bullet or number made larger than its hang does not sit over the words: the text starts after it (the layout, as the apps lay a box out).
    void aLargerNumberPushesTheTextOnAndDoesNotOverprintIt()
    {
        auto textStartAndNumberEnd = [](double numberSize, bool numbered, double *numberEnd) {
            QTextDocument doc;
            QTextCursor c(&doc);
            QTextBlockFormat bf;
            bf.setLeftMargin(18);
            bf.setTextIndent(-18);
            c.setBlockFormat(bf);
            QTextCharFormat cf;
            cf.setFontFamilies(QStringList{QStringLiteral("Arial")});
            cf.setFontPointSize(20);
            c.setCharFormat(cf);
            QTextListFormat lf;
            lf.setStyle(numbered ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc);
            lf.setProperty(tp::ListLevel, 0);
            if (numbered) lf.setNumberSuffix(QStringLiteral("."));
            if (numberSize > 0) lf.setProperty(tp::BulletSize, numberSize);
            c.createList(lf);
            c.insertText(QStringLiteral("first point"));
            jp::FrameSpec fs;
            fs.size = QSizeF(400, 200);
            fs.insets = QMarginsF(0, 0, 0, 0);
            jp::LayoutEnv env;
            env.slideLines = true;
            jp::StoryLayout lay;
            lay.build(&doc, {fs}, env);
            const auto marks = lay.markerRects(0);
            if (marks.isEmpty()) return -1.0;
            *numberEnd = marks.first().second.right();
            int frame = -1;
            QRectF at;
            if (!lay.caretRect(0, &frame, &at)) return -1.0;
            return at.x();
        };
        for (const bool numbered : {true, false}) {
            double end = 0;
            const double plain = textStartAndNumberEnd(0, numbered, &end);
            QVERIFY(plain > 0);
            QCOMPARE(plain, 18.0);   // (a number that fits its hang leaves the text where it was)
            const double big = textStartAndNumberEnd(60, numbered, &end);
            QVERIFY2(big >= end - 0.01, qPrintable(QStringLiteral("text starts at %1, number ends at %2").arg(big).arg(end)));
            QVERIFY(big > plain);
        }
    }

    // In a turned box the click area and the highlight are the marker's own turned corners: a point in the box round the marker, outside the marker, picks nothing.
    void aTurnedBoxPicksOnlyWhereTheMarkerIs()
    {
        DeckWindow w;
        open(w);
        TextItem *box = bodyOf(w.editor());
        QTextDocument *story = w.editor()->doc()->storyDoc(box->storyId);
        const int start = blockWith(story, QStringLiteral("first point")).position();
        box->rotation = 30;
        QApplication::processEvents();
        QPolygonF shape;
        for (const auto &m : w.canvas()->numberShapes(box->id))
            if (m.first == start) shape = m.second;
        QVERIFY(shape.size() >= 4);
        const QRectF around = shape.boundingRect();
        QCOMPARE(w.canvas()->numberAt(box->id, around.center()), start);
        for (const QPointF &corner : {around.topLeft() + QPointF(0.5, 0.5), around.bottomRight() - QPointF(0.5, 0.5), around.topRight() + QPointF(-0.5, 0.5), around.bottomLeft() + QPointF(0.5, -0.5)}) {
            if (shape.containsPoint(corner, Qt::OddEvenFill)) continue;
            QVERIFY(w.canvas()->numberAt(box->id, corner) != start);
            if (w.canvas()->numberAt(box->id, corner) >= 0) continue;   // (the next marker of the turned column is there)
            // (a real click there is a click in the text)
            QTest::qWait(QApplication::doubleClickInterval() + 50);
            QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, w.canvas()->pageToView(corner).toPoint());
            QVERIFY(!w.editor()->numbersPicked());
        }
    }

    // Pictures for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it): before, picked, and after.
    // Define New Bullet offers Picture (the shared box, the same limits): the chosen picture is the bullet of the selected paragraphs of a placeholder, a text box, and a table, as one step that Undo and Redo turn.
    void aPictureChosenInDefineNewBulletIsTheBulletOfTheSelectedParagraphs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray png = dotPng(QColor(200, 0, 0));
        const QString file = writeFile(dir, QStringLiteral("dot.png"), png);
        QVERIFY(!file.isEmpty());
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 400, 400, 100), QStringLiteral("one\ntwo")));
        ed->addItem(box);
        w.insertTable(2, 2);
        TableItem *table = nullptr;
        for (const ItemPtr &it : ed->doc()->pages[0]->items)
            if (it->type() == ItemType::Table) table = static_cast<TableItem *>(it.get());
        QVERIFY(table);
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c) QTextCursor(ed->doc()->storyDoc(table->cell(r, c).storyId)).insertText(QStringLiteral("cell"));
        ed->endTextEdit();
        const QStringList ids = {bodyOf(ed)->id, box->id, table->id};
        // (Undo brings back the stories as they were, as new documents: they are looked up by their ids each time.)
        QStringList storyIds = {bodyOf(ed)->storyId, box->storyId};
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c) storyIds << table->cell(r, c).storyId;
        auto bulleted = [&](int i, bool picture) { return picture ? allPictureBullets(ed->doc()->storyDoc(storyIds[i]), png) : !anyPictureBullet(ed->doc()->storyDoc(storyIds[i])); };
        auto check = [&](const QString &id, bool picture) {
            if (id == ids[0]) QVERIFY(bulleted(0, picture));
            if (id == ids[1]) QVERIFY(bulleted(1, picture));
            if (id == ids[2])
                for (int i = 2; i < 6; ++i) QVERIFY(bulleted(i, picture));
        };
        for (const QString &id : ids) {
            ed->select(id);
            const int steps = ed->undoStack()->count();
            QString said;
            QVERIFY(defineBulletFromFile(w, file, &said));
            QCOMPARE(said, QCoreApplication::translate("jp::ListDialogs", "Picture… (chosen)"));
            QCOMPARE(ed->undoStack()->count(), steps + 1);
            check(id, true);
            ed->undoStack()->undo();
            QCOMPARE(ed->undoStack()->count(), steps + 1);
            check(id, false);
            ed->undoStack()->redo();
            check(id, true);
        }
        // The picture is drawn as a file's is: the layout's marker for the paragraph is the picture, not a character.
        QVERIFY(!bulletPictureImage(png).isNull());
    }

    // The picture is kept through Save and Open in both forms, once in the file however many paragraphs and boxes use it. (Nothing saves the old binary form: a deck that came from one is saved as .pptx or .odp.)
    void aPictureBulletIsKeptOnceThroughSaveAndOpenInBothFormats()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray png = dotPng(QColor(0, 120, 200));
        const QString file = writeFile(dir, QStringLiteral("dot.png"), png);
        QVERIFY(!file.isEmpty());
        for (const QString &ending : {QStringLiteral(".pptx"), QStringLiteral(".odp")}) {
            DeckWindow w;
            open(w);
            Editor *ed = w.editor();
            auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 400, 400, 100), QStringLiteral("one\ntwo\nthree")));
            ed->addItem(box);
            for (const QString &id : {bodyOf(ed)->id, box->id}) {
                ed->select(id);
                QVERIFY(defineBulletFromFile(w, file, nullptr));
            }
            ed->endTextEdit();
            const QString path = dir.filePath(QStringLiteral("pictures") + ending);
            QVERIFY2(w.saveTo(path), qPrintable(ending));
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> entries;
            QString why;
            QVERIFY2(jp::readZip(f.readAll(), entries, &why), qPrintable(why));
            int copies = 0;
            for (const QByteArray &data : std::as_const(entries)) copies += data == png;
            QVERIFY2(copies == 1, qPrintable(ending + ": " + QString::number(copies)));
            QString error;
            const auto back = deck::importAnyPresentationFile(path, &error);
            QVERIFY2(back, qPrintable(error));
            QTextDocument *story = deckhelp::bodyOfSlide(*back, 0);
            QVERIFY(story);
            QVERIFY2(allPictureBullets(story, png), qPrintable(ending));
        }
    }

    // A picture no bullet can use (one that declares more pixels than the shared limit, is over 2 MB, or is not a picture) is not chosen: the box says so by leaving its Picture button as it was, and Cancel changes nothing.
    void aPictureOverTheLimitsIsNotChosen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        // (a PNG that declares 3000 x 3000 pixels in a few hundred bytes, and a file that is not a picture)
        QImage big(3000, 3000, QImage::Format_Mono);
        big.fill(0);
        QByteArray bomb;
        QBuffer buffer(&bomb);
        buffer.open(QIODevice::WriteOnly);
        big.save(&buffer, "PNG");
        QVERIFY(!bulletPictureFits(bomb));
        QVERIFY(bomb.size() < 100000);
        // (and a good picture with 2 MB of padding after it: a reader ignores that, the size limit does not)
        const QByteArray padded = dotPng(QColor(10, 10, 10)) + QByteArray(2000000, '\0');
        QVERIFY(bulletPictureFits(padded));
        BulletNotices notices;
        const QString files[] = {writeFile(dir, QStringLiteral("bomb.png"), bomb), writeFile(dir, QStringLiteral("text.png"), QByteArray("not a picture")), writeFile(dir, QStringLiteral("padded.png"), padded)};
        for (const QString &file : files) {
            QVERIFY(!file.isEmpty());
            ed->select(bodyOf(ed)->id);
            const int steps = ed->undoStack()->count();
            const qint64 decoded = bulletPicturePixelsDecoded();
            QString said;
            QVERIFY(defineBulletFromFile(w, file, &said, false));
            QCOMPARE(said, QCoreApplication::translate("jp::ListDialogs", "Picture…"));
            QCOMPARE(bulletPicturePixelsDecoded() - decoded, qint64(0));
            QCOMPARE(ed->undoStack()->count(), steps);
            QVERIFY(!anyPictureBullet(ed->doc()->storyDoc(bodyOf(ed)->storyId)));
        }
    }

    // A refused picture file is told to the person, one sentence for each reason, and the box and the bullet stay as they were; a good picture is told nothing.
    void aRefusedBulletPictureIsToldWhyAndAGoodOneIsNot()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage big(3000, 3000, QImage::Format_Mono);
        big.fill(0);
        QByteArray bomb;
        QBuffer buffer(&bomb);
        buffer.open(QIODevice::WriteOnly);
        big.save(&buffer, "PNG");
        const QString good = writeFile(dir, QStringLiteral("good.png"), dotPng(QColor(10, 10, 10)));
        const QString dots = writeFile(dir, QStringLiteral("bomb.png"), bomb);
        const QString heavy = writeFile(dir, QStringLiteral("heavy.png"), dotPng(QColor(10, 10, 10)) + QByteArray(kMostBulletPictureFileBytes, '\0'));
        const QString text = writeFile(dir, QStringLiteral("text.png"), QByteArray("not a picture"));
        QVERIFY(!good.isEmpty() && !dots.isEmpty() && !heavy.isEmpty() && !text.isEmpty());
        BulletNotices standIn;
        const QString tail = QStringLiteral(" Choose a smaller picture.");
        const std::pair<QString, QString> refused[] = {
            {heavy, QStringLiteral("This picture file is larger than 2 MB.") + tail},
            {dots, QStringLiteral("This picture has too many dots to use as a bullet.") + tail},
            {text, QStringLiteral("This file is not a picture JeffOffice can use. Choose a PNG, JPEG, GIF, or BMP file.")},
        };
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        for (const auto &[file, words] : refused) {
            ed->select(bodyOf(ed)->id);
            const int steps = ed->undoStack()->count();
            standIn.told.clear();
            QString said;
            QVERIFY(defineBulletFromFile(w, file, &said, false));
            QCOMPARE(standIn.told, QStringList{words});
            QCOMPARE(said, QCoreApplication::translate("jp::ListDialogs", "Picture…"));
            QCOMPARE(ed->undoStack()->count(), steps);
            QVERIFY(!anyPictureBullet(ed->doc()->storyDoc(bodyOf(ed)->storyId)));
        }
        standIn.told.clear();
        ed->select(bodyOf(ed)->id);
        QString said;
        QVERIFY(defineBulletFromFile(w, good, &said));
        QVERIFY(standIn.told.isEmpty());
        QCOMPARE(said, QCoreApplication::translate("jp::ListDialogs", "Picture… (chosen)"));
        QVERIFY(anyPictureBullet(ed->doc()->storyDoc(bodyOf(ed)->storyId)));
    }

    // A BMP is one of the kinds the box offers; an .odp keeps PNG and JPEG, so there it is kept as a PNG of the same picture, and it is still the bullet on reopening, in both forms.
    void aBmpPictureBulletSurvivesBothFormats()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage dot(8, 8, QImage::Format_RGB32);
        dot.fill(QColor(30, 160, 60));
        QByteArray bmp;
        QBuffer buffer(&bmp);
        buffer.open(QIODevice::WriteOnly);
        QVERIFY(dot.save(&buffer, "BMP"));
        const QString file = writeFile(dir, QStringLiteral("dot.bmp"), bmp);
        QVERIFY(!file.isEmpty());
        for (const QString &ending : {QStringLiteral(".pptx"), QStringLiteral(".odp")}) {
            DeckWindow w;
            open(w);
            Editor *ed = w.editor();
            ed->select(bodyOf(ed)->id);
            QVERIFY(defineBulletFromFile(w, file, nullptr));
            ed->endTextEdit();
            const QString path = dir.filePath(QStringLiteral("bmp") + ending);
            QVERIFY2(w.saveTo(path), qPrintable(ending));
            QString error;
            const auto back = deck::importAnyPresentationFile(path, &error);
            QVERIFY2(back, qPrintable(error));
            QTextDocument *story = deckhelp::bodyOfSlide(*back, 0);
            QVERIFY(story);
            for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
                QVERIFY2(b.textList(), qPrintable(ending));
                const QByteArray kept = b.textList()->format().property(tp::BulletPicture).toByteArray();
                QVERIFY2(!kept.isEmpty() && bulletPictureFits(kept), qPrintable(ending));
                QVERIFY2(bulletPictureImage(kept).pixelColor(4, 4) == QColor(30, 160, 60), qPrintable(ending));
            }
        }
    }

    void picturesOfThePickedBullets()
    {
        const QString dir = shotDir();
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        // (The theme is the whole application's: put back what the other classes expect.)
        const QString sheet = qApp->styleSheet();
        const QPalette palette = qApp->palette();
        struct Restore { QString sheet; QPalette palette; ~Restore() { qApp->setStyleSheet(sheet); qApp->setPalette(palette); jp::updateNumberBoxInsets(); } } restore{sheet, palette};
        jp::applyUiTheme(1);
        DeckWindow w;
        open(w);
        Editor *ed = w.editor();
        QVERIFY(w.grab().save(dir + QStringLiteral("/deck-before.png")));
        clickMarkerOf(w, QStringLiteral("first point"));
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/deck-picked.png")));
        ed->setFontSize(28);
        ed->setTextColor(ColorRef::rgb(QColor(200, 0, 0)));
        ed->releaseNumbers();
        ed->endTextEdit();
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/deck-after.png")));
        // (numbers three times as large as the words: the text starts after them)
        clickMarkerOf(w, QStringLiteral("first point"));
        ed->setFontSize(60);
        ed->releaseNumbers();
        ed->endTextEdit();
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/deck-3x.png")));
    }
};

JP_TEST_CLASS(DeckNumClickTests)
#include "tst_deck_numclick.moc"
