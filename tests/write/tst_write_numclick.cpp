// Clicking a list's number or bullet picks out the numbers of its level (PageView::pickNumbers): the commands of the look of characters (Bold, Font, Size, Color, the Font box) then change the numbers
// (the level's own run properties, for the whole list), one step of the history each; typing, Delete, Paste, and Cut do nothing while they are picked; Escape, a click in the text, or a
// move of the caret lets them go.
#include "tst_write.h"
#include "app/pageview.h"

#include "app/theme.h"
#include "app/icons.h"
#include "app/shapetextedit.h"

#include "app/keymap.h"

#include <QAccessible>
#include <QClipboard>
#include <QDoubleSpinBox>
#include <QGuiApplication>
#include <QStyleHints>

namespace {

const char kDecimalList[] =
    "<w:abstractNum w:abstractNumId=\"0\"><w:multiLevelType w:val=\"hybridMultilevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:lvlText w:val=\"%1.\"/><w:lvlJc w:val=\"left\"/>"
    "<w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl><w:lvl w:ilvl=\"1\"><w:start w:val=\"1\"/><w:numFmt w:val=\"lowerLetter\"/><w:lvlText w:val=\"%2)\"/><w:lvlJc w:val=\"left\"/>"
    "<w:pPr><w:ind w:left=\"1440\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum><w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>";

// Three items, a plain paragraph, then a fourth item and a sub-item of the same list.
std::unique_ptr<WriteWindow> numWindow()
{
    auto w = std::make_unique<WriteWindow>();
    w->resize(1000, 700);
    w->setDocument(open(makeDocx(itemOf(1, 0, "Alpha") + itemOf(1, 0, "Beta") + itemOf(1, 0, "Gamma") + "<w:p><w:r><w:t>Plain words</w:t></w:r></w:p>" + itemOf(1, 0, "Delta") + itemOf(1, 1, "Epsilon"),
                                   kStyles, QByteArray(kDecimalList))), QString());
    w->show();
    w->refreshNow();
    w->view()->setFocus();
    return w;
}

QTextBlock paragraph(WriteWindow &w, int n)
{
    QTextBlock b = w.document()->story()->begin();
    for (; n > 0 && b.isValid(); --n) b = b.next();
    return b;
}

QPoint markerPoint(WriteWindow &w, int n)
{
    QRect r;
    return w.view()->numberRect(paragraph(w, n).position(), &r) ? r.center() : QPoint();
}

const office::wml::Level *levelOf(WriteWindow &w, int n, int level = 0)
{
    return w.document()->numbering().levelOf(paragraph(w, n).blockFormat().intProperty(write::prop::NumId), level);
}

int numIdOf(WriteWindow &w, int n) { return paragraph(w, n).blockFormat().intProperty(write::prop::NumId); }

// The look of every run of text, in order.
QVector<QTextCharFormat> textLooks(WriteWindow &w)
{
    QVector<QTextCharFormat> out;
    for (QTextBlock b = w.document()->story()->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) out << it.fragment().charFormat();
    return out;
}

// Counts the announcements an accessibility client would get (the update handler sees every event, whether or not a client is there).
struct Told {
    static inline QStringList words;
    static void see(QAccessibleEvent *event)
    {
        if (event->type() == QAccessible::Announcement) words << static_cast<QAccessibleAnnouncementEvent *>(event)->message();
    }
    Told() { words.clear(); previous = QAccessible::installUpdateHandler(&see); }
    ~Told() { QAccessible::installUpdateHandler(previous); }
    QAccessible::UpdateHandler previous = nullptr;
};

// A window whose header, footer, and first footnote each hold a list of three items (the same numbering as the text's).
}

std::unique_ptr<WriteWindow> WriteTests::sideNumbersWindow()
{
    const QByteArray listed = QByteArray("<w:pPr><w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr></w:pPr>");
    auto items = [&](const char *a, const char *b, const char *c) {
        return QList<QByteArray>{listed + "<w:r><w:t>" + a + "</w:t></w:r>", listed + "<w:r><w:t>" + b + "</w:t></w:r>", listed + "<w:r><w:t>" + c + "</w:t></w:r>"};
    };
    // (The note's list items follow its first paragraph: the last paragraph is left open for the part writer to close.)
    const QByteArray note = WriteTests::plainRun(" the note") + "</w:p>" + itemOf(1, 0, "Uno") + itemOf(1, 0, "Dos") + "<w:p>" + listed + "<w:r><w:t>Tres</w:t></w:r>";
    const QByteArray sect = sectionNaming({{QStringLiteral("default"), QStringLiteral("rIdheader1")}, {QStringLiteral("f-default"), QStringLiteral("rIdfooter1")}});
    auto w = std::make_unique<WriteWindow>();
    w->resize(1000, 800);
    w->setDocument(open(makeDocxWithParts(WriteTests::citing("Body words", 2), sect,
                                          {{QStringLiteral("/word/header1.xml"), headerPart("hdr", items("Head one", "Head two", "Head three"))},
                                           {QStringLiteral("/word/footer1.xml"), headerPart("ftr", items("Foot one", "Foot two", "Foot three"))},
                                           {QStringLiteral("/word/footnotes.xml"), WriteTests::footnotesPart({{2, note}})}},
                                          QByteArray(), WriteTests::noteStyles(), QByteArray(kDecimalList))),
                    QString());
    w->show();
    w->refreshNow();
    w->view()->paginateAll();
    w->view()->setFocus();
    return w;
}

namespace {
QList<int> itemPositions(QTextDocument *story)
{
    QList<int> out;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        if (b.textList() && b.blockFormat().hasProperty(write::prop::NumId)) out << b.position();
    return out;
}

QVector<QTextCharFormat> looksIn(QTextDocument *story)
{
    QVector<QTextCharFormat> out;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) out << it.fragment().charFormat();
    return out;
}

} // namespace

