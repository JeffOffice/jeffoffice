// JeffDeck's Info page: the presentation's properties, Mark as Final, a password, Inspect Presentation, and Version History. The page itself is libs/shell/app/infopage.cpp; this gives it the
// presentation's facts and does what its cards ask. The properties are kept in the presentation (so Undo covers them) and written to the file's properties when it is saved.
#include "app/deckwindow.h"
#include "app/keptpartsrow.h"
#include "app/picturetools.h"

#include "app/deckcanvas.h"
#include "app/deckfilescreen.h"
#include "app/editor.h"
#include "app/compatdialog.h"
#include "app/lossywarning.h"
#include "app/notespane.h"
#include "app/outlineview.h"
#include "io/odpexport.h"
#include "io/outlineimport.h"
#include "app/passworddialogs.h"
#include "app/plaintext.h"
#include "app/settings.h"
#include "app/versionhistory.h"
#include "canvas/canvas.h"
#include "core/appinfo.h"
#include "core/comments.h"
#include "core/deck.h"
#include "core/keptparts.h"
#include "core/reuse.h"
#include "io/crypto.h"
#include "io/deckoutput.h"
#include "io/pptxexport.h"
#include "io/pptximport.h"
#include "io/presentationfile.h"
#include "office/officecrypt.h"
#include "office/privacy.h"
#include "office/package.h"
#include "text/textprops.h"

#include <QApplication>
#include <QDateTime>
#include <algorithm>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStatusBar>
#include <QTemporaryDir>

