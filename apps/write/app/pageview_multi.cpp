// Several selections at once (a press with Ctrl, a drag, or a double click for a word, adds a range): the ranges beside the cursor's own, and the commands that act on all of them.
#include "app/pageview.h"
#include "app/settings.h"
#include "core/autoops.h"
#include "core/editops.h"

#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>
#include <utility>

namespace jp::write {

namespace {
// The most ranges kept: a person adds them one at a time with the mouse (real use is a handful).
constexpr int kMostRanges = 2000;
}

bool PageView::canHaveMoreRanges() const
{
    return m_doc && !m_hf.active && !m_note.active && !m_shapeEditor && !m_readOnly && m_cursor.document() == m_doc->story();
}

QVector<QPair<int, int>> PageView::selectedRanges() const
{
    QVector<QPair<int, int>> ranges;
    if (m_cursor.hasSelection()) ranges.push_back({m_cursor.selectionStart(), m_cursor.selectionEnd()});
    for (const QTextCursor &c : m_more)
        if (c.document() == m_cursor.document() && c.hasSelection() && c.selectionStart() >= 0) ranges.push_back({c.selectionStart(), c.selectionEnd()});
    std::sort(ranges.begin(), ranges.end());
    QVector<QPair<int, int>> merged;
    for (const auto &r : std::as_const(ranges)) {
        if (!merged.isEmpty() && r.first <= merged.last().second) merged.last().second = std::max(merged.last().second, r.second);
        else merged.push_back(r);
    }
    return merged;
}

void PageView::clearMoreRanges()
{
    if (m_more.isEmpty()) return;
    m_more.clear();
    viewport()->update();
}

// The press: the selection there is becomes one of the others, and the caret goes on to make the new one.
void PageView::beginMoreRange()
{
    m_multiHold = true;
    m_multiStashed = false;
    if (m_cursor.hasSelection() && m_more.size() < kMostRanges) {
        m_more.push_back(m_cursor);
        m_multiStashed = true;
    }
}

// The release: a click with no drag adds nothing (the range there was is the cursor's again); a new range that touches another is one with it.
void PageView::endMoreRange()
{
    if (!m_multiHold) return;
    if (m_multiStashed && !m_cursor.hasSelection() && !m_more.isEmpty()) {
        m_cursor = m_more.takeLast();
        caretMoved();   // (still held: the others stay)
    } else if (m_cursor.hasSelection()) {
        int from = m_cursor.selectionStart(), to = m_cursor.selectionEnd();
        for (int i = int(m_more.size()) - 1; i >= 0; --i) {
            const QTextCursor &c = m_more[i];
            if (!c.hasSelection() || (c.selectionEnd() >= from && c.selectionStart() <= to)) {
                if (c.hasSelection()) {
                    from = std::min(from, c.selectionStart());
                    to = std::max(to, c.selectionEnd());
                }
                m_more.remove(i);
            }
        }
        if (from != m_cursor.selectionStart() || to != m_cursor.selectionEnd()) {
            m_cursor.setPosition(from);
            m_cursor.setPosition(to, QTextCursor::KeepAnchor);
        }
    }
    m_multiHold = false;
    m_multiStashed = false;
    viewport()->update();
}

QVector<QTextCursor> PageView::rangeCursors(bool byParagraph) const
{
    const QVector<QPair<int, int>> ranges = selectedRanges();
    if (m_more.isEmpty() || ranges.size() < 2) return {m_cursor};
    QVector<QTextCursor> cursors;
    int lastBlock = -1;
    for (const auto &r : ranges) {
        QTextCursor c(m_cursor.document());
        c.setPosition(r.first);
        c.setPosition(r.second, QTextCursor::KeepAnchor);
        const QVector<QTextBlock> blocks = selectedBlocks(c);
        if (byParagraph && !cursors.isEmpty() && blocks.first().blockNumber() <= lastBlock) {
            const int from = cursors.last().selectionStart();
            cursors.last().setPosition(from);
            cursors.last().setPosition(r.second, QTextCursor::KeepAnchor);
        } else {
            cursors.push_back(c);
        }
        lastBlock = std::max(lastBlock, blocks.last().blockNumber());
    }
    return cursors;
}

void PageView::forEachRange(const std::function<void(QTextCursor &)> &fn, bool byParagraph)
{
    if (m_more.isEmpty() || !m_doc || selectedRanges().size() < 2) {
        fn(m_cursor);
        return;
    }
    QVector<QTextCursor> cursors = rangeCursors(byParagraph);
    const WriteDoc::StepGroup group(*m_doc);
    const bool was = std::exchange(m_multiEditing, true);
    for (QTextCursor &c : cursors) fn(c);
    m_multiEditing = was;
    viewport()->update();
}

bool PageView::everyRange(const std::function<bool(const QTextCursor &)> &test) const
{
    for (const QTextCursor &c : rangeCursors())
        if (!test(c)) return false;
    return true;
}

bool PageView::refusePasteAtRanges()
{
    if (m_more.isEmpty() || selectedRanges().size() < 2) return false;
    Q_EMIT notice(tr("Select one place to paste into."));
    return true;
}

// Typing, Delete, Backspace, and Cut with several ranges: each is taken out (and the text typed put in its place), the last of the document first so that the others stay where they are,
// as one step. The caret is left after the last of them, and the ranges are gone.
bool PageView::replaceRanges(const QString &text)
{
    const QVector<QPair<int, int>> ranges = selectedRanges();
    if (m_more.isEmpty() || !m_doc || ranges.size() < 2) return false;
    QTextDocument *story = m_cursor.document();
    for (const auto &r : ranges)
        if (editsBlockedAt(story, r.first, r.second)) return true;   // (nothing is changed: the place is protected)
    QTextCursor caret(story);
    // Typed words go through the same AutoCorrect, smart quotes, and automatic formats as at one caret (the change it made is not offered to be taken back: there are several).
    Settings &st = Settings::get();
    write::AutoOptions typing;
    typing.correct = st.value(QStringLiteral("proof/autocorrect"), true).toBool();
    typing.quotes = st.value(QStringLiteral("proof/smartQuotes"), true).toBool();
    typing.format = st.value(QStringLiteral("proof/autoformat"), true).toBool();
    typing.links = st.value(QStringLiteral("proof/autolink"), true).toBool();
    typing.record = nullptr;
    if (partsOpen()) typing.blocked = [this, story](int from, int to) { return editsBlockedAt(story, from, to); };
    // (Cursors, so that a correction of the word before a range that reaches into the one before it leaves that one where it is.)
    QVector<QTextCursor> cursors;
    for (const auto &r : ranges) {
        QTextCursor c(story);
        c.setPosition(r.first);
        c.setPosition(r.second, QTextCursor::KeepAnchor);
        cursors.push_back(c);
    }
    m_doc->startNewStep();
    const bool was = std::exchange(m_multiEditing, true);
    {
        const WriteDoc::StepGroup group(*m_doc);
        for (int i = int(cursors.size()) - 1; i >= 0; --i) {
            QTextCursor &c = cursors[i];
            if (!c.hasSelection()) continue;   // (a correction took it)
            if (text.isEmpty()) removeSelection(*m_doc, c);
            else write::typeText(*m_doc, c, text, typing);
            if (i == int(cursors.size()) - 1) caret = c;
        }
    }
    m_doc->startNewStep();
    m_multiEditing = was;
    m_more.clear();
    caret.clearSelection();
    m_cursor = caret;
    m_movedFrom = -1;
    caretMoved();
    Q_EMIT contentChanged();
    return true;
}

// Copy with several ranges: the words of each in the order of the document, with a paragraph break between them. A table that a range holds whole stays a table, and the links and notes of
// all are kept.
Clip PageView::copyRanges()
{
    QVector<Clip> parts;
    QVector<QTextBlockFormat> formats;
    for (const auto &r : selectedRanges()) {
        QTextCursor c(m_cursor.document());
        c.setPosition(r.first);
        c.setPosition(r.second, QTextCursor::KeepAnchor);
        Clip one = copySelection(*m_doc, c);
        if (one.notesTooLarge) return one;
        parts.push_back(std::move(one));
        formats.push_back(m_cursor.document()->findBlock(r.first).blockFormat());
    }
    return joinClips(parts, formats);
}

} // namespace jp::write
