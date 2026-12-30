#include "core/datafolder.h"
#include "app/keymap.h"
#include <QScrollBar>
#include <QScopeGuard>
// JeffDeck's tests of the window: ribbon, help, status bar, headers and footers, backgrounds, the slide menu, and find.
#include "deckhelpers.h"
#include "office/connectionsites.h"
#include "../withdialog.h"
#include "../zoomboxchecks.h"
#include "../dockpanechecks.h"
#include "../composinghelpers.h"
#include <QInputMethodEvent>
#include <QLabel>
#include "app/theme.h"
#include "../minitoolbartest.h"
#include "app/findreplace.h"
#include "text/fontreplace.h"
#include "app/pagefonts.h"
#include "app/deckfilescreen.h"
#include "app/keytips.h"
#include "io/deckoutput.h"
#include "core/threadtime.h"
#include "app/notespageview.h"
#include "app/listmarkers.h"
#include "core/notesmaster.h"
#include "core/printheaderfooter.h"
#include "core/gridview.h"
#include "app/deckcanvas.h"
#include "app/guidesdialog.h"
#include <QDoubleSpinBox>
#include "app/theme.h"
#include "app/settings.h"
#include "text/storyio.h"
#include "text/textengine.h"

// What the program's settings hold for the grid, put back when the test ends (the dialog writes them).
static auto keepGridSettings()
{
    const QStringList keys = {QStringLiteral("view/gridSpacing"), QStringLiteral("view/snapGrid"), QStringLiteral("view/snapObjects")};
    const QVector<QVariant> was = {jp::Settings::get().value(keys[0], 6.0), jp::Settings::get().value(keys[1], false), jp::Settings::get().value(keys[2], true)};
    return qScopeGuard([keys, was] {
        for (int i = 0; i < keys.size(); ++i) jp::Settings::get().setValue(keys[i], was[i]);
    });
}

// One line of text in a picture: where its ink starts and ends.
struct InkLine {
    int top, bottom, left, right;
};

class DeckWindowTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // The quick access toolbar starts with Open, as in the other apps.
    void theQuickAccessToolbarStartsWithOpen()
    {
        DeckWindow w;
        const QList<QToolButton *> buttons = w.ribbon()->quickAccessButtons();
        QVERIFY(!buttons.isEmpty());
        QVERIFY(buttons.first()->defaultAction());
        QCOMPARE(buttons.first()->defaultAction(), w.act(QStringLiteral("file.open")));
    }

    // The same command has the same name in all four apps: Spelling, Word Count, Find's two options, and the same quick toolbar (Open, Save, Print, Undo, Redo, Cut, Copy, Paste).
    void commandsUseTheSuitesWords()
    {
        DeckWindow w;
        w.show();
        QCOMPARE(w.act(QStringLiteral("review.spelling"))->text(), QStringLiteral("Spelling"));
        QCOMPARE(w.act(QStringLiteral("review.wordCount"))->text(), QStringLiteral("Word Count"));
        w.act(QStringLiteral("edit.find"))->trigger();
        QVERIFY(w.findPane());
        QCOMPARE(w.findPane()->matchCase()->text(), QStringLiteral("Match case"));
        QCOMPARE(w.findPane()->wholeWords()->text(), QStringLiteral("Find whole words only"));
        QList<QAction *> quick;
        for (QToolButton *b : w.ribbon()->quickAccessButtons()) quick << b->defaultAction();
        QCOMPARE(quick, (QList<QAction *>{w.act(QStringLiteral("file.open")), w.act(QStringLiteral("file.save")), w.act(QStringLiteral("file.print")), w.act(QStringLiteral("edit.undo")), w.act(QStringLiteral("edit.redo")), w.act(QStringLiteral("edit.cut")), w.act(QStringLiteral("edit.copy")), w.act(QStringLiteral("edit.paste"))}));
    }

    void initTestCase() { initDeckTestCase(); }

    // A new layout moves the placeholders to its places, by kind, and keeps
    // their text; its places that nothing filled get empty placeholders.
    void applyLayoutKeepsText()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        auto *title = static_cast<TextItem *>(slide.items[0].get());
        d->storyDoc(title->storyId)->setPlainText(QStringLiteral("Quarterly results"));
        const MasterPage *twoContent = deck::layoutOfType(*d, QStringLiteral("twoObj"));
        deck::applyLayout(*d, slide, *twoContent);
        QCOMPARE(slide.masterId, twoContent->id);
        QCOMPARE(title->rect, twoContent->items[0]->rect);
        QCOMPARE(d->storyDoc(title->storyId)->toPlainText(), QStringLiteral("Quarterly results"));
        QCOMPARE(int(slide.items.size()), 3);   // title, the subtitle in the first content place, a new second one
        // Reset puts a moved placeholder back.
        title->rect.translate(50, 50);
        deck::resetSlide(*d, slide);
        QCOMPARE(title->rect, twoContent->items[0]->rect);
    }

    // A layout change drops the empty placeholders the new layout has no place for, keeps filled ones as ordinary boxes, in one undo step.
    void changingLayoutDropsEmptyPlaceholdersTheNewLayoutLacks()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        Document *d = ed->doc();
        QCOMPARE(int(d->pages[0]->items.size()), 2);   // title and subtitle, nothing typed
        w.setLayout(QStringLiteral("blank"));
        QCOMPARE(deck::layoutType(*d->masterFor(*d->pages[0])), QStringLiteral("blank"));
        QCOMPARE(int(d->pages[0]->items.size()), 0);
        ed->undo();   // one step brings both back
        QCOMPARE(int(d->pages[0]->items.size()), 2);
        QCOMPARE(deck::layoutType(*d->masterFor(*d->pages[0])), QStringLiteral("title"));
        // With only the title filled: it stays, as an ordinary box where it was.
        auto *title = static_cast<TextItem *>(d->pages[0]->items[0].get());
        d->storyDoc(title->storyId)->setPlainText(QStringLiteral("Quarterly results"));
        const QRectF where = title->rect;
        // Where its letters are drawn (the box of the pixels that differ from the box's own corner), as a measure of its size and position.
        auto inkOf = [&](Document &doc) {
            const QImage img = slideImage(doc);
            const double k = img.width() / doc.pageSize().width();
            const QRect box = QRectF(where.x() * k, where.y() * k, where.width() * k, where.height() * k).toAlignedRect().intersected(img.rect());
            const QColor bg = img.pixelColor(box.topLeft() + QPoint(2, 2));
            QRect ink;
            for (int y = box.top(); y <= box.bottom(); ++y)
                for (int x = box.left(); x <= box.right(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    if (qAbs(c.red() - bg.red()) + qAbs(c.green() - bg.green()) + qAbs(c.blue() - bg.blue()) > 60) ink = ink.united(QRect(x, y, 1, 1));
                }
            return ink;
        };
        const QRect inkBefore = inkOf(*d);
        QVERIFY(inkBefore.width() > 10 && inkBefore.height() > 3);
        w.setLayout(QStringLiteral("blank"));
        QCOMPARE(int(d->pages[0]->items.size()), 1);
        auto *kept = static_cast<TextItem *>(d->pages[0]->items[0].get());
        QCOMPARE(kept->rect, where);
        QCOMPARE(inkOf(*d), inkBefore);   // it looks as it did
        QCOMPARE(d->storyDoc(kept->storyId)->toPlainText(), QStringLiteral("Quarterly results"));
        for (const QString &name : {QStringLiteral("a.pptx"), QStringLiteral("a.odp")}) {
            const QString path = dir.filePath(name);
            QVERIFY(w.saveTo(path));
            DeckWindow again;
            QVERIFY2(again.openFile(path), qPrintable(name));
            Document *back = again.editor()->doc();
            QVERIFY2(back->pages.size() == 1, qPrintable(name));
            QCOMPARE(int(back->pages[0]->items.size()), 1);
            auto *reopened = static_cast<TextItem *>(back->pages[0]->items[0].get());
            QCOMPARE(back->storyDoc(reopened->storyId)->toPlainText(), QStringLiteral("Quarterly results"));
            const QRect inkBack = inkOf(*back);
            QVERIFY2((inkBack.topLeft() - inkBefore.topLeft()).manhattanLength() <= 4 && qAbs(inkBack.height() - inkBefore.height()) <= 3 && qAbs(inkBack.width() - inkBefore.width()) <= 6,
                     qPrintable(QStringLiteral("%1 %2,%3 %4x%5 against %6,%7 %8x%9").arg(name).arg(inkBack.x()).arg(inkBack.y()).arg(inkBack.width()).arg(inkBack.height()).arg(inkBefore.x()).arg(inkBefore.y()).arg(inkBefore.width()).arg(inkBefore.height())));
            QVERIFY2(qAbs(reopened->rect.x() - where.x()) < 1 && qAbs(reopened->rect.y() - where.y()) < 1 && qAbs(reopened->rect.width() - where.width()) < 1, qPrintable(name));
            again.editor()->markSaved();
        }
        ed->markSaved();
    }

    // An effect on an empty placeholder that goes with a layout change goes in the same undo step.
    void changingLayoutRemovesEffectsOnTheEmptyPlaceholdersItDrops()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Editor *ed = w.editor();
        Document *d = ed->doc();
        Page &slide = *d->pages[0];
        const int subtitle = deck::shapeNumber(slide, slide.items[1]->id);
        const int title = deck::shapeNumber(slide, slide.items[0]->id);
        d->storyDoc(static_cast<TextItem *>(slide.items[0].get())->storyId)->setPlainText(QStringLiteral("Kept"));
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), subtitle));
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), title));
        ed->change(QStringLiteral("Animate"), [&] { deck::setAnimations(*d, slide, seq); });
        // A save that has to tell of anything left out opens a box: closed here, and counted.
        auto saveClean = [&](const QString &path) {
            int boxes = 0;
            QTimer watch;
            watch.setInterval(20);
            QObject::connect(&watch, &QTimer::timeout, &watch, [&] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    ++boxes;
                    box->close();
                }
            });
            watch.start();
            const bool ok = w.saveTo(path);
            return ok && boxes == 0;
        };
        auto aimed = [](Document &doc) {
            QList<int> shapes;
            const deck::AnimSequence s = deck::readAnimations(*doc.pages[0]);   // as stored, with no check against the shapes
            for (int r = 0; r < s.rowCount(); ++r) shapes << s.anim(r).shape;
            return shapes;
        };
        QCOMPARE(aimed(*d), (QList<int>{subtitle, title}));
        w.setLayout(QStringLiteral("titleOnly"));
        QCOMPARE(int(d->pages[0]->items.size()), 1);
        QCOMPARE(aimed(*d), (QList<int>{title}));   // nothing aims at the dropped box; the kept title keeps its effect
        ed->undo();
        QCOMPARE(int(d->pages[0]->items.size()), 2);
        QCOMPARE(aimed(*d), (QList<int>{subtitle, title}));
        ed->redo();
        for (const QString &name : {QStringLiteral("e.pptx"), QStringLiteral("e.odp")}) {
            const QString path = dir.filePath(name);
            QVERIFY2(saveClean(path), qPrintable(name));
            DeckWindow again;
            QVERIFY2(again.openFile(path), qPrintable(name));
            Document *back = again.editor()->doc();
            QCOMPARE(int(back->pages[0]->items.size()), 1);
            const deck::AnimSequence s = deck::readAnimations(*back->pages[0], back);
            QCOMPARE(s.rowCount(), 1);
            QCOMPARE(s.anim(0).shape, deck::shapeNumber(*back->pages[0], back->pages[0]->items[0]->id));
            again.editor()->markSaved();
        }
        ed->markSaved();
    }

    // Each app names its color and badge for the shared window: the File
    // button and every accent in it follow, and the dark shade reads on the
    // dark ribbon.
    void appInfoColorsPerApp()
    {
        auto contrast = [](const QColor &a, const QColor &b) {
            auto lum = [](const QColor &c) {
                auto f = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
                return 0.2126 * f(c.redF()) + 0.7152 * f(c.greenF()) + 0.0722 * f(c.blueF());
            };
            const double la = lum(a), lb = lum(b);
            return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
        };
        const AppInfo pub = pubAppInfo(), deckInfo = deckAppInfo();
        QCOMPARE(pub.accent, QColor(0x9E, 0x1F, 0x63));
        QCOMPARE(pub.accentDark, QColor(0xE0, 0x6A, 0xA5));
        QCOMPARE(pub.badge, QStringLiteral("JP"));
        QCOMPARE(deckInfo.accent, QColor(0xB6, 0x42, 0x0F));
        QCOMPARE(deckInfo.badge, QStringLiteral("JD"));
        QVERIFY(deckInfo.accentDark.isValid());
        QVERIFY(contrast(deckInfo.accentDark, QColor(0x26, 0x2B, 0x33)) >= 4.5);   // on the dark ribbon
        QVERIFY(contrast(deckInfo.accent, QColor(0xFB, 0xFB, 0xFC)) >= 4.5);       // on the light one
        QVERIFY(contrast(deckInfo.highlight, Qt::white) >= 4.5);                   // selected text on the dark selection
        // The shared parts read the running app's.
        setUiDark(false);
        QCOMPARE(uiAccent(), deckInfo.accent);
        {
            DeckWindow w;
            auto *file = w.ribbon()->findChild<QAbstractButton *>(QStringLiteral("jpRibbonFile"));
            QVERIFY(file);
            file->resize(file->sizeHint());
            // The badge is a circle of the accent at the button's left.
            const QColor badge = file->grab().toImage().pixelColor(7, file->height() / 2);
            QVERIFY2(std::abs(badge.red() - deckInfo.accent.red()) < 12 && std::abs(badge.green() - deckInfo.accent.green()) < 12
                         && std::abs(badge.blue() - deckInfo.accent.blue()) < 12,
                     qPrintable(badge.name()));
        }
        setUiDark(true);
        QCOMPARE(uiAccent(), deckInfo.accentDark);
        setUiDark(false);
    }

    // Replace Fonts (Home > Editing): every font the presentation uses is listed (slides, notes, masters, and layouts), one is put in the place of another everywhere in one step of Undo,
    // and the theme's font changes only when it is the one picked.
    void replaceFontsSwapsAFontEverywhereAsOneStep()
    {
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        auto frame = std::make_shared<TextItem>();
        frame->id = QStringLiteral("f1");
        frame->rect = QRectF(40, 40, 400, 60);
        frame->storyId = d.createStory(QStringLiteral("words"));
        {
            QTextCursor c(d.storyDoc(frame->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setFontFamilies(QStringList{QStringLiteral("Zephyr Test")});
            c.mergeCharFormat(f);
        }
        d.pages[0]->items.push_back(frame);
        // (A layout's own text is a story of the document too.)
        QVERIFY(!d.masters.isEmpty());
        auto onLayout = std::make_shared<TextItem>();
        onLayout->id = QStringLiteral("l1");
        onLayout->rect = QRectF(40, 400, 400, 60);
        onLayout->storyId = d.createStory(QStringLiteral("layout words"));
        {
            QTextCursor c(d.storyDoc(onLayout->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setFontFamilies(QStringList{QStringLiteral("Zephyr Test")});
            c.mergeCharFormat(f);
        }
        d.masters.last()->items.push_back(onLayout);
        const QString heading = d.fonts.heading, slideStory = frame->storyId, layoutStory = onLayout->storyId;
        const int steps = w.editor()->undoStack()->count();
        withDialog([&] { w.act("edit.replaceFonts")->trigger(); }, QStringLiteral("replaceFontsDialog"), [](QDialog *dlg) {
            auto *from = dlg->findChild<QComboBox *>(QStringLiteral("replaceFontsFrom"));
            QVERIFY(from);
            const int at = from->findData(QStringLiteral("Zephyr Test"));
            QVERIFY(at >= 0);
            QVERIFY(from->itemText(at).contains(QLatin1String("used in 2")));
            from->setCurrentIndex(at);
            dlg->findChild<QComboBox *>(QStringLiteral("replaceFontsTo"))->setEditText(QStringLiteral("Zephyr Other"));
        });
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        auto familyOf = [&](const QString &storyId) {
            QTextCursor c(w.editor()->doc()->storyDoc(storyId));
            c.setPosition(1);
            return c.charFormat().fontFamilies().toStringList().value(0);
        };
        QCOMPARE(familyOf(slideStory), QStringLiteral("Zephyr Other"));
        QCOMPARE(familyOf(layoutStory), QStringLiteral("Zephyr Other"));
        QCOMPARE(w.editor()->doc()->fonts.heading, heading);
        w.editor()->undo();
        QCOMPARE(familyOf(slideStory), QStringLiteral("Zephyr Test"));
        QCOMPARE(familyOf(layoutStory), QStringLiteral("Zephyr Test"));
    }

    // Replace in Document (the missing-fonts bar) for a missing font that is the theme's own: one step of Undo, the theme's entry changes, and the bar no longer lists it.
    void replacingAMissingThemeFontChangesTheThemeInOneStep()
    {
        const QString missing = QStringLiteral("Zzyzx Theme Replace Test"), other = QStringLiteral("Carlito");
        QVERIFY(!QFontDatabase::hasFamily(missing));
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        deck::FontSet scheme = deck::fontSetOf(d);
        scheme.heading = missing;
        deck::applyFonts(d, scheme);
        QCOMPARE(deck::fontSetOf(d).heading, missing);
        auto frame = std::make_shared<TextItem>();
        frame->id = QStringLiteral("f1");
        frame->rect = QRectF(40, 40, 400, 60);
        frame->storyId = d.createStory(QStringLiteral("words"));
        {
            QTextCursor c(d.storyDoc(frame->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setProperty(tp::ThemeFont, QStringLiteral("major"));
            c.mergeCharFormat(f);
        }
        d.pages[0]->items.push_back(frame);
        const jp::MissingFontsHost host = w.missingFontsHost();
        const auto listed = [&] {
            QStringList names;
            for (const jp::MissingFont &m : jp::missingFonts(host.usage())) names << m.family;
            return names;
        };
        QVERIFY(listed().contains(missing));
        const int steps = w.editor()->undoStack()->count();
        QVERIFY(host.replace(missing, other) >= 1);
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        QCOMPARE(deck::fontSetOf(*w.editor()->doc()).heading, other);
        QVERIFY(!listed().contains(missing));
        w.editor()->undo();
        QCOMPARE(deck::fontSetOf(*w.editor()->doc()).heading, missing);
        QVERIFY(listed().contains(missing));
    }

    // A font only a text style, a slide master, or a slide layout names (no slide's text does) is a font the presentation uses (issue 717): listed when missing,
    // changed by Replace in Document as one step, and, for the theme's fonts, kept by a save and reopen in .pptx and .odp.
    static QStringList listedFamilies(const jp::MissingFontsHost &host)
    {
        QStringList names;
        const jp::FontUsage usage = host.usage();
        for (const jp::MissingFont &m : jp::missingFonts(usage)) names << m.family;
        return names;
    }
    // JeffDeck has no text style commands: a font only a text style names, or the theme's font no text takes, is not counted (no bar, and the Replace Fonts list is as it was).
    static void nameEveryTextFamily(Document &d, const QString &family)
    {
        for (const auto &story : d.stories) {
            if (!story || !story->doc) continue;
            QTextCursor c(story->doc.get());
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setFontFamilies({family});
            c.mergeCharFormat(f);
            for (QTextBlock b = story->doc->begin(); b.isValid(); b = b.next()) {   // (and each paragraph mark, which is text too)
                QTextCursor mark(b);
                mark.mergeBlockCharFormat(f);
            }
        }
    }
    void aFontOnlyATextStyleNamesIsNotCountedInADeck()
    {
        const QString missing = QStringLiteral("Zzyzx Deck Style Test"), here = QStringLiteral("Zzyzx Deck Installed");
        const auto clear = qScopeGuard([&] { for (const QString &f : {missing, here}) overrideFamilyForTest(f, -1); });
        overrideFamilyForTest(missing, 0);
        overrideFamilyForTest(here, 1);
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        deck::FontSet scheme = deck::fontSetOf(d);
        scheme.heading = here;
        scheme.body = here;
        deck::applyFonts(d, scheme);
        TextStyle loud;
        loud.name = QStringLiteral("Zzyzx Loud");
        loud.chr.setFontFamilies({missing});
        d.styles.push_back(loud);
        QVERIFY(listedFamilies(w.missingFontsHost()).isEmpty());
    }
    void aThemeFontNoTextTakesIsNotCountedInADeck()
    {
        const QString missing = QStringLiteral("Zzyzx Deck Theme Test"), here = QStringLiteral("Zzyzx Deck Installed");
        const auto clear = qScopeGuard([&] { for (const QString &f : {missing, here}) overrideFamilyForTest(f, -1); });
        overrideFamilyForTest(missing, 0);
        overrideFamilyForTest(here, 1);
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        deck::FontSet scheme = deck::fontSetOf(d);
        scheme.heading = missing;
        scheme.body = missing;
        deck::applyFonts(d, scheme);
        nameEveryTextFamily(d, here);   // (no text, on a slide, a master, or a layout, follows the theme now)
        QVERIFY(listedFamilies(w.missingFontsHost()).isEmpty());
        for (const FontUse &u : pageFontsUsed(d, false)) QVERIFY2(!u.theme, "a theme entry no text takes");
    }
    // A presentation's text that follows a missing theme font is still counted (masters and layouts too), and Replace changes the theme's font as one step.
    void aThemeFontTextFollowsIsListedAndReplacedInTheTheme()
    {
        const QString missing = QStringLiteral("Zzyzx Deck Followed Test"), other = QStringLiteral("Zzyzx Deck Followed Other"), here = QStringLiteral("Zzyzx Deck Installed");
        const auto clear = qScopeGuard([&] { for (const QString &f : {missing, other, here}) overrideFamilyForTest(f, -1); });
        overrideFamilyForTest(missing, 0);
        overrideFamilyForTest(other, 1);
        overrideFamilyForTest(here, 1);
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        deck::FontSet scheme = deck::fontSetOf(d);
        scheme.heading = missing;
        scheme.body = here;
        deck::applyFonts(d, scheme);
        const jp::MissingFontsHost host = w.missingFontsHost();
        QVERIFY(listedFamilies(host).contains(missing));
        const int steps = w.editor()->undoStack()->count();
        QVERIFY(host.replace(missing, other) >= 1);
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        QCOMPARE(deck::fontSetOf(*w.editor()->doc()).heading, other);
        QVERIFY(!listedFamilies(host).contains(missing));
        QString err;
        auto viaPptx = deck::importPresentation(deck::exportPresentation(*w.editor()->doc(), &err), &err);
        QVERIFY2(viaPptx, qPrintable(err));
        QCOMPARE(deck::fontSetOf(*viaPptx).heading, other);
        const QByteArray odp = deck::exportOdp(*w.editor()->doc(), false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        std::unique_ptr<Document> viaOdp(deck::importOdp(odp, &err));
        QVERIFY2(viaOdp, qPrintable(err));
        QCOMPARE(deck::fontSetOf(*viaOdp).heading, other);
        w.editor()->undo();
        QCOMPARE(deck::fontSetOf(*w.editor()->doc()).heading, missing);
        QVERIFY(listedFamilies(host).contains(missing));
    }
    // A fresh presentation lists nothing missing and raises no bar when its theme fonts are on this computer.
    void aFreshPresentationListsNothingMissingAndRaisesNoBar()
    {
        DeckWindow w;
        w.show();
        const deck::FontSet scheme = deck::fontSetOf(*w.editor()->doc());
        const QStringList theme{scheme.heading, scheme.body};
        const auto clear = qScopeGuard([&] { for (const QString &f : theme) overrideFamilyForTest(f, -1); });
        for (const QString &f : theme) overrideFamilyForTest(f, 1);
        const jp::MissingFontsHost host = w.missingFontsHost();
        QVERIFY(listedFamilies(host).isEmpty());
        jp::checkMissingFonts(&w, host);
        QCoreApplication::processEvents();
        const auto *dock = w.findChild<QDockWidget *>(QStringLiteral("missingFontsDock"));
        QVERIFY(!dock || !dock->isVisible());
        // (a body font this computer lacks, which the slides' text follows, is the contrast: it is listed)
        overrideFamilyForTest(scheme.body, 0);
        QVERIFY(listedFamilies(host).contains(scheme.body));
    }
    // Replacing a theme font with the font it already is says nothing was replaced, adds no step for Undo, and leaves the presentation as it was.
    void replacingAThemeFontWithItselfChangesNothing()
    {
        const QString here = QStringLiteral("Zzyzx Deck Same Test"), other = QStringLiteral("Zzyzx Deck Same Other");
        const auto clear = qScopeGuard([&] { for (const QString &f : {here, other}) overrideFamilyForTest(f, -1); });
        overrideFamilyForTest(here, 1);
        overrideFamilyForTest(other, 1);
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        deck::FontSet scheme = deck::fontSetOf(d);
        scheme.heading = here;
        scheme.body = here;
        deck::applyFonts(d, scheme);
        w.editor()->undoStack()->setClean();
        const int steps = w.editor()->undoStack()->count();
        int n = -1;
        w.editor()->change(QStringLiteral("Replace Fonts"), [&] { n = DeckWindow::replaceThemeFont(*w.editor()->doc(), QStringLiteral("+Body"), here); });
        QCOMPARE(n, 0);
        QCOMPARE(w.editor()->undoStack()->count(), steps);
        QVERIFY(!w.editor()->isModified());
        // (a different font is still one step)
        w.editor()->change(QStringLiteral("Replace Fonts"), [&] { n = DeckWindow::replaceThemeFont(*w.editor()->doc(), QStringLiteral("+Body"), other); });
        QVERIFY(n >= 1);
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        QCOMPARE(deck::fontSetOf(*w.editor()->doc()).body, other);
    }
    // Text on a slide master or a slide layout that names a missing font is listed, and Replace changes it there.
    void aFontOnlyASlideMasterOrLayoutNamesIsListedAndReplaced()
    {
        const QString missing = QStringLiteral("Zzyzx Deck Master Test"), other = QStringLiteral("Zzyzx Deck Master Other"), here = QStringLiteral("Zzyzx Deck Installed");
        const auto clear = qScopeGuard([&] { for (const QString &f : {missing, other, here}) overrideFamilyForTest(f, -1); });
        overrideFamilyForTest(missing, 0);
        overrideFamilyForTest(other, 1);
        overrideFamilyForTest(here, 1);
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        deck::FontSet scheme = deck::fontSetOf(d);
        scheme.heading = here;
        scheme.body = here;
        deck::applyFonts(d, scheme);
        QVERIFY(d.masters.size() >= 2);   // (a slide master and at least one layout)
        QStringList stories;
        for (int k : {0, int(d.masters.size()) - 1}) {
            auto frame = std::make_shared<TextItem>();
            frame->id = QStringLiteral("zz%1").arg(k);
            frame->rect = QRectF(40, 40, 400, 60);
            frame->storyId = d.createStory(QStringLiteral("master words"));
            stories << frame->storyId;
            QTextCursor c(d.storyDoc(frame->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat f;
            f.setFontFamilies({missing});
            c.mergeCharFormat(f);
            d.masters[k]->items.push_back(frame);
        }
        const jp::MissingFontsHost host = w.missingFontsHost();
        QVERIFY(listedFamilies(host).contains(missing));
        const int steps = w.editor()->undoStack()->count();
        QVERIFY(host.replace(missing, other) >= 2);
        QCOMPARE(w.editor()->undoStack()->count(), steps + 1);
        for (const QString &id : std::as_const(stories)) {
            QTextCursor at(w.editor()->doc()->storyDoc(id));
            at.setPosition(2);
            QCOMPARE(fontFamiliesOf(at.charFormat()), QStringList{other});
        }
        QVERIFY(!listedFamilies(host).contains(missing));
        // saved and opened again, in .pptx and in .odp: the master's and the layout's text keep the new font
        QString err;
        const auto named = [&](const Document &doc) {
            QMap<QString, int> uses;
            for (const auto &story : doc.stories)
                if (story && story->doc) collectFontFamilies(story->doc.get(), &uses);
            return uses;
        };
        auto viaPptx = deck::importPresentation(deck::exportPresentation(*w.editor()->doc(), &err), &err);
        QVERIFY2(viaPptx, qPrintable(err));
        QVERIFY(named(*viaPptx).value(other) >= 1);
        QVERIFY(!named(*viaPptx).contains(missing));
        const QByteArray odp = deck::exportOdp(*w.editor()->doc(), false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        std::unique_ptr<Document> viaOdp(deck::importOdp(odp, &err));
        QVERIFY2(viaOdp, qPrintable(err));
        QVERIFY(named(*viaOdp).value(other) >= 1);
        QVERIFY(!named(*viaOdp).contains(missing));
    }

    // The same for a missing BODY font: text that follows the theme keeps following it, heading text does not change, and text that names the font gets the new one.
    void replacingAMissingBodyThemeFontKeepsThemeTextFollowingTheTheme()
    {
        const QString missing = QStringLiteral("Zzyzx Theme Replace Test"), other = QStringLiteral("Carlito");
        QVERIFY(!QFontDatabase::hasFamily(missing));
        DeckWindow w;
        w.show();
        Document &d = *w.editor()->doc();
        deck::FontSet scheme = deck::fontSetOf(d);
        scheme.body = missing;
        const QString heading = scheme.heading;
        QVERIFY(heading != missing);
        deck::applyFonts(d, scheme);
        auto frame = std::make_shared<TextItem>();
        frame->id = QStringLiteral("f1");
        frame->rect = QRectF(40, 40, 400, 60);
        frame->storyId = d.createStory(QStringLiteral("HeadRun BodyRun NamedRun"));
        {
            QTextDocument *doc = d.storyDoc(frame->storyId);
            const auto mark = [&](int from, int to, const char *theme, const QString &family) {
                QTextCursor c(doc);
                c.setPosition(from);
                c.setPosition(to, QTextCursor::KeepAnchor);
                QTextCharFormat f;
                if (theme) f.setProperty(tp::ThemeFont, QString::fromLatin1(theme));
                if (!family.isEmpty()) f.setFontFamilies({family});
                c.mergeCharFormat(f);
            };
            mark(0, 7, "major", {});
            mark(8, 15, "minor", {});
            mark(16, 24, nullptr, missing);
        }
        d.pages[0]->items.push_back(frame);
        QVERIFY(w.missingFontsHost().replace(missing, other) >= 1);
        QTextDocument *doc = w.editor()->doc()->storyDoc(frame->storyId);
        const auto runAt = [&](int pos) {
            QTextCursor c(doc);
            c.setPosition(pos + 1);
            return c.charFormat();
        };
        QVERIFY(runAt(2).fontFamilies().toStringList().isEmpty());
        QCOMPARE(runAt(2).stringProperty(tp::ThemeFont), QStringLiteral("major"));
        QVERIFY(runAt(10).fontFamilies().toStringList().isEmpty());
        QCOMPARE(runAt(10).stringProperty(tp::ThemeFont), QStringLiteral("minor"));
        QCOMPARE(runAt(18).fontFamilies().toStringList(), QStringList{other});
        QCOMPARE(deck::fontSetOf(*w.editor()->doc()).body, other);
        QCOMPARE(deck::fontSetOf(*w.editor()->doc()).heading, heading);
    }

    // The slide thumbnails: a row for each slide, the current row following
    // the editor and the editor following Up and Down; the current slide
    // outlined in the accent without a fill over it; a hidden slide marked.
    // JeffDeck's ribbon labels are listed for translators (tools/ribbon_strings.py), as JeffPub's are.
    void ribbonStringsListed()
    {
        QFile json(QStringLiteral(":/deck/ribbon.json"));
        QVERIFY(json.open(QIODevice::ReadOnly));
        QFile listed(QStringLiteral(JD_SOURCE_DIR "/apps/deck/app/ribbon_strings.cpp"));
        QVERIFY(listed.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString have = QString::fromUtf8(listed.readAll());
        QStringList missing;
        const QStringList keys = {"name", "text", "launcherTip", "tip", "label", "section", "submenu", "context"};
        std::function<void(const QJsonValue &)> walk = [&](const QJsonValue &v) {
            if (v.isObject()) {
                const QJsonObject o = v.toObject();
                for (auto it = o.begin(); it != o.end(); ++it) {
                    if (keys.contains(it.key()) && it.value().isString() && !it.value().toString().isEmpty()) {
                        const QString lit = QStringLiteral("QT_TRANSLATE_NOOP(\"Ribbon\", \"%1\")").arg(it.value().toString().replace(QLatin1Char('"'), QStringLiteral("\\\"")));
                        if (!have.contains(lit)) missing << it.value().toString();
                    }
                    walk(it.value());
                }
            } else if (v.isArray()) {
                for (const QJsonValue &x : v.toArray()) walk(x);
            }
        };
        walk(QJsonDocument::fromJson(json.readAll()).object());
        QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("not in ribbon_strings.cpp (run tools/ribbon_strings.py): ") + missing.join(QStringLiteral(", "))));
    }

    // JeffDeck has the suite's translations built in, and speaks German when German is chosen.
    void translationsAreBuiltIn()
    {
        const QStringList have = availableUiLanguages();
        for (const char *lang : {"de", "es", "fr", "it", "nl", "pt_BR", "pt_PT"}) QVERIFY2(have.contains(QLatin1String(lang)), qPrintable(have.join(QLatin1Char(' '))));
        QTranslator de;
        QVERIFY(de.load(jp::dataFolder(QStringLiteral("i18n")) + QStringLiteral("/jeffoffice_de.qm")));
        // A string of the shared libraries, translated.
        QVERIFY(!de.translate("Ribbon", "File").isEmpty());
    }

    // JeffDeck's Help lists its own topics (resources/help/en/deck) and none of
    // JeffPub's: a topic only JeffPub has isn't found, and one both have (the
    // contents, the keyboard) is JeffDeck's.
    void helpListsDeckTopicsOnly()
    {
        QCOMPARE(appInfo().helpFolder, QStringLiteral("deck"));
        const QStringList ids = help::topicIds();
        QVERIFY2(ids.size() >= 20, qPrintable(ids.join(QLatin1Char(' '))));
        for (const char *id : {"index", "start", "window", "slides", "show", "printing", "keyboard", "tab-home", "tab-slide-show"})
            QVERIFY2(ids.contains(QLatin1String(id)), id);
        QCOMPARE(help::topic(QStringLiteral("index")).title, QStringLiteral("JeffDeck Help"));
        for (const QString &file : QDir(jp::dataFolder(QStringLiteral("help")) + QStringLiteral("/en")).entryList({QStringLiteral("*.md")}, QDir::Files)) {
            const QString id = file.chopped(3);
            QFile pub(jp::dataFolder(QStringLiteral("help")) + QStringLiteral("/en/") + file);
            QVERIFY(pub.open(QIODevice::ReadOnly));
            if (ids.contains(id)) QVERIFY2(help::topic(id).markdown.toUtf8() != pub.readAll(), qPrintable(id));
            else QVERIFY2(help::topic(id).isNull(), qPrintable(id));
        }
        // The search finds them.
        QVERIFY(help::searchTopics(QStringLiteral("how do I add a transition")).contains(QStringLiteral("transitions")));
        QVERIFY(help::searchTopics(QStringLiteral("zzqxv")).isEmpty());
    }

    // Every topic has a title and search words, every link and F1 context leads
    // to a topic, the contents lists them all, the keyboard topic's table comes
    // from JeffDeck's commands, and none names another company's products.
    void helpTopicsAreComplete()
    {
        const QStringList ids = help::topicIds();
        static const QRegularExpression link(QStringLiteral("\\]\\(([^)]+)\\)"));
        static const QRegularExpression banned(QStringLiteral("\\b(Microsoft|Publisher|Office|PowerPoint|Excel|WordArt)\\b|(?<!Each )\\bWord\\b(?! Count)"));
        const help::Topic contents = help::topic(QStringLiteral("index"));
        QStringList problems;
        for (const QString &id : ids) {
            const help::Topic t = help::topic(id);
            if (t.title.isEmpty()) problems << id + QStringLiteral(": no title");
            if (t.keywords.isEmpty()) problems << id + QStringLiteral(": no keywords");
            if (const auto m = banned.match(t.markdown); m.hasMatch()) problems << id + QStringLiteral(": says ") + m.captured(0);
            for (auto m = link.globalMatch(t.markdown); m.hasNext();) {
                const QString target = m.next().captured(1);
                if (!target.startsWith(QLatin1String("https://")) && !ids.contains(target)) problems << id + QStringLiteral(": link to ") + target;
            }
            if (id != QLatin1String("index") && !contents.markdown.contains(QStringLiteral("](%1)").arg(id))) problems << id + QStringLiteral(": not in the contents");
            QTextDocument doc;
            doc.setMarkdown(help::displayMarkdown(t, nullptr), QTextDocument::MarkdownDialectGitHub);
            if (doc.toPlainText().trimmed().size() < 100) problems << id + QStringLiteral(": nearly empty");
        }
        QFile cf(jp::dataFolder(QStringLiteral("help")) + QStringLiteral("/en/deck/context.json"));
        QVERIFY(cf.open(QIODevice::ReadOnly));
        const QJsonObject context = QJsonDocument::fromJson(cf.readAll()).object();
        QVERIFY(!context.isEmpty());
        for (auto it = context.begin(); it != context.end(); ++it)
            if (!ids.contains(it.value().toString())) problems << QStringLiteral("context %1: no topic %2").arg(it.key(), it.value().toString());
        DeckWindow w;
        for (int i = 0; i < w.ribbon()->tabCount(); ++i)
            if (help::contextTopic(QStringLiteral("tab:") + w.ribbon()->tabName(i)).isEmpty()) problems << QStringLiteral("no topic for the tab ") + w.ribbon()->tabName(i);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
        const QString keys = help::displayMarkdown(help::topic(QStringLiteral("keyboard")), &w);
        QVERIFY(!keys.contains(QLatin1String("<!--")));
        QVERIFY2(keys.contains(QStringLiteral("| New Slide | %1 |").arg(QKeySequence(Qt::CTRL | Qt::Key_M).toString(QKeySequence::NativeText))), qPrintable(keys.right(3000)));
        QVERIFY(keys.contains(QStringLiteral("| From Beginning | %1 |").arg(QKeySequence(Qt::Key_F5).toString(QKeySequence::NativeText))));
        QVERIFY(keys.contains(QStringLiteral("| Help | %1 |").arg(QKeySequence(QKeySequence::HelpContents).toString(QKeySequence::NativeText))));
    }

    // F1 and the "?" beside the ribbon's collapse arrow open JeffDeck's Help: the
    // contents from the slide, a tab's topic from the ribbon, and a window of its
    // own over the File screen.
    void helpOpensFromF1AndTheHelpButton()
    {
        DeckWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        QVERIFY(!w.helpView());
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_F1);
        HelpView *v = w.helpView();
        QVERIFY(v && v->isVisible());
        QCOMPARE(v->currentTopic(), QStringLiteral("index"));
        QVERIFY(v->browser()->toPlainText().contains(QLatin1String("JeffDeck")));
        QVERIFY(!v->browser()->toPlainText().contains(QLatin1String("publication")));
        // From the ribbon: the tab's topic.
        Ribbon *r = w.ribbon();
        r->showTab(r->tab(QStringLiteral("Transitions")));
        r->focusCurrentTab();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_F1);
        QCOMPARE(v->currentTopic(), QStringLiteral("tab-transitions"));
        // The "?" opens it again once it is put away.
        auto *dock = w.findChild<QDockWidget *>(QStringLiteral("helpDock"));
        QVERIFY(dock && dock->isVisible());
        dock->hide();
        auto *qmark = r->findChild<QAbstractButton *>(QStringLiteral("jpRibbonHelp"));
        QVERIFY(qmark && qmark->isVisible());
        qmark->click();
        QVERIFY(dock->isVisible());
        QCOMPARE(w.helpView(), v);
        // Over the File screen, which covers the pane: a window, on that page's topic.
        w.showFileScreen(QStringLiteral("print"));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_F1);
        auto *hw = w.findChild<HelpWindow *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(hw && hw->isVisible());
        QCOMPARE(hw->view()->currentTopic(), QStringLiteral("printing"));
        hw->close();
        QTRY_VERIFY(!w.findChild<HelpWindow *>());   // closing deletes it
    }

    // A translated topic of JeffDeck's Help is one of the English ones, with a
    // title and search words, the same links as the English, and no other
    // company's product names.
    void translatedDeckHelpIsComplete()
    {
        const QDir help(QStringLiteral(JD_SOURCE_DIR "/resources/help"));
        static const QRegularExpression link(QStringLiteral("\\]\\(([^)\\s]+)\\)"));
        static const QRegularExpression banned(QStringLiteral("\\b(Microsoft|Publisher|Office|PowerPoint|Excel|WordArt)\\b|(?<!Each )\\bWord\\b(?! Count)"));
        auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
        };
        auto links = [](const QString &md) {
            QStringList out;
            for (auto m = link.globalMatch(md); m.hasNext();) out << m.next().captured(1);
            out.sort();
            return out;
        };
        QStringList problems;
        for (const QString &lang : help.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (lang == QLatin1String("en")) continue;
            const QDir folder(help.filePath(lang + QStringLiteral("/deck")));
            for (const QString &file : folder.entryList({QStringLiteral("*.md")}, QDir::Files)) {
                const QString en = read(help.filePath(QStringLiteral("en/deck/") + file)), md = read(folder.filePath(file));
                const QString where = lang + QStringLiteral("/deck/") + file;
                if (en.isEmpty()) {
                    problems << where + QStringLiteral(": no English topic");
                    continue;
                }
                if (!md.startsWith(QStringLiteral("# "))) problems << where + QStringLiteral(": no title");
                if (en.contains(QStringLiteral("<!-- keywords:")) && !md.contains(QStringLiteral("<!-- keywords:"))) problems << where + QStringLiteral(": no keywords");
                // (A language whose contents were written before a topic was added has no link to it until the nightly translation makes the topic: the English links to topics it does not have yet are left out.)
                QStringList wanted;
                for (const QString &target : links(en))
                    if (md.contains(QStringLiteral("](") + target + QLatin1Char(')')) || QFile::exists(folder.filePath(target + QStringLiteral(".md")))) wanted << target;
                if (links(md) != wanted) problems << where + QStringLiteral(": links differ from the English");
                if (const auto m = banned.match(md); m.hasMatch()) problems << where + QStringLiteral(": says ") + m.captured(0);
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
    }

    void thumbnailsFollowTheEditor()
    {
        setUiDark(false);
        const bool wasActive = QAccessible::isActive();
        QAccessible::setActive(true);   // (the thumbnails are named for a screen reader that listens)
        const auto restore = qScopeGuard([=] { QAccessible::setActive(wasActive); });
        DeckWindow w;
        Editor *ed = w.editor();
        SlidesPane *pane = w.slidesPane();
        QCOMPARE(pane->count(), 1);
        QCOMPARE(pane->currentRow(), 0);
        w.newSlide();
        w.newSlide();
        QTRY_COMPARE(pane->count(), 3);
        QCOMPARE(pane->currentRow(), 2);
        ed->setCurrentPage(0);
        QCOMPARE(pane->currentRow(), 0);
        QCOMPARE(pane->item(1)->text(), QStringLiteral("2"));   // the number, which the row draws at the thumbnail's left
        QTest::keyClick(pane, Qt::Key_Down);
        QCOMPARE(ed->currentPage(), 1);
        QTest::keyClick(pane, Qt::Key_Down);
        QCOMPARE(ed->currentPage(), 2);
        QTest::keyClick(pane, Qt::Key_Down);   // the last stays
        QCOMPARE(ed->currentPage(), 2);
        QTest::keyClick(pane, Qt::Key_Up);
        QCOMPARE(ed->currentPage(), 1);
        QCOMPARE(pane->accessibleName(), QStringLiteral("Slides"));
        QCOMPARE(pane->item(1)->data(Qt::AccessibleTextRole).toString(), QStringLiteral("Slide 2: no title"));
        w.toggleHidden();
        QTRY_VERIFY(pane->item(1)->data(SlidesPane::HiddenRole).toBool());
        QCOMPARE(pane->item(1)->data(Qt::AccessibleTextRole).toString(), QStringLiteral("Slide 2: no title, hidden"));
        QVERIFY(!pane->item(0)->data(SlidesPane::HiddenRole).toBool());

        // Drawn: the current thumbnail has the accent around it and its own white inside; the others a gray edge.
        ed->setCurrentPage(2);
        pane->resize(260, 420);
        pane->show();
        const QImage img = pane->viewport()->grab().toImage();
        const QRect cur = pane->thumbnailRect(2), other = pane->thumbnailRect(0), hid = pane->thumbnailRect(1);
        QCOMPARE(img.pixelColor(cur.left() - 2, cur.center().y()), deckAppInfo().accent);
        QCOMPARE(img.pixelColor(cur.center().x(), cur.top() - 2), deckAppInfo().accent);
        QCOMPARE(img.pixelColor(cur.left() + 4, cur.top() + 4), QColor(Qt::white));   // no fill over the slide
        QVERIFY(img.pixelColor(other.left() - 2, other.center().y()) != deckAppInfo().accent);
        QCOMPARE(img.pixelColor(other.left() + 4, other.top() + 4), QColor(Qt::white));
        // Hidden: faded, so its white isn't white any more.
        QVERIFY(img.pixelColor(hid.left() + 4, hid.top() + 4) != QColor(Qt::white));
        pane->hide();
    }

    // A new slide size fits everything on every slide, layout, and the slide
    // master to it (Ensure Fit): the layouts and placeholders take the new
    // shape, text shrinks by the width's ratio, and the other objects on a
    // slide keep their shape, smaller and centered.
    void slideSizeScalesEverything()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        d->pages[1]->items.push_back(shape);
        const auto *title = static_cast<const TextItem *>(d->pages[1]->items[0].get());
        const MasterPage *layout = deck::layoutOfType(*d, QStringLiteral("obj"));
        const QRectF slideBefore = title->rect, layoutBefore = layout->items[0]->rect, masterBefore = d->masters[0]->items[0]->rect;
        auto size = [&](const QString &storyId) { return QTextCursor(d->storyDoc(storyId)).charFormat().fontPointSize(); };
        const double textBefore = size(title->storyId);
        QVERIFY(textBefore > 0);

        deck::setSlideSize(*d, QSizeF(deck::kStandardWidth, deck::kStandardHeight));
        QCOMPARE(d->pageSize(), QSizeF(720, 540));
        QCOMPARE(d->setup.sizeName, QStringLiteral("Standard"));
        auto narrower = [](const QRectF &r) { return QRectF(r.x() * 0.75, r.y(), r.width() * 0.75, r.height()); };
        QCOMPARE(title->rect, narrower(slideBefore));
        QCOMPARE(layout->items[0]->rect, narrower(layoutBefore));
        QCOMPARE(d->masters[0]->items[0]->rect, narrower(masterBefore));
        QCOMPARE(size(title->storyId), textBefore * 0.75);
        QCOMPARE(shape->rect, QRectF(75, 100 * 0.75 + 67.5, 150, 75));   // in shape, smaller, and in the middle
        // A slide still draws, at its new size.
        LayoutCache cache;
        PaintContext ctx;
        ctx.doc = d.get();
        ctx.cache = &cache;
        QCOMPARE(Renderer::renderToImage(ctx, 0, 0.5).size(), QSize(360, 270));

        // Wider again: the placeholders and layouts are where they were, nothing else grows.
        deck::setSlideSize(*d, QSizeF(deck::kSlideWidth, deck::kSlideHeight));
        QCOMPARE(d->setup.sizeName, QStringLiteral("Widescreen"));
        QCOMPARE(title->rect, slideBefore);
        QCOMPARE(layout->items[0]->rect, layoutBefore);
        QCOMPARE(size(title->storyId), textBefore * 0.75);
        QCOMPARE(shape->rect, QRectF(75 + 120, 100 * 0.75 + 67.5, 150, 75));
    }

    // Header & Footer puts the slide number, the date, and a line of text in
    // each slide's own placeholders for them, and takes them away again.
    // A slide's text box shows text that doesn't fit, running out of it as
    // the presentation program draws it: down from text at the top, both ways
    // from centered text, up from text at the bottom. A publication's box
    // keeps it for a next box instead. Text that fits is set as before.
    void slideTextRunsOutOfItsBox()
    {
        QTextDocument doc;
        QTextCursor c(&doc);
        QTextCharFormat cf;
        cf.setFontPointSize(20);
        c.insertText(QStringLiteral("One"), cf);
        c.insertBlock();
        c.insertText(QStringLiteral("Two"), cf);
        c.insertBlock();
        c.insertText(QStringLiteral("Three"), cf);
        FrameSpec fs;
        fs.size = QSizeF(200, 30);
        fs.insets = QMarginsF(0, 0, 0, 0);
        StoryLayout held;
        held.build(&doc, {fs}, LayoutEnv());
        QVERIFY(held.overflow());
        QVERIFY(held.lineInfo(0).size() < 3);
        fs.runsOver = true;
        for (const VAlign v : {VAlign::Top, VAlign::Middle, VAlign::Bottom}) {
            fs.valign = v;
            StoryLayout lay;
            lay.build(&doc, {fs}, LayoutEnv());
            QVERIFY(!lay.overflow());
            const auto lines = lay.lineInfo(0);
            QCOMPARE(int(lines.size()), 3);
            const double top = lines.first().rect.top(), bottom = lines.last().rect.bottom() - lines.last().below;
            QVERIFY(bottom - top > 30);
            if (v == VAlign::Top) QVERIFY2(std::abs(top) < 0.5, qPrintable(QString::number(top)));
            if (v == VAlign::Middle) QVERIFY2(std::abs((top + bottom) / 2 - 15) < 0.5, qPrintable(QString::number((top + bottom) / 2)));
            if (v == VAlign::Bottom) QVERIFY2(std::abs(bottom - 30) < 0.5, qPrintable(QString::number(bottom)));
        }
        fs.size = QSizeF(200, 300);
        fs.valign = VAlign::Middle;
        FrameSpec plain = fs;
        plain.runsOver = false;
        StoryLayout a, b;
        a.build(&doc, {plain}, LayoutEnv());
        b.build(&doc, {fs}, LayoutEnv());
        QCOMPARE(int(a.lineInfo(0).size()), 3);
        for (int i = 0; i < 3; ++i) QCOMPARE(b.lineInfo(0)[i].rect, a.lineInfo(0)[i].rect);
        // Presentations' boxes run over, publications' don't.
        QVERIFY(deck::newPresentation()->slideText);
        QVERIFY(!Document().slideText);
        QString err;
        auto opened = deck::importPresentation(pack(samplePptx()), &err);
        QVERIFY2(opened && opened->slideText, qPrintable(err));
    }

    // A slide's empty placeholder shows the fill its layout gives it (a design's sample picture), whose picture is named by the
    // layout's relationships, not the slide's.
    void emptyPlaceholderShowsItsLayoutsPictureFill()
    {
        Parts p = samplePptx();
        QImage green(4, 4, QImage::Format_RGB32);
        green.fill(QColor(0x10, 0xC0, 0x30));
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        green.save(&buf, "PNG");
        p.data["/ppt/media/image2.png"] = {QStringLiteral("image/png"), png};
        // The layout's rId2 is the green picture; the slide's rId2 is the orange one.
        p.rels << Rel{"/ppt/slideLayouts/slideLayout2.xml", "image", "/ppt/media/image2.png"};
        QString layout = QString::fromUtf8(p.data["/ppt/slideLayouts/slideLayout2.xml"].xml);
        layout.replace(QStringLiteral("</p:spTree>"), QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"9\" name=\"Picture Placeholder 8\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr><p:nvPr><p:ph type=\"pic\" idx=\"13\"/></p:nvPr></p:nvSpPr><p:spPr>")
                                                          + xfrm(6400800, 1825625, 4572000, 3429000)
                                                          + QStringLiteral("<a:blipFill><a:blip r:embed=\"rId2\"/><a:stretch><a:fillRect/></a:stretch></a:blipFill></p:spPr></p:sp></p:spTree>"));
        p.data["/ppt/slideLayouts/slideLayout2.xml"].xml = layout.toUtf8();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        xml.replace(QStringLiteral("</p:spTree>"), QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"31\" name=\"Picture Placeholder 30\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr><p:nvPr><p:ph type=\"pic\" idx=\"13\"/></p:nvPr></p:nvSpPr><p:spPr/></p:sp></p:spTree>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        const PictureItem *slot = nullptr;
        for (const auto &it : d->pages[0]->items)
            if (it->name == QLatin1String("Picture Placeholder 30")) slot = static_cast<const PictureItem *>(it.get());
        QVERIFY(slot && slot->imageId.isEmpty());
        QCOMPARE(int(slot->fill.type), int(Fill::Picture));
        const QImage shown = d->image(slot->fill.imageId);
        QVERIFY(!shown.isNull());
        QCOMPARE(QColor(shown.pixel(1, 1)), QColor(0x10, 0xC0, 0x30));
    }

    // A shape filled with the slide's background (p:sp useBgFill) has the background's fill: the slide's own, else the one its
    // layout or master shows.
    void shapesFilledWithTheBackground()
    {
        const QString panel = QStringLiteral("<p:sp useBgFill=\"1\"><p:nvSpPr><p:cNvPr id=\"40\" name=\"Panel\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr>")
                              + xfrm(0, 0, 6096000, 6858000)
                              + QStringLiteral("<a:ln><a:noFill/></a:ln></p:spPr><p:style><a:lnRef idx=\"2\"><a:schemeClr val=\"accent1\"/></a:lnRef><a:fillRef idx=\"1\"><a:schemeClr val=\"accent1\"/></a:fillRef>"
                                               "<a:effectRef idx=\"0\"><a:schemeClr val=\"accent1\"/></a:effectRef><a:fontRef idx=\"minor\"><a:schemeClr val=\"lt1\"/></a:fontRef></p:style></p:sp>");
        auto panelOf = [](const Document &d, int slide) -> const Item * {
            for (const auto &it : d.pages[slide]->items)
                if (it->name == QLatin1String("Panel")) return it.get();
            return nullptr;
        };
        Parts p = samplePptx();
        // Slide 2 has a background of its own (112233); slide 1 shows its master's.
        for (const char *slide : {"/ppt/slides/slide1.xml", "/ppt/slides/slide2.xml"}) {
            QString xml = QString::fromUtf8(p.data[QString::fromLatin1(slide)].xml);
            xml.replace(QStringLiteral("</p:spTree>"), panel + QStringLiteral("</p:spTree>"));
            p.data[QString::fromLatin1(slide)].xml = xml.toUtf8();
        }
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        const Item *own = panelOf(*d, 1), *inherited = panelOf(*d, 0);
        QVERIFY(own && inherited);
        QCOMPARE(int(own->fill.type), int(Fill::Solid));
        QCOMPARE(own->fill.color.resolve(d->colors), QColor(0x11, 0x22, 0x33));
        const MasterPage *layout = d->masterFor(*d->pages[0]);
        Fill shown = layout ? layout->background : Fill();
        for (const MasterPage *m : d->masterChain(layout))
            if (!m->background.isNone()) shown = m->background;
        if (layout && !layout->background.isNone()) shown = layout->background;
        QCOMPARE(int(inherited->fill.type), int(shown.type));
        QVERIFY(!(inherited->fill.type == Fill::Solid && inherited->fill.color.resolve(d->colors) == d->colors.c[Accent1]));
    }

    // Text art (an old file's) is saved as the presentation program keeps the older kind: text warped into its box and stretched
    // to fill it, with the art's letters' look; read again, it is the same art.
    void textArtIsSavedAndReadBack()
    {
        auto d = deck::newPresentation();
        auto art = std::make_shared<TextArtItem>();
        art->name = QStringLiteral("Art");
        art->rect = QRectF(100, 100, 400, 150);
        art->text = QStringLiteral("Hello\nWorld");
        art->font = QStringLiteral("Arial");
        art->bold = true;
        art->size = 40;
        art->transform_ = QStringLiteral("archUp");
        art->align = 0;
        art->fill = Fill::solid(ColorRef::rgb(QColor(0xCC, 0x11, 0x22)));
        art->stroke = Stroke::line(ColorRef::rgb(QColor(0x11, 0x22, 0xCC)), 1.5);
        d->pages[0]->items.push_back(art);
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.filter(QStringLiteral("text art")).isEmpty(), qPrintable(skipped.join('\n')));
        Exported e;
        QVERIFY2(unpack(bytes, &e, &err), qPrintable(err));
        QVERIFY2(packageProblem(e).isEmpty(), qPrintable(packageProblem(e)));
        const QString slide = part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(slide.contains(QStringLiteral("<a:prstTxWarp prst=\"textArchUp\">")));
        QVERIFY(slide.contains(QStringLiteral("fromWordArt=\"1\"")));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const TextArtItem *read = nullptr;
        for (const auto &it : back->pages[0]->items)
            if (it->name == QLatin1String("Art") && it->type() == ItemType::TextArt) read = static_cast<const TextArtItem *>(it.get());
        QVERIFY(read);
        QCOMPARE(read->text, art->text);
        QCOMPARE(read->transform_, QStringLiteral("archUp"));
        QCOMPARE(read->font, QStringLiteral("Arial"));
        QVERIFY(read->bold);
        QCOMPARE(read->size, 40.0);
        QCOMPARE(read->align, 0);
        QCOMPARE(read->fill.color.resolve(back->colors), QColor(0xCC, 0x11, 0x22));
        QCOMPARE(read->stroke.color.resolve(back->colors), QColor(0x11, 0x22, 0xCC));
        QVERIFY(std::abs(read->rect.width() - 400) < 0.5 && std::abs(read->rect.height() - 150) < 0.5);
    }

    void headerAndFooterPlaceholders()
    {
        auto d = deck::newPresentation();   // a title slide
        for (int i = 0; i < 2; ++i) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        auto typesOf = [&](int i) {
            QStringList t;
            for (const auto &it : d->pages[i]->items) t << deck::placeholderType(*it);
            return t;
        };
        deck::FooterOptions o;
        o.slideNumber = true;
        o.skipTitleSlide = true;
        deck::applyFooters(*d, o);
        QVERIFY(d->appData.value(QStringLiteral("footers")).toBool());
        QCOMPARE(typesOf(0), (QStringList{"ctrTitle", "subTitle"}));   // not on the title slide
        QCOMPARE(typesOf(1), (QStringList{"title", "obj", "sldNum"}));
        QCOMPARE(typesOf(2), (QStringList{"title", "obj", "sldNum"}));
        // The number is the page number field, in the layout's place and look.
        const auto *num = static_cast<const TextItem *>(d->pages[1]->items.back().get());
        QCOMPARE(num->rect, deck::layoutOfType(*d, QStringLiteral("obj"))->items.back()->rect);
        const QTextDocument *sd = d->storyDoc(num->storyId);
        QCOMPARE(sd->toPlainText(), QString(QChar(QChar::ObjectReplacementCharacter)));
        QCOMPARE(QTextCursor(const_cast<QTextDocument *>(sd)).charFormat().stringProperty(tp::Field), QStringLiteral("page"));
        // Apply to one slide: its own, and what new slides get stays.
        o.date = o.footer = true;
        o.footerText = QStringLiteral("Quarterly review");
        o.skipTitleSlide = false;
        deck::applyFooters(*d, o, d->pages[0].get());
        QCOMPARE(typesOf(0), (QStringList{"ctrTitle", "subTitle", "dt", "ftr", "sldNum"}));
        QCOMPARE(d->storyDoc(static_cast<const TextItem *>(d->pages[0]->items[3].get())->storyId)->toPlainText(), QStringLiteral("Quarterly review"));
        QCOMPARE(typesOf(1), (QStringList{"title", "obj", "sldNum"}));
        const int added = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("titleOnly")));
        QCOMPARE(typesOf(added), (QStringList{"title", "sldNum"}));
        // Apply to all with nothing chosen takes them all away.
        deck::applyFooters(*d, deck::FooterOptions());
        for (int i = 0; i < d->pages.size(); ++i) QVERIFY2(!typesOf(i).contains(QStringLiteral("sldNum")) && !typesOf(i).contains(QStringLiteral("ftr")), qPrintable(typesOf(i).join(',')));
        QVERIFY(!d->appData.value(QStringLiteral("footers")).toBool());
    }

    // A slide's own background, or one for all of them through the master.
    void backgroundsSetAndClear()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        deck::setSlideBackground(*d->pages[1], QColor(0x33, 0x66, 0x99));
        QCOMPARE(d->pages[1]->background, Fill::solid(ColorRef::rgb(QColor(0x33, 0x66, 0x99))));
        QVERIFY(d->pages[0]->background.type == Fill::NoFill);
        deck::setAllBackgrounds(*d, QColor(0x11, 0x22, 0x33));
        QVERIFY(d->pages[1]->background.type == Fill::NoFill);
        LayoutCache cache;
        PaintContext ctx;
        ctx.doc = d.get();
        ctx.cache = &cache;
        for (int i = 0; i < 2; ++i) QCOMPARE(Renderer::renderToImage(ctx, i, 0.1).pixelColor(3, 3), QColor(0x11, 0x22, 0x33));
    }

    // Ctrl+F1 collapses the ribbon and brings it back, as its button says.
    void ctrlF1CollapsesTheRibbon()
    {
        DeckWindow w;
        QAction *a = w.act(QStringLiteral("view.collapseRibbon"));
        QVERIFY(a);
        QCOMPARE(a->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_F1));
        const bool was = w.ribbon()->isMinimized();
        a->trigger();
        QCOMPARE(w.ribbon()->isMinimized(), !was);
        a->trigger();
        QCOMPARE(w.ribbon()->isMinimized(), was);
    }

    // The ribbon builds with nothing missing and has the commands of the
    // Home, Insert, Design, and View tabs; each of those tabs gives every
    // control its own KeyTip.
    void ribbonHasTheTabsCommands()
    {
        DeckWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        for (const char *id : {"fmt.bold", "fmt.shadow", "fmt.grow", "fmt.shrink", "fmt.clear", "case.2", "spacing.Tight", "edit.formatPainter", "para.bullets",
                               "para.numbers", "para.indentDec", "para.indentInc", "ls.1.5", "fmt.alignCenter", "tb.dirVertical", "valign.1", "cols.2", "arr.front",
                               "arr.backward", "arr.group", "arr.flipH", "slide.new", "insert.picture", "insert.table", "insert.textBox", "insert.headerFooter",
                               "design.sizeStandard", "design.sizeWidescreen", "design.formatBackground", "view.rulers", "view.gridlines", "view.guides", "view.notes",
                               "view.fit", "view.normal", "view.sorter", "view.slideShow", "zoom.in", "zoom.out", "zoom.100"})
            QVERIFY2(w.act(QString::fromLatin1(id)), id);
        QStringList tabs;
        for (int i = 0; i < w.ribbon()->tabCount(); ++i) tabs << w.ribbon()->tabName(i);
        QVERIFY(tabs.indexOf(QStringLiteral("Insert")) < tabs.indexOf(QStringLiteral("Design")));
        QVERIFY(tabs.indexOf(QStringLiteral("Design")) < tabs.indexOf(QStringLiteral("Slide Show")));
        for (const QString &name : {QStringLiteral("Home"), QStringLiteral("Insert"), QStringLiteral("Design"), QStringLiteral("View")}) {
            QVERIFY2(w.ribbon()->tab(name), qPrintable(name));
            QStringList seen;
            for (const QWidget *c : w.ribbon()->tab(name)->findChildren<QWidget *>()) {
                const QString k = keytip(c);
                if (k.isEmpty()) continue;
                QVERIFY2(k.size() <= 2 && k.indexOf(QRegularExpression(QStringLiteral("[^A-Z0-9]"))) < 0, qPrintable(name + ": " + k));
                QVERIFY2(!seen.contains(k), qPrintable(name + ": two controls have the KeyTip " + k));
                seen << k;
            }
            QVERIFY2(seen.size() > 3, qPrintable(name));
        }
    }

    // Regroup puts the objects of the group last taken apart together again, as one step that undoes. It is off until a group has been taken apart, and off again when one of its objects
    // is gone. It is in the Arrange menu and in the menu of an object.
    void regroupPutsTheLastUngroupedObjectsTogetherAgainInOneStep()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        QAction *regroup = w.act(QStringLiteral("arr.regroup"));
        QVERIFY(regroup);
        QCOMPARE(regroup->text(), QStringLiteral("Regroup"));
        QFile json(QStringLiteral(":/deck/ribbon.json"));
        QVERIFY(json.open(QIODevice::ReadOnly));
        QVERIFY(json.readAll().contains("\"arr.regroup\""));
        QVERIFY(!regroup->isEnabled());
        const QString first = placeholderOfSlide(*ed->doc(), 0, 0)->id, second = placeholderOfSlide(*ed->doc(), 0, 1)->id;
        const int objects = ed->surfaceItems().size();
        ed->select(QStringList{first, second});
        QTRY_VERIFY(w.act(QStringLiteral("arr.group"))->isEnabled());
        w.act(QStringLiteral("arr.group"))->trigger();
        QCOMPARE(ed->selectionKind(), QStringLiteral("group"));
        QCOMPARE(ed->surfaceItems().size(), objects - 1);
        QTRY_VERIFY(w.act(QStringLiteral("arr.ungroup"))->isEnabled());
        w.act(QStringLiteral("arr.ungroup"))->trigger();
        QCOMPARE(ed->selectionKind(), QStringLiteral("multi"));
        QCOMPARE(ed->surfaceItems().size(), objects);
        QTRY_VERIFY(regroup->isEnabled());
        QVERIFY(slideMenu(w).contains(QStringLiteral("arr.regroup")));
        const int steps = ed->undoStack()->count();
        regroup->trigger();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(ed->selectionKind(), QStringLiteral("group"));
        QCOMPARE(ed->surfaceItems().size(), objects - 1);
        ed->undo();
        QCOMPARE(ed->surfaceItems().size(), objects);
        // One of its objects gone: nothing to put together, and the command does nothing.
        ed->select(first);
        QTRY_VERIFY(w.act(QStringLiteral("edit.delete"))->isEnabled());
        w.act(QStringLiteral("edit.delete"))->trigger();
        QTRY_VERIFY(!regroup->isEnabled());
        const int after = ed->undoStack()->count();
        regroup->trigger();
        QCOMPARE(ed->undoStack()->count(), after);
    }

    // Regroup puts back exactly what was taken apart, or does nothing and says why: an object deleted, taken to another slide, or put into another group since each stop it, whole (no partial
    // group), with no step made.
    void regroupRefusesWhenItCannotPutTheWholeSetBack()
    {
        enum Spoil { Delete, OtherSlide, OtherGroup };
        for (Spoil spoil : {Delete, OtherSlide, OtherGroup}) {
            Editor ed;
            ed.setDocument(deck::newPresentation());
            deck::addSlide(*ed.doc(), *deck::layoutOfType(*ed.doc(), QStringLiteral("title"), QString()));
            ed.setCurrentPage(0);
            QStringList ids;
            for (int i = 0; i < 4; ++i) {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(72 + 100 * i, 300, 72, 72);
                ids << ed.addItem(s);
            }
            QStringList said;
            QObject::connect(&ed, &Editor::status, &ed, [&](const QString &text) { said << text; });
            ed.select(ids);
            ed.groupSelection();
            ed.ungroupSelection();
            QVERIFY(ed.canRegroup());
            const int before = ed.surfaceItems().size();
            if (spoil == Delete) {
                ed.select(ids[1]);
                ed.deleteSelection();
            } else if (spoil == OtherSlide) {
                auto &from = ed.doc()->pages[0]->items;
                for (size_t i = 0; i < from.size(); ++i)
                    if (from[i]->id == ids[2]) {
                        ed.doc()->pages[1]->items.push_back(from[i]);
                        from.erase(from.begin() + i);
                        break;
                    }
            } else {
                ed.select(QStringList{ids[0], ids[3]});
                ed.groupSelection();   // (now in a group of its own)
            }
            const int after = ed.surfaceItems().size(), steps = ed.undoStack()->count();
            QVERIFY(!ed.canRegroup());
            said.clear();
            ed.regroup();
            QCOMPARE(said.size(), 1);
            QVERIFY2(said[0].startsWith(QStringLiteral("The group can't be put back")), qPrintable(said[0]));
            QCOMPARE(ed.undoStack()->count(), steps);
            QCOMPARE(int(ed.surfaceItems().size()), after);
            QVERIFY(before >= after);
            for (const ItemPtr &it : ed.surfaceItems()) QVERIFY(it->type() != ItemType::Group || spoil == OtherGroup);   // no partial group
        }
    }

    // Taking several groups apart at once remembers each; Regroup puts them all back in one step, each with its own name, description, link, and the number its animations aim at, and an undo and
    // a Regroup again works.
    void regroupRestoresEveryGroupWithWhatItKept()
    {
        Editor ed;
        ed.setDocument(deck::newPresentation());
        ed.setCurrentPage(0);
        QList<QStringList> members;
        QStringList groups;
        for (int g = 0; g < 3; ++g) {
            QStringList ids;
            for (int i = 0; i < 2 + g % 2; ++i) {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(20 + 90 * g, 300 + 60 * i, 72, 40);
                ids << ed.addItem(s);
            }
            members << ids;
            ed.select(ids);
            ed.groupSelection();
            groups << ed.selection().first();
        }
        Page &slide = *ed.doc()->pages[0];
        auto *second = static_cast<GroupItem *>(ed.doc()->item(groups[1]));
        second->name = QStringLiteral("Second group");
        second->altText = QStringLiteral("Described");
        second->hyperlink = QStringLiteral("https://example.com/");
        const int number = deck::shapeNumber(slide, groups[1]);
        QVERIFY(number > 0);
        const deck::EffectKind *kind = deck::effectKind(QStringLiteral("entr.fade"));
        QVERIFY(kind);
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(*kind, number));
        deck::setAnimations(*ed.doc(), slide, seq);
        QVERIFY(deck::readAnimations(slide, ed.doc()).effects.size() == 1);
        ed.select(groups);
        ed.ungroupSelection();
        QCOMPARE(int(ed.surfaceItems().size()) >= 7, true);
        QVERIFY(ed.canRegroup());
        const int steps = ed.undoStack()->count();
        ed.regroup();
        QCOMPARE(ed.undoStack()->count(), steps + 1);   // one step for all three
        QCOMPARE(ed.selection().size(), 3);
        int found = 0;
        for (const QString &id : ed.selection()) {
            auto *g = static_cast<GroupItem *>(ed.doc()->item(id));
            QVERIFY(g && g->type() == ItemType::Group);
            QStringList kids;
            for (const ItemPtr &c : g->children) kids << c->id;
            for (const QStringList &m : members)
                if (QSet<QString>(kids.begin(), kids.end()) == QSet<QString>(m.begin(), m.end())) ++found;
            if (kids.contains(members[1][0])) {
                QCOMPARE(g->name, QStringLiteral("Second group"));
                QCOMPARE(g->altText, QStringLiteral("Described"));
                QCOMPARE(g->hyperlink, QStringLiteral("https://example.com/"));
                QCOMPARE(g->sourceId, number);
                const deck::AnimSequence back = deck::readAnimations(slide, ed.doc());
                QCOMPARE(back.effectsOf(g->sourceId).size(), 1);
            }
        }
        QCOMPARE(found, 3);
        ed.undo();
        QVERIFY(ed.canRegroup());   // (back to the objects apart: it can be done again)
        ed.regroup();
        QCOMPARE(ed.selection().size(), 3);
    }

    // Arrange All and Cascade leave a minimized window minimized and a full screen one as it is (they are not forced to normal), count only the windows they place, and keep each window inside the
    // free area of the screen (the test display has one screen: that each window goes to its own screen could not be tried).
    void arrangeAndCascadeLeaveMinimizedAndFullScreenWindowsAlone()
    {
        DeckWindow w;
        w.show();
        QList<QPointer<AppWindow>> others;
        for (AppWindow *a : AppWindow::windows())
            if (a != &w && a->isVisible()) others << a;
        for (const QPointer<AppWindow> &a : others) a->hide();
        std::unique_ptr<DeckWindow> second(new DeckWindow), third(new DeckWindow);
        second->show();
        third->show();
        QTRY_VERIFY(second->isVisible() && third->isVisible());
        second->showMinimized();
        if (!second->isMinimized()) QSKIP("this display does not minimize windows");
        const QRect area = w.screen()->availableGeometry();
        AppWindow::arrangeInColumns({&w, second.get(), third.get()});
        QVERIFY(second->isMinimized());   // (not forced to normal)
        // Two windows were placed: each has half the width.
        QCOMPARE(qAbs(w.pos().x() - third->pos().x()), area.width() / 2);
        AppWindow::cascade({&w, second.get(), third.get()});
        QVERIFY(second->isMinimized());
        third->showFullScreen();
        if (third->isFullScreen()) {
            const QRect was = third->geometry();
            AppWindow::cascade({&w, third.get()});
            AppWindow::arrangeInColumns({&w, third.get()});
            QVERIFY(third->isFullScreen());
            QCOMPARE(third->geometry(), was);
            QCOMPARE(w.geometry().width(), area.width());   // (alone in its screen, it has all of it)
        }
        for (const QPointer<AppWindow> &a : others)
            if (a) a->show();
    }

    // The stack is kept inside the free area of the screen and starts again at the corner when the next window would run off it.
    void cascadeStaysInsideTheScreenAndWraps()
    {
        std::vector<std::unique_ptr<DeckWindow>> made;
        QList<AppWindow *> wins;
        for (int i = 0; i < 9; ++i) {
            made.emplace_back(new DeckWindow);
            made.back()->show();
            wins << made.back().get();
        }
        QList<QPointer<AppWindow>> others;
        for (AppWindow *a : AppWindow::windows())
            if (!wins.contains(a) && a->isVisible()) others << a;
        for (const QPointer<AppWindow> &a : others) a->hide();
        const QRect area = wins.first()->screen()->availableGeometry();
        // Each is as large as the area allows a few steps of the stack: three quarters of its width and height, or its least.
        for (AppWindow *a : wins) a->resize(std::max(a->minimumWidth(), area.width() * 3 / 4), std::max(a->minimumHeight(), area.height() * 3 / 4));
        QTRY_VERIFY(wins.first()->width() > 0);
        if (wins.first()->frameGeometry().width() > area.width() || wins.first()->frameGeometry().height() > area.height()) QSKIP("the windows are larger than the screen's free area here");
        AppWindow::cascade(wins);
        QList<QPoint> corners;
        for (AppWindow *a : wins) {
            const QRect frame = a->frameGeometry();
            QVERIFY2(frame.left() >= area.left() && frame.top() >= area.top() && frame.right() <= area.right() && frame.bottom() <= area.bottom(), qPrintable(QStringLiteral("a window is off the screen's free area")));
            corners << frame.topLeft();
        }
        // The stack began again at least once, at the same corner as the first.
        QVERIFY(corners.mid(1).contains(corners.first()));
        for (const QPointer<AppWindow> &a : others)
            if (a) a->show();
    }

    // Where the window system places the windows itself a program's placing is ignored: the two commands are off, with the reason for a tooltip, and the placing does nothing.
    void arrangeAndCascadeAreOffWhereWindowsCantBePlaced()
    {
        const auto back = qScopeGuard([] { AppWindow::forceWindowPlacementForTest(-1); });
        AppWindow::forceWindowPlacementForTest(0);
        DeckWindow w;
        w.show();
        for (const char *id : {"win.arrange", "win.cascade"}) {
            QVERIFY(!w.act(QLatin1String(id))->isEnabled());
            QVERIFY(!AppWindow::windowPlacementNote().isEmpty());
            QCOMPARE(w.act(QLatin1String(id))->toolTip(), AppWindow::windowPlacementNote());
        }
        const QRect was = w.geometry();
        AppWindow::arrangeInColumns({&w});
        AppWindow::cascade({&w});
        QCOMPARE(w.geometry(), was);
        AppWindow::forceWindowPlacementForTest(1);
        DeckWindow other;
        QVERIFY(other.act(QStringLiteral("win.arrange"))->isEnabled() && other.act(QStringLiteral("win.cascade"))->isEnabled());
    }

    // The ribbon file defines the groups of the Playback, Picture Format, Shape Format, and Chart Format tabs once (the loader's templates) and the tabs refer to them: no two of the groups Accessibility, Arrange, and Size are copies
    // of each other.
    void ribbonGroupsAreDefinedOnceAndReferredTo()
    {
        QFile file(QStringLiteral(":/deck/ribbon.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        const QJsonObject templates = root.value(QStringLiteral("templates")).toObject();
        QVERIFY(templates.contains(QStringLiteral("accessibilityGroup")) && templates.contains(QStringLiteral("arrangeGroup")) && templates.contains(QStringLiteral("sizeGroup")));
        QHash<QString, QString> seen;   // the group's content (without its keytip) -> where
        int uses = 0;
        for (const QJsonValue &tab : root.value(QStringLiteral("tabs")).toArray())
            for (const QJsonValue &gv : tab.toObject().value(QStringLiteral("groups")).toArray()) {
                QJsonObject g = gv.toObject();
                const QString where = tab.toObject().value(QStringLiteral("name")).toString() + QLatin1Char('/') + g.value(QStringLiteral("name")).toString();
                if (g.contains(QStringLiteral("use"))) {
                    QVERIFY2(templates.contains(g.value(QStringLiteral("use")).toString()), qPrintable(where));
                    ++uses;
                    continue;
                }
                if (g.value(QStringLiteral("name")).toString() != QLatin1String("Accessibility") && g.value(QStringLiteral("name")).toString() != QLatin1String("Arrange") && g.value(QStringLiteral("name")).toString() != QLatin1String("Size")) continue;
                g.remove(QStringLiteral("keytip"));
                g.remove(QStringLiteral("name"));
                const QString key = QString::fromUtf8(QJsonDocument(g).toJson(QJsonDocument::Compact));
                if (g.value(QStringLiteral("items")).toArray().size() > 1) QVERIFY2(!seen.contains(key) || seen.value(key) == where, qPrintable(where + QStringLiteral(" copies ") + seen.value(key)));
                seen.insert(key, where);
            }
        QCOMPARE(uses, 10);
        // The tabs made from them have the groups (with the keytip each tab chose).
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        for (const char *tab : {"Playback", "Picture Format", "Shape Format"}) {
            QWidget *t = w.ribbon()->tab(QLatin1String(tab));
            QVERIFY(t);
            QVERIFY2(t->findChild<MeasureSpin *>(QStringLiteral("shapeHeight")), tab);
        }
    }

    // A presentation shows no rulers until asked, and no outline around every
    // object; the View tab's check boxes turn the ruler, gridlines, and guides on.
    void normalViewDefaults()
    {
        DeckWindow w;
        QVERIFY(!w.editor()->view.rulers);
        QVERIFY(!w.editor()->view.boundaries);
        QVERIFY(w.canvas()->hRuler()->isHidden() && w.canvas()->vRuler()->isHidden());
        QVERIFY(!w.act("view.rulers")->isChecked() && !w.act("view.gridlines")->isChecked() && !w.act("view.guides")->isChecked());
        w.act("view.rulers")->trigger();
        QVERIFY(w.editor()->view.rulers);
        QVERIFY(!w.canvas()->hRuler()->isHidden() && !w.canvas()->vRuler()->isHidden());
        QVERIFY(w.act("view.rulers")->isChecked());
        w.act("view.rulers")->trigger();
        QVERIFY(w.canvas()->hRuler()->isHidden());
        w.act("view.gridlines")->trigger();
        w.act("view.guides")->trigger();
        QVERIFY(w.canvas()->gridlines() && w.canvas()->guides());
        // The boxes are the commands'.
        QCheckBox *ruler = nullptr;
        for (QCheckBox *b : w.ribbon()->findChildren<QCheckBox *>())
            if (b->text() == QStringLiteral("Ruler")) ruler = b;
        QVERIFY(ruler);
        ruler->click();
        QVERIFY(w.editor()->view.rulers);
        QVERIFY(ruler->isChecked());
    }

    // A placeholder is outlined (dotted) while it is empty or selected, and a
    // slide's objects aren't outlined the way every object is in the other apps.
    void placeholdersAreOutlinedOnlyWhileEmptyOrSelected()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        Editor *ed = w.editor();
        auto outlined = [&] {
            const QImage img = w.canvas()->viewport()->grab().toImage();
            const auto *title = static_cast<const TextItem *>(ed->doc()->pages[0]->items[0].get());
            const QPoint at = w.canvas()->pageToView(QPointF(title->rect.center().x(), title->rect.top())).toPoint();
            int marks = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -20; dx < 20; ++dx) {
                    const QColor c = img.pixelColor(at.x() + dx, at.y() + dy);
                    marks += c.lightness() < 235;
                }
            return marks;
        };
        QVERIFY(outlined() > 3);   // empty
        auto *title = static_cast<TextItem *>(ed->doc()->pages[0]->items[0].get());
        ed->doc()->storyDoc(title->storyId)->setPlainText(QStringLiteral("Hi"));
        ed->notifyLive();
        QCOMPARE(outlined(), 0);   // text in it, not selected
        ed->select(title->id);
        QVERIFY(outlined() > 3);   // selected
        ed->clearSelection();
        QCOMPARE(outlined(), 0);
    }

    // The status bar: the slide's place, Notes, the views, and a zoom slider
    // with its percent and a fit button.
    void statusBarShowsSlideAndZoom()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        auto *place = w.findChild<QLabel *>(QStringLiteral("slideNumber"));
        QVERIFY(place);
        QCOMPARE(place->text(), QStringLiteral("Slide 1 of 1"));
        w.newSlide();
        QTRY_COMPARE(place->text(), QStringLiteral("Slide 2 of 2"));
        QVERIFY(w.act("view.sorter")->isEnabled());
        QVERIFY(w.act("view.normal")->isChecked());
        // Notes shows and hides the notes below the slide.
        QVERIFY(!w.notesPane()->isHidden());
        QTRY_VERIFY(w.act("view.notes")->isChecked());
        w.act("view.notes")->trigger();
        QVERIFY(w.notesPane()->isHidden());
        QTRY_VERIFY(!w.act("view.notes")->isChecked());
        w.act("view.notes")->trigger();
        QVERIFY(!w.notesPane()->isHidden());
        // Zoom: the slider zooms, the label follows the canvas, and Fit comes back to the window.
        auto *slider = w.findChild<QSlider *>(QStringLiteral("zoomSlider"));
        auto *percent = w.findChild<QLabel *>(QStringLiteral("zoomPercent"));
        QVERIFY(slider && percent);
        slider->setValue(0);
        QCOMPARE(w.canvas()->zoom(), 1.0);
        QCOMPARE(percent->text(), QStringLiteral("100%"));
        w.canvas()->setZoom(0.5);
        QCOMPARE(percent->text(), QStringLiteral("50%"));
        w.act("view.fit")->trigger();
        QVERIFY(w.canvas()->fitMode() == Canvas::Fit::WholePage);
        w.act("zoom.200")->trigger();
        QCOMPARE(w.canvas()->zoom(), 2.0);
    }

    // The same typed zoom as in every app: 81 in the box the percent opens; the slide view takes 10 to 4000, and the Slide Sorter the sizes its thumbnails have (40 to 250).
    void aZoomTypedInTheStatusBarBoxIsTaken()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        fillSlides(w, {"One", "Two"});
        auto *shown = w.findChild<QLabel *>(QStringLiteral("zoomPercent"));
        QVERIFY(shown && w.act("zoom.dialog"));
        QCOMPARE(shown->toolTip(), QStringLiteral("Click to type a zoom."));
        w.canvas()->zoomToFit(Canvas::Fit::WholePage);
        CHECK_TYPED_ZOOM(shown, w.canvas()->zoom(), 10, 4000);
        QVERIFY(w.canvas()->fitMode() == Canvas::Fit::None);
        w.act("view.sorter")->trigger();
        CHECK_TYPED_ZOOM(shown, w.slideSorter()->zoom(), 40, 250);
        w.act("view.normal")->trigger();
    }

    // The slide size from the window is one step that undoes, and the
    // thumbnails take the slides' new shape.
    void slideSizeFromTheWindow()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        const QRectF before = ed->doc()->pages[0]->items[0]->rect;
        w.setSlideSize(QSizeF(deck::kStandardWidth, deck::kStandardHeight));
        QCOMPARE(ed->doc()->pageSize(), QSizeF(720, 540));
        QVERIFY(ed->doc()->pages[0]->items[0]->rect != before);
        QTRY_COMPARE(w.slidesPane()->iconSize(), QSize(168, 126));
        QTRY_VERIFY(w.act("design.sizeStandard")->isChecked());
        QVERIFY(!w.act("design.sizeWidescreen")->isChecked());
        ed->undo();
        QCOMPARE(ed->doc()->pageSize(), QSizeF(960, 540));
        QCOMPARE(ed->doc()->pages[0]->items[0]->rect, before);
        QTRY_VERIFY(w.act("design.sizeWidescreen")->isChecked());
    }

    // Format Background and Header & Footer from the window are steps that undo.
    void backgroundAndFooterFromTheWindow()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        w.setBackground(QColor(0x33, 0x66, 0x99), false);
        QCOMPARE(ed->doc()->pages[1]->background, Fill::solid(ColorRef::rgb(QColor(0x33, 0x66, 0x99))));
        QVERIFY(ed->doc()->pages[0]->background.type == Fill::NoFill);
        ed->undo();
        QVERIFY(ed->doc()->pages[1]->background.type == Fill::NoFill);
        w.setBackground(QColor(0x11, 0x22, 0x33), true);
        QCOMPARE(ed->doc()->masters[0]->background, Fill::solid(ColorRef::rgb(QColor(0x11, 0x22, 0x33))));
        ed->undo();
        QCOMPARE(ed->doc()->masters[0]->background, Fill::solid(ColorRef::rgb(Qt::white)));

        deck::FooterOptions o;
        o.slideNumber = true;
        o.skipTitleSlide = true;
        w.applyFooters(o, true);
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), 2);
        QCOMPARE(int(ed->doc()->pages[1]->items.size()), 3);
        ed->undo();
        QCOMPARE(int(ed->doc()->pages[1]->items.size()), 2);
        QVERIFY(!ed->doc()->appData.value(QStringLiteral("footers")).toBool());
    }

    // The Header & Footer dialog hands back what was chosen and which button.
    void headerFooterDialogReturnsTheChoice()
    {
        deck::FooterOptions o;
        o.slideNumber = true;
        o.footerText = QStringLiteral("Quarterly");
        HeaderFooterDialog dlg(o);
        QVERIFY(dlg.options().slideNumber && !dlg.options().date && !dlg.options().footer);
        QVERIFY(!dlg.findChild<QLineEdit *>(QStringLiteral("footerText"))->isEnabled());   // until Footer is checked
        dlg.findChild<QCheckBox *>(QStringLiteral("footer"))->setChecked(true);
        dlg.findChild<QCheckBox *>(QStringLiteral("date"))->setChecked(true);
        dlg.findChild<QCheckBox *>(QStringLiteral("skipTitle"))->setChecked(true);
        dlg.findChild<QLineEdit *>(QStringLiteral("footerText"))->setText(QStringLiteral("Q3 review"));
        const deck::FooterOptions got = dlg.options();
        QVERIFY(got.date && got.slideNumber && got.footer && got.skipTitleSlide);
        QCOMPARE(got.footerText, QStringLiteral("Q3 review"));
        dlg.findChild<QPushButton *>(QStringLiteral("applyToAll"))->click();
        QCOMPARE(dlg.result(), int(QDialog::Accepted));
        QVERIFY(dlg.applyToAll());
        HeaderFooterDialog one(o);
        one.findChild<QPushButton *>(QStringLiteral("apply"))->click();
        QCOMPARE(one.result(), int(QDialog::Accepted));
        QVERIFY(!one.applyToAll());
    }

    // The dialog gives back what it doesn't show as it was: a fixed date's text, the date's field, and that the date or the number is the text typed in
    // the master, so that Apply to All with only the footer's text changed leaves them.
    void headerFooterDialogKeepsWhatItDoesNotShow()
    {
        deck::FooterOptions o;
        o.date = true;
        o.slideNumber = true;
        o.footer = true;
        o.footerText = QStringLiteral("Quarterly");
        o.dateText = QStringLiteral("May 19, 2003");
        o.dateCode = QStringLiteral("datetime:M/d/yyyy");
        o.dateFromMaster = true;
        o.numberFromMaster = true;
        HeaderFooterDialog dlg(o);
        dlg.findChild<QLineEdit *>(QStringLiteral("footerText"))->setText(QStringLiteral("Q3 review"));
        const deck::FooterOptions got = dlg.options();
        QCOMPARE(got.footerText, QStringLiteral("Q3 review"));
        QVERIFY(got.date && got.slideNumber && got.footer);
        QCOMPARE(got.dateText, o.dateText);
        QCOMPARE(got.dateCode, o.dateCode);
        QVERIFY(got.dateFromMaster && got.numberFromMaster);
        // What it does show it changes: the date turned off.
        dlg.findChild<QCheckBox *>(QStringLiteral("date"))->setChecked(false);
        QVERIFY(!dlg.options().date);
    }

    // A gallery's pictures are drawn when it is first painted (the ones in the ribbon's menus are built with the window and shown much later).
    void layoutGalleryDrawsItsPicturesWhenFirstPainted()
    {
        DeckWindow w;
        LayoutGallery g(w.editor());
        g.resize(g.sizeHint());
        const QImage img = g.grab().toImage();
        // (each picture is a white slide; the gallery's own ground is not white)
        int white = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (img.pixelColor(x, y) == QColor(Qt::white)) ++white;
        QVERIFY2(white > 9 * 1000, qPrintable(QString::number(white)));
    }

    // New Slide's gallery shows each layout as a picture and says which was chosen.
    void layoutGalleryShowsEachLayout()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        LayoutGallery g(ed);
        QCOMPARE(g.count(), 9);
        QCOMPARE(g.typeAt(0), QStringLiteral("title"));
        QCOMPARE(g.typeAt(8), QStringLiteral("picTx"));
        QCOMPARE(layoutPicture(*ed->doc(), *deck::layoutOfType(*ed->doc(), QStringLiteral("obj")), 112).size(), QSize(112, 63));
        auto busy = [&](const QString &type) {
            const QImage img = layoutPicture(*ed->doc(), *deck::layoutOfType(*ed->doc(), type), 112);
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (img.pixelColor(x, y) != QColor(Qt::white)) return true;
            return false;
        };
        QVERIFY(busy(QStringLiteral("obj")));
        QVERIFY(busy(QStringLiteral("twoObj")));
        QVERIFY(!busy(QStringLiteral("blank")));
        QSignalSpy chosen(&g, &LayoutGallery::chosen);
        QTest::keyClick(&g, Qt::Key_Right);
        QTest::keyClick(&g, Qt::Key_Right);
        QTest::keyClick(&g, Qt::Key_Down);
        QTest::keyClick(&g, Qt::Key_Return);
        QCOMPARE(chosen.count(), 1);
        QCOMPARE(chosen.first().first().toString(), g.typeAt(4));   // the middle of the second row
    }

    // The layouts gallery in the New Slide menu makes a slide with the layout
    // chosen, and the one in the Layout menu changes the slide's.
    void layoutMenusUseTheGallery()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        // In the order the ribbon built them: Home's New Slide and Layout, then Insert's New Slide.
        QList<LayoutGallery *> galleries;
        for (QMenu *m : w.findChildren<QMenu *>())
            if (auto *g = m->findChild<LayoutGallery *>()) galleries << g;
        QCOMPARE(galleries.size(), 3);
        LayoutGallery *newSlide = galleries.at(0), *layout = galleries.at(1);
        for (int i = 0; i < 6; ++i) QTest::keyClick(newSlide, Qt::Key_Right);
        QTest::keyClick(newSlide, Qt::Key_Return);   // Title Only
        QCOMPARE(int(ed->doc()->pages.size()), 2);
        QCOMPARE(deck::layoutType(*ed->doc()->masterFor(*ed->doc()->pages[1])), QStringLiteral("titleOnly"));
        QCOMPARE(ed->currentPage(), 1);
        QTest::keyClick(layout, Qt::Key_Home);
        QTest::keyClick(layout, Qt::Key_Return);   // Title Slide
        QCOMPARE(deck::layoutType(*ed->doc()->masterFor(*ed->doc()->pages[1])), QStringLiteral("title"));
        QCOMPARE(int(ed->doc()->pages.size()), 2);
    }

    // Insert > Pictures centers the picture on the slide at its natural size, one
    // step that undoes; Insert > Table puts a table there too.
    void insertPictureAndTable()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage image(200, 100, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(dir.filePath(QStringLiteral("red.png"))));
        QFile text(dir.filePath(QStringLiteral("notes.txt")));
        QVERIFY(text.open(QIODevice::WriteOnly));
        text.write("not a picture");
        text.close();
        DeckWindow w;
        Editor *ed = w.editor();
        const int before = int(ed->doc()->pages[0]->items.size());
        QVERIFY(!w.insertPicture(dir.filePath(QStringLiteral("notes.txt"))));
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), before);
        QVERIFY(w.insertPicture(dir.filePath(QStringLiteral("red.png"))));
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), before + 1);
        const auto *pic = dynamic_cast<const PictureItem *>(ed->doc()->pages[0]->items.back().get());
        QVERIFY(pic);
        QCOMPARE(pic->rect, QRectF(480 - 75, 270 - 37.5, 150, 75));
        QCOMPARE(ed->selection(), QStringList{pic->id});
        ed->undo();
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), before);
        // Dropped on the slide, it goes where it was dropped.
        Q_EMIT w.canvas()->insertFilesWanted({dir.filePath(QStringLiteral("red.png"))}, QPointF(100, 50));
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), before + 1);
        QCOMPARE(ed->doc()->pages[0]->items.back()->rect.topLeft(), QPointF(100, 50));
        ed->undo();

        w.insertTable(3, 4);
        const auto *table = dynamic_cast<const TableItem *>(ed->doc()->pages[0]->items.back().get());
        QVERIFY(table);
        QCOMPARE(table->rows, 3);
        QCOMPARE(table->cols, 4);
        QCOMPARE(table->rect.center(), QPointF(480, 270));
        QCOMPARE(QTextCursor(ed->doc()->storyDoc(table->cells[0].storyId)).charFormat().fontPointSize(), 18.0);
    }

    void duplicateSlideCopiesNotes()
    {
        auto d = deck::newPresentation();
        d->storyDoc(d->pages[0]->notesStoryId)->setPlainText(QStringLiteral("Say hello"));
        const int i = deck::duplicateSlide(*d, 0);
        QCOMPARE(i, 1);
        QCOMPARE(deck::notesText(*d, *d->pages[1]), QStringLiteral("Say hello"));
        QVERIFY(d->pages[1]->notesStoryId != d->pages[0]->notesStoryId);
        QVERIFY(d->pages[1]->items[0]->id != d->pages[0]->items[0]->id);
    }

    // Typing in the notes under the slide changes the words and leaves the formatting of the rest: a note that came from a file with bold, a link, and a bulleted
    // list keeps them all through an edit at the end, in the middle, and in the list, and Undo gives the note back exactly.
    void typingInFormattedNotesKeepsTheirFormatting()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        QTextDocument *story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        story->clear();
        QTextCursor c(story);
        QTextCharFormat bold, link, plain;
        bold.setFontWeight(QFont::Bold);
        link.setAnchor(true);
        link.setAnchorHref(QStringLiteral("https://example.com/talk"));
        c.insertText(QStringLiteral("Bold"), bold);
        c.insertText(QStringLiteral(" middle "), plain);
        c.insertText(QStringLiteral("link"), link);
        c.insertBlock();
        c.insertText(QStringLiteral("point"), plain);
        c.createList(QTextListFormat::ListDisc);
        auto signature = [&] {
            QStringList out;
            const QTextDocument *sd = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
            for (QTextBlock b = sd->begin(); b.isValid(); b = b.next()) {
                out << QStringLiteral("block|%1").arg(b.textList() ? b.textList()->format().style() : 0);
                for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                    const QTextCharFormat cf = it.fragment().charFormat();
                    out << QStringLiteral("%1|%2|%3").arg(it.fragment().text()).arg(cf.fontWeight() > QFont::Normal).arg(cf.isAnchor() ? cf.anchorHref() : QString());
                }
            }
            return out;
        };
        const QStringList before = signature();
        QVERIFY(before.contains(QStringLiteral("Bold|1|")));
        QVERIFY(before.contains(QStringLiteral("link|0|https://example.com/talk")));
        QVERIFY(before.contains(QStringLiteral("block|%1").arg(int(QTextListFormat::ListDisc))));
        NotesPane *pane = w.notesPane();
        pane->reload();
        QCOMPARE(pane->toPlainText(), QStringLiteral("Bold middle link\npoint"));
        // At the end (in the list item), in the middle, and at the start.
        pane->moveCursor(QTextCursor::End);
        QTest::keyClicks(pane, QStringLiteral("er"));
        pane->commit();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("Bold middle link\npointer"));
        QStringList after = signature();
        QVERIFY(after.contains(QStringLiteral("Bold|1|")));
        QVERIFY(after.contains(QStringLiteral("link|0|https://example.com/talk")));
        QVERIFY(after.contains(QStringLiteral("block|%1").arg(int(QTextListFormat::ListDisc))));
        QTextCursor mid = pane->textCursor();
        mid.setPosition(8);
        pane->setTextCursor(mid);
        QTest::keyClicks(pane, QStringLiteral("XY"));
        pane->commit();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("Bold midXYdle link\npointer"));
        after = signature();
        QVERIFY(after.contains(QStringLiteral("Bold|1|")));
        QVERIFY(after.contains(QStringLiteral("link|0|https://example.com/talk")));
        // Each commit is one step, and Undo gives the note back as it was.
        ed->undo();
        ed->undo();
        QCOMPARE(signature(), before);
    }

    // The words of a story are replaced where they differ and nowhere else: a note of 4,000 alternating bold and plain runs keeps every one of them when a letter is
    // added at its end, in the middle, and when one is taken away; a note that is replaced by the same words is not touched.
    void replacingStoryTextTouchesOnlyWhatDiffers()
    {
        QTextDocument story;
        QTextCursor c(&story);
        QTextCharFormat bold, plain;
        bold.setFontWeight(QFont::Bold);
        QString words;
        for (int i = 0; i < 4000; ++i) {
            c.insertText(QStringLiteral("ab"), i % 2 ? bold : plain);
            words += QStringLiteral("ab");
        }
        auto fragments = [&] {
            int n = 0;
            for (QTextBlock::iterator it = story.begin().begin(); !it.atEnd(); ++it) ++n;
            return n;
        };
        QCOMPARE(fragments(), 4000);
        jp::replaceStoryText(&story, words);
        QCOMPARE(fragments(), 4000);
        jp::replaceStoryText(&story, words + QLatin1Char('c'));
        QCOMPARE(story.toPlainText(), words + QLatin1Char('c'));
        QCOMPARE(fragments(), 4000);
        QString middle = words + QLatin1Char('c');
        middle.insert(4000, QStringLiteral("X"));
        jp::replaceStoryText(&story, middle);
        QCOMPARE(story.toPlainText(), middle);
        QVERIFY(fragments() >= 4000 && fragments() <= 4003);
        jp::replaceStoryText(&story, middle.left(middle.size() - 3));
        QCOMPARE(story.toPlainText(), middle.left(middle.size() - 3));
        QVERIFY(fragments() >= 3998);
        // New paragraphs, and everything taken away.
        jp::replaceStoryText(&story, QStringLiteral("one\ntwo\n\nfour"));
        QCOMPARE(story.toPlainText(), QStringLiteral("one\ntwo\n\nfour"));
        QCOMPARE(story.blockCount(), 4);
        jp::replaceStoryText(&story, QString());
        QVERIFY(story.toPlainText().isEmpty());
        QCOMPARE(story.blockCount(), 1);
    }

    // Which words are bold, which are linked, and which paragraphs are bulleted, as one text: what an edit must not move onto other words.
    static QString lookOf(const QTextDocument *story)
    {
        QStringList bold, linked, bullets, plainBlocks;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
            (b.textList() ? bullets : plainBlocks) << b.text();
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat cf = it.fragment().charFormat();
                if (cf.fontWeight() > QFont::Normal) bold << it.fragment().text();
                if (cf.isAnchor()) linked << it.fragment().text() + QLatin1Char('>') + cf.anchorHref();
            }
        }
        return QStringLiteral("bold=%1 linked=%2 bullets=%3 plain=%4").arg(bold.join(QLatin1Char(',')), linked.join(QLatin1Char(',')), bullets.join(QLatin1Char(',')), plainBlocks.join(QLatin1Char(',')));
    }

    // "start " then bold BOLD, " mid ", a link, " end"; a second paragraph; a bulleted last paragraph.
    static void formattedNote(QTextDocument *story, bool boldFirst = false)
    {
        story->clear();
        QTextCursor c(story);
        QTextCharFormat bold, link, plain;
        bold.setFontWeight(QFont::Bold);
        link.setAnchor(true);
        link.setAnchorHref(QStringLiteral("https://example.com/l"));
        c.insertText(QStringLiteral("start "), boldFirst ? bold : plain);
        c.insertText(QStringLiteral("BOLD"), bold);
        c.insertText(QStringLiteral(" mid "), plain);
        c.insertText(QStringLiteral("LINK"), link);
        c.insertText(QStringLiteral(" end"), plain);
        c.insertBlock();
        c.insertText(QStringLiteral("two"), plain);
        c.insertBlock();
        c.insertText(QStringLiteral("item"), plain);
        c.createList(QTextListFormat::ListDisc);
    }

    // Typing after select all: nothing of the old note is kept, so the new words take the first paragraph's look (plain, not the bullet the last paragraph was), as
    // they did before notes kept their formatting.
    void replacingAllTheNotesTakesTheFirstParagraphsLook()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        QTextDocument *story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        formattedNote(story);
        QVERIFY(story->lastBlock().textList());
        NotesPane *pane = w.notesPane();
        pane->reload();
        pane->setFocus();
        QTest::keyClick(pane, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(pane, Qt::Key_Delete);
        QTest::keyClicks(pane, QStringLiteral("fresh"));
        pane->commit();
        story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("fresh"));
        QCOMPARE(story->blockCount(), 1);
        QVERIFY(!story->firstBlock().textList());
        QCOMPARE(lookOf(story), QStringLiteral("bold= linked= bullets= plain=fresh"));
        // A note whose first paragraph is bold and in a list gives both to what replaces it.
        QTextDocument *again = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        again->clear();
        QTextCursor c(again);
        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        c.insertText(QStringLiteral("head"), bold);
        c.createList(QTextListFormat::ListDisc);
        c.insertBlock();
        c.insertText(QStringLiteral("tail"));
        jp::replaceStoryText(again, QStringLiteral("new\nnext"));
        QCOMPARE(lookOf(again), QStringLiteral("bold=new,next linked= bullets=new,next plain="));
    }

    void replacingAllOfAStoryTakesTheFirstParagraphsLook()
    {
        QTextDocument story;
        formattedNote(&story, true);
        jp::replaceStoryText(&story, QStringLiteral("fresh"));
        QCOMPARE(lookOf(&story), QStringLiteral("bold=fresh linked= bullets= plain=fresh"));
        QCOMPARE(story.blockCount(), 1);
        jp::replaceStoryText(&story, QString());
        QVERIFY(story.toPlainText().isEmpty());
        QCOMPARE(story.blockCount(), 1);
        QVERIFY(!story.firstBlock().textList());
    }

    // An edit at the start and one at the end, with no pause between them, are two changes: the bold run, the link, and the bullet between them stay, whether the caret
    // went to the end by a key or by a click.
    void twoEditsWithoutAPauseKeepTheFormattingBetweenThem()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        w.resize(900, 700);
        w.show();
        QTextDocument *story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        formattedNote(story);
        const QString want = QStringLiteral("bold=BOLD linked=LINK>https://example.com/l bullets=item");
        NotesPane *pane = w.notesPane();
        pane->reload();
        pane->setFocus();
        for (const bool byClick : {false, true}) {
            QTest::keyClick(pane, Qt::Key_Home, Qt::ControlModifier);
            QTest::keyClicks(pane, QStringLiteral("X"));
            QVERIFY(pane->hasTyping());
            if (byClick) {
                const QRect last = pane->cursorRect(QTextCursor(pane->document()->lastBlock()));
                QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(pane->viewport()->width() - 2, last.center().y()));
                QVERIFY2(!pane->hasTyping(), "the click saved what was typed");
            } else {
                QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
                QVERIFY2(!pane->hasTyping(), "moving the caret away saved what was typed");
            }
            QTest::keyClicks(pane, byClick ? QStringLiteral("Z") : QStringLiteral("Y"));
            pane->commit();
            story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
            QVERIFY2(lookOf(story).startsWith(want), qPrintable(lookOf(story)));
        }
        QVERIFY(deck::notesText(*ed->doc(), *ed->doc()->pages[0]).startsWith(QStringLiteral("XXstart ")));
        QVERIFY(deck::notesText(*ed->doc(), *ed->doc()->pages[0]).endsWith(QStringLiteral("itemYZ")));
    }

    // A line break inside a paragraph stays a line break through an edit of the words around it, in the notes pane and in a replacement of the story's text.
    void aLineBreakInNotesStaysALineBreak()
    {
        const QVariant autoCorrectWas = jp::Settings::get().value(QStringLiteral("proof/autocorrect"), true);   // (the words are typed as they are: AutoCorrect is tried elsewhere)
        jp::Settings::get().setValue(QStringLiteral("proof/autocorrect"), false);
        const auto putBack = qScopeGuard([autoCorrectWas] { jp::Settings::get().setValue(QStringLiteral("proof/autocorrect"), autoCorrectWas); });
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        QTextDocument *story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        story->clear();
        QTextCursor c(story);
        c.insertText(QStringLiteral("one"));
        c.insertText(QString(QChar(0x2028)));
        c.insertText(QStringLiteral("two"));
        c.insertBlock();
        c.insertText(QStringLiteral("three"));
        QCOMPARE(story->blockCount(), 2);
        NotesPane *pane = w.notesPane();
        pane->reload();
        QCOMPARE(pane->document()->blockCount(), 2);
        pane->moveCursor(QTextCursor::End);
        QTest::keyClicks(pane, QStringLiteral("!"));
        pane->commit();
        story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        QCOMPARE(story->blockCount(), 2);
        QCOMPARE(story->firstBlock().text(), QStringLiteral("one\u2028two"));
        QCOMPARE(story->lastBlock().text(), QStringLiteral("three!"));
        // A line break typed in the changed part is a line break too.
        pane->moveCursor(QTextCursor::End);
        QTest::keyClick(pane, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClicks(pane, QStringLiteral("more"));
        pane->commit();
        story = ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId);
        QCOMPARE(story->blockCount(), 2);
        QCOMPARE(story->lastBlock().text(), QStringLiteral("three!\u2028more"));
        QCOMPARE(jp::storyTextKeepingBreaks(story), QStringLiteral("one\u2028two\nthree!\u2028more"));
    }

    // After an edit, the same words are bold, linked, and bulleted as before (counting fragments would not see formatting land on other words).
    void anEditKeepsFormattingOnTheSameWords()
    {
        const QString base = QStringLiteral("bold=BOLD linked=LINK>https://example.com/l bullets=item plain=start  mid  end,two");
        QTextDocument story;
        formattedNote(&story);
        QCOMPARE(lookOf(&story), QStringLiteral("bold=BOLD linked=LINK>https://example.com/l bullets=item plain=start BOLD mid LINK end,two"));
        const QString text = jp::storyTextKeepingBreaks(&story);
        jp::replaceStoryText(&story, QStringLiteral(">> ") + text);
        QVERIFY2(lookOf(&story).startsWith(QStringLiteral("bold=BOLD linked=LINK>https://example.com/l bullets=item plain=>> start")), qPrintable(lookOf(&story)));
        const QString now = jp::storyTextKeepingBreaks(&story);
        jp::replaceStoryText(&story, QString(now).insert(now.indexOf(QStringLiteral(" mid")), QStringLiteral("er")));
        QVERIFY2(lookOf(&story).contains(QStringLiteral("bold=BOLDer linked=LINK>")), qPrintable(lookOf(&story)));
        QCOMPARE(story.lastBlock().text(), QStringLiteral("item"));
        QVERIFY(story.lastBlock().textList() && !story.firstBlock().textList());
        QTextDocument two;
        formattedNote(&two);
        jp::replaceStoryText(&two, QString(text).replace(QStringLiteral("item"), QStringLiteral("itemized")));
        QCOMPARE(lookOf(&two), QStringLiteral("bold=BOLD linked=LINK>https://example.com/l bullets=itemized plain=start BOLD mid LINK end,two"));
        Q_UNUSED(base);
    }

private:
    // What a menu offers, by id: each command by its action's id (a spelling suggestion by its words), each submenu as [its title],
    // and what is in it with the title and a colon before.
    static QStringList menuIds(const QMenu *menu, const QString &prefix = QString())
    {
        QStringList out;
        for (const QAction *a : menu->actions()) {
            if (a->isSeparator()) continue;
            if (a->menu()) {
                out << prefix + QStringLiteral("[%1]").arg(a->text());
                out << menuIds(a->menu(), a->text() + QLatin1Char(':'));
            } else {
                out << prefix + (a->objectName().isEmpty() ? a->text() : a->objectName());
            }
        }
        return out;
    }
    // The ids of the slide's menu; with JP_SHOT_DIR set it is also opened and a picture of it saved under `shotName`.
    static QStringList slideMenu(DeckWindow &w, const QString &shotName = QString())
    {
        std::unique_ptr<QMenu> menu(w.slideContextMenu());
        if (!shotName.isEmpty() && !qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) {
            menu->popup(w.canvas()->mapToGlobal(QPoint(380, 260)));
            QApplication::processEvents();
            shot(menu.get(), shotName);
            menu->close();
        }
        return menuIds(menu.get());
    }
    static TextItem *placeholderOfSlide(const Document &d, int i, int n) { return static_cast<TextItem *>(d.pages[i]->items[n].get()); }
    // A deck with its words in the places Find has to look: slide 1 (a title slide) has "Year review" and a subtitle;
    // slide 2 a body with "review" twice and notes with it once; slide 3 "Reviews and previews", a shape saying "Peer review", and a table
    // whose first cell says "Review".
    static void fillFindDeck(DeckWindow &w)
    {
        Editor *ed = w.editor();
        fillSlides(w, {QStringLiteral("Year review"), QStringLiteral("Profit"), QStringLiteral("Plans")},
                   {{QStringLiteral("Sub")}, {QStringLiteral("We review profit and Review again")}, {QStringLiteral("Reviews and previews")}});
        Document *d = ed->doc();
        QTextCursor(d->storyDoc(d->pages[1]->notesStoryId)).insertText(QStringLiteral("Do not review the numbers"));
        auto shape = std::make_shared<ShapeItem>();
        shape->shape = QStringLiteral("rect");
        shape->rect = QRectF(100, 380, 200, 80);
        shape->storyId = d->createStory(QStringLiteral("Peer review"));
        d->pages[2]->items.push_back(shape);
        ed->setCurrentPage(2);
        w.insertTable(1, 2);
        auto *table = static_cast<TableItem *>(d->pages[2]->items.back().get());
        QTextCursor(d->storyDoc(table->cells[0].storyId)).insertText(QStringLiteral("Review"));
        QTextCursor(d->storyDoc(table->cells[1].storyId)).insertText(QStringLiteral("none"));
        ed->clearSelection();
        ed->setCurrentPage(0);
        ed->notifyLive();
        ed->undoStack()->clear();
    }
private Q_SLOTS:
    // ---------------- The notes pane as a formatted editor ----------------
    // A window with a slide whose notes hold `words`, shown, with the notes pane showing them (so keys and the mouse reach the pane as a person's do).
    static NotesPane *notesWith(DeckWindow &w, const QString &words)
    {
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        w.resize(900, 700);
        w.show();
        ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId)->setPlainText(words);
        NotesPane *pane = w.notesPane();
        pane->reload();
        ed->undoStack()->clear();
        return pane;
    }
    // A command of the ribbon, once the window has shown it can run (it follows the caret on a short timer), run.
    static void run(DeckWindow &w, const QString &id)
    {
        QTRY_VERIFY2(w.act(id)->isEnabled(), qPrintable(id));
        w.act(id)->trigger();
    }
    static QTextDocument *notesStory(Editor *ed) { return ed->doc()->storyDoc(ed->doc()->pages[0]->notesStoryId); }
    // A point a third of the way into the character after `pos` (not on a boundary), in the pane's viewport.
    static QPoint inNotes(NotesPane *pane, int pos)
    {
        QTextCursor c(pane->document());
        c.setPosition(pos);
        const QRect a = pane->cursorRect(c);
        c.setPosition(pos + 1);
        const QRect b = pane->cursorRect(c);
        return QPoint(a.x() + std::max(1, (b.x() - a.x()) / 3), a.center().y());
    }
    // The words with a mark around each run that is bold (B), italic (I), or underlined (U): "alpha [B]beta[/B] gamma".
    static QString marked(const QTextDocument *story)
    {
        QString out;
        QString open;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
            if (b != story->begin()) out += QLatin1Char('|');
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat cf = it.fragment().charFormat();
                QString m;
                if (cf.fontWeight() > QFont::Normal) m += QLatin1Char('B');
                if (cf.fontItalic()) m += QLatin1Char('I');
                if (cf.fontUnderline() && !cf.isAnchor()) m += QLatin1Char('U');
                if (cf.isAnchor()) m += QLatin1Char('L');
                if (m != open) {
                    if (!open.isEmpty()) out += QStringLiteral("[/%1]").arg(open);
                    if (!m.isEmpty()) out += QStringLiteral("[%1]").arg(m);
                    open = m;
                }
                out += it.fragment().text();
            }
            if (!open.isEmpty()) out += QStringLiteral("[/%1]").arg(open);
            open.clear();
        }
        return out;
    }

    // The ribbon's Bold, Italic, and Underline act on words selected in the notes with the mouse, each is one step of the presentation's undo history, and the story the pane
    // shows is the slide's own (it is still the one shown after an undo replaced it).
    void ribbonCommandsFormatWordsSelectedInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QCOMPARE(pane->textCursor().selectedText(), QStringLiteral("beta"));
        QVERIFY2(ed->editingStoryOnly(), qPrintable(QStringLiteral("vis=%1 size=%2x%3 story=%4 ro=%5 sel=%6 edro=%7").arg(pane->isVisible()).arg(pane->width()).arg(pane->height()).arg(pane->storyId()).arg(pane->isReadOnly()).arg(pane->textCursor().selectedText()).arg(ed->readOnly())));
        QCOMPARE(ed->cursor().selectedText(), QStringLiteral("beta"));   // (the editor's selection is the pane's)
        run(w, QStringLiteral("fmt.bold"));
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [B]beta[/B] gamma"));
        run(w, QStringLiteral("fmt.italic"));
        run(w, QStringLiteral("fmt.underline"));
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [BIU]beta[/BIU] gamma"));
        QCOMPARE(ed->undoStack()->count(), 3);
        QCOMPARE(pane->document(), notesStory(ed));
        ed->undo();
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [BI]beta[/BI] gamma"));
        QCOMPARE(pane->document(), notesStory(ed));   // (the undo put another document in the slide: the pane shows it)
        ed->undo();
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [B]beta[/B] gamma"));
        ed->undo();
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha beta gamma"));
        ed->redo();
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [B]beta[/B] gamma"));
        QCOMPARE(pane->document(), notesStory(ed));
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("alpha beta gamma"));
    }

    // The ribbon's state follows the caret in the notes: bold is on inside bold words, off outside, and the list buttons show the paragraph's list.
    void theRibbonStateFollowsTheCaretInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        run(w, QStringLiteral("fmt.bold"));
        run(w, QStringLiteral("para.bullets"));
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 7));
        QTRY_VERIFY(w.act(QStringLiteral("fmt.bold"))->isChecked());
        QVERIFY(w.act(QStringLiteral("para.bullets"))->isChecked());
        QVERIFY(!w.act(QStringLiteral("para.numbers"))->isChecked());
        run(w, QStringLiteral("para.numbers"));
        QTRY_VERIFY(w.act(QStringLiteral("para.numbers"))->isChecked());
        QTRY_VERIFY(!w.act(QStringLiteral("para.bullets"))->isChecked());
        QTest::keyClick(pane, Qt::Key_Left, Qt::NoModifier);   // (a real key moves the caret: out of the bold word, the ribbon follows)
        QTest::keyClick(pane, Qt::Key_Home, Qt::NoModifier);
        QTest::keyClick(pane, Qt::Key_Left, Qt::NoModifier);
        QCOMPARE(ed->cursor().position(), pane->textCursor().position());
        QTRY_VERIFY(!w.act(QStringLiteral("fmt.bold"))->isChecked());
        run(w, QStringLiteral("para.numbers"));   // (off again: the paragraph is in no list)
        QVERIFY(!notesStory(ed)->begin().textList());
    }

    // Bulleted and numbered lists, Enter, Backspace, and Tab in the notes are the text box's: Enter goes on with the list and ends it on an empty item, Tab at the start of
    // an item makes it a level deeper and Shift+Tab brings it back, Backspace at the start of an item takes the bullet away.
    void listKeysInTheNotesAreTheTextBoxKeys()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("one"));
        Editor *ed = w.editor();
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 1));
        QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
        run(w, QStringLiteral("para.bullets"));
        QVERIFY(notesStory(ed)->begin().textList());
        QTest::keyClick(pane, Qt::Key_Return);
        QTest::keyClicks(pane, QStringLiteral("two"));
        QTest::keyClick(pane, Qt::Key_Return);
        QCOMPARE(notesStory(ed)->blockCount(), 3);
        QVERIFY(notesStory(ed)->lastBlock().textList());   // (the new item is in the list)
        QTest::keyClick(pane, Qt::Key_Return);              // (an empty item ends the list)
        QVERIFY(!notesStory(ed)->lastBlock().textList());
        QCOMPARE(notesStory(ed)->blockCount(), 3);
        QTest::keyClicks(pane, QStringLiteral("three"));
        run(w, QStringLiteral("para.numbers"));
        QVERIFY(notesStory(ed)->lastBlock().textList());
        const double flat = notesStory(ed)->lastBlock().blockFormat().leftMargin() + notesStory(ed)->lastBlock().blockFormat().indent();
        QTest::keyClick(pane, Qt::Key_Home);
        QTest::keyClick(pane, Qt::Key_Tab);
        const double deeper = notesStory(ed)->lastBlock().blockFormat().leftMargin() + notesStory(ed)->lastBlock().blockFormat().indent();
        QVERIFY2(deeper > flat, "Tab at the start of an item makes it a level deeper");
        QTest::keyClick(pane, Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(notesStory(ed)->lastBlock().blockFormat().leftMargin() + notesStory(ed)->lastBlock().blockFormat().indent(), flat);
        QTest::keyClick(pane, Qt::Key_Backspace);
        QVERIFY2(!notesStory(ed)->lastBlock().textList(), "Backspace at the start of an item takes the bullet away");
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("One\nTwo\nthree"));   // (AutoCorrect capitalized the words that ended)
        // Increase List Level, from the ribbon, is the same command on the paragraph with the caret.
        run(w, QStringLiteral("para.bullets"));
        const double before = notesStory(ed)->lastBlock().blockFormat().leftMargin() + notesStory(ed)->lastBlock().blockFormat().indent();
        run(w, QStringLiteral("para.indentInc"));
        QVERIFY(notesStory(ed)->lastBlock().blockFormat().leftMargin() + notesStory(ed)->lastBlock().blockFormat().indent() > before);
    }

    // ---------------- The markers of list items in the notes views ----------------
    // The texts of the markers a notes view draws, in order.
    static QStringList markerTexts(StoryEdit *e)
    {
        QStringList out;
        for (const ListMarkers::Marker &m : e->listMarkers()->visibleMarkers()) out << m.text;
        return out;
    }
    // Where the first character of the paragraph at `pos` is, in the view's own coordinates.
    static double textStart(StoryEdit *e, int pos)
    {
        QTextCursor c(e->document());
        c.setPosition(pos);
        return e->viewport()->x() + e->cursorRect(c).left();
    }
    // How many pixels in `r` of the picture are not the view's background.
    static int inkIn(const QImage &img, const QRectF &r, const QColor &ground)
    {
        int n = 0;
        for (int y = std::max(0, int(std::floor(r.top()))); y < std::min(img.height(), int(std::ceil(r.bottom()))); ++y)
            for (int x = std::max(0, int(std::floor(r.left()))); x < std::min(img.width(), int(std::ceil(r.right()))); ++x) {
                const QColor c = img.pixelColor(x, y);
                if (qAbs(c.red() - ground.red()) + qAbs(c.green() - ground.green()) + qAbs(c.blue() - ground.blue()) > 150) ++n;
            }
        return n;
    }
    // Whether the view has markers and all are inside it (the gutter follows the words and the size once the event loop has run).
    static bool markersInside(StoryEdit *e)
    {
        const QVector<ListMarkers::Marker> all = e->listMarkers()->visibleMarkers();
        for (const ListMarkers::Marker &m : all)
            if (m.rect.left() < 0 || m.rect.right() > e->width()) return false;   // (a paragraph at the edge of the view can be cut by the scrolling: only the sides count)
        return !all.isEmpty();
    }
    static QColor groundOf(QWidget *e) { return e->palette().color(e->backgroundRole()); }
    // The notes pane with the mixed note, big enough to show all of it.
    static NotesPane *notesWithMixedLists(DeckWindow &w)
    {
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        fillMixedListNote(notesStory(w.editor()));
        pane->setMinimumHeight(520);
        w.resize(900, 1100);
        pane->reload();
        return pane;
    }

    // Bullets on a plain paragraph makes a bullet appear in the pane, inside the pane, left of the words and drawn (not clipped off the edge); Bullets again takes it away, and the
    // gutter with it.
    void bulletsOnAPlainParagraphDrawTheBulletInsideThePane()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("one"));
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 1));
        QVERIFY(markerTexts(pane).isEmpty());
        QCOMPARE(pane->listMarkers()->gutterLeft(), 0);
        run(w, QStringLiteral("para.bullets"));
        QTRY_COMPARE(markerTexts(pane), QStringList{QStringLiteral("•")});
        QTRY_VERIFY(markersInside(pane));
        const ListMarkers::Marker m = pane->listMarkers()->visibleMarkers().first();
        QVERIFY2(QRectF(pane->rect()).contains(m.rect), "the bullet is inside the pane");
        QVERIFY2(m.rect.right() < textStart(pane, 0), "and left of the words");
        QVERIFY(pane->listMarkers()->gutterLeft() > 0);
        QVERIFY2(inkIn(pane->grab().toImage(), m.rect, groundOf(pane->viewport())) >= 4, "and drawn");
        run(w, QStringLiteral("para.bullets"));
        QTRY_VERIFY(markerTexts(pane).isEmpty());
        QCOMPARE(pane->listMarkers()->gutterLeft(), 0);
    }

    // A slide made new from the Title and Content layout of a new presentation has bullets in its content placeholder: Bullets shows on while typing, three levels typed with
    // Enter and Tab each have their bullet, and turning Bullets off for one paragraph takes the bullet from that paragraph alone.
    TextItem *contentOfNewSlide(DeckWindow &w)
    {
        w.newSlide();
        Editor *ed = w.editor();
        ed->setCurrentPage(1);
        for (const auto &it : ed->doc()->pages[1]->items)
            if (deck::placeholderType(*it) == QLatin1String("obj")) return static_cast<TextItem *>(it.get());
        return nullptr;
    }
    void aNewContentPlaceholderTypesWithBulletsAndBulletsShowsOn()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        TextItem *body = contentOfNewSlide(w);
        QVERIFY(body);
        ed->beginTextEdit(body->id);
        QTRY_VERIFY(w.act(QStringLiteral("para.bullets"))->isChecked());
        QTest::keyClicks(w.canvas(), QStringLiteral("Top"));
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QTest::keyClick(w.canvas(), Qt::Key_Tab);
        QTest::keyClicks(w.canvas(), QStringLiteral("Middle"));
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QTest::keyClick(w.canvas(), Qt::Key_Tab);
        QTest::keyClicks(w.canvas(), QStringLiteral("Deep"));
        const QTextDocument *sd = ed->doc()->storyDoc(body->storyId);
        QCOMPARE(sd->blockCount(), 3);
        const QStringList marks{QStringLiteral("\u2022"), QStringLiteral("\u2013"), QStringLiteral("\u2022")};
        for (int n = 0; n < 3; ++n) {
            const QTextBlock b = sd->findBlockByNumber(n);
            QVERIFY2(b.textList(), qPrintable(QString::number(n)));
            QCOMPARE(levelOf(b), n);
            QCOMPARE(markOf(b), marks[n]);
        }
        QVERIFY(w.act(QStringLiteral("para.bullets"))->isChecked());
        // Bullets off for the paragraph the caret is in (the last one) leaves the others alone.
        run(w, QStringLiteral("para.bullets"));
        QTRY_VERIFY(!w.act(QStringLiteral("para.bullets"))->isChecked());
        QVERIFY(!sd->findBlockByNumber(2).textList());
        QVERIFY(sd->findBlockByNumber(0).textList() && sd->findBlockByNumber(1).textList());
        ed->endTextEdit();
        QString err;
        const QByteArray bytes = deck::exportPresentation(*ed->doc(), &err);
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString slideXml = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide2.xml")));
        QVERIFY2(slideXml.contains(QLatin1String("<a:buNone/>")), "the paragraph with Bullets off is saved as buNone");
        QCOMPARE(slideXml.count(QLatin1String("<a:buChar")), 2);   // (the two with Bullets still on say so)
        QCOMPARE(slideXml.count(QLatin1String("<a:buNone/>")), 1);
    }
    static int levelOf(const QTextBlock &b) { return b.textList() ? b.textList()->format().intProperty(tp::ListLevel) : 0; }
    static QString markOf(const QTextBlock &b)
    {
        if (!b.textList()) return QString();
        const QString own = b.blockFormat().stringProperty(tp::BulletChar);
        return own.isEmpty() ? b.textList()->format().stringProperty(tp::BulletChar) : own;
    }
    // A picture of a new Title and Content slide with three levels typed (only with JO_SHOT_DIR set).
    void newContentSlideWithThreeLevelsPicture()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("no JO_SHOT_DIR");
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        TextItem *body = contentOfNewSlide(w);
        QVERIFY(body);
        ed->beginTextEdit(body->id);
        QTest::keyClicks(w.canvas(), QStringLiteral("First point"));
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QTest::keyClick(w.canvas(), Qt::Key_Tab);
        QTest::keyClicks(w.canvas(), QStringLiteral("A detail under it"));
        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QTest::keyClick(w.canvas(), Qt::Key_Tab);
        QTest::keyClicks(w.canvas(), QStringLiteral("A finer detail"));
        QTRY_VERIFY(w.act(QStringLiteral("para.bullets"))->isChecked());
        shotOf(&w, QStringLiteral("deck-new-content-slide-bullets-after"));
        ed->endTextEdit();
    }

    // The three views of the notes (the pane, the Notes Page box, and the notes in Presenter View) are made and destroyed with markers showing and a resize and a layout request
    // still waiting for them. In an ordinary build this proves only that nothing crashes; the memory and undefined-behavior checkers are what see a call into a view that is
    // being destroyed (the markers' event filter did, Nov 27).
    static void leaveEventsPending(QTextEdit *e)
    {
        e->resize(e->width() + 7, e->height() + 5);
        QCoreApplication::postEvent(e, new QEvent(QEvent::LayoutRequest));
        QCoreApplication::postEvent(e->viewport(), new QResizeEvent(QSize(50, 50), QSize(60, 60)));
        QCoreApplication::postEvent(e, new QEvent(QEvent::LayoutRequest));
    }
    void theNotesViewsCanBeDestroyedWithMarkersAndEventsPending()
    {
        QPointer<ListMarkers> marks;
        {
            DeckWindow w;
            NotesPane *pane = notesWithMixedLists(w);
            QTRY_VERIFY(markerTexts(pane).size() >= 3);
            marks = pane->listMarkers();
            leaveEventsPending(pane);
        }
        QVERIFY(!marks);
        {
            DeckWindow w;
            NotesPane *box = nullptr;
            notesPageWith(w, &box, [](QTextCursor &) {});
            fillMixedListNote(notesStory(w.editor()));
            w.notesPageView()->reload();
            QTRY_VERIFY(markerTexts(box).size() >= 3);
            leaveEventsPending(box);
            w.notesPageView()->resize(w.notesPageView()->width() + 9, w.notesPageView()->height());
        }
        {
            DeckWindow w;
            w.resize(1440, 900);
            w.show();
            w.newSlide();
            w.editor()->setCurrentPage(0);
            fillMixedListNote(notesStory(w.editor()));
            w.act("show.presenterView")->trigger();
            SlideShow *show = w.slideShow();
            QVERIFY(show && show->presenterView());
            QTextEdit *edit = show->presenterView()->findChild<QTextEdit *>(QStringLiteral("notesText"));
            QVERIFY(edit);
            auto *pm = edit->findChild<ListMarkers *>();
            if (pm) QTRY_VERIFY(!pm->visibleMarkers().isEmpty());
            leaveEventsPending(edit);
            show->close();
        }
        QVERIFY(true);   // (reached: nothing crashed)
    }

    // The markers in the pane are the printed notes page's, in order: bullets, numbers that go on after a paragraph that is not numbered, a nested level (its own look), a list that
    // starts again at 1; a nested level is indented further than the first.
    void theMarkersInThePaneAreThePrintedPagesMarkers()
    {
        DeckWindow w;
        NotesPane *pane = notesWithMixedLists(w);
        Editor *ed = w.editor();
        const QStringList printed = printedMarkerTexts(ed);
        QCOMPARE(printed, (QStringList{"•", "•", "◦", "1.", "2.", "3.", "a.", "4.", "1.", "2."}));
        QTRY_COMPARE(markerTexts(pane), printed);
        QTRY_VERIFY(markersInside(pane));
        const QVector<ListMarkers::Marker> shown = pane->listMarkers()->visibleMarkers();
        for (const ListMarkers::Marker &m : shown) {
            QVERIFY2(m.rect.left() >= 0 && m.rect.right() <= pane->width(), qPrintable(m.text + QStringLiteral(" at ") + QString::number(m.rect.left()) + QLatin1Char(',') + QString::number(m.rect.top()) + QLatin1Char(' ') + QString::number(m.rect.width()) + QLatin1Char('x') + QString::number(m.rect.height()) + QStringLiteral(" gutter ") + QString::number(pane->listMarkers()->gutterLeft()) + QStringLiteral(" vp.x ") + QString::number(pane->viewport()->x()) + QStringLiteral(" start ") + QString::number(textStart(pane, m.blockPos)) + QStringLiteral(" in ") + QString::number(pane->width()) + QLatin1Char('x') + QString::number(pane->height())));
            QVERIFY2(m.rect.right() < textStart(pane, m.blockPos), qPrintable(m.text));
        }
        QVERIFY2(shown[2].rect.left() > shown[1].rect.left() + 4, "a nested bullet is indented further");
        QVERIFY2(shown[6].rect.right() > shown[5].rect.right() + 4, "and a nested number");
        const QImage img = pane->grab().toImage();
        for (const ListMarkers::Marker &m : shown) QVERIFY2(inkIn(img, m.rect, groundOf(pane->viewport())) >= 2, qPrintable(m.text));
        // Taking a paragraph out of the list renumbers the rest, as the printed page does.
        QTextCursor c(notesStory(ed));
        c.setPosition(notesStory(ed)->findBlockByNumber(5).position());
        ed->setCursor(c);
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, notesStory(ed)->findBlockByNumber(5).position() + 1));
        run(w, QStringLiteral("para.numbers"));
        QTRY_COMPARE(markerTexts(pane), printedMarkerTexts(ed));
        QVERIFY(markerTexts(pane).size() == printed.size() - 1);
    }

    // The gutter does not draw over the selection or the caret, and the document's own plain mark (left of an indented level's words) is not drawn as well as ours.
    void theGutterLeavesTheSelectionAndTheCaretAlone()
    {
        DeckWindow w;
        NotesPane *pane = notesWithMixedLists(w);
        QTRY_COMPARE(markerTexts(pane).size(), 10);
        QTRY_VERIFY(markersInside(pane));
        const QColor ground = groundOf(pane->viewport());
        const QColor highlight = pane->palette().color(QPalette::Highlight);
        // A selected nested item: its words are on the highlight from the first character, and the only ink left of them is the one marker.
        const QTextBlock nested = notesStory(w.editor())->findBlockByNumber(3);
        QTextCursor sel(pane->document());
        sel.setPosition(nested.position());
        sel.setPosition(nested.position() + nested.length() - 1, QTextCursor::KeepAnchor);
        pane->setTextCursor(sel);
        QImage img = pane->grab().toImage();
        const double at = textStart(pane, nested.position());
        QTextCursor line(pane->document());
        line.setPosition(nested.position());
        const QRect cr = pane->cursorRect(line).translated(pane->viewport()->pos());
        int on = 0;
        for (int y = cr.top(); y < cr.bottom(); ++y) {
            const QColor c = img.pixelColor(int(at) + 1, y);
            if (qAbs(c.red() - highlight.red()) + qAbs(c.green() - highlight.green()) + qAbs(c.blue() - highlight.blue()) < 40) ++on;
        }
        QVERIFY2(on >= cr.height() / 2, qPrintable(QString::number(on) + QStringLiteral(" of ") + QString::number(cr.height())));
        // Only the one marker is left of the words, in the line's band: the bounding box of the ink there lies within the marker's own rectangle.
        const ListMarkers::Marker m = pane->listMarkers()->visibleMarkers().at(2);
        int minX = 100000, maxX = -1;
        for (int y = cr.top() + 1; y < cr.bottom() - 1; ++y)
            for (int x = pane->frameWidth(); x < int(at) - 1; ++x) {
                const QColor c = img.pixelColor(x, y);
                if (qAbs(c.red() - ground.red()) + qAbs(c.green() - ground.green()) + qAbs(c.blue() - ground.blue()) > 150) {
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x);
                }
            }
        QVERIFY(maxX >= 0);
        QVERIFY2(minX >= m.rect.left() - 1 && maxX <= m.rect.right() + 1, qPrintable(QStringLiteral("ink %1..%2, marker %3..%4").arg(minX).arg(maxX).arg(m.rect.left()).arg(m.rect.right())));
        // The caret in an empty item: it is drawn at the words' place, where the marker's room ends.
        QFocusEvent focusIn(QEvent::FocusIn, Qt::OtherFocusReason);   // (the window is not the active one here: the caret shows once the pane has the focus)
        QApplication::sendEvent(pane, &focusIn);
        QTextCursor end(pane->document());
        end.movePosition(QTextCursor::End);
        end.insertBlock();   // (an item that goes on the last one's list, with nothing in it yet)
        QTRY_COMPARE(markerTexts(pane).size(), 10);   // (the new item is empty: the printed page draws no marker for it)
        QTRY_VERIFY(markersInside(pane));
        QTextCursor last(pane->document());
        last.movePosition(QTextCursor::End);
        pane->setTextCursor(last);
        const QRect caret = pane->cursorRect(last).translated(pane->viewport()->pos());
        img = pane->grab().toImage();
        int dark = 0;
        for (int y = caret.top() + 1; y < caret.bottom() - 1; ++y) {
            const QColor c = img.pixelColor(caret.left(), y), d = img.pixelColor(caret.left() + 1, y);
            if (qAbs(c.red() - ground.red()) + qAbs(c.green() - ground.green()) + qAbs(c.blue() - ground.blue()) > 150 || qAbs(d.red() - ground.red()) + qAbs(d.green() - ground.green()) + qAbs(d.blue() - ground.blue()) > 150) ++dark;
        }
        QVERIFY2(dark >= (caret.height() - 2) / 2, qPrintable(QStringLiteral("caret column has %1 dark of %2").arg(dark).arg(caret.height())));
    }

    // A note with no list has no gutter, no marker, and looks exactly as a plain text view shows the same note.
    void aNoteWithoutListsHasNoGutterAndLooksAsBefore()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("Plain first line\nand a second one\n\nthe last"));
        QCOMPARE(pane->listMarkers()->gutterLeft(), 0);
        QCOMPARE(pane->listMarkers()->gutterRight(), 0);
        QVERIFY(markerTexts(pane).isEmpty());
        QCOMPARE(pane->viewport()->x(), pane->frameWidth());
        QTextEdit plain;
        plain.setReadOnly(true);
        plain.setFont(pane->font());
        plain.setDocument(pane->document()->clone(&plain));
        plain.setFrameStyle(pane->frameStyle());
        plain.setLineWidth(pane->lineWidth());
        plain.setPalette(pane->palette());
        plain.resize(pane->size());
        plain.show();
        QTRY_VERIFY(plain.isVisible());
        const QImage a = pane->grab().toImage(), b = plain.grab().toImage();
        QCOMPARE(a.size(), b.size());
        int different = 0;
        for (int y = 0; y < a.height(); ++y)
            for (int x = 0; x < a.width(); ++x) different += a.pixel(x, y) != b.pixel(x, y);
        QVERIFY2(different < a.width() * a.height() / 200, qPrintable(QString::number(different) + QStringLiteral(" pixels differ")));
    }

    // The same markers show in the Notes Page box at two zooms (bigger at the bigger one), with the printed page's texts.
    void theNotesPageBoxDrawsTheMarkersAtEveryZoom()
    {
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &) {});
        fillMixedListNote(notesStory(w.editor()));
        {
            QTextCursor more(notesStory(w.editor()));   // (a note too long for the page to draw while it is edited: the box draws it then, and its markers)
            more.movePosition(QTextCursor::End);
            more.insertBlock(QTextBlockFormat(), QTextCharFormat());
            more.insertText(QString(4100, QLatin1Char(' ')));   // (spaces: many letters, no room taken)
        }
        NotesPageView *v = w.notesPageView();
        v->reload();
        const QStringList printed = printedMarkerTexts(w.editor());
        QVector<double> heights, gutters;
        for (double zoom : {1.0, 2.0}) {
            v->setZoom(zoom);
            QTRY_COMPARE(box->displayScale(), zoom * v->notesFit());
            QTRY_VERIFY(box->document()->size().height() > 1);
            // (the box shows as much of the note as fits; the markers it shows are the first of the printed page's, in order)
            QTRY_VERIFY(markerTexts(box).size() >= 3);
            QTRY_VERIFY(markersInside(box));
            box->moveCursor(QTextCursor::Start);
            QVERIFY(box->takeTarget());   // (the page draws the notes until the box is the person's to edit)
            QTRY_VERIFY(!box->isGhost());
            const QStringList shown = markerTexts(box);
            QCOMPARE(shown, printed.mid(0, shown.size()));
            for (const ListMarkers::Marker &m : box->listMarkers()->visibleMarkers()) {
                QVERIFY2(m.rect.left() >= 0 && m.rect.right() <= box->width(), qPrintable(QStringLiteral("zoom %1: %2").arg(zoom).arg(m.text)));
                QVERIFY2(m.rect.right() < textStart(box, m.blockPos), qPrintable(m.text));
            }
            const ListMarkers::Marker first = box->listMarkers()->visibleMarkers().first();
            QVERIFY2(inkIn(v->viewport()->grab().toImage().copy(box->geometry()), first.rect, QColor(Qt::white)) >= 2, "drawn");   // (as the person sees it: over the page)
            heights << first.rect.height();
            gutters << box->listMarkers()->gutterLeft();
        }
        QVERIFY2(heights[1] > heights[0] * 1.5, "the markers are as big as the words at the bigger zoom");
        QVERIFY2(gutters[1] > gutters[0], "and so is the gutter");
    }

    // The work of the markers does not grow with the note: a 5,000 item numbered note makes the looks of the items in view, and a key typed in it makes them again for the items in
    // view only; the last item is numbered 5,000 as on the printed page.
    void theMarkersCostsNoMoreInALongNote()
    {
        auto measure = [&](int items, int *perKey, int *shown, QString *lastMarker) {
            DeckWindow w;
            NotesPane *pane = notesWith(w, QStringLiteral("x"));
            QTextDocument *story = notesStory(w.editor());
            {
                QTextCursor c(story);
                c.select(QTextCursor::Document);
                c.removeSelectedText();
                QTextListFormat lf;
                lf.setStyle(QTextListFormat::ListDecimal);
                lf.setNumberSuffix(QStringLiteral("."));
                lf.setProperty(tp::NumberFormat, 1);
                QTextBlockFormat bf;
                bf.setLeftMargin(18);
                bf.setTextIndent(-18);
                c.setBlockFormat(bf);
                c.insertText(QStringLiteral("item 1"));
                c.createList(lf);
                for (int i = 2; i <= items; ++i) {
                    c.insertBlock();
                    c.insertText(QStringLiteral("item %1").arg(i));
                }
            }
            pane->reload();
            w.editor()->undoStack()->clear();
            QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(30, 5));
            QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
            for (int i = 0; i < 4; ++i) QCoreApplication::processEvents();
            const int built = ListMarkers::looksBuilt();
            for (int i = 0; i < 5; ++i) {
                QTest::keyClick(pane, Qt::Key_X);
                QCoreApplication::processEvents();
                (void)pane->grab();   // (a paint)
            }
            *perKey = (ListMarkers::looksBuilt() - built + 4) / 5;
            const QVector<ListMarkers::Marker> m = pane->listMarkers()->visibleMarkers();
            *shown = m.size();
            *lastMarker = m.isEmpty() ? QString() : m.last().text;
            const int again = ListMarkers::looksBuilt();
            for (int i = 0; i < 5; ++i) (void)pane->grab();
            QCOMPARE(ListMarkers::looksBuilt(), again);   // (painting again with nothing changed makes none)
        };
        int smallKey = 0, smallShown = 0, bigKey = 0, bigShown = 0;
        QString smallLast, bigLast;
        measure(100, &smallKey, &smallShown, &smallLast);
        measure(5000, &bigKey, &bigShown, &bigLast);
        QCOMPARE(bigLast, QStringLiteral("5000."));
        QVERIFY(bigShown >= 1 && bigShown < 60);
        QVERIFY2(bigKey <= bigShown + 4, qPrintable(QStringLiteral("%1 looks for a key with %2 items in view").arg(bigKey).arg(bigShown)));
        QVERIFY2(bigKey <= smallKey + 4, qPrintable(QStringLiteral("5000 items: %1, 100 items: %2").arg(bigKey).arg(smallKey)));
    }

    // Pictures of the notes pane and the Notes Page box with the mixed note, for looking at, when JP_SHOT_DIR names a folder.
    void picturesOfTheMarkersInTheNotesViews()
    {
        if (qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) QSKIP("JP_SHOT_DIR names the folder for the pictures");
        jp::applyUiTheme(1);
        const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
        {
            DeckWindow w;
            NotesPane *pane = notesWithMixedLists(w);
            QTRY_VERIFY(markersInside(pane));
            pane->grab().save(dir + QStringLiteral("/notes-pane.png"));
        }
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &) {});
        fillMixedListNote(notesStory(w.editor()));
        w.notesPageView()->reload();
        w.notesPageView()->setZoom(1.0);
        QTRY_VERIFY(markersInside(box));
        w.grab().save(dir + QStringLiteral("/notes-page-window.png"));
        box->grab().save(dir + QStringLiteral("/notes-page-box.png"));
    }

    // People who never use a list pay nothing for the markers: typing in a note with none makes no marker look, and the paragraphs in view are gone through once for each key at most.
    void typingInANoteWithoutListsMakesNoMarkers()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("Plain first line\nand a second one"));
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 3));
        for (int i = 0; i < 4; ++i) QCoreApplication::processEvents();
        const int looks = ListMarkers::looksBuilt(), runs = ListMarkers::viewRuns();
        for (int i = 0; i < 20; ++i) QTest::keyClick(pane, Qt::Key_X);
        for (int i = 0; i < 4; ++i) QCoreApplication::processEvents();
        QCOMPARE(ListMarkers::looksBuilt(), looks);
        QVERIFY2(ListMarkers::viewRuns() - runs <= 20 * 2 + 4, qPrintable(QString::number(ListMarkers::viewRuns() - runs)));
        QVERIFY(markerTexts(pane).isEmpty());
    }

    // A right-to-left paragraph has its marker on the right of the words, with the gutter on the right where the words reach the edge.
    void aRightToLeftItemHasItsMarkerOnTheRight()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        QTextCursor c(notesStory(w.editor()));
        c.select(QTextCursor::Document);
        c.removeSelectedText();
        QTextBlockFormat bf;
        bf.setLayoutDirection(Qt::RightToLeft);
        c.setBlockFormat(bf);
        c.insertText(QString::fromUtf8("שלום עולם"));
        QTextListFormat lf;
        lf.setStyle(QTextListFormat::ListDisc);
        lf.setIndent(0);   // (as the list commands make it)
        c.createList(lf);
        pane->reload();
        QTRY_COMPARE(markerTexts(pane).size(), 1);
        QTRY_VERIFY(pane->listMarkers()->gutterRight() > 0);
        QCOMPARE(pane->listMarkers()->gutterLeft(), 0);
        const ListMarkers::Marker m = pane->listMarkers()->visibleMarkers().first();
        QVERIFY(m.rightToLeft);
        QVERIFY2(m.rect.left() >= 0 && m.rect.right() <= pane->width(), "inside the pane");
        QTextCursor e(pane->document());
        e.setPosition(0);
        QVERIFY2(m.rect.left() > pane->viewport()->x() + pane->cursorRect(e).left(), "right of the words (the caret at the start of the words is at their right edge)");
        QVERIFY2(inkIn(pane->grab().toImage(), m.rect, groundOf(pane->viewport())) >= 2, "and drawn");
    }

    // A link from the ribbon's Link command goes on the words selected in the notes, in the link color and underlined, and the words keep it through typing around them.
    void aLinkCanBeAddedToWordsInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        withDialog([&] { w.act(QStringLiteral("insert.link"))->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            dlg->findChild<QLineEdit *>(QStringLiteral("linkAddress"))->setText(QStringLiteral("https://example.com/talk"));
        });
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [L]beta[/L] gamma"));
        QTextCursor at(notesStory(ed));
        at.setPosition(7);
        QCOMPARE(at.charFormat().anchorHref(), QStringLiteral("https://example.com/talk"));
        QVERIFY(at.charFormat().fontUnderline());
        QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClicks(pane, QStringLiteral("!"));
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [L]beta[/L] gamma!"));
        ed->undo();   // (the typing)
        ed->undo();   // (the link)
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha beta gamma"));
    }

    // Typing in the notes is one step for a run of keys, as in a text box, and the work for it is the same however large the presentation is: two whole-presentation
    // snapshots (the start and the end of the step), not one for each key.
    void typingInTheNotesIsOneStepAndCostsTheSameInAnyPresentation()
    {
        for (const int slides : {1, 30}) {
            DeckWindow w;
            NotesPane *pane = notesWith(w, QStringLiteral("Start"));
            Editor *ed = w.editor();
            for (int i = 1; i < slides; ++i) {
                w.newSlide();
                ed->setCurrentPage(i);
                ed->change(QStringLiteral("Text"), [&] { ed->surfaceItems().push_back(ed->newTextBox(QRectF(10, 10, 400, 100))); });
            }
            ed->setCurrentPage(0);
            pane->reload();
            ed->undoStack()->clear();
            pane->setFocus();
            QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
            const int snapshots = Editor::snapshotCount();
            const int steps = ed->undoStack()->count();
            const QString typed = QStringLiteral("a run of forty keys typed one after the other");
            QTest::keyClicks(pane, typed);
            QVERIFY(pane->hasTyping());
            pane->commit();
            QVERIFY(!pane->hasTyping());
            QCOMPARE(ed->undoStack()->count() - steps, 1);
            QCOMPARE(Editor::snapshotCount() - snapshots, 2);
            QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("Start") + typed);
            ed->undo();
            QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("Start"));
        }
    }

    // AutoCorrect works in the notes as in a text box: a slip fixed as the word ends, in the same step as the typing.
    void autoCorrectWorksInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QString());
        Editor *ed = w.editor();
        pane->setFocus();
        QTest::keyClicks(pane, QStringLiteral("Say teh words "));
        pane->commit();
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("Say the words "));
        QCOMPARE(ed->undoStack()->count(), 1);
        ed->undo();
        QCOMPARE(notesStory(ed)->toPlainText(), QString());
    }

    // Misspelled words are marked in the notes as they are in a text box (the word being typed is not).
    void misspelledWordsAreMarkedInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("a recieve wrongg words"));
        Editor *ed = w.editor();
        QVERIFY(!ed->misspelledIn(ed->doc()->pages[0]->notesStoryId).isEmpty());
        auto marked = [&] {
            QStringList words;
            for (const QTextEdit::ExtraSelection &x : pane->extraSelections())
                if (x.format.underlineStyle() == QTextCharFormat::SpellCheckUnderline) words << x.cursor.selectedText();
            return words;
        };
        QVERIFY(marked().contains(QStringLiteral("wrongg")));
        QVERIFY(!marked().contains(QStringLiteral("words")));
        // The caret in a misspelled word: it is the word being typed, so it is left unmarked.
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 12));
        QVERIFY(!marked().contains(QStringLiteral("wrongg")));
    }

    // Copy and Paste inside JeffDeck keep the formatting; text and a web page from another program come in as words (a table as its words, a picture left out), each
    // paste one step.
    void copyAndPasteInTheNotesKeepFormattingWithinTheProgram()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        run(w, QStringLiteral("fmt.bold"));
        run(w, QStringLiteral("edit.copy"));
        QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
        run(w, QStringLiteral("edit.paste"));
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [B]beta[/B] gamma[B]beta[/B]"));
        QCOMPARE(ed->undoStack()->count(), 2);
        // Cut takes the words and leaves them on the clipboard.
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 0));
        run(w, QStringLiteral("edit.cut"));
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral(" beta gammabeta"));
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("alpha"));
        ed->undo();
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("alpha beta gammabeta"));
        // From another program: plain text, and a page with a table and a picture.
        QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
        auto *plain = new QMimeData;
        plain->setText(QStringLiteral(" and plain"));
        QApplication::clipboard()->setMimeData(plain);
        run(w, QStringLiteral("edit.paste"));
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("alpha beta gammabeta and plain"));
        const int items = int(ed->doc()->pages[0]->items.size());
        auto *page = new QMimeData;
        page->setText(QStringLiteral(" x\ty"));
        page->setHtml(QStringLiteral("<p><b>web</b> <img src=\"data:image/png;base64,iVBORw0KGgo=\" width=\"20\" height=\"20\"></p><table><tr><td>x</td><td>y</td></tr></table>"));
        QApplication::clipboard()->setMimeData(page);
        run(w, QStringLiteral("edit.paste"));
        QCOMPARE(int(ed->doc()->pages[0]->items.size()), items);   // (no table, no picture on the slide)
        const QString words = notesStory(ed)->toPlainText();
        QVERIFY2(words.endsWith(QStringLiteral(" x\ty")), qPrintable(words));   // (a table comes in as its words)
        for (QTextBlock b = notesStory(ed)->begin(); b.isValid(); b = b.next()) QVERIFY(!QTextCursor(b).currentTable());
        auto *picture = new QMimeData;
        picture->setText(QStringLiteral("web"));
        picture->setHtml(QStringLiteral("<p><b>web</b> <img src=\"data:image/png;base64,iVBORw0KGgo=\" width=\"20\" height=\"20\"></p>"));
        QApplication::clipboard()->setMimeData(picture);
        QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
        w.act(QStringLiteral("edit.paste"))->trigger();
        QVERIFY2(notesStory(ed)->toPlainText().contains(QStringLiteral("yweb")), qPrintable(notesStory(ed)->toPlainText()));
        QVERIFY2(!notesStory(ed)->toPlainText().contains(QChar::ObjectReplacementCharacter), "no picture in the notes");
        QVERIFY2(marked(notesStory(ed)).contains(QStringLiteral("web[/B]")), qPrintable(marked(notesStory(ed))));   // (typed next to bold words, it is bold as in a text box)
        QApplication::clipboard()->clear();
    }

    // Presentations open for reading only, and ones the person protected from changes, refuse every change made in the notes: keys, ribbon commands, and paste.
    void aReadOnlyPresentationRefusesEditsInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        w.setReadOnly(true);
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QCOMPARE(pane->textCursor().selectedText(), QStringLiteral("beta"));   // (the words can be selected and copied)
        QVERIFY(!ed->editingStoryOnly());
        QTest::keyClicks(pane, QStringLiteral("zz"));
        QTest::keyClick(pane, Qt::Key_Backspace);
        QTest::keyClick(pane, Qt::Key_Return);
        w.act(QStringLiteral("fmt.bold"))->trigger();   // (turned off, and the editor refuses it as well)
        ed->toggleBold();
        ed->beginStoryEdit(ed->doc()->pages[0]->notesStoryId);
        QVERIFY(!ed->editingStoryOnly());
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("alpha beta gamma"));
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha beta gamma"));
        QCOMPARE(ed->undoStack()->count(), 0);
        w.setReadOnly(false);
        QTest::keyClicks(pane, QStringLiteral("zz"));   // (writable again: the same keys are typed)
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("alpha zz gamma"));   // (the selected word is replaced)
    }

    // The window becoming read-only with the caret in the notes (and a word typed a moment before) ends the notes edit: the next ribbon command cannot crash.
    void aWindowThatBecomesReadOnlyEndsAnEditInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QVERIFY(ed->editingStoryOnly());
        w.setReadOnly(true);
        QVERIFY(!ed->isEditingText());
        ed->typeText(QStringLiteral("zz"));
        ed->toggleBold();
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("alpha beta gamma"));
        w.setReadOnly(false);
    }

    // A click on the slide ends the notes' hold on the commands without any focus event (the window may not be the active one): the ribbon and Translate act on the slide.
    void aClickOnTheSlideEndsTheNotesHoldOnTheCommands()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QVERIFY(ed->editingStoryOnly());
        QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QVERIFY(!ed->editingStoryOnly());
        // The same for a selection made by the program on the slide, and for none.
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QVERIFY(ed->editingStoryOnly());
        ed->select(QString());
        QVERIFY(!ed->editingStoryOnly());
    }

    // Each text command of the ribbon and the editor acts on the words selected in the notes, and none of them reaches the box that is on the slide.
    void textCommandsInTheNotesNeverReachTheSlide()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 100), QStringLiteral("slide words")));
        ed->addItem(box);
        ed->undoStack()->clear();
        auto slide = [&] {
            QByteArray out;
            for (const ItemPtr &it : ed->doc()->pages[0]->items) {
                out += QJsonDocument(it->toJson()).toJson(QJsonDocument::Compact);
                if (it->type() == ItemType::Text) out += marked(ed->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId)).toUtf8();
            }
            return out;
        };
        const QByteArray before = slide();
        ed->select(box->id);   // (the slide's box is the selection, until the notes are clicked)
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QCOMPARE(pane->textCursor().selectedText(), QStringLiteral("beta"));
        auto at = [&] {
            QTextCursor c(notesStory(ed));
            c.setPosition(7);
            return c.charFormat();
        };
        run(w, QStringLiteral("fmt.underline"));
        QVERIFY(at().fontUnderline());
        QCOMPARE(slide(), before);
        run(w, QStringLiteral("para.numbers"));
        QVERIFY(notesStory(ed)->firstBlock().textList());
        QCOMPARE(slide(), before);
        run(w, QStringLiteral("para.indentInc"));
        const double deeper = notesStory(ed)->firstBlock().blockFormat().leftMargin() + notesStory(ed)->firstBlock().blockFormat().indent();
        run(w, QStringLiteral("para.indentDec"));
        QVERIFY(notesStory(ed)->firstBlock().blockFormat().leftMargin() + notesStory(ed)->firstBlock().blockFormat().indent() < deeper);
        QCOMPARE(slide(), before);
        ed->setFontFamily(QStringLiteral("Courier New"));
        QVERIFY(at().fontFamilies().toStringList().value(0) == QLatin1String("Courier New"));
        ed->setFontSize(33);
        QCOMPARE(at().fontPointSize(), 33.0);
        ed->setTextColor(ColorRef::rgb(QColor(200, 10, 10)));
        QCOMPARE(at().stringProperty(tp::ColorRefP), ColorRef::rgb(QColor(200, 10, 10)).toString());
        QCOMPARE(slide(), before);
        withDialog([&] { w.act(QStringLiteral("insert.link"))->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            dlg->findChild<QLineEdit *>(QStringLiteral("linkAddress"))->setText(QStringLiteral("https://example.com/a"));
        });
        QCOMPARE(at().anchorHref(), QStringLiteral("https://example.com/a"));
        QCOMPARE(slide(), before);
    }

    // A huge paste into the notes is the same work as into a text box (one step, every character), and a picture or a table offered by the clipboard puts no object in the notes.
    void aHugePasteGoesIntoTheNotesAsIntoATextBoxAndNoObjectDoes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QString());
        Editor *ed = w.editor();
        auto *big = new QMimeData;
        big->setText(QString(300000, QLatin1Char('x')));
        QApplication::clipboard()->setMimeData(big);
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QVERIFY(ed->editingStoryOnly());
        w.act(QStringLiteral("edit.paste"))->trigger();
        const int inNotesLength = notesStory(ed)->characterCount();
        QCOMPARE(ed->undoStack()->count(), 1);
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 100), QString()));
        ed->addItem(box);
        ed->beginTextEdit(box->id, 0);
        w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(inNotesLength, ed->doc()->storyDoc(box->storyId)->characterCount());
        ed->endTextEdit();
        // A picture and a table: the notes keep words only.
        QImage img(40, 30, QImage::Format_ARGB32);
        img.fill(Qt::red);
        auto *rich = new QMimeData;
        rich->setImageData(img);
        rich->setHtml(QStringLiteral("<table><tr><td>cell</td></tr></table>"));
        QApplication::clipboard()->setMimeData(rich);
        auto objects = [&] { return int(ed->doc()->pages[0]->items.size()); };
        const int items = objects();
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QVERIFY(ed->editingStoryOnly());
        for (const int row : {0, 1, 2}) {
            QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));   // (the box that opens takes the caret away)
            QVERIFY(ed->editingStoryOnly());
            withDialog([&w] { w.act(QStringLiteral("edit.pasteSpecial"))->trigger(); }, QStringLiteral("pasteSpecialDialog"), [row](QDialog *d) {
                auto *list = d->findChild<QListWidget *>(QStringLiteral("pasteSpecialList"));
                if (list && row < list->count()) list->setCurrentRow(row);
            });
            QVERIFY2(objects() == items, qPrintable(QStringLiteral("row %1 added %2, editing=%3").arg(row).arg(objects() - items).arg(ed->editingStoryOnly())));
            QVERIFY2(!notesStory(ed)->toPlainText().contains(QChar::ObjectReplacementCharacter), "no picture in the notes");
        }
        w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(objects(), items);
        QApplication::clipboard()->clear();
    }

    // The right-click menu in the notes offers the editing commands, Paste Options, and the text commands.
    void theRightClickMenuInTheNotesHasTheEditingCommands()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        QStringList seen;
        int tries = 0;
        QTimer poll;
        poll.setInterval(20);
        connect(&poll, &QTimer::timeout, &poll, [&] {
            if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
                for (QAction *a : menu->actions()) seen << a->text();
                menu->close();
                poll.stop();
            } else if (++tries > 400) {
                poll.stop();
                if (auto *any = QApplication::activePopupWidget()) any->close();
            }
        });
        poll.start();
        QContextMenuEvent ev(QContextMenuEvent::Mouse, inNotes(pane, 6), pane->viewport()->mapToGlobal(inNotes(pane, 6)));
        QApplication::sendEvent(pane->viewport(), &ev);
        QVERIFY2(!seen.isEmpty(), "the menu opened");
        for (const QString &want : {QStringLiteral("Cut"), QStringLiteral("Copy"), QStringLiteral("Paste"), QStringLiteral("Paste Options"), QStringLiteral("Numbering")})
            QVERIFY2(std::any_of(seen.cbegin(), seen.cend(), [&](const QString &t) { return QString(t).remove(QLatin1Char('&')).startsWith(want); }), qPrintable(want + QStringLiteral(" in ") + seen.join(QLatin1Char('|'))));
    }

    // Normal view, Notes Page view, an edit, and Normal view again: each view that is shown lays the notes out at its own width (the hidden one does not hold the document), and
    // the other way round.
    void theViewThatIsShownLaysTheNotesOutAtItsOwnWidth()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma delta epsilon zeta eta theta iota kappa"));
        Editor *ed = w.editor();
        auto widthOf = [&](QTextEdit *e) { return int(std::lround(e->viewport()->width() - 2 * e->document()->documentMargin())); };
        QTRY_COMPARE(int(std::lround(notesStory(ed)->textWidth())), widthOf(pane));
        w.act(QStringLiteral("view.notesPage"))->trigger();
        NotesPane *box = w.notesPageView()->notesBox();
        QTRY_VERIFY(box->isVisible());
        QTRY_COMPARE(int(std::lround(notesStory(ed)->textWidth())), widthOf(box));
        QVERIFY(box->storyId() == pane->storyId() && !box->storyId().isEmpty());
        QVERIFY2(pane->document() != notesStory(ed), "the pane that is out of sight does not hold the document");
        box->setFocus();
        QTest::keyClicks(box, QStringLiteral(" more"));
        w.act(QStringLiteral("view.normal"))->trigger();
        QTRY_VERIFY(pane->isVisible());
        QVERIFY(pane->document() == notesStory(ed) && box->document() != notesStory(ed));
        QTRY_COMPARE(int(std::lround(notesStory(ed)->textWidth())), widthOf(pane));
        QVERIFY(widthOf(pane) != widthOf(box));
        w.act(QStringLiteral("view.notesPage"))->trigger();
        QTRY_COMPARE(int(std::lround(notesStory(ed)->textWidth())), widthOf(box));
        w.act(QStringLiteral("view.normal"))->trigger();
    }

    // The work of a key in the notes does not grow with the length of the notes: the paragraphs checked for spelling, the marks made, and the sweeps of the commands.
    void theWorkOfAKeyInALongNoteDoesNotGrowWithTheNote()
    {
        auto perKey = [&](int paragraphs) -> QList<int> {
            DeckWindow w;
            QStringList lines;
            for (int i = 0; i < paragraphs; ++i) lines << QStringLiteral("line %1 has wrongg words here").arg(i);
            NotesPane *pane = notesWith(w, lines.join(QLatin1Char('\n')));
            Editor *ed = w.editor();
            ed->view.spelling = true;
            pane->verticalScrollBar()->setValue(pane->verticalScrollBar()->maximum());   // (the notes open at their top: a person reading to the end types there, where the marks of the words in view have the least above and below)
            QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
            if (!ed->editingStoryOnly()) return {};
            QTest::keyClicks(pane, QStringLiteral("a"));   // (the first key: the story's paragraphs are all checked once)
            for (int i = 0; i < 6; ++i) QCoreApplication::processEvents();
            const int blocks0 = Editor::spellBlocksChecked(), runs0 = StoryEdit::markRuns(), built0 = StoryEdit::marksBuilt(), sweeps0 = DeckWindow::actionSweeps();
            const int keys = 10;
            for (int i = 0; i < keys; ++i) {
                QTest::keyClicks(pane, QStringLiteral("b"));
                for (int k = 0; k < 6; ++k) QCoreApplication::processEvents();
            }
            return QList<int>{Editor::spellBlocksChecked() - blocks0, StoryEdit::markRuns() - runs0, StoryEdit::marksBuilt() - built0, DeckWindow::actionSweeps() - sweeps0};
        };
        const QList<int> small = perKey(20), large = perKey(5000);
        QVERIFY2(small.size() == 4 && large.size() == 4, "ran");
        // Typing in one paragraph checks that one paragraph (at most two with the one the caret was in), makes the marks once for the key, and sweeps the commands not at all.
        QVERIFY2(large[0] <= 10 * 2, qPrintable(QString::number(large[0])));
        QVERIFY2(large[1] <= 10 * 3, qPrintable(QString::number(large[1])));
        QVERIFY2(large[2] <= small[2] + 10 * 6 * 2 && large[2] < 400, qPrintable(QString::number(large[2]) + QStringLiteral(" small ") + QString::number(small[2])));   // (the marks of the words in view, not of 5,000 paragraphs)
        QVERIFY2(large[3] <= 1, qPrintable(QString::number(large[3])));   // (ten keys never sweep ten times; one sweep can arrive late from the first key on a slow machine)
        QVERIFY2(large[0] <= small[0] + 2, "paragraphs checked do not grow with the note");
    }

    // While the caret is in the notes, the commands that make no sense there (the pictures, shapes, and tables of Insert, text art, shadow, and the frame's text direction
    // and columns) are off, and come back when the caret goes back to the slide.
    void commandsThatMakeNoSenseInTheNotesAreOff()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        const QStringList off = {QStringLiteral("insert.picture"), QStringLiteral("insert.table"), QStringLiteral("insert.icons"), QStringLiteral("insert.textBox"), QStringLiteral("fmt.shadow"),
                                 QStringLiteral("tb.dirVertical"), QStringLiteral("cols.2")};
        const QStringList on = {QStringLiteral("fmt.bold"), QStringLiteral("para.bullets"), QStringLiteral("insert.link"), QStringLiteral("insert.symbol"), QStringLiteral("fmt.fontDialog"), QStringLiteral("edit.paste")};
        QVERIFY(w.act(QStringLiteral("insert.picture"))->isEnabled());   // (on the slide)
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        for (const QString &id : off) QTRY_VERIFY2(!w.act(id)->isEnabled(), qPrintable(id));
        for (const QString &id : on) QTRY_VERIFY2(w.act(id)->isEnabled(), qPrintable(id));
        // Back on the slide (a click on it): the Insert commands are on again.
        QTest::mouseClick(w.canvas()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        w.canvas()->setFocus();
        QVERIFY(!ed->editingStoryOnly());
        for (const QString &id : {QStringLiteral("insert.picture"), QStringLiteral("insert.table"), QStringLiteral("insert.icons"), QStringLiteral("insert.textBox")})
            QTRY_VERIFY2(w.act(id)->isEnabled(), qPrintable(id));
    }

    // A note on a slide that had none gets its story as the first words go in; the story is no step of its own, so Undo gives back the empty note, and Redo the words.
    void aSlideWithNoNotesGetsThemWhenTyped()
    {
        DeckWindow w;
        w.newSlide();
        Editor *ed = w.editor();
        ed->setCurrentPage(0);
        w.resize(900, 700);
        w.show();
        Page &slide = *ed->doc()->pages[0];
        ed->doc()->removeStory(slide.notesStoryId);
        slide.notesStoryId.clear();
        NotesPane *pane = w.notesPane();
        pane->reload();
        ed->undoStack()->clear();
        QVERIFY(pane->toPlainText().isEmpty());
        QTest::keyClicks(pane, QStringLiteral("first words"));
        pane->commit();
        QVERIFY(!ed->doc()->pages[0]->notesStoryId.isEmpty());
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("First words"));
        QCOMPARE(ed->undoStack()->count(), 1);
        ed->undo();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QString());
        QVERIFY(pane->toPlainText().isEmpty());
        ed->redo();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("First words"));
        QCOMPARE(pane->toPlainText(), QStringLiteral("First words"));
    }

    // The caret goes on being the notes' after an undo, and typing after it is typing in the notes (the undo replaced the story's document).
    void typingGoesOnAfterAnUndoInTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        w.activateWindow();
        pane->setFocus();
        QTRY_VERIFY(pane->hasFocus());
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        run(w, QStringLiteral("fmt.bold"));
        ed->undo();
        QVERIFY(ed->editingStoryOnly());
        QVERIFY(pane->isTarget());
        QCOMPARE(pane->document(), notesStory(ed));
        QTest::keyClick(pane, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClicks(pane, QStringLiteral("!"));
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("alpha beta gamma!"));
        QCOMPARE(pane->toPlainText(), QStringLiteral("alpha beta gamma!"));
    }

    // Selecting the slide's own text hands the caret back: the ribbon acts on the slide's object again, and the notes are not changed by it.
    void clickingTheSlideLeavesTheNotes()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        w.activateWindow();
        pane->setFocus();
        QTRY_VERIFY(pane->hasFocus());
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QVERIFY(ed->editingStoryOnly());
        const QString box = ed->doc()->pages[0]->items.at(0)->id;
        w.canvas()->setFocus();   // (the page takes the keyboard: the notes give up the caret)
        QTRY_VERIFY(w.canvas()->hasFocus() && !pane->hasFocus());
        QVERIFY(!ed->editingStoryOnly());
        ed->select(box);
        QVERIFY(!ed->editingStoryOnly());
        run(w, QStringLiteral("fmt.bold"));
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha beta gamma"));
        QVERIFY(!pane->isTarget());
    }

    // Words selected in the notes with the mouse show the mini toolbar by them, and its Bold is the notes' bold.
    void wordsSelectedInTheNotesShowTheMiniToolbar()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha beta gamma"));
        Editor *ed = w.editor();
        QVERIFY(pane->miniBar());
        QVERIFY(!pane->miniBar()->isVisible());
        QTest::mouseDClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));
        QTest::mouseRelease(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 6));   // (a double click ends with the release)
        QTRY_VERIFY(pane->miniBar()->isVisible());
        auto buttons = pane->miniBar()->findChildren<QToolButton *>();
        QToolButton *bold = nullptr;
        for (QToolButton *b : buttons)
            if (b->defaultAction() == w.act(QStringLiteral("fmt.bold"))) bold = b;
        QVERIFY(bold);
        QTRY_VERIFY(bold->isEnabled());
        bold->click();
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [B]beta[/B] gamma"));
        // A key that types takes the bar away.
        QTest::keyClicks(pane, QStringLiteral("x"));
        QTRY_VERIFY(!pane->miniBar()->isVisible());
    }

    // Select All and typing replaces every word and keeps the first paragraph's look (here its centering), and a line break stays a line break, with the notes pane as the editor.
    void selectAllThenTypeInTheNotesFollowsTheFirstParagraph()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("alpha\nbeta"));
        Editor *ed = w.editor();
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 1));
        run(w, QStringLiteral("fmt.alignCenter"));
        QCOMPARE(notesStory(ed)->begin().blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
        QVERIFY(notesStory(ed)->begin().next().blockFormat().alignment() != Qt::AlignHCenter);
        QTest::keyClick(pane, Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(ed->cursor().selectedText().size(), 10);
        QTest::keyClicks(pane, QStringLiteral("new"));
        pane->commit();
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("new"));
        QCOMPARE(notesStory(ed)->blockCount(), 1);
        QCOMPARE(notesStory(ed)->begin().blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
        QTest::keyClick(pane, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClicks(pane, QStringLiteral("line"));
        pane->commit();
        QCOMPARE(notesStory(ed)->blockCount(), 1);
        QVERIFY(notesStory(ed)->toPlainText().contains(QLatin1Char('\n')));   // (a line break, in one paragraph)
    }

private:
    // Where Find Next has put the match: "slide:text@start" in a box, or the same "in the notes".
    static QString matchShown(DeckWindow &w)
    {
        Editor *ed = w.editor();
        if (ed->isEditingText())
            return QStringLiteral("%1:%2@%3").arg(ed->currentPage() + 1).arg(ed->cursor().selectedText()).arg(ed->cursor().selectionStart());
        const QTextCursor c = w.notesPane()->textCursor();
        return QStringLiteral("%1:%2@%3 in the notes").arg(ed->currentPage() + 1).arg(c.selectedText()).arg(c.selectionStart());
    }
    static QStringList findAll(DeckWindow &w, int steps)
    {
        QStringList seen;
        for (int i = 0; i < steps; ++i) {
            w.findPane()->findNext();
            seen << matchShown(w);
        }
        return seen;
    }
    static QString storyText(DeckWindow &w, const QString &storyId) { return w.editor()->doc()->storyDoc(storyId)->toPlainText(); }

private Q_SLOTS:
    // Right-click menu of the slide: nothing selected offers the slide's commands, an object offers its own, text being typed in
    // offers the text's.
    void slideMenuOffersWhatTheSelectionCanDo()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        Editor *ed = w.editor();
        QStringList ids = slideMenu(w, QStringLiteral("menu-empty-slide"));
        for (const char *id : {"edit.paste", "slide.reset", "design.formatBackground", "view.rulers", "comment.new", "[Layout]", "[Grid and Guides]",
                               "Grid and Guides:view.gridlines", "Grid and Guides:view.guides"})
            QVERIFY2(ids.contains(QLatin1String(id)), qPrintable(QLatin1String(id) + QLatin1String(" in ") + ids.join(QLatin1Char(' '))));
        for (const char *id : {"edit.cut", "edit.copy", "edit.text", "arr.group", "insert.link", "fmt.fontDialog"}) QVERIFY2(!ids.contains(QLatin1String(id)), id);

        // A placeholder: clipboard, delete, edit text, order, align text, link, comment; no slide commands.
        const QString titleId = placeholderOfSlide(*ed->doc(), 0, 0)->id;
        ed->select(titleId);
        ids = slideMenu(w, QStringLiteral("menu-object"));
        for (const char *id : {"edit.cut", "edit.copy", "edit.paste", "edit.delete", "edit.text", "[Order]", "Order:arr.front", "Order:arr.forward", "Order:arr.backward",
                               "Order:arr.back", "[Alignment]", "Alignment:fmt.alignLeft", "Alignment:fmt.alignCenter", "Alignment:fmt.alignRight", "Alignment:fmt.justify",
                               "insert.link", "comment.new"})
            QVERIFY2(ids.contains(QLatin1String(id)), qPrintable(QLatin1String(id) + QLatin1String(" in ") + ids.join(QLatin1Char(' '))));
        for (const char *id : {"arr.group", "arr.ungroup", "[Layout]", "slide.reset", "design.formatBackground"}) QVERIFY2(!ids.contains(QLatin1String(id)), id);

        // Two objects can be grouped; the group can be taken apart.
        ed->select(QStringList{titleId, placeholderOfSlide(*ed->doc(), 0, 1)->id});
        ids = slideMenu(w);
        QVERIFY(ids.contains(QStringLiteral("arr.group")) && !ids.contains(QStringLiteral("arr.ungroup")));
        w.act(QStringLiteral("arr.group"))->trigger();
        QCOMPARE(ed->selectionKind(), QStringLiteral("group"));
        ids = slideMenu(w);
        QVERIFY(ids.contains(QStringLiteral("arr.ungroup")) && !ids.contains(QStringLiteral("arr.group")));
        ed->undo();

        // A picture has no words to edit or align.
        QTemporaryDir dir;
        QImage img(40, 30, QImage::Format_ARGB32);
        img.fill(Qt::red);
        QVERIFY(img.save(dir.filePath(QStringLiteral("red.png"))));
        QVERIFY(w.insertPicture(dir.filePath(QStringLiteral("red.png"))));
        QCOMPARE(ed->selectionKind(), QStringLiteral("picture"));
        ids = slideMenu(w);
        QVERIFY(ids.contains(QStringLiteral("edit.cut")) && ids.contains(QStringLiteral("[Order]")) && ids.contains(QStringLiteral("insert.link")));
        QVERIFY(!ids.contains(QStringLiteral("edit.text")) && !ids.contains(QStringLiteral("[Alignment]")));

        // A table can be typed in.
        w.insertTable(2, 2);
        QCOMPARE(ed->selectionKind(), QStringLiteral("table"));
        QVERIFY(slideMenu(w).contains(QStringLiteral("edit.text")));

        // Text being typed in: the text's commands, not the object's.
        ed->beginTextEdit(titleId);
        ids = slideMenu(w, QStringLiteral("menu-text"));
        for (const char *id : {"edit.cut", "edit.copy", "edit.paste", "fmt.fontDialog", "para.dialog", "para.bullets", "para.numbers", "insert.link", "review.thesaurus"})
            QVERIFY2(ids.contains(QLatin1String(id)), qPrintable(QLatin1String(id) + QLatin1String(" in ") + ids.join(QLatin1Char(' '))));
        for (const char *id : {"edit.delete", "edit.text", "[Order]", "[Layout]"}) QVERIFY2(!ids.contains(QLatin1String(id)), id);
    }

    // Every command in the menu is the very action the ribbon has (so it is enabled and checked as the ribbon's is, and counts the
    // same); Reset Slide is the ribbon's Reset under a clearer name, and calls it; the Text Fit choices are the menu's own.
    void slideMenuCommandsAreTheRibbonsActions()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        std::function<void(const QMenu *)> check = [&](const QMenu *menu) {
            for (QAction *a : menu->actions()) {
                if (a->menu()) {
                    check(a->menu());
                } else if (!a->isSeparator() && !a->objectName().isEmpty() && a->objectName() != QLatin1String("slide.reset") && !a->objectName().startsWith(QLatin1String("text.fit"))) {
                    QVERIFY2(w.act(a->objectName()), qPrintable(a->objectName()));
                    QCOMPARE(a, w.act(a->objectName()));
                }
            }
        };
        auto checkMenu = [&] {
            std::unique_ptr<QMenu> menu(w.slideContextMenu());
            QVERIFY(menu->actions().size() > 3);
            check(menu.get());
        };
        checkMenu();
        ed->select(placeholderOfSlide(*ed->doc(), 0, 0)->id);
        checkMenu();
        ed->beginTextEdit(placeholderOfSlide(*ed->doc(), 0, 0)->id);
        checkMenu();
        // Reset Slide puts the placeholders back where the layout has them.
        ed->endTextEdit();
        ed->clearSelection();
        const QRectF home = placeholderOfSlide(*ed->doc(), 0, 0)->rect;
        ed->change(QStringLiteral("Move"), [&] { placeholderOfSlide(*ed->doc(), 0, 0)->rect.translate(40, 30); });
        QVERIFY(placeholderOfSlide(*ed->doc(), 0, 0)->rect != home);
        std::unique_ptr<QMenu> menu(w.slideContextMenu());
        QAction *reset = nullptr;
        for (QAction *a : menu->actions())
            if (a->text() == QLatin1String("Reset Slide")) reset = a;
        QVERIFY(reset);
        QCOMPARE(reset->objectName(), QStringLiteral("slide.reset"));
        reset->trigger();
        QCOMPARE(placeholderOfSlide(*ed->doc(), 0, 0)->rect, home);
        // The menu's Edit Text is the action that types in the selected box.
        ed->select(placeholderOfSlide(*ed->doc(), 0, 1)->id);
        std::unique_ptr<QMenu> objectMenu(w.slideContextMenu());
        QVERIFY(objectMenu->actions().contains(w.act(QStringLiteral("edit.text"))));
        QVERIFY(!ed->isEditingText());
        w.act(QStringLiteral("edit.text"))->trigger();
        QVERIFY(ed->isEditingText());
        QCOMPARE(ed->textTarget().itemId, placeholderOfSlide(*ed->doc(), 0, 1)->id);
    }

    // A right click on the slide opens the menu for what is there; a click in the layout gallery of its Layout submenu changes the layout and closes
    // every menu.
    void rightClickingTheSlideOpensItsMenu()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        QStringList ids;
        rightClick(w.canvas()->viewport(), QPoint(300, 200), [&](QMenu *m) { ids = menuIds(m); });
        QVERIFY2(ids.contains(QStringLiteral("slide.reset")), qPrintable(ids.join(QLatin1Char(' '))));
        ed->select(placeholderOfSlide(*ed->doc(), 0, 0)->id);
        ids.clear();
        rightClick(w.canvas()->viewport(), QPoint(300, 200), [&](QMenu *m) { ids = menuIds(m); });
        QVERIFY2(ids.contains(QStringLiteral("edit.cut")), qPrintable(ids.join(QLatin1Char(' '))));
        // The same menu is not opened over itself.
        ed->clearSelection();
        bool again = false;
        QTimer::singleShot(0, [&] {
            untilDone([&] {
                auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!m) return false;
                w.showSlideContextMenu(QPoint(10, 10));   // returns at once
                again = true;
                m->close();
                return true;
            });
        });
        w.showSlideContextMenu(w.canvas()->mapToGlobal(QPoint(300, 200)));
        QVERIFY(again);
        // Layout: choosing one changes the slide and closes the menu.
        QCOMPARE(deck::layoutType(*ed->doc()->masterFor(*ed->doc()->pages[0])), QStringLiteral("title"));
        bool chose = false;
        QTimer::singleShot(0, [&] {
            untilDone([&] {
                auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!m) return false;
                for (QAction *a : m->actions())
                    if (a->menu() && a->text() == QLatin1String("Layout"))
                        if (auto *wa = qobject_cast<QWidgetAction *>(a->menu()->actions().value(0)))
                            if (auto *gallery = qobject_cast<LayoutGallery *>(wa->defaultWidget())) {
                                gallery->reload();
                                Q_EMIT gallery->chosen(QStringLiteral("titleOnly"));
                                chose = true;
                            }
                if (!chose) m->close();
                return true;
            });
        });
        w.showSlideContextMenu(w.canvas()->mapToGlobal(QPoint(300, 200)));   // comes back only once every menu is closed
        QVERIFY(chose);
        QCOMPARE(deck::layoutType(*ed->doc()->masterFor(*ed->doc()->pages[0])), QStringLiteral("titleOnly"));
    }

    // Shift+F10 and the Menu key ask for the menu where the selection is: under the text cursor, else in the middle of the selected object,
    // else in the middle of the view.
    void shiftF10AndTheMenuKeyOpenTheMenuAtTheSelection()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        Canvas *cv = w.canvas();
        cv->setFocus();
        QObject::disconnect(cv, &Canvas::contextMenuWanted, &w, nullptr);   // only to see where the menu would open
        QSignalSpy asked(cv, &Canvas::contextMenuWanted);
        auto where = [&](Qt::Key key, Qt::KeyboardModifiers mods) {
            asked.clear();
            QTest::keyClick(cv, key, mods);
            return asked.count() == 1 ? asked.takeFirst().at(0).toPoint() : QPoint(-9999, -9999);
        };
        TextItem *title = placeholderOfSlide(*ed->doc(), 0, 0);
        ed->select(title->id);
        for (const auto &[key, mods] : {std::pair{Qt::Key_F10, Qt::KeyboardModifiers(Qt::ShiftModifier)}, std::pair{Qt::Key_Menu, Qt::KeyboardModifiers()}}) {
            const QPoint at = where(key, mods);
            QVERIFY2(cv->screenRect(title->bounds()).contains(at), qPrintable(QStringLiteral("%1,%2").arg(at.x()).arg(at.y())));
        }
        // The platform's own request for the menu from the keyboard comes to the same place.
        asked.clear();
        QContextMenuEvent keyboard(QContextMenuEvent::Keyboard, QPoint(1, 1), cv->mapToGlobal(QPoint(1, 1)));
        QApplication::sendEvent(cv->viewport(), &keyboard);
        QCOMPARE(asked.count(), 1);
        QVERIFY(cv->screenRect(title->bounds()).contains(asked.first().at(0).toPoint()));
        // A mouse request stays where the mouse is.
        asked.clear();
        QContextMenuEvent mouse(QContextMenuEvent::Mouse, QPoint(7, 8), cv->viewport()->mapToGlobal(QPoint(7, 8)));
        QApplication::sendEvent(cv->viewport(), &mouse);
        QCOMPARE(asked.first().at(0).toPoint(), cv->viewport()->mapToGlobal(QPoint(7, 8)));
        // Typing in the box: just under the caret.
        ed->beginTextEdit(title->id);
        const QPoint under = where(Qt::Key_F10, Qt::ShiftModifier);
        const QRect caret = cv->caretScreenRect(ed->cursor().position());
        QVERIFY2(under.y() >= caret.bottom() && under.y() <= caret.bottom() + 8 && under.x() >= caret.left() - 2 && under.x() <= caret.right() + 2,
                 qPrintable(QStringLiteral("%1,%2 for %3,%4 %5x%6").arg(under.x()).arg(under.y()).arg(caret.x()).arg(caret.y()).arg(caret.width()).arg(caret.height())));
        // Nothing selected: somewhere in the view.
        ed->endTextEdit();
        ed->clearSelection();
        const QPoint mid = where(Qt::Key_Menu, Qt::NoModifier);
        QVERIFY(cv->viewport()->rect().contains(cv->viewport()->mapFromGlobal(mid)));
        // The menu itself: a key press opens it, and it comes back when it is closed.
        QObject::connect(cv, &Canvas::contextMenuWanted, &w, &DeckWindow::showSlideContextMenu);
        bool opened = false;
        QTimer::singleShot(0, [&] {
            untilDone([&] {
                auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!m) return false;
                opened = true;
                m->close();
                return true;
            });
        });
        QTest::keyClick(cv, Qt::Key_F10, Qt::ShiftModifier);
        QVERIFY(opened);
    }

    // Right-clicking a misspelled word being typed offers the dictionary's suggestions first; choosing one replaces the word.
    void slideMenuOffersSpellingSuggestions()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        Editor *ed = w.editor();
        const QString titleId = placeholderOfSlide(*ed->doc(), 0, 0)->id, storyId = placeholderOfSlide(*ed->doc(), 0, 0)->storyId;
        QTextCursor(ed->doc()->storyDoc(storyId)).insertText(QStringLiteral("This is teh test"));
        ed->beginTextEdit(titleId, 10);
        slideMenu(w, QStringLiteral("menu-spelling"));
        std::unique_ptr<QMenu> menu(w.slideContextMenu());
        const QList<QAction *> actions = menu->actions();
        QVERIFY(actions.size() > 6);
        const QStringList suggestions = spellingSuggestions(QStringLiteral("teh"));
        QVERIFY(suggestions.contains(actions.first()->text()));
        QVERIFY(actions.first()->font().bold());
        QStringList texts;
        for (const QAction *a : actions) texts << a->text();
        QVERIFY(texts.contains(QStringLiteral("Ignore All")) && texts.contains(QStringLiteral("Add to Dictionary")));
        QVERIFY(texts.indexOf(QStringLiteral("Ignore All")) < texts.indexOf(QStringLiteral("Cut")));
        const QString chosen = actions.first()->text();
        actions.first()->trigger();
        QCOMPARE(storyText(w, storyId), QStringLiteral("This is %1 test").arg(chosen));
        // Off a misspelled word there are none.
        ed->beginTextEdit(titleId, 2);
        std::unique_ptr<QMenu> plain(w.slideContextMenu());
        QCOMPARE(plain->actions().first()->objectName(), QStringLiteral("edit.cut"));
    }

    // Home > Editing has Find, Replace, and Select, with Ctrl+F and Ctrl+H; Select offers Select All and Select Objects.
    void homeTabHasFindReplaceAndSelect()
    {
        DeckWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QCOMPARE(w.act(QStringLiteral("edit.find"))->shortcut(), QKeySequence(QKeySequence::Find));
        QCOMPARE(w.act(QStringLiteral("edit.replace"))->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_H));
        QToolButton *selectButton = nullptr;
        int buttons = 0;
        for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>()) {
            if (b->defaultAction() == w.act(QStringLiteral("edit.find")) || b->defaultAction() == w.act(QStringLiteral("edit.replace"))) ++buttons;
            if (b->text() == QLatin1String("Select") && b->menu()) selectButton = b;
        }
        QCOMPARE(buttons, 2);
        QVERIFY(selectButton);
        QVERIFY(selectButton->menu()->actions().contains(w.act(QStringLiteral("edit.selectAll"))));
        QVERIFY(selectButton->menu()->actions().contains(w.act(QStringLiteral("edit.selectObjects"))));
        // The commands open the pane, with the cursor in the box they are for.
        QVERIFY(!w.findPane());
        w.show();
        w.act(QStringLiteral("edit.find"))->trigger();
        QVERIFY(w.findPane() && w.findPane()->isVisible());
        QVERIFY(w.findPane()->speakerNotes()->isChecked());
        QVERIFY(!w.findPane()->matchCase()->isChecked() && !w.findPane()->wholeWords()->isChecked());
        w.act(QStringLiteral("edit.replace"))->trigger();
        QVERIFY(w.findPane()->isVisible());
        // Select Objects is the pointer again, with no text being typed in.
        Editor *ed = w.editor();
        ed->beginTextEdit(placeholderOfSlide(*ed->doc(), 0, 0)->id);
        w.act(QStringLiteral("edit.selectObjects"))->trigger();
        QVERIFY(!ed->isEditingText());
        QCOMPARE(ed->tool(), Tool::Select);
    }

    // The Paste button has a menu with Keep Text Only and Paste Special (Ctrl+Alt+V), as in the other programs; Paste Special lists the forms the clipboard can go in as,
    // and pastes the one chosen: source formatting, text only, or a picture.
    void pasteSpecialPastesTheFormChosen()
    {
        DeckWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QCOMPARE(w.act(QStringLiteral("edit.pasteSpecial"))->text(), QStringLiteral("Paste Special…"));
        QCOMPARE(w.act(QStringLiteral("edit.pasteSpecial"))->shortcut().toString(QKeySequence::NativeText), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_V).toString(QKeySequence::NativeText));
        QCOMPARE(w.act(QStringLiteral("edit.pasteText"))->text(), QStringLiteral("Keep Text Only"));
        bool inMenu = false;
        for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
            if (b->defaultAction() == w.act(QStringLiteral("edit.paste")) && b->menu())
                inMenu = b->menu()->actions().contains(w.act(QStringLiteral("edit.pasteSpecial"))) && b->menu()->actions().contains(w.act(QStringLiteral("edit.pasteText")));
        QVERIFY(inMenu);
        Editor *ed = w.editor();
        auto *mime = new QMimeData;
        mime->setHtml(QStringLiteral("<i>Slanted</i>"));
        mime->setText(QStringLiteral("Slanted"));
        QApplication::clipboard()->setMimeData(mime);
        auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        QTextDocument *story = ed->doc()->storyDoc(title->storyId);
        story->clear();
        ed->beginTextEdit(title->id);
        auto choose = [&](int row) {
            withDialog([&w] { w.act(QStringLiteral("edit.pasteSpecial"))->trigger(); }, QStringLiteral("pasteSpecialDialog"), [row](QDialog *d) {
                auto *list = d->findChild<QListWidget *>(QStringLiteral("pasteSpecialList"));
                QVERIFY(list);
                QCOMPARE(list->count(), 3);
                list->setCurrentRow(row);
            });
        };
        auto slanted = [&](int at) {
            QTextCursor c(story);
            c.setPosition(at);
            return c.charFormat().fontItalic();
        };
        choose(1);
        QCOMPARE(story->toPlainText(), QStringLiteral("Slanted"));
        QVERIFY(!slanted(3));
        choose(0);
        QCOMPARE(story->toPlainText(), QStringLiteral("SlantedSlanted"));
        QVERIFY(!slanted(3));
        QVERIFY(slanted(11));
        // A picture on the clipboard goes on the slide as a picture.
        QImage img(40, 30, QImage::Format_ARGB32);
        img.fill(Qt::red);
        auto *pictureMime = new QMimeData;
        pictureMime->setImageData(img);
        QApplication::clipboard()->setMimeData(pictureMime);
        auto pictures = [&] {
            int n = 0;
            for (const auto &it : ed->doc()->pages[0]->items)
                if (it->type() == ItemType::Picture) ++n;
            return n;
        };
        QCOMPARE(pictures(), 0);
        choose(2);
        QCOMPARE(pictures(), 1);
    }

    // View > Window has New Window and Switch Windows, as in the other programs. New Window opens the presentation's file in a second window (a new, empty presentation when there is
    // no file yet), and Switch Windows lists the open windows.
    void newWindowOpensTheFileAgainAndSwitchWindowsListsThem()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QCOMPARE(w.act(QStringLiteral("win.new"))->text(), QStringLiteral("New Window"));
        w.newSlide();
        w.newSlide();
        QVERIFY(w.saveTo(path));
        auto deckWindows = [&w] {
            QList<DeckWindow *> out;
            for (AppWindow *a : AppWindow::windows())
                if (auto *d = qobject_cast<DeckWindow *>(a); d && d != &w) out << d;
            return out;
        };
        QVERIFY(deckWindows().isEmpty());
        w.act(QStringLiteral("win.new"))->trigger();
        QList<DeckWindow *> others = deckWindows();
        QCOMPARE(others.size(), 1);
        QPointer<DeckWindow> second = others.first();
        QCOMPARE(second->editor()->filePath(), w.editor()->filePath());
        QCOMPARE(second->editor()->doc()->pages.size(), 3);
        // Switch Windows lists both, by their titles.
        QMenu *menu = nullptr;
        for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
            if (b->text() == QLatin1String("Switch Windows") && b->menu()) menu = b->menu();
        QVERIFY(menu);
        Q_EMIT menu->aboutToShow();
        QStringList titles;
        for (QAction *a : menu->actions()) titles << a->text();
        QVERIFY2(titles.contains(w.windowTitle()) && titles.contains(second->windowTitle()), qPrintable(titles.join(QLatin1Char('|'))));
        QCOMPARE(titles.size(), 2);
        second->close();
        QTRY_VERIFY(second.isNull());
        // With no file yet, a new window is a new presentation.
        DeckWindow fresh;
        fresh.show();
        fresh.act(QStringLiteral("win.new"))->trigger();
        QList<DeckWindow *> made;
        for (DeckWindow *d : deckWindows())
            if (d != &fresh) made << d;
        QCOMPARE(made.size(), 1);
        QVERIFY(made.first()->editor()->filePath().isEmpty());
        made.first()->close();
    }

    // Arrange All puts the presentation windows side by side, each in a column of its own; Cascade stacks them, each a step lower and to the right of the one before. Both are on the View tab.
    void arrangeAllAndCascadeSetTheWindowsOut()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QFile json(QStringLiteral(":/deck/ribbon.json"));
        QVERIFY(json.open(QIODevice::ReadOnly));
        const QByteArray ribbon = json.readAll();
        QVERIFY(ribbon.contains("\"win.arrange\"") && ribbon.contains("\"win.cascade\""));
        QCOMPARE(w.act(QStringLiteral("win.arrange"))->text(), QStringLiteral("Arrange All"));
        QCOMPARE(w.act(QStringLiteral("win.cascade"))->text(), QStringLiteral("Cascade"));
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        w.newSlide();
        QVERIFY(w.saveTo(path));
        w.act(QStringLiteral("win.new"))->trigger();
        QPointer<DeckWindow> second;
        for (AppWindow *a : AppWindow::windows())
            if (auto *d = qobject_cast<DeckWindow *>(a); d && d != &w) second = d;
        QVERIFY(second);
        QTRY_VERIFY(second->isVisible());
        // (a window another test left open would take a column too, and windows can't be narrower than their own least width)
        QList<QPointer<AppWindow>> others;
        for (AppWindow *a : AppWindow::windows())
            if (a != &w && a != second && a->isVisible()) others << a;
        for (const QPointer<AppWindow> &a : others) a->hide();
        w.act(QStringLiteral("win.arrange"))->trigger();
        // Each window has a column of its own: they start half the screen's width apart (a window may be wider than its column when its least width says so).
        QCOMPARE(qAbs(w.pos().x() - second->pos().x()), w.screen()->availableGeometry().width() / 2);
        // (the columns are as tall as the screen's free area: windows that leave room below them stack)
        w.resize(w.width(), w.screen()->availableGeometry().height() / 2);
        second->resize(second->width(), w.screen()->availableGeometry().height() / 2);
        w.act(QStringLiteral("win.cascade"))->trigger();
        QCOMPARE(qAbs(w.pos().x() - second->pos().x()), 30);
        QCOMPARE(qAbs(w.pos().y() - second->pos().y()), 30);
        for (const QPointer<AppWindow> &a : others)
            if (a) a->show();
        second->close();
        QTRY_VERIFY(second.isNull());
        Settings::get().removeRecentFile(path);
    }

    // The Help tab has Help, Keyboard Shortcuts, What's New, and Feedback: the last two open their pages, and Keyboard Shortcuts opens the Help pane on the shortcuts topic.
    void theHelpTabHasHelpShortcutsWhatsNewAndFeedback()
    {
        DeckWindow w;
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        QVERIFY(w.ribbon()->tab(QStringLiteral("Help")));
        QCOMPARE(w.act(QStringLiteral("help.shortcuts"))->text(), QStringLiteral("Keyboard Shortcuts"));
        QCOMPARE(w.act(QStringLiteral("help.whatsNew"))->text(), QStringLiteral("What's New"));
        QCOMPARE(w.act(QStringLiteral("help.feedback"))->text(), QStringLiteral("Feedback"));
        const auto saved = help::openUrl;
        QList<QUrl> opened;
        help::openUrl = [&](const QUrl &u) {
            opened << u;
            return true;
        };
        w.act(QStringLiteral("help.feedback"))->trigger();
        w.act(QStringLiteral("help.whatsNew"))->trigger();
        help::openUrl = saved;
        QCOMPARE(opened, (QList<QUrl>{help::feedbackUrl(), help::whatsNewUrl()}));
        QDockWidget *dock = w.findChild<QDockWidget *>(QStringLiteral("helpDock"));
        QVERIFY(!dock || !dock->isVisible());
        w.act(QStringLiteral("help.shortcuts"))->trigger();
        dock = w.findChild<QDockWidget *>(QStringLiteral("helpDock"));
        QVERIFY(dock && dock->isVisible());
    }

    // Go To (Ctrl+G) is in Home > Editing beside Find and Replace; it asks for a slide number and moves to that slide, out of any text being typed.
    void goToMovesToASlide()
    {
        DeckWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        for (int i = 0; i < 4; ++i) w.newSlide();
        Editor *ed = w.editor();
        QCOMPARE(w.act(QStringLiteral("edit.goTo"))->text(), QStringLiteral("Go To…"));
        QCOMPARE(w.act(QStringLiteral("edit.goTo"))->shortcut().toString(QKeySequence::NativeText), QKeySequence(Qt::CTRL | Qt::Key_G).toString(QKeySequence::NativeText));
        int inEditing = 0;
        for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
            if (b->defaultAction() == w.act(QStringLiteral("edit.goTo"))) ++inEditing;
        QCOMPARE(inEditing, 1);
        ed->setCurrentPage(4);
        ed->beginTextEdit(placeholderOfSlide(*ed->doc(), 4, 0)->id);
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            auto *n = d->findChild<QSpinBox *>(QStringLiteral("goToNumber"));
            QVERIFY(n);
            QCOMPARE(n->value(), 5);
            QCOMPARE(n->maximum(), 5);
            n->setValue(2);
        });
        QCOMPARE(ed->currentPage(), 1);
        QVERIFY(!ed->isEditingText());
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) { d->findChild<QSpinBox *>(QStringLiteral("goToNumber"))->setValue(4); }, false);
        QCOMPARE(ed->currentPage(), 1);
    }

    // Go To also goes to a section (by name or number), a comment (next, previous, or by number), and an object (by the name the Selection pane shows); the dialog has the "Go to what" list of JeffWrite's, an entry, and Next, Previous, and Go To.
    static void pickGoToKind(QDialog *d, const QString &kind)
    {
        auto *kinds = d->findChild<QListWidget *>(QStringLiteral("goToKinds"));
        QVERIFY(kinds);
        const auto found = kinds->findItems(kind, Qt::MatchExactly);
        QCOMPARE(found.size(), 1);
        kinds->setCurrentItem(found.first());
    }
    static void pressGoTo(QDialog *d, const char *button)
    {
        auto *b = d->findChild<QPushButton *>(QString::fromLatin1(button));
        QVERIFY(b);
        QVERIFY(b->isEnabled());
        b->click();
    }

    void goToMovesToASectionByName()
    {
        DeckWindow w;
        for (int i = 0; i < 5; ++i) w.newSlide();
        Editor *ed = w.editor();
        deck::addSection(*ed->doc(), 0, QStringLiteral("Opening"));
        deck::addSection(*ed->doc(), 2, QStringLiteral("Budget Review"));
        deck::addSection(*ed->doc(), 4, QStringLiteral("Closing"));
        ed->setCurrentPage(0);
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            pickGoToKind(d, QStringLiteral("Section"));
            auto *what = d->findChild<QLineEdit *>(QStringLiteral("goToWhat"));
            QVERIFY(what);
            what->setText(QStringLiteral("budget"));
            pressGoTo(d, "goToGo");
        });
        QCOMPARE(ed->currentPage(), 2);
        // Next from there.
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            pickGoToKind(d, QStringLiteral("Section"));
            pressGoTo(d, "goToNext");
        }, false);
        QCOMPARE(ed->currentPage(), 4);
        // An unknown name is refused, in words, and nothing moves.
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            pickGoToKind(d, QStringLiteral("Section"));
            d->findChild<QLineEdit *>(QStringLiteral("goToWhat"))->setText(QStringLiteral("Nowhere"));
            pressGoTo(d, "goToGo");
            QVERIFY(d->isVisible());
            QVERIFY(d->findChild<QLabel *>(QStringLiteral("goToProblem"))->text().contains(QStringLiteral("Nowhere")));
        }, false);
        QCOMPARE(ed->currentPage(), 4);
    }

    void goToNextAndPreviousComment()
    {
        DeckWindow w;
        w.resize(1200, 800);
        for (int i = 0; i < 4; ++i) w.newSlide();
        Editor *ed = w.editor();
        const comments::CommentAuthor pat{QStringLiteral("Pat Doe"), QStringLiteral("PD")};
        // No comments: a clear message, nothing moves.
        ed->setCurrentPage(2);
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            pickGoToKind(d, QStringLiteral("Comment"));
            pressGoTo(d, "goToNext");
            QVERIFY(d->isVisible());
            QVERIFY(!d->findChild<QLabel *>(QStringLiteral("goToProblem"))->text().isEmpty());
        }, false);
        QCOMPARE(ed->currentPage(), 2);
        const QString a = comments::addComment(*ed->doc()->pages[1], pat, QStringLiteral("A"), QPointF(10, 10));
        const QString b = comments::addComment(*ed->doc()->pages[3], pat, QStringLiteral("B"), QPointF(10, 10));
        const QString c = comments::addComment(*ed->doc()->pages[3], pat, QStringLiteral("C"), QPointF(20, 20));
        ed->setCurrentPage(1);
        auto press = [&w](const char *button) {
            withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [button](QDialog *d) {
                pickGoToKind(d, QStringLiteral("Comment"));
                pressGoTo(d, button);
            }, false);
        };
        press("goToNext");   // nothing open: the first comment from this slide on
        QCOMPARE(ed->currentPage(), 1);
        QCOMPARE(w.commentsPane()->currentComment(), a);
        QVERIFY(w.commentsPane()->isVisibleTo(&w));
        press("goToNext");
        QCOMPARE(ed->currentPage(), 3);
        QCOMPARE(w.commentsPane()->currentComment(), b);
        press("goToNext");
        QCOMPARE(w.commentsPane()->currentComment(), c);
        press("goToNext");   // wraps to the first
        QCOMPARE(ed->currentPage(), 1);
        QCOMPARE(w.commentsPane()->currentComment(), a);
        press("goToPrevious");   // wraps to the last
        QCOMPARE(ed->currentPage(), 3);
        QCOMPARE(w.commentsPane()->currentComment(), c);
        // By number.
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            pickGoToKind(d, QStringLiteral("Comment"));
            d->findChild<QLineEdit *>(QStringLiteral("goToWhat"))->setText(QStringLiteral("2"));
            pressGoTo(d, "goToGo");
        });
        QCOMPARE(w.commentsPane()->currentComment(), b);
    }

    void goToAnObjectByItsNameSelectsItOnItsSlide()
    {
        DeckWindow w;
        for (int i = 0; i < 4; ++i) w.newSlide();
        Editor *ed = w.editor();
        auto shape = std::make_shared<ShapeItem>();
        shape->name = QStringLiteral("Revenue Chart");
        const QString id = shape->id;
        ed->doc()->pages[3]->items.push_back(shape);
        ed->setCurrentPage(0);
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            pickGoToKind(d, QStringLiteral("Object"));
            d->findChild<QLineEdit *>(QStringLiteral("goToWhat"))->setText(QStringLiteral("revenue chart"));
            pressGoTo(d, "goToGo");
        });
        QCOMPARE(ed->currentPage(), 3);
        QCOMPARE(ed->selection(), QStringList{id});
        // A name nothing has.
        ed->setCurrentPage(0);
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            pickGoToKind(d, QStringLiteral("Object"));
            d->findChild<QLineEdit *>(QStringLiteral("goToWhat"))->setText(QStringLiteral("Profit Table"));
            pressGoTo(d, "goToGo");
            QVERIFY(d->isVisible());
            QVERIFY(d->findChild<QLabel *>(QStringLiteral("goToProblem"))->text().contains(QStringLiteral("Profit Table")));
        }, false);
        QCOMPARE(ed->currentPage(), 0);
    }

    // The slide entry is the number box it always was, and is the list's first choice.
    void goToSlideStillHasItsNumberBox()
    {
        DeckWindow w;
        for (int i = 0; i < 3; ++i) w.newSlide();
        Editor *ed = w.editor();
        ed->setCurrentPage(0);
        withDialog([&w] { w.act(QStringLiteral("edit.goTo"))->trigger(); }, QStringLiteral("goToDialog"), [](QDialog *d) {
            auto *kinds = d->findChild<QListWidget *>(QStringLiteral("goToKinds"));
            QVERIFY(kinds);
            QCOMPARE(kinds->item(0)->text(), QStringLiteral("Slide"));
            QCOMPARE(kinds->currentRow(), 0);
            auto *n = d->findChild<QSpinBox *>(QStringLiteral("goToNumber"));
            QVERIFY(n);
            QVERIFY(n->isVisibleTo(d));
            QCOMPARE(n->maximum(), 4);
            n->setValue(3);
        });
        QCOMPARE(ed->currentPage(), 2);
    }

    // Find Next goes through the text of every slide in order from the current one (titles, bodies, shapes, tables, and the notes) and round
    // to the start; each match is shown on its slide, selected.
    void findGoesThroughEverySlideNotesTablesAndShapes()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        fillFindDeck(w);
        Editor *ed = w.editor();
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("review"));
        const QStringList all = {QStringLiteral("1:review@5"), QStringLiteral("2:review@3"), QStringLiteral("2:Review@21"), QStringLiteral("2:review@7 in the notes"),
                                 QStringLiteral("3:Review@0"), QStringLiteral("3:review@13"), QStringLiteral("3:review@5"), QStringLiteral("3:Review@0")};
        QCOMPARE(findAll(w, 9), all + QStringList{QStringLiteral("1:review@5")});
        QVERIFY(pane->status().isEmpty());
        // The match is on its slide, in the notes pane when it is a note.
        ed->setCurrentPage(0);
        ed->endTextEdit();
        QStringList slides;
        for (int i = 0; i < 4; ++i) {
            pane->findNext();
            slides << QString::number(ed->currentPage() + 1);
        }
        QCOMPARE(slides, (QStringList{QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("2"), QStringLiteral("2")}));
        QVERIFY(w.notesPane()->isVisible());
        QCOMPARE(w.notesPane()->textCursor().selectedText(), QStringLiteral("review"));
        QVERIFY(!ed->isEditingText());
        QApplication::processEvents();
        shot(&w, QStringLiteral("find-notes-match"));
        pane->findNext();
        pane->findNext();
        QApplication::processEvents();
        shot(&w, QStringLiteral("find-slide-match"));
        // Not in the notes when they are turned off.
        pane->speakerNotes()->setChecked(false);
        ed->setCurrentPage(0);
        ed->endTextEdit();
        QCOMPARE(findAll(w, 8), (QStringList{QStringLiteral("1:review@5"), QStringLiteral("2:review@3"), QStringLiteral("2:Review@21"), QStringLiteral("3:Review@0"),
                                             QStringLiteral("3:review@13"), QStringLiteral("3:review@5"), QStringLiteral("3:Review@0"), QStringLiteral("1:review@5")}));
        // Match case, and whole words only.
        pane->speakerNotes()->setChecked(true);
        pane->matchCase()->setChecked(true);
        ed->setCurrentPage(0);
        ed->endTextEdit();
        QCOMPARE(findAll(w, 5), (QStringList{QStringLiteral("1:review@5"), QStringLiteral("2:review@3"), QStringLiteral("2:review@7 in the notes"), QStringLiteral("3:review@13"),
                                             QStringLiteral("3:review@5")}));
        pane->matchCase()->setChecked(false);
        pane->wholeWords()->setChecked(true);
        ed->setCurrentPage(0);
        ed->endTextEdit();
        QCOMPARE(findAll(w, 7), (QStringList{QStringLiteral("1:review@5"), QStringLiteral("2:review@3"), QStringLiteral("2:Review@21"), QStringLiteral("2:review@7 in the notes"),
                                             QStringLiteral("3:review@5"), QStringLiteral("3:Review@0"), QStringLiteral("1:review@5")}));
        // Nothing found says so and leaves everything as it was.
        pane->wholeWords()->setChecked(false);
        pane->findBox()->setText(QStringLiteral("nothing like this"));
        const QString before = matchShown(w);
        QVERIFY(!pane->findNext());
        QVERIFY2(pane->status().contains(QStringLiteral("\"nothing like this\" was not found")), qPrintable(pane->status()));
        QCOMPARE(matchShown(w), before);
    }

    // The search starts at the slide being edited, and at the text cursor when text is being typed in.
    void findStartsWhereYouAre()
    {
        DeckWindow w;
        w.show();
        fillFindDeck(w);
        Editor *ed = w.editor();
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("review"));
        ed->setCurrentPage(2);
        QCOMPARE(findAll(w, 3), (QStringList{QStringLiteral("3:Review@0"), QStringLiteral("3:review@13"), QStringLiteral("3:review@5")}));
        ed->setCurrentPage(1);
        ed->endTextEdit();
        ed->clearSelection();
        QCOMPARE(findAll(w, 2), (QStringList{QStringLiteral("2:review@3"), QStringLiteral("2:Review@21")}));
        // With the caret after the first match in the body, the next is the second, not the first again.
        ed->setCurrentPage(1);
        ed->beginTextEdit(placeholderOfSlide(*ed->doc(), 1, 1)->id, 10);
        QCOMPARE(findAll(w, 1), (QStringList{QStringLiteral("2:Review@21")}));
        // A search from the end of the last slide's body goes on to its shape.
        ed->setCurrentPage(2);
        ed->beginTextEdit(placeholderOfSlide(*ed->doc(), 2, 1)->id, 100);
        QVERIFY(ed->isEditingText());
        QCOMPARE(findAll(w, 1), (QStringList{QStringLiteral("3:review@5")}));
    }

    // Ctrl+F and Ctrl+H both leave the cursor in Find what, with what was there selected.
    void findAndReplaceKeysLeaveTheCursorInFindWhatWithItsTextSelected()
    {
        DeckWindow w;
        w.show();
        for (const char *id : {"edit.find", "edit.replace"}) {
            w.act(QString::fromLatin1(id))->trigger();
            DeckFindPane *pane = w.findPane();
            QVERIFY2(pane, id);
            QTRY_VERIFY2(w.focusWidget() == pane->findBox(), id);
            pane->findBox()->setText(QStringLiteral("typed before"));
            w.act(QStringLiteral("edit.replace"))->trigger();
            QTRY_VERIFY2(w.focusWidget() == pane->findBox(), id);
            QTRY_COMPARE(pane->findBox()->selectedText(), QStringLiteral("typed before"));
            pane->replaceBox()->setFocus();
            QTRY_VERIFY(w.focusWidget() == pane->replaceBox());
        }
    }

    void closeIsOnCtrlWAndCtrlF4()
    {
        DeckWindow w;
        const QList<QKeySequence> keys = w.act(QStringLiteral("file.close"))->shortcuts();
        QVERIFY(keys.contains(QKeySequence(Qt::CTRL | Qt::Key_W)));
        QVERIFY(keys.contains(QKeySequence(Qt::CTRL | Qt::Key_F4)));
    }

    // Replace All swaps every match, notes included, as one step that undoes, and says how many.
    void replaceAllIsOneStepAndSaysHowMany()
    {
        DeckWindow w;
        w.show();
        fillFindDeck(w);
        Editor *ed = w.editor();
        Document *d = ed->doc();
        w.showFindPane(true);
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("review"));
        pane->replaceBox()->setText(QStringLiteral("audit"));
        const QString title = storyText(w, placeholderOfSlide(*d, 0, 0)->storyId);
        const int steps = ed->undoStack()->count();
        pane->replaceAll();
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(pane->status(), QStringLiteral("JeffDeck made 8 replacements."));
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 0, 0)->storyId), QStringLiteral("Year audit"));
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 1, 1)->storyId), QStringLiteral("We audit profit and audit again"));
        QCOMPARE(deck::notesText(*d, *d->pages[1]), QStringLiteral("Do not audit the numbers"));
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 2, 1)->storyId), QStringLiteral("audits and paudits"));
        QCOMPARE(storyText(w, static_cast<ShapeItem *>(d->pages[2]->items[2].get())->storyId), QStringLiteral("Peer audit"));
        QCOMPARE(storyText(w, static_cast<TableItem *>(d->pages[2]->items[3].get())->cells[0].storyId), QStringLiteral("audit"));
        // The notes pane shows the new words when its slide is the one being edited.
        ed->setCurrentPage(1);
        QCOMPARE(w.notesPane()->toPlainText(), QStringLiteral("Do not audit the numbers"));
        // One Undo puts every word back.
        ed->undo();
        d = ed->doc();
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 0, 0)->storyId), title);
        QCOMPARE(deck::notesText(*d, *d->pages[1]), QStringLiteral("Do not review the numbers"));
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 2, 1)->storyId), QStringLiteral("Reviews and previews"));
        QCOMPARE(storyText(w, static_cast<TableItem *>(d->pages[2]->items[3].get())->cells[0].storyId), QStringLiteral("Review"));
        QCOMPARE(ed->undoStack()->index(), steps);
        // Without the notes, and with case and whole words; one match says "1 replacement", none says none and adds no step.
        pane->speakerNotes()->setChecked(false);
        pane->matchCase()->setChecked(true);
        pane->wholeWords()->setChecked(true);
        pane->replaceAll();
        QCOMPARE(pane->status(), QStringLiteral("JeffDeck made 3 replacements."));
        QCOMPARE(deck::notesText(*d, *d->pages[1]), QStringLiteral("Do not review the numbers"));
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 0, 0)->storyId), QStringLiteral("Year audit"));
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 2, 1)->storyId), QStringLiteral("Reviews and previews"));
        ed->undo();
        pane->findBox()->setText(QStringLiteral("Profit"));
        pane->replaceAll();
        QCOMPARE(pane->status(), QStringLiteral("JeffDeck made 1 replacement."));
        ed->undo();
        const int stepsNow = ed->undoStack()->count();
        pane->findBox()->setText(QStringLiteral("zzz"));
        pane->replaceAll();
        QCOMPARE(ed->undoStack()->count(), stepsNow);
        QVERIFY2(pane->status().contains(QStringLiteral("no replacements")), qPrintable(pane->status()));
    }

    // Replace swaps the match that is shown, in a box or in the notes, and goes on to the next; each is a step of its own.
    void replaceSwapsTheMatchShownAndMovesOn()
    {
        DeckWindow w;
        w.show();
        fillFindDeck(w);
        Editor *ed = w.editor();
        Document *d = ed->doc();
        w.showFindPane(true);
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("review"));
        pane->replaceBox()->setText(QStringLiteral("audit"));
        const int steps = ed->undoStack()->count();
        // Nothing is shown yet: Replace only finds the first.
        pane->replaceOne();
        QCOMPARE(matchShown(w), QStringLiteral("1:review@5"));
        QCOMPARE(ed->undoStack()->count(), steps);
        pane->replaceOne();
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 0, 0)->storyId), QStringLiteral("Year audit"));
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        QCOMPARE(matchShown(w), QStringLiteral("2:review@3"));
        pane->replaceOne();
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 1, 1)->storyId), QStringLiteral("We audit profit and Review again"));
        QCOMPARE(matchShown(w), QStringLiteral("2:Review@20"));
        pane->replaceOne();
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 1, 1)->storyId), QStringLiteral("We audit profit and audit again"));
        QCOMPARE(matchShown(w), QStringLiteral("2:review@7 in the notes"));
        // In the notes.
        pane->replaceOne();
        QCOMPARE(deck::notesText(*d, *d->pages[1]), QStringLiteral("Do not audit the numbers"));
        QCOMPARE(ed->undoStack()->count(), steps + 4);
        QCOMPARE(matchShown(w), QStringLiteral("3:Review@0"));
        ed->undo();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[1]), QStringLiteral("Do not review the numbers"));
    }

    // The pane's boxes are named for screen readers.
    void findPaneControlsAreNamed()
    {
        DeckWindow w;
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        for (QLineEdit *e : pane->findChildren<QLineEdit *>()) {
            QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(e);
            QVERIFY(iface);
            QVERIFY2(!iface->text(QAccessible::Name).trimmed().isEmpty(), qPrintable(e->objectName()));
        }
        for (QAbstractButton *b : pane->findChildren<QAbstractButton *>()) QVERIFY(!b->text().isEmpty());
    }

private:
    // A real mouse click: pressed and let go on the slide at a point of the page, through the canvas.
    static void clickSlide(DeckWindow &w, const QPointF &page, Qt::MouseButton button)
    {
        Canvas *cv = w.canvas();
        const QPointF v = cv->pageToView(page);
        QMouseEvent press(QEvent::MouseButtonPress, v, cv->viewport()->mapToGlobal(v.toPoint()), button, button, Qt::NoModifier);
        QApplication::sendEvent(cv->viewport(), &press);
        QMouseEvent release(QEvent::MouseButtonRelease, v, cv->viewport()->mapToGlobal(v.toPoint()), button, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(cv->viewport(), &release);
    }
    static QString longWords()
    {
        QString out;
        for (int i = 0; i < 40; ++i) out += QStringLiteral("longer words ");
        return out;
    }

private Q_SLOTS:
    // Replace All fits what the new words need, as typing them would: a title a program had shrunk is fitted here from now on, a box that
    // grows to fit grows, a table's rows grow; one Undo gives all of it back.
    void replaceAllClearsAStoredShrinkAndRefitsBoxesAndTables()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        Editor *ed = w.editor();
        Document *d = ed->doc();
        TextItem *title = placeholderOfSlide(*d, 0, 0);
        QTextCursor(d->storyDoc(title->storyId)).insertText(QStringLiteral("review"));
        title->autofit = TextItem::ShrinkOnOverflow;
        title->fitAsStored = true;
        title->fitScale = 0.8;
        auto grow = std::make_shared<TextItem>();
        grow->rect = QRectF(100, 300, 200, 30);
        grow->storyId = d->createStory(QStringLiteral("review"));
        grow->autofit = TextItem::GrowBox;
        d->pages[0]->items.push_back(grow);
        w.insertTable(1, 2);
        auto *table = static_cast<TableItem *>(d->pages[0]->items.back().get());
        QTextCursor(d->storyDoc(table->cells[0].storyId)).insertText(QStringLiteral("Review"));
        ed->clearSelection();
        ed->notifyLive();
        ed->undoStack()->clear();
        const double growHeight = grow->rect.height(), rowHeight = table->rowH[0];
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("review"));
        pane->replaceBox()->setText(longWords());
        pane->replaceAll();
        QVERIFY(!title->fitAsStored);
        QVERIFY2(grow->rect.height() > growHeight + 50, qPrintable(QString::number(grow->rect.height())));
        QVERIFY2(table->rowH[0] > rowHeight + 50, qPrintable(QString::number(table->rowH[0])));
        const double h = grow->rect.height(), r = table->rowH[0];
        ed->autoGrowText(grow.get());
        ed->fitTableRows(table);
        QCOMPARE(grow->rect.height(), h);
        QCOMPARE(table->rowH[0], r);
        ed->undo();
        d = ed->doc();
        QVERIFY(placeholderOfSlide(*d, 0, 0)->fitAsStored);
        QCOMPARE(d->pages[0]->items[2]->rect.height(), growHeight);
        QCOMPARE(static_cast<TableItem *>(d->pages[0]->items[3].get())->rowH[0], rowHeight);
    }

    // Find reaches text in groups and on hidden slides, and Text Art words (shown by selecting the Text Art); the layouts and the
    // slide master are the presentation's design, not its words, and are left alone.
    void findReachesGroupsHiddenSlidesAndTextArtButNotLayouts()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        Editor *ed = w.editor();
        w.newSlide();
        w.newSlide();
        Document *d = ed->doc();
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 0, 0)->storyId)).insertText(QStringLiteral("Plain review"));
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 1, 0)->storyId)).insertText(QStringLiteral("Hidden review"));
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 2, 0)->storyId)).insertText(QStringLiteral("Group review one"));
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 2, 1)->storyId)).insertText(QStringLiteral("Group review two"));
        d->pages[1]->hidden = true;
        auto art = std::make_shared<TextArtItem>();
        art->rect = QRectF(100, 400, 300, 80);
        art->text = QStringLiteral("Art review words");
        d->pages[2]->items.push_back(art);
        auto art2 = std::make_shared<TextArtItem>();
        art2->rect = QRectF(100, 300, 300, 80);
        art2->text = QStringLiteral("Second review art");
        d->pages[2]->items.push_back(art2);
        const QString artId = art->id, art2Id = art2->id;
        // A word in a layout's prompt: not the presentation's.
        QString layoutStory;
        for (const auto &m : d->masters)
            for (const auto &it : m->items)
                if (it->type() == ItemType::Text && layoutStory.isEmpty()) layoutStory = static_cast<TextItem *>(it.get())->storyId;
        QVERIFY(!layoutStory.isEmpty());
        QTextCursor(d->storyDoc(layoutStory)).insertText(QStringLiteral(" review"));
        ed->setCurrentPage(2);
        ed->select(QStringList{placeholderOfSlide(*d, 2, 0)->id, placeholderOfSlide(*d, 2, 1)->id});
        slideMenu(w);   // the commands are enabled as the selection allows
        w.act(QStringLiteral("arr.group"))->trigger();
        QCOMPARE(ed->selectionKind(), QStringLiteral("group"));
        ed->clearSelection();
        ed->setCurrentPage(0);
        ed->notifyLive();
        ed->undoStack()->clear();
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("review"));
        QCOMPARE(findAll(w, 4), (QStringList{QStringLiteral("1:review@6"), QStringLiteral("2:review@7"), QStringLiteral("3:review@6"), QStringLiteral("3:review@6")}));
        QCOMPARE(ed->currentPage(), 2);
        QVERIFY(ed->isEditingText());
        // The Text Art is shown by selecting it, and Replace swaps its words; the next search goes on from there.
        QVERIFY(pane->findNext());
        QCOMPARE(ed->currentPage(), 2);
        QVERIFY(!ed->isEditingText());
        QCOMPARE(ed->selection(), QStringList{artId});
        pane->replaceBox()->setText(QStringLiteral("audit"));
        pane->replaceOne();
        QCOMPARE(static_cast<TextArtItem *>(ed->doc()->item(artId))->text, QStringLiteral("Art audit words"));
        QCOMPARE(ed->selection(), QStringList{art2Id});   // on to the second
        // Replace All: the group's, the hidden slide's, the first slide's, and the other Text Art's, but not the layout's.
        pane->replaceAll();
        QCOMPARE(pane->status(), QStringLiteral("JeffDeck made 5 replacements."));
        d = ed->doc();
        QVERIFY(storyText(w, layoutStory).contains(QStringLiteral(" review")));
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 1, 0)->storyId), QStringLiteral("Hidden audit"));
        QCOMPARE(static_cast<TextArtItem *>(d->item(art2Id))->text, QStringLiteral("Second audit art"));
        ed->undo();
        QCOMPARE(static_cast<TextArtItem *>(ed->doc()->item(art2Id))->text, QStringLiteral("Second review art"));
        QCOMPARE(static_cast<TextArtItem *>(ed->doc()->item(artId))->text, QStringLiteral("Art audit words"));
        pane->findBox()->setText(QStringLiteral("review words"));
        QVERIFY(!pane->findNext());
        pane->findBox()->setText(QStringLiteral("audit words"));
        QVERIFY(pane->findNext());
        QCOMPARE(ed->selection(), QStringList{artId});
    }

    // The words that replace a match are not searched for again: after Replace the next match is the next one, and Replace All makes one pass.
    void aReplacementThatHoldsTheSearchTextIsNotFoundAgain()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        Document *d = ed->doc();
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 0, 0)->storyId)).insertText(QStringLiteral("cat and cat"));
        QTextCursor(d->storyDoc(d->pages[0]->notesStoryId)).insertText(QStringLiteral("cat"));
        ed->notifyLive();
        ed->undoStack()->clear();
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("concatenate"));
        pane->replaceOne();
        QCOMPARE(matchShown(w), QStringLiteral("1:cat@0"));
        pane->replaceOne();
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 0, 0)->storyId), QStringLiteral("concatenate and cat"));
        QCOMPARE(matchShown(w), QStringLiteral("1:cat@16"));
        pane->replaceOne();
        QCOMPARE(storyText(w, placeholderOfSlide(*d, 0, 0)->storyId), QStringLiteral("concatenate and concatenate"));
        QCOMPARE(matchShown(w), QStringLiteral("1:cat@0 in the notes"));
        pane->replaceOne();
        QCOMPARE(deck::notesText(*d, *d->pages[0]), QStringLiteral("concatenate"));
        ed->undo();
        ed->undo();
        ed->undo();
        pane->replaceAll();
        QCOMPARE(pane->status(), QStringLiteral("JeffDeck made 3 replacements."));
        QCOMPARE(storyText(w, placeholderOfSlide(*ed->doc(), 0, 0)->storyId), QStringLiteral("concatenate and concatenate"));
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("concatenate"));
    }

    // Two matches in one notes box are both found, in order, and Replace on the first leaves the second to be found where it moved to.
    void twoMatchesInOneNotesBoxAreBothFound()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        Document *d = ed->doc();
        QTextCursor(d->storyDoc(d->pages[0]->notesStoryId)).insertText(QStringLiteral("review one and review two"));
        ed->notifyLive();
        ed->undoStack()->clear();
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("review"));
        QCOMPARE(findAll(w, 3), (QStringList{QStringLiteral("1:review@0 in the notes"), QStringLiteral("1:review@15 in the notes"), QStringLiteral("1:review@0 in the notes")}));
        pane->replaceBox()->setText(QStringLiteral("audit"));
        pane->replaceOne();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("audit one and review two"));
        QCOMPARE(matchShown(w), QStringLiteral("1:review@14 in the notes"));
        pane->replaceOne();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("audit one and audit two"));
        QVERIFY(!pane->findNext());
        QVERIFY2(pane->status().contains(QStringLiteral("was not found")), qPrintable(pane->status()));
    }

    // A real right click (pressed and let go on the slide, not a menu request made up in the test) selects the object it is on, keeps the
    // objects selected together when it is on one of them, and clears the selection on the bare slide.
    void aRightClickSelectsTheObjectUnderIt()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        Editor *ed = w.editor();
        Document *d = ed->doc();
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 0, 0)->storyId)).insertText(QStringLiteral("Title words"));
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 0, 1)->storyId)).insertText(QStringLiteral("Subtitle words"));
        ed->notifyLive();
        QApplication::processEvents();
        const QString titleId = placeholderOfSlide(*d, 0, 0)->id, subId = placeholderOfSlide(*d, 0, 1)->id;
        const QPointF titleAt = placeholderOfSlide(*d, 0, 0)->bounds().center(), subAt = placeholderOfSlide(*d, 0, 1)->bounds().center();
        ed->select(titleId);
        clickSlide(w, subAt, Qt::RightButton);
        QCOMPARE(ed->selection(), QStringList{subId});
        QVERIFY(slideMenu(w).contains(QStringLiteral("edit.cut")));
        // On one of two selected objects, both stay selected.
        ed->select(QStringList{titleId, subId});
        clickSlide(w, titleAt, Qt::RightButton);
        QCOMPARE(ed->selection().size(), 2);
        QVERIFY(slideMenu(w).contains(QStringLiteral("arr.group")));
        // On the bare slide, nothing is selected.
        clickSlide(w, QPointF(5, 5), Qt::RightButton);
        QVERIFY(ed->selection().isEmpty());
        QVERIFY(slideMenu(w).contains(QStringLiteral("slide.reset")));
    }

    // A right click on the bare slide while typing ends the typing, so the menu is the slide's; on the text being typed in, it stays.
    void aRightClickOnTheBareSlideWhileTypingEndsTheTyping()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        Editor *ed = w.editor();
        Document *d = ed->doc();
        QTextCursor(d->storyDoc(placeholderOfSlide(*d, 0, 0)->storyId)).insertText(QStringLiteral("Title words"));
        ed->notifyLive();
        QApplication::processEvents();
        const QString titleId = placeholderOfSlide(*d, 0, 0)->id;
        const QPointF titleAt = placeholderOfSlide(*d, 0, 0)->bounds().center();
        ed->beginTextEdit(titleId);
        clickSlide(w, titleAt, Qt::RightButton);
        QVERIFY(ed->isEditingText());
        QVERIFY(slideMenu(w).contains(QStringLiteral("fmt.fontDialog")));
        clickSlide(w, QPointF(5, 5), Qt::RightButton);
        QVERIFY(!ed->isEditingText());
        QVERIFY(ed->selection().isEmpty());
        const QStringList ids = slideMenu(w);
        QVERIFY2(ids.contains(QStringLiteral("slide.reset")) && !ids.contains(QStringLiteral("fmt.fontDialog")), qPrintable(ids.join(QLatin1Char(' '))));
    }

    // The pane's message is plain text, and a long search text can't stretch the pane: it is cut short and may break anywhere.
    void findPaneMessageIsPlainTextAndNarrow()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        w.showFindPane();
        DeckFindPane *pane = w.findPane();
        QLabel *status = pane->findChild<QLabel *>(QStringLiteral("findStatus"));
        QVERIFY(status);
        pane->findBox()->setText(QStringLiteral("<b>x"));
        pane->findNext();
        QCOMPARE(status->textFormat(), Qt::PlainText);
        QVERIFY2(pane->status().contains(QStringLiteral("\"<b>x\" was not found")), qPrintable(pane->status()));
        pane->findBox()->setText(QString(120, QLatin1Char('x')));
        pane->findNext();
        QVERIFY2(pane->status().size() < 200, qPrintable(QString::number(pane->status().size())));
        QVERIFY2(status->minimumSizeHint().width() < 300, qPrintable(QString::number(status->minimumSizeHint().width())));
        pane->replaceBox()->setText(QStringLiteral("y"));
        pane->replaceAll();
        QVERIFY2(pane->status().size() < 200, qPrintable(QString::number(pane->status().size())));
        QVERIFY2(status->minimumSizeHint().width() < 300, qPrintable(QString::number(status->minimumSizeHint().width())));
    }

    // The Selection Pane lists the slide's objects by name, the one in front first. A row picks the object; a name typed in a row names it; a box hides or shows it (a hidden object is not
    // drawn on the slide, and Show All and Hide All set every box); the buttons and a drag move it in the order. Each change is one step of Undo.
    void selectionPaneListsNamesHidesAndOrdersObjects()
    {
        DeckWindow w;
        w.resize(1400, 900);
        w.show();
        Editor *ed = w.editor();
        auto d = deck::newPresentation();
        d->pages[0]->items.clear();
        auto add = [&](const QString &name, const QColor &color, double x) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->name = name;
            s->rect = QRectF(x, 100, 100, 100);
            s->fill = jp::Fill::solid(jp::ColorRef::rgb(color));
            s->stroke = jp::Stroke::none();
            d->pages[0]->items.push_back(s);
            return s->id;
        };
        const QString back = add(QStringLiteral("Back"), Qt::red, 50), middle = add(QString(), Qt::blue, 150), front = add(QStringLiteral("Front"), Qt::green, 250);
        ed->setDocument(std::move(d));
        auto item = [&](const QString &id) { return ed->doc()->item(id); };
        auto order = [&] {
            QStringList ids;
            for (const auto &it : ed->surfaceItems()) ids << it->id;
            return ids;
        };
        auto greenShown = [&] {
            PaintContext ctx;
            ctx.doc = ed->doc();
            ctx.cache = &ed->cache();
            return Renderer::renderToImage(ctx, 0, 1.0).pixelColor(300, 150) == QColor(Qt::green);
        };
        QAction *open = w.act(QStringLiteral("arr.selectionPane"));
        QVERIFY(open);
        QVERIFY(open->isEnabled());
        open->trigger();
        auto *list = w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 3);
        QCOMPARE(list->item(0)->text(), QStringLiteral("Front"));
        QCOMPARE(list->item(2)->text(), QStringLiteral("Back"));
        QVERIFY(!list->item(1)->text().isEmpty());
        QCOMPARE(list->item(0)->checkState(), Qt::Checked);
        list->setCurrentRow(2);
        QCOMPARE(ed->selection(), QStringList{back});
        list->item(2)->setText(QStringLiteral("Logo"));
        QTRY_COMPARE(item(back)->name, QStringLiteral("Logo"));
        ed->undo();
        QCOMPARE(item(back)->name, QStringLiteral("Back"));
        ed->redo();
        QCOMPARE(item(back)->name, QStringLiteral("Logo"));
        QVERIFY(greenShown());
        QTRY_COMPARE(list->item(0)->text(), QStringLiteral("Front"));
        list->item(0)->setCheckState(Qt::Unchecked);
        QTRY_VERIFY(item(front)->hidden);
        QVERIFY(!greenShown());
        ed->undo();
        QVERIFY(!item(front)->hidden);
        QVERIFY(greenShown());
        auto *hideAll = w.findChild<QAbstractButton *>(QStringLiteral("selectionHideAll"));
        auto *showAll = w.findChild<QAbstractButton *>(QStringLiteral("selectionShowAll"));
        QVERIFY(hideAll && showAll);
        hideAll->click();
        QTRY_VERIFY(item(back)->hidden && item(middle)->hidden && item(front)->hidden);
        showAll->click();
        QTRY_VERIFY(!item(back)->hidden && !item(middle)->hidden && !item(front)->hidden);
        QCOMPARE(order(), (QStringList{back, middle, front}));
        QTRY_COMPARE(list->count(), 3);
        list->setCurrentRow(0);
        auto *backward = w.findChild<QAbstractButton *>(QStringLiteral("selectionBackward"));
        QVERIFY(backward);
        backward->click();
        QCOMPARE(order(), (QStringList{back, front, middle}));
        ed->undo();
        QCOMPARE(order(), (QStringList{back, middle, front}));
        QTRY_COMPARE(list->count(), 3);
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 3));
        QTRY_COMPARE(order(), (QStringList{front, back, middle}));
        ed->undo();
        QCOMPARE(order(), (QStringList{back, middle, front}));
        // Another slide has its own objects.
        ed->setCurrentPage(0);
        QTRY_COMPARE(list->count(), 3);
    }

    // Full Screen is a switch on the View tab (F11): the window fills the screen, the command's check follows the window, and the same command leaves it. Esc leaves it too, when the slide
    // has nothing of its own to put away.
    void fullScreenIsOnTheViewTabAndEscLeavesIt()
    {
        QFile file(QStringLiteral(":/ribbon.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonArray tabs = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("tabs")).toArray();
        bool onViewTab = false;
        for (const QJsonValue &t : tabs)
            if (t.toObject().value(QStringLiteral("name")).toString() == QLatin1String("View"))
                onViewTab = QJsonDocument(t.toObject()).toJson().contains("view.fullScreen");
        QVERIFY(onViewTab);
        DeckWindow w;
        w.resize(1100, 750);
        w.show();
        QAction *fs = w.act(QStringLiteral("view.fullScreen"));
        QVERIFY(fs);
        QVERIFY(fs->isCheckable() && fs->isEnabled());
        QCOMPARE(fs->shortcut().toString(QKeySequence::NativeText), QKeySequence(Qt::Key_F11).toString(QKeySequence::NativeText));
        QVERIFY(!w.isFullScreen() && !fs->isChecked());
        fs->trigger();
        QTRY_VERIFY(w.isFullScreen());
        QTRY_VERIFY(fs->isChecked());
        fs->trigger();
        QTRY_VERIFY(!w.isFullScreen());
        QTRY_VERIFY(!fs->isChecked());
        fs->trigger();
        QTRY_VERIFY(w.isFullScreen());
        w.editor()->clearSelection();
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QTRY_VERIFY(!w.isFullScreen());
        QTRY_VERIFY(!fs->isChecked());
        // With an object selected the slide has it to put away first.
        w.editor()->select(w.editor()->surfaceItems().front()->id);
        fs->trigger();
        QTRY_VERIFY(w.isFullScreen());
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QVERIFY(w.isFullScreen());
        QVERIFY(w.editor()->selection().isEmpty());
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QTRY_VERIFY(!w.isFullScreen());
    }

    // A hidden object is left out of the outline, Find, Select All, and the empty-placeholder prompts; the slide, its thumbnail, and a layout draw without it.
    void hiddenObjectsAreLeftOutOfTheOutlineFindThePromptsAndThePictures()
    {
        auto d = deck::newPresentation();
        auto *title = static_cast<TextItem *>(d->pages[0]->items[0].get());
        d->storyDoc(title->storyId)->setPlainText(QStringLiteral("Needle title"));
        auto outline = [&](const Document &doc) { return deck::outputOutlineText(doc, deck::OutputOptions()); };
        QVERIFY(outline(*d).contains(QStringLiteral("Needle title")));
        auto found = [&](const Document &doc) {
            for (const FindStory &st : findStories(doc))
                if (doc.storyDoc(st.storyId) && doc.storyDoc(st.storyId)->toPlainText().contains(QStringLiteral("Needle"))) return true;
            return false;
        };
        QVERIFY(found(*d));
        title->hidden = true;
        QVERIFY(!outline(*d).contains(QStringLiteral("Needle title")));
        QVERIFY(!found(*d));
        // The window: Select All, and the prompts of the empty placeholders (a hidden one shows none).
        DeckWindow w;
        w.resize(1400, 900);
        w.show();
        Editor *ed = w.editor();
        auto bare = deck::newPresentation();
        for (const ItemPtr &it : bare->pages[0]->items) it->hidden = true;
        ed->setDocument(std::move(bare));
        w.act(QStringLiteral("edit.selectAll"))->trigger();
        QVERIFY(ed->selection().isEmpty());
        QTRY_VERIFY(!w.canvas()->grab().isNull());
        const QImage hiddenPrompts = w.canvas()->grab().toImage();
        auto empty = deck::newPresentation();
        empty->pages[0]->items.clear();
        ed->setDocument(std::move(empty));
        QTRY_VERIFY(!w.canvas()->grab().isNull());
        {
            const QImage other = w.canvas()->grab().toImage();
            QRect box;
            for (int y = 0; y < std::min(other.height(), hiddenPrompts.height()); ++y)
                for (int x = 0; x < std::min(other.width(), hiddenPrompts.width()); ++x)
                    if (other.pixel(x, y) != hiddenPrompts.pixel(x, y)) box = box.united(QRect(x, y, 1, 1));
            QVERIFY2(box.isNull() && other.size() == hiddenPrompts.size(), qPrintable(QStringLiteral("differ in %1,%2 %3x%4 sizes %5 %6").arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height()).arg(other.width()).arg(hiddenPrompts.width())));
        }
        ed->setDocument(deck::newPresentation());
        QTRY_VERIFY(!w.canvas()->grab().isNull());
        QVERIFY(w.canvas()->grab().toImage() != hiddenPrompts);   // (the same prompts, shown, are on the screen)
        // A shape on the slide and one on its layout, hidden: the thumbnail is what the slide is without them, and shown they change it.
        auto picture = [&](bool onLayout, bool hidden) {
            auto doc = deck::newPresentation();
            auto red = std::make_shared<jp::ShapeItem>();
            red->rect = QRectF(0, 0, 900, 500);
            red->fill = jp::Fill::solid(jp::ColorRef::rgb(Qt::red));
            red->hidden = hidden;
            (onLayout ? doc->master(doc->pages[0]->masterId)->items : doc->pages[0]->items).insert((onLayout ? doc->master(doc->pages[0]->masterId)->items : doc->pages[0]->items).begin(), red);
            LayoutCache cache;
            return deck::slideImage(*doc, &cache, 0, 480);
        };
        const QImage plain = [&] {
            auto doc = deck::newPresentation();
            LayoutCache cache;
            return deck::slideImage(*doc, &cache, 0, 480);
        }();
        for (const bool onLayout : {false, true}) {
            QVERIFY(picture(onLayout, false) != plain);
            QCOMPARE(picture(onLayout, true), plain);
        }
    }

    // A slide of 20,000 objects: the pane lists them, Select All, a nudge, and a drag of a row 1,000 places each take a few seconds of the window thread's processor time at most. Processor time, not the wall clock: on a busy machine a nudge took over 6 s by the clock. The bound is six: on CI sharing a busy machine a nudge used 3.3 s of processor time, and what this guards against, work that grows with the square of the count, takes minutes.
    void aSlideOfTwentyThousandObjectsIsHandledQuickly()
    {
        DeckWindow w;
        w.resize(1400, 900);
        w.show();
        Editor *ed = w.editor();
        auto d = deck::newPresentation();
        d->pages[0]->items.clear();
        for (int i = 0; i < 20000; ++i) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->rect = QRectF(i % 500, i / 500, 5, 5);
            d->pages[0]->items.push_back(s);
        }
        ed->setDocument(std::move(d));
        qint64 began = 0;
        auto within = [&](const char *what) {
            const qint64 ms = (jp::threadCpuMicros() - began) / 1000;
            began = jp::threadCpuMicros();
            QVERIFY2(ms < 6000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QStringLiteral("%1 took %2 ms").arg(QLatin1String(what)).arg(ms)));
        };
        began = jp::threadCpuMicros();
        w.act(QStringLiteral("arr.selectionPane"))->trigger();
        auto *list = w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 20000);
        within("opening the pane");
        began = jp::threadCpuMicros();
        w.act(QStringLiteral("edit.selectAll"))->trigger();
        QCOMPARE(int(ed->selection().size()), 20000);
        w.findChild<SelectionPane *>(QStringLiteral("selectionPane"))->refresh();   // (the pane follows the selection)
        QCOMPARE(list->currentRow(), 0);
        within("Select All");
        ed->moveSelectionBy(3, 3);
        within("a nudge");
        const QString moved = ed->surfaceItems()[19999]->id;
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 1000));
        QCOMPARE(ed->surfaceItems()[19999 - 999]->id, moved);
        within("a drag of 1,000 places");
    }

    // Esc is left to what wants it (text being typed, KeyTips, the ribbon, a dialog, the File screen); a maximized window comes back maximized; and a window closed while full screen with the File
    // screen open leaves no filter behind.
    void escLeavesFullScreenOnlyWhenNothingElseWantsIt()
    {
        auto w = std::make_unique<DeckWindow>();
        w->resize(1100, 750);
        w->showMaximized();
        QVERIFY(QTest::qWaitForWindowActive(w.get()));
        QTRY_VERIFY(w->isMaximized());
        QAction *fs = w->act(QStringLiteral("view.fullScreen"));
        Editor *ed = w->editor();
        auto enter = [&] {
            if (!w->isFullScreen()) fs->trigger();
            QTRY_VERIFY(w->isFullScreen());
            w->canvas()->setFocus();
        };
        ed->select(ed->surfaceItems().front()->id);
        ed->beginTextEdit(ed->surfaceItems().front()->id, 0);
        enter();
        QTest::keyClick(w->canvas(), Qt::Key_Escape);
        QVERIFY(w->isFullScreen());
        QVERIFY(!ed->isEditingText());
        ed->clearSelection();
        KeyTips *tips = nullptr;
        for (QObject *child : w->children())
            if ((tips = dynamic_cast<KeyTips *>(child))) break;
        QVERIFY(tips);
        tips->showTop();
        QVERIFY(tips->level() != KeyTips::Off);
        QTest::keyClick(w->canvas(), Qt::Key_Escape);
        QVERIFY(w->isFullScreen());
        QCOMPARE(int(tips->level()), int(KeyTips::Off));
        w->ribbon()->focusCurrentTab();
        QTRY_VERIFY(QApplication::focusWidget() && w->ribbon()->isAncestorOf(QApplication::focusWidget()));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QVERIFY(w->isFullScreen());
        w->canvas()->setFocus();
        {
            QDialog dialog(w.get());
            QTimer::singleShot(100, &dialog, [&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
            dialog.exec();
        }
        QVERIFY(w->isFullScreen());
        w->showFileScreen();
        QTest::keyClick(w.get(), Qt::Key_Escape);
        QVERIFY(w->isFullScreen());
        w->canvas()->setFocus();
        QTest::keyClick(w->canvas(), Qt::Key_Escape);
        QTRY_VERIFY(!w->isFullScreen());
        QTRY_VERIFY(w->isMaximized());   // (as it was before)
        // Closed while full screen with the File screen open.
        fs->trigger();
        QTRY_VERIFY(w->isFullScreen());
        QVERIFY(w->fullScreenRequested());
        w->showFileScreen();
        w.reset();
        QWidget probe;
        probe.show();
        QTest::keyClick(&probe, Qt::Key_Escape);   // (the keys of the program go through the filters of the program, and the closed window's is not among them)
        QCoreApplication::processEvents();
    }
    // Options > Customize > Keyboard: a custom key for Redo is what the Redo tooltip shows after the window rewrites it, and the tooltips it wrote are not undone by a change of another command's keys.
    void aCustomRedoKeyShowsInTheTooltip()
    {
        using namespace jp;
        const auto cleanup = qScopeGuard([] { Settings::get().setValue(QStringLiteral("keys/custom"), QString()); });
        Settings::get().setValue(QStringLiteral("keys/custom"), QString());
        DeckWindow w;
        w.refreshNow();
        QVERIFY(w.act(QStringLiteral("edit.redo"))->toolTip().endsWith(QStringLiteral("(%1)").arg(KeyMap::shownKey(w.act(QStringLiteral("edit.redo"))))));
        const QString undoTip = w.act(QStringLiteral("edit.undo"))->toolTip();
        const QKeySequence key(Qt::CTRL | Qt::ALT | Qt::Key_9);
        KeyMap map(&w);
        QCOMPARE(int(map.add(QStringLiteral("edit.redo"), key).status), int(KeyMap::Add::Added));
        QCOMPARE(int(map.add(QStringLiteral("edit.selectAll"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_8)).status), int(KeyMap::Add::Added));
        map.save();
        map.applyAll();
        QCOMPARE(w.act(QStringLiteral("edit.undo"))->toolTip(), undoTip);   // (a tooltip the window wrote is left as it is)
        w.refreshNow();   // (the window rewrites them at each change)
        const QString shown = key.toString(QKeySequence::NativeText);
        QVERIFY2(w.act(QStringLiteral("edit.redo"))->toolTip().endsWith(QStringLiteral("(%1)").arg(shown)), qPrintable(w.act(QStringLiteral("edit.redo"))->toolTip()));
        QVERIFY(!w.act(QStringLiteral("edit.redo"))->toolTip().contains(QStringLiteral("Ctrl+Y")));
    }

    // ---------------- Notes Page: the notes' box shows the note formatted, zoomed with the page (slice 3) ----------------
    // The grab of a widget, and the printed page's rendering of the notes' place, as pictures at the same zoom, are read as lines of ink: where each line of text starts and ends.
    static QVector<InkLine> inkLines(const QImage &shot, int gap = 0)
    {
        QImage flat(shot.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        {
            QPainter p(&flat);
            p.drawImage(0, 0, shot);
        }
        QVector<InkLine> lines;
        int open = -1, left = 0, right = 0;
        for (int y = 0; y <= flat.height(); ++y) {
            int l = flat.width(), r = -1;
            if (y < flat.height())
                for (int x = 0; x < flat.width(); ++x)
                    if (qGray(flat.pixel(x, y)) < 150) {
                        l = std::min(l, x);
                        r = std::max(r, x);
                    }
            if (r >= 0) {
                if (open < 0) {
                    open = y;
                    left = l;
                    right = r;
                }
                left = std::min(left, l);
                right = std::max(right, r);
            } else if (open >= 0) {
                // (a gap of a few rows is the same line: an underline sits apart from the letters above it)
                int next = y;
                while (next < flat.height() && next - y < gap) {
                    bool ink = false;
                    for (int x = 0; x < flat.width() && !ink; ++x) ink = qGray(flat.pixel(x, next)) < 150;
                    if (ink) break;
                    ++next;
                }
                if (next < flat.height() && next - y < gap) continue;
                lines.push_back({open, y - 1, left, right});
                open = -1;
            }
        }
        return lines;
    }
    // The printed page's picture of the notes' place, at the view's zoom.
    static QImage printedNotes(NotesPageView *v, Editor *ed)
    {
        QImage img(v->viewport()->size(), QImage::Format_ARGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        deck::OutputOptions o;
        o.layout = deck::PrintLayout::NotesPages;
        o.hiddenSlides = true;
        o.slides = {0};
        const double k = v->zoom() * v->logicalDpiX() / 72.0;
        p.translate(v->pageRect().topLeft());
        p.scale(k, k);
        deck::paintOutputPage(&p, *ed->doc(), &ed->cache(), o, 0, v->paper());
        p.end();
        return img.copy(v->notesRect().toRect());
    }
    // A window in Notes Page view with a slide whose notes are the story `fill` makes, the box showing them at zoom 1.
    static void notesPageWith(DeckWindow &w, NotesPane **out, const std::function<void(QTextCursor &)> &fill)
    {
        Editor *ed = w.editor();
        w.resize(1440, 900);
        w.show();
        w.newSlide();
        ed->setCurrentPage(0);
        w.act(QStringLiteral("view.notesPage"))->trigger();
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->notesBox()->isVisible() && v->viewport()->width() > 300);
        QTextCursor c(notesStory(ed));
        fill(c);
        v->setZoom(1.0);
        v->reload();
        ed->undoStack()->clear();
        *out = v->notesBox();
    }
    // The box shows the note formatted (bold, italic, underline, a link, a line break) and is as big as the printed page's words at every zoom; zooming changes only what is shown:
    // the note's words, formats, default font, and revision stay as they were.
    void theNotesPageBoxShowsTheNoteFormattedAndZoomsWithThePage()
    {
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &c) {
            QTextCharFormat bold;
            bold.setFontWeight(QFont::Bold);
            c.insertText(QStringLiteral("Plain "), QTextCharFormat());
            c.insertText(QStringLiteral("bold"), bold);
            c.insertText(QStringLiteral(" words"), QTextCharFormat());
            c.insertText(QString(QChar::LineSeparator));
            QTextCharFormat link;
            link.setAnchor(true);
            link.setAnchorHref(QStringLiteral("https://example.com/"));
            c.insertText(QStringLiteral("a link"), link);
        });
        NotesPageView *v = w.notesPageView();
        Editor *ed = w.editor();
        const QTextDocument *story = notesStory(ed);
        QVERIFY(box->document() == story);
        QTextCursor at(box->document());
        at.setPosition(8);
        QVERIFY2(at.charFormat().fontWeight() > QFont::Normal, "the box's document is the formatted story");
        const QString html = story->toHtml();
        const QFont font = story->defaultFont();
        const int revision = story->revision();
        QCOMPARE(box->displayScale(), v->zoom() * v->notesFit());
        auto height = [&] { return box->document()->size().height(); };
        QTRY_VERIFY(height() > 1);
        const double one = height();
        v->setZoom(2.0);
        QCOMPARE(box->displayScale(), 2.0 * v->notesFit());
        QTRY_VERIFY2(height() > one * 1.8 && height() < one * 2.2, qPrintable(QStringLiteral("%1 -> %2").arg(one).arg(height())));
        v->setZoom(0.5);
        QTRY_VERIFY2(height() > one * 0.4 && height() < one * 0.6, qPrintable(QStringLiteral("%1 -> %2").arg(one).arg(height())));
        QCOMPARE(story->toHtml(), html);
        QCOMPARE(story->defaultFont(), font);
        QCOMPARE(story->revision(), revision);
    }

    // What the notes page prints and exports is what the box shows: the same lines (each paragraph, each line break, the words with their marks and the link as words), at the same
    // size and place, compared as pictures of the notes' place.
    void thePrintedNotesPageAndTheBoxShowTheSameLines()
    {
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &c) {
            QTextCharFormat bold, italic, under, link;
            bold.setFontWeight(QFont::Bold);
            italic.setFontItalic(true);
            under.setFontUnderline(true);
            link.setAnchor(true);
            link.setAnchorHref(QStringLiteral("https://example.com/"));
            c.insertText(QStringLiteral("Opening line"), QTextCharFormat());
            c.insertBlock();
            c.insertText(QStringLiteral("Bold"), bold);
            c.insertText(QStringLiteral(" and "), QTextCharFormat());
            c.insertText(QStringLiteral("italic"), italic);
            c.insertText(QStringLiteral(" and "), QTextCharFormat());
            c.insertText(QStringLiteral("underlined"), under);
            c.insertBlock();
            c.insertText(QStringLiteral("See "), QTextCharFormat());
            c.insertText(QStringLiteral("the link"), link);
            c.insertText(QString(QChar::LineSeparator));
            c.insertText(QStringLiteral("after a line break"), QTextCharFormat());
            c.insertBlock();
            c.insertText(QStringLiteral("Last"), QTextCharFormat());
        });
        NotesPageView *v = w.notesPageView();
        Editor *ed = w.editor();
        QCOMPARE(v->notesFit(), 1.0);
        QTRY_VERIFY(box->document()->size().height() > 1);
        box->moveCursor(QTextCursor::Start);   // (the caret is not in the middle of the words the lines are read from)
        QVERIFY(box->takeTarget());   // (the page draws the words with the printed layout once it is the person's to edit, and the caret on them)
        QTRY_VERIFY(v->boxIsEditing() && v->pageDrawsNotes());
        QImage page = v->viewport()->grab().toImage();
        {
            QPainter wipe(&page);
            wipe.fillRect(v->caretRectInView().adjusted(-2, -2, 2, 2), Qt::white);
        }
        const QRect seen = v->notesRect().toRect().intersected(v->viewport()->rect());   // (the part of the place the window shows)
        const QVector<InkLine> shown = inkLines(page.copy(seen), 4), printed = inkLines(printedNotes(v, ed).copy(0, 0, seen.width(), seen.height()), 4);
        QVERIFY(shown.size() >= 5);
        QCOMPARE(shown.size(), printed.size());   // (one line for each paragraph and line break, in both)
        const int span = std::max(1, printed.last().bottom - printed.first().top);
        for (int i = 0; i < shown.size(); ++i) {
            QVERIFY2(qAbs(shown[i].top - printed[i].top) <= std::max(8, span / 10), qPrintable(QStringLiteral("line %1: %2 and %3").arg(i).arg(shown[i].top).arg(printed[i].top)));
            QVERIFY2(qAbs(shown[i].left - printed[i].left) <= 6, qPrintable(QStringLiteral("line %1 starts at %2 and %3").arg(i).arg(shown[i].left).arg(printed[i].left)));
            const int width = std::max(1, printed[i].right - printed[i].left);
            QVERIFY2(qAbs((shown[i].right - shown[i].left) - width) <= width / 4 + 6, qPrintable(QStringLiteral("line %1 is %2 wide and %3").arg(i).arg(shown[i].right - shown[i].left).arg(width)));
        }
    }

    // ---- Fixes after the review of the notes views (Nov 26): where a note opens, how a list is indented, how a link looks ----
    // A note of `n` short paragraphs, "Paragraph 0" and on.
    static void paragraphsNote(QTextCursor &c, int n)
    {
        for (int i = 0; i < n; ++i) {
            if (i) c.insertBlock();
            c.insertText(QStringLiteral("Paragraph %1 of a long note").arg(i), QTextCharFormat());
        }
    }
    // Pictures for the review (only when RN9_SHOT_PREFIX names a path prefix): the widget as it is on screen.
    static void rn9Shot(QWidget *w, const QString &name)
    {
        const QString prefix = qEnvironmentVariable("RN9_SHOT_PREFIX");
        if (!prefix.isEmpty()) w->grab().save(prefix + name + QStringLiteral(".png"));
    }
    // The number of the paragraph at the top left of a view's viewport (what a person reads first).
    static int firstShownParagraph(QTextEdit *e) { return e->cursorForPosition(QPoint(4, 2)).blockNumber(); }

    // A long note opens at its top in the pane, the Notes Page box, and again after another slide was shown: the first line a person sees is the note's first, the caret is at its start,
    // and the view is not scrolled (it used to open at the end).
    void aLongNoteOpensAtItsTopInEveryView()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        { QTextCursor c(notesStory(ed)); c.select(QTextCursor::Document); c.removeSelectedText(); paragraphsNote(c, 41); }
        pane->reload();
        QTRY_VERIFY(pane->document()->blockCount() == 41);
        QVERIFY2(pane->verticalScrollBar()->maximum() > 0, "the note is longer than the pane (or the test shows nothing)");
        // another slide, and back: the top again, not where the first one was left
        w.newSlide();
        ed->setCurrentPage(1);
        QTRY_VERIFY(pane->document() != notesStory(ed));
        ed->setCurrentPage(0);
        QTRY_COMPARE(pane->document(), notesStory(ed));
        QCOMPARE(pane->verticalScrollBar()->value(), 0);
        QCOMPARE(firstShownParagraph(pane), 0);
        pane->moveCursor(QTextCursor::End);   // (a person reads to the end: another slide and back still opens at the top)
        QVERIFY(pane->verticalScrollBar()->value() > 0);
        ed->setCurrentPage(1);
        QTRY_VERIFY(pane->document() != notesStory(ed));
        ed->setCurrentPage(0);
        QTRY_COMPARE(pane->document(), notesStory(ed));
        QCOMPARE(pane->verticalScrollBar()->value(), 0);
        QCOMPARE(firstShownParagraph(pane), 0);
        // the Notes Page box
        w.act(QStringLiteral("view.notesPage"))->trigger();
        NotesPane *box = w.notesPageView()->notesBox();
        QTRY_VERIFY(box->isVisible() && box->document() == notesStory(ed));
        QCOMPARE(box->verticalScrollBar()->value(), 0);
        QCOMPARE(firstShownParagraph(box), 0);
        QCOMPARE(box->textCursor().position(), 0);
    }

    // A click in the gutter beside the markers (on the view, not on its words) puts the caret at the start of the line it is beside, as a click left of the words of a line does.
    void aClickInTheMarkerGutterPutsTheCaretAtTheStartOfThatLine()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        fillMixedListNote(notesStory(w.editor()));
        pane->reload();
        pane->setMinimumHeight(400);
        ListMarkers *marks = pane->listMarkers();
        QTRY_VERIFY(marks->gutterLeft() > 0 && marks->visibleMarkers().size() >= 8);
        const QVector<ListMarkers::Marker> shown = marks->visibleMarkers();
        for (int i : {1, 3, 5}) {
            const ListMarkers::Marker m = shown[i];
            const QPoint at(int(m.rect.center().x()), int(m.rect.center().y()));
            QVERIFY2(at.x() < pane->viewport()->x(), "the marker is in the gutter, left of the words");
            QTest::mouseClick(pane, Qt::LeftButton, Qt::NoModifier, at);
            QVERIFY2(pane->textCursor().position() == m.blockPos && !pane->textCursor().hasSelection(), qPrintable(QStringLiteral("marker %1: caret at %2, line starts at %3").arg(m.text).arg(pane->textCursor().position()).arg(m.blockPos)));
            QVERIFY(pane->isTarget());
        }
    }

    // An item with no words has no marker on the printed page (the next one is still counted: 1 and 3); the views draw the same.
    void anEmptyListItemShowsNoMarkerAsOnThePrintedPage()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        QTextDocument *st = notesStory(w.editor());
        {
            QTextCursor c(st);
            c.select(QTextCursor::Document);
            c.removeSelectedText();
            c.insertText(QStringLiteral("one"));
            c.insertBlock();
            c.insertBlock();
            c.insertText(QStringLiteral("three"));
            QTextCursor all(st);
            all.select(QTextCursor::Document);
            QTextListFormat lf;
            lf.setStyle(QTextListFormat::ListDecimal);
            lf.setNumberSuffix(QStringLiteral("."));
            lf.setIndent(0);
            all.createList(lf);
            for (QTextBlock b = st->begin(); b.isValid(); b = b.next()) {
                QTextCursor bc(b);
                QTextBlockFormat bf = b.blockFormat();
                bf.setLeftMargin(18);
                bf.setTextIndent(-18);
                bc.setBlockFormat(bf);
            }
        }
        pane->reload();
        QCOMPARE(printedMarkerTexts(w.editor()), (QStringList{"1.", "3."}));
        QTRY_COMPARE(markerTexts(pane), printedMarkerTexts(w.editor()));
        // By pixels: left of its line the empty item has nothing drawn (the plain mark the document draws itself is covered, and no marker is put over it), and the items with words have their
        // markers.
        auto leftOfLine = [&](int number) {
            const QTextBlock b = pane->document()->findBlockByNumber(number);
            QTextCursor c(pane->document());
            c.setPosition(b.position());
            const QRect r = pane->cursorRect(c);
            const QImage shot = pane->grab().toImage();
            return inkIn(shot, QRectF(2, pane->viewport()->y() + r.top(), textStart(pane, b.position()) - 3, r.height()), shot.pixelColor(2, shot.height() - 4));   // (the gutter's own color, below the words; not the frame at the edge)
        };
        QTRY_VERIFY2(leftOfLine(0) > 5, "the first item has its marker");
        QVERIFY2(leftOfLine(2) > 5, "the third item has its marker");
        rn9Shot(pane, QStringLiteral("item6-empty-item"));
        QCOMPARE(leftOfLine(1), 0);
    }

    // A paragraph indented by levels (the indent a list's levels use) is indented once by the zoom: its text starts as far right of the plain text as the story's indent width, times the
    // zoom (it was times the zoom twice: 49 pixels at 100%, about 10 at 50%, 170 at 200%). (A left margin in points is laid out by the text view in pixels at any zoom: not covered.)
    void aListIsIndentedOnceAtEveryZoom()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        {
            QTextCursor c(notesStory(w.editor()));
            c.select(QTextCursor::Document);
            c.removeSelectedText();
            c.insertText(QStringLiteral("Plain first"));
            c.insertBlock();
            QTextBlockFormat deep;
            deep.setIndent(2);
            c.setBlockFormat(deep);
            c.insertText(QStringLiteral("Two levels in"));
        }
        pane->reload();
        pane->setMinimumHeight(300);
        auto indentAt = [&](double zoom) {
            pane->setDisplayScale(zoom);
            QTextCursor a(pane->document()), b(pane->document());
            a.setPosition(0);
            b.setPosition(pane->document()->lastBlock().position());
            return double(pane->cursorRect(b).left() - pane->cursorRect(a).left());
        };
        const double at1 = indentAt(1.0);
        QVERIFY2(at1 > 20, qPrintable(QString::number(at1)));
        for (double zoom : {0.5, 2.0})
            QVERIFY2(qAbs(indentAt(zoom) - at1 * zoom) <= 2.0 + zoom, qPrintable(QStringLiteral("at %1: %2 px, at 100%: %3 px").arg(zoom).arg(indentAt(zoom)).arg(at1)));
        pane->setDisplayScale(1.0);
    }

    // Links are drawn as the printed page draws them (the pictures in both window themes are in the shots test): the scheme's link color and an underline. The words of a link are those color, the words beside it are not,
    // and the page's own picture agrees.
    void linksInTheNotesPaneAreDrawnAsLinks()
    {
        {
            DeckWindow w;
            NotesPane *pane = notesWith(w, QStringLiteral("x"));
            QTextCursor c(notesStory(w.editor()));
            c.select(QTextCursor::Document);
            c.removeSelectedText();
            QTextCharFormat link;
            link.setAnchor(true);
            link.setAnchorHref(QStringLiteral("https://example.com/"));
            c.insertText(QStringLiteral("See "), QTextCharFormat());
            c.insertText(QStringLiteral("the linked words"), link);
            c.insertText(QStringLiteral(" and more"), QTextCharFormat());
            pane->reload();
            QTRY_VERIFY(pane->document()->size().height() > 1);
            const QColor want = w.editor()->doc()->colors.slot(Hyperlink);
            auto near = [&](const QColor &a, int tol) { return qAbs(a.red() - want.red()) + qAbs(a.green() - want.green()) + qAbs(a.blue() - want.blue()) < tol; };
            // (the words beside the link are counted with a tight tolerance: where text is drawn with colored sub-pixel fringes, as in the CI runners' image, the edges of dark letters pass for the link's blue within 90, while the link's own solid pixels stay within 12)
            auto count = [&](int from, int to, int tol = 90) {
                QTextCursor a(pane->document()), b(pane->document());
                a.setPosition(from);
                b.setPosition(to);
                const QRect ra = pane->cursorRect(a), rb = pane->cursorRect(b);
                const QImage img = pane->viewport()->grab().toImage();
                int n = 0;
                for (int y = ra.top(); y <= ra.bottom() + 2; ++y)
                    for (int x = ra.left() + 2; x < rb.left() - 2 && x < img.width(); ++x) n += near(img.pixelColor(x, y), tol);   // (an underline's end rounds one pixel into the next letter's gap)
                return n;
            };
            const QString tag = QStringLiteral("pane");
            QVERIFY2(count(4, 20) > 40, qPrintable(tag + QStringLiteral(": the link is not in the link color")));
            QVERIFY2(count(4, 20, 12) > 20 && count(0, 4, 12) == 0 && count(20, 29, 12) == 0, qPrintable(tag + QStringLiteral(": words beside the link are")));
            // an underline: a row of that color under the letters, across most of the link's width
            QTextCursor a(pane->document()), b(pane->document());
            a.setPosition(4);
            b.setPosition(20);
            const QRect ra = pane->cursorRect(a), rb = pane->cursorRect(b);
            const QImage img = pane->viewport()->grab().toImage();
            int best = 0;
            for (int y = ra.top(); y <= ra.bottom() + 3; ++y) {
                int n = 0;
                for (int x = ra.left(); x < rb.left(); ++x) n += near(img.pixelColor(x, y), 90);
                best = std::max(best, n);
            }
            QVERIFY2(best >= (rb.left() - ra.left()) * 8 / 10, qPrintable(tag + QStringLiteral(": no underline (") + QString::number(best) + QLatin1Char(')')));
        }
    }

    // The Notes Page box shows what prints: until the person edits, the page draws the notes with the printed page's own layout, so every line is where the printed page has it (within
    // a pixel at 100%, for a short note and a long one), the last visible line is the printed page's last, and the box draws nothing of its own on top.
    void theNotesPageShowsTheNotesAsTheyPrint()
    {
        for (int paragraphs : {6, 250}) {
            DeckWindow w;
            NotesPane *box = nullptr;
            notesPageWith(w, &box, [&](QTextCursor &c) { paragraphsNote(c, paragraphs); });
            NotesPageView *v = w.notesPageView();
            Editor *ed = w.editor();
            v->setZoom(v->fitZoom());   // (the whole page is in view)
            QTRY_COMPARE(box->displayScale(), v->zoom() * v->notesFit());
            const QString tag = QStringLiteral("%1 paragraphs").arg(paragraphs);
            QVERIFY(!v->boxIsEditing());
            QVERIFY2(box->isGhost(), "the box draws nothing while the page shows the notes");
            QTRY_VERIFY(v->viewport()->width() > 300);
            const QRect place = v->notesRect().toRect();
            const QVector<InkLine> printed = inkLines(printedNotes(v, ed), 0), shown = inkLines(v->viewport()->grab().toImage().copy(place), 0);
            QVERIFY2(printed.size() >= (paragraphs == 6 ? 5 : 0), qPrintable(tag));
            // (a long note's cut is marked by a bar and its label, drawn in the window's highlight color over the last rows: with a dark highlight (the app's own) the label and bar join
            // the last printed lines in the count, so the lines are counted above them)
            const int markRows = paragraphs == 6 ? 0 : 30;
            const auto above = [&](const QVector<InkLine> &lines) {
                int n = 0;
                for (const InkLine &l : lines) n += l.bottom < place.height() - markRows;
                return n;
            };
            QVERIFY2(above(shown) >= above(printed), qPrintable(tag + QStringLiteral(": the page shows fewer lines than print (%1 and %2)").arg(above(shown)).arg(above(printed))));
            // (the page draws the bar that says the notes are cut over the printed lines' last row: only the lines above it are compared)
            for (int i = 0; i < printed.size(); ++i) {
                if (printed[i].bottom > place.height() - 6 || (paragraphs != 6 && i >= 30)) break;   // (the first lines of a long note: past them the page's bar and its label are drawn)
                const int allow = paragraphs == 6 ? 1 : 3;   // (a long note is set at the smallest steps, where the lines are a few pixels apart and the page's fractional origin rounds each differently, as on the Mac)
                QVERIFY2(qAbs(shown[i].top - printed[i].top) <= allow && (paragraphs != 6 || qAbs(shown[i].left - printed[i].left) <= 1), qPrintable(tag + QStringLiteral(": line %1 is at %2 and prints at %3 (left %4 and %5)").arg(i).arg(shown[i].top).arg(printed[i].top).arg(shown[i].left).arg(printed[i].left)));
            }
            if (paragraphs == 6) QVERIFY2(!v->notesCut(), "a short note is not cut");
            else {
                QVERIFY2(v->notesCut(), "a note that cannot be set small enough is cut at the page's last line");
                QVERIFY2(printed.size() < paragraphs, qPrintable(QStringLiteral("print shows %1 of %2 paragraphs").arg(printed.size()).arg(paragraphs)));
                // the cut is visible: a bar of the highlight color under the box
                const QImage page = v->viewport()->grab().toImage();
                const QColor accent = v->palette().color(QPalette::Highlight);
                int bar = 0;
                for (int x = place.left() + 4; x < place.right() - 4; ++x)
                    for (int dy = -2; dy <= 0; ++dy) {
                        const QColor c = page.pixelColor(x, place.bottom() + dy);
                        if (qAbs(c.red() - accent.red()) + qAbs(c.green() - accent.green()) + qAbs(c.blue() - accent.blue()) < 60) {
                            ++bar;
                            break;
                        }
                    }
                QVERIFY2(bar > place.width() / 2, qPrintable(QStringLiteral("bar pixels: %1").arg(bar)));
                // the rest is reachable: the box, taken for editing, holds every paragraph and scrolls to the last
                box->moveCursor(QTextCursor::Start);   // (the test filled the note in place: a note a person opens has its caret at its start)
                QVERIFY(box->takeTarget());
                QTRY_VERIFY(v->boxIsEditing() && !box->isGhost());
                QCOMPARE(box->document()->blockCount(), paragraphs);
                QCOMPARE(box->verticalScrollBar()->value(), 0);
                QVERIFY2(box->verticalScrollBar()->maximum() > 0, "the box scrolls");
                box->verticalScrollBar()->setValue(box->verticalScrollBar()->maximum());
                QVERIFY2(firstShownParagraph(box) > printed.size() / 2, "scrolled to later paragraphs");
            }
        }
    }

    // A click on a line of the notes the page shows puts the caret in that line's paragraph (where the printed words are, not where the box would have laid them), and hands the page's
    // words over to the box.
    void aClickOnTheNotesPutsTheCaretWhereThePrintedWordsAre()
    {
        for (int line : {2, 9}) {   // (a window of its own for each: once the box is the editing view, a click is the box's own)
            DeckWindow w;
            NotesPane *box = nullptr;
            notesPageWith(w, &box, [&](QTextCursor &c) { paragraphsNote(c, 12); });
            NotesPageView *v = w.notesPageView();
            v->setZoom(v->fitZoom());
            QTRY_COMPARE(box->displayScale(), v->zoom() * v->notesFit());
            const QVector<InkLine> printed = inkLines(printedNotes(v, w.editor()), 0);
            QVERIFY2(printed.size() >= 11, qPrintable(QString::number(printed.size())));
            const QPoint at(printed[line].left + (printed[line].right - printed[line].left) / 3, (printed[line].top + printed[line].bottom) / 2);
            QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, at);
            QTRY_VERIFY(v->boxIsEditing());
            QCOMPARE(box->textCursor().blockNumber(), line);
            QVERIFY(box->isTarget());
        }
    }

    // The first click into the Notes Page box moves no line: the page goes on drawing the words with the printed layout while they are edited (the caret and the selection are drawn on
    // it), so every line is where it was within a pixel, at three zooms, with a wrapped paragraph in the note; typing then draws the new words where the printed page would, and the
    // box has no look of its own over the page.
    void theFirstClickIntoTheNotesPageBoxMovesNoLine()
    {
        const int flash = QApplication::cursorFlashTime();
        QApplication::setCursorFlashTime(0);   // (a caret that blinks is not in every picture)
        for (double zoom : {1.0, 0.6, 0.8}) {
            DeckWindow w;
            NotesPane *box = nullptr;
            notesPageWith(w, &box, [&](QTextCursor &c) {
                c.insertText(QStringLiteral("An opening paragraph that is long enough to wrap onto a second line of the notes, and then a third one, as a talk's reminders do."), QTextCharFormat());
                for (int i = 0; i < 5; ++i) {
                    c.insertBlock();
                    c.insertText(QStringLiteral("Reminder %1").arg(i), QTextCharFormat());
                }
            });
            w.resize(1500, 1250);
            NotesPageView *v = w.notesPageView();
            v->setZoom(zoom);
            QTRY_VERIFY(v->viewport()->height() > 1000);
            QTRY_COMPARE(box->displayScale(), v->zoom() * v->notesFit());
            const QString tag = QStringLiteral("zoom %1").arg(zoom);
            const QRect place = v->notesRect().toRect();
            const QVector<InkLine> before = inkLines(v->viewport()->grab().toImage().copy(place), 0);
            QVERIFY2(before.size() >= 7, qPrintable(tag + QStringLiteral(": %1 lines").arg(before.size())));
            const QPoint at(before[3].left + (before[3].right - before[3].left) / 3, (before[3].top + before[3].bottom) / 2);
            QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, at);
            QTRY_VERIFY(v->boxIsEditing());
            QVERIFY2(box->isGhost() && v->pageDrawsNotes(), qPrintable(tag + QStringLiteral(": the page draws the words while they are edited")));
            QImage shot = v->viewport()->grab().toImage();
            const QRectF caret = v->caretRectInView();
            QVERIFY2(!caret.isEmpty(), qPrintable(tag + QStringLiteral(": no caret")));
            QCOMPARE(box->textCursor().blockNumber(), 2);   // (the first paragraph wraps onto two lines: the fourth line is the third paragraph)
            QVERIFY(place.contains(caret.toRect()));
            {
                QPainter wipe(&shot);   // (the caret is not a line of words)
                wipe.fillRect(caret.adjusted(-2, -2, 2, 2), Qt::white);
            }
            const QVector<InkLine> after = inkLines(shot.copy(place), 0);
            QCOMPARE(after.size(), before.size());
            for (int i = 0; i < before.size(); ++i)
                QVERIFY2(qAbs(after[i].top - before[i].top) <= 1 && qAbs(after[i].bottom - before[i].bottom) <= 1 && qAbs(after[i].left - before[i].left) <= 1,
                         qPrintable(tag + QStringLiteral(": line %1 was at %2 and is at %3").arg(i).arg(before[i].top).arg(after[i].top)));
            // the box draws no background of its own over the page's white
            QCOMPARE(shot.pixelColor(place.right() - 3, place.bottom() - 3).name(), QStringLiteral("#ffffff"));
            // typing: the page draws the new words where the printed page has them
            QTest::keyClicks(box, QStringLiteral("ZZ"));
            QTRY_COMPARE(box->document()->toPlainText().count(QLatin1Char('Z')), 2);
            const QVector<InkLine> typed = inkLines(v->viewport()->grab().toImage().copy(place), 0), printed = inkLines(printedNotes(v, w.editor()), 0);
            QVERIFY2(typed.size() >= printed.size() - 1, qPrintable(tag));
            for (int i = 0; i < printed.size() && i < typed.size(); ++i) {
                if (i == 3) continue;   // (the caret's line: its caret is one more mark)
                QVERIFY2(qAbs(typed[i].top - printed[i].top) <= 1, qPrintable(tag + QStringLiteral(": after typing, line %1 is at %2 and prints at %3").arg(i).arg(typed[i].top).arg(printed[i].top)));
            }
            // a drag selects by the printed words: from the third line's start to the fourth's middle, the page shades them
            QTest::mousePress(box->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(before[2].left + 2, (before[2].top + before[2].bottom) / 2));
            QTest::mouseMove(box->viewport(), QPoint(before[4].left + 40, (before[4].top + before[4].bottom) / 2));
            QTest::mouseRelease(box->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(before[4].left + 40, (before[4].top + before[4].bottom) / 2));
            QVERIFY2(box->textCursor().hasSelection() && box->textCursor().selectionStart() <= box->document()->findBlockByNumber(1).position() + 1, qPrintable(tag + QStringLiteral(": no selection")));
            QCOMPARE(box->textCursor().blockNumber(), 3);
        }
        QApplication::setCursorFlashTime(flash);
    }

    // The Notes Page is a white page in both window themes, and the words on it are in the page's ink while they are edited, at every size a note is shrunk to (a click to edit turned a
    // shrunk note's words pale gray in the dark theme, almost gone on the white page): the page looks the same in the two themes, at rest and while a note is edited.
    void theNotesPageWordsKeepThePagesInkWhileTheyAreEditedInBothThemes()
    {
        const int flash = QApplication::cursorFlashTime();
        QApplication::setCursorFlashTime(0);
        const auto restore = qScopeGuard([flash] {
            QApplication::setCursorFlashTime(flash);
            jp::applyUiTheme(1);
        });
        // (how much dark ink a place has: each pixel counts by how far below white it is; the sum, and the darkest pixel)
        auto inkOf = [](const QImage &img, const QRect &r, int *darkest) {
            qint64 sum = 0;
            *darkest = 255;
            for (int y = std::max(0, r.top()); y <= r.bottom() && y < img.height(); ++y)
                for (int x = std::max(0, r.left()); x <= r.right() && x < img.width(); ++x) {
                    const int luma = qGray(img.pixel(x, y));
                    sum += 255 - luma;
                    *darkest = std::min(*darkest, luma);
                }
            return sum;
        };
        for (int paragraphs : {3, 20, 45, 70}) {
            qint64 ink[2][2] = {};   // [theme][rest, edited]
            int darkest[2][2] = {};
            QString tag;
            for (int theme : {1, 2}) {
                jp::applyUiTheme(theme);
                DeckWindow w;
                NotesPane *box = nullptr;
                notesPageWith(w, &box, [&](QTextCursor &c) { paragraphsNote(c, paragraphs); });
                NotesPageView *v = w.notesPageView();
                v->setZoom(v->fitZoom());
                QTRY_COMPARE(box->displayScale(), v->zoom() * v->notesFit());
                w.notesPane()->reload();
                for (int i = 0; i < 6; ++i) QCoreApplication::processEvents();
                tag = QStringLiteral("%1 paragraphs (fit %2)").arg(paragraphs).arg(v->notesFit());
                const QRect place = v->notesRect().toRect().adjusted(2, 2, -2, -2);
                ink[theme - 1][0] = inkOf(v->viewport()->grab().toImage(), place, &darkest[theme - 1][0]);
                QVERIFY2(ink[theme - 1][0] > 2000, qPrintable(tag + QStringLiteral(": the page shows the words at rest")));
                rn9Shot(v->viewport(), QStringLiteral("item3-%1-%2-rest").arg(theme).arg(paragraphs));
                // A real click on the first words puts the caret there and starts the editing.
                QTextCursor c0(box->document());
                c0.setPosition(0);
                QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(box->cursorRect(c0).x() + 2, box->cursorRect(c0).center().y()));
                QTRY_VERIFY(v->boxIsEditing());
                for (int i = 0; i < 6; ++i) QCoreApplication::processEvents();
                rn9Shot(v->viewport(), QStringLiteral("item3-%1-%2-edit").arg(theme).arg(paragraphs));
                ink[theme - 1][1] = inkOf(v->viewport()->grab().toImage(), place, &darkest[theme - 1][1]);
                QVERIFY2(ink[theme - 1][1] > 2000, qPrintable(tag + QStringLiteral(": the words are drawn while edited")));
            }
            for (int phase : {0, 1}) {
                const QString what = phase ? QStringLiteral("while edited") : QStringLiteral("at rest");
                QVERIFY2(ink[1][phase] * 10 >= ink[0][phase] * 9, qPrintable(tag + QStringLiteral(": ink %1 in the dark theme, %2 in the light, %3").arg(ink[1][phase]).arg(ink[0][phase]).arg(what)));
                QVERIFY2(darkest[1][phase] <= darkest[0][phase] + 30, qPrintable(tag + QStringLiteral(": darkest pixel %1 in the dark theme, %2 in the light, %3").arg(darkest[1][phase]).arg(darkest[0][phase]).arg(what)));
            }
        }
    }

    // Tab at the start of a list item moves it a level in, Shift+Tab moves it back out (one step each, the one undo history), and Tab anywhere else in the item types a tab, in the notes under the
    // slide: the keys are real key presses, and the level is read from the item's list and shown in a picture.
    void tabAtTheStartOfAListItemInTheNotesChangesItsLevel()
    {
        DeckWindow w;
        NotesPane *pane = notesWithMixedLists(w);
        Editor *ed = w.editor();
        auto levelOf = [&](int number) {
            const QTextBlock b = notesStory(ed)->findBlockByNumber(number);
            return b.textList() ? b.textList()->format().intProperty(tp::ListLevel) : -1;
        };
        auto textOf = [&](int number) { return notesStory(ed)->findBlockByNumber(number).text(); };
        auto clickIn = [&](int number, int chars) {   // (a real click inside the item's words, `chars` letters in)
            const QTextBlock b = pane->document()->findBlockByNumber(number);
            QTextCursor c(pane->document());
            c.setPosition(b.position() + chars);
            const QRect r = pane->cursorRect(c);
            QTextCursor c2(pane->document());
            c2.setPosition(b.position() + chars + 1);
            const QRect r2 = pane->cursorRect(c2);
            QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.x() + std::max(1, (r2.x() - r.x()) / 3), r.center().y()));
        };
        QCOMPARE(levelOf(1), 0);
        const int steps = ed->undoStack()->count();
        rn9Shot(pane, QStringLiteral("item7-0before"));
        clickIn(1, 0);
        QCOMPARE(pane->textCursor().position() - pane->document()->findBlockByNumber(1).position(), 0);
        QTest::keyClick(pane, Qt::Key_Tab);
        QTRY_COMPARE(levelOf(1), 1);
        QCOMPARE(textOf(1), QStringLiteral("first point"));   // (no tab character typed)
        QCOMPARE(ed->undoStack()->count(), steps + 1);
        rn9Shot(pane, QStringLiteral("item7-1tab"));
        clickIn(1, 0);
        QTest::keyClick(pane, Qt::Key_Backtab, Qt::ShiftModifier);
        QTRY_COMPARE(levelOf(1), 0);
        QCOMPARE(textOf(1), QStringLiteral("first point"));
        QCOMPARE(ed->undoStack()->count(), steps + 2);
        // A Tab inside the item's words types a tab there.
        clickIn(1, 3);
        QTest::keyClick(pane, Qt::Key_Tab);
        QTRY_COMPARE(textOf(1), QStringLiteral("fir\tst point"));
        QCOMPARE(levelOf(1), 0);
        // And the same keys in a plain paragraph type a tab (the level of a paragraph that is no item is not changed).
        clickIn(0, 0);
        QTest::keyClick(pane, Qt::Key_Tab);
        QTRY_COMPARE(textOf(0), QStringLiteral("\tPlan for the talk"));
        QCOMPARE(levelOf(0), -1);
    }

    // The numbers a person reads beside the notes' items (the markers the pane draws, as numbers).
    static QList<int> numbersShown(NotesPane *pane)
    {
        QList<int> out;
        for (const ListMarkers::Marker &m : pane->listMarkers()->visibleMarkers()) out << QRegularExpression(QStringLiteral("\\d+")).match(m.text).captured().toInt();
        return out;
    }
    // A note of numbered items as a person makes it: the words are put in, all selected with the keys, and the Numbering command is run on them.
    static void numberedNoteIs(DeckWindow &w, NotesPane *pane, const QString &words)
    {
        notesStory(w.editor())->setPlainText(words);
        pane->reload();
        QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 0));
        const QKeyCombination selectAll = QKeySequence(QKeySequence::SelectAll)[0];
        QTest::keyClick(pane, selectAll.key(), selectAll.keyboardModifiers());
        run(w, QStringLiteral("para.numbers"));
    }

    // A numbered list pasted into the notes keeps its boundaries and its numbers through Save and Open, in both formats the program writes: what the pane shows is what the file gives
    // back. A list that begins after an empty paragraph restarts at 1; items pasted straight after an item go on from it (a file has no place to say where one list ends and another
    // begins when nothing is between them).
    void aPastedNumberedListKeepsItsNumbersThroughSaveAndOpen_data()
    {
        QTest::addColumn<int>("scenario");
        QTest::addColumn<QString>("ending");
        for (const QString &ending : {QStringLiteral("pptx"), QStringLiteral("odp")}) {
            QTest::addRow("after the list ended, %s", qPrintable(ending)) << 0 << ending;
            QTest::addRow("at the end of the last item, %s", qPrintable(ending)) << 1 << ending;
            QTest::addRow("into a paragraph above an item, %s", qPrintable(ending)) << 2 << ending;
        }
    }
    void aPastedNumberedListKeepsItsNumbersThroughSaveAndOpen()
    {
        QFETCH(int, scenario);
        QFETCH(QString, ending);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        pane->setMinimumHeight(520);   // (every item in view)
        w.resize(900, 1100);
        const QKeyCombination copy = QKeySequence(QKeySequence::Copy)[0], paste = QKeySequence(QKeySequence::Paste)[0];
        const QKeyCombination end = QKeySequence(QKeySequence::MoveToEndOfDocument)[0], start = QKeySequence(QKeySequence::MoveToStartOfDocument)[0];
        // The list that is copied: b1, b2, b3.
        numberedNoteIs(w, pane, QStringLiteral("b1\nb2\nb3"));
        QCOMPARE(numbersShown(pane), (QList<int>{1, 2, 3}));
        QTest::keyClick(pane, copy.key(), copy.keyboardModifiers());
        QList<int> expected;
        if (scenario == 0) {
            numberedNoteIs(w, pane, QStringLiteral("a1\na2"));
            QTest::keyClick(pane, end.key(), end.keyboardModifiers());
            QTest::keyClick(pane, Qt::Key_Return);
            QTest::keyClick(pane, Qt::Key_Return);
            expected = {1, 2, 1, 2, 3};
        } else if (scenario == 1) {
            numberedNoteIs(w, pane, QStringLiteral("a1\na2"));
            QTest::keyClick(pane, end.key(), end.keyboardModifiers());
            expected = {1, 2, 3, 4};
        } else {
            // (a plain paragraph above two numbered items: the pasted items run into the numbered ones below them)
            notesStory(w.editor())->setPlainText(QStringLiteral("plain\nz1\nz2"));
            pane->reload();
            QTest::mouseClick(pane->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(pane, 0));
            QTest::keyClick(pane, Qt::Key_Down);
            QTest::keyClick(pane, end.key(), end.keyboardModifiers() | Qt::ShiftModifier);
            run(w, QStringLiteral("para.numbers"));
            QCOMPARE(numbersShown(pane), (QList<int>{1, 2}));
            QTest::keyClick(pane, start.key(), start.keyboardModifiers());
            expected = {1, 2, 3, 4, 5};
        }
        QTest::keyClick(pane, paste.key(), paste.keyboardModifiers());
        QTRY_COMPARE(numbersShown(pane), expected);
        const QString path = dir.filePath(QStringLiteral("talk.") + ending);
        QVERIFY(w.saveTo(path));
        DeckWindow back;
        back.setNotifier([](const QString &, const QString &) {});
        QVERIFY(back.openFile(path));
        back.notesPane()->setMinimumHeight(520);
        back.resize(900, 1100);
        back.show();
        back.editor()->setCurrentPage(0);
        back.notesPane()->reload();
        QTRY_COMPARE(numbersShown(back.notesPane()), expected);
        // The words are the same too.
        QCOMPARE(notesStory(back.editor())->toPlainText(), notesStory(w.editor())->toPlainText());
    }

    // A body of a slide that is a list with an empty paragraph under it (a person pressed Enter after the last item) is written as it always was: the empty paragraph takes the layout's
    // bullet and says nothing of its own. Only the notes say where a list ends. Saved and opened through the window. The empty paragraph is where the numbering ends, as in the
    // reference program: the items after one are a list of their own.
    void anEmptyParagraphUnderASlidesListIsWrittenWithNoBulletMark()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.newSlide();
        w.editor()->setCurrentPage(0);
        TextItem *body = nullptr;
        for (const auto &it : w.editor()->doc()->pages[0]->items)
            if (it->type() == ItemType::Text && !body && deck::placeholderType(*it) != QLatin1String("title") && deck::placeholderType(*it) != QLatin1String("ctrTitle")) body = static_cast<TextItem *>(it.get());
        QVERIFY(body);
        QTextDocument *story = w.editor()->doc()->storyDoc(body->storyId);
        QVERIFY(story);
        story->clear();
        QTextCursor c(story);
        QTextListFormat numbered;
        numbered.setStyle(QTextListFormat::ListDecimal);
        c.insertText(QStringLiteral("one"));
        c.createList(numbered);
        c.insertBlock();
        c.insertText(QStringLiteral("two"));
        c.insertBlock();   // the empty paragraph
        QTextBlockFormat plain;
        c.setBlockFormat(plain);
        c.insertBlock();
        c.insertText(QStringLiteral("three"));
        c.createList(numbered);
        c.insertBlock();
        c.insertText(QStringLiteral("four"));
        c.insertBlock();   // the empty last paragraph, under a list
        c.setBlockFormat(plain);
        QCOMPARE(story->blockCount(), 6);
        QVERIFY(story->findBlockByNumber(1).textList() && !story->findBlockByNumber(2).textList() && !story->findBlockByNumber(5).textList());
        const QString path = dir.filePath(QStringLiteral("talk.pptx"));
        QVERIFY(w.saveTo(path));
        deckhelp::Exported e;
        QString why;
        QVERIFY2(deckhelp::unpack(fileBytes(path), &e, &why), qPrintable(why));
        const QString slide = deckhelp::part(e, QStringLiteral("/ppt/slides/slide1.xml"));
        QVERIFY(slide.contains(QStringLiteral("four")));
        QVERIFY(!slide.contains(QStringLiteral("a:buNone")));
        DeckWindow back;
        back.setNotifier([](const QString &, const QString &) {});
        QVERIFY(back.openFile(path));
        const Page &page = *back.editor()->doc()->pages[0];
        const QTextDocument *read = nullptr;
        for (const auto &it : page.items)
            if (it->type() == ItemType::Text) {
                const QTextDocument *d = back.editor()->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId);
                if (d && d->toPlainText().contains(QStringLiteral("four"))) read = d;
            }
        QVERIFY(read);
        QCOMPARE(read->blockCount(), 6);
        QVERIFY(read->findBlockByNumber(0).textList() && read->findBlockByNumber(1).textList() == read->findBlockByNumber(0).textList());
        QVERIFY(read->findBlockByNumber(3).textList() && read->findBlockByNumber(3).textList() != read->findBlockByNumber(0).textList());
    }

    // A long list pasted right after an item is joined to the item's list only up to a counted number of items: the join moves them one at a time, which is slow in a very long list
    // (10,000 items took 12 seconds), so a longer list stays as it was pasted, apart from the one before it.
    void aVeryLongPastedListIsNotJoinedToTheListBeforeIt()
    {
        DeckWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        NotesPane *pane = notesWith(w, QStringLiteral("x"));
        pane->setMinimumHeight(520);
        w.resize(900, 1100);
        const QKeyCombination copy = QKeySequence(QKeySequence::Copy)[0], paste = QKeySequence(QKeySequence::Paste)[0];
        const QKeyCombination end = QKeySequence(QKeySequence::MoveToEndOfDocument)[0];
        const int pasted = Editor::kMaxJoinedItems + 50;
        QStringList words;
        for (int i = 0; i < pasted; ++i) words << QStringLiteral("b%1").arg(i);
        numberedNoteIs(w, pane, words.join('\n'));
        QTest::keyClick(pane, copy.key(), copy.keyboardModifiers());
        numberedNoteIs(w, pane, QStringLiteral("a1\na2"));
        QTest::keyClick(pane, end.key(), end.keyboardModifiers());
        QTest::keyClick(pane, paste.key(), paste.keyboardModifiers());
        QTextDocument *story = notesStory(w.editor());
        QTRY_COMPARE(story->blockCount(), pasted + 1);
        QSet<QTextList *> lists;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
            if (b.textList()) lists.insert(b.textList());
        QCOMPARE(lists.size(), 2);
        QCOMPARE(story->begin().textList()->count(), 2);
        QCOMPARE(story->lastBlock().textList()->count(), pasted - 1);
    }

    // Pictures of the notes views in both window themes (JP_SHOT_DIR names the folder): the pane, the Notes Page as the page shows it and as the box shows it while edited, with a short note,
    // a long note, and a note with a link and a list.
    void picturesOfTheNotesViewsInBothThemes()
    {
        if (qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) QSKIP("JP_SHOT_DIR names the folder for the pictures");
        const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
        for (int theme : {1, 2})
            for (int kind : {0, 1, 2}) {   // short with a link and a list, long (41), cut (250)
                jp::applyUiTheme(theme);
                const QString tag = QStringLiteral("%1-%2").arg(theme == 1 ? "light" : "dark", QString::number(kind));
                DeckWindow w;
                NotesPane *box = nullptr;
                notesPageWith(w, &box, [&](QTextCursor &c) {
                    if (kind == 0) {
                        QTextCharFormat link;
                        link.setAnchor(true);
                        link.setAnchorHref(QStringLiteral("https://example.com/"));
                        c.insertText(QStringLiteral("Open with "), QTextCharFormat());
                        c.insertText(QStringLiteral("the linked words"), link);
                        c.insertBlock();
                        c.insertText(QStringLiteral("then the plan"), QTextCharFormat());
                    } else {
                        paragraphsNote(c, kind == 1 ? 41 : 250);
                    }
                });
                if (kind == 0) {
                    fillMixedListNote(notesStory(w.editor()));
                    QTextCursor c(notesStory(w.editor()));
                    c.movePosition(QTextCursor::End);
                    c.insertBlock();
                    QTextCharFormat link;
                    link.setAnchor(true);
                    link.setAnchorHref(QStringLiteral("https://example.com/"));
                    c.insertText(QStringLiteral("a link"), link);
                }
                NotesPageView *v = w.notesPageView();
                v->setZoom(v->fitZoom());
                QTRY_COMPARE(box->displayScale(), v->zoom() * v->notesFit());
                w.notesPane()->reload();
                for (int i = 0; i < 6; ++i) QCoreApplication::processEvents();
                v->viewport()->grab().save(dir + QStringLiteral("/page-idle-") + tag + QStringLiteral(".png"));
                printedNotes(v, w.editor()).save(dir + QStringLiteral("/page-printed-") + tag + QStringLiteral(".png"));
                box->takeTarget();
                for (int i = 0; i < 6; ++i) QCoreApplication::processEvents();
                v->viewport()->grab().save(dir + QStringLiteral("/page-editing-") + tag + QStringLiteral(".png"));
                // the notes pane under the slide, in the normal view (the same window, the same note)
                w.act(QStringLiteral("view.normal"))->trigger();
                QTRY_VERIFY(w.notesPane()->isVisible());
                w.notesPane()->reload();
                for (int i = 0; i < 6; ++i) QCoreApplication::processEvents();
                QVERIFY2(w.notesPane()->grab().save(dir + QStringLiteral("/pane-") + tag + QStringLiteral(".png")), "the pane's picture");
            }
        jp::applyUiTheme(1);
    }

    // A note longer than its place does what the printed page does (it is set a step smaller to fit, as the slides' text is; the page is never given another page): the box shows the
    // words in the same step, all of them. The fit is asked for once typing pauses, not for each key.
    void aLongNoteIsShownAsSmallAsThePrintedPageSetsIt()
    {
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &c) {
            for (int i = 0; i < 70; ++i) {
                if (i) c.insertBlock();
                c.insertText(QStringLiteral("Line %1 of a note that is long").arg(i));
            }
        });
        NotesPageView *v = w.notesPageView();
        Editor *ed = w.editor();
        QTRY_VERIFY2(v->notesFit() < 1.0, "the printed page shrinks this note");
        QCOMPARE(box->displayScale(), v->zoom() * v->notesFit());
        QTRY_VERIFY2(box->document()->size().height() <= box->height() + 2, qPrintable(QString::number(box->document()->size().height()) + QStringLiteral(" in ") + QString::number(box->height())));
        QVERIFY(box->takeTarget());   // (the box draws the words once it is the person's to edit)
        QTRY_VERIFY(!box->isGhost());
        const QVector<InkLine> shown = inkLines(box->grab().toImage()), printed = inkLines(printedNotes(v, ed));
        // (the lines are too close to tell apart at this size: the shown and the printed notes end at the same place, near the foot of the place, and neither has gone past it)
        // (what is shown is the printed page's size step; the lines' own spacing is the text view's, so the two are not compared line by line here)
        QVERIFY(!shown.isEmpty() && !printed.isEmpty());
        QVERIFY2(shown.last().bottom < box->height(), qPrintable(QString::number(shown.last().bottom)));
        deck::OutputOptions o;
        o.layout = deck::PrintLayout::NotesPages;
        o.hiddenSlides = true;
        o.slides = {0};
        QCOMPARE(deck::outputPageCount(*ed->doc(), o), 1);   // (no pagination: a long note is still one page)
        // A note too long for even the smallest step is clipped on the page and in the box, which scrolls to the caret as it always has.
        QTextCursor c(notesStory(ed));
        c.movePosition(QTextCursor::End);
        for (int i = 0; i < 400; ++i) {
            c.insertBlock();
            c.insertText(QStringLiteral("More %1").arg(i));
        }
        v->reload();
        v->commit();
        QTRY_COMPARE(v->notesFit(), 0.25);
        QCOMPARE(deck::outputPageCount(*ed->doc(), o), 1);
    }

    // The fit is not worked out for each key: a run of keys in a long note makes only the layouts of the pauses, however many keys there are.
    void theFitOfALongNoteIsNotMadeForEachKey()
    {
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &c) {
            for (int i = 0; i < 600; ++i) {
                if (i) c.insertBlock();
                c.insertText(QStringLiteral("Line %1 of a long note").arg(i));
            }
        });
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->notesFit() < 1.0);
        QTest::mouseClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
        QVERIFY(w.editor()->editingStoryOnly());
        for (int i = 0; i < 4; ++i) QCoreApplication::processEvents();
        const int runs = NotesPageView::fitRuns();
        const qint64 layouts = LayoutCache::layoutsMadeForTest();
        for (int i = 0; i < 40; ++i) QTest::keyClick(box, Qt::Key_X);
        QVERIFY2(NotesPageView::fitRuns() - runs <= 3, qPrintable(QString::number(NotesPageView::fitRuns() - runs)));   // (40 keys: a pause or two, never one for each)
        QVERIFY2(LayoutCache::layoutsMadeForTest() - layouts <= 6, qPrintable(QString::number(LayoutCache::layoutsMadeForTest() - layouts)));
        QTRY_VERIFY(NotesPageView::fitRuns() > runs);   // (and it is asked for once typing has paused)
    }

    // Only the shown view of a story holds its document, in every view and when the slide changes: Normal, Notes Page, Slide Sorter, Outline, and back.
    void onlyTheShownViewOfTheNotesHoldsTheirDocument()
    {
        DeckWindow w;
        NotesPane *pane = notesWith(w, QStringLiteral("first slide notes"));
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        NotesPane *box = w.notesPageView()->notesBox();
        auto holders = [&](const QTextDocument *story) { return int(pane->document() == story) + int(box->document() == story); };
        const QTextDocument *first = notesStory(ed);
        QTRY_COMPARE(holders(first), 1);
        QVERIFY(pane->document() == first);
        w.act(QStringLiteral("view.notesPage"))->trigger();
        QTRY_VERIFY(box->isVisible());
        QTRY_COMPARE(holders(first), 1);
        QVERIFY(box->document() == first);
        // A slide change in Notes Page view: the box has the other slide's story (if it has one), and the first story is held by no view.
        QTest::keyClick(w.notesPageView(), Qt::Key_PageDown);
        QCOMPARE(ed->currentPage(), 1);
        QTRY_COMPARE(holders(first), 0);
        QTest::keyClick(w.notesPageView(), Qt::Key_PageUp);
        QTRY_COMPARE(holders(first), 1);
        for (const char *id : {"view.sorter", "view.outline", "view.normal", "view.notesPage", "view.normal"}) {
            w.act(QString::fromLatin1(id))->trigger();
            QTRY_VERIFY2(holders(first) <= 1, id);
            QCoreApplication::processEvents();
            QVERIFY2(holders(first) <= 1, id);
            if (pane->isVisible()) QTRY_VERIFY2(pane->document() == first, id);
            if (box->isVisible()) QTRY_VERIFY2(box->document() == first, id);
            if (!pane->isVisible()) QVERIFY2(pane->document() != first, id);
            if (!box->isVisible()) QVERIFY2(box->document() != first, id);
        }
    }

    // The sequence that crashed on main for the slide's text: caret in the notes box on the Notes Page, the presentation becomes read only, a key and then a format command are refused,
    // nothing of the text edit is left.
    void aReadOnlyPresentationRefusesEditsInTheNotesPageBox()
    {
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &c) { c.insertText(QStringLiteral("alpha beta gamma")); });
        Editor *ed = w.editor();
        QTest::mouseDClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(box, 6));
        QVERIFY(ed->editingStoryOnly());
        w.setReadOnly(true);
        QVERIFY(!ed->isEditingText());
        QTest::keyClicks(box, QStringLiteral("zz"));
        ed->typeText(QStringLiteral("zz"));
        ed->toggleBold();
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QTest::keyClick(box, Qt::Key_B, Qt::ControlModifier);
        QCOMPARE(notesStory(ed)->toPlainText(), QStringLiteral("alpha beta gamma"));
        QVERIFY(!ed->isEditingText());
        w.setReadOnly(false);
    }

    // A refused edit of a presentation open for reading only says so, in the status bar line the other views use, in the notes under the slide and in the box on the Notes Page; keys that move
    // the caret, and Esc, say nothing.
    void aReadOnlyPresentationSaysSoWhenTheNotesRefuseAnEdit()
    {
        DeckWindow w;
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &c) { c.insertText(QStringLiteral("alpha beta gamma")); });
        const QString said = QCoreApplication::translate("AppWindow", "This file is open for reading only. Use Save a Copy, or Save As, to make a copy you can change.");
        w.setReadOnly(true);
        w.statusBar()->clearMessage();
        QTest::keyClick(box, Qt::Key_Right);
        QTest::keyClick(box, Qt::Key_Escape);
        QCOMPARE(w.statusBar()->currentMessage(), QString());
        QTest::keyClicks(box, QStringLiteral("z"));
        QCOMPARE(w.statusBar()->currentMessage(), said);   // (the box on the Notes Page)
        w.act(QStringLiteral("view.normal"))->trigger();
        NotesPane *pane = w.notesPane();
        QTRY_VERIFY(pane->isVisible());
        pane->reload();
        w.statusBar()->clearMessage();
        QTest::keyClick(pane, Qt::Key_Right);
        QCOMPARE(w.statusBar()->currentMessage(), QString());
        QTest::keyClick(pane, Qt::Key_Backspace);
        QCOMPARE(w.statusBar()->currentMessage(), said);   // (the pane under the slide)
        w.statusBar()->clearMessage();
        QTest::keyClick(pane, Qt::Key_B, Qt::ControlModifier);
        QCOMPARE(w.statusBar()->currentMessage(), said);
        QCOMPARE(notesStory(w.editor())->toPlainText(), QStringLiteral("alpha beta gamma"));
        w.setReadOnly(false);
    }

    // A slide object selected on the slide never gets a notes command, in the box on the Notes Page either: the words selected there are formatted, the slide is as it was.
    void aSlideObjectNeverReceivesACommandFromTheNotesPageBox()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.newSlide();
        ed->setCurrentPage(0);
        auto text = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 100), QStringLiteral("slide words")));
        ed->addItem(text);
        ed->select(text->id);
        auto slide = [&] {
            QByteArray out;
            for (const ItemPtr &it : ed->doc()->pages[0]->items) {
                out += QJsonDocument(it->toJson()).toJson(QJsonDocument::Compact);
                if (it->type() == ItemType::Text) out += marked(ed->doc()->storyDoc(static_cast<TextItem *>(it.get())->storyId)).toUtf8();
            }
            return out;
        };
        const QByteArray before = slide();
        NotesPane *box = nullptr;
        notesPageWith(w, &box, [](QTextCursor &c) { c.insertText(QStringLiteral("alpha beta gamma")); });
        ed->select(text->id);
        QTest::mouseDClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(box, 6));
        QCOMPARE(box->textCursor().selectedText(), QStringLiteral("beta"));
        run(w, QStringLiteral("fmt.bold"));
        QCOMPARE(marked(notesStory(ed)), QStringLiteral("alpha [B]beta[/B] gamma"));
        run(w, QStringLiteral("fmt.italic"));
        run(w, QStringLiteral("para.bullets"));
        QVERIFY(notesStory(ed)->firstBlock().textList());
        QCOMPARE(slide(), before);
    }

    // The window going away with the caret in the Notes Page box: nothing is left behind (the box, its document, the editor's edit).
    void aWindowGoingWithTheCaretInTheNotesPageBoxLeavesNothing()
    {
        auto *w = new DeckWindow;
        QPointer<NotesPane> box;
        {
            NotesPane *got = nullptr;
            notesPageWith(*w, &got, [](QTextCursor &c) { c.insertText(QStringLiteral("alpha beta gamma")); });
            box = got;
            QTest::mouseDClick(box->viewport(), Qt::LeftButton, Qt::NoModifier, inNotes(box, 6));
            QVERIFY(w->editor()->editingStoryOnly());
            box->setFocus();
            QTest::keyClicks(box, QStringLiteral("zz"));
        }
        const int steps = w->editor()->undoStack()->count();
        Q_UNUSED(steps);
        delete w;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(box.isNull());
    }

    // ---- Notes Page, Notes Master, and Handout Master views (November 15, 2026)

    // Page Down and Page Up on the slide go to the next and the previous slide (as in the thumbnails), not scrolling the slide; in text they are the caret's.
    void pageKeysOnTheSlideChangeTheSlide()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.newSlide();
        w.newSlide();
        Editor *ed = w.editor();
        QVERIFY(ed->doc()->pages.size() >= 3);
        ed->setCurrentPage(0);
        w.canvas()->setFocus();
        QTest::keyClick(w.canvas(), Qt::Key_PageDown);
        QCOMPARE(ed->currentPage(), 1);
        QTest::keyClick(w.canvas(), Qt::Key_PageDown);
        QCOMPARE(ed->currentPage(), 2);
        QTest::keyClick(w.canvas(), Qt::Key_PageUp);
        QCOMPARE(ed->currentPage(), 1);
        // In text, Page Down is the caret's: the slide stays.
        ed->setCurrentPage(0);
        auto box = ed->newTextBox(QRectF(100, 400, 300, 60), QStringLiteral("Box"));
        ed->addItem(box);
        ed->beginTextEdit(box->id);
        QTest::keyClick(w.canvas(), Qt::Key_PageDown);
        QCOMPARE(ed->currentPage(), 0);
        ed->endTextEdit();
    }

    // The Notes Page view shows the slide's page: the slide above, its notes below, typed in place as one step that undoes; PageDown goes on, and the zoom controls zoom it.
    void theNotesPageViewShowsTheSlideAboveItsNotes()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.newSlide();
        Document *d = w.editor()->doc();
        QVERIFY(d->pages.size() >= 2);
        w.editor()->setCurrentPage(0);
        QVERIFY(w.act("view.notesPage"));
        w.act("view.notesPage")->trigger();
        QCOMPARE(w.view(), DeckWindow::View::NotesPage);
        NotesPageView *v = w.notesPageView();
        QVERIFY(v);
        QTRY_VERIFY(v->isVisible() && v->notesBox()->isVisible());
        QTRY_VERIFY(v->viewport()->width() > 300);
        // The page fits in the view, the slide above the notes, both on the page.
        const QRectF page = v->pageRect(), slide = v->slideImageRect(), notes = v->notesRect();
        QVERIFY(page.width() > 100 && page.height() > page.width());
        QVERIFY(page.adjusted(-1, -1, 1, 1).contains(slide) && page.adjusted(-1, -1, 1, 1).contains(notes));
        QVERIFY2(slide.bottom() <= notes.top(), "the notes are under the slide");
        QVERIFY(qAbs(slide.width() / slide.height() - d->pageSize().width() / d->pageSize().height()) < 0.01);
        QCOMPARE(v->notesBox()->geometry(), notes.toRect());
        // The notes are typed on the page: one undo step.
        v->notesBox()->setFocus();
        QTest::keyClicks(v->notesBox(), QStringLiteral("Typed on the page"));
        v->commit();
        QCOMPARE(deck::notesText(*d, *d->pages[0]), QStringLiteral("Typed on the page"));
        w.editor()->undo();
        QVERIFY(deck::notesText(*d, *d->pages[0]).isEmpty());
        QTest::keyClicks(v->notesBox(), QStringLiteral("Typed on the page"));
        v->commit();
        // PageDown goes to the next slide, which shows its own (no) notes.
        QTest::keyClick(v, Qt::Key_PageDown);
        QCOMPARE(w.editor()->currentPage(), 1);
        QVERIFY(v->notesBox()->toPlainText().isEmpty());
        QTest::keyClick(v, Qt::Key_PageUp);
        QCOMPARE(v->notesBox()->toPlainText(), QStringLiteral("Typed on the page"));
        // The zoom controls zoom the page.
        const double before = v->zoom();
        w.act("zoom.in")->trigger();
        QVERIFY2(v->zoom() > before, "zoom in");
        QVERIFY(v->pageRect().width() > page.width() * 1.01);
        w.act("zoom.out")->trigger();
        w.act("zoom.out")->trigger();
        QVERIFY2(v->zoom() < before, "zoom out");
        shotOf(&w, QStringLiteral("deck-notes-page-view"));
        // Back to Normal view: the slide and the notes under it.
        w.act("view.normal")->trigger();
        QCOMPARE(w.view(), DeckWindow::View::Normal);
        QVERIFY(!v->isVisible() && w.canvas()->isVisible());
        QCOMPARE(w.canvas()->zoom() > 0.05, true);
    }

    // The Notes Master view: the places of the notes page are dragged, each change a step that undoes; the header and footer choice, the background, and Reset Layout work on it, and Close
    // Master View returns to the view it was opened from. What it sets is in the printed page.
    void theNotesMasterViewEditsThePlacesOfTheNotesPage()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act("view.notesMaster")->trigger();
        QCOMPARE(w.view(), DeckWindow::View::NotesMaster);
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        QVERIFY(!v->notesBox()->isVisible());
        Document *d = w.editor()->doc();
        QVERIFY(!deck::hasNotesMaster(*d));
        // Drag the footer's place up and to the left, by its middle.
        const QRectF was = v->placeRect(deck::NotesPart::Footer);
        const QPoint from = was.center().toPoint(), to = from + QPoint(-20, -120);
        QTest::mousePress(v->viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(v->viewport(), to);
        QTest::mouseRelease(v->viewport(), Qt::LeftButton, Qt::NoModifier, to);
        QVERIFY(deck::hasNotesMaster(*d));
        const QRectF now = v->placeRect(deck::NotesPart::Footer);
        QVERIFY2(qAbs(now.top() - (was.top() - 120)) < 2 && qAbs(now.left() - (was.left() - 20)) < 2 && qAbs(now.width() - was.width()) < 1, "the place moved by the drag, and kept its size");
        // Size the header's place by its lower right corner (a place is selected by a click first).
        const QRectF headerWas = v->placeRect(deck::NotesPart::Header);
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, headerWas.center().toPoint());
        const QPoint corner = QPoint(int(headerWas.right()) - 3, int(headerWas.bottom()) - 3);
        QTest::mousePress(v->viewport(), Qt::LeftButton, Qt::NoModifier, corner);
        QTest::mouseMove(v->viewport(), corner + QPoint(30, 10));
        QTest::mouseRelease(v->viewport(), Qt::LeftButton, Qt::NoModifier, corner + QPoint(30, 10));
        QVERIFY2(qAbs(v->placeRect(deck::NotesPart::Header).width() - (headerWas.width() + 30)) < 2, "the place is sized by its corner");
        // The master is on the printed page: the footer's number moved with its place.
        QVERIFY(deck::notesMasterOf(*d, deck::localePaper()).footer.top() < deck::defaultNotesMaster(deck::localePaper(), d->pageSize()).footer.top());
        // Each is a step that undoes.
        w.editor()->undo();
        w.editor()->undo();
        QVERIFY(!deck::hasNotesMaster(*d));
        // The check boxes of the tab are the notes pages' header and footer choice, and the background is the master's.
        w.act("pagemaster.date")->trigger();
        QVERIFY(deck::printHeaderFooter(*d, deck::PrintedPages::Notes).date);
        v->setBackground(QColor(0xDD, 0xEE, 0xFF));
        QCOMPARE(deck::notesMasterOf(*d, deck::localePaper()).background, QColor(0xDD, 0xEE, 0xFF));
        shotOf(&w, QStringLiteral("deck-notes-master"));
        v->resetLayout();
        QVERIFY(!deck::hasNotesMaster(*d));
        // Close Master View returns to where it was opened from.
        w.act("pagemaster.close")->trigger();
        QCOMPARE(w.view(), DeckWindow::View::Normal);
        QVERIFY(w.canvas()->isVisible());
        // Opened from Notes Page, it returns to Notes Page.
        w.act("view.notesPage")->trigger();
        w.act("view.notesMaster")->trigger();
        w.act("pagemaster.close")->trigger();
        QCOMPARE(w.view(), DeckWindow::View::NotesPage);
    }

    // The Handout Master view: how many slides a page holds and how it lies, the header, date, footer, and number, and the background; each a step that undoes.
    void theHandoutMasterViewEditsTheHandout()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act("view.handoutMaster")->trigger();
        QCOMPARE(w.view(), DeckWindow::View::HandoutMaster);
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        Document *d = w.editor()->doc();
        const QSizeF paper = deck::localePaper();
        QCOMPARE(deck::handoutMasterOf(*d, paper).perPage, 6);
        QVERIFY(w.act("handout.per.6")->isChecked() && w.act("handout.portrait")->isChecked());
        w.act("handout.per.9")->trigger();
        QCOMPARE(deck::handoutMasterOf(*d, paper).perPage, 9);
        QVERIFY(w.act("handout.per.9")->isChecked() && !w.act("handout.per.6")->isChecked());
        w.editor()->undo();
        QCOMPARE(deck::handoutMasterOf(*d, paper).perPage, 6);
        w.act("handout.per.3")->trigger();
        QVERIFY(v->pageRect().height() > v->pageRect().width());
        // Lying across: the page is wider than tall, and the printed handout is too.
        w.act("handout.landscape")->trigger();
        QVERIFY(deck::handoutMasterOf(*d, paper).landscape);
        QTRY_VERIFY(v->pageRect().width() > v->pageRect().height());
        deck::OutputOptions o;
        o.layout = deck::PrintLayout::Handout3;
        QCOMPARE(deck::outputPageSize(*d, o), paper.transposed());
        shotOf(&w, QStringLiteral("deck-handout-master"));
        w.act("handout.portrait")->trigger();
        QTRY_VERIFY(v->pageRect().height() > v->pageRect().width());
        // Drag the slides' area (by its middle: no smaller place is on top there).
        const QRectF area = v->placeRect(deck::HandoutPart::Area);
        const QPoint from = area.center().toPoint(), to = from + QPoint(15, 25);
        QTest::mousePress(v->viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(v->viewport(), to);
        QTest::mouseRelease(v->viewport(), Qt::LeftButton, Qt::NoModifier, to);
        QVERIFY2(qAbs(v->placeRect(deck::HandoutPart::Area).left() - (area.left() + 15)) < 2, "the slides' area moved");
        // The header choice of the tab is the handouts' (and not the notes pages').
        const bool notesDate = deck::printHeaderFooter(*d, deck::PrintedPages::Notes).date;
        const bool handoutDate = deck::printHeaderFooter(*d, deck::PrintedPages::Handouts).date;
        w.act("pagemaster.date")->trigger();
        QCOMPARE(deck::printHeaderFooter(*d, deck::PrintedPages::Handouts).date, !handoutDate);
        QCOMPARE(deck::printHeaderFooter(*d, deck::PrintedPages::Notes).date, notesDate);
        w.act("pagemaster.close")->trigger();
        QCOMPARE(w.view(), DeckWindow::View::Normal);
    }

    // The labels of the places in the master views fit their boxes (cut short with "..." to the width, in a size the height holds) at the smallest zoom and at a normal one, in the
    // small header, date, footer, and number boxes too.
    void masterLabelsFitTheirBoxes()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const QFont base = w.font();
        for (const char *view : {"view.notesMaster", "view.handoutMaster"}) {
            w.act(view)->trigger();
            NotesPageView *v = w.notesPageView();
            QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
            for (double zoom : {0.1, 0.25, 0.5, 1.0}) {
                v->setZoom(zoom);
                const double scale = v->zoom() * v->logicalDpiX() / 72.0;
                const QStringList texts{QStringLiteral("Header"), QStringLiteral("Date"), QStringLiteral("Footer"), QStringLiteral("Page Number"), QStringLiteral("Slide Image")};
                const QVector<QRectF> boxes = QString::fromLatin1(view) == QLatin1String("view.notesMaster")
                    ? QVector<QRectF>{v->placeRect(deck::NotesPart::Header), v->placeRect(deck::NotesPart::Date), v->placeRect(deck::NotesPart::Footer), v->placeRect(deck::NotesPart::Number), v->placeRect(deck::NotesPart::SlideImage)}
                    : QVector<QRectF>{v->placeRect(deck::HandoutPart::Header), v->placeRect(deck::HandoutPart::Date), v->placeRect(deck::HandoutPart::Footer), v->placeRect(deck::HandoutPart::Number), v->placeRect(deck::HandoutPart::Area)};
                for (int i = 0; i < boxes.size(); ++i) {
                    const QFont f = NotesPageView::labelFont(base, boxes[i], scale);
                    const QString shown = NotesPageView::labelText(texts[i], f, boxes[i]);
                    const QString where = QStringLiteral("%1 zoom %2 box %3").arg(QLatin1String(view)).arg(zoom).arg(i);
                    QVERIFY2(f.pixelSize() <= boxes[i].height(), qPrintable(where));
                    if (shown.isEmpty()) continue;
                    QVERIFY2(QFontMetricsF(f).horizontalAdvance(shown) <= boxes[i].width(), qPrintable(where));
                    QVERIFY2(QFontMetricsF(f).height() <= boxes[i].height() + 3, qPrintable(where + QStringLiteral(" height")));
                }
            }
            // At a normal zoom the words are there, whole, in the big boxes.
            v->setZoom(1.0);
            QCOMPARE(NotesPageView::labelText(QStringLiteral("Slide Image"), NotesPageView::labelFont(base, QRectF(0, 0, 400, 300), 1.33), QRectF(0, 0, 400, 300)), QStringLiteral("Slide Image"));
            QVERIFY(NotesPageView::labelText(QStringLiteral("Slide Image"), NotesPageView::labelFont(base, QRectF(0, 0, 30, 12), 1.33), QRectF(0, 0, 30, 12)).endsWith(QChar(0x2026)));
            w.act("view.normal")->trigger();
        }
        // Screenshots at the smallest and a normal zoom.
        w.act("view.handoutMaster")->trigger();
        QTRY_VERIFY(w.notesPageView()->isVisible());
        w.notesPageView()->setZoom(1.0);
        shotOf(&w, QStringLiteral("deck-handout-master"));
        w.act("view.notesMaster")->trigger();
        w.notesPageView()->setZoom(1.0);
        shotOf(&w, QStringLiteral("deck-notes-master"));
        w.notesPageView()->setZoom(0.1);
        shotOf(&w, QStringLiteral("deck-notes-master-smallest"));
    }

    // A drag reads the layout from the presentation once, not for each move of the mouse; a change is read again.
    void aDragDoesNotReadTheLayoutForEachMove()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.act("view.notesMaster")->trigger();
        NotesPageView *v = w.notesPageView();
        QTRY_VERIFY(v->isVisible() && v->viewport()->width() > 300);
        const QPoint from = v->placeRect(deck::NotesPart::Footer).center().toPoint();
        QTest::mousePress(v->viewport(), Qt::LeftButton, Qt::NoModifier, from);
        const int before = v->layoutReads();
        for (int i = 1; i <= 40; ++i) {
            QTest::mouseMove(v->viewport(), from + QPoint(-(i * 15) / 40, -2 * i));
            v->viewport()->repaint();   // (a paint for each move, as the screen would make: the paint reads the layout too)
        }
        QVERIFY2(v->layoutReads() - before <= 1, qPrintable(QString::number(v->layoutReads() - before)));
        QTest::mouseRelease(v->viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(-15, -80));
        // The change is seen: the footer is where it was dropped.
        QVERIFY(deck::hasNotesMaster(*w.editor()->doc()));
        QVERIFY(qAbs(v->placeRect(deck::NotesPart::Footer).center().x() - (from.x() - 15)) < 2);
        w.editor()->undo();
        QVERIFY(qAbs(v->placeRect(deck::NotesPart::Footer).center().x() - from.x()) < 2);
    }

    // The mini toolbar floats above words selected with the mouse, shows the selection's state at once, and never takes the keyboard.
    void theMiniToolbarFloatsByWordsSelectedWithTheMouse()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto rig = [&] {
            const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        const QString boxId = title->id, storyId = title->storyId;
        QTextCursor(ed->doc()->storyDoc(storyId)).insertText(minitest::kText);
        return minitest::Rig<DeckWindow>(w, boxId, storyId, 0);
        }();
        minitest::floats(w, rig, QStringLiteral("deck-mini-toolbar"));
    }

    // The option "Show Mini Toolbar on selection" turned off takes a bar that is showing away at once.
    void theMiniToolbarGoesWhenTheOptionIsTurnedOff()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto rig = [&] {
            const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        const QString boxId = title->id, storyId = title->storyId;
        QTextCursor(ed->doc()->storyDoc(storyId)).insertText(minitest::kText);
        return minitest::Rig<DeckWindow>(w, boxId, storyId, 0);
        }();
        minitest::goesWhenTheOptionIsTurnedOff(rig);
    }

    // The font box, the color button, an alignment, bullets, and the size buttons each change the selected words in one step of Undo.
    void theMiniToolbarsControlsChangeTheSelectionInOneStepEach()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto rig = [&] {
            const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        const QString boxId = title->id, storyId = title->storyId;
        QTextCursor(ed->doc()->storyDoc(storyId)).insertText(minitest::kText);
        return minitest::Rig<DeckWindow>(w, boxId, storyId, 0);
        }();
        minitest::buttonsChangeTheSelection(w, rig, "fmt.alignRight");
    }

    // The bar hides on typing, Escape, scrolling, zoom, and resize, and when the words go (undo, a deleted box).
    void theMiniToolbarGoesWhenTheViewOrTheWordsMove()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto rig = [&] {
            const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        const QString boxId = title->id, storyId = title->storyId;
        QTextCursor(ed->doc()->storyDoc(storyId)).insertText(minitest::kText);
        return minitest::Rig<DeckWindow>(w, boxId, storyId, 0);
        }();
        minitest::goesWhenTheWordsMove(w, rig, "fmt.alignRight");
    }

    // The Grid and Guides dialog of the View tab sets the grid's spacing and what snaps, saves them with the presentation as one step of Undo, and shows the grid.
    void theGridDialogSetsSpacingAndSnap()
    {
        const auto keep = keepGridSettings();
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        QCOMPARE(ed->view.gridSpacing, 6.0);
        QVERIFY(!ed->view.snapGrid);
        QVERIFY(!w.canvas()->gridlines());
        withDialog([&] { w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            auto *spacing = d->findChild<QDoubleSpinBox *>(QStringLiteral("gridSpacing"));
            QVERIFY(spacing);
            spacing->setValue(18);
            d->findChild<QCheckBox *>(QStringLiteral("snapGrid"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("showGrid"))->setChecked(true);
            d->findChild<QCheckBox *>(QStringLiteral("snapObjects"))->setChecked(false);
        });
        QCOMPARE(ed->view.gridSpacing, 18.0);
        QVERIFY(ed->view.snapGrid);
        QVERIFY(!ed->view.snapObjects);
        QVERIFY(w.canvas()->gridlines());
        const deck::GridView saved = deck::gridViewOf(*ed->doc());
        QCOMPARE(saved.spacing.value_or(0), 18.0);
        QVERIFY(saved.snapGrid.value_or(false));
        QVERIFY(!saved.snapObjects.value_or(true));
        QVERIFY(!Settings::get().value(QStringLiteral("view/snapObjects"), true).toBool());   // (the last choice is kept for other presentations)
        ed->undo();
        // (the file has none again; the view uses the last choice the program kept)
        QVERIFY(!deck::gridViewOf(*ed->doc()).spacing && !deck::gridViewOf(*ed->doc()).snapGrid);
        // Cancel changes nothing.
        const bool snapBefore = ed->view.snapGrid;
        withDialog([&] { w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("snapGrid"))->setChecked(!snapBefore);
            d->findChild<QCheckBox *>(QStringLiteral("snapObjects"))->setChecked(false);
        }, false);
        QCOMPARE(ed->view.snapGrid, snapBefore);
        QVERIFY(!deck::gridViewOf(*ed->doc()).snapGrid);
    }

    // The dialog adds guides of both kinds to the presentation (never two at one place), shows them, and offers no more past the most one way.
    void theGridDialogAddsGuides()
    {
        const auto keep = keepGridSettings();
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        QVERIFY(!w.canvas()->guides());
        withDialog([&] { w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            auto *addV = d->findChild<QPushButton *>(QStringLiteral("addVertical"));
            auto *addH = d->findChild<QPushButton *>(QStringLiteral("addHorizontal"));
            QVERIFY(addV && addH);
            addV->click();
            addV->click();
            addH->click();
        });
        const RulerGuides &g = ed->doc()->viewGuides;
        QCOMPARE(g.v.size(), 2);
        QCOMPARE(g.h.size(), 1);
        QVERIFY(std::abs(g.v[0] - g.v[1]) > 0.5);
        QVERIFY(std::abs(g.h[0] - ed->doc()->pageSize().height() / 2) < 1e-9);
        QVERIFY(w.canvas()->guides());
        QVERIFY(ed->doc()->pages[0]->guides.v.isEmpty());   // (the presentation's, not the slide's)
        ed->undo();
        QVERIFY(ed->doc()->viewGuides.v.isEmpty() && ed->doc()->viewGuides.h.isEmpty());
        // At the most, the button is off.
        for (int i = 0; i < kMaxGuidesPerAxis; ++i) ed->doc()->viewGuides.v << 5.0 + i;
        withDialog([&] { w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            QVERIFY(!d->findChild<QPushButton *>(QStringLiteral("addVertical"))->isEnabled());
            QVERIFY(d->findChild<QPushButton *>(QStringLiteral("addHorizontal"))->isEnabled());
        }, false);
    }

    // A connector drawn to a triangle's foot is glued to the nearest of the triangle's real sites, as in the other programs: the bottom left corner is its third site (number 2), the bottom
    // right its fifth (number 4), and a heart, which has two, offers its top and bottom only.
    void aConnectorDrawnInTheDeckGluesToTheNearestRealSite()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto triangle = std::make_shared<ShapeItem>(), heart = std::make_shared<ShapeItem>(), box = std::make_shared<ShapeItem>();
        triangle->shape = QStringLiteral("triangle");
        triangle->rect = QRectF(100, 100, 400, 100);
        heart->shape = QStringLiteral("heart");
        heart->rect = QRectF(100, 300, 100, 100);
        box->rect = QRectF(700, 100, 100, 60);
        for (const auto &s : {triangle, heart, box}) ed->addItem(s, false);
        Canvas *c = w.canvas();
        QWidget *vp = c->viewport();
        const auto view = [&](QPointF page) { return c->pageToView(page).toPoint(); };
        const auto drag = [&](QPointF from, QPointF to) {
            QTest::qWait(QApplication::doubleClickInterval() + 50);
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view(from));
            for (const QPointF at : {(from + to) / 2, to}) {
                const QPoint v = view(at);
                QMouseEvent mv(QEvent::MouseMove, v, vp->mapToGlobal(v), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(vp, &mv);
            }
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view(to));
        };
        const auto lastLine = [&]() { return std::dynamic_pointer_cast<LineItem>(ed->surfaceItems().back()); };
        ed->setTool(Tool::Arrow, QString());
        // From a few points left of the triangle's bottom left corner (100, 200) to the box's left side.
        drag(QPointF(104, 197), QPointF(698, 130));
        auto line = lastLine();
        QVERIFY(line);
        QCOMPARE(line->start.id, triangle->id);
        QCOMPARE(line->start.site, 2);
        QVERIFY(std::abs(line->p1.x() - 100) < 1e-6 && std::abs(line->p1.y() - 200) < 1e-6);
        ed->setTool(Tool::Arrow, QString());
        drag(QPointF(496, 197), QPointF(698, 130));
        line = lastLine();
        QCOMPARE(line->start.id, triangle->id);
        QCOMPARE(line->start.site, 4);
        QVERIFY(std::abs(line->p1.x() - 500) < 1e-6 && std::abs(line->p1.y() - 200) < 1e-6);
        // The heart's bottom is its second site, and it has no site on its left side to be near.
        ed->setTool(Tool::Arrow, QString());
        drag(QPointF(150, 396), QPointF(698, 130));
        line = lastLine();
        QCOMPARE(line->start.id, heart->id);
        QCOMPARE(line->start.site, 1);
        QCOMPARE(connectionSiteCount(*heart), 2);
        QCOMPARE(connectionSiteCount(*triangle), 6);
        QCOMPARE(connectionSiteCount(*box), 4);
    }

    // A save from before the sites were counted the standard's way names a side of the shape (0 top, 1 left, 2 bottom, 3 right); it is made a site when the file is opened, so that saving
    // again, copying, and undoing never see the side as a site.
    void anOldSaveNamingASideIsGluedToTheRightSiteWhateverHappensNext()
    {
        auto source = Document::blank(QSizeF(960, 540));
        auto hex = std::make_shared<ShapeItem>(), box = std::make_shared<ShapeItem>();
        hex->shape = QStringLiteral("hexagon");
        hex->rect = QRectF(100, 100, 200, 100);
        box->rect = QRectF(500, 100, 100, 60);
        auto line = std::make_shared<LineItem>();
        line->start = LineItem::Glue{hex->id, 3};   // (the right side)
        line->end = LineItem::Glue{box->id, 1};
        for (const auto &it : {ItemPtr(hex), ItemPtr(box), ItemPtr(line)}) source->pages[0]->items.push_back(it);
        // (What 0.42 wrote: the same, with no "model" in the glue.)
        std::function<QJsonValue(const QJsonValue &)> strip = [&](const QJsonValue &v) -> QJsonValue {
            if (v.isArray()) {
                QJsonArray a;
                for (const auto &e : v.toArray()) a.append(strip(e));
                return a;
            }
            if (!v.isObject()) return v;
            QJsonObject o = v.toObject();
            for (auto it = o.begin(); it != o.end(); ++it) {
                if ((it.key() == QLatin1String("startGlue") || it.key() == QLatin1String("endGlue")) && it.value().isObject()) {
                    QJsonObject g = it.value().toObject();
                    g.remove(QStringLiteral("model"));
                    it.value() = g;
                } else {
                    it.value() = strip(it.value());
                }
            }
            return o;
        };
        const QJsonObject old = strip(source->toJson()).toObject();
        const auto open = [&]() {
            auto d = std::make_unique<Document>();
            d->fromJson(old);
            return d;
        };
        const auto glueOf = [](const Document &d, bool start) {
            LineItem::Glue g;
            walkItems(d.pages[0]->items, [&](const ItemPtr &it) {
                if (it->type() == ItemType::Line) g = start ? static_cast<const LineItem &>(*it).start : static_cast<const LineItem &>(*it).end;
            });
            return g;
        };
        const auto hexOf = [](const Document &d) {
            const Item *found = nullptr;
            walkItems(d.pages[0]->items, [&](const ItemPtr &it) {
                if (it->type() == ItemType::Shape && static_cast<const ShapeItem &>(*it).shape == QLatin1String("hexagon")) found = it.get();
            });
            return found;
        };
        auto first = open();
        const int right = connectionSiteOnSide(*hexOf(*first), 3);
        QVERIFY(right >= 0 && right != 3);
        // Opened and saved with no edit: the site, not the side.
        QCOMPARE(glueOf(*first, true).site, right);
        QJsonObject saved = first->toJson();
        auto again = std::make_unique<Document>();
        again->fromJson(saved);
        QCOMPARE(glueOf(*again, true).site, right);
        QCOMPARE(glueOf(*again, true).id, hexOf(*again)->id);
        QVERIFY(!glueOf(*first, true).sideNumber);
        // Copied and pasted (here duplicated: the same cloning): the copy's glue is on the copy's hexagon, at the same site.
        Editor ed;
        ed.setDocument(open());
        QStringList all;
        walkItems(ed.surfaceItems(), [&](const ItemPtr &it) { all << it->id; });
        ed.select(all);
        ed.duplicateSelection();
        int lines = 0, glued = 0;
        const Item *copiedHex = nullptr;
        walkItems(ed.surfaceItems(), [&](const ItemPtr &it) {
            if (it->type() == ItemType::Shape && static_cast<const ShapeItem &>(*it).shape == QLatin1String("hexagon") && it.get() != hexOf(*ed.doc())) copiedHex = it.get();
        });
        walkItems(ed.surfaceItems(), [&](const ItemPtr &it) {
            if (it->type() != ItemType::Line) return;
            ++lines;
            const auto &l = static_cast<const LineItem &>(*it);
            if (copiedHex && l.start.id == copiedHex->id && l.start.site == right && !l.start.sideNumber) ++glued;
        });
        QCOMPARE(lines, 2);
        QVERIFY(copiedHex);
        QCOMPARE(glued, 1);
        // The first edit, undone: back to the right site.
        Editor ed2;
        ed2.setDocument(open());
        ed2.beginChange(QStringLiteral("Move"));
        const_cast<Item *>(hexOf(*ed2.doc()))->moveBy(30, 0);
        ed2.endChange();
        QCOMPARE(glueOf(*ed2.doc(), true).site, right);
        ed2.undo();
        QCOMPARE(glueOf(*ed2.doc(), true).site, right);
        QVERIFY(!glueOf(*ed2.doc(), true).sideNumber);
        ed2.redo();
        QCOMPARE(glueOf(*ed2.doc(), true).site, right);
        // An end still holding a side (made by hand: opening a document never leaves one) keeps that through a copy.
        LineItem held;
        held.start = LineItem::Glue{QStringLiteral("a"), 3, true};
        ItemList list{std::make_shared<LineItem>(held)};
        remapGlue(list, QHash<QString, QString>{{QStringLiteral("a"), QStringLiteral("b")}});
        QVERIFY(static_cast<LineItem &>(*list[0]).start.sideNumber);
        QCOMPARE(static_cast<LineItem &>(*list[0]).start.id, QStringLiteral("b"));
    }

    // A callout's pointer is drawn outside its frame; a click on the pointer selects the callout, and the selection's bounds reach the pointer.
    void aClickOnACalloutsPointerOutsideItsFrameSelectsIt()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto callout = std::make_shared<ShapeItem>();
        callout->shape = QStringLiteral("wedgeRectCallout");
        callout->rect = QRectF(100, 100, 200, 100);
        ed->addItem(callout, false);
        ed->select(QStringList());
        Canvas *c = w.canvas();
        // The tip is at 0.29 of the width and 1.125 of the height from the frame's top left: 12.5 points below the frame.
        const QPointF tip(100 + 0.29 * 200, 100 + 1.1 * 100);
        QVERIFY(!callout->rect.contains(tip));
        QTest::mouseClick(c->viewport(), Qt::LeftButton, Qt::NoModifier, c->pageToView(tip).toPoint());
        QCOMPARE(ed->selection(), QStringList{callout->id});
        QVERIFY(ed->selectionBounds().bottom() > 212.4);
        // Beside the pointer nothing is.
        ed->select(QStringList());
        QTest::mouseClick(c->viewport(), Qt::LeftButton, Qt::NoModifier, c->pageToView(QPointF(100 + 0.9 * 200, 100 + 1.1 * 100)).toPoint());
        QVERIFY(ed->selection().isEmpty());
    }

    // An object dragged on a grid lands on it (its edge on a multiple of the spacing, worked out from the grid, not from pixels); Alt leaves snapping off.
    void aDraggedObjectSnapsToTheGrid()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(107, 68, 114, 80);
        ed->addItem(shape, false);
        const QString id = shape->id;
        ed->clearSelection();
        deck::GridView grid;   // (the presentation's choices, which the view follows)
        grid.spacing = 18;
        grid.snapGrid = true;
        grid.snapObjects = false;
        deck::setGridView(*ed->doc(), grid);
        ed->setView([](ViewOptions &v) {
            v.snapGrid = true;
            v.gridSpacing = 18;
            v.snapObjects = false;
            v.snapGuides = false;
        });
        const QPointF startCenter = shape->rect.center();
        auto drag = [&](QPointF by, Qt::KeyboardModifiers mods) {
            QWidget *vp = w.canvas()->viewport();
            const QPoint a = w.canvas()->pageToView(startCenter).toPoint(), b = w.canvas()->pageToView(startCenter + by).toPoint();
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, a);
            QMouseEvent step(QEvent::MouseMove, (a + b) / 2, vp->mapToGlobal((a + b) / 2), Qt::NoButton, Qt::LeftButton, mods);
            QApplication::sendEvent(vp, &step);
            QMouseEvent last(QEvent::MouseMove, b, vp->mapToGlobal(b), Qt::NoButton, Qt::LeftButton, mods);
            QApplication::sendEvent(vp, &last);
            QTest::mouseRelease(vp, Qt::LeftButton, mods, b);
        };
        // Alt: where the mouse put it, not on the grid.
        drag(QPointF(40, 25), Qt::AltModifier);
        const QRectF free = ed->doc()->item(id)->bounds();
        QVERIFY(std::abs(free.left() - 147) < 3 && std::abs(free.top() - 93) < 3);
        QVERIFY(std::abs(free.left() / 18 - std::round(free.left() / 18)) > 0.02 && std::abs(free.top() / 18 - std::round(free.top() / 18)) > 0.02);
        ed->undo();
        QCOMPARE(ed->doc()->item(id)->bounds().left(), 107.0);
        // Without it: an edge on the grid, the nearer of the two on each side.
        drag(QPointF(40, 25), Qt::NoModifier);
        const QRectF now = ed->doc()->item(id)->bounds();
        auto onGrid = [](double v) { return std::abs(v / 18 - std::round(v / 18)) < 1e-9; };
        QVERIFY(onGrid(now.left()) || onGrid(now.right()));
        QVERIFY(onGrid(now.top()) || onGrid(now.bottom()));
        QCOMPARE(now.left(), 144.0);   // (at 147: its left edge is 3 from 144, its right edge, 261, 9 from the nearest line)
        QCOMPARE(now.top(), 90.0);     // (at 93: its top edge is 3 from 90, its bottom edge, 173, 7 from 180)
        QCOMPARE(now.width(), 114.0);
    }

    // An object or guide that is exactly where the point is still wins over the grid (the point is not moved by the grid then).
    void anObjectSnapBeatsTheGridOnTheExactPoint()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        QWidget *vp = w.canvas()->viewport();
        // A pixel whose page position is off the grid (the spacing is 18).
        QPoint at;
        QPointF page;
        for (int x = 300;; ++x) {
            at = vp->mapToGlobal(QPoint(x, 200));
            page = w.canvas()->toPage(QPointF(vp->mapFromGlobal(at)));
            if (std::abs(page.x() / 18 - std::round(page.x() / 18)) > 0.2) break;
        }
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(page.x(), 20, 50, 30);   // (its left edge is exactly the point)
        ed->addItem(shape, false);
        ed->setView([](ViewOptions &v) {
            v.snapGrid = true;
            v.gridSpacing = 18;
            v.snapObjects = true;
        });
        w.canvas()->startGuideDrag(Qt::Vertical, at);
        w.canvas()->updateGuideDrag(at);
        w.canvas()->endGuideDrag(at);
        QCOMPARE(ed->doc()->viewGuides.v.size(), 1);
        QCOMPARE(ed->doc()->viewGuides.v[0], page.x());
    }

    // The view takes the presentation's grid settings again when they change (an undo of the dialog hides the guides it showed), and not at every edit.
    void theGridViewIsReappliedOnlyWhenItsSettingsChange()
    {
        const auto keep = keepGridSettings();
        Settings::get().setValue(QStringLiteral("view/snapGrid"), false);
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        withDialog([&] { w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            d->findChild<QPushButton *>(QStringLiteral("addVertical"))->click();
        });
        QVERIFY(w.canvas()->guides());
        ed->undo();
        QVERIFY(!w.canvas()->guides());
        // An edit that is not about the grid leaves the view as it is (a changed program setting is not picked up by it).
        Settings::get().setValue(QStringLiteral("view/snapGrid"), true);
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(10, 10, 50, 30);
        ed->addItem(shape, false);
        QVERIFY(!ed->view.snapGrid);
    }

    // A spacing in the program's settings that is not a number is the program's own spacing.
    void aBrokenSpacingInTheSettingsIsIgnored()
    {
        const auto keep = keepGridSettings();
        Settings::get().setValue(QStringLiteral("view/gridSpacing"), QStringLiteral("nan"));
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.editor()->setDocument(deck::newPresentation());
        QCOMPARE(w.editor()->view.gridSpacing, 6.0);
    }

    // A guide dragged from the ruler is the presentation's, snaps to the grid, follows the mouse in small steps (not held where it started), and undoes.
    void aGuideDraggedFromTheRulerSnapsAndUndoes()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto global = [&](double x, double y) { return w.canvas()->viewport()->mapToGlobal(w.canvas()->pageToView(QPointF(x, y)).toPoint()); };
        deck::GridView grid;
        grid.spacing = 18;
        grid.snapGrid = true;
        grid.snapObjects = false;
        ed->change(QStringLiteral("Grid"), [&] { deck::setGridView(*ed->doc(), grid); });   // (as the dialog sets it)
        ed->setView([](ViewOptions &v) {
            v.snapGrid = true;
            v.gridSpacing = 18;
            v.snapObjects = false;
        });
        w.canvas()->startGuideDrag(Qt::Vertical, global(200, 100));
        w.canvas()->updateGuideDrag(global(300, 100));
        w.canvas()->endGuideDrag(global(300, 100));
        QCOMPARE(ed->doc()->viewGuides.v.size(), 1);
        QCOMPARE(ed->doc()->viewGuides.v[0], 306.0);   // (300 is 6 from 306 and 12 from 288)
        QVERIFY(ed->doc()->pages[0]->guides.v.isEmpty());
        QVERIFY(w.canvas()->guides());   // (a guide dragged out is shown)
        ed->undo();
        QVERIFY(ed->doc()->viewGuides.v.isEmpty());
        // In small steps with nothing to snap to: it goes where the mouse goes.
        grid.snapGrid = false;
        ed->change(QStringLiteral("Grid"), [&] { deck::setGridView(*ed->doc(), grid); });   // (as the dialog sets it)
        ed->setView([](ViewOptions &v) { v.snapGrid = false; });
        w.canvas()->startGuideDrag(Qt::Horizontal, global(300, 200));
        for (int y = 203; y <= 215; y += 3) w.canvas()->updateGuideDrag(global(300, y));
        w.canvas()->endGuideDrag(global(300, 215));
        QCOMPARE(ed->doc()->viewGuides.h.size(), 1);
        QVERIFY(std::abs(ed->doc()->viewGuides.h[0] - 215) < 3);
    }

    // Pictures for the change's notes (only with JO_SHOT_DIR set): a slide with the grid and two guides, and the dialog.
    void gridAndGuidesPictures()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("no JO_SHOT_DIR");
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        ed->doc()->viewGuides.v = {240, 720};
        ed->doc()->viewGuides.h = {135};
        deck::GridView grid;
        grid.spacing = 18;
        grid.snapGrid = true;
        deck::setGridView(*ed->doc(), grid);
        ed->setView([](ViewOptions &v) { v.gridSpacing = 18; v.snapGrid = true; });
        w.canvas()->setGridlines(true);
        w.canvas()->setGuides(true);
        w.canvas()->viewport()->update();
        QTRY_VERIFY(w.isVisible());
        shotOf(&w, QStringLiteral("deck-grid-and-guides-slide"));
        withDialog([&] { w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("showGrid"))->setChecked(true);
            shotOf(d, QStringLiteral("deck-grid-and-guides-dialog"));
        }, false);
    }

    // Another page takes the bar away.
    void theMiniToolbarGoesWithAnotherPage()
    {
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        auto rig = [&] {
            const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        const QString boxId = title->id, storyId = title->storyId;
        QTextCursor(ed->doc()->storyDoc(storyId)).insertText(minitest::kText);
        return minitest::Rig<DeckWindow>(w, boxId, storyId, 0);
        }();
        minitest::goesWithAnotherPage(rig);
    }
    // Overtype in the slide's text: as for JeffPub (the Insert key, the status bar's mode, the paragraph's end, one undo step).
    void overtypeReplacesLettersAndUndoesAsOneStep()
    {
        Settings::get().setValue(QStringLiteral("edit/insertKey"), false);
        const auto restore = qScopeGuard([] { Settings::get().setValue(QStringLiteral("edit/insertKey"), false); });
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        QTextCursor(ed->doc()->storyDoc(title->storyId)).insertText(QStringLiteral("abcd\nxy"));
        ed->beginTextEdit(title->id);
        const QString boxId = title->id, story = title->storyId;   // (undo puts the items back anew)
        auto textOf = [&] { return ed->doc()->storyDoc(story)->toPlainText(); };
        auto put = [&](int at) {
            QTextCursor c = ed->cursor();
            c.setPosition(at);
            ed->setCursor(c);
        };
        auto indicator = [&] { return w.statusBar()->findChild<QLabel *>(QStringLiteral("overtypeMode")); };
        QVERIFY(indicator());
        // The Insert key does nothing until Options lets it, and the indicator is not shown.
        put(2);
        QTest::keyClick(w.canvas(), Qt::Key_Insert);
        QVERIFY(!ed->overtype());
        QVERIFY(indicator()->isHidden());
        withDialog([&] { w.act(QStringLiteral("file.options"))->trigger(); }, QStringLiteral("optionsDialog"), [](QDialog *d) {
            auto *box = d->findChild<QCheckBox *>(QStringLiteral("insertKeyOvertype"));
            QVERIFY(box);
            QVERIFY(!box->isChecked());
            box->setChecked(true);
        });
        QVERIFY(Settings::get().value(QStringLiteral("edit/insertKey"), false).toBool());
        QVERIFY(!indicator()->isHidden());
        QCOMPARE(indicator()->text(), QStringLiteral("Insert"));
        // Insert turns overtype on: each letter takes the place of the one after the caret.
        QTest::keyClick(w.canvas(), Qt::Key_Insert);
        QVERIFY(ed->overtype());
        QCOMPARE(indicator()->text(), QStringLiteral("Overtype"));
        QTest::keyClicks(w.canvas(), QStringLiteral("12"));
        QCOMPARE(textOf(), QStringLiteral("ab12\nxy"));
        // At the end of the paragraph the letters are put in, and the next paragraph keeps its own.
        QTest::keyClicks(w.canvas(), QStringLiteral("3"));
        QCOMPARE(textOf(), QStringLiteral("ab123\nxy"));
        // One undo step for the run typed.
        ed->undo();
        QCOMPARE(textOf(), QStringLiteral("abcd\nxy"));
        ed->beginTextEdit(boxId);   // (undo leaves the text)
        // Insert again goes back to pushing the letters along.
        put(0);
        QTest::keyClick(w.canvas(), Qt::Key_Insert);
        QVERIFY(!ed->overtype());
        QTest::keyClicks(w.canvas(), QStringLiteral("Z"));
        QCOMPARE(textOf(), QStringLiteral("Zabcd\nxy"));
        // Turning the choice off in Options puts the mode back to Insert.
        QTest::keyClick(w.canvas(), Qt::Key_Insert);
        QVERIFY(ed->overtype());
        withDialog([&] { w.act(QStringLiteral("file.options"))->trigger(); }, QStringLiteral("optionsDialog"), [](QDialog *d) {
            d->findChild<QCheckBox *>(QStringLiteral("insertKeyOvertype"))->setChecked(false);
        });
        QVERIFY(!ed->overtype());
        QVERIFY(indicator()->isHidden());
        ed->endTextEdit();
    }

    // What an input method is composing is drawn at the caret, and is no part of the text until it is committed (#87).
    void composingTextIsDrawnInDeck()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        ed->beginTextEdit(title->id);
        const QString story = title->storyId;
        QTextCursor c = ed->cursor();
        c.select(QTextCursor::Document);
        c.insertText(QStringLiteral("ab"));
        c.movePosition(QTextCursor::End);
        ed->setCursor(c);
        jp::testing::composingIsDrawnUntilItIsCommitted(w.canvas(), [&] { return ed->doc()->storyDoc(story)->toPlainText(); });
        ed->endTextEdit();
    }

    // Overtype takes whole characters and leaves objects, an input method's text goes over the letters too, and the mode in the status bar stays when a message comes.
    void overtypeLeavesObjectsAndTakesWholeCharacters()
    {
        Settings::get().setValue(QStringLiteral("edit/insertKey"), false);
        const auto restore = qScopeGuard([] { Settings::get().setValue(QStringLiteral("edit/insertKey"), false); });
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        const auto *title = placeholderOfSlide(*ed->doc(), 0, 0);
        ed->beginTextEdit(title->id);
        const QString story = title->storyId;
        auto textOf = [&] { return ed->doc()->storyDoc(story)->toPlainText(); };
        auto at = [&](int pos) {
            QTextCursor c = ed->cursor();
            c.setPosition(pos);
            ed->setCursor(c);
        };
        auto fill = [&](const QString &words) {
            QTextCursor c = ed->cursor();
            c.select(QTextCursor::Document);
            c.insertText(words);
            ed->setCursor(c);
            at(0);
        };
        Settings::get().setValue(QStringLiteral("edit/insertKey"), true);
        ed->syncOvertypeOption();
        ed->setOvertype(true);
        // A letter typed takes a whole character: a pair of UTF-16 units, or a letter with its accent.
        fill(QString::fromUtf8("\xF0\x9F\x98\x80" "b"));
        QTest::keyClicks(w.canvas(), QStringLiteral("x"));
        QCOMPARE(textOf(), QStringLiteral("xb"));
        fill(QStringLiteral("e\u0301b"));
        QTest::keyClicks(w.canvas(), QStringLiteral("x"));
        QCOMPARE(textOf(), QStringLiteral("xb"));
        // One typed character that is a pair of units takes one character, not two.
        fill(QStringLiteral("abc"));
        ed->commitText(QString::fromUtf8("\xF0\x9F\x98\x80"));
        QCOMPARE(textOf(), QString::fromUtf8("\xF0\x9F\x98\x80" "bc"));
        // What an input method commits goes over the letters too.
        fill(QStringLiteral("abcd"));
        QInputMethodEvent commit;
        commit.setCommitString(QStringLiteral("XY"));
        QVERIFY(QCoreApplication::sendEvent(w.canvas(), &commit));
        QCOMPARE(textOf(), QStringLiteral("XYcd"));
        // The mode shown in the status bar stays shown when a message comes and goes.
        QLabel *mode = w.statusBar()->findChild<QLabel *>(QStringLiteral("overtypeMode"));
        QVERIFY(mode && mode->isVisible());
        w.statusBar()->showMessage(QStringLiteral("A message"));
        QVERIFY(mode->isVisible());
        w.statusBar()->clearMessage();
        QVERIFY(mode->isVisible());
        Settings::get().setValue(QStringLiteral("edit/insertKey"), false);
        ed->syncOvertypeOption();
        QVERIFY(!ed->overtype());
        w.statusBar()->showMessage(QStringLiteral("A message"));
        QVERIFY(!mode->isVisible());
        w.statusBar()->clearMessage();
        QVERIFY(!mode->isVisible());
    }

    // A picture of the status bar in overtype mode, for the shot folder (JO_SHOT_DIR); skipped otherwise.
    void overtypeStatusBarShotDeck()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        Settings::get().setValue(QStringLiteral("edit/insertKey"), true);
        const auto restore = qScopeGuard([] { Settings::get().setValue(QStringLiteral("edit/insertKey"), false); });
        DeckWindow w;
        w.resize(1100, 700);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        const auto *title = placeholderOfSlide(*w.editor()->doc(), 0, 0);
        w.editor()->beginTextEdit(title->id);
        w.editor()->syncOvertypeOption();
        QTest::keyClick(w.canvas(), Qt::Key_Insert);
        QVERIFY(w.editor()->overtype());
        QTRY_VERIFY(w.statusBar()->findChild<QLabel *>(QStringLiteral("overtypeMode"))->isVisible());
        shotOf(w.statusBar(), QStringLiteral("overtype-deck-statusbar"));
    }

    // Panes opened one after the other share the right-hand column (as tabs): the window stays on the screen and Help has room to read.
    void severalPanesAndHelpKeepTheWindowOnTheScreen()
    {
        DeckWindow w;
        dockpanechecks::openPanesThenHelp(w, {QStringLiteral("edit.find"), QStringLiteral("insert.onlinePicture")}, [&w](const QString &n) { return w.act(n); });
    }

};

JP_TEST_CLASS(DeckWindowTests)
#include "tst_deck_window.moc"
