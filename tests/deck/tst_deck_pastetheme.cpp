// JeffDeck's tests of pasting objects and text copied in another presentation: the destination's theme (the default) or the source's (Keep Source Formatting), as one step of Undo.
#include "deckhelpers.h"

#include "text/textprops.h"

#include "../withdialog.h"

#include <QClipboard>
#include <QMimeData>
#include <QTemporaryDir>
#include <QToolButton>

namespace {

const char *const kThemeFormat = "application/x-jeffpub-theme";

// The clipboard as it was, put back when the test ends.
struct ClipboardKept {
    QMimeData *kept = new QMimeData;
    ClipboardKept()
    {
        if (const QMimeData *md = QApplication::clipboard()->mimeData())
            for (const QString &f : md->formats()) kept->setData(f, md->data(f));
    }
    ~ClipboardKept()
    {
        if (kept->formats().isEmpty()) {
            QApplication::clipboard()->clear();
            delete kept;
        } else {
            QApplication::clipboard()->setMimeData(kept);
        }
    }
};

// The format pane is open or shut as the last window left it, in the settings; the tests leave it as they found it.
struct PaneGuard {
    PaneGuard() : was(Settings::get().value(QStringLiteral("view/formatPane"), false)) { Settings::get().setValue(QStringLiteral("view/formatPane"), false); }
    ~PaneGuard() { Settings::get().setValue(QStringLiteral("view/formatPane"), was); }
    QVariant was;
};

// A shape with a fill, a line, and two runs of words: the first follows the theme (color Accent3, the heading font), the second is set outright.
std::shared_ptr<ShapeItem> themedShape(Editor *ed, const QRectF &where)
{
    auto s = std::make_shared<ShapeItem>();
    s->rect = where;
    s->fill = Fill::solid(ColorRef::scheme(Accent1));
    s->stroke = Stroke::line(ColorRef::scheme(Accent2, 40), 2);
    s->storyId = ed->doc()->createStory();
    QTextCursor c(ed->doc()->storyDoc(s->storyId));
    QTextCharFormat theme;
    theme.setProperty(tp::ColorRefP, ColorRef::scheme(Accent3).toString());
    theme.setProperty(tp::ThemeFont, QStringLiteral("major"));
    c.insertText(QStringLiteral("Theme"), theme);
    QTextCharFormat direct;
    direct.setProperty(tp::ColorRefP, ColorRef::rgb(QColor(10, 20, 30)).toString());
    direct.setForeground(QBrush(QColor(10, 20, 30)));
    direct.setFontFamilies(QStringList{QStringLiteral("Courier New")});
    c.insertText(QStringLiteral("Direct"), direct);
    return s;
}

QColor shown(const Document &d, const ColorRef &c) { return c.resolve(d.colors); }

// What the run at `at` is shown in, and its font.
QColor runColorIn(const Document &d, const QTextDocument *story, int at)
{
    QTextCursor c(const_cast<QTextDocument *>(story));
    c.setPosition(at + 1);
    return ColorRef::fromString(c.charFormat().stringProperty(tp::ColorRefP)).resolve(d.colors);
}
QString runFontIn(const Document &d, const QTextDocument *story, int at)
{
    QTextCursor c(const_cast<QTextDocument *>(story));
    c.setPosition(at + 1);
    const QTextCharFormat f = c.charFormat();
    if (f.hasProperty(QTextFormat::FontFamilies)) return f.fontFamilies().toStringList().value(0);
    return f.stringProperty(tp::ThemeFont) == QLatin1String("major") ? d.fonts.heading : d.fonts.body;
}
QColor runColor(const Document &d, const QString &story, int at) { return runColorIn(d, d.storyDoc(story), at); }
QString runFont(const Document &d, const QString &story, int at) { return runFontIn(d, d.storyDoc(story), at); }
bool follows(const Document &d, const QString &story, int at)
{
    QTextCursor c(d.storyDoc(story));
    c.setPosition(at + 1);
    return ColorRef::fromString(c.charFormat().stringProperty(tp::ColorRefP)).kind() == ColorRef::Scheme && c.charFormat().hasProperty(tp::ThemeFont);
}

QToolButton *buttonOf(DeckWindow &w) { return w.canvas()->viewport()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton")); }

// The names of the choices the Paste Options button offers now.
void offered(DeckWindow &w, QStringList *names = nullptr)
{
    QTRY_VERIFY_WITH_TIMEOUT(buttonOf(w) && buttonOf(w)->isVisible(), 5000);
    QMenu *menu = buttonOf(w)->menu();
    menu->popup(buttonOf(w)->mapToGlobal(QPoint(0, buttonOf(w)->height())));
    QTRY_VERIFY_WITH_TIMEOUT(menu->isVisible(), 5000);
    if (names)
        for (QAction *a : menu->actions()) *names << a->objectName();
    menu->close();
}

void choose(DeckWindow &w, const QString &name)
{
    QMenu *menu = buttonOf(w)->menu();
    menu->popup(buttonOf(w)->mapToGlobal(QPoint(0, buttonOf(w)->height())));
    QTRY_VERIFY_WITH_TIMEOUT(menu->isVisible(), 5000);
    QAction *a = menu->findChild<QAction *>(name);
    QVERIFY(a);
    a->trigger();
    menu->close();
}

} // namespace

class DeckPasteThemeTests : public QObject {
    Q_OBJECT

