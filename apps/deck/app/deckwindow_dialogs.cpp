// JeffDeck's commands that open the dialog boxes it shares with the other
// apps (Font, Paragraph, Bullets and Numbering, Symbol, Link, Date and Time,
// Spelling, Thesaurus, Word Count, Options), and its own page of Options.

#include "app/deckwindow.h"
#include "office/hyperlink.h"
#include "app/saveoptions.h"

#include "app/deckcanvas.h"
#include "app/deckdialogs.h"
#include "app/editor.h"
#include "app/optionsdialog.h"
#include "app/proofingdialogs.h"
#include "app/privacy.h"
#include "app/settings.h"
#include "app/notespane.h"
#include "app/textdialogs.h"
#include "app/translate.h"
#include "core/showsettings.h"
#include <QStatusBar>
#include "text/dictionaries.h"
#include "text/textprops.h"

#include <QAction>
#include <QCheckBox>
#include <QLabel>
#include <QFormLayout>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextDocument>
#include <QVBoxLayout>
#include <memory>
#include "app/plaintext.h"
#include "app/pagefonts.h"
#include "app/readaloud.h"
#include "app/readaloudpage.h"

namespace jp {

namespace {
// Word Count for a presentation: what is typed on the slides. The layouts'
// prompts and the speaker notes are text too, but not what the slides say.
void slideWordCount(QWidget *p, Editor *ed)
{
    Document *d = ed->doc();
    QSet<QString> seen;
    int words = 0, chars = 0, charsNoSpace = 0, paragraphs = 0;
    auto count = [&](const QString &storyId) {
        const QTextDocument *sd = storyId.isEmpty() || seen.contains(storyId) ? nullptr : d->storyDoc(storyId);
        seen.insert(storyId);
        if (!sd) return;
        const QString text = sd->toPlainText();
        words += text.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts).size();
        chars += text.size();
        charsNoSpace += QString(text).remove(QRegularExpression("\\s")).size();
        for (QTextBlock b = sd->begin(); b.isValid(); b = b.next())
            if (!b.text().trimmed().isEmpty()) ++paragraphs;
    };
    for (const auto &slide : d->pages)
        walkItems(slide->items, [&](const ItemPtr &it) {
            if (it->type() == ItemType::Text) count(static_cast<TextItem *>(it.get())->storyId);
            else if (it->type() == ItemType::Shape) count(static_cast<ShapeItem *>(it.get())->storyId);
            else if (it->type() == ItemType::Table)
                for (const TableCell &c : static_cast<TableItem *>(it.get())->cells) {
                    count(c.storyId);
                    count(c.storyId2);
                }
        });
    QList<StatsSection> sections{{QCoreApplication::translate("jp::DeckWindow", "Presentation"),
                                  {QCoreApplication::translate("jp::DeckWindow", "Slides: %1").arg(d->pages.size()), QCoreApplication::translate("jp::DeckWindow", "Words: %1").arg(words), QCoreApplication::translate("jp::DeckWindow", "Characters (no spaces): %1").arg(charsNoSpace),
                                   QCoreApplication::translate("jp::DeckWindow", "Characters (with spaces): %1").arg(chars), QCoreApplication::translate("jp::DeckWindow", "Paragraphs: %1").arg(paragraphs)}}};
    if (ed->isEditingText() && ed->cursor().hasSelection())
        sections.push_back({QCoreApplication::translate("jp::DeckWindow", "Selection"), {QCoreApplication::translate("jp::DeckWindow", "Words: %1").arg(ed->cursor().selectedText().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts).size())}});
    jp::statsInformation(p, QCoreApplication::translate("jp::DeckWindow", "Word Count"), sections);
}
} // namespace

