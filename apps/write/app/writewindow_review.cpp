// JeffWrite's Review tab: Spelling, Track Changes, Accept and Reject, Display for Review, and comments, with the Reviewing pane.

#include "app/writewindow.h"

#include "app/pageview.h"
#include "app/reviewpane.h"
#include "app/settings.h"
#include "app/shapetextedit.h"
#include "app/spellpane.h"
#include "app/writefilescreen.h"
#include "core/commentops.h"
#include "core/threads.h"
#include "core/editops.h"
#include "core/reviewnolook.h"
#include "core/reviewops.h"
#include "text/textprops.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDockWidget>
#include <QInputDialog>
#include <QMenu>
#include <QStatusBar>
#include <QToolButton>
#include <QTreeWidget>
#include <limits>

namespace jp {

namespace {
// Back to the text before a command that changes stories: the header, footer, or note being edited, and the words being typed in a text box (put in the document first, so that what the command
// does to the box is not written over).
void leaveSideStories(write::PageView *view)
{
    view->leaveHeaderFooter();
    view->leaveNote();
    if (view->editingShapeText()) view->endShapeTextEdit(true);
}
}

void WriteWindow::createReviewActions()
{
    static const bool markupLoaded = (loadRevisionMarkup(), true);   // (the person's choices for the look of changes, read once, by the first window)
    Q_UNUSED(markupLoaded);
    mk("review.spelling", tr("Spelling"), "spell-check", QKeySequence(Qt::Key_F7), [this] { showSpelling(); });
    // (Not on the ribbon: the key opens the menu of the button AutoCorrect shows after it changes a word; the Keyboard page lists it with the others, and checks the key as for any.)
    mk("review.autoCorrectOptions", tr("AutoCorrect Options Menu"), QString(), QKeySequence(Qt::ALT | Qt::SHIFT | Qt::Key_F10), [this] { m_view->openAutoFixMenu(); });
    QAction *asType = mk("review.checkAsType", tr("Check Spelling as You Type"), "spell-check-2", QKeySequence(), [this] {
        const bool on = act("review.checkAsType")->isChecked();
        m_view->setSpellingEnabled(on);
        setSpellAsYouType(on);
    }, true);
    const bool on = spellAsYouType();
    asType->setChecked(on);
    m_view->setSpellingEnabled(on);
    // (Options, or another window, changes the one shared choice)
    connect(&SpellSettingNotifier::get(), &SpellSettingNotifier::changed, this, [this, asType](bool now) {
        asType->setChecked(now);
        m_view->setSpellingEnabled(now);
    });

    QAction *grammarAsType = mk("review.checkGrammarAsType", tr("Check Grammar as You Type"), "spell-check-2", QKeySequence(), [this] {
        const bool on = act("review.checkGrammarAsType")->isChecked();
        m_view->setGrammarEnabled(on);
        setGrammarAsYouType(on);
    }, true);
    grammarAsType->setChecked(grammarAsYouType());
    m_view->setGrammarEnabled(grammarAsYouType());
    connect(&GrammarSettingNotifier::get(), &GrammarSettingNotifier::changed, this, [this, grammarAsType](bool now) {
        grammarAsType->setChecked(now);
        m_view->setGrammarEnabled(now);
    });

    // ---- tracking
    mk("review.trackChanges", tr("Track Changes"), "pencil-line", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E), [this] {
        if (!m_doc) return;
        m_doc->setTrackChanges(act("review.trackChanges")->isChecked());
        statusBar()->showMessage(m_doc->trackChanges() ? tr("Track Changes is on.") : tr("Track Changes is off."), 4000);
        m_view->setFocus(Qt::OtherFocusReason);
        refreshReviewUi();
        refreshSectionMoveUi();
    }, true);
    mk("review.accept", tr("Accept"), "check", QKeySequence(), [this] { resolveHere(true); });
    mk("review.reject", tr("Reject"), "x", QKeySequence(), [this] { resolveHere(false); });
    mk("review.acceptShown", tr("Accept All Changes Shown"), "check-check", QKeySequence(), [this] { resolveShown(true); });
    mk("review.rejectShown", tr("Reject All Changes Shown"), "circle-x", QKeySequence(), [this] { resolveShown(false); });
    mk("review.acceptAll", tr("Accept All Changes"), "check-check", QKeySequence(), [this] {
        if (!m_doc) return;
        leaveSideStories(m_view);
        int kept = 0, partners = 0;
        const int n = write::acceptAll(*m_doc, &kept, &partners) - partners;
        statusBar()->showMessage(resolvedMessage(true, n, kept, false), 5000);
        m_view->setFocus(Qt::OtherFocusReason);
        updateReviewState();
        refreshReviewUi();
    });
    mk("review.acceptAllStop", tr("Accept All Changes and Stop Tracking"), "check-check", QKeySequence(), [this] {
        if (!m_doc) return;
        leaveSideStories(m_view);
        int kept = 0, partners = 0;
        const int n = write::acceptAll(*m_doc, &kept, &partners) - partners;
        if (kept == 0 && write::documentRevisionCount(*m_doc) == 0) m_doc->setTrackChanges(false);   // (tracking goes on while a change is left to settle)
        statusBar()->showMessage(resolvedMessage(true, n, kept, true), 5000);
        m_view->setFocus(Qt::OtherFocusReason);
        refreshReviewUi();
        refreshSectionMoveUi();
    });
    mk("review.rejectAll", tr("Reject All Changes"), "circle-x", QKeySequence(), [this] {
        if (!m_doc) return;
        leaveSideStories(m_view);
        int kept = 0, partners = 0;
        const int n = write::rejectAll(*m_doc, &kept, &partners) - partners;
        statusBar()->showMessage(resolvedMessage(false, n, kept, false), 5000);
        m_view->setFocus(Qt::OtherFocusReason);
        updateReviewState();
        refreshReviewUi();
    });
    mk("review.nextChange", tr("Next Change"), "arrow-down", QKeySequence(), [this] { gotoChange(true); });
    mk("review.previousChange", tr("Previous Change"), "arrow-up", QKeySequence(), [this] { gotoChange(false); });

