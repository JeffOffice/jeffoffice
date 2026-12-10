// A click on a bullet or number in a text frame picks the bullets or numbers of that level of its story (JeffPub): the look commands change them alone, every other command and key lets go
// first, and what was changed is kept through Save and Open in the app's own format and in the .pub export.
#include "../cmdsearchcheck.h"
#include "../isolatesettings.h"
#include "pubhelpers.h"

#include "app/icons.h"
#include "app/listmenus.h"
#include "app/theme.h"
#include "io/importers.h"
#include "io/jpubfile.h"
#include "io/pubimport.h"
#include "text/textengine.h"
#include "text/textprops.h"

#include <QDir>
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

// A frame whose story has bullets with one nested under them, a plain line, numbers, and a plain line.
std::shared_ptr<TextItem> framedLists(MainWindow &w)
{
    Editor *ed = w.editor();
    auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 300), QString()));
    ed->addItem(box);
    QTextDocument *story = ed->doc()->storyDoc(box->storyId);
    QTextCursor c(story);
    c.select(QTextCursor::Document);
    c.removeSelectedText();
    bool first = true;
    auto add = [&](const QString &text, int kind, int level, QTextList *reuse) -> QTextList * {
        if (!first) c.insertBlock();
        first = false;
        if (QTextList *old = c.currentList()) old->remove(c.block());
        QTextBlockFormat bf;
        if (kind) {
            bf.setLeftMargin(18.0 * (level + 1));
            bf.setTextIndent(-18);
        }
        c.setBlockFormat(bf);
        QTextCharFormat cf;
        cf.setFontPointSize(20);
        c.setCharFormat(cf);
        c.insertText(text);
        if (!kind) return nullptr;
        if (reuse) {
            reuse->add(c.block());
            return reuse;
        }
        QTextListFormat lf;
        lf.setProperty(tp::ListLevel, level);
        if (kind == 1) {
            lf.setStyle(level ? QTextListFormat::ListCircle : QTextListFormat::ListDisc);
        } else {
            lf.setStyle(QTextListFormat::ListDecimal);
            lf.setNumberSuffix(QStringLiteral("."));
        }
        return c.createList(lf);
    };
    QTextList *bullets = add(QStringLiteral("first point"), 1, 0, nullptr);
    add(QStringLiteral("second point"), 1, 0, bullets);
    add(QStringLiteral("a nested point"), 1, 1, nullptr);
    add(QStringLiteral("Between the lists"), 0, 0, nullptr);
    QTextList *numbers = add(QStringLiteral("alpha"), 2, 0, nullptr);
    add(QStringLiteral("beta"), 2, 0, numbers);
    add(QStringLiteral("closing words"), 0, 0, nullptr);
    return box;
}

QTextBlock blockWith(QTextDocument *story, const QString &text)
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        if (b.text() == text) return b;
    return QTextBlock();
}

QTextListFormat listOf(QTextDocument *story, const QString &text) { return blockWith(story, text).textList()->format(); }

void clickMarkerOf(MainWindow &w, const TextItem &box, const QString &text)
{
    Editor *ed = w.editor();
    const int start = blockWith(ed->doc()->storyDoc(box.storyId), text).position();
    QRectF found;
    for (const auto &m : w.canvas()->numberBoxes(box.id))
        if (m.first == start) found = m.second;
    QVERIFY2(!found.isNull(), "the paragraph has no marker to click");
    QTest::qWait(QApplication::doubleClickInterval() + 50);
    QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, w.canvas()->pageToView(found.center()).toPoint());
}

void open(MainWindow &w)
{
    w.resize(1200, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    w.editor()->setDocument(Document::blank(QSizeF(612, 792)));
    QApplication::processEvents();
}

} // namespace

class PubNumClickTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void aClickOnABulletPicksTheBulletsOfThatLevelAndTheLookCommandsChangeThemAlone()
    {
        MainWindow w;
        open(w);
        Editor *ed = w.editor();
        auto box = framedLists(w);
        QTextDocument *story = ed->doc()->storyDoc(box->storyId);
        const QString wordsBefore = story->toPlainText();
        clickMarkerOf(w, *box, QStringLiteral("first point"));
        QVERIFY(ed->numbersPicked());
        QCOMPARE(ed->numberPick().level, 0);
        QCOMPARE(ed->numberedParagraphs().size(), 4);
        QCOMPARE(w.canvas()->accessibleDescription(), Editor::numbersPickedNotice());
        auto steps = [&] { return ed->undoStack()->count(); };
        const int before = steps();
        ed->setFontSize(30);
        QCOMPARE(steps(), before + 1);
        QCOMPARE(listOf(story, QStringLiteral("first point")).property(tp::BulletSize).toDouble(), 30.0);
        QCOMPARE(listOf(story, QStringLiteral("beta")).property(tp::BulletSize).toDouble(), 30.0);
        QVERIFY(!listOf(story, QStringLiteral("a nested point")).hasProperty(tp::BulletSize));
        QCOMPARE(ed->currentCharFormat().fontPointSize(), 30.0);
        ed->setFontFamily(QStringLiteral("Verdana"));
        QCOMPARE(steps(), before + 2);
        QCOMPARE(listOf(story, QStringLiteral("second point")).stringProperty(tp::BulletFont), QStringLiteral("Verdana"));
        ed->setTextColor(ColorRef::rgb(QColor(200, 0, 0)));
        QCOMPARE(steps(), before + 3);
        ed->growFont(1);
        QCOMPARE(steps(), before + 4);
        QVERIFY(listOf(story, QStringLiteral("alpha")).property(tp::BulletSize).toDouble() > 30.0);
        QCOMPARE(story->toPlainText(), wordsBefore);
        QCOMPARE(blockWith(story, QStringLiteral("first point")).begin().fragment().charFormat().fontPointSize(), 20.0);
        ed->clearFormatting();
        QCOMPARE(steps(), before + 5);
        QVERIFY(!listOf(story, QStringLiteral("first point")).hasProperty(tp::BulletSize));
        QVERIFY(!listOf(story, QStringLiteral("first point")).hasProperty(tp::BulletColor));
        ed->undo();
        QVERIFY(!ed->numbersPicked());
        QVERIFY(listOf(ed->doc()->storyDoc(box->storyId), QStringLiteral("first point")).hasProperty(tp::BulletSize));
    }

    void escapeAClickInTheWordsAndAnyKeyLetGoOfTheNumbers()
    {
        MainWindow w;
        open(w);
        Editor *ed = w.editor();
        auto box = framedLists(w);
        QWidget *canvas = w.canvas();
        clickMarkerOf(w, *box, QStringLiteral("alpha"));
        QVERIFY(ed->numbersPicked());
        QTest::keyClick(canvas, Qt::Key_Escape);
        QVERIFY(!ed->numbersPicked());
        QVERIFY(ed->isEditingText());
        clickMarkerOf(w, *box, QStringLiteral("alpha"));
        const int at = ed->cursor().position();
        QTest::keyClick(canvas, Qt::Key_Right);
        QVERIFY(!ed->numbersPicked());
        QCOMPARE(ed->cursor().position(), at + 1);
        clickMarkerOf(w, *box, QStringLiteral("alpha"));
        QTest::keyClick(canvas, Qt::Key_Q, Qt::NoModifier);
        QVERIFY(!ed->numbersPicked());
        QVERIFY(blockWith(ed->doc()->storyDoc(box->storyId), QStringLiteral("qalpha")).isValid());
        clickMarkerOf(w, *box, QStringLiteral("beta"));
        QVERIFY(ed->numbersPicked());
        const QRectF mark = w.canvas()->numberBoxes(box->id).first().second;
        QTest::qWait(QApplication::doubleClickInterval() + 50);
        QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, w.canvas()->pageToView(QPointF(mark.right() + 80, mark.center().y())).toPoint());
        QVERIFY(!ed->numbersPicked());
    }

    void theKeyboardPicksTheNumbersOfTheItemTheCaretIsIn()
    {
        MainWindow w;
        open(w);
        Editor *ed = w.editor();
        auto box = framedLists(w);
        QTextDocument *story = ed->doc()->storyDoc(box->storyId);
        ed->beginTextEdit(box->id, blockWith(story, QStringLiteral("beta")).position() + 2);
        QAction *pick = w.act(QStringLiteral("list.selectNumbers"));
        QVERIFY(pick);
        QCOMPARE(pick->shortcut(), QKeySequence(Qt::ALT | Qt::SHIFT | Qt::Key_N));
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_N, Qt::AltModifier | Qt::ShiftModifier);   // (the real key)
        QTRY_VERIFY(ed->numbersPicked());
        ed->releaseNumbers();
        ed->beginTextEdit(box->id, blockWith(story, QStringLiteral("Between the lists")).position() + 2);
        // (the key says why it did nothing)
        QSignalSpy said(ed, &Editor::status);
        QTest::keyClick(w.canvas(), Qt::Key_N, Qt::AltModifier | Qt::ShiftModifier);
        QTRY_VERIFY(!said.isEmpty());
        QVERIFY(said.last().first().toString().contains(QStringLiteral("Select Numbers")));
        QVERIFY(!ed->numbersPicked());
    }

    void everyCommandOutsideTheShortSetLetsGoFirstAndThoseInsideDoNot()
    {
        MainWindow w;
        open(w);
        Editor *ed = w.editor();
        auto box = framedLists(w);
        QTextDocument *story = ed->doc()->storyDoc(box->storyId);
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
            return true;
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
            ed->pickNumbers(box->id, blockWith(story, QStringLiteral("first point")).position());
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

    void theLookIsKeptThroughSaveAndOpenInTheAppsFormatAndInAPubFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow w;
        open(w);
        Editor *ed = w.editor();
        auto box = framedLists(w);
        clickMarkerOf(w, *box, QStringLiteral("first point"));
        ed->setFontSize(30);
        ed->setFontFamily(QStringLiteral("Verdana"));
        ed->setTextColor(ColorRef::rgb(QColor(200, 0, 0)));
        ed->releaseNumbers();
        ed->endTextEdit();
        auto check = [&](const Document &back, const QString &what, bool all) {
            for (const ItemPtr &it : back.pages[0]->items) {
                if (it->type() != ItemType::Text) continue;
                QTextDocument *story = back.storyDoc(static_cast<TextItem *>(it.get())->storyId);
                if (!story || !blockWith(story, QStringLiteral("first point")).isValid()) continue;
                const QTextListFormat bullets = listOf(story, QStringLiteral("first point")), numbers = listOf(story, QStringLiteral("alpha"));
                for (const QTextListFormat &lf : {bullets, numbers}) {
                    QVERIFY2(qAbs(lf.property(tp::BulletSize).toDouble() - 30.0) < 1.0, qPrintable(what + " size " + QString::number(lf.property(tp::BulletSize).toDouble())));
                    if (!all) continue;
                    QVERIFY2(lf.stringProperty(tp::BulletFont) == QLatin1String("Verdana"), qPrintable(what + " font " + lf.stringProperty(tp::BulletFont)));
                    QVERIFY2(ColorRef::fromString(lf.stringProperty(tp::BulletColor)).rgbValue() == QColor(200, 0, 0), qPrintable(what + " color"));
                }
                // (A .pub file keeps the marker's size and, for a numbered item, its font in what it writes; it reads back only the size.)
                return;
            }
            QFAIL(qPrintable(what + ": the frame is not there"));
        };
        // The app's own format, through the window's save.
        const QString own = dir.filePath(QStringLiteral("numbers.jpub"));
        QVERIFY(w.saveTo(own));
        QString error;
        const auto back = loadPublication(own, &error);
        QVERIFY2(back, qPrintable(error));
        check(*back, QStringLiteral("own format"), true);
        // The .pub export.
        const QString pub = dir.filePath(QStringLiteral("numbers.pub"));
        QVERIFY2(exportPublisher(*ed->doc(), pub, &error), qPrintable(error));
        const auto fromPub = importPublisherFile(pub, &error);
        QVERIFY2(fromPub, qPrintable(error));
        check(*fromPub, QStringLiteral(".pub"), false);
        // ...and the export says what it cannot keep.
        const QStringList lost = publisherListLosses(*ed->doc());
        QVERIFY(lost.filter(QStringLiteral("colors of bullets")).size() == 1);
        QVERIFY(lost.filter(QStringLiteral("fonts of round bullets")).size() == 1);
        QVERIFY(lost.filter(QStringLiteral("colors of numbers")).size() == 1);   // (a number's color and font are not written: the person is told)
        QVERIFY(lost.filter(QStringLiteral("fonts of numbers")).size() == 1);
    }

    // Every route that changes a list or a paragraph lets go of the picked numbers: the menus under Bullets, Numbering, and Multilevel List, the Styles, and each Editor call they and the commands make.
    // Select Numbers is in the Numbering menu, so the command search finds it by its name and by words a person would type.
    void selectNumbersIsFoundByTheCommandSearch()
    {
        MainWindow w;
        w.resize(1000, 700);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        for (const QString &query : {QStringLiteral("select numbers"), QStringLiteral("number size")}) {
            const QString problem = jptest::commandSearchProblem(w, QStringLiteral(":/cmdsearch.json"), query, QStringLiteral("Select Numbers"));
            QVERIFY2(problem.isEmpty(), qPrintable(problem));
        }
    }

    void everyListMenuEntryAndStyleRouteLetsGoOfTheNumbers()
    {
        MainWindow w;
        open(w);
        Editor *ed = w.editor();
        QStringList wrong;
        int routes = 0;
        auto fresh = [&] {
            auto box = framedLists(w);
            ed->pickNumbers(box->id, blockWith(ed->doc()->storyDoc(box->storyId), QStringLiteral("first point")).position());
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
        MainWindow w;
        open(w);
        auto box = framedLists(w);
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
    void picturesOfThePickedBullets()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        QDir().mkpath(dir);
        // (The theme is the whole application's: put back what the other classes expect.)
        const QString sheet = qApp->styleSheet();
        const QPalette palette = qApp->palette();
        struct Restore { QString sheet; QPalette palette; ~Restore() { qApp->setStyleSheet(sheet); qApp->setPalette(palette); jp::updateNumberBoxInsets(); } } restore{sheet, palette};
        jp::applyUiTheme(1);
        MainWindow w;
        open(w);
        Editor *ed = w.editor();
        auto box = framedLists(w);
        ed->endTextEdit();
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/pub-before.png")));
        clickMarkerOf(w, *box, QStringLiteral("first point"));
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/pub-picked.png")));
        ed->setFontSize(28);
        ed->setTextColor(ColorRef::rgb(QColor(200, 0, 0)));
        ed->releaseNumbers();
        ed->endTextEdit();
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/pub-after.png")));
        // (numbers three times as large as the words: the text starts after them)
        clickMarkerOf(w, *box, QStringLiteral("first point"));
        ed->setFontSize(60);
        ed->releaseNumbers();
        ed->endTextEdit();
        QApplication::processEvents();
        QVERIFY(w.grab().save(dir + QStringLiteral("/pub-3x.png")));
    }
};

JP_TEST_CLASS(PubNumClickTests)
#include "tst_pub_numclick.moc"