    // Two presentations with different themes; the source holds a shape, a group of two shapes, and a table, all set in its theme.
    struct Pair {
        DeckWindow src, dest;
        QString shapeId, groupId, tableId;
        Pair()
        {
            dest.show();
            QVERIFY2(QTest::qWaitForWindowActive(&dest), "the window did not show");
            src.applyTheme(deck::builtinThemeIndex(QStringLiteral("Granite")), true);
            Editor *ed = src.editor();
            auto shape = themedShape(ed, QRectF(40, 40, 120, 60));
            shapeId = ed->addItem(shape);
            auto a = themedShape(ed, QRectF(200, 40, 100, 50)), b = themedShape(ed, QRectF(320, 40, 100, 50));
            ed->addItem(a);
            ed->addItem(b);
            ed->select(QStringList{a->id, b->id});
            ed->groupSelection();
            groupId = ed->selection().value(0);
            auto table = std::static_pointer_cast<TableItem>(ed->newTable(QRectF(40, 200, 200, 60), 2, 2));
            table->cells[0].fill = Fill::solid(ColorRef::scheme(Accent4));
            table->cells[0].border.top = Stroke::line(ColorRef::scheme(Accent5), 1);
            tableId = ed->addItem(table);
        }
        bool themesDiffer() const { return src.editor()->doc()->colors.c[Accent1] != dest.editor()->doc()->colors.c[Accent1] && src.editor()->doc()->fonts.heading != dest.editor()->doc()->fonts.heading; }
    };