    // ---- Display for Review
    m_viewGroup = new QActionGroup(this);
    auto viewAction = [this](const char *id, const QString &text, ReviewView view) {
        QAction *a = mk(QString::fromLatin1(id), text, "", QKeySequence(), [this, view] { setReviewView(view); }, true);
        m_viewGroup->addAction(a);
        return a;
    };
    viewAction("review.view.simple", tr("Simple Markup"), ReviewView::SimpleMarkup);
    viewAction("review.view.all", tr("All Markup"), ReviewView::AllMarkup)->setChecked(true);
    viewAction("review.view.none", tr("No Markup"), ReviewView::NoMarkup);
    viewAction("review.view.original", tr("Original"), ReviewView::Original);
    // (What Show Markup has on is each window's own, and all of it is on when a window begins.)
    auto showAction = [this](const char *id, const QString &text, bool *flag) {
        QAction *a = mk(QString::fromLatin1(id), text, "", QKeySequence(), [this, flag, id] {
            *flag = act(QString::fromLatin1(id))->isChecked();
            applyReviewView();
        }, true);
        *flag = true;
        a->setChecked(true);
        return a;
    };
    showAction("review.show.insdel", tr("Insertions and Deletions"), &m_showInsertionsAndDeletions);
    showAction("review.show.formatting", tr("Formatting"), &m_showFormatting);
    showAction("review.show.comments", tr("Comments"), &m_showComments);
    m_balloonGroup = new QActionGroup(this);
    auto balloonAction = [this](const char *id, const QString &text, int kind) {
        QAction *a = mk(QString::fromLatin1(id), text, "", QKeySequence(), [this, kind] {
            m_balloons = kind;
            applyReviewView();
        }, true);
        m_balloonGroup->addAction(a);
        return a;
    };
    balloonAction("review.balloons.inline", tr("Show All Revisions Inline"), 0);
    balloonAction("review.balloons.balloons", tr("Show Revisions in Balloons"), 1);
    balloonAction("review.balloons.comments", tr("Show Only Comments and Formatting in Balloons"), 2);
    m_balloons = 0;
    act("review.balloons.inline")->setChecked(true);
    mk("review.reviewingPane", tr("Reviewing Pane"), "panel-right-open", QKeySequence(), [this] { showReviewPane(true); });