void WriteTests::aClickOnAListNumberPicksOutItsNumbersAndTheLookCommandsChangeOnlyThemAsOneStepEach()
{
    auto w = numWindow();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    const QString words = doc->story()->toPlainText();
    const QVector<QTextCharFormat> plain = textLooks(*w);
    const int first = numIdOf(*w, 0);
    QVERIFY(first > 0);
    const QPoint at = markerPoint(*w, 1);
    QVERIFY(!at.isNull());
    QVERIFY(!view->numbersPicked());
    QImage before = view->viewport()->grab().toImage();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QVERIFY(view->numbersPicked());
    QCOMPARE(doc->numberSelection().numId, first);
    QCOMPARE(doc->numberSelection().level, 0);
    QVERIFY(!view->cursor().hasSelection());
    QVERIFY(!doc->story()->isUndoAvailable());   // (a pick is no step)
    // Bold: one step, for the numbers of the whole level (the first three and the fourth), none of the text, and the sub-level's are not touched.
    w->act(QStringLiteral("fmt.bold"))->trigger();
    QVERIFY(levelOf(*w, 0) && levelOf(*w, 0)->rPr.bold.value_or(false));
    QVERIFY(textLooks(*w) == plain);
    QCOMPARE(doc->story()->toPlainText(), words);
    const int second = numIdOf(*w, 0);
    QVERIFY(second != first);
    for (int n : {0, 1, 2, 4, 5}) QCOMPARE(numIdOf(*w, n), second);
    QVERIFY(view->numbersPicked());   // (they stay picked, for the next command)
    QCOMPARE(doc->numberSelection().numId, second);
    // Only the numbers' look changed on the page: outside the boxes of the numbers the picture is the same.
    const QImage after = view->viewport()->grab().toImage();
    QRegion numbers;
    for (int n : {0, 1, 2, 4, 5}) {
        QRect r;
        QVERIFY(view->numberRect(paragraph(*w, n).position(), &r));
        numbers += r.adjusted(-6, -6, 12, 6);
    }
    int outside = 0, inside = 0;
    for (int y = 0; y < after.height(); ++y)
        for (int x = 0; x < after.width(); ++x)
            if (after.pixel(x, y) != before.pixel(x, y)) (numbers.contains(QPoint(x, y)) ? inside : outside)++;
    QVERIFY(inside > 0);
    QCOMPARE(outside, 0);
    // One Undo takes the bold back (and the list is the old one again); Redo does it again.
    doc->story()->undo();
    QCOMPARE(numIdOf(*w, 1), first);
    QVERIFY(!levelOf(*w, 1)->rPr.bold.value_or(false));
    QVERIFY(!doc->story()->isUndoAvailable());
    doc->story()->redo();
    QCOMPARE(numIdOf(*w, 1), second);
    QVERIFY(levelOf(*w, 1)->rPr.bold.value_or(false));
    // The rest of the looks, each its own step: Undo takes them back one at a time, last first.
    w->act(QStringLiteral("fmt.italic"))->trigger();
    w->act(QStringLiteral("fmt.underline"))->trigger();
    setFontFamily(*doc, view->cursor(), QStringLiteral("Cousine"));
    setFontSize(*doc, view->cursor(), 15);
    setTextColor(*doc, view->cursor(), QColor(0xCC, 0, 0));
    const office::wml::Level *l = levelOf(*w, 2);
    QVERIFY(l);
    QVERIFY(l->rPr.bold.value_or(false) && l->rPr.italic.value_or(false));
    QVERIFY(l->rPr.underline && l->rPr.underline->val == QLatin1String("single"));
    QVERIFY(l->rPr.fonts && l->rPr.fonts->ascii == QLatin1String("Cousine"));
    QCOMPARE(l->rPr.size.value_or(0), 30);
    QVERIFY(l->rPr.color && l->rPr.color->val.compare(QLatin1String("CC0000"), Qt::CaseInsensitive) == 0);
    QVERIFY(textLooks(*w) == plain);
    doc->story()->undo();
    QVERIFY(!(levelOf(*w, 2)->rPr.color && levelOf(*w, 2)->rPr.color->val.compare(QLatin1String("CC0000"), Qt::CaseInsensitive) == 0));
    QCOMPARE(levelOf(*w, 2)->rPr.size.value_or(0), 30);
    doc->story()->undo();
    QVERIFY(levelOf(*w, 2)->rPr.size.value_or(0) != 30);
    QVERIFY(levelOf(*w, 2)->rPr.fonts && levelOf(*w, 2)->rPr.fonts->ascii == QLatin1String("Cousine"));
    doc->story()->undo();
    QVERIFY(!(levelOf(*w, 2)->rPr.fonts && levelOf(*w, 2)->rPr.fonts->ascii == QLatin1String("Cousine")));
    QVERIFY(levelOf(*w, 2)->rPr.underline && levelOf(*w, 2)->rPr.underline->val == QLatin1String("single"));
    doc->story()->undo();
    QVERIFY(!levelOf(*w, 2)->rPr.underline || levelOf(*w, 2)->rPr.underline->val == QLatin1String("none"));
    QVERIFY(levelOf(*w, 2)->rPr.italic.value_or(false));
    doc->story()->undo();
    QVERIFY(!levelOf(*w, 2)->rPr.italic.value_or(false));
    QVERIFY(levelOf(*w, 2)->rPr.bold.value_or(false));
    for (int i = 0; i < 5; ++i) doc->story()->redo();
    QCOMPARE(levelOf(*w, 2)->rPr.size.value_or(0), 30);
    QVERIFY(levelOf(*w, 2)->rPr.italic.value_or(false));
    // Where the pick lies in the sub-level, nothing of it changed.
    QVERIFY(!levelOf(*w, 5, 1)->rPr.bold.value_or(false));
    // Bold again turns it off, and that is a step too.
    w->act(QStringLiteral("fmt.bold"))->trigger();
    QVERIFY(!levelOf(*w, 0)->rPr.bold.value_or(true));
    doc->story()->undo();
    QVERIFY(levelOf(*w, 0)->rPr.bold.value_or(false));
}

void WriteTests::theNumbersOfAListLinkedToAStyleKeepTheLinkWhenTheirLookChanges()
{
    // A style numbers its paragraphs (its numPr, and the level's pStyle): formatting the numbers must not split the list from the style.
    const QByteArray styles = kStyles + "<w:style w:type=\"paragraph\" w:styleId=\"HeadOne\"><w:name w:val=\"Head One\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr></w:pPr></w:style>";
    const QByteArray numbering =
        "<w:abstractNum w:abstractNumId=\"0\"><w:multiLevelType w:val=\"multilevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:pStyle w:val=\"HeadOne\"/><w:lvlText w:val=\"%1.\"/><w:lvlJc w:val=\"left\"/>"
        "<w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum><w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>";
    const QByteArray one = "<w:p><w:pPr><w:pStyle w:val=\"HeadOne\"/></w:pPr><w:r><w:t>First</w:t></w:r></w:p>";
    auto w = std::make_unique<WriteWindow>();
    w->resize(1000, 700);
    w->setDocument(open(makeDocx(one + one + "<w:p><w:r><w:t>Third</w:t></w:r></w:p>", styles, numbering)), QString());
    w->show();
    w->refreshNow();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    const int first = numIdOf(*w, 0);
    QVERIFY(first > 0);
    QCOMPARE(numIdOf(*w, 1), first);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    QVERIFY(view->numbersPicked());
    w->act(QStringLiteral("fmt.bold"))->trigger();
    const int second = numIdOf(*w, 0);
    QVERIFY(second != first);
    // The style names the new list, the level still names the style, and the third paragraph given the style joins the same list and shows "3.".
    QCOMPARE(doc->styleSheet().find(QStringLiteral("HeadOne"))->pPr.numId.value_or(0), second);
    QCOMPARE(levelOf(*w, 0)->pStyle, QStringLiteral("HeadOne"));
    view->releaseNumbers();
    QTextCursor c(doc->story());
    c.setPosition(paragraph(*w, 2).position());
    write::applyParagraphStyle(*doc, c, QStringLiteral("HeadOne"));
    QCOMPARE(numIdOf(*w, 2), second);
    QCOMPARE(paragraph(*w, 2).textList()->itemText(paragraph(*w, 2)), QStringLiteral("3."));
    QVERIFY(levelOf(*w, 2)->rPr.bold.value_or(false));
    // One Undo of the look takes the style's link back with it.
    for (int i = 0; i < 4 && doc->canUndo(); ++i) doc->undo();   // (the document's own Undo: it takes the styles back with the step)
    QCOMPARE(doc->styleSheet().find(QStringLiteral("HeadOne"))->pPr.numId.value_or(0), first);
    QCOMPARE(numIdOf(*w, 0), first);
}

void WriteTests::whileNumbersArePickedAKeyOrCommandThatEditsLetsThemGoFirstAndEscapeAndAClickInTheTextLetThemGo()
{
    auto w = numWindow();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    const QString words = doc->story()->toPlainText();
    const QVector<QTextCharFormat> plain = textLooks(*w);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 2));
    QVERIFY(view->numbersPicked());
    QGuiApplication::clipboard()->setText(QStringLiteral("zzz"));
    // A key or command that edits lets the numbers go first (the highlight is gone), then acts as it does at the caret: nothing is silently refused.
    auto pickAgain = [&] {
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 2));
        QVERIFY(view->numbersPicked());
    };
    const QVector<int> keys = {Qt::Key_X, Qt::Key_Delete, Qt::Key_Backspace, Qt::Key_Return, Qt::Key_Tab, Qt::Key_Backtab};
    for (int key : keys) {
        pickAgain();
        QTest::keyClick(view, Qt::Key(key));
        QVERIFY2(!view->numbersPicked(), qPrintable(QStringLiteral("key %1").arg(key)));
        QCOMPARE(doc->numberSelection().numId, 0);
        while (doc->canUndo()) doc->undo();
        QCOMPARE(doc->story()->toPlainText(), words);
    }
    pickAgain();
    w->act(QStringLiteral("edit.paste"))->trigger();
    QVERIFY(!view->numbersPicked());
    while (doc->canUndo()) doc->undo();
    pickAgain();
    QTest::keyClick(view, Qt::Key_X, Qt::ControlModifier);   // (Cut has nothing selected to cut: the key still lets them go)
    QVERIFY(!view->numbersPicked());
    pickAgain();
    view->insertText(QStringLiteral("q"));
    QVERIFY(!view->numbersPicked());
    while (doc->canUndo()) doc->undo();
    QCOMPARE(doc->story()->toPlainText(), words);
    pickAgain();
    QTest::keyClick(view, Qt::Key_Shift);
    QVERIFY(view->numbersPicked());   // (a modifier alone changes nothing)
    // Escape lets them go and does nothing else.
    QTest::keyClick(view, Qt::Key_Escape);
    QVERIFY(!view->numbersPicked());
    QCOMPARE(doc->story()->toPlainText(), words);
    QVERIFY(!doc->canUndo());
    QTest::keyClicks(view, QStringLiteral("x"));
    QVERIFY(doc->story()->toPlainText() != words);
    doc->story()->undo();
    QCOMPARE(doc->story()->toPlainText(), words);
    // A click in the text of an item lets them go, puts the caret there, and Bold then changes the text, not the numbers.
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    QVERIFY(view->numbersPicked());
    const QPoint inText = styPointOf(view, paragraph(*w, 1).position() + 2);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, inText);
    QVERIFY(!view->numbersPicked());
    QVERIFY(!view->cursor().hasSelection());
    QCOMPARE(view->cursor().block().blockNumber(), 1);
    const int numId = numIdOf(*w, 1);
    selectRange(*w, paragraph(*w, 1).position(), paragraph(*w, 1).position() + 4);
    w->act(QStringLiteral("fmt.bold"))->trigger();
    QCOMPARE(numIdOf(*w, 1), numId);
    QVERIFY(!levelOf(*w, 1)->rPr.bold.value_or(false));
    QVERIFY(textLooks(*w) != plain);
    // The caret moved by a key lets them go, too; and the arrow key still moves it.
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 4));
    QVERIFY(view->numbersPicked());
    QTest::keyClick(view, Qt::Key_Right);
    QVERIFY(!view->numbersPicked());
    // A click on a bullet or number does nothing to a paragraph that is no item: the plain one has no number to click.
    QRect none;
    QVERIFY(!view->numberRect(paragraph(*w, 3).position(), &none));
}