    // Pastes what the source's `id` copied into the destination and returns the pasted object.
    static Item *pasteInto(DeckWindow &from, const QString &id, DeckWindow &to)
    {
        from.editor()->select(id);
        from.editor()->copy();
        const size_t before = to.editor()->surfaceItems().size();
        to.act(QStringLiteral("edit.paste"))->trigger();
        if (to.editor()->surfaceItems().size() != before + 1) return nullptr;
        return to.editor()->surfaceItems().back().get();
    }

private Q_SLOTS:
    // The default between presentations is the destination's theme: the colors and fonts that name the theme follow the destination, and what was set outright stays. Keep Source
    // Formatting writes the source's out; each is one step of Undo, and the choice made after the paste changes the pasted object in place.
    void aShapeTakesTheDestinationThemeOrKeepsTheSource()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        QVERIFY(p.themesDiffer());
        const Document &sd = *p.src.editor()->doc();
        Document &dd = *p.dest.editor()->doc();
        const int steps = p.dest.editor()->undoStack()->count();
        auto *pasted = static_cast<ShapeItem *>(pasteInto(p.src, p.shapeId, p.dest));
        QVERIFY(pasted);
        const size_t count = p.dest.editor()->surfaceItems().size();
        QCOMPARE(p.dest.editor()->undoStack()->count(), steps + 1);
        auto now = [&] { return static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get()); };
        QStringList names;
        offered(p.dest, &names);
        QVERIFY2(names.contains(QStringLiteral("pasteOption4")) && names.contains(QStringLiteral("pasteOption0")), qPrintable(names.join(QLatin1Char(' '))));
        // Use Destination Theme (the default).
        QCOMPARE(now()->fill.color.kind(), ColorRef::Scheme);
        QCOMPARE(shown(dd, now()->fill.color), dd.colors.c[Accent1]);
        QVERIFY(dd.colors.c[Accent1] != sd.colors.c[Accent1]);
        QCOMPARE(shown(dd, now()->stroke.color), shown(dd, ColorRef::scheme(Accent2, 40)));
        QCOMPARE(runColor(dd, now()->storyId, 1), dd.colors.c[Accent3]);
        QCOMPARE(runFont(dd, now()->storyId, 1), dd.fonts.heading);
        QCOMPARE(runColor(dd, now()->storyId, 7), QColor(10, 20, 30));
        QCOMPARE(runFont(dd, now()->storyId, 7), QStringLiteral("Courier New"));
        // Keep Source Formatting: the source's colors and fonts, as direct values.
        choose(p.dest, QStringLiteral("pasteOption0"));
        QCOMPARE(p.dest.editor()->undoStack()->count(), steps + 1);
        QCOMPARE(p.dest.editor()->surfaceItems().size(), count);
        const ShapeItem *kept = static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get());
        QCOMPARE(kept->fill.color.kind(), ColorRef::Rgb);
        QCOMPARE(kept->fill.color.rgbValue(), sd.colors.c[Accent1]);
        QCOMPARE(kept->stroke.color.kind(), ColorRef::Rgb);
        QCOMPARE(kept->stroke.color.rgbValue(), shown(sd, ColorRef::scheme(Accent2, 40)));
        QCOMPARE(runColor(dd, kept->storyId, 1), sd.colors.c[Accent3]);
        QVERIFY(!follows(dd, kept->storyId, 1));
        QCOMPARE(runFont(dd, kept->storyId, 1), sd.fonts.heading);
        QCOMPARE(runColor(dd, kept->storyId, 7), QColor(10, 20, 30));
        QCOMPARE(runFont(dd, kept->storyId, 7), QStringLiteral("Courier New"));
        // One Undo takes the paste back; and back to Use Destination Theme changes the same object in place, still one step.
        choose(p.dest, QStringLiteral("pasteOption4"));
        QCOMPARE(p.dest.editor()->undoStack()->count(), steps + 1);
        const ShapeItem *again = static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get());
        QCOMPARE(again->fill.color.kind(), ColorRef::Scheme);
        QVERIFY(follows(dd, again->storyId, 1));
        p.dest.editor()->undo();
        QCOMPARE(p.dest.editor()->undoStack()->index(), steps);
        QCOMPARE(p.dest.editor()->surfaceItems().size(), count - 1);
    }

    // The same holds for the objects of a group and for the cells of a table.
    void aGroupAndATableFollowTheChoiceToo()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        const Document &sd = *p.src.editor()->doc();
        Document &dd = *p.dest.editor()->doc();
        auto *group = static_cast<GroupItem *>(pasteInto(p.src, p.groupId, p.dest));
        QVERIFY(group);
        QCOMPARE(group->children.size(), size_t(2));
        QCOMPARE(group->children[1]->fill.color.kind(), ColorRef::Scheme);
        choose(p.dest, QStringLiteral("pasteOption0"));
        group = static_cast<GroupItem *>(p.dest.editor()->surfaceItems().back().get());
        for (const auto &child : group->children) {
            QCOMPARE(child->fill.color.kind(), ColorRef::Rgb);
            QCOMPARE(child->fill.color.rgbValue(), sd.colors.c[Accent1]);
            QCOMPARE(runColor(dd, static_cast<ShapeItem *>(child.get())->storyId, 1), sd.colors.c[Accent3]);
        }
        p.dest.editor()->undo();
        auto *table = static_cast<TableItem *>(pasteInto(p.src, p.tableId, p.dest));
        QVERIFY(table);
        QCOMPARE(table->cells[0].fill.color.kind(), ColorRef::Scheme);
        QCOMPARE(table->cells[0].border.top.color.kind(), ColorRef::Scheme);
        choose(p.dest, QStringLiteral("pasteOption0"));
        table = static_cast<TableItem *>(p.dest.editor()->surfaceItems().back().get());
        QCOMPARE(table->cells[0].fill.color.rgbValue(), sd.colors.c[Accent4]);
        QCOMPARE(table->cells[0].border.top.color.rgbValue(), sd.colors.c[Accent5]);
    }

    // Within one presentation nothing changes, and there is no theme to choose between.
    void withinOnePresentationNothingChanges()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        p.src.show();
        QVERIFY(QTest::qWaitForWindowActive(&p.src));
        auto *pasted = static_cast<ShapeItem *>(pasteInto(p.src, p.shapeId, p.src));
        QVERIFY(pasted);
        QCOMPARE(pasted->fill.color.kind(), ColorRef::Scheme);
        QStringList names;
        offered(p.src, &names);
        QVERIFY(!names.contains(QStringLiteral("pasteOption4")));
        choose(p.src, QStringLiteral("pasteOption0"));
        const auto *back = static_cast<ShapeItem *>(p.src.editor()->surfaceItems().back().get());
        QCOMPARE(back->fill.color.kind(), ColorRef::Scheme);
        QVERIFY(follows(*p.src.editor()->doc(), back->storyId, 1));
    }

    // Data without a theme (copied by an older build), or with a theme that is too large or is not one, is pasted as before, and Keep Source Formatting then changes nothing.
    void dataWithoutAUsableThemePastesAsBefore()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        p.src.editor()->select(p.shapeId);
        p.src.editor()->copy();
        const QMimeData *copied = QApplication::clipboard()->mimeData();
        QVERIFY(copied->hasFormat(QLatin1String(kThemeFormat)));
        const QByteArray theme = copied->data(QLatin1String(kThemeFormat));
        QVERIFY(theme.size() < 600);
        QMap<QString, QByteArray> all;
        for (const QString &f : copied->formats()) all.insert(f, copied->data(f));
        const QByteArray padded = theme.left(theme.size() - 1) + QByteArray(9000, ' ') + '}';
        QJsonObject fewColors = QJsonDocument::fromJson(theme).object();
        fewColors["colors"] = QJsonArray{QStringLiteral("#ff0000")};
        const QVector<QByteArray> variants{QByteArray(), padded, QJsonDocument(fewColors).toJson(QJsonDocument::Compact), QByteArrayLiteral("not json")};
        for (const QByteArray &variant : variants) {
            auto *mime = new QMimeData;
            for (auto it = all.cbegin(); it != all.cend(); ++it)
                if (it.key() != QLatin1String(kThemeFormat)) mime->setData(it.key(), it.value());
            if (!variant.isEmpty()) mime->setData(QLatin1String(kThemeFormat), variant);
            QApplication::clipboard()->setMimeData(mime);
            p.dest.act(QStringLiteral("edit.paste"))->trigger();
            auto *pasted = static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get());
            QCOMPARE(pasted->fill.color.kind(), ColorRef::Scheme);
            QStringList names;
        offered(p.dest, &names);
            QVERIFY2(!names.contains(QStringLiteral("pasteOption4")), qPrintable(names.join(QLatin1Char(' '))));
            choose(p.dest, QStringLiteral("pasteOption0"));
            const auto *kept = static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get());
            QCOMPARE(kept->fill.color.kind(), ColorRef::Scheme);
            p.dest.editor()->undo();
        }
        // A font name of a thousand characters is cut short as it is read.
        QJsonObject longName = QJsonDocument::fromJson(theme).object();
        longName["heading"] = QString(1000, QLatin1Char('x'));
        auto *mime = new QMimeData;
        for (auto it = all.cbegin(); it != all.cend(); ++it)
            if (it.key() != QLatin1String(kThemeFormat)) mime->setData(it.key(), it.value());
        mime->setData(QLatin1String(kThemeFormat), QJsonDocument(longName).toJson(QJsonDocument::Compact));
        QApplication::clipboard()->setMimeData(mime);
        p.dest.act(QStringLiteral("edit.paste"))->trigger();
        offered(p.dest);
        choose(p.dest, QStringLiteral("pasteOption0"));
        const auto *kept = static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get());
        QCOMPARE(runFont(*p.dest.editor()->doc(), kept->storyId, 1).size(), 128);
    }

    // Paste Special lists the destination's theme beside the source's when the copy came from another presentation with another theme; each puts the object in as that choice does.
    void pasteSpecialListsBothThemes()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        p.src.editor()->select(p.shapeId);
        p.src.editor()->copy();
        Document &dd = *p.dest.editor()->doc();
        auto choose = [&](int row, int rows) {
            withDialog([&p] { p.dest.act(QStringLiteral("edit.pasteSpecial"))->trigger(); }, QStringLiteral("pasteSpecialDialog"), [row, rows](QDialog *d) {
                auto *list = d->findChild<QListWidget *>(QStringLiteral("pasteSpecialList"));
                QVERIFY(list);
                QCOMPARE(list->count(), rows);
                QCOMPARE(list->item(1)->text(), rows == 4 ? QStringLiteral("Use destination theme") : QStringLiteral("Keep text only (unformatted text)"));
                list->setCurrentRow(row);
            });
        };
        choose(1, 4);
        auto *pasted = static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get());
        QCOMPARE(pasted->fill.color.kind(), ColorRef::Scheme);
        QCOMPARE(shown(dd, pasted->fill.color), dd.colors.c[Accent1]);
        p.dest.editor()->undo();
        choose(0, 4);
        pasted = static_cast<ShapeItem *>(p.dest.editor()->surfaceItems().back().get());
        QCOMPARE(pasted->fill.color.kind(), ColorRef::Rgb);
        QCOMPARE(pasted->fill.color.rgbValue(), p.src.editor()->doc()->colors.c[Accent1]);
        p.dest.editor()->undo();
        // Within one presentation there is no theme to choose.
        p.src.show();
        QVERIFY(QTest::qWaitForWindowActive(&p.src));
        withDialog([&p] { p.src.act(QStringLiteral("edit.pasteSpecial"))->trigger(); }, QStringLiteral("pasteSpecialDialog"), [](QDialog *d) {
            auto *list = d->findChild<QListWidget *>(QStringLiteral("pasteSpecialList"));
            QVERIFY(list);
            QCOMPARE(list->count(), 3);
        });
    }

    // Words copied while typing in a text box carry the source's theme too: pasted into the words of a box here they follow this presentation's theme, or, as Keep Source Formatting, keep the source's.
    void wordsPastedIntoATextBoxFollowTheChoice()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        Editor *src = p.src.editor(), *dest = p.dest.editor();
        src->beginTextEdit(p.shapeId);
        QVERIFY(src->isEditingText());
        src->cursor().select(QTextCursor::Document);
        QVERIFY(src->cursor().hasSelection());
        src->copy();
        QVERIFY(QApplication::clipboard()->mimeData()->hasFormat(QStringLiteral("application/x-jeffpub-text")));
        src->endTextEdit();
        auto box = std::static_pointer_cast<TextItem>(dest->newTextBox(QRectF(40, 40, 300, 60), QStringLiteral("x")));
        const QString boxId = dest->addItem(box);
        p.dest.canvas()->setFocus();
        QTRY_VERIFY(p.dest.canvas()->hasFocus());
        dest->beginTextEdit(boxId);
        QVERIFY(dest->isEditingText());
        dest->cursor().select(QTextCursor::Document);
        const Document &sd = *src->doc();
        Document &dd = *dest->doc();
        // (the words as the open box has them: the box being typed in)
        auto story = [&]() -> QTextDocument * { return dest->isEditingText() ? dest->cursor().document() : dd.storyDoc(static_cast<TextItem *>(dd.item(boxId))->storyId); };
        const int steps = dest->undoStack()->count();
        QVERIFY(dest->isEditingText());
        QVERIFY(p.dest.act(QStringLiteral("edit.paste"))->isEnabled());
        QVERIFY(QApplication::clipboard()->mimeData()->hasFormat(QStringLiteral("application/x-jeffpub-text")));
        p.dest.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(dest->undoStack()->count(), steps + 1);
        QVERIFY2(story()->toPlainText() == QLatin1String("ThemeDirect"), qPrintable(QStringLiteral("editing=%1 text=%2 clip=%3 items=%4").arg(dest->isEditingText()).arg(story()->toPlainText(), QString::fromUtf8(QApplication::clipboard()->mimeData()->data(QStringLiteral("application/x-jeffpub-text"))).left(200)).arg(dest->surfaceItems().size())));
        QCOMPARE(dest->undoStack()->count(), steps + 1);
        QCOMPARE(runColorIn(dd, story(), 1), dd.colors.c[Accent3]);
        QCOMPARE(runFontIn(dd, story(), 1), dd.fonts.heading);
        QStringList names;
        offered(p.dest, &names);
        QVERIFY2(names.contains(QStringLiteral("pasteOption4")), qPrintable(names.join(QLatin1Char(' '))));
        choose(p.dest, QStringLiteral("pasteOption0"));
        QCOMPARE(dest->undoStack()->count(), steps + 1);
        QCOMPARE(story()->toPlainText(), QStringLiteral("ThemeDirect"));
        QCOMPARE(runColorIn(dd, story(), 1), sd.colors.c[Accent3]);
        QCOMPARE(runFontIn(dd, story(), 1), sd.fonts.heading);
        QCOMPARE(runColorIn(dd, story(), 7), QColor(10, 20, 30));
        QCOMPARE(runFontIn(dd, story(), 7), QStringLiteral("Courier New"));
    }

    // Saved as .pptx and opened again, each choice is what it made: the destination's colors and fonts, or the source's.
    void eachChoiceSurvivesSavingAndOpening()
    {
        ClipboardKept keep;
        PaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const bool keepSource : {false, true}) {
            Pair p;
            QVERIFY(pasteInto(p.src, p.shapeId, p.dest));
            offered(p.dest);
            if (keepSource) choose(p.dest, QStringLiteral("pasteOption0"));
            const QString path = dir.filePath(keepSource ? QStringLiteral("keep.pptx") : QStringLiteral("dest.pptx"));
            QVERIFY(p.dest.saveTo(path));
            DeckWindow back;
            QVERIFY(back.openFile(path));
            const Document &bd = *back.editor()->doc();
            const Document &sd = *p.src.editor()->doc();
            const Document &dd = *p.dest.editor()->doc();
            QVERIFY(!bd.pages.isEmpty());
            const Item *found = nullptr;
            QString foundStory;
            QStringList seen;
            for (const auto &page : bd.pages)
                for (const auto &it : page->items) {
                    QString sid;
                    if (it->type() == ItemType::Shape) sid = static_cast<const ShapeItem *>(it.get())->storyId;
                    else if (it->type() == ItemType::Text) sid = static_cast<const TextItem *>(it.get())->storyId;
                    const QTextDocument *story = sid.isEmpty() ? nullptr : bd.storyDoc(sid);
                    seen << QStringLiteral("%1:%2").arg(int(it->type())).arg(story ? story->toPlainText() : QString());
                    if (story && story->toPlainText() == QLatin1String("ThemeDirect")) found = it.get(), foundStory = sid;
                }
            QVERIFY2(found, qPrintable(seen.join(QLatin1Char(' '))));
            QCOMPARE(shown(bd, found->fill.color), keepSource ? sd.colors.c[Accent1] : dd.colors.c[Accent1]);
            QCOMPARE(runColor(bd, foundStory, 1), keepSource ? sd.colors.c[Accent3] : dd.colors.c[Accent3]);
            QCOMPARE(runFont(bd, foundStory, 1), keepSource ? sd.fonts.heading : dd.fonts.heading);
            QCOMPARE(runColor(bd, foundStory, 7), QColor(10, 20, 30));
        }
    }

    // The form chosen after a paste may do nothing here (Spreadsheet Cells as Table when the clipboard holds no cells: the other forms always paste, and the notes under the slide have no offer). The
    // paste stands then, and so do the words typed before it: the same text, the same steps of Undo, and the same steps left to Redo.
    void aChoiceThatDoesNothingLeavesTheTypingAndThePasteAlone()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        Editor *src = p.src.editor(), *dest = p.dest.editor();
        src->beginTextEdit(p.shapeId);
        QVERIFY(src->isEditingText());
        src->cursor().select(QTextCursor::Document);
        src->copy();
        src->endTextEdit();
        // (what was copied there, with a line of tabbed words that is not a table: so the cells form is offered but cannot do anything)
        QMimeData *both = new QMimeData;
        const QMimeData *now = QApplication::clipboard()->mimeData();
        for (const QString &f : now->formats()) both->setData(f, now->data(f));
        both->setText(QStringLiteral("a\tb\nno tabs here"));
        QApplication::clipboard()->setMimeData(both);
        Document &dd = *dest->doc();
        auto box = std::static_pointer_cast<TextItem>(dest->newTextBox(QRectF(40, 40, 300, 60), QStringLiteral("x")));
        const QString boxId = dest->addItem(box);
        p.dest.canvas()->setFocus();
        QTRY_VERIFY(p.dest.canvas()->hasFocus());
        dest->beginTextEdit(boxId);
        QVERIFY(dest->isEditingText());
        dest->cursor().select(QTextCursor::Document);
        QTest::keyClicks(p.dest.canvas(), QStringLiteral("Typed words"));
        auto text = [&]() { return dest->isEditingText() ? dest->cursor().document()->toPlainText() : dd.storyDoc(box->storyId)->toPlainText(); };
        QVERIFY2(text().contains(QStringLiteral("Typed words")), qPrintable(text()));
        const int typedSteps = dest->undoStack()->count();
        p.dest.act(QStringLiteral("edit.paste"))->trigger();
        const int pastedSteps = dest->undoStack()->count();
        const int pastedIndex = dest->undoStack()->index();
        QVERIFY(pastedSteps > typedSteps);
        const QString pasted = text();
        QVERIFY2(pasted.contains(QStringLiteral("ThemeDirect")), qPrintable(pasted));
        QStringList names;
        offered(p.dest, &names);
        QVERIFY2(names.contains(QStringLiteral("pasteOption3")), qPrintable(names.join(QLatin1Char(' '))));
        choose(p.dest, QStringLiteral("pasteOption3"));
        QCOMPARE(dest->undoStack()->count(), pastedSteps);
        QCOMPARE(dest->undoStack()->index(), pastedIndex);
        QCOMPARE(text(), pasted);
        // (one Undo takes the paste back, and one Redo puts it again)
        dest->undo();
        QCOMPARE(dest->undoStack()->index(), pastedIndex - 1);
        QVERIFY(text().contains(QStringLiteral("Typed words")));
        QVERIFY(!text().contains(QStringLiteral("ThemeDirect")));
        dest->redo();
        QCOMPARE(dest->undoStack()->index(), pastedIndex);
        QCOMPARE(text(), pasted);
    }
    // Words that take their look from a named text style of the source (no color or font of their own) follow the destination's theme by default; Keep Source Formatting writes the style's color
    // and font out as the source's theme made them, so the words look as they did there.
    void wordsInANamedStyleKeepTheSourceLook()
    {
        ClipboardKept keep;
        PaneGuard guard;
        Pair p;
        Editor *src = p.src.editor(), *dest = p.dest.editor();
        const TextStyle *title = src->doc()->style(QStringLiteral("Title"));
        QVERIFY(title);
        QVERIFY(!title->chr.stringProperty(tp::ColorRefP).isEmpty());
        QVERIFY(!title->chr.stringProperty(tp::ThemeFont).isEmpty());
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(40, 300, 120, 60);
        s->storyId = src->doc()->createStory();
        QTextCursor c(src->doc()->storyDoc(s->storyId));
        QTextBlockFormat bf = c.blockFormat();
        bf.setProperty(tp::StyleName, QStringLiteral("Title"));
        c.setBlockFormat(bf);
        c.insertText(QStringLiteral("Styled"));
        const QString id = src->addItem(s);
        for (const bool keepSource : {false, true}) {
            QVERIFY(pasteInto(p.src, id, p.dest));
            offered(p.dest);
            if (keepSource) choose(p.dest, QStringLiteral("pasteOption0"));
            const QString story = static_cast<ShapeItem *>(dest->surfaceItems().back().get())->storyId;
            const Document &dd = *dest->doc();
            QTextCursor at(dd.storyDoc(story));
            at.setPosition(1);
            const QTextCharFormat f = at.charFormat();
            if (keepSource) {
                QCOMPARE(ColorRef::fromString(f.stringProperty(tp::ColorRefP)).kind(), ColorRef::Rgb);
                QCOMPARE(runColor(dd, story, 1), src->doc()->colors.c[Accent1]);
                QCOMPARE(runFont(dd, story, 1), src->doc()->fonts.heading);
            } else {
                QVERIFY(f.stringProperty(tp::ColorRefP).isEmpty());
                QVERIFY(!f.hasProperty(QTextFormat::FontFamilies));
            }
        }
    }
    // Pasted onto another slide, an object lands where it was copied; pasted onto the slide it came from (the original still there), it is moved aside so it does not hide it.
    void aPasteOnAnotherSlideKeepsItsPlace()
    {
        ClipboardKept keep;
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY2(QTest::qWaitForWindowActive(&w), "the window did not show");
        Editor *ed = w.editor();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(144, 144, 100, 50);
        const QString id = ed->addItem(shape);
        ed->select(id);
        ed->copy();
        const size_t had = ed->surfaceItems().size();
        w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(ed->surfaceItems().size(), had + 1);
        QCOMPARE(ed->surfaceItems().back()->rect.topLeft(), QPointF(156, 156));
        w.newSlide();
        QCOMPARE(ed->currentPage(), 1);
        const size_t other = ed->surfaceItems().size();
        w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(ed->surfaceItems().size(), other + 1);
        QCOMPARE(ed->surfaceItems().back()->rect.topLeft(), QPointF(144, 144));
    }
};

JP_TEST_CLASS(DeckPasteThemeTests)
#include "tst_deck_pastetheme.moc"
