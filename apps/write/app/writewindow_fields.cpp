// Fields and references: Update Field (F9), Unlink (Ctrl+Shift+F9), Lock and Unlock (Ctrl+F11 and Ctrl+Shift+F11), Insert Field, Bookmark, Cross-reference, the table of contents (Insert,
// Update, Remove), and Next and Previous Footnote. The work on the document is core/fieldops.h, core/refops.h, and core/tocops.h.

#include "app/writewindow.h"

#include "app/pageview.h"
#include "app/writedialogs.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/mergeops.h"
#include "core/linkops.h"
#include "core/refops.h"
#include "core/tocops.h"

#include <QAction>
#include <QLocale>
#include <QMenu>
#include <QStatusBar>

namespace jp {

namespace {

// Whether fields can be worked on here: in the text (a header, a footer, or a note has its own fields, which the pages answer).
bool inText(const write::PageView *view) { return view && !view->inHeaderFooter() && !view->inNote(); }

// Whether the caret is in a header or a footer: Update Field works there on the formulas of a table (the other fields of a header are the pages' own).
bool inHeaderOrFooter(const write::PageView *view) { return view && view->inHeaderFooter() && !view->inNote(); }

} // namespace

void WriteWindow::updateFieldsNow()
{
    if (!m_doc || !(inText(m_view) || inHeaderOrFooter(m_view))) return;
    QTextCursor c = m_view->cursor();
    if (!inText(m_view)) {
        const write::UpdateReport r = write::updateFieldsAt(*m_doc, c);
        statusBar()->showMessage(r.found == 0 ? tr("There is no field here to update. Select text, or press Ctrl+A first, to update every field in it.") : tr("Fields updated: %1.").arg(r.changed), 5000);
        return;
    }
    // F9 in a table of contents (with nothing selected) asks what to update.
    if (!c.hasSelection()) {
        const write::StoryScan scan = write::scanStory(m_doc->story(), false);
        const int at = write::fieldContaining(scan, c.position());
        int outer = at;
        while (outer >= 0 && scan.fields[outer].parent >= 0) outer = scan.fields[outer].parent;
        if (outer >= 0 && scan.fields[outer].name == QLatin1String("TOC")) {
            const int choice = write::updateTableDialog(this);
            if (choice == 0) return;
            write::updateTableOfContents(*m_doc, c, choice == 1);
            statusBar()->showMessage(tr("The table of contents is updated."), 5000);
            return;
        }
    }
    const write::UpdateReport r = write::updateFieldsAt(*m_doc, c);
    if (r.tocTruncated) statusBar()->showMessage(tr("The table of contents has more than %1 lines, so it stops there.").arg(QLocale().toString(write::kMostTocEntries)), 10000);
    else if (r.found == 0) statusBar()->showMessage(tr("There is no field here to update. Select text, or press Ctrl+A first, to update every field in it."), 6000);
    else statusBar()->showMessage(tr("Fields updated: %1.").arg(r.changed), 5000);
}

void WriteWindow::createFieldActions()
{
    auto after = [this] {
        m_view->setFocus(Qt::OtherFocusReason);
        m_view->viewport()->update();
        refreshUi();
    };
    mk("fields.update", tr("Update Field"), "refresh-cw", QKeySequence(Qt::Key_F9), [this, after] {
        updateFieldsNow();
        after();
    });
    mk("fields.unlink", tr("Unlink Field"), "", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F9), [this, after] {
        if (m_doc && inText(m_view)) write::unlinkFields(*m_doc, m_view->cursor());
        after();
    });
    mk("fields.lock", tr("Lock Field"), "lock", QKeySequence(Qt::CTRL | Qt::Key_F11), [this, after] {
        if (m_doc && inText(m_view)) write::lockFields(*m_doc, m_view->cursor(), true);
        after();
    });
    mk("fields.unlock", tr("Unlock Field"), "lock-open", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F11), [this, after] {
        if (m_doc && inText(m_view)) write::lockFields(*m_doc, m_view->cursor(), false);
        after();
    });
    mk("fields.toggleCode", tr("Toggle Field Code"), "braces", QKeySequence(Qt::SHIFT | Qt::Key_F9), [this, after] {
        if (m_doc && inText(m_view)) write::toggleFieldCodes(*m_doc, m_view->cursor(), false);
        after();
    });
    mk("fields.toggleAllCodes", tr("Toggle All Field Codes"), "braces", QKeySequence(Qt::ALT | Qt::Key_F9), [this, after] {
        if (m_doc && inText(m_view)) write::toggleFieldCodes(*m_doc, m_view->cursor(), true);
        after();
    });
    mk("insert.field", tr("Field…"), "braces", QKeySequence(), [this, after] {
        if (m_doc && inText(m_view)) write::fieldDialog(this, m_doc.get(), m_view);
        after();
    });
    mk("insert.bookmark", tr("Bookmark…"), "bookmark", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F5), [this, after] {
        if (m_doc && inText(m_view)) write::bookmarkDialog(this, m_doc.get(), m_view);
        after();
    });
    mk("refs.crossReference", tr("Cross-reference…"), "link", QKeySequence(), [this, after] {
        if (m_doc && inText(m_view)) write::crossReferenceDialog(this, m_doc.get(), m_view);
        after();
    });
    mk("refs.toc", tr("Table of Contents…"), "list-tree", QKeySequence(), [this, after] {
        if (m_doc && inText(m_view)) write::tableOfContentsDialog(this, m_doc.get(), m_view);
        after();
    });
    mk("refs.updateTable", tr("Update Table"), "refresh-cw", QKeySequence(), [this, after] {
        if (m_doc && inText(m_view)) {
            const int choice = write::updateTableDialog(this);
            if (choice != 0 && write::updateTableOfContents(*m_doc, m_view->cursor(), choice == 1) == 0)
                statusBar()->showMessage(tr("Put the caret in a table of contents first."), 6000);
        }
        after();
    });
    mk("refs.removeTable", tr("Remove Table of Contents"), "", QKeySequence(), [this, after] {
        if (m_doc && inText(m_view) && !write::removeTableOfContents(*m_doc, m_view->cursor())) statusBar()->showMessage(tr("Put the caret in a table of contents first."), 6000);
        after();
    });
    auto note = [this, after](bool forward, bool endnote) {
        if (m_doc && inText(m_view)) {
            const int at = write::nextNoteReference(*m_doc, m_view->cursor().position(), forward, endnote);
            if (at >= 0) {
                QTextCursor c = m_view->cursor();
                c.setPosition(at + (forward ? 1 : 0));
                m_view->showCursor(c);
            } else {
                statusBar()->showMessage(endnote ? tr("There is no other endnote in that direction.") : tr("There is no other footnote in that direction."), 5000);
            }
        }
        after();
    };
    mk("refs.nextFootnote", tr("Next Footnote"), "arrow-down", QKeySequence(), [note] { note(true, false); });
    mk("refs.previousFootnote", tr("Previous Footnote"), "arrow-up", QKeySequence(), [note] { note(false, false); });
    // Show Notes: from a footnote's or an endnote's mark to its note, and from the note back to its mark; with the caret elsewhere in the text, to the note of the nearest mark after it (else before it).
    // A footnote is edited at the foot of its page, an endnote where the pages set it.
    mk("refs.showNotes", tr("Show Notes"), "notebook-text", QKeySequence(), [this, after] {
        if (!m_doc) return;
        if (m_view->inNote()) {
            m_view->leaveNote(true);
            after();
            return;
        }
        if (m_view->inEndnote()) {
            m_view->leaveEndnoteAtReference();
            after();
            return;
        }
        if (!inText(m_view)) return;
        const int here = m_view->cursor().position();
        if (write::endnoteReferenceAt(*m_doc, here) >= 0 && write::footnoteReferenceAt(*m_doc, here) < 0) {
            if (!m_view->openEndnoteAt(here)) statusBar()->showMessage(tr("This endnote can't be shown now."), 5000);
            after();
            return;
        }
        int mark = write::footnoteReferenceAt(*m_doc, here) >= 0 ? here : -1;
        bool endnote = false;
        if (mark < 0) {
            // (The nearest mark after the caret, of either kind; none after it, the nearest before it.)
            const int nextFoot = write::nextNoteReference(*m_doc, here, true, false), nextEnd = write::nextNoteReference(*m_doc, here, true, true);
            if (nextFoot >= 0 || nextEnd >= 0) {
                endnote = nextFoot < 0 || (nextEnd >= 0 && nextEnd < nextFoot);
                mark = (endnote ? nextEnd : nextFoot) + 1;
            } else {
                const int prevFoot = write::nextNoteReference(*m_doc, here, false, false), prevEnd = write::nextNoteReference(*m_doc, here, false, true);
                endnote = prevFoot < 0 || prevEnd > prevFoot;
                mark = (endnote ? prevEnd : prevFoot) + 1;
            }
        }
        if (mark <= 0) statusBar()->showMessage(tr("This document has no footnotes or endnotes."), 5000);
        else if (endnote) {
            if (!m_view->openEndnoteAt(mark)) statusBar()->showMessage(tr("This endnote can't be shown now."), 5000);
        } else if (!m_view->openNoteAt(mark)) statusBar()->showMessage(tr("Notes can be shown in Print Layout view."), 6000);
        after();
    });
    mk("refs.nextEndnote", tr("Next Endnote"), "arrow-down", QKeySequence(), [note] { note(true, true); });
    mk("refs.previousEndnote", tr("Previous Endnote"), "arrow-up", QKeySequence(), [note] { note(false, true); });
}