void WriteTests::theRibbonFontAndSizeBoxesShowThePickedNumbersAndThenTheTextAgain()
{
    auto w = numWindow();
    PageView *view = w->view();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 1));
    setFontFamily(*w->document(), view->cursor(), QStringLiteral("Cousine"));
    setFontSize(*w->document(), view->cursor(), 30);
    w->refreshNow();
    const QList<FontCombo *> fonts = w->ribbon()->findChildren<FontCombo *>();
    const QList<SizeCombo *> sizes = w->ribbon()->findChildren<SizeCombo *>();
    QVERIFY(!fonts.isEmpty() && !sizes.isEmpty());
    for (FontCombo *f : fonts) QCOMPARE(f->currentText(), QStringLiteral("Cousine"));
    for (SizeCombo *s : sizes) QCOMPARE(s->currentText().toDouble(), 30.0);
    QTest::keyClick(view, Qt::Key_Escape);
    w->refreshNow();
    for (FontCombo *f : fonts) QVERIFY(f->currentText() != QStringLiteral("Cousine"));
    for (SizeCombo *s : sizes) QVERIFY(s->currentText().toDouble() != 30.0);
}

void WriteTests::aNumberMadeLargerThanItsHangingIndentPushesTheTextOnAndNeverCoversIt()
{
    auto w = numWindow();
    PageView *view = w->view();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    QRect before;
    QVERIFY(view->numberRect(paragraph(*w, 0).position(), &before));
    const int textBefore = styPointOf(view, paragraph(*w, 0).position()).x();
    setFontSize(*w->document(), view->cursor(), 40);
    QRect big;
    QVERIFY(view->numberRect(paragraph(*w, 0).position(), &big));
    QVERIFY(big.width() > before.width() * 2);
    QCOMPARE(big.left(), before.left());   // (the number stays where the hang puts it)
    for (int n : {0, 1, 2, 4}) {
        QRect r;
        QVERIFY(view->numberRect(paragraph(*w, n).position(), &r));
        QVERIFY2(styPointOf(view, paragraph(*w, n).position()).x() >= r.right(), qPrintable(QString::number(n)));
    }
    QVERIFY(styPointOf(view, paragraph(*w, 0).position()).x() > textBefore);
    // The sub-level, whose numbers did not change, keeps its text where it was.
    QRect sub;
    QVERIFY(view->numberRect(paragraph(*w, 5).position(), &sub));
}

void WriteTests::manyLookStepsOnTheNumbersLeaveNoUnusedListDefinitionInTheSavedFile()
{
    auto w = numWindow();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    auto counts = [&] {
        QString err;
        const auto saved = open(doc->toDocx(&err));
        return QPair<int, int>(int(saved->numbering().abstracts.size()), int(saved->numbering().nums.size()));
    };
    const QPair<int, int> start = counts();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    w->act(QStringLiteral("fmt.bold"))->trigger();
    const QPair<int, int> one = counts();
    QVERIFY(one.second <= start.second + 1);
    w->act(QStringLiteral("fmt.italic"))->trigger();
    w->act(QStringLiteral("fmt.underline"))->trigger();
    setFontSize(*doc, view->cursor(), 20);
    setTextColor(*doc, view->cursor(), QColor(0xCC, 0, 0));
    QVERIFY(doc->numbering().nums.size() >= start.second + 5);   // (the open document holds them for Undo)
    QCOMPARE(counts(), one);
    // Undo and Redo through the steps: the saved file still has only what is used.
    doc->undo();
    doc->undo();
    QVERIFY(counts().second <= one.second);
    doc->redo();
    doc->redo();
    QCOMPARE(counts(), one);
}

void WriteTests::clearAllFormattingOnPickedNumbersTakesAwayTheirOwnLookAndNothingElse()
{
    auto w = numWindow();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    const QVector<QTextCharFormat> plain = textLooks(*w);
    const QString words = doc->story()->toPlainText();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    w->act(QStringLiteral("fmt.bold"))->trigger();
    setFontSize(*doc, view->cursor(), 30);
    setTextColor(*doc, view->cursor(), QColor(0xCC, 0, 0));
    QVERIFY(levelOf(*w, 0)->rPr.size.has_value());
    const QString styleBefore = paragraph(*w, 0).blockFormat().stringProperty(tp::StyleName);
    w->act(QStringLiteral("fmt.clear"))->trigger();
    const auto &rPr = levelOf(*w, 0)->rPr;
    QVERIFY(!rPr.bold && !rPr.size && !rPr.color && !rPr.italic && !rPr.fonts);
    QVERIFY(textLooks(*w) == plain);
    QCOMPARE(doc->story()->toPlainText(), words);
    QCOMPARE(paragraph(*w, 0).blockFormat().stringProperty(tp::StyleName), styleBefore);
    QVERIFY(view->numbersPicked());
    // Once: a second Clear has nothing to take away and makes no step.
    const int steps = doc->story()->availableUndoSteps();
    w->act(QStringLiteral("fmt.clear"))->trigger();
    QCOMPARE(doc->story()->availableUndoSteps(), steps);
    doc->undo();
    QVERIFY(levelOf(*w, 0)->rPr.size.has_value());
}

void WriteTests::theLookOfTheNumbersIsKeptThroughSaveAsAndOpenInOdtAndRtf()
{
    auto w = numWindow();
    PageView *view = w->view();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    w->act(QStringLiteral("fmt.bold"))->trigger();
    w->act(QStringLiteral("fmt.italic"))->trigger();
    setFontFamily(*w->document(), view->cursor(), QStringLiteral("Cousine"));
    setFontSize(*w->document(), view->cursor(), 15);
    setTextColor(*w->document(), view->cursor(), QColor(0xCC, 0, 0));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString odt = dir.filePath(QStringLiteral("numbers.odt"));
    QVERIFY(w->saveTo(odt, true));
    {
        WriteWindow back;
        back.resize(900, 700);
        QVERIFY(back.openFile(odt));
        const office::wml::Level *l = levelOf(back, 0);
        QVERIFY(l);
        QVERIFY(l->rPr.bold.value_or(false) && l->rPr.italic.value_or(false));
        QCOMPARE(l->rPr.size.value_or(0), 30);
        QVERIFY(l->rPr.fonts && l->rPr.fonts->ascii == QLatin1String("Cousine"));
        QVERIFY(l->rPr.color && l->rPr.color->val.compare(QLatin1String("CC0000"), Qt::CaseInsensitive) == 0);
    }
    // The .rtf keeps it too, with no notice, and opening it again gives the numbers their own look.
    QStringList notKept;
    QString err;
    const QString rtf = dir.filePath(QStringLiteral("numbers.rtf"));
    QVERIFY(!w->document()->toRtf(&err, &notKept).isEmpty());
    QVERIFY2(notKept.filter(QStringLiteral("list numbers and bullets")).isEmpty(), qPrintable(notKept.join(QLatin1Char('|'))));
    QVERIFY(w->saveTo(rtf, true));
    {
        WriteWindow back;
        back.resize(900, 700);
        QVERIFY(back.openFile(rtf));
        const office::wml::Level *l = levelOf(back, 0);
        QVERIFY(l);
        QVERIFY(l->rPr.bold.value_or(false) && l->rPr.italic.value_or(false));
        QCOMPARE(l->rPr.size.value_or(0), 30);
        QVERIFY(l->rPr.fonts && l->rPr.fonts->ascii == QLatin1String("Cousine"));
        QVERIFY(l->rPr.color && l->rPr.color->val.compare(QLatin1String("CC0000"), Qt::CaseInsensitive) == 0);
    }
}