namespace jp {

void DeckWindow::notice(const QString &title, const QString &text, bool warning)
{
    if (m_notifier) m_notifier(title, text);
    else if (warning) jp::plainWarning(this, title, text);
    else jp::plainInformation(this, title, text);
}

void DeckWindow::tellOfLeftOut(const QString &title, const QString &fileName, const QStringList &skipped)
{
    if (skipped.isEmpty()) return;
    notice(title, tr("Left out of %1, as this kind of file can't hold it:\n%2").arg(fileName, skipped.join(QLatin1Char('\n'))));
}

office::PackageProps DeckWindow::properties() const
{
    const Document *d = m_ed->doc();
    return d ? d->props.toPackageProps() : office::PackageProps();
}

void DeckWindow::applyProperties(const office::PackageProps &edited)
{
    Document *d = m_ed->doc();
    if (!d) return;
    office::PackageProps p = edited;
    p.modified = QDateTime::currentDateTimeUtc();
    if (m_personalInfoRemoved) {
        // (the names stay out until the presentation is closed)
        p.creator.clear();
        p.lastModifiedBy.clear();
        p.company.clear();
        p.manager.clear();
    } else if (!Settings::get().userName().isEmpty()) {
        p.lastModifiedBy = Settings::get().userName();
    }
    if (!p.created.isValid()) p.created = p.modified;
    m_ed->change(tr("Properties"), [&] { d->props.setFromPackageProps(p); });
    updateTitle();
}

int DeckWindow::removePersonalInformation()
{
    office::PackageProps p = properties();
    const int n = office::removePersonalNames(p);
    m_personalInfoRemoved = true;
    if (n > 0) applyProperties(p);
    return n;
}

bool DeckWindow::markedAsFinal() const
{
    return office::isMarkedFinal(properties().custom);
}

bool DeckWindow::alwaysOpensReadOnly() const
{
    return office::isAlwaysOpenReadOnly(properties().custom);
}

QString DeckWindow::alwaysReadOnlyBlocked() const
{
    if (properties().truncated) return tr("This file has more properties than %1 reads, so this choice can't be kept.").arg(appInfo().name);
    if (deck::formatOfFileName(m_ed->filePath()) == deck::FileFormat::Odp && !m_ed->filePath().isEmpty())
        return tr("An .odp file can't hold this choice. Save the presentation as a .pptx file first.");
    return {};
}

void DeckWindow::setAlwaysOpenReadOnly(bool on)
{
    if (!m_ed->doc() || m_ed->doc()->pages.isEmpty()) return;
    if (on && !alwaysReadOnlyBlocked().isEmpty()) {
        notice(tr("Always Open Read-Only"), alwaysReadOnlyBlocked());
        return;
    }
    office::PackageProps p = properties();
    p.custom = office::withAlwaysOpenReadOnly(p.custom, on);
    // (the editor changes nothing while it is read-only, so the change is made with it lifted; a window that is read-only for another reason, opened so or marked final, is put back)
    const bool keepReadOnly = isReadOnly() && !(!on && m_readOnlyByChoice);
    if (isReadOnly()) setReadOnly(false);
    applyProperties(p);
    if (keepReadOnly) setReadOnly(true);
    if (!on) m_readOnlyByChoice = false;
    statusBar()->showMessage(on ? tr("This presentation will open for reading only. Save it to keep this choice.") : tr("This presentation will open for editing again. Save it to keep this choice."), 8000);
    if (m_fileScreen) showFileScreen(QStringLiteral("info"));
}

QWidget *DeckWindow::buildInfoPage(QWidget *parent)
{
    InfoHost h;
    h.kind = InfoHost::Kind::Presentation;
    h.path = [this] { return m_ed->filePath(); };
    h.props = [this] { return properties(); };
    h.setProps = [this](const office::PackageProps &p) { applyProperties(p); };
    h.statistics = [this] {
        const Document *d = m_ed->doc();
        QVector<QPair<QString, QString>> rows;
        if (!d) return rows;
        int hidden = 0, withNotes = 0;
        for (const auto &page : d->pages) {
            hidden += page->hidden;
            withNotes += !deck::notesText(*d, *page).trimmed().isEmpty();
        }
        rows.push_back({tr("Slides"), QLocale().toString(int(d->pages.size()))});
        rows.push_back({tr("Hidden slides"), QLocale().toString(hidden)});
        rows.push_back({tr("Slides with notes"), QLocale().toString(withNotes)});
        return rows;
    };
    h.alwaysReadOnly = [this] { return alwaysOpensReadOnly(); };
    h.setAlwaysReadOnly = [this](bool on) { setAlwaysOpenReadOnly(on); };
    h.alwaysReadOnlyBlocked = [this] { return alwaysReadOnlyBlocked(); };
    h.markFinalBlocked = [this] { return markFinalBlocked(); };
    h.markedFinal = [this] { return markedAsFinal(); };
    h.setMarkedFinal = [this](bool on) { setMarkedFinal(on); };
    h.hasPassword = [this] { return m_fileProtected; };
    h.encrypt = [this] { encryptWithPassword(); };
    h.inspect = [this] { inspectPresentation(); };
    h.checkCompatibility = [this] { checkCompatibility(); };
    h.versionHistory = [this] { versionHistory(); };
    h.checkAccessibility = [this] {
        hideFileScreen();
        act(QStringLiteral("review.accessibility"))->trigger();
    };
    h.extraCards.push_back({QStringLiteral("objectsCard"), QStringLiteral("boxes"), tr("Objects"), tr("The pieces of other programs in the presentation: what each is, and opening, turning into a picture, or deleting it."), [this] {
        hideFileScreen();
        showObjects();
    }});
    h.thumbnail = [this] {
        const Document *d = m_ed->doc();
        return d && !d->pages.isEmpty() ? deck::slideImage(*d, &m_ed->cache(), 0, 480) : QImage();
    };
    return jp::buildInfoPage(parent, h);
}

void DeckWindow::showAccessibilityPane()
{
    if (!m_accessPane) m_accessPane = new PageAccessibilityPane(m_ed, true, [this](int slide) { return deck::slideTitle(*m_ed->doc(), slide); }, this);
    m_accessPane->setTableStyles([this] { return tableStylesNow(); });
    m_accessPane->recheck();
    m_accessPane->show();
    m_accessPane->raise();
}

QString DeckWindow::markFinalBlocked() const
{
    if (properties().truncated) return tr("This file has more properties than %1 reads, so the mark can't be added.").arg(appInfo().name);
    if (deck::formatOfFileName(m_ed->filePath()) == deck::FileFormat::Odp && !m_ed->filePath().isEmpty())
        return tr("An .odp file can't hold the mark. Save the presentation as a .pptx file first.");
    return {};
}

void DeckWindow::setMarkedFinal(bool on)
{
    if (!m_ed->doc() || m_ed->doc()->pages.isEmpty()) return;
    if (on) {
        const QString why = markFinalBlocked();
        if (!why.isEmpty()) {
            notice(tr("Mark as Final"), why);
            return;
        }
    }
    office::PackageProps p = properties();
    p.custom = office::withMarkAsFinal(p.custom, on);
    if (on) {
        // The presentation is marked and saved (it is the saved file that is final), then held for reading only.
        const bool wasReadOnly = isReadOnly();
        if (wasReadOnly) setReadOnly(false);
        applyProperties(p);
        if (!save()) {
            // (not saved: it is not final)
            p.custom = office::withMarkAsFinal(p.custom, false);
            applyProperties(p);
            if (wasReadOnly) setReadOnly(true);
            return;
        }
        // (saved as a kind of file that can't hold the mark: the save left it out, and the presentation is not final)
        if (!markedAsFinal()) {
            statusBar()->showMessage(tr("The file that was saved can't hold the mark, so the presentation is not marked as final."), 8000);
            return;
        }
        setReadOnlyWhy(ReadOnlyWhy::Final);
        setReadOnly(true);
        statusBar()->showMessage(tr("Marked as final and saved. It opens for reading only."), 8000);
    } else {
        // (the editor changes nothing while it is read-only)
        setReadOnly(false);
        applyProperties(p);
        statusBar()->showMessage(tr("This presentation can be edited again. Save it to keep the mark off."), 8000);
    }
    if (m_fileScreen) showFileScreen(QStringLiteral("info"));
}

void DeckWindow::encryptWithPassword()
{
    if (!m_ed->doc()) return;
    QString password;
    const NewPasswordChoice choice = askNewFilePassword(this, m_fileProtected, &password);
    if (choice == NewPasswordChoice::Cancelled) return;
    crypto::wipe(m_filePassword);
    if (choice == NewPasswordChoice::Removed) {
        m_fileProtected = false;
        statusBar()->showMessage(tr("The password is taken off when you save."), 8000);
    } else {
        m_fileProtected = true;
        m_filePassword = password;
        dropRecoveryCopy();   // (a copy being made, or made, holds the text in the clear)
        statusBar()->showMessage(tr("The presentation is protected with a password when you save."), 8000);
    }
    crypto::wipe(password);
    // (a password is a change to save, as the properties are)
    m_ed->markUnsaved();
    updateTitle();
    if (m_fileScreen) showFileScreen(QStringLiteral("info"));
}

QVector<InspectItem> DeckWindow::inspectItems()
{
    QVector<InspectItem> items;
    if (!m_ed->doc()) return items;
    Editor *ed = m_ed;
    auto doc = [ed] { return ed->doc(); };
    items.push_back({tr("Comments"), tr("Notes that people left on the slides, with their names."),
                     [doc] {
                         int n = 0;
                         for (const auto &page : doc()->pages) n += comments::commentCount(*page);
                         return n;
                     },
                     [ed] {
                         int n = 0;
                         ed->change(tr("Delete Comments"), [&] { n = comments::deleteAllComments(*ed->doc()); });
                         return n;
                     },
                     true, QString()});
    items.push_back({tr("Speaker notes"), tr("The notes you wrote for the person who gives the talk, and any pictures and shapes on the notes pages. They are in the file, and anyone who gets it can read them."),
                     [doc] {
                         int n = 0;
                         for (const auto &page : doc()->pages) n += !deck::notesText(*doc(), *page).trimmed().isEmpty() || page->props.contains(deck::notesKeptKey());
                         return n;
                     },
                     [this, ed] {
                         m_notes->commit();
                         int n = 0;
                         ed->change(tr("Delete Speaker Notes"), [&] {
                             Document *d = ed->doc();
                             for (const auto &page : d->pages) {
                                 const bool shapes = page->props.contains(deck::notesKeptKey());
                                 if (deck::notesText(*d, *page).trimmed().isEmpty() && !shapes) continue;
                                 if (QTextDocument *story = d->storyDoc(page->notesStoryId)) story->clear();
                                 page->props.remove(deck::notesKeptKey());
                                 ++n;
                             }
                         });
                         return n;
                     },
                     true, QString()});
    items.push_back({tr("Document properties and personal information"), tr("The author, the person who last saved it, the company, and the manager."),
                     [this] {
                         const office::PackageProps p = properties();
                         int n = 0;
                         for (const QString &s : {p.creator, p.lastModifiedBy, p.company, p.manager})
                             if (!s.isEmpty()) ++n;
                         return n;
                     },
                     [this] { return removePersonalInformation(); },
                     true, QString()});
    // An Author field shows the author's name in the text of a slide: a file saved with Remove personal information on holds it with no text, and one saved without holds the name.
    const auto authorSlides = [](const Document &d) {
        int n = 0;
        for (const auto &page : d.pages) {
            bool found = false;
            for (const ItemPtr &it : page->items) {
                QString story;
                if (const auto *t = dynamic_cast<const TextItem *>(it.get())) story = t->storyId;
                else if (const auto *sh = dynamic_cast<const ShapeItem *>(it.get())) story = sh->storyId;
                const QTextDocument *text = story.isEmpty() ? nullptr : d.storyDoc(story);
                for (QTextBlock b = text ? text->begin() : QTextBlock(); b.isValid() && !found; b = b.next())
                    for (auto f = b.begin(); !f.atEnd() && !found; ++f) found = f.fragment().charFormat().stringProperty(tp::Field) == QLatin1String("fld:AUTHOR");
                if (found) break;
            }
            n += found;
        }
        return n;
    };
    if (const int authors = authorSlides(*m_ed->doc()); authors > 0)
        items.push_back({tr("Author field on %n slide(s)", nullptr, authors), tr("A field that shows the author's name in the text of a slide. With Remove personal information on, it is saved with no text."),
                         [doc, authorSlides] { return authorSlides(*doc()); }, [] { return 0; }, false, QString()});
    for (const InspectItem &keptRow : pictureInspectItems(ed)) items.push_back(keptRow);
    items.push_back({tr("Hidden slides"), tr("Slides that are set to be hidden: the slide show skips them, but they are in the file. Show them to see what they hold."),
                     [doc] {
                         int n = 0;
                         for (const auto &page : doc()->pages) n += page->hidden;
                         return n;
                     },
                     [ed] {
                         int n = 0;
                         ed->change(tr("Show Hidden Slides"), [&] {
                             for (const auto &page : ed->doc()->pages)
                                 if (page->hidden) {
                                     page->hidden = false;
                                     ++n;
                                 }
                         });
                         return n;
                     },
                     true, tr("Show All")});
    // What lies off the slide is not shown in the show or on paper, but it is in the file.
    const auto isOff = [](const Document &d, const ItemPtr &it) { return !it->bounds().intersects(QRectF(QPointF(0, 0), d.pageSize())); };
    items.push_back({tr("Content off the slides"), tr("Text, pictures, and shapes that lie outside a slide: they do not show in the slide show or on paper, but they are in the file."),
                     [doc, isOff] {
                         int n = 0;
                         for (const auto &page : doc()->pages) n += int(std::count_if(page->items.begin(), page->items.end(), [&](const ItemPtr &it) { return isOff(*doc(), it); }));
                         return n;
                     },
                     [ed, isOff] {
                         int n = 0;
                         ed->clearSelection();
                         ed->change(tr("Delete Content off the Slides"), [&] {
                             for (const auto &page : ed->doc()->pages) {
                                 const size_t before = page->items.size();
                                 page->items.erase(std::remove_if(page->items.begin(), page->items.end(), [&](const ItemPtr &it) { return isOff(*ed->doc(), it); }), page->items.end());
                                 n += int(before - page->items.size());
                             }
                         });
                         return n;
                     },
                     true, QString()});
    // The footer and date places that hold text of the person's own (a field that shows the date or the number is not text): on a slide, they are what the slide says at its foot.
    auto footerStories = [](Document &d) {
        QVector<QTextDocument *> stories;
        for (const auto &page : d.pages)
            for (const ItemPtr &it : page->items) {
                const QString type = deck::placeholderType(*it);
                if ((type != QLatin1String("ftr") && type != QLatin1String("dt")) || it->type() != ItemType::Text) continue;
                QTextDocument *story = d.storyDoc(static_cast<TextItem *>(it.get())->storyId);
                if (story && !story->toPlainText().remove(QChar(QChar::ObjectReplacementCharacter)).trimmed().isEmpty()) stories.push_back(story);
            }
        return stories;
    };
    items.push_back({tr("Headers and footers"), tr("The footer text and fixed date at the foot of slides. Removing clears the text; the places and slide number stay."),
                     [doc, footerStories] { return doc() ? int(footerStories(*doc()).size()) : 0; },
                     [ed, footerStories] {
                         int n = 0;
                         ed->change(tr("Remove Headers and Footers"), [&] {
                             Document *d = ed->doc();
                             for (QTextDocument *story : footerStories(*d)) {
                                 story->clear();
                                 ++n;
                             }
                             // (what new slides are given goes too)
                             deck::FooterOptions o = deck::footerOptions(*d);
                             if (n > 0 && (!o.footerText.isEmpty() || !o.dateText.isEmpty())) {
                                 o.footerText.clear();
                                 o.dateText.clear();
                                 d->appData[QStringLiteral("footerOptions")] = o.toJson();
                             }
                         });
                         return n;
                     },
                     true, QString()});
    // Custom XML: data other programs added to a .pptx file. JeffDeck does not keep it (a presentation it saves has none), so the count is of the parts the file had when it was opened.
    items.push_back({tr("Custom XML data"), tr("Data that other programs added to the file. It is not kept when you save."),
                     [doc] { return doc() ? doc()->appData.value(QStringLiteral("customXmlItems")).toInt() : 0; },
                     [ed] {
                         int n = 0;
                         ed->change(tr("Remove Custom XML"), [&] {
                             n = ed->doc()->appData.value(QStringLiteral("customXmlItems")).toInt();
                             ed->doc()->appData.remove(QStringLiteral("customXmlItems"));
                         });
                         return n;
                     },
                     true, QString()});
    // The macro project, and the records other programs wrote into pictures, that the presentation carries without using (notes pages' parts are in the Speaker notes row).
    for (const InspectItem &kept : keptPartsInspectRows([doc] { return doc() ? keptPartsOf(*doc()) : QVector<office::KeptPartInfo>(); })) items.push_back(kept);
    return items;
}

void DeckWindow::inspectPresentation()
{
    if (!m_ed->doc()) return;
    m_notes->commit();
    InspectDialog dialog(tr("Inspect Presentation"), inspectItems(), this);
    dialog.exec();
    updateTitle();
}

// ---- Version History

QVector<write::DocVersion> DeckWindow::versions() const
{
    if (m_ed->filePath().isEmpty()) return {};
    return write::VersionStore(m_ed->filePath(), QStringLiteral(".pptx")).list();
}

bool DeckWindow::saveVersion(const QString &name)
{
    Document *d = m_ed->doc();
    if (!d) return false;
    const QString path = m_ed->filePath();
    if (path.isEmpty()) {
        notice(tr("Version History"), versionsNeedAFile(VersionHistoryHost::Kind::Presentation), true);
        return false;
    }
    m_notes->commit();
    m_ed->endTextEdit();
    QString err;
    QStringList skipped;
    QByteArray bytes = deck::exportPresentation(*d, &err, &skipped, deck::PresentationKind::Presentation, false, !deck::presentationMacros(*d).isEmpty());   // (the macro project is kept)
    // (a version of a presentation that asks for a password asks for it too)
    const QString kept = m_versions.forNew(m_fileProtected ? m_filePassword : QString());
    if (!bytes.isEmpty() && !kept.isEmpty()) bytes = office::encryptPackage(bytes, kept);
    if (bytes.isEmpty()) {
        notice(tr("Version History"), tr("The version couldn't be kept.\n%1").arg(err), true);
        return false;
    }
    write::VersionStore store(path, QStringLiteral(".pptx"));
    if (!store.add(name.trimmed().isEmpty() ? tr("Version %1").arg(store.list().size() + 1) : name, bytes, &err)) {
        notice(tr("Version History"), tr("The version couldn't be kept.\n%1").arg(err), true);
        return false;
    }
    statusBar()->showMessage(tr("Kept a version of %1.").arg(m_ed->displayName()), 4000);
    tellOfLeftOut(tr("Version History"), tr("the version"), skipped);
    return true;
}

bool DeckWindow::restoreVersion(const QString &file)
{
    if (!m_ed->doc() || m_ed->filePath().isEmpty()) return false;
    const QString path = m_ed->filePath();
    write::VersionStore store(path, QStringLiteral(".pptx"));
    QByteArray zip;
    QString err;
    std::unique_ptr<Document> doc;
    if (m_versions.open(store.read(file), m_fileProtected ? m_filePassword : QString(), &zip) && !zip.isEmpty()) doc = deck::importPresentation(zip, &err);
    if (!doc) {
        notice(tr("Version History"), tr("That version can't be opened.\n%1").arg(err), true);
        return false;
    }
    QString which = file;
    for (const write::DocVersion &v : store.list())
        if (v.file == file) which = v.name;
    // What the presentation is now is kept first: going back loses nothing.
    if (!saveVersion(tr("Before restoring \"%1\"").arg(which))) return false;
    // (a new presentation in the window clears the password and the names kept out: neither is lost by going back)
    const bool protectedNow = m_fileProtected;
    QString password = m_filePassword;
    const QString keptWith = m_versions.kept;
    const bool namesOut = m_personalInfoRemoved;
    m_ed->endTextEdit();
    m_ed->setDocument(std::move(doc), path);
    m_fileProtected = protectedNow;
    m_filePassword = password;
    m_versions.reset(keptWith);
    crypto::wipe(password);
    m_personalInfoRemoved = namesOut;
    m_ed->markUnsaved();
    m_canvas->zoomToFit(Canvas::Fit::WholePage);
    updateTitle();
    statusBar()->showMessage(tr("Went back to \"%1\". Save the presentation to keep it.").arg(which), 8000);
    return true;
}

bool DeckWindow::compareWithVersion(const QString &file, QString *error)
{
    auto fail = [&](const QString &why) {
        if (error) *error = why;
        return false;
    };
    if (!m_ed->doc() || m_ed->filePath().isEmpty()) return fail(tr("There is no saved presentation to compare."));
    QByteArray zip;
    if (!m_versions.open(write::VersionStore(m_ed->filePath(), QStringLiteral(".pptx")).read(file), m_fileProtected ? m_filePassword : QString(), &zip) || zip.isEmpty()) return fail(tr("That version can't be opened."));
    // (the compare reads a file: the version is put in a folder that goes with this call)
    QTemporaryDir dir;
    if (!dir.isValid()) return fail(tr("The version can't be compared."));
    const QString path = dir.filePath(QStringLiteral("version.pptx"));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(zip) != zip.size()) return fail(tr("The version can't be compared."));
    f.close();
    return compareWith(path, error);
}