// The right-click menu on a link (open, edit, remove), a field (update, show its code, lock, unlink), or a footnote's mark (go to the note): the commands are the ribbon's own.
void WriteWindow::addLinkFieldNoteContextMenu(QMenu &menu)
{
    if (m_doc && inHeaderOrFooter(m_view) && write::fieldsNearSelection(m_view->cursor().document(), m_view->cursor()).any) {
        menu.addSeparator();
        menu.addAction(act(QStringLiteral("fields.update")));
        return;
    }
    if (!m_doc || !inText(m_view)) return;
    const int at = m_view->contextPosition();
    auto local = [&](const char *id, const QString &text, const std::function<void()> &run) {
        QAction *a = menu.addAction(text, this, run);
        a->setObjectName(QString::fromLatin1(id));
        return a;
    };
    bool sep = false;
    auto separate = [&] {
        if (!sep) menu.addSeparator();
        sep = true;
    };
    if (write::hyperlinkAt(*m_doc, at).valid()) {
        separate();
        local("ctx.openLink", tr("Open Link"), [this, at] { m_view->followLinkAt(at); });
        local("ctx.editLink", tr("Edit Link…"), [this] { act("insert.hyperlink")->trigger(); });
        menu.addAction(act("insert.removeHyperlink"));
    } else {
        menu.addAction(act("insert.hyperlink"));
    }
    QTextCursor where(m_doc->story());
    where.setPosition(qBound(0, at, m_doc->story()->characterCount() - 1));
    if (write::fieldsNearSelection(m_doc->story(), where).any) {
        separate();
        local("ctx.editField", tr("Edit Field…"), [this, at] {
            const QString now = write::fieldCodeAt(*m_doc, at);
            const QString code = m_fieldCodeAsker ? m_fieldCodeAsker(now) : write::editFieldDialog(this, now);
            if (!code.trimmed().isEmpty() && code.trimmed() != now && !write::replaceFieldCode(*m_doc, at, code)) statusBar()->showMessage(tr("This field can't be edited here."), 6000);
            m_view->setFocus(Qt::OtherFocusReason);
            m_view->viewport()->update();
            refreshUi();
        });
        if (const auto bf = write::mail::barcodeFieldAt(*m_doc, at); bf && bf->editable) local("ctx.editBarcode", tr("Edit Barcode…"), [this, at] { editBarcodeField(at); });
        for (const char *id : {"fields.update", "fields.toggleCode", "fields.lock", "fields.unlock", "fields.unlink"}) menu.addAction(act(QString::fromLatin1(id)));
    }
    if (const int note = write::footnoteReferenceAt(*m_doc, at); note >= 0) {
        separate();
        local("ctx.goToNote", tr("Go to Footnote"), [this, at] { m_view->openNoteAt(at); });
    }
}

} // namespace jp