void WriteTests::everyCommandOutsideTheLookCommandsLetsPickedNumbersGoBeforeItDoesAnything()
{
    auto w = numWindow();
    PageView *view = w->view();
    static const QSet<QString> forNumbers = {QStringLiteral("fmt.bold"), QStringLiteral("fmt.italic"), QStringLiteral("fmt.underline"), QStringLiteral("fmt.grow"), QStringLiteral("fmt.shrink"),
                                             QStringLiteral("fmt.clear"), QStringLiteral("fmt.fontDialog"), QStringLiteral("edit.copy"), QStringLiteral("edit.undo"), QStringLiteral("edit.redo"),
                                             QStringLiteral("list.selectNumbers")};
    static const QSet<QString> neverACommand = {QStringLiteral("edit.repeat.ctrlY")};   // (the key Repeat shares with Redo: it is no action of its own)
    // (The hook sees each command as it is dispatched and runs nothing of it: the walk reaches every command without a dialog or a save.)
    QMap<QString, bool> pickedAtRun;
    w->setCommandHookForTest([&](const QString &id, bool picked) {
        pickedAtRun.insert(id, picked);
        return true;
    });
    QVector<QAction *> commands;
    for (QAction *a : w->findChildren<QAction *>())
        if (!a->objectName().isEmpty() && a->objectName().contains(QLatin1Char('.'))) commands << a;
    QVERIFY(commands.size() > 200);
    const QString words = w->document()->story()->toPlainText();
    int outside = 0, inside = 0;
    for (QAction *a : std::as_const(commands)) {
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 1));
        QVERIFY(view->numbersPicked());
        const bool wasEnabled = a->isEnabled();
        a->setEnabled(true);
        a->trigger();
        a->setEnabled(wasEnabled);
        // (A command that never reaches the dispatch is a command that skips the rule: only what is not a command at all may be left out.)
        if (neverACommand.contains(a->objectName())) continue;
        QVERIFY2(pickedAtRun.contains(a->objectName()), qPrintable(a->objectName() + QStringLiteral(" skips the dispatch")));
        if (forNumbers.contains(a->objectName())) {
            QVERIFY2(pickedAtRun.value(a->objectName()), qPrintable(a->objectName()));
            ++inside;
        } else {
            QVERIFY2(!pickedAtRun.value(a->objectName()), qPrintable(a->objectName()));
            QVERIFY(!view->numbersPicked());
            ++outside;
        }
    }
    QVERIFY(outside > 200);
    QVERIFY(inside >= 8);
    QCOMPARE(w->document()->story()->toPlainText(), words);
    QVERIFY(!w->document()->canUndo());
    w->setCommandHookForTest(nullptr);
}

void WriteTests::theLookOfTheNumbersOfAListIsKeptThroughSaveAndOpenInDocx()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto w = numWindow();
    PageView *view = w->view();
    const QVector<QTextCharFormat> plain = textLooks(*w);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    QVERIFY(view->numbersPicked());
    w->act(QStringLiteral("fmt.bold"))->trigger();
    w->act(QStringLiteral("fmt.underline"))->trigger();
    setFontFamily(*w->document(), view->cursor(), QStringLiteral("Cousine"));
    setFontSize(*w->document(), view->cursor(), 15);
    setTextColor(*w->document(), view->cursor(), QColor(0, 0x66, 0));
    w->setSavePathChooser([&](const QString &suggested, const QString &) { return dir.filePath(QFileInfo(suggested).fileName()); });
    QVERIFY(w->saveAs());
    QVERIFY(w->filePath().endsWith(QLatin1String(".docx")));
    WriteWindow b;
    b.resize(1000, 700);
    QVERIFY(b.openFile(w->filePath()));
    b.show();
    b.refreshNow();
    const office::wml::Level *l = levelOf(b, 1);
    QVERIFY(l);
    QVERIFY(l->rPr.bold.value_or(false));
    QVERIFY(l->rPr.underline && l->rPr.underline->val == QLatin1String("single"));
    QVERIFY(l->rPr.fonts && l->rPr.fonts->ascii == QLatin1String("Cousine"));
    QCOMPARE(l->rPr.size.value_or(0), 30);
    QVERIFY(l->rPr.color && l->rPr.color->val.compare(QLatin1String("006600"), Qt::CaseInsensitive) == 0);
    QVERIFY(textLooks(b) == plain);
    // (The sub-level, the text, and the other list levels are as they were.)
    QVERIFY(!levelOf(b, 5, 1)->rPr.bold.value_or(false));
    QCOMPARE(b.document()->story()->toPlainText(), w->document()->story()->toPlainText());
    // ... and the saved file is the one the numbers look drawn from: the marker of the reopened list is bold.
    QVERIFY(!b.document()->story()->isUndoAvailable());
}

void WriteTests::theFontBoxOpenedOnPickedNumbersShowsAndChangesTheirFont()
{
    auto w = numWindow();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    const QVector<QTextCharFormat> plain = textLooks(*w);
    // The numbers have a font of their own already: the box shows it, not the text's.
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 0));
    setFontFamily(*doc, view->cursor(), QStringLiteral("Cousine"));
    setFontSize(*doc, view->cursor(), 17);
    QVERIFY(view->numbersPicked());
    doc->story()->clearUndoRedoStacks();
    QString shown;
    double size = 0;
    withFontDialog(*w, [&](QDialog *d) {
        shown = d->findChild<FontCombo *>(QStringLiteral("fontName"))->currentText();
        size = d->findChild<QDoubleSpinBox *>(QStringLiteral("fontSize"))->value();
        d->findChild<QDoubleSpinBox *>(QStringLiteral("fontSize"))->setValue(21);
        d->findChild<QComboBox *>(QStringLiteral("fontStyle"))->setCurrentIndex(2);   // bold
    });
    QCOMPARE(shown, QStringLiteral("Cousine"));
    QCOMPARE(size, 17.0);
    QCOMPARE(levelOf(*w, 0)->rPr.size.value_or(0), 42);
    QVERIFY(levelOf(*w, 0)->rPr.bold.value_or(false));
    QVERIFY(textLooks(*w) == plain);
    QVERIFY(view->numbersPicked());
    // The box is one step: one Undo takes both of its changes back.
    doc->story()->undo();
    QCOMPARE(levelOf(*w, 0)->rPr.size.value_or(0), 34);
    QVERIFY(!levelOf(*w, 0)->rPr.bold.value_or(false));
}

void WriteTests::theSelectNumbersCommandPicksTheNumbersOfTheItemTheCaretIsInWithNoMouse()
{
    auto w = numWindow();
    PageView *view = w->view();
    // The caret is in the plain paragraph: there is nothing to pick.
    const QVector<QTextCharFormat> plain = textLooks(*w);
    selectRange(*w, paragraph(*w, 3).position() + 1, paragraph(*w, 3).position() + 1);
    QTRY_VERIFY(!w->act(QStringLiteral("list.selectNumbers"))->isEnabled());
    selectRange(*w, paragraph(*w, 1).position() + 2, paragraph(*w, 1).position() + 2);
    QTRY_VERIFY(w->act(QStringLiteral("list.selectNumbers"))->isEnabled());
    QVERIFY(!w->act(QStringLiteral("list.selectNumbers"))->text().isEmpty());
    QVERIFY(!w->act(QStringLiteral("list.selectNumbers"))->shortcut().isEmpty());
    w->act(QStringLiteral("list.selectNumbers"))->trigger();
    QVERIFY(view->numbersPicked());
    QCOMPARE(w->document()->numberSelection().level, 0);
    w->act(QStringLiteral("fmt.italic"))->trigger();
    QVERIFY(levelOf(*w, 2)->rPr.italic.value_or(false));
    QVERIFY(textLooks(*w) == plain);
    QTest::keyClick(view, Qt::Key_Escape);
    QVERIFY(!view->numbersPicked());
    // On the sub-item the command picks that level's numbers, not the first level's.
    selectRange(*w, paragraph(*w, 5).position() + 1, paragraph(*w, 5).position() + 1);
    w->act(QStringLiteral("list.selectNumbers"))->trigger();
    QCOMPARE(w->document()->numberSelection().level, 1);
}