// Opens a kept version as a copy of its own. A version that holds macros is opened under the name of the macro kind it is (.pptm, .ppsm, .potm), not the .pptx the store names its files.
bool DeckWindow::openVersionCopy(const QString &file)
{
    if (!m_ed->doc() || m_ed->filePath().isEmpty()) return false;
    const write::VersionStore store(m_ed->filePath(), QStringLiteral(".pptx"));
    const QString stored = store.folder() + QLatin1Char('/') + file;
    QByteArray package;
    const QString path = m_versions.open(store.read(file), m_fileProtected ? m_filePassword : QString(), &package) ? write::versionCopyPath(stored, package, office::MacroProgram::Presentation) : stored;
    return !path.isEmpty() && openFile(path, OpenHow::Copy);
}

void DeckWindow::versionHistory()
{
    if (!m_ed->doc()) return;
    VersionHistoryHost host;
    host.kind = VersionHistoryHost::Kind::Presentation;
    host.path = m_ed->filePath();
    host.extension = QStringLiteral(".pptx");
    host.keep = [this](const QString &name, QObject *, const std::function<void()> &refresh) {
        if (!saveVersion(name)) return false;
        refresh();
        return true;
    };
    host.openCopy = [this](const QString &copy) { openVersionCopy(QFileInfo(copy).fileName()); };
    host.compare = [this](const QString &file) {
        QString why;
        if (!compareWithVersion(file, &why)) notice(tr("Compare"), why.isEmpty() ? tr("The presentation can't be compared.") : why, true);
    };
    host.restore = [this](const QString &file) { return restoreVersion(file); };
    showVersionHistory(this, host);
    if (m_fileScreen && m_fileScreen->isVisible()) showFileScreen(QStringLiteral("info"));
}

