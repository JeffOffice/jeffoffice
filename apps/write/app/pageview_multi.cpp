// Several selections at once (a press with Ctrl, a drag, or a double click for a word, adds a range): the ranges beside the cursor's own, and the commands that act on all of them.
#include "app/pageview.h"
#include "core/editops.h"

#include <QTextDocument>
#include <algorithm>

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
        if (c.hasSelection()) ranges.push_back({c.selectionStart(), c.selectionEnd()});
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

void PageView::forEachRange(const std::function<void(QTextCursor &)> &fn)
{
    const QVector<QPair<int, int>> ranges = selectedRanges();
    if (m_more.isEmpty() || !m_doc || ranges.size() < 2) {
        fn(m_cursor);
        return;
    }
    QVector<QTextCursor> cursors;
    for (const auto &r : ranges) {
        QTextCursor c(m_cursor.document());
        c.setPosition(r.first);
        c.setPosition(r.second, QTextCursor::KeepAnchor);
        cursors.push_back(c);
    }
    const WriteDoc::StepGroup group(*m_doc);
    for (QTextCursor &c : cursors) fn(c);
    viewport()->update();
}

bool PageView::everyRange(const std::function<bool(const QTextCursor &)> &test) const
{
    if (m_more.isEmpty()) return test(m_cursor);
    for (const auto &r : selectedRanges()) {
        QTextCursor c(m_cursor.document());
        c.setPosition(r.first);
        c.setPosition(r.second, QTextCursor::KeepAnchor);
        if (!test(c)) return false;
    }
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
    m_doc->startNewStep();
    {
        const WriteDoc::StepGroup group(*m_doc);
        for (int i = int(ranges.size()) - 1; i >= 0; --i) {
            QTextCursor c(story);
            c.setPosition(ranges[i].first);
            c.setPosition(ranges[i].second, QTextCursor::KeepAnchor);
            if (text.isEmpty()) removeSelection(*m_doc, c);
            else write::insertText(*m_doc, c, text);
            if (i == int(ranges.size()) - 1) caret = c;
        }
    }
    m_doc->startNewStep();
    m_more.clear();
    caret.clearSelection();
    m_cursor = caret;
    m_movedFrom = -1;
    caretMoved();
    Q_EMIT contentChanged();
    return true;
}

// Copy with several ranges: the words of each in the order of the document, with a paragraph break between them. What the first needs of the document's tables and notes is kept; the links
// and notes of the others are added, and their tables go as words.
Clip PageView::copyRanges()
{
    const QVector<QPair<int, int>> ranges = selectedRanges();
    Clip out;
    QTextDocument joined;
    QTextCursor into(&joined);
    bool first = true;
    for (const auto &r : ranges) {
        QTextCursor c(m_cursor.document());
        c.setPosition(r.first);
        c.setPosition(r.second, QTextCursor::KeepAnchor);
        const Clip one = copySelection(*m_doc, c);
        if (one.notesTooLarge) return one;
        if (first) {
            out = one;
        } else {
            into.insertBlock();
            for (const Clip::Link &link : one.links) {
                const bool have = std::any_of(out.links.begin(), out.links.end(), [&link](const Clip::Link &l) { return l.id == link.id; });
                if (!have) out.links.push_back(link);
            }
            for (auto it = one.notes.cbegin(); it != one.notes.cend(); ++it) out.notes.insert(it.key(), it.value());
        }
        into.insertFragment(one.fragment);
        first = false;
    }
    out.fragment = QTextDocumentFragment(&joined);
    out.tables.clear();
    out.cellMarks.clear();
    out.fragmentForTables = QTextDocumentFragment();
    out.bracketedBefore = out.bracketedAfter = false;
    return out;
}

} // namespace jp::write