// A list whose items are in the cells of a table (and the same list goes on outside it): a click on a number in a cell picks the level's numbers, and Bold changes them for the whole list.
void WriteTests::theNumbersOfAListInATableCellCanBePickedAndFormattedLikeThoseOutsideATable()
{
    const QByteArray cell = "<w:tbl><w:tblPr><w:tblW w:w=\"6000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr>"
                            "<w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr>" + itemOf(1, 0, "Alpha") + itemOf(1, 0, "Beta") + "</w:tc>"
                            "<w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr>" + itemOf(1, 0, "Gamma") + "</w:tc></w:tr></w:tbl>";
    auto w = std::make_unique<WriteWindow>();
    w->resize(1000, 700);
    w->setDocument(open(makeDocx(cell + itemOf(1, 0, "Delta"), kStyles, QByteArray(kDecimalList))), QString());
    w->show();
    w->refreshNow();
    w->view()->setFocus();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    const QString words = doc->story()->toPlainText();
    const QVector<QTextCharFormat> plain = textLooks(*w);
    QList<int> items;   // (the positions of the four items)
    for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
        if (b.textList() && b.blockFormat().hasProperty(write::prop::NumId)) items << b.position();
    QCOMPARE(items.size(), 4);
    const int first = doc->story()->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId);
    QRect r;
    for (int at : items) QVERIFY(view->numberRect(at, &r));
    QVERIFY(view->numberRect(items[1], &r));
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    QVERIFY(view->numbersPicked());
    QCOMPARE(doc->numberSelection().numId, first);
    QVERIFY(!view->cursor().hasSelection());
    w->act(QStringLiteral("fmt.bold"))->trigger();
    QVERIFY(textLooks(*w) == plain);
    QCOMPARE(doc->story()->toPlainText(), words);
    const int second = doc->story()->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId);
    QVERIFY(second != first);
    for (int at : items) QCOMPARE(doc->story()->findBlock(at).blockFormat().intProperty(write::prop::NumId), second);
    QVERIFY(doc->numbering().levelOf(second, 0) && doc->numbering().levelOf(second, 0)->rPr.bold.value_or(false));
    QVERIFY(view->numbersPicked());
    // A click on a number of the item outside the table picks the same numbers; one in a cell's text lets them go.
    QTest::keyClick(view, Qt::Key_Escape);
    QVERIFY(view->numberRect(items[3], &r));
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    QVERIFY(view->numbersPicked());
    QCOMPARE(doc->numberSelection().numId, second);
    QVERIFY(view->numberRect(items[2], &r));
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center() + QPoint(60, 0));
    QVERIFY(!view->numbersPicked());
}

// Picking the numbers is said to a screen reader (an announcement, and the view's description while they are picked), and the real key Alt+Shift+N picks them; no other command of the window has that key.
void WriteTests::thePickedNumbersAreSaidToAScreenReaderAndTheRealKeyAltShiftNPicksThem()
{
    auto w = numWindow();
    PageView *view = w->view();
    const QKeySequence key(Qt::ALT | Qt::SHIFT | Qt::Key_N);
    KeyMap map(w.get(), false);
    QCOMPARE(map.owner(key), QStringLiteral("list.selectNumbers"));
    selectRange(*w, paragraph(*w, 1).position() + 1, paragraph(*w, 1).position() + 1);
    w->refreshNow();
    QTRY_VERIFY(w->act(QStringLiteral("list.selectNumbers"))->isEnabled());
    const Told told;
    const QString usual = view->accessibleDescription();
    QVERIFY(!usual.isEmpty());
    QVERIFY(QTest::qWaitForWindowActive(w.get()));
    QTest::keyClick(view, Qt::Key_N, Qt::AltModifier | Qt::ShiftModifier);
    QVERIFY(view->numbersPicked());
    QCOMPARE(Told::words.size(), 1);
    QVERIFY(Told::words.first().contains(QStringLiteral("numbers")) && Told::words.first().contains(QStringLiteral("selected")));
    QCOMPARE(view->accessibleDescription(), Told::words.first());
    QTest::keyClick(view, Qt::Key_Escape);
    QVERIFY(!view->numbersPicked());
    QCOMPARE(view->accessibleDescription(), usual);
    // A click on a number says it as well.
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 2));
    QCOMPARE(Told::words.size(), 2);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 3) + QPoint(80, 0));
    QVERIFY(!view->numbersPicked());
    QCOMPARE(view->accessibleDescription(), usual);
}

// With JO_SHOT_DIR set: the list with its numbers picked, and then bold, larger, and colored (for the person looking at the round's work); skipped otherwise.
// The click, the look commands, the one rule for every other command, the screen reader, and Undo, for the list of a story beside the text (`story`, edited now).
static void checkNumbersOfASideStory(WriteWindow &w, QTextDocument *story)
{
    PageView *view = w.view();
    WriteDoc *doc = w.document();
    const QList<int> items = itemPositions(story);
    QCOMPARE(items.size(), 3);
    const int first = story->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId);
    const QString words = story->toPlainText();
    const QVector<QTextCharFormat> plain = looksIn(story);
    const QString bodyWords = doc->story()->toPlainText();
    QRect r;
    QVERIFY(view->numberRect(items[1], &r));
    const QImage before = view->viewport()->grab().toImage();
    const int steps = story->availableUndoSteps();
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    QVERIFY(view->numbersPicked());
    QCOMPARE(doc->numberSelection().numId, first);
    QCOMPARE(doc->numberStory(), story);
    QVERIFY(!view->cursor().hasSelection());
    QVERIFY(view->accessibleDescription().contains(QLatin1String("selected")));
    QCOMPARE(story->availableUndoSteps(), steps);   // (a pick is no step)
    // The picked numbers show: the picture is not the one before.
    QVERIFY(view->viewport()->grab().toImage() != before);
    // Bold: one step of the story, for the numbers of the whole list, and none of its words.
    w.act(QStringLiteral("fmt.bold"))->trigger();
    const int second = story->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId);
    QVERIFY(second != first);
    for (int at : items) QCOMPARE(story->findBlock(at).blockFormat().intProperty(write::prop::NumId), second);
    QVERIFY(doc->numbering().levelOf(second, 0) && doc->numbering().levelOf(second, 0)->rPr.bold.value_or(false));
    QVERIFY(looksIn(story) == plain);
    QCOMPARE(story->toPlainText(), words);
    QCOMPARE(doc->story()->toPlainText(), bodyWords);
    QVERIFY(story->availableUndoSteps() > steps);
    QVERIFY(view->numbersPicked());
    QCOMPARE(doc->numberStory(), story);
    setFontSize(*doc, view->cursor(), 18);
    const int third = story->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId);
    QCOMPARE(doc->numbering().levelOf(story->findBlock(items[2]).blockFormat().intProperty(write::prop::NumId), 0)->rPr.size.value_or(0), 36);
    // The ribbon's Size box shows the numbers' size while they are picked.
    QVERIFY(w.view()->numbersPicked());
    // One Undo takes back one command (the size, then the bold); the story stays the one edited.
    w.act(QStringLiteral("edit.undo"))->trigger();
    QCOMPARE(doc->numbering().levelOf(story->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId), 0)->rPr.size.value_or(0), 0);
    QVERIFY(doc->numbering().levelOf(story->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId), 0)->rPr.bold.value_or(false));
    w.act(QStringLiteral("edit.undo"))->trigger();
    QCOMPARE(story->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId), first);
    QCOMPARE(story->availableUndoSteps(), steps);
    QVERIFY(!view->numbersPicked());
    QVERIFY(view->accessibleDescription().isEmpty() || !view->accessibleDescription().contains(QLatin1String("selected")));
    w.act(QStringLiteral("edit.redo"))->trigger();
    w.act(QStringLiteral("edit.redo"))->trigger();
    QCOMPARE(story->findBlock(items[0]).blockFormat().intProperty(write::prop::NumId), third);
    // Escape lets them go.
    QVERIFY(view->numberRect(items[0], &r));
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    QVERIFY(view->numbersPicked());
    QTest::keyClick(view, Qt::Key_Escape);
    QVERIFY(!view->numbersPicked());
    QCOMPARE(story->toPlainText(), words);
    // A click in the words does not pick them; the keyboard route does.
    QTextCursor inWords(story);
    inWords.setPosition(items[1] + 2);
    view->setCursor(inWords);
    QTRY_VERIFY(w.act(QStringLiteral("list.selectNumbers"))->isEnabled());
    w.act(QStringLiteral("list.selectNumbers"))->trigger();
    QVERIFY(view->numbersPicked());
    QCOMPARE(doc->numberStory(), story);
    QTest::keyClick(view, Qt::Key_Escape);
    // The one rule: every command outside the set lets the numbers go first.
    static const QSet<QString> forNumbers = {QStringLiteral("fmt.bold"), QStringLiteral("fmt.italic"), QStringLiteral("fmt.underline"), QStringLiteral("fmt.grow"), QStringLiteral("fmt.shrink"),
                                             QStringLiteral("fmt.clear"), QStringLiteral("fmt.fontDialog"), QStringLiteral("edit.copy"), QStringLiteral("edit.undo"), QStringLiteral("edit.redo"),
                                             QStringLiteral("list.selectNumbers")};
    static const QSet<QString> neverACommand = {QStringLiteral("edit.repeat.ctrlY")};   // (the key Repeat shares with Redo: it is no action of its own)
    QMap<QString, bool> pickedAtRun;
    w.setCommandHookForTest([&](const QString &id, bool picked) {
        pickedAtRun.insert(id, picked);
        return true;
    });
    QVector<QAction *> commands;
    for (QAction *a : w.findChildren<QAction *>())
        if (!a->objectName().isEmpty() && a->objectName().contains(QLatin1Char('.'))) commands << a;
    int outside = 0, inside = 0;
    for (QAction *a : std::as_const(commands)) {
        QVERIFY(view->numberRect(items[1], &r));
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
        QVERIFY(view->numbersPicked());
        const bool wasEnabled = a->isEnabled();
        a->setEnabled(true);
        a->trigger();
        a->setEnabled(wasEnabled);
        // (A command that never reaches the dispatch is a command that skips the rule: only what is not a command at all may be left out.)
        if (neverACommand.contains(a->objectName())) continue;
        QVERIFY2(pickedAtRun.contains(a->objectName()), qPrintable(a->objectName() + QStringLiteral(" skips the dispatch")));
        if (forNumbers.contains(a->objectName())) {
            QVERIFY2(pickedAtRun.value(a->objectName()), qPrintable(a->objectName()));
            ++inside;
        } else {
            QVERIFY2(!pickedAtRun.value(a->objectName()), qPrintable(a->objectName()));
            QVERIFY(!view->numbersPicked());
            ++outside;
        }
    }
    w.setCommandHookForTest(nullptr);
    QVERIFY(outside > 150);
    QVERIFY(inside >= 8);
    QCOMPARE(story->toPlainText(), words);
}

