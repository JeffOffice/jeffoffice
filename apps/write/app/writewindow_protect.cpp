// JeffWrite's Review tab: Track Changes Options, Lock Tracking, and Restrict Editing (the document's protection), and how a protected document is held.

#include "app/writewindow.h"

#include "app/homedialogs.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "core/permmake.h"
#include "core/reviewops.h"

#include "core/appinfo.h"
#include "office/package.h"

#include <QAction>
#include <QApplication>
#include <QEventLoop>
#include <QFileInfo>
#include <QProgressDialog>
#include <QThread>
#include <QTimer>
#include <atomic>
#include <QStatusBar>

namespace jp {

namespace {

// The commands a document protected for comments only still lets be used, besides those a read-only document has.
bool allowedWithComments(const QString &id)
{
    static const QSet<QString> ids = {QStringLiteral("review.newComment"), QStringLiteral("review.deleteComment"), QStringLiteral("review.replyComment"), QStringLiteral("review.resolveComment"),
                                      QStringLiteral("review.show.comments"), QStringLiteral("review.deleteAllComments"), QStringLiteral("review.deleteShownComments")};
    return ids.contains(id);
}

} // namespace

bool WriteWindow::protectionAllows(const QString &id) const
{
    // The boxes that stop a protection are always there to be used in a window it holds read only.
    if (m_readOnlyByProtection && (id == QLatin1String("review.restrictEditing") || id == QLatin1String("review.lockTracking"))) return true;
    return m_protectKind == QLatin1String("comments") && allowedWithComments(id);
}

// Whether a command that a document protected for forms holds is let run: Undo, Redo, Cut, and the pastes (the view judges the place each changes), Repeat (it checks the command it does again, where it
// acts now), and every command that changes only the selection or the caret's place (formatting, paragraphs, styles applied to the selection, lists, indents, alignment, breaks, symbols, pictures,
// shapes, tables, and the like), when the caret and the whole selection are in text the protection leaves out. Refused by their nature, since they change the document as a whole or text that is
// closed: modifying, creating, or managing styles, the page setup and the headers and footers, the commands for the whole document (accept or reject all, update all fields, replace fonts, the
// bibliography, the table of contents, the index), and any command whose target is not the selection (moving paragraphs, notes, comments, content controls, the painter that acts at a later click).
bool WriteWindow::formsAllows(const QString &id) const
{
    if (!m_view || !(formsHeld() || (partsHeld() && m_view->hasOpenParts()))) return false;
    if (id == QLatin1String("edit.undo") || id == QLatin1String("edit.redo") || id == QLatin1String("edit.cut") || id.startsWith(QLatin1String("edit.paste"))) return true;
    static const char *const refused[] = {"fmt.fontDialog", "fmt.stopHighlighting", "para.dialog", "style.inspector", "style.inspectorPane", "style.manage", "style.modify", "style.new", "style.pane",
                                          "style.update", "list.define", "list.setValue", "outline.moveUp", "outline.moveDown", "outline.collapse", "outline.expand", "outline.close", "outline.level",
                                          "outline.firstLineOnly", "outline.showFormatting", "insert.cover.", "insert.control.", "insert.header", "insert.footer", "insert.manageBlocks", "insert.saveBlock",
                                          "insert.ready.save", "insert.textBox.save", "insert.object.page", "insert.object.range", "insert.worksheet", "layout.sectionBreak"};
    for (const char *prefix : refused)
        if (id.startsWith(QLatin1String(prefix))) return false;
    static const char *const prefixes[] = {"picture.", "shape.", "table.", "arrange.", "insert.picture", "insert.icons", "insert.table", "insert.ready.", "insert.textBox", "insert.shape",
                                           "fmt.", "para.", "style.", "list.", "outline.", "fields.lock", "fields.unlock", "fields.unlink", "fields.toggleCode", "layout.columnBreak", "insert.pageBreak",
                                           "insert.blankPage", "insert.special.", "insert.symbol", "insert.dateTime", "insert.hyperlink", "insert.removeHyperlink", "insert.bookmark", "insert.dropCap.",
                                           "insert.textFromFile", "insert.equation", "insert.expandShortcut", "insert.convertTextToTable", "insert.barcode", "insert.field", "insert.object.chart",
                                           "edit.replace", "edit.copyFormat", "edit.pasteFormat", "refs.crossReference", "review.language", "review.noProof", "symbol.insert:"};
    // (edit.replace is not "edit.replaceFonts": that one changes the fonts of the whole document.)
    if (id == QLatin1String("edit.replaceFonts")) return false;
    if (partsHeld()) {
        // (In a document that leaves parts open, a command that changes a table or whole paragraphs must find all of them open: a part may be a few words of a paragraph or of one cell.)
        if (id.startsWith(QLatin1String("table.")) || id == QLatin1String("insert.convertTextToTable")) return !m_view->editsBlockedAtTable();
        static const char *const paragraphLevel[] = {"para.", "fmt.align", "fmt.justify", "fmt.clear", "style.", "list.", "outline.", "insert.dropCap.", "edit.copyFormat", "edit.pasteFormat"};
        for (const char *prefix : paragraphLevel)
            if (id.startsWith(QLatin1String(prefix))) return !m_view->editsBlockedAtParagraphs();
    }
    for (const char *prefix : prefixes)
        if (id.startsWith(QLatin1String(prefix))) return !m_view->editsBlockedAtSelection();
    return false;
}

namespace {

// The check of a password against the protection's hash, which takes a moment for a file that asks for many rounds: done in a thread of its own, with a box that can be canceled when it takes long.
office::wml::PasswordCheck checkWithProgress(QWidget *parent, const office::wml::DocumentProtection &protection, const QString &password)
{
    std::atomic<bool> cancel{false};
    office::wml::PasswordCheck result = office::wml::PasswordCheck::Canceled;
    QThread *worker = QThread::create([&] { result = office::wml::checkDocumentPassword(protection, password, &cancel); });
    QProgressDialog box(QCoreApplication::translate("jp::WriteWindow", "Checking the password…"), QCoreApplication::translate("jp::WriteWindow", "Cancel"), 0, 0, parent);
    box.setWindowModality(Qt::WindowModal);
    box.setMinimumDuration(300);
    QObject::connect(&box, &QProgressDialog::canceled, &box, [&] { cancel = true; });
    QEventLoop loop;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        if (worker->isFinished()) loop.quit();
    });
    worker->start();
    poll.start(15);
    loop.exec();
    worker->wait();
    delete worker;
    return result;
}

} // namespace

