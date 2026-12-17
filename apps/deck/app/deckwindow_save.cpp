// Saving presentations in JeffDeck's window: File > Save and Save As, and
// Automatic recovery copies of work that isn't saved yet.

#include <QScopeGuard>
#include "app/deckcanvas.h"
#include "app/uistyle.h"
#include "app/deckwindow.h"
#include "core/animation.h"

#include "app/editor.h"
#include "app/filedialogs.h"
#include "app/filetasks.h"
#include "core/reuse.h"
#include "app/icons.h"
#include "app/lossywarning.h"
#include "app/notespane.h"
#include "app/outlineview.h"
#include "app/recovery.h"
#include "app/privacy.h"
#include "app/settings.h"
#include "app/telemetry.h"
#include "canvas/canvas.h"
#include "core/appinfo.h"
#include "io/crypto.h"
#include "io/deckoutput.h"
#include "io/odpexport.h"
#include "io/pptxexport.h"
#include "io/pptximport.h"
#include "io/presentationfile.h"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QVBoxLayout>
#include "app/plaintext.h"

namespace jp {

namespace {

// The endings JeffDeck writes (.pptx, .potx, .ppsx, .odp, .otp). A file with
// another (an old binary presentation) is read, never written over: it is saved
// under a new name.
bool isKnownEnding(const QString &path) { return deck::isWrittenEnding(path); }

} // namespace

void DeckWindow::createSaveActions()
{
    mk("file.save", tr("Save"), "save", QKeySequence::Save, [this] { save(); });
    mk("file.saveAs", tr("Save As"), "save-all", QKeySequence(Qt::Key_F12), [this] { saveAs(); });

    static quint64 s_windows = 0;
    m_serial = ++s_windows;
    recovery::followInterval(m_recoverTimer, this);
    connect(&m_recoverTimer, &QTimer::timeout, this, &DeckWindow::autoRecover);
    m_recoverTimer.start();
    // A copy is only for work that isn't saved: it goes once the presentation
    // is saved, replaced, or closed.
    connect(m_ed, &Editor::documentReplaced, this, [this] {
        dropRecoveryCopy();
        m_recoveredFrom.clear();
        m_templatePath.clear();
        // (a presentation that takes the place of this one is not protected, nor its names kept out, unless the code that put it there says so)
        crypto::wipe(m_filePassword);
        m_fileProtected = false;
        m_versions.reset();
        m_personalInfoRemoved = false;
        m_macrosNoted = false;
    });
    // (what a save would lose is worked out again after any change)
    connect(m_ed, &Editor::changed, this, [this] { m_lossCache.bump(); });
    connect(m_ed, &Editor::documentReplaced, this, [this] { m_lossCache.bump(); });
    connect(m_ed->undoStack(), &QUndoStack::indexChanged, this, [this] { m_lossCache.bump(); });
    connect(m_ed, &Editor::modifiedChanged, this, [this](bool modified) {
        if (!modified) dropRecoveryCopy();
    });
}

bool DeckWindow::save()
{
    // A presentation open for reading only is saved under a new name.
    if (isReadOnly()) {
        statusBar()->showMessage(tr("This presentation is open for reading only, so it is saved under a new name."), 6000);
        return saveAs();
    }
    const QString path = m_ed->filePath();
    // A presentation opened from a template is saved as a new presentation:
    // the template stays as it is, unless this window wrote it. So is one
    // opened from a file of a kind JeffDeck doesn't write.
    const bool isTemplate = deck::presentationKindOf(path) == deck::PresentationKind::Template && path != m_templatePath;
    if (path.isEmpty() || isTemplate || !isKnownEnding(path)) return saveAs();
    return saveTo(path);
}

QString DeckWindow::suggestedName() const
{
    const QString shown = m_ed->displayName();
    if (!m_ed->filePath().isEmpty() || shown != tr("Presentation1") || m_ed->doc()->pages.isEmpty()) return shown;
    return fileNameFromText(deck::slideTitle(*m_ed->doc(), 0), shown);
}

bool DeckWindow::saveAs()
{
    const QString from = m_ed->filePath().isEmpty() ? m_recoveredFrom : m_ed->filePath();
    const QString dir = from.isEmpty() ? defaultFolder() : QFileInfo(from).absolutePath();
    // (a presentation open for reading only is offered a name of its own, not the file's)
    const QString baseName = from.isEmpty() ? suggestedName() : QFileInfo(from).completeBaseName();
    const QString name = isReadOnly() ? tr("%1 copy").arg(baseName) : baseName;
    // The dialog hands back the filter text it showed, so the choice is
    // recognized by comparing with these same (translated) texts.
    const QString pptxFilter = tr("Presentation (*.pptx)"), potxFilter = tr("Template (*.potx)"), ppsxFilter = tr("Show (*.ppsx)");
    const QString odpFilter = tr("OpenDocument Presentation (*.odp)"), otpFilter = tr("OpenDocument Presentation Template (*.otp)");
    const QString pptmFilter = tr("Macro-Enabled Presentation (*.pptm)"), potmFilter = tr("Macro-Enabled Template (*.potm)"), ppsmFilter = tr("Macro-Enabled Show (*.ppsm)");
    const bool macroFile = deck::isMacroEnabledFileName(from);
    const deck::PresentationKind was = deck::presentationKindOf(from);
    const bool ownTemplate = was == deck::PresentationKind::Template && from == m_templatePath;
    // A file of an open document kind is saved as one again; a template only when this window wrote it.
    // (a presentation with no file yet starts on the kind Options > Save names)
    const bool odf = from.isEmpty() ? defaultSaveFormat() == QLatin1String("odp") : deck::formatOfFileName(from) == deck::FileFormat::Odp;
    QString selected = was == deck::PresentationKind::Show ? (macroFile ? ppsmFilter : ppsxFilter)
                       : ownTemplate                       ? (odf ? otpFilter : macroFile ? potmFilter : potxFilter)
                       : macroFile                         ? pptmFilter
                       : odf                               ? odpFilter
                                                           : pptxFilter;
    auto endingOf = [&](const QString &filter) {
        return filter == pptmFilter ? QStringLiteral(".pptm") : filter == potmFilter ? QStringLiteral(".potm") : filter == ppsmFilter ? QStringLiteral(".ppsm") : filter == ppsxFilter ? QStringLiteral(".ppsx") : filter == potxFilter ? QStringLiteral(".potx") : filter == odpFilter ? QStringLiteral(".odp") : filter == otpFilter ? QStringLiteral(".otp") : QStringLiteral(".pptx");
    };
    const QString suggested = dir + QLatin1Char('/') + name + endingOf(selected);
    QString path = m_pathChooser ? m_pathChooser(suggested, selected)
                                 : askSavePath(this, tr("Save As"), suggested,
                                               pptxFilter + QStringLiteral(";;") + potxFilter + QStringLiteral(";;") + ppsxFilter + QStringLiteral(";;") + pptmFilter + QStringLiteral(";;") + potmFilter + QStringLiteral(";;") + ppsmFilter + QStringLiteral(";;") + odpFilter + QStringLiteral(";;") + otpFilter, &selected);
    if (path.isEmpty()) return false;
    if (!isKnownEnding(path)) path += endingOf(selected);
    return saveTo(path);
}

bool DeckWindow::saveCopy()
{
    const QString from = m_ed->filePath().isEmpty() ? m_recoveredFrom : m_ed->filePath();
    const QString dir = from.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(from).absolutePath();
    const QString name = tr("%1 copy").arg(from.isEmpty() ? m_ed->displayName() : QFileInfo(from).completeBaseName());
    const QString pptxFilter = tr("Presentation (*.pptx)"), potxFilter = tr("Template (*.potx)"), ppsxFilter = tr("Show (*.ppsx)");
    const QString odpFilter = tr("OpenDocument Presentation (*.odp)"), otpFilter = tr("OpenDocument Presentation Template (*.otp)");
    const QString outlineFilter = tr("Markdown Outline (*.md)");
    const QString pptmFilter = tr("Macro-Enabled Presentation (*.pptm)"), potmFilter = tr("Macro-Enabled Template (*.potm)"), ppsmFilter = tr("Macro-Enabled Show (*.ppsm)");
    const bool odf = deck::formatOfFileName(from) == deck::FileFormat::Odp;
    QString selected = odf ? odpFilter : deck::isMacroEnabledFileName(from) ? pptmFilter : pptxFilter;
    auto endingOf = [&](const QString &filter) {
        return filter == pptmFilter ? QStringLiteral(".pptm") : filter == potmFilter ? QStringLiteral(".potm") : filter == ppsmFilter ? QStringLiteral(".ppsm") : filter == ppsxFilter ? QStringLiteral(".ppsx") : filter == potxFilter ? QStringLiteral(".potx") : filter == outlineFilter ? QStringLiteral(".md") : filter == odpFilter ? QStringLiteral(".odp") : filter == otpFilter ? QStringLiteral(".otp") : QStringLiteral(".pptx");
    };
    const QString suggested = dir + QLatin1Char('/') + name + endingOf(selected);
    QString path = m_pathChooser ? m_pathChooser(suggested, selected)
                                 : askSavePath(this, tr("Save a Copy"), suggested,
                                               pptxFilter + QStringLiteral(";;") + potxFilter + QStringLiteral(";;") + ppsxFilter + QStringLiteral(";;") + pptmFilter + QStringLiteral(";;") + potmFilter + QStringLiteral(";;") + ppsmFilter + QStringLiteral(";;") + odpFilter + QStringLiteral(";;") + otpFilter + QStringLiteral(";;") + outlineFilter, &selected);
    if (path.isEmpty()) return false;
    if (selected == outlineFilter || path.endsWith(QLatin1String(".md"), Qt::CaseInsensitive)) return saveOutlineCopy(path.endsWith(QLatin1String(".md"), Qt::CaseInsensitive) ? path : path + QStringLiteral(".md"));
    if (!isKnownEnding(path)) path += endingOf(selected);
    return saveTo(path, true);
}

// Whether the presentation came from a file with a macro project, which is kept, never run, and written back only in a macro-enabled kind.
bool DeckWindow::hasMacros() const { return m_ed->doc()->appData.contains(QStringLiteral("macros")); }

// The person is told, once, that a file of a kind that can't hold macros is written without them.
void DeckWindow::noteMacrosLeftOut(const QString &path)
{
    if (!hasMacros() || m_macrosNoted || deck::isMacroEnabledFileName(path)) return;
    m_macrosNoted = true;
    notice(tr("Save"), tr("The macros in this presentation aren't saved, because a .%1 file can't hold them.").arg(QFileInfo(path).suffix().toLower()));
}

bool DeckWindow::saveAsTemplate()
{
    const QString path = askMyTemplatePath(this, m_ed->displayName(), QStringLiteral(".potx"));
    if (path.isEmpty()) return false;
    noteMacrosLeftOut(path);
    m_notes->commit();
    if (m_outline) m_outline->commit();
    m_ed->endTextEdit();
    m_ed->endRemoveBackground(true);
    QString err;
    QStringList skipped, namesProblems;
    // (a template of a presentation that asks for a password asks for it too)
    if (!deck::saveAnyPresentationFile(*m_ed->doc(), path, &err, &skipped, Settings::get().value(QStringLiteral("save/embedFonts"), true).toBool(), m_fileProtected ? m_filePassword : QString(),
                                       privacy::removeOnSave(), &namesProblems)) {
        jp::plainWarning(this, tr("Save as Template"), tr("%1 couldn't save \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    if (!namesProblems.isEmpty()) notice(tr("Save as Template"), privacy::notTakenOutMessage(namesProblems));
    saveTemplateThumbnail(path, deck::slideImage(*m_ed->doc(), &m_ed->cache(), 0, 320));
    statusBar()->showMessage(tr("Saved \"%1\" in My Templates.").arg(QFileInfo(path).completeBaseName()), 5000);
    if (deck::formatOfFileName(path) != deck::FileFormat::Odp) tellOfLeftOut(tr("Save as Template"), QFileInfo(path).fileName(), skipped);
    return true;
}

namespace {

// Options > Save > "Embed fonts in the file": on unless it was turned off.
bool embedFontsOnSave() { return Settings::get().value(QStringLiteral("save/embedFonts"), true).toBool(); }

} // namespace

// What the open document kind would leave out of the presentation: what the writer leaves out (found by writing to memory as a save would, kept until the presentation changes; nothing is put on
// disk), and the mark that it is final. Check Compatibility lists the same.
CompatAnswer DeckWindow::odpFound(bool tmpl)
{
    QString failure;
    const QStringList found = m_lossCache.get(tmpl ? QStringLiteral("otp") : QStringLiteral("odp"), [&] {
        QStringList skipped;
        QString err;
        if (deck::exportOdp(*m_ed->doc(), tmpl, &err, &skipped).isEmpty()) {
            failure = err;
            m_lossCache.bump();   // (a failure is not kept: the next ask works it out again)
            return QStringList();
        }
        // (the file holds the effects with a match here, which come back when it is opened again, motion paths that only move and effects that wait for a click on an object among them, and effects on single paragraphs;
        // custom effects other than that, a path that also turns or fades for one, do not)
        auto comesBack = [](const deck::Anim &a) { return !a.custom() || deck::movesOnly(a); };
        for (const auto &page : m_ed->doc()->pages) {
            const deck::AnimSequence seq = deck::readAnimations(*page, m_ed->doc());
            bool lost = false;
            for (const deck::Anim &a : seq.effects) lost |= !comesBack(a);
            for (const deck::TriggerSeq &t : seq.triggers)
                for (const deck::Anim &a : t.effects) lost |= !comesBack(a);
            if (lost) {
                skipped << tr("some animations (the file keeps them, but they are lost when it is opened here again)");
                break;
            }
        }
        return skipped;
    });
    if (!failure.isEmpty()) return CompatAnswer::failed(failure);
    return found;
}

QStringList DeckWindow::odpLosses(const QString &path)
{
    const bool tmpl = deck::presentationKindOf(path) == deck::PresentationKind::Template;
    return odpFound(tmpl).found + compatFileChoices(tr("presentation"), markedAsFinal(), alwaysOpensReadOnly());
}

namespace {
std::function<QDateTime()> g_saveClock;
QDateTime saveNow() { return g_saveClock ? g_saveClock() : QDateTime::currentDateTime(); }
} // namespace

void DeckWindow::setClockForTests(const std::function<QDateTime()> &clock) { g_saveClock = clock; }

bool DeckWindow::saveTo(const QString &path, bool asCopy)
{
    // A presentation open for reading only is never written over its own file, and a copy is never saved over the file this window has open (it would be the same as saving).
    if (asCopy ? sameFile(path, m_ed->filePath()) : isReadOnly() && sameFile(path, m_ed->filePath())) {
        const QString text = asCopy ? tr("A copy can't be saved over \"%1\". Choose another name.").arg(QFileInfo(path).fileName()) : tr("This presentation is open for reading only. Choose another name for it.");
        if (m_notifier) m_notifier(tr("Save"), text);
        else jp::plainWarning(this, tr("Save"), text);
        return false;
    }
    const bool odf = deck::formatOfFileName(path) == deck::FileFormat::Odp;
    // What was typed in the notes or a slide's text goes into the file.
    m_notes->commit();
    if (m_outline) m_outline->commit();
    m_ed->endTextEdit();
    m_ed->endCrop(true);   // what is written is a step, and a crop still going on is not yet
    m_ed->endRemoveBackground(true);   // (so is Remove Background, with its last stroke in)
    // What an .odp file can't hold is said before anything is written, with the choice of a .pptx beside it (the list is what the writer itself leaves out).
    if (odf && (lossyStandInSet() || !m_notifier)) {
        const QStringList lost = lossyAskedNotAgain(path) ? QStringList() : odpLosses(path);
        const bool tmpl = deck::presentationKindOf(path) == deck::PresentationKind::Template;
        const LossyChoice choice = askLossy(this, {path, tr("presentation"), QStringLiteral(".") + QFileInfo(path).suffix().toLower(), tmpl ? QStringLiteral(".potx") : QStringLiteral(".pptx"), lost});
        if (choice == LossyChoice::Cancel) return false;
        if (choice == LossyChoice::SaveOwnFormat) return saveTo(lossyOwnFormatPath(path, tmpl ? QStringLiteral(".potx") : QStringLiteral(".pptx")), asCopy);
    }
    // Options > Save > Remove personal information: the names are taken out of the bytes that are written (the properties and the comments); the open presentation is not changed.
    const bool namesOut = privacy::removeOnSave();
    QStringList namesProblems;
    Document *doc = m_ed->doc();
    // The mark that a presentation is final is a property a .odp file does not keep: it was said in the list before, and the file is saved without it.
    if (odf && markedAsFinal() && !asCopy) doc->props.custom = office::withMarkAsFinal(doc->props.custom, false);
    if (odf && alwaysOpensReadOnly() && !asCopy) doc->props.custom = office::withAlwaysOpenReadOnly(doc->props.custom, false);
    // (a copy has the time and the author a save gives, and the presentation open here keeps its own)
    const QDateTime modifiedBefore = doc->props.modified;
    const QDateTime createdBefore = doc->props.created;
    const QString authorBefore = doc->props.author;
    const auto restoreProperties = qScopeGuard([&] {
        if (asCopy) {
            doc->props.created = createdBefore;
            doc->props.modified = modifiedBefore;
            doc->props.author = authorBefore;
        }
    });
    doc->props.modified = saveNow();
    // (a presentation with no created date is given one at its first save, and every later save writes that one)
    if (!doc->props.created.isValid()) doc->props.created = doc->props.modified;
    if (doc->props.author.isEmpty() && !m_personalInfoRemoved) doc->props.author = Settings::get().userName();
    // A field that shows the file's name is written, as the words it shows, with the name this save gives; the open presentation keeps its own unless the save succeeds as itself.
    const QString fileBefore = doc->fieldFilePath;
    doc->fieldFilePath = path;
    bool keepsPath = false;
    const auto restorePath = qScopeGuard([&] {
        if (!keepsPath) doc->fieldFilePath = fileBefore;
    });
    // The macros are kept only in a file of a macro-enabled kind: any other is saved without them, and the person is told once.
    noteMacrosLeftOut(path);
    QString err;
    QStringList skipped;
    if (!backupBeforeSave(this, path, m_fileProtected ? m_filePassword : QString())) return false;
    if (!deck::saveAnyPresentationFile(*doc, path, &err, &skipped, embedFontsOnSave(), m_fileProtected ? m_filePassword : QString(), namesOut, &namesProblems)) {
        jp::plainWarning(this, tr("Save"), tr("%1 couldn't save \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    if (!namesProblems.isEmpty()) notice(tr("Save"), privacy::notTakenOutMessage(namesProblems));
    if (asCopy) {
        if (keepInRecent(path)) Settings::get().addRecentFile(path);
        telemetry::count(QStringLiteral("file.save.") + fileKind(path));
        statusBar()->showMessage(tr("Saved a copy as %1").arg(QFileInfo(path).fileName()), 4000);
        if (deck::formatOfFileName(path) != deck::FileFormat::Odp) tellOfLeftOut(tr("Save a Copy"), QFileInfo(path).fileName(), skipped);
        return true;
    }
    keepsPath = true;
    m_ed->setFilePath(path);
    m_ed->markSaved();
    if (isReadOnly()) setReadOnly(false);
    // (the versions kept follow the password the file has now)
    if (m_versions.follow(path, QStringLiteral(".pptx"), m_fileProtected ? m_filePassword : QString()) > 0)
        notice(tr("Version History"), tr("Some versions kept before couldn't be given the new password, and stay as they were."), true);
    m_recoveredFrom.clear();
    m_templatePath = deck::presentationKindOf(path) == deck::PresentationKind::Template ? path : QString();
    noteSaved(path);   // (a file whose editing was enabled loses its download mark)
    if (keepInRecent(path)) Settings::get().addRecentFile(path);
    telemetry::count(QStringLiteral("file.save.") + fileKind(path));
    updateTitle();
    if (skipped.isEmpty()) statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()), 4000);
    else if (deck::formatOfFileName(path) == deck::FileFormat::Odp) statusBar()->showMessage(tr("Saved %1. Left out, as this kind of file can't hold it: %2").arg(QFileInfo(path).fileName(), skipped.join(QLatin1Char(' '))), 15000);
    else statusBar()->showMessage(tr("Saved %1, but %n object(s) can't be saved in this kind of file yet.", nullptr, int(skipped.size())).arg(QFileInfo(path).fileName()), 8000);
    if (deck::formatOfFileName(path) != deck::FileFormat::Odp) tellOfLeftOut(tr("Save"), QFileInfo(path).fileName(), skipped);
    return true;
}

void DeckWindow::autoRecover() { makeRecoveryCopy(false); }

// With `now` the copy is made and written before this returns (a recovered presentation, whose old copy goes once this window has one of its own).
void DeckWindow::makeRecoveryCopy(bool now)
{
    // Options may have changed the interval since the timer started.
    const int ms = std::max(1, Settings::get().autoRecoverMinutes()) * 60 * 1000;
    if (m_recoverTimer.interval() != ms) m_recoverTimer.start(ms);
    m_notes->commit();
    if (m_outline) m_outline->commit();
    m_ed->flushTyping();
    if (!m_ed->isModified()) return;
    // A presentation protected with a password is never written out in the clear: no copy is kept for it, and the person is told.
    if (m_fileProtected) {
        // (a copy written before the presentation was protected holds its text in the clear: it goes)
        dropRecoveryCopy();
        if (!m_protectionNoted) {
            m_protectionNoted = true;
            statusBar()->showMessage(tr("This presentation is protected with a password, so no recovery copy is kept of it. Save it to keep your work."), 10000);
        }
        return;
    }
    // One copy at a time: a tick that comes while one is being made is skipped.
    if (m_recoveryWriter.busy()) return;
    // Named for the presentation as it is now (Save As moves it).
    const QString copy = recovery::copyPath(m_ed->filePath(), m_ed->displayName(), m_serial);
    const QString source = m_ed->filePath().isEmpty() ? m_recoveredFrom : m_ed->filePath();
    const QString title = m_ed->displayName();
    // What the file is made from is taken here, where nothing can change meanwhile; the thread makes the presentation of it again, and writes it.
    const auto snapshot = std::make_shared<deck::ExportSnapshot>(deck::snapshotForExport(*m_ed->doc()));
    const bool embedFonts = embedFontsOnSave();
    const std::function<void()> hook = m_recoveryHook;
    // (a recovery copy keeps the macro project too, so that a recovered presentation still has it; only this program reads the copy)
    const bool macros = hasMacros();
    auto make = [snapshot, copy, embedFonts, hook, macros](QString *error, const std::function<bool()> &cancelled) {
        if (hook) hook();
        if (cancelled()) return QByteArray();
        return deck::exportSnapshot(*snapshot, error, deck::kindOfFileName(copy), embedFonts, macros);
    };
    if (now) {
        QString error;
        if (m_recoveryWriter.writeNow(make, copy, source, title, &error)) {
            const QString older = m_recoveryCopy;
            m_recoveryCopy = copy;
            if (!older.isEmpty() && older != copy) recovery::remove(older);
        }
        return;
    }
    m_recoveryWriter.start(make, copy, source, title, [this](bool ok, const QString &made, const QString &) {
        if (!ok) return;
        const QString older = m_recoveryCopy;   // (kept until the new copy is written)
        m_recoveryCopy = made;
        if (!older.isEmpty() && older != made) recovery::remove(older);
    });
}

void DeckWindow::dropRecoveryCopy()
{
    m_recoveryWriter.cancel();   // (a copy being made is not written, and one that was is removed)
    recovery::remove(m_recoveryCopy);
    m_recoveryCopy.clear();
}

void DeckWindow::offerRecovery(bool askIfNone)
{
    const QVector<recovery::Recovered> found = recovery::orphans();
    if (found.isEmpty()) {
        if (askIfNone) jp::plainInformation(this, tr("Recover Unsaved Work"), tr("There's no unsaved work to recover."));
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Recover Unsaved Work"));
    auto *v = new QVBoxLayout(&dlg);
    auto *intro = plainLabel(new QLabel(tr("%1 didn't close normally, and saved copies of your unsaved work. Choose which to open; you can save each one where you like.").arg(appInfo().name), &dlg));
    intro->setWordWrap(true);
    v->addWidget(intro);
    auto *list = new QListWidget(&dlg);
    list->setAccessibleName(tr("Recovered presentations"));
    const QLocale loc;
    for (const auto &r : found) {
        const QString where = r.source.isEmpty() ? tr("never saved") : QDir::toNativeSeparators(r.source);
        auto *it = new QListWidgetItem(tr("%1\n%2, saved %3").arg(r.title, where, loc.toString(r.saved, QLocale::ShortFormat)), list);
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(Qt::Checked);
        it->setIcon(icon(QStringLiteral("life-buoy")));
    }
    list->setMinimumSize(480, 180);
    v->addWidget(list);
    auto *buttons = new jp::ButtonBox(&dlg);
    QPushButton *open = buttons->addButton(tr("Open"), QDialogButtonBox::AcceptRole);
    QPushButton *del = buttons->addButton(tr("Delete"), QDialogButtonBox::DestructiveRole);
    buttons->addButton(tr("Not Now"), QDialogButtonBox::RejectRole);
    v->addWidget(buttons);
    open->setDefault(true);
    int choice = 0;
    connect(open, &QPushButton::clicked, &dlg, [&] { choice = 1; dlg.accept(); });
    connect(del, &QPushButton::clicked, &dlg, [&] {
        if (jp::plainQuestion(&dlg, tr("Delete"), tr("Delete the checked copies? Their unsaved work can't be brought back.")) != QMessageBox::Yes)
            return;
        choice = 2;
        dlg.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;
    for (int i = 0; i < found.size(); ++i) {
        if (list->item(i)->checkState() != Qt::Checked) continue;
        const recovery::Recovered &r = found[i];
        if (choice == 2) {
            recovery::discard(r);
            continue;
        }
        QString err;
        if (!openRecovered(r, &err))
            jp::plainWarning(this, tr("Recover Unsaved Work"), tr("%1 can't open the copy of \"%2\".\n%3").arg(appInfo().name, r.title, err));
    }
}

DeckWindow *DeckWindow::openRecovered(const recovery::Recovered &r, QString *error)
{
    QByteArray bytes;
    {
        // Closed before the old copy is discarded below: Windows can't delete an open file.
        QFile copy(r.file);
        if (!copy.open(QIODevice::ReadOnly)) {
            if (error) *error = copy.errorString();
            return nullptr;
        }
        bytes = copy.readAll();
    }
    std::unique_ptr<Document> doc = deck::importPresentation(bytes, error);
    if (!doc) return nullptr;
    DeckWindow *target = this;
    if (!m_ed->filePath().isEmpty() || m_ed->isModified()) {
        target = new DeckWindow();
        target->setAttribute(Qt::WA_DeleteOnClose);
        target->show();
    }
    target->m_ed->endTextEdit();
    target->m_ed->setDocument(std::move(doc));
    target->m_ed->setUntitledName(r.title);
    target->m_recoveredFrom = r.source;
    target->m_ed->markUnsaved();
    target->m_canvas->zoomToFit(Canvas::Fit::WholePage);
    target->updateTitle();
    // This run keeps its own copy before the old one goes.
    target->makeRecoveryCopy(true);
    if (!target->m_recoveryCopy.isEmpty()) recovery::discard(r);
    return target;
}

} // namespace jp