    // ---- comments
    mk("review.newComment", tr("New Comment"), "message-square-plus", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_M), [this] { newComment(); });
    mk("review.deleteComment", tr("Delete Comment"), "message-square-x", QKeySequence(), [this] {
        if (!m_doc) return;
        const std::optional<write::Comment> c = write::commentAt(*m_doc, m_view->cursor().position());
        if (!c) {
            statusBar()->showMessage(tr("The caret is not in a comment."), 4000);
            return;
        }
        write::deleteComment(*m_doc, c->parent >= 0 ? c->parent : c->id);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("review.deleteAllComments", tr("Delete All Comments in Document"), "message-square-x", QKeySequence(), [this] {
        if (!m_doc) return;
        const int n = write::deleteAllComments(*m_doc);
        statusBar()->showMessage(n == 1 ? tr("1 comment deleted.") : tr("%1 comments deleted.").arg(n), 5000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    // The comments shown: those Show Markup has on, by the reviewer chosen in the Reviewing pane when it is open; each goes with the replies under it.
    mk("review.deleteShownComments", tr("Delete All Comments Shown"), "message-square-x", QKeySequence(), [this] {
        if (!m_doc) return;
        const QString person = m_review && m_reviewDock && m_reviewDock->isVisible() ? m_review->chosenPerson() : QString();
        const int n = m_showComments && m_reviewView != ReviewView::NoMarkup ? write::deleteComments(*m_doc, write::commentsOfPerson(write::comments(*m_doc), person)) : 0;
        statusBar()->showMessage(n == 1 ? tr("1 comment deleted.") : tr("%1 comments deleted.").arg(n), 5000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("review.nextComment", tr("Next Comment"), "arrow-down", QKeySequence(), [this] { gotoComment(true); });
    mk("review.previousComment", tr("Previous Comment"), "arrow-up", QKeySequence(), [this] { gotoComment(false); });
    mk("review.replyComment", tr("Reply to Comment"), "message-square-reply", QKeySequence(), [this] {
        if (!m_doc) return;
        const std::optional<write::Comment> c = write::commentAt(*m_doc, m_view->cursor().position());
        if (!c) {
            statusBar()->showMessage(tr("The caret is not in a comment."), 4000);
            return;
        }
        showReviewPane(false);
        if (m_review) {
            m_review->refresh();
            for (int i = 0; i < m_review->commentList()->topLevelItemCount(); ++i)
                if (m_review->commentList()->topLevelItem(i)->data(0, Qt::UserRole).toInt() == c->id) m_review->commentList()->topLevelItem(i)->setSelected(true);
            m_review->replyField()->setFocus();
        }
    });
    mk("review.resolveComment", tr("Resolve Comment"), "check", QKeySequence(), [this] {
        if (!m_doc) return;
        const std::optional<write::Comment> c = write::commentAt(*m_doc, m_view->cursor().position());
        if (!c) {
            statusBar()->showMessage(tr("The caret is not in a comment."), 4000);
            return;
        }
        const int root = c->parent >= 0 ? c->parent : c->id;
        write::setCommentDone(*m_doc, root, !c->done);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    connect(m_viewGroup, &QActionGroup::triggered, this, [this] { m_view->viewport()->update(); });
}

void WriteWindow::showSpelling()
{
    if (!m_doc) return;
    if (m_fileScreen->isVisible()) hideFileScreen();
    if (!m_spellDock) {
        m_spellDock = new QDockWidget(tr("Spelling"), this);
        m_spellDock->setObjectName(QStringLiteral("spellDock"));
        m_spellDock->setFeatures(QDockWidget::DockWidgetClosable);
        m_spellPane = new write::SpellPane(m_view, m_spellDock);
        m_spellDock->setWidget(m_spellPane);
        addDockWidget(Qt::RightDockWidgetArea, m_spellDock);
        resizeDocks({m_spellDock}, {320}, Qt::Horizontal);
    }
    m_spellDock->show();
    m_spellDock->raise();
    m_spellPane->start();
}

void WriteWindow::showReviewPane(bool changes)
{
    if (!m_doc) return;
    if (m_fileScreen->isVisible()) hideFileScreen();
    if (!m_review) {
        m_reviewDock = new QDockWidget(tr("Reviewing"), this);
        m_reviewDock->setObjectName(QStringLiteral("reviewDock"));
        m_reviewDock->setFeatures(QDockWidget::DockWidgetClosable);
        m_review = new ReviewPane(this, m_reviewDock);
        m_reviewDock->setWidget(m_review);
        addDockWidget(Qt::RightDockWidgetArea, m_reviewDock);
        resizeDocks({m_reviewDock}, {340}, Qt::Horizontal);
        connect(m_view, &write::PageView::contentChanged, m_review, [this] { QTimer::singleShot(0, m_review, [this] { if (m_review->isVisible()) m_review->refresh(); }); });
        connect(m_doc.get(), &write::WriteDoc::historyChanged, m_review, [this] { QTimer::singleShot(0, m_review, [this] { m_review->invalidate(); if (m_review->isVisible()) m_review->refresh(); }); });
    }
    m_reviewDock->show();
    m_reviewDock->raise();
    m_review->showPage(changes ? ReviewPane::Changes : ReviewPane::Comments);
    m_review->refresh();
}

namespace {
// (The names the person's choices are kept under, in the app's settings.)
const char *const kMarkupInts[] = {"insertion", "deletion", "moveFrom", "moveTo", "formatting", "bars"};
const char *const kMarkupColors[] = {"insertionColor", "deletionColor", "moveFromColor", "moveToColor", "formattingColor", "barColor"};
}

void WriteWindow::applyRevisionMarkup(const tp::RevisionMarkup &markup)
{
    const int generation = tp::revisionMarkup().generation + 1;
    tp::revisionMarkup() = markup;
    tp::revisionMarkup().generation = generation;
    tp::RevisionMarkup &m = tp::revisionMarkup();
    const int values[] = {m.insertion, m.deletion, m.moveFrom, m.moveTo, m.formatting, m.bars};
    const QColor colors[] = {m.insertionColor, m.deletionColor, m.moveFromColor, m.moveToColor, m.formattingColor, m.barColor};
    Settings &s = Settings::get();
    for (int i = 0; i < 6; ++i) {
        s.setValue(QStringLiteral("review/markup/") + QLatin1String(kMarkupInts[i]), values[i]);
        s.setValue(QStringLiteral("review/markup/") + QLatin1String(kMarkupColors[i]), colors[i].isValid() ? colors[i].name() : QString());
    }
    s.setValue(QStringLiteral("review/markup/trackMoves"), m.trackMoves);
    s.setValue(QStringLiteral("review/markup/trackFormatting"), m.trackFormatting);
    for (QWidget *w : QApplication::topLevelWidgets())
        if (auto *win = qobject_cast<WriteWindow *>(w)) {
            if (win->m_doc) win->m_doc->refreshRevisionMarkup();
            win->applyReviewView();
        }
}

// (Each choice that was kept replaces the one the program has; one that was never kept leaves it.)
void WriteWindow::loadRevisionMarkup()
{
    const Settings &s = Settings::get();
    tp::RevisionMarkup &m = tp::revisionMarkup();
    int *ints[] = {&m.insertion, &m.deletion, &m.moveFrom, &m.moveTo, &m.formatting, &m.bars};
    QColor *colors[] = {&m.insertionColor, &m.deletionColor, &m.moveFromColor, &m.moveToColor, &m.formattingColor, &m.barColor};
    const int most[] = {tp::RevisionMarkup::InsNone, tp::RevisionMarkup::DelColorOnly, tp::RevisionMarkup::DelColorOnly, tp::RevisionMarkup::InsNone, tp::RevisionMarkup::FmtNone, tp::RevisionMarkup::BarsNone};
    for (int i = 0; i < 6; ++i) {
        const QString ik = QStringLiteral("review/markup/") + QLatin1String(kMarkupInts[i]), ck = QStringLiteral("review/markup/") + QLatin1String(kMarkupColors[i]);
        if (const QVariant v = s.value(ik); v.isValid()) *ints[i] = std::clamp(v.toInt(), 0, most[i]);
        if (const QVariant v = s.value(ck); v.isValid()) *colors[i] = QColor(v.toString());   // (an empty or unreadable one is the author's own)
    }
    if (const QVariant v = s.value(QStringLiteral("review/markup/trackMoves")); v.isValid()) m.trackMoves = v.toBool();
    if (const QVariant v = s.value(QStringLiteral("review/markup/trackFormatting")); v.isValid()) m.trackFormatting = v.toBool();
    ++m.generation;
}

// How the document shows its changes and comments now.
void WriteWindow::setReviewView(ReviewView view)
{
    m_reviewView = view;
    const char *id = view == ReviewView::SimpleMarkup ? "review.view.simple" : view == ReviewView::AllMarkup ? "review.view.all" : view == ReviewView::NoMarkup ? "review.view.none" : "review.view.original";
    if (QAction *a = act(QString::fromLatin1(id))) a->setChecked(true);
    applyReviewView();
}

void WriteWindow::applyReviewView()
{
    if (!m_doc) return;
    int flags = 0;
    write::PageView::ReviewMarks marks;
    const tp::RevisionMarkup &look = tp::revisionMarkup();
    switch (m_reviewView) {
    case ReviewView::AllMarkup:
        if (m_showInsertionsAndDeletions) {
            // (Deleted words are left out of the lines where they go in balloons, and where the person chose to have them hidden or marked by a caret; moved-away words stay unless balloons have them.)
            const bool leftOut = m_balloons == 1 || look.deletion == tp::RevisionMarkup::DelHidden || look.deletion == tp::RevisionMarkup::DelCaret;
            flags = tp::kRevisionMark | (!leftOut ? tp::kRevisionShowDeleted : m_balloons != 1 && look.trackMoves ? tp::kRevisionShowMoved : 0);
        }
        if (m_showFormatting && look.trackFormatting && flags) flags |= tp::kRevisionMarkFormat;
        marks.changeBars = m_showInsertionsAndDeletions;
        marks.formatBars = m_showFormatting;
        marks.deletions = m_showInsertionsAndDeletions && m_balloons == 1;
        marks.comments = m_showComments;
        marks.carets = marks.changeBars && m_balloons != 1 && look.deletion == tp::RevisionMarkup::DelCaret;
        break;
    case ReviewView::SimpleMarkup:
        marks.changeBars = m_showInsertionsAndDeletions;
        marks.formatBars = m_showFormatting;
        marks.comments = m_showComments;
        break;
    case ReviewView::NoMarkup:
        break;
    case ReviewView::Original:
        flags = tp::kRevisionShowDeleted | tp::kRevisionHideInserted;
        break;
    }
    m_doc->setRevisionView(flags);
    m_view->setReviewMarks(marks);
    m_view->viewport()->update();
    refreshReviewUi();
}

// Whether the text has changes and comments, for the commands that have nothing to do without them.
void WriteWindow::updateReviewState()
{
    if (!m_doc) {
        m_hasRevisions = m_hasComments = false;
        m_reviewStateDoc = nullptr;
        return;
    }
    m_hasRevisions = write::documentHasRevisions(*m_doc);
    m_hasComments = !write::comments(*m_doc).isEmpty();
    m_reviewStateRevision = write::reviewStamp(*m_doc);
    m_reviewStateDoc = m_doc.get();
}

void WriteWindow::refreshReviewUi()
{
    if (m_updatingReview) return;
    m_updatingReview = true;
    const bool has = m_doc != nullptr;
    if (has && (m_reviewStateDoc != m_doc.get() || m_reviewStateRevision != write::reviewStamp(*m_doc))) {
        // (A long document is looked through a moment after the last edit, not at each key.)
        if (m_doc->story()->blockCount() < 2000 || m_reviewStateDoc != m_doc.get()) {
            updateReviewState();
        } else if (!m_reviewStateTimer.isActive()) {
            m_reviewStateTimer.start();
        }
    }
    for (QAction *a : m_actions)
        if (a->objectName().startsWith(QLatin1String("review.")) && a->objectName() != QLatin1String("review.spelling") && a->objectName() != QLatin1String("review.checkAsType") && a->objectName() != QLatin1String("review.checkGrammarAsType")) a->setEnabled(has);
    if (has) {
        act("review.trackChanges")->setChecked(m_doc->trackChanges());
        for (const char *id : {"review.accept", "review.reject", "review.acceptShown", "review.rejectShown", "review.acceptAll", "review.rejectAll", "review.acceptAllStop", "review.nextChange",
                               "review.previousChange"})
            act(QString::fromLatin1(id))->setEnabled(m_hasRevisions);
        for (const char *id : {"review.deleteComment", "review.deleteAllComments", "review.deleteShownComments", "review.replyComment", "review.resolveComment", "review.nextComment", "review.previousComment"})
            act(QString::fromLatin1(id))->setEnabled(m_hasComments);
    }
    // A document whose tracking is locked on lets neither Track Changes be turned off nor a change be accepted or rejected.
    if (has && m_protectKind == QLatin1String("trackedChanges")) {
        for (const char *id : {"review.trackChanges", "review.accept", "review.reject", "review.acceptShown", "review.rejectShown", "review.acceptAll", "review.rejectAll", "review.acceptAllStop"})
            act(QString::fromLatin1(id))->setEnabled(false);
    }
    if (m_trackLabel) {
        m_trackLabel->setVisible(has);
        m_trackLabel->setText(has && m_doc->trackChanges() ? tr("Track Changes: On") : tr("Track Changes: Off"));
    }
    m_updatingReview = false;
}

void WriteWindow::newComment()
{
    if (!m_doc) return;
    m_view->leaveHeaderFooter();
    m_view->leaveNote();
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(this, tr("New Comment"), tr("Comment:"), QString(), &ok);
    if (!ok || text.trimmed().isEmpty()) return;
    QTextCursor c = m_view->cursor();
    const int id = write::addComment(*m_doc, c, text);
    if (id < 0) {
        int threadsNow = 0;
        for (const write::Comment &k : write::comments(*m_doc)) threadsNow += k.parent < 0;
        const auto why = jp::threads::checkNewThread(text, threadsNow);
        statusBar()->showMessage(why != jp::threads::Refusal::None ? jp::threads::refusalText(why) : tr("A comment can't be added here."), 5000);
        return;
    }
    m_view->setCursor(c);
    if (!m_showComments) act("review.show.comments")->trigger();
    showReviewPane(false);
    m_view->setFocus(Qt::OtherFocusReason);
}

// What the status bar says after Accept All or Reject All: the changes done (a move once), and the changes that were kept as written because settling them would have damaged the document (a table
// that would break, a list or a section whose old state can't be put back, a text box that can't be written back).
QString WriteWindow::resolvedMessage(bool accept, int n, int kept, bool stopTracking) const
{
    const bool off = stopTracking && kept == 0 && write::documentRevisionCount(*m_doc) == 0;
    QString text = accept ? (n == 1 ? tr("1 change accepted.") : tr("%1 changes accepted.").arg(n)) : (n == 1 ? tr("1 change rejected.") : tr("%1 changes rejected.").arg(n));
    if (off) text = n == 1 ? tr("1 change accepted. Track Changes is off.") : tr("%1 changes accepted. Track Changes is off.").arg(n);
    const int locked = std::min(kept, write::lockedRevisionCount(*m_doc));
    if (locked > 0) text += QLatin1Char(' ') + tr("%n change is inside a content control that can't be edited.", "", locked);
    if (kept > locked) text += QLatin1Char(' ') + tr("%n change(s) were kept as written because settling them would damage the document.", "", kept - locked);
    if (stopTracking && !off) text += QLatin1Char(' ') + tr("Track Changes stays on until they are settled.");
    if (!accept && write::takeRejectedWithoutEarlierLook(*m_doc) > 0) text += QLatin1Char(' ') + tr("The file did not keep how some of the text looked before, so Reject left that text as it is.");
    return text;
}

// Shows a change where it is: in the text, or in the header, footer, or note that holds it.
void WriteWindow::showRevision(const write::StoryRevision &r)
{
    if (!m_doc || !r.story) return;
    if (r.container.startsWith(QLatin1String("box:"))) {
        showBoxRevision(r);
        return;
    }
    QTextDocument *s = r.story;
    if (m_view->editingShapeText()) m_view->endShapeTextEdit(true);
    if (s == m_doc->story()) {
        m_view->leaveHeaderFooter();
        m_view->leaveNote();
    } else if (m_view->editedSideStory() != s && !m_view->enterSideStory(s)) {
        // (It is the last change visited all the same: Next goes on from it, and Accept and Reject act on it.)
        rememberChange(r, false);
        statusBar()->showMessage(tr("This change is in a part of the document that no page shows."), 4000);
        return;
    }
    QTextCursor c(s);
    c.setPosition(std::min(r.revision.from, s->characterCount() - 1));
    c.setPosition(std::min(std::max(r.revision.from, r.revision.to), s->characterCount() - 1), QTextCursor::KeepAnchor);
    m_view->showCursor(c);
    rememberChange(r, true);
}

// Shows a change of the words of a text box: the box is opened for typing, with the caret on the change where the words typed in have it (the paragraphs of deleted marks are not in them).
void WriteWindow::showBoxRevision(const write::StoryRevision &r)
{
    const int at = r.container.mid(4).toInt();
    m_view->leaveHeaderFooter();
    m_view->leaveNote();
    if (!(m_view->editingShapeText() && m_view->shapeEditorAt() == at)) {
        if (m_view->editingShapeText() && !m_view->endShapeTextEdit(true)) {
            rememberChange(r, false);
            return;
        }
        m_view->selectPicture(at);
        if (!m_view->beginShapeTextEdit()) {
            // (It is the last change visited all the same: Next goes on from it, and Accept and Reject act on it.)
            rememberChange(r, false);
            statusBar()->showMessage(tr("This change is in a text box that can't be opened here."), 4000);
            return;
        }
    }
    if (QTextDocument *typed = m_view->shapeEditor() ? m_view->shapeEditor()->document() : nullptr) {
        // (The same kind and Id, and the same one of them: a file may repeat an Id.)
        int which = 0;
        for (const write::Revision &x : write::revisionsIn(r.story))
            if (x.kind == r.revision.kind && x.id == r.revision.id && x.from < r.revision.from) ++which;
        for (const write::Revision &x : write::revisionsIn(typed))
            if (x.kind == r.revision.kind && x.id == r.revision.id && which-- == 0) {
                QTextCursor c(typed);
                c.setPosition(std::min(x.from, typed->characterCount() - 1));
                c.setPosition(std::min(std::max(x.from, x.to), typed->characterCount() - 1), QTextCursor::KeepAnchor);
                m_view->shapeEditor()->setTextCursor(c);
                break;
            }
    }
    rememberChange(r, true);
}

void WriteWindow::rememberChange(const write::StoryRevision &r, bool shown)
{
    m_lastChange = r;
    m_lastChangeShown = shown;
    m_lastChangeStamp = write::reviewStamp(*m_doc);
    m_lastInBox = m_view->editingShapeText() && m_view->shapeEditor();
    if (m_lastInBox) {
        const QTextCursor box = m_view->shapeEditor()->textCursor();
        m_lastBoxAnchor = box.anchor();
        m_lastBoxPosition = box.position();
    }
    const QTextCursor &c = m_view->cursor();
    m_lastCursorStory = c.document();
    m_lastCursorAnchor = c.anchor();
    m_lastCursorPosition = c.position();
}

// The change last visited, while the caret is still where that left it (else none: the caret was moved on, and the next change is the one after the caret).
const write::StoryRevision *WriteWindow::lastVisitedChange() const
{
    if (!m_lastChange || !m_doc || m_lastChangeStamp != write::reviewStamp(*m_doc)) return nullptr;
    // (In the words of a text box the caret that moves is the box's, not the text's.)
    const bool inBox = m_view->editingShapeText() && m_view->shapeEditor();
    if (inBox != m_lastInBox) return nullptr;
    if (inBox) {
        const QTextCursor box = m_view->shapeEditor()->textCursor();
        if (box.anchor() != m_lastBoxAnchor || box.position() != m_lastBoxPosition) return nullptr;
    }
    const QTextCursor &c = m_view->cursor();
    if (c.document() != m_lastCursorStory || c.anchor() != m_lastCursorAnchor || c.position() != m_lastCursorPosition) return nullptr;
    return &*m_lastChange;
}

// Accept or Reject: the change at the caret, in the text or in a header, footer, or note, and on to the next change.
void WriteWindow::sayRejectedWithoutEarlierLook()
{
    if (m_doc && write::takeRejectedWithoutEarlierLook(*m_doc) > 0)
        statusBar()->showMessage(tr("The file did not keep how some of the text looked before, so Reject left that text as it is."), 8000);
}

void WriteWindow::resolveHere(bool accept)
{
    if (!m_doc) return;
    if (m_view->editingShapeText() || (m_lastChange && m_lastChange->container.startsWith(QLatin1String("box:")) && lastVisitedChange())) {
        resolveInBox(accept);
        return;
    }
    if (const write::StoryRevision *last = lastVisitedChange(); last && !m_lastChangeShown) {
        // The change last visited could not be shown, so the caret is elsewhere: it is that one that is done.
        const write::StoryRevision was = *last;
        m_lastChange.reset();
        for (const write::Revision &r : write::revisionsIn(was.story, was.revision.from, was.revision.from))
            if (r.from == was.revision.from && r.kind == was.revision.kind && r.id == was.revision.id) {
                write::StoryRevision now = was;
                now.revision = r;
                write::resolveDocumentRevisions(*m_doc, {now}, accept);
                break;
            }
        updateReviewState();
        refreshReviewUi();
        if (const std::optional<write::StoryRevision> next = write::nextDocumentRevision(*m_doc, was.story, was.revision.from - 1, true)) showRevision(*next);
        m_view->setFocus(Qt::OtherFocusReason);
        sayRejectedWithoutEarlierLook();
        return;
    }
    QTextCursor c = m_view->cursor();
    QTextDocument *was = c.document();
    write::resolveAtCursor(*m_doc, c, accept);
    if (c.document() == was) {
        m_view->showCursor(c);
    } else {
        // (On to a change in another story: a header, a footer, a note, or the text.)
        write::StoryRevision next;
        next.story = c.document();
        next.revision.from = next.revision.to = c.position();
        showRevision(next);
    }
    if (const std::optional<write::Revision> here = write::revisionAt(m_view->cursor().document(), m_view->cursor().position())) rememberChange({m_view->cursor().document(), *here, QString()}, true);
    updateReviewState();
    refreshReviewUi();
    m_view->setFocus(Qt::OtherFocusReason);
    sayRejectedWithoutEarlierLook();
}

// Accept or Reject for a change in the words of a text box: the one last visited while the caret has not been moved from it, else the one at the caret in the words being typed (which are put
// in the document first), and on to the next change.
void WriteWindow::resolveInBox(bool accept)
{
    std::optional<write::StoryRevision> target;
    QString container;
    const write::StoryRevision *last = lastVisitedChange();
    if (last && last->container.startsWith(QLatin1String("box:"))) {
        target = *last;
        container = last->container;
    } else if (m_view->editingShapeText() && m_view->shapeEditor()) {
        const int at = m_view->shapeEditorAt();
        QTextDocument *typed = m_view->shapeEditor()->document();
        container = QStringLiteral("box:%1").arg(at);
        if (const std::optional<write::Revision> here = write::revisionAt(typed, m_view->shapeEditor()->textCursor().position())) target = write::boxRevisionLike(*m_doc, at, typed, *here);
        m_view->endShapeTextEdit(true);   // (the words typed go in the document; the box's story is made again from it when it is looked at)
    }
    m_lastChange.reset();
    if (container.isEmpty()) return;
    if (target) {
        if (m_view->editingShapeText()) m_view->endShapeTextEdit(true);
        // (By what it is, never by a place that is near it.)
        const std::optional<write::StoryRevision> now = write::findRevision(*m_doc, target->container, int(target->revision.kind), target->revision.id, target->revision.from);
        if (now) write::resolveDocumentRevisions(*m_doc, {*now}, accept);
    }
    updateReviewState();
    refreshReviewUi();
    if (const std::optional<write::StoryRevision> next = write::nextDocumentRevisionIn(*m_doc, container, target ? target->revision.from - 1 : -1, true)) showRevision(*next);
    m_view->setFocus(Qt::OtherFocusReason);
    sayRejectedWithoutEarlierLook();
}

void WriteWindow::gotoChange(bool forward)
{
    if (!m_doc) return;
    const write::StoryRevision *last = lastVisitedChange();
    std::optional<write::StoryRevision> r;
    if (!last && m_view->editingShapeText() && m_view->shapeEditor()) {
        // The caret is in the words of a text box that is being typed in: from there, in those words (found in the box's listed story by kind and Id), then on to what is after (before) the box.
        const int at = m_view->shapeEditorAt();
        QTextDocument *typed = m_view->shapeEditor()->document();
        const QTextCursor box = m_view->shapeEditor()->textCursor();
        const int from = forward && !box.hasSelection() && box.position() == 0 ? -1 : box.selectionStart();
        if (const std::optional<write::Revision> here = forward ? write::nextRevision(typed, from) : write::previousRevision(typed, from)) r = write::boxRevisionLike(*m_doc, at, typed, *here);
        if (!r) r = write::nextDocumentRevisionIn(*m_doc, QStringLiteral("box:%1").arg(at), forward ? std::numeric_limits<int>::max() / 2 : 0, forward);
    } else {
        const QTextCursor &cur = m_view->cursor();
        // (From the start of what is selected: a change that begins where the one selected ends is the next. A caret at the very start of a story is before a change that begins there. After a change
        // that was visited, the one after it in the order the changes are kept in, which reaches those that begin at one place too.)
        const int from = forward && !cur.hasSelection() && cur.position() == 0 ? -1 : cur.selectionStart();
        r = last ? write::nextDocumentRevision(*m_doc, last->story, last->revision.from, forward, last) : write::nextDocumentRevision(*m_doc, cur.document(), from, forward);
    }
    if (!r) {
        statusBar()->showMessage(tr("There are no more changes."), 4000);
        return;
    }
    showRevision(*r);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::gotoComment(bool forward)
{
    if (!m_doc) return;
    m_view->leaveHeaderFooter();
    m_view->leaveNote();
    const QTextCursor &cur = m_view->cursor();
    const std::optional<write::Comment> c = forward ? write::nextComment(*m_doc, cur.selectionEnd()) : write::previousComment(*m_doc, cur.selectionStart());
    if (!c) {
        statusBar()->showMessage(tr("There are no more comments."), 4000);
        return;
    }
    QTextDocument *s = m_doc->story();
    QTextCursor t(s);
    t.setPosition(std::min(c->from, s->characterCount() - 1));
    t.setPosition(std::min(std::max(c->from, c->to + 1), s->characterCount() - 1), QTextCursor::KeepAnchor);
    m_view->showCursor(t);
    m_view->setFocus(Qt::OtherFocusReason);
}

// The changes the way they are shown now covers (the kinds Show Markup has on; with the Reviewing pane open, the reviewer chosen in it), wherever they are.
QVector<write::StoryRevision> WriteWindow::shownRevisions() const
{
    QVector<write::StoryRevision> out;
    if (!m_doc) return out;
    const QString person = m_review && m_reviewDock && m_reviewDock->isVisible() ? m_review->chosenPerson() : QString();
    for (const write::StoryRevision &sr : write::documentRevisions(*m_doc)) {
        const write::Revision &r = sr.revision;
        const bool formatting = r.isFormatting();
        if (formatting ? !m_showFormatting : !m_showInsertionsAndDeletions) continue;
        if (m_reviewView == ReviewView::NoMarkup) continue;
        if (!person.isEmpty() && r.author != person) continue;
        out.push_back(sr);
    }
    return out;
}

int WriteWindow::resolveShown(bool accept)
{
    if (!m_doc) return 0;
    leaveSideStories(m_view);
    int kept = 0, partners = 0;
    const int n = write::resolveDocumentRevisions(*m_doc, shownRevisions(), accept, &kept, &partners) - partners;
    statusBar()->showMessage(resolvedMessage(accept, n, kept, false), 5000);
    m_view->setFocus(Qt::OtherFocusReason);
    updateReviewState();
    refreshReviewUi();
    return n;
}

void WriteWindow::addReviewContextMenu(QMenu &menu)
{
    if (!m_doc || m_view->inHeaderFooter() || m_view->inNote()) return;
    menu.addSeparator();
    const int at = m_view->contextPosition();
    if (write::revisionAt(m_doc->story(), at)) {
        menu.addAction(act("review.accept"));
        menu.addAction(act("review.reject"));
    }
    if (write::commentAt(*m_doc, at)) {
        menu.addAction(act("review.replyComment"));
        menu.addAction(act("review.resolveComment"));
        menu.addAction(act("review.deleteComment"));
    } else {
        menu.addAction(act("review.newComment"));
    }
    menu.addAction(act("review.trackChanges"));
}

} // namespace jp