void WriteWindow::createProtectActions()
{
    mk("review.trackOptions", tr("Change Tracking Options…"), "settings", QKeySequence(), [this] {
        QString name = Settings::get().userName(), initials = Settings::get().value(QStringLiteral("user/initials")).toString();
        tp::RevisionMarkup markup = tp::revisionMarkup();
        if (!write::trackOptionsDialog(this, &name, &initials, &markup)) return;
        applyRevisionMarkup(markup);
        Settings::get().setValue(QStringLiteral("user/name"), name);
        Settings::get().setValue(QStringLiteral("user/initials"), initials);
        if (m_doc) m_doc->setReviewer(Settings::get().userName(), initials);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("review.compare", tr("Compare…"), "git-compare-arrows", QKeySequence(), [this] {
        if (!m_doc) return;
        QString path;
        write::CompareOptions options;
        options.author = Settings::get().userName();
        if (!write::compareDialog(this, &path, &options)) return;
        compareWith(path, options);
    });
    mk("review.lockTracking", tr("Lock Tracking…"), "lock", QKeySequence(), [this] { restrictEditing(true); });
    mk("review.restrictEditing", tr("Restrict Editing…"), "shield", QKeySequence(), [this] { restrictEditing(false); });
}

int WriteWindow::compareWith(const QString &revisedPath, const write::CompareOptions &options)
{
    if (!m_doc) return -1;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QByteArray bytes;
    QString err;
    std::unique_ptr<write::WriteDoc> revised;
    if (office::readWholeFile(revisedPath, &bytes, &err) && !bytes.isEmpty()) revised = write::WriteDoc::fromFile(bytes, &err, nullptr);
    std::unique_ptr<write::WriteDoc> result;
    int changes = 0;
    QString note;
    bool canceled = false;
    if (revised) {
        QProgressDialog box(tr("Comparing…"), tr("Cancel"), 0, 100, this);
        box.setWindowModality(Qt::WindowModal);
        box.setMinimumDuration(400);
        box.setAutoClose(false);
        box.setAutoReset(false);
        result = write::compareDocuments(*m_doc, *revised, options, &changes, &err, [&](int done, int total) {
            box.setValue(total > 0 ? std::min(99, done * 100 / total) : 0);
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::ExcludeSocketNotifiers);
            if (box.wasCanceled()) canceled = true;
            return !canceled;
        }, &note);
        box.reset();
    }
    QApplication::restoreOverrideCursor();
    if (canceled) {
        statusBar()->showMessage(tr("Compare was canceled."), 5000);
        return -1;
    }
    if (!result) {
        notice(tr("Compare"), tr("\"%1\" can't be compared.\n%2").arg(QFileInfo(revisedPath).fileName(), err), true);
        return -1;
    }
    auto *target = new WriteWindow();
    target->setAttribute(Qt::WA_DeleteOnClose);
    target->show();
    target->m_untitled = tr("Compare of %1 and %2").arg(displayName(), QFileInfo(revisedPath).completeBaseName());
    target->setDocument(std::move(result), QString());
    target->m_doc->setModified(true);
    const QString found = changes == 1 ? tr("1 change found.") : tr("%1 changes found.").arg(changes);
    target->statusBar()->showMessage(note.isEmpty() ? found : found + QLatin1Char(' ') + note, note.isEmpty() ? 8000 : 15000);
    return changes;
}

void WriteWindow::restrictEditing(bool lockTracking)
{
    if (!m_doc) return;
    const std::optional<office::wml::DocumentProtection> now = m_doc->protection();
    const bool enforced = now && now->enforced;
    QString edit, password;
    const int answer = write::restrictEditingDialog(this, enforced, now ? now->edit : QString(), now && now->hasPassword(), lockTracking, &edit, &password, [this](bool make) {
        QTextCursor c = m_view->cursor();
        const QString why = make ? write::makeOpenPart(*m_doc, c) : write::removeOpenPart(*m_doc, c);
        if (why.isEmpty()) m_view->setCursor(c);
        return why;
    });
    if (answer == 1) {
        m_doc->setProtection(office::wml::makeDocumentProtection(edit, password));
        statusBar()->showMessage(tr("Protection is on."), 5000);
    } else if (answer == 2) {
        const office::wml::PasswordCheck check = now->hasPassword() && password.isEmpty() ? office::wml::PasswordCheck::Wrong : checkWithProgress(this, *now, password);
        if (check == office::wml::PasswordCheck::Canceled) return;
        if (check == office::wml::PasswordCheck::Unsupported) {
            statusBar()->showMessage(tr("This document's password uses a form %1 can't check, so the protection can't be stopped here.").arg(appInfo().name), 9000);
            return;
        }
        if (check == office::wml::PasswordCheck::Wrong) {
            statusBar()->showMessage(password.isEmpty() ? tr("Type the password to stop the protection.") : tr("That is not the password."), 6000);
            return;
        }
        m_doc->setProtection(std::nullopt);
        statusBar()->showMessage(tr("Protection is off."), 5000);
    } else {
        return;
    }
    applyProtection();
    m_view->setFocus(Qt::OtherFocusReason);
}

// A protected document is held as its protection says: read only, only comments, or with tracking locked on.
void WriteWindow::applyProtection()
{
    const std::optional<office::wml::DocumentProtection> p = m_doc ? m_doc->protection() : std::nullopt;
    const QString kind = p && p->enforced ? p->edit : QString();
    const bool holds = kind == QLatin1String("readOnly") || kind == QLatin1String("comments") || kind == QLatin1String("forms");
    const QString wasKind = m_protectKind;
    m_protectKind = holds || kind == QLatin1String("trackedChanges") ? kind : QString();
    if (holds && !m_readOnlyOwn) {
        m_readOnlyByProtection = true;
        setReadOnlyWhy(ReadOnlyWhy::Protected);
        setReadOnly(true);
    } else if (!holds && m_readOnlyByProtection) {
        m_readOnlyByProtection = false;
        setReadOnly(false);
    }
    m_view->setFormsOnly(kind == QLatin1String("forms"));
    m_view->setPartsOpen(partsHeld());
    m_view->setPartsShaded(kind.isEmpty());
    if (kind == QLatin1String("trackedChanges") && m_doc && wasKind != kind) m_doc->discardRedo();   // (a step taken back untracked is not done again under tracking)
    if (kind == QLatin1String("trackedChanges") && m_doc && !m_doc->trackChanges()) m_doc->setTrackChanges(true);
    refreshReviewUi();
    if (kind != m_titledKind) updateTitle();
    m_titledKind = kind;
}

} // namespace jp