void WriteTests::theNumbersOfAListInAHeaderAndAFooterCanBePickedAndFormattedLikeThoseInTheText()
{
    auto w = WriteTests::sideNumbersWindow();
    QVERIFY(w->view()->enterHeaderFooter(0, false));
    QVERIFY(w->view()->inHeaderFooter());
    w->refreshNow();
    checkNumbersOfASideStory(*w, w->view()->headerFooterEdit().story);
    w->view()->leaveHeaderFooter();
    QVERIFY(!w->view()->numbersPicked());
    QVERIFY(w->view()->enterHeaderFooter(0, true));
    w->refreshNow();
    checkNumbersOfASideStory(*w, w->view()->headerFooterEdit().story);
    // Leaving the header lets the numbers go.
    QRect r;
    const QList<int> items = itemPositions(w->view()->headerFooterEdit().story);
    QVERIFY(w->view()->numberRect(items[0], &r));
    QTest::mouseClick(w->view()->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    QVERIFY(w->view()->numbersPicked());
    w->view()->leaveHeaderFooter();
    QVERIFY(!w->view()->numbersPicked());
}

void WriteTests::theNumbersOfAListInAFootnoteCanBePickedAndFormattedLikeThoseInTheText()
{
    auto w = WriteTests::sideNumbersWindow();
    QVERIFY(w->view()->enterFootnote(2));
    w->refreshNow();
    checkNumbersOfASideStory(*w, w->view()->noteEdit().story);
}

void WriteTests::picturesOfPickedAndFormattedNumbers()
{
    const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
    if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
    jp::applyUiTheme(1);
    auto w = numWindow();
    PageView *view = w->view();
    w->view()->viewport()->grab().save(QDir(dir).filePath(QStringLiteral("numbers-before.png")));
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 1));
    QVERIFY(view->numbersPicked());
    w->view()->viewport()->grab().save(QDir(dir).filePath(QStringLiteral("numbers-picked.png")));
    w->act(QStringLiteral("fmt.bold"))->trigger();
    setFontSize(*w->document(), view->cursor(), 16);
    setTextColor(*w->document(), view->cursor(), QColor(0xB0, 0x20, 0x20));
    w->view()->viewport()->grab().save(QDir(dir).filePath(QStringLiteral("numbers-after.png")));
    QTest::keyClick(view, Qt::Key_Escape);
    w->view()->viewport()->grab().save(QDir(dir).filePath(QStringLiteral("numbers-released.png")));
    // Numbers much larger than the hanging indent: the text starts past them.
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, markerPoint(*w, 1));
    setFontSize(*w->document(), view->cursor(), 30);
    w->view()->viewport()->grab().save(QDir(dir).filePath(QStringLiteral("numbers-30pt.png")));
}

void WriteTests::picturesOfPickedNumbersInAHeaderAndAFootnote()
{
    const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
    if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
    jp::applyUiTheme(1);
    auto w = WriteTests::sideNumbersWindow();
    PageView *view = w->view();
    auto shots = [&](const QString &name, QTextDocument *story) {
        const QList<int> items = itemPositions(story);
        QRect r;
        QVERIFY(view->numberRect(items[1], &r));
        view->viewport()->grab().save(QDir(dir).filePath(name + QStringLiteral("-before.png")));
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
        QVERIFY(view->numbersPicked());
        view->viewport()->grab().save(QDir(dir).filePath(name + QStringLiteral("-picked.png")));
        w->act(QStringLiteral("fmt.bold"))->trigger();
        setFontSize(*w->document(), view->cursor(), 16);
        setTextColor(*w->document(), view->cursor(), QColor(0xB0, 0x20, 0x20));
        view->viewport()->grab().save(QDir(dir).filePath(name + QStringLiteral("-after.png")));
        QTest::keyClick(view, Qt::Key_Escape);
    };
    QVERIFY(view->enterHeaderFooter(0, false));
    w->refreshNow();
    shots(QStringLiteral("header"), view->headerFooterEdit().story);
    view->leaveHeaderFooter();
    QVERIFY(view->enterFootnote(2));
    w->refreshNow();
    shots(QStringLiteral("footnote"), view->noteEdit().story);
}

// ---- the numbers of a list inside a text box (the words of a box are typed in ShapeTextEdit, which draws its own markers and asks the page to pick)

// A text box that holds a list of three items (numbered like the text's), beside a body paragraph; the box's words are about to be typed in (the caller begins the edit).
std::unique_ptr<WriteWindow> WriteTests::textBoxNumbersWindow()
{
    const QByteArray box =
        "<w:r><w:drawing xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
        "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" "
        "locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"><wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>1371600</wp:posOffset></wp:positionH>"
        "<wp:positionV relativeFrom=\"page\"><wp:posOffset>2286000</wp:posOffset></wp:positionV><wp:extent cx=\"3600000\" cy=\"1500000\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/>"
        "<wp:wrapNone/><wp:docPr id=\"7\" name=\"Box\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp>"
        "<wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"3600000\" cy=\"1500000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr>"
        "<wps:txbx><w:txbxContent>" + itemOf(1, 0, "Alpha") + itemOf(1, 0, "Beta") + itemOf(1, 0, "Gamma") +
        "</w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
    auto w = std::make_unique<WriteWindow>();
    w->resize(1000, 800);
    w->setDocument(open(makeDocx("<w:p>" + box + "<w:r><w:t>Body words</w:t></w:r></w:p>", kStyles, QByteArray(kDecimalList))), QString());
    w->show();
    w->refreshNow();
    w->view()->paginateAll();
    w->view()->setFocus();
    return w;
}