// Check Compatibility: what an .odp or .otp file would leave out of the presentation, by the writer's own list, said without saving.
jp::CompatHost DeckWindow::compatHost()
{
    CompatHost host;
    host.markedFinal = [this] { return markedAsFinal(); };
    host.alwaysReadOnly = [this] { return alwaysOpensReadOnly(); };
    const QString what = tr("presentation");
    // Pictures and shapes on notes pages are kept in presentation files only: the pictures that an .odp file had in its notes were not read, and those of a presentation file are
    // carried through a save of that kind (the notes' pictures are said last).
    auto withNotesPictures = [this](CompatAnswer answer) {
        if (answer.couldNot.isEmpty()) {
            bool kept = false;
            for (const auto &page : m_ed->doc()->pages) kept = kept || page->props.contains(deck::notesKeptKey());
            if (kept) answer.found << tr("the pictures and other shapes on some notes pages (a presentation file keeps them, but this kind of file does not)");
            if (m_ed->doc()->appData.value(deck::notesPicturesKey()).toBool())
                answer.found << tr("the pictures and shapes on some notes pages (the file this came from had them, but they were not read when it was opened)");
        }
        return answer;
    };
    host.formats.push_back({tr("OpenDocument presentation (.odp)"), QStringLiteral(".odp"), QStringLiteral(".pptx"), what, [this, withNotesPictures](const CompatDone &done) { done(withNotesPictures(odpFound(false))); }});
    host.formats.push_back({tr("OpenDocument template (.otp)"), QStringLiteral(".otp"), QStringLiteral(".potx"), what, [this, withNotesPictures](const CompatDone &done) { done(withNotesPictures(odpFound(true))); }});
    host.formats.push_back({tr("Markdown outline (.md)"), QStringLiteral(".md"), QStringLiteral(".pptx"), what, [this, withNotesPictures](const CompatDone &done) {
        QStringList left;
        deck::outlineMarkdown(*m_ed->doc(), &left);
        done(withNotesPictures(CompatAnswer(left)));
    }});
    return host;
}

void DeckWindow::checkCompatibility(int format)
{
    if (!m_ed->doc()) return;
    m_notes->commit();
    if (m_outline) m_outline->commit();
    m_ed->endTextEdit();
    std::function<void(const QString &, const QString &, bool)> say;
    if (m_notifier) say = [this](const QString &title, const QString &text, bool warn) { notice(title, text, warn); };
    showCompatibility(this, compatHost(), format, say);
}

} // namespace jp
