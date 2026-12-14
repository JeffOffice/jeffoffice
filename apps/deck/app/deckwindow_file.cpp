// Opening presentation files in JeffDeck's window.

#include "io/pptxreview.h"
#include "app/deckcanvas.h"
#include "app/deckwindow.h"

#include "app/editor.h"
#include "app/notespane.h"
#include "app/outlineview.h"
#include "app/settings.h"
#include "app/telemetry.h"
#include "canvas/canvas.h"
#include "core/appinfo.h"
#include "io/odpimport.h"
#include "io/pptimport.h"
#include "io/pptsalvage.h"
#include "io/pptximport.h"
#include "io/presentationfile.h"
#include "app/passworddialogs.h"
#include "io/crypto.h"
#include "office/package.h"
#include "office/repair.h"

#include <QApplication>
#include <QFile>
#include <QStatusBar>
#include <QFileDialog>
#include <QStandardPaths>
#include <QFileInfo>
#include <QMessageBox>
#include "app/plaintext.h"
#include "app/trust.h"
#include "io/outlineimport.h"

namespace jp {

QString DeckWindow::fileKind(const QString &path)
{
    static const QStringList kinds = {QStringLiteral("pptx"), QStringLiteral("potx"), QStringLiteral("ppsx"), QStringLiteral("pptm"), QStringLiteral("potm"), QStringLiteral("ppsm"), QStringLiteral("ppt"),
                                      QStringLiteral("pot"), QStringLiteral("pps"), QStringLiteral("odp"), QStringLiteral("otp")};
    const QString ending = QFileInfo(path).suffix().toLower();
    return kinds.contains(ending) ? ending : QStringLiteral("other");
}

void DeckWindow::browseAndOpen(OpenHow how)
{
    const QString p = QFileDialog::getOpenFileName(this, openHowText(how), openFolder(),
                                                   tr("Presentations (*.pptx *.pptm *.potx *.potm *.ppsx *.ppsm *.ppt *.pps *.pot *.odp *.otp)") + QStringLiteral(";;") + tr("Outlines (*.txt *.text *.md *.markdown *.rtf *.docx)") + QStringLiteral(";;") + tr("All Files (*)"));
    if (p.isEmpty()) return;
    Settings::get().setValue("dirs/open", QFileInfo(p).absolutePath());
    openFile(p, how);
}

void DeckWindow::setReadOnly(bool on)
{
    AppWindow::setReadOnly(on);
    m_ed->setReadOnly(on || m_reading);   // (Reading View keeps the editor from changing the slides)
    if (m_notes) m_notes->setReadOnly(on);
    if (m_outline) m_outline->setReadOnly(on);
    if (m_formatPane) m_formatPane->setEnabled(!on);   // (its boxes change the slide: a presentation open for reading only is not changed by them)
    // The commands that change the document are turned off (and refused if something still runs one).
    for (const QString &id : actionIds())
        if (QAction *a = act(id); a && !commandAllowedReadOnly(id)) a->setEnabled(!on);
    if (!on) updateReviewActions();   // (the commands of Compare are on only when there is a change to act on)
    updateTitle();
}

bool DeckWindow::openFile(const QString &path, OpenHow how)
{
    // A file from the internet or another computer opens for reading first (Options > Security); a template is not opened for reading, it makes a new presentation.
    bool heldBack = false;
    how = openHowForTemplate(path, how);   // (a template is the start of a new presentation that has no file yet: Save asks for a name, and the template is never written over)
    if (deck::presentationKindOf(path) != deck::PresentationKind::Template) how = trust::openHowFor(path, how, &heldBack);
    QString notes;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    office::RepairReport repair;
    const bool repairing = how == OpenHow::Repair;
    std::unique_ptr<Document> doc;
    QString openedWith;   // the password a protected presentation was opened with
    bool wasProtected = false, cancelledAsking = false;
    // A text, Markdown, rich text, or .docx outline opens as a new presentation of its slides (never written over: Save asks for a name).
    const bool outlineFile = !repairing && deck::isOutlineFileName(path);
    if (outlineFile) {
        // (read on a thread of its own, with no loop of this window's running: the new presentation is made when the read ends, and not at all when this window is closed first)
        QApplication::restoreOverrideCursor();
        readOutlineAsync(path, [this, path, how](bool ok, deck::Outline &outline, const QString &why) { finishOutlineOpen(path, how, ok, outline, why); });
        return true;
    } else if (repairing) {
        // Open and Repair: what can be read of a damaged package is made into a package that opens, and what was left out is said.
        QByteArray bytes;
        if (office::readWholeFile(path, &bytes, &notes)) {
            if (bytes.startsWith(QByteArray::fromHex("D0CF11E0A1B11AE1"))) {
                // an old binary presentation (or a package protected with a password, which is refused): its streams are found again
                QStringList said;
                const QByteArray fixed = deck::salvagePresentation(bytes, &said, &notes);
                if (!fixed.isEmpty()) {
                    QString readNotes;
                    doc = deck::importBinaryPresentation(fixed, &readNotes);
                    if (!doc) notes = readNotes;
                    else repair.notes = said + (readNotes.isEmpty() ? QStringList() : readNotes.split(QLatin1Char('\n')));
                }
            } else {
                const QByteArray fixed = office::repairPackage(bytes, &notes, &repair);
                if (!fixed.isEmpty()) {
                    deck::ReviewOpenScope own;
                    doc = deck::importPresentation(fixed, &notes);
                }
            }
        }
    } else {
        // A presentation protected with a password is a compound file holding the package: it is opened with the password, asked for as often as it takes (an old binary presentation is
        // a compound file too, and is read as one below).
        bool handled = false;
        QFile probe(path);
        const bool compound = probe.open(QIODevice::ReadOnly) && probe.read(8) == QByteArray::fromHex("D0CF11E0A1B11AE1");
        probe.close();
        QByteArray bytes;
        // (an open document presentation protected with a password is a zip whose parts are enciphered: it is unlocked the same way)
        const bool odf = !compound && deck::formatOfFileName(path) == deck::FileFormat::Odp;
        if ((compound || odf) && office::readWholeFile(path, &bytes, &notes)) {
            QApplication::restoreOverrideCursor();
            const PackageUnlock unlocked = unlockProtectedPackage(this, QFileInfo(path).fileName(), &bytes, &openedWith, &wasProtected, &notes);
            QApplication::setOverrideCursor(Qt::WaitCursor);
            if (unlocked == PackageUnlock::WindowGone) {
                // (this window is deleted: nothing of it is touched from here)
                QApplication::restoreOverrideCursor();
                crypto::wipe(openedWith);
                return false;
            }
            if (unlocked == PackageUnlock::Cancelled) {
                cancelledAsking = true;
                handled = true;
            } else if (unlocked == PackageUnlock::Failed) {
                handled = true;
            } else if (odf) {
                if (wasProtected) {
                    QStringList skipped;
                    QString why;
                    {
                        deck::ReviewOpenScope own;
                        doc = deck::importOdp(bytes, &why, &skipped);
                    }
                    notes = doc ? skipped.join(QLatin1Char('\n')) : why;
                    handled = true;
                }
            } else if (wasProtected && !bytes.startsWith("PK")) {
                // (an old binary presentation that was protected: its streams are plain now, and it is read as one)
                doc = deck::importBinaryPresentation(bytes, &notes);
                handled = true;
            } else if (bytes.startsWith("PK")) {
                // (a package: one with the password every program knows opens without a question, and is not one that asks for a password)
                {
                    deck::ReviewOpenScope own;
                    doc = deck::importPresentation(bytes, &notes);
                }
                handled = true;
            }
        }
        if (!handled) {
            notes.clear();
            deck::ReviewOpenScope own;
            doc = deck::importAnyPresentationFile(path, &notes);
        }
    }
    QApplication::restoreOverrideCursor();
    const QString name = QFileInfo(path).fileName();
    if (!doc) {
        crypto::wipe(openedWith);
        if (cancelledAsking) return false;
        const QString text = tr("%1 can't open \"%2\".\n%3").arg(appInfo().name, name, notes);
        if (m_notifier) m_notifier(tr("Open"), text);   // (a run with nobody at the window, a screenshot, says it instead of waiting on a box)
        else jp::plainWarning(this, tr("Open"), text);
        return false;
    }
    // A new presentation nobody has touched gives way; any other stays.
    m_notes->commit();
    if (m_outline) m_outline->commit();
    DeckWindow *target = this;
    if (m_ed->isModified() || !m_ed->filePath().isEmpty() || how == OpenHow::NewWindow) {
        target = new DeckWindow();
        target->setAttribute(Qt::WA_DeleteOnClose);
        target->show();
    }
    target->m_ed->endTextEdit();
    const bool copy = how == OpenHow::Copy || repairing;   // (a repaired presentation is not the file it was repaired from: Save asks for a name)
    target->setReadOnly(false);
    if (copy) {
        // The file's contents as a new presentation that has no file yet (Save asks where); the file is never written.
        target->m_ed->setDocument(std::move(doc));
        target->m_ed->setUntitledName((repairing ? tr("Repaired %1") : tr("Copy of %1")).arg(QFileInfo(path).completeBaseName()));
        target->m_ed->markUnsaved();
        // (a template is named as the source: Save As suggests a presentation beside it, of the kind its family writes, and never the template's own kind)
        if (isTemplateFileName(path)) target->m_recoveredFrom = path;
        // (a copy of a protected presentation is protected too)
        target->m_fileProtected = wasProtected;
        if (wasProtected) target->m_filePassword = openedWith;
        target->m_versions.reset(wasProtected ? openedWith : QString());
        target->updateTitle();
    } else {
        target->m_ed->setDocument(std::move(doc), path);
        target->m_fileProtected = wasProtected;
        if (wasProtected) target->m_filePassword = openedWith;
        target->m_versions.reset(wasProtected ? openedWith : QString());
        if (how == OpenHow::ReadOnly) {
            target->setReadOnlyWhy(ReadOnlyWhy::Chosen);
            target->setReadOnly(true);
            if (heldBack) target->showHeldBack(path);
        }
        // A presentation marked as final opens for reading only (the Info page lets it be edited again).
        else if (how == OpenHow::Normal && target->markedAsFinal() && deck::presentationKindOf(path) != deck::PresentationKind::Template) {
            target->setReadOnlyWhy(ReadOnlyWhy::Final);
            target->setReadOnly(true);
            target->statusBar()->showMessage(tr("Marked as final: this presentation is open for reading only. Open File > Info and choose Marked as Final to edit it."), 12000);
        }
        // A presentation set to always open for reading only does (the Info page lets it be edited).
        else if (how == OpenHow::Normal && target->alwaysOpensReadOnly() && deck::presentationKindOf(path) != deck::PresentationKind::Template) {
            target->setReadOnlyWhy(ReadOnlyWhy::ByChoice);
            target->setReadOnly(true);
            target->m_readOnlyByChoice = true;
            target->statusBar()->showMessage(tr("This presentation is open for reading only, as you chose. Open File > Info and choose Always Opens Read-Only to edit it."), 12000);
        }
    }
    crypto::wipe(openedWith);
    // The panes follow the new presentation (documentReplaced); its slides may be another size.
    target->m_canvas->zoomToFit(Canvas::Fit::WholePage);
    if (keepInRecent(path)) Settings::get().addRecentFile(path);
    telemetry::count(QStringLiteral("file.open.") + fileKind(path));
    hideFileScreen();
    if (repairing) {
        const QString text = tr("\"%1\" was opened as a repaired copy. Save it under a name of its own.\n\n%2").arg(name, office::repairSummary(repair));
        if (m_notifier) m_notifier(tr("Open and Repair"), text);
        else jp::plainInformation(target, tr("Open and Repair"), text);
    }
    if (!notes.isEmpty()) {
        const QString text = tr("Some of \"%1\" couldn't be read and was left out.\n\n%2").arg(name, notes);
        if (m_notifier) m_notifier(tr("Open"), text);
        else jp::plainWarning(target, tr("Open"), text);
    }
    return true;
}

} // namespace jp