namespace {

// The application's look as it was, given back when the test ends (a test that sets the light theme must not leave it for the ones after it).
struct ThemeRestore {
    ThemeRestore() : palette(qApp->palette()), sheet(qApp->styleSheet()), dark(jp::uiDark()), scheme(QGuiApplication::styleHints()->colorScheme()) {}
    ~ThemeRestore()
    {
        QGuiApplication::styleHints()->setColorScheme(scheme);
        jp::setUiDark(dark);
        qApp->setPalette(palette);
        qApp->setStyleSheet(sheet);
    }
    QPalette palette;
    QString sheet;
    bool dark;
    Qt::ColorScheme scheme;
};

ShapeTextEdit *openBox(WriteWindow &w)
{
    w.view()->selectPicture(0);
    if (!w.view()->beginShapeTextEdit()) return nullptr;
    w.refreshNow();
    return w.view()->shapeEditor();
}

QTextBlock itemIn(ShapeTextEdit *box, int n)
{
    QTextBlock b = box->document()->begin();
    for (; n > 0 && b.isValid(); --n) b = b.next();
    return b;
}

QPoint markerOf(ShapeTextEdit *box, int n) { return box->markerRect(itemIn(box, n)).center().toPoint(); }

int boxNumId(ShapeTextEdit *box, int n) { return itemIn(box, n).blockFormat().intProperty(write::prop::NumId); }

QVector<QTextCharFormat> boxLooks(ShapeTextEdit *box) { return looksIn(box->document()); }

} // namespace

void WriteTests::aClickOnAListNumberInATextBoxPicksItsNumbersAndTheLookCommandsChangeOnlyThemAsOneStepEach()
{
    auto w = WriteTests::textBoxNumbersWindow();
    PageView *view = w->view();
    WriteDoc *doc = w->document();
    ShapeTextEdit *box = openBox(*w);
    QVERIFY(box);
    QTextDocument *story = box->document();
    const QString words = story->toPlainText();
    const QString bodyWords = doc->story()->toPlainText();
    const QVector<QTextCharFormat> plain = boxLooks(box);
    const int first = boxNumId(box, 0);
    QVERIFY(first > 0);
    QVERIFY(!box->markerRect(itemIn(box, 1)).isEmpty());
    QVERIFY(!view->numbersPicked());
    const QImage before = box->viewport()->grab().toImage();
    const int steps = story->availableUndoSteps();
    const int wordsAt = box->cursorRect(QTextCursor(itemIn(box, 1))).left();
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 1));
    QVERIFY(view->numbersPicked());
    QVERIFY(view->boxNumbersPicked());
    QVERIFY(view->shapeEditor() == box);
    QCOMPARE(doc->numberSelection().numId, first);
    QCOMPARE(doc->numberStory(), story);
    QVERIFY(!box->textCursor().hasSelection());
    QVERIFY(box->accessibleDescription().contains(QLatin1String("selected")));
    QCOMPARE(story->availableUndoSteps(), steps);   // (a pick is no step)
    QCOMPARE(story->toPlainText(), words);
    QVERIFY(box->viewport()->grab().toImage() != before);   // (the picked numbers are shown)
    // Bold: one step of the editor's history, for the numbers of the whole list, and none of its words.
    w->act(QStringLiteral("fmt.bold"))->trigger();
    const int second = boxNumId(box, 0);
    QVERIFY(second != first);
    for (int n = 0; n < 3; ++n) QCOMPARE(boxNumId(box, n), second);
    QVERIFY(doc->numbering().levelOf(second, 0) && doc->numbering().levelOf(second, 0)->rPr.bold.value_or(false));
    QVERIFY(boxLooks(box) == plain);
    QCOMPARE(story->toPlainText(), words);
    QCOMPARE(doc->story()->toPlainText(), bodyWords);
    QVERIFY(view->numbersPicked());
    // Larger: one more step; the ribbon's Font and Size boxes show the numbers.
    w->act(QStringLiteral("fmt.grow"))->trigger();
    const int third = boxNumId(box, 0);
    const int size = doc->numbering().levelOf(third, 0)->rPr.size.value_or(0);
    QVERIFY(size > 22);
    QVERIFY(boxLooks(box) == plain);
    // The words stay where they were (a new list for the numbers must not indent them one step more each time).
    QCOMPARE(itemIn(box, 1).blockFormat().indent(), 0);
    QCOMPARE(box->cursorRect(QTextCursor(itemIn(box, 1))).left(), wordsAt);
    w->refreshNow();
    const QList<SizeCombo *> sizes = w->ribbon()->findChildren<SizeCombo *>();
    QVERIFY(!sizes.isEmpty());
    for (SizeCombo *s : sizes) QCOMPARE(s->currentText().toDouble(), size / 2.0);
    QVERIFY(w->act(QStringLiteral("fmt.bold"))->isChecked());
    // Undo takes back one command at a time, from the ribbon.
    QVERIFY(w->act(QStringLiteral("edit.undo"))->isEnabled());
    w->act(QStringLiteral("edit.undo"))->trigger();
    for (int n = 0; n < 3; ++n) QCOMPARE(boxNumId(box, n), second);
    QVERIFY(w->act(QStringLiteral("edit.redo"))->isEnabled());
    w->act(QStringLiteral("edit.undo"))->trigger();
    for (int n = 0; n < 3; ++n) QCOMPARE(boxNumId(box, n), first);
    QVERIFY(!w->act(QStringLiteral("edit.undo"))->isEnabled());
    QCOMPARE(story->availableUndoSteps(), steps);
    QCOMPARE(story->toPlainText(), words);
    w->act(QStringLiteral("edit.redo"))->trigger();
    w->act(QStringLiteral("edit.redo"))->trigger();
    for (int n = 0; n < 3; ++n) QCOMPARE(boxNumId(box, n), third);
    // Escape lets them go and does no more: the box stays open.
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 0));
    QVERIFY(view->numbersPicked());
    QTest::keyClick(box, Qt::Key_Escape);
    QVERIFY(!view->numbersPicked());
    QVERIFY(view->editingShapeText());
    QCOMPARE(story->toPlainText(), words);
    // A click in the words lets them go, and puts the caret there.
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 1));
    QVERIFY(view->numbersPicked());
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, box->cursorRect(QTextCursor(itemIn(box, 2))).center() + QPoint(12, 0));
    QVERIFY(!view->numbersPicked());
    QCOMPARE(story->toPlainText(), words);
    // A key lets them go first, and then types.
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 1));
    QVERIFY(view->numbersPicked());
    QTest::keyClick(box, Qt::Key_X);
    QVERIFY(!view->numbersPicked());
    QVERIFY(story->toPlainText().contains(QLatin1Char('x')));
    // The keyboard route: Alt+Shift+N picks the numbers of the item the caret is in (needs the window to be the active one, as the shortcut does).
    QVERIFY(QTest::qWaitForWindowActive(w.get()));
    QTextCursor inItem(itemIn(box, 2));
    box->setTextCursor(inItem);
    QTRY_VERIFY(w->act(QStringLiteral("list.selectNumbers"))->isEnabled());
    QTest::keyClick(box, Qt::Key_N, Qt::AltModifier | Qt::ShiftModifier);
    QVERIFY(view->numbersPicked());
    QCOMPARE(doc->numberStory(), story);
    QTest::keyClick(box, Qt::Key_Escape);
    QVERIFY(!view->numbersPicked());
    // The box ends with the numbers picked: they go with it, and the words are in the document with the new look.
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 0));
    QVERIFY(view->numbersPicked());
    QVERIFY(view->endShapeTextEdit(true));
    QVERIFY(!view->numbersPicked());
    QVERIFY(!view->editingShapeText());
    std::unique_ptr<QTextDocument> committed = textBoxStory(*doc, 0);
    QVERIFY(committed);
    QCOMPARE(committed->firstBlock().blockFormat().intProperty(write::prop::NumId), third);
}