void DeckWindow::createDialogActions()
{
    Editor *ed = m_ed;
    mk("fmt.fontDialog", tr("Font…"), "type", QKeySequence(Qt::CTRL | Qt::Key_T), [this, ed] { fontDialog(this, ed); });
    mk("fmt.spacingDialog", tr("More Spacing…"), "", QKeySequence(), [this, ed] { characterSpacingDialog(this, ed); });
    mk("para.dialog", tr("Paragraph…"), "pilcrow", QKeySequence(), [this, ed] { paragraphDialog(this, ed, 0); });
    mk("para.bulletsDialog", tr("Bullets and Numbering…"), "list-plus", QKeySequence(), [this, ed] { bulletsDialog(this, ed, false); });
    mk("para.numberingDialog", tr("Bullets and Numbering…"), "list-plus", QKeySequence(), [this, ed] { bulletsDialog(this, ed, true); });
    mk("insert.symbol", tr("Symbol"), "omega", QKeySequence(), [this, ed] { symbolDialog(this, ed); });
    mk("insert.link", tr("Link"), "link", QKeySequence(Qt::CTRL | Qt::Key_K), [this] { showLinkDialog(); });
    mk("insert.dateTime", tr("Date and Time"), "calendar-clock", QKeySequence(), [this, ed] { dateTimeDialog(this, ed); });
    mk("review.spelling", tr("Spelling"), "spell-check", QKeySequence(Qt::Key_F7), [this, ed] { spellingDialog(this, ed); });
    QAction *grammarAsType = mk("review.checkGrammarAsType", tr("Check Grammar as You Type"), "spell-check-2", QKeySequence(), [ed] { setGrammarAsYouType(!ed->view.grammar); }, true);
    grammarAsType->setChecked(grammarAsYouType());
    connect(&GrammarSettingNotifier::get(), &GrammarSettingNotifier::changed, this, [grammarAsType](bool now) { grammarAsType->setChecked(now); });
    connect(ed, &Editor::grammarStopped, this, [this] { statusBar()->showMessage(tr("This presentation is too large to check its grammar any further. The grammar check has stopped; spelling still works."), 15000); });
    mk("review.thesaurus", tr("Thesaurus"), "book-a", QKeySequence(Qt::SHIFT | Qt::Key_F7), [this, ed] { thesaurusDialog(this, ed); });
    mk("review.wordCount", tr("Word Count"), "whole-word", QKeySequence(), [this, ed] { slideWordCount(this, ed); });
    // Read Aloud (the slides' text in order from the cursor or the selection, shown on its slide), and the bar for fonts this computer lacks when a presentation opens.
    mk("review.readAloud", tr("Read Aloud"), "volume-2", QKeySequence(), [this, ed] {
        jp::showReadAloud(this, jp::pageReadAloudHost(ed, FindScope{false, false, 0, false}, [this](const FindStory &) {
            if (view() == View::Sorter) setView(View::Normal);
        }));
    });
    connect(ed, &Editor::documentReplaced, this, [this] { jp::checkMissingFonts(this, missingFontsHost()); });
    mk("review.accessibility", tr("Check Accessibility"), "accessibility", QKeySequence(), [this] { showAccessibilityPane(); });
    mk("review.translate", tr("Translate"), "languages", QKeySequence(), [this, ed] {
        // The editor that has the focus: the notes (the words selected there, else all of them), else the box being typed in (the words selected, else all of its text), else the selected box.
        QString text;
        if (m_notes && m_notes->hasFocus()) {
            text = m_notes->textCursor().hasSelection() ? m_notes->textCursor().selectedText() : m_notes->toPlainText();
        } else if (ed->isEditingText() && ed->cursor().hasSelection()) {
            text = ed->cursor().selectedText();
        } else if (ed->isEditingText()) {
            if (ed->editDoc()) text = ed->editDoc()->toPlainText();
        } else if (Item *it = ed->single()) {
            QString storyId;
            if (auto *t = dynamic_cast<TextItem *>(it)) storyId = t->storyId;
            else if (auto *sh = dynamic_cast<ShapeItem *>(it)) storyId = sh->storyId;
            if (QTextDocument *doc = ed->doc()->storyDoc(storyId)) text = doc->toPlainText();
        }
        jp::translateText(this, [this](const QString &message, int ms) { statusBar()->showMessage(message, ms); }, text, false, m_urlOpener);
    });
    mk("review.language", tr("Set Proofing Language…"), "languages", QKeySequence(), [this, ed] {
        if (!ed->isEditingText() && !(ed->single() && ed->single()->hasText()) && ed->selectionKind() != QLatin1String("multi")) return;
        const QTextCharFormat now = ed->currentCharFormat();
        const QString own = now.stringProperty(tp::Language);
        QString tag;
        bool noProof = false;
        if (!jp::languageDialog(this, own.isEmpty() ? QStringLiteral("en-US") : own, now.boolProperty(tp::NoProof), &tag, &noProof)) return;
        QTextCharFormat f;
        f.setProperty(tp::Language, tag);
        f.setProperty(tp::NoProof, noProof);
        ed->mergeCharFormat(f, tr("Language"));
        refreshUi();
    });
    mk("review.noProof", tr("Do Not Check Spelling"), "spell-check-2", QKeySequence(), [this, ed] {
        QTextCharFormat f;
        f.setProperty(tp::NoProof, act("review.noProof")->isChecked());
        ed->mergeCharFormat(f, tr("Do Not Check Spelling"));
        refreshUi();
    }, true);

    // Options: the shared General and Proofing pages, then the View page, which
    // sets how every window opens (and the open ones, now).
    mk("file.options", tr("Options"), "settings", QKeySequence(), [this] {
        struct Fields {
            QCheckBox *ruler = nullptr, *snap = nullptr, *insertKey = nullptr, *embedFonts = nullptr, *removePersonal = nullptr;
            PasteDefaultsSection *pasteDefaults = nullptr;
        };
        auto f = std::make_shared<Fields>();
        QVector<OptionsPage> pages;
        pages << OptionsPage{tr("View"), [this, f] {
            auto *page = new QWidget();
            auto *column = new QVBoxLayout(page);
            f->ruler = new QCheckBox(tr("Show the ruler"), page);
            f->ruler->setObjectName(QStringLiteral("showRuler"));
            f->ruler->setChecked(m_ed->view.rulers);
            f->snap = new QCheckBox(tr("Snap objects to other objects"), page);
            f->snap->setObjectName(QStringLiteral("snapObjects"));
            f->snap->setChecked(m_ed->view.snapObjects);
            column->addWidget(f->ruler);
            column->addWidget(f->snap);
            column->addStretch(1);
            return page;
        }, [f] {
            Settings::get().setValue(QStringLiteral("view/rulers"), f->ruler->isChecked());
            Settings::get().setValue(QStringLiteral("view/snapObjects"), f->snap->isChecked());
            for (AppWindow *w : AppWindow::windows())
                if (auto *deck = qobject_cast<DeckWindow *>(w)) {
                    deck->m_ed->view.rulers = f->ruler->isChecked();
                    deck->m_canvas->setRulersVisible(f->ruler->isChecked());
                    deck->m_ed->view.snapObjects = f->snap->isChecked();
                    deck->refreshUi();
                }
        }};
        pages << OptionsPage{tr("Advanced"), [f] {
            auto *page = new QWidget();
            auto *column = new QVBoxLayout(page);
            f->insertKey = new QCheckBox(tr("Use the Insert key to turn overtype mode on and off"), page);
            f->insertKey->setObjectName(QStringLiteral("insertKeyOvertype"));
            f->insertKey->setChecked(Settings::get().value(QStringLiteral("edit/insertKey"), false).toBool());
            column->addWidget(f->insertKey);
            column->addWidget(new QLabel(tr("What Paste does, by where the content came from"), page));
            f->pasteDefaults = new PasteDefaultsSection(pasteDefaultRows(), page);
            column->addWidget(f->pasteDefaults);
            column->addStretch(1);
            return page;
        }, [f] {
            Settings::get().setValue(QStringLiteral("edit/insertKey"), f->insertKey->isChecked());
            f->pasteDefaults->apply();
            for (AppWindow *w : AppWindow::windows())
                if (auto *deck = qobject_cast<DeckWindow *>(w)) deck->m_ed->syncOvertypeOption();
        }};
        // Save: what goes in the file besides the slides. The fonts are the ones that come with the program, which other computers lack;
        // the ones every computer has (Calibri, Arial) are never put in.
        pages << saveOptionsPage({{QStringLiteral("pptx"), tr("Presentation (*.pptx)")}, {QStringLiteral("odp"), tr("OpenDocument Presentation (*.odp)")}},
                                 [this, f](QFormLayout *form, QWidget *page) {
                                     f->embedFonts = new QCheckBox(tr("Embed fonts in the file"), page);
                                     f->embedFonts->setObjectName(QStringLiteral("embedFonts"));
                                     const QString about = tr("Puts the fonts that come with the program, and that the slides use, in the file, so the slides look the same on a computer that doesn't have them. "
                                                              "It makes the file larger. Fonts every computer has, such as Calibri and Arial, are never put in.");
                                     f->embedFonts->setToolTip(jp::plainToolTip(about));
                                     f->embedFonts->setWhatsThis(jp::plainToolTip(about));
                                     f->embedFonts->setAccessibleDescription(about);
                                     f->embedFonts->setChecked(Settings::get().value(QStringLiteral("save/embedFonts"), true).toBool());
                                     form->addRow(f->embedFonts);
                                     f->removePersonal = privacy::makeOption(page, QStringLiteral("removePersonalOnSave"));
                                     form->addRow(f->removePersonal);
                                 },
                                 [f] {
                                     Settings::get().setValue(QStringLiteral("save/embedFonts"), f->embedFonts->isChecked());
                                     privacy::setRemoveOnSave(f->removePersonal->isChecked());
                                 });
        optionsDialog(this, m_ed, pages, true);
    });

    // A window opens as the View page left it.
    m_ed->view.rulers = Settings::get().value(QStringLiteral("view/rulers"), false).toBool();
    m_canvas->setRulersVisible(m_ed->view.rulers);
    m_ed->view.snapObjects = Settings::get().value(QStringLiteral("view/snapObjects"), true).toBool();
}