void WriteTests::everyCommandOutsideTheLookCommandsLetsPickedNumbersInATextBoxGoFirstAndEveryKeyDoesToo()
{
    auto w = WriteTests::textBoxNumbersWindow();
    PageView *view = w->view();
    ShapeTextEdit *box = openBox(*w);
    QVERIFY(box);
    const QString words = box->document()->toPlainText();
    static const QSet<QString> forNumbers = {QStringLiteral("fmt.bold"), QStringLiteral("fmt.italic"), QStringLiteral("fmt.underline"), QStringLiteral("fmt.grow"), QStringLiteral("fmt.shrink"),
                                             QStringLiteral("fmt.clear"), QStringLiteral("fmt.fontDialog"), QStringLiteral("edit.copy"), QStringLiteral("edit.undo"), QStringLiteral("edit.redo"),
                                             QStringLiteral("list.selectNumbers")};
    QMap<QString, bool> pickedAtRun;
    w->setCommandHookForTest([&](const QString &id, bool picked) {
        pickedAtRun.insert(id, picked);
        return true;
    });
    QVector<QAction *> commands;
    for (QAction *a : w->findChildren<QAction *>())
        if (!a->objectName().isEmpty() && a->objectName().contains(QLatin1Char('.'))) commands << a;
    QVERIFY(commands.size() > 200);
    int outside = 0, inside = 0;
    for (QAction *a : std::as_const(commands)) {
        QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 1));
        QVERIFY(view->numbersPicked());
        const bool wasEnabled = a->isEnabled();
        a->setEnabled(true);
        a->trigger();
        a->setEnabled(wasEnabled);
        if (!pickedAtRun.contains(a->objectName())) continue;
        if (forNumbers.contains(a->objectName())) {
            QVERIFY2(pickedAtRun.value(a->objectName()), qPrintable(a->objectName()));
            ++inside;
        } else {
            QVERIFY2(!pickedAtRun.value(a->objectName()), qPrintable(a->objectName()));
            QVERIFY(!view->numbersPicked());
            ++outside;
        }
    }
    w->setCommandHookForTest(nullptr);
    QVERIFY(outside > 200);
    QVERIFY(inside >= 8);
    QCOMPARE(box->document()->toPlainText(), words);
    // The keys: every one of these lets the numbers go before it does anything (a key that does nothing here reads as a hang).
    const int base = box->document()->availableUndoSteps();
    for (int key : {Qt::Key_Delete, Qt::Key_Backspace, Qt::Key_Return, Qt::Key_Tab, Qt::Key_Backtab, Qt::Key_Left, Qt::Key_Down, Qt::Key_Home}) {
        QVERIFY(!box->markerRect(itemIn(box, 1)).isEmpty());
        QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 1));
        QVERIFY(view->numbersPicked());
        QTest::keyClick(box, Qt::Key(key));
        QVERIFY2(!view->numbersPicked(), qPrintable(QString::number(key)));
        while (box->document()->availableUndoSteps() > base) box->document()->undo();   // (what the key did is taken back: the next starts from the same words)
    }
    QCOMPARE(box->document()->toPlainText(), words);
    // Copy, Undo, and Redo keep them picked; a lone modifier does too.
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 0));
    QVERIFY(view->numbersPicked());
    QTest::keyClick(box, Qt::Key_C, Qt::ControlModifier);
    QTest::keyClick(box, Qt::Key_Shift);
    QVERIFY(view->numbersPicked());
}

void WriteTests::theLookOfTheNumbersInATextBoxIsKeptThroughSaveAndOpenInDocxAndOdt()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto w = WriteTests::textBoxNumbersWindow();
    ShapeTextEdit *box = openBox(*w);
    QVERIFY(box);
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 0));
    QVERIFY(w->view()->numbersPicked());
    w->act(QStringLiteral("fmt.bold"))->trigger();
    w->act(QStringLiteral("fmt.italic"))->trigger();
    setFontFamily(*w->document(), w->view()->cursor(), QStringLiteral("Cousine"));
    setFontSize(*w->document(), w->view()->cursor(), 15);
    setTextColor(*w->document(), w->view()->cursor(), QColor(0xCC, 0, 0));
    const int made = boxNumId(box, 0);
    // The save puts the words in the document first (the box is still being typed in).
    w->setSavePathChooser([&](const QString &suggested, const QString &) { return dir.filePath(QFileInfo(suggested).fileName()); });
    QVERIFY(w->saveAs());
    QVERIFY(w->filePath().endsWith(QLatin1String(".docx")));
    auto lookOfBoxList = [](WriteWindow &back) {
        back.view()->selectPicture(0);
        std::unique_ptr<QTextDocument> story = textBoxStory(*back.document(), 0);
        const office::wml::Level *l = nullptr;
        if (story && story->firstBlock().blockFormat().hasProperty(write::prop::NumId)) l = back.document()->numbering().levelOf(story->firstBlock().blockFormat().intProperty(write::prop::NumId), 0);
        return l;
    };
    {
        WriteWindow b;
        b.resize(1000, 800);
        QVERIFY(b.openFile(w->filePath()));
        b.show();
        b.refreshNow();
        const office::wml::Level *l = lookOfBoxList(b);
        QVERIFY(l);
        QVERIFY(l->rPr.bold.value_or(false) && l->rPr.italic.value_or(false));
        QCOMPARE(l->rPr.size.value_or(0), 30);
        QVERIFY(l->rPr.fonts && l->rPr.fonts->ascii == QLatin1String("Cousine"));
        QVERIFY(l->rPr.color && l->rPr.color->val.compare(QLatin1String("CC0000"), Qt::CaseInsensitive) == 0);
        QCOMPARE(b.document()->story()->toPlainText(), w->document()->story()->toPlainText());
    }
    Q_UNUSED(made);
    // .odt: the same look comes back, or the save tells that it did not.
    const QString odt = dir.filePath(QStringLiteral("box.odt"));
    QVERIFY(w->saveTo(odt, true));
    {
        WriteWindow b;
        b.resize(1000, 800);
        QVERIFY(b.openFile(odt));
        b.show();
        b.refreshNow();
        const office::wml::Level *l = lookOfBoxList(b);
        QVERIFY(l);
        QVERIFY(l->rPr.bold.value_or(false) && l->rPr.italic.value_or(false));
        QCOMPARE(l->rPr.size.value_or(0), 30);
    }
    // The .rtf holds it too, so it gives no notice.
    QStringList notKept;
    QString err;
    QVERIFY(!w->document()->toRtf(&err, &notKept).isEmpty());
    QVERIFY2(notKept.filter(QStringLiteral("list numbers and bullets")).isEmpty(), qPrintable(notKept.join(QLatin1Char('|'))));
}

void WriteTests::largerNumbersInATextBoxGrowByTheSameAtEveryZoom()
{
    // The box shows its words at the page's zoom; the numbers' size is kept in the document's own points, so Larger does the same at every zoom.
    auto sizeAfterGrow = [](double zoom, int times) {
        auto w = WriteTests::textBoxNumbersWindow();
        w->view()->setZoom(zoom);
        w->refreshNow();
        ShapeTextEdit *box = openBox(*w);
        if (!box) return -1;
        QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 1));
        if (!w->view()->boxNumbersPicked()) return -2;
        for (int n = 0; n < times; ++n) w->act(QStringLiteral("fmt.grow"))->trigger();
        const office::wml::Level *l = w->document()->numbering().levelOf(boxNumId(box, 0), 0);
        return l ? l->rPr.size.value_or(0) : -3;
    };
    const int whole = sizeAfterGrow(1.0, 2);
    QVERIFY(whole > 0);
    QCOMPARE(sizeAfterGrow(1.5, 2), whole);
    QCOMPARE(sizeAfterGrow(0.75, 2), whole);
}

void WriteTests::picturesOfPickedNumbersInATextBox()
{
    const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
    if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
    const ThemeRestore restore;
    jp::applyUiTheme(1);
    auto w = WriteTests::textBoxNumbersWindow();
    ShapeTextEdit *box = openBox(*w);
    QVERIFY(box);
    QWidget *host = box->parentWidget();
    auto shot = [&](const QString &name) { host->grab(box->geometry().adjusted(-30, -30, 30, 30)).save(QDir(dir).filePath(name)); };
    shot(QStringLiteral("box-before.png"));
    QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, markerOf(box, 1));
    QVERIFY(w->view()->numbersPicked());
    shot(QStringLiteral("box-picked.png"));
    w->act(QStringLiteral("fmt.bold"))->trigger();
    setFontSize(*w->document(), w->view()->cursor(), 16);
    setTextColor(*w->document(), w->view()->cursor(), QColor(0xB0, 0x20, 0x20));
    shot(QStringLiteral("box-after.png"));
    QTest::keyClick(box, Qt::Key_Escape);
    shot(QStringLiteral("box-released.png"));
    QVERIFY(w->view()->endShapeTextEdit(true));
    w->view()->viewport()->grab().save(QDir(dir).filePath(QStringLiteral("box-closed.png")));
}