// Insert > Link: the link of the words being edited (or selected in a text box), else of each object selected, as one step.
void DeckWindow::showLinkDialog()
{
    Editor *ed = m_ed;
    const bool editing = ed->isEditingText();
    QString current;
    if (editing) current = ed->currentCharFormat().anchorHref();
    else if (const QVector<Item *> items = ed->selectedItems(); !items.isEmpty()) current = items.first()->hyperlink;
    else return;
    QVector<QPair<int, QString>> shows;
    for (const deck::CustomShow &s : deck::customShowsOf(*ed->doc())) shows.append({int(s.id), s.name});
    LinkDialog dlg(current, int(ed->doc()->pages.size()), shows, this);
    // An object has a click sound as well as a link (a shape may have the sound and no link); the words of a link have none.
    if (!editing) {
        const Item *first = ed->selectedItems().first();
        dlg.offerClickSound(first->clickSoundMedia, first->clickSoundName, first->clickStopsSound, [this](deck::Anim *a) { return chooseEffectSound(a); });
    }
    const bool bare = editing && !ed->cursor().hasSelection();
    if (bare) dlg.setDisplayShown(QString(), true);
    if (dlg.exec() != QDialog::Accepted) return;
    const QString link = dlg.removed() ? QString() : dlg.link();
    if (!editing) {
        // The link and the sound change in one step; one that is not changed is left as it is.
        const bool setLink = dlg.removed() || !link.isEmpty(), setSound = dlg.clickSoundChanged();
        if (!setLink && !setSound) return;
        const QString media = dlg.clickSoundMedia(), name = dlg.clickSoundName();
        const bool stops = dlg.clickStopsSound();
        ed->forEachSelected(tr("Link"), [&](Item *it) {
            if (setLink) it->hyperlink = link;
            if (setSound) {
                it->clickSoundMedia = media;
                it->clickSoundName = name;
                it->clickStopsSound = stops;
            }
        });
        return;
    }
    if (!dlg.removed() && link.isEmpty()) return;
    // Words with a link look like one at once, as they do when a file is opened: in the theme's link color and underlined. Remove Link takes both away.
    if (link.isEmpty()) {
        ed->editCharFormats([](QTextCharFormat &cf) {
            cf.setAnchor(false);
            cf.setAnchorHref(QString());
            cf.clearForeground();
            cf.clearProperty(tp::ColorRefP);
            cf.setFontUnderline(false);
        }, tr("Remove Link"));
        return;
    }
    const QColor linkColor = ed->doc()->colors.slot(Hyperlink);
    auto looksLikeALink = [&](QTextCharFormat &cf) {
        cf.setAnchor(true);
        cf.setAnchorHref(link);
        if (linkColor.isValid()) {
            cf.setForeground(QBrush(linkColor));
            cf.setProperty(tp::ColorRefP, ColorRef::rgb(linkColor).toString());
        }
        cf.setFontUnderline(true);
    };
    if (bare) {
        ed->beginChange(tr("Insert Link"));
        QTextCharFormat cf = ed->cursor().charFormat();
        looksLikeALink(cf);
        ed->cursor().insertText(dlg.displayText().isEmpty() ? office::linkAddress(link).isEmpty() ? link : office::linkAddress(link) : dlg.displayText(), cf);
        ed->endChange();
        ed->textEdited();
    } else {
        ed->editCharFormats(looksLikeALink, tr("Insert Link"));
    }
}

jp::MissingFontsHost DeckWindow::missingFontsHost()
{
    return jp::pageMissingFontsHost(
        m_ed,
        [this](const FindStory &story) {
            if (!story.master.isEmpty()) return tr("Master %1").arg(story.master);
            return story.notes ? tr("Notes of slide %1").arg(story.page + 1) : tr("Slide %1").arg(story.page + 1);
        },
        [this] { return refuseIfReadOnly(); }, &DeckWindow::replaceThemeFont, false);
}

} // namespace jp
